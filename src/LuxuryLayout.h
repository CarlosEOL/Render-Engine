#pragma once
#include <glm/glm.hpp>

namespace LuxuryMesh {
inline constexpr float engineOffset=2.20f;
inline constexpr float wall=3.75f;
inline constexpr float berthX=-2.615f,berthZ=-3.27f;
inline constexpr float galleyX=3.27f,galleyZ=-3.19f;
inline constexpr float sofaX=3.16f,sofaZ=.02f,tableX=1.98f,tableZ=-.76f;

inline bool CanStand(glm::vec2 feet,bool nocturne){
    const float x=glm::abs(feet.x),z=feet.y;
    if(z< -4.48f)return x<=.70f;
    if(x>wall-.38f || z>2.18f)return false;
    // Keep the centre line clear through the two side consoles.
    if(z>.54f && x>.7f && x<1.73f)return false;
    auto overlaps=[&](float px,float pz,float w,float d){
        const auto delta=glm::max(glm::abs(feet-glm::vec2(px,pz))-glm::vec2(w,d),glm::vec2(0));
        return glm::dot(delta,delta)<.35f*.35f;
    };
    if(overlaps(berthX,berthZ,1.055f,.844f) || overlaps(-2.76f,-2.08f,.955f,.062f)
        || overlaps(galleyX,galleyZ,.423f,1.264f))return false;
    for(float s:{-1.f,1.f}){
        if(overlaps(sofaX*s,sofaZ,.50f,1.145f))return false;
        if(overlaps(s*tableX,tableZ,.28f,nocturne?.46f:.53f))return false;
    }
    return true;
}
}
