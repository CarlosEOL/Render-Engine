#pragma once
#include "FleetVariants.h"
#include "VigilWing.h"
#include <array>
#include <cmath>
#include <glm/glm.hpp>

// Local X/Z footprints shared by the cabin fittings, suit and camera.
namespace CombatDeck {
// Extra pressure-deck width on each side between the escort's drive pods.
inline constexpr float wingBay=.90f;
inline constexpr glm::vec3 emitter(0,3.22f,-1.45f);
inline constexpr float lensRadius=.26f;
// Local unit bearings only. The lower limit keeps the dorsal emitter
// above the wing roots and the upper limit keeps the sight basis stable.
inline bool TurretAim(glm::vec3 local){
    if(!(std::abs(glm::dot(local,local)-1.f)<.001f && local.y>=-.052f && local.y<=.992f))return false;
    // The return wings rise above the optic in both rear quarters. Use the
    // same sections as ship collision, with clearance for the pulse width.
    if(local.y>.12f || local.z>=0.f || std::abs(local.x)<.2f)return true;
    bool clear=true;
    VigilWing::Contacts(local.x<0?-1.:1.,[&](glm::dvec3 centre,glm::dvec3 half){
        if(!clear || centre.y+half.y<2.1)return;
        const auto offset=centre-glm::dvec3(CombatDeck::emitter);
        double nearT=0,farT=20;
        for(int k=0;k<3;++k){
            const double r=half[k]+.08;
            if(std::abs(local[k])<1e-6f){
                if(std::abs(offset[k])>r)return;
                continue;
            }
            const auto a=(offset[k]-r)/local[k],b=(offset[k]+r)/local[k];
            nearT=std::max(nearT,std::min(a,b));farT=std::min(farT,std::max(a,b));
            if(nearT>farT)return;
        }
        clear=false;
    });
    return clear;
}

// Polar plot on both the physical monitor and its magnified camera feed.
// Sample level fire once. The live interlock uses the exact elevated ray.
inline constexpr int sectors=72;
inline glm::vec2 Direction(int i){
    const float theta=6.283185307f*i/sectors;
    return {std::sin(theta),std::cos(theta)};
}
inline bool LevelClear(int i){
    static const auto level=[]{
        std::array<bool,sectors> result{};
        for(int j=0;j<sectors;++j){
            const auto d=Direction(j)+Direction(j+1);
            result[j]=TurretAim(glm::normalize(glm::vec3(-d.x,0,d.y)));
        }
        return result;
    }();
    return level[i];
}
enum class Layout { Standard, Interceptor, Rotunda, Escort };
constexpr Layout For(unsigned variant,bool fighter){
    if(variant==Multiplayer::KestrelHull)return Layout::Interceptor;
    if(variant==Multiplayer::VigilHull)return Layout::Escort;
    return fighter && !variant?Layout::Rotunda:Layout::Standard;
}
struct Bay {
    float x0,x1,z0,z1;
    bool Blocks(glm::vec2 p,float radius)const{
        const auto d=p-glm::clamp(p,glm::vec2(x0,z0),glm::vec2(x1,z1));
        return glm::dot(d,d)<radius*radius;
    }
};
inline constexpr Bay rack{.14f,1.51f,-2.98f,-1.13f},cabinet{-1.51f,-1.04f,-1.73f,-.32f};
// Centre the path in the service gap before a shoulder reaches either
// corner. The floor stripes and gentle longitudinal steering use this curve.
inline float InterceptorLane(float z){
    const float x=.5f*(rack.x0+cabinet.x1);
    return x*glm::smoothstep(-4.18f,-3.48f,z)*(1.f-glm::smoothstep(-.60f,.14f,z));
}
inline constexpr Bay capacitor{1.005f,1.51f,-2.22f,-.86f};
inline constexpr Bay console{-1.51f-wingBay,-.55f-wingBay,-2.06f,-1.02f};
inline bool Blocked(Layout layout,glm::vec2 p,float radius){
    if(layout==Layout::Interceptor)return rack.Blocks(p,radius) || cabinet.Blocks(p,radius);
    if(layout==Layout::Rotunda)return capacitor.Blocks({glm::abs(p.x),p.y},radius);
    if(layout==Layout::Escort)return console.Blocks(p,radius);
    return false;
}
}
