#pragma once
#include "SiroccoEntry.h"
#include <limits>
#include <stdexcept>

inline void CheckSiroccoEntry(){
    using namespace SiroccoEntry;
    using V=glm::dvec3;
    constexpr double rho=.0012;
    const V velocity(0,-5200,5200);
    if(Sample(velocity,0.,{},false).state!=State::Vacuum ||
       Sample(velocity,rho,{},true).state!=State::Grounded ||
       Sample({0,0,900},rho,{},false).state!=State::Standby ||
       Sample(velocity,std::numeric_limits<double>::quiet_NaN(),{},false).state!=State::NoSignal ||
       Sample({0,0,std::numeric_limits<double>::infinity()},rho,{},false).state!=State::NoSignal)
        throw std::runtime_error("Sirocco retained entry guidance without valid airflow");

    const auto even=Sample(velocity,rho,{},false);
    const float radius=AtmosphericFlight::NoseRadius(Multiplayer::SiroccoHull,false,false);
    if(even.state!=State::Tracking || std::abs(even.pressureKPa-32.448)>1.e-6 ||
       std::abs(even.target-45.)>1.e-6 || std::abs(even.pitch-even.target)>1.e-6 ||
       !even.Scorching() || even.heat!=AtmosphericFlight::Sample(float(glm::length(velocity)),
                                                                float(rho),0,radius,0).heat)
        throw std::runtime_error("Sirocco pressure, pitch or heating differs from the atmospheric model");
    const auto tail=Sample({0,0,-3000},rho,{},false);
    const auto port=Sample({2400,0,1100},rho,{},false);
    const auto starboard=Sample({-2400,0,1100},rho,{},false);
    if(tail.state!=State::Reverse || tail.face!=Stern || port.face!=Port || starboard.face!=Starboard ||
       port.slip>=0 || std::abs(starboard.slip+port.slip)>1.e-6 || Sample({0,1300,1000},rho,{},false).pitch>=0)
        throw std::runtime_error("Sirocco reversed a flow cue or aimed the shield tail first");

    AtmosphericFlight::Coating coating;
    coating.Expose({0,0,7400},rho,radius,4.);
    const auto worn=Sample({0,0,7400},rho,coating,false);
    if(worn.face!=Nose || !(worn.remaining>0. && worn.remaining<1.) || worn.target<=45.)
        throw std::runtime_error("Sirocco did not transfer load away from the worn nose");
    const double a=glm::radians(worn.target);
    const V corrected=7400.*V(0,-std::sin(a),std::cos(a));
    const auto before=coating.charred;
    coating.Expose(corrected,rho,radius,1.);
    const auto loss=[&](Face f){return (coating.charred[f]-before[f])/(65535.-before[f]);};
    if(loss(Nose)<=0. || std::abs(loss(Nose)-loss(Belly))>.00005)
        throw std::runtime_error("Sirocco target did not balance fractional coating consumption");
    coating.charred[Belly]=65535;
    const auto bare=Sample(corrected,rho,coating,false);
    if(bare.state!=State::Bare || bare.face!=Belly || bare.remaining!=0.)
        throw std::runtime_error("Sirocco offered a balancing target with a spent belly shield");
}
