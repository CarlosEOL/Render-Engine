#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>
#include <string_view>

#pragma comment(lib,"Ws2_32.lib")
#pragma comment(lib,"Normaliz.lib")

namespace SpaMediaUrl {
namespace detail {
using View=std::wstring_view;
inline wchar_t Lower(wchar_t c){return c>=L'A' && c<=L'Z'?wchar_t(c+32):c;}
inline bool Letter(wchar_t c){return c>=L'a' && c<=L'z';}
inline bool Digit(wchar_t c){return c>=L'0' && c<=L'9';}
inline int Hex(wchar_t c){
    c=Lower(c);
    return Digit(c)?c-L'0':c>=L'a' && c<=L'f'?c-L'a'+10:-1;
}
inline bool PublicIPv4(const std::wstring& host){
    unsigned dots=0;
    for(size_t i=0;i<host.size();++i){
        if(host[i]==L'.'){++dots;continue;}
        if(!Digit(host[i]) || (host[i]==L'0' && (!i || host[i-1]==L'.') &&
                               i+1<host.size() && Digit(host[i+1])))return false;
    }
    IN_ADDR ip{};
    if(dots!=3 || InetPtonW(AF_INET,host.c_str(),&ip)!=1)return false;
    const auto& b=ip.S_un.S_un_b;
    const auto a=b.s_b1,x=b.s_b2,y=b.s_b3;
    return a && a!=10 && a!=127 && a<224 && !(a==100 && x>=64 && x<128) &&
        !(a==169 && x==254) && !(a==172 && x>=16 && x<32) &&
        !(a==192 && (x==168 || (x==0 && (y==0 || y==2)) || (x==88 && y==99))) &&
        !(a==198 && (x==18 || x==19 || (x==51 && y==100))) && !(a==203 && x==0 && y==113);
}
inline bool PublicIPv6(const std::wstring& address){
    IN6_ADDR ip{};
    if(InetPtonW(AF_INET6,address.c_str(),&ip)!=1)return false;
    // Global unicast only. Also exclude transition, protocol and documentation prefixes.
    const auto& b=ip.u.Byte;
    return (b[0]&0xe0)==0x20 && !(b[0]==0x20 && b[1]==0x02) &&
        !(b[0]==0x20 && b[1]==1 && (b[2]<2 || (b[2]==0x0d && b[3]==0xb8))) &&
        !(b[0]==0x3f && b[1]==0xff && b[2]<0x10);
}
inline bool PublicHost(std::wstring& host){
    if(host.empty())return false;
    wchar_t ascii[256];
    const int n=IdnToAscii(IDN_USE_STD3_ASCII_RULES,host.data(),int(host.size()),ascii,256);
    if(n<=0 || n>253)return false;
    host.assign(ascii,n);
    for(auto& c:host)c=Lower(c);
    if(host.find(L'.')==View::npos)return false;
    View rest(host);
    for(;;){
        const auto dot=rest.find(L'.');
        const auto label=rest.substr(0,dot);
        if(label.empty() || label.size()>63 || label.front()==L'-' || label.back()==L'-')return false;
        for(auto c:label)if(!Letter(c) && !Digit(c) && c!=L'-')return false;
        if(dot==View::npos)break;
        rest.remove_prefix(dot+1);
    }
    // Only canonical dotted-decimal literals. A browser may interpret short,
    // octal or hexadecimal numeric hosts as a different network address.
    if(Digit(rest.front()))return PublicIPv4(host);
    if(rest.size()<2)return false;
    if(!rest.starts_with(L"xn--"))for(auto c:rest)if(!Letter(c))return false;
    for(auto suffix:{L"localhost",L"local",L"internal",L"lan",L"home",L"arpa",L"onion",L"invalid",L"test"})
        if(rest==suffix)return false;
    return true;
}
}

// Validate the address text only. Resolved addresses and redirects must be
// checked by the caller at connection time.
inline std::wstring Normalize(const std::wstring& input){
    using namespace detail;
    View url(input);
    while(!url.empty() && url.front()==L' ')url.remove_prefix(1);
    while(!url.empty() && url.back()==L' ')url.remove_suffix(1);
    if(url.size()<=8 || url.size()>16384)return {};
    for(size_t i=0;i<8;++i)if(Lower(url[i])!=L"https://"[i])return {};
    for(size_t i=8;i<url.size();++i){
        const auto c=url[i];
        if(c<=32 || (c>=127 && c<=160) || (c>=0x2028 && c<=0x202e) || (c>=0x2066 && c<=0x2069) ||
           c==L'\\' || c==L'"' || c==L'<' || c==L'>')return {};
        if(c==L'%'){
            if(i+2>=url.size())return {};
            const int hi=Hex(url[i+1]),lo=Hex(url[i+2]);
            if(hi<2 || lo<0 || hi*16+lo==127)return {};
            i+=2;
        }
    }
    url.remove_prefix(8);
    const auto authority=url.substr(0,url.find_first_of(L"/?#"));
    if(authority.empty() || authority.find_first_of(L"@%")!=View::npos)return {};
    url.remove_prefix(authority.size());
    const bool ipv6=authority.front()==L'[';
    auto end=ipv6?authority.find(L']'):authority.find(L':');
    if(ipv6 && end==View::npos)return {};
    if(ipv6)++end;
    std::wstring host(authority.substr(0,end));
    if(ipv6){
        if(!PublicIPv6(host.substr(1,host.size()-2)))return {};
        for(auto& c:host)c=Lower(c);
    }else if(!PublicHost(host))return {};
    if(end<authority.size()){
        const auto port=authority.substr(end+1);
        if(authority[end]!=L':' || port.empty() || port.size()>5)return {};
        unsigned value=0;
        for(auto c:port){
            if(!Digit(c))return {};
            value=value*10+unsigned(c-L'0');
        }
        if(!value || value>65535)return {};
        if(value!=443)host+=L":"+std::to_wstring(value);
    }
    return (L"https://"+host).append(url);
}

inline std::wstring YouTubeId(const std::wstring& normalized){
    using namespace detail;
    View url(normalized);
    if(!url.starts_with(L"https://"))return {};
    url.remove_prefix(8);
    url=url.substr(0,url.find(L'#'));
    const auto slash=url.find_first_of(L"/?");
    if(slash==View::npos || url[slash]!=L'/')return {};
    const auto host=url.substr(0,slash);
    const auto path=url.substr(slash+1);
    View id;
    if(host==L"youtu.be" || host==L"www.youtu.be")id=path;
    else if(host==L"youtube.com" || host==L"www.youtube.com" || host==L"m.youtube.com" ||
            host==L"music.youtube.com" || host==L"www.youtube-nocookie.com" || host==L"youtube-nocookie.com"){
        if(path.starts_with(L"watch?")){
            auto query=path.substr(6);
            for(;;){
                const auto amp=query.find(L'&');
                if(query.starts_with(L"v=")){id=query.substr(0,amp).substr(2);break;}
                if(amp==View::npos)return {};
                query.remove_prefix(amp+1);
            }
        }else{
            for(View prefix:{L"shorts/",L"embed/",L"live/",L"v/"})
                if(path.starts_with(prefix)){id=path.substr(prefix.size());break;}
        }
    }
    id=id.substr(0,id.find_first_of(L"/?"));
    if(id.size()!=11)return {};
    for(auto c:id)if(!Letter(Lower(c)) && !Digit(c) && c!=L'_' && c!=L'-')return {};
    return std::wstring(id);
}
}
