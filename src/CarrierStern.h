#pragma once
#include "CargoDeck.h"
#include "VehicleBuilder.h"
#include "CasinoArt.h"

namespace CarrierStern {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;

struct Finish { V shell,trim,signal; };
inline Finish FinishFor(unsigned variant){
    using namespace Multiplayer;
    switch(variant){
    case VesperaHull:return {{.29,.036,.053},{.92,.34,.12},{1,.58,.32}};
    case MeridianHull:return {{.92,.87,.74},{.84,.56,.21},{1,.83,.56}};
    case ZenithOnyxHull:return {{.045,.065,.091},{.58,.66,.73},{.17,.91,1}};
    case ZenithHull:return {{.72,.79,.82},{.024,.27,.31},{.22,.94,1}};
    case SolsticeHull:return {{.86,.84,.77},{.88,.58,.18},{1,.85,.55}};
    case HalcyonHull:return {{.064,.095,.117},{.81,.35,.16},{.53,.88,1}};
    default:return {{.69,.77,.79},{.97,.23,.066},{.19,.85,1}};
    }
}
inline constexpr V seal(.019,.035,.052),keel(.061,.105,.144),nickel(.37,.46,.51);
inline constexpr float half=CargoDeck::rampWidth*.5f;

// Recessed service tracks and transverse light coves line up with the four
// parking centres. Leave the entire cargo volume below 6.55 m unobstructed.
inline void Hold(Builder& b){
    const V up(0,1,0),glow(.41,.87,1),paint(.96,.39,.094);
    for(float s:{-1.f,1.f}){
        const float x=s*10;
        b.box({x,7.12f,-34.1f},{1.02f,.21f,22.73f},keel,Metal,.13f);
        for(int i=0;i<8;++i){
            const float z=-14.35f-5.65f*i;
            for(float side:{-1.f,1.f}){
                b.box({x+side*.74f,6.875f,z},{.116f,.045f,2.51f},nickel,Metal,.035f);
                b.box({x+side*.74f,6.82f,z},{.075f,.018f,2.27f},glow,Lamp);
            }
            b.box({x,6.88f,z},{.48f,.052f,2.53f},seal,Thermal,.035f);
            if(b.detail)for(int j=-5;j<=5;++j)
                b.box({x,6.817f,z+.42f*j},{.416f,.024f,.047f},nickel,Metal);
        }
        for(int bay=0;bay<2;++bay){
            const float z=-35.76f+(bay?-11.04f:11.04f);
            const char label[]={'0',char('1'+(s>0?0:1)+2*bay),0};
            const V mark(x+3.42f*s,6.9f,z);
            for(float post:{-1.f,1.f})
                b.box(mark+V(1.31f*post,.286f,0),{.056f,.13f,.06f},nickel,Metal);
            b.box(mark,{1.83f,.164f,.132f},keel,Metal,.09f);
            b.box(mark-.172f*up,{1.38f,.022f,.064f},paint,Lamp);
            for(float sign:{-1.f,1.f})
                Fleet::Casino::Lettering(b,label,mark+V(0,.016f,sign*.15f),{sign,0,0},up,.214f,glow,Lamp);
            Fleet::Casino::Lettering(b,label,{x+3.42f*s,CargoDeck::floor+.031f,z},{-1,0,0},{0,0,1},1.47f,paint,Enamel);
        }
    }
}

// A continuous pressed skin wraps the loading leaf. Every successive row
// shares vertices with its neighbour, including the recessed light channel.
// Its perimeter meets the hinge, pocket lips and end caps at zero relief.
inline void Skin(Builder& b,Finish f){
    struct Section { float run,flare,depth; V color; int material; };
    const Section rows[]={
        {.032f,0,0,seal,Thermal},{.38f,0,.32f,keel,Metal},
        {1.46f,.57f,.71f,nickel,Metal},{1.57f,.59f,.87f,f.shell,Enamel},
        {3.67f,1.18f,.97f,f.trim,Metal},{3.79f,1.18f,1.f,seal,Metal},
        {3.97f,1.18f,.25f,keel,Metal},{4.29f,1.18f,.22f,f.signal,Lamp},
        {4.38f,1.18f,.22f,keel,Metal},{4.61f,1.18f,.25f,nickel,Metal},
        {4.76f,1.18f,.94f,f.shell,Enamel},{7.92f,.52f,.56f,f.trim,Metal},
        {8.02f,.51f,.52f,f.shell,Enamel},{9.22f,.04f,.1f,seal,Metal},
        {CargoDeck::leafLength,0,0,seal,Metal}};
    const int n=b.detail?48:20;
    auto point=[](Section a,float u){
        const float v=u*u,run=a.run+a.flare*v;
        const float press=a.depth*(1.f-v*v*v)*(.108f-.010f*run);
        return V(u*half,-.224f+.013f*run-press,-run);
    };
    for(size_t j=1;j<std::size(rows);++j){
        const auto a=rows[j-1],c=rows[j];
        auto normal=[&](float u){
            return glm::normalize(glm::cross(point(c,u)-point(a,u),point(a,u+.001f)-point(a,u-.001f)));
        };
        V p=point(a,-1),q=point(c,-1),m=normal(-1);
        for(int i=1;i<=n;++i){
            const float u=2.f*i/n-1.f;
            const V r=point(c,u),s=point(a,u),k=normal(u);
            const bool end=a.material==Lamp && (i==1 || i==n);
            auto add=[&](V v,V axis){b.vertex(v,axis,end?nickel:a.color,end?Metal:a.material);};
            add(p,m);add(q,m);add(r,k);add(p,m);add(r,k);add(s,k);
            p=s;q=r;m=k;
        }
    }
}

// The rolled header stops just above the arc of the moving tip. Cheeks
// bridge back to the pressure liner outside the full 38 m opening.
inline void Surround(Builder& b,Finish f){
    constexpr float rear=CargoDeck::rear,floor=CargoDeck::floor;
    const float lip=rear-CargoDeck::leafLength*std::sin(CargoDeck::rake);
    const float high=floor+CargoDeck::leafLength*std::cos(CargoDeck::rake);
    for(float s:{-1.f,1.f}){
        auto face=[&](V a,V c,V d,V e,V tint,int mat){
            if(s>0)b.quad(a,c,d,e,tint,mat);
            else b.quad(e,d,c,a,tint,mat);
        };
        // Streamline the return at the tip of the header in plan view.
        auto cap=[&](float u,float y,float dz){
            return V(s*u*20.74f,high+y-.078f*u*u,lip+dz+.27f*u*u);
        };
        const int count=b.detail?20:8;
        for(int i=0;i<count;++i){
            const float l=float(i)/count,r=float(i+1)/count;
            auto lipBand=[&](float y,float z,float h,float dz,V color,int mat){
                face(cap(l,y,z),cap(l,h,dz),cap(r,h,dz),cap(r,y,z),color,mat);
            };
            lipBand(.11f,3.35f,.11f,-.31f,keel,Metal);
            lipBand(.11f,-.31f,.18f,-.43f,seal,Metal);
            lipBand(.18f,-.43f,.24f,-.43f,f.trim,Metal);
            lipBand(.24f,-.43f,.39f,-.38f,f.shell,Enamel);
            lipBand(.39f,-.38f,.57f,.05f,f.shell,Enamel);
            lipBand(.57f,.05f,.76f,4.66f,f.shell,Enamel);
            lipBand(.76f,4.66f,.25f,4.66f,nickel,Metal);
        }
        // Narrow compression seal behind the tip, clear as soon as it turns.
        b.box({s*9.5f,high+.014f,lip+.085f},{9.5f,.142f,.03f},seal,Metal);
        b.box({s*9.5f,high+.086f,lip+.235f},{9.5f,.06f,.156f},keel,Metal);
        for(int i=0;i<12;++i){
            auto point=[&](int j,float width,float dz){
                const float t=j/12.f;
                return V(s*(half+width),glm::mix(floor,high+.10f,t),
                         glm::mix(rear,lip,t)-.24f+dz);
            };
            auto band=[&](float u,float z,float v,float d,V tint,int mat){
                face(point(i,u,z),point(i+1,u,z),point(i+1,v,d),point(i,v,d),tint,mat);
            };
            band(.022f,0,.14f,-.06f,seal,Metal);
            band(.14f,-.06f,.22f,-.06f,f.signal,Lamp);
            band(.22f,-.06f,.31f,-.072f,f.trim,Metal);
            band(.31f,-.072f,1.11f,.03f,f.shell,Enamel);
            band(1.11f,.03f,1.62f,.36f,f.shell,Enamel);
            band(1.62f,.36f,1.88f,.96f,nickel,Metal);
            for(float x:{.022f,1.88f}){
                auto back=[&](int j){auto p=point(j,x,0);p.z=rear+1.41f;return p;};
                const float dz=x<1?0.f:.96f;
                const auto a=point(i,x,dz),c=point(i+1,x,dz);
                if(x<1)face(a,c,back(i+1),back(i),keel,Metal);
                else face(c,a,back(i),back(i+1),keel,Metal);
            }
        }
    }
}
}
