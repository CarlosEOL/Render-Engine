#pragma once
#include "AstronautMesh.h"
#include <array>
#include <functional>

// Metres in a planet-fixed tangent frame. Horizontal positions are relative
// to the explorer, vertical positions are elevations above the planet datum.
class SuitPhysics {
public:
    using Floor=std::function<float(glm::vec2)>;
    using Pose=std::array<glm::mat4,AstronautMesh::JointCount>;
    struct Foot {
        glm::vec2 offset{},forward{0,1};
        glm::vec3 normal{0,1,0};
        float height=0;
        bool planted=false;
    };
    // forward is the view's horizontal direction, input is right/forward.
    glm::vec2 Advance(float seconds,glm::vec2 input,glm::vec2 forward,bool run,
                      float gravity,float immersion,const Floor& floor);
    void Jump();
    Pose Bones(float swim,float phase,float effort,float divePitch) const;
    const Foot& Boot(int side) const {return feet[side];}
    bool Airborne() const {return airborne;}
    float Height() const {return pelvis;}
    float VerticalSpeed() const {return verticalSpeed;}
    glm::vec2 Velocity() const {return velocity;}
private:
    struct Motor {
        float angle=0,rate=0;
        void Drive(float target,float acceleration,float frequency,float dt);
    };
    static Foot Probe(glm::vec2 offset,glm::vec2 forward,const Floor& floor);
    void Integrate(float dt,glm::vec2 desired,bool run,float gravity,float immersion,const Floor& floor);
    void Gait(float dt,float gravity,float run,const Floor& floor);
    float SupportHeight() const;
    glm::mat4 BodyAxes(float weight) const;
    void Balance(float dt,float gravity,glm::vec2 acceleration,float run,float immersion);
    Foot feet[2],liftOff;
    int swing=-1,next=0;
    float stride=0,duration=0,clearance=0;
    glm::vec2 heading{0,1},velocity{};
    float pelvis=0,verticalSpeed=0,impact=0;
    bool initialized=false,airborne=false,jumpRequested=false;
    Motor pitch,roll,twist,neck,shoulders[2],elbows[2],spread;
};
