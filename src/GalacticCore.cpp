#include "GalacticCore.h"
#include "Astronomy.h"
#include "InterstellarWorlds.h"
#include "MilkyWayModel.h"
#include "UniverseCatalog.h"
#include <cmath>
#include <sstream>
#include <iomanip>
#include <random>
#include <stdexcept>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/constants.hpp>
double GalacticCores::Core::RadiusAu() const{return Astronomy::gargantuaHorizonAu*massSolar/1e8;}
double GalacticCores::FlowPeriodSeconds(const Core& core,double radius){
    return glm::two_pi<double>()*(core.RadiusAu()*.5/Astronomy::lightSpeedAu)*(std::pow(2*radius,1.5)+core.spin);
}
double GalacticCores::TonComovingDistanceAu(){
    static const double distance=[](){
    // Flat Planck-2018 LCDM radial comoving distance; not lookback distance.
    constexpr int steps=2048;constexpr double z=2.219,dz=z/steps;
    double sum=0;for(int i=0;i<=steps;++i){double q=1+i*dz;sum+=(i==0 || i==steps?1:i%2?4:2)/std::sqrt(.315*q*q*q+.685);}
    return sum*dz/3*299792.458/67.4*1e6*MilkyWayModel::auPerParsec;
    }();return distance;
}
GalacticCores::Core GalacticCores::Get(int id){
    if(!IsCore(id))throw std::invalid_argument("Unknown galactic core");
    const int index=id-firstId;
    if(index==0){
        const auto frame=glm::dmat3(glm::rotate(glm::dmat4(1),glm::radians(28.0),glm::dvec3(0,0,1))
            *glm::rotate(glm::dmat4(1),glm::radians(58.0),glm::dvec3(1,0,0)));
        return {id,"Sagittarius A*","Supermassive black hole / Milky Way nucleus",MilkyWayModel::CenterAu(),
            MilkyWayModel::centralMassSolar,0,10,.42,1e9,frame,false,true};
    }
    if(index<4){
        const auto galaxy=Universe::GalaxyAt(index);
        std::mt19937_64 rng(Universe::SystemSeed(id));
        const auto unit=[&](){return static_cast<double>(rng()>>11)*0x1.0p-53;};
        const double outer=6+8*unit();
        // Log-uniform brightness spans quiet to active nuclei and stays with the object.
        const double emission=.09*std::pow(24.0,unit());
        const double temperature=5900+2600*unit()+1000*std::sqrt(emission);
        const double spin=.25+.60*unit();
        const double node=glm::two_pi<double>()*unit();
        const double tilt=glm::radians(10+55*unit());
        const auto frame=galaxy.rotation*glm::dmat3(glm::rotate(glm::dmat4(1),node,glm::dvec3(0,1,0))
            *glm::rotate(glm::dmat4(1),tilt-glm::half_pi<double>(),glm::dvec3(1,0,0)));
        constexpr double masses[]={1.4e8,3.2e7,8.5e8};
        return {id,"Galaxy "+std::to_string(index)+" central black hole","Procedural supermassive black hole",
            galaxy.centerAu,masses[index-1],0,outer,emission,temperature,frame,false,false,spin};
    }
    const double ra=glm::radians(187.1040248856),dec=glm::radians(31.4771191632);
    const glm::dvec3 equatorial(std::cos(dec)*std::cos(ra),std::cos(dec)*std::sin(ra),std::sin(dec));
    return {id,"TON 618","Ultramassive black hole / luminous quasar",MilkyWayModel::EquatorialToEngine(equatorial)*TonComovingDistanceAu(),
        4.07e10,2.219,18,4.8,12500,InterstellarWorlds::Orientation(),true};
}
std::string GalacticCores::Information(int id){
    const auto core=Get(id);std::ostringstream out;
    out<<core.name<<"\n"<<core.classification<<"\n\nMass  "<<std::setprecision(5)<<core.massSolar<<" solar\nSchwarzschild radius  "<<core.RadiusAu()<<" AU\n";
    out<<"Modeled emitting radius  "<<core.DiskOuterRadiusAu()<<" AU ("<<core.diskOuterRadii<<" Schwarzschild radii)\n";
    if(core.quasar)out<<"Redshift  "<<core.redshift<<"\nRadial comoving distance  "<<TonComovingDistanceAu()/Astronomy::auPerLightYear/1e9<<" billion ly\nFlat LCDM: H0=67.4, Omega_m=0.315\nVirial mass estimates are uncertain; publications differ.\n\nLocal quasar view: a bright, flared disk with a faint polar outflow.\nSpin, disk orientation and outflow appearance are illustrative.\n";
    else out<<(id==firstId?"Observed Galactic-centre mass and distance; idealized Galactic midplane.\nHot, optically thin, geometrically thick flow\nBroad diffuse outflow; low optical efficiency\nPlasma temperature model: ~1 billion K\nOptical colours and outflow shape are illustrative.\n":"Galaxy and core parameters are seeded illustrative models.\n");
    if(core.hotFlow)out<<"Model rotation period at 3 Schwarzschild radii: "<<std::setprecision(3)<<FlowPeriodSeconds(core)/60<<" minutes\n";
    out<<"\nGPU Kerr lensing; modeled dimensionless spin "<<std::setprecision(2)<<core.spin<<"\nAge: unconstrained\n";
    return out.str();
}
