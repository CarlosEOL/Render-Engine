#pragma once
#include "LightFleetParts.h"

namespace NacreCabin {
namespace detail {
using P=glm::vec2;
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
constexpr V pearl(.90f,.89f,.79f),teal(.033f,.197f,.19f),brass(.80f,.54f,.24f),
            ink(.018f,.058f,.064f),warm(1.18f,.87f,.48f),mint(.24f,.83f,.63f);
constexpr float bayZ=(PassengerSeats::Origin(0).z+PassengerSeats::Origin(2).z)*.5f;

// The bed, stems and folded leaves all fit within the 61 mm grab rail
// envelope. Coordinates on each wall run right and up as viewed from inside.
struct Nursery {
    Builder& b;
    float side;
    V at(P p,float depth)const{
        return {side*(ExplorerCabin::liningX-depth),.45f+p.y,bayZ+side*p.x};
    }
    void frame()const{
        auto edge=[](int i,float inset){
            i%=20;
            const float angle=(i/5+(i%5)*.25f)*1.57079633f;
            return P(i<5 || i>=15?.449f:-.449f,i<10?.32f:-.32f)+
                   (.103f-inset)*P(std::cos(angle),std::sin(angle));
        };
        // Rolled pressure liner, pearl surround, seal and internal reveal.
        for(int i=0;i<20;++i){
            auto rim=[&](float a,float x,float c,float y,V tint){
                b.quad(at(edge(i,a),x),at(edge(i+1,a),x),
                       at(edge(i+1,c),y),at(edge(i,c),y),tint,Cabin);
            };
            rim(0,.002f,.009f,.042f,teal);
            rim(.009f,.042f,.026f,.058f,pearl);
            rim(.026f,.058f,.044f,.059f,pearl);
            rim(.044f,.059f,.053f,.059f,brass);
            rim(.053f,.059f,.064f,.054f,ink);
            rim(.064f,.054f,.077f,.006f,teal);
            b.tri(at({},.006f),at(edge(i,.077f),.006f),at(edge(i+1,.077f),.006f),ink,Cabin);
        }
        for(int j=-5;j<=5;++j){
            const float x=.074f*j;
            b.quad(at({x,-.31f},.007f),at({x+.006f,-.31f},.007f),
                   at({x+.006f,.31f},.007f),at({x,.31f},.007f),teal,Cabin);
        }
        for(float s:{-1.f,1.f}){
            const float x=s*.438f;
            b.tube(at({x,-.302f},.025f),at({x,.316f},.025f),.010f,brass,Cabin,8);
            for(float y:{-.26f,.24f})
                b.tube(at({x,y},.025f),at({x,y+.036f},.025f),.016f,pearl,Cabin,8);
            b.tube(at({x,-.301f},.025f),at({s*.38f,-.301f},.025f),.01f,brass,Cabin,8);
            b.box(at({s*.209f,.316f},.036f),{.015f,.012f,.197f},warm,Lamp);
        }
        b.box(at({0,.337f},.031f),{.024f,.011f,.452f},teal,Cabin);
        b.box(at({0,-.315f},.03f),{.025f,.039f,.42f},teal,Cabin,.009f);
        b.box(at({0,-.286f},.052f),{.006f,.006f,.413f},brass,Cabin);
        for(int i=-2;i<=2;++i){
            b.box(at({i*.163f,-.274f},.031f),{.018f,.009f,.067f},ink,Cabin);
            b.box(at({i*.163f,-.317f},.056f),{.002f,.004f,.026f},mint,Lamp);
        }
    }
    // A bent midrib and two differently lit lobes give each blade a small
    // physical fold, including when seen almost edge-on from the hatch.
    void blade(P base,P delta,float width,float depth,V tint)const{
        const P n=width*glm::normalize(P(-delta.y,delta.x));
        const P mid=base+delta*.46f;
        const V a=at(base,depth),p=at(mid+n,depth-.003f),q=at(mid-n,depth-.005f);
        const V tip=at(base+delta,depth+.003f),rib=at(mid+.13f*n,depth+.007f);
        b.tri(a,rib,p,tint);b.tri(p,rib,tip,tint*1.09f);
        b.tri(a,q,rib,tint*.71f);b.tri(rib,q,tip,tint*.87f);
    }
    void flower(P centre,float r,int index)const{
        const V tint=index%2?V(1.12f,.31f,.11f):V(.99f,.68f,.83f);
        for(int k=0;k<7;++k){
            const float a=k*.897598f+index;
            blade(centre,r*P(std::cos(a),std::sin(a)),.249f*r,.043f,tint);
        }
        b.cone(at(centre,.045f),at(centre,.055f),r*.34f,r*.21f,warm,Lamp,7);
    }
    void grow(int i)const{
        const P root(.163f*i,-.27f);
        const V green(.104f,.56f,.23f),lime(.59f,.88f,.24f);
        const bool fern=side<0;
        for(float s:{-1.f,1.f}){
            const float phase=i*2.4f+s,depth=.022f+s*.005f+.002f*i;
            const float height=(fern?.428f:.372f)+.088f*std::cos(phase);
            auto stem=[&](float t){
                return root+P(.056f*s*t+.036f*std::sin(phase+3.1f*t)*t*(1-t),
                              height*t*(1.52f-.52f*t));
            };
            const int steps=fern?8:5;
            for(int j=1;j<=steps;++j){
                const float t=float(j)/steps;
                const P a=stem(float(j-1)/steps),c=stem(t);
                const P offset(.003f-.002f*t,0);
                b.quad(at(a-offset,depth),at(a+offset,depth),at(c+offset,depth),at(c-offset,depth),lime,Cabin);
                const V tint=glm::mix(green,lime,.12f+.33f*t+.09f*s);
                if(fern){
                    for(float sign:{-1.f,1.f}){
                        const float span=.048f*(1.22f-.73f*t);
                        blade(c,{sign*span,.019f+.016f*t},.011f,depth,tint);
                    }
                }else if(j<steps){
                    blade(c,{j%2?.041f:-.041f,.064f},.024f,depth,tint);
                }
            }
            if(!fern){
                const P bud=stem(1.f);
                b.tube(at(bud,depth),at(bud,.045f),.006f,green,Cabin,5);
                flower(bud,.037f+.009f*std::sin(phase),i+int(s>0));
            }
        }
        // Stagger the foreground rosettes along the nutrient trough.
        for(int j=-3;j<=3;++j){
            const float a=.386f*j+.078f*i;
            const float len=.111f+.035f*std::cos(i+2.78f*j);
            blade(root,{.58f*len*std::sin(a),len*std::cos(a)},.013f,
                  .040f+.002f*j,j%2?V(.21f,.74f,.39f):V(.14f,.53f,.42f));
        }
    }
};

inline void trim(Builder& b,float s){
    // Thin brass rebates follow the roof shoulders outside the skylight.
    auto ceiling=[&](float x,float z){return V(s*x,1.709f-.18f*x*x,z);};
    for(int j=0;j<4;++j){
        const float z=-3.42f+1.30f*j;
        for(auto x:{.625f,.728f})
            b.beam(ceiling(x,z),ceiling(x,z+1.16f),.012f,.022f,brass,Cabin);
        b.beam(ceiling(.677f,z),ceiling(.677f,z+1.16f),.046f,.020f,teal,Cabin);
        b.beam(ceiling(.677f,z+.12f)-V(0,.023f,0),ceiling(.677f,z+1.04f)-V(0,.023f,0),
               .012f,.004f,warm,Lamp);
    }
    for(int j=0;j<7;++j){
        const float z=-4.405f+.77f*j;
        auto tread=[&](float x,float dz){return V(s*x,ExplorerCabin::deck+.019f,z+dz);};
        constexpr float strip[]={.622f,.632f,.713f,.723f};
        for(int k=0;k<3;++k){
            const float x=strip[k],end=strip[k+1];
            b.quad(tread(x,-.35f*s),tread(x,.35f*s),tread(end,.35f*s),tread(end,-.35f*s),
                   k==1?teal:brass,Cabin);
        }
    }
}
}

// Remove the two navigation repeaters and their mounting panels before
// fitting the beds. The outer pressure lining stays continuous behind them.
inline void OpenBays(std::vector<AstronautMesh::Vertex>& batch,int first,int& doors,int& ramp){
    for(float side:{-1.f,1.f}){
        const float centre=side*(ExplorerCabin::liningX-.035f);
        const int delta=Wayfarer::CutShaft(batch,first,doors,
            {centre-.033f,.060f,detail::bayZ-.519f},{centre+.033f,.840f,detail::bayZ+.519f});
        doors+=delta;ramp+=delta;
    }
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    for(float side:{-1.f,1.f}){
        const detail::Nursery bed{b,side};
        bed.frame();
        for(int i=-2;i<=2;++i)bed.grow(i);
        detail::trim(b,side);
    }
}
}
