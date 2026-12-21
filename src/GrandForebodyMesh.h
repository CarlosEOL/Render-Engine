#pragma once
#include "GrandForebody.h"
#include "VehicleBuilder.h"
#include <cmath>

namespace GrandDeck::Forebody {
using Fleet::V;

// Each edge of a transverse section carries a finish, including the
// stepped reveals above and below the long inset rows of cabin lights.
enum class Surface { Hull, Satin, Boot, Reveal, Trim, Stripe, Pane, Guide };
struct Node {float u,y;Surface finish;};
inline constexpr Node keel[]{
    {.000f,7.51f,Surface::Hull}, {.093f,7.78f,Surface::Hull},
    {.403f,7.27f,Surface::Trim}, {.413f,7.25f,Surface::Satin},
    {.631f,6.62f,Surface::Hull}, {.871f,5.81f,Surface::Satin},
    {.955f,5.38f,Surface::Hull}, {.985f,4.91f,Surface::Trim},
    {.985f,4.76f,Surface::Reveal}, {.961f,4.61f,Surface::Pane},
    {.961f,3.09f,Surface::Reveal}, {.986f,2.84f,Surface::Satin},
    {1.00f,2.64f,Surface::Hull}, {1.00f,2.15f,Surface::Stripe},
    {.992f,2.03f,Surface::Hull}, {.962f,1.46f,Surface::Trim},
    {.949f,1.27f,Surface::Boot}, {.887f,.28f,Surface::Satin},
    {.766f,-.55f,Surface::Boot}, {.632f,-1.34f,Surface::Reveal},
    {.604f,-1.45f,Surface::Boot}, {.45f,-1.78f,Surface::Boot},
    {.215f,-1.31f,Surface::Satin}, {.052f,-.18f,Surface::Boot},
    {.000f,.90f,Surface::Hull}, {.000f,2.95f,Surface::Trim},
    {.000f,3.14f,Surface::Satin}, {.018f,4.41f,Surface::Guide},
    {.018f,4.51f,Surface::Reveal}, {.018f,5.22f,Surface::Hull}
};
inline constexpr Node shoulder[]{
    {.00f,5.06f,Surface::Boot}, {.027f,6.96f,Surface::Satin},
    {.18f,7.42f,Surface::Hull}, {.33f,7.84f,Surface::Trim},
    {.342f,7.84f,Surface::Hull}, {.60f,7.78f,Surface::Satin},
    {.674f,7.71f,Surface::Reveal}, {.69f,7.57f,Surface::Stripe},
    {.708f,7.56f,Surface::Reveal}, {.736f,7.64f,Surface::Hull},
    {.905f,7.09f,Surface::Hull}, {.987f,6.42f,Surface::Trim},
    {1.00f,6.15f,Surface::Guide}, {1.00f,6.02f,Surface::Boot},
    {.980f,5.89f,Surface::Pane}, {.980f,5.24f,Surface::Reveal},
    {.998f,5.09f,Surface::Trim}, {.990f,4.86f,Surface::Satin},
    {.933f,4.35f,Surface::Hull}, {.760f,3.63f,Surface::Boot},
    {.32f,3.88f,Surface::Boot}
};

struct TwinHull {
    Fleet::Builder& b;
    bool night;
    const V paint=night?V(.315f,.031f,.064f):V(.94f,.886f,.735f);
    const V satin=night?V(.124f,.018f,.052f):V(.694f,.683f,.615f);
    const V dark=night?V(.023f,.031f,.061f):V(.052f,.088f,.127f);
    const V alloy=night?V(.888f,.211f,.073f):V(.973f,.604f,.182f);
    const V lamp=night?V(1.18f,.36f,.18f):V(.35f,1.07f,1.30f);
    const V glass{.019f,.063f,.096f};

    void band(V a,V c,V d,V e,Surface finish,int serial){
        switch(finish){
        case Surface::Hull:b.quad(a,c,d,e,paint,Fleet::Paint);return;
        case Surface::Satin:b.quad(a,c,d,e,satin,Fleet::Paint);return;
        case Surface::Boot:b.quad(a,c,d,e,dark,Fleet::Metal);return;
        case Surface::Reveal:b.quad(a,c,d,e,glass,Fleet::Polished);return;
        case Surface::Trim:b.quad(a,c,d,e,alloy,Fleet::Metal);return;
        case Surface::Stripe:b.quad(a,c,d,e,lamp,Fleet::Light);return;
        case Surface::Guide:
            b.quad(a,c,d,e,serial%4?alloy:lamp,serial%4?Fleet::Metal:Fleet::Light);
            return;
        case Surface::Pane:break;
        }
        // Opaque, reflective outer deadlights hide the unpressurised rib
        // space. Build glass and mullions as adjacent faces, never decals.
        const int bays=b.detail?glm::max(1,int(glm::length(c-a)/1.45f+.5f)):1;
        for(int i=0;i<bays;++i){
            const float lo=float(i)/bays,hi=float(i+1)/bays,m=glm::mix(lo,hi,.89f);
            const V p=glm::mix(a,c,lo),q=glm::mix(a,c,m);
            const V r=glm::mix(e,d,m),s=glm::mix(e,d,lo);
            const int index=(serial*7+i)%11;
            const V warm=night?V(.56f,.22f,.076f):V(.71f,.47f,.228f);
            const V tint=index<3?warm:index<6?V(.11f,.344f,.476f):glass;
            b.quad(p,q,r,s,tint,index<6?Fleet::Light:Fleet::Polished);
            b.quad(q,glm::mix(a,c,hi),glm::mix(e,d,hi),r,dark,Fleet::Metal);
        }
    }

    // Interpolate neighboring half-beams monotonically so the smooth LOD
    // and the distant LOD touch exactly the same maximum beam and stations.
    template<size_t N,class Sections,class Inner>
    void loft(float side,const Node (&profile)[N],const Sections& sections,Inner inner,float axis){
        std::array<V,N> last{},row{};
        const int slices=b.detail?5:2;
        const int count=int(sections.size())-1;
        for(int step=0;step<=count*slices;++step){
            const int i=glm::min(step/slices,count-1);
            const float t=float(step-i*slices)/slices;
            const auto& a=sections[i];const auto& c=sections[i+1];
            auto interpolate=[&](auto get){
                const float p=get(a),q=get(c),v=q-p;
                auto slope=[](float a,float b){return a*b>0?2*a*b/(a+b):0.f;};
                const float m=i?slope(p-get(sections[i-1]),v):v;
                const float n=i+1<count?slope(v,get(sections[i+2])-q):v;
                return glm::mix(p,q,t)+t*(1-t)*((1-t)*(m-v)+t*(v-n));
            };
            const float lo=interpolate(inner),hi=interpolate([&](const auto& f){return f.Outside(night);});
            const float z=glm::mix(a.z,c.z,t),scale=glm::mix(a.scale,c.scale,t);
            for(size_t k=0;k<N;++k){
                const auto& p=profile[k];
                row[k]={side*glm::mix(lo,hi,p.u),axis+(p.y-axis)*scale,z};
            }
            for(size_t k=0;k<N;++k){
                const size_t next=(k+1)%N;
                if(step){
                    if(side>0)band(last[k],row[k],row[next],last[next],profile[k].finish,step);
                    else band(row[k],last[k],last[next],row[next],profile[k].finish,step);
                }
                if(step==0 || step==count*slices){
                    const V centre(side*.5f*(lo+hi),axis,z);
                    if((side>0)==(step==0))b.tri(centre,row[k],row[next],paint,Fleet::Paint);
                    else b.tri(centre,row[next],row[k],paint,Fleet::Paint);
                }
            }
            last=row;
        }
    }
    void build(){
        const float mid=(deckStart+deckEnd)*.5f,half=(deckEnd-deckStart)*.5f;
        // The arch touches the promenade slab. Its underside is open to
        // the forward view from the lower docking station and both skids.
        b.box({0,(soffit+deck)*.5f,mid},{12.2f,(deck-soffit)*.5f,half},paint,Fleet::Paint,.74f);
        b.box({0,5.58f,mid},{5.12f,.16f,half-.72f},dark,Fleet::Metal,.13f);
        for(float side:{-1.f,1.f}){
            loft(side,keel,frames,[](const Frame& f){return f.channel;},3.4f);
            loft(side,shoulder,shoulders,[](const Shoulder& f){return f.inner;},5.8f);
            b.box({side*4.35f,5.40f,mid},{.083f,.028f,half-1.12f},lamp,Fleet::Light);
            for(int i=0;i<13;++i){
                const float z=2.3f+i*8.14f;
                const V a(4.87f*side,5.49f,z),c((5.24f+.070f*z)*side,3.97f,z-1.32f);
                b.beam(a,c,.21f,.26f,satin,Fleet::Metal,.06f);
                if(b.detail)b.beam(a-V(0,.28f,0),c-V(0,.28f,0),.056f,.047f,alloy,Fleet::Metal);
            }
        }
    }
};
}
