#pragma once
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/mat3x3.hpp>
#include <filesystem>
#include <vector>
namespace PlanetWeather {struct State;}
namespace EarthExcavation {class Field;}

namespace PlanetTerrain {
    const char* ShaderFunctions();
    const char* SurfaceDetailShaderFunctions();
    std::filesystem::path AssetPath(const std::filesystem::path& relative);
    std::filesystem::path EarthAssetPath(const char* filename);
    std::filesystem::path MarsAssetPath(const char* filename);
    std::filesystem::path MoonAssetPath(const char* filename);
    float MoonElevationMetres(const glm::dvec3& direction);
    unsigned LoadMoonReliefTexture();
    std::filesystem::path MercuryAssetPath(const char* filename);
    float MarsElevationMetres(const glm::dvec3& direction);
    unsigned LoadMarsReliefTexture();
    bool HasEarthMap();
    glm::vec3 EarthGeography(const glm::vec3& direction,bool detailed=true);
    float EarthHeight(glm::vec3 geography);
    unsigned LoadEarthReliefTexture();
    unsigned LoadCityReliefTexture(bool sanFrancisco=false);
    void BindEarthReliefDetail(const glm::vec3& direction,unsigned& texture,glm::ivec2& origin);
    float ArcticWinter(double seconds);
    float WaterCoverage(const glm::vec3& direction,unsigned seed,float height,float seaLevel,bool earth,float arcticWinter);
    float WaterDepthMetres(const glm::vec3& direction,unsigned seed,float seaLevel,double radiusMetres,
        bool earth=false,float arcticWinter=0,bool layeredTerrain=false);
    float SurfaceElevation(const glm::vec3& direction, unsigned int seed, float phase,
        float seaLevel, float relief, float waves, bool oceanOnly=false,const PlanetWeather::State* weather=nullptr,
        bool earth=false,float arcticWinter=0,bool layeredTerrain=false);
    template<class Point> struct IndexedMesh {
        std::vector<Point> vertices;
        std::vector<unsigned> indices;
        // Walk the original triangle stream for geometry checks.
        std::size_t size() const { return indices.size(); }
        const Point& operator[](std::size_t i) const { return vertices[indices[i]]; }
    };
    IndexedMesh<glm::vec2> SurfaceLodVertices(double radiusMetres,bool cliffDetail=false);
    IndexedMesh<glm::vec3> SphereVertices(int latitudeSegments, int longitudeSegments);
    class RenderMesh {
        unsigned vao=0,positions=0,elements=0;
        int count=0;
    public:
        template<class Point> void Upload(const IndexedMesh<Point>& mesh);
        bool Empty() const { return count==0; }
        void Draw() const;
        void UploadInteriorSphere();
        void DrawInteriors(int instances) const;
        void Release();
    };
    struct SurfaceGrid {
        glm::dvec3 anchor{},right{};
        glm::dvec2 offset{},eye{};
        void Track(glm::dvec3 direction,double radiusMetres,bool reset=false);
    };
    struct PatchUniforms {
        int gridOffset,center,rightAxis,upAxis,relativeOrigin,textureAnchor,worldFrame,radius,anchorElevation;
        int circuitBasis,circuitHeight,circuitPad,cliffBasis,cliffShape;
        int reliefOrigin,detailOrigin,eastNorth,cityUv;
        int cavityCount,drawingInterior,cavities,cavityMin,cavityMax;
        void Resolve(unsigned program);
        int Upload(const SurfaceGrid& grid,const glm::dmat3& rotation,const glm::dvec3& centerRelativeAu,
                   double radiusMetres,float elevation,const EarthExcavation::Field& field,bool mappedEarth=false)const;
        void DrawInteriors(RenderMesh& mesh,int count)const;
    };
    float SurfaceRadius(const glm::vec3& direction, unsigned int seed, float wavePhase,
                        float seaLevel = 0.035f, float relief = 0.10f, float waves = 0.0015f);
    std::vector<glm::vec3> SpherePatch(const glm::vec3& direction,int segments=96);
}
