#pragma once
#include <algorithm>
#include <iterator>
#include <glm/glm.hpp>

// The lower foil carries the drives. The return plane braces their upper saddles.
namespace VigilWing {
inline constexpr float driveX=9.18f,driveY=.86f,driveZ=-10.68f,driveRadius=1.10f;
inline constexpr glm::vec3 Outlet(float side){return {side*driveX,driveY,driveZ};}

struct DriveSection {float z,r;};
inline constexpr DriveSection casing[]={
    {driveZ,1.36f},{-9.34f,1.51f},{-8.6f,1.56f},{-7.3f,1.62f},{-6.2f,1.64f},
    {-4.9f,1.62f},{-3.6f,1.54f},{-2.4f,1.4f},{-1.3f,1.22f},{-.46f,1.05f},{-.06f,.93f}
};
struct Section { float x,y,front,rear,half; };

constexpr Section At(float t,bool upper){
    const float arch=4.f*t*(1.f-t);
    if(upper){
        const float z=-3.15f-6.57f*t;
        const float chord=1.85f-.93f*t;
        return {4.16f+9.98f*t,.44f+2.77f*arch,z+chord,z-chord,.21f+.08f*arch};
    }
    return {3.f+11.14f*t,.07f+.37f*t*t*t*t,
            2.35f-10.61f*t*(.15f+.85f*t),-4.23f-6.48f*t+.94f*arch,.69f-.42f*t};
}

template<class Visit>
inline void Contacts(double sign,Visit box){
    // Follow the taper in pairs of sections. Keep the vertical silhouette
    // narrower at the crown so a grazing pulse clears the curved cowl.
    for(size_t i=0;i+2<std::size(casing);i+=2){
        const auto a=casing[i],b=casing[i+2];
        const double r=std::max({a.r,casing[i+1].r,b.r});
        const glm::dvec3 mid(sign*driveX,driveY,.5*(a.z+b.z));
        const double depth=.5*(b.z-a.z);
        box(mid,glm::dvec3(r,.73*r,depth));
        box(mid,glm::dvec3(.73*r,r,depth));
    }
    box(glm::dvec3(sign*driveX,2.72,-6.44),glm::dvec3(.42,.37,1.13));
    constexpr int steps=8;
    for(bool upper:{false,true}){
        auto a=At(0,upper);
        for(int i=1;i<=steps;++i){
            const auto b=At(float(i)/steps,upper);
            const double bottom=std::min(a.y-a.half,b.y-b.half),top=std::max(a.y+a.half,b.y+b.half);
            const double rear=std::min(a.rear,b.rear),front=std::max(a.front,b.front);
            box(glm::dvec3(sign*(a.x+b.x)*.5,(top+bottom)*.5,(front+rear)*.5),
                glm::dvec3((b.x-a.x)*.5,(top-bottom)*.5,(front-rear)*.5));
            a=b;
        }
    }
}
}
