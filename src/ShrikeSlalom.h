#pragma once
#include "ExplorerFlight.h"
#include <array>

// The holograms coast with an unpowered reference released at the start.
// Keep the course axes inertial so the pilot can yaw or roll independently.
struct ShrikeSlalom {
    using V=glm::dvec3;
    enum class Phase { Idle, Ready, Timed, Missed, Finished };
    static constexpr double aperture=155.;
    // Left, up, forward in the launch frame, in metres.
    static constexpr std::array<V,5> course{{
        {0,0,1000},{-240,60,2500},{215,150,4000},{-185,-130,5500},{0,0,7000}
    }};
    Phase phase=Phase::Idle;
    unsigned gate=0;
    int body=-1;
    V origin{},drift{};
    glm::dmat3 axes{1};
    double age=0,start=0,time=0;
    bool Running()const{return phase==Phase::Ready || phase==Phase::Timed;}
    static double Floor(const ExplorerFlight& flight){
        return flight.radius+(flight.density>0?ExplorerFlight::atmosphereTop:ExplorerFlight::terrainBand);
    }
    void Begin(const ExplorerFlight& flight,const glm::dmat3& heading){
        *this={};
        phase=Phase::Ready;
        origin=flight.position;drift=flight.velocity;body=flight.body;
        axes=heading;
    }
    // Evaluate every plane crossed in the step, including a complete pass
    // through a ring between frames. A backward crossing never earns a split.
    void Sweep(V from,V to,double dt){
        if(!Running() || !(dt>0))return;
        while(gate<course.size()){
            const auto target=course[gate];
            if(from.z>=target.z || to.z<target.z)break;
            const double t=(target.z-from.z)/(to.z-from.z);
            const auto offset=glm::mix(from,to,t)-target;
            const double crossed=age+t*dt;
            if(glm::dot(offset,offset)>aperture*aperture){
                phase=Phase::Missed;
                return;
            }
            if(!gate){start=crossed;phase=Phase::Timed;}
            if(++gate==course.size()){
                time=crossed-start;
                phase=Phase::Finished;
                return;
            }
        }
        age+=dt;
        if(phase==Phase::Timed)time=age-start;
    }
    void Advance(const ExplorerFlight& flight,V before,double dt){
        if(!Running() || !(dt>0))return;
        const auto local=glm::transpose(axes);
        const V from=local*(before-origin);
        if(flight.body!=body || age+dt>180. ||
           !KeplerCoast::Advance(origin,drift,flight.mu,dt,Floor(flight))){
            *this={};
            return;
        }
        Sweep(from,local*(flight.position-origin),dt);
    }
};
