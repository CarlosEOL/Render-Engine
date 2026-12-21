#pragma once
#include "LightFleetParts.h"
#include "CombatDeck.h"
#include "VigilCabin.h"
#include "VigilWing.h"

namespace VigilMesh {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
using LightFleetMesh::detail::Nav;
constexpr V basalt(.052f,.073f,.104f),navy(.083f,.145f,.224f),carbon(.018f,.031f,.05f);
constexpr V champagne(.818f,.611f,.323f),ceramic(.81f,.84f,.849f),titanium(.31f,.38f,.48f);
constexpr V amber(1.11f,.43f,.041f),ice(.21f,.87f,1.23f);

// Each cross section is a closed asymmetric foil, from a rounded leading
// edge to a thin trailing edge. The two surfaces join in a thruster pod.
inline void Plane(Builder& b,float s,bool upper){
    const int spans=b.detail?32:12;
    struct Chord {float depth,height;};
    constexpr Chord foil[]={{0,0},{.013f,.37f},{.05f,.646f},{.090f,.79f},{.115f,.844f},
        {.19f,.94f},{.31f,1},{.5f,.931f},{.64f,.791f},{.776f,.573f},{.813f,.503f},
        {.933f,.238f},{1,0},{.8f,-.37f},{.5f,-.683f},{.3f,-.773f},{.125f,-.66f},
        {.046f,-.48f},{.012f,-.256f},{0,0}};
    auto point=[&](int i,int j){
        const auto r=VigilWing::At(float(i)/spans,upper);
        return V(s*r.x,r.y+foil[j].height*r.half,glm::mix(r.front,r.rear,foil[j].depth));
    };
    for(int i=0;i<spans;++i){
        const int stripe=i*32/spans;
        for(int j=0;j<19;++j){
            const bool band=upper?(stripe==6 || stripe==25):(stripe==21 || stripe==23);
            const V tint=j>=12?basalt:j<2?carbon:j==2 || band?champagne:
                j==3?amber:j==9?carbon:j>=10?titanium:
                upper?(stripe<6 || stripe>25?basalt:ceramic):
                stripe>23 || (j>6 && stripe<21)?basalt:navy;
            const int u=s>0?i:i+1,v=s>0?i+1:i;
            b.quad(point(u,j),point(v,j),point(v,j+1),point(u,j+1),tint,j<2?Thermal:Enamel);
            // Root and tip close against the gun fairings and wing caps.
            if(i==0 || i==spans-1){
                const int k=i==0?0:spans;
                const auto mid=.5f*(point(k,0)+point(k,12));
                const bool reverse=(i==0)!=(s>0);
                b.tri(mid,point(k,j+int(reverse)),point(k,j+int(!reverse)),navy,Enamel);
            }
        }
        if(!b.detail)continue;
        const V lift(0,.013f,0);
        if(upper){
            // A recessed formation light follows the underside of the arch.
            if(i>1 && i<spans-2)
                b.tube(point(i,15)-lift,point(i+1,15)-lift,.029f,i%8?ice:titanium,Lamp,6);
        }else{
            if(i>6 && i<19){
                const auto a=point(i,7)+lift,c=point(i,8)+lift;
                b.beam(a,c,.086f,.017f,carbon,Thermal,.008f);
                b.beam(a+lift*1.8f,c+lift*1.8f,.039f,.011f,titanium,Metal);
            }
            if(i>4 && i<28)
                b.tube(point(i,10)+lift,point(i+1,10)+lift,.022f,
                       i%4==0?amber:carbon,i%4==0?Lamp:Thermal,6);
        }
    }
}

inline void Sponson(Builder& b,float s){
    // Keep the pulse emitter at the same datum used by the flight renderer.
    const auto muzzle=FighterMesh::Glow(s);
    const auto axis=[&](float z){return V(muzzle.x,muzzle.y,z);};
    Shell(b,s,{
        // Sweep the aft fairing away from the enlarged drive track.
        {-8.2f,5.14f,-.12f,.15f,.18f,titanium},{-7.9f,5.115f,-.11f,.31f,.39f,basalt},
        {-6.4f,5.04f,-.07f,.49f,.54f,navy},{-5.5f,4.979f,-.04f,.6f,.62f,champagne},
        {-5.24f,4.947f,-.03f,.61f,.63f,basalt},{-3.64f,4.68f,-.02f,.66f,.69f,basalt},
        {-1.06f,4.68f,-.09f,.63f,.65f,navy},{.54f,4.68f,-.17f,.50f,.54f,basalt},
        {1.66f,4.68f,-.26f,.33f,.34f,titanium}});
    const int sides=b.detail?20:10;
    b.cone(axis(1.54f),axis(2.29f),.3f,.198f,carbon,Thermal,sides);
    b.tube(axis(2.29f),axis(2.43f),.217f,champagne,Metal,sides);
    b.tube(axis(2.43f),axis(2.59f),.174f,titanium,Metal,sides);
    b.tube(axis(2.59f),muzzle,.128f,ice,Lamp,sides);
    if(b.detail)for(int i=0;i<6;++i){
        const auto d=Builder::circle(i,6);
        b.beam(axis(1.69f)+.284f*d,axis(2.28f)+.196f*d,.025f,.025f,titanium,Metal);
    }

    // Side outlets lie beyond the pod skin so the jets clear the wing.
    Shell(b,s,{
        {-11.f,14.02f,.44f,.055f,.053f,champagne},{-10.84f,14.04f,.44f,.27f,.24f,navy},
        {-10.52f,14.07f,.44f,.31f,.376f,navy},{-9.91f,14.08f,.44f,.32f,.433f,amber},
        {-9.76f,14.08f,.44f,.32f,.432f,navy},{-9.17f,14.07f,.44f,.32f,.39f,navy},
        {-8.55f,14.f,.44f,.29f,.33f,carbon},{-7.96f,13.91f,.44f,.128f,.13f,titanium}});
    b.tube({s*14.295f,.47f,-8.95f},{s*14.295f,.47f,-8.55f},.08f,Nav(s),Lamp,8);
}

inline void WingDrive(Builder& b,float side){
    using namespace VigilWing;
    const auto jet=ExplorerNozzles::vigilDrives[side>0];
    const auto axis=[&](float z){return V(jet.outlet.x,driveY,z);};
    const int n=b.detail?48:16;
    // Match the half-sector offset of both machined lips. Interpolate
    // longitudinal normals through the changing curvature of the fairing.
    const auto point=[&](int i){
        const float a=(i%n+.5f)*6.28318531f/n;
        return V(std::cos(a),std::sin(a),0);
    };
    for(int k=0;k<n;++k){
        const V p=point(k),q=point(k+1);
        const float y=(p.y+q.y)*.5f;
        constexpr int last=int(std::size(casing))-1;
        for(int i=0;i<last;++i){
            const bool hot=i<2;
            const V color=hot?(k%2?basalt:titanium):i==2?carbon:
                i==8?champagne:i==9?navy:y<-.29f?basalt:y>.62f?ceramic:navy;
            const auto emit=[&](int j,V d){
                const auto a=casing[std::max(0,j-1)],c=casing[std::min(last,j+1)];
                b.vertex(axis(casing[j].z)+d*casing[j].r,
                         glm::normalize(d+V(0,0,(a.r-c.r)/(c.z-a.z))),color,hot?Metal:Enamel);
            };
            emit(i,p);emit(i,q);emit(i+1,q);
            emit(i+1,q);emit(i+1,p);emit(i,p);
        }
    }
    // Insulated exhaust petals and a deeply recessed, throttle-lit throat.
    using ExplorerNozzles::detail::Shell;
    Shell(b.vertices,jet,n,{
        {1.36f,0,titanium},{1.298f,.018f,titanium},{1.244f,.018f,carbon},
        {1.213f,.036f,champagne},{driveRadius,0,basalt},{1.038f,-.14f,carbon},
        {.85f,-.43f,titanium},{.79f,-.5f,navy},{.71f,-.5f,champagne},
        {.6f,-.61f,carbon},{0,-.64f,ice,ExplorerNozzles::mainGlow}},true);
    const ExplorerNozzles::Jet inlet{axis(-.06f),{0,0,1},.77f};
    Shell(b.vertices,inlet,n,{
        {.93f,0,navy},{.874f,.04f,titanium},{.797f,.035f,champagne},
        {.755f,-.013f,titanium},{.719f,-.19f,carbon},{.72f,-.48f,basalt},
        {0,-.5f,carbon}});
    b.cone(axis(-.55f),axis(-.17f),.24f,.132f,titanium,Metal,n/2);
    b.cone(axis(-.17f),axis(-.026f),.132f,.018f,champagne,Metal,n/2);
    // The load path continues into the upper arch through a faired saddle.
    LightFleetMesh::detail::Shell(b,side,{
        {-7.57f,driveX,2.54f,.118f,.22f,basalt},{-7.18f,driveX,2.663f,.32f,.409f,navy},
        {-6.8f,driveX,2.677f,.39f,.43f,champagne},{-6.67f,driveX,2.677f,.402f,.43f,navy},
        {-5.94f,driveX,2.66f,.37f,.413f,titanium},{-5.32f,driveX,2.54f,.142f,.2f,navy}});
    if(!b.detail)return;
    // Twisted stationary inlet vanes remain behind the intake rim.
    for(int j=0;j<n;j+=3){
        const auto a=axis(-.41f)+.175f*point(j),c=axis(-.52f)+.202f*point(j+2);
        const auto d=axis(-.326f)+.721f*point(j+3),e=axis(-.49f)+.72f*point(j+5);
        b.quad(a,d,e,c,titanium,Metal);
        b.beam(a,d,.021f,.021f,champagne,Metal);
    }
    for(int j=0;j<n;j+=4){
        const V d=point(j);
        b.beam(axis(-9.39f)+1.505f*d,axis(-10.58f)+1.375f*d,.056f,.044f,carbon,Thermal);
        b.beam(axis(-8.58f)+1.566f*d,axis(-7.39f)+1.616f*d,.058f,.032f,titanium,Metal);
    }
    b.ring(axis(-8.59f),{0,0,1},1.56f,.036f,champagne,Metal);
    b.ring(axis(-1.28f),{0,0,1},1.215f,.026f,carbon,Thermal);
}

inline void Emitter(Builder& b){
    // The central lens steers the pulse optically. Its surface is the
    // muzzle in every permitted firing direction.
    const V centre=CombatDeck::emitter;
    const auto axis=[&](float y){return V(centre.x,y,centre.z);};
    const int sides=b.detail?32:12;
    b.cone(axis(1.98f),axis(2.14f),.704f,.658f,navy,Enamel,sides);
    b.cone(axis(2.14f),axis(2.19f),.658f,.583f,champagne,Metal,sides);
    b.cone(axis(2.19f),axis(2.34f),.584f,.31f,basalt,Enamel,sides);
    b.cone(axis(2.34f),axis(2.45f),.31f,.226f,titanium,Metal,sides);
    b.cone(axis(2.45f),axis(2.77f),.226f,.148f,navy,Enamel,sides);
    b.cone(axis(2.77f),axis(2.938f),.148f,.247f,carbon,Thermal,sides);
    b.cone(axis(2.938f),axis(3.069f),.247f,.226f,champagne,Metal,sides);
    if(b.detail){
        for(int i=0;i<12;++i){
            const V point=Builder::circle(i,12),d(point.x,0,point.y);
            b.beam(axis(2.212f)+.543f*d,axis(2.36f)+.30f*d,.021f,.027f,i%3?carbon:titanium,Metal);
            b.beam(axis(2.42f)+.235f*d,axis(2.767f)+.148f*d,.011f,.010f,i%3?carbon:ice,i%3?Thermal:Lamp);
        }
        b.ring(axis(2.949f),{0,1,0},.245f,.017f,ice,Lamp);
        b.ring(axis(3.059f),{0,1,0},.23f,.016f,basalt,Metal);
    }
    // Longitude seams and a level optical band wrap the actual sphere.
    const int rings=b.detail?16:8;
    b.sweep<16>(sides,rings,true,[&](auto& row,V p){
        for(int j=0;j<=rings;++j){
            const float a=3.14159265f*(j/float(rings)-.5f);
            const V n=j==0 || j==rings?V(0,j?1.f:-1.f,0):
                V(p.x*std::cos(a),std::sin(a),-p.y*std::cos(a));
            const V shade=glm::mix(V(.025f,.14f,.26f),V(.071f,.45f,.72f),.5f+.5f*n.y);
            const V color=j==rings/2?ice:std::abs(p.x*p.y)<.01f?champagne:shade;
            row[j]={centre+n*CombatDeck::lensRadius,n,color,0,float(Lamp)};
        }
    });
}

// The widened jambs carry heat shields between the boarding crew and
// the two drive bells. Keep both access pads and door tracks unobstructed.
inline void Stern(Builder& b,float s){
    const float x=1.954f*s;
    Shell(b,s,{
        {-5.15f,1.954f,.13f,.255f,.77f,carbon},
        {-5.125f,1.954f,.13f,.286f,.825f,champagne},
        {-5.092f,1.954f,.13f,.303f,.858f,navy},
        {-4.956f,1.954f,.13f,.375f,1.028f,basalt},
        {-4.862f,1.954f,.13f,.382f,1.105f,titanium}});
    if(!b.detail)return;
    for(int i=-5;i<=5;++i){
        const float h=.108f*i;
        const float radius=.234f*std::sqrt(1.f-h*h/.52f);
        b.beam({x-radius,.13f+h,-5.157f},{x+radius,.13f+h,-5.157f},
               .048f,.035f,i==0?champagne:titanium,Metal,.011f);
    }
    for(float t:{-1.f,1.f})
        b.tube({x-.088f,.13f+t*.647f,-5.16f},{x+.088f,.13f+t*.647f,-5.16f},.019f,
               t>0?ice:amber,Lamp,8);
}

inline void Body(Builder& b){
    // Low forebody carried below the clear windscreen. The shoulders pass
    // inboard of the two reverse thrusters on the engine nacelles.
    Shell(b,1,{
        {3.12f,0,-.61f,1.32f,.47f,basalt},{4.01f,0,-.54f,1.38f,.53f,navy},
        {5.07f,0,-.50f,1.22f,.51f,navy},{6.63f,0,-.47f,1.038f,.441f,navy},
        {8.34f,0,-.47f,.83f,.374f,basalt},{10.64f,0,-.44f,.589f,.275f,champagne},
        {10.94f,0,-.438f,.55f,.262f,basalt},{12.66f,0,-.41f,.317f,.174f,titanium},
        {13.94f,0,-.40f,.164f,.091f,carbon},{15.85f,0,-.39f,.067f,.058f,champagne},
        {16.f,0,-.39f,.037f,.029f,champagne}});
    // Keep the underside above the 1.726 m crown of the cabin liner.
    Shell(b,1,{
        {-4.86f,0,1.774f,.39f,.026f,basalt},{-4.44f,0,1.834f,1.01f,.089f,navy},
        {-3.19f,0,1.889f,1.25f,.138f,navy},{-1.73f,0,1.916f,1.38f,.166f,navy},
        {.44f,0,1.894f,1.31f,.146f,navy},{1.92f,0,1.84f,1.16f,.09f,champagne},
        {2.05f,0,1.835f,1.14f,.085f,basalt},{2.82f,0,1.783f,1.06f,.03f,basalt}});
    Emitter(b);
    constexpr float extra=CombatDeck::wingBay,brow=ExplorerMesh::escortBrow;
    for(float s:{-1.f,1.f}){
        // Follow the edge of the glazed canopy into the twin nose strakes.
        Shell(b,s,{
            {-2.9f,1.29f+extra,1.71f,.09f,.08f,navy},{-.92f,1.31f+extra,1.732f,.16f,.126f,navy},
            {1.92f,1.306f+extra,1.742f,.161f,.132f,champagne},{2.05f,1.304f+extra,1.74f,.16f,.128f,navy},
            {2.72f,1.30f+extra,1.733f,.153f,.121f,navy},{2.98f,1.306f+extra,1.696f,.126f,.114f,basalt},
            {3.88f,1.074f+brow,1.292f,.085f,.092f,basalt},{5.76f,.621f,.128f,.079f,.073f,navy},
            {6.19f,.535f,.019f,.127f,.058f,navy},{7.25f,.439f,-.076f,.143f,.047f,champagne},
            {7.44f,.421f,-.087f,.139f,.047f,basalt},{9.22f,.225f,-.135f,.061f,.016f,basalt}});
        Shell(b,s,{
            {1.56f,1.72f+extra,-.34f,.13f,.22f,carbon},{2.75f,1.89f+extra,-.39f,.34f,.52f,navy},
            {3.27f,1.87f+extra,-.45f,.44f,.49f,navy},{4.57f,1.44f+brow,-.45f,.60f,.46f,navy},
            {6.34f,1.12f,-.465f,.547f,.353f,champagne},{6.6f,1.087f,-.46f,.528f,.34f,basalt},
            {8.4f,.787f,-.45f,.404f,.247f,basalt},{10.67f,.466f,-.44f,.19f,.103f,carbon},
            {12.38f,.24f,-.42f,.08f,.059f,carbon}});
        Plane(b,s,false);
        Plane(b,s,true);
        WingDrive(b,s);
        Sponson(b,s);
        Stern(b,s);
        if(b.detail){
            for(int j=0;j<6;++j){
                const float z=-2.31f+j*.265f;
                // End the inboard vents outside the circular emitter foot.
                const float x=j==0?.30f:j==1?.57f:.755f;
                const float t=(x-.30f)/.62f;
                b.beam({s*x,2.066f-.045f*t,z-.19f*t},{s*.92f,2.021f,z-.19f},.052f,.043f,carbon,Thermal,.016f);
            }
            b.tube({s*(1.323f+extra),1.796f,2.96f},{s*(1.094f+brow),1.39f,3.88f},.023f,champagne,Metal,8);
            b.tube({s*(1.094f+brow),1.39f,3.88f},{s*.646f,.169f,5.76f},.023f,champagne,Metal,8);
            const float lamp=s*(1.815f+.74f*brow);
            b.cone({lamp,-.24f,4.72f},{lamp,-.24f,5.48f},.151f,.088f,carbon,Thermal,12);
            b.tube({lamp,-.24f,5.48f},{lamp,-.24f,5.495f},.063f,ice,Lamp,12);
        }
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Fleet::Builder b{batch,detailed};
    detail::Body(b);
    if(detailed)VigilCabin::Append(b);
    const auto first=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Escort,movingGear,false,ExplorerNozzles::vigilSideJets);
    using V=glm::vec3;
    for(auto i=first;i<size_t(ramp);++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=detail::champagne;
            else if(c.r>.79f)c=detail::navy;
            else if(c.r>.55f)c=detail::basalt;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=V(.18f,.235f,.29f);
            else if(c==V(.39f,.46f,.51f))c=V(.32f,.38f,.455f);
            else if(c==V(.16f,.23f,.28f))c=V(.075f,.11f,.155f);
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=detail::amber;
        }
    }
}
}
