#include "WheelTerrain.h"
#include <stdexcept>
#include <iostream>

void CheckWheelTerrain(){
    using V=glm::dvec3;
    const auto check=[](bool ok,const char* message){
        if(!ok)throw std::runtime_error(message);
    };
    constexpr double radius=6371000.,step=25./16.;
    const auto point=[](double x,double y){return glm::normalize(V(x,y,radius));};
    WheelTerrain cache;
    int samples=0;
    double offset=0.;
    const auto flat=[&](V direction){
        ++samples;
        check(std::abs(glm::length(direction)-1.)<1.e-12,"Non-unit terrain sample");
        return radius+offset;
    };
    const auto probe=[&](int system,int planet,unsigned seed,V direction,double datum=6371000.){
        return cache.Sample(system,planet,seed,direction,datum,flat);
    };
    const auto origin=point(0,0);
    check(probe(-2,2,1,origin)==radius,"Initial radius");
    const int first=samples;
    for(int i=0;i<1200;++i)probe(-2,2,1,origin);
    check(first<=3 && samples==first,"Parked vehicle repeatedly queried terrain");
    offset=1.;check(probe(-2,2,2,origin)==radius+offset,"Seed change");
    offset=2.;check(probe(-2,3,2,origin)==radius+offset,"Planet change");
    offset=3.;check(probe(12,3,2,origin)==radius+offset,"System change");
    offset=4.;check(probe(12,3,2,origin,radius+1.)==radius+offset,"Radius change");
    offset=5.;check(probe(12,3,2,-origin,radius+1.)==radius+offset,"Antipodal teleport");
    offset=6.;check(probe(12,3,2,origin,radius+1.)==radius+offset,"Return teleport");
    cache.Reset();
    offset=7.;check(probe(12,3,2,origin,radius+1.)==radius+offset,"Explicit reset");
    for(int i=0;i<3;++i){
        offset+=1.;
        check(probe(0,0,0,origin)==radius+offset,"Moving wave cached as static ground");
    }

    // xy is non-planar inside a square. Both diagonals must match the
    // checkerboard triangle mesh, including cells with negative addresses.
    const auto saddle=[](V d){return radius+d.x*d.y*std::pow(radius/(step*d.z),2);};
    const auto height=[&](double x,double y){
        return cache.Sample(-2,2,1,point(x*step,y*step),radius,saddle)-radius;
    };
    height(0.,0.);
    check(std::abs(height(.8,.29)-.29)<1.e-8,"Even terrain diagonal");
    check(std::abs(height(1.8,.29)-.38)<1.e-8,"Odd terrain diagonal");
    check(std::abs(height(-.2,.2)+.2)<1.e-8,"Negative terrain cell");
    cache.Reset();
    const auto coast=CoastalRelief::sites[0].up;
    double furthest=0.;
    cache.Sample(-2,2,1,coast,radius,[&](V d){
        furthest=std::max(furthest,glm::distance(d,coast)*radius);return radius;
    });
    check(std::abs(furthest-std::sqrt(2.)*25./48.)<1.e-6,"Coastal mesh spacing");

    // Cross a pole and a patch rebase at 26 m/s with six wheels at 120 Hz.
    cache.Reset();
    samples=0;
    const auto slope=[](V d){return radius+120.+radius*(.027*d.x-.11*d.z);};
    const auto terrain=[&](V d){++samples;return slope(d);};
    double error=0.;
    for(int tick=0;tick<4800;++tick){
        const double along=tick*26./120.-520.;
        for(double x:{-1.36,1.36})for(double z:{-1.94,-.22,1.92}){
            const auto d=glm::normalize(V(x,radius,along+z));
            const double actual=cache.Sample(-2,2,1,d,radius,terrain);
            error=std::max(error,std::abs(actual-slope(d)));
        }
    }
    check(error<1.e-4 && samples<4800,"Wheel terrain interpolation or reuse failed");
    std::cout<<"Wheel terrain checks passed, "<<samples<<" terrain queries for 28800 contacts, "
             <<error<<" m maximum slope error\n";
}

#ifdef WHEEL_TERRAIN_STANDALONE
int main(){
    try{CheckWheelTerrain();}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
#endif
