#pragma once
#include "MeleeMotion.h"
#include <glm/gtc/quaternion.hpp>

// Active joint motors for the held-item layer. All coordinates are local
// to the suit or the view. Camera rotation is never integrated as a force.
struct HeldMotion {
    using V=glm::vec3;
    struct Motor {
        V value{},velocity{};

        // Exact critically damped spring over one step with a fixed target.
        V Drive(V target,float frequency,float dt){
            const V error=value-target;
            const V impulse=(velocity+frequency*error)*dt;
            const float decay=std::exp(-frequency*dt);
            value=target+(error+impulse)*decay;
            velocity=(velocity-frequency*impulse)*decay;
            return value;
        }
    };
    Motor body,primary,secondary,response;
    glm::quat orientation{1,0,0,0};
    V angularRate{};
    float frequency=0,dt=0,weight=0;
    int model=-1;
    bool sampled=false,fresh=true;

    void BeginFrame(float seconds){
        if(!sampled)model=-1;
        sampled=false;
        dt=glm::clamp(seconds,0.f,.1f);
    }

    void Bind(int held,float gravity){
        fresh=model!=held;
        if(fresh){
            model=held;
            primary=secondary=body=response={};
            angularRate={};
        }
        sampled=true;
        const float mass=float(PickupMesh::massKg[held-PickupMesh::first]);
        // Include the inertia of the two forearms, even for light props.
        frequency=std::sqrt(4900.f/(1.6f+mass));
        weight=glm::clamp(mass*gravity/24.f,0.f,1.5f);
    }

    // Track the shortest angular error so a full turn can cross +/- pi.
    glm::mat4 Rotate(const glm::mat4& goal){
        const auto target=glm::normalize(glm::quat_cast(goal));
        if(fresh)orientation=target;
        auto error=orientation*glm::conjugate(target);
        if(error.w<0)error=-error;
        const V axis(error.x,error.y,error.z);
        const float mag=glm::length(axis);
        const V angle=mag>1e-6f?axis*(2.f*std::atan2(mag,error.w)/mag):axis*2.f;
        Motor motor{angle,angularRate};
        const auto delta=motor.Drive(V(0),frequency,dt);
        angularRate=motor.velocity;
        const float size=glm::length(delta);
        orientation=size>1e-6f?glm::normalize(glm::angleAxis(size,delta/size)*target):target;
        return glm::mat4_cast(orientation);
    }

    void DriveClip(PickupMesh::Handling::Frame& frame){
        if(fresh){primary.value=frame.hand;secondary.value=frame.other;}
        frame.hand=primary.Drive(frame.hand,frequency,dt);
        frame.turn=Rotate(frame.turn);
        // A second socket moves rigidly with the artwork. An independent
        // counterbalancing arm has its own inertia.
        if(frame.socket!=0)frame.other=frame.hand+V(frame.turn[2])*frame.socket;
        else if(frame.both)frame.other=secondary.Drive(frame.other,frequency,dt);
        frame.turn[3]+=frame.turn[2]*frame.offset;
    }
};
