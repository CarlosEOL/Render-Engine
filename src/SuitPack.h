#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace SuitPack {
inline constexpr double acceleration=2.5;
// Drag per metre for the existing 125 kg suit with 0.75 m² effective area.
inline constexpr double drag(double density){return (.5*.75/125.)*density;}

// Return the upward delta-v for this step. Only radial descent qualifies.
// Airless and very thin worlds use a speed threshold instead of waiting
// for a terminal velocity that the suit may never reach.
inline double Brake(double down,double gravity,double density,double dt,float& output){
    output=0;
    if(!(down>0 && gravity>0 && dt>0))return 0;
    const double terminal=density>0?std::min(55.,std::sqrt(gravity/drag(density))):55.;
    output=float(glm::smoothstep(.62*terminal,.90*terminal,down));
    // Leave some weight even on small moons. The pack cannot hover or
    // reverse a fall, including on the frame the user arms it.
    return std::min(down,std::min(.78*gravity,7.5)*output*dt);
}

inline glm::vec3 Direction(glm::vec3 input,glm::vec3 forward,glm::vec3 up){
    auto right=glm::cross(forward,up);
    if(glm::length(right)>.0001f)right=glm::normalize(right);
    const auto drive=right*input.x+up*input.y+forward*input.z;
    return drive/std::max(1.f,glm::length(drive));
}
}
