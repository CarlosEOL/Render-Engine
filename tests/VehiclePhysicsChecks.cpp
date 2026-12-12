#include "VehiclePhysics.h"
#include "BayPhysics.h"
#include "CargoVehicles.h"
#include "CargoFlight.h"
#include "VehicleSlots.h"
#include "SpawnCatalog.h"
#include <stdexcept>

void CheckVehiclePhysics(){
    using namespace VehiclePhysics;
    auto check=[](bool ok,const char* message){
        if(!ok)throw std::runtime_error(message);
    };
    // Exercise the exact loading, motion and transform path used by Wayfarer.
    {
        Multiplayer::ShipState hull;
        hull.owner=0;hull.carrier=1;hull.grounded=1;hull.body=2;
        hull.position={0,6371000.,0};
        State rover;
        const V ownDeck(5,CargoDeck::floor,-31);
        rover.Spawn(1,hull.position+ownDeck,Axes(1),{1.,1.,1.8});
        rover.grounded=true;
        check(CargoVehicles::Secure(rover,hull,12),"Could not load rover");
        hull.grounded=0;hull.thrust={0,-1,0};hull.throttle=.05f;
        CargoVehicles::Advance(rover,hull,.1);
        check(glm::distance(rover.deck.position,ownDeck)<1.e-5,"Secured rover drifted");
        hull.gravity=0;
        CargoVehicles::Advance(rover,hull,.1);
        check(rover.deck.motion.loose && rover.deck.motion.velocity.y>.3,"Carrier acceleration did not release the rover");
        hull.throttle=0;
        const auto release=rover.position;
        CargoVehicles::Advance(rover,hull,.4);
        check(rover.position.y>release.y+.12 && !rover.grounded,"Rover lost its momentum");
        // Steering changes the carrier orientation without setting its
        // contact spin. The floating rover must retain its world heading.
        const auto beforeTurn=rover.position;
        const auto heading=rover.axes[2];
        const auto speed=rover.velocity;
        hull.axes=glm::mat3_cast(glm::angleAxis(.12f,glm::vec3(0,1,0)));
        CargoVehicles::Advance(rover,hull,.1);
        check(glm::distance(rover.position,beforeTurn+.1*speed)<1.e-5 &&
              glm::distance(rover.axes[2],heading)<1.e-6,"Steering dragged loose cargo with the deck");
        hull.axes=glm::mat3(1);
        hull.gravity=1;
        for(int i=0;i<60;++i)CargoVehicles::Advance(rover,hull,1./60.);
        check(rover.grounded && !rover.deck.motion.loose && std::abs(rover.deck.position.y-CargoDeck::floor)<1.e-4,
              "Restored gravity did not settle the rover");
        Multiplayer::ShipState shuttle;
        shuttle.owner=1;shuttle.body=hull.body;shuttle.grounded=1;
        shuttle.position=hull.position+V(-8,CargoDeck::floor+CargoFlight::gear,-28);
        CargoFlight::Bindings mounts;
        auto& mount=mounts.mounting[shuttle.owner];
        check(CargoFlight::Latch(shuttle,hull,mount,12),"Could not load second spacecraft");
        hull.gravity=0;hull.throttle=.05f;
        check(mounts.Advance(shuttle,hull,.1),"Gravity switch lost mounted ship");
        mounts.Place(shuttle,hull);
        check(mount.motion.loose && shuttle.velocity.y>.3,"Stored spacecraft remained locked");
        hull.gravity=1;hull.throttle=0;
        for(int i=0;i<60;++i)mounts.Advance(shuttle,hull,1./60.);
        check(!mount.motion.loose,"Stored spacecraft failed to settle");
    }
    VehicleSlots fleet;
    check(fleet.Oldest()==20 && fleet.Count()==0,"Empty fleet has a despawn target");
    for(unsigned i=0;i<20;++i){
        const bool ship=i%2==0;
        check(fleet.Next()==i && fleet.Add(i,ship) && fleet.IsShip(i)==ship,
              "Mixed surface and spacecraft slot allocation");
        check(!fleet.Add(i,!ship) && fleet.IsShip(i)==ship,"Duplicate deployment overwrote an occupied slot");
    }
    check(fleet.Count()==20 && fleet.Next()==20 && !fleet.Add(fleet.Next(),false),
          "Vehicle capacity was not shared by spacecraft and rovers");
    fleet.Remove(7); // Destroy a vehicle out of order, then spawn into the gap.
    fleet.Remove(7);
    check(fleet.Count()==19 && fleet.Next()==7 && fleet.Add(7,true),"Destroyed slot could not be reused");
    for(unsigned i=0;i<20;++i){
        if(i==7)continue;
        check(fleet.Oldest()==i && fleet.IsShip(i)==(i%2==0),"Despawn order changed after slot reuse");
        fleet.Remove(fleet.Oldest());
        if(i==0)check(fleet.Add(0,false),"Cannot replace the first ship with a rover");
    }
    check(fleet.Oldest()==7 && fleet.IsShip(7),"Replaced ship despawned before earlier vehicles");
    fleet.Remove(7);
    check(fleet.Oldest()==0 && !fleet.IsShip(0),"Newest rover is not last in deployment order");
    fleet.Remove(0);
    check(fleet.Count()==0 && fleet.Oldest()==20 && fleet.Next()==0,"Fleet did not reset after final removal");

    const BayPhysics::Bounds bay{{-6,-1.65,-10},{6,5,10}};
    const V half(.8,.6,1.2),onDeck(0,bay.low.y+half.y,0);
    BayPhysics::State stored;
    Condition payload;
    check(!stored.Place(bay,{7,1,1},onDeck),"Oversize vehicle fit through a bulkhead");
    check(stored.Place(bay,half,onDeck) && std::abs(stored.Base(half).y-bay.low.y)<1.e-10,
          "Cargo wheel origin does not meet deck");
    stored.Advance(.4,true,bay,half,payload);
    stored.Advance(.6,false,bay,half,payload);
    check(glm::distance(stored.position,onDeck)<1.e-8 && glm::length(stored.velocity)<1.e-8,
          "Disabling gravity injected momentum into stationary cargo");
    stored.Advance(.5,false,bay,half,payload,{0,-2,0});
    stored.Advance(.5,false,bay,half,payload);
    check(std::abs(stored.position.y-onDeck.y-.75)<1.e-8 && std::abs(stored.velocity.y-1)<1.e-8,
          "Free cargo did not preserve its inertial velocity during ship manoeuvre");
    stored.Advance(1,true,bay,half,payload);
    check(std::abs(stored.Base(half).y-bay.low.y)<1.e-5 && glm::length(stored.velocity)<1.e-5,
          "Restoring artificial gravity failed to return vehicle to deck");
    const V initial(1,1,1);
    stored.Place(bay,half,initial);
    stored.Advance(.5,false,bay,half,payload,{},{},{0,1,0});
    const auto rotated=glm::angleAxis(-.125,V(0,1,0))*initial;
    check(glm::distance(stored.position,rotated)<1.e-8 &&
          glm::length(stored.velocity+glm::cross(V(0,.5,0),rotated))<1.e-8 &&
          std::abs(stored.angularVelocity.y+.5)<1.e-8,"Loose cargo rotated with the ship");
    stored.secured=true;
    stored.Advance(.7,false,bay,half,payload,{22,3,1},{.1,.2,.3});
    check(glm::distance(stored.position,rotated)<1.e-8 && glm::length(stored.velocity)==0,
          "Secured cargo drifted");
    stored.Place(bay,half,{});
    stored.velocity={14,0,0};
    const double beforeImpact=payload.Health();
    stored.Advance(.5,false,bay,half,payload);
    check(stored.position.x+half.x<=bay.high.x && stored.velocity.x<0 &&
          payload.Health()<beforeImpact && payload.wear>0,"Bay wall contact missed impact damage or wear");
    stored.velocity={0,6,0};
    stored.Advance(.8,false,bay,half,payload);
    check(stored.position.y+half.y<=bay.high.y && stored.velocity.y<0,"Cargo passed through a ceiling");
    stored.angularVelocity={1.2,2.1,1.1};
    stored.velocity={2,-5,-5};
    for(int i=0;i<360;++i){
        stored.Advance(1./60.,false,bay,half,payload);
        const auto extent=stored.Extent(half);
        check(glm::all(glm::greaterThanEqual(stored.position-extent,bay.low-V(1.e-8))) &&
              glm::all(glm::lessThanEqual(stored.position+extent,bay.high+V(1.e-8))),
              "Spinning vehicle clipped through a cargo bay boundary");
    }
    SpawnCatalog picker;
    picker.Add(SpawnCatalog::Ship,"Explorer spacecraft","vehicle ship flight");
    picker.Add(3,"Flux speeder","Vehicle Bike hover");
    picker.Add(4,"Atlas crawler","vehicle cargo hauler");
    picker.Add(6,"Cargo crate","prop box storage");
    auto search=[&](const std::string& text){
        picker.query.clear();
        picker.Filter();
        for(unsigned char ch:text)picker.Type(ch);
    };
    search("");
    check(picker.hits.size()==4 && picker.Selected()==SpawnCatalog::Ship,"Empty search dropped spawn choices");
    picker.Move(-1);
    check(picker.Selected()==6,"Spawn picker lost backward wrap");
    picker.Move(1);
    check(picker.Selected()==SpawnCatalog::Ship,"Spawn picker lost forward wrap");
    search("#veHIcle");
    check(picker.hits.size()==3 && picker.Selected()==SpawnCatalog::Ship,"Mixed-case tag search");
    search("#BIKE #vehicle, flUx");
    check(picker.hits.size()==1 && picker.Selected()==3 && picker.Panel().find("Flux speeder")!=std::string::npos,
          "Combined case-insensitive tags and name");
    search("#cargo");
    check(picker.hits.size()==2 && picker.Selected()==4,"Tag and name matches were not combined");
    search("  #Storage,,#PROP #Cargo");
    check(picker.hits.size()==1 && picker.Selected()==6,"Multiple words and repeated separators");
    search("#crate#VEHICLE");
    picker.Move(1);
    check(picker.hits.empty() && picker.Selected()==SpawnCatalog::None &&
          picker.Panel().find("No matching objects")!=std::string::npos,"Inconsistent tags selected a spawn");
    search("flightx");
    picker.Type(8);
    check(picker.Selected()==SpawnCatalog::Ship,"Backspace did not refresh results");
    search(std::string(60,'a'));
    check(picker.query.size()==48,"Spawn query length limit");

    constexpr double radius=6371000.;
    auto surface=[](V){return radius;};
    const V base(0,radius,0);
    const Axes flat(1);
    auto drive=[&](State& car,int hz,double seconds,glm::dvec2 input,bool brake=false){
        for(int i=0;i<int(hz*seconds);++i)car.Advance(1./hz,9.81,input,brake,surface);
    };
    State car,reference;
    for(int hz:{30,120}){
        car.Spawn(0,base,flat,{1.57,1.875,2.79});
        drive(car,hz,2.,{0,1});
        check(car.velocity.z>10 && car.position.z>10 && car.grounded,"Suspension or drive failed");
        drive(car,hz,1.,{.8,1});
        check(car.position.x<0 && car.axes[2].x<0,"Right steering direction");
        drive(car,hz,3.,{},true);
        check(glm::length(car.velocity)<.01 && car.condition.wear>0 && car.condition.damage==0,
              "Service brake and distance wear");
        if(hz==30)reference=car;
        else check(glm::distance(reference.position,car.position)<1.e-6,"Vehicle depends on frame rate");
    }
    // Lower normal force limits tyre traction. A static brake must
    // counter both gravity forces and their integrated displacement.
    car.Spawn(5,base,flat,V(.5));
    for(int i=0;i<30;++i)car.Advance(1./30,1.62,{0,1},false,surface);
    check(car.velocity.z>1 && car.velocity.z<1.62,"Low gravity did not reduce traction");
    car.Spawn(3,base,flat,V(1));
    const auto slope=[](V up){return radius/(up.y-.2*up.z);};
    car.Advance(.25,9.81,{},true,slope);
    const auto rest=car.position;
    for(int i=0;i<50;++i)car.Advance(.2,9.81,{},true,slope);
    check(glm::distance(car.position,rest)<.001,"Parked vehicle drifted downhill");
    State cargo;
    cargo.Spawn(6,base+V(0,10,0),flat,V(.5));
    drive(cargo,120,1.,{1,1});
    check(!cargo.grounded && std::abs(cargo.velocity.y+9.81)<1.e-6 && cargo.velocity.x==0 &&
          cargo.velocity.z==0,"Cargo free fall or unintended propulsion");
    drive(cargo,120,3.,{1,1});
    check(cargo.grounded && glm::distance(base,cargo.position)<.003 && cargo.condition.damage>0 &&
          !cargo.condition.Broken(),"Crate drop, impact and settling");
    cargo.Kick({0,0,3*cargo.mass});
    drive(cargo,120,3.,{0,1});
    check(cargo.position.z>.1 && glm::length(cargo.velocity)<.05,"Impulse and surface friction");
    cargo.Spawn(7,base+V(0,100,0),flat,{.35,.6,.35});
    drive(cargo,60,6.,{});
    check(cargo.condition.Destroyed(),"High-energy impact did not destroy barrel");

    car.Spawn(2,base,flat,{.57,.765,1.37});
    car.condition.Impact(27);
    check(car.condition.Broken() && !car.condition.Destroyed(),"Disabled state missing");
    drive(car,60,1.,{0,1});
    check(glm::distance(car.position,base)<.002,"Damaged engine still accelerates");
    car.Kick({0,0,5*car.mass});
    drive(car,60,.5,{});
    check(car.position.z>1,"Broken vehicles must retain momentum");
    car.condition.Impact(30);
    check(car.condition.Destroyed(),"Wreck survived destructive impact");

    car.Spawn(1,base,flat,{1,1,1});
    cargo.Spawn(6,base+V(0,0,5),flat,V(.5));
    car.velocity.z=20;
    car.Advance(.25,9.81,{0,1},false,surface);
    const auto incoming=car.velocity*car.mass;
    check(car.Collide(cargo) && cargo.velocity.z>0 && cargo.condition.damage>0,
          "Swept vehicle impact missing");
    check(glm::length(incoming-car.velocity*car.mass-cargo.velocity*cargo.mass)<1.e-7,
          "Contact lost linear momentum");
    cargo.Spawn(7,base,flat,{.35,.6,.35});
    auto suit=BodyPhysics::Suit(base+V(0,.9,0),{0,0,3});
    check(cargo.Collide(suit,flat,false,base+V(0,.9,-2)) && cargo.velocity.z>0,
          "Walking player did not push barrel");
    auto ship=BodyPhysics::Ship(base+V(0,.9,15),{0,0,60},30000);
    check(cargo.Collide(ship,flat,true,base+V(0,.9,-15)) && cargo.condition.Destroyed(),
          "Fast ship missed a barrel");
    car.velocity={10,0,2};
    car.Constrain(car.position-V(.2,0,0));
    check(car.velocity.x==0 && car.velocity.z==2 && car.condition.damage>0,
          "Static obstacle lost tangent or impact damage");
    Condition hull;
    hull.Impact(3);
    check(hull.Health()==1,"Harmless touchdown caused damage");
    hull.Fly(60,500);
    hull.Impact(10);
    Condition copy;
    copy.Restore(hull.Health(),hull.wear);
    check(copy.wear>0 && copy.damage>0 && std::abs(copy.Health()-hull.Health())<1.e-10,
          "Replicated hull lost wear or damage");
    copy.Fly(72000,0);
    check(copy.Destroyed(),"Operating wear never consumes service life");
}

#ifdef VEHICLE_PHYSICS_STANDALONE
#include <iostream>
int main(){
    try{CheckVehiclePhysics();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    std::cout<<"Vehicle physics checks passed\n";
}
#endif
