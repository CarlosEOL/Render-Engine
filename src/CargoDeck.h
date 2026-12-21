#pragma once
#include "Multiplayer.h"
#include <glm/gtc/quaternion.hpp>
#include <cmath>

namespace CargoDeck {
inline constexpr float halfWidth=20,front=-11,rear=-59,floor=-1.65f,rampLength=12,rampWidth=38;
inline constexpr double ground=-2.25;
inline constexpr float landing=-9.67f,threshold=-4.8f,flightFloor=-1.05f;
inline constexpr float railX=1.785f,railHalf=.04f;
inline constexpr float archWidth=1.844f,archSpring=1.08f,archRise=1.025f;
inline float PassageCeiling(float x){
    const float u=glm::min(1.f,std::abs(x)/archWidth);
    return archSpring+archRise*std::sqrt(1.f-u*u);
}
inline constexpr float passageSlope=(flightFloor-floor)/(threshold-front);
inline float Passage(float z){
    return glm::mix(floor,flightFloor,glm::clamp((z-front)/(threshold-front),0.f,1.f));
}
// The fixed leaf seats against the 7.82 m high stern header. Only the
// last section is stored in the leaf. Extend it after clearing the seal,
// then lift it flush with the tread. Reversing uses the same travel.
inline constexpr float leafLength=9.44f;
inline float GateLength(){return std::hypot(rampLength,float(ground)-floor);}
inline constexpr int toeTreads=5;
inline constexpr int toeVertices=24+6*(8*toeTreads+6+2);
inline glm::vec3 ToeOffset(float phase){
    const float slide=glm::smoothstep(.17f,.45f,phase);
    const float lift=glm::smoothstep(.45f,.5f,phase);
    return {0,-.048f*(1.f-lift),(GateLength()-leafLength)*(1.f-slide)};
}
inline constexpr float gateSeconds=5.5f;
inline float AdvanceGate(float phase,bool opening,float dt){
    return glm::clamp(phase+(opening?dt:-dt)/gateSeconds,0.f,1.f);
}
inline void AdvanceGate(Multiplayer::ShipState& ship,float dt){
    if(ship.cargoTravel)ship.SetGateOpening(AdvanceGate(ship.GateOpening(),ship.cargoOpen!=0,dt));
}
// The carrier and capital passenger decks close against a swept transom.
// Keep the hinge, toe and lowered slope common to every loading deck.
inline constexpr bool FairedRamp(unsigned variant){
    return variant==0 || Multiplayer::GrandYacht(variant);
}
inline constexpr float rake=.35f;
inline float GateAngle(float opening,unsigned variant){
    const float lowered=std::atan2(float(ground)-floor,rampLength);
    const float closed=1.57079633f-(FairedRamp(variant)?rake:0.f);
    return glm::mix(closed,lowered,glm::smoothstep(0.f,1.f,opening));
}
// Keep the frame orthonormal for ray and box queries. The armour and
// the moving tread fit in the changing longitudinal envelope.
struct GatePose {
    static constexpr glm::dvec3 hinge{0,floor,rear};
    const glm::dmat3 axes;
    const glm::dvec3 toe;
    const glm::dvec3 centre,half;
    explicit GatePose(const Multiplayer::ShipState& s):
        axes(glm::mat3_cast(glm::angleAxis(double(GateAngle(s.GateOpening(),s.variant)),glm::dvec3(1,0,0)))),
        toe(ToeOffset(s.GateOpening())),centre(0,-.16,-.5*(GateLength()-toe.z)),
        half(.5*rampWidth,.18,-centre.z){}
};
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
    if(!Inside(p) && !(s.GateReady() && OnRamp(p)) &&
       !(std::abs(p.x)<=2. && p.z>front && p.z<=-5.))return false;
    p.y=Level(p);
    height=glm::length(s.position+axes*p);
    return true;
}
}
