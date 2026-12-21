#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"

namespace IbexCabin {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Cabin;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
constexpr V petrol(.022f,.095f,.122f),seal(.009f,.022f,.033f),bone(.84f,.821f,.741f);
constexpr V alloy(.42f,.51f,.52f),red(.98f,.094f,.026f),ice(.31f,.94f,1.16f);
constexpr V x(1,0,0),y(0,1,0),z(0,0,1);
constexpr auto bay=ExplorerCabin::ibexArchive;

// Drill samples are sliced from differently inclined beds. Each layer ends
// exactly at the next one's uneven edge, with a continuous cylindrical normal.
inline void core(Builder& b,int index){
    const V axis(1.231f,0,bay.z0+.240f+.286f*index);
    constexpr V sandstone(.646f,.337f,.147f),shale(.083f,.111f,.134f),quartz(.801f,.754f,.637f);
    constexpr V basalt(.149f,.138f,.146f),oxide(.497f,.119f,.055f),olivine(.178f,.286f,.155f);
    constexpr V strata[][8]={
        {shale,sandstone,quartz,sandstone,oxide,shale,basalt,shale},
        {basalt,olivine,basalt,shale,quartz,basalt,shale,olivine},
        {oxide,sandstone,oxide,quartz,oxide,sandstone,quartz,oxide},
        {quartz,shale,basalt,olivine,shale,basalt,shale,quartz},
        {sandstone,oxide,quartz,shale,sandstone,quartz,oxide,sandstone}
    };
    constexpr float levels[]={-.317f,-.163f,-.103f,.053f,.089f,.246f,.355f,.387f,.592f};
    constexpr int facets=16;
    for(int j=0;j<facets;++j){
        auto edge=[&](int i,int level,V tint){
            const V dir=Builder::circle(i,facets);
            const V normal(dir.x,0,-dir.y);
            // The slant tapers to zero at both compression collars.
            const float shift=(level==0 || level==8)?0.f:
                .061f*(dir.y*std::cos(index*1.67f)+dir.x*std::sin(index*1.67f))+
                .008f*std::sin(4.f*dir.x+dir.y*6.f+level*.51f);
            b.vertex(axis+.107f*normal+(levels[level]+shift)*y,normal,tint,Cabin);
        };
        for(int level=0;level<8;++level){
            const V tint=strata[index][level];
            edge(j,level,tint);edge(j+1,level,tint);edge(j+1,level+1,tint);
            edge(j,level,tint);edge(j+1,level+1,tint);edge(j,level+1,tint);
        }
    }
    for(float side:{-1.f,1.f}){
        auto at=[&](float r){return axis+(.138f+side*r)*y;};
        b.tube(at(.441f),at(.465f),.12f,alloy,Metal);
        b.cone(at(.465f),at(.494f),.12f,.135f,petrol,Cabin);
        b.tube(at(.494f),at(.557f),.135f,seal,Cabin);
        b.tube(at(.517f),at(.533f),.137f,index%2?bone:red,Cabin);
    }
}

// Five independent cartridges behind two transport bars. Their lower
// retention shoes share a drawer with the matching number of index ticks.
inline void archive(Builder& b){
    const float mid=bay.z0+.812f;
    b.box({1.246f,-.727f,mid},{.229f,.304f,.798f},petrol,Cabin,.043f);
    b.box({1.244f,-.415f,mid},{.202f,.023f,.744f},alloy,Metal,.012f);
    b.box({1.246f,.829f,mid},{.229f,.143f,.798f},bone,Cabin,.066f);
    b.box({1.013f,.843f,mid},{.011f,.058f,.704f},seal,Cabin,.01f);
    b.box({.998f,.845f,mid},{.006f,.013f,.657f},ice,Lamp);
    for(int i=0;i<5;++i){
        core(b,i);
        const V panel(1.012f,-.729f,bay.z0+.240f+.286f*i);
        b.box(panel,{.020f,.231f,.134f},bone,Cabin,.018f);
        b.box(panel-.024f*x+.059f*y,{.011f,.072f,.101f},seal,Cabin,.009f);
        b.box(panel-.041f*x+.092f*y,{.016f,.022f,.089f},alloy,Metal,.008f);
        for(int j=0;j<=i;++j)
            b.box(panel-.023f*x-.126f*y+(.036f*j-.018f*i)*z,{.004f,.041f,.009f},petrol,Cabin);
    }
    for(float s:{-1.f,1.f}){
        const V post(1.19f,.136f,mid+.776f*s);
        b.box(post,{.184f,.562f,.032f},bone,Cabin,.021f);
        const V grip(bay.x0+.027f,.136f+.293f*s,mid);
        b.tube(grip-.774f*z,grip+.774f*z,.023f,alloy,Metal,12);
        b.tube(grip-.195f*z,grip+.195f*z,.027f,red,Cabin,12);
        for(float end:{-1.f,1.f}){
            const V pad=grip+.772f*end*z;
            b.tube(pad,pad+.115f*x,.023f,seal,Cabin,12);
            b.tube(pad-.020f*x,pad+.008f*x,.016f,red,Cabin,10);
        }
    }
    // A raised range mark faces anyone climbing the ramp.
    const V badge(1.186f,.393f,bay.z0+.009f);
    b.tube(badge+.029f*z,badge,.143f,petrol,Cabin,24);
    b.tube(badge,badge-.006f*z,.126f,red,Cabin,24);
    const V p=badge-.007f*z;
    b.tri(p-.102f*x-.049f*y,p-.029f*x+.09f*y,p+.047f*x-.049f*y,bone,Cabin);
    b.tri(p+.063f*x-.049f*y,p+.021f*x+.028f*y,p+.038f*x+.058f*y,bone,Cabin);
    b.tri(p+.063f*x-.049f*y,p+.038f*x+.058f*y,p+.106f*x-.049f*y,bone,Cabin);
}

// Folded field transit. The three legs, azimuth table and paired trunnions
// support a short optical barrel stowed perpendicular to the aisle.
inline void transit(Builder& b){
    const V axis(1.231f,0,bay.z1-.426f);
    for(int i=0;i<3;++i){
        const V d=Builder::circle(i,3);
        const V radial(-d.x,0,d.y);
        auto leg=[&](float h){return axis+(.078f-.058f*h)*radial+h*y;};
        b.tube(leg(-.958f),leg(-.541f),.034f,alloy,Metal,10);
        b.tube(leg(-.565f),leg(.054f),.048f,red,Cabin,12);
        b.tube(leg(-.59f),leg(-.53f),.054f,seal,Cabin,12);
        b.cone(leg(-.976f),leg(-.889f),.018f,.047f,seal,Cabin,10);
        b.tube(leg(-.118f),leg(-.074f),.052f,bone,Cabin,12);
    }
    b.box(axis-.989f*y,{.225f,.049f,.294f},petrol,Cabin,.027f);
    b.box(axis-.433f*y+.18f*x,{.062f,.035f,.11f},alloy,Metal,.02f);
    b.tube(axis-.47f*y,axis-.396f*y,.16f,petrol,Cabin);
    b.box(axis-.434f*y-.16f*x,{.022f,.046f,.045f},bone,Cabin,.012f);
    b.cone(axis+.019f*y,axis+.099f*y,.134f,.205f,petrol,Cabin,24);
    b.tube(axis+.099f*y,axis+.149f*y,.205f,alloy,Metal,24);
    b.tube(axis+.149f*y,axis+.186f*y,.201f,seal,Cabin,24);
    b.box(axis+.207f*y,{.149f,.037f,.276f},bone,Cabin,.02f);
    const V pivot=axis+.479f*y;
    for(float side:{-1.f,1.f}){
        const V bearing=pivot+side*.223f*z;
        b.box(bearing-.126f*y,{.084f,.149f,.042f},bone,Cabin,.021f);
        b.tube(bearing-.085f*side*z,bearing+.066f*side*z,.105f,red,Cabin);
        b.tube(bearing+.066f*side*z,bearing+.102f*side*z,.077f,petrol,Cabin);
        b.tube(bearing+.102f*side*z,bearing+.109f*side*z,.04f,alloy,Metal,8);
    }
    auto at=[&](float depth){return pivot-depth*x;};
    b.tube(at(-.165f),at(.104f),.176f,bone,Cabin,24);
    b.cone(at(.104f),at(.168f),.176f,.149f,red,Cabin,24);
    b.tube(at(.168f),at(.211f),.149f,seal,Cabin,24);
    b.ring(at(.212f),x,.135f,.012f,alloy,Metal);
    b.oval(at(.209f),{.033f,.116f,.116f},{.014f,.155f,.239f},Metal);
    b.ring(at(.236f),x,.065f,.005f,petrol,Cabin);
    b.oval(at(.238f)+.047f*y-.036f*z,{.005f,.011f,.024f},ice,Lamp);
    // Rear docking pad and upper restraint tie the transit to the pressure rib.
    b.box(pivot+.19f*x,{.035f,.079f,.089f},petrol,Cabin,.018f);
    b.beam(pivot+.196f*x+.32f*y,pivot-.163f*x+.32f*y,.057f,.042f,bone,Cabin,.018f);
    b.tube(pivot+.17f*y,pivot+.284f*y,.041f,alloy,Metal);
}
}

inline void Append(Fleet::Builder& b){
    if(!b.detail)return;
    using namespace detail;
    const V support(1.497f,0,(bay.z0+bay.z1)*.5f);
    b.box(support,{.051f,1.024f,(bay.z1-bay.z0)*.5f},petrol,Cabin,.032f);
    archive(b);
    transit(b);
}
}
