#include "SuitRagdoll.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace AstronautMesh;
using V=glm::vec3;
using Pose=SuitPhysics::Pose;
void Require(bool value,const char* message){
    if(!value)throw std::runtime_error(message);
}
V At(const Pose& pose,int joint,V point){
    return V(pose[joint]*glm::vec4(point,1));
}
void CheckJoints(const Pose& pose){
    for(auto& bone:pose){
        const auto basis=glm::mat3(bone);
        Require(std::abs(glm::determinant(basis)-1)<.001f,"Ragdoll bone scaled or inverted");
        Require(glm::length(V(bone[3]))<3,"Ragdoll joint escaped the suit");
    }
    const auto seam=[&](int a,int b,V p){
        Require(glm::distance(At(pose,a,p),At(pose,b,p))<.0001f,"Ragdoll joint detached");
    };
    seam(Body,Head,{0,1.59f,0});
    for(int i=0;i<2;++i){
        float s=i?-1.f:1.f;
        seam(Body,ArmX+2*i,{s*.29f,1.48f,0});
        seam(ArmX+2*i,ForearmX+2*i,{s*.34f,1.16f,0});
        seam(Body,ThighX+2*i,{s*.145f,.91f,0});
        seam(ThighX+2*i,ShinX+2*i,{s*.145f,.49f,0});
        seam(ShinX+2*i,BootX+i,{s*.145f,.13f,0});
    }
}
float Collapse(float gravity,float slope,float datum,int hz){
    glm::vec2 position{};
    auto floor=[&](glm::vec2 p){return datum+(p.y+position.y)*slope;};
    SuitPhysics standing;
    standing.Advance(0,{},{0,1},false,gravity,0,floor);
    const auto before=standing.Bones(0,0,0,0);
    SuitRagdoll suit;
    suit.Begin(before,standing.Height(),{});
    float height=0;
    bool bent=false;
    for(int i=0;i<5*hz;++i){
        position+=suit.Advance(1.f/hz,gravity,floor);
        const auto pose=suit.Bones();
        CheckJoints(pose);
        bent|=glm::dot(V(pose[ThighX][1]),V(pose[ShinX][1]))<.7f;
        if(i==hz/4-1)height=suit.Height()-datum;
    }
    const auto head=At(suit.Bones(),Head,{0,1.755f,0});
    const auto clearance=suit.Height()+head.y-floor({head.x,head.z});
    Require(bent && !suit.Airborne(),"Ragdoll did not fold at the knees and land");
    Require(suit.Height()-floor({})<.48f && clearance>.17f && clearance<.52f,
            "Ragdoll did not settle against the terrain");
    Require(glm::length(suit.Velocity())<.12f,"Ragdoll continued bouncing at rest");
    return height;
}
}

void CheckSuitRagdoll(){
    {
        const auto flat=[](glm::vec2){return 0.f;};
        SuitPhysics gait;
        gait.Advance(0,{},{0,1},false,9.81f,0,flat);
        const auto pose=gait.Bones(0,0,0,0);
        SuitRagdoll falling;
        falling.Begin(pose,6.f,{},false);
        bool hit=false;
        for(int tick=0;tick<240;++tick){
            falling.Advance(1.f/60,9.81f,flat);
            hit|=falling.Impact().Hard();
            if(tick>180)Require(!falling.Impact().Hard(),"Resting ragdoll took repeated damage");
        }
        Require(hit,"Ragdoll missed a hard landing");
        falling.Begin(pose,2.f,{9,0,0},false);
        const auto slide=falling.Advance(.02f,0,flat);
        Require(!falling.Impact().Hard(),"Free drift injured a ragdoll");
        falling.ConstrainMotion(slide,{});
        Require(falling.Impact().Hard(),"Ragdoll missed a wall impact");
        falling.Advance(0,0,flat);
        Require(!falling.Impact().Hard(),"Ragdoll retained a stale hit");
        falling.Begin(pose,2.f,{0,7,0},false);
        falling.Advance(.02f,0,flat);
        falling.ConstrainHeight(2.f);
        Require(falling.Impact().Hard(),"Ragdoll missed a ceiling impact");
    }
    const float earth=Collapse(9.81f,0,0,60);
    const float moon=Collapse(1.62f,0,0,60);
    Require(moon>earth+.07f,"Fall ignored local gravity");
    Require(std::abs(Collapse(9.81f,0,5500.f,120)-earth)<.02f,"Fall depended on datum or frame rate");
    Collapse(9.81f,.2f,0,30);
    for(bool shoulder:{false,true}){
        const auto pose=SuitRagdoll::Carried(shoulder);
        const auto offset=SuitRagdoll::CarryOffset(shoulder);
        CheckJoints(pose);
        Require(shoulder?pose[Body][1].x<-.9f:pose[Body][1].y>.9f,"Unexpected carry orientation");
        const V helmet=offset+At(pose,Head,{0,1.755f,0});
        Require(glm::distance(helmet,V(0,.845f,0))>.4f,"Passenger helmet intersects carrier");
        if(shoulder){
            for(int i=0;i<2;++i){
                const float side=i?-1.f:1.f;
                const int arm=ArmX+2*i;
                const V shoulderPos=offset+At(pose,arm,{.29f*side,1.48f,0});
                const V elbow=offset+At(pose,arm,{.34f*side,1.16f,0});
                const V hand=offset+At(pose,arm+1,{.355f*side,.85f,.016f});
                Require(glm::dot(glm::normalize(elbow-shoulderPos),glm::normalize(hand-elbow))>.97f &&
                        hand.y<shoulderPos.y-.5f,"Passenger sleeve folded back at the elbow");
                Require(glm::distance(shoulderPos,V(0,.845f,0))>.34f &&
                        glm::distance(elbow,V(-.29f,.57f,0))>.21f,"Sleeve intersects carrier");
            }
        }
        SuitRagdoll drop;
        auto flat=[](glm::vec2){return 0.f;};
        drop.Begin(pose,.88f+offset.y,{2,0,0},false);
        Require(glm::length(drop.Velocity()-V(2,0,0))<.001f,"Drop lost carrier velocity");
        const auto move=drop.Advance(.1f,9.81f,flat);
        Require(drop.Airborne() && std::abs(move.x-.2f)<.01f && std::abs(move.y)<.01f,
                "A released passenger did not retain momentum");
        drop.ConstrainMotion(move,{});
        Require(drop.Velocity().x<.02f,"Ragdoll still moving into a wall");
        for(int i=0;i<180;++i)drop.Advance(1.f/60,9.81f,flat);
        CheckJoints(drop.Bones());
        Require(!drop.Airborne() && drop.Height()<.55f,"Passenger stayed suspended");
    }
    std::cout<<"Suit ragdoll: articulated falls, gravity, terrain, carry poses and releases passed\n";
}
