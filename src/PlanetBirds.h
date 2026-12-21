#pragma once
#include "Wildlife.h"
#include "WildlifeContacts.h"
#include "WildlifeTissue.h"

#include <glm/glm.hpp>
#include <array>
#include <cstddef>
#include <vector>

namespace PlanetWeather { struct State; }

class PlanetBirds {
#ifdef RENDER_SANDBOX
    friend struct SandboxWildlife;
#endif
    static glm::vec4 FlightPose(unsigned species,const Wildlife::Agent& bird,float age);
    static constexpr std::array<float,3> spans{1.55f,.49f,1.86f};
public:
    struct Habitat {
        unsigned seed;
        double radiusMetres, temperature;
        float seaLevel;
        bool earth, layeredTerrain;
    };

    bool Initialize();
    void Release();
    void Reset();
    void ClearCounts() { visibleCount = 0; visibleSpecies = 0; bodies.Clear(); targets.Clear(); }
    unsigned Scan(glm::dvec3 origin,glm::dvec3 direction,double& reach)const{
        return targets.Sample(origin,direction,reach);
    }
    void SuitContacts(SurfaceCollision& contacts) const { bodies.Collect(contacts); }
    void PressPlants(GrassPressure& pressure,int planet) const { bodies.PressPlants(pressure,planet); }
    std::size_t VisibleCount() const { return visibleCount; }
    unsigned VisibleSpecies() const { return visibleSpecies; }

    void Render(const Habitat& habitat, const glm::dmat3& rotation,
                const glm::dvec3& cameraFromPlanetAu, const glm::mat4& viewProjection,
                const glm::vec3& light, double seconds, const PlanetWeather::State& weather, Wildlife::Scope sync={});

private:
    enum class Species : unsigned { Gull, Swallow, Goose, Count };
    static constexpr auto speciesCount = static_cast<unsigned>(Species::Count);
    static constexpr auto batchCount = 2 * speciesCount;
    static constexpr std::size_t maxFlocks = 8;
    struct Flock : Wildlife::Group {
        glm::ivec3 cell;
        glm::dvec3 origin;
        glm::dmat3 frame;
        Species species;
        std::array<WildlifeTissue::Motion,12> tissue{};
    };
    struct Vertex {
        glm::vec3 position, normal, color;
        float wing;
        float roughness=.78f;
    };
    struct Instance {
        glm::vec4 positionScale, headingBank, wingPose, inertia{};
    };

    static std::vector<Vertex> BuildMesh(Species species, bool close);
    static float GroundElevation(const Habitat& habitat, const glm::vec3& normal);
    void UpdateFlocks(const Habitat& habitat, const glm::dvec3& cameraLocal);
    static Wildlife::Site Sample(const Flock&,const Habitat&,const PlanetWeather::State&,Wildlife::Scope);

    unsigned program = 0, vao = 0, vertices = 0, instances = 0;
    std::array<int, batchCount> vertexStart{}, vertexCount{};
    std::array<std::vector<Instance>, batchCount> visible;
    WildlifeContacts bodies,targets;
    std::vector<Flock> flocks;
    glm::ivec3 cameraCell{};
    bool haveCell = false, haveTime = false, shared = false;
    double lastTime = 0, stepRemainder = 0;
    std::size_t visibleCount = 0;
    unsigned visibleSpecies = 0;
};
