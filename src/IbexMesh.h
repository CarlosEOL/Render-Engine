#pragma once
#include "LightFleetParts.h"
#include "Ibex.h"
#include "IbexCabin.h"
#include <glm/gtc/constants.hpp>

namespace IbexMesh {
using Fleet::Builder;
using V=glm::vec3;
using AstronautMesh::Lamp;
using AstronautMesh::Metal;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::graphite;
using LightFleetMesh::detail::silver;
using LightFleetMesh::detail::steel;
inline constexpr V petrol(.018f,.115f,.161f),inlet(.037f,.216f,.292f),bone(.92f,.89f,.79f),
                   vermilion(1.f,.105f,.022f),ice(.29f,1.06f,1.47f);

// A section travels along the spar or keel. Use the surface tangents
// for both sides of every paint boundary, including the angular seam.
template<class Point,class Paint>
void Surface(Builder& b,float winding,int span,Point point,Paint paint){
    struct Node {V p,n;};
    Node row[2][24];
    const int sides=b.detail?24:12;
    const float step=glm::two_pi<float>()/sides;
    for(int i=0;i<=span;++i){
        auto& next=row[i%2];
        const float t=float(i)/span;
        for(int j=0;j<sides;++j){
            const float a=j*step;
            const auto tangent=point(t+.001f,a)-point(t-.001f,a);
            const auto around=point(t,a+.003f)-point(t,a-.003f);
            next[j]={point(t,a),winding*glm::normalize(glm::cross(tangent,around))};
        }
        if(i==0 || i==span){
            const V hub=(next[0].p+next[sides/2].p)*.5f;
            for(int j=0;j<sides;++j){
                const V p=next[j].p,q=next[(j+1)%sides].p;
                if((winding>0)==(i==0))b.tri(hub,p,q,steel,Metal);
                else b.tri(hub,q,p,steel,Metal);
            }
        }
        if(i==0)continue;
        const auto& last=row[(i-1)%2];
        for(int j=0;j<sides;++j){
            const int k=(j+1)%sides;
            const V tint=paint((i-.5f)/span,(j+.5f)*step);
            auto emit=[&](Node v){b.vertex(v.p,v.n,tint,Enamel);};
            emit(last[j]);emit(winding>0?next[j]:last[k]);emit(next[k]);
            emit(last[j]);emit(next[k]);emit(winding>0?last[k]:next[j]);
        }
    }
}

inline void Shoulders(Builder& b,float s){
    for(bool front:{false,true}){
        const auto point=[&](float t,float a){
            const auto r=Ibex::Shoulder(t,front);
            const float u=.5f*(1-std::cos(a));
            const float foil=std::sin(a)*(1.18f-.76f*u)+.40f*u*(1-u);
            return V(s*r.x,r.y+r.thickness*foil,glm::mix(r.lead,r.trail,u));
        };
        const int span=b.detail?20:10;
        Surface(b,s,span,point,[&](float t,float a){
            const float c=std::cos(a);
            if(c<-.77f)return graphite;
            if(t>.51f && t<.64f)return vermilion;
            if(c>.95f)return steel;
            if(t>.66f || t<.17f)return petrol;
            return front || c>.28f?bone:inlet;
        });
        if(!b.detail)continue;
        // Flaperon hinge follows the changing camber, clear of both
        // nacelles. The two sides of the wing meet at the welded yoke.
        for(int j=4;j<16;++j){
            const V rise(0,.006f,0);
            b.tube(point(j*.05f,2.37f)+rise,point((j+1)*.05f,2.37f)+rise,.014f,graphite,Metal,6);
        }
    }
    // Aft of the lift cells, canted fins offer a long yaw lever arm
    // without obstructing the main bells or the deployed boarding ramp.
    Surface(b,s,b.detail?16:8,[s](float t,float a){
        const float u=.5f*(1-std::cos(a));
        const float foil=std::sin(a)*(1.22f-.87f*u);
        const float x=7.36f+.92f*t-(.21f-.165f*t)*foil;
        const float z=glm::mix(-4.56f-3.53f*t-.62f*t*(1-t),-6.85f-2.15f*t,u);
        return V(s*x,.66f+2.49f*t,z);
    },[](float t,float a){
        if(t>.8f)return vermilion;
        if(t>.59f || std::cos(a)>.72f)return bone;
        return std::cos(a)<-.7f?graphite:petrol;
    });
}

inline void Sponson(Builder& b,float s){
    const auto point=[s](float t,float a){
        const float z=-7.f+13.92f*t;
        const float bow=glm::smoothstep(3.5f,6.92f,z),tail=glm::smoothstep(4.3f,7.f,-z);
        const float w=1.49f-.38f*(z*z/49.f)-1.06f*bow-.9f*tail;
        const float h=1.04f-.915f*bow-.79f*tail;
        return V(s*(Ibex::axis-.9f*bow+w*std::cos(a)),.17f+.46f*tail-.09f*bow+h*std::sin(a),z);
    };
    Surface(b,-s,b.detail?38:19,point,[](float t,float a){
        const float y=std::sin(a);
        if(y<-.7f)return graphite;
        if((t>.797f && t<.877f) || (t>.12f && t<.18f))return vermilion;
        if(t>.904f || t<.12f)return petrol;
        if(y>.94f || (y>-.3f && y<0))return inlet;
        if(y>.42f && (t<.39f || t>.61f))return bone;
        return petrol;
    });
    b.oval(Ibex::Marker(s),{.072f,.082f,.16f},LightFleetMesh::detail::Nav(s),Lamp);
    if(!b.detail)return;
    // Armoured conduits run between the two lift regulators, flanking
    // a common heat exchanger. Keep the pair of side jets unobstructed.
    for(float d:{-1.f,1.f}){
        const float x=s*(Ibex::axis+d*.48f);
        b.beam({x,1.142f,-2.6f},{x,1.142f,2.6f},.061f,.048f,silver,Metal,.026f);
        b.beam({x,1.184f,-.65f},{x,1.184f,.65f},.034f,.011f,ice,Lamp);
    }
    for(int j=-6;j<=6;++j){
        const float z=.28f*j;
        b.beam({s*(Ibex::axis-.34f),1.2f,z},{s*(Ibex::axis+.34f),1.2f,z},
               .096f,.054f,j%4?graphite:steel,Metal,.025f);
    }
}

inline void LiftCell(Builder& b,ExplorerNozzles::Jet jet){
    using ExplorerNozzles::detail::Shell;
    const int sides=b.detail?32:12;
    // Heat shield, rolled lip, throat. The core lights up with commanded
    // lift and the flight renderer emits from this exact exit circle.
    Shell(b.vertices,jet,sides,{
        {.99f,-1.11f,petrol},{.96f,-.63f,steel},{.924f,-.46f,graphite,Thermal},
        {.871f,-.376f,vermilion,Enamel},{.8f,-.33f,steel},{.78f,-.27f,graphite},
        {.69f,-.205f,silver},{.717f,-.048f,steel},{.69f,0,graphite},
        {jet.radius,0,silver},{.42f,-.154f,graphite,Thermal},{.37f,-.19f,petrol},
        {0,-.208f,{.45f,.85f,1.26f},ExplorerNozzles::liftGlow}},true);
    const ExplorerNozzles::Jet regulator{{jet.outlet.x,1.22f,jet.outlet.z},{0,1,0},.73f};
    Shell(b.vertices,regulator,sides,{
        {.94f,-.56f,steel},{.908f,-.194f,petrol,Enamel},{.815f,-.036f,bone,Enamel},
        {.722f,.024f,bone,Enamel},{.665f,.024f,graphite},{.615f,.047f,silver},
        {.545f,.048f,petrol,Enamel},{.528f,.037f,ice,Lamp},{.43f,.023f,graphite},
        {.32f,.086f,inlet,Enamel},{0,.112f,petrol,Enamel}});
}

inline void Probe(Builder& b){
    using ExplorerNozzles::detail::Shell;
    // The forefoot fairing stays under the observation blister. Its
    // outboard cheeks leave the existing forward projectors clear.
    Surface(b,-1,b.detail?28:14,[](float t,float a){
        const float tip=glm::smoothstep(.69f,1.f,t),keel=glm::smoothstep(.14f,.59f,t);
        const float w=1.29f-.35f*keel-.78f*tip;
        const float h=.428f-.094f*keel-.24f*tip;
        return V(w*std::cos(a),-.61f+.064f*keel+h*std::sin(a),3.75f+6.22f*t);
    },[](float t,float a){
        const float y=std::sin(a);
        if(t>.886f && t<.94f)return vermilion;
        if(t>.94f || y<-.76f)return graphite;
        if(y>.95f)return inlet;
        return y>.41f?bone:petrol;
    });
    const int sides=b.detail?32:12;
    const ExplorerNozzles::Jet gimbal{{0,-1.05f,8.12f},{0,-1,0},.63f};
    Shell(b.vertices,gimbal,sides,{
        {.72f,-.48f,steel},{.696f,-.198f,graphite},{.66f,-.134f,bone,Enamel},
        {.60f,-.092f,vermilion,Enamel},{.61f,-.04f,steel},{.585f,.012f,graphite},
        {.54f,.04f,silver},{0,.04f,petrol,Enamel}});
    auto optic=[&](float x,float z,float r){
        const ExplorerNozzles::Jet aperture{{x,-1.09f,z},{0,-1,0},r};
        Shell(b.vertices,aperture,b.detail?20:8,{
            {r,-.025f,steel},{r,.089f,graphite},{r*.89f,.125f,silver},
            {r*.76f,.107f,graphite},{r*.72f,.077f,ice,Lamp},{r*.67f,.082f,petrol},
            {r*.45f,.119f,inlet},{0,.131f,{.015f,.048f,.064f}}});
    };
    optic(0,8.24f,.33f);
    for(float s:{-1.f,1.f}){
        optic(s*.267f,7.843f,.144f);
        b.tube({s*.079f,-.546f,9.87f},{s*.079f,-.546f,10.f},.042f,ice,Lamp,10);
    }
}

inline void Crown(Builder& b){
    const auto point=[](float t,float a){
        const float arch=4*t*(1-t);
        return V((.48f+.84f*arch)*std::cos(a),1.755f+.074f*arch+
                 (.077f+.129f*arch)*std::sin(a),-4.36f+6.4f*t);
    };
    Surface(b,-1,b.detail?22:11,point,[](float t,float a){
        if(t>.117f && t<.217f)return vermilion;
        return std::sin(a)>.88f?petrol:bone;
    });
    if(!b.detail)return;
    for(float s:{-1.f,1.f}){
        for(int j=0;j<8;++j){
            const float t=.271f+.034f*j;
            b.beam(point(t,glm::half_pi<float>()+.10f*s),point(t-.041f,glm::half_pi<float>()+.48f*s),
                   .052f,.036f,steel,Metal,.016f);
        }
    }
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Builder b{batch,detailed};
    for(float s:{-1.f,1.f}){
        Sponson(b,s);
        Shoulders(b,s);
    }
    for(const auto& jet:ExplorerNozzles::ibexLift)LiftCell(b,jet);
    Probe(b);
    Crown(b);
    if(detailed)IbexCabin::Append(b);
    ExplorerSeats::Append(batch,detailed,true,0);
    const auto start=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Kite,movingGear,false,ExplorerNozzles::ibexSideJets);
    for(auto i=start;i<std::size_t(ramp);++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(Enamel)){
            if(c.r>.8f && c.g<.4f)c=vermilion;
            else if(c.r>.79f)c=bone;
            else if(c.r>.55f)c=petrol;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=bone;
            else if(c==V(.16f,.23f,.28f))c=petrol;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=vermilion;
        }
    }
}
}
