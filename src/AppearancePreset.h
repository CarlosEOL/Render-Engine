#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#include <algorithm>
#include "Appearance.h"
#include "CrewStyles.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Appearance {
struct Profile {
    Look look{};
    unsigned body=0,hair=0;
    bool operator==(const Profile&)const=default;
    bool Valid()const{return body<2 && hair<CrewStyles::Count && look.Valid();}
};
inline constexpr unsigned slots=24;
inline std::string Xml(const Profile& profile){
    std::string text="<appearance version=\"1\" body=\""+std::to_string(profile.body)+
                     "\" hair=\""+std::to_string(profile.hair)+"\"";
    // Bruising belongs to the health simulation, never to the saved look.
    for(unsigned i=0;i<Bruises;++i)
        text+="\n  "+std::string(options[i].key)+"=\""+std::to_string(profile.look.values[i])+"\"";
    return text+"\n/>\n";
}
// A flat data-only XML element. No declarations, entity resolution or external references.
inline bool Parse(std::string_view text,Profile& result){
    if(text.size()>4096 || !text.starts_with("<appearance"))return false;
    text.remove_prefix(11);
    auto space=[&](){
        auto i=text.find_first_not_of(" \t\r\n");
        text.remove_prefix(std::min(i,text.size()));
    };
    Profile temp;
    std::array<bool,Bruises+3> seen{};
    for(unsigned i=0;i<seen.size();++i){
        if(text.empty() || text.find_first_of(" \t\r\n")!=0)return false;
        space();
        // Earlier files end after personality, footwear, jaw or height.
        // Accept complete sets in any order, preserving the original human look.
        if(text.starts_with("/>") && (i==Hosiery+3 || i==Cheekbones+3 || i==FacialHair+3 || i==Species+3) &&
           std::all_of(seen.begin(),seen.begin()+i,[](bool present){return present;}))break;
        const auto end=text.find('=');
        if(end==text.npos)return false;
        const auto key=text.substr(0,end);
        text.remove_prefix(end+1);
        if(!text.starts_with('"'))return false;
        text.remove_prefix(1);
        unsigned value=0;
        const auto last=text.data()+text.size();
        auto [pos,error]=std::from_chars(text.data(),last,value);
        if(error!=std::errc{} || pos==last || *pos!='"' || value>255)return false;
        text.remove_prefix(pos-text.data()+1);
        unsigned index=0;
        if(key=="version"){if(value!=1)return false;}
        else if(key=="body"){index=1;temp.body=value;}
        else if(key=="hair"){index=2;temp.hair=value;}
        else{
            unsigned field=0;
            while(field<Bruises && key!=options[field].key)++field;
            if(field==Bruises)return false;
            index=field+3;
            temp.look.values[field]=std::uint8_t(value);
        }
        if(seen[index])return false;
        seen[index]=true;
    }
    space();
    if(!text.starts_with("/>") || !temp.Valid())return false;
    text.remove_prefix(2);
    space();
    if(!text.empty())return false;
    result=temp;
    return true;
}
#ifdef _WIN32
inline std::filesystem::path PresetPath(unsigned slot){
    const DWORD size=GetEnvironmentVariableW(L"APPDATA",nullptr,0);
    if(!size || slot>slots)return {};
    std::wstring appdata(size,L'\0');
    const auto n=GetEnvironmentVariableW(L"APPDATA",appdata.data(),size);
    if(!n || n>=size)return {};
    appdata.resize(n);
    return std::filesystem::path(appdata)/L"Smoonthy"/L"Appearances"/
           (slot?L"Look-"+std::to_wstring(slot)+L".xml":std::wstring(L"Active.xml"));
}
inline bool Load(const std::filesystem::path& path,Profile& result){
    if(path.empty())return false;
    std::ifstream file(path,std::ios::binary);
    if(!file)return false;
    char data[4097];
    file.read(data,sizeof(data));
    return file.eof() && !file.bad() && Parse({data,size_t(file.gcount())},result);
}
inline bool Save(const std::filesystem::path& path,const Profile& profile){
    if(path.empty() || !profile.Valid())return false;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(),ec);
    if(ec)return false;
    const auto temp=path.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    const auto text=Xml(profile);
    DWORD wrote=0;
    const bool ok=WriteFile(file,text.data(),DWORD(text.size()),&wrote,nullptr) && wrote==text.size();
    CloseHandle(file);
    if(ok && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    DeleteFileW(temp.c_str());
    return false;
}
#endif
}
