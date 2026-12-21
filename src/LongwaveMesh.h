#pragma once
#include "Longwave.h"
#include "LongwaveCabin.h"
#include "WayfarerLoft.h"
#include "VehicleBuilder.h"

namespace LongwaveMesh {
using Fleet::V;
using Fleet::Builder;
using Fleet::Paint;
using Fleet::Light;
using Fleet::Metal;
constexpr V up(0,1,0),ahead(0,0,1);
constexpr V ink(.022f,.041f,.065f),shadow(.015f,.021f,.033f),slate(.081f,.135f,.179f);
constexpr V teal(.018f,.321f,.358f),aqua(.22f,1.19f,1.31f),warm(1.34f,.611f,.19f);
constexpr V porcelain(.893f,.904f,.844f),copper(.84f,.31f,.074f),alloy(.45f,.536f,.598f);

// Elliptical sections lofted along the load path. Interpolate the normals
// across the paint boundaries so the inlays do not crease the spar.
template<size_t N>
inline void Spar(Builder& b,float s,const std::array<Longwave::Section,N>& rows,bool outboard){
    using Row=Longwave::Section;
    const int slices=b.detail?6:2,steps=int(N-1)*slices,n=b.detail?40:20;
    auto station=[&](int k){
        const int i=std::min(k/slices,int(N)-2);
        const float t=float(k-i*slices)/slices;
        auto f=[&](auto member){return Wayfarer::Loft(rows,i,t,member);};
        return Row{glm::mix(rows[i].z,rows[i+1].z,t),f(&Row::inner),f(&Row::outer),f(&Row::low),f(&Row::high)};
    };
    auto point=[&](Row row,V q){
        return V(s*glm::mix(row.inner,row.outer,.5f+.5f*q.x),
                 glm::mix(row.low,row.high,.5f+.5f*q.y),row.z);
    };
    struct Sample {V p,normal;};
    std::array<Sample,40> prev{},next{};
    for(int k=0;k<=steps;++k){
        const Row row=station(k),a=station(std::max(k-1,0)),c=station(std::min(k+1,steps));
        for(int j=0;j<n;++j){
            const V q=Builder::circle(j,n);
            const V tangent(-s*q.y*(row.outer-row.inner),q.x*(row.high-row.low),0);
            next[j]={point(row,q),s*glm::normalize(glm::cross(tangent,point(c,q)-point(a,q)))};
        }
        for(int j=0;j<n;++j){
            const int l=(j+1)%n;
            const auto& p=next[j];
            const auto& q=next[l];
            if(!k || k==steps){
                const bool reverse=(k==0)==(s>0);
                b.tri(point(row,V(0)),reverse?q.p:p.p,reverse?p.p:q.p,slate,Metal);
            }
            if(!k)continue;
            const int band=j*40/n;
            const bool spine=band>=8 && band<12;
            const bool lamp=band==0 && k%8<6;
            const bool thermal=band>=24 && band<36;
            const bool hoop=(k==3*slices || k==(outboard?7:5)*slices);
            const V shade=lamp?aqua:hoop?copper:thermal?ink:spine?(k%3==0?slate:shadow):
                band==7 || band==12?copper:band<3 || band>=37?slate:
                band>=16 && band<22?ink:(outboard || row.inner<0?porcelain:teal);
            auto emit=[&](const Sample& v){b.vertex(v.p,v.normal,shade,lamp?Light:spine || thermal?Metal:Paint);};
            const int x=s>0?j:l,y=s>0?l:j;
            emit(prev[x]);emit(prev[y]);emit(next[y]);emit(next[y]);emit(next[x]);emit(prev[x]);
        }
        prev=next;
    }
}

// The reflector follows y=r^2/(4f). The feed sits at f on three tapered
// struts. A separate, ribbed backing closes the shell under the petals.
inline void Dish(Builder& b,float s){
    using namespace Longwave;
    const V base(s*offset,0,fore);
    auto hub=[&](float y){return base+up*y;};
    const int n=b.detail?72:36;
    auto radial=[&](int i){
        const V v=Builder::circle(i,n);
        return V(v.x,0,-v.y);
    };
    auto point=[&](int i,float r,float h=0.f){return hub(Surface(r)+h)+r*radial(i);};
    const float focus=vertex+focal;
    b.cone(hub(2.4f),hub(4.8f),5.42f,4.05f,ink,Metal,n/2);
    b.cone(hub(4.78f),hub(5.22f),4.2f,4.19f,copper,Metal,n/2);
    b.cone(hub(5.22f),hub(vertex+.13f),4.22f,1.93f,slate,Metal,n/2);
    b.ring(hub(vertex+.14f),up,1.52f,.098f,teal,Metal);
    const int rings=b.detail?10:5;
    for(int i=0;i<n;++i){
        const auto next=i+1;
        const int panel=i*36/n;
        for(int j=0;j<rings;++j){
            const float r=1.94f+(aperture-1.94f)*j/rings;
            const float edge=1.94f+(aperture-1.94f)*(j+1)/rings;
            const float gap=b.detail?.061f:0;
            const V tint=glm::mix(alloy,porcelain,.29f+.071f*((panel*3+j*5)%7));
            const V a=point(i,r),c=point(i,edge-gap),d=point(next,edge-gap),e=point(next,r);
            b.quad(a,c,d,e,tint,Metal);
            if(b.detail)b.quad(c,point(i,edge),point(next,edge),d,j==rings-1?copper:slate,Metal);
            b.quad(point(next,r,-.5f),point(next,edge,-.5f),point(i,edge,-.5f),point(i,r,-.5f),
                   panel%3==0?slate:ink,Metal);
            if(b.detail && i%4==0){
                b.tube(a+.036f*up,point(i,edge,.036f),.048f,slate,Metal,5);
                b.tube(point(i,r,-.59f),point(i,edge,-.59f),.17f,teal,Paint,6);
            }
        }
        auto rim=[&](float a,float c,V tint,int mat){
            b.quad(point(i,aperture,a),point(i,aperture,c),point(next,aperture,c),
                   point(next,aperture,a),tint,mat);
        };
        rim(0,-.15f,panel%3==0?aqua:ink,panel%3==0?Light:Metal);
        rim(-.15f,-.5f,copper,Metal);
        const V a=point(i,14.61f,.055f),c=point(next,14.61f,.055f);
        b.quad(a,point(i,14.94f,.055f),point(next,14.94f,.055f),c,panel%6?teal:porcelain,Paint);
    }
    for(int k=0;k<3;++k){
        const int index=k*n/3+(s>0?0:n/2);
        const V anchor=point(index,13.56f),tip=hub(focus)+radial(index)*.78f;
        b.cone(anchor,tip,.24f,.11f,slate,Metal,8);
        b.cone(anchor,glm::mix(anchor,tip,.13f),.355f,.29f,copper,Metal,8);
        if(b.detail){
            const V brace=glm::mix(anchor,tip,.44f);
            b.tube(brace,point(index+2,13.54f),.062f,alloy,Metal,6);
            b.tube(brace,point(index-2,13.54f),.062f,alloy,Metal,6);
        }
    }
    b.cone(hub(focus-.12f),hub(focus+.48f),1.15f,.95f,copper,Metal,18);
    b.cone(hub(focus+.48f),hub(roof-.15f),.93f,.48f,ink,Metal,18);
    b.tube(hub(roof-.15f),hub(roof),.43f,warm,Light,12);
}

inline void Cooler(Builder& b){
    Spar(b,1,Longwave::shield,false);
    const V base(0,12,-34);
    const int n=b.detail?48:24;
    b.cone(base,base+up*1.48f,7.77f,6.72f,ink,Metal,n);
    b.tube(base+up*1.48f,base+up*1.71f,6.79f,copper,Metal,n);
    b.cone(base+up*1.71f,base+up*1.94f,6.7f,6.4f,slate,Metal,n);
    b.ring(base+up*1.94f,up,4.09f,.086f,aqua,Light);
    b.cone(base+up*1.94f,base+up*2.73f,3.77f,2.83f,teal,Paint,n);
    b.cone(base+up*2.73f,base+up*3.26f,2.83f,1.13f,porcelain,Paint,n);
    b.tube(base+up*3.26f,base+up*3.36f,1.f,ink,Metal,n);
    b.ring(base+up*3.36f,up,.71f,.049f,warm,Light);
    if(b.detail)for(int i=0;i<36;++i){
        auto p=[&](float r,float angle,float height){
            const float a=(i+angle)*glm::two_pi<float>()/36;
            return base+V(r*std::cos(a),height,-r*std::sin(a));
        };
        const V a=p(4.5f,0,1.94f),c=p(6.32f,.8f,1.94f);
        const V d=p(6.32f,1.68f,2.44f),e=p(4.5f,.85f,2.23f);
        b.quad(a,c,d,e,i%6?alloy:copper,Metal);
        b.quad(e,d,d-.51f*up,e-.29f*up,ink,Metal);
    }
}

inline void Append(Builder& b,size_t first){
    for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        if(v.material!=float(ExplorerMesh::Enamel) && v.material!=float(Paint))continue;
        auto& col=v.color;
        if(col.x>.5f && col.x>1.6f*col.y)col=copper;
        else if(col.x>.46f && col.y>.44f && col.z>.42f)
            col=col.x>.73f?porcelain:teal;
        else if(col.z>1.7f*col.x)col=ink;
    }
    LongwaveCabin::Append(b,first);
    Cooler(b);
    for(float s:{-1.f,1.f}){
        Spar(b,s,Longwave::spars,true);
        Spar(b,s,Longwave::braces,false);
        Dish(b,s);
        // Keep all four collars clear of the vertical manoeuvring jets.
        for(float z:{-37.f,-21.f}){
            const V root(s*21,6.09f,z),join(35.f*s,6.45f,z);
            b.cone(root,join,2.18f,1.71f,slate,Metal,20);
            for(float t:{.27f,.56f,.71f})
                b.tube(glm::mix(root,join,t),glm::mix(root,join,t+.04f),2.29f-.47f*t,
                       t>.6f?teal:copper,Paint,20);
            for(float edge:{-1.f,1.f})
                b.tube(root+edge*2.46f*ahead,join+edge*2.24f*ahead,.39f,porcelain,Paint);
        }
        // Anchor the trailing edge on the outboard drive casing.
        b.cone({29.7f*s,1.52f,-48.44f},{29.42f*s,5.3f,-46.3f},1.69f,1.42f,slate,Metal);
        b.tube({29.55f*s,3.04f,-47.58f},{29.54f*s,3.43f,-47.36f},1.63f,copper,Metal);
    }
}
}
