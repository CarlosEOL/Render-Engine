#pragma once
#include "LuxuryLayout.h"
#include "PilotSeat.h"
#include "CargoDeck.h"
#include <glm/glm.hpp>
#include <cmath>

// Upper salon coordinates are in ship metres. The furniture, seat claims
// and cabin controller all use the same plan.
namespace GrandDeck {
using V=glm::vec3;
constexpr float floor=20.45f,ceiling=23.65f,origin=-6.f;
// Keep the sky lift, staterooms and aft bulkhead in place. Only the bow
// projects beyond the original promenade, into the dedicated wheelhouse.
constexpr float width=7.2f,bridgeWidth=11.6f,aft=8.3f,bow=21.8f;
constexpr float bulkhead=8.52f,portalHalf=1.68f,wallDepth=.20f;
constexpr float bowDepth=6.30f,sideEnd=bow-bowDepth;
constexpr float chartX=0,chartZ=18.15f,chartRadius=1.f,globeY=1.f,globeRadius=.47f;
inline float WindowZ(float x){
    const float u=x/bridgeWidth;
    return sideEnd+bowDepth*std::sqrt(glm::max(0.f,1-u*u));
}
inline bool Inside(glm::vec2 p){
    p.y-=origin;
    return p.y>=-aft && std::abs(p.x)<=(p.y<bulkhead?width:bridgeWidth) && p.y<=WindowZ(p.x);
}
constexpr float boardX=-3.91f,boardAft=-3.64f,boardFore=4.10f,chairOffset=1.42f;
constexpr float spaX=4.4f,spaZ=-4.92f;
constexpr float fridgeX[2]={-6.54f,-5.43f},fridgePanel=.515f;
constexpr float barX=-4.50f,barPitch=.23f;
constexpr int barCount=12;
// The cold cabinets sit behind the counter. Project onto the aisle rather
// than admitting hands from outside the hull or across the serving island.
inline int Fridge(glm::vec2 feet){
    if(feet.y<origin-6.64f || feet.y>origin-5.94f)return -1;
    const int i=feet.x<(fridgeX[0]+fridgeX[1])*.5f?0:1;
    return std::abs(feet.x-fridgeX[i])<=.56f?i:-1;
}
inline glm::vec2 FridgeTravel(glm::vec2 current,unsigned mask,float dt){
    const glm::vec2 goal(float(mask&1u),float((mask>>1)&1u));
    const float step=glm::clamp(dt/.62f,0.f,1.f);
    return current+glm::clamp(goal-current,-step,step);
}
constexpr float tubHalf=1.88f,rimHalf=.14f,entryHalf=.88f;
constexpr float tubEntry=spaX-tubHalf,stepRun=.31f,stepRise=.165f;
constexpr float railOffset=entryHalf-.102f,railReach=rimHalf+2.5f*stepRun,railRadius=.032f;
// Four shallow steps up to the coping, then down into the shower basin.
inline float SpaHeight(glm::vec2 feet){
    const auto x=std::abs(feet.x-tubEntry);
    const auto z=std::abs(feet.y-origin-spaZ);
    if(z>entryHalf || x>=rimHalf+3*stepRun)return 0;
    if(x<=rimHalf)return 4*stepRise;
    return stepRise*(3-std::floor((x-rimHalf)/stepRun));
}
constexpr float chairReach=1.68f;
constexpr int officeSeats=4,seatCount=officeSeats+3;
constexpr float benchZ=spaZ-1.275f,tvZ=-2.164f,tvHeight=1.65f,tvWidth=4.40f;
constexpr V television{spaX,floor+tvHeight,origin+tvZ};
constexpr V showerValve{spaX+tubHalf-.176f,floor+.968f,origin+spaZ};
constexpr V showerPlate{spaX,floor+2.95f,origin+spaZ};
constexpr float waterHeight=.53f,nozzleSpacing=.15f;
constexpr int nozzleRadius=7;
inline bool InSpa(glm::vec2 p){
    return p.x>1.18f && p.x<width && p.y<origin-2.08f && p.y>origin-aft;
}
constexpr float bedX=2.54f,bedZ=origin+.26f;
constexpr float bedroomDoor=2.94f,doorHalf=.78f;
constexpr float helmX=4.50f,helmZ=14.60f,deskHalfWidth=1.50f,deskHalfDepth=.60f;
constexpr float wingSin=.28f,wingCos=.96f;
// Reflect the two splayed workstations into the same local frame.
inline glm::vec2 WingPoint(glm::vec2 p){
    const float x=std::abs(p.x)-helmX,z=p.y-helmZ;
    return {wingCos*x-wingSin*z,wingSin*x+wingCos*z};
}
constexpr float DeskCurve(float x){return -.072f*x*x;}
constexpr float captainZ=helmZ-1.39f;
// Put the upper helm in the same local frame as the lower docking seat.
// The chair, grip targets and flight displays all move together.
constexpr V helmOffset{0,floor-CargoDeck::flightFloor,origin+captainZ-PilotSeat::eye.z};
constexpr float helmStand=helmOffset.z+PilotSeat::stand;
inline bool AtChair(glm::vec2 p){
    const float z=p.y-helmOffset.z;
    return std::abs(p.x)<.78f && z>.29f && z<=PilotSeat::rearClearance+.001f;
}
// Four independent stations on the forward promenade. The same footprint
// drives the meshes, the suit sweep and the host's reach checks.
struct GameStation {
    float x,z,hx,hz;
    float Distance(glm::vec2 p)const{
        return glm::length(glm::max(glm::abs(p-glm::vec2(x,origin+z))-glm::vec2(hx,hz),glm::vec2(0)));
    }
};
inline constexpr GameStation stations[]={{-5.33f,5.91f,1.04f,.63f},{5.33f,6.05f,1.04f,.63f},
                                         {-1.48f,boardFore+.47f,.397f,.33f},{-2.48f,boardFore+.47f,.397f,.33f}};
inline int Station(V pelvis){
    if(std::abs(pelvis.y-floor-.88f)>.67f)return -1;
    float nearest=1.17f;
    int result=-1;
    for(int i=0;i<4;++i){
        const auto& s=stations[i];
        if(i>=2 && (pelvis.z<origin+s.z+s.hz || pelvis.z>=origin+s.z+1.45f || std::abs(pelvis.x-s.x)>.64f))continue;
        if(i<2 && std::abs(pelvis.x)<3.47f)continue;
        const float d=s.Distance({pelvis.x,pelvis.z});
        if(d>=.36f && d<nearest){result=i;nearest=d;}
    }
    return result;
}
constexpr V Seat(int i){
    if(i>=officeSeats)return {spaX+.87f*(i-officeSeats-1),floor+.60f,origin+benchZ};
    return {boardX+(i%2?chairOffset:-chairOffset),floor+.6f,origin+(i<2?-1.16f:1.16f)};
}
constexpr float Facing(int i){return i>=officeSeats?0.f:i%2?-1.5707963f:1.5707963f;}
constexpr V Stand(int i){
    auto p=Seat(i);
    if(i>=officeSeats){p.z=origin+spaZ;p.x=glm::max(p.x,3.83f);}
    else p.z+=i<2?-1.12f:1.12f;
    p.y=floor;return p;
}
inline bool Controls(glm::vec2 p){
    p.y-=origin;
    if(std::abs(p.x)<.88f)return p.y>=helmZ-1.82f && p.y<helmZ-deskHalfDepth;
    const auto q=WingPoint(p);
    const float z=q.y-DeskCurve(q.x);
    return std::abs(q.x)<=deskHalfWidth && z>=-1.82f && z< -deskHalfDepth;
}
inline bool CanStand(glm::vec2 p,int leavingChair=-1){
    p.y-=origin;
    const float limit=p.y>=bulkhead?bridgeWidth:width;
    if(std::abs(p.x)>limit-.49f || p.y>bow-.46f || p.y<.46f-aft)return false;
    auto blocked=[&](float x,float z,float w,float d){
        const auto q=glm::max(glm::abs(p-glm::vec2(x,z))-glm::vec2(w,d),glm::vec2(0));
        return glm::dot(q,q)<.41f*.41f;
    };
    // Both aisles beside the centre helm lead to the forward chart gallery.
    if(p.y>bulkhead-1.f){
        const float sideHalf=(bridgeWidth-portalHalf)*.5f;
        if(p.y>sideEnd-.49f && p.y>WindowZ(std::abs(p.x)+.32f)-.49f)return false;
        if(glm::distance(p,glm::vec2(chartX,chartZ))<chartRadius+.41f)return false;
        if(std::abs(p.x)<.88f && p.y>helmOffset.z-origin+PilotSeat::rearClearance && p.y<helmZ)return false;
        if(blocked(std::copysign(portalHalf+sideHalf,p.x),bulkhead,sideHalf,wallDepth) ||
           blocked(0,helmZ,1.12f,deskHalfDepth))return false;
        auto q=WingPoint(p);
        q.y-=DeskCurve(glm::clamp(q.x,-deskHalfWidth,deskHalfWidth));
        q=glm::max(glm::abs(q)-glm::vec2(deskHalfWidth,deskHalfDepth),glm::vec2(0));
        if(glm::dot(q,q)<.43f*.43f)return false;
        if(p.y>=bulkhead)return true;
    }
    // Boardroom, serving bar and cold cabinets. The centre opening faces the lift.
    for(float wall:{boardAft,boardFore}){
        const float half=.5f*(std::abs(wall)-1.01f);
        if(blocked(-3.89f,wall,3.31f,.09f) || blocked(-.66f,wall-std::copysign(half,wall),.08f,half) ||
           blocked(-4.13f,wall-std::copysign(.12f,wall),1.735f,.06f))return false;
    }
    if(blocked(boardX,0,.69f,1.79f) || blocked(-4.16f,-7.665f,2.98f,.62f) ||
       blocked(-5.96f,-4.39f,1.2f,.46f))return false;
    for(int i=0;i<officeSeats;++i){
        if(i==leavingChair)continue;
        const V seat=Seat(i);
        if(glm::distance(p,glm::vec2(seat.x,seat.z-origin))<1.035f)return false;
    }
    // The walls flank an open entry aligned with the steps into the bath.
    if(blocked(spaX,tvZ,tvWidth*.5f+.06f,.046f) || blocked(spaX,benchZ,1.28f,.314f))return false;
    if(blocked(4.11f,-1.99f,3.09f,.09f) || blocked(1.1f,-2.55f,.08f,.56f) ||
       blocked(1.1f,-7.28f,.08f,1.02f) || blocked(spaX+tubHalf,spaZ,rimHalf,tubHalf))return false;
    for(float side:{-1.f,1.f}){
        if(blocked(spaX,spaZ+side*tubHalf,tubHalf+rimHalf,rimHalf) ||
           blocked(tubEntry,spaZ+side*(entryHalf+tubHalf)*.5f,rimHalf,(tubHalf-entryHalf)*.5f) ||
           blocked(tubEntry,spaZ+side*railOffset,railReach+railRadius,railRadius))return false;
    }
    // Turn in from the passage at the foot of the privacy screen. The
    // wardrobe is against the shared spa wall, clear of the bedside aisle.
    if(blocked(4.11f,3.95f,3.09f,.09f) ||
       blocked(1.1f,(bedroomDoor-doorHalf-1.9f)*.5f,.10f,(bedroomDoor-doorHalf+1.9f)*.5f) ||
       blocked(1.1f,(bedroomDoor+doorHalf+3.95f)*.5f,.10f,(3.95f-bedroomDoor-doorHalf)*.5f) ||
       blocked(bedX,bedZ-origin,LuxuryMesh::berthHalfLength,LuxuryMesh::berthHalfWidth) ||
       blocked(bedX-.198f,bedZ-origin+1.32f,.954f,.064f) ||
       blocked(1.76f,-1.42f,.48f,.355f) || blocked(5.43f,-1.56f,1.36f,.36f))return false;
    for(auto& s:stations)if(blocked(s.x,s.z,s.hx,s.hz))return false;
    return true;
}

// Test the requested bearing first. Where a table, wall or another suit
// blocks the step, search either side for the nearest clear bearing.
template<class Clear>
inline bool ChairExit(int chair,V look,V& place,Clear clear){
    const auto pivot=Seat(chair);
    const glm::vec2 from(pivot.x,pivot.z);
    const float yaw=std::atan2(look.x,look.z);
    for(int k=0;k<48;++k){
        const float angle=yaw+(k%2?1.f:-1.f)*float((k+1)/2)*.130899694f;
        const auto travel=glm::vec2(std::sin(angle),std::cos(angle))*1.10f;
        const auto goal=from+travel;
        if(!CanStand(goal) || !clear(from,goal))continue;
        bool path=true;
        for(int j=1;j<11;++j){
            if(!CanStand(from+travel*(j*.1f),chair)){path=false;break;}
        }
        if(path){place={goal.x,floor,goal.y};return true;}
    }
    return false;
}
}
