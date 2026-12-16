#pragma once
#include "MammalRig.h"
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace Mammal {
namespace Gait {
struct Cycle {
    float frequency,duty,trot,gallop,motion;
    bool bound;
    // Touchdown times in cycles, ordered LF, RF, LH, RH.
    std::array<float,4> beat;
};

inline Cycle Rhythm(Species species,float speed){
    const float h=Info(species).height;
    // Dimensionless speed makes the same transitions work for a fox and a moose.
    const float relative=speed/std::sqrt(9.81f*h);
    const bool bound=species==Rabbit || species==Hare;
    const bool horse=species==Horse,bear=species==BlackBear || species==BrownBear;
    const float trot=horse?glm::smoothstep(.49f,.73f,relative):glm::smoothstep(.38f,.84f,relative);
    const float gallop=horse?glm::smoothstep(1.24f,1.60f,relative):glm::smoothstep(1.12f,1.92f,relative);
    const float motion=glm::smoothstep(0.f,.32f,relative);
    using Beats=std::array<float,4>;
    const auto blend=[](const Beats& a,const Beats& b,float t){
        Beats result{};
        for(int i=0;i<4;++i)result[i]=glm::mix(a[i],b[i],t);
        return result;
    };
    constexpr Beats walk{.25f,.75f,0,.5f},diagonal{.5f,1,0,.5f},sprint{.38f,.51f,0,.13f};
    Beats beat=blend(blend(walk,diagonal,trot),sprint,gallop);
    float duty=.66f-.19f*trot-.20f*gallop;
    float travel=.72f+.17f*trot+.12f*gallop;
    if(bound){
        beat={0,.022f,.19f,.208f};
        duty=.41f-.21f*trot-.06f*gallop;
        travel=.66f;
    }else if(horse){
        // Right-lead canter: LH, RH + LF, RF. The diagonal pair splits
        // into two separate beats as the horse opens up into a gallop.
        const float split=glm::smoothstep(2.15f,2.79f,relative);
        constexpr Beats canter{.24f,.48f,0,.24f};
        beat=blend(blend(walk,diagonal,trot),blend(canter,sprint,split),gallop);
        duty=.65f-.21f*trot-.125f*gallop-.082f*split;
        travel=.64f+.12f*trot+.12f*gallop+.07f*split;
    }else if(bear){
        // The same-side forepaw follows the hind paw in a rolling amble.
        const float lag=.18f-.095f*trot;
        beat=blend({lag,lag+.5f,0,.5f},sprint,gallop);
        duty=.72f-.175f*trot-.24f*gallop;
        travel=.63f+.08f*trot+.18f*gallop;
    }
    const float contactTravel=h*travel;
    // At sprint speed the animal covers more ground in suspension instead
    // of spinning its legs faster. Keep the planted distance unchanged.
    const float maxRate=glm::clamp(2.85f/std::sqrt(h),2.3f,5.85f);
    const float rate=glm::clamp(speed*duty/contactTravel,.57f/std::sqrt(h),maxRate);
    const float stance=glm::min(duty,rate*contactTravel/glm::max(speed,.001f));
    return {speed>0?rate:0,stance,trot,gallop,motion,bound,beat};
}

inline V Tilt(V d,float angle){
    const float c=std::cos(angle),s=std::sin(angle);
    return {d.x*c-d.y*s,d.x*s+d.y*c,d.z};
}
inline V Turn(V d,float angle){
    const float c=std::cos(angle),s=std::sin(angle);
    return {d.x*c-d.z*s,d.y,d.x*s+d.z*c};
}

// Rest-space pinna rotation. Each side listens at its own cadence,
// pricks forward on alert and trails the head during a running stride.
inline glm::mat3 EarRotation(Species s,float side,float age,float phase,float speed,float alert){
    const bool longEar=s==Hare || s==Rabbit;
    const bool mobile=longEar || s==Horse || s==Deer || s==Moose || s==Elk || s==Sheep;
    const float run=glm::smoothstep(.17f,.72f,speed/Info(s).speed);
    const float listening=(1-run)*(1-alert);
    const float time=age*(side<0?1.63f:1.91f)+side;
    const float scan=std::sin(time+.51f*std::sin(.73f*time));
    const float flick=glm::smoothstep(.916f,.999f,std::sin(1.57f*time+.64f*scan));
    const float stride=std::sin(glm::two_pi<float>()*phase-.57f+.19f*side);
    const float swivel=side*(mobile?1.f:.61f)*
        (listening*(.17f*scan+.34f*flick)-.21f*alert*(1-run)+.10f*run);
    const float rake=run*(longEar?.61f+.122f*stride:mobile?.14f+.051f*stride:.087f+.029f*stride)
        +listening*(.094f*flick+.041f*scan)-.084f*alert*(1-run);
    const float c=std::cos(swivel),d=std::sin(swivel),u=std::cos(rake),v=std::sin(rake);
    return glm::mat3(V(c*u,v,d*u),V(-c*v,u,-d*v),V(-d,0,c));
}

// Keep the hock angled back and carpus forward. When reaching, straighten
// the distal link just enough for the upper two links to meet at the knee.
inline void LegIK(Pose& p,const Pose& rest,int i,float lift,float soleWeight,float slope,bool horse,float foreSwing){
    const unsigned j=Leg(i);
    const V foot=p[j+3],up=p[j]-foot;
    const float a=glm::distance(rest[j],rest[j+1]),b=glm::distance(rest[j+1],rest[j+2]);
    const float c=glm::distance(rest[j+2],rest[j+3]);
    const float distance=glm::max(glm::length(up),.0001f);
    const V axis=up/distance;
    const V forward=glm::normalize(V(glm::max(.05f,axis.y),-axis.x,0));
    const auto& bind=rest[j+3];
    const V lower=rest[j+2]-bind,full=rest[j]-bind;
    const float angle=std::atan2(lower.x,lower.y)-std::atan2(full.x,full.y);
    const float reach=(a+b)*.998f;
    const float limit=std::acos(glm::clamp((distance*distance+c*c-reach*reach)/(2*c*distance),-1.f,1.f));
    // Keep the bear's heel and toes together on the ground during stance.
    // The reach limit releases the heel naturally at the end of a stride.
    const float flat=std::atan2(lower.x,lower.y)-std::atan2(axis.x,axis.y)-slope;
    const bool hindHorse=horse && i>=2;
    const float swing=angle+(i<2?foreSwing:hindHorse?-.24f:-.39f)*lift;
    const float flex=glm::clamp(glm::mix(swing,flat,soleWeight*(hindHorse?.52f:1.f)),-limit,limit);
    p[j+2]=foot+c*(axis*std::cos(flex)+forward*std::sin(flex));
    const V segment=p[j+2]-p[j];
    const float d=glm::max(.0001f,glm::length(segment));
    const V dir=segment/d;
    const float along=glm::clamp((d*d+a*a-b*b)/(2*d),0.f,a);
    const V plane=forward-dir*glm::dot(forward,dir);
    const V pole=plane/glm::max(.0001f,glm::length(plane));
    // The horse's front hinge models the carpus below the elbow. Unlike
    // the other rigs' front elbow, the carpus folds toward the chest front.
    const float direction=i<2 && !horse?-1.f:1.f;
    p[j+1]=p[j]+dir*along+pole*(direction*std::sqrt(glm::max(0.f,a*a-along*along)));
}
} // namespace Gait

// Accumulate phase in cycles, independently of the idle animation clock.
inline float Cadence(Species species,float speed){return Gait::Rhythm(species,speed).frequency;}

// ground contains foot elevations in front-left, front-right, rear-left,
// rear-right order, relative to the ground beneath the animal's centre.
inline Pose Animate(Species species,float phase,float seconds,float speed,
                    const std::array<float,4>& ground,float alert){
    const auto cycle=Gait::Rhythm(species,speed);
    const auto& breed=Info(species);
    const bool horse=species==Horse,bear=species==BlackBear || species==BrownBear;
    const Pose rest=Rest(species);
    Pose p=rest;
    const float h=breed.height,run=cycle.gallop,motion=cycle.motion;
    const float theta=phase*glm::two_pi<float>();
    const float clock=seconds/std::sqrt(h);
    const float breath=std::sin(clock*1.9f);
    const float left=.5f*(ground[0]+ground[2]),right=.5f*(ground[1]+ground[3]);
    const float front=.5f*(ground[0]+ground[1]),rear=.5f*(ground[2]+ground[3]);
    const float slope=glm::clamp(std::atan2(front-rear,breed.length),-.47f,.47f);
    const float pitch=slope+motion*(cycle.bound?-.20f*std::sin(theta+.25f):
        horse?.091f*run*std::sin(theta+.43f):.088f*run*std::sin(theta));
    const float rocking=bear?glm::mix(.069f,.032f,run):horse?.024f:.037f;
    const float roll=glm::clamp(std::atan2(left-right,rest[Leg(1,3)].z-rest[Leg(0,3)].z),-.35f,.35f)
        +(cycle.bound?0:rocking*motion*std::sin(theta));
    const float flex=cycle.bound?.105f+.10f*std::sin(theta):
        horse?.024f+.025f*cycle.trot+.043f*run+.016f*std::sin(2*theta-1.15f):
        .045f+.026f*cycle.trot+.073f*run+.03f*std::sin(2*theta-1.15f);
    const float takeoff=(cycle.bound?cycle.beat[3]:cycle.beat[1])+cycle.duty;
    const float flight=glm::clamp((glm::fract(phase)-takeoff)/glm::max(.001f,1-takeoff),0.f,1.f);
    const float suspension=cycle.bound?.44f:.13f*run*glm::smoothstep(0.f,.21f,1-takeoff);
    float trotLift=0;
    if(horse && cycle.trot>.9f && run<.12f){
        // During a trot there are two suspension intervals. Derive their
        // lengths from the contacts so the hooves stay put in transitions.
        float since=1,until=1;
        for(float beat:cycle.beat){
            const float elapsed=glm::fract(phase-beat);
            since=glm::min(since,elapsed-cycle.duty);
            until=glm::min(until,1-elapsed);
        }
        trotLift=.023f*glm::clamp(4*since*until/.0036f,0.f,1.f)
            *glm::smoothstep(.9f,1.f,cycle.trot)*(1-glm::smoothstep(0.f,.12f,run));
    }
    const float airborne=h*motion*(suspension*4*flight*(1-flight)+trotLift);
    const float sway=cycle.bound?0:(bear?.051f:horse?.018f:.028f)*motion*std::sin(theta-.8f);
    const V shift(0,.5f*(front+rear)+h*(.006f*breath-flex*motion)+airborne,h*sway);
    const V pivot=.5f*(rest[Hip]+rest[Chest]);
    const auto body=[&](V point){
        const V d=point-pivot;
        const float c=std::cos(roll),s=std::sin(roll);
        return pivot+shift+Gait::Tilt(V(d.x,d.y*c-d.z*s,d.y*s+d.z*c),pitch);
    };
    for(unsigned j:{Hip,Chest,Withers})p[j]=body(rest[j]);

    const float stride=speed/glm::max(cycle.frequency,.001f);
    // The chest is already low at full gallop. Limit the additional foot
    // lift and let the foot trail the wrist during recovery. On the horse
    // the first hinge is the carpus, so the offset has the opposite sign.
    const float recovery=cycle.bound || bear?0.f:run;
    const float foreSwing=.37f+recovery*(horse?-.16f:.14f);
    const float foreOffset=h*recovery*(horse?.093f:-.092f);
    float lift[4]{},lowerBy=0;
    for(int i=0;i<4;++i){
        const auto j=Leg(i);
        const float step=glm::fract(phase-cycle.beat[i]);
        const float swing=glm::clamp((step-cycle.duty)/(1-cycle.duty),0.f,1.f);
        // In stance dx/dt = -speed, cancelling the root translation.
        // Match that velocity at both ends of swing without increasing the
        // leg reach for a long airborne stride. Only stance cancels travel.
        const float edge=glm::min(.31f,.48f*cycle.duty/(1-cycle.duty));
        const auto ease=[&](float t){
            const float weight=glm::max(0.f,1-t/edge);
            return t*weight*weight;
        };
        const float travel=step<=cycle.duty?stride*(.5f*cycle.duty-step):
            stride*(cycle.duty*(swing*swing*(3-2*swing)-.5f)+(1-cycle.duty)*(ease(1-swing)-ease(swing)));
        const float arc=std::sin(glm::pi<float>()*swing);
        lift[i]=motion*arc*arc;
        const float clearance=cycle.bound?.37f:bear?.078f+.06f*cycle.trot+.14f*run:
            horse?.084f+.092f*cycle.trot+(i<2?.070f:.118f)*run:
            .112f+.105f*cycle.trot+(i<2?.014f:.114f)*run;
        // The squared arc and its derivative vanish at both foot contacts.
        const float dx=travel+(i<2?foreOffset*lift[i]:0.f);
        p[j]=body(rest[j]);
        p[j+3]=rest[j+3]+V(dx,ground[i]+h*clearance*lift[i]+airborne,(i%2?1.f:-1.f)*.044f*h*lift[i]);
        float reach=0;
        for(int k=0;k<3;++k)reach+=glm::distance(rest[j+k],rest[j+k+1]);
        const V delta=p[j]-p[j+3];
        const float maxY=std::sqrt(glm::max(0.f,reach*reach*.996f-delta.x*delta.x-delta.z*delta.z));
        lowerBy=glm::max(lowerBy,delta.y-maxY);
    }
    lowerBy=glm::min(lowerBy,.25f*h);
    for(unsigned j:{Hip,Chest,Withers})p[j].y-=lowerBy;
    for(int i=0;i<4;++i){
        p[Leg(i)].y-=lowerBy;
        const float sole=bear || horse?1-glm::smoothstep(0.f,.52f,lift[i]):0;
        Gait::LegIK(p,rest,i,lift[i],sole,slope,horse,foreSwing);
    }

    // Counter the trunk pitch with the neck, look about at rest, and
    // raise the muzzle when alerted. Tail segments trail the hips in phase.
    const float idle=(1-motion)*(1-glm::clamp(alert,0.f,1.f));
    const float look=idle*(.30f*std::sin(.78f*clock)+.16f*std::sin(1.42f*clock));
    const float sniff=idle*glm::smoothstep(.07f,.94f,std::sin(clock*.62f));
    const float dip=glm::min(.49f,.35f*h/(breed.neck+breed.head));
    // The horse balances each walking stride with its neck, steadies at
    // a diagonal trot, then follows the longer rocking arc of a canter.
    const float headMotion=horse?(.077f-.065f*cycle.trot)*std::sin(2*theta-.76f)
        +.087f*run*std::sin(theta-.8f):(bear?.023f:.041f)*std::sin(2*theta-.76f);
    const float nod=.017f*breath+.14f*alert-dip*sniff+motion*headMotion;
    const auto direct=[&](unsigned child,unsigned parent,float yaw,float tilt){
        p[child]=p[parent]+Gait::Turn(Gait::Tilt(rest[child]-rest[parent],tilt),yaw);
    };
    const float stretch=run*glm::min(1.f,.64f*h/breed.neck);
    const float chin=species==Badger?.16f:0;
    direct(Neck,Chest,.3f*look,.67f*pitch+nod-.21f*stretch+chin);
    direct(Head,Neck,.7f*look,.40f*pitch+nod-.14f*stretch+chin);
    direct(Nose,Head,look,.2f*pitch+nod-.48f*dip*sniff);
    const float wag=.14f+.18f*motion;
    const float stream=horse?.19f*motion+.19f*run:0;
    direct(Tail,Hip,wag*std::sin(theta-.77f)*motion+.09f*std::sin(clock),pitch-.29f*run-stream);
    direct(Tip,Tail,1.4f*wag*std::sin(theta-1.63f)*motion+.16f*std::sin(clock-.8f),pitch-.39f*run-stream);
    if(horse){
        // Sweep the long tail backwards when it brushes the rear terrain.
        const float floor=rear+Radius(species,Tip);
        if(p[Tip].y<floor){
            const V d=p[Tip]-p[Tail];
            const float dy=floor-p[Tail].y;
            const float dx=std::sqrt(glm::max(0.f,glm::dot(d,d)-dy*dy-d.z*d.z));
            p[Tip]=p[Tail]+V(-dx,dy,d.z);
        }
    }
    return p;
}
} // namespace Mammal
