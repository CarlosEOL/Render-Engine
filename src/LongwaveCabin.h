#pragma once
#include "VehicleBuilder.h"
#include "WayfarerLayout.h"
#include "ExplorerMesh.h"
#include "Longwave.h"

namespace LongwaveCabin {
namespace detail {
using P=glm::vec2;
using V=Fleet::V;
using Fleet::Builder;
using Fleet::Light;
using ExplorerMesh::Cabin;
constexpr int wood=15,stone=16,hide=17,cloth=18,brushed=19;
constexpr V ink(.017f,.041f,.072f),slate(.042f,.093f,.134f),lagoon(.023f,.248f,.278f);
constexpr V celadon(.35f,.63f,.62f),pearl(.93f,.87f,.76f),bronze(.71f,.354f,.15f);
constexpr V mint(.074f,1.01f,.95f),amber(1.29f,.602f,.176f),frost(.675f,1.07f,1.16f);
constexpr V X(1,0,0),Y(0,1,0),Z(0,0,1);
constexpr float tau=6.28318530718f;

// Thin inlaid graphics on a local plane. The normal points towards the viewer.
struct Inlay {
    Builder& b;
    V origin,right,up,normal;
    V at(P p,float h)const{return origin+p.x*right+p.y*up+h*normal;}
    void line(P a,P c,float width,V color,float h,int mat=Light)const{
        const P d=c-a;
        const P n=P(-d.y,d.x)*(.5f*width/glm::length(d));
        b.quad(at(a-n,h),at(c-n,h),at(c+n,h),at(a+n,h),color,mat);
    }
    void arc(P center,float r,float width,V color,float h,int mat=Light,
             float start=0,float sweep=tau,int steps=72)const{
        auto spoke=[&](int i){
            float a=start+sweep*i/steps;
            return P(std::cos(a),std::sin(a));
        };
        P u=spoke(0);
        for(int i=1;i<=steps;++i){
            const P v=spoke(i);
            const auto a=at(center+r*u,h),c=at(center+r*v,h);
            if(width>=r)b.tri(at(center,h),a,c,color,mat);
            else b.quad(a,c,at(center+(r-width)*v,h),at(center+(r-width)*u,h),color,mat);
            u=v;
        }
    }
};

// Polished chart beneath the viewing aperture. Keep both pieces inside the
// central aisle between the two tea tables, clear of the shaft and seats.
inline void atlas(Builder& b){
    const V hub(0,ExplorerCabin::upperDeck+.008f,4.06f);
    Inlay deck{b,hub,X,-Z,Y};
    deck.arc({},2.01f,2.01f,ink,0,stone);
    deck.arc({},2.03f,.058f,bronze,.001f,brushed);
    deck.arc({},1.94f,.013f,mint,.001f);
    deck.arc({},1.71f,.021f,bronze,.001f,brushed);
    for(int i=0;i<96;++i){
        const P u(Builder::circle(i,96));
        deck.line(1.891f*u,(i%6?1.838f:1.731f)*u,i%6?.011f:.032f,i%12?celadon:amber,.002f);
    }
    for(int i=1;i<=4;++i)deck.arc({},.337f*i,.008f,lagoon,.002f,Cabin);
    for(int i=0;i<12;++i){
        const P u(Builder::circle(i,12));
        deck.line(.265f*u,1.64f*u,.007f,lagoon,.003f,Cabin);
    }
    // Twin arms of the galactic disc, with knots of star formation along
    // the leading edges. The larger stars have copper sighting circles.
    for(float side:{-1.f,1.f}){
        P prev{};
        for(int i=0;i<=62;++i){
            const float t=i/62.f,a=t*4.81f+.32f;
            const P u=side*P(std::cos(a),std::sin(a));
            const P p=u*(.217f+1.29f*t*t);
            if(i)deck.line(prev,p,.030f-.022f*t,celadon,.004f);
            prev=p;
            if(i<6 || i%3)continue;
            const P star=p+u*(.045f+.109f*std::abs(std::sin(i*2.19f+side)));
            const float r=i%15?.021f:.046f;
            deck.arc(star,r,r,i%15?frost:amber,.005f,Light,0,tau,10);
            if(i%15==0)deck.arc(star,.088f,.012f,bronze,.006f,brushed,0,tau,20);
        }
    }
    deck.arc({},.178f,.178f,bronze,.004f,brushed);
    deck.arc({},.119f,.119f,amber,.006f);
    deck.arc({},.097f,.097f,ink,.008f,stone);
    // Split the guide around the lift. At the forward end the curves
    // meet the outside of the chart without crossing the brass border.
    for(float s:{-1.f,1.f}){
        const P aft(s*1.19f,-9.31f),fore(s*1.19f,-2.68f);
        deck.line(aft,fore,.026f,celadon,.002f,Cabin);
        for(int i=0;i<18;++i){
            const float z=-9.23f+.36f*i;
            const P p(s*1.145f,z);
            deck.line(p,p+P(0,i%3?.088f:.221f),.044f,i%3?bronze:mint,.002f);
        }
        const P contact(s*.76f,-1.89f);
        deck.line(fore,contact,.026f,celadon,.002f,Cabin);
    }
    // Overhead concentric vanes stop above the camera's freefall limit.
    const V crown(0,ExplorerCabin::upperCeiling,hub.z);
    const Inlay iris{b,crown,X,Z,-Y};
    b.tube(crown+.005f*Y,crown-.055f*Y,2.045f,ink,Cabin,72);
    iris.arc({},2.045f,.082f,bronze,.058f,brushed);
    iris.arc({},1.916f,.057f,mint,.060f);
    iris.arc({},1.54f,.021f,celadon,.063f,Cabin);
    iris.arc({},1.38f,.025f,amber,.063f);
    for(int i=0;i<48;++i){
        const P u(Builder::circle(i,48)),v(Builder::circle(i+1,48));
        iris.line(1.602f*u,1.793f*v,.056f,i%4?slate:bronze,.061f,brushed);
    }
    b.cone(crown-.054f*Y,crown-.119f*Y,1.314f,1.224f,slate,Cabin,64);
    iris.arc({},1.20f,.024f,frost,.121f);
    iris.arc({},.597f,.032f,bronze,.121f,brushed);
    iris.arc({},.516f,.516f,mint,.123f);
}

// A pair of flush enamel murals above the two vehicle lanes. The aperture
// and the feed share one focal length so the incoming rays meet at the horn.
inline void receiver(Builder& b,float s){
    const V center(s*11.f,3.46f,-10.999f);
    b.box(center,{8.11f,2.802f,.009f},bronze,brushed);
    b.box(center-.011f*Z,{8.04f,2.732f,.006f},ink,Cabin);
    const Inlay wall{b,center-.018f*Z,-X,Y,-Z};
    const P arm(.84f,.5425864f*s),axis(-arm.y,arm.x);
    const P origin(s*5.15f,-.831f);
    constexpr float focal=1.96f*Longwave::focal/Longwave::aperture;
    const P focus=origin+focal*axis;
    wall.arc(origin+axis*.9f,2.184f,.031f,lagoon,.002f,Cabin);
    wall.line(origin-P(.83f,1.19f),origin+P(.83f,-1.19f),.17f,bronze,.005f,brushed);
    for(float d:{-1.f,1.f})
        wall.line(origin+P(.562f*d,-1.19f),origin,.128f,pearl,.005f,Cabin);
    auto reflector=[&](float u){return origin+u*arm+axis*(u*u/(4.f*focal));};
    for(int i=-20;i<20;++i){
        const P p=reflector(.098f*i),q=reflector(.098f*(i+1));
        wall.line(p,q,.152f,pearl,.011f,Cabin);
        if(i%5==0 && i!=0){
            wall.line(p,p+axis*1.52f,.021f,lagoon,.003f,Light);
            wall.line(p,focus,.024f,mint,.007f);
        }
    }
    wall.arc(focus,.159f,.159f,amber,.012f,Light,0,tau,18);
    // Calibration grating and a pair of interfering wavefronts.
    for(int i=0;i<37;++i){
        const float x=s*(2.50f-i*.272f);
        const float h=i%6?.12f:.312f;
        for(float edge:{-1.f,1.f})
            wall.line({x,edge*2.34f},{x,edge*(2.34f-h)},.043f,i%6?lagoon:amber,.005f);
    }
    for(float phase:{-1.f,1.f}){
        P prev{};
        for(int i=0;i<=158;++i){
            const float u=i/158.f,t=(u-.5f)*2;
            const P p(s*(2.59f-u*10.f),(.31f+1.2f*(1-t*t))*std::sin(29.f*u+phase*3.1f*t));
            if(i)wall.line(prev,p,phase>0?.062f:.039f,phase>0?mint:amber,phase>0?.012f:.008f);
            prev=p;
        }
    }
}

// Curved veneers span the backs of the existing banquettes. Their outer
// surface follows the rear edge of the seat footprint, behind the suit.
inline void banquette(Builder& b,float side,Wayfarer::Rooms::Footprint seat){
    const float half=.5f*seat.width-.29f;
    auto edge=[&](float t,float h,float offset){
        const float taper=t*t*t*t;
        return V(side*seat.x+t*half,ExplorerCabin::upperDeck+.706f+h*(1-.33f*taper),
                 seat.z-.5f*seat.length+offset);
    };
    for(int i=0;i<32;++i){
        const float a=(i-16)/16.f,c=(i-15)/16.f;
        auto strip=[&](float low,float high,float back,float front,V tint,int mat){
            b.quad(edge(a,low,back),edge(a,high,front),edge(c,high,front),edge(c,low,back),tint,mat);
        };
        strip(-.379f,-.322f,.039f,.001f,bronze,brushed);
        strip(-.322f,.134f,.001f,.001f,ink,Cabin);
        strip(.134f,.157f,.001f,.001f,i%8?bronze:amber,i%8?brushed:int(Light));
        strip(.157f,.344f,.001f,.001f,slate,hide);
        strip(.344f,.406f,.001f,.039f,bronze,brushed);
    }
    for(float end:{-1.f,1.f}){
        const auto a=edge(end,-.379f,.039f),c=edge(end,-.322f,.001f);
        const auto d=edge(end,.344f,.001f),e=edge(end,.406f,.039f);
        if(end>0)b.quad(a,c,d,e,bronze,brushed);
        else b.quad(e,d,c,a,bronze,brushed);
    }
    const Inlay crest{b,edge(0,-.076f,0),-X,Y,-Z};
    for(int i=0;i<3;++i){
        crest.arc({},.105f+.041f*i,.017f,i==1?bronze:mint,.001f,Light,.18f,2.78f,22);
        crest.arc({},.105f+.041f*i,.017f,i==1?bronze:mint,.001f,Light,3.32159f,2.78f,22);
    }
    crest.arc({},.049f,.049f,amber,.001f,Light,0,tau,16);
}

// Pulsar prints over the headboards. Each sweep is a separate profile.
inline void print(Builder& b,float side){
    const V center(side*Wayfarer::Rooms::head.x,ExplorerCabin::upperDeck+2.27f,-17.592f);
    b.box(center,{1.122f,.375f,.011f},bronze,brushed);
    b.box(center+.012f*Z,{1.091f,.345f,.006f},ink,Cabin);
    const Inlay paper{b,center+.018f*Z,X,Y,Z};
    for(int k=0;k<8;++k){
        P last{};
        for(int j=0;j<=100;++j){
            const float x=(j-50)*.020f,u=6.f*(x-.12f*side);
            const float trace=.251f*std::exp(-u*u)*(.82f+.18f*std::cos(32.f*x+k));
            const P p(x,-.275f+.048f*k+trace+.007f*std::sin(113.f*x+3*k));
            if(j)paper.line(last,p,.009f,k==4?amber:celadon,.002f+.001f*k);
            last=p;
        }
    }
}
}

inline void Append(Fleet::Builder& b,size_t first){
    using namespace detail;
    for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        if(v.position.y<7.8f || v.position.y>11.66f || std::abs(v.position.x)>9.01f ||
           v.position.z<Wayfarer::stern || v.position.z>Wayfarer::Bow(false))continue;
        auto& c=v.color;
        if(v.material==float(Cabin)){
            if(c==V(.335f,.175f,.092f))c=slate;
            else if(c==V(.335f,.175f,.092f)*.36f)c=ink;
            else if(c==V(.79f,.83f,.84f))c=pearl;
        }else if(v.material==brushed){
            if(c.r>.7f && c.b<.3f)c=bronze;
        }else if(v.material==float(Light) && c.x>c.z)c=V(.69f,1.02f,.95f);
        else if(v.material==wood || v.material==hide || v.material==cloth || v.material==stone){
            if(c==V(.279f,.108f,.053f))c=ink;
            else if(c==V(.44f,.216f,.111f))c=bronze;
            else if(c==V(.027f,.131f,.155f))c=slate;
            else if(c==V(.049f,.283f,.274f))c=lagoon;
            else if(c==V(.895f,.819f,.674f))c=pearl;
        }
    }
    if(!b.detail)return;
    atlas(b);
    for(float s:{-1.f,1.f}){
        receiver(b,s);
        banquette(b,s,Wayfarer::Rooms::sofa);
        banquette(b,s,Wayfarer::Rooms::bench);
        print(b,s);
    }
}
}
