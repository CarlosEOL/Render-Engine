#pragma once
#include "LightFleetParts.h"
#include "ShrikeSlalom.h"

namespace ShrikeCabin {
namespace detail {
using P=glm::vec2;
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V black(.016f,.022f,.035f),graphite(.066f,.086f,.11f),steel(.30f,.36f,.44f);
constexpr V ice(.15f,.76f,1.19f),white(.84f,1.03f,1.14f);
constexpr V vermilion(1.14f,.125f,.025f),rust(.56f,.064f,.016f),glass(.012f,.055f,.088f);
constexpr float station(int j){return -4.14f+1.3f*j;}
constexpr bool fitted(float s,int j){return j==2 || j==4 || (j==1 && s<0);}

// Use local coordinates as seen by someone facing the bay. Even the
// retaining collars stay behind the outer surface of the grab rails.
struct Bay {
    Builder& b;
    float side,z;
    V at(P p,float depth)const{
        return {side*(ExplorerCabin::liningX-depth),.45f+p.y,z+side*p.x};
    }
    void line(P a,P c,float width,float depth,V tint,int mat=Lamp)const{
        const auto n=glm::normalize(P(a.y-c.y,c.x-a.x))*(width*.5f);
        b.quad(at(a-n,depth),at(c-n,depth),at(c+n,depth),at(a+n,depth),tint,mat);
    }
    void arc(P mid,float r,float width,int steps,float depth,V tint,int mat=Lamp)const{
        auto point=[&](int i,float offset){
            const float a=float(i%steps)*6.28318531f/steps;
            return at(mid+(r+offset)*P(std::cos(a),std::sin(a)),depth);
        };
        for(int i=0;i<steps;++i)
            b.quad(point(i,width),point(i+1,width),point(i+1,0),point(i,0),tint,mat);
    }
    void frame(bool display)const{
        // Recess the kit behind a chamfered opening with a double seal.
        constexpr P edge[]={{-.48f,-.414f},{.48f,-.414f},{.558f,-.336f},{.558f,.31f},
                            {.454f,.414f},{-.454f,.414f},{-.558f,.31f},{-.558f,-.336f}};
        for(int i=0;i<8;++i){
            const P p=edge[i],q=edge[(i+1)%8];
            auto band=[&](float outer,float a,float inner,float c,V tint){
                b.quad(at(p*outer,a),at(q*outer,a),at(q*inner,c),at(p*inner,c),tint,Cabin);
            };
            band(1,.016f,.957f,.056f,graphite);
            band(.957f,.056f,.937f,.058f,i%2?vermilion:steel);
            band(.937f,.058f,.901f,.058f,black);
            band(.901f,.058f,.866f,.004f,graphite);
            b.tri(at({},.004f),at(p*.866f,.004f),at(q*.866f,.004f),display?glass:black,display?Lamp:Cabin);
        }
        for(float s:{-1.f,1.f}){
            line({s*.402f,.383f},{s*.218f,.383f},.009f,.059f,white);
            line({s*.404f,-.382f},{s*.28f,-.382f},.008f,.059f,vermilion);
        }
    }
    void number()const{
        // Stencilled race number with a slanted baseline and clipped corners.
        auto mark=[&](P p,P q,P r,P t,V tint){
            auto ink=[&](P a){return at({a.x+.22f*a.y,a.y+.032f},.012f);};
            b.quad(ink(p),ink(q),ink(r),ink(t),tint,Lamp);
        };
        for(int j=0;j<2;++j){
            const float x=-.392f+.052f*j;
            mark({x,-.208f},{x+.034f,-.208f},{x+.034f,.208f},{x,.208f},j?vermilion:rust);
        }
        mark({-.26f,.13f},{-.012f,.13f},{-.072f,.208f},{-.212f,.208f},white);
        mark({-.091f,.052f},{-.012f,.001f},{-.012f,.13f},{-.091f,.13f},white);
        mark({-.262f,-.086f},{-.178f,-.129f},{-.012f,.001f},{-.091f,.052f},white);
        mark({-.262f,-.208f},{-.011f,-.208f},{-.011f,-.129f},{-.178f,-.129f},white);
        mark({-.262f,-.208f},{-.178f,-.129f},{-.262f,-.086f},{-.262f,-.15f},white);
        mark({.027f,.13f},{.32f,.13f},{.32f,.208f},{.027f,.208f},vermilion);
        mark({.043f,-.208f},{.149f,-.208f},{.32f,.13f},{.212f,.13f},vermilion);
        for(int row=0;row<2;++row)for(int i=0;i<16;++i){
            const float x=-.391f+.049f*i,y=-.298f+.024f*row;
            line({x,y},{x+.047f,y},.022f,.009f,(i+row)%2?steel:black,Cabin);
        }
    }
    void course()const{
        // Project the flight course from above, with forward to the
        // right and port up. The smaller trace below shows elevation.
        constexpr float axis=.078f;
        constexpr V grid(.042f,.156f,.208f);
        for(int k=-4;k<=4;++k)line({.09f*k,-.188f},{.09f*k,.287f},.003f,.008f,grid);
        for(int k=-2;k<=2;++k)line({-.438f,axis+.1f*k},{.438f,axis+.1f*k},.003f,.009f,grid);
        line({-.435f,-.205f},{.435f,-.205f},.006f,.01f,steel);
        P a(-.43f,axis),profile(a.x,-.269f);
        for(const auto& gate:ShrikeSlalom::course){
            const P c(-.43f+.00012f*float(gate.z),axis+.0008f*float(gate.x));
            const P next(c.x,-.269f+.00032f*float(gate.y));
            auto curve=[&](float t){
                return P(glm::mix(a.x,c.x,t),glm::mix(a.y,c.y,t*t*(3-2*t)));
            };
            for(int k=0;k<12;++k)line(curve(k/12.f),curve((k+1)/12.f),.009f,.013f,ice);
            arc(c,.023f,.008f,18,.016f,&gate==&ShrikeSlalom::course.back()?vermilion:white);
            line({c.x-.009f,c.y},{c.x+.009f,c.y},.017f,.017f,vermilion);
            line(profile,next,.008f,.014f,vermilion);
            line({c.x,-.313f},{c.x,-.298f},.005f,.016f,white);
            a=c;
            profile=next;
        }
        b.tri(at({-.446f,axis-.022f},.016f),at({-.407f,axis},.016f),at({-.446f,axis+.022f},.016f),white,Lamp);
    }
    void service()const{
        // Captive cartridges sit in two combs with individual locking bands.
        for(int i=-3;i<=3;++i){
            const float x=.121f*i;
            const V body=i%2?steel:rust;
            auto p=[&](float y){return at({x,y},.029f);};
            b.tube(p(-.243f),p(.148f),.023f,body,Metal,10);
            b.cone(p(.148f),p(.197f),.023f,.014f,steel,Metal,10);
            b.tube(p(.197f),p(.252f),.014f,graphite,Cabin,8);
            b.tube(p(.187f),p(.207f),.018f,i%2?ice:vermilion,Lamp,8);
            for(float y:{-.214f,.102f})b.tube(p(y),p(y+.028f),.027f,black,Cabin,10);
            line({x-.026f,-.299f},{x+.026f,-.299f},.016f,.009f,i%2?ice:vermilion);
        }
        for(float y:{-.249f,.255f})b.box(at({0,y},.03f),{.027f,.018f,.427f},graphite,Cabin,.008f);
    }
    void coolers()const{
        for(float s:{-1.f,1.f}){
            const P center(s*.222f,0);
            arc(center,.18f,.024f,32,.02f,steel,Cabin);
            arc(center,.191f,.006f,32,.024f,ice);
            for(int i=0;i<12;++i){
                auto p=[&](float offset,float r,float d){
                    const float angle=i*.52359878f+offset;
                    return at(center+r*P(std::cos(angle),std::sin(angle)),d);
                };
                b.quad(p(0,.05f,.021f),p(.32f,.177f,.013f),p(.69f,.177f,.028f),p(.43f,.05f,.03f),steel,Metal);
            }
            b.tube(at(center,.006f),at(center,.036f),.055f,graphite,Cabin,16);
            arc(center,.039f,.007f,20,.038f,vermilion);
            for(int j=-1;j<=1;++j){
                const float y=j*.094f;
                line(center+P(-.181f,y),center+P(.181f,y),.011f,.044f,graphite,Cabin);
            }
        }
    }
};

inline void overhead(Builder& b,float s){
    // Taper both lamp rails into the canopy and follow the curved liner.
    // The lowest shoulder is 1.53 m high, above the freefall eye limit.
    for(int j=0;j<6;++j){
        const float z=station(j);
        const auto p=[&](float u,float t,float h=0.f){
            const float lon=z+t;
            const float x=u*(.658f-.31f*glm::smoothstep(.32f,2.83f,lon));
            return V(s*x,1.642f-.24f*x*x+h,lon);
        };
        auto panel=[&](float l,float r,float start,float end,float h,V tint,int mat=Cabin){
            const auto a=p(l,start,h),c=p(r,start,h),d=p(r,end,h),e=p(l,end,h);
            b.quad(a,s>0?c:e,d,s>0?e:c,tint,mat);
        };
        const float aft=j==0?-.37f:-.645f,fore=j==5?.50f:.645f;
        constexpr float bands[]={0,.31f,.39f,.86f,1};
        constexpr V tints[]={black,vermilion,graphite,black};
        auto top=[&](float u,float t){V v=p(u,t);v.y=1.75f;return v;};
        for(int i=0;i<4;++i){
            const float a=bands[i],c=bands[i+1];
            panel(a,c,aft,fore,0,tints[i]);
            for(float t:{aft,fore})
                b.quad(p(a,t),p(c,t),top(c,t),top(a,t),graphite,Cabin);
        }
        panel(.46f,.77f,aft+.104f,fore-.104f,-.009f,j==0?vermilion:white,Lamp);
        panel(.91f,.94f,aft+.054f,fore-.054f,-.004f,ice,Lamp);
        b.quad(p(1,aft),p(1,fore),top(1,fore),top(1,aft),graphite,Cabin);
    }
}
}

inline void OpenBays(std::vector<AstronautMesh::Vertex>& batch,int first,int& doors,int& ramp){
    // Retain the vertical ribs, grab rails and lower latches. The aft
    // refreshment shelf and emergency equipment occupy station zero.
    for(float s:{-1.f,1.f})for(int j=1;j<=4;++j){
        if(!detail::fitted(s,j))continue;
        const float centre=s*(ExplorerCabin::liningX-.044f),z=detail::station(j);
        const int delta=Wayfarer::CutShaft(batch,first,doors,
            {centre-.042f,.043f,z-.539f},{centre+.042f,.855f,z+.539f});
        doors+=delta;ramp+=delta;
    }
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    using namespace detail;
    for(float s:{-1.f,1.f}){
        for(int j=1;j<=4;++j){
            if(!fitted(s,j))continue;
            const Bay bay{b,s,station(j)};
            bay.frame(j==2);
            if(j==1)bay.service();
            else if(j==2 && s<0)bay.number();
            else if(j==2)bay.course();
            else bay.coolers();
        }
        overhead(b,s);
        for(int i=0;i<8;++i){
            const float z=-4.405f+.77f*i;
            // Stop the first stripe and all three chevrons forward of both
            // telescoping tracks. The aft panel shares the hatch threshold.
            const float aft=i==0?ExplorerCabin::sill+.16f:z-.35f;
            const auto p=[&](float x,float dz){
                return V(s*x,ExplorerCabin::deck+.019f,glm::mix(aft,z+.35f,.5f+dz/.70f));
            };
            b.quad(p(.619f,-.35f*s),p(.619f,.35f*s),p(.724f,.35f*s),p(.724f,-.35f*s),black,Cabin);
            for(int j=-1;j<=1;++j){
                const float a=.214f*j;
                const auto l=p(.63f,a-.082f),r=p(.713f,a-.03f),u=p(.713f,a+.082f),v=p(.63f,a+.03f);
                const V h(0,.002f,0);
                b.quad(l+h,(s>0?v:r)+h,u+h,(s>0?r:v)+h,i==0?ice:vermilion,Lamp);
            }
        }
    }
}
}
