#pragma once
#include "EnduranceEva.h"

// Positions are in the parent craft's local metres. Both the rendered
// reader and its interaction target follow this same rigid frame.
namespace ShipReaders {
struct Panel {
    glm::vec3 center,right,up,normal;
    glm::mat4 Transform()const{
        return {glm::vec4(right,0),glm::vec4(up,0),glm::vec4(normal,0),glm::vec4(center,1)};
    }
    glm::vec3 Face()const{return center+.045f*normal;}
};

inline constexpr Panel Aft(glm::vec3 center){
    return {center,{-1,0,0},{0,1,0},{0,0,-1}};
}

inline constexpr Panel Hull(bool inside){
    // All seven deployable hulls use the Explorer pressure hatch. Fit
    // beneath the keypad on the fixed jamb, clear of both leaf tracks.
    if(inside)return {{1.075f,-.11f,-4.655f},{1,0,0},{0,1,0},{0,0,1}};
    return Aft({1.34f,-.594f,-4.95f});
}

inline constexpr Panel Cargo(){
    // The hinge housing stays outside the 38 m gate's swept rectangle.
    return Aft({19.578f,-1.51f,-59.572f});
}

inline Panel EnduranceDeck(float side=1.f){
    // Astronauts approach the ring hatch facing radially inward. Place
    // the reader and entry display on opposite sides of the pull bar.
    const auto up=EnduranceEva::Forward(),normal=EnduranceEva::Up();
    const auto right=glm::cross(up,normal);
    return {EnduranceEva::Hatch()+(.29f*side)*right-.03f*normal,right,up,normal};
}

// Ranger's outer reader sits in the aft docking recess beside the glass.
// Both cabin views have the same rear bulkhead in pilot-relative metres.
inline constexpr Panel Ranger(){return Aft({.55f,.07f,-.76f});}
inline constexpr Panel EnduranceInterior(){return Aft({.75f,.43f,2.175f});}
inline constexpr Panel RangerInterior(){return EnduranceInterior();}

// Use the suit's pelvis, never the camera. The signed distance also
// prevents using a reader from behind a closed bulkhead.
inline bool WithinReach(glm::vec3 pelvis,const Panel& panel){
    const auto delta=pelvis-panel.Face();
    constexpr float reach=2.15f;
    return glm::dot(delta,panel.normal)>0 && glm::dot(delta,delta)<=reach*reach;
}
inline bool WithinReach(glm::vec3 pelvis,bool carrier){
    return WithinReach(pelvis,Hull(false)) || WithinReach(pelvis,Hull(true)) ||
           (carrier && WithinReach(pelvis,Cargo()));
}
}
