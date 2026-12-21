#pragma once
#include "Kingfisher.h"
#include "KingfisherCabin.h"
#include "SurveyGlazing.h"

namespace KingfisherMesh {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using LightFleetMesh::detail::Shell;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
constexpr V ink(.012f,.046f,.112f),marine(.025f,.185f,.31f),ice(.798f,.918f,.957f),
            coral(1.f,.211f,.036f),aqua(.15f,1.18f,1.34f),rubber(.021f,.031f,.044f),
            steel(.27f,.37f,.42f);

// Give adjacent strips identical normals, even where a paint stripe splits
// the vertices. Limit the tangent stencil at creases and leave end caps flat.
template<class Point>
inline void SkinQuad(Builder& b,const Point& p,unsigned i,unsigned j,unsigned last,
                     unsigned lo,unsigned hi,bool reverse,V tint,int finish,V crown=V(0)){
    auto emit=[&](unsigned u,unsigned v){
        V pos=p(u,v),along(0),across(0);
        if(u>0)along+=glm::normalize(pos-p(u-1,v));
        if(u<last)along+=glm::normalize(p(u+1,v)-pos);
        if(v>lo)across+=glm::normalize(pos-p(u,v-1));
        if(v<hi)across+=glm::normalize(p(u,v+1)-pos);
        if(v==0 && crown.x!=0)across=crown; // Mirrored float halves meet level.
        V n=glm::normalize(glm::cross(along,across));
        b.vertex(pos,reverse?-n:n,tint,finish);
    };
    emit(i-1,j);
    if(reverse)emit(i-1,j+1);else emit(i,j);
    emit(i,j+1);
    emit(i-1,j);emit(i,j+1);
    if(reverse)emit(i,j);else emit(i-1,j+1);
}

// Loft both sides of the double chine. The sharp knuckles low down meet
// at a fine keel, while the deck rolls over to a narrow instrument spine.
inline void Float(Builder& b,float s){
    using namespace Kingfisher;
    constexpr glm::vec2 section[]{
        {0,1},{.32f,.98f},{.42f,.96f},{.66f,.87f},{.85f,.73f},{.96f,.57f},
        {1,.38f},{1,.23f},{.98f,.18f},{.89f,-.14f},{.94f,-.21f},{.73f,-.34f},
        {.41f,-.69f},{.14f,-.94f},{0,-1}};
    for(float face:{-1.f,1.f}){
        auto p=[&](unsigned i,unsigned j){
            const auto& f=keel[i];
            return V(s*(f.x+face*section[j].x*f.w),f.y+section[j].y*f.h,f.z);
        };
        for(unsigned j=0;j+1<std::size(section);++j){
            for(unsigned i=1;i<std::size(keel);++i){
                const bool band=i==10 || i==14;
                V paint=j>=10?ink:j==9?steel:j==8?marine:j==7?coral:j>=5?ink:
                        band?coral:j==1?marine:j==0?ink:ice;
                const bool lit=j==7 && (i==3 || i==8 || i==12);
                const unsigned lo=j<7?0:j<11?j:11,hi=j<7?7:j<11?j+1:14;
                SkinQuad(b,p,i,j,unsigned(std::size(keel))-1,lo,hi,s*face<0,
                         lit?aqua:paint,lit?Lamp:j>=11?Thermal:Enamel,V(s*face,0,0));
            }
            for(unsigned k:{0u,unsigned(std::size(keel))-1}){
                V u=p(k,j),v=p(k,j+1);
                if(s*face*keel[k].z>0)std::swap(u,v);
                b.tri({s*keel[k].x,keel[k].y,keel[k].z},u,v,rubber,Thermal);
            }
        }
    }
    // A recessed maintenance coupling and a pair of white stern lights.
    const V stern(s*keel[0].x,keel[0].y,keel[0].z);
    b.cone(stern+V(0,0,.04f),stern-V(0,0,.054f),.227f,.187f,steel,Metal,16);
    b.tube(stern-V(0,0,.054f),stern-V(0,0,.057f),.145f,rubber,Thermal,16);
    for(float x:{-.071f,.071f}){
        const auto pin=stern+V(x,.016f,-.057f);
        b.tube(pin,pin-V(0,0,.016f),.043f,ice,Lamp,10);
    }
    // Separation between the two downward-looking arrays gives a wide
    // baseline. Keep the acoustic windows above the landing feet.
    Shell(b,s,{{-1.45f,5.26f,-1.59f,.06f,.08f,marine},{-.84f,5.26f,-1.70f,.27f,.32f,ink},
               {1.87f,5.26f,-1.73f,.30f,.33f,marine},{2.84f,5.26f,-1.66f,.16f,.19f,coral},
               {3.15f,5.26f,-1.59f,.04f,.06f,steel}});
    for(float z:{-.30f,.53f,1.36f}){
        const V c(s*5.26f,-2.09f,z);
        b.cone(c+V(0,.15f,0),c,.249f,.22f,steel,Metal,14);
        b.tube(c,c-V(0,.016f,0),.183f,marine,Enamel,14);
        b.tube(c-V(0,.016f,0),c-V(0,.021f,0),.098f,aqua,Lamp,12);
    }
    if(!b.detail)return;
    for(unsigned i=0;i<7;++i){
        const float z=6.84f+i*.216f;
        const float y=.919f-.0285f*(z-6.7f);
        b.beam({s*5.04f,y,z},{s*5.53f,y,z},.046f,.036f,steel,Metal,.013f);
    }
    for(unsigned i:{11u,12u}){
        const auto& f=keel[i];
        const V c(s*f.x,f.y+f.h,f.z);
        b.tube(c-V(0,.037f,0),c+V(0,.037f,0),.154f,steel,Metal,12);
        b.tube(c+V(0,.037f,0),c+V(0,.047f,0),.107f,marine,Enamel,12);
    }
}

// A cambered cross section shared by all three lifting surfaces. Stripes
// are part of the loft so the markings stay flush in distant views.
template<std::size_t N>
inline void Surface(Builder& b,float s,const Kingfisher::Foil (&ribs)[N],bool vertical=false){
    constexpr glm::vec2 profile[]{
        {0,0},{.045f,.13f},{.20f,.48f},{.23f,.54f},{.44f,.87f},{.64f,1},
        {.79f,.94f},{.90f,.74f},{.936f,.63f},{.977f,.40f},{1,0}};
    for(float side:{1.f,-1.f}){
        auto p=[&](unsigned i,unsigned j){
            const auto& f=ribs[i];
            const auto uv=profile[j];
            float offset=side*uv.y*f.thickness;
            if(!vertical && side<0)offset*=.69f;
            return V(s*(f.x+(vertical?offset:0)),f.y+(vertical?0:offset),glm::mix(f.aft,f.fore,uv.x));
        };
        for(unsigned j=0;j+1<std::size(profile);++j){
            for(unsigned i=1;i<N;++i){
                const auto stripe=N-i;
                V tint=j==0?rubber:j==1?marine:j==2?ink:j>=9?steel:j==8?marine:
                       stripe==2?coral:stripe==1?ink:vertical?ink:ice;
                if(vertical && j>=3 && j<=7 && stripe==3)tint=ice;
                if(!vertical && j==7)tint=coral;
                if(!vertical && j==3)tint=side>0?marine:ink;
                SkinQuad(b,p,i,j,unsigned(N)-1,0,unsigned(std::size(profile))-1,
                         (side*s<0)==vertical,tint,j==0?Thermal:Enamel);
            }
            for(unsigned i:{0u,unsigned(N-1)}){
                V a=p(i,j),c=p(i,j+1);
                if(((side*s>0)!=vertical)!=(i!=0))std::swap(a,c);
                const auto& f=ribs[i];
                b.tri({s*f.x,f.y,(f.aft+f.fore)*.5f},a,c,marine,Enamel);
            }
        }
    }
}

inline void Wing(Builder& b,float s){
    Surface(b,s,Kingfisher::wing);
    Surface(b,s,Kingfisher::plane);
    Surface(b,s,Kingfisher::fin,true);
    // Low teardrop fairings over the aileron servos, tapering behind
    // the trailing edge. Keep the outer pair inboard of the tip jets.
    for(int index:{5,7}){
        const auto& r=Kingfisher::wing[index];
        const float z=r.aft,x=r.x,y=r.y;
        Shell(b,s,{{z-.63f,x,y,.021f,.034f,coral},{z-.44f,x,y,.093f,.084f,ink},
                   {z+.15f,x,y+.04f,.16f,.14f,marine},{z+.75f,x,y+.09f,.19f,.18f,ice},
                   {z+1.51f,x,y+.11f,.104f,.12f,ice},{z+1.82f,x,y+.09f,.043f,.06f,steel}});
    }
    Shell(b,s,{{-9.05f,16.5f,1.13f,.091f,.081f,ink},{-8.48f,16.5f,1.13f,.31f,.24f,coral},
               {-7.94f,16.5f,1.13f,.50f,.42f,ink},{-5.97f,16.5f,1.13f,.50f,.42f,ice},
               {-5.31f,16.5f,1.13f,.37f,.31f,coral},{-4.91f,16.5f,1.13f,.15f,.14f,marine}});
    b.cone({s*16.5f,1.13f,-4.93f},{s*16.5f,1.13f,-4.70f},.15f,.075f,
           LightFleetMesh::detail::Nav(s),Lamp,12);
    b.tube({s*8.22f,4.16f,-10.71f},{s*8.22f,4.16f,-9.94f},.04f,aqua,Lamp,8);
    // Fair the wing hinge into the outboard hull. Pair of small slots for
    // rejecting instrument heat on the low-pressure side of the aerofoil.
    Shell(b,s,{{-5.87f,5.38f,.57f,.09f,.12f,ink},{-3.46f,5.30f,.86f,.58f,.48f,marine},
               {-.53f,5.29f,1.02f,.64f,.51f,marine},{1.46f,5.28f,1.05f,.52f,.40f,ice},
               {2.91f,5.27f,.94f,.33f,.26f,coral},{4.73f,5.26f,.89f,.06f,.07f,ink}});
    if(!b.detail)return;
    for(float u:{-.24f,.24f})for(int i=0;i<8;++i){
        const float z=-.48f+.205f*i;
        b.box({s*(5.29f+u),1.533f-(z+.48f)*.04f,z},{.137f,.038f,.047f},rubber,Thermal,.023f);
    }
}

inline void Bow(Builder& b){
    // Blend the flight computer's dorsal housing into the crown.
    Shell(b,1,{{-4.34f,0,1.775f,.13f,.024f,ink},{-3.22f,0,1.82f,.37f,.07f,marine},
               {-.95f,0,1.854f,.41f,.106f,ink},{.16f,0,1.83f,.30f,.08f,coral},
               {.54f,0,1.82f,.26f,.072f,marine},{2.63f,0,1.771f,.08f,.024f,ice}});
    Shell(b,1,{{3.26f,0,-.57f,1.57f,.54f,ink},{4.48f,0,-.51f,1.43f,.50f,ice},
               {5.76f,0,-.42f,1.13f,.44f,marine},{6.17f,0,-.42f,1.03f,.42f,ice},
               {7.98f,0,-.44f,.66f,.34f,coral},{8.26f,0,-.44f,.59f,.32f,ink},
               {9.65f,0,-.41f,.21f,.16f,aqua},{10,0,-.4f,.068f,.065f,marine}});
    for(float s:{-1.f,1.f}){
        Shell(b,s,{{2.5f,1.53f,-.42f,.17f,.28f,marine},{3.7f,1.45f,-.41f,.65f,.61f,ice},
                   {5.29f,1.26f,-.36f,.57f,.49f,marine},{6.21f,1.12f,-.36f,.5f,.35f,ink},
                   {7.91f,.64f,-.38f,.17f,.17f,coral},{8.34f,.48f,-.39f,.04f,.05f,ink}});
        Shell(b,s,{{-4.73f,1.22f,1.61f,.12f,.08f,ink},{-3.34f,1.22f,1.68f,.21f,.20f,marine},
                   {1.62f,1.22f,1.68f,.20f,.19f,coral},{2.68f,1.24f,1.67f,.15f,.15f,ice},
                   {3.84f,1.07f,1.34f,.09f,.09f,marine},{5.76f,.62f,.13f,.06f,.06f,ink}});
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Fleet::Builder b{batch,detailed};
    for(float s:{-1.f,1.f}){
        detail::Float(b,s);
        detail::Wing(b,s);
    }
    detail::Bow(b);
    SurveyGlazing::Append(b,detail::marine,detail::coral,detail::ice);
    if(detailed)KingfisherCabin::Append(b);
    const int first=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Survey,movingGear,false,ExplorerNozzles::kingfisherSideJets);
    SurveyGlazing::Open(batch,first,doors,ramp);
    if(detailed)KingfisherCabin::Fit(batch,first,doors,ramp);
    for(int i=first;i<ramp;++i){
        auto& vertex=batch[i];
        if(vertex.material!=float(ExplorerMesh::Enamel))continue;
        auto& c=vertex.color;
        if(c.r>.8f && c.g<.4f)c=detail::coral;
        else if(c.r>.79f)c=detail::ice;
        else if(c.r>.55f)c=detail::ink;
    }
}
}
