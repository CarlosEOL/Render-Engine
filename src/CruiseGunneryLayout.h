#pragma once
#include <cmath>
#include <glm/glm.hpp>

// Ship-local metres. The two crew stations drive independent roof optics.
namespace CruiseGunnery {
inline constexpr int firstSeat=47;
inline constexpr float floor=16.55f,chartZ=3.f,step=.14f;
inline constexpr float Radius(int tier){return 3.23f-.39f*tier;}
inline constexpr float Side(int i){return i?-1.f:1.f;}
inline constexpr glm::vec3 Seat(int i){return {Side(i)*4.8f,floor+.60f,10.3f};}
inline constexpr glm::vec3 Stand(int i){return {Side(i)*3.55f,floor,10.15f};}
inline constexpr float Facing(int){return 0.f;}
inline constexpr glm::vec3 Gun(int i){return {Side(i)*6.f,25.15f,9.7f};}
inline float Height(glm::vec2 p){
    const float r=glm::length(p-glm::vec2(0,chartZ));
    for(int tier=2;tier>=0;--tier)if(r<=Radius(tier))return step*(tier+1);
    return 0.f;
}
inline bool Clear(glm::vec2 p){
    p.x=std::abs(p.x);
    constexpr float body=.35f;
    const auto blocks=[&](glm::vec2 center,glm::vec2 half){
        const auto d=glm::max(glm::abs(p-center)-half,glm::vec2(0));
        return glm::dot(d,d)<body*body;
    };
    return glm::length(p-glm::vec2(0,chartZ))>=1.f+body &&
           !blocks({Seat(0).x,Seat(0).z},{.49f,.43f}) &&
           !blocks({4.8f,11.42f},{1.06f,.40f}) &&
           !blocks({7.25f,chartZ},{.51f,2.31f}) &&
           !blocks({6.5f,-8.8f},{1.74f,.58f});
}
}
