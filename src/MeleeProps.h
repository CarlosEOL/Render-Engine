#pragma once
#include "PickupGeometry.h"
#include "FleetArt.h"

namespace PickupMesh::MeleeArt {
inline void Append(Fleet::Builder& b,Kind k,unsigned skin=0){
    using namespace Fleet;
    const V x(1,0,0),y(0,1,0),z(0,0,1);
    const V metal(.41f,.465f,.53f),edge(.85f,.9f,.965f),black(.027f,.026f,.038f),
        brass(.79f,.425f,.087f),wood(.233f,.083f,.031f),red(.685f,.019f,.029f),
        blue(.04f,.61f,1.24f),pink(.996f,.077f,.388f),gold(.995f,.639f,.091f);
    auto disk=[&](float a,float c,float r,V tint,int mat=Metal){
        b.tube(a*z,c*z,r,tint,mat,b.detail?24:8);
    };
    auto grip=[&](float start,float stop,float r,V tint){
        disk(start,stop,r,tint,Fabric);
        if(b.detail)for(float p=start+.01f;p<stop-.008f;p+=.023f)disk(p,p+.003f,r+.001f,black,Rubber);
    };
    auto gem=[&](float h,float r){b.oval(z*h,V(r),brass,Metal);};
    auto blade=[&](float a,float c,float w,V tint){
        const V mid=z*glm::mix(a,c,.74f);
        for(float s:{-1.f,1.f})for(float t:{-1.f,1.f}){
            const V side=x*w*s,top=y*w*.32f*t;
            const V A=a*z+side,B=a*z+top,C=mid+top*.73f,D=mid+side*.78f;
            if(s*t>0){b.quad(A,B,C,D,tint,Polished);b.tri(D,C,c*z,edge,Polished);}
            else{b.quad(B,A,D,C,metal,Polished);b.tri(C,D,c*z,metal,Polished);}
        }
    };
    switch(k){
    case Kind::Rod:
        grip(-.116f,.12f,.032f,black);
        disk(.112f,.54f,.033f,metal);
        for(float p:{-.129f,.098f,.526f})disk(p,p+.021f,.046f,black);
        disk(.546f,.601f,.038f,blue,Light);
        for(int i=0;i<4;++i){
            const V r=i%2?x:y;
            const auto d=r*(i<2?.031f:-.031f);
            b.beam(d+.165f*z,d+.52f*z,.004f,.004f,blue,Light);
        }
        if(b.detail)for(int i=0;i<9;++i)disk(.172f+i*.037f,.182f+i*.037f,.037f,black);
        break;
    case Kind::Longsword:
        grip(-.232f,.095f,.024f,wood);
        disk(-.269f,-.223f,.03f,brass);
        for(float s:{-1.f,1.f}){
            b.beam(z*.094f,V(.178f*s,0,.133f),.018f,.024f,brass,Metal,.006f);
            b.oval({.173f*s,0,.13f},{.024f,.019f,.029f},metal,Metal);
        }
        gem(.098f,.03f);
        blade(.11f,1.169f,.052f,edge);
        if(b.detail)for(float s:{-1.f,1.f})b.beam(V(0,s*.016f,.13f),V(0,s*.012f,.836f),.005f,.002f,metal);
        break;
    case Kind::Rapier:
        grip(-.125f,.089f,.019f,black);
        gem(-.14f,.032f);
        b.ring(z*.058f,z,.094f,.007f,brass);
        disk(.053f,.062f,.101f,brass);
        b.oval(z*.097f,{.093f,.093f,.046f},metal,Metal);
        for(float s:{-1.f,1.f}){
            b.beam(z*.06f+x*.092f*s,z*(-.126f),.007f,.008f,brass,Metal);
            if(b.detail)b.ring(z*.066f+y*s*.044f,z,.049f,.004f,brass);
        }
        blade(.117f,1.014f,.016f,edge);
        break;
    case Kind::Spear:
        disk(-.71f,1.038f,.021f,wood,Wood);
        disk(-.722f,-.67f,.029f,metal);
        grip(-.084f,.119f,.024f,black);
        grip(.388f,.564f,.025f,black);
        disk(.97f,1.081f,.034f,brass);
        disk(.999f,1.021f,.067f,red,Matte);
        blade(1.044f,1.405f,.064f,edge);
        for(float s:{-1.f,1.f})b.beam({s*.03f,0,1.009f},{s*.059f,.023f,.814f},.006f,.023f,red,Fabric);
        break;
    case Kind::Axe:
        disk(-.161f,.639f,.027f,wood,Wood);
        grip(-.139f,.117f,.029f,black);
        b.box({0,0,.578f},{.058f,.038f,.066f},metal,Metal,.012f);
        b.beam({.021f,0,.581f},{.118f,0,.577f},.083f,.026f,metal,Metal);
        b.box({.124f,0,.576f},{.016f,.02f,.11f},edge,Polished,.014f);
        b.box({-.078f,0,.578f},{.032f,.028f,.046f},black,Metal,.009f);
        break;
    case Kind::Stick:
        b.cone({-.021f,0,-.196f},{0,0,.16f},.03f,.026f,wood,Wood);
        b.cone({0,0,.14f},{.017f,0,.469f},.027f,.031f,wood,Wood);
        b.cone({.015f,0,.45f},{-.016f,0,.756f},.032f,.055f,wood,Wood,b.detail?20:8);
        if(b.detail)for(int i=0;i<5;++i)disk(.03f*i-.11f,.03f*i-.1f,.032f,brass,Metal);
        break;
    case Kind::Foam:
        disk(-.088f,.052f,.017f,pink,Fabric);
        for(int i=0;i<4;++i)disk(-.084f+i*.026f,-.071f+i*.026f,.018f,edge,Fabric);
        b.box(z*.05f,V(.04f,.04f,.039f),pink,Fabric,.009f);
        for(float side:{-1.f,1.f}){
            const auto face=y*(.039f*side)+z*.05f;
            for(float s:{-1.f,1.f})b.tube(face+x*(s*.014f)+z*.011f,face+x*(s*.014f)+z*.011f+y*(side*.001f),.005f,black,Fabric,8);
            b.box(face-z*.011f,V(.018f,.001f,.004f),edge,Fabric);
        }
        break;
    case Kind::Novelty:{
        const V tint=pink;
        disk(-.0889f,-.07f,.04f,tint,Rubber);
        disk(-.075f,.065f,.024f,tint,Rubber);
        b.oval(z*.0649f,V(.024f),tint,Rubber);
        disk(-.061f,-.054f,.025f,edge,Fabric);
        break;
    }
    case Kind::Gloves:
        disk(.025f,.048f,.125f,red,Leather);
        b.oval({0,0,.042f},{.118f,.125f,.122f},red,Leather);
        b.oval({-.076f,0,.012f},{.047f,.081f,.083f},red,Leather);
        disk(-.13f,-.046f,.088f,black,Fabric);
        disk(-.115f,-.069f,.09f,red,Leather);
        for(float s:{-1.f,1.f})b.box({0,.089f*s,-.092f},{.035f,.004f,.018f},edge,Fabric,.003f);
        break;
    case Kind::Wraps:
        disk(-.109f,.098f,.083f,edge,Fabric);
        for(int i=0;i<8;++i)disk(-.103f+i*.026f,-.083f+i*.026f,.09f,i==2?red:V(.70f,.643f,.57f),Fabric);
        break;
    case Kind::Butterfly:{
        const V colors[]={black,V(.053f,.403f,.65f),V(.644f,.063f,.387f),V(.24f,.676f,.178f),brass};
        const V color=colors[skin%5];
        const auto first=b.vertices.size();
        if(b.detail && FleetArt::Append(b.vertices,2+int(k))){
            // Tint the enamel panels. Preserve the metallic trim and star inlay.
            if(skin)for(size_t i=first;i<b.vertices.size();++i){
                auto& v=b.vertices[i];
                if(v.material==Paint)v.color=color;
                else if(v.material==Polished && v.color.b>.92f && v.color.r<.65f)
                    v.color=glm::mix(color,edge,.07f+.67f*v.color.g);
            }
            break;
        }
        blade(.024f,.195f,.029f,skin?glm::mix(color,edge,.60f):edge);
        for(float s:{-1.f,1.f}){
            b.box({s*.017f,0,-.059f},{.015f,.012f,.083f},color,Metal,.006f);
            for(float t:{-1.f,1.f}){
                const V p(.017f*s,0,.013f);
                b.tube(p,p+y*(.0145f*t),.012f,skin?gold:metal,Metal);
                if(b.detail)for(int j=0;j<6;++j){
                    const V q(.017f*s,.011f*t,-.025f-j*.018f);
                    b.tube(q,q+y*(.003f*t),.005f,skin?edge:metal,Metal,8);
                }
            }
        }
        break;
    }
    case Kind::Stunner:
        b.box({0,0,.056f},{.049f,.042f,.106f},gold,Paint,.017f);
        b.beam({0,.009f,.008f},{0,-.106f,-.056f},.035f,.028f,black,Rubber,.012f);
        b.box({0,0,.154f},{.053f,.048f,.032f},black,Metal,.012f);
        for(float s:{-1.f,1.f})b.tube({s*.024f,0,.171f},{s*.024f,0,.199f},.012f,blue,Light);
        break;
    default:break;
    }
}
}
