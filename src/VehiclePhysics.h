#pragma once
#include "BodyPhysics.h"
#include "PickupItems.h"
#include "WheelRig.h"
#include <glm/gtc/quaternion.hpp>
#include <array>

namespace VehiclePhysics {
using V=glm::dvec3;
using Axes=glm::dmat3;

// Both terms consume the same service life. The last quarter is a
// disabled, still-collidable wreck. Once depleted the object is removed.
struct Condition {
    double damage=0,wear=0;
    double Health()const{return std::max(0.,1.-(wear+damage));}
    bool Broken()const{return Health()<=.25;}
    bool Destroyed()const{return Health()<=0;}
    void Restore(double health,double used){
        wear=std::clamp(used,0.,1.);
        damage=std::clamp(1.-wear-health,0.,1.-wear);
    }
    void Impact(double deltaSpeed,double energyShare=1.){
        // Specific impact energy above the suspension's 4 m/s allowance.
        damage=std::min(1.-wear,damage+energyShare*std::max(0.,deltaSpeed*deltaSpeed-16.)/(30.*30.-16.));
    }
    void Travel(double metres,double poweredSeconds){
        wear=std::min(1.-damage,wear+std::max(0.,metres)/100000.+std::max(0.,poweredSeconds)/36000.);
    }
    void Fly(double poweredSeconds,double fuelBurnedKg){
        // Thruster cycles and operating time accumulate independently.
        wear=std::min(1.-damage,wear+std::max(0.,poweredSeconds)/72000.+std::max(0.,fuelBurnedKg)/160000.);
    }
};

struct DeckMotion {
    V velocity{},spin{};
    bool loose=false;
    // The pilot can turn the helm without imparting collision spin.
    glm::dquat frame{1,0,0,0};
    V frameSpin{};
    int system=-2,body=-1;
};

// SI units in the parent body's metre frame. Meshes originate on the
// ground, while linear and angular momentum are evaluated at the centre.
struct State {
    // Cargo is stored relative to the ship and can drift in zero g. The
    // generation distinguishes another hull reusing the same network slot.
    struct Attachment {
        unsigned owner=~0u,generation=0;
        V position{};
        Axes axes{1};
        DeckMotion motion{};
        bool Active()const{return owner!=~0u;}
    } deck;
    V position{},velocity{},angularVelocity{},half{.5};
    Axes axes{1};
    Condition condition;
    bool grounded=false,fixed=false;
    double mass=1,airDensity=1;
    WheelRig::Poses wheels{};
    // Shaft rad/s, measured normal load (N), and motor torque (N m).
    std::array<double,8> wheelSpeed{},wheelLoad{},wheelTorque{};
    bool HasWheels()const{return rig.count!=0;}

    void Spawn(int model,V feet,Axes orientation,V halfSize,double massKg=0,bool anchored=false){
        *this={};
        fixed=grounded=anchored;
        // Meridian, Pioneer, Kestrel, Flux, Atlas, Scout, crate, barrel.
        constexpr std::array<double,8> kg{3250,1450,310,420,5800,115,95,185};
        static constexpr std::array<double,8> speed{26,32,48,52,16,7,0,0};
        const auto i=std::clamp(model,0,int(kg.size())-1);
        mass=massKg>0?massKg:PickupMesh::IsItem(model)?PickupMesh::massKg[model-PickupMesh::first]:
             model==PickupMesh::end?1250.:kg[i];
        maxSpeed=speed[i];
        if(Formula::Car(model)){
            mass=Formula::Get(model).kilograms;
            maxSpeed=Formula::Get(model).speed;
        }
        rig=WheelRig::For(model);
        if(HasWheels())ConfigureWheels(model);
        half=glm::max(V(.003),halfSize);
        position=feet;
        axes=glm::mat3_cast(glm::normalize(glm::quat_cast(orientation)));
        previous=Center();
    }
    void Kick(V impulse){
        if(fixed || condition.Destroyed())return;
        ReleaseDeck();
        velocity+=impulse/mass;
        grounded=false;
    }
    void ReleaseDeck(){
        if(!deck.Active())return;
        deck={};
        normal={}; // invalidate the cached support plane
        previous=Center();
    }
    void FollowDeck(V origin,Axes basis,V speed,V spin){
        if(fixed)return;
        axes=basis*deck.axes;
        position=origin+basis*deck.position;
        velocity=speed+glm::cross(spin,Center()-origin)+basis*deck.motion.velocity;
        angularVelocity=spin+basis*deck.motion.spin;
        previous=Center();
        grounded=!deck.motion.loose;
        for(int i=0;i<rig.count;++i){
            wheelLoad[i]=wheelSpeed[i]=wheelTorque[i]=0;
            wheels[i].travel=wheels[i].steer=0;
        }
    }
    void Barrier(V origin,Axes basis,BodyPhysics::Box bounds){
        if(fixed)return;
        const V travel=Center()-previous;
        BodyPhysics::Detail::Hit hit;
        // As with terrain walls, keep the suspension upright and slide
        // tangentially. A broad gate has no single off-centre contact point.
        BodyPhysics::Detail::Sweep(previous,travel,axes,{{},half},origin,basis,bounds,hit,true);
        if(hit.time>1)return;
        const double depth=hit.depth-(1.-hit.time)*glm::dot(hit.normal,travel);
        if(depth>0)Constrain(position+hit.normal*depth);
    }
    // Callback returns the terrain radius in metres along a unit vector.
    template<class Surface>
    void Advance(double seconds,double gravity,glm::dvec2 input,bool brake,Surface surface){
        if(fixed || !(seconds>0) || condition.Destroyed())return;
        previous=Center();
        pending+=std::min(.25,seconds);
        constexpr double dt=1./120.;
        while(pending+1.e-12>=dt && !condition.Destroyed()){
            pending-=dt;
            Step(dt,std::max(0.,gravity),glm::clamp(input,-1.,1.),brake,surface);
        }
    }
    // The caller swept the attempted displacement against static scenery.
    // Keep the tangential velocity and only charge the rejected component.
    void Constrain(V acceptedPosition){
        if(fixed)return;
        const V rejected=position-acceptedPosition;
        const double length=glm::length(rejected);
        if(length<1.e-7)return;
        const V blocked=rejected/length;
        const double delta=std::max(0.,glm::dot(velocity,blocked));
        velocity-=blocked*delta;
        condition.Impact(delta);
        position=acceptedPosition;
    }
    bool Collide(State& other){
        if(this==&other || condition.Destroyed() || other.condition.Destroyed())return false;
        // The sweep corrects the first body's travel, so put the movable
        // body first even when the obstacle occupies an earlier slot.
        if(fixed || deck.Active()){
            if(other.fixed || other.deck.Active())return false;
            return other.Collide(*this);
        }
        auto a=Rigid(),b=other.Rigid();
        // Sweep in B's translating frame so two fast movers cannot pass
        // through each other between display frames.
        const auto start=previous+(b.position-other.previous);
        if(!BodyPhysics::Collide(a,axes,{{},half},b,other.axes,{{},other.half},start))return false;
        Accept(a);
        other.Accept(b);
        return true;
    }
    bool Collide(BodyPhysics::Body& actor,Axes basis,bool ship,V start){
        if(condition.Destroyed())return false;
        auto b=Rigid();
        BodyPhysics::Detail::Hit hit;
        auto test=[&](BodyPhysics::Box box){
            BodyPhysics::Detail::Sweep(start,actor.position-start,basis,box,b.position,axes,{{},half},hit,!ship);
        };
        if(ship){for(const auto& part:BodyPhysics::shipBoxes)test(part);}
        else test(BodyPhysics::suitBox);
        if(!BodyPhysics::Detail::Respond(actor,b,start,hit,!ship))return false;
        Accept(b);
        return true;
    }

private:
    WheelRig::Layout rig;
    std::array<double,8> fraction{},inverseRotor{};
    double stallTorque=0,frequency=0,centerFraction=.5;
    bool tracked=false,bike=false,formula=false;
    void ConfigureWheels(int model);
    template<class Surface>
    void StepWheels(double dt,double gravity,glm::dvec2 input,bool brake,Surface& surface);
    double maxSpeed=0,pending=0;
    V previous{};
    V Center()const{return position+half.y*axes[1];}
    BodyPhysics::Body Rigid()const{
        if(fixed)return {Center()};
        if(deck.Active())return {Center(),velocity,angularVelocity};
        return {Center(),velocity,angularVelocity,1./mass,4.5/(mass*glm::dot(half,half))};
    }
    void Accept(const BodyPhysics::Body& body){
        if(fixed || deck.Active())return;
        condition.Impact(glm::length(body.velocity-velocity));
        velocity=body.velocity;
        angularVelocity=body.angularVelocity;
        position=body.position-half.y*axes[1];
    }
    // Hover pads, cargo and overturned bodies use a single contact plane.
    V sample{},normal{},plane{};
    template<class Surface>
    void Probe(V center,V up,Surface& surface){
        if(glm::distance(center,sample)<std::min(.4,half.x*.5) && glm::dot(normal,normal)>.5)return;
        sample=center;
        auto side=glm::cross(up,std::abs(up.y)<.95?V(0,1,0):V(0,0,1));
        side=glm::normalize(side);
        auto forward=glm::cross(side,up);
        const double span=std::max(.35,std::min(half.x,half.z));
        auto point=[&](V axis){
            const V dir=glm::normalize(center+axis*span);
            return dir*surface(dir);
        };
        const auto left=point(-side),right=point(side),front=point(forward),rear=point(-forward);
        normal=glm::normalize(glm::cross(front-rear,right-left));
        plane=up*surface(up);
    }
    template<class Surface>
    void Step(double dt,double gravity,glm::dvec2 input,bool brake,Surface& surface){
        if(HasWheels()){
            if(glm::dot(axes[1],glm::normalize(position))>.55){
                StepWheels(dt,gravity,input,brake,surface);
                return;
            }
            wheelLoad={};wheelTorque={};
        }
        auto body=Rigid();
        const auto old=body.position;
        body.velocity-=glm::normalize(old)*(gravity*dt);
        body.position+=body.velocity*dt;
        const double spin=glm::length(body.angularVelocity);
        if(spin>1.e-8)
            axes=glm::mat3_cast(glm::normalize(glm::angleAxis(spin*dt,body.angularVelocity/spin)*glm::quat_cast(axes)));

        const auto up=glm::normalize(body.position);
        Probe(body.position,up,surface);
        const bool hover=maxSpeed>0 && !HasWheels() && glm::dot(normal,axes[1])>.6;
        const double support=hover?half.y:glm::dot(glm::abs(glm::transpose(axes)*normal),half);
        const double gap=glm::dot(body.position-plane,normal)-support;
        const double incoming=-glm::dot(body.velocity,normal);
        const bool atRest=grounded && glm::length(velocity)<1.e-6 && spin<1.e-6;
        grounded=gap<.003 && incoming>=0;
        if(grounded){
            body.position-=gap*normal;
            condition.Impact(incoming);
            if(hover){
                // The Flux's hover pads track the ground plane directly.
                auto side=glm::normalize(glm::cross(normal,axes[2]));
                auto forward=glm::cross(side,normal);
                body.velocity+=normal*incoming;
                const double speed=glm::dot(body.velocity,forward);
                const double grip=.92*gravity*std::max(0.,glm::dot(up,normal));
                double yaw=-input.x*speed*.55/std::max(1.,1.55*half.z);
                yaw=glm::clamp(yaw,-grip/std::max(1.,std::abs(speed)),grip/std::max(1.,std::abs(speed)));
                if(condition.Broken())yaw=0;
                const double angle=dt*yaw;
                forward=forward*std::cos(angle)+side*std::sin(angle);
                side=glm::cross(normal,forward);
                axes=Axes(side,normal,forward);
                const bool driving=!condition.Broken() && !brake && std::abs(input.y)>.001;
                const double target=driving?maxSpeed*input.y:0.;
                const double force=driving?6.:brake?12.:.55;
                auto change=-side*glm::dot(body.velocity,side)
                    +forward*glm::clamp(target-glm::dot(body.velocity,forward),-force*dt,force*dt);
                change*=std::min(1.,grip*dt/std::max(1.e-12,glm::length(change)));
                body.velocity+=change;
                body.angularVelocity=normal*glm::dot(normal,body.angularVelocity)*std::exp(-3.*dt);
                // Static friction also cancels the displacement from the
                // gravity kick, otherwise the parked speeder creeps downhill.
                if(atRest && !driving && glm::length(body.velocity)<1.e-6)body.position=old;
                condition.Travel(glm::distance(old,body.position),driving?dt:0.);
            }else{
                // Cargo and overturned vehicles tumble about their lowest
                // corners. A level face takes the initial load symmetrically.
                BodyPhysics::Body floor;
                std::array<V,8> points;
                int count=0;
                for(int i=0;i<8;++i){
                    auto offset=axes*(half*V(i&1?1:-1,i&2?1:-1,i&4?1:-1));
                    if(glm::dot(normal,offset)+support<.002)points[count++]=body.position+offset;
                }
                const double bounce=incoming>.75?.18:0.;
                if(count==4)
                    BodyPhysics::Resolve(body,floor,body.position-support*normal,normal,0,bounce,.58);
                for(int pass=0;pass<4;++pass)for(int i=0;i<count;++i)
                    BodyPhysics::Resolve(body,floor,points[pass%2?count-1-i:i],normal,0,pass?0.:bounce,.58);
                body.angularVelocity*=std::exp(-dt);
                condition.Travel(glm::distance(old,body.position),0.);
            }
        }
        position=body.position-half.y*axes[1];
        velocity=body.velocity;
        angularVelocity=body.angularVelocity;
    }
};
#include "VehicleWheels.inl"
}
