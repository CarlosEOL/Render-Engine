#pragma once
#include "CruiseDeck.h"
#include "CruiseGunnery.h"
#include "CruiseLiving.h"
#include "CruiseLower.h"
#include "WayfarerLift.h"

namespace CruiseHull {
using V=glm::vec3;
using Fleet::Builder;
constexpr V up(0,1,0),ink(.042f,.069f,.095f),silver(.55f,.64f,.71f),glass(.078f,.19f,.263f);
constexpr int metal=Fleet::Metal,light=Fleet::Light,pane=ExplorerMesh::Windscreen;

// Concentric waterlines produce a continuous brow at the gallery windows,
// with a wider skirt below and a narrow bronze reveal above the glazing.
inline void Gallery(Builder& b,int d,bool night){
    const auto& l=CruiseDeck::levels[d];
    const V pearl=night?V(.285f,.028f,.054f):V(.92f,.87f,.74f);
    const V trim=night?V(.93f,.29f,.112f):V(.96f,.627f,.204f);
    const V warm=d==2?V(.37f,.83f,1.29f):V(1.1f,.91f,.68f);
    const float mid=.5f*(l.aft+l.fore),span=l.fore-mid,h=l.ceiling-l.floor;
    const float radius=CruiseDeck::GalleryRadius(d);
    const int segments=b.detail?14:6,count=4*(segments+1);
    auto point=[&](int k,float y,float margin){
        const int sector=(k/(segments+1))%4;
        const float angle=glm::half_pi<float>()*(sector+float(k%(segments+1))/segments);
        const float x=(sector==0 || sector==3?1.f:-1.f)*(l.width-radius);
        const float z=(sector<2?1.f:-1.f)*(span-radius);
        return V(x+(radius+margin)*std::cos(angle),l.floor+y,mid+z+(radius+margin)*std::sin(angle));
    };
    const V base=d==3?V(.37f,.253f,.166f):V(.113f,.16f,.21f);
    for(int k=0;k<count;++k){
        auto cap=[&](float y,float margin,V color,int mat,bool top){
            b.tri({0,l.floor+y,mid},point(k+(top?1:0),y,margin),point(k+(top?0:1),y,margin),color,mat);
        };
        auto strip=[&](float y,float r,float end,float width,V tint,int mat){
            b.quad(point(k,y,r),point(k,end,width),point(k+1,end,width),point(k+1,y,r),tint,mat);
        };
        cap(-.37f,1.03f,ink,metal,false);
        strip(-.37f,1.03f,-.24f,1.24f,pearl,9);
        strip(-.24f,1.24f,-.16f,1.22f,trim,metal);
        strip(-.16f,1.22f,.37f,.43f,pearl,9);
        strip(.37f,.43f,.56f,.26f,ink,metal);
        strip(.56f,.26f,h-.43f,.05f,glass,pane);
        strip(h-.43f,.05f,h-.34f,.19f,trim,metal);
        strip(h-.34f,.19f,h+.024f,.66f,ink,metal);
        strip(h+.024f,.66f,h+.123f,.63f,pearl,9);
        strip(h+.123f,.63f,h+.238f,.17f,pearl,9);
        cap(h+.238f,.17f,pearl,9,true);
        cap(0,.09f,base,d==3?15:23,true);
        cap(h,.08f,ink,6,false);
        strip(0,.09f,.48f,.012f,silver,metal);
        strip(.48f,.012f,.51f,.012f,warm,light);
        strip(.51f,.012f,.56f,.26f,ink,metal);
        strip(h-.43f,.05f,h-.16f,-.15f,silver,metal);
        strip(h-.16f,-.15f,h-.135f,-.15f,warm,light);
        strip(h-.135f,-.15f,h,.08f,ink,6);
        if(k%(segments+1)==segments){
            const int bays=(k/(segments+1))%2?4:7;
            for(int i=0;i<=bays;++i){
                const float t=float(i)/bays;
                auto rail=[&](float y,float r){return glm::mix(point(k,y,r),point(k+1,y,r),t);};
                b.beam(rail(.53f,.255f),rail(h-.42f,.05f),.061f,.094f,ink,metal,.021f);
            }
        }
    }
    for(float s:{-1.f,1.f}){
        const V at(s*l.width*.67f,l.ceiling-.044f,mid);
        b.box(at,{.141f,.048f,span-1.16f},silver,metal,.028f);
        b.box(at-.053f*up,{.066f,.009f,span-1.27f},warm,light);
    }
}

inline void Lower(Builder& b,int d){
    const auto& l=CruiseDeck::levels[d];
    const float z=(l.aft+l.fore)*.5f,t=l.fore-z,y=(l.floor+l.ceiling)*.5f,h=l.ceiling-y;
    const V marble(.73f,.71f,.644f),warm(1.08f,.84f,.57f);
    b.box({0,l.floor-.066f,z},{l.width+.12f,.066f,t+.12f},d==6?marble:ink,d==6?16:23);
    b.box({0,l.ceiling+.05f,z},{l.width+.12f,.05f,t+.12f},ink,6);
    b.box({0,y,l.fore+.06f},{l.width+.12f,h,.06f},silver,metal);
    if(d==5)b.box({0,y,l.aft-.06f},{l.width+.12f,h,.06f},ink,6);
    else{
        b.quad({-6,l.floor,l.aft},{6,l.floor,l.aft},{6,l.ceiling,l.aft},{-6,l.ceiling,l.aft},glass,pane);
        for(int i=-2;i<=2;++i)b.box({2.5f*i,y,l.aft},{.045f,h,.074f},ink,metal,.018f);
        for(float a:{l.floor+.124f,l.ceiling-.124f})b.box({0,a,l.aft},{6,.124f,.123f},silver,metal,.047f);
    }
    for(float s:{-1.f,1.f}){
        b.box({s*(l.width+.061f),y,z},{.061f,h,t},d==5?ink:marble,6);
        b.box({s*2.06f,l.ceiling-.021f,z},{.105f,.028f,t-.53f},silver,metal,.021f);
        b.box({s*2.06f,l.ceiling-.054f,z},{.063f,.008f,t-.57f},d==6?warm:V(.62f,.84f,1.08f),light);
        b.box({s*5.97f,l.floor+.074f,z},{.032f,.07f,t},ink,metal);
        b.box({s*5.951f,l.floor+.151f,z},{.025f,.008f,t},warm,light);
    }
}

inline void Stairs(Builder& b,float s){
    using namespace CruiseDeck;
    constexpr int n=18;
    constexpr float tread=(bottom-top)/n,rise=(levels[5].floor-levels[6].floor)/n;
    const float x=s*stairX;
    for(int i=0;i<n;++i){
        const V centre(x,levels[6].floor+(i+1)*rise,bottom-(i+.5f)*tread);
        b.box(centre-up*.088f,{stairHalf,.088f,.5f*tread},ink,metal,.014f);
        b.box(centre-up*.014f,{stairHalf-.01f,.014f,.48f*tread},silver,16,.008f);
        b.box(centre+V(0,-.047f,.501f*tread),{stairHalf-.088f,.008f,.004f},{.65f,.86f,1.14f},light);
    }
    for(float side:{-1.f,1.f}){
        const float edge=x+side*(stairHalf-.028f);
        const V a(edge,levels[6].floor+.05f,bottom),c(edge,levels[5].floor+.05f,top);
        b.beam(a,c,.04f,.11f,ink,metal,.024f);
        b.quad(a,c,c+.92f*up,a+.92f*up,glass,pane);
        b.beam(a+.92f*up,c+.92f*up,.032f,.036f,silver,metal,.014f);
        for(V p:{a,c})b.tube(p,p+.92f*up,.022f,silver,metal,10);
    }
}

inline void Build(Builder& b,bool night){
    using namespace CruiseDeck;
    const int first=int(b.vertices.size());
    Lower(b,6);
    Lower(b,5);
    for(float s:{-1.f,1.f}){
        const float x=s*stairX;
        Wayfarer::CutShaft(b.vertices,first,int(b.vertices.size()),
            {x-stairHalf,levels[6].ceiling-.12f,top},{x+stairHalf,levels[5].floor+.04f,bottom});
        Stairs(b,s);
    }
    Wayfarer::CutShaft(b.vertices,first,int(b.vertices.size()),{-.98f,2.1f,-3.48f},{.98f,8.f,-1.52f});
    for(float s:{-1.f,1.f})for(float t:{-1.f,1.f}){
        b.box({s*1.01f,5.19f,-2.5f+t*1.01f},{.029f,3.f,.029f},silver,metal);
        b.box({s*.979f,5.19f,-2.5f+t*1.01f},{.004f,2.96f,.013f},{.41f,.84f,1.1f},light);
    }
    Gallery(b,3,night);
    Gallery(b,2,night);
    if(b.detail){
        CruiseLower::Build(b,night);
        CruiseLiving::Build(b,night);
    }
    CruiseGunnery::Build(b,night);
}
}
