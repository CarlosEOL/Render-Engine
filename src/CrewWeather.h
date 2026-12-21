#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace CrewWeather {
// Bind-space bands from boots to head. Levels travel with the wearer,
// independent of garment detail, camera mode and the planet's time scale.
struct Exposure {
    glm::vec4 blood{},water{},mud{},snow{};
    glm::vec2 wind{}; // wearer-local X/Z in metres per second

    // Rain and snowfall are sustained local intensities. Splatter and
    // mudSplash are one-off amounts, e.g. from a single muddy footfall.
    void Advance(float seconds,float immersion,float splatter,float rain,float snowfall,
                 float mudSplash,glm::vec2 localWind){
        const float dt=std::max(0.f,seconds);
        const auto level=[](float x){return glm::clamp(x,0.f,1.f);};
        rain=level(rain);
        snowfall=level(snowfall);
        immersion=level(immersion);
        const float speed=glm::length(localWind);
        if(speed>.001f && std::isfinite(speed)){
            localWind*=std::min(1.f,60.f/speed);
            wind=glm::mix(wind,localWind,1.f-std::exp(-6.f*dt));
        }else wind={}; // no residual gust in a shelter

        const float deposit=splatter>0?.25f+.75f*std::sqrt(level(splatter)):0.f;
        const float soak=1.f-std::exp(-dt*.32f);
        const float settle=1.f-std::exp(-dt*.094f*snowfall);
        constexpr float splashHeight[]={1.f,.45f,.075f,0.f};
        constexpr float catchment[]={.53f,.35f,.83f,1.f};
        for(int i=0;i<4;++i){
            const float submerged=glm::smoothstep(.25f*i,.25f*(i+1),immersion);
            const float wash=dt*(submerged/12.f+rain/50.f);
            blood[i]=level(std::max(0.f,blood[i]-dt/240.f-wash)+deposit);
            mud[i]=level(std::max(0.f,mud[i]-dt/600.f-1.7f*wash)+
                         level(mudSplash)*splashHeight[i]*(1.f-submerged));

            // Newly fallen snow lies on exposed regions only. Melting
            // leaves damp fabric even after the wearer moves indoors.
            const float melt=std::min(snow[i],dt*((1.f-snowfall)/125.f+rain*.16f));
            snow[i]-=melt;
            snow[i]+=std::max(0.f,catchment[i]-snow[i])*settle;
            snow[i]=std::min(snow[i],1.f-submerged);
            float& wet=water[i];
            wet=level(std::max(submerged,wet-dt/180.f+.88f*melt));
            wet+=std::max(0.f,rain-wet)*soak;
        }
    }
};
}
