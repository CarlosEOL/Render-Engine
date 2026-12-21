#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace Cirrus {
// Long, lightly cambered span. Curled tips put the pressure vanes
// above the engine wash. Geometry and hull contacts use the same loft.
struct Rib {float x,y,front,rear,thickness;};
inline Rib At(float t){
    const float curl=t*t*t*t*t*t;
    return {2.91f+10.09f*t,
            .96f+.56f*std::sin(5.6f*t)+1.94f*curl,
            1.99f+4.35f*t-10.1f*t*t-1.55f*curl,
            -4.65f+2.8f*t-4.63f*t*t-.22f*curl,
            .38f-.21f*t-.115f*curl};
}
inline constexpr float sensorX=8.4f;
inline float SensorY(){return At((sensorX-2.91f)/10.09f).y;}
inline glm::vec3 Marker(float s){
    const auto end=At(1);
    return {s*12.965f,end.y+.01f,end.front-.34f};
}
inline glm::vec3 Wake(){
    const auto end=At(1);
    return {12.98f,end.y,end.rear};
}
template<class Visit>
void Contacts(double s,Visit box){
    if(s<0){
        box({0,-.54,6.26},{.86,.41,1.17});
        box({0,-.46,8.11},{.38,.26,.77});
        box({0,-.44,9.94},{.072,.072,1.16});
        box({0,-.44,9.75},{.28,.27,.19});
        box({0,1.83,-1.04},{1.05,.38,2.75});
    }
    // Stepped planform leaves the air ahead of the swept tips clear.
    for(int i=0;i<12;++i){
        const auto a=At(i/12.f),b=At((i+1)/12.f);
        const double front=std::max(a.front,b.front),rear=std::min(a.rear,b.rear);
        box({s*(a.x+b.x)*.5,.5*(a.y+b.y)+.045,.5*(front+rear)},
            {.5*(b.x-a.x),a.thickness+.5*std::abs(b.y-a.y)+.055,.5*(front-rear)});
    }
    box({s*sensorX,SensorY(),-1.24},{.353,.34,2.88});
    box({s*sensorX,SensorY(),2.55},{.13,.13,.94});
    box({s*sensorX,SensorY(),4.22},{.06,.06,.76});
    box({s*3.77,1.18,-4.68},{.57,.44,1.89});
    box({s*4.25,1.74,-6.60},{.48,.71,1.27});
    box({s*4.96,2.61,-7.63},{.59,.73,1.02});
    box({s*5.57,3.45,-8.47},{.35,.38,.43});
}
}
