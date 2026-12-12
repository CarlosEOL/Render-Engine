#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <winhttp.h>
#include <natupnp.h>
#include <wrl/client.h>
#include "Multiplayer.h"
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
// One self-contained datagram fits the IPv6 minimum MTU. The protocol is
// specific to little-endian x64 clients with unaligned GLM vector types.
enum Kind : unsigned { Hello=1,Challenge,Update,Snapshot,Goodbye,Observe,AnimalSnapshot };
struct Message {
    unsigned magic=0x334c5052,kind=Hello;
    Token nonce=0,ticket=0;
    unsigned seq=0,slot=0;
    double seconds=0;
    int rate=-1;
    unsigned recipient=0;
    std::array<unsigned char,sizeof(Pose)> payload{};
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
            case Update:case Snapshot:return sizeof(Message);
            case Observe:return offsetof(Message,payload)+sizeof(Wildlife::Interests);
            case AnimalSnapshot:return offsetof(Message,payload)+sizeof(Wildlife::Snapshot);
            case Hello:case Challenge:case Goodbye:return offsetof(Message,payload);
            default:return 0;
        }
    }
};
static_assert(sizeof(Message)==928 && std::is_trivially_copyable_v<Message>);
bool Valid(const Pose& p){
    if(p.mode<Pose::Hidden || p.mode>Pose::Ship || p.body< -1 || p.body>=128)return false;
    if(p.adaptiveLamp>1 || p.candela>25600)return false;
    if(p.mode==Pose::Ship && (p.body<0 || !(p.throttle>=0 && p.throttle<=1) ||
        !(p.hatch>=0 && p.hatch<=1) || !(std::abs(p.rampFoot)<10) ||
        !(glm::length(p.crew)<100000) || (p.walking!=0 && p.walking!=1) ||
        !(std::abs(glm::length(p.radial)-1.f)<.01f)))return false;
    for(int i=0;i<3;++i){
        if(!(std::abs(p.position[i])<=1.e20))return false;
        for(int j=0;j<=i;++j)
            if(!(std::abs(glm::dot(p.axes[i],p.axes[j])-(i==j?1.f:0.f))<.01f))return false;
    }
    if(!(glm::determinant(p.axes)>.98f))return false;
    if(p.mode==Pose::Suit || (p.mode==Pose::Ship && p.walking))for(const auto& bone:p.bones){
        for(int i=0;i<4;++i)for(int j=0;j<4;++j)
            if(!(std::abs(bone[i][j])<6.f))return false;
        if(std::abs(bone[3].w-1.f)>.001f || bone[0].w || bone[1].w || bone[2].w)return false;
    }
    return true;
}
struct Peer {
    Address address{};
    Token nonce=0,ticket=0;
    double last=0;
    unsigned seq=0;
    Pose previous{},pose{};
    void Receive(const Message& msg,double now){
        previous=pose;pose=msg.Get<Pose>();
        if(previous.mode!=pose.mode || previous.system!=pose.system || previous.body!=pose.body ||
           glm::length(previous.position-pose.position)>1.e-8)previous=pose;
        last=now;seq=msg.seq;
    }
};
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
    unsigned self=0,sequence=0,clockSeq=0;
    double lastSend=0,lastServer=0,epoch=0;
    int rate=-1;
    std::array<Peer,MaxPlayers> peers{};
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
        for(int count=0;count<96;++count){
            Address from{};Message m{};
            int n=Read(from,m);
            if(n<0)break;
            if(m.magic!=Message{}.magic || !m.nonce || m.slot>=MaxPlayers ||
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
                    }
                    Message ack{};ack.kind=Challenge;ack.nonce=m.nonce;ack.ticket=peer.ticket;ack.recipient=slot;
                    Send(from,ack);
                    continue;
                }
                if(slot==MaxPlayers)continue;
                auto& p=peers[slot];
                if(p.ticket!=m.ticket || p.nonce!=m.nonce)continue;
                if(m.kind==Goodbye){world.Forget(slot);p={};continue;}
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
                if(m.kind==Update && m.seq>p.seq && Valid(m.Get<Pose>()))p.Receive(m,now);
            }else{
                if(!(from==server) || m.nonce!=nonce || !m.ticket || !m.recipient || m.recipient>=MaxPlayers)continue;
                if(m.kind==Challenge && !ticket){ticket=m.ticket;self=m.recipient;lastServer=now;lastSend=0;continue;}
                if(m.ticket!=ticket || m.recipient!=self)continue;
                if(m.kind==Goodbye){peers={};ticket=0;clockSeq=0;lastServer=0;continue;}
                if(m.kind==AnimalSnapshot){
                    wildlife.Receive(m.Get<Wildlife::Snapshot>(),m.seq,m.seconds);
                    continue;
                }
                if(m.kind!=Snapshot || m.slot==self || m.seq<=peers[m.slot].seq ||
                   !(std::abs(m.seconds)<1.e15) || m.rate< -1 || m.rate>WorldClock::soloLimit || !Valid(m.Get<Pose>()))continue;
                peers[m.slot].Receive(m,now);
                if(m.seq>clockSeq){epoch=m.seconds;rate=m.rate;clockSeq=m.seq;lastServer=now;}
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
    s.Poll(now);
    for(unsigned i=0;i<MaxPlayers;++i){
        auto& p=s.peers[i];
        if(p.last && now-p.last>(p.seq?6.:2.)){p={};if(s.host)s.world.Forget(i);}
    }
    if(s.host){
        if(Connected())WorldClock::RequireRunning(rate,playing);
    }else{
        if(s.ticket && now-s.lastServer>6){s.ticket=0;s.clockSeq=0;s.peers={};s.nonce=RandomToken();}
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
    if(!s.host){
        m.kind=s.ticket?Update:Hello;m.nonce=s.nonce;m.ticket=s.ticket;
        m.Set(local);
        s.Send(s.server,m);return;
    }
    m.kind=Snapshot;m.seconds=seconds;m.rate=rate;
    for(unsigned i=1;i<MaxPlayers;++i){
        const auto& dst=s.peers[i];
        if(!dst.seq)continue;
        m.ticket=dst.ticket;m.nonce=dst.nonce;m.recipient=i;
        for(unsigned j=0;j<MaxPlayers;++j){
            if(j==i || (j && !s.peers[j].seq))continue;
            m.slot=j;
            auto pose=j?s.peers[j].pose:local;
            if(j && now-s.peers[j].last>.5)pose.mode=Pose::Hidden;
            m.Set(pose);
            s.Send(dst.address,m);
        }
    }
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
        if(sample.mode==Pose::Ship){
            sample.hatch=glm::mix(p.previous.hatch,p.pose.hatch,float(t));
            if(sample.walking && p.previous.walking)sample.crew=glm::mix(p.previous.crew,p.pose.crew,float(t));
        }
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
    const double start=Now();int rate=0;bool playing=true;
    for(;;){
        double time=Now()-start;
        server.Tick({},time,rate,playing);
        server.WaitForActivity();
    }
}
int Session::Check(){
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
        rate=0;play=false;
        const auto tick=[&]{
            host.Tick(ph,server,rate,play);
            a.Tick(pa,one,clientRate,clientPlay);b.Tick(pb,two,clientRate,clientPlay);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        };
        if(!host.ChatReady() || !a.ChatReady() || !b.ChatReady())return 6;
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
        pa.walking=1;pa.crew={0,.1f,1};pa.bones.fill(glm::mat4(1));
        for(int i=0;i<32;++i)tick();
        auto ships=[](const Session& s){
            int count=0;
            for(const auto& v:s.Visitors())if(v.pose.mode==Pose::Ship && v.pose.throttle==.75f &&
                v.pose.hatch==1 && v.pose.walking && v.pose.crew.z==1)++count;
            return count;
        };
        if(ships(host)!=1 || ships(b)!=1 || host.Visitors().size()!=2)return 20;
        pa.mode=Pose::Camera;pa.body=-1;
        for(int i=0;i<32;++i)tick();
        if(ships(host) || ships(b) || host.Visitors().size()!=2)return 21;
        std::cout<<"One ship per player, engine power and despawn passed\n";
        Session late;
        if(!late.Join("127.0.0.1",port))return 32;
        for(int i=0;i<150 && late.PlayerName(slot)!=name;++i){
            late.Tick(pb,two,clientRate,clientPlay);
            tick();
        }
        if(late.PlayerName(slot)!=name)return 33;
        late.Leave();
        a.Leave();host.Tick(ph,server,rate,play);
        for(int i=0;i<80 && b.PlayerName(slot)==name;++i)tick();
        if(host.Visitors().size()!=1 || b.PlayerName(slot)==name || host.PlayerName(slot)==name)return 4;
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
