#pragma once
#include "VehicleBuilder.h"
#include "MammalRig.h"
#include "Wildlife.h"

namespace HybridMesh {
using Fleet::V;

// The close mesh has independently moving sections in bind coordinates.
// The distant mesh can stay a single draw, even on a moving carrier.
enum Joint { Body, Skull, Brush, Arm, OtherArm, Leg, OtherLeg, Wing, OtherWing, JointCount };
inline auto Pose(unsigned species,bool adult,float gait,float seconds){
    std::array<glm::mat4,JointCount> pose;
    const bool wild=species>=Mammal::Count;
    const bool bird=species>=unsigned(Mammal::Count)+unsigned(Wildlife::KindCount);
    const float neck=wild?(adult?.222f:.169f):(adult?.226f:.159f);
    const float hip=wild?(adult?.093f:.051f):(adult?.111f:.066f);
    const float beat=seconds*(adult?2.7f:3.8f)+species*1.7f;
    const float step=gait>0?std::sin(gait):0,pass=gait>0?std::cos(gait):0;
    const V x(1,0,0),y(0,1,0),z(0,0,1);
    const auto turn=[](glm::mat4 m,V pivot,float a,V axis){
        return glm::translate(glm::rotate(glm::translate(m,pivot),a,axis),-pivot);
    };
    // Let the helmet lag a turning shoulder. Keep the planted foot at
    // ground level while the capsule sways over it and the other swings.
    pose[Body]=turn(glm::mat4(1),{0,hip,0},.025f*step+.014f*std::sin(beat),x);
    pose[Body][3]+=glm::vec4(-.006f*pass,.0017f*std::sin(beat)+.004f*step*step,0,0);
    pose[Body]=turn(pose[Body],{0,hip,0},.064f*step,y);
    const V collar(0,neck,0);
    pose[Skull]=turn(turn(pose[Body],collar,.12f*std::sin(beat*.37f)-.045f*step,y),
                     collar,.048f*std::sin(beat*.65f)-.024f*pass,x);
    pose[Brush]=turn(pose[Body],{0,hip,-.056f},.21f*std::sin(beat*1.46f)+.18f*step,y);
    for(int side=0;side<2;++side){
        const float s=side?1.f:-1.f;
        const V shoulder(s*(wild?.059f:.071f),neck-(wild?.035f:.026f),0);
        pose[Arm+side]=turn(pose[Body],shoulder,s*step*(adult?.44f:.25f)+.029f*std::sin(beat+.7f),x);
        const float lift=std::max(0.f,s*pass);
        const float reach=adult?.02f:.012f;
        pose[Leg+side]=glm::translate(glm::mat4(1),V(-.002f*pass,lift*reach,s*step*reach));
        pose[Wing+side]=turn(pose[Body],shoulder,s*((bird?.10f:.055f)*std::sin(beat*1.85f)+
                               (bird?.32f:.085f)*pass),z);
    }
    return pose;
}

// Layer the iris, limbal ring, corneal reflection and dark lid on
// a single curved almond surface. A thin lid avoids the old protruding
// eyeballs and keeps the pupil facing forwards on a sloping muzzle.
inline void Eye(Fleet::Builder& mesh,V center,V facing,float radius,V iris,V surround){
    const auto frame=Fleet::Builder::axes(facing);
    const int steps=mesh.detail?15:6;
    const int sides=mesh.detail?24:12;
    mesh.sweep<15>(sides,steps,true,[&](auto& row,V direction){
        for(int i=0;i<=steps;++i){
            const float t=float(i)/steps;
            const float theta=t*3.14159265f;
            const V d=direction*(i==steps?0.f:std::sin(theta));
            const float z=-std::cos(theta),height=.924f-.247f*d.x*d.x;
            const V p(d.x*1.15f,d.y*height,.387f*z);
            const V n=glm::normalize(V(d.x*.87f,d.y/height,z/.387f));
            const float r=glm::length(d);
            const float fibers=.93f+.07f*std::sin(29.f*direction.x+34.f*direction.y);
            const float shade=glm::clamp(.51f-.64f*d.y,.12f,.94f);
            const V dark(.007f,.008f,.011f);
            V dye=glm::mix(dark,iris*fibers,glm::smoothstep(.44f,.60f,r));
            dye=glm::mix(dye,dark,glm::smoothstep(.63f,.78f,r));
            dye=glm::mix(dye,surround,glm::smoothstep(.80f,1.f,r)*.78f);
            if(z<0)dye=surround*.55f;
            row[i]={center+radius*(frame*p),frame*n,dye*shade,0,float(Fleet::Glass)};
        }
    });
    if(mesh.detail){
        Fleet::Builder glint{mesh.vertices,false};
        for(int i=0;i<2;++i){
            const V pos=i?V(.31f,-.24f,.346f):V(-.26f,.257f,.346f);
            glint.oval(center+radius*(frame*pos),radius*V(i?.046f:.108f),V(i?.35f:.82f),Fleet::Light);
        }
    }
}

// A continuous profile for flexible suit sleeves and gaiters. The
// turned-under ends meet the next piece even as the ankle swings.
inline void Sleeve(Fleet::Builder& mesh,V a,V b,float ra,float rb,V tint){
    if(!mesh.detail){
        mesh.cone(a,b,ra,rb,tint,Fleet::Fabric);
        return;
    }
    const auto axes=Fleet::Builder::axes(b-a);
    const float len=glm::length(b-a);
    mesh.sweep<8>(14,8,true,[&](auto& row,V direction){
        constexpr float scale[]={0,.86f,1.f,.96f,1.05f,.975f,1.f,.84f,0};
        const V radial=axes*direction;
        for(int i=0;i<=8;++i){
            const float t=(i-1)/6.f;
            const V n=glm::normalize(radial*(i==0||i==8?0.f:1.f)+axes[2]*
                (i<=1?-.7f:i>=7?.7f:(ra-rb)/len));
            row[i]={glm::mix(a,b,t)+radial*glm::mix(ra,rb,t)*scale[i],
                    n,tint*(i==3||i==5?.77f:.98f),0,float(Fleet::Fabric)};
        }
    });
}
}
