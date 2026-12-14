#pragma once
#include <glm/glm.hpp>
#include <cmath>

// Upper salon coordinates are in ship metres. The furniture, seat claims
// and cabin controller all use the same plan.
namespace GrandDeck {
using V=glm::vec3;
constexpr float floor=12.65f,ceiling=15.85f,origin=-6.f;
constexpr float width=7.2f,length=8.3f;
constexpr float boardX=-4.f,spaX=3.15f,spaZ=-5.55f;
constexpr float chairReach=1.68f;
constexpr V Seat(int i){
    return {boardX+(i%2?1.64f:-1.64f),floor+.6f,origin+(i<2?-1.16f:1.16f)};
}
constexpr float Facing(int i){return i%2?-1.5707963f:1.5707963f;}
constexpr V Stand(int i){
    auto p=Seat(i);p.z+=i<2?-1.12f:1.12f;p.y=floor;return p;
}
inline bool Controls(glm::vec2 p){
    p.y-=origin;
    return p.y>=5.14f && p.y<6.52f &&
        (std::abs(p.x)<1.12f || std::abs(std::abs(p.x)-2.86f)<1.12f);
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
    for(int i=0;i<4;++i){
        const V seat=Seat(i);
        if(glm::distance(p,glm::vec2(seat.x,seat.z-origin))<1.035f)return false;
    }
    // Spa entry from the centre aisle. The shower entrance faces forward.
    if(blocked(4.11f,-1.99f,3.09f,.09f) || blocked(1.1f,-2.55f,.08f,.56f) ||
       blocked(1.1f,-6.96f,.08f,1.34f) || glm::distance(p,glm::vec2(spaX,spaZ))<1.88f ||
       blocked(5.18f,-7.19f,.052f,1.09f) || blocked(6.16f,-7.99f,.99f,.26f))return false;
    if(blocked(6.45f,.76f,.72f,2.02f) || blocked(4.2f,.76f,.66f,1.29f) ||
       blocked(4.35f,3.1f,1.98f,.57f))return false;
    for(float x:{-2.86f,0.f,2.86f})if(blocked(x,6.96f,1.24f,.61f))return false;
    return true;
}
}
