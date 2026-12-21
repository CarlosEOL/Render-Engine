#pragma once
#include "ExplorerMesh.h"
#include "FighterMesh.h"
#include "VehicleBuilder.h"
#include "WayfarerLift.h"

// These airframes share an unscaled pressure cell, telescoping
// hatch, landing gear and working nozzles. The aft datum stays at z=-10.8.
namespace LightFleetMesh {
using V=glm::vec3;
inline constexpr V Collector(float side){return {side*6.5f,-.14f,28.f};}

namespace detail {
using namespace AstronautMesh;
using ExplorerMesh::Cabin;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using Fleet::Builder;
inline constexpr V graphite(.038f,.058f,.084f),steel(.206f,.275f,.336f),silver(.51f,.59f,.65f);
inline constexpr V Nav(float s){return s>0?V(1.44f,.04f,.01f):V(.08f,1.38f,.58f);}
struct Scheme { V hull,trim,band,light,liner; };
inline constexpr Scheme wren{{.975f,.482f,.041f},{.92f,.86f,.69f},{.095f,.16f,.18f},
                             {.23f,1.16f,.96f},{.76f,.74f,.60f}};
inline constexpr Scheme petrel{{.045f,.176f,.447f},{.837f,.91f,.98f},{.98f,.148f,.044f},
                               {.295f,.88f,1.3f},{.63f,.77f,.89f}};
inline constexpr Scheme manta{{.076f,.276f,.252f},{.74f,.74f,.637f},{.973f,.356f,.048f},
                              {1.34f,.761f,.18f},{.36f,.51f,.47f}};
inline constexpr Scheme kestrel{{.51f,.036f,.055f},{.914f,.87f,.739f},{.925f,.347f,.123f},
                                {.32f,1.04f,1.57f},{.42f,.48f,.518f}};
inline constexpr Scheme albatross{{.864f,.846f,.744f},{.041f,.064f,.218f},{.978f,.566f,.069f},
                                  {.394f,1.04f,1.37f},{.725f,.715f,.626f}};

// A rounded rectangular section leaves a flat crown for the vent galleries.
// Independent offsets let a guard, boom or fairing curve around an engine.
struct Rib {float z,x,y,w,h;V colour;};
inline void Shell(Builder& b,float side,std::initializer_list<Rib> ribs){
    const int steps=b.detail?6:2;
    const int count=4*(steps+1);
    auto profile=[&](int j){
        j=(side<0?count-j:j)%count;
        const int quadrant=j/(steps+1);
        const float a=1.57079633f*(j%(steps+1))/steps;
        const float u=.35f+.65f*std::cos(a),v=.35f+.65f*std::sin(a);
        return quadrant==0?glm::vec2(u,v):quadrant==1?glm::vec2(-v,u):
               quadrant==2?glm::vec2(-u,-v):glm::vec2(v,-u);
    };
    auto front=ribs.end()-1;
    for(int j=0;j<count;++j){
        const auto a=profile(j),c=profile(j+1);
        auto point=[&](const Rib& r,int k){
            const auto uv=k==j?a:c;
            return V(side*(r.x+uv.x*r.w),r.y+uv.y*r.h,r.z);
        };
        const Rib& start=*ribs.begin();
        b.tri({side*start.x,start.y,start.z},point(start,j+1),point(start,j),graphite,Thermal);
        b.tri({side*front->x,front->y,front->z},point(*front,j),point(*front,j+1),front->colour,Enamel);
        for(auto r=ribs.begin();r!=front;++r){
            const auto& next=r[1];
            b.quad(point(*r,j),point(*r,j+1),point(next,j+1),point(next,j),r->colour,Enamel);
        }
    }
}
}
}
