#pragma once
#include <cmath>
#include <glm/glm.hpp>

namespace SuitImpact {
inline constexpr double threshold=20./3.6; // m/s

inline bool Hard(double speed){
    // The gait stores velocities as floats. Include its rounded 20 km/h.
    return std::isfinite(speed) && speed>=double(float(threshold));
}

// Both velocities must be in the same frame. A separating contact or a
// fast slide parallel to the surface contributes no closing speed.
inline double NormalSpeed(glm::dvec3 relativeVelocity,glm::dvec3 outwardNormal){
    const double length=glm::length(outwardNormal);
    if(!(length>1e-9))return 0;
    const double speed=-glm::dot(relativeVelocity,outwardNormal)/length;
    return std::isfinite(speed) && speed>0?speed:0;
}

// For constraints that only return a slide, the rejected portion gives
// the direction. Its length depends on how late in the step contact began.
inline double BlockedSpeed(glm::dvec3 attempted,glm::dvec3 accepted,double seconds){
    const auto correction=accepted-attempted;
    if(!(seconds>0) || glm::dot(correction,correction)<=1e-12)return 0;
    return NormalSpeed(attempted/seconds,correction);
}

// Keep the strongest contact across all of a frame's physics substeps,
// including its incoming velocity before the solver removes momentum.
struct Contact {
    double speed=0;
    glm::vec3 velocity{0};
    bool Hard()const{return SuitImpact::Hard(speed);}
    void Record(double closing,glm::vec3 incoming){
        if(closing>speed && std::isfinite(closing)){
            speed=closing;
            velocity=incoming;
        }
    }
};
}
