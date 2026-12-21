#pragma once
#include <glm/glm.hpp>
#include <cmath>
#include <initializer_list>

namespace Wayfarer {
namespace Rooms {
// One half of the ship in deck coordinates. Dimensions include upholstered edges.
struct Footprint {
    float x,z,width,length;
    bool blocks(glm::vec2 p) const {
        auto d=glm::max(glm::abs(p-glm::vec2(x,z))-.5f*glm::vec2(width,length),glm::vec2(0));
        return glm::dot(d,d)<.35f*.35f;
    }
};
inline constexpr Footprint bulkhead{4.79f,-10.125f,6.38f,.25f};
inline constexpr Footprint screen{1.75f,-15.81f,.30f,4.36f};
inline constexpr Footprint jamb{1.75f,-11.11f,.30f,1.72f};
inline constexpr Footprint bed{4.86f,-16.35f,2.12f,2.70f};
inline constexpr float pillowSide=.49f,pillowZ=-17.19f,quilt=.698f+.135f*.5f;
inline constexpr Footprint head{4.86f,-17.49f,4.02f,.92f};
inline constexpr Footprint wardrobe{4.695f,-10.61f,3.93f,.72f};
inline constexpr Footprint desk{7.42f,-12.13f,.84f,2.66f};
inline constexpr Footprint counter{4.99f,-9.46f,5.08f,1.08f};
inline constexpr Footprint island{4.55f,-7.18f,4.20f,.94f};
inline constexpr Footprint sofa{4.42f,-3.65f,4.42f,1.11f};
inline constexpr Footprint chaise{6.10f,-1.72f,1.06f,2.75f};
inline constexpr Footprint table{3.97f,-1.48f,2.00f,1.06f};
inline constexpr Footprint bench{3.67f,2.02f,3.25f,1.04f};
inline constexpr Footprint tea{3.42f,3.90f,1.41f,.75f};
}
}

#include "PromenadeSuiteLayout.h"
#include "PromenadePoolLayout.h"
#include "PromenadeEngineeringLayout.h"
#include "PromenadeClubLayout.h"

namespace Wayfarer {

// The yachts carry their full beam forward to the start of a half-ellipse.
// Use its inset radii for suit/camera clearance and its skin for loose props.
inline constexpr float stern=-18.f,curveStart=2.2f;
inline constexpr float Beam(bool grand){return grand?11.5f:9.f;}
inline constexpr float loungeStart=1.f,loungeDepth=7.f;
inline constexpr float curveDepth=10.6f-curveStart;
inline float WindowZ(float x,bool grand=true){
    const float u=x/Beam(grand);
    return (grand?curveStart:loungeStart)+(grand?curveDepth:loungeDepth)*std::sqrt(glm::max(0.f,1.f-u*u));
}
namespace Promenade {
// Join the passage at +/-15 degrees on the lounge ellipse. Keep the
// threshold flush when changing the beam or the depth of the lounge.
inline constexpr int panes=48,opening=4;
inline constexpr float halfGate=Beam(true)*.258819045f,gateZ=curveStart+curveDepth*.965925826f;
inline constexpr float neck=12.f,flare=22.f,fore=94.f,bow=106.f;
inline constexpr float bay=12.f,seatX=7.54f,potX=4.16f,potRadius=.72f;
inline constexpr int bays=6;
// Keep all 24 seat claims stable while grouping tables in pairs at
// reception, the dining room and the observation lounge respectively.
inline constexpr float Centre(int i){return (i<2?28.f:i<4?56.f:88.f)+6.f*(i%2);}
inline constexpr Rooms::Footprint reception{3.63f,31.f,1.24f,3.38f};
inline constexpr Rooms::Footprint cellar{10.64f,59.f,.74f,3.20f};
inline float Width(float z){
    return glm::mix(halfGate,Beam(true),glm::smoothstep(neck,flare,z));
}
inline bool Inside(glm::vec2 p,float inset){
    // Evaluate the narrowest section under the suit in the throat and
    // match the elliptical observation windows at the far end.
    if(p.y<=fore)return std::abs(p.x)<=Width(p.y-inset)-inset;
    if(p.y>bow-inset)return false;
    const glm::vec2 uv(p.x/(Beam(true)-inset),(p.y-fore)/(bow-fore-inset));
    return glm::dot(uv,uv)<=1.f;
}
inline bool Clear(glm::vec2 p){
    if(!Engineering::Clear(p) || !Suites::Clear(p) || !Pool::Clear(p) || !Club::Clear(p) ||
       reception.blocks(p))return false;
    p.x=std::abs(p.x);
    if(cellar.blocks(p))return false;
    if(p.x<potX-potRadius-.35f)return true;
    int i=0;
    while(i<bays && std::abs(p.y-Centre(i))>2.54f)++i;
    if(i==bays)return true;
    p.y-=Centre(i);
    for(float z:{-1.65f,1.65f})
        if(Rooms::Footprint{seatX,z,3.28f,1.04f}.blocks(p))return false;
    if(Rooms::Footprint{seatX,0,1.94f,1.02f}.blocks(p))return false;
    return glm::length(p-glm::vec2(potX,0))>=potRadius+.35f;
}
}
inline constexpr float Bow(bool grand){return grand?Promenade::bow:loungeStart+loungeDepth;}
// Four chords approximate the rounded observation deck for both weapon
// traces and hull contact. Keep the lower helm clear under the floor.
template<class Visit>
inline void LoungeBoxes(Visit box){
    auto band=[&](float back,float front,float width){
        box(glm::dvec3(0,10.1,(front+back)*.5),glm::dvec3(width+.20,2.30,(front-back)*.5));
    };
    band(stern,loungeStart,Beam(false));
    for(int k=0;k<4;++k){
        constexpr float arc=.3926990817f;
        band(loungeStart+loungeDepth*std::sin(k*arc),loungeStart+loungeDepth*std::sin((k+1)*arc),
             Beam(false)*std::cos((k+.5f)*arc));
    }
}
inline bool InsideResidence(glm::vec2 p,bool grand,float inset=0){
    const float side=Beam(grand)-inset;
    if(std::abs(p.x)>side || p.y<stern+inset || p.y>Bow(grand)-inset)return false;
    if(!grand){
        if(p.y<=loungeStart)return true;
        const glm::vec2 uv(p.x/side,(p.y-loungeStart)/(loungeDepth-inset));
        return glm::dot(uv,uv)<=1.f;
    }
    if(p.y<=curveStart)return true;
    if(Promenade::Inside(p,inset))return true;
    if(p.y>Promenade::gateZ-inset)return false;
    const glm::vec2 uv(p.x/side,(p.y-curveStart)/(curveDepth-inset));
    return glm::dot(uv,uv)<=1.f;
}
inline Rooms::Footprint Divider(bool grand){
    auto f=Rooms::bulkhead;
    const float extension=Beam(grand)-(f.x+f.width*.5f)-.02f;
    f.width+=extension;
    f.x+=extension*.5f;
    return f;
}
inline bool CanStand(glm::vec2 p,bool grand=false){
    using namespace Rooms;
    if(!InsideResidence(p,grand,.42f+.35f))return false;
    if(grand && p.y>=Promenade::gateZ)return Promenade::Clear(p);
    p.x=glm::abs(p.x);
    if(p.x<=1.25f)return true;
    for(auto f:{Divider(grand),screen,jamb,bed,head,wardrobe,desk,counter,island,sofa,chaise,table,bench,tea})
        if(f.blocks(p))return false;
    // Projecting drawer pulls and the raised brass edge of the island.
    if(Footprint{counter.x,-8.873f,5.08f,.106f}.blocks(p) ||
       Footprint{island.x,-6.70f,4.20f,.04f}.blocks(p))return false;
    return true;
}
}
