#pragma once
#include "VehicleBuilder.h"
#include "ExplorerMesh.h"
#include "WayfarerRooms.h"

namespace Wayfarer {
// The lounge sits above the forward hangar. Single-sided optical glazing
// is coated on the outside and clear from the passenger side.
inline void Salon(Fleet::Builder& b){
    using V=glm::vec3;
    using namespace ExplorerMesh;
    constexpr int alloy=AstronautMesh::Metal,lit=AstronautMesh::Lamp;
    constexpr V ivory(.79,.83,.84),smoke(.043,.08,.113),silver(.37,.46,.49),
        teak(.335,.175,.092),copper(.63,.318,.109),blue(.06,.65,.84),
        strip(1.0,.68,.36),orange(.9,.147,.045),glass(.021,.137,.205);
    constexpr float y=8.20f,roof=11.65f;
    // Deck slabs leave the lift shaft clear. A separate rigid platform
    // rides up through the opening to become flush with the landing.
    auto slab=[&](float l,float r,float a,float c){
        b.box({(l+r)*.5f,y-.19f,(a+c)*.5f},{(r-l)*.5f,.19f,(c-a)*.5f},teak,Cabin);
    };
    slab(-8,8,-18,-3.48f);slab(-8,8,-1.52f,1);
    slab(-8,-.98f,-3.48f,-1.52f);slab(.98f,8,-3.48f,-1.52f);
    auto bow=[&](float h,V color,int mat){
        b.quad({-8,h,1},{-4,h,6},{4,h,6},{8,h,1},color,mat);
    };
    bow(y,teak,Cabin);bow(y-.38f,smoke,Thermal);
    b.box({0,roof+.18f,-8.5f},{8,.18f,9.5f},ivory,Cabin);
    bow(roof,ivory,Cabin);
    // Continuous bevelled window sill and header following the polygonal prow.
    constexpr V outline[]={{8,0,-18},{8,0,1},{4,0,6},{-4,0,6},{-8,0,1},{-8,0,-18}};
    const V Y(0,1,0);
    for(int i=0;i<6;i++){
        const V a=outline[i],c=outline[(i+1)%6],t=glm::normalize(c-a),out=glm::cross(Y,t);
        const float length=glm::distance(a,c);
        auto rail=[&](float height,float w,float h,V color,int mat,float offset=0){
            V d=out*offset+height*Y;
            b.beam(a+d-t*w*.53f,c+d+t*w*.53f,w,h,color,mat);
        };
        rail(y-.13f,.42f,.35f,ivory,Enamel);
        rail(y+.31f,.17f,.11f,smoke,Cabin);
        rail(roof-.12f,.27f,.17f,smoke,Cabin);
        rail(roof+.16f,.53f,.20f,ivory,Enamel);
        rail(y-.255f,.04f,.061f,orange,Enamel,.425f);
        if(b.detail){
            rail(y+.41f,.085f,.033f,copper,alloy,-.129f);
            rail(y+.26f,.028f,.016f,strip,lit,-.182f);
            rail(roof-.24f,.023f,.023f,strip,lit,-.28f);
            rail(roof+.085f,.022f,.019f,blue,lit,.54f);
        }
        if(i==5){
            rail(y+1.72f,.12f,1.72f,smoke,Cabin);
            continue;
        }
        // Cross(up,tangent) points outward, also at the mirrored corners.
        b.quad(a+Y*(y+.39f),a+Y*(roof-.24f),c+Y*(roof-.24f),c+Y*(y+.39f),glass,Windscreen);
        int panels=i==0||i==4?5:1;
        for(int k=0;k<panels;k++){
            V p=a+t*(length*k/panels);
            float w=k?.053f:.13f;
            b.box(p+Y*(y+1.7f),{w,1.67f,w},smoke,Cabin);
            if(b.detail)b.box(p+Y*(y+1.74f)+out*w,{w*.58f,1.59f,w*.58f},silver,alloy);
        }
    }
    b.box(outline[5]+Y*(y+1.7f),{.13f,1.67f,.13f},smoke,Cabin);
    // Weather shields, recessed photovoltaic fields and a central raised spine.
    auto cap=[&](float h,float scale,V color,int mat){
        for(int i=0;i<6;i++){
            auto p=outline[i]*scale+Y*h,q=outline[(i+1)%6]*scale+Y*h;
            b.tri({0,h,-4},q,p,color,mat);
            b.quad(outline[i]+Y*(roof+.29f),p,q,outline[(i+1)%6]+Y*(roof+.29f),ivory,Enamel);
        }
    };
    cap(12.36f,.898f,ivory,Enamel);
    b.box({0,12.49f,-7.1f},{1.33f,.19f,8.3f},smoke,Thermal,.16f);
    for(float s:{-1.f,1.f}){
        b.box({s*4.41f,12.39f,-7.2f},{2.59f,.05f,7.54f},smoke,Thermal);
        b.box({s*6.98f,12.43f,-7.2f},{.104f,.052f,7.32f},orange,Enamel);
        b.box({s*1.29f,y+.008f,-8.76f},{.031f,.005f,8.56f},copper,alloy);
        if(!b.detail)continue;
        for(int i=0;i<13;++i){
            float z=-14.f+i*1.13f;
            b.box({s*4.41f,12.456f,z},{2.29f,.024f,.488f},V(.026,.088,.15),alloy);
            b.box({s*4.41f,12.489f,z},{.028f,.013f,.488f},silver,alloy);
        }
        for(int i=0;i<9;++i){
            float z=-16.7f+2.16f*i;
            b.box({s*1.29f,roof-.056f,z},{.095f,.058f,1.08f},smoke,Cabin);
            b.box({s*1.29f,roof-.12f,z},{.051f,.014f,.98f},strip,lit);
        }
        for(int i=0;i<23;++i){
            float x=s*(1.4f+.287f*i);
            const float front=glm::min(6.f,11.f-1.25f*std::abs(x));
            b.box({x,y+.003f,(front-18.f)*.5f},{.006f,.002f,(front+18.f)*.5f},teak*.36f,Cabin);
        }
    }
    if(b.detail){
        for(int i=0;i<6;++i){
            float z=-16.3f+i*3.42f;
            b.box({0,roof-.035f,z},{7.83f,.038f,.095f},silver,Cabin);
            b.box({0,roof-.077f,z},{7.62f,.01f,.021f},strip,lit);
        }
    }
    Furnish(b);
}
}
