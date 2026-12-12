#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

// Osculating elements and the two-body initial value problem. Scale lengths by
// the current radius, speeds by the circular speed and time by their ratio.
// The dimensionless initial radius and gravitational parameter are then one.
namespace KeplerCoast {
struct Elements {
    double periapsis=0,apoapsis=0,eccentricity=0,period=0;
};
inline Elements Measure(glm::dvec3 position,glm::dvec3 velocity,double mu,double datum){
    const double r=glm::length(position);
    if(!(r>0 && mu>0))return {};
    const double circular=std::sqrt(mu/r);
    const auto up=position/r,v=velocity/circular,h=glm::cross(up,v);
    const double e=glm::length(glm::cross(v,h)-up),alpha=2.-glm::dot(v,v);
    const double periapsis=r*glm::dot(h,h)/(1.+e)-datum;
    if(alpha<=0)return {periapsis,std::numeric_limits<double>::infinity(),e,0.};
    return {periapsis,r*(1.+e)/alpha-datum,e,
            2.*std::numbers::pi*(r/circular)/(alpha*std::sqrt(alpha))};
}

// Stumpff functions stay regular at the parabolic limit. Use their series
// there to avoid cancellation in 1 - cos(x) and x - sin(x).
inline void Stumpff(double z,double& c,double& s){
    if(std::abs(z)<.25){
        c=.5-z*(1./24.-z*(1./720.-z*(1./40320.-z*(1./3628800.-z*(1./479001600.-z/87178291200.)))));
        s=1./6.-z*(1./120.-z*(1./5040.-z*(1./362880.-z*(1./39916800.-z*(1./6227020800.-z/1307674368000.)))));
        return;
    }
    const double a=std::sqrt(std::abs(z));
    c=(1.-(z>0?std::cos(a):std::cosh(a)))/z;
    s=(1.-(z>0?std::sin(a):std::sinh(a))/a)/z;
}

// Solve the universal Kepler equation, with a bracket for eccentric orbits.
// Refuse the step without changing state if an atmospheric or ground crossing
// is possible. The caller then resolves drag and contacts at physics rate.
inline bool Advance(glm::dvec3& position,glm::dvec3& velocity,double mu,double seconds,double safeRadius){
    const double r=glm::length(position);
    if(!(r>safeRadius && safeRadius>0 && mu>0 && seconds>0))return false;
    const double circular=std::sqrt(mu/r);
    const auto up=position/r,v=velocity/circular;
    const double radial=glm::dot(up,v),alpha=2.-glm::dot(v,v);
    double t=seconds*circular/r;
    // The inward radial acceleration is bounded by gravity at safeRadius.
    // For longer steps, also allow an entire conic above the boundary.
    const double floor=safeRadius/r;
    if(1.+t*(radial-.5*t/(floor*floor))<=floor){
        if(Measure(position,velocity,mu,safeRadius).periapsis<=0)return false;
        if(alpha>0)t=std::fmod(t,2.*std::numbers::pi/(alpha*std::sqrt(alpha)));
    }
    if(t==0)return true;
    double lo=0.,hi=std::numeric_limits<double>::infinity(),x=t;
    if(alpha<0)x=std::asinh(t*std::sqrt(-alpha))/std::sqrt(-alpha);
    else if(t>1.)x=std::max(alpha*t,std::cbrt(6.*t));
    for(int i=0;i<48;++i){
        double c,s;
        Stumpff(alpha*x*x,c,s);
        const double x2c=x*x*c,x3s=x*x*x*s;
        const double residual=x+radial*x2c+(1.-alpha)*x3s-t;
        const double derivative=1.+radial*(x-alpha*x3s)+(1.-alpha)*x2c;
        // An inbound hyperbola can have large cancelling terms before periapsis.
        const double scale=t+x+std::abs(radial*x2c)+std::abs((1.-alpha)*x3s);
        if(std::isfinite(scale) && std::abs(residual)<=8.*std::numeric_limits<double>::epsilon()*scale){
            // Lagrange f, g, f-dot and g-dot in the original orbital plane.
            const auto next=up*(1.-x2c)+v*(t-x3s);
            const double distance=glm::length(next);
            if(!(distance>floor && std::isfinite(distance)))return false;
            position=next*r;
            velocity=(v+((alpha*x3s-x)*up-x2c*v)/distance)*circular;
            return true;
        }
        if(residual<0)lo=x;else hi=x;
        const double trial=x-residual/derivative;
        // Bound the search before we have an upper bracket. A full Newton
        // step on a fast inbound trajectory can jump far past periapsis.
        if(!std::isfinite(hi))x=std::min(2.*x,trial);
        else x=trial>lo && trial<hi?trial:.5*(lo+hi);
    }
    return false;
}
}
