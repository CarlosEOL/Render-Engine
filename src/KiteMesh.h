#pragma once
#include "LightFleetParts.h"
#include "KiteCabin.h"

namespace KiteMesh {
using Fleet::Builder;
using V=glm::vec3;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::steel;
inline constexpr V bone(.91f,.88f,.80f),orange(1.f,.216f,.039f),blue(.021f,.074f,.15f),
                   mint(.19f,1.03f,.87f),silver(.54f,.59f,.64f);

inline void Duct(Builder& b,float s){
    using ExplorerNozzles::detail::Shell;
    const auto lift=ExplorerNozzles::kiteLift[s>0];
    const ExplorerNozzles::Jet lip{{s*Kite::axis,0,Kite::z},{0,1,0},Kite::radius};
    const int segments=b.detail?56:20;
    // Rounded impact rail outside, refractory lining inside. The outer
    // belt is split fore and aft for the two transverse thrusters.
    Shell(b.vertices,lip,segments,{
        {1.55f,-.38f,graphite},{1.68f,-.374f,steel},{1.79f,-.286f,blue,Enamel},
        {1.866f,-.125f,blue,Enamel},{Kite::radius,.075f,orange,Enamel},
        {Kite::radius,.347f,bone,Enamel},{1.837f,.507f,bone,Enamel},
        {1.738f,.637f,orange,Enamel},{1.605f,.704f,orange,Enamel},
        {1.523f,.715f,bone,Enamel},{1.418f,.673f,bone,Enamel},
        {1.358f,.578f,steel},{1.348f,.456f,graphite},{1.353f,.414f,mint,Lamp},
        {1.389f,.192f,blue,Enamel},{1.51f,-.304f,graphite,Thermal},{1.55f,-.38f,steel}});
    // The hot core and the visible plume use the same downward exit.
    Shell(b.vertices,lift,segments,{
        {.41f,-1.15f,blue},{.68f,-.862f,steel},{.792f,-.62f,graphite,Thermal},
        {.814f,-.38f,steel},{.726f,-.30f,graphite},{.747f,-.20f,silver},
        {.786f,-.09f,steel},{.743f,0,graphite},{lift.radius,0,silver},
        {.452f,-.18f,graphite,Thermal},{.375f,-.237f,blue},
        {0,-.265f,{.43f,.83f,1.14f},ExplorerNozzles::liftGlow}},true);
    Shell(b.vertices,lip,segments,{
        {.676f,.12f,steel},{.693f,.225f,graphite},{.654f,.34f,silver},
        {.62f,.397f,blue,Enamel},{.533f,.407f,blue,Enamel},{.494f,.43f,mint,Lamp},
        {.449f,.526f,bone,Enamel},{.305f,.638f,bone,Enamel},{.153f,.671f,orange,Enamel},
        {0,.68f,orange,Enamel}});
    auto p=[&](float r,float h,float a){return V(s*(Kite::axis+r*std::cos(a)),h,Kite::z+r*std::sin(a));};
    const int vanes=b.detail?18:9;
    for(int i=0;i<vanes;++i){
        // Swept stationary guide vanes run from the inner wall to the
        // injector, above the bell. No air intake is needed for EVA.
        const float a=i*glm::two_pi<float>()/vanes;
        const V tint=i%3?steel:silver;
        b.quad(p(.655f,.29f,a),p(.69f,.075f,a+.235f),
               p(1.43f,.11f,a+.396f),p(1.376f,.354f,a+.234f),tint,Metal);
        if(b.detail)b.tube(p(.656f,.29f,a),p(1.374f,.354f,a+.234f),.016f,silver,Metal,6);
    }
    b.oval(Kite::Marker(s),{.055f,.069f,.17f},LightFleetMesh::detail::Nav(s),Lamp);
    if(b.detail)for(int i=0;i<8;++i){
        const float a=i*glm::quarter_pi<float>();
        b.beam(p(1.53f,.719f,a),p(1.606f,.708f,a),.041f,.009f,graphite,Metal);
    }
}

inline void Frame(Builder& b,float s){
    auto p=[&](float x,float y,float z){return V(s*x,y,z);};
    // Inboard rail protects the duct during a close approach. It curves
    // over the shoulder of the aft engine, clear of the exhaust plane.
    Shell(b,s,{
        {-6.60f,3.78f,1.96f,.094f,.18f,orange},{-6.47f,3.76f,1.928f,.135f,.226f,bone},
        {-6.12f,3.70f,1.80f,.189f,.338f,bone},{-5.90f,3.64f,1.58f,.222f,.521f,blue},
        {-5.58f,3.58f,1.30f,.246f,.722f,orange},{-5.43f,3.56f,1.18f,.267f,.760f,bone},
        {-4.91f,3.45f,.86f,.345f,.80f,bone},{-4.04f,3.37f,.63f,.519f,.734f,blue},
        {-3.42f,3.34f,.448f,.608f,.606f,bone},{-3.09f,3.25f,.349f,.665f,.552f,orange},
        {-2.73f,3.14f,.29f,.57f,.470f,blue},{-2.48f,3.13f,.226f,.35f,.428f,blue},
        {-.89f,3.18f,.16f,.28f,.426f,blue},{.59f,3.15f,.18f,.34f,.407f,blue},
        {1.03f,3.13f,.18f,.72f,.476f,bone},{1.34f,3.11f,.147f,.74f,.508f,orange},
        {1.59f,3.05f,.13f,.75f,.514f,bone},{2.04f,3.0f,.132f,.715f,.49f,bone},
        {2.76f,3.20f,.112f,.43f,.438f,blue},{3.38f,3.18f,.055f,.331f,.368f,orange},
        {3.88f,3.13f,-.013f,.295f,.306f,bone},{4.26f,3.08f,-.036f,.24f,.25f,blue}});
    for(float side:{-1.f,1.f}){
        b.beam(p(3.17f,.135f,Kite::z+side*2.32f),p(4.32f,.17f,Kite::z+side*1.53f),
               .32f,.284f,blue,Enamel,.124f);
        b.tube(p(3.33f,.382f,Kite::z+side*2.36f),p(4.24f,.418f,Kite::z+side*1.41f),
               .086f,silver,Metal,12);
    }
    // Twin search optics sit outboard of the reverse jets.
    b.tube(p(3.08f,-.036f,4.24f),p(3.08f,-.036f,4.39f),.218f,graphite,Metal,18);
    b.tube(p(3.08f,-.036f,4.385f),p(3.08f,-.036f,4.411f),.154f,{1.12f,1.22f,1.11f},Lamp,18);
    b.tube(p(3.78f,1.96f,-6.61f),p(3.78f,1.96f,-6.627f),.068f,mint,Lamp);
    if(!b.detail)return;
    // Segmented heat sink in the trough between the tail and main drive.
    for(int i=0;i<7;++i){
        const float z=-4.66f+.151f*i;
        b.beam(p(3.22f,1.55f-.046f*i,z),p(3.622f,1.55f-.046f*i,z+.048f),
               .048f,.031f,graphite,Thermal,.013f);
    }
}

inline void Body(Builder& b){
    for(float s:{-1.f,1.f}){
        Frame(b,s);
        Duct(b,s);
    }
    // Low rescue radar fairing and a short under-chin blister preserve
    // the downward view from the stock flight instruments.
    Shell(b,1,{
        {-4.81f,0,1.615f,1.16f,.096f,blue},{-4.50f,0,1.735f,1.319f,.243f,bone},
        {-3.86f,0,1.80f,1.40f,.334f,orange},{-3.36f,0,1.828f,1.433f,.376f,bone},
        {-2.32f,0,1.84f,1.41f,.415f,bone},{-.46f,0,1.838f,1.313f,.446f,blue},
        {.222f,0,1.76f,1.27f,.397f,blue},{1.11f,0,1.691f,1.232f,.314f,bone},
        {1.83f,0,1.568f,1.12f,.227f,bone},{2.35f,0,1.42f,.914f,.142f,blue}});
    Shell(b,1,{
        {3.17f,0,-.835f,1.14f,.24f,blue},{4.21f,0,-.679f,1.37f,.367f,blue},
        {5.11f,0,-.531f,1.174f,.357f,bone},{5.75f,0,-.47f,.987f,.359f,orange},
        {6.14f,0,-.421f,.891f,.35f,bone},{6.58f,0,-.428f,.73f,.269f,blue},
        {7.04f,0,-.447f,.52f,.214f,graphite},{7.29f,0,-.462f,.332f,.185f,blue},
        {7.4f,0,-.479f,.165f,.119f,blue}});
    if(!b.detail)return;
    for(float s:{-1.f,1.f}){
        b.beam({s*1.02f,2.033f,-3.89f},{s*.932f,2.149f,-2.35f},.045f,.031f,blue,Enamel,.016f);
        b.tube({s*.16f,-.47f,7.29f},{s*.16f,-.47f,7.385f},.066f,mint,Lamp,12);
        for(int i=0;i<3;++i){
            const float z=-2.91f+i*.158f;
            b.beam({s*.16f,2.245f,z},{s*.59f,2.174f,z-.14f},.041f,.025f,orange,Enamel,.012f);
        }
    }
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Builder b{batch,detailed};
    Body(b);
    if(detailed)KiteCabin::Append(b);
    ExplorerSeats::Append(batch,detailed,true,0);
    const auto start=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Kite,movingGear,false,ExplorerNozzles::kiteSideJets);
    for(auto i=start;i<std::size_t(ramp);++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(Enamel)){
            if(c.r>.8f && c.g<.4f)c=orange;
            else if(c.r>.79f)c=bone;
            else if(c.r>.55f)c=blue;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=bone;
            else if(c==V(.16f,.23f,.28f))c=blue;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=orange;
        }
    }
}
}
