#pragma once
#include "GearMods.h"
#include "PickupEquipment.h"

namespace GearArt {
using V=glm::vec3;

inline constexpr V HalfSize(int part){
    switch(part){
        case 0: case 1:return {.125f,.060f,.095f};
        case 2:return {.054f,.058f,.030f};
        case 3:return {.048f,.058f,.046f};
        default:return V(0);
    }
}

// Original palm coordinates. The decorations share the prop's rest transform.
inline glm::mat4 Mount(int model,int part){
    using PickupMesh::equipment::mm;
    if(!GearMods::Compatible(model,part))return glm::mat4(1);
    const bool arc=model==PickupView::arc;
    V offset;
    switch(part){
        case 0: case 1:offset=arc?mm(0,128,193):mm(0,121,162);break;
        case 2:offset=arc?mm(-86,153,-33):mm(-86,163,-36);break;
        case 3:offset=arc?mm(85,84,-32):mm(85,83,-36);break;
        default:return glm::mat4(1);
    }
    return glm::translate(glm::mat4(1),offset);
}

namespace art {
using namespace PickupMesh::equipment;
using Fleet::Builder;

// Creased, double-sided crystal leaves. A bright edge carries the colour
// through to the back of each leaf when the prop is viewed over the hand.
inline void leaf(Builder& b,V root,V shoulder,V tip,V heel,V tint,V glow){
    const V normal=glm::normalize(glm::cross(shoulder-root,heel-root));
    const V middle=(root+shoulder+tip+heel)*.25f;
    const V edge[]={root,shoulder,tip,heel};
    for(int k=0;k<4;++k){
        const V p=edge[k],q=edge[(k+1)%4];
        b.tri(p,q,middle+normal*.008f,tint*(k%2?.72f:1.f),Matte);
        b.tri(q,p,middle-normal*.008f,tint*(k%2?1.f:.72f),Matte);
    }
    b.beam(shoulder,tip,.002f,.002f,glow,Lamp);
    if(b.detail){
        b.beam(root,shoulder,.002f,.002f,silver,Metal);
        b.beam(tip,heel,.002f,.002f,slate,Metal);
    }
}

inline void fins(Builder& b,bool nova){
    const V fire(1.66f,.33f,.024f),gold(1.65f,.92f,.18f),ice(.24f,1.31f,1.63f);
    for(float side:{-1.f,1.f}){
        const auto p=[&](float x,float y,float z){return mm(side*x,y,z);};
        b.box(p(50,0,0),mm(9,16,47),ink,Matte,.005f);
        b.box(p(58,1,3),mm(6,12,37),nova?amber:porcelain,Matte,.004f);
        if(nova){
            // Three rays of a rising sun, with a faceted amber core.
            leaf(b,p(57,0,30),p(72,31,5),p(90,56,-31),p(65,6,-24),amber,gold);
            leaf(b,p(60,0,34),p(93,12,1),p(114,32,-78),p(67,-2,-36),V(.88f,.14f,.025f),fire);
            leaf(b,p(59,-4,24),p(85,-10,0),p(94,-29,-47),p(62,-12,-27),amber,gold);
        }else{
            // Split, swept ribbons in two shades of polar blue.
            leaf(b,p(56,0,63),p(84,29,9),p(116,42,-85),p(65,4,-34),V(.088f,.52f,.71f),ice);
            leaf(b,p(59,-6,42),p(87,-9,3),p(106,-24,-61),p(62,-11,-34),V(.051f,.21f,.49f),cyan);
        }
        b.tube(p(60,0,0),p(71,0,0),.014f,slate,Metal,b.detail?12:6);
        b.cone(p(71,0,0),p(78,0,0),.011f,.004f,nova?gold:ice,Lamp,6);
        if(b.detail)for(int k=-1;k<=1;++k)
            b.box(p(51,16,22.f*k),mm(5,1,6),nova?fire:cyan,Lamp);
    }
}

inline void halo(Builder& b,bool powered){
    const V violet(.61f,.22f,1.61f),pearl(1.34f,.85f,1.68f);
    const V center=mm(0,15,0),axis(0,0,1);
    b.beam(mm(46,-36,0),mm(1,-40,0),.01f,.005f,slate,Metal,.003f);
    b.cone(mm(0,-45,0),mm(0,-32,0),.014f,.022f,iris,Matte,8);
    b.tube(mm(0,-32,0),mm(0,-29,0),.019f,powered?orchid:iris,powered?Lamp:Metal,8);
    if(!powered)return;
    b.ring(center,axis,.028f,.0019f,violet,Lamp);
    // Radial pulse bars and a diamond suspended between two light pools.
    const int n=b.detail?24:8;
    for(int i=0;i<n;++i){
        const V ray=Builder::circle(i,n);
        const float wave=.5f+.5f*std::cos(12.56637f*i/n);
        b.beam(center+.031f*ray,center+(.034f+.007f*wave)*ray,.0014f,.0012f,
               glm::mix(iris,orchid,wave),Lamp);
    }
    b.cone(center-mm(0,18,0),center,0,.011f,violet,Lamp,4);
    b.cone(center,center+mm(0,18,0),.011f,0,pearl,Lamp,4);
    if(b.detail)b.ring(center,glm::normalize(V(.32f,.71f,1)),.019f,.001f,orchid,Lamp);
}

inline void orbit(Builder& b){
    const V center=mm(0,-17,0),axis=glm::normalize(V(.43f,1,.54f));
    b.beam(mm(-45,43,0),mm(0,43,0),.006f,.004f,slate,Metal,.003f);
    b.tube(mm(0,42,0),mm(0,3,0),.0024f,silver,Metal,6);
    b.ring(mm(0,30,0),V(0,0,1),.009f,.0022f,amber,Metal);
    // A turquoise gas giant with a tilted gold ring and a tiny icy moon.
    b.oval(center,V(.022f),V(.046f,.40f,.54f),Matte);
    b.ring(center,axis,.037f,.0025f,amber,Lamp);
    b.oval(center+mm(30,19,0),V(.005f),porcelain,Matte);
    if(b.detail){
        b.ring(center,axis,.043f,.001f,silver,Metal);
        for(float t:{-.55f,-.31f,.47f})
            b.ring(center+.022f*t*axis,axis,.022f*std::sqrt(1.f-t*t),.0011f,
                   t>0?cyan:V(.16f,.76f,.79f),t>0?Lamp:Matte);
    }
}
}

inline void Append(Fleet::Builder& b,int part,bool powered=true){
    const auto first=b.vertices.size();
    switch(part){
        case 0: case 1:art::fins(b,part==1);break;
        case 2:art::halo(b,powered);break;
        case 3:art::orbit(b);break;
    }
    if(!powered)for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        if(v.material==float(PickupMesh::equipment::Lamp)){
            v.material=Fleet::Matte;
            v.color*=.18f;
        }
    }
}
}
