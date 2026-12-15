#pragma once
#include "VehicleBuilder.h"
#include <array>
#include <string_view>

// Fixed jamb module, with +Z facing the user. The luminous controls float
// above the glass. Text is geometry so it works in both rendering backends.
namespace HatchDisplay {
enum class State {Open,Close,Locked,Cycling,Enter,Exit,Cargo,Dock,Count};
inline State Action(float travel,bool access,bool inside,bool request=false){
    if(!access && !(inside && travel<1.f))return State::Locked;
    if(travel>0.f && travel<1.f)return State::Cycling;
    if(inside && access && request)return State::Dock;
    return travel>=1.f?State::Close:State::Open;
}

inline void Append(Fleet::Builder& b,State state){
    using namespace Fleet;
    using P=glm::vec2;
    const bool locked=state==State::Locked,wait=state==State::Cycling;
    const bool inward=state==State::Close || state==State::Enter;
    const V rubber(.008f,.013f,.021f),alloy(.23f,.29f,.34f),ceramic(.61f,.66f,.68f);
    const V tint=locked?V(.97f,.236f,.027f):(wait || state==State::Dock)?V(1,.56f,.085f):
                 inward?V(.095f,.46f,1):V(.024f,.73f,.91f);
    const V white(.73f,.94f,1),ink(.006f,.019f,.036f);
    const auto p=[](P v,float z){return V(v,z)*.001f;};
    auto rect=[&](float x,float y,float w,float h,float z,V col,int mat=Light){
        const P a(x-w*.5f,y-h*.5f),d(x+w*.5f,y+h*.5f);
        b.quad(p(a,z),p({d.x,a.y},z),p(d,z),p({a.x,d.y},z),col,mat);
    };
    auto line=[&](P a,P c,float w,float z,V col){
        const P v=glm::normalize(P(a.y-c.y,c.x-a.x))*(.5f*w);
        b.quad(p(a-v,z),p(c-v,z),p(c+v,z),p(a+v,z),col,Light);
    };
    if(b.detail){
        b.box({0,0,-.032f},{.155f,.215f,.023f},rubber,Rubber,.013f);
        b.box({0,0,-.014f},{.151f,.21f,.017f},alloy,Metal,.012f);
        b.box({0,0,-.004f},{.144f,.203f,.012f},ceramic,Paint,.006f);
        b.box({0,0,.004f},{.13f,.184f,.006f},ink,Metal,.005f);
        for(float side:{-1.f,1.f}){
            for(float y:{-.192f,.192f}){
                const V base(.130f*side,y,.007f);
                b.tube(base,base+V(0,0,.003f),.005f,rubber,Matte,10);
                b.tube(base+V(0,0,.003f),base+V(0,0,.004f),.0033f,alloy,Metal,8);
            }
            rect(141*side,0,5,119,9,tint);
        }
    }else b.box({0,0,-.023f},{.154f,.214f,.032f},alloy,Metal);
    rect(0,0,250,360,11,ink,Paint);
    rect(0,3,232,238,12,ink+tint*.095f,Light);
    // Stepped corners and a fine grid at the projection plane.
    for(float side:{-1.f,1.f}){
        rect(116*side,3,2,213,13,tint);
        for(float row:{-1.f,1.f}){
            rect(88*side,3+119*row,34,3,13,tint);
            line({116*side,3+106*row},{104*side,3+119*row},3,13,tint);
        }
    }
    if(b.detail){
        for(int j=-5;j<=5;++j)rect(0,j*19.f+3,216,.9f,13,ink+tint*.14f);
        for(int i=0;i<12;++i)rect(-96.f+i*17.5f,-148,12,7,14,i<3 || wait?tint:tint*.25f);
        rect(-94,149,19,5,15,tint);
        rect(94,149,19,5,15,tint);
    }
    // The pictogram and label share the same state, including on dim LODs.
    if(locked){
        rect(0,28,68,43,16,tint);
        for(int i=0;i<10;++i){
            auto arc=[](int j){return P(22.f*std::cos(j*.3141593f),49.f+24.f*std::sin(j*.3141593f));};
            line(arc(i),arc(i+1),7.f,16,tint);
        }
        rect(0,29,8,19,17,ink,Matte);
    }else if(state==State::Dock){
        // Two opposed docking collars and a dashed alignment axis.
        for(float side:{-1.f,1.f}){
            rect(side*38,41,10,74,16,tint);
            for(float edge:{-1.f,1.f})rect(side*61,41+edge*21,36,6,16,tint);
            rect(side*21,41,12,5,16,white);
        }
        rect(0,41,8,5,16,white);
    }else if(wait || state==State::Cargo){
        for(int j=-1;j<=1;++j)rect(j*32.f,39,17,j?36.f:57.f,16,tint);
    }else{
        for(float s:{-1.f,1.f}){
            const float a=s*(inward?48.f:20.f),c=s*(inward?20.f:48.f);
            for(float d:{-1.f,1.f})line({a,41+d*27},{c,41},8,16,tint);
            rect(s*69,41,4,68,16,tint*.58f);
        }
    }
    // A compact dot-matrix alphabet. Merge adjacent cells into single quads.
    auto glyph=[](char c)->std::array<int,7>{
        switch(c){
        case 'A':return {14,17,17,31,17,17,17};
        case 'C':return {15,16,16,16,16,16,15};
        case 'D':return {30,17,17,17,17,17,30};
        case 'E':return {31,16,16,30,16,16,31};
        case 'G':return {15,16,16,23,17,17,15};
        case 'H':return {17,17,17,31,17,17,17};
        case 'I':return {31,4,4,4,4,4,31};
        case 'K':return {17,18,20,24,20,18,17};
        case 'L':return {16,16,16,16,16,16,31};
        case 'N':return {17,25,25,21,19,19,17};
        case 'O':return {14,17,17,17,17,17,14};
        case 'P':return {30,17,17,30,16,16,16};
        case 'Q':return {14,17,17,17,21,18,13};
        case 'R':return {30,17,17,30,20,18,17};
        case 'S':return {15,16,16,14,1,1,30};
        case 'T':return {31,4,4,4,4,4,4};
        case 'U':return {17,17,17,17,17,17,14};
        case 'W':return {17,17,17,21,21,21,10};
        case 'X':return {17,17,10,4,10,17,17};
        default:return {};
        }
    };
    auto label=[&](std::string_view text,float y,float pitch,V color){
        float x=-.5f*(6.f*text.size()-1)*pitch;
        for(char c:text){
            const auto rows=glyph(c);
            for(int r=0;r<7;++r)for(int j=0;j<5;){
                const int first=j++;
                if(!(rows[r]&(16>>first)))continue;
                while(j<5 && (rows[r]&(16>>j)))++j;
                rect(x+(first+j)*pitch*.5f,y+(3-r)*pitch,(j-first)*pitch,pitch,18,color);
            }
            x+=6*pitch;
        }
    };
    constexpr std::string_view labels[]={"OPEN","CLOSE","LOCKED","WAIT","ENTER","EXIT","CARGO","REQUEST"};
    static_assert(std::size(labels)==int(State::Count));
    const auto text=labels[int(state)];
    label(text,-51,glm::min(8.2f,202.f/(6*text.size()-1)),white);
    if(b.detail)label(state==State::Dock?"DOCK":state==State::Cargo?"PILOT":"HATCH",149,3.6f,tint);
}
}
