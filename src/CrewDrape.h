#pragma once
#include "CrewLimbFit.h"

namespace Appearance {
// Both thigh sockets are already in a network pose. Recover their axis in
// chest space so the lower torso follows the stride without a new bone.
struct Pelvis {
    glm::quat turn{1,0,0,0};
    explicit Pelvis(const SuitPhysics::Pose& pose,bool civilian){
        using namespace AstronautMesh;
        const glm::vec4 hip(civilian?.091f:.145f,.91f,civilian?-.012f:0.f,1);
        const glm::vec3 across=glm::vec3(pose[ThighX]*hip-pose[ThighNegX]*glm::vec4(-hip.x,hip.y,hip.z,1));
        const glm::vec3 local=glm::transpose(glm::mat3(pose[AstronautMesh::Body]))*across;
        // Test socket spacing independently of facing. A sudden turn while
        // aiming can rotate the chest well before the feet catch up.
        const float span2=glm::dot(local,local);
        if(span2>.0144f && span2<.14f){
            const glm::vec3 right(1,0,0),axis=glm::normalize(local);
            const float reach=glm::smoothstep(-1.f,.75f,axis.x);
            turn=glm::quat(right,glm::normalize(glm::mix(right,axis,reach)));
        }
    }
    glm::mat4 Apply(const glm::mat4& chest,float y=.91f)const{
        if(y>=1.18f)return chest;
        const glm::vec3 pivot(0,.91f,0);
        const float w=glm::smoothstep(.98f,1.18f,y);
        const auto q=glm::normalize(turn*(1.f-w)+glm::quat(1,0,0,0)*w);
        return glm::translate(glm::translate(chest,pivot)*glm::mat4_cast(q),-pivot);
    }
};

// The wardrobe uses still air. In flight and on foot the local rig and
// replicated poses use the same filtered, wearer-relative weather sample.
struct Drape {
    using Vertex=AstronautMesh::Vertex;
    static bool Skirt(const Vertex& v){
        return v.material==float(AstronautMesh::Fabric)+.25f;
    }
    static bool Bends(const Vertex& v){
        return Skirt(v) || v.material==float(AstronautMesh::Fabric)+.125f;
    }
    const Pelvis pelvis;
    const glm::mat4 body;
    static constexpr int steps=16;
    std::array<std::array<glm::mat4,steps+1>,2> seat;
    glm::vec3 travel[2];
    float stride;
    glm::vec2 flow{};
    float pressure=0,phase=0;
    explicit Drape(const SuitPhysics::Pose& bones,glm::vec2 localWind={},float seconds=0.f,float wetness=0.f):
        pelvis(bones,true),body(pelvis.Apply(bones[AstronautMesh::Body])){
        const auto inverse=glm::transpose(glm::mat3(body));
        const auto air=inverse*glm::vec3(localWind.x,0,localWind.y);
        const float speed2=air.x*air.x+air.z*air.z;
        if(speed2>.0001f){
            flow=glm::vec2(air.x,air.z)/std::sqrt(speed2);
            // A waterlogged hem has more inertia. Cap the deflection even
            // in a blizzard, so the cloth cannot turn inside out.
            pressure=speed2/(speed2+64.f)*(1.f-.44f*glm::clamp(wetness,0.f,1.f));
            phase=seconds*8.4f;
        }
        const auto root=glm::normalize(glm::quat_cast(body));
        for(int i=0;i<2;++i){
            const auto& thigh=bones[AstronautMesh::ThighX+2*i];
            travel[i]=glm::vec3(0,1,0)-inverse*glm::vec3(thigh[1]);
            const glm::vec4 hip(i?-.091f:.091f,.91f,-.012f,1);
            const auto leg=glm::normalize(glm::quat_cast(thigh));
            seat[i][0]=thigh;
            seat[i][steps]=body;
            for(int k=1;k<steps;++k){
                const float t=float(k)/steps;
                auto& m=seat[i][k];
                m=glm::mat4_cast(glm::slerp(leg,root,t));
                m[3]=glm::mix(thigh*hip,body*hip,t)-m*glm::vec4(glm::vec3(hip),0);
            }
        }
        stride=glm::smoothstep(-.14f,.14f,travel[0].z-travel[1].z);
    }
    glm::mat4 operator()(const Vertex& v)const{
        const auto p=v.position;
        if(!Skirt(v)){
            const int side=p.x<0;
            const float width=glm::smoothstep(.008f,.075f,std::abs(p.x));
            // Start the outer thigh tangent to the leg and ease into the belt.
            const float blend=glm::mix(glm::smoothstep(.72f,.866f,p.y),
                                       glm::smoothstep(.669f,.97f,p.y),width);
            auto m=SampleBand(seat[side],blend);
            // Preserve some of the quadriceps profile where a raised leg
            // compresses the cloth. Fade out before the shared crotch seam.
            const float front=glm::smoothstep(.005f,.082f,p.z)*width*
                              (1.f-glm::smoothstep(.79f,.903f,p.y));
            if(front>0.f){
                const auto& leg=seat[side][0];
                const auto offset=(m-leg)*glm::vec4(p,1);
                m[3]-=.32f*front*glm::min(0.f,glm::dot(offset,leg[2]))*leg[2];
            }
            return m;
        }
        if(p.y>=.946f)return body;
        // Evaluate two short tangents on the deformed fabric. Otherwise
        // highlights stay fixed on the pelvis as the hem rises over a knee.
        const auto target=ClothPoint(p);
        const auto axis=std::abs(v.normal.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0);
        const auto u=.001f*glm::normalize(glm::cross(axis,v.normal));
        const auto vAxis=glm::cross(v.normal,u);
        const auto area=glm::cross(ClothPoint(p+u)-target,ClothPoint(p+vAxis)-target);
        const auto n=glm::dot(area,area)>1.e-16f?glm::normalize(area):v.normal;
        auto m=body*glm::mat4_cast(glm::quat(v.normal,n));
        m[3]=body*glm::vec4(target,1)-m*glm::vec4(p,0);
        return m;
    }
    glm::vec3 ClothPoint(glm::vec3 p)const{
        // The leading knee carries the front, the trailing knee the back.
        // Let the lower hem fall away once it clears a raised knee.
        const float side=glm::smoothstep(-.12f,.12f,p.x);
        const float front=glm::smoothstep(-.065f,.065f,p.z+.012f);
        const float across=glm::mix(1.f-stride,stride,front);
        const float hem=std::max(0.f,.946f-p.y);
        auto d=glm::mix(travel[1],travel[0],across);
        const float z=p.z+.012f;
        const float carried=glm::smoothstep(-.035f,.015f,d.z*z);
        const float lift=glm::smoothstep(.018f,.125f,hem)*std::max(0.f,d.z*z);
        d.x=glm::mix(travel[1].x,travel[0].x,side)*hem;
        const float fall=glm::smoothstep(.14f,.45f,hem);
        d.y=(d.y*hem*.835f*carried+lift*.64f)*(1.f-.12f*fall);
        d.z=d.z*hem*carried*(1.f-.21f*fall);
        if(pressure>0 && hem>.075f){
            // The belt and sewn yoke stay attached. The windward panel
            // presses against the leg while the lee side billows freely.
            const glm::vec2 radial(p.x,z);
            const float along=glm::dot(radial,flow);
            const float crosswind=radial.x*flow.y-radial.y*flow.x;
            const float lee=glm::smoothstep(-.19f,.21f,along);
            const float loose=glm::smoothstep(.075f,.42f,hem);
            const float ripple=std::sin(phase-16.f*hem+11.f*crosswind-4.f*along);
            const float sway=pressure*loose*(.014f+.113f*lee)*(.9f+.17f*ripple);
            d.x+=flow.x*sway;
            d.z+=flow.y*sway;
            d.y+=sway*(.23f+.12f*ripple);
        }
        return p+d;
    }
};
}
