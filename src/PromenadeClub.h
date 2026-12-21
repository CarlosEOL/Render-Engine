#pragma once
#include "WayfarerRooms.h"
#include "SolenneService.h"
#include "PromenadeClubLayout.h"

namespace Wayfarer::Club {
struct Stage {
    using D=Rooms::Decor;
    using V=glm::vec3;
    Fleet::Builder& b;
    D d;
    const V aqua=d.night?V(.552f,.332f,1.21f):V(.092f,.934f,1.22f);
    const V coral=d.night?V(1.29f,.239f,.127f):V(1.21f,.236f,.586f);
    static constexpr V up{0,1,0},front{0,0,1},black{.014f,.021f,.042f};
    static constexpr float deck=8.20f;

    // The stacks carry the entry arch. No posts on the dance floor or
    // in front of the glass. The grille points down the length of the room.
    void entrance(){
        const float z=speaker.z;
        for(float s:{-1.f,1.f}){
            const float x=s*speaker.x;
            const V light=s>0?aqua:coral;
            d.box(x,1.064f,z,speaker.width,2.128f,speaker.length,d.ink,.106f,D::metal);
            d.box(x,1.063f,z-.29f,.629f,1.928f,.044f,d.teal,.018f,D::hide);
            d.box(x,1.067f,z+.282f,.696f,1.885f,.057f,black,.024f,D::hide);
            d.box(x,1.012f,z-.305f,.046f,1.623f,.027f,light,0,D::lamp);
            for(float h:{.156f,2.02f})d.box(x,h,z,.814f,.039f,.605f,d.gold,.019f,D::metal);
            if(!b.detail)continue;
            for(float h:{.555f,1.173f,1.709f}){
                const float radius=h>1.5f?.156f:.272f;
                const V p=d.at(x,h,z+.312f);
                b.cone(p,p+front*.031f,radius,radius*.944f,d.nickel,D::metal,24);
                b.cone(p+front*.031f,p+front*.046f,radius*.918f,radius*.87f,light,D::lamp,24);
                b.cone(p+front*.046f,p+front*.063f,radius*.859f,radius*.79f,black,D::hide,24);
                b.oval(p+front*.059f,{radius*.425f,radius*.425f,.047f},d.marine,D::metal);
            }
        }
        // Concentric half ellipses roll into the top of each speaker.
        const int count=b.detail?46:16;
        auto edge=[&](int i,float offset,float depth){
            const float t=i*glm::pi<float>()/count;
            return d.at((2.287f+offset)*std::cos(t),2.071f+(.857f+offset)*std::sin(t),z+depth);
        };
        for(int i=0;i<count;++i){
            auto ribbon=[&](float r,float depth,float t,float end,V color,int material){
                b.quad(edge(i,r,depth),edge(i,t,end),edge(i+1,t,end),edge(i+1,r,depth),color,material);
            };
            ribbon(0,-.176f,0,-.09f,d.gold,D::metal);
            ribbon(0,-.09f,0,.09f,i<count/2?aqua:coral,D::lamp);
            ribbon(0,.09f,0,.176f,d.gold,D::metal);
            ribbon(.341f,.147f,.341f,-.147f,d.ink,D::metal);
            for(float s:{-1.f,1.f}){
                auto fillet=[&](float a,float da,float c,float dc,V tint,int mat){
                    if(s>0)ribbon(a,da,c,dc,tint,mat);
                    else ribbon(c,-dc,a,-da,tint,mat);
                };
                fillet(0,.176f,.064f,.227f,d.gold,D::metal);
                fillet(.064f,.227f,.112f,.193f,d.ink,D::hide);
                fillet(.112f,.193f,.274f,.193f,d.teal,D::metal);
                fillet(.274f,.193f,.341f,.147f,d.gold,D::metal);
            }
        }
    }
    // A flush radial parquet. Shallow coloured channels between the
    // sectors remain walkable all the way to the observation window.
    void floor(){
        const V origin=d.at(center.x,.016f,center.y);
        const int n=b.detail?64:24;
        auto dir=[&](int i){const auto v=Fleet::Builder::circle(i,n);return V(v.x,0,v.y);};
        for(int k=0;k<n;++k){
            const V a=dir(k),c=dir(k+1);
            const V glow=(k/(n/8))%2?coral:aqua;
            auto band=[&](float lo,float hi,V tint,int mat){
                b.quad(origin+a*lo,origin+c*lo,origin+c*hi,origin+a*hi,tint,mat);
            };
            b.tri(origin,origin+c*.586f,origin+a*.586f,d.ink,Fleet::Polished);
            band(.586f,.62f,d.gold,D::metal);
            for(int j=0;j<4;++j){
                const float inner=.62f+.59f*j;
                const V tone=(k/2+j)%2?V(.045f,.061f,.103f):black;
                band(inner,inner+.559f,tone,Fleet::Polished);
                const bool lit=(k+3*j)%8<3;
                band(inner+.559f,inner+.59f,lit?glow:d.nickel,lit?D::lamp:D::metal);
            }
            band(2.98f,3.117f,d.walnut,D::wood);
            band(3.117f,3.146f,glow,D::lamp);
            band(3.146f,radius,d.gold,D::metal);
            b.quad(origin+c*radius,origin+a*radius,origin+a*radius-up*.017f,origin+c*radius-up*.017f,black,D::metal);
        }
    }
    void lights(){
        const V p=d.at(0,2.785f,center.y);
        b.tube(p+up*.255f,p+up*.664f,.019f,d.gold,D::metal);
        b.cone(p+up*.46f,p+up*.664f,.18f,.613f,d.ink,D::metal,24);
        // Each small mirror has its own flat normal and a dark grout
        // line. The central ball clears a standing suit by half a metre.
        b.oval(p,V(.31f),black,Fleet::Polished);
        if(b.detail){
            constexpr int rows=14;
            for(int j=0;j<rows;++j){
                const float step=glm::pi<float>()/rows,angle=(j-rows*.5f)*step;
                const int tiles=std::max(5,int(28*std::cos(angle+.5f*step)));
                auto mirror=[&](float a,float h){
                    const float t=(a+.5f*(j%2))*glm::two_pi<float>()/tiles;
                    const float v=angle+step*h;
                    return p+.318f*V(std::cos(t)*std::cos(v),std::sin(v),-std::sin(t)*std::cos(v));
                };
                for(int k=0;k<tiles;++k){
                    const int tone=(j*17+k*23)%13;
                    const auto color=tone==0?coral:tone==4?aqua:d.nickel*(.615f+.109f*tone);
                    b.quad(mirror(k+.034f,.034f),mirror(k+.966f,.034f),
                           mirror(k+.966f,.966f),mirror(k+.034f,.966f),color,Fleet::Polished);
                }
            }
        }
        const V crown=d.at(0,3.136f,center.y);
        b.ring(crown,up,2.504f,.084f,d.ink,D::metal);
        b.ring(crown-.057f*up,up,2.443f,.021f,d.gold,D::metal);
        for(float s:{-1.f,1.f})for(float t:{-1.f,1.f}){
            const V q=d.at(s*2.24f,2.78f,center.y+t*1.12f);
            b.tube(q+up*.19f,q+up*.675f,.041f,d.gold,D::metal);
            b.cone(q+up*.015f,q+up*.261f,.198f,.101f,d.ink,D::metal);
            b.tube(q,q+up*.017f,.184f,s==t?aqua:coral,D::lamp);
        }
    }
    // One rolled perimeter defines both counters and their raised inlays.
    void counter(float side,float top){
        constexpr float r=.237f;
        const int n=b.detail?8:3;
        const V origin=d.at(side*console.x,0,console.z);
        auto point=[&](int k,float inset,float y){
            const int corner=(k/(n+1))%4;
            const float a=(corner+float(k%(n+1))/n)*glm::half_pi<float>();
            const float x=(console.width*.5f-r)*(corner==0||corner==3?1:-1);
            const float z=(console.length*.5f-r)*(corner<2?1:-1);
            return origin+V(x+(r-inset)*std::cos(a),y,z+(r-inset)*std::sin(a));
        };
        for(int i=0;i<4*(n+1);++i){
            auto band=[&](float h,float inset,float y,float end,V tint,int mat){
                b.quad(point(i,inset,h),point(i,end,y),point(i+1,end,y),point(i+1,inset,h),tint,mat);
            };
            const V glow=side<0?V(.053f,.711f,1.31f):aqua;
            band(0,.128f,.096f,.128f,d.ink,D::metal);
            band(.096f,.128f,.133f,.122f,glow,D::lamp);
            band(.133f,.122f,.19f,.062f,d.gold,D::metal);
            band(.19f,.062f,top-.195f,.049f,side<0?black:d.teal,D::hide);
            if(side<0 && b.detail){
                // Run individual teak flutes around the rolled corners.
                // On the front face the upper rail carries drink names.
                const V a=point(i,.057f,.195f),c=point(i+1,.057f,.195f);
                const int count=glm::max(1,int(glm::length(c-a)/.064f));
                for(int k=0;k<count;++k){
                    const float t=(k+.5f)/count;
                    const V low=glm::mix(a,c,t);
                    const float h=low.x>origin.x+.361f?.558f:top-.195f;
                    const V high=glm::mix(point(i,.048f,h),point(i+1,.048f,h),t);
                    b.beam(low,high,.015f,.015f,d.walnut,D::wood);
                }
            }
            band(top-.195f,.049f,top-.155f,.045f,d.gold,D::metal);
            band(top-.155f,.045f,top-.117f,.045f,glow,D::lamp);
            band(top-.117f,.045f,top-.079f,0,d.ink,D::metal);
            band(top-.079f,0,top-.026f,0,d.gold,D::metal);
            band(top-.026f,0,top,.023f,d.shell,D::stone);
            b.tri(origin+top*up,point(i+1,.023f,top),point(i,.023f,top),d.shell,D::stone);
        }
    }
    void bar(){
        counter(-1,1.045f);
        if(!b.detail)return;
        constexpr const char* names[]={"FLUTE","ORANGE","COLA","LIME"};
        for(int i=0;i<4;++i){
            const auto p=Drink(i);
            b.tube(p-up*.01f,p-up*.004f,.121f,d.gold,D::metal,20);
            b.tube(p-up*.004f,p,.103f,d.ink,D::stone,20);
            LuxuryMesh::Serve(b,p+up*(servings[i]==LuxuryMesh::Flute?.069f:.068f),servings[i]);
            Fleet::Casino::Lettering(b,names[i],d.at(-3.847f,.67f,p.z),-front,up,.092f,d.cream,D::stone);
        }
        // Recessed rear shelf with a retaining rail. Keep the four
        // mirrored saucers closest to the patron, in front of the stock.
        const float x=-4.47f;
        d.box(x,1.084f,center.y,.287f,.083f,2.714f,d.walnut,.025f,D::wood);
        for(int i=0;i<10;++i){
            const V p=d.at(x,1.126f,center.y+.256f*(i-4.5f));
            const V bottle=i%3==0?d.teal:i%3==1?d.oak:V(.338f,.037f,.091f);
            const float h=.183f+.02f*(i%4);
            LuxuryMesh::ServingProfile(b,p,Fleet::Polished,{
                {0,0,bottle},{0,.059f,bottle},{h,.059f,bottle},{h+.045f,.018f,bottle},
                {h+.112f,.018f,bottle},{h+.116f,.021f,d.gold},{h+.137f,.021f,d.gold},{h+.137f,0,d.gold}},12);
            b.tube(p+up*.076f,p+up*.152f,.061f,i%2?d.linen:d.ink,D::hide,12);
        }
        for(float s:{-1.f,1.f})d.drum(x+.087f,1.116f,center.y+s*1.29f,.014f,.121f,d.gold);
        b.tube(d.at(x+.087f,1.229f,center.y-1.29f),d.at(x+.087f,1.229f,center.y+1.29f),.012f,d.gold,D::metal,8);
    }
    void mixer(){
        counter(1,.96f);
        if(!b.detail)return;
        const float x=console.x,z=center.y;
        d.box(x,.991f,z,.741f,.062f,2.662f,black,.025f,D::metal);
        for(float s:{-1.f,1.f}){
            const float slot=z+s*.837f;
            const V glow=s<0?aqua:coral;
            d.drum(x,1.022f,slot,.329f,.024f,d.nickel);
            d.drum(x,1.046f,slot,.305f,.019f,black,Fleet::Polished);
            d.drum(x,1.065f,slot,.122f,.008f,glow,D::lamp);
            b.ring(d.at(x,1.065f,slot),up,.269f,.006f,d.gold,D::metal);
            for(int i=0;i<6;++i)
                d.box(x+.236f-i*.093f,1.033f,slot+s*.389f,.07f,.021f,.069f,i==2?glow:d.nickel,.007f,i==2?D::lamp:D::metal);
        }
        for(int i=0;i<7;++i){
            const float lane=z+.105f*(i-3);
            d.box(x+.101f,1.028f,lane,.352f,.012f,.013f,d.nickel,0,D::metal);
            d.box(x+.157f*std::sin(i*1.78f)+.1f,1.053f,lane,.063f,.059f,.084f,d.cream,.016f,D::stone);
            for(float offset:{-.278f,-.166f})d.drum(x+offset,1.022f,lane,.031f,.057f,d.nickel);
        }
        Fleet::Casino::Lettering(b,"DJ",d.at(3.846f,.553f,z),front,up,.239f,d.cream,D::stone);
    }
};

inline void Build(Fleet::Builder& b,bool night){
    Stage stage{b,{b,1.f,night}};
    stage.entrance();
    stage.floor();
    stage.lights();
    stage.bar();
    stage.mixer();
}
}
