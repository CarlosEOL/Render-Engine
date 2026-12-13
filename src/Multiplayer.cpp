#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <natupnp.h>
#include <wrl/client.h>
#include "Multiplayer.h"
#include "CargoDeck.h"
#include "UniverseCatalog.h"
#include "PassengerSeats.h"
#include "SessionConsole.h"
#include "FighterGame.h"
#include "Astronomy.h"
#include "WormholePassage.h"
#include "WormholePhysics.h"
#include "WorldClock.h"
#include "TcpChat.h"
#include "WildlifeServer.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <numbers>
#include <random>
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
Token RandomToken(){std::random_device rd;return (Token(rd())<<32)|rd()|1;}
template<class T> bool Number(std::string_view s,T& n){
    if(s.empty())return false;
    auto end=s.data()+s.size();
    const auto result=std::from_chars(s.data(),end,n);
    return result.ec==std::errc{} && result.ptr==end && n!=0;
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
struct ShipSwitch {
    unsigned owner=MaxShips,generation=0,serial=0,value=0;
};
// Each request is consumed once. A rejected request cannot become a seat
// reservation later, even if the chair is vacated or its ship is replaced.
struct SeatClaim {
    unsigned generation=0;
    std::uint16_t serial=0;
    std::uint8_t ship=MaxShips,seat=0;
};
using CabinSeats=std::array<SeatClaim,MaxPlayers>;
struct ShipInput {
    std::array<unsigned,VehiclesPerPlayer> spawned{};
    unsigned helm=MaxShips,helmGeneration=0;
    ShipSwitch hatch{},gravity{};
    unsigned handoff=MaxShips;
    SeatClaim passenger{};
};
// Surface vehicles travel in two independently sequenced pages. Empty
// pages cost nothing; a repeated presence mask also handles lost despawns.
constexpr unsigned PageSlots=10;
static_assert(VehiclesPerPlayer==2*PageSlots && MaxShips<=255);
struct FleetPage {
    unsigned page;
    std::array<VehiclePose,PageSlots> vehicles;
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
struct PlayerUpdate { Pose pose; ShipInput input; CarryRequest carry; unsigned surfaces; };
// Include the complete pairing even for a client whose own pose is not echoed.
struct PlayerSnapshot {
    Pose pose;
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
struct PulseEvent {
    Pulse pulse{};
    unsigned id=0;
};
struct ShipBroadcast {
    ShipFrame frame;
    unsigned hatchAck,gravityAck;
    PulseEvent event{};
};
// One small probe also distributes the host's most recent readings. Include
// slot generations so delayed reports cannot label a replacement player.
struct PingReport {
    Token challenge;
    std::array<unsigned,MaxPlayers> occupants;
    std::array<int,MaxPlayers> ms;
};
// Each datagram fits the IPv6 minimum MTU. The protocol is specific to
// little-endian x64 clients with unaligned GLM vector types.
enum Kind : unsigned { Hello=1,Challenge,Update,Snapshot,Goodbye,Observe,AnimalSnapshot,
                       ShipUpdate,ShipSnapshot,FleetUpdate,FleetSnapshot,PingProbe,PingEcho };
struct Message {
    unsigned magic=0x374c5052,kind=Hello; // RPL7
    Token nonce=0,ticket=0;
    unsigned seq=0,slot=0;
    double seconds=0;
    int rate=-1;
    unsigned recipient=0;
    std::array<unsigned char,1152> payload{};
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
    int Size()const{
        switch(kind){
            case Update:return offsetof(Message,payload)+sizeof(PlayerUpdate);
            case Snapshot:return offsetof(Message,payload)+sizeof(PlayerSnapshot);
            case ShipUpdate:return offsetof(Message,payload)+sizeof(ShipFrame);
            case ShipSnapshot:return offsetof(Message,payload)+sizeof(ShipBroadcast);
            case FleetUpdate:case FleetSnapshot:return offsetof(Message,payload)+sizeof(FleetPage);
            case Observe:return offsetof(Message,payload)+sizeof(Wildlife::Interests);
            case AnimalSnapshot:return offsetof(Message,payload)+sizeof(Wildlife::Snapshot);
            case PingProbe:return offsetof(Message,payload)+sizeof(PingReport);
            case PingEcho:return offsetof(Message,payload)+sizeof(Token);
            case Hello:case Challenge:case Goodbye:return offsetof(Message,payload);
            default:return 0;
        }
    }
};
static_assert(sizeof(Message)<=1200 && sizeof(Pose)==1000 && sizeof(ShipState)==256 &&
              std::is_trivially_copyable_v<Message>);
bool ValidTransform(const glm::dvec3& position,const glm::mat3& axes){
    for(int i=0;i<3;++i){
        if(!(std::abs(position[i])<=1.e20))return false;
        for(int j=0;j<=i;++j)
            if(!(std::abs(glm::dot(axes[i],axes[j])-(i==j?1.f:0.f))<.01f))return false;
    }
    return glm::determinant(axes)>.98f;
}
bool ValidHull(unsigned fighter,unsigned carrier,unsigned variant){
    return fighter<=1 && carrier<=1 && variant<=4 && fighter+carrier+unsigned(variant!=0)<=1;
}
bool HasPassengerSeats(const ShipState& ship){
    return !ship.fighter && !ship.variant;
}
bool FtlReady(const ShipState& ship,bool arriving=false){
    // The approach ends at rest outside the throat. No assisted departure
    // from a moving mouth or re-entry into an in-progress passage.
    if(ship.body==127 && !(arriving && ship.system==-2 && ship.orbitNormal==glm::dvec3(0) &&
        glm::length(ship.position)>WormholePhysics::ThroatRadiusKm*1000.))return false;
    return ship.HasFtl() && ship.powered && !ship.inertial && !ship.grounded &&
           !ship.open && !ship.hatch && !ship.cargoOpen && ship.health>.25f;
}
bool (*generatedBodyCheck)(int,int)=nullptr;
bool FtlDestination(int system,int body){
    if(body<0)return false;
    if(system==0)return body<3;
    if(system==-2)return body<4 || (body>=8 && body<20) || body==127; // Mouth frame, never the gas giant.
    // Generated systems have at most ten primaries with three moons each.
    if(body>=40 || !((system>=4 && system<=8) || Universe::IsStar(system)))return false;
    return generatedBodyCheck && generatedBodyCheck(system,body);
}
// Mouth-local ships have no orbit assist. During a passage that field
// encodes the inward unit tangent scaled by .5 + .5 * progress.
bool InPassage(const ShipState& s){
    return s.body==127 && s.orbitNormal!=glm::dvec3(0);
}
bool ValidPassage(const ShipState& s){
    if(!InPassage(s))return true;
    const auto path=WormholePassage::Unpack(s.orbitNormal);
    return path.Active() && path.Radius(s.position)>0. &&
        std::abs(glm::length(s.position)-WormholePhysics::ThroatRadiusKm*1000.)<1.;
}
bool Valid(const ShipState& s){
    const auto mass=std::uint64_t(s.minerals[0])+s.minerals[1]+s.minerals[2];
    return s.owner<MaxShips && s.pilot<=MaxPlayers && s.body>=0 && s.body<128 &&
        (s.body!=127 || ((s.system==-2 || s.system==0) && !s.grounded && ValidPassage(s))) &&
        ValidTransform(s.position,s.axes) && glm::length(s.position)>1. &&
        glm::length(s.velocity)<1.e9 && glm::length(s.angularVelocity)<100 &&
        glm::length(s.orbitNormal)<1.01 && glm::length(s.thrust)<1.01f &&
        s.fuel>=0 && s.fuel<=16000. && s.speedLimit>0 && s.speedLimit<=1100. &&
        s.throttle>=0 && s.throttle<=1 && s.hatch>=0 && s.hatch<=1 && std::abs(s.rampFoot)<10 &&
        s.powered<=1 && s.grounded<=1 && s.open<=1 && s.assist<=3 && s.inertial<=1 &&
        s.stabilizing<=1 && s.landingMode<=1 && s.gravity<=1 && s.cargoOpen<=s.carrier &&
        ValidHull(s.fighter,s.carrier,s.variant) && mass<=MineralCapacity(s.variant) &&
        s.health>=0 && s.health<=1 && s.wear>=0 && s.wear<=1;
}
bool Valid(const VehiclePose& v){
    if(v.driver>MaxPlayers)return false;
    return v.model==-1 || (v.model>=0 && v.model<PickupMesh::end && v.body>=0 && v.body<128 &&
        ValidTransform(v.position,v.axes) && glm::length(v.velocity)<1.e9f &&
        v.health>=0 && v.health<=1 && v.wear>=0 && v.wear<=1);
}
bool Valid(const Pose& p){
    if(p.mode<Pose::Hidden || p.mode>Pose::Ship || p.body< -1 || p.body>=128)return false;
    if(p.ragdoll>1 || p.rescuable>1)return false;
    if(p.adaptiveLamp>1 || p.candela>25600 || !ValidHull(p.fighter,p.carrier,p.variant))return false;
    if(p.mode==Pose::Ship && (p.body<0 || !(p.throttle>=0 && p.throttle<=1) ||
        !(p.hatch>=0 && p.hatch<=1) || !(std::abs(p.rampFoot)<10) ||
        !(glm::length(p.crew)<100000) || (p.walking!=0 && p.walking!=1) ||
        !(std::abs(glm::length(p.radial)-1.f)<.01f)))return false;
    if(p.walking>MaxShips || (p.walking && !(glm::length(p.crew)<100000.f)))return false;
    if(!ValidTransform(p.position,p.axes))return false;
    if(!Valid(p.prop))return false;
    if(p.controls.target>MaxPlayers || p.controls.keys>63 || p.controls.slot>VehiclesPerPlayer)return false;
    if(p.mode==Pose::Suit || (p.mode==Pose::Ship && p.walking))for(const auto& bone:p.bones){
        for(int i=0;i<4;++i)for(int j=0;j<4;++j)
            if(!(std::abs(bone[i][j])<6.f))return false;
        if(std::abs(bone[3].w-1.f)>.001f || bone[0].w || bone[1].w || bone[2].w)return false;
    }
    return true;
}
void Interpolate(VehiclePose& current,const VehiclePose& prior,double t){
    if(current.model<0 || current.model!=prior.model || current.body!=prior.body ||
       current.system!=prior.system || current.seed!=prior.seed ||
       glm::distance(current.position,prior.position)>=8.)return;
    current.position=glm::mix(prior.position,current.position,t);
    current.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(prior.axes),glm::quat_cast(current.axes),float(t)));
}
struct FleetRecord {
    SurfaceFleet vehicles{},prior{},sample{};
    unsigned mask=0;
    unsigned sequence[2]{};
    double received[2]{};
    void Presence(unsigned occupied){
        mask=occupied;
        for(unsigned i=0;i<VehiclesPerPlayer;++i)
            if(!(occupied&(1u<<i)))vehicles[i]=prior[i]=sample[i]={};
    }
    void Receive(const FleetPage& page,unsigned seq,double now){
        if(page.page>=2 || seq<=sequence[page.page])return;
        for(const auto& vehicle:page.vehicles)if(!Valid(vehicle))return;
        sequence[page.page]=seq;
        received[page.page]=now;
        for(unsigned i=0;i<PageSlots;++i){
            const unsigned index=PageSlots*page.page+i;
            if(!(mask&(1u<<index)))continue;
            prior[index]=vehicles[index];
            vehicles[index]=page.vehicles[i];
        }
    }
    void Sample(double now){
        for(unsigned i=0;i<VehiclesPerPlayer;++i)if(mask&(1u<<i)){
            sample[i]=vehicles[i];
            Interpolate(sample[i],prior[i],std::clamp((now-received[i/PageSlots])/PoseInterval,0.,1.));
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
struct Peer {
    Address address{};
    Token nonce=0,ticket=0;
    double last=0;
    unsigned seq=0,occupant=0;
    Latency ping{};
    Pose previous{},pose{};
    void Receive(const Pose& update,unsigned sequence,double now){
        previous=pose;pose=update;
        if(previous.mode!=pose.mode || previous.system!=pose.system || previous.body!=pose.body ||
           previous.ragdoll!=pose.ragdoll ||
           glm::length(previous.position-pose.position)>1.e-8)previous=pose;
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
struct Rescue {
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
    void Release(unsigned slot){
        const unsigned passenger=links[slot].carrier<MaxPlayers?slot:Passenger(slot);
        if(passenger<MaxPlayers){
            links[passenger]={};
            offers[passenger]=0;
        }
    }
    void Forget(unsigned slot){
        Release(slot);
        offers[slot]=handled[slot]=0;
        commands[slot]={};
    }
    void Update(const Pose& local,const std::array<Peer,MaxPlayers>& peers,double now){
        const auto pose=[&](unsigned i)->const Pose&{return i?peers[i].pose:local;};
        const auto eligible=[&](unsigned i){
            const auto& p=pose(i);
            return (!i || (peers[i].seq && now-peers[i].last<=.5)) &&
                   p.mode==Pose::Suit && p.rescuable && !p.walking && p.body>=0 && p.body!=127;
        };
        const auto compatible=[&](unsigned carrier,unsigned passenger,double metres){
            const auto& a=pose(carrier);
            const auto& b=pose(passenger);
            return eligible(carrier) && !a.ragdoll && eligible(passenger) && b.ragdoll &&
                   a.system==b.system && a.body==b.body &&
                   glm::distance(a.position,b.position)*Astronomy::metresPerAu<=metres;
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
struct ShipRecord {
    ShipFrame current{};
    ShipState previous{};
    unsigned seq=0;
    double received=0;
    unsigned lastFire=0;
    double readyAt=0,firedAt=0;
    PulseEvent event{};
    PulseEvent Recent(double now)const{
        if(!event.id || now-firedAt>=PulseLifetime)return {};
        auto copy=event;
        copy.pulse.age=float(std::max(0.,now-firedAt));
        return copy;
    }
    void Update(const ShipFrame& next,unsigned sequence,double now){
        if(current.generation!=next.generation){event={};lastFire=0;readyAt=0;}
        previous=current.generation==next.generation && current.authority==next.authority &&
            current.ship.body==next.ship.body && current.ship.system==next.ship.system &&
            InPassage(current.ship)==InPassage(next.ship)?
            current.ship:next.ship;
        current=next;
        seq=sequence;
        received=now;
    }
    void Assign(unsigned pilot){
        current.ship.pilot=pilot;
        ++current.authority;
        previous=current.ship;
        seq=0; // The new pilot has a different source sequence.
        lastFire=0;
    }
    ShipState Sample(unsigned self,double now)const{
        auto ship=current.ship;
        if(ship.pilot==self || (ShipPlayer(ship.owner)==self && ship.pilot==MaxPlayers))return ship;
        const double t=std::clamp((now-received)/PoseInterval,0.,1.);
        if(InPassage(ship)){
            // Preserve the exact intersection and axis. Interpolate only
            // the traversal clock while both samples are in the throat.
            auto path=WormholePassage::Unpack(ship.orbitNormal);
            path.fraction=glm::mix(WormholePassage::Unpack(previous.orbitNormal).fraction,path.fraction,t);
            ship.orbitNormal=path.Pack();
        }else ship.position=glm::mix(previous.position,ship.position,t);
        ship.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(previous.axes),glm::quat_cast(ship.axes),float(t)));
        ship.hatch=glm::mix(previous.hatch,ship.hatch,float(t));
        return ship;
    }
};
bool InReach(const Pose& p,const ShipState& s,bool helm){
    if(p.mode!=Pose::Suit || p.system!=s.system || p.body!=s.body)return false;
    const auto delta=p.position*Astronomy::metresPerAu-s.position;
    const auto local=glm::transpose(glm::dmat3(s.axes))*delta;
    const bool aboard=p.walking==s.owner+1;
    // For a moving ship use the attached suit's hull coordinates. Its world
    // sample and the pilot's can be several network frames apart.
    if(aboard && glm::distance(local,glm::dvec3(p.crew))>4.+.75*glm::length(s.velocity))return false;
    const auto point=aboard?glm::dvec3(p.crew):local;
    if(helm)return aboard && std::abs(point.x)<1.65 && std::abs(point.y)<2 && point.z>1. && point.z<3.;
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
    unsigned short port=0;
    Address server{};
    Token nonce=0,ticket=0;
    unsigned self=0,sequence=0,clockSeq=0,nextOccupant=1,pingSeq=0;
    double lastSend=0,lastServer=0,epoch=0;
    int rate=-1;
    std::array<Peer,MaxPlayers> peers{};
    Rescue rescue;
    CabinSeats seats{};
    ShipInput input{};
    double handoffUntil=0;
    unsigned hatchAck=0,gravityAck=0;
    std::array<FleetRecord,MaxPlayers> fleets{};
    std::array<ShipRecord,MaxShips> ships{};
    std::array<ShipFrame,MaxShips> outgoing{};
    std::array<ShipInput,MaxPlayers> requests{};
    unsigned fireSerial=0,eventSerial=0;
    double repeatFireUntil=0;
    unsigned fireOwner=MaxShips,fireGeneration=0,fireAuthority=0;
    TcpChat chat;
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
    bool Open(unsigned short bindPort,bool loopback){
        WSADATA data{};
        if(WSAStartup(MAKEWORD(2,2),&data))return false;
        socket=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(socket==INVALID_SOCKET){WSACleanup();return false;}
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
            SteamNetworkingMessages()->SendMessageToUser(user,&m,size,k_nSteamNetworkingSend_UnreliableNoNagle,1);
            return;
        }
#endif
        sendto(socket,reinterpret_cast<const char*>(&m),size,0,reinterpret_cast<const sockaddr*>(&to.ip),sizeof(to.ip));
    }
    void SendFleet(const Address& to,Message& m,unsigned player){
        const auto& fleet=fleets[player];
        for(unsigned page=0;page<2;++page){
            if(!((fleet.mask>>(page*PageSlots))&((1u<<PageSlots)-1)))continue;
            FleetPage packet{};
            packet.page=page;
            std::copy_n(fleet.vehicles.begin()+page*PageSlots,PageSlots,packet.vehicles.begin());
            m.kind=host?FleetSnapshot:FleetUpdate;
            m.slot=player;m.Set(packet);Send(to,m);
        }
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
        world.Forget(slot);
        rescue.Forget(slot);
        seats[slot]={};
        for(auto& seat:seats)if(ShipPlayer(seat.ship)==slot)seat={};
        peers[slot]={};
        requests[slot]={};
        fleets[slot]={};
        for(unsigned i=0;i<VehiclesPerPlayer;++i)ships[ShipId(slot,i)]={};
        for(auto& entry:ships)if(entry.current.ship.pilot==slot)entry.Assign(MaxPlayers);
    }
    void ResetClient(){
        peers={};ticket=0;clockSeq=pingSeq=0;lastServer=0;
        rescue={};
        seats={};
        input={};hatchAck=gravityAck=0;ships={};outgoing={};
        fleets={};
        fireOwner=MaxShips;
        nonce=RandomToken();
    }
    void SetSwitch(ShipSwitch& request,unsigned owner,bool value){
        if(owner>=MaxShips)return;
        request.owner=owner;
        request.generation=ShipPlayer(owner)==self?input.spawned[ShipSlot(owner)]:ships[owner].current.generation;
        request.value=value;
        ++request.serial;
    }
    void EmptyCabin(unsigned ship){
        for(auto& seat:seats)if(seat.ship==ship)seat={};
    }
    bool CanDepart(unsigned slot,const ShipState& ship)const{
        if(slot!=ShipPlayer(ship.owner) || ship.pilot!=slot || !FtlReady(ship))return false;
        for(const auto& seat:seats)if(seat.ship==ship.owner)return false;
        for(const auto& peer:peers)
            if(peer.pose.mode==Pose::Suit && peer.pose.walking==ship.owner+1)return false;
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
        for(const auto& peer:peers)if(peer.pose.prop.model>=0 && aboard(peer.pose.prop))return false;
        for(const auto& fleet:fleets)if(fleet.mask)
            for(const auto& v:fleet.vehicles)if(v.model>=0 && aboard(v))return false;
        return true;
    }
    void ApplySeat(unsigned slot,const Pose& player,const SeatClaim& request){
        auto& current=seats[slot];
        if(player.mode!=Pose::Suit || player.ragdoll || !player.walking ||
           player.walking!=current.ship+1)current={};
        if(request.serial==requests[slot].passenger.serial)return;
        if(request.ship==MaxShips){current={};return;}
        if(request.ship>=MaxShips || request.seat>=PassengerSeats::count ||
           player.mode!=Pose::Suit || player.ragdoll || player.walking!=request.ship+1)return;
        const auto& frame=ships[request.ship].current;
        const auto& ship=frame.ship;
        if(!frame.generation || request.generation!=frame.generation || !HasPassengerSeats(ship) ||
           !ship.health || player.body!=ship.body || player.system!=ship.system)return;
        // The crew pose follows the ship even when world-space packets
        // arrive a tick apart. Only require reach when entering the seat.
        const auto offset=player.crew-PassengerSeats::Pelvis(request.seat,ship.carrier!=0);
        if(glm::length(glm::vec2(offset.x,offset.z))>PassengerSeats::Reach(ship.carrier!=0)+.05f || std::abs(offset.y)>1.15f)return;
        const auto delta=player.position*Astronomy::metresPerAu-ship.position;
        if(glm::distance(delta,glm::dmat3(ship.axes)*glm::dvec3(player.crew))>
           4.+.75*glm::length(ship.velocity))return;
        for(const auto& entry:ships)if(entry.current.ship.pilot==slot)return;
        for(const auto& seat:seats)if(seat.ship==request.ship && seat.seat==request.seat)return;
        current=request;
    }
    void ApplyInput(unsigned slot,const Pose& player,const ShipInput& next){
        auto& prior=requests[slot];
        for(unsigned i=0;i<VehiclesPerPlayer;++i)
            if(prior.spawned[i]!=next.spawned[i]){
                EmptyCabin(ShipId(slot,i));
                ships[ShipId(slot,i)]={};
            }
        for(auto& entry:ships){
            const auto& frame=entry.current;
            if(frame.ship.pilot==slot && !(next.helm==MaxShips && next.handoff==frame.ship.owner) &&
               (frame.ship.owner!=next.helm || frame.generation!=next.helmGeneration))
                entry.Assign(MaxPlayers);
        }
        if(next.helm<MaxShips){
            auto& entry=ships[next.helm];
            const auto& frame=entry.current;
            if(frame.generation && frame.generation==next.helmGeneration &&
               frame.ship.pilot==MaxPlayers && frame.ship.health>0 && InReach(player,frame.ship,true)){
                entry.Assign(slot);
                seats[slot]={};
            }
        }
        ApplySeat(slot,player,next.passenger);
        auto apply=[&](const ShipSwitch& action,unsigned previous,bool helm){
            if(action.owner>=MaxShips || action.serial==previous || action.value>1)return;
            auto& frame=ships[action.owner].current;
            if(frame.generation && frame.generation==action.generation &&
               (frame.ship.pilot==slot || InReach(player,frame.ship,helm)))
                (helm?frame.ship.gravity:frame.ship.open)=action.value;
        };
        apply(next.hatch,prior.hatch.serial,false);
        apply(next.gravity,prior.gravity.serial,true);
        prior=next;
    }
    void DisableBroken(ShipRecord& entry){
        auto& ship=entry.current.ship;
        if(ship.health>.25f)return;
        ship.powered=0;ship.throttle=0;ship.thrust={};ship.assist=0;ship.stabilizing=0;
        if(!ship.health){
            EmptyCabin(ship.owner);
            if(ship.pilot!=MaxPlayers)entry.Assign(MaxPlayers);
        }
    }
    void ApplyFire(ShipRecord& shooter,unsigned slot,double now){
        const auto& frame=shooter.current;
        if(frame.fire<=shooter.lastFire)return;
        shooter.lastFire=frame.fire;
        const auto& ship=frame.ship;
        // Allow one network tick of jitter without borrowing time from
        // the next cooldown. Duplicate and stale requests stay consumed.
        if(!ship.fighter || !ship.powered || ship.health<=.25f || ship.pilot!=slot ||
           requests[slot].helm!=ship.owner || now+PoseInterval<shooter.readyAt)return;
        shooter.readyAt=std::max(now,shooter.readyAt)+PulseInterval;
        std::array<ShipState,MaxShips> objects{};
        for(unsigned i=0;i<MaxShips;++i)objects[i]=ships[i].current.ship;
        const auto pulse=TracePulse(ship,objects);
        shooter.event={pulse,++eventSerial};
        shooter.firedAt=now;
        if(pulse.target<MaxShips){
            auto& victim=ships[pulse.target];
            auto& health=victim.current.ship.health;
            health=std::max(0.f,health-PulseDamage);
            DisableBroken(victim);
        }
    }
    void ApplyShip(unsigned slot,const ShipFrame& update,unsigned seq,double now){
        const auto owner=update.ship.owner;
        const auto player=ShipPlayer(owner);
        if(!update.generation || !Valid(update.ship) || requests[player].spawned[ShipSlot(owner)]!=update.generation)return;
        auto& entry=ships[owner];
        const auto& frame=entry.current;
        auto accepted=update;
        if(!frame.generation){
            if(slot!=player)return;
            const auto& request=requests[player];
            accepted.ship.pilot=(request.helm==owner && request.helmGeneration==update.generation &&
                                 update.ship.pilot==player && update.ship.health>0)?player:MaxPlayers;
            accepted.authority=1;
        }else{
            // A packet already in flight before a seat changed hands must
            // never rewind the ship, even after the old pilot retakes it.
            const auto& ship=frame.ship;
            if(frame.generation!=update.generation || frame.authority!=update.authority ||
               seq<=entry.seq || slot!=(ship.pilot==MaxPlayers?player:ship.pilot))return;
            const bool enteringPassage=update.ftlOrigin==-1 && ship.body!=127 &&
                ship.system==update.ship.system && InPassage(update.ship);
            const bool transit=update.ftlOrigin==-1 && update.ship.body==127 &&
                ((ship.system==-2 && update.ship.system==0) || (ship.system==0 && update.ship.system==-2));
            if(!enteringPassage && !transit && (update.ship.body!=ship.body || update.ship.system!=ship.system)){
                const auto& to=update.ship;
                const auto& pilot=requests[slot];
                if((to.system==ship.system && to.body!=127) || update.ftlOrigin!=ship.system ||
                   pilot.helm!=owner || pilot.helmGeneration!=frame.generation ||
                   to.pilot!=slot || to.variant!=ship.variant || to.carrier!=ship.carrier ||
                   !FtlReady(to,true) || to.assist || !to.stabilizing || to.landingMode ||
                   to.throttle || to.velocity!=glm::dvec3(0) || to.fuel>ship.fuel ||
                   !CanDepart(slot,ship) || !FtlDestination(to.system,to.body))return;
            }
            accepted.ship.pilot=ship.pilot;
            accepted.ship.open=ship.open;
            accepted.ship.gravity=ship.gravity;
            // Combat damage belongs to this hull generation. A pilot's
            // in-flight motion packet cannot undo a hit or swap the hull.
            accepted.ship.fighter=ship.fighter;
            accepted.ship.carrier=ship.carrier;
            accepted.ship.variant=ship.variant;
            // The manifest follows the hull, including the final pilot
            // handoff packet. An owner simulating a parked ship cannot
            // erase a guest's load or manufacture additional ore. Reject
            // the entire cargo change if it rewinds any one component.
            if(ship.pilot!=slot || ship.variant!=update.ship.variant || !ship.health ||
               update.ship.minerals[0]<ship.minerals[0] ||
               update.ship.minerals[1]<ship.minerals[1] ||
               update.ship.minerals[2]<ship.minerals[2])
                accepted.ship.minerals=ship.minerals;
            if(!ship.carrier)accepted.ship.cargoOpen=0;
            accepted.ship.health=std::min(ship.health,accepted.ship.health);
        }
        accepted.ftlOrigin=-1;
        entry.Update(accepted,seq,now);
        if(accepted.ship.pilot<MaxPlayers)seats[accepted.ship.pilot]={};
        DisableBroken(entry);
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
            const auto limit=m.kind==ShipUpdate || m.kind==ShipSnapshot?MaxShips:MaxPlayers;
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
                    }
                    Message ack{};ack.kind=Challenge;ack.nonce=m.nonce;ack.ticket=peer.ticket;ack.recipient=slot;
                    Send(from,ack);
                    continue;
                }
                if(slot==MaxPlayers)continue;
                auto& p=peers[slot];
                if(p.ticket!=m.ticket || p.nonce!=m.nonce)continue;
                if(m.kind==Goodbye){Forget(slot);continue;}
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
                    const auto update=m.Get<PlayerUpdate>();
                    if(!Valid(update.pose))continue;
                    unsigned surfaces=update.surfaces;
                    for(unsigned i=0;i<VehiclesPerPlayer;++i)
                        if(update.input.spawned[i])surfaces&=~(1u<<i);
                    fleets[slot].Presence(surfaces);
                    p.Receive(update.pose,m.seq,now);
                    rescue.commands[slot]=update.carry;
                    ApplyInput(slot,p.pose,update.input);
                }
                if(m.kind==FleetUpdate && p.seq && m.slot==slot && m.seq>=p.seq && now-p.last<.6)
                    fleets[slot].Receive(m.Get<FleetPage>(),m.seq,now);
                if(m.kind==ShipUpdate && p.seq && now-p.last<.6)
                    ApplyShip(slot,m.Get<ShipFrame>(),m.seq,now);
            }else{
                if(!(from==server) || m.nonce!=nonce || !m.ticket || !m.recipient || m.recipient>=MaxPlayers)continue;
                if(m.kind==Challenge && !ticket){ticket=m.ticket;self=m.recipient;lastServer=now;lastSend=0;continue;}
                if(m.ticket!=ticket || m.recipient!=self)continue;
                if(m.kind==Goodbye){ResetClient();continue;}
                if(m.kind==PingProbe){
                    if(m.seq<=pingSeq)continue;
                    const auto report=m.Get<PingReport>();
                    if(!report.challenge)continue;
                    pingSeq=m.seq;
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
                if(m.kind==FleetSnapshot){
                    if(m.slot!=self && m.seq>=peers[m.slot].seq)
                        fleets[m.slot].Receive(m.Get<FleetPage>(),m.seq,now);
                    continue;
                }
                if(m.kind==ShipSnapshot){
                    auto& entry=ships[m.slot];
                    const auto packet=m.Get<ShipBroadcast>();
                    const auto& frame=packet.frame;
                    if(m.seq<=entry.seq || frame.ship.owner!=m.slot || !frame.generation ||
                       (ShipPlayer(m.slot)==self && frame.generation!=input.spawned[ShipSlot(m.slot)]) ||
                       !Valid(frame.ship))continue;
                    entry.Update(frame,m.seq,now);
                    auto& pending=outgoing[m.slot];
                    if(pending.ftlOrigin!=-1 && (frame.ship.system!=pending.ftlOrigin ||
                       (frame.ship.system==pending.ship.system && frame.ship.body==pending.ship.body) ||
                       frame.authority!=pending.authority || frame.generation!=pending.generation))
                        pending={};
                    const auto& event=packet.event;
                    const auto& pulse=event.pulse;
                    if(event.id && event.id!=entry.event.id && pulse.owner==m.slot &&
                       pulse.target<=MaxShips && pulse.age>=0 && pulse.age<PulseLifetime &&
                       ValidTransform(pulse.start,pulse.axes) &&
                       glm::distance(pulse.start,pulse.end)<=PulseRange+.01){
                        entry.event=event;
                        entry.firedAt=now-pulse.age;
                    }
                    if(m.slot==input.hatch.owner)hatchAck=packet.hatchAck;
                    if(m.slot==input.gravity.owner)gravityAck=packet.gravityAck;
                    continue;
                }
                if(m.kind!=Snapshot || m.slot==self || m.seq<=peers[m.slot].seq ||
                   !(std::abs(m.seconds)<1.e15) || m.rate< -1 || m.rate>WorldClock::soloLimit)continue;
                const auto snapshot=m.Get<PlayerSnapshot>();
                if(!Valid(snapshot.pose) || !Valid(snapshot.links))continue;
                if(m.seq>clockSeq){
                    epoch=m.seconds;rate=m.rate;clockSeq=m.seq;lastServer=now;
                    rescue.links=snapshot.links;
                    seats=snapshot.seats;
                    for(unsigned i=0;i<MaxPlayers;++i){
                        if(i==self || peers[i].occupant==snapshot.occupants[i])continue;
                        // A slot may be reused before even one empty snapshot
                        // reaches us. Do not interpolate from its old occupant.
                        peers[i]={};
                        peers[i].occupant=snapshot.occupants[i];
                        peers[i].seq=m.seq-1;
                        rescue.offers[i]=0;
                        fleets[i]={};
                    }
                    // A repeated presence mask removes dismissed ships even
                    // when the first snapshot after dismissal was lost.
                    for(unsigned i=0;i<MaxShips;++i)if(ships[i].seq<m.seq &&
                            !(snapshot.ships[ShipPlayer(i)]&(1u<<ShipSlot(i)))){
                        ships[i]={};
                        ships[i].seq=m.seq;
                    }
                }
                if(peers[m.slot].occupant!=snapshot.occupants[m.slot])continue;
                peers[m.slot].Receive(snapshot.pose,m.seq,now);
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
    // A port assigned by the UDP stack can already be occupied on TCP.
    // Only retry when the caller explicitly asked for an ephemeral port.
    for(int attempt=0;attempt<(port?1:16);++attempt){
        auto next=std::make_unique<State>();
        if(!next->Open(port,loopback))return false;
        if(!next->chat.Listen(next->port,loopback))continue;
        next->host=true;next->dedicated=dedicated;next->loopbackOnly=loopback;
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
    state.swap(replacement.state);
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
bool Session::ChatReady()const{return state && state->chat.Ready();}
bool Session::SendChat(const std::string& text){return state && state->chat.Send(text);}
std::string Session::PlayerName(unsigned slot)const{
    return state?state->chat.Label(slot):std::string{};
}
bool Session::SubmitChat(const std::string& text,unsigned& teleportPlayer){
    teleportPlayer=0;
    if(!ChatReady())return false;
    const auto start=text.find_first_not_of(' ');
    if(start==std::string::npos)return true;
    if(text[start]!='/')return SendChat(text);
    if(text.compare(start,2,"//")==0)return SendChat(text.substr(start+1));

    // Never interpret frames from the network as commands, even on a host.
    std::istringstream input(text.substr(start));
    std::string command,arg;
    input>>command;
    for(char& c:command)if(c>='A' && c<='Z')c=char(c-'A'+'a');
    std::getline(input>>std::ws,arg);
    arg.erase(arg.find_last_not_of(' ')+1);
    auto& chat=state->chat;
    if(command=="/help"){
        chat.AppendLocal("/name Nova   /players   /tp Nova or /tp 2");
        chat.AppendLocal("Use // to send a message starting with a slash.");
    }else if(command=="/name"){
        if(arg.empty())chat.AppendLocal("Use /name Nova to change your name for this session.");
        else return chat.RequestName(arg);
    }else if(command=="/players"){
        auto entry=[&](unsigned id){return "["+std::to_string(id+1)+"] "+PlayerName(id);};
        std::string list=entry(state->self)+" (you)";
        for(const auto& peer:Visitors())list+="   "+entry(peer.id);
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
        if(arg=="--host")return Host(port);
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
    // A listen host has no incoming avatar packet for its own passenger.
    if(s.host && !s.dedicated)s.peers[0].pose=local;
    s.Poll(now);
    for(unsigned i=0;i<MaxPlayers;++i){
        auto& p=s.peers[i];
        if(p.last && now-p.last>(p.seq?6.:2.)){
            if(s.host)s.Forget(i);else {p={};s.fleets[i]={};}
        }
        if(i!=s.self && s.fleets[i].mask)s.fleets[i].Sample(now);
    }
    if(s.host){
        s.rescue.Update(local,s.peers,now);
        if(Connected())WorldClock::RequireRunning(rate,playing);
    }else{
        if(s.ticket && now-s.lastServer>6)s.ResetClient();
        if(now-s.lastServer>.6)s.rescue.links={};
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
        if(s.host)s.chat.HostTick(now,s.peers);
        else s.chat.ClientTick(now,s.server.ip,s.clockSeq?s.ticket:0,s.self);
    }
    s.SyncWildlife(seconds,now);
    if(now-s.lastSend<(!s.host && !s.ticket?.5:PoseInterval))return;
    s.lastSend=now;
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
        m.Set(PlayerUpdate{local,s.input,s.rescue.commands[s.self],s.fleets[s.self].mask});
        s.Send(s.server,m);
        if(s.ticket)s.SendFleet(s.server,m,s.self);
        if(s.ticket)for(auto& update:s.outgoing)if(update.generation){
            m.kind=ShipUpdate;m.slot=update.ship.owner;m.Set(update);
            s.Send(s.server,m);
            if(m.slot!=s.input.handoff && update.ftlOrigin==-1)update={};
        }
        return;
    }
    if(!s.dedicated){
        s.ApplyInput(0,local,s.input);
        s.hatchAck=s.input.hatch.serial;
        s.gravityAck=s.input.gravity.serial;
        for(auto& update:s.outgoing)if(update.generation){
            s.ApplyShip(0,update,m.seq,now);
            update={};
        }
    }
    ShipMask mask{};
    // Slot zero always sends the clock, including on a headless server.
    std::array<unsigned,MaxPlayers> occupants{s.dedicated?2u:1u};
    for(unsigned i=1;i<MaxPlayers;++i)if(s.peers[i].seq)occupants[i]=s.peers[i].occupant;
    for(unsigned j=0;j<MaxShips;++j)if(s.ships[j].current.generation)
        mask[ShipPlayer(j)]|=1u<<ShipSlot(j);
    m.seconds=seconds;m.rate=rate;
    for(unsigned i=1;i<MaxPlayers;++i){
        auto& dst=s.peers[i];
        if(!dst.seq)continue;
        m.ticket=dst.ticket;m.nonce=dst.nonce;m.recipient=i;
        if(dst.ping.Due(now)){
            PingReport report{RandomToken(),occupants,{}};
            for(unsigned j=1;j<MaxPlayers;++j)report.ms[j]=s.peers[j].ping.Reading(now);
            m.kind=PingProbe;m.slot=0;m.Set(report);
            dst.ping.pending=report.challenge;
            dst.ping.sent=Now();
            s.Send(dst.address,m);
        }
        for(unsigned j=0;j<MaxPlayers;++j){
            if(j==i || !occupants[j])continue;
            m.kind=Snapshot;m.slot=j;
            auto pose=j?s.peers[j].pose:local;
            const bool missing=j && now-s.peers[j].last>.5;
            if(missing)pose.mode=Pose::Hidden;
            m.Set(PlayerSnapshot{pose,mask,s.rescue.offers[j],s.rescue.links,missing?0u:s.fleets[j].mask,occupants,s.seats});
            s.Send(dst.address,m);
            if(!missing)s.SendFleet(dst.address,m,j);
        }
        m.kind=ShipSnapshot;
        for(unsigned j=0;j<MaxShips;++j)if(s.ships[j].current.generation){
            m.slot=j;
            m.Set(ShipBroadcast{s.ships[j].current,s.requests[i].hatch.serial,s.requests[i].gravity.serial,
                                s.ships[j].Recent(now)});
            s.Send(dst.address,m);
        }
    }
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
void Session::PublishVehicles(const SurfaceFleet& vehicles){
    const auto self=Self();
    if(self>=MaxPlayers)return;
    auto& record=state->fleets[self];
    record.mask=0;
    for(unsigned i=0;i<VehiclesPerPlayer;++i){
        if(vehicles[i].model>=0 && !state->input.spawned[i] && Valid(vehicles[i])){
            record.mask|=1u<<i;
            record.vehicles[i]=vehicles[i];
        }else record.vehicles[i]={};
    }
}
const SurfaceFleet& Session::Vehicles(unsigned player)const{
    static const SurfaceFleet empty{};
    if(Self()>=MaxPlayers || player>=MaxPlayers)return empty;
    if(player==state->self)return state->fleets[player].vehicles;
    const auto& peer=state->peers[player];
    if(!peer.seq || Now()-peer.last>.6)return empty;
    return state->fleets[player].sample;
}
unsigned Session::ShipGeneration(unsigned owner)const{
    if(Self()>=MaxPlayers || owner>=MaxShips)return 0;
    return ShipPlayer(owner)==state->self?state->input.spawned[ShipSlot(owner)]:state->ships[owner].current.generation;
}
void Session::SetFtlBodyCheck(bool (*check)(int,int)){
    generatedBodyCheck=check;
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
           prior.variant==ship.variant && prior.carrier==ship.carrier && s.CanDepart(self,prior);
}
std::vector<ShipState> Session::Ships()const{
    std::vector<ShipState> result;
    if(Self()>=MaxPlayers)return result;
    const auto& s=*state;
    const double now=Now();
    for(const auto& entry:s.ships)if(entry.current.generation){
        auto sample=entry.Sample(s.self,now);
        auto pending=[&](const ShipSwitch& request,unsigned ack){
            return request.owner==sample.owner && request.generation==entry.current.generation &&
                request.serial!=ack;
        };
        if(pending(s.input.hatch,s.hatchAck))sample.open=s.input.hatch.value;
        if(pending(s.input.gravity,s.gravityAck))sample.gravity=s.input.gravity.value;
        result.push_back(sample);
    }
    return result;
}
void Session::PublishShip(const ShipState& ship){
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
    // datagrams. Resume ordinary motion when the host echoes the new system.
    if(update.ftlOrigin!=-1 && update.ship.system==ship.system && update.ship.body==ship.body &&
       ship.pilot==self && s.input.helm==ship.owner)return;
    update={ship,player==self?generation:current.generation,current.authority};
    if(current.generation && current.ship.body!=127 && player==self && ship.pilot==self &&
       (current.ship.system!=ship.system || ship.body==127) &&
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
    if(!update.generation || update.ship.pilot!=self || !update.ship.fighter ||
       !update.ship.powered || update.ship.health<=.25f || s.input.helm!=owner)return;
    update.fire=++s.fireSerial;
    s.fireOwner=owner;s.fireGeneration=update.generation;s.fireAuthority=update.authority;
    s.repeatFireUntil=Now()+PulseLifetime;
}
std::vector<Pulse> Session::Pulses()const{
    std::vector<Pulse> result;
    if(Self()>=MaxPlayers)return result;
    const double now=Now();
    for(const auto& entry:state->ships){
        const auto event=entry.Recent(now);
        if(event.id)result.push_back(event.pulse);
    }
    return result;
}
void Session::DismissShip(unsigned owner){
    const unsigned self=Self();
    if(self>=MaxPlayers || ShipPlayer(owner)!=self)return;
    auto& s=*state;
    if(s.input.helm==owner)RequestPilot(MaxShips);
    s.EmptyCabin(owner);
    s.input.spawned[ShipSlot(owner)]=0;
    s.ships[owner]={};
    s.outgoing[owner]={};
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
    if(Self()>=MaxPlayers || ship>MaxShips || seat>=PassengerSeats::count)return;
    auto& request=state->input.passenger;
    ++request.serial;
    request.generation=ShipGeneration(ship);
    request.ship=std::uint8_t(ship);
    request.seat=std::uint8_t(seat);
}
unsigned Session::SeatedShip(unsigned player)const{
    if(Self()>=MaxPlayers || player>=MaxPlayers)return MaxShips;
    const auto& seat=state->seats[player];
    if(seat.ship>=MaxShips || seat.seat>=PassengerSeats::count || !seat.generation)return MaxShips;
    const auto& current=state->ships[seat.ship].current;
    if(seat.generation!=current.generation || !current.ship.health || !HasPassengerSeats(current.ship) ||
       current.ship.pilot==player)return MaxShips;
    return seat.ship;
}
int Session::SeatOf(unsigned player)const{
    return SeatedShip(player)<MaxShips?int(state->seats[player].seat):-1;
}
void Session::SetHatch(unsigned owner,bool open){
    if(Self()<MaxPlayers)state->SetSwitch(state->input.hatch,owner,open);
}
void Session::SetGravity(unsigned owner,bool enabled){
    if(Self()<MaxPlayers)state->SetSwitch(state->input.gravity,owner,enabled);
}
std::vector<Visitor> Session::Visitors()const{
    std::vector<Visitor> result;
    if(!state)return result;
    const auto& s=*state;double now=Now();
    for(unsigned i=0;i<MaxPlayers;++i){
        const auto& p=s.peers[i];
        if(!p.seq || p.pose.mode==Pose::Hidden || now-p.last>.6)continue;
        Pose sample=p.pose;
        double t=std::clamp((now-p.last)/PoseInterval,0.,1.);
        sample.position=glm::mix(p.previous.position,p.pose.position,t);
        sample.axes=glm::mat3_cast(glm::slerp(glm::quat_cast(p.previous.axes),glm::quat_cast(p.pose.axes),float(t)));
        Interpolate(sample.prop,p.previous.prop,t);
        if(sample.mode==Pose::Ship)
            sample.hatch=glm::mix(p.previous.hatch,p.pose.hatch,float(t));
        if(sample.walking && sample.walking==p.previous.walking)
            sample.crew=glm::mix(p.previous.crew,p.pose.crew,float(t));
        if(sample.mode==Pose::Suit || (sample.mode==Pose::Ship && sample.walking && p.previous.walking))
            for(size_t j=0;j<sample.bones.size();++j)
            sample.bones[j]=p.previous.bones[j]*(1-float(t))+p.pose.bones[j]*float(t);
        result.push_back({i,sample});
    }
    return result;
}
void Session::WaitForActivity(){
    if(state && state->host && state->dedicated)state->Wait();
}
int Session::Server(int argc,char** argv){
    Session server;unsigned short port;
    if(!Port(argc,argv,port) || !server.Host(port,true)){
        std::cerr<<"Cannot start UDP and TCP server. Check the port number and availability.\n";return 1;
    }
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
            console.Refresh(GetStdHandle(STD_OUTPUT_HANDLE),server);
            nextConsole=now+.25;
        }
        server.WaitForActivity();
    }
}
int Session::Check(){
    {
        Latency sample;
        sample.sent=2.;sample.pending=42;
        sample.Echo(41,2.012);
        if(sample.Reading(2.012)!=-1)return 144;
        sample.Echo(42,2.037);
        sample.Echo(42,2.112);
        if(sample.Reading(2.12)!=37 || sample.Reading(6.1)!=-1)return 145;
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
        if(arrival.system!=hull.system || arrival.position!=hull.position || InPassage(arrival))return 163;
    }
    {
        auto pose=burn;
        ShipState miner{};
        miner.owner=ShipId(MaxPlayers-1,VehiclesPerPlayer-1);
        miner.body=2;miner.position.y=6400000;
        for(unsigned i=0;i<=4;++i){
            miner.variant=pose.variant=i;
            miner.minerals={0,0,MineralCapacity(i)};
            if(!Valid(miner) || !Valid(pose))return 119;
            ++miner.minerals[0];
            if(Valid(miner))return 120;
        }
        miner.minerals={~0u,2,0};
        if(Valid(miner))return 121;
        miner.minerals={};miner.variant=pose.variant=5;
        if(Valid(miner) || Valid(pose))return 122;
        miner.variant=pose.variant=1;
        miner.carrier=pose.carrier=1;
        if(Valid(miner) || Valid(pose))return 123;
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
            ship.system=system;ship.body=body;
            s.ApplyShip(ship.pilot,{ship,1,1,0,-2},2,2.);
            return record.current.ship.system==system;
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
        invalid.velocity.x=10;
        if(tryJump(invalid) || tryJump(source,0,3) || tryJump(source,9,0) ||
           tryJump(source,47,40) || FtlDestination(-2,20) || FtlDestination(-2,5))return 153;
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
        if(target.health!=1-PulseDamage || !s.ships[1].Recent(1.05).id || s.ships[1].Recent(1.5).id)return 75;
        for(unsigned i=1;i<=7;++i){
            s.ApplyShip(1,{fighter,1,1,3+i},7+i,2.+i*.25);
            if(i==5 && (target.health!=.25f || target.powered))return 76;
        }
        if(target.health || target.pilot!=MaxPlayers)return 77;
        s.ApplyShip(2,{victim,1,2},16,5.);
        if(target.health || target.powered)return 78;
        std::cout<<"Fighter game: host authority, cadence, repeated inputs, damage and hull loss passed\n";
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
        pa.candela=400;pb.candela=1600;pb.adaptiveLamp=1;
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
           !a.Visitors().back().pose.adaptiveLamp || b.Visitors().back().pose.candela!=400)return 3;
        pa.candela=pb.candela=0;
        if(a.Visitors().back().pose.inventory.Item(4)!=PickupMesh::first)return 80;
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
        pa.mode=Pose::Ship;pa.body=2;pa.throttle=.75f;pa.hatch=1;
        pa.SetShipThrust({0,1,0});
        pa.walking=1;pa.crew={0,.1f,1};pa.bones.fill(glm::mat4(1));
        for(int i=0;i<32;++i)tick();
        auto ships=[](const Session& s){
            int count=0;
            for(const auto& v:s.Visitors())if(v.pose.mode==Pose::Ship && v.pose.throttle==.75f &&
                v.pose.hatch==1 && v.pose.walking && v.pose.crew.z==1 && v.pose.ShipThrust().y>.999f)++count;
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
        if(a.Self()!=slot || slot==b.Self() || host.Self()!=0 || !host.Ships().empty())return 51;
        ShipState hull{};
        hull.owner=hull.pilot=slot;
        hull.body=2;hull.powered=1;hull.position={0,6400000,0};hull.velocity={105,0,0};
        auto crew=[&](Pose& person,float z){
            person.mode=Pose::Suit;person.system=hull.system;person.body=hull.body;
            person.bones.fill(glm::mat4(1));
            person.walking=std::uint8_t(slot+1);person.crew={0,0,z};
            person.position=(hull.position+glm::dvec3(person.crew))/Astronomy::metresPerAu;
        };
        crew(pa,1.75f);pa.mode=Pose::Camera;
        crew(pb,1.75f);
        SurfaceFleet fleet{};
        fleet[19].model=5;fleet[19].body=2;fleet[19].driver=b.Self();fleet[19].health=.7f;
        a.PublishVehicles(fleet);
        pa.prop.model=7;pa.prop.body=2;pa.prop.velocity.z=3;
        pb.controls={std::uint8_t(slot),37,19};
        a.PublishShip(hull);settle();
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
        pb.mode=Pose::Camera;settle();
        if(!a.CanStartFtl(hull) || b.CanStartFtl(hull))return 156;
        auto arrival=hull;
        arrival.system=0;arrival.body=1;arrival.velocity={};arrival.stabilizing=1;
        a.PublishShip(arrival);
        auto moving=arrival;moving.velocity.x=3;
        a.PublishShip(moving); // Physics resumed before the next network tick.
        settle();
        if(!helm(slot) || !a.CanStartFtl(arrival) || b.Ships()[0].system!=0 ||
           host.Ships()[0].body!=1 || host.Ships()[0].velocity.x!=0)return 157;
        arrival.system=-2;arrival.body=2;
        a.PublishShip(arrival);settle();
        if(!a.CanStartFtl(hull) || b.Ships()[0].system!=-2)return 158;
        crew(pb,1.75f);
        std::cout<<"Owner FTL round trip, pilot retention, passenger and cargo interlocks passed\n";
        const auto stale=host.state->ships[slot].current;
        b.RequestPilot(slot);b.SetGravity(slot,false);settle();
        if(!helm(slot) || a.Ships()[0].gravity)return 54;
        pb.position.x+=5000./Astronomy::metresPerAu;
        crew(pa,-4);a.RequestPilot(MaxShips);settle();
        if(!helm(MaxPlayers))return 55;
        b.SetHatch(slot,true);b.SetGravity(slot,true);settle();
        if(host.Ships()[0].open || b.Ships()[0].open || host.Ships()[0].gravity)return 56;
        crew(pb,-4);b.SetHatch(slot,true);settle();
        if(!a.Ships()[0].open || !host.Ships()[0].open)return 57;
        a.SetHatch(slot,false);settle();
        if(b.Ships()[0].open || host.Ships()[0].open)return 58;
        crew(pb,1.75f);settle();
        if(!helm(b.Self()))return 59;
        pb.mode=Pose::Camera;
        hull.pilot=b.Self();hull.position.x+=20;hull.fuel=12700;hull.wear=.4f;
        b.SetGravity(slot,true);b.PublishShip(hull);settle();
        if(!helm(b.Self()) || a.Ships()[0].position.x!=20 || host.Ships()[0].fuel!=12700 ||
            a.Ships()[0].wear!=.4f || !a.Ships()[0].gravity)return 60;
        crew(pa,-4);a.SetHatch(slot,true);settle();
        if(!b.Ships()[0].open)return 61;
        hull.position.x=22;
        crew(pb,1.75f);b.PublishShip(hull);b.RequestPilot(MaxShips);settle();
        host.state->ApplyShip(slot,stale,99999,Now());
        if(!helm(MaxPlayers) || host.Ships()[0].position.x!=22)return 62;
        hull.health=0;
        a.PublishShip(hull);settle();b.RequestPilot(slot);settle();
        if(!helm(MaxPlayers) || b.Ships()[0].health!=0)return 63;
        a.DismissShip(slot);settle();
        if(!host.Ships().empty() || !b.Ships().empty())return 64;
        hull.health=1;hull.pilot=MaxPlayers;
        a.PublishShip(hull);settle();
        if(!helm(MaxPlayers))return 65; // Stale claim cannot apply to a replacement.
        std::cout<<"Shared ships: exclusive helm, hatch access, takeover, damage and replicated props passed\n";
        Session late;
        if(!late.Join("127.0.0.1",port))return 32;
        for(int i=0;i<150 && late.PlayerName(slot)!=name;++i){
            late.Tick(pb,two,clientRate,clientPlay);
            tick();
        }
        if(late.PlayerName(slot)!=name)return 33;
        const auto lateTick=[&]{late.Tick(pb,two,clientRate,clientPlay);tick();};
        for(int i=0;i<80 && late.Ships().empty();++i)lateTick();
        if(late.Ships().size()!=1 || late.Ships()[0].position.x!=22)return 66;
        late.RequestPilot(slot);
        for(int i=0;i<80 && !helm(late.Self());++i)lateTick();
        if(!helm(late.Self()))return 67;
        late.Leave();settle();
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

        // Both classes share one per-player slot budget. Use both surface
        // pages, swap them for twenty hulls, and take a high-index seat.
        fleet.fill(fleet.back());
        a.PublishVehicles(fleet);settle();
        if(b.Vehicles(slot).front().model!=-1 || b.Ships().size()!=1)return 83;
        a.DismissShip(slot);a.PublishVehicles(fleet);a.PublishShip(hull);settle();
        if(!b.Ships().empty())return 84;
        for(auto* viewer:{&host,&a,&b})for(const auto& vehicle:viewer->Vehicles(slot))
            if(vehicle.model!=5 || vehicle.driver!=b.Self())return 85;
        a.PublishVehicles({});
        for(unsigned i=0;i<VehiclesPerPlayer;++i){
            hull.owner=ShipId(slot,i);
            hull.position.x=200.+30.*i;
            a.PublishShip(hull);
        }
        settle();
        const auto last=hull.owner;
        const auto oldGeneration=b.ShipGeneration(last);
        if(!oldGeneration || oldGeneration!=a.ShipGeneration(last) || ShipId(slot,20)!=MaxShips)return 86;
        for(auto* viewer:{&host,&a,&b}){
            if(viewer->Ships().size()!=VehiclesPerPlayer || viewer->Vehicles(slot).back().model!=-1)return 87;
        }
        crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
        b.RequestPilot(last);settle();
        if(a.Ships().back().pilot!=b.Self())return 88;
        a.DismissShip(last);a.PublishShip(hull);settle();
        if(b.ShipGeneration(last)==oldGeneration || b.Ships().back().pilot!=MaxPlayers)return 89;
        a.DismissShip(ShipId(slot,10));fleet={};fleet[10].model=3;fleet[10].body=2;
        a.PublishVehicles(fleet);settle();
        if(b.Ships().size()!=19 || b.ShipGeneration(ShipId(slot,10)) || b.Vehicles(slot)[10].model!=3)return 90;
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
        approach(pb,2);b.RequestSeat(last,2);settle();
        if(!chairs(-1,-1) || !b.Ships().back().carrier || !b.Ships().back().cargoOpen)return 116;
        pb.crew=PassengerSeats::Pelvis(2,true);
        pb.position=(hull.position+glm::dvec3(pb.crew))/Astronomy::metresPerAu;
        b.RequestSeat(last,2);settle();
        if(!chairs(-1,2))return 126;
        b.RequestSeat(MaxShips,0);settle();
        approach(pb,2);
        hull.carrier=0;hull.cargoOpen=0;
        a.PublishShip(hull);settle();
        if(!b.Ships().back().carrier || b.Ships().back().cargoOpen)return 117;
        a.DismissShip(last);hull.fighter=1;a.PublishShip(hull);settle();
        b.RequestSeat(last,2);settle();
        if(!chairs(-1,-1) || !b.Ships().back().fighter)return 118;
        std::cout<<"Exclusive Explorer cabin seats, moving passengers, pilot transfer and cargo door passed\n";

        // Keep all other slots active while replacing just the last hull.
        hull.fighter=0;
        for(unsigned variant=1;variant<=4;++variant){
            a.DismissShip(last);
            hull.variant=variant;
            a.PublishShip(hull);settle();
            approach(pb,2);b.RequestSeat(last,2);settle();
            if(!chairs(-1,-1) || b.Ships().back().variant!=variant)return 124;
        }
        crew(pb,1.75f);pb.walking=std::uint8_t(last+1);
        b.RequestPilot(last);settle();
        auto miner=b.Ships().back();
        if(miner.pilot!=b.Self())return 125;
        miner.minerals={2500,1000,8000};
        b.PublishShip(miner);settle();
        if(a.Ships().back().minerals!=miner.minerals)return 126;
        auto staleCargo=miner;
        staleCargo.minerals={500,2000,8000};
        b.PublishShip(staleCargo);settle();
        if(a.Ships().back().minerals!=miner.minerals)return 127;
        miner.minerals[1]+=500;
        b.PublishShip(miner);b.RequestPilot(MaxShips);settle();
        hull.variant=3; // Neither owner drift nor a stale model may reset the load.
        a.PublishShip(hull);settle();
        for(auto* viewer:{&host,&a,&b}){
            const auto cargo=viewer->Ships().back();
            if(cargo.variant!=4 || cargo.pilot!=MaxPlayers || cargo.minerals!=miner.minerals)return 128;
        }
        std::cout<<"Luxury and mining variants, ore capacity and pilot handoff passed\n";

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
        a.Leave();host.Tick(ph,server,rate,play);
        for(int i=0;i<80 && b.PlayerName(slot)==name;++i)tick();
        if(host.Visitors().size()!=1 || b.PlayerName(slot)==name || host.PlayerName(slot)==name)return 4;
        for(int i=0;i<80 && !b.Ships().empty();++i)tick();
        if(!host.Ships().empty() || !b.Ships().empty())return 69;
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
