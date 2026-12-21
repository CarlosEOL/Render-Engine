#pragma once
#include "LightFleetParts.h"
#include "Lyra.h"
#include "LyraCabin.h"

namespace LyraMesh {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
constexpr V pearl(.905f,.888f,.815f),jade(.026f,.174f,.177f),ink(.023f,.043f,.064f);
constexpr V brass(.84f,.52f,.225f),silver(.38f,.47f,.52f),aqua(.28f,1.09f,1.17f);

inline void Wing(Builder& b,float side){
    // The hottest edge is a rolled underlip. Behind it the pearl skin
    // wraps a dark thermal strip and a separate narrow elevon.
    struct Rib{float u,h;};
    constexpr Rib profile[]={{0,0},{.009f,.26f},{.032f,.5f},{.072f,.723f},{.091f,.779f},
        {.19f,.955f},{.31f,1},{.54f,.856f},{.68f,.65f},{.746f,.51f},{.77f,.46f},
        {.91f,.204f},{1,0},{.865f,-.19f},{.56f,-.48f},{.302f,-.594f},
        {.133f,-.508f},{.046f,-.342f},{.009f,-.17f},{0,0}};
    constexpr int end=int(std::size(Lyra::wing))-1,last=int(std::size(profile))-1;
    const auto at=[&](int i,int j){
        const auto a=Lyra::wing[i];
        return V(side*a.x,a.y+a.thickness*profile[j].h,glm::mix(a.front,a.aft,profile[j].u));
    };
    auto normal=[&](int i,int j){
        const V dx=at(std::min(i+1,end),j)-at(std::max(i-1,0),j);
        const V du=at(i,j==last?1:j+1)-at(i,j?j-1:last-1);
        return glm::normalize(side*glm::cross(dx,du));
    };
    V prev[last+1],next[last+1];
    for(int j=0;j<=last;++j)prev[j]=normal(0,j);
    for(int i=0;i<end;++i){
        for(int j=0;j<=last;++j)next[j]=normal(i+1,j);
        for(int j=0;j<last;++j){
            const V tint=j>=12?ink:j==3 || j==9?brass:j<3?jade:
                j>=10?jade:i>=12?jade:(i<5 && j>=7)?silver:pearl;
            const auto push=[&](bool outer,int k){
                b.vertex(at(i+outer,k),outer?next[k]:prev[k],tint,j>=12?Thermal:Enamel);
            };
            const bool reverse=side<0;
            push(reverse,j);push(!reverse,j);push(!reverse,j+1);
            push(!reverse,j+1);push(reverse,j+1);push(reverse,j);
            if(i==end-1 || !i){
                const int k=i?end:0;
                const bool flip=(i==0)!=(side>0);
                b.tri(.5f*(at(k,0)+at(k,12)),at(k,j+flip),at(k,j+!flip),silver,Metal);
            }
        }
        if(i>=11)b.tube(at(i,1),at(i+1,1),.033f,LightFleetMesh::detail::Nav(side),Lamp,7);
        if(b.detail && i>1 && i<9){
            const V lift(0,.012f,0);
            b.tube(at(i,10)+lift,at(i+1,10)+lift,.016f,ink,Thermal,6);
        }
        std::copy_n(next,last+1,prev);
    }
}

// Loft the double-curved deck, long nose and engine shoulders with shared
// normals along the section rings. Avoid crossbars over the pilot's horizon.
struct Frame {float z,x,y,w,h;};
template<size_t N>
inline void Skin(Builder& b,float side,const Frame (&frames)[N],V top,V bottom){
    const int count=b.detail?36:16;
    const auto at=[&](int k,V d){
        const auto f=frames[k];
        return V(side*f.x+f.w*d.x,f.y+f.h*d.y,f.z);
    };
    for(int i=0;i<count;++i){
        const auto p=Builder::circle(i,count),q=Builder::circle(i+1,count);
        const auto color=p.y+q.y<-.46f?bottom:top;
        for(int j=0;j<int(N)-1;++j){
            const auto push=[&](int k,V d){
                const auto f=frames[k];
                const V along=at(std::min(int(N)-1,k+1),d)-at(std::max(0,k-1),d);
                const V tangent(-f.w*d.y,f.h*d.x,0);
                b.vertex(at(k,d),glm::normalize(glm::cross(tangent,along)),color,Enamel);
            };
            push(j,p);push(j,q);push(j+1,q);
            push(j+1,q);push(j+1,p);push(j,p);
        }
        b.tri(at(0,{}),at(0,q),at(0,p),bottom,Thermal);
        b.tri(at(N-1,{}),at(N-1,p),at(N-1,q),bottom,Thermal);
    }
}

inline void Body(Builder& b){
    constexpr Frame deck[]={
        {-4.88f,0,1.76f,.52f,.082f},{-4.07f,0,1.876f,1.19f,.205f},
        {-2.78f,0,1.993f,1.37f,.349f},{-1.39f,0,2.038f,1.44f,.392f},
        {.25f,0,2.f,1.45f,.347f},{1.61f,0,1.902f,1.42f,.221f},
        {2.59f,0,1.813f,1.33f,.125f},{2.93f,0,1.78f,1.26f,.055f}};
    constexpr Frame fairing[]={
        {3.03f,0,-.655f,1.62f,.667f},{4.1f,0,-.58f,1.59f,.62f},
        {5.52f,0,-.52f,1.47f,.553f},{6.63f,0,-.45f,1.32f,.511f},
        {7.92f,0,-.425f,1.127f,.43f},{9.16f,0,-.4f,.865f,.35f},
        {10.11f,0,-.389f,.618f,.271f},{10.87f,0,-.358f,.361f,.154f},
        {11.12f,0,-.333f,.209f,.087f},{11.20f,0,-.33f,.074f,.037f}};
    constexpr Frame shoulder[]={
        {-4.72f,1.56f,1.04f,.156f,.224f},{-3.56f,1.594f,1.199f,.502f,.51f},
        {-1.39f,1.60f,1.32f,.635f,.625f},{.31f,1.561f,1.303f,.594f,.61f},
        {1.52f,1.531f,1.21f,.502f,.615f},{2.56f,1.46f,1.024f,.384f,.498f},
        {3.42f,1.35f,.68f,.228f,.291f},{4.52f,1.117f,.133f,.103f,.14f}};
    constexpr Frame chine[]={
        {1.63f,2.04f,-.14f,.638f,.88f},{2.66f,2.01f,-.228f,.562f,.663f},
        {3.29f,1.89f,-.238f,.479f,.582f},{4.58f,1.61f,-.282f,.415f,.459f},
        {5.74f,1.341f,-.312f,.314f,.319f},{7.04f,1.09f,-.316f,.225f,.229f},
        {8.59f,.84f,-.351f,.121f,.12f},{10.4f,.442f,-.38f,.037f,.046f}};
    Skin(b,1,deck,pearl,jade);
    Skin(b,1,fairing,pearl,ink);
    for(float s:{-1.f,1.f}){
        Wing(b,s);
        Skin(b,s,shoulder,jade,ink);
        Skin(b,s,chine,pearl,jade);
        const auto edge=[&](Frame a){return V(s*(a.x+a.w),a.y,a.z);};
        for(size_t i=1;i<std::size(chine);++i){
            const auto a=edge(chine[i-1]),c=edge(chine[i]);
            b.tube(a,c,.038f,i==4 || i==5?aqua:brass,i==4 || i==5?Lamp:Metal,8);
        }
        if(!b.detail)continue;
        // A louvred radiator lies in the shadow of the rear deck, between
        // the hatch header and the port and starboard manoeuvring jets.
        for(int i=0;i<9;++i){
            const float z=-3.44f+i*.161f;
            const float y=2.238f+.115f*(z+3.44f);
            b.beam({s*.22f,y,z},{s*.837f,y-.076f,z-.148f},.085f,.04f,ink,Thermal,.01f);
        }
        b.tube({s*1.322f,1.803f,2.93f},{s*1.083f,1.35f,3.88f},.03f,brass,Metal,8);
        b.tube({s*1.083f,1.35f,3.88f},{s*.615f,.15f,5.76f},.03f,brass,Metal,8);
    }
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Builder b{batch,detailed};
    Body(b);
    if(detailed)LyraCabin::Append(b);
    const int start=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Lyra,movingGear);
    for(int i=start;i<doors;++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(Enamel)){
            if(c.r>.8f && c.g<.4f)c=brass;
            else if(c.r>.79f)c=pearl;
            else if(c.r>.55f)c=jade;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=V(.805f,.787f,.72f);
            else if(c==V(.16f,.23f,.28f))c=jade;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=brass;
        }
    }
}
}
