#pragma once
#include "ExplorerDrop.h"
#include "FleetCollision.h"

namespace HullWalk {
using V=glm::dvec3;
using Frame=glm::dmat3;
using Ship=Multiplayer::ShipState;

inline Frame Support(const Ship& ship,bool rotor){
    return Frame(ship.axes)*(rotor?Frame(ship.rotor.Rotation()):Frame(1));
}
inline V Velocity(const Ship& ship,bool rotor,V offset){
    auto spin=ship.angularVelocity;
    if(rotor)spin-=V(ship.axes[1])*double(ship.rotor.Speed());
    return ship.velocity+glm::cross(spin,offset);
}
// A pressure-door crossing changes the suit's reference frame. Gravity,
// thrust and impact response are resolved after the transfer.
struct Boarding {
    enum Contact { None, Door, Ramp, Interior };
    const Ship* ship=nullptr;
    Contact contact=None;
    V local{},velocity{};
    double distance=0;

    void Consider(const Ship& hull,const ExplorerDrop& suit,bool interact,
                  V before={},double dt=0,const Ship* previous=nullptr){
        const auto inverse=glm::transpose(Frame(hull.axes));
        const auto offset=suit.position-hull.position;
        if(!FleetCollision::Near(hull,offset,1.1))return;
        const auto p=inverse*offset;
        const auto speed=inverse*(suit.velocity-Velocity(hull,false,offset));
        const auto cargo=[&](V at){
            return hull.carrier && hull.GateReady() && std::abs(at.x)<CargoDeck::rampWidth*.5-.44;
        };
        bool inside=FleetCollision::ThroughHatch(hull,p) || (cargo(p) &&
            std::abs(p.z-CargoDeck::rear)<.8 && p.y>=CargoDeck::Level(p)+.84 && p.y<=5.44);
        // Use the collision-resolved segment. A fast suit can completely
        // clear the narrow trigger in one tick, even at ordinary EVA speeds.
        if(!inside && dt>0){
            const auto from=previous?glm::transpose(Frame(previous->axes))*(before-previous->position):
                inverse*((before-hull.position)+hull.velocity*dt);
            const auto crosses=[&](double z,auto admits){
                if(from.z>=z || p.z<z)return false;
                auto hit=glm::mix(from,p,(z-from.z)/(p.z-from.z));
                hit.z=z;
                return admits(hit);
            };
            inside=crosses(ExplorerCabin::sill,[&](V hit){return FleetCollision::ThroughHatch(hull,hit);}) ||
                crosses(CargoDeck::rear,[&](V hit){return cargo(hit) && hit.y>=CargoDeck::floor+.84 && hit.y<=5.44;});
        }
        const bool ramp=FleetCollision::OnBridge(hull,p) || (cargo(p) && CargoDeck::OnRamp(p) &&
            std::abs(p.y-CargoDeck::Level(p)-.9)<.45);
        const auto kind=inside?Interior:ramp?Ramp:interact && FleetCollision::AtAirlock(p)?Door:None;
        if(kind==None || kind<contact || (!interact && speed.z<-.05))return;
        const double score=std::hypot(p.x,p.z-(cargo(p) && p.z<CargoDeck::front?CargoDeck::rear:ExplorerCabin::sill));
        if(kind==contact && (score>distance || (score==distance && hull.owner>=ship->owner)))return;
        ship=&hull;contact=kind;local=p;velocity=speed;distance=score;
    }
};

// Brake relative to the moving hull, never against the planet-frame orbital speed.
// Return delta-v instead of setting velocity, so the two half-burn steps still
// integrate gravity and a pilot can feather the approach without overshoot.
inline V MatchVelocity(const ExplorerDrop& drop,const std::vector<Ship>& ships,
                       int system,double maxBurn){
    const Ship* target=nullptr;
    double best=150.*150.;
    for(const auto& ship:ships){
        if(!FleetCollision::Present(ship,system,drop.body))continue;
        const auto delta=drop.position-ship.position;
        double distance2=glm::dot(delta,delta);
        if(ship.variant==Multiplayer::StationHub){
            const auto local=glm::transpose(Frame(ship.axes))*delta;
            const double dr=std::max(0.,std::hypot(local.x,local.z)-Multiplayer::HubRadius);
            distance2=dr*dr+local.y*local.y;
        }else if(Multiplayer::GrandYacht(ship.variant)){
            // A suit at the Zenith's bow is already more than 150 m from
            // its flight origin. Measure range to the hull, as for the hub.
            const ShipDeployment::Envelope bounds(ship);
            const auto local=glm::transpose(bounds.axes)*(drop.position-bounds.centre);
            const auto gap=local-glm::clamp(local,-bounds.half,bounds.half);
            distance2=glm::dot(gap,gap);
        }
        if(distance2<best){best=distance2;target=&ship;}
    }
    if(!target || !(maxBurn>0))return {};
    const auto offset=drop.position-target->position;
    const auto delta=Velocity(*target,false,offset)-drop.velocity;
    return delta*(maxBurn/std::max(maxBurn,glm::length(delta)));
}
inline const SurfaceWalls& Skin(const Ship& ship,bool rotor){
    const auto& hull=FleetCollision::Geometry(ship);
    return rotor?hull.rotor:hull.fixed;
}
inline glm::vec2 Flat(glm::vec3 look){
    const glm::vec2 horizontal(look.x,look.z);
    return glm::length(horizontal)>.001f?glm::normalize(horizontal):glm::vec2(0,1);
}

// Prefer the face under the soles. Switching the pack off also arms a
// turn toward a nearby solid face, independent of camera roll and pitch.
inline bool Attach(ExplorerDrop& drop,const Ship& ship,unsigned generation,int system,bool pack,
                   const Frame& frame,glm::vec3 front,glm::vec3 up,AstronautMesh::Style style){
    if(pack || drop.downed || drop.boots.Locked() ||
       ship.owner>=Multiplayer::MaxShips || !FleetCollision::Present(ship,system,drop.body))return false;
    const V offset=drop.position-ship.position;
    if(!FleetCollision::Near(ship,offset,1.1) || !MagneticBoots::Allowed(drop,ship,ship.grounded))return false;
    if(FleetCollision::CrewApproach(ship,glm::transpose(Frame(ship.axes))*offset))return false;
    const auto view=ExplorerDrop::ViewAxes(up,front);
    for(bool rotor:{false,true}){
        if(rotor && ship.variant!=Multiplayer::EnduranceHull)continue;
        const Frame inverse=glm::transpose(Support(ship,rotor));
        const Frame approach=inverse*glm::transpose(frame)*Frame(view);
        const auto speed=inverse*(drop.velocity-Velocity(ship,rotor,offset));
        if(glm::length(speed)>3.6)continue;
        Frame tangent=approach;
        V pelvis=inverse*offset;
        SurfaceCollision skin(pelvis,{},SurfaceCollision::Shape::Standing,{},0,tangent[1]);
        Skin(ship,rotor).Collect(skin,Frame(1),{});
        V normal{};
        constexpr double range=ExplorerDrop::clearance+MagneticBoots::reach;
        double h=skin.Floor({},-2.,&normal);
        double standOff=0;
        const bool align=h< -range || h>-.70;
        if(align){
            if(!drop.boots.seekHull)continue;
            const double distance=skin.NearestSupport(range,normal);
            if(distance<.28)continue;
            // A sideways suit may already have its shoulder against the
            // wall. Only stand up if the helmet has space to swing clear.
            standOff=std::max(0.,ExplorerDrop::clearance-distance);
            const auto rise=normal*(standOff+.78);
            SurfaceCollision clearance(pelvis,rise,SurfaceCollision::Shape::Camera);
            Skin(ship,rotor).Collect(clearance,Frame(1),{});
            if(glm::distance(clearance.Sweep(rise),rise)>1.e-5)continue;
            tangent=glm::mat3_cast(glm::dquat(glm::normalize(approach[1]),normal))*approach;
            pelvis+=normal*standOff;
            h=-distance-standOff;
        }
        if(glm::dot(speed,normal)>(drop.boots.seekHull?.35:.08))continue;
        auto& b=drop.boots;
        b={};
        b.owner=int(ship.owner);b.generation=generation;b.rotor=rotor;
        b.pelvis=pelvis;b.tangent=tangent;b.view=view;
        b.standOff=standOff;
        if(align)b.tilt=glm::normalize(glm::quat_cast(glm::mat3(glm::transpose(tangent)*approach)));
        b.supportUp=glm::vec3(frame*Support(ship,rotor)*tangent[1]);
        b.suit.style=style;
        b.suit.Advance(0,{},glm::vec2(0,1),false,MagneticBoots::traction,0,
            [&](glm::vec2 p){return float(align?h:skin.Floor(tangent*V(p.x,0,p.y),h-.3));});
        // Settle from the actual approach height and preserve lateral drift.
        b.suit.SetAirborneMotion(0,glm::vec3(glm::transpose(tangent)*speed));
        return true;
    }
    return false;
}

// Return true when the hull supplied this frame's motion. A released
// walker keeps the surface velocity, including spin and the last stride.
inline bool Step(ExplorerDrop& drop,const Ship& ship,unsigned generation,int system,bool pack,
                 const Frame& frame,glm::vec3& front,glm::vec3& up,glm::vec2 input,
                 bool run,bool firstPerson,float dt,const std::vector<Ship>& ships,float gear){
    auto& b=drop.boots;
    if(!b.Locked())return false;
    if(pack || drop.downed || ship.owner!=unsigned(b.owner) ||
       generation!=b.generation || !FleetCollision::Present(ship,system,drop.body) ||
       !MagneticBoots::Allowed(drop,ship,ship.grounded) ||
       (b.rotor && ship.variant!=Multiplayer::EnduranceHull)){
        b.Release();
        return false;
    }
    const auto basis=Support(ship,b.rotor);
    const auto start=ship.position+basis*b.pelvis;
    SurfaceCollision skin(b.pelvis,{},SurfaceCollision::Shape::Standing,{},0,b.tangent[1]);
    Skin(ship,b.rotor).Collect(skin,Frame(1),{});
    V normal{};
    const double h=skin.Floor({},-2.,&normal);
    if(h< -1.18 || h>-.48+b.suit.StanceDrop()){
        b.Release();
        return false;
    }
    // Carry yaw and pitch with the hull. Ease through changes of slope
    // across a faceted roof without snapping the camera between triangles.
    const auto look=glm::transpose(b.view)*front;
    const V vertical=glm::normalize(glm::mix(b.tangent[1],normal,1.-std::exp(-8.*dt)));
    const V lateral=glm::normalize(glm::cross(vertical,b.tangent[2]));
    b.tangent=Frame(lateral,vertical,glm::cross(lateral,vertical));
    const Frame walking=basis*b.tangent;
    const float height=b.suit.Height();
    const auto floor=[&](glm::vec2 p){
        const auto point=b.tangent*V(p.x,0,p.y);
        return height+float(skin.Floor(point,h-.3));
    };
    const auto step=b.suit.Advance(dt,input,Flat(look),run,MagneticBoots::traction,0,
        floor,firstPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
    const auto request=walking*V(step.x,b.suit.Height()-height,step.y);
    SurfaceCollision walls(start,request,SurfaceCollision::Shape::Standing,{},0,walking[1]);
    for(const auto& other:ships){
        if(!FleetCollision::Present(other,system,drop.body) ||
           !FleetCollision::Near(other,start-other.position,walls.reach))continue;
        FleetCollision::Collect(walls,other,FleetCollision::Enclosed(other,ships),
                                other.owner==ship.owner?gear:-1.f);
    }
    const auto actual=walls.Sweep(request);
    const auto localStep=glm::transpose(basis)*actual;
    const double floorHeight=skin.Floor(localStep,-2.);
    b.view=glm::mat3(frame*walking);
    b.supportUp=b.view[1];
    if(b.contact<1)b.view*=glm::mat3_cast(glm::slerp(b.tilt,glm::quat(1,0,0,0),b.Weight()));
    front=glm::normalize(b.view*look);
    up=b.view[1];
    const auto moved=glm::transpose(walking)*actual;
    const glm::vec2 accepted(moved.x,moved.z);
    b.suit.ConstrainMotion(step,accepted);
    if(std::abs(moved.y-(b.suit.Height()-height))>1.e-5)b.suit.ConstrainHeight(height+float(moved.y));
    b.gait=std::fmod(b.gait+4.f*glm::length(accepted),RingDrive::turn);
    b.pelvis+=localStep;
    const V offset=basis*b.pelvis-walking[1]*(b.standOff*(1.-b.Weight()));
    const auto speed=b.suit.Velocity();
    drop.position=ship.position+offset;
    drop.velocity=Velocity(ship,b.rotor,offset)+walking*V(speed.x,b.suit.VerticalSpeed(),speed.y);
    // Never create an invisible walking plane past the edge of the hull.
    if(floorHeight<h-.3)b.Release();
    return true;
}
}
