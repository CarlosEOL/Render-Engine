#pragma once
#include "CabinMotion.h"
#include "VehicleSeats.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cmath>

namespace VehicleRider {
using V=glm::vec3;
using M=glm::mat4;
struct Frame {
    V pelvis;
    SuitPhysics::Pose bones;
    M chassis{1};
    float folded=0;
    float door=0;
    V shoe{};
    float extension=0;
};

inline float Duration(int model){
    return VehicleSeats::Bike(model)?1.05f:Formula::Car(model)?1.62f:
        1.23f+.48f*glm::max(0.f,VehicleSeats::Pelvis(model).y-1.f);
}
// Negative progress covers the walk from the interaction point to the
// running board. The same vehicle-local path is sampled on other clients.
inline float ApproachLength(int model,float side,V origin){
    const V delta=VehicleSeats::Stand(model,side)-origin;
    return glm::length(glm::vec2(delta.x,delta.z));
}
// Signed approach side also carries the continuous peg-to-ground blend.
// Keep the sign fixed as speed fluctuates at a stop.
inline void Advance(V& motion,float dt,float speed,bool onGround,int model=2,V origin={}){
    dt=glm::clamp(dt,0.f,.1f);
    if(motion.x<0){
        const float seconds=glm::max(.15f,ApproachLength(model,motion.y,origin)/2.25f);
        const float used=glm::min(dt,-motion.x*seconds);
        motion.x=glm::min(0.f,motion.x+used/seconds);
        if(used>=dt)return;
        motion.x=0;
        dt-=used;
    }
    motion.x=glm::min(1.f,motion.x+dt/Duration(model));
    if(!VehicleSeats::Bike(model))return;
    const float target=onGround && motion.x>=1.f?1.f-glm::smoothstep(.2f,1.9f,speed):0.f;
    float support=2*(1-std::abs(motion.y));
    support+=glm::clamp(target-support,-dt/.32f,dt/.44f);
    motion.y=std::copysign(1.f-.5f*support,motion.y);
}

// The motion vector carries mount progress, approach side and steering.
// Only the rendered vehicle supplies translation and rotation, even on a
// moving cargo deck or when another client owns the vehicle.
inline Frame Sample(int model,V motion,AstronautMesh::Style style=AstronautMesh::Style::Man,
                    CabinMotion::ArmRig rig=CabinMotion::ArmRig::Suit,V origin={},const Appearance::Look& look={}){
    using namespace AstronautMesh;
    const bool bike=VehicleSeats::Bike(model);
    const bool race=Formula::Car(model),casual=rig!=CabinMotion::ArmRig::Suit;
    const float scale=Scale(style,look);
    const bool junior=Scale(style)<1.f;
    const bool shortRider=bike && junior;
    const V anchor=bike?V(0):V(0,-.085f,.15f);
    // Convert fixed vehicle contacts back to the rider's unscaled IK frame.
    const auto local=[&](V point){return anchor+(point-anchor)/scale;};
    const float t=glm::clamp(motion.x,0.f,1.f),side=motion.y<0?-1.f:1.f;
    const V seat=VehicleSeats::Pelvis(model);
    V stand=VehicleSeats::Stand(model,side);
    const float walk=glm::clamp(motion.x+1.f,0.f,1.f);
    const float steps=std::ceil(ApproachLength(model,side,origin)/.62f);
    const float stride=std::sin(walk*steps*3.14159265f)*glm::smoothstep(0.f,.13f,walk)*
                       (1-glm::smoothstep(.86f,1.f,walk));
    const V direction=stand-origin;
    if(walk<1)stand=glm::mix(origin,stand,glm::smoothstep(0.f,1.f,walk));
    if(!junior)stand.y+=.91f*(scale-1.f);
    const auto phase=[&](float a,float b){return glm::smoothstep(a,b,t);};
    const float rise=phase(.12f,.46f),settle=phase(.59f,.96f);
    const float swing=phase(.28f,.84f);
    const float arc=4*swing*(1-swing);
    Frame result{};
    const bool enclosed=model==0 || model==4;
    if(enclosed)result.door=side*phase(0,.20f)*(1-phase(.80f,1.f));
    const float support=bike && t>=1.f?glm::smoothstep(0.f,1.f,2*(1-std::abs(motion.y))):0.f;
    result.folded=phase(.60f,.98f);
    const float tilt=(model==2?.34f:.18f)*support;
    const float drop=(model==2?-.021f:.117f)*support;
    result.chassis=glm::rotate(glm::translate(M(1),V(0,-drop,0)),-side*tilt,V(0,0,1));
    auto& pelvis=result.pelvis;
    pelvis=seat;
    if(bike){
        pelvis.x=glm::mix(stand.x,.59f*side,phase(0,.31f))*(1-phase(.35f,.8f));
        const float lift=model==2?.15f:.235f;
        pelvis.y=glm::mix(stand.y,seat.y+lift,rise)-lift*settle;
        if(shortRider)pelvis.y+=.91f*(scale-1.f)*(1-phase(.04f,.32f))+.075f*(rise-settle);
        pelvis.z=stand.z+.032f*(rise-settle);
    }else{
        // Climb to sill height before moving inboard. A race cockpit is
        // entered from above, with both legs forward before reclining.
        const float sill=race?1.10f:seat.y+(enclosed?.075f:.18f);
        pelvis.x=glm::mix(stand.x,seat.x,phase(.10f,.78f));
        pelvis.y=glm::mix(stand.y,sill,phase(.08f,.46f))+(seat.y-sill)*phase(.54f,.98f);
        pelvis.z=glm::mix(stand.z,seat.z,phase(.10f,.78f))+.09f*(rise-settle);
    }
    pelvis.y+=.035f*stride*stride;
    const float azimuth=walk<1?std::atan2(direction.x,direction.z):0.f;
    const float yaw=glm::mix(azimuth,-side*(bike?.52f:1.1f),glm::smoothstep(.55f,1.f,walk))*
                    (1-phase(.14f,.73f));
    const float lean=(VehicleSeats::Lean(model)+(casual?.07f:0.f))*phase(race?.60f:0.f,race?.98f:.48f)
                    +(bike?.19f:enclosed?.48f:.32f)*(rise-settle);
    const float roll=bike?glm::clamp(motion.z,-1.f,1.f)*.105f*settle*(1-support)+side*tilt*.32f:0.f;
    auto shift=[](V p){return glm::translate(M(1),p);};
    const V x(1,0,0),z(0,0,1);
    auto& bones=result.bones;
    const auto turn=glm::rotate(M(1),yaw,V(0,1,0));
    bones[Body]=glm::rotate(glm::rotate(turn,roll,z),lean,x)*shift({0,-.91f,0});
    bones[Head]=bones[Body];
    SuitPhysics::AimHead(bones,{roll*2,-.06f-.27f*(rise-settle),1});

    // Solve each two-link chain with its original seam positions. Clamp
    // reach during the step-up instead of stretching the pressure suit.
    auto solve=[&](int joint,V a,V b,V c,V root,V target,V pole){
        const float l=glm::length(b-a),r=glm::length(c-b);
        const V delta=target-root;
        const float distance=glm::length(delta);
        const V axis=distance>.0001f?delta/distance:V(0,-1,0);
        const float d=glm::clamp(distance,std::abs(l-r)+.001f,l+r-.0002f);
        const float along=(l*l+d*d-r*r)/(2.f*d);
        V normal=pole-axis*glm::dot(pole,axis);
        if(glm::dot(normal,normal)<1e-6f)normal=glm::cross(axis,std::abs(axis.x)<.8f?x:z);
        const V bend=root+axis*along+glm::normalize(normal)*std::sqrt(glm::max(0.f,l*l-along*along));
        auto link=[&](V bind,V dir,V start,V end){
            const glm::quat rotation(glm::normalize(dir),glm::normalize(end-start));
            return shift(start)*glm::mat4_cast(rotation)*shift(-bind);
        };
        bones[joint]=link(a,b-a,root,bend);
        bones[joint+1]=link(b,c-b,bend,root+axis*d);
        return root+axis*d;
    };
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const bool nearSide=s==side;
        const V hip(.145f*s,.91f,0),knee(.145f*s,.49f,0),ankle(.145f*s,.13f,0);
        V foot=VehicleSeats::Ankle(model,s);
        if(!junior)foot.y+=.13f*(scale-1.f);
        const V start=stand+glm::mat3(turn)*V(.145f*s*scale,-.78f*scale+.12f*glm::max(0.f,s*stride),.22f*s*stride);
        if(bike){
            if(shortRider)foot=VehicleSeats::JuniorAnkle(model,s);
            if(nearSide){
                const float step=phase(.02f,.37f);
                foot=glm::mix(start,foot,step)+V(.08f*s,shortRider?.24f:.165f,0)*(4*step*(1-step));
            }else{
                // The trailing boot sweeps aft, rises over the saddle and
                // descends on the far peg only after crossing the centre.
                const V plant(.72f*side,.13f*scale,seat.z+.05f);
                const auto release=phase(.32f,.79f);
                foot=glm::mix(glm::mix(start,plant,phase(0,.28f)),foot,release);
                foot.x-=.29f*side*phase(.52f,.73f)*(1-phase(.77f,.95f));
                foot.y=glm::mix(foot.y,seat.y+.26f,phase(.24f,.47f)*(1-phase(.63f,.885f)));
                foot.z-=.506f*phase(.36f,.55f)*(1-phase(.584f,.77f));
            }
        }else{
            // The inboard foot takes the first step. The trailing foot
            // clears the side panel after weight shifts onto that foot.
            const float lift=phase(nearSide?.29f:.02f,nearSide?.57f:.31f);
            const float cross=phase(nearSide?.39f:.13f,nearSide?.83f:.61f);
            const float plant=phase(nearSide?.67f:.45f,nearSide?.95f:.77f);
            const float clearance=race?.86f:seat.y-.11f;
            const V pedal=foot;
            foot=glm::mix(start,pedal,cross);
            foot.y=glm::mix(start.y,clearance,lift)+(pedal.y-clearance)*plant;
            foot.z+=.12f*(lift-plant);
        }
        const float brace=nearSide?support:0.f;
        const float pitch=shortRider?0.f:.93f*glm::smoothstep(.32f,1.f,brace);
        if(brace>0){
            const float sweep=glm::smoothstep(0.f,.54f,brace);
            const float plant=glm::smoothstep(.27f,1.f,brace);
            foot.x=glm::mix(foot.x,s*(shortRider?.477f:.575f),sweep);
            foot.z=glm::mix(foot.z,seat.z+.023f,plant);
            // Project the toe contact back into the banked chassis frame.
            const float toe=(style==Style::Woman || style==Style::Aurora)?.2425f:.249f;
            const float ground=(toe*scale+drop+std::abs(foot.x)*std::sin(tilt))/std::cos(tilt);
            foot.y=glm::mix(foot.y,shortRider?seat.y-.307f:ground,plant)+.085f*4*brace*(1-brace);
        }
        const V pole=glm::mat3(turn)*(bike?V(s*glm::mix(.50f,2.15f,phase(.33f,.55f)),.08f,1):V(.06f*s,0,1));
        const float shiftOut=shortRider?0.f:brace;
        const auto sole=solve(ThighX+2*i,hip,knee,ankle,glm::mat3(turn)*V(hip.x+.058f*s*shiftOut,-.038f*shiftOut,0),
                               junior && !bike?foot-pelvis:local(foot-pelvis),pole);
        const M boot=glm::rotate(shift(sole)*turn,nearSide?side*tilt:0.f,z);
        bones[BootX+i]=glm::rotate(boot,bike&&!nearSide?.52f*arc:pitch,x)*shift(-ankle);
        if(shortRider && brace>.55f){
            // The junior suit has a powered sole. Extend only once the
            // boot has swung clear of the raised footrest.
            result.shoe=V(result.chassis*glm::vec4(pelvis+scale*sole,1))-V(0,.13f*scale,0);
            result.extension=result.shoe.y*glm::smoothstep(.55f,1.f,brace);
        }
        const auto shoulder=CabinMotion::BindArm(i,rig).shoulder;
        const V socket(bones[Body]*glm::vec4(shoulder,1));
        V grip=VehicleSeats::Grip(model,s)-pelvis;
        const float reach=bike?phase(nearSide?0.f:.12f,nearSide?.39f:.73f):
                               phase(nearSide?.25f:.43f,nearSide?.70f:.88f);
        if(bike){
            grip+=V(0,casual?.012f:.025f,casual?0.f:-.018f);
            if(shortRider)grip=V(s*.36f,.325f,.50f);
        }
        if(!junior)grip=local(grip);
        const V rest=socket+glm::mat3(turn)*V(.08f*s,-.61f,.08f-.16f*s*stride);
        V target=glm::mix(rest,grip,reach);
        target.y+=(nearSide?.22f:.34f)*4*reach*(1-reach);
        // Use the actual clothing seams and keep suit-space rotations on
        // the wire. CasualPose retargets the pivots once at draw time.
        bones[ArmX+2*i]=bones[ForearmX+2*i]=bones[Body];
        CabinMotion::Reach(bones,i,CabinMotion::Point(glm::inverse(bones[Body]),target),1.f,rig);
    }
    SuitPhysics::SizePose(bones,style,anchor,look);
    return result;
}
}
