#pragma once
#include "CapitalYacht.h"
#include <glm/glm.hpp>
#include <array>

namespace GrandDeck {
// Ship-space frame stations. From the docking cabin forward the keel
// splits in two, leaving a sightline below the promenade's supporting arch.
namespace Forebody {
struct Frame {
    float z,channel,meridian,vespera,scale;
    constexpr float Outside(bool night)const{return night?vespera:meridian;}
};
inline constexpr std::array<Frame,14> frames{{
    {-10.80f,4.20f,18.70f,19.60f,.92f},
    {  0.00f,4.42f,21.90f,21.10f,1},
    { 10.00f,4.94f,24.14f,23.66f,1},
    { 22.00f,5.74f,28.70f,33.22f,1},
    { 39.00f,6.91f,33.66f,34.04f,1},
    { 56.00f,8.12f,35.52f,30.48f,1},
    { 73.00f,9.32f,34.18f,28.03f,1},
    { 88.00f,10.44f,31.01f,27.28f,1},
    {101.00f,11.40f,27.96f,25.54f,1},
    {111.00f,12.12f,25.35f,23.31f,.98f},
    {122.00f,12.89f,22.31f,20.18f,.91f},
    {131.00f,13.60f,19.76f,18.02f,.80f},
    {136.00f,14.29f,17.90f,16.46f,.59f},
    {float(CapitalYacht::bow),15.03f,16.72f,15.73f,.28f}
}};
// The high shoulders start behind the hangar walls. Their lower skin
// stays above the brake jets. The two hulls have different planforms.
struct Shoulder {
    float z,inner,meridian,vespera,scale;
    constexpr float Outside(bool night)const{return night?vespera:meridian;}
};
inline constexpr std::array<Shoulder,15> shoulders{{
    {-43,26.56f,27.01f,28.44f,.19f},
    {-34,26.14f,29.75f,36.75f,.75f},
    {-22,26.24f,32.70f,41.80f,.94f},
    {-11,26.03f,34.43f,float(CapitalYacht::beam),1},
    { -3,15.22f,35.68f,42.21f,1},
    { 15,14.50f,39.56f,38.16f,1},
    { 33,16.20f,42.31f,36.56f,1},
    { 47,18.10f,float(CapitalYacht::beam),38.16f,1},
    { 64,19.23f,42.03f,41.93f,1},
    { 79,19.63f,39.52f,40.25f,1},
    { 92,19.96f,36.10f,34.45f,1},
    {104,19.06f,32.11f,27.93f,.95f},
    {115,18.23f,27.30f,22.27f,.83f},
    {124,17.11f,22.72f,18.29f,.57f},
    {129,16.41f,18.52f,16.72f,.19f}
}};
// Leave the working lower lift shaft centred on z=-2.5 entirely clear.
inline constexpr float deckStart=-1.18f,deckEnd=106.f,soffit=5.54f,deck=7.94f;
}

// Shared by ship contacts and weapons hits. Keep separate boxes across
// the two keels and along the shorter overhead bridge between them.
template<class Visit>
inline void ForebodyBoxes(bool night,Visit box){
    using namespace Forebody;
    box(glm::dvec3(0,(soffit+deck)*.5,(deckEnd+deckStart)*.5),
        glm::dvec3(12.2,(deck-soffit)*.5,(deckEnd-deckStart)*.5));
    for(double sign:{-1.,1.}){
        auto band=[&](float a,float b,double inner,double outer,double low,double high){
            box(glm::dvec3(sign*(inner+outer)*.5,(low+high)*.5,(a+b)*.5),
                glm::dvec3((outer-inner)*.5,(high-low)*.5,(b-a)*.5));
        };
        for(size_t i=1;i<frames.size();++i){
            const auto& a=frames[i-1];const auto& b=frames[i];
            const double scale=(a.scale+b.scale)*.5;
            band(a.z,b.z,(a.channel+b.channel)*.5,(a.Outside(night)+b.Outside(night))*.5,
                 3.4-5.18*scale,3.4+4.38*scale);
        }
        for(size_t i=1;i<shoulders.size();++i){
            const auto& a=shoulders[i-1];const auto& b=shoulders[i];
            const double scale=(a.scale+b.scale)*.5;
            band(a.z,b.z,(a.inner+b.inner)*.5,(a.Outside(night)+b.Outside(night))*.5,
                 5.8-2.17*scale,5.8+2.04*scale);
        }
    }
}
}
