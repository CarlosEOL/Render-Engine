#pragma once
#include "LuxuryLayout.h"
#include <glm/glm.hpp>
#include <cmath>

// Upper salon coordinates are in ship metres. The furniture, seat claims
// and cabin controller all use the same plan.
namespace GrandDeck {
using V=glm::vec3;
constexpr float floor=12.65f,ceiling=15.85f,origin=-6.f;
constexpr float width=7.2f,length=8.3f;
constexpr float boardX=-4.f,spaX=4.4f,spaZ=-4.92f;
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
inline bool InSpa(glm::vec2 p){
    return p.x>1.18f && p.x<width && p.y<origin-2.08f && p.y>origin-length;
}
constexpr float bedX=2.54f,bedZ=origin+.26f;
constexpr float bedroomDoor=2.94f,doorHalf=.78f;
constexpr float helmX=1.54f,helmZ=6.96f,deskHalfWidth=1.50f,deskHalfDepth=.60f;
// Four independent stations on the forward promenade. The same footprint
// drives the meshes, the suit sweep and the host's reach checks.
struct GameStation {
    float x,z,hx,hz;
    float Distance(glm::vec2 p)const{
        return glm::length(glm::max(glm::abs(p-glm::vec2(x,origin+z))-glm::vec2(hx,hz),glm::vec2(0)));
    }
};
inline constexpr GameStation stations[]={{-5.33f,5.91f,1.04f,.63f},{5.33f,6.05f,1.04f,.63f},
                                         {-1.48f,3.69f,.397f,.33f},{-2.48f,3.69f,.397f,.33f}};
inline int Station(V pelvis){
    if(std::abs(pelvis.y-floor-.88f)>.67f)return -1;
    float nearest=1.17f;
    int result=-1;
    for(int i=0;i<4;++i){
        const auto& s=stations[i];
        if(i>=2 && (pelvis.z<origin+s.z+s.hz || pelvis.z>=origin+5.14f || std::abs(pelvis.x-s.x)>.64f))continue;
        if(i<2 && std::abs(pelvis.x)<3.47f)continue;
        const float d=s.Distance({pelvis.x,pelvis.z});
        if(d>=.36f && d<nearest){result=i;nearest=d;}
    }
    return result;
}
constexpr V Seat(int i){
    if(i>=officeSeats)return {spaX+.87f*(i-officeSeats-1),floor+.60f,origin+benchZ};
    return {boardX+(i%2?1.64f:-1.64f),floor+.6f,origin+(i<2?-1.16f:1.16f)};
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
    return p.y>=5.14f && p.y<helmZ-deskHalfDepth && std::abs(p.x)<helmX+deskHalfWidth;
}
inline bool CanStand(glm::vec2 p){
    p.y-=origin;
    if(std::abs(p.x)>width-.49f || std::abs(p.y)>length-.46f)return false;
    auto blocked=[&](float x,float z,float w,float d){
        const auto q=glm::max(glm::abs(p-glm::vec2(x,z))-glm::vec2(w,d),glm::vec2(0));
        return glm::dot(q,q)<.41f*.41f;
    };
    // Boardroom, serving bar and cold cabinets. The centre opening faces the lift.
    for(float s:{-1.f,1.f}){
        if(blocked(-3.89f,s*3.22f,3.31f,.09f) || blocked(-.66f,s*2.13f,.08f,1.12f))return false;
    }
    if(blocked(boardX,0,.69f,1.79f) || blocked(-4.16f,-7.71f,2.98f,.58f) ||
       blocked(-5.96f,-4.39f,1.2f,.46f))return false;
    for(int i=0;i<officeSeats;++i){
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
    for(float x:{-helmX,helmX})if(blocked(x,helmZ,deskHalfWidth,deskHalfDepth))return false;
    for(auto& s:stations)if(blocked(s.x,s.z,s.hx,s.hz))return false;
    return true;
}
}
