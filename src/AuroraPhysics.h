#pragma once

#include <glm/glm.hpp>
#include <array>
#include <cmath>
#include <vector>

namespace AuroraPhysics {
// Earth reference atmosphere. The renderer scales the altitude coordinate
// for smaller planets. See docs/PLANET_WEATHER_AND_ACCRETION.md for sources.
inline constexpr int heights=276,energies=33;
inline constexpr double greenSeconds=.7,redSeconds=110.;

// Representative acceleration region, not conditions measured at the player.
// v_A = B / sqrt(mu_0 rho). Use a proton plasma and SI units, return km/s.
inline double AlfvenSpeedKmS(){
    constexpr double field=100e-9,protonsPerM3=4e6,protonKg=1.67262e-27;
    return .001*field/std::sqrt(1.25663706e-6*protonsPerM3*protonKg);
}

// Approximate the 1976 US Standard Atmosphere with log-linear intervals.
// Height in km, pressure in Pa, mass density in kg/m^3.
struct Layer { double km,pressure,density; };
inline Layer AtmosphereAt(double km){
    static constexpr Layer layers[]{
        {75,2.3881,3.9921e-5},{80,1.0525,1.8458e-5},{90,.18435,3.4400e-6},
        {100,.032012,5.6044e-7},{110,.0071493,9.6734e-8},{120,.0025366,2.2199e-8},
        {130,.0012503,8.1494e-9},{140,7.2029e-4,3.8313e-9},{150,4.5422e-4,2.0752e-9},
        {160,3.0394e-4,1.2336e-9},{180,1.5272e-4,5.1940e-10},{200,8.4736e-5,2.5407e-10},
        {225,4.4321e-5,1.1839e-10},{250,2.4762e-5,6.0706e-11},{275,1.4494e-5,3.3294e-11},
        {300,8.7704e-6,1.9159e-11},{325,5.4400e-6,1.1419e-11},{350,3.4446e-6,7.0011e-12}
    };
    Layer lower=layers[0];
    for(const Layer& upper:layers){
        if(km<=lower.km)return lower;
        if(km<=upper.km){
            const double f=(km-lower.km)/(upper.km-lower.km);
            return {km,lower.pressure*std::pow(upper.pressure/lower.pressure,f),
                       lower.density*std::pow(upper.density/lower.density,f)};
        }
        lower=upper;
    }
    return lower;
}

// Pre-integrate over incoming electron energy once, outside the ray march.
// The differential number flux is proportional to E exp(-E/E0). Multiply
// by E and normalize so changing spectral hardness preserves incident power.
inline std::vector<glm::vec4> BuildProfile(){
    constexpr int bins=120;
    using Spectrum=std::array<double,bins>;
    Spectrum keV{},stopping{};
    for(int i=0;i<bins;++i){
        // Log bins resolve the soft tail. The quadrature weight dE is
        // proportional to E, giving the third factor of E below.
        keV[i]=.05*std::pow(30./.05,(i+.5)/bins);
        stopping[i]=4.6e-6*std::pow(keV[i],1.65);
    }
    const auto spectrum=[&](double e0){
        Spectrum weights{};
        double sum=0;
        for(int i=0;i<bins;++i){
            const double e=keV[i];
            weights[i]=e*e*e*std::exp(-e/e0);
            sum+=weights[i];
        }
        for(auto& w:weights)w/=sum;
        return weights;
    };
    const Spectrum soft=spectrum(.23);
    std::array<Spectrum,energies> incident{};
    for(int j=0;j<energies;++j)incident[j]=spectrum(.5+.125*j);
    std::vector<glm::vec4> result(heights*energies);
    for(int k=0;k<heights;++k){
        const Layer air=AtmosphereAt(75.+k);
        const double gravity=9.80665*std::pow(6371./(6371.+air.km),2);
        const double column=.1*air.pressure/gravity; // kg/m^2 to g/cm^2
        Spectrum loss{};
        double diffuse=0;
        for(int i=0;i<bins;++i){
            // Lazarev deposition (Lawlor & Genetti, section 2.1). Extension
            // below 1 keV is illustrative for the soft, high-altitude tail.
            const double r=column/stopping[i];
            const double rate=4.2*r*std::exp(-r*r-r)+.48*std::exp(-17.4*std::pow(r,1.37));
            loss[i]=rate*air.density*100./stopping[i]; // fraction per vertical km
            diffuse+=loss[i]*soft[i];
        }
        // Competing radiative and collision rates. Effective coefficients
        // for a mixed neutral gas in m^3/(kg s), not a chemistry solver.
        const double green=1./(1.+greenSeconds*2.2e6*air.density);
        const double red=1./(1.+redSeconds*6.0e7*air.density);
        for(int j=0;j<energies;++j){
            double direct=0;
            for(int i=0;i<bins;++i)direct+=loss[i]*incident[j][i];
            result[j*heights+k]=glm::vec4(float(direct),float(diffuse),float(green),float(red));
        }
    }
    return result;
}
}
