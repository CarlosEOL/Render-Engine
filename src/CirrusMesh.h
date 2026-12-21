#pragma once
#include "LightFleetParts.h"
#include "Cirrus.h"
#include "CirrusCabin.h"
#include "SurveyGlazing.h"

namespace CirrusMesh {
using Fleet::Builder;
using V=glm::vec3;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::silver;
using LightFleetMesh::detail::steel;
inline constexpr V frost(.83f,.91f,.96f),ink(.041f,.047f,.16f),iris(.106f,.146f,.41f),
                   gold(1.f,.608f,.031f),ice(.25f,1.12f,1.32f);

// Closed foil sections. The rounded leading edge thickens ahead of the
// spar, then runs back into a shallow cambered trailing edge. Compute
// normals on the loft so the bent tip stays smooth across paint changes.
inline void Foil(Builder& b,float s,bool fin){
    const int span=b.detail?(fin?14:32):(fin?7:16);
    const int sides=b.detail?24:12;
    const auto point=[&](float t,float a){
        const float u=.5f*(1.f-std::cos(a));
        const float section=std::sin(a)*(1.18f-.76f*u);
        if(fin){
            const float x=3.72f+1.99f*t,y=1.11f+2.72f*t;
            const float z=glm::mix(-3.24f-4.91f*t,-6.14f-2.76f*t,u);
            const float offset=(.249f-.19f*t)*section;
            return V(s*(x-offset),y+.58f*offset,z);
        }
        const auto rib=Cirrus::At(t);
        return V(s*rib.x,rib.y+rib.thickness*(section+.47f*u*(1.f-u)),glm::mix(rib.front,rib.rear,u));
    };
    struct Node {V p,n;};
    const auto get=[&](int i,int j){
        const float t=float(i)/span,a=glm::two_pi<float>()*(j%sides)/sides;
        const auto across=point(t+.001f,a)-point(t-.001f,a);
        const auto around=point(t,a+.003f)-point(t,a-.003f);
        return Node{point(t,a),s*glm::normalize(glm::cross(across,around))};
    };
    Node row[2][24];
    for(int i=0;i<=span;++i){
        auto& next=row[i%2];
        for(int j=0;j<sides;++j)next[j]=get(i,j);
        if(i==0 || i==span){
            const auto cap=point(float(i)/span,glm::half_pi<float>())*.5f+
                           point(float(i)/span,-glm::half_pi<float>())*.5f;
            for(int j=0;j<sides;++j){
                const V p=next[j].p,q=next[(j+1)%sides].p;
                if((s>0)==(i==0))b.tri(cap,p,q,ink,Enamel);
                else b.tri(cap,q,p,ink,Enamel);
            }
        }
        if(!i)continue;
        const auto& last=row[(i-1)%2];
        for(int j=0;j<sides;++j){
            const int k=(j+1)%sides;
            const float t=(i-.5f)/span,c=2.f*std::min(j,sides-1-j)/sides;
            const bool leading=j==0 || k==0;
            const bool cuff=fin?(t>.67f && t<.81f):(t>.78f && t<.845f);
            const V colour=cuff?gold:leading?silver:t>.85f?ink:fin?(c<.35f?frost:iris):
                t<.14f?ink:c>.82f?iris:c>.66f?ink:frost;
            const int finish=leading && !cuff?Metal:Enamel;
            auto vertex=[&](Node n){b.vertex(n.p,n.n,colour,finish);};
            const auto p=s>0?next[j]:last[k],q=s>0?last[k]:next[j];
            vertex(last[j]);vertex(p);vertex(next[k]);
            vertex(last[j]);vertex(next[k]);vertex(q);
        }
    }
    if(fin)return;
    b.oval(Cirrus::Marker(s),{.046f,.074f,.182f},LightFleetMesh::detail::Nav(s),Lamp);
    if(!b.detail)return;
    for(int i=6;i<span-4;++i){
        // The hinge follows the local camber all the way to the tip cuff.
        const V rise(0,.007f,0);
        b.tube(point(float(i)/span,2.36f)+rise,point(float(i+1)/span,2.36f)+rise,.012f,graphite,Metal,6);
    }
}

inline void Probe(Builder& b,float s){
    const float x=Cirrus::sensorX,h=Cirrus::SensorY();
    auto p=[&](float z){return V(s*x,h,z);};
    // The paired outboard samplers meet undisturbed flow ahead of the
    // leading edge. The centreline probe supplies the reference pressure.
    Shell(b,s,{
        {-4.12f,x,h,.075f,.063f,ink},{-3.32f,x,h,.211f,.213f,iris},
        {-2.74f,x,h,.28f,.335f,frost},{-1.22f,x,h,.34f,.403f,ink},
        { .18f,x,h,.37f,.413f,gold},{ .53f,x,h,.35f,.393f,ink},
        {1.29f,x,h,.299f,.33f,iris},{1.69f,x,h,.222f,.227f,frost},
        {2.22f,x,h,.134f,.137f,gold},{2.45f,x,h,.102f,.101f,steel}});
    b.tube(p(2.43f),p(3.44f),.091f,silver,Metal,12);
    b.tube(p(3.43f),p(4.98f),.046f,gold,Enamel,10);
    if(!b.detail)return;
    for(float z:{3.12f,3.28f})b.tube(p(z),p(z+.058f),.095f,ink,Enamel);
    b.tube(p(4.73f),p(4.93f),.054f,graphite,Thermal);
    b.tube(p(4.93f),p(4.984f),.056f,ice,Lamp);
    b.tube(p(4.984f),p(5.01f),.022f,graphite,Thermal);
    for(float d:{-1.f,1.f}){
        const V y(0,.23f*d,0);
        b.tube(p(3.71f),p(3.52f)+y,.021f,silver,Metal,7);
        b.tube(p(3.52f)+y,p(3.92f)+y,.029f,graphite,Metal,7);
    }
}

inline void Airframe(Builder& b){
    for(float s:{-1.f,1.f}){
        // Aft booms feed the twin fins. Leave the two mains, the upward
        // jets and the transverse outlets below the wing completely open.
        Shell(b,s,{
            {-6.51f,3.91f,1.34f,.116f,.124f,gold},{-6.08f,3.87f,1.29f,.235f,.189f,ink},
            {-5.39f,3.8f,1.17f,.362f,.289f,iris},{-4.9f,3.74f,1.16f,.424f,.38f,ink},
            {-4.33f,3.63f,1.13f,.53f,.406f,frost},{-3.24f,3.55f,1.094f,.53f,.446f,ink},
            {-2.51f,3.48f,1.035f,.51f,.429f,gold},{-2.32f,3.42f,.987f,.461f,.386f,ink},
            {-1.21f,3.32f,.932f,.461f,.395f,iris},{.44f,3.22f,.91f,.356f,.326f,ink},
            {1.82f,3.12f,.85f,.202f,.217f,frost},{2.22f,3.09f,.8f,.092f,.096f,ink}});
        Foil(b,s,false);
        Foil(b,s,true);
        Probe(b,s);
    }
    Shell(b,1,{
        {-4.56f,0,1.596f,1.13f,.095f,ink},{-4.23f,0,1.64f,1.24f,.198f,gold},
        {-3.83f,0,1.739f,1.25f,.261f,ink},{-2.68f,0,1.785f,1.22f,.374f,iris},
        {-1.37f,0,1.788f,1.126f,.416f,ink},{-.13f,0,1.76f,1.048f,.362f,frost},
        {1.218f,0,1.655f,.924f,.236f,frost},{2.34f,0,1.55f,.74f,.098f,ink}});
    Shell(b,1,{
        {3.48f,0,-.872f,1.177f,.238f,ink},{4.6f,0,-.584f,1.208f,.415f,iris},
        {5.61f,0,-.46f,1.056f,.413f,frost},{6.22f,0,-.46f,.846f,.397f,gold},
        {6.51f,0,-.46f,.759f,.381f,ink},{7.32f,0,-.445f,.544f,.309f,ink},
        {7.89f,0,-.44f,.388f,.239f,iris},{8.36f,0,-.44f,.221f,.167f,silver},
        {8.88f,0,-.44f,.114f,.094f,graphite}});
    b.tube({0,-.44f,8.86f},{0,-.44f,10.28f},.069f,silver,Metal,12);
    b.tube({0,-.44f,10.27f},{0,-.44f,11.1f},.037f,gold,Enamel,10);
    if(!b.detail)return;
    // A protected pressure port and the two orthogonal flow vanes make
    // the reference boom identifiable against the long wing sensors.
    b.tube({0,-.44f,10.92f},{0,-.44f,11.04f},.048f,graphite,Thermal);
    b.tube({0,-.44f,11.04f},{0,-.44f,11.085f},.05f,ice,Lamp);
    for(V axis:{V(.225f,0,0),V(0,.225f,0)}){
        const V mast(0,-.44f,9.91f);
        b.tube(mast-axis,mast+axis,.02f,silver,Metal,8);
        for(float s:{-1.f,1.f}){
            const V pivot=mast+s*axis;
            b.beam(pivot,pivot-V(0,0,.33f),.051f,.041f,ink,Enamel,.012f);
        }
    }
    for(float s:{-1.f,1.f}){
        for(int i=0;i<5;++i){
            const float z=-1.905f+.192f*i;
            b.beam({s*.27f,2.2f,z},{s*.79f,2.13f,z-.13f},.053f,.03f,graphite,Thermal,.014f);
        }
        b.tube({s*.29f,-.46f,8.048f},{s*.234f,-.46f,8.41f},.042f,ice,Lamp,10);
    }
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Builder b{batch,detailed};
    Airframe(b);
    SurveyGlazing::Append(b,ink,gold,frost);
    if(detailed)CirrusCabin::Append(b);
    const int first=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Survey,movingGear);
    SurveyGlazing::Open(batch,first,doors,ramp);
    for(int i=first;i<ramp;++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(Enamel)){
            if(c.r>.8f && c.g<.4f)c=gold;
            else if(c.r>.79f)c=frost;
            else if(c.r>.55f)c=ink;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.16f,.23f,.28f))c=ink;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=gold;
        }
    }
}
}
