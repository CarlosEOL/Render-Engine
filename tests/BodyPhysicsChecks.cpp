#include "ExplorerFlight.h"
#include "ShipCollision.h"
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
    {
        using namespace Multiplayer;
        const V origin(0,6900000,0);
        ShipState first,second;
        first.body=second.body=2;
        first.owner=ShipId(0,1);second.owner=ShipId(0,2);
        first.position=origin+V(400,0,-5);second.position=origin+V(400,0,5);
        first.velocity={8000,0,8};second.velocity={8000,0,-8};
        const auto saved=first,other=second;
        check(ShipCollision::Resolve(first,origin-V(0,0,6.5),second,origin+V(0,0,6.5)) &&
              first.health==second.health && first.health<1 && first.health>.5 &&
              first.velocity.z<0 && second.velocity.z>0 &&
              glm::length(first.velocity+second.velocity-V(16000,0,0))<1.e-7,
              "Two ships owned by one player must exchange momentum and share impact damage");
        const float health=first.health;
        const auto p=first.position,q=second.position;
        first.position+=first.velocity*.05;second.position+=second.velocity*.05;
        check(!ShipCollision::Resolve(first,p,second,q) && first.health==health && second.health==health,
              "Departing contact charged the same hit again");
        first=saved;second=other;first.velocity.z=2;second.velocity.z=-2;
        check(ShipCollision::Resolve(first,origin-V(0,0,7),second,origin+V(0,0,7)) &&
              first.health==1 && second.health==1,"Shared orbital speed damaged a gentle contact");
        first=saved;second=other;
        first.position=origin+V(0,0,90);second.position=origin-V(0,0,90);
        first.velocity={0,0,1800};second.velocity=-first.velocity;
        V pushA{},pushB{};
        check(ShipCollision::Resolve(first,origin-V(0,0,90),second,origin+V(0,0,90),false,false,{},&pushA,&pushB) &&
              first.position.z<second.position.z && !first.health && !second.health && pushA.z>0 && pushB.z<0,
              "Fast crossing tunnelled through the opposing ship");
        first=saved;second=other;
        first.position=origin-V(0,0,10);second.position=origin;
        first.velocity={8000,0,70};second.velocity={8000,0,0};
        check(ShipCollision::Resolve(first,origin-V(0,0,13),second,origin,false,true,{},&pushA,&pushB) &&
              !first.health && !second.health && pushA.z>30 && pushB.z< -30 &&
              std::abs(pushA.x)<.01 && std::abs(pushB.x)<.01,
              "Cockpit motion must include a fixed hull and exclude common orbital velocity");
        const Axes rolled(V(0,1,0),V(-1,0,0),V(0,0,1));
        check(ShipCollision::SeatMotion(rolled,{0,-20,0},{1,0,0},{0,0,2})==V(22,0,0),
              "Cockpit orientation and angular impulse");
        for(double speed:{2.,5.}){
            first=saved;second=other;first.grounded=first.powered=second.grounded=1;
            first.position=origin-V(0,0,11.2);first.velocity={0,0,speed};
            second.position=origin;second.velocity={};
            check(ShipCollision::Resolve(first,origin-V(0,0,13),second,origin) &&
                  first.velocity==V(0) && second.position==origin && first.health==second.health &&
                  (first.health<1)==(speed>4),"Taxi into a parked ship did not stop or share damage correctly");
            const auto remaining=first.health;
            ShipCollision::Resolve(first,first.position,second,origin);
            check(first.health==remaining && second.health==remaining,"Stationary contact kept causing damage");
        }
        first=saved;second=other;
        first.grounded=second.grounded=1;first.position=second.position=origin;
        first.velocity=second.velocity={};
        check(ShipCollision::Advance(first,{origin+V(0,8,0),{0,-12,0},true},second,ShipCollision::Previous(second)) &&
              !first.grounded && first.position.y>origin.y+2. && second.position==origin &&
              first.health<1 && second.health<1,"Terrain touchdown hid a prior hit on a parked roof");
        first=saved;second=other;
        first.grounded=first.powered=second.grounded=second.carrier=second.cargoOpen=1;
        second.position=origin;second.velocity={};first.position=origin-V(0,0,73);first.velocity={0,0,5};
        check(!ShipCollision::Resolve(first,origin-V(0,0,75),second,origin),
              "Open ramp blocked an aligned taxi before its front wheels could board");
        for(unsigned variant=0;variant<=LastHull+2;++variant){
            first=saved;second=other;
            second.owner=ShipId(1,0);second.position=origin;second.velocity={};
            second.variant=std::uint16_t(variant<=LastHull?variant:0);
            second.fighter=variant==LastHull+1;
            second.carrier=CarrierVariant(variant) || variant==LastHull+2;
            second.grounded=!Station(variant);
            first.position=origin+V(0,0,8);first.velocity={0,0,-14};
            check(ShipCollision::Resolve(first,origin+V(0,0,390),second,origin) &&
                  second.position==origin && second.velocity==V(0) &&
                  first.health<1 && second.health<1,"Hull type or parked ship escaped impact damage");
        }
        first=saved;second=other;
        second.variant=EnduranceHull;second.position=origin;second.velocity={};
        first.position=origin+V(0,RingDrive::axisHeight,RingDrive::radius);
        check(ShipCollision::Intersects(first,first.position,second,origin),
              "Endurance outer ring missed a ship at the transfer level");
        first.position.y=origin.y;
        check(!ShipCollision::Intersects(first,first.position,second,origin),
              "Endurance lower approach collided with empty space under its ring");
        first=saved;second=other;
        second.variant=VesperaHull;second.carrier=1;second.position=origin;second.velocity={};
        first.position=origin+V(32,0,-42);first.velocity={-14,0,0};
        check(ShipCollision::Resolve(first,origin+V(47,0,-42),second,origin) &&
              first.health<second.health && second.health<1 &&
              glm::length(second.angularVelocity)>0,"Vespera rear outrigger or mass-weighted recoil missed");
        first=saved;first.position=origin+V(0,.6,-35);first.grounded=1;
        check(!ShipCollision::Resolve(first,first.position,second,second.position),
              "Ship stored in an open carrier bay hit its parent");
        first=saved;second=other;second.system=0;
        check(!ShipCollision::Resolve(first,first.position,second,second.position),
              "Ships in distinct star systems collided");
        first.body=second.body=127;second.system=first.system;second.orbitNormal={0,1,0};
        check(!ShipCollision::Resolve(first,first.position,second,second.position),
              "Wormhole anchor left a phantom collision");
    }
}
