#pragma once

#include "VehicleBuilder.h"
#include "VehicleCockpit.h"

namespace Fleet {
namespace Survey {
inline const V ceramic(.79f,.81f,.78f), vermilion(.91f,.126f,.026f), saffron(.98f,.478f,.049f);
inline const V alloy(.48f,.54f,.58f), graphite(.086f,.112f,.138f), seal(.022f,.032f,.043f);
inline const V glazing(.035f,.117f,.175f), ice(.62f,.89f,1.f), amber(1.f,.27f,.026f);

// Local up and forward for raked glazing, seatbacks and instrument panels.
inline glm::mat3 tilt(float rise,float run){
    const V up=glm::normalize(V(0,rise,run));
    return glm::mat3(V(1,0,0),up,V(0,-up.z,up.y));
}

// Split climbing chevron in the plane of the body panel.
inline void crest(Builder& b,V p,V x,V y,V ink){
    b.tri(p-x,p-.29f*x,p+.85f*y,ink,Matte);
    b.tri(p+.29f*x,p+x,p+.85f*y,ink,Matte);
    b.tri(p-.17f*x,p+.17f*x,p+.34f*y,ink,Matte);
}

inline void array(Builder& b,V center,float w,float d,int cols,int rows){
    b.box(center,{w,.028f,d},alloy,Metal,.01f);
    b.box(center+V(0,.029f,0),{w-.022f,.006f,d-.022f},{.025f,.061f,.133f},Metal);
    if(!b.detail)return;
    const V bus(.41f,.5f,.59f);
    for(int i=1;i<cols;i++)
        b.box(center+V(w*(2.f*i/cols-1),.035f,0),{.003f,.002f,d-.022f},bus,Metal);
    for(int i=1;i<rows;i++)
        b.box(center+V(0,.035f,d*(2.f*i/rows-1)),{w-.022f,.0025f,.003f},bus,Metal);
}
} // namespace Survey

inline void Meridian(Builder& b){
    using namespace Survey;
    // Pressure cab with a single continuous canted bow, separate instrument bay aft.
    b.box({0,.724f,0},{.942f,.192f,2.38f},graphite,Metal,.125f);
    b.box({0,.51f,0},{.675f,.107f,2.1f},alloy,Metal,.077f);
    b.box({0,1.818f,-1.355f},{1.113f,.798f,1.047f},ceramic,Paint,.117f);
    b.box({0,1.803f,-.312f},{1.095f,.768f,.128f},graphite,Rubber,.085f);
    const V contour[]={{0,.91f,-.25f},{0,.91f,2.35f},{0,1.36f,2.56f},
        {0,1.54f,2.56f},{0,2.46f,1.78f},{0,2.58f,1.54f},{0,2.58f,-.25f}};
    const V half(1.11f,0,0);
    for(int i=0;i<7;i++){
        if(i==3)continue; // Framed panes close the canted front.
        V a=contour[i],c=contour[(i+1)%7];
        b.quad(a-half,a+half,c+half,c-half,ceramic);
    }
    Cockpit::Driver(b,0,vermilion);
    b.box({0,1.227f,2.33f},{1.067f,.294f,.076f},graphite,Metal,.041f);
    b.box({0,1.486f,2.034f},{1.075f,.052f,.322f},graphite,Metal,.028f);
    Cockpit::ChildSeat(b,0,vermilion);
    const auto rake=tilt(.92f,-.78f);
    b.box({0,1.428f,2.555f},{1.1f,.105f,.041f},vermilion,Paint,.025f);
    b.box({0,1.16f,2.485f},{1.15f,.158f,.115f},graphite,Metal,.056f);
    b.box({0,.88f,2.471f},{1.075f,.1f,.153f},alloy,Metal,.069f);
    b.box({0,1.177f,2.601f},{.485f,.117f,.025f},seal,Rubber,.018f);
    if(b.detail){
        for(int j=-2;j<=2;j++)
            b.box({0,1.176f+.041f*j,2.63f},{.448f,.006f,.012f},alloy,Metal);
        b.box({0,1.426f,2.599f},{.185f,.092f,.012f},graphite,Metal);
        crest(b,{0,1.367f,2.612f},{.129f,0,0},{0,.162f,0},ceramic);
        b.box({0,.883f,2.63f},{.224f,.085f,.043f},graphite,Metal,.021f);
        b.tube({-.168f,.889f,2.678f},{.168f,.889f,2.678f},.043f,alloy);
    }

    for(float s:{-1.f,1.f}){
        // Six independent hub drives on linked rockers. Caps clear the tire crown.
        const int first=b.nextWheel;
        for(float z:{-1.94f,-.22f,1.92f}){
            const V hub(1.36f*s,.54f,z);
            const int slot=b.wheel(hub,.54f,.42f,ceramic);
            b.section(slot,Motion::Link,hub,{.805f*s,.54f,z});
            b.tube({.805f*s,.54f,z},{1.25f*s,.54f,z},.122f,graphite,Metal,8);
            b.section(slot,Motion::Hub,hub);
            b.box({1.32f*s,1.159f,z},{.263f,.046f,.346f},ceramic,Paint,.029f);
            for(float f:{-1.f,1.f}){
                b.beam({1.32f*s,1.16f,z+.31f*f},{1.32f*s,1.012f,z+.503f*f},.26f,.037f,ceramic,Paint);
                if(!b.detail)continue;
                b.section(slot,Motion::Link,{1.126f*s,.543f,z},{.883f*s,.809f,z+.405f*f});
                b.tube({.883f*s,.809f,z+.405f*f},{1.126f*s,.543f,z},.049f,alloy);
                b.section(slot,Motion::Link,{1.122f*s,.578f,z},{1.057f*s,1.059f,z+.406f*f});
                b.tube({1.122f*s,.578f,z},{1.081f*s,.933f,z+.299f*f},.031f,alloy);
                b.tube({1.1f*s,.792f,z+.18f*f},{1.057f*s,1.059f,z+.406f*f},.065f,vermilion,Paint);
                b.section(slot,Motion::Hub,hub);
                b.box({1.32f*s,1.097f,z+.125f*f},{.245f,.017f,.042f},graphite,Metal);
            }
            if(b.detail){
                b.box({1.585f*s,1.16f,z},{.009f,.028f,.228f},vermilion);
                for(float f:{-1.f,1.f})
                    b.box({1.586f*s,1.16f,z+.282f*f},{.01f,.021f,.035f},amber,Light);
            }
        }
        for(float z:{-1.08f,.85f}){
            for(float end:{-.22f,z<0?-1.94f:1.92f}){
                b.section(first+(end==-.22f?1:z<0?0:2),Motion::Link,{1.074f*s,.54f,end},{1.074f*s,.86f,z});
                b.beam({1.074f*s,.54f,end},{1.074f*s,.86f,z},.067f,.077f,alloy);
            }
            b.section();
            b.tube({.90f*s,.86f,z},{1.247f*s,.86f,z},.14f,graphite,Metal,10);
            if(b.detail)b.tube({1.24f*s,.86f,z},{1.271f*s,.86f,z},.09f,vermilion,Paint);
        }

        // Armored nose, inset navigation lamps, windscreen seals and external wipers.
        V pane(.518f*s,2.f,2.17f);
        Cockpit::Window(b,contour[3],contour[4],contour[4]+half*s,contour[3]+half*s,seal,glazing);
        b.box({s*1.109f,1.225f,.058f},{.033f,.318f,.308f},ceramic,Paint,.025f);
        b.box({s*1.109f,1.225f,1.833f},{.033f,.318f,.527f},ceramic,Paint,.025f);
        b.box({s*1.109f,2.512f,.646f},{.033f,.068f,.897f},ceramic,Paint,.021f);
        b.box({s*1.109f,1.992f,.058f},{.033f,.464f,.308f},ceramic,Paint,.022f);
        b.tri(contour[4]+s*half,contour[5]+s*half,{1.11f*s,2.46f,1.54f},ceramic);
        b.tri(contour[1]+s*half,contour[2]+s*half,{1.11f*s,1.54f,2.35f},ceramic);
        b.tri(contour[2]+s*half,contour[3]+s*half,{1.11f*s,1.54f,2.35f},ceramic);
        b.box({.821f*s,1.175f,2.599f},{.235f,.12f,.043f},seal,Rubber,.037f);
        b.box({.817f*s,1.194f,2.643f},{.183f,.046f,.016f},ice,Light,.014f);
        b.box({1.014f*s,1.113f,2.642f},{.035f,.022f,.014f},amber,Light);
        if(b.detail){
            V pivot=pane+rake*V(.302f*s,-.555f,.079f);
            V tip=pane+rake*V(-.055f*s,-.406f,.083f);
            b.tube(pivot,tip,.012f,graphite);
            b.beam(tip-V(.31f,0,0),tip+V(.31f,0,0),.012f,.013f,seal,Rubber);
            b.tube(pivot-rake[2]*.06f,pivot+rake[2]*.019f,.029f,alloy);
            b.box({.72f*s,.858f,2.62f},{.079f,.079f,.055f},graphite,Metal,.028f);
            b.ring({.72f*s,.828f,2.685f},{1,0,0},.076f,.022f,vermilion,Paint);
            for(int k=-1;k<=1;k++)
                b.box({(.817f+.065f*k)*s,1.194f,2.659f},{.007f,.048f,.005f},graphite,Metal);
        }
        Cockpit::Window(b,{1.11f*s,1.54f,1.333f},{1.11f*s,2.46f,1.333f},
                        contour[4]+s*half,contour[3]+s*half,seal,glazing);

        // Pressure door over a recessed two-step stirrup between wheel stations.
        b.slidingDoor(s,1.03f);
        b.box({s*1.109f,1.225f,.836f},{.033f,.318f,.47f},ceramic,Paint,.025f);
        b.box({1.15f*s,1.349f,.839f},{.039f,.251f,.449f},ceramic,Paint,.036f);
        Cockpit::Window(b,{1.138f*s,1.581f,.365f},{1.138f*s,2.456f,.365f},
                        {1.138f*s,2.456f,1.306f},{1.138f*s,1.581f,1.306f},seal,glazing);
        b.box({1.19f*s,1.412f,.839f},{.006f,.087f,.448f},vermilion);
        b.section();
        b.box({1.111f*s,1.412f,1.926f},{.008f,.087f,.612f},vermilion);
        b.box({1.111f*s,1.412f,.065f},{.008f,.087f,.314f},vermilion);
        for(int k=0;k<2;k++){
            float h=.504f+.31f*k;
            b.box({(1.395f-.116f*k)*s,h,.857f},{.122f,.031f,.309f},alloy,Metal,.012f);
            if(b.detail)for(int j=-4;j<=4;j++)
                b.box({(1.395f-.116f*k)*s,h+.032f,.857f+.064f*j},{.097f,.006f,.014f},seal,Rubber);
        }
        for(float z:{.583f,1.131f})
            b.tube({1.402f*s,.493f,z},{1.08f*s,1.155f,z},.031f,graphite,Metal,6);
        if(b.detail){
            for(float y:{1.29f,1.965f,2.324f})
                b.tube({1.17f*s,y-.071f,1.276f},{1.17f*s,y+.071f,1.276f},.041f,alloy);
            for(float y:{1.362f,2.248f})
                b.tube({1.095f*s,y,.226f},{1.273f*s,y,.226f},.034f,graphite);
            b.tube({1.27f*s,1.362f,.226f},{1.27f*s,2.248f,.226f},.025f,alloy);
            b.slidingDoor(s,1.03f);
            b.box({1.202f*s,1.508f,.569f},{.022f,.057f,.104f},graphite,Metal,.015f);
            b.tube({1.227f*s,1.519f,.501f},{1.227f*s,1.519f,.639f},.016f,alloy);
            crest(b,{1.199f*s,1.342f,.99f},{0,0,-s*.113f},{0,.168f,0},ceramic);
            b.section();
            b.box({1.16f*s,2.535f,.84f},{.099f,.041f,.30f},graphite,Metal,.018f);
            b.box({1.241f*s,2.49f,.84f},{.012f,.008f,.238f},ice,Light);
        }

        // Aft lab radiator and cased sampling equipment.
        b.box({1.113f*s,1.41f,-1.344f},{.012f,.087f,.935f},vermilion);
        b.box({1.119f*s,2.026f,-1.783f},{.053f,.412f,.447f},graphite,Metal,.037f);
        b.box({1.119f*s,2.026f,-.864f},{.095f,.412f,.403f},alloy,Metal,.055f);
        b.box({1.212f*s,2.026f,-.864f},{.041f,.365f,.338f},ceramic,Paint,.032f);
        b.box({1.257f*s,2.024f,-.864f},{.01f,.17f,.17f},vermilion,Paint,.009f);
        crest(b,{1.269f*s,1.939f,-.864f},{0,0,-.133f*s},{0,.222f,0},ceramic);
        if(b.detail){
            for(int i=-5;i<=5;i++)
                b.box({1.181f*s,2.03f+i*.065f,-1.783f},{.027f,.012f,.388f},alloy,Metal,.006f);
            for(float y:{1.759f,2.293f})for(float z:{-.529f,-1.199f})
                b.box({1.245f*s,y,z},{.025f,.051f,.037f},graphite,Metal,.009f);
            b.box({1.121f*s,1.019f,-1.08f},{.175f,.181f,.282f},ceramic,Paint,.037f);
            b.box({1.29f*s,1.019f,-1.08f},{.025f,.108f,.204f},graphite,Metal,.014f);
            b.tube({1.329f*s,1.059f,-1.211f},{1.329f*s,1.059f,-.949f},.022f,alloy);
            for(float z:{-1.211f,-.949f})b.tube({1.30f*s,1.059f,z},{1.329f*s,1.059f,z},.022f,alloy);
        }
        b.box({.866f*s,1.48f,-2.414f},{.116f,.266f,.057f},graphite,Metal,.043f);
        b.box({.866f*s,1.50f,-2.474f},{.067f,.136f,.014f},{.89f,.031f,.015f},Light);
        b.box({.866f*s,1.693f,-2.474f},{.067f,.03f,.014f},amber,Light);

        // Roof rails, pulse beacons and independently mounted photovoltaic tiles.
        b.box({.946f*s,2.6f,-.385f},{.065f,.062f,1.83f},graphite,Metal,.023f);
        b.box({.493f*s,2.607f,.549f},{.386f,.048f,.734f},graphite,Metal,.027f);
        Survey::array(b,{.493f*s,2.678f,.549f},.399f,.756f,6,12);
        b.box({.915f*s,2.619f,1.422f},{.122f,.074f,.159f},graphite,Metal,.034f);
        b.box({.915f*s,2.621f,1.584f},{.083f,.034f,.018f},ice,Light);
        b.box({.568f*s,2.69f,-1.67f},{.32f,.127f,.496f},ceramic,Paint,.057f);
        if(b.detail){
            for(float z:{-1.964f,-1.376f})
                b.box({.568f*s,2.71f,z},{.327f,.119f,.038f},graphite,Rubber,.017f);
            for(float z:{-2.127f,-1.032f,.164f,1.365f})
                b.tube({.947f*s,2.636f,z},{.947f*s,2.782f,z},.026f,graphite);
            b.tube({.947f*s,2.782f,-2.127f},{.947f*s,2.782f,1.365f},.024f,alloy);
        }
    }
    // Radially dogged rear airlock, step and crash bar.
    b.tube({0,1.826f,-2.366f},{0,1.826f,-2.486f},.645f,graphite,Metal,12);
    b.tube({0,1.826f,-2.469f},{0,1.826f,-2.52f},.566f,ceramic,Paint,12);
    b.tube({0,1.976f,-2.516f},{0,1.976f,-2.566f},.261f,seal,Rubber,16);
    b.tube({0,1.976f,-2.555f},{0,1.976f,-2.578f},.213f,glazing,Glass,16);
    b.box({0,.839f,-2.373f},{1.049f,.103f,.166f},alloy,Metal,.05f);
    b.box({0,1.114f,-2.546f},{.534f,.051f,.202f},graphite,Metal,.03f);
    if(b.detail){
        b.ring({0,1.826f,-2.51f},{0,0,1},.514f,.029f,vermilion,Paint);
        for(int i=0;i<12;i++){
            float theta=i*.523599f;
            V p(.595f*glm::sin(theta),1.826f+.595f*glm::cos(theta),-2.48f);
            b.tube(p,p-V(0,0,.055f),.037f,alloy,Metal,6);
        }
        b.box({0,1.533f,-2.545f},{.144f,.046f,.039f},graphite,Metal,.018f);
        for(float s:{-1.f,1.f}){
            b.tube({.436f*s,.76f,-2.42f},{.436f*s,.54f,-2.681f},.031f,alloy);
            b.tube({.436f*s,1.114f,-2.632f},{.436f*s,1.077f,-2.339f},.047f,alloy);
        }
        b.box({0,.529f,-2.667f},{.481f,.031f,.096f},alloy,Metal,.017f);
    }
    // Telescoping geological imager with stereo baseline and rangefinder.
    auto shaft=[&](float y,float top,float r,V tint){
        b.tube({0,y,-.695f},{0,top,-.695f},r,tint,Metal,b.detail?16:8);
    };
    shaft(2.58f,2.762f,.292f,graphite);
    shaft(2.752f,3.11f,.117f,alloy);
    shaft(3.095f,3.184f,.136f,vermilion);
    shaft(3.173f,3.413f,.086f,graphite);
    b.box({0,3.458f,-.695f},{.452f,.142f,.157f},ceramic,Paint,.056f);
    b.box({0,3.458f,-.532f},{.388f,.102f,.032f},graphite,Metal,.021f);
    for(float x:{-.287f,.287f}){
        b.tube({x,3.459f,-.536f},{x,3.459f,-.434f},.092f,seal,Rubber,10);
        b.tube({x,3.459f,-.442f},{x,3.459f,-.422f},.063f,glazing,Glass,10);
    }
    shaft(3.573f,3.668f,.123f,graphite);
    b.tube({0,3.66f,-.695f},{0,3.735f,-.695f},.107f,amber,Light,10);
}

namespace Survey {
inline void bucket(Builder& b,float x){
    // Webbed suit seat. Recline, bolsters, straps and headrest share a frame.
    const V base(x,.725f,-.082f), back(x,1.173f,-.391f);
    const auto lean=tilt(1,-.17f);
    const V padding(.136f,.193f,.225f);
    b.box(base-V(0,.102f,0),{.224f,.098f,.251f},graphite,Metal,.041f);
    b.box(base,{.284f,.072f,.296f},ceramic,Paint,.044f);
    b.box(base+V(0,.084f,.027f),{.261f,.058f,.266f},padding,Fabric,.044f);
    b.box(back,{.283f,.424f,.067f},ceramic,Paint,.052f,lean);
    b.box(back+lean[2]*.094f,{.24f,.356f,.066f},padding,Fabric,.042f,lean);
    b.box(back+lean*V(0,.462f,.069f),{.179f,.11f,.11f},graphite,Fabric,.058f,lean);
    if(!b.detail)return;
    for(int i=-2;i<=2;i++)
        b.box(back+lean*V(0,i*.105f,.162f),{.202f,.047f,.017f},padding,Fabric,.012f,lean);
    for(float s:{-1.f,1.f}){
        b.box(base+V(.247f*s,.111f,-.028f),{.04f,.062f,.23f},graphite,Fabric,.024f);
        b.box(back+lean*V(.228f*s,-.02f,.12f),{.041f,.317f,.079f},graphite,Fabric,.025f,lean);
        V buckle=back+lean*V(s*.065f,-.242f,.215f);
        V shoulder=back+lean*V(s*.151f,.319f,.191f);
        b.box(shoulder-lean[2]*.037f,{.051f,.054f,.054f},alloy,Metal,.009f,lean);
        b.beam(shoulder,buckle,.027f,.011f,saffron,Fabric);
        b.beam(buckle,base+V(.247f*s,.166f,.074f),.027f,.011f,saffron,Fabric);
        b.tube(base+V(.279f*s,.131f,-.229f),base+V(.304f*s,.131f,-.229f),.062f,alloy);
    }
    b.box(back+lean*V(0,-.242f,.22f),{.082f,.041f,.023f},alloy,Metal,.014f,lean);
    b.box(back+lean*V(0,-.242f,.245f),{.041f,.028f,.007f},vermilion,Paint,.006f,lean);
}

// Offset dish with a shallow parabolic bowl, rim, backing and three feed struts.
inline void dish(Builder& b){
    V hub(-.387f,1.592f,-1.115f),axis=glm::normalize(V(-.4f,.89f,-.64f));
    V u=glm::normalize(glm::cross(V(0,1,0),axis)),v=glm::cross(axis,u);
    auto point=[&](float t,float r){
        return hub+.343f*r*(u*glm::cos(t)+v*glm::sin(t))+axis*(.097f*r*r);
    };
    b.tube({hub.x,.92f,hub.z},hub,.035f,alloy);
    b.tube({hub.x,1.144f,hub.z},{hub.x,1.208f,hub.z},.101f,graphite,Metal,12);
    b.tube(hub-axis*.08f,hub+axis*.028f,.101f,graphite,Metal,10);
    int n=b.detail?36:12,m=b.detail?4:1;
    const V depth=.017f*axis;
    for(int i=0;i<n;i++){
        float a=6.2831853f*i/n,c=6.2831853f*(i+1)/n;
        for(int k=0;k<m;k++){
            float r=float(k)/m,t=float(k+1)/m;
            V p=point(a,r),q=point(a,t),h=point(c,t),g=point(c,r);
            b.quad(p,q,h,g,ceramic);
            b.quad(g-depth,h-depth,q-depth,p-depth,alloy,Metal);
            if(k+1==m)b.quad(q,q-depth,h-depth,h,graphite,Metal);
        }
        if(i%(n/3)==0)b.tube(point(a,.944f),hub+axis*.313f,.009f,graphite,Metal,5);
        if(b.detail&&i%3==0){
            const V rib=1.22f*depth;
            b.tube(hub-rib,point(a,.5f)-rib,.008f,alloy,Metal,5);
            b.tube(point(a,.5f)-rib,point(a,.99f)-rib,.008f,alloy,Metal,5);
        }
    }
    b.cone(hub+axis*.278f,hub+axis*.362f,.048f,.024f,saffron,Metal);
}
} // namespace Survey

inline void Pioneer(Builder& b){
    using namespace Survey;
    const V blue(.033f,.303f,.342f);
    // Suspended battery raft, open footwells, cantilevered sampling deck.
    b.box({0,.424f,-.019f},{.588f,.147f,1.282f},graphite,Metal,.068f);
    b.box({0,.544f,0},{.735f,.049f,1.539f},alloy,Metal,.034f);
    b.box({0,.659f,-1.138f},{.754f,.095f,.483f},saffron,Paint,.041f);
    b.box({0,.746f,1.211f},{.723f,.209f,.407f},saffron,Paint,.095f);
    b.box({0,.749f,1.613f},{.638f,.119f,.036f},graphite,Rubber,.027f);
    b.box({0,.764f,1.654f},{.148f,.078f,.012f},blue,Paint,.01f);
    crest(b,{0,.713f,1.667f},{.095f,0,0},{0,.129f,0},ceramic);
    b.box({0,.947f,1.215f},{.409f,.026f,.288f},ceramic,Paint,.019f);
    Survey::array(b,{0,.982f,1.215f},.365f,.245f,10,6);
    b.tube({-.71f,.523f,1.732f},{.71f,.523f,1.732f},.051f,graphite);
    b.tube({-.733f,.53f,-1.692f},{.733f,.53f,-1.692f},.044f,graphite);
    b.tube({-.587f,1.806f,-.612f},{.587f,1.806f,-.612f},.043f,ceramic,Paint);
    b.box({0,1.808f,-.61f},{.275f,.071f,.066f},graphite,Metal,.031f);
    b.box({0,1.81f,-.54f},{.237f,.034f,.016f},ice,Light);
    for(float s:{-1.f,1.f}){
        for(float f:{-1.f,1.f}){
            V hub(.983f*s,.388f,1.106f*f);
            const int slot=b.wheel(hub,.388f,.286f,saffron);
            b.section(slot,Motion::Link,hub,{.484f*s,.388f,hub.z});
            b.tube({.484f*s,.388f,hub.z},hub,.081f,graphite,Metal,8);
            b.section(slot,Motion::Hub,hub);
            b.box({.897f*s,.842f,hub.z},{.247f,.035f,.249f},ceramic,Paint,.022f);
            b.section();
            b.box({.729f*s,.693f,hub.z},{.042f,.139f,.18f},blue,Paint,.021f);
            b.tube({.679f*s,.567f,1.356f*f},{.69f*s,.525f,1.706f*f},.047f,graphite);
            b.section(slot,Motion::Hub,hub);
            for(float q:{-1.f,1.f}){
                b.beam({.897f*s,.84f,hub.z+q*.221f},{.897f*s,.714f,hub.z+q*.367f},.245f,.026f,ceramic,Paint);
                if(!b.detail)continue;
                b.section(slot,Motion::Link,{.817f*s,.356f,hub.z},{.526f*s,.318f,hub.z+q*.31f});
                b.tube({.526f*s,.318f,hub.z+q*.31f},{.817f*s,.356f,hub.z},.025f,alloy);
                V piston(.805f*s,.415f,hub.z+q*.041f),mount(.724f*s,.725f,hub.z+q*.143f);
                b.section(slot,Motion::Link,piston,mount);
                b.tube(piston,mount,.021f,alloy);
                b.tube(glm::mix(piston,mount,.43f),mount,.039f,vermilion,Paint);
                b.tube(glm::mix(piston,mount,.41f),glm::mix(piston,mount,.51f),.046f,graphite);
                b.section(slot,Motion::Hub,hub);
                b.box({1.145f*s,.843f,hub.z+q*.177f},{.008f,.017f,.039f},amber,Light);
            }
            if(b.detail){
                for(float offset:{-.069f,0.f,.069f})
                    b.box({.977f*s,.879f,hub.z+offset},{.111f,.009f,.012f},graphite,Metal);
                b.section();
                b.tube({.33f*s,.501f,1.474f*f},{.33f*s,.518f,1.707f*f},.039f,alloy);
            }
            b.section();
        }
        if(s<0)Cockpit::ChildSeat(b,1,saffron);
        else Cockpit::Driver(b,1,saffron);
        b.box({.661f*s,.464f,0},{.099f,.08f,.695f},saffron,Paint,.032f);
        b.box({.342f*s,.599f,.49f},{.287f,.012f,.278f},seal,Rubber,.009f);
        b.tube({.737f*s,.431f,-.618f},{.892f*s,.326f,-.46f},.032f,alloy);
        b.tube({.892f*s,.326f,-.463f},{.892f*s,.326f,.463f},.032f,alloy);
        b.tube({.737f*s,.431f,.618f},{.892f*s,.326f,.46f},.032f,alloy);
        // Roll hoop and rear stays. The open sides stay clear for suit ingress.
        V knee(.709f*s,1.669f,-.612f);
        b.tube({.709f*s,.567f,-.513f},knee,.042f,ceramic,Paint);
        b.tube(knee,{.58f*s,1.813f,-.612f},.043f,ceramic,Paint);
        b.tube({.711f*s,.674f,-1.484f},{.709f*s,1.559f,-.603f},.035f,graphite);
        b.box({.711f*s,1.56f,-.603f},{.052f,.065f,.063f},blue,Paint,.026f);
        b.tube({.698f*s,1.543f,-.606f},{.698f*s,1.543f,-.493f},.074f,graphite,Metal,10);
        b.tube({.698f*s,1.543f,-.499f},{.698f*s,1.543f,-.477f},.054f,ice,Light,10);
        b.tube({.477f*s,.75f,1.636f},{.477f*s,.75f,1.687f},.097f,alloy,Metal,12);
        b.tube({.477f*s,.75f,1.681f},{.477f*s,.75f,1.701f},.073f,ice,Light,12);
        b.box({.594f*s,.75f,1.649f},{.021f,.061f,.013f},amber,Light);
        // Two latching sample vaults with thermal jackets and corner protection.
        b.box({.334f*s,.93f,-1.147f},{.305f,.189f,.388f},blue,Paint,.044f);
        b.box({.334f*s,1.103f,-1.147f},{.312f,.05f,.395f},ceramic,Paint,.028f);
        b.box({.524f*s,.665f,-1.625f},{.15f,.051f,.018f},graphite,Metal);
        b.box({.524f*s,.665f,-1.646f},{.111f,.026f,.008f},{.9f,.04f,.012f},Light);
        if(b.detail){
            for(float q:{-1.f,1.f}){
                float x=.334f*s+q*.173f;
                b.box({x,.97f,-1.147f},{.027f,.191f,.401f},graphite,Fabric,.014f);
                b.box({x,1.057f,-1.559f},{.047f,.06f,.018f},alloy,Metal,.012f);
                b.box({x,1.042f,-1.579f},{.026f,.034f,.011f},saffron,Paint);
                b.box({x,.64f,.731f},{.072f,.021f,.071f},alloy,Metal,.012f,tilt(.82f,-.43f));
            }
            for(int j=-3;j<=3;j++)
                b.box({.342f*s,.612f,.461f+.058f*j},{.244f,.005f,.01f},graphite,Metal);
            b.box({.89f*s,.334f,0},{.073f,.021f,.245f},graphite,Metal,.013f);
            b.box({.761f*s,.465f,0},{.007f,.061f,.181f},blue,Paint,.005f);
            crest(b,{.77f*s,.42f,0},{0,0,-s*.079f},{0,.104f,0},ceramic);
            for(float f:{-1.f,1.f}){
                b.box({.762f*s,.466f,f*.306f},{.011f,.039f,.091f},graphite,Metal,.008f);
                b.tube({.768f*s,.473f,f*.362f},{.768f*s,.473f,f*.25f},.012f,alloy);
            }
            for(int j=-3;j<=3;j++)
                b.box({.89f*s,.356f,.062f*j},{.062f,.006f,.014f},alloy,Metal);
            b.tube({.671f*s,.877f,.89f},{.765f*s,1.164f,.807f},.02f,alloy);
            b.box({.772f*s,1.207f,.797f},{.112f,.067f,.039f},graphite,Metal,.023f);
            b.box({.772f*s,1.207f,.756f},{.095f,.051f,.006f},glazing,Glass,.005f);
            b.box({.522f*s,.945f,1.212f},{.048f,.013f,.291f},blue);
            for(int j=-2;j<=2;j++)
                b.box({.265f*s,.735f+.034f*j,1.652f},{.069f,.007f,.009f},alloy,Metal);
        }
    }
    // Secondary instruments for the survey operator, clear of the driver's knees.
    const auto panel=tilt(.86f,.67f);
    V screen(-.334f,1.192f,.664f);
    b.box({-.334f,.697f,.682f},{.093f,.114f,.119f},blue,Paint,.043f);
    b.beam({-.334f,.71f,.662f},screen,.124f,.083f,graphite,Metal,.015f);
    b.box(screen,{.317f,.191f,.051f},graphite,Metal,.028f,panel);
    b.box(screen-panel[2]*.053f,{.247f,.15f,.008f},seal,Glass,.005f,panel);
    for(float s:{-1.f,1.f}){
        if(!b.detail)continue;
        for(int i=0;i<5;i++){
            b.box(screen+panel*V(.29f*s,.116f-i*.057f,-.056f),{.023f,.014f,.011f},
                i==0?amber:alloy,i==0?Light:Metal,.004f,panel);
            b.box(screen+panel*V(.144f*s,.102f-i*.047f,-.064f),{.036f+.008f*i,.006f,.003f},
                i==4?amber:ice,Light,0,panel);
        }
    }
    if(b.detail)b.ring(screen-panel[2]*.068f,panel[2],.055f,.006f,ice,Light);
    Survey::dish(b);
    // Survey mast mounted to the rear deck, clear of the crew and antenna.
    const V mast(.334f,0,-1.601f);
    auto section=[&](float a,float h,float r,V color,int mat){
        b.tube(mast+V(0,a,0),mast+V(0,h,0),r,color,mat);
    };
    section(.682f,1.447f,.051f,graphite,Metal);
    section(1.41f,2.176f,.028f,alloy,Metal);
    section(1.41f,1.511f,.057f,saffron,Paint);
    b.box(mast+V(0,2.193f,0),{.155f,.081f,.098f},ceramic,Paint,.026f);
    for(float x:{-.077f,.077f}){
        const V lens=mast+V(x,2.193f,0);
        b.tube(lens+V(0,0,.08f),lens+V(0,0,.138f),.057f,graphite,Metal,10);
        b.tube(lens+V(0,0,.127f),lens+V(0,0,.144f),.04f,glazing,Glass,10);
    }
    section(2.258f,2.354f,.06f,graphite,Metal);
    section(2.35f,2.43f,.054f,amber,Light);
}

} // namespace Fleet
