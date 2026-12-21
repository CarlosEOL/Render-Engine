#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace Kingfisher {
// The centre of each section follows the keel. A raised bow keeps the
// forward transducers clear of the spray chine along the lower hull.
struct Frame {float z,x,y,w,h;};
inline constexpr Frame keel[]{
    {-9.70f,5.61f, .04f,.26f,.29f},{-8.50f,5.53f, .02f,.67f,.58f},
    {-6.30f,5.41f,-.11f,.94f,.94f},{-3.70f,5.30f,-.25f,1.14f,1.21f},
    {-1.30f,5.26f,-.37f,1.24f,1.34f},{1.00f,5.25f,-.39f,1.27f,1.37f},
    { 3.65f,5.26f,-.39f,1.23f,1.35f},{6.70f,5.28f,-.36f,1.12f,1.27f},
    { 8.80f,5.29f,-.33f,1.03f,1.19f},{10.5f,5.30f,-.27f,.95f,1.12f},
    {11.15f,5.30f,-.24f,.91f,1.09f},{13.0f,5.29f,-.12f,.76f,.98f},
    {14.80f,5.24f, .09f,.53f,.81f},{15.80f,5.19f, .25f,.35f,.68f},
    {16.65f,5.14f, .47f,.16f,.47f},{17.00f,5.11f, .66f,.035f,.22f}
};

// Span sections for the gull wing, bow planes and canted vertical fins.
// "thickness" is the semi-thickness normal to the foil.
struct Foil {float x,y,aft,fore,thickness;};
inline constexpr Foil wing[]{
    {3.14f,.29f,-4.49f,2.36f,.37f},{4.10f,.52f,-4.65f,3.29f,.45f},
    {5.30f,.72f,-4.66f,3.98f,.52f},{6.45f,1.04f,-4.42f,4.02f,.51f},
    {7.82f,1.41f,-4.22f,3.44f,.47f},{9.50f,1.65f,-4.32f,2.31f,.41f},
    {10.9f,1.68f,-4.72f,1.13f,.36f},{12.4f,1.56f,-5.44f,-.37f,.32f},
    {13.8f,1.33f,-6.33f,-2.01f,.27f},{14.6f,1.21f,-6.91f,-3.05f,.24f},
    {15.1f,1.16f,-7.28f,-3.74f,.22f},{16.5f,1.13f,-8.21f,-5.82f,.16f}
};
inline constexpr Foil plane[]{
    {.52f,-.45f,4.85f,8.46f,.23f},{1.36f,-.43f,5.12f,8.05f,.22f},
    {3.14f,-.33f,5.47f,7.92f,.18f},{4.24f,-.19f,5.46f,8.56f,.24f},
    {5.30f,-.13f,5.38f,9.85f,.28f},{6.13f,-.07f,5.33f,9.24f,.24f},
    {7.42f,.12f,5.09f,7.68f,.18f},{8.56f,.31f,4.81f,6.03f,.12f},
    {9.05f,.45f,4.74f,5.07f,.05f}
};
inline constexpr Foil fin[]{
    {5.38f,.18f,-9.45f,-2.38f,.36f},{5.55f,1.06f,-9.53f,-4.80f,.29f},
    // Spread above the station's seven-metre collar before extending
    // beyond the sealed ramp at z = -10.8.
    {6.06f,1.80f,-9.72f,-5.97f,.24f},{6.92f,2.70f,-10.16f,-7.23f,.19f},
    {7.52f,3.32f,-10.55f,-8.16f,.15f},{7.89f,3.71f,-10.81f,-8.71f,.12f},
    {8.19f,4.10f,-11.00f,-9.35f,.08f},{8.24f,4.20f,-10.84f,-9.72f,.04f}
};

template<class Visit>
inline void Contacts(double s,Visit& box){
    auto add=[&](double x0,double x1,double y0,double y1,double z0,double z1){
        box({s*(x0+x1)*.5,(y0+y1)*.5,(z0+z1)*.5},{(x1-x0)*.5,(y1-y0)*.5,(z1-z0)*.5});
    };
    for(unsigned i=1;i<std::size(keel);++i){
        const auto &a=keel[i-1],&b=keel[i];
        add(std::min(a.x-a.w,b.x-b.w),std::max(a.x+a.w,b.x+b.w),
            std::min(a.y-a.h,b.y-b.h),std::max(a.y+a.h,b.y+b.h),a.z,b.z);
    }
    auto foils=[&](const auto& sections,bool vertical){
        for(unsigned i=1;i<std::size(sections);++i){
            const auto &a=sections[i-1],&b=sections[i];
            const float thickness=std::max(a.thickness,b.thickness);
            const float w=vertical?thickness:0, h=vertical?0:thickness;
            add(a.x-w,b.x+w,std::min(a.y,b.y)-h,std::max(a.y,b.y)+h,
                std::min(a.aft,b.aft),std::max(a.fore,b.fore));
        }
    };
    foils(wing,false);foils(plane,false);foils(fin,true);
    add(16.,17.,.71,1.55,-9.05,-4.70);
    add(4.95,5.57,-2.112,-1.61,-1.45,3.15);
    add(4.65,5.93,.72,1.58,-3.46,2.91);
    for(int index:{5,7}){
        const auto& r=wing[index];
        add(r.x-.19,r.x+.19,r.y-.1,r.y+.25,r.aft-.63,r.aft+.75);
    }
}

inline constexpr double ceiling=20000.;
struct Transect {
    std::array<double,9> depth{};
    bool ahead=false;
};
// Distances follow the surface, independent of pitch and bank. With the
// nose vertical only the sounding directly below the ship is meaningful.
template<class Depth>
inline Transect Profile(glm::dvec3 up,glm::dvec3 forward,double radius,Depth sample){
    Transect result;
    result.depth[0]=sample(up);
    const auto tangent=forward-up*glm::dot(forward,up);
    if(glm::dot(tangent,tangent)<1e-6 || radius<=1.)return result;
    result.ahead=true;
    const auto along=glm::normalize(tangent);
    for(unsigned i=1;i<result.depth.size();++i){
        const double angle=i*250./radius;
        result.depth[i]=sample(up*std::cos(angle)+along*std::sin(angle));
    }
    return result;
}
}
