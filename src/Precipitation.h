#pragma once

#include "PlanetWeather.h"
#include <array>
#include <vector>

namespace Precipitation {
inline constexpr float radius = 22.f;
inline constexpr float top = 18.f;
inline constexpr float bottom = -10.f;

// Camera-relative, oriented dry rooms. Test the whole streak, including
// the part of a fast drop that could straddle a window or hatch.
struct Shelter {
    glm::mat3 toLocal;
    glm::vec3 centre,half;
    float innerRadius=0;
    bool Covers(glm::vec3 point,float margin)const{
        const auto p=glm::abs(toLocal*(point-centre));
        if(glm::any(glm::greaterThan(p,half+margin)))return false;
        if(innerRadius<=0)return true;
        const float radius2=p.x*p.x+p.z*p.z;
        return radius2>=(innerRadius-margin)*(innerRadius-margin) && radius2<=(half.x+margin)*(half.x+margin);
    }
};

class Shelters {
public:
    void Clear(){rooms.clear();}
    void Add(glm::vec3 origin,const glm::mat3& axes,glm::vec3 low,glm::vec3 high,float innerRadius=0){
        const auto local=glm::transpose(axes);
        const auto centre=origin+axes*((high+low)*.5f);
        const auto half=(high-low)*.5f;
        const auto gap=glm::max(glm::abs(local*centre)-half,glm::vec3(0));
        if(glm::dot(gap,gap)<=radius*radius+top*top+10.f)
            rooms.push_back({local,centre,half,innerRadius});
    }
    bool Covers(glm::vec3 point,float margin)const{
        for(const auto& room:rooms)if(room.Covers(point,margin))return true;
        return false;
    }
private:
    std::vector<Shelter> rooms;
};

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
    Shelters shelters;
    bool Initialize();
    void Render(const glm::mat4& viewProjection,bool logarithmic,const glm::dvec3& offsetAu,
        double radiusAu,const glm::dmat3& rotation,const glm::vec3& towardLight,float gravity,double seconds,
        const PlanetWeather::State& weather,const PlanetWeather::LocalConditions& conditions);
    void Clear() { volume.Clear(); }
    void Shower(const glm::mat4& viewProjection,glm::vec3 plate,const glm::mat3& axes,double seconds);
    void Release();
private:
    struct Vertex { glm::vec3 position; glm::vec2 shape; glm::vec2 appearance; };
    void Draw(const glm::mat4& viewProjection,bool logarithmic,glm::vec4 flash,float daylight);
    Volume volume;
    std::vector<Vertex> vertices;
    unsigned program=0,vao=0,buffer=0;
};
}
