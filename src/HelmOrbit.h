#pragma once
#include "KeplerCoast.h"
#include <array>

// A forward coast in the same nonrotating SI frame as ExplorerFlight.
// It describes the current orbit, without predicting future thrust or drag.
namespace HelmOrbit {
enum class Status { Unavailable, Landed, Impact, Aerobraking, Orbit, Flyby, Escape };
struct Arc {
    static constexpr int segments=96;
    KeplerCoast::Elements elements{};
    glm::dvec3 normal{};
    std::array<glm::dvec3,segments+1> points{};
    std::array<double,segments+1> seconds{};
    double extent=0;
    int count=0;
    bool closed=false;
    Status status=Status::Unavailable;
    const char* Label()const{
        switch(status){
            case Status::Landed:return "SURFACE";
            case Status::Impact:return "SUBORBITAL";
            case Status::Aerobraking:return "AEROBRAKING";
            case Status::Orbit:return "IN ORBIT";
            case Status::Flyby:return "FLYBY";
            case Status::Escape:return "ESCAPE";
            default:return "NO ORBIT";
        }
    }
};

inline Arc Predict(glm::dvec3 position,glm::dvec3 velocity,double mu,double radius,
                   bool grounded=false,double atmosphereHeight=0.){
    const double r=glm::length(position);
    if(!(r>0 && mu>0 && radius>=0 && atmosphereHeight>=0 && std::isfinite(r) &&
         std::isfinite(mu) && std::isfinite(radius+atmosphereHeight) &&
         std::isfinite(glm::dot(velocity,velocity))))return {};
    Arc arc;
    arc.extent=r;
    arc.points[0]=position;
    arc.count=1;
    if(grounded || r<=radius){
        arc.status=Status::Landed;
        return arc;
    }
    const double circular=std::sqrt(mu/r),timeUnit=r/circular;
    if(!(timeUnit>0 && std::isfinite(timeUnit)))return {};
    const glm::dvec3 up=position/r,v=velocity/circular,h=glm::cross(up,v);
    const double radial=glm::dot(up,v),momentum=glm::length(h);
    if(momentum>1.e-12)arc.normal=h/momentum;
    arc.elements=KeplerCoast::Measure(position,velocity,mu,radius);
    const double e=arc.elements.eccentricity;
    if(!std::isfinite(e) || !std::isfinite(arc.elements.periapsis))return {};
    double alpha=2.-glm::dot(v,v);
    // Roundoff in the escape speed can otherwise produce a spurious ellipse
    // with an arbitrarily long period.
    if(std::abs(alpha)<1.e-13){
        alpha=0;
        arc.elements.apoapsis=std::numeric_limits<double>::infinity();
        arc.elements.period=0;
    }
    // Tangential motion in an inclined frame can have a tiny signed radial
    // residual. Avoid flickering between flyby and escape at periapsis.
    const bool inbound=radial< -1.e-12*std::max(1.,momentum);
    const bool returning=alpha>0 || inbound;
    const bool impact=returning && arc.elements.periapsis<=0.;
    if(impact)arc.status=Status::Impact;
    else if(atmosphereHeight>0 && (r-radius<atmosphereHeight ||
            (returning && arc.elements.periapsis<atmosphereHeight)))arc.status=Status::Aerobraking;
    else if(alpha>0)arc.status=Status::Orbit;
    else arc.status=inbound?Status::Flyby:Status::Escape;

    // Parameterize by universal anomaly so radial trajectories need no
    // invented orbital plane. Clip long departures at six present radii.
    constexpr double limit=6.;
    const bool clipped=alpha<=0 || (1.+e)>limit*alpha;
    const bool contact=impact && (radial<=0 || !clipped);
    const double k=std::sqrt(std::abs(alpha));
    arc.closed=!clipped && !impact;
    double end;
    if(arc.closed)end=2.*std::numbers::pi/k;
    else{
        // Signed anomaly to periapsis, then the inbound radius crossing
        // for contact or the outbound crossing for the display boundary.
        const double q=momentum*momentum/(1.+e);
        const double distance=std::sqrt(std::max(0.,((contact?radius/r:limit)-q)/(2.*e)));
        const double side=contact?-1.:1.;
        if(alpha>0){
            double angle=std::atan2(-radial*k,1.-alpha)+side*2.*std::asin(std::min(1.,k*distance));
            if(angle<0)angle+=2.*std::numbers::pi;
            end=angle/k;
        }else if(alpha<0){
            end=(std::asinh(-radial*k/e)+side*2.*std::asinh(k*distance))/k;
        }else end=-radial+side*2.*distance;
    }
    if(!(end>0 && std::isfinite(end)))return {};
    // The universal Kepler equation gives time directly at each sample.
    // No per-vertex root search or accumulated integration error.
    for(int i=1;i<=Arc::segments;++i){
        const double x=end*i/Arc::segments;
        double c,s;
        KeplerCoast::Stumpff(alpha*x*x,c,s);
        const double x2c=x*x*c,x3s=x*x*x*s;
        const double time=(x+radial*x2c+(1.-alpha)*x3s)*timeUnit;
        auto point=(up*(1.-x2c)+v*(x+radial*x2c-alpha*x3s))*r;
        // Pin the analytic endpoint. Fast, nearly head-on approaches from
        // far away can lose a few digits subtracting large position terms.
        if(i==Arc::segments){
            if(arc.closed)point=position;
            else if(contact && radius==0)point={};
            else point=glm::normalize(point)*(contact?radius:limit*r);
        }
        const double length=glm::length(point);
        if(!(std::isfinite(length) && std::isfinite(time) && time>arc.seconds[i-1]))return {};
        arc.extent=std::max(arc.extent,length);
        arc.points[i]=point;
        arc.seconds[i]=time;
    }
    arc.count=Arc::segments+1;
    return arc;
}
}
