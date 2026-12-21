#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <natupnp.h>
#include <wrl/client.h>
#include "Multiplayer.h"
#include "CrewStyles.h"
#include "SpaMediaUrl.h"
#include "VehicleSeats.h"
#include "MammalRig.h"
#include "CargoDeck.h"
#include "KiteRecovery.h"
#include "ExplorerCabin.h"
#include "ShipDocking.h"
#include "ShipCollision.h"
#include "StationDock.h"
#include "StationShop.h"
#include "HubRooms.h"
#include "CabinProps.h"
#include "UniverseCatalog.h"
#include "PassengerSeats.h"
#include "PilotSeat.h"
#include "ShipReaders.h"
#include "MineField.h"
#include "HybridCompanion.h"
#include "SessionConsole.h"
#include "SpawnCatalog.h"
#include "FighterGame.h"
#include "HubCommand.h"
#include "HubLift.h"
#include "GameAction.h"
#include "SurfaceFleet.h"
#include "Astronomy.h"
#include "WormholePassage.h"
#include "WormholePhysics.h"
#include "WorldClock.h"
#include "TcpChat.h"
#include "WildlifeServer.h"
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <numbers>
#include <random>
#include <span>
#include <sstream>
#include <string_view>
#include <thread>
#include <type_traits>
#include <glm/gtc/quaternion.hpp>
#pragma comment(lib,"Ws2_32.lib")
#pragma comment(lib,"Iphlpapi.lib")
#pragma comment(lib,"Winhttp.lib")
#pragma comment(lib,"Ole32.lib")
#pragma comment(lib,"OleAut32.lib")
#ifdef RENDER_STEAMWORKS
#include <steam/steam_api.h>
#pragma comment(lib,"steam_api64.lib")
#endif

namespace Multiplayer {
void TrackEvaAirlock(Pose& suit,const std::vector<ShipState>& ships){
    if(suit.mode!=Pose::Suit || suit.walking)return;
    // On unattached suits zero means a surface or transit pose. +1 is
    // free EVA, negative values retain the existing moving hatch reference.
    suit.hatch=1.f;
    suit.crew={};
    const auto point=suit.position*Astronomy::metresPerAu;
    double nearest=1.e9;
    for(const auto& ship:ships){
        if(ship.grounded || ship.owner>=MaxShips || ship.body!=suit.body || ship.system!=suit.system ||
           !ship.health || Station(ship.variant) || ship.InTransit())continue;
        const auto delta=point-ship.position;
        if(glm::dot(delta,delta)>80.*80.)continue;
        const auto local=glm::transpose(glm::dmat3(ship.axes))*delta;
        const bool gate=ship.carrier && CargoDeck::NearGate(local);
        if(!gate && (std::abs(local.x)>4 || std::abs(local.y)>5 || local.z< -16 || local.z>0))continue;
        const auto offset=local-glm::dvec3(gate?glm::clamp(local.x,-19.,19.):0.,0.,
                                         gate?CargoDeck::rear:ExplorerCabin::sill);
        const auto distance=glm::dot(offset,offset);
        if(distance>=nearest)continue;
        nearest=distance;
        suit.hatch=-float(ship.owner+1);
        suit.crew=glm::vec3(local);
    }
}

// Ship poses have never emitted personal lights. Encode a unit vector in
// the same numeric ranges accepted by older peers, without touching crew
// coordinates or the size of a snapshot. Zero denotes a legacy ship.
void Pose::SetShipThrust(glm::vec3 direction){
    if(mode!=Ship)return;
    adaptiveLamp=0;
    candela=0;
    if(!(throttle>0 && glm::length(direction)>.001f))return;
    direction=glm::normalize(direction);
    constexpr float pi=std::numbers::pi_v<float>;
    const int yaw=int(std::round(std::atan2(direction.x,direction.z)*(96.f/pi)));
    const int pitch=int(std::round(std::asin(glm::clamp(direction.y,-1.f,1.f))*(132.f/pi)))+66;
    candela=static_cast<std::uint16_t>(1+pitch*192+(yaw+192)%192);
    adaptiveLamp=1;
}

glm::vec3 Pose::ShipThrust()const{
    if(mode!=Ship || throttle<=0)return {};
    if(!adaptiveLamp || !candela || candela>133*192)return {0,0,1};
    constexpr float pi=std::numbers::pi_v<float>;
    const int index=candela-1;
    const float yaw=(index%192)*(pi/96.f),pitch=(index/192-66)*(pi/132.f);
    return {std::cos(pitch)*std::sin(yaw),std::sin(pitch),std::cos(pitch)*std::cos(yaw)};
}

namespace {
using Clock=std::chrono::steady_clock;
using Token=std::uint64_t;
constexpr double PoseInterval=.05,AnimalInterval=.1;
double Now(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
// Use the same time base offline and when hosting. Read UTC just once so
// subsequent changes to the system clock cannot move an occupied lift.
double StationTime(double now){
    static const double origin=std::chrono::duration<double>(
        std::chrono::system_clock::now().time_since_epoch()).count()-Now();
    return origin+now;
}
struct StationClock {
    double received=0,offset=0,goal=0;
    double Read(double now)const{
        // Correct jitter gradually, at no more than 2% of normal travel.
        const double allowance=.02*std::max(0.,now-received);
        return StationTime(now)+offset+std::clamp(goal-offset,-allowance,allowance);
    }
    void Sync(double now,double stamp,int roundTripMs){
        if(!std::isfinite(stamp) || std::abs(stamp)>1.e12)return;
        const double sample=stamp+std::clamp(roundTripMs,0,3000)*.0005-StationTime(now);
        offset=received?Read(now)-StationTime(now):sample;
        goal=received?glm::mix(goal,sample,.2):sample;
        received=now;
    }
};
Token RandomToken(){std::random_device rd;return (Token(rd())<<32)|rd()|1;}
template<class T> bool Number(std::string_view s,T& n){
    if(s.empty())return false;
    auto end=s.data()+s.size();
    const auto result=std::from_chars(s.data(),end,n);
    return result.ec==std::errc{} && result.ptr==end && n!=0;
}
bool SandboxRequested(int argc,char** argv){
    for(int i=1;i<argc;++i)if(std::string_view(argv[i])=="--sandbox-market")return true;
    return false;
}
bool Port(int argc,char** argv,unsigned short& port){
    port=DefaultPort;
    for(int i=1;i<argc;++i)if(std::string_view(argv[i])=="--port")
        return i+1<argc && Number(argv[i+1],port);
    return true;
}
std::string_view Trim(std::string_view input){
    const auto first=input.find_first_not_of(" \t\r\n");
    if(first==input.npos)return {};
    return input.substr(first,input.find_last_not_of(" \t\r\n")-first+1);
}
bool ParseAddress(std::string_view input,unsigned short port,sockaddr_in& result){
    input=Trim(input);
    const auto colon=input.find(':');
    if(colon!=input.npos){
        if(!Number(input.substr(colon+1),port))return false;
        input=input.substr(0,colon);
    }
    if(!port || input.empty() || input.size()>=INET_ADDRSTRLEN || input.find('\0')!=input.npos)return false;
    result={};
    result.sin_family=AF_INET;
    result.sin_port=htons(port);
    if(inet_pton(AF_INET,std::string(input).c_str(),&result.sin_addr)!=1)return false;
    const auto first=ntohl(result.sin_addr.s_addr)>>24;
    return first!=0 && first<224;
}
std::string Endpoint(in_addr ip,unsigned short port){
    char text[INET_ADDRSTRLEN]{};
    if(!inet_ntop(AF_INET,&ip,text,sizeof(text)))return {};
    return std::string(text)+":"+std::to_string(port);
}
std::string PublicEndpoint(std::string_view body,unsigned short port){
    // The address service cannot supply a port or a different destination type.
    sockaddr_in addr{};
    if(body.find(':')!=body.npos || !ParseAddress(body,port,addr))return {};
    const auto ip=ntohl(addr.sin_addr.s_addr);
    if((ip>>24)==10 || (ip>>24)==127 || (ip>>16)==0xa9fe || (ip>>16)==0xc0a8 ||
       (ip>>20)==0xac1 || (ip>>22)==0x191)return {};
    return Endpoint(addr.sin_addr,port);
}
// A usable invite needs the same external port for gameplay and chat,
// pointing at the same active IPv4 interface and the same local port.
struct ForwardTable {
    std::map<std::tuple<std::string,unsigned short,unsigned short>,unsigned> protocols;
    void Add(const std::vector<std::string>& addresses,unsigned short bound,const wchar_t* client,
             long local,long external,const wchar_t* protocol){
        if(!client || !protocol || local<1 || local>65535 || external<1 || external>65535 ||
           (local<1024 && local!=bound))return;
        in_addr ip{};
        if(InetPtonW(AF_INET,client,&ip)!=1)return;
        const auto address=Endpoint(ip,bound);
        if(std::find(addresses.begin(),addresses.end(),address)==addresses.end())return;
        const unsigned bit=!_wcsicmp(protocol,L"TCP")?1:!_wcsicmp(protocol,L"UDP")?2:0;
        if(bit)protocols[{address,static_cast<unsigned short>(local),static_cast<unsigned short>(external)}]|=bit;
    }
    std::vector<Forward> Pairs(unsigned short bound)const{
        std::vector<Forward> result;
        for(const auto& [key,mask]:protocols)if(mask==3){
            const auto& [client,local,external]=key;
            Forward pair{local,external};
            if(std::find(result.begin(),result.end(),pair)==result.end())result.push_back(pair);
        }
        auto rank=[bound](Forward rule){return rule.local!=bound?2:rule.external!=bound?1:0;};
        std::stable_sort(result.begin(),result.end(),[&](Forward a,Forward b){return rank(a)<rank(b);});
        return result;
    }
};
std::vector<Forward> RouterForwards(const std::vector<std::string>& addresses,unsigned short bound){
    using Microsoft::WRL::ComPtr;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return {};
    struct Apartment{~Apartment(){CoUninitialize();}} apartment;
    ComPtr<IUPnPNAT> router;
    ComPtr<IStaticPortMappingCollection> mappings;
    ComPtr<IUnknown> unknown;
    ComPtr<IEnumVARIANT> entries;
    if(FAILED(CoCreateInstance(__uuidof(UPnPNAT),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&router))) ||
       FAILED(router->get_StaticPortMappingCollection(&mappings)) || !mappings ||
       FAILED(mappings->get__NewEnum(&unknown)) || !unknown || FAILED(unknown.As(&entries)))return {};
    ForwardTable table;
    const auto deadline=Clock::now()+std::chrono::seconds(7);
    for(int i=0;i<512 && Clock::now()<deadline;++i){
        VARIANT v{};
        ULONG fetched=0;
        const auto hr=entries->Next(1,&v,&fetched);
        ComPtr<IStaticPortMapping> entry;
        IUnknown* object=v.vt==VT_DISPATCH?v.pdispVal:v.vt==VT_UNKNOWN?v.punkVal:nullptr;
        if(object)object->QueryInterface(IID_PPV_ARGS(&entry));
        VariantClear(&v);
        if(hr!=S_OK || !fetched)break;
        VARIANT_BOOL enabled=VARIANT_FALSE;
        long local=0,external=0;
        BSTR client=nullptr,protocol=nullptr;
        if(entry && SUCCEEDED(entry->get_Enabled(&enabled)) && enabled &&
           SUCCEEDED(entry->get_InternalPort(&local)) && SUCCEEDED(entry->get_ExternalPort(&external)) &&
           SUCCEEDED(entry->get_InternalClient(&client)) && SUCCEEDED(entry->get_Protocol(&protocol)))
            table.Add(addresses,bound,client,local,external,protocol);
        SysFreeString(client);
        SysFreeString(protocol);
    }
    return table.Pairs(bound);
}
struct Address {
    sockaddr_in ip{};
    Token steam=0;
    bool operator==(const Address& b)const{
        return steam==b.steam && ip.sin_port==b.ip.sin_port && ip.sin_addr.s_addr==b.ip.sin_addr.s_addr;
    }
};
// Intents repeat with each avatar. Each switch serial turns repeated packets
// into one action, so a prior visitor cannot undo a later visitor's choice.
// Four independent channels fit in the same space as two old switches.
struct ShipSwitch {
    unsigned generation=0;
    std::uint16_t serial=0;
    std::uint8_t owner=MaxShips,value=0;
};
static_assert(sizeof(ShipSwitch)==8);
// Each request is consumed once. A rejected request cannot become a seat
// reservation later, even if the chair is vacated or its ship is replaced.
struct SeatClaim {
    unsigned generation=0;
    std::uint16_t serial=0;
    std::uint8_t ship=MaxShips,seat=0;
};
using CabinSeats=std::array<SeatClaim,MaxPlayers>;
static_assert(PassengerSeats::firstPromenade==PassengerSeats::count+GrandDeck::seatCount);
constexpr unsigned cabinSeatCount=PassengerSeats::endGunner;
static_assert(cabinSeatCount<=HelmSeat);
// The guest supplies a hull generation. An owner response must echo a
// host-issued offer, so a delayed response cannot authorize a reused slot.
enum class CardAction : std::uint8_t { Scan, Allow, Deny, Revoke };
struct CardCommand {
    unsigned token=0;
    std::uint16_t serial=0;
    std::uint8_t ship=MaxShips;
    CardAction action=CardAction::Scan;
};
static_assert(sizeof(CardCommand)==8);
struct ShipInput {
    std::array<unsigned,VehiclesPerPlayer> spawned{};
    unsigned helm=MaxShips,helmGeneration=0;
    ShipSwitch hatch{},gravity{},ramp{},dockPort{};
    unsigned handoff=MaxShips;
    SeatClaim passenger{};
    CardCommand card{};
};
// Surface vehicles travel in two independently sequenced pages. Empty
// pages cost nothing; a repeated presence mask also handles lost despawns.
constexpr unsigned PageSlots=10;
static_assert(VehiclesPerPlayer==2*PageSlots && MaxShips<=255);
struct FleetPage {
    unsigned page;
    std::array<PropPose,PageSlots> vehicles;
};
static_assert(sizeof(PropPose)==104 && sizeof(FleetPage)==1048);
// Keep a hostile count from reserving memory. Only validated contiguous
// pages grow the staging vector. The limit is per owner on the wire.
constexpr unsigned placedBudget=(16u<<20)/sizeof(PropPose);
struct PlacedHeader {
    unsigned occupant=0,revision=0,total=0,offset=0;
    unsigned base=0,prefix=0;
    unsigned Count()const{return std::min(PageSlots,total-offset);}
};
struct PlacedPage {
    PlacedHeader header{};
    std::array<PropPose,PageSlots> items{};
};
struct PlacedArchive {
    std::vector<PropPose> items,staging;
    unsigned revision=0,prior=0,common=0;
    unsigned receiving=0,total=0;
    void Commit(unsigned version){
        prior=revision;
        revision=version;
        common=0;
        // Acknowledged unchanged prefixes need no retransmission on append.
        const auto limit=std::min(items.size(),staging.size());
        while(common<limit && !std::memcmp(&items[common],&staging[common],sizeof(PropPose)))++common;
        items.swap(staging);
        receiving=total=0;
    }
};
struct PlacedCursor {
    unsigned revision=0,base=0,prefix=0,acked=0,next=0;
    double retry=0,progress=0;
    std::shared_ptr<const std::vector<PropPose>> sending;
    bool complete=false;
};
static_assert(offsetof(PropPose,childSeat)==100 && offsetof(PropPose,modMask)==101 && offsetof(PropPose,wornMods)==102);
constexpr float Turn=2.f*std::numbers::pi_v<float>;
float WheelAngle(float angle){
    const float wrapped=std::fmod(angle,Turn);
    return wrapped<0?wrapped+Turn:wrapped;
}
struct PackedWheel {
    std::int8_t travel=0,steer=0;
    std::uint8_t angle=0;
    static PackedWheel Encode(WheelRig::Pose wheel){
        const auto quantize=[](float value,float limit){
            return std::int8_t(std::isfinite(value)?std::lround(std::clamp(value/limit,-1.f,1.f)*127):0);
        };
        const float angle=std::isfinite(wheel.angle)?WheelAngle(wheel.angle):0;
        return {quantize(wheel.travel,.38f),quantize(wheel.steer,.65f),std::uint8_t(std::lround(angle*(256.f/Turn)))};
    }
    WheelRig::Pose Decode()const{
        return {std::max(-127,int(travel))*(.38f/127),angle*(Turn/256),std::max(-127,int(steer))*(.65f/127)};
    }
};
using WheelGroup=std::array<PackedWheel,WheelRig::Poses{}.size()>;
// Only present wheel rigs occupy space, in increasing vehicle slot order.
// Even a full twenty-vehicle fleet fits a single short datagram.
struct WheelPage {
    unsigned mask=0;
    std::array<WheelGroup,VehiclesPerPlayer> rigs{};
};
static_assert(sizeof(WheelGroup)==24 && sizeof(WheelPage)==484);
// Announce an independent companion in a spare vehicle mask bit. The next
// player update clears a lost removal without sending empty companion packets.
constexpr unsigned companionBit=1u<<VehiclesPerPlayer;
constexpr unsigned socialBit=companionBit<<1;
// Earlier peers check all four seat bytes as a passenger ID. Advertise
// support in the spare presence bits before sending them cosmetic masks.
constexpr unsigned cosmeticBit=socialBit<<1;
constexpr unsigned sharedPropBit=cosmeticBit<<1;
// Older peers reject the entire avatar when driver exceeds MaxPlayers.
constexpr unsigned deckPropBit=sharedPropBit<<1;
constexpr unsigned largePropBit=deckPropBit<<1;
constexpr unsigned tvBit=largePropBit<<1;
constexpr unsigned sandboxMarketBit=tvBit<<1;
constexpr unsigned dockBit=sandboxMarketBit<<1;
constexpr unsigned approachBit=dockBit<<1;
constexpr unsigned placedBit=approachBit<<1;
constexpr unsigned hairBit=placedBit<<1;
static_assert(hairBit && CrewStyles::Count<=256);
// Hello and Challenge have no clock. Negotiate this layout there because
// all 32 presence bits are already allocated. Legacy peers keep plain bones.
constexpr size_t lookBytes=Appearance::Personality+1;
constexpr int lookProtocol=0x4c4b0100|int(lookBytes);
constexpr double lookRevision=3.; // Species, undertone, extended hairstyles and surface deposits.
enum class LookFormat : std::uint8_t { Plain, Classic, Detailed };
enum class DockVerb : std::uint8_t { Request,Accept,Decline,Cancel,Pair,Self };
struct DockCommand {
    // Requests have no token yet. Use that word for the selected flight
    // mode (0 manual, 1 auto), keeping the packet size and replies intact.
    unsigned serial=0,fromGeneration=0,toGeneration=0,token=0;
    std::uint8_t from=MaxShips,to=MaxShips;
    DockVerb verb=DockVerb::Request;
};
// Resend a fuel target, not a delta. A dropped, reordered or repeated
// datagram cannot double-charge the assisting hull.
struct DockJets {
    unsigned driver=MaxShips,token=0,authority=0,mateAuthority=0;
    double remaining=0;
};
enum class SocialVerb : std::uint8_t { Invite,Accept,Decline,Cancel };
struct SocialIntent {
    unsigned order=0,serial=0,occupant=0,birthAck=0;
    unsigned target=MaxPlayers;
    SocialVerb verb=SocialVerb::Invite;
    SocialAction action=SocialAction::None;
};
struct SocialFrame {
    std::array<SocialState,MaxPlayers/2> pairs{};
    unsigned birth=0;
};
struct CompanionFrame {
    CompanionPose pose{};
    unsigned generation=0;
};
using ShipMask=std::array<unsigned,MaxPlayers>;
// Repeat intents until replaced, but consume each click once. An offer
// identifies a particular fall, not just a reusable player slot.
struct CarryRequest {
    unsigned offer=0;
    std::uint16_t serial=0;
    std::uint8_t passenger=MaxPlayers;
    Carry style=Carry::None;
};
struct CarryLink {
    std::uint8_t carrier=MaxPlayers;
    Carry style=Carry::None;
};
using CarryLinks=std::array<CarryLink,MaxPlayers>; // indexed by passenger
std::uint8_t Haircut(const Pose& pose,unsigned cut){
    return pose.style==unsigned(AstronautMesh::Style::Man) || pose.style==unsigned(AstronautMesh::Style::Woman)
        ?std::uint8_t(CrewStyles::Valid(cut)):0;
}
// A snapshot already fills the 1200-byte datagram. For a deck prop the
// 24-byte planet position instead carries both its verified initial pose
// and current local position. Keep the original 2 mm steps and use the
// spare word for forward positions beyond the 65.534 m signed range.
struct alignas(Pose) WirePose {
    struct DeckPosition {
        glm::vec3 spawn;
        float yaw;
        std::int16_t local[3];
        std::uint16_t forward;
    };
    static_assert(sizeof(DeckPosition)==sizeof(glm::dvec3));
    static constexpr auto offset=offsetof(Pose,prop)+offsetof(PropPose,position);
    std::array<unsigned char,offsetof(Pose,deckSpawn)> bytes{};
    // The first three columns of every affine bone end in a fixed zero.
    // Use those words on the wire only. Position, rotation, scale and the
    // translation column survive exactly, including seated and EVA poses.
    static constexpr size_t detailWord=(lookBytes+sizeof(float)-1)/sizeof(float);
    static constexpr size_t detailBytes=Appearance::Count-Appearance::Cheekbones;
    static constexpr size_t weatherWord=detailWord+(detailBytes+3)/4;
    // Four vertical bands per material, two signed winds and a style byte.
    // Quantize only on transmission. Local accumulation stays continuous.
    using WeatherBytes=std::array<std::uint8_t,20>;
    static_assert(sizeof(glm::mat4)==64 && sizeof(glm::vec4)==16 &&
                  weatherWord*sizeof(float)+sizeof(WeatherBytes)<=AstronautMesh::JointCount*3*sizeof(float));
    static_assert(Appearance::Cheekbones==Appearance::Footwear+1 &&
                  Appearance::LegBruises+1==Appearance::Count && detailBytes==14);
    static constexpr size_t LookOffset(size_t word){
        return offsetof(Pose,bones)+word/3*sizeof(glm::mat4)+word%3*sizeof(glm::vec4)+3*sizeof(float);
    }
    // Older peers read 31 bytes and require all remaining affine words to be
    // zero. The spare byte keeps its original 0 / Feminine meaning unless bit
    // 7 is set. Bits 0..1 and 2..3 then select extended tops and bottoms,
    // followed by stockings, heels and Feminine. Zero keeps the base choice.
    static_assert(lookBytes==31 && Appearance::Hosiery==lookBytes && Appearance::Footwear==lookBytes+1);
    static_assert(Appearance::Leotard==Appearance::Brassiere+2 && Appearance::GString==Appearance::Briefs+2);
    static constexpr size_t PersonalityOffset(){return LookOffset(Appearance::Personality/4)+2;}
    static std::uint8_t PackWardrobe(Appearance::Look& look){
        const auto extend=[](std::uint8_t& value,int first){
            if(value<first || value>first+2)return 0;
            const int index=value-first+1;
            value=0; // Older clients render their base layer.
            return index;
        };
        const int top=extend(look[Appearance::Top],Appearance::Brassiere);
        const int bottom=extend(look[Appearance::Bottom],Appearance::Briefs);
        auto& profile=look[Appearance::Personality];
        const bool feminine=profile==Appearance::feminine;
        if(feminine)profile=0;
        if(look[Appearance::Hosiery]>1 || look[Appearance::Footwear]>1){
            profile=255; // Keep out-of-range options invalid after compression.
            return 0;
        }
        const int extras=top|(bottom<<2)|(look[Appearance::Hosiery]<<4)|(look[Appearance::Footwear]<<5);
        if(!extras)return feminine?Appearance::feminine:0;
        return std::uint8_t(0x80|extras|(feminine?0x40:0));
    }
    static void UnpackWardrobe(Appearance::Look& look,std::uint8_t extra){
        const bool extended=(extra&0x80)!=0;
        if(!look[Appearance::Personality] && (extended?(extra&0x40)!=0:extra==Appearance::feminine))
            look[Appearance::Personality]=Appearance::feminine;
        if(!extended)return;
        const auto restore=[](std::uint8_t& value,int first,int index){
            if(index)value=value?255:std::uint8_t(first+index-1);
        };
        restore(look[Appearance::Top],Appearance::Brassiere,extra&3);
        restore(look[Appearance::Bottom],Appearance::Briefs,(extra>>2)&3);
        look[Appearance::Hosiery]=(extra>>4)&1;
        look[Appearance::Footwear]=(extra>>5)&1;
    }
    WirePose()=default;
    WirePose(const Pose& pose,bool hair=false,LookFormat format=LookFormat::Plain){
        std::memcpy(bytes.data(),&pose,bytes.size());
        if(format!=LookFormat::Plain){
            auto base=pose.look;
            bytes[PersonalityOffset()+1]=PackWardrobe(base);
            const auto write=[&](size_t word,const std::uint8_t* data,size_t count){
                for(size_t i=0;i<count;i+=sizeof(float),++word)
                    std::memcpy(bytes.data()+LookOffset(word),data+i,std::min(sizeof(float),count-i));
            };
            write(0,base.values.data(),lookBytes);
            if(format==LookFormat::Detailed){
                write(detailWord,base.values.data()+Appearance::Cheekbones,detailBytes);
                WeatherBytes encoded{};
                size_t index=0;
                const auto& world=pose.weather;
                for(const auto& material:{world.blood,world.water,world.mud,world.snow})
                    for(int i=0;i<4;++i)encoded[index++]=std::uint8_t(std::lround(glm::clamp(material[i],0.f,1.f)*255));
                for(int i=0;i<2;++i)encoded[index++]=std::uint8_t(128+std::lround(glm::clamp(world.wind[i],-60.f,60.f)*2));
                encoded[index++]=hair?Haircut(pose,pose.haircut):0;
                encoded[index]=pose.vitality;
                write(weatherWord,encoded.data(),encoded.size());
            }
        }
        // The rescue eligibility flag needs only bit zero. Keep the full
        // sleep slot available for ship ramps even when the pilot's visor is up.
        if(pose.visorRaised)bytes[offsetof(Pose,rescuable)]|=0x80;
        // Older peers reject key masks above 63. Use the top two bits only
        // when the receiver advertised support, preserving all six controls.
        if(hair && format!=LookFormat::Detailed && pose.haircut<4)
            bytes[offsetof(Pose,controls)+offsetof(VehicleControl,keys)]|=Haircut(pose,pose.haircut)<<6;
        if(pose.mode==Pose::Ship)
            bytes[offsetof(Pose,sleepSlot)]=std::uint8_t(std::lround(glm::clamp(pose.ramp,0.f,1.f)*255.f));
        else if(format!=LookFormat::Detailed && pose.mode==Pose::Suit && pose.walking &&
                pose.variant==EnduranceHull && pose.sleepSlot>LuxuryMesh::berthSpots)
            bytes[offsetof(Pose,sleepSlot)]=0; // Older peers reject the entire pose for higher bunk IDs.
        if(pose.prop.DeckShip()==MaxShips)return;
        DeckPosition point{pose.deckSpawn,pose.deckYaw,{},0};
        for(int i=0;i<3;++i){
            const auto scaled=pose.prop.position[i]*500.;
            point.local[i]=std::abs(scaled)<=32767?std::int16_t(std::lround(scaled)):32767;
            if(i==2 && scaled>32767 && scaled<=65535)point.forward=std::uint16_t(std::lround(scaled));
        }
        std::memcpy(bytes.data()+offset,&point,sizeof(point));
    }
    Pose Unpack(bool hair=false,LookFormat format=LookFormat::Plain)const{
        Pose pose{};
        std::memcpy(&pose,bytes.data(),bytes.size());
        if(format!=LookFormat::Plain){
            auto& values=pose.look.values;
            const auto read=[&](size_t word,std::uint8_t* data,size_t count){
                for(size_t i=0;i<count;i+=sizeof(float),++word){
                    std::memcpy(data+i,bytes.data()+LookOffset(word),std::min(sizeof(float),count-i));
                    pose.bones[word/3][word%3].w=0;
                }
            };
            read(0,values.data(),lookBytes);
            UnpackWardrobe(pose.look,bytes[PersonalityOffset()+1]);
            if(format==LookFormat::Detailed){
                read(detailWord,values.data()+Appearance::Cheekbones,detailBytes);
                WeatherBytes encoded{};
                read(weatherWord,encoded.data(),encoded.size());
                size_t index=0;
                auto& world=pose.weather;
                for(auto* material:{&world.blood,&world.water,&world.mud,&world.snow})
                    for(int i=0;i<4;++i)(*material)[i]=encoded[index++]/255.f;
                for(int i=0;i<2;++i)world.wind[i]=glm::clamp((encoded[index++]-128)*.5f,-60.f,60.f);
                pose.haircut=hair?Haircut(pose,encoded[index]):0;
                pose.vitality=encoded[index+1];
            }
        }
        pose.visorRaised=pose.rescuable>>7;
        pose.rescuable&=0x7f;
        if(hair && format!=LookFormat::Detailed){
            pose.haircut=Haircut(pose,pose.controls.keys>>6);
            pose.controls.keys&=63;
        }
        if(pose.mode==Pose::Ship){
            pose.ramp=pose.sleepSlot/255.f;
            pose.sleepSlot=0;
        }
        if(pose.prop.DeckShip()<MaxShips){
            DeckPosition point{};
            std::memcpy(&point,bytes.data()+offset,sizeof(point));
            pose.deckSpawn=point.spawn;pose.deckYaw=point.yaw;
            for(int i=0;i<3;++i)pose.prop.position[i]=point.local[i]/500.;
            if(point.forward>32767 && point.local[2]==32767)pose.prop.position.z=point.forward/500.;
        }
        return pose;
    }
};
struct PlayerUpdate { WirePose pose; ShipInput input; CarryRequest carry; unsigned surfaces; };
// Include the complete pairing even for a client whose own pose is not echoed.
struct PlayerSnapshot {
    WirePose pose;
    ShipMask ships;
    unsigned offer;
    CarryLinks links;
    unsigned surfaces;
    std::array<unsigned,MaxPlayers> occupants;
    CabinSeats seats;
};
struct ShipFrame {
    ShipState ship{};
    unsigned generation=0,authority=0;
    unsigned fire=0; // input serial only, never an asserted hit
    int ftlOrigin=-1; // Occupies the old trailing padding. -1 is ordinary flight.
};
static_assert(sizeof(ShipFrame)==272);
struct StationFrame {ShipFrame motion;unsigned parentGeneration;};
struct MiningFrame {
    ShipFrame motion;
    MineField::SurveyPose survey;
};
struct PulseEvent {
    Pulse pulse{};
    unsigned id=0;
};
// The gunner never publishes ship motion. Tie each trigger to the exact
// seat reservation so a delayed press cannot fire after a crew change.
struct TurretOrder {
    unsigned owner=MaxShips,generation=0,serial=0,clock=0;
    std::uint16_t seatSerial=0;
    glm::vec3 aim{};
};
struct TurretBroadcast {
    PulseEvent event{};
    unsigned generation=0;
};
struct ActionIntent {
    GameAction action{};
    unsigned serial=0,clock=0;
};
struct HubMark {
    unsigned target=MaxShips,generation=0;
};
struct HubOrder {
    unsigned hub=MaxShips,generation=0,serial=0,clock=0;
    HubMark mark{};
};
struct ActionResult {
    ActionEvent effect{};
    unsigned serial=0,occupant=0;
};
static_assert(sizeof(ActionResult)==80);
struct ActionPage {
    unsigned count=0;
    std::array<ActionResult,12> items{};
};
struct RecentAction {
    ActionResult result;
    double time;
    bool consumed=false;
};
constexpr double actionInterval=.15,actionLifetime=.45;
bool ValidAction(const GameAction& a){
    if(a.actor>=MaxPlayers || a.body<0 || a.body>=127 || !(ActionCost(a.model)>0) ||
       !(a.reach>=0 && a.reach<=ActionReach(a.model)) || !(glm::length(a.origin)<1.e20))return false;
    return std::abs(glm::length(a.direction)-1.)<.001;
}
// Only the host broadcasts grants, never the pilot in ShipFrame.
struct CardStatus {
    unsigned offer=0;
    std::uint8_t guest=MaxPlayers,grants=0;
    void ClearOffer(){offer=0;guest=MaxPlayers;}
    bool Allows(unsigned ship,unsigned player)const{
        return player<MaxPlayers && (ShipPlayer(ship)==player || (grants&(1u<<player)));
    }
};
static_assert(MaxPlayers<=8);
struct ShipBroadcast {
    ShipFrame frame;
    std::uint16_t hatchAck,gravityAck,rampAck,dockAck;
    PulseEvent event{};
    CardStatus cards{};
    HubMark mark{};
};
struct DockBroadcast {ShipBroadcast hull; DockStatus dock;};
// Only negotiated approach packets carry this visual frame. World-space
// motion stays in the ordinary frame for contact tests and authority.
struct DockPose {
    unsigned token=0,target=MaxShips,generation=0;
    glm::vec3 offset{};
    glm::quat rotation{1,0,0,0};
    bool ValidFor(unsigned source)const{
        return token && target<MaxShips && target!=source && generation &&
               glm::length(offset)<=ShipDocking::range+20. &&
               std::abs(glm::dot(rotation,rotation)-1.f)<.001f;
    }
};
struct ApproachFrame {ShipFrame motion; DockPose pose;};
struct ApproachBroadcast {DockBroadcast snapshot; DockPose pose;};
// A sparse page per owner keeps names out of the high-frequency motion packets.
// A revision with empty text explicitly restores the catalogue name.
bool ValidShipName(const std::string& text){
    return text.empty() || (text.size()<=MaxShipNameBytes && text.find('|')==std::string::npos &&
                            TcpChat::ValidLabel(text,MaxShipNameBytes));
}
struct HullLabel {
    unsigned generation=0,revision=0;
    std::array<char,MaxShipNameBytes> bytes{};
    std::string Text()const{
        return {bytes.begin(),std::find(bytes.begin(),bytes.end(),'\0')};
    }
};
struct NamePage {
    unsigned mask=0;
    std::array<HullLabel,VehiclesPerPlayer> labels{};
    void Add(unsigned slot,const HullLabel& label){
        labels[std::popcount(mask)]=label;
        mask|=1u<<slot;
    }
};
// One small probe also distributes the host's most recent readings. Include
// slot generations so delayed reports cannot label a replacement player.
struct PingReport {
    Token challenge;
    std::array<unsigned,MaxPlayers> occupants;
    std::array<int,MaxPlayers> ms;
};
struct TvVisit {
    unsigned ship=MaxShips,generation=0,serial=0;
    bool operator==(const TvVisit&)const=default;
};
struct TvReceipt {
    TvVisit visit;
    unsigned revision=0;
};
struct TvPacket {
    static constexpr size_t maxUrlBytes=1024;
    TvVisit visit{};
    unsigned controller=MaxPlayers;
    double seconds=0;
    unsigned playing=0,length=0;
    std::array<char,maxUrlBytes> url{};
};
struct TvRoom {
    TvState state;
    unsigned generation=0;
    double updated=0,emptySince=0;
    double Position(double now)const{
        return state.seconds+(state.playing?std::max(0.,now-updated):0.);
    }
};
struct TvLink {
    TvVisit visit{};
    unsigned acknowledged=0,command=0;
    double retry=0,nextChange=0,watchAt=0;
};
// A visit identifies a particular stay aboard one hull. Share the TV
// membership check, without coupling either programme to the other.
struct ClubOrder { TvVisit visit; int command; };
struct ClubPlayback { TvVisit visit; Disco::Mix mix; unsigned acknowledged; };
struct ClubRoom {
    Disco::Mix mix{};
    unsigned generation=0;
    double updated=0;
    Disco::Mix At(double now)const{
        auto result=mix;
        result.Advance(float(now-updated));
        return result;
    }
};
// Each datagram fits the IPv6 minimum MTU. The protocol is specific to
// little-endian x64 clients with unaligned GLM vector types.
enum Kind : unsigned { TableSpectator=0x100,
                       Hello=1,Challenge,Update,Snapshot,Goodbye,Observe,AnimalSnapshot,
                       ShipUpdate,ShipSnapshot,FleetUpdate,FleetSnapshot,PingProbe,PingEcho,
                       CompanionUpdate,CompanionSnapshot,SocialUpdate,SocialSnapshot,WheelUpdate,WheelSnapshot,
                       ActionUpdate,ActionSnapshot,TvWatch,TvChange,TvSnapshot,TvAck,MiningUpdate,MiningStock,ShipNames,
                       TableAction,TableSnapshot,DockUpdate,DockSnapshot,ApproachUpdate,ApproachSnapshot,
                       PlacedUpdate,PlacedSnapshot,PlacedAck,DockJetUpdate,StationUpdate,FleetNotice,PartyRequest,PartySnapshot,
                       PartyChat,HubUpdate,TurretUpdate,TurretSnapshot,ClubUpdate,ClubSnapshot };
struct FleetParty {
    // One-based leader ids. Zero is unaffiliated. Only owners can lead.
    std::array<unsigned,MaxPlayers> leader{},ack{};
    // A new fleet in a reused player slot must never receive an old join or message.
    std::array<unsigned,MaxPlayers> channel{};
    unsigned nextChannel=0;
    unsigned Channel(unsigned player)const{
        return player<MaxPlayers && leader[player]?channel[leader[player]-1]:0;
    }
    unsigned Members(unsigned player)const{
        if(player>=MaxPlayers || !leader[player])return 0;
        unsigned mask=0;
        for(unsigned i=0;i<MaxPlayers;++i)if(leader[i]==leader[player])mask|=1u<<i;
        return mask;
    }
    void Promote(unsigned previous,unsigned owners){
        unsigned successor=0;
        for(unsigned i=0;i<MaxPlayers;++i)
            if(leader[i]==previous+1 && (owners&(1u<<i))){successor=i+1;break;}
        for(auto& id:leader)if(id==previous+1)id=successor;
        if(successor)channel[successor-1]=channel[previous];
        channel[previous]=0;
    }
    void Depart(unsigned slot,unsigned owners){
        const bool leading=leader[slot]==slot+1;
        leader[slot]=0;
        if(leading)Promote(slot,owners);
    }
    void Reconcile(unsigned owners){
        for(unsigned i=0;i<MaxPlayers;++i){
            if(leader[i]==i+1 && !(owners&(1u<<i)))Promote(i,owners);
            if(!leader[i] && (owners&(1u<<i))){
                leader[i]=i+1;
                channel[i]=++nextChannel;
            }
        }
    }
};
struct Message {
    static constexpr int silentUpdate=-2;
    static constexpr int stationTime=-3;
    unsigned magic=0x4c4c5052,kind=Hello; // RPLL packs hull flags and includes the scorched coating.
    Token nonce=0,ticket=0;
    unsigned seq=0,slot=0;
    double seconds=0; // Table packets carry remaining reel time in real seconds.
    int rate=-1;
    unsigned recipient=0;
    std::array<unsigned char,1152> payload{};
    // Hello and Challenge carry no simulation clock. Keep the original
    // rate tag so older hosts still negotiate the 31-byte appearance.
    // Only peers echoing this revision can consume the extra affine words.
    void AdvertiseLook(LookFormat format){
        rate=format==LookFormat::Plain?-1:lookProtocol;
        seconds=format==LookFormat::Detailed?lookRevision:0.;
    }
    LookFormat OfferedLook()const{
        if(rate!=lookProtocol)return LookFormat::Plain;
        return seconds==lookRevision?LookFormat::Detailed:LookFormat::Classic;
    }
    template<class T>void Set(const T& value){
        static_assert(sizeof(T)<=sizeof(payload) && std::is_trivially_copyable_v<T>);
        std::memcpy(payload.data(),&value,sizeof(T));
    }
    template<class T>T Get()const{
        static_assert(sizeof(T)<=sizeof(payload) && std::is_trivially_copyable_v<T>);
        T result{};
        std::memcpy(&result,payload.data(),sizeof(T));
        return result;
    }
    void SetLine(const std::string& text){
        Set(unsigned(text.size()));
        if(text.size()<=TcpChat::MaxLine)std::memcpy(payload.data()+sizeof(unsigned),text.data(),text.size());
    }
    std::string Line()const{
        return {reinterpret_cast<const char*>(payload.data()+sizeof(unsigned)),Get<unsigned>()};
    }
    int Size()const{
        switch(kind){
            case TableAction:return offsetof(Message,payload)+sizeof(Lounge::Request);
            case TableSnapshot:case TableSpectator:return offsetof(Message,payload)+sizeof(Lounge::View);
            case Update:return offsetof(Message,payload)+sizeof(PlayerUpdate);
            case Snapshot:return offsetof(Message,payload)+sizeof(PlayerSnapshot);
            case ShipUpdate:return offsetof(Message,payload)+sizeof(ShipFrame);
            case StationUpdate:return offsetof(Message,payload)+sizeof(StationFrame);
            case FleetNotice:case PartyChat:{
                const auto length=Get<unsigned>();
                if(!length || length>(kind==FleetNotice?TcpChat::MaxLine:TcpChat::MaxBytes))return 0;
                return int(offsetof(Message,payload)+sizeof(unsigned)+length);
            }
            case PartyRequest:return offsetof(Message,payload)+sizeof(unsigned);
            case PartySnapshot:return offsetof(Message,payload)+sizeof(FleetParty);
            case MiningUpdate:return offsetof(Message,payload)+sizeof(MiningFrame);
            case MiningStock:return offsetof(Message,payload)+sizeof(MineField::Stock);
            case ShipSnapshot:return offsetof(Message,payload)+sizeof(ShipBroadcast);
            case DockSnapshot:return offsetof(Message,payload)+sizeof(DockBroadcast);
            case ApproachUpdate:return offsetof(Message,payload)+sizeof(ApproachFrame);
            case ApproachSnapshot:return offsetof(Message,payload)+sizeof(ApproachBroadcast);
            case DockUpdate:return offsetof(Message,payload)+sizeof(DockCommand);
            case DockJetUpdate:return offsetof(Message,payload)+sizeof(DockJets);
            case ShipNames:{
                const auto mask=Get<unsigned>();
                if(!mask || mask>>VehiclesPerPlayer)return 0;
                return int(offsetof(Message,payload)+offsetof(NamePage,labels)+std::popcount(mask)*sizeof(HullLabel));
            }
            case FleetUpdate:case FleetSnapshot:return offsetof(Message,payload)+sizeof(FleetPage);
            case PlacedAck:return offsetof(Message,payload)+sizeof(PlacedHeader);
            case PlacedUpdate:case PlacedSnapshot:{
                const auto page=Get<PlacedHeader>();
                if(!page.revision || page.total>placedBudget || page.prefix>page.offset ||
                   (page.total?page.offset>=page.total:page.offset!=0))return 0;
                return int(offsetof(Message,payload)+offsetof(PlacedPage,items)+page.Count()*sizeof(PropPose));
            }
            case WheelUpdate:case WheelSnapshot:{
                const auto mask=Get<unsigned>();
                if(!mask || mask>=companionBit)return 0;
                return offsetof(Message,payload)+offsetof(WheelPage,rigs)+std::popcount(mask)*sizeof(WheelGroup);
            }
            case CompanionUpdate:case CompanionSnapshot:return offsetof(Message,payload)+sizeof(CompanionFrame);
            case SocialUpdate:return offsetof(Message,payload)+sizeof(SocialIntent);
            case SocialSnapshot:return offsetof(Message,payload)+sizeof(SocialFrame);
            case ActionUpdate:return offsetof(Message,payload)+sizeof(ActionIntent);
            case HubUpdate:return offsetof(Message,payload)+sizeof(HubOrder);
            case TurretUpdate:return offsetof(Message,payload)+sizeof(TurretOrder);
            case TurretSnapshot:return offsetof(Message,payload)+sizeof(TurretBroadcast);
            case ClubUpdate:return offsetof(Message,payload)+sizeof(ClubOrder);
            case ClubSnapshot:return offsetof(Message,payload)+sizeof(ClubPlayback);
            case ActionSnapshot:{
                const auto n=Get<unsigned>();
                if(!n || n>ActionPage{}.items.size())return 0;
                return int(offsetof(Message,payload)+offsetof(ActionPage,items)+n*sizeof(ActionResult));
            }
            case Observe:return offsetof(Message,payload)+sizeof(Wildlife::Interests);
            case AnimalSnapshot:return offsetof(Message,payload)+sizeof(Wildlife::Snapshot);
            case PingProbe:return offsetof(Message,payload)+sizeof(PingReport);
            case PingEcho:return offsetof(Message,payload)+sizeof(Token);
            case TvWatch:return offsetof(Message,payload)+sizeof(TvVisit);
            case TvAck:return offsetof(Message,payload)+sizeof(TvReceipt);
            case TvChange:case TvSnapshot:{
                unsigned length;
                std::memcpy(&length,payload.data()+offsetof(TvPacket,length),sizeof(length));
                if(length>TvPacket::maxUrlBytes)return 0;
                return int(offsetof(Message,payload)+offsetof(TvPacket,url)+length);
            }
            case Hello:case Challenge:case Goodbye:return offsetof(Message,payload);
            default:return 0;
        }
    }
};
static_assert(sizeof(Message)<=1200 && sizeof(WirePose)==1000 && sizeof(ShipState)==256 &&
              std::is_trivially_copyable_v<Pose> && std::is_trivially_copyable_v<Message>);
static_assert(Hybrid::lastForm<256 && unsigned(AstronautMesh::Style::Count)<=8 && offsetof(Pose,variant)==992);
bool ValidTransform(const glm::dvec3& position,const glm::mat3& axes){
    for(int i=0;i<3;++i){
        if(!(std::abs(position[i])<=1.e20))return false;
        for(int j=0;j<=i;++j)
            if(!(std::abs(glm::dot(axes[i],axes[j])-(i==j?1.f:0.f))<.01f))return false;
    }
    return glm::determinant(axes)>.98f;
}
bool ValidHull(unsigned fighter,unsigned carrier,unsigned variant){
    if(CarrierVariant(variant))return carrier==1 && !fighter;
    if(Station(variant) || LightFleet(variant))return !fighter && !carrier;
    return fighter<=1 && carrier<=1 && variant<=EnduranceHull && fighter+carrier+unsigned(variant!=0)<=1;
}
bool Valid(const CompanionPose& p){
    if(!p.form || p.form>Hybrid::lastForm || p.walking>MaxShips || p.body<0 || p.body>=128 ||
       !std::isfinite(p.gait) || !ValidTransform(p.position,p.axes))return false;
    if(p.walking)return glm::length(p.position)<128.; // The live hull supplies the system and body.
    if(glm::length(p.position)<=1.)return false;
    if(p.system==0)return p.body<3;
    if(p.system==-2)return p.body<4 || (p.body>=8 && p.body<20);
    return p.body<40 && ((p.system>=4 && p.system<=8) || Universe::IsStar(p.system));
}
bool SupportsSeat(const ShipState& ship,unsigned seat){
    if(Station(ship.variant))return false;
    if(seat==HelmSeat)return ship.pilot==MaxPlayers;
    if(ship.fighter || seat>=cabinSeatCount)return false;
    if(PassengerSeats::Promenade(seat))return ship.variant==SolsticeHull;
    if(seat<PassengerSeats::count)return int(seat)<PassengerSeats::JumpSeatCount(ship.variant);
    if(ship.variant==VigilHull)return seat==TurretSeat;
    return GrandYacht(ship.variant);
}
bool (*bodyCheck)(int,int,double,bool)=nullptr;
Session::ImmersionCheck immersionCheck=nullptr;
Session::LocationLookup locationLookup=nullptr;
bool BodyClearance(int system,int body,double distance,bool mining=false){
    if(body<0 || (body>=40 && body!=StellarBody) || !bodyCheck)return false;
    if(system!=-2 && system!=0 && !(system>=4 && system<=8) && !Universe::IsStar(system))return false;
    return bodyCheck(system,body,distance,mining);
}
bool FtlReady(const ShipState& ship,bool arriving=false){
    // The approach ends at rest outside the throat. No assisted departure
    // from a moving mouth or re-entry into an in-progress passage.
    if(ship.body==127 && !(arriving && ship.system==-2 && ship.orbitNormal==glm::dvec3(0) &&
        glm::length(ship.position)>WormholePhysics::ThroatRadiusKm*1000.))return false;
    return ship.HasFtl() && !ship.Moored() && ship.powered && !ship.inertial && !ship.grounded &&
           !ship.open && !ship.hatch && !ship.rampEnabled && !ship.ramp && ship.GateSealed() && ship.health>.25f &&
           (ship.body==127 || BodyClearance(ship.system,ship.body,glm::length(ship.position)));
}
bool ValidPassage(const ShipState& s){
    if(!s.InPassage())return true;
    const auto path=WormholePassage::Unpack(s.orbitNormal);
    return path.Active() && path.Radius(s.position)>0. &&
        std::abs(glm::length(s.position)-WormholePhysics::ThroatRadiusKm*1000.)<1.;
}
bool Valid(const ShipState& s){
    if(s.Warping() && (s.pilot!=ShipPlayer(s.owner) || !FtlReady(s)))return false;
    if(Station(s.variant) && (s.pilot!=MaxPlayers || s.grounded || s.body==127))return false;
    if(s.Moored()){
        if(s.stationParent==s.owner || s.stationPort>=HubPorts || s.grounded || s.body==127)return false;
    }else if(s.stationParent!=MaxShips || s.stationPort)return false;
    const auto mass=std::uint64_t(s.minerals[0])+s.minerals[1]+s.minerals[2];
    return s.owner<MaxShips && s.pilot<=MaxPlayers && s.body>=0 && s.body<128 &&
        (s.body!=127 || ((s.system==-2 || s.system==0) && !s.grounded && ValidPassage(s))) &&
        ValidTransform(s.position,s.axes) && glm::length(s.position)>1. &&
        glm::length(s.velocity)<1.e9 && glm::length(s.angularVelocity)<100 &&
        glm::length(s.orbitNormal)<1.01 && glm::length(s.thrust)<1.01f &&
        s.fuel>=0 && s.fuel<=16000. && s.speedLimit>0 && s.speedLimit<=1100. &&
        s.throttle>=0 && s.throttle<=1 && s.hatch>=0 && s.hatch<=1 && std::abs(s.rampFoot)<10 &&
        s.rampEnabled<=1 && s.ramp>=0 && s.ramp<=1 &&
        (s.variant!=LyraHull || (s.open==s.rampEnabled && (!s.ramp || s.hatch>=.999f))) &&
        s.powered<=1 && s.grounded<=1 && s.open<=1 && s.assist<=3 && s.inertial<=1 &&
        s.stabilizing<=1 && s.landingMode<=1 && (!(s.shower || s.fridges) || GrandYacht(s.variant)) &&
        s.rotor.off<=1 && s.cargoOpen<=s.carrier && (!s.cargoTravel || s.carrier) &&
        ValidHull(s.fighter,s.carrier,s.variant) && mass<=MineralCapacity(s.variant) &&
        s.health>=0 && s.health<=1 && s.wear>=0 && s.wear<=1;
}
bool Valid(const PropPose& v,bool allowDeck=false){
    if(v.Drifting()){
        if(!allowDeck || v.childSeat || !(SharedProp::IsId(v.model) || Fleet::Game(v.model) ||
           (unsigned(v.model)<Fleet::models.size() && Fleet::models[v.model].kind==Fleet::Kind::Prop)))return false;
    }else if(v.driver>MaxPlayers && (!allowDeck || v.DeckShip()==MaxShips || !v.seed ||
       !v.DeckSerial() || v.model<0 || v.childSeat || !(glm::length(v.velocity)<=200.f)))return false;
    if(v.childSeat>MaxPlayers ||
       (v.childSeat && (v.childSeat==v.driver+1 || !VehicleSeats::HasChildSeat(v.model))))return false;
    const bool station=v.model==PickupMesh::end && v.driver==MaxPlayers;
    const bool game=Fleet::Game(v.model) && (v.driver==MaxPlayers || (allowDeck && (v.Drifting() || v.DeckShip()<MaxShips)));
    const bool known=v.model<PickupMesh::end || station || game || Formula::Car(v.model) || SharedProp::IsId(v.model);
    return v.model==-1 || (v.model>=0 && known && v.body>=0 && v.body<128 &&
        ValidTransform(v.position,v.axes) && glm::length(v.velocity)<1.e9f &&
        v.health>=0 && v.health<=1 && v.wear>=0 && v.wear<=1);
}
// Props have a single authenticated slot in the player pose. Fleet pages
// are reserved for vehicles and stations, never a second prop channel.
bool ValidFleetItem(const PropPose& v){
    return Valid(v) && (v.model<0 || (unsigned(v.model)<Fleet::models.size() &&
           Fleet::models[v.model].kind!=Fleet::Kind::Prop));
}
bool ValidPlaced(const PropPose& prop){
    return prop.driver>=MaxPlayers && !prop.childSeat && Valid(prop,true) &&
        (SharedProp::IsId(prop.model) || (unsigned(prop.model)<Fleet::models.size() &&
         Fleet::models[prop.model].kind!=Fleet::Kind::Vehicle));
}
void ClearProp(PropPose& prop){
    const auto worn=prop.wornMods;
    prop={};prop.wornMods=worn;
}
bool SamePlacement(const Pose& a,const Pose& b){
    return a.prop.DeckShip()<MaxShips && a.prop.driver==b.prop.driver && a.prop.seed==b.prop.seed &&
        a.prop.model==b.prop.model && a.prop.modMask==b.prop.modMask &&
        a.deckSpawn==b.deckSpawn && a.deckYaw==b.deckYaw;
}
// A UDP pose may arrive before the authenticated catalog entry. Keep the
// player visible, but never render an unassigned model or another's grip.
void ResolveProp(PropPose& prop,unsigned owner,const SharedProp::Catalog& models,bool supported){
    if(!SharedProp::IsId(prop.model))return;
    const auto index=size_t(prop.model-SharedProp::first);
    if(supported && index<models.size() && (prop.driver==MaxPlayers || prop.Drifting() || prop.DeckShip()<MaxShips ||
       (prop.driver==owner && SharedProp::Portable(models[index]->handling))))return;
    ClearProp(prop);
}
bool Valid(const Pose& p){
    if(p.style>=unsigned(AstronautMesh::Style::Count) || !p.look.Valid())return false;
    if(p.mode<Pose::Hidden || p.mode>Pose::Ship || p.body< -1 || p.body>=128)return false;
    const bool ring=p.mode==Pose::Suit && p.walking && p.variant==EnduranceHull;
    if(p.ragdoll>1 || p.rescuable>1 || p.sleepSlot>(ring?RingDeck::bunkCount:LuxuryMesh::berthSpots))return false;
    if(p.adaptiveLamp>1 || p.candela>25600 || Station(p.variant) || !ValidHull(p.fighter,p.carrier,p.variant))return false;
    if(p.mode==Pose::Ship && (p.body<0 || !(p.throttle>=0 && p.throttle<=1) ||
        !(p.hatch>=0 && p.hatch<=1) || !(p.ramp>=0 && p.ramp<=1) || !(std::abs(p.rampFoot)<10) ||
        !(glm::length(p.crew)<100000) || (p.walking!=0 && p.walking!=1) ||
        !(std::abs(glm::length(p.radial)-1.f)<.01f)))return false;
    if(p.walking>MaxShips || (p.walking && !(glm::length(p.crew)<100000.f)))return false;
    if(p.mode==Pose::Suit && p.hatch<0 &&
       (p.walking || p.hatch< -float(MaxShips) || std::trunc(p.hatch)!=p.hatch || !(glm::length(p.crew)<81.f)))return false;
    if(!ValidTransform(p.position,p.axes))return false;
    if(!Valid(p.prop,true))return false;
    // Coarse wire bound only. AllowProp checks the receiving ship's actual
    // deck, reach and complete prop footprint before accepting placement.
    if(p.prop.DeckShip()<MaxShips && (!(glm::length(p.deckSpawn)<Wayfarer::Promenade::bow+2.f) ||
       !std::isfinite(p.deckYaw)))return false;
    if(p.controls.target>MaxPlayers || p.controls.keys>63 || p.controls.slot>VehiclesPerPlayer)return false;
    if(p.mode==Pose::Suit || (p.mode==Pose::Ship && p.walking))for(const auto& bone:p.bones){
        for(int i=0;i<4;++i)for(int j=0;j<4;++j)
            if(!(std::abs(bone[i][j])<6.f))return false;
        if(std::abs(bone[3].w-1.f)>.001f || bone[0].w || bone[1].w || bone[2].w)return false;
    }
    return true;
}
bool SameVehicle(const PropPose& a,const PropPose& b){
    return a.model>=0 && a.model==b.model && a.body==b.body && a.system==b.system && a.seed==b.seed;
}
bool Interpolate(PropPose& current,const PropPose& prior,double t){
    if((current.DeckShip()<MaxShips || prior.DeckShip()<MaxShips) && current.driver!=prior.driver)return false;
    if(!SameVehicle(current,prior) || glm::distance(current.position,prior.position)>=8.)return false;
    current.position=glm::mix(prior.position,current.position,t);
    current.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(prior.axes),glm::quat_cast(current.axes),float(t)));
    return true;
}
void InterpolateWheels(VehiclePose& current,const VehiclePose& prior,float t){
    const auto rig=WheelRig::For(current.model);
    // At 20 Hz a fast tyre may turn more than half a revolution per sample.
    // Pick the equivalent arc closest to the vehicle's forward displacement.
    const float distance=glm::dot(current.velocity,current.axes[2])*float(PoseInterval);
    for(int i=0;i<rig.count;++i){
        auto& b=current.wheels[i];
        const auto& a=prior.wheels[i];
        const float angle=b.angle-a.angle;
        const float expected=distance/float(rig.hubs[i].radius);
        const float arc=angle+Turn*std::round((expected-angle)/Turn);
        b.angle=WheelAngle(a.angle+arc*t);
        b.steer=glm::mix(a.steer,b.steer,t);
        b.travel=glm::mix(a.travel,b.travel,t);
    }
}
struct FleetRecord {
    SurfaceFleet vehicles{},prior{},sample{};
    unsigned mask=0,animated=0;
    unsigned sequence[2]{};
    double received[2]{};
    WheelPage outgoingWheels{};
    unsigned packedSequence=0;
    void Presence(unsigned occupied){
        const auto removed=mask&~occupied;
        mask=occupied&(companionBit-1);
        animated&=mask;
        for(unsigned bits=removed;bits;bits&=bits-1){
            const auto i=std::countr_zero(bits);
            vehicles[i]=prior[i]=sample[i]={};
        }
    }
    void Receive(const FleetPage& page,unsigned seq,double now){
        if(page.page>=2 || seq<=sequence[page.page])return;
        for(const auto& vehicle:page.vehicles)if(!ValidFleetItem(vehicle))return;
        sequence[page.page]=seq;
        received[page.page]=now;
        for(unsigned i=0;i<PageSlots;++i){
            const unsigned index=PageSlots*page.page+i;
            if(!(mask&(1u<<index)))continue;
            prior[index]=vehicles[index];
            // Dropped animation packets hold the last pose, except across slot reuse.
            if(!SameVehicle(vehicles[index],page.vehicles[i]))vehicles[index].wheels={};
            static_cast<PropPose&>(vehicles[index])=page.vehicles[i];
            animated&=~(1u<<index);
        }
    }
    WheelPage PackWheels()const{
        WheelPage page{};
        unsigned n=0;
        for(unsigned i=0;i<VehiclesPerPlayer;++i)if(mask&(1u<<i)){
            const auto& v=vehicles[i];
            const int count=WheelRig::For(v.model).count;
            if(!count)continue;
            page.mask|=1u<<i;
            auto& rig=page.rigs[n++];
            for(int j=0;j<count;++j)rig[j]=PackedWheel::Encode(v.wheels[j]);
        }
        return page;
    }
    // All recipients of this broadcast see identical wheel rigs. Cosmetic
    // filtering of the vehicle pages still runs separately for each peer.
    const WheelPage& BroadcastWheels(unsigned seq){
        if(packedSequence!=seq){
            outgoingWheels=PackWheels();
            packedSequence=seq;
        }
        return outgoingWheels;
    }
    void Receive(const WheelPage& page,unsigned seq){
        unsigned n=0;
        for(unsigned i=0;i<VehiclesPerPlayer;++i)if(page.mask&(1u<<i)){
            const auto& rig=page.rigs[n++];
            if(!(mask&(1u<<i)) || sequence[i/PageSlots]!=seq || (animated&(1u<<i)))continue;
            auto& v=vehicles[i];
            const int count=WheelRig::For(v.model).count;
            for(int j=0;j<count;++j)v.wheels[j]=rig[j].Decode();
            animated|=1u<<i;
        }
    }
    void Sample(double now){
        for(unsigned bits=mask;bits;bits&=bits-1){
            const auto i=std::countr_zero(bits);
            sample[i]=vehicles[i];
            const auto t=std::clamp((now-received[i/PageSlots])/PoseInterval,0.,1.);
            if(Interpolate(sample[i],prior[i],t) && (animated&(1u<<i)) && t<1.)
                InterpolateWheels(sample[i],prior[i],float(t));
        }
    }
};
struct Latency {
    Token pending=0;
    double sent=0,received=0;
    int ms=-1;
    bool Due(double now)const{return !sent || now-sent>=(pending?3.:.5);}
    void Echo(Token id,double now){
        if(!pending || id!=pending || now<sent || now-sent>3.)return;
        pending=0;
        ms=int(std::lround((now-sent)*1000.));
        received=now;
    }
    int Reading(double now)const{return now-received<4.?ms:-1;}
};
struct CompanionRecord {
    CompanionFrame current{};
    CompanionPose previous{};
    unsigned sequence=0;
    double received=0;
    void Receive(const CompanionFrame& frame,unsigned seq,double now){
        const auto& a=current.pose;
        const auto& b=frame.pose;
        const bool continuous=a.form==b.form && a.system==b.system && a.body==b.body && a.walking==b.walking &&
            current.generation==frame.generation && now-received<.6 && glm::distance(a.position,b.position)<8.;
        previous=continuous?a:b;
        current=frame;sequence=seq;received=now;
    }
    CompanionPose Sample(double now)const{
        auto result=current.pose;
        const double t=std::clamp((now-received)/PoseInterval,0.,1.);
        result.position=glm::mix(previous.position,result.position,t);
        result.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(previous.axes),glm::quat_cast(result.axes),float(t)));
        return result;
    }
};
struct Peer {
    TvLink tv;
    unsigned clubAck=0;
    double nextClub=0,clubRefreshUntil=0;
    LookFormat lookFormat=LookFormat::Plain;
    bool supportsTv=false,supportsDock=false,supportsApproach=false,supportsPlaced=false,supportsHair=false;
    Address address{};
    Token nonce=0,ticket=0;
    double last=0;
    unsigned seq=0,occupant=0;
    unsigned lastAction=0;
    unsigned lastHubOrder=0;
    unsigned lastTurretOrder=0;
    double actionReady=0,downUntil=0;
    float suitHealth=1;
    bool fell=false;
    Latency ping{};
    Pose previous{},pose{};
    unsigned deck=MaxShips,deckGeneration=0; // Host-only. A reused slot is a new boarding.
    double partyReady=0,partyChatReady=0;
    bool VisibleAt(double now)const{return seq && pose.mode!=Pose::Hidden && now-last<=.6;}
    double Blend(double now)const{return std::clamp((now-last)/PoseInterval,0.,1.);}
    glm::vec4 StickPosition(float t)const{
        return pose.walking==previous.walking
            ?glm::mix(previous.PilotSticks(),pose.PilotSticks(),t):pose.PilotSticks();
    }
    glm::dvec3 suitVelocity{};
    double lastMotion=0;
    CompanionRecord companion{};
    bool companionPresent=false,acceptsMods=false,acceptsProps=false,acceptsDeckProps=false,acceptsLargeProps=false;
    void FilterMods(PropPose& prop)const{
        if(!acceptsDeckProps && prop.DeckShip()<MaxShips)ClearProp(prop);
        if(!acceptsMods){prop.modMask=0;prop.wornMods={};}
    }
    void Receive(const Pose& update,unsigned sequence,double now,unsigned surfaces){
        previous=pose;pose=update;
        acceptsMods=(surfaces&cosmeticBit)!=0;
        acceptsProps=(surfaces&sharedPropBit)!=0;
        acceptsDeckProps=(surfaces&deckPropBit)!=0;
        acceptsLargeProps=(surfaces&largePropBit)!=0;
        supportsTv=(surfaces&tvBit)!=0;
        supportsDock=(surfaces&dockBit)!=0;
        supportsApproach=(surfaces&approachBit)!=0;
        supportsPlaced=(surfaces&placedBit)!=0;
        supportsHair=(surfaces&hairBit)!=0;
        if(pose.companion>Hybrid::lastForm)pose.companion=0;
        companionPresent=(surfaces&companionBit) && !pose.companion;
        if(!companionPresent)companion={};
        if(previous.style!=pose.style)previous=pose;
        if(previous.mode!=pose.mode || previous.system!=pose.system || previous.body!=pose.body ||
           previous.ragdoll!=pose.ragdoll || previous.sleepSlot!=pose.sleepSlot ||
           glm::length(previous.position-pose.position)>1.e-8)previous=pose;
        // Estimate only continuous suit motion. A host can repeat a guest's
        // pose, or several delayed datagrams can arrive on the same frame.
        // Deck offsets exclude the ship's orbital speed and rotation.
        suitVelocity={};
        if(seq && pose.mode==Pose::Suit && pose.body>=0 && !pose.ragdoll && !pose.sleepSlot &&
           previous.walking==pose.walking && previous.rescuable==pose.rescuable &&
           (!pose.walking || pose.rescuable)){
            const auto delta=pose.walking?glm::dvec3(pose.crew-previous.crew):
                (pose.position-previous.position)*Astronomy::metresPerAu;
            const double elapsed=std::max(now-lastMotion,PoseInterval*double(sequence-seq));
            // Discard discontinuities larger than a suit and long gaps.
            if(elapsed>0 && elapsed<=4*PoseInterval && glm::length(delta)<=1.)
                suitVelocity=delta/elapsed;
            if(delta!=glm::dvec3{} || elapsed>4*PoseInterval)lastMotion=now;
        }else lastMotion=now;
        last=now;seq=sequence;
    }
};
bool Valid(const CarryLinks& links){
    std::array<bool,MaxPlayers> busy{};
    for(unsigned i=0;i<MaxPlayers;++i){
        const auto [carrier,style]=links[i];
        if(style==Carry::None && carrier==MaxPlayers)continue;
        if((style!=Carry::Back && style!=Carry::Shoulder) || carrier>=MaxPlayers ||
           carrier==i || busy[carrier] || busy[i])return false;
        busy[carrier]=busy[i]=true;
    }
    return true;
}
struct Social {
    struct Pair {
        SocialState state{};
        double started=0;
        int system=0,body=-1;
        unsigned walking=0,generation=0;
        SocialState Sample(double now)const{
            auto result=state;
            if(result.serial)result.elapsed=std::max(0.,now-started);
            return result;
        }
    };
    std::array<Pair,MaxPlayers/2> pairs{};
    std::array<unsigned,MaxPlayers> handled{},births{};
    unsigned nextSerial=0,lastSnapshot=0,newBabies=0;
    double received=0,repeatUntil=0;
    SocialIntent command{};
    Pair* Find(unsigned slot){
        for(auto& p:pairs)if(p.state.serial && (p.state.initiator==slot || p.state.partner==slot))return &p;
        return nullptr;
    }
    void Forget(unsigned slot){
        if(auto* pair=Find(slot))*pair={};
        handled[slot]=births[slot]=0;
    }
    static bool Action(SocialAction action){
        return action==SocialAction::HoldHands || action==SocialAction::Kiss || action==SocialAction::Procreate;
    }
    bool Snapshot(SocialFrame& packet,unsigned recipient,double now)const{
        packet.birth=births[recipient];
        unsigned count=0;
        for(const auto& p:pairs)if(p.state.serial){
            if(p.state.status==SocialStatus::Pending && recipient!=p.state.initiator && recipient!=p.state.partner)continue;
            packet.pairs[count++]=p.Sample(now);
        }
        return count || packet.birth;
    }
    void Receive(const SocialFrame& packet,unsigned seq,double now){
        if(seq<=lastSnapshot)return;
        std::array<bool,MaxPlayers> busy{};
        for(const auto& p:packet.pairs)if(p.serial){
            if(!Action(p.action) || (p.status!=SocialStatus::Pending && p.status!=SocialStatus::Active) ||
               p.initiator>=MaxPlayers || p.partner>=MaxPlayers || p.initiator==p.partner ||
               busy[p.initiator] || busy[p.partner] || !(p.elapsed>=0 && p.elapsed<1.e10))return;
            busy[p.initiator]=busy[p.partner]=true;
        }
        for(unsigned i=0;i<pairs.size();++i){
            pairs[i].state=packet.pairs[i];
            pairs[i].started=now-packet.pairs[i].elapsed;
        }
        lastSnapshot=seq;received=now;
        if(packet.birth){
            if(command.birthAck!=packet.birth)++newBabies;
            command.birthAck=packet.birth;
            repeatUntil=now+.6;
        }
    }
};
// A delayed pose can reach the host several metres behind the moving
// capsule. Accept the shaft between its stops, never the full intervening
// volume. Only the main concourse reaches the ring of docking pads.
bool HubInterior(glm::dvec3 p,double low,double high){
    const auto point=HubDeck::Flat(p);
    const auto radius=glm::length(point);
    const auto between=[&](double from,double to){return p.y>from+low && p.y<to+high;};
    if(radius<=HubDeck::wall+.1 && between(HubLift::main,HubLift::main))return true;
    if(!(radius<=HubLift::roomRadius+.1))return false;
    for(double y:{HubLift::promenade,HubLift::command,HubLift::crown})
        if(between(y,y))return true;
    const auto inCar=[&](int car){
        return glm::distance(point,HubLift::centres[car])<=HubLift::radii[car]+.05;
    };
    return (between(HubLift::main,HubLift::command) && inCar(HubLift::central)) ||
           (between(HubLift::command,HubLift::crown) && inCar(HubLift::express));
}
bool SupportsHubCrew(glm::dvec3 p){
    // Include jumping and prone suits. Counter service still uses the
    // tighter ground-floor contract in StationShop::OnDeck.
    return HubInterior(p,.16,3.2);
}
struct Rescue {
    // Host-only state. A flat hull slot can be reused while a carry is active.
    struct Attachment {
        unsigned owner=MaxShips,generation=0;
        double deadline=0;
        glm::dvec3 position{};
        glm::vec3 crew{};
    };
    std::array<Attachment,MaxPlayers> attachments{};
    CarryLinks links{};
    std::array<CarryRequest,MaxPlayers> commands{};
    std::array<std::uint16_t,MaxPlayers> handled{};
    std::array<unsigned,MaxPlayers> offers{};
    unsigned generation=0;

    unsigned Passenger(unsigned carrier)const{
        if(carrier<MaxPlayers)for(unsigned i=0;i<MaxPlayers;++i)
            if(links[i].carrier==carrier)return i;
        return MaxPlayers;
    }
    bool Busy(unsigned player)const{
        return links[player].carrier<MaxPlayers || Passenger(player)<MaxPlayers;
    }
    void Release(unsigned slot){
        const unsigned passenger=links[slot].carrier<MaxPlayers?slot:Passenger(slot);
        if(passenger<MaxPlayers){
            links[passenger]={};
            attachments[passenger]={};
            offers[passenger]=0;
        }
    }
    void Forget(unsigned slot){
        Release(slot);
        offers[slot]=handled[slot]=0;
        commands[slot]={};
    }
    static bool Supported(const ShipState& s,glm::vec3 p){
        if(Station(s.variant))return s.variant==StationHub && SupportsHubCrew(p);
        ExplorerCabin cabin;
        cabin.feet={p.x,p.z};
        cabin.walking=true;cabin.door=s.hatch;cabin.rampFoot=s.rampFoot;
        cabin.ramp=s.ramp;cabin.rampEnabled=s.rampEnabled!=0;
        cabin.carrier=s.carrier!=0;
        cabin.loading=s.GateReady();
        cabin.SetFittings(s.variant,s.fighter,s.carrier);
        cabin.luxury=s.variant<=2?s.variant:0;
        // A floating crew member in the hangar can share a height with
        // reception or engineering, but is still aft of their bulkheads.
        if(cabin.carrier && p.y>2.f && p.y<=CargoGravity::ceiling && CargoDeck::Inside(glm::dvec3(p)))
            return cabin.CanStand(cabin.feet) && p.y<=cabin.HeightLimit(cabin.feet)+.88f;
        if(GrandYacht(s.variant)){
            cabin.grand=true;
            CabinProps::LocateCruiseDeck(cabin,p);
            if(cabin.intermediate){
                const auto& level=CruiseDeck::levels[cabin.intermediate];
                const bool stairs=cabin.intermediate>=5 && CruiseDeck::Stairs(cabin.feet);
                return (stairs || p.y<=level.ceiling) && cabin.CanStand(cabin.feet);
            }
            if(p.y>=GrandDeck::floor-.4f)return p.y<=GrandDeck::ceiling && GrandDeck::CanStand(cabin.feet);
        }
        if(cabin.carrier && p.y>2.f){
            if(p.y>ExplorerCabin::upperCeiling)return false;
            return cabin.AtLift() || (p.y>=ExplorerCabin::upperDeck-.4f &&
                Wayfarer::CanStand(cabin.feet,GrandYacht(s.variant)));
        }
        if(cabin.Inside())return p.y>=ExplorerCabin::deck-.5f && p.y<2.f && cabin.CanStand(cabin.feet);
        if(cabin.CargoFloor(cabin.feet))return p.y>=CargoDeck::ground-.5 && p.y<2.f;
        if(cabin.OnRamp())return std::abs(p.y-cabin.Floor(cabin.feet,s.rampFoot))<3.5f;
        // Outside a parked ship the suit stays in the hull frame until it walks away.
        return s.grounded && glm::length(cabin.feet)<=18.5f && std::abs(p.y+ExplorerCabin::belly)<5.f;
    }
    static bool OnFoot(unsigned i,const Pose& p,const auto& ships,const CabinSeats& seats){
        if(p.mode!=Pose::Suit || !p.rescuable || p.body<0 || seats[i].ship<MaxShips || p.walking>MaxShips)return false;
        if(!p.walking)return p.body!=127;
        const auto& frame=ships[p.walking-1].current;
        const auto& s=frame.ship;
        if(!frame.generation || !s.health || s.system!=p.system || s.body!=p.body || s.pilot==i)return false;
        const auto delta=p.position*Astronomy::metresPerAu-s.position;
        return glm::distance(delta,glm::dmat3(s.axes)*glm::dvec3(p.crew))<=4.+.75*glm::length(s.velocity);
    }
    void Update(const Pose& local,const std::array<Peer,MaxPlayers>& peers,double now,
                const auto& ships,const CabinSeats& seats){
        const auto pose=[&](unsigned i)->const Pose&{return i?peers[i].pose:local;};
        const auto eligible=[&](unsigned i){
            return (!i || (peers[i].seq && now-peers[i].last<=.5)) && OnFoot(i,pose(i),ships,seats);
        };
        const auto compatible=[&](unsigned carrier,unsigned passenger,double metres){
            const auto& a=pose(carrier);
            const auto& b=pose(passenger);
            if(!eligible(carrier) || a.ragdoll || !eligible(passenger) || !b.ragdoll ||
               a.system!=b.system || a.body!=b.body)return false;
            const bool linked=links[passenger].carrier==carrier;
            const bool split=a.walking!=b.walking;
            if(split && (!linked || (a.walking && b.walking)))return false;
            if(!linked && std::any_of(ships.begin(),ships.end(),[&](const auto& entry){
                const auto pilot=entry.current.ship.pilot;
                return pilot==carrier || pilot==passenger;
            }))return false;
            const auto distance=!split && a.walking?double(glm::distance(a.crew,b.crew)):
                glm::distance(a.position,b.position)*Astronomy::metresPerAu;
            if(distance>metres)return false;
            auto& prior=attachments[passenger];
            const unsigned owner=a.walking?unsigned(a.walking-1):prior.owner;
            if(owner<MaxShips){
                const auto& frame=ships[owner].current;
                const auto& s=frame.ship;
                if(!frame.generation || !s.health || s.system!=a.system || s.body!=a.body ||
                   (b.walking && b.walking!=owner+1))return false;
                if(prior.owner<MaxShips && (prior.owner!=owner || prior.generation!=frame.generation))return false;
                if(a.walking && !Supported(s,a.crew))return false;
                // A shoulder carry can put the passenger above a normal walking pose.
                if(!linked && !Supported(s,b.crew))return false;
                if(linked && prior.owner==MaxShips){
                    // A new attachment from the surface must start beside a grounded hatch.
                    const bool atHatch=std::abs(a.crew.x)<=3.25f && a.crew.z>=-16.f &&
                                       a.crew.z<=ExplorerCabin::sill+.5f;
                    const bool loading=s.carrier && s.GateReady() && CargoDeck::OnRamp(a.crew);
                    if(!s.grounded || (!atHatch && !loading))return false;
                }
                if(!a.walking && !s.grounded)return false;
                if(split){
                    // The passenger echoes the carrier's frame one round trip later.
                    if(!s.grounded || (prior.deadline && now>prior.deadline))return false;
                    if(!prior.deadline)prior.deadline=now+.75;
                }
                prior.generation=frame.generation;
            }else if(split)return false;
            if(linked && (prior.owner<MaxShips && a.walking?
                glm::distance(prior.crew,a.crew)>10.f:
                glm::distance(prior.position,a.position)*Astronomy::metresPerAu>10.))return false;
            if(!split)prior.deadline=0;
            prior.owner=(a.walking || split)?owner:MaxShips;
            prior.position=a.position;
            prior.crew=a.crew;
            return true;
        };
        for(unsigned i=0;i<MaxPlayers;++i){
            // The carried client's pose trails the carrier by a round trip.
            // Tolerate a running stride, but break a link after a teleport.
            if(links[i].carrier<MaxPlayers && !compatible(links[i].carrier,i,10.))Release(i);
            if(!eligible(i) || !pose(i).ragdoll)offers[i]=0;
            else if(!offers[i])offers[i]=++generation;
        }
        for(unsigned i=0;i<MaxPlayers;++i){
            const auto& action=commands[i];
            if(handled[i]==action.serial)continue;
            handled[i]=action.serial;
            if(action.style==Carry::None){Release(i);continue;}
            const unsigned target=action.passenger;
            if((action.style!=Carry::Back && action.style!=Carry::Shoulder) ||
               target>=MaxPlayers || target==i || !action.offer || action.offer!=offers[target])continue;
            auto& link=links[target];
            if(link.carrier==i)link.style=action.style;
            else if(link.carrier==MaxPlayers && Passenger(i)==MaxPlayers &&
                    compatible(i,target,CarryReachMetres))
                link={std::uint8_t(i),action.style};
        }
    }
};
struct DockTrack {
    DockPose current{},previous{};
    double received=0,interval=PoseInterval;
    DockPose Sample(double now)const{
        const float t=float(std::clamp((now-received)/interval,0.,1.));
        auto result=current;
        result.offset=glm::mix(previous.offset,current.offset,t);
        result.rotation=glm::slerp(previous.rotation,current.rotation,t);
        return result;
    }
    void Update(const DockPose& next,double now){
        // A host can broadcast a pilot's last sample more than once. Do not
        // restart interpolation or jump to its endpoint on a repeat.
        if(current.token==next.token && current.target==next.target && current.generation==next.generation){
            if(current.offset==next.offset && current.rotation==next.rotation)return;
            previous=Sample(now);
            interval=std::clamp(now-received,PoseInterval,2*PoseInterval);
        }else{
            previous=next;
            interval=PoseInterval;
        }
        current=next;
        received=now;
    }
};
struct PulseChannel {
    double readyAt=0,firedAt=0;
    PulseEvent event{};
    PulseEvent Recent(double now)const{
        if(!event.id || now-firedAt>=PulseLifetime)return {};
        auto copy=event;
        copy.pulse.age=float(std::max(0.,now-firedAt));
        return copy;
    }
    void Receive(const PulseEvent& next,unsigned owner,double now,bool turret){
        const auto& pulse=next.pulse;
        if(next.id>event.id && pulse.owner==owner && pulse.turret==turret &&
           pulse.target<=MaxShips && pulse.age>=0 && pulse.age<PulseLifetime &&
           ValidTransform(pulse.start,pulse.axes) && glm::distance(pulse.start,pulse.end)<=PulseRange+.01){
            event=next;
            firedAt=now-pulse.age;
        }
    }
};
struct ShipRecord {
    ShipFrame current{};
    ShipCollision::Previous sweepStart{};
    bool moved=false,impactPending=false;
    HullLabel label{};
    CardStatus cards{};
    DockStatus dock{};
    DockTrack approach{};
    double dockUntil=0;
    bool Allows(unsigned player)const{
        const unsigned id=current.ship.owner;
        return cards.Allows(id,player) || (player<MaxPlayers && dock.phase==DockPhase::Linked &&
            ShipPlayer(dock.Other(id))==player);
    }
    double offerUntil=0;
    ShipState previous{};
    unsigned seq=0;
    double received=0;
    unsigned lastFire=0,lossGeneration=0;
    HubMark mark{};
    PulseChannel primary{},turret{},starboard{};
    PulseChannel& Battery(unsigned i){return i?starboard:turret;}
    void Update(const ShipFrame& next,unsigned sequence,double now,const DockPose* visual=nullptr){
        if(current.generation!=next.generation){primary={};turret={};starboard={};lastFire=0;cards={};dock={};offerUntil=0;label={};mark={};}
        const bool continuous=current.generation==next.generation && current.authority==next.authority &&
            current.ship.pilot==next.ship.pilot &&
            current.ship.body==next.ship.body && current.ship.system==next.ship.system &&
            current.ship.InPassage()==next.ship.InPassage() && current.ship.Warping()==next.ship.Warping();
        previous=continuous?current.ship:next.ship;
        if(!continuous){
            sweepStart=ShipCollision::Previous(next.ship);
            moved=false;
        }else moved|=current.ship.position!=next.ship.position || current.ship.axes!=next.ship.axes;
        if(current.generation!=next.generation)impactPending=false;
        if(current.ship.impactSerial!=next.ship.impactSerial)impactPending=true;
        if(approach.current.token && (!continuous || !visual))approach={};
        if(visual)approach.Update(*visual,now);
        current=next;
        seq=sequence;
        received=now;
    }
    void Assign(unsigned pilot){
        current.ship.pilot=pilot;
        current.ship.warp=0;
        approach={};
        ++current.authority;
        previous=current.ship;
        seq=0; // The new pilot has a different source sequence.
        lastFire=0;
    }
    ShipState Sample(unsigned self,double now)const{
        auto ship=current.ship;
        if(ship.pilot==self || (ShipPlayer(ship.owner)==self && ship.pilot==MaxPlayers))return ship;
        const double t=std::clamp((now-received)/PoseInterval,0.,1.);
        if(ship.InPassage()){
            // Preserve the exact intersection and axis. Interpolate only
            // the traversal clock while both samples are in the throat.
            auto path=WormholePassage::Unpack(ship.orbitNormal);
            path.fraction=glm::mix(WormholePassage::Unpack(previous.orbitNormal).fraction,path.fraction,t);
            ship.orbitNormal=path.Pack();
        }else ship.position=glm::mix(previous.position,ship.position,t);
        ship.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(previous.axes),glm::quat_cast(ship.axes),float(t)));
        ship.hatch=glm::mix(previous.hatch,ship.hatch,float(t));
        ship.ramp=glm::mix(previous.ramp,ship.ramp,float(t));
        if(ship.variant==EnduranceHull){
            const int delta=std::int16_t(ship.rotor.phase-previous.rotor.phase);
            ship.rotor.phase=std::uint16_t(previous.rotor.phase+std::lround(delta*t));
            ship.rotor.rate=std::uint16_t(std::lround(glm::mix(double(previous.rotor.rate),double(ship.rotor.rate),t)));
        }
        return ship;
    }
};
// A detached suit sees an interpolated hull from a different 20 Hz packet.
// Permit skew only along its velocity and for at most three packets. An
// unrelated, stationary or inconsistent sample uses the raw world position.
glm::dvec3 AirlockPoint(const Pose& p,const ShipState& s){
    const auto inverse=glm::transpose(glm::dmat3(s.axes));
    const auto measured=inverse*(p.position*Astronomy::metresPerAu-s.position);
    if(p.walking || s.grounded || p.hatch!= -float(s.owner+1))return measured;
    const auto velocity=inverse*s.velocity;
    const double speed2=glm::dot(velocity,velocity);
    if(speed2<1.)return measured;
    const auto delta=measured-glm::dvec3(p.crew);
    const double shift=glm::dot(delta,velocity)/speed2;
    if(std::abs(shift)>3.*PoseInterval || glm::length(delta-velocity*shift)>.35)return measured;
    return measured-velocity*shift;
}
bool InReach(const Pose& p,const ShipState& s,bool helm){
    if(Station(s.variant) || p.mode!=Pose::Suit || p.system!=s.system || p.body!=s.body)return false;
    const auto local=AirlockPoint(p,s);
    const bool aboard=p.walking==s.owner+1;
    // For a moving ship use the attached suit's hull coordinates. Its world
    // sample and the pilot's can be several network frames apart.
    if(aboard && glm::distance(local,glm::dvec3(p.crew))>4.+.75*glm::length(s.velocity))return false;
    const auto point=aboard?glm::dvec3(p.crew):local;
    if(helm && aboard && GrandYacht(s.variant) && point.y>=GrandDeck::floor && point.y<GrandDeck::ceiling)
        return GrandDeck::Controls({float(point.x),float(point.z)});
    if(helm)return aboard && PilotSeat::InReach(glm::vec3(point),!s.gravity);
    return std::abs(point.x)<3 && std::abs(point.y)<4 && point.z>=-15.5 && point.z< -1.8;
}
#ifdef RENDER_STEAMWORKS
struct SteamLink {
    bool accept=false;
    Token target=0,invite=0;
    STEAM_CALLBACK(SteamLink,Request,SteamNetworkingMessagesSessionRequest_t);
    STEAM_CALLBACK(SteamLink,JoinGame,GameRichPresenceJoinRequested_t);
};
void SteamLink::Request(SteamNetworkingMessagesSessionRequest_t* event){
    const auto& from=event->m_identityRemote;
    if((accept || from.GetSteamID64()==target) && SteamFriends()->HasFriend(from.GetSteamID(),k_EFriendFlagImmediate))
        SteamNetworkingMessages()->AcceptSessionWithUser(from);
}
void SteamLink::JoinGame(GameRichPresenceJoinRequested_t* event){
    std::string_view s(event->m_rgchConnect);
    Token id=0;
    if(s.starts_with("--steam-join ") && Number(s.substr(13),id) && id==event->m_steamIDFriend.ConvertToUint64())
        invite=id;
}
#endif
}
struct Session::State {
    SOCKET socket=INVALID_SOCKET;
    bool host=false,dedicated=false,steam=false,loopbackOnly=false;
    bool sandboxMarket=false;
    LookFormat serverLook=LookFormat::Plain;
    unsigned short port=0;
    Address server{};
    Token nonce=0,ticket=0;
    unsigned self=0,sequence=0,clockSeq=0,nextOccupant=1,pingSeq=0;
    double lastSend=0,lastServer=0,epoch=0,fleetSampleTime=0;
    StationClock stationClock;
    int rate=-1;
    std::array<Peer,MaxPlayers> peers{};
    Rescue rescue;
    Social social;
    CabinSeats seats{};
    ShipInput input{};
    unsigned nextOffer=0;
    double handoffUntil=0;
    unsigned hatchAck=0,gravityAck=0,rampAck=0,dockAck=0;
    std::array<FleetRecord,MaxPlayers> fleets{};
    std::array<PlacedArchive,MaxPlayers> placed{};
    std::array<unsigned,MaxPlayers> placedChanges{},nextPlacedOwner{};
    std::array<std::array<PlacedCursor,MaxPlayers>,MaxPlayers> placedCursors{};
    std::array<ShipRecord,MaxShips> ships{};
    double nextNames=0;
    void ReceiveNames(unsigned player,const NamePage& page){
        unsigned index=0;
        for(auto mask=page.mask;mask;mask&=mask-1){
            auto& record=ships[ShipId(player,std::countr_zero(mask))];
            const auto& label=page.labels[index++];
            if(!label.generation || label.generation!=record.current.generation ||
               label.revision<=record.label.revision)continue;
            const auto text=label.Text();
            if(!ValidShipName(text) || std::any_of(label.bytes.begin()+text.size(),label.bytes.end(),
                                                  [](char c){return c!=0;}))continue;
            record.label=label;
            if(host)nextNames=0;
        }
    }
    // Keep IDs in slot order for the renderer's merge. Only membership is
    // cached. Pilot, access cards and interpolated poses are read live.
    static_assert(MaxShips<=256);
    mutable std::array<std::uint8_t,MaxShips> activeIds{};
    mutable unsigned activeCount=0;
    mutable bool membershipChanged=true;
    std::span<const std::uint8_t> ActiveShipIds()const{
        if(membershipChanged){
            activeCount=0;
            for(unsigned i=0;i<MaxShips;++i)
                if(ships[i].current.generation)activeIds[activeCount++]=std::uint8_t(i);
            membershipChanged=false;
        }
        return {activeIds.data(),activeCount};
    }
    void ClearShip(unsigned id){
        if(host && ships[id].dock.token)ReleaseDock(ships[id].dock);
        if(Station(ships[id].current.ship.variant))ReleaseChildren(id);
        if(ships[id].current.generation)membershipChanged=true;
        clubs.erase(id);
        ships[id]={};
    }
    void StoreShip(unsigned id,const ShipFrame& frame,unsigned seq,double now,const DockPose* visual=nullptr){
        if(!ships[id].current.generation)membershipChanged=true;
        ships[id].Update(frame,seq,now,visual);
    }
    std::array<ShipFrame,MaxShips> outgoing{};
    std::array<unsigned,MaxShips> outgoingParent{};
    DockPose outgoingApproach{};
    unsigned miningShip=MaxShips;
    MineField::SurveyPose miningSurvey{};
    MineField::Stock stock{};
    unsigned stockSeq=0;
    std::array<PlayerSnapshot,MaxPlayers> playerSnapshots{};
    std::array<ShipInput,MaxPlayers> requests{};
    bool PressureLocked(const ShipState& hull)const{
        return Submersible(hull.variant) && immersionCheck && immersionCheck(hull,epoch);
    }
    #include "ServerDocking.inl"
    std::map<unsigned,TvRoom> televisions;
    unsigned tvSerial=0;
    double nextTvBroadcast=0;
    TvLink viewer;
    TvRoom pendingTv;
    unsigned TvShip(unsigned slot,double now)const;
    void ReceiveTv(unsigned slot,const Message& m,double now);
    void SyncTv(double now);
    std::map<unsigned,ClubRoom> clubs;
    TvVisit clubVisit{};
    std::vector<int> clubPending;
    unsigned clubSerial=0,clubSequence=0;
    double clubRetry=0;
    bool ApplyClub(unsigned slot,unsigned owner,int command,double now);
    void ReceiveClub(unsigned slot,const Message& m,double now);
    void SyncClub(double now);
    static_assert(MaxPlayers==Lounge::players);
    std::map<unsigned,Lounge::Table> tables;
    std::mt19937 tableRandom{std::random_device{}()};
    Lounge::View tableView;
    Lounge::Request pendingPlay;
    unsigned tableSerial=0,tableSequence=0;
    double nextTableSync=0;
    struct TableFrame {
        Lounge::View view;
        unsigned sequence=0;
        double expires=0,stop=0;
        bool focused=false;
    };
    std::map<unsigned,TableFrame> tableScenes;
    void RecordTable(const Lounge::View& v,unsigned seq,double now,double remaining,bool focused);
    bool CanWatchTable(unsigned slot,const Lounge::View& v)const;
    struct SurfaceTables{
        std::array<unsigned char,MaxShips> ids;
        unsigned count=0;
        bool indexed=false;
    };
    unsigned NearTable(unsigned slot,unsigned& generation,SurfaceTables& surface)const;
    void Tables(double now,unsigned actor=MaxPlayers,Lounge::Request request={});
    ActionIntent action{};
    double repeatActionUntil=0;
    HubOrder hubOrder{};
    double repeatHubUntil=0;
    TurretOrder turretOrder{};
    double repeatTurretUntil=0;
    std::vector<RecentAction> effects;
    // Keep the storage between actions, rebuilding targets from live host state.
    std::vector<Visitor> actionSuits,actionVehicles;
    std::vector<ShipState> actionHulls;
    std::span<const ShipState> ActionShips(int system,int body){
        actionHulls.clear();
        for(unsigned id:ActiveShipIds()){
            const auto& ship=ships[id].current.ship;
            if(ship.system==system && ship.body==body && ship.health>0)actionHulls.push_back(ship);
        }
        return actionHulls;
    }
    unsigned fireSerial=0,eventSerial=0;
    double repeatFireUntil=0;
    unsigned fireOwner=MaxShips,fireGeneration=0,fireAuthority=0;
    TcpChat chat;
    struct Account {
        unsigned playSerial=0;
        double nextPlay=0,tableVisibleUntil=0;
        Lounge::Result playResult=Lounge::Result::Ok;
        MineField::Field deposits;
        double minedAt=0;
        Economy::Wallet wallet{};
        Economy::Receipt last{};
        unsigned wardrobe=0;
        std::uint8_t outfit=0;
        bool moderator=false;
        int soldItem=-1;
        std::array<unsigned,VehiclesPerPlayer> soldHulls{};
    };
    std::array<Account,MaxPlayers> accounts{};
    Economy::Order pendingTrade{};
    Economy::Receipt localSale{};
    unsigned tradeSerial=0;
    Economy::Receipt Exchange(unsigned seller,const Economy::Order& order);
    bool StartTrade(Economy::Order order);
    void FinishTrade(const Economy::Receipt& receipt);
    bool MarketChat(const std::string& command,const std::string& arg);
    Wildlife::View wildlife;
    Wildlife::World<MaxPlayers> world;
    double nextSurvey=0,nextAnimals=0;
    unsigned animalSequence=0;
#ifdef RENDER_STEAMWORKS
    std::unique_ptr<SteamLink> link;
#endif
    ~State(){
        chat.Close();
        if(socket!=INVALID_SOCKET){closesocket(socket);WSACleanup();}
#ifdef RENDER_STEAMWORKS
        if(link){SteamFriends()->SetRichPresence("connect",nullptr);link.reset();SteamAPI_Shutdown();}
#endif
    }
    bool Open(unsigned short bindPort,bool loopback,bool listen=false){
        WSADATA data{};
        if(WSAStartup(MAKEWORD(2,2),&data))return false;
        socket=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(socket==INVALID_SOCKET){WSACleanup();return false;}
        // Have TCP choose an available port first. A recently closed chat
        // can still occupy a port that UDP considers free on a rapid rehost.
        if(listen && !chat.Listen(bindPort,loopback))return false;
        sockaddr_in addr{};
        addr.sin_family=AF_INET;addr.sin_port=htons(bindPort);
        addr.sin_addr.s_addr=htonl(loopback?INADDR_LOOPBACK:INADDR_ANY);
        u_long nonblocking=1;
        BOOL exclusive=TRUE;
        setsockopt(socket,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<char*>(&exclusive),sizeof(exclusive));
        if(ioctlsocket(socket,FIONBIO,&nonblocking) || bind(socket,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)))return false;
        const int bufferSize=256*1024;
        setsockopt(socket,SOL_SOCKET,SO_RCVBUF,reinterpret_cast<const char*>(&bufferSize),sizeof(bufferSize));
        int bytes=sizeof(addr);
        if(getsockname(socket,reinterpret_cast<sockaddr*>(&addr),&bytes))return false;
        port=ntohs(addr.sin_port);
        return true;
    }
    void Send(const Address& to,const Message& m){
        int size=m.Size();
#ifdef RENDER_STEAMWORKS
        if(steam){
            SteamNetworkingIdentity user;user.SetSteamID64(to.steam);
            const int flags=(m.kind==FleetNotice || m.kind==PartyChat)?
                k_nSteamNetworkingSend_Reliable:k_nSteamNetworkingSend_UnreliableNoNagle;
            SteamNetworkingMessages()->SendMessageToUser(user,&m,size,flags,1);
            return;
        }
#endif
        sendto(socket,reinterpret_cast<const char*>(&m),size,0,reinterpret_cast<const sockaddr*>(&to.ip),sizeof(to.ip));
    }
    bool CompanionVisible(unsigned player,double now)const{
        const auto& record=peers[player].companion;
        const auto& p=record.current.pose;
        if(!p.form || (player!=self && (now-record.received>.6 || now-peers[player].last>.6)))return false;
        if(!p.walking)return true;
        // A reused hull slot must never inherit its previous occupant's companion.
        const auto& frame=ships[p.walking-1].current;
        return frame.generation && frame.generation==record.current.generation && frame.ship.health>0 &&
               frame.ship.body==p.body && frame.ship.system==p.system;
    }
    unsigned ObjectMask(unsigned player,double now)const{
        return fleets[player].mask|(CompanionVisible(player,now)?companionBit:0u);
    }
    bool SocialReady(unsigned id,SocialAction action,double now)const{
        if(id>=MaxPlayers || (!id && dedicated))return false;
        const auto& peer=peers[id];
        const auto& p=peer.pose;
        if(id!=self && (!peer.seq || now-peer.last>.5))return false;
        if(!Rescue::OnFoot(id,p,ships,seats) || p.ragdoll || rescue.Busy(id) || p.companion ||
           p.controls.target<MaxPlayers || (p.prop.model>=0 && p.prop.driver==id))return false;
        if(action!=SocialAction::HoldHands && p.style!=unsigned(AstronautMesh::Style::Man) &&
           p.style!=unsigned(AstronautMesh::Style::Woman))return false;
        if(p.walking && !Rescue::Supported(ships[p.walking-1].current.ship,p.crew))return false;
        for(const auto& e:ships)if(e.current.ship.pilot==id)return false;
        for(const auto& fleet:fleets)if(fleet.mask)
            for(const auto& v:fleet.vehicles)if(v.model>=0 && (v.driver==id || v.childSeat==id+1))return false;
        return true;
    }
    bool Nearby(unsigned first,unsigned second,SocialAction action,double now,bool active=false)const{
        if(first==second || !Social::Action(action) || !SocialReady(first,action,now) ||
           !SocialReady(second,action,now))return false;
        if(action==SocialAction::Procreate && (social.births[first] || CompanionVisible(first,now)))return false;
        const auto& a=peers[first].pose;
        const auto& b=peers[second].pose;
        if(a.system!=b.system || a.body!=b.body || a.walking!=b.walking)return false;
        // Linked walkers can be one round trip apart while the leader is moving.
        const double reach=active && action==SocialAction::HoldHands?4.:SocialReachMetres;
        return (a.walking?double(glm::distance(a.crew,b.crew)):
                glm::distance(a.position,b.position)*Astronomy::metresPerAu)<=reach;
    }
    bool StillTogether(const Social::Pair& pair,double now)const{
        const auto& p=pair.state;
        if(!Nearby(p.initiator,p.partner,p.action,now,p.status==SocialStatus::Active))return false;
        const auto& a=peers[p.initiator].pose;
        return a.system==pair.system && a.body==pair.body && a.walking==pair.walking &&
               (!a.walking || ships[a.walking-1].current.generation==pair.generation);
    }
    bool ApplySocial(unsigned actor,const SocialIntent& request,double now){
        if(request.birthAck==social.births[actor])social.births[actor]=0;
        if(request.order<=social.handled[actor])return false;
        social.handled[actor]=request.order; // Rejected clicks cannot become valid later.
        const auto target=request.target;
        if(target>=MaxPlayers || target==actor || !request.occupant ||
           request.occupant!=(target?peers[target].occupant:1u))return false;
        auto* pair=social.Find(actor);
        if(request.verb==SocialVerb::Invite){
            if(pair || social.Find(target) || !Nearby(actor,target,request.action,now))return false;
            for(auto& entry:social.pairs)if(!entry.state.serial){
                const auto& a=peers[actor].pose;
                if(!++social.nextSerial)++social.nextSerial;
                entry.state={request.action,SocialStatus::Pending,actor,target,social.nextSerial};
                entry.started=now;entry.system=a.system;entry.body=a.body;entry.walking=a.walking;
                entry.generation=a.walking?ships[a.walking-1].current.generation:0;
                return true;
            }
            return false;
        }
        if(!pair || pair->state.serial!=request.serial || social.Find(target)!=pair)return false;
        if(request.verb==SocialVerb::Cancel){*pair={};return true;}
        if(pair->state.partner!=actor || pair->state.status!=SocialStatus::Pending)return false;
        if(request.verb==SocialVerb::Decline){*pair={};return true;}
        if(request.verb!=SocialVerb::Accept || now-pair->started>=SocialRequestSeconds ||
           !StillTogether(*pair,now))return false;
        pair->state.status=SocialStatus::Active;
        pair->started=now;
        return true;
    }
    bool SubmitSocial(SocialVerb verb,unsigned target,unsigned serial,SocialAction action=SocialAction::None){
        const double now=Now();
        if(verb==SocialVerb::Invite){
            if(social.Find(self) || social.Find(target) || !Nearby(self,target,action,now))return false;
        }else{
            const auto* pair=social.Find(self);
            if(!pair || (serial && pair->state.serial!=serial))return false;
            const auto& p=pair->state;
            if(verb!=SocialVerb::Cancel && (p.status!=SocialStatus::Pending || self!=p.partner))return false;
            serial=p.serial;target=self==p.partner?p.initiator:p.partner;
        }
        auto& c=social.command;
        c={c.order+1,serial,target?peers[target].occupant:1u,c.birthAck,target,verb,action};
        if(host)return ApplySocial(self,c,now);
        social.repeatUntil=now+1.;
        return true;
    }
    void UpdateSocial(double now){
        for(auto& pair:social.pairs){
            const auto& p=pair.state;
            if(!p.serial)continue;
            if(!StillTogether(pair,now)){pair={};continue;}
            const double elapsed=now-pair.started;
            if(p.status==SocialStatus::Pending){
                if(elapsed>=SocialRequestSeconds)pair={};
            }else if(p.action==SocialAction::Kiss && elapsed>=KissSeconds)pair={};
            else if(p.action==SocialAction::Procreate && elapsed>=ProcreateSeconds){
                social.births[p.initiator]=p.serial;
                pair={};
            }
        }
    }
    void ReceiveCompanion(const Message& m,double now){
        auto& peer=peers[m.slot];
        if(!peer.companionPresent || m.seq!=peer.seq || m.seq<=peer.companion.sequence || now-peer.last>.6)return;
        const auto frame=m.Get<CompanionFrame>();
        if(Valid(frame.pose) && bool(frame.generation)==bool(frame.pose.walking))
            peer.companion.Receive(frame,m.seq,now);
    }
    void SendObjects(const Address& to,Message& m,unsigned player,unsigned mask){
        if(mask&companionBit){
            m.kind=host?CompanionSnapshot:CompanionUpdate;
            m.slot=player;m.Set(peers[player].companion.current);Send(to,m);
        }
        auto& fleet=fleets[player];
        for(unsigned page=0;page<2;++page){
            if(!((fleet.mask>>(page*PageSlots))&((1u<<PageSlots)-1)))continue;
            FleetPage packet{};
            packet.page=page;
            std::copy_n(fleet.vehicles.begin()+page*PageSlots,PageSlots,packet.vehicles.begin());
            for(auto& v:packet.vehicles)peers[host?m.recipient:0].FilterMods(v);
            m.kind=host?FleetSnapshot:FleetUpdate;
            m.slot=player;m.Set(packet);Send(to,m);
        }
        if(fleet.mask){
            const auto& wheels=fleet.BroadcastWheels(m.seq);
            if(wheels.mask){
                m.kind=host?WheelSnapshot:WheelUpdate;
                m.slot=player;m.Set(wheels);Send(to,m);
            }
        }
    }
    void ForgetPlaced(unsigned owner){
        if(!placed[owner].items.empty())++placedChanges[owner];
        placed[owner]={};
        placedCursors[owner]={};
        for(auto& dest:placedCursors)dest[owner]={};
    }
    unsigned PlacedOccupant(unsigned owner)const{
        // The ticket authenticates uploads. Forwarded snapshots also pin
        // their source player so delayed pages cannot cross slot reuse.
        return owner?peers[owner].occupant:1u;
    }
    void CommitPlaced(unsigned owner,unsigned version){
        auto& archive=placed[owner];
        archive.Commit(version);
        ++placedChanges[owner];
        // Moving cabin cargo can change faster than a large snapshot can
        // cross the link. Finish the in-flight revision, then skip directly
        // to the latest one. Slow peers share the old storage without copies.
        std::shared_ptr<const std::vector<PropPose>> previous;
        for(auto& dest:placedCursors){
            auto& cursor=dest[owner];
            if(!cursor.revision || cursor.complete || cursor.revision!=archive.prior)continue;
            if(!previous)previous=std::make_shared<std::vector<PropPose>>(std::move(archive.staging));
            cursor.sending=previous;
        }
        archive.staging.clear();
    }
    void SendPlaced(unsigned dest,const Address& to,Message m,double now){
        if(!peers[dest].supportsPlaced)return;
        // One datagram per peer per pose interval, round-robin across
        // owners. Keep several pages in flight while waiting for ACKs.
        for(unsigned i=0;i<(host?MaxPlayers:1u);++i){
            const unsigned owner=host?nextPlacedOwner[dest]++%MaxPlayers:self;
            const auto& archive=placed[owner];
            if(owner==dest || !archive.revision)continue;
            auto& cursor=placedCursors[dest][owner];
            if(cursor.sending && (archive.items.empty() || now-cursor.progress>2.))cursor={};
            const auto& items=cursor.sending?*cursor.sending:archive.items;
            const unsigned total=unsigned(items.size());
            if(!cursor.sending && cursor.revision!=archive.revision){
                const bool reuse=cursor.complete && cursor.revision==archive.prior && archive.common;
                cursor={};
                cursor.revision=archive.revision;
                cursor.progress=now;
                if(reuse){
                    cursor.base=archive.prior;
                    cursor.prefix=cursor.next=std::min(total-1,archive.common);
                }
            }
            if(cursor.complete)continue;
            if(cursor.retry && now>=cursor.retry){
                cursor.next=cursor.acked?cursor.acked:cursor.prefix;
                cursor.retry=0;
            }
            if(cursor.next>=total && cursor.retry)continue;
            PlacedPage page{};
            page.header={host?PlacedOccupant(owner):0u,cursor.revision,total,cursor.next,cursor.base,cursor.prefix};
            const auto count=page.header.Count();
            if(count)std::copy_n(items.begin()+cursor.next,count,page.items.begin());
            m.kind=host?PlacedSnapshot:PlacedUpdate;
            m.slot=owner;m.Set(page);Send(to,m);
            cursor.next+=count;
            if(!cursor.retry)cursor.retry=now+.3;
            break;
        }
    }
    void AckPlaced(unsigned dest,const Message& m,double now){
        const auto h=m.Get<PlacedHeader>();
        auto& cursor=placedCursors[dest][m.slot];
        const auto total=cursor.sending?cursor.sending->size():placed[m.slot].items.size();
        if(!h.revision || h.revision!=cursor.revision || h.occupant!=(host?PlacedOccupant(m.slot):0u) ||
           h.total!=total || h.offset>cursor.next || h.offset>h.total)return;
        if(h.offset>cursor.acked){cursor.acked=h.offset;cursor.retry=now+.3;cursor.progress=now;}
        if(h.offset==h.total){cursor.complete=true;cursor.sending.reset();}
    }
    bool AcceptPlaced(unsigned owner,PropPose& prop,unsigned index)const{
        if(!ValidPlaced(prop))return false;
        const auto& models=chat.Props();
        const auto custom=size_t(prop.model-SharedProp::first);
        if(SharedProp::IsId(prop.model) && custom>=models.size())return false;
        const auto id=prop.DeckShip();
        if(!host){
            if(id==MaxShips)return true;
            // A joining player can receive the archive before the hull.
            // Wait for that generation before publishing the new revision.
            return prop.seed==(ShipPlayer(id)==self?input.spawned[ShipSlot(id)]:ships[id].current.generation);
        }
        if(id==MaxShips){
            Pose placement{};
            placement.prop=prop;
            return AllowProp(owner,placement,peers[owner].pose);
        }
        if(!FollowDeck(prop))return false;
        const auto& entry=ships[id];
        if(entry.current.ship.variant==StationHub){
            // A public deck grants no pilot/keycard rights. Only stationary
            // fixtures in the walkable part of the pressure vessel are valid.
            const glm::dvec3 half(custom<models.size()?chat.PropHalfSize(custom):Fleet::models[prop.model].halfSize);
            if(prop.velocity!=glm::vec3(0) || !CabinProps::HubContained(prop.position,glm::dmat3(prop.axes),half))return false;
            const auto& p=peers[owner].pose;
            if(p.walking==id+1 && StationShop::OnDeck(p.crew) && !p.ragdoll && !rescue.Busy(owner) &&
               Rescue::OnFoot(owner,p,ships,seats) &&
               CabinProps::HubFits(p.crew,prop.position,glm::dmat3(prop.axes),half))return true;
            // Packing an earlier item or walking away may change the array
            // index. Compare the stable serial and transform in that case.
            const auto same=[&](const PropPose& old){
                return old.driver==prop.driver && old.seed==prop.seed && old.model==prop.model &&
                       glm::distance(old.position,prop.position)<.003 && old.axes==prop.axes;
            };
            const auto& prior=placed[owner].items;
            return same(p.prop) || (index<prior.size() && same(prior[index])) ||
                   std::any_of(prior.begin(),prior.end(),same);
        }
        if(!entry.Allows(owner)){
            const auto& prior=placed[owner].items;
            if(index>=prior.size())return false;
            const auto& last=prior[index];
            return prop.model==last.model && prop.seed==last.seed && prop.driver==last.driver &&
                   prop.position==last.position && prop.axes==last.axes;
        }
        const glm::dvec3 half(custom<models.size()?chat.PropHalfSize(custom):Fleet::models[prop.model].halfSize);
        return CabinProps::Contained(CabinProps::Layout(entry.current.ship,glm::vec3(prop.position)),
                                     prop.position,glm::dmat3(prop.axes),half);
    }
    void ReceivePlaced(const Address& from,const Message& m){
        const unsigned owner=m.slot;
        auto page=m.Get<PlacedPage>();
        auto& h=page.header;
        auto& archive=placed[owner];
        if(h.occupant!=(host?0u:PlacedOccupant(owner)) || (!host && !h.occupant) ||
           h.revision<archive.revision || h.revision<archive.receiving)return;
        if(h.revision!=archive.revision){
            if(h.revision!=archive.receiving){
                if(h.offset!=h.prefix || h.prefix>archive.items.size() ||
                   (h.prefix && h.base!=archive.revision))return;
                archive.staging.assign(archive.items.begin(),archive.items.begin()+h.prefix);
                archive.receiving=h.revision;
                archive.total=h.total;
            }
            if(h.total!=archive.total)return;
            if(h.offset==archive.staging.size()){
                const auto count=h.Count();
                for(unsigned i=0;i<count;++i)if(!AcceptPlaced(owner,page.items[i],h.offset+i))return;
                archive.staging.insert(archive.staging.end(),page.items.begin(),page.items.begin()+count);
                if(archive.staging.size()==h.total){
                    CommitPlaced(owner,h.revision);
                }
            }
        }
        h.offset=h.revision==archive.revision?h.total:unsigned(archive.staging.size());
        Message reply{};
        reply.kind=PlacedAck;reply.nonce=m.nonce;reply.ticket=m.ticket;
        reply.slot=owner;reply.recipient=host?owner:0u;
        reply.Set(h);Send(from,reply);
    }
    int Read(Address& from,Message& m){
#ifdef RENDER_STEAMWORKS
        if(steam){
            SteamNetworkingMessage_t* packet=nullptr;
            if(SteamNetworkingMessages()->ReceiveMessagesOnChannel(1,&packet,1)!=1)return -1;
            int n=packet->m_cbSize;
            from.steam=packet->m_identityPeer.GetSteamID64();
            if(n>0 && n<=int(sizeof(m)))std::memcpy(&m,packet->m_pData,n);
            packet->Release();return n;
        }
#endif
        int bytes=sizeof(from.ip);
        return recvfrom(socket,reinterpret_cast<char*>(&m),sizeof(m),0,reinterpret_cast<sockaddr*>(&from.ip),&bytes);
    }
    void Forget(unsigned slot){
        for(auto& [key,table]:tables){
            auto& v=table.game;
            v.joined&=~(1u<<slot);
            if(v.waiting && (v.playing&(1u<<slot)))v.folded|=1u<<slot;
        }
        DepartFleet(slot);
        party.ack[slot]=0;
        accounts[slot]={};
        for(auto& [id,room]:televisions)if(room.state.controller==slot){
            room.state.controller=MaxPlayers;
            room.state.revision=++tvSerial;
        }
        world.Forget(slot);
        std::erase_if(effects,[&](const auto& e){
            const auto& effect=e.result.effect;
            const auto& hit=effect.hit;
            return effect.actor==slot || (hit.kind==HitKind::Suit && hit.id==slot) ||
                   ((hit.kind==HitKind::Ship || hit.kind==HitKind::Vehicle) && ShipPlayer(hit.id)==slot);
        });
        rescue.Forget(slot);
        social.Forget(slot);
        seats[slot]={};
        for(auto& seat:seats)if(ShipPlayer(seat.ship)==slot)seat={};
        for(auto& peer:peers)if(ShipPlayer(peer.pose.prop.DeckShip())==slot)ClearProp(peer.pose.prop);
        peers[slot]={};
        requests[slot]={};
        lastDock[slot]=0;
        fleets[slot]={};
        ForgetPlaced(slot);
        for(unsigned i=0;i<VehiclesPerPlayer;++i)ClearShip(ShipId(slot,i));
        for(auto& entry:ships){
            if(entry.current.ship.pilot==slot)entry.Assign(MaxPlayers);
            if(entry.cards.guest==slot)entry.cards.ClearOffer();
            entry.cards.grants&=std::uint8_t(~(1u<<slot));
        }
    }
    void ResetClient(){
        party={};partySerial=partyTarget=partySeq=0;
        chat.Close();
        viewer={};pendingTv={};televisions.clear();
        clubs.clear();clubVisit={};clubPending.clear();clubSerial=clubSequence=0;clubRetry=0;
        pendingTrade={};localSale={};tradeSerial=0;
        accounts={};
        sandboxMarket=false;serverLook=LookFormat::Plain;miningShip=MaxShips;stockSeq=0;stock={};
        peers={};ticket=0;clockSeq=pingSeq=0;lastServer=0;nextNames=0;
        stationClock={};
        pendingPlay={};tableView={};tableSequence=tableSerial=0;
        tableScenes.clear();
        dockCommand={};dockRepeat=0;seenDock=0;outgoingApproach={};
        jets={};jetsUntil=0;
        rescue={};
        social={};
        seats={};
        input={};hatchAck=gravityAck=rampAck=dockAck=0;ships={};outgoing={};membershipChanged=true;
        action={};repeatActionUntil=0;effects.clear();
        hubOrder={};repeatHubUntil=0;
        turretOrder={};repeatTurretUntil=0;
        fleets={};
        for(unsigned i=0;i<MaxPlayers;++i)ForgetPlaced(i);
        fireOwner=MaxShips;
        nonce=RandomToken();
    }
    void SetSwitch(ShipSwitch& request,unsigned owner,bool value){
        if(owner>=MaxShips)return;
        request.owner=std::uint8_t(owner);
        request.generation=ShipPlayer(owner)==self?input.spawned[ShipSlot(owner)]:ships[owner].current.generation;
        request.value=value;
        ++request.serial;
    }
    void EmptyCabin(unsigned ship){
        televisions.erase(ship);
        for(auto& seat:seats)if(seat.ship==ship)seat={};
        for(auto& peer:peers)if(peer.pose.prop.DeckShip()==ship)ClearProp(peer.pose.prop);
    }
    bool FollowDeck(PropPose& prop)const{
        const auto id=prop.DeckShip();
        if(id==MaxShips)return true;
        const auto& frame=ships[id].current;
        if(!frame.generation || prop.seed!=frame.generation || !frame.ship.health)return false;
        prop.system=frame.ship.system;prop.body=frame.ship.body;
        return true;
    }
    bool AllowProp(unsigned slot,Pose& player,const Pose& prior)const{
        auto& prop=player.prop;
        if(prop.model<0)return true;
        const auto id=prop.DeckShip();
        // The dedicated server has the authenticated transfer catalog but
        // no render-thread copy of the imported models.
        const auto& models=chat.Props();
        const auto index=size_t(prop.model-SharedProp::first);
        const auto* custom=index<models.size()?models[index].get():nullptr;
        if(id==MaxShips){
            if(prop.driver==slot && (custom?SharedProp::Portable(custom->handling):PickupMesh::IsItem(prop.model)))
                return true; // carried by the suit, not a world placement
            // A planet-frame packet must not bypass another ship's access
            // control by omitting the deck ID.
            for(const auto& entry:ships){
                const auto& hull=entry.current.ship;
                if(!entry.current.generation || !hull.health || hull.body!=prop.body || hull.system!=prop.system)continue;
                const auto delta=prop.position-hull.position;
                if(hull.variant==StationHub){
                    const auto local=glm::transpose(glm::dmat3(hull.axes))*delta;
                    if(HubInterior(local,-.06,6.71))return false;
                    continue;
                }
                if(entry.Allows(slot))continue;
                const auto reach=GrandYacht(hull.variant)?Wayfarer::Promenade::bow+2.:CargoDeck::halfWidth-CargoDeck::rear;
                if(glm::length(delta)>reach)continue;
                const auto point=glm::transpose(glm::dmat3(hull.axes))*delta;
                if(CabinProps::Contains(CabinProps::Layout(hull,glm::vec3(point)),point))return false;
            }
            return true;
        }
        const auto& entry=ships[id];
        const auto& ship=entry.current.ship;
        // Keep a verified placement attached after the suit leaves the
        // ship. A respawn, including at the same point, needs a fresh grant.
        const auto& last=prior.prop;
        const bool ongoing=SamePlacement(player,prior);
        if(ongoing){
            if(!FollowDeck(prop))return false;
            if(last.position==prop.position && last.axes==prop.axes && last.velocity==prop.velocity)return true;
            // A guest cannot move or set a retained item in motion after
            // revocation. Already loose cargo can still fall and settle.
            if(!entry.Allows(slot) && ship.gravity && entry.previous.gravity &&
               last.velocity==glm::vec3(0))return false;
        }else if((ship.variant!=StationHub && !entry.Allows(slot)) || ship.owner!=id || prop.seed!=entry.current.generation ||
                 prop.body!=ship.body || prop.system!=ship.system || player.walking!=id+1 ||
                 player.ragdoll || rescue.Busy(slot) || !Rescue::OnFoot(slot,player,ships,seats))return false;
        if(!custom && !Fleet::Game(prop.model) && (unsigned(prop.model)>=Fleet::models.size() ||
           Fleet::models[prop.model].kind!=Fleet::Kind::Prop))return false;
        const glm::dvec3 half(custom?chat.PropHalfSize(index):Fleet::models[prop.model].halfSize);
        if(ship.variant==StationHub){
            return !ongoing && ship.health>.25f && StationShop::OnDeck(player.crew) &&
                   glm::distance(glm::dvec3(player.deckSpawn),prop.position)<=.003 &&
                   prop.velocity==glm::vec3(0) && CabinProps::HubFits(player.crew,prop.position,glm::dmat3(prop.axes),half);
        }
        if(ongoing){
            const auto centre=[&](const PropPose& p){return p.position+glm::dvec3(p.axes[1])*half.y;};
            const auto interval=slot==self?PoseInterval:Now()-peers[slot].last;
            const double dt=std::clamp(interval+PoseInterval,.15,1.);
            const double speed=std::max(glm::length(last.velocity),glm::length(prop.velocity));
            // Allow for turns of the moving reference frame and datagram jitter.
            const double turning=glm::length(ship.angularVelocity)*glm::length(last.position);
            if(glm::distance(centre(last),centre(prop))>.25+dt*(speed+turning))return false;
        }else{
            const auto cabin=CabinProps::Layout(ship,player.crew);
            const double c=std::cos(player.deckYaw),s=std::sin(player.deckYaw);
            glm::dmat3 axes({c,0,-s},{0,1,0},{s,0,c});
            const glm::dvec3 start(player.deckSpawn);
            if(cabin.ring.aboard){
                axes=CabinProps::Tangent(start)*axes;
                if(glm::distance(start,prop.position)>.003 || glm::length(axes[2]-glm::dvec3(prop.axes[2]))>.002)return false;
            }
            if(!CabinProps::Contains(cabin,glm::dvec3(player.crew)) ||
               !CabinProps::Fits(cabin,start,axes,half) || glm::distance(start,prop.position)>.5)return false;
        }
        // Rotor fixtures are secured to the pressure deck, even in zero g.
        if(ship.variant==EnduranceHull && CabinProps::OnRotor(glm::dvec3(player.deckSpawn)) &&
           (ongoing || glm::length(prop.velocity)>.001f))return false;
        // Loose cargo can tumble out of reach, but never into a different room.
        return CabinProps::Contained(CabinProps::Layout(ship,player.deckSpawn),prop.position,
                                     glm::dmat3(prop.axes),half);
    }
    // Fleet membership is derived from ownership, never pilot privileges.
    FleetParty party{};
    unsigned partySerial=0,partyTarget=0,partySeq=0;
    double nextParty=0;
    unsigned FleetOwners()const{
        unsigned members=0;
        for(unsigned id:ActiveShipIds()){
            const auto& hull=ships[id].current.ship;
            if(hull.health>0 && !Station(hull.variant))members|=1u<<ShipPlayer(id);
        }
        return members;
    }
    // Resolve names on the host while the player and hull still occupy these slots.
    void NotifyFleet(unsigned recipients,const std::string& text){
        for(unsigned dst=0;dst<MaxPlayers;++dst){
            if(!(recipients&(1u<<dst)))continue;
            if(dst==self){if(!dedicated)chat.AppendLocal(text);continue;}
            auto& peer=peers[dst];
            if(!peer.seq || (!steam && chat.Notify(dst,text,peer.ticket)))continue;
            Message notice{};
            notice.kind=FleetNotice;notice.ticket=peer.ticket;notice.nonce=peer.nonce;
            notice.recipient=dst;notice.SetLine(text);
            Send(peer.address,notice);
        }
    }
    void UpdateFleet(){
        const auto old=party;
        party.Reconcile(FleetOwners());
        if(old.leader==party.leader)return;
        nextParty=0;
        for(unsigned i=0;i<MaxPlayers;++i){
            if(old.leader[i]!=i+1 || party.leader[i]==i+1)continue;
            NotifyFleet(old.Members(i),party.leader[i]?
                "[Fleet] "+chat.Label(party.leader[i]-1)+" now leads the fleet.":
                "[Fleet] The fleet disbanded after losing its last ship.");
        }
    }
    void DepartFleet(unsigned slot){
        const unsigned others=party.Members(slot)&~(1u<<slot);
        const bool leading=party.leader[slot]==slot+1;
        party.Depart(slot,FleetOwners());
        nextParty=0;
        if(!others)return;
        auto line="[Fleet] "+chat.Label(slot)+" left the fleet.";
        if(leading){
            const unsigned successor=party.leader[std::countr_zero(others)];
            line+=successor?" "+chat.Label(successor-1)+" now leads the fleet.":" The fleet disbanded.";
        }
        NotifyFleet(others,line);
    }
    void ChangeParty(unsigned slot,unsigned channel,unsigned serial){
        if(serial<=party.ack[slot])return;
        UpdateFleet();
        party.ack[slot]=serial;
        nextParty=0;
        unsigned target=0;
        if(channel){
            for(unsigned i=0;i<MaxPlayers;++i)
                if(party.leader[i]==i+1 && party.channel[i]==channel)target=i+1;
            if(!target){NotifyFleet(1u<<slot,"[Fleet] Fleet unavailable. Check /players.");return;}
        }
        if(party.leader[slot]==target){
            NotifyFleet(1u<<slot,target?"[Fleet] You already belong to this fleet.":"[Fleet] You have no fleet.");
            return;
        }
        if(!target && party.Members(slot)==(1u<<slot)){
            NotifyFleet(1u<<slot,"[Fleet] You already have a solo fleet.");
            return;
        }
        DepartFleet(slot);
        party.leader[slot]=target;
        UpdateFleet();
        if(target)NotifyFleet(party.Members(slot),"[Fleet] "+chat.Label(slot)+" joined the fleet.");
        else NotifyFleet(1u<<slot,party.leader[slot]?"[Fleet] You left with your ships.":"[Fleet] You left the fleet.");
    }
    void RelayParty(unsigned slot,unsigned channel,const std::string& text){
        UpdateFleet();
        if(!channel || party.Channel(slot)!=channel){
            NotifyFleet(1u<<slot,"[Fleet] Fleet changed. Message withheld.");
            return;
        }
        NotifyFleet(party.Members(slot),"[Party] "+chat.Label(slot)+"   "+text);
    }
    bool SendParty(const std::string& text){
        if(partySerial>party.ack[self]){
            chat.AppendLocal("[Fleet] Waiting for a fleet change. Try again shortly.");
            return true;
        }
        const unsigned channel=party.Channel(self);
        if(!channel){
            chat.AppendLocal("[Fleet] Own a ship or use /fleet join <leader> first.");
            return true;
        }
        if(!TcpChat::Valid(text))return false;
        if(host){RelayParty(self,channel,text);return true;}
        if(!steam)return chat.SendParty(channel,text);
        Message line{};
        line.kind=PartyChat;line.ticket=ticket;line.nonce=nonce;line.slot=self;
        line.seq=channel;line.SetLine(text);
        Send(server,line);
        return true;
    }
    bool CrewAccess(unsigned ship,unsigned slot)const{
        if(ship>=MaxShips || slot>=MaxPlayers)return false;
        const unsigned owner=ShipPlayer(ship);
        return slot==owner || (party.Members(owner)&(1u<<slot))!=0;
    }
    void FilterBoarding(unsigned slot,Pose& pose,bool comms){
        auto& peer=peers[slot];
        // Equipment is granted by the host. Raising the glass never changes it.
        pose.outfit=accounts[slot].outfit;
        if(pose.mode==Pose::Suit && pose.sleepSlot && (!pose.walking || pose.ragdoll || pose.vitality ||
           AstronautMesh::Helmeted(AstronautMesh::Style(pose.style),pose.look)))pose.sleepSlot=0;
        // A menu or the helm changes the replicated pose without crossing an airlock.
        if(pose.mode==Pose::Hidden)return;
        if(pose.mode==Pose::Ship && peer.deck<MaxShips && ships[peer.deck].current.ship.pilot==slot)return;
        if(pose.mode!=Pose::Suit || !pose.walking || pose.walking>MaxShips){
            peer.deck=MaxShips;peer.deckGeneration=0;
            return;
        }
        const unsigned id=pose.walking-1;
        const auto& entry=ships[id];
        const auto& frame=entry.current;
        const auto& hull=frame.ship;
        if(Station(hull.variant)){
            const int requested=pose.sleepSlot;
            pose.sleepSlot=0;
            // A hub is a public deck. Its visitors get no cards, seats
            // or piloting access. Extensions remain exterior geometry.
            if(frame.generation && hull.variant==StationHub && hull.health>.25f &&
               hull.system==pose.system && hull.body==pose.body && SupportsHubCrew(pose.crew)){
                // Keep the closed-eye pose only at an actual suite bed.
                if(requested && StationShop::OnDeck(pose.crew)){
                    const auto style=AstronautMesh::Style(pose.style);
                    const float clearance=LuxuryAmenities::BackClearance(
                        AstronautMesh::Scale(style,pose.look),CabinMotion::RigFor(style,pose.look));
                    for(const auto& fixture:HubRooms::fixtures){
                        const int lane=HubRooms::BedLane(fixture,pose.crew,clearance);
                        if(lane==requested || (lane==0 && requested==1)){
                            pose.sleepSlot=std::uint8_t(requested);
                            break;
                        }
                    }
                }
                peer.deck=id;peer.deckGeneration=frame.generation;
                return;
            }
            pose.walking=0;peer.deck=MaxShips;peer.deckGeneration=0;
            pose.crew={};
            return;
        }
        if(hull.variant==EnduranceHull && pose.sleepSlot &&
           (pose.variant!=EnduranceHull || pose.ragdoll || !RingDrive::InRing(pose.crew)))pose.sleepSlot=0;
        if(!entry.Allows(slot)){
            // A visitor may walk through an open door without acquiring
            // privileges. Closing it or revoking a card never ejects crew.
            pose.sleepSlot=0;
            const bool aboard=peer.deck==id && peer.deckGeneration==frame.generation;
            const bool transfer=hull.floorDock && peer.pose.walking && peer.pose.walking<=MaxShips &&
                (peer.pose.rampFoot==ShipDocking::Lift::signal || peer.pose.rampFoot==ShipDocking::Lift::signal+1) &&
                ShipDocking::Joined(hull,ships[peer.pose.walking-1].current.ship);
            const bool open=transfer || (hull.open && hull.hatch>=.999f) || (hull.carrier && hull.GateReady());
            // A carried suit can switch frames one round trip after its rescuer.
            const unsigned carrier=rescue.links[slot].carrier;
            const bool carried=carrier<MaxPlayers && pose.ragdoll && peers[carrier].pose.walking==pose.walking &&
                               peers[carrier].deckGeneration==frame.generation;
            if(!frame.generation || !hull.health || (!aboard && !carried &&
               (!open || hull.system!=pose.system || hull.body!=pose.body || hull.InTransit() ||
                (!transfer && PressureLocked(hull))))){
                pose.walking=0;
                pose.crew={};
            }
        }
        // A keycard or a linked airlock is not fleet membership. The command
        // car may pass through the restricted floor without opening here.
        if(pose.walking && GrandYacht(hull.variant) && !CrewAccess(id,slot)){
            const auto& level=CruiseDeck::levels[3];
            const auto p=pose.crew;
            const bool express=pose.rampFoot==ExplorerCabin::skyCar && std::abs(p.x)<.82f &&
                std::abs(p.z-GrandDeck::origin)<.82f;
            if(!express && p.y>=level.floor && p.y<=level.ceiling && std::abs(p.x)<=level.width &&
               p.z>=level.aft && p.z<=level.fore){
                pose.crew={CruiseDeck::publicLanding.x,ExplorerCabin::upperDeck+.88f,CruiseDeck::publicLanding.y};
                pose.position=(hull.position+glm::dmat3(hull.axes)*glm::dvec3(pose.crew))/Astronomy::metresPerAu;
                pose.rampFoot=0;pose.hatch=0;pose.sleepSlot=0;
                seats[slot]={};
            }
        }
        const bool entered=pose.walking && frame.generation && hull.health &&
            (peer.deck!=id || peer.deckGeneration!=frame.generation);
        peer.deck=pose.walking?id:MaxShips;
        peer.deckGeneration=pose.walking?frame.generation:0;
        const unsigned owner=ShipPlayer(id);
        if(entered && comms && owner!=slot && owner<MaxPlayers){
            UpdateFleet();
            const unsigned members=party.Members(owner);
            const bool unknown=!(members&(1u<<slot));
            auto name=entry.label.Text();
            if(name.empty()){
                const int model=hull.variant?SpawnCatalog::VariantId(hull.variant):
                    hull.carrier?SpawnCatalog::Carrier:hull.fighter?SpawnCatalog::Fighter:SpawnCatalog::Ship;
                name=SpawnCatalog::ShipName(model);
            }
            NotifyFleet(unknown?members:1u<<owner,(unknown?"[Fleet] Unknown boarder ":"[Fleet] ")+
                chat.Label(slot)+" boarded "+chat.Label(owner)+"'s "+name+".");
        }
    }
    void FilterPlayerProp(unsigned slot,Pose& pose,bool shared){
        auto& sold=accounts[slot].soldItem;
        if(sold>=0){
            // A stale suit update may have crossed the receipt in flight.
            if(pose.prop.model==sold && pose.prop.driver==slot){ClearProp(pose.prop);return;}
            sold=-1;
        }
        const auto& prior=peers[slot].pose;
        ResolveProp(pose.prop,slot,chat.Props(),shared);
        if(Valid(pose.prop,true) && AllowProp(slot,pose,prior))return;
        // A single rejected physics sample cannot despawn an accepted prop
        // after its owner leaves. Hold its last verified pose until recovery.
        if(SamePlacement(pose,prior)){
            const auto worn=pose.prop.wornMods;
            pose.prop=prior.prop;pose.prop.wornMods=worn;
            if(FollowDeck(pose.prop))return;
        }
        ClearProp(pose.prop);
    }
    bool CanDepart(unsigned slot,const ShipState& ship,bool launch=false)const{
        if(slot!=ShipPlayer(ship.owner) || ship.pilot!=slot || !FtlReady(ship) ||
           ships[ship.owner].dock.phase>=DockPhase::Approved)return false;
        // A guest must have a confirmed cabin seat at ignition. After the
        // host seals the hull the crew can leave their seats in transit.
        if(!ship.Warping())for(unsigned i=0;i<MaxPlayers;++i){
            if(i==slot)continue;
            const auto& pose=peers[i].pose;
            const auto& seat=seats[i];
            const bool attached=pose.mode==Pose::Suit && pose.walking==ship.owner+1;
            if(!attached && seat.ship!=ship.owner)continue;
            if(!launch || !attached || seat.ship!=ship.owner || seat.seat>=cabinSeatCount ||
               seat.generation!=ships[ship.owner].current.generation)return false;
        }
        return HoldEmpty(ship);
    }
    bool HoldEmpty(const ShipState& ship)const{
        if(!ship.carrier)return true;
        // Deck attachments are local physics constraints. Check the actual
        // hold in the last synchronized frame, including loose cargo.
        const auto inverse=glm::transpose(glm::dmat3(ship.axes));
        const auto aboard=[&](const auto& item){
            if(item.body!=ship.body || item.system!=ship.system)return false;
            const auto p=inverse*(item.position-ship.position);
            return CargoDeck::Inside(p) && p.y>=CargoDeck::ground && p.y<=6.55;
        };
        for(const auto& other:ships)if(other.current.generation &&
            other.current.ship.owner!=ship.owner && aboard(other.current.ship))return false;
        for(const auto& peer:peers)if(peer.pose.prop.model>=0 &&
            peer.pose.prop.DeckShip()==MaxShips && aboard(peer.pose.prop))return false;
        for(const auto& fleet:fleets)if(fleet.mask)
            for(const auto& v:fleet.vehicles)if(v.model>=0 && aboard(v))return false;
        return true;
    }
    void ApplyCard(unsigned slot,const Pose& avatar,const CardCommand& cmd,double now){
        if(cmd.ship>=MaxShips || !cmd.token || cmd.serial==requests[slot].card.serial)return;
        auto& record=ships[cmd.ship];
        auto& cards=record.cards;
        const auto& frame=record.current;
        const auto& ship=frame.ship;
        if(!frame.generation || !ship.health)return;
        if(record.offerUntil<=now)cards.ClearOffer();
        if(cmd.action==CardAction::Scan){
            if(cmd.token!=frame.generation || cards.offer || record.Allows(slot) ||
               rescue.Busy(slot) || avatar.mode!=Pose::Suit || avatar.ragdoll ||
               avatar.system!=ship.system || avatar.body!=ship.body ||
               (avatar.walking && avatar.walking!=cmd.ship+1))return;
            bool card=avatar.prop.driver==slot && PickupMesh::Keycard(avatar.prop.model);
            for(int i=0;i<SuitInventory::count;++i)card|=PickupMesh::Keycard(avatar.inventory.Item(i));
            if(!card)return;
            const auto local=AirlockPoint(avatar,ship);
            if(avatar.walking && glm::distance(local,glm::dvec3(avatar.crew))>4.+.75*glm::length(ship.velocity))return;
            if(!ShipReaders::WithinReach(avatar.walking?avatar.crew:glm::vec3(local),ship.carrier!=0))return;
            if(!++nextOffer)++nextOffer;
            cards.offer=nextOffer;
            cards.guest=std::uint8_t(slot);
            record.offerUntil=now+30.;
            return;
        }
        if(ShipPlayer(cmd.ship)!=slot)return;
        if(cmd.action==CardAction::Revoke){
            if(cmd.token!=frame.generation)return;
            cards={};
            for(unsigned i=0;i<MaxPlayers;++i)if(!record.Allows(i) && seats[i].ship==cmd.ship)seats[i]={};
            if(ship.pilot<MaxPlayers && !record.Allows(ship.pilot))record.Assign(MaxPlayers);
            return;
        }
        if(cmd.token!=cards.offer || cards.guest>=MaxPlayers)return;
        if(cmd.action==CardAction::Allow)cards.grants|=std::uint8_t(1u<<cards.guest);
        else if(cmd.action!=CardAction::Deny)return;
        cards.ClearOffer();
    }
    bool SeatAvailable(unsigned ship,unsigned seat,unsigned slot)const{
        for(unsigned i=0;i<MaxPlayers;++i)
            if(i!=slot && seats[i].ship==ship && seats[i].seat==seat)return false;
        return true;
    }
    void ApplySeat(unsigned slot,const Pose& player,const SeatClaim& request){
        auto& current=seats[slot];
        if(player.mode!=Pose::Suit || player.ragdoll || !player.walking ||
           player.walking!=current.ship+1)current={};
        if(request.serial==requests[slot].passenger.serial)return;
        if(request.ship==MaxShips){current={};return;}
        if(rescue.Busy(slot) || request.ship>=MaxShips ||
           player.mode!=Pose::Suit || player.ragdoll || player.walking!=request.ship+1)return;
        const bool conference=request.seat>=PassengerSeats::firstBoard && request.seat<PassengerSeats::firstGunner;
        if(conference?!CrewAccess(request.ship,slot):!ships[request.ship].Allows(slot))return;
        const auto& frame=ships[request.ship].current;
        const auto& ship=frame.ship;
        if(!frame.generation || request.generation!=frame.generation || !SupportsSeat(ship,request.seat) ||
           !ship.health || player.body!=ship.body || player.system!=ship.system)return;
        // The crew pose follows the ship even when world-space packets
        // arrive a tick apart. Only require reach when entering the seat.
        if(request.seat==HelmSeat){
            const auto offset=GrandYacht(ship.variant) && player.crew.y>=GrandDeck::floor?
                GrandDeck::helmOffset:glm::vec3(0);
            if(!PilotSeat::InReach(player.crew-offset,!ship.gravity))return;
        }else{
            const bool salon=GrandYacht(ship.variant) && request.seat>=PassengerSeats::count &&
                             request.seat<PassengerSeats::firstPromenade;
            const auto offset=player.crew-(salon?GrandDeck::Seat(request.seat-PassengerSeats::count):
                PassengerSeats::Pelvis(request.seat,ship.carrier!=0,ship.variant==VigilHull));
            const float reach=salon?GrandDeck::chairReach:PassengerSeats::Reach(ship.carrier!=0);
            if(glm::length(glm::vec2(offset.x,offset.z))>reach+.05f || std::abs(offset.y)>1.15f)return;
        }
        const auto delta=player.position*Astronomy::metresPerAu-ship.position;
        if(glm::distance(delta,glm::dmat3(ship.axes)*glm::dvec3(player.crew))>
           4.+.75*glm::length(ship.velocity))return;
        for(unsigned id:ActiveShipIds())if(ships[id].current.ship.pilot==slot)return;
        if(SeatAvailable(request.ship,request.seat,slot))current=request;
    }
    bool BridgeOccupied(const ShipState& ship)const{
        for(const auto& peer:peers){
            const auto& p=peer.pose;
            if(p.mode!=Pose::Suit || p.walking!=ship.owner+1 || p.crew.y>=6 ||
               p.system!=ship.system || p.body!=ship.body)continue;
            if(p.rampFoot==ShipDocking::Lift::signal || p.rampFoot==ShipDocking::Lift::signal+1)return true;
            if(ShipDocking::OnBridge(ship,p.crew))return true;
        }
        return false;
    }
    bool DockOccupied(const ShipState& ship)const{
        const auto& link=ships[ship.owner].dock;
        if(link.phase==DockPhase::Linked)
            return BridgeOccupied(ship) || BridgeOccupied(ships[link.Other(ship.owner)].current.ship);
        if(!ShipDocking::Ready(ship))return false;
        for(unsigned id:ActiveShipIds()){
            const auto& other=ships[id].current.ship;
            if(ShipDocking::Joined(ship,other) && (BridgeOccupied(ship) || BridgeOccupied(other)))return true;
        }
        return false;
    }
    bool AirlockOccupied(const ShipState& hull,bool hatch,bool ramp)const{
        ExplorerCabin cabin;
        cabin.ramp=hull.variant==LyraHull?1.f:hull.ramp;
        for(const auto& peer:peers){
            const auto& p=peer.pose;
            if(p.mode!=Pose::Suit || p.system!=hull.system || p.body!=hull.body)continue;
            auto point=p.crew;
            if(p.walking==hull.owner+1){
                if(p.rampFoot==ExplorerCabin::sillClimb)return true;
                if(point.y>=6)continue;
            }else{
                // A surface walker or free EVA suit can be inside
                // the sweep before attaching to the deck.
                if(p.walking)continue;
                point=glm::vec3(AirlockPoint(p,hull));
                if(point.y<=hull.rampFoot-1.f || point.y>=1.5f)continue;
            }
            const glm::vec2 feet(point.x,point.z);
            if((hatch && cabin.OnThreshold(feet)) || (ramp && cabin.OnRamp(feet)))return true;
        }
        return false;
    }
    void ApplyInput(unsigned slot,const Pose& player,const ShipInput& next){
        auto& prior=requests[slot];
        for(unsigned i=0;i<VehiclesPerPlayer;++i)
            if(prior.spawned[i]!=next.spawned[i]){
                // The host reserves a paid ship before its receipt crosses
                // TCP. Its first matching UDP presence confirms the delivery.
                if(next.spawned[i] && next.spawned[i]==ships[ShipId(slot,i)].current.generation)continue;
                EmptyCabin(ShipId(slot,i));
                ClearShip(ShipId(slot,i));
            }
        for(unsigned id:ActiveShipIds()){
            auto& entry=ships[id];
            const auto& frame=entry.current;
            if(frame.ship.pilot==slot && !(next.helm==MaxShips && next.handoff==frame.ship.owner) &&
               (frame.ship.owner!=next.helm || frame.generation!=next.helmGeneration))
                entry.Assign(MaxPlayers);
        }
        ApplyCard(slot,player,next.card,Now());
        if(next.helm<MaxShips && !rescue.Busy(slot) && ships[next.helm].Allows(slot)){
            auto& entry=ships[next.helm];
            const auto& frame=entry.current;
            if(frame.generation && frame.generation==next.helmGeneration &&
               frame.ship.pilot==MaxPlayers && frame.ship.health>0 && !player.ragdoll &&
               SeatAvailable(next.helm,HelmSeat,slot) && InReach(player,frame.ship,true)){
                entry.Assign(slot);
                seats[slot]={};
            }
        }
        ApplySeat(slot,player,next.passenger);
        // Evaluate both halves before either switch moves. The two hull
        // snapshots may be too far apart in time for an exact port match.
        const bool holdPair=next.dockPort.serial!=prior.dockPort.serial && !next.dockPort.value &&
            next.dockPort.owner<MaxShips && next.helm<MaxShips &&
            (BridgeOccupied(ships[next.helm].current.ship) || BridgeOccupied(ships[next.dockPort.owner].current.ship));
        enum class Control { Hatch, Ramp, Engineering, Dock };
        auto apply=[&](const ShipSwitch& action,unsigned previous,Control control){
            const bool helm=control==Control::Engineering;
            if(action.owner>=MaxShips || action.serial==previous || action.value>(helm?9u:control==Control::Ramp?3u:1u))return;
            auto& entry=ships[action.owner];
            auto& frame=entry.current;
            if(!frame.generation || frame.generation!=action.generation)return;
            if(frame.ship.Warping() && !(helm && action.value>=4))return;
            // Commands 4/5 operate the spa valve, 6/7 and 8/9 the two cold cabinets.
            // Keep the authoritative state across pilot handoffs and reconnects.
            if(helm && action.value>=4){
                auto& ship=frame.ship;
                const auto p=player.crew;
                if(!GrandYacht(ship.variant) || !ship.health || !entry.Allows(slot) || player.mode!=Pose::Suit ||
                   player.ragdoll || player.walking!=ship.owner+1 || player.body!=ship.body || player.system!=ship.system ||
                   p.y<GrandDeck::floor || p.y>GrandDeck::ceiling ||
                   glm::distance(AirlockPoint(player,ship),glm::dvec3(p))>4.+.75*glm::length(ship.velocity))return;
                if(action.value<6){
                    if(GrandDeck::InSpa({p.x,p.z}))ship.shower=action.value==5;
                }else{
                    const int index=(action.value-6)/2;
                    if(GrandDeck::Fridge({p.x,p.z})!=index || !GrandDeck::CanStand({p.x,p.z}))return;
                    const unsigned bit=1u<<index;
                    ship.fridges=std::uint8_t((ship.fridges&~bit)|((action.value&1)?bit:0u));
                }
                return;
            }
            // Commands 2 and 3 share the sequenced engineering switch channel.
            if(helm && action.value>=2){
                const auto& ring=frame.ship;
                if(ring.variant!=EnduranceHull ||
                   !entry.Allows(slot) || !player.walking || player.walking>MaxShips ||
                   player.mode!=Pose::Suit || player.ragdoll || player.body!=ring.body || player.system!=ring.system)return;
                const auto& aboard=ships[player.walking-1].current;
                const auto& deck=aboard.ship;
                const bool inside=deck.owner==ring.owner && RingDrive::InRing(player.crew);
                const bool ranger=deck.variant==RangerHull && ShipDocking::Joined(deck,ring) &&
                    ships[player.walking-1].Allows(slot) && (deck.pilot==slot ||
                    (std::abs(player.crew.x)<1.65f && player.crew.z>ExplorerCabin::sill && player.crew.z<3.f));
                if(!aboard.generation || (!inside && !ranger))return;
                const auto delta=player.position*Astronomy::metresPerAu-deck.position;
                if(glm::distance(delta,glm::dmat3(deck.axes)*glm::dvec3(player.crew))>4.+.75*glm::length(deck.velocity))return;
                frame.ship.SetGravity(action.value==3);
                return;
            }
            auto& hull=frame.ship;
            // The player datagram is full. Values 2/3 on the ramp switch
            // address the cargo gate independently of the crew ramp.
            if(control==Control::Ramp && action.value>=2){
                if(!hull.carrier || !hull.health || hull.InTransit() || hull.Moored() ||
                   entry.dock.phase>=DockPhase::Approved || !entry.Allows(slot) || DockOccupied(hull))return;
                if(hull.pilot!=slot){
                    if(player.mode!=Pose::Suit || player.ragdoll || player.body!=hull.body ||
                       player.system!=hull.system || (player.walking && player.walking!=hull.owner+1))return;
                    auto point=AirlockPoint(player,hull);
                    if(player.walking){
                        if(glm::distance(point,glm::dvec3(player.crew))>4.+.75*glm::length(hull.velocity))return;
                        point=player.crew;
                    }
                    if(!CargoDeck::NearGate(point) || CargoDeck::SuitInSweep(point))return;
                }
                for(const auto& peer:peers){
                    const auto& p=peer.pose;
                    if(p.mode!=Pose::Suit || p.body!=hull.body || p.system!=hull.system)continue;
                    if(CargoDeck::SuitInSweep(p.walking==hull.owner+1?glm::dvec3(p.crew):AirlockPoint(p,hull)))return;
                }
                for(unsigned id:ActiveShipIds())if(CargoFlight::BlocksGate(hull,ships[id].current.ship))return;
                hull.TargetGate((action.value&1u)!=0);
                return;
            }
            // Neither guest egress nor a pending port switch can open the
            // pressure seal underwater. Closing and gravity remain available.
            if(!helm && action.value && PressureLocked(hull))return;
            const bool docking=control==Control::Dock;
            if(docking){
                // At lock the same pilot operates a second, unattended port.
                // Restrict this exception to their own aligned partner. The
                // two movement packets can be a few frames apart in orbit.
                if(ShipPlayer(action.owner)!=slot || hull.pilot!=MaxPlayers || next.helm>=MaxShips)return;
                const auto& source=ships[next.helm].current;
                const auto& other=source.ship;
                if(!source.generation || source.generation!=next.helmGeneration || other.pilot!=slot ||
                   !ShipDocking::Compatible(other,hull) || !ShipDocking::Aligned(other,hull) ||
                   glm::distance(other.position,hull.position)>ShipDocking::range+.25*glm::length(hull.velocity))return;
            }else{
                // Opening from inside is always possible, even after revocation.
                const bool inside=player.walking==action.owner+1 && player.crew.z>ExplorerCabin::sill;
                const bool exit=!helm && action.value && inside;
                if(!exit && !entry.Allows(slot))return;
                if(hull.pilot!=slot && !InReach(player,hull,helm))return;
                if(!helm && action.value && (!inside || hull.pilot==slot) && hull.grounded && hull.powered)return;
            }
            // A closed door may leave its platform extended. Keep the
            // threshold clear for doors and the full platform for retraction.
            const bool folding=hull.variant==LyraHull;
            if(!helm && (!action.value || folding)){
                if(!action.value && ((holdPair && (docking || action.owner==next.helm)) || DockOccupied(hull)))return;
                if(AirlockOccupied(hull,folding || docking || control==Control::Hatch,
                                   folding || docking || control==Control::Ramp))return;
            }
            if(helm)hull.SetGravity(action.value!=0);
            if(docking){
                ShipDocking::SetPort(hull,action.value!=0);
                if(hull.carrier)hull.TargetGate(action.value!=0);
            }
            if(folding && (control==Control::Hatch || control==Control::Ramp)){
                hull.open=hull.rampEnabled=action.value;
                return;
            }
            if(control==Control::Hatch)hull.open=action.value;
            if(control==Control::Ramp){
                hull.rampEnabled=action.value;
                if(hull.carrier && entry.dock.phase==DockPhase::Approved && entry.dock.source==hull.owner && action.value)
                    hull.TargetGate(true);
            }
        };
        apply(next.hatch,prior.hatch.serial,Control::Hatch);
        apply(next.ramp,prior.ramp.serial,Control::Ramp);
        apply(next.dockPort,prior.dockPort.serial,Control::Dock);
        apply(next.gravity,prior.gravity.serial,Control::Engineering);
        prior=next;
    }
    void EmitAction(const ActionEvent& e,double now){
        const unsigned owner=e.actor<MaxPlayers?e.actor:ShipPlayer(e.hit.id);
        const auto occupant=owner?peers[owner].occupant:1u;
        effects.push_back({{e,++eventSerial,occupant},now});
    }
    void SendActions(const Address& to,Message& m,double now){
        // Repeat compact pages over several pose ticks. No action traffic
        // is needed between events, even with a full fleet.
        ActionPage page{};
        auto flush=[&]{
            m.kind=ActionSnapshot;m.slot=0;m.Set(page);Send(to,m);
            page.count=0;
        };
        for(const auto& e:effects)if(now-e.time<actionLifetime){
            page.items[page.count++]=e.result;
            if(page.count==page.items.size())flush();
        }
        if(page.count)flush();
    }
    void ReceiveActions(const Message& m,double now){
        if(!clockSeq || m.seq>clockSeq || clockSeq-m.seq>5)return;
        const auto page=m.Get<ActionPage>();
        for(unsigned i=0;i<page.count;++i){
            const auto& result=page.items[i];
            const auto& e=result.effect;
            if(!result.serial || !(e.health>=0 && e.health<=1) || !(glm::length(e.origin)<1.e20) ||
               e.body<0 || e.body>=128 || e.hit.kind>HitKind::Ship ||
               e.hit.id>=(e.hit.kind==HitKind::Suit?MaxPlayers:MaxShips))continue;
            const bool loss=e.actor==MaxPlayers && e.model==-1 && e.hit.kind==HitKind::Ship && !e.health;
            if(!loss && (e.actor>=MaxPlayers || !(ActionCost(e.model)>0) ||
                         !(e.hit.distance>=0 && e.hit.distance<=ActionReach(e.model))))continue;
            const unsigned owner=loss?ShipPlayer(e.hit.id):e.actor;
            if(owner!=self && peers[owner].occupant!=result.occupant)continue;
            if(std::none_of(effects.begin(),effects.end(),[&](const auto& prior){
                return prior.result.serial==result.serial;
            }))effects.push_back({result,now});
        }
    }
    void DisableBroken(ShipRecord& entry,double now,glm::dvec3 motion={}){
        auto& ship=entry.current.ship;
        if(ship.health>.25f)return;
        if(ship.Moored())ReleaseStation(entry);
        if(Station(ship.variant))ReleaseChildren(ship.owner);
        ship.powered=0;ship.throttle=0;ship.thrust={};ship.assist=0;ship.stabilizing=0;
        if(!ship.health){
            if(entry.lossGeneration!=entry.current.generation){
                entry.lossGeneration=entry.current.generation;
                ActionEvent loss{MaxPlayers,-1,ship.system,ship.body,ship.position,
                                 {HitKind::Ship,ship.owner},0,entry.current.generation};
                loss.pilot=std::uint8_t(ship.pilot);
                // Encode the contact before releasing the helm. Saturate
                // extreme speeds together so the impact direction survives.
                const auto speed=glm::length(motion);
                if(std::isfinite(speed) && speed>0){
                    motion*=std::min(2.,127./speed);
                    for(int i=0;i<3;++i)loss.seatMotion[i]=std::int8_t(std::lround(motion[i]));
                }
                EmitAction(loss,now);
            }
            EmptyCabin(ship.owner);
            entry.cards={};
            if(ship.pilot!=MaxPlayers)entry.Assign(MaxPlayers);
        }
    }
    void AdvanceContacts(double now){
        // Positions in successive datagrams can be hundreds of metres
        // apart at orbital speeds. Compare both trajectories at the same
        // broadcast time, extrapolating a delayed packet for at most 2 ticks.
        const auto ids=ActiveShipIds();
        if(ids.empty())return;
        std::array<std::uint8_t,MaxShips> moving;
        unsigned count=0;
        std::array<glm::dvec3,MaxShips> offsets;
        std::array<glm::dvec3,MaxShips> losses{};
        std::array<bool,MaxShips> touched{};
        for(auto id:ids){
            const auto& record=ships[id];
            const auto& s=record.current.ship;
            if(record.moved)moving[count++]=id;
            offsets[id]=s.velocity*std::clamp(now-record.received,0.,2.*PoseInterval);
        }
        // Impulses depend on pair order. Keep the original slot order, but
        // a stationary hull only needs to visit later hulls that moved.
        std::span<const std::uint8_t> pending(moving.data(),count);
        for(size_t i=0;i<ids.size() && !pending.empty();++i){
            const auto first=ids[i];
            auto& a=ships[first];
            if(a.moved)pending=pending.subspan(1);
            for(auto second:a.moved?ids.subspan(i+1):pending){
                auto& b=ships[second];
                const auto& link=a.dock;
                if(link.Other(first)==second && (link.phase==DockPhase::Linked ||
                   (link.phase==DockPhase::Approved && (a.approach.current.token || b.approach.current.token ||
                    ShipDocking::Close(a.current.ship,b.current.ship)))))continue;
                if(ShipCollision::Advance(a.current.ship,a.sweepStart,b.current.ship,b.sweepStart,
                    a.dock.phase==DockPhase::Linked,b.dock.phase==DockPhase::Linked,
                    offsets[first]-offsets[second],&losses[first],&losses[second]))
                    touched[first]=touched[second]=true;
            }
        }
        for(unsigned id:ids){
            auto& record=ships[id];
            auto& s=record.current.ship;
            record.moved=false;
            record.sweepStart=ShipCollision::Previous(s);
            record.sweepStart.position+=offsets[id];
            if(!touched[id])continue;
            // Revoke in-flight pre-impact updates. The serial tells each
            // simulator to adopt the new momentum exactly once, even if
            // the very first UDP snapshot after contact is lost.
            ++record.current.authority;
            s.impactSerial=(s.impactSerial+1u)&31u;
            record.impactPending=true;
            record.previous=s;
            DisableBroken(record,now,losses[id]);
        }
    }
    void ApplyAction(unsigned slot,const ActionIntent& intent,double now){
        auto& actor=peers[slot];
        const auto& a=intent.action;
        const auto& p=actor.pose;
        if(intent.serial<=actor.lastAction || a.actor!=slot || !ValidAction(a) ||
           intent.clock>sequence || sequence-intent.clock>20)return;
        actor.lastAction=intent.serial;
        if(now+PoseInterval<actor.actionReady || actor.suitHealth<=0 ||
           p.mode!=Pose::Suit || p.walking || p.ragdoll || rescue.Busy(slot) ||
           p.system!=a.system || p.body!=a.body || p.prop.driver!=slot ||
           p.prop.model!=a.model || p.prop.body!=p.body || p.prop.system!=p.system ||
           !(glm::distance(a.origin,p.position*Astronomy::metresPerAu)<=2.75))return;
        actor.actionReady=std::max(now,actor.actionReady)+actionInterval;

        // Resolve the closest entity from host snapshots. The request has no
        // target, damage value, or authority over another player's state.
        actionSuits.clear();
        actionVehicles.clear();
        for(unsigned i=0;i<MaxPlayers;++i){
            const auto& user=peers[i];
            if(i?(!user.seq || now-user.last>.5):dedicated)continue;
            // At zero suit HP the player can still suffer injuries until
            // they recover. Keep a downed body in the nearest-hit test.
            if(i!=slot && (user.suitHealth>0 || user.pose.ragdoll) && user.pose.mode==Pose::Suit &&
               user.pose.system==a.system && user.pose.body==a.body)
                actionSuits.push_back({i,user.pose});
            const auto& fleet=fleets[i];
            for(auto bits=fleet.mask;bits;bits&=bits-1){
                const unsigned j=std::countr_zero(bits);
                const auto& v=fleet.vehicles[j];
                if(v.model<0 || v.system!=a.system || v.body!=a.body ||
                   (i && now-fleet.received[j/PageSlots]>.5))continue;
                auto& candidate=actionVehicles.emplace_back();
                candidate.id=ShipId(i,j);
                candidate.pose.prop=v;
            }
        }
        ActionEvent e{slot,a.model,a.system,a.body,a.origin,
                      EvaluateAction(a,actionSuits,ActionShips(a.system,a.body),actionVehicles)};
        // Replicate the resolved world effect point. The observer's copy
        // of the actor may already have turned by the time the cue arrives.
        if(PickupMesh::Burst(a.model))
            e.origin+=a.direction*std::max(0.,(e.hit.kind==HitKind::None?a.reach:e.hit.distance)-.08);
        auto reduce=[&](float& health){
            health=RemainingHealth(health,a.model);
            e.health=health;
        };
        const auto id=e.hit.id;
        if(e.hit.kind==HitKind::Suit){
            auto& target=peers[id];
            reduce(target.suitHealth);
            if(!target.suitHealth)target.downUntil=now+3;
        }else if(e.hit.kind==HitKind::Vehicle){
            auto& vehicle=fleets[ShipPlayer(id)].vehicles[ShipSlot(id)];
            e.seed=vehicle.seed;
            e.vehicleModel=vehicle.model;
            reduce(vehicle.health);
        }else if(e.hit.kind==HitKind::Ship){
            reduce(ships[id].current.ship.health);
            DisableBroken(ships[id],now);
        }
        EmitAction(e,now);
    }
    bool HubProtected(unsigned hub,unsigned target)const{
        if(hub>=MaxShips || target>=MaxShips)return true;
        const auto& entry=ships[target];
        const auto owner=ShipPlayer(hub);
        const auto friends=party.Members(owner)|(1u<<owner);
        const auto friendly=[&](unsigned player){return player<MaxPlayers && (friends&(1u<<player));};
        return friendly(ShipPlayer(target)) || friendly(entry.current.ship.pilot) ||
               entry.dock.phase==DockPhase::Linked || entry.current.ship.Moored();
    }
    bool CanMark(unsigned hub,HubMark mark)const{
        return mark.generation && !HubProtected(hub,mark.target) &&
            ships[mark.target].current.generation==mark.generation &&
            HubCommand::CanTrack(ships[hub].current.ship,ships[mark.target].current.ship);
    }
    void ApplyHubOrder(unsigned slot,const HubOrder& order){
        auto& actor=peers[slot];
        const auto& p=actor.pose;
        if(order.hub>=MaxShips || ShipPlayer(order.hub)!=slot || order.serial<=actor.lastHubOrder ||
           order.clock>sequence || sequence-order.clock>20)return;
        actor.lastHubOrder=order.serial;
        auto& entry=ships[order.hub];
        const auto& hub=entry.current.ship;
        if(!order.generation || entry.current.generation!=order.generation ||
           actor.deck!=order.hub || actor.deckGeneration!=order.generation ||
           actor.suitHealth<=0 || rescue.Busy(slot) || p.ragdoll || p.mode!=Pose::Suit ||
           p.walking!=order.hub+1 || p.body!=hub.body || p.system!=hub.system ||
           hub.variant!=StationHub || hub.health<=.25f || HubCommand::DeskAt(p.crew)<0 ||
           glm::distance(p.position*Astronomy::metresPerAu-hub.position,
                         glm::dmat3(hub.axes)*glm::dvec3(p.crew))>4.+.75*glm::length(hub.velocity))return;
        if(order.mark.target==MaxShips)entry.mark={};
        else if(CanMark(order.hub,order.mark))entry.mark=order.mark;
    }
    void AdvanceBatteries(double now){
        for(unsigned id:ActiveShipIds()){
            auto& battery=ships[id];
            const auto mark=battery.mark;
            if(mark.target>=MaxShips)continue;
            if(!CanMark(id,mark)){battery.mark={};continue;}
            if(now<battery.primary.readyAt)continue;
            const auto& hub=battery.current.ship;
            auto& victim=ships[mark.target];
            const auto shot=HubCommand::Fire(hub,victim.current.ship,ActionShips(hub.system,hub.body));
            if(shot.target!=mark.target)continue;
            battery.primary.readyAt=now+HubCommand::interval;
            battery.primary.event={shot,++eventSerial};
            battery.primary.firedAt=now;
            auto& health=victim.current.ship.health;
            health=std::max(0.f,health-PulseDamage);
            DisableBroken(victim,now);
            if(!health)battery.mark={};
        }
    }
    void ResolvePulse(PulseChannel& channel,const Pulse& pulse,double now){
        channel.readyAt=std::max(now,channel.readyAt)+PulseInterval;
        channel.event={pulse,++eventSerial};
        channel.firedAt=now;
        if(pulse.target<MaxShips){
            auto& victim=ships[pulse.target];
            auto& health=victim.current.ship.health;
            health=std::max(0.f,health-PulseDamage);
            DisableBroken(victim,now);
        }
    }
    void ApplyTurret(unsigned slot,const TurretOrder& order,double now){
        auto& actor=peers[slot];
        if(order.serial<=actor.lastTurretOrder)return;
        actor.lastTurretOrder=order.serial;
        if(order.owner>=MaxShips || !order.generation || order.clock>sequence ||
           sequence-order.clock>20)return;
        auto& record=ships[order.owner];
        const auto& ship=record.current.ship;
        const auto& seat=seats[slot];
        const auto& p=actor.pose;
        // Only the host's seat claim selects the optic, origin and cooldown.
        if(!TurretAim(order.aim,ship.variant,seat.seat))return;
        auto& bank=record.Battery(CombatDeck::Battery(ship.variant,seat.seat));
        if(seat.ship!=order.owner || seat.serial!=order.seatSerial ||
           seat.generation!=order.generation || record.current.generation!=order.generation ||
           !record.Allows(slot) || (GrandYacht(ship.variant) && !ship.carrier) || ship.fighter || ship.pilot==slot ||
           ship.InTransit() || !ship.powered || ship.health<=.25f ||
           actor.deck!=order.owner || actor.deckGeneration!=order.generation ||
           actor.suitHealth<=0 || rescue.Busy(slot) || p.mode!=Pose::Suit || p.ragdoll ||
           p.sleepSlot || p.vitality || p.companion || p.walking!=order.owner+1 ||
           p.system!=ship.system || p.body!=ship.body ||
           !(glm::distance(p.crew,PassengerSeats::Pelvis(seat.seat,GrandYacht(ship.variant),ship.variant==VigilHull))<.12f) ||
           !(glm::distance(p.position*Astronomy::metresPerAu-ship.position,
                           glm::dmat3(ship.axes)*glm::dvec3(p.crew))<=4.+.75*glm::length(ship.velocity)) ||
           now+PoseInterval<bank.readyAt)return;
        ResolvePulse(bank,TraceTurret(ship,order.aim,ActionShips(ship.system,ship.body),seat.seat),now);
    }
    void ApplyFire(ShipRecord& shooter,unsigned slot,double now){
        const auto& frame=shooter.current;
        if(frame.fire<=shooter.lastFire)return;
        shooter.lastFire=frame.fire;
        const auto& ship=frame.ship;
        // Allow one network tick of jitter without borrowing time from
        // the next cooldown. Duplicate and stale requests stay consumed.
        if(!PulseEquipped(ship.variant,ship.fighter) || ship.InTransit() ||
           !ship.powered || ship.health<=.25f || ship.pilot!=slot ||
           requests[slot].helm!=ship.owner || now+PoseInterval<shooter.primary.readyAt)return;
        ResolvePulse(shooter.primary,TracePulse(ship,ActionShips(ship.system,ship.body)),now);
    }
    void ExtractOre(unsigned slot,ShipState& ship,const MineField::SurveyPose& survey,
                    double previous,double now){
        auto& account=accounts[slot];
        // One time budget per pilot, including handoffs. Idle time, duplicate
        // packets and accelerated simulation clocks cannot be banked as ore.
        const double elapsed=std::min(.125,now-std::max(previous,account.minedAt));
        if(!(elapsed>0.) || !MineralCapacity(ship.variant) || !ship.powered || ship.grounded ||
           !ship.health || ship.InTransit() || !ValidTransform(survey.position,survey.axes) ||
           glm::distance(survey.position,ship.position)>300.)return;
        account.minedAt=now;
        if(ship.body!=127 && !BodyClearance(ship.system,ship.body,
           std::min(glm::length(ship.position),glm::length(survey.position)),true))return;
        auto& field=account.deposits;
        field.Survey(ship.system,ship.body,survey.position,glm::dmat3(survey.axes));
        const int rock=field.Aim(ship.position,glm::dvec3(ship.axes[2]));
        field.Extract(rock,ship.variant,float(elapsed),ship.minerals);
    }
    bool ShipQuotaAvailable(unsigned player,const ShipState& hull)const{
        const bool station=Station(hull.variant);
        unsigned count=0;
        for(unsigned i=0;i<VehiclesPerPlayer;++i){
            const auto& frame=ships[ShipId(player,i)].current;
            if(frame.generation && Station(frame.ship.variant)==station && frame.ship.grounded==hull.grounded)++count;
        }
        return count<(station?StationLimit:ShipLimit(hull.grounded));
    }
    void ApplyShip(unsigned slot,const ShipFrame& update,unsigned seq,double now,
                   const MineField::SurveyPose* extraction=nullptr,const DockPose* visual=nullptr,
                   unsigned parentGeneration=0){
        const auto owner=update.ship.owner;
        const auto player=ShipPlayer(owner);
        if(!update.generation || !Valid(update.ship) || requests[player].spawned[ShipSlot(owner)]!=update.generation)return;
        if(accounts[player].soldHulls[ShipSlot(owner)]==update.generation)return;
        auto& entry=ships[owner];
        const auto& frame=entry.current;
        auto accepted=update;
        const bool spawning=!frame.generation;
        accepted.ship.impactSerial=spawning?0:frame.ship.impactSerial;
        accepted.ship.shower=spawning?0:frame.ship.shower;
        accepted.ship.fridges=spawning?0:frame.ship.fridges;
        if(spawning){
            // Charge a new hull to its owner, never its pilot. Existing
            // generations may continue to land, launch or change hands.
            if(slot!=player || update.ship.Warping() || !ShipQuotaAvailable(player,update.ship))return;
            const auto& request=requests[player];
            accepted.ship.SetGravity(update.ship.gravity!=0);
            accepted.ship.minerals={};
            accepted.ship.pilot=(!rescue.Busy(slot) && request.helm==owner && request.helmGeneration==update.generation &&
                                 update.ship.pilot==player && update.ship.health>0)?player:MaxPlayers;
            accepted.authority=1;
        }else{
            // A packet already in flight before a seat changed hands must
            // never rewind the ship, even after the old pilot retakes it.
            const auto& ship=frame.ship;
            if(frame.generation!=update.generation || frame.authority!=update.authority ||
               seq<=entry.seq || slot!=(ship.pilot==MaxPlayers?player:ship.pilot))return;
            if(update.ship.Warping()){
                // Advertise only the tunnel to the crew. The launch anchor
                // stays in its own reference frame until the validated arrival
                // so extreme interstellar coordinates never enter deck physics.
                if(update.ftlOrigin!=-1 || update.ship.body!=ship.body || update.ship.system!=ship.system ||
                   requests[slot].helm!=owner || requests[slot].helmGeneration!=frame.generation ||
                   (!ship.Warping() && !CanDepart(slot,ship,true)))return;
                accepted.ship=ship;
                accepted.ship.warp=update.ship.warp;
                StoreShip(owner,accepted,seq,now,nullptr);
                return;
            }
            if((ship.Moored() || update.ship.Moored() || Station(ship.variant)) &&
               (update.ship.body!=ship.body || update.ship.system!=ship.system ||
                update.ship.variant!=ship.variant || update.ship.grounded))return;
            if(entry.dock.phase==DockPhase::Linked &&
               (ship.system!=update.ship.system || ship.body!=update.ship.body || update.ship.grounded))return;
            const bool enteringPassage=update.ftlOrigin==-1 && ship.body!=127 &&
                ship.system==update.ship.system && update.ship.InPassage();
            const bool transit=update.ftlOrigin==-1 && update.ship.body==127 &&
                ((ship.system==-2 && update.ship.system==0) || (ship.system==0 && update.ship.system==-2));
            if(!enteringPassage && !transit && (update.ship.body!=ship.body || update.ship.system!=ship.system)){
                const auto& to=update.ship;
                const auto& pilot=requests[slot];
                if(update.ftlOrigin!=ship.system ||
                   pilot.helm!=owner || pilot.helmGeneration!=frame.generation ||
                   to.pilot!=slot || to.variant!=ship.variant || to.carrier!=ship.carrier ||
                   !FtlReady(to,true) || to.assist || !to.stabilizing || to.landingMode ||
                   to.throttle || to.velocity!=glm::dvec3(0) ||
                   to.fuel>ship.fuel-FtlCostKg(ship.system,to.system) ||
                   !CanDepart(slot,ship))return;
            }
            accepted.ship.pilot=ship.pilot;
            accepted.ship.open=ship.open;
            accepted.ship.rampEnabled=ship.rampEnabled;
            // A receiving port belongs to the host switch. A follower pilot
            // controls its own coupler, subject to the same lift interlock.
            if(ship.pilot==MaxPlayers || entry.dock.phase==DockPhase::Linked ||
               (entry.dock.token && entry.dock.target==owner) ||
               (ship.floorDock && !update.ship.floorDock && DockOccupied(ship)))
                accepted.ship.floorDock=ship.floorDock;
            // Snapshots in flight before a switch was accepted must not
            // reverse the animation or bypass an occupied deck interlock.
            auto progress=[](bool opening,float prior,float next){
                return opening?std::max(prior,next):std::min(prior,next);
            };
            accepted.ship.hatch=progress(ship.open,ship.hatch,update.ship.hatch);
            accepted.ship.ramp=progress(ship.rampEnabled,ship.ramp,update.ship.ramp);
            // Combat damage belongs to this hull generation. A pilot's
            // in-flight motion packet cannot undo a hit or swap the hull.
            accepted.ship.fighter=ship.fighter;
            accepted.ship.carrier=ship.carrier;
            accepted.ship.variant=ship.variant;
            accepted.ship.SetGravity(ship.gravity!=0);
            // Cargo is output only. Motion packets cannot mint or restore it.
            accepted.ship.minerals=ship.minerals;
            // A stale pilot or unattended motion packet must not undo a
            // nearby crew member's accepted switch on this hull generation.
            accepted.ship.cargoOpen=ship.cargoOpen;
            accepted.ship.cargoTravel=ship.cargoTravel;
            // A later motion or handoff packet cannot refund a burn.
            accepted.ship.fuel=std::min(ship.fuel,accepted.ship.fuel);
            accepted.ship.health=std::min(ship.health,accepted.ship.health);
            accepted.ship.coating.Retain(ship.coating);
            if(extraction && !ship.Moored() && !update.ship.Moored() && ship.pilot==slot && requests[slot].helm==owner &&
               requests[slot].helmGeneration==frame.generation && ship.variant==update.ship.variant &&
               ship.system==update.ship.system && ship.body==update.ship.body)
                ExtractOre(slot,accepted.ship,*extraction,entry.received,now);
        }
        accepted.ftlOrigin=-1;
        if((accepted.ship.Moored() || frame.ship.Moored() || Station(accepted.ship.variant)) &&
           !ApplyStation(entry,accepted,parentGeneration))return;
        const auto& link=entry.dock;
        if(link.phase==DockPhase::Linked){
            // Preserve local engineering state, but never let a second motion
            // stream pull the captured port away from the selected anchor.
            accepted.ship.rampFoot=frame.ship.rampFoot;
            if(owner!=link.Controller()){
                accepted.ship.thrust={};
                accepted.ship.throttle=0;
            }
            if(owner==link.Follower()){
                // The linked pilot reports this hull's jet use separately.
                // Even the owner may have a predicted fuel target in flight.
                if(link.Controller()!=MaxShips){
                    accepted.ship.fuel=frame.ship.fuel;
                    if(frame.ship.inertial!=accepted.ship.inertial || frame.ship.powered!=accepted.ship.powered)
                        ++accepted.authority;
                }
                ShipDocking::Follow(accepted.ship,ships[link.Anchor()].current.ship);
            }
        }
        // The helm can cross the waterline between switch and motion
        // packets. Retract both targets without interrupting an existing
        // pressurized dock or reversing a drive that is already closing.
        if(link.phase!=DockPhase::Linked && (accepted.ship.open || accepted.ship.rampEnabled) &&
           PressureLocked(accepted.ship) && (spawning ||
           !AirlockOccupied(accepted.ship,accepted.ship.open,accepted.ship.rampEnabled))){
            accepted.ship.open=accepted.ship.rampEnabled=0;
            if(spawning)accepted.ship.hatch=accepted.ship.ramp=0;
        }
        const bool track=visual && link.phase==DockPhase::Approved && owner==link.source && slot==link.pilot &&
           accepted.ship.pilot==slot && visual->token==link.token && visual->target==link.target &&
           visual->ValidFor(owner) && ships[link.target].current.generation==visual->generation;
        StoreShip(owner,accepted,seq,now,track?visual:nullptr);
        if(spawning)RegisterMountedRanger(owner);
        if(accepted.ship.pilot<MaxPlayers)seats[accepted.ship.pilot]={};
        DisableBroken(entry,now);
        ApplyFire(entry,slot,now);
        const auto& input=requests[slot];
        if(entry.current.ship.pilot==slot && input.helm==MaxShips &&
           input.handoff==owner && seq>=peers[slot].seq)entry.Assign(MaxPlayers);
    }
    void SyncWildlife(double seconds,double now){
        if(!host){
            if(!clockSeq || now<nextSurvey)return;
            nextSurvey=now+.25;
            Message request{};
            request.kind=Observe;request.ticket=ticket;request.nonce=nonce;
            Wildlife::Interests page{};
            for(const auto& sample:wildlife.samples)if(sample.wanted){
                page.sites[page.count++]=sample.site;
                if(page.count==page.sites.size()){
                    request.Set(page);Send(server,request);page={};
                }
            }
            if(page.count){request.Set(page);Send(server,request);}
            return;
        }
        for(const auto& sample:wildlife.samples)if(sample.wanted)world.Subscribe(0,sample.site,now);
        world.Advance(seconds,now);
        ++animalSequence;
        if(!dedicated)world.Publish(0,now,[&](const auto& snap,double at){wildlife.Receive(snap,animalSequence,at);});
        if(now<nextAnimals)return;
        nextAnimals=now+AnimalInterval;
        for(unsigned slot=1;slot<MaxPlayers;++slot){
            const auto& dst=peers[slot];
            if(!dst.seq || now-dst.last>.6)continue;
            Message packet{};packet.kind=AnimalSnapshot;packet.ticket=dst.ticket;
            packet.nonce=dst.nonce;packet.seq=animalSequence;packet.recipient=slot;
            world.Publish(slot,now,[&](const auto& snap,double at){
                packet.seconds=at;packet.Set(snap);Send(dst.address,packet);
            });
        }
    }
    void Wait(){
        // With no players, only the expiry of stale wildlife needs servicing.
        // As soon as anyone joins, keep the original snapshot cadence even
        // when their network is silent. Socket traffic can wake us earlier.
        const double now=Now();
        double deadline=now+4.;
        for(const auto& peer:peers){
            if(peer.seq){deadline=std::min({deadline,lastSend+PoseInterval,nextAnimals});break;}
            if(peer.ticket)deadline=std::min(deadline,peer.last+2.);
        }
        if(deadline>now)chat.WaitForHost(socket,int(std::ceil((deadline-now)*1000.)));
    }
    void Poll(double now){
        // Bound receive work even when a peer floods or sends malformed data.
        for(unsigned count=0;count<MaxShips+96;++count){
            Address from{};Message m{};
            int n=Read(from,m);
            if(n<0)break;
            const auto limit=m.kind==ShipUpdate || m.kind==StationUpdate || m.kind==MiningUpdate || m.kind==ShipSnapshot ||
                m.kind==DockSnapshot || m.kind==ApproachUpdate || m.kind==ApproachSnapshot ||
                m.kind==TurretSnapshot?MaxShips:MaxPlayers;
            if(m.magic!=Message{}.magic || !m.nonce || m.slot>=limit ||
               n!=m.Size())continue;
            if(host){
                unsigned slot=1;
                while(slot<MaxPlayers && !(peers[slot].ticket && peers[slot].address==from))++slot;
                if(m.kind==Hello){
                    if(slot==MaxPlayers){
                        slot=1;while(slot<MaxPlayers && peers[slot].ticket)++slot;
                        if(slot==MaxPlayers)continue;
                    }
                    auto& peer=peers[slot];
                    if(peer.nonce!=m.nonce){
                        if(peer.last && peer.seq)continue;
                        peer={};peer.address=from;peer.nonce=m.nonce;peer.ticket=RandomToken();peer.last=now;
                        peer.occupant=++nextOccupant;
                        peer.lookFormat=m.OfferedLook();
                    }
                    Message ack{};ack.kind=Challenge;ack.nonce=m.nonce;ack.ticket=peer.ticket;ack.recipient=slot;
                    ack.AdvertiseLook(peer.lookFormat);
                    Send(from,ack);
                    continue;
                }
                if(slot==MaxPlayers)continue;
                auto& p=peers[slot];
                if(p.ticket!=m.ticket || p.nonce!=m.nonce)continue;
                if(m.kind==Goodbye){Forget(slot);continue;}
                if(m.kind==PartyRequest){
                    if(slot==m.slot && p.seq && m.seq>party.ack[slot] && now>=p.partyReady){
                        p.partyReady=now+.3;
                        ChangeParty(slot,m.Get<unsigned>(),m.seq);
                    }
                    continue;
                }
                if(m.kind==PartyChat){
                    if(steam && slot==m.slot && p.seq && now>=p.partyChatReady){
                        const auto line=m.Line();
                        if(!TcpChat::Valid(line))continue;
                        p.partyChatReady=now+.2;
                        RelayParty(slot,m.seq,line);
                    }
                    continue;
                }
                if(m.kind==PlacedAck){if(slot!=m.slot)AckPlaced(slot,m,now);continue;}
                if(m.kind==PlacedUpdate){
                    if(m.slot==slot && p.seq && now-p.last<.6 && p.supportsPlaced)ReceivePlaced(from,m);
                    continue;
                }
                if(m.kind==DockUpdate){
                    if(m.slot==slot && p.seq && now-p.last<.6)ApplyDock(slot,m.Get<DockCommand>(),now);
                    continue;
                }
                if(m.kind==DockJetUpdate){
                    if(m.slot==slot && p.seq && now-p.last<.6)ApplyJets(slot,m.Get<DockJets>(),now);
                    continue;
                }
                if(m.kind==TableAction){
                    if(m.slot==slot && p.seq && now-p.last<.6){
                        const auto play=m.Get<Lounge::Request>();
                        auto& account=accounts[slot];
                        // Re-ack retries even when the player has walked away.
                        // Tables applies each serial once, including paid spins.
                        if(play.serial && play.serial>=account.playSerial && now>=account.nextPlay){
                            account.nextPlay=now+.06;
                            Tables(now,slot,play);
                        }
                    }
                    continue;
                }
                if(m.kind==ShipNames){
                    if(m.slot==slot && p.seq && now-p.last<.6)ReceiveNames(slot,m.Get<NamePage>());
                    continue;
                }
                if(m.kind==ClubUpdate){
                    if(m.slot==slot && p.seq)ReceiveClub(slot,m,now);
                    continue;
                }
                if(m.kind==TvWatch || m.kind==TvChange || m.kind==TvAck){
                    if(m.slot==slot && p.seq)ReceiveTv(slot,m,now);
                    continue;
                }
                if(m.kind==PingEcho){
                    if(p.seq && m.recipient==slot)p.ping.Echo(m.Get<Token>(),Now());
                    continue;
                }
                if(m.kind==Observe && p.seq && p.pose.mode!=Pose::Hidden){
                    const auto page=m.Get<Wildlife::Interests>();
                    if(page.count>page.sites.size())continue;
                    for(unsigned i=0;i<page.count;++i){
                        const auto& site=page.sites[i];
                        if(site.key.system==p.pose.system && (p.pose.body<0 || p.pose.body==site.key.body))
                            world.Subscribe(slot,site,now);
                    }
                    continue;
                }
                if(m.kind==Update && m.seq>p.seq){
                    auto update=m.Get<PlayerUpdate>();
                    auto pose=update.pose.Unpack((update.surfaces&hairBit)!=0,p.lookFormat);
                    if(!Valid(pose))continue;
                    FilterBoarding(slot,pose,m.rate!=Message::silentUpdate);
                    FilterPlayerProp(slot,pose,(update.surfaces&sharedPropBit)!=0);
                    unsigned surfaces=update.surfaces;
                    for(unsigned i=0;i<VehiclesPerPlayer;++i)
                        if(update.input.spawned[i])surfaces&=~(1u<<i);
                    fleets[slot].Presence(surfaces);
                    p.Receive(pose,m.seq,now,surfaces);
                    rescue.commands[slot]=update.carry;
                    ApplyInput(slot,p.pose,update.input);
                }
                if(m.kind==FleetUpdate && p.seq && m.slot==slot && m.seq>=p.seq && now-p.last<.6)
                    fleets[slot].Receive(m.Get<FleetPage>(),m.seq,now);
                if(m.kind==WheelUpdate && p.seq && m.slot==slot && m.seq>=p.seq && now-p.last<.6)
                    fleets[slot].Receive(m.Get<WheelPage>(),m.seq);
                if(m.kind==CompanionUpdate && m.slot==slot)ReceiveCompanion(m,now);
                if(m.kind==SocialUpdate && m.slot==slot && m.seq==p.seq && p.seq && now-p.last<=.5)
                    ApplySocial(slot,m.Get<SocialIntent>(),now);
                if(m.kind==ActionUpdate && m.slot==slot && m.seq==p.seq && p.seq && now-p.last<=.5)
                    ApplyAction(slot,m.Get<ActionIntent>(),now);
                if(m.kind==HubUpdate && m.slot==slot && p.seq && now-p.last<=.5)
                    ApplyHubOrder(slot,m.Get<HubOrder>());
                if(m.kind==TurretUpdate && m.slot==slot && p.seq && m.seq==p.seq && now-p.last<=.5)
                    ApplyTurret(slot,m.Get<TurretOrder>(),now);
                if((m.kind==ShipUpdate || m.kind==StationUpdate || m.kind==MiningUpdate ||
                    m.kind==ApproachUpdate) && p.seq && now-p.last<.6){
                    if(m.kind==StationUpdate){
                        const auto op=m.Get<StationFrame>();
                        if(m.slot==op.motion.ship.owner && op.motion.ship.Moored())
                            ApplyShip(slot,op.motion,m.seq,now,nullptr,nullptr,op.parentGeneration);
                    }else if(m.kind==ApproachUpdate){
                        const auto op=m.Get<ApproachFrame>();
                        if(m.slot==op.motion.ship.owner)ApplyShip(slot,op.motion,m.seq,now,nullptr,&op.pose);
                    }else if(m.kind==MiningUpdate){
                        const auto op=m.Get<MiningFrame>();
                        if(m.slot==op.motion.ship.owner)ApplyShip(slot,op.motion,m.seq,now,&op.survey);
                    }else{
                        const auto motion=m.Get<ShipFrame>();
                        if(m.slot==motion.ship.owner)ApplyShip(slot,motion,m.seq,now);
                    }
                }
            }else{
                if(!(from==server) || m.nonce!=nonce || !m.ticket || !m.recipient || m.recipient>=MaxPlayers)continue;
                if(m.kind==Challenge && !ticket){
                    serverLook=m.OfferedLook();
                    ticket=m.ticket;self=m.recipient;lastServer=now;lastSend=0;continue;
                }
                if(m.ticket!=ticket || m.recipient!=self)continue;
                if(m.kind==PartySnapshot){
                    if(m.seq>partySeq){
                        const auto roster=m.Get<FleetParty>();
                        if(std::any_of(roster.leader.begin(),roster.leader.end(),[](unsigned id){return id>MaxPlayers;}))continue;
                        party=roster;partySeq=m.seq;
                    }
                    continue;
                }
                if(m.kind==FleetNotice){
                    const auto line=m.Line();
                    if(TcpChat::Valid(line,TcpChat::MaxLine))chat.AppendLocal(line);
                    continue;
                }
                if(m.kind==Goodbye){ResetClient();continue;}
                if(m.kind==PlacedAck){if(m.slot==self)AckPlaced(0,m,now);continue;}
                if(m.kind==PlacedSnapshot){
                    if(m.slot!=self && clockSeq)ReceivePlaced(from,m);
                    continue;
                }
                if(m.kind==TableSnapshot || m.kind==TableSpectator){
                    const auto v=m.Get<Lounge::View>();
                    if(m.kind==TableSnapshot){
                        if(m.seq<=tableSequence)continue;
                        tableSequence=m.seq;tableView=v;
                        if(tableView.ack>=pendingPlay.serial)pendingPlay={};
                    }
                    RecordTable(v,m.seq,now,m.seconds,m.kind==TableSnapshot);
                    continue;
                }
                if(m.kind==ShipNames){ReceiveNames(m.slot,m.Get<NamePage>());continue;}
                if(m.kind==MiningStock){
                    if(m.seq>stockSeq){stock=m.Get<MineField::Stock>();stockSeq=m.seq;}
                    continue;
                }
                if(m.kind==ClubSnapshot){
                    if(clockSeq)ReceiveClub(0,m,now);
                    continue;
                }
                if(m.kind==TvSnapshot || m.kind==TvAck){
                    if(clockSeq)ReceiveTv(0,m,now);
                    continue;
                }
                if(m.kind==PingProbe){
                    if(m.seq<=pingSeq)continue;
                    const auto report=m.Get<PingReport>();
                    if(!report.challenge)continue;
                    pingSeq=m.seq;
                    if(m.rate==Message::stationTime)stationClock.Sync(now,m.seconds,report.ms[self]);
                    m.kind=PingEcho;m.Set(report.challenge);
                    Send(server,m);
                    for(unsigned i=1;i<MaxPlayers;++i){
                        if(i!=self && (!peers[i].occupant || peers[i].occupant!=report.occupants[i]))continue;
                        peers[i].ping.ms=std::clamp(report.ms[i],-1,3000);
                        peers[i].ping.received=now;
                    }
                    continue;
                }
                if(m.kind==AnimalSnapshot){
                    wildlife.Receive(m.Get<Wildlife::Snapshot>(),m.seq,m.seconds);
                    continue;
                }
                if(m.kind==CompanionSnapshot){
                    if(m.slot!=self)ReceiveCompanion(m,now);
                    continue;
                }
                if(m.kind==SocialSnapshot){
                    if(m.seq==clockSeq) social.Receive(m.Get<SocialFrame>(),m.seq,now);
                    continue;
                }
                if(m.kind==ActionSnapshot){
                    ReceiveActions(m,now);
                    continue;
                }
                if(m.kind==FleetSnapshot || m.kind==WheelSnapshot){
                    if(m.slot!=self && m.seq>=peers[m.slot].seq){
                        if(m.kind==FleetSnapshot)fleets[m.slot].Receive(m.Get<FleetPage>(),m.seq,now);
                        else fleets[m.slot].Receive(m.Get<WheelPage>(),m.seq);
                    }
                    continue;
                }
                if(m.kind==TurretSnapshot){
                    auto& entry=ships[m.slot];
                    const auto shot=m.Get<TurretBroadcast>();
                    const auto battery=shot.event.pulse.battery;
                    const auto v=entry.current.ship.variant;
                    if(m.seq>=entry.seq && shot.generation && shot.generation==entry.current.generation &&
                       ((v==VigilHull && !battery) || (GrandYacht(v) && battery<2)))
                        entry.Battery(battery).Receive(shot.event,m.slot,now,true);
                    continue;
                }
                if(m.kind==ShipSnapshot || m.kind==DockSnapshot || m.kind==ApproachSnapshot){
                    auto& entry=ships[m.slot];
                    const auto broadcast=m.kind==ShipSnapshot?DockBroadcast{m.Get<ShipBroadcast>(),{}}:m.Get<DockBroadcast>();
                    const auto& packet=broadcast.hull;
                    const auto& frame=packet.frame;
                    if(m.seq<=entry.seq || frame.ship.owner!=m.slot || !frame.generation ||
                       (ShipPlayer(m.slot)==self && frame.generation!=input.spawned[ShipSlot(m.slot)]) ||
                       !Valid(frame.ship))continue;
                    const auto visual=m.kind==ApproachSnapshot?m.Get<ApproachBroadcast>().pose:DockPose{};
                    StoreShip(m.slot,frame,m.seq,now,visual.ValidFor(m.slot)?&visual:nullptr);
                    entry.cards=packet.cards;
                    entry.mark=packet.mark;
                    entry.dock=broadcast.dock;
                    auto& pending=outgoing[m.slot];
                    if(pending.ftlOrigin!=-1 && (frame.ship.system!=pending.ftlOrigin ||
                       (frame.ship.system==pending.ship.system && frame.ship.body==pending.ship.body) ||
                       frame.authority!=pending.authority || frame.generation!=pending.generation))
                        pending={};
                    entry.primary.Receive(packet.event,m.slot,now,false);
                    if(m.slot==input.hatch.owner)hatchAck=packet.hatchAck;
                    if(m.slot==input.gravity.owner)gravityAck=packet.gravityAck;
                    if(m.slot==input.ramp.owner)rampAck=packet.rampAck;
                    if(m.slot==input.dockPort.owner)dockAck=packet.dockAck;
                    continue;
                }
                if(m.kind!=Snapshot || m.slot==self || m.seq<=peers[m.slot].seq ||
                   !(std::abs(m.seconds)<1.e15) || m.rate< -1 || m.rate>WorldClock::soloLimit)continue;
                auto snapshot=m.Get<PlayerSnapshot>();
                    auto pose=snapshot.pose.Unpack((snapshot.surfaces&hairBit)!=0,serverLook);
                if(!Valid(pose) || !Valid(snapshot.links))continue;
                ResolveProp(pose.prop,m.slot,chat.Props(),(snapshot.surfaces&sharedPropBit)!=0);
                if(m.seq>clockSeq){
                    epoch=m.seconds;rate=m.rate;clockSeq=m.seq;lastServer=now;
                    sandboxMarket=(snapshot.surfaces&sandboxMarketBit)!=0;
                    if(!(snapshot.surfaces&socialBit))social.pairs={};
                    rescue.links=snapshot.links;
                    seats=snapshot.seats;
                    for(unsigned i=0;i<MaxPlayers;++i){
                        if(i==self || peers[i].occupant==snapshot.occupants[i])continue;
                        // A slot may be reused before even one empty snapshot
                        // reaches us. Do not interpolate from its old occupant.
                        peers[i]={};
                        peers[i].occupant=snapshot.occupants[i];
                        peers[i].seq=m.seq-1;
                        social.Forget(i);
                        rescue.offers[i]=0;
                        fleets[i]={};
                        ForgetPlaced(i);
                    }
                    // A repeated presence mask removes dismissed ships even
                    // when the first snapshot after dismissal was lost.
                    for(unsigned i=0;i<MaxShips;++i)if(ships[i].seq<m.seq &&
                            !(snapshot.ships[ShipPlayer(i)]&(1u<<ShipSlot(i)))){
                        if(ships[i].current.generation)ClearShip(i);
                        // Even a long-empty slot must reject delayed snapshots.
                        ships[i].seq=m.seq;
                    }
                }
                if(peers[m.slot].occupant!=snapshot.occupants[m.slot])continue;
                peers[m.slot].Receive(pose,m.seq,now,snapshot.surfaces);
                fleets[m.slot].Presence(snapshot.surfaces);
                rescue.offers[m.slot]=snapshot.offer;
            }
        }
    }
};
Session::Session()=default;
Session::~Session(){Leave();}
bool Session::Host(unsigned short port,bool dedicated,bool loopback){
    Leave();
    // TCP and UDP can have different reserved ranges. Alternate which
    // socket asks the OS for a port so a run of unusable TCP choices
    // cannot starve the host. An explicit port still gets one attempt.
    for(int attempt=0;attempt<(port?1:16);++attempt){
        auto next=std::make_unique<State>();
        const bool udpFirst=attempt%2!=0;
        if(!next->Open(port,loopback,!udpFirst))continue;
        if(udpFirst && !next->chat.Listen(next->port,loopback))continue;
        next->host=true;next->dedicated=dedicated;next->loopbackOnly=loopback;
        next->chat.exchange=[server=next.get()](unsigned seller,const Economy::Order& order){
            return server->Exchange(seller,order);
        };
        next->chat.partyMessage=[server=next.get()](unsigned slot,unsigned channel,const std::string& text){
            server->RelayParty(slot,channel,text);
        };
        state=std::move(next);return true;
    }
    return false;
}
bool Session::DirectHost()const{return state && state->host && !state->steam;}
std::vector<std::string> Session::LocalAddresses()const{
    if(!DirectHost())return {};
    if(state->loopbackOnly)return {"127.0.0.1:"+std::to_string(state->port)};
    // Prefer adapters with gateways, but keep VPN and secondary LAN choices.
    ULONG bytes=15000;
    std::vector<unsigned char> buffer;
    IP_ADAPTER_ADDRESSES* adapters=nullptr;
    ULONG status=ERROR_BUFFER_OVERFLOW;
    for(int attempt=0;attempt<3 && status==ERROR_BUFFER_OVERFLOW;++attempt){
        buffer.resize(bytes);
        adapters=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        status=GetAdaptersAddresses(AF_INET,GAA_FLAG_INCLUDE_GATEWAYS|GAA_FLAG_SKIP_ANYCAST|
            GAA_FLAG_SKIP_MULTICAST|GAA_FLAG_SKIP_DNS_SERVER,nullptr,adapters,&bytes);
    }
    if(status!=NO_ERROR)return {};
    std::vector<std::string> result;
    for(bool gateway:{true,false})for(auto* a=adapters;a;a=a->Next){
        if(a->OperStatus!=IfOperStatusUp || a->IfType==IF_TYPE_SOFTWARE_LOOPBACK ||
           bool(a->FirstGatewayAddress)!=gateway)continue;
        for(auto* entry=a->FirstUnicastAddress;entry;entry=entry->Next){
            const auto* address=reinterpret_cast<const sockaddr_in*>(entry->Address.lpSockaddr);
            if(!address || address->sin_family!=AF_INET || entry->DadState!=IpDadStatePreferred)continue;
            const auto value=Endpoint(address->sin_addr,state->port);
            if(!value.empty() && std::find(result.begin(),result.end(),value)==result.end())result.push_back(value);
        }
    }
    return result;
}
std::future<std::vector<Forward>> Session::FindForwards()const{
    if(!DirectHost() || state->loopbackOnly)return {};
    const auto addresses=LocalAddresses();
    if(addresses.empty())return {};
    // COM calls can stall on an unresponsive gateway. The worker owns only
    // a snapshot, so closing the panel or timing out never waits on it.
    try{
        std::packaged_task<std::vector<Forward>()> task([addresses,port=BoundPort()]{
            return RouterForwards(addresses,port);
        });
        auto future=task.get_future();
        std::thread(std::move(task)).detach();
        return future;
    }catch(const std::system_error&){return {};}
}
bool Session::UseForward(Forward rule){
    if(!DirectHost() || !rule.local || !rule.external)return false;
    if(rule.local==BoundPort())return true;
    if(Connected())return false;
    // Acquire both sockets before releasing a working server.
    Session replacement;
    if(!replacement.Host(rule.local,state->dedicated,state->loopbackOnly))return false;
    // Rebinding must preserve the authoritative holds and pending receipts.
    state->chat.SwapListener(replacement.state->chat);
    std::swap(state->socket,replacement.state->socket);
    std::swap(state->port,replacement.state->port);
    return true;
}
std::string Session::PublicAddress(unsigned short port){
    using Http=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Http client(WinHttpOpen(L"Render-Engine",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
    if(!client || !WinHttpSetTimeouts(client.get(),3000,3000,3000,4000))return {};
    Http connection(WinHttpConnect(client.get(),L"api.ipify.org",INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!connection)return {};
    Http request(WinHttpOpenRequest(connection.get(),L"GET",L"/",nullptr,nullptr,nullptr,
        WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH),WinHttpCloseHandle);
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
    if(!request || !WinHttpSetOption(request.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled)) ||
       !WinHttpSendRequest(request.get(),nullptr,0,nullptr,0,0,0) || !WinHttpReceiveResponse(request.get(),nullptr))return {};
    DWORD code=0,size=sizeof(code);
    if(!WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        nullptr,&code,&size,nullptr) || code!=200)return {};
    char data[32];
    DWORD used=0,count=0;
    while(used<sizeof(data)){
        if(!WinHttpReadData(request.get(),data+used,DWORD(sizeof(data))-used,&count))return {};
        if(!count)return PublicEndpoint({data,used},port);
        used+=count;
    }
    return {};
}
bool Session::Join(const std::string& address,unsigned short fallbackPort){
    auto next=std::make_unique<State>();
    if(!ParseAddress(address,fallbackPort,next->server.ip) || !next->Open(0,false))return false;
    Leave();next->nonce=RandomToken();state=std::move(next);return true;
}
bool Session::Steam(unsigned long long host){
#ifdef RENDER_STEAMWORKS
    Leave();
    if(!SteamAPI_Init())return false;
    auto next=std::make_unique<State>();
    next->link=std::make_unique<SteamLink>();
    if(host && !SteamFriends()->HasFriend(CSteamID(host),k_EFriendFlagImmediate))return false;
    next->steam=true;next->host=!host;next->server.steam=host;next->nonce=RandomToken();
    next->link->accept=!host;next->link->target=host;
    if(!host){
        auto text="--steam-join "+std::to_string(SteamUser()->GetSteamID().ConvertToUint64());
        SteamFriends()->SetRichPresence("connect",text.c_str());
    }
    state=std::move(next);return true;
#else
    std::cerr<<"Steam multiplayer needs a Steamworks-enabled build.\n";return false;
#endif
}
bool Session::Invite(){
#ifdef RENDER_STEAMWORKS
    if(state && state->steam && state->host && SteamUtils()->IsOverlayEnabled()){
        auto text="--steam-join "+std::to_string(SteamUser()->GetSteamID().ConvertToUint64());
        SteamFriends()->ActivateGameOverlayInviteDialogConnectString(text.c_str());return true;
    }
#endif
    return false;
}
void Session::Leave(){
    if(!state)return;
    auto& s=*state;Message bye{};bye.kind=Goodbye;
    if(s.host){
        for(unsigned i=1;i<MaxPlayers;++i)if(s.peers[i].ticket){
            bye.ticket=s.peers[i].ticket;bye.nonce=s.peers[i].nonce;bye.recipient=i;
            s.Send(s.peers[i].address,bye);
        }
    }else if(s.ticket){bye.ticket=s.ticket;bye.nonce=s.nonce;s.Send(s.server,bye);}
    state.reset();
}
Wildlife::View* Session::Animals(){return state?&state->wildlife:nullptr;}
#include "ServerMarket.inl"
#include "ServerLounge.inl"
bool Session::SandboxMarket()const{return !state || state->sandboxMarket;}
#include "ShipTv.inl"

// Keep the mix on the host even when the last listener leaves. Advance
// from a real-time anchor when read, independent of the simulation clock.
bool Session::State::ApplyClub(unsigned slot,unsigned id,int command,double now){
    if(id>=MaxShips || command<1 || command>6 || TvShip(slot,now)!=id)return false;
    const auto& suit=peers[slot].pose;
    if(peers[slot].suitHealth<=0 || rescue.Busy(slot) || suit.ragdoll || suit.vitality ||
       suit.sleepSlot || suit.companion || !Disco::AtBooth(suit.crew))return false;
    auto& room=clubs[id];
    const auto generation=ships[id].current.generation;
    auto mix=room.generation==generation?room.At(now):Disco::Mix{};
    if(!mix.Command(command))return false;
    room={mix,generation,now};
    for(auto& p:peers)if(p.tv.visit.ship==id){p.nextClub=0;p.clubRefreshUntil=now+2.5;}
    return true;
}

void Session::State::ReceiveClub(unsigned slot,const Message& m,double now){
    const auto visit=m.Get<TvVisit>();
    if(!m.seq || !visit.serial || visit.ship>=MaxShips ||
       visit.generation!=ships[visit.ship].current.generation || TvShip(host?slot:self,now)!=visit.ship)return;
    if(host){
        auto& peer=peers[slot];
        if(visit!=peer.tv.visit || m.seq<peer.clubAck)return;
        peer.clubRefreshUntil=now+2.5;
        if(m.seq==peer.clubAck)return;
        const auto command=m.Get<ClubOrder>().command;
        if(command<1 || command>6)return;
        // Consume a refused request as well. A late retry must never
        // start playing just because the sender moved closer to the desk.
        peer.clubAck=m.seq;peer.nextClub=0;
        ApplyClub(slot,visit.ship,command,now);
        return;
    }
    if(visit!=viewer.visit || visit!=clubVisit || m.seq<=clubSequence)return;
    const auto packet=m.Get<ClubPlayback>();
    if(!packet.mix.Valid())return;
    clubSequence=m.seq;
    const auto delay=std::max(0,peers[self].ping.Reading(now))*.0005;
    clubs[visit.ship]={packet.mix,visit.generation,now-delay};
    if(!clubPending.empty() && packet.acknowledged==clubSerial){
        clubPending.erase(clubPending.begin());
        if(!clubPending.empty())++clubSerial;
        clubRetry=0;
    }
}

void Session::State::SyncClub(double now){
    if(!host){
        if(clubVisit!=viewer.visit){
            clubVisit=viewer.visit;
            clubs.clear();clubPending.clear();clubRetry=0;
        }
        if(clubPending.empty() || now<clubRetry)return;
        Message m{};
        m.kind=ClubUpdate;m.ticket=ticket;m.nonce=nonce;m.slot=self;m.seq=clubSerial;
        m.Set(ClubOrder{clubVisit,clubPending.front()});
        Send(server,m);
        clubRetry=now+.25;
        return;
    }
    for(unsigned i=1;i<MaxPlayers;++i){
        auto& p=peers[i];
        const auto visit=p.tv.visit;
        if(!visit.serial || visit.ship>=MaxShips || now<p.nextClub ||
           visit.generation!=ships[visit.ship].current.generation)continue;
        const auto it=clubs.find(visit.ship);
        if(it==clubs.end() && now>p.clubRefreshUntil)continue;
        const auto mix=it!=clubs.end() && it->second.generation==visit.generation?
            it->second.At(now):Disco::Mix{};
        if((!mix.queue && now>p.clubRefreshUntil) || visit.ship!=TvShip(i,now))continue;
        Message m{};
        m.kind=ClubSnapshot;m.ticket=p.ticket;m.nonce=p.nonce;m.recipient=i;m.seq=++clubSequence;
        m.Set(ClubPlayback{visit,mix,p.clubAck});
        Send(p.address,m);
        p.nextClub=now+1.;
    }
}

bool Session::ClubCommand(unsigned owner,int command){
    if(!state || owner>=MaxShips || command<1 || command>6)return false;
    auto& s=*state;
    const auto now=Now();
    if(s.host)return s.ApplyClub(Self(),owner,command,now);
    if(s.TvShip(Self(),now)!=owner || s.clubVisit.ship!=owner ||
       s.clubVisit.generation!=s.ships[owner].current.generation ||
       !Disco::AtBooth(s.peers[Self()].pose.crew) || s.clubPending.size()>=8)return false;
    if(s.clubPending.empty())++s.clubSerial;
    s.clubPending.push_back(command);
    return true;
}

Disco::Mix Session::ClubMix(unsigned owner)const{
    if(!state || owner>=MaxShips)return {};
    const auto it=state->clubs.find(owner);
    if(it==state->clubs.end() || it->second.generation!=state->ships[owner].current.generation)return {};
    const auto now=Now();
    return state->TvShip(Self(),now)==owner?it->second.At(now):Disco::Mix{};
}

bool Session::ChatReady()const{return state && state->chat.Ready();}
WeatherOverride Session::Weather()const{return state?state->chat.weather:WeatherOverride{};}
bool Session::SubmitProp(SharedProp::Asset asset){
    return state && !state->steam && state->chat.SubmitProp(asset);
}
const SharedProp::Catalog& Session::Props()const{
    static const SharedProp::Catalog empty;
    return state?state->chat.Props():empty;
}
unsigned Session::PropRevision()const{return unsigned(Props().size());}
bool Session::SendChat(const std::string& text){return state && state->chat.Send(text);}
std::string Session::PlayerName(unsigned slot)const{
    return state?state->chat.Label(slot):std::string{};
}
bool Session::SubmitChat(const std::string& text,unsigned& teleportPlayer){
    teleportPlayer=0;
    if(!ChatReady() && !Connected())return false;
    const auto start=text.find_first_not_of(' ');
    if(start==std::string::npos)return true;
    if(text[start]!='/')return SendChat(text);
    if(text.compare(start,2,"//")==0)return SendChat(text.substr(start+1));

    // Only local input is interpreted as chat commands. The host handles
    // trades on a separate authenticated channel.
    std::istringstream input(text.substr(start));
    std::string command,arg;
    input>>command;
    for(char& c:command)if(c>='A' && c<='Z')c=char(c-'A'+'a');
    std::getline(input>>std::ws,arg);
    arg.erase(arg.find_last_not_of(' ')+1);
    auto& chat=state->chat;
    if(command=="/party" || command=="/p"){
        if(arg.empty()){chat.AppendLocal("Use /p <message> to send to your fleet.");return true;}
        return state->SendParty(arg);
    }
    if(!ChatReady() && command!="/fleet" && command!="/players" && command!="/help"){
        chat.AppendLocal("Use /players or /fleet. Session chat requires TCP.");
        return true;
    }
    constexpr auto weatherUsage="/weather clear | rain | snow | thunderstorm | blizzard | auto";
    if(command=="/help"){
        chat.AppendLocal("/fleet join <leader>   /fleet leave   /p <message>   Shift+Enter for party chat");
        chat.AppendLocal("/weather Randomized | Live (local display)");
        chat.AppendLocal("/weather aurora Off | Half | Full | Randomized | Live (local display)");
        if(!ChatReady()){chat.AppendLocal("/players   /fleet");return true;}
        chat.AppendLocal("/name Nova   /players   /fleet   /tp Nova or /tp 2");
        chat.AppendLocal("/dock accept   /dock decline");
        chat.AppendLocal("/balance   /market   /sell   /addcurrency credits <player> <amount>");
        if(DirectHost() && !state->dedicated)chat.AppendLocal(weatherUsage);
        chat.AppendLocal("Use // to send a message starting with a slash.");
    }else if(command=="/fleet"){
        auto& s=*state;
        if(arg.empty()){
            const unsigned members=s.party.Members(s.self);
            if(members){
                std::string list="Fleet of "+chat.Label(s.party.leader[s.self]-1);
                for(unsigned i=0;i<MaxPlayers;++i)if(members&(1u<<i)){
                    unsigned count=0;
                    for(unsigned id:s.ActiveShipIds()){
                        const auto& ship=s.ships[id].current.ship;
                        if(ShipPlayer(id)==i && ship.health>0 && !Station(ship.variant))++count;
                    }
                    list+="   "+chat.Label(i)+" ("+std::to_string(count)+")";
                }
                chat.AppendLocal(list);
            }else chat.AppendLocal("No fleet. Own a ship or join a fleet.");
            chat.AppendLocal("/fleet join <leader name or number>   /fleet leave   /p <message>");
            return true;
        }
        unsigned target=0;
        if(arg.starts_with("join ")){
            const auto name=arg.substr(5);
            unsigned number=0;
            if(!Number(name,number))number=0;
            for(unsigned i=0;i<MaxPlayers;++i)
                if(i!=s.self && s.party.leader[i]==i+1 &&
                   (number==i+1 || TcpChat::SameName(name,PlayerName(i)))){target=s.party.Channel(i);break;}
            if(!target){chat.AppendLocal("Fleet leader unavailable. See /players.");return true;}
        }else if(arg!="leave"){chat.AppendLocal("Use /fleet join <leader> or /fleet leave.");return true;}
        s.partyTarget=target;
        ++s.partySerial;
        if(s.host)s.ChangeParty(s.self,target,s.partySerial);
    }else if(command=="/weather"){
        // Host-local only. No player request opcode, name, moderator role
        // or received line of chat can change the shared weather.
        if(!DirectHost() || state->dedicated){
            chat.AppendLocal("Only the in-game host can set the weather.");
            return true;
        }
        for(char& c:arg)if(c>='A' && c<='Z')c=char(c-'A'+'a');
        if(arg=="reset" || arg=="auto"){
            chat.PublishWeather({});
            chat.AppendLocal("Automatic weather restored.");
            return true;
        }
        WeatherOverride next;
        if(arg=="clear")next.mode=WeatherOverride::Clear;
        else if(arg=="rain")next.mode=WeatherOverride::Rain;
        else if(arg=="snow")next.mode=WeatherOverride::Snow;
        else if(arg=="thunderstorm" || arg=="thunder")next.mode=WeatherOverride::Thunderstorm;
        else if(arg=="blizzard")next.mode=WeatherOverride::Blizzard;
        else{chat.AppendLocal(weatherUsage);return true;}
        const auto& pose=state->peers[0].pose;
        next.system=pose.system;
        next.body=pose.body;
        next.center=pose.position*Astronomy::metresPerAu;
        const auto distance=glm::length(next.center);
        // The atmosphere boundary must sit between here and the top of a
        // full air column above us. Include terrain below mean sea level.
        if(pose.mode==Pose::Hidden || next.body<0 || next.body>=40 || !(distance>0 && distance<1.e12) ||
           BodyClearance(next.system,next.body,distance) ||
           !BodyClearance(next.system,next.body,distance+ExplorerFlight::atmosphereTop+ExplorerFlight::terrainBand)){
            chat.AppendLocal("Enter a planet's atmosphere before setting local weather.");
            return true;
        }
        chat.PublishWeather(next);
        chat.AppendLocal("Weather set to "+arg+" within 20 km of this location. Use /weather auto to reset.");
    }else if(command=="/balance" || command=="/market" || command=="/sell" || command=="/addcurrency"){
        return state->MarketChat(command,arg);
    }else if(command=="/dock"){
        if(arg!="accept" && arg!="decline"){chat.AppendLocal("Use /dock accept or /dock decline");return true;}
        if(!AnswerDock(IncomingDock(),arg=="accept"))chat.AppendLocal("No incoming docking request");
    }else if(command=="/name"){
        if(arg.empty())chat.AppendLocal("Use /name Nova to change your name for this session.");
        else return chat.RequestName(arg);
    }else if(command=="/players"){
        auto entry=[&](unsigned id){
            auto text="["+std::to_string(id+1)+"] "+PlayerName(id);
            if(id==state->self)text+=" (you)";
            if(state->party.leader[id]==id+1)text+=" (fleet leader)";
            return text;
        };
        std::string list=entry(state->self);
        for(unsigned i=0;i<MaxPlayers;++i)
            if(i!=state->self && PlayerConnected(i))list+="   "+entry(i);
        chat.AppendLocal(list);
    }else if(command=="/tp"){
        unsigned number=0;
        if(!Number(arg,number))number=0;
        auto matches=[&](unsigned id){
            return number==id+1 || TcpChat::SameName(arg,PlayerName(id)) ||
                TcpChat::SameName(arg,"Player "+std::to_string(id+1));
        };
        if(arg.empty())chat.AppendLocal("Use /tp Nova or /tp 2. See /players.");
        else if(matches(state->self))chat.AppendLocal("That's you. Try /players.");
        else{
            for(const auto& peer:Visitors())if(matches(peer.id)){teleportPlayer=peer.id+1;break;}
            if(!teleportPlayer)chat.AppendLocal("Player unavailable. Try /players.");
        }
    }else chat.AppendLocal("Unknown command. Try /help.");
    return true;
}
unsigned Session::ChatRevision()const{return state?state->chat.revision:0;}
const std::vector<std::string>& Session::ChatHistory()const{
    static const std::vector<std::string> empty;
    return state?state->chat.history:empty;
}
bool Session::Active()const{return bool(state);}
bool Session::Connected()const{
    if(!state)return false;
    if(!state->host)return state->clockSeq!=0;
    // Hidden players still count while in the menu or another scene.
    return std::any_of(state->peers.begin(),state->peers.end(),[](const Peer& p){return p.seq!=0;});
}
unsigned short Session::BoundPort()const{return state?state->port:0;}
bool Session::Client()const{return state && !state->host;}
std::string Session::Status()const{
    if(!state)return "Offline";
    auto& s=*state;
    if(!s.host && !s.clockSeq)return "Connecting...";
    unsigned count=s.dedicated?0:1;
    for(const auto& peer:s.peers)if(peer.seq && peer.pose.mode!=Pose::Hidden)++count;
    return std::string(s.steam?"Steam ":s.host?"Host "+std::to_string(s.port)+" ":"Online ")+
        std::to_string(count)+" player"+(count==1?"":"s");
}
bool Session::Start(int argc,char** argv){
    unsigned short port;if(!Port(argc,argv,port))return false;
    for(int i=1;i<argc;++i){
        std::string_view arg(argv[i]);
        if(arg=="--host"){
            if(!Host(port))return false;
            state->sandboxMarket=SandboxRequested(argc,argv);
            return true;
        }
        if(arg=="--join")return i+1<argc && Join(argv[i+1],port);
        if(arg=="--steam-host")return Steam();
        if(arg=="--steam-join"){Token id=0;return i+1<argc && Number(argv[i+1],id) && Steam(id);}
    }
    return true;
}
void Session::Tick(const Pose& local,double& seconds,int& rate,bool& playing){
    if(!state)return;
    auto& s=*state;
#ifdef RENDER_STEAMWORKS
    if(s.steam){
        SteamAPI_RunCallbacks();
        if(s.link->invite){Steam(s.link->invite);return;}
    }
#endif
    double now=Now();
    if(s.host)s.epoch=seconds;
    // The local pose is never echoed. Keep it available for proximity checks.
    if(s.host && !s.dedicated){
        auto pose=local;
        s.FilterBoarding(s.self,pose,commsEnabled);
        s.FilterPlayerProp(s.self,pose,true);
        s.peers[s.self].pose=pose;
    }else if(!s.host && s.clockSeq)s.peers[s.self].pose=local;
    std::erase_if(s.effects,[&](const auto& e){return now-e.time>actionLifetime*2.;});
    if(local.companion && local.companion<=Hybrid::lastForm && s.self<MaxPlayers)
        s.peers[s.self].companion={};
    // A parked ship may have no pilot sending motion updates. One host
    // clock advances every gate, independent of simulation time warp.
    if(s.host && s.fleetSampleTime>0){
        const float dt=float(std::clamp(now-s.fleetSampleTime,0.,.1));
        for(unsigned id:s.ActiveShipIds())CargoDeck::AdvanceGate(s.ships[id].current.ship,dt);
    }
    s.Poll(now);
    std::erase_if(s.tableScenes,[now](const auto& entry){return now>=entry.second.expires;});
    s.fleetSampleTime=now;
    for(unsigned i=0;i<MaxPlayers;++i){
        auto& p=s.peers[i];
        if(p.last && now-p.last>(p.seq?6.:2.)){
            if(s.host)s.Forget(i);else {p={};s.fleets[i]={};s.ForgetPlaced(i);}
        }
        if(!s.dedicated && i!=s.self && s.fleets[i].mask)s.fleets[i].Sample(now);
    }
    if(s.host){
        for(auto& p:s.peers)if(!p.suitHealth){
            if(p.pose.ragdoll)p.fell=true;
            // Allow a missed down-state update to expire rather than leave
            // a disconnected or unloaded suit permanently incapacitated.
            else if(p.fell || now>=p.downUntil){p.suitHealth=1;p.fell=false;}
        }
        s.rescue.Update(s.peers[0].pose,s.peers,now,s.ships,s.seats);
        s.UpdateSocial(now);
        if(Connected())WorldClock::RequireRunning(rate,playing);
    }else{
        if(s.ticket && now-s.lastServer>6)s.ResetClient();
        if(now-s.lastServer>.6)s.rescue.links={};
        if(now-s.social.received>.6)s.social.pairs={};
        if(s.clockSeq){
            rate=s.rate;
            WorldClock::RequireRunning(rate,playing);
            seconds=s.epoch+std::min(.3,now-s.lastServer)*WorldClock::rates[rate];
        }
    }
    if(!s.host && !s.ticket){
        for(auto& sample:s.wildlife.samples)if(sample.sequence){
            sample.sequence=0;
            s.wildlife.changed=true;
        }
    }
    if(!s.steam){
        if(s.host)s.chat.HostTick(now,s.peers,s.accounts);
        else{
            s.chat.ClientTick(now,s.server.ip,s.clockSeq?s.ticket:0,s.self,
                              s.peers[0].acceptsProps,s.peers[0].acceptsLargeProps);
            if(s.chat.receipt.order.serial){
                s.FinishTrade(s.chat.receipt);
                s.chat.receipt={};
            }
            s.chat.SendOrder(s.pendingTrade);
        }
    }
    if(const auto offer=IncomingDock();offer.token && offer.token!=s.seenDock){
        s.seenDock=offer.token;
        auto name=ShipNickname(offer.Recipient());
        if(name.empty())name="ship "+std::to_string(ShipSlot(offer.Recipient())+1);
        const bool pair=offer.phase==DockPhase::Linked;
        s.chat.AppendLocal(PlayerName(offer.pilot)+(pair?" requests flight control of the docked pair including ":
            " requests docking with ")+name+(pair?"   Allow until released?":"   Share clearance while docked?")+
            "   /dock accept   /dock decline");
    }
    s.SyncWildlife(seconds,now);
    s.SyncTv(now);
    s.SyncClub(now);
    if((s.host || s.pendingPlay.serial) && now>=s.nextTableSync)s.Tables(now);
    if(now-s.lastSend<(!s.host && !s.ticket?.5:PoseInterval))return;
    s.lastSend=now;
    if(now>=s.nextNames)SyncShipNames(now);
    Message m{};m.seq=++s.sequence;
    // A departing guest may have a final movement or damage update queued.
    // Repeat it until the host releases the seat, including on packet loss.
    if(s.input.handoff<MaxShips){
        const unsigned owner=s.input.handoff;
        const auto& record=s.ships[owner].current;
        if(now>=s.handoffUntil || record.ship.pilot!=s.self ||
           record.generation!=s.outgoing[owner].generation || !record.generation){
            s.input.handoff=MaxShips;
            s.outgoing[owner]={};
        }
    }
    if(!s.host){
        m.kind=s.ticket?Update:Hello;m.nonce=s.nonce;m.ticket=s.ticket;
        if(!s.ticket)m.AdvertiseLook(LookFormat::Detailed);
        const unsigned mask=s.ObjectMask(s.self,now);
        auto avatar=local;
        s.peers[0].FilterMods(avatar.prop);
        ResolveProp(avatar.prop,s.self,s.chat.Props(),s.peers[0].acceptsProps);
        const bool hair=s.peers[0].supportsHair || s.serverLook!=LookFormat::Plain;
        PlayerUpdate inputPacket{WirePose(avatar,hair,s.serverLook),s.input,s.rescue.commands[s.self],
            mask|cosmeticBit|sharedPropBit|deckPropBit|largePropBit|dockBit|approachBit|placedBit|hairBit};
        m.Set(inputPacket);
        // Only server snapshots carry a clock rate. Bind silence to this
        // authenticated pose so it cannot arrive after the boarding event.
        if(m.kind==Update && !commsEnabled)m.rate=Message::silentUpdate;
        s.Send(s.server,m);
        m.rate=-1;
        if(s.ticket && s.partySerial>s.party.ack[s.self]){
            Message request{};
            request.kind=PartyRequest;request.slot=s.self;request.ticket=s.ticket;request.nonce=s.nonce;
            request.seq=s.partySerial;request.Set(s.partyTarget);
            s.Send(s.server,request);
        }
        if(s.ticket)s.SendObjects(s.server,m,s.self,mask);
        if(s.clockSeq)s.SendPlaced(0,s.server,m,now);
        if(s.clockSeq && now<s.dockRepeat){
            m.kind=DockUpdate;m.slot=s.self;m.Set(s.dockCommand);s.Send(s.server,m);
        }
        if(s.clockSeq && s.PendingJets(now)){
            m.kind=DockJetUpdate;m.slot=s.self;m.Set(s.jets);s.Send(s.server,m);
        }
        if(s.clockSeq && now<s.repeatActionUntil){
            m.kind=ActionUpdate;m.slot=s.self;m.Set(s.action);s.Send(s.server,m);
        }
        if(s.clockSeq && now<s.repeatHubUntil){
            m.kind=HubUpdate;m.slot=s.self;m.Set(s.hubOrder);s.Send(s.server,m);
        }
        if(s.clockSeq && now<s.repeatTurretUntil){
            m.kind=TurretUpdate;m.slot=s.self;m.Set(s.turretOrder);s.Send(s.server,m);
        }
        if(s.clockSeq && now<s.social.repeatUntil){
            m.kind=SocialUpdate;m.slot=s.self;m.Set(s.social.command);s.Send(s.server,m);
        }
        if(s.ticket)for(auto& update:s.outgoing)if(update.generation){
            m.slot=update.ship.owner;
            if(update.ship.Moored()){
                m.kind=StationUpdate;m.Set(StationFrame{update,s.outgoingParent[m.slot]});
            }else if(s.miningShip==m.slot){
                m.kind=MiningUpdate;m.Set(MiningFrame{update,s.miningSurvey});
                s.miningShip=MaxShips;
            }else if(s.peers[0].supportsApproach && s.outgoingApproach.token &&
                     s.ships[m.slot].dock.source==m.slot && s.ships[m.slot].dock.token==s.outgoingApproach.token){
                m.kind=ApproachUpdate;m.Set(ApproachFrame{update,s.outgoingApproach});
            }else{m.kind=ShipUpdate;m.Set(update);}
            s.Send(s.server,m);
            if(m.slot!=s.input.handoff && update.ftlOrigin==-1)update={};
        }
        s.outgoingApproach={};
        return;
    }
    if(!s.dedicated){
        s.ApplyInput(0,s.peers[0].pose,s.input);
        if(now<s.dockRepeat)s.ApplyDock(0,s.dockCommand,now);
        if(s.PendingJets(now))s.ApplyJets(0,s.jets,now);
        if(now<s.repeatActionUntil)s.ApplyAction(0,s.action,now);
        if(now<s.repeatHubUntil)s.ApplyHubOrder(0,s.hubOrder);
        if(now<s.repeatTurretUntil)s.ApplyTurret(0,s.turretOrder,now);
        s.hatchAck=s.input.hatch.serial;
        s.gravityAck=s.input.gravity.serial;
        s.rampAck=s.input.ramp.serial;
        s.dockAck=s.input.dockPort.serial;
        for(auto& update:s.outgoing)if(update.generation){
            s.ApplyShip(0,update,m.seq,now,s.miningShip==update.ship.owner?&s.miningSurvey:nullptr,
                        &s.outgoingApproach,s.outgoingParent[update.ship.owner]);
            update={};
        }
        s.outgoingApproach={};
        s.miningShip=MaxShips;
    }
    ShipMask mask{};
    // Slot zero always sends the clock, including on a headless server.
    s.AdvanceDocks(now);
    s.AdvanceStations();
    s.AdvanceContacts(now);
    s.UpdateFleet();
    s.AdvanceBatteries(now);
    const bool sendParty=now>=s.nextParty;
    if(sendParty)s.nextParty=now+.5;
    std::array<unsigned,MaxPlayers> occupants{s.dedicated?2u:1u};
    for(unsigned i=1;i<MaxPlayers;++i)if(s.peers[i].seq)occupants[i]=s.peers[i].occupant;
    const auto activeShips=s.ActiveShipIds();
    for(unsigned j:activeShips){
        auto& record=s.ships[j];
        if(record.cards.offer && now>=record.offerUntil)record.cards.ClearOffer();
        mask[ShipPlayer(j)]|=1u<<ShipSlot(j);
    }
    // Reuse only the public player payload within this broadcast. Start
    // fresh each tick, keeping tickets, social details and card offers private.
    std::array<unsigned,MaxPlayers> packedFor,objects{};
    packedFor.fill(~0u);
    m.seconds=seconds;m.rate=rate;
    for(unsigned i=1;i<MaxPlayers;++i){
        auto& dst=s.peers[i];
        if(!dst.seq)continue;
        m.ticket=dst.ticket;m.nonce=dst.nonce;m.recipient=i;
        if(sendParty){m.kind=PartySnapshot;m.slot=0;m.Set(s.party);s.Send(dst.address,m);}
        const auto& account=s.accounts[i];
        if(account.minedAt>0 && now-account.minedAt<.5){
            m.kind=MiningStock;m.slot=0;m.Set(account.deposits.Snapshot());
            s.Send(dst.address,m);
        }
        if(dst.ping.Due(now)){
            PingReport report{RandomToken(),occupants,{}};
            for(unsigned j=1;j<MaxPlayers;++j)report.ms[j]=s.peers[j].ping.Reading(now);
            // The probe has its own unused clock fields. Keep the player
            // snapshots on simulation time and preserve the packet layout.
            auto probe=m;
            probe.kind=PingProbe;probe.slot=0;probe.Set(report);
            dst.ping.pending=report.challenge;
            dst.ping.sent=Now();
            probe.seconds=StationTime(dst.ping.sent);probe.rate=Message::stationTime;
            s.Send(dst.address,probe);
        }
        SocialFrame activities{};
        const bool active=s.social.Snapshot(activities,i,now);
        // The low bits in this cache key are unused by capability flags.
        const unsigned profile=unsigned(dst.lookFormat)|(dst.acceptsMods?cosmeticBit:0u)|(dst.acceptsDeckProps?deckPropBit:0u)|
                               (dst.acceptsProps?sharedPropBit:0u)|(active?socialBit:0u)|(dst.supportsHair?hairBit:0u);
        for(unsigned j=0;j<MaxPlayers;++j){
            if(j==i || !occupants[j])continue;
            m.kind=Snapshot;m.slot=j;
            auto& snapshot=s.playerSnapshots[j];
            if(packedFor[j]!=profile){
                auto pose=(!j && s.dedicated)?local:s.peers[j].pose;
                if(!s.FollowDeck(pose.prop))ClearProp(pose.prop);
                dst.FilterMods(pose.prop);
                ResolveProp(pose.prop,j,s.chat.Props(),dst.acceptsProps);
                const bool missing=j && now-s.peers[j].last>.5;
                if(missing){pose.mode=Pose::Hidden;ClearProp(pose.prop);}
                objects[j]=missing?0u:s.ObjectMask(j,now);
                snapshot={WirePose(pose,dst.supportsHair,dst.lookFormat),mask,s.rescue.offers[j],s.rescue.links,
                          objects[j]|cosmeticBit|sharedPropBit|deckPropBit|largePropBit|tvBit|approachBit|placedBit|hairBit|
                          (s.sandboxMarket?sandboxMarketBit:0u)|(active?socialBit:0u),occupants,s.seats};
                packedFor[j]=profile;
            }
            m.Set(snapshot);
            s.Send(dst.address,m);
            if(objects[j])s.SendObjects(dst.address,m,j,objects[j]);
        }
        s.SendPlaced(i,dst.address,m,now);
        if(active){
            m.kind=SocialSnapshot;m.slot=0;m.Set(activities);s.Send(dst.address,m);
        }
        if(!s.effects.empty())s.SendActions(dst.address,m,now);
        for(unsigned j:activeShips){
            m.slot=j;
            auto cards=s.ships[j].cards;
            if(i!=ShipPlayer(j) && i!=cards.guest)cards.ClearOffer();
            const ShipBroadcast hull{s.ships[j].current,s.requests[i].hatch.serial,s.requests[i].gravity.serial,
                                     s.requests[i].ramp.serial,s.requests[i].dockPort.serial,
                                     s.ships[j].primary.Recent(now),cards,s.ships[j].mark};
            const auto dock=s.ships[j].dock;
            const bool showDock=dst.supportsDock && dock.token && (dock.phase==DockPhase::Linked || i==dock.pilot ||
               i==ShipPlayer(dock.source) || i==ShipPlayer(dock.target));
            const auto& visual=s.ships[j].approach.current;
            if(dst.supportsApproach && dock.phase==DockPhase::Approved && visual.token==dock.token){
                m.kind=ApproachSnapshot;m.Set(ApproachBroadcast{{hull,showDock?dock:DockStatus{}},visual});
            }else if(showDock){
                m.kind=DockSnapshot;m.Set(DockBroadcast{hull,dock});
            }else{m.kind=ShipSnapshot;m.Set(hull);}
            s.Send(dst.address,m);
            // Only an active gunner sends an extra event. Keep the
            // normal hull snapshot small for the rest of the fleet.
            for(const auto* bank:{&s.ships[j].turret,&s.ships[j].starboard}){
                const auto shot=bank->Recent(now);
                if(!shot.id)continue;
                m.kind=TurretSnapshot;
                m.Set(TurretBroadcast{shot,hull.frame.generation});
                s.Send(dst.address,m);
            }
        }
    }
}
double Session::StationSeconds()const{
    const double now=Now();
    return state && !state->host?state->stationClock.Read(now):StationTime(now);
}
unsigned Session::Self()const{
    return state && (state->host || state->clockSeq)?state->self:MaxPlayers;
}
bool Session::PlayerConnected(unsigned slot)const{
    if(!state || slot>=MaxPlayers)return false;
    if(state->host)return slot?state->peers[slot].seq!=0:!state->dedicated;
    if(!state->clockSeq)return false;
    if(!slot)return state->peers[0].occupant==1;
    return slot==state->self || state->peers[slot].occupant!=0;
}
int Session::PingMs(unsigned slot)const{
    if(!PlayerConnected(slot))return -1;
    return slot?state->peers[slot].ping.Reading(Now()):0;
}
void Session::SetLocationLookup(LocationLookup lookup){locationLookup=lookup;}
std::string Session::PlayerLocation(unsigned slot,double seconds)const{
    if(!PlayerConnected(slot) || !locationLookup)return {};
    const auto& pose=state->peers[slot].pose;
    if(pose.mode==Pose::Hidden)return "Location unavailable";
    const auto aboard=[this](std::string where,const auto& ship,unsigned owner){
        // Grand yachts also carry the carrier flag. Prefer their specific model.
        const int model=ship.variant?SpawnCatalog::VariantId(ship.variant):
            ship.carrier?SpawnCatalog::Carrier:ship.fighter?SpawnCatalog::Fighter:SpawnCatalog::Ship;
        where+="  |  ";
        const auto name=ShipNickname(owner);
        where+=name.empty()?SpawnCatalog::ShipName(model):name;
        return where;
    };
    // An attached suit can be a snapshot behind the hull during FTL or transit.
    if(pose.mode==Pose::Suit && pose.walking && pose.walking<=MaxShips){
        const auto& hull=state->ships[pose.walking-1].current;
        if(hull.generation && hull.ship.health>0){
            const auto& ship=hull.ship;
            if(ship.Warping())return aboard("In FTL transit",ship,ship.owner);
            if(ship.InPassage())return aboard("In wormhole transit",ship,ship.owner);
            return aboard(locationLookup(ship.system,ship.body,ship.position/Astronomy::metresPerAu,seconds),ship,ship.owner);
        }
    }
    auto where=locationLookup(pose.system,pose.body,pose.position,seconds);
    if(pose.mode==Pose::Ship){
        for(unsigned id:state->ActiveShipIds())
            if(state->ships[id].current.ship.pilot==slot)return aboard(std::move(where),pose,id);
        return aboard(std::move(where),pose,MaxShips);
    }
    return where;
}
void Session::RequestCarry(unsigned passenger,Carry style){
    const auto self=Self();
    if(self>=MaxPlayers || passenger>=MaxPlayers || passenger==self ||
       (style!=Carry::Back && style!=Carry::Shoulder))return;
    auto& rescue=state->rescue;
    auto& request=rescue.commands[self];
    request.offer=rescue.offers[passenger];
    request.passenger=std::uint8_t(passenger);
    request.style=style;
    ++request.serial;
}
void Session::ReleaseCarry(){
    const auto self=Self();
    if(self>=MaxPlayers)return;
    auto& request=state->rescue.commands[self];
    request.style=Carry::None;
    ++request.serial;
}
unsigned Session::CarrierOf(unsigned passenger)const{
    return state && passenger<MaxPlayers?state->rescue.links[passenger].carrier:MaxPlayers;
}
unsigned Session::PassengerOf(unsigned carrier)const{
    return state?state->rescue.Passenger(carrier):MaxPlayers;
}
Carry Session::CarryStyle(unsigned passenger)const{
    return state && passenger<MaxPlayers?state->rescue.links[passenger].style:Carry::None;
}
SocialState Session::SocialOf(unsigned player)const{
    if(Self()>=MaxPlayers || player>=MaxPlayers)return {};
    const auto* pair=state->social.Find(player);
    return pair?pair->Sample(Now()):SocialState{};
}
bool Session::RequestSocial(unsigned target,SocialAction action){
    return Self()<MaxPlayers && PlayerConnected(target) && state->SubmitSocial(SocialVerb::Invite,target,0,action);
}
bool Session::AcceptSocial(unsigned serial){
    return Self()<MaxPlayers && state->SubmitSocial(SocialVerb::Accept,MaxPlayers,serial);
}
bool Session::DeclineSocial(unsigned serial){
    return Self()<MaxPlayers && state->SubmitSocial(SocialVerb::Decline,MaxPlayers,serial);
}
bool Session::CancelSocial(unsigned serial){
    return Self()<MaxPlayers && state->SubmitSocial(SocialVerb::Cancel,MaxPlayers,serial);
}
bool Session::ConsumeNewBaby(){
    const auto self=Self();
    if(self>=MaxPlayers)return false;
    auto& social=state->social;
    if(state->host){
        if(!social.births[self])return false;
        social.births[self]=0;
    }else{
        if(!social.newBabies)return false;
        --social.newBabies;
    }
    return true;
}
void Session::PublishCompanion(const CompanionPose& companion){
    const unsigned self=Self();
    if(self>=MaxPlayers || state->dedicated)return;
    auto& record=state->peers[self].companion;
    if(!Valid(companion)){record={};return;}
    // Repeated per-frame publications must not silently rebind a dismissed ship.
    if(!companion.walking)record.current.generation=0;
    else if(record.current.pose.walking!=companion.walking || !record.current.generation)
        record.current.generation=ShipGeneration(companion.walking-1);
    record.current.pose=companion;
}
CompanionPose Session::CompanionOf(unsigned player)const{
    if(Self()>=MaxPlayers || player>=MaxPlayers)return {};
    const double now=Now();
    if(!state->CompanionVisible(player,now))return {};
    const auto& record=state->peers[player].companion;
    return player==state->self?record.current.pose:record.Sample(now);
}
void Session::PublishPlacedProps(const std::vector<PropPose>& props){
    const unsigned owner=Self();
    if(owner>=MaxPlayers)return;
    auto& archive=state->placed[owner];
    archive.staging.clear();
    for(const auto& prop:props){
        if(archive.staging.size()>=placedBudget)break;
        if(ValidPlaced(prop))archive.staging.push_back(prop);
    }
    if(archive.staging.size()==archive.items.size() && (archive.items.empty() ||
       !std::memcmp(archive.items.data(),archive.staging.data(),archive.items.size()*sizeof(PropPose))))return;
    state->CommitPlaced(owner,archive.revision+1);
}
const std::vector<PropPose>& Session::PlacedProps(unsigned owner)const{
    static const std::vector<PropPose> empty{};
    return state && owner<MaxPlayers?state->placed[owner].items:empty;
}
unsigned Session::PlacedRevision(unsigned owner)const{
    return state && owner<MaxPlayers?state->placedChanges[owner]:0;
}
void Session::PublishVehicles(const SurfaceFleet& vehicles){
    const auto self=Self();
    if(self>=MaxPlayers)return;
    auto& record=state->fleets[self];
    unsigned occupied=0;
    for(unsigned i=0;i<VehiclesPerPlayer;++i){
        if(vehicles[i].model>=0 && !state->input.spawned[i] && ValidFleetItem(vehicles[i])){
            occupied|=1u<<i;
            record.vehicles[i]=vehicles[i];
        }else if(record.mask&(1u<<i))record.vehicles[i]={};
    }
    record.mask=occupied;
}
const SurfaceFleet& Session::Vehicles(unsigned player)const{
    static const SurfaceFleet empty{};
    if(Self()>=MaxPlayers || player>=MaxPlayers)return empty;
    if(player==state->self)return state->fleets[player].vehicles;
    const auto& peer=state->peers[player];
    if(!peer.seq || Now()-peer.last>.6)return empty;
    // The headless simulation uses authoritative poses. Only interpolate
    // when a local observer requests the same view a player host would see.
    auto& fleet=state->fleets[player];
    if(state->dedicated && fleet.mask)fleet.Sample(state->fleetSampleTime);
    return fleet.sample;
}
const PropPose* Session::DeckProp(unsigned player)const{
    if(!PlayerConnected(player))return nullptr;
    const auto& peer=state->peers[player];
    // A client never receives an authenticated echo of its own local pose.
    if(player==state->self?!state->host:(!peer.seq || Now()-peer.last>.6))return nullptr;
    const auto& prop=peer.pose.prop;
    if(prop.Drifting() && prop.health)return &prop;
    const auto id=prop.DeckShip();
    if(id==MaxShips || !prop.seed || !PlayerConnected(ShipPlayer(id)))return nullptr;
    const auto& frame=state->ships[id].current;
    return frame.generation==prop.seed && frame.ship.health && prop.health?&prop:nullptr;
}
std::string Session::ShipNickname(unsigned owner)const{
    if(owner>=MaxShips)return {};
    if(ShipPlayer(owner)==(Active()?Self():0))return shipNames[ShipSlot(owner)].text;
    return state?state->ships[owner].label.Text():std::string{};
}
bool Session::RenameShip(unsigned owner,const std::string& name){
    if(owner>=MaxShips || ShipPlayer(owner)!=(Active()?Self():0) ||
       (state && !ShipGeneration(owner)) || name.size()>MaxShipNameBytes)return false;
    const auto first=name.find_first_not_of(' ');
    const auto text=first==std::string::npos?std::string{}:name.substr(first,name.find_last_not_of(' ')-first+1);
    if(!ValidShipName(text))return false;
    auto& local=shipNames[ShipSlot(owner)];
    if(local.text!=text){
        local.text=text;
        ++local.revision;
        if(state)state->nextNames=0;
    }
    return true;
}
void Session::SyncShipNames(double now){
    auto& s=*state;
    if(!s.host && !s.clockSeq)return;
    Message m{};
    m.kind=ShipNames;
    // Only the owner proposes changes. Retry until the host echoes the revision,
    // including after a solo fleet is brought into a new session.
    if(!s.dedicated){
        NamePage changes;
        for(unsigned slot=0;slot<VehiclesPerPlayer;++slot){
            const auto& local=shipNames[slot];
            if(!local.revision)continue;
            const auto& hull=s.ships[ShipId(s.self,slot)];
            const auto generation=s.input.spawned[slot];
            if(!generation || hull.current.generation!=generation || hull.label.revision>=local.revision)continue;
            HullLabel label{generation,local.revision};
            std::copy(local.text.begin(),local.text.end(),label.bytes.begin());
            changes.Add(slot,label);
        }
        if(changes.mask){
            if(s.host)s.ReceiveNames(s.self,changes);
            else{
                m.nonce=s.nonce;m.ticket=s.ticket;m.slot=s.self;m.Set(changes);
                s.Send(s.server,m);
            }
        }
    }
    s.nextNames=now+(s.host?1.:.25);
    if(!s.host)return;
    // Refresh late joiners and recover from lost snapshots. No pages for unnamed fleets.
    for(unsigned player=0;player<MaxPlayers;++player){
        if(player && !s.peers[player].seq)continue;
        NamePage page;
        for(unsigned slot=0;slot<VehiclesPerPlayer;++slot){
            const auto& label=s.ships[ShipId(player,slot)].label;
            if(label.revision)page.Add(slot,label);
        }
        if(!page.mask)continue;
        m.slot=player;m.Set(page);
        for(unsigned i=1;i<MaxPlayers;++i){
            const auto& dst=s.peers[i];
            if(!dst.seq)continue;
            m.nonce=dst.nonce;m.ticket=dst.ticket;m.recipient=i;
            s.Send(dst.address,m);
        }
    }
}
unsigned Session::ShipGeneration(unsigned owner)const{
    if(Self()>=MaxPlayers || owner>=MaxShips)return 0;
    return ShipPlayer(owner)==state->self?state->input.spawned[ShipSlot(owner)]:state->ships[owner].current.generation;
}
void Session::SetBodyCheck(bool (*check)(int,int,double,bool)){
    bodyCheck=check;
}
void Session::SetImmersionCheck(ImmersionCheck check){
    immersionCheck=check;
}
bool Session::CanStartFtl(const ShipState& ship)const{
    if(!state)return true;
    const auto self=Self();
    if(self>=MaxPlayers || ShipPlayer(ship.owner)!=self || ship.pilot!=self ||
       !FtlReady(ship))return false;
    const auto& s=*state;
    const auto& frame=s.ships[ship.owner].current;
    const auto& prior=frame.ship;
    return frame.generation && frame.generation==ShipGeneration(ship.owner) &&
           s.input.helm==ship.owner && s.input.helmGeneration==frame.generation &&
           prior.system==ship.system && prior.body==ship.body &&
           !prior.Warping() && prior.variant==ship.variant && prior.carrier==ship.carrier && s.CanDepart(self,prior,true);
}
void Session::PublishWarp(unsigned owner,float envelope){
    const auto self=Self();
    if(self>=MaxPlayers || ShipPlayer(owner)!=self || !std::isfinite(envelope))return;
    const auto& current=state->ships[owner].current;
    if(!current.generation || current.ship.pilot!=self || state->input.helm!=owner ||
       current.generation!=state->input.helmGeneration || state->outgoing[owner].ftlOrigin!=-1)return;
    auto ship=current.ship;
    ship.warp=1+unsigned(std::lround(62*std::clamp(envelope,0.f,1.f)));
    PublishShip(ship);
}
ShipState Session::SampleShip(unsigned owner,double now)const{
    const auto& s=*state;
    const auto& entry=s.ships[owner];
    auto sample=entry.Sample(s.self,now);
    // Even the pilot receives host-driven gate samples. Blend only
    // between accepted positions, never beyond the last clear opening.
    if(!s.host && sample.carrier && (sample.cargoTravel || entry.previous.cargoTravel)){
        const float t=float(std::clamp((now-entry.received)/PoseInterval,0.,1.));
        sample.SetGateOpening(glm::mix(entry.previous.GateOpening(),sample.GateOpening(),t));
    }
    if(sample.Moored())s.SampleStation(sample,now);
    const auto& link=entry.dock;
    if(link.phase==DockPhase::Linked && link.Follower()==owner && link.Anchor()<MaxShips){
        const auto& receiver=s.ships[link.Anchor()];
        if(receiver.dock.token==link.token)ShipDocking::Follow(sample,receiver.Sample(s.self,now));
        if(link.Anchor()==s.jets.driver && s.PendingJets(now))sample.fuel=s.jets.remaining;
    }
    // Mirror unacknowledged local controls in both individual and fleet views.
    if(sample.Warping() || !entry.Allows(s.self))return sample;
    const auto pending=[&](const ShipSwitch& request,unsigned ack){
        return request.owner==sample.owner && request.generation==entry.current.generation &&
            request.serial!=ack;
    };
    if(pending(s.input.hatch,s.hatchAck)){
        sample.open=s.input.hatch.value;
        if(sample.variant==LyraHull)sample.rampEnabled=sample.open;
    }
    if(pending(s.input.ramp,s.rampAck)){
        if(s.input.ramp.value<2)sample.rampEnabled=s.input.ramp.value;
        else if(sample.carrier)sample.TargetGate((s.input.ramp.value&1u)!=0);
        if(sample.variant==LyraHull)sample.open=sample.rampEnabled;
    }
    if(pending(s.input.dockPort,s.dockAck))ShipDocking::SetPort(sample,s.input.dockPort.value!=0);
    if(pending(s.input.gravity,s.gravityAck)){
        const unsigned value=s.input.gravity.value;
        if(value>=6 && value<=9 && GrandYacht(sample.variant)){
            const unsigned bit=1u<<((value-6)/2);
            sample.fridges=std::uint8_t((sample.fridges&~bit)|((value&1)?bit:0u));
        }
        else if(value>=4 && value<6 && GrandYacht(sample.variant))sample.shower=value&1;
        else if(value<2 || (value<4 && sample.variant==EnduranceHull))sample.SetGravity((value&1)!=0);
    }
    return sample;
}
std::optional<ShipState> Session::ShipById(unsigned owner)const{
    if(owner>=MaxShips || Self()>=MaxPlayers || !state->ships[owner].current.generation)return std::nullopt;
    return SampleShip(owner,Now());
}
bool Session::TakeShipImpact(unsigned owner){
    if(owner>=MaxShips || Self()>=MaxPlayers)return false;
    auto& entry=state->ships[owner];
    const bool pending=entry.impactPending;
    entry.impactPending=false;
    return pending;
}
std::vector<ShipState> Session::Ships()const{
    std::vector<ShipState> result;
    SampleShips(result);
    return result;
}
void Session::SampleShips(std::vector<ShipState>& result)const{
    result.clear();
    if(Self()>=MaxPlayers)return;
    const double now=Now();
    const auto active=state->ActiveShipIds();
    result.reserve(active.size());
    for(unsigned id:active)result.emplace_back(SampleShip(id,now));
}
void Session::SetDockApproach(const ShipState& follower,const ShipState& receiver){
    if(Self()>=MaxPlayers || follower.owner>=MaxShips || receiver.owner>=MaxShips)return;
    const auto& link=state->ships[follower.owner].dock;
    if(link.phase!=DockPhase::Approved || link.pilot!=state->self ||
       link.source!=follower.owner || link.target!=receiver.owner)return;
    // The receiver may move again before the next network tick. Take the
    // difference here in double precision, before packing the small offset.
    const auto inverse=glm::transpose(glm::dmat3(receiver.axes));
    state->outgoingApproach={link.token,link.target,ShipGeneration(link.target),
        glm::vec3(inverse*(follower.position-receiver.position)),
        glm::normalize(glm::quat_cast(glm::mat3(inverse)*follower.axes))};
}
void Session::AlignDockingView(std::vector<ShipState>& ships,const ShipState& local)const{
    if(Self()>=MaxPlayers || ships.empty())return;
    const double now=Now();
    for(auto& ship:ships){
        if(ship.owner>=MaxShips || ship.pilot==state->self)continue;
        const auto& entry=state->ships[ship.owner];
        const auto& pose=entry.approach.current;
        const auto& link=entry.dock;
        const bool linked=link.phase==DockPhase::Linked && link.Follower()==ship.owner;
        if(!linked && !pose.token)continue;
        const unsigned target=linked?link.Anchor():pose.target;
        if(target>=MaxShips)continue;
        if(linked && state->ships[target].dock.token!=link.token)continue;
        if(!linked && ShipGeneration(target)!=pose.generation)continue;
        auto receiver=std::find_if(ships.begin(),ships.end(),[&](const auto& other){return other.owner==target;});
        if(receiver==ships.end())continue;
        const auto& anchor=local.owner==target?local:*receiver;
        const bool aboard=ship.owner==local.owner;
        if(!ShipDocking::Compatible(aboard?local:ship,anchor))continue;
        if(linked){
            if(aboard)ShipDocking::Follow(*receiver,local);
            else ShipDocking::Follow(ship,anchor);
            continue;
        }
        // Interpolate only motion between the ships. Applying the receiver's
        // translation twice would make the gap depend on its orbital speed.
        const auto relative=entry.approach.Sample(now);
        if(aboard){
            // A passenger's camera is attached to the follower. Invert the
            // same transform so the cabin stays fixed around that camera.
            receiver->axes=local.axes*glm::transpose(glm::mat3_cast(relative.rotation));
            receiver->position=local.position-glm::dmat3(receiver->axes)*glm::dvec3(relative.offset);
        }else{
            ship.position=anchor.position+glm::dmat3(anchor.axes)*glm::dvec3(relative.offset);
            ship.axes=anchor.axes*glm::mat3_cast(relative.rotation);
        }
    }
}
void Session::SyncSurvey(MineField::Field& field)const{
    if(!state)return;
    if(state->host)field.Apply(state->accounts[0].deposits.Snapshot());
    else if(state->stockSeq)field.Apply(state->stock);
}
void Session::PublishShip(const ShipState& ship,const MineField::SurveyPose* extraction){
    const unsigned self=Self();
    if(self>=MaxPlayers || !Valid(ship))return;
    auto& s=*state;
    const auto player=ShipPlayer(ship.owner);
    const auto index=ShipSlot(ship.owner);
    auto& generation=s.input.spawned[index];
    const auto& current=s.ships[ship.owner].current;
    if(player==self && !generation){
        if(s.fleets[self].mask&(1u<<index))return;
        do generation=unsigned(RandomToken());while(!generation);
        if(ship.pilot==self)RequestPilot(ship.owner);
    }
    if(current.generation){
        const unsigned driver=current.ship.pilot==MaxPlayers?player:current.ship.pilot;
        if(driver!=self)return;
    }else if(player!=self)return;
    auto& update=s.outgoing[ship.owner];
    // Keep one exact zero-speed arrival across local physics frames and lost
    // datagrams. Resume ordinary motion when the host echoes the new body.
    if(update.ftlOrigin!=-1 && update.ship.system==ship.system && update.ship.body==ship.body &&
       ship.pilot==self && s.input.helm==ship.owner)return;
    update={ship,player==self?generation:current.generation,current.authority};
    if(ship.Moored())s.outgoingParent[ship.owner]=ShipGeneration(ship.stationParent);
    if(s.miningShip==ship.owner)s.miningShip=MaxShips;
    if(extraction && !ship.Moored() && MineralCapacity(ship.variant) && ship.pilot==self && s.input.helm==ship.owner){
        s.miningShip=ship.owner;
        s.miningSurvey=*extraction;
    }
    // A post-sale authority update can reach the pilot over UDP before the
    // TCP receipt updates their inventory. Never echo the old cargo under it.
    if(const auto* sale=PendingSale();sale && sale->action==Economy::Action::Ore &&
       player==self && sale->slot==index && sale->generation==current.generation)
        update.ship.minerals=current.ship.minerals;
    if(current.generation && current.ship.body!=127 && player==self && ship.pilot==self &&
       (current.ship.system!=ship.system || current.ship.body!=ship.body) &&
       FtlReady(ship,true) && ship.stabilizing && ship.velocity==glm::dvec3(0))
        update.ftlOrigin=current.ship.system;
    // Republish the same input serial for several unreliable updates. Bind
    // it to the seat and hull on which the player actually pressed fire.
    if(s.fireOwner==ship.owner && s.fireGeneration==update.generation &&
       s.fireAuthority==update.authority && Now()<s.repeatFireUntil)update.fire=s.fireSerial;
}
void Session::FirePulse(unsigned owner){
    const unsigned self=Self();
    if(self>=MaxPlayers || owner>=MaxShips)return;
    auto& s=*state;
    auto& update=s.outgoing[owner];
    if(!update.generation || update.ship.pilot!=self || !PulseEquipped(update.ship.variant,update.ship.fighter) ||
       update.ship.InTransit() ||
       !update.ship.powered || update.ship.health<=.25f || s.input.helm!=owner)return;
    update.fire=++s.fireSerial;
    s.fireOwner=owner;s.fireGeneration=update.generation;s.fireAuthority=update.authority;
    s.repeatFireUntil=Now()+PulseLifetime;
}
void Session::FireTurret(unsigned owner,glm::vec3 aim){
    const unsigned self=Self();
    if(self>=MaxPlayers || owner>=MaxShips || SeatedShip(self)!=owner)return;
    auto& s=*state;
    const auto& seat=s.seats[self];
    const auto& ship=s.ships[owner].current.ship;
    if(!TurretAim(aim,ship.variant,seat.seat) || s.input.passenger.serial!=seat.serial ||
       ship.InTransit() || !ship.powered || ship.health<=.25f)return;
    s.turretOrder={owner,seat.generation,s.turretOrder.serial+1,s.host?s.sequence:s.clockSeq,seat.serial,aim};
    s.repeatTurretUntil=Now()+PulseLifetime;
}
std::vector<Pulse> Session::Pulses()const{
    std::vector<Pulse> result;
    if(Self()>=MaxPlayers)return result;
    const double now=Now();
    for(const auto& entry:state->ships)for(const auto* channel:{&entry.primary,&entry.turret,&entry.starboard}){
        const auto event=channel->Recent(now);
        if(event.id)result.push_back(event.pulse);
    }
    return result;
}
unsigned Session::PulseSerial(unsigned owner,bool turret,unsigned battery)const{
    if(Self()>=MaxPlayers || owner>=MaxShips)return 0;
    const auto& ship=state->ships[owner];
    return (turret?(battery?ship.starboard:ship.turret):ship.primary).event.id;
}
unsigned Session::HubTarget(unsigned hub)const{
    if(Self()>=MaxPlayers || hub>=MaxShips)return MaxShips;
    const auto mark=state->ships[hub].mark;
    return mark.generation && mark.generation==ShipGeneration(mark.target)?mark.target:MaxShips;
}
bool Session::HubProtected(unsigned hub,unsigned target)const{
    return Self()>=MaxPlayers || state->HubProtected(hub,target);
}
bool Session::Designate(unsigned hub,unsigned generation,unsigned target,unsigned targetGeneration){
    if(Self()>=MaxPlayers || Self()!=ShipPlayer(hub) || !generation || ShipGeneration(hub)!=generation ||
       state->dedicated || (target!=MaxShips && !state->CanMark(hub,{target,targetGeneration})))return false;
    auto& s=*state;
    s.hubOrder={hub,generation,s.hubOrder.serial+1,s.host?s.sequence:s.clockSeq,{target,targetGeneration}};
    s.repeatHubUntil=Now()+.24;
    return true;
}
bool Session::SubmitAction(const GameAction& action){
    if(Self()!=action.actor || !ValidAction(action) || state->dedicated)return false;
    auto& s=*state;
    s.action={action,s.action.serial+1,s.host?s.sequence:s.clockSeq};
    s.repeatActionUntil=Now()+.24;
    return true;
}
std::vector<ActionEvent> Session::ConsumeHits(){
    std::vector<ActionEvent> result;
    if(Self()>=MaxPlayers)return result;
    const auto now=Now();
    for(auto& e:state->effects)if(!e.consumed){
        if(now-e.time<actionLifetime)result.push_back(e.result.effect);
        e.consumed=true;
    }
    return result;
}
void Session::DismissShip(unsigned owner){
    const unsigned self=Self();
    if(owner<MaxShips && ShipPlayer(owner)==(self<MaxPlayers?self:0))shipNames[ShipSlot(owner)]={};
    if(self>=MaxPlayers || ShipPlayer(owner)!=self)return;
    auto& s=*state;
    if(s.input.helm==owner)RequestPilot(MaxShips);
    s.EmptyCabin(owner);
    s.input.spawned[ShipSlot(owner)]=0;
    s.ClearShip(owner);
    if(s.miningShip==owner)s.miningShip=MaxShips;
    s.outgoing[owner]={};
}
DockStatus Session::Docking(unsigned ship)const{
    if(!state || ship>=MaxShips)return {};
    const auto& entry=state->ships[ship];
    return entry.current.generation==ShipGeneration(ship)?entry.dock:DockStatus{};
}
bool Session::SetDockControl(unsigned ship,bool whole){
    const auto link=Docking(ship);
    if(link.phase!=DockPhase::Linked || link.Other(ship)>=MaxShips ||
       state->input.helm!=ship || state->ships[ship].current.ship.pilot!=Self() ||
       whole!=(link.control==DockStatus::Control::Local))return false;
    return state->SendDock(whole?DockVerb::Pair:DockVerb::Self,ship,link.Other(ship),link.token)!=0;
}
void Session::BurnDockJets(unsigned driver,double kilograms){
    if(Self()>=MaxPlayers || driver>=MaxShips || !(kilograms>0))return;
    auto& s=*state;
    const auto& helm=s.ships[driver];
    const auto& link=helm.dock;
    if(link.Controller()!=driver || link.Follower()>=MaxShips || s.input.helm!=driver)return;
    const auto& mate=s.ships[link.Follower()].current;
    DockJets next{driver,link.token,helm.current.authority,mate.authority,mate.ship.fuel};
    if(!s.CanJet(s.self,next) || kilograms>s.JetRate(mate.ship)*.15)return;
    const double now=Now();
    if(s.jets.driver==driver && s.PendingJets(now))next.remaining=s.jets.remaining;
    // Never accumulate more unacknowledged burn than the host can accept.
    // After a packet gap the cumulative target then makes progress again
    // as soon as the receiver has a full time allowance.
    next.remaining=std::max({0.,next.remaining-kilograms,mate.ship.fuel-.6*s.JetRate(mate.ship)});
    s.jets=next;
    s.jetsUntil=now+1.2;
}
unsigned Session::RequestDock(unsigned from,unsigned to,bool automatic){
    if(Self()>=MaxPlayers || from>=MaxShips)return 0;
    const auto& hull=state->ships[from].current.ship;
    if(automatic && !ShipDocking::AutoEquipped(hull.carrier,hull.variant))return 0;
    return state->SendDock(DockVerb::Request,from,to,unsigned(automatic));
}
void Session::CancelDock(unsigned from,unsigned to,unsigned request){
    if(Self()<MaxPlayers && request)state->SendDock(DockVerb::Cancel,from,to,request);
}
DockStatus Session::IncomingDock()const{
    if(!Connected() || state->dedicated || Self()>=MaxPlayers)return {};
    // The host allows one pending request per owner, including unattended ships.
    for(const auto id:state->ActiveShipIds()){
        const auto& link=state->ships[id].dock;
        if(link.Recipient()!=id || !link.OfferedTo(Self()) || !Docking(id).token)continue;
        const auto& reply=state->dockCommand;
        if(reply.token==link.token && (reply.verb==DockVerb::Accept || reply.verb==DockVerb::Decline) &&
           Now()<state->dockRepeat)return {};
        return link;
    }
    return {};
}
bool Session::AnswerDock(const DockStatus& offer,bool accept){
    // A click belongs to the exact offer displayed, never a replacement
    // that arrived for the same ship between drawing and processing input.
    const auto link=IncomingDock();
    if(!link.token || link.token!=offer.token || link.source!=offer.source || link.target!=offer.target ||
       link.request!=offer.request)return false;
    if(!state->SendDock(accept?DockVerb::Accept:DockVerb::Decline,link.source,link.target,link.token))return false;
    if(link.phase==DockPhase::Linked)
        state->chat.AppendLocal(accept?"Shared flight approval sent":"Shared flight declined");
    else state->chat.AppendLocal(accept?"Docking approval sent":"Docking declined");
    return true;
}
bool Session::CrewAccess(unsigned ship)const{
    return !state || state->CrewAccess(ship,Self());
}
bool Session::CanAccess(unsigned ship,unsigned player)const{
    if(!state)return true;
    if(ship>=MaxShips || player>=MaxPlayers)return false;
    if(ShipPlayer(ship)==player)return true;
    const auto& record=state->ships[ship];
    return record.current.generation && record.Allows(player);
}
unsigned Session::PendingCard(unsigned ship)const{
    if(Self()>=MaxPlayers || ship>=MaxShips)return MaxPlayers;
    const auto& record=state->ships[ship];
    if(!record.cards.offer || (state->host && Now()>=record.offerUntil))return MaxPlayers;
    return record.cards.guest;
}
void Session::ScanCard(unsigned ship){
    const auto self=Self();
    if(self>=MaxPlayers || ship>=MaxShips || CanAccess(ship,self))return;
    auto& cmd=state->input.card;
    cmd={ShipGeneration(ship),std::uint16_t(cmd.serial+1),std::uint8_t(ship),CardAction::Scan};
}
void Session::DecideCard(unsigned ship,unsigned player,bool allow){
    if(player>=MaxPlayers || Self()!=ShipPlayer(ship) || PendingCard(ship)!=player)return;
    auto& cmd=state->input.card;
    cmd={state->ships[ship].cards.offer,std::uint16_t(cmd.serial+1),std::uint8_t(ship),
         allow?CardAction::Allow:CardAction::Deny};
}
void Session::RevokeCards(unsigned ship){
    if(ship>=MaxShips || Self()!=ShipPlayer(ship))return;
    auto& cmd=state->input.card;
    cmd={ShipGeneration(ship),std::uint16_t(cmd.serial+1),std::uint8_t(ship),CardAction::Revoke};
}
void Session::RequestPilot(unsigned owner){
    if(Self()>=MaxPlayers || owner>MaxShips)return;
    auto& s=*state;
    auto previous=s.input.helm;
    if(owner==MaxShips && previous<MaxShips && ShipPlayer(previous)!=s.self &&
       s.ships[previous].current.ship.pilot==s.self && s.outgoing[previous].generation){
        s.input.handoff=previous;
        s.handoffUntil=Now()+1.5;
    }else if(owner<MaxShips)s.input.handoff=MaxShips;
    s.input.helm=owner;
    s.input.helmGeneration=ShipGeneration(owner);
}
void Session::RequestSeat(unsigned ship,unsigned seat){
    if(Self()>=MaxPlayers || ship>MaxShips || (seat>=cabinSeatCount && seat!=HelmSeat))return;
    auto& request=state->input.passenger;
    ++request.serial;
    request.generation=ShipGeneration(ship);
    request.ship=std::uint8_t(ship);
    request.seat=std::uint8_t(seat);
}
unsigned Session::SeatedShip(unsigned player)const{
    if(Self()>=MaxPlayers || player>=MaxPlayers)return MaxShips;
    const auto& seat=state->seats[player];
    if(seat.ship>=MaxShips || !seat.generation)return MaxShips;
    const auto& current=state->ships[seat.ship].current;
    if(seat.generation!=current.generation || !current.ship.health || !SupportsSeat(current.ship,seat.seat) ||
       current.ship.pilot==player)return MaxShips;
    return seat.ship;
}
int Session::SeatOf(unsigned player)const{
    return SeatedShip(player)<MaxShips?int(state->seats[player].seat):-1;
}
void Session::SetHatch(unsigned owner,bool open){
    if(Self()<MaxPlayers)state->SetSwitch(state->input.hatch,owner,open);
}
void Session::SetRamp(unsigned owner,bool enabled){
    if(Self()<MaxPlayers)state->SetSwitch(state->input.ramp,owner,enabled);
}
void Session::SetCargoGate(unsigned owner,bool open){
    if(Self()>=MaxPlayers || owner>=MaxShips)return;
    state->SetSwitch(state->input.ramp,owner,open);
    state->input.ramp.value=open?3u:2u;
}
void Session::SetDockPort(unsigned owner,bool enabled){
    if(Self()<MaxPlayers && ShipPlayer(owner)==Self())state->SetSwitch(state->input.dockPort,owner,enabled);
}
void Session::SetCentrifuge(unsigned owner,bool enabled){
    if(Self()>=MaxPlayers || owner>=MaxShips)return;
    state->SetSwitch(state->input.gravity,owner,enabled);
    state->input.gravity.value=enabled?3u:2u;
}
void Session::SetGravity(unsigned owner,bool enabled){
    if(Self()<MaxPlayers)state->SetSwitch(state->input.gravity,owner,enabled);
}
void Session::SetShower(unsigned owner,bool enabled){
    if(Self()>=MaxPlayers)return;
    state->SetSwitch(state->input.gravity,owner,enabled);
    state->input.gravity.value=enabled?5u:4u;
}
void Session::SetFridge(unsigned owner,int index,bool open){
    if(Self()>=MaxPlayers || index<0 || index>1)return;
    state->SetSwitch(state->input.gravity,owner,open);
    state->input.gravity.value=std::uint8_t(6+2*index+int(open));
}
glm::vec4 Session::PilotSticks(unsigned player,unsigned ship)const{
    if(!state || player>=MaxPlayers || ship>=MaxShips)return {};
    const auto& p=state->peers[player];
    const double now=Now();
    if(!p.VisibleAt(now) || p.pose.mode!=Pose::Suit || p.pose.walking!=ship+1)return {};
    return p.StickPosition(float(p.Blend(now)));
}
std::vector<Visitor> Session::Visitors(std::size_t extraCapacity)const{
    std::vector<Visitor> result;
    SampleVisitors(result,extraCapacity);
    return result;
}
void Session::SampleVisitors(std::vector<Visitor>& result,std::size_t extraCapacity)const{
    result.clear();
    if(!state)return;
    const auto& s=*state;
    const double now=Now();
    std::array<unsigned,MaxPlayers> visible;
    unsigned count=0;
    for(unsigned i=0;i<MaxPlayers;++i)
        if(s.peers[i].VisibleAt(now))visible[count++]=i;
    if(!count)return;
    result.reserve(count+extraCapacity);
    for(unsigned index=0;index<count;++index){
        const unsigned i=visible[index];
        const auto& p=s.peers[i];
        auto& visitor=result.emplace_back();
        visitor.id=i;
        visitor.suitVelocity=now-p.last<=2*PoseInterval?p.suitVelocity:glm::dvec3{};
        auto& sample=visitor.pose;
        sample=p.pose;
        const double t=p.Blend(now);
        sample.position=glm::mix(p.previous.position,p.pose.position,t);
        sample.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(p.previous.axes),glm::quat_cast(p.pose.axes),float(t)));
        if(!s.FollowDeck(sample.prop))ClearProp(sample.prop);
        else Interpolate(sample.prop,p.previous.prop,t);
        if(sample.mode==Pose::Ship){
            sample.hatch=glm::mix(p.previous.hatch,p.pose.hatch,float(t));
            sample.ramp=glm::mix(p.previous.ramp,p.pose.ramp,float(t));
        }else if(sample.mode==Pose::Suit && sample.walking && sample.walking==p.previous.walking){
            const float a=p.previous.rampFoot,b=sample.rampFoot;
            const bool swivel=std::abs(a-ExplorerCabin::ringCar)<=.5f && std::abs(b-ExplorerCabin::ringCar)<=.5f;
            const auto passenger=[](float value){
                return value>=ExplorerCabin::passengerCar && value<=ExplorerCabin::passengerCar+.2f;
            };
            const bool inCar=passenger(a) && passenger(b);
            if(inCar)sample.rampFoot=glm::mix(a,b,float(t));
            if(swivel || inCar || (a==b && (b==ExplorerCabin::crewCar || b==ExplorerCabin::skyCar ||
                                   b==ExplorerCabin::tramCar || b==ExplorerCabin::helmTurn))){
                sample.hatch=glm::mix(p.previous.hatch,sample.hatch,float(t));
                if(swivel)sample.rampFoot=ExplorerCabin::ringCar+
                    std::remainder(a-ExplorerCabin::ringCar+float(t)*std::remainder(b-a,1.f),1.f);
            }
        }
        const bool sameDriver=sample.mode==Pose::Camera && p.previous.mode==Pose::Camera &&
            sample.controls.target<MaxPlayers && sample.controls.target==p.previous.controls.target &&
            sample.controls.slot==p.previous.controls.slot && sample.crew.y*p.previous.crew.y>0;
        if(sameDriver || (sample.walking && sample.walking==p.previous.walking))
            sample.crew=glm::mix(p.previous.crew,p.pose.crew,float(t));
        if(sample.mode==Pose::Suit && sample.walking && sample.walking==p.previous.walking)
            sample.SetPilotSticks(p.StickPosition(float(t)));
        if(t<1 && (sample.mode==Pose::Suit || (sample.mode==Pose::Ship && sample.walking && p.previous.walking)))
            for(size_t j=0;j<sample.bones.size();++j)
                sample.bones[j]=p.previous.bones[j]*(1-float(t))+p.pose.bones[j]*float(t);
    }
}
void Session::WaitForActivity(){
    if(state && state->host && state->dedicated)state->Wait();
}
int Session::Server(int argc,char** argv){
    Session server;unsigned short port;
    if(!Port(argc,argv,port) || !server.Host(port,true)){
        std::cerr<<"Cannot start UDP and TCP server. Check the port number and availability.\n";return 1;
    }
    server.state->sandboxMarket=SandboxRequested(argc,argv);
    if(server.state->sandboxMarket)std::cout<<"Sandbox market enabled. Free spawns can be sold.\n";
    std::cout<<"Planetorium dedicated server listening on UDP and TCP "<<port<<std::endl;
    for(const auto& address:server.LocalAddresses())std::cout<<"LAN address  "<<address<<std::endl;
    std::jthread lookup;
    for(int i=1;i<argc;++i)if(std::string_view(argv[i])=="--public-address"){
        lookup=std::jthread([port,router=server.FindForwards()]()mutable{
            unsigned short external=port;
            if(router.valid() && router.wait_for(std::chrono::seconds(8))==std::future_status::ready){
                const auto rules=router.get();
                if(!rules.empty() && rules.front().local==port){
                    external=rules.front().external;
                    std::cout<<"Router forwards UDP and TCP "<<external<<" to "<<port<<std::endl;
                }else if(!rules.empty()){
                    std::cout<<"Other forwarding rule found. To use it restart with --port "<<rules.front().local<<std::endl;
                }
            }
            const auto address=PublicAddress(external);
            if(address.empty())std::cerr<<"Public IPv4 lookup failed. Check the router's WAN address.\n";
            else std::cout<<"Internet address  "<<address<<"  (requires inbound UDP and TCP)"<<std::endl;
        });
        break;
    }
    SessionConsole console;
    const double start=Now();int rate=0;bool playing=true;
    double nextConsole=start;
    for(;;){
        double time=Now()-start;
        server.Tick({},time,rate,playing);
        const auto now=Now();
        if(now>=nextConsole || !server.Connected()){
            console.Refresh(GetStdHandle(STD_OUTPUT_HANDLE),server,time);
            nextConsole=now+.25;
        }
        server.WaitForActivity();
    }
}
int Session::Check(){
    {
        // A spectator sees a spin already in progress without acquiring the controls.
        Session viewer;
        viewer.state=std::make_unique<State>();
        auto& s=*viewer.state;
        s.host=true;
        auto& eye=s.peers[0].pose;
        eye.mode=Pose::Suit;eye.body=2;eye.system=0;eye.position=glm::dvec3(0);
        auto& fleet=s.fleets[0];
        fleet.mask=1;
        auto& prop=fleet.vehicles[0];
        prop.model=Fleet::firstGame+2;prop.body=2;prop.system=0;prop.position={5.,0.,0.};
        constexpr auto source=surfaceGameBase+ShipId(0,0),key=Lounge::TableKey(source,2);
        const auto now=Now();
        auto& spin=s.tables[key];
        spin.Reset(source,1,2);spin.game.round=3;spin.deadline=now+.5;
        s.Tables(now);
        float frame=0;
        if(viewer.TableView().generation || viewer.TableScene(source,2,frame).round!=3 ||
           frame<23.99f || s.tableScenes.at(key).stop!=spin.deadline)return 881;
        prop.position.x=21.;
        if(s.CanWatchTable(0,spin.game))return 882;
        prop.position.x=5.;eye.body=3;
        if(s.CanWatchTable(0,spin.game))return 883;

        // A private snapshot in the same tick must neither hide the reels nor
        // leave a readable hand behind when the observer changes focus.
        Lounge::Table poker;
        poker.Reset(0,4,Lounge::poker);
        poker.game.playing=poker.game.waiting=1;
        poker.game.hands[0].count=5;
        s.tableView=poker.For(0,now);
        s.RecordTable(s.tableView,s.tableSequence,now,0,true);
        if(viewer.TableScene(0,Lounge::poker,frame).hands[0].count!=5)return 884;
        s.tableView={};++s.tableSequence;
        if(viewer.TableScene(0,Lounge::poker,frame).generation)return 885;
        Message packet;
        packet.kind=TableSpectator;packet.seconds=.5;packet.Set(poker.For(Lounge::bot+1,now));
        const int bytes=packet.Size();
        if(packet.kind!=0x100 || bytes<=0 || packet.Get<Lounge::View>().hands[0].count)return 886;
        packet.kind=TableSnapshot;
        if(packet.Size()!=bytes || packet.seconds!=.5)return 887;
        s.RecordTable(spin.game,s.tableSequence,now,0,false);
        s.RecordTable(spin.game,s.tableSequence-1,now,Lounge::spinDuration,false);
        if(!viewer.TableScene(source,2,frame).generation || frame!=Lounge::spinFrames)return 888;
        s.RecordTable(spin.game,s.tableSequence+1,now-2.,0,false);
        if(viewer.TableScene(source,2,frame).generation)return 889;
    }
    {
        Message hello{},ack{};
        if(hello.OfferedLook()!=LookFormat::Plain)return 569;
        hello.AdvertiseLook(LookFormat::Detailed);
        ack.kind=Challenge;ack.AdvertiseLook(hello.OfferedLook());
        const auto detailed=ack.OfferedLook();
        ack.seconds=0; // Original Challenge never echoed an extension.
        const auto classic=ack.OfferedLook();
        if(hello.rate!=0x4c4b011f || detailed!=LookFormat::Detailed || classic!=LookFormat::Classic)return 570;
        hello.seconds=1.;
        ack.AdvertiseLook(hello.OfferedLook());
        if(ack.OfferedLook()!=classic || ack.seconds!=0.)return 582;
        const auto classicLook=[](Appearance::Look look){
            const Appearance::Look defaults{};
            for(unsigned i=Appearance::Cheekbones;i<Appearance::Count;++i)look.values[i]=defaults.values[i];
            return look;
        };
        Pose p{};
        p.mode=Pose::Suit;p.body=2;p.haircut=3;p.visorRaised=1;
        for(unsigned i=0;i<Appearance::Count;++i)p.look.values[i]=std::uint8_t(Appearance::options[i].Max());
        p.look[Appearance::Cheekbones]=0;p.look[Appearance::Bridge]=17;p.look[Appearance::EyeShape]=83;
        p.look[Appearance::Blemishes]=3;p.look[Appearance::Scars]=2;
        p.look[Appearance::Height]=81;p.look[Appearance::Bruises]=37;
        for(unsigned i=0;i<p.bones.size();++i){
            p.bones[i]=glm::mat4_cast(glm::angleAxis(.1f*i,glm::vec3(1,0,0)));
            p.bones[i][3]=glm::vec4(.2f*i,-.1f*i,.03f,1);
        }
        const auto custom=WirePose(p,true,detailed).Unpack(true,detailed);
        const auto legacy=WirePose(p,true).Unpack(true);
        if(!Valid(custom) || custom.look!=p.look || custom.bones!=p.bones || custom.haircut!=3 ||
           !custom.visorRaised || !Valid(legacy) || legacy.bones!=p.bones || legacy.look!=Appearance::Look{})return 560;
        auto packet=WirePose(p,true,classic);
        auto fallback=classicLook(p.look);
        const auto basic=packet.Unpack(true,classic);
        if(!Valid(basic) || basic.look!=fallback || basic.bones!=p.bones ||
           basic.look[Appearance::Height]!=50 || basic.look[Appearance::Bruises]!=0)return 580;
        if(packet.bytes[WirePose::PersonalityOffset()]!=0 || packet.bytes[WirePose::PersonalityOffset()+1]!=0xff)return 563;
        packet.bytes[WirePose::PersonalityOffset()+1]=0;
        const auto previous=packet.Unpack(true,classic);
        for(auto field:{Appearance::Top,Appearance::Bottom,Appearance::Personality,Appearance::Hosiery,Appearance::Footwear})
            fallback[field]=0;
        if(!Valid(previous) || previous.look!=fallback || previous.bones!=p.bones)return 564;
        auto sleeper=p;
        sleeper.walking=1;sleeper.variant=EnduranceHull;sleeper.sleepSlot=RingDeck::bunkCount;
        const auto bunk=WirePose(sleeper,true,detailed).Unpack(true,detailed);
        const auto oldBunk=WirePose(sleeper,true,classic).Unpack(true,classic);
        if(!Valid(bunk) || !Valid(oldBunk) || bunk.sleepSlot!=sleeper.sleepSlot || oldBunk.sleepSlot)return 581;
        // Every combination of extensions, including mixing an older garment
        // with a new one. A peer that ignores the spare byte still sees valid
        // clothes, hair, personality and exactly the original affine bones.
        for(int top=Appearance::Brassiere-1;top<=Appearance::Leotard;++top)
        for(int bottom=Appearance::Briefs-1;bottom<=Appearance::GString;++bottom)
        for(int flags=0;flags<8;++flags){
            p.look[Appearance::Top]=std::uint8_t(top);
            p.look[Appearance::Bottom]=std::uint8_t(bottom);
            p.look[Appearance::Hosiery]=flags&1;
            p.look[Appearance::Footwear]=(flags>>1)&1;
            p.look[Appearance::Personality]=(flags&4)?Appearance::feminine:4;
            auto wire=WirePose(p,true,detailed);
            const auto modern=wire.Unpack(true,detailed);
            if(!Valid(modern) || modern.look!=p.look || modern.bones!=p.bones)return 565;
            wire=WirePose(p,true,classic);
            auto& spare=wire.bytes[WirePose::PersonalityOffset()+1];
            if(top<Appearance::Brassiere && bottom<Appearance::Briefs && !(flags&3) &&
               spare!=((flags&4)?Appearance::feminine:0))return 566;
            spare=0;
            auto baseline=classicLook(p.look);
            if(top>=Appearance::Brassiere)baseline[Appearance::Top]=0;
            if(bottom>=Appearance::Briefs)baseline[Appearance::Bottom]=0;
            if(flags&4)baseline[Appearance::Personality]=0;
            baseline[Appearance::Hosiery]=baseline[Appearance::Footwear]=0;
            const auto older=wire.Unpack(true,classic);
            if(!Valid(older) || older.look!=baseline || older.bones!=p.bones)return 567;
        }
        for(auto field:{Appearance::Top,Appearance::Bottom,Appearance::Hosiery,Appearance::Footwear,
                        Appearance::Cheekbones,Appearance::Bridge,Appearance::EyeShape,Appearance::Jaw,
                        Appearance::FacialHair,Appearance::Blemishes,Appearance::Scars,Appearance::Height,Appearance::Bruises}){
            auto invalid=p;
            invalid.look[field]=std::uint8_t(Appearance::options[field].Max()+1);
            if(Valid(WirePose(invalid,true,detailed).Unpack(true,detailed)))return 568;
        }
        p.look[Appearance::Muscle]=101;
        if(Valid(WirePose(p,true,detailed).Unpack(true,detailed)))return 561;
        p.look={};p.look[Appearance::Hat]=255;
        if(Valid(WirePose(p,true,detailed).Unpack(true,detailed)))return 562;
        std::cout<<"Appearance payload, affine transforms, invalid choices and legacy fallback passed\n";
    }
    {
        auto host=std::make_unique<State>();
        host->host=true;
        const auto spawn=[&](unsigned player,unsigned slot,bool ground){
            ShipState hull;
            hull.owner=ShipId(player,slot);
            hull.body=ground?2:StellarBody;
            hull.position={double(slot)*30.,ground?6371002.:Astronomy::metresPerAu,0.};
            hull.grounded=ground;
            host->requests[player].spawned[slot]=1;
            host->ApplyShip(player,{hull,1,0},1,1.);
            return host->ships[hull.owner].current.generation!=0;
        };
        for(unsigned i=0;i<10;++i)if(!spawn(1,i,true))return 509;
        for(unsigned i=10;i<13;++i)if(!spawn(1,i,false))return 510;
        if(spawn(1,13,true) || spawn(1,14,false) || !spawn(2,0,false) || !spawn(2,1,true))return 511;
        host->ClearShip(ShipId(1,10));
        if(!spawn(1,15,false) || spawn(1,16,true))return 512;
        ShipState station;
        station.variant=StationHub;station.body=StellarBody;station.position.x=Astronomy::metresPerAu;
        for(unsigned i=0;i<=StationLimit;++i){
            station.owner=ShipId(3,i);
            host->requests[3].spawned[i]=1;
            host->ApplyShip(3,{station,1},1,1.);
            if(bool(host->ships[station.owner].current.generation)!=(i<StationLimit))return 523;
        }
        if(!spawn(3,14,false) || !spawn(3,15,false) || !spawn(3,16,false) || spawn(3,17,false))return 524;
        std::cout<<"Independent per-owner limits for landed ships, orbital ships and stations passed\n";
    }
    {
        auto host=std::make_unique<State>();
        host->host=true;
        ShipState hull;
        hull.owner=0;hull.body=2;hull.open=1;hull.hatch=1;
        host->StoreShip(0,{hull,1},1,1.);
        const auto show=[&](Pose pose){
            host->FilterBoarding(1,pose,true);
            host->peers[1].pose=pose;
            return pose.walking;
        };
        Pose crew{};
        crew.mode=Pose::Suit;crew.walking=1;crew.system=hull.system;crew.body=hull.body;
        if(!show(crew) || host->chat.revision!=1 ||
           host->chat.history.back().find("Unknown boarder Player 2 boarded Player 1's Explorer")==std::string::npos)return 626;
        auto& live=host->ships[0].current.ship;
        live.open=0;live.hatch=0;
        Pose pose{};
        pose.mode=Pose::Hidden;show(pose);
        if(!show(crew) || host->chat.revision!=1)return 627;
        live.pilot=1;pose.mode=Pose::Ship;show(pose);
        live.pilot=MaxPlayers;
        if(!show(crew) || host->chat.revision!=1)return 628;
        pose.mode=Pose::Suit;show(pose);
        if(show(crew) || host->chat.revision!=1)return 629;
        live.open=1;live.hatch=1;
        if(!show(crew) || host->chat.revision!=2)return 630;
        host->StoreShip(0,{hull,2},2,2.);
        if(!show(crew) || host->chat.revision!=3)return 631;
        std::cout<<"Boarding model name, closed door, menu, helm and hull replacement passed\n";
    }
    {
        ShipState kite;
        kite.owner=0;kite.body=2;kite.variant=KiteHull;
        kite.position={0,6600000,0};
        kite.axes=glm::mat3_cast(glm::angleAxis(.35f,glm::vec3(0,1,0)));
        const auto axes=glm::dmat3(kite.axes);
        std::vector<Visitor> visible(1);
        const auto scan=[&]{
            return KiteRecovery::Nearest(visible,0,kite.owner,kite.system,kite.body,
                                         kite.position/Astronomy::metresPerAu,axes);
        };
        const auto suit=[&](unsigned id,glm::dvec3 local){
            Pose p;
            p.mode=Pose::Suit;p.body=kite.body;p.system=kite.system;
            p.position=(kite.position+axes*local)/Astronomy::metresPerAu;
            TrackEvaAirlock(p,{kite});
            return Visitor{id,WirePose(p).Unpack()};
        };
        visible[0]=suit(1,{0,0,-104.8});
        if(visible[0].pose.hatch!=1 || scan().id!=1 || std::abs(scan().distance-100.)>.001)return 990;
        visible.push_back(suit(2,{3,0,-8.8}));
        // Near the hatch the owner-relative sample cancels network drift.
        visible[1].pose.position.z+=120./Astronomy::metresPerAu;
        const auto fix=scan();
        if(fix.id!=2 || glm::length(fix.offset-glm::dvec3(3,0,-4))>.001 ||
           std::abs(fix.distance-5.)>.001)return 991;
        visible[0]=suit(1,{0,0,-2050});
        const auto candidate=visible[1];
        auto& other=visible[1];
        for(int mode:{Pose::Camera,Pose::Ship,Pose::Hidden}){
            other.pose.mode=mode;
            if(scan().id!=MaxPlayers)return 992;
        }
        const auto ignored=[&](auto change){
            other=candidate;
            change(other);
            return scan().id==MaxPlayers;
        };
        if(!ignored([](Visitor& v){v.id=0;}) || !ignored([](Visitor& v){++v.pose.system;}) ||
           !ignored([](Visitor& v){++v.pose.body;}) || !ignored([](Visitor& v){v.pose.hatch=0;}) ||
           !ignored([](Visitor& v){v.pose.walking=1;v.pose.hatch=1;}) ||
           !ignored([](Visitor& v){v.pose.vitality=CrewRemains::fresh;}))return 993;
        std::cout<<"Kite recovery, nearest free EVA suit, airlock offset and visitor exclusions passed\n";
    }
    {
        // Duplicate relays must not finish a blend. A new docking attempt
        // or a different target generation must not inherit the last pose.
        DockTrack track;
        DockPose pose{1,2,3,{0,0,10}};
        track.Update(pose,1.);
        pose.offset.z=6;
        track.Update(pose,1.1);
        track.Update(pose,1.13);
        if(std::abs(track.Sample(1.15).offset.z-8.f)>.001f)return 503;
        pose.offset.z=30;
        ++pose.token;
        track.Update(pose,1.16);
        if(track.Sample(1.16).offset.z!=30)return 504;
        ++pose.generation;
        pose.offset.z=0;
        track.Update(pose,1.17);
        if(track.Sample(1.17).offset.z!=0)return 505;
    }
    {
        // An owner's consent permits approach. Only a physical lock shares clearance.
        auto host=std::make_unique<State>();
        host->host=true;
        constexpr unsigned pilot=1,receiver=2,other=3,from=ShipId(pilot,4),to=ShipId(receiver,7);
        ShipState ranger,ring;
        ranger.owner=from;ranger.variant=RangerHull;ranger.pilot=pilot;ranger.powered=1;
        ring.owner=to;ring.variant=EnduranceHull;
        ranger.body=ring.body=2;ranger.rampFoot=ring.rampFoot=ExplorerCabin::deck;
        ring.position={0,6900000,0};ranger.position=ring.position-glm::dvec3(0,0,80);
        host->StoreShip(from,{ranger,1},1,0.);
        host->StoreShip(to,{ring,2},1,0.);
        auto& source=host->ships[from];
        auto& target=host->ships[to];
        auto send=[&](unsigned actor,DockVerb verb,double now,unsigned token=0){
            host->SendDock(verb,from,to,token);
            host->ApplyDock(actor,host->dockCommand,now);
        };
        auto phase=[&](DockPhase expected){
            return source.dock.phase==expected && target.dock.phase==expected && source.dock.token==target.dock.token;
        };
        source.current.ship.variant=0;
        send(pilot,DockVerb::Request,.5,1);
        if(!phase(DockPhase::Idle))return 506; // A base hull cannot request auto by forging its flight mode.
        send(pilot,DockVerb::Request,1.);
        send(other,DockVerb::Accept,2.,target.dock.token);
        if(!phase(DockPhase::Requested) || source.Allows(receiver) || target.Allows(pilot))return 493;
        send(receiver,DockVerb::Decline,3.,target.dock.token);
        if(!phase(DockPhase::Idle) || target.current.ship.open)return 494;
        source.current.ship.variant=RangerHull;
        send(pilot,DockVerb::Request,4.);
        send(receiver,DockVerb::Accept,35.,target.dock.token);
        host->AdvanceDocks(35.);
        if(!phase(DockPhase::Idle) || target.current.ship.open)return 495;
        send(pilot,DockVerb::Request,36.);
        host->SendDock(DockVerb::Accept,from,to,target.dock.token);
        const auto delayed=host->dockCommand;
        host->ClearShip(to);
        host->StoreShip(to,{ring,3},2,37.);
        send(pilot,DockVerb::Request,38.,1);
        host->ApplyDock(receiver,delayed,39.);
        if(!phase(DockPhase::Requested) || target.current.ship.open)return 496;
        send(receiver,DockVerb::Accept,40.,target.dock.token);
        auto& a=source.current.ship;
        auto& b=target.current.ship;
        if(!phase(DockPhase::Approved) || !b.open || !b.rampEnabled)return 497;
        if(source.dockUntil!=75.)return 507;
        ShipDocking::SetPort(a,true);b.hatch=b.ramp=1;
        if(!a.floorDock || a.open || a.rampEnabled)return 502;
        host->AdvanceDocks(41.);
        if(!phase(DockPhase::Approved) || source.Allows(receiver) || target.Allows(pilot))return 498;
        ShipDocking path;
        path.Begin(a,b,target.current.generation);
        glm::dmat3 axes;
        path.Pose(b,path.duration,a.position,axes);a.axes=glm::mat3(axes);
        a.velocity.z=1.;
        host->AdvanceDocks(41.8);
        if(!phase(DockPhase::Approved) || source.Allows(receiver) || target.Allows(pilot))return 508;
        a.velocity={};
        host->AdvanceDocks(42.);
        if(!phase(DockPhase::Linked) || !source.Allows(receiver) || !target.Allows(pilot) ||
           source.Allows(other) || target.Allows(other))return 499;
        host->requests[pilot].helm=from;
        host->requests[pilot].helmGeneration=source.current.generation;
        send(other,DockVerb::Pair,42.1,source.dock.token);
        if(source.dock.Requester()!=MaxShips)return 514;
        a.powered=0;
        send(pilot,DockVerb::Pair,42.15,source.dock.token);
        if(source.dock.Requester()!=MaxShips)return 520;
        a.powered=1;
        send(pilot,DockVerb::Pair,42.2,source.dock.token);
        const auto vote=source.dock;
        send(pilot,DockVerb::Accept,42.3,vote.token);
        if(!vote.OfferedTo(receiver) || source.dock.Controller()!=MaxShips)return 515;
        host->AdvanceDocks(73.);
        if(!phase(DockPhase::Linked) || source.dock.Requester()!=MaxShips)return 516;
        send(pilot,DockVerb::Pair,74.,source.dock.token);
        send(receiver,DockVerb::Accept,74.1,vote.token);
        if(source.dock.Controller()!=MaxShips || source.dock.Requester()!=from)return 517;
        send(receiver,DockVerb::Accept,74.2,target.dock.token);
        if(source.dock.Controller()!=from || target.dock.Anchor()!=from)return 518;
        // A valid helm is still restricted to a powered mate, the current
        // docking grant and the actual flow rate of that hull's jets.
        const double fuel=b.fuel;
        DockJets burn{from,source.dock.token,source.current.authority,target.current.authority,fuel-.25};
        b.powered=0;
        host->ApplyJets(pilot,burn,74.21);
        b.powered=1;
        host->ApplyJets(receiver,burn,74.22);
        auto invalid=burn;
        ++invalid.mateAuthority;
        host->ApplyJets(pilot,invalid,74.23);
        invalid=burn;invalid.remaining=0;
        host->ApplyJets(pilot,invalid,74.24);
        if(b.fuel!=fuel)return 521;
        host->ApplyJets(pilot,burn,74.25);
        host->ApplyJets(pilot,burn,74.26);
        if(b.fuel!=fuel-.25)return 522;
        source.Assign(MaxPlayers);
        host->AdvanceDocks(75.);
        if(source.dock.Controller()!=MaxShips || !phase(DockPhase::Linked))return 519;
        target.cards.grants=1u<<pilot;
        send(pilot,DockVerb::Cancel,76.,source.dock.request);
        if(!phase(DockPhase::Idle) || source.Allows(receiver) || !target.Allows(pilot) ||
           ShipDocking::Deployed(a) || ShipDocking::Deployed(b))return 500;
        host->ClearShip(to);
        ring.owner=ShipId(pilot,7);
        host->StoreShip(ring.owner,{ring,4},1,77.);
        host->StoreShip(from,{ranger,1},2,77.);
        host->SendDock(DockVerb::Request,from,ring.owner,0);
        host->ApplyDock(pilot,host->dockCommand,78.);
        if(source.dock.phase!=DockPhase::Approved || !host->ships[ring.owner].current.ship.open ||
           source.dockUntil!=318.)return 501;
    }
    {
        Session solo;
        constexpr auto id=ShipId(0,VehiclesPerPlayer-1);
        if(!solo.RenameShip(id,"  Aster  ") || solo.ShipNickname(id)!="Aster" ||
           solo.RenameShip(id,"A|B") || solo.RenameShip(id,"A\nB") ||
           solo.RenameShip(id,"\xff") || solo.RenameShip(id,std::string(MaxShipNameBytes+1,'x')) ||
           solo.RenameShip(ShipId(1,0),"Guest") || solo.RenameShip(MaxShips,"Invalid") ||
           solo.ShipNickname(id)!="Aster")return 473;
        solo.DismissShip(id);
        if(!solo.ShipNickname(id).empty())return 474;
    }
    if(locationLookup){
        Session preview;
        preview.state=std::make_unique<State>();
        preview.state->host=true;
        auto& player=preview.state->peers[0].pose;
        player.mode=Pose::Ship;player.body=2;player.fighter=1;
        if(preview.PlayerLocation(0,0)!="Earth / Solar System  |  Vesper")return 467;
        auto& frame=preview.state->ships[ShipId(1,3)].current;
        frame.generation=1;frame.ship.owner=ShipId(1,3);frame.ship.body=2;
        frame.ship.variant=MeridianHull;frame.ship.carrier=1;
        player.mode=Pose::Suit;player.fighter=0;player.walking=std::uint8_t(frame.ship.owner+1);
        if(preview.PlayerLocation(0,0)!="Earth / Solar System  |  Meridian")return 468;
        frame.ship.body=127;frame.ship.orbitNormal.y=1;frame.ship.variant=VesperaHull;
        if(preview.PlayerLocation(0,0)!="In wormhole transit  |  Vespera")return 469;
        frame.generation=0;
        if(preview.PlayerLocation(0,0)!="Earth / Solar System")return 470;
    }
    {
        // Crew TV is scoped to a particular visit and ship generation.
        // This check needs no browser, remote media or running server.
        auto host=std::make_unique<State>();
        host->host=true;
        constexpr unsigned id=ShipId(0,1),guest=1;
        auto& record=host->ships[id];
        record.current.generation=8;
        auto& yacht=record.current.ship;
        yacht.owner=id;yacht.variant=MeridianHull;yacht.carrier=1;yacht.body=2;
        yacht.position={0.,6400000.,0.};
        auto& member=host->peers[guest];
        member.seq=1;member.last=12.;
        auto& suit=member.pose;
        suit.mode=Pose::Suit;suit.system=yacht.system;suit.body=yacht.body;
        suit.walking=id+1;
        suit.crew=GrandDeck::Seat(GrandDeck::officeSeats);
        suit.position=(yacht.position+glm::dvec3(suit.crew))/Astronomy::metresPerAu;
        if(host->TvShip(guest,12.)!=MaxShips)return 434;
        record.cards.grants=1u<<guest;
        if(host->TvShip(guest,12.)!=id || host->TvShip(guest,13.)!=MaxShips)return 435;
        ShipInput valve{};
        valve.gravity={8,1,id,5};
        host->ApplyInput(guest,suit,valve);
        if(!yacht.shower || yacht.gravity)return 481;
        auto outside=suit;
        outside.crew={0,GrandDeck::floor+.88f,GrandDeck::origin};
        outside.position=(yacht.position+glm::dvec3(outside.crew))/Astronomy::metresPerAu;
        valve.gravity={8,2,id,4};
        host->ApplyInput(guest,outside,valve);
        if(!yacht.shower)return 482;
        valve.gravity={8,3,id,4};
        host->ApplyInput(guest,suit,valve);
        if(yacht.shower || yacht.gravity)return 483;
        auto aisle=outside;
        aisle.crew={GrandDeck::fridgeX[0],GrandDeck::floor+.88f,GrandDeck::origin-6.35f};
        aisle.position=(yacht.position+glm::dvec3(aisle.crew))/Astronomy::metresPerAu;
        valve.gravity={8,4,id,7};
        host->ApplyInput(guest,aisle,valve);
        if(yacht.fridges!=1 || yacht.shower || yacht.gravity)return 491;
        valve.gravity={8,5,id,9};
        host->ApplyInput(guest,aisle,valve);
        valve.gravity={8,6,id,6};
        host->ApplyInput(guest,outside,valve);
        if(yacht.fridges!=1)return 492;
        valve.gravity={8,7,id,6};
        host->ApplyInput(guest,aisle,valve);
        if(yacht.fridges)return 493;
        Message m{};
        m.kind=TvWatch;
        m.Set(TvVisit{id,7,1});
        host->ReceiveTv(guest,m,12.);
        if(!host->televisions.empty())return 436;
        const TvVisit visit{id,8,2};
        m.Set(visit);
        host->ReceiveTv(guest,m,12.);
        if(!host->televisions.contains(id) || member.tv.visit!=visit)return 437;
        auto& room=host->televisions.at(id);
        room.state.url="https://example.org/watch";
        room.state.seconds=10.;room.state.playing=true;room.updated=3.;
        m.kind=TvSnapshot;WriteTv(m,room,visit,12.);
        TvState joined;
        if(m.Size()!=offsetof(Message,payload)+offsetof(TvPacket,url)+room.state.url.size() ||
           !ReadTv(m.Get<TvPacket>(),joined) || joined.url!=room.state.url ||
           joined.seconds!=19. || !joined.playing)return 438;
        room.state.playing=false;
        if(room.Position(90.)!=10.)return 439;
        auto malformed=m.Get<TvPacket>();
        malformed.length=TvPacket::maxUrlBytes+1;
        m.Set(malformed);
        if(m.Size() || ReadTv(malformed,joined))return 440;
        // The same guests hear the yacht's sound system, including late
        // arrivals. Only an awake operator at the booth may edit the queue.
        Message order{};
        order.kind=ClubUpdate;order.seq=1;order.Set(ClubOrder{visit,1});
        host->ReceiveClub(guest,order,12.);
        if(!host->clubs.empty() || member.clubAck!=1)return 1090;
        suit.crew={5.4f,9.08f,100.3f};
        suit.position=(yacht.position+glm::dvec3(suit.crew))/Astronomy::metresPerAu;
        host->ReceiveClub(guest,order,12.);
        if(!host->clubs.empty())return 1091;
        order.seq=2;
        host->ReceiveClub(guest,order,12.);
        host->ReceiveClub(guest,order,12.);
        if(!host->clubs.contains(id) || host->clubs.at(id).mix.Count()!=1)return 1092;
        order.seq=3;order.Set(ClubOrder{visit,4});
        host->ReceiveClub(guest,order,12.25);
        const auto later=host->clubs.at(id).At(12.+Disco::Duration(1)+.5);
        if(later.Track()!=4 || later.Count()!=1 || std::abs(later.elapsed-.5f)>.001f)return 1093;
        order.seq=4;order.Set(ClubOrder{{id,7,2},6});
        host->ReceiveClub(guest,order,12.3);
        if(host->clubs.at(id).mix.Count()!=2 || member.clubAck!=3)return 1094;
        order.Set(ClubOrder{visit,5});
        host->ReceiveClub(guest,order,12.4);
        const auto skipped=host->clubs.at(id).mix;
        if(skipped.Track()!=4 || skipped.elapsed!=0 || room.state.seconds!=10.)return 1095;
        auto listener=std::make_unique<State>();
        listener->self=guest;listener->clockSeq=1;listener->lastServer=12.;
        listener->peers[0].supportsTv=true;
        listener->peers[guest].pose=suit;
        listener->ships[id].current=record.current;
        listener->ships[id].cards.grants=1u<<guest;
        listener->viewer.visit=listener->clubVisit=visit;
        Message packet{};
        packet.kind=ClubSnapshot;packet.seq=2;packet.Set(ClubPlayback{visit,skipped,4});
        listener->ReceiveClub(0,packet,12.4);
        if(!listener->clubs.contains(id) || listener->clubs.at(id).mix.Track()!=4)return 1096;
        packet.seq=1;packet.Set(ClubPlayback{visit,{},4});
        listener->ReceiveClub(0,packet,12.4);
        packet.seq=3;packet.Set(ClubPlayback{visit,{9,0},4});
        listener->ReceiveClub(0,packet,12.4);
        if(listener->clubs.at(id).mix.Track()!=4 || listener->clubSequence!=2)return 1097;
        record.cards.grants=0;
        if(host->TvShip(guest,12.)!=MaxShips)return 441;
        order.seq=5;order.Set(ClubOrder{visit,6});
        host->ReceiveClub(guest,order,12.5);
        if(host->clubs.at(id).mix.Track()!=4 || member.clubAck!=4)return 1098;
        ++record.current.generation;
        host->SyncTv(12.);
        if(!host->televisions.empty())return 442;
        host->ClearShip(id);
        if(host->clubs.contains(id))return 1099;
    }
    {
        using Economy::Action;
        using Economy::Result;
        auto host=std::make_unique<State>();
        host->host=true;
        constexpr unsigned seller=1,bay=2,id=ShipId(seller,bay);
        auto& player=host->peers[seller];
        player.seq=1;
        auto& suit=player.pose;
        suit.mode=Pose::Suit;suit.body=2;
        auto& item=suit.prop;
        item.system=suit.system;item.body=suit.body;item.driver=seller;
        item.model=PickupMesh::Id(PickupMesh::Kind::Quartz);
        auto staleSuit=suit;
        const auto& wallet=host->accounts[seller].wallet;
        unsigned serial=0;
        auto sell=[&](Economy::Order order){
            order.serial=++serial;
            return host->Exchange(seller,order);
        };
        if(sell({Action::Held,unsigned(item.model)}).result!=Result::Denied ||
           item.model!=staleSuit.prop.model || wallet.credits)return 445;
        host->sandboxMarket=true;
        if(sell({Action::Held,unsigned(item.model+1)}).result!=Result::Missing || wallet.credits)return 410;
        const auto held=sell({Action::Held,unsigned(item.model)});
        if(held.result!=Result::Accepted || held.paid!=Economy::Price(staleSuit.prop.model) ||
           item.model!=-1 || wallet.credits!=held.paid)return 411;
        host->FilterPlayerProp(seller,staleSuit,false);
        if(staleSuit.prop.model!=-1 || sell(held.order).result!=Result::Missing || wallet.credits!=held.paid)return 412;

        auto& entry=host->ships[id];
        auto& frame=entry.current;
        auto& ship=frame.ship;
        frame.generation=host->requests[seller].spawned[bay]=7;
        frame.authority=1;
        ship.owner=id;ship.body=2;ship.variant=3;ship.grounded=1;ship.health=.5f;
        ship.position={0,6400000,0};ship.minerals={2,5,3};
        const Economy::Order hull{Action::Hull,0,bay,frame.generation};
        if(sell(hull).result!=Result::Loaded || !Valid(ship))return 413;
        ship.pilot=seller;
        const auto loaded=frame;
        if(sell({Action::Ore,1,bay,7,6}).result!=Result::Missing || ship.minerals!=loaded.ship.minerals)return 414;
        const auto ore=sell({Action::Ore,1,bay,7,4});
        const auto paid=wallet.credits;
        if(host->Exchange(seller,ore.order).result!=Result::Accepted || wallet.credits!=paid)return 446;
        if(ore.result!=Result::Accepted || ore.paid!=4*Economy::oreRates[1] ||
           ore.remaining!=std::array<unsigned,3>{2,1,3} || frame.authority==loaded.authority)return 415;
        // A delayed physics update cannot restore material already sold.
        host->ApplyShip(seller,loaded,2,1.);
        if(ship.minerals!=ore.remaining || sell(hull).result!=Result::Occupied)return 416;
        entry.Assign(MaxPlayers);
        const auto rest=sell({Action::Ore,3,bay,7});
        const auto subtotal=held.paid+Economy::OrePrice(loaded.ship.minerals);
        if(rest.result!=Result::Accepted || rest.paid!=Economy::OrePrice(ore.remaining) ||
           Economy::OrePrice(ship.minerals) || wallet.credits!=subtotal)return 417;
        if(sell({Action::Hull,0,bay,6}).result!=Result::Missing || frame.generation!=7)return 418;
        const auto parked=frame;
        if(host->ActiveShipIds().size()!=1 || host->ActiveShipIds().front()!=id)return 443;
        host->sandboxMarket=false;
        if(sell(hull).result!=Result::Denied || frame.generation!=7 || wallet.credits!=subtotal)return 447;
        host->sandboxMarket=true;
        const auto sold=sell(hull);
        const auto total=subtotal+Economy::HullPrice(parked.ship);
        if(sold.result!=Result::Accepted || frame.generation || wallet.credits!=total)return 419;
        if(!host->ActiveShipIds().empty())return 444;
        host->ApplyShip(seller,parked,3,2.);
        if(frame.generation || sell(hull).result!=Result::Missing || wallet.credits!=total)return 420;
    }
    {
        // A pilot may request extraction, never specify a yield. Exercise
        // the same host path for forged loads, bad aim and post-sale retries.
        auto host=std::make_unique<State>();
        host->host=true;
        constexpr unsigned pilot=1,id=ShipId(pilot,0);
        host->peers[pilot].seq=1;
        auto& input=host->requests[pilot];
        input.spawned[0]=input.helmGeneration=1;input.helm=id;
        ShipState ship{};
        ship.owner=id;ship.pilot=pilot;ship.variant=4;ship.body=2;
        ship.position={0,7200000,0};ship.powered=1;ship.minerals={0,12000,0};
        auto& frame=host->ships[id].current;
        host->ApplyShip(pilot,{ship,1,0},1,1.);
        if(frame.ship.pilot!=pilot || Economy::OrePrice(frame.ship.minerals))return 448;
        MineField::SurveyPose survey{ship.position,ship.axes};
        auto attempt=[&](unsigned serial,double time){
            host->ApplyShip(pilot,{ship,1,frame.authority},serial,time,&survey);
        };
        ship.powered=0;attempt(2,2.);
        ship.powered=1;ship.axes[0].x=ship.axes[2].z=-1;attempt(3,3.);
        ship.axes=glm::mat3(1);survey.position.y+=500;attempt(4,4.);
        survey.position=ship.position={0,6371000,0};attempt(5,5.);
        if(Economy::OrePrice(frame.ship.minerals))return 449;
        survey.position=ship.position={0,7200000,0};attempt(6,60.);
        const auto cargo=frame.ship.minerals;
        if(cargo[0]+cargo[1]+cargo[2]!=12)return 450;
        attempt(6,61.);attempt(7,60.);
        if(frame.ship.minerals!=cargo)return 451;
        const auto sale=host->Exchange(pilot,{Economy::Action::Ore,3,0,1,0,1});
        if(sale.result!=Economy::Result::Accepted || sale.paid!=Economy::OrePrice(cargo))return 452;
        host->ApplyShip(pilot,{ship,1,frame.authority},8,62.);
        if(Economy::OrePrice(frame.ship.minerals))return 453;
    }
    {
        using Result=PropTransfers::Result;
        PropTransfers transfer;
        PropTransfers::Allowance quota;
        PropTransfers::Pipe pipe;
        std::string malformed(6,'x');
        malformed[0]=char(255);
        std::uint32_t n=SharedProp::maxBytes+1;
        std::memcpy(malformed.data()+1,&n,sizeof(n));
        if(transfer.Receive(pipe,&quota,malformed,1.)!=Result::Invalid)return 245;
        n=1;
        std::memcpy(malformed.data()+1,&n,sizeof(n));
        if(transfer.Receive(pipe,&quota,malformed,1.)!=Result::Rejected || !transfer.Models().empty())return 246;
        malformed[0]=0; // A submitter cannot choose a catalog slot.
        if(transfer.Receive(pipe,&quota,malformed,1.)!=Result::Invalid)return 247;
        FleetPage page{};
        page.vehicles[0].model=SharedProp::first;page.vehicles[0].body=2;
        if(!Valid(page.vehicles[0]))return 248;
        FleetRecord record{};
        record.Presence(1);record.Receive(page,1,1.);
        if(record.vehicles[0].model!=-1)return 249;
    }
    {
        PropPose prop;
        prop.model=0;prop.body=0;prop.childSeat=MaxPlayers;
        prop.modMask=255;prop.wornMods={1,255};
        if(!Valid(prop))return 236;
        Peer legacy;
        legacy.FilterMods(prop);
        unsigned seat=0;
        std::memcpy(&seat,reinterpret_cast<const unsigned char*>(&prop)+offsetof(PropPose,childSeat),sizeof(seat));
        if(seat!=MaxPlayers)return 237;
        prop.childSeat=MaxPlayers+1;
        if(Valid(prop))return 238;
    }
    {
        auto host=std::make_unique<State>();
        constexpr auto id=ShipId(0,VehiclesPerPlayer-1);
        auto& entry=host->ships[id];
        auto& hull=entry.current.ship;
        entry.current.generation=7;
        hull.owner=id;hull.carrier=1;hull.body=2;hull.position={0,6400000,0};
        hull.gravity=entry.previous.gravity=1;
        Pose visitor{};
        visitor.mode=Pose::Suit;visitor.rescuable=1;visitor.body=hull.body;
        visitor.walking=id+1;visitor.crew={0,-.74f,-22};
        visitor.position=(hull.position+glm::dvec3(visitor.crew))/Astronomy::metresPerAu;
        visitor.deckSpawn={0,CargoDeck::floor,-20};
        visitor.prop.model=6;visitor.prop.system=hull.system;visitor.prop.body=hull.body;
        visitor.prop.SetDeckShip(id,entry.current.generation,42);
        visitor.prop.position=glm::dvec3(visitor.deckSpawn);
        auto placed=WirePose(visitor).Unpack();
        if(placed.prop.DeckShip()!=id || placed.prop.DeckSerial()!=42 || placed.deckSpawn!=visitor.deckSpawn ||
           glm::distance(placed.prop.position,visitor.prop.position)>.002 || ValidFleetItem(placed.prop) ||
           !host->AllowProp(0,placed,{}) || host->AllowProp(1,placed,{}))return 290;
        auto surface=placed;
        surface.prop.driver=MaxPlayers;surface.prop.position+=hull.position;
        if(host->AllowProp(1,surface,{}) || ValidFleetItem(surface.prop))return 291;
        // Beyond 65.534 m the old signed forward coordinate saturated.
        // Preserve millimetre placement and apply the host hull's layout,
        // even when a visitor's pose carries no yacht variant of its own.
        auto bowProp=visitor;
        bowProp.bones.fill(glm::mat4(1));
        bowProp.crew={0,9.12f,98.f};
        bowProp.position=(hull.position+glm::dvec3(bowProp.crew))/Astronomy::metresPerAu;
        bowProp.deckSpawn={0,ExplorerCabin::upperDeck,100.f};
        bowProp.prop.position=glm::dvec3(bowProp.deckSpawn);
        auto decoded=WirePose(bowProp).Unpack();
        if(!Valid(decoded) || glm::distance(decoded.prop.position,bowProp.prop.position)>.002 ||
           host->AllowProp(0,decoded,{}))return 961;
        for(unsigned variant:{MeridianHull,VesperaHull}){
            hull.variant=variant;
            if(!Rescue::Supported(hull,decoded.crew) || !host->AllowProp(0,decoded,{}) ||
               host->AllowProp(1,decoded,{}))return 962;
            auto detached=decoded;
            detached.prop.driver=MaxPlayers;
            detached.prop.position+=hull.position;
            if(host->AllowProp(1,detached,{}) || Rescue::Supported(hull,{6,9.12f,11}))return 963;
        }
        hull.variant=0;
        entry.cards.grants=1u<<1;
        if(!host->AllowProp(1,placed,{}))return 292;
        auto distant=placed;
        distant.deckSpawn.x=8;distant.prop.position.x=8;
        if(host->AllowProp(1,distant,placed))return 293;
        entry.cards.grants=0;
        auto away=placed;away.walking=0;
        if(!host->AllowProp(1,away,placed))return 294;
        away.prop.SetDeckShip(id,entry.current.generation,43);
        if(host->AllowProp(1,away,placed))return 295;
        auto moving=placed;moving.prop.position.y+=.1;moving.prop.velocity.y=2;
        if(host->AllowProp(1,moving,placed))return 296;
        hull.gravity=0;
        if(!host->AllowProp(1,moving,placed))return 297;
        moving.prop.position.y=10;
        if(host->AllowProp(1,moving,placed))return 298;
        // The same placement protocol must keep a crate on the rotating
        // deck without moving its anchor or granting an uncleared visitor.
        hull.carrier=0;hull.variant=EnduranceHull;hull.rotor={23101,65535,0};
        auto ring=visitor;
        const auto base=RingDeck::Basis(11.f/RingDrive::radius);
        ring.crew=hull.rotor.Rotation()*(glm::vec3(0,RingDrive::axisHeight,0)-
                  RingDeck::Basis(13.f/RingDrive::radius)[1]*(RingDrive::radius-RingDeck::hip));
        ring.position=(hull.position+glm::dvec3(ring.crew))/Astronomy::metresPerAu;
        ring.deckSpawn=glm::vec3(0,RingDrive::axisHeight,0)-
            base[1]*float(CabinProps::RestRadius(glm::dmat3(1),glm::dvec3(Fleet::models[6].halfSize)));
        ring.prop.position=ring.deckSpawn;ring.prop.axes=base;
        auto mounted=WirePose(ring).Unpack();
        if(!host->AllowProp(0,mounted,{}) || host->AllowProp(1,mounted,{}))return 310;
        entry.cards.grants=1u<<1;
        if(!host->AllowProp(1,mounted,{}))return 311;
        hull.rotor.Advance(1.f);
        if(!host->AllowProp(1,mounted,mounted))return 312;
        auto shifted=mounted;shifted.prop.position.y+=.12;
        if(host->AllowProp(1,shifted,mounted))return 313;
        // Public visitors may use the concourse without a private card,
        // but cannot obstruct counters, reserve the lift, or move fixtures.
        hull.variant=StationHub;hull.gravity=1;entry.cards.grants=0;
        auto hub=visitor;
        hub.crew={0,.91f,6};hub.deckSpawn={0,0,8};
        hub.position=(hull.position+glm::dvec3(hub.crew))/Astronomy::metresPerAu;
        hub.prop.position=hub.deckSpawn;
        auto fixture=WirePose(hub).Unpack();
        if(!host->AllowProp(1,fixture,{}) || !host->AllowProp(1,fixture,fixture))return 770;
        host->peers[1].pose=fixture;
        host->host=true;
        if(!host->AcceptPlaced(1,fixture.prop,0))return 771;
        auto moved=fixture;moved.prop.position.x+=.1;
        if(host->AllowProp(1,moved,fixture))return 772;
        for(double floor:{HubLift::promenade,HubLift::command,HubLift::crown}){
            auto upper=fixture;
            upper.crew.y+=float(floor);
            upper.position=(hull.position+glm::dvec3(upper.crew))/Astronomy::metresPerAu;
            if(host->AllowProp(1,upper,{}))return 775;
            upper.prop.driver=MaxPlayers;
            upper.prop.position=hull.position+glm::dmat3(hull.axes)*glm::dvec3(0,floor,8);
            if(host->AllowProp(1,upper,{}))return 776;
        }
        for(float z:{12.f,31.f}){
            auto blocked=fixture;
            blocked.crew.z=z-3.f;
            blocked.position=(hull.position+glm::dvec3(blocked.crew))/Astronomy::metresPerAu;
            blocked.prop.position.z=blocked.deckSpawn.z=z;
            if(host->AllowProp(1,blocked,{}) || host->AcceptPlaced(1,blocked.prop,0))return 773;
        }
        hull.variant=0;hull.carrier=1;
        ++entry.current.generation;
        if(host->AllowProp(0,placed,placed))return 299;
    }
    {
        FleetRecord record{};
        record.Presence(1);
        FleetPage page{};
        page.vehicles[0].model=3;page.vehicles[0].body=0;
        record.Receive(page,1,1.);
        if(record.PackWheels().mask)return 230; // No wheels on the speeder.
        page.vehicles[0].model=4;
        record.Receive(page,2,2.);
        record.vehicles[0].wheels[7]={2.f,Turn-.2f,-9.f};
        const auto wire=record.PackWheels();
        Message packet{};packet.kind=WheelUpdate;packet.Set(wire);
        if(packet.Size()!=76 || wire.mask!=1)return 231;
        record.Receive(wire,2);
        auto& wheel=record.vehicles[0].wheels[7];
        if(std::abs(wheel.travel-.38f)>.001f || std::abs(wheel.steer+.65f)>.001f)return 232;
        auto next=wire;
        next.rigs[0][7]=PackedWheel::Encode({-.38f,.2f,.65f});
        record.Receive(page,3,3.);
        record.Receive(next,3);
        record.Sample(3.+.5*PoseInterval);
        const auto mid=record.sample[0].wheels[7];
        if(std::abs(std::remainder(mid.angle,Turn))>.02f || std::abs(mid.steer)+std::abs(mid.travel)>.001f)return 233;
        ++page.vehicles[0].seed;
        record.Receive(page,4,4.);
        record.Receive(wire,2);
        if(wheel.angle || wheel.travel || wheel.steer)return 234;
        record.Receive(next,4);
        record.Sample(4.);
        if(record.BroadcastWheels(1).mask!=1)return 430;
        record.Presence(companionBit);
        record.Presence(companionBit);
        if(record.mask || record.animated || record.vehicles[0].model!=-1 ||
           record.prior[0].model!=-1 || record.sample[0].model!=-1)return 431;
        record.Presence(1);
        record.Receive(page,4,5.); // Stale page after a dismissal.
        if(record.vehicles[0].model!=-1 || record.BroadcastWheels(2).mask)return 432;
        record.Receive(page,5,5.);
        if(record.BroadcastWheels(3).mask!=1 || wheel.steer || wheel.angle || wheel.travel)return 433;
    }
    {
        // Exercise the host directly as well as the public loopback path below.
        auto arena=std::make_unique<State>();
        auto& s=*arena;
        s.host=true;
        constexpr double now=30.;
        auto& first=s.peers[0].pose;
        auto& second=s.peers[1].pose;
        first.mode=Pose::Suit;first.body=2;first.rescuable=1;
        first.position={0,6400000./Astronomy::metresPerAu,0};
        second=first;second.position.z=1./Astronomy::metresPerAu;
        auto& peer=s.peers[1];
        peer.occupant=9;peer.seq=1;peer.last=now;
        SocialIntent invite{0,0,9,0,1,SocialVerb::Invite};
        auto ask=[&](SocialAction action){
            ++invite.order;invite.action=action;
            return s.ApplySocial(0,invite,now);
        };
        second.style=unsigned(AstronautMesh::Style::Girl);
        if(ask(SocialAction::Kiss) || ask(SocialAction::Procreate))return 200;
        first.style=unsigned(AstronautMesh::Style::Boy);second.style=0;
        if(ask(SocialAction::Procreate) || !ask(SocialAction::HoldHands))return 201;
        auto& social=s.social;
        auto* pair=social.Find(0);
        if(!pair || ask(SocialAction::HoldHands))return 202;
        SocialIntent accept{1,pair->state.serial,1,0,0,SocialVerb::Accept};
        pair->started-=SocialRequestSeconds;
        if(s.ApplySocial(1,accept,now))return 203;
        s.UpdateSocial(now);
        if(social.Find(0))return 204;
        first.style=0;peer.last=now-1;
        if(ask(SocialAction::Kiss))return 205;
        peer.last=now;second.ragdoll=1;
        if(ask(SocialAction::Kiss))return 206;
        second.ragdoll=0;second.body=3;
        if(ask(SocialAction::HoldHands))return 207;
        second.body=2;second.position.z=3./Astronomy::metresPerAu;
        if(ask(SocialAction::HoldHands))return 208;
        constexpr auto owner=ShipId(2,VehiclesPerPlayer-1);
        auto& frame=s.ships[owner].current;
        frame.generation=42;
        frame.ship.owner=owner;frame.ship.body=2;frame.ship.position={0,6400000,0};frame.ship.velocity={7500,0,0};
        second.walking=owner+1;second.crew={0,-.17f,-2};
        if(ask(SocialAction::Kiss))return 209;
        first.walking=owner+1;first.crew={0,-.17f,-1};
        second.position=(frame.ship.position+glm::dvec3(750,0,0))/Astronomy::metresPerAu;
        s.seats[1].ship=owner;
        if(ask(SocialAction::Kiss))return 210;
        s.seats[1]={};
        if(!ask(SocialAction::Kiss))return 211;
        ++accept.order;
        if(s.ApplySocial(1,accept,now))return 212; // Late acceptance of a different invitation.
        ++accept.order;accept.serial=social.Find(1)->state.serial;
        if(!s.ApplySocial(1,accept,now))return 213;
        ++frame.generation;
        s.UpdateSocial(now);
        if(social.Find(0) || !ask(SocialAction::Procreate))return 214;
        ++accept.order;accept.serial=social.Find(1)->state.serial;
        if(!s.ApplySocial(1,accept,now))return 215;
        second.style=unsigned(AstronautMesh::Style::Boy);
        social.Find(0)->started-=ProcreateSeconds;
        s.UpdateSocial(now);
        if(social.Find(0) || social.births[0])return 216;
        if(!ask(SocialAction::HoldHands))return 217;
        s.Forget(1);
        if(social.Find(0))return 218;
    }
    {
        Latency sample;
        sample.sent=2.;sample.pending=42;
        sample.Echo(41,2.012);
        if(sample.Reading(2.012)!=-1)return 144;
        sample.Echo(42,2.037);
        sample.Echo(42,2.112);
        if(sample.Reading(2.12)!=37 || sample.Reading(6.1)!=-1)return 145;
        // The first timestamp corrects a skewed client clock. A delayed
        // follow-up must not jump or reverse an occupied car.
        StationClock clock;
        const double host=StationTime(2.)+51.;
        clock.Sync(2.,host-.02,40);
        if(std::abs(clock.Read(2.)-host)>.00001)return 777;
        clock.Sync(3.,host+.61,40);
        if(std::abs(clock.Read(3.)-host-1.)>.00001 || clock.Read(3.5)<host+1.489)return 778;
    }
    const std::vector<std::string> interfaces={"192.168.1.2:27840","10.0.0.2:27840"};
    ForwardTable table;
    const auto add=[&](const wchar_t* ip,int local,int external,const wchar_t* protocol){
        table.Add(interfaces,DefaultPort,ip,local,external,protocol);
    };
    add(L"192.168.1.2",27840,45000,L"UDP");
    add(L"10.0.0.2",27840,45000,L"TCP");
    add(L"192.168.1.2",27841,45000,L"TCP");
    add(L"192.168.1.2",27840,45001,L"TCP");
    for(auto protocol:{L"udp",L"TCP"}){
        add(L"192.168.1.3",27840,45002,protocol);
        add(L"10.0.0.2",27840,65536,protocol);
    }
    if(!table.Pairs(DefaultPort).empty())return 44;
    add(L"192.168.1.2",27840,45000,L"tcp");
    for(auto protocol:{L"UDP",L"tcp"})add(L"10.0.0.2",30000,30001,protocol);
    if(table.Pairs(DefaultPort)!=std::vector<Forward>{{27840,45000},{30000,30001}})return 45;
    std::cout<<"Router rules: matched UDP and TCP pairs, port translation and adapter filtering passed\n";
    sockaddr_in parsed{};
    if(!ParseAddress(" 192.168.1.10\r\n",DefaultPort,parsed) || ntohs(parsed.sin_port)!=DefaultPort ||
       !ParseAddress("10.0.0.2:65535",DefaultPort,parsed) || ntohs(parsed.sin_port)!=65535 ||
       PublicEndpoint(" 8.8.8.8\n",32100)!="8.8.8.8:32100" ||
       !PublicEndpoint("192.168.1.10",DefaultPort).empty() ||
       !PublicEndpoint("8.8.8.8:1",DefaultPort).empty())return 39;
    for(auto bad:{"","0.0.0.0","255.255.255.255","224.1.1.1","127.0.0.1:","127.0.0.1:0",
                  "127.0.0.1:65536","127.0.0.1:-1","127.0.0.1:80:9","127.0.0.1:80 xx",
                  "127.0.0.1\n10.0.0.1","http://127.0.0.1","::1"})
        if(ParseAddress(bad,DefaultPort,parsed))return 40;
    Pose burn{};
    burn.mode=Pose::Ship;burn.body=2;burn.throttle=.9f;
    if(burn.ShipThrust()!=glm::vec3(0,0,1))return 48;
    for(glm::vec3 direction:{glm::vec3(0,1,0),glm::vec3(0,-1,0),glm::vec3(-1,0,0),
                             glm::vec3(1,0,0),glm::vec3(0,0,-1),glm::vec3(.35f,.81f,-.42f)}){
        burn.SetShipThrust(direction);
        if(!Valid(burn) || glm::dot(burn.ShipThrust(),glm::normalize(direction))<.9997f)return 49;
    }
    burn.throttle=0;
    burn.SetShipThrust({0,0,1});
    if(burn.candela || burn.adaptiveLamp || burn.ShipThrust()!=glm::vec3(0))return 50;
    {
        // Carrier and passenger change reference frames on different packets.
        auto arena=std::make_unique<State>();
        auto& rescue=arena->rescue;
        constexpr auto owner=ShipId(2,VehiclesPerPlayer-1);
        auto& frame=arena->ships[owner].current;
        frame.generation=7;
        auto& ship=frame.ship;
        ship.owner=owner;ship.grounded=ship.open=ship.rampEnabled=1;ship.hatch=ship.ramp=1;
        ship.body=2;ship.position={0,6400000,0};
        Pose carrier{};
        carrier.mode=Pose::Suit;carrier.rescuable=1;carrier.body=ship.body;
        auto& peer=arena->peers[1];
        peer.seq=1;peer.pose=carrier;peer.pose.ragdoll=1;
        auto& passenger=peer.pose;
        auto place=[&](glm::vec3 point){
            carrier.crew=point;passenger.crew=point+glm::vec3(0,.7f,-.35f);
            for(auto* suit:{&carrier,&passenger})
                suit->position=(ship.position+glm::dvec3(suit->crew))/Astronomy::metresPerAu;
        };
        auto tick=[&](double dt=.05){
            peer.last+=dt;
            rescue.Update(carrier,arena->peers,peer.last,arena->ships,arena->seats);
            return rescue.Passenger(0)==1;
        };
        auto pickup=[&](){
            tick();
            auto& action=rescue.commands[0];
            ++action.serial;action.offer=rescue.offers[1];action.passenger=1;action.style=Carry::Shoulder;
            return tick();
        };
        const glm::vec3 ramp(0,-1.35f,-10.4f),aisle(0,-.17f,-1.55f);
        place(ramp);
        if(!pickup())return 167;
        carrier.walking=owner+1;
        if(!tick())return 168;
        passenger.walking=carrier.walking;
        if(!tick())return 169;
        place(aisle);
        if(!tick())return 170;
        ShipInput claim{};
        claim.helm=owner;claim.helmGeneration=frame.generation;
        claim.passenger={frame.generation,1,owner,0};
        auto nearSeat=carrier;
        nearSeat.crew={0,0,1.75f};
        nearSeat.position=(ship.position+glm::dvec3(nearSeat.crew))/Astronomy::metresPerAu;
        arena->ApplyInput(0,nearSeat,claim);
        nearSeat.crew=PassengerSeats::Pelvis(0);
        nearSeat.position=(ship.position+glm::dvec3(nearSeat.crew))/Astronomy::metresPerAu;
        ++claim.passenger.serial;
        arena->ApplySeat(0,nearSeat,claim.passenger);
        if(ship.pilot!=MaxPlayers || arena->seats[0].ship!=MaxShips)return 171;
        ship.grounded=0;ship.velocity={0,0,7500};
        ship.position+=ship.velocity*.1;
        carrier.position+=ship.velocity*(.1/Astronomy::metresPerAu);
        if(!tick())return 172; // The passenger still reports the previous world position.
        place(aisle);
        ++rescue.commands[1].serial;
        if(tick() || !pickup())return 173; // Set down and pick up again inside the moving ship.
        ship.grounded=1;ship.velocity={};
        place(ramp);
        if(!tick())return 174;
        carrier.walking=0;
        if(!tick())return 175;
        passenger.walking=0;
        if(!tick())return 176;
        carrier.walking=owner+1;
        if(!tick() || tick(1.))return 177; // Unconfirmed boarding expires.
        passenger.walking=carrier.walking;
        if(!pickup())return 178;
        ++frame.generation;
        if(tick())return 179;
        carrier.walking=passenger.walking=0;
        if(!pickup())return 180;
        carrier.walking=passenger.walking=owner+1;
        place(aisle);
        if(tick())return 181; // No direct surface-to-cabin teleport.
        // The Wayfarer loading ramp is well aft of the crew hatch.
        carrier.walking=passenger.walking=0;
        ship.carrier=ship.cargoOpen=1;
        place({8,-1.f,CargoDeck::rear-4});
        if(!pickup())return 186;
        carrier.walking=owner+1;
        if(!tick())return 187;
        passenger.walking=carrier.walking;
        if(!tick())return 188;
        place({8,-.75f,CargoDeck::rear+1});
        if(!tick())return 189;
        std::cout<<"Carry across ramp, flight, seat locks, set-down and slot reuse passed\n";
    }
    for(unsigned variant:{KingfisherHull,NacreHull}){
        auto host=std::make_unique<State>();
        host->host=true;host->dedicated=variant==NacreHull;
        constexpr unsigned owner=1,guest=2,visitor=3,id=ShipId(owner,0);
        constexpr double sea=double(float(Astronomy::millerRadiusAu))*Astronomy::metresPerAu;
        ShipState hull;
        hull.owner=id;hull.variant=variant;hull.system=hull.body=0;
        hull.position.y=sea+ExplorerFlight::clearance;
        hull.powered=hull.open=hull.rampEnabled=1;
        hull.hatch=hull.ramp=1;
        host->requests[owner].spawned[0]=7;
        host->ApplyShip(owner,{hull,7},1,1.);
        auto& record=host->ships[id];
        const auto& live=record.current.ship;
        const auto suit=[&](float z){
            Pose p;
            p.mode=Pose::Suit;p.system=p.body=0;p.walking=id+1;
            p.crew={0,-.17f,z};
            p.position=(live.position+glm::dvec3(p.crew))/Astronomy::metresPerAu;
            return p;
        };
        auto walk=suit(-2.84f);
        host->FilterBoarding(visitor,walk,false);
        if(!walk.walking || !live.open || !live.rampEnabled)return 994;
        ShipInput helm;
        helm.helm=id;helm.helmGeneration=7;
        host->ApplyInput(guest,suit(1.f),helm);
        if(live.pilot!=MaxPlayers)return 995;
        record.cards.grants=1u<<guest;
        host->ApplyInput(guest,suit(1.f),helm);
        if(live.pilot!=guest)return 996;
        // A surface hatch command can arrive one packet before the dive.
        auto hover=record.current;
        hover.ship.position.y=sea-125.;
        hover.ship.stabilizing=1;
        host->ApplyShip(guest,hover,2,2.);
        if(live.grounded || !live.stabilizing || live.open || live.rampEnabled ||
           live.position!=hover.ship.position || !host->PressureLocked(live))return 997;
        auto closed=record.current;
        closed.ship.hatch=closed.ship.ramp=0;
        host->ApplyShip(guest,closed,3,3.);
        walk=suit(-2.84f);
        host->FilterBoarding(visitor,walk,false);
        auto outside=walk;
        host->FilterBoarding(4,outside,false);
        if(!walk.walking || outside.walking || !Rescue::Supported(live,walk.crew))return 998;
        ShipInput exit;
        exit.hatch=exit.ramp={7,1,id,1};
        host->ApplyInput(visitor,walk,exit);
        if(live.open || live.rampEnabled || live.hatch || live.ramp || FtlReady(live))return 999;
        // Automatic approval by the same owner must not open the other
        // hull through the separate port-control path.
        constexpr unsigned mateId=ShipId(owner,1);
        auto mate=closed;
        mate.ship.owner=mateId;mate.ship.pilot=MaxPlayers;mate.ship.position.z=65.;
        host->StoreShip(mateId,mate,1,3.);
        host->ApplyDock(guest,{1,7,7,1,id,mateId},3.);
        const auto& receiver=host->ships[mateId].current.ship;
        if(record.dock.token || receiver.open || receiver.rampEnabled)return 1003;
        auto landing=record.current;
        landing.ship.position.y=sea-700.+ExplorerFlight::clearance;
        landing.ship.stabilizing=0;landing.ship.grounded=1;
        host->ApplyShip(guest,landing,4,4.);
        const auto remote=record.Sample(visitor,4.+2.*PoseInterval);
        if(!remote.grounded || remote.position!=landing.ship.position || remote.pilot!=guest)return 1000;
        host->ApplyInput(guest,suit(1.f),{});
        host->ApplyShip(guest,hover,5,5.);
        if(live.pilot!=MaxPlayers || !live.grounded || live.position!=landing.ship.position)return 1001;
        auto rise=record.current;
        rise.ship.position=hull.position;rise.ship.grounded=0;
        host->ApplyShip(owner,rise,6,6.);
        exit.hatch.serial=exit.ramp.serial=2;
        host->ApplyInput(visitor,suit(-2.84f),exit);
        if(!live.open || !live.rampEnabled || record.Allows(visitor))return 1002;
    }
    std::cout<<"Kingfisher and Nacre dive, pressure locks, visitor retention and seabed pilot handoff passed\n";
    for(int system:{-2,0}){
        auto arena=std::make_unique<State>();
        auto& request=arena->requests[1];
        request.helm=request.helmGeneration=request.spawned[0]=1;
        ShipState hull{};
        hull.owner=hull.pilot=1;
        hull.system=system;hull.body=2;hull.position.y=7000000.;
        arena->ApplyShip(1,{hull,1,0},1,1.);
        const auto& record=arena->ships[1];
        hull.body=127;hull.position.y=WormholePhysics::ThroatRadiusKm*1000.;
        // A change of parent by itself is not a physical entry.
        arena->ApplyShip(1,{hull,1,1},2,2.);
        if(record.current.ship.body!=2)return 159;
        for(double bad:{-.4,-1.001,.75}){
            hull.orbitNormal.y=bad;
            if(Valid(hull))return 160;
        }
        hull.orbitNormal.y=-.5;
        hull.position.y+=100.;
        if(Valid(hull))return 160;
        hull.position.y-=100.;
        arena->ApplyShip(1,{hull,1,1},3,3.);
        if(record.Sample(2,3.).orbitNormal!=hull.orbitNormal)return 161;
        hull.orbitNormal.y=-1.;
        arena->ApplyShip(1,{hull,1,1},4,4.);
        const auto midway=record.Sample(2,4.+.5*PoseInterval);
        if(std::abs(midway.orbitNormal.y+.75)>1.e-10 || midway.position!=hull.position)return 162;
        hull.system=system==-2?0:-2;
        hull.position.y=-hull.position.y;
        hull.orbitNormal={};
        arena->ApplyShip(1,{hull,1,1},5,5.);
        const auto arrival=record.Sample(2,5.);
        if(arrival.system!=hull.system || arrival.position!=hull.position || arrival.InPassage())return 163;
    }
    {
        auto pose=burn;
        ShipState miner{};
        miner.owner=ShipId(MaxPlayers-1,VehiclesPerPlayer-1);
        miner.body=2;miner.position.y=6400000;
        for(unsigned i=0;i<=LastHull;++i){
            miner.variant=pose.variant=i;
            miner.carrier=pose.carrier=CarrierVariant(i);
            if(SupportsSeat(miner,0)!=(StandardCabin(i) || CarrierVariant(i)) ||
               SupportsSeat(miner,PassengerSeats::count)!=(GrandYacht(i) || i==VigilHull) ||
               SupportsSeat(miner,PassengerSeats::count+1)!=GrandYacht(i) ||
               SupportsSeat(miner,PassengerSeats::firstPromenade)!=(i==SolsticeHull) ||
               SupportsSeat(miner,PassengerSeats::endPromenade-1)!=(i==SolsticeHull) ||
               SupportsSeat(miner,PassengerSeats::firstBoard)!=GrandYacht(i) ||
               SupportsSeat(miner,PassengerSeats::firstGunner)!=GrandYacht(i) ||
               SupportsSeat(miner,cabinSeatCount-1)!=GrandYacht(i) ||
               SupportsSeat(miner,cabinSeatCount) || SupportsSeat(miner,HelmSeat)==Station(i))return 119;
            miner.minerals={0,0,MineralCapacity(i)};
            if(!Valid(miner) || Valid(pose)==Station(i))return 119;
            ++miner.minerals[0];
            if(Valid(miner))return 120;
        }
        miner.minerals={~0u,2,0};
        if(Valid(miner))return 121;
        miner.minerals={};miner.variant=pose.variant=LastHull+1;
        if(Valid(miner) || Valid(pose))return 122;
        miner.variant=pose.variant=1;
        miner.carrier=pose.carrier=1;
        if(Valid(miner) || Valid(pose))return 123;
    }
    {
        // Exercise host reach checks from the upper aisle. Breakwater shares
        // the lounge seats, but only Solstice has promenade reservations.
        auto host=std::make_unique<State>();
        constexpr unsigned id=ShipId(0,1),guest=1;
        auto& record=host->ships[id];
        record.current.generation=7;
        auto& ship=record.current.ship;
        ship.owner=id;ship.carrier=1;ship.body=2;ship.variant=BreakwaterHull;
        ship.position={0,6400000,0};
        Pose visitor{};
        visitor.mode=Pose::Suit;visitor.body=ship.body;visitor.system=ship.system;visitor.walking=id+1;
        const auto claim=[&](int index,bool upper=true){
            visitor.crew=PassengerSeats::Stand(index,upper)+glm::vec3(0,.88f,0);
            visitor.position=(ship.position+glm::dvec3(visitor.crew))/Astronomy::metresPerAu;
            host->seats[guest]={};
            host->ApplySeat(guest,visitor,{record.current.generation,1,id,std::uint8_t(index)});
            return host->seats[guest].ship==id && host->seats[guest].seat==index;
        };
        if(claim(0))return 964;
        record.cards.grants=1u<<guest;
        if(claim(0,false) || claim(PassengerSeats::firstPromenade))return 965;
        for(int i=0;i<PassengerSeats::count;++i)if(!claim(i))return 966;
        ship.variant=SolsticeHull;
        for(int i=PassengerSeats::firstPromenade;i<PassengerSeats::endPromenade;++i)
            if(!claim(i))return 967;

        // Kite's port seat keeps ID 0. The opposite side is occupied
        // by recovery equipment and the forward aisle has no chairs.
        ship.carrier=0;ship.variant=KiteHull;
        record.cards.grants=0;
        if(claim(0,false))return 968;
        record.cards.grants=1u<<guest;
        for(int i=1;i<PassengerSeats::count;++i)if(claim(i,false))return 969;
        if(!claim(0,false) || !SupportsSeat(ship,HelmSeat))return 970;
        host->ApplySeat(0,visitor,{record.current.generation,1,id,0});
        if(host->seats[0].ship==id)return 971;
        host->ApplySeat(guest,visitor,{record.current.generation,2,MaxShips,0});
        host->ApplySeat(0,visitor,{record.current.generation,2,id,0});
        if(host->seats[guest].ship!=MaxShips || host->seats[0].ship!=id)return 972;
    }
    {
        auto arena=std::make_unique<State>();
        auto& s=*arena;
        ShipState origin{};
        origin.owner=origin.pilot=1;
        origin.body=2;origin.position.y=7200000;
        origin.powered=origin.stabilizing=1;
        for(unsigned slot:{1u,2u}){
            s.requests[slot].helm=1;
            s.requests[slot].helmGeneration=s.requests[slot].spawned[0]=1;
        }
        auto& record=s.ships[1];
        s.ApplyShip(1,{origin,1,0},1,1.);
        const auto tryJump=[&](ShipState ship,int system=0,int body=0){
            ship.fuel-=FtlCostKg(ship.system,system);
            ship.system=system;ship.body=body;
            s.ApplyShip(ship.pilot,{ship,1,1,0,-2},2,2.);
            return record.current.ship.system==system && record.current.ship.body==body;
        };
        auto& source=record.current.ship;
        source.pilot=2;
        if(tryJump(source))return 148; // Guests cannot take the owner's ship.
        source=origin;
        source.fighter=1;
        if(tryJump(source))return 149;
        source=origin;
        source.variant=3;
        if(tryJump(source))return 150;
        source=origin;
        source.carrier=1;
        auto& freight=s.ships[2].current;
        freight={origin,1,1};freight.ship.owner=2;freight.ship.position.z=-18;
        if(tryJump(source))return 151;
        freight={};
        s.seats[2].ship=1;
        if(tryJump(source))return 152;
        s.seats[2]={};
        auto invalid=source;
        invalid.rampEnabled=1;
        if(tryJump(invalid))return 401;
        invalid.rampEnabled=0;invalid.ramp=.1f;
        if(tryJump(invalid))return 402;
        invalid.ramp=1.1f;
        if(Valid(invalid))return 403;
        invalid=source;
        invalid.fuel+=1.;
        if(tryJump(invalid) || tryJump(invalid,-2,3))return 182; // Underpaid burns.
        invalid=source;
        invalid.velocity.x=10;
        if(tryJump(invalid) || tryJump(source,0,3) || tryJump(source,9,0) ||
           tryJump(source,47,40) || BodyClearance(-2,20,1.e9) || BodyClearance(-2,5,1.e7))return 153;
        if(!BodyClearance(-2,5,1.e9) || !BodyClearance(-2,StellarBody,Astronomy::metresPerAu) ||
           BodyClearance(-2,StellarBody,1.e7))return 513;
        auto low=source;
        low.position.y=6400000.;
        if(tryJump(low))return 404; // Inside Miller's atmosphere on arrival.
        const auto high=source;
        source=low;
        if(tryJump(high))return 405; // Departure still inside Earth's atmosphere.
        source=high;
        if(!tryJump(source) || record.previous.system!=0 || !record.current.ship.carrier)return 154;
    }
    for(int origin:{-2,0}){
        auto arena=std::make_unique<State>();
        auto& request=arena->requests[1];
        request.helm=request.helmGeneration=request.spawned[0]=1;
        ShipState hull{};
        hull.owner=hull.pilot=1;hull.system=origin;hull.body=2;
        hull.position.y=7200000.;hull.powered=hull.stabilizing=1;
        arena->ApplyShip(1,{hull,1,0},1,1.);
        const auto& record=arena->ships[1];
        hull.fuel-=FtlCostKg(origin,-2);
        hull.system=-2;hull.body=127;
        hull.position.y=WormholePhysics::ThroatRadiusKm*1000.;
        arena->ApplyShip(1,{hull,1,1,0,origin},2,2.);
        if(record.current.ship.body!=2)return 164; // FTL must drop outside.
        hull.position.y+=20000.;
        arena->seats[2].ship=1;
        arena->ApplyShip(1,{hull,1,1,0,origin},3,3.);
        if(record.current.ship.body!=2)return 165;
        arena->seats[2]={};
        arena->ApplyShip(1,{hull,1,1,0,origin},4,4.);
        if(record.current.ship.body!=127 || record.current.ship.system!=-2 ||
           record.current.ship.position!=hull.position || FtlReady(record.current.ship))return 166;
    }
    {
        // A moving ship can precede or follow its parked neighbour in the
        // sparse slot list. Both impacts must reach the next broadcast once.
        auto host=std::make_unique<State>();
        host->host=true;
        auto taxi=[&](unsigned parked,unsigned moving,double x){
            ShipState ship{};
            ship.owner=parked;ship.body=2;ship.grounded=1;ship.position={x,6400000,0};
            host->StoreShip(parked,{ship,1,1},1,1.);
            ship.owner=moving;ship.powered=1;ship.velocity.z=5;ship.position.z=-13;
            host->StoreShip(moving,{ship,1,1},1,1.);
            ship.position.z=-11.2;
            host->StoreShip(moving,{ship,1,1},2,1.05);
        };
        taxi(1,ShipId(2,7),0.);
        taxi(MaxShips-1,ShipId(3,12),100.);
        host->AdvanceContacts(1.05);
        host->AdvanceContacts(1.10);
        for(unsigned id:host->ActiveShipIds()){
            const auto& record=host->ships[id];
            if(record.moved || !record.impactPending || record.current.ship.impactSerial!=1 ||
               record.current.authority!=2 || record.current.ship.health>=1)return 774;
        }
    }
    {
        // Deliberately exercise the host with no renderer or network clock.
        auto arena=std::make_unique<State>();
        auto& s=*arena;
        ShipState fighter{};
        fighter.owner=fighter.pilot=1;fighter.fighter=1;fighter.powered=1;fighter.body=2;
        fighter.position={0,6400000,0};
        ShipState victim=fighter;
        victim.owner=victim.pilot=2;victim.fighter=0;victim.position.z=100;
        auto distant=victim;
        distant.owner=3;distant.position.z=340;
        std::array objects{fighter,distant,victim};
        auto hit=TracePulse(fighter,objects);
        if(hit.target!=2 || hit.end.z<=90 || hit.end.z>=100)return 70;
        objects[1].body++;objects[2].system++;
        if(TracePulse(fighter,objects).target!=MaxShips)return 71;
        objects[2]=victim;objects[2].position.z=-100;
        if(TracePulse(fighter,objects).target!=MaxShips)return 72;
        objects[2].position.z=PulseRange+30.;
        if(TracePulse(fighter,objects).target!=MaxShips)return 73;
        for(unsigned i:{1u,2u}){
            s.requests[i].helm=i;
            s.requests[i].spawned[0]=s.requests[i].helmGeneration=1;
        }
        s.ApplyShip(2,{victim,1,0},1,1.);
        s.ApplyShip(1,{fighter,1,0},1,1.);
        auto& target=s.ships[2].current.ship;
        auto forged=fighter;
        forged.powered=0;
        s.ApplyShip(1,{forged,1,1,1},2,1.);
        s.ApplyShip(2,{fighter,1,1,2},3,1.);
        if(target.health!=1)return 74;
        s.ApplyShip(1,{fighter,1,1,2},4,1.);
        s.ApplyShip(1,{fighter,1,1,3},5,1.01);
        s.ApplyShip(1,{fighter,1,1,3},6,1.5);
        s.ApplyShip(2,{victim,1,1},7,1.5);
        if(target.health!=1-PulseDamage || !s.ships[1].primary.Recent(1.05).id ||
           s.ships[1].primary.Recent(1.5).id)return 75;
        for(unsigned i=1;i<=7;++i){
            s.ApplyShip(1,{fighter,1,1,3+i},7+i,2.+i*.25);
            if(i==5 && (target.health!=.25f || target.powered))return 76;
        }
        if(target.health || target.pilot!=MaxPlayers)return 77;
        s.ApplyShip(2,{victim,1,2},16,5.);
        if(target.health || target.powered)return 78;
        if(s.effects.size()!=1 || s.effects.front().result.effect.model!=-1 ||
           s.effects.front().result.effect.hit.id!=2 || s.effects.front().result.effect.health!=0)return 281;
        std::cout<<"Fighter game: host authority, cadence, repeated inputs, damage and hull loss passed\n";
    }
    {
        Session gunner;
        gunner.state=std::make_unique<State>();
        auto& s=*gunner.state;
        s.host=true;s.sequence=50;s.input.spawned[0]=3;
        ShipState hull{},target{};
        hull.owner=0;hull.pilot=1;hull.variant=VigilHull;hull.powered=1;
        hull.system=0;hull.body=2;hull.position={0,6800000,0};
        target.owner=2;target.system=0;target.body=2;
        target.position=hull.position+glm::dvec3(0,3.22,-100);
        s.StoreShip(0,{hull,3},1,1.);
        s.StoreShip(2,{target,4},1,1.);
        auto& ship=s.ships[0];
        auto& p=s.peers[0].pose;
        p.mode=Pose::Suit;p.system=0;p.body=2;p.walking=1;p.variant=VigilHull;
        const auto place=[&](unsigned slot,glm::vec3 point){
            auto& pose=s.peers[slot].pose;
            pose.crew=point;
            pose.position=(hull.position+glm::dvec3(point))/Astronomy::metresPerAu;
            s.FilterBoarding(slot,pose,false);
        };
        const auto aisle=[](int index){
            return PassengerSeats::Stand(index,false,true)+glm::vec3(0,.88f,0);
        };
        const auto takeSeat=[&](int index){
            place(0,aisle(index));
            gunner.RequestSeat(0,index);
            s.ApplySeat(0,p,s.input.passenger);
            if(gunner.SeatOf(0)!=index)return false;
            place(0,PassengerSeats::Pelvis(index,false,true));
            return true;
        };
        // The old centreline approach no longer reaches the outboard seats.
        place(0,PassengerSeats::Stand(0)+glm::vec3(0,.88f,0));
        gunner.RequestSeat(0,0);
        s.ApplySeat(0,p,s.input.passenger);
        if(gunner.SeatOf(0)!=-1)return 984;
        if(!takeSeat(0))return 975;
        gunner.FireTurret(0,{0,0,-1});
        if(s.turretOrder.serial || !takeSeat(TurretSeat))return 976;
        // All four jump seats stay available alongside the pilot and gunner.
        for(int index=0;index<=TurretSeat;++index){
            const unsigned guest=3+index;
            ship.cards.grants|=1u<<guest;
            auto& visitor=s.peers[guest].pose;
            visitor=p;
            place(guest,aisle(index));
            if(!Rescue::Supported(hull,visitor.crew))return 989;
            s.ApplySeat(guest,visitor,{3,1,0,std::uint8_t(index)});
            if(gunner.SeatOf(guest)!=(index==TurretSeat?-1:index))return 985;
            if(index!=TurretSeat)place(guest,PassengerSeats::Pelvis(index,false,true));
        }
        gunner.FireTurret(0,{0,0,-1});
        Message packet{};
        packet.kind=TurretUpdate;packet.Set(s.turretOrder);
        auto order=packet.Get<TurretOrder>();
        const double now=Now();
        s.requests[1].helm=0;ship.current.fire=1;
        s.ApplyFire(ship,1,now);
        s.ApplyTurret(0,order,now);
        const auto id=gunner.PulseSerial(0,true);
        const auto& health=s.ships[2].current.ship.health;
        if(!id || !gunner.PulseSerial(0) || id==gunner.PulseSerial(0) ||
           gunner.Pulses().size()!=2 || !ship.turret.event.pulse.turret ||
           ship.turret.event.pulse.target!=2 || health!=1-PulseDamage)return 977;
        packet.kind=TurretSnapshot;packet.Set(TurretBroadcast{ship.turret.Recent(now),3});
        const auto copy=packet.Get<TurretBroadcast>();
        PulseChannel remote{};
        remote.Receive(copy.event,0,now,true);
        remote.Receive(copy.event,0,now+.1,true);
        if(copy.generation!=3 || remote.event.id!=id || remote.Recent(now+.2).id)return 978;
        ++order.serial;
        s.ApplyTurret(0,order,now+.01);
        s.ApplyTurret(0,order,now+.4); // A retry cannot defer a trigger through cooldown.
        const auto fire=[&]{++order.serial;s.ApplyTurret(0,order,now+.5);};
        order.aim={0,-1,0};fire();order.aim={0,0,-1};
        order.clock=1;fire();order.clock=s.sequence;
        ++order.seatSerial;fire();--order.seatSerial;
        p.ragdoll=1;fire();p.ragdoll=0;
        s.peers[0].suitHealth=0;fire();s.peers[0].suitHealth=1;
        ship.current.ship.powered=0;fire();ship.current.ship.powered=1;
        ship.current.ship.warp=1;fire();ship.current.ship.warp=0;
        s.seats[0].seat=0;fire();s.seats[0].seat=TurretSeat;
        const auto gunnerPosition=PassengerSeats::Pelvis(TurretSeat,false,true);
        place(0,gunnerPosition+glm::vec3(CombatDeck::wingBay,0,0));fire();place(0,gunnerPosition);
        if(gunner.PulseSerial(0,true)!=id || health!=1-PulseDamage)return 979;
        fire();
        if(gunner.PulseSerial(0,true)==id || health!=1-2*PulseDamage)return 980;
        s.StoreShip(0,{hull,4},2,now+1.);
        ++order.serial;s.ApplyTurret(0,order,now+1.);
        if(gunner.PulseSerial(0) || gunner.PulseSerial(0,true) || gunner.SeatOf(0)!=-1)return 981;
        std::cout<<"Vigil: independent pilot and gunner fire, seat authority, stale triggers and hull replacement passed\n";
    }
    {
        auto host=std::make_unique<State>();
        auto& s=*host;
        s.host=true;s.dedicated=true;s.sequence=50;
        ShipState hull{};
        hull.owner=0;hull.pilot=1;hull.carrier=1;hull.variant=MeridianHull;hull.powered=1;
        hull.system=0;hull.body=2;hull.position={0,6800000,0};
        s.StoreShip(0,{hull,3},1,1.);
        auto& record=s.ships[0];
        record.cards.grants=1u<<2;
        // A visitor with a keycard may use public floors and pass the bridge
        // shaft, but must share the owner's party to stop at the boardroom.
        {
            Pose guest{};
            guest.mode=Pose::Suit;guest.system=0;guest.body=2;guest.walking=1;guest.variant=hull.variant;
            const auto seat=std::uint8_t(PassengerSeats::firstBoard);
            const auto chair=CruiseLiving::Seat(0);
            if(!s.CrewAccess(0,0) || s.CrewAccess(0,2))return 1127;
            for(int deck:{1,2,4,5,6,7}){
                const auto h=CruiseDeck::levels[deck].floor+.88f;
                guest.crew={0,h,0};
                s.FilterBoarding(2,guest,false);
                if(!guest.walking || guest.crew.y!=h)return 1128;
            }
            guest.crew=chair;
            guest.position=(hull.position+glm::dmat3(hull.axes)*glm::dvec3(chair))/Astronomy::metresPerAu;
            s.ApplySeat(2,guest,{3,1,0,seat});
            if(s.seats[2].ship!=MaxShips)return 1129;
            s.FilterBoarding(2,guest,false);
            if(guest.crew.y>=CruiseLiving::floor || !guest.walking)return 1130;
            s.party.leader[0]=s.party.leader[2]=1;
            guest.crew=chair;
            guest.position=(hull.position+glm::dmat3(hull.axes)*glm::dvec3(chair))/Astronomy::metresPerAu;
            s.FilterBoarding(2,guest,false);
            s.ApplySeat(2,guest,{3,2,0,seat});
            if(guest.crew!=chair || s.seats[2].seat!=seat)return 1131;
            s.party.leader={};
            s.FilterBoarding(2,guest,false);
            if(guest.crew.y>=CruiseLiving::floor || s.seats[2].ship!=MaxShips)return 1132;
        }
        if(!Rescue::Supported(hull,{0,4,-32}) || Rescue::Supported(hull,{0,7,-32}))return 1126;
        for(int i=0;i<2;++i){
            const unsigned slot=i?2:0;
            const auto seat=std::uint8_t(PassengerSeats::firstGunner+i);
            auto& p=s.peers[slot].pose;
            p.mode=Pose::Suit;p.system=0;p.body=2;p.walking=1;p.variant=MeridianHull;
            const auto place=[&](glm::vec3 point){
                p.crew=point;
                p.position=(hull.position+glm::dvec3(point))/Astronomy::metresPerAu;
                s.FilterBoarding(slot,p,false);
            };
            place(PassengerSeats::Stand(seat,true)+glm::vec3(0,.88f,0));
            if(!Rescue::Supported(hull,p.crew))return 1120;
            s.ApplySeat(slot,p,{3,1,0,seat});
            if(s.seats[slot].seat!=seat)return 1121;
            // A valid claim still cannot fire from the aisle or through
            // the sister optic. The two channels must fire in one tick.
            s.ApplyTurret(slot,{0,3,1,50,1,{0,0,1}},1.);
            place(PassengerSeats::Pelvis(seat,true));
            s.ApplyTurret(slot,{0,3,2,50,1,{-CruiseGunnery::Side(i),0,0}},1.);
            if(record.Battery(i).event.id)return 1122;
            s.ApplyTurret(slot,{0,3,3,50,1,{0,0,1}},1.);
            const auto event=record.Battery(i).Recent(1.01);
            const auto origin=glm::dvec3(CruiseGunnery::Gun(i))+glm::dvec3(0,0,CombatDeck::lensRadius+.01);
            if(!event.id || !event.pulse.turret || event.pulse.battery!=i ||
               glm::distance(event.pulse.start-hull.position,origin)>.001)return 1123;
        }
        if(record.primary.event.id || record.turret.event.id==record.starboard.event.id)return 1124;
        s.StoreShip(0,{hull,4},2,1.05);
        if(record.turret.event.id || record.starboard.event.id)return 1125;
        std::cout<<"Capital yacht gunner reach, optical interlock and independent fire passed\n";
    }
    {
        auto arena=std::make_unique<State>();
        auto& s=*arena;
        s.host=true;s.dedicated=true;s.sequence=50;
        ShipState hub{},ship{};
        hub.owner=1;hub.variant=StationHub;hub.system=0;hub.body=2;hub.position={0,6800000,0};
        ship.owner=ship.pilot=2;ship.system=0;ship.body=2;ship.position=hub.position+glm::dvec3(0,130,920);
        s.StoreShip(1,{hub,3},1,1.);
        s.StoreShip(2,{ship,4},1,1.);
        auto& p=s.peers[1].pose;
        p.mode=Pose::Suit;p.walking=2;p.system=0;p.body=2;
        // A public suite has two real pillows. A visor can be open while
        // the wearer is still in a pressure suit, which never grants a bed.
        for(int lane:{1,2}){
            auto sleeper=p;
            sleeper.crew=glm::vec3(HubRooms::BedPoint(HubRooms::fixtures[0],lane,.14));
            sleeper.look[Appearance::Mode]=1;
            sleeper.sleepSlot=std::uint8_t(lane);
            s.FilterBoarding(1,sleeper,false);
            if(sleeper.sleepSlot!=lane || sleeper.walking!=2)return 1080;
            sleeper.sleepSlot=std::uint8_t(3-lane);
            s.FilterBoarding(1,sleeper,false);
            if(sleeper.sleepSlot)return 1081;
            sleeper.look[Appearance::Mode]=0;
            sleeper.visorRaised=1;
            sleeper.crew=glm::vec3(HubRooms::BedPoint(HubRooms::fixtures[0],lane,.43));
            sleeper.sleepSlot=std::uint8_t(lane);
            s.FilterBoarding(1,sleeper,false);
            if(sleeper.sleepSlot || sleeper.walking!=2)return 1082;
        }
        const auto stand=[&](glm::dvec2 point,double floor){
            p.crew=HubDeck::Lift(point,floor+.88);
            p.position=(hub.position+glm::dmat3(hub.axes)*glm::dvec3(p.crew))/Astronomy::metresPerAu;
            s.FilterBoarding(1,p,false);
        };
        stand({0,6},HubLift::command);
        auto& battery=s.ships[1];
        auto& victim=s.ships[2].current.ship;
        HubOrder order{1,3,1,50,{2,4}};
        s.ApplyHubOrder(1,order); // Out of reach.
        const auto atDesk=HubCommand::desks[1]+glm::dvec2(0,1.9);
        stand(atDesk,HubLift::command);
        s.peers[3].pose=p;s.FilterBoarding(3,s.peers[3].pose,false);
        s.ApplyHubOrder(3,order); // A visitor has a public map only.
        s.ApplyHubOrder(1,{1,3,2,50,{2,5}});
        s.ApplyHubOrder(1,{1,7,3,50,{2,4}});
        s.party.leader[1]=s.party.leader[2]=2;
        s.ApplyHubOrder(1,{1,3,4,50,{2,4}});
        s.party.leader={};
        victim.stationParent=1;
        s.ApplyHubOrder(1,{1,3,5,50,{2,4}});
        victim.stationParent=MaxShips;
        if(battery.mark.target!=MaxShips)return 811;
        order.serial=6;
        for(double floor:{HubLift::main,HubLift::promenade,HubLift::crown}){
            stand(atDesk,floor);
            s.ApplyHubOrder(1,order);
            if(!p.walking || battery.mark.target!=MaxShips)return 819;
            ++order.serial;
        }
        stand(atDesk,HubLift::command);
        p.position.y-=HubLift::command/Astronomy::metresPerAu;
        s.ApplyHubOrder(1,order);
        if(battery.mark.target!=MaxShips)return 820;
        ++order.serial;
        stand(atDesk,HubLift::command);
        s.ApplyHubOrder(1,order);
        if(battery.mark.target!=2)return 812;
        const auto clear=HubCommand::Fire(hub,ship,s.ActionShips(0,2));
        if(clear.target!=2 || glm::distance(clear.start,hub.position)<220.)return 813;
        ShipState obstacle=ship;
        obstacle.owner=3;obstacle.pilot=MaxPlayers;
        obstacle.position=(clear.start+clear.end)*.5;
        s.StoreShip(3,{obstacle,8},2,1.);
        s.AdvanceBatteries(1.);
        if(victim.health!=1 || s.ships[3].current.ship.health!=1 || battery.primary.event.id)return 814;
        s.ClearShip(3);
        s.AdvanceBatteries(2.);s.AdvanceBatteries(2.01);
        if(victim.health!=1-PulseDamage || battery.primary.Recent(2.02).pulse.target!=2)return 815;
        s.ApplyHubOrder(1,{1,3,order.serial+1,50,{}});
        s.ApplyHubOrder(1,order);
        s.AdvanceBatteries(3.);
        if(battery.mark.target!=MaxShips || victim.health!=1-PulseDamage)return 816;
        order.serial+=2;s.ApplyHubOrder(1,order);
        s.StoreShip(2,{ship,5},3,3.);
        s.AdvanceBatteries(4.);
        if(battery.mark.target!=MaxShips || victim.health!=1)return 817;
        s.ApplyHubOrder(1,{1,3,order.serial+1,50,{2,5}});
        p.walking=0;
        for(int i=0;i<9;++i)s.AdvanceBatteries(5.+.4*i);
        if(victim.health || victim.pilot!=MaxPlayers || battery.mark.target!=MaxShips ||
           s.effects.size()!=1 || s.effects.front().result.effect.hit.id!=2)return 818;
        std::cout<<"Hub command ownership, traffic safety, cease fire, generation and hull loss passed\n";
    }
    {
        auto arena=std::make_unique<State>();
        auto& s=*arena;
        s.sequence=40;
        const glm::dvec3 origin(0,6400000,0);
        auto& p=s.peers[0].pose;
        p.mode=Pose::Suit;p.body=2;p.position=origin/Astronomy::metresPerAu;
        p.prop.model=PickupView::pulse;p.prop.system=p.system;p.prop.body=p.body;p.prop.driver=0;
        ActionIntent intent{{0,p.prop.model,p.system,2,origin,{0,0,1},30},1,40};
        auto& other=s.peers[1];
        other.seq=1;other.pose=p;other.pose.position.z=4./Astronomy::metresPerAu;
        auto& hull=s.ships[2].current;
        hull.generation=1;hull.ship.body=2;hull.ship.owner=2;
        hull.ship.position=origin+glm::dvec3(0,0,22);
        auto& fleet=s.fleets[0];
        auto& car=fleet.vehicles[1];
        fleet.mask=2;car.model=0;car.system=p.system;car.body=2;car.seed=7;
        car.position=origin+glm::dvec3(0,-.2,10);
        other.last=1;
        auto bad=intent;bad.action.actor=1;s.ApplyAction(0,bad,1.);
        bad=intent;bad.clock=1;s.ApplyAction(0,bad,1.);
        bad=intent;bad.action.reach=1e6;s.ApplyAction(0,bad,1.);
        bad=intent;bad.action.origin.y+=100;s.ApplyAction(0,bad,1.);
        if(!s.effects.empty())return 282;
        const auto after=1-ActionCost(p.prop.model);
        for(int i=0;i<4;++i){
            other.last=1.+.2*i;
            intent.serial=2+i*2;
            s.ApplyAction(0,intent,other.last);
            s.ApplyAction(0,intent,other.last);
            ++intent.serial;
            s.ApplyAction(0,intent,other.last+.01);
        }
        if(s.effects.size()!=4 || other.suitHealth || car.health!=1 || hull.ship.health!=1)return 283;
        intent.serial=10;
        s.ApplyAction(0,intent,2.);
        if(car.health!=after || s.effects.back().result.effect.seed!=7 || hull.ship.health!=1)return 284;
        fleet.mask=0;++intent.serial;
        s.ApplyAction(0,intent,2.3);
        if(hull.ship.health!=after || s.effects.back().result.effect.hit.kind!=HitKind::Ship)return 285;
        ++intent.serial;intent.action.direction.z=-1;
        s.ApplyAction(0,intent,2.6);
        if(s.effects.back().result.effect.hit.kind!=HitKind::None)return 286;
        other.pose.ragdoll=1;
        other.pose.bones.fill(glm::translate(glm::rotate(glm::mat4(1),1.57079633f,glm::vec3(0,0,1)),
                                             glm::vec3(0,-.91f,0)));
        intent.action.direction.z=1;
        intent.action.origin=origin+glm::dvec3(-.845,0,0);
        other.suitHealth=1;
        other.last=3.;
        ++intent.serial;
        s.ApplyAction(0,intent,other.last);
        if(s.effects.back().result.effect.hit.kind!=HitKind::Suit || other.suitHealth!=after)return 610;
        other.suitHealth=0;
        other.last=3.3;
        ++intent.serial;
        s.ApplyAction(0,intent,other.last);
        if(s.effects.back().result.effect.hit.kind!=HitKind::Suit || s.effects.back().result.effect.health!=0)return 611;
        intent.action.origin=origin+glm::dvec3(0,.74,0);
        other.last=3.6;
        ++intent.serial;
        s.ApplyAction(0,intent,other.last);
        if(s.effects.back().result.effect.hit.kind==HitKind::Suit)return 612;
        std::cout<<"Ragdoll hits at positive and zero HP, prone clearance passed\n";
        std::cout<<"Host entity health, nearest hit, miss, duplicate and stale action checks passed\n";
    }
    for(bool dedicated:{false,true}){
        Session host,a,b;
        if(!host.Host(0,dedicated,true))return 1;
        auto port=host.state->port;
        if(!a.Host(0,false,true) || host.UseForward({a.BoundPort(),42000}) || host.BoundPort()!=port)return 46;
        a.Leave();
        const auto addresses=host.LocalAddresses();
        if(!host.DirectHost() || addresses.size()!=1 || addresses.front()!="127.0.0.1:"+std::to_string(port))return 41;
        if(!a.Join(" \t"+addresses.front()+"\r\n") || !b.Join("127.0.0.1",port))return 2;
        if(a.DirectHost() || !a.LocalAddresses().empty())return 42;
        Pose pa{},pb{},ph{};
        pa.mode=Pose::Camera;pa.position.x=1.25;pb.mode=Pose::Suit;pb.body=3;pb.bones.fill(glm::mat4(1));
        int card=PickupMesh::first;
        if(!pb.inventory.Exchange(4,card))return 79;
        pa.companion=Hybrid::babyBoy;pb.companion=Hybrid::babyGirl;
        pb.style=unsigned(AstronautMesh::Style::Girl);
        pa.candela=400;pb.candela=1600;pb.adaptiveLamp=1;
        pb.visorRaised=1;
        ph.mode=dedicated?Pose::Hidden:Pose::Camera;
        double server=4242,one=0,two=0;bool play=false,clientPlay=false;int rate=WorldClock::soloLimit,clientRate=0;
        host.Tick(ph,server,rate,play);
        if(host.Connected() || play || rate!=WorldClock::soloLimit)return 34;
        for(int i=0;i<60;++i){
            a.Tick(pa,one,clientRate,clientPlay);b.Tick(pb,two,clientRate,clientPlay);host.Tick(ph,server,rate,play);
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
        if(!host.Connected() || !a.Connected() || !b.Connected() || !play || !clientPlay ||
           rate!=WorldClock::liveLimit || clientRate!=rate || one<server || two<server || host.Visitors().size()!=2 ||
           a.Visitors().size()!=(dedicated?1:2) || b.Visitors().size()!=(dedicated?1:2) || b.Visitors().back().pose.position.x!=1.25 ||
           a.Visitors().back().pose.body!=3 || a.Visitors().back().pose.candela!=1600 ||
           !a.Visitors().back().pose.visorRaised || b.Visitors().back().pose.visorRaised ||
           !a.Visitors().back().pose.adaptiveLamp || b.Visitors().back().pose.candela!=400)return 3;
        pb.visorRaised=0;
        pa.candela=pb.candela=0;
        if(a.Visitors().back().pose.inventory.Item(4)!=PickupMesh::first)return 80;
        if(a.Visitors().back().pose.companion!=Hybrid::babyGirl || b.Visitors().back().pose.companion!=Hybrid::babyBoy ||
           a.Visitors().back().pose.style!=unsigned(AstronautMesh::Style::Girl))return 184;
        pa.companion=0;
        pb.companion=63; // Ignore unknown forms without losing the rest of this suit update.
        rate=0;play=false;
        const auto tick=[&]{
            host.Tick(ph,server,rate,play);
            a.Tick(pa,one,clientRate,clientPlay);b.Tick(pb,two,clientRate,clientPlay);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        };
        if(!host.ChatReady() || !a.ChatReady() || !b.ChatReady())return 6;
        const auto pingsReady=[&]{
            for(const auto* viewer:{&host,&a,&b}){
                if(viewer->PlayerConnected(0)==dedicated || viewer->PingMs(0)!=(dedicated?-1:0) ||
                   viewer->PingMs(MaxPlayers)!=-1 || viewer->PingMs(a.Self())<0 ||
                   viewer->PingMs(b.Self())<0)return false;
            }
            return true;
        };
        for(int i=0;i<200 && !pingsReady();++i)tick();
        if(!pingsReady())return 146;
        std::cout<<"Player ping: host measured "<<host.PingMs(a.Self())<<" ms and "
                 <<host.PingMs(b.Self())<<" ms, both clients received readings\n";
        if(a.Join("192.168.1.2:99999") || !a.Connected() || !a.ChatReady())return 43;
        if(host.UseForward({static_cast<unsigned short>(port==30000?30001:30000),42000}))return 47;
        std::cout<<"Copied IPv4:port, whitespace, malformed address and active session checks passed\n";
        const auto lampOff=[](const Session& viewer,int mode){
            for(const auto& visitor:viewer.Visitors())
                if(visitor.pose.mode==mode && !visitor.pose.candela)return true;
            return false;
        };
        for(int i=0;i<80 && (!lampOff(a,Pose::Suit) || !lampOff(b,Pose::Camera));++i)tick();
        if(!lampOff(a,Pose::Suit) || !lampOff(b,Pose::Camera))return 3;
        if(a.Visitors().back().pose.companion || host.Visitors().back().pose.companion)return 185;
        pb.companion=0;
        if(!play || !clientPlay || clientRate!=0)return 35;
        if(a.SendChat("x\nx") || a.SendChat(std::string(257,'x')) || a.SendChat("\xff"))return 7;
        if(!a.SendChat("Meet at the reef") || !a.SendChat("Ocean \xf0\x9f\x90\xa2") || !b.SendChat("On my way"))return 8;
        if(!dedicated && !host.SendChat("Ready"))return 9;
        const unsigned messages=dedicated?3:4;
        for(int i=0;i<160 && (a.ChatRevision()<messages || b.ChatRevision()<messages);++i)tick();
        if(host.ChatHistory().size()!=messages || host.ChatHistory()!=a.ChatHistory() || a.ChatHistory()!=b.ChatHistory())return 10;
        const auto& history=host.ChatHistory();
        const auto label="Player "+std::to_string(a.state->self+1)+"   ";
        if(std::find(history.begin(),history.end(),label+"Meet at the reef")>=
           std::find(history.begin(),history.end(),label+"Ocean \xf0\x9f\x90\xa2"))return 11;
        std::cout<<"TCP chat: ordered UTF-8 delivery, validation and sender labels passed\n";

        const auto slot=a.state->self;
        const std::string name="Nova \xe6\x98\x9f";
        unsigned move=0;
        if(!a.SubmitChat("/name "+name,move) || move)return 22;
        if(!dedicated && !host.SubmitChat("/name Horizon",move))return 23;
        for(int i=0;i<100 && (b.PlayerName(slot)!=name || a.PlayerName(slot)!=name);++i)tick();
        if(host.PlayerName(slot)!=name || b.PlayerName(slot)!=name || a.PlayerName(slot)!=name ||
           (!dedicated && b.PlayerName(0)!="Horizon"))return 24;
        if(locationLookup){
            for(const auto* viewer:{&host,&a,&b}){
                std::vector<std::string> rows;
                SessionConsole::AppendPlayers(rows,*viewer,server);
                if(rows.size()!=(dedicated?2u:3u) ||
                   (viewer!=&host && rows.front().find("(you)")==std::string::npos))return 463;
                bool mars=false,freeCamera=false;
                for(const auto& line:rows){
                    if(!line.starts_with("Ping  ") || line.find(" ms  [")==std::string::npos)return 464;
                    mars|=line.ends_with("  |  Mars / Solar System");
                    freeCamera|=line.find(name)!=std::string::npos && line.ends_with("  |  Solar System");
                    if(viewer==&host)std::cout<<line<<'\n';
                }
                if(!mars || !freeCamera)return 465;
            }
        }
        if(!b.SubmitChat("/name nova \xe6\x98\x9f",move))return 25;
        for(int i=0;i<100 && b.ChatHistory().back().find("already taken")==std::string::npos;++i)tick();
        if(b.ChatHistory().back().find("already taken")==std::string::npos ||
           b.PlayerName(b.state->self)==name)return 26;
        const auto before=a.ChatRevision();
        if(!b.SubmitChat("/players",move) || move || b.ChatHistory().back().find(name)==std::string::npos)return 27;
        for(const auto& target:{name,std::string("NOVA \xe6\x98\x9f"),std::to_string(slot+1),"Player "+std::to_string(slot+1)})
            if(!b.SubmitChat("/tp "+target,move) || move!=slot+1)return 28;
        for(const auto& bad:{"/unknown","/tp","/tp 0","/tp 2 3","/tp 4294967297","/tp absent"})
            if(!b.SubmitChat(bad,move) || move)return 29;
        if(!a.SubmitChat("//tp 3",move) || move)return 30;
        // Client sockets can receive the same broadcast on different ticks.
        const auto escaped=name+"   /tp 3";
        for(int i=0;i<100 && (b.ChatHistory().back()!=escaped || a.ChatHistory().back()!=escaped);++i)tick();
        if(b.ChatHistory().back()!=escaped || a.ChatHistory().back()!=escaped || a.ChatRevision()!=before+1)return 31;
        std::cout<<"UTF-8 names, duplicate rejection, private commands and target lookup passed\n";

        if(!a.SubmitChat("/weather rain",move) || move || a.Weather().mode!=WeatherOverride::Auto ||
           a.ChatHistory().back().find("Only the in-game host")==std::string::npos)return 550;
        if(!host.SubmitChat("/weather snow",move) || move || host.Weather().mode!=WeatherOverride::Auto)return 551;
        if(!dedicated){
            using Economy::Result;
            const auto sender=b.Self();
            const auto ticket=host.state->peers[sender].occupant;
            const auto& target=host.state->accounts[slot].wallet;
            const auto& last=host.state->accounts[sender].last;
            if(!host.SubmitChat("/addcurrency credits "+name+" 125",move) || move || target.credits!=125)return 421;
            const auto command="/addcurrency tokens "+std::to_string(slot+1)+" 7";
            auto received=[&](Result expected){
                const auto order=b.state->pendingTrade;
                if(!order.serial || order.slot!=slot)return false;
                for(int i=0;i<160 && b.state->pendingTrade.serial;++i)tick();
                return !b.state->pendingTrade.serial && last.order==order && last.result==expected;
            };
            if(!b.SubmitChat(command,move) || !received(Result::Denied) || target.tokens)return 422;
            if(b.SetModerator(sender,ticket,true) || host.SetModerator(sender,ticket+1,true) ||
               !host.SetModerator(sender,ticket,true))return 423;
            if(!b.SubmitChat("/weather clear",move) || move ||
               b.ChatHistory().back().find("Only the in-game host")==std::string::npos)return 552;
            if(!b.SubmitChat(command,move) || !received(Result::Accepted) || target.tokens!=7)return 424;
            // A reconnect may resend the same order. A reused serial cannot authorize a new amount.
            auto retry=last.order;
            if(host.state->Exchange(sender,retry).result!=Result::Accepted || target.tokens!=7)return 425;
            ++retry.quantity;
            if(host.state->Exchange(sender,retry).result==Result::Accepted || target.tokens!=7)return 426;
            retry.generation=host.state->peers[slot].occupant+1;
            if(!b.state->StartTrade(retry) || !received(Result::Missing) || target.tokens!=7)return 427;
            if(!host.SetModerator(sender,ticket,false) || !b.SubmitChat(command,move) ||
               !received(Result::Denied) || target.tokens!=7)return 428;
            for(int i=0;i<160 && (a.Balance().credits!=125 || a.Balance().tokens!=7);++i)tick();
            if(a.Balance().credits!=125 || a.Balance().tokens!=7 || b.Balance().tokens || host.Balance().credits)return 429;
            // One fixed planet-frame centre must survive both host motion
            // and a late join. Invalid commands leave the last state intact.
            const auto camera=ph;
            const glm::dvec3 anchor{653.45678,6371002.,-12.5};
            ph.body=2;
            ph.position=anchor/Astronomy::metresPerAu;
            tick();
            if(!host.SubmitChat("/WEATHER Thunderstorm",move) || move ||
               !host.SubmitChat("/weather rain 90000",move))return 553;
            ph=camera;
            const auto storm=[&](const Session& user){
                const auto local=user.Weather();
                return local.mode==WeatherOverride::Thunderstorm && local.system==-2 && local.body==2 &&
                    glm::distance(local.center,anchor)<1.e-6 && local.radius==20000.;
            };
            for(int i=0;i<160 && (!storm(a) || !storm(b));++i)tick();
            if(!storm(host) || !storm(a) || !storm(b))return 554;
        }

        Wildlife::Site reef{{pa.system,pb.body,1,{1,0,3}},5,21,1};
        // Pick a reproducible hunting ground without injecting a death.
        while(!Wildlife::Spawn(reef).hasShark && reef.key.seed<1000)++reef.key.seed;
        Wildlife::Site sky{{pa.system,pb.body,7,{3,2,1},Wildlife::Gull}};
        Wildlife::Group ignored{};float residual=0;
        for(auto* player:{&a,&b,&host}){
            if(dedicated && player==&host)continue;
            player->Animals()->Observe(reef,server,ignored,residual);
            player->Animals()->Observe(sky,server,ignored,residual);
        }
        auto sample=[&](Session& s,const Wildlife::Site& site)->const Wildlife::View::Sample&{
            return *s.Animals()->Find(site.key);
        };
        for(int i=0;i<180 && !(sample(a,reef).sequence && sample(b,reef).sequence &&
            sample(a,sky).sequence && sample(b,sky).sequence);++i)tick();
        if(!sample(a,reef).group.hasShark || !sample(b,reef).group.hasShark || !sample(a,sky).group.count)return 12;
        const auto firstBird=sample(a,sky).group.members[0].position;
        play=true;rate=0;
        for(int i=0;i<320 && !sample(a,reef).group.caught;++i){server+=.06;tick();}
        play=false;
        for(int i=0;i<55;++i)tick();
        const auto& left=sample(a,reef).group;
        const auto& right=sample(b,reef).group;
        if(!left.caught || left.count!=9 || left.caught!=right.caught || left.dead.remaining<=0 ||
           left.dead.prey.id!=right.dead.prey.id || left.dead.joint!=right.dead.joint ||
           left.shark.position!=right.shark.position || left.members[0].position!=right.members[0].position)return 13;
        for(unsigned i=0;i<left.count;++i)if(left.members[i].id==left.dead.prey.id)return 14;
        const auto& bird=sample(a,sky).group.members[0];
        if(bird.position==firstBird || bird.position!=sample(b,sky).group.members[0].position)return 15;
        if(!dedicated && sample(host,reef).group.dead.joint!=left.dead.joint)return 16;
        const auto death=left.dead;
        for(int i=0;i<2;++i)if(std::abs(glm::length(death.joint[i+1]-death.joint[i])-.34f*death.prey.scale)>.002f)return 17;
        // Re-subscribe during the death. No history of the bite should be required.
        b.Animals()->samples.clear();
        b.Animals()->Observe(reef,server,ignored,residual);
        for(int i=0;i<140 && !sample(b,reef).sequence;++i)tick();
        if(sample(b,reef).group.dead.joint!=death.joint)return 18;
        play=true;
        for(int i=0;i<32;++i){server+=.025;tick();}
        play=false;
        for(int i=0;i<36;++i)tick();
        if(left.dead.joint==death.joint || left.dead.joint!=sample(b,reef).group.dead.joint)return 19;
        std::cout<<"Shared flocks, hunting, articulated fish death and late subscription passed\n";
        pa.mode=Pose::Ship;pa.body=2;pa.throttle=.75f;pa.hatch=1;pa.ramp=.4f;
        pa.SetShipThrust({0,1,0});
        pa.walking=1;pa.crew={0,.1f,1};pa.bones.fill(glm::mat4(1));
        for(int i=0;i<32;++i)tick();
        auto ships=[](const Session& s){
            int count=0;
            for(const auto& v:s.Visitors())if(v.pose.mode==Pose::Ship && v.pose.throttle==.75f &&
                v.pose.hatch==1 && std::abs(v.pose.ramp-.4f)<.005f && v.pose.walking &&
                v.pose.crew.z==1 && v.pose.ShipThrust().y>.999f)++count;
            return count;
        };
        if(ships(host)!=1 || ships(b)!=1 || host.Visitors().size()!=2)return 20;
        pa.mode=Pose::Camera;pa.body=-1;
        pa.adaptiveLamp=0;pa.candela=0;
        for(int i=0;i<32;++i)tick();
        if(ships(host) || ships(b) || host.Visitors().size()!=2)return 21;
        std::cout<<"Avatar engine power, thrust direction and despawn passed\n";
        // Exercise the same seat, door and motion path on listen and dedicated
        // hosts. Ownership and piloting are separate from either avatar.
        auto settle=[&]{for(int i=0;i<36;++i)tick();};
        if(a.SandboxMarket() || b.SandboxMarket() || host.SandboxMarket())return 456;
        host.state->sandboxMarket=true;settle();
        if(!a.SandboxMarket() || !b.SandboxMarket())return 457;
        host.state->sandboxMarket=false;settle();
        if(a.SandboxMarket() || b.SandboxMarket())return 458;
        if(a.Self()!=slot || slot==b.Self() || host.Self()!=0 || !host.Ships().empty())return 51;
        {
            const auto saveA=pa,saveB=pb;
            const glm::dvec3 origin(0,6400000,0);
            pa={};pa.mode=Pose::Suit;pa.body=2;pa.bones.fill(glm::mat4(1));
            pa.position=origin/Astronomy::metresPerAu;pb=pa;
            pb.position.z=4./Astronomy::metresPerAu;
            pa.prop.model=PickupView::pulse;pa.prop.body=2;pa.prop.system=pa.system;pa.prop.driver=slot;
            settle();
            const GameAction request{slot,pa.prop.model,pa.system,2,origin,{0,0,1},20};
            if(b.SubmitAction(request) || !a.SubmitAction(request))return 287;
            // Poll each frame as in the game. On Windows 36 sleep_for(5ms)
            // calls can take longer than the lifetime of a transient effect.
            std::array<unsigned,MaxPlayers> deliveries{};
            const double start=Now();
            do{
                tick();
                for(auto* viewer:{&host,&a,&b})for(const auto& e:viewer->ConsumeHits()){
                    if(e.actor!=slot || e.hit.kind!=HitKind::Suit || e.hit.id!=b.Self() ||
                       e.health!=1-ActionCost(request.model) || ++deliveries[viewer->Self()]!=1){
                        std::cerr<<"Unexpected entity event on player "<<viewer->Self()<<": actor="<<e.actor
                                 <<" kind="<<unsigned(e.hit.kind)<<" target="<<e.hit.id<<" health="<<e.health
                                 <<" deliveries="<<deliveries[viewer->Self()]<<"\n";
                        return 288;
                    }
                }
            }while(Now()-start<actionLifetime+.3);
            for(auto* viewer:{&host,&a,&b})if(deliveries[viewer->Self()]!=1){
                std::cerr<<"Missing entity event on player "<<viewer->Self()<<", host accepted serial "
                         <<host.state->peers[slot].lastAction<<", target health "
                         <<host.state->peers[b.Self()].suitHealth<<"\n";
                return 289;
            }
            pa=saveA;pb=saveB;
            std::cout<<"Confirmed entity hit delivered once to source, target and host\n";
        }
        {
            const auto saved=pa;
            pa={};pa.mode=Pose::Suit;pa.body=2;pa.bones.fill(glm::mat4(1));
            auto replicated=[&]{
                settle();
                for(const Session* viewer:{&host,&b}){
                    const auto visitors=viewer->Visitors();
                    const auto it=std::find_if(visitors.begin(),visitors.end(),[&](const auto& v){return v.id==slot;});
                    if(it==visitors.end())return false;
                    const auto& seen=it->pose;
                    if(seen.prop.model!=pa.prop.model || seen.prop.driver!=pa.prop.driver ||
                       seen.propMotion!=pa.propMotion || seen.prop.modMask!=pa.prop.modMask || seen.prop.wornMods!=pa.prop.wornMods ||
                       seen.inventory.Item(0)!=pa.inventory.Item(0) || seen.inventory.Item(1)!=pa.inventory.Item(1))return false;
                }
                return true;
            };
            int back=PickupMesh::first+int(PickupMesh::Kind::Arc);
            if(!pa.inventory.Exchange(1,back))return 239;
            pa.prop.model=PickupMesh::first+int(PickupMesh::Kind::Pulse);
            pa.prop.body=2;pa.prop.driver=slot;pa.prop.modMask=255;pa.prop.wornMods[1]=0x81;
            pa.propMotion=173;
            if(!replicated())return 240;
            pa.propMotion=0;
            pa.prop.driver=MaxPlayers; // Set down.
            if(!replicated())return 241;
            int chest=pa.prop.model;
            if(!pa.inventory.Exchange(0,chest))return 242;
            pa.prop={};pa.prop.wornMods={0xff,0x81}; // Empty hand, both mounts occupied.
            if(!replicated())return 243;
            pa.prop.wornMods={};
            if(!replicated())return 244;
            std::cout<<"Held, deployed and stowed cosmetic masks and removal passed\n";

            auto model=std::make_shared<SharedProp::Model>();
            if(host.SubmitProp(model) || a.SubmitProp(model))return 250;
            model->name="Server exhibit";
            model->handling=SharedProp::Handling::Static;
            model->vertices={{{-.5f,0,0},{0,0,1},{1,0,0},{}},{{.5f,0,0},{0,0,1},{0,1,0},{}},
                             {{0,1,0},{0,0,1},{0,0,1},{}}};
            if(!host.SubmitProp(model) || !host.SubmitProp(model) || host.PropRevision()!=1)return 251;
            model->name="Visitor model";
            model->handling=SharedProp::Handling::Hand;
            const auto triangle=model->vertices;
            for(int i=1;i<1024;++i)model->vertices.insert(model->vertices.end(),triangle.begin(),triangle.end());
            if(!a.SubmitProp(model) || !a.SubmitProp(model))return 252;
            tick();
            if(!a.SendChat("Sharing a prop"))return 253;
            for(int i=0;i<180 && (a.PropRevision()!=2 || b.PropRevision()!=2 ||
                    b.ChatHistory().back().find("Sharing a prop")==std::string::npos);++i)tick();
            for(auto* viewer:{&host,&a,&b}){
                const auto& props=viewer->Props();
                if(props.size()!=2 || props[0]->name!="Server exhibit" ||
                   props[1]->name!=model->name || props[1]->vertices.size()!=model->vertices.size())return 254;
            }
            if(b.ChatHistory().back().find("Sharing a prop")==std::string::npos || !host.SubmitProp(model) ||
               host.PropRevision()!=2)return 255;
            pa.prop.model=SharedProp::first+1;pa.prop.body=2;pa.prop.driver=slot;
            if(!replicated())return 256;
            pa.prop.driver=MaxPlayers;
            if(!replicated())return 257;
            pa.prop.driver=b.Self();settle();
            if(host.state->peers[slot].pose.prop.model!=-1)return 258;
            pa.prop.driver=MaxPlayers;pa.prop.model=SharedProp::first+2;settle();
            if(host.state->peers[slot].pose.prop.model!=-1 || b.state->peers[slot].pose.prop.model!=-1)return 259;
            pa=saved;
            std::cout<<"Authenticated prop upload, deduplication, chat and catalog IDs passed\n";
        }
        {
            const auto savedA=pa,savedB=pb;
            pa={};pa.mode=Pose::Suit;pa.body=2;pa.rescuable=1;pa.bones.fill(glm::mat4(1));
            pa.position.y=6400000./Astronomy::metresPerAu;
            pb=pa;pb.position.z=1./Astronomy::metresPerAu;pb.style=unsigned(AstronautMesh::Style::Woman);
            settle();
            const unsigned partner=b.Self();
            auto invite=[&](SocialAction action){
                if(!a.RequestSocial(partner,action))return false;
                settle();
                const auto p=b.SocialOf(partner);
                return p.status==SocialStatus::Pending && p.action==action && p.initiator==slot &&
                       p.partner==partner && p.serial && p.serial==a.SocialOf(slot).serial;
            };
            if(a.RequestSocial(slot,SocialAction::Kiss) || !invite(SocialAction::Kiss))return 219;
            const auto prior=b.SocialOf(partner).serial;
            if(a.AcceptSocial() || !b.DeclineSocial(prior))return 220;
            settle();
            if(a.SocialOf(slot).serial || !invite(SocialAction::HoldHands))return 221;
            if(b.AcceptSocial(prior) || !b.AcceptSocial())return 222;
            settle();
            if(a.SocialOf(slot).status!=SocialStatus::Active || !a.CancelSocial())return 223;
            settle();
            if(b.SocialOf(partner).serial || !invite(SocialAction::Procreate) || !b.AcceptSocial())return 224;
            settle();
            if(a.SocialOf(slot).status!=SocialStatus::Active || !b.CancelSocial())return 225;
            settle();
            if(a.ConsumeNewBaby() || !invite(SocialAction::Procreate) || !b.AcceptSocial())return 226;
            settle();
            auto* active=host.state->social.Find(slot);
            if(!active || active->state.status!=SocialStatus::Active || a.ConsumeNewBaby())return 227;
            active->started-=ProcreateSeconds;
            settle();
            if(a.SocialOf(slot).serial || !a.ConsumeNewBaby() || b.ConsumeNewBaby())return 228;
            settle();
            if(a.ConsumeNewBaby())return 229;
            pa=savedA;pb=savedB;
            std::cout<<"Social consent, cancellation, age checks and one-time family completion passed\n";
        }
        // A companion stays on its own planet after its owner leaves the surface.
        CompanionPose pet{};
        pet.form=Hybrid::formCount;pet.body=3;pet.position={0,3400000,0};pet.gait=.35f;
        a.PublishCompanion(pet);settle();
        for(auto* viewer:{&host,&b}){
            const auto sample=viewer->CompanionOf(slot);
            if(sample.form!=pet.form || sample.body!=3 || glm::distance(sample.position,pet.position)>.001 || sample.gait!=pet.gait)return 190;
        }
        pa.companion=Hybrid::babyBoy;settle();
        if(host.CompanionOf(slot).form || b.CompanionOf(slot).form || b.Visitors().back().pose.companion!=pa.companion)return 191;
        pa.companion=0;
        auto invalidPet=pet;
        invalidPet.form=63;if(Valid(invalidPet))return 192;
        invalidPet=pet;invalidPet.walking=MaxShips+1;if(Valid(invalidPet))return 192;
        invalidPet=pet;invalidPet.gait=NAN;if(Valid(invalidPet))return 192;
        invalidPet=pet;invalidPet.axes[2]={};if(Valid(invalidPet))return 192;
        if(!dedicated){
            pet.form=Hybrid::babyBoy;host.PublishCompanion(pet);settle();
            if(a.CompanionOf(0).form!=pet.form || b.CompanionOf(0).form!=pet.form)return 193;
            host.PublishCompanion({});settle();
            if(a.CompanionOf(0).form || b.CompanionOf(0).form)return 194;
        }
        ShipState hull{};
        hull.owner=hull.pilot=slot;
        hull.gravity=1; // Exercise denial of a gravity switch on an enabled ship.
        hull.body=2;hull.powered=1;hull.position={0,7200000,0};hull.velocity={105,0,0};
        auto crew=[&](Pose& person,float z){
            person.mode=Pose::Suit;person.system=hull.system;person.body=hull.body;
            person.bones.fill(glm::mat4(1));
            person.walking=std::uint8_t(slot+1);person.crew={0,0,z};
            person.position=(hull.position+glm::dvec3(person.crew))/Astronomy::metresPerAu;
        };
        crew(pa,PilotSeat::pelvis.z);
        pa.crew=PilotSeat::pelvis;
        pa.position=(hull.position+glm::dvec3(pa.crew))/Astronomy::metresPerAu;
        pa.SetPilotSticks({.35f,-.48f,.77f,.1f});
        crew(pb,PilotSeat::stand);
        SurfaceFleet fleet{};
        fleet[19].model=5;fleet[19].body=2;fleet[19].driver=b.Self();fleet[19].health=.7f;
        fleet[19].wheels[5]={.235f,6.1f,-.56f};
        auto matchesWheel=[](WheelRig::Pose lhs,WheelRig::Pose rhs){
            return std::abs(lhs.travel-rhs.travel)<.002f && std::abs(lhs.steer-rhs.steer)<.003f &&
                   std::abs(std::remainder(lhs.angle-rhs.angle,Turn))<.013f;
        };
        a.PublishVehicles(fleet);
        pa.prop.model=7;pa.prop.body=2;pa.prop.velocity.z=3;
        pb.controls={std::uint8_t(slot),37,19};
        // Admit the visiting passenger before sealing the ship for FTL.
        hull.open=1;hull.hatch=1;
        a.PublishShip(hull);settle();
        a.SetHatch(slot,false);
        hull.open=0;hull.hatch=0;
        a.PublishShip(hull);settle();
        const auto seen=b.Visitors();
        const auto seated=std::find_if(seen.begin(),seen.end(),[&](const auto& v){return v.id==slot;});
        if(seated==seen.end() || seated->pose.mode!=Pose::Suit || seated->pose.walking!=slot+1 ||
           glm::distance(seated->pose.crew,pa.crew)>.001f ||
           glm::distance(seated->pose.PilotSticks(),pa.PilotSticks())>.001f)return 52;
        std::cout<<"Pilot suit, seat attachment and stick replication passed\n";
        auto helm=[&](unsigned expected){
            for(const auto* viewer:{&host,&a,&b}){
                const auto list=viewer->Ships();
                if(list.size()!=1 || list.front().owner!=slot || list.front().pilot!=expected)return false;
            }
            return true;
        };
        if(!helm(slot) || b.Vehicles(slot)[19].driver!=b.Self() ||
           b.Vehicles(slot)[19].health!=.7f || b.Visitors().back().pose.prop.velocity.z!=3 ||
           a.Visitors().back().pose.controls.keys!=37 || a.Visitors().back().pose.controls.slot!=19)return 52;
        auto invalid=pa;
        auto badVehicle=fleet[19];badVehicle.axes[1]={};if(Valid(badVehicle))return 53;
        invalid.controls.slot=21;if(Valid(invalid))return 53;
        invalid=pa;invalid.ragdoll=2;if(Valid(invalid))return 53;
        invalid=pa;invalid.prop.velocity.z=NAN;if(Valid(invalid))return 53;
        invalid=pa;invalid.controls.keys=64;if(Valid(invalid))return 53;
        if(a.CanStartFtl(hull))return 155; // A walking passenger is still aboard.
        if(locationLookup){
            for(const auto* viewer:{&host,&a,&b})
                for(const auto passenger:{slot,b.Self()})
                    if(viewer->PlayerLocation(passenger,server)!="Earth / Solar System  |  Explorer")return 471;
            std::vector<std::string> rows;
            SessionConsole::AppendPlayers(rows,host,server);
            for(const auto& row:rows)if(row.ends_with("  |  Explorer"))std::cout<<row<<'\n';
        }
        const std::string shipName="Aurora \xce\xa9";
        if(!a.RenameShip(slot,shipName) || b.RenameShip(slot,"Guest"))return 475;
        settle();
        for(const auto* viewer:{&host,&a,&b}){
            if(viewer->ShipNickname(slot)!=shipName)return 476;
            if(locationLookup)for(const auto passenger:{slot,b.Self()})
                if(viewer->PlayerLocation(passenger,server)!="Earth / Solar System  |  "+shipName)return 477;
        }
        const auto oldName=host.state->ships[slot].label;
        if(!a.RenameShip(slot,"") || !a.RenameShip(slot,"Orion") || !a.RenameShip(slot,"  "))return 478;
        settle();
        NamePage delayed;
        delayed.Add(0,oldName);
        host.state->ReceiveNames(slot,delayed);
        if(!host.ShipNickname(slot).empty() || !b.ShipNickname(slot).empty() ||
           (locationLookup && b.PlayerLocation(slot,server)!="Earth / Solar System  |  Explorer"))return 479;
        if(!a.RenameShip(slot,shipName))return 480;
        pb.mode=Pose::Camera;settle();
        if(locationLookup && host.PlayerLocation(b.Self(),server)!="Earth / Solar System")return 472;
        if(!a.CanStartFtl(hull) || b.CanStartFtl(hull))return 156;
        auto arrival=hull;
        arrival.velocity={};arrival.stabilizing=1;
        arrival.fuel-=FtlCostKg(hull.system,hull.system);
        arrival.body=3;
        a.PublishShip(arrival);settle();
        if(!a.CanStartFtl(arrival) || b.Ships()[0].body!=3 ||
           host.Ships()[0].fuel!=arrival.fuel)return 183;
        arrival.fuel-=FtlCostKg(arrival.system,0);
        arrival.system=0;arrival.body=1;
        a.PublishShip(arrival);
        auto moving=arrival;moving.velocity.x=3;
        a.PublishShip(moving); // Physics resumed before the next network tick.
        settle();
        if(!helm(slot) || !a.CanStartFtl(arrival) || b.Ships()[0].system!=0 ||
           host.Ships()[0].body!=1 || host.Ships()[0].velocity.x!=0)return 157;
        arrival.fuel-=FtlCostKg(arrival.system,-2);
        arrival.system=-2;arrival.body=2;
        a.PublishShip(arrival);settle();
        if(!a.CanStartFtl(arrival) || b.Ships()[0].system!=-2 ||
           b.Ships()[0].fuel!=arrival.fuel)return 158;
        hull.fuel=arrival.fuel;
        crew(pb,1.75f);
        std::cout<<"Owner FTL round trip, pilot retention, passenger and cargo interlocks passed\n";
        // Guests present one of the existing keycards at the actual reader.
        // A player cannot open a locked hatch from outside, operate cabin
        // services, or authorize themself by spawning an unlimited keycard.
        const auto reader=[&]{
            crew(pb,0);
            pb.walking=0;
            pb.position=(hull.position+glm::dmat3(hull.axes)*glm::dvec3(1.28,-1.33,-5.93))/Astronomy::metresPerAu;
            pb.controls={};
            pb.prop={};
            pb.inventory={};
        };
        const auto authorize=[&](Session& client,auto pump){
            const auto prior=pb;
            const auto id=hull.owner;
            if(client.CanAccess(id,client.Self()))return false;
            reader();
            int key=PickupMesh::Id(PickupMesh::Kind::Science);
            if(!pb.inventory.Exchange(5,key))return false;
            client.ScanCard(id);pump();
            if(a.PendingCard(id)!=client.Self() || client.PendingCard(id)!=client.Self())return false;
            a.DecideCard(id,client.Self(),true);pump();
            pb=prior;
            return client.CanAccess(id,client.Self()) && a.CanAccess(id,client.Self()) &&
                   host.CanAccess(id,client.Self()) && client.PendingCard(id)==MaxPlayers;
        };
        if(!a.CanAccess(slot,slot) || b.CanAccess(slot,b.Self()))return 262;
        b.SetGravity(slot,false);b.RequestPilot(slot);settle();
        if(!a.Ships()[0].gravity || !helm(slot))return 263;
        reader();
        b.ScanCard(slot);b.SetHatch(slot,true);b.SetRamp(slot,true);settle();
        if(a.PendingCard(slot)!=MaxPlayers || host.Ships()[0].open || host.Ships()[0].rampEnabled)return 264;
        pb.prop.model=PickupMesh::Id(PickupMesh::Kind::Command);
        pb.prop.body=hull.body;pb.prop.system=hull.system;pb.prop.driver=b.Self();
        pb.position.x+=100./Astronomy::metresPerAu;
        b.ScanCard(slot);settle();
        if(a.PendingCard(slot)!=MaxPlayers)return 265;
        pb.position.x-=100./Astronomy::metresPerAu;
        b.ScanCard(slot);settle();
        if(a.PendingCard(slot)!=b.Self())return 266;
        a.DecideCard(slot,b.Self(),false);settle();
        if(b.CanAccess(slot,b.Self()) || a.PendingCard(slot)!=MaxPlayers)return 267;
        b.ScanCard(slot);settle();
        if(a.PendingCard(slot)!=b.Self())return 268;
        host.state->ships[slot].offerUntil=Now()-1.;
        a.DecideCard(slot,b.Self(),true);settle();
        if(a.PendingCard(slot)!=MaxPlayers || b.CanAccess(slot,b.Self()))return 269;
        if(!authorize(b,settle))return 270;
        pb.prop={};
        // Actual pilot and passenger snapshots, including a rejected launch
        // while standing, a seat release in cruise, then a change of system.
        crew(pb,1.75f);settle();
        a.PublishWarp(slot,.5f);settle();
        if(host.Ships()[0].Warping() || a.CanStartFtl(hull))return 571;
        const auto buckle=[&]{
            crew(pb,0);
            pb.crew=PassengerSeats::Pelvis(0,false);
            pb.position=(hull.position+glm::dvec3(pb.crew))/Astronomy::metresPerAu;
            b.RequestSeat(slot,0);settle();
            return a.SeatedShip(b.Self())==slot && a.CanStartFtl(hull);
        };
        if(!buckle())return 572;
        for(int system:{0,-2}){
            a.PublishWarp(slot,.5f);settle();
            if(!b.Ships()[0].Warping() || std::abs(b.Ships()[0].WarpStrength()-.5f)>.01f)return 573;
            b.RequestSeat(MaxShips,0);
            crew(pb,-4);crew(pa,1.75f);settle();
            b.SetHatch(slot,true);a.PublishWarp(slot,1.f);settle();
            if(!helm(slot) || a.SeatedShip(b.Self())!=MaxShips || b.Ships()[0].open ||
               b.Ships()[0].WarpStrength()!=1.f)return 574;
            hull.fuel-=FtlCostKg(hull.system,system);
            hull.system=system;hull.body=system?2:1;
            hull.stabilizing=1;hull.velocity={};
            a.PublishShip(hull);settle();
            if(!helm(slot) || b.Ships()[0].Warping() || b.Ships()[0].system!=system ||
               b.Ships()[0].fuel!=hull.fuel)return 575;
            crew(pa,PilotSeat::pelvis.z);
            if(!system && !buckle())return 576;
        }
        std::cout<<"FTL crew launch, walking, sealed cabin and arrival round trip passed\n";
        crew(pb,1.75f);
        std::cout<<"Card proximity, locked hatch and gravity, owner denial, expiry and approval passed\n";
        const auto stale=host.state->ships[slot].current;
        b.RequestPilot(slot);b.SetGravity(slot,false);settle();
        if(!helm(slot) || a.Ships()[0].gravity)return 54;
        pb.position.x+=5000./Astronomy::metresPerAu;
        crew(pa,-4);a.RequestPilot(MaxShips);settle();
        if(!helm(MaxPlayers))return 55;
        b.SetHatch(slot,true);b.SetRamp(slot,true);b.SetGravity(slot,true);settle();
        if(host.Ships()[0].open || b.Ships()[0].open || host.Ships()[0].gravity ||
           host.Ships()[0].rampEnabled || b.Ships()[0].rampEnabled)return 56;
        crew(pb,-4);b.SetHatch(slot,true);settle();
        if(!a.Ships()[0].open || !host.Ships()[0].open || a.Ships()[0].rampEnabled)return 57;
        b.SetRamp(slot,true);settle();
        if(!a.Ships()[0].open || !a.Ships()[0].rampEnabled || !host.Ships()[0].rampEnabled)return 57;
        a.SetHatch(slot,false);settle();
        if(b.Ships()[0].open || host.Ships()[0].open || !b.Ships()[0].rampEnabled)return 58;
        a.SetRamp(slot,false);settle();
        if(b.Ships()[0].rampEnabled || host.Ships()[0].rampEnabled)return 58;
        crew(pb,PilotSeat::stand);settle();
        if(!helm(b.Self()))return 59;
        crew(pb,PilotSeat::pelvis.z);
        hull.pilot=b.Self();hull.position.x+=20;hull.fuel-=100;hull.wear=.4f;
        hull.coating.Expose({0,-470,7200},.001f,.72f,8.);
        b.SetGravity(slot,true);b.PublishShip(hull);settle();
        if(b.RenameShip(slot,"Guest pilot") || b.ShipNickname(slot)!=shipName)return 481;
        if(!helm(b.Self()) || a.Ships()[0].position.x!=20 || host.Ships()[0].fuel!=hull.fuel ||
            a.Ships()[0].wear!=.4f || !a.Ships()[0].gravity || !hull.coating.charred[2] ||
            a.Ships()[0].coating.charred!=hull.coating.charred)return 60;
        crew(pa,-4);a.SetHatch(slot,true);settle();
        if(!b.Ships()[0].open)return 61;
        // Old motion data can travel with a new helm release. It must
        // never restore burnt coating on this generation.
        const auto charred=hull.coating.charred;
        hull.coating={};
        hull.position.x=22;
        crew(pb,1.75f);b.PublishShip(hull);b.RequestPilot(MaxShips);settle();
        host.state->ApplyShip(slot,stale,99999,Now());
        if(host.Ships()[0].coating.charred!=charred || a.Ships()[0].coating.charred!=charred)return 682;
        if(!helm(MaxPlayers) || host.Ships()[0].position.x!=22)return 62;
        b.RequestSeat(slot,HelmSeat);settle();
        if(!helm(MaxPlayers) || a.SeatOf(b.Self())!=HelmSeat)return 485;
        a.RevokeCards(slot);settle();
        if(host.CanAccess(slot,b.Self()) || b.CanAccess(slot,b.Self()) ||
           a.SeatOf(b.Self())!=-1 || b.SeatOf(b.Self())!=-1)return 271;
        crew(pb,1.75f);b.RequestPilot(slot);settle();
        if(!helm(MaxPlayers))return 272;
        crew(pa,-4);a.SetHatch(slot,false);settle();
        crew(pb,-4);b.SetHatch(slot,true);settle();
        if(!host.Ships()[0].open)return 273; // Emergency exit from inside.
        hull.health=0;
        a.PublishShip(hull);settle();b.RequestPilot(slot);settle();
        if(!helm(MaxPlayers) || b.Ships()[0].health!=0)return 63;
        a.DismissShip(slot);settle();
        if(!host.Ships().empty() || !b.Ships().empty())return 64;
        hull.health=1;hull.pilot=MaxPlayers;
        a.PublishShip(hull);settle();
        if(!helm(MaxPlayers))return 65; // Stale claim cannot apply to a replacement.
        host.state->ReceiveNames(slot,delayed);
        if(!host.ShipNickname(slot).empty() || !a.ShipNickname(slot).empty() || !b.ShipNickname(slot).empty())return 482;
        const std::string fullName(MaxShipNameBytes,'Z');
        if(!a.RenameShip(slot,fullName))return 483;
        settle();
        std::cout<<"Shared ships: exclusive helm, hatch access, takeover, damage and replicated props passed\n";
        Session late;
        if(!late.Join("127.0.0.1",port))return 32;
        for(int i=0;i<150 && late.PlayerName(slot)!=name;++i){
            late.Tick(pb,two,clientRate,clientPlay);
            tick();
        }
        if(late.PlayerName(slot)!=name)return 33;
        const auto lateTick=[&]{late.Tick(pb,two,clientRate,clientPlay);tick();};
        if(!dedicated){
            for(int i=0;i<150 && late.Weather().mode!=WeatherOverride::Thunderstorm;++i)lateTick();
            if(late.Weather().mode!=WeatherOverride::Thunderstorm || late.Weather().center!=host.Weather().center ||
               !host.SubmitChat("/weather reset",move))return 555;
            const auto automatic=[&]{return a.Weather().mode==WeatherOverride::Auto &&
                b.Weather().mode==WeatherOverride::Auto && late.Weather().mode==WeatherOverride::Auto;};
            for(int i=0;i<150 && !automatic();++i)lateTick();
            if(!automatic())return 556;
            std::cout<<"Host-only weather, fixed location, late join and reset passed\n";
        }
        for(int i=0;i<150 && late.PropRevision()!=2;++i)lateTick();
        if(late.Props().size()!=2 || late.Props()[0]->name!="Server exhibit" ||
           late.Props()[1]->name!="Visitor model" || late.Props()[1]->vertices.size()!=3072)return 260;
        for(int i=0;i<80 && late.Ships().empty();++i)lateTick();
        if(late.Ships().size()!=1 || late.Ships()[0].position.x!=22)return 66;
        for(int i=0;i<250 && late.ShipNickname(slot)!=fullName;++i)lateTick();
        if(late.ShipNickname(slot)!=fullName)return 484;
        std::cout<<"Ship names, crew roster, owner checks, reset, replacement and late join passed\n";
        const auto lateSettle=[&]{for(int i=0;i<36;++i)lateTick();};
        if(!authorize(late,lateSettle))return 274;
        crew(pb,1.75f);
        late.RequestPilot(slot);
        for(int i=0;i<80 && !helm(late.Self());++i)lateTick();
        if(!helm(late.Self()))return 67;
        const auto lateSlot=late.Self();
        late.Leave();settle();
        if(host.CanAccess(slot,lateSlot) || a.CanAccess(slot,lateSlot))return 275;
        if(late.PropRevision() || !late.Props().empty())return 261;
        std::cout<<"Shared prop late join and session reset passed\n";
        if(!helm(MaxPlayers))return 68;
        ShipState fighter=hull;
        fighter.owner=fighter.pilot=b.Self();fighter.fighter=1;
        fighter.position.z-=100.;
        b.PublishShip(fighter);settle();
        b.PublishShip(fighter);b.FirePulse(b.Self());
        bool seenByPilot=false,seenByTarget=false;
        for(int i=0;i<40;++i){
            b.PublishShip(fighter);a.PublishShip(hull);tick();
            for(const auto& event:b.Pulses())if(event.target==slot && event.owner==b.Self())seenByPilot=true;
            for(const auto& event:a.Pulses())if(event.target==slot && event.owner==b.Self())seenByTarget=true;
        }
        if(!seenByPilot || !seenByTarget)return 79;
        for(auto* viewer:{&a,&b,&host}){
            if(viewer->Ships().size()!=2)return 80;
            for(const auto& ship:viewer->Ships()){
                if(ship.owner==slot && ship.health!=1-PulseDamage)return 81;
                if(ship.owner==b.Self() && (!ship.fighter || ship.health!=1))return 82;
            }
        }
        b.DismissShip(b.Self());settle();
        std::cout<<"Fighter pulse and persistent health replicated to pilot and target\n";
        {
            // Reuse the ordinary card reader and real seat reservation path.
            const auto savedShip=hull;
            const auto savedA=pa,savedB=pb;
            hull.owner=ShipId(slot,1);hull.variant=VigilHull;hull.pilot=slot;
            hull.position.z+=100.;
            crew(pa,PilotSeat::pelvis.z);pa.variant=VigilHull;pa.walking=std::uint8_t(hull.owner+1);
            a.PublishShip(hull);settle();
            if(!authorize(b,settle))return 986;
            pb={};pb.mode=Pose::Suit;pb.bones.fill(glm::mat4(1));
            pb.system=hull.system;pb.body=hull.body;pb.variant=VigilHull;
            pb.walking=std::uint8_t(hull.owner+1);
            pb.crew=PassengerSeats::Stand(TurretSeat,false,true)+glm::vec3(0,.88f,0);
            pb.position=(hull.position+glm::dvec3(pb.crew))/Astronomy::metresPerAu;
            b.RequestSeat(hull.owner,TurretSeat);settle();
            for(auto* viewer:{&host,&a,&b})
                if(viewer->SeatOf(b.Self())!=TurretSeat || viewer->SeatedShip(b.Self())!=hull.owner)return 982;
            pb.crew=PassengerSeats::Pelvis(TurretSeat,false,true);
            pb.position=(hull.position+glm::dvec3(pb.crew))/Astronomy::metresPerAu;
            a.PublishShip(hull);a.FirePulse(hull.owner);
            b.FireTurret(hull.owner,{0,0,-1});
            for(int i=0;i<36;++i){a.PublishShip(hull);tick();}
            const auto turret=host.PulseSerial(hull.owner,true),pilot=host.PulseSerial(hull.owner);
            if(!turret || !pilot || turret==pilot)return 983;
            for(auto* viewer:{&a,&b})
                if(viewer->PulseSerial(hull.owner,true)!=turret || viewer->PulseSerial(hull.owner)!=pilot)return 987;
            a.RevokeCards(hull.owner);settle();
            if(b.SeatOf(b.Self())!=-1 || host.CanAccess(hull.owner,b.Self()))return 988;
            b.RequestSeat(MaxShips,0);a.DismissShip(hull.owner);
            hull=savedShip;pa=savedA;pb=savedB;settle();
            std::cout<<"Vigil pilot and guest gunner fire replicated independently, then gunner access revoked\n";
        }

        // Both classes share one per-player slot budget. Use both surface
        // pages, mix vehicles with both ship quotas, and take a high-index seat.
        fleet.fill(fleet.back());
        a.PublishVehicles(fleet);settle();
        if(b.Vehicles(slot).front().model!=-1 || b.Ships().size()!=1)return 83;
        a.DismissShip(slot);a.PublishVehicles(fleet);a.PublishShip(hull);settle();
        if(!b.Ships().empty())return 84;
        for(auto* viewer:{&host,&a,&b})for(const auto& vehicle:viewer->Vehicles(slot))
            if(vehicle.model!=5 || vehicle.driver!=b.Self() ||
               !matchesWheel(vehicle.wheels[5],fleet.back().wheels[5]))return 85;
        fleet={};
        auto& cab=fleet[19];
        cab.model=0;cab.body=2;cab.driver=slot;cab.childSeat=b.Self()+1;
        cab.wheels[2]={-.18f,.123f,.43f};
        a.PublishVehicles(fleet);settle();
        for(auto* viewer:{&host,&a,&b}){
            const auto& car=viewer->Vehicles(slot)[19];
            if(car.driver!=slot || car.childSeat!=b.Self()+1 || !matchesWheel(car.wheels[2],cab.wheels[2]) ||
               car.wheels[5].angle!=0)return 235;
        }
        std::cout<<"Wheel rotation, steering and suspension for drivers, passengers and observers passed\n";
        constexpr unsigned hulls=GroundShipLimit+SpaceShipLimit;
        constexpr unsigned vehicles=VehiclesPerPlayer-hulls;
        fleet={};
        for(unsigned i=0;i<vehicles;++i){fleet[i].model=3;fleet[i].body=2;}
        a.PublishVehicles(fleet);
        for(unsigned i=vehicles;i<VehiclesPerPlayer;++i){
            hull.owner=ShipId(slot,i);
            hull.position.x=200.+30.*i;
            auto deployed=hull;
            if(i<vehicles+GroundShipLimit){
                deployed.grounded=1;
                deployed.position.y=6371002.;
                deployed.velocity={};
            }
            a.PublishShip(deployed);
        }
        settle();
        const auto last=hull.owner;
        const auto oldGeneration=b.ShipGeneration(last);
        if(!oldGeneration || oldGeneration!=a.ShipGeneration(last) || ShipId(slot,20)!=MaxShips)return 86;
        for(auto* viewer:{&host,&a,&b}){
            if(viewer->Ships().size()!=hulls || viewer->Vehicles(slot).back().model!=-1)return 87;
            for(unsigned i=0;i<vehicles;++i)if(viewer->Vehicles(slot)[i].model!=3)return 87;
        }
        auto cabinPet=pet;
        cabinPet.form=Hybrid::babyGirl;cabinPet.walking=last+1;
        cabinPet.body=hull.body;cabinPet.system=hull.system;cabinPet.position={0,-1.05,-2};
        if(!authorize(b,settle) || b.CanAccess(slot,b.Self()))return 276;
        if(host.state->party.Members(slot)!=(1u<<slot))return 601;
        {
            FleetParty test;
            test.Reconcile(6);
            if(test.Members(1)!=2 || test.Members(2)!=4)return 604;
            test.leader[2]=2;
            test.Reconcile(6);
            if(test.Members(2)!=6 || test.Members(1)!=6)return 605;
            test.leader[3]=2; // Shipless crew stay with the remaining owner.
            test.Depart(1,4);
            if(test.Members(2)!=12 || test.Members(3)!=12 || test.Members(1))return 606;
            test.Reconcile(0);
            if(test.Members(2) || test.Members(3))return 613;
        }
        {
            // A returning player starts a separate fleet. The original owner
            // brings all thirteen ships, and the cleared visitor joins on foot.
            if(!late.Join("127.0.0.1",port) || !a.RenameShip(last,shipName))return 614;
            const auto fleetTick=[&]{late.Tick({},two,clientRate,clientPlay);tick();};
            const auto waitFleet=[&](auto ready){
                for(int i=0;i<240 && !ready();++i)fleetTick();
                return ready();
            };
            const auto latest=[](const Session& player,const std::string& text){
                const auto& lines=player.ChatHistory();
                return !lines.empty() && lines.back().find(text)!=std::string::npos;
            };
            if(!waitFleet([&]{return late.Connected() && late.ChatReady();}))return 615;
            const auto leader=late.Self();
            auto flagship=hull;
            flagship.owner=leader;flagship.position.z+=2000.;
            late.PublishShip(flagship);
            if(!late.SubmitChat("/name Relay",move) || !waitFleet([&]{
                return a.PlayerName(leader)=="Relay" && a.state->party.Members(leader)==(1u<<leader) &&
                       host.ShipNickname(last)==shipName;
            }))return 616;
            const auto pairMask=(1u<<slot)|(1u<<leader);
            const auto outside=host.ChatRevision();
            if(!a.SubmitChat("/fleet join Relay",move) || !waitFleet([&]{
                return a.state->party.leader[slot]==leader+1 && host.state->party.Members(slot)==pairMask &&
                       b.state->party.leader[leader]==leader+1 &&
                       late.state->party.Members(leader)==pairMask && latest(late,name+" joined the fleet");
            }))return 617;
            if(host.ShipGeneration(last)!=oldGeneration || host.CanAccess(last,leader))return 618;
            if(!b.SubmitChat("/fleet join "+std::to_string(leader+1),move))return 607;
            const auto allMembers=pairMask|(1u<<b.Self());
            const auto guest=b.PlayerName(b.Self());
            if(!waitFleet([&]{
                return b.state->party.Members(b.Self())==allMembers && host.state->party.Members(slot)==allMembers &&
                       latest(a,guest+" joined the fleet") && latest(late,guest+" joined the fleet");
            }))return 608;
            if(!b.SubmitChat("/p All aboard",move) || !waitFleet([&]{
                const auto line="[Party] "+guest+"   All aboard";
                return latest(a,line) && latest(late,line) && latest(b,line);
            }))return 619;
            if(!b.SubmitChat("/fleet leave",move))return 609;
            if(!waitFleet([&]{
                return !b.state->party.Members(b.Self()) && host.state->party.Members(slot)==pairMask &&
                       latest(b,"You left the fleet") && latest(a,guest+" left the fleet") &&
                       latest(late,guest+" left the fleet");
            }))return 620;
            const auto other=b.ChatRevision();
            if(!a.SubmitChat("/p Owners only",move) || !waitFleet([&]{
                return latest(a,"Owners only") && latest(late,"Owners only");
            }))return 621;
            const auto notices=a.ChatRevision(),relayNotices=late.ChatRevision();
            b.commsEnabled=false;
            crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
            if(!waitFleet([&]{return host.state->peers[b.Self()].pose.walking==last+1;}))return 602;
            b.commsEnabled=true;
            for(int i=0;i<36;++i)fleetTick();
            if(a.ChatRevision()!=notices || late.ChatRevision()!=relayNotices)return 622;
            pb.walking=0;pb.crew={};
            if(!waitFleet([&]{return !host.state->peers[b.Self()].pose.walking;}))return 623;
            b.PublishCompanion(cabinPet);
            crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
            b.RequestPilot(last);
            if(!waitFleet([&]{return latest(a,"Unknown boarder") && latest(late,"Unknown boarder");}))return 603;
            for(int i=0;i<36;++i)fleetTick();
            if(a.ChatRevision()!=notices+1 || late.ChatRevision()!=relayNotices+1 ||
               !latest(a,shipName) || !latest(late,shipName) ||
               b.ChatRevision()!=other || host.ChatRevision()!=outside)return 624;
            late.Leave();
            if(!waitFleet([&]{
                return a.state->party.Members(slot)==(1u<<slot) && a.state->party.leader[slot]==slot+1 &&
                       latest(a,"Relay left the fleet") && a.Ships().size()==hulls;
            }))return 625;
            std::cout<<"Fleet join, leave, private chat, silent and named boarding, leader disconnect passed\n";
        }
        if(a.Ships().back().pilot!=b.Self())return 88;
        for(auto* viewer:{&host,&a}){
            const auto sample=viewer->CompanionOf(b.Self());
            if(sample.form!=cabinPet.form || sample.walking!=last+1 || glm::distance(sample.position,cabinPet.position)>.001)return 195;
        }
        a.DismissShip(last);a.PublishShip(hull);settle();
        if(b.ShipGeneration(last)==oldGeneration || b.Ships().back().pilot!=MaxPlayers ||
           b.CanAccess(last,b.Self()))return 89;
        b.PublishCompanion(cabinPet);
        if(host.CompanionOf(b.Self()).form || a.CompanionOf(b.Self()).form || b.CompanionOf(b.Self()).form)return 196;
        b.PublishCompanion({});
        a.DismissShip(ShipId(slot,10));fleet[10].model=3;fleet[10].body=2;
        a.PublishVehicles(fleet);settle();
        if(b.Ships().size()!=hulls-1 || b.ShipGeneration(ShipId(slot,10)) || b.Vehicles(slot)[10].model!=3)return 90;
        std::cout<<"Twenty mixed vehicle slots, high-index piloting and safe slot reuse passed\n";

        // Use the final ship slot so a player-index/ship-index mixup cannot
        // pass. A denied click must expire before the chair is vacated.
        const auto approach=[&](Pose& person,int chair){
            crew(person,0);
            person.walking=std::uint8_t(last+1);
            person.crew=PassengerSeats::Pelvis(chair);
            person.position=(hull.position+glm::dvec3(person.crew))/Astronomy::metresPerAu;
        };
        const auto chairs=[&](int first,int second){
            for(auto* viewer:{&host,&a,&b}){
                if(viewer->SeatOf(slot)!=first || viewer->SeatOf(b.Self())!=second ||
                   viewer->SeatedShip(slot)!=(first<0?MaxShips:last) ||
                   viewer->SeatedShip(b.Self())!=(second<0?MaxShips:last))return false;
            }
            return true;
        };
        b.RequestPilot(MaxShips);
        const auto approachHelm=[&](Pose& person){
            crew(person,PilotSeat::stand);
            person.walking=std::uint8_t(last+1);
        };
        approachHelm(pb);b.RequestSeat(last,HelmSeat);settle();
        if(!chairs(-1,-1))return 486; // No access to this replacement.
        approach(pb,0);b.RequestSeat(last,0);settle();
        if(!chairs(-1,-1) || !authorize(b,settle))return 277;
        approachHelm(pa);a.RequestSeat(last,HelmSeat);
        b.RequestSeat(last,HelmSeat);settle(); // Too far from the helm.
        if(!chairs(HelmSeat,-1) || host.Ships().back().pilot!=MaxPlayers)return 487;
        approachHelm(pb);b.RequestSeat(last,HelmSeat);settle();
        if(!chairs(HelmSeat,-1))return 488;
        b.RequestPilot(last);settle();
        if(!chairs(HelmSeat,-1) || host.Ships().back().pilot!=MaxPlayers)return 489;
        b.RequestPilot(MaxShips);settle();
        a.RequestSeat(MaxShips,0);settle();
        if(!chairs(-1,-1) || host.Ships().back().pilot!=MaxPlayers)return 490;
        b.RequestSeat(last,HelmSeat);settle();
        if(!chairs(-1,HelmSeat) || host.Ships().back().pilot!=MaxPlayers)return 491;
        b.RequestPilot(last);settle();
        a.RequestSeat(last,HelmSeat);settle();
        if(!chairs(-1,-1) || a.Ships().back().pilot!=b.Self())return 492;
        b.RequestPilot(MaxShips);settle();
        std::cout<<"Helm reservation, exclusive control, cancellation and guest handoff passed\n";
        approach(pa,0);approach(pb,3);
        a.RequestSeat(last,0);b.RequestSeat(last,0);settle();
        if(!chairs(0,-1))return 110;
        approach(pb,0);b.RequestSeat(last,0);settle();
        if(!chairs(0,-1))return 111;
        a.RequestSeat(MaxShips,0);settle();
        if(!chairs(-1,-1))return 112;
        approach(pa,1);a.RequestSeat(last,1);b.RequestSeat(last,0);settle();
        if(!chairs(1,0))return 113;
        hull.position.x+=200.;
        a.PublishShip(hull);settle();
        if(!chairs(1,0))return 114;
        approach(pa,1);crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
        b.RequestPilot(last);settle();
        if(!chairs(1,-1) || a.Ships().back().pilot!=b.Self())return 115;
        b.RequestPilot(MaxShips);settle();
        a.DismissShip(last);hull.carrier=1;hull.cargoOpen=1;
        a.PublishShip(hull);settle();
        if(!authorize(b,settle))return 278;
        approach(pb,2);b.RequestSeat(last,2);settle();
        if(!chairs(-1,-1) || !b.Ships().back().carrier || !b.Ships().back().cargoOpen)return 116;
        pb.crew=PassengerSeats::Pelvis(2,true);
        pb.position=(hull.position+glm::dvec3(pb.crew))/Astronomy::metresPerAu;
        b.RequestSeat(last,2);settle();
        if(!chairs(-1,2))return 126;
        if(locationLookup && host.PlayerLocation(b.Self(),server)!="Earth / Solar System  |  Wayfarer")return 473;
        b.RequestSeat(MaxShips,0);settle();
        approach(pb,2);
        pa.walking=0;pa.crew={};
        pa.position=(hull.position+glm::dmat3(hull.axes)*glm::dvec3(-19.7,-1.,-60.5))/Astronomy::metresPerAu;
        settle();
        a.SetCargoGate(last,false);settle();
        hull.carrier=0;hull.cargoOpen=0;
        a.PublishShip(hull);settle();
        if(!b.Ships().back().carrier || b.Ships().back().cargoOpen)return 117;
        a.DismissShip(last);hull.fighter=1;a.PublishShip(hull);settle();
        if(!authorize(b,settle))return 279;
        b.RequestSeat(last,2);settle();
        if(!chairs(-1,-1) || !b.Ships().back().fighter)return 118;
        std::cout<<"Exclusive Explorer cabin seats, moving passengers, pilot transfer and cargo door passed\n";

        // Keep all other slots active while replacing just the last hull.
        hull.fighter=0;
        for(unsigned variant=1;variant<=4;++variant){
            a.DismissShip(last);
            hull.variant=variant;
            a.PublishShip(hull);settle();
            if(!authorize(b,settle))return 280;
            approach(pb,2);b.RequestSeat(last,2);settle();
            if(!chairs(-1,-1) || b.Ships().back().variant!=variant)return 124;
        }
        crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
        b.RequestPilot(last);settle();
        auto miner=b.Ships().back();
        if(miner.pilot!=b.Self())return 125;
        miner.minerals={2500,1000,8000};
        b.PublishShip(miner);settle();
        if(Economy::OrePrice(a.Ships().back().minerals))return 126;
        miner.minerals={};miner.powered=1;miner.grounded=0;
        miner.position={0,7200000,0};miner.axes=glm::mat3(1);
        MineField::Field survey;
        survey.Survey(miner.system,miner.body,miner.position,glm::dmat3(miner.axes));
        for(int i=0;i<36;++i){b.PublishShip(miner,&survey.Source());tick();}
        settle();
        miner.minerals=a.Ships().back().minerals;
        if(!miner.minerals[survey.rocks.front().material])return 454;
        const auto initial=survey.rocks.front().remaining;
        b.SyncSurvey(survey);
        if(survey.rocks.front().remaining+miner.minerals[survey.rocks.front().material]!=initial)return 455;
        auto staleCargo=miner;
        staleCargo.minerals={500,2000,8000};
        b.PublishShip(staleCargo);settle();
        if(a.Ships().back().minerals!=miner.minerals)return 127;
        b.PublishShip(miner);b.RequestPilot(MaxShips);settle();
        hull.variant=3; // Neither owner drift nor a stale model may reset the load.
        a.PublishShip(hull);settle();
        for(auto* viewer:{&host,&a,&b}){
            const auto cargo=viewer->Ships().back();
            if(cargo.variant!=4 || cargo.pilot!=MaxPlayers || cargo.minerals!=miner.minerals)return 128;
        }
        const auto beforeSale=a.Balance().credits;
        const auto payout=Economy::OrePrice(miner.minerals);
        if(!a.Sell({Economy::Action::Ore,3,ShipSlot(last)}))return 459;
        Economy::Receipt receipt;
        for(int i=0;i<100 && !a.TakeSale(receipt);++i)tick();
        if(receipt.paid!=payout || a.Balance().credits!=beforeSale+payout)return 460;
        a.PublishShip(miner);settle();
        for(auto* viewer:{&host,&a,&b})if(Economy::OrePrice(viewer->Ships().back().minerals))return 461;
        std::cout<<"Host-validated mining, stock sync, pilot handoff and single payout passed\n";

        pa={};pa.mode=Pose::Suit;pa.body=2;pa.rescuable=1;pa.bones.fill(glm::mat4(1));
        pa.position.y=6400000./Astronomy::metresPerAu;
        pb=pa;pa.ragdoll=1;
        pb.position.x=3./Astronomy::metresPerAu;
        if(!dedicated)ph=pb;
        const auto paired=[&](Carry style){
            for(auto* viewer:{&host,&a,&b}){
                if(viewer->CarryStyle(slot)!=style ||
                   viewer->CarrierOf(slot)!=(style==Carry::None?MaxPlayers:b.Self()) ||
                   viewer->PassengerOf(b.Self())!=(style==Carry::None?MaxPlayers:slot))return false;
            }
            return true;
        };
        settle();b.RequestCarry(slot,Carry::Back);settle();
        pb.position.x=1./Astronomy::metresPerAu;settle();
        if(!paired(Carry::None))return 91; // Previously refused click cannot grab later.
        pb.body=3;settle();b.RequestCarry(slot,Carry::Shoulder);settle();
        if(!paired(Carry::None))return 92;
        pb.body=2;settle();b.RequestCarry(slot,Carry::Back);settle();
        if(!paired(Carry::Back))return 93;
        if(!dedicated){
            ph=pb;host.RequestCarry(slot,Carry::Shoulder);settle();
            if(host.PassengerOf(0)!=MaxPlayers || !paired(Carry::Back))return 94;
        }
        b.RequestCarry(slot,Carry::Shoulder);settle();
        if(!paired(Carry::Shoulder))return 95;
        const auto staleOffer=b.state->rescue.commands[b.Self()].offer;
        a.ReleaseCarry();settle();
        if(!paired(Carry::None))return 96;
        b.RequestCarry(slot,Carry::Back);b.state->rescue.commands[b.Self()].offer=staleOffer;settle();
        if(!paired(Carry::None))return 97;
        b.RequestCarry(slot,Carry::Back);settle();
        if(!paired(Carry::Back))return 98;
        b.ReleaseCarry();settle();
        if(!paired(Carry::None))return 99;
        b.RequestCarry(slot,Carry::Back);settle();
        pa.ragdoll=0;settle();
        if(!paired(Carry::None))return 100;
        pa.ragdoll=1;settle();b.RequestCarry(slot,Carry::Shoulder);settle();
        if(!paired(Carry::Shoulder))return 101;
        pb.mode=Pose::Camera;settle();
        if(!paired(Carry::None))return 102;
        pb.mode=Pose::Suit;settle();b.RequestCarry(slot,Carry::Back);settle();
        if(!paired(Carry::Back))return 103;
        a.PublishCompanion(pet);settle();
        if(b.CompanionOf(slot).form!=pet.form)return 197;
        a.Leave();host.Tick(ph,server,rate,play);
        for(int i=0;i<80 && b.PlayerName(slot)==name;++i)tick();
        if(host.Visitors().size()!=1 || b.PlayerName(slot)==name || host.PlayerName(slot)==name)return 4;
        if(!host.PlayerLocation(slot,server).empty())return 466;
        for(int i=0;i<80 && !b.Ships().empty();++i)tick();
        if(!host.Ships().empty() || !b.Ships().empty())return 69;
        if(host.CompanionOf(slot).form || b.CompanionOf(slot).form)return 198;
        std::cout<<"Independent companion poses, pickup, ship replacement and disconnect cleanup passed\n";
        if(b.CarrierOf(slot)!=MaxPlayers || host.PassengerOf(b.Self())!=MaxPlayers ||
           b.Vehicles(slot)[10].model!=-1)return 104;
        if(a.PingMs(slot)!=-1 || host.PlayerConnected(slot) || b.PlayerConnected(slot) ||
           host.PingMs(slot)!=-1 || b.PingMs(slot)!=-1)return 147;
        std::cout<<"Ragdoll proximity, consent, carry styles, releases and disconnect cleanup passed\n";
        if(!host.Connected())return 36;
        b.Leave();
        host.Tick(ph,server,rate,play);
        if(host.Connected())return 37;
        play=false;rate=WorldClock::soloLimit;
        host.Tick(ph,server,rate,play);
        if(play || rate!=WorldClock::soloLimit)return 38;
        std::cout<<"Clock auto-resume, 1000x cap, slowdown and last disconnect passed\n";
        pb.position.x=NAN;
        if(Valid(pb))return 5;
        std::cout<<(dedicated?"Dedicated":"Player-hosted")<<" loopback passed with two clients\n";
    }
    return 0;
}
}
