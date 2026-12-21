#pragma once
#include "LightFleetParts.h"

namespace KingfisherCabin {
namespace detail {
using P=glm::vec2;
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
constexpr V pearl(.81f,.90f,.92f),blue(.085f,.24f,.35f),ink(.014f,.043f,.09f),
            coral(.99f,.27f,.095f),ice(.37f,1.03f,1.18f),amber(1.18f,.59f,.23f);
constexpr float bayZ=(PassengerSeats::Origin(0).z+PassengerSeats::Origin(2).z)*.5f;

// Both stations stay inside the handrail envelope. Map horizontal coordinates
// run to the viewer's right on either wall, with depth measured into the cabin.
struct Station {
    Builder& b;
    float side;
    V at(P p,float depth)const{
        return {side*(ExplorerCabin::liningX-depth),.45f+p.y,bayZ+side*p.x};
    }
    void line(P a,P c,float width,V tint,float depth)const{
        const P d=glm::normalize(P(a.y-c.y,c.x-a.x))*(width*.5f);
        b.quad(at(a-d,depth),at(c-d,depth),at(c+d,depth),at(a+d,depth),tint,Lamp);
    }
    void frame()const{
        auto corner=[](int i,float inset){
            i%=20;
            const float angle=(i/5+.25f*(i%5))*1.57079633f;
            return P(i<5 || i>=15?.451f:-.451f,i<10?.318f:-.318f)+
                   (.108f-inset)*P(std::cos(angle),std::sin(angle));
        };
        for(int i=0;i<20;++i){
            auto rim=[&](float a,float x,float c,float y,V color){
                b.quad(at(corner(i,a),x),at(corner(i+1,a),x),
                       at(corner(i+1,c),y),at(corner(i,c),y),color,Cabin);
            };
            rim(0,.002f,.015f,.042f,blue);
            rim(.015f,.042f,.034f,.056f,pearl);
            rim(.034f,.056f,.049f,.056f,i==7 || i==17?coral:pearl);
            rim(.049f,.056f,.062f,.046f,ink);
            rim(.062f,.046f,.073f,.008f,blue);
            b.tri(at({},.008f),at(corner(i,.073f),.008f),at(corner(i+1,.073f),.008f),ink,Cabin);
        }
        for(int i=-5;i<=5;++i){
            const float x=i*.079f;
            line({x,.316f},{x,i%2?.297f:.283f},.005f,i?blue:amber,.014f);
        }
    }
    // A shelf, a steep drop and a southern trench. Each contour shares its
    // edge with the next band so even oblique views show a continuous relief.
    void soundings()const{
        auto p=[&](int i,float r){
            const float a=(i%40)*.157079633f;
            const float s=std::sin(a),c=std::cos(a);
            const float l=r*(.93f+.11f*std::sin(3*a)+.056f*std::cos(5*a));
            return at({-.105f+.318f*l*c+.080f*r,
                       -.066f+.220f*l*s+.059f*l*c+.043f*r},.037f-.020f*r);
        };
        for(int i=0;i<40;++i){
            b.tri(p(i,0),p(i,.125f),p(i+1,.125f),blue,Cabin);
            for(int j=1;j<=7;++j){
                const float r=j*.125f,edge=r+.017f;
                b.quad(p(i,r),p(i,edge),p(i+1,edge),p(i+1,r),j%3==1?ice:V(.11f,.57f,.74f),Lamp);
                b.quad(p(i,edge),p(i,r+.125f),p(i+1,r+.125f),p(i+1,edge),
                       glm::mix(V(.03f,.10f,.26f),V(.06f,.68f,.69f),r*r),Cabin);
            }
        }
        for(int i=0;i<7;++i){
            const float y=.195f-.065f*i;
            line({.362f,y},{.425f,y},.036f,glm::mix(ice,blue,i/6.f),.018f);
        }
        for(int i=-5;i<=5;++i){
            const P step(.051f,.021f),a=P(-.062f,-.028f)+step*float(i);
            line(a,a+.58f*step,.007f,amber,.044f);
        }
        for(float s:{-1.f,1.f}){
            const P a(-.062f,-.028f);
            line(a+P(0,.018f*s),a+P(0,.056f*s),.007f,amber,.045f);
        }
    }
    void sampler()const{
        // Secured sample phials and a horseshoe conductivity scale.
        for(int i=0;i<4;++i){
            const float x=.061f+.107f*i;
            auto vial=[&](float y){return at({x,y},.034f);};
            const float fill=.042f+.037f*((i+2)%4);
            b.tube(vial(-.180f),vial(fill),.022f,glm::mix(V(.04f,.36f,.54f),ice,.24f*i),Cabin,10);
            b.tube(vial(fill),vial(.18f),.022f,blue,Cabin,10);
            for(float s:{-1.f,1.f}){
                b.tube(vial(s*.18f),vial(s*.218f),.026f,s>0?coral:pearl,Cabin,10);
                b.box(at({x,.199f*s},.016f),{.008f,.022f,.039f},blue,Cabin);
            }
            for(int j=-3;j<=3;++j)
                line({x-.041f,.048f*j},{x-.029f,.048f*j},.005f,pearl,.016f);
            line({x-.024f,-.266f},{x+.024f,-.266f},.012f,i==1?amber:ice,.016f);
        }
        const P centre(-.225f,.006f);
        auto dial=[&](int i,float r,float depth){
            const float angle=-.78539816f+i*.14726216f;
            return at(centre+r*P(std::cos(angle),std::sin(angle)),depth);
        };
        for(int i=0;i<32;++i){
            auto arc=[&](float r,float end,float d,float e,V tint,int mat){
                b.quad(dial(i,r,d),dial(i,end,e),dial(i+1,end,e),dial(i+1,r,d),tint,mat);
            };
            arc(.197f,.216f,.042f,.012f,pearl,Cabin);
            arc(.172f,.197f,.042f,.042f,i%4==0?ink:i<8?amber:ice,Lamp);
            arc(.154f,.172f,.014f,.042f,blue,Cabin);
            arc(.084f,.090f,.013f,.013f,blue,Lamp);
        }
        line(centre,centre+P(-.081f,.115f),.009f,amber,.026f);
        b.tube(at(centre,.009f),at(centre,.040f),.021f,coral,Cabin,12);
        for(int j=-1;j<=1;++j){
            const float x=centre.x+.068f*j;
            line({x-.024f,-.195f},{x+.024f,-.195f},.018f,j?blue:ice,.016f);
        }
    }
};

inline void ribs(Builder& b,float s){
    // Rolled light channels follow the pressure liner at the bay joints.
    for(int j=0;j<4;++j){
        const float z=bayZ+(j-1.5f)*1.30f;
        if(s>0){
            b.box({0,1.682f,z},{.293f,.044f,.109f},blue,Cabin,.034f);
            b.box({0,1.636f,z},{.232f,.014f,.053f},pearl,Cabin,.012f);
            b.box({0,1.62f,z},{.193f,.004f,.026f},j==0?amber:ice,Lamp);
        }
        auto cove=[&](float t,float d,float dz){
            const float a=t*1.57079633f;
            const float x=(ExplorerCabin::liningX-.012f-d)*std::cos(a)-.26f*std::sin(a)*(1-t);
            return V(s*x,1.064f+(.536f+ExplorerCabin::vault-d)*std::sin(a),z+dz);
        };
        for(int i=0;i<16;++i){
            const float t=i/16.f,u=(i+1)/16.f;
            auto band=[&](float d,float a,float e,float c,V tint,int mat){
                const V A=cove(t,d,a),B=cove(u,d,a),C=cove(u,e,c),D=cove(t,e,c);
                if(s>0)b.quad(A,D,C,B,tint,mat);else b.quad(A,B,C,D,tint,mat);
            };
            band(0,-.083f,.046f,-.055f,blue,Cabin);
            band(.046f,-.055f,.050f,-.023f,pearl,Cabin);
            const bool lit=i>=3 && i<14;
            band(.050f,-.023f,.050f,.023f,lit?(j==0?amber:ice):ink,lit?Lamp:Cabin);
            band(.050f,.023f,.046f,.055f,pearl,Cabin);
            band(.046f,.055f,0,.083f,blue,Cabin);
        }
    }
}
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    for(float side:{-1.f,1.f}){
        const detail::Station station{b,side};
        station.frame();
        if(side<0)station.soundings();else station.sampler();
        detail::ribs(b,side);
    }
}

// Operate only on the shared Explorer mesh, preserving the movable sections.
inline void Fit(std::vector<AstronautMesh::Vertex>& batch,int first,int& doors,int& ramp){
    using V=glm::vec3;
    for(float side:{-1.f,1.f}){
        const float centre=side*(ExplorerCabin::liningX-.035f);
        const int delta=Wayfarer::CutShaft(batch,first,doors,
            {centre-.033f,.060f,detail::bayZ-.519f},{centre+.033f,.840f,detail::bayZ+.519f});
        doors+=delta;ramp+=delta;
    }
    for(int i=first;i<ramp;++i){
        auto& vertex=batch[i];
        if(vertex.material!=float(ExplorerMesh::Cabin))continue;
        auto& c=vertex.color;
        if(c==V(.74f,.79f,.80f) || c==V(.69f,.74f,.76f))c=detail::pearl;
        else if(c==V(.16f,.23f,.28f))c=detail::ink;
        else if(c==V(.39f,.46f,.51f))c=detail::blue;
        else if(c==V(.043f,.174f,.242f))c=V(.83f,.62f,.40f);
        else if(c==V(.12f,.185f,.238f))c=V(.58f,.39f,.25f);
        else if(c==V(.95f,.21f,.038f) || c==V(.91f,.285f,.056f))c=detail::coral;
    }
}
}
