#pragma once
#include "AtmosphericFlight.h"
#include <algorithm>
#include <cmath>

namespace SiroccoEntry {
enum class State { NoSignal, Grounded, Vacuum, Standby, Reverse, Bare, Tracking };
// Indices match AtmosphericFlight::Coating::charred (+XYZ, then -XYZ).
enum Face { Port, Dorsal, Nose, Starboard, Belly, Stern };
inline constexpr double tolerance=3.;
struct Reading {
    State state=State::NoSignal;
    Face face=Nose;
    double pressureKPa=0.,remaining=0.,pitch=0.,target=0.,slip=0.;
    float heat=0;
    bool Scorching()const{return heat>AtmosphericFlight::coatingOnset;}
};

// Use the same body-frame velocity and ambient density as Coating::Expose.
// +X points to port. Positive pitch means the belly meets the airflow.
inline Reading Sample(glm::dvec3 velocity,double density,const AtmosphericFlight::Coating& coating,bool grounded){
    Reading result;
    const double speed=glm::length(velocity);
    if(!std::isfinite(speed) || !std::isfinite(density) || density<0.)return result;
    if(grounded){result.state=State::Grounded;return result;}
    if(!density){result.state=State::Vacuum;return result;}
    result.pressureKPa=.0005*density*speed*speed;
    if(!std::isfinite(result.pressureKPa))return {};
    if(speed<=900.){result.state=State::Standby;return result;}

    const auto radius=AtmosphericFlight::NoseRadius(Multiplayer::SiroccoHull,false,false);
    result.heat=AtmosphericFlight::Sample(float(speed),float(density),0.f,radius,
                                         float(std::abs(velocity.y)/speed)).heat;
    int axis=2;
    for(int i=0;i<2;++i)if(std::abs(velocity[i])>std::abs(velocity[axis]))axis=i;
    result.face=Face(axis+(velocity[axis]<0.?3:0));
    const auto remaining=[&](Face face){return 1.-coating.charred[face]/65535.;};
    result.remaining=remaining(result.face);
    if(velocity.z<0.){result.state=State::Reverse;return result;}
    if(!remaining(Nose) || !remaining(Belly)){
        result.state=State::Bare;
        result.face=!remaining(Nose)?Nose:Belly;
        result.remaining=0.;
        return result;
    }

    // The dose on each face scales with its projected velocity. At zero
    // slip, balancing fractional consumption gives tan(pitch)=belly/nose.
    // This redistributes wear without reducing the heat of entry.
    result.state=State::Tracking;
    result.target=glm::degrees(std::atan2(remaining(Belly),remaining(Nose)));
    result.pitch=glm::degrees(std::atan2(-velocity.y,velocity.z));
    result.slip=glm::degrees(std::asin(std::clamp(-velocity.x/speed,-1.,1.)));
    return result;
}
}
