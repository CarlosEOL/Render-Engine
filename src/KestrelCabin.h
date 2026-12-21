#pragma once
#include "CombatDeck.h"
#include "LightFleetParts.h"

namespace KestrelCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using LightFleetMesh::detail::kestrel;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::steel;
using LightFleetMesh::detail::silver;
constexpr float floorY=ExplorerCabin::deck;
constexpr V black(.011f,.019f,.032f),copper(.86f,.35f,.09f),blue(.016f,.106f,.18f);

// The worktop rolls around both ends of the power pack. Align the outer
// bumper with the walk boundary and recess the drawers behind its lip.
inline void counter(Builder& b,const CombatDeck::Bay& bay){
    auto edge=[&](int k,float y,float inset){
        constexpr float r=.176f;
        k%=24;
        const float a=1.57079633f*(k/6+(k%6)*.2f);
        return V((k<6 || k>=18?bay.x1-r:bay.x0+r)+(r-inset)*std::cos(a),y,
                 (k<12?bay.z1-r:bay.z0+r)+(r-inset)*std::sin(a));
    };
    for(int i=0;i<24;++i){
        auto course=[&](float y,float u,float next,float v,V color,int mat=Cabin){
            b.quad(edge(i,y,u),edge(i,next,v),edge(i+1,next,v),edge(i+1,y,u),color,mat);
        };
        course(floorY,.135f,-.86f,.135f,graphite);
        course(-.86f,.135f,-.802f,.054f,steel,Metal);
        course(-.802f,.054f,-.158f,.054f,kestrel.hull);
        course(-.158f,.054f,-.101f,0,black);
        course(-.101f,0,-.085f,0,kestrel.light,Lamp);
        course(-.085f,0,-.046f,0,steel,Metal);
        course(-.046f,0,.004f,.049f,kestrel.trim);
        course(.004f,.049f,.004f,.114f,kestrel.trim);
        course(.004f,.114f,0,.120f,black);
        b.tri({(bay.x0+bay.x1)*.5f,0,(bay.z0+bay.z1)*.5f},edge(i+1,0,.12f),edge(i,0,.12f),graphite,Cabin);
    }
}

inline void serviceBench(Builder& b){
    const auto& bay=CombatDeck::rack;
    const float z=(bay.z0+bay.z1)*.5f;
    counter(b,bay);
    // The inclined panel carries a separate safing collar for each gun.
    const V base(bay.x1-.42f,.408f,z),normal(-.96f,.28f,0),rise(.28f,.96f,0);
    const glm::mat3 tilt(-normal,rise,V(0,0,1));
    b.box({bay.x1-.094f,.415f,z},{.094f,.419f,.704f},kestrel.hull,Cabin,.052f);
    b.box(base-normal*.142f,{.142f,.443f,.726f},kestrel.trim,Cabin,.046f,tilt);
    b.box(base,{.022f,.384f,.682f},black,Cabin,.021f,tilt);
    for(float side:{-1.f,1.f}){
        const V hub=base+V(0,0,side*.323f);
        b.cone(hub+normal*.021f,hub+normal*.086f,.266f,.231f,steel,Metal,24);
        b.tube(hub+normal*.086f,hub+normal*.102f,.209f,blue,Cabin,24);
        b.ring(hub+normal*.088f,normal,.197f,.018f,copper,Metal);
        b.ring(hub+normal*.108f,normal,.138f,.011f,kestrel.light,Lamp);
        b.cone(hub+normal*.101f,hub+normal*.158f,.111f,.093f,graphite,Metal,12);
        b.box(hub+normal*.167f,{.015f,.022f,.076f},kestrel.band,Cabin,.009f,tilt);
        for(int j=-2;j<=2;++j)
            b.box(hub+normal*.024f+rise*.312f+V(0,0,.10f*j),{.006f,.018f,.039f},
                  j<1?kestrel.light:blue,Lamp);

        // Locking drawer banks on the aisle side. The aft end exposes
        // the cooling ribs, visible from the bottom of the ramp.
        for(int row=0;row<3;++row){
            const V lid(bay.x0+.044f,-.268f-.202f*row,z+side*.361f);
            b.box(lid,{.018f,.093f,.343f},row==0?steel:graphite,Cabin,.015f);
            b.box(lid+V(-.024f,.035f,0),{.010f,.017f,.152f},silver,Metal,.007f);
            b.box(lid+V(-.019f,-.036f,-.254f),{.006f,.011f,.033f},copper,Cabin);
        }
    }
    const V grille((bay.x0+bay.x1)*.5f,-.491f,bay.z0+.046f);
    b.box(grille,{.47f,.271f,.021f},graphite,Cabin,.018f);
    for(int i=-4;i<=4;++i)
        b.box(grille+V(0,i*.054f,-.024f),{.357f,.010f,.012f},steel,Metal);
    for(float side:{-1.f,1.f})
        b.box(grille+V(side*.41f,0,-.024f),{.016f,.188f,.009f},kestrel.band,Cabin);
    // Twin rows of breaker toggles behind a raised edge guard.
    b.box({bay.x0+.405f,.016f,z},{.206f,.018f,.633f},black,Cabin,.015f);
    for(int i=0;i<8;++i){
        const float t=z-.525f+i*.15f;
        b.box({bay.x0+.31f,.057f,t},{.051f,.027f,.041f},i<2?kestrel.band:silver,Cabin,.015f);
        b.box({bay.x0+.493f,.036f,t},{.057f,.01f,.031f},i==1?copper:kestrel.light,Lamp);
    }
}

inline void locker(Builder& b){
    const auto& bay=CombatDeck::cabinet;
    const float z=(bay.z0+bay.z1)*.5f,span=(bay.z1-bay.z0)*.5f;
    const float x=(bay.x0+bay.x1)*.5f,w=(bay.x1-bay.x0)*.5f;
    b.box({bay.x0+.075f,0,z},{.075f,-floorY,span-.024f},black,Cabin,.046f);
    b.box({x,floorY+.277f,z},{w,.277f,span},graphite,Cabin,.057f);
    b.box({x,1.00f,z},{w,.120f,span},kestrel.hull,Cabin,.062f);
    for(float s:{-1.f,1.f}){
        b.box({x,.19f,z+s*(span-.057f)},{w,.807f,.057f},kestrel.trim,Cabin,.05f);
        b.box({bay.x1-.017f,.15f,z+s*(span-.057f)},{.017f,.526f,.018f},copper,Metal);
    }
    // Three removable coolant bottles share a manifold at the top.
    for(int i=-1;i<=1;++i){
        const auto point=[&](float y){return V(bay.x1-.17f,y,z+i*.375f);};
        b.tube(point(-.52f),point(.912f),.072f,steel,Metal,12);
        b.cone(point(-.471f),point(-.405f),.082f,.14f,steel,Metal,14);
        b.tube(point(-.405f),point(.634f),.14f,i?blue:kestrel.hull,Cabin,14);
        b.cone(point(.634f),point(.788f),.14f,.086f,steel,Metal,14);
        for(float y:{-.301f,.522f})b.tube(point(y),point(y+.053f),.152f,silver,Metal,14);
        b.box(point(.11f)+V(.142f,0,0),{.008f,.227f,.021f},kestrel.light,Lamp);
    }
}

inline void lane(Builder& b){
    auto point=[&](float z,float x){
        return V(x+CombatDeck::InterceptorLane(z),floorY+.021f,z);
    };
    for(int i=0;i<32;++i){
        const float z=-4.44f+i*.15f;
        auto strip=[&](float x0,float x1,V tint,int mat){
            b.quad(point(z,x0),point(z+.15f,x0),point(z+.15f,x1),point(z,x1),tint,mat);
        };
        strip(-.409f,.409f,graphite,Cabin);
        for(float s:{-1.f,1.f}){
            const float x=s*.428f;
            strip(x-.019f,x+.019f,i%5==4?black:kestrel.light,Lamp);
        }
    }
}
}

inline void Append(Fleet::Builder& b){
    detail::serviceBench(b);
    detail::locker(b);
    detail::lane(b);
}
}
