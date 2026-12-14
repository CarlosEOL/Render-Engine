#pragma once
#include <glm/gtc/quaternion.hpp>
#include "FleetCollision.h"
#include "CargoVehicles.h"
#include "CargoFlight.h"
#include <stdexcept>

inline void CheckFleetCollision(){
    using namespace FleetCollision;
    const V up(0,1,0);
    const Frame axes=glm::mat3_cast(glm::angleAxis(.54,glm::normalize(V(.2,1,.5))));
    for(int kind=0;kind<11;++kind){
        const auto check=[&](bool ok,const char* message){
            if(!ok)throw std::runtime_error(std::string(message)+" (hull "+std::to_string(kind)+")");
        };
        Ship s;
        s.body=0;s.owner=0;s.system=1;s.position={1200.,6371600.,33000.};s.axes=axes;
        s.fighter=kind==5;s.carrier=kind==6;s.variant=kind<=4?kind:kind==7?Multiplayer::RangerHull:kind==8?Multiplayer::EnduranceHull:0;
        if(kind>=9){s.variant=kind-2;s.carrier=1;}
        const auto clearShaft=[&](V from,V to){
            SurfaceCollision probe(from,to-from,SurfaceCollision::Shape::Camera);
            Geometry(s).Collect(probe,s,Frame(1),{});
            check(glm::distance(from+probe.Sweep(to-from),to)<.01,"Obstruction in elevator shaft");
        };
        if(s.variant==Multiplayer::EnduranceHull){
            constexpr double axis=RingDrive::axisHeight;
            clearShaft({0,.55,0},{0,axis,0});
            clearShaft({0,axis,0},{25,axis,0});
            for(double side:{-.45,.45})for(double end:{-.55,.55}){
                clearShaft({side,.55,end},{side,axis,end});
                clearShaft({0,axis+side,end},{25,axis+side,end});
            }
            for(bool stopped:{false,true}){
                ExplorerCabin c;
                c.walking=true;c.feet={.27f,RingDeck::padZ-.5f};c.StandOn(c.deck);
                auto& ring=c.ring;
                ring.drive.phase=62000;
                if(stopped){ring.drive.rate=0;ring.drive.off=1;}
                for(bool returning:{false,true}){
                    if(returning){ring.arc=-1.48f;ring.lane=.89f;}
                    const auto start=c.Eye();
                    check(c.CallRingLift() && !c.CallRingLift() && c.Eye()==start && ring.aboard==returning,
                          "Ring transfer skipped boarding");
                    for(int j=0;j<1450 && c.RingRide();++j){
                        const auto eye=c.Eye(),upBefore=ring.Frame()[1];
                        ring.drive.Advance(1.f/60);
                        c.RideLift(1.f/60);
                        check(glm::distance(eye,c.Eye())<.32f && glm::dot(upBefore,ring.Frame()[1])>.998f,
                              "Ring elevator jumped or flipped");
                        if(ring.riding){
                            const auto signal=c.LiftSignal();
                            const auto frame=RingDeck::CarAxes((signal.x-c.ringCar)*RingDrive::turn,signal.y);
                            check(glm::distance(frame[1],ring.Frame()[1])<.0001f,"Remote elevator lost alignment");
                        }
                    }
                    check(c.liftTime==0 && !ring.riding && ring.aboard!=returning &&
                          (returning?c.Inside() && c.RingLift():RingDrive::InRing(c.Pelvis())),
                          "Ring elevator missed landing");
                }
            }
        }
        if(s.carrier){
            ExplorerCabin c;
            c.walking=c.carrier=true;
            c.feet={0,CargoDeck::landing};
            check(!c.CallTram(false),"Lift crossed a sealed pressure door");
            c.open=true;
            check(c.CallTram(false),"Missing transfer from parking");
            c.RideLift(.1f);
            check(c.feet.y==CargoDeck::landing,"Car moved before doors were clear");
            auto ride=[&](){
                for(int j=0;j<340 && c.liftTime>0;++j){
                    const auto before=c.feet;
                    c.Animate(1.f/60);c.RideLift(1.f/60);
                    check(glm::distance(c.feet,before)<.07f,"Lift position jumped");
                    check(!c.OnThreshold() || c.door>=.999f,"Car passed through a door");
                }
                check(c.liftTime==0,"Transfer stalled");
            };
            ride();check(c.AtLift() && c.CallLift(),"Missing flight deck");
            ride();check(c.upper && c.CallLift(),"Crew lift inaccessible");
            ride();check(!c.upper && c.CallTram(true),"Return to hangar unavailable");
            ride();check(c.AtParkingLift(),"Missed the hangar landing");
            for(int j=0;j<=120;++j){
                const float z=CargoDeck::front+j*.06f;
                c.feet={0,z};
                check(c.CanStand(c.feet) && std::abs(c.Floor(c.feet,-3.f)-CargoDeck::Passage(z))<.001f,
                      "Uneven floor between bay and cockpit");
            }
            Ship parent=s;parent.gravity=0;parent.cargoOpen=0;
            CargoVehicles::Vehicle moving;
            moving.grounded=true;moving.half={1.,.85,2.4};moving.axes=axes;
            moving.position=s.position+axes*V(0.,CargoDeck::floor,-52.);
            check(CargoVehicles::Secure(moving,parent,1),"Vehicle mount failed");
            moving.deck.motion.velocity=V(0,0,-35.);
            for(int i=0;i<60;++i){
                CargoVehicles::Advance(moving,parent,1./60.);
                check(moving.deck.Active() && moving.deck.position.z>=CargoDeck::rear+moving.half.z-.01,
                      "Vehicle escaped through the closed blast door");
            }
            // Deliberately turn faster than a loose long payload can follow.
            V base(0,CargoDeck::floor,-49.);
            Frame basis(1);
            VehiclePhysics::DeckMotion motion;
            VehiclePhysics::Condition condition;
            const V half(1,1,6);
            CargoGravity::Step(base,basis,motion,half,up,condition,parent,.01);
            parent.axes=axes*glm::mat3_cast(glm::angleAxis(.97,V(1,0,0)));
            check(CargoGravity::Step(base,basis,motion,half,up,condition,parent,.01) &&
                  base.y>=CargoDeck::floor-.001 && base.y+2<=CargoGravity::ceiling+.001 &&
                  base.z>=CargoDeck::rear+half.z-.001,"Payload escaped during a fast turn");
        }
        if(kind>=9){
            clearShaft({0,9.8,GrandDeck::origin},{0,GrandDeck::floor+1.66,GrandDeck::origin});
            // Include the camera sphere itself in the clearance envelope.
            constexpr double edge=.79-SurfaceCollision::cameraRadius;
            for(double side:{-edge,edge})for(double end:{-edge,edge})
                clearShaft({side,9.8,GrandDeck::origin+end},{side,GrandDeck::floor+1.66,GrandDeck::origin+end});
            ExplorerCabin c;
            c.walking=c.carrier=c.grand=c.upper=true;
            c.feet={-.47f,GrandDeck::origin+.68f};c.StandOn(c.upperDeck);
            for(bool descending:{false,true}){
                const auto start=c.Eye();
                check(c.SkyLift() && c.Eye()==start && !c.SkyLift() && !c.CallLift() && !c.Tram(),
                      "Sky elevator skipped or repeated boarding");
                for(int j=0;j<240 && c.SkyRide();++j){
                    const auto eye=c.Eye();
                    c.RideLift(1.f/60);
                    check(glm::distance(eye,c.Eye())<.05f && (c.Eye().y-eye.y)*(descending?-1.f:1.f)>=-.00001f,
                          "Sky elevator jumped or reversed");
                    check(!c.SkyRide() || c.GrandSalon()==descending,"Sky deck changed before arrival");
                }
                check(c.AtSkyLift() && c.GrandSalon()!=descending && std::abs(c.Eye().y-c.UpperFloor()-1.66f)<.001f,
                      "Sky elevator missed landing");
            }
            Ship shuttle=s;
            shuttle.carrier=0;shuttle.variant=Multiplayer::RangerHull;
            shuttle.owner=1;shuttle.grounded=1;
            shuttle.position+=axes*V(-9.,CargoDeck::floor+CargoFlight::gear,-31.);
            CargoFlight::Mount mount;
            check(CargoFlight::Latch(shuttle,s,mount,1),"Hangar rejected Ranger");
            CargoVehicles::Vehicle car;
            car.grounded=true;car.half={1.,.85,2.4};car.axes=axes;
            car.position=s.position+axes*V(8.,CargoDeck::floor,-39.);
            check(CargoVehicles::Secure(car,s,1),"Hangar rejected parked car");
            auto moved=s;moved.position+=V(100.,20.,30.);
            CargoVehicles::Follow(car,moved);
            check(glm::distance(car.position,moved.position+axes*V(8.,CargoDeck::floor,-39.))<.01,
                  "Vehicle detached in transit");
            // Walk each route from the lift in 5 cm steps. Endpoints can
            // be valid even when a chair, partition or tub seals the aisle.
            auto walk=[&](std::initializer_list<glm::vec2> route){
                glm::vec2 start(0);
                for(auto end:route){
                    int steps=1+int(glm::distance(start,end)*20.f);
                    for(int j=1;j<=steps;++j){
                        const auto p=glm::mix(start,end,float(j)/steps);
                        if(!GrandDeck::CanStand({p.x,p.y+GrandDeck::origin}))
                            throw std::runtime_error("Blocked salon route at "+std::to_string(p.x)+", "+std::to_string(p.y));
                    }
                    start=end;
                }
            };
            for(float x:{-2.86f,0.f,2.86f})walk({{0,5.57f},{x,5.57f}});
            walk({{0,-6.43f},{-5.89f,-6.43f}});
            // Approach along the stairs between the spa handrails.
            walk({{0,GrandDeck::spaZ},{GrandDeck::spaX,GrandDeck::spaZ}});
            for(int i=0;i<4;++i){
                auto p=GrandDeck::Stand(i);
                const float z=i<2?-2.43f:2.43f;
                walk({{-1.23f,0},{-1.23f,z},{p.x,z},{p.x,p.z-GrandDeck::origin}});
                check(GrandDeck::CanStand({p.x,p.z}),"Chair exit blocked");
                auto seat=GrandDeck::Seat(i);
                check(!GrandDeck::CanStand({seat.x,seat.z}),"Walked through office chair");
            }
            const float spaZ=GrandDeck::origin+GrandDeck::spaZ;
            for(int i=GrandDeck::officeSeats;i<GrandDeck::seatCount;++i){
                const auto seat=GrandDeck::Seat(i),exit=GrandDeck::Stand(i);
                check(GrandDeck::InSpa({seat.x,seat.z}) && !GrandDeck::CanStand({seat.x,seat.z}),"Spa bench collision");
                check(GrandDeck::CanStand({exit.x,exit.z}) && GrandDeck::SpaHeight({exit.x,exit.z})==0,"Blocked spa seat exit");
                check(glm::distance(seat,exit)<GrandDeck::chairReach,"Spa seat out of reach");
            }
            check(GrandDeck::CanStand({GrandDeck::spaX,spaZ}) &&
                  !GrandDeck::CanStand({GrandDeck::spaX+GrandDeck::tubHalf,spaZ}) &&
                  GrandDeck::CanStand({GrandDeck::tubEntry,spaZ}) &&
                  GrandDeck::SpaHeight({GrandDeck::tubEntry,spaZ})==4*GrandDeck::stepRise &&
                  GrandDeck::SpaHeight({GrandDeck::spaX,spaZ})==0,"Spa entry and rim collision");
            auto gate=[&](bool open){
                s.cargoOpen=open;
                V p=s.position+axes*V(4,1.,-53.),v=axes*V(0,0,160);
                return Sweep(s,s.position+axes*V(4,1.,-63.),p,v,axes*up,.0625);
            };
            check(gate(false) && !gate(true),"Cargo ramp collision does not follow gate");
            s.cargoOpen=0;
        }
        s.velocity={7800.,30.,200.};
        auto previous=s;previous.position-=s.velocity*.05;
        const auto hit=[&](V from,V end){
            const auto before=previous.position+axes*from;
            auto target=s.position+axes*end,velocity=s.velocity+axes*((end-from)/.05);
            check(Sweep(s,before,target,velocity,axes*up,.05,&previous),"Suit tunneled through the roof");
            V local=glm::transpose(axes)*(target-s.position);
            check(local.y>1.4 && local.y<25.,"Invalid roof support");
            check(glm::length(velocity-s.velocity)<glm::length(end-from)/.05+.001,"Hull contact added energy");
            return local;
        };
        // Test all six approaches to the pressure cabin. Start outside and
        // finish inside, so sliding along a sloped exterior is still valid.
        for(const V direction:{up,-up,V(1,0,0),V(-1,0,0),V(0,0,1),V(0,0,-1)}){
            const V from=direction*15.;
            auto end=s.position,v=s.velocity-axes*from/.05;
            check(Sweep(s,previous.position+axes*from,end,v,axes*up,.05,&previous),"Exterior sweep missed");
            check(glm::length(end-s.position)>.85,"Suit crossed the cabin shell");
            SurfaceCollision camera(from,-from,SurfaceCollision::Shape::Camera);
            Geometry(s).Collect(camera,s,Frame(1),{});
            check(glm::length(from+camera.Sweep(-from))>.5,"Camera passed through exterior");
        }
        const V top=hit({.32,25,.3},{.32,-5,.3});
        auto p=s.position+axes*(top+up);
        V speed=s.velocity+axes*up;
        check(!Sweep(s,previous.position+axes*top,p,speed,axes*up,.05,&previous),"Unable to lift away from roof");
        auto through=[&](){
            V position=s.position+axes*V(0,-.08,-3.9),velocity=s.velocity+axes*V(0,0,3);
            return Sweep(s,previous.position+axes*V(0,-.08,-6.2),position,velocity,axes*up,.05,&previous);
        };
        check(through(),"Closed airlock leaked");
        check(!OnBridge(s,{0,-.35,-6.}),"Boarded through a sealed door");
        s.open=1;s.hatch=1;
        check(!OnBridge(s,{0,-.35,-6.}),"Boarded without the ramp");
        s.rampEnabled=1;s.ramp=1;
        check(!through(),"Open airlock blocked");
        check(OnBridge(s,{0,-.35,-6.}) && !OnBridge(s,{0,3.,-6.}),"EVA boarding height is wrong");
        if(kind==7 || kind==8){
            Ship mate=s;
            mate.owner=1;
            mate.rampFoot=s.rampFoot=ExplorerCabin::deck;
            mate.variant=kind==7?Multiplayer::EnduranceHull:Multiplayer::RangerHull;
            mate.axes[0]*=-1;mate.axes[2]*=-1;
            mate.position+=axes*V(0,0,2.*ExplorerCabin::edge);
            check(Enclosed(s,{s,mate}),"Joined hallway missing");
            for(const V side:{V(1,0,0),V(-1,0,0),up}){
                const V centre(0,0,-8);
                auto end=s.position+axes*centre,v=s.velocity-axes*side*100.;
                check(Sweep(s,previous.position+axes*(centre+side*5.),end,v,axes*up,.05,&previous,nullptr,true),
                      "Suit passed through docked hallway");
                check(glm::dot(end-s.position-axes*centre,axes*side)>1.3,"Suit clipped into hallway");
            }
            mate.position+=axes[0]*2.;
            check(!Enclosed(s,{s,mate}),"Detached hallway still present");
        }
        if(kind==8){
            for(int m=0;m<12;m+=3)for(double sign:{-1.,1.})for(double offset:{-.66,.66}){
                const V radial(RingInterior::moduleAxis(m));
                const V eye=up*double(RingDrive::axisHeight)+radial*double(RingInterior::portRadius)+
                    glm::cross(radial,up)*offset;
                auto end=s.position+axes*eye,v=s.velocity-axes*up*(sign*140.);
                check(Sweep(s,previous.position+axes*(eye+up*(sign*7.)),end,v,axes*up,.05,&previous),
                      "Suit passed through observation glass");
                check(glm::dot(end-s.position-axes*eye,axes*up)*sign>5.3,"Suit crossed observation window");
            }
            s.rotor.Advance(.05f);
            for(int k=0;k<12;++k){
                const auto a=k*glm::two_pi<double>()/12.;
                const V r(std::cos(a),0,std::sin(a)),hub(0,RingDrive::axisHeight,0);
                auto end=s.position+axes*(hub+25.*r),v=s.velocity-axes*r*200.;
                check(Sweep(s,previous.position+axes*(hub+35.*r),end,v,axes*up,.05,&previous),
                      "Suit missed moving exterior");
                const auto local=glm::transpose(axes)*(end-s.position)-hub;
                check(glm::length(glm::dvec2(local.x,local.z))>27.2,"Suit entered rotating deck");
            }
        }
        check(!OnBridge(s,{1.,-.35,-6.}) && !OnBridge(s,{0,-.35,-10.8}),"Ramp release caused immediate reboarding");
    }
}
