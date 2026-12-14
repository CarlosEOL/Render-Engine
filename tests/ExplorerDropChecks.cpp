#include "ExplorerDrop.h"
#include "ExplorerInteraction.h"
#include <stdexcept>

void CheckExplorerDrop(){
    const auto check=[](bool ok,const char* message){if(!ok)throw std::runtime_error(message);};
    constexpr double earth=6371000;
    const auto sea=[](glm::dvec3){return earth;};
    ExplorerFlight ship;
    check(ship.Spawn(2,1,1,1,{0,earth+1000.,0},earth) && !ship.grounded,"Airborne ship");
    ExplorerCabin cabin;
    cabin.walking=true;
    cabin.feet={0,-2.4f};
    auto walk=[&](float dt){
        cabin.Walk(dt,{0,1},{0,-1},true,9.81f,[](glm::vec2){return -2.25f;});
    };
    walk(0);
    {
        const auto ground=[](glm::vec2){return -ExplorerCabin::belly;};
        // Follow both stages through every reversal. The follower slides
        // behind the lead, never exposing a gap in the middle of a panel.
        ExplorerCabin gate;
        float lastLead=0,lastRear=0,lastTip=0;
        for(int frame=0;frame<=120;++frame){
            gate.door=frame/120.f;
            const float lead=gate.LeafOffset(2,gate.door),rear=gate.LeafOffset(3,gate.door);
            const float panel=gate.RampExtension(gate.door);
            check(lead>=lastLead && rear>=lastRear && panel>=lastTip &&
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
        // Traverse Wayfarer's loading gate, hangar, bridge and pressure
        // hatch in both directions, then step off the deployed gate.
        ExplorerCabin carrier;
        carrier.walking=carrier.carrier=carrier.loading=carrier.open=true;
        carrier.door=1;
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
            crew.walking=true;crew.chairs=seats;crew.open=true;crew.door=1;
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
            angled.walking=angled.open=true;angled.door=1;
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
        crew.open=true;crew.door=1;crew.feet={.94f,-5.55f};
        const auto start=crew.feet;
        for(int i=0;i<30;++i)crew.Walk(1.f/60,{0,1},{0,1},false,9.81f,ground,
            [](glm::vec3){return glm::vec3(0);});
        check(crew.feet==start,"Hatch guide bypassed an external obstruction");
    }
    {
        ExplorerCabin crew=cabin;
        check(crew.gravity,"Cabin begins with gravity");
        crew.SetGravity(false);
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
        check(release.Begin(ship,crew,glm::dmat3(1)) && release.velocity.z<-1.,
              "Floating passenger can drift out of the cabin and carry momentum");
    }
    ExplorerInteraction controls;
    const glm::vec2 screen{1600,900};
    controls.Layout(cabin,false,true,false,false,{0,0,-1},68,screen);
    check(controls.Quick(screen)==ExplorerInteraction::Action::Hatch && cabin.ToggleDoor(false),
          "Passenger can operate rear keypad during flight");
    cabin.Animate(.5f);
    check(!cabin.CanStand({0,ExplorerCabin::sill}),"Wait for ramp extension");
    cabin.Animate(1.f);
    ExplorerDrop drop;
    const glm::dmat3 heading({0,0,-1},{0,1,0},{1,0,0});
    check(!drop.Begin(ship,cabin,heading),"No release while inside cabin");
    bool crossed=false;
    for(int i=0;i<350 && !cabin.SteppedOffRamp(false);++i){
        walk(1.f/60);
        if(cabin.OnRamp() && cabin.feet.y>=ExplorerCabin::edge){
            check(!cabin.ToggleDoor(false) && !cabin.SteppedOffRamp(false),"Ramp supports passenger during flight");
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
    check(drop.LiftImpulse(1,{0,1,0},.1)==glm::dvec3(0),"Suit lift must not change an atmospheric drop");
    const auto start=drop.position;
    check(!drop.Advance(.1,sea) && drop.position.x>start.x+5 && drop.velocity.y<launch.y,
          "Motion remains continuous on release");
    auto vacuum=drop;
    vacuum.density=0;
    check(!drop.Advance(8,sea) && !vacuum.Advance(8,sea) && -drop.velocity.y < -.8*vacuum.velocity.y,
          "Atmosphere slows descent");
    check(drop.Advance(30,sea) && std::abs(glm::length(drop.position)-earth-ExplorerDrop::clearance)<1e-6,
          "Drop stops at sea or terrain");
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
