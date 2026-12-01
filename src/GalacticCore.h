#pragma once
#include <glm/glm.hpp>
#include <string>
namespace GalacticCores {
inline constexpr int firstId=1000000,count=5,tonId=firstId+4;
inline bool IsCore(int id){return id>=firstId && id<firstId+count;}
struct Core {
    int id;
    std::string name,classification;
    glm::dvec3 position;
    double massSolar,redshift;
    double diskOuterRadii,emission,temperature;
    glm::dmat3 diskFrame;
    bool quasar=false,hotFlow=false;
    double spin=.8;
    double RadiusAu() const;
    double DiskOuterRadiusAu() const { return RadiusAu()*diskOuterRadii; }
};
Core Get(int id);
std::string Information(int id);
double TonComovingDistanceAu();
double FlowPeriodSeconds(const Core& core,double radiusInSchwarzschildUnits=3);
}
