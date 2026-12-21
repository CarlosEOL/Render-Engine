#pragma once
#include <glm/glm.hpp>

namespace Kite {
// Centre both lift ducts over the shared lift-jet line. The stators
// protect the hot core from above and leave the downward exit open.
inline constexpr float axis=5.125f,z=-.89f,radius=1.875f;
inline constexpr glm::vec3 Outlet(float s){return {s*axis,-.72f,z};}
inline constexpr glm::vec3 Marker(float s){return {s*6.968f,.49f,z};}
inline constexpr glm::vec3 Wake(float s){return {s*6.66f,.30f,z-1.06f};}

template<class Visit>
void Contacts(double s,Visit box){
    // Follow the round planform with stepped strips. A box around a
    // whole duct would block approach past its forward and aft corners.
    box({s*axis,.16,z},{radius,.57,.72});
    for(double d:{-1.,1.}){
        box({s*axis,.16,z+d*1.04},{1.58,.55,.32});
        box({s*axis,.16,z+d*1.59},{1.02,.49,.23});
    }
    box({s*axis,-.55,z},{.75,.22,.75});
    box({s*3.40,.56,-1.22},{.56,.51,4.02});
    box({s*3.59,1.35,-5.62},{.33,.80,1.0});
    box({s*3.14,.11,3.66},{.36,.47,.74});
    if(s<0){
        box({0,1.88,-1.3},{1.30,.39,3.37});
        box({0,-.44,5.84},{1.11,.42,.91});
        box({0,-.48,7.04},{.60,.27,.36});
    }
}
}
