#pragma once
#include <string>
#include <vector>
#include <glm/vec3.hpp>

class ObjectLoader {
public:
    struct Material {
        glm::vec3 base{.72f,.74f,.76f};
        float roughness=.55f, metallic=0.f;
    };
    struct Range {
        int first, count;
        Material material;
    };
    using Ranges=std::vector<Range>;
    static bool LoadOBJ(const std::string& path, std::vector<float>& outVertices, glm::vec3& center,
                        Ranges* ranges=nullptr);
    static bool LoadFBX(const std::string& path, std::vector<float>& outVertices, glm::vec3& center,
                        Ranges* ranges=nullptr);
};
