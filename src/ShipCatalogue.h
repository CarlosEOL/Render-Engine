#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if defined(APIENTRY) && !defined(_WINDEF_)
#undef APIENTRY
#endif
#include <windows.h>
#endif

namespace ShipCatalogue {
// Each data row is a facing pair. The first and last leaves also have an
// unprinted side against the binding. Keep both covers the same size.
struct Spread {
    std::string id,name,maker,role,summary,operation,exterior,interior;
    std::vector<std::string> extraInteriors;
    std::string BlueprintFile() const {return id+"-blueprint.jpg";}
};
inline constexpr int capacity=96;
inline constexpr float board=.003f,leaf=.00036f;
inline constexpr float Thickness(int pages){return 2*board+leaf*(pages/2+1);}
inline constexpr const char* asset="assets/fleet/catalogue/pages.tsv";
// Fleet::models needs the book bounds before main, also in standalone
// simulation builds which have no planet or renderer initialized.
inline const std::filesystem::path& Manifest(){
    static const auto path=[]()->std::filesystem::path{
#ifdef _WIN32
        wchar_t executable[32768];
        const auto n=GetModuleFileNameW(nullptr,executable,32768);
        if(n && n<32768){
            const auto bundled=std::filesystem::path(executable).parent_path()/asset;
            std::error_code ec;
            if(std::filesystem::is_regular_file(bundled,ec))return bundled;
        }
#endif
        return asset;
    }();
    return path;
}
inline bool Token(std::string_view s,bool photo=false){
    if(s.size()>64)return false;
    if(photo){
        if(!s.ends_with(".jpg"))return false;
        s.remove_suffix(4);
    }
    return !s.empty() && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==s.npos;
}
inline bool Text(std::string_view s,size_t limit){
    if(s.empty() || s.size()>4*limit || s.find_first_not_of(' ')==s.npos)return false;
    size_t length=0;
    for(unsigned char c:s){
        if(c<32 || c==127)return false;
        if((c&0xc0)!=0x80)++length;
    }
    return length && length<=limit;
}
inline std::vector<Spread> Parse(std::istream& input){
    std::vector<Spread> result;
    std::string line;
    auto read=[&]{
        if(!std::getline(input,line))return false;
        if(!line.empty() && line.back()=='\r')line.pop_back();
        return true;
    };
    if(!read())return {};
    if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
    if(line!="id\tname\tmaker\trole\tsummary\toperation\texterior\tinterior")return {};
    while(read()){
        if(line.empty())continue;
        if(result.size()==capacity || std::count(line.begin(),line.end(),'\t')!=7)return {};
        Spread s;
        size_t offset=0;
        for(auto field:{&s.id,&s.name,&s.maker,&s.role,&s.summary,&s.operation,&s.exterior,&s.interior}){
            auto end=line.find('\t',offset);
            *field=line.substr(offset,end-offset);
            offset=end+1;
        }
        if(!Token(s.id) || !Token(s.exterior,true) || !Token(s.interior,true) ||
           !Text(s.name,28) || !Text(s.maker,28) || !Text(s.role,28) ||
           !Text(s.summary,180) || !Text(s.operation,180) ||
           std::any_of(result.begin(),result.end(),[&](auto& p){return p.id==s.id;}))return {};
        result.push_back(std::move(s));
    }
    return result;
}
inline const std::vector<Spread>& Pages(){
    static const auto pages=[]{
        std::ifstream in(Manifest(),std::ios::binary);
        auto items=Parse(in);
        // A foldout or supplemental photo belongs to the same physical
        // spread. Discover the optional files once, outside the draw loop.
        for(auto& page:items)for(int i=2;i<=16;++i){
            const auto name=page.id+"-interior-"+std::to_string(i)+".jpg";
            std::error_code ec;
            if(!std::filesystem::is_regular_file(Manifest().parent_path()/name,ec))break;
            page.extraInteriors.push_back(name);
        }
        return items;
    }();
    return pages;
}
inline int PageCount(){return int(Pages().size())*2;}
inline float Thickness(){return Thickness(PageCount());}

// Rows in the index always refer to the original pairs of facing pages.
// Filtering or sorting must never reorder the leaves of the physical book.
struct Index {
    static constexpr int columns=3,visible=6;
    enum Filter { Maker,Size,Sort };
    struct Row {
        std::wstring name,maker,role,size,terms;
        int seats=0,credits=0;
        std::vector<unsigned char> thumbnail;
    };
    std::vector<Row> rows;
    std::vector<int> matches;
    std::array<std::vector<std::wstring>,3> choices;
    std::array<int,3> choice{};
    std::wstring query;
    int selected=0,first=0,menu=-1,option=0,hot=-1;
    unsigned texture=0;
    bool open=false,dirty=true;
    void Open(int spread);
    void Refresh();
    void Reset();
    void Type(unsigned codepoint);
    void Move(int position);
    void Scroll(int step);
    void Choose(int filter,int item);
    int LastRow()const{return std::max(0,(int(matches.size())-visible+columns-1)/columns)*columns;}
};

struct Reader {
    enum View { Book,Exterior,Interior,Blueprint };
    bool open=false;
    int spread=0,turn=0;
    float progress=0;
    View view=Book;
    int photo=0;
    void Flip(int delta,int count){
        if(!open || !delta || turn)return;
        const int step=delta>0?1:-1;
        if(spread+step<0 || spread+step>=count)return;
        if(view==Book)turn=step;
        else {spread+=step;photo=0;}
    }
    void Toggle(View target){
        if(!open || turn)return;
        if(target==Interior && view==Interior && photo<int(Pages()[spread].extraInteriors.size())){
            ++photo;
            return;
        }
        view=view==target?Book:target;
        photo=0;
    }
    void Advance(float seconds){
        if(!turn)return;
        progress+=std::max(0.f,seconds)/.54f;
        if(progress>=1){spread+=turn;turn=0;progress=0;}
    }
    // Thickness on each side follows the physical leaf crossing the spine.
    float Stack(bool right,int count)const{
        float left=spread+1.f+turn*progress;
        return board+leaf*(right?count+1.f-left:left);
    }
};
}
