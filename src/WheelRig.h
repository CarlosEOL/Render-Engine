#pragma once
#include "FormulaClass.h"
#include <array>
#include <initializer_list>

namespace WheelRig {
struct Pose {float travel=0,angle=0,steer=0;};
using Poses=std::array<Pose,8>;
struct Hub {
    double x=0,z=0,radius=0;
    bool steers=false,driven=true;
};
struct Layout {
    int count=0;
    std::array<Hub,8> hubs{};
};

// Metres in the vehicle frame, +Z forward. Keep the order and float
// coordinates of the mesh builders so pose i drives wheel i at both LODs.
inline constexpr Layout For(int model){
    Layout rig;
    const auto add=[&](float x,float z,float radius,bool steers=false,bool driven=true){
        rig.hubs[rig.count++]={x,z,radius,steers,driven};
    };
    if(model==2){
        add(0,-.89f,.45f);
        add(0,.91f,.43f,true,false);
        return rig;
    }
    for(float side:{-1.f,1.f}){
        if(Formula::Car(model)){
            const float z=Formula::Get(model).wheelbase*.5f;
            add(.812f*side,-z,.36f,false,true);
            add(.838f*side,z,.357f,true,false);
        }else if(model==0){
            for(float z:{-1.94f,-.22f,1.92f})add(side*1.36f,z,.54f,z>0);
        }else if(model==1){
            for(float end:{-1.f,1.f})add(side*.983f,end*1.106f,.388f,end>0);
        }else if(model==4){
            // Atlas uses the two low rollers under each track. Contact is
            // at the belt centre, not the decorative outboard hub face.
            for(float end:{-1.f,1.f})for(int i=1;i<=2;++i)
                add(side*1.255f,end*1.493f+(i-1.5f)*.618f,.302f);
        }else if(model==5){
            for(int i=0;i<3;++i)add(side*.699f,-.991f+i*.73f,.307f,i==2);
        }
    }
    return rig;
}
}
