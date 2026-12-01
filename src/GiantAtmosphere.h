#pragma once

#include "Astronomy.h"
#include "SaturnRings.h"
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>

namespace GiantAtmosphere {
inline constexpr double kmPerAu = Astronomy::metresPerAu / 1000;

struct Profile {
    double equatorialKm;
    double polarKm;
    double depthScale;
    glm::vec3 gas, haze, upperDeck, middleDeck, lowerDeck;
    glm::dvec3 windKmPerSecond;

    constexpr double RadiusAu() const { return equatorialKm/kmPerAu; }
    constexpr double FlatteningScale() const { return equatorialKm/polarKm; }
};

// Jupiter and Saturn use ammonia, hydrosulfide and water decks. The
// ice giants use upper haze, methane ice and a deep sulfide/haze deck.
inline constexpr Profile jupiter{71492,66854,.37,
    {.64f,.52f,.43f},{.93f,.81f,.68f},{.99f,.93f,.83f},{.80f,.52f,.33f},{.71f,.62f,.53f},{.13,-.07,.05}};
inline constexpr Profile saturn{SaturnRings::equatorialRadiusKm,SaturnRings::polarRadiusKm,1,
    {.61f,.51f,.40f},{.91f,.81f,.63f},{.98f,.92f,.82f},{.87f,.67f,.47f},{.76f,.73f,.66f},{.25,.12,-.055}};
inline constexpr Profile uranus{25559,24973,.58,
    {.38f,.65f,.68f},{.67f,.88f,.88f},{.75f,.91f,.90f},{.48f,.79f,.78f},{.29f,.56f,.61f},{-.09,.14,.08}};
inline constexpr Profile neptune{24764,24341,.64,
    {.34f,.53f,.70f},{.57f,.77f,.89f},{.66f,.84f,.95f},{.45f,.65f,.84f},{.26f,.42f,.62f},{-.40,.28,.16}};
inline constexpr const Profile* solarProfiles[]{&jupiter,&saturn,&uranus,&neptune};
inline constexpr int firstSolarGiant=4;
inline constexpr int lastSolarGiant=7;

inline const Profile* SolarProfile(bool solarSystem,int planet) {
    return solarSystem && planet>=firstSolarGiant && planet<=lastSolarGiant
        ?solarProfiles[planet-firstSolarGiant]:nullptr;
}

inline Profile Procedural(double radiusKm,double massEarth,double temperature,double daySeconds,
                          bool hydrogenGiant,const glm::vec3& color) {
    // q estimates centrifugal acceleration relative to gravity at the
    // equator. Use an illustrative flattening within the giant-planet range.
    const double omega=6.283185307179586/std::max(5.*3600,std::abs(daySeconds));
    const double radiusMetres=radiusKm*1000;
    const double gravity=3.986004418e14*massEarth/(radiusMetres*radiusMetres);
    const double flattening=glm::clamp(.65*omega*omega*radiusMetres/gravity,.002,.12);
    const double depth=glm::clamp((temperature/135.)*(10./gravity),.3,2.8);
    const auto gas=color*.70f;
    const auto haze=glm::mix(color,glm::vec3(.90f,.91f,.94f),.43f);
    const auto upper=glm::mix(color,glm::vec3(.95f,.92f,.85f),hydrogenGiant?.58f:.32f);
    const glm::dvec3 wind=hydrogenGiant?glm::dvec3(.16,-.07,.04):glm::dvec3(-.21,.12,.08);
    return {radiusKm,radiusKm*(1-flattening),depth,gas,haze,upper,color,color*.58f,wind};
}

inline glm::dvec3 EllipsoidCoordinates(const Profile& profile,const glm::dvec3& position,const glm::dvec3& pole) {
    return position+pole*glm::dot(position,pole)*(profile.FlatteningScale()-1.0);
}

inline double AltitudeKm(const Profile& profile,const glm::dvec3& position,const glm::dvec3& pole) {
    return (glm::length(EllipsoidCoordinates(profile,position,pole))-profile.RadiusAu())*kmPerAu;
}

inline float VolumeWeight(const Profile& profile,double altitudeKm) {
    return 1.f-static_cast<float>(glm::smoothstep(320.,1100.,altitudeKm/profile.depthScale));
}

// Preserve the approach through the thin cloud stack even if an interplanetary
// flight step would have crossed it. Travel outside the atmosphere is uncapped.
inline glm::dvec3 LimitFlight(const Profile& profile,const glm::dvec3& start,const glm::dvec3& delta,
        const glm::dvec3& pole,double seconds) {
    const double influenceKm=3600*profile.depthScale;
    const double distance=glm::length(delta);
    if(distance<=0 || seconds<=0)return delta;
    const auto direction=delta/distance;
    const auto localStart=EllipsoidCoordinates(profile,start,pole);
    const double altitude=(glm::length(localStart)-profile.RadiusAu())*kmPerAu;
    double entry=0;
    if(altitude>influenceKm){
        const auto localVelocity=EllipsoidCoordinates(profile,direction,pole);
        const auto ray=glm::normalize(localVelocity);
        const double closest=-glm::dot(localStart,ray);
        if(closest<=0)return delta;
        const double perpendicular=glm::length(glm::cross(localStart,ray));
        const double radius=profile.RadiusAu()+influenceKm/kmPerAu;
        if(perpendicular>=radius)return delta;
        entry=(closest-std::sqrt((radius-perpendicular)*(radius+perpendicular)))/glm::length(localVelocity);
        if(entry>=distance)return delta;
    }
    const double remaining=seconds*(1-entry/distance);
    const double peakKmPerSecond=profile.depthScale*glm::mix(18.,2600.,glm::smoothstep(100.*profile.depthScale,influenceKm,entry>0?influenceKm:altitude));
    const double travel=std::min(distance-entry,peakKmPerSecond*std::min(.15,remaining)/kmPerAu);
    return direction*(entry+travel);
}
}
