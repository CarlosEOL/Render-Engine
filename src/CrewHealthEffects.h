#pragma once

#include "CrewHealthPanel.h"
#include <cmath>

// These layers use the existing visor overlay in both renderers. They work
// with postprocessing off and leave foreground suit controls legible.
namespace HealthEffects {
using CrewHealth::State;
inline bool Active(const State& s){
    return s.Dead() || s.Unconscious() || s.Stunned() || s.Hypoxia()>0 ||
           s.Alcohol()>.04 || s.Toxicity()>.01 || s.BloodLoss()>.1 ||
           s.InternalBleeding()>.01 || s.Pain()>.03;
}

enum Layer { Tunnel,Trauma,Haze,Readout };
inline constexpr int maskSize=192;
inline std::vector<unsigned char> Mask(Layer layer){
    std::vector<unsigned char> rgba(maskSize*maskSize*4);
    for(int j=0;j<maskSize;++j)for(int i=0;i<maskSize;++i){
        const float x=(2.f*i+1)/maskSize-1.f,y=(2.f*j+1)/maskSize-1.f;
        const float r=x*x+y*y;
        const float edge=glm::smoothstep(.085f,1.32f,r);
        const float tunnel=glm::smoothstep(.015f,1.02f,r+.26f*y*y);
        unsigned char* p=rgba.data()+4*(j*maskSize+i);
        if(layer==Trauma){
            p[0]=131;p[1]=23;p[2]=17;
            p[3]=static_cast<unsigned char>(255*edge*edge);
        }else if(layer==Haze){
            p[0]=7;p[1]=12;p[2]=24;
            p[3]=static_cast<unsigned char>(255*(.94f+.06f*edge));
        }else{
            p[0]=1;p[1]=4;p[2]=9;
            p[3]=static_cast<unsigned char>(255*tunnel);
        }
    }
    return rgba;
}
inline std::wstring Elapsed(double days){
    const auto minutes=std::llround(std::max(0.,days)*1440.);
    if(minutes<60)return std::to_wstring(minutes)+L" min";
    if(minutes<1440)return std::to_wstring(minutes/60)+L" h "+std::to_wstring(minutes%60)+L" min";
    if(minutes<14400)return std::to_wstring(minutes/1440)+L" d "+std::to_wstring((minutes/60)%24)+L" h";
    return std::to_wstring(minutes/1440)+L" d";
}

struct Readings {
    std::wstring title,detail,hint;
    bool critical;
    Readings(const State& s,const char* stage,double days,double rate){
        using namespace HealthPanel;
        critical=s.Dead() || s.Unconscious() || s.Stunned();
        title=Wide(s.Warning());
        if(s.Dead()){
            title+=L"    /    "+Wide(s.Cause());
            detail=Wide(stage)+L"     \u00b7     "+Elapsed(days)+L" elapsed     \u00b7     "+
                   std::to_wstring(std::llround(rate))+L"\u00d7 world time";
            hint=L"Ctrl+Alt+V   Leave astronaut mode";
        }else if(critical){
            const double recovery=s.RecoverySeconds();
            detail=Wide(s.Cause())+L"     \u00b7     "+(recovery>0?L"Control returns in "+Countdown(recovery):
                                                      std::wstring(L"Rescue needed"));
            hint=Guidance(s);
        }else{
            if(s.Hypoxia()>0)detail=L"Hypoxia  "+Percent(s.Hypoxia());
            else if(s.InternalBleeding()>.01 || s.BloodLoss()>.10)
                detail=L"Blood volume  "+Percent(s.Blood());
            else if(s.Toxicity()>.01)detail=L"Toxicity  "+Percent(s.Toxicity());
            else if(s.Alcohol()>.04)detail=L"Alcohol  "+Percent(s.Alcohol());
            else detail=L"Pain  "+Percent(s.Pain());
            if(title==L"Stable")title=s.Morphine()>0?L"Morphine active":L"Suit diagnostics";
            hint=L"H    Health scan";
        }
    }
};
inline constexpr int panelWidth=534,criticalHeight=156,statusHeight=75;
inline void Paint(Gdiplus::Graphics& g,const Readings& r,bool dead){
    using namespace HealthPanel;
    const auto accent=dead?red:r.critical?amber:cyan;
    const int h=r.critical?criticalHeight:statusHeight;
    Gdiplus::LinearGradientBrush bg(Gdiplus::Point(0,0),Gdiplus::Point(panelWidth,h),
                                  Color(237,9,25,36),Color(222,5,13,23));
    SuitPanel::Round(g,{2,2,panelWidth-4,float(h-4)},10,bg,Fade(accent,95));
    Box(g,{3,15,3,float(h-30)},1,accent);
    Box(g,{27,17,4,14},1,accent);
    Box(g,{22,22,14,4},1,accent);
    Text(g,L"SUIT    /    BIOMETRICS",46,24,220,13,sub);
    if(r.critical){
        Text(g,dead?L"SIGNAL LOST":L"CONTROL SUSPENDED",280,24,231,13,accent,StringAlignmentFar);
        Text(g,r.title,23,59,488,26,white);
        Text(g,r.detail,24,91,486,17,sub,StringAlignmentNear,false);
        Box(g,{23,111,488,1},.5f,frame);
        Text(g,r.hint,23,131,488,dead?19.f:16.f,accent,StringAlignmentCenter);
    }else{
        Text(g,r.hint,283,24,227,14,sub,StringAlignmentFar);
        Text(g,r.title,23,50,278,19,white);
        Text(g,r.detail,313,50,198,17,accent,StringAlignmentFar);
    }
}
template<class Upload>
inline void Draw(unsigned (&textures)[4],std::wstring& cache,int w,int h,int bounds,int opacity,
                 const State& s,double now,const char* stage,double days,double rate,bool showText,Upload upload){
    if(w<=0 || h<=0 || !Active(s))return;
    const auto layer=[&](Layer id,float alpha,float x=0,float y=0,float halfWidth=1,float halfHeight=1){
        if(alpha<.002f)return;
        auto& texture=textures[id];
        if(!texture && id!=Readout)upload(texture,maskSize,maskSize,Mask(id));
        if(!texture)return;
        glUniform4f(bounds,x,y,halfWidth,halfHeight);
        glUniform1f(opacity,std::min(alpha,1.f));
        glBindTexture(GL_TEXTURE_2D,texture);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
    // Separate peripheral blood loss, impact pain and chemical impairment.
    // Only opacity and the outline of the remaining field of view change.
    // Never perturb aim or move the camera as a side effect of the HUD.
    if(s.Dead()){
        layer(Tunnel,.80f);
        layer(Haze,.36f);
    }else{
        const float breath=.5f+.5f*float(std::sin(now*1.71));
        const float injury=float(std::max(s.Pain(),s.InternalBleeding()));
        const float drugs=float(std::max(s.Toxicity(),s.Alcohol()));
        const float loss=float(std::max(s.BloodLoss(),s.Hypoxia()));
        const float severity=std::max({loss,.64f*drugs,s.Unconscious()?1.f:s.Stunned()?.64f:0.f});
        const float pulse=.5f+.5f*float(std::sin(5.8*now));
        const float shift=drugs*.04f;
        layer(Trauma,injury*(.36f+.13f*pulse));
        layer(Tunnel,severity*(.88f+.12f*breath),shift*float(std::sin(now)),shift*float(std::cos(.74*now)),
              1.f+shift,1.f+shift);
        layer(Haze,s.Unconscious()?.935f+.035f*breath:
                   s.Stunned()?.29f+.07f*breath:.23f*loss+.14f*drugs);
    }
    if(!showText)return;
    const Readings r(s,stage,days,rate);
    const int height=r.critical?criticalHeight:statusHeight;
    const auto key=r.title+L"\n"+r.detail+L"\n"+r.hint;
    if(cache!=key || !textures[Readout]){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(panelWidth,height,pixels,[&](auto& g){Paint(g,r,s.Dead());}))return;
        upload(textures[Readout],panelWidth,height,pixels);
        cache=key;
    }
    const float scale=std::min({std::clamp(h/1080.f,.88f,1.6f),.90f*w/panelWidth,.50f*h/height});
    const float halfW=panelWidth*scale/w,halfH=height*scale/h;
    const float x=r.critical?0.f:std::min(0.f,-.94f+halfW);
    layer(Readout,1.f,x,s.Dead()?-.48f:r.critical?-.27f:.84f-halfH,halfW,halfH);
}
}
