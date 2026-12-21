#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include <glm/gtc/constants.hpp>

namespace CirrusCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Cabin;
using ExplorerMesh::Windscreen;
constexpr V x(1,0,0),y(0,1,0),z(0,0,1);
constexpr V ice(.80f,.88f,.94f),indigo(.033f,.062f,.16f),rubber(.011f,.022f,.04f);
constexpr V alloy(.395f,.51f,.60f),gold(1.f,.616f,.028f),aqua(.13f,.81f,1.14f);
constexpr auto tunnel=ExplorerCabin::cirrusTunnel,probes=ExplorerCabin::cirrusProbes;

// The two backplates cover the original service rails. Rolled edges
// follow the locker corners and stop just below the cabin's light cove.
inline void cradle(Builder& b,CombatDeck::Bay bay,float s){
    const float centre=(bay.z0+bay.z1)*.5f;
    const float extent=(bay.z1-bay.z0)*.5f-.012f;
    auto edge=[&](int index,float depth,float inset){
        int i=(s>0?index:24-index)%24;
        const float a=glm::half_pi<float>()*(i/6+.2f*(i%6));
        const float r=.18f-inset;
        return V(s*depth,(i<12?.837f:-.837f)+r*std::sin(a),
                 centre+(i<6 || i>=18?1.f:-1.f)*(extent-.18f)+r*std::cos(a));
    };
    for(int i=0;i<24;++i){
        auto skin=[&](float d,float u,float e,float v,V tint,int finish=Cabin){
            b.quad(edge(i,d,u),edge(i+1,d,u),edge(i+1,e,v),edge(i,e,v),tint,finish);
        };
        skin(1.522f,0,1.393f,0,ice);
        skin(1.393f,0,1.37f,.028f,ice);
        skin(1.37f,.028f,1.37f,.05f,gold);
        skin(1.37f,.05f,1.382f,.062f,indigo);
        skin(1.382f,.062f,1.431f,.092f,alloy,Metal);
        b.tri({s*1.431f,0,centre},edge(i,1.431f,.092f),edge(i+1,1.431f,.092f),indigo,Cabin);
    }
}

// Calibration section. Only the front half of the tube is glazed. A
// cambered foil on a transverse shaft carries three fine trailing tufts.
inline void flume(Builder& b){
    const V c(1.156f,.335f,(tunnel.z0+tunnel.z1)*.5f);
    auto at=[&](float length){return c+z*length;};
    for(int i=0;i<28;++i){
        auto radial=[](int j){const V v=Builder::circle(j,28);return v.x*x+v.y*y;};
        const V u=radial(i),v=radial(i+1);
        const bool front=i>=7 && i<21;
        const auto tint=front?V(.08f,.22f,.31f):rubber;
        auto corner=[&](float t,V n){b.vertex(at(t)+.243f*n,front?n:-n,tint,front?Windscreen:Cabin);};
        corner(-.642f,u);corner(-.642f,v);corner(.642f,v);
        corner(-.642f,u);corner(.642f,v);corner(.642f,u);
    }
    for(float s:{-1.f,1.f}){
        auto ring=[&](float t){return at(t*s);};
        b.cone(ring(.641f),ring(.72f),.26f,.261f,alloy,Metal,28);
        b.cone(ring(.72f),ring(.87f),.264f,.195f,ice,Cabin,28);
        b.tube(ring(.87f),ring(.936f),.193f,gold,Cabin,20);
        b.cone(ring(.936f),ring(1.068f),.194f,.16f,indigo,Cabin,20);
        b.box(ring(.995f)+.058f*x,{.218f,.327f,.091f},alloy,Metal,.052f);
        b.box(ring(.995f)-.164f*x,{.009f,.143f,.034f},rubber,Cabin);
        b.box(ring(.995f)-.174f*x,{.004f,.095f,.013f},aqua,Lamp);
        b.tube(ring(-.64f)+s*.244f*y,ring(.64f)+s*.244f*y,.016f,alloy,Metal,8);
    }
    const V hub=c-.116f*z;
    b.tube(hub+.27f*x,hub-.194f*x,.029f,alloy,Metal,10);
    auto foil=[&](float t,float side,float span){
        const float camber=.052f*4.f*t*(1.f-t)-.052f*t;
        const float thickness=.094f*std::sqrt(t)*(1.f-t)+.003f;
        return c+span*.164f*x+(camber+side*thickness)*y+(.585f*t-.30f)*z;
    };
    for(int i=0;i<16;++i){
        const float a=i/16.f,d=(i+1)/16.f;
        for(float s:{-1.f,1.f}){
            b.quad(foil(a,s,-s),foil(d,s,-s),foil(d,s,s),foil(a,s,s),gold,Cabin);
            b.quad(foil(a,s,s),foil(d,s,s),foil(d,-s,s),foil(a,-s,s),ice,Cabin);
        }
    }
    for(float t:{0.f,1.f})
        b.quad(foil(t,1,1),foil(t,1,-1),foil(t,-1,-1),foil(t,-1,1),gold,Cabin);
    for(float t:{-.85f,0.f,.85f}){
        V a=foil(.96f,1,t);
        for(int i=1;i<=6;++i){
            V p=a+z*.046f+y*(.011f*std::sin(1.41f*i+t)-.006f);
            b.beam(a,p,.007f,.003f,aqua,Lamp);
            a=p;
        }
    }
    // A pressure tap manifold occupies the underside of the test bench.
    const V base=c-.834f*y+.057f*x;
    b.box(base,{.214f,.36f,1.025f},ice,Cabin,.091f);
    b.box(base-.202f*x,{.024f,.268f,.911f},indigo,Cabin,.024f);
    for(int j=-4;j<=4;++j){
        const V tap=base-.236f*x+.184f*float(j)*z;
        b.box(tap,{.026f,.202f,.05f},rubber,Cabin,.018f);
        b.tube(tap-.139f*y,tap+.139f*y,.026f,alloy,Metal,8);
        for(float s:{-1.f,1.f})b.tube(tap+s*.119f*y,tap+s*.166f*y,.036f,gold,Cabin,8);
    }
    const V handle(tunnel.x0+.024f,-.164f,c.z);
    for(float s:{-1.f,1.f}){
        const V end=handle+s*.889f*z;
        b.tube(end,end+.346f*x,.024f,alloy,Metal,10);
    }
    b.tube(handle-.906f*z,handle+.906f*z,.024f,gold,Cabin,12);
}

// Stowed dropsondes. The pointed sampling ends sit in padded sockets.
// A folded stabiliser crown protects each instrument's antenna.
inline void sondes(Builder& b){
    const float mid=probes.z0+.814f;
    for(float h:{-.414f,.383f})
        b.box({-1.396f,h,mid},{.061f,.068f,.677f},alloy,Metal,.026f);
    for(int i=-1;i<=1;++i){
        const V c(-1.232f,0,mid+.422f*i);
        auto level=[&](float h){return c+y*h;};
        b.tube(level(-.575f),level(.495f),.115f,ice,Cabin,18);
        b.cone(level(-.763f),level(-.575f),.048f,.115f,gold,Cabin,18);
        b.tube(level(.495f),level(.677f),.104f,alloy,Metal,14);
        b.cone(level(.677f),level(.798f),.088f,.02f,rubber,Cabin,12);
        b.box(level(-.796f)-.068f*x,{.159f,.086f,.15f},alloy,Metal,.046f);
        for(int k=0;k<4;++k){
            const V wing=Builder::circle(k,4);
            const V dir=wing.x*x+wing.y*z;
            b.quad(level(.49f)+.097f*dir,level(.56f)+.17f*dir,
                   level(.753f)+.17f*dir,level(.655f)+.097f*dir,gold,Cabin);
        }
        for(float h:{-.414f,.383f}){
            b.tube(level(h-.052f),level(h+.052f),.13f,indigo,Cabin,16);
            b.box(level(h)+.142f*x,{.023f,.045f,.052f},gold,Cabin,.011f);
        }
        b.box(level(.021f)+.114f*x,{.009f,.184f,.048f},rubber,Cabin,.008f);
        for(int k=0;k<=1+i;++k)b.box(level(.139f-k*.036f)+.124f*x,{.002f,.009f,.033f},aqua,Lamp);
    }
    // The release guard sits at the inboard edge of the rack.
    const V rail(probes.x1-.019f,-.21f,mid);
    b.tube(rail-.638f*z,rail+.638f*z,.019f,ice,Cabin,12);
    for(float s:{-1.f,1.f}){
        const auto end=rail+s*.628f*z;
        b.tube(end,end-.44f*x,.019f,alloy,Metal,10);
    }
}

inline void manometer(Builder& b){
    const V c(-1.247f,0,probes.z1-.644f);
    b.box(c-.11f*x,{.082f,.825f,.49f},alloy,Metal,.056f);
    b.box(c-.046f*x,{.023f,.775f,.436f},rubber,Cabin,.02f);
    for(int j=-1;j<=1;++j){
        const V p=c+.055f*x+.272f*float(j)*z;
        const float top=.331f-.128f*float(j);
        for(float s:{-1.f,1.f})
            b.box(p-.04f*x+s*.637f*y,{.11f,.063f,.087f},ice,Cabin,.021f);
        b.tube(p-.578f*y,p+top*y,.032f,j?gold:aqua,j?int(Cabin):int(Lamp),12);
        for(int k=0;k<10;++k){
            const V a=Builder::circle(k,20),d=Builder::circle(k+1,20);
            auto edge=[&](V v,float sign){
                const V n=v.y*x+v.x*z;
                b.vertex(p+.052f*n+sign*.582f*y,n,{.07f,.22f,.36f},Windscreen);
            };
            edge(a,-1);edge(d,-1);edge(d,1);
            edge(a,-1);edge(d,1);edge(a,1);
        }
        for(int k=-10;k<=10;++k){
            const V tick=p-.076f*x+.104f*z+.052f*float(k)*y;
            const auto h=z*(k%5?.016f:.033f);
            b.quad(tick-h,tick-h+.006f*y,tick+h+.006f*y,tick+h,k%5?ice:aqua,k%5?int(Cabin):int(Lamp));
        }
    }
}
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    using namespace detail;
    cradle(b,tunnel,1);
    cradle(b,probes,-1);
    flume(b);
    sondes(b);
    manometer(b);
}
}
