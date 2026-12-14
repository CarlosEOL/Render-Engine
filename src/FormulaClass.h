#pragma once
#include "PickupItems.h"

// Existing vehicle, inventory and station IDs are part of the network protocol.
namespace Formula {
inline constexpr int first=PickupMesh::end+1, count=3, end=first+count;
inline constexpr bool Car(int id){return id>=first && id<end;}
struct Spec {
    double kilograms,speed,torque;
    float wheelbase;
};
inline constexpr Spec cars[count]={{812,94,2180,3.48f},{798,91,2310,3.36f},{826,98,2060,3.58f}};
inline constexpr const Spec& Get(int id){return cars[id-first];}
}
