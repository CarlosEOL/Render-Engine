#pragma once
#include "FleetShapes.h"
#include "FighterGame.h"
#include "HubLift.h"

// The command desks and pulse mounts use metres relative to the station.
// Rendering, solo simulation and the server all use the same geometry.
namespace HubCommand {
using namespace Multiplayer;
using V=glm::dvec3;
inline constexpr auto& desks=HubLift::desks;
inline constexpr double clearance=HubLift::clearance,access=2.5;
inline constexpr int panel=12;
inline int Desk(glm::dvec2 point){
    for(int i=0;i<int(desks.size());++i)if(glm::distance(point,desks[i])<=access)return i;
    return -1;
}
inline int DeskAt(glm::dvec3 pelvis){
    return std::abs(pelvis.y-HubLift::command-.9)<1.5?Desk({pelvis.x,pelvis.z}):-1;
}
inline bool Contact(const ShipState& hub,const ShipState& ship){
    return hub.variant==StationHub && hub.health>.25f && !hub.grounded &&
        ship.owner<MaxShips && ship.owner!=hub.owner && ship.health>0 &&
        ship.system==hub.system && ship.body==hub.body && !Station(ship.variant) &&
        !ship.grounded && !ship.InTransit();
}
inline constexpr double lockRange=10000.,interval=.38;
inline bool CanTrack(const ShipState& hub,const ShipState& ship){
    return Contact(hub,ship) && !ship.Moored() && glm::distance(hub.position,ship.position)<=lockRange;
}
inline V Local(const ShipState& hub,const ShipState& target){
    return glm::transpose(glm::dmat3(hub.axes))*(target.position-hub.position);
}
inline constexpr int mounts=HubPorts;
inline const auto pivots=[]{
    std::array<V,mounts> result{};
    for(int i=0;i<mounts;i+=2){
        const double radians=glm::two_pi<double>()*(i+.5)/HubPorts;
        for(int j=0;j<2;++j)
            result[i+j]={230.*std::sin(radians),j?-26.:26.,230.*std::cos(radians)};
    }
    return result;
}();
inline int Battery(V offset){
    int index=0;
    for(int i=1;i<mounts;++i)
        if(glm::dot(offset,pivots[i])>glm::dot(offset,pivots[index]))index=i;
    return index;
}
inline glm::dmat3 Aim(V forward){
    const auto axis=glm::normalize(forward);
    const auto right=glm::normalize(glm::cross(std::abs(axis.y)>.99?V(0,0,1):V(0,1,0),axis));
    return {right,glm::cross(axis,right),axis};
}
inline constexpr double barrel=10.;
inline Pulse Fire(const ShipState& hub,const ShipState& target,std::span<const ShipState> ships){
    const auto offset=Local(hub,target);
    const auto mount=pivots[Battery(offset)];
    const double distance=glm::length(offset);
    // Keep the berth lanes and pressure vessel clear. The nearest bank is
    // on the facing side of the ring, above or below its collectors.
    if(!CanTrack(hub,target) || distance<HubRadius+40. || distance>PulseRange)return {};
    const auto frame=Aim(offset-mount);
    auto source=hub;
    source.position+=glm::dmat3(hub.axes)*(mount+barrel*frame[2]);
    source.axes=glm::mat3(glm::dmat3(hub.axes)*frame);
    const auto shot=TracePulse(source,ships);
    if(shot.target!=target.owner)return {};
    // TracePulse tests the fighter volumes. Reserve the larger station,
    // carrier and ring envelopes too, including docked friendly ships.
    for(const auto& other:ships){
        if(other.owner==hub.owner || other.owner==target.owner || other.health<=0 ||
           other.system!=hub.system || other.body!=hub.body)continue;
        const double radius=other.variant==StationHub?HubRadius:Station(other.variant)?ModuleReach+12.:
            other.variant==EnduranceHull?RingDrive::outerRadius+6.:
            CarrierVariant(other.variant) || LightFleet(other.variant)?FleetShapes::Hull(other.variant).radius:
            other.carrier?66.:12.;
        const auto d=shot.end-shot.start;
        const auto p=other.position-shot.start;
        const double t=std::clamp(glm::dot(p,d)/glm::dot(d,d),0.,1.);
        if(glm::length(p-d*t)<radius)return {};
    }
    return shot;
}
}
