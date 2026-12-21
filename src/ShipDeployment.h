#pragma once
#include "CargoFlight.h"
#include "ExplorerCabin.h"
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace ShipDeployment {
using Ship=Multiplayer::ShipState;
constexpr double ringRadius=CargoFlight::Dimensions(false,Multiplayer::EnduranceHull).width;
constexpr double ringEnvelope=RingDrive::envelope; // Includes the ring's offset above the crew module.
inline glm::dvec3 CarrierMax(const Ship& s){
    const auto hull=FleetShapes::Hull(s.variant);
    return {hull.beam,hull.roof,hull.bow};
}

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
            const auto high=CarrierMax(s);
            centre+=axes*glm::dvec3(0,(high.y-3.)*.5,(high.z+stern)*.5);
            half={high.x,(high.y+3.)*.5,(high.z-stern)*.5};
        }else if(Multiplayer::LightFleet(s.variant)){
            const auto hull=FleetShapes::Hull(s.variant);
            const double stern=s.rampEnabled || s.ramp>0.?std::min(hull.stern,double(ExplorerCabin::edge)):hull.stern;
            centre+=axes*glm::dvec3(0,(hull.roof-CargoFlight::gear)*.5,(hull.bow+stern)*.5);
            half={hull.beam,(hull.roof+CargoFlight::gear)*.5,(hull.bow-stern)*.5};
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
        if(other.carrier || Multiplayer::LightFleet(other.variant)){
            const Envelope box(other);
            const auto p=glm::transpose(box.axes)*(ring.position-box.centre);
            const auto nearest=glm::clamp(p,-box.half,box.half);
            return glm::distance(p,nearest)<ringEnvelope;
        }
        return glm::length(delta)<ringEnvelope+(other.variant==Multiplayer::EnduranceHull?ringEnvelope:13.);
    }
    // Test asymmetric ships in both vessel frames, including rotated previews.
    if(Multiplayer::CarrierVariant(a.variant) || Multiplayer::CarrierVariant(b.variant) ||
       Multiplayer::LightFleet(a.variant) || Multiplayer::LightFleet(b.variant))
        return StationOverlap(Envelope(a),Envelope(b));
    const auto separation=glm::transpose(glm::dmat3(b.axes))*(a.position-b.position);
    return (a.carrier || b.carrier)?std::abs(separation.x)<(a.carrier && b.carrier?66.:43.) &&
           std::abs(separation.z)<80.:glm::length(separation)<19.;
}

// Probe along both hulls, including the underside between the landing
// gear and the new bow. The ramp end is sampled by the carrier checks.
template<class Ground>
bool ClearYacht(glm::dvec3 centre,const glm::dmat3& axes,Ground ground,unsigned variant=Multiplayer::MeridianHull){
    // Probe the extended equipment around the landing gear. Vary the
    // clearance with each attached boom, pod or wing's lower surface.
    if(Multiplayer::LightFleet(variant) || variant==Multiplayer::BreakwaterHull || variant==Multiplayer::LongwaveHull ||
       Multiplayer::ZenithVariant(variant) || variant==Multiplayer::SolsticeHull || variant==Multiplayer::HalcyonHull){
        bool clear=true;
        const auto probe=[&](glm::dvec3 c,glm::dvec3 h){
            if(!clear)return;
            for(double z:{c.z-h.z,c.z,c.z+h.z}){
                const auto p=centre+axes*glm::dvec3(c.x,c.y-h.y-.1,z);
                if(glm::length(p)<ground(glm::normalize(p))){clear=false;break;}
            }
        };
        if(Multiplayer::LightFleet(variant))FleetShapes::LightBoxes(variant,probe);
        else HeavyFleet::ExtraBoxes(variant,probe);
        if(!clear || !Multiplayer::GrandYacht(variant))return clear;
    }
    for(double z:{-52.,-20.,5.,28.,54.,80.,106.,126.,CapitalYacht::bow}){
        const double beam=z<0.?28.:z>105.?19.:CapitalYacht::beam*.86;
        for(double x:{-beam,0.,beam}){
            const auto point=centre+axes*glm::dvec3(x,-1.87,z);
            if(glm::length(point)<ground(glm::normalize(point)))return false;
        }
    }
    return true;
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
