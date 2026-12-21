#pragma once
#include <algorithm>
#include <cmath>
#include <utility>
#include "SuitInventoryPanel.h"

namespace ChatPanel {
using namespace Gdiplus;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::cyan;
using SuitPanel::sub;
using SuitPanel::white;

inline std::wstring Wide(const std::string& utf8){
    std::wstring result(utf8.size(),L'\0');
    if(!utf8.empty())result.resize(MultiByteToWideChar(CP_UTF8,0,utf8.data(),int(utf8.size()),
                                                       result.data(),int(result.size())));
    return result;
}

inline bool PartyCommand(const std::string& draft){
    const auto start=draft.find_first_not_of(' ');
    if(start==std::string::npos || draft[start]!='/')return false;
    auto command=draft.substr(start,draft.find(' ',start)-start);
    for(char& c:command)if(c>='A' && c<='Z')c=char(c-'A'+'a');
    return command=="/p" || command=="/party";
}

inline bool Render(const std::vector<std::string>& history,const std::string& draft,bool typing,bool partyDraft,
                   const std::string& playerName,int availableW,int availableH,int dpi,
                   int& width,int& height,std::vector<unsigned char>& pixels,bool local=false){
    width=height=0;
    if((!typing && history.empty()) || availableW<1 || availableH<1 || !SuitPanel::DrawingReady())return false;
    const float scale=std::min({std::max(1.f,dpi/96.f),.94f*availableW/336,.84f*availableH/220});
    const float w=std::clamp(.39f*availableW/scale,336.f,478.f);
    constexpr float step=24.f;
    Bitmap scratch(1,1,PixelFormat32bppARGB);
    Graphics metrics(&scratch);
    metrics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    auto regular=UiFont::Face(15);
    auto bold=UiFont::Face(15,true);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsMeasureTrailingSpaces);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    auto measure=[&](const wchar_t* text,int count,const Font& font){
        RectF bounds;
        metrics.MeasureString(text,count,&font,PointF(0,0),&format,&bounds);
        return bounds.Width;
    };
    // Measure actual glyph advances. Break long runs (including CJK) only at
    // complete UTF-16 characters, preferring a nearby word boundary.
    auto wrap=[&](const std::wstring& text,float span){
        std::vector<std::wstring> lines;
        for(int start=0,end=int(text.size());start<end;){
            int lo=0,hi=end-start;
            while(lo<hi){
                const int mid=(lo+hi+1)/2;
                if(measure(text.data()+start,mid,regular)<=span)lo=mid;
                else hi=mid-1;
            }
            int next=start+std::max(1,lo);
            if(next<end){
                const auto space=text.rfind(L' ',next);
                if(space!=std::wstring::npos && int(space)>start+lo/2)next=int(space);
                if(text[next]>=0xdc00 && text[next]<=0xdfff)next+=next==start+1?1:-1;
            }
            lines.push_back(text.substr(start,next-start));
            start=next;
            while(start<end && text[start]==L' ')++start;
        }
        return lines;
    };
    const auto compose=typing?wrap(Wide(draft),w-72):std::vector<std::wstring>{};
    const int inputLines=std::clamp(int(compose.size()),1,2);
    const float footer=typing?70+step*inputLines:14.f;
    const float room=std::max(220.f,(typing?.56f:.35f)*availableH/scale)-footer-52;
    const Color amber(252,201,128),blue(157,201,255),green(134,241,165);
    const bool party=typing && (partyDraft || PartyCommand(draft));
    struct Message {std::wstring sender;Color color;float indent;std::vector<std::wstring> lines;};
    std::vector<Message> messages;
    float used=0;
    for(auto it=history.rbegin();it!=history.rend() && used+step<=room;++it){
        // TcpChat prefixes player messages with the name and three spaces.
        // /help and /players responses also use that spacing between columns.
        auto split=it->find("   ");
        const bool privateLine=it->starts_with("[Party] ");
        if(it->starts_with('/') || it->starts_with("[Fleet] ") || it->starts_with("Fleet of ") ||
           (!privateLine && it->starts_with('[') && it->find(" (you)")!=std::string::npos))
            split=std::string::npos;
        const bool system=split==std::string::npos;
        const auto name=system?std::string{}:it->substr(0,split);
        Message msg{Wide(name),system?amber:privateLine?green:name==playerName?cyan:blue,16.f,{}};
        if(!system)msg.indent=std::min(.38f*w,measure(msg.sender.data(),int(msg.sender.size()),bold)+3)+12;
        msg.lines=wrap(Wide(system?*it:it->substr(split+3)),w-40-msg.indent);
        if(msg.lines.empty())continue;
        const int capacity=int((room-used)/step);
        if(int(msg.lines.size())>capacity){
            if(!messages.empty())break;
            msg.lines.erase(msg.lines.begin(),msg.lines.end()-capacity);
        }
        used+=step*msg.lines.size()+5;
        messages.push_back(std::move(msg));
    }
    const float h=52+used+footer;
    width=std::max(1,int(std::round(w*scale)));
    height=std::max(1,int(std::round(h*scale)));
    return SuitPanel::Render(width,height,pixels,[&](Graphics& g){
        g.ScaleTransform(width/w,height/h);
        // Only the backing fades into the world. Keep glyphs at full opacity.
        LinearGradientBrush bg(PointF(0,0),PointF(w,h),Color(typing?194:158,10,26,41),
                              Color(typing?170:128,3,11,22));
        SuitPanel::Round(g,{1,1,w-2,h-2},14,bg,Color(110,125,168,195));
        Pen stroke(cyan,1.6f),divider(Color(100,120,162,191));
        stroke.SetLineJoin(LineJoinRound);
        const Point bubble[]={{19,16},{38,16},{38,29},{27,29},{21,34},{21,29},{19,29}};
        g.DrawPolygon(&stroke,bubble,7);
        SolidBrush dot(cyan);
        for(int x:{23,28,33})g.FillEllipse(&dot,x,22,2,2);
        Text(g,local?L"Commands":party?L"Party chat":L"Session chat",49,23,116,17,party?green:white);
        if(typing)Text(g,Wide(playerName),171,23,w-190,14,cyan,StringAlignmentFar);
        else{
            SuitPanel::Key(g,L"Enter",w-116,24,false,46);
            Text(g,L"Chat",w-61,23,42,14,sub);
        }
        g.DrawLine(&divider,18.f,45.f,w-18,45.f);
        float y=52;
        for(auto it=messages.rbegin();it!=messages.rend();++it){
            SolidBrush accent(it->color),body(it->sender.empty()?sub:white);
            if(it->sender.empty())g.FillEllipse(&accent,20.f,y+8,6.f,6.f);
            else g.DrawString(it->sender.c_str(),-1,&bold,RectF(18,y,it->indent-12,step),&format,&accent);
            for(const auto& line:it->lines){
                g.DrawString(line.c_str(),-1,&regular,RectF(18+it->indent,y,w-36-it->indent,step),&format,&body);
                y+=step;
            }
            y+=5;
        }
        if(!typing)return;
        Box(g,{15,y+4,w-30,18+step*inputLines},9,Color(104,3,12,22),party?green:Color(185,89,219,219));
        y+=13;
        SolidBrush ink(white);
        if(compose.empty())Text(g,local?L"Enter a command":party?L"Message your fleet":L"Message everyone",34,y+10,w-64,15,sub,StringAlignmentNear,false);
        for(int i=std::max(0,int(compose.size())-inputLines);i<int(compose.size());++i){
            g.DrawString(compose[i].c_str(),-1,&regular,RectF(29,y,w-58,step),&format,&ink);
            if(i+1<int(compose.size()))y+=step;
        }
        const float caret=29+(compose.empty()?0.f:measure(compose.back().data(),int(compose.back().size()),regular));
        g.DrawLine(&stroke,caret,y+3,caret,y+19);
        SuitPanel::Key(g,L"Enter",18,h-25,true,46);
        Text(g,local?L"Run":L"Send",71,h-26,39,13,white);
        SuitPanel::Key(g,L"Esc",120,h-25,false,35);
        Text(g,L"Cancel",162,h-26,47,13,sub);
        Text(g,local?L"Local only":party?L"Fleet only":L"/help   Commands",213,h-26,w-232,13,party?green:cyan,StringAlignmentFar);
    });
}
}
