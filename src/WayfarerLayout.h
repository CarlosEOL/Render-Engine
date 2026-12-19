#pragma once
#include <glm/glm.hpp>
#include <initializer_list>

namespace Wayfarer {
namespace Rooms {
// One half of the ship in deck coordinates. Dimensions include upholstered edges.
struct Footprint {
    float x,z,width,length;
    bool blocks(glm::vec2 p) const {
        auto d=glm::max(glm::abs(p-glm::vec2(x,z))-.5f*glm::vec2(width,length),glm::vec2(0));
        return glm::dot(d,d)<.35f*.35f;
    }
};
inline constexpr Footprint bulkhead{4.79f,-10.125f,6.38f,.25f};
inline constexpr Footprint screen{1.75f,-15.81f,.30f,4.36f};
inline constexpr Footprint jamb{1.75f,-11.11f,.30f,1.72f};
inline constexpr Footprint bed{4.86f,-16.35f,2.12f,2.70f};
inline constexpr float pillowSide=.49f,pillowZ=-17.19f,quilt=.698f+.135f*.5f;
inline constexpr Footprint head{4.86f,-17.49f,4.02f,.92f};
inline constexpr Footprint desk{7.42f,-12.13f,.84f,2.66f};
inline constexpr Footprint counter{4.99f,-9.46f,5.08f,1.08f};
inline constexpr Footprint island{4.55f,-7.18f,4.20f,.94f};
inline constexpr Footprint sofa{4.42f,-3.65f,4.42f,1.11f};
inline constexpr Footprint chaise{6.10f,-1.72f,1.06f,2.75f};
inline constexpr Footprint table{3.97f,-1.48f,2.00f,1.06f};
inline constexpr Footprint bench{3.67f,2.02f,3.25f,1.04f};
inline constexpr Footprint tea{3.42f,3.90f,1.41f,.75f};
}

inline bool CanStand(glm::vec2 p){
    using namespace Rooms;
    p.x=glm::abs(p.x);
    // The two oblique panes follow 5x + 4z = 44, inset along their normals.
    constexpr float inset=.42f+.35f; // Raised window sill plus suit clearance.
    if(p.x>8.f-inset || p.y< -18.f+inset || p.y>6.f-inset ||
       5*p.x+4*p.y>44.f-inset*6.403125f)return false;
    if(p.x<=1.25f)return true;
    for(auto f:{bulkhead,screen,jamb,bed,head,desk,counter,island,sofa,chaise,table,bench,tea})
        if(f.blocks(p))return false;
    // Projecting drawer pulls and the raised brass edge of the island.
    if(Footprint{counter.x,-8.873f,5.08f,.106f}.blocks(p) ||
       Footprint{island.x,-6.70f,4.20f,.04f}.blocks(p))return false;
    return true;
}
}
