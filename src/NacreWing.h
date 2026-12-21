#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace NacreWing {
// The foil dips below the forward sightline and rises clear of both drive
// plumes at the stern. Its two high ends leave the centre open for docking.
struct Section {
    glm::vec3 outer,inner;
    float half;
    glm::vec3 point(float u,float rise)const{
        auto p=glm::mix(outer,inner,u);
        p.y+=half*rise;
        return p;
    }
};
inline Section Rim(float t){
    const float angle=t*3.14159265f;
    const float w=std::max(0.f,std::sin(angle)),c=std::cos(angle);
    // The hub gantry occupies seven metres on either side of the hatch.
    // Sweep the two raised tips apart before they pass the ramp foot.
    const float x=18*w+(t<.5f?9*(1-w)*std::sqrt(std::max(0.f,1-w)):0.f);
    const float z=2-16*c,h=z/(z<0?14.f:18.f);
    // Lower the forward arc beneath the thrust and hull readouts. Its
    // lowest edge still has more than half a metre of landing clearance.
    const float y=1-2.13f*h+(z<0?.86f:-.34f)*h*h;
    const float chord=1.86f+2.38f*w;
    const float camber=.26f+.20f*w+.12f*std::max(c,0.f)-.12f*std::max(-c,0.f);
    return {{x,y,z},{x-w*chord,y+.2f*w,z+c*chord},camber};
}

// Curved branch spars spread the load into four points on the foil. Use
// these same sections for contact, so the openings remain fly-through.
inline Section Spar(float t,bool forward){
    const auto end=Rim(forward?.732f:.264f).point(.46f,0);
    const float bend=t*t*(3-2*t);
    const float x=glm::mix(3.23f,end.x,t);
    const float y=glm::mix(.14f,end.y,bend)+.38f*t*(1-t);
    const float z=glm::mix(forward?.52f:-2.63f,end.z,t*(.6f+.4f*t));
    const float r=.86f+.84f*(1-t)*(1-t)+.35f*t*t*t*t;
    return {{x,y,z+r},{x,y,z-r},.56f-.29f*t};
}

template<class Visit>
inline void Contacts(double side,Visit box){
    // Avoid evaluating trigonometric curves for every projectile.
    struct Bound {glm::dvec3 centre,half;};
    constexpr int arc=24,branch=8;
    static const auto bounds=[]{
        std::array<Bound,arc+branch*2> result{};
        int count=0;
        const auto fill=[&](int n,auto at){
            auto a=at(0.f);
            for(int i=1;i<=n;++i){
                const auto b=at(float(i)/n);
                const glm::vec3 pad(.055f,std::max(a.half,b.half)+.04f,.055f);
                const auto lo=glm::min(glm::min(a.outer,a.inner),glm::min(b.outer,b.inner))-pad;
                const auto hi=glm::max(glm::max(a.outer,a.inner),glm::max(b.outer,b.inner))+pad;
                result[count++]={glm::dvec3((hi+lo)*.5f),glm::dvec3((hi-lo)*.5f)};
                a=b;
            }
        };
        fill(arc,Rim);
        for(bool f:{false,true})fill(branch,[f](float t){return Spar(t,f);});
        return result;
    }();
    for(const auto& b:bounds)box(b.centre*glm::dvec3(side,1,1),b.half);
}
}
