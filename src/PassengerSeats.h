#pragma once
#include <glm/glm.hpp>

namespace PassengerSeats {
inline constexpr int count=4;
inline constexpr float Side(int i){return i%2?1.f:-1.f;}
inline constexpr float Reach(bool upper=false){return upper?1.90f:1.55f;}
inline constexpr glm::vec3 Origin(int i,bool upper=false){
    if(upper)return {(i<2?3.67f:4.42f)*Side(i),8.20f,i<2?2.07f:-3.60f};
    return {1.03f*Side(i),-1.05f,i<2?-2.84f:-.24f};
}
inline constexpr glm::vec3 Pelvis(int i,bool upper=false){
    return Origin(i,upper)+glm::vec3(0,.60f,0);
}
inline constexpr glm::vec3 Facing(int i,bool upper=false){
    return upper?glm::vec3(0,0,1):glm::vec3(-Side(i),0,0);
}
inline constexpr glm::vec3 Stand(int i,bool upper=false){
    const auto seat=Origin(i,upper);
    if(!upper)return {0,seat.y,seat.z};
    // Clear the tea table at the bow and the low table in front of each sofa.
    return {i<2?2.4f*Side(i):seat.x,seat.y,i<2?3.20f:-2.55f};
}
}
