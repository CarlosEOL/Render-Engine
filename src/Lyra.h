#pragma once
#include <algorithm>
#include <iterator>
#include <glm/glm.hpp>

namespace Lyra {
// Sections across a continuous crescent. The roots attach outboard of
// the dorsal jets and the underside clears the sideways thruster axis.
struct Section {float x,y,front,aft,thickness;};
inline constexpr Section wing[]={
    {2.73f,.72f, 2.20f,-4.28f,.62f},{3.17f,.84f, 1.87f,-4.17f,.55f},
    {3.59f,.95f, 1.48f,-4.07f,.46f},{4.08f,1.03f,.96f,-4.06f,.39f},
    {4.58f,1.06f,.39f,-4.20f,.34f},{5.04f,1.05f,-.23f,-4.50f,.31f},
    {5.54f,.98f,-1.02f,-4.94f,.27f},{6.15f,.88f,-2.21f,-5.78f,.23f},
    {6.77f,.79f,-3.65f,-6.75f,.21f},{7.22f,.79f,-4.94f,-7.54f,.19f},
    {7.64f,.89f,-6.41f,-8.43f,.17f},{7.96f,1.09f,-7.8f,-9.17f,.14f},
    {8.22f,1.38f,-8.96f,-9.94f,.113f},{8.39f,1.76f,-9.82f,-10.48f,.095f},
    {8.50f,2.10f,-10.47f,-10.75f,.047f}
};
template<class Visit>
inline void Contacts(double s,Visit& box){
    for(size_t i=1;i<std::size(wing);++i){
        const auto a=wing[i-1],b=wing[i];
        const auto top=std::max(a.y+a.thickness,b.y+b.thickness);
        const auto low=std::min(a.y-a.thickness,b.y-b.thickness);
        const auto aft=std::min(a.aft,b.aft);
        box({s*(a.x+b.x)*.5,(top+low)*.5,(a.front+aft)*.5},
            {(b.x-a.x)*.5,(top-low)*.5,(a.front-aft)*.5});
    }
    box({s*1.74,1.40,-.7},{.44,.44,3.54});
    box({s*1.65,-.38,4.45},{.77,.53,1.64});
    if(s<0){
        box({0,1.97,-1.12},{1.35,.46,3.79});
        box({0,-.52,6.65},{1.29,.53,1.82});
        box({0,-.43,9.24},{.95,.34,.8});
        box({0,-.39,10.62},{.58,.27,.58});
    }
}
}
