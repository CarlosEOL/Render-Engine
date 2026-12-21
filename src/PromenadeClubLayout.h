#pragma once
#include "LuxuryLayout.h"
#include <glm/glm.hpp>

namespace Wayfarer::Club {
inline constexpr glm::vec2 center(0,100.30f),booth(5.40f,center.y);
inline constexpr float radius=3.25f;
inline constexpr Rooms::Footprint console{4.245f,center.y,.89f,3.04f};
inline constexpr Rooms::Footprint speaker{2.62f,97.14f,.84f,.62f};
// Keep the grip model and the selection order in step with the sky bar.
inline constexpr int servings[]={LuxuryMesh::Flute,LuxuryMesh::Orange,LuxuryMesh::Cola,LuxuryMesh::Lime};
inline constexpr glm::vec3 Drink(int i){return {-3.98f,9.255f,99.21f+.72f*i};}
inline bool Clear(glm::vec2 p){
    p.x=glm::abs(p.x);
    return !console.blocks(p) && !speaker.blocks(p);
}
}
