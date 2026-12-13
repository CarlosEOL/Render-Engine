#pragma once
#include "SurveyRovers.h"
#include "SurfaceBikes.h"
#include "UtilityVehicles.h"
#include "SurfaceProps.h"
#include "PickupCollectibles.h"
#include "PickupEquipment.h"
#include <array>

namespace Fleet {
enum class Kind { Vehicle, Prop };
struct Vehicle {
    const char* label;
    V halfSize;
    void (*generate)(Builder&);
    const char* tags="";
    Kind kind=Kind::Vehicle;
};
template<PickupMesh::Kind kind>
inline Vehicle Pickup(const char* label,const char* tags){
    return {label,PickupMesh::mount(kind).half,[](Builder& b){
        const auto start=b.vertices.size();
        if constexpr(kind<PickupMesh::Kind::Pulse)PickupMesh::AppendCollectible(b.vertices,kind,b.detail);
        else PickupMesh::AppendEquipment(b.vertices,kind,b.detail);
        constexpr auto binding=PickupMesh::mount(kind);
        const auto rotation=binding.rest();
        for(size_t i=start;i<b.vertices.size();++i){
            auto& v=b.vertices[i];
            v.position=rotation*v.position+binding.origin;
            v.normal=rotation*v.normal;
        }
    },tags,Kind::Prop};
}
inline const std::array<Vehicle,PickupMesh::end> models{{
    {"Meridian expedition rover",{1.60f,1.875f,2.79f},Meridian,"vehicle rover expedition exploration transport truck"},
    {"Pioneer survey rover",{1.16f,1.23f,1.82f},Pioneer,"vehicle rover scout survey science buggy"},
    {"Kestrel trail bike",{.52f,.765f,1.37f},Kestrel,"vehicle bike motorbike motorcycle trail wheels"},
    {"Flux speeder",{.9f,.67f,1.8f},Flux,"vehicle bike speeder hoverbike hover transport"},
    {"Atlas cargo crawler",{1.69f,1.52f,3.15f},Atlas,"vehicle crawler tracked cargo hauler freight truck"},
    {"Scout sampling robot",{.85f,.975f,1.475f},Scout,"vehicle scout robot rover sampling science drone"},
    {"Cargo crate",{.63f,.43f,.46f},CargoCrate,"prop crate box cargo freight storage container",Kind::Prop},
    {"Storage barrel",{.33f,.47f,.33f},StorageBarrel,"prop barrel drum storage tank container canister",Kind::Prop},
    Pickup<PickupMesh::Kind::Crew>("Crew keycard","pickup access card blue"),
    Pickup<PickupMesh::Kind::Science>("Science keycard","pickup access card green"),
    Pickup<PickupMesh::Kind::Command>("Command keycard","pickup access card orange"),
    Pickup<PickupMesh::Kind::Quartz>("Quartz cluster","pickup mineral crystal sample"),
    Pickup<PickupMesh::Kind::Copper>("Native copper","pickup mineral ore sample"),
    Pickup<PickupMesh::Kind::Amethyst>("Amethyst cluster","pickup mineral crystal sample"),
    Pickup<PickupMesh::Kind::Pulse>("Pulse","pickup sci-fi weapon prop"),
    Pickup<PickupMesh::Kind::Arc>("Arc","pickup sci-fi weapon prop"),
    Pickup<PickupMesh::Kind::Miner>("Mining laser gun","pickup tool miner prop"),
    Pickup<PickupMesh::Kind::Sheath>("Sheathed utility knife","pickup tool case leg compact prop")
}};
}
