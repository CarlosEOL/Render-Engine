#pragma once
#include "LightFleetParts.h"
#include "SundiverCabin.h"

namespace SundiverMesh {
using V=glm::vec3;
inline constexpr V Collector(float side){return {side*5.5f,.15f,19.f};}

namespace detail {
using Fleet::Builder;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::steel;
constexpr V marine(.047f,.177f,.232f),gold(.99f,.492f,.079f),ceramic(.87f,.832f,.698f);
constexpr V copper(.72f,.298f,.097f),mint(.15f,1.22f,.91f);

// The two crescent spars carry the ore conduits from the forward lenses
// around the pressure cell. The open centre gives the pilot a clear approach.
inline void Crescent(Builder& b,float side){
    const int steps=b.detail?48:18,sections=b.detail?24:12;
    constexpr float turn=6.28318530718f;
    auto sample=[&](int i,int j,float offset=0.f){
        const float a=(i-steps/2)*(2.58f/steps);
        const float c=std::cos(a),s=std::sin(a);
        const float theta=turn*float(j%sections)/sections;
        const float width=.74f+.96f*c-.26f*s;
        const float height=.58f+.26f*c-.15f*s;
        const float lateral=(width+offset)*std::cos(theta);
        return V(side*(3.7f+(6.6f+lateral)*c),
                 .27f-.12f*s+(height+offset)*std::sin(theta),
                 6.7f+(10.45f+lateral)*s);
    };
    for(int i=0;i<steps;++i){
        const int band=(i*48)/steps;
        const bool clamp=band==8 || band==26 || band==42;
        for(int j=0;j<sections;++j){
            const int k=j*24/sections;
            const V paint=clamp?gold:k==0 || k==10?copper:k>=12?graphite:
                k==2 || k==8?steel:k>=4 && k<8?(band<6 || band>=39?gold:ceramic):marine;
            const int u=side>0?j:j+1,v=side>0?j+1:j;
            b.quad(sample(i,u),sample(i,v),sample(i+1,v),sample(i+1,u),paint,k>=12?Thermal:Enamel);
            for(int end:{0,steps})if((end==0?0:steps-1)==i){
                const auto centre=.5f*(sample(end,0)+sample(end,sections/2));
                b.tri(centre,sample(end,end?u:v),sample(end,end?v:u),graphite,Thermal);
            }
        }
        if(!b.detail)continue;
        // Flush inspection strip and a segmented inner heat exchanger.
        b.tube(sample(i,6,.015f),sample(i+1,6,.015f),.046f,graphite,Thermal,6);
        if(i%4!=3 && !clamp)
            b.tube(sample(i,6,.055f),sample(i+1,6,.055f),.020f,mint,Lamp,6);
        if(i>8 && i<37 && !clamp)
            b.beam(sample(i,9,.018f),sample(i,11,.018f),.036f,.072f,copper,Metal);
    }
    b.tube({side*11.91f,.27f,6.17f},{side*11.91f,.27f,7.23f},.082f,
           LightFleetMesh::detail::Nav(side),Lamp,10);
}

inline void Optics(Builder& b,float side){
    const auto p=[&](float z){return V(side*5.5f,.15f,z);};
    const int n=b.detail?28:10;
    b.cone(p(15.87f),p(16.84f),.39f,.87f,marine,Enamel,n);
    b.cone(p(16.84f),p(17.68f),.87f,.76f,gold,Enamel,n);
    b.cone(p(17.68f),p(18.62f),.76f,.59f,graphite,Thermal,n);
    b.tube(p(18.57f),p(18.73f),.64f,copper,Metal,n);
    b.tube(p(18.73f),p(18.91f),.51f,steel,Metal,n);
    b.tube(p(18.91f),p(18.94f),.45f,graphite,Thermal,n);
    b.cone(p(18.94f),Collector(side),.36f,.28f,mint,Lamp,n);
    if(b.detail)for(int j=0;j<12;++j){
        const V axis=Builder::circle(j,12);
        b.beam(p(17.66f)+axis*.75f,p(18.51f)+axis*.614f,.044f,.042f,j%3?steel:gold,Metal);
    }
}

inline void OrePod(Builder& b,float side){
    // A pair of tapered four-tonne hoppers rides outboard of the exhaust.
    const auto p=[&](float z){return V(4.89f*side,.45f,z);};
    const int n=b.detail?24:10;
    b.cone(p(-9),p(-7.68f),.53f,1.09f,marine,Enamel,n);
    b.tube(p(-7.68f),p(-2.46f),1.13f,ceramic,Enamel,n);
    b.tube(p(-2.46f),p(-.88f),1.14f,marine,Enamel,n);
    b.cone(p(-.88f),p(2.1f),1.14f,.81f,marine,Enamel,n);
    b.cone(p(2.1f),p(3.93f),.81f,.13f,gold,Enamel,n);
    for(float z:{-7.7f,-5.13f,-2.5f}){
        b.tube(p(z),p(z+.28f),1.225f,graphite,Thermal,n);
        b.tube(p(z+.066f),p(z+.21f),1.247f,copper,Metal,n);
    }
    if(b.detail){
        for(int j=0;j<8;++j){
            const V offset=Builder::circle(j,8)*1.143f;
            b.tube(p(-7.5f)+offset,p(-2.37f)+offset,.052f,steel,Metal,7);
        }
        b.tube(p(-8.97f),p(-9.026f),.43f,steel,Metal,n);
        b.tube(p(-9.026f),p(-9.048f),.32f,graphite,Thermal,n);
        b.tube(p(-9.048f),p(-9.06f),.11f,gold,Lamp,n);
    }
    // Canted dorsal vanes taper in chord and thickness towards the tip.
    auto vane=[&](float t,int j){
        const V r=Builder::circle(j,n);
        return V(side*(4.95f+.96f*t+r.x*(.43f-.34f*t)),
                 1.27f+2.63f*t,-5.24f-2.35f*t+r.y*(3.42f-2.48f*t));
    };
    constexpr float cuts[]={0,.15f,.67f,.77f,.94f,1};
    for(int j=0;j<n;++j){
        const int a=side>0?j+1:j,c=side>0?j:j+1;
        for(int k=1;k<6;++k){
            const float lo=cuts[k-1],hi=cuts[k];
            b.quad(vane(lo,a),vane(lo,c),vane(hi,c),vane(hi,a),
                   k==1?steel:k==3 || k==5?gold:marine,Enamel);
        }
        b.tri({side*5.91f,3.9f,-7.59f},vane(1,a),vane(1,c),gold,Enamel);
    }
}

inline void Hull(Builder& b){
    // The nose fairing stays below the windshield. A swept shoulder carries
    // the bending load from each spar into the main drive mounts.
    Shell(b,1,{
        {3.04f,0,-.67f,1.38f,.47f,graphite},{3.64f,0,-.54f,1.46f,.58f,marine},
        {4.81f,0,-.47f,1.24f,.51f,marine},{5.64f,0,-.42f,1.046f,.45f,marine},
        {6.46f,0,-.39f,.945f,.39f,marine},{7.15f,0,-.39f,.865f,.357f,gold},
        {7.35f,0,-.39f,.83f,.34f,marine},{7.88f,0,-.41f,.69f,.29f,marine},
        {8.62f,0,-.435f,.49f,.23f,graphite},{9.58f,0,-.45f,.104f,.07f,steel}});
    for(float s:{-1.f,1.f}){
        Shell(b,s,{
            {-4.59f,3.95f,.49f,.76f,.15f,marine},{-3.67f,4.21f,.54f,2.49f,.31f,marine},
            {-2.91f,4.58f,.59f,3.02f,.36f,gold},{-2.69f,4.70f,.59f,3.14f,.38f,marine},
            {-1.84f,5.11f,.51f,3.53f,.45f,marine},{.22f,5.56f,.45f,4.02f,.53f,marine},
            {1.3f,5.81f,.38f,4.16f,.46f,ceramic},{1.92f,6.18f,.38f,3.72f,.35f,marine},
            {2.58f,7.1f,.33f,2.83f,.25f,steel},{3.02f,8.94f,.3f,.93f,.12f,steel}});
        Crescent(b,s);
        OrePod(b,s);
        Optics(b,s);
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Fleet::Builder b{batch,detailed};
    detail::Hull(b);
    if(detailed)SundiverCabin::Append(b);
    const auto first=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Endurance,movingGear);
    for(auto i=first;i<size_t(ramp);++i){
        auto& vertex=batch[i];
        auto& c=vertex.color;
        if(vertex.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=detail::gold;
            else if(c.r>.79f)c=detail::marine;
            else if(c.r>.55f)c=detail::ceramic;
        }else if(vertex.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=V(.60f,.71f,.71f);
            else if(c==V(.16f,.23f,.28f))c=detail::marine;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=detail::gold;
        }else if(vertex.material==float(AstronautMesh::Lamp) && c==V(.035f,.42f,.63f)){
            c=detail::mint*.57f;
        }
    }
}
}
