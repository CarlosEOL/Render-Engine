#pragma once
#include "Astronomy.h"
#include "BodyPhysics.h"
#include "KeplerCoast.h"
#include "WormholePassage.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

// One local, non-rotating two-body approximation in SI units. The renderer
// carries this frame with its parent. Flight time is independent of ephemeris time.
struct ExplorerFlight {
    enum class Assist { Manual, Orbit, Escape, Landing };
    static constexpr double dryKg=22000, capacityKg=16000;
    static constexpr double thrustN=2800000, exhaustMps=100000;
    // Only the helm supplies translation. Both hulls may supply torque.
    struct Load {
        double fixedKg=dryKg, driveN=thrustN, steeringAuthority=1.;
        glm::dvec3 centre{}; // Helm-local arm to the combined centre of mass.
        glm::dmat3 inertia{1.};
        struct Jets {double arm=0,force=0;} helm,mate;
        double mateFuel=0;
    } load;
    static constexpr double clearance=2.25,terrainBand=30000.,atmosphereTop=240000.;
    // A pressure hull meets the water at the keel. Keep the deck and
    // seabed in the planet's rotating frame, independent of wave crests.
    static constexpr bool Submerged(double r,double surface,double depth){
        return depth>.4 && r<surface+clearance-.02;
    }
    struct Water {
        double surface=0,depth=0;
        bool Wet(double r)const{return Submerged(r,surface,depth);}
        double Floor()const{return depth>.4?surface-depth:surface;}
    };
    int body=-1;
    unsigned stationParent=~0u,stationPort=0;
    double radius=0,mu=0,density=0,fuel=capacityKg;
    double impactSpeed=0; // Largest change of velocity from a surface impulse in this step, m/s.
    glm::dvec3 impactDelta{}; // Same contact, excluding thrust, atmospheric drag and gravity.
    glm::dvec3 position{},velocity{},orbitNormal{},angularVelocity{};
    WormholePassage passage{};
    Assist assist=Assist::Manual;
    float throttle=0;
    glm::dvec3 thrustDirection{}; // Actual burn in the planet frame, excluding gravity and drag.
    bool grounded=false;
    bool gearUp=false,manualGear=false;
    bool stabilizing=false,boost=false,braking=false,inertial=false;
    double speedLimit=1100;
    double manualPower=1; // Local pilot input, independent of the velocity target.
    glm::dvec3 requestedVelocity{};
    glm::dvec2 steering{};
    double rollRate=0;
    bool launching=false,landingMode=false,immersed=false;

    bool Active()const{return body>=0;}
    bool ToggleGear(){
        if(grounded)return false;
        gearUp=!gearUp;
        manualGear=true;
        return true;
    }
    double Altitude()const{return glm::length(position)-radius;}
    // The hull and a floating suit share the uniform part of gravity.
    // Evaluate the small difference in double precision at the suit itself.
    struct Field {
        glm::dvec3 radial{};
        double gm=0;
        glm::dvec3 At(glm::dvec3 offset={})const{
            const auto r=radial+offset;
            const double r2=glm::dot(r,r);
            if(!(gm>0 && r2>1.))return {};
            return -r*(gm/(r2*std::sqrt(r2)));
        }
    };
    glm::dvec3 CabinAcceleration(const Field& field,glm::dvec3 offset,
                                 glm::dvec3 relativeSpeed,glm::dvec3 spin)const{
        if(grounded)return field.At(offset);
        const double mass=load.fixedKg+fuel;
        const double rho=AmbientDensity(glm::length(position));
        auto result=immersed?field.At(offset):field.At(offset)-field.At();
        if(immersed)result+=velocity*(waterDrag*Speed());
        else if(rho>0)result+=velocity*(.5*rho*3.*Speed()/mass);
        if(throttle>0)result-=thrustDirection*(throttle*load.driveN/mass);
        // Centrifugal and Coriolis terms use speed relative to the deck.
        return result-glm::cross(spin,glm::cross(spin,offset)+2.*relativeSpeed);
    }
    glm::dvec3 CabinAcceleration()const{
        return CabinAcceleration({position,mu},{},{},{});
    }
    bool AboveAtmosphere()const{return density<=0 || Altitude()>=atmosphereTop;}
    // In this region there is no need for the pack's automatic descent brake.
    static bool SpaceRegion(double altitude,double radius,double mu,double density){
        return (density<=0 || altitude>=atmosphereTop) &&
               (radius<=0 || mu<=0 || altitude>=terrainBand);
    }
    static double AtmosphereRadius(double earthRadii){
        return earthRadii*Astronomy::earthRadiusAu*Astronomy::metresPerAu+atmosphereTop;
    }
    static double DensityFraction(double altitude){
        return altitude<atmosphereTop ? std::exp(-std::max(0.,altitude)/8500.) : 0.;
    }
    // The external sampler and drag integrator share the reference ellipsoid.
    double AmbientDensity(double distance)const{
        return density>0?density*DensityFraction(distance-radius):0.;
    }
    void CutThrust(){throttle=0;thrustDirection={};}
    double Speed()const{return glm::length(velocity);}
    double EscapeSpeed()const{return mu>0?std::sqrt(2*mu/glm::length(position)):0.;}
    // Aim above the drag and terrain bands so insertion ends in free coast.
    double OrbitHeight()const{return std::max(radius*.03,density>0?atmosphereTop+60000.:terrainBand+10000.);}
    bool Escaping()const{return mu>0 && Speed()>=EscapeSpeed() && glm::dot(velocity,position)>0;}
    KeplerCoast::Elements Orbit()const{return KeplerCoast::Measure(position,velocity,mu,radius);}
    bool CanWarp(glm::dvec3 thrust)const{
        return Active() && mu>0 && !grounded && assist==Assist::Manual && !stabilizing &&
               glm::dot(thrust,thrust)==0 && Altitude()>terrainBand;
    }

    double AvailableAcceleration(double dt)const{
        if(!(dt>0 && fuel>0))return 0.;
        return std::min(load.driveN*(boost?2.25:1.),fuel*exhaustMps/dt)/(load.fixedKg+fuel);
    }
    struct Impulse {glm::dvec3 first{},second{};};
    Impulse Burn(glm::dvec3 drive,double dt){
        const double acceleration=glm::length(drive),limit=AvailableAcceleration(dt);
        if(!(acceleration>0 && limit>0)){CutThrust();return {};}
        const double mass=load.fixedKg+fuel;
        const double force=std::min(acceleration,limit)*mass;
        thrustDirection=drive/acceleration;
        throttle=float(std::min(1.,force/load.driveN));
        const double burned=std::min(fuel,force*dt/exhaustMps);
        fuel-=burned;
        // Tsiolkovsky's rocket equation, split at the midpoint of a finite
        // burn. log1p retains precision on the last fraction of propellant.
        auto impulse=[&](double startMass){
            return thrustDirection*(-exhaustMps*std::log1p(-.5*burned/startMass));
        };
        return {impulse(mass),impulse(mass-.5*burned)};
    }

    BodyPhysics::Body RigidBody()const{
        auto result=BodyPhysics::Ship(position,velocity,load.fixedKg+fuel);
        result.angularVelocity=angularVelocity;
        return result;
    }
    void ApplyContact(const BodyPhysics::Body& result){
        position=result.position;
        velocity=result.velocity;
        // Flight control damps impact rotation and limits camera slew.
        angularVelocity=result.angularVelocity/std::max(1.,glm::length(result.angularVelocity)/1.5);
    }
    void RotateFromContact(double dt,glm::dvec3& front,glm::dvec3& up){
        const double rate=glm::length(angularVelocity);
        if(grounded || rate<1e-5){angularVelocity={};return;}
        const auto axis=angularVelocity/rate;
        const double damping=std::exp(-3.*dt),angle=rate*(1.-damping)/3.;
        auto rotate=[&](glm::dvec3 v){
            return v*std::cos(angle)+glm::cross(axis,v)*std::sin(angle)
                 +axis*glm::dot(axis,v)*(1.-std::cos(angle));
        };
        front=rotate(front);
        up=rotate(up);
        angularVelocity*=damping;
    }

    bool RotateDeck(double dt,glm::dmat3& axes){
        if(glm::dot(angularVelocity,angularVelocity)==0)return false;
        RotateFromContact(dt,axes[2],axes[1]);
        axes[2]=glm::normalize(axes[2]);
        axes[0]=glm::normalize(glm::cross(axes[1],axes[2]));
        axes[1]=glm::cross(axes[2],axes[0]);
        return true;
    }

    bool OrbitalFlight()const{
        return !grounded && mu>0 && radius>0 && Altitude()>=(density>0?100000.:terrainBand);
    }
    void ResumeOrbit(glm::dvec3 nose){
        // An unpowered bound orbit with a safe periapsis needs no correction.
        // Do not turn a deliberate escape into an insertion burn either.
        stabilizing=braking=boost=launching=false;
        requestedVelocity={};
        const auto path=Orbit();
        if(path.period>0 && path.periapsis<(density>0?atmosphereTop:terrainBand))
            Toggle(Assist::Orbit,nose);
    }
    void ToggleInertial(glm::dvec3 nose={}){
        inertial=!inertial;
        landingMode=false;
        assist=Assist::Manual;
        stabilizing=!inertial && !grounded;
        boost=braking=launching=false;
        requestedVelocity={};
        if(!inertial && OrbitalFlight())ResumeOrbit(nose);
    }

    bool Spawn(int parent,double earthRadii,double earthMasses,double pressureBars,
               glm::dvec3 offset,double surface){
        if(Active() || parent<0 || !(earthRadii>0 && earthMasses>0 && glm::length(offset)>0))return false;
        *this=ExplorerFlight{};
        body=parent;
        radius=earthRadii*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        mu=earthMasses*Astronomy::solarGravityAu*std::pow(Astronomy::metresPerAu,3)/332946.0487;
        density=1.225*std::max(pressureBars,0.);
        grounded=glm::length(offset)<=surface+clearance;
        gearUp=!grounded;
        position=grounded?glm::normalize(offset)*(surface+clearance):offset;
        return true;
    }

    void Toggle(Assist mode,glm::dvec3 nose){
        assist=assist==mode?Assist::Manual:mode;
        landingMode=false;
        stabilizing=boost=braking=launching=false;
        if(assist!=Assist::Orbit)return;
        auto up=glm::normalize(position);
        orbitNormal=glm::cross(up,velocity);
        if(glm::length(orbitNormal)<1)orbitNormal=glm::cross(up,nose);
        if(glm::length(orbitNormal)<.001)
            orbitNormal=glm::cross(up,std::abs(up.x)<.9?glm::dvec3(1,0,0):glm::dvec3(0,1,0));
        orbitNormal=glm::normalize(orbitNormal);
    }

    // Mouse deltas are angular displacement. Consume them over real time
    // with bounded slew and damp roll independently of translation.
    void Steer(double dt,double roll,glm::dvec3& nose,glm::dvec3& up){
        if(grounded){steering={};rollRate=0;return;}
        const double response=1-std::exp(-12.*dt);
        auto turn=steering*response;
        turn*=std::min(1.,dt*1.85*load.steeringAuthority/std::max(1e-12,glm::length(turn)));
        steering-=turn;
        const auto right=glm::normalize(glm::cross(nose,up));
        const auto axis=up*turn.x+right*turn.y;
        const double angle=glm::length(axis);
        if(angle>1e-10){
            auto rotation=glm::dmat3(glm::rotate(glm::dmat4(1),angle,axis/angle));
            nose=glm::normalize(rotation*nose);
            up=rotation*up;
        }
        const double target=roll*1.75*load.steeringAuthority;
        const double bank=target*dt+(rollRate-target)*response/12.;
        rollRate+=(target-rollRate)*response;
        const auto side=glm::normalize(glm::cross(nose,up));
        up=glm::cross(side,nose)*std::cos(bank)+side*std::sin(bank);
    }

    // Trim ballast for neutral buoyancy. The thrusters only need to change
    // speed and overcome water drag. Vertical input always follows gravity,
    // so pitching the observation windows down will not cause a dive.
    static constexpr double waterDrag=.046; // quadratic deceleration / speed squared
    void DiveControls(glm::dvec3 nose,glm::dvec3 up,glm::dvec3 input,bool brake){
        const auto radial=glm::normalize(position);
        auto right=glm::cross(nose,radial);
        if(glm::length(right)<.001)right=glm::cross(nose,up);
        right=glm::normalize(right);
        const auto forward=glm::cross(radial,right);
        if(brake || manualPower<=0.)input={};
        input/=std::max(1.,glm::length(input));
        if(brake || input!=glm::dvec3{} || assist!=Assist::Landing)assist=Assist::Manual;
        stabilizing=true;
        launching=boost=false;
        braking=brake;
        const double speed=std::min(landingMode?5.:16.,speedLimit)*manualPower;
        requestedVelocity=(right*input.x+forward*input.z)*speed+radial*(input.y*std::min(speed,8.*manualPower));
    }
    glm::dvec3 DiveDrive(glm::dvec3 radial,double height)const{
        auto target=stabilizing?requestedVelocity:glm::dvec3{};
        const double down=std::min(8.,height*.55+.20);
        if(assist==Assist::Landing){
            const auto side=velocity-radial*glm::dot(velocity,radial);
            target=height<10. && glm::length(side)>.5?glm::dvec3{}:-radial*down;
        }else target+=radial*std::max(0.,-down-glm::dot(target,radial));
        return (target-velocity)*2.8+target*(waterDrag*glm::length(target));
    }
    // Input axes are right, up and forward in the ship frame. In drift,
    // return direct thrust. Assisted flight tracks a velocity using the
    // same finite thrust and propellant budget as manual flight.
    glm::dvec3 Controls(glm::dvec3 nose,glm::dvec3 up,glm::dvec3 input,bool brake,bool turbo){
        if(brake || manualPower<=0)input={};
        const double length=glm::length(input);
        input/=std::max(1.,length);
        if(length>0 || brake)assist=Assist::Manual;
        boost=turbo && length>0 && !landingMode;
        if(landingMode){
            // In approach mode lift follows local gravity, even if the
            // cockpit is pitched down for a better view of the pad.
            const auto radial=glm::normalize(position);
            auto side=glm::cross(nose,radial);
            if(glm::length(side)<.001)side=glm::cross(nose,up);
            nose=glm::normalize(glm::cross(radial,side));
            up=radial;
        }
        const auto right=glm::normalize(glm::cross(nose,up));
        const auto direction=right*input.x+up*input.y+nose*input.z;
        // At orbital speed use the sticks for delta-v. A surface-relative
        // speed limiter would erase thousands of m/s of sideways velocity.
        const bool orbital=!inertial && !brake && !landingMode && OrbitalFlight();
        if(orbital && length==0 && launching && assist==Assist::Manual){
            ResumeOrbit(nose);
            return {};
        }
        if(!brake && (inertial || (orbital && length>0 && Speed()>.5*std::sqrt(mu/glm::length(position))))){
            stabilizing=braking=false;
            launching=!inertial;
            return direction*manualPower;
        }
        if(length>0 || brake)stabilizing=true;
        braking=stabilizing && (brake || (length==0 && Speed()>.5));
        launching=(input.z>0 && input.y>=0) || (orbital && input.y>0);
        const double limit=landingMode?std::min(30.,speedLimit):boost?18000.:speedLimit;
        const double manoeuvre=std::min(limit,boost?240.:65.);
        requestedVelocity=(right*input.x+up*input.y)*manoeuvre+
            nose*(input.z*(input.z>=0?limit:manoeuvre));
        return {};
    }

    // Reserve station-keeping thrust before limiting the pilot's share.
    // The pilot can dial down a diagonal burn without weakening the brakes.
    glm::dvec3 AssistedDrive(glm::dvec3 hold,glm::dvec3 correction,double limit,bool commanded)const{
        const double speed=glm::length(correction);
        if(speed<1e-9)return hold;
        const auto axis=correction/speed;
        const double along=glm::dot(axis,hold);
        const double spare=std::sqrt(std::max(0.,limit*limit-glm::dot(hold,hold)+along*along))-along;
        return hold+axis*std::min(speed,std::max(0.,spare)*(commanded?manualPower:1.));
    }

    glm::dvec3 Guidance(glm::dvec3 input,glm::dvec3 up,double r,double limit,double height){
        if(assist==Assist::Landing || stabilizing){
            auto target=requestedVelocity;
            const double radial=glm::dot(velocity,up);
            auto lateral=velocity-up*radial;
            if(assist==Assist::Landing){
                double descent=std::min(1100.,std::sqrt(std::max(0.,16.*height)));
                // Brake horizontally before making the final approach.
                if(height<120 && glm::length(lateral)>8)descent=0;
                target=-up*std::min(descent,.65*height+.32);
            }else if(landingMode){
                const double descent=glm::min(std::sqrt(16.*std::max(0.,height)),.55*height+.32);
                target+=up*std::max(0.,-descent-glm::dot(target,up));
            }else if(height<24 && launching){
                double blend=glm::smoothstep(3.,24.,height);
                target=glm::mix(up*14.,target,blend);
                double minimum=9.*glm::smoothstep(24.,36.,36.-height);
                target+=up*std::max(0.,minimum-glm::dot(target,up));
            }
            if(assist==Assist::Manual){
                // Share acceleration across axes on diagonal burns, while
                // reserving enough thrust to cancel gravity during a stop.
                const auto hold=up*glm::clamp(mu/(r*r)-glm::dot(lateral,lateral)/r,-limit,limit);
                return AssistedDrive(hold,(target-velocity)*1.65,limit,requestedVelocity!=glm::dvec3(0));
            }
            // Reserve vertical thrust before braking or accelerating along
            // the horizon. Scaling the whole vector can drop the ship during
            // a low-altitude stop from boost.
            const double gain=assist==Assist::Landing && height<20?4.:1.65;
            const double acceleration=mu/(r*r)-glm::dot(lateral,lateral)/r;
            double vertical=glm::clamp(acceleration+(glm::dot(target,up)-radial)*gain,-limit,limit);
            auto horizontal=(target-up*glm::dot(target,up)-lateral)*gain;
            double spare=std::sqrt(std::max(0.,limit*limit-vertical*vertical));
            return up*vertical+horizontal*std::min(1.,spare/std::max(1e-12,glm::length(horizontal)));
        }
        if(assist==Assist::Escape){
            if(Escaping() && (density==0 || Altitude()>120000) && Speed()>EscapeSpeed()*1.001)
                assist=Assist::Manual;
            else{
                // Prograde thrust gains the most energy per unit propellant.
                // Lift out of dense air and arrest a descent before turning.
                if(Speed()<1. || (density>0 && Altitude()<30000.) || glm::dot(velocity,up)<-1.)
                    return up*limit;
                return glm::normalize(velocity)*limit;
            }
        }
        if(assist!=Assist::Orbit)return input*limit;
        // Track radial speed with braking distance and add tangential
        // velocity above the dense atmosphere. Compensate for centripetal acceleration.
        // The insertion altitude is a floor. Above it, arrest radial motion
        // and circularize in the current plane without initiating a dive.
        double vr=glm::dot(velocity,up),error=std::max(0.,OrbitHeight()-(r-radius));
        auto lateral=velocity-vr*up;
        double circular=std::sqrt(mu/r);
        auto along=glm::normalize(glm::cross(orbitNormal,up));
        auto cruise=along*circular;
        if(std::abs(error)<10 && std::abs(vr)<.5 && glm::length(lateral-cruise)<.5){
            assist=Assist::Manual;
            return {};
        }
        double brakingSpeed=std::min(1750.,std::sqrt(24*std::abs(error)));
        double goal=glm::clamp(error*.12,-brakingSpeed,brakingSpeed);
        double radial=mu/(r*r)-glm::dot(lateral,lateral)/r+(goal-vr)*.45;
        double blend=density>0?glm::smoothstep(30000.,95000.,r-radius):1.;
        auto tangential=(cruise*blend-lateral)*.25;
        double budget=std::sqrt(std::max(0.,limit*limit-radial*radial));
        return up*radial+tangential*std::min(1.,budget/std::max(1e-12,glm::length(tangential)));
    }

    template<class Surface>
    void Advance(double seconds,glm::dvec3 input,Surface surface,glm::dvec3* impulse=nullptr,
                 bool submerged=false,bool powered=true){
        immersed=submerged;
        impactSpeed=0;impactDelta={};
        if(!Active() || !(seconds>0) || !std::isfinite(seconds))return;
        // Neutral buoyancy cannot re-seat an idle ship if normalising a
        // planet-sized position left the feet a few nanometres off the bed.
        // An ordinary water-surface landing can still begin a dive.
        if(immersed && grounded && glm::dot(requestedVelocity,position)<=0. &&
           glm::length(position)<=surface(glm::normalize(position))+clearance+.0001){
            CutThrust();
            return;
        }
        if(glm::length(input)>.001){assist=Assist::Manual;stabilizing=false;}
        if(grounded && assist==Assist::Manual && !stabilizing && glm::length(input)<.001){CutThrust();return;}
        if(CanWarp(input) && KeplerCoast::Advance(position,velocity,mu,seconds,radius+(density>0?atmosphereTop:terrainBand))){
            CutThrust();
            return;
        }
        int count=std::max(1,int(std::ceil(seconds*30)));
        const double dt=seconds/count;
        for(int i=0;i<count;++i){
            const double r=glm::length(position);
            const auto up=position/r;
            const double limit=AvailableAcceleration(dt);
            if(!limit){assist=Assist::Manual;stabilizing=boost=braking=false;}
            double height=r-radius;
            if(height<terrainBand && (stabilizing || assist==Assist::Landing))
                height=std::max(0.,r-surface(up)-clearance);
            const double mass=load.fixedKg+fuel;
            const auto burn=Burn(immersed?(powered?DiveDrive(up,height):glm::dvec3{}):
                                 Guidance(input,up,r,limit,height),dt);
            if(impulse)*impulse+=thrustDirection*((mass-(load.fixedKg+fuel))*exhaustMps);
            // Split gravity and quadratic drag around the drift so a long
            // burn does not lead the actual trajectory by half a tick.
            auto drag=[&](double distance,double kg){
                if(immersed)velocity/=1.+.5*waterDrag*Speed()*dt;
                else if(density>0 && distance-radius<atmosphereTop){
                    const double rho=AmbientDensity(distance);
                    velocity/=1.+.25*rho*3.0*Speed()*dt/kg;
                }
            };
            const double gravity=immersed?0.:mu;
            velocity+=burn.first-up*(.5*dt*gravity/(r*r));
            drag(r,mass);
            position+=velocity*dt;
            double next=glm::length(position);
            drag(next,load.fixedKg+fuel);
            velocity+=burn.second-position*(.5*dt*gravity/(next*next*next));
            // Retract only on liftoff. A manual selection survives subsequent
            // thrust changes and approach guidance until surface contact.
            if(grounded)gearUp=true;
            grounded=false;
            if(next-radius<terrainBand){
                double floor=surface(position/next)+clearance;
                if(!manualGear && (assist==Assist::Landing || landingMode || immersed) && next-floor<(immersed?6.:30.))
                    gearUp=false;
                if(next<=floor){
                    gearUp=manualGear=false;
                    // The four suspended feet support a level deck. Resolve
                    // their resultant through the centre, retaining lateral
                    // momentum until friction has brought the craft to rest.
                    const auto normal=position/next;
                    auto hull=RigidBody();
                    BodyPhysics::Body terrain;
                    BodyPhysics::Resolve(hull,terrain,position,normal,floor-next,0.,.72);
                    const auto delta=hull.velocity-velocity;
                    const auto speed=glm::length(delta);
                    if(speed>impactSpeed){impactSpeed=speed;impactDelta=delta;}
                    ApplyContact(hull);
                    if(Speed()<.12){
                        velocity=angularVelocity={};
                        grounded=true;
                        landingMode=false;
                        if(assist==Assist::Landing)assist=Assist::Manual;
                        stabilizing=boost=braking=false;
                        requestedVelocity={};
                        CutThrust();
                        break;
                    }
                }
            }
        }
    }
};
