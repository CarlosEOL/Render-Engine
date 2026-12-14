#pragma once
#include "Multiplayer.h"
#include <algorithm>
#include <cmath>
#include <span>

namespace Multiplayer {
inline constexpr float PulseDamage=.125f, PulseLifetime=.14f;
inline constexpr double PulseRange=2500., PulseInterval=.22;

// All gameplay uses the same ship-local hit volumes on both renderers.
// Keep the visual mesh and its selected LOD out of the host simulation.
inline Pulse TracePulse(const ShipState& source,std::span<const ShipState> ships){
    using V=glm::dvec3;
    Pulse result{source.owner,MaxShips,source.system,source.body,source.position,source.position};
    result.axes=source.axes;
    V forward(source.axes[2]);
    const double length=glm::length(forward);
    if(!(length>.99 && length<1.01))return result;
    forward/=length;
    double closest=PulseRange;
    for(const auto& ship:ships){
        if(ship.owner==source.owner || ship.owner>=MaxShips || !(ship.health>0) ||
           ship.system!=source.system || ship.body!=source.body)continue;
        const auto inverse=glm::transpose(glm::dmat3(ship.axes));
        const auto start=inverse*(source.position-ship.position),direction=inverse*forward;
        // Intersect in local space, subtracting the parent-scale coordinates
        // in double precision before testing hull, engine pods and wings.
        auto hull=[&](V center,V half){
            double enter=0,leave=closest;
            for(int k=0;k<3;++k){
                const double p=start[k]-center[k],d=direction[k];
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
        hull({0,0,0},{1.8,1.8,5.});
        hull({0,0,-1.7},{3.6,1.13,4.3});
        hull({0,-.13,-2.8},{6.6,.54,2.});
        if(ship.carrier){
            hull({0,-1.91,-35},{20,.35,24});
            hull({0,7.46,-34},{21,.72,23.65});
            hull({0,9.86,-7},{7.94,2.35,11.6});
            hull({0,4.72,-4},{8.25,3.0,5.8});
            for(double side:{-1.,1.})hull({side*21,3.5,-34},{1.,3.75,23.5});
            for(double side:{-1.,1.})hull({side*25,1,-34},{5,3.1,28});
            if(!ship.cargoOpen)hull({0,4.35,-59},{19,6,.18});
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
}
