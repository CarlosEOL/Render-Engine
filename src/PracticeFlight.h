#pragma once
#include "Multiplayer.h"
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>
#include <optional>

// Local-only Vesper sparring partner. The caller owns both the hologram and
// the visual pulse. Neither is submitted to the fleet or the damage system.
struct PracticeFlight {
    using V=glm::dvec3;
    using Ship=Multiplayer::ShipState;
    enum class Phase { Attack, Break, Recover };
    Phase phase=Phase::Attack;
    bool active=false;

    void Reset(){*this={};}

    void Begin(Ship& target,const Ship& pilot){
        Reset();
        const auto owner=target.owner;
        const V spawn=target.position;
        target={};
        if(pilot.grounded || pilot.body<0 || pilot.InTransit())return;
        target.owner=owner;
        target.body=pilot.body;
        target.system=pilot.system;
        target.position=spawn;
        target.velocity=pilot.velocity;
        target.fighter=1;
        target.powered=1;
        target.gearUp=1;
        up=V(pilot.axes[1]);
        target.axes=glm::mat3(Frame(Unit(pilot.position-spawn,-V(pilot.axes[2])),up));
        active=true;
    }

    // Call after advancing the pilot. Ground returns the surface radius in
    // metres along a unit vector in the parent frame, or zero in deep space.
    template<class Ground>
    std::optional<Multiplayer::Pulse> Advance(Ship& target,const Ship& pilot,double dt,Ground ground){
        if(!active)return {};
        if(target.body<0 || target.body!=pilot.body || target.system!=pilot.system ||
           target.health<=0 || pilot.grounded || pilot.InTransit()){
            Reset();
            target={};
            return {};
        }
        if(!(dt>0) || !std::isfinite(dt))return {};
        dt=std::min(dt,.25);
        const int steps=int(std::ceil(dt*60.));
        const double h=dt/steps;
        for(int i=0;i<steps;++i){
            // Reconstruct the pilot at the start of each substep. Even a
            // single frame at orbital speed can exceed the entire pass.
            const V to=pilot.position-target.position-pilot.velocity*((steps-i)*h);
            const V radial=Unit(target.position,up);
            const double surface=ground(radial);
            const double height=surface>0 ? glm::length(target.position)-surface : 1.e30;
            const V relative=target.velocity-pilot.velocity;
            const V acceleration=Steer(to,relative,radial,height,target.velocity);
            const V drift=(relative+.5*h*acceleration)*h;
            // End a run if a player dives into the hologram or crosses a
            // ridge too quickly to evade. Never snap it to a safe position.
            const double t=std::clamp(glm::dot(to,drift)/std::max(1.e-12,glm::dot(drift,drift)),0.,1.);
            const V step=(target.velocity+.5*h*acceleration)*h;
            if(glm::length(to-drift*t)<19. || height+std::min(0.,glm::dot(step,radial))<10.){
                Reset();
                target={};
                return {};
            }
            target.position+=step;
            target.velocity+=acceleration*h;
            Turn(target,phase==Phase::Attack ? to-drift : relative+acceleration*h,acceleration,h);
            elapsed+=h;
            cooldown-=h;
        }
        const V aim=pilot.position-target.position;
        const double range=glm::length(aim);
        if(phase!=Phase::Attack || cooldown>0 || range>560. || range<90. ||
           glm::dot(V(target.axes[2]),aim)<.995*range)return {};
        cooldown=++shots%3 ? .48 : 2.2;
        return Multiplayer::Pulse{target.owner,Multiplayer::MaxShips,target.system,target.body,
                                  target.position,pilot.position,0,target.axes};
    }

private:
    static constexpr double maxBurn=145.; // m/s²
    V up{0,1,0},run{},flank{};
    double elapsed=0,cooldown=1.,side=1.;
    unsigned shots=0;

    static V Unit(V v,V fallback){
        const double length=glm::length(v);
        return length>1.e-8 ? v/length : fallback;
    }
    static glm::dmat3 Frame(V forward,V vertical){
        if(std::abs(glm::dot(forward,vertical))>.999)
            vertical=std::abs(forward.y)<.9 ? V(0,1,0) : V(1,0,0);
        const V left=glm::normalize(glm::cross(vertical,forward));
        return {left,glm::cross(forward,left),forward};
    }

    V Steer(V to,V relative,V radial,double height,V velocity){
        const double range=glm::length(to);
        const V line=Unit(to,V(0,0,1));
        if(height<300.)up=radial;
        const V across=Frame(line,up)[0]*side;
        const double closing=glm::dot(line,relative);
        // Commit to a pass line before crossing the pilot. Continually
        // chasing the pilot here would pull the fighter into their hull.
        if(phase==Phase::Attack && range<std::max(125.,closing*1.7)){
            phase=Phase::Break;
            run=line;
            flank=across;
            side=-side;
            elapsed=0;
        }else if(phase==Phase::Break && ((elapsed>2. && range>185. && closing<0) || elapsed>5.)){
            phase=Phase::Recover;
            elapsed=0;
        }else if(phase==Phase::Recover && elapsed>1.8){
            phase=Phase::Attack;
            elapsed=0;
            shots=0;
            cooldown=.55;
        }

        // The desired velocity is relative to the pilot. Matching the
        // transverse component leads a crossing pilot without limiting
        // the shared orbital velocity to a dogfighting speed.
        V desired=line*std::clamp(40.+.12*range,52.,125.)+across*(4.*std::sin(elapsed*1.7));
        if(phase==Phase::Break)desired=run*62.+flank*48.+up*9.;
        if(phase==Phase::Recover)desired=flank*50.-run*(28.*elapsed);
        const double closest=glm::dot(to,relative)/std::max(1.e-6,glm::dot(relative,relative));
        if(closest>0 && closest<1.25 && glm::length(to-relative*closest)<50.){
            const V escape=phase==Phase::Attack ? across : flank;
            desired+=Unit(relative*closest-to,escape)*80.;
        }
        if(height<300.){
            // Reserve braking distance before the terrain clearance floor.
            const double floor=height<34. ? (34.-height)*1.8 : -std::sqrt(100.*(height-34.));
            desired+=radial*std::max(0.,floor-glm::dot(velocity-relative+desired,radial));
        }
        const V burn=(desired-relative)*2.4;
        return burn/std::max(1.,glm::length(burn)/maxBurn);
    }

    void Turn(Ship& target,V course,V burn,double h)const{
        const V forward=Unit(course,V(target.axes[2]));
        const auto frame=Frame(forward,up);
        const double bank=std::clamp(glm::dot(frame[0],burn)*.008,-.75,.75);
        const auto attitude=Frame(forward,frame[1]*std::cos(bank)+frame[0]*std::sin(bank));
        const auto start=glm::normalize(glm::quat_cast(glm::dmat3(target.axes)));
        auto finish=glm::quat_cast(attitude);
        if(glm::dot(start,finish)<0)finish=-finish;
        const auto delta=finish*glm::conjugate(start);
        const double angle=2.*std::acos(std::clamp(delta.w,0.,1.));
        const double rate=std::min(2.2,5.*angle);
        const double fraction=angle>1.e-8 ? rate*h/angle : 1.;
        target.axes=glm::mat3(glm::mat3_cast(glm::normalize(glm::slerp(start,finish,fraction))));
        target.angularVelocity=Unit({delta.x,delta.y,delta.z},V(0))*rate;
        target.thrust=glm::transpose(target.axes)*glm::vec3(Unit(burn,V(0)));
        target.throttle=float(glm::length(burn)/maxBurn);
    }
};
