#pragma once
#include "CargoDeck.h"
#include "FleetShapes.h"
#include "CargoGravity.h"
#include "RingDeck.h"
#include <algorithm>
#include <array>
#include <span>

namespace CargoFlight {
using Ship=Multiplayer::ShipState;
using V=glm::dvec3;
using Axes=glm::dmat3;
constexpr unsigned none=Multiplayer::MaxShips;
constexpr double gear=2.25;

// Local centre and half-extents of the landing footprint, including
// Solenne's outboard engines and the projecting collector booms.
struct Envelope {double z,width,length;};
inline constexpr Envelope Dimensions(bool fighter,unsigned variant){
    if(fighter)return {1.60,8.25,8.12};
    if(Multiplayer::CarrierVariant(variant) || Multiplayer::LightFleet(variant)){
        const auto hull=FleetShapes::Hull(variant);
        return {hull.Centre(),hull.beam,hull.Length()*.5};
    }
    if(variant==Multiplayer::EnduranceHull)return {0.,RingDrive::outerRadius,RingDrive::outerRadius};
    if(variant==Multiplayer::RangerHull)return {1.75,6.7,8.25};
    if(variant==1 || variant==2)return {0.,9.25,6.8};
    if(variant==4)return {2.1,7.85,8.90};
    if(variant==3)return {1.25,6.95,6.90};
    return {.28,6.95,6.80};
}

struct Mount {
    unsigned parent=none;
    unsigned generation=0;
    V offset{};
    Axes rotation{1};
    bool released=false;
    VehiclePhysics::DeckMotion motion{};
};

// Feed the same local transform to the parked ship simulator and a pilot
// who boards that ship. Avoid reintegrating its motion while in transit.
struct Bindings {
    std::array<Mount,none> mounting{};
    bool Linked(unsigned a,unsigned b) const {
        return a<none && b<none && (mounting[a].parent==b || mounting[b].parent==a);
    }
    void Remove(unsigned id){
        if(id>=none)return;
        mounting[id]={};
        for(auto& mount:mounting)if(mount.parent==id){
            mount={};
            mount.released=true;
        }
    }
    bool Advance(Ship& ship,const Ship& carrier,double dt,double parkedGravity=0.){
        auto& mount=mounting[ship.owner];
        if(carrier.gravity && !mount.motion.loose)return true;
        VehiclePhysics::Condition condition;
        condition.Restore(ship.health,ship.wear);
        const auto shape=Dimensions(ship.fighter!=0,ship.variant);
        const double roof=Multiplayer::LightFleet(ship.variant)?FleetShapes::Hull(ship.variant).roof:gear;
        const V half(shape.width,(roof+gear)*.5,shape.length);
        const V centre(0,(roof-gear)*.5,shape.z);
        const bool inside=CargoGravity::Step(mount.offset,mount.rotation,mount.motion,
            half,centre,condition,carrier,dt,nullptr,parkedGravity);
        ship.health=float(condition.Health());ship.wear=float(condition.wear);
        if(!inside){
            Place(ship,carrier);
            mount={};
            ship.grounded=0;
        }
        return inside;
    }
    void Place(Ship& ship,const Ship& carrier) const {
        Place(ship,carrier,mounting[ship.owner]);
    }
    static void Place(Ship& ship,const Ship& carrier,const Mount& mount){
        const Axes axes(carrier.axes);
        const V offset=axes*mount.offset;
        ship.body=carrier.body;ship.system=carrier.system;
        ship.position=carrier.position+offset;
        ship.axes=glm::mat3(axes*mount.rotation);
        ship.velocity=carrier.velocity+glm::cross(carrier.angularVelocity,offset)+axes*mount.motion.velocity;
        ship.angularVelocity=carrier.angularVelocity+axes*mount.motion.spin;ship.grounded=1;
        ship.throttle=0;ship.thrust={};
        ship.rampFoot=float(CargoDeck::Level(mount.offset)-mount.offset.y);
    }
};

// Project the planform of the small craft into the carrier frame. The bow
// is longer than the tail on a Vesper, so offset the centre accordingly.
struct Footprint {
    V center,x,z;
    double w,h;
    Footprint(V origin,const Axes& axes,bool fighter,unsigned variant=0):x(axes[0]),z(axes[2]){
        const auto shape=Dimensions(fighter,variant);
        center=origin+z*shape.z;
        w=shape.width;h=shape.length;
    }
    double Radius(V axis)const{return w*std::abs(glm::dot(axis,x))+h*std::abs(glm::dot(axis,z));}
    bool Overlap(const Footprint& other)const{
        const V delta=other.center-center;
        if(std::abs(glm::dot(delta,glm::cross(z,x)))>4.9)return false;
        for(auto axis:{x,z,other.x,other.z})
            if(std::abs(glm::dot(delta,axis))>Radius(axis)+other.Radius(axis)+.16)return false;
        return true;
    }
    bool Fits() const {
        const double length=Radius({0,0,1});
        return std::abs(center.x)+Radius({1,0,0})<=CargoDeck::halfWidth &&
               center.z-length>=CargoDeck::rear && center.z+length<=CargoDeck::front;
    }
    bool Blocked(bool open)const{
        const double fore=center.z+Radius({0,0,1}),aft=2*center.z-fore;
        const double out=std::abs(center.x)+Radius({1,0,0}),in=2*std::abs(center.x)-out;
        if(aft>7. || fore<CargoDeck::rear-CargoDeck::rampLength)return false;
        if(aft>CargoDeck::front)return in<7.;
        if(in>32.)return false;
        if(fore>=CargoDeck::rear){
            if(fore>CargoDeck::front || out>CargoDeck::halfWidth)return true;
            if(!open && aft<CargoDeck::rear)return true;
        }
        return open && aft<CargoDeck::rear && out>CargoDeck::rampWidth*.5 && in<CargoDeck::rampWidth*.5;
    }
};

// A loading gate can catch another ship's wings long before its origin
// enters the ramp. Use the same test at the console and on the host.
inline bool BlocksGate(const Ship& carrier,const Ship& other){
    if(carrier.owner==other.owner || other.health<=0 || other.InTransit() ||
       carrier.system!=other.system || carrier.body!=other.body || Multiplayer::Station(other.variant))return false;
    const auto inverse=glm::transpose(Axes(carrier.axes));
    const auto axes=inverse*Axes(other.axes);
    const auto shape=Dimensions(other.fighter!=0,other.variant);
    const double roof=Multiplayer::CarrierVariant(other.variant) || Multiplayer::LightFleet(other.variant)?
        FleetShapes::Hull(other.variant).roof:gear;
    const bool wayfarer=other.carrier && !other.variant;
    const V half=wayfarer?V(32.,6.,39.):V(shape.width,(roof+gear)*.5,shape.length);
    const auto center=inverse*(other.position-carrier.position)+axes*V(0,(roof-gear)*.5,wayfarer?-32.:shape.z);
    const auto extent=glm::abs(axes[0])*half.x+glm::abs(axes[1])*half.y+glm::abs(axes[2])*half.z;
    return CargoDeck::InGateSweep(center,extent);
}

inline bool Latch(const Ship& s,const Ship& carrier,Mount& mount,unsigned generation){
    if(s.carrier || !s.grounded || !carrier.carrier || !carrier.health ||
       s.body!=carrier.body || s.system!=carrier.system || s.owner==carrier.owner)return false;
    const auto inverse=glm::transpose(Axes(carrier.axes));
    auto p=inverse*(s.position-carrier.position);
    auto attitude=inverse*Axes(s.axes);
    if(std::abs(p.y-CargoDeck::floor-gear)>.24 || attitude[1].y<.98 ||
       !Footprint(p,attitude,s.fighter!=0,s.variant).Fits())return false;
    p.y=CargoDeck::floor+gear;
    mount={carrier.owner,generation,p,attitude};
    return true;
}

// Host contacts arrive as a pair. Recover their shared deck transform
// before a locally simulated parent advances another orbital tick.
inline void RecoverLanding(Bindings& freight,const Ship& ship,std::span<const Ship> snapshot){
    if(ship.owner>=none || freight.mounting[ship.owner].parent!=none)return;
    for(const auto& parent:snapshot)
        if(Multiplayer::GrandYacht(parent.variant) && Latch(ship,parent,freight.mounting[ship.owner],0))break;
}

// A planet's radial surface cannot describe the floor inside a moving
// yacht. Sweep the landing feet in deck coordinates before resolving a
// hull impact. Both footprints must already be inside the hangar, so a
// fast crossing of a wall, the closed gate or the roof stays a collision.
inline bool Touchdown(Ship& ship,const Ship& carrier,V start,V priorVelocity,V prediction,Bindings* freight){
    if(!carrier.carrier || !Multiplayer::GrandYacht(carrier.variant) || ship.carrier ||
       ship.owner>=none || carrier.owner>=none || ship.owner==carrier.owner ||
       ship.body<0 || ship.body!=carrier.body || ship.system!=carrier.system ||
       ship.health<=0 || carrier.health<=0 || ship.InTransit() || carrier.InTransit() ||
       ship.Moored() || Multiplayer::Station(ship.variant))return false;
    const Axes frame(carrier.axes),inverse=glm::transpose(frame);
    const auto before=inverse*start;
    auto local=inverse*((ship.position-carrier.position)+prediction);
    constexpr double deck=CargoDeck::floor+gear;
    const double roof=Multiplayer::LightFleet(ship.variant)?FleetShapes::Hull(ship.variant).roof:gear;
    if(before.y<deck-.001 || before.y+roof>CargoGravity::ceiling || local.y>=before.y ||
       !CargoDeck::Inside(local))return false;
    // A long tick may already have brought the craft to rest on the
    // terrain below the bay. Test its speed before that impulse.
    const auto speed=(ship.grounded?priorVelocity:ship.velocity)-carrier.velocity-
        glm::cross(carrier.angularVelocity,frame*local);
    if(glm::dot(speed,frame[1])>=0 || glm::length(speed)>4.)return false;
    const auto attitude=inverse*Axes(ship.axes);
    if(attitude[1].y<.98)return false;
    const V up(0,1,0),side=glm::normalize(glm::cross(up,attitude[2]));
    double contact=deck;
    if(!ship.gearUp && !ship.fighter && (ship.variant==0 || Multiplayer::LightFleet(ship.variant))){
        // On the Explorer chassis, a slight pitch puts one pair of feet
        // on the floor before the other.
        const auto normal=glm::transpose(attitude)*up;
        for(const auto& part:BodyPhysics::shipBoxes)if(ship.variant==0 || part.center.y< -1.)
            contact=std::max(contact,CargoDeck::floor+glm::dot(glm::abs(normal),part.half)-glm::dot(normal,part.center));
    }
    if(local.y>contact+.001)return false;
    const Axes level(side,up,glm::cross(side,up));
    if(!Footprint(before,level,ship.fighter!=0,ship.variant).Fits() ||
       !Footprint(local,level,ship.fighter!=0,ship.variant).Fits())return false;
    local.y=deck;
    const Mount mount{carrier.owner,0,local,level};
    if(freight)freight->mounting[ship.owner]=mount;
    Bindings::Place(ship,carrier,mount);
    ship.gearUp=ship.manualGear=0;
    ship.assist=ship.stabilizing=ship.landingMode=0;
    return true;
}

// The low-altitude forward assist normally commands a 14 m/s climb.
// Inside a yacht, track walking speed relative to the moving deck instead.
inline bool Guide(ExplorerFlight& pilot,const Ship& carrier,int system,double dt){
    if(!carrier.carrier || !Multiplayer::GrandYacht(carrier.variant) || !carrier.health ||
       carrier.body!=pilot.body || carrier.system!=system || carrier.InTransit())return false;
    // Unattended carriers have already taken this frame's step.
    const V offset=pilot.position-carrier.position+carrier.velocity*dt;
    const auto local=glm::transpose(Axes(carrier.axes))*offset;
    if(local.y<0 || local.y>CargoGravity::ceiling || std::abs(local.x)>CargoDeck::halfWidth ||
       local.z>CargoDeck::front || local.z<CargoDeck::rear-(carrier.GateReady()?2.*CargoDeck::rampLength:0.))return false;
    pilot.launching=pilot.boost=false;
    pilot.requestedVelocity/=std::max(1.,glm::length(pilot.requestedVelocity)/3.);
    pilot.requestedVelocity+=carrier.velocity+glm::cross(carrier.angularVelocity,offset);
    return true;
}
}
