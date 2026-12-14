#pragma once
#include "ExplorerCabin.h"
#include "ExplorerFlight.h"

// The released suit follows its own trajectory in the same planet-fixed
// metre frame and real seconds as the Explorer. Position tracks the pelvis.
struct ExplorerDrop {
    static constexpr double clearance=.88;
    int body=-1;
    double radius=0,mu=0,density=0;
    glm::dvec3 position{},velocity{};

    bool Active()const{return body>=0;}
    bool InVacuum()const{
        return Active() && (density<=0 || glm::length(position)-radius>=ExplorerFlight::atmosphereTop);
    }
    // Use the same 2.5 m/s² as the floating cabin suit. Add to the inherited
    // orbital velocity so the suit coasts after the controls are released.
    glm::dvec3 LiftImpulse(int axis,glm::dvec3 up,double seconds)const{
        if(!axis || !(seconds>0) || !InVacuum())return {};
        return up*(2.5*axis*seconds);
    }

    bool Begin(const ExplorerFlight& ship,const ExplorerCabin& cabin,glm::dmat3 heading,bool detach=false){
        if(Active() || !ship.Active() || ship.grounded || (!detach && !cabin.SteppedOffRamp(false)))return false;
        body=ship.body;
        radius=ship.radius;
        mu=ship.mu;
        density=ship.density;
        const auto offset=heading*(cabin.walking?glm::dvec3(cabin.Pelvis()):glm::dvec3(0,0,ExplorerCabin::helmsman));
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
    bool Advance(double seconds,Surface surface){
        if(!Active() || !(seconds>0))return false;
        if(radius<=0){
            position+=velocity*seconds;
            return false;
        }
        const int steps=std::max(1,int(std::ceil(seconds*60.)));
        const double dt=seconds/steps;
        for(int i=0;i<steps;++i){
            const auto start=position;
            const double r=glm::length(start);
            velocity-=start*(.5*dt*mu/(r*r*r));
            // Exact speed decay over a short interval of constant air
            // density. A suited 125 kg astronaut presents ~0.75 m² CdA.
            const double rho=density*ExplorerFlight::DensityFraction(r-radius);
            velocity/=1.+(.5*.75/125.)*rho*glm::length(velocity)*dt;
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
                position=up*(surface(up)+clearance);
                velocity={};
                return true;
            }
            velocity-=position*(.5*dt*mu/(next*next*next));
        }
        return false;
    }
};
