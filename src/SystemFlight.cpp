#include "SystemFlight.h"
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
}

void SystemFlight::Plan(glm::vec3 front,glm::vec3 up,double launchScale){
    initialView=View(front,up);
    viewUp=initialView*glm::vec3(0,1,0);
    scale=std::max(1e-12,launchScale);
    remainingAu=glm::length((toAnchor-fromAnchor)+(initialFocus+offset-start));
    duration=glm::clamp(2.3+.58*std::log10(1+remainingAu),2.3,10.);
    acceleration=std::max(1.,std::log1p(remainingAu/scale));
    braking=std::max(1.,std::log1p(remainingAu/std::max(1e-12,glm::length(offset))));
    active=true;
    elapsed=0;pace=1;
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
    double left=rampTime*Ramp(1,acceleration),right=rampTime*Ramp(1,braking);
    double total=left+cruiseTime+right;
    double travelled,remaining;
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
    auto delta=(toAnchor-fromAnchor)+(focus+offset-start);
    double distance=glm::length(delta);
    auto lift=departureLift*(-std::expm1(-travelled*distance/scale)*remaining*remaining);
    auto local=destinationFrame?focus+offset-delta*remaining:start+delta*travelled;
    auto aim=delta*remaining-offset-lift;
    auto target=glm::length(aim)>1e-14?View(glm::vec3(glm::normalize(aim)),viewUp):initialView;
    auto view=glm::slerp(initialView,target,float(glm::smoothstep(0.,std::min(.22,.88/duration),t)));
    return {local+lift,view*glm::vec3(0,0,-1),view*glm::vec3(0,1,0),distance*remaining};
}
