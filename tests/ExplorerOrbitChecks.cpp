#include "ExplorerFlight.h"
#include <iostream>
#include <stdexcept>

void CheckExplorerOrbit(){
    auto check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    constexpr double earth=6371000.,low=earth+400000.,high=earth+3700000.;
    auto surface=[](glm::dvec3){return 6371000.;};
    ExplorerFlight ship;
    check(ship.Spawn(2,1,1,1,{low,0,0},earth),"Orbit test launch");
    const double circular=std::sqrt(ship.mu/low);
    const auto normal=glm::normalize(glm::dvec3(0,1,2));
    ship.velocity=normal*circular;
    const auto circle=ship.Orbit();
    check(std::abs(circle.periapsis-400000.)<1e-7 && std::abs(circle.apoapsis-400000.)<1e-7 &&
          circle.eccentricity<1e-12 && std::abs(circle.period-5545.)<5.,"Earth circular elements");
    check(ship.CanWarp({}) && !ship.CanWarp({0,1,0}),"Manual thrust must cancel coast warp");
    auto ellipse=ship,escape=ship,intersect=ship;
    const double fuel=ship.fuel;
    ship.Advance(100.25*circle.period,{},surface);
    check(glm::distance(ship.position,normal*low)<1.e-4 &&
          glm::distance(ship.velocity,glm::dvec3(-circular,0,0))<1.e-7 &&
          ship.fuel==fuel && ship.throttle==0,"Hundred-orbit coast and phase");
    ellipse.velocity*=std::sqrt(2.*high/(low+high));
    const auto orbit=ellipse.Orbit();
    check(std::abs(orbit.periapsis+earth-low)<1.e-7 && std::abs(orbit.apoapsis+earth-high)<1.e-7 &&
          std::abs(orbit.eccentricity-(high-low)/(high+low))<1.e-12,"Eccentric apsides");
    const auto h=glm::cross(ellipse.position,ellipse.velocity);
    ellipse.Advance(orbit.period*.5,{},surface);
    check(glm::distance(ellipse.position,glm::dvec3(-high,0,0))<1.e-6 &&
          glm::distance(h,glm::cross(ellipse.position,ellipse.velocity))<glm::length(h)*1.e-12,
          "Correct apoapsis and angular momentum");
    for(int i=0;i<2000;++i)ellipse.Advance(orbit.period/4000.,{},surface);
    check(glm::distance(ellipse.position,glm::dvec3(low,0,0))<1.e-4,"Frame-independent elliptic coast");
    escape.velocity*=1.5;
    check(escape.Orbit().period==0 && std::isinf(escape.Orbit().apoapsis),"Hyperbolic elements");
    const auto start=escape;
    escape.Advance(4000,{},surface);
    check(escape.Escaping(),"Hyperbolic coast");
    escape.velocity=-escape.velocity;
    escape.Advance(4000,{},surface);
    check(glm::distance(escape.position,start.position)<1.e-5 &&
          glm::distance(escape.velocity,-start.velocity)<1.e-8,"Time reversible escape trajectory");
    // A steep inbound hyperbola exercises the solve on both sides of periapsis.
    // In scaled units mu=1, e=5, q=2, and the semilatus rectum is 12.
    const double angle=-std::acos((12./40.-1.)/5.);
    glm::dvec3 inbound(40.*std::cos(angle),40.*std::sin(angle),0.);
    auto flyby=glm::dvec3(-std::sin(angle),5.+std::cos(angle),0.)/std::sqrt(12.);
    check(KeplerCoast::Advance(inbound,flyby,1.,200.,1.) && glm::dot(inbound,flyby)>0 &&
          std::abs(glm::length(glm::cross(inbound,flyby))-std::sqrt(12.))<1.e-8,
          "Fast hyperbolic periapsis passage");
    // Barker's equation at true anomaly pi/2 gives r=2q and t=4*sqrt(2*q^3/mu)/3.
    auto parabolic=start;
    parabolic.velocity=normal*parabolic.EscapeSpeed();
    parabolic.Advance(4.*std::sqrt(2.)*low/(3.*circular),{},surface);
    check(glm::distance(parabolic.position,normal*(2.*low))<1.e-5,"Parabolic coast");
    intersect.velocity={-3000.,120.,0};
    const auto before=intersect;
    check(!KeplerCoast::Advance(intersect.position,intersect.velocity,intersect.mu,3000.,earth+240000.) &&
          intersect.position==before.position && intersect.velocity==before.velocity,
          "A long coast cannot tunnel through atmosphere or terrain");
    auto burn=start;
    burn.velocity={};
    burn.mu=1.e-12; // Isolate the burn from gravitational acceleration.
    burn.fuel=100.;
    burn.Advance(5.,{0,0,1},surface);
    const double expected=ExplorerFlight::exhaustMps*std::log1p(100./ExplorerFlight::dryKg);
    check(std::abs(burn.Speed()-expected)<1.e-8 && burn.fuel==0 && burn.throttle==0,
          "Variable-mass burn and partial last impulse");
    auto prograde=start;
    prograde.velocity=normal*circular;
    prograde.Toggle(ExplorerFlight::Assist::Escape,{});
    prograde.Advance(.1,{},surface);
    check(glm::dot(prograde.thrustDirection,normal)>.9999 && prograde.fuel<fuel,
          "Orbital escape burns prograde");
    ExplorerFlight landing;
    landing.Spawn(2,1,1,0,{earth+40.,0,0},earth);
    landing.Advance(1.,{},surface);
    check(landing.impactSpeed==0.,"Gravity alone must not count as impact");
    landing.Advance(3.,{},surface);
    check(landing.grounded && landing.impactSpeed>26. && landing.impactSpeed<29. &&
          landing.impactDelta==glm::dvec3(landing.impactSpeed,0,0),"Peak terrain impulse and direction");
    landing.Advance(.01,{},surface);
    check(landing.impactSpeed==0. && landing.impactDelta==glm::dvec3(0),"Impact must be reported only once");
    std::cout<<"Explorer Kepler coasts, apsides, atmospheric boundary and variable-mass burns passed\n";
}
