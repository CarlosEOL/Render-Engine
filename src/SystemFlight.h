#pragma once
#include "StarSystem.h"
#include <future>
#include <memory>
#include <glm/gtc/quaternion.hpp>

// One outstanding build at a time. A new destination supersedes a pending
// request without destroying a live std::async future on the render thread.
class SystemLoader {
public:
    void Request(int system,std::string name,double seconds);
    std::unique_ptr<StarSystem> Poll();
private:
    void Launch();
    std::future<std::unique_ptr<StarSystem>> job;
    int target=0;
    double epoch=0;
    std::string targetName;
    bool queued=false;
};

struct SystemFlight {
    enum class Drive { Camera, Assisted, FTL };
    Drive drive=Drive::Camera;
    bool Piloted() const {return active && drive!=Drive::Camera;}
    struct Sample {
        glm::dvec3 local;
        glm::vec3 front,up;
        double remainingAu;
    };
    // The same point can be evaluated relative to either system's origin.
    // Never subtract two cosmological positions to recover a local arrival.
    Sample Evaluate(double fraction,bool destinationFrame,glm::dvec3 focus) const;
    void Plan(glm::vec3 front,glm::vec3 up,double launchScale,double driveMps2=75.);
    double Advance(double seconds,bool ready);
    void FollowLaunch(glm::dvec3 center,double fraction);
    double WarpEnvelope() const;
    double WarpSpeedAu() const;
    bool active=false,switched=false;
    int system=0,body=-1;
    std::string name;
    glm::dvec3 fromAnchor{},toAnchor{},start{},initialFocus{},offset{},departureLift{};
    glm::dvec3 launchCenter{};
    double elapsed=0,duration=0,remainingAu=0,arrivalSpeed=0;
private:
    glm::quat initialView{};
    glm::vec3 viewUp{};
    double acceleration=0,braking=0,scale=0,pace=1;
    double warpRate=0,warpDistance=0;
};
