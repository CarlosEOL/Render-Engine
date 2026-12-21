#pragma once
#include "SoftTissue.h"
#include "SuitPhysics.h"
#include "Appearance.h"

namespace SoftTissue {
// Bind-space soft regions. The height envelope and its derivative vanish
// at each joint so a rigid neighbour can share the boundary exactly.
struct Fit {
    unsigned region=0;
    float weight=0,slope=0;
};
struct Region {
    int joint;
    glm::vec3 center;
    float halfHeight,compliance;
};
inline constexpr Region regions[]={
    {AstronautMesh::Body,{0,1.187f,.06f},.106f,1.f},
    {AstronautMesh::Body,{0,1.366f,.06f},.073f,.63f},
    {AstronautMesh::Body,{0,.965f,-.02f},.081f,.72f},
    {AstronautMesh::ThighX,{.11f,.699f,0},.142f,.81f},
    {AstronautMesh::ThighNegX,{-.11f,.699f,0},.142f,.81f},
    {AstronautMesh::ArmX,{.29f,1.332f,0},.103f,.56f},
    {AstronautMesh::ArmNegX,{-.29f,1.332f,0},.103f,.56f}
};
inline Fit Bind(const AstronautMesh::Vertex& v){
    if(v.material!=27.f && v.material!=float(AstronautMesh::Matte) &&
       !(v.material>=4.f && v.material<4.25f))return {};
    for(unsigned i=0;i<std::size(regions);++i){
        const auto& r=regions[i];
        if(int(v.joint)!=r.joint)continue;
        const float y=(v.position.y-r.center.y)/r.halfHeight;
        if(std::abs(y)>=1)continue;
        const float q=1.f-y*y;
        return {i,q*q,-4.f*y*q/r.halfHeight};
    }
    return {};
}

// Each actor has independent springs, even when the same outfit is cached.
// Measure the rig in its parent frame. Camera translation and the planet's
// motion through the solar system are deliberately absent from the input.
struct Rig {
    struct Node {
        Spring spring;
        glm::vec3 anchor{},speed{},bend{};
    };
    std::array<Node,std::size(regions)> nodes{};
    double previous=-1;
    unsigned style=~0u;
    void Advance(const SuitPhysics::Pose& bones,const Appearance::Look& look,
                 unsigned body,double time,glm::vec3 travel={}){
        const float dt=float(time-previous);
        if(body==style && dt>=0 && dt<.001f)return;
        const bool reset=body!=style || previous<0 || !(dt>0 && dt<=.14f);
        style=body;previous=time;
        const float mass=(.12f+.0085f*look[Appearance::Fat])*(1.f-.21f*look[Appearance::Muscle]*.01f);
        for(size_t i=0;i<nodes.size();++i){
            auto& node=nodes[i];
            const auto& region=regions[i];
            const auto& bone=bones[region.joint];
            const glm::vec3 center(bone*glm::vec4(region.center,1));
            const auto delta=center-node.anchor;
            if(reset || glm::dot(delta,delta)>.09f){
                node={};node.anchor=center;node.speed=travel;
                continue;
            }
            const auto speed=glm::mix(node.speed,travel+delta/dt,1.f-std::exp(-38.f*dt));
            const auto acceleration=(speed-node.speed)/dt;
            const float softness=mass*region.compliance;
            node.spring.Advance(dt,acceleration,softness,.018f*softness);
            node.bend=glm::transpose(glm::mat3(bone))*node.spring.offset;
            node.anchor=center;
            node.speed=speed;
        }
    }
    void Apply(Fit fit,glm::vec3& p,glm::vec3& normal)const{
        if(!fit.weight)return;
        const auto& bend=nodes[fit.region].bend;
        p+=bend*fit.weight;
        // Inverse transpose of I + bend * gradient(weight).
        normal.y-=glm::dot(normal,bend)*fit.slope/(1.f+bend.y*fit.slope);
        normal*=glm::inversesqrt(std::max(1e-12f,glm::dot(normal,normal)));
    }
};
}
