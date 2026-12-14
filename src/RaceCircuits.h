#pragma once
#include <glm/glm.hpp>
#include <array>
#include <span>
#include <vector>
#include <cmath>

namespace Racing {
struct Circuit {
    const char *key,*name,*location;
    double latitude,longitude,elevation;
    int lap;
    glm::dvec2 center,axis,half;
    std::span<const glm::vec2> points; // east, south from the start line
};
#include "RaceCircuitData.inl"
inline constexpr unsigned count=unsigned(std::size(tracks));
struct Pad {
    glm::dvec3 up,u,v;
    glm::dvec2 half;
    double elevation;
    glm::dvec2 Project(glm::dvec3 delta) const{return {glm::dot(delta,u),glm::dot(delta,v)};}
    double Edge(glm::dvec3 n) const{
        const auto d=glm::abs(Project((n-up)*6371008.4))-half;
        return std::max(d.x,d.y);
    }
};
// Match the local tangent basis of EarthWonders::Site, in metres.
inline const auto pads=[]{
    std::array<Pad,count> out{};
    for(unsigned i=0;i<count;++i){
        const auto& t=tracks[i];
        const double lat=glm::radians(t.latitude),lon=glm::radians(t.longitude);
        const glm::dvec3 up(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        const glm::dvec3 e(-std::sin(lon),0,-std::cos(lon)),s=glm::cross(e,up);
        out[i]={glm::normalize(up+(t.center.x*e+t.center.y*s)/6371008.4),
                e*t.axis.x+s*t.axis.y,s*t.axis.x-e*t.axis.y,t.half,t.elevation};
    }
    return out;
}();
inline const Pad* Nearby(glm::dvec3 n,double range=2200){
    for(const auto& p:pads){
        const auto d=n-p.up;
        if(std::abs(d.y)*6371008.4<range && glm::dot(d,d)<range*range/(6371008.4*6371008.4))return &p;
    }
    return nullptr;
}
inline std::vector<glm::vec2> Centerline(const Circuit& c){
    // Cubic Hermite interpolation with distance-limited tangents keeps the
    // turn-in point of a tight hairpin following a long straight.
    std::vector<glm::vec2> path;
    const int n=int(c.points.size());
    auto get=[&](int i){return c.points[(i+n)%n];};
    auto tangent=[&](int i){
        const auto a=get(i)-get(i-1),b=get(i+1)-get(i);
        return (glm::normalize(a)+glm::normalize(b))*.5f;
    };
    for(int i=0;i<n;++i){
        const auto a=get(i),b=get(i+1);
        const float len=glm::length(b-a);
        const auto u=len*tangent(i),v=len*tangent(i+1);
        const int steps=std::max(2,int(std::ceil(len/6.f)));
        for(int j=0;j<steps;++j){
            const float t=float(j)/steps;
            path.push_back(glm::mix(a,b,t*t*(3-2*t))+t*(1-t)*((1-t)*u-t*v));
        }
    }
    return path;
}
}
