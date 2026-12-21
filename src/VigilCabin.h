#pragma once
#include "LightFleetParts.h"
#include "CombatDeck.h"

namespace VigilCabin {
namespace detail {
using P=glm::vec2;
using V=glm::vec3;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
constexpr V charcoal(.035f,.055f,.085f),navy(.070f,.119f,.178f),ivory(.86f,.85f,.74f);
constexpr V blue(.16f,.67f,1.08f),amber(1.25f,.48f,.086f),grid(.044f,.174f,.28f);
constexpr float wall=ExplorerCabin::liningX+CombatDeck::wingBay;

constexpr V station=PassengerSeats::Origin(PassengerSeats::gunner);
constexpr V panel(CombatDeck::console.x1-.27f,.309f,CombatDeck::console.z1-.048f);
constexpr V normal(-.08f,0,-.99679486f),right(normal.z,0,-normal.x),up(0,1,0);
// The full-size planform faces the operator across the crew aisle.
struct Plate {
    Fleet::Builder& b;
    float side;
    V at(P p,float depth)const{
        if(side<0)return panel+.4f*(p.x*right+p.y*up+depth*normal);
        return {side*(wall-depth),.45f+p.y,station.z+side*p.x};
    }
    void stroke(P a,P c,float width,V color,float depth=.056f)const{
        const P n=glm::normalize(P(a.y-c.y,c.x-a.x))*(.5f*width);
        b.quad(at(a-n,depth),at(c-n,depth),at(c+n,depth),at(a+n,depth),color,Lamp);
    }
    void dot(P p,float r,V color,float depth=.058f)const{
        const P u(r,0),v(0,r);
        b.quad(at(p+u,depth),at(p+v,depth),at(p-u,depth),at(p-v,depth),color,Lamp);
    }
    void bezel()const{
        // Bevelled octagonal mount follows the face of the pressure liner.
        constexpr P ring[]={{-.448f,-.383f},{.448f,-.383f},{.521f,-.31f},{.521f,.31f},
                            {.448f,.383f},{-.448f,.383f},{-.521f,.31f},{-.521f,-.31f}};
        for(int i=0;i<8;++i){
            const P a=ring[i],c=ring[(i+1)%8];
            b.quad(at(a*1.04f,.02f),at(c*1.04f,.02f),at(c,.051f),at(a,.051f),navy,Cabin);
            b.quad(at(a,.051f),at(c,.051f),at(c*.94f,.053f),at(a*.94f,.053f),
                   i%2?ivory:charcoal,Cabin);
            b.tri(at({0,0},.053f),at(a*.94f,.053f),at(c*.94f,.053f),{.009f,.026f,.052f},Lamp);
        }
        for(int i=-4;i<=4;++i)
            stroke({.1f*i,-.307f},{.1f*i,.307f},.002f,grid,.054f);
        for(int i=-3;i<=3;++i)
            stroke({-.41f,.1f*i},{.41f,.1f*i},.002f,grid,.054f);
        for(float s:{-1.f,1.f})for(int i=-8;i<=8;++i){
            const float y=.033f*i;
            stroke({s*.456f,y},{s*(i%4?.446f:.426f),y},.005f,i?blue:amber);
        }
    }
    void coverage()const{
        // Bow up, amber where the arched foils mask a level shot.
        for(int i=0;i<CombatDeck::sectors;++i){
            const P a=CombatDeck::Direction(i),c=CombatDeck::Direction(i+1);
            const bool clear=CombatDeck::LevelClear(i);
            stroke(.257f*a,.257f*c,clear?.009f:.032f,clear?blue:amber);
            if(i%2==0)stroke(.278f*a,(i%6?.287f:.303f)*a,.006f,ivory);
            if(i%3)stroke(.172f*a,.172f*c,.004f,blue);
        }
        for(float s:{-1.f,1.f}){
            stroke({0,.131f},{s*.045f,-.065f},.009f,ivory);
            stroke({s*.028f,.025f},{s*.152f,-.081f},.012f,blue);
            stroke({s*.152f,-.081f},{s*.042f,-.041f},.006f,blue);
            stroke({s*.295f,0},{s*.397f,0},.006f,ivory);
            stroke({s*.345f,-.03f},{s*.345f,.03f},.006f,ivory);
            stroke({s*.337f,-.164f},{s*.28f,-.164f},.012f,amber);
        }
        dot({0,-.01f},.014f,amber,.061f);
    }
    void planform()const{
        constexpr P half[]={{0,.276f},{.045f,.193f},{.108f,.049f},{.38f,-.162f},
                            {.38f,-.225f},{.155f,-.17f},{.067f,-.211f},{0,-.179f}};
        for(float s:{-1.f,1.f}){
            const P mirror(s,1);
            for(int i=0;i<7;++i){
                const P a=half[i]*mirror,c=half[i+1]*mirror;
                b.tri(at({0,-.09f},.055f),at(s>0?c:a,.055f),at(s>0?a:c,.055f),grid,Lamp);
                stroke(a,c,.008f,blue,.057f);
            }
            stroke({s*.028f,.14f},{s*.066f,-.16f},.007f,ivory);
            stroke({s*.103f,-.054f},{s*.313f,-.166f},.005f,blue);
            stroke({s*.1f,-.192f},{s*.145f,-.168f},.015f,amber,.058f);
            stroke({s*.234f,-.041f},{s*.234f,.147f},.004f,amber);
            stroke({s*.234f,.147f},{s*.352f,.147f},.004f,amber);
            dot({s*.234f,-.041f},.011f,amber);
        }
        stroke({0,.225f},{0,-.135f},.006f,blue);
    }
};

// A continuous oval coaming drops along the rolled shoulders. Its lowest
// edge is above 1.58 m, clear of the freefall eye limit.
inline void Halo(Fleet::Builder& b){
    auto point=[](int i,float r,float lift){
        i%=36;
        const float a=(i%18)*.184799568f;
        const float x=(i<18?r:-r)*std::cos(a);
        // Widen the two mounting flanges slightly as the liner curves
        // away. Their tops seat inside the cove below the pressure roof.
        return V(x,1.645f-.102f*x*x+lift*(1.f+.46f*x*x),
                 i<18?1.55f+r*std::sin(a):-3.66f-r*std::sin(a));
    };
    for(int i=0;i<36;++i){
        auto band=[&](float r,float y,float outer,float rise,V tint,int mat){
            b.quad(point(i,outer,rise),point(i+1,outer,rise),point(i+1,r,y),point(i,r,y),tint,mat);
        };
        // The inset closes the oval against the shared roof fittings. Keep
        // the light strips inside the coaming as the shoulders roll down.
        band(.48f,.021f,.58f,.008f,navy,Cabin);
        band(.43f,.021f,.48f,.021f,charcoal,Cabin);
        band(.31f,.013f,.43f,.021f,navy,Cabin);
        band(.294f,.013f,.31f,.013f,ivory,Cabin);
        band(.16f,-.008f,.294f,.013f,charcoal,Cabin);
        band(.108f,-.012f,.16f,-.008f,navy,Cabin);
        if(i%18!=17)
            b.tri(point(i,.108f,-.012f),point(i+1,.108f,-.012f),point(i,0,-.012f),charcoal,Cabin);
        band(.58f,.008f,.62f,0,ivory,Cabin);
        band(.62f,0,.638f,0,charcoal,Cabin);
        band(.638f,0,.661f,0,i>=24 && i<=28?amber:blue,Lamp);
        band(.661f,0,.739f,0,i%18==17?navy:charcoal,Cabin);
        band(.739f,0,.76f,.09f,navy,Cabin);
    }
    b.quad(point(0,.108f,-.012f),point(17,.108f,-.012f),point(18,.108f,-.012f),
           point(35,.108f,-.012f),charcoal,Cabin);
    for(int j=0;j<8;++j){
        const float z=-3.33f+.65f*j;
        for(float s:{-1.f,1.f}){
            b.box({s*.226f,1.647f,z},{.052f,.008f,.292f},j==0?amber:V(.60f,.83f,1.06f),Lamp);
            for(int k=-2;k<=2;++k)
                b.box({s*.368f,1.641f,z+.094f*k},{.051f,.012f,.019f},charcoal,Cabin);
        }
    }
}

// The gunner enters from the aisle like the other four crew. Route the
// console along the outside of the armrest, clear of knees and helmet.
inline void Gunner(Fleet::Builder& b){
    const V c(station.x,1.033f,station.z);
    // The amber header is visible through the hatch. A broken sight ring
    // distinguishes this seat from the four plain numbered headrests.
    for(float side:{-1.f,1.f}){
        const V p=c+V(-.12f,0,.345f*side);
        b.beam(p+V(-.35f,0,0),p,.046f,.046f,navy,Cabin,.029f);
        b.beam(p,p+V(.106f,.506f,0),.046f,.054f,navy,Cabin,.032f);
        b.box(c+V(.112f,0,.356f*side),{.009f,.12f,.016f},amber,Lamp);
    }
    b.box(c,{.113f,.192f,.417f},ivory,Cabin,.049f);
    b.box(c+V(.11f,0,0),{.014f,.162f,.32f},charcoal,Cabin,.012f);
    const V centre=c+V(.126f,0,.122f);
    auto point=[&](int i,float r){
        const float angle=i*.19634954f;
        return centre+V(0,r*std::sin(angle),-r*std::cos(angle));
    };
    for(int i=0;i<32;++i){
        if(i%8==0 || i%8==7)continue;
        b.quad(point(i,.084f),point(i,.095f),point(i+1,.095f),point(i+1,.084f),amber,Lamp);
    }
    for(int i:{0,8,16,24})
        b.beam(point(i,.041f),point(i,.13f),.006f,.006f,amber,Lamp);
    b.box(centre,{.005f,.011f,.011f},ivory,Lamp);
    const V five=c+V(.127f,0,-.135f);
    for(int i=-1;i<=1;++i)b.box(five+V(0,.102f*i,0),{.005f,.012f,.077f},amber,Lamp);
    for(float s:{-1.f,1.f})b.box(five+V(0,.051f*s,.065f*s),{.005f,.04f,.012f},amber,Lamp);

    // Stow the sight beside the operator's right shoulder to leave an
    // open route from the aisle to the pan during the seating animation.
    const glm::mat3 frame(right,up,normal);
    b.box(panel-.008f*normal,{.221f,.163f,.017f},charcoal,Cabin,.014f,frame);
    b.box(panel-.024f*normal,{.15f,.093f,.003f},navy,Cabin,0,frame);
    const V anchor=station+V(.044f,.683f,.464f),joint=anchor+V(.006f,.323f,0);
    b.beam(anchor,joint,.031f,.022f,navy,Cabin,.018f);
    b.beam(joint,panel+V(-.087f,-.129f,0),.026f,.015f,ivory,Cabin,.009f);
    for(V hinge:{anchor,joint}){
        b.tube(hinge-V(0,0,.034f),hinge+V(0,0,.038f),.048f,charcoal,Cabin,12);
        b.tube(hinge+V(0,0,.038f),hinge+V(0,0,.044f),.026f,amber,Lamp,12);
    }
}

// Taper both avionics fairings into the forward switch banks. Their aft
// edges start beyond the last jump seats so both rows open into the aisle.
inline void FlightBay(Fleet::Builder& b,float s){
    struct Rib { float z,inner,top; };
    constexpr Rib ribs[]={{.89f,2.21f,-.41f},{.97f,2.05f,-.235f},{1.16f,1.83f,-.108f},
        {1.41f,1.628f,-.04f},{1.74f,1.483f,.012f},{2.11f,1.416f,.068f},
        {2.39f,1.406f,.092f},{2.72f,1.406f,.112f},{2.91f,1.406f,.112f}};
    auto point=[&](Rib r,int j){
        constexpr float bottom=ExplorerCabin::deck+.012f,edge=wall-.085f;
        const float x=r.inner,y=r.top;
        const P shape[]={{x+.085f,bottom},{edge,bottom},{edge,y-.035f},{edge-.042f,y},
            {x+.076f,y},{x,y-.068f},{x,y-.098f},{x,y-.119f},{x,y-.165f},
            {x+.043f,y-.24f},{x+.043f,bottom+.075f}};
        const P p=shape[j%11];
        return V(s*p.x,p.y,r.z);
    };
    for(int i=1;i<int(std::size(ribs));++i){
        for(int j=0;j<11;++j){
            const int a=j+(s<0),c=j+(s>0);
            const V color=j==4?ivory:j==6?blue:j==3 || j==9?navy:charcoal;
            b.quad(point(ribs[i-1],a),point(ribs[i-1],c),point(ribs[i],c),point(ribs[i],a),
                   color,j==6?Lamp:Cabin);
        }
    }
    for(int end:{0,int(std::size(ribs))-1}){
        const Rib r=ribs[end];
        const V mid(s*(r.inner+wall-.085f)*.5f,(r.top+ExplorerCabin::deck)*.5f,r.z);
        const bool reverse=(end==0)!=(s<0);
        for(int j=0;j<11;++j)b.tri(mid,point(r,j+reverse),point(r,j+!reverse),navy,Cabin);
    }
    // Rake the exchanger vanes to match the slope of the fairing.
    auto top=[&](float x,float z){
        const int i=z<ribs[5].z?4:5;
        const auto a=ribs[i],c=ribs[i+1];
        return V(s*x,glm::mix(a.top,c.top,(z-a.z)/(c.z-a.z))+.002f,z);
    };
    for(int i=0;i<6;++i){
        const float z=1.84f+i*.09f;
        b.beam(top(1.66f,z),top(2.161f,z+.083f),
               .029f,.008f,charcoal,Cabin,.005f);
    }
}

inline void Egress(Fleet::Builder& b,float s){
    // Inset the new stern bulkhead panels behind the refreshment rack.
    const float plate=s*(wall-.503f);
    b.box({plate,.016f,-4.65f},{.394f,1.019f,.02f},navy,Cabin,.019f);
    b.box({plate,.016f,-4.63f},{.34f,.96f,.016f},charcoal,Cabin,.016f);
    for(int j=-5;j<=5;++j)
        b.box({plate,.137f*j,-4.614f},{.294f,.05f,.008f},navy,Cabin,.007f);
    b.box({plate,.868f,-4.612f},{.269f,.018f,.006f},amber,Lamp);
    // Flush guide lights alongside the existing tread panels. Chevrons
    // point toward the aft exit and end before the sliding door tracks.
    for(int j=0;j<7;++j){
        const float z=-4.405f+.77f*j;
        for(int i=0;i<3;++i){
            auto p=[=](float x,float t){return V(s*x,ExplorerCabin::deck+.019f,z+t+.087f*i);};
            const V a=p(.578f,-.186f),c=p(.722f,-.099f),d=p(.722f,-.065f),e=p(.578f,-.152f);
            b.quad(a,s>0?e:c,d,s>0?c:e,j==0?amber:i==1?blue:ivory,j==0 || i==1?Lamp:Cabin);
        }
    }
}
}
inline void Append(Fleet::Builder& b){
    detail::Halo(b);
    detail::Gunner(b);
    for(float side:{-1.f,1.f}){
        const detail::Plate plate{b,side};
        plate.bezel();
        if(side<0)plate.coverage();else plate.planform();
        detail::FlightBay(b,side);
        detail::Egress(b,side);
    }
}
}
