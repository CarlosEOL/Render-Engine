#pragma once
#include "HubRooms.h"
#include "StationInterior.h"

// Reusable, open-front modules in room-local metres. The floor is the
// existing continuous station deck, so there is no doorway step or seam.
namespace HubRoomMesh {
using namespace StationInterior;
using Fleet::Wood;
using Fleet::Fabric;
using Fleet::Leather;
inline constexpr V walnut{.29f,.095f,.041f},cream{.93f,.83f,.66f},linen{.92f,.91f,.84f},
    teal{.038f,.235f,.246f},plum{.31f,.036f,.075f},gold{1.34f,.78f,.33f};

inline void Shell(Builder& b,int type){
    const auto trim=type==1?mint:type==2?gold:amber;
    const auto wall=type==1?enamel:type==2?walnut:V(.17f,.245f,.27f);
    const int finish=type==2?int(Wood):int(Cabin);
    b.box({0,1.675f,2.9f},{3.50f,1.675f,.10f},wall,finish);
    b.box({0,3.25f,-.10f},{3.30f,.10f,2.90f},ink,Cabin);
    b.box({0,3.00f,-2.86f},{3.30f,.18f,.13f},ink,Metal);
    Label(b,{0,3.00f,-2.995f},type==1?"MEDICAL":type==2?"SKY LOUNGE":"CREW SUITE",.19f,trim,-right);
    Inlay(b,{0,.008f,-2.87f},right*3.27f,-front*.024f,trim);
    for(float s:{-1.f,1.f}){
        b.box({3.4f*s,1.675f,-.10f},{.10f,1.675f,2.90f},wall,finish);
        b.box({3.4f*s,1.68f,-2.922f},{.099f,1.67f,.078f},ink,Metal,.03f);
        Inlay(b,{3.4f*s,1.65f,-3.f},-right*.022f,up*1.35f,trim);
        b.box({s*3.271f,.10f,0},{.028f,.10f,2.8f},ink,Metal);
        b.box({s*2.56f,3.106f,0},{.091f,.04f,2.61f},type==1?white:gold,Light);
        for(int j=0;j<4;++j){
            const V panel(s*3.285f,1.56f,-2.04f+j*1.36f);
            b.box(panel,{.014f,1.30f,.659f},wall*.73f,finish);
            Inlay(b,panel-s*right*.015f+up*.82f,s*front*.658f,.012f*up,trim);
        }
        Inlay(b,{s*2.51f,3.0f,-2.995f},-right*.60f,up*.013f,trim);
    }
}

inline void Suite(Builder& b){
    // Padded headboard, mattress, folded cover and two reading lights.
    const float z=float(HubRooms::bedZ);
    b.box({0,1.26f,2.705f},{2.29f,1.24f,.091f},walnut,Wood,.06f);
    for(int j=-2;j<=2;++j)
        b.box({j*.42f,1.23f,2.55f},{.20f,.68f,.06f},teal,Leather,.047f);
    b.box({0,.245f,z},{.88f,.244f,1.17f},ink,Metal,.04f);
    b.box({0,.47f,z},{.97f,.055f,1.25f},walnut,Wood,.04f);
    b.box({0,.595f,z},{.91f,.10f,1.18f},linen,Fabric,.078f);
    b.box({0,.681f,.946f},{.936f,.060f,.836f},teal,Fabric,.041f);
    b.box({0,.74f,1.695f},{.911f,.026f,.09f},cream,Fabric,.02f);
    for(int k=0;k<3;++k)Inlay(b,{0,.743f,.31f+.045f*k},right*.897f,-front*.01f,cream,Fabric);
    for(float s:{-1.f,1.f}){
        b.box({.452f*s,.772f,2.132f},{.412f,.094f,.29f},linen,Fabric,.079f);
        const V at(s*1.57f,0,2.32f);
        b.box(at+up*.408f,{.42f,.408f,.39f},walnut,Wood,.038f);
        b.box(at+up*.827f,{.42f,.03f,.39f},cream,Cabin);
        for(float h:{.26f,.596f}){
            b.box(at+up*h-front*.39f,{.349f,.138f,.016f},ink,Metal);
            b.box(at+up*h-front*.425f,{.107f,.012f,.02f},brass,Polished);
        }
        b.tube(at+up*.86f,at+up*1.24f,.028f,brass,Polished,8);
        b.cone(at+up*1.12f,at+up*1.42f,.22f,.15f,gold,Light,12);
        b.tube(at+up*.856f,at+up*.90f,.124f,brass,Polished,10);
    }
    Inlay(b,{0,2.246f,2.61f},-right*1.86f,up*.018f,gold);
    Inlay(b,{0,.007f,-.93f},right*1.55f,-front*.78f,teal,Fabric);
}

inline void Ward(Builder& b){
    // Suspended instrument monitor, pulse trace and two independently
    // addressable treatment beds with edge rails and recessed bases.
    b.box({0,.625f,2.38f},{.48f,.625f,.40f},alloy,Metal,.044f);
    for(int i=0;i<4;++i){
        const float y=.26f+.266f*i;
        b.box({0,y,1.968f},{.414f,.12f,.012f},enamel,Cabin);
        Inlay(b,{0,y,1.953f},-right*.105f,up*.026f,ink,Metal);
    }
    for(float s:{-1.f,1.f}){
        const float x=s*float(HubRooms::medX),z=float(HubRooms::bedZ);
        b.box({x,.17f,z},{.46f,.17f,.83f},ink,Metal,.055f);
        b.box({x,.45f,z},{.36f,.18f,.53f},alloy,Metal);
        b.box({x,.64f,z},{.73f,.081f,1.23f},enamel,Cabin,.06f);
        b.box({x,.78f,z},{.637f,.081f,1.136f},teal,Leather,.056f);
        b.box({x,.899f,2.067f},{.52f,.066f,.26f},white,Leather,.05f);
        Inlay(b,{x,.638f,.067f},-right*.47f,up*.022f,mint);
        for(float t:{-1.f,1.f}){
            const float edge=x+t*.699f;
            for(float end:{.59f,1.72f})b.tube({edge,.712f,end},{edge,1.015f,end},.026f,alloy,Metal,8);
            b.tube({edge,1.015f,.54f},{edge,1.015f,1.77f},.038f,enamel,Metal,8);
        }
        const V screen(x,1.98f,2.707f);
        b.box(screen,{.841f,.416f,.091f},ink,Metal,.045f);
        Inlay(b,screen-front*.093f,-right*.755f,up*.34f,V(.012f,.067f,.091f),Cabin);
        constexpr float pulse[]={0,0,.04f,0,-.07f,.24f,-.13f,.025f,.021f,.07f,0,0};
        for(int j=1;j<12;++j){
            const auto trace=[&](int i){return screen+V(.071f*(5.5f-i),pulse[i],-.102f);};
            b.beam(trace(j-1),trace(j),.011f,.006f,mint,Light);
        }
        Label(b,screen+V(-.557f,0,-.102f),s<0?"72":"68",.17f,white,-right);
        Inlay(b,screen+V(0,-.26f,-.102f),-right*.68f,up*.008f,cyan);
    }
    Inlay(b,{0,2.01f,2.797f},-right*.246f,up*.082f,teal,Cabin);
    Inlay(b,{0,2.01f,2.796f},-right*.082f,up*.246f,teal,Cabin);
}

inline void Lounge(Builder& b){
    const float x=float(HubRooms::seatX(1)),z=float(HubRooms::sofaZ);
    b.box({x,.168f,z},{1.75f,.167f,.494f},ink,Leather,.054f);
    b.box({x,.202f,z-.492f},{1.7f,.016f,.025f},brass,Polished);
    for(int j=0;j<3;++j){
        const float seat=float(HubRooms::seatX(j));
        b.box({seat,.416f,z-.102f},{.535f,.111f,.434f},plum,Leather,.077f);
        b.box({seat,.813f,z+.413f},{.535f,.452f,.124f},plum,Leather,.085f);
        b.box({seat,.856f,z+.282f},{.516f,.013f,.013f},brass,Polished);
    }
    for(float s:{-1.f,1.f})b.box({x+s*1.70f,.51f,z},{.081f,.235f,.532f},plum,Leather,.062f);
    b.box({x,.213f,-.02f},{.49f,.213f,.233f},brass,Metal,.048f);
    b.box({x,.437f,-.02f},{.89f,.051f,.38f},walnut,Wood,.041f);
    b.box({x,.489f,-.02f},{.763f,.006f,.29f},ink,Leather);
    // Brass sun and stepped relief on a dark walnut backdrop.
    b.box({x,2.03f,2.751f},{1.68f,.56f,.04f},ink,Cabin);
    b.tube({x,2.03f,2.71f},{x,2.03f,2.67f},.30f,gold,Light,24);
    for(int k=1;k<=6;++k)for(float s:{-1.f,1.f})
        b.box({x+s*(.23f+k*.207f),2.03f,2.686f},{.025f,.455f-.035f*k,.025f},brass,Polished);
    const float bar=float(HubRooms::barX);
    b.box({bar,.537f,2.10f},{.65f,.537f,.57f},walnut,Wood,.05f);
    b.box({bar,1.094f,2.10f},{.72f,.055f,.65f},cream,Cabin,.048f);
    b.box({bar,1.66f,2.49f},{.614f,.511f,.23f},ink,Metal,.06f);
    b.box({bar,2.08f,2.13f},{.606f,.105f,.23f},brass,Polished,.033f);
    Label(b,{bar,2.08f,1.898f},"REFRESH",.123f,white,-right);
    for(float s:{-1.f,1.f}){
        const float tap=bar+s*.266f;
        b.tube({tap,1.972f,2.052f},{tap,1.81f,2.052f},.045f,brass,Polished,8);
        b.cone({tap,1.15f,2.052f},{tap,1.376f,2.052f},.086f,.112f,linen,Cabin,12);
        b.tube({tap,1.377f,2.052f},{tap,1.382f,2.052f},.10f,walnut,Fleet::Glass,12);
        Inlay(b,{tap,1.695f,2.257f},-right*.095f,up*.018f,s<0?amber:cyan);
    }
}
inline void Append(Builder& b,int i){
    Shell(b,i%3);
    if(i%3==0)Suite(b);
    else if(i%3==1)Ward(b);
    else Lounge(b);
}
} // namespace HubRoomMesh
