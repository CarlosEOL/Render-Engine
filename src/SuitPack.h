#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

namespace SuitPack {
inline constexpr double acceleration=2.5;
// Estimate translational propellant from delivered impulse. Use the same
// fixed suited mass as drag, with an effective cold-gas exhaust velocity.
inline constexpr double suitedKg=125.,exhaustMps=625.;
struct GasMeter {
    double usedKg=0,kgPerSecond=0;
    void Advance(bool inEva,double deltaV,double seconds){
        if(!inEva){*this={};return;}
        const double kg=seconds>0?suitedKg*std::max(0.,deltaV)/exhaustMps:0.;
        usedKg+=kg;
        kgPerSecond=seconds>0?kg/seconds:0.;
    }
};
// Body-relative angular commands. A fast mouse flick queues a turn, and the
// attitude jets bleed off the last few degrees without a polar singularity.
struct Attitude {
    glm::vec2 aim{};
    float rollRate=0;
    void Turn(glm::vec3& front,glm::vec3& up,float bank,float dt){
        if(dt<=0)return;
        const auto right=glm::normalize(glm::cross(front,up));
        up=glm::normalize(glm::cross(right,front));
        const float angle=glm::length(aim);
        if(angle>1.e-6f){
            const float step=glm::min(angle*(1.f-std::exp(-14.f*dt)),2.7f*dt);
            const auto spin=glm::angleAxis(step,(up*aim.x+right*aim.y)/angle);
            front=glm::normalize(spin*front);
            up=glm::normalize(spin*up);
            aim*=1.f-step/angle;
        }
        rollRate+=glm::clamp(bank*1.5f-rollRate,-7.f*dt,7.f*dt);
        up=glm::normalize(glm::angleAxis(rollRate*dt,front)*up);
    }
};
// Drag per metre for the existing 125 kg suit with 0.75 m² effective area.
inline constexpr double drag(double density){return (.5*.75/suitedKg)*density;}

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
