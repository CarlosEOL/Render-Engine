#include "SystemFlight.h"
#include "Astronomy.h"
#include "GalacticCore.h"
#include <algorithm>
#include <chrono>
#include <cmath>

void SystemLoader::Request(int system,std::string name,double seconds){
    target=system;
    targetName=std::move(name);
    epoch=seconds;
    queued=true;
    if(!job.valid())Launch();
}

void SystemLoader::Launch(){
    job=std::async(std::launch::async,[id=target,name=targetName,time=epoch]{
        // A private CPU instance. Never touch the camera, mutable universe
        // streamer, live scene, or either renderer's device on this thread.
        auto model=std::make_unique<StarSystem>();
        if(id==-2)model->LoadSolarSystem();
        else if(GalacticCores::IsCore(id))model->LoadCore(id);
        else model->Generate(id,name);
        model->PrepareArrival(time);
        return model;
    });
    queued=false;
}

std::unique_ptr<StarSystem> SystemLoader::Poll(){
    if(!job.valid() || job.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return {};
    if(!queued)return job.get();
    // Discard the previous result (including any stale exception).
    job={};
    Launch();
    return {};
}

namespace {
glm::quat View(glm::vec3 forward,glm::vec3 up){
    forward=glm::normalize(forward);
    if(glm::length(glm::cross(forward,up))<1e-4f)
        up=std::abs(forward.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0);
    auto right=glm::normalize(glm::cross(forward,up));
    return glm::normalize(glm::quat_cast(glm::mat3(right,glm::cross(right,forward),-forward)));
}

// Exponential departure / approach over many orders of magnitude. Unit
// derivative at u=1 matches the linear cruise section on both sides.
double Ramp(double u,double k){
    // Some initial velocity makes even very long departures visible on
    // the first frame. Blend back to zero velocity at the arrival end.
    return std::expm1(k*u*(.8+.4*u-.2*u*u))*std::exp(-k)/k;
}
constexpr double rampTime=.36,cruiseTime=1-2*rampTime;

// Symmetric warp bubble. Its coordinate speed grows exponentially to
// span interstellar distances without skipping the departure orbit. Set
// x(0)=x'(0)=x''(0)=0, x'(1)=1 and x''(1)=0 to join constant cruise
// speed with no impulse. For k=0 this integrates a smoothstep velocity.
constexpr double spool=.30,coast=1.-2.*spool;
struct WarpRamp {
    double k,c,n;
    explicit WarpRamp(double rate):k(rate),c(.5*(k+3.-3./(k+3.))),n(k+3.-c){}
    double Path(double u)const{
        return std::exp(k*(u-1.))*u*u*u*(1.+c*(1.-u))/n;
    }
    double Speed(double u)const{
        return std::exp(k*(u-1.))*u*u*((3.+k*u)*(1.+c*(1.-u))-c*u)/n;
    }
    double Length()const{return coast+2.*spool/n;}
};
}

void SystemFlight::Plan(glm::vec3 front,glm::vec3 up,double launchScale,double driveMps2){
    initialView=View(front,up);
    viewUp=initialView*glm::vec3(0,1,0);
    scale=std::max(1e-12,launchScale);
    remainingAu=glm::length((toAnchor-fromAnchor)+(initialFocus+offset-start));
    if(drive==Drive::FTL){
        // Fictional metric expansion, not proper acceleration of the crew.
        // Thrust per loaded mass sets the time to stretch a reference
        // distance. Each successive e-fold of range costs another cycle.
        const double authority=std::isfinite(driveMps2)?glm::clamp(driveMps2,5.,300.):75.;
        const double cycle=std::sqrt(75./authority);
        warpDistance=remainingAu;
        const double localScale=std::min(scale,Astronomy::earthRadiusAu);
        const double approach=glm::length(offset);
        warpRate=std::log1p(warpDistance/std::min(localScale,approach>0?approach:localScale));
        duration=cycle*(9.+2.2*std::log1p(warpDistance/Astronomy::earthRadiusAu));
    }else{
        duration=glm::clamp(2.3+.58*std::log10(1+remainingAu),2.3,10.);
        acceleration=std::max(1.,std::log1p(remainingAu/scale));
        braking=std::max(1.,std::log1p(remainingAu/std::max(1e-12,glm::length(offset))));
    }
    active=true;
    elapsed=0;pace=1;
}

void SystemFlight::FollowLaunch(glm::dvec3 center,double fraction){
    // Carry the launch point with its moving planet until clear of its
    // atmosphere, then ease out of that reference frame before handoff.
    start+=(center-launchCenter)*(1.-glm::smoothstep(.12,.28,fraction));
    launchCenter=center;
}

double SystemFlight::WarpEnvelope()const{
    if(!active || drive!=Drive::FTL || duration<=0)return 0;
    const double t=elapsed/duration;
    return glm::smoothstep(0.,spool,std::min(t,1.-t));
}

double SystemFlight::WarpSpeedAu()const{
    if(!active || drive!=Drive::FTL || duration<=0)return 0;
    const double t=elapsed/duration;
    const WarpRamp ramp(warpRate);
    const double u=std::min(t,1.-t)/spool;
    const double rate=u>=1.?1.:std::min(1.,ramp.Speed(u)); // Bound roundoff at the join.
    return warpDistance*rate*pace/(duration*ramp.Length());
}

double SystemFlight::Advance(double seconds,bool ready){
    const double dt=glm::clamp(seconds,0.,.1);
    // Keep travelling in the departure frame while a slow destination loads.
    // Reserve the final approach for the destination's high precision frame.
    const double limit=ready?1.:1.-glm::smoothstep(.38,.84,elapsed/duration);
    pace=std::min(limit,pace+dt*2.);
    elapsed=std::min(duration,elapsed+dt*pace);
    return elapsed/duration;
}

SystemFlight::Sample SystemFlight::Evaluate(double fraction,bool destinationFrame,glm::dvec3 focus) const {
    double t=glm::clamp(fraction,0.,1.);
    double travelled,remaining;
    if(drive==Drive::FTL){
        // Evaluate the nearer endpoint directly to preserve local metres
        // even when subtracting the remaining fraction from one would round.
        const WarpRamp ramp(warpRate);
        const double edge=std::min(t,1.-t);
        const double part=(edge<spool?spool*ramp.Path(edge/spool):spool/ramp.n+edge-spool)/ramp.Length();
        travelled=t<=.5?part:1.-part;
        remaining=t<=.5?1.-part:part;
    }else{
        const double left=rampTime*Ramp(1,acceleration),right=rampTime*Ramp(1,braking);
        const double total=left+cruiseTime+right;
        if(t<rampTime){
            travelled=rampTime*Ramp(t/rampTime,acceleration)/total;
            remaining=1-travelled;
        }else if(t>1-rampTime){
            const double u=(1-t)/rampTime;
            remaining=rampTime*Ramp(u,braking)*glm::smoothstep(0.,.28,u)/total;
            travelled=1-remaining;
        }else{
            travelled=(left+t-rampTime)/total;
            remaining=1-travelled;
        }
    }
    auto delta=(toAnchor-fromAnchor)+(focus+offset-start);
    double distance=glm::length(delta);
    auto lift=departureLift*(-std::expm1(-travelled*distance/scale)*remaining*remaining);
    auto local=destinationFrame?focus+offset-delta*remaining:start+delta*travelled;
    auto aim=delta*remaining-offset-lift;
    auto target=glm::length(aim)>1e-14?View(glm::vec3(glm::normalize(aim)),viewUp):initialView;
    auto view=glm::slerp(initialView,target,float(glm::smoothstep(0.,std::min(.22,.88/duration),t)));
    return {local+lift,view*glm::vec3(0,0,-1),view*glm::vec3(0,1,0),distance*remaining};
}
