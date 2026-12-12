#pragma once
#include "Astronomy.h"
#include "BodyPhysics.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

// One local, non-rotating two-body approximation in SI units. The renderer
// carries this frame with its parent. Flight time is independent of ephemeris time.
struct ExplorerFlight {
    enum class Assist { Manual, Orbit, Escape, Landing };
    static constexpr double dryKg=22000, capacityKg=16000;
    static constexpr double thrustN=2800000, exhaustMps=100000;
    static constexpr double clearance=2.25;
    int body=-1;
    double radius=0,mu=0,density=0,fuel=capacityKg;
    glm::dvec3 position{},velocity{},orbitNormal{},angularVelocity{};
    Assist assist=Assist::Manual;
    float throttle=0;
    bool grounded=false;
    bool stabilizing=false,boost=false,braking=false,inertial=false;
    double cruise=0,lift=0;
    glm::dvec3 aim{0,0,1};

    bool Active()const{return body>=0;}
    double Altitude()const{return glm::length(position)-radius;}
    double Speed()const{return glm::length(velocity);}
    double EscapeSpeed()const{return std::sqrt(2*mu/glm::length(position));}
    double OrbitHeight()const{return std::max(radius*.03,density>0?160000.:25000.);}
    bool Escaping()const{return Speed()>=EscapeSpeed() && glm::dot(velocity,position)>0;}

    BodyPhysics::Body RigidBody()const{
        auto result=BodyPhysics::Ship(position,velocity,dryKg+fuel);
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

    void ToggleInertial(){
        inertial=!inertial;
        assist=Assist::Manual;
        stabilizing=boost=braking=false;
        lift=cruise=0;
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
        position=grounded?glm::normalize(offset)*(surface+clearance):offset;
        return true;
    }

    void Toggle(Assist mode,glm::dvec3 nose){
        assist=assist==mode?Assist::Manual:mode;
        stabilizing=boost=braking=false;
        if(assist!=Assist::Orbit)return;
        auto up=glm::normalize(position);
        orbitNormal=glm::cross(up,velocity);
        if(glm::length(orbitNormal)<1)orbitNormal=glm::cross(up,nose);
        if(glm::length(orbitNormal)<.001)
            orbitNormal=glm::cross(up,std::abs(up.x)<.9?glm::dvec3(1,0,0):glm::dvec3(0,1,0));
        orbitNormal=glm::normalize(orbitNormal);
    }

    // Pilot inputs request a velocity. The drive still has to supply every
    // change in momentum, including hover, braking and thrust through a turn.
    void Controls(double seconds,glm::dvec3 nose,bool forward,bool brake,bool turbo,double vertical){
        aim=nose;
        if(forward || brake || turbo || vertical!=0){
            if(!stabilizing)cruise=std::max(0.,glm::dot(velocity,nose));
            assist=Assist::Manual;
            stabilizing=true;
        }
        boost=stabilizing && turbo && !brake;
        braking=stabilizing && brake;
        lift=vertical;
        if(!stabilizing)return;
        if(braking)cruise=0;
        else if(boost)cruise=std::min(18000.,cruise+seconds*180.);
        else if(forward && cruise<1100)cruise=std::min(1100.,cruise+seconds*63.);
    }

    glm::dvec3 Guidance(glm::dvec3 input,glm::dvec3 up,double r,double limit,double height){
        if(assist==Assist::Landing || stabilizing){
            auto target=aim*cruise+up*(lift*65.);
            const double radial=glm::dot(velocity,up);
            auto lateral=velocity-up*radial;
            if(assist==Assist::Landing){
                double descent=std::min(1100.,std::sqrt(std::max(0.,16.*height)));
                // Brake horizontally before making the final approach.
                if(height<120 && glm::length(lateral)>8)descent=0;
                target=-up*std::min(descent,.65*height+.32);
            }else if(height<24 && lift>=0 && cruise>0){
                double blend=glm::smoothstep(3.,24.,height);
                target=glm::mix(up*14.,target,blend);
                double minimum=glm::min(9.,cruise)*glm::smoothstep(24.,36.,36.-height);
                target+=up*std::max(0.,minimum-glm::dot(target,up));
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
            else return up*limit;
        }
        if(assist!=Assist::Orbit)return input*limit;
        // Track radial speed with braking distance and add tangential
        // velocity above the dense atmosphere. Compensate for centripetal acceleration.
        double vr=glm::dot(velocity,up),error=OrbitHeight()-(r-radius);
        auto lateral=velocity-vr*up;
        double circular=std::sqrt(mu/r);
        auto along=glm::normalize(glm::cross(orbitNormal,up));
        auto cruise=along*circular;
        if(std::abs(error)<10 && std::abs(vr)<.5 && glm::length(lateral-cruise)<.5){
            assist=Assist::Manual;
            return {};
        }
        double braking=std::min(1750.,std::sqrt(24*std::abs(error)));
        double goal=glm::clamp(error*.12,-braking,braking);
        double radial=mu/(r*r)-glm::dot(lateral,lateral)/r+(goal-vr)*.45;
        double blend=density>0?glm::smoothstep(30000.,95000.,r-radius):1.;
        auto tangential=(cruise*blend-lateral)*.25;
        double budget=std::sqrt(std::max(0.,limit*limit-radial*radial));
        return up*radial+tangential*std::min(1.,budget/std::max(1e-12,glm::length(tangential)));
    }

    template<class Surface>
    void Advance(double seconds,glm::dvec3 input,Surface surface){
        if(!Active() || seconds<=0)return;
        if(glm::length(input)>.001){assist=Assist::Manual;stabilizing=false;}
        if(grounded && assist==Assist::Manual && !stabilizing && glm::length(input)<.001){throttle=0;return;}
        int count=std::max(1,int(std::ceil(seconds*30)));
        const double dt=seconds/count;
        for(int i=0;i<count;++i){
            const double r=glm::length(position);
            const auto up=position/r;
            const double available=std::min(thrustN*(boost?2.25:1.),fuel*exhaustMps/dt);
            if(!available){assist=Assist::Manual;stabilizing=boost=braking=false;}
            const double limit=available/(dryKg+fuel);
            double height=r-radius;
            if(height<30000 && (stabilizing || assist==Assist::Landing))
                height=std::max(0.,r-surface(up)-clearance);
            auto drive=Guidance(input,up,r,limit,height);
            drive*=std::min(1.,limit/std::max(1e-12,glm::length(drive)));
            double force=glm::length(drive)*(dryKg+fuel);
            throttle=float(std::min(1.,force/thrustN));
            fuel=std::max(0.,fuel-force*dt/exhaustMps);
            // Kick-drift-kick for gravity. Integrate quadratic drag analytically
            // at constant density over the substep to avoid reversing velocity.
            velocity+=(drive-up*(.5*mu/(r*r)))*dt;
            if(density>0 && r-radius<240000){
                double rho=density*std::exp(-std::max(0.,r-radius)/8500.);
                velocity/=1.+.5*rho*3.0*Speed()*dt/(dryKg+fuel);
            }
            position+=velocity*dt;
            double next=glm::length(position);
            velocity-=position*(.5*dt*mu/(next*next*next));
            grounded=false;
            if(next-radius<30000){
                double floor=surface(position/next)+clearance;
                if(next<=floor){
                    // The four suspended feet support a level deck. Resolve
                    // their resultant through the centre, retaining lateral
                    // momentum until friction has brought the craft to rest.
                    const auto normal=position/next;
                    auto hull=RigidBody();
                    BodyPhysics::Body terrain;
                    BodyPhysics::Resolve(hull,terrain,position,normal,floor-next,0.,.72);
                    ApplyContact(hull);
                    if(Speed()<.12){
                        velocity=angularVelocity={};
                        grounded=true;
                        if(assist==Assist::Landing)assist=Assist::Manual;
                        stabilizing=boost=braking=false;
                        cruise=throttle=0;
                        break;
                    }
                }
            }
        }
    }
};
