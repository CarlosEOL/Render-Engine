#pragma once
#include "Multiplayer.h"
#include "PropTransfers.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace Multiplayer {
// One nonblocking TCP stream per participant. After the UDP handshake the
// client proves which player owns the stream with its private session ticket.
// Frames carry a two-byte length, a tag and either UTF-8 chat or one
// binary prop chunk. Only the host assigns sender slots and model IDs.
class TcpChat {
    static constexpr unsigned NameTag=128,PropTag=160,PropReply=161,NoticeTag=254,Unknown=255;
    static constexpr unsigned TradeTag=162,ReceiptTag=163,WalletTag=164,WeatherTag=165,PartyTag=166;
    static constexpr size_t MaxPending=8192,MaxConnections=16;
    struct Link {
        SOCKET socket=INVALID_SOCKET;
        bool connecting=false,readable=true;
        unsigned slot=Unknown;
        unsigned sentOrder=0;
        unsigned long address=0;
        std::uint64_t ticket=0;
        double opened=0,allowance=5,refill=0;
        std::string in,out;
        PropTransfers::Pipe transfer;
        bool supportsProps=false;
        size_t chunkBytes=0;
        void Close(){
            if(socket!=INVALID_SOCKET)closesocket(socket);
            *this=Link{};
        }
        bool Open(SOCKET fd,double now){
            Close();
            if(fd==INVALID_SOCKET)return false;
            socket=fd;opened=refill=now;
            u_long one=1;
            if(ioctlsocket(socket,FIONBIO,&one)!=0){Close();return false;}
            return true;
        }
        bool Flush(){
            if(out.empty())return true;
            const int n=send(socket,out.data(),static_cast<int>(out.size()),0);
            if(n>0){out.erase(0,n);chunkBytes-=std::min(chunkBytes,size_t(n));}
            return n>0 || (n<0 && WSAGetLastError()==WSAEWOULDBLOCK);
        }
        bool Pump(bool flushFirst){
            if(connecting){
                WSAPOLLFD p{socket,POLLWRNORM,0};
                const int result=WSAPoll(&p,1,0);
                if(result==0)return true;
                if(result<0 || (p.revents&(POLLERR|POLLHUP|POLLNVAL)))return false;
                connecting=false;
            }
            if(flushFirst && !Flush())return false;
            char bytes[PropTransfers::MaxFrame+3];
            const int n=recv(socket,bytes,sizeof(bytes),0);
            if(n>0)in.append(bytes,n);
            else if(n==0 || WSAGetLastError()!=WSAEWOULDBLOCK)return false;
            return in.size()<=2*sizeof(bytes);
        }
        bool Queue(unsigned slotId,const std::string& text){
            if(slotId==PropTag){
                if(!out.empty() || text.size()>PropTransfers::MaxFrame)return false;
                chunkBytes=text.size()+3;
            }else if(out.size()-chunkBytes+text.size()+3>MaxPending)return false;
            out+=char(text.size()>>8);out+=char(text.size()&255);out+=char(slotId);
            out+=text;return true;
        }
    };
    Link listener,client;
    std::array<Link,MaxConnections> connections{};
    std::array<std::string,MaxPlayers> names{};
    std::array<std::uint64_t,MaxPlayers> owners{};
    std::array<PropTransfers::Allowance,MaxPlayers> budgets{};
    PropTransfers props;
    double retryAt=0;
    bool hosting=false;
public:
    // A server line can include a full message, a 24-character UTF-8 name and a channel prefix.
    static constexpr size_t MaxBytes=256,MaxLine=384;
    static bool Valid(const std::string& text,size_t limit=MaxBytes){
        if(text.empty() || text.size()>std::min(limit,MaxLine) || text.find_first_not_of(' ')==std::string::npos)return false;
        wchar_t decoded[MaxLine];
        const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),decoded,MaxLine);
        if(!n)return false;
        for(int i=0;i<n;++i){
            const auto c=decoded[i];
            if(c<32 || (c>=127 && c<160) || (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069))return false;
        }
        return true;
    }
private:
    static std::wstring Wide(const std::string& s){
        wchar_t buf[MaxBytes];
        const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buf,MaxBytes);
        return std::wstring(buf,n);
    }
public:
    static bool ValidLabel(const std::string& name,unsigned limit){
        if(!Valid(name) || name.front()==' ' || name.back()==' ')return false;
        const auto wide=Wide(name);
        unsigned count=0;
        for(auto c:wide){
            if(c==0xfeff || (c>=0x200b && c<=0x200f) || c==0x2060 || (c!=L' ' && iswspace(c)))return false;
            if(c<0xdc00 || c>0xdfff)++count;
        }
        return count<=limit;
    }
private:
    static bool ValidName(const std::string& name){
        return ValidLabel(name,24) && name.front()!='/' && !name.starts_with("[Party]") && !name.starts_with("[Fleet]") &&
               name.find("  ")==std::string::npos &&
               name.find_first_not_of("0123456789")!=std::string::npos;
    }
    static std::string DefaultName(unsigned slot){return "Player "+std::to_string(slot+1);}
    void PublishName(unsigned slot,const std::string& name){
        names[slot]=name;
        for(auto& c:connections)
            if(c.slot!=Unknown && !c.Queue(NameTag+slot,Label(slot)))c.Close();
    }
    void Rename(unsigned slot,const std::string& name,Link* reply){
        std::string result;
        if(!ValidName(name))result="Choose a name of 1 to 24 characters including a non-digit.";
        for(unsigned i=0;i<MaxPlayers && result.empty();++i){
            if(SameName(name,DefaultName(i)) || (i!=slot && SameName(name,Label(i))))
                result="Name already taken or reserved. Try another.";
        }
        if(result.empty()){
            PublishName(slot,name);
            result="Your name is now "+name+".";
        }
        if(!reply)AppendLocal(result);
        else if(!reply->Queue(NoticeTag,result))reply->Close();
    }
    void Record(unsigned slot,const std::string& text){
        AppendLocal(Label(slot)+"   "+text);
    }
    void Broadcast(unsigned slot,const std::string& text){
        Record(slot,text);
        for(auto& c:connections)
            if(c.slot!=Unknown && !c.Queue(slot,text))c.Close();
    }
    // Authoritative updates travel only from the host. Send the current
    // state on every login so a reconnect also sees a missed reset.
    std::string WeatherFrame()const{
        std::ostringstream out;
        out.precision(17);
        const auto& p=weather.center;
        out<<unsigned(weather.mode)<<' '<<weather.system<<' '<<weather.body<<' '<<p.x<<' '<<p.y<<' '<<p.z;
        return out.str();
    }
    bool ReceiveWeather(const std::string& frame){
        std::istringstream in(frame);
        WeatherOverride next;
        unsigned mode;
        auto& p=next.center;
        if(!(in>>mode>>next.system>>next.body>>p.x>>p.y>>p.z) || !in.eof() || mode>WeatherOverride::Clear)return false;
        if(mode && (next.body<0 || next.body>=40 || !(glm::length(p)>0 && glm::length(p)<1.e12)))return false;
        next.mode=WeatherOverride::Mode(mode);
        weather=mode?next:WeatherOverride{};
        return true;
    }
    // Chat and acknowledgements go first. At most one binary frame is
    // ever committed to a link, even if it is waiting on a slow reader.
    bool SendNext(Link& c,double now){
        if(c.out.empty() && c.supportsProps && c.slot!=Unknown){
            std::string frame;
            if(props.Next(c.transfer,hosting,now,frame) && !c.Queue(PropTag,frame))return false;
        }
        return c.Flush();
    }
    bool ReadFrames(Link& c,double now){
        if(c.transfer.Expired(now))return false;
        while(c.in.size()>=3){
            const size_t len=(std::uint8_t(c.in[0])<<8)|std::uint8_t(c.in[1]);
            const unsigned tag=std::uint8_t(c.in[2]);
            const auto limit=tag==PropTag?PropTransfers::MaxFrame:
                tag==NoticeTag && !hosting?MaxLine:tag==PartyTag && hosting?MaxBytes+sizeof(unsigned):MaxBytes;
            if(!len || len>limit)return false;
            if(c.in.size()<3+len)break;
            auto text=c.in.substr(3,len);
            c.in.erase(0,len+3);
            if(tag==PropTag){
                if(c.slot>=MaxPlayers || (hosting && !c.supportsProps))return false;
                using Result=PropTransfers::Result;
                const auto result=props.Receive(c.transfer,hosting?&budgets[c.slot]:nullptr,text,now);
                if(result==Result::Invalid)return false;
                if(result!=Result::Continue && !c.Queue(PropReply,result==Result::Accepted?"1":"0"))return false;
                continue;
            }
            if(tag==PropReply){
                if(hosting || (text!="1" && text!="0") || !props.Acknowledge(c.transfer))return false;
                if(text=="0")AppendLocal("The server declined this prop or its catalog is full.");
                continue;
            }
            // Trades use an authenticated, private frame. Ordinary messages,
            // including escaped slash commands, can never alter a balance.
            if(tag==TradeTag){
                if(!hosting || !exchange || c.slot==0 || c.slot>=MaxPlayers || len!=sizeof(Economy::Order))return false;
                Economy::Order order{};
                std::memcpy(&order,text.data(),sizeof(order));
                const auto reply=exchange(c.slot,order);
                if(!c.Queue(ReceiptTag,std::string(reinterpret_cast<const char*>(&reply),sizeof(reply))))return false;
                continue;
            }
            if(tag==ReceiptTag){
                if(hosting || !c.sentOrder || len!=sizeof(receipt))return false;
                std::memcpy(&receipt,text.data(),sizeof(receipt));
                if(receipt.order.serial!=c.sentOrder){receipt={};return false;}
                wallet=receipt.wallet;
                continue;
            }
            if(tag==WalletTag){
                if(hosting || c.slot>=MaxPlayers || len!=sizeof(wallet))return false;
                std::memcpy(&wallet,text.data(),sizeof(wallet));
                continue;
            }
            if(tag==WeatherTag && !hosting){
                if(c.slot>=MaxPlayers || !ReceiveWeather(text))return false;
                continue;
            }
            unsigned channel=0;
            if(tag==PartyTag){
                if(!hosting || !partyMessage || c.slot>=MaxPlayers || len<=sizeof(channel))return false;
                std::memcpy(&channel,text.data(),sizeof(channel));
                text.erase(0,sizeof(channel));
            }
            if(!Valid(text,tag==NoticeTag?MaxLine:MaxBytes))return false;
            if(hosting){
                if(tag!=c.slot && tag!=NameTag+c.slot && tag!=PartyTag)return false;
                c.allowance=std::min(5.,c.allowance+(now-c.refill)*2.);
                c.refill=now;
                if(c.allowance<1)continue;
                --c.allowance;
                if(tag==PartyTag)partyMessage(c.slot,channel,text);
                else if(tag==NameTag+c.slot)Rename(c.slot,text,&c);
                else Broadcast(c.slot,text);
            }else if(tag<MaxPlayers)Record(tag,text);
            else if(tag==NoticeTag)AppendLocal(text);
            else if(tag>=NameTag && tag<NameTag+MaxPlayers && ValidName(text))
                names[tag-NameTag]=text;
            else return false;
        }
        return true;
    }
public:
    WeatherOverride weather{};
    void PublishWeather(const WeatherOverride& next){
        if(!hosting)return;
        weather=next;
        const auto frame=WeatherFrame();
        for(auto& c:connections)
            if(c.slot!=Unknown && !c.Queue(WeatherTag,frame))c.Close();
    }
    std::function<Economy::Receipt(unsigned,const Economy::Order&)> exchange;
    std::function<void(unsigned,unsigned,const std::string&)> partyMessage;
    Economy::Receipt receipt{};
    Economy::Wallet wallet{};
    void PublishWallet(unsigned slot,const Economy::Wallet& value){
        if(!hosting || !slot || slot>=MaxPlayers)return;
        for(auto& c:connections)if(c.slot==slot &&
            !c.Queue(WalletTag,std::string(reinterpret_cast<const char*>(&value),sizeof(value))))c.Close();
    }
    void SendOrder(const Economy::Order& order){
        // A replacement TCP stream replays only the outstanding request.
        // The session retains its receipt across a stream reconnect.
        if(!hosting && Ready() && order.serial && client.sentOrder!=order.serial &&
           client.Queue(TradeTag,std::string(reinterpret_cast<const char*>(&order),sizeof(order))))
            client.sentOrder=order.serial;
    }
    bool SendParty(unsigned channel,const std::string& text){
        if(hosting || !Ready() || !channel || !Valid(text))return false;
        return client.Queue(PartyTag,std::string(reinterpret_cast<const char*>(&channel),sizeof(channel))+text);
    }
    bool Notify(unsigned slot,const std::string& text,std::uint64_t ticket=0){
        if(!hosting || slot>=MaxPlayers || !Valid(text,MaxLine))return false;
        for(auto& c:connections)if(c.slot==slot && (!ticket || c.ticket==ticket)){
            if(c.Queue(NoticeTag,text))return true;
            c.Close();
        }
        return false;
    }
    const SharedProp::Catalog& Props()const{return props.Models();}
    glm::vec3 PropHalfSize(size_t index)const{return props.HalfSize(index);}
    bool SubmitProp(const SharedProp::Asset& model){
        return (hosting || (Ready() && client.supportsProps)) && props.Submit(model,hosting,client.transfer.largeProps);
    }
    void SwapListener(TcpChat& other){std::swap(listener,other.listener);}
    static bool SameName(const std::string& a,const std::string& b){
        const auto x=Wide(a),y=Wide(b);
        return !x.empty() && CompareStringOrdinal(x.data(),int(x.size()),y.data(),int(y.size()),TRUE)==CSTR_EQUAL;
    }
    std::string Label(unsigned slot)const{
        return slot<names.size() && !names[slot].empty()?names[slot]:DefaultName(slot);
    }
    bool RequestName(const std::string& name){
        if(!Ready() || !Valid(name))return false;
        if(!hosting)return client.Queue(NameTag+client.slot,name);
        Rename(0,name,nullptr);
        return true;
    }
    std::vector<std::string> history;
    unsigned revision=0;
    void AppendLocal(const std::string& line){
        if(history.size()>=6)history.erase(history.begin());
        history.push_back(line);
        ++revision;
    }
    void Close(){
        listener.Close();client.Close();
        receipt={};wallet={};weather={};
        for(auto& c:connections)c.Close();
        props={};budgets={};
        hosting=false;retryAt=0;
    }
    bool Listen(unsigned short& port,bool local){
        if(!listener.Open(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),0))return false;
        sockaddr_in addr{};
        addr.sin_family=AF_INET;addr.sin_port=htons(port);
        addr.sin_addr.s_addr=htonl(local?INADDR_LOOPBACK:INADDR_ANY);
        if(bind(listener.socket,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr)) || listen(listener.socket,8)){
            Close();return false;
        }
        if(!port){
            int size=sizeof(addr);
            if(getsockname(listener.socket,reinterpret_cast<sockaddr*>(&addr),&size)){Close();return false;}
            port=ntohs(addr.sin_port);
        }
        hosting=true;
        return true;
    }
    // The dedicated host can sleep until a datagram, a chat frame, or a
    // simulation deadline. Only watch writable sockets with pending output.
    void WaitForHost(SOCKET datagrams,int timeoutMs){
        WSAPOLLFD fds[2+MaxConnections]{};
        Link* watched[2+MaxConnections]{};
        ULONG n=0;
        fds[n++]={datagrams,POLLRDNORM,0};
        bool available=false;
        for(auto& c:connections){
            if(c.socket==INVALID_SOCKET){available=true;continue;}
            if(c.supportsProps && c.out.empty() && props.Pending(c.transfer,true))
                timeoutMs=std::min(timeoutMs,16);
            watched[n]=&c;
            fds[n++]={c.socket,short(POLLRDNORM|(c.out.empty()?0:POLLWRNORM)),0};
        }
        if(available){
            watched[n]=&listener;
            fds[n++]={listener.socket,POLLRDNORM,0};
        }
        if(WSAPoll(fds,n,timeoutMs)==SOCKET_ERROR){Sleep(5);return;}
        for(ULONG i=1;i<n;++i)watched[i]->readable=fds[i].revents!=0;
    }
    template<class Peers,class Accounts>
    void HostTick(double now,const Peers& peers,const Accounts& accounts){
        // Keep a name across TCP reconnects, never across slot reuse.
        for(unsigned i=1;i<MaxPlayers;++i)if(owners[i]!=peers[i].ticket){
            owners[i]=peers[i].ticket;
            budgets[i]={};
            if(!names[i].empty())PublishName(i,{});
        }
        bool accepting=listener.readable;
        listener.readable=true;
        for(auto& c:connections){
            if(c.socket==INVALID_SOCKET){
                if(!accepting)continue;
                sockaddr_in from{};int length=sizeof(from);
                if(!c.Open(accept(listener.socket,reinterpret_cast<sockaddr*>(&from),&length),now)){
                    accepting=false;continue;
                }
                c.address=from.sin_addr.s_addr;
            }
            if((c.slot==Unknown && now-c.opened>4) || (c.readable && !c.Pump(false))){c.Close();continue;}
            c.readable=true;
            if(c.slot==Unknown){
                if(c.in.size()<sizeof(c.ticket))continue;
                std::memcpy(&c.ticket,c.in.data(),sizeof(c.ticket));
                c.in.erase(0,sizeof(c.ticket));
                for(unsigned i=1;i<peers.size();++i){
                    const auto& peer=peers[i];
                    if(peer.seq && peer.ticket==c.ticket && peer.address.ip.sin_addr.s_addr==c.address){
                        c.slot=i;break;
                    }
                }
                if(c.slot==Unknown){c.Close();continue;}
                for(auto& other:connections)if(&other!=&c && other.slot==c.slot)other.Close();
                c.out+=char(c.slot);
                for(unsigned i=0;i<MaxPlayers;++i)c.Queue(NameTag+i,Label(i));
                PublishWallet(c.slot,accounts[c.slot].wallet);
                c.Queue(WeatherTag,WeatherFrame());
            }
            c.supportsProps=peers[c.slot].acceptsProps;
            c.transfer.largeProps=peers[c.slot].acceptsLargeProps;
            if(peers[c.slot].ticket!=c.ticket || !ReadFrames(c,now))c.Close();
        }
        // Deliver even to links visited earlier in this tick. Slow clients
        // retain their bounded queue and wake the host when writable again.
        for(auto& c:connections)if(c.socket!=INVALID_SOCKET && !SendNext(c,now))c.Close();
    }
    void ClientTick(double now,const sockaddr_in& server,std::uint64_t ticket,unsigned slot,
                    bool supportsProps,bool largeProps){
        if(!ticket || client.ticket!=ticket)client.Close();
        if(!ticket)return;
        if(client.socket==INVALID_SOCKET){
            if(now<retryAt)return;
            retryAt=now+1.;
            if(!client.Open(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),now))return;
            if(connect(client.socket,reinterpret_cast<const sockaddr*>(&server),sizeof(server))){
                if(WSAGetLastError()!=WSAEWOULDBLOCK){client.Close();return;}
                client.connecting=true;
            }
            client.ticket=ticket;
            client.out.append(reinterpret_cast<const char*>(&ticket),sizeof(ticket));
        }
        if((client.slot==Unknown && now-client.opened>5) || !client.Pump(true)){client.Close();return;}
        if(client.slot==Unknown && !client.in.empty()){
            if(std::uint8_t(client.in[0])!=slot){client.Close();return;}
            client.in.erase(0,1);client.slot=slot;
        }
        client.supportsProps=supportsProps;
        client.transfer.largeProps=largeProps;
        if(!ReadFrames(client,now) || (client.slot!=Unknown && !SendNext(client,now)))client.Close();
    }
    bool Ready()const{return hosting || client.slot!=Unknown;}
    bool Send(const std::string& text){
        if(!Ready() || !Valid(text))return false;
        if(!hosting)return client.Queue(client.slot,text);
        Broadcast(0,text);return true;
    }
};
}
