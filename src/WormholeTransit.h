#pragma once
#include "ExplorerFlight.h"
#include "WormholePhysics.h"
#include <glm/glm.hpp>
#include <cmath>

namespace WormholeTransit {
// A non-rotating frame translating with the mouth. In this frame both
// spacecraft and suits can retain metre-scale offsets at hundreds of AU.
inline constexpr int MouthBody=127;
inline glm::dmat3 Rotation(bool solar){
    const auto turn=WormholePhysics::SaturnToGargantuaRotation();
    return solar?turn:glm::transpose(turn);
}
struct Crossing {
    bool entered=false;
    glm::dvec3 position{};
    glm::dvec3 velocity{}; // Relative to the destination mouth.
};

// Camera coordinates are AU, ship coordinates metres. Both ends of a
// segment must use the same units. Subtract the moving source at each end.
// Treat the throat as a zero-length shortcut along the intersected chord.
// This is a model choice for a fictional object, independent of its optical
// metric. Keeping the transverse offset conserves r x v as well as speed
// in the two mouths' local frames, including for oblique approaches.
inline Crossing Sweep(const glm::dvec3& before,const glm::dvec3& after,
    const glm::dvec3& sourceBefore,const glm::dvec3& sourceAfter,
    const glm::dvec3& destination,const glm::dmat3& rotation,double radius,
    const glm::dvec3& relativeVelocity={}){
    const auto a=before-sourceBefore,b=after-sourceAfter,step=b-a;
    const double distance=glm::length(step);
    if(!(radius>0 && distance>0 && glm::dot(a,a)>=radius*radius))return {};
    const auto direction=step/distance;
    const double along=-glm::dot(a,direction);
    if(!(along>0 && along<=distance+radius))return {};
    // The closest point form avoids subtracting two huge squared distances
    // to find a small chord on a high-speed sweep.
    const auto impact=a+direction*along;
    const double halfSquared=radius*radius-glm::dot(impact,impact);
    if(!(halfSquared>0))return {};
    const double half=std::sqrt(halfSquared);
    if(along-half>distance)return {};
    // Advance all the unspent motion past the exit. A fixed extra offset or
    // truncated step would change the outcome with frame rate.
    return {true,destination+rotation*(b+direction*(2*half)),rotation*relativeVelocity};
}

bool AdvanceNearMouth(ExplorerFlight& ship,bool solar,double time,double seconds,glm::dvec3 thrust);
bool AdvanceUnpiloted(ExplorerFlight& motion,glm::mat3& axes,int& system,double time,double dt);
void Transfer(ExplorerFlight& ship,const Crossing& crossing,const glm::dmat3& transform);
void AdvanceDrop(glm::dvec3& position,glm::dvec3& velocity,bool solar,double time,double seconds);
}
