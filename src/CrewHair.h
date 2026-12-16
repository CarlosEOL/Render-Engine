#pragma once
#include "AstronautMesh.h"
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
};
struct Result {
    unsigned id;
    bool woman,helmet;
    std::vector<glm::vec3> positions;
    unsigned haircut=0;
};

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
    void Submit(double seconds);
private:
    struct Worker;
    std::unique_ptr<Worker> worker;
};
}
