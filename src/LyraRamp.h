#pragma once
#include "ExplorerCabin.h"
#include "VehicleBuilder.h"
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

namespace LyraRamp {
using V=glm::vec3;
inline constexpr float length=ExplorerCabin::foldingLength;
inline constexpr V hinge{0,ExplorerCabin::deck,ExplorerCabin::sill};
struct Pose {
    glm::mat4 leaf{1};
    glm::mat4 panels[2]{glm::mat4(1),glm::mat4(1)};
    bool extended=false;
};

// The pressure leaf is baked upright in hull coordinates for closed previews.
// Its inner face rotates out to become the first tread of the boarding ramp.
inline Pose Sample(float hatch,float travel,float rampFoot){
    Pose pose;
    if(hatch<=0)return pose;
    constexpr float span=ExplorerCabin::sill-ExplorerCabin::edge;
    const float drop=ExplorerCabin::deck-rampFoot;
    const float slope=std::atan2(drop,span);
    const auto base=glm::translate(glm::mat4(1),hinge);
    const auto angle=-(glm::half_pi<float>()+slope)*glm::smoothstep(0.f,.999f,hatch);
    pose.leaf=glm::translate(glm::rotate(base,angle,V(1,0,0)),-hinge);
    if(hatch<.999f || travel<=0)return pose;
    pose.extended=true;
    const auto lowered=glm::rotate(base,-slope,V(1,0,0));
    const float fraction=ExplorerCabin::FoldingExtension(hatch,travel,rampFoot);
    const float reach=std::max(0.f,std::hypot(span,drop)*fraction-length)*.5f;
    // Keep the rail spacing between treads constant on ordinary grades.
    // On steep landings pay out extra rail to preserve the joint overlap.
    const float panelLength=std::max(length,reach+.095f);
    for(int i=0;i<2;++i){
        const float start=length+(i+1)*reach-panelLength;
        const float width=glm::mix(.902f-i*.02f,ExplorerCabin::rampHalfWidth-.008f*i,
                                   glm::smoothstep(.22f,.64f,start));
        pose.panels[i]=glm::scale(glm::translate(lowered,V(0,0,-start)),
                                  V(width,1,panelLength/length));
    }
    return pose;
}

// One broad faired door with a flush wing motif outside and a treaded
// surface inside. All relief stays clear of the fixed jambs and header.
inline void Append(Fleet::Builder& b,int& ramp,int cabin,int enamel){
    constexpr V ink(.026f,.046f,.062f),slate(.112f,.16f,.207f),pearl(.891f,.85f,.725f),
                gold(.87f,.528f,.219f),steel(.316f,.386f,.439f),light(.53f,1.05f,1.19f);
    constexpr float half=ExplorerCabin::halfDoor-.002f;
    constexpr int metal=AstronautMesh::Metal,lamp=AstronautMesh::Lamp;
    const auto at=[](float x,float h,float z){return hinge+V(x,h,z);};
    b.box(at(0,length*.5f,-.057f),{half,length*.5f,.057f},ink,cabin,.012f);
    b.box(at(0,1.079f,-.12f),{.886f,1.036f,.009f},pearl,enamel,.007f);
    b.box(at(0,1.074f,-.132f),{.762f,.19f,.006f},ink,enamel,.005f);
    for(float s:{-1.f,1.f}){
        b.box(at(s*.823f,1.078f,-.134f),{.012f,.938f,.006f},gold,metal);
        b.box(at(s*.849f,1.078f,.009f),{.057f,1.02f,.012f},steel,metal,.008f);
        b.box(at(s*.849f,1.078f,.022f),{.012f,.908f,.002f},light,lamp);
        for(int j=0;j<3;++j){
            const float x=.68f-.113f*j,h=1.161f-.067f*j;
            b.beam(at(s*.18f,h-.038f,-.144f),at(s*x,h+.027f,-.144f),
                   .007f,.013f,j?gold:light,j?metal:lamp);
        }
        b.tube(at(s*.63f,.021f,-.049f),at(s*.93f,.021f,-.049f),.069f,steel,metal);
        b.tube(at(s*.684f,.021f,-.049f),at(s*.741f,.021f,-.049f),.072f,gold,metal);
    }
    b.ring(at(0,1.074f,-.147f),{0,0,1},.133f,.012f,gold,metal);
    b.tube(at(0,1.074f,-.138f),at(0,1.074f,-.144f),.07f,light,lamp);
    if(b.detail)for(int j=0;j<8;++j){
        const float h=.164f+.26f*j;
        b.box(at(0,h,.004f),{.767f,.105f,.005f},slate,cabin,.004f);
        for(float s:{-1.f,1.f})
            b.beam(at(s*.026f,h+.027f,.011f),at(s*.706f,h-.031f,.011f),
                   .003f,.011f,j%4?steel:gold,metal);
    }

    // Equal vertex ranges for the two sliding stages. Each top is inset
    // by a few millimetres, so the exposed overlap never shares a plane.
    ramp=int(b.vertices.size());
    for(int stage=0;stage<2;++stage){
        const float y=-.009f*(stage+1),depth=stage?.042f:.076f;
        constexpr float heel=length-.32f;
        const V a(1,y,-heel),c(1,y-depth,-heel),d(1,stage?0.f:y,-length),w(2,0,0);
        b.box({0,y-depth*.5f,-heel*.5f},{1,depth*.5f,heel*.5f},slate,cabin);
        b.quad(a-w,a,d,d-w,steel,metal);
        b.quad(c,c-w,d-w,d,ink,cabin);
        b.tri(a,c,d,steel,metal);
        b.tri(a-w,d-w,c-w,steel,metal);
        for(float s:{-1.f,1.f}){
            b.box({.921f*s,y+.002f,-.916f},{.049f,.003f,.889f},gold,metal);
            b.box({.921f*s,y+.006f,-.913f},{.012f,.001f,.85f},light,lamp);
        }
        if(b.detail)for(int j=0;j<7;++j)
            b.box({0,y+.002f,-.138f-.255f*j},{.821f,.003f,.084f},ink,cabin);
    }
}
}
