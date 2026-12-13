#pragma once
#include "PickupGeometry.h"
#include <cmath>
#include <initializer_list>
#include <string_view>

namespace PickupMesh {
namespace collectibles {

using P=glm::vec2;
using AstronautMesh::Matte;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;

// Artwork coordinates are millimetres, with the reader on the -Z side.
inline V CardPoint(P p,float height){return V(-p.x,height,p.y)*.001f;}

inline void Card(Geometry& g,Kind kind,bool detailed){
    const int level=kind==Kind::Crew?1:kind==Kind::Science?2:3;
    const V accent=level==1?V(.026f,.32f,.92f):level==2?V(.018f,.68f,.42f):V(.96f,.225f,.042f);
    const V ink(.016f,.025f,.042f),shell(.038f,.062f,.097f),silver(.46f,.54f,.61f),
        white(.89f,.93f,.91f),gold(.96f,.58f,.16f);
    // One clipped corner keys the reader. Two narrow bevels meet the metal edge.
    const P outline[]={{-49,-34},{49,-34},{54,-29},{54,22},{42,34},{-49,34},{-54,29},{-54,-29}};
    for(int i=0;i<8;++i){
        const P a=outline[i],b=outline[(i+1)%8];
        auto edge=[&](float h,float k,float nextH,float nextK,V tint){
            g.face(CardPoint(k*a,h),CardPoint(k*b,h),CardPoint(nextK*b,nextH),CardPoint(nextK*a,nextH),tint);
        };
        const float k=detailed?.976f:1.f;
        if(detailed){
            edge(-2.2f,k,-1.4f,1,ink);
            edge(-1.4f,1,1.4f,1,i==3?accent:silver*.46f);
            edge(1.4f,1,2.2f,k,silver);
        }else edge(-2.2f,1,2.2f,1,silver);
        g.tri(CardPoint(P(0),2.2f),CardPoint(k*a,2.2f),CardPoint(k*b,2.2f),shell,Matte);
        g.tri(CardPoint(P(0),-2.2f),CardPoint(k*b,-2.2f),CardPoint(k*a,-2.2f),shell,Matte);
    }
    auto panel=[&](std::initializer_list<P> points,float h,V tint,int mat=Matte){
        auto a=points.begin();
        for(auto b=a+1;b+1!=points.end();++b)
            g.tri(CardPoint(*a,h),CardPoint(*b,h),CardPoint(*(b+1),h),tint,mat);
    };
    auto rect=[&](float x,float z,float w,float h,float y,V tint,int mat=Matte){
        const P a(x,z),b(x+w,z),c(x+w,z+h),d(x,z+h);
        g.face(CardPoint(a,y),CardPoint(y>0?b:d,y),CardPoint(c,y),CardPoint(y>0?d:b,y),tint,mat);
    };
    panel({{-47,-31},{-18,-31},{-9,31},{-47,31},{-51,27},{-51,-27}},2.4f,accent);
    rect(-51,9,102,12,-2.4f,ink);
    rect(-47,-27,94,4,-2.4f,accent);
    rect(-9,-12,21,17,2.4f,detailed?ink:gold,Metal);
    for(int i=0;i<3;++i){
        const float x=19.f+9.f*float(i);
        panel({{x,-12},{x+6,-12},{x+11,5},{x+5,5}},2.4f,i<level?accent:ink);
        if(i<level)rect(x+1,-16,5,1.6f,2.4f,accent*.68f,Lamp);
    }
    if(!detailed)return;

    // Split contacts, scan strip and the serial panel on the reverse.
    for(int i=0;i<3;++i)for(int j=0;j<3;++j){
        const float x=-8.f+6.5f*float(i),z=-11.f+5.2f*float(j);
        rect(x,z,6,4.7f,2.6f,gold*((i+j)%2?.83f:1.f),Metal);
    }
    rect(-10,10,55,1,2.4f,accent);
    rect(-45,-15,54,16,-2.4f,silver);
    for(int i=0;i<level;++i)rect(21.f+8.f*float(i),-15,5,16,-2.4f,accent);
    for(int i=0;i<26;++i){
        const float x=2.15f*float(i),w=.45f+.39f*float((i*i+level*i+3)%5);
        rect(-11+x,-27,w,6,2.4f,silver);
        if(i<21)rect(-41+x,-13,w,12,-2.6f,ink);
    }
    rect(-43,23,20,4,2.6f,ink);
    rect(-41,24,16,2,2.8f,accent*.6f,Lamp);

    // Printed insignia stay legible even without colour or text.
    if(level==1){
        panel({{-46,-16},{-20,-16},{-22,-10},{-29,-7},{-37,-7},{-44,-10}},2.6f,white);
        panel({{-38,-6},{-28,-6},{-24,-2},{-24,7},{-29,12},{-37,12},{-42,7},{-42,-2}},2.6f,white);
        panel({{-38,-2},{-28,-2},{-26,1},{-26,5},{-40,5},{-40,1}},2.8f,ink);
    }else if(level==2){
        rect(-39,10,12,3,2.6f,white);
        rect(-37,2,8,8,2.6f,white);
        panel({{-46,-16},{-20,-16},{-29,2},{-37,2}},2.6f,white);
        panel({{-41,-13},{-25,-13},{-29,-5},{-37,-5}},2.8f,ink);
    }else{
        for(float z:{-16.f,-6.f,4.f}){
            panel({{-46,z},{-33,z+6},{-33,z+12},{-46,z+6}},2.6f,white);
            panel({{-33,z+6},{-20,z},{-20,z+6},{-33,z+12}},2.6f,white);
        }
    }

    // Condensed single-line capitals need no texture atlas or UI draw pass.
    const std::string_view label=level==1?"CREW":level==2?"SCIENCE":"COMMAND";
    float x=-6.f;
    for(char ch:label){
        auto stroke=[&](std::initializer_list<P> path){
            for(auto p=path.begin();p+1!=path.end();++p){
                const P along=.68f*glm::normalize(*(p+1)-*p),across(-along.y,along.x);
                const P a=P(x,16)+*p-along,b=P(x,16)+*(p+1)+along;
                panel({a-across,b-across,b+across,a+across},2.4f,white);
            }
        };
        switch(ch){
        case 'A':stroke({{0,0},{0,6},{1,7},{3,7},{4,6},{4,0}});stroke({{0,3},{4,3}});break;
        case 'C':stroke({{4,7},{0,7},{0,0},{4,0}});break;
        case 'D':stroke({{0,0},{0,7},{3,7},{4,6},{4,1},{3,0},{0,0}});break;
        case 'E':stroke({{4,7},{0,7},{0,0},{4,0}});stroke({{0,3.5f},{3,3.5f}});break;
        case 'I':stroke({{2,7},{2,0}});stroke({{0,7},{4,7}});stroke({{0,0},{4,0}});break;
        case 'M':stroke({{0,0},{0,7},{2,4},{4,7},{4,0}});break;
        case 'N':stroke({{0,0},{0,7},{4,0},{4,7}});break;
        case 'O':stroke({{0,0},{0,7},{4,7},{4,0},{0,0}});break;
        case 'R':stroke({{0,0},{0,7},{4,7},{4,3.5f},{0,3.5f}});stroke({{1,3.5f},{4,0}});break;
        case 'S':stroke({{4,7},{0,7},{0,3.5f},{4,3.5f},{4,0},{0,0}});break;
        case 'W':stroke({{0,7},{0,0},{2,3},{4,0},{4,7}});break;
        }
        x+=level==1?9.f:7.25f;
    }
}

// Irregular, closed pieces of host rock and native metal. The upper band
// follows the broken edge so the quartz seam shows between the crystals.
inline void Rock(Geometry& g,V center,V size,float phase,V base,V seam,bool detailed,int mat=Matte,bool flat=false){
    const int n=detailed?9:6;
    auto point=[&](V offset){return (center+size*offset)*.001f;};
    auto ring=[&](int i,bool upper){
        const float t=6.2831853f*float(i%n)/float(n)+phase;
        const float a=t+(upper?.23f:0.f);
        const float r=(upper?.68f:.96f)+.12f*std::sin(3*a+phase)+.07f*std::cos(5*a);
        return point({r*std::cos(a),(upper?.57f:-.26f)+.16f*std::sin(4*a),r*std::sin(a)});
    };
    const V bottom=point({-.12f,-1,.08f}),top=point({.12f,1,-.08f});
    for(int i=0;i<n;++i){
        const V a=ring(i,false),b=ring(i+1,false),c=ring(i,true),d=ring(i+1,true);
        const float tone=.75f+.23f*std::cos(phase+2.4f*float(i));
        if(flat){
            // A sawn foot gives the whole specimen a stable contact patch.
            const V scale(.54f,0,.54f);
            const V p=bottom+(a-bottom)*scale,q=bottom+(b-bottom)*scale;
            g.tri(bottom,p,q,base*.53f,mat);
            g.face(p,a,b,q,base*(.71f*tone),mat);
        }else g.tri(bottom,a,b,base*(.71f*tone),mat);
        g.tri(a,c,b,base*tone,mat);
        g.tri(b,c,d,seam*tone,mat);
        g.tri(top,d,c,seam*(1.15f-.35f*tone),mat);
    }
}

// Tilt each six-sided prism around its own growth axis. Alternating angular
// offsets produce the three large and three small termination facets.
inline void Crystal(Geometry& g,V root,V tip,float radius,float angle,bool violet,bool detailed){
    const V axis=glm::normalize(tip-root);
    const V u=glm::normalize(glm::cross(axis,V(0,0,1))),v=glm::cross(u,axis);
    const V body=violet?V(.49f,.136f,.92f):V(.55f,.84f,.97f);
    const V cap=violet?V(.74f,.415f,1.f):V(.92f,.984f,1.f);
    V base[6],shoulder[6];
    for(int i=0;i<6;++i){
        const float a=angle+1.04719755f*float(i)+(i%2?.11f:-.11f);
        const V radial=radius*(std::cos(a)*u+std::sin(a)*v);
        base[i]=(root+.83f*radial)*.001f;
        shoulder[i]=(tip-axis*(radius*(i%2?.87f:1.19f))+radial)*.001f;
    }
    for(int i=0;i<6;++i){
        const int j=(i+1)%6;
        const V a=base[i],b=base[j],c=shoulder[i],d=shoulder[j];
        const float tone=.78f+.2f*std::cos(2.6f*float(i)+angle);
        g.tri(root*.001f,a,b,body*.4f,Matte);
        if(detailed){
            const V e=glm::mix(a,c,.37f),f=glm::mix(b,d,.37f);
            g.face(a,e,f,b,glm::mix(cap,body,.33f)*tone,Matte);
            g.tri(e,c,f,body*(tone*.74f),Metal);
            g.tri(f,c,d,body*tone,Metal);
        }else g.face(a,c,d,b,body*tone,Metal);
        g.tri(tip*.001f,d,c,glm::mix(body,cap,i%2?.86f:.33f)*tone,Metal);
    }
}

inline void Mineral(Geometry& g,Kind kind,bool detailed){
    const V slate(.115f,.147f,.185f),agate(.54f,.51f,.58f);
    if(kind==Kind::Copper){
        const V oxide(.027f,.24f,.185f),patina(.11f,.58f,.43f),
            copper(.88f,.305f,.123f),bright(.97f,.48f,.207f);
        Rock(g,{0,-7,0},{65,43,51},.15f,oxide,patina,detailed,Matte,true);
        auto nugget=[&](V p,V r,float phase){Rock(g,p,r,phase,copper,bright,detailed,Metal);};
        nugget({-29,8,6},{37,37,32},.57f);
        nugget({9,16,-7},{34,37,34},1.2f);
        nugget({41,3,8},{29,28,29},2.1f);
        nugget({-24,-6,-31},{25,23,19},.78f);
        if(detailed){
            nugget({-2,2,32},{26,20,16},.41f);
            nugget({-49,-5,-15},{19,27,16},2.f);
            nugget({38,-17,-24},{15,19,16},1.7f);
            nugget({-6,29,14},{14,19,17},1.8f);
            Rock(g,{-33,23,-12},{14,13,10},.32f,oxide,patina,true);
            Rock(g,{26,20,19},{13,15,14},1.65f,oxide,patina,true);
            Rock(g,{12,21,-32},{12,9,10},2.7f,oxide,patina,true);
        }
        return;
    }
    const bool violet=kind==Kind::Amethyst;
    auto point=[&](V root,V tip,float r,float angle){Crystal(g,root,tip,r,angle,violet,detailed);};
    if(!violet){
        Rock(g,{0,-48,0},{54,25,43},.23f,slate,agate,detailed,Matte,true);
        point({-4,-46,3},{10,76,12},23,.32f);
        point({-19,-46,-4},{-54,34,-16},17,.15f);
        point({17,-47,-7},{50,13,-26},15,.8f);
        if(detailed){
            point({0,-43,-20},{-4,19,-38},12,.7f);
            point({-15,-44,16},{-31,5,35},12,.16f);
            point({24,-43,14},{39,-2,34},10,.48f);
            point({-27,-49,-15},{-39,-10,-29},8,.2f);
        }
    }else{
        Rock(g,{0,-24,0},{72,29,54},.39f,slate,agate,detailed,Matte,true);
        point({-38,-24,1},{-63,28,3},18,.2f);
        point({-13,-26,10},{-24,52,26},21,.72f);
        point({18,-21,7},{32,43,25},20,.4f);
        point({39,-26,0},{68,18,-9},16,.5f);
        point({7,-25,-14},{10,28,-36},20,.14f);
        if(detailed){
            point({-26,-26,-17},{-37,19,-35},15,.43f);
            point({-8,-24,-7},{-11,33,-13},12,.65f);
            point({29,-26,-18},{43,11,-32},13,.21f);
            point({-28,-26,20},{-45,14,38},14,.36f);
            point({8,-23,26},{9,17,45},15,.62f);
            point({-9,-24,-31},{-16,7,-49},10,.64f);
        }
    }
}

} // namespace collectibles

inline void AppendCollectible(std::vector<AstronautMesh::Vertex>& out,Kind kind,bool detailed){
    Geometry g{out};
    switch(kind){
    case Kind::Crew:case Kind::Science:case Kind::Command:
        collectibles::Card(g,kind,detailed);
        break;
    case Kind::Quartz:case Kind::Copper:case Kind::Amethyst:
        collectibles::Mineral(g,kind,detailed);
        break;
    default:break;
    }
}

} // namespace PickupMesh
