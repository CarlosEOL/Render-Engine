#pragma once
#include "CardScannerMesh.h"
#include "HatchDisplay.h"
#include "ShipReaders.h"

// The two public craft bake their fixtures into different vertex formats.
// Convert the shared scanner artwork once per mesh, retaining linear tints.
namespace PublicShipReader {
struct Finish { float roughness,metallic,emission; };
inline Finish Surface(int material){
    switch(material){
    case Fleet::Metal:return {.285f,1.f,0};
    case Fleet::Glass:return {.19f,0,0};
    case Fleet::Rubber:return {.91f,0,0};
    case Fleet::Paint:return {.245f,.235f,0};
    case Fleet::Light:return {.28f,0,2.f};
    default:return {.68f,0,0};
    }
}

template<typename Emit,typename Build>
inline void AppendFixture(const ShipReaders::Panel& panel,bool detailed,Emit emit,Build build){
    std::vector<AstronautMesh::Vertex> mesh;
    Fleet::Builder builder{mesh,detailed};
    build(builder);
    const auto mount=panel.Transform();
    for(const auto& vertex:mesh){
        const auto position=glm::vec3(mount*glm::vec4(vertex.position,1));
        emit(position,glm::mat3(mount)*vertex.normal,vertex.color,Surface(int(vertex.material)));
    }
}

template<typename Emit>
inline void Append(const ShipReaders::Panel& panel,bool detailed,Emit emit){
    AppendFixture(panel,detailed,emit,[](Fleet::Builder& b){CardScanner::Append(b,true);});
}

template<typename Emit>
inline void AppendHatch(const ShipReaders::Panel& panel,bool detailed,HatchDisplay::State state,Emit emit){
    AppendFixture(panel,detailed,emit,[state](Fleet::Builder& b){HatchDisplay::Append(b,state);});
}
}
