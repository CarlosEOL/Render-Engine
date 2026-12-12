#pragma once
#include "SurveyRovers.h"
#include "SurfaceBikes.h"
#include "UtilityVehicles.h"
#include "SurfaceProps.h"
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
inline const std::array<Vehicle,8> models{{
    {"Meridian expedition rover",{1.60f,1.875f,2.79f},Meridian,"vehicle rover expedition exploration transport truck"},
    {"Pioneer survey rover",{1.16f,1.23f,1.82f},Pioneer,"vehicle rover scout survey science buggy"},
    {"Kestrel trail bike",{.52f,.765f,1.37f},Kestrel,"vehicle bike motorbike motorcycle trail wheels"},
    {"Flux speeder",{.9f,.67f,1.8f},Flux,"vehicle bike speeder hoverbike hover transport"},
    {"Atlas cargo crawler",{1.69f,1.52f,3.15f},Atlas,"vehicle crawler tracked cargo hauler freight truck"},
    {"Scout sampling robot",{.85f,.975f,1.475f},Scout,"vehicle scout robot rover sampling science drone"},
    {"Cargo crate",{.63f,.43f,.46f},CargoCrate,"prop crate box cargo freight storage container",Kind::Prop},
    {"Storage barrel",{.33f,.47f,.33f},StorageBarrel,"prop barrel drum storage tank container canister",Kind::Prop}
}};
}
