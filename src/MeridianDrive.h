#pragma once
#include "VehicleBuilder.h"
#include "ExplorerNozzles.h"

// Only Meridian replaces the four circular bells. The pressure case joins
// the existing round turbine at +.904 r. Keep the plume origin, reverse
// thrust and gear clearances common with the rest of the carrier family.
namespace MeridianDrive {
using V=glm::vec3;
inline void Exhaust(Fleet::Builder& b,V hub,float r){
    constexpr V alloy(.72f,.79f,.87f),rim(.39f,.48f,.56f),iron(.102f,.139f,.173f);
    constexpr V carbon(.026f,.039f,.058f),pale(.79f,.92f,1.f),ice(.34f,.68f,1.f);
    constexpr int metal=Fleet::Metal,heat=10,core=ExplorerNozzles::mainGlow;
    auto p=[&](float x,float y,float z){return hub+r*V(x,y,z);};
    // Swept split lip. Blend from a round engine room into a superellipse
    // at the transom, extending the crown to shield the upper radiator.
    auto arc=[&](float a,float w,float h,float z,float shape){
        const float u=std::cos(a),v=std::sin(a);
        const float stretch=glm::mix(1.f,1.f/std::sqrt(std::sqrt(u*u*u*u+v*v*v*v)),shape);
        return p(w*u*stretch,h*v*stretch,z-shape*(.28f*v*v+.15f*v));
    };
    struct Station{float w,h,z,k;V tint;int material;};
    const Station profile[]={
        {1.277f,1.277f,.904f,0,iron,metal},{1.40f,1.37f,.69f,.34f,iron,metal},
        {1.43f,1.39f,.54f,.46f,alloy,metal},{1.445f,1.395f,.49f,.54f,rim,metal},
        {1.425f,1.39f,.446f,.61f,carbon,heat},{1.355f,1.35f,.048f,.87f,alloy,metal},
        {1.32f,1.30f,-.106f,1,rim,metal},{1.26f,1.255f,-.117f,1,alloy,metal},
        {1.235f,1.216f,-.084f,1,iron,metal},{1.205f,1.182f,.185f,1,carbon,heat}};
    const int n=b.detail?64:24;
    for(int j=1;j<int(std::size(profile));++j){
        auto point=[&](int i,int k){
            const auto& s=profile[k];
            return arc(glm::two_pi<float>()*i/n,s.w,s.h,s.z,s.k);
        };
        // Average tangents only around each ring. Preserve machined creases.
        auto emit=[&](int i,int k){
            V normal=glm::normalize(glm::cross(point(i,j)-point(i,j-1),point(i+1,k)-point(i-1,k)));
            b.vertex(point(i,k),normal,profile[j].tint,profile[j].material);
        };
        for(int i=0;i<n;++i){
            emit(i,j-1);emit(i,j);emit(i+1,j);
            emit(i,j-1);emit(i+1,j);emit(i+1,j-1);
            if(j+1==int(std::size(profile)))b.tri(point(i,j),p(0,0,.51f),point(i+1,j),carbon,heat);
        }
    }
    // Two flattened, independently lined slots around a shared splitter.
    for(float s:{-1.f,1.f}){
        const glm::vec2 oct[]={{-.82f,-1},{.82f,-1},{1,-.5f},{1,.54f},{.82f,1},{-.82f,1},{-1,.54f},{-1,-.5f}};
        auto jet=[&](int i,float w,float h,float z){
            const auto v=oct[i%8];return p(w*v.x,s*ExplorerNozzles::slotOffset+h*v.y,z-.12f*v.y*s);
        };
        for(int i=0;i<8;++i){
            auto facet=[&](float w,float h,float z,float width,float height,float end,V c,int mat){
                b.quad(jet(i,w,h,z),jet(i,width,height,end),jet(i+1,width,height,end),jet(i+1,w,h,z),c,mat);
            };
            facet(1.13f,.502f,.34f,1.115f,.49f,-.231f,iron,metal);
            facet(1.115f,.49f,-.231f,1.058f,.442f,-.258f,alloy,metal);
            facet(1.058f,.442f,-.258f,1.f,.389f,-.235f,carbon,heat);
            facet(1.f,.389f,-.235f,.944f,.33f,-.055f,rim,metal);
            facet(.944f,.33f,-.055f,.84f,.248f,.062f,ice,core);
            b.tri(jet(i,.84f,.248f,.062f),p(0,s*ExplorerNozzles::slotOffset,.07f),jet(i+1,.84f,.248f,.062f),pale,core);
        }
        if(!b.detail)continue;
        for(int i=-6;i<=6;++i){
            const float x=i*.119f;
            b.beam(p(x,s*.304f,.10f),p(x,s*.74f,-.028f),.009f*r,.008f*r,iron,metal);
        }
        for(int i=-5;i<=5;++i){
            const float x=i*.148f;
            b.beam(p(x,s*1.056f,-.317f),p(x+.069f,s*1.133f,-.247f),.041f*r,.017f*r,rim,metal);
        }
    }
    b.box(p(0,0,-.19f),r*V(1.136f,.031f,.19f),iron,metal,.025f*r);
    b.box(p(0,0,-.383f),r*V(.882f,.011f,.005f),rim,metal);
}
}
