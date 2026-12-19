#pragma once
#include "CasinoArt.h"
#include "LoungeGames.h"

namespace Fleet::Casino {
namespace SlotArt {
struct FinishSet {
    V trim,body,inlay,lamp,button;
    const V ink{.012f,.018f,.029f},paper{.97f,.88f,.68f};
};

// Extruded arch, including the back and underside for freestanding machines.
inline void Crown(Builder& b,float radius,float back,float front,V color,int material){
    const int n=b.detail?40:10;
    const V center(0,1.675f,front),depth(0,0,front-back);
    auto point=[&](int k){
        if(k==0 || k==n+2)return V(k==0?radius:-radius,1.008f,front);
        return center+radius*Builder::circle(k-1,2*n);
    };
    V p=point(0);
    for(int j=1;j<=n+3;++j){
        const V q=point(j%(n+3));
        b.tri(center,p,q,color,material);
        b.tri(center-depth,q-depth,p-depth,color,material);
        b.quad(p,p-depth,q-depth,q,color,material);
        p=q;
    }
}

// Twelve marks around each cylinder. The six symbols repeat twice, in a
// different order on each strip, with the same IDs as the game and HUD.
inline constexpr unsigned symbols[3][6]={{0,1,2,3,4,5},{3,4,0,5,2,1},{0,2,4,3,5,1}};
inline float Phase(const std::array<unsigned,3>& stops,int index,float frame){
    constexpr int brake=10;
    const int stop=Lounge::ReelStop(index),start=stop-brake;
    if(frame<=start)return std::max(0.f,frame);
    // Begin at unit speed. Choose the next occurrence that leaves enough
    // travel to decelerate continuously without ever running backwards.
    int end=start+4;
    while(symbols[index][end%6]!=stops[index]%6)++end;
    if(frame>=stop)return float(end);
    const float u=(frame-start)/brake,d=float(end-start);
    return start+u*(brake+u*(3*d-2*brake+u*(brake-2*d)));
}

// Draw in arc-length coordinates. Each symbol is wrapped onto the cylinder
// below, including the lettering and the thin relief around the sevens.
inline void Symbol(Builder& b,unsigned mark){
    const V ink(.012f,.018f,.029f),ruby(.80f,.025f,.046f),ivory(.98f,.94f,.80f);
    auto disc=[&](float cx,float cy,float r,V color){
        const V p(cx,cy,.002f);
        const int n=b.detail?16:8;
        for(int j=0;j<n;++j)
            b.tri(p,p+r*Builder::circle(j,n),p+r*Builder::circle(j+1,n),color,Matte);
    };
    auto strip=[&](V origin,V color,float y,float left,float right,float top,float a,float c){
        b.quad(origin+V(left,y,0),origin+V(right,y,0),
               origin+V(c,top,0),origin+V(a,top,0),color,Matte);
    };
    const V p(0,0,.002f);
    switch(mark){
    case 0:
        strip(p,ink,-.031f,-.063f,.063f,0,-.068f,.068f);
        strip(p,ink,0,-.068f,.068f,.031f,-.063f,.063f);
        Lettering(b,"BAR",{0,0,.004f},{1,0,0},{0,1,0},.036f,ivory,Matte);
        break;
    case 1:
        // Heart lobes meet at the notch. The lower point is split along
        // the curve so it cannot disappear into the face of the drum.
        for(float s:{-1.f,1.f})disc(.021f*s,.018f,.025f,ruby);
        strip(p,ruby,-.047f,-.0005f,.0005f,-.020f,-.023f,.023f);
        strip(p,ruby,-.020f,-.023f,.023f,.006f,-.0425f,.0425f);
        break;
    case 2:
        for(float s:{-1.f,1.f}){
            b.tri(p,{s*.040f,0,.002f},{0,s*.049f,.002f},ruby,Matte);
            b.tri(p,{0,s*.049f,.002f},{-s*.040f,0,.002f},ruby,Matte);
        }
        break;
    case 3:
        disc(0,.026f,.021f,ink);
        for(float s:{-1.f,1.f})disc(s*.024f,-.007f,.021f,ink);
        strip(p,ink,-.044f,-.017f,.017f,-.021f,-.008f,.008f);
        strip(p,ink,-.021f,-.008f,.008f,.011f,-.009f,.009f);
        break;
    case 4:{
        auto tip=[&](int k){
            const V v=Builder::circle(k,10);
            return p+V(-v.y,v.x,0)*(k%2?.021f:.049f);
        };
        for(int k=0;k<10;++k)b.tri(p,tip(k),tip(k+1),ink,Matte);
        break;
    }
    case 5:{
        auto seven=[&](V origin,V color){
            strip(origin,color,.031f,-.047f,.047f,.055f,-.047f,.047f);
            strip(origin,color,.012f,-.047f,-.035f,.031f,-.047f,-.027f);
            strip(origin,color,-.056f,-.032f,.001f,-.026f,-.020f,.010f);
            strip(origin,color,-.026f,-.020f,.010f,.003f,-.002f,.026f);
            strip(origin,color,.003f,-.002f,.026f,.031f,.018f,.047f);
        };
        if(b.detail)seven({.004f,-.004f,.0015f},ink);
        seven({0,0,.0035f},ruby);
        break;
    }
    }
}

inline void Reel(Builder& b,int index,float phase,float recess){
    constexpr float radius=.239f,half=.160f,pitch=.523598776f;
    const V axis(.198f*(index-1),1.398f,.068f-recess);
    // Both edges tuck under the solid metal dividers. The live band masks
    // the recessed idle strip even when seen obliquely from the aisle.
    const int n=b.detail?24:10;
    auto edge=[&](int side,int j){
        const float t=2.f*j/n-1.f,y=t*half/radius;
        const V normal(0,y,std::sqrt(1.f-y*y));
        b.vertex(axis+V(.091f*side,0,0)+radius*normal,normal,
                 V(.97f,.88f,.68f)*(1.f-.47f*t*t),Matte);
    };
    for(int j=0;j<n;++j){
        edge(-1,j);edge(1,j);edge(1,j+1);
        edge(-1,j);edge(1,j+1);edge(-1,j+1);
    }
    const int nearest=int(std::floor(phase+.5f));
    for(int k=nearest-2;k<=nearest+2;++k){
        const float theta=(k-phase)*pitch;
        if(std::abs(theta)>.997f)continue;
        const auto first=b.vertices.size();
        Symbol(b,symbols[index][(k+6)%6]);
        for(auto j=first;j<b.vertices.size();++j){
            auto& v=b.vertices[j];
            const V local=v.position;
            const float a=theta+local.y/radius;
            v.normal=V(0,std::sin(a),std::cos(a));
            v.position=axis+V(local.x,0,0)+(radius+local.z)*v.normal;
        }
    }
}

inline void Marquee(Builder& b,const FinishSet& f,bool ice){
    Crown(b,.369f,-.288f,.208f,f.body,Polished);
    Crown(b,.353f,.206f,.218f,f.trim,Metal);
    Crown(b,.340f,.217f,.224f,f.inlay,Polished);
    const V right(1,0,0),up(0,1,0),front(0,0,1);
    Lettering(b,ice?"ICE":"GOLD",{0,1.745f,.227f},right,up,.101f,f.lamp,Light);
    if(!b.detail)return;
    Lettering(b,"SLOTS",{0,1.648f,.227f},right,up,.040f,f.paper);
    for(float s:{-1.f,1.f}){
        for(int j=-1;j<=1;++j)
            b.box({s*.189f,1.648f+.010f*j,.227f},{j?.064f:.086f,.002f,.0015f},f.trim,Metal);
    }
    const V center(0,1.675f,.226f);
    for(int j=0;j<36;++j){
        const V a=Builder::circle(j,72),c=Builder::circle(j+1,72);
        b.quad(center+.300f*a,center+.306f*a,center+.306f*c,center+.300f*c,f.trim,Metal);
        if(j%2==0){
            const V p=center+.321f*Builder::circle(j+1,72);
            b.tube(p-.003f*front,p+.007f*front,.009f,f.lamp,Light,10);
        }
    }
    // A solar crest for Gold and a radial crystal for Ice.
    const V medallion(0,1.888f,.229f);
    const int rays=ice?8:12;
    for(int j=0;j<rays;++j){
        const V a=Builder::circle(j,rays),t(-a.y,a.x,0);
        b.tri(medallion-.012f*t,medallion+.073f*a,medallion+.012f*t,f.trim,Metal);
    }
    b.tube(medallion,medallion+.009f*front,.038f,f.trim,Metal,24);
    b.cone(medallion+.009f*front,medallion+.019f*front,.031f,ice?.012f:.027f,f.lamp,Light,ice?6:24);
}

inline void ReelWindows(Builder& b,const FinishSet& f){
    b.box({0,1.398f,.225f},{.317f,.186f,.006f},f.ink,Polished,.005f);
    for(int j:{-3,-1,1,3}){
        const float x=.099f*j;
        b.box({x,1.398f,.270f},{.011f,.161f,.043f},f.trim,Metal,.005f);
        if(b.detail)b.box({x,1.398f,.313f},{.004f,.154f,.002f},f.body,Polished);
    }
    for(float s:{-1.f,1.f}){
        b.box({0,1.398f+s*.176f,.267f},{.322f,.017f,.053f},f.trim,Metal,.008f);
        b.box({s*.321f,1.398f,.260f},{.013f,.163f,.040f},f.body,Polished,.007f);
        const V p(s*.320f,1.398f,.317f);
        b.tri(p+V(0,-s*.017f,0),p+V(0,s*.017f,0),p-V(s*.033f,0,0),f.lamp,Light);
        if(!b.detail)continue;
        b.box({0,1.398f+s*.176f,.320f},{.307f,.004f,.0015f},f.body,Polished);
        for(int j=-4;j<=4;++j){
            if(j==0)continue;
            const V lamp(s*.321f,1.398f+j*.034f,.300f);
            b.cone(lamp,lamp+V(0,0,.006f),.008f,.005f,f.lamp,Light,10);
        }
    }
    if(b.detail)Lettering(b,"PAIR 1X   TRIPLE 10X",{0,1.161f,.227f},{1,0,0},{0,1,0},.031f,f.paper);
}

inline void Controls(Builder& b,const FinishSet& f){
    const V shelf(0,1.053f,.283f),right(1,0,0),up(0,.6f,-.8f),normal(0,.8f,.6f);
    const glm::mat3 frame(right,up,normal);
    b.box(shelf-.042f*normal,{.372f,.122f,.042f},f.body,Polished,.018f,frame);
    b.box(shelf+.003f*normal,{.363f,.116f,.005f},f.trim,Metal,.004f,frame);
    b.box(shelf+.010f*normal,{.349f,.108f,.005f},f.ink,Polished,.004f,frame);
    const V spin=shelf+.215f*right;
    b.tube(spin+.013f*normal,spin+.027f*normal,.074f,f.trim,Metal);
    b.cone(spin+.027f*normal,spin+.048f*normal,.065f,.060f,f.button,Light);
    for(int k=0;k<2;++k){
        const V key=shelf+(-.244f+.138f*k)*right;
        b.box(key+.022f*normal,{.060f,.042f,.009f},f.trim,Metal,.005f,frame);
        b.box(key+.034f*normal,{.054f,.036f,.007f},f.inlay,Polished,.005f,frame);
        if(b.detail)Lettering(b,k?"10 CR":"FREE",key+.042f*normal,right,up,.022f,f.paper);
    }
    if(b.detail){
        Lettering(b,"SPIN",spin+.049f*normal,right,up,.026f,f.ink,Matte);
        const V feeder=shelf+.045f*right;
        b.box(feeder+.023f*normal,{.060f,.030f,.008f},f.trim,Metal,.006f,frame);
        b.box(feeder+.031f*normal,{.043f,.005f,.002f},f.ink,Matte,.001f,frame);
    }
    const V hub(.419f,1.118f,.024f),tip(.419f,1.510f,.201f);
    b.tube(hub-.062f*right,hub+.027f*right,.053f,f.trim,Metal);
    b.tube(hub,tip,.014f,f.paper,Metal);
    if(b.detail){
        b.tube(hub+.027f*right,hub+.035f*right,.031f,f.ink,Polished);
        b.cone(hub,hub+.23f*(tip-hub),.028f,.019f,f.body,Polished);
        b.tube(tip-.16f*(tip-hub),tip,.020f,f.trim,Metal);
    }
    b.oval(tip,{.051f,.051f,.051f},f.button,Polished);
}

inline void Cabinet(Builder& b,const FinishSet& f){
    b.box({0,.043f,0},{.394f,.043f,.323f},f.ink,Polished,.018f);
    b.box({0,.092f,0},{.386f,.009f,.316f},f.trim,Metal,.006f);
    b.box({0,.131f,0},{.366f,.032f,.292f},f.body,Polished,.014f);
    b.box({0,.591f,-.030f},{.343f,.435f,.249f},f.body,Polished,.025f);
    b.box({0,.982f,-.014f},{.373f,.048f,.281f},f.ink,Polished,.016f);
    b.box({0,.937f,-.014f},{.371f,.009f,.278f},f.trim,Metal,.005f);
    b.box({0,.541f,.220f},{.293f,.354f,.009f},f.trim,Metal,.007f);
    b.box({0,.541f,.229f},{.282f,.344f,.006f},f.inlay,Polished,.005f);
    b.box({0,.473f,.237f},{.225f,.081f,.008f},f.ink,Matte,.006f);
    // Open coin trough with a raised lip.
    b.box({0,.388f,.276f},{.236f,.012f,.064f},f.trim,Metal,.007f);
    b.box({0,.414f,.336f},{.236f,.022f,.007f},f.trim,Metal,.004f);
    for(float s:{-1.f,1.f}){
        b.box({s*.228f,.427f,.278f},{.008f,.036f,.058f},f.trim,Metal,.004f);
        b.box({s*.319f,.547f,.218f},{.009f,.376f,.006f},f.trim,Metal,.004f);
    }
    if(!b.detail)return;
    const V right(1,0,0),up(0,1,0);
    b.box({0,.722f,.238f},{.231f,.086f,.006f},f.trim,Metal,.004f);
    b.box({0,.722f,.244f},{.223f,.078f,.004f},f.ink,Polished,.003f);
    Lettering(b,"777  36X",{0,.722f,.250f},right,up,.059f,f.lamp,Light);
    for(int j=-2;j<=2;++j){
        const V coin(.077f*j,.400f,.284f+.009f*(j%2));
        b.tube(coin,coin+.007f*up,.025f,f.trim,Metal,18);
        b.tube(coin+.007f*up,coin+.009f*up,.019f,f.paper,Metal,18);
    }
    for(float s:{-1.f,1.f}){
        for(int j=0;j<3;++j){
            const V a(s*(.201f-.031f*j),.313f,.237f);
            b.beam(a,a+V(-s*.064f,-.065f,0),.002f,.002f,f.trim);
        }
        // Inlaid side panels and fluted corners stay visible between the machines.
        b.box({s*.344f,.544f,-.030f},{.004f,.337f,.191f},f.inlay,Polished,.003f);
        for(float side:{-1.f,1.f}){
            const V start(s*.348f,.192f,-.030f+side*.209f);
            b.tube(start,start+.707f*up,.010f,f.trim,Metal,10);
            const V rib(s*.370f,1.037f,-.040f+side*.219f);
            b.tube(rib,rib+.624f*up,.009f,f.trim,Metal,10);
            const V d(s*.350f,.545f,-.030f+side*.112f);
            for(float end:{-1.f,1.f})
                b.beam(d,{s*.350f,.545f+end*.249f,-.030f},.004f,.003f,f.trim);
        }
        b.box({s*.370f,1.351f,-.040f},{.004f,.286f,.164f},f.inlay,Polished,.003f);
        for(int j=-2;j<=2;++j){
            const float h=.458f-.065f*std::abs(j);
            b.box({s*.376f,1.351f,-.040f+j*.045f},{.003f,h*.5f,.006f},f.trim,Metal,.002f);
        }
    }
    b.box({0,1.348f,-.289f},{.262f,.201f,.004f},f.ink,Polished,.003f);
    for(int j=-4;j<=4;++j)b.box({0,1.348f+.038f*j,-.297f},{.222f,.006f,.006f},f.body,Metal,.003f);
}
} // namespace SlotArt

inline unsigned ReelSymbol(const std::array<unsigned,3>& stops,int index,float frame){
    const auto phase=SlotArt::Phase(stops,index,frame);
    return SlotArt::symbols[index][int(std::floor(phase+.5f))%6];
}

inline void SlotReels(Builder& b,const std::array<unsigned,3>& stops,float frame){
    for(int j=0;j<3;++j)SlotArt::Reel(b,j,SlotArt::Phase(stops,j,frame),0.f);
}

inline void Slots(Builder& b,int i,bool night,bool withReels=true){
    const bool ice=i==3;
    const SlotArt::FinishSet finish=ice
        ?SlotArt::FinishSet{{.54f,.77f,.86f},{.017f,.049f,.103f},{.042f,.153f,.234f},{.40f,1.f,1.30f},{.032f,.74f,.99f}}
        :SlotArt::FinishSet{night?V(.95f,.45f,.19f):V(.94f,.62f,.22f),{.109f,.027f,.023f},
                            {.012f,.125f,.094f},{1.17f,.80f,.37f},{.94f,.044f,.062f}};
    SlotArt::Cabinet(b,finish);
    SlotArt::Marquee(b,finish,ice);
    SlotArt::ReelWindows(b,finish);
    SlotArt::Controls(b,finish);
    if(withReels){
        constexpr std::array<unsigned,3> idle{5,5,5};
        for(int j=0;j<3;++j)
            SlotArt::Reel(b,j,SlotArt::Phase(idle,j,float(Lounge::spinFrames)),.012f);
    }
}
} // namespace Fleet::Casino
