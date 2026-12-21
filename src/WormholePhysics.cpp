#include "WormholePhysics.h"
#include "WormholeTransit.h"
#include "Astronomy.h"
#include "InterstellarWorlds.h"
#include <cmath>
#include <limits>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

double WormholePhysics::ThroatRadiusAu() {return ThroatRadiusKm*1000/Astronomy::metresPerAu;}
glm::dvec3 WormholePhysics::GargantuaPosition(double seconds) {
    // Camera sweeps, portal views and nearby suits query the same instant.
    // Physics substeps with distinct times still get their own exact solve.
    static thread_local double at=std::numeric_limits<double>::quiet_NaN();
    static thread_local glm::dvec3 position;
    if(at!=seconds){
        const OrbitalMechanics::Orbit orbit{300.0,.02,.25,1.8,2.3,.4};
        position=InterstellarWorlds::Orientation()*OrbitalMechanics::PositionAtTimeDouble(orbit,Astronomy::gargantuaGravityAu,seconds);
        at=seconds;
    }
    return position;
}
glm::dmat3 WormholePhysics::SaturnToGargantuaRotation() {
    const double c=.36,s=std::sqrt(1-c*c);
    return glm::dmat3(c,0,s,0,1,0,-s,0,c);
}
double WormholePhysics::MassLength() {
    const double b=1+Deformation*Deformation;
    return 1/(b+std::sqrt(b*b-Spin*Spin));
}
double WormholePhysics::SpinLength() {return Spin*MassLength();}
OrbitalMechanics::Orbit WormholePhysics::SaturnOrbit() {
    return {OrbitRadiusKm*1000/Astronomy::metresPerAu,.04,glm::radians(14.0),.65,1.1,.4};
}

namespace {
// The mouth follows a prescribed Kepler orbit. In axes translating with
// that orbit, subtract the acceleration of the origin from the acceleration
// of the traveller. There is no fictional point mass at the throat.
struct MouthField {
    glm::dvec3 centreToMouth; // m
    double mu; // m^3/s^2

    glm::dvec3 Gravity(glm::dvec3 offset)const{
        const auto r=centreToMouth;
        const double r2=glm::dot(r,r);
        // q = |r + offset|^2 / |r|^2 - 1. This form and expm1 retain
        // metre-scale tides even against Gargantua's 300 AU orbit.
        const double q=glm::dot(offset,offset+2.*r)/r2;
        if(q<=-1.)return {};
        const double change=std::expm1(-1.5*std::log1p(q));
        return (-mu/(r2*std::sqrt(r2)))*(offset+(r+offset)*change);
    }
};
MouthField FieldAt(bool solar,double time){
    using namespace Astronomy;
    const double mu=solar ? solarGravityAu*WormholePhysics::SaturnMassEarth*5.97217e24/1.98847e30
                          : gargantuaGravityAu;
    glm::dvec3 offset;
    if(solar){
        const auto p=OrbitalMechanics::PositionAtTimeDouble(WormholePhysics::SaturnOrbit(),mu,time);
        offset={p.x,p.z,-p.y}; // StarSystem's ecliptic axes.
    }else offset=WormholePhysics::GargantuaPosition(time);
    return {offset*metresPerAu,mu*metresPerAu*metresPerAu*metresPerAu};
}
}

void WormholeTransit::AdvanceDrop(glm::dvec3& position,glm::dvec3& velocity,bool solar,double time,double seconds){
    if(!(seconds>0) || !std::isfinite(seconds))return;
    velocity+=FieldAt(solar,time-seconds).Gravity(position)*(.5*seconds);
    position+=velocity*seconds;
    velocity+=FieldAt(solar,time).Gravity(position)*(.5*seconds);
}

bool WormholeTransit::AdvanceNearMouth(ExplorerFlight& ship,bool solar,double time,double seconds,glm::dvec3 thrust){
    if(ship.body!=MouthBody)return false;
    ship.impactSpeed=0;
    if(ship.passage.Active())return true;
    if(!(seconds>0) || !std::isfinite(seconds))return true;
    // Apply the same finite engine and fuel budget as ordinary flight.
    // Assist tracks velocity relative to the moving mouth. With assist off
    // a coasting craft and a released suit follow the same free-fall path.
    const int steps=std::max(1,int(std::ceil(seconds*30.)));
    const double dt=seconds/steps;
    auto field=FieldAt(solar,time-seconds);
    for(int i=1;i<=steps;++i){
        const auto gravity=field.Gravity(ship.position);
        const double limit=ship.AvailableAcceleration(dt);
        const auto drive=ship.stabilizing ? ship.AssistedDrive(-gravity,(ship.requestedVelocity-ship.velocity)*1.65,
                                                              limit,ship.requestedVelocity!=glm::dvec3(0))
                                          : thrust*limit;
        const auto burn=ship.Burn(drive,dt);
        ship.velocity+=gravity*(.5*dt)+burn.first;
        ship.position+=ship.velocity*dt;
        field=FieldAt(solar,time-(steps-i)*dt);
        ship.velocity+=field.Gravity(ship.position)*(.5*dt)+burn.second;
    }
    return true;
}

void WormholeTransit::Transfer(ExplorerFlight& ship,const Crossing& crossing,const glm::dmat3& transform){
    if(ship.body!=MouthBody){
        // Planetary speed targets and launch assists are meaningless here.
        ship.inertial=true;
        ship.stabilizing=ship.boost=ship.braking=ship.launching=false;
        ship.requestedVelocity={};
    }
    ship.body=MouthBody;
    ship.orbitNormal={};
    ship.radius=ship.mu=ship.density=0.;
    ship.position=crossing.position;
    ship.velocity=crossing.velocity;
    ship.angularVelocity=transform*ship.angularVelocity;
    ship.thrustDirection=transform*ship.thrustDirection;
    ship.requestedVelocity=transform*ship.requestedVelocity;
    ship.assist=ExplorerFlight::Assist::Manual;
    ship.landingMode=false;
}

bool WormholeTransit::AdvancePassage(ExplorerFlight& ship,bool solar,double time,double seconds){
    auto& path=ship.passage;
    if(!path.Active() || !(seconds>=0.) || !std::isfinite(seconds))return false;
    const double duration=path.Duration(ship.position,ship.Speed());
    const double remaining=duration*(1.-path.fraction);
    if(seconds<remaining){
        path.fraction+=seconds/duration;
        return false;
    }
    path.fraction=1.;
    const auto rotation=Rotation(solar);
    const auto exit=glm::dvec3(path.Point(ship.position,ship.Speed()));
    path={};
    Transfer(ship,{true,rotation*exit,rotation*ship.velocity},rotation);
    // The last frame can straddle emergence. Integrate the unused time
    // in the destination frame only, including the destination's tides.
    AdvanceNearMouth(ship,!solar,time,seconds-remaining,{});
    return true;
}

bool WormholeTransit::AdvanceUnpiloted(ExplorerFlight& motion,glm::mat3& axes,int& system,double time,double dt){
    const bool solar=system==-2;
    if(!solar && system!=0)return false;
    if(motion.body!=MouthBody)return false;
    if(!motion.passage.Active()){
        const auto start=motion.position;
        AdvanceNearMouth(motion,solar,time,dt,{});
        const auto hit=Intersect(start,motion.position,WormholePhysics::ThroatRadiusKm*1000.);
        if(!hit.half)return true;
        motion.position=hit.entry;
        motion.passage={hit.direction};
        motion.CutThrust();
        dt*=hit.remaining;
    }
    if(AdvancePassage(motion,solar,time,dt)){
        axes=glm::mat3(Rotation(solar))*axes;
        system=solar?0:-2;
    }
    return true;
}

// Both the exterior lens and the ends of the folded passage must see
// the same opening, including when the camera is looking sideways.
const char* WormholePhysics::ApertureShader() {
    return R"(
float whAperture(vec3 ray,vec3 inward){
    return smoothstep(-.8,.8,dot(ray,inward));
}
)";
}

const char* WormholePhysics::RayShaderFunctions() {
    return R"(
// Rotating Damour-Solodukhin metric, throat radius = 1.
// r=1+ell^2/4 covers both exteriors smoothly; g^ell,ell=(r-a^2)/Sigma.
// Integrate on the unit sphere with n and its canonical angular momentum L.
// This avoids Boyer-Lindquist polar-coordinate singularities entirely.
uniform vec2 metricParameters; // M, a
struct WhState {vec3 n;vec3 L;vec2 radial;}; // radial=(ell,p_ell)
WhState whOffset(WhState y,WhState k,float h){
    WhState v;v.n=y.n+h*k.n;v.L=y.L+h*k.L;v.radial=y.radial+h*k.radial;return v;
}
WhState whDerivative(WhState y,float pt) {
    float m=metricParameters.x,a=metricParameters.y,ell=y.radial.x,pell=y.radial.y,z=y.n.z;
    float r=1.0+.25*ell*ell,sigma=r*r+a*a*z*z,delta=r*r-2.0*m*r+a*a;
    float C=(r*r+a*a)*pt+a*y.L.z;
    float N=(r-a*a)*pell*pell+dot(y.L,y.L)+2.0*a*pt*y.L.z+a*a*pt*pt*(1.0-z*z)-C*C/delta;
    float Nr=pell*pell-4.0*r*pt*C/delta+C*C*(2.0*r-2.0*m)/(delta*delta);
    float omega=(a*pt-a*C/delta)/sigma;
    float torque=-a*a*z*(pt*pt*sigma+N)/(sigma*sigma);
    WhState v;
    v.n=cross(y.L/sigma+vec3(0,0,omega),y.n);
    v.L=cross(vec3(0,0,omega),y.L)+cross(vec3(0,0,torque),y.n);
    v.radial=vec2((r-a*a)*pell/sigma,-.25*ell*(Nr*sigma-N*2.0*r)/(sigma*sigma));
    return v;
}
// Returns 1 for the camera's exterior, -1 for the other exterior, 0 if
// unresolved. Exhausting the budget never invents an escaped sky direction.
int whTrace(vec3 camera,vec3 direction,out vec3 escaped) {
    float r=max(length(camera),1.001);
    WhState y;y.n=normalize(camera);
    float m=metricParameters.x,a=metricParameters.y,sigma=r*r+a*a*y.n.z*y.n.z;
    float delta=r*r-2.0*m*r+a*a,A=(r*r+a*a)*(r*r+a*a)-a*a*delta*(1.0-y.n.z*y.n.z);
    vec3 azimuth=cross(vec3(0,0,1),y.n);
    azimuth=dot(azimuth,azimuth)>.00000001?normalize(azimuth):vec3(1,0,0);
    y.L=sqrt(sigma)*cross(y.n,direction)+(sqrt(A/sigma)-sqrt(sigma))*dot(direction,azimuth)*cross(y.n,azimuth);
    // Past-directed local ZAMO tetrad: energy sign matters for frame dragging.
    float pt=sqrt(sigma*delta/A)-2.0*m*a*r/A*y.L.z;
    y.radial=vec2(2.0*sqrt(r-1.0),sqrt(sigma/(r-a*a))*dot(direction,y.n));
    float escapeEll=2.0*sqrt(max(60.0,r*1.5)-1.0);
    int budget=r>60.0?384:320;
    for(int step=0;step<budget;++step) {
        WhState k1=whDerivative(y,pt);
        float h=min(.8,.09*(1.0+abs(y.radial.x)));
        // Telescope views start thousands of throat radii out. Cover the
        // weak-field legs proportionally and keep the local throat steps.
        float radius=1.0+.25*y.radial.x*y.radial.x;
        h+=.16*max(0.0,radius-60.0);
        h=min(h,.12*(1.0+abs(y.radial.x))/max(abs(k1.radial.x),.001));
        h=min(h,.07/max(length(k1.n),1e-7));
        WhState k2=whDerivative(whOffset(y,k1,.5*h),pt);
        WhState k3=whDerivative(whOffset(y,k2,.5*h),pt);
        WhState k4=whDerivative(whOffset(y,k3,h),pt);
        y.n=normalize(y.n+h*(k1.n+2.0*k2.n+2.0*k3.n+k4.n)/6.0);
        y.L+=h*(k1.L+2.0*k2.L+2.0*k3.L+k4.L)/6.0;
        y.radial+=h*(k1.radial+2.0*k2.radial+2.0*k3.radial+k4.radial)/6.0;
        if(any(isnan(y.n)) || any(isinf(y.n)) || any(isnan(y.radial)) || any(isinf(y.radial)))return 0;
        if(abs(y.radial.x)>escapeEll && y.radial.x*y.radial.y>0.0) {
            // At the finite outer sphere retain the transverse direction,
            // rather than treating its radial normal as the final ray.
            WhState tangent=whDerivative(y,pt);
            float rr=1.0+.25*y.radial.x*y.radial.x;
            escaped=normalize(y.n*(.5*y.radial.x*tangent.radial.x)+rr*tangent.n);
            return y.radial.x<0.0?-1:1;
        }
    }
    escaped=direction;return 0;
}
)";
}
