#pragma once
#include "ExplorerCabin.h"
#include "CargoVehicles.h"

// Prop positions are the bottom centre of the mesh in hull-local metres.
// Both the placement preview and the host use the walking player's deck.
namespace CabinProps {
using V=glm::dvec3;
using Axes=glm::dmat3;

inline ExplorerCabin Layout(const Multiplayer::ShipState& ship,glm::vec3 crew){
    ExplorerCabin cabin;
    cabin.feet={crew.x,crew.z};
    cabin.carrier=ship.carrier!=0;
    // A floating item can reach the cargo ceiling below the upper deck.
    cabin.upper=cabin.carrier && crew.y>CargoGravity::ceiling+.05;
    cabin.luxury=Multiplayer::LuxuryTier(ship.variant);
    cabin.grand=Multiplayer::GrandYacht(ship.variant);
    cabin.sky=cabin.grand && crew.y>=GrandDeck::floor-.05f;
    cabin.chairs=!ship.carrier && !ship.fighter && Multiplayer::StandardCabin(ship.variant);
    cabin.open=ship.open!=0;
    cabin.door=ship.hatch;
    cabin.rampEnabled=ship.rampEnabled!=0;
    cabin.ramp=ship.ramp;
    cabin.rampFoot=ship.rampFoot;
    cabin.loading=ship.cargoOpen!=0;
    return cabin;
}

inline bool Inside(const ExplorerCabin& cabin){
    if(cabin.upper)return cabin.carrier && cabin.CanStand(cabin.feet);
    if(cabin.Inside())return true;
    // CargoFloor also covers the exposed bridge and lowered stern gate.
    return cabin.carrier && CargoDeck::Inside({cabin.feet.x,0,cabin.feet.y});
}

inline double Floor(const ExplorerCabin& cabin,glm::dvec2 p){
    if(cabin.upper)return cabin.UpperFloor();
    if(cabin.carrier && CargoDeck::Inside({p.x,0,p.y}))return CargoDeck::Level({p.x,0,p.y});
    return ExplorerCabin::deck;
}

// A surface prop cannot bypass clearance by being placed inside a wall,
// furniture or a different storey from the player.
inline bool Contains(const ExplorerCabin& cabin,glm::dvec3 p){
    if(p.y>=ExplorerCabin::deck-.05 && p.y<=ExplorerCabin::ceiling &&
       std::abs(p.x)<(cabin.luxury?LuxuryMesh::wall:1.65f) &&
       p.z>ExplorerCabin::sill && p.z<3.)return true;
    if(!cabin.carrier)return false;
    if(cabin.grand && p.y>=GrandDeck::floor-.05 && p.y<GrandDeck::ceiling)return GrandDeck::CanStand({p.x,p.z});
    if(CargoDeck::Inside(p) && p.y>=CargoDeck::Level(p)-.05 && p.y<=CargoGravity::ceiling)return true;
    return p.y>=ExplorerCabin::upperDeck-.05 && p.y<=ExplorerCabin::upperCeiling &&
           std::abs(p.x)<=8 && p.z>=-18 && p.z<=6 && 5*std::abs(p.x)+4*p.z<=44;
}

inline bool Cargo(const ExplorerCabin& cabin){
    return cabin.carrier && !cabin.upper && CargoDeck::Inside({cabin.feet.x,0,cabin.feet.y});
}

inline BayPhysics::Bounds Room(const ExplorerCabin& cabin,V centre,V extent){
    if(cabin.GrandSalon())return {{-7.2,GrandDeck::floor,-14.3},{7.2,GrandDeck::ceiling,2.3}};
    if(cabin.upper)return {{-8,ExplorerCabin::upperDeck,-18},{8,ExplorerCabin::upperCeiling,6}};
    if(Cargo(cabin)){
        // Use the high side of the sloping recess for the contact plane.
        const double floor=CargoDeck::Level({std::abs(centre.x)+extent.x,0,centre.z-extent.z});
        return {{-CargoDeck::halfWidth,floor,CargoDeck::rear},
                { CargoDeck::halfWidth,CargoGravity::ceiling,CargoDeck::front}};
    }
    const double wall=cabin.luxury?LuxuryMesh::wall:ExplorerCabin::liningX;
    return {{-wall,ExplorerCabin::deck,ExplorerCabin::sill},{wall,ExplorerCabin::ceiling,3}};
}

inline bool Clear(const ExplorerCabin& cabin,glm::dvec2 p){
    if(Cargo(cabin))return CargoDeck::Inside({p.x,0,p.y},.1);
    if(!cabin.upper && p.y<=ExplorerCabin::innerStop)return false;
    // ChairBlock reserves shoulder room for a walking suit. The actual
    // seat fronts stop at |x|=.78, leaving space for a centred crate.
    if(cabin.chairs && !cabin.upper && std::abs(p.x)<=.68 && p.y<=PilotSeat::rearClearance)return true;
    return cabin.CanStand(glm::vec2(p));
}

inline bool Rigid(Axes axes){
    return std::abs(glm::length(axes[0])-1.)<.001 && std::abs(glm::length(axes[1])-1.)<.001 &&
           std::abs(glm::dot(axes[0],axes[1]))<.001 && glm::length(axes[2]-glm::cross(axes[0],axes[1]))<.001;
}

// The projections of the upward-facing sides cover the entire footprint,
// even when the prop is tumbling. Sample the interiors as well as corners
// so a large imported mesh cannot straddle a desk, bulkhead or lift.
inline bool Footprint(const ExplorerCabin& cabin,V centre,Axes axes,V half){
    for(int i=0;i<3;++i){
        if(std::abs(axes[i].y)<1.e-6)continue;
        const V face=centre+axes[i]*std::copysign(half[i],axes[i].y);
        const int j=(i+1)%3,k=(i+2)%3;
        const int nx=int(std::ceil(half[j]/.15)),nz=int(std::ceil(half[k]/.15));
        for(int x=-nx;x<=nx;++x)for(int z=-nz;z<=nz;++z){
            const auto p=face+axes[j]*(half[j]*x/nx)+axes[k]*(half[k]*z/nz);
            if(!Clear(cabin,{p.x,p.z}))return false;
            if(cabin.carrier && std::abs(p.x)<.82 && std::abs(p.z+2.5)<.85)return false;
        }
    }
    return true;
}

// The original placement identifies the room. Moving props may rotate
// and leave arm's reach, but cannot enter a different room or deck.
inline bool Contained(const ExplorerCabin& cabin,V position,Axes axes,V half){
    if(!Inside(cabin) || !Rigid(axes) || !glm::all(glm::greaterThan(half,V(0))) ||
       !glm::all(glm::lessThanEqual(half,V(10.01))))return false;
    const V centre=position+axes[1]*half.y;
    BayPhysics::State body;
    body.axes=axes;
    const V extent=body.Extent(half);
    const auto bounds=Room(cabin,centre,extent);
    if(!glm::all(glm::greaterThanEqual(centre-extent,bounds.low-.015)) ||
       !glm::all(glm::lessThanEqual(centre+extent,bounds.high+.015)))return false;
    return Cargo(cabin) || Footprint(cabin,centre,axes,half);
}

inline bool Fits(const ExplorerCabin& cabin,V position,Axes axes,V half){
    if(!Contained(cabin,position,axes,half) || glm::length(axes[1]-V(0,1,0))>=.001)return false;
    const glm::dvec2 start(cabin.feet),target(position.x,position.z);
    const double reach=glm::distance(start,target);
    if(!(reach<=4.5 && std::abs(position.y-Floor(cabin,target))<=.015))return false;
    const auto local=glm::transpose(axes)*glm::dvec3(start.x-target.x,0,start.y-target.y);
    if(std::hypot(std::max(0.,std::abs(local.x)-half.x),
                  std::max(0.,std::abs(local.z)-half.z))<.50)return false;
    const double ceiling=cabin.GrandSalon()?GrandDeck::ceiling:cabin.upper?ExplorerCabin::upperCeiling:
                         Cargo(cabin)?CargoGravity::ceiling:ExplorerCabin::ceiling;
    if(position.y+2*half.y>ceiling-.05)return false;
    // Reject a reachable point behind a bulkhead, even if both ends fit.
    for(double d=.2;d<reach;d+=.2)
        if(!Clear(cabin,glm::mix(start,target,d/reach)))return false;
    if(Cargo(cabin)){
        const V extent=glm::abs(axes[0])*half.x+glm::abs(axes[2])*half.z;
        return std::abs(position.x)+extent.x<=CargoDeck::halfWidth-.1 &&
               position.z-extent.z>=CargoDeck::rear+.1 && position.z+extent.z<=CargoDeck::front-.1;
    }
    return true;
}

inline void Advance(VehiclePhysics::State& item,const Multiplayer::ShipState& ship,double seconds){
    auto& deck=item.deck;
    if(!Rigid(Axes(ship.axes)) || !Rigid(deck.axes) || !std::isfinite(glm::length(deck.position)) ||
       !std::isfinite(glm::length(ship.position)) || !std::isfinite(glm::length(ship.velocity)) ||
       !std::isfinite(glm::length(ship.angularVelocity)))return;
    if(seconds>0 && !item.condition.Destroyed()){
        BayPhysics::State before;
        before.axes=deck.axes;
        before.position=deck.position+deck.axes[1]*item.half.y;
        const auto cabin=Layout(ship,glm::vec3(before.position));
        const auto extent=before.Extent(item.half);
        const auto bounds=Room(cabin,before.position,extent);
        // Cabin items have no vehicle tie-downs. Wake a resting prop when
        // the hull accelerates and let floor friction resist sliding.
        const bool moving=!ship.grounded && (glm::length(ship.thrust)*ship.throttle>.001f ||
                                               glm::length(ship.angularVelocity)>.001);
        if(moving || before.position.y-extent.y>bounds.low.y+.005)deck.motion.loose=true;
        if(ship.gravity && !deck.motion.loose){
            CargoVehicles::Follow(item,ship);
            return;
        }
        const auto prior=deck;
        CargoGravity::Step(deck.position,deck.axes,deck.motion,item.half,V(0,item.half.y,0),
                           item.condition,ship,seconds,&bounds);
        const V centre=deck.position+deck.axes[1]*item.half.y;
        if(!Rigid(deck.axes) || !std::isfinite(glm::length(centre)) ||
           !std::isfinite(glm::length(deck.motion.velocity)) || !std::isfinite(glm::length(deck.motion.spin))){
            deck=prior;
        }else{
            bool clear=Contained(cabin,deck.position,deck.axes,item.half);
            // The rectangular hull has already received contact impulses.
            // Sweep across furniture between snapshots during fast turns.
            if(clear && !Cargo(cabin)){
                const double distance=glm::distance(before.position,centre);
                for(double d=.2;clear && d<distance;d+=.2)
                    clear=Footprint(cabin,glm::mix(before.position,centre,d/distance),deck.axes,item.half);
            }
            if(!clear){
                // Keep the last unobstructed footprint while allowing the
                // vertical fall to continue alongside a seat or bulkhead.
                deck.axes=before.axes;
                auto point=before.position;
                point.y=glm::clamp(centre.y,bounds.low.y+extent.y,bounds.high.y-extent.y);
                deck.position=point-deck.axes[1]*item.half.y;
                deck.motion.velocity.x=deck.motion.velocity.z=0;
                deck.motion.spin={};
            }
        }
    }
    CargoVehicles::Follow(item,ship);
}
}
