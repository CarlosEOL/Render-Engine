#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"

namespace MiningMesh {
using V=glm::vec3;

// Optical centre of each collector in the hull's metre frame (+Z forward).
inline constexpr V Collector(float side,bool industrial){
    return industrial?V(side*5.35f,-.56f,10.46f):V(side*4.05f,-.66f,7.86f);
}

namespace detail {
using namespace AstronautMesh;
using namespace ExplorerMesh;
inline const V basalt(.028f,.040f,.057f),steel(.175f,.236f,.285f),alloy(.55f,.61f,.67f),
    porcelain(.82f,.85f,.79f),amber(.99f,.445f,.038f),ochre(.55f,.164f,.013f),
    copper(.84f,.345f,.115f),petrol(.024f,.18f,.20f),mint(.13f,.91f,.74f),
    cyan(.105f,1.06f,1.63f),gold(1.55f,.69f,.12f);

// A segmented parabolic reflector with three stays converging on the receiver.
inline void SurveyArray(Fleet::Builder& b){
    const V x(1,0,0);
    b.box({0,1.925f,-2.3f},{.57f,.16f,.66f},basalt,Thermal,.09f);
    b.tube({0,2,-2.3f},{0,2.21f,-2.3f},.42f,amber,Enamel);
    b.tube({0,2.19f,-2.3f},{0,2.7f,-2.3f},.18f,steel,Metal);
    const V hub(0,2.68f,-2.3f),n(0,.6f,.8f),v(0,.8f,-.6f);
    b.tube(hub-x*.47f,hub+x*.47f,.21f,amber,Enamel);
    const V centre=hub+n*.16f;
    auto radial=[&](int i,int count){
        auto q=Fleet::Builder::circle(i,count);
        return x*q.x+v*q.y;
    };
    auto dish=[&](V u,float r){return centre+r*u+n*(.24f*r*r);};
    const int segments=b.detail?24:12;
    for(int i=0;i<segments;i++){
        V a=radial(i,segments),c=radial(i+1,segments);
        for(float r:{0.f,.4f,.8f}){
            const V p=dish(a,r),q=dish(a,r+.4f),s=dish(c,r+.4f),t=dish(c,r);
            const auto color=i%4==1?porcelain:alloy;
            if(r>0)b.quad(p,q,s,t,color,Enamel);
            else b.tri(p,q,s,color,Enamel);
            b.quad(p-.048f*n,t-.048f*n,s-.048f*n,q-.048f*n,steel,Metal);
            if(r>.7f)b.quad(q,q-.048f*n,s-.048f*n,s,amber,Enamel);
            if(b.detail && !(i%3))
                b.beam(p-.06f*n,q-.06f*n,.024f,.03f,basalt,Metal);
        }
        if(!(i%(segments/3)))b.tube(dish(a,1.14f),centre+n*.841f,.025f,steel,Metal,6);
    }
    b.cone(centre+n*.74f,centre+n*.985f,.135f,.082f,amber,Enamel);
    b.tube(centre+n*.984f,centre+n*1.02f,.072f,cyan,Lamp);
    if(b.detail)b.ring(centre+.323f*n,n,1.197f,.03f,basalt,Metal);
}

// The scanner has three probe shoes around a faceted optical element. The
// harvester has eight armoured scoops and a deeper, concentric intake.
inline void CollectorHead(Fleet::Builder& b,float side,bool heavy){
    const auto centre=Collector(side,heavy);
    const float r=heavy?1.12f:.66f;
    const V z(0,0,1),paint=heavy?petrol:amber,edge=heavy?copper:porcelain,light=heavy?mint:cyan;
    auto p=[&](float distance){return centre+z*(distance*r);};
    const int segments=b.detail?32:12;
    b.cone(p(-1.75f),p(-1.26f),.53f*r,.85f*r,steel,Metal,segments);
    b.tube(p(-1.26f),p(-.72f),.87f*r,paint,Enamel,segments);
    b.tube(p(-.79f),p(-.69f),.92f*r,edge,Enamel,segments);
    b.cone(p(-.69f),p(-.36f),.83f*r,.95f*r,basalt,Thermal,segments);
    b.tube(p(-.36f),p(-.24f),.96f*r,steel,Metal,segments);
    b.tube(p(-.24f),p(-.17f),.84f*r,basalt,Thermal,segments);
    b.tube(p(-.17f),p(-.14f),.67f*r,light,Lamp,segments);
    b.cone(p(-.14f),p(-.085f),.614f*r,.52f*r,steel,Metal,segments);
    b.tube(p(-.085f),p(-.065f),.46f*r,basalt,Metal,segments);
    b.cone(p(-.065f),p(-.018f),.32f*r,.24f*r,light,Lamp,segments);
    b.tube(p(-.018f),p(0),.19f*r,V(.68f,1.44f,1.9f),Lamp,segments);
    if(b.detail){
        b.ring(p(-.092f),z,.45f*r,.027f*r,alloy);
        b.ring(p(-.21f),z,.816f*r,.066f*r,edge,Enamel);
        b.ring(p(-.96f),z,.872f*r,.033f*r,light,Lamp);
    }
    const int count=heavy?8:3;
    for(int i=0;i<count;i++){
        const auto c=Fleet::Builder::circle(i,count);
        const V u(c.x,c.y,0),v(-c.y,c.x,0);
        const glm::mat3 axes(u,v,z);
        auto tooth=[&](float depth,float radial,float width){return p(depth)+(u*radial+v*width)*r;};
        b.box(tooth(-.62f,.945f,0),V(.115f,.159f,.52f)*r,paint,Enamel,.045f*r,axes);
        b.beam(tooth(-.17f,.977f,0),tooth(.215f,.82f,0),.133f*r,.096f*r,edge,Metal,.022f*r);
        b.box(tooth(.217f,.813f,0),V(.098f,.14f,.089f)*r,heavy?alloy:basalt,Metal,.024f*r,axes);
        if(!b.detail)continue;
        b.box(tooth(-.68f,1.068f,0),V(.012f,.056f,.23f)*r,basalt,Thermal,0,axes);
        b.box(tooth(-.63f,1.083f,0),V(.005f,.031f,.149f)*r,light,Lamp,0,axes);
        b.tube(tooth(-.155f,.953f,-.173f),tooth(-.155f,.953f,.173f),.092f*r,steel,Metal,10);
        b.box(tooth(.308f,.815f,0),V(.041f,.091f,.009f)*r,heavy?gold:cyan,Lamp,0,axes);
    }
}

inline void SurveyBoom(Fleet::Builder& b,float s){
    auto at=[&](float x,float y,float z){return V(x*s,y,z);};
    // Suspended below the wing so the side thrusters have a clear path.
    b.box(at(4.61f,-.69f,-1.79f),{.428f,.414f,2.36f},amber,Enamel,.14f);
    b.box(at(4.61f,-.69f,-4.14f),{.38f,.31f,.10f},steel,Metal,.06f);
    b.box(at(4.61f,-.69f,-4.25f),{.244f,.069f,.014f},gold,Lamp);
    for(float z:{-3.5f,-1.06f}){
        b.box(at(4.61f,-.52f,z),{.476f,.49f,.142f},basalt,Thermal,.062f);
        b.beam(at(3.12f,-.39f,z),at(4.4f,-.8f,z),.17f,.15f,steel,Metal,.05f);
    }
    const V elbow=at(4.57f,-.67f,.61f),wrist=at(4.05f,-.66f,5.55f);
    b.beam(elbow,wrist,.244f,.226f,basalt,Thermal,.07f);
    b.beam(elbow+V(0,.193f,0),wrist+V(0,.193f,0),.224f,.094f,amber,Enamel,.044f);
    b.tube(at(4.05f,-.66f,5.43f),at(4.05f,-.66f,6.83f),.344f,alloy,Metal);
    b.tube(at(4.05f,-.66f,5.85f),at(4.05f,-.66f,6.41f),.385f,amber,Enamel);
    for(auto p:{elbow,wrist}){
        b.tube(p-V(.389f,0,0),p+V(.389f,0,0),.356f,steel,Metal);
        b.tube(p+V(.386f*s,0,0),p+V(.421f*s,0,0),.249f,ochre,Enamel);
        if(b.detail)b.tube(p+V(.417f*s,0,0),p+V(.44f*s,0,0),.132f,alloy,Metal);
    }
    if(b.detail){
        for(float h:{-.14f,.14f}){
            const V shift(.326f*s,h,0);
            b.tube(elbow+shift,wrist+shift,.048f,alloy,Metal,8);
            b.tube(elbow+shift,glm::mix(elbow,wrist,.56f)+shift,.081f,ochre,Enamel,10);
        }
        for(int i=1;i<=6;++i){
            auto a=glm::mix(elbow,wrist,i/7.f);
            b.box(a+V(0,.29f,0),{.169f,.017f,.11f},basalt,Thermal);
            b.box(a+V(0,.311f,0),{.114f,.005f,.026f},i<5?cyan:gold,Lamp);
        }
        for(int i=0;i<9;++i){
            const float z=-3.075f+.208f*i;
            b.beam(at(5.041f,-.858f,z),at(5.041f,-.522f,z+.137f),.052f,.015f,steel,Metal);
        }
        b.box(at(4.607f,-1.109f,-2.04f),{.186f,.014f,.906f},basalt,Thermal);
        b.box(at(4.607f,-1.129f,-2.04f),{.062f,.01f,.811f},cyan,Lamp);
    }
    CollectorHead(b,s,false);
}

inline void ProcessingRig(Fleet::Builder& b,float side){
    auto at=[&](float x,float y,float z){return V(x*side,y,z);};
    auto tank=[&](float z){return at(6.18f,1.66f,z);};
    // An external separator with domed caps, inspection ports and feed
    // return lines. The two saddles straddle the lateral jet outlets.
    const int n=b.detail?28:10;
    b.tube(tank(-5.26f),tank(.695f),1.215f,petrol,Enamel,n);
    for(float s:{-1.f,1.f}){
        const float z=s<0?-5.26f:.695f;
        b.cone(tank(z),tank(z+.685f*s),1.215f,.904f,alloy,Metal,n);
        b.cone(tank(z+.685f*s),tank(z+.93f*s),.904f,.548f,steel,Metal,n);
        b.tube(tank(z+.928f*s),tank(z+1.064f*s),.52f,copper,Enamel,n);
        b.tube(tank(z+1.06f*s),tank(z+1.105f*s),.367f,basalt,Thermal,n);
        b.tube(tank(z+1.102f*s),tank(z+1.123f*s),.185f,mint,Lamp,n);
        if(b.detail)b.ring(tank(z+.66f*s),{0,0,1},.914f,.064f,basalt,Metal);
    }
    for(float z:{-5.1f,-3.72f,-1.29f,.521f}){
        b.tube(tank(z-.11f),tank(z+.11f),1.278f,basalt,Thermal,n);
        b.tube(tank(z-.075f),tank(z+.075f),1.304f,copper,Metal,n);
        if(z< -4.f || z>0)continue;
        b.box(at(6.18f,.091f,z),{1.419f,.497f,.246f},steel,Metal,.083f);
        b.beam(at(4.f,-.38f,z),at(6.12f,-1.044f,z),.17f,.19f,alloy,Metal,.05f);
        b.box(at(6.215f,-.604f,z),{.808f,.89f,.256f},basalt,Thermal,.105f);
        b.beam(at(7.47f,1.6f,z),at(7.47f,-.6f,z),.109f,.145f,copper,Enamel,.032f);
        b.beam(at(7.47f,-.6f,z),at(6.95f,-1.095f,z),.113f,.15f,steel,Metal,.03f);
    }
    b.box(at(6.18f,2.914f,-2.27f),{.291f,.102f,2.87f},basalt,Thermal,.062f);
    b.box(at(6.18f,3.012f,-2.27f),{.207f,.039f,2.54f},alloy,Metal);
    b.box(at(7.397f,1.64f,-2.49f),{.052f,.335f,1.02f},basalt,Metal,.029f);
    for(int i=0;i<6;++i)
        b.box(at(7.46f,1.64f,-3.255f+.306f*i),{.017f,.168f,.097f},i<4?mint:steel,i<4?Lamp:Metal);
    // Transfer trunk and a sliding guide with trussed cheek plates.
    b.box(at(5.656f,-1.084f,-1.14f),{.825f,.61f,3.942f},petrol,Enamel,.21f);
    b.box(at(5.656f,-1.08f,-5.11f),{.676f,.495f,.13f},steel,Metal,.09f);
    b.box(at(5.656f,-1.08f,-5.244f),{.45f,.041f,.018f},mint,Lamp);
    b.box(at(5.35f,-.65f,4.328f),{.59f,.49f,3.605f},basalt,Thermal,.16f);
    b.box(at(5.35f,-.097f,4.321f),{.337f,.094f,3.04f},petrol,Enamel,.044f);
    for(float s:{-1.f,1.f}){
        const float x=5.35f+.68f*s;
        for(float h:{-.97f,-.23f})
            b.beam(at(x,h,1.035f),at(x,h,8.22f),.092f,.094f,alloy,Metal,.032f);
        for(int i=0;i<8;++i){
            const float z=1.057f+.894f*i;
            b.beam(at(x,i%2?-.97f:-.23f,z),at(x,i%2?-.23f:-.97f,z+.896f),.066f,.098f,copper,Enamel);
        }
    }
    for(float z:{1.08f,4.62f,7.85f}){
        b.box(at(5.35f,-.56f,z),{.825f,.714f,.175f},steel,Metal,.084f);
        b.box(at(5.35f,.165f,z),{.644f,.036f,.097f},copper,Enamel,.026f);
    }
    b.tube(at(5.35f,-.56f,7.92f),at(5.35f,-.56f,8.66f),.65f,alloy,Metal,n);
    if(b.detail){
        // Twin insulated supply lines and shallow clips retain the hoses.
        for(float x:{5.18f,5.52f}){
            b.tube(at(x,.084f,1.34f),at(x,.084f,7.87f),.074f,steel,Metal,10);
            b.tube(at(x,.084f,1.34f),at(x,.933f,.798f),.074f,copper,Metal,10);
        }
        for(int k=0;k<9;++k){
            float z=1.717f+k*.678f;
            b.box(at(5.35f,.121f,z),{.327f,.054f,.055f},alloy,Metal,.027f);
            b.box(at(5.35f,.183f,z),{.162f,.011f,.025f},mint,Lamp);
        }
        for(int k=0;k<13;++k)
            b.box(at(6.18f,3.063f,-4.52f+.37f*k),{.153f,.021f,.087f},k%4?steel:mint,k%4?Metal:Lamp);
        for(float x:{5.73f,6.63f}){
            b.tube(at(x,2.873f,-5.031f),at(x,2.873f,.665f),.056f,copper,Metal,10);
            for(float z:{-4.33f,-2.53f,-.28f})
                b.box(at(x,2.79f,z),{.079f,.171f,.054f},steel,Metal,.021f);
        }
        for(int i=0;i<7;++i){
            float z=-3.17f+.22f*i;
            b.beam(at(6.486f,-1.38f,z),at(6.486f,-.79f,z+.213f),.055f,.031f,basalt,Thermal);
        }
    }
    CollectorHead(b,side,true);
}

inline void Refinery(Fleet::Builder& b){
    b.box({0,2.07f,-2.22f},{1.179f,.397f,2.282f},basalt,Thermal,.176f);
    b.box({0,2.47f,-2.21f},{1.005f,.139f,1.994f},petrol,Enamel,.085f);
    for(float s:{-1.f,1.f}){
        b.box({.553f*s,2.61f,-2.21f},{.332f,.045f,1.811f},steel,Metal,.036f);
        if(b.detail)for(int i=0;i<12;++i){
            float z=-3.829f+i*.292f;
            b.box({.553f*s,2.682f,z},{.282f,.067f,.068f},i%4?alloy:copper,Metal,.031f);
        }
        b.box({.864f*s,2.16f,-4.506f},{.16f,.042f,.02f},mint,Lamp);
    }
    b.box({0,2.62f,-2.21f},{.047f,.017f,1.684f},mint,Lamp);
}

// Strata Works' three strata insignia on the removable avionics hatch.
inline void Insignia(Fleet::Builder& b,bool industrial){
    b.box({0,1.812f,1.54f},{.768f,.037f,1.007f},basalt,Thermal,.032f);
    auto mark=[](float x,float z){return V(x,1.853f,z);};
    for(float s:{-1.f,1.f}){
        for(int i=0;i<3;++i){
            const float z=1.655f+.306f*i;
            b.quad(mark(0,z),mark(.535f*s,z-.563f),mark(.535f*s,z-.736f),mark(0,z-.173f),
                   i==2?(industrial?mint:amber):porcelain,Enamel);
        }
        b.box({.878f*s,1.821f,1.541f},{.045f,.037f,1.008f},industrial?copper:ochre,Enamel);
        if(b.detail)for(float z:{.62f,2.46f})
            b.tube({.666f*s,1.847f,z},{.666f*s,1.864f,z},.033f,alloy,Metal,6);
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,bool industrial,
                   ShipLandingGear::Parts* movingGear=nullptr){
    Fleet::Builder b{batch,detailed};
    detail::Insignia(b,industrial);
    if(industrial)detail::Refinery(b);
    else detail::SurveyArray(b);
    for(float side:{-1.f,1.f}){
        if(industrial)detail::ProcessingRig(b,side);
        else detail::SurveyBoom(b,side);
    }
    // Keep machinery in the rigid hull range. Explorer appends the moving
    // leaves and ramp last, preserving their original pivot and draw offsets.
    const auto hull=batch.size();
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Industrial,
                         ExplorerMesh::Airframe::Standard,movingGear);
    for(auto i=hull;i<static_cast<std::size_t>(doors);++i){
        auto& vertex=batch[i];
        if(vertex.material!=float(ExplorerMesh::Enamel))continue;
        const V c=vertex.color;
        if(c.r>.8f && c.g<.4f)vertex.color=industrial?detail::copper:detail::basalt;
        else if(c.r>.79f)vertex.color=industrial?detail::petrol:detail::amber;
        else if(c.r>.55f)vertex.color=industrial?detail::steel:detail::porcelain;
    }
}
}
