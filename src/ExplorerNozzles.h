#pragma once
#include "AstronautMesh.h"
#include "CombatDeck.h"
#include "LuxuryLayout.h"
#include "VigilWing.h"
#include "Kite.h"
#include "Ibex.h"
#include <array>
#include <cmath>
#include <initializer_list>

// All dimensions are ship-local metres. Both the hard surface and the plume
// renderer start from these same exit planes, including the small control jets.
namespace ExplorerNozzles {
using V=glm::vec3;
struct Jet {V outlet,direction;float radius;};
inline constexpr V direction{0,0,-1},liftDirection{0,-1,0};
inline constexpr float radius=.76f,liftRadius=.34f;
// The flight instruments and outlet cores use the same thrust channels
// in the ship shader, including on stationary parts of a moving hull.
inline constexpr int mainGlow=5,liftGlow=8;
inline constexpr float podX=2.52f;
inline constexpr float PodOffset(unsigned variant){
    return variant==Multiplayer::VigilHull?CombatDeck::wingBay:
           Multiplayer::LuxuryTier(variant)?LuxuryMesh::engineOffset:0.f;
}
inline constexpr Jet OnPod(Jet jet,float offset){
    jet.outlet.x+=jet.outlet.x<0?-offset:offset;
    return jet;
}
inline constexpr V ShipOutlet(Jet jet,unsigned variant){
    // Only the original pod outlets move with the escort's wider cabin.
    // Its wing drives and tip jets are already in hull coordinates.
    if(variant==Multiplayer::VigilHull && jet.outlet.x!=podX && jet.outlet.x!=-podX)return jet.outlet;
    return OnPod(jet,PodOffset(variant)).outlet;
}
inline constexpr V Outlet(float sign){return {sign*podX,.03f,-5.56f};}
// Keep the downward jets clear of the landing feet, including their bevels.
inline constexpr V LiftOutlet(float sign,bool front){return {sign*podX,-1.28f,front?.33f:-2.11f};}
inline constexpr std::array<Jet,2> mainJets{{
    {Outlet(-1),direction,radius},{Outlet(1),direction,radius}
}};
inline constexpr std::array<Jet,4> liftJets{{
    {LiftOutlet(-1,false),liftDirection,liftRadius},{LiftOutlet(-1,true),liftDirection,liftRadius},
    {LiftOutlet(1,false),liftDirection,liftRadius},{LiftOutlet(1,true),liftDirection,liftRadius}
}};
inline constexpr std::array<Jet,2> brakeJets{{
    {{-podX,.03f,3.08f},{0,0,1},.126f},{{podX,.03f,3.08f},{0,0,1},.126f}
}};
inline constexpr std::array<Jet,4> topJets{{
    {{-podX,1.26f,-3.55f},{0,1,0},.115f},{{-podX,1.17f,.055f},{0,1,0},.115f},
    {{ podX,1.26f,-3.55f},{0,1,0},.115f},{{ podX,1.17f,.055f},{0,1,0},.115f}
}};
inline constexpr std::array<Jet,4> sideJets{{
    {{-3.77f,.205f,-2.34f},{-1,0,0},.14f},{{-3.65f,.205f,.34f},{-1,0,0},.14f},
    {{ 3.77f,.205f,-2.34f},{ 1,0,0},.14f},{{ 3.65f,.205f,.34f},{ 1,0,0},.14f}
}};
inline constexpr std::array<Jet,2> vigilDrives{{
    {VigilWing::Outlet(-1),direction,VigilWing::driveRadius},
    {VigilWing::Outlet(1),direction,VigilWing::driveRadius}
}};
inline constexpr std::array<Jet,2> kiteLift{{
    {Kite::Outlet(-1),liftDirection,.62f},{Kite::Outlet(1),liftDirection,.62f}
}};
inline constexpr std::array<Jet,4> ibexLift{{
    {Ibex::Outlet(-1,false),liftDirection,Ibex::liftRadius},{Ibex::Outlet(-1,true),liftDirection,Ibex::liftRadius},
    {Ibex::Outlet( 1,false),liftDirection,Ibex::liftRadius},{Ibex::Outlet( 1,true),liftDirection,Ibex::liftRadius}
}};
inline constexpr std::array<Jet,4> ibexSideJets{{
    {Ibex::Strafe(-1,false),{-1,0,0},.14f},{Ibex::Strafe(-1,true),{-1,0,0},.14f},
    {Ibex::Strafe( 1,false),{ 1,0,0},.14f},{Ibex::Strafe( 1,true),{ 1,0,0},.14f}
}};
// Transverse exhaust goes through the duct rim, clear of the vanes.
inline constexpr std::array<Jet,4> kiteSideJets{{
    {{-7.f,.17f,Kite::z-.42f},{-1,0,0},.14f},{{-7.f,.17f,Kite::z+.42f},{-1,0,0},.14f},
    {{ 7.f,.17f,Kite::z-.42f},{ 1,0,0},.14f},{{ 7.f,.17f,Kite::z+.42f},{ 1,0,0},.14f}
}};
// Vent the roll and strafe jets through the outer wing caps.
inline constexpr std::array<Jet,4> vigilSideJets{{
    {{-14.50f,.44f,-9.18f},{-1,0,0},.14f},{{-14.50f,.44f,-10.38f},{-1,0,0},.14f},
    {{ 14.50f,.44f,-9.18f},{ 1,0,0},.14f},{{ 14.50f,.44f,-10.38f},{ 1,0,0},.14f}
}};

inline constexpr std::array<Jet,4> kingfisherSideJets{{
    {{-17.f,1.13f,-6.4f},{-1,0,0},.14f},{{-17.f,1.13f,-7.5f},{-1,0,0},.14f},
    {{ 17.f,1.13f,-6.4f},{ 1,0,0},.14f},{{ 17.f,1.13f,-7.5f},{ 1,0,0},.14f}
}};

// Nacre's two pairs of transverse nozzles exhaust past the solar rim.
inline constexpr std::array<Jet,4> nacreSideJets{{
    {{-18.f,.90f,1.f},{-1,0,0},.14f},{{-18.f,.66f,3.f},{-1,0,0},.14f},
    {{ 18.f,.90f,1.f},{ 1,0,0},.14f},{{ 18.f,.66f,3.f},{ 1,0,0},.14f}
}};

// The Shrike's outer skid fairings double as transverse thrust blocks.
inline constexpr std::array<Jet,4> shrikeSideJets{{
    {{-7.2f,.17f,-3.10f},{-1,0,0},.14f},{{-7.2f,.21f,-4.90f},{-1,0,0},.14f},
    {{ 7.2f,.17f,-3.10f},{ 1,0,0},.14f},{{ 7.2f,.21f,-4.90f},{ 1,0,0},.14f}
}};

// Carrier flight decks are fixed. Plumes and thrust lights belong on the
// outboard spars of the parent hull, well clear of the crew passage.
inline constexpr std::array<Jet,2> halcyonJets{{
    {{-38.f,10.f,-56.17f},direction,2.48f},
    {{ 38.f,10.f,-56.17f},direction,2.48f}
}};
inline constexpr std::array<Jet,2> solsticeJets{{
    {{-33.f,9.5f,-57.17f},direction,2.4f},
    {{ 33.f,9.5f,-57.17f},direction,2.4f}
}};
inline constexpr std::array<Jet,20> carrierJets{{
    {{-24.8f, 1.2f,-63},direction,2.1f},
    {{ 24.8f, 1.2f,-63},direction,2.1f},
    {{-30.f,  .48f,-61},direction,1.29f},
    {{ 30.f,  .48f,-61},direction,1.29f},
    {{-24.8f,-2.05f,-13},liftDirection,1.4f},
    {{ 24.8f,-2.05f,-13},liftDirection,1.4f},
    {{-24.8f,-2.05f,-29},liftDirection,1.4f},
    {{ 24.8f,-2.05f,-29},liftDirection,1.4f},
    {{-24.8f,-2.05f,-45},liftDirection,1.4f},
    {{ 24.8f,-2.05f,-45},liftDirection,1.4f},
    {{-24.8f, .34f,-6.45f},{0,0,1},.85f},
    {{ 24.8f, .34f,-6.45f},{0,0,1},.85f},
    {{-24.8f,2.22f,-13},{0,1,0},.64f},
    {{ 24.8f,2.22f,-13},{0,1,0},.64f},
    {{-24.8f,2.22f,-29},{0,1,0},.64f},
    {{ 24.8f,2.22f,-29},{0,1,0},.64f},
    {{-27.54f,0,-13},{-1,0,0},.64f},
    {{ 27.54f,0,-13},{ 1,0,0},.64f},
    {{-27.54f,0,-29},{-1,0,0},.64f},
    {{ 27.54f,0,-29},{ 1,0,0},.64f}
}};

// Each Meridian outlet spans three overlapping columns. The two rows
// track the centres of the flattened throats instead of the metal splitter.
inline constexpr float slotOffset=.522f;
inline constexpr auto meridianJets=[]{
    std::array<Jet,40> bank{};
    int i=0;
    for(int k=0;k<4;++k){
        const Jet jet=carrierJets[k];
        for(float side:{-1.f,1.f})for(int j=-1;j<=1;++j)
            bank[i++]={{jet.outlet.x+j*.56f*jet.radius,jet.outlet.y+side*slotOffset*jet.radius,
                        jet.outlet.z-.15f*jet.radius},direction,.396f*jet.radius};
    }
    for(int k=4;k<int(carrierJets.size());++k)bank[i++]=carrierJets[k];
    return bank;
}();

namespace detail {
inline constexpr V ceramic(.69f,.74f,.77f),graphite(.031f,.043f,.057f),steel(.17f,.21f,.26f);
inline constexpr V titanium(.38f,.43f,.50f),bronze(.43f,.245f,.15f),cobalt(.10f,.16f,.25f);
inline constexpr V liner(.08f,.069f,.066f),core(.42f,.79f,1.f),ochre(.98f,.34f,.058f);
struct Ring {float r,z;V tint;int mat=AstronautMesh::Metal;};

// A profile runs down the outer shell, across the machined lip, then back
// inside to the throat. Adjacent strips share positions but have their own
// slant normals so flange edges remain crisp at grazing angles.
inline void Shell(std::vector<AstronautMesh::Vertex>& batch,Jet jet,int sides,
                  std::initializer_list<Ring> profile,bool petals=false){
    const V u=jet.direction.x!=0?V(0,1,0):V(1,0,0),v=glm::cross(jet.direction,u);
    auto radial=[&](int i){
        const float angle=6.283185307f*((i%sides)+.5f)/sides;
        return u*std::cos(angle)+v*std::sin(angle);
    };
    for(int i=0;i<sides;++i){
        const auto a=radial(i),b=radial(i+1);
        const bool seam=petals && i%2!=0;
        for(auto it=profile.begin()+1;it!=profile.end();++it){
            const auto& p=it[-1];
            const auto& q=*it;
            const auto slant=glm::normalize(glm::vec2(q.z-p.z,p.r-q.r));
            const bool shield=petals && p.z>=-.61f && q.r>=jet.radius;
            const auto shade=shield && seam?q.tint*.78f:q.tint;
            const auto vertex=[&](Ring ring,V axis){
                const auto n=shield?glm::normalize(a+b):axis;
                batch.push_back({jet.outlet+ring.z*jet.direction+ring.r*axis,
                    n*slant.x+jet.direction*slant.y,shade,0,float(q.mat)});
            };
            vertex(p,a);vertex(p,b);vertex(q,b);
            if(q.r>0){vertex(q,b);vertex(q,a);vertex(p,a);}
        }
    }
}

inline void Main(std::vector<AstronautMesh::Vertex>& batch,Jet jet,bool detailed){
    if(!detailed){
        Shell(batch,jet,12,{{.94f,-1.27f,steel},{.82f,-.71f,graphite},
            {1.054f,-.12f,steel},{.98f,0,ceramic},{jet.radius,0,titanium},
            {.43f,-.42f,cobalt},{0,-.43f,core,mainGlow}});
        return;
    }
    // Axial datum at the bell mouth. The first ring continues the pod's
    // 36-sided aft taper, including its half-sector angular offset.
    Shell(batch,jet,36,{
        {.94f,-1.27f,steel},{.936f,-1.19f,graphite},{.957f,-1.176f,steel},
        {.957f,-1.11f,titanium},{.898f,-1.086f,steel},{.85f,-.925f,graphite},
        {.902f,-.90f,bronze},{.902f,-.852f,titanium},{.827f,-.821f,steel},
        {.817f,-.71f,graphite},{.883f,-.66f,cobalt},{.88f,-.607f,titanium},
        {1.036f,-.171f,steel},{1.06f,-.134f,titanium},{1.06f,-.112f,ceramic},
        {.99f,-.025f,steel},{.945f,-.008f,ceramic},{.868f,-.018f,graphite},
        {.846f,-.004f,bronze},{.824f,0,titanium},{jet.radius,0,liner},
        {.742f,-.030f,graphite},{.697f,-.135f,liner},{.636f,-.237f,bronze},
        {.56f,-.336f,cobalt},{.47f,-.414f,liner},{.432f,-.438f,titanium},
        {.395f,-.446f,core,mainGlow},{.368f,-.456f,graphite},
        {.345f,-.482f,cobalt},{0,-.497f,core,mainGlow}},true);
    // Individual overlapping heat shields cover the darker backing bell.
    // Raised spines and contrasting retaining tabs remain visible from aft.
    for(int i=0;i<18;++i){
        const auto point=[&](float angle,float r,float z){
            float theta=(i+angle+.25f)*6.283185307f/18;
            return jet.outlet+jet.direction*z+V(std::cos(theta),-std::sin(theta),0)*r;
        };
        const auto strip=[&](float width,float r,float z,float endWidth,float s,float end,V tint){
            auto a=point(.5f-width,r,z),b=point(.5f+width,r,z);
            auto c=point(.5f+endWidth,s,end),d=point(.5f-endWidth,s,end);
            auto n=glm::normalize(glm::cross(b-a,c-a));
            for(auto p:{a,b,c,c,d,a})batch.push_back({p,n,tint,0,AstronautMesh::Metal});
        };
        strip(.395f,.879f,-.632f,.456f,1.086f,-.14f,i%3?steel:titanium);
        strip(.456f,1.086f,-.14f,.42f,1.008f,-.02f,ceramic);
        strip(.42f,1.008f,-.02f,.38f,.931f,-.004f,i%6==0?ochre:titanium);
        strip(.38f,.931f,-.004f,.37f,.894f,-.022f,graphite);
        strip(.104f,.869f,-.668f,.063f,1.069f,-.19f,titanium);
    }
}

inline void Lift(std::vector<AstronautMesh::Vertex>& batch,Jet jet,bool detailed){
    if(detailed){
        Shell(batch,jet,24,{{.46f,-.68f,steel},{.51f,-.26f,graphite},
            {.51f,-.194f,ceramic},{.46f,-.154f,titanium},{.42f,-.142f,graphite},
            {.456f,-.062f,steel},{.455f,-.036f,titanium},{.42f,0,liner},
            {.391f,0,bronze},{jet.radius,0,titanium},{.273f,-.092f,liner},
            {.206f,-.134f,cobalt},{0,-.152f,core,liftGlow}},true);
    }else{
        Shell(batch,jet,8,{{.46f,-.68f,steel},{.445f,-.032f,steel},
            {jet.radius,0,titanium},{0,-.105f,core,liftGlow}});
    }
}

inline void Auxiliary(std::vector<AstronautMesh::Vertex>& batch,Jet jet,bool detailed){
    if(detailed){
        Shell(batch,jet,16,{{.194f,-.315f,steel},{.207f,-.102f,steel},
            {.194f,-.074f,titanium},{.174f,-.054f,graphite},{.181f,-.024f,bronze},
            {.165f,0,titanium},{jet.radius,0,liner},{jet.radius*.64f,-.059f,graphite},
            {0,-.064f,graphite}});
    }else Shell(batch,jet,6,{{.19f,-.315f,steel},{.176f,0,steel},{0,-.012f,graphite}});
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,bool detailed,
                   const std::array<Jet,4>& lateral=sideJets,float offset=0){
    for(auto jet:mainJets)detail::Main(batch,OnPod(jet,offset),detailed);
    for(auto jet:liftJets)detail::Lift(batch,OnPod(jet,offset),detailed);
    for(auto jet:brakeJets)detail::Auxiliary(batch,OnPod(jet,offset),detailed);
    for(auto jet:topJets)detail::Auxiliary(batch,OnPod(jet,offset),detailed);
    for(auto jet:lateral)detail::Auxiliary(batch,jet,detailed);
}
}
