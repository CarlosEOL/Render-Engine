#pragma once
#include "FleetVariants.h"
#include "Longwave.h"
#include <glm/glm.hpp>
#include <array>

namespace HeavyFleet {
// Metres from the common lower helm. Both hangar doors hinge at z = -59.
inline constexpr double breakwaterBow=31.,breakwaterBeam=37.;
inline constexpr double zenithBow=151.,zenithBeam=56.;
inline constexpr double solsticeBow=177.,solsticeBeam=62.;
struct Station {float z,inner,outer,low,high;};
inline constexpr std::array<Station,17> halcyonFoils{{
    {-45,30,42,4,16},{-37,24,48,3,18},{-25,23,56,3,21},{-10,30,64,5,23},
    {6,41,70,6,22},{20,52,72,5,19},{34,57,71,4,15},{50,58,68,3,12},
    {69,56,65,2,10},{84,52,62,2,9},{100,46,58,2,9},{117,39,52,2,9},
    {134,32,44,2,9},{150,24,36,3,9},{166,17,28,4,9},{181,12,19,5,8},{191,10,12,6,7}
}};

// Breakwater's two recovery booms leave a wide field of view from the helm.
inline constexpr std::array<Station,8> booms{{
    {-10.7f, 6.8f,20.8f,-1.25f,4.5f},
    { -4.f,  7.5f,23.0f,-1.72f,6.3f},
    {  2.f, 10.5f,24.0f,-1.72f,6.3f},
    { 10.f, 11.8f,23.0f,-1.38f,4.2f},
    { 13.f, 10.0f,23.5f,-1.38f,4.8f},
    { 23.f, 10.0f,23.5f,-1.38f,4.8f},
    { 28.f, 11.5f,21.5f,-1.12f,3.6f},
    {float(breakwaterBow),12.5f,20.5f,-.35f,3.2f}
}};
// Zenith carries long shielded galleries outboard of the promenade, split
// from the hull aft and joined to its shoulders through the midsection.
inline constexpr std::array<Station,12> vanes{{
    {-54,32.8f,36.5f,3.2f,7.5f},
    {-46,29.2f,43.4f,1.6f,10.4f},
    {-37,24.8f,46.0f,1.2f,11.5f},
    {-20,23.3f,50.8f,2.9f,11.5f},
    { -9,25.6f,float(zenithBeam),3.2f,10.1f},
    {  4,24.1f,float(zenithBeam),2.1f,9.6f},
    { 16,24.1f,51.2f,1.6f,9.2f},
    { 33,26.2f,50.8f,1.2f,8.9f},
    { 68,25.8f,46.5f,1.2f,8.5f},
    { 88,21.5f,40.2f,1.4f,8.2f},
    {111,18.8f,34.0f,2.3f,7.7f},
    {126,18.5f,23.0f,3.6f,6.4f}
}};
inline constexpr std::array<Station,5> lances{{
    {109,16.4f,25.6f,2.5f,7.7f},
    {122,14.1f,28.3f,1.5f,8.5f},
    {132,13.8f,25.4f,1.7f,8.5f},
    {144,12.8f,19.9f,2.8f,7.1f},
    {float(zenithBow),12.2f,14.1f,4.4f,6.5f}
}};

// Solstice's two outer arcs attach at the stern and again at the bow.
// Midships the gap between arc and shoulder remains open to passing craft.
inline constexpr std::array<Station,16> arcs{{
    {-46, 28, 38, 4, 15}, {-39, 25, 42, 3, 16}, {-31, 24, 46, 2, 15},
    {-19, 32, 51, 1, 13}, {-6, 39, 55, 1, 11}, {10, 45, 59, 1, 9},
    {27, 49, 61, 1, 8}, {47, 51, float(solsticeBeam), 1, 8},
    {69, 50, 61, 1, 8}, {84, 47, 59, 1, 8}, {100, 40, 55, 1, 8},
    {112, 32, 50, 1, 8}, {122, 20, 44, 1, 8}, {129, 17, 37, 2, 8},
    {135, 16, 30, 3, 7}, {140, 17, 23, 4, 6}
}};
inline constexpr std::array<Station,7> prows{{
    {108, 14, 18, 4, 7}, {122, 13, 26, 1, 8}, {132, 13, 28, 1, 8},
    {146, 12, 24, 1, 7}, {162, 9, 18, 2, 7}, {173, 7, 12, 3, 6},
    {float(solsticeBow),6,8,4,5}
}};
inline constexpr int crownSteps=10;
inline constexpr float CrownY(float x){return 22.5f-.01f*x*x;}

template<class Visit>
inline void ExtraBoxes(unsigned variant,Visit box){
    if(variant==Multiplayer::LongwaveHull)return Longwave::Contacts(box);
    const bool liner=variant==Multiplayer::SolsticeHull;
    const bool halcyon=variant==Multiplayer::HalcyonHull;
    if(variant!=Multiplayer::BreakwaterHull && !Multiplayer::ZenithVariant(variant) && !liner && !halcyon)return;
    using V=glm::dvec3;
    for(double side:{-1.,1.}){
        auto sections=[&](const auto& hull){
            for(size_t i=1;i<hull.size();++i){
                const auto& a=hull[i-1];
                const auto& b=hull[i];
                const auto lo=V((a.inner+b.inner)*.5,(a.low+b.low)*.5,a.z);
                const auto hi=V((a.outer+b.outer)*.5,(a.high+b.high)*.5,b.z);
                box((hi+lo)*V(side,1,1)*.5,(hi-lo)*.5);
            }
        };
        if(halcyon){
            sections(halcyonFoils);
            box(V(38*side,10,-49.5),V(5.5,5.5,6.5));
            box(V(49*side,5,32),V(11,2,3));
        }else if(liner){
            sections(arcs);
            sections(prows);
            box(V(33*side,9.5,-49.5),V(5.5,5.5,7.5));
            for(int i=0;i<crownSteps;++i){
                const float x=3.f*i;
                box(V((x+1.5)*side,CrownY(x+1.5f),-33.),V(1.5,1.5,4.4));
            }
        }else if(variant==Multiplayer::BreakwaterHull){
            sections(booms);
            box(V(16.75*side,5.55,18),V(4.7,.85,4.7));
            box(V(33*side,4.6,-25),V(4,5.7,18.5));
            for(double z:{-41.,-30.,-19.,-8.})
                box(V(25.5*side,5.4,z),V(4.5,1.65,1.1));
            box(V(16*side,10.9,-36),V(1.8,3.3,6.2));
        }else{
            sections(vanes);
            sections(lances);
        }
    }
    if(liner || halcyon)return;
    if(variant==Multiplayer::BreakwaterHull)
        box(V(0,14.45,-36),V(16.8,1.35,6.2));
    else box(V(0,13,-36),V(9.6,3.7,9.6));
}
}
