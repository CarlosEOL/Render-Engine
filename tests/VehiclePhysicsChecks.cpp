#include "VehiclePhysics.h"
#include "WheelRig.h"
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
        check(!hull.gravity,"Carrier spawned with artificial gravity");
        CargoVehicles::Advance(rover,hull,.1,1.62);
        check(rover.grounded && !rover.deck.motion.loose,"Parked carrier released rover under lunar gravity");
        hull.gravity=1;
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
    check(fleet.Newest()==20 && fleet.Count()==0,"Empty fleet has a despawn target");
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
    check(fleet.Newest()==7 && fleet.IsShip(7),"New ship in a reused slot is not the undo target");
    fleet.Remove(7);
    const auto table=fleet.NextSpawnOrder();
    check(table>fleet.SpawnOrder(19),"Prop and vehicle stamps do not share an order");
    fleet.Remove(0);
    check(fleet.Add(0,false) && fleet.Add(7,false,table) && fleet.Newest()==0,"Selecting a table reordered undo");
    fleet.Remove(0);
    check(fleet.Newest()==7 && fleet.SpawnOrder(7)==table,"Table lost its original deployment order");
    fleet.Remove(7);
    for(unsigned i=19;i>0;--i){
        if(i==7)continue;
        check(fleet.Newest()==i && fleet.IsShip(i)==(i%2==0),"Undo order changed after slot reuse");
        fleet.Remove(fleet.Newest());
    }
    check(fleet.Count()==0 && fleet.Newest()==20 && fleet.Next()==0,"Fleet did not reset after final removal");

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
    picker.Add(6,"Cargo crate","prop box storage",{},{},{},SpawnCatalog::Props);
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
    check(picker.hits.size()==1 && picker.Selected()==3 && picker.entries[picker.hits[0]].name=="Flux speeder",
          "Combined case-insensitive tags and name");
    search("#cargo");
    check(picker.hits.size()==2 && picker.Selected()==4,"Tag and name matches were not combined");
    search("  #Storage,,#PROP #Cargo");
    check(picker.hits.size()==1 && picker.Selected()==6,"Multiple words and repeated separators");
    search("#crate#VEHICLE");
    picker.Move(1);
    check(picker.hits.empty() && picker.Selected()==SpawnCatalog::None,"Inconsistent tags selected a spawn");
    search("flightx");
    picker.Type(8);
    check(picker.Selected()==SpawnCatalog::Ship,"Backspace did not refresh results");
    search(std::string(60,'a'));
    check(picker.query.size()==48,"Spawn query length limit");
    picker.ResetFilters();
    picker.Choose(SpawnCatalog::Vehicles);
    check(picker.hits.size()==2 && picker.Selected()==3,"Vehicles included a ship or prop");
    picker.ToggleFavorite(1);
    picker.Choose(SpawnCatalog::Props);
    check(picker.Selected()==6,"Missing prop category");
    picker.ToggleFavorite(0);
    picker.Choose(SpawnCatalog::Favorites);
    search("crate");
    check(picker.hits.size()==1 && picker.Selected()==6,"Favorite search used unfiltered indices");
    picker.ToggleFavorite(0);
    check(picker.Selected()==SpawnCatalog::None,"Removed favorite still selectable");
    search("");
    check(picker.Selected()==4 && picker.hits.size()==1,"Favorite lost after filtering");
    picker.ResetFilters();
    picker.Scroll(9,3,1);
    check(picker.topRow==1 && picker.Selected()==6,"Scroll missed incomplete final row");
    picker.Move(1);
    picker.Reveal(3,1);
    check(picker.topRow==0 && picker.Selected()==SpawnCatalog::Ship,"Wrapped selection not visible");

    constexpr double radius=6371000.;
    auto surface=[](V){return radius;};
    const V base(0,radius,0);
    const Axes flat(1);
    auto drive=[&](State& car,int hz,double seconds,glm::dvec2 input,bool brake=false){
        for(int i=0;i<int(hz*seconds);++i)car.Advance(1./hz,9.81,input,brake,surface);
    };
    for(int model=Formula::first;model<Formula::end;++model){
        State car;
        car.Spawn(model,base,flat,{1.05,.55,2.66});
        const auto rig=WheelRig::For(model);
        check(rig.count==4 && car.HasWheels(),"Formula chassis must have four wheels");
        for(int j=0;j<rig.count;++j)
            check(rig.hubs[j].steers==(rig.hubs[j].z>0) && rig.hubs[j].driven==(rig.hubs[j].z<0),
                  "Incorrect Formula axle assignment");
        drive(car,60,10.,{0,1});
        const double speed=glm::dot(car.velocity,car.axes[2]);
        check(car.grounded && speed>60 && speed<Formula::Get(model).speed && car.axes[1].y>.98,
              "Formula launch unstable or outside rated speed");
        double load=0;
        for(int j=0;j<4;++j)load+=car.wheelLoad[j];
        check(load>car.mass*12.,"Missing aerodynamic tyre load");
        drive(car,60,6.,{},true);
        check(car.grounded && glm::length(car.velocity)<.1,"Formula brake failed to stop");
    }
    {
        // Actual fleet bounds. +Z is the nose and the suspension samples the
        // radius at each hub, so these tests also exercise the mesh layout.
        const V bounds[]={{1.60,1.875,2.79},{1.16,1.23,1.82},{.52,.765,1.37},
                          {.9,.67,1.8},{1.69,1.52,3.15},{.85,.975,1.475}};
        const auto spawn=[&](int model,double height=0.){
            State s;
            s.Spawn(model,base+V(0,height,0),flat,bounds[model]);
            return s;
        };
        constexpr double tick=1./120.;
        constexpr auto pioneer=WheelRig::For(1),bike=WheelRig::For(2);
        static_assert(WheelRig::For(0).count==6 && pioneer.count==4 && bike.count==2 &&
                      WheelRig::For(3).count==0 && WheelRig::For(4).count==8 && WheelRig::For(5).count==6);
        static_assert(bike.hubs[0].z<0 && bike.hubs[0].driven && bike.hubs[1].z>0 && !bike.hubs[1].driven);
        // One front tyre climbs a small isolated rock. A single support
        // plane under the chassis cannot produce these distinct reactions.
        const auto ledge=[](V up){
            return radius+(radius*up.x<-.6 && radius*up.z>.75?.08:0.);
        };
        auto raised=spawn(1);
        raised.Advance(tick,9.81,{},false,ledge);
        check(raised.wheels[1].travel>raised.wheels[3].travel+.02f &&
              raised.wheels[1].travel>raised.wheels[0].travel+.02f &&
              raised.wheelLoad[1]>raised.wheelLoad[3],"Front suspension did not react to an isolated bump");

        // Keep only the unpowered Kestrel wheel on the ground. Measure the
        // first step, before the bike can pitch into the hole.
        auto lifted=spawn(2),passive=lifted;
        const auto hole=[](V up){return radius-(radius*up.z<-.45?1.:0.);};
        lifted.Advance(tick,9.81,{0,1},false,hole);
        passive.Advance(tick,9.81,{},false,hole);
        check(lifted.wheelLoad[0]==0 && lifted.wheelLoad[1]>0 && lifted.wheelSpeed[0]>0 &&
              lifted.wheelTorque[0]>0 && lifted.wheelTorque[1]==0 && glm::distance(lifted.velocity,passive.velocity)<1.e-8,
              "Kestrel drove through a suspended rear tyre or powered the front wheel");
        auto trail=spawn(2);
        drive(trail,120,1.,{0,1});
        check(trail.velocity.z>1 && trail.wheelSpeed[0]>0 && trail.wheelSpeed[1]>0 &&
              trail.wheelTorque[1]==0,"Kestrel front wheel did not roll freely");
        trail.Advance(.1,9.81,{.4,0},false,surface);
        check(trail.wheels[0].steer==0 && trail.wheels[1].steer<0,"Kestrel steering moved the wrong axle");
        auto crawler=spawn(4);
        crawler.Advance(tick,9.81,{.5,0},false,surface);
        check(crawler.wheelTorque[0]<0 && crawler.wheelTorque[4]>0,
              "Atlas steering did not counter-rotate the two tracks");

        auto rover=spawn(1),moon=rover;
        double lunarNormalImpulse=0;
        for(int i=0;i<120;++i){
            rover.Advance(tick,9.81,{0,1},false,surface);
            moon.Advance(tick,1.62,{0,1},false,surface);
            for(double load:moon.wheelLoad)lunarNormalImpulse+=load*tick;
        }
        // Integrate actual contact load. During load transfer the vertical
        // impulse can differ from the weight integrated over the same period.
        check(moon.velocity.z>.3 && moon.mass*moon.velocity.z<=.951*lunarNormalImpulse &&
              rover.velocity.z>2.*moon.velocity.z,
              "Normal load did not limit wheel traction under reduced gravity");
        // Begin in pure rolling motion. Spinning wheels after a full-throttle
        // launch can transfer stored rotational energy into forward speed.
        rover=spawn(1);
        constexpr double speed=5.;
        rover.velocity.z=speed;
        for(int i=0;i<pioneer.count;++i)rover.wheelSpeed[i]=speed/pioneer.hubs[i].radius;
        drive(rover,120,1.,{});
        check(rover.velocity.z>.5*speed && rover.velocity.z<speed && rover.position.z>.5*speed,
              "Coasting lost momentum or accelerated without power");
        for(int i=0;i<pioneer.count;++i)
            check(rover.wheelTorque[i]==0 && std::abs(rover.wheelSpeed[i]*pioneer.hubs[i].radius-
                  rover.velocity.z)<.25*speed,"Coasting tyre did not match ground speed");
        drive(rover,120,2.,{},true);
        check(glm::length(rover.velocity)<.03,"Wheel brakes did not stop the rover");
        for(int i=0;i<pioneer.count;++i)
            check(std::abs(rover.wheelSpeed[i])<.1,"Braking left a tyre spinning");
        drive(rover,120,1.,{0,-1});
        check(rover.velocity.z< -1 && rover.wheelSpeed[0]<0 && rover.wheelTorque[0]<0,
              "Reverse drive did not reverse both the shaft and chassis");

        const auto ripples=[](V up){
            const double x=radius*up.x,z=radius*up.z;
            return radius+.045*std::sin(.8*z)*std::cos(1.1*x)+.018*std::sin(.7*x+.4*z);
        };
        for(int model:{0,1,2,4,5}){
            const auto rig=WheelRig::For(model);
            auto parked=spawn(model);
            drive(parked,60,2.,{},true);
            double support=0;
            for(int i=0;i<rig.count;++i){
                check(parked.wheelLoad[i]>0,"Unloaded wheel on level ground");
                support+=parked.wheelLoad[i];
            }
            check(std::abs(support/(parked.mass*9.81)-1.)<.05,"Resting suspension did not support the vehicle weight");
            auto airborne=spawn(model,8.);
            airborne.Advance(tick,9.81,{0,1},false,surface);
            for(int i=0;i<rig.count;++i)
                check(!airborne.wheelLoad[i] && (rig.hubs[i].driven?
                      airborne.wheelTorque[i]>0 && airborne.wheelSpeed[i]>0:
                      !airborne.wheelTorque[i] && !airborne.wheelSpeed[i]),
                      "Airborne wheel acquired traction or lost shaft drive");
            drive(airborne,120,.25,{0,1});
            check(!airborne.grounded && std::abs(airborne.velocity.z)<1.e-6 &&
                  std::abs(airborne.velocity.x)<1.e-6 && airborne.velocity.y< -2.,
                  "Spinning wheels accelerated an airborne vehicle");
            check(std::abs(airborne.wheels[0].angle)>.001f,"Drive torque did not rotate the visible wheel");
            State low;
            for(int hz:{15,240}){
                auto s=spawn(model);
                for(int frame=0;frame<hz*4;++frame){
                    s.Advance(1./hz,9.81,{0,.65},false,ripples);
                    check(std::abs(glm::length(s.position)-radius)<.45 && s.axes[1].y>.9 &&
                          glm::length(s.angularVelocity)<4 && !s.condition.Broken(),
                          "Suspension became unstable on uneven terrain");
                }
                check(s.position.z>3 && s.grounded,"Wheels failed to traverse uneven ground");
                if(hz==15){low=s;continue;}
                check(glm::distance(low.position,s.position)<1.e-6 && glm::distance(low.velocity,s.velocity)<1.e-6,
                      "Uneven-ground dynamics depend on render rate");
                for(int i=0;i<rig.count;++i)
                    check(std::abs(low.wheelSpeed[i]-s.wheelSpeed[i])<1.e-6 &&
                          std::abs(low.wheels[i].travel-s.wheels[i].travel)<1.e-6 &&
                          std::abs(low.wheels[i].angle-s.wheels[i].angle)<1.e-6,
                          "Tyre spin or suspension depends on render rate");
            }
        }
    }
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
