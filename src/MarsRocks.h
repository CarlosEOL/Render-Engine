#pragma once
#include <glm/glm.hpp>
#include <array>
#include <vector>

class Astronaut;
class SurfaceCollision;
class MarsRocks {
    struct Rock {glm::dvec3 center;float size,range;glm::vec4 variation;int kind;};
public:
    // One small collider list per vehicle. Rock geometry stays shared.
    class Patch {
        friend class MarsRocks;
        std::vector<Rock> rocks;
        glm::dvec3 centre{};
        double reach=0;
    public:
        void Reset(){reach=0;}
    };
    bool Initialize();
    void Release();
    void Clear(){focus=-1;target={};}
    void Render(const glm::mat4& vp,const glm::dmat3& rotation,const glm::dvec3& camera,
                double radius,const glm::vec3& front,const glm::vec3& light,const Astronaut* player=nullptr);
    int Focus() const {return focus;}
    glm::vec3 NearbyTarget() const {return target;}
    void PrepareContacts(glm::dvec3 direction,double radius);
    void PreparePatch(Patch& patch,glm::dvec3 start,glm::dvec3 motion,double radius)const;
    void SuitContacts(SurfaceCollision& contacts,const Patch* patch=nullptr)const;
    float ContactHeight(glm::dvec3 direction,double radius,const Patch* patch=nullptr) const;
    static const char* Composition(int kind);
private:
    struct Vertex {glm::vec3 position,normal;};
    struct Instance {glm::vec4 origin,variation;};
    static void Generate(std::vector<Rock>& output,glm::dvec3 surface,double radius,double reach);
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
