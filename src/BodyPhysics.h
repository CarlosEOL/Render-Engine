#pragma once
#include "SuitImpact.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

// Contact calculations use one shared metre frame. Zero inverse mass and
// inertia describe a kinematic obstacle whose transform belongs to the caller.
namespace BodyPhysics {
using V=glm::dvec3;
using Axes=glm::dmat3;
struct Body {
    V position{},velocity{},angularVelocity{};
    double inverseMass=0,inverseInertia=0;
    V VelocityAt(V point)const{return velocity+glm::cross(angularVelocity,point-position);}
    void ApplyImpulse(V impulse,V point){
        velocity+=inverseMass*impulse;
        angularVelocity+=inverseInertia*glm::cross(point-position,impulse);
    }
};
inline Body Ship(V position,V velocity,double kg){
    // Isotropic approximation for a roughly 12 m by 13 m lifting body.
    return {position,velocity,{},1./kg,1./(18.*kg)};
}
inline Body Suit(V pelvis,V velocity){return {pelvis,velocity,{},1./125.,0};}

// Normal points from B toward A. Positional correction does not inject
// energy. The friction impulse is limited by the normal load at this point.
inline void Resolve(Body& a,Body& b,V point,V normal,double depth,
                    double restitution=.08,double friction=.5){
    const double invMass=a.inverseMass+b.inverseMass;
    if(invMass<=0)return;
    auto effective=[&](V axis){
        const auto u=glm::cross(point-a.position,axis),v=glm::cross(point-b.position,axis);
        return invMass+a.inverseInertia*glm::dot(u,u)+b.inverseInertia*glm::dot(v,v);
    };
    auto impulse=[&](V j){a.ApplyImpulse(j,point);b.ApplyImpulse(-j,point);};
    const double speed=glm::dot(a.VelocityAt(point)-b.VelocityAt(point),normal);
    if(speed<0){
        const double push=-(1.+restitution)*speed/effective(normal);
        impulse(push*normal);
        auto tangent=a.VelocityAt(point)-b.VelocityAt(point);
        tangent-=normal*glm::dot(tangent,normal);
        const double slip=glm::length(tangent);
        if(slip>1e-9){
            tangent/=slip;
            impulse(-std::min(friction*push,slip/effective(tangent))*tangent);
        }
    }
    const V correction=normal*(std::max(0.,depth)/invMass);
    a.position+=correction*a.inverseMass;
    b.position-=correction*b.inverseMass;
}

struct Box { V center,half; };
namespace Detail {
struct Hit { double time=2,depth=0; V normal{},point{}; };

// Swept separating-axis test. Keep one earliest contact for the compound
// hull, so neighbouring boxes cannot apply the same impact multiple times.
inline void Sweep(V start,V travel,Axes axes,Box a,V target,Axes basis,Box b,Hit& best,bool walker){
    const V from=start+axes*a.center,to=target+basis*b.center;
    double enter=0,exit=1,depth=1e30;
    V normal{},entryNormal{};
    auto axis=[&](V n){
        const double length=glm::length(n);
        if(length<1e-7)return true;
        n/=length;
        const double extent=glm::dot(glm::abs(glm::transpose(axes)*n),a.half)
                           +glm::dot(glm::abs(glm::transpose(basis)*n),b.half);
        const double d=glm::dot(n,from-to),v=glm::dot(n,travel);
        // Suit heights are constrained by terrain and the gait solver.
        // Test vertical separation but correct only in the tangent plane.
        V push=walker?n-axes[1]*glm::dot(n,axes[1]):n;
        const double scale=glm::length(push);
        if(scale>.1 && (extent-std::abs(d))/scale<depth){
            depth=(extent-std::abs(d))/scale;
            normal=(d<0?-push:push)/scale;
        }
        if(std::abs(v)<1e-10)return std::abs(d)<=extent;
        double t0=(-extent-d)/v,t1=(extent-d)/v;
        if(t0>t1)std::swap(t0,t1);
        if(t0>enter){
            enter=t0;
            entryNormal=scale>.1?(v<0?push:-push)/scale:V(0);
        }
        exit=std::min(exit,t1);
        return enter<=exit && enter<=best.time;
    };
    for(int i=0;i<3;++i)if(!axis(axes[i]) || !axis(basis[i]))return;
    for(int i=0;i<3;++i)for(int j=0;j<3;++j)
        if(!axis(glm::cross(axes[i],basis[j])))return;
    if(enter>0){normal=entryNormal;depth=0;}
    if(enter==0 && depth<1e-8 && glm::dot(travel,normal)>=0)return;
    if(glm::dot(normal,normal)<.5 || (enter==best.time && depth<=best.depth))return;
    const V here=from+travel*enter;
    const V pa=here+axes*glm::clamp(glm::transpose(axes)*(to-here),-a.half,a.half);
    const V pb=to+basis*glm::clamp(glm::transpose(basis)*(here-to),-b.half,b.half);
    best={enter,depth,normal,(pa+pb)*.5};
}
inline bool Respond(Body& a,Body& b,V start,const Hit& hit,bool walker){
    if(hit.time>1)return false;
    // Stop the inward sweep at impact, preserving travel along the wall.
    const double inward=glm::dot(a.position-start,hit.normal)*(1.-hit.time);
    a.position-=std::min(0.,inward)*hit.normal;
    Resolve(a,b,hit.point,hit.normal,hit.depth-std::max(0.,inward),walker?0.:.08,walker?.2:.5);
    return true;
}
}
inline bool Collide(Body& a,Axes axes,Box bounds,Body& b,Axes basis,Box other,V start){
    Detail::Hit hit;
    Detail::Sweep(start,a.position-start,axes,bounds,b.position,basis,other,hit,false);
    return Detail::Respond(a,b,start,hit,false);
}

// Hull, bow, nacelles, swept wings, fins and deployed feet. Independent
// of render LOD, so changing view distance cannot change contact geometry.
inline constexpr Box shipBoxes[]={
    {{0,.1,-.9},{1.63,1.43,3.94}},{{0,0,4},{1.13,.87,1}},{{0,-.1,5.75},{.59,.38,.76}},
    {{-2.52,.03,-1.24},{1.06,1.08,4.32}},{{2.52,.03,-1.24},{1.06,1.08,4.32}},
    {{-4.24,-.14,-2.1},{.77,.2,2.13}},{{4.24,-.14,-2.1},{.77,.2,2.13}},
    {{-5.82,.02,-3.26},{.82,.32,1.54}},{{5.82,.02,-3.26},{.82,.32,1.54}},
    {{-3.99,1.23,-3.68},{.47,1.16,1.04}},{{3.99,1.23,-3.68},{.47,1.16,1.04}},
    {{-2.95,-1.62,-3.42},{.46,.63,.7}},{{2.95,-1.62,-3.42},{.46,.63,.7}},
    {{-1.99,-1.72,1.64},{.46,.53,.7}},{{1.99,-1.72,1.64},{.46,.53,.7}}
};
inline constexpr Box suitBox{{0,0,0},{.32,.91,.32}};

struct Ramp { V sill{},tip{}; };
// Sweep the lens in the obstacle's own frame. The camera never transfers
// momentum to a peer or changes the local character's position.
inline double CameraFraction(V start,V travel,double radius,bool ship,bool cabin=false,Ramp ramp={}){
    Detail::Hit hit;
    const Box lens{{},V(radius)};
    const Axes axes(1);
    if(ship){
        for(const auto& part:shipBoxes){
            // The occupied cabin has its own interior walls and open hatch.
            if(cabin && &part==shipBoxes)continue;
            Detail::Sweep(start,travel,axes,lens,{},axes,part,hit,false);
        }
        if(ramp.tip.z<ramp.sill.z){
            const V along=ramp.sill-ramp.tip;
            const V forward=glm::normalize(along);
            const Axes slope(V(1,0,0),glm::cross(forward,V(1,0,0)),forward);
            Detail::Sweep(start,travel,axes,lens,(ramp.sill+ramp.tip)*.5,slope,
                          {{},{1.045,.115,glm::length(along)*.5}},hit,false);
        }
    }else Detail::Sweep(start,travel,axes,lens,{},axes,suitBox,hit,false);
    return std::min(1.,hit.time);
}
inline bool PlayerContact(Body& a,Axes axes,bool ship,Body& b,Axes basis,bool otherShip,V start,Ramp ramp={},
                          double* impactSpeed=nullptr){
    const V travel=a.position-start;
    const double t=glm::clamp(glm::dot(b.position-start,travel)/std::max(1e-15,glm::dot(travel,travel)),0.,1.);
    const bool extended=otherShip && ramp.tip.z<ramp.sill.z;
    const double reach=extended?std::max(9.,glm::length(ramp.tip)+1.1):otherShip?9.:1.1;
    if(glm::distance(start+travel*t,b.position)>(ship?9.:1.1)+reach)return false;
    // The telescoping ramp follows the hatch animation and the local
    // terrain. Add it to the same earliest-hit sweep as the rigid hull.
    Axes slope(1);
    V middle{};
    Box panel{};
    if(extended){
        const V along=ramp.sill-ramp.tip;
        const double length=glm::length(along);
        const V forward=along/length;
        slope=basis*Axes(V(1,0,0),glm::cross(forward,V(1,0,0)),forward);
        middle=b.position+basis*((ramp.tip+ramp.sill)*.5);
        panel.half={1.045,.115,length*.5};
    }
    Detail::Hit hit;
    auto test=[&](Box hull){
        if(otherShip){
            for(const auto& other:shipBoxes)Detail::Sweep(start,travel,axes,hull,b.position,basis,other,hit,!ship);
            if(extended)Detail::Sweep(start,travel,axes,hull,middle,slope,panel,hit,!ship);
        }else Detail::Sweep(start,travel,axes,hull,b.position,basis,suitBox,hit,!ship);
    };
    if(ship){for(const auto& hull:shipBoxes)test(hull);}
    else test(suitBox);
    if(impactSpeed && !ship && !otherShip && hit.time<=1){
        const auto relative=a.VelocityAt(hit.point)-b.VelocityAt(hit.point);
        *impactSpeed=std::max(*impactSpeed,SuitImpact::NormalSpeed(relative,hit.normal));
    }
    return Detail::Respond(a,b,start,hit,!ship);
}
}
