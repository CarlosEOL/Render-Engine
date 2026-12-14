#pragma once
#include "ExplorerMesh.h"
#include "RangerModel.h"
#include "VehicleBuilder.h"
#include "RingInterior.h"

// Adapt the mission-scene models to the common ship draw and collision
// stream. The pressure deck, helm, door leaves and ramp stay in cabin space.
namespace MissionMesh {
using V=glm::vec3;
using Mesh=std::vector<AstronautMesh::Vertex>;
inline constexpr float ringHeight=RingDrive::axisHeight;

inline void Shell(Mesh& mesh,const std::vector<EnduranceModel::Vertex>& source,
                  bool ring,bool canopy=false){
    const auto point=[&](V p){return ring?V(p.x,ringHeight+p.z,-p.y):p;};
    for(size_t i=0;i<source.size();i+=3){
        const V a=point(source[i].position),b=point(source[i+1].position),c=point(source[i+2].position);
        V n=glm::cross(b-a,c-a);
        if(glm::dot(n,n)<1.e-16f)continue;
        n=glm::normalize(n);
        // The source loft mirrors its panes. The flight shader treats glass
        // as single-sided, so both halves must face away from the pilot.
        const bool reverse=canopy && glm::dot(n,a-PilotSeat::eye)<0.f;
        if(reverse)n=-n;
        const V finish=source[i].roughnessVisibilityMetallic;
        const int material=canopy?int(ExplorerMesh::Windscreen):
            finish.y<0.f?int(AstronautMesh::Lamp):
            finish.x<.16f?int(AstronautMesh::Visor):
            finish.z>.5f?int(AstronautMesh::Metal):
            finish.x>.8f?int(ExplorerMesh::Thermal):int(ExplorerMesh::Enamel);
        for(int j=0;j<3;++j){
            const auto& v=source[i+(reverse?2-j:j)];
            const float gain=std::abs(v.roughnessVisibilityMetallic.y);
            mesh.push_back({point(v.position),n,v.color*gain,0,float(material)});
        }
    }
}

// Carry the ring on its axial collar and two trussed side rails. Keep the
// area behind the ramp clear for an approaching Ranger under the outer rim.
inline void Yoke(Fleet::Builder& b){
    constexpr V ceramic(.76f,.79f,.78f),steel(.34f,.39f,.42f),seal(.043f,.056f,.067f);
    constexpr V amber(.96f,.32f,.055f),guide(.12f,.74f,1.f);
    constexpr float collar=ringHeight-5.1f,rail=ringHeight-3.1f;
    b.box({0,2.f,-.55f},{1.48f,.26f,1.94f},steel,Fleet::Metal,.13f);
    b.tube({0,2.23f,0},{0,collar+.08f,0},1.44f,ceramic,ExplorerMesh::Enamel);
    for(float h:{2.35f,collar-.12f}){
        b.tube({0,h-.12f,0},{0,h+.12f,0},1.64f,seal);
        if(b.detail)b.tube({0,h-.045f,0},{0,h+.045f,0},1.66f,amber);
    }
    for(float s:{-1.f,1.f}){
        const V rear(s*2.52f,1.03f,-2.65f),front(s*2.52f,.84f,.86f);
        const V aft(s*2.52f,rail,-2.09f),fore(s*2.52f,rail,2.09f);
        b.beam(rear,aft,.235f,.29f,ceramic,ExplorerMesh::Enamel,.07f);
        b.beam(front,fore,.235f,.29f,ceramic,ExplorerMesh::Enamel,.07f);
        b.tube(rear,fore,.127f,steel);
        b.tube(front,aft,.127f,steel);
        if(!b.detail)continue;
        for(V p:{fore,aft}){
            b.box(p,{.51f,.25f,.41f},steel,Fleet::Metal,.08f);
            b.box(p-V(0,.23f,0),{.37f,.055f,.33f},amber);
            b.box(p+V(.512f*s,0,0),{.018f,.05f,.24f},guide,Fleet::Light);
        }
        for(int j=0;j<3;++j){
            const float h=.24f*j+.23f;
            b.box(glm::mix(rear,aft,h),{.26f,.085f,.316f},seal,Fleet::Metal,.025f);
            b.box(glm::mix(front,fore,h),{.26f,.085f,.35f},seal,Fleet::Metal,.025f);
        }
    }
}

inline void Append(Mesh& mesh,int& doors,int& ramp,bool detailed,bool endurance,int* rotorEnd=nullptr){
    using ExplorerMesh::Airframe;
    if(endurance){
        const size_t start=mesh.size();
        Shell(mesh,EnduranceModel::Build(detailed),true);
        RingInterior::Carve(mesh,start);
        RingInterior::Append(mesh,detailed);
        RingInterior::Equipment(mesh,start,detailed);
        RingInterior::Glass(mesh);
        if(rotorEnd)*rotorEnd=int(mesh.size());
        Fleet::Builder builder{mesh,detailed};
        Yoke(builder);
        // Amber transit pad between the pressure hatch and the flight deck.
        for(float side:{-1.f,1.f}){
            builder.box({side*.75f,-1.017f,-2.86f},{.022f,.009f,.83f},{1,.44f,.05f},Fleet::Light);
            builder.box({0,-1.015f,-2.86f+side*.83f},{.76f,.009f,.022f},{1,.44f,.05f},Fleet::Light);
        }
    }else{
        const auto ranger=RangerModel::Build(detailed,true);
        Shell(mesh,ranger.hull,false);
        Shell(mesh,ranger.glass,false,true);
    }
    ExplorerMesh::Append(mesh,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         endurance?Airframe::Endurance:Airframe::Ranger);
}
} // namespace MissionMesh
