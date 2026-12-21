#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

namespace Sirocco {
using V=glm::vec3;
// A single heat shield sweeps from the centre of the bow up both fins.
// Hold the inboard trailing edge forward of the pressure cell, then carry
// the foil under the pods. Its tips turn up aft of the two lateral jets.
struct Rib {float x,y,fore,aft,thickness,turn;};
inline Rib At(float t){
    const float t2=t*t,arc=4*t*(1-t);
    const float x=11.42f*(1.2f*t-.2f*t2*t2*t2);
    const float curl=std::max(0.f,(t-.73f)/.27f);
    const float y=-.65f+.088f*t2+4.162f*curl*curl*curl*(2.1f-1.1f*curl);
    // Hyperbolic nose with ~1.25 m radius in plan, waist blending into
    // the delta. The last section stands vertically on its narrow edge.
    const float fore=13.f-23.74f*(std::sqrt(t2+.158f*.158f)-.158f)-2.9f*arc*arc*arc;
    const float aft=glm::mix(3.24f,-4.f-5.f*t2,glm::smoothstep(1.57f,2.26f,x));
    const float thickness=.072f+.33f*(1-t2)*(1-t2)+.215f*(1-glm::smoothstep(0.f,3.51f,x));
    return {x,y,fore,aft,thickness,glm::half_pi<float>()*curl*curl*(3-2*curl)};
}

inline V Skin(float side,float t,float angle){
    const auto r=At(t);
    const float u=.5f*(1-std::cos(angle));
    const float h=r.thickness*(std::sin(angle)*(1.12f-.57f*u)+.41f*u*(1-u));
    // Keep the aft ramp cutout out of the bow's curvature. Blend in
    // the extra chord under the engine pods, away from the nose.
    const float extension=(3.24f-r.aft)*(1-glm::smoothstep(.17f,.38f,t));
    const float end=r.aft+extension*(1-glm::smoothstep(.12f,.67f,u));
    return {side*(r.x-h*std::sin(r.turn)),r.y+h*std::cos(r.turn),glm::mix(r.fore,end,u)};
}
inline constexpr float sensorSpan=.075f,tipLight=.975f;
inline constexpr float coolerRoot=.30f,coolerEnd=.40f;
inline V Sensor(float side){return Skin(side,sensorSpan,0);}
inline V Cooler(float side){return Skin(side,(coolerRoot+coolerEnd)*.5f,glm::two_pi<float>()/3);}
inline V Marker(float side){return Skin(side,tipLight,0);}
inline V Wake(){return Skin(1,1,glm::pi<float>());}

template<class Visit>
inline void Contacts(double s,Visit box){
    // Follow both the swept planform and the vertical return. Leave
    // the air above the hot skin and forward of each wingtip open.
    constexpr int n=20;
    auto a=At(0);
    for(int i=1;i<=n;++i){
        const auto c=At(float(i)/n);
        const double lo=std::min(a.aft,c.aft),hi=std::max(a.fore,c.fore);
        const double flare=a.thickness*std::sin(c.turn);
        box({s*.5*(a.x+c.x),.5*(a.y+c.y),.5*(lo+hi)},
            {.5*(c.x-a.x)+flare,.5*(c.y-a.y)+a.thickness*std::cos(a.turn)+.025,.5*(hi-lo)});
        a=c;
    }
    if(s<0)box({0,1.89,-1.15},{1.12,.32,3.49});
}
}
