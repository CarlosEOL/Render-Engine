#pragma once
#include <glm/glm.hpp>
#include <cfloat>
#include "Disco.h"
#include <cmath>

namespace HelmTelemetry {
struct State {
    float pitch=0;
    glm::vec2 up{0,1};
    float heading=-1,speed=0,altitude=0,climb=0,main=0,lift=0;
    bool valid=false,powered=true;
    Disco::Mix music{};
    float fuelKg=0;
    bool ftl=false,sealed=true;
};

// All inputs share the rotating planet frame. The hull's columns are
// left, up and forward, but positive panel X points to the pilot's right.
inline State Sample(glm::dvec3 position,glm::dmat3 axes,glm::dvec3 velocity,double radius){
    const double distance=glm::length(position),speed=glm::length(velocity);
    const double volume=glm::determinant(axes);
    if(!(radius>0) || !(distance>1e-9) || !(std::abs(distance-radius)<=FLT_MAX) ||
       !(speed<=FLT_MAX) || !(volume>1e-8) || !std::isfinite(volume))return {};

    State state;
    const auto radial=position/distance;
    const auto nose=glm::normalize(axes[2]);
    const auto right=glm::normalize(glm::cross(nose,axes[1]));
    const glm::dvec2 sky(glm::dot(radial,right),glm::dot(radial,glm::cross(right,nose)));
    const double horizontal=glm::length(sky);
    state.pitch=float(glm::degrees(std::atan2(glm::dot(nose,radial),horizontal)));
    state.altitude=float(distance-radius);
    state.climb=float(glm::dot(velocity,radial));
    state.speed=float(speed);
    state.valid=true;

    // Looking straight up or down leaves roll relative to the horizon
    // undefined. At the poles the sky still projects, but north does not.
    if(horizontal<=.001)return state;
    state.up=glm::vec2(sky/horizontal);
    const auto east=glm::cross(glm::dvec3(0,1,0),radial);
    if(glm::length(east)>1e-6){
        const auto north=glm::cross(radial,east);
        const double degrees=glm::degrees(std::atan2(glm::dot(nose,east),glm::dot(nose,north)));
        state.heading=float(degrees<0?degrees+360.:degrees);
        if(state.heading>=360.f)state.heading=0;
    }
    return state;
}
}
