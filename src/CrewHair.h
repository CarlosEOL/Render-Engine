#pragma once
#include "AstronautMesh.h"
#include <array>
#include <memory>
#include <span>

namespace CrewHair {
enum class Backend { Static, CPU, GPU };
struct Input {
    unsigned id;
    bool woman,helmet;
    glm::mat3 axes{1};
    glm::vec3 gravity{0,-9.81f,0};
    glm::vec3 pivot{}; // Head displacement within the body, never camera translation.
    unsigned haircut=0;
    Appearance::Look look{};
    bool fur=false;
    glm::vec3 wind{}; // Air velocity relative to the wearer, in gravity's frame (m/s).
    float wetness=0,snow=0;
    float distance=0; // Metres from the eye to the head. Zero retains portrait detail.
};
struct Result {
    unsigned id;
    bool woman,helmet;
    std::vector<glm::vec3> positions;
    unsigned haircut=0;
    bool fur=false;
};
// Six patch guides in body space. Squared direction cosines blend their
// deflection over the actual skinned surface, without per-fibre readbacks.
struct FurPose {
    std::array<glm::vec3,6> tip{};
    glm::vec3 Bend(glm::vec3 n)const{
        const auto v=tip[n.x<0]*(n.x*n.x)+tip[2+(n.y<0)]*(n.y*n.y)+tip[4+(n.z<0)]*(n.z*n.z);
        return v-n*glm::dot(v,n);
    }
};
std::vector<AstronautMesh::Vertex> RestMesh(bool woman,bool helmet,unsigned cut,const Appearance::Look& look);

class Solver {
public:
    explicit Solver(bool hardware);
    ~Solver();
    Backend Device() const;
    std::vector<Result> Step(std::span<const Input> actors,double seconds);
private:
    struct State;
    std::unique_ptr<State> state;
};

// The solver owns its compute context. Only completed meshes cross back
// to the renderer, so neither renderer has to block on a GPU readback.
class Animator {
public:
    Animator();
    ~Animator();
    void Release();
    std::span<const AstronautMesh::Vertex> Strands(const Input& input);
    FurPose Fur(Input input);
    void Submit(double seconds);
private:
    struct Worker;
    std::unique_ptr<Worker> worker;
    std::vector<AstronautMesh::Vertex> styled;
};
}
