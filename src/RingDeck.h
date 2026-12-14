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
    glm::mat3 Frame()const{
        if(!aboard)return glm::mat3(1);
        const float a=drive.Angle()+arc/RingDrive::radius;
        const glm::vec3 axis(0,1,0),up(-std::cos(a),0,-std::sin(a));
        return {axis,up,glm::cross(axis,up)};
    }
    glm::vec3 Point(float height)const{
        return glm::vec3(0,RingDrive::axisHeight+lane,0)-Frame()[1]*(RingDrive::radius-height);
    }
    glm::vec2 Move(glm::vec2 delta){
        const float old=lane;
        lane=glm::clamp(lane+delta.x,-1.12f,1.12f);
        arc=std::remainder(arc+delta.y,circumference);
        return {lane-old,delta.y};
    }
};
