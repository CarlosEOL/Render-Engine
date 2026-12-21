#pragma once
#include "Astronomy.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>

// Twin fixed paraboloids look along ship +Y. X is port, Z is forward.
// Keep the plate geometry, receiver locations and delay readout in metres.
namespace Longwave {
inline constexpr float offset=24,fore=27,vertex=5.7f,aperture=15,focal=12.5f;
inline constexpr float beam=47,roof=19.5f,bow=fore+aperture;
inline constexpr float Surface(float r){return vertex+r*r/(4*focal);}
struct Section {float z,inner,outer,low,high;};
// Curved outboard spars pass above the lateral thrust line. Two coolant
// bridges return to the hangar between the vertical jet clusters.
inline constexpr std::array<Section,15> spars{{
    {-50,29,30,5,6},{-43,27,34,3.6f,8},{-36,26,38,3,10},
    {-29,30,42,3.3f,11},{-22,32,45,3.6f,10.8f},{-13,34,beam,4,10},
    {-5,36,46.5f,4,9},{2,36,45,3.7f,8},{10,34,42,3,7},
    {15,30,39,2,6},{19,25,36,1,5.6f},{23,21,32,.4f,5},
    {28,19,29,.2f,4.6f},{32,19,26,.6f,4.4f},{36,19,21,2,4}
}};
inline constexpr std::array<Section,8> braces{{
    {-10.6f,6,18,-1.25f,5.5f},{-6,6,17,-1.41f,6.6f},{0,8,17,-1.16f,5.2f},
    {6,9,18,-.58f,4.42f},{13,10,20,-.23f,4},{20,12,23,.06f,4.9f},
    {26,16,26,.67f,4.5f},{30,19,24,1.5f,3.6f}
}};
// Cryostat housing behind the crew quarters. Its keel sits on the hangar
// roof, outside the sliding gate, lift shaft and bedroom bulkhead.
inline constexpr std::array<Section,9> shield{{
    {-57.5f,-3,3,7.93f,8.61f},{-55,-9,9,7.93f,9.8f},{-49,-14,14,7.93f,11.3f},
    {-41,-16,16,7.93f,12.7f},{-34,-16.7f,16.7f,7.93f,13.18f},{-29,-16,16,7.93f,13.08f},
    {-24,-13.8f,13.8f,7.93f,12.73f},{-20,-10,10,7.93f,12.4f},{-18.23f,-7.9f,7.9f,7.93f,11.76f}
}};

template<class Visit>
inline void Contacts(Visit box){
    using V=glm::dvec3;
    for(size_t i=1;i<shield.size();++i){
        const auto &a=shield[i-1],&b=shield[i];
        const double h=(a.high+b.high)*.5;
        box(V(0,(h+a.low)*.5,(a.z+b.z)*.5),V((a.outer+b.outer)*.5,(h-a.low)*.5,(b.z-a.z)*.5));
    }
    box(V(0,14,-34),V(6.8,1.4,6.8));
    for(double s:{-1.,1.}){
        auto trace=[&](const auto& profile){
            for(size_t i=1;i<profile.size();++i){
                const auto &a=profile[i-1],&b=profile[i];
                const V lo((a.inner+b.inner)*.5,std::min(a.low,b.low),a.z);
                const V hi((a.outer+b.outer)*.5,std::max(a.high,b.high),b.z);
                box((hi+lo)*V(s,1,1)*.5,(hi-lo)*.5);
            }
        };
        trace(spars);trace(braces);
        box(V(29*s,3.67,-47),V(1.56,2.03,3.1));
        for(double z:{-37.,-21.})box(V(27*s,6,z),V(7,2.12,3));
        // Follow the dish perimeter with strips rather than filling the
        // gap between the bowls. The feed occupies only the central mast.
        const V axis(offset*s,0,fore);
        for(int i=-2;i<=2;++i){
            const float z=6.f*i;
            const double span=std::sqrt(aperture*aperture-z*z);
            box(axis+V(0,6.85,z),V(span,3.35,3));
        }
        box(axis+V(0,14.85,0),V(1.3,4.65,1.3));
    }
}

struct Reading {
    glm::dvec3 direction{};
    double seconds=0,angle=0,delayNs=0;
    bool occulted=false;
};
// Geometric delay of a distant wavefront across a 48 m baseline.
// Distances are relative to the array midpoint, in ship coordinates.
inline Reading Measure(glm::dvec3 primary,glm::dvec3 body,double radius){
    constexpr double c=Astronomy::lightSpeedAu*Astronomy::metresPerAu;
    const glm::dvec3 phaseCentre(0,vertex,fore);
    const auto delta=primary-phaseCentre;
    const double distance=glm::length(delta);
    if(!(distance>0))return {};
    const auto ray=delta/distance,local=body-phaseCentre;
    const double along=glm::clamp(glm::dot(ray,local),0.,distance);
    const auto miss=local-ray*along;
    return {ray,distance/c,glm::degrees(std::acos(glm::clamp(ray.y,-1.,1.))),
            2.*offset*ray.x*1.e9/c,radius>0 && glm::dot(miss,miss)<radius*radius};
}
}
