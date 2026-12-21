#pragma once
#include "ExplorerCabin.h"
#include "ExplorerFlight.h"
#include "SuitImpact.h"
#include "SuitPack.h"
#include "MagneticBoots.h"
#include "SuitRagdoll.h"
#include <limits>

// The released suit follows its own trajectory in the same planet-fixed
// metre frame and real seconds as the Explorer. Position tracks the pelvis.
struct ExplorerDrop {
    static constexpr double clearance=.88;
    int body=-1;
    double radius=0,mu=0,density=0;
    glm::dvec3 position{},velocity{};
    glm::dvec3 touchdownVelocity{};
    double touchdownSpeed=0;
    float brakeOutput=0;
    double brakeDeltaV=0;
    bool downed=false,priorThirdPerson=false;
    SuitRagdoll ragdoll;
    glm::mat3 ragdollAxes{1};
    MagneticBoots boots;

    static glm::mat3 ViewAxes(glm::vec3 up,glm::vec3 forward){
        auto side=glm::cross(up,forward);
        if(glm::dot(side,side)<1.e-10f)
            side=glm::cross(up,std::abs(up.y)<.99f?glm::vec3(0,1,0):glm::vec3(1,0,0));
        side=glm::normalize(side);
        return {side,up,glm::cross(side,up)};
    }
    void BeginRagdoll(ExplorerCabin& cabin,glm::mat3 axes){
        if(downed)return;
        boots.Release();
        downed=true;
        priorThirdPerson=cabin.thirdPerson;
        cabin.thirdPerson=true;
        ragdollAxes=axes;
        // The drop trajectory already carries the pelvis and gravity. Only
        // simulate motion of the limbs relative to that freely falling frame.
        ragdoll.Begin(cabin.suit.Bones(0,cabin.gait,0,0),0,{});
    }
    void Recover(ExplorerCabin& cabin){
        if(!downed)return;
        downed=false;
        cabin.thirdPerson=priorThirdPerson;
    }
    void AdvanceRagdoll(float seconds){
        if(downed)ragdoll.Advance(seconds,0,[](glm::vec2){return std::numeric_limits<float>::lowest();});
    }

    bool Active()const{return body>=0;}
    bool InVacuum()const{
        return Active() && (density<=0 || glm::length(position)-radius>=ExplorerFlight::atmosphereTop);
    }
    bool FreeFlight()const{
        return Active() && ExplorerFlight::SpaceRegion(glm::length(position)-radius,radius,mu,density);
    }
    bool CanManeuver()const{return Active() && !downed && !boots.Locked();}
    // Use the same 2.5 m/s² as the floating cabin suit. Add to the inherited
    // orbital velocity so the suit coasts after the controls are released.
    glm::dvec3 LiftImpulse(int axis,glm::dvec3 up,double seconds)const{
        if(!axis || !(seconds>0) || !CanManeuver())return {};
        return up*(SuitPack::acceleration*axis*seconds);
    }

    // Enter from the free camera without changing the eye position. A view
    // straight at the body uses screen-up as the tangent to the orbit.
    bool BeginOrbit(int parent,double metres,double gravity,double airDensity,glm::dvec3 eye,
                    glm::dvec3 forward,glm::dvec3 up){
        if(Active() || parent<0 || !(metres>0 && gravity>0 && airDensity>=0))return false;
        const auto pelvis=eye-up*.78;
        const double r=glm::length(pelvis);
        if(!std::isfinite(r) || !ExplorerFlight::SpaceRegion(r-metres,metres,gravity,airDensity))return false;
        const auto radial=pelvis/r;
        const auto tangent=[&](glm::dvec3 v){return v-radial*glm::dot(radial,v);};
        auto heading=tangent(forward);
        if(glm::dot(heading,heading)<1.e-8)heading=tangent(up);
        if(glm::dot(heading,heading)<1.e-8)
            heading=glm::cross(radial,std::abs(radial.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
        body=parent;
        radius=metres;
        mu=gravity;
        density=airDensity;
        position=pelvis;
        velocity=glm::normalize(heading)*std::sqrt(mu/r);
        return true;
    }

    bool Begin(const ExplorerFlight& ship,const ExplorerCabin& cabin,glm::dmat3 heading,bool detach=false){
        if(Active() || !ship.Active() || ship.grounded || (!detach && !cabin.SteppedOffRamp(false)))return false;
        body=ship.body;
        radius=ship.radius;
        mu=ship.mu;
        density=ship.density;
        const auto offset=heading*cabin.OccupantPosition();
        const auto spin=ship.angularVelocity+heading[2]*ship.rollRate;
        position=ship.position+offset;
        velocity=ship.velocity+glm::cross(spin,offset);
        if(cabin.walking)velocity+=heading*glm::dvec3(cabin.Velocity());
        return true;
    }

    // Surface takes a unit vector in the parent body's frame and returns
    // terrain or sea radius. Keep the contact pose until the caller hands
    // control to the ordinary walking/swimming simulation.
    template<class Surface>
    bool Advance(double seconds,Surface surface,bool packEnabled=false){
        brakeOutput=0;
        brakeDeltaV=0;
        touchdownVelocity={};
        touchdownSpeed=0;
        if(!Active() || !(seconds>0))return false;
        if(radius<=0){
            position+=velocity*seconds;
            return false;
        }
        const int steps=std::max(1,int(std::ceil(seconds*60.)));
        const double dt=seconds/steps;
        for(int i=0;i<steps;++i){
            const auto start=position,startVelocity=velocity;
            const double r=glm::length(start);
            const double rho=density*ExplorerFlight::DensityFraction(r-radius);
            if(packEnabled && !FreeFlight()){
                const auto up=start/r;
                const double burn=SuitPack::Brake(-glm::dot(velocity,up),mu/(r*r),rho,dt,brakeOutput);
                brakeDeltaV+=burn;
                velocity+=up*burn;
            }
            velocity-=start*(.5*dt*mu/(r*r*r));
            // Exact speed decay over a short interval of constant air
            // density. A suited 125 kg astronaut presents ~0.75 m² CdA.
            velocity/=1.+SuitPack::drag(rho)*glm::length(velocity)*dt;
            position+=velocity*dt;
            const double next=glm::length(position);
            if(next-radius<30000. && next<=surface(position/next)+clearance){
                // Recover the contact point along the last step. Projecting
                // its endpoint alone would slide a fast traveller past a ridge.
                auto from=start,to=position;
                for(int j=0;j<16 && glm::distance(from,to)>.001;++j){
                    const auto mid=.5*(from+to);
                    if(glm::length(mid)>surface(glm::normalize(mid))+clearance)from=mid;
                    else to=mid;
                }
                const auto up=glm::normalize(to);
                // Velocity during the drift is only a half gravity step.
                // Include braking, drag and gravity up to the time of contact.
                const auto delta=position-start;
                const auto distance2=glm::dot(delta,delta);
                const double fraction=distance2>0?glm::clamp(glm::dot(to-start,delta)/distance2,0.,1.):0.;
                const auto endVelocity=velocity-position*(.5*dt*mu/(next*next*next));
                touchdownVelocity=startVelocity+fraction*(endVelocity-startVelocity);
                position=up*(surface(up)+clearance);
                // Measure approach along the terrain normal, so skimming
                // downhill or gliding across level ground isn't a hard hit.
                const auto east=glm::normalize(glm::cross(std::abs(up.y)<.99?
                    glm::dvec3(0,1,0):glm::dvec3(1,0,0),up));
                const auto north=glm::cross(east,up);
                const auto slope=[&](glm::dvec3 axis){
                    constexpr double spacing=25./16; // same as the walking terrain grid
                    const auto offset=spacing*axis;
                    return (surface(glm::normalize(position+offset))-
                            surface(glm::normalize(position-offset)))/(2.*spacing);
                };
                const auto normal=up-east*slope(east)-north*slope(north);
                touchdownSpeed=SuitImpact::NormalSpeed(touchdownVelocity,normal);
                velocity={};
                return true;
            }
            velocity-=position*(.5*dt*mu/(next*next*next));
        }
        return false;
    }
};
