#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include "FleetVariants.h"
#include <glm/glm.hpp>
#include <cmath>

namespace AtmosphericFlight {
struct Effects {float trail=0,heat=0;};
inline constexpr double coatingOnset=.32;

inline float NoseRadius(unsigned variant,bool carrier,bool fighter){
    if(variant==Multiplayer::SiroccoHull)return 1.25f;
    return carrier?6.f:fighter?.34f:variant==Multiplayer::VigilHull?.19f:.72f;
}

// Instantaneous visual strengths. Use air-relative speed (m/s), density
// (kg/m^3), moisture (0 dry to 1 saturated), nose radius (m) and |sin AoA|.
inline Effects Sample(float speed,float density,float moisture,float noseRadius,float incidence){
    if(!(speed>0 && density>0) || !std::isfinite(speed) || !std::isfinite(density) ||
       !std::isfinite(moisture) || !std::isfinite(noseRadius) || !std::isfinite(incidence))return {};
    const auto fade=[](double low,double high,double value){
        const double t=std::clamp((value-low)/(high-low),0.,1.);
        return t*t*(3.-2.*t);
    };
    // Compute powers in double so even extreme transit speeds stay finite.
    const double v=speed,rho=density;
    Effects result;
    if(moisture>.35f && v<1050.){
        // Core pressure loss scales with circulation squared (AIAA 2008-4186).
        // Approximate the lift from trim plus incidence, capped near stall.
        const double q=.5*rho*v*v;
        const double lift=.58+3.*std::clamp(double(incidence),0.,.27);
        const double suction=q*lift*lift;
        // Small isentropic expansion: dT = dp/(rho cp). The weather channel
        // supplies a dew-point deficit proxy, not a measured air temperature.
        const double cooling=suction/(rho*1005.);
        const double deficit=18.*(1.-std::min(1.f,moisture));
        // Fade tenuous wakes and suppress liquid droplets in hot shock flow.
        result.trail=float(fade(350.,2900.,q)*fade(.35,.85,moisture)*
                           fade(-.65,2.4,cooling-deficit)*(1.-fade(380.,1050.,v)));
    }
    if(v>900.){
        // Sutton-Graves convective heat flux in W/m^2, using the Earth-air
        // coefficient for all atmospheres (NASA NTRS 20080013535).
        const double radius=std::max(.05f,noseRadius);
        const double flux=1.74153e-4*std::sqrt(rho/radius)*v*v*v;
        // Radiative equilibrium temperature at emissivity 0.84 is a brightness
        // proxy only. Fade out below the correlation's high-speed regime.
        const double kelvin=std::sqrt(std::sqrt(flux/(.84*5.670374419e-8)));
        result.heat=float(fade(900.,2000.,v)*fade(780.,2150.,kelvin));
    }
    return result;
}

// Six directional samples of the outer coat consumed by hot gas, in
// model space (+XYZ, -XYZ). The insulating structure has its own health.
// Quantized for replay and for ships handed between different pilots.
struct Coating {
    std::array<std::uint16_t,6> charred{};
    void Retain(const Coating& existing){
        for(std::size_t i=0;i<charred.size();++i)charred[i]=std::max(charred[i],existing.charred[i]);
    }
    void Expose(glm::dvec3 localVelocity,double density,float radius,double seconds){
        if(!(density>0. && seconds>0.))return;
        const double v2=glm::dot(localVelocity,localVelocity);
        if(!(v2>900.*900.))return;
        const double v=std::sqrt(v2);
        const auto heat=Sample(float(v),float(density),0,radius,0).heat;
        if(heat<=coatingOnset)return;
        // About fifteen seconds at peak brightness consumes a facing
        // surface. Oblique faces receive a smaller fraction of the flux.
        const double strength=(heat-coatingOnset)/(1.-coatingOnset);
        const double dose=65535.*std::min(seconds,15.)/15.*strength*strength;
        for(int i=0;i<3;++i){
            auto& side=charred[localVelocity[i]<0?3+i:i];
            side=std::uint16_t(std::min(65535.,side+std::round(dose*std::abs(localVelocity[i])/v)));
        }
    }
};
}
