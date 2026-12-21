#pragma once
#include "CruiseGunneryLayout.h"
#include "CombatDeck.h"
#include "CasinoArt.h"
#include "HelmTelemetry.h"
#include <cstdio>

namespace CruiseGunnery {
using V=glm::vec3;
using Fleet::Builder;
using Fleet::Light;
using Fleet::Metal;
using Fleet::Paint;
using Fleet::Polished;
using Fleet::Casino::Lettering;
inline constexpr V up(0,1,0),right(-1,0,0),forward(0,0,1);
inline constexpr V graphite(.038f,.056f,.082f),steel(.39f,.49f,.59f),brass(.72f,.49f,.265f);
inline constexpr V blue(.028f,.29f,.72f),ice(.21f,.88f,1.28f),amber(1.14f,.43f,.085f);
inline constexpr V chart(0,floor,chartZ),globe(0,floor+1.83f,chartZ);
inline constexpr V Screen(int i){return Seat(i)+V(0,.61f,.84f);}
inline constexpr V Desk(int i){return {Side(i)*6.98f,floor+1.36f,chartZ};}

// Thin luminous bands keep a sight line through the projected globe.
inline void Orbit(Builder& b,V origin,V axis,float r,float width,V tint){
    const auto basis=Builder::axes(axis);
    V a=origin+r*basis[0],edge=width*basis[2];
    for(int k=1;k<=48;++k){
        const V c=origin+r*(basis*Builder::circle(k,48));
        b.quad(a-edge,c-edge,c+edge,a+edge,tint,Light);
        a=c;
    }
}

inline void Projector(Builder& b,V shell){
    const int n=b.detail?72:24;
    // Continuous, shallow steps on both approaches. The collision surface
    // uses precisely these three radii, including the circular side aisles.
    for(int k=0;k<3;++k){
        const float y=(k+1)*step,r=Radius(k);
        b.tube(chart+(y-step)*up,chart+(y-.025f)*up,r,graphite,Polished,n);
        b.cone(chart+(y-.025f)*up,chart+y*up,r,r-.02f,k==2?steel:shell,Metal,n);
        if(b.detail){
            for(int j=0;j<n;++j){
                const auto point=[&](int m,float d){
                    const V v=Builder::circle(m,n);
                    return chart+V(v.x*d,y+.002f,v.y*d);
                };
                const bool approach=std::abs(Builder::circle(j,n).x)<.44f;
                b.quad(point(j,r-.085f),point(j+1,r-.085f),point(j+1,r-.055f),point(j,r-.055f),
                       approach?ice:brass,approach?Light:Metal);
            }
        }
    }
    auto stack=[&](float a,float c,float ra,float rb,V tint,int mat){
        b.cone(chart+a*up,chart+c*up,ra,rb,tint,mat,n/2);
    };
    stack(3*step,.53f,.98f,.85f,graphite,Polished);
    stack(.53f,.76f,.85f,.68f,shell,Paint);
    stack(.76f,.80f,.68f,.84f,ice,Light);
    stack(.80f,.95f,.84f,1.f,brass,Metal);
    stack(.95f,1.01f,1.f,.98f,graphite,Polished);
    stack(1.01f,1.035f,.65f,.61f,blue,Light);
    stack(3.10f,3.29f,1.22f,1.54f,shell,Metal);
    stack(3.02f,3.10f,.89f,1.18f,graphite,Polished);
    stack(2.97f,3.02f,.49f,.63f,steel,Metal);
    stack(2.958f,2.97f,.35f,.35f,ice,Light);
    if(!b.detail)return;
    for(float r:{.55f,.87f,1.34f,1.96f}){
        const float y=r>1.3f?3.25f:r>.8f?3.016f:2.994f;
        b.ring(chart+y*up,up,r,.021f,r>1.9f?brass:ice,r>1.9f?Metal:Light);
    }
    for(int k=0;k<72;++k){
        const V d=Builder::circle(k,72),r(d.x,0,d.y),t=.009f*glm::cross(up,r);
        const V a=chart+1.013f*up+.925f*r,c=a-(k%6?.048f:.15f)*r;
        b.quad(a-t,c-t,c+t,a+t,k%6?blue:ice,Light);
    }
}

inline void Mount(Builder& b,int i,V shell){
    // Azimuth-independent pulse lens on a faired pedestal. Camera, muzzle
    // and the opposite gun's interlock all use this same centre.
    const V g=Gun(i);
    b.cone(g-1.13f*up,g-.61f*up,.54f,.37f,shell,Metal,b.detail?24:8);
    if(!b.detail){
        b.cone(g-.61f*up,g-.17f*up,.36f,.22f,steel,Metal,8);
        b.oval(g,V(CombatDeck::lensRadius),blue,Polished);
        return;
    }
    b.tube(g-.61f*up,g-.48f*up,.36f,graphite,Polished,24);
    b.cone(g-.48f*up,g-.238f*up,.32f,.244f,steel,Metal,24);
    b.oval(g,V(CombatDeck::lensRadius),V(.11f,.31f,.49f),Polished);
    b.ring(g-.102f*up,up,.247f,.013f,ice,Light);
}

inline void BatteryStation(Builder& b,int i,V shell){
    const V base=Seat(i)-.60f*up;
    b.cone(base,base+.085f*up,.415f,.36f,steel,Metal,20);
    b.tube(base+.085f*up,base+.32f*up,.17f,graphite,Polished);
    b.box(base+V(0,.37f,0),{.40f,.083f,.375f},shell,Paint,.056f);
    b.box(base+V(0,.494f,.017f),{.36f,.065f,.35f},graphite,Fleet::Leather,.047f);
    b.box(base+V(0,.965f,-.354f),{.393f,.574f,.074f},graphite,Polished,.061f);
    b.box(base+V(0,1.35f,-.269f),{.257f,.155f,.064f},graphite,Fleet::Leather,.052f);
    for(float s:{-1.f,1.f}){
        b.box(base+V(s*.403f,.57f,-.025f),{.063f,.195f,.255f},steel,Metal,.04f);
        b.box(base+V(s*.404f,.779f,.025f),{.082f,.045f,.325f},graphite,Fleet::Leather,.035f);
        b.beam(base+V(s*.33f,.45f,-.36f),base+V(s*.28f,1.43f,-.36f),.041f,.062f,shell,Metal,.03f);
        if(b.detail)b.box(base+V(s*.295f,1.04f,-.429f),{.012f,.278f,.004f},ice,Light);
    }
    if(b.detail){
        for(int j=0;j<3;++j)
            b.box(base+V(0,.667f+j*.183f,-.262f),{.326f,.088f,.059f},graphite,Fleet::Leather,.041f);
        Lettering(b,i?"STBD":"PORT",base+V(0,1.27f,-.431f),right,up,.078f,ice,Light);
    }
    const V panel=Screen(i);
    b.box(base+V(0,.845f,1.12f),{1.06f,.075f,.40f},shell,Paint,.059f);
    b.box(panel+V(0,0,.075f),{.934f,.335f,.074f},graphite,Polished,.057f);
    for(float s:{-1.f,1.f}){
        const V foot=base+V(s*.79f,0,1.18f);
        b.beam(foot+.10f*forward,foot+.79f*up-.085f*forward,.115f,.20f,steel,Metal,.056f);
        b.box(foot+.05f*up,{.222f,.05f,.30f},graphite,Polished,.038f);
        if(!b.detail)continue;
        const V grip=base+V(.41f*s,.835f,.28f);
        b.tube(grip-.02f*up,grip+.112f*up,.034f,graphite,Fleet::Rubber);
        b.oval(grip+.12f*up,{.044f,.057f,.042f},steel,Metal);
        b.tube(grip+.172f*up,grip+.182f*up,.021f,amber,Light,8);
    }
}

inline void Build(Builder& b,bool night){
    const V shell=night?V(.39f,.43f,.53f):V(.88f,.81f,.67f);
    for(int i=0;i<2;++i)Mount(b,i,shell);
    if(!b.detail)return;
    Projector(b,shell);
    for(int i=0;i<2;++i){
        BatteryStation(b,i,shell);
        const float s=Side(i);
        // Inward-facing consoles leave the dais and the aft lift clear.
        const V desk(s*7.25f,floor,chartZ);
        b.box(desk+.45f*up,{.425f,.45f,2.11f},graphite,Polished,.122f);
        b.box(desk+.927f*up,{.51f,.082f,2.31f},shell,Paint,.071f);
        b.box(Desk(i)+V(s*.079f,0,0),{.078f,.40f,1.99f},graphite,Polished,.054f);
        b.box(desk+V(-s*.427f,.693f,0),{.006f,.012f,1.86f},ice,Light);
        // Aft power cabinets carry the pulse bank feeder and cooling fins.
        const V rack(s*6.5f,floor,-8.8f);
        b.box(rack+1.095f*up,{1.74f,1.095f,.58f},shell,Paint,.16f);
        b.box(rack+V(0,1.098f,.544f),{1.52f,.936f,.034f},graphite,Polished,.025f);
        if(!b.detail)continue;
        Lettering(b,i?"STARBOARD   02":"PORT   01",rack+V(0,1.856f,.582f),-right,up,.119f,brass,Metal);
        for(int k=-3;k<=3;++k){
            const V fin=rack+V(k*.395f,1.008f,.578f);
            b.box(fin,{.155f,.664f,.024f},steel,Metal,.019f);
            b.box(fin+V(0,.117f,.026f),{.062f,.445f,.006f},graphite,Polished);
            b.box(fin+V(0,-.501f,.026f),{.084f,.013f,.006f},brass,Metal);
        }
    }
}

inline void Readouts(Builder& b,const HelmTelemetry::State& state){
    if(!state.powered)return;
    if(state.valid){
        // Project the local horizon using the ship-relative planet normal.
        const float pitch=glm::radians(state.pitch);
        const V normal=std::cos(pitch)*(state.up.x*right+state.up.y*up)+std::sin(pitch)*forward;
        const auto frame=Builder::axes(normal);
        for(int j=-3;j<=3;++j){
            const float a=.36f*j;
            Orbit(b,globe+.68f*std::sin(a)*normal,normal,.68f*std::cos(a),j?.003f:.008f,j?blue:ice);
        }
        for(int j=0;j<8;++j)Orbit(b,globe,frame*Builder::circle(j,16),.674f,.003f,blue);
        b.oval(globe+.68f*forward,V(.032f),amber,Light);
        if(state.heading>=0){
            const float h=glm::radians(state.heading);
            const V east=glm::normalize(glm::cross(forward,normal));
            const V north=std::cos(h)*glm::cross(normal,east)-std::sin(h)*east;
            b.oval(globe+.681f*north,V(.043f),ice,Light);
        }
    }
    for(int i=0;i<2;++i){
        const V p=Screen(i),d=Desk(i),across=Side(i)*forward;
        const auto number=[&](V pos,V axis,const char* format,float value,float size){
            char line[32];
            std::snprintf(line,sizeof(line),format,double(value));
            Lettering(b,line,pos,axis,up,size,ice,Light);
        };
        Lettering(b,i?"STARBOARD":"PORT",p+.228f*up,right,up,.076f,ice,Light);
        Lettering(b,"V  OPTIC    J  FIRE",p-.22f*up,right,up,.05f,steel,Light);
        const V scope=p-.577f*right;
        for(int j=0;j<CombatDeck::sectors;++j){
            const auto start=CombatDeck::Direction(j),end=CombatDeck::Direction(j+1);
            const V a=right*start.x+up*start.y,c=right*end.x+up*end.y;
            const bool clear=CombatDeck::LevelClear(j,Multiplayer::MeridianHull,firstSeat+i);
            const float r=clear?.211f:.176f;
            b.quad(scope+a*r,scope+.221f*a,scope+.221f*c,scope+c*r,clear?ice:amber,Light);
        }
        Lettering(b,"BOW",scope+.13f*up,right,up,.036f,ice,Light);
        Lettering(b,i?"PROPULSION":"NAVIGATION",d+.237f*up,across,up,.106f,ice,Light);
        if(state.valid){
            number(p+.067f*up,right,"%.0f MPS",state.speed,.072f);
            if(state.heading>=0)number(p-.074f*up,right,"HDG %03.0f",state.heading,.062f);
            else Lettering(b,"HDG ---",p-.074f*up,right,up,.062f,amber,Light);
        }else Lettering(b,"NO FIX",p,right,up,.073f,amber,Light);
        if(!i){
            if(!state.valid){Lettering(b,"NO FIX",d,across,up,.1f,amber,Light);continue;}
            number(d-.88f*across,across,"ALT %.0f M",state.altitude,.093f);
            number(d+.88f*across,across,"CLIMB %+.0f MPS",state.climb,.093f);
            number(d-.228f*up,across,"PITCH %+.0f DEG",state.pitch,.081f);
        }else{
            number(d-.92f*across,across,"FUEL %.0f KG",state.fuelKg,.095f);
            number(d+.59f*across,across,"MAIN %.0f PCT",100*state.main,.082f);
            number(d+1.46f*across,across,"LIFT %.0f PCT",100*state.lift,.082f);
            Lettering(b,state.ftl?"FTL ACTIVE":state.sealed?"HULL SEALED":"HULL OPEN",d-.228f*up,
                      across,up,.081f,state.sealed?ice:amber,Light);
        }
    }
}
}
