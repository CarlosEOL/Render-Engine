#pragma once
#include "SuitPhysics.h"
#include "PilotSeat.h"
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

// Suit joints use the unscaled bind frame. Resolve the pose here, then size it
// once for the wearer and publish the same bones to the other occupants.
namespace CabinMotion {
using namespace AstronautMesh;
using Pose=SuitPhysics::Pose;
using V=glm::vec3;
using M=glm::mat4;
inline V Point(const M& m,V p){return V(m*glm::vec4(p,1));}
inline M Around(M m,V hinge,V axis,float angle){
    return glm::translate(glm::rotate(glm::translate(m,hinge),angle,axis),-hinge);
}
inline M Joint(const M& a,const M& b,float t,V pivot,V location){
    // A held prop can drive a pose after SizePose. Keep the bone scale
    // through the solve, including a partial reach during a gesture.
    M m=b;
    if(t<1.f){
        const float sa=glm::length(V(a[1])),sb=glm::length(V(b[1]));
        const auto qa=glm::normalize(glm::quat_cast(glm::mat3(a)/sa));
        const auto qb=glm::normalize(glm::quat_cast(glm::mat3(b)/sb));
        m=glm::scale(glm::mat4_cast(glm::slerp(qa,qb,t)),V(glm::mix(sa,sb,t)));
    }
    m[3]=glm::vec4(location-glm::mat3(m)*pivot,1);
    return m;
}

// Two fixed-length links. The elbow pole is below and outboard of the
// shoulder. Interpolate rotations about the seams, never matrix components.
enum class ArmRig { Suit, Man, Woman };
inline ArmRig RigFor(Style style,const Appearance::Look& look){
    if(Helmeted(style,look))return ArmRig::Suit;
    return style==Style::Man?ArmRig::Man:ArmRig::Woman;
}
struct ArmBind {
    V shoulder,elbow,palm;
    float Reach()const{return glm::distance(shoulder,elbow)+glm::distance(elbow,palm)-.002f;}
};
inline ArmBind BindArm(int i,ArmRig rig,bool clasp=false){
    const float s=i?-1.f:1.f;
    // Match a clasp at the first knuckles, just below the palm centre.
    const float offset=clasp?.045f:0.f;
    if(rig==ArmRig::Suit)return {{.29f*s,1.48f,0},{.34f*s,1.16f,0},{.355f*s,.85f-offset,.016f}};
    const bool woman=rig==ArmRig::Woman;
    return {{(woman?.157f:.176f)*s,1.454f,-.019f},{(woman?.209f:.222f)*s,1.17f,-.034f},
            {(woman?.24434f:.24826f)*s,.851f-offset,woman?.08822f:.08985f}};
}
inline void Reach(Pose& pose,int i,V goal,float amount,ArmRig rig=ArmRig::Suit,bool clasp=false){
    if(amount<=0)return;
    const float s=i?-1.f:1.f;
    const auto [shoulder,elbow,palm]=BindArm(i,rig,clasp);
    const float upper=glm::distance(shoulder,elbow),lower=glm::distance(elbow,palm);
    V axis=goal-shoulder;
    const float distance=glm::length(axis);
    if(distance<.001f)return;
    axis/=distance;
    const float length=glm::clamp(distance,.135f,upper+lower-.002f);
    const float along=(upper*upper+length*length-lower*lower)/(2*length);
    V pole((clasp?.26f:.32f)*s,-1,-.41f);
    pole-=axis*glm::dot(axis,pole);
    if(glm::dot(pole,pole)<.0001f)pole=glm::cross(axis,V(0,0,1));
    const V bend=shoulder+axis*along+glm::normalize(pole)*std::sqrt(glm::max(0.f,upper*upper-along*along));
    const auto& torso=pose[Body];
    auto rotate=[&](V from,V to){
        return torso*glm::mat4_cast(glm::quat(glm::normalize(from),glm::normalize(to)));
    };
    auto& arm=pose[ArmX+2*i];
    auto& sleeve=pose[ForearmX+2*i];
    // Publish rotations on suit pivots. CasualPose moves these to the
    // civilian seams exactly once on both the pilot and observer clients.
    const auto suit=BindArm(i,ArmRig::Suit);
    arm=Joint(arm,rotate(elbow-shoulder,bend-shoulder),amount,suit.shoulder,Point(torso,suit.shoulder));
    sleeve=Joint(sleeve,rotate(palm-elbow,shoulder+length*axis-bend),amount,suit.elbow,Point(arm,suit.elbow));
}

struct Gesture {
    enum class Kind { Wrist, Panel, Stick };
    Kind kind=Kind::Wrist;
    V target{};
    int hand=0;
    float age=1.f;
    static constexpr float duration=.64f;
    bool Active()const{return age<duration;}
    void Advance(float dt){age=glm::clamp(age+dt,0.f,1.f);}
    void Wrist(){*this={Kind::Wrist,{},0,0};}
    void Panel(V point,V normal){*this={Kind::Panel,point+normal*.105f,0,0};}
    void Stick(int i){*this={Kind::Stick,{},i,0};}
    void Apply(Pose& pose,V pelvis,float scale,V anchor,glm::vec4 sticks={},ArmRig rig=ArmRig::Suit)const{
        if(!Active())return;
        const float lift=glm::smoothstep(0.f,.26f,age)*(1-glm::smoothstep(.35f,duration,age));
        const float tap=glm::smoothstep(.18f,.285f,age)*(1-glm::smoothstep(.32f,.44f,age));
        auto local=[&](V p){return Point(glm::inverse(pose[Body]),anchor+(p-pelvis-anchor)/scale);};
        if(kind==Kind::Stick){
            // The main displays are beyond arm's reach. Work the switch on
            // the moving grip, leaving the opposite hand on its own stick.
            const float s=hand?-1.f:1.f;
            const auto handle=PilotSeat::GripFrame(s,sticks);
            Reach(pose,hand,local(Point(handle,{s*.041f,.197f-.022f*tap,-.060f})),lift,rig);
            return;
        }
        if(kind==Kind::Panel){
            const auto goal=local(target);
            const int i=goal.x<0;
            const V shoulder(i?-.29f:.29f,1.48f,0);
            if(goal.z>.22f && glm::distance(shoulder,goal)<.622f){
                Reach(pose,i,goal-V(0,0,.038f*(1-tap)),lift);
                return;
            }
        }
        // Operate the sleeve display when the panel is above, behind or
        // beyond the wearer's reach. Keep both hands in front of the chest.
        Reach(pose,1,{.008f,1.292f,.404f},lift);
        Reach(pose,0,{-.041f,1.486f-.071f*tap,.35f},lift);
        pose[Head]=Around(pose[Head],{0,1.59f,0},{1,0,0},.19f*lift);
    }
};

inline void Brace(Pose& pose,float weight,float phase){
    if(weight<=0)return;
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        Reach(pose,i,{s*.285f,1.15f+.035f*s*std::sin(phase),.30f},weight);
    }
    pose[Head]=Around(pose[Head],{0,1.59f,0},{1,0,0},.06f*weight);
}

// Rebuild the children from their parents so a turning shoulder cannot
// separate from the sleeve, or a bent knee from the boot.
inline void Blend(Pose& pose,const Pose& start,float t,float step=0){
    if(t<=0 && step==0){pose=start;return;}
    // On exit the torso is already upright while the legs still walk
    // around the chair. Finish the stride before dropping the blend.
    if(t>=1 && step==0)return;
    auto blend=[&](int bone,int parent,V pivot){
        auto& to=pose[bone];
        const V joint=parent==bone?glm::mix(Point(start[bone],pivot),Point(to,pivot),t):
            Point(pose[parent],pivot);
        to=Joint(start[bone],to,t,pivot,joint);
    };
    blend(Body,Body,{0,.91f,0});
    blend(Head,Body,{0,1.59f,0});
    for(int i=0;i<2;++i){
        const float s=i?-1.f:1.f;
        const int arm=ArmX+2*i,leg=ThighX+2*i;
        blend(arm,Body,{s*.29f,1.48f,0});
        blend(arm+1,arm,{s*.34f,1.16f,0});
        const V hip(s*.145f,.91f,0),knee(s*.145f,.49f,0);
        const float lift=glm::max(0.f,s*step);
        blend(leg,Body,hip);
        pose[leg]=Around(pose[leg],hip,{1,0,0},-.45f*lift);
        blend(leg+1,leg,knee);
        pose[leg+1]=Around(pose[leg+1],knee,{1,0,0},.46f*lift);
        blend(BootX+i,leg+1,{s*.145f,.13f,0});
    }
}

// Work in the seat's frame on both entry and exit. Plant the feet in
// sequence, then bend the knees as the pelvis lowers onto the cushion.
inline void Settle(Pose& pose,const Pose& seated,V toSeat,float t,bool helm,ArmRig rig){
    const float begin=helm?.68f:.34f;
    if(t<=begin || t>=1)return;
    const float u=glm::smoothstep(begin,1.f,t);
    const float bow=4*u*(1-u)*(rig==ArmRig::Suit?.17f:.25f);
    const auto& torso=pose[Body];
    const V hipCentre=Point(torso,{0,.91f,0});
    const auto lean=Around(M(1),hipCentre,glm::normalize(V(torso[0])),bow);
    pose[Body]=lean*torso;
    pose[Head]=Around(lean*pose[Head],{0,1.59f,0},{1,0,0},-.6f*bow);
    for(int i=0;i<2;++i){
        const float side=i?-1.f:1.f;
        const int arm=ArmX+2*i,leg=ThighX+2*i;
        pose[arm]=lean*pose[arm];
        pose[arm+1]=lean*pose[arm+1];
        const float plant=glm::smoothstep(begin+.06f*i,helm?.86f+.055f*i:.66f+.09f*i,t);
        if(plant<=0)continue;
        const V hip(.145f*side,.91f,0),knee(.145f*side,.49f,0),ankle(.145f*side,.13f,0);
        const V root=Point(pose[leg],hip);
        auto& boot=pose[BootX+i];
        const V target=glm::mix(Point(boot,ankle),toSeat+Point(seated[BootX+i],ankle),plant);
        const V offset=target-root;
        const float reach=glm::length(offset);
        if(reach<.001f)continue;
        const V axis=offset/reach;
        const float d=glm::clamp(reach,.061f,.77999f);
        const float along=(.42f*.42f-.36f*.36f+d*d)/(2*d);
        V pole(seated[Body][2]);
        pole-=axis*glm::dot(pole,axis);
        if(glm::dot(pole,pole)<1.e-6f)continue;
        const V bend=root+axis*along+glm::normalize(pole)*std::sqrt(glm::max(0.f,.42f*.42f-along*along));
        const V end=root+axis*d;
        auto aim=[&](int bone,V pivot,V from,V to){
            const V old=glm::normalize(-V(pose[bone][1]));
            const auto desired=glm::mat4_cast(glm::quat(old,glm::normalize(to-from)))*pose[bone];
            pose[bone]=Joint(pose[bone],desired,plant,pivot,from);
        };
        aim(leg,hip,root,bend);
        aim(leg+1,knee,Point(pose[leg],knee),end);
        boot=Joint(boot,seated[BootX+i],plant,ankle,Point(pose[leg+1],ankle));
    }
}
} // namespace CabinMotion
