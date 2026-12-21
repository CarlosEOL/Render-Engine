#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <array>
#include <cmath>

// Metres in the stationary hub frame. The two lifts use the same clock
// for the platforms, doors, walking surface and third-person camera.
namespace HubLift {
using P=glm::dvec2;
using V=glm::dvec3;
inline constexpr int central=0,express=1;
inline constexpr double main=0.,promenade=8.,command=16.,crown=81.,roomRadius=20.;
inline constexpr P centres[]={{0,0},{11,0}};
inline constexpr double radii[]={5.,2.65},gates[]={1.60,1.20};
inline constexpr std::array<P,2> desks{{{-3.6,-8.3},{3.6,-8.3}}};
inline constexpr double clearance=1.65;
inline constexpr double diagonal=4.25*.7071067811865475244;
inline constexpr std::array<P,5> pots{{{0,0},{diagonal,diagonal},{-diagonal,diagonal},
                                       {-diagonal,-diagonal},{diagonal,-diagonal}}};
inline constexpr double PotRadius(int index){return index?.53:.84;}
inline constexpr double Height(int floor){
    return floor==3?crown:floor==2?command:floor==1?promenade:main;
}
inline constexpr int Floor(double y){
    return y<(main+promenade)*.5?0:y<(promenade+command)*.5?1:y<(command+crown)*.5?2:3;
}
inline constexpr bool Serves(int car,int floor){
    return car==central?floor>=0 && floor<=2:floor==2 || floor==3;
}
struct State {
    double y;
    int floor; // -1 while moving
    double open;
};
inline State Sample(int car,double seconds){
    constexpr int stops[]={0,1,2,1};
    constexpr double gateTime=.75;
    const double hold=car==central?6.:7.,leg=car==central?11.:22.;
    // Both routes repeat every 44 seconds. Offset the closing phase so
    // time zero starts with the lower gates already fully open.
    double t=std::fmod(seconds,44.)+gateTime;
    if(t<0)t+=44.;
    if(t>=44.)t-=44.;
    const int index=int(t/leg);
    t-=index*leg;
    const int from=car==central?stops[index]:2+index;
    const int to=car==central?stops[(index+1)%4]:3-index;
    if(t<hold)return {Height(from),from,glm::smoothstep(0.,gateTime,std::min(t,hold-t))};
    // Zero velocity and acceleration on arrival and departure.
    const double u=(t-hold)/(leg-hold),blend=u*u*u*(10.+u*(6.*u-15.));
    return {Height(from)+(Height(to)-Height(from))*blend,-1,0.};
}

namespace detail {
inline constexpr double shoulder=.46,inner=.49,outer=.62,wall=roomRadius-.20;
inline P Direction(P p,double r){return r>1.e-9?p/r:P(0,1);}
inline double Gap(P local,int car,const State& lift,int floor){
    if(floor<0 || lift.floor!=floor)return 0.;
    return std::max(0.,gates[car]*lift.open-std::min(std::abs(local.x),std::abs(local.y)));
}
inline void Plants(P& p){
    for(int i=0;i<int(pots.size());++i){
        const P d=p-pots[i];
        const double r=glm::length(d),keep=PotRadius(i)+shoulder;
        if(r>=keep)continue;
        p=pots[i]+keep*Direction(d,r);
        // At the four outside planters, the clearances for the pot and the
        // handrail overlap. Slide to their nearest intersection in the aisle.
        constexpr double rim=radii[central]-inner;
        if(i && glm::dot(p,p)>rim*rim){
            const P axis=glm::normalize(pots[i]),side(-axis.y,axis.x);
            const double a=(rim*rim+glm::dot(pots[i],pots[i])-keep*keep)/(2.*glm::length(pots[i]));
            p=a*axis+std::copysign(std::sqrt(rim*rim-a*a),glm::dot(side,d))*side;
        }
    }
}
}

// car is -1 on a landing. The side of the sill crossed by the player's
// centre determines which surface retains them when the gates close.
inline V Walk(V feet,P delta,double seconds,int& car){
    const State lifts[]={Sample(central,seconds),Sample(express,seconds)};
    int floor=car<0?Floor(feet.y):lifts[car].floor;
    P p(feet.x,feet.z);
    const int steps=std::max(1,int(std::ceil(glm::length(delta)/.18)));
    delta/=double(steps);
    for(int step=0;step<steps;++step){
        p+=delta;
        for(int id:{central,express}){
            if(car<0?!Serves(id,floor):car!=id)continue;
            const auto d=p-centres[id];
            const double r=glm::length(d),rim=radii[id];
            if(r>rim+detail::outer && car<0)continue;
            const auto gap=detail::Gap(d,id,lifts[id],floor);
            if(gap>=detail::shoulder){
                car=r<rim?id:-1;
                continue;
            }
            // Round the four gate corners. As the gates retract or close,
            // progressively return a straddling suit to its own side.
            const double ratio=gap/detail::shoulder;
            const double edge=rim+(car==id?-detail::inner:detail::outer)*std::sqrt(1.-ratio*ratio);
            if(car==id?r>edge:r<edge)p=centres[id]+detail::Direction(d,r)*edge;
        }
        if(car==central)detail::Plants(p);
        if(car>=0 || floor==0)continue;
        if(floor==2)for(const auto& desk:desks){
            const P d=p-desk;
            const double r=glm::length(d);
            if(r<clearance)p=desk+clearance*detail::Direction(d,r);
        }
        const double r=glm::length(p);
        if(r>detail::wall-detail::shoulder)p*=(detail::wall-detail::shoulder)/r;
    }
    return {p.x,car>=0?lifts[car].y:Height(floor),p.y};
}

inline double Camera(V pelvis,V boom,double seconds,int car){
    const State lifts[]={Sample(central,seconds),Sample(express,seconds)};
    const int floor=car<0?Floor(pelvis.y):lifts[car].floor;
    const auto base=car<0?Height(floor):lifts[car].y;
    const auto eye=pelvis.y+.78-base;
    double reach=1.;
    if(boom.y<0)reach=std::min(reach,(eye-.22)/-boom.y);
    if(boom.y>0 && floor>=0)reach=std::min(reach,((floor==0?6.70:5.45)-eye)/boom.y);
    reach=std::max(0.,reach);
    // Sweep the whole camera arm. This also catches a ray entering an
    // open gate but hitting the far rail or the central flower bowl.
    constexpr double margin=.18;
    const P start(pelvis.x,pelvis.z),arm(boom.x,boom.z);
    const int steps=std::max(1,int(std::ceil(glm::length(arm)*reach/.10)));
    auto blocked=[&](P p){
        if(floor>0 && glm::length(p)>detail::wall-margin)return true;
        if(floor==2)for(auto desk:desks)if(glm::distance(p,desk)<1.48)return true;
        for(int id:{central,express}){
            if(!Serves(id,floor) && car!=id)continue;
            const P d=p-centres[id];
            const double offset=glm::length(d)-radii[id];
            if(offset>=-margin && offset<=margin+.12 && detail::Gap(d,id,lifts[id],floor)<margin)return true;
        }
        if(car==central || (floor>=0 && floor==lifts[central].floor))
            for(int i=0;i<int(pots.size());++i)if(glm::distance(p,pots[i])<PotRadius(i)+margin)return true;
        return false;
    };
    for(int i=1;i<=steps;++i)
        if(blocked(start+arm*(reach*i/steps)))return reach*(i-1)/steps;
    return reach;
}
}
