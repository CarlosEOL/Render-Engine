#pragma once
#include "ShipDocking.h"
#include "GrandDeck.h"
#include "GrandForebody.h"
#include "WayfarerLayout.h"

// Both the offline fleet and the host solve contacts once per unordered
// pair, in the parent body's metre frame. Never use a rendered visitor
// (potentially interpolated or duplicated by a passenger) for dynamics.
namespace ShipCollision {
using Ship=Multiplayer::ShipState;
using V=glm::dvec3;
using Axes=glm::dmat3;
struct Previous {
    V position{},velocity{};
    bool airborne=false;
    Previous()=default;
    explicit Previous(const Ship& ship):position(ship.position),velocity(ship.velocity),airborne(!ship.grounded){}
    Previous(V p,V v,bool flying):position(p),velocity(v),airborne(flying){}
};

inline double Radius(const Ship& s){
    if(s.variant==Multiplayer::StationHub)return Multiplayer::HubRadius+2.;
    if(Multiplayer::Station(s.variant))return 63.;
    return ShipDocking::Radius(s);
}

// Independent of render LOD. In particular the carrier is not a solid box
// across the cargo deck, and the rings leave their interiors open.
template<class Visit>
inline void Parts(const Ship& s,Visit visit){
    const Axes axes(s.axes);
    const auto box=[&](V center,V half){visit(axes,BodyPhysics::Box{center,half});};
    const auto wheel=[&](int count,double phase,auto segment){
        for(int i=0;i<count;++i){
            const double angle=phase+glm::two_pi<double>()*i/count;
            const V out(std::sin(angle),0,std::cos(angle)),up(0,1,0);
            const auto basis=axes*Axes(glm::cross(up,out),up,out);
            segment(i,[&](V center,V half){visit(basis,BodyPhysics::Box{center,half});});
        }
    };
    if(s.variant==Multiplayer::StationHub){
        box({0,0,0},{46,24,46});
        box({0,-28,0},{22,68,22});
        box({0,78,0},{43,14,43});
        box({0,16,0},{7,142,7});
        wheel(48,0.,[&](int i,auto radial){
            radial({0,0,229},{16,16.5,22});
            radial({0,3,123.5},{9,12,11.5});
            if(i%8==0)radial({0,0,133},{8,7,89});
            if(i%4==0){
                radial({0,0,285},{9,9,35});
                radial({0,0,328},{15,12,14});
                radial({0,0,350},{7,7,10});
            }
        });
    }else if(Multiplayer::Station(s.variant)){
        const auto size=ShipDeployment::Envelope(s).half;
        box({0,0,0},{6,6,size.z});
        box({0,0,0},{size.x,size.y,23});
    }else if(s.carrier){
        box({0,0,0},{4,2,7});
        box({0,-1,-7},{18,1.1,4});
        box({0,-1.95,-35},{21,.3,24});
        HeavyFleet::ExtraBoxes(s.variant,box);
        const bool yacht=Multiplayer::GrandYacht(s.variant);
        if(yacht){
            GrandDeck::ForebodyBoxes(s.variant==Multiplayer::VesperaHull,box);
            // The salon sits above the parking bays. Keep the approach
            // clear under the liner and between the two gate jambs.
            box({0,7.86,-35},{20,.6,24});
            constexpr double join=Wayfarer::curveStart,beam=Wayfarer::Beam(true);
            box({0,10,(join+Wayfarer::stern)*.5},{beam,2.15,(join-Wayfarer::stern)*.5});
            // Three successively shorter chords approximate the curved prow.
            for(int i=0;i<3;++i){
                const double angle=(i+.5)*glm::pi<double>()/6.;
                const double lo=join+Wayfarer::curveDepth*std::sin(i*glm::pi<double>()/6.);
                const double hi=join+Wayfarer::curveDepth*std::sin((i+1)*glm::pi<double>()/6.);
                box({0,10,(lo+hi)*.5},{beam*std::cos(angle)+.22,2.15,(hi-lo)*.5});
            }
            const auto gallery=[&](double lo,double hi,double width){
                box({0,9.90,(lo+hi)*.5},{width+.23,1.96,(hi-lo)*.5});
            };
            using namespace Wayfarer::Promenade;
            gallery(gateZ,neck,halfGate);
            for(int i=0;i<4;++i){
                const float lo=glm::mix(neck,flare,i*.25f),hi=glm::mix(neck,flare,(i+1)*.25f);
                gallery(lo,hi,Width((lo+hi)*.5f));
            }
            gallery(flare,fore,beam);
            for(int i=0;i<4;++i){
                const auto step=glm::pi<double>()/8.;
                gallery(fore+(bow-fore)*std::sin(i*step),fore+(bow-fore)*std::sin((i+1)*step),
                        beam*std::cos((i+.5)*step));
            }
            box({0,3,-9},{20,4.5,2});
            constexpr double wall=GrandDeck::bulkhead;
            box({0,14,GrandDeck::origin+(wall-GrandDeck::aft)*.5},{8,2.6,(wall+GrandDeck::aft)*.5+.7});
            box({0,14,GrandDeck::origin+(wall+GrandDeck::bow)*.5},
                {GrandDeck::bridgeWidth+.45,2.6,(GrandDeck::bow-wall)*.5+.45});
        }else{
            Wayfarer::LoungeBoxes(box);
            box({0,5.86,-5},{7,1.96,6});
            if(!s.variant){
                box({0,7.95,-34.3},{20,.64,23.3});
                box({0,10.1,-20.5},{9.1,2.1,2.5});
                box({0,9.27,-25.7},{10,1.15,2.7});
                for(double side:{-1.,1.})box({side*21.45,4.34,-34.3},{1.23,2.44,23.3});
            }
        }
        if(CargoDeck::FairedRamp(s.variant)){
            box({0,7.56,-60.72},{20.74,.31,1.84});
            for(double side:{-1.,1.})for(int i=0;i<4;++i){
                const double depth=.5*(.24+CargoDeck::leafLength*std::sin(CargoDeck::rake)*(i+1)/4.);
                box({side*19.95,CargoDeck::floor+2.22*(i+.5),CargoDeck::rear-depth},{.93,1.11,depth});
            }
        }
        for(double side:{-1.,1.}){
            if(yacht){
                box({side*22.,2.6,-35},{2,4.7,24});
                box({side*19.5,2.93,-58.32},{.5,4.61,.78});
            }else box({side*22.,0,-35},{2,2.1,24});
            box({side*27.,.2,-42},{5,2.45,17});
        }
        const CargoDeck::GatePose panel(s);
        visit(axes*panel.axes,BodyPhysics::Box{glm::transpose(panel.axes)*panel.hinge+panel.centre,panel.half});
    }else if(ShipDocking::Ring(s)){
        box({0,0,0},{3.6,1.6,6.5});
        box({0,7,0},{4,6,4});
        wheel(12,glm::pi<double>()/12.-s.rotor.Angle(),[&](int,auto radial){
            radial({0,RingDrive::axisHeight,RingDrive::moduleRadius},{11,4.5,8.5});
        });
        wheel(12,-s.rotor.Angle(),[&](int i,auto radial){
            constexpr double half=RingDrive::deckHeight*.5;
            radial({0,RingDrive::axisHeight,RingDrive::radius-half},{4,RingDrive::halfWidth,half});
            if(i==0 || i==3 || i==6)
                radial({0,RingDrive::axisHeight,RingDrive::moduleRadius*.5},
                       {1.6,1.6,RingDrive::moduleRadius*.5});
        });
    }else if(Multiplayer::LightFleet(s.variant)){
        FleetShapes::LightBoxes(s.variant,box);
        if(!s.gearUp)for(const auto& foot:BodyPhysics::shipBoxes)
            if(foot.center.y< -1.)visit(axes,foot);
    }else if(!s.fighter && s.variant==0){
        for(const auto& part:BodyPhysics::shipBoxes){
            if(s.gearUp && part.center.y< -1.)continue;
            visit(axes,part);
        }
    }else{
        const auto size=CargoFlight::Dimensions(s.fighter,s.variant);
        const auto height=Multiplayer::LuxuryTier(s.variant)?2.4:1.5;
        box({0,height-1.5,size.z},{2.2,height,size.length});
        box({0,0,size.z-1.5},{size.width,.62,size.length*.49});
        for(double side:{-1.,1.})
            box({side*size.width*.56,0,size.z},{1.5,1.35,size.length*.92});
    }
}

inline double Mass(const Ship& s){
    if(s.variant==Multiplayer::StationHub)return 2.e8;
    if(Multiplayer::Station(s.variant))return 2.e6;
    return ShipDocking::DryAndCargo(s)+s.fuel;
}

inline BodyPhysics::Body Body(const Ship& s,V position,double mass,bool fixed){
    BodyPhysics::Body body{position,s.velocity,s.angularVelocity};
    if(!fixed){
        const auto inertia=ShipDocking::Inertia(s,mass);
        body.inverseMass=1./mass;
        body.inverseInertia=3./(inertia[0][0]+inertia[1][1]+inertia[2][2]);
    }
    return body;
}

inline bool Secured(const Ship& cargo,const Ship& carrier){
    if(!carrier.carrier || !cargo.grounded || cargo.carrier)return false;
    const V point=glm::transpose(Axes(carrier.axes))*(cargo.position-carrier.position);
    // The front wheels reach the open ramp before the hull centre does.
    // TaxiShip already checks its width and supports it on this slope.
    const double reach=Multiplayer::LightFleet(cargo.variant)?ShipDocking::Radius(cargo):13.;
    if(carrier.grounded && carrier.GateReady() && point.z<CargoDeck::rear &&
       point.z>=CargoDeck::rear-CargoDeck::rampLength-reach && std::abs(point.y)<1. &&
       std::abs(point.x)<CargoDeck::rampWidth*.5)return true;
    return std::abs(point.y-CargoDeck::Level(point)-CargoFlight::gear)<.24 &&
           (CargoDeck::Inside(point) || (carrier.GateReady() && CargoDeck::OnRamp(point)));
}

inline bool Fixed(const Ship& s){
    if(s.Moored() || Multiplayer::Station(s.variant))return true;
    if(!s.grounded)return false;
    // Only moving taxi gear is free to slide. Ships strapped to a
    // carrier inherit its orbital velocity and stay part of its deck.
    const auto speed2=glm::dot(s.velocity,s.velocity);
    return !s.powered || s.carrier || speed2<1.e-9 || speed2>25.01;
}

inline BodyPhysics::Detail::Hit Sweep(const Ship& a,const Ship& b,V start,V travel){
    const double length2=std::max(1.e-15,glm::dot(travel,travel));
    const auto nearSegment=[&](V from,double radius){
        const V closest=from+glm::clamp(-glm::dot(from,travel)/length2,0.,1.)*travel;
        return glm::dot(closest,closest)<=radius*radius;
    };
    if(!nearSegment(start,Radius(a)+Radius(b)))return {};
    BodyPhysics::Detail::Hit hit;
    Parts(a,[&](const Axes& first,BodyPhysics::Box part){
        if(!nearSegment(start+first*part.center,glm::length(part.half)+Radius(b)))return;
        Parts(b,[&](const Axes& second,BodyPhysics::Box other){
            BodyPhysics::Detail::Sweep(start,travel,first,part,{},second,other,hit,false);
        });
    });
    return hit;
}
inline bool Intersects(const Ship& a,V beforeA,const Ship& b,V beforeB){
    if(a.system!=b.system || a.body!=b.body || !a.health || !b.health || a.InTransit() || b.InTransit())return false;
    const auto start=beforeA-beforeB;
    return Sweep(a,b,start,(a.position-b.position)-start).time<=1;
}

// How fast the occupant travels relative to the suddenly accelerated
// seat. Local +X is left, +Y is up and +Z is toward the nose.
inline V SeatMotion(const Axes& axes,V deltaVelocity,V deltaSpin,V seat=V(PilotSeat::pelvis)){
    return -glm::transpose(axes)*(deltaVelocity+glm::cross(deltaSpin,axes*seat));
}

// Previous positions are from the same simulation interval, even for
// fast orbital flight. All sweeps and torques are relative to hull B.
inline bool Resolve(Ship& a,V beforeA,Ship& b,V beforeB,bool fixedA=false,bool fixedB=false,
                    V prediction={},V* lossA=nullptr,V* lossB=nullptr){
    if(a.body<0 || a.body!=b.body || a.system!=b.system || a.owner==b.owner ||
       a.health<=0 || b.health<=0 || a.InTransit() || b.InTransit())return false;
    fixedA|=Fixed(a);
    fixedB|=Fixed(b);
    if(fixedA && fixedB)return false;
    // Put the more complex wheel on the outside, so most sections are
    // rejected before enumerating the opposing hull.
    if(b.variant==Multiplayer::StationHub && a.variant!=b.variant)
        return Resolve(b,beforeB,a,beforeA,fixedB,fixedA,-prediction,lossB,lossA);
    const V start=beforeA-beforeB,travel=(a.position-b.position)+prediction-start;
    const auto hit=Sweep(a,b,start,travel);
    if(hit.time>1 || Secured(a,b) || Secured(b,a) ||
       (ShipDocking::Joined(a,b) && ShipDocking::Stable(a,b)))return false;
    const double massA=Mass(a),massB=Mass(b);
    auto first=Body(a,start+travel*hit.time,massA,fixedA),second=Body(b,{},massB,fixedB);
    const double closing=-glm::dot(first.VelocityAt(hit.point)-second.VelocityAt(hit.point),hit.normal);
    const double depth=hit.depth-(1.-hit.time)*glm::dot(travel,hit.normal);
    if(depth<=1.e-6 && closing<=1.e-6)return false;
    const V pointA=first.position;
    BodyPhysics::Resolve(first,second,hit.point,hit.normal,depth);
    // A moored hull cannot translate, but its restraints still transmit
    // the equal and opposite contact impulse to the occupied cockpit.
    const V impulse=first.inverseMass>0?(first.velocity-a.velocity)*massA:(b.velocity-second.velocity)*massB;
    auto apply=[&](Ship& ship,const BodyPhysics::Body& result,V initial,double share,V delta,V* loss){
        const auto spin=ship.angularVelocity;
        if(result.inverseMass>0){
            ship.position+=result.position-initial;
            ship.velocity=result.velocity;
            ship.angularVelocity=result.angularVelocity/std::max(1.,glm::length(result.angularVelocity)/1.5);
            if(ship.grounded)ship.angularVelocity=ship.velocity={};
            ship.assist=ship.stabilizing=ship.landingMode=0;
        }
        // Charge only closing energy above the existing 4 m/s allowance.
        // The lighter hull takes a greater share, including on parked hits.
        if(closing>0.){
            VehiclePhysics::Condition life;
            life.Restore(ship.health,ship.wear);
            life.Impact(closing,share);
            ship.health=float(life.Health());
            if(loss && !ship.health)*loss=SeatMotion(Axes(ship.axes),delta,ship.angularVelocity-spin);
            if(life.Broken()){
                ship.powered=ship.assist=ship.stabilizing=0;
                ship.throttle=0;ship.thrust={};
            }
        }
    };
    apply(a,first,pointA,2.*massB/(massA+massB),impulse/massA,lossA);
    apply(b,second,{},2.*massA/(massA+massB),-impulse/massB,lossB);
    return true;
}

// The terrain integrator can bring a descending hull to rest in the same
// tick that it crosses a parked roof. Sweep with its pre-touchdown speed
// and retain the earlier hull hit instead of treating both as parked.
inline bool Advance(Ship& a,Previous first,Ship& b,Previous second,bool fixedA=false,bool fixedB=false,
                    V prediction={},V* lossA=nullptr,V* lossB=nullptr,CargoFlight::Bindings* freight=nullptr){
    if(b.carrier && !fixedA && first.airborne &&
       CargoFlight::Touchdown(a,b,first.position-second.position,first.velocity,prediction,freight))return true;
    if(a.carrier && !fixedB && second.airborne &&
       CargoFlight::Touchdown(b,a,second.position-first.position,second.velocity,-prediction,freight))return true;
    const bool landedA=a.grounded && first.airborne,landedB=b.grounded && second.airborne;
    const auto va=a.velocity,vb=b.velocity;
    if(landedA){a.grounded=0;a.velocity=first.velocity;}
    if(landedB){b.grounded=0;b.velocity=second.velocity;}
    if(Resolve(a,first.position,b,second.position,fixedA,fixedB,prediction,lossA,lossB))return true;
    if(landedA){a.grounded=1;a.velocity=va;}
    if(landedB){b.grounded=1;b.velocity=vb;}
    return false;
}
}
