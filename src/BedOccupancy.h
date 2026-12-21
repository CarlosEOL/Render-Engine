#pragma once
#include "LuxuryAmenities.h"
#include "Multiplayer.h"
#include <array>

// A claim is only recorded after checking the actual mattress and lane.
// Pairing is local to each sleeper. Their usual joint snapshot carries
// the fitted pose to observers without changing ownership or wire data.
struct BedOccupancy {
    std::array<unsigned,LuxuryMesh::berthSpots> occupants;
    int claims=0;
    glm::vec3 otherPelvis{};
    CabinMotion::ArmRig otherRig{};
    float otherScale=1;
    BedOccupancy(){occupants.fill(Multiplayer::MaxPlayers);}
    void Claim(int slot,const Multiplayer::Visitor& guest){
        occupants[slot]=std::min(occupants[slot],guest.id);
        ++claims;
        const auto& p=guest.pose;
        const auto style=AstronautMesh::Style(p.style);
        otherPelvis=p.crew;
        otherRig=CabinMotion::RigFor(style,p.look);
        otherScale=AstronautMesh::Scale(style,p.look);
    }
    void Animate(CrewCuddle::Partner& current,int slot,glm::vec3 pelvis,glm::mat3 axes,float dt)const{
        // A third sleeper or a simultaneous claim suspends the pair until
        // both endpoints agree again. Never retarget an arm mid-embrace.
        const auto delta=glm::transpose(axes)*(otherPelvis-pelvis);
        const bool together=claims==1 && occupants[slot]==Multiplayer::MaxPlayers &&
            (current.weight<=0 || glm::distance(delta,current.delta)<.12f);
        const float step=std::clamp(dt,0.f,.1f);
        if(together){
            const float weight=std::min(1.f,current.weight+step/1.7f);
            current={delta,otherRig,otherScale,weight};
        }else{
            current.weight=std::max(0.f,current.weight-step/.75f);
            if(current.weight<=0)current={};
        }
    }
};
