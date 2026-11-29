#pragma once

#include "PlanetWeather.h"
#include <array>
#include <vector>

namespace Precipitation {
inline constexpr float radius = 22.f;
inline constexpr float top = 18.f;
inline constexpr float bottom = -10.f;

struct Particle {
    glm::vec3 position, velocity;
    float size, terminalSpeed, phase;
    bool snow;
};

class Volume {
public:
    void Update(const PlanetWeather::State& weather,const PlanetWeather::LocalConditions& conditions,
        const glm::dvec3& eye,double planetRadius,float gravity,double seconds);
    void Clear();
    const std::vector<Particle>& Particles() const { return particles; }
    const glm::dmat3& Frame() const { return frame; }
    unsigned Impacts() const { return impacts; }
private:
    static constexpr int groundSamples=7;
    float GroundAt(float x,float z) const;
    float Random();
    void Spawn(bool snow,bool fill,const glm::vec3& wind,float gravity);
    std::vector<Particle> particles;
    std::array<float,groundSamples*groundSamples> ground{};
    glm::dvec3 previousEye{};
    glm::dmat3 frame{1};
    double previousTime=0;
    unsigned seed=0,random=0,impacts=0;
    bool active=false;
};

class Renderer {
public:
    bool Initialize();
    void Render(const glm::mat4& viewProjection,bool logarithmic,const glm::dvec3& offsetAu,
        double radiusAu,const glm::dmat3& rotation,const glm::vec3& towardLight,float gravity,double seconds,
        const PlanetWeather::State& weather,const PlanetWeather::LocalConditions& conditions);
    void Clear() { volume.Clear(); }
    void Release();
private:
    struct Vertex { glm::vec3 position; glm::vec2 shape; glm::vec2 appearance; };
    Volume volume;
    std::vector<Vertex> vertices;
    unsigned program=0,vao=0,buffer=0;
};
}
