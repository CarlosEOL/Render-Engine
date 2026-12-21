#pragma once
#include "PlanetWeather.h"

namespace CirrusWeather {
struct Wind {
    double head=0,right=0,speed=0;
    bool oriented=false;
};

// Resolve relative to the hull's horizontal bearing. Roll and camera
// free-look must not swap the side from which wind is arriving.
inline Wind Resolve(glm::dvec3 radial,glm::dvec3 nose,glm::dvec3 wind){
    const double radius=glm::length(radial);
    if(!(radius>1e-9))return {};
    radial/=radius;
    const auto tangent=wind-radial*glm::dot(wind,radial);
    const auto right=glm::cross(nose,radial);
    const double span=glm::length(right);
    if(!(span>.001))return {0,0,glm::length(tangent),false};
    const auto side=right/span;
    return {-glm::dot(tangent,glm::cross(radial,side)),glm::dot(tangent,side),glm::length(tangent),true};
}

struct Reading {
    Wind wind{};
    const char* conditions="";
    bool severe=false;
};

inline constexpr double ceiling=16000.;
inline Reading Sample(const PlanetWeather::State& sky,glm::dvec3 up,glm::dvec3 nose,
                      double altitude,double seconds){
    if(!sky.climate.atmosphere || altitude>=ceiling)return {};
    const glm::vec3 normal(up);
    const float metres=float(altitude);
    // Use the same surface column, gusts and height taper as the wing
    // wakes. Precipitation is sampled separately at probe altitude.
    auto wind=sky.dustWind>0?sky.dustWind*glm::cross(glm::vec3(0,1,0),normal):
                             PlanetWeather::SurfaceWind(sky,normal);
    Reading reading;
    using Forecast=Multiplayer::WeatherOverride;
    const auto mode=sky.ForecastAt(normal);
    if(sky.climate.waterCycle && sky.parameters.w>0 && metres<13800.f && mode!=Forecast::Clear){
        auto column=PlanetWeather::Conditions(sky,normal,0.f,seconds);
        if(glm::dot(column.wind,column.wind)>.001f)wind=column.wind;
        const auto local=metres==0.f?column:PlanetWeather::Conditions(sky,normal,metres,seconds);
        const auto* live=sky.ObservationAt(normal);
        if(local.rain+local.snow>=.012f){
            if(mode==Forecast::Thunderstorm || (live && live->code>=95) || local.thunderTime>=0){
                reading.conditions="THUNDER";
                reading.severe=true;
            }else if(mode==Forecast::Blizzard){
                reading.conditions="BLIZZARD";
                reading.severe=true;
            }else reading.conditions=local.snow>local.rain?"SNOW":"RAIN";
        }else if(local.dust>.1f)reading.conditions="DUST";
    }
    wind*=1.f-glm::smoothstep(12000.f,float(ceiling),metres);
    reading.wind=Resolve(up,nose,glm::dvec3(wind));
    return reading;
}
}
