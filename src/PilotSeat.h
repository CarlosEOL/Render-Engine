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
inline constexpr float bankEdge=2.26f;
inline constexpr float turnout=1.45f;
inline glm::mat4 Turn(float yaw){
    return glm::translate(glm::rotate(glm::translate(glm::mat4(1),origin),yaw,{0,1,0}),-origin);
}
inline glm::vec3 Hold(float side,bool back){
    return origin+(back?glm::vec3(side*.308f,1.19f,-.54f):glm::vec3(side*.399f,.817f,.086f));
}
// Shared glass surface of the three canted cockpit displays, in hull metres.
inline constexpr glm::vec3 Screen(int panel,glm::vec2 p,float depth=0){
    return {panel*.625f+p.x,.216f+p.y,2.566f+.44f*p.y-panel*.16f*p.x-depth};
}
inline bool InReach(glm::vec3 p,bool naturalGravity=false){
    // A drifting suit can slide up against either cockpit bank or stop
    // just short of the seat back. Keep the approach ahead of the front row.
    if(naturalGravity && p.z>=.12f && p.z<=rearClearance && std::abs(p.y)<.7f)
        return std::abs(p.x)<=1.2f;
    return std::abs(p.x)<.83f && std::abs(p.y)<2.f && p.z>.29f && p.z<2.2f;
}
inline constexpr glm::vec3 Pivot(float side){return {side*.47f,.096f,2.06f};}
inline constexpr glm::vec3 PalmOffset(float side){return {side*.033f,.124f,-.035f};}
inline bool NearSeat(glm::vec3 crew){
    const auto d=crew-pelvis;
    return glm::dot(d,d)<.12f*.12f;
}
inline glm::vec3 GripHeadOffset(float side){
    return glm::vec3(0,.205f,0)-.011f*glm::normalize(glm::vec3(.69f*side,0,.724f));
}
inline glm::mat3 GripFace(float side){
    const auto z=glm::normalize(Pivot(side)+GripHeadOffset(side)-eye);
    const auto x=glm::normalize(glm::cross(glm::vec3(0,1,0),z));
    return {x,glm::cross(z,x),z};
}
inline constexpr glm::vec3 ThumbPad(float side){return {-.017f*side,.003f,-.054f};}
inline glm::mat4 GripFrame(float side,glm::vec4 sticks){
    const auto axis=glm::clamp(side>0?glm::vec2(sticks):glm::vec2(sticks.z,sticks.w),-1.f,1.f);
    auto frame=glm::translate(glm::mat4(1),Pivot(side));
    frame=glm::rotate(frame,.257f*axis.y,glm::vec3(1,0,0));
    return glm::rotate(frame,-.257f*axis.x,glm::vec3(0,0,1));
}
}
