#pragma once
#include "LightFleetParts.h"

namespace SundiverCabin {
namespace detail {
using V=glm::vec3;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
constexpr V marine(.032f,.105f,.152f),charcoal(.025f,.042f,.054f),brass(.85f,.53f,.164f);
constexpr V mint(.23f,1.04f,.82f),marigold(1.f,.48f,.05f);

// The sample reliefs and the section chart fit between the two jump-seat
// rows, inside the 61 mm envelope of the original pressure-liner handles.
inline void Specimens(Fleet::Builder& b,float side){
    const auto p=[side](float u,float v,float depth){
        return V(side*(ExplorerCabin::liningX-depth),.45f+v,-1.54f+side*u);
    };
    const auto panel=[&](float x,float y,float w,float h,float depth,V tint,int material){
        b.quad(p(x-w,y-h,depth),p(x+w,y-h,depth),p(x+w,y+h,depth),p(x-w,y+h,depth),tint,material);
    };
    b.box(p(0,0,.034f),{.015f,.417f,.557f},marine,Cabin,.012f);
    b.box(p(0,0,.050f),{.002f,.358f,.509f},charcoal,Cabin);
    panel(0,.385f,.448f,.007f,.051f,brass,Cabin);
    for(int i=0;i<9;++i)
        panel(-.429f+i*.031f,-.386f,.009f,.007f,.051f,i<3?mint:brass,i<3?Lamp:Cabin);
    if(side<0){
        // Three split crystal cores. Shallow facets catch the cabin light
        // above a backlit tray, with a different cleavage angle per sample.
        constexpr V ore[]={{.84f,.378f,.11f},{.135f,.73f,.65f},{.56f,.57f,.91f}};
        for(int i=0;i<3;++i){
            const float x=.315f*(i-1);
            panel(x,0,.148f,.317f,.053f,{.019f,.066f,.083f},Lamp);
            panel(x,-.223f,.115f,.009f,.055f,ore[i],Lamp);
            for(int k=0;k<3;++k){
                const float w=k?.033f:.051f;
                const float u=x+(k==1?-.089f:k==2?.089f:0.f);
                const float h=k?.024f+.025f*((i+2*k)%4):.194f-.036f*i;
                const float lean=.014f*(i-1)+.007f*k;
                const V a=p(u-w,-.192f,.054f),c=p(u+w,-.192f,.054f);
                const V left=p(u-w+lean,h-.032f,.055f),right=p(u+w+lean,h,.055f);
                const V base=p(u-.009f,-.192f,.059f),ridge=p(u+lean+.007f,h-.064f,.061f);
                const V tip=p(u+lean-.011f,h+.063f,.057f);
                b.quad(a,base,ridge,left,ore[i]*.55f,Cabin);
                b.quad(base,c,right,ridge,ore[i],Cabin);
                b.tri(left,ridge,tip,ore[i]*1.2f,Cabin);
                b.tri(ridge,right,tip,glm::mix(ore[i],V(1),.45f),Cabin);
            }
        }
    }else{
        // Reference cross section opposite the specimens. Copper strata
        // and drill traces share the same datum as the depth graduations.
        constexpr V rock[]={{.025f,.067f,.09f},{.051f,.156f,.19f},{.50f,.215f,.061f},
                            {.047f,.23f,.25f},{.1f,.37f,.36f}};
        auto layer=[&](int i,int j){
            const float t=float(i)*.36f;
            const float y=-.278f+j*.086f+.012f*j*std::sin(t)+.035f*std::sin(t*.62f+j*.51f);
            return p((i-12)*.034f,y,.054f);
        };
        for(int i=0;i<24;++i)
            for(int j=0;j<5;++j)
                b.quad(layer(i,j),layer(i+1,j),layer(i+1,j+1),layer(i,j+1),rock[j],Lamp);
        for(int i=0;i<13;++i)
            panel(-.452f,.29f-i*.048f,i%3?.009f:.022f,.003f,.055f,mint,Lamp);
        for(int i=0;i<4;++i){
            const float x=i*.205f-.324f,h=.14f+.033f*((i*3)%4);
            panel(x,.275f-h,.003f,h,.056f,brass,Lamp);
            panel(x,.275f-2*h,.012f,.012f,.057f,marigold,Lamp);
            panel(x,.276f,.028f,.008f,.057f,mint,Lamp);
        }
    }
}

inline void Vault(Fleet::Builder& b,float side,float z){
    // Follow the elliptical shoulder of the shared Explorer liner. The
    // brass web bridges the reveal between adjacent equipment bays.
    auto edge=[=](float t,float offset,float inset){
        const float a=t*1.57079633f;
        // Drop below the overhead service strip as the sides meet.
        inset+=.082f*glm::smoothstep(.57f,.98f,t);
        const float x=(ExplorerCabin::liningX-.012f-inset)*std::cos(a)-.26f*std::sin(a)*(1-t);
        return V(side*x,1.064f+(.536f+ExplorerCabin::vault-inset)*std::sin(a),z+side*offset);
    };
    for(int i=0;i<12;++i){
        const float t=i/12.f,u=(i+1)/12.f;
        auto strip=[&](float a,float r,float c,float h,V color,int mat){
            b.quad(edge(t,a,r),edge(t,c,h),edge(u,c,h),edge(u,a,r),color,mat);
        };
        strip(-.045f,.018f,-.021f,.039f,marine,Cabin);
        strip(-.021f,.039f,.021f,.039f,i==4 || i==10?mint:brass,i==4 || i==10?Lamp:Cabin);
        strip(.021f,.039f,.045f,.018f,marine,Cabin);
    }
}

inline void Deck(Fleet::Builder& b){
    const float y=ExplorerCabin::deck+.018f;
    const V centre(0,y,-1.54f);
    for(float s:{-1.f,1.f}){
        for(int j=0;j<7;++j){
            const float z=-4.405f+j*.77f;
            auto rail=[&](float x,float q){return V(s*x,y,z+s*q);};
            b.quad(rail(.638f,-.36f),rail(.638f,.36f),rail(.664f,.36f),rail(.664f,-.36f),marine,Cabin);
            b.quad(rail(.664f,-.36f),rail(.664f,.36f),rail(.69f,.36f),rail(.69f,-.36f),brass,Cabin);
            b.quad(rail(.69f,-.36f),rail(.69f,.36f),rail(.716f,.36f),rail(.716f,-.36f),marine,Cabin);
        }
    }
    // Inlaid sun and bearing scale at the centre of the sample bay.
    for(int i=0;i<40;++i){
        const float a=.157079633f*i;
        const V r(std::sin(a),0,std::cos(a)),t(r.z,0,-r.x);
        const V next=r*.98768834f+t*.15643447f;
        b.tri(centre,centre+.35f*r,centre+.35f*next,marine,Cabin);
        const V top=centre+V(0,.002f,0);
        b.tri(top,top+.123f*r,top+.123f*next,marigold,Cabin);
        const V outer=top+r*.315f,inner=top+r*(i%5?.28f:.192f);
        b.quad(inner-.007f*t,outer-.007f*t,outer+.007f*t,inner+.007f*t,i%5?brass:mint,i%5?Cabin:Lamp);
    }
}
}

inline void Append(Fleet::Builder& b){
    for(float side:{-1.f,1.f}){
        detail::Specimens(b,side);
        for(int j=0;j<5;++j)detail::Vault(b,side,-3.49f+1.30f*j);
    }
    detail::Deck(b);
}
}
