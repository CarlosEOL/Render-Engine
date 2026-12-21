#pragma once
#include <glm/glm.hpp>
#include <cmath>

// Close manoeuvres in the rotating port frame, metres and seconds. The
// controller holds relative attitude and brakes translation on stick release.
struct RangerBerth {
    enum Phase { Latched, Releasing, Flying, Capturing };
    Phase phase=Latched;
    glm::dvec3 offset{},speed{},start{};
    double time=0;
    bool controlled=false;

    bool Toggle(){
        if(phase==Latched){
            controlled=true;phase=Releasing;time=0;
        }else if(phase==Flying && glm::length(offset)<=16 && glm::length(speed)<=2.5){
            phase=Capturing;time=0;start=offset;
        }else return false;
        return true;
    }

    void Advance(glm::dvec3 input,double seconds,double manualPower=1.){
        const double dt=glm::clamp(seconds,0.,.1);
        if(phase==Latched || dt<=0)return;
        const auto old=offset;
        time+=dt;
        if(phase==Releasing){
            offset.z=10.*glm::smoothstep(0.,4.,time);
            if(time>=4.){phase=Flying;speed={};return;}
        }else if(phase==Capturing){
            // Remove lateral error while clear of the rotating module ends.
            offset=glm::mix(start,glm::dvec3(0,0,start.z),glm::smoothstep(0.,3.8,time));
            offset.z*=1.-glm::smoothstep(3.8,9.,time);
            if(time>=9.){phase=Latched;speed={};offset={};return;}
        }else{
            const double power=glm::clamp(manualPower,0.,1.);
            const double demand=glm::length(input);
            // Power limits the manual jets. Releasing the stick or cutting
            // power still engages the port-relative braking controller.
            const bool driving=power>0 && demand>0;
            const auto goal=driving?input*(5./glm::max(1.,demand)):glm::dvec3(0);
            const auto change=goal-speed;
            const double limit=3.5*dt*(driving?power:1.);
            speed+=change*glm::min(1.,limit/glm::max(.0001,glm::length(change)));
            offset+=speed*dt;
            // The launch rail keeps the wings clear. Do not allow either
            // Ranger to enter the other shuttle's half of the flight corridor.
            offset.x=glm::clamp(offset.x,-16.,16.);
            if(old.z<8.)offset={0,0,glm::max(2.,offset.z)};
            else if(glm::length(glm::dvec2(offset))>.02)offset.z=glm::max(8.,offset.z);
        }
        speed=(offset-old)/dt;
    }
};
