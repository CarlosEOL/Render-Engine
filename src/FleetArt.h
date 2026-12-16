#pragma once
#include "AstronautMesh.h"
#include "PickupItems.h"
#include <filesystem>
#include <fstream>

// Indexed Blender bake. Missing or incomplete archives leave the procedural
// meshes available (including every distant LOD and custom loadout).
namespace FleetArt {
using Mesh=std::vector<AstronautMesh::Vertex>;
enum class Service { Pilot, Expedition, Industrial, Carrier, Solenne, Nocturne };
// The baked fleet predates the procedural arcade items.
inline constexpr size_t cabin=2+int(PickupMesh::Kind::Prism);
inline constexpr size_t service(Service tier){return cabin+1+size_t(tier);}
using Parts=std::array<Mesh,service(Service::Nocturne)+1>;
inline Parts parts;
struct Packed {
    float position[3];
    int8_t normal[3];
    uint8_t joint;
    uint16_t color[3],material;
};
static_assert(sizeof(Packed)==24);
inline bool Read(std::istream& file,Mesh& part,unsigned joints,unsigned limit){
    uint32_t nv=0,ni=0;
    if(!file.read(reinterpret_cast<char*>(&nv),4) || !file.read(reinterpret_cast<char*>(&ni),4)
       || !nv || nv>65535 || !ni || ni%3 || ni>limit*3)return false;
    std::vector<Packed> data(nv);
    std::vector<uint16_t> order(ni);
    if(!file.read(reinterpret_cast<char*>(data.data()),nv*sizeof(Packed)) ||
       !file.read(reinterpret_cast<char*>(order.data()),ni*2))return false;
    part.reserve(ni);
    for(auto i:order){
        if(i>=nv)return false;
        const auto& v=data[i];
        const glm::vec3 p(v.position[0],v.position[1],v.position[2]);
        const glm::vec3 n(v.normal[0],v.normal[1],v.normal[2]);
        if(!(glm::dot(p,p)<64.f && glm::dot(n,n)>1.f) || v.joint>=joints)return false;
        part.push_back({p,glm::normalize(n),glm::vec3(v.color[0],v.color[1],v.color[2])/4096.f,
                        float(v.joint),float(v.material)});
    }
    return true;
}
inline bool Load(const std::filesystem::path& path){
    if(!parts[0].empty())return true;
    std::ifstream file(path,std::ios::binary);
    char magic[4];
    if(!file.read(magic,4) || std::string_view(magic,4)!="FAR2")return false;
    Parts decoded;
    for(size_t i=0;i<decoded.size();++i)
        if(!Read(file,decoded[i],2,i>=2 && i<cabin?19999:50000))return false;
    parts=std::move(decoded);
    return true;
}
inline std::filesystem::path crewPath="assets/fleet/crew.bin";
inline const AstronautMesh::Mesh& Player(AstronautMesh::Style style){
    using Crew=std::array<AstronautMesh::Mesh,std::size(AstronautMesh::styles)>;
    static const Crew suits=[](){
        Crew decoded;
        std::ifstream file(crewPath,std::ios::binary);
        char magic[4];
        if(!file.read(magic,4) || std::string_view(magic,4)!="SUT1")return Crew{};
        for(auto& suit:decoded){
            if(!file.read(reinterpret_cast<char*>(suit.sleeveCount.data()),8) ||
               !Read(file,suit.vertices,AstronautMesh::JointCount,10800))return Crew{};
            unsigned forearm[2]{};
            suit.indices.reserve(suit.vertices.size());
            for(const auto& v:suit.vertices){
                if(v.joint==float(AstronautMesh::ForearmX))++forearm[0];
                if(v.joint==float(AstronautMesh::ForearmNegX))++forearm[1];
                suit.indices.push_back(unsigned(suit.indices.size()));
            }
            for(int side=0;side<2;++side)
                if(suit.sleeveCount[side]%3 || suit.sleeveCount[side]>=forearm[side])return Crew{};
        }
        return decoded;
    }();
    return suits[size_t(style)];
}
inline bool Append(Mesh& target,size_t index,glm::vec3 offset={}){
    const auto& mesh=parts[index];
    if(mesh.empty())return false;
    const auto first=target.size();
    target.insert(target.end(),mesh.begin(),mesh.end());
    if(offset!=glm::vec3(0))for(auto i=first;i<target.size();++i)target[i].position+=offset;
    return true;
}
}
