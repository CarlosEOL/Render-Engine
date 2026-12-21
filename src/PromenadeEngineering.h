#pragma once
#include "WayfarerRooms.h"
#include "PromenadeEngineeringLayout.h"

namespace Wayfarer::Engineering {
using V=glm::vec3;
using Rooms::Decor;

inline void Shell(Decor& d,bool drive){
    auto& b=d.b;
    const auto accent=drive?d.ice:d.glow;
    constexpr float height=3.08f;
    for(auto f:{aft,forward,outer,jambA,jambB})d.slab(f,height*.5f,height,d.shell,.042f,d.stone);
    // Recessed strip lighting around a sill-free, two-person entrance.
    d.box(3.12f,2.856f,21.55f,.22f,.448f,2.22f,d.teal,.054f,d.stone);
    d.box(3.12f,2.611f,21.55f,.27f,.042f,2.22f,d.gold,.009f,d.metal);
    for(float s:{-1.f,1.f}){
        const float edge=21.55f+s*1.11f;
        d.box(3.12f,1.161f,edge,.245f,2.322f,.075f,d.ink,.021f,d.metal);
        d.box(3.12f,1.158f,edge-s*.042f,.153f,2.308f,.012f,accent,0,d.lamp);
        auto prev=d.at(3.12f,2.31f,edge);
        for(int j=1;j<=6;++j){
            const float t=glm::half_pi<float>()*j/6;
            const auto next=d.at(3.12f,2.31f+.305f*std::sin(t),edge-s*.305f*(1-std::cos(t)));
            b.beam(prev,next,.122f,.036f,d.gold,d.metal);
            prev=next;
        }
        d.box(3.125f,.013f,21.55f+s*.89f,.63f,.013f,.047f,accent,0,d.lamp);
        d.box(3.001f,1.47f,21.55f+s*1.874f,.037f,2.59f,1.14f,d.teal,.016f,d.stone);
        d.box(2.972f,2.728f,21.55f+s*1.874f,.03f,.051f,1.09f,d.gold,.013f,d.metal);
        if(b.detail)for(int j=0;j<6;++j)
            d.box(2.972f,.367f+.082f*j,21.55f+s*1.874f,.032f,.034f,.86f,d.ink,0,d.metal);
    }
    d.box(5.865f,3.011f,21.55f,5.27f,.137f,5.38f,d.ink,.045f,d.metal);
    d.box(5.865f,.011f,21.55f,5.27f,.016f,5.38f,d.marine,0,d.cloth);
    for(float x:{3.68f,8.16f}){
        d.box(x,2.892f,21.55f,.21f,.111f,5.31f,d.nickel,.016f,d.metal);
        d.box(x,2.823f,21.55f,.111f,.028f,5.13f,d.glow,0,d.lamp);
        d.box(x,.022f,21.55f,.033f,.007f,5.31f,d.gold,0,d.metal);
    }
    if(!b.detail)return;
    for(int i=0;i<4;++i){
        const float x=3.892f+1.318f*i;
        d.box(x,1.493f,24.208f,1.265f,2.825f,.064f,d.teal,.028f,d.stone);
        d.box(x,1.522f,24.159f,1.152f,2.6f,.044f,d.shell,.017f,d.stone);
        d.box(x,2.66f,24.127f,.85f,.027f,.024f,accent,0,d.lamp);
        d.box(x+.418f,1.28f,24.112f,.039f,.393f,.054f,d.gold,.015f,d.metal);
    }
}

inline void Drive(Decor& d){
    auto& b=d.b;
    // The recessed display faces +Z and stays clear of the coolant run.
    d.box(console.x,1.53f,18.904f,1.81f,1.11f,.091f,d.marine,.038f,d.metal);
    d.box(console.x,1.53f,18.956f,1.57f,.89f,.013f,d.ink,0,23);
    d.slab(console,.875f,.113f,d.nickel,.035f,d.metal);
    d.box(console.x,.847f,19.17f,1.7f,.033f,.017f,d.ice,0,d.lamp);
    // Nested field coils around a sealed ceramic bore, with a rigid outer
    // cage and a raised service ring. Keep all feed lines above head height.
    const auto axis=d.at(core.x,0,core.y);
    const V up(0,1,0);
    auto disk=[&](float bottom,float top,float r,V tint,int mat){
        b.tube(axis+bottom*up,axis+top*up,r,tint,mat,b.detail?36:14);
    };
    disk(.019f,.16f,radius,d.ink,d.metal);
    disk(.16f,.222f,1.115f,d.gold,d.metal);
    disk(.222f,.35f,1.04f,d.nickel,d.metal);
    disk(.35f,2.535f,.403f,d.teal,23);
    for(float h:{.35f,2.245f}){
        disk(h,h+.224f,.811f,d.marine,d.metal);
        disk(h+.224f,h+.272f,.804f,d.ice,d.lamp);
    }
    disk(2.517f,2.938f,.64f,d.nickel,d.metal);
    for(int j=0;j<7;++j){
        const float h=.73f+j*.229f;
        const float r=.648f+.097f*std::sin(j*glm::pi<float>()/6);
        b.ring(axis+h*up,up,r,.071f,d.gold,d.metal);
        disk(h-.077f,h+.077f,.418f,d.ice,d.lamp);
        if(b.detail)b.ring(axis+h*up,up,r+.057f,.021f,d.ink,d.metal);
    }
    for(int j=0;j<6;++j){
        const float t=glm::pi<float>()*j/3.f;
        const V out(std::cos(t),0,std::sin(t));
        auto strut=[&](float h,float r){return axis+r*out+h*up;};
        b.beam(strut(.328f,.903f),strut(2.328f,.956f),.055f,.058f,d.nickel,d.metal);
        b.beam(strut(2.31f,.956f),strut(2.65f,.583f),.061f,.056f,d.gold,d.metal);
    }
    b.ring(axis+up*1.02f,up,.93f,.037f,d.nickel,d.metal);
    b.ring(axis+up*2.21f,up,.951f,.048f,d.nickel,d.metal);
    for(float s:{-1.f,1.f}){
        const float x=core.x+.275f*s;
        b.tube(d.at(x,2.746f,18.85f),d.at(x,2.746f,21.66f),.108f,s<0?d.jade:d.gold,d.metal);
        if(b.detail)for(float z:{19.14f,20.2f,21.22f})
            b.tube(d.at(x,2.746f,z),d.at(x,2.746f,z+.091f),.139f,d.ink,d.metal);
    }
}

inline void Workshop(Decor& d){
    auto& b=d.b;
    // Dedicated outboard parts storage leaves the route to the vice open.
    d.slab(rack,1.266f,2.51f,d.marine,.072f,d.metal);
    for(int j=0;j<3;++j){
        const float z=rack.z+(j-1)*1.12f;
        d.box(7.608f,1.313f,z,.068f,2.259f,1.076f,d.nickel,.031f,d.metal);
        d.box(7.552f,1.35f,z+.346f,.062f,.412f,.054f,d.ink,.022f,d.metal);
        d.box(7.569f,2.2f,z,.018f,.036f,.704f,d.glow,0,d.lamp);
    }
    d.slab(bench,.483f,.921f,d.teal,.04f,d.stone);
    d.slab(bench,.97f,.102f,d.nickel,.041f,d.metal);
    d.box(bench.x,1.814f,18.92f,4.19f,1.408f,.118f,d.ink,.027f,d.metal);
    d.box(bench.x,2.556f,19.056f,4.23f,.121f,.394f,d.shell,.041f,d.stone);
    d.box(bench.x,2.487f,19.136f,4.06f,.021f,.105f,d.glow,0,d.lamp);
    for(int i=0;i<4;++i)for(int j=0;j<3;++j){
        const float x=4.45f+i*1.037f,h=.221f+j*.276f;
        d.box(x,h,19.787f,.991f,.248f,.043f,d.walnut,.017f,d.wood);
        d.box(x,h+.066f,19.827f,.58f,.033f,.053f,d.gold,.009f,d.metal);
    }
    // A clamped pump rotor and a graduated rack of ring spanners.
    d.box(6.728f,1.12f,19.4f,.86f,.198f,.526f,d.ink,.06f,d.metal);
    for(float s:{-1.f,1.f})d.box(6.728f+.313f*s,1.291f,19.4f,.134f,.248f,.44f,d.safety,.023f,d.metal);
    b.tube(d.at(6.728f,1.45f,19.211f),d.at(6.728f,1.45f,19.599f),.236f,d.nickel,d.metal);
    b.ring(d.at(6.728f,1.45f,19.605f),V(0,0,1),.165f,.035f,d.gold,d.metal);
    if(!b.detail)return;
    for(int i=0;i<8;++i){
        const float x=4.246f+i*.22f,r=.061f+.003f*i;
        const auto hook=d.at(x,2.266f,19.042f);
        b.tube(hook-V(0,r,.081f),hook+V(0,-r,.033f),.023f,d.gold,d.metal,8);
        b.ring(hook,V(0,0,1),r,.022f,d.nickel,d.metal);
        d.box(x,1.996f-.031f*i,19.042f,.047f,.423f+.062f*i,.036f,d.nickel,.014f,d.metal);
        d.box(x,1.839f-.062f*i,19.042f,.073f,.207f,.057f,d.safety,.019f,d.hide);
    }
}

inline void Build(Fleet::Builder& b,bool night){
    for(float side:{-1.f,1.f}){
        Decor d{b,side,night};
        Shell(d,side>0);
        if(side>0)Drive(d);
        else Workshop(d);
    }
}
}
