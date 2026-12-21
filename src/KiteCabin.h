#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"

namespace KiteCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V bone(.86f,.841f,.762f),navy(.017f,.049f,.106f),seal(.011f,.019f,.029f);
constexpr V orange(.978f,.162f,.026f),mint(.207f,1.16f,.832f),alloy(.46f,.55f,.60f);
constexpr V x(1,0,0),y(0,1,0),z(0,0,1);
constexpr auto bay=ExplorerCabin::kiteEquipment;

// One rolled surround spans two wall stations. The inboard handle sets
// the aisle limit. The upper edge stays below the existing vault lights.
inline void surround(Builder& b){
    constexpr float mid=(bay.z0+bay.z1)*.5f;
    constexpr float half=(bay.z1-bay.z0)*.5f-.024f;
    auto rim=[](int i,float depth,float inset){
        i%=24;
        const float a=1.57079633f*(i/6+(i%6)*.2f);
        const float r=.224f-.6f*inset;
        return V(bay.x0+depth,(i<12?1.f:-1.f)*(1.027f-inset-r)+r*std::sin(a),
                 mid+(i<6 || i>=18?1.f:-1.f)*(half-inset-r)+r*std::cos(a));
    };
    for(int i=0;i<24;++i){
        auto strip=[&](float d,float u,float e,float v,V tint,int mat=Cabin){
            b.quad(rim(i,d,u),rim(i+1,d,u),rim(i+1,e,v),rim(i,e,v),tint,mat);
        };
        strip(.5f,0,.127f,0,bone);
        strip(.127f,0,.075f,.029f,bone);
        strip(.075f,.029f,.052f,.068f,orange);
        strip(.052f,.068f,.052f,.121f,navy);
        strip(.052f,.121f,.055f,.134f,mint,Lamp);
        strip(.055f,.134f,.097f,.169f,alloy,Metal);
        strip(.097f,.169f,.437f,.194f,navy);
        b.tri({bay.x0+.437f,0,mid},rim(i,.437f,.194f),rim(i+1,.437f,.194f),seal,Cabin);
    }
    // The orange grip can be reached from the jump seat side of the aisle.
    constexpr V grip(bay.x0+.022f,0,mid+.095f);
    b.box({1.335f,0,grip.z},{.148f,.846f,.048f},navy,Cabin,.032f);
    for(float s:{-1.f,1.f}){
        const V end=grip+s*.514f*y;
        b.tube(end+.14f*x,end+.045f*x,.034f,alloy,Metal,12);
        b.tube(end+.045f*x,end-s*.051f*y,.025f,seal,Cabin,10);
    }
    b.tube(grip-.466f*y,grip+.466f*y,.022f,orange,Cabin,12);
}

// Six tapered rays mark the recovery kit both from the ramp and from a
// seated passenger's eye line.
inline void badge(Builder& b,V centre,V outward,float radius){
    b.tube(centre,centre+.008f*outward,radius,navy,Cabin,24);
    const auto frame=Builder::axes(outward);
    const V p=centre+.009f*outward;
    for(int i=0;i<6;++i){
        const V a=radius*(frame*Builder::circle(i,6)),h=glm::cross(outward,a);
        b.quad(p+.29f*a-.135f*h,p+.79f*a-.088f*h,p+.79f*a+.088f*h,p+.29f*a+.135f*h,bone,Cabin);
    }
    b.tube(p,p+.005f*outward,.21f*radius,mint,Lamp,12);
}

inline void cylinders(Builder& b){
    for(float s:{-1.f,1.f}){
        const V c(1.273f,0,-1.620f+s*.191f);
        auto at=[&](float h){return c+h*y;};
        b.tube(at(-.837f),at(-.591f),.149f,navy,Cabin,16);
        b.cone(at(-.591f),at(-.53f),.139f,.153f,alloy,Metal);
        b.tube(at(-.53f),at(.346f),.153f,bone,Cabin);
        b.cone(at(.346f),at(.414f),.153f,.132f,orange,Cabin);
        b.cone(at(.414f),at(.468f),.132f,.065f,orange,Cabin);
        b.tube(at(.468f),at(.615f),.053f,alloy,Metal);
        b.tube(at(.615f),at(.661f),.08f,navy,Cabin,10);
        b.tube(at(.661f),at(.683f),.07f,orange,Cabin,10);
        // Both restraints terminate in the backing plate.
        for(float h:{-.41f,.223f}){
            b.box(at(h)+.168f*x,{.043f,.043f,.122f},alloy,Metal,.018f);
            b.tube(at(h-.048f),at(h+.048f),.161f,navy,Cabin);
            b.box(at(h)-.162f*x,{.012f,.034f,.049f},alloy,Metal,.009f);
            b.box(at(h)-.175f*x,{.006f,.021f,.021f},orange,Cabin);
        }
        const V gauge=at(.549f)-.154f*x;
        b.tube(at(.549f),gauge+.038f*x,.04f,alloy,Metal,12);
        b.cone(gauge+.038f*x,gauge,.074f,.083f,alloy,Metal);
        b.tube(gauge,gauge-.008f*x,.067f,navy,Cabin);
        for(int i=-3;i<=3;++i){
            const float a=.594f*i;
            const V dir=y*std::cos(a)+z*std::sin(a);
            b.beam(gauge-.010f*x+dir*.043f,gauge-.010f*x+dir*.057f,.003f,.003f,
                   i< -1?orange:mint,Lamp);
        }
        b.beam(gauge-.016f*x,gauge-.016f*x+.025f*y+.032f*z,.003f,.004f,bone,Cabin);
    }
}

inline void tether(Builder& b){
    const V hub(1.217f,.283f,-2.61f);
    b.tube(hub+.264f*x,hub+.036f*x,.43f,navy,Cabin,28);
    b.tube(hub+.036f*x,hub+.02f*x,.39f,seal,Cabin,28);
    // Four turns of a continuous orange line. The free end runs down
    // into the retaining shoe below the spool.
    V prev[6];
    for(int i=0;i<=112;++i){
        const float t=i/112.f,a=t*25.132741f;
        const V radial=z*std::sin(a)-y*std::cos(a);
        const V p=hub+radial*(.13f+.208f*t);
        V next[6];
        for(int j=0;j<6;++j){
            const auto arc=Builder::circle(j,6);
            next[j]=p+.024f*(arc.x*x+arc.y*radial);
        }
        if(i)for(int j=0;j<6;++j)b.quad(prev[j],next[j],next[(j+1)%6],prev[(j+1)%6],orange,Cabin);
        for(int j=0;j<6;++j)prev[j]=next[j];
    }
    b.box(hub-.38f*y,{.043f,.056f,.067f},alloy,Metal,.013f);
    b.ring(hub,-x,.398f,.025f,alloy,Metal);
    b.cone(hub+.025f*x,hub-.079f*x,.129f,.102f,bone,Cabin);
    for(int i=0;i<3;++i){
        const V dir=Builder::circle(i,3);
        const V spoke=y*dir.x+z*dir.y;
        b.beam(hub-.059f*x+.104f*spoke,hub-.022f*x+.4f*spoke,.026f,.019f,alloy,Metal,.009f);
    }
    b.tube(hub-.079f*x,hub-.102f*x,.069f,navy,Cabin);
    b.tube(hub-.102f*x,hub-.111f*x,.035f,mint,Lamp);
}
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    using namespace detail;
    surround(b);
    cylinders(b);
    tether(b);
    badge(b,{1.333f,.51f,bay.z0+.025f},-z,.127f);
    // A soft rescue case sits in the lower cradle below the reel.
    const V kit(1.294f,-.49f,-2.61f);
    b.box(kit,{.183f,.273f,.449f},orange,Fleet::Fabric,.073f);
    for(float s:{-1.f,1.f}){
        b.box(kit+s*.303f*z,{.191f,.281f,.038f},navy,Fleet::Fabric,.029f);
        b.box(kit+s*.303f*z-.194f*x,{.014f,.051f,.045f},alloy,Metal,.009f);
    }
    badge(b,kit-.182f*x,-x,.164f);
}
}
