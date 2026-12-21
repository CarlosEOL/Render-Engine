#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include <glm/gtc/constants.hpp>

namespace SiroccoCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V x(1,0,0),y(0,1,0),z(0,0,1);
constexpr V ash(.031f,.043f,.057f),black(.009f,.015f,.021f),slate(.087f,.127f,.157f);
constexpr V nickel(.51f,.61f,.64f),porcelain(.86f,.87f,.815f),copper(.82f,.238f,.069f);
constexpr V mint(.23f,1.12f,.86f),warm(1.22f,.856f,.515f);
constexpr auto samples=ExplorerCabin::siroccoSamples,bench=ExplorerCabin::siroccoBench;

// The inboard faces of the two ribs follow the pressure cell's vault.
// Their feet stay on the wall rails, above the stowed instruments.
inline void rib(Builder& b,float station){
    constexpr int spans=36;
    auto point=[&](int i,float depth,float offset,V color,int material){
        const float t=2.f*i/spans-1.f,a=t*glm::half_pi<float>();
        const float u=std::sin(a),v=std::cos(a);
        const V n=glm::normalize(V(-.66f*u,-1.46f*v,0));
        const V p((ExplorerCabin::liningX-.012f)*u-.26f*v*t,
                  1.064f+(.536f+ExplorerCabin::vault)*v,station+offset);
        b.vertex(p+depth*n,n,color,material);
    };
    for(int i=0;i<spans;++i){
        auto strip=[&](float d,float a,float e,float c,V tint,int material){
            auto start=[&](int j){point(j,d,a,tint,material);};
            auto end=[&](int j){point(j,e,c,tint,material);};
            start(i);start(i+1);end(i+1);
            start(i);end(i+1);end(i);
        };
        strip(-.009f,-.055f,.046f,-.042f,ash,Cabin);
        strip(.046f,-.042f,.056f,-.029f,nickel,Metal);
        strip(.056f,-.029f,.056f,-.011f,slate,Cabin);
        strip(.056f,-.011f,.056f,.011f,mint,Lamp);
        strip(.056f,.011f,.056f,.029f,slate,Cabin);
        strip(.056f,.029f,.046f,.042f,nickel,Metal);
        strip(.046f,.042f,-.009f,.055f,ash,Cabin);
    }
    for(float side:{-1.f,1.f})
        b.box({side*1.51f,1.04f,station},{.046f,.046f,.061f},nickel,Metal,.008f);
}

inline void cabinet(Builder& b,CombatDeck::Bay bay,float side){
    const float centre=(bay.z0+bay.z1)*.5f,half=(bay.z1-bay.z0)*.5f;
    const float lip=side>0?bay.x0:bay.x1;
    const V origin(lip,0,centre);
    const V back=side*x;
    b.box({side*1.485f,.006f,centre},{.061f,1.032f,half-.008f},ash,Cabin,.041f);
    const float depth=(1.48f-std::abs(lip))*.5f;
    const float foot=ExplorerCabin::deck+.014f;
    b.box(origin+(depth+.019f)*back+(.5f*foot-.10f)*y,
          {depth-.019f,-.5f*foot-.10f,half-.024f},black,Cabin,.045f);
    b.box(origin+depth*back-.185f*y,{depth,.035f,half-.009f},nickel,Metal,.026f);
    b.box(origin+(depth+.007f)*back-.145f*y,{depth-.012f,.009f,half-.047f},slate,Cabin,.006f);
    for(float s:{-1.f,1.f}){
        const V pad=origin+.5f*half*s*z;
        b.box(pad+.034f*back-.585f*y,{.027f,.323f,half*.5f-.039f},porcelain,Cabin,.022f);
        b.box(pad+.009f*back-.402f*y,{.005f,.055f,.184f},ash,Cabin,.004f);
        b.box(pad+.006f*back-.399f*y,{.006f,.018f,.125f},copper,Metal,.005f);
        b.box(pad+.035f*back-.978f*y,{.005f,.008f,half*.5f-.10f},mint,Lamp);
        b.box({side*1.338f,.411f,centre+s*(half-.065f)},
              {.109f,.554f,.045f},porcelain,Cabin,.034f);
    }
    b.box({side*1.327f,.934f,centre},{.129f,.078f,half-.027f},porcelain,Cabin,.051f);
    b.box({side*1.266f,.851f,centre},{.029f,.006f,half-.14f},warm,Lamp);
}

// A retained sample grows more deeply ablated from the cold end of the
// rack to the hot end. The firing stain follows the eroded surface.
inline void coupon(Builder& b,V p,int index){
    const float heat=index/6.f;
    const V silica(.932f,.876f,.74f),oxide(.559f,.162f,.045f),charcoal(.028f,.021f,.024f);
    auto edge=[&](int j){const V q=Builder::circle(j,6);return y*q.x+z*q.y;};
    auto face=[&](int j,float radius){
        const V d=edge(j);
        const float stain=heat*(1.47f-radius*(.77f+.14f*d.y+.16f*d.z));
        const V color=glm::mix(glm::mix(silica,oxide,glm::smoothstep(.03f,.55f,stain)),
                               charcoal,glm::smoothstep(.5f,.99f,stain));
        const V n=glm::normalize(x-.23f*heat*radius*d);
        b.vertex(p+.131f*radius*d-.015f*heat*(1.f-radius*radius)*x,n,color,Cabin);
    };
    for(int j=0;j<6;++j){
        const V a=edge(j),c=edge(j+1);
        auto rim=[&](float r,float h,float u,float v,V color,int mat){
            b.quad(p+r*a+h*x,p+r*c+h*x,p+u*c+v*x,p+u*a+v*x,color,mat);
        };
        rim(.153f,-.142f,.153f,-.075f,black,Cabin);
        rim(.153f,-.075f,.138f,-.064f,nickel,Metal);
        rim(.138f,-.064f,.138f,-.009f,silica,Cabin);
        rim(.138f,-.009f,.131f,0,silica,Cabin);
        face(j,0);face(j,.34f);face(j+1,.34f);
        for(float r:{.34f,.67f}){
            const float u=r+.33f;
            face(j,r);face(j,u);face(j+1,u);
            face(j,r);face(j+1,u);face(j+1,r);
        }
    }
}

inline void carousel(Builder& b){
    const V centre(-1.423f,-.36f,(samples.z0+samples.z1)*.5f);
    auto radial=[](float a){return std::cos(a)*y+std::sin(a)*z;};
    // Machined curved slide with a copper index and a luminous outer lip.
    constexpr int count=48;
    for(int i=0;i<count;++i){
        const V a=radial(-1.25f+2.5f*i/count),c=radial(-1.25f+2.5f*(i+1)/count);
        auto band=[&](float r,float h,float u,float v,V color,int mat){
            const V p=centre+h*x,q=centre+v*x;
            b.quad(p+r*a,q+u*a,q+u*c,p+r*c,color,mat);
        };
        band(.669f,-.012f,.679f,.073f,nickel,Metal);
        band(.679f,.073f,.701f,.073f,copper,Metal);
        band(.701f,.073f,1.057f,.073f,slate,Cabin);
        band(1.057f,.073f,1.08f,.073f,mint,Lamp);
        band(1.08f,.073f,1.10f,-.012f,nickel,Metal);
    }
    for(float s:{-1.f,1.f}){
        const V dir=radial(1.25f*s);
        auto at=[&](float r,float d){return centre+r*dir+d*x;};
        b.quad(at(.669f,-.012f),at(.679f,.073f),at(1.08f,.073f),at(1.10f,-.012f),slate,Cabin);
    }
    for(int i=0;i<7;++i){
        const V dir=radial((i-3)*.35f),base=centre+.893f*dir;
        b.tube(base+.071f*x,base+.156f*x,.095f,nickel,Metal,12);
        coupon(b,base+.293f*x,i);
    }
    // Retaining fork, journal and transport latch. The arm rests below
    // the centre socket so that all seven scorched faces remain visible.
    const V axle(centre.x,.078f,centre.z);
    for(float s:{-1.f,1.f}){
        const V pin=axle+.122f*s*z+.137f*x;
        b.beam(pin-.228f*y,pin+.346f*y,.03f,.042f,nickel,Metal,.012f);
        b.tube(pin+.328f*y,pin+.328f*y+.045f*x,.045f,copper,Metal,12);
    }
    b.tube(axle-.01f*x,axle+.207f*x,.178f,ash,Cabin,24);
    b.cone(axle+.207f*x,axle+.23f*x,.18f,.151f,nickel,Metal,24);
    b.tube(axle+.23f*x,axle+.246f*x,.122f,black,Cabin,24);
    b.tube(axle+.246f*x,axle+.279f*x,.084f,copper,Metal,20);
    b.box(axle+.288f*x,{.021f,.056f,.017f},ash,Cabin,.012f);
}

inline void inspection(Builder& b){
    const V c(1.287f,.026f,.5f*(bench.z0+bench.z1)-.445f);
    // Captive studs separate the four facing layers of a removable
    // shield. The bare cells sit between the ceramic and the cold plate.
    b.box(c-.116f*y,{.183f,.05f,.507f},nickel,Metal,.022f);
    for(float s:{-1.f,1.f}){
        const V post=c+.413f*s*z;
        b.tube(post-.072f*y,post+.451f*y,.018f,nickel,Metal,10);
        b.tube(post+.451f*y,post+.48f*y,.036f,copper,Metal,8);
    }
    const V colors[]={nickel,copper,porcelain,ash};
    for(int k=0;k<4;++k){
        const V layer=c+.138f*float(k)*y;
        b.box(layer,{.14f,.031f,.445f},colors[k],k<2?int(Metal):int(Cabin),.017f);
        for(float s:{-1.f,1.f}){
            const V collar=layer+.413f*s*z;
            b.tube(collar-.037f*y,collar+.036f*y,.026f,black,Cabin,8);
        }
    }
    for(int i=-5;i<=5;++i){
        const V p=c+.207f*y-.141f*x+.061f*float(i)*z;
        b.tube(p+.18f*x,p,.030f,nickel,Metal,6);
        b.tube(p,p-.002f*x,.022f,black,Cabin,6);
    }
    // Open inspection light on an articulated boom. No opaque lens
    // crosses the sightline from the aisle to the cutaway.
    const V pivot=c+.615f*y+.263f*z+.104f*x;
    const V elbow=pivot-.274f*x;
    const V centre=c+.201f*y-.238f*x;
    const V axis=glm::normalize(-x+.19f*y);
    b.tube(pivot+.055f*x,pivot-.053f*x,.083f,nickel,Metal,16);
    b.beam(pivot,elbow,.031f,.038f,copper,Metal,.012f);
    b.beam(elbow,centre+.233f*y+.113f*z+.044f*x,.029f,.028f,nickel,Metal,.01f);
    b.tube(elbow-.05f*x,elbow+.05f*x,.067f,ash,Cabin,16);
    b.ring(centre,axis,.261f,.022f,nickel,Metal);
    b.ring(centre+.012f*axis,axis,.239f,.009f,warm,Lamp);
    // The matching cold-side heat exchanger has paired headers and
    // alternating copper returns around the cooling fins.
    const V core(1.274f,.321f,c.z+1.103f);
    b.box(core+.106f*x,{.057f,.45f,.489f},slate,Cabin,.046f);
    for(int i=-6;i<=6;++i)
        b.box(core+.062f*float(i)*z,{.068f,.286f,.018f},nickel,Metal,.011f);
    for(float s:{-1.f,1.f}){
        const V header=core+.314f*s*y-.036f*x;
        b.tube(header-.424f*z,header+.424f*z,.052f,black,Cabin,12);
        for(float t:{-1.f,1.f}){
            const V end=header+.399f*t*z;
            b.tube(end-.018f*z,end+.018f*z,.062f,nickel,Metal,12);
        }
    }
    for(int i=-2;i<=2;++i){
        const V pipe=core+.156f*float(i)*z-.114f*x;
        b.tube(pipe-.313f*y,pipe+.313f*y,.022f,copper,Metal,10);
        for(float s:{-1.f,1.f}){
            const V end=pipe+.313f*s*y;
            b.tube(end-.021f*x,end+.079f*x,.028f,copper,Metal,10);
        }
    }
}
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    using namespace detail;
    rib(b,samples.z0+.056f);
    rib(b,samples.z1-.056f);
    cabinet(b,samples,-1);
    cabinet(b,bench,1);
    carousel(b);
    inspection(b);
}
}
