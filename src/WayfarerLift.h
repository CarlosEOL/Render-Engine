#pragma once
#include "VehicleBuilder.h"
#include "ExplorerMesh.h"

namespace Wayfarer {
// Split the pressure shell against the planes of the lift well. Each
// outside piece is final; only the inside polygon reaches the next plane.
// This also trims the ceiling lights and the little louvres on the roof.
inline int CutShaft(std::vector<AstronautMesh::Vertex>& batch,int first,int end,
                    glm::vec3 low,glm::vec3 high){
    using Vertex=AstronautMesh::Vertex;
    using V=glm::vec3;
    struct Plane {int axis;float edge,sign;};
    const Plane planes[]={{1,low.y,1},{1,high.y,-1},{0,low.x,1},{0,high.x,-1},{2,low.z,1},{2,high.z,-1}};
    std::vector<Vertex> hull;
    hull.reserve(end-first);
    auto emit=[&](const Vertex* p,int n){
        for(int j=2;j<n;++j){
            const V cross=glm::cross(p[j-1].position-p[0].position,p[j].position-p[0].position);
            if(glm::dot(cross,cross)>1.e-18f)hull.insert(hull.end(),{p[0],p[j-1],p[j]});
        }
    };
    for(int i=first;i<end;i+=3){
        const auto* t=batch.data()+i;
        const V lo=glm::min(t[0].position,glm::min(t[1].position,t[2].position));
        const V hi=glm::max(t[0].position,glm::max(t[1].position,t[2].position));
        if(glm::any(glm::lessThanEqual(hi,low)) || glm::any(glm::greaterThanEqual(lo,high))){
            hull.insert(hull.end(),t,t+3);
            continue;
        }
        if(glm::all(glm::greaterThanEqual(lo,low)) && glm::all(glm::lessThanEqual(hi,high)))continue;
        // A clipped triangle gains at most one vertex per plane.
        Vertex polygon[9]={t[0],t[1],t[2]},inside[9],outside[9];
        int count=3;
        for(const auto& plane:planes){
            int in=0,out=0;
            for(int j=0;j<count;++j){
                const auto& a=polygon[j];
                const auto& b=polygon[(j+1)%count];
                const float da=(a.position[plane.axis]-plane.edge)*plane.sign;
                const float db=(b.position[plane.axis]-plane.edge)*plane.sign;
                if(da>=0)inside[in++]=a;
                if(da<=0)outside[out++]=a;
                if((da<0 && db>0) || (da>0 && db<0)){
                    const float fraction=da/(da-db);
                    auto v=a;
                    v.position=glm::mix(a.position,b.position,fraction);
                    v.position[plane.axis]=plane.edge;
                    v.color=glm::mix(a.color,b.color,fraction);
                    const V normal=glm::mix(a.normal,b.normal,fraction);
                    if(glm::dot(normal,normal)>1.e-8f)v.normal=glm::normalize(normal);
                    inside[in++]=outside[out++]=v;
                }
            }
            emit(outside,out);
            if(in<3)break;
            count=in;
            std::copy_n(inside,count,polygon);
        }
    }
    const int change=int(hull.size())-(end-first);
    // Copy the short animated suffix verbatim so the door leaf ranges and
    // the telescoping ramp stay identical in both levels of detail.
    hull.insert(hull.end(),batch.begin()+end,batch.end());
    batch.resize(first);
    batch.insert(batch.end(),hull.begin(),hull.end());
    return change;
}

inline void OpenShaft(std::vector<AstronautMesh::Vertex>& batch,int first,int& doors,int& ramp){
    int change=CutShaft(batch,first,doors,{-.98f,1.25f,-3.48f},{.98f,3.f,-1.52f});
    constexpr float deck=ExplorerCabin::deck;
    change+=CutShaft(batch,first,doors+change,{-.98f,deck-.24f,-3.48f},{.98f,deck+.11f,-1.52f});
    doors+=change;ramp+=change;
}

// A sealed pocket under each lower landing takes the full thickness of
// the platform. A separate shutter covers it after the car clears the lip.
inline void Well(Fleet::Builder& b,float floor,float z,float half){
    constexpr glm::vec3 steel(.093f,.14f,.18f);
    b.box({0,floor-.26f,z},{half+.036f,.023f,half+.036f},steel,Fleet::Metal);
    for(float s:{-1.f,1.f}){
        b.box({s*(half+.018f),floor-.12f,z},{.018f,.12f,half+.036f},steel,Fleet::Metal);
        b.box({0,floor-.12f,z+s*(half+.018f)},{half,.12f,.018f},steel,Fleet::Metal);
    }
}

inline glm::mat4 TramTransform(float z){
    const float pitch=std::atan2(CargoDeck::Passage(z+.74f)-CargoDeck::Passage(z-.74f),1.48f);
    const auto base=glm::translate(glm::mat4(1),{0,CargoDeck::Passage(z)+ExplorerCabin::tramRise,z});
    const auto sled=glm::scale(glm::rotate(base,-pitch,{1,0,0}),{.78f,.18f,.74f});
    return glm::translate(sled,{0,-ExplorerCabin::upperDeck,2.5f});
}

namespace LiftDetail {
using V=glm::vec3;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Cabin;
inline constexpr V navy(.024f,.047f,.072f),teal(.048f,.17f,.19f),steel(.234f,.31f,.355f),
    gold(.84f,.522f,.168f),linen(.87f,.82f,.69f),ice(.16f,1.f,1.15f),warm(1.28f,.694f,.219f);
inline constexpr float z0=-2.5f;

// Illuminated double chevrons on a flat deck plate. The direction reverses
// on the upper landing, where the button returns the lift to the bridge.
inline void Chevrons(Fleet::Builder& b,float y,float z,float direction,V tint){
    for(float s:{-1.f,1.f})for(float d:{-.10f,.10f}){
        const V a(0,y,z+d+.116f*direction),c(.271f*s,y,z+d-.075f*direction);
        const V width(0,0,.068f*direction);
        b.quad(a,c,c-width,a-width,tint,Lamp);
    }
}

inline void Rim(Fleet::Builder& b,float y,V light){
    for(float s:{-1.f,1.f}){
        b.box({1.047f*s,y,z0},{.067f,.008f,1.114f},navy,Cabin);
        b.box({0,y,z0+1.047f*s},{.98f,.008f,.067f},navy,Cabin);
        b.box({1.047f*s,y+.009f,z0},{.02f,.003f,.881f},light,Lamp);
        b.box({0,y+.009f,z0+1.047f*s},{.881f,.003f,.02f},light,Lamp);
        if(b.detail)for(float t:{-1.f,1.f})
            b.box({s*1.047f,y+.01f,z0+1.047f*t},{.047f,.006f,.047f},gold,Metal);
    }
}
}

inline void Shaft(Fleet::Builder& b){
    using namespace LiftDetail;
    // The rails are recessed into the liners. No fixed part projects into
    // the 1.96 m opening between the top of the cabin and the upper deck.
    constexpr float low=1.55f,high=7.82f,mid=.5f*(low+high),half=.5f*(high-low);
    for(int i=0;i<4;++i){
        V normal=i==0?V(1,0,0):i==1?V(-1,0,0):i==2?V(0,0,1):V(0,0,-1);
        const V up(0,1,0),across=glm::cross(up,normal);
        const glm::mat3 axes(across,up,normal);
        auto plate=[&](float x,float y,float depth,V h,V tint,int material){
            b.box(V(0,y,z0)+across*x+normal*depth,h,tint,material,0,axes);
        };
        plate(0,mid,1.112f,{i<2?1.18f:1.044f,half,.068f},navy,Cabin);
        for(float s:{-1.f,1.f}){
            plate(s*.799f,mid,1.018f,{.088f,half,.031f},steel,Metal);
            plate(s*.797f,mid,.988f,{.024f,half,.007f},gold,Metal);
            plate(s*.672f,mid,1.029f,{.015f,half,.019f},i<2?ice:warm,Lamp);
        }
        for(int k=0;k<6;++k){
            const float step=half/3.f,y=low+(k+.5f)*step;
            plate(0,y,1.034f,{.599f,.5f*step-.037f,.017f},i<2?teal:steel,Cabin);
            if(!b.detail)continue;
            plate(0,y-.377f,1.011f,{.438f,.013f,.007f},navy,Cabin);
            for(float s:{-1.f,1.f})
                plate(.463f*s,y+.37f,1.008f,{.057f,.018f,.011f},k>2?warm:ice,Lamp);
        }
        for(float y:{low+.037f,high-.037f})
            plate(0,y,1.016f,{.98f,.037f,.036f},gold,Metal);
    }

    constexpr float floor=ExplorerCabin::deck;
    Well(b,floor,z0,.98f);
    Rim(b,floor+.021f,ice);
    Rim(b,8.205f,warm);
    // Flush landing markers remain visible while the car is below deck.
    for(float s:{-1.f,1.f}){
        Chevrons(b,8.218f,z0+s*1.57f,-s,warm);
        b.box({s*1.452f,.21f,z0},{.067f,.321f,.185f},steel,Cabin,.032f);
        b.box({s*1.379f,.21f,z0},{.015f,.29f,.158f},navy,Cabin,.012f);
        b.box({s*1.359f,.434f,z0},{.007f,.011f,.104f},ice,Lamp);
        b.tube({s*1.365f,.101f,z0},{s*1.344f,.101f,z0},.108f,gold,Metal,b.detail?24:10);
        b.tube({s*1.344f,.101f,z0},{s*1.336f,.101f,z0},.073f,ice,Lamp,b.detail?24:10);
        for(float arm:{-1.f,1.f}){
            const V a(1.358f*s,.35f,z0),c(1.358f*s,.277f,z0+.087f*arm),v(0,.025f,0);
            b.quad(a,c,c-v,a-v,warm,Lamp);
        }
    }
}

inline void Platform(Fleet::Builder& b){
    using namespace LiftDetail;
    // All trim travels with the car. Keep the top flush with the salon.
    b.box({0,8.103f,z0},{.98f,.079f,.98f},navy,Cabin,.014f);
    b.box({0,8.19f,z0},{.932f,.010f,.932f},teal,Cabin,.008f);
    Chevrons(b,8.202f,z0,-1.f,warm);
    for(float s:{-1.f,1.f}){
        b.box({.956f*s,8.19f,z0},{.018f,.01f,.97f},gold,Metal);
        b.box({0,8.19f,z0+.956f*s},{.935f,.01f,.018f},gold,Metal);
        b.box({.709f*s,8.021f,z0},{.048f,.005f,.761f},ice,Lamp);
        if(!b.detail)continue;
        b.box({.849f*s,8.201f,z0},{.012f,.002f,.809f},warm,Lamp);
        for(int k=0;k<7;++k)
            b.box({.62f*s,8.201f,z0+(k-3)*.226f},{.114f,.002f,.011f},steel,Metal);
        b.box({0,8.011f,z0+s*.852f},{.91f,.016f,.055f},steel,Metal);
        b.box({0,8.018f,z0+s*.401f},{.539f,.011f,.276f},linen,Cabin,.008f);
    }
}
}
