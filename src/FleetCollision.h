#pragma once
#include "SurfaceCollision.h"
#include "SurfaceFleet.h"
#include "ShipDocking.h"
#include "ExplorerMesh.h"
#include "FighterMesh.h"
#include "MiningMesh.h"
#include "MissionMesh.h"
#include "LuxuryMesh.h"
#include "CargoMesh.h"
#include <memory>

// Static triangles are cached once per model. Moving panels are kept in
// their own local frames, with the same pivots and travel as Astronaut::Draw.
namespace FleetCollision {
using V=glm::dvec3;
using Frame=glm::dmat3;
using Ship=Multiplayer::ShipState;

inline const SurfaceWalls& Object(int id){
    struct Entry {
        std::unique_ptr<SurfaceWalls> walls;
        std::weak_ptr<const SharedProp::Model> source;
    };
    static std::array<Entry,Fleet::models.size()+SharedProp::limit> cache{};
    const bool imported=SharedProp::IsId(id);
    const auto slot=imported?id-SharedProp::first:0;
    auto& entry=cache[imported?Fleet::models.size()+slot:id];
    if(!entry.walls || (imported && entry.source.lock()!=Fleet::shared[slot])){
        std::vector<AstronautMesh::Vertex> vertices;
        Fleet::Builder builder{vertices,false};
        if(imported){
            entry.source=Fleet::shared[slot];
            SharedProp::Append(builder,*Fleet::shared[slot]);
        }else Fleet::Get(id).generate(builder);
        entry.walls=std::make_unique<SurfaceWalls>();
        entry.walls->Build(vertices.data(),vertices.size());
    }
    return *entry.walls;
}

inline bool Enclosed(const Ship& s,const std::vector<Ship>& ships){
    if(!ShipDocking::Ready(s) || (s.variant!=Multiplayer::RangerHull && s.variant!=Multiplayer::EnduranceHull))return false;
    return std::any_of(ships.begin(),ships.end(),[&](const Ship& other){return ShipDocking::RingPair(s,other);});
}

inline void Tunnel(SurfaceCollision& contacts,const Ship& ship,const Frame& axes,V origin){
    static const auto mesh=[](){
        std::vector<AstronautMesh::Vertex> vertices;
        RingInterior::Hall(vertices,true);
        return vertices;
    }();
    // Match the ramp shear used by the renderer for remote docking ports.
    const double slope=(ExplorerCabin::deck-ship.rampFoot)/(ExplorerCabin::sill-ExplorerCabin::edge);
    const auto vertex=[&](V p){
        p.y+=(p.z-ExplorerCabin::sill)*slope;
        return origin-contacts.centre+axes*p;
    };
    for(size_t i=0;i<mesh.size();i+=3)
        contacts.Triangle(vertex(mesh[i].position),vertex(mesh[i+1].position),vertex(mesh[i+2].position));
}

struct Hull {
    SurfaceWalls fixed,gate,rotor;
    std::array<SurfaceWalls,ExplorerCabin::leafCount> leaves;
    std::vector<glm::vec3> ramp;

    explicit Hull(const Ship& s){
        std::vector<AstronautMesh::Vertex> mesh;
        int door=0,hinge=0,end=0,rotorEnd=0;
        if(s.carrier)CargoMesh::Append(mesh,door,hinge,end,true,s.variant);
        else if(s.fighter)FighterMesh::Append(mesh,door,hinge,true);
        else if(Multiplayer::LuxuryTier(s.variant))LuxuryMesh::Append(mesh,door,hinge,true,s.variant==2);
        else if(s.variant==3 || s.variant==4)MiningMesh::Append(mesh,door,hinge,true,s.variant==4);
        else if(s.variant==Multiplayer::RangerHull || s.variant==Multiplayer::EnduranceHull)
            MissionMesh::Append(mesh,door,hinge,true,s.variant==Multiplayer::EnduranceHull,&rotorEnd);
        else ExplorerMesh::Append(mesh,door,hinge,true);
        if(rotorEnd)rotor.Build(mesh.data(),rotorEnd);
        fixed.Build(mesh.data()+rotorEnd,door-rotorEnd);
        const int length=(hinge-door)/ExplorerCabin::leafCount;
        for(int i=0;i<ExplorerCabin::leafCount;++i)leaves[i].Build(mesh.data()+door+i*length,length);
        if(s.carrier)gate.Build(mesh.data()+end,mesh.size()-end);
        else end=int(mesh.size());
        for(int i=hinge;i<end;++i)ramp.push_back(mesh[i].position);
    }

    void Collect(SurfaceCollision& contacts,const Ship& s,const Frame& axes,V origin,bool enclosed=false,bool includeRotor=true)const{
        fixed.Collect(contacts,axes,origin);
        if(includeRotor && s.variant==Multiplayer::EnduranceHull)rotor.Collect(contacts,axes*Frame(s.rotor.Rotation()),origin);
        if(s.carrier){
            const auto hinge=origin+axes*V(0,CargoDeck::floor,CargoDeck::rear);
            gate.Collect(contacts,axes*glm::mat3_cast(glm::angleAxis(double(CargoDeck::GateAngle(float(s.cargoOpen))),V(1,0,0))),hinge);
        }
        if(glm::distance(contacts.centre,origin)>contacts.reach+13.+contacts.lookUp)return;
        if(enclosed)Tunnel(contacts,s,axes,origin);
        for(int i=0;i<ExplorerCabin::leafCount;++i)
            leaves[i].Collect(contacts,axes,origin+axes[0]*double(ExplorerCabin::LeafOffset(i,s.hatch)));
        const double extension=ExplorerCabin::RampExtension(s.ramp);
        if(extension<=0)return;
        // Non-rigid extension and slope cannot use SurfaceWalls' rigid inverse.
        const auto base=origin-contacts.centre+axes*V(0,ExplorerCabin::deck,ExplorerCabin::sill);
        const auto point=[&](V p){
            p.z*=extension;
            p.y+=p.z*(s.carrier?CargoDeck::passageSlope:(ExplorerCabin::deck-s.rampFoot)/(ExplorerCabin::sill-ExplorerCabin::edge));
            return base+axes*p;
        };
        for(size_t i=0;i<ramp.size();i+=3)contacts.Triangle(point(ramp[i]),point(ramp[i+1]),point(ramp[i+2]));
    }
};

inline const Hull& Geometry(const Ship& s){
    constexpr unsigned fighter=Multiplayer::LastHull+1,carrier=fighter+1;
    static std::array<std::unique_ptr<Hull>,carrier+1> cache;
    auto& mesh=cache[Multiplayer::GrandYacht(s.variant)?s.variant:s.carrier?carrier:s.fighter?fighter:s.variant<fighter?s.variant:0];
    if(!mesh)mesh=std::make_unique<Hull>(s);
    return *mesh;
}
inline bool Present(const Ship& s,int system,int body){
    return s.body==body && s.system==system && s.health>0 && !s.InPassage();
}
inline bool Near(const Ship& s,V relative,double reach){
    return glm::length(relative)<(s.carrier?90.:s.variant==Multiplayer::EnduranceHull?35.:24.)+reach;
}

inline void Collect(SurfaceCollision& contacts,const Ship& s,bool enclosed=false){
    if(Near(s,contacts.centre-s.position,contacts.reach+contacts.lookUp))
        Geometry(s).Collect(contacts,s,Frame(s.axes),s.position,enclosed);
}

// Rebase both endpoints onto the ship's current transform. Shared orbital
// velocity must not turn into a hundreds-of-metres sweep through the cabin.
inline bool Sweep(const Ship& s,V before,V& position,V& velocity,V up,double dt,const Ship* previous=nullptr,
                  double* impactSpeed=nullptr,bool enclosed=false){
    const Frame axes(s.axes);
    const auto relative=position-s.position;
    const V start=previous?axes*(glm::transpose(Frame(previous->axes))*(before-previous->position)):
        (before-s.position)+s.velocity*dt;
    const auto travel=relative-start;
    if(!Near(s,start,glm::length(travel)+1.1))return false;
    const auto& hull=Geometry(s);
    const auto surface=s.velocity+glm::cross(s.angularVelocity,relative);
    auto speed=velocity-surface;
    auto accepted=travel;
    // Sweep the moving trusses in their own frame. Even a stationary suit
    // can be struck between ticks. Remote ships may lack a prior snapshot.
    if(s.variant==Multiplayer::EnduranceHull){
        const auto axis=axes[1];
        const double angle=previous?std::remainder(double(s.rotor.Angle()-previous->rotor.Angle()),double(RingDrive::turn)):
            s.rotor.Speed()*dt;
        const V from=glm::angleAxis(-angle,axis)*start;
        const V delta=relative-from;
        SurfaceCollision ring(from,delta,SurfaceCollision::Shape::Flying,{},0,up);
        hull.rotor.Collect(ring,axes*Frame(s.rotor.Rotation()),{});
        const V spin=glm::cross(-axis*double(s.rotor.Speed()),relative);
        auto localSpeed=speed-spin;
        const V result=ring.Sweep(delta,&localSpeed,impactSpeed);
        if(glm::distance(result,delta)>1e-9){
            accepted=from+result-start;
            speed=spin+localSpeed;
        }
    }
    // Resolve the corrected path against the stationary yoke and airlock.
    SurfaceCollision contacts(start,accepted,SurfaceCollision::Shape::Flying,{},0,up);
    hull.Collect(contacts,s,axes,{},enclosed,false);
    accepted=contacts.Sweep(accepted,&speed,impactSpeed);
    if(glm::distance(accepted,travel)<1e-9)return false;
    position=s.position+start+accepted;
    velocity=surface+speed;
    return true;
}

inline bool AtAirlock(V local){
    return std::abs(local.x)<1.85 && local.z<=ExplorerCabin::sill &&
           local.z>=ExplorerCabin::sill-2.7 && local.y>=ExplorerCabin::deck+.38 && local.y<=.65;
}
inline bool OnBridge(const Ship& s,V local){
    if(!s.open || s.hatch<.999f || !s.rampEnabled || s.ramp<.999f || std::abs(local.x)>.72 ||
       local.z<ExplorerCabin::edge+.38 || local.z>ExplorerCabin::sill+.25)return false;
    const double t=glm::clamp((local.z-ExplorerCabin::sill)/(ExplorerCabin::edge-ExplorerCabin::sill),0.,1.);
    const auto floor=glm::mix(double(ExplorerCabin::deck),double(s.rampFoot),t);
    return local.y>=floor+.60 && local.y<=floor+1.38;
}
}
