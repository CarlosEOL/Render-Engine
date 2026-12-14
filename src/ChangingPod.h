#pragma once
#include "VehicleBuilder.h"
#include "PickupItems.h"

namespace Fleet {
inline constexpr int changingPod=PickupMesh::end;
inline constexpr V projector{.49f,1.02f,.78f};
inline bool InsidePod(glm::dvec3 p){
    return std::abs(p.x)<.79 && p.z>-.76 && p.z<.56 && p.y>.15 && p.y<1.85;
}

// Open toward -Z, facing the player who deployed the station. Keep the
// threshold flush so the same geometry serves both suit and camera sweeps.
inline void ChangingPod(Builder& b){
    const V shell(.81f,.86f,.89f),rail(.085f,.116f,.15f),rubber(.018f,.032f,.063f);
    const V brass(.98f,.44f,.074f),cyan(.04f,.91f,1.36f),up(0,1,0);
    b.box({0,.024f,0},{1.19f,.024f,1.16f},rail,Metal,.018f);
    b.box({0,.053f,0},{.99f,.008f,1.135f},rubber,Rubber,.006f);
    b.ring({0,.061f,-.14f},up,.684f,.012f,cyan,Light);
    b.box({0,1.36f,1.12f},{1.141f,1.36f,.081f},shell,Paint,.046f);
    b.box({0,1.42f,1.018f},{.981f,1.13f,.036f},rubber,Metal,.028f);
    b.box({0,2.65f,0},{1.227f,.135f,1.166f},shell,Paint,.079f);
    b.box({0,2.507f,0},{.972f,.029f,.98f},rail,Metal,.019f);
    b.ring({0,2.475f,-.14f},up,.68f,.028f,cyan,Light);
    b.box({0,2.64f,-1.163f},{.744f,.085f,.02f},rubber,Rubber,.015f);
    for(float s:{-1.f,1.f}){
        b.box({1.109f*s,1.266f,.04f},{.093f,1.25f,.896f},rail,Metal,.057f);
        b.box({1.013f*s,1.376f,0},{.024f,.87f,.683f},shell,Paint,.018f);
        for(float z:{-.955f,.954f}){
            const V stanchion(1.097f*s,1.334f,z);
            b.box(stanchion,{.14f,1.333f,.161f},shell,Paint,.071f);
            b.box(stanchion-V(0,0,.156f),{.075f,1.05f,.013f},rail,Metal,.011f);
            b.box(stanchion-V(0,0,.17f),{.021f,.98f,.005f},cyan,Light);
            for(float y:{.19f,2.39f})
                b.box({1.097f*s,y,z},{.155f,.089f,.175f},brass,Paint,.035f);
        }
        b.tube({.97f*s,.3f,.844f},{.97f*s,2.378f,.844f},.025f,cyan,Light);
        if(b.detail)for(int i=0;i<12;++i)
            b.box({.982f*s,.796f+.103f*i,.37f},{.009f,.008f,i%3?.066f:.137f},rail,Metal);
    }
    for(int j=0;j<2;++j){
        const V p=projector+up*(.976f*j);
        b.tube(p-up*.124f,p-up*.021f,.254f,rail,Metal);
        b.tube(p-up*.021f,p,.221f,cyan,Light);
    }
    b.box({-.432f,1.408f,.942f},{.334f,.411f,.065f},rail,Metal,.027f);
    b.box({-.432f,1.408f,.868f},{.30f,.375f,.018f},rubber,Glass,.009f);
    for(int i=0;i<5;++i){
        const V p(-.428f,1.65f-.121f*i,.845f);
        b.box(p,{.211f,.015f,.005f},i?cyan:brass,Light);
        b.box({-.272f,p.y-.04f,p.z},{.056f,.005f,.005f},shell,Paint);
    }
    for(float s:{-1.f,1.f}){
        const V a(s*.19f,2.64f,-1.191f);
        b.beam(a,a+V(-s*.066f,.046f,0),.008f,.006f,cyan,Light);
        b.beam(a,a+V(-s*.066f,-.046f,0),.008f,.006f,cyan,Light);
    }
    b.box({0,2.64f,-1.192f},{.049f,.039f,.007f},brass,Light);
}
}
