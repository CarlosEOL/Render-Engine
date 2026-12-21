#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace Ibex {
// Metres in the pressure cell frame. The outboard lift pairs straddle
// the centre of mass and leave the whole stern approach corridor clear.
inline constexpr float axis=7.35f,liftRadius=.54f;
inline constexpr glm::vec3 Outlet(float side,bool front){return {side*axis,-1.28f,front?3.3f:-3.3f};}
inline constexpr glm::vec3 Strafe(float side,bool front){return {side*9.f,.17f,front?.62f:-.62f};}
inline constexpr glm::vec3 Marker(float side){return {side*8.54f,.34f,4.1f};}
inline constexpr glm::vec3 Wake(){return {8.28f,3.11f,-8.96f};}

// Split load paths to each lift engine. Keep the skylight between the
// spars open to EVA, line-of-sight and projectile tests.
struct Rib {float x,y,lead,trail,thickness;};
inline constexpr Rib Shoulder(float t,bool front){
    const float arch=4*t*(1-t);
    const float x=2.88f+4.32f*t;
    if(front)return {x,.24f+.24f*t+.64f*arch,1.98f+3.28f*t+.49f*arch,
                     -.19f+1.14f*t+.42f*arch,.28f+.10f*t};
    return {x,.44f+.04f*t+.87f*arch,-1.37f-1.03f*t+.41f*arch,
            -4.44f-1.09f*t-.89f*arch,.38f+.13f*t};
}

template<class Visit>
void Contacts(double s,Visit box){
    if(s<0){
        box({0,1.78,-1.16},{1.33,.37,3.20});
        box({0,-.57,5.53},{1.29,.45,1.72});
        box({0,-.52,8.06},{.98,.49,.81});
        box({0,-.56,9.435},{.55,.26,.565});
        box({0,-1.08,8.12},{.63,.19,.63});
    }
    for(bool front:{false,true}){
        const auto jet=Outlet(float(s),front);
        box({jet.x,-.96,jet.z},{.86,.32,.86});
        for(int i=0;i<5;++i){
            const Rib a=Shoulder(i*.2f,front),b=Shoulder((i+1)*.2f,front);
            const double lead=std::max(a.lead,b.lead),trail=std::min(a.trail,b.trail);
            box({s*(a.x+b.x)*.5,(a.y+b.y)*.5+.044,(lead+trail)*.5},
                {(b.x-a.x)*.5,b.thickness+.5*std::abs(a.y-b.y)+.04,(lead-trail)*.5});
        }
    }
    // The ends taper in plan and in elevation. A single rectangular
    // contact would seal the space beside the sensing head on approach.
    box({s*axis,.17,0},{1.65,1.1,1.});
    box({s*axis,.23,2.56},{1.45,1.01,1.56});
    box({s*7.1,.19,4.94},{1.15,.82,.82});
    box({s*6.67,.09,6.34},{.65,.56,.58});
    box({s*axis,.24,-2.99},{1.44,1.09,1.99});
    box({s*7.37,.34,-5.99},{.92,.87,1.01});
    box({s*7.61,1.32,-6.11},{.46,.81,1.59});
    box({s*8.08,2.61,-7.86},{.38,.54,1.14});
}
}
