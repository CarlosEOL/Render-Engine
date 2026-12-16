#pragma once
#include "CrewLimbFit.h"

namespace Appearance {
// Use the same leg positions in the wardrobe, the local rig and remote
// poses. No separate simulation state or animation clock is needed.
struct Drape {
    using Vertex=AstronautMesh::Vertex;
    static bool Skirt(const Vertex& v){
        return v.material==float(AstronautMesh::Fabric)+.25f;
    }
    static bool Bends(const Vertex& v){
        return Skirt(v) || v.material==float(AstronautMesh::Fabric)+.125f;
    }
    const glm::mat4& body;
    static constexpr int steps=16;
    std::array<std::array<glm::mat4,steps+1>,2> seat;
    glm::vec3 travel[2];
    float stride;
    explicit Drape(const SuitPhysics::Pose& bones):body(bones[AstronautMesh::Body]){
        const auto inverse=glm::transpose(glm::mat3(body));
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
            const float blend=glm::mix(glm::smoothstep(.70f,.855f,p.y),
                                       glm::clamp((p.y-.681f)/.289f,0.f,1.f),width);
            return SampleBand(seat[side],blend);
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
        return p+d;
    }
};
}
