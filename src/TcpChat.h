#pragma once
#include "Multiplayer.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace Multiplayer {
// One nonblocking TCP stream per participant. After the UDP handshake the
// client proves which player owns the stream with its private session ticket.
// Subsequent frames carry a two-byte length, a tag and UTF-8 text. Only
// the host assigns sender slots. Name changes share the chat ordering.
class TcpChat {
    static constexpr unsigned NameTag=128,NoticeTag=254,Unknown=255;
    static constexpr size_t MaxBytes=256,MaxPending=8192,MaxConnections=16;
    struct Link {
        SOCKET socket=INVALID_SOCKET;
        bool connecting=false,readable=true;
        unsigned slot=Unknown;
        unsigned long address=0;
        std::uint64_t ticket=0;
        double opened=0,allowance=5,refill=0;
        std::string in,out;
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
            if(n>0)out.erase(0,n);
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
            char bytes[2048];
            const int n=recv(socket,bytes,sizeof(bytes),0);
            if(n>0)in.append(bytes,n);
            else if(n==0 || WSAGetLastError()!=WSAEWOULDBLOCK)return false;
            return in.size()<=MaxPending;
        }
        bool Queue(unsigned slotId,const std::string& text){
            if(out.size()+text.size()+3>MaxPending)return false;
            out+=char(text.size()>>8);out+=char(text.size()&255);out+=char(slotId);
            out+=text;return true;
        }
    };
    Link listener,client;
    std::array<Link,MaxConnections> connections{};
    std::array<std::string,MaxPlayers> names{};
    std::array<std::uint64_t,MaxPlayers> owners{};
    double retryAt=0;
    bool hosting=false;
    static bool Valid(const std::string& text){
        if(text.empty() || text.size()>MaxBytes || text.find_first_not_of(' ')==std::string::npos)return false;
        wchar_t decoded[MaxBytes];
        const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),decoded,MaxBytes);
        if(!n)return false;
        for(int i=0;i<n;++i){
            const auto c=decoded[i];
            if(c<32 || (c>=127 && c<160) || (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069))return false;
        }
        return true;
    }
    static std::wstring Wide(const std::string& s){
        wchar_t buf[MaxBytes];
        const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buf,MaxBytes);
        return std::wstring(buf,n);
    }
    static bool ValidName(const std::string& name){
        if(!Valid(name) || name.front()==' ' || name.back()==' ' || name.front()=='/' ||
           name.find("  ")!=std::string::npos || name.find_first_not_of("0123456789")==std::string::npos)
            return false;
        const auto wide=Wide(name);
        unsigned count=0;
        for(auto c:wide){
            if(c==0xfeff || (c>=0x200b && c<=0x200f) || c==0x2060 || (c!=L' ' && iswspace(c)))return false;
            if(c<0xdc00 || c>0xdfff)++count;
        }
        return count<=24;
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
    bool ReadFrames(Link& c,double now){
        while(c.in.size()>=3){
            const size_t len=(std::uint8_t(c.in[0])<<8)|std::uint8_t(c.in[1]);
            if(!len || len>MaxBytes)return false;
            if(c.in.size()<3+len)break;
            const unsigned tag=std::uint8_t(c.in[2]);
            const auto text=c.in.substr(3,len);
            if(!Valid(text))return false;
            c.in.erase(0,len+3);
            if(hosting){
                if(tag!=c.slot && tag!=NameTag+c.slot)return false;
                c.allowance=std::min(5.,c.allowance+(now-c.refill)*2.);
                c.refill=now;
                if(c.allowance<1)continue;
                --c.allowance;
                if(tag==NameTag+c.slot)Rename(c.slot,text,&c);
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
        for(auto& c:connections)c.Close();
        hosting=false;retryAt=0;
    }
    bool Listen(unsigned short port,bool local){
        if(!listener.Open(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),0))return false;
        sockaddr_in addr{};
        addr.sin_family=AF_INET;addr.sin_port=htons(port);
        addr.sin_addr.s_addr=htonl(local?INADDR_LOOPBACK:INADDR_ANY);
        if(bind(listener.socket,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr)) || listen(listener.socket,8)){
            Close();return false;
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
    template<class Peers>
    void HostTick(double now,const Peers& peers){
        // Keep a name across TCP reconnects, never across slot reuse.
        for(unsigned i=1;i<MaxPlayers;++i)if(owners[i]!=peers[i].ticket){
            owners[i]=peers[i].ticket;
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
            }
            if(peers[c.slot].ticket!=c.ticket || !ReadFrames(c,now))c.Close();
        }
        // Deliver even to links visited earlier in this tick. Slow clients
        // retain their bounded queue and wake the host when writable again.
        for(auto& c:connections)if(!c.out.empty() && !c.Flush())c.Close();
    }
    void ClientTick(double now,const sockaddr_in& server,std::uint64_t ticket,unsigned slot){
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
        if(!ReadFrames(client,now))client.Close();
    }
    bool Ready()const{return hosting || client.slot!=Unknown;}
    bool Send(const std::string& text){
        if(!Ready() || !Valid(text))return false;
        if(!hosting)return client.Queue(client.slot,text);
        Broadcast(0,text);return true;
    }
};
}
