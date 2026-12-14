#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdint>

// Rotor state in the hull snapshot. One turn uses the full 16-bit range.
// Keep the pressure deck, controls and docking collar in the stationary frame.
struct RingDrive {
    static constexpr float radius=27.f,axisHeight=9.1f,earthG=9.80665f;
    static constexpr float turn=glm::two_pi<float>();
    std::uint16_t phase=0,rate=65535,off=0;
    float Angle()const{return phase*(turn/65536.f);}
    float Speed()const{return rate/65535.f*std::sqrt(earthG/radius);}
    float Gravity(float height=0)const{return Speed()*Speed()*(radius-height);}
    void Advance(float dt){
        if(!(dt>0))return;
        const float before=Speed();
        const int change=int(std::lround(glm::min(dt/8.f,1.f)*65535));
        rate=std::uint16_t(glm::clamp(int(rate)+(off?-change:change),0,65535));
        phase=std::uint16_t(phase+std::lround(.5f*(before+Speed())*dt*(65536.f/turn)));
    }
    glm::mat3 Rotation()const{return glm::mat3(glm::rotate(glm::mat4(1),-Angle(),glm::vec3(0,1,0)));}
    static bool InRing(glm::vec3 crew){
        const float r=glm::length(glm::vec2(crew.x,crew.z));
        return r>radius-3.25f && r<radius && std::abs(crew.y-axisHeight)<1.8f;
    }
};
static_assert(sizeof(RingDrive)==6);

struct RingDeck {
    RingDrive drive;
    bool aboard=false;
    float arc=0,lane=0;
    static constexpr float circumference=RingDrive::turn*RingDrive::radius;
    bool AtTransfer()const{return std::abs(arc)<1.6f;}
    // The car climbs the stationary axis, turns in the hub, then follows
    // the rotating spoke. Only the hub can safely change reference frames.
    static constexpr float padZ=-2.86f,approach=2.4f,hub=approach+4.8f,
        coupled=hub+4.f,duration=coupled+9.f,hip=.88f;
    bool riding=false;
    glm::vec3 car{};
    glm::mat3 carFrame{1};
    float yaw=0,previousAngle=0,roll=0;
    glm::mat3 DeckFrame()const{
        if(!aboard)return glm::mat3(1);
        const float a=drive.Angle()+arc/RingDrive::radius;
        const glm::vec3 axis(0,1,0),up(-std::cos(a),0,-std::sin(a));
        return {axis,up,glm::cross(axis,up)};
    }
    glm::mat3 Frame()const{return riding?carFrame:DeckFrame();}
    glm::vec3 Point(float height)const{
        if(riding)return car+carFrame[1]*(height-hip);
        return glm::vec3(0,RingDrive::axisHeight+lane,0)-Frame()[1]*(RingDrive::radius-height);
    }
    static glm::mat3 CarAxes(float angle,float tilt){
        auto axes=glm::rotate(glm::mat4(1),-angle,glm::vec3(0,1,0));
        return glm::mat3(glm::rotate(axes,tilt*glm::half_pi<float>(),glm::vec3(0,0,1)));
    }
    void Ride(float time,float deck){
        const float angle=drive.Angle();
        // Unwrap the phase at the swivel so crossing zero cannot reverse the car.
        if(!riding || time<=hub || time>=coupled)
            yaw=std::remainder(angle,RingDrive::turn);
        else yaw+=std::remainder(angle-previousAngle,RingDrive::turn);
        previousAngle=angle;
        riding=true;
        roll=glm::smoothstep(hub,coupled,time);
        carFrame=CarAxes(roll*yaw,roll);
        const float y=glm::mix(deck+hip,RingDrive::axisHeight,glm::smoothstep(approach,hub,time));
        const float radius=(RingDrive::radius-hip)*glm::smoothstep(coupled,duration,time);
        car=glm::vec3(0,y,0)-radius*carFrame[1];
    }
    glm::vec2 Move(glm::vec2 delta){
        const float old=lane;
        lane=glm::clamp(lane+delta.x,-1.12f,1.12f);
        arc=std::remainder(arc+delta.y,circumference);
        return {lane-old,delta.y};
    }
};
