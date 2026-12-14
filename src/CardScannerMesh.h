#pragma once
#include "VehicleBuilder.h"

namespace CardScanner {
// Mount the rear face at the origin with +Z pointing out of the wall.
// The display and housing use millimetres in this local drawing.
inline void Append(Fleet::Builder& b,bool granted){
    using namespace Fleet;
    using P=glm::vec2;
    const V ceramic(.66f,.72f,.76f),alloy(.36f,.46f,.54f),casework(.07f,.10f,.14f);
    const V gasket(.012f,.018f,.027f),screen(.008f,.026f,.05f),ice(.065f,.56f,.86f);
    const V status=granted?V(.012f,.84f,.24f):V(.95f,.21f,.014f);
    auto p=[](P xy,float z){return V(xy,z)*.001f;};
    auto rect=[&](P a,P d,float z,V tint,int finish){
        b.quad(p(a,z),p({d.x,a.y},z),p(d,z),p({a.x,d.y},z),tint,finish);
    };
    auto line=[&](P a,P d,float w,float z,V tint,int finish=Light){
        const P side=glm::normalize(P(a.y-d.y,d.x-a.x))*(w*.5f);
        b.quad(p(a-side,z),p(d-side,z),p(d+side,z),p(a+side,z),tint,finish);
    };
    auto plate=[&](float y,float w,float h,float rear,float front,float cut,float lip,V tint,int finish){
        const P ring[]={{-w+cut,-h},{w-cut,-h},{w,-h+cut},{w,h-cut},
                        {w-cut,h},{-w+cut,h},{-w,h-cut},{-w,-h+cut}};
        const P scale(1-lip/w,1-lip/h);
        const P offset(0,y);
        for(int i=0;i<8;++i){
            const auto a=ring[i],d=ring[(i+1)%8];
            const auto u=p(a+offset,front-lip),v=p(d+offset,front-lip);
            const auto s=p(a*scale+offset,front),t=p(d*scale+offset,front);
            b.quad(p(a+offset,rear),p(d+offset,rear),v,u,tint,finish);
            if(lip>0)b.quad(u,v,t,s,tint,finish);
            b.tri(p(offset,front),s,t,tint,finish);
            if(rear==0)b.tri(p(offset,rear),p(d+offset,rear),p(a+offset,rear),tint,finish);
        }
    };

    // Isolation seal, anodised back box and separately edged ceramic fascia.
    if(b.detail){
        plate(0,106,146,0,8,14,1,gasket,Rubber);
        plate(0,110,150,6,27,18,4,casework,Metal);
        plate(0,105,145,26,30,15,1,gasket,Rubber);
        plate(0,106,146,29,38,16,3,ceramic,Paint);
        plate(4,89,96,37,41,11,2,alloy,Metal);
        plate(4,85,92,40,43,9,1,screen,Paint);
        for(float side:{-1.f,1.f}){
            for(float y:{-128.f,128.f}){
                const P at(88*side,y);
                b.cone(p(at,37),p(at,39),.006f,.005f,gasket,Rubber,10);
                b.cone(p(at,38.6f),p(at,40),.0045f,.004f,alloy,Metal,10);
                b.tube(p(at,39.7f),p(at,40.4f),.002f,gasket,Matte,6);
            }
            // Index marks engraved into the frame and a pair of optical windows.
            for(int i=0;i<4;++i){
                const P c(96*side,-11.f+7*i);
                rect(c-P(3,1),c+P(3,1),38.5f,casework,Matte);
            }
            const P lens(69*side,120);
            b.tube(p(lens,37),p(lens,39),.006f,gasket,Rubber,10);
            b.cone(p(lens,38.4f),p(lens,40),.005f,.0034f,ice,Glass,10);
        }
        plate(120,54,9,37,40,6,1,casework,Metal);
        plate(-114,69,18,37,40,8,1,gasket,Rubber);
    }else{
        plate(0,110,150,0,38,17,0,ceramic,Paint);
        rect({-85,-88},{85,96},40,screen,Paint);
        rect({-69,-132},{69,-96},40,gasket,Rubber);
    }
    rect({-46,116},{46,124},41,status,Light);

    // The clipped corner and split chip match the game's inventory cards.
    auto card=[&](float x,float top,float z,V tint,int finish){
        rect({-x,-44-top},{x,-4},z,tint,finish);
        b.quad(p({-x,-4},z),p({x,-4},z),p({x-top-4,top},z),p({-x,top},z),tint,finish);
    };
    card(52,10,43.5f,ice,Light);
    card(47,5,44,screen,Matte);
    rect({-45,-14},{45,-4},44.5f,ice,Light);
    rect({-37,-41},{-15,-24},44.5f,V(.91f,.57f,.15f),Light);
    if(b.detail){
        for(float x:{-30.f,-23.f})rect({x,-41},{x+1.5f,-24},45,screen,Matte);
        rect({-37,-33},{-15,-31.5f},45,screen,Matte);
        for(float x:{5.f,17.f,29.f})line({x,-39},{x+5,-25},6,44.5f,ice);
        for(float s:{-1.f,1.f})for(float t:{-1.f,1.f}){
            const P c(s*72,t*79+4);
            line(c,c-P(14*s,0),2,44,alloy,Metal);
            line(c,c-P(0,14*t),2,44,alloy,Metal);
        }
    }
    const int segments=b.detail?12:5;
    for(float radius:{16.f,30.f,44.f}){
        auto arcPoint=[&](int i,float r){
            const float a=-.86f+1.72f*i/segments;
            return p({r*std::sin(a),26+r*std::cos(a)},44);
        };
        for(int j=0;j<segments;++j)
            b.quad(arcPoint(j,radius+3),arcPoint(j+1,radius+3),
                   arcPoint(j+1,radius-3),arcPoint(j,radius-3),ice,Light);
    }
    // State is legible by shape as well as colour. The low LOD uses just the icon.
    const P icon(b.detail?-45.f:0.f,-114.f);
    auto mark=[&](P a,P d){line(icon+a,icon+d,5,41.5f,status);};
    if(granted){
        mark({-11,0},{-3,-8});
        mark({-5,-8},{11,9});
    }else{
        rect(icon-P(10,10),icon+P(10,2),41.5f,status,Light);
        rect(icon+P(-7,2),icon+P(7,11),41.5f,status,Light);
        rect(icon+P(-4,2),icon+P(4,8),42,screen,Matte);
        rect(icon+P(-1.5f,-7),icon+P(1.5f,-1),42,screen,Matte);
    }
    if(!b.detail)return;
    // Four compact stencil characters, without a font atlas or extra draw call.
    const char* label=granted?"PASS":"LOCK";
    for(int i=0;i<4;++i){
        const P c(-18.f+21*i,-114);
        auto stroke=[&](P a,P d){line(c+a,c+d,3.5f,42,status);};
        const char ch=label[i];
        stroke({-6,ch=='S'?0.f:-9.f},{-6,9});
        if(ch!='K' && ch!='L')stroke({-6,8},{6,8});
        if(ch=='O'||ch=='C'||ch=='L'||ch=='S')stroke({-6,-8},{6,-8});
        if(ch=='S'||ch=='P'||ch=='A')stroke({-6,0},{6,0});
        if(ch=='O'||ch=='P'||ch=='A')stroke({6,ch=='P'?-1.f:-9.f},{6,9});
        if(ch=='S')stroke({6,-9},{6,0});
        if(ch=='K'){stroke({-6,0},{7,9});stroke({-6,0},{7,-9});}
    }
}
}
