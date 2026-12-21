#pragma once
#include "WayfarerLayout.h"
#include <array>

// Ship metres, looking towards +Z. The lift, outer walls and stair openings
// are part of the pressure hull. Keep their tests separate from furniture.
namespace CruiseLower {
using Wayfarer::Rooms::Footprint;
inline constexpr float guestFloor=5.22f,lobbyFloor=2.30f,headroom=2.63f,clearance=.35f;
inline constexpr int beds=2;
inline constexpr Footprint mattress{3.88f,-8.65f,2.12f,2.70f};
inline constexpr glm::vec3 Bed(int i){
    return {i?mattress.x:-mattress.x,guestFloor+Wayfarer::Rooms::quilt,mattress.z};
}
inline constexpr glm::vec3 displayCenter{2.78f,guestFloor+1.53f,-4.31f};
inline constexpr glm::vec2 displayHalf{.785f,.445f};
inline constexpr glm::vec2 core{2.87f,-1.12f};
inline constexpr float radius=.728f;
inline constexpr Footprint console{displayCenter.x,-4.31f,1.80f,.46f},
    workshop{2.86f,-4.12f,1.68f,.84f},cargo{3.21f,-1.36f,.99f,3.28f},
    utility{2.84f,1.55f,1.74f,.74f};
// The door to each bedroom faces the shared landing. The last 2.05 m
// from the mattress centre is the normal approach for both pillow slots.
inline constexpr Footprint partition{1.84f,-8.424f,.148f,4.468f},
    head{3.88f,-10.31f,3.75f,.686f},locker{5.52f,-8.14f,.72f,2.50f},
    jambL{2.33f,-6.19f,1.128f,.16f},jambR{5.40f,-6.19f,1.06f,.16f},
    serviceWall{3.78f,-1.51f,.104f,5.98f};
inline constexpr glm::vec2 rotunda{0,-6.94f};
inline constexpr float sweep=1.065f,deskInner=1.53f,deskOuter=2.18f,plinth=.63f;
inline constexpr glm::vec2 palm{2.95f,-2.42f},tea{4.31f,-7.19f};
inline constexpr float potRadius=.48f,teaRadius=.54f;
inline constexpr Footprint Chair(float end){
    return {tea.x,tea.y+end*1.233f,1.13f,1.03f};
}
inline bool Clear(int deck,glm::vec2 p){
    const bool workshopSide=p.x<0;
    p.x=std::abs(p.x);
    if(deck==5){
        if(p.y<-5.75f){
            for(auto f:{partition,head,mattress,locker,jambL,jambR})
                if(f.blocks(p))return false;
            return true;
        }
        if(serviceWall.blocks(p) || utility.blocks(p))return false;
        if(workshopSide)return !workshop.blocks(p) && !cargo.blocks(p);
        return !console.blocks(p) && glm::distance(p,core)>=radius+clearance;
    }
    if(deck!=6)return true;
    if(Chair(-1).blocks(p) || Chair(1).blocks(p) || glm::distance(p,palm)<potRadius+clearance ||
       glm::distance(p,tea)<teaRadius+clearance)return false;
    const auto v=p-rotunda;
    if(glm::length(v)<plinth+clearance)return false;
    // Nearest point on the annular desk, including the open ends. Staff
    // can walk behind the counter from the observation window.
    const float a=glm::min(sweep,std::atan2(v.x,v.y));
    const glm::vec2 n(std::sin(a),std::cos(a));
    return glm::length(v-n*glm::clamp(glm::dot(n,v),deskInner,deskOuter))>=clearance;
}
}
