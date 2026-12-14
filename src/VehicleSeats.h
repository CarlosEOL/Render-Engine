#pragma once
#include "FormulaClass.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// Vehicle-local metres, measured up from the tyre contact plane and
// forward along +Z. The same hard points drive the cab mesh and suit IK.
namespace VehicleSeats {
using V=glm::vec3;
struct Station {
    V pelvis;
    V grip;   // Positive-X palm centre, relative to pelvis.
    V ankle;  // Positive-X boot pivot, relative to pelvis.
    float lean;
    float approach;
};
inline constexpr Station stations[]={
    {{.51f,1.477f,.834f},  {.282f,.33f,.53f}, {.16f,-.417f,.457f},.11f,2.10f}, // Meridian
    {{.338f,1.094f,-.05f},{.276f,.33f,.53f}, {.16f,-.345f,.457f},.11f,1.67f}, // Pioneer
    {{0,1.149f,-.232f},   {.38f,.255f,.534f},{.36f,-.633f,.142f},.31f,1.02f}, // Kestrel
    {{0,1.066f,-.175f},   {.38f,.215f,.515f},{.374f,-.46f,.207f},.23f,1.40f}, // Flux
    {{.55f,1.765f,1.734f},{.282f,.33f,.53f}, {.16f,-.414f,.457f},.11f,2.19f}, // Atlas
    {{0,1.222f,.197f},    {.282f,.33f,.53f}, {.16f,-.417f,.457f},.11f,1.35f}  // Scout
};
inline constexpr int count=sizeof(stations)/sizeof(Station);
inline constexpr bool Bike(int model){return model==2 || model==3;}
inline constexpr bool HasChildSeat(int model){return model==0 || model==1 || model==4;}
// Deck beneath the passenger's boots, aligned with the +Z seated rig.
inline constexpr V ChildDeck(int model){
    return model==0?V(-.501f,1.31f,1.02f):model==1?V(-.338f,.68f,-.125f):V(-.584f,1.58f,1.775f);
}
// Rear platform on the cabin, cargo case or tail rack, in vehicle metres.
inline constexpr V PodBase(int model){
    constexpr V mounts[]={{.57f,2.817f,-1.67f},{.334f,1.165f,-1.147f},
                          {0,1.12f,-1.025f},{0,1.138f,-1.05f},
                          {.815f,2.30f,-1.162f},{.221f,1.018f,-1.246f}};
    return mounts[model];
}
inline constexpr V CompanionMount(int model){return PodBase(model)+V(0,.210f,0);}
inline glm::mat4 StandPose(int model,float folded){
    // Centre stand swings aft. The speeder's four landing legs telescope.
    const V hinge=model==2?V(0,.363f,-.235f):V(0,.5f,0);
    auto m=glm::translate(glm::mat4(1),hinge);
    if(model==2)m=glm::rotate(m,1.13f*folded,V(1,0,0));
    else m=glm::scale(m,V(1,1-.71f*folded,1));
    return glm::translate(m,-hinge);
}
inline constexpr Station raceSeat{{0,.302f,.032f},{.203f,.286f,.383f},{.133f,.012f,.723f},-.37f,1.32f};
inline constexpr const Station& Seat(int model){return Formula::Car(model)?raceSeat:stations[model];}
inline constexpr V Pelvis(int model){return Seat(model).pelvis;}
inline constexpr float Lean(int model){return Seat(model).lean;}
inline constexpr V Grip(int model,float side){
    const V p=Seat(model).grip;
    return Pelvis(model)+V(side*p.x,p.y,p.z);
}
inline constexpr V Ankle(int model,float side){
    const V p=Seat(model).ankle;
    return Pelvis(model)+V(side*p.x,p.y,p.z);
}
inline constexpr V JuniorAnkle(int model,float side){
    return Pelvis(model)+V(.307f*side,-.288f,.08f);
}
inline constexpr V Stand(int model,float side){
    return {side*Seat(model).approach,.91f,Pelvis(model).z};
}
}
