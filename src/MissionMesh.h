#pragma once
#include "ExplorerMesh.h"
#include "RangerModel.h"
#include "VehicleBuilder.h"
#include "RingInterior.h"
#include "WayfarerLift.h"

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

// A pressurised spoke rotates with the marked bay. The swivel chamber
// surrounds the axis, leaving room for the car to turn through 90 degrees.
inline void LiftSpoke(Mesh& mesh,int first,bool detailed){
    constexpr float h=ringHeight,end=RingInterior::ceiling;
    const auto cut=[&](V low,V high){Wayfarer::CutShaft(mesh,first,int(mesh.size()),low,high);};
    // Carve the swept diagonal of the stationary square liner. Otherwise its
    // corners poke into the rotating structure twice per quarter revolution.
    cut({-1.23f,h-5.6f,-1.23f},{1.23f,h,1.23f});
    cut({-1.54f,h-1.54f,-1.54f},{1.54f,h+1.54f,1.54f});
    constexpr float bore=1.15f;
    cut({0,h-bore,-bore},{end+.085f,h+bore,bore});
    Fleet::Builder b{mesh,detailed};
    constexpr V steel(.12f,.17f,.23f),paint(.66f,.71f,.72f),ice(.32f,.82f,1.f),gold(1,.39f,.06f),
        seal(.027f,.043f,.064f),teal(.033f,.19f,.22f),warm(1.12f,.78f,.46f);
    b.box({0,h+1.58f,0},{1.63f,.04f,1.63f},paint);
    b.box({-1.58f,h,0},{.04f,1.54f,1.63f},steel);
    for(float s:{-1.f,1.f}){
        b.box({0,h,1.58f*s},{1.54f,1.54f,.04f},steel);
        b.box({0,h-1.58f,s*1.18f},{1.54f,.04f,.38f},paint);
        b.box({s*1.18f,h-1.58f,0},{.38f,.04f,.8f},paint);
        b.box({1.58f,h+s*1.345f,0},{.04f,.195f,1.54f},steel);
        b.box({1.58f,h,s*1.345f},{.04f,bore,.195f},steel);
        b.box({0,h+1.52f,s*1.32f},{1.37f,.018f,.045f},gold,Fleet::Light);
        const float mid=(end+1.54f)*.5f,half=(end-1.54f)*.5f;
        b.box({mid,h+s*1.21f,0},{half,.06f,1.27f},seal);
        b.box({mid,h,s*1.21f},{half,bore,.06f},seal);
        for(float t:{-1.f,1.f}){
            b.box({mid,h+s*1.095f,t*1.095f},{half,.055f,.055f},steel,Fleet::Metal);
            b.box({mid,h+s*1.079f,t*1.03f},{half,.027f,.009f},warm,Fleet::Light);
        }
        constexpr int panels=24;
        constexpr float span=(end-1.62f)/panels;
        for(int j=0;j<panels;++j){
            const float x=1.62f+(j+.5f)*span;
            const auto mark=j%3==2?gold:ice;
            b.box({x,h+s*1.126f,0},{span*.48f,.024f,1.027f},paint,6,.02f);
            b.box({x,h,s*1.126f},{span*.48f,1.027f,.024f},teal,6,.02f);
            b.box({x,h,s*1.087f},{span*.477f,.047f,.014f},steel,Fleet::Metal);
            b.box({x,h+s*1.09f,0},{span*.32f,.01f,.033f},mark,Fleet::Light);
            if(!detailed)continue;
            for(float t:{-1.f,1.f}){
                b.box({x,h+t*.548f,s*1.087f},{span*.404f,.36f,.014f},paint,6,.011f);
                b.box({x,h+t*.85f,s*1.066f},{span*.299f,.013f,.006f},steel);
                b.box({x,h+s*1.09f,.77f*t},{span*.443f,.012f,.076f},steel);
                for(int k=0;k<3;++k)
                    b.box({x-.56f+k*.113f,h+s*1.073f,.77f*t},{.028f,.005f,.051f},k<=j%3?mark:seal,Fleet::Light);
            }
            for(float t:{-1.f,1.f})
                b.beam({x-.24f,h+t*.175f,s*1.052f},{x+.06f,h,s*1.052f},.02f,.018f,mark,Fleet::Light);
        }
    }
}

// Low-profile magnetic sled. No overhead cage across the helmet or jump arc.
inline void LiftCar(Fleet::Builder& b){
    constexpr V steel(.13f,.19f,.24f),gold(.97f,.44f,.07f),ice(.23f,.88f,1.f);
    b.box({0,-.907f,0},{.476f,.021f,.574f},steel,Fleet::Metal,.015f);
    b.box({0,-.883f,0},{.409f,.003f,.531f},{.036f,.095f,.128f},6);
    for(float s:{-1.f,1.f}){
        b.box({s*.445f,-.883f,0},{.016f,.003f,.516f},gold,Fleet::Light);
        b.box({0,-.883f,s*.549f},{.407f,.003f,.008f},ice,Fleet::Light);
        if(b.detail)for(int j=-4;j<=4;++j)
            b.box({.341f*s,-.879f,j*.104f},{.041f,.001f,.009f},steel,Fleet::Metal);
    }
}

inline void Append(Mesh& mesh,int& doors,int& ramp,bool detailed,bool endurance,int* rotorEnd=nullptr,
                   ShipLandingGear::Parts* movingGear=nullptr){
    using ExplorerMesh::Airframe;
    int fixedStart=0;
    if(endurance){
        const size_t start=mesh.size();
        Shell(mesh,EnduranceModel::Build(detailed),true);
        RingInterior::Carve(mesh,start);
        RingInterior::Append(mesh,detailed);
        RingInterior::Equipment(mesh,start,detailed);
        LiftSpoke(mesh,int(start),detailed);
        Fleet::Builder habitat{mesh,detailed};
        RingInterior::Habitat(habitat);
        RingInterior::Glass(mesh);
        fixedStart=int(mesh.size());
        if(rotorEnd)*rotorEnd=int(mesh.size());
        Fleet::Builder builder{mesh,detailed};
        Yoke(builder);
        // Amber transit pad between the pressure hatch and the flight deck.
        for(float side:{-1.f,1.f}){
            builder.box({side*.75f,-1.017f,RingDeck::padZ},{.022f,.009f,.83f},{1,.44f,.05f},Fleet::Light);
            builder.box({0,-1.015f,RingDeck::padZ+side*.83f},{.76f,.009f,.022f},{1,.44f,.05f},Fleet::Light);
            builder.box({side*.83f,4.50f,0},{.03f,2.95f,.86f},V(.17f,.24f,.29f));
            builder.box({0,4.50f,side*.83f},{.8f,2.95f,.03f},V(.32f,.41f,.49f));
            for(int i=0;i<6;++i)
                builder.box({0,1.85f+i,side*.792f},{.49f,.025f,.008f},{1,.44f,.05f},Fleet::Light);
        }
    }else{
        const auto ranger=RangerModel::Build(detailed,true);
        Shell(mesh,ranger.hull,false);
        Shell(mesh,ranger.glass,false,true);
    }
    ExplorerMesh::Append(mesh,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         endurance?Airframe::Endurance:Airframe::Ranger,movingGear);
    if(endurance){
        const int change=Wayfarer::CutShaft(mesh,fixedStart,doors,{-.79f,1.25f,-.79f},{.79f,5.f,.79f});
        doors+=change;ramp+=change;
    }
}
} // namespace MissionMesh
