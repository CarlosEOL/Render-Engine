#pragma once
#include "LightFleetParts.h"
#include "NacreCabin.h"
#include "NacreWing.h"
#include "SurveyGlazing.h"

namespace NacreMesh {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::Nav;
constexpr V pearl(.86f,.891f,.822f),sage(.56f,.667f,.581f),jade(.019f,.245f,.202f);
constexpr V basalt(.029f,.058f,.071f),copper(.82f,.427f,.156f),mint(.41f,1.15f,.83f);
constexpr V glass(.028f,.118f,.175f),cell(.028f,.116f,.196f),silicon(.055f,.188f,.231f);

// A continuous cambered section, including the back of the solar laminate.
// The shell and the inlaid cells share vertices along both curved rails.
inline void Foil(Builder& b,float s,bool rim,bool forward=false){
    struct Edge {float u,lift;};
    constexpr Edge section[]={{0,0},{.011f,.49f},{.039f,.81f},{.081f,.955f},
        {.11f,1},{.155f,1},{.169f,.885f},{.188f,.885f},{.408f,.874f},{.64f,.806f},
        {.805f,.694f},{.823f,.686f},{.835f,.79f},{.87f,.744f},{.963f,.434f},
        {1,0},{.95f,-.34f},{.76f,-.576f},{.34f,-.77f},{.142f,-.76f},{.036f,-.58f},{0,0}};
    const int count=rim?(b.detail?96:28):(b.detail?24:8);
    const auto at=[&](int i){
        const float t=float(i)/count;
        return rim?NacreWing::Rim(t):NacreWing::Spar(t,forward);
    };
    auto a=at(0);
    for(int i=0;i<count;++i){
        const auto c=at(i+1);
        auto point=[&](const NacreWing::Section& r,int k){
            return r.point(section[k].u,section[k].lift)*V(s,1,1);
        };
        const bool reverse=rim==(s>0);
        const bool band=rim?(i*24/count==2 || i*24/count==16):i*8/count==5;
        for(int j=0;j+1<int(std::size(section));++j){
            const bool array=rim && j>=7 && j<=9;
            const auto top=array?((i/3+j)%2?cell:silicon):j==5 || j==11?basalt:
                j==6 || j==10?copper:j>=7 && j<=9?(band?copper:jade):
                j==2 || j==13?jade:band?copper:pearl;
            const auto colour=j<2 || j>=19 || j==15?basalt:j>=16?(j==17?jade:sage):
                rim && i>=count*3/4 && j>10?basalt:top;
            const auto p=point(a,j),q=point(c,j),r=point(c,j+1),t=point(a,j+1);
            b.quad(p,reverse?t:q,r,reverse?q:t,colour,array || j<2?Thermal:Enamel);
            // The two outer halves meet at the bow. Close their free ends.
            if(i==0 || (!rim && i+1==count)){
                const auto& end=i==0?a:c;
                const auto centre=end.point(.5f,0)*V(s,1,1);
                const bool flip=reverse==(i==0);
                b.tri(centre,point(end,j+int(flip)),point(end,j+int(!flip)),jade,Enamel);
            }
        }
        if(b.detail && rim){
            // Thin bus bars follow the curvature of the solar cells. Stand
            // them off the skin instead of stacking coplanar decals.
            const V dy(0,.009f,0);
            for(int k=7;k<10;++k){
                auto p=point(a,k)+dy,q=point(a,k+1)+dy;
                const auto shift=glm::normalize(point(c,k)-point(a,k))*(i%4?.009f:.033f);
                b.quad(p-shift,q-shift,q+shift,p+shift,i%4?silicon:copper,Metal);
                if(k>7){
                    const auto v=point(c,k)+dy;
                    const auto off=glm::normalize(q-p)*.013f;
                    b.quad(p-off,p+off,v+off,v-off,sage,Metal);
                }
            }
            if(i%8<6 && i<count*3/4)b.tube(point(a,13)+dy,point(c,13)+dy,.021f,mint,Lamp,5);
        }
        a=c;
    }
}

inline void Outrigger(Builder& b,float s){
    // Long radiator pods cradle the roots of the swept supports. The
    // inboard margins keep the lift bells and dorsal nozzles unobstructed.
    Shell(b,s,{
        {-8.12f,5.14f,1.06f,.21f,.18f,jade},{-7.71f,5.16f,1.03f,.48f,.38f,copper},
        {-7.49f,5.16f,1.02f,.54f,.43f,jade},{-5.85f,5.11f,.86f,.78f,.59f,pearl},
        {-4.51f,4.98f,.67f,.98f,.705f,pearl},{-3.35f,4.88f,.51f,1.12f,.78f,jade},
        {-2.99f,4.85f,.48f,1.14f,.79f,pearl},{-1.19f,4.81f,.27f,1.20f,.905f,pearl},
        {1.87f,4.84f,.19f,1.10f,.84f,pearl},{3.44f,4.96f,.15f,.944f,.74f,jade},
        {3.87f,5.03f,.15f,.83f,.63f,copper},{4.03f,5.06f,.15f,.79f,.59f,pearl},
        {5.22f,5.19f,.16f,.55f,.395f,jade},{5.84f,5.25f,.165f,.25f,.21f,basalt},
        {6.03f,5.26f,.17f,.124f,.104f,mint}});
    const V axis(s*5.14f,1.06f,-8.12f);
    b.tube(axis,axis-V(0,0,.018f),.11f,mint,Lamp,12);
    if(!b.detail)return;
    for(int i=0;i<16;++i){
        const float z=-2.74f+.353f*i;
        const float y=1.175f-(z+1.19f)*.053f;
        b.beam({s*4.43f,y+.017f,z},{s*5.28f,y+.038f,z-.23f},.112f,.047f,basalt,Thermal,.026f);
        b.beam({s*4.59f,y+.061f,z},{s*5.18f,y+.082f,z-.164f},.032f,.012f,i%5?jade:mint,i%5?Metal:Lamp);
    }
}

inline void Bow(Builder& b){
    Shell(b,1,{
        {3.19f,0,-.62f,1.49f,.53f,pearl},{4.23f,0,-.558f,1.62f,.531f,pearl},
        {5.61f,0,-.43f,1.24f,.43f,jade},{5.9f,0,-.42f,1.15f,.42f,pearl},
        {7.34f,0,-.425f,.64f,.35f,jade},{8.17f,0,-.47f,.39f,.247f,copper},
        {8.31f,0,-.47f,.36f,.226f,basalt},{8.96f,0,-.468f,.167f,.124f,mint},
        {9.05f,0,-.467f,.092f,.068f,glass}});
    for(float s:{-1.f,1.f}){
        Shell(b,s,{
            {2.36f,1.651f,-.36f,.23f,.34f,jade},{3.15f,1.69f,-.39f,.462f,.595f,pearl},
            {4.07f,1.545f,-.308f,.604f,.498f,pearl},{5.19f,1.206f,-.29f,.61f,.418f,jade},
            {5.4f,1.158f,-.3f,.602f,.391f,pearl},{6.5f,.809f,-.321f,.47f,.267f,pearl},
            {7.34f,.546f,-.367f,.213f,.134f,jade},{7.68f,.449f,-.388f,.062f,.045f,copper}});
        Shell(b,s,{
            {-4.69f,1.28f,1.688f,.126f,.099f,jade},{-3.19f,1.29f,1.72f,.204f,.177f,pearl},
            {1.4f,1.31f,1.721f,.19f,.158f,pearl},{2.8f,1.319f,1.70f,.139f,.134f,jade},
            {3.88f,1.079f,1.31f,.071f,.084f,copper},{5.76f,.618f,.131f,.066f,.068f,pearl}});
    }
}

inline void Atrium(Builder& b){
    constexpr float start=-3.48f,end=1.70f;
    const int n=b.detail?18:8;
    for(float s:{-1.f,1.f}){
        b.box({s*.511f,1.752f,-.89f},{.05f,.091f,2.654f},jade,Enamel,.018f);
        b.box({s*.478f,1.654f,-.89f},{.014f,.011f,2.609f},mint,Lamp);
    }
    auto pane=[&](int k,float z){
        const float u=2.f*k/n-1;
        return V(.486f*u,1.768f+.287f*(1-u*u),z);
    };
    for(int i=0;i<n;++i){
        for(int j=0;j<=3;++j){
            const float z=glm::mix(start,end,float(j)/3);
            const auto a=pane(i,z),c=pane(i+1,z);
            b.tube(a,c,j==0 || j==3?.066f:.032f,j==0 || j==3?jade:copper,Metal,8);
            if(j==3)continue;
            const float next=glm::mix(start,end,float(j+1)/3);
            b.quad(a,pane(i,next),pane(i+1,next),c,glass,ExplorerMesh::Windscreen);
        }
        // The two end arches close against the pressure roof.
        for(float z:{start,end}){
            auto a=pane(i,z),c=pane(i+1,z);
            if(z==end)std::swap(a,c);
            b.quad(a,c,{c.x,1.67f,z},{a.x,1.67f,z},jade,Enamel);
        }
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Fleet::Builder b{batch,detailed};
    for(float s:{-1.f,1.f}){
        detail::Foil(b,s,true);
        detail::Foil(b,s,false,true);
        detail::Foil(b,s,false,false);
        detail::Outrigger(b,s);
        b.tube({s*17.998f,.808f,1.68f},{s*17.998f,.732f,2.32f},.063f,
               LightFleetMesh::detail::Nav(s),AstronautMesh::Lamp,10);
        // Aft formation markers on the two free ends of the solar wing.
        const auto edge=NacreWing::Rim(0);
        for(float u:{.26f,.45f,.64f}){
            const auto p=edge.point(u,0)*glm::vec3(s,1,1);
            b.tube(p,p-glm::vec3(s*.048f,0,0),.076f,detail::mint,AstronautMesh::Lamp,8);
        }
    }
    detail::Bow(b);
    detail::Atrium(b);
    SurveyGlazing::Append(b,detail::jade,detail::copper,detail::pearl);
    if(detailed)NacreCabin::Append(b);
    const int first=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Survey,movingGear,false,ExplorerNozzles::nacreSideJets);
    SurveyGlazing::Open(batch,first,doors,ramp);
    const int delta=Wayfarer::CutShaft(batch,first,doors,{-.51f,1.59f,-3.48f},{.51f,2.12f,1.70f});
    doors+=delta;ramp+=delta;
    if(detailed)NacreCabin::OpenBays(batch,first,doors,ramp);
    using V=glm::vec3;
    for(int i=first;i<ramp;++i){
        auto& vertex=batch[i];
        auto& c=vertex.color;
        if(vertex.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=detail::copper;
            else if(c.r>.79f)c=detail::pearl;
            else if(c.r>.55f)c=detail::jade;
        }else if(vertex.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=detail::pearl;
            else if(c==V(.39f,.46f,.51f))c=detail::sage;
            else if(c==V(.16f,.23f,.28f))c=V(.035f,.165f,.141f);
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=detail::copper;
        }
    }
}
}
