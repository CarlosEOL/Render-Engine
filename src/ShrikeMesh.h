#pragma once
#include "LightFleetParts.h"
#include "ShrikeCabin.h"

namespace ShrikeMesh {
namespace detail {
using V=glm::vec3;
using Fleet::Builder;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using LightFleetMesh::detail::Shell;
constexpr V carbon(.018f,.025f,.039f),graphite(.055f,.071f,.092f),gunmetal(.19f,.232f,.26f);
constexpr V flame(1.06f,.122f,.024f),oxide(.52f,.046f,.014f),chalk(.875f,.876f,.81f);
constexpr V ice(.21f,.76f,1.26f);

// Three surfaces share a cambered foil section. Map the same profile onto
// the swept mainplane, low canard and outward-canted tail in local metres.
enum class Foil { Main, Canard, Tail };
inline void Surface(Builder& b,float sign,Foil part){
    const bool tail=part==Foil::Tail,main=part==Foil::Main;
    const int n=b.detail?28:8;
    struct Strip {float chord,thickness;};
    constexpr Strip cuts[]={{0,0},{.012f,.43f},{.04f,.69f},{.079f,.84f},{.12f,.93f},
        {.192f,.986f},{.294f,1},{.4f,.95f},{.53f,.852f},{.67f,.675f},
        {.74f,.56f},{.81f,.44f},{.88f,.30f},{.95f,.15f},{1,0},
        {.90f,-.128f},{.65f,-.41f},{.34f,-.69f},{.14f,-.61f},{.027f,-.31f},{0,0}};
    auto point=[&](int i,int j){
        const float u=float(i)/n,t=cuts[j].chord,h=cuts[j].thickness;
        if(tail){
            const float front=-1.81f-4.56f*u+.45f*u*(1-u),back=-6.52f-1.48f*u;
            return V(sign*(4.52f+1.15f*u-.17f*u*(1-u)-(.286f-.219f*u)*h),
                     .41f+2.69f*u,glm::mix(front,back,t));
        }
        if(main){
            const float front=2.56f-4.52f*u*(.34f+.66f*u),back=-4.76f-1.97f*u;
            return V(sign*(3.18f+3.61f*u),.09f+.116f*u-.175f*std::sin(3.141593f*u)+
                     h*(.67f-.473f*u),glm::mix(front,back,t));
        }
        // Clear both braking jets. Tips roll upward beyond the exhaust.
        return V(sign*(.67f+3.71f*u),-.583f+.19f*u*u*u+h*(.177f-.109f*u),
                 glm::mix(9.18f-3.52f*u*u,6.50f-1.65f*u,t));
    };
    // A positive-side tail's upper skin points inboard, exchanging
    // thickness and span while retaining the wing's winding.
    for(int i=0;i<n;++i){
        const int stripe=i*28/n;
        for(int j=0;j<20;++j){
            const bool checker=(tail || main) && stripe>=14 && stripe<=21 && j>=9 && j<=12;
            const V color=j>=14?(j==15?graphite:carbon):checker?(((stripe/2+j)%2)?chalk:carbon):
                j==0?gunmetal:j==1 || j==2 || stripe>=25 || (tail && stripe<3)?flame:
                j==3 || stripe==23?chalk:j==4 || j==13?oxide:
                !tail && stripe>=4 && stripe<8?flame:j==8?carbon:graphite;
            const int a=sign>0?i:i+1,c=sign>0?i+1:i;
            b.quad(point(a,j),point(c,j),point(c,j+1),point(a,j+1),color,
                   j==0 || j>=14?Thermal:Enamel);
            if(!i || i==n-1){
                const int k=i?i+1:0;
                const bool flip=(i==0)!=(sign>0);
                const V mid=glm::mix(point(k,0),point(k,14),.44f);
                b.tri(mid,point(k,j+int(flip)),point(k,j+int(!flip)),i?flame:carbon,Enamel);
            }
        }
        if(!b.detail)continue;
        if(tail && i>3 && i<n-2){
            const V d(-sign*.016f,0,0);
            b.tube(point(i,4)+d,point(i+1,4)+d,.023f,ice,Lamp,6);
        }
        if(main && i>=10 && i<22){
            const V d(0,.012f,0);
            b.beam(point(i,6)+d,point(i,7)+d,.042f,.015f,carbon,Thermal,.01f);
        }
    }
}

inline void Pod(Builder& b,float s){
    Shell(b,s,{
        {-7.25f,6.74f,.245f,.081f,.065f,flame},{-6.94f,6.74f,.221f,.219f,.158f,oxide},
        {-6.74f,6.74f,.22f,.274f,.192f,carbon},{-5.57f,6.725f,.21f,.40f,.316f,graphite},
        {-5.23f,6.723f,.208f,.431f,.345f,carbon},{-2.83f,6.722f,.17f,.433f,.352f,flame},
        {-2.57f,6.72f,.163f,.421f,.337f,chalk},{-2.45f,6.72f,.158f,.409f,.323f,graphite},
        {-1.94f,6.684f,.148f,.33f,.245f,carbon},{-1.28f,6.57f,.143f,.059f,.048f,ice}});
    b.tube({7.148f*s,.18f,-4.36f},{7.148f*s,.18f,-3.64f},.049f,LightFleetMesh::detail::Nav(s),Lamp,8);
    // Curved inlet fairing merging into the root of the fin.
    Shell(b,s,{
        {-5.47f,4.56f,.27f,.21f,.27f,oxide},{-4.94f,4.54f,.31f,.43f,.442f,carbon},
        {-3.67f,4.44f,.32f,.54f,.52f,graphite},{-1.59f,4.24f,.21f,.616f,.563f,flame},
        {-1.28f,4.21f,.20f,.604f,.542f,graphite},{.28f,4.13f,.137f,.592f,.493f,graphite},
        {1.39f,3.98f,.061f,.422f,.349f,flame},{2.06f,3.79f,.057f,.205f,.194f,carbon},
        {2.34f,3.73f,.067f,.098f,.071f,ice}});
    if(!b.detail)return;
    for(int j=0;j<7;++j){
        const float z=-1.09f+.218f*j;
        const float h=.681f-.084f*z;
        b.beam({s*3.91f,h,z},{s*4.44f,h+.016f,z-.166f},.068f,.033f,carbon,Thermal,.018f);
    }
}

inline void Chassis(Builder& b){
    // Low heat shield, rounded chisel nose and a ceramic pitot fairing.
    Shell(b,1,{
        {3.07f,0,-.61f,1.42f,.50f,carbon},{4.44f,0,-.516f,1.53f,.49f,graphite},
        {5.72f,0,-.452f,1.30f,.438f,graphite},{7.43f,0,-.445f,1.042f,.405f,flame},
        {7.83f,0,-.44f,.95f,.39f,chalk},{7.99f,0,-.44f,.91f,.38f,carbon},
        {9.42f,0,-.437f,.594f,.308f,graphite},{10.68f,0,-.441f,.328f,.207f,flame},
        {11.34f,0,-.445f,.211f,.139f,graphite},{12.13f,0,-.45f,.097f,.078f,gunmetal},
        {13.f,0,-.452f,.027f,.028f,ice}});
    // Dorsal spine. The lowest edge is above the pressure liner.
    Shell(b,1,{
        {-5.02f,0,1.797f,.274f,.053f,oxide},{-4.68f,0,1.874f,.676f,.112f,carbon},
        {-4.13f,0,1.979f,1.02f,.211f,graphite},{-2.43f,0,2.09f,1.245f,.327f,graphite},
        {-1.22f,0,2.095f,1.286f,.348f,flame},{-.91f,0,2.088f,1.285f,.336f,carbon},
        {.82f,0,2.028f,1.241f,.263f,graphite},{2.21f,0,1.884f,1.176f,.13f,graphite},
        {2.79f,0,1.791f,.995f,.045f,carbon}});
    for(float s:{-1.f,1.f}){
        // Sweep the shoulders into the engine jackets. The inner radius
        // stays outside the side lockers and stops behind the side glass.
        Shell(b,s,{
            {-4.61f,1.71f,.64f,.086f,.122f,oxide},{-3.82f,1.893f,.738f,.294f,.352f,carbon},
            {-3.23f,1.972f,.831f,.375f,.464f,graphite},{-2.93f,1.998f,.89f,.402f,.49f,flame},
            {-2.77f,2.008f,.92f,.417f,.50f,chalk},{-2.71f,2.013f,.929f,.421f,.502f,graphite},
            // Tuck inside x=2.30 around the forward attitude jet's bezel.
            {-1.48f,2.04f,1.069f,.445f,.52f,graphite},{-.36f,1.934f,1.116f,.342f,.481f,carbon},
            {.19f,1.924f,1.119f,.332f,.448f,graphite},{1.26f,1.905f,1.015f,.315f,.386f,graphite},
            {1.92f,1.798f,.87f,.214f,.295f,flame},{2.18f,1.739f,.798f,.156f,.226f,oxide},
            {2.70f,1.65f,.645f,.068f,.091f,carbon}});
        Shell(b,s,{
            {-4.64f,1.304f,1.68f,.09f,.08f,oxide},{-3.35f,1.293f,1.705f,.211f,.163f,graphite},
            {.06f,1.308f,1.733f,.201f,.166f,graphite},{2.6f,1.32f,1.71f,.14f,.151f,flame},
            {2.97f,1.321f,1.698f,.12f,.122f,graphite},{3.88f,1.065f,1.286f,.081f,.088f,graphite},
            {5.76f,.61f,.12f,.085f,.082f,oxide},{6.47f,.478f,-.029f,.115f,.065f,flame}});
        Shell(b,s,{
            {1.4f,1.57f,-.41f,.157f,.25f,carbon},{2.96f,1.709f,-.435f,.412f,.493f,graphite},
            {3.61f,1.646f,-.405f,.52f,.556f,flame},{4.95f,1.392f,-.427f,.544f,.477f,flame},
            {6.38f,1.17f,-.456f,.478f,.405f,carbon},{7.06f,.97f,-.458f,.425f,.381f,graphite},
            {8.24f,.736f,-.454f,.374f,.263f,flame},{9.71f,.441f,-.442f,.155f,.129f,oxide},
            {10.43f,.224f,-.449f,.105f,.076f,oxide}});
        Surface(b,s,Foil::Main);
        Surface(b,s,Foil::Tail);
        Surface(b,s,Foil::Canard);
        Pod(b,s);
        if(b.detail){
            for(int i=0;i<7;++i){
                const float z=-3.15f+i*.244f;
                const float h=z< -2.43f?2.41f+.134f*(z+2.43f):2.415f+.021f*(z+2.43f);
                b.beam({s*.16f,h,z},{s*.805f,h-.033f,z-.19f},.086f,.055f,carbon,Thermal,.024f);
                b.beam({s*.231f,h+.057f,z},{s*.66f,h+.036f,z-.13f},.022f,.01f,gunmetal,Metal);
            }
            b.tube({s*1.319f,1.792f,2.96f},{s*1.076f,1.369f,3.88f},.022f,flame,Enamel,8);
            b.tube({s*1.076f,1.369f,3.88f},{s*.625f,.184f,5.76f},.022f,flame,Enamel,8);
        }
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   ShipLandingGear::Parts* movingGear){
    Fleet::Builder b{batch,detailed};
    detail::Chassis(b);
    if(detailed)ShrikeCabin::Append(b);
    const int first=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Pilot,
                         ExplorerMesh::Airframe::Endurance,movingGear,false,ExplorerNozzles::shrikeSideJets);
    if(detailed)ShrikeCabin::OpenBays(batch,first,doors,ramp);
    using V=glm::vec3;
    for(int i=first;i<ramp;++i){
        auto& vertex=batch[i];
        auto& c=vertex.color;
        if(vertex.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=detail::flame;
            else if(c.r>.79f)c=detail::graphite;
            else if(c.r>.55f)c=detail::carbon;
        }else if(vertex.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=V(.151f,.171f,.216f);
            else if(c==V(.39f,.46f,.51f))c=detail::gunmetal;
            else if(c==V(.16f,.23f,.28f))c=detail::graphite;
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=detail::flame;
        }
    }
}
}
