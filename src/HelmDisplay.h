#pragma once
#include "AstronautMesh.h"
#include "CasinoArt.h"
#include "HelmTelemetry.h"
#include "CruiseLowerLayout.h"
#include "PilotSeat.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace HelmDisplay {
using P=glm::vec2;
using V=glm::vec3;
inline constexpr V ice(.30f,.80f,1),cyan(.085f,.63f,.90f),amber(1,.36f,.037f),
                   teal(.02f,.20f,.29f),ink(.001f,.008f,.018f);

// Face coordinates in millimetres, right and up as seen by the pilot.
// A panel's basis is constant even when the hull and camera both move.
struct Face {
    std::vector<AstronautMesh::Vertex>& out;
    int panel;
    V normal=glm::normalize(V(-.16f*panel,.44f,-1));

    void vertex(P p,float depth,V color){
        const auto pos=PilotSeat::Screen(panel,P(-p.x,p.y)*.001f,depth*.001f);
        out.push_back({pos,normal,color,0,float(AstronautMesh::Lamp)});
    }
    void quad(P a,P b,P c,P d,V color,float z=6){
        vertex(a,z,color);vertex(b,z,color);vertex(c,z,color);
        vertex(a,z,color);vertex(c,z,color);vertex(d,z,color);
    }
    void rect(P p,float w,float h,V color,float z=6){
        const P x(w*.5f,0),y(0,h*.5f);
        quad(p-x-y,p+x-y,p+x+y,p-x+y,color,z);
    }
    void line(P a,P b,float w,V color,float z=6){
        const P n=glm::normalize(P(a.y-b.y,b.x-a.x))*(.5f*w);
        quad(a-n,b-n,b+n,a+n,color,z);
    }
    void chevron(P tip,float width,float rise,float stroke,V color,float z=6){
        const P h(0,.5f*stroke),a=tip-P(width*.5f,rise),b=tip+P(width*.5f,-rise);
        quad(a-h,tip-h,tip+h,a+h,color,z);
        quad(tip-h,b-h,b+h,tip+h,color,z);
    }

    // Reuse the ship's engraved stroke alphabet. Numerals use uniform
    // segment cells so changing digits never shifts a neighbour.
    void label(P p,std::string_view text,float h,V color){
        const float step=.91f*h;
        p.x-=.5f*step*(float(text.size())-1);
        for(char c:text){
            const char* path=c=='/'?"006a":Fleet::Casino::Glyph(c);
            bool down=false;
            P prev{};
            while(*path){
                if(*path==' '){down=false;++path;continue;}
                const P q=p+P(float(path[0]-'3'),float(path[1]=='a'?5:path[1]-'5'))*(.1f*h);
                if(down){
                    const P cap=glm::normalize(q-prev)*(.045f*h);
                    line(prev-cap,q+cap,.16f*h,color,8);
                }
                down=true;prev=q;path+=2;
            }
            p.x+=step;
        }
    }
    void number(P p,int value,float h,V color,int minDigits=1,bool plus=false){
        constexpr unsigned masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        int n=std::abs(value),digits=1;
        for(int i=n;i>=10;i/=10)++digits;
        digits=std::max(digits,minDigits);
        const bool sign=value<0 || (plus && value>0);
        p.x+=.39f*h*(digits-1+int(sign));
        for(int k=0;k<digits;++k,p.x-=.78f*h,n/=10){
            const unsigned bits=masks[n%10];
            auto bar=[&](int bit,float x,float y,bool vertical){
                if(bits&(1u<<bit))rect(p+h*P(x,y),h*(vertical?.145f:.49f),
                                      h*(vertical?.39f:.14f),color,8);
            };
            bar(0,0,.438f,false);bar(1,.237f,.219f,true);bar(2,.237f,-.219f,true);
            bar(3,0,-.438f,false);bar(4,-.237f,-.219f,true);bar(5,-.237f,.219f,true);
            bar(6,0,0,false);
        }
        if(sign)label(p,value<0?"-":"+",h*.76f,color);
    }
    void measurement(float x,std::string_view title,float value,bool valid,bool rate,bool signedRate=false){
        label({x,70},title,21,cyan);
        for(float side:{-1.f,1.f})
            rect({x,side*40},86,2.6f,teal);
        // Switch units before rounding would introduce a fifth digit.
        // Very distant reference bodies and bad samples must never reach
        // an out-of-range float-to-int conversion.
        constexpr const char* distance[]={"M","KM","MM","GM","TM"};
        constexpr const char* velocity[]={"M/S","KM/S","MM/S","GM/S","TM/S"};
        int scale=0;
        valid=valid && std::isfinite(value);
        while(valid && std::abs(value)>=9999.5f && scale<4){value*=.001f;++scale;}
        if(!valid)label({x,0},"---",25,amber);
        else if(std::abs(value)>=9999.5f)label({x,0},"OVR",23,amber);
        else{
            const int rounded=int(std::round(value));
            const bool five=std::abs(rounded)>=1000 && (rounded<0 || signedRate);
            number({x,0},rounded,five?25.f:30.f,ice,1,signedRate);
        }
        label({x,-69},rate?velocity[scale]:distance[scale],19,cyan);
    }

    // A rotated rectangle intersected with the attitude window has at
    // most eight corners. Clip in face space before projecting to the hull.
    struct Polygon {
        std::array<P,8> points;
        int count=4;
        void clip(P axis,float limit){
            if(!count)return;
            std::array<P,8> result;
            int n=0;
            P a=points[count-1];
            float da=glm::dot(axis,a)-limit;
            for(int i=0;i<count;++i){
                const P b=points[i];
                const float db=glm::dot(axis,b)-limit;
                if((da<0 && db>0) || (da>0 && db<0))
                    result[n++]=a+(b-a)*(da/(da-db));
                if(db>=0)result[n++]=b;
                a=b;da=db;
            }
            count=n;
            std::copy_n(result.begin(),n,points.begin());
        }
    };
    void fill(const Polygon& shape,V tint,float depth){
        for(int i=2;i<shape.count;++i){
            // At an exact corner crossing the two intersections coincide.
            const P a=shape.points[i-1]-shape.points[0],b=shape.points[i]-shape.points[0];
            if(a.x*b.y-a.y*b.x<.001f)continue;
            vertex(shape.points[0],depth,tint);
            vertex(shape.points[i-1],depth,tint);
            vertex(shape.points[i],depth,tint);
        }
    }
    void attitude(const HelmTelemetry::State& data){
        measurement(-184,"SPD",data.speed,data.valid,true);
        measurement(184,"ALT",data.altitude,data.valid,false);
        const float norm=glm::length(data.up);
        if(!data.valid || !std::isfinite(data.pitch) || !std::isfinite(norm) || norm<.001f){
            label({0,0},"NO REF",30,amber);
            return;
        }
        const P up=data.up/norm,right(up.y,-up.x);
        const float pitch=glm::clamp(data.pitch,-90.f,90.f);
        constexpr float w=126,h=103,scale=2.8f;
        for(float sign:{-1.f,1.f}){
            Polygon half{{P(-w,-h),P(w,-h),P(w,h),P(-w,h)}};
            half.clip(sign*up,-sign*pitch*scale);
            fill(half,sign>0?V(.007,.079,.144):V(.035,.023,.021),3.5f);
        }
        auto stripe=[&](P centre,float halfWidth,float halfHeight,V tint){
            const P x=right*halfWidth,y=up*halfHeight;
            Polygon strip{{centre-x-y,centre+x-y,centre+x+y,centre-x+y}};
            strip.clip({1,0},-w);strip.clip({-1,0},-w);
            strip.clip({0,1},-h);strip.clip({0,-1},-h);
            fill(strip,tint,6);
        };
        for(int angle=-90;angle<=90;angle+=10){
            const float offset=(angle-pitch)*scale;
            if(std::abs(offset)>166)continue;
            const P centre=up*offset;
            if(!angle)stripe(centre,166,2,ice);
            else for(float sign:{-1.f,1.f}){
                const float width=angle%20?12.f:22.f;
                stripe(centre+sign*right*(15+width),width,1.6f,ice);
            }
        }
        // The aircraft index stays fixed as the whole ladder rolls.
        for(int pass=0;pass<2;++pass){
            const V color=pass?amber:ink;
            const float stroke=pass?6.f:10.f,z=pass?11.f:8.5f;
            rect({0,0},stroke+2,stroke+2,color,z);
            for(float sign:{-1.f,1.f}){
                line({sign*12,-12},{sign*34,9},stroke,color,z);
                line({sign*33,9},{sign*96,9},stroke,color,z);
            }
        }
    }

    void navigation(const HelmTelemetry::State& data){
        const bool heading=data.valid && data.heading>=0 && data.heading<=360;
        label({-173,70},"HDG",21,cyan);
        for(float sign:{-1.f,1.f})rect({-173,sign*40},86,2.6f,teal);
        if(heading)number({-173,0},int(std::round(data.heading))%360,35,ice,3);
        else label({-173,0},"---",25,amber);
        measurement(173,"V/S",data.climb,data.valid,true,true);
        // Fixed lubber mark. Bearings turn counter to the ship, so east
        // reaches twelve o'clock when the hull points east.
        const float angle=heading?data.heading:0.f;
        auto radial=[&](int tick){
            const float a=glm::radians(10.f*(tick%36)-angle);
            return P(std::sin(a),std::cos(a));
        };
        P a=radial(0);
        for(int i=0;i<36;++i){
            const P b=radial(i+1);
            quad(a*90.f,b*90.f,b*94.f,a*94.f,teal,4);
            if(heading){
                line(a*(i%3?81.f:73.f),a*89.f,i%3?3.f:4.5f,i==0?amber:ice);
                if(i%9==0)label(a*56.f,std::string_view("NESW"+i/9,1),18,i==0?amber:ice);
            }
            a=b;
        }
        if(heading){
            chevron({0,90},24,-11,5,amber,8);
            chevron({0,26},38,40,8,ice);
            chevron({0,-5},38,11,5,ice);
            label({-173,-69},"DEG",19,cyan);
        }else label({0,0},"---",29,amber);
    }

    void propulsion(const HelmTelemetry::State& data){
        rect({0,0},3,186,teal);
        for(bool main:{true,false}){
            const float x=main?-120.f:120.f;
            const V color=main?amber:cyan;
            const float input=main?data.main:data.lift;
            const float thrust=std::isfinite(input)?glm::clamp(input,0.f,1.f):0;
            label({x,78},main?"MAIN":"LIFT",27,ice);
            for(float side:{-1.f,1.f}){
                rect({x+side*81,78},36,4,color);
                for(int k=-2;k<=2;++k)
                    rect({x+side*95,16.f*k+11},k?10.f:17.f,3,teal);
            }
            rect({x,-87},192,14,color*.17f,4);
            if(thrust>.0001f)rect({x-96+96*thrust,-87},192*thrust,10,color,7);
            number({x-12,-49},int(std::round(thrust*100)),31,ice);
            line({x+34,-62},{x+51,-36},4,color);
            for(float s:{-1.f,1.f})rect({x+43+s*8,-49-s*9},6,6,color);
            if(main){
                for(float side:{-1.f,1.f}){
                    const float bell=x+side*35;
                    rect({bell,45},34,6,amber);
                    for(float edge:{-1.f,1.f}){
                        line({bell+12*edge,42},{bell+24*edge,17},5,ice);
                        rect({bell+13*edge,1},5,19,color*(.15f+.85f*thrust));
                    }
                    rect({bell,15},54,5,ice);
                    const float plume=10+22*thrust;
                    rect({bell,10-plume*.5f},8,plume,color*(.15f+.85f*thrust));
                }
            }else{
                for(int k=0;k<3;++k){
                    const float fill=glm::clamp(thrust*3-k,0.f,1.f);
                    chevron({x,2.f+22*k},94,16,7,color*(.16f+.84f*fill));
                }
                rect({x,-22},109,4,ice);
            }
        }
    }
};

inline void Append(std::vector<AstronautMesh::Vertex>& out,const HelmTelemetry::State& data){
    Face{out,1}.propulsion(data);
    Face{out,0}.attitude(data);
    Face{out,-1}.navigation(data);
}

// Emit in hull metres only when the listener is in range of the panel.
inline void PassengerDeck(std::vector<AstronautMesh::Vertex>& out,const HelmTelemetry::State& data,V eye){
    Fleet::Builder b{out,false};
    const V up(0,1,0);
    for(V center:{V(4.70f,9.73f,18.973f),CruiseLower::displayCenter}){
        if(glm::distance(eye,center)>=12.f)continue;
        const V right(1,0,0);
        auto line=[&](const char* text,float y,V tint){
            Fleet::Casino::Lettering(b,text,center+y*up,right,up,.091f,tint,Fleet::Light);
        };
        line(data.ftl?"FTL IN TRANSIT":data.powered?"FTL ONLINE":"FTL STANDBY",.262f,ice);
        line(data.sealed?"HANGAR SEALED":"CHECK HATCHES",.073f,data.sealed?cyan:amber);
        const auto fuel=std::to_string(int(glm::clamp(data.fuelKg,0.f,999999.f)))+" KG";
        line(fuel.c_str(),-.11f,ice);
        const float level=glm::clamp(data.fuelKg/16000.f,0.f,1.f);
        for(int i=0;i<18;++i)
            b.box(center+V((i-8.5f)*.073f,-.27f,0),{.027f,.035f,.003f},i<level*18?cyan:teal,Fleet::Light);
    }
    if(glm::distance(eye,V(0,9.7f,100.3f))>=18.f)return;
    const V panel(3.92f,9.68f,100.30f),right(0,0,-1);
    b.box(panel,{.015f,.314f,.84f},ink,Fleet::Polished);
    b.box(panel-V(.012f,.30f,0),{.019f,.17f,.032f},teal,Fleet::Metal);
    const auto& mix=data.music;
    const char* titles[]={"SELECT A TRACK","SOLAR TIDE","RED SHIFT","NIGHT FERRY","BLUE ORBIT"};
    for(int i=1;i<=4;++i){
        const auto title=std::to_string(i)+" "+titles[i];
        Fleet::Casino::Lettering(b,title.c_str(),panel+V(.021f,.30f-i*.12f,.436f),right,up,
            .065f,i==mix.Track()?amber:ice,Fleet::Light);
    }
    Fleet::Casino::Lettering(b,"QUEUE",panel+V(.021f,.18f,-.385f),right,up,.077f,cyan,Fleet::Light);
    for(int i=0;i<8;++i){
        const int id=(mix.queue>>(4*i))&15u;
        const char digit[]={id?char('0'+id):'-',0};
        Fleet::Casino::Lettering(b,digit,panel+V(.021f,.028f-(i/4)*.127f,-.163f-(i%4)*.148f),
                                  right,up,.082f,i==0?amber:ice,Fleet::Light);
    }
    if(!mix.Track())return;
    const float pulse=std::exp(-5.f*glm::fract(mix.elapsed*Disco::Bpm(mix.Track())/60.f));
    for(float x:{-2.24f,2.24f})for(float z:{99.18f,101.42f})
        b.ring({x,10.97f,z},up,.21f+.09f*pulse,.019f,(x>0?ice:V(1,.14,.46))*(.44f+pulse),Fleet::Light);
}
}
