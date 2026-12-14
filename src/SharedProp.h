#pragma once
#include "VehicleBuilder.h"
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Session-local IDs. The server assigns a slot only after validating a
// complete model. No source files, material paths or executable code travel.
namespace SharedProp {
inline constexpr int first=10000,limit=32;
// One budget covers triangulated instances, texture refinement and REP1 transfers.
inline constexpr size_t maxTriangles=100'000,maxVertices=3*maxTriangles;
inline constexpr size_t headerBytes=16,maxNameBytes=96,vertexBytes=20;
inline constexpr size_t maxBytes=headerBytes+maxNameBytes+vertexBytes*maxVertices;
inline constexpr bool IsId(int id){return id>=first && id<first+limit;}
enum class Handling {Static,Push,Hand,Carry};
enum class Animation {Still,Spin,Bob,Rock};
inline const char* Label(Handling h){
    constexpr const char* names[]={"Fixed scenery","Pushable cargo","One hand","Two hands"};
    return names[unsigned(h)%4];
}
inline const char* Label(Animation a){
    constexpr const char* names[]={"Still","Spin","Hover","Rock"};
    return names[unsigned(a)%4];
}
struct Vertex {glm::vec3 position{},normal{},color{1};glm::vec2 uv{};};
struct Model {
    std::string name;
    std::vector<Vertex> vertices;
    bool hasUV=false,hasColor=false,hasTexture=false;
    Handling handling=Handling::Hand;
    Animation animation=Animation::Still;
    float size=.5f;
};
using Asset=std::shared_ptr<const Model>;
using Catalog=std::vector<Asset>;
inline bool Portable(Handling h){return h==Handling::Hand || h==Handling::Carry;}
inline float MaxSize(Handling h){return h==Handling::Hand?.75f:h==Handling::Carry?1.5f:10.f;}
inline glm::vec3 Half(const Model& model){
    glm::vec3 half(.005f);
    for(const auto& v:model.vertices)
        half=glm::max(half,glm::abs(v.position)*glm::vec3(1,.5f,1)*model.size);
    return half;
}
inline void Append(Fleet::Builder& b,const Model& model){
    for(const auto& v:model.vertices)b.vertex(v.position*model.size,v.normal,v.color,Fleet::Matte);
}

// Version 1 uses 20 bytes per vertex. The UV channel survives the trip
// alongside the RGB sampled from the source material at import time.
static_assert(std::endian::native==std::endian::little && sizeof(float)==4);
inline bool ValidName(std::string_view name){
    if(name.empty() || name.size()>maxNameBytes || name.find_first_not_of(' ')==std::string_view::npos)return false;
    for(unsigned char c:name)if(c<32 || c==127 || c=='/' || c=='\\')return false;
    return true;
}
inline bool Valid(const Model& m){
    if(!ValidName(m.name) || unsigned(m.handling)>3 || unsigned(m.animation)>3 ||
        !(m.size>=.05f && m.size<=MaxSize(m.handling)) || m.vertices.empty() ||
        m.vertices.size()>maxVertices || m.vertices.size()%3)return false;
    glm::vec3 lo(2),hi(-2);
    bool triangle=false;
    for(size_t i=0;i<m.vertices.size();++i){
        const auto& v=m.vertices[i];
        const float len=glm::dot(v.normal,v.normal);
        if(!(len>.95f && len<1.05f && std::abs(v.uv.x)<=1.e6f && std::abs(v.uv.y)<=1.e6f))return false;
        for(int j=0;j<3;++j)
            if(!(v.color[j]>=0 && v.color[j]<=1 && std::abs(v.position[j])<=1.0001f))return false;
        lo=glm::min(lo,v.position);hi=glm::max(hi,v.position);
        if(!triangle && i%3==2){
            const auto n=glm::cross(v.position-m.vertices[i-1].position,v.position-m.vertices[i-2].position);
            triangle=glm::dot(n,n)>1.e-18f;
        }
    }
    const auto d=hi-lo;
    return triangle && std::abs(lo.y)<.001f && std::abs(hi.x+lo.x)<.001f && std::abs(hi.z+lo.z)<.001f &&
        std::abs(std::max({d.x,d.y,d.z})-1.f)<.001f;
}
inline std::string Encode(const Model& model){
    if(!Valid(model))return {};
    std::string out="REP1";
    out.reserve(headerBytes+model.name.size()+vertexBytes*model.vertices.size());
    auto put=[&](auto value){out.append(reinterpret_cast<const char*>(&value),sizeof(value));};
    put(std::uint8_t(model.handling));put(std::uint8_t(model.animation));
    put(std::uint8_t(unsigned(model.hasUV) | (unsigned(model.hasColor)<<1) | (unsigned(model.hasTexture)<<2)));
    put(std::uint8_t(model.name.size()));put(model.size);put(std::uint32_t(model.vertices.size()));
    out+=model.name;
    for(const auto& v:model.vertices){
        for(int j=0;j<3;++j)put(std::int16_t(std::lround(glm::clamp(v.position[j],-1.f,1.f)*32767)));
        for(int j=0;j<3;++j)put(std::int8_t(std::lround(glm::clamp(v.normal[j],-1.f,1.f)*127)));
        for(int j=0;j<3;++j)put(std::uint8_t(std::lround(v.color[j]*255)));
        put(v.uv.x);put(v.uv.y);
    }
    return out;
}
inline Asset Decode(std::string_view bytes){
    if(bytes.size()<headerBytes || bytes.size()>maxBytes || !bytes.starts_with("REP1"))return {};
    const auto size=std::uint8_t(bytes[7]),flags=std::uint8_t(bytes[6]);
    std::uint32_t count;
    std::memcpy(&count,bytes.data()+12,4);
    if(size>maxNameBytes || flags>7 || count>maxVertices || count%3 ||
       bytes.size()!=headerBytes+size+vertexBytes*count)return {};
    auto model=std::make_shared<Model>();
    model->name=bytes.substr(headerBytes,size);
    model->handling=Handling(std::uint8_t(bytes[4]));
    model->animation=Animation(std::uint8_t(bytes[5]));
    model->hasUV=flags&1;model->hasColor=bool(flags&2);model->hasTexture=bool(flags&4);
    std::memcpy(&model->size,bytes.data()+8,4);
    const char* next=bytes.data()+headerBytes+size;
    model->vertices.resize(count);
    for(auto& v:model->vertices){
        for(int j=0;j<3;++j){std::int16_t x;std::memcpy(&x,next,2);next+=2;v.position[j]=x/32767.f;}
        for(int j=0;j<3;++j)v.normal[j]=std::int8_t(*next++)/127.f;
        for(int j=0;j<3;++j)v.color[j]=std::uint8_t(*next++)/255.f;
        std::memcpy(&v.uv.x,next,4);std::memcpy(&v.uv.y,next+4,4);next+=8;
    }
    if(!Valid(*model))return {};
    for(auto& v:model->vertices)v.normal=glm::normalize(v.normal);
    return model;
}
}
