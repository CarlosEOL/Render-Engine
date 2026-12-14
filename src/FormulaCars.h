#pragma once
#include "VehicleBuilder.h"
#include "VehicleSeats.h"

namespace Fleet {
// Sections follow the longitudinal axis. The low floor and rear diffuser
// stay fixed while the pull rods and uprights move with each contact patch.
template<int variant>
void FormulaCar(Builder& b){
    constexpr int model=Formula::first+variant;
    constexpr float axle=Formula::Get(model).wheelbase*.5f;
    const V paint=variant==0?V(.79f,.018f,.024f):variant==1?V(.009f,.32f,.305f):V(.036f,.068f,.296f);
    const V trim=variant==0?V(.98f,.86f,.72f):variant==1?V(.73f,1.f,.057f):V(1,.34f,.022f);
    const V carbon(.019f,.023f,.031f),metal(.27f,.31f,.36f),black(.007f,.008f,.011f);
    const V up(0,1,0),x(1,0,0),z(0,0,1);
    struct Section { float z,width,low,high,offset=0; };
    auto shell=[&](std::initializer_list<Section> rows,V color,int mat=Paint,float side=1){
        const int n=b.detail?24:12;
        auto point=[&](Section p,int j){
            const float a=6.2831853f*j/n;
            auto arc=[](float f){return std::copysign(std::sqrt(std::abs(f)),f);};
            return V(side*p.offset+p.width*arc(std::cos(a)),glm::mix(p.low,p.high,.5f+.5f*arc(std::sin(a))),p.z);
        };
        // Average the two tangents at each ring. Keep separate end-cap
        // vertices so specular highlights stop at each panel boundary.
        auto vertex=[&](const Section* ring,int j){
            const auto prev=ring==rows.begin()?ring:ring-1;
            const auto next=ring+1==rows.end()?ring:ring+1;
            const V around=point(*ring,(j+1)%n)-point(*ring,(j+n-1)%n);
            const V along=point(*next,j)-point(*prev,j);
            b.vertex(point(*ring,j),glm::normalize(glm::cross(around,along)),color,mat);
        };
        for(auto row=rows.begin()+1;row!=rows.end();++row){
            for(int j=0;j<n;++j){
                const int k=(j+1)%n;
                vertex(row-1,j);vertex(row-1,k);vertex(row,k);
                vertex(row-1,j);vertex(row,k);vertex(row,j);
            }
        }
        const Section last=*(rows.end()-1);
        for(int j=0;j<n;++j){
            auto a=*rows.begin();
            b.tri({side*a.offset,(a.low+a.high)/2,a.z},point(a,j+1),point(a,j),color,mat);
            b.tri({side*last.offset,(last.low+last.high)/2,last.z},point(last,j),point(last,j+1),color,mat);
        }
    };
    // Hollow cockpit with a contoured seat, instrument binnacle and wheel.
    b.box({0,.108f,-.197f},{.425f,.037f,1.54f},carbon,Matte,.026f);
    b.box({0,.161f,-.065f},{.295f,.027f,.327f},black,Fabric,.02f);
    shell({{-.81f,.18f,.18f,.72f},{-.6f,.323f,.14f,.752f},{-.38f,.31f,.144f,.398f},
           {-.225f,.27f,.145f,.205f}},carbon,Matte);
    const float tip=variant==2?2.57f:2.51f;
    shell({{.932f,.335f,.116f,.58f},{1.22f,.286f,.142f,.538f},{axle,.196f,.195f,.425f},
           {2.23f,.127f,.153f,.277f},{tip,.09f,.119f,.196f},{tip+.048f,.057f,.128f,.165f}},paint);
    shell({{.95f,.056f,.571f,.584f},{1.22f,.066f,.527f,.542f},{axle,.041f,.412f,.433f},
           {2.23f,.035f,.271f,.284f},{tip,.033f,.188f,.203f}},trim);
    shell({{.568f,.343f,.477f,.516f},{.919f,.341f,.49f,.58f},{1.045f,.319f,.502f,.568f}},paint);
    b.beam({0,.57f,.423f},{0,.53f,.988f},.036f,.028f,metal);
    b.box({0,.588f,.427f},{.189f,.074f,.025f},black,Rubber,.018f);
    b.box({0,.591f,.399f},{.085f,.042f,.006f},V(.04f,.21f,.268f),Glass);
    if(b.detail)for(int i=-6;i<=6;++i)
        b.box({.015f*i,.647f,.397f},{.005f,.004f,.004f},i>3?V(1,.05f,.01f):V(.09f,1,.37f),Light);
    // Airbox, tapered engine cover, dorsal fin, exhaust and rain light.
    shell({{-2.03f,.135f,.16f,.394f},{-axle,.185f,.15f,.49f},{-1.334f,.224f,.123f,.63f},
           {-.93f,.286f,.112f,.90f},{-.706f,.312f,.128f,.87f}},paint);
    shell({{-1.81f,.052f,.444f,.486f},{-1.14f,.108f,.542f,.907f},{-.803f,.132f,.739f,1.044f},
           {-.669f,.122f,.861f,1.063f}},trim);
    b.oval({0,.966f,-.664f},{.099f,.073f,.018f},black,Rubber);
    b.tube({0,.408f,-1.874f},{0,.41f,-2.128f},.066f,metal);
    b.tube({0,.41f,-2.129f},{0,.41f,-2.136f},.051f,black,Matte);
    b.box({0,.263f,-2.133f},{.057f,.069f,.018f},carbon,Matte);
    for(int k=-1;k<=1;++k)b.box({0,.267f+.037f*k,-2.155f},{.043f,.011f,.004f},{1.1f,.016f,.009f},Light);
    for(float s:{-1.f,1.f}){
        // Side impact cells, undercut intakes, floor fences and cooling slots.
        shell({{-1.42f,.113f,.082f,.126f,.421f},{-1.27f,.252f,.072f,.145f,.565f},
               {.447f,.262f,.07f,.135f,.584f},{.798f,.19f,.08f,.123f,.481f}},carbon,Matte,s);
        shell({{-.78f,.134f,.135f,.637f,.32f},{-.371f,.086f,.127f,.59f,.398f},
               {.292f,.059f,.128f,.508f,.417f},{.96f,.062f,.128f,.578f,.31f}},paint,Paint,s);
        const float shoulder=variant==1?.59f:.552f;
        shell({{-1.443f,.067f,.159f,.24f,.277f},{-.997f,.168f,.17f,.382f,.427f},
               {-.25f,.205f,.221f,.496f,.558f},{.21f,.208f,.237f,shoulder,.583f},
               {.423f,.187f,.294f,shoulder,.576f}},paint,Paint,s);
        b.oval({s*.607f,.421f,.42f},{.154f,.093f,.028f},black,Rubber);
        b.beam({s*.773f,shoulder-.012f,.404f},{s*.757f,.469f,-.256f},.021f,.019f,trim,Paint);
        b.beam({s*.757f,.469f,-.256f},{s*.551f,.324f,-1.f},.017f,.017f,trim,Paint);
        b.beam({s*.833f,.136f,.39f},{s*.807f,.142f,-1.21f},.014f,.031f,trim,Paint);
        if(b.detail)for(int k=0;k<7;++k)
            b.beam({s*.494f,.509f-.012f*k,-.188f-.066f*k},{s*.655f,.497f-.012f*k,-.238f-.066f*k},.01f,.009f,carbon);
        b.beam({s*.39f,.462f,.409f},{s*.584f,.633f,.288f},.014f,.012f,carbon);
        b.box({s*.59f,.64f,.28f},{.096f,.044f,.058f},paint,Paint,.024f);
        b.box({s*.59f,.64f,.219f},{.078f,.028f,.005f},metal,Glass);
        b.tube({s*.19f,.517f,.427f},{s*.19f,.664f,.427f},.021f,carbon,Rubber);
        // Halo follows the cockpit shoulder with one central forward pylon.
        V last(s*.338f,.717f,-.648f);
        for(V q:{V(s*.402f,.937f,-.46f),V(s*.406f,.95f,-.17f),V(s*.355f,.933f,.172f),
                 V(s*.224f,.881f,.449f),V(0,.833f,.572f)}){
            b.tube(last,q,.026f,carbon,Matte);b.oval(q,V(.026f),carbon,Matte);last=q;
        }
        b.beam({s*.131f,.18f,2.42f},{s*.12f,.102f,2.386f},.022f,.052f,carbon);
        for(int k=0;k<3;++k){
            const V p(s*.102f,.088f+.043f*k,2.511f-.139f*k);
            const V q(s*.623f,.109f+.051f*k,2.465f-.146f*k);
            b.beam(p,q,.075f,.014f,k==2?trim:carbon,k==2?Paint:Matte);
            b.beam(q,{s*.949f,.122f+.057f*k,2.397f-.132f*k},.075f,.014f,k==2?trim:carbon,k==2?Paint:Matte);
        }
        b.box({s*.948f,.174f,2.251f},{.017f,.116f,.243f},paint,Paint,.011f);
        b.box({s*.522f,.836f,-2.032f},{.019f,.178f,.24f},paint,Paint,.014f);
        b.box({s*.544f,.921f,-2.032f},{.004f,.021f,.213f},trim,Paint);
        b.beam({s*.116f,.352f,-1.899f},{s*.137f,.81f,-2.037f},.019f,.043f,carbon);
        b.beam({s*.589f,.098f,-1.63f},{s*.544f,.206f,-2.188f},.025f,.085f,carbon);
        for(int k=0;k<3;++k)b.box({s*(.103f+.172f*k),.136f,-1.943f},{.008f,.083f,.28f},carbon,Matte);
    }
    b.tube({0,.522f,.857f},{0,.833f,.572f},.021f,carbon,Matte);
    b.box({0,.811f,-1.974f},{.515f,.028f,.158f},carbon,Matte,.02f);
    b.box({0,.923f,-2.154f},{.517f,.042f,.097f},trim,Paint,.015f);
    b.box({0,.973f,-2.17f},{.483f,.01f,.014f},carbon,Matte);
    b.box({0,.872f,-2.06f},{.031f,.085f,.103f},metal,Metal,.013f);
    // Smooth slick tyres and hub covers use independent wheel poses.
    const auto rig=WheelRig::For(model);
    for(int j=0;j<rig.count;++j){
        const auto hub=rig.hubs[j];
        const float s=hub.x<0?-1.f:1.f,r=float(hub.radius),w=hub.steers?.148f:.18f;
        const V h(float(hub.x),r,float(hub.z));
        int slot=b.nextWheel++;
        for(float height:{-.12f,.087f})for(float delta:{-.246f,.246f}){
            const V p(s*.154f,h.y+height-.018f,h.z+delta);
            b.section(slot,Motion::Link,h,p);
            b.beam(p,h+V(0,height,0),.026f,.014f,carbon,Matte);
        }
        b.section(slot,Motion::Tire,h);
        const int n=b.detail?44:16;
        b.tube(h-x*(w-.028f),h+x*(w-.028f),r,carbon,Rubber,n);
        for(float d:{-1.f,1.f}){
            b.cone(h+x*d*(w-.028f),h+x*d*w,r,r-.026f,carbon,Rubber,n);
            const V face=h+x*d*w;
            b.tube(face,face+x*d*.009f,.241f,metal,Metal,n);
            b.tube(face+x*d*.009f,face+x*d*.012f,.221f,black,Matte,n);
            b.tube(face+x*d*.01f,face+x*d*.033f,.064f,trim,Metal);
            if(b.detail){
                b.ring(face+x*d*.001f,x,.302f,.006f,trim,Paint);
                for(int k=0;k<10;++k){
                    const float a=.62831853f*k;
                    const V span(0,std::cos(a),std::sin(a));
                    b.beam(face+x*d*.013f+span*.065f,face+x*d*.013f+span*.217f,.009f,.009f,metal);
                }
            }
        }
        b.section();
    }
}
}
