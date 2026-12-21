#pragma once
#include "FleetShapes.h"
#include "SurfaceCollision.h"
#include "SurfaceFleet.h"
#include "ShipDocking.h"
#include "ExplorerMesh.h"
#include "LightFleetMesh.h"
#include "FighterMesh.h"
#include "MiningMesh.h"
#include "MissionMesh.h"
#include "StationMesh.h"
#include "LuxuryMesh.h"
#include "CargoMesh.h"
#include "DockingPort.h"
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
    if(s.Moored() && !Multiplayer::Station(s.variant))return true;
    if(!ShipDocking::Ready(s))return false;
    return std::any_of(ships.begin(),ships.end(),[&](const Ship& other){return ShipDocking::Enclosed(s,other);});
}

inline void Tunnel(SurfaceCollision& contacts,const Ship& ship,const Frame& axes,V origin){
    static const auto mesh=[](){
        std::vector<AstronautMesh::Vertex> vertices;
        RingInterior::Hall(vertices,true);
        return vertices;
    }();
    const auto hall=ExplorerCabin::HallTransform(ship.carrier!=0,ship.rampFoot);
    const auto base=origin-contacts.centre+axes*V(hall[3]);
    const Frame frame=axes*Frame(glm::mat3(hall));
    const auto vertex=[&](V p){return base+frame*p;};
    for(size_t i=0;i<mesh.size();i+=3)
        contacts.Triangle(vertex(mesh[i].position),vertex(mesh[i+1].position),vertex(mesh[i+2].position));
}

struct Hull {
    SurfaceWalls fixed,gate,gateToe,rotor;
    SurfaceWalls collar,shutter,sleeve;
    std::array<SurfaceWalls,ShipLandingGear::Count> gear;
    std::array<SurfaceWalls,ExplorerCabin::leafCount> leaves;
    std::vector<glm::vec3> ramp;

    explicit Hull(const Ship& s){
        std::vector<AstronautMesh::Vertex> mesh;
        if(Multiplayer::Station(s.variant)){
            StationMesh::Append(mesh,true,s.variant);
            fixed.Build(mesh.data(),mesh.size());
            return;
        }
        ShipLandingGear::Parts movingGear;
        int door=0,hinge=0,end=0,rotorEnd=0;
        if(s.carrier)CargoMesh::Append(mesh,door,hinge,end,true,s.variant,nullptr,nullptr,&movingGear);
        else if(s.fighter)FighterMesh::Append(mesh,door,hinge,true,&movingGear);
        else if(Multiplayer::LightFleet(s.variant))LightFleetMesh::Append(mesh,door,hinge,true,s.variant,&movingGear);
        else if(Multiplayer::LuxuryTier(s.variant))LuxuryMesh::Append(mesh,door,hinge,true,s.variant==2,&movingGear);
        else if(s.variant==3 || s.variant==4)MiningMesh::Append(mesh,door,hinge,true,s.variant==4,&movingGear);
        else if(s.variant==Multiplayer::RangerHull || s.variant==Multiplayer::EnduranceHull)
            MissionMesh::Append(mesh,door,hinge,true,s.variant==Multiplayer::EnduranceHull,&rotorEnd,&movingGear);
        else ExplorerMesh::Append(mesh,door,hinge,true,false,true,false,FleetArt::Service::Expedition,
                                  ExplorerMesh::Airframe::Standard,&movingGear);
        if(ShipDocking::Bottom(s) || ShipDocking::Ring(s)){
            DockingPort::Cut(mesh,rotorEnd,door,hinge);
            DockingPort::Mesh parts;
            DockingPort::Frame(parts,true);
            collar.Build(parts.data(),parts.size());
            parts.clear();DockingPort::Panel(parts,true);
            shutter.Build(parts.data(),parts.size());
            parts.clear();DockingPort::Sleeve(parts,true);
            sleeve.Build(parts.data(),parts.size());
        }
        if(rotorEnd)rotor.Build(mesh.data(),rotorEnd);
        fixed.Build(mesh.data()+rotorEnd,door-rotorEnd);
        const int count=s.variant==Multiplayer::LyraHull?1:ExplorerCabin::leafCount;
        const int length=(hinge-door)/count;
        for(int i=0;i<count;++i)leaves[i].Build(mesh.data()+door+i*length,length);
        if(s.carrier){
            const size_t tip=mesh.size()-CargoDeck::toeVertices;
            gate.Build(mesh.data()+end,tip-end);
            gateToe.Build(mesh.data()+tip,CargoDeck::toeVertices);
        }
        else end=int(mesh.size());
        for(int i=hinge;i<end;++i)ramp.push_back(mesh[i].position);
        for(int i=0;i<ShipLandingGear::Count;++i)
            if(!movingGear[i].empty())gear[i].Build(movingGear[i].data(),movingGear[i].size());
    }

    // Use the same actuator phases as the renderer, including reversals.
    void CollectGear(SurfaceCollision& contacts,const Ship& s,const Frame& axes,V origin,float phase)const{
        const float raised=s.grounded?0.f:phase>=0.f?phase:float(s.gearUp);
        for(int i=0;i<ShipLandingGear::Count;++i){
            const auto motion=ShipLandingGear::Transform(i,raised,true,s.variant,s.fighter,s.carrier);
            gear[i].Collect(contacts,axes*Frame(motion),origin+axes*V(motion[3]));
        }
    }

    void Collect(SurfaceCollision& contacts,const Ship& s,const Frame& axes,V origin,bool enclosed=false,bool includeRotor=true,
                 float floorCycle=0,float gearPhase=-1)const{
        fixed.Collect(contacts,axes,origin);
        if(Multiplayer::Station(s.variant))return;
        CollectGear(contacts,s,axes,origin,gearPhase);
        if(includeRotor && s.variant==Multiplayer::EnduranceHull)rotor.Collect(contacts,axes*Frame(s.rotor.Rotation()),origin);
        if(s.carrier){
            const CargoDeck::GatePose panel(s);
            const auto frame=axes*panel.axes;
            const auto hinge=origin+axes*panel.hinge;
            gate.Collect(contacts,frame,hinge);
            gateToe.Collect(contacts,frame,hinge+frame*panel.toe);
        }
        const bool floorDock=ShipDocking::Bottom(s) || (ShipDocking::Ring(s) && s.Moored());
        if(ShipDocking::Bottom(s) || ShipDocking::Ring(s)){
            collar.Collect(contacts,axes,origin);
            const float opening=ShipDocking::Lift::Door(floorCycle);
            const double x=DockingPort::Slide(opening),y=DockingPort::Drop(opening);
            shutter.Collect(contacts,axes,origin+axes*V(x,y,0));
            shutter.Collect(contacts,Frame(-axes[0],axes[1],-axes[2]),origin+axes*V(-x,y,2*DockingPort::z));
            if(enclosed && floorDock)sleeve.Collect(contacts,axes,origin);
        }
        if(enclosed && !floorDock){
            const auto start=origin+axes[2]*double(s.carrier?CargoDeck::rear:ExplorerCabin::sill);
            const auto length=s.carrier?CargoDeck::rampLength:ExplorerCabin::sill-ExplorerCabin::edge;
            if(glm::distance(contacts.centre,start)<=contacts.reach+length+3.+contacts.lookUp)
                Tunnel(contacts,s,axes,origin);
        }
        if(glm::distance(contacts.centre,origin)>contacts.reach+13.+contacts.lookUp)return;
        if(s.variant==Multiplayer::LyraHull){
            const auto pose=LyraRamp::Sample(s.hatch,s.ramp,s.rampFoot);
            leaves[0].Collect(contacts,axes*Frame(pose.leaf),origin+axes*V(pose.leaf[3]));
            if(pose.extended){
                const auto count=ramp.size()/2;
                for(size_t part=0;part<2;++part){
                    const auto& m=pose.panels[part];
                    const V base=origin-contacts.centre+axes*V(m[3]);
                    const auto frame=axes*Frame(m);
                    const auto point=[&](size_t i){return base+frame*V(ramp[i]);};
                    for(size_t i=part*count;i<(part+1)*count;i+=3)
                        contacts.Triangle(point(i),point(i+1),point(i+2));
                }
            }
            return;
        }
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
    auto& mesh=cache[Multiplayer::CarrierVariant(s.variant)?s.variant:s.carrier?carrier:s.fighter?fighter:s.variant<fighter?s.variant:0];
    if(!mesh)mesh=std::make_unique<Hull>(s);
    return *mesh;
}
inline bool Present(const Ship& s,int system,int body){
    return s.body==body && s.system==system && s.health>0 && !s.InTransit();
}
inline bool Near(const Ship& s,V relative,double reach){
    if(Multiplayer::Station(s.variant))
        return glm::length(relative)<(s.variant==Multiplayer::StationHub?Multiplayer::HubRadius+1.:55.)+reach;
    return glm::length(relative)<std::max(24.,ShipDocking::Radius(s))+reach;
}

inline void Collect(SurfaceCollision& contacts,const Ship& s,bool enclosed=false,float gearPhase=-1){
    if(Near(s,contacts.centre-s.position,contacts.reach+contacts.lookUp))
        Geometry(s).Collect(contacts,s,Frame(s.axes),s.position,enclosed,true,0,gearPhase);
}

// Reserve the open throat for the incoming suit. The magnetic hull search
// can otherwise choose the nearest jamb while the player is crossing it.
inline bool CrewApproach(const Ship& s,V point){
    return !Multiplayer::Station(s.variant) && s.open && s.hatch>=.999f &&
        point.z>=ExplorerCabin::sill-1.35 && point.z<=ExplorerCabin::innerStop+.45 &&
        std::abs(point.x)<ExplorerCabin::halfDoor && point.y>=ExplorerCabin::deck+.4 &&
        point.y<=ExplorerCabin::CameraCeiling(ExplorerCabin::sill)-.4;
}

// Slide along a bevel into the same clear opening used by cabin movement.
// Spend the existing travel budget, then sweep the result against the hull.
inline void GuideCrew(const Ship& s,const Frame& axes,V start,V up,V& travel,V& speed){
    if(!s.open || s.hatch<.999f || glm::dot(speed,speed)>25.)return;
    const auto inverse=glm::transpose(axes);
    const V point=inverse*start;
    if(point.z>=ExplorerCabin::sill || !CrewApproach(s,point))return;
    const V step=inverse*travel;
    if(step.z<=0 || std::abs(step.x)>step.z || std::abs(step.y)>step.z)return;
    // Rolled suits need more shoulder room beside the helmet and boots.
    const double halfWidth=(ExplorerCabin::hatchClearance-.03)*std::max(0.,1.-std::abs(glm::dot(up,axes[0])));
    const auto next=point+step;
    const double x=glm::clamp(next.x,-halfWidth,halfWidth);
    const double y=glm::clamp(next.y,ExplorerCabin::deck+.94,ExplorerCabin::CameraCeiling(ExplorerCabin::sill)-.95);
    const V correction(x-next.x,y-next.y,0.);
    const double gap=glm::length(correction);
    if(gap<1.e-6)return;
    const double advance=std::max(0.,ExplorerCabin::outerStop-point.z);
    const V guided=step+correction*std::min(1.,step.z/std::max(gap,advance));
    travel=axes*guided*std::min(1.,glm::length(step)/glm::length(guided));
    auto localSpeed=inverse*speed;
    if(correction.x*localSpeed.x<0)localSpeed.x=0;
    if(correction.y*localSpeed.y<0)localSpeed.y=0;
    speed=axes*localSpeed;
}

// Rebase both endpoints onto the ship's current transform. Shared orbital
// velocity must not turn into a hundreds-of-metres sweep through the cabin.
inline bool Sweep(const Ship& s,V before,V& position,V& velocity,V up,double dt,const Ship* previous=nullptr,
                  double* impactSpeed=nullptr,bool enclosed=false,float gearPhase=-1,bool crew=false){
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
    if(crew && !enclosed)GuideCrew(s,axes,start,up,accepted,speed);
    SurfaceCollision contacts(start,accepted,SurfaceCollision::Shape::Flying,{},0,up);
    hull.Collect(contacts,s,axes,{},enclosed,false,0,gearPhase);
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
// Crossing the pressure door transfers the suit to the moving cabin frame.
// The ramp is independent and may be completely stowed during EVA.
inline bool ThroughHatch(const Ship& s,V local){
    return s.open && s.hatch>=.999f && std::abs(local.x)<ExplorerCabin::hatchClearance &&
        local.z>=ExplorerCabin::sill && local.z<=ExplorerCabin::innerStop+.45 &&
        local.y>=ExplorerCabin::deck+.84 && local.y<=ExplorerCabin::CameraCeiling(ExplorerCabin::sill)-.88;
}
// A hatch crossing takes precedence over a ramp, and a ramp over an
// interaction with a nearby door. Compare contacts in metres, independently
// of the order in which the server delivered the hulls.
struct GroundBoarding {
    enum Contact { None, Door, Ramp, Gate, Hatch };
    const Ship* ship=nullptr;
    V local{};
    Contact contact=None;
    double score=0;
    void Consider(const Ship& s,V p,V velocity,bool interact){
        using C=ExplorerCabin;
        Contact kind=None;
        double distance=0;
        if(ThroughHatch(s,p)){
            kind=Hatch;
            distance=std::hypot(p.x,p.y-C::deck-.88);
        }else{
            const bool gate=s.carrier && s.GateReady() && CargoDeck::OnRamp(p) &&
                            std::abs(p.x)<=CargoDeck::rampWidth*.5-.44;
            const bool ramp=s.open && s.hatch>=.999f && s.rampEnabled && s.ramp>=.999f &&
                            std::abs(p.x)<C::rampHalfWidth && p.z>=C::edge && p.z<C::sill;
            if(gate || ramp){
                const double floor=gate?CargoDeck::Level(p):glm::mix(double(s.rampFoot),double(C::deck),
                                                     (p.z-C::edge)/(C::sill-C::edge));
                const double gap=std::abs(p.y-floor-.88);
                if(gap<=.48){
                    kind=gate?Gate:Ramp;
                    // Prefer the deck at boot height, then the aisle being entered.
                    distance=gap+.05*std::abs(p.x)/(gate?CargoDeck::rampWidth*.5:C::rampHalfWidth)
                             -.08*glm::clamp(velocity.z,-1.,1.);
                }
            }
            if(kind==None && interact && std::abs(p.x)<=2.75 && std::abs(p.y+C::belly)<=3.5 &&
               p.z>=-15 && p.z<=C::sill-.1){
                kind=Door;
                distance=std::hypot(p.x,p.z-C::edge);
            }
        }
        if(kind==None)return;
        const int rank=kind==Gate?int(Ramp):int(kind);
        const int best=contact==Gate?int(Ramp):int(contact);
        if(ship && (rank<best || (rank==best && (distance>score ||
           (distance==score && s.owner>=ship->owner)))))return;
        ship=&s;local=p;contact=kind;score=distance;
    }
};
inline bool OnBridge(const Ship& s,V local){
    if(!s.open || s.hatch<.999f || !s.rampEnabled || s.ramp<.999f || std::abs(local.x)>.72 ||
       local.z<ExplorerCabin::edge+.38 || local.z>ExplorerCabin::sill+.25)return false;
    const double t=glm::clamp((local.z-ExplorerCabin::sill)/(ExplorerCabin::edge-ExplorerCabin::sill),0.,1.);
    const auto floor=glm::mix(double(ExplorerCabin::deck),double(s.rampFoot),t);
    return local.y>=floor+.60 && local.y<=floor+1.38;
}
}
