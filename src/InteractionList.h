#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <glm/glm.hpp>
#include <objidl.h>
using std::min;
using std::max;
#include <gdiplus.h>

// The hold-F overlay stays in window pixels, independently of render scale.
// Layout also supplies the hit boxes used by the pointer and scroll controls.
namespace InteractionList {
inline float Scale(glm::vec2 viewport,int dpi){
    return std::clamp(std::max(viewport.y/1080.f,std::min(dpi/96.f,viewport.y/875.f)),.76f,2.75f);
}

inline glm::vec2 Project(glm::vec3 offset,glm::vec3 look,glm::vec3 up,float fov,glm::vec2 viewport){
    const auto center=viewport*.5f;
    const float depth=glm::dot(offset,look);
    const auto right=glm::cross(look,up);
    if(depth<=.05f || glm::dot(right,right)<1e-6f)return center;
    const auto x=glm::normalize(right);
    const auto y=glm::cross(x,look);
    const float focal=center.y/std::tan(glm::radians(fov*.5f));
    const auto at=center+glm::vec2(glm::dot(offset,x),-glm::dot(offset,y))*(focal/depth);
    // Nearby search may acquire a target outside the view.
    return at.x>=0 && at.x<=viewport.x && at.y>=0 && at.y<=viewport.y?at:center;
}

inline void Scroll(int& selected,double& wheel,double delta,int count){
    if(count<2){selected=0;wheel=0;return;}
    if(!std::isfinite(delta))return;
    wheel+=delta;
    const double steps=std::trunc(wheel+std::copysign(1e-9,wheel));
    wheel-=steps;
    selected=(selected-int(std::fmod(steps,count))+count)%count;
}

// Render to a transparent cached texture. A dark keyline keeps the letters
// legible against sunlit decks as well as dark glass, without a panel behind.
inline void Text(Gdiplus::Graphics& g,const std::wstring& label,glm::vec2 center,
                 float maxWidth,float scale,bool active,bool enabled=true,bool caption=false){
    using namespace Gdiplus;
    if(label.empty() || maxWidth<=0 || scale<=0)return;
    std::wstring line;
    // Track the Latin action lettering while keeping names, combining marks
    // and UTF-16 surrogate pairs intact for GDI+'s font fallback.
    const bool track=!caption && std::all_of(label.begin(),label.end(),[](wchar_t c){return c<128;});
    for(auto ch:label){
        if(track && !line.empty() && ch!=L' ' && line.back()!=L' ')line+=L'\u200A';
        line+=ch>=L'a' && ch<=L'z'?wchar_t(ch-L'a'+L'A'):ch;
    }
    const auto state=g.Save();
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    const float em=(caption?14.f:22.f)*scale;
    Font font(caption?L"Segoe UI Semibold":L"Bahnschrift",em,FontStyleRegular,UnitPixel);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    RectF bounds;
    g.MeasureString(line.c_str(),-1,&font,PointF(0,0),&format,&bounds);
    const float stretch=std::clamp(maxWidth/std::max(1.f,bounds.Width+2*scale),.87f,caption?1.08f:1.34f);
    const float width=maxWidth/stretch;
    g.TranslateTransform(center.x,center.y);
    g.ScaleTransform(stretch,1.f);
    const Color ink=caption?Color(205,172,222,224):
        !enabled?(active?Color(255,212,145):Color(188,154,167,172)):
        active?Color(166,255,250):Color(229,93,190,181);
    SolidBrush shadow(Color(185,0,10,16)),fill(ink);
    const auto draw=[&](SolidBrush& brush,float x,float y){
        g.DrawString(line.c_str(),-1,&font,RectF(x-width*.5f,y-em,width,2*em),&format,&brush);
    };
    const float edge=std::max(1.f,scale);
    draw(shadow,-edge/stretch,0);draw(shadow,edge/stretch,0);
    draw(shadow,0,-edge);draw(shadow,0,edge*1.5f);
    draw(fill,0,0);
    g.Restore(state);
}

struct Layout {
    static constexpr float pitch=38,heading=28;
    glm::vec2 origin{},size{};
    int count=0;
    bool caption=false;
    float scale=1;
    Layout()=default;
    Layout(int rows,glm::vec2 anchor,glm::vec2 viewport,int dpi,bool title=false,float maxWidth=0):
        count(rows),caption(title){
        const float height=pitch*std::max(1,rows)+(title?heading:0);
        scale=std::min(Scale(viewport,dpi),.90f*viewport.y/height);
        const float width=std::min(.94f*viewport.x,maxWidth>0?maxWidth:440.f*scale);
        size=glm::max(glm::vec2(1),glm::round(glm::vec2(width,height*scale)));
        scale=size.y/height;
        if(title)anchor.y-=heading*scale*.5f;
        const auto margin=.02f*viewport;
        origin=glm::round(glm::clamp(anchor-size*.5f,margin,glm::max(margin,viewport-margin-size)));
    }
    static int Hit(glm::vec2 cursor,glm::vec2 origin,glm::vec2 size,int rows,bool title){
        if(size.x<1 || size.y<1 || rows<1)return -1;
        const auto p=(cursor-origin)/size;
        const float top=title?heading:0.f;
        const float y=p.y*(pitch*rows+top)-top;
        return p.x>=0 && p.x<1 && y>=0 && y<pitch*rows?int(y/pitch):-1;
    }
    int Hit(glm::vec2 cursor)const{return Hit(cursor,origin,size,count,caption);}
    void Caption(Gdiplus::Graphics& g,const std::wstring& title)const{
        Text(g,title,{size.x*.5f,heading*.5f*scale},size.x-8*scale,scale,false,true,true);
    }
    void Paint(Gdiplus::Graphics& g,int i,const std::wstring& label,bool active,bool enabled=true)const{
        const float y=((caption?heading:0)+(i+.5f)*pitch)*scale;
        Text(g,label,{size.x*.5f,y},size.x-8*scale,scale,active,enabled);
    }
};
}
