#pragma once
#include "Multiplayer.h"
#include <cmath>

namespace CargoDeck {
inline constexpr float halfWidth=20,front=-11,rear=-59,floor=-1.65f,rampLength=12,rampWidth=38;
inline constexpr double ground=-2.25;
inline constexpr float landing=-9.67f,threshold=-4.8f,flightFloor=-1.05f;
inline constexpr float passageSlope=(flightFloor-floor)/(threshold-front);
inline float Passage(float z){
    return glm::mix(floor,flightFloor,glm::clamp((z-front)/(threshold-front),0.f,1.f));
}
// rampLength is the horizontal footprint used by collision. The rigid
// gate needs the sloping length to meet the ground at exactly that point.
inline float GateLength(){return std::hypot(rampLength,float(ground)-floor);}
inline float GateAngle(float opening){
    const float lowered=std::atan2(float(ground)-floor,rampLength);
    return glm::mix(1.57079633f,lowered,glm::smoothstep(0.f,1.f,opening));
}
// Reach is measured from the hangar, not the flight deck 59 m forward.
// Allow a suit to stand beyond the ramp toe or beside either hinge.
inline bool NearGate(glm::dvec3 p){
    return std::abs(p.x)<=halfWidth+1.7 && p.y>ground-1. && p.y<floor+GateLength()+1. &&
           p.z>=rear-rampLength-4. && p.z<=rear+3.5;
}
inline bool InGateSweep(glm::dvec3 p,glm::dvec3 extent){
    if(std::abs(p.x)>rampWidth*.5+extent.x || p.z-extent.z>rear || p.y+extent.y<ground-.15)return false;
    const double aft=std::max(0.,rear-p.z-extent.z);
    const double high=std::max(0.,p.y-extent.y-floor);
    return std::hypot(aft,high)<=rampLength+.15;
}
inline bool SuitInSweep(glm::dvec3 pelvis){
    return InGateSweep(pelvis,{.42,1.,.42});
}
inline bool Inside(glm::dvec3 p,double margin=0){
    return std::abs(p.x)<=halfWidth-margin && p.z>=rear+margin && p.z<=front-margin;
}
inline double Level(glm::dvec3 p){
    if(p.z<rear)return glm::mix(double(floor),ground,glm::clamp((rear-p.z)/rampLength,0.,1.));
    if(std::abs(p.x)<=2. && p.z>front)return Passage(float(p.z));
    return floor;
}
inline bool OnRamp(glm::dvec3 p){
    return std::abs(p.x)<=rampWidth*.5 && p.z>=rear-rampLength && p.z<rear;
}
inline bool Supported(const Multiplayer::ShipState& s,glm::dvec3 world,double& height){
    if(!s.carrier || s.health<=0)return false;
    const glm::dmat3 axes(s.axes);
    auto p=glm::transpose(axes)*(world-s.position);
    if(!Inside(p) && !(s.cargoOpen && OnRamp(p)) &&
       !(std::abs(p.x)<=2. && p.z>front && p.z<=-5.))return false;
    p.y=Level(p);
    height=glm::length(s.position+axes*p);
    return true;
}
}
