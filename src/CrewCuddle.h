#pragma once
#include "CabinMotion.h"

// Both sleepers solve in the mattress frame (+X feet, +Y up, +Z across).
// Bed slots and network anchors stay fixed while the joints move together.
namespace CrewCuddle {
using Rig=CabinMotion::ArmRig;
using Pose=SuitPhysics::Pose;
using V=glm::vec3;
using M=glm::mat4;

struct Partner {
    V delta{}; // Other berth anchor minus this one, in metres before sizing.
    Rig rig{};
    float scale=1,weight=0;
};

// Solve each arm in bed space. The lower elbow lies alongside the ribs,
// while the upper elbow clears both sleepers on its way over the quilt.
inline void Reach(Pose& pose,const Pose& rest,int i,Rig rig,V goal,V pole,float t){
    using namespace AstronautMesh;
    using CabinMotion::Point;
    const auto& body=pose[Body];
    const auto arm=CabinMotion::BindArm(i,rig);
    const V shoulder=Point(body,arm.shoulder);
    const V upper=arm.elbow-arm.shoulder,lower=arm.palm-arm.elbow;
    const float a=glm::length(upper),b=glm::length(lower);
    const float span=glm::length(goal-shoulder);
    const V axis=span>.0001f?(goal-shoulder)/span:V(1,0,0);
    const float d=glm::clamp(span,std::abs(a-b)+.016f,a+b-.002f);
    const float along=(a*a-b*b+d*d)/(2*d);
    V bend=pole-axis*glm::dot(pole,axis);
    if(glm::dot(bend,bend)<.0001f)
        bend=glm::cross(axis,std::abs(axis.y)<.9f?V(0,1,0):V(0,0,1));
    const V elbow=along*axis+glm::normalize(bend)*std::sqrt(glm::max(0.f,a*a-along*along));
    auto turn=[&](V bind,V direction){
        const V local=glm::transpose(glm::mat3(body))*direction;
        return body*glm::mat4_cast(glm::quat(glm::normalize(bind),glm::normalize(local)));
    };
    // Publish the suit pivots. CasualPose applies the narrower shoulder
    // and elbow positions once at draw time on every observing client.
    const auto suit=CabinMotion::BindArm(i,Rig::Suit);
    const int joint=ArmX+2*i;
    const V offset=Point(rest[joint],suit.shoulder)-Point(rest[Body],suit.shoulder);
    pose[joint]=CabinMotion::Joint(rest[joint],turn(upper,elbow),t,suit.shoulder,
                                  Point(body,suit.shoulder)+(1-t)*offset);
    pose[joint+1]=CabinMotion::Joint(rest[joint+1],turn(lower,d*axis-elbow),t,suit.elbow,
                                    Point(pose[joint],suit.elbow));
}

inline void Apply(Pose& pose,Rig rig,float scale,const Partner& partner,float age){
    using namespace AstronautMesh;
    using CabinMotion::Around;
    constexpr V x(1,0,0),y(0,1,0),z(0,0,1),hip(0,.91f,0),neck(0,1.59f,0);
    if(!(partner.weight>0 && scale>0 && partner.scale>0 && std::abs(partner.delta.z)>.01f))return;
    const auto rest=pose;
    const bool suited=rig==Rig::Suit,otherSuit=partner.rig==Rig::Suit;
    const float toward=partner.delta.z>0?1.f:-1.f;
    const float t=glm::smoothstep(0.f,1.f,partner.weight);
    const float turn=glm::smoothstep(.04f,.88f,partner.weight);
    const float wrap=glm::smoothstep(.18f,1.f,partner.weight);
    const float breath=std::sin(1.57079633f*age+toward*.79f);
    // Reserve room for each shoulder, helmet and pack on its own side of
    // the midpoint, even across two lanes or with unequal statures.
    const float half=.5f*std::abs(partner.delta.z);
    const float travel=half-(suited?.358f:.216f)*scale;
    const float otherTravel=half-(otherSuit?.358f:.216f)*partner.scale;
    const V offset(0,suited?.012f:.097f,toward*travel/scale);
    const auto bed=M(glm::mat3(-z,-x,y));
    const auto root=glm::translate(M(1),offset)*glm::translate(bed,-hip);
    const float pillow=std::asin(glm::clamp(rest[Body][1].y,-1.f,1.f));
    const float incline=suited?pillow:glm::max(.045f,pillow-.097f);
    const float roll=suited?.54f:1.16f;
    auto torso=Around(root,hip,x,incline);
    torso=Around(torso,hip,z,toward*(suited?.018f:.044f));
    torso=Around(torso,hip,y,-toward*(roll+.009f*breath));
    pose[Body]=CabinMotion::Joint(rest[Body],torso,turn,hip,t*offset);
    const auto head=Around(Around(torso,neck,x,suited?-.07f:.095f),neck,y,
                           -toward*(suited?.34f:.27f));
    pose[Head]=CabinMotion::Joint(rest[Head],head,t,neck,CabinMotion::Point(pose[Body],neck));

    const auto legs=Around(root,hip,y,-toward*(suited?.46f:1.f));
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        const bool upper=side==toward;
        if(upper){
            // One palm settles over the far shoulder, the other over the
            // waist. Their arms therefore occupy different longitudinal bands.
            const V contact(toward>0?-.447f:-.192f,otherSuit?.25f:.313f,toward*.053f);
            V goal=(partner.delta-z*(toward*otherTravel)+contact*partner.scale)/scale;
            goal.y+=.145f*4.f*wrap*(1.f-wrap)+.004f*breath;
            Reach(pose,rest,i,rig,goal,{toward>0?.38f:1.38f,1.f,.16f*toward},wrap);
        }else{
            const V tucked(-.568f,suited?.012f:.108f,toward*(suited?.263f:.154f));
            Reach(pose,rest,i,rig,t*offset+tucked,{1,-.20f,suited?0.f:.07f*toward},turn);
        }

        // Stagger the knees and fold the heels back under the thighs.
        // The toes stay on their own side of the mattress centreline.
        const V socket(.145f*side,.91f,0),knee(.145f*side,.49f,0),ankle(.145f*side,.13f,0);
        const float thigh=suited?(upper?.025f:.215f):(upper?-.32f:-.08f);
        const float shin=suited?(upper?.65f:.415f):(upper?.48f:.18f);
        const M femur=Around(legs,socket,x,thigh);
        const M calf=Around(femur,knee,x,shin-thigh);
        const M boot=Around(Around(calf,ankle,x,.095f-shin),ankle,y,side*.135f);
        const int leg=ThighX+2*i;
        const auto set=[&](int j,const M& target,V pivot,int parent){
            pose[j]=CabinMotion::Joint(rest[j],target,t,pivot,CabinMotion::Point(pose[parent],pivot));
        };
        set(leg,femur,socket,Body);
        set(leg+1,calf,knee,leg);
        set(BootX+i,boot,ankle,leg+1);
    }
}
}
