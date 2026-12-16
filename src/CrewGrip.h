#pragma once
#include "CrewLimbFit.h"
#include "PilotSeat.h"

namespace Appearance {
// All positions below are in the seated avatar's frame. The same sampled
// controls drive the rendered sticks, the pilot and other players' hands.
struct HelmGrip {
    using V=glm::vec3;
    using M=glm::mat4;
    using D=AstronautMesh::Digits;
    using Vertex=AstronautMesh::Vertex;
    static constexpr float palmY=.851f,sleeveY=1.07f;
    static bool Affects(const Vertex& v){
        return v.position.y<sleeveY && (v.joint==float(AstronautMesh::ForearmX) ||
                                        v.joint==float(AstronautMesh::ForearmNegX));
    }
    static V point(const M& m,V p){return V(m*glm::vec4(p,1));}

    // Precompute the curl in the handle frame once for each bind mesh.
    // A digit has the same identity on both sides of a bend and on its cap.
    struct Form {
        V palm;
        M hand;
        std::array<std::array<M,33>,4> fingers;
        std::array<M,33> thumb;
        Form(float side,bool woman){
            const float scale=woman?.89f:1.f;
            const V wrist(side*(woman?.245f:.249f),0,.075f);
            const V axis(-side*.383f,0,.924f),pad(side*.924f,0,.383f);
            auto centre=[&](float y,float x,float z){
                return wrist+V(0,y,0)+scale*(pad*x+axis*z);
            };
            palm=centre(palmY,.005f,.014f);
            const V inward=glm::normalize(V(-.69f*side,0,.724f));
            const V forward(inward.z*side,0,-inward.x*side);
            const auto basis=glm::mat3(inward,forward,V(0,1,0))*
                glm::transpose(glm::mat3(-glm::normalize(pad),V(0,-1,0),glm::normalize(axis)));
            hand=glm::translate(glm::translate(M(1),PilotSeat::PalmOffset(side))*M(basis),-palm);
            const auto bend=[&](const M& m,V pivot,float angle){
                return glm::translate(glm::rotate(glm::translate(m,pivot),-side*angle,axis),-pivot);
            };
            // Little through index. The shorter hand has a different reach
            // around the tapered grip. The second joint rolls the tips back.
            constexpr float curl[2][4]={{.775f,.905f,1.095f,1.120f},{.820f,.873f,1.025f,1.145f}};
            const auto face=PilotSeat::GripFace(side);
            const V target=PilotSeat::GripHeadOffset(side)+face*(PilotSeat::ThumbPad(side)-V(0,0,.011f));
            const V base=point(hand,centre(.882f,-.005f,.027f));
            const V reach=point(hand,centre(.802f,-.027f,.069f))-base;
            const glm::quat turn(glm::normalize(reach),glm::normalize(target-base));
            for(int k=0;k<=32;++k){
                const float t=k/32.f,depth=.088f*t;
                for(int d=0;d<4;++d){
                    const auto knuckle=bend(hand,{side*.238f,.809f,.09f},
                        curl[woman][d]*glm::smoothstep(0.f,.024f,depth));
                    const float joint=d==0?.774f:.771f;
                    fingers[d][k]=bend(knuckle,{side*.228f,joint,.086f},
                        (d==0?(woman?.85f:.90f):1.17f)*glm::smoothstep(.028f,.058f,depth));
                }
                const V arc=face*V(.0025f*side,.0045f,-.009f)*(4*t*(1-t));
                // Keep the heel against the palm and rotate the distal
                // thumb onto the pad without rolling the base inside out.
                const V heel=.002f*(1.f-glm::smoothstep(.06f,.35f,t))*inward;
                const V extra=glm::smoothstep(0.f,1.f,t)*(target-base-turn*reach)+arc-heel;
                const float twist=glm::mix(.54f,1.f,glm::smoothstep(0.f,.35f,t));
                const auto oppose=glm::slerp(glm::quat(1,0,0,0),turn,twist);
                thumb[k]=glm::translate(M(1),base+extra)*glm::mat4_cast(oppose)*glm::translate(M(1),-base)*hand;
            }
        }
    };
    struct Side {
        const Form* form=nullptr;
        M stick;
        std::array<M,33> wrist;
        float weight=0;
    };
    Side sides[2];
    // The thumb and palm have separate topology. Ease the lighting into
    // the broad palm at their junction as the thumb rolls over the stick.
    V Normal(const Vertex& v,D::Part digit,const M& pose)const{
        const V n=glm::mat3(pose)*v.normal;
        if(digit!=D::Thumb || v.position.y<=.85f)return n;
        const int i=int(v.joint)==AstronautMesh::ForearmNegX;
        const auto& arm=sides[i];
        if(arm.weight<=0)return n;
        const float sign=i?-1.f:1.f;
        const auto frame=glm::mat3(arm.stick);
        const V inner(-.69f*sign,0,.724f),back(-.724f*sign,0,-.69f);
        const V delta=glm::transpose(frame)*(point(pose,v.position)-point(arm.stick,PilotSeat::PalmOffset(sign)));
        const V radial=inner*glm::dot(delta,inner)+V(0,.36f*delta.y,0)+.008f*back;
        const float blend=.88f*arm.weight*glm::smoothstep(.85f,.895f,v.position.y);
        return glm::normalize(glm::mix(n,frame*glm::normalize(radial),blend));
    }
    HelmGrip(const SuitPhysics::Pose& bones,bool woman,glm::vec4 sticks,V crew){
        static const Form forms[2][2]={{{1,false},{-1,false}},{{1,true},{-1,true}}};
        for(int i=0;i<2;++i){
            const float sign=i?-1.f:1.f;
            const auto& form=forms[woman][i];
            const auto& arm=bones[AstronautMesh::ForearmX+2*i];
            auto& side=sides[i];
            side.form=&form;
            side.stick=glm::translate(M(1),-crew)*PilotSeat::GripFrame(sign,sticks);
            const M hand=side.stick*form.hand;
            // Let a switch gesture release only its own hand. Absorb the
            // small chord error between interpolated multiplayer snapshots.
            const float gap=glm::distance(point(arm,form.palm),point(hand,form.palm));
            side.weight=1.f-glm::smoothstep(.012f,.057f,gap);
            if(side.weight<=0)continue;
            const auto a=glm::normalize(glm::quat_cast(hand)),b=glm::normalize(glm::quat_cast(arm));
            for(int k=0;k<=32;++k){
                const float f=k/32.f,y=glm::mix(palmY,sleeveY,f),t=glm::smoothstep(0.f,1.f,f);
                const V pivot(sign*(woman?.245f:.249f),y,.053f-.35f*(y-.913f));
                const auto p=glm::mix(point(hand,pivot),point(arm,pivot),t);
                side.wrist[k]=glm::translate(glm::translate(M(1),p)*glm::mat4_cast(glm::slerp(a,b,t)),-pivot);
            }
        }
    }
    M Apply(const Vertex& v,D::Part digit,const M& relaxed)const{
        if(!Affects(v))return relaxed;
        const auto& side=sides[int(v.joint)==AstronautMesh::ForearmNegX];
        if(side.weight<=0)return relaxed;
        M pose;
        const float y=v.position.y;
        if(digit==D::Thumb)pose=side.stick*SampleBand(side.form->thumb,(.882f-y)/.08f);
        else if(digit!=D::Palm)pose=side.stick*SampleBand(side.form->fingers[digit-D::Little],(.813f-y)/.088f);
        else pose=SampleBand(side.wrist,(y-palmY)/(sleeveY-palmY));
        if(side.weight>=1.f)return pose;
        // Release about the palm. Blending matrix columns directly can
        // flatten the wrist when the pilot reaches for a switch.
        const auto a=glm::normalize(glm::quat_cast(relaxed)),b=glm::normalize(glm::quat_cast(pose));
        const auto pivot=side.form->palm;
        const auto p=glm::mix(point(relaxed,pivot),point(pose,pivot),side.weight);
        return glm::translate(glm::translate(M(1),p)*glm::mat4_cast(glm::slerp(a,b,side.weight)),-pivot);
    }
};
}
