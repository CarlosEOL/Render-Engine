#pragma once
#include "LuxuryLayout.h"
#include "VehicleBuilder.h"

namespace LuxuryMesh {
// Table settings and the item raised to the mouth share a single model.
// The origin is the grip, with the rim or the end of a skewer above it.
inline void Serve(Fleet::Builder& b,glm::vec3 centre,int item){
    using V=glm::vec3;
    const V up(0,1,0),silver(.696f,.757f,.808f),gold(.968f,.677f,.238f);
    const V cream(.997f,.894f,.669f),cocoa(.163f,.051f,.024f);
    auto turn=[&](float y,float top,float r,float end,V tint,int material=Fleet::Matte){
        b.cone(centre+y*up,centre+top*up,r,end,tint,material,b.detail?12:7);
    };
    if(item==Flute){
        turn(-.069f,-.064f,.038f,.027f,silver,Fleet::Metal);
        turn(-.064f,.034f,.005f,.004f,silver,Fleet::Metal);
        turn(.034f,.061f,.005f,.027f,gold,Fleet::Metal);
        turn(.061f,.139f,.027f,.025f,V(1.f,.667f,.177f),Fleet::Paint);
        turn(.139f,.143f,.025f,.025f,cream);
        // Fine open lip with a pair of reflected highlights on the crystal.
        b.sweep<2>(b.detail?12:7,2,false,[&](auto& row,V q){
            const V radial(q.x,0,-q.y),edge=centre+.025f*radial;
            row[0]={edge+.143f*up,radial,silver,0,float(Fleet::Metal)};
            row[1]={edge+.152f*up,radial,gold,0,float(Fleet::Metal)};
            row[2]={edge+.152f*up-.0015f*radial,up,gold,0,float(Fleet::Metal)};
        });
        for(float side:{-1.f,1.f})
            b.tube(centre+V(.027f*side,.061f,0),centre+V(.025f*side,.151f,0),.0014f,silver,Fleet::Metal,5);
    }else if(item>=Orange && item<=Lime){
        const V tint=item==Orange?V(1.f,.247f,.025f):item==Lime?V(.264f,.755f,.035f):V(.711f,.021f,.045f);
        turn(-.068f,-.06f,.028f,.034f,silver,Fleet::Metal);
        turn(-.06f,.055f,.034f,.034f,tint,Fleet::Paint);
        turn(.055f,.064f,.034f,.029f,tint,Fleet::Paint);
        turn(.064f,.068f,.029f,.029f,silver,Fleet::Metal);
        if(!b.detail)return;
        b.box(centre+V(0,.069f,.006f),{.005f,.001f,.011f},silver,Fleet::Metal);
        b.tube(centre+V(0,.068f,-.012f),centre+V(0,.069f,-.012f),.008f,V(.055f),Fleet::Matte,8);
        // Wrap a wave around the can, just proud of its enamel.
        for(int i=0;i<16;++i){
            auto wave=[&](int k){
                V dir=Fleet::Builder::circle(k,16);
                return centre+V(.0347f*dir.x,.024f*dir.y,.0347f*dir.y);
            };
            V a=wave(i),c=wave(i+1),band=.007f*up;
            b.quad(a-band,a+band,c+band,c-band,cream,Fleet::Matte);
        }
    }else if(item==Macaron){
        const V pistachio(.535f,.758f,.288f);
        turn(-.006f,.006f,.023f,.023f,cream);
        for(float side:{-1.f,1.f}){
            turn(side*.005f,side*.013f,.027f,.026f,pistachio);
            turn(side*.013f,side*.018f,.026f,.019f,pistachio*1.13f);
        }
    }else if(item==Chocolate){
        b.box(centre,{.025f,.009f,.023f},cocoa,Fleet::Paint,.003f);
        for(float x:{-.011f,.011f})for(float z:{-.01f,.01f})
            b.box(centre+V(x,.011f,z),{.010f,.004f,.009f},cocoa*1.25f,Fleet::Paint,.003f);
    }else if(item==Strawberry || item==DippedBerry){
        const bool dipped=item==DippedBerry;
        if(dipped){
            b.tube(centre-.06f*up,centre+.096f*up,.0025f,cream,Fleet::Matte,6);
            centre+=.096f*up;
        }
        const V red(.925f,.029f,.034f);
        turn(-.022f,.005f,.006f,.022f,dipped?cocoa:red,Fleet::Paint);
        turn(.005f,.017f,.022f,.015f,red,Fleet::Paint);
        for(int k=0;k<5;++k){
            const V q=Fleet::Builder::circle(k,5),leaf(q.x,0,q.y);
            b.beam(centre+.018f*up,centre+.017f*leaf+.021f*up,.003f,.0015f,V(.083f,.338f,.028f),Fleet::Matte);
            b.tube(centre+.019f*leaf+.012f*up,centre+.019f*leaf+.009f*up,.001f,cream,Fleet::Matte,4);
        }
    }
}
}
