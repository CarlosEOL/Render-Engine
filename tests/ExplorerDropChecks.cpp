#include "ExplorerDrop.h"
#include "ExplorerInteraction.h"
#include "ShipDocking.h"
#include "Provisions.h"
#include <stdexcept>

void CheckExplorerDrop(){
    const auto check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    {
        using namespace PickupMesh;
        CrewHealth::State crew;
        double previous=0;
        for(Kind kind:{Kind::Beer,Kind::Flute,Kind::Wine,Kind::Whiskey}){
            const int id=Id(kind);
            const double units=AlcoholUnits(id);
            check(Drink(id) && Provision(id) && units>previous && Calories(kind)>0 &&
                  crew.Drink(units) && crew.Alcohol()>0,"Missing alcoholic drink or invalid strength");
            check(ApplyMedicine(crew,Kind::Antidote) && !crew.Alcohol(),"Antidote pickup did not take effect");
            previous=units;
        }
        check(!AlcoholUnits(Id(Kind::Water)) && !ApplyMedicine(crew,Kind::Water) &&
              !ApplyMedicine(crew,Kind::Coagulant) && !ApplyMedicine(crew,Kind::TraumaGel) &&
              !ApplyMedicine(crew,Kind::Antidote) && !ApplyMedicine(crew,Kind::Stimulant),
              "Ineffective treatment should remain available");
        check(ApplyMedicine(crew,Kind::Morphine) && crew.Morphine()>0 &&
              ApplyMedicine(crew,Kind::Antidote) && !crew.Morphine(),"Wrong morphine or antidote pickup");
        check(crew.Hit(CrewHealth::LeftArm,CrewHealth::Injury::Puncture,.25) && crew.InternalBleeding()>0 &&
              ApplyMedicine(crew,Kind::Coagulant) && !crew.InternalBleeding(),"Coagulant left active bleeding");
        const double injured=crew.Health();
        check(ApplyMedicine(crew,Kind::TraumaGel) && crew.Health()>injured,"Trauma gel did not repair damage");
        crew.Advance(1,false,false,1);
        check(crew.Fatigue()>0 && ApplyMedicine(crew,Kind::Stimulant) && !crew.Fatigue(),"Stimulant pickup failed");
    }
    constexpr double earth=6371000;
    const auto sea=[](glm::dvec3){return earth;};
    {
        ExplorerDrop suit;
        const glm::dvec3 eye(0,earth+400000.,0),up(0,0,1);
        constexpr double mu=3.986004418e14;
        check(!suit.BeginOrbit(2,earth,mu,1.225,{0,earth+100.,0},{1,0,0},up) && !suit.Active(),
              "Near-surface entry must retain walking and swimming");
        check(suit.BeginOrbit(2,earth,mu,1.225,eye,{0,-1,0},up) && suit.FreeFlight(),
              "Planet-facing camera could not enter orbital EVA");
        const double r=glm::length(suit.position);
        check(glm::distance(eye,suit.position+up*.78)<1.e-8 && suit.velocity.z>0 &&
              std::abs(glm::dot(glm::normalize(suit.position),suit.velocity))<1.e-8 &&
              std::abs(glm::length(suit.velocity)-std::sqrt(mu/r))<1.e-8,
              "Orbital entry should preserve the eye and use circular tangential velocity");
        suit.Advance(120.,sea,true);
        check(std::abs(glm::length(suit.position)-r)<.01 && suit.position.z>800000.,
              "An idle suit should orbit rather than hover or fall");
    }
    {
        ExplorerCabin visitor;
        visitor.open=visitor.walking=true;visitor.door=1;
        glm::vec3 previous(.94f,-1.37f,-6.22f);
        visitor.StartClimb(previous);
        for(int i=0;i<120 && visitor.Climbing();++i){
            visitor.RideLift(1.f/60);
            const auto point=visitor.Pelvis();
            check(glm::distance(point,previous)<.065f,"Climb skipped part of the approach");
            if(visitor.OnThreshold())check(std::abs(point.x)<.01f && point.y>=ExplorerCabin::deck+.875f,
                                          "Suit entered the sill before clearing the floor");
            previous=point;
        }
        check(!visitor.Climbing() && visitor.Inside() && !visitor.rampEnabled,"Climb moved the ramp");
    }
    {
        // Turn to face the helm near the ramp tip. The trailing boot can
        // reach past the ramp edge, where a terrain probe hits a high bank.
        ExplorerCabin visitor;
        visitor.walking=visitor.thirdPerson=visitor.open=visitor.rampEnabled=true;
        visitor.door=visitor.ramp=1;
        visitor.feet={0,visitor.edge+.4f};
        const auto bank=[](glm::vec2){return 5.25f;};
        visitor.Walk(0,{},{0,-1},false,3.7323f,bank);
        for(int i=0;i<720 && !visitor.AtControls();++i){
            const auto hit=visitor.Walk(1.f/60,{0,1},{0,1},false,3.7323f,bank);
            check(!hit.Hard() && visitor.suit.Height()<visitor.Floor(visitor.feet,visitor.rampFoot)+1.2f,
                  "Turning at the ramp edge launched the astronaut");
        }
        check(visitor.AtControls(),"Ramp approach stopped before the helm");
    }
    for(int i=0;i<LuxuryMesh::berthSpots;++i){
        ExplorerCabin guest;
        guest.walking=true;
        guest.luxury=1;
        guest.feet={-1.f,LuxuryMesh::BerthLane(i)};
        check(LuxuryMesh::CanStand(guest.feet,false) && LuxuryAmenities::Reach(LuxuryAmenities::bed,
            {guest.feet.x,ExplorerCabin::deck+.88f,guest.feet.y},ExplorerCabin::deck),"Pillow is unreachable");
        guest.amenities.active=LuxuryAmenities::bed;
        guest.amenities.sleepSlot=i;
        const auto p=guest.Pelvis();
        check(p.z==guest.feet.y && std::abs(p.z-LuxuryMesh::berthZ)+.4f<=LuxuryMesh::berthHalfWidth,
              "Sleeping position outside mattress");
        check(!guest.amenities.Advance(.02f,true,{0,1}) && !guest.amenities.Sleeping(),"Motion did not wake sleeper");
    }
    ExplorerInteraction::Choice choice;
    ExplorerInteraction rows;
    for(int i=0;i<3;++i)rows.targets[i].enabled=i!=1;
    choice.Scroll(-.5);
    check(choice.Select(rows.targets,3,-1)==0,"Fractional wheel tick lost");
    choice.Scroll(-.5);
    check(choice.Select(rows.targets,3,-1)==2 && choice.Select(rows.targets,3,0)==2,
          "A disabled action or idle pointer intercepted wheel choice");
    ExplorerFlight ship;
    check(ship.Spawn(2,1,1,1,{0,earth+1000.,0},earth) && !ship.grounded,"Airborne ship");
    {
        auto orbit=ship;
        orbit.grounded=true;
        const double g=orbit.mu/glm::dot(orbit.position,orbit.position);
        check(glm::distance(orbit.CabinAcceleration(),glm::dvec3(0,-g,0))<1e-9,"Parked ship lost local gravity");
        orbit.mu*=.2;
        check(std::abs(orbit.CabinAcceleration().y+.2*g)<1e-9,"Parked ship used Earth gravity on a moon");
        orbit=ship;
        check(orbit.CabinAcceleration()==glm::dvec3(0),"Free fall applied the planet's pull twice");
        orbit.stabilizing=true;
        orbit.Advance(.05,{},sea);
        check(std::abs(orbit.CabinAcceleration().y+g)<.001,"Hovering ship had a weightless cabin");
        orbit=ship;
        auto allowed=[&]{return MagneticBoots::Allowed(orbit,orbit,orbit.grounded);};
        check(!allowed(),"Boots enabled in strong surface gravity");
        for(double altitude:{ExplorerFlight::atmosphereTop-1.,ExplorerFlight::atmosphereTop+1.,400000.}){
            orbit.position.y=earth+altitude;
            orbit.velocity={};
            check(!allowed(),"Altitude alone enabled magnetic boots");
            const double speed=std::sqrt(orbit.mu/orbit.position.y);
            orbit.velocity={0,speed,0};
            check(!allowed(),"Radial speed mistaken for orbit");
            orbit.velocity={speed,0,0};
            check(allowed(),"Boots unavailable in orbital free fall");
        }
        orbit.grounded=true;
        check(!allowed(),"Grounded hull received orbital weightlessness");
        orbit.grounded=false;
        check(glm::length(orbit.CabinAcceleration())<1e-7,"Coasting in orbit added weight");
        const double r=orbit.position.y;
        const auto tidal=orbit.CabinAcceleration({orbit.position,orbit.mu},{0,10,0},{},{});
        check(std::abs(tidal.y-orbit.mu*(1/(r*r)-1/((r+10)*(r+10))))<1e-10,
              "Gravity gradient across the cabin lost its inverse-square falloff");
        const auto rotating=orbit.CabinAcceleration({},{2,0,0},{1,0,0},{0,1,0});
        check(glm::distance(rotating,glm::dvec3(2,0,2))<1e-9,"Rotating deck lost centrifugal or Coriolis acceleration");
        auto drifting=orbit;
        drifting.angularVelocity={0,.75,0};
        auto substep=drifting;
        glm::dmat3 deck(1),splitDeck(1);
        drifting.RotateDeck(.1,deck);
        for(int i=0;i<10;++i)substep.RotateDeck(.01,splitDeck);
        check(deck[2].x>0 && glm::distance(deck[2],splitDeck[2])<1e-12 &&
              std::abs(glm::determinant(deck)-1)<1e-12,"Unattended hull spin depended on frame rate");
        check(MagneticBoots::LowGravity(MagneticBoots::maxGravity) &&
              !MagneticBoots::LowGravity(MagneticBoots::maxGravity+.001),"Boot gravity cutoff");
        RingDrive ring;
        check(ring.off && ring.Gravity()==0,"Centrifuge started enabled");
        ring.off=0;ring.Advance(8);
        check(!MagneticBoots::LowGravity(ring.Gravity()),"Boots enabled at full spin");
        ring.rate=32768;
        check(MagneticBoots::LowGravity(ring.Gravity()),"Boots unavailable at quarter gravity");
        ExplorerCabin crew;
        crew.walking=true;crew.gravity=false;
        crew.feet={0,-2.5f};crew.StandOn(crew.deck);
        auto boots=[&](bool pack=false){return MagneticBoots::OnDeck(crew.suit,crew.deck,pack,allowed());};
        check(boots() && !boots(true) && !MagneticBoots::OnDeck(crew.suit,crew.deck,false,
              MagneticBoots::Allowed(ship,ship,ship.grounded)),"Boot lock ignored pack or gravity");
        crew.suit.SetAirborneMotion(crew.deck+1.4f,{});
        check(!boots(),"Deck attracted a drifting suit from across the room");
        crew.suit.SetAirborneMotion(crew.deck+.94f,{0,.7f,0});
        check(!boots(),"Reattached during push-off");
        crew.suit.SetAirborneMotion(crew.deck+.94f,{0,-.12f,0});
        for(int i=0;i<90;++i){
            check(boots(),"Lost magnetic contact mid-stride");
            crew.Walk(1.f/60,{0,1},{0,1},false,MagneticBoots::traction,[](glm::vec2){return -2.25f;});
        }
        check(crew.feet.y> -1.2f && !crew.gravity && !crew.suit.Airborne(),"Boots failed to walk in zero g");
        // Switching off the pack above reach must settle, without teleporting
        // the astronaut or adding gravity to the rest of the cabin.
        crew.feet={0,-2.5f};
        crew.suit.SetAirborneMotion(crew.deck+1.38f,{0,.12f,.08f});
        check(crew.WalkingGravity({},true,false)==0 && crew.WalkingGravity({},false,true)==0 &&
              crew.WalkingGravity({0,-1.62f,0},false,false)==1.62f,"Boots overrode flight or natural gravity");
        for(int i=0;i<100;++i){
            const float height=crew.suit.Height();
            crew.Walk(1.f/60,{}, {0,1},false,crew.WalkingGravity({},false,false),[](glm::vec2){return -2.25f;});
            check(std::abs(crew.suit.Height()-height)<.04f,"Boots snapped to cabin floor");
        }
        check(!crew.suit.Airborne() && boots() && !crew.gravity,"Unpowered suit stranded above deck");
        crew.ramp=1;crew.feet={0,-7.f};
        crew.suit.SetAirborneMotion(crew.deck+1.38f,{});
        check(crew.WalkingGravity({},false,false)==0,"Exposed ramp pulled distant EVA suit");
        crew.ring.aboard=true;
        crew.suit.SetAirborneMotion(1.5f,{});
        check(crew.WalkingGravity({},false,false)>0 && crew.WalkingGravity({},true,false)==0,
              "Stopped centrifuge did not use its local deck");
    }
    {
        // Exercise each rendered alcove, including the arc wrap, both
        // levels, and a rotor that moves during entry, sleep and wake.
        int count=0;
        for(int module=0;module<12;++module)RingDeck::Furnish(module,[&](RingDeck::Bay bay){
            if(bay.type!=RingDeck::Fixture::Bunk)return;
            ExplorerCabin sleeper;
            sleeper.walking=sleeper.endurance=sleeper.ring.aboard=true;
            auto& ring=sleeper.ring;
            ring.arc=RingDeck::Along(bay.arc,0);
            ring.lane=-1.1f;
            check(ring.BunkPair()<0,"Medical cabinet offered a bunk through the aisle");
            ring.lane=1.1f;
            ring.drive.off=0;ring.drive.rate=65535;
            sleeper.StandOn(0);
            check(ring.BunkPair()==count && RingDeck::Clear(ring.lane,ring.arc),"Bunk unreachable from aisle");
            for(int tier=0;tier<2;++tier,++count){
                const auto rig=tier?CabinMotion::ArmRig::Suit:CabinMotion::ArmRig::Man;
                const auto before=sleeper.Pelvis();
                sleeper.SleepInBed(ring.Frame()[0],count,rig);
                check(glm::distance(before,sleeper.SeatPelvis())<.001f,"Bunk transfer snapped across aisle");
                ring.drive.Advance(1.f);
                sleeper.AnimateCrewTime(1.f);
                check(RingDrive::InRing(sleeper.SeatPelvis()),"Bunk transfer left the rotating deck");
                sleeper.AnimateCrewTime(1.f);
                const auto local=glm::transpose(ring.drive.Rotation())*sleeper.Pelvis();
                const auto eyes=glm::transpose(ring.BunkFrame(count))*(sleeper.Eye()-sleeper.Pelvis());
                check(sleeper.SleepSlot()==count+1 && !sleeper.FreeToFly() && eyes.z<-.5f &&
                      RingDrive::InRing(sleeper.Eye()),"Sleeper missed the selected bunk or pillow");
                ring.drive.Advance(3.f);
                check(glm::distance(sleeper.Pelvis(),ring.drive.Rotation()*local)<.001f,
                      "Sleeping occupant slipped off a spinning bunk");
                sleeper.WakeFromBed(sleeper.InitialCrewLook());
                check(sleeper.SleepSlot()==0 && RingDrive::InRing(sleeper.SeatPelvis()),"Bunk wake lost the rotor");
                sleeper.AnimateCrewTime(2.f);
                check(sleeper.FreeToFly() && glm::distance(sleeper.Pelvis(),ring.Point(sleeper.suit.Height()))<.001f &&
                      RingDeck::Clear(ring.lane,ring.arc),"Wake did not restore a clear aisle");
            }
        });
        check(count==RingDeck::bunkCount,"Some Endurance beds are missing");
    }
    ExplorerCabin cabin;
    cabin.walking=true;
    cabin.feet={0,-2.4f};
    auto walk=[&](float dt){
        cabin.Walk(dt,{0,1},{0,-1},true,9.81f,[](glm::vec2){return -2.25f;});
    };
    walk(0);
    {
        const auto ground=[](glm::vec2){return -ExplorerCabin::belly;};
        // Retract the ramp while the leaves move in the opposite direction.
        ExplorerCabin gate;
        float lastLead=0,lastRear=0,lastTip=1;
        for(int frame=0;frame<=120;++frame){
            gate.door=frame/120.f;
            gate.ramp=1.f-gate.door;
            const float lead=gate.LeafOffset(2,gate.door),rear=gate.LeafOffset(3,gate.door);
            const float panel=gate.RampExtension(gate.ramp);
            check(lead>=lastLead && rear>=lastRear && panel<=lastTip &&
                  lead>=rear && lead-rear<=gate.leafPitch+.0001f,"Hatch leaves separated or reversed");
            check(gate.LeafOffset(0,gate.door)==-lead && gate.LeafOffset(1,gate.door)==-rear,
                  "Hatch leaves crossed the centre");
            const float tip=glm::mix(gate.sill,gate.edge,panel);
            if(panel>.01f){
                check(std::abs(gate.Floor({0,tip+.001f},-20)-glm::mix(gate.deck,gate.rampFoot,panel))<.001f,
                      "Moving ramp lost its collision surface");
                check(gate.Floor({0,tip-.001f},-20)==-20,"Invisible ramp floor");
            }
            lastLead=lead;lastRear=rear;lastTip=panel;
        }
        gate=cabin;
        check(gate.ToggleRamp(false) && !gate.open,"Enabling the ramp opened the doors");
        gate.Animate(2);
        check(gate.ramp==1 && gate.door==0 && !gate.CanStand({0,gate.sill}),
              "Extended ramp allowed crossing a closed hatch");
        gate.feet={0,-7};
        check(gate.OnRamp() && !gate.ToggleRamp(false) && gate.ToggleDoor(false),
              "Ramp occupancy should only block ramp retraction");
        gate.Animate(2);
        check(gate.ToggleDoor(false) && gate.rampEnabled,"Closing the doors retracted the ramp");
        gate.Animate(2);
        check(!gate.SteppedOffRamp(false) && gate.ramp==1 && gate.ToggleDoor(false),
              "Suit outside the closed doors lost ramp support");
        gate.feet=cabin.feet;
        check(gate.ToggleRamp(false) && gate.open,"Disabling the ramp closed the doors");
        gate.Animate(2);
        gate.feet={0,gate.sill-.1f};
        check(!gate.ToggleDoor(false) && !gate.OnRamp() && gate.Floor(gate.feet,-20)==-20 &&
              gate.SteppedOffRamp(false) && !gate.SteppedOffRamp(true),
              "Open doors with no ramp should release the suit at the sill in flight");
        // Traverse Wayfarer's loading gate, hangar, bridge and pressure
        // hatch in both directions, then step off the deployed gate.
        ExplorerCabin carrier;
        carrier.walking=carrier.carrier=carrier.loading=carrier.open=true;
        carrier.rampEnabled=true;carrier.door=carrier.ramp=1;
        constexpr float toe=CargoDeck::rear-CargoDeck::rampLength;
        carrier.feet={0,toe};
        for(int i=0;i<1800 && carrier.feet.y< -3.f;++i)
            carrier.Walk(1.f/60,{0,1},{0,1},true,9.81f,ground);
        check(carrier.Inside() && carrier.feet.y>=-3.f,"Loading gate to crew deck blocked");
        for(int i=0;i<1800 && carrier.feet.y>=toe;++i)
            carrier.Walk(1.f/60,{0,-1},{0,1},true,9.81f,ground);
        check(carrier.feet.y<toe && !carrier.CargoFloor(carrier.feet),"Cargo ramp exit blocked");
        carrier.loading=false;
        carrier.feet={0,CargoDeck::rear+1};
        check(!carrier.CanStand({0,CargoDeck::rear+.2f}),"Suit clipped the raised cargo gate");
        // Approach from either ramp edge, at both walking and running speed.
        for(float side:{-1.f,1.f})for(float dt:{1.f/120,1.f/30,.1f})for(bool run:{false,true})
        for(bool seats:{false,true})for(float offset:{.60f,.90f,1.04f}){
            ExplorerCabin crew;
            crew.walking=true;crew.chairs=seats;crew.open=crew.rampEnabled=true;crew.door=crew.ramp=1;
            crew.feet={side*offset,-8};
            for(int i=0;i<8.f/dt && crew.feet.y< -2.8f;++i){
                auto before=crew.feet;
                crew.Walk(dt,{0,1},{0,1},run,9.81f,ground);
                check(glm::distance(before,crew.feet)<=4.31f*dt,"Hatch guide added speed");
                if(crew.feet.y>=crew.outerStop && crew.feet.y<=crew.innerStop)
                    check(std::abs(crew.feet.x)<crew.hatchClearance,"Suit overlapped hatch frame");
            }
            check(crew.feet.y>= -2.8f,"Off-centre boarding stopped at hatch or first seat");
        }
        for(float side:{-1.f,1.f}){
            ExplorerCabin angled;
            angled.walking=angled.open=angled.rampEnabled=true;angled.door=angled.ramp=1;
            angled.feet={side*.77f,-6.1f};
            for(int i=0;i<120 && angled.feet.y<=angled.innerStop;++i)
                angled.Walk(1.f/60,{0,1},glm::normalize(glm::vec2(side*.24f,1)),false,9.81f,ground);
            check(angled.Inside() && angled.feet.y>angled.innerStop,"Angled approach caught the jamb");
            angled.feet={side*.95f,-5.05f};
            angled.suit={};
            for(int i=0;i<120 && !angled.Inside();++i)
                angled.Float(1.f/60,{0,0,1},{0,0,1},false);
            check(angled.Inside(),"Floating suit failed to clear the jamb");
        }
        auto crew=cabin;
        crew.open=true;crew.door=1;
        crew.feet={0,crew.sill+.30f};
        check(!crew.ToggleDoor(true),"Door closed on inside edge of suit");
        for(float side:{-1.f,1.f}){
            crew=cabin;
            crew.feet={0,crew.sill+side*.15f};
            for(int i=0;i<30;++i)crew.Walk(1.f/60,{0,-side},{0,1},true,9.81f,ground);
            check((crew.feet.y-crew.sill)*side>0,"Closed hatch allowed crossing");
            for(int i=0;i<60;++i)crew.Walk(1.f/60,{0,side},{0,1},false,9.81f,ground);
            check((crew.feet.y-crew.sill)*side>.50f,"Suit failed to retreat after hatch closure");
        }
        crew=cabin;
        crew.open=crew.rampEnabled=true;crew.door=crew.ramp=1;crew.feet={.94f,-5.55f};
        const auto start=crew.feet;
        for(int i=0;i<30;++i)crew.Walk(1.f/60,{0,1},{0,1},false,9.81f,ground,
            [](glm::vec3){return glm::vec3(0);});
        check(crew.feet==start,"Hatch guide bypassed an external obstruction");
    }
    {
        ExplorerCabin crew=cabin;
        check(!crew.gravity,"New cabin started with artificial gravity");
        auto drift=[&](glm::vec3 command,int frames){
            for(int i=0;i<frames;++i)crew.Float(1.f/60,command,{0,0,-1},false);
        };
        drift({1,1,0},12);
        const auto moving=crew.Pelvis(),speed=crew.Velocity();
        check(speed.x>.2f && speed.y>.2f,"Suit thrusters accelerate vertically and laterally");
        drift({},12);
        check(glm::distance(crew.Pelvis(),moving+.2f*speed)<1e-4f,"Momentum persists with controls released");
        drift({0,1,0},60);
        check(crew.Pelvis().y<=crew.HeightLimit(crew.feet) && crew.Velocity().y==0.f &&
              crew.Velocity().x>.2f,"Ceiling stops only vertical drift");
        drift({1,0,0},80);
        check(crew.feet.x<=crew.WalkLimit(crew.feet.y) && crew.Velocity().x==0.f,
              "No drift through cabin lining");
        const float high=crew.Pelvis().y;
        crew.SetGravity(true);
        check(crew.Pelvis().y==high && crew.suit.Airborne(),"Gravity returns without a position snap");
        for(int i=0;i<90;++i){
            const auto before=crew.Pelvis();
            crew.Walk(1.f/60,{},{0,-1},false,9.81f,[](glm::vec2){return -2.25f;});
            check(glm::distance(before,crew.Pelvis())<.09f,"Smooth return to deck");
        }
        check(!crew.suit.Airborne() && crew.Pelvis().y<high-.3f,"Boots return to deck");
        crew=cabin;
        crew.SetGravity(false);
        crew.Float(.1f,{1,0,0},{0,0,-1},false,[](glm::vec3){return glm::vec3(0);});
        check(crew.feet.x==0 && crew.Velocity().x==0,"Floating suits respect other player contacts");
        drift({0,-1,1},180);
        check(crew.Inside() && crew.Velocity().z==0 && crew.Pelvis().y>=ExplorerCabin::deck+.87f,
              "Closed hatch and deck block floating suits");
        check(crew.ToggleDoor(false),"Floating suit can open rear hatch");
        crew.Animate(2);
        for(int i=0;i<360 && !crew.SteppedOffRamp(false);++i)drift({0,0,1},1);
        ExplorerDrop release;
        check(!crew.rampEnabled && crew.feet.y>crew.sill-.2f &&
              release.Begin(ship,crew,glm::dmat3(1)) && release.velocity.z<-1.,
              "Floating passenger can drift out of the cabin and carry momentum");
    }
    {
        ExplorerCabin crew=cabin;
        crew.Float(.1f,{0,1,0},{0,0,1},false,{}, {1,0,0});
        check(crew.Velocity().x>.24f && crew.Velocity().y==0,"Rolled EVA used the deck's vertical axis");
        crew.feet={.98f,.53f};
        crew.suit.SetAirborneMotion(crew.HeightLimit(crew.feet),{.4f,0,.1f});
        check(crew.FreeToFly() && crew.CanStand(crew.feet) && crew.CanSitAtHelm(),"Drifting beside the helm could not sit");
        ExplorerInteraction menu;
        menu.Layout(crew,false,true,false,true,{0,1,0},68,{1280,720},false,true,false,false,{}, {0,0,1});
        check(menu.count==1 && menu.targets[0].action==ExplorerInteraction::Action::Sit,"Vertical EVA lost helm interaction");
        check(crew.SitAtHelm({0,1,0}) && !crew.FreeToFly() && crew.Velocity()==glm::vec3(0) &&
              !crew.TakeControl(),"EVA did not stop during helm transfer");
        crew.Animate(crew.TransferDuration());
        check(crew.TakeControl() && !crew.gravity,"Zero-g helm handoff failed");
        crew.ReleaseControl();
        crew.feet={0,-.24f};
        check(!crew.CanSitAtHelm(),"Out-of-reach helm interaction");
    }
    // The Endurance aft entrance mates with Ranger's independent floor
    // hatch. Start beside the helm, then return from each actual lift pad.
    for(bool outbound:{true,false})for(bool pack:{true,false})for(unsigned hull:{
        Multiplayer::EnduranceHull,Multiplayer::RangerHull}){
        Multiplayer::ShipState docked;
        docked.variant=hull;
        docked.rampFoot=ExplorerCabin::deck;
        ShipDocking::SetPort(docked,true);
        const auto pad=ShipDocking::Lift::Pad(docked);
        ExplorerCabin crew;
        crew.walking=crew.chairs=crew.enclosedBridge=true;
        crew.endurance=hull==Multiplayer::EnduranceHull;
        crew.open=crew.rampEnabled=crew.endurance;
        crew.door=crew.ramp=crew.endurance?1.f:0.f;
        crew.floorDock=docked.floorDock!=0;
        crew.rampFoot=docked.rampFoot;
        crew.feet=outbound?glm::vec2(.94f,PilotSeat::stand):glm::vec2(crew.endurance?.60f:0.f,pad.z);
        const float dir=outbound?-1.f:1.f;
        const auto floor=[](glm::vec2){return ExplorerCabin::deck;};
        crew.Walk(0,{},{0,dir},false,6.5f,floor);
        if(pack)crew.suit.SetAirborneMotion(outbound?.4f:pad.y,{});
        const auto reached=[&](){return outbound?crew.feet.y<pad.z-.03f:crew.AtControls();};
        for(int i=0;i<1200 && !reached();++i){
            const auto before=crew.Pelvis();
            if(pack)crew.Float(1.f/120,{0,0,1},glm::normalize(glm::vec3(.12f,.08f,dir)),false);
            else crew.Walk(1.f/120,{0,1},glm::normalize(glm::vec2(.12f,dir)),false,6.5f,floor);
            check(!crew.SteppedOffRamp(false) && glm::distance(before,crew.Pelvis())<.06f,
                  "Docking corridor lost support or snapped the passenger");
        }
        check(reached(),"Endurance/Ranger crew stuck between helm and docking lift");
    }
    ExplorerInteraction controls;
    const glm::vec2 screen{1600,900};
    controls.Layout(cabin,false,true,false,false,{0,0,-1},68,screen);
    check(controls.Quick(screen)==ExplorerInteraction::Action::Hatch && cabin.ToggleDoor(false),
          "Passenger can operate rear keypad during flight");
    check(controls.count==2 && controls.targets[1].action==ExplorerInteraction::Action::Ramp &&
          controls.targets[1].enabled && cabin.ToggleRamp(false),"Rear keypad has a separate ramp control");
    cabin.Animate(.5f);
    check(!cabin.CanStand({0,ExplorerCabin::sill}),"Wait for doors to open");
    cabin.Animate(1.f);
    ExplorerDrop drop;
    const glm::dmat3 heading({0,0,-1},{0,1,0},{1,0,0});
    check(!drop.Begin(ship,cabin,heading),"No release while inside cabin");
    {
        ExplorerCabin bridge;
        bridge.StartAtBridge();
        check(bridge.GrandSalon() && !bridge.walking && bridge.SeatedPilot() && bridge.AtControls() &&
              bridge.CanStand(bridge.feet) && glm::distance(bridge.PilotEye(),GrandDeck::helmOffset+PilotSeat::eye)<.01f,
              "Piloted yacht did not start at the upper flight displays");
        bridge.ReleaseControl();
        check(bridge.CanSitAtHelm() && !bridge.CanTakeControl() && bridge.SitAtHelm({0,0,1}),
              "Upper seat inaccessible after releasing controls");
        bridge.AnimateCrewTime(bridge.TransferDuration());
        check(bridge.CanTakeControl() && bridge.TakeControl() && bridge.GrandSalon(),
              "Yacht lost the primary bridge when resuming control");
        ExplorerDrop released;
        check(released.Begin(ship,bridge,heading,true) &&
              glm::distance(released.position,ship.position+heading*glm::dvec3(bridge.HelmPelvis()))<1.e-6,
              "Lost yacht moved seated captain to lower docking helm");
    }
    for(float x:{-GrandDeck::helmX,GrandDeck::helmX}){
        ExplorerCabin bridge;
        bridge.StartAtBridge();
        bridge.ReleaseControl();
        bridge.feet={x,GrandDeck::origin+GrandDeck::captainZ};
        const auto eye=bridge.Eye(),pelvis=bridge.Pelvis();
        using Action=ExplorerInteraction::Action;
        controls.Layout(bridge,false,true,false,false,{0,0,1},68,screen);
        check(controls.count>=1 && controls.targets[0].action==Action::FlightControl &&
              controls.Quick(screen)==Action::None,"Use hold F at the upper bridge");
        auto pending=bridge;
        pending.feet={0,GrandDeck::origin+5.57f};
        check(!pending.AtControls() && !pending.TakeControl(),"Casino offered flight controls");
        pending.feet={0,GrandDeck::origin};
        check(!pending.TakeControl() && pending.walking,"Late grant moved a pilot away from the elevator");
        ExplorerDrop released;
        check(bridge.TakeControl() && !bridge.walking && !bridge.SeatedPilot() && bridge.PilotEye()==eye &&
              released.Begin(ship,bridge,heading,true) &&
              glm::distance(released.position,ship.position+heading*glm::dvec3(pelvis))<1.e-6,
              "Lost ship moved upper bridge pilot to the downstairs seat");
        bridge.ReleaseControl();
        check(bridge.walking && bridge.GrandSalon() && bridge.Eye()==eye && bridge.Pelvis()==pelvis,
              "Upper bridge release changed decks or moved the pilot");
        bridge.feet={GrandDeck::spaX-.24f,GrandDeck::origin+GrandDeck::spaZ};
        for(const auto& point:{GrandDeck::showerValve,GrandDeck::showerPlate}){
            controls.Layout(bridge,false,true,false,false,glm::normalize(point-bridge.Eye()),68,screen);
            check(controls.count && controls.targets[controls.count-1].action==Action::Shower,
                  "Spa valve or overhead plate missing shower switch");
            bridge.shower=!bridge.shower;
        }
    }
    bool crossed=false;
    for(int i=0;i<350 && !cabin.SteppedOffRamp(false);++i){
        walk(1.f/60);
        if(cabin.OnRamp() && cabin.feet.y>=ExplorerCabin::edge){
            check(!cabin.ToggleRamp(false) && !cabin.SteppedOffRamp(false),"Ramp supports passenger during flight");
            crossed=true;
        }
    }
    check(crossed && cabin.feet.y<ExplorerCabin::edge && !cabin.SteppedOffRamp(true),
          "Walk off the back only in flight");
    auto side=cabin;
    side.feet={1.1f,-8};
    check(side.SteppedOffRamp(false),"Side exit from ramp");
    ship.velocity={70,4,0};
    ship.angularVelocity={0,.12,0};
    ship.rollRate=.3;
    const auto offset=heading*glm::dvec3(cabin.Pelvis());
    const auto stride=cabin.suit.Velocity();
    const auto launch=ship.velocity+glm::cross(ship.angularVelocity+heading[2]*.3,offset)+
                      heading*glm::dvec3(stride.x,cabin.suit.VerticalSpeed(),stride.y);
    check(drop.Begin(ship,cabin,heading) && drop.Active() && drop.body==ship.body &&
          glm::distance(drop.position,ship.position+offset)<1e-6 && glm::distance(drop.velocity,launch)<1e-6,
          "Release inherits hull, spin and suit motion");
    check(!drop.Begin(ship,cabin,heading),"Do not reattach a falling suit");
    check(!drop.FreeFlight() && drop.CanManeuver() && drop.LiftImpulse(1,{0,1,0},.1)==glm::dvec3(0,.25,0),
          "EVA unavailable during atmospheric free fall");
    {
        auto flying=drop;
        flying.velocity={0,-60,0};
        flying.velocity+=flying.LiftImpulse(1,{1,0,0},.1);
        flying.Advance(.1,sea,true);
        check(flying.velocity.x>0 && flying.velocity.y<0 && flying.brakeOutput>0,
              "EVA lost steering or descent braking during free fall");
        flying.downed=true;
        check(!flying.CanManeuver() && flying.LiftImpulse(1,{1,0,0},.1)==glm::dvec3(0),"Ragdoll still had thrust");
    }
    const auto start=drop.position;
    check(!drop.Advance(.1,sea) && drop.position.x>start.x+5 && drop.velocity.y<launch.y,
          "Motion remains continuous on release");
    auto vacuum=drop;
    vacuum.density=0;
    check(!drop.Advance(8,sea) && !vacuum.Advance(8,sea) && -drop.velocity.y < -.8*vacuum.velocity.y,
          "Atmosphere slows descent");
    check(drop.Advance(30,sea) && std::abs(glm::length(drop.position)-earth-ExplorerDrop::clearance)<1e-6,
          "Drop stops at sea or terrain");
    check(SuitImpact::Hard(drop.touchdownSpeed) && drop.velocity==glm::dvec3(0),
          "Landing lost its incoming speed before ragdoll handoff");
    vacuum.position={0,earth+20,0};
    vacuum.velocity={4000,-1000,0};
    check(vacuum.Advance(.1,[](glm::dvec3){return earth+9.;}) &&
          std::abs(vacuum.position.x-40.48)<.1,"Fast touchdown stops at first contact");
    vacuum.position={0,earth+400000,0};
    vacuum.velocity={std::sqrt(vacuum.mu/vacuum.position.y),0,0};
    check(!vacuum.Advance(600,sea) && std::abs(glm::length(vacuum.position)-earth-400000)<.01,
          "A suit dropped at orbital speed stays in orbit");
    vacuum.radius=vacuum.mu=0;
    vacuum.position={};
    vacuum.velocity={1,0,0};
    check(!vacuum.Advance(2,sea) && vacuum.position==glm::dvec3(2,0,0),"Drift without a planetary surface");
    for(int axis:{-1,1}){
        auto eva=vacuum;
        const glm::dvec3 up(0,0,-1);
        for(int frame=0;frame<20;++frame){
            const auto impulse=eva.LiftImpulse(axis,up,.025);
            eva.velocity+=impulse;
            eva.Advance(.05,sea);
            eva.velocity+=impulse;
        }
        check(glm::distance(eva.velocity,vacuum.velocity+up*(2.5*axis))<1e-8 &&
              glm::distance(eva.position,vacuum.position+vacuum.velocity+up*(1.25*axis))<1e-8,
              "Suit thrust must respect the EVA up axis and preserve inherited motion");
        const auto coast=eva.velocity;
        eva.velocity+=eva.LiftImpulse(0,up,.1);
        eva.Advance(.1,sea);
        check(eva.velocity==coast,"Released suit must coast without vertical input");
    }
}
