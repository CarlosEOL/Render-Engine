#include "ExplorerFlight.h"
#include <stdexcept>

void CheckBodyPhysics(){
    using namespace BodyPhysics;
    auto check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    auto a=Ship({1,0,0},{-4,0,0},20000),b=Ship({-1,0,0},{},40000);
    Resolve(a,b,{0,0,0},{1,0,0},.3,1.,0.);
    check(std::abs(a.velocity.x+2*b.velocity.x+4.)<1e-8 &&
          std::abs(a.velocity.x-b.velocity.x-4.)<1e-8,"Elastic impact momentum and restitution");
    check(std::abs(a.position.x-1.2)<1e-8 && std::abs(b.position.x+1.1)<1e-8,"Mass-weighted separation");
    Body wall;
    auto hull=Ship({1,0,0},{-6,0,2},22000);
    Resolve(hull,wall,{0,1,0},{1,0,0},.1);
    check(hull.angularVelocity.z<0 && hull.velocity.z<2 && glm::length(wall.velocity)==0,
          "Off-axis angular response, contact friction and static body");
    const Axes axes(1);
    hull=Ship({0,0,100},{0,0,2000},22000);
    check(PlayerContact(hull,axes,true,wall,axes,true,{0,0,-100}) && hull.position.z<-10 &&
          hull.velocity.z<0,"Swept ship hull catches high-speed crossings");
    auto walker=Suit({.3,0,0},{-3,0,0});
    check(PlayerContact(walker,axes,false,wall,axes,false,{1,0,0}) &&
          std::abs(walker.position.x-.64)<1e-8 && glm::length(walker.velocity)<1e-8,
          "Suit collision stops inward travel");
    walker=Suit({5,0,-3},{0,0,1});
    check(PlayerContact(walker,axes,false,wall,axes,true,{5,0,-7}) && walker.position.z<-4.,
          "Suit collides with swept wing");
    walker.position.z=-7;
    check(!PlayerContact(walker,axes,false,wall,axes,true,walker.position+V(0,0,-20)),
          "Suit can stop outside the hull");
    walker=Suit({0,-1.37,-10.2},{-2,0,0});
    const V beside{2,-1.37,-10.2};
    check(!PlayerContact(walker,axes,false,wall,axes,true,beside),
          "Retracted ramp leaves ground behind remote Explorer clear");
    const Ramp ramp{{0,-1.05,-4.8},{0,-2.25,-10.8}};
    check(PlayerContact(walker,axes,false,wall,axes,true,beside,ramp) && walker.position.x>1.35,
          "Walking alongside the remote ramp collides beyond the hull radius");
    ExplorerFlight ship;
    ship.Spawn(2,1.,1.,0.,{0,6371003.,0},6371000.);
    ship.velocity={10,-2,0};
    const auto level=[](V){return 6371000.;};
    ship.Advance(.25,{},level);
    check(ship.velocity.x>0 && ship.velocity.x<10 && !ship.grounded,"Surface contact preserves slip");
    ship.Advance(3.,{},level);
    check(ship.grounded && ship.Speed()==0,"Landing friction settles the craft");
}
