#pragma once
#include "CasinoArt.h"

namespace Fleet::Casino {
namespace CardArt {
using P=glm::vec2;
inline const V paper(.97f,.93f,.82f),edge(.64f,.54f,.39f),ink(.013f,.023f,.052f),
    ruby(.71f,.018f,.048f),foil(.92f,.59f,.17f),blue(.033f,.14f,.28f);

// Coordinates on the stock are in card widths. Printing layers stay in metres.
struct Print {
    Builder& b;
    V base,right,up;
    float w;
    V at(P p,float height)const{return base+w*(right*p.x+up*p.y)+V(0,height,0);}
    V on(P p,int layer)const{return at(p,.0012f+.000095f*layer);}
    void tri(P a,P c,P d,V tint,int layer,int mat=Matte)const{
        if((c.x-a.x)*(d.y-a.y)<(c.y-a.y)*(d.x-a.x))std::swap(c,d);
        b.tri(on(a,layer),on(c,layer),on(d,layer),tint,mat);
    }
    void rect(float x,float y,V tint,int layer,int mat=Matte)const{
        b.quad(on({-x,-y},layer),on({x,-y},layer),on({x,y},layer),on({-x,y},layer),tint,mat);
    }
    void stock()const{
        P border[16];
        for(int i=0;i<16;++i){
            const V q=Builder::circle(i-i/4,12);
            border[i]=P(i<4||i>=12?.44f:-.44f,i<8?.64f:-.64f)+.06f*P(q.x,q.y);
        }
        for(int i=0;i<16;++i){
            P a=border[i],c=border[(i+1)%16];
            tri({0,0},a,c,paper,0);
            b.tri(base,at(c,0),at(a,0),edge,Matte);
            b.quad(at(a,0),at(c,0),on(c,0),on(a,0),edge,Matte);
        }
    }
    void back()const{
        rect(.453f,.651f,ink,1);
        rect(.427f,.625f,foil,2,Metal);
        rect(.414f,.612f,ink,3);
        for(int y=-4;y<=4;++y)for(int x=-3;x<=3;++x){
            const P c(x*.115f,y*.132f);
            if(glm::dot(c,c)<.113f)continue;
            const P a(.048f,0),d(0,.056f);
            b.quad(on(c-a,4),on(c-d,4),on(c+a,4),on(c+d,4),blue,Matte);
        }
        auto radial=[](int i,float r){auto q=Builder::circle(i,48);return P(q.x,q.y)*r;};
        for(int i=0;i<48;++i){
            const P a=radial(i,.25f),c=radial(i+1,.25f);
            b.quad(on(a,5),on(radial(i,.262f),5),on(radial(i+1,.262f),5),on(c,5),foil,Metal);
            const P tip=radial(i,i%6==0?.229f:.166f);
            if(i%2==0)tri(radial(i+47,.09f),tip,radial(i+1,.09f),foil,5,Metal);
            tri({0,0},radial(i,.067f),radial(i+1,.067f),foil,5,Metal);
        }
    }
    void pip(P center,float size,char suit,V dye)const{
        auto p=[&](P v){return center+v*size;};
        if(suit=='D'){
            b.quad(on(p({0,-.5f}),2),on(p({.39f,0}),2),on(p({0,.5f}),2),on(p({-.39f,0}),2),dye,Matte);
            return;
        }
        // Right half of each silhouette. The other side shares its centre seam.
        static const P heart[]={{0,.26f},{.12f,.415f},{.26f,.45f},{.4f,.38f},{.475f,.245f},
            {.47f,.09f},{.38f,-.09f},{0,-.49f}};
        static const P spade[]={{0,.52f},{.37f,.12f},{.45f,-.02f},{.44f,-.17f},
            {.34f,-.29f},{.2f,-.32f},{.048f,-.21f},{0,-.21f}};
        static const P club[]={{0,.5f},{.16f,.45f},{.225f,.30f},{.213f,.18f},{.132f,.064f},
            {.30f,.105f},{.44f,.032f},{.497f,-.12f},{.442f,-.26f},{.30f,-.34f},{.16f,-.32f},
            {.048f,-.21f},{0,-.21f}};
        auto draw=[&](const auto& path){
            for(float side:{-1.f,1.f}){
                P a=path[0];
                for(P c:path){
                    c.x*=side;
                    if(a!=c)tri(center,p(a),p(c),dye,2);
                    a=c;
                }
            }
        };
        if(suit=='H')draw(heart);
        else {
            if(suit=='S')draw(spade);else draw(club);
            b.quad(on(p({-.18f,-.48f}),2),on(p({.18f,-.48f}),2),
                   on(p({.048f,-.21f}),2),on(p({-.048f,-.21f}),2),dye,Matte);
        }
    }
    void court(char rank,V dye)const{
        rect(.292f,.564f,ink,1);
        rect(.278f,.55f,V(.72f,.42f,.14f),2);
        for(float s:{-1.f,1.f}){
            auto paint=[&](P a,P c,P d,V color,int layer){tri(s*a,s*c,s*d,color,layer);};
            const V robe=dye==ruby?blue:ruby;
            paint({-.27f,0},{.27f,0},{0,.31f},robe,3);
            paint({-.25f,.13f},{.25f,.01f},{-.137f,.21f},foil,4);
            paint({-.25f,.01f},{.25f,.13f},{.137f,.21f},dye,5);
            paint({-.18f,.43f},{.15f,.43f},{-.15f,.22f},ink,4);
            paint({-.09f,.393f},{.131f,.393f},{.072f,.193f},paper,5);
            paint({.118f,.35f},{.173f,.28f},{.08f,.265f},paper,6);
            paint({.039f,.336f},{.11f,.336f},{.072f,.309f},ink,7);
            if(rank=='J'){
                paint({-.20f,.38f},{.18f,.38f},{-.14f,.53f},ruby,6);
                paint({-.14f,.394f},{-.23f,.52f},{-.165f,.498f},paper,7);
            }else{
                for(int k=-1;k<=1;++k){
                    float x=.101f*k;
                    paint({x-.05f,.38f},{x+.05f,.38f},{x*1.45f,k?.478f:.53f},foil,6);
                }
                if(rank=='K')paint({-.056f,.235f},{.13f,.247f},{.025f,.111f},ink,6);
                else paint({-.145f,.34f},{-.064f,.299f},{-.15f,.094f},foil,6);
            }
        }
    }
    void face(char rank,char suit)const{
        const V dye=suit=='D'||suit=='H'?ruby:ink;
        const char label[]={rank,0};
        for(float s:{-1.f,1.f}){
            Lettering(b,rank=='T'?"10":label,on(P(-.38f,.552f)*s,2),right*s,up*s,
                      w*(rank=='T'?.132f:.18f),dye,Matte);
            pip(P(-.38f,.365f)*s,.132f*s,suit,dye);
        }
        if(rank=='A'){
            pip({0,0},.615f,suit,dye);
            for(float s:{-1.f,1.f}){
                const P c(0,.445f*s),a(.043f,0),d(0,.05f);
                b.quad(on(c-a,2),on(c-d,2),on(c+a,2),on(c+d,2),foil,Metal);
                for(float t:{-1.f,1.f})
                    tri(c+P(.072f*t,.014f),c+P(.072f*t,-.014f),c+P(.248f*t,0),foil,2,Metal);
            }
        }
        else if(rank=='K'||rank=='Q'||rank=='J')court(rank,dye);
        else {
            const int count=rank=='T'?10:rank-'0';
            if(count<=3){
                pip({0,.42f},.225f,suit,dye);
                pip({0,-.42f},-.225f,suit,dye);
                if(count==3)pip({0,0},.225f,suit,dye);
                return;
            }
            const int rows=count>=9?4:count>=6?3:2;
            for(int j=0;j<rows;++j)for(float s:{-1.f,1.f}){
                float y=.46f-.92f*j/(rows-1);
                pip({.185f*s,y},y<0?-.19f:.19f,suit,dye);
            }
            if(count==4||count==6)return;
            const float y=count==7||count==8?.23f:count==10?.306f:0.f;
            pip({0,y},.19f,suit,dye);
            if(count==8||count==10)pip({0,-y},-.19f,suit,dye);
        }
    }
};
} // namespace CardArt

inline void Card(Builder& b,V center,float width,float angle,char rank,char suit){
    const float c=std::cos(angle),s=std::sin(angle);
    const CardArt::Print card{b,center,{c,0,-s},{-s,0,-c},width};
    card.stock();
    if(rank=='*')card.back();else card.face(rank,suit);
}

// A missing or concealed card must never expose a rank or suit.
inline void Card(Builder& b,V center,float width,float angle,int value){
    if(value<0 || value>=52)Card(b,center,width,angle,'*',' ');
    else Card(b,center,width,angle,"23456789TJQKA"[value%13],"SHDC"[value/13]);
}
} // namespace Fleet::Casino
