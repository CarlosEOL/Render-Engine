#pragma once
#include "CruiseDeck.h"
#include "CasinoArt.h"
#include "WayfarerLift.h"

namespace PassengerLift {
using namespace CruiseDeck;
using Fleet::Builder;
using V=glm::vec3;
constexpr V up(0,1,0),right(0,0,1),inward(-1,0,0);
constexpr V silver(.51f,.61f,.68f),black(.024f,.041f,.059f),bronze(.79f,.51f,.24f);
constexpr V white(.91f,1.06f,1.13f),ice(.19f,.84f,1.25f),amber(1.12f,.75f,.32f);
constexpr int metal=Fleet::Metal,light=Fleet::Light;

inline void Shaft(Builder& b,int first){
    // A straight shaft through the promenade slab and the two gallery
    // ceilings. The lobby floor and the roof of the crew deck stay sealed.
    Wayfarer::CutShaft(b.vertices,first,int(b.vertices.size()),
        {-.96f,levels[6].floor-.21f,passengerZ-.96f},{.96f,levels[3].floor+.10f,passengerZ+.96f});
    Wayfarer::Well(b,levels[6].floor,passengerZ,.96f);
    for(float s:{-1.f,1.f}){
        for(float end:{-1.f,1.f}){
            const V pillar(s*.993f,0,passengerZ+end*.937f);
            b.box(pillar+9.12f*up,{.038f,6.82f,.04f},black,metal,.01f);
            b.box(pillar+9.12f*up+V(-s*.04f,0,0),{.007f,6.79f,.016f},bronze,metal);
        }
        for(int d=3;d<=6;++d){
            const float floor=levels[d].floor,top=d==3?levels[d].ceiling:levels[d-1].floor;
            const V at(0,floor,passengerZ);
            const V a(s*.98f,floor,passengerZ-.91f),c(s*.98f,floor,passengerZ+.91f);
            b.quad(a,c,c+up*(top-floor),a+up*(top-floor),V(.099f,.20f,.25f),ExplorerMesh::Windscreen);
            b.box(at+V(0,.004f,s*.978f),{.952f,.006f,.019f},bronze,metal);
            b.box(at+V(0,2.395f,s*.97f),{.974f,.122f,.054f},black,metal,.027f);
            b.box(at+V(0,2.289f,s*.97f),{.805f,.012f,.058f},white,light);
            b.box(at+V(0,2.384f,s*1.026f),{.481f,.073f,.011f},silver,metal);
            if(b.detail){
                const char* names[]={"3   CREW","2   PROMENADE","1   ENGINEERING","L   LOBBY"};
                Fleet::Casino::Lettering(b,names[d-3],at+V(0,2.388f,s*1.039f),V(s,0,0),up,.067f,black,metal);
            }
        }
    }
}

inline void PanelFace(Builder& b,float floor,int active){
    const V p(.90f,floor+1.34f,passengerZ);
    b.box(p-.046f*inward,{.041f,.562f,.422f},bronze,metal,.028f);
    b.box(p-.014f*inward,{.016f,.538f,.400f},black,Fleet::Polished,.012f);
    constexpr const char* labels[]={"CREW + BOARDROOM","PROMENADE","ENGINEERING","LOBBY"};
    constexpr const char* numbers[]={"3","2","1","L"};
    auto type=[&](const char* text,float x,float y,float h,V color){
        Fleet::Casino::Lettering(b,text,p+.008f*inward+x*right+y*up,right,up,h,color,light);
    };
    type("PASSENGER   LIFT",0,.461f,.036f,white);
    for(int d=3;d<=6;++d){
        const float y=PanelRow(d);
        const bool here=active==d;
        const V col=here?amber:ice;
        b.box(p+up*y+.004f*inward,{.001f,.088f,.366f},here?V(.17f,.104f,.046f):V(.042f,.089f,.124f),6);
        b.box(p+up*y+.006f*inward-right*.352f,{.001f,.071f,.006f},col,light);
        type(numbers[d-3],-.258f,y,.082f,col);
        type(labels[d-3],.077f,y,.039f,here?amber:white);
    }
    type(active?"HOLD F   SELECT FLOOR":"IN TRANSIT",0,-.458f,.031f,active?ice:amber);
}

// The four landing plates retract only while a rider passes. Both sets
// of doors close before travel and begin opening after levelling.
inline void Live(Builder& b,V eye,float height,float closure){
    if(std::abs(eye.x)>13 || std::abs(eye.z-passengerZ)>16 || eye.y<1 || eye.y>17)return;
    const auto car=[&](float floor,int deck,float doors){
        const V at(0,floor,passengerZ);
        b.box(at-.086f*up,{.957f,.086f,.957f},black,metal,.015f);
        b.box(at+.004f*up,{.902f,.004f,.913f},V(.24f,.295f,.315f),16);
        if(std::abs(eye.y-floor-1.2f)>7.5f)return;
        b.box(at+2.367f*up,{.946f,.074f,.90f},black,metal,.043f);
        b.box(at+2.29f*up,{.754f,.008f,.67f},silver,metal);
        for(float side:{-1.f,1.f}){
            b.box(at+V(side*.74f,2.274f,0),{.024f,.009f,.674f},white,light);
            b.box(at+V(side*.925f,.046f,0),{.025f,.041f,.893f},silver,metal);
            if(doors>.001f)for(float s:{-1.f,1.f}){
                const V center=at+V(s*.47f*(2-doors),1.138f,side*.93f);
                b.box(center,{.47f*doors,1.134f,.023f},silver,metal);
                b.box(center-V(s*(.47f*doors-.007f),0,0),{.007f,1.127f,.024f},ice,light);
                b.box(center,{.46f*doors,1.12f,.024f},black,metal);
            }
        }
        b.box(at+V(.939f,1.15f,0),{.026f,1.15f,.219f},black,metal);
        for(float s:{-1.f,1.f})b.box(at+V(.916f,1.15f,s*.21f),{.005f,1.15f,.008f},bronze,metal);
        PanelFace(b,floor,deck);
    };
    if(height>0)car(height,0,closure);
    for(int d=3;d<=6;++d){
        const auto y=levels[d].floor;
        if(height<=0)car(y,d,0);
        else if(height-y>.23f || y-height>2.67f){
            b.box({0,y-.079f,passengerZ},{.954f,.079f,.954f},black,metal);
        }
    }
}
}
