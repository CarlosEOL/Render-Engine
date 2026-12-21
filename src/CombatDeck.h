#pragma once
#include "FleetVariants.h"
#include "VigilWing.h"
#include "CruiseGunneryLayout.h"
#include "HeavyFleetParts.h"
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
inline bool InElevation(glm::vec3 local){
    return std::abs(glm::dot(local,local)-1.f)<.001f && local.y>=-.052f && local.y<=.992f;
}
inline bool Crosses(glm::vec3 origin,glm::vec3 ray,glm::dvec3 centre,glm::dvec3 half,double reach){
    const auto offset=centre-glm::dvec3(origin);
    double nearT=0;
    for(int k=0;k<3;++k){
        const double r=half[k]+.08;
        if(std::abs(ray[k])<1e-6f){
            if(std::abs(offset[k])>r)return false;
            continue;
        }
        const auto a=(offset[k]-r)/ray[k],b=(offset[k]+r)/ray[k];
        nearT=std::max(nearT,std::min(a,b));reach=std::min(reach,std::max(a,b));
        if(nearT>reach)return false;
    }
    return true;
}
inline bool TurretAim(glm::vec3 local){
    if(!InElevation(local))return false;
    // The return wings rise above the optic in both rear quarters. Use the
    // same sections as ship collision, with clearance for the pulse width.
    if(local.y>.12f || local.z>=0.f || std::abs(local.x)<.2f)return true;
    bool clear=true;
    VigilWing::Contacts(local.x<0?-1.:1.,[&](glm::dvec3 centre,glm::dvec3 half){
        if(!clear || centre.y+half.y<2.1)return;
        if(Crosses(emitter,local,centre,half,20))clear=false;
    });
    return clear;
}

inline constexpr int Battery(unsigned variant,int seat){
    if(variant==Multiplayer::VigilHull && seat==4)return 0;
    if(Multiplayer::GrandYacht(variant) && seat>=CruiseGunnery::firstSeat && seat<CruiseGunnery::firstSeat+2)
        return seat-CruiseGunnery::firstSeat;
    return -1;
}
inline constexpr glm::vec3 Emitter(unsigned variant,int seat){
    return Multiplayer::GrandYacht(variant)?CruiseGunnery::Gun(Battery(variant,seat)):emitter;
}
inline bool TurretAim(glm::vec3 local,unsigned variant,int seat){
    const int index=Battery(variant,seat);
    if(index<0)return false;
    if(variant==Multiplayer::VigilHull)return TurretAim(local);
    if(!InElevation(local))return false;
    const auto origin=CruiseGunnery::Gun(index);
    if(local.y<0){
        // Reject the ray while it still crosses the raised bridge roof.
        if(Crosses(origin,local,{0,22.2,.8},{11.92,2.1,15.35},35))return false;
        // Solstice's stern crown and Halcyon's high foils can intersect
        // shallow downward shots even after the ray clears the roof.
        if(variant==Multiplayer::SolsticeHull || variant==Multiplayer::HalcyonHull){
            bool clear=true;
            HeavyFleet::ExtraBoxes(variant,[&](glm::dvec3 c,glm::dvec3 h){
                if(clear && c.y+h.y>14 && Crosses(origin,local,c,h,210))clear=false;
            });
            if(!clear)return false;
        }
    }
    // Even a level shot can strike the other battery across the beam.
    const auto other=CruiseGunnery::Gun(1-index)-origin;
    const auto closest=other-local*glm::max(0.f,glm::dot(other,local));
    return glm::dot(closest,closest)>.58f*.58f;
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
inline bool LevelClear(int i,unsigned variant,int seat){
    if(variant==Multiplayer::VigilHull)return LevelClear(i);
    const auto d=Direction(i)+Direction(i+1);
    return TurretAim(glm::normalize(glm::vec3(-d.x,0,d.y)),variant,seat);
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
