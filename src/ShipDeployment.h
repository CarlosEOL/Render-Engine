#pragma once
#include "CargoFlight.h"
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace ShipDeployment {
using Ship=Multiplayer::ShipState;
constexpr double ringRadius=CargoFlight::Dimensions(false,Multiplayer::EnduranceHull).width;
constexpr double ringEnvelope=RingDrive::envelope; // Includes the ring's offset above the crew module.

// A box around the full ring would block the diagonal ports. Bound its
// towers and rim by a cylinder, and project each wing or hull in its own frame.
struct Envelope {
    glm::dmat3 axes;
    glm::dvec3 centre,half;
    bool hub;
    explicit Envelope(const Ship& s):axes(s.axes),centre(s.position),half(13.),hub(s.variant==Multiplayer::StationHub){
        if(hub){
            centre+=axes[1]*16.;
            half={Multiplayer::HubRadius+1.,142.,Multiplayer::HubRadius+1.};
        }else if(s.variant==Multiplayer::StationSolar)half={46.,10.,Multiplayer::ModuleReach};
        else if(s.variant==Multiplayer::StationLab)half={31.,22.,Multiplayer::ModuleReach};
        else if(s.variant==Multiplayer::StationHabitat)half={22.,22.,Multiplayer::ModuleReach};
        else if(s.carrier){
            constexpr double stern=CargoDeck::rear-CargoDeck::rampLength;
            centre+=axes*glm::dvec3(0,6.5,(9.+stern)*.5);
            half={33.,9.5,(9.-stern)*.5};
        }else if(s.variant==Multiplayer::EnduranceHull)half=glm::dvec3(ringEnvelope);
    }
    double Project(glm::dvec3 direction)const{
        const auto d=glm::abs(glm::transpose(axes)*direction);
        return hub?half.x*std::hypot(d.x,d.z)+half.y*d.y:glm::dot(half,d);
    }
    bool Contains(glm::dvec3 point,double margin)const{
        const auto p=glm::abs(glm::transpose(axes)*(point-centre));
        return p.y<half.y+margin && (hub?std::hypot(p.x,p.z)<half.x+margin:
               p.x<half.x+margin && p.z<half.z+margin);
    }
};

inline bool StationOverlap(const Envelope& a,const Envelope& b){
    const auto delta=b.centre-a.centre;
    const auto clear=[&](glm::dvec3 axis){
        return std::abs(glm::dot(delta,axis))>a.Project(axis)+b.Project(axis);
    };
    for(int i=0;i<3;++i)if(clear(a.axes[i]) || clear(b.axes[i]))return false;
    for(auto* hull:{&a,&b})if(hull->hub){
        const auto up=hull->axes[1];
        if(clear(delta-up*glm::dot(delta,up)))return false;
    }
    return true;
}

inline bool Overlap(const Ship& a,const Ship& b){
    if(a.body!=b.body || a.system!=b.system || b.health<=0 || b.InTransit())return false;
    if(Multiplayer::Station(a.variant) || Multiplayer::Station(b.variant))
        return StationOverlap(Envelope(a),Envelope(b));
    if(a.variant==Multiplayer::EnduranceHull || b.variant==Multiplayer::EnduranceHull){
        const auto& ring=a.variant==Multiplayer::EnduranceHull?a:b;
        const auto& other=a.variant==Multiplayer::EnduranceHull?b:a;
        const auto delta=ring.position-other.position;
        if(other.carrier){
            // The Wayfarer's reference point is at the forward cabin.
            const auto p=glm::transpose(glm::dmat3(other.axes))*delta;
            const auto nearest=glm::clamp(p,glm::dvec3(-33,-3,CargoDeck::rear-CargoDeck::rampLength),
                                           glm::dvec3(33,16,9));
            return glm::distance(p,nearest)<ringEnvelope;
        }
        return glm::length(delta)<ringEnvelope+(other.variant==Multiplayer::EnduranceHull?ringEnvelope:13.);
    }
    const auto separation=glm::transpose(glm::dmat3(b.axes))*(a.position-b.position);
    return (a.carrier || b.carrier)?std::abs(separation.x)<(a.carrier && b.carrier?66.:43.) &&
           std::abs(separation.z)<80.:glm::length(separation)<19.;
}

// Probe the lower rim of a parked or tilted Endurance near the terrain.
template<class Ground>
bool ClearRim(glm::dvec3 center,const glm::dmat3& axes,Ground ground){
    const double low=glm::dot(center,axes[1])>=0?4.:19.;
    for(int i=0;i<36;++i){
        const double angle=i*glm::two_pi<double>()/36.;
        const auto radial=axes*glm::dvec3(std::cos(angle),0,std::sin(angle));
        for(double r:{ringRadius,double(RingDrive::moduleRadius),2.*RingDrive::moduleRadius-ringRadius}){
            const auto point=center+axes[1]*low+radial*r;
            if(glm::length(point)<ground(glm::normalize(point))+.25)return false;
        }
    }
    return true;
}
}
