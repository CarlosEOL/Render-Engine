#pragma once
#include "BayPhysics.h"
#include "CargoDeck.h"
#include "ExplorerFlight.h"
#include <limits>

// Coordinates are metres in the carrier frame. The enclosed hold has a
// retractable stern gate and an overhead deck. Releasing deck retention changes
// forces only, never the position or velocity of an object already aboard.
namespace CargoGravity {
using V=glm::dvec3;
using Axes=glm::dmat3;
inline constexpr double ceiling=6.55;

inline BayPhysics::Bounds Bounds(const Multiplayer::ShipState& parent,V centre){
    const auto infinity=std::numeric_limits<double>::infinity();
    const double stern=parent.GateReady() && std::abs(centre.x)<CargoDeck::rampWidth*.5?-infinity:CargoDeck::rear;
    return {{-CargoDeck::halfWidth,CargoDeck::Level(centre),stern},
            { CargoDeck::halfWidth,ceiling,CargoDeck::front}};
}

// Automatic retention engages again only after contact at low speed. Do
// not add planetary gravity in this frame: a coasting payload and carrier
// already share it. The main drive reports proper acceleration as thrust.
inline bool Step(V& base,Axes& axes,VehiclePhysics::DeckMotion& motion,
                 V half,V centreOffset,VehiclePhysics::Condition& condition,
                 const Multiplayer::ShipState& parent,double seconds,
                 const BayPhysics::Bounds* room=nullptr,double parkedGravity=0.){
    const bool supported=parent.gravity || (parent.grounded && parkedGravity>0);
    if(supported && !motion.loose)return true;
    if(seconds<=0)return true;
    BayPhysics::State body;
    body.axes=axes;
    body.position=base+axes*centreOffset;
    body.velocity=motion.velocity;
    body.angularVelocity=motion.spin;
    const auto frame=glm::normalize(glm::quat_cast(Axes(parent.axes)));
    const Axes inverse=glm::mat3_cast(glm::conjugate(frame));
    // Landing gear holds the carrier up against the local planet's pull.
    const V acceleration=parent.grounded?V(0,parent.gravity?0.:parkedGravity,0):
        V(parent.thrust)*(double(parent.throttle)*ExplorerFlight::thrustN/(ExplorerFlight::dryKg+parent.fuel));
    const V spin=parent.grounded?V(0):inverse*parent.angularVelocity;
    // Steering changes the replicated axes directly. Transport the free
    // payload into those axes, including its momentum, exactly once. A
    // transition through a wormhole also changes the world reference frame.
    const bool sameFrame=motion.loose && motion.system==parent.system && motion.body==parent.body;
    const Axes turn=sameFrame?glm::mat3_cast(glm::conjugate(frame)*motion.frame):Axes(1);
    const V previousSpin=sameFrame?motion.frameSpin:spin;
    body.velocity=turn*(body.velocity+glm::cross(previousSpin,body.position));
    body.angularVelocity=turn*(body.angularVelocity+previousSpin);
    body.position=turn*body.position;
    body.axes=turn*body.axes;
    const auto bounds=room?*room:Bounds(parent,body.position);
    // A sudden turn of the ship can put a long, free prop across two
    // walls before the regular angular substeps have a chance to limit it.
    if(!bounds.Fits(body.Extent(half))){
        body.axes=axes;
        body.angularVelocity=spin;
    }
    body.Advance(seconds,parent.gravity!=0,bounds,half,condition,acceleration);
    // A damaged vehicle can stop integrating while the carrier still turns.
    // Retain the full footprint behind the closed gate, including wrecks.
    const auto clearance=body.Extent(half);
    if(bounds.Fits(clearance))
        body.position=glm::clamp(body.position,bounds.low+clearance,bounds.high-clearance);
    axes=body.axes;
    base=body.position-axes*centreOffset;
    motion.velocity=body.velocity-glm::cross(spin,body.position);
    motion.spin=body.angularVelocity-spin;
    motion.frame=frame;
    motion.frameSpin=spin;
    motion.body=parent.body;
    motion.system=parent.system;
    const auto extent=body.Extent(half);
    motion.loose=!supported || body.position.y-extent.y>bounds.low.y+.005 ||
        glm::length(motion.velocity)>.04 || glm::length(motion.spin)>.03;
    if(!motion.loose)motion={};
    if(room)return true;
    // A vehicle wholly clear of the open gate or above the deck's operating
    // volume continues as a free body with the inherited world velocity.
    return body.position.z+extent.z>=CargoDeck::rear-CargoDeck::rampLength &&
           body.position.y-extent.y<=CargoDeck::floor+CargoDeck::rampLength;
}
}
