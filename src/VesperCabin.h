#pragma once
#include "CombatDeck.h"
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"

namespace VesperCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V ink(.012f,.028f,.052f),slate(.073f,.148f,.207f),alloy(.34f,.44f,.52f),
            pearl(.75f,.84f,.865f),blue(.024f,.36f,.52f),copper(.93f,.323f,.067f),
            aqua(.105f,1.06f,1.32f),warm(1.16f,.52f,.155f);
constexpr auto bay=CombatDeck::capacitor;
constexpr float centre=(bay.z0+bay.z1)*.5f,span=(bay.z1-bay.z0)*.5f;
constexpr float deck=ExplorerCabin::deck;

// The two banks share the docking lift's centreline. Roll the armour
// back into the wall at each end, recessing a pocket for the three cells.
inline void Bank(Builder& b,float side){
    struct Section {float height,projection;V colour;int material=Cabin;};
    constexpr Section ribs[]{
        {deck,.78f,ink},{-.934f,.78f,blue},{-.882f,.96f,aqua,Lamp},
        {-.865f,.96f,ink},{-.81f,1,slate},{-.36f,1,alloy,Metal},
        {-.304f,.97f,pearl},{-.218f,.97f,ink},{-.169f,.88f,alloy},
        {-.166f,.21f,ink},{.755f,.21f,alloy},{.759f,.87f,ink},
        {.81f,.98f,blue},{.86f,1,pearl},{1.105f,1,slate},
        {1.145f,.944f,ink},{1.25f,.944f,alloy},{1.40f,1,slate}
    };
    constexpr int steps=20;
    for(int i=0;i<steps;++i){
        auto point=[&](int j,const Section& r){
            const float a=(j/float(steps)-.5f)*3.14159265f;
            const float wall=bay.x1-.21f*glm::smoothstep(1.1f,1.40f,r.height);
            return V(side*glm::mix(wall,bay.x0,r.projection*std::cos(a)),r.height,
                     centre+span*std::sin(a));
        };
        for(unsigned j=1;j<std::size(ribs);++j){
            const auto &low=ribs[j-1],&high=ribs[j];
            const int a=side>0?i:i+1,c=side>0?i+1:i;
            b.quad(point(a,low),point(c,low),point(c,high),point(a,high),low.colour,low.material);
        }
        const auto& top=ribs[std::size(ribs)-1];
        V a=point(i,top),c=point(i+1,top);
        if(side<0)std::swap(a,c);
        b.tri({side*1.30f,top.height,centre},a,c,slate,Cabin);
    }
    for(int j=-1;j<=1;++j){
        const float z=centre+j*.318f;
        auto cell=[&](float y){return V(side*(bay.x0+.17f+.037f*std::abs(j)),y,z);};
        // Narrow ceramic core, two copper windings and insulated clamps.
        b.tube(cell(-.176f),cell(.766f),.099f,blue,Cabin,16);
        for(float s:{-1.f,1.f}){
            auto end=[&](float h){return cell(.295f+s*h);};
            b.cone(end(.33f),end(.467f),.124f,.142f,slate,Metal,16);
            b.tube(end(.347f),end(.375f),.136f,pearl,Cabin,16);
            b.tube(end(.310f),end(.335f),.116f,aqua,Lamp,16);
            for(int k=0;k<5;++k){
                const float t=.066f+k*.047f;
                b.tube(end(t),end(t+.031f),.115f,copper,Metal,16);
            }
        }
        b.tube(cell(.246f),cell(.344f),.123f,ink,Cabin,16);
        b.tube(cell(.285f),cell(.305f),.126f,aqua,Lamp,16);
    }
    // Tie the impact guards into both armoured lips of the pocket.
    for(float end:{-1.f,1.f}){
        const V foot(side*(bay.x0+.250f),-.21f,centre+end*.52f);
        b.tube(foot,foot+V(0,1.01f,0),.04f,alloy,Metal,10);
        b.tube(foot+V(0,.18f,0),foot+V(0,.74f,0),.047f,ink,Cabin,10);
    }
}

inline void Crown(Builder& b){
    // Raise the fore and aft quadrants into the pressure vault. Both
    // lateral sides land on the capacitor banks above the hand rails.
    constexpr int steps=56;
    auto at=[](int i,float r,float offset){
        const float a=(i%steps)*6.28318531f/steps;
        const float x=r*std::cos(a);
        return V(x,1.563f-.19f*x*x+offset,centre+r*std::sin(a));
    };
    for(int i=0;i<steps;++i){
        auto band=[&](float r,float h,float t,float k,V tint,int mat=Cabin){
            b.quad(at(i,r,h),at(i,t,k),at(i+1,t,k),at(i+1,r,h),tint,mat);
        };
        band(.7f,.174f,.7f,.014f,ink);
        band(.7f,.014f,.747f,-.026f,alloy,Metal);
        band(.747f,-.026f,.779f,-.026f,i%7==0?ink:aqua,Lamp);
        band(.779f,-.026f,.887f,-.031f,i%7==0?alloy:slate);
        band(.887f,-.031f,.911f,-.029f,i%7==0?warm:blue,i%7==0?Lamp:Cabin);
        band(.911f,-.029f,1.028f,.013f,pearl);
        band(1.028f,.013f,1.064f,.057f,slate);
        band(1.064f,.057f,1.064f,.169f,ink);
    }
}

// Leave the full rectangular shaft, the sliding leaves and their
// illuminated sill clear. Rounded corners continue the overhead circle.
inline void Sill(Builder& b){
    constexpr int corners=4,steps=8;
    auto at=[](int i,float r,float y){
        i%=corners*(steps+1);
        const int corner=i/(steps+1);
        const float a=(corner+(i%(steps+1))/float(steps))*1.57079633f;
        return V((corner==0 || corner==3?.60f:-.60f)+r*std::cos(a),deck+y,
                 centre+(corner<2?.77f:-.77f)+r*std::sin(a));
    };
    for(int i=0;i<corners*(steps+1);++i){
        auto band=[&](float r,float h,float t,float k,V colour,int mat=Cabin){
            b.quad(at(i,r,h),at(i+1,r,h),at(i+1,t,k),at(i,t,k),colour,mat);
        };
        const bool arc=i%(steps+1)!=steps;
        band(.238f,.012f,.262f,.028f,alloy);
        band(.262f,.028f,.292f,.028f,arc?warm:aqua,Lamp);
        band(.292f,.028f,.364f,.028f,ink);
        band(.364f,.028f,.382f,.012f,slate);
    }
}
}

inline void Append(Fleet::Builder& b){
    for(float s:{-1.f,1.f})detail::Bank(b,s);
    detail::Crown(b);
    detail::Sill(b);
}
}
