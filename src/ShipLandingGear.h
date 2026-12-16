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
    if(carrier && !variant)return 2.7f;
    constexpr float seconds[]={1.34f,1.78f,1.59f,1.92f,2.22f,1.17f,2.35f,2.86f,3.12f};
    return seconds[variant<=Multiplayer::VesperaHull?variant:0];
}
inline Sequence Timing(unsigned variant,bool fighter,bool carrier){
    if(fighter)return {0,.63f,.26f,1,0,1};
    if(carrier && !variant)return {.34f,1,0,1,0,.81f};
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
