#pragma once
#include "ShipLandingGear.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace IbexTerrain {
inline constexpr double ceiling=2000.,roughness=.35;
enum class State { OutOfRange, Tilted, Water, Rough, Level };
struct Reading {
    State state=State::OutOfRange;
    double relief=0.,gap=0.,depth=0.;
    std::array<bool,4> hazard{};
};

// Nose to tail, port to starboard. Predict the deployed footprint even
// with gear up so a pilot can inspect a site before extending the legs.
inline constexpr glm::dvec3 Foot(int i){
    const bool front=i<2;
    const double track=front?ShipLandingGear::frontTrack:ShipLandingGear::rearTrack;
    return {i%2?-track:track,-ExplorerCabin::belly,front?ShipLandingGear::frontZ:ShipLandingGear::rearZ};
}

template<class Surface>
Reading Sample(glm::dvec3 position,const glm::dmat3& heading,double altitude,Surface surface){
    Reading result;
    if(!std::isfinite(altitude) || altitude>ceiling)return result;
    const double radius=glm::length(position);
    if(!(radius>5.))return result;
    if(glm::dot(position/radius,heading[1])<std::cos(glm::radians(15.))){
        result.state=State::Tilted;
        return result;
    }
    // Reuse the altimeter's central return to detect a hump or a hole
    // between the feet. A bank changes clearance but not terrain relief.
    double low=radius-altitude,high=low;
    std::array<double,4> heights;
    for(int i=0;i<4;++i){
        const auto foot=position+heading*Foot(i);
        const auto distance=glm::length(foot);
        const auto hit=surface(foot/distance);
        if(!std::isfinite(hit.surface) || hit.surface<=0. || !std::isfinite(hit.depth))return {};
        heights[i]=hit.surface;
        low=std::min(low,hit.surface);
        high=std::max(high,hit.surface);
        result.depth=std::max(result.depth,hit.depth);
        result.hazard[i]=hit.depth>0.;
        const double gap=distance-hit.surface;
        result.gap=i?std::min(result.gap,gap):gap;
    }
    result.relief=high-low;
    if(result.depth>0.)result.state=State::Water;
    else if(result.relief>=roughness){
        result.state=State::Rough;
        for(int i=0;i<4;++i)result.hazard[i]=heights[i]-low>=roughness;
    }else result.state=State::Level;
    return result;
}
}
