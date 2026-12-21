#pragma once
#include "LuxuryLayout.h"
#include "CabinMotion.h"
#include "CrewCuddle.h"
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

// A rest or a serving belongs to one occupant. The ship keeps flying and
// the shared world clock is untouched while their suit stays in the berth.
struct LuxuryAmenities {
    static constexpr int bed=LuxuryMesh::ServingCount;
    static_assert(bed<=15); // The network serving code reserves four bits, including zero.
    int active=-1;
    float age=0;
    int sleepSlot=1;
    using Rig=CabinMotion::ArmRig;
    Rig rig=Rig::Suit;
    CrewCuddle::Partner partner{};
    enum class Bed { Yacht, Grand, Suite, Medical, Residence };
    bool Sleeping()const{return active==bed;}
    bool Busy()const{return active>=0;}
    bool Drink()const{return active==LuxuryMesh::Flute || active==LuxuryMesh::Tea || active==LuxuryMesh::Water ||
        (active>=LuxuryMesh::Orange && active<=LuxuryMesh::Lime);}
    float Duration()const{return Drink()?2.6f:1.85f;}
    static glm::vec3 Target(int item,float deck,float z=LuxuryMesh::berthZ){
        using namespace LuxuryMesh;
        if(item==Tea)return decanter;
        if(item==Praline || item==TrayMacaron)return confections;
        if(item==Water)return flask;
        if(item==Ration)return provisions;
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
    static float BackClearance(float scale,Rig rig){
        // A dressed hip is 14 cm deep. Only a pressure suit has the pack.
        return (rig==Rig::Suit?.43f:.14f)*scale;
    }
    static glm::vec3 Berth(float deck,float scale=1.f,int slot=1,Rig rig=Rig::Suit){
        // Scale about the pillow, keeping each helmet above its own cushion.
        return {LuxuryMesh::berthX-.76f+.845f*scale,deck+.70f+BackClearance(scale,rig),LuxuryMesh::BerthLane(slot)};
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
    // Contact point on the lip of a vessel or exposed edge of a snack.
    // The grip is measured from the palm; the cup is held by its handle.
    struct Grip {float height,reach,offset,tilt;};
    static constexpr Grip grips[]={
        {.152f,.024f,.004f,.59f}, {.011f,.020f,.021f,0}, {.005f,.026f,.027f,0},
        {.008f,.023f,.025f,0}, {.068f,.027f,.034f,.75f}, {.068f,.027f,.034f,.75f},
        {.068f,.027f,.034f,.75f}, {.096f,.022f,.004f,0}, {.042f,.049f,.065f,.44f},
        {.021f,.014f,.031f,0}, {.005f,.026f,.027f,0}, {.124f,.031f,.055f,.74f},
        {.102f,.016f,.045f,0}
    };
    static_assert(std::size(grips)==bed);
    static glm::vec3 HandPoint(int item,bool casual,bool woman){
        const float radius=grips[item].offset;
        return casual?glm::vec3((woman?-.245f:-.249f)+.023f+radius,.811f,.092f):
                      glm::vec3(-.302f+radius,.823f,.018f);
    }
    static glm::mat4 InHand(const SuitPhysics::Pose& pose,unsigned code,bool casual,bool woman){
        const int item=int(code&15)-1;
        const float tilt=-grips[item].tilt*float(code>>4)/15.f;
        auto basis=pose[AstronautMesh::Body];
        basis[3]=pose[AstronautMesh::ForearmNegX]*glm::vec4(HandPoint(item,casual,woman),1);
        basis=glm::rotate(basis,tilt,glm::vec3(1,0,0));
        if(item==LuxuryMesh::Tea)basis=glm::rotate(basis,glm::pi<float>(),glm::vec3(0,1,0));
        return basis;
    }
    void RaiseHand(SuitPhysics::Pose& pose,AstronautMesh::Style style,const Appearance::Look& look)const{
        using namespace AstronautMesh;
        using glm::vec3;
        using glm::vec4;
        if(unsigned(active)>=bed)return;
        const bool casual=unsigned(style)<2 && look[Appearance::Mode];
        const bool woman=style==Style::Woman;
        const float lift=Lift(),scale=Scale(style,look);
        const auto body=pose[AstronautMesh::Body];
        const auto& grip=grips[active];
        const vec3 shoulder=casual?vec3(woman?-.157f:-.176f,1.454f,-.019f):vec3(-.29f,1.48f,0);
        const vec3 elbow=casual?vec3(woman?-.209f:-.222f,1.17f,-.034f):vec3(-.34f,1.16f,0);
        const vec3 palm=HandPoint(active,casual,woman);
        // Work in torso coordinates after the final head pose, including
        // in free fall. A pressurised helmet keeps its visor clearance.
        const float lipY=1.6836f+.0042f*look.Unit(Appearance::MouthHeight);
        const auto head=glm::inverse(body)*pose[Head];
        vec3 mouth=head*vec4(casual?CasualHeadPoint({0,lipY,.108f}):vec3(0,1.72f,.222f),1);
        mouth.z=std::max(mouth.z,casual?.104f:.218f);
        const float tilt=-grip.tilt*float(Serving()>>4)/15.f;
        const vec3 lip=glm::angleAxis(tilt,vec3(1,0,0))*vec3(0,grip.height,-grip.reach);
        const float t=age/Duration();
        const float approach=glm::smoothstep(.25f,.43f,t)*(1.f-glm::smoothstep(.61f,.80f,t));
        const auto goal=glm::mix(vec3(-.15f,1.41f,.395f),mouth-lip,approach);
        // Solve the two fixed-length segments with the elbow down and out.
        const float a=glm::length(elbow-shoulder),b=glm::length(palm-elbow);
        const auto axis=glm::normalize(goal-shoulder);
        const float d=glm::clamp(glm::length(goal-shoulder),std::abs(a-b)+.001f,a+b-.001f);
        const float along=(a*a-b*b+d*d)/(2*d);
        const vec3 pole(-.74f,-1.f,.28f);
        const auto bend=glm::normalize(pole-axis*glm::dot(axis,pole));
        const auto joint=shoulder+axis*along+bend*std::sqrt(std::max(0.f,a*a-along*along));
        const auto raised=glm::quat(glm::normalize(elbow-shoulder),glm::normalize(joint-shoulder));
        const auto palmFrame=[](vec3 direction){
            const auto y=glm::normalize(direction);
            const auto z=glm::normalize(glm::cross(vec3(1,0,0),y));
            return glm::mat3(glm::cross(y,z),y,z);
        };
        const auto bent=glm::quat_cast(palmFrame(shoulder+d*axis-joint)*glm::transpose(palmFrame(palm-elbow)));
        // Replicate the ordinary suit pivots. CasualPose repositions these
        // rotations on the visible sleeve without changing the joint angles.
        auto blend=[&](int bone,vec3 pivot,const glm::mat4& parent,glm::quat target){
            const auto desired=glm::quat_cast(glm::mat3(body)/scale)*target;
            const auto angle=glm::slerp(glm::quat_cast(glm::mat3(pose[bone])/scale),desired,lift);
            glm::mat4 m=glm::mat4(glm::mat3_cast(angle)*scale);
            m[3]=parent*vec4(pivot,1)-m*vec4(pivot,0);
            pose[bone]=m;
        };
        blend(ArmNegX,{-.29f,1.48f,0},body,raised);
        blend(ForearmNegX,{-.34f,1.16f,0},pose[ArmNegX],bent);
    }
    SuitPhysics::Pose RestPose(float scale=1.f,Bed surface=Bed::Yacht)const{
        using namespace AstronautMesh;
        using glm::mat4;
        using glm::vec3;
        constexpr vec3 x(1,0,0),y(0,1,0),z(0,0,1);
        const auto pivot=[](mat4 m,vec3 at,float angle,vec3 axis){
            return glm::translate(glm::rotate(glm::translate(m,at),angle,axis),-at);
        };
        // Bind +Y points toward the headboard, +Z toward the ceiling.
        const auto root=glm::translate(mat4(glm::mat3(-z,-x,y)),vec3(0,-.91f,0));
        const float lane=surface==Bed::Residence?float(2*sleepSlot-1):float(sleepSlot-1);
        const float breathing=.005f*std::sin(1.5707963f*age+lane*2.f);
        // Raise a civilian's shoulders just enough for the nape to meet
        // the cushion. A pressure pack already props the whole torso up.
        const bool casual=rig!=Rig::Suit;
        const float pillow=surface==Bed::Grand?.245f:surface==Bed::Suite || surface==Bed::Residence?.116f:
                           surface==Bed::Medical?.091f:.205f;
        const float incline=(casual?pillow:.49f*(1-scale)-.008f)+breathing;
        SuitPhysics::Pose bones;
        bones[Body]=pivot(root,{0,.91f,0},incline,x);
        constexpr vec3 neck(0,1.59f,0);
        bones[Head]=pivot(pivot(bones[Body],neck,casual?.055f:-.115f,x),neck,.16f*lane,y);
        for(int i=0;i<2;++i){
            const float side=i?-1.f:1.f;
            const float bias=lane*side;
            if(casual){
                // The narrower sleeves meet over the abdomen. Publish the
                // usual suit pivots so CasualPose can fit either outfit.
                bones[ArmX+2*i]=bones[ForearmX+2*i]=bones[Body];
                CabinMotion::Reach(bones,i,{side*.103f,1.12f+.022f*side,.166f},1.f,rig);
            }else{
                // Keep sleeve displays and elbows in their own lane.
                const auto shoulders=glm::translate(bones[Body],vec3(-.033f*side,0,.066f));
                const auto arm=pivot(shoulders,{.29f*side,1.48f,0},-.31f-.028f*bias,x);
                bones[ArmX+2*i]=arm;
                const vec3 elbow(.34f*side,1.16f,0);
                const auto along=glm::normalize(vec3(.165f*side,.167f+.025f*bias,-.151f));
                const auto across=glm::normalize(glm::cross(side*z,along));
                mat4 sleeve=bones[Body]*mat4(glm::mat3(glm::cross(along,across),along,across));
                sleeve[3]=arm*glm::vec4(elbow,1);
                bones[ForearmX+2*i]=glm::translate(sleeve,-elbow);
            }

            // Vary knee flexion without lifting the heels off the runner.
            // Hip-to-ankle drop = thigh and shin lengths projected down.
            const float thighAngle=casual?-.108f+.027f*side:.19f+.028f*bias;
            const float drop=casual?(surface==Bed::Residence?0.f:
                surface==Bed::Yacht || surface==Bed::Grand?.020f:.048f):.236f;
            const float shinAngle=std::asin((drop-.42f*std::sin(thighAngle))/.36f);
            const auto thigh=pivot(root,{.145f*side,.91f,0},thighAngle,x);
            const auto shin=pivot(thigh,{.145f*side,.49f,0},shinAngle-thighAngle,x);
            bones[ThighX+2*i]=thigh;
            bones[ShinX+2*i]=shin;
            const vec3 ankle(.145f*side,.13f,0);
            const auto foot=pivot(shin,ankle,(casual?.014f:.155f)-shinAngle,x);
            bones[BootX+i]=pivot(foot,ankle,side*(.19f+.032f*bias),y);
        }
        if(partner.weight>0)CrewCuddle::Apply(bones,rig,scale,partner,age);
        return bones;
    }
    glm::vec3 RestEye(float scale,Bed surface)const{
        if(rig==Rig::Suit){
            const glm::vec3 eye(-.78f,.15f,0);
            if(partner.weight<=0)return eye*scale;
            // Follow the same point inside the visor as the head turns.
            auto single=*this;
            single.partner={};
            const auto head=single.RestPose(scale,surface)[AstronautMesh::Head];
            const auto local=glm::transpose(glm::mat3(head))*(eye-glm::vec3(head[3]));
            return CabinMotion::Point(RestPose(scale,surface)[AstronautMesh::Head],local)*scale;
        }
        const auto eyes=AstronautMesh::CasualHeadPoint({0,1.744f,.103f});
        return CabinMotion::Point(RestPose(scale,surface)[AstronautMesh::Head],eyes)*scale;
    }
};
