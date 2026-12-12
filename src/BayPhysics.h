#pragma once
#include "VehiclePhysics.h"

namespace BayPhysics {
using V=glm::dvec3;
using Axes=glm::dmat3;

// The model supplies the usable interior in hull-local metres, with +Y up.
struct Bounds {
    V low,high;
    bool Fits(V extent)const{
        return glm::all(glm::greaterThan(extent,V(0))) &&
               glm::all(glm::greaterThanEqual(high-low,extent*2.));
    }
};

struct State {
    V position{},velocity{},angularVelocity{};
    Axes axes{1};
    bool secured=false;

    // Vehicle meshes begin at wheel level, dynamics at the centre of mass.
    V Base(V half)const{return position-axes[1]*half.y;}
    V Extent(V half)const{
        return glm::abs(axes[0])*half.x+glm::abs(axes[1])*half.y+glm::abs(axes[2])*half.z;
    }
    bool Place(Bounds bay,V half,V centre,Axes orientation=Axes(1)){
        if(!glm::all(glm::greaterThan(half,V(0))) || !std::isfinite(glm::dot(centre,centre)) ||
           !(glm::determinant(orientation)>.001))return false;
        State next;
        next.axes=glm::mat3_cast(glm::normalize(glm::quat_cast(orientation)));
        const auto extent=next.Extent(half);
        if(!bay.Fits(extent))return false;
        next.position=glm::clamp(centre,bay.low+extent,bay.high-extent);
        *this=next;
        return true;
    }

    // acceleration is the ship's proper acceleration: external gravity shared
    // by hull and payload cancels. The rotation inputs are in radians and
    // seconds about the ship origin. No gravity toggle changes momentum.
    void Advance(double seconds,bool gravity,Bounds bay,V half,VehiclePhysics::Condition& condition,
                 V acceleration={},V omega={},V alpha={}){
        if(secured){velocity=angularVelocity=V(0);return;}
        if(!(seconds>0) || condition.Destroyed() || !bay.Fits(Extent(half)))return;
        const double duration=std::min(seconds,1.);
        const int steps=std::max(1,int(std::ceil(duration*120.)));
        const double dt=duration/steps;
        const V force=V(0,gravity?-9.81:0,0)-acceleration;
        for(int i=0;i<steps && !condition.Destroyed();++i){
            const auto before=position;
            // Integrate in the instantaneous nonrotating frame, then express
            // both momentum and position in the new rotating frame. This also
            // accounts for Coriolis, centrifugal and angular acceleration.
            const auto turn=Rotation(-(omega+.5*dt*alpha)*dt);
            const auto inertial=velocity+glm::cross(omega,position);
            const auto spin=angularVelocity+omega;
            position=turn*(position+dt*(inertial+.5*dt*force));
            omega+=dt*alpha;
            velocity=turn*(inertial+dt*force)-glm::cross(omega,position);
            if(glm::dot(spin,spin)>0 || glm::dot(omega,omega)>0 || glm::dot(alpha,alpha)>0){
                const auto previous=axes;
                axes=glm::mat3_cast(glm::normalize(glm::quat_cast(turn*Rotation(spin*dt)*axes)));
                angularVelocity=turn*spin-omega;
                if(!bay.Fits(Extent(half))){
                    // A long vehicle may fit lengthwise but cannot turn through a wall.
                    axes=previous;
                    condition.Impact(glm::length(angularVelocity)*glm::length(half));
                    angularVelocity=V(0);
                }
            }
            Constrain(bay,half,before,condition);
        }
    }
private:
    static Axes Rotation(V angle){
        const double length=glm::length(angle);
        return length>1.e-12?glm::mat3_cast(glm::angleAxis(length,angle/length)):Axes(1);
    }

    void Constrain(Bounds bay,V half,V before,VehiclePhysics::Condition& condition){
        const V extent=Extent(half);
        const V low=bay.low+extent,high=bay.high-extent;
        if(glm::all(glm::greaterThan(position,low)) && glm::all(glm::lessThan(position,high)))return;
        position=glm::clamp(position,low,high);
        // Use the same inertia approximation and impulse solver as surface
        // vehicles. A kinematic wall has zero inverse mass and inertia.
        BodyPhysics::Body body{position,velocity,angularVelocity,1.,4.5/glm::dot(half,half)},wall;
        double impact=0;
        for(int axis=0;axis<3;++axis)for(int sign:{-1,1}){
            if(position[axis]!=(sign>0?low:high)[axis])continue;
            V normal(0);normal[axis]=sign;
            std::array<V,8> contacts{};
            int count=0;
            for(int j=0;j<8;++j){
                const auto offset=axes*(half*V(j&1?1:-1,j&2?1:-1,j&4?1:-1));
                if(glm::dot(offset,normal)+extent[axis]>.001)continue;
                const auto point=position+offset;
                impact=std::max(impact,-glm::dot(body.VelocityAt(point),normal));
                contacts[count++]=point;
            }
            // A flat face absorbs the normal load at its centre first. Resolve
            // remaining corner impulses to arrest spin without a resting jitter.
            const double bounce=impact>.8?.12:0.;
            if(count==4)BodyPhysics::Resolve(body,wall,position-normal*extent[axis],normal,0,bounce,.65);
            for(int pass=0;pass<5;++pass)for(int j=0;j<count;++j)
                BodyPhysics::Resolve(body,wall,contacts[pass%2?count-1-j:j],normal,0,pass?0:bounce,.65);
        }
        condition.Impact(impact);
        condition.Travel(glm::length(position-before),0);
        velocity=body.velocity;
        angularVelocity=body.angularVelocity;
    }
};
}
