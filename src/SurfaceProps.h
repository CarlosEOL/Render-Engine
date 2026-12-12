#pragma once
#include "VehicleBuilder.h"

namespace Fleet {
// Stacking corners and skids carry the load. Leave a gap between the
// skids for handling, including in the simplified contact mesh.
inline void CargoCrate(Builder& b){
    const V graphite(.046f,.061f,.074f), alloy(.37f,.43f,.47f), enamel(.73f,.76f,.74f);
    const V amber(.94f,.29f,.034f), seal(.018f,.023f,.026f);
    b.box({0,.402f,0},{.584f,.326f,.412f},enamel,Paint,.025f);
    b.box({0,.733f,0},{.593f,.014f,.422f},seal,Rubber);
    b.box({0,.787f,0},{.601f,.043f,.429f},graphite,Metal,.018f);
    b.box({0,.828f,0},{.538f,.012f,.358f},enamel,Paint,.008f);
    for(float s:{-1.f,1.f}){
        b.box({s*.502f,.043f,0},{.093f,.043f,.438f},graphite,Metal,.016f);
        b.box({s*.369f,.841f,0},{.032f,.009f,.386f},amber,Paint,.005f);
        b.box({0,.215f,s*.414f},{.573f,.036f,.007f},amber);
        b.box({s*.584f,.215f,0},{.009f,.036f,.404f},amber);
        for(float t:{-1.f,1.f}){
            b.box({s*.571f,.41f,t*.396f},{.044f,.334f,.044f},alloy,Metal,.016f);
            for(float y:{.122f,.794f})
                b.box({s*.56f,y,t*.389f},{.07f,.066f,.069f},graphite,Metal,.018f);
        }
        if(!b.detail)continue;
        // End handles, tie-down buckles and a recessed tracking plate.
        b.box({s*.586f,.544f,0},{.012f,.09f,.206f},graphite,Metal,.008f);
        b.box({s*.61f,.565f,0},{.018f,.022f,.183f},alloy,Metal,.009f);
        for(float t:{-1.f,1.f}){
            b.box({s*.607f,.546f,t*.164f},{.02f,.045f,.022f},alloy,Metal,.006f);
            b.box({t*.369f,.687f,s*.423f},{.05f,.103f,.014f},graphite,Metal,.008f);
            b.box({t*.369f,.691f,s*.443f},{.032f,.066f,.011f},alloy,Metal,.006f);
            b.box({t*.369f,.645f,s*.455f},{.024f,.011f,.004f},amber);
            b.box({t*.369f,.408f,s*.42f},{.031f,.23f,.008f},amber,Paint,.005f);
            b.tube({t*.56f,.797f,s*.457f},{t*.56f,.797f,s*.46f},.017f,alloy,Metal,6);
        }
        b.box({0,.52f,s*.415f},{.158f,.071f,.006f},graphite,Metal,.003f);
        for(int i=-5;i<=5;++i)
            b.box({.024f*i,.52f,s*.422f},{i%3?.004f:.009f,.044f,.002f},enamel);
    }
}

// Rolled steel seams, expansion ribs and two sealed fill ports.
inline void StorageBarrel(Builder& b){
    const V steel(.43f,.49f,.51f), blue(.04f,.24f,.40f), ink(.026f,.044f,.063f);
    const V white(.81f,.83f,.78f), amber(.98f,.40f,.048f);
    const int sides=b.detail?48:12;
    auto band=[&](float low,float high,float radius,V color,int material){
        b.tube({0,low,0},{0,high,0},radius,color,material,sides);
    };
    band(.016f,.902f,.307f,blue,Paint);
    band(0,.032f,.325f,ink,Metal);
    band(.879f,.907f,.324f,steel,Metal);
    band(.907f,.916f,.304f,blue,Paint);
    band(.676f,.786f,.309f,white,Paint);
    band(.708f,.755f,.311f,amber,Paint);
    for(float y:{.283f,.614f}){
        if(b.detail){
            b.cone({0,y-.035f,0},{0,y-.012f,0},.306f,.33f,blue,Paint,sides);
            b.cone({0,y+.012f,0},{0,y+.035f,0},.33f,.306f,blue,Paint,sides);
        }
        band(y-.013f,y+.013f,.33f,steel,Metal);
    }
    if(!b.detail)return;
    const V up(0,1,0);
    b.ring({0,.917f,0},up,.314f,.016f,steel);
    b.ring({0,.915f,0},up,.242f,.008f,blue,Paint);
    for(float s:{-1.f,1.f}){
        const V port(s*.19f,.913f,0);
        const float r=s>0?.048f:.031f;
        b.tube(port,port+up*.012f,r,ink,Rubber,24);
        b.tube(port+up*.012f,port+up*.026f,r*.84f,steel,Metal,8);
        b.box(port+up*.026f,{.004f,.001f,r*.56f},ink,Matte);
        // Raised identification strips along the drum's curved wall.
        for(int i=-2;i<=2;++i){
            const float angle=.115f*i;
            const V normal=s*V(std::sin(angle),0,std::cos(angle));
            const auto frame=Builder::axes(normal);
            b.box(normal*.308f+up*.456f,{.0175f,.076f,.003f},white,Paint,0,frame);
            b.box(normal*.312f+up*.456f,{i%2?.012f:.005f,.052f,.002f},ink,Paint,0,frame);
        }
    }
}
}
