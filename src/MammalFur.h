#pragma once
#include "MammalMesh.h"
#include <algorithm>
#include <mutex>

namespace Mammal {
struct Tuft {
    V root,normal,axis,side,color;
    float length;
    unsigned char bone,second,ear;
    float weight;
    V moment,tipNormal;
    Flex flex{};
};

inline bool Wool(Species species,unsigned joint){
    return species==Sheep && joint!=Nose && (joint<Leg0 || joint>=Withers || (joint-Leg0)%4<=1);
}

// Rest-space, area-weighted follicles. A prefix is a stable, uniformly
// distributed lower-detail groom, so changing distance never resamples roots.
inline const std::vector<Tuft>& Coat(Species species){
    struct Patch {std::once_flag once;std::vector<Tuft> hairs;};
    static Patch cache[Count];
    auto& patch=cache[species];
    std::call_once(patch.once,[&]{
        constexpr float lengths[Count]={.048f,.016f,.064f,.031f,.014f,.038f,.036f,.082f,.035f,.012f,
            .065f,.032f,.038f,.052f,.016f,.025f,.024f,.057f,.031f,.019f};
        const auto vertices=Build(species,true,false);
        const auto head=Rest(species)[Head];
        std::vector<float> areas;
        std::vector<unsigned> triangles;
        float sum=0;
        for(unsigned i=0;i+2<vertices.size();i+=3){
            const auto &a=vertices[i],&b=vertices[i+1],&c=vertices[i+2];
            if(a.horn || b.horn || c.horn || a.bare || b.bare || c.bare)continue;
            const float area=.5f*glm::length(glm::cross(b.position-a.position,c.position-a.position));
            if(!(area>1.e-10f))continue;
            sum+=area;
            areas.push_back(sum);triangles.push_back(i);
        }
        if(areas.empty())return;
        unsigned seed=0x7d24328bu+species;
        auto random=[&]{
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            return (seed>>8)*(1.f/16777216.f);
        };
        const unsigned budget=unsigned(glm::clamp(10800.f*std::sqrt(sum),4600.f,19500.f));
        patch.hairs.reserve(budget);
        for(unsigned k=0;k<budget;++k){
            const auto index=std::lower_bound(areas.begin(),areas.end(),sum*random())-areas.begin();
            const unsigned i=triangles[index];
            const auto &a=vertices[i],&b=vertices[i+1],&c=vertices[i+2];
            const float r=std::sqrt(random()),v=r*random(),u=r-v,w=1-r;
            const V root=w*a.position+u*b.position+v*c.position;
            const V normal=w*a.normal+u*b.normal+v*c.normal;
            if(!(glm::dot(normal,normal)>.01f))continue;
            const V n=glm::normalize(normal);
            // Weighted triangles span at most two consecutive joints.
            const bool weighted=a.blend || b.blend || c.blend;
            const unsigned j=weighted?glm::min(a.bone,glm::min(b.bone,c.bone)):a.bone;
            const float wa=w*(a.bone==j?a.Weight():1.f);
            const float wb=u*(b.bone==j?b.Weight():1.f);
            const float wc=v*(c.bone==j?c.Weight():1.f);
            const float weight=wa+wb+wc;
            const bool leg=j>=Leg0 && j<Withers;
            const bool tail=j==Tail || j==Tip;
            const bool face=j==Nose;
            const bool ruff=j==Neck || j==Head || j==Withers || j==Chest;
            const bool wool=Wool(species,j);
            // Neighbouring locks follow the same sweep. Limit the elevation
            // independently of the lay so a cowlick never points straight
            // out of a convex cheek or the end of the rump.
            const V wave=glm::sin((wool?93.f:38.f)*root+glm::sin(18.f*V(root.z,root.x,root.y)));
            // Feather the ruff into the shorter cheek coat as it wraps
            // under the jaw. Long neck hairs here would poke through the
            // face during head turns, particularly on a white bib.
            const bool beard=j==Head && (species==MountainGoat || species==Ibex || species==Bison)
                && root.x>head.x-.13f*Info(species).head && root.y<head.y;
            const float collar=beard?0.f:j==Head || j==Neck
                ?glm::smoothstep(.36f,.8f,glm::distance(root,head)/Info(species).head):1.f;
            const float socket=leg && (j-Leg0)%4==0?1-weight:0.f;
            const float trim=glm::mix(.15f,wool?.36f:leg?.27f+.43f*socket:face?.15f:tail?.89f:ruff?.78f:.70f,collar);
            const float len=lengths[species]*trim*(.83f+.17f*random()+.09f*wave.y);
            V flow=a.ear?glm::normalize(root-head):
                leg || beard?V(-.12f,-1,0):V(-1,tail?-.34f:face?-.19f:-.58f,0);
            flow+=socket*V(-.88f,.42f,0)+wave*(wool?.72f:.13f);
            flow.z+=.12f*(random()-.5f);
            const V tangent=flow-n*glm::dot(n,flow);
            const float lift=(face?.10f:wool?.32f:ruff?.19f:.145f)*(.93f+.14f*random()+.16f*wave.z);
            const V reach=tangent*(1.f/std::sqrt(glm::dot(tangent,tangent)+.11f))+n*lift;
            const V axis=glm::normalize(reach);
            V side=glm::cross(axis,n);
            if(glm::dot(side,side)<.001f)side=glm::cross(axis,std::abs(axis.y)>.85f?V(1,0,0):V(0,1,0));
            const float width=std::min(len*(wool?.81f:.37f),std::sqrt(sum/budget)*(.55f+.26f*random())*(wool?1.55f:1.f));
            const V color=(w*a.color+u*b.color+v*c.color)*(.963f+.074f*random()+.027f*wave.x);
            // Continue the underlying smooth surface normal along the lock.
            // Limit extrapolation where the tip crosses a fold or an ear.
            const V e=b.position-a.position,f=c.position-a.position;
            const V area=glm::cross(e,f);
            const V change=(glm::dot(glm::cross(reach,f),area)*(b.normal-a.normal)+
                            glm::dot(glm::cross(e,reach),area)*(c.normal-a.normal))*(len/glm::dot(area,area));
            const V tipNormal=n+change*(.30f/std::sqrt(.09f+glm::dot(change,change)));
            // Mixed girdle/neck triangles would otherwise leave bald bands.
            // Keep the second joint's barycentric contribution so both
            // sides of the root move exactly with the triangle underneath.
            const unsigned other=weighted?j+1:b.bone!=j?b.bone:c.bone;
            const Flex flex{
                static_cast<unsigned char>(w*a.flex.weight+u*b.flex.weight+v*c.flex.weight+.5f),
                static_cast<signed char>(w*a.flex.dx+u*b.flex.dx+v*c.flex.dx),
                static_cast<signed char>(w*a.flex.dy+u*b.flex.dy+v*c.flex.dy)};
            patch.hairs.push_back({root-n*(.16f*len*lift),n,axis,glm::normalize(side)*width,color,len*glm::length(reach),
                                   static_cast<unsigned char>(j),static_cast<unsigned char>(other),a.ear,
                                   weight,wa*a.position+wb*b.position+wc*c.position,tipNormal,flex});
        }
    });
    return patch.hairs;
}
}
