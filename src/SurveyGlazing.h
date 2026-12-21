#pragma once
#include "WayfarerLift.h"
#include <array>

namespace SurveyGlazing {
using V=glm::vec3;
constexpr float aft=.50f,fore=2.70f,step=1.40f,highSill=.55f,sill=.13f,crown=1.43f;

// Both cabin liners, the cove lights and the outer armour must stop at
// the same aperture. The step keeps the aft cut clear of the intake bell.
inline void Open(std::vector<AstronautMesh::Vertex>& batch,int first,int& doors,int& ramp){
    for(float s:{-1.f,1.f}){
        auto cut=[&](float lo,float hi,float z){
            const int change=Wayfarer::CutShaft(batch,first,doors,
                {s*1.35f-.31f,lo,z},{s*1.35f+.31f,hi,fore});
            doors+=change;ramp+=change;
        };
        cut(highSill,crown,aft);
        cut(sill,highSill+.001f,step);
    }
}

// One compound-curved light per side. Axes u and v run aft to fore and
// sill to crown. The glass dips forward of the widest part of the engines.
inline void Append(Fleet::Builder& b,V trim,V stripe,V paint){
    constexpr V seal(.018f,.032f,.040f),glass(.016f,.086f,.136f);
    constexpr float centre=(aft+fore)*.5f;
    const int cols=b.detail?24:12,rows=b.detail?12:6;
    auto sixth=[](float x){return x*x*x*x*x*x;};
    for(float s:{-1.f,1.f}){
        auto pane=[&](float u,float v){
            const float z=centre+u*(1.015f-.081f*sixth(v));
            const float low=.247f+.402f*(1.f-glm::smoothstep(step,2.06f,z));
            const float y=glm::mix(low+.079f*sixth(u),1.351f-.089f*sixth(u),.5f+.5f*v);
            const float x=1.707f-.49f*(y-.76f)*(y-.76f)-.044f*(z-centre)*(z-centre);
            return V(s*x,y,z);
        };
        auto vertex=[&](V p){
            const auto n=glm::normalize(V(s,.98f*(p.y-.76f),.088f*(p.z-centre)));
            b.vertex(p,n,glass,ExplorerMesh::Windscreen);
        };
        for(int i=0;i<cols;++i){
            const float u=s*(2.f*i/cols-1.f),w=s*(2.f*(i+1)/cols-1.f);
            for(int j=0;j<rows;++j){
                const float v=2.f*j/rows-1.f,t=2.f*(j+1)/rows-1.f;
                const auto a=pane(u,v),c=pane(u,t),d=pane(w,t),e=pane(w,v);
                vertex(a);vertex(c);vertex(d);
                vertex(a);vertex(d);vertex(e);
            }
        }

        // Roll the rectangular shell cut into a rounded rubber seat.
        // The inboard return follows the vault while the outer flange
        // matches the armour slope. Both meet the exact glass vertices.
        auto rim=[&](float u,float v){
            const auto p=pane(u,v);
            const float z=centre+u*(fore-aft+.032f)*.5f;
            const float foot=sill-.019f+(highSill-sill)*(1.f-glm::smoothstep(1.10f,1.31f,z));
            const float y=glm::mix(foot,crown+.018f,.5f+.5f*v);
            const V skin(s*(1.651f-.42f*glm::max(0.f,y-1.12f)),y,z);
            const float h=glm::max(0.f,y-1.f);
            const V lining(s*(1.491f-1.93f*h*h),y,z);
            const V lip(s*.019f,0,0);
            return std::array<V,8>{lining,glm::mix(lining,p,.23f)-lip,
                glm::mix(lining,p,.31f)-lip,glm::mix(lining,p,.69f)-lip,
                p,glm::mix(skin,p,.68f)+lip,glm::mix(skin,p,.23f)+lip,skin};
        };
        auto edge=[&](float u,float v,float w,float t){
            const auto a=rim(u,v),c=rim(w,t);
            const V colors[]={trim,stripe,trim,seal,seal,paint,trim,seal};
            for(int k=0;k<8;++k){
                const int next=(k+1)%8;
                const int mat=k<4 || !next?ExplorerMesh::Cabin:ExplorerMesh::Enamel;
                if(s>0)b.quad(a[k],a[next],c[next],c[k],colors[k],mat);
                else b.quad(c[k],c[next],a[next],a[k],colors[k],mat);
            }
        };
        for(int i=0;i<cols;++i){
            const float u=2.f*i/cols-1.f,w=2.f*(i+1)/cols-1.f;
            edge(u,1,w,1);edge(w,-1,u,-1);
        }
        for(int j=0;j<rows;++j){
            const float v=2.f*j/rows-1.f,t=2.f*(j+1)/rows-1.f;
            edge(-1,v,-1,t);edge(1,t,1,v);
        }
    }
}
}
