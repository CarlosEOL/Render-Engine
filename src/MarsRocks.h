#pragma once
#include <glm/glm.hpp>
#include <array>
#include <vector>

class Astronaut;
class SurfaceCollision;
class MarsRocks {
public:
    bool Initialize();
    void Release();
    void Clear(){focus=-1;target={};}
    void Render(const glm::mat4& vp,const glm::dmat3& rotation,const glm::dvec3& camera,
                double radius,const glm::vec3& front,const glm::vec3& light,const Astronaut* player=nullptr);
    int Focus() const {return focus;}
    glm::vec3 NearbyTarget() const {return target;}
    void PrepareContacts(glm::dvec3 direction,double radius);
    void SuitContacts(SurfaceCollision& contacts)const;
    float ContactHeight(glm::dvec3 direction,double radius) const;
    static const char* Composition(int kind);
private:
    struct Vertex {glm::vec3 position,normal;};
    struct Rock {glm::dvec3 center;float size,range;glm::vec4 variation;int kind;};
    struct Instance {glm::vec4 origin,variation;};
    void Populate(glm::dvec3 surface,double radius);
    std::vector<Rock> field;
    std::vector<Rock> nearby;
    glm::dvec3 contactOrigin{};
    std::array<std::vector<Instance>,3> batches;
    std::vector<Vertex> mesh;
    glm::dvec3 anchor{};
    glm::vec3 target{};
    int focus=-1;
    unsigned program=0,vao=0,vertices=0,instances=0;
};
