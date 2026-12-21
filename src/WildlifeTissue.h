#pragma once
#include "SoftTissue.h"
#include "MammalRig.h"
#include "Wildlife.h"

// Presentation-only inertia. All samples are in the habitat frame, independent
// of camera motion, planetary rotation and the host's collision skeleton.
namespace WildlifeTissue {
using V=glm::vec3;

inline constexpr float Softness(Mammal::Species species){
    using namespace Mammal;
    switch(species){
    case BrownBear:case BlackBear:return .91f;
    case Bison:case Boar:case Badger:return .79f;
    case Sheep:case Raccoon:return .66f;
    case Moose:case Horse:case Elk:return .49f;
    case Rabbit:case Hare:return .42f;
    default:return .32f;
    }
}

// The midpoint follows the actual stride, slope and landings. Differentiate
// across successive interval midpoints to handle nonuniform frame times.
struct Torso {
    SoftTissue::Spring spring{};
    V previous{},velocity{};
    float interval=-1;
    void Advance(float dt,const Mammal::Pose& pose,Mammal::Species species,float growth){
        const V centre=(pose[Mammal::Hip]+pose[Mammal::Chest])*.5f;
        if(dt==0 && interval>=0)return;
        const float width=Mammal::Info(species).width*growth;
        const auto travel=centre-previous;
        const float reach=width+24.f*dt;
        if(interval<0 || !(dt>0 && dt<=.25f) || glm::dot(travel,travel)>reach*reach){
            spring.Reset();
            previous=centre;
            interval=0;
            return;
        }
        const V speed=travel/dt;
        if(interval>0){
            const float softness=Softness(species);
            const float limit=width*(.021f+.051f*softness);
            const V acceleration=(speed-velocity)*(2.f/(interval+dt));
            spring.Advance(dt,acceleration,softness,limit);
        }
        previous=centre;
        velocity=speed;
        interval=dt;
    }
};

// Birds and swimmers already have velocities. Keep their history outside
// network snapshots and discard stale samples after culling or time jumps.
struct Motion {
    SoftTissue::Spring spring{};
    V previous{};
    double last=0;
    bool sampled=false;
    V Advance(double time,V velocity,float softness,float limit){
        const float dt=float(time-last);
        if(sampled && dt==0)return spring.offset;
        if(sampled && dt>0 && dt<=.25f)
            spring.Advance(dt,(velocity-previous)/dt,softness,limit);
        else spring.Reset();
        previous=velocity;
        last=time;
        sampled=true;
        return spring.offset;
    }
    V Swim(double time,V velocity,Wildlife::Kind kind,float length){
        const float softness=kind==Wildlife::Dolphin?.68f:kind==Wildlife::Shark?.34f:
                             kind==Wildlife::Turtle?.19f:.21f;
        return Advance(time,velocity,softness,length*(.003f+.009f*softness));
    }
    V Fly(double time,V velocity,unsigned species,float span){
        const float softness=species==Wildlife::Goose?.44f:species==Wildlife::Gull?.31f:.19f;
        return Advance(time,velocity,softness,.006f*span);
    }
};
}
