#pragma once
#include "CrewHealth.h"
#include "CrewMetabolism.h"
#include "SuitInventoryPanel.h"

namespace HealthPanel {
using namespace Gdiplus;
using SuitPanel::Box;
using SuitPanel::Text;
using SuitPanel::white;
using SuitPanel::cyan;
using SuitPanel::sub;
using CrewHealth::Region;
using CrewHealth::State;

constexpr int width=1000,height=712,off=-1,front=100,rear=101,close=102;
struct View {
    int hot=off,selected=CrewHealth::Chest;
    bool back=false;
};
struct Layout {
    int x,y,w,h;
    Layout(int screenW,int screenH,int dpi){
        const float scale=std::min({std::max(1.f,dpi/96.f),.963f*screenH/height,.975f*screenW/width});
        w=std::max(1,int(std::round(width*scale)));h=std::max(1,int(std::round(height*scale)));
        x=(screenW-w)/2;y=(screenH-h)/2;
    }
    PointF Local(double px,double py)const{return {float((px-x)*width/w),float((py-y)*height/h)};}
};
inline const Color frame(42,65,85),surface(13,29,44),amber(255,189,94),red(255,112,116),lost(196,156,255);
inline const RectF buttons[]={{533,94,67,33},{603,94,67,33},{929,18,47,40}};
inline Color Fade(Color c,BYTE alpha){return Color(alpha,c.GetR(),c.GetG(),c.GetB());}
inline std::wstring Percent(double x){return std::to_wstring(std::lround(100*std::clamp(x,0.,1.)))+L"%";}
inline std::wstring Wide(const char* s){return s?std::wstring(s,s+std::char_traits<char>::length(s)):std::wstring();}
inline Color Risk(double severity){return severity>=.55?red:severity>.001?amber:cyan;}
inline std::wstring Countdown(double seconds){
    const auto t=int(std::ceil(seconds));
    return std::to_wstring(t/60)+L":"+(t%60<10?L"0":L"")+std::to_wstring(t%60);
}
inline std::wstring Guidance(const State& s){
    if(s.Dead())return L"Ctrl+Alt+V   Leave astronaut mode";
    if(s.Hypoxia()>0)return L"Restore suit pressure or move to a pressurized cabin.";
    if(s.Toxicity()>=.48 || s.Alcohol()>.82)return L"An antidote clears morphine and alcohol effects.";
    if(s.InternalBleeding()>.01)return L"Use a coagulant to slow internal bleeding.";
    if(s.Blood()<.35)return L"Trauma gel restores blood volume and treats wounds.";
    if(s.Stunned() || s.Unconscious())return L"A stimulant can clear impact shock.";
    if(s.MissingCount())return L"Stay in a medbay bed for 30 seconds to replace missing limbs.";
    if(s.FractureCount())return L"Stay in a medbay bed for 15 seconds to repair fractures.";
    if(s.Pain()>.05)return L"Trauma gel treats wounds. Morphine eases pain but increases toxicity.";
    if(s.Morphine()>0)return L"Morphine is active. Alcohol increases its toxicity.";
    if(s.Fatigue()>.8)return L"A stimulant reduces fatigue.";
    return L"Select a body region or its label to inspect it. Visit a medbay for treatment.";
}

// The viewer's right is anatomical left in the front view. The contours,
// callouts and skeleton share the same coordinates and side convention.
constexpr int count=CrewHealth::Count;
constexpr float cx=490,top=144;
inline int Side(int region,bool back){return region<3?0:((region%2==1)!=back?1:-1);}
inline int Segment(int region){return region<3?region:(region-3)/2+3;}
struct Label {const wchar_t* name;float x,y,row;};
constexpr Label labels[]={
    {L"Head",18,24,19},{L"Chest",-31,89,53},{L"Abdomen",-24,163,177},
    {L"Upper arm",61,103,91},{L"Forearm",79,168,137},{L"Hand",91,219,223},
    {L"Thigh",36,250,271},{L"Lower leg",34,341,335},{L"Foot",40,403,399}
};
static_assert(count==3+2*(std::size(labels)-3));
inline RectF LabelRect(int region,bool back){
    const auto& l=labels[Segment(region)];
    return {Side(region,back)*l.x>0 || (region<3 && l.x>0)?595.f:302.f,top+l.row-14,83,28};
}
inline void Outline(GraphicsPath& path,int id,bool back,bool woman){
    const int side=Side(id,back);
    auto contour=[&](std::initializer_list<PointF> points){
        PointF v[32];int n=0;
        for(auto p:points){
            const float waist=std::max(0.f,1.f-std::abs(p.Y-132)/50);
            const float hip=std::max(0.f,1.f-std::abs(p.Y-206)/60);
            const float shape=woman?1.f-.09f*(1.f-std::clamp((p.Y-100)/60,0.f,1.f))-.048f*waist+
                (p.X<45?.114f*hip:0.f):1.f;
            v[n++]={cx+(side?side:1)*p.X*shape,top+p.Y};
        }
        path.AddClosedCurve(v,n,.32f);
    };
    switch(Segment(id)){
    case 0: contour({{-8,51},{-9,45},{-16,36},{-19,22},{-15,9},{-7,4},{6,4},{15,9},{19,22},
                     {16,36},{9,45},{8,51},{0,53}});break;
    case 1: contour({{-11,53},{0,56},{11,53},{42,65},{39,91},{32,119},{0,126},{-32,119},{-39,91},{-42,65}});break;
    case 2: contour({{-32,122},{0,129},{32,122},{30,146},{38,178},{38,195},{15,200},{0,211},
                     {-15,200},{-38,195},{-38,178},{-30,146}});break;
    case 3: contour({{45,66},{58,71},{65,90},{66,112},{72,137},{57,141},{48,120},{42,96}});break;
    case 4: contour({{57,144},{73,140},{80,154},{87,188},{91,201},{79,205},{69,181},{60,164}});break;
    case 5: contour({{79,208},{92,204},{98,216},{102,229},{100,234},{94,223},{97,239},{94,244},
                     {89,228},{92,245},{89,246},{84,228},{86,242},{83,239},{80,225},{74,235},{72,232},{75,217}});break;
    case 6: contour({{3,213},{16,203},{38,199},{42,221},{39,256},{34,280},{35,297},{14,298},
                     {11,279},{5,254}});break;
    case 7: contour({{14,301},{35,300},{39,321},{37,340},{32,369},{32,389},{18,389},{17,368},
                     {11,340},{10,322}});break;
    case 8: contour({{18,392},{32,392},{36,400},{46,410},{44,416},{20,416},{16,407}});break;
    }
}
inline int Hit(const View& v,PointF p,bool woman=false){
    for(int i=0;i<3;++i)if(buttons[i].Contains(p))return front+i;
    if(!RectF(300,top,380,420).Contains(p) || !SuitPanel::DrawingReady())return off;
    for(int i=0;i<count;++i){
        if(LabelRect(i,v.back).Contains(p))return i;
        GraphicsPath path;
        Outline(path,i,v.back,woman);
        if(path.IsVisible(p))return i;
    }
    return off;
}
inline bool Click(View& v,int code){
    if(code>=0 && code<count)v.selected=code;
    if(code==front || code==rear)v.back=code==rear;
    return code==close;
}
inline void Scan(Graphics& g,const View& v,const State& health,bool woman){
    const RectF panel(290,80,400,538);
    Box(g,panel,15,Color(8,23,37),frame);
    Text(g,L"Body scan",310,110,103,19,white);
    Text(g,woman?L"Female":L"Male",416,111,100,15,sub,StringAlignmentNear,false);
    for(int i=0;i<2;++i){
        const bool active=v.back==bool(i);
        const auto r=buttons[i];
        Box(g,r,7,active?cyan:v.hot==front+i?Color(36,69,85):surface,active?cyan:frame);
        Text(g,i?L"Back":L"Front",r.X,110,67,15,active?surface:white,StringAlignmentCenter);
    }
    Pen grid(Color(22,111,176,217));
    Pen tick(Color(62,111,176,217));
    for(int i=0;i<=21;++i){
        const float y=top+i*20;
        g.DrawLine(&grid,305.f,y,675.f,y);
        g.DrawLine(&tick,488.f,y,492.f,y);
    }
    for(int i=-9;i<=9;++i)g.DrawLine(&grid,cx+i*20,top,cx+i*20,top+420);
    Text(g,v.back?L"L":L"R",408,183,30,14,sub,StringAlignmentCenter);
    Text(g,v.back?L"R":L"L",542,183,30,14,sub,StringAlignmentCenter);
    // Silhouette behind the skeletal landmarks. Missing regions remain
    // selectable with a hatched outline, even during recovery.
    for(int i=0;i<count;++i){
        const auto& part=health[Region(i)];
        const auto color=part.missing?lost:Risk(part.Severity());
        const bool focus=i==v.selected,over=i==v.hot;
        GraphicsPath path;
        Outline(path,i,v.back,woman);
        Pen line(over?white:Fade(color,focus?255:170),focus || over?2.f:1.f);
        if(focus || over){
            Pen glow(Fade(color,45),7);
            g.DrawPath(&glow,&path);
        }
        if(part.missing){
            HatchBrush stripes(HatchStyleForwardDiagonal,Fade(lost,130),Fade(lost,18));
            g.FillPath(&stripes,&path);
            line.SetDashStyle(DashStyleDash);
        }else{
            RectF b;path.GetBounds(&b);
            LinearGradientBrush tint(b,Fade(color,focus || over?186:106),Fade(color,focus || over?80:32),10.f);
            g.FillPath(&tint,&path);
        }
        g.DrawPath(&line,&path);
        const auto& label=labels[Segment(i)];
        auto box=LabelRect(i,v.back);
        const float x=cx+label.x*(i<3?1:Side(i,v.back)),y=top+label.y;
        const float end=x<cx?box.GetRight():box.X;
        Pen leader(Fade(color,focus?222:102),1.1f);
        if(i==CrewHealth::LeftHand || i==CrewHealth::RightHand)
            g.DrawLine(&leader,x,y,end,top+label.row);
        else{
            const float bend=end+(end<cx?12.f:-12.f);
            g.DrawLine(&leader,x,y,bend,top+label.row);
            g.DrawLine(&leader,bend,top+label.row,end,top+label.row);
        }
        SolidBrush dot(color);g.FillEllipse(&dot,x-2.5f,y-2.5f,5.f,5.f);
        if(focus || over)Box(g,box,6,Fade(color,38),Fade(color,165));
        Text(g,label.name,box.X+3,top+label.row,77,14,over?white:color,StringAlignmentCenter);
    }
    const auto saved=g.Save();
    g.TranslateTransform(cx,top);
    Pen bone(Color(146,207,248,252),2.1f),fine(Color(115,207,248,252),1.35f);
    bone.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    auto present=[&](int i){return !health[Region(i)].missing;};
    if(present(0)){
        g.DrawArc(&fine,-13,9,26,29,25,130);
        g.DrawArc(&fine,-13,9,26,29,150,240);
        if(!v.back)g.DrawLine(&fine,-5,37,5,37);
    }
    for(int dir:{-1,1}){
        auto mark=g.Save();g.ScaleTransform(float(dir),1);
        const int arm=Side(CrewHealth::LeftArm,v.back)==dir?CrewHealth::LeftArm:CrewHealth::RightArm;
        const float shoulder=woman?47.f:52.f;
        if(present(0) && !v.back){
            g.DrawBezier(&fine,2,24,3,28,10,28,10,23);
            g.DrawLine(&fine,0,27,2,32);
            g.DrawLine(&fine,1,21,10,20);
            g.DrawBezier(&fine,12,29,9,38,9,40,3,43);
        }
        if(present(1)){
            g.DrawBezier(&bone,2,72,12,74,20,62,37,73);
            if(v.back)g.DrawBezier(&bone,7,79,30,62,45,77,19,103);
            for(int k=0;k<6;++k){
                int y=76+6*k;
                g.DrawBezier(&fine,3,y,23,y-5,39-k,y+1,30-k*2,y+11);
            }
        }
        if(present(2)){
            g.DrawBezier(&bone,2,178,40,149,34,187,21,203);
            g.DrawBezier(&fine,2,180,21,180,27,193,10,194);
            g.DrawLine(&fine,10,194,1,190);
        }
        if(present(arm)){
            g.DrawEllipse(&fine,shoulder-4,78.f,8.f,8.f);
            g.DrawLine(&bone,shoulder,87.f,shoulder+11,134.f);
        }
        if(present(arm+2)){
            g.DrawLine(&bone,64,148,83,198);g.DrawLine(&fine,70,148,88,198);
        }
        if(present(arm+4)){
            for(int k=0;k<3;++k)g.DrawLine(&fine,82+k*3,211,84+k*6,231);
        }
        if(present(arm+6)){
            g.DrawLine(&bone,21,213,24,289);g.DrawEllipse(&fine,19,287,10,8);
        }
        if(present(arm+8)){
            g.DrawLine(&bone,22,307,25,382);g.DrawLine(&fine,30,307,28,382);
        }
        if(present(arm+10)){
            for(int k=0;k<3;++k)g.DrawLine(&fine,23+k*2,397,24+k*7,411);
        }
        g.Restore(mark);
    }
    if(present(1))g.DrawLine(&bone,0,59,0,120);
    if(present(2))g.DrawLine(&bone,0,135,0,183);
    if(v.back)for(int y=60;y<=180;y+=7)if(present(y<128?1:2))g.DrawLine(&bone,-3,y,3,y);
    g.Restore(saved);
    constexpr const wchar_t* names[]={L"Healthy",L"Injured",L"Severe",L"Missing"};
    const Color colors[]={cyan,amber,red,lost};
    for(int i=0;i<4;++i){
        float x=314.f+93*i;
        Box(g,{x,586,8,8},4,colors[i]);
        Text(g,names[i],x+14,590,71,14,sub);
    }
}

inline void Meter(Graphics& g,float x,float y,float span,const wchar_t* name,double value,Color color){
    Text(g,name,x,y,span-58,16,white,StringAlignmentNear,false);
    Text(g,Percent(value),x+span-58,y,58,16,color,StringAlignmentFar);
    Box(g,{x,y+15,span,5},2,Color(41,65,84));
    const float w=span*float(std::clamp(value,0.,1.));
    if(w>=2)Box(g,{x,y+15,w,5},std::min(w*.5f,2.f),color);
}
inline void Reading(Graphics& g,float x,float y,float w,const wchar_t* key,const std::wstring& value,Color color){
    Text(g,key,x,y,w*.54f,16,sub,StringAlignmentNear,false);
    Text(g,value,x+.54f*w,y,.46f*w,16,color,StringAlignmentFar);
}
inline void Paint(Graphics& g,const View& v,const State& health,const CrewMetabolism::State& fitness,bool woman){
    const auto state=g.Save();
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    LinearGradientBrush shell(Point(0,0),Point(width,height),Color(253,10,22,36),Color(252,5,13,24));
    SuitPanel::Round(g,{1,1,width-2,height-2},20,shell,Color(79,111,131));
    Box(g,{23,18,42,42},12,Color(21,65,73));
    Box(g,{41,27,6,24},1,cyan);Box(g,{32,36,24,6},1,cyan);
    Text(g,L"Crew health",80,38,225,27,white);
    const auto warning=Wide(health.Warning());
    const bool stable=warning==L"Stable";
    const Color signal=health.Dead() || health.Unconscious() || health.InternalBleeding()>.01 ||
                       health.Health()<.35?red:stable?cyan:amber;
    if(health.Unconscious() || health.Stunned() || health.Dead()){
        std::wstring status=Wide(health.Cause());
        const double wait=health.RecoverySeconds();
        if(wait>0)status+=L"    /    Recovery "+Countdown(wait);
        Text(g,status,292,37,352,16,signal,StringAlignmentFar);
    }
    Box(g,{667,19,245,38},10,Fade(signal,20),Fade(signal,75));
    Box(g,{684,34,8,8},4,signal);
    Text(g,warning,704,37,195,16,signal);
    Box(g,buttons[2],8,v.hot==close?frame:surface,frame);
    Text(g,L"\u00d7",929,36,47,25,v.hot==close?cyan:white,StringAlignmentCenter);

    Box(g,{20,80,258,309},15,surface,frame);
    Text(g,L"VITAL SIGNS",40,108,204,14,sub);
    Text(g,Percent(health.Health()),39,149,132,42,Risk(1-health.Health()));
    // A segmented readout follows actual remaining health.
    for(int i=0;i<12;++i){
        const float h=8.f+1.8f*i;
        Box(g,{164.f+8*i,162.f-h,5,h},1,i<health.Health()*12?Risk(1-health.Health()):frame);
    }
    Meter(g,40,189,218,L"Blood volume",health.Blood(),health.Blood()<.35?red:health.Blood()<.99?amber:cyan);
    Meter(g,40,228,218,L"Hypoxia",health.Hypoxia(),health.Hypoxia()>=.32?red:Risk(health.Hypoxia()));
    Meter(g,40,267,218,L"Pain",health.Pain(),Risk(health.Pain()));
    Meter(g,40,306,218,L"Morphine",health.Morphine(),health.Morphine()>.6?red:cyan);
    Meter(g,40,345,218,L"Toxicity",health.Toxicity(),health.Toxicity()>=.48?red:Risk(health.Toxicity()));
    Box(g,{20,401,258,217},15,surface,frame);
    Text(g,L"FITNESS",40,429,210,14,sub);
    auto kcal=[](double energy){return std::to_wstring(std::llround(energy))+L" kcal";};
    Reading(g,40,458,218,L"Energy stored",kcal(fitness.Energy()),white);
    Reading(g,40,485,218,L"Energy used",kcal(fitness.Burned()),white);
    Reading(g,40,512,218,L"Conditioning",Percent(fitness.Fitness()),cyan);
    Reading(g,40,539,218,L"Cold exposure",Percent(fitness.Cold()),fitness.Cold()>.35?amber:cyan);
    Reading(g,40,566,218,L"Bone density",Percent(health.BoneDensity()),health.BoneDensity()<.70?amber:cyan);
    Reading(g,40,593,218,L"Fatigue",Percent(health.Fatigue()),health.Fatigue()>.8?amber:cyan);

    Scan(g,v,health,woman);
    Box(g,{702,80,278,309},15,surface,frame);
    const int id=std::clamp(v.selected,0,count-1);
    const auto& part=health[id];
    const double level=part.Severity();
    const auto accent=part.missing?lost:Risk(level);
    Text(g,L"SELECTED REGION",722,108,200,14,sub);
    Text(g,Wide(CrewHealth::Name(id)),722,147,238,24,white);
    const auto status=part.missing?L"Missing":part.fractured?L"Fracture":level>=.55?L"Severe injury":
                      level>.001?L"Injured":L"Healthy";
    Box(g,{722,176,8,8},4,accent);
    Text(g,status,739,179,214,16,accent);
    Meter(g,722,216,238,L"Blunt trauma",part.trauma,Risk(part.trauma));
    Meter(g,722,264,238,L"Puncture",part.puncture,Risk(part.puncture));
    Meter(g,722,312,238,L"Internal bleeding",part.bleeding,Risk(part.bleeding));
    Reading(g,722,360,238,L"Bone",part.missing?L"Missing":part.fractured?L"Fractured":L"Intact",
            part.missing?lost:part.fractured?red:white);

    Box(g,{702,401,278,217},15,surface,frame);
    Text(g,L"WHOLE BODY",722,429,232,14,sub);
    Reading(g,722,458,238,L"Blood loss",Percent(health.BloodLoss()),Risk(health.BloodLoss()));
    Reading(g,722,485,238,L"Active bleeding",Percent(health.InternalBleeding()),Risk(health.InternalBleeding()));
    const auto broken=health.FractureCount(),missing=health.MissingCount();
    Reading(g,722,512,238,L"Fractures",std::to_wstring(broken),broken?red:white);
    Reading(g,722,539,238,L"Missing regions",std::to_wstring(missing),missing?lost:white);
    Reading(g,722,566,238,L"Mobility",Percent(health.SpeedScale()),health.SpeedScale()<.8?amber:cyan);
    Reading(g,722,593,238,L"Alcohol effect",Percent(health.Alcohol()),health.Alcohol()>.55?amber:cyan);

    Box(g,{20,632,960,60},12,Color(15,34,49),frame);
    Text(g,Guidance(health),40,661,725,16,white,StringAlignmentNear,false);
    SuitPanel::Key(g,L"H",813,662);Text(g,L"or",844,661,26,15,sub);
    SuitPanel::Key(g,L"Esc",867,662,false,38);Text(g,L"Close",916,661,53,15,sub);
    g.Restore(state);
}
}
