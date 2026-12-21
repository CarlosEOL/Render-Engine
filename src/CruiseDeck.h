#pragma once
#include "GrandDeck.h"
#include "CruiseLowerLayout.h"
#include "CruiseLivingLayout.h"
#include "CruiseGunneryLayout.h"

// The promenade is the interchange between the two vertical lift banks.
// Heights and deck numbers are also used for networked chair/bed anchors.
namespace CruiseDeck {
struct Level {
    const char* name;
    float floor,ceiling,width,aft,fore;
};
inline constexpr Level levels[]={
    {},
    {"1  Flight & navigation",GrandDeck::floor,GrandDeck::ceiling,GrandDeck::bridgeWidth,-14.3f,15.8f},
    {"2  Gunnery & analytics",16.55f,19.84f,9.50f,-13,16},
    {"3  Officers & crew",12.65f,15.94f,10.8f,-13,24},
    {"4  Pool, dining & suites",8.20f,11.65f,11.5f,-18,106},
    {"5  Engineering & guests",5.22f,7.85f,6,-10.72f,2},
    {"6  Reception & garage",2.30f,4.93f,6,-10.72f,2},
    {"7  Loading",CargoDeck::flightFloor,1.5f,20,-59,3}
};
// Physical decks run down from the bridge. The passenger panel counts up
// from reception, independently of the command and cargo lift controls.
inline constexpr float passengerZ=.05f;
inline constexpr glm::vec2 publicLanding(0,1.61f);
inline constexpr bool PassengerStop(int d){return d>=3 && d<=6;}
inline constexpr const char* FloorName(int d){
    return d==6?"L  Lobby":d==5?"1  Engineering":d==4?"2  Promenade":d==3?"3  Crew & boardroom":"";
}
inline constexpr glm::vec3 Panel(int d){return {.90f,levels[d].floor+1.34f,passengerZ};}
inline constexpr float PanelRow(int d){return .30f-.20f*(d-3);}
inline bool PassengerWall(glm::vec2 p){
    const auto edge=glm::vec2(std::abs(p.x)-.97f,std::max(std::abs(p.y-passengerZ)-.96f,0.f));
    return glm::dot(edge,edge)<.35f*.35f;
}
inline constexpr bool Intermediate(int d){return d==2 || d==3 || d==5 || d==6;}
inline constexpr float GalleryRadius(int d){return d==3?CruiseLiving::cornerR:1.64f;}
inline int At(float y){
    for(int d=1;d<=6;++d)if(y>=levels[d].floor-.05f)return d;
    return 7;
}
inline constexpr float stairX=4.85f,stairHalf=.92f,top=-4.70f,bottom=.62f;
inline bool Stairs(glm::vec2 p){
    return std::abs(std::abs(p.x)-stairX)<stairHalf && p.y>=top && p.y<=bottom;
}
inline float StepHeight(float z){
    return glm::mix(levels[6].floor,levels[5].floor,glm::clamp((bottom-z)/(bottom-top),0.f,1.f));
}
inline bool Clear(int d,glm::vec2 p){
    const auto& l=levels[d];
    if(std::abs(p.x)>l.width-.35f || p.y<l.aft+.35f || p.y>l.fore-.35f)return false;
    if(PassengerStop(d) && PassengerWall(p))return false;
    if(d==2 || d==3){
        const float r=GalleryRadius(d);
        const auto corner=glm::clamp(p,glm::vec2(r-l.width,l.aft+r),glm::vec2(l.width-r,l.fore-r));
        if(glm::distance(p,corner)>r-.35f)return false;
    }
    const float half=d>=5?1.01f:.86f;
    const auto offset=glm::abs(p-glm::vec2(0,d>=5?-2.5f:GrandDeck::origin));
    if(glm::length(offset-glm::vec2(half))<.34f)return false;
    if(d==2)return CruiseGunnery::Clear(p);
    if(d==3)return CruiseLiving::Clear(p);
    if(Stairs(p))return std::abs(std::abs(p.x)-stairX)<stairHalf-.25f;
    return CruiseLower::Clear(d,p);
}
inline float Surface(int d,glm::vec2 p){
    if(d>=5 && Stairs(p))return StepHeight(p.y);
    return levels[d].floor+(d==2?CruiseGunnery::Height(p):0.f);
}

// Shared by projectile traces and ship contacts. The superstructure narrows
// aft of the bridge, and the highest points are the two small gun optics.
template<class Visit>
inline void ExteriorBoxes(Visit box){
    const auto section=[&](double width,double low,double high,double aft,double fore){
        box(glm::dvec3(0,(low+high)*.5,(aft+fore)*.5),glm::dvec3(width,(high-low)*.5,(fore-aft)*.5));
    };
    for(const int d:{6,5,3,2}){
        const auto& level=levels[d];
        section(level.width+.2,level.floor-.34,level.ceiling+.34,level.aft-.2,level.fore+.2);
    }
    constexpr double base=GrandDeck::floor-.61,roof=GrandDeck::floor+3.85;
    constexpr double wall=GrandDeck::origin+GrandDeck::bulkhead,curve=GrandDeck::origin+GrandDeck::sideEnd;
    section(GrandDeck::width+.56,base,roof,GrandDeck::origin-GrandDeck::aft-.28,wall);
    section(GrandDeck::bridgeWidth+.31,base,roof,wall-.25,curve);
    constexpr double bend=1.570796326795/4;
    for(int i=0;i<4;++i){
        section(GrandDeck::bridgeWidth*std::cos((i+.5)*bend)+.3,base,roof,
            curve+(GrandDeck::bowDepth+.27)*std::sin(i*bend),
            curve+(GrandDeck::bowDepth+.27)*std::sin((i+1)*bend));
    }
    for(int i=0;i<2;++i){
        const auto optic=glm::dvec3(CruiseGunnery::Gun(i));
        box(optic-glm::dvec3(0,.57,0),glm::dvec3(.52,.34,.52));
        box(optic,glm::dvec3(.26));
    }
}
}
