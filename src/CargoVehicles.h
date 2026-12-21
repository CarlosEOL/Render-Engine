#pragma once
#include "CargoDeck.h"
#include "CargoGravity.h"
#include "VehiclePhysics.h"

// Ship and vehicle positions share the same rotating planet frame, in metres.
namespace CargoVehicles {
using Ship=Multiplayer::ShipState;
using Vehicle=VehiclePhysics::State;
using V=glm::dvec3;
using Axes=glm::dmat3;

inline bool Nearby(const Ship& s,int system,int body,V point){
    return s.carrier && s.health>0 && s.grounded && s.system==system && s.body==body &&
           glm::distance(point,s.position)<95.;
}
inline V Local(const Ship& s,V point){
    return glm::transpose(Axes(s.axes))*(point-s.position);
}
inline void Follow(Vehicle& v,const Ship& s){
    v.FollowDeck(s.position,Axes(s.axes),s.grounded?V(0):s.velocity,s.grounded?V(0):s.angularVelocity);
}
inline void Advance(Vehicle& v,const Ship& s,double seconds,double parkedGravity=0.){
    const bool inside=CargoGravity::Step(v.deck.position,v.deck.axes,v.deck.motion,
        v.half,V(0,v.half.y,0),v.condition,s,seconds,nullptr,parkedGravity);
    Follow(v,s);
    if(!inside)v.ReleaseDeck();
}
inline bool Secure(Vehicle& v,const Ship& s,unsigned generation){
    if(!v.grounded || v.deck.Active() || glm::length(v.velocity)>.15 || glm::length(v.angularVelocity)>.1)return false;
    const auto p=Local(s,v.position);
    const Axes basis=glm::transpose(Axes(s.axes))*v.axes;
    if(basis[1].y<.9 || std::abs(p.y-CargoDeck::Level(p))>.12)return false;
    // Require the whole tyre footprint past the hinge before tie-down.
    for(double x:{-v.half.x,v.half.x})for(double z:{-v.half.z,v.half.z})
        if(!CargoDeck::Inside(p+basis*V(x,0,z)))return false;
    v.deck={s.owner,generation,p,basis};
    Follow(v,s);
    return true;
}

// Sweep the vehicle's oriented box against the side rails and bulkheads.
// An open stern lets the vehicle reverse out without crossing the crew ramp.
inline void Walls(Vehicle& v,const Ship& s){
    constexpr double width=CargoDeck::halfWidth,bow=CargoDeck::front,stern=CargoDeck::rear;
    const Axes basis(s.axes);
    auto wall=[&](double x,double z,double w,double d){
        v.Barrier(s.position,basis,{{x,0,z},{w,3.,d}});
    };
    for(double side:{-1.,1.}){
        wall(side*(width+.2),(stern+bow)*.5,.2,(bow-stern)*.5);
        if(s.GateReady()){
            constexpr double lip=(width-.5*CargoDeck::rampWidth)*.5;
            wall(side*(width-lip),stern-.2,lip,.2);
        }
    }
    if(!s.GateReady()){
        wall(0,stern-.2,width,.2);
        if(s.cargoTravel){
            const CargoDeck::GatePose panel(s);
            v.Barrier(s.position+basis*panel.hinge,basis*panel.axes,{panel.centre,panel.half});
        }
    }
    wall(0,bow+.2,width,.2);
}
}
