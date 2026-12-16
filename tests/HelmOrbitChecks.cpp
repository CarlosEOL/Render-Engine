#include "HelmOrbit.h"
#include <iostream>
#include <stdexcept>

namespace {
using V=glm::dvec3;
using HelmOrbit::Predict;
using HelmOrbit::Status;
void check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

void verify(const HelmOrbit::Arc& arc,V start,double radius){
    check(arc.count==HelmOrbit::Arc::segments+1 && arc.points[0]==start && arc.seconds[0]==0.,
          "trajectory must begin at the current position");
    for(int i=1;i<arc.count;++i){
        const double r=glm::length(arc.points[i]);
        check(std::isfinite(arc.seconds[i]) && arc.seconds[i]>arc.seconds[i-1],"nonmonotone elapsed time");
        check(r>=radius*(1.-1.e-10) && r<=arc.extent,"invalid map extent or subterranean point");
        check(std::abs(glm::dot(arc.normal,arc.points[i]))<=1.e-10*r,"out of plane");
    }
}

void coast(V p,V v,double mu,double radius,Status status){
    const auto arc=Predict(p,v,mu,radius);
    verify(arc,p,radius);
    check(arc.status==status,"wrong orbit status");
    for(int i=8;i<arc.count;i+=8){
        auto position=p,velocity=v;
        check(KeplerCoast::Advance(position,velocity,mu,arc.seconds[i],radius*.99),"coast refused");
        check(glm::distance(position,arc.points[i])<1.e-9*arc.extent,"prediction disagrees with flight");
    }
}
}

void CheckHelmOrbit(){
    constexpr double earth=6371000.,low=earth+400000.,high=earth+3700000.,mu=3.986004418e14;
    const V r(low,0,0),tangent=glm::normalize(V(0,1,2));
    const double speed=std::sqrt(mu/low);
    auto circle=Predict(r,tangent*speed,mu,earth);
    check(circle.closed && circle.points.back()==r && std::abs(circle.seconds.back()-circle.elements.period)<1.e-8 &&
          glm::distance(circle.points[24],tangent*low)<1.e-6,"inclined circular closure");
    coast(r,tangent*speed,mu,earth,Status::Orbit);
    const V transfer=tangent*(speed*std::sqrt(2.*high/(low+high)));
    auto ellipse=Predict(r,transfer,mu,earth);
    check(std::abs(ellipse.elements.periapsis-400000.)<1.e-6 &&
          std::abs(ellipse.elements.apoapsis-3700000.)<1.e-6 &&
          glm::distance(ellipse.points[48],V(-high,0,0))<1.e-6,"elliptical apsides");
    coast(r,transfer,mu,earth,Status::Orbit);
    check(Predict(r,tangent*speed,mu,earth,false,500000.).status==Status::Aerobraking,"atmosphere crossing");
    check(Predict(r,tangent*speed,mu,earth,true).count==1 &&
          Predict({earth,0,0},{},mu,earth).status==Status::Landed,"grounded ship");
    std::cout<<"Inclined orbit, apsides and atmosphere passed\n";

    constexpr double q=2.;
    const double angle=-std::acos((12./40.-1.)/5.);
    const V incoming(40.*std::cos(angle),40.*std::sin(angle),0.);
    const V flyby=V(-std::sin(angle),5.+std::cos(angle),0.)/std::sqrt(12.);
    coast(incoming,flyby,1.,1.,Status::Flyby);
    coast(incoming,-flyby,1.,1.,Status::Escape);
    for(double alpha:{-1.e-10,0.,1.e-10}){
        const V v(0,std::sqrt((2.-alpha)/q),0);
        const auto open=Predict({q,0,0},v,1.,1.);
        check(!open.closed && std::abs(glm::length(open.points.back())-6.*q)<1.e-9,"escape clipping");
        if(alpha==0)check(std::isinf(open.elements.apoapsis) && open.elements.period==0.,"parabolic elements");
        coast({q,0,0},v,1.,1.,alpha>0?Status::Orbit:Status::Escape);
    }
    std::cout<<"Flyby and both sides of escape speed passed\n";

    const V start(2,0,0);
    for(auto v:{V(0),V(.36,0,0),V(-1.,0,0),V(-1.3,1.e-12,0),V(.2,0,.4),V(-.5,.2,.5)}){
        const auto arc=Predict(start,v,1.,1.);
        verify(arc,start,1.);
        check(!arc.closed && arc.status==Status::Impact && std::abs(glm::length(arc.points.back())-1.)<1.e-10,
              "ballistic trajectory must stop at first contact");
    }
    const auto fall=Predict(start,{},1.,1.);
    check(fall.normal==V(0) && std::abs(fall.seconds.back()-(1.+std::numbers::pi/2.))<1.e-10,"free fall time");
    const auto escape=Predict(start,{1.1,0,0},1.,1.);
    check(escape.status==Status::Escape && escape.elements.periapsis<0,"past impact on outbound escape");
    const auto distant=Predict({80000,0,0},{-12,1.e-9,0},1.,1.);
    verify(distant,{80000,0,0},1.);
    check(std::abs(glm::length(distant.points.back())-1.)<1.e-12,"distant contact radius");
    check(Predict(start,{-1.e-16,1.,0},1.,1.).status==Status::Escape,"tangent escape roundoff");
    check(Predict({}, {},mu,earth).count==0 && Predict(r,{},0.,earth).count==0 &&
          Predict(r,{0,std::numeric_limits<double>::quiet_NaN(),0},mu,earth).count==0,"bad input");
    std::cout<<"Surface cutoff, radial flight, free fall and invalid input passed\n";
}
