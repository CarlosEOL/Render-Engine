#pragma once
#include "SuitPhysics.h"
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
    V shoe{};
    float extension=0;
};

// Signed approach side also carries the continuous peg-to-ground blend.
// Keep the sign fixed as speed fluctuates at a stop.
inline void Advance(V& motion,float dt,float speed,bool onGround){
    dt=glm::clamp(dt,0.f,.1f);
    motion.x=glm::min(1.f,motion.x+dt/.95f);
    const float target=onGround && motion.x>=1.f?1.f-glm::smoothstep(.2f,1.9f,speed):0.f;
    float support=2*(1-std::abs(motion.y));
    support+=glm::clamp(target-support,-dt/.32f,dt/.44f);
    motion.y=std::copysign(1.f-.5f*support,motion.y);
}

// The motion vector carries mount progress, approach side and steering.
// Only the rendered vehicle supplies translation and rotation, even on a
// moving cargo deck or when another client owns the vehicle.
inline Frame Sample(int model,V motion,AstronautMesh::Style style=AstronautMesh::Style::Man){
    using namespace AstronautMesh;
    const bool bike=VehicleSeats::Bike(model);
    const float scale=Scale(style);
    const bool shortRider=bike && scale<1.f;
    const float t=glm::clamp(motion.x,0.f,1.f),side=motion.y<0?-1.f:1.f;
    const V seat=VehicleSeats::Pelvis(model),stand=VehicleSeats::Stand(model,side);
    const auto phase=[&](float a,float b){return glm::smoothstep(a,b,t);};
    const float rise=phase(.12f,.46f),settle=phase(.59f,.96f);
    const float swing=phase(.28f,.84f);
    const float arc=4*swing*(1-swing);
    Frame result{};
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
        pelvis.z+=.032f*(rise-settle);
    }
    const float seated=bike?settle:1.f;
    const float lean=bike?VehicleSeats::Lean(model)*phase(0,.38f)+.19f*(rise-settle):VehicleSeats::Lean(model);
    const float roll=bike?glm::clamp(motion.z,-1.f,1.f)*.105f*seated*(1-support)+side*tilt*.32f:0.f;
    auto shift=[](V p){return glm::translate(M(1),p);};
    const V x(1,0,0),z(0,0,1);
    auto& bones=result.bones;
    bones[Body]=glm::rotate(glm::rotate(M(1),roll,z),lean,x)*shift({0,-.91f,0});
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
        if(bike){
            const V start(stand.x+.145f*s*scale,.13f*scale,stand.z);
            if(shortRider)foot=VehicleSeats::JuniorAnkle(model,s);
            if(nearSide){
                const float step=phase(.02f,.37f);
                foot=glm::mix(start,foot,step)+V(.08f*s,shortRider?.24f:.165f,0)*(4*step*(1-step));
            }else{
                // The trailing boot sweeps aft, rises over the saddle and
                // descends on the far peg only after crossing the centre.
                const V plant(.72f*side,.13f,seat.z+.05f);
                const auto release=phase(.32f,.79f);
                foot=glm::mix(glm::mix(start,plant,phase(0,.28f)),foot,release);
                foot.x-=.29f*side*phase(.52f,.73f)*(1-phase(.77f,.95f));
                foot.y=glm::mix(foot.y,seat.y+.26f,phase(.24f,.47f)*(1-phase(.63f,.885f)));
                foot.z-=.506f*phase(.36f,.55f)*(1-phase(.584f,.77f));
            }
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
            const float ground=(toe+drop+std::abs(foot.x)*std::sin(tilt))/std::cos(tilt);
            foot.y=glm::mix(foot.y,shortRider?seat.y-.307f:ground,plant)+.085f*4*brace*(1-brace);
        }
        const V pole=bike?V(s*glm::mix(.50f,2.15f,phase(.33f,.55f)),.08f,1):V(.06f*s,0,1);
        const float shiftOut=shortRider?0.f:brace;
        const auto sole=solve(ThighX+2*i,hip,knee,ankle,{hip.x+.058f*s*shiftOut,-.038f*shiftOut,0},
                              (foot-pelvis)/(bike?scale:1.f),pole);
        const M boot=glm::rotate(shift(sole),nearSide?side*tilt:0.f,z);
        bones[BootX+i]=glm::rotate(boot,bike&&!nearSide?.52f*arc:pitch,x)*shift(-ankle);
        if(shortRider && brace>.55f){
            // The junior suit has a powered sole. Extend only once the
            // boot has swung clear of the raised footrest.
            result.shoe=V(result.chassis*glm::vec4(pelvis+scale*sole,1))-V(0,.13f*scale,0);
            result.extension=result.shoe.y*glm::smoothstep(.55f,1.f,brace);
        }
        const V shoulder(.29f*s,1.48f,0),elbow(.34f*s,1.16f,0),palm(.355f*s,.85f,.016f);
        const V socket(bones[Body]*glm::vec4(shoulder,1));
        V grip=VehicleSeats::Grip(model,s)-pelvis;
        const float reach=bike?phase(nearSide?0.f:.12f,nearSide?.43f:.72f):1.f;
        if(bike){
            grip+=V(0,.086f,-.066f);
            if(shortRider)grip=V(s*.36f,.325f,.50f);
        }
        V target=glm::mix(socket+V(.08f*s,-.61f,.08f),grip,reach);
        if(bike)target.y+=(nearSide?.22f:.34f)*4*reach*(1-reach);
        solve(ArmX+2*i,shoulder,elbow,palm,socket,target,
              {.44f*s,-1,-.32f});
    }
    SuitPhysics::SizePose(bones,style,bike?V(0):V(0,-.085f,.15f));
    return result;
}
}
