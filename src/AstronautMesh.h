#pragma once

#include <glm/glm.hpp>
#include <array>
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
    std::array<unsigned,2> sleeveCount{};
};

// The wrist is the end of the arm IK chain. The hand bone can rotate
// independently of the elbow. It is derived locally, outside JointCount.
struct HandRig {
    static constexpr glm::vec3 BindWrist(int i){return {i?-.355f:.355f,.932f,.016f};}
    // The compact glove pair is authored around one shared prop socket.
    static constexpr glm::vec3 Wrist(int i){
        return i?glm::vec3(-.069f,-.054f,-.126f):glm::vec3(.087f,-.077f,-.089f);
    }
};
Mesh BuildCompactGloves(bool detailed);
Mesh Build(bool detailed=true,Style style=Style::Man);
Mesh BuildCrew(bool detailed=true,Style style=Style::Man);
Mesh BuildUnderlayer(Style style,int* baseIndexCount=nullptr);

// Independent indexed sections let the crew swap equipment without rebuilding
// the body mesh or duplicating a full rig for each possible outfit.
enum class Part { UnderHelmet, Glazing, Survey, Elite, ScoutX, ScoutNegX,
                  HeavyX, HeavyNegX, Insignia, Count };
Mesh Wearable(bool detailed,Style style,Part part);

}
