#pragma once
#include "LightFleetParts.h"

namespace PeregrineMesh {
namespace detail {
using namespace AstronautMesh;
using ExplorerMesh::Cabin;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using Fleet::Builder;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::steel;
using LightFleetMesh::detail::silver;
using V=glm::vec3;
inline constexpr V pearl(.965f,.944f,.874f),red(.853f,.047f,.036f),ice(.32f,1.07f,1.34f);
inline constexpr V liner(.765f,.84f,.84f),jade(.07f,.49f,.45f);

// Span sections in metres. The fins use the same closed foil profile,
// rotated onto its side so the crowns face each other across the tail.
struct Section {float x,y,fore,aft,half;V paint;};
inline void Foil(Builder& b,float s,std::initializer_list<Section> stations,bool fin){
    auto point=[&](const Section& r,float chord,float height){
        float d=r.half*height;
        return V(s*(r.x-(fin?d:0)),r.y+(fin?0:d),glm::mix(r.fore,r.aft,chord));
    };
    for(auto it=stations.begin();it+1!=stations.end();++it){
        const auto& a=*it;
        const auto& c=it[1];
        auto skin=[&](float u,float h,float v,float k,V tint,int material=Enamel){
            V p=point(a,u,h),q=point(c,u,h),r=point(c,v,k),t=point(a,v,k);
            if(s>0)b.quad(p,q,r,t,tint,material);
            else b.quad(p,t,r,q,tint,material);
            if(it==stations.begin())b.tri(s>0?p:t,s>0?t:p,point(a,.4f,0),steel,Metal);
            if(it+2==stations.end())b.tri(s>0?r:q,s>0?q:r,point(c,.4f,0),steel,Metal);
        };
        // Inlaid pearl rescue insignia follows the camber of each red wing.
        const bool badge=!fin && a.x>=7.18f && c.x<=9.14f;
        const V stem=badge && a.x>=7.90f && c.x<=8.42f?pearl:a.paint;
        skin(0,0,.035f,.47f,steel,Metal);
        skin(.035f,.47f,.064f,.64f,graphite,Thermal);
        skin(.064f,.64f,.27f,.98f,a.paint);
        skin(.27f,.98f,.40f,1,stem);
        skin(.40f,1,.49f,.94f,badge?pearl:a.paint);
        skin(.49f,.94f,.62f,.77f,stem);
        skin(.62f,.77f,.755f,.52f,a.paint);
        skin(.755f,.52f,.775f,.47f,graphite,Thermal);
        skin(.775f,.47f,.965f,.10f,fin?red:pearl);
        skin(.965f,.10f,1,-.12f,steel,Metal);
        skin(1,-.12f,.775f,-.39f,fin?red:steel);
        skin(.775f,-.39f,.755f,-.41f,graphite,Thermal);
        skin(.755f,-.41f,.32f,-1,a.paint);
        skin(.32f,-1,.064f,-.51f,a.paint);
        skin(.064f,-.51f,0,0,graphite,Thermal);
    }
}

inline void Hull(Builder& b){
    // Long sensor chine under the existing windshield. Keep a low crown
    // over the bow so the pilot can sight the landing zone over the radome.
    Shell(b,1,{
        {5.55f,0,-.43f,.474f,.071f,steel},{5.84f,0,-.44f,.906f,.26f,pearl},
        {6.35f,0,-.38f,1.06f,.39f,pearl},
        {7.28f,0,-.37f,1.08f,.42f,red},{7.68f,0,-.37f,1.05f,.42f,pearl},
        {9.28f,0,-.37f,.91f,.39f,pearl},{11.4f,0,-.33f,.60f,.30f,red},
        {11.62f,0,-.33f,.58f,.29f,pearl},{13.8f,0,-.28f,.41f,.22f,pearl},
        {14.75f,0,-.24f,.285f,.16f,steel},{14.88f,0,-.24f,.267f,.152f,graphite},
        {15.83f,0,-.22f,.09f,.077f,steel},{16.f,0,-.22f,.046f,.04f,graphite}});
    for(float s:{-1.f,1.f}){
        // Drop the shoulder below the braking jets, then roll into the
        // winglet outboard of the radiator and transverse thrusters.
        Foil(b,s,{
            {.72f,-.47f,9.36f,4.38f,.22f,pearl},{1.33f,-.565f,8.48f,3.04f,.205f,pearl},
            {2.24f,-.53f,6.69f,1.47f,.24f,pearl},{2.99f,-.49f,5.24f,-4.18f,.25f,pearl},
            {3.68f,-.46f,4.18f,-5.65f,.30f,pearl},{4.44f,-.45f,3.07f,-6.42f,.33f,red},
            {4.68f,-.45f,2.78f,-6.63f,.34f,pearl},{5.84f,-.43f,1.33f,-7.6f,.37f,pearl},
            {6.87f,-.40f,.02f,-7.95f,.32f,red},{7.18f,-.35f,-.41f,-8.05f,.30f,red},
            {7.90f,-.22f,-1.47f,-7.89f,.269f,red},{8.42f,-.13f,-2.20f,-7.68f,.24f,red},
            {9.14f,-.01f,-3.14f,-7.43f,.18f,red},{9.43f,.055f,-3.54f,-7.26f,.15f,pearl},
            {9.80f,.149f,-4.02f,-7.03f,.119f,steel},{10.2f,.46f,-4.64f,-6.69f,.072f,steel}},false);
        Foil(b,s,{
            {6.06f,-.18f,-3.91f,-8.26f,.171f,steel},{6.17f,.21f,-4.16f,-8.39f,.163f,red},
            {6.39f,.89f,-4.64f,-8.60f,.141f,pearl},{6.97f,2.58f,-6.31f,-8.92f,.09f,red},
            {7.03f,2.76f,-6.51f,-8.94f,.081f,pearl},{7.12f,3.02f,-6.80f,-8.97f,.071f,red},
            {7.31f,3.60f,-7.53f,-9.f,.045f,red}},true);
        // Split heat exchangers for the jump drive. Aft fins grow out
        // of these fairings, clear of the two central exhaust cones.
        Shell(b,s,{
            {-8.66f,6.06f,-.29f,.26f,.21f,graphite},{-8.33f,6.06f,-.29f,.43f,.34f,steel},
            {-7.95f,6.06f,-.29f,.54f,.41f,red},{-7.66f,6.06f,-.29f,.61f,.46f,pearl},
            {-5.03f,6.06f,-.31f,.72f,.59f,pearl},{-4.15f,6.06f,-.34f,.72f,.54f,steel},
            {-3.94f,6.06f,-.36f,.70f,.51f,pearl},{-2.77f,6.06f,-.43f,.68f,.414f,pearl},
            {-.64f,6.06f,-.43f,.64f,.414f,red},{-.21f,6.06f,-.43f,.58f,.39f,pearl},
            {1.27f,6.06f,-.41f,.36f,.27f,pearl},{2.32f,6.06f,-.37f,.09f,.101f,steel}});
        b.beam({s*10.15f,.45f,-4.99f},{s*10.15f,.45f,-5.63f},.041f,.062f,
               LightFleetMesh::detail::Nav(s),Lamp,.017f);
        if(!b.detail)continue;
        b.box({s*6.06f,-.012f,-1.70f},{.204f,.019f,1.019f},graphite,Thermal,.013f);
        for(int i=0;i<13;++i)
            b.box({s*6.06f,.009f,-2.60f+i*.15f},{.18f,.014f,.036f},steel,Metal,.009f);
        b.box({s*6.06f,-.29f,-8.662f},{.171f,.043f,.007f},ice,Lamp);
        b.beam({s*.18f,.046f,8.23f},{s*.18f,.013f,10.58f},.058f,.019f,graphite,Thermal,.012f);
    }
}

// Bay 2 sits between the two opposed pairs of crash seats. Shallow
// catches and straps stay within the existing grab rail clearance.
inline void Lockers(Builder& b){
    for(float s:{-1.f,1.f}){
        const auto p=[s](float x,float y,float z){return V(s*x,y,-1.54f+z);};
        b.box(p(1.512f,.45f,0),{.009f,.422f,.535f},graphite,Cabin,.007f);
        for(float t:{-1.f,1.f}){
            const float z=t*.261f;
            const V paint=t>0?pearl:(s>0?red:jade);
            b.box(p(1.503f,.45f,z),{.005f,.387f,.248f},paint,Cabin,.004f);
            b.box(p(1.497f,.45f,z-t*.178f),{.003f,.118f,.032f},graphite,Cabin);
            b.box(p(1.493f,.45f,z-t*.178f),{.003f,.091f,.011f},silver,Cabin);
            for(float u:{-1.f,1.f})
                b.box(p(1.497f,.45f+u*.254f,z+t*.23f),{.005f,.047f,.017f},steel,Cabin);
            b.box(p(1.497f,.761f,z),{.002f,.027f,.165f},graphite,Cabin);
            for(int i=0;i<3;++i)
                b.box(p(1.494f,.761f,z+.11f*(i-1)),{.002f,.012f,.042f},i?jade:ice,i?Cabin:Lamp);
            if(t<0){
                b.box(p(1.497f,.46f,z-.01f),{.002f,.037f,.123f},pearl,Cabin);
                for(float u:{-1.f,1.f})
                    b.box(p(1.497f,.46f+u*.08f,z-.01f),{.002f,.043f,.037f},pearl,Cabin);
            }else{
                for(int i=0;i<3;++i){
                    float k=z-.062f+.086f*i;
                    b.box(p(1.497f,.45f,k),{.002f,.198f,.034f},steel,Cabin);
                    b.box(p(1.494f,.45f,k),{.002f,.143f,.025f},i?liner:jade,Cabin);
                    b.box(p(1.494f,.626f,k),{.002f,.015f,.025f},red,Cabin);
                }
            }
        }
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear=nullptr){
    Fleet::Builder b{batch,detailed};
    detail::Hull(b);
    if(detailed)detail::Lockers(b);
    // Keep the shared working gear, four passenger restraints and the
    // final moving ranges for the ramp and hatch in their original order.
    const auto first=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Endurance,movingGear);
    for(auto i=first;i<size_t(ramp);++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=detail::red;
            else if(c.r>.79f)c=detail::pearl;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==glm::vec3(.74f,.79f,.80f))c=detail::liner;
            else if(c==glm::vec3(.39f,.46f,.51f) && v.position.y<-.9f)c=detail::red;
            else if(c==glm::vec3(.95f,.21f,.038f) || c==glm::vec3(.64f,.156f,.041f))c=detail::red;
        }else if(v.material==float(AstronautMesh::Lamp) && c==glm::vec3(.035f,.42f,.63f)){
            c=detail::ice*.54f;
        }
    }
}
}
