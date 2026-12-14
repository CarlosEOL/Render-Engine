#pragma once
#include "LuxuryLayout.h"
#include "SuitPhysics.h"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <cstdint>

// A rest or a serving belongs to one occupant. The ship keeps flying and
// the shared world clock is untouched while their suit stays in the berth.
struct LuxuryAmenities {
    static constexpr int bed=LuxuryMesh::DippedBerry+1;
    int active=-1;
    float age=0;
    int sleepSlot=1;
    bool Sleeping()const{return active==bed;}
    bool Busy()const{return active>=0;}
    bool Drink()const{return active==LuxuryMesh::Flute || (active>=LuxuryMesh::Orange && active<=LuxuryMesh::Lime);}
    float Duration()const{return Drink()?2.6f:1.85f;}
    static glm::vec3 Target(int item,float deck,float z=LuxuryMesh::berthZ){
        using namespace LuxuryMesh;
        const auto point=item==bed?glm::vec3(berthX+.66f,.75f,glm::clamp(z,BerthLane(0),BerthLane(berthSpots-1))):
            item==Flute?champagne:item<=Chocolate?snacks:item<=Lime?soda:fountain;
        return point+glm::vec3(0,deck,0);
    }
    static bool Reach(int item,glm::vec3 pelvis,float deck){
        // Approach the berth from the aisle, not through the partition
        // separating the pillows from the port lounge.
        if(item==bed && pelvis.z>LuxuryMesh::berthZ+LuxuryMesh::berthHalfWidth)return false;
        return glm::distance(pelvis,Target(item,deck,pelvis.z))<1.72f;
    }
    static glm::vec3 Berth(float deck,float scale=1.f,int slot=1){
        // Scale about the pillow, keeping each helmet above its own cushion.
        // The back of the pressure pack sits 42 cm behind the pelvis plane.
        return {LuxuryMesh::berthX-.76f+.845f*scale,deck+.70f+.416f*scale,LuxuryMesh::BerthLane(slot)};
    }
    bool Advance(float dt,bool canUse,glm::vec2 input){
        if(!Busy())return false;
        age+=dt;
        if(!canUse || (Sleeping()?glm::dot(input,input)>0:age>=Duration()))*this={};
        if(Sleeping())age=std::fmod(age,4.f);
        return Sleeping();
    }
    float Lift()const{
        const float t=age/Duration();
        return glm::smoothstep(0.f,.38f,t)*(1.f-glm::smoothstep(.66f,1.f,t));
    }
    // In the walking luxury-cabin pose there is no ordinary held item.
    // Use its animation byte for the serving (low bits) and tilt (high).
    std::uint8_t Serving()const{
        if(!Busy() || Sleeping() || Lift()<.04f)return 0;
        const float t=age/Duration();
        const float tip=Drink()?glm::smoothstep(.32f,.53f,t)*(1-glm::smoothstep(.57f,.74f,t)):0.f;
        return std::uint8_t((int(tip*15+.5f)<<4)|(active+1));
    }
    static glm::mat4 InHand(const SuitPhysics::Pose& pose,unsigned code){
        auto basis=pose[AstronautMesh::Body];
        basis[3]=pose[AstronautMesh::ForearmNegX]*glm::vec4(-.281f,.843f,.018f,1);
        return glm::rotate(basis,-.80f*float(code>>4)/15.f,glm::vec3(1,0,0));
    }
    void RaiseHand(SuitPhysics::Pose& pose)const{
        using namespace AstronautMesh;
        using glm::vec3;
        const float lift=Lift();
        const vec3 shoulder(-.29f,1.48f,0),elbow(-.34f,1.16f,0),palm(-.355f,.85f,.016f);
        const auto body=pose[Body];
        const auto raised=glm::angleAxis(Drink()?-1.49f:-1.61f,vec3(1,0,0));
        const vec3 joint=shoulder+raised*(elbow-shoulder);
        const vec3 goal(-.125f,Drink()?1.61f:1.67f,Drink()?.37f:.31f);
        const auto bent=glm::quat(glm::normalize(palm-elbow),glm::normalize(goal-joint));
        // Rotate at the actual seams, retaining the walking swing at both
        // ends and keeping the drink attached to the palm during the sip.
        auto blend=[&](int bone,vec3 pivot,const glm::mat4& parent,glm::quat target){
            const auto desired=glm::quat_cast(glm::mat3(body))*target;
            const auto angle=glm::slerp(glm::quat_cast(glm::mat3(pose[bone])),desired,lift);
            auto m=glm::mat4_cast(angle);
            m[3]=parent*glm::vec4(pivot,1)-m*glm::vec4(pivot,0);
            pose[bone]=m;
        };
        blend(ArmNegX,shoulder,body,raised);
        blend(ForearmNegX,elbow,pose[ArmNegX],bent);
    }
    SuitPhysics::Pose RestPose(float scale=1.f)const{
        using namespace AstronautMesh;
        using glm::mat4;
        using glm::vec3;
        constexpr vec3 x(1,0,0),y(0,1,0),z(0,0,1);
        const auto pivot=[](mat4 m,vec3 at,float angle,vec3 axis){
            return glm::translate(glm::rotate(glm::translate(m,at),angle,axis),-at);
        };
        // Bind +Y points toward the headboard, +Z toward the ceiling.
        const auto root=glm::translate(mat4(glm::mat3(-z,-x,y)),vec3(0,-.91f,0));
        const float lane=float(sleepSlot-1);
        const float breathing=.005f*std::sin(1.5707963f*age+lane*2.f);
        // Smaller suits need more incline to reach the full-size pillow.
        const float incline=.49f*(1-scale)-.008f+breathing;
        SuitPhysics::Pose bones;
        bones[Body]=pivot(root,{0,.91f,0},incline,x);
        constexpr vec3 neck(0,1.59f,0);
        bones[Head]=pivot(pivot(bones[Body],neck,-.115f,x),neck,.16f*lane,y);
        for(int i=0;i<2;++i){
            const float side=i?-1.f:1.f;
            const float bias=lane*side;
            // Roll the shoulders forward and fold the forearms over the
            // torso. The sleeve displays and elbows stay in this lane.
            const auto shoulders=glm::translate(bones[Body],vec3(-.033f*side,0,.066f));
            const auto arm=pivot(shoulders,{.29f*side,1.48f,0},-.31f-.028f*bias,x);
            bones[ArmX+2*i]=arm;
            const vec3 elbow(.34f*side,1.16f,0);
            const auto along=glm::normalize(vec3(.165f*side,.167f+.025f*bias,-.151f));
            const auto across=glm::normalize(glm::cross(side*z,along));
            mat4 sleeve=bones[Body]*mat4(glm::mat3(glm::cross(along,across),along,across));
            sleeve[3]=arm*glm::vec4(elbow,1);
            bones[ForearmX+2*i]=glm::translate(sleeve,-elbow);

            // Vary knee flexion without lifting the heels off the runner.
            // Hip-to-ankle drop = thigh and shin lengths projected down.
            const float thighAngle=.19f+.028f*bias;
            const float shinAngle=std::asin((.236f-.42f*std::sin(thighAngle))/.36f);
            const auto thigh=pivot(root,{.145f*side,.91f,0},thighAngle,x);
            const auto shin=pivot(thigh,{.145f*side,.49f,0},shinAngle-thighAngle,x);
            bones[ThighX+2*i]=thigh;
            bones[ShinX+2*i]=shin;
            const vec3 ankle(.145f*side,.13f,0);
            const auto foot=pivot(shin,ankle,.155f-shinAngle,x);
            bones[BootX+i]=pivot(foot,ankle,side*(.19f+.032f*bias),y);
        }
        return bones;
    }
};
