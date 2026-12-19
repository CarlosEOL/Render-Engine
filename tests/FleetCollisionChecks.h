#pragma once
#include <glm/gtc/quaternion.hpp>
#include "FleetCollision.h"
#include "HullWalk.h"
#include "CargoVehicles.h"
#include "CargoFlight.h"
#include "CabinProps.h"
#include <stdexcept>

inline void CheckFleetCollision(){
    using namespace FleetCollision;
    const V up(0,1,0);
    {
        using C=ExplorerCabin;
        Ship a{},b{};
        a.owner=2;a.open=a.rampEnabled=1;a.hatch=a.ramp=1;
        b=a;b.owner=1;
        const V toe(0,a.rampFoot+.88,C::edge);
        GroundBoarding miss;
        miss.Consider(a,toe-V(0,0,.05),{},false);
        miss.Consider(a,toe+V(C::rampHalfWidth+.01,0,.05),{},false);
        miss.Consider(b,toe+V(0,1.5,0),{},false);
        if(miss.ship)throw std::runtime_error("Boarded without touching a ramp");
        for(bool reverse:{false,true}){
            GroundBoarding crossing;
            for(bool first:{reverse,!reverse})
                crossing.Consider(first?a:b,toe,V(0,0,first?1:-1),false);
            if(crossing.ship!=&a)throw std::runtime_error("Opposing ramps depend on ship order");
            GroundBoarding levels;
            b.carrier=b.cargoOpen=1;
            const V gate(0,CargoDeck::ground+.88,CargoDeck::rear-CargoDeck::rampLength);
            for(bool first:{reverse,!reverse})
                levels.Consider(first?a:b,first?toe+V(0,.31,0):gate,{},false);
            if(levels.ship!=&b)throw std::runtime_error("Higher ramp stole cargo gate contact");
        }
        C c;c.walking=true;c.ramp=1;c.feet={0,C::edge-.15f};
        if(c.LeftGroundRamp() || c.SurfaceView()!=1)throw std::runtime_error("Lost ramp support at toe");
        c.feet.y=C::edge-.45f;
        if(!c.LeftGroundRamp())throw std::runtime_error("Old ship retained walker beyond ramp");
        for(bool carrier:{false,true}){
            c.carrier=c.loading=carrier;
            const float start=carrier?CargoDeck::rear-CargoDeck::rampLength:C::edge;
            const float end=carrier?CargoDeck::rear:C::sill;
            float previous=1;
            for(int step=0;step<=100;++step){
                c.feet.y=glm::mix(start,end,step*.01f);
                const float view=c.SurfaceView();
                if(c.LeftGroundRamp() || view>previous || previous-view>.016f)
                    throw std::runtime_error("Discontinuous ground/ramp view");
                previous=view;
            }
            if(previous!=0)throw std::runtime_error("Surface view persisted in ship");
        }
    }
    const Frame axes=glm::mat3_cast(glm::angleAxis(.54,glm::normalize(V(.2,1,.5))));
    for(int kind=0;kind<11;++kind){
        const auto check=[&](bool ok,const char* message){
            if(!ok)throw std::runtime_error(std::string(message)+" (hull "+std::to_string(kind)+")");
        };
        Ship s;
        s.body=0;s.owner=0;s.system=1;s.position={1200.,6371600.,33000.};s.axes=axes;
        s.fighter=kind==5;s.carrier=kind==6;s.variant=kind<=4?kind:kind==7?Multiplayer::RangerHull:kind==8?Multiplayer::EnduranceHull:0;
        if(kind>=9){s.variant=kind-2;s.carrier=1;}
        check(!s.gravity && s.rotor.off && !s.rotor.rate,"Spawned with artificial gravity");
        if(kind==8)s.rotor={0,65535,0};
        if(kind==0 || kind==6 || kind==8){
            // Reach a roof, a side and a rotating exterior from outside
            // through the same capsule sweep used during free flight.
            Ship ship=s;
            ship.position={0,6771000,0};ship.velocity={7600,0,0};ship.gearUp=1;
            const bool rotor=kind==8;
            const V vertical=kind==0?up:V(1,0,0);
            const V start=rotor?V(RingDrive::radius+1.5,RingDrive::axisHeight,0):kind==6?V(24.2,4.,-22.):V(.32,3.32,.3);
            SurfaceCollision approach(start,-vertical*.64,SurfaceCollision::Shape::Flying,{},0,vertical);
            Geometry(ship).Collect(approach,ship,Frame(1),{});
            const V foot=start+approach.Sweep(-vertical*.64);
            ExplorerDrop drop;
            drop.body=ship.body;drop.mu=3.986e14;drop.radius=6371000;drop.density=1.225;
            if(kind==0){
                auto target=ship;
                target.angularVelocity={0,1,0};
                drop.position=target.position+V(0,0,10);
                drop.velocity=target.velocity;
                const auto burn=HullWalk::MatchVelocity(drop,{target},ship.system,.25);
                check(burn==V(.25,0,0),"Velocity matching ignored spin or exceeded thrust");
                drop.velocity.x+=9.96;
                drop.velocity+=HullWalk::MatchVelocity(drop,{target},ship.system,.25);
                check(drop.velocity==target.velocity+V(10,0,0),"Velocity match overshot the hull");
                drop.velocity={};
                check(HullWalk::MatchVelocity(drop,{target},ship.system+1,1)==V(0),"Matched another system");
                drop.position.z+=151;
                check(HullWalk::MatchVelocity(drop,{target},ship.system,1)==V(0),"Matched a distant ship");
            }
            const V local=axes*foot;
            drop.position=ship.position+local;
            const V speed=HullWalk::Velocity(ship,rotor,local);
            drop.velocity=speed;
            glm::vec3 front(axes[2]),normal(axes*vertical);
            auto attach=[&](bool pack){
                return HullWalk::Attach(drop,ship,4,ship.system,pack,Frame(1),front,normal,AstronautMesh::Style::Man);
            };
            check(!attach(true),"Boots locked with flight pack enabled");
            const auto orbit=ship.position;
            const auto cruise=ship.velocity;
            ship.velocity={};
            drop.velocity=HullWalk::Velocity(ship,rotor,local);
            drop.density=0;
            check(!attach(false),"Vacuum enabled magnetic boots in strong gravity");
            ship.position.y=drop.radius+2.25;
            drop.position=ship.position+local;
            ship.grounded=true;
            drop.density=1.225;
            check(!attach(false),"Boots locked on a parked Earth ship");
            const double earthMu=drop.mu;
            drop.mu=earthMu*.3;
            check(!drop.FreeFlight() && !attach(true) && attach(false),"Weak gravity inside air did not permit hull contact");
            drop.boots.Release();
            drop.mu=earthMu;
            ship.grounded=false;
            ship.position=orbit;
            ship.velocity=cruise;
            drop.position=ship.position+local;
            drop.velocity=speed+axes*vertical*1.5;
            check(!attach(false),"Boots stopped push-off");
            // Switch off the pack while looking straight into a moving
            // hull, with the torso against it and both feet pointing away.
            if(!rotor){
                auto tilted=drop;
                tilted.boots.seekHull=true;
                glm::vec3 gaze(-normal),suitUp(front);
                const auto lock=[&](bool pack){
                    return HullWalk::Attach(tilted,ship,4,ship.system,pack,Frame(1),gaze,suitUp,AstronautMesh::Style::Man);
                };
                tilted.velocity=speed;
                tilted.position+=axes*vertical;
                check(!lock(false),"Boots pulled the suit through empty space");
                tilted.position=drop.position-axes*vertical*.53;
                check(!lock(true),"Pack-on suit attached sideways");
                tilted.velocity+=axes*vertical*1.5;
                check(!lock(false),"Hull alignment cancelled an outward impulse");
                tilted.velocity=speed;
                check(lock(false),"Switching off the pack did not align a sideways suit");
                for(int i=0;i<30;++i){
                    tilted.boots.Animate(1.f/60);
                    const auto old=tilted.position;
                    check(HullWalk::Step(tilted,ship,4,ship.system,false,Frame(1),gaze,suitUp,{},false,true,
                                         1.f/60,{ship},1) && tilted.boots.Locked(),"Boots lost sideways support");
                    check(glm::distance(tilted.position,old)<.1 && std::abs(glm::dot(gaze,suitUp))<.001f,
                          "Boot alignment snapped or distorted the view");
                }
                check(glm::dot(suitUp,normal)>.95f && glm::distance(tilted.position,drop.position)<.12,
                      "Boots did not settle on the exterior");
            }
            drop.velocity=speed;
            check(attach(false) && drop.boots.rotor==rotor,"No hull contact");
            auto step=[&](glm::vec2 input,unsigned generation,bool pack){
                drop.boots.Animate(1.f/60);
                return HullWalk::Step(drop,ship,generation,ship.system,pack,Frame(1),front,normal,input,
                                      false,true,1.f/60,{ship},1);
            };
            if(kind==0){
                // The ship updates first. Loss of orbital support should release
                // the suit before a stale contact can change its momentum.
                ship.velocity={};
                const auto before=drop.position;
                check(!step({0,1},4,false) && !drop.boots.Locked() && drop.position==before &&
                      drop.velocity==speed,"Magnetic boots stayed locked in strong gravity");
                ship.velocity=cruise;
                check(attach(false),"Boots failed to rearm in orbit");
            }
            bool stride=false;
            for(int i=0;i<72;++i){
                ship.position+=ship.velocity/60.;
                ship.rotor.Advance(1.f/60);
                check(step({0,i<20?0.f:1.f},4,false) && drop.boots.Locked(),"Suit slipped off hull");
                if(i==5){
                    const auto& boots=drop.boots;
                    check(boots.Weight()>.45f && boots.Weight()<.55f,"Magnetic contact pose snapped");
                    for(const auto& joint:boots.Pose(boots.view,0))
                        check(std::abs(glm::determinant(glm::mat3(joint))-1)<.001f,"Distorted magnetic boot stride");
                }
                const auto offset=drop.position-ship.position;
                check(glm::distance(offset,HullWalk::Support(ship,rotor)*drop.boots.pelvis)<1.e-5,
                      "Suit did not follow moving surface");
                stride|=drop.boots.suit.Footfall()>=0;
            }
            check(stride && drop.boots.pelvis.z>foot.z+.7,"No stride on hull");
            const auto kept=drop.velocity;
            check(!step({},rotor?5:4,!rotor) && !drop.boots.Locked() && drop.velocity==kept,
                  "Pack release or ship replacement lost momentum");
            drop.boots.Animate(.21f);
            check(drop.boots.Weight()==0,"Release left boots in the walking pose");
        }
        // Probe just below each deployed sole. The same sweep must be
        // unobstructed once the leg or cargo skid has folded away.
        const auto landingPad=[&](double x,double z){
            const V from(x,-ExplorerCabin::belly-.65,z),motion=up*.62;
            for(int raised:{0,1}){
                SurfaceCollision probe(from,motion,SurfaceCollision::Shape::Camera);
                Geometry(s).CollectGear(probe,s,Frame(1),{},float(raised));
                check((glm::distance(probe.Sweep(motion),motion)>.05)==!raised,"Incorrect landing gear contact");
            }
        };
        for(float t:{.2f,.5f,.8f}){
            const auto foot=ShipLandingGear::Transform(ShipLandingGear::FrontFoot,t,true,s.variant,s.fighter,s.carrier);
            const V from=V(foot[3])+V(1.99,-ExplorerCabin::belly-.65,ShipLandingGear::frontZ);
            const auto motion=up*.62;
            SurfaceCollision probe(from,motion,SurfaceCollision::Shape::Camera);
            Geometry(s).CollectGear(probe,s,Frame(1),{},t);
            check(glm::distance(probe.Sweep(motion),motion)>.05,"Moving foot collision missed visible pad");
        }
        for(double side:{-1.,1.}){
            landingPad(1.99*side,ShipLandingGear::frontZ);
            if(s.carrier)for(double z:{-18.,-36.,-53.})landingPad(22.22*side,z);
            else landingPad((2.95+(Multiplayer::LuxuryTier(s.variant)?LuxuryMesh::engineOffset:0.f))*side,
                            ShipLandingGear::rearZ);
        }
        const auto clearShaft=[&](V from,V to){
            SurfaceCollision probe(from,to-from,SurfaceCollision::Shape::Camera);
            Geometry(s).Collect(probe,s,Frame(1),{});
            check(glm::distance(from+probe.Sweep(to-from),to)<.01,"Obstruction in elevator shaft");
        };
        if(s.variant==Multiplayer::EnduranceHull){
            constexpr double axis=RingDrive::axisHeight;
            // Walk the full circumference in both directions, including
            // the signed arc wrap and the galley opposite the transfer.
            for(float sign:{-1.f,1.f}){
                RingDeck ring;
                ring.aboard=true;
                bool galley=false;
                for(int i=0;i<2048;++i){
                    const float step=sign*RingDeck::circumference/2048;
                    check(ring.Move({0,step}).y==step,"Crew fixtures blocked the central aisle");
                    galley|=ring.AtGalley();
                }
                check(galley && ring.AtTransfer(),"No route from galley to lift");
            }
            for(int m=0;m<12;++m)RingDeck::Furnish(m,[&](RingDeck::Bay f){
                RingDeck rider;
                rider.arc=RingDeck::Along(f.arc,0);
                for(int k=0;k<36;++k)rider.Move({f.lane*.026f,0});
                check(std::abs(rider.lane-f.lane)>=f.width+.47f,"Suit passed through ring furniture");
            });
            {
                ExplorerCabin c;
                c.endurance=c.ring.aboard=true;
                c.ring.arc=13;
                VehiclePhysics::State item;
                item.fixed=false;item.half={.63,.43,.46};
                auto& d=item.deck;
                const auto place=[&](float arc){
                    d.axes=Frame(RingDeck::Basis(arc/RingDrive::radius));
                    d.position=V(0,axis,0)-d.axes[1]*CabinProps::RestRadius(Frame(1),item.half);
                    return CabinProps::Fits(c,d.position,d.axes,item.half);
                };
                check(place(11.f),"Clear patch rejected on the ring");
                auto moving=s;
                for(int j=0;j<120;++j){
                    moving.rotor.Advance(.1f);
                    CabinProps::Advance(item,moving,.1);
                    const Frame basis=Frame(moving.axes)*Frame(moving.rotor.Rotation());
                    check(glm::distance(item.position-moving.position,basis*d.position)<.0001 &&
                          glm::distance(item.axes[1],basis*d.axes[1])<.0001,"Rotor prop drifted");
                }
                c.ring.arc=3.4f;
                check(!place(.8f),"Cargo blocked the ring lift");
                c.ring.arc=RingDeck::BayArc(1)+2.2f;
                c.ring.lane=.22f;
                place(RingDeck::BayArc(1));d.position.y+=1.5;
                check(!CabinProps::Fits(c,d.position,d.axes,item.half),"Cargo overlapped the galley");
            }
            {
                ExplorerCabin c;
                c.walking=c.chairs=true;
                c.feet={0,RingDeck::padZ};c.StandOn(c.deck);
                check(c.CallRingLift(),"Could not board moving sled");
                bool air=false,walk=false;
                for(int frame=0;c.RingRide() && frame<1430;++frame){
                    const float time=c.RingTime();
                    if(frame==540 || frame==850)c.suit.Jump();
                    c.ring.drive.Advance(1.f/60);
                    const bool move=time>RingDeck::coupled+1 && time<RingDeck::coupled+3;
                    c.RideLift(1.f/60,move?glm::vec2(0,1):glm::vec2(0));
                    air|=c.suit.Airborne();
                    walk|=std::abs(c.ring.offset.y)>.2f;
                    if(!c.RingRide())break;
                    const auto sig=c.LiftSignal();
                    const auto car=RingDeck::CarTransform(sig.y*RingDeck::duration,c.deck,(sig.x-c.ringCar)*RingDrive::turn);
                    const auto local=glm::vec3(glm::inverse(car)*glm::vec4(c.Pelvis(),1));
                    check(std::abs(local.z-c.ring.offset.y)<.001f && std::abs(local.y+RingDeck::hip-c.suit.Height())<.001f,
                          "Walking or jumping displaced the car");
                }
                check(air && walk && c.ring.aboard && std::abs(c.ring.arc)>.2f,"Sled lost rider offset");
            }
            for(bool walkOff:{false,true}){
                ExplorerCabin rider;
                rider.walking=rider.ring.aboard=true;
                rider.ring.drive=s.rotor;
                rider.StandOn(0);
                for(int i=0;i<60;++i)
                    rider.suit.Advance(1.f/60,{0,1},{0,1},true,9.81f,0,[](glm::vec2){return 0.f;});
                rider.ring.arc=-1.5f;
                check(rider.suit.Velocity().y>3.f && rider.CallRingLift(),"Sprint into ring lift");
                for(int i=0;i<1450 && rider.RingRide();++i)
                    rider.RideLift(1.f/60,walkOff?glm::vec2(0,1):glm::vec2(0));
                check(!rider.RingRide() && rider.ring.aboard==walkOff &&
                      (walkOff || rider.Inside()),"Ring lift confused braking with walking off");
            }
            clearShaft({0,.55,0},{0,axis,0});
            clearShaft({0,axis,0},{RingDrive::radius-2,axis,0});
            for(double side:{-.45,.45})for(double end:{-.55,.55}){
                clearShaft({side,.55,end},{side,axis,end});
                clearShaft({0,axis+side,end},{RingDrive::radius-2,axis+side,end});
            }
            for(bool stopped:{false,true}){
                ExplorerCabin c;
                c.walking=true;c.feet={.27f,RingDeck::padZ-.5f};c.StandOn(c.deck);
                auto& ring=c.ring;
                ring.drive.phase=62000;
                if(!stopped){ring.drive.rate=65535;ring.drive.off=0;}
                for(bool returning:{false,true}){
                    if(returning){ring.arc=-1.48f;ring.lane=.89f;}
                    const auto start=c.Eye();
                    check(c.CallRingLift() && !c.CallRingLift() && c.Eye()==start && ring.aboard==returning,
                          "Ring transfer skipped boarding");
                    check(std::abs(c.LiftSignal().x-c.ringCar)<=.5f,"Ring lift not reserved while boarding");
                    for(int j=0;j<1450 && c.RingRide();++j){
                        const auto eye=c.Eye(),upBefore=ring.Frame()[1];
                        ring.drive.Advance(1.f/60);
                        c.RideLift(1.f/60);
                        const float maxStep=RingDrive::radius*RingDrive::FullSpeed()/60.f+.05f;
                        check(glm::distance(eye,c.Eye())<maxStep && glm::dot(upBefore,ring.Frame()[1])>.998f,
                              "Ring elevator jumped or flipped");
                        if(ring.riding){
                            const auto signal=c.LiftSignal();
                            const auto track=RingDeck::CarTransform(signal.y*RingDeck::duration,c.deck,(signal.x-c.ringCar)*RingDrive::turn);
                            check(glm::distance(glm::vec3(track[1]),ring.Frame()[1])<.0001f &&
                                  glm::distance(glm::vec3(track[3]),ring.car)<.0001f,"Remote elevator lost alignment");
                        }
                    }
                    check(c.liftTime==0 && !ring.riding && ring.aboard!=returning &&
                          (returning?c.Inside() && c.RingLift():RingDrive::InRing(c.Pelvis())),
                          "Ring elevator missed landing");
                    if(!returning && !stopped){
                        for(int i=0;i<60;++i)c.suit.Advance(1.f/60,{},glm::vec2(0,1),false,
                            ring.drive.Gravity(c.suit.Height()),0,[](glm::vec2){return 0.f;});
                        check(!c.suit.Airborne() && std::abs(c.suit.Boot(0).height)<.002f &&
                              std::abs(c.suit.Boot(1).height)<.002f,"Boots still resting on ring sled");
                    }
                }
            }
        }
        if(s.carrier){
            for(bool sky:{false,true}){
                if(sky && kind<9)continue;
                ExplorerCabin rider;
                rider.carrier=rider.walking=true;
                rider.upper=sky;rider.grand=kind>=9;
                const float z=sky?GrandDeck::origin:-2.5f;
                rider.feet={0,z};rider.StandOn(sky?rider.upperDeck:rider.deck);
                auto call=[&](){return sky?rider.SkyLift():rider.CallLift();};
                check(call(),"Failed to board for early exit");
                rider.suit.Jump();
                for(int i=0;i<39 && rider.liftTime>0;++i)rider.RideLift(1.f/60,{0,1});
                check(rider.liftTime==0 && !rider.sky && rider.upper==sky && rider.feet.y>z+.11f &&
                      rider.suit.Airborne() && rider.suit.Velocity().y>.45f,
                      "Could not hop off at departure");
                rider.feet={0,z};rider.StandOn(sky?rider.upperDeck:rider.deck);
                check(call(),"Lift could not be recalled");
                bool jumped=false;
                for(int i=0;i<360 && rider.liftTime>0;++i){
                    if(i==115)rider.suit.Jump();
                    rider.RideLift(1.f/60,i>80?glm::vec2(0,1):glm::vec2(0));
                    if(rider.liftTime>0){
                        check(std::abs(rider.feet.y-z)<(sky?.30f:.48f),"Walked through shaft");
                        jumped|=rider.suit.Airborne() && rider.Pelvis().y>rider.LiftFloor()+.98f;
                    }
                }
                check(jumped && rider.upper && rider.sky==sky && rider.feet.y>z+.25f,"Lift missed moving dismount");
            }
            ExplorerCabin c;
            c.walking=c.carrier=true;
            c.feet={0,CargoDeck::landing};
            c.StandOn(CargoDeck::Passage(c.feet.y));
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
            ride();
            for(int i=0;i<60;++i)c.Walk(1.f/60,{},glm::vec2(0,1),false,9.81f,[](glm::vec2){return -3.f;});
            check(!c.suit.Airborne() && std::abs(c.suit.Boot(0).height-c.deck)<.002f &&
                  std::abs(c.suit.Boot(1).height-c.deck)<.002f,"Boots still resting on tram");
            check(c.AtLift() && c.CallLift(),"Missing flight deck");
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
            c.feet={-.28f,GrandDeck::origin+.68f};c.StandOn(c.upperDeck);
            check(!c.CanStand({-.47f,GrandDeck::origin+.68f}) && c.CanStand(c.feet),
                  "Sky lift guide rail did not protect helmet clearance");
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
        check(!ThroughHatch(s,{0,-.08,-4.71}),"Sealed pressure door allowed boarding");
        if(ShipDocking::Bottom(s)){
            for(float t:{0.f,.1f,.25f,1.f}){
                const V start(0,.01,ShipDocking::floorZ),move(0,-4.9,0);
                SurfaceCollision well(start,move,SurfaceCollision::Shape::Camera);
                Geometry(s).Collect(well,s,Frame(1),{},true,true,t);
                check((glm::distance(well.Sweep(move),move)<.001)==(t>=.25f),"Lift well and door state disagree");
            }
        }
        check(!OnBridge(s,{0,-.35,-6.}),"Boarded through a sealed door");
        s.open=1;s.hatch=1;
        check(!OnBridge(s,{0,-.35,-6.}),"Boarded without the ramp");
        check(ThroughHatch(s,{0,-.08,-4.71}) && !ThroughHatch(s,{.75,-.08,-4.71}) &&
              !ThroughHatch(s,{0,.35,-4.71}),"Open airlock must admit EVA only inside the frame");
        if(kind==0){
            V approach(.59,.24,-6.12),speed=axes*V(0,0,1.5);
            check(CrewApproach(s,approach),"Jamb could capture boots during boarding");
            for(int i=0;i<80 && approach.z<ExplorerCabin::sill;++i){
                auto travel=speed/60.;
                GuideCrew(s,axes,axes*approach,axes[0],travel,speed);
                check(glm::length(travel)<.025001,"Airlock guide exceeded available travel");
                approach+=glm::transpose(axes)*travel;
            }
            check(ThroughHatch(s,approach) && std::abs(approach.x)<.01,"Rolled suit missed hatch clearance");
            V back=axes*V(0,0,-.02);
            const V original=back;
            GuideCrew(s,axes,axes*V(.59,.24,-5.2),axes[0],back,speed);
            check(back==original,"Airlock dragged departing EVA suit");
        }
        s.rampEnabled=1;s.ramp=1;
        check(!through(),"Open airlock blocked");
        check(OnBridge(s,{0,-.35,-6.}) && !OnBridge(s,{0,3.,-6.}),"EVA boarding height is wrong");
        if(kind==7 || kind==8 || s.carrier){
            Ship mate=s;
            mate.owner=1;mate.carrier=0;
            s.cargoOpen=s.carrier;
            mate.variant=kind==7?Multiplayer::EnduranceHull:Multiplayer::RangerHull;
            for(auto* port:{&s,&mate}){
                if(ShipDocking::Bottom(*port)){
                    port->open=port->rampEnabled=0;
                    port->hatch=port->ramp=0;
                }
                ShipDocking::SetPort(*port,true);
            }
            ShipDocking link;
            link.Begin(mate,s,1);
            Frame facing;
            link.Pose(s,link.duration,mate.position,facing);
            mate.axes=glm::mat3(facing);
            mate.rampFoot=s.rampFoot=link.bridge;
            check(Enclosed(s,{s,mate}),"Joined hallway missing");
            const V normal=ShipDocking::Socket(s)[1];
            const V centre=ShipDocking::Bottom(s)?
                V(0,(ShipDocking::floorLip+ShipDocking::floorTip)*.5,ShipDocking::floorZ):
                V(ExplorerCabin::HallTransform(s.carrier!=0,s.rampFoot)*glm::vec4(0,0,-8,1));
            for(const V side:{V(1,0,0),V(-1,0,0),normal}){
                auto end=s.position+axes*centre,v=s.velocity-axes*side*100.;
                check(Sweep(s,previous.position+axes*(centre+side*5.),end,v,axes*normal,.05,&previous,nullptr,true),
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
                auto end=s.position+axes*(hub+double(RingDrive::moduleRadius)*r);
                auto v=s.velocity-axes*r*((RingDrive::envelope-RingDrive::moduleRadius)/.05);
                check(Sweep(s,previous.position+axes*(hub+double(RingDrive::envelope)*r),end,v,axes*up,.05,&previous),
                      "Suit missed moving exterior");
                const auto local=glm::transpose(axes)*(end-s.position)-hub;
                check(glm::length(glm::dvec2(local.x,local.z))>RingDrive::radius+.2,"Suit entered rotating deck");
            }
        }
        check(!OnBridge(s,{1.,-.35,-6.}) && !OnBridge(s,{0,-.35,-10.8}),"Ramp release caused immediate reboarding");
    }
}
