#pragma once
#include "SurfaceCollision.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <glm/glm.hpp>

namespace NewYorkCity {

enum class City { NewYork, SanFrancisco };
inline constexpr glm::dvec4 sfBounds(-122.6225,37.6225,-122.2525,37.9125);

inline constexpr double latitude = 40.7128;
inline constexpr double longitude = -74.006;
inline constexpr float detailMetres = 100.f;
inline constexpr glm::dvec4 reliefBounds(-74.30,40.455,-73.65,40.955);

glm::dmat3 Frame(City city=City::NewYork);
std::filesystem::path AssetPath(const char* name,City city=City::NewYork);
bool HasCity(City city=City::NewYork);

class Renderer {
public:
    explicit Renderer(City location=City::NewYork):city(location){}
    void Render(const glm::mat4& viewProjection,const glm::dmat3& rotation,
        const glm::dvec3& centreRelativeAu,double radiusAu,const glm::vec3& light,const glm::vec4& lightning,bool reducedFlightDetail);
    void Release();
    void ResetVisibility() { drawnTiles=detailedTiles=0; streaming=false; }
    unsigned VisibleTiles() const { return drawnTiles; }
    unsigned DetailedTiles() const { return detailedTiles; }
    std::size_t DistantBuildings() const {return visibleBoxes.size();}
    unsigned InstanceUploads() const {return instanceUploads;}
    bool NeedsFrame() const { return streaming; }
    std::size_t BuildingFootprints() const { return footprintCount; }
    void PrepareContacts(glm::dvec3 direction,double radius);
    void WallContacts(SurfaceCollision& contacts,double radius) const;

private:
    struct Bounds {
        glm::vec3 centre{},extent{};
    };
    struct Mesh {
        unsigned vao=0,buffer=0;
        int vertices=0;
        Bounds bounds;
    };
    struct Tile {
        int column=0,row=0;
        unsigned buildings=0,roads=0,offset=0,bytes=0;
        bool skyline=false;
        unsigned firstBox=0;
        unsigned drawnFrame=0;
    };
    struct TileMeshes {
        Mesh block,detail,roads;
        SurfaceWalls walls;
        unsigned seen=0;
        float highest=0;
        bool nearReady=false,ready=false;
#ifdef RENDER_ENGINE_DX12
        struct FacadeLight { glm::vec3 position{},normal{}; float area=0; };
        std::array<FacadeLight,8> facades;
#endif
    };
    bool Open();
    bool ReadArchive();
    void BuildBridges(bool upload);
    static Bounds VertexBounds(const void* vertices,std::size_t count);
    static void Upload(Mesh& mesh,const void* vertices,std::size_t count);
    void Build(const Tile& tile,TileMeshes& meshes,bool detail,bool contactsOnly=false);
    static void ReleaseMesh(Mesh& mesh);

    City city;
    struct Box {glm::vec4 placement,orientation;};
    struct Candidate {std::size_t index;float distanceSquared;};
    std::vector<Candidate> candidates;
    std::vector<std::size_t> rangeTiles;
    glm::vec2 rangeCentre{};
    float cachedRadius=0,highestBoxRoof=0;
    std::vector<std::size_t> distant,uploadedTiles;
    std::vector<Box> boxes,visibleBoxes;
    std::vector<Bounds> boxBounds;
    std::vector<char> compressed,bytes;
    Mesh unit;
    unsigned instanceBuffer=0,instanceUploads=0;
    Mesh bridges;
    struct Crossing { Bounds bounds; int first=0,end=0; };
    std::vector<Crossing> crossings;
    SurfaceWalls bridgeWalls;
    bool bridgeContacts=false;
    glm::dvec3 lastContactPoint{0};
    std::unordered_map<std::size_t,SurfaceWalls> nearby;
    std::ifstream archive;
    std::vector<Tile> tiles;
    std::unordered_map<std::size_t,TileMeshes> resident;
    struct Uniforms {
        int westCoast,viewProjection,cityFrame,cameraMetres,sun,weatherLightning,up;
        int lodDistanceSquared,lod,originMetres,tileOffset;
    } uniforms{};
    unsigned program=0,frame=0,drawnTiles=0,detailedTiles=0;
    bool attempted=false,streaming=false;
    std::size_t footprintCount=0;
};

}
