#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <cmath>

// During transit the hull has a separate coordinate along a folded space.
// The entrance remains the local origin for the crew, cargo and network.
// At fixed transverse impact b, the path is a half circle in (axis,w).
// Thus |xyz|²+w² stays equal to the mouth radius squared, including for
// oblique entries. w is an extra spatial coordinate, not simulation time.
struct WormholePassage {
    glm::dvec3 axis{};
    double fraction=0; // elapsed flight time / total passage time

    bool Active()const{return glm::dot(axis,axis)>.5;}
    double Radius(glm::dvec3 entry)const{return -glm::dot(entry,axis);}

    // Fictional symmetric acceleration along the arc. Solve L/2=v*t+a*t²/2
    // for the first half and mirror it to recover the approach speed on exit.
    static constexpr double acceleration=300000.; // m/s² of the moving geometry
    double Duration(glm::dvec3 entry,double speed)const{
        const double length=glm::pi<double>()*Radius(entry);
        return length>0 ? 2*length/(speed+std::sqrt(speed*speed+acceleration*length)) : 0.;
    }
    double ArcFraction(glm::dvec3 entry,double speed)const{
        const double duration=Duration(entry,speed);
        if(duration==0)return 1.;
        const double t=std::min(fraction,1.-fraction)*duration;
        const double part=t*(speed+.5*acceleration*t)/(glm::pi<double>()*Radius(entry));
        return fraction<=.5?part:1.-part;
    }
    glm::dvec4 Point(glm::dvec3 entry,double speed)const{
        const double angle=glm::pi<double>()*ArcFraction(entry,speed);
        const double radius=Radius(entry);
        return {entry+axis*(radius*(1.-std::cos(angle))),radius*std::sin(angle)};
    }

    // Mouth-frame ships cannot have orbital assist. Use that vector's
    // existing wire slot for a unit direction and normalized clock.
    glm::dvec3 Pack()const{return axis*(.5+.5*fraction);}
    static WormholePassage Unpack(glm::dvec3 packed){
        const double size=glm::length(packed);
        if(!(size>=.5-1.e-8 && size<=1.+1.e-8))return {};
        return {packed/size,glm::clamp(2.*size-1.,0.,1.)};
    }
};
