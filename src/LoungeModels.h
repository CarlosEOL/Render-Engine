#pragma once
#include "VehicleBuilder.h"
#include "FormulaClass.h"
#include "GrandDeck.h"

namespace Fleet {
constexpr int firstGame=Formula::end,gameCount=3;
constexpr bool Game(int id){return id>=firstGame && id<firstGame+gameCount;}
constexpr int GameIndex(int id){return id-firstGame;}
inline double GameDistance(int id,glm::dvec3 p){
    if(!Game(id) || p.y<.1 || p.y>2.15)return 100.;
    const auto& s=GrandDeck::stations[GameIndex(id)];
    const auto delta=glm::max(glm::abs(glm::dvec2(p.x,p.z))-glm::dvec2(s.hx,s.hz),glm::dvec2(0));
    return glm::length(delta);
}

// The salon and the spawnable stations share one mesh, including previews.
inline void GameFurniture(Builder& b,int i,V base,bool night=false,bool standalone=false){
    const float x=0,z=0,w=GrandDeck::stations[i].hx,d=GrandDeck::stations[i].hz;
    const V ink(.026f,.042f,.065f),steel(.43f,.53f,.61f),milk(.94f,.86f,.72f),ice(.24f,.91f,1.23f);
    const V gold=night?V(.93f,.35f,.16f):V(.94f,.62f,.22f),timber(.34f,.128f,.044f),glow(1.18f,.77f,.41f);
    const V red(.83f,.055f,.076f),green(.016f,.205f,.136f),plum(.165f,.04f,.13f);
    const int oak=Wood,hide=Leather,brass=Metal,cloth=Fabric;
    const auto at=[&](float u,float y,float v){return base+V(u,y,standalone?-v:v);};
    auto box=[&](float u,float y,float v,float a,float h,float c,V tint,int mat,float bevel=0){
        b.box(at(u,y,v),V(a,h,c)*.5f,tint,mat,bevel);
    };
    auto post=[&](float u,float v,float low,float high,float r,V tint,int mat=Metal){
        b.tube(at(u,low,v),at(u,high,v),r,tint,mat,b.detail?20:8);
    };
    if(i<2){
        // Felt, a padded rail, brass inlay and two bolted pedestals.
        for(float side:{-1.f,1.f}){
            post(x+side*.58f,z,.012f,.073f,.29f,ink);
            post(x+side*.58f,z,.073f,.805f,.118f,timber,oak);
            post(x+side*.58f,z,.095f,.156f,.135f,gold);
        }
        box(x,.807f,z,w*2,.134f,d*2,timber,oak,.062f);
        box(x,.874f,z,w*2,.024f,d*2,gold,brass,.011f);
        box(x,.916f,z,w*2,.074f,d*2,ink,hide,.036f);
        box(x,.955f,z,1.89f,.01f,1.07f,i?plum:green,cloth,.004f);
        for(int k=-2;k<=2;++k){
            box(x+.332f*k,.962f,z+.012f*k*k,.264f,.004f,.205f,gold,brass);
            box(x+.332f*k,.966f,z+.012f*k*k,.251f,.005f,.192f,i?plum:green,cloth);
            if(!b.detail)continue;
            if(i || std::abs(k)<2){
                box(x+.332f*k,.973f,z+.012f*k*k,.088f,.006f,.14f,milk,6,.002f);
                box(x+.332f*k,.977f,z+.012f*k*k,.033f,.003f,.043f,k%2?red:ink,6);
            }
            for(int j=0;j<4+k;++j){
                const float h=.964f+j*.012f;
                post(x+.332f*k,z+.34f,h,h+.011f,.044f,j%2?milk:k%2?red:ice);
            }
        }
        return;
    }
    // Three separate reel windows, a payout tray and a side lever.
    const auto accent=i==2?glow:ice;
    box(x,1.03f,z,2*w,2.04f,2*d,ink,23,.058f);
    box(x,1.475f,z+.303f,.73f,1.016f,.059f,gold,brass,.028f);
    box(x,1.484f,z+.339f,.67f,.956f,.024f,night?plum:green,cloth,.012f);
    box(x,1.826f,z+.355f,.60f,.086f,.022f,accent,Fleet::Light);
    box(x,.983f,z+.345f,.723f,.089f,.053f,steel,2,.012f);
    box(x,.589f,z+.33f,.458f,.103f,.032f,gold,brass,.012f);
    box(x,.59f,z+.347f,.40f,.049f,.014f,ink,23);
    for(int j=-1;j<=1;++j){
        const float u=x+j*.204f;
        box(u,1.488f,z+.36f,.175f,.35f,.024f,milk,6,.01f);
        box(u,1.487f,z+.377f,.109f,.082f,.014f,j?red:ink,6);
        box(u,1.159f,z+.36f,.138f,.058f,.023f,j?gold:accent,j?brass:Fleet::Light);
    }
    post(x+.417f,z+.167f,.93f,1.36f,.019f,steel,2);
    post(x+.417f,z+.167f,1.32f,1.419f,.054f,red,hide);
}
template<int index> inline void GameModel(Builder& b){
    GameFurniture(b,index,{},false,true);
}
}
