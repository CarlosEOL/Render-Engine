#pragma once
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

// Metres in the shared +Z-facing flight deck. Keep interaction, collision,
// the pilot skeleton and the articulated controls in the same frame.
namespace PilotSeat {
inline constexpr glm::vec3 origin(0,-.775f,1.415f);
inline constexpr glm::vec3 pelvis(0,-.174f,1.47f);
inline constexpr glm::vec3 eye(0,.65f,1.58f);
inline constexpr float stand=.56f;
inline constexpr float rearClearance=.64f;
inline bool InReach(glm::vec3 p){
    return std::abs(p.x)<.83f && std::abs(p.y)<2.f && p.z>.29f && p.z<2.2f;
}
inline constexpr glm::vec3 Pivot(float side){return {side*.47f,.096f,2.06f};}
inline glm::mat4 GripFrame(float side,glm::vec4 sticks){
    const auto axis=glm::clamp(side>0?glm::vec2(sticks):glm::vec2(sticks.z,sticks.w),-1.f,1.f);
    auto frame=glm::translate(glm::mat4(1),Pivot(side));
    frame=glm::rotate(frame,.257f*axis.y,glm::vec3(1,0,0));
    return glm::rotate(frame,-.257f*axis.x,glm::vec3(0,0,1));
}
}
