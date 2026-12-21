#pragma once
#include "ExplorerCabin.h"
#include "CargoVehicles.h"
#include "HubDeck.h"

// Prop positions are the bottom centre of the mesh in hull-local metres.
// Both the placement preview and the host use the walking player's deck.
namespace CabinProps {
using V=glm::dvec3;
using Axes=glm::dmat3;

// Fasten a ring prop in rotor space, including at the arc wrap.
inline bool OnRotor(V p){
    const double r=std::hypot(p.x,p.z);
    return r>RingDrive::radius-RingDrive::deckHeight && r<=RingDrive::radius+.003 &&
           std::abs(p.y-RingDrive::axisHeight)<RingDrive::halfWidth;
}
inline Axes Mount(const Multiplayer::ShipState& ship,V p){
    return ship.variant==Multiplayer::EnduranceHull && OnRotor(p)?Axes(ship.rotor.Rotation()):Axes(1);
}
inline Axes Tangent(V p){return Axes(RingDeck::Basis(float(std::atan2(p.z,p.x))));}
inline double RestRadius(Axes relative,V half){
    // Raise the centre enough for the long corners to clear even the
    // shallowest chord of the faceted floor and its raised tread.
    const double edge=std::abs(relative[0].z)*half.x+std::abs(relative[2].z)*half.z;
    constexpr double inner=RingDrive::radius-.036;
    return std::sqrt(std::max(0.,inner*inner-edge*edge));
}
inline bool RingFits(const ExplorerCabin& cabin,V p,Axes axes,V half,bool initial){
    if(!OnRotor(p) || !cabin.ring.aboard || cabin.ring.riding)return false;
    const Axes local=glm::transpose(Tangent(p))*axes;
    if(glm::length(local[1]-V(0,1,0))>.001 ||
       std::abs(std::hypot(p.x,p.z)-RestRadius(local,half))>.003)return false;
    const V extent=glm::abs(local[0])*half.x+glm::abs(local[2])*half.z;
    if(2*half.y+.12>RingDrive::deckHeight || std::abs(p.y-RingDrive::axisHeight)+extent.x>RingDeck::wall-.06)return false;
    const auto target=RingDeck::Address(glm::vec3(p));
    const float reach=float(extent.z*RingDrive::radius/(std::hypot(p.x,p.z)-2*half.y));
    if(std::abs(target.y)<reach+1.98f)return false;
    const int n=std::max(1,int(std::ceil(reach/.08f)));
    for(int j=-n;j<=n;++j)for(float sign:{-1.f,1.f})
        if(!RingDeck::Clear(target.x+sign*float(extent.x),target.y+reach*j/n,.065f))return false;
    if(!initial)return true;
    const auto& ring=cabin.ring;
    const glm::dvec2 delta(ring.lane-target.x,RingDeck::Along(ring.arc,target.y));
    const double distance=glm::length(delta);
    if(distance>4.5)return false;
    const V suit=glm::transpose(local)*V(delta.x,0,delta.y);
    if(std::hypot(std::max(0.,std::abs(suit.x)-half.x),std::max(0.,std::abs(suit.z)-half.z))<.52)return false;
    for(double d=.1;d<distance;d+=.1)
        if(!RingDeck::Clear(target.x+float(delta.x*d/distance),target.y+float(delta.y*d/distance),.04f))return false;
    return true;
}

// The upper half of the garage is abreast of reception and engineering.
// Its aft extent separates it from those decks even in freefall.
inline void LocateCruiseDeck(ExplorerCabin& cabin,glm::vec3 crew){
    if(crew.y<=CargoGravity::ceiling+.05 && CargoDeck::Inside(V(crew)))cabin.SetCruiseLevel(7);
    else cabin.SetCruiseHeight(crew.y);
    // A carried suit and its rescuer share the same side of the landing.
    if(cabin.intermediate>=5 && CruiseDeck::Stairs({crew.x,crew.z}))
        cabin.SetCruiseLevel(crew.z<(CruiseDeck::top+CruiseDeck::bottom)*.5f?5:6);
}

inline ExplorerCabin Layout(const Multiplayer::ShipState& ship,glm::vec3 crew){
    ExplorerCabin cabin;
    cabin.feet={crew.x,crew.z};
    cabin.carrier=ship.carrier!=0;
    cabin.endurance=ship.variant==Multiplayer::EnduranceHull;
    if(cabin.endurance && OnRotor(V(crew))){
        cabin.ring.drive=ship.rotor;
        cabin.ring.aboard=true;
        const auto address=RingDeck::Address(glm::transpose(ship.rotor.Rotation())*crew);
        cabin.ring.arc=address.y;cabin.ring.lane=address.x;
    }
    // A floating item can reach the cargo ceiling below the upper deck.
    cabin.upper=cabin.carrier && crew.y>CargoGravity::ceiling+.05;
    cabin.luxury=Multiplayer::LuxuryTier(ship.variant);
    cabin.grand=Multiplayer::GrandYacht(ship.variant);
    if(cabin.grand && cabin.carrier)LocateCruiseDeck(cabin,crew);
    cabin.SetFittings(ship.variant,ship.fighter,ship.carrier);
    cabin.open=ship.open!=0;
    cabin.door=ship.hatch;
    cabin.rampEnabled=ship.rampEnabled!=0;
    cabin.ramp=ship.ramp;
    cabin.rampFoot=ship.rampFoot;
    cabin.loading=ship.GateReady();
    return cabin;
}

inline bool Inside(const ExplorerCabin& cabin){
    if(cabin.ring.aboard)return !cabin.ring.riding && RingDeck::Clear(cabin.ring.lane,cabin.ring.arc,.02f);
    if(cabin.upper)return cabin.carrier && cabin.CanStand(cabin.feet);
    if(cabin.Inside())return true;
    // CargoFloor also covers the exposed bridge and lowered stern gate.
    return cabin.carrier && CargoDeck::Inside({cabin.feet.x,0,cabin.feet.y});
}

inline double Floor(const ExplorerCabin& cabin,glm::dvec2 p){
    if(cabin.upper && cabin.intermediate)return CruiseDeck::Surface(cabin.intermediate,glm::vec2(p));
    if(cabin.upper)return cabin.UpperFloor();
    if(cabin.carrier && CargoDeck::Inside({p.x,0,p.y}))return CargoDeck::Level({p.x,0,p.y});
    return ExplorerCabin::deck;
}

// A surface prop cannot bypass clearance by being placed inside a wall,
// furniture or a different storey from the player.
inline bool Contains(const ExplorerCabin& cabin,glm::dvec3 p){
    if(cabin.endurance && OnRotor(p))return true;
    if(p.y>=ExplorerCabin::deck-.05 && p.y<=ExplorerCabin::ceiling &&
       std::abs(p.x)<(cabin.luxury?LuxuryMesh::wall:1.65f+cabin.CrewWidth()) &&
       p.z>ExplorerCabin::sill && p.z<3.)return true;
    if(!cabin.carrier)return false;
    if(cabin.grand && p.y>=GrandDeck::floor-.05 && p.y<GrandDeck::ceiling)return GrandDeck::CanStand({p.x,p.z});
    if(CargoDeck::Inside(p) && p.y>=CargoDeck::Level(p)-.05 && p.y<=CargoGravity::ceiling)return true;
    if(cabin.grand){
        const int deck=CruiseDeck::At(float(p.y));
        if(CruiseDeck::Intermediate(deck)){
            const glm::vec2 point(p.x,p.z);
            const bool stairs=deck>=5 && CruiseDeck::Stairs(point);
            return (stairs || p.y<=CruiseDeck::levels[deck].ceiling) && CruiseDeck::Clear(deck,point);
        }
    }
    return p.y>=ExplorerCabin::upperDeck-.05 && p.y<=ExplorerCabin::upperCeiling &&
           Wayfarer::InsideResidence({float(p.x),float(p.z)},cabin.grand);
}

inline bool Cargo(const ExplorerCabin& cabin){
    return cabin.carrier && !cabin.upper && CargoDeck::Inside({cabin.feet.x,0,cabin.feet.y});
}

inline BayPhysics::Bounds Room(const ExplorerCabin& cabin,V centre,V extent){
    if(cabin.upper && cabin.intermediate){
        const auto& level=CruiseDeck::levels[cabin.intermediate];
        return {{-level.width,Floor(cabin,{centre.x,centre.z}),level.aft},
                {level.width,level.ceiling,level.fore}};
    }
    if(cabin.GrandSalon())return {{-GrandDeck::bridgeWidth,GrandDeck::floor,GrandDeck::origin-GrandDeck::aft},
                                 { GrandDeck::bridgeWidth,GrandDeck::ceiling,GrandDeck::origin+GrandDeck::bow}};
    if(cabin.upper){
        const auto w=Wayfarer::Beam(cabin.grand);
        return {{-w,ExplorerCabin::upperDeck,Wayfarer::stern},{w,ExplorerCabin::upperCeiling,Wayfarer::Bow(cabin.grand)}};
    }
    if(Cargo(cabin)){
        // Use the high side of the sloping recess for the contact plane.
        const double floor=CargoDeck::Level({std::abs(centre.x)+extent.x,0,centre.z-extent.z});
        return {{-CargoDeck::halfWidth,floor,CargoDeck::rear},
                { CargoDeck::halfWidth,CargoGravity::ceiling,CargoDeck::front}};
    }
    const double wall=cabin.luxury?LuxuryMesh::wall:ExplorerCabin::liningX+cabin.CrewWidth();
    return {{-wall,ExplorerCabin::deck,ExplorerCabin::sill},{wall,ExplorerCabin::ceiling,3}};
}

inline bool Clear(const ExplorerCabin& cabin,glm::dvec2 p){
    if(cabin.FixtureBlock(glm::vec2(p),.025f))return false;
    if(Cargo(cabin))return CargoDeck::Inside({p.x,0,p.y},.1);
    if(!cabin.upper && p.y<=ExplorerCabin::innerStop)return false;
    // A prop can sit flush against the wall between two passenger seats.
    // CanStand also reserves room for the wearer's shoulders at the wall.
    if(cabin.endurance && !cabin.upper && std::abs(p.x)<=ExplorerCabin::liningX-.025 &&
       p.y>=PassengerSeats::Origin(0).z+.52 && p.y<=PassengerSeats::Origin(2).z-.52)return true;
    // ChairBlock reserves shoulder room for a walking suit. The actual
    // seat fronts stop at |x|=.78, leaving space for a centred crate.
    if(cabin.chairs && !cabin.upper && std::abs(p.x)<=.68+cabin.CrewWidth() && p.y<=PilotSeat::rearClearance)return true;
    if(cabin.foldingRamp && std::abs(p.x)<=ExplorerCabin::liningX-.025 && p.y<=PilotSeat::rearClearance)return true;
    return cabin.CanStand(glm::vec2(p));
}

inline bool Rigid(Axes axes){
    return std::abs(glm::length(axes[0])-1.)<.001 && std::abs(glm::length(axes[1])-1.)<.001 &&
           std::abs(glm::dot(axes[0],axes[1]))<.001 && glm::length(axes[2]-glm::cross(axes[0],axes[1]))<.001;
}

// The public concourse uses its own floor coordinates. Reserve room for
// visitors at each counter, at the EVA entry and along the twelve airlocks.
inline bool HubContained(V p,Axes axes,V half){
    if(!Rigid(axes) || !glm::all(glm::greaterThan(half,V(0))) ||
       !glm::all(glm::lessThanEqual(half,V(10.01,3.3,10.01))) ||
       !(std::abs(p.y)<=.003 && glm::length(axes[1]-V(0,1,0))<.001))return false;
    for(double x:{-half.x,half.x})for(double z:{-half.z,half.z})
        if(!(glm::length(HubDeck::Flat(p+axes[0]*x+axes[2]*z))<=HubDeck::wall-.15))return false;
    const auto clear=[&](HubDeck::Point point,double radius){
        const auto local=glm::transpose(axes)*(HubDeck::Lift(point,0)-p);
        return glm::length(glm::max(glm::abs(HubDeck::Flat(local))-HubDeck::Flat(half),HubDeck::Point(0)))>=radius;
    };
    if(!clear(HubDeck::entry,.8) || !clear(HubLift::centres[0],HubLift::radii[0]+.55) ||
       !HubRooms::Clear(p,axes,half))return false;
    for(const auto dir:HubDeck::axes){
        if(!clear(dir*HubDeck::shops,HubDeck::counter+.7))return false;
        // The approach is a strip from the port marker to the wall.
        const auto side=HubDeck::Point(-dir.y,dir.x);
        const auto extent=[&](HubDeck::Point normal){
            return half.x*std::abs(glm::dot(HubDeck::Flat(axes[0]),normal))+
                   half.z*std::abs(glm::dot(HubDeck::Flat(axes[2]),normal));
        };
        if(glm::dot(HubDeck::Flat(p),dir)+extent(dir)>HubDeck::pads-3.6 &&
           std::abs(glm::dot(HubDeck::Flat(p),side))<extent(side)+2.65)return false;
    }
    return true;
}

inline bool HubFits(V crew,V p,Axes axes,V half){
    const auto start=HubDeck::Flat(crew),end=HubDeck::Flat(p);
    if(!(crew.y>0 && crew.y<6.7 && glm::length(start)<=HubDeck::wall+.1 &&
         glm::distance(start,end)<=4.5) || !HubContained(p,axes,half))return false;
    const auto local=HubDeck::Flat(glm::transpose(axes)*(crew-p));
    if(glm::length(glm::max(glm::abs(local)-HubDeck::Flat(half),HubDeck::Point(0)))<.52)return false;
    return glm::distance(HubDeck::Walk(start,end-start),end)<.01 &&
           glm::distance(HubRooms::Walk(start,end-start),end)<.01;
}

// The projections of the upward-facing sides cover the entire footprint,
// even when the prop is tumbling. Sample the interiors as well as corners
// so a large imported mesh cannot straddle a desk, bulkhead or lift.
inline bool Footprint(const ExplorerCabin& cabin,V centre,Axes axes,V half){
    const double floor=Floor(cabin,{centre.x,centre.z});
    for(int i=0;i<3;++i){
        if(std::abs(axes[i].y)<1.e-6)continue;
        const V face=centre+axes[i]*std::copysign(half[i],axes[i].y);
        const int j=(i+1)%3,k=(i+2)%3;
        const int nx=int(std::ceil(half[j]/.15)),nz=int(std::ceil(half[k]/.15));
        for(int x=-nx;x<=nx;++x)for(int z=-nz;z<=nz;++z){
            const auto p=face+axes[j]*(half[j]*x/nx)+axes[k]*(half[k]*z/nz);
            if(!Clear(cabin,{p.x,p.z}))return false;
            if(cabin.carrier && cabin.CruiseLevel()>=4 && std::abs(p.x)<1.16 && std::abs(p.z+2.5)<1.16)return false;
            if(cabin.grand && cabin.CruiseLevel()<=4 && std::abs(p.x)<1.02 && std::abs(p.z-GrandDeck::origin)<1.02)return false;
            // Keep both stair flights open and support each prop on just
            // one of the flat tiers of the gunnery platform.
            if(cabin.upper && cabin.intermediate>=5 && CruiseDeck::Stairs({p.x,p.z}))return false;
            if(cabin.upper && cabin.intermediate==2 && std::abs(Floor(cabin,{p.x,p.z})-floor)>.01)return false;
            if(cabin.endurance && std::abs(p.x)<.78 && p.z>RingDeck::padZ-1.f && p.z<.84)return false;
        }
    }
    return true;
}

// The original placement identifies the room. Moving props may rotate
// and leave arm's reach, but cannot enter a different room or deck.
inline bool Contained(const ExplorerCabin& cabin,V position,Axes axes,V half){
    if(!Rigid(axes) || !glm::all(glm::greaterThan(half,V(0))) ||
       !glm::all(glm::lessThanEqual(half,V(10.01))))return false;
    if(cabin.ring.aboard)return RingFits(cabin,position,axes,half,false);
    if(!Inside(cabin))return false;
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
    if(!Contained(cabin,position,axes,half))return false;
    if(cabin.ring.aboard)return RingFits(cabin,position,axes,half,true);
    if(glm::length(axes[1]-V(0,1,0))>=.001)return false;
    const glm::dvec2 start(cabin.feet),target(position.x,position.z);
    const double reach=glm::distance(start,target);
    if(!(reach<=4.5 && std::abs(position.y-Floor(cabin,target))<=.015))return false;
    const auto local=glm::transpose(axes)*glm::dvec3(start.x-target.x,0,start.y-target.y);
    if(std::hypot(std::max(0.,std::abs(local.x)-half.x),
                  std::max(0.,std::abs(local.z)-half.z))<.50)return false;
    const double ceiling=cabin.upper?cabin.UpperCeiling():Cargo(cabin)?CargoGravity::ceiling:ExplorerCabin::ceiling;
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

inline void Advance(VehiclePhysics::State& item,const Multiplayer::ShipState& ship,double seconds,double parkedGravity=0.){
    auto& deck=item.deck;
    if(!Rigid(Axes(ship.axes)) || !Rigid(deck.axes) || !std::isfinite(glm::length(deck.position)) ||
       !std::isfinite(glm::length(ship.position)) || !std::isfinite(glm::length(ship.velocity)) ||
       !std::isfinite(glm::length(ship.angularVelocity)))return;
    if(ship.variant==Multiplayer::StationHub){
        CargoVehicles::Follow(item,ship);
        return;
    }
    if(ship.variant==Multiplayer::EnduranceHull && OnRotor(deck.position)){
        const Axes body(ship.axes),frame=body*Axes(ship.rotor.Rotation());
        const V spin=ship.angularVelocity-body[1]*double(ship.rotor.Speed());
        item.FollowDeck(ship.position,frame,ship.velocity,spin);
        return;
    }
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
                           item.condition,ship,seconds,&bounds,parkedGravity);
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
