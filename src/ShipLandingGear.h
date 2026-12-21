#pragma once
#include "AstronautMesh.h"
#include "ExplorerCabin.h"
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <vector>

// Both legs of each pair share a transverse hinge. The soles stay level
// on their axles as the front and rear shocks fold towards one another.
namespace ShipLandingGear {
enum Part { FrontShock, FrontFoot, RearShock, RearFoot, LeftSkids, RightSkids, Count };
using Mesh=std::vector<AstronautMesh::Vertex>;
using Parts=std::array<Mesh,Count>;
constexpr float frontY=-1.22f,frontZ=1.64f,rearY=-.98f,rearZ=-3.42f;
constexpr float frontTrack=1.99f,rearTrack=2.95f;
inline float AxleHeight(bool detailed){return -ExplorerCabin::belly+(detailed?.28f:.15f);}

// Static previews can keep the deployed parts in their original batch.
// Render and collision meshes split them out before clipping the deck.
inline void Take(Parts* parts,Part part,Mesh& batch,size_t first){
    if(!parts)return;
    auto& target=(*parts)[part];
    target.insert(target.end(),batch.begin()+first,batch.end());
    batch.resize(first);
}

// Phase windows for the independent fore and aft actuators and cargo
// outriggers. Both ends remain exact when a pilot reverses a cycle.
struct Sequence {float noseStart,noseEnd,aftStart,aftEnd,skidStart,skidEnd;};
inline float Duration(unsigned variant,bool fighter,bool carrier){
    if(fighter)return .92f;
    if(variant==Multiplayer::WrenHull)return 1.08f;
    if(variant==Multiplayer::KiteHull)return 1.12f;
    if(variant==Multiplayer::CirrusHull || variant==Multiplayer::SiroccoHull)return 1.25f;
    if(variant==Multiplayer::IbexHull)return 1.44f;
    if(variant==Multiplayer::PetrelHull)return 1.29f;
    if(variant==Multiplayer::PeregrineHull)return 1.25f;
    if(variant==Multiplayer::AlbatrossHull)return 1.78f;
    if(variant==Multiplayer::HalcyonHull)return 3.65f;
    if(variant==Multiplayer::KestrelHull)return 1.14f;
    if(variant==Multiplayer::MantaHull)return 2.36f;
    if(variant==Multiplayer::SundiverHull)return 1.92f;
    if(variant==Multiplayer::VigilHull)return 1.46f;
    if(variant==Multiplayer::NacreHull)return 1.85f;
    if(variant==Multiplayer::KingfisherHull)return 1.68f;
    if(variant==Multiplayer::ShrikeHull)return .97f;
    if(variant==Multiplayer::BreakwaterHull)return 3.05f;
    if(variant==Multiplayer::LongwaveHull)return 3.28f;
    if(Multiplayer::ZenithVariant(variant))return 3.44f;
    if(variant==Multiplayer::SolsticeHull)return 3.72f;
    if(carrier && !variant)return 2.7f;
    constexpr float seconds[]={1.34f,1.78f,1.59f,1.92f,2.22f,1.17f,2.35f,2.86f,3.12f};
    return seconds[variant<=Multiplayer::VesperaHull?variant:0];
}
inline Sequence Timing(unsigned variant,bool fighter,bool carrier){
    if(fighter)return {0,.63f,.26f,1,0,1};
    if(variant==Multiplayer::WrenHull)return {0,.77f,.18f,1,0,1};
    if(variant==Multiplayer::KiteHull)return {0,.92f,.08f,1,0,1};
    if(variant==Multiplayer::CirrusHull)return {.14f,1,0,.83f,0,1};
    if(variant==Multiplayer::IbexHull)return {0,.87f,.12f,1,0,1};
    if(variant==Multiplayer::SiroccoHull)return {.09f,.96f,0,.81f,0,1};
    if(Multiplayer::SurveyCabin(variant))return {.16f,1,0,.86f,0,1};
    if(variant==Multiplayer::KestrelHull)return {.11f,1,0,.87f,0,1};
    if(variant==Multiplayer::ShrikeHull)return {.07f,1,0,.80f,0,1};
    if(variant==Multiplayer::LongwaveHull)return {.26f,1,0,.92f,0,.74f};
    if(variant==Multiplayer::MantaHull)return {.28f,1,0,.88f,0,1};
    if(Multiplayer::ZenithVariant(variant))return {.12f,.82f,0,1,.26f,1};
    if(variant==Multiplayer::SolsticeHull)return {.18f,.9f,0,1,.32f,1};
    if(variant==Multiplayer::HalcyonHull)return {.16f,.85f,0,1,.29f,1};
    if(carrier && (!variant || variant==Multiplayer::BreakwaterHull))return {.34f,1,0,1,0,.81f};
    constexpr Sequence profiles[]={
        {0,.86f,.14f,1,0,1},      // Explorer
        {.24f,1,0,.84f,0,1},      // Aurelia
        {0,.72f,.32f,1,0,1},      // Nocturne
        {.39f,1,0,.67f,0,1},      // Prospector
        {.18f,1,0,.94f,0,1},      // Borealis
        {0,.88f,.04f,1,0,1},      // Ranger
        {.45f,1,0,.56f,0,1},      // Endurance
        {0,.68f,0,1,.23f,1},      // Meridian
        {.16f,.92f,0,1,0,1}       // Vespera
    };
    return profiles[variant<=Multiplayer::VesperaHull?variant:0];
}
inline glm::mat4 Transform(int part,float raised,bool detailed,unsigned variant=0,bool fighter=false,bool carrier=false){
    const auto timing=Timing(variant,fighter,carrier);
    if(part==LeftSkids || part==RightSkids){
        const float t=glm::smoothstep(timing.skidStart,timing.skidEnd,raised);
        // The heavy skids lift off the ground before sliding inboard.
        const float slide=glm::smoothstep(.17f,1.f,t);
        return glm::translate(glm::mat4(1),{(part==LeftSkids?.85f:-.85f)*slide,.84f*t,0});
    }
    const bool front=part==FrontShock || part==FrontFoot;
    const float t=front?glm::smoothstep(timing.noseStart,timing.noseEnd,raised):
                        glm::smoothstep(timing.aftStart,timing.aftEnd,raised);
    const glm::vec3 hinge(0,front?frontY:rearY,front?frontZ:rearZ);
    auto frame=glm::rotate(glm::translate(glm::mat4(1),hinge),
                           (front?1.55f:-1.70f)*t,glm::vec3(1,0,0));
    frame=glm::translate(frame,-hinge);
    if(part==FrontShock || part==RearShock)return frame;
    const glm::vec3 axle(0,AxleHeight(detailed),hinge.z);
    return glm::translate(glm::mat4(1),glm::vec3(frame*glm::vec4(axle,1))-axle);
}
}
