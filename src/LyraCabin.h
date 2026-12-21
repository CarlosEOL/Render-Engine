#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include <cmath>

namespace LyraCabin {
namespace detail {
using V=glm::vec3;
using P=glm::vec2;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V pearl(.946f,.873f,.736f),tan(.714f,.372f,.154f),gold(.91f,.599f,.263f),
            ink(.017f,.034f,.051f),petrol(.017f,.126f,.154f),aqua(.078f,.549f,.52f),
            ice(.285f,.921f,.919f),honey(1.1f,.612f,.23f);
constexpr V x(1,0,0),up(0,1,0),z(0,0,1);
constexpr auto bed=ExplorerCabin::lyraDaybed,desk=ExplorerCabin::lyraConsole;
constexpr float deck=ExplorerCabin::deck;

// A rounded rectangular perimeter shared by the soft cushions, formed
// shells and inlays. Roll the normal continuously over each shoulder.
struct Band {float height,inset,rise,value=1;};
template<size_t N>
inline void mould(Builder& b,V base,P half,float radius,V colour,int material,
                  const Band (&profile)[N],V u=x,V v=-z){
    const V axis=glm::cross(u,v);
    int vertex=0;
    constexpr int steps=6;
    b.sweep<int(N)+1>(4*steps,int(N)+1,true,[&](auto& row,V){
        const int q=(vertex/steps)%4;
        const float a=(q+(vertex++%steps)/float(steps-1))*1.57079633f;
        const V radial=u*std::cos(a)+v*std::sin(a);
        const V centre=base+u*((q==0 || q==3?1.f:-1.f)*(half.x-radius))+
                           v*((q<2?1.f:-1.f)*(half.y-radius));
        row[0]={base+axis*profile[0].height,-axis,colour,0,float(material)};
        for(size_t i=0;i<N;++i){
            const auto& r=profile[i];
            const auto n=radial*std::sqrt(1-r.rise*r.rise)+axis*r.rise;
            row[i+1]={centre+radial*(radius-r.inset)+axis*r.height,n,colour*r.value,0,float(material)};
        }
        row[N+1]={base+axis*profile[N-1].height,axis,colour,0,float(material)};
    });
}

inline void rim(Builder& b,V base,P size,float corner,float height,V tint,int mat,V u=x,V v=-z){
    const float r=std::min({.011f,height*.3f,corner*.45f});
    mould(b,base,size,corner,tint,mat,
          {{0,r,-1,.66f},{r,0,0,.87f},{height-r,0,0},{height,r,1}},u,v);
}

inline void cushion(Builder& b,V base,P half,float h,V tint,V u=x,V v=-z){
    const float r=h*.67f;
    // Pull the seam in around the middle, leaving two softly filled rolls.
    mould(b,base,half,r,tint,Fleet::Leather,{
        {0,r*.51f,-1,.65f},{.08f*h,.18f*r,-.62f,.75f},{.24f*h,.04f*r,-.16f,.88f},
        {.42f*h,.06f*r,.19f,.83f},{.46f*h,.093f*r,0,.54f},{.50f*h,.021f*r,-.30f,.94f},
        {.63f*h,0,.04f},{.82f*h,.09f*r,.53f},{.95f*h,.32f*r,.91f},{h,.81f*r,1}},u,v);
}

// A framed relief of a ringed sun setting beyond island ridges. Recess the
// luminous layers behind a rolled brass reveal on the port pressure lining.
inline void landscape(Builder& b,float mid){
    const V backing(bed.x0+.006f,.118f,mid);
    const auto panel=[&](float offset,P half,float r,float h,V c,int m){
        rim(b,backing+x*offset,half,r,h,c,m,-z,up);
    };
    panel(0,{1.105f,.808f},.141f,.112f,petrol,Cabin);
    const float y=.302f;
    const V centre=backing+up*y;
    rim(b,centre+.11f*x,{1.024f,.403f},.152f,.019f,gold,Metal,-z,up);
    rim(b,centre+.128f*x,{1.006f,.385f},.134f,.009f,ink,Cabin,-z,up);
    rim(b,centre+.136f*x,{.971f,.352f},.116f,.004f,{.022f,.094f,.114f},Lamp,-z,up);
    auto p=[&](float u,float v,float d){return centre-z*u+up*v+x*(.140f+d);};
    const V sun=p(-.38f,.059f,.003f);
    b.tube(sun-.002f*x,sun,.178f,{.88f,.292f,.087f},Lamp,36);
    b.ring(sun,x,.204f,.004f,gold,Metal);
    for(int i=0;i<6;++i){
        const float h=.246f-.027f*i;
        b.quad(p(.21f,h,.002f),p(.78f-.06f*i,h,.002f),
               p(.78f-.06f*i,h+.004f,.002f),p(.21f,h+.004f,.002f),gold,Metal);
    }
    for(int layer=0;layer<3;++layer){
        const auto relief=[&](float s,bool ridge){
            const float crest=.058f*std::sin(7*s+2*layer)+.046f*std::sin(13*s+layer)
                             +.021f*std::sin(29*s+3*layer);
            return p(s,ridge?-.041f-.079f*layer+crest:-.329f,.009f+.003f*layer);
        };
        for(int i=0;i<56;++i){
            const float l=-.88f+i*.03125f,r=l+.03125f;
            const V c=layer==0?V(.116f,.344f,.347f):layer==1?V(.051f,.19f,.21f):V(.014f,.071f,.09f);
            b.quad(relief(l,false),relief(r,false),relief(r,true),relief(l,true),c,Lamp);
        }
    }
    b.box(centre+V(.133f,.435f,0),{.039f,.017f,.754f},gold,Metal,.007f);
    b.box(centre+V(.15f,.418f,0),{.019f,.004f,.718f},honey,Lamp);
}

inline void lounger(Builder& b){
    constexpr float cx=bed.x1-.354f,mid=(bed.z0+bed.z1)*.5f,half=(bed.z1-bed.z0)*.5f;
    auto part=[&](float h){return V(cx,deck+h,mid);};
    landscape(b,mid);
    rim(b,part(.006f),{.277f,half-.112f},.155f,.143f,ink,Cabin);
    rim(b,part(.147f),{.289f,half-.093f},.161f,.018f,ice,Lamp);
    mould(b,part(.16f),{.35f,half-.008f},.17f,pearl,Cabin,
          {{0,.056f,-1,.53f},{.018f,.024f,-.47f},{.105f,.003f,-.15f},{.156f,0,.12f},{.184f,.025f,1}});
    rim(b,part(.341f),{.332f,half-.026f},.149f,.015f,gold,Metal);
    cushion(b,part(.352f),{.329f,half-.033f},.154f,tan);
    // Saddle stitching follows the exposed seam on the aisle side.
    for(int i=0;i<44;++i){
        const float t=mid-.944f+.043f*i;
        b.box({cx+.327f,deck+.437f,t},{.002f,.002f,.011f},pearl,Fleet::Fabric);
    }
    for(int i=-1;i<=1;++i)
        cushion(b,{bed.x0+.116f,deck+.708f,mid+.696f*i},{.343f,.185f},.105f,petrol,-z,up);
    cushion(b,{cx+.044f,deck+.502f,bed.z1-.31f},{.241f,.203f},.132f,pearl);

    // Fit the woven throw over the mattress shoulder and down its front.
    constexpr P fold[]={{-.301f,.517f},{.24f,.517f},{.297f,.511f},{.322f,.493f},
                         {.337f,.461f},{.341f,.355f},{.353f,.319f},{.353f,.251f}};
    constexpr float selvage[]={0,.03f,.042f,.062f,.096f,.317f,.351f,.371f,.383f,.413f};
    const auto at=[&](P p,float t){return V(cx+p.x,deck+p.y,bed.z0+.199f+t);};
    for(size_t j=1;j<std::size(selvage);++j){
        const V c=j==2 || j==8?gold:j==4 || j==6?petrol:aqua;
        for(size_t k=1;k<std::size(fold);++k){
            const float a=selvage[j-1],d=selvage[j];
            b.quad(at(fold[k-1],a),at(fold[k-1],d),at(fold[k],d),at(fold[k],a),c,Fleet::Fabric);
        }
    }
}

inline void console(Builder& b){
    constexpr float mid=(desk.z0+desk.z1)*.5f,half=(desk.z1-desk.z0)*.5f;
    constexpr float cx=desk.x0+.177f;
    auto part=[&](float h){return V(cx,deck+h,mid);};
    rim(b,part(.006f),{.124f,half-.078f},.116f,.126f,ink,Cabin);
    rim(b,part(.127f),{.134f,half-.068f},.123f,.014f,honey,Lamp);
    rim(b,part(.139f),{.145f,half-.036f},.139f,.573f,petrol,Cabin);
    for(float s:{-1.f,1.f})for(int i=0;i<6;++i){
        const float a=i*.225f;
        const V p=part(.168f)+V(-.145f*std::cos(a),0,s*(half-.175f+.141f*std::sin(a)));
        b.tube(p,p+up*.51f,.009f,i?tan:gold,i?Fleet::Wood:Metal,8);
    }
    for(int i=0;i<2;++i){
        const V p=part(.288f+.266f*i)-.144f*x;
        rim(b,p,{.489f,.126f},.047f,.012f,pearl,Cabin,z,up);
        b.box(p+V(-.015f,.039f,0),{.008f,.026f,.157f},ink,Cabin,.006f);
        b.box(p+V(-.025f,.048f,0),{.008f,.01f,.129f},gold,Metal,.005f);
    }
    rim(b,part(.709f),{.173f,half-.01f},.152f,.023f,gold,Metal);
    rim(b,part(.729f),{.175f,half-.006f},.154f,.043f,pearl,Cabin);
    rim(b,part(.77f),{.147f,half-.036f},.126f,.008f,ink,Fleet::Wood);
    // Keep an armillary globe captive in its inclined meridian ring.
    const auto stand=part(.778f)-.384f*z;
    b.cone(stand,stand+.025f*up,.117f,.085f,gold,Metal,20);
    b.tube(stand+.024f*up,stand+.061f*up,.042f,petrol,Cabin,14);
    const auto centre=stand+.178f*up;
    b.ring(centre,x,.131f,.008f,gold,Metal);
    const V tilt(0,.91712f,.39861f);
    b.tube(centre-.131f*tilt,centre+.131f*tilt,.005f,gold,Metal,8);
    b.oval(centre,V(.096f),aqua,Fleet::Paint);
    b.ring(centre,tilt,.099f,.004f,ice,Lamp);
    for(float s:{-1.f,1.f})b.ring(centre+s*.049f*tilt,tilt,.084f,.0025f,gold,Metal);
    // Carry case with paired leather straps and seated brass clasps.
    const auto bag=part(.778f)+.203f*z;
    rim(b,bag,{.138f,.258f},.062f,.099f,tan,Fleet::Leather);
    rim(b,bag+.097f*up,{.139f,.259f},.064f,.009f,gold,Metal);
    cushion(b,bag+.105f*up,{.138f,.258f},.067f,tan);
    for(float s:{-1.f,1.f}){
        const auto p=bag+.156f*s*z;
        b.box(p+.173f*up,{.119f,.005f,.017f},petrol,Fleet::Leather);
        for(float dir:{-1.f,1.f}){
            const auto end=p+.139f*dir*x;
            b.beam(p+.118f*dir*x+.173f*up,end+.14f*up,.017f,.005f,petrol,Fleet::Leather);
            b.box(end+.074f*up,{.006f,.069f,.017f},petrol,Fleet::Leather);
        }
        b.box(p+V(-.147f,.101f,0),{.007f,.021f,.024f},gold,Metal,.003f);
    }
}
}

inline void Append(Fleet::Builder& b){
    detail::lounger(b);
    detail::console(b);
}
}
