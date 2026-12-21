#pragma once
#include <glm/glm.hpp>
#include <initializer_list>

namespace LuxuryMesh {
inline constexpr float engineOffset=2.20f;
inline constexpr float wall=3.75f;
inline constexpr float berthX=-2.565f,berthZ=-3.40f;
inline constexpr float berthHalfWidth=1.24f,berthHalfLength=1.10f,berthPitch=.82f;
inline constexpr int berthSpots=3;
inline constexpr float BerthLane(int slot){return berthZ+(slot-1)*berthPitch;}
inline constexpr float galleyX=3.27f,galleyZ=-3.19f;
inline constexpr float sofaX=3.16f,sofaZ=.02f,tableX=1.98f,tableZ=-.76f;
// Interaction centres in metres above the salon floor. Both interior
// finishes use these same service positions, including the split tables.
inline constexpr glm::vec3 champagne{-tableX,.65f,tableZ+.221f};
inline constexpr glm::vec3 snacks{tableX,.585f,tableZ+.221f};
inline constexpr glm::vec3 soda{galleyX-.15f,1.055f,galleyZ+.256f};
inline constexpr glm::vec3 fountain{galleyX-.105f,1.23f,galleyZ-.226f};
// TeaTray and the utility shelves use hull space.
inline constexpr glm::vec3 decanter{2.46f,.213f,2.651f},confections{2.922f,.18f,2.651f};
inline constexpr glm::vec3 flask{-1.409f,.28f,-4.32f},provisions{-1.409f,.26f,-3.865f};
inline constexpr float suitRadius=.44f;
inline constexpr float teaShelfX=2.71f,teaShelfHalfWidth=.51f,teaShelfHalfDepth=.168f;
enum Serving { Flute, Strawberry, Macaron, Chocolate, Orange, Cola, Lime, DippedBerry,
               Tea, Praline, TrayMacaron, Water, Ration, ServingCount };

inline bool CanStand(glm::vec2 feet,bool nocturne){
    const float x=glm::abs(feet.x),z=feet.y;
    if(z< -4.48f)return x<=.70f;
    if(x>wall-.04f-suitRadius || z>2.18f)return false;
    // Keep the centre line clear through the two side consoles.
    if(z>.54f && x>.7f && x<1.73f)return false;
    auto overlaps=[&](float px,float pz,float w,float d){
        const auto delta=glm::max(glm::abs(feet-glm::vec2(px,pz))-glm::vec2(w,d),glm::vec2(0));
        return glm::dot(delta,delta)<suitRadius*suitRadius;
    };
    if(overlaps(berthX,berthZ,berthHalfLength,berthHalfWidth) || overlaps(-2.76f,-2.08f,.955f,.062f)
        || overlaps(galleyX,galleyZ,.423f,1.264f)
        || overlaps(teaShelfX,confections.z,teaShelfHalfWidth,teaShelfHalfDepth))return false;
    for(float s:{-1.f,1.f}){
        if(overlaps(sofaX*s,sofaZ,.50f,1.145f))return false;
        if(overlaps(s*tableX,tableZ,.28f,nocturne?.46f:.53f))return false;
    }
    return true;
}
}
