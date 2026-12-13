#include "WormholeTransit.h"
#include "WormholeSightline.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void Check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
}

void CheckWormholeTransit(){
    using namespace WormholeTransit;
    const auto turn=WormholePhysics::SaturnToGargantuaRotation();
    const double radius=WormholePhysics::ThroatRadiusKm*1000.;
    const glm::dvec3 first(0,0,0),second(230,140,-600),destination(270,-500,30);
    const glm::dvec3 start(-2*radius,.6*radius,0),velocity(7000,0,0);
    const auto end=start+velocity*440.;
    const auto transit=Sweep(first+start,second+end,first,second,destination,turn,radius,velocity);
    const auto out=transit.position-destination;
    Check(transit.entered && std::abs(glm::length(transit.velocity)-glm::length(velocity))<1.e-9,
          "Speed changed in the mouth rest frames");
    Check(glm::length(glm::cross(out,transit.velocity)-turn*glm::cross(start,velocity))<1.e-4,
          "Oblique transit lost angular momentum");
    Check(glm::length(out-turn*(end+glm::dvec3(1.6*radius,0,0)))<1.e-7,
          "Crossing did not retain the impact parameter and remainder");
    const auto reverse=Sweep(out,out-transit.velocity*440.,{},{},{},glm::transpose(turn),radius,-transit.velocity);
    Check(reverse.entered && glm::distance(reverse.position,start)<1.e-7 &&
          glm::distance(reverse.velocity,-velocity)<1.e-9,"Time-reversed transit did not retrace the path");
    const auto shortStep=Sweep(start,start+velocity*180.,{},{},{},turn,radius,velocity);
    Check(shortStep.entered && glm::distance(shortStep.position+shortStep.velocity*260.,out)<1.e-7,
          "Frame rate changed the exit trajectory");
    const auto fast=Sweep({-10*radius,0,0},{60*radius,0,0},{},{},{},turn,radius);
    Check(fast.entered && std::abs(glm::length(fast.position)-62*radius)<1.e-6,
          "A fast craft's unspent motion was clipped at the exit");
    Check(!Sweep({-1.e12,radius+.01,0},{1.e12,radius+.01,0},{},{},{},turn,radius).entered,
          "A distant grazing miss was mistaken for a crossing");
    Check(!Sweep({-10*radius,radius,0},{10*radius,radius,0},{},{},{},turn,radius).entered,
          "A tangent trajectory entered the throat");
    ExplorerFlight adrift;
    adrift.body=MouthBody;
    adrift.position={-radius-.05,0,0};
    adrift.velocity={30,0,0};
    adrift.angularVelocity={0,0,.45};
    adrift.fuel=7123;
    glm::mat3 axes(1);
    int system=-2;
    // A few micrometres/s² of tidal acceleration over a 10 ms frame can
    // tilt a 30 m/s approach by a nanoradian, or 2 mm across the throat.
    constexpr double tidalOffset=.003;
    Check(AdvanceUnpiloted(adrift,axes,system,1.,.01) && system==-2 &&
          adrift.passage.Active() && adrift.passage.fraction>0. && adrift.passage.fraction<.01,
          "Ship skipped the throat or discarded the fractional entry frame");
    const double duration=adrift.passage.Duration(adrift.position,adrift.Speed());
    Check(duration>5 && duration<8,"Unexpected transit duration");
    const auto snapshot=WormholePassage::Unpack(adrift.passage.Pack());
    Check(glm::distance(snapshot.axis,adrift.passage.axis)<1.e-10 &&
          std::abs(snapshot.fraction-adrift.passage.fraction)<1.e-12,"Transit snapshot lost progress");
    auto split=adrift;auto splitAxes=axes;int splitSystem=system;
    for(int i=1;i<=377;++i)
        AdvanceUnpiloted(split,splitAxes,splitSystem,1.+i*duration/377.,duration/377.);
    Check(AdvanceUnpiloted(adrift,axes,system,1.+duration,duration) && system==0 &&
          !adrift.passage.Active() && splitSystem==system &&
          glm::distance(split.position,adrift.position)<1.e-6 &&
          glm::distance(adrift.position,turn*glm::dvec3(radius+.25,0,0))<tidalOffset &&
          glm::distance(adrift.velocity,turn*glm::dvec3(30,0,0))<1.e-5 &&
          glm::distance(adrift.angularVelocity,turn*glm::dvec3(0,0,.45))<1.e-10 &&
          glm::distance(axes[2],glm::vec3(turn[2]))<1.e-6f && adrift.fuel==7123,
          "An unattended ship lost state during a crossing");
    adrift.velocity=-adrift.velocity;
    Check(AdvanceUnpiloted(adrift,axes,system,1.01+duration,.01) && system==0 &&
          adrift.passage.Active() &&
          AdvanceUnpiloted(adrift,axes,system,1.01+2*duration,duration) && system==-2 &&
          glm::distance(adrift.position,glm::dvec3(-radius-.05,0,0))<2*tidalOffset &&
          glm::distance(axes[2],glm::vec3(0,0,1))<1.e-6f,
          "An unattended ship failed to return with its original orientation");
    const auto chord=Intersect(start,end,radius);
    WormholePassage path{chord.direction};
    const double speed=glm::length(velocity);
    double last=-1.;
    for(int i=0;i<=100;++i){
        path.fraction=i/100.;
        const auto p=path.Point(chord.entry,speed);
        Check(std::abs(glm::length(p)-radius)<1.e-6 && std::abs(p.y-.6*radius)<1.e-6 &&
              std::abs(p.z)<1.e-6 && p.w>=0 && p.x>last*radius,
              "Oblique four-dimensional path lost its embedding or reversed");
        if(i==50)Check(std::abs(p.w-.8*radius)<1.e-6,"Center never entered the fourth dimension");
        last=p.x/radius;
    }
    Check(glm::distance(glm::dvec3(path.Point(chord.entry,speed)),chord.entry+2.*chord.half*path.axis)<1.e-6,
          "Exit failed to rejoin the opposite mouth");
    const WormholeSightline sight{0,1,-2,chord.entry,path.axis};
    const auto observer=chord.entry-path.axis*20000.;
    glm::dvec3 image;
    Check(sight.Project(observer,0.,{},image) &&
          glm::distance(image,WormholeSightline::Approach(chord.entry-observer))<1.e-6,
          "Image jumped at the entry");
    double previousRange=glm::length(image);
    for(int i=1;i<=100;++i){
        Check(sight.Project(observer,i/100.,{},image) && glm::length(image)>previousRange,
              "Ship image disappeared or reversed during an oblique crossing");
        previousRange=glm::length(image);
    }
    const auto after=glm::transpose(turn)*(turn*sight.Exit())-sight.Exit();
    glm::dvec3 emerged;
    Check(sight.Project(observer,1.,after,emerged) && glm::distance(image,emerged)<1.e-6 &&
          sight.Project(observer,1.,after+path.axis*200.,image) && glm::length(image)>previousRange,
          "Ship image failed to recede smoothly after exit");
    Check(!sight.Project(-observer,.5,{},image),"Image leaked through the back of the mouth");
    glm::mat3 apparentAxes(1);
    image={0,0,-300000};
    Check(WormholeSightline::Fit(image,apparentAxes,10000.,false) &&
          std::abs(glm::length(image)/glm::length(apparentAxes[0])-300000.)<.05,
          "Zooming into a distant image changed its angular size or prematurely culled it");
    for(bool solar:{false,true}){
        // Compare the translating-frame solution with the difference of
        // two independently propagated inertial trajectories at 1x.
        using namespace Astronomy;
        const auto mu=solar?solarGravityAu*WormholePhysics::SaturnMassEarth*5.97217e24/1.98847e30:
                            gargantuaGravityAu;
        auto mouth=[&](double t){
            if(!solar)return WormholePhysics::GargantuaPosition(t)*metresPerAu;
            const auto q=OrbitalMechanics::PositionAtTimeDouble(WormholePhysics::SaturnOrbit(),mu,t);
            return glm::dvec3(q.x,q.z,-q.y)*metresPerAu;
        };
        auto acceleration=[&](glm::dvec3 p){
            return p*(-mu*metresPerAu*metresPerAu*metresPerAu/std::pow(glm::length(p),3));
        };
        ExplorerFlight ship;
        ship.body=MouthBody;
        ship.position={4000000,2100000,-7000000};
        ship.velocity={35,-80,5};
        auto position=ship.position,rate=ship.velocity;
        const auto expected=acceleration(mouth(0)+position)-acceleration(mouth(0));
        constexpr double dt=1./60;
        Check(AdvanceNearMouth(ship,solar,dt,dt,{}),"Mouth frame did not take over");
        Check(glm::distance((ship.velocity-rate)/dt,expected)<2.e-11,"Incorrect differential gravity");
        AdvanceDrop(position,rate,solar,dt,dt);
        Check(glm::distance(position,ship.position)<1.e-8 && glm::distance(rate,ship.velocity)<1.e-9,
              "An unpowered ship and a released suit diverged");
        const double before=ship.fuel;
        AdvanceNearMouth(ship,solar,2*dt,dt,{1,0,0});
        const double used=ExplorerFlight::thrustN*dt/ExplorerFlight::exhaustMps;
        Check(std::abs(before-ship.fuel-used)<1.e-10 && ship.throttle>.99f && ship.velocity.x>rate.x,
              "Throat flight skipped thrust or fuel accounting");
        ship.fuel=0;
        AdvanceNearMouth(ship,solar,3*dt,dt,{1,0,0});
        Check(!ship.throttle && !ship.fuel,"Empty propellant tank still produced thrust");
    }
    std::cout<<"Wormhole checks: moving mouths, angular momentum, reciprocal travel, tides and fuel passed\n";
}
