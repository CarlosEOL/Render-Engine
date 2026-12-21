#pragma once
#include "Multiplayer.h"
#include "GrandForebody.h"
#include "CruiseDeck.h"
#include "WayfarerLayout.h"
#include "FleetShapes.h"
#include "CombatDeck.h"
#include "PassengerSeats.h"
#include "CargoDeck.h"
#include <algorithm>
#include <cmath>
#include <span>

namespace Multiplayer {
inline constexpr float PulseDamage=.125f, PulseLifetime=.14f;
inline constexpr double PulseRange=2500., PulseInterval=.22, PulseSpeed=4000.; // m/s relative to the firing ship
inline constexpr int TurretSeat=PassengerSeats::gunner;
static_assert(CombatDeck::Battery(VigilHull,TurretSeat)==0 &&
              PassengerSeats::firstGunner==CruiseGunnery::firstSeat);
using CombatDeck::TurretAim;
inline ShipState TurretSource(const ShipState& ship,glm::vec3 local,int seat=TurretSeat){
    ShipState gun=ship;
    const auto forward=glm::normalize(local);
    const auto left=glm::normalize(glm::cross(glm::vec3(0,1,0),forward));
    gun.axes=ship.axes*glm::mat3(left,glm::cross(forward,left),forward);
    const auto arm=glm::dmat3(ship.axes)*glm::dvec3(CombatDeck::Emitter(ship.variant,seat)+(CombatDeck::lensRadius+.01f)*forward);
    gun.position+=arm;
    gun.velocity+=glm::cross(ship.angularVelocity,arm);
    return gun;
}

// Time to the first in-range intercept. The pulse has to match the
// target's transverse velocity, leaving the rest of its speed to close.
inline double PulseLead(glm::dvec3 delta,glm::dvec3 relativeVelocity){
    const double distance=glm::length(delta);
    if(!(distance>0.) || !std::isfinite(distance))return 0.;
    const auto line=delta/distance;
    const double radial=glm::dot(relativeVelocity,line);
    const auto transverse=relativeVelocity-radial*line;
    const double remaining=PulseSpeed*PulseSpeed-glm::dot(transverse,transverse);
    if(!(remaining>=0.))return 0.;
    const double closing=std::sqrt(remaining)-radial;
    if(!(closing>0.))return 0.;
    const double time=distance/closing;
    return time*PulseSpeed<=PulseRange?time:0.;
}

// All gameplay uses the same ship-local hit volumes on both renderers.
// Keep the visual mesh and its selected LOD out of the host simulation.
inline Pulse TracePulse(const ShipState& source,std::span<const ShipState> ships,bool turret=false){
    using V=glm::dvec3;
    Pulse result{source.owner,MaxShips,source.system,source.body,source.position,source.position};
    result.axes=source.axes;
    V forward(source.axes[2]);
    const double length=glm::length(forward);
    if(source.InTransit() || !(length>.99 && length<1.01))return result;
    forward/=length;
    double closest=PulseRange;
    for(const auto& ship:ships){
        if(ship.owner==source.owner || ship.owner>=MaxShips || !(ship.health>0) ||
           ship.system!=source.system || ship.body!=source.body || ship.InTransit())continue;
        const auto inverse=glm::transpose(glm::dmat3(ship.axes));
        const auto start=inverse*(source.position-ship.position);
        // At distance d along the tracer, the target has moved for d / PulseSpeed
        // seconds in the shooter's frame. Keep this direction unnormalised so
        // hits on differently moving hulls still sort by pulse travel distance.
        const bool lead=(turret || PulseEquipped(source.variant,source.fighter)) && !source.grounded && !ship.grounded;
        const auto direction=inverse*(lead?forward-(ship.velocity-source.velocity)/PulseSpeed:forward);
        // Intersect in local space, subtracting the parent-scale coordinates
        // in double precision before testing hull, engine pods and wings.
        auto box=[&](V origin,V ray,V center,V half){
            double enter=0,leave=closest;
            for(int k=0;k<3;++k){
                const double p=origin[k]-center[k],d=ray[k];
                if(!std::isfinite(p) || !std::isfinite(d))return;
                if(std::abs(d)<1.e-10){
                    if(std::abs(p)>half[k])return;
                    continue;
                }
                double a=(-half[k]-p)/d,b=(half[k]-p)/d;
                if(a>b)std::swap(a,b);
                enter=std::max(enter,a);
                leave=std::min(leave,b);
                if(enter>leave)return;
            }
            if(enter>0 && enter<closest){
                closest=enter;
                result.target=ship.owner;
            }
        };
        const auto hull=[&](V center,V half){box(start,direction,center,half);};
        if(LightFleet(ship.variant)){
            FleetShapes::LightBoxes(ship.variant,hull);
            continue;
        }
        hull({0,0,0},{1.8,1.8,5.});
        hull({0,0,-1.7},{3.6,1.13,4.3});
        hull({0,-.13,-2.8},{6.6,.54,2.});
        if(ship.carrier){
            HeavyFleet::ExtraBoxes(ship.variant,hull);
            if(GrandYacht(ship.variant)){
                GrandDeck::ForebodyBoxes(ship.variant==VesperaHull,hull);
                hull({0,10,42},{Wayfarer::Beam(true),2.,64.});
                CruiseDeck::ExteriorBoxes(hull);
            }else{
                Wayfarer::LoungeBoxes(hull);
            }
            hull({0,-1.91,-35},{20,.35,24});
            hull({0,7.46,-34},{21,.72,23.65});
            hull({0,4.72,-4},{8.25,3.0,5.8});
            for(double side:{-1.,1.})hull({side*21,3.5,-34},{1.,3.75,23.5});
            for(double side:{-1.,1.})hull({side*25,1,-34},{5,3.1,28});
            const CargoDeck::GatePose panel(ship);
            const auto toPanel=glm::transpose(panel.axes);
            box(toPanel*(start-panel.hinge),toPanel*direction,panel.centre,panel.half);
        }else if(Multiplayer::LuxuryTier(ship.variant)){
            hull({0,.12,-1.2},{3.92,1.5,4.1});
            hull({0,0,-2.5},{9.15,.48,2.1});
        }else if(ship.variant>=3){
            for(double side:{-1.,1.})hull({side*4.6,.25,2},{1.15,1.25,ship.variant==4?8.6:6.});
        }
        if(ship.fighter)hull({0,0,-5.3},{8.2,.48,1.16});
        hull({0,0,4.},{1.,.8,ship.fighter?5.65:2.5});
    }
    result.end=result.start+closest*forward;
    return result;
}
inline Pulse TraceTurret(const ShipState& ship,glm::vec3 local,std::span<const ShipState> targets,int seat=TurretSeat){
    if(ship.fighter || (GrandYacht(ship.variant) && !ship.carrier) || !TurretAim(local,ship.variant,seat))return {};
    auto result=TracePulse(TurretSource(ship,local,seat),targets,true);
    result.turret=true;
    result.battery=std::uint8_t(CombatDeck::Battery(ship.variant,seat));
    return result;
}
}
