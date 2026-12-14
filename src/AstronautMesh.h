#pragma once

#include <glm/glm.hpp>
#include <vector>

namespace AstronautMesh {
enum class Style : unsigned char { Man, Woman, Boy, Girl, Aurora, Count };
inline constexpr const char* styles[]={"Man","Woman","Baby boy","Baby girl","Aurora / anime woman"};
static_assert(sizeof(styles)/sizeof(*styles)==unsigned(Style::Count));
inline constexpr float Scale(Style style){
    return style==Style::Boy || style==Style::Girl?.56f:1.f;
}

// Bind pose in metres, Y up and Z forward. The arms and legs are paired
// proximal/distal joints, starting on the positive X side.
enum Joint { Body, Head, ArmX, ForearmX, ArmNegX, ForearmNegX,
             ThighX, ShinX, ThighNegX, ShinNegX, BootX, BootNegX, JointCount };
enum Material { Matte, Visor, Metal, Lamp, Fabric, Headlamp=7 }; // Ship uses 5 and 6.

struct Vertex {
    glm::vec3 position,normal,color;
    float joint,material;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
};

Mesh Build(bool detailed=true,Style style=Style::Man);

}
