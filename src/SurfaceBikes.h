#pragma once

#include "VehicleBuilder.h"
#include "VehicleSeats.h"
#include <cmath>
#include <initializer_list>

namespace Fleet {
namespace Bike {

inline const V carbon(.032f,.044f,.061f), graphite(.096f,.125f,.153f);
inline const V alloy(.53f,.58f,.63f), gold(.79f,.44f,.107f), ivory(.88f,.86f,.76f);
inline const V ice(.35f,.90f,1.f), brake(1.f,.043f,.017f);

// Cross sections run aft to forward. The chamfers follow the taper of each
// shell so the nose, saddle and engine cowls are continuous even at low LOD.
struct Section { float z, bottom, top, halfWidth; };
inline void shell(Builder& b,float x,V color,int material,std::initializer_list<Section> stations){
    V prev[8]{};
    for(auto it=stations.begin();it!=stations.end();++it){
        const auto [z,l,h,w]=*it;
        // Preserve the rider clearance envelope at the LOD transition.
        const float a=w*.72f, r=(h-l)*.24f;
        const V p[]={{x-a,l,z},{x+a,l,z},{x+w,l+r,z},{x+w,h-r,z},
                     {x+a,h,z},{x-a,h,z},{x-w,h-r,z},{x-w,l+r,z}};
        for(int u=0;u<8;++u){
            const int v=(u+1)%8;
            if(it==stations.begin()) b.tri({x,(h+l)*.5f,z},p[v],p[u],color,material);
            else b.quad(prev[u],prev[v],p[v],p[u],color,material);
            if(it+1==stations.end()) b.tri({x,(h+l)*.5f,z},p[u],p[v],color,material);
        }
        for(int i=0;i<8;++i) prev[i]=p[i];
    }
}

inline void controls(Builder& b,int model,V mount,V paint){
    b.tube(mount,mount+V(0,.085f,0),.048f,alloy);
    b.box(mount+V(0,.092f,0),{.105f,.032f,.044f},graphite,Metal,.013f);
    for(float s:{-1.f,1.f}){
        const V grip=VehicleSeats::Grip(model,s)+V(0,-.032f,.031f);
        const V elbow=grip+V(-s*.10f,0,.034f), tip=grip+V(s*.095f,0,-.034f);
        b.tube(mount+V(s*.062f,.088f,0),elbow,.021f,alloy);
        b.tube(elbow,tip,.029f,carbon,Rubber);
        b.box(elbow,{.038f,.041f,.046f},graphite,Matte,.012f);
        if(!b.detail) continue;
        b.tube(tip,tip+V(.022f*s,0,-.008f),.034f,paint,Paint);
        b.tube(elbow+V(0,0,.025f),tip+V(-.01f*s,0,.078f),.009f,alloy);
        b.beam(elbow+V(0,.002f,.062f),tip+V(.02f*s,.002f,.064f),.021f,.047f,paint,Paint,.008f);
        b.tube(tip,tip+V(.014f*s,0,.066f),.011f,graphite);
        b.box(elbow+V(0,.016f,-.047f),{.015f,.01f,.005f},s>0?brake:ice,Light);
        const V bend=mount+V(.16f*s,.01f,.07f);
        b.tube(elbow,bend,.008f,carbon,Rubber,6);
        b.tube(bend,mount,.008f,carbon,Rubber,6);
    }
    const glm::mat3 tilt(V(1,0,0),V(0,.8f,.6f),V(0,-.6f,.8f));
    const V dash=mount+V(0,.164f,.03f);
    b.box(dash,{.113f,.069f,.02f},carbon,Matte,.012f,tilt);
    if(!b.detail) return;
    b.box(dash-tilt[2]*.021f,{.10f,.054f,.003f},V(.025f,.13f,.18f),Glass,0,tilt);
    for(int i=0;i<9;++i)
        b.box(dash+tilt*V(-.078f+i*.019f,.023f,-.025f),{.007f,.012f,.002f},i<7?ice:gold,Light,0,tilt);
    b.box(dash+tilt*V(-.023f,-.019f,-.025f),{.06f,.004f,.002f},ice,Light,0,tilt);
}

inline void saddle(Builder& b,int model,V piping){
    const V hip=VehicleSeats::Pelvis(model);
    const V pan=hip-V(0,.126f,0);
    b.box(pan-V(0,.028f,0),{.094f,.038f,.169f},carbon,Fabric,.019f);
    for(float s:{-1.f,1.f}){
        const V foot=VehicleSeats::Ankle(model,s)-V(0,.135f,0);
        b.box(foot+V(0,-.019f,.049f),{.09f,.018f,.117f},graphite,Metal,.011f);
        if(!b.detail)continue;
        for(int j=-2;j<=2;++j)
            b.box(foot+V(0,.001f,.049f+.043f*j),{.078f,.003f,.009f},carbon,Rubber);
        b.beam(pan+V(s*.094f,-.022f,-.133f),pan+V(s*.089f,-.022f,.118f),
               .006f,.006f,piping,Paint);
    }
    if(b.detail)for(int j=-3;j<=3;++j)
        b.box(pan+V(0,.011f,.039f*j),{.082f,.003f,.007f},graphite,Fabric,.002f);
}

inline void juniorKit(Builder& b,int model){
    const V seat=VehicleSeats::Pelvis(model);
    b.box(seat-V(0,.096f,0),{.057f,.025f,.103f},graphite,Fabric,.017f);
    for(float s:{-1.f,1.f}){
        const V peg=VehicleSeats::JuniorAnkle(model,s)-V(0,.085f,0);
        b.box(peg,{.055f,.011f,.067f},carbon,Rubber,.007f);
        b.tube(peg-V(0,.007f,0),VehicleSeats::Ankle(model,s)-V(0,.151f,0),.013f,alloy);
        const V grip=seat+V(s*.205f,.122f,.298f);
        b.tube(grip-V(s*.062f,0,0),grip+V(s*.055f,0,0),.017f,carbon,Rubber);
        b.tube(grip-V(s*.062f,0,0),seat+V(s*.072f,.10f,.53f),.012f,alloy);
    }
}

inline void mudguard(Builder& b,V hub,float radius,float start,float end,V color){
    const int count=b.detail?18:6;
    for(int i=0;i<count;++i){
        const auto along=[&](int j,float side,float rise){
            const float t=float(j)/count, a=start+(end-start)*t;
            const float w=.145f+.021f*std::sin(3.141593f*t);
            return hub+V(w*side,(radius+rise)*std::cos(a),(radius+rise)*std::sin(a));
        };
        const V a=along(i,-1,0), c=along(i,1,0), d=along(i+1,-1,0), e=along(i+1,1,0);
        const V f=along(i,-1,-.029f), g=along(i,1,-.029f), h=along(i+1,-1,-.029f), k=along(i+1,1,-.029f);
        b.quad(a,d,e,c,color);
        b.quad(f,g,k,h,carbon,Matte);
        b.quad(f,h,d,a,color);
        b.quad(c,e,k,g,color);
        if(!i) b.quad(a,c,g,f,color);
        if(i+1==count) b.quad(d,h,k,e,color);
    }
}
} // namespace Bike

inline void KestrelBody(Builder& b){
    using namespace Bike;
    const V ember(.99f,.175f,.031f), rear(0,.45f,-.89f), front(0,.43f,.91f);
    const int back=b.wheel(rear,.45f,.27f,gold);
    const int nose=b.wheel(front,.43f,.248f,gold);
    b.section(back,Motion::Hub,rear);
    mudguard(b,rear,.512f,-.88f,.95f,graphite);
    b.section(nose,Motion::Hub,front);
    mudguard(b,front,.493f,-.88f,.79f,ember);
    b.section();

    // Detachable battery with a replaceable rock plate and upper fairing.
    shell(b,0,alloy,Metal,{{-.41f,.34f,.43f,.156f},{.236f,.28f,.37f,.186f},{.415f,.425f,.48f,.173f}});
    shell(b,0,graphite,Metal,{{-.414f,.405f,.786f,.153f},{-.235f,.35f,.951f,.207f},
                              {.244f,.335f,.948f,.207f},{.396f,.46f,.834f,.175f}});
    shell(b,0,ember,Paint,{{-.277f,.78f,.92f,.129f},{.04f,.743f,1.085f,.155f},
                           {.225f,.698f,1.15f,.189f},{.39f,.82f,1.175f,.237f},{.535f,.952f,1.145f,.157f}});
    shell(b,0,ivory,Paint,{{-1.143f,.982f,1.086f,.18f},{-.726f,.94f,1.096f,.205f},
                           {-.33f,.773f,.965f,.177f},{-.061f,.843f,.964f,.134f}});
    shell(b,0,carbon,Fabric,{{-.80f,1.032f,1.145f,.178f},{-.627f,.945f,1.125f,.176f},
                             {-.34f,.913f,1.016f,.106f},{-.122f,.927f,1.017f,.094f},{.067f,1.01f,1.113f,.107f}});
    b.box({0,1.04f,-1.148f},{.131f,.027f,.012f},brake,Light,.008f);
    b.tube({0,1.008f,.539f},{0,1.237f,.439f},.088f,graphite);
    controls(b,2,{0,1.199f,.437f},ember);
    saddle(b,2,ember);
    shell(b,0,ivory,Paint,{{.516f,1.021f,1.41f,.151f},{.691f,1.053f,1.355f,.178f},{.733f,1.12f,1.264f,.15f}});
    b.box({0,1.195f,.739f},{.142f,.068f,.019f},carbon,Matte,.017f);
    b.box({0,1.204f,.756f},{.114f,.028f,.009f},ice,Light,.006f);
    shell(b,0,V(.125f,.244f,.3f),Glass,{{.479f,1.45f,1.53f,.126f},{.604f,1.349f,1.414f,.165f}});
    for(float s:{-1.f,1.f}){
        const V axle=front+V(s*.213f,0,0), crown(s*.213f,1.232f,.506f);
        const V slider=glm::mix(axle,crown,.51f);
        b.section(nose,Motion::Fork,front,crown,axle);
        b.tube(axle,crown,.031f,alloy);
        b.tube(slider,crown,.047f,gold);
        b.cone(axle,glm::mix(axle,crown,.29f),.055f,.043f,ivory,Paint);
        b.section();
        b.tube(crown,{0,crown.y,crown.z},.036f,graphite);
        b.section(nose,Motion::Fork,front,crown,axle);
        b.tube(glm::mix(axle,crown,.77f),{0,1.039f,.604f},.036f,graphite);
        b.tube(glm::mix(axle,crown,.55f),{.135f*s,.889f,.733f},.018f,alloy);
        const V pivot(s*.208f,.49f,-.278f), drive=rear+V(s*.204f,0,0);
        b.section(back,Motion::Link,drive,pivot);
        b.beam(drive,pivot,.041f,.071f,graphite,Metal,.016f);
        b.beam(drive+V(0,.036f,0),pivot+V(0,.17f,0),.027f,.029f,alloy);
        b.section();
        b.tube(pivot,{s*.192f,.97f,.403f},.033f,ember,Paint);
        const V damper(s*.219f,.516f,-.719f), anchor(s*.214f,.936f,-.457f);
        b.section(back,Motion::Link,damper,anchor);
        b.tube(damper,anchor,.025f,alloy);
        b.tube(glm::mix(damper,anchor,.38f),anchor,.048f,gold);
        b.section();
        b.tube(anchor,{s*.106f,.931f,-.42f},.038f,graphite);
        b.beam({s*.159f,.35f,-.117f},{s*.401f,.35f,-.117f},.053f,.026f,alloy);
        // Locking hard cases and luggage frame, outboard of the swingarm.
        b.tube(pivot,{.196f*s,1.04f,-.91f},.027f,graphite);
        b.box({.318f*s,.889f,-.968f},{.121f,.167f,.235f},ember,Paint,.038f);
        b.box({.318f*s,1.039f,-.968f},{.13f,.045f,.241f},graphite,Matte,.023f);
        b.tube({s*.16f,1.118f,-1.155f},{s*.16f,1.118f,-.806f},.019f,alloy);
        for(const V hub:{drive,axle}){
            if(hub.z>0)b.section(nose,Motion::Hub,front);
            else b.section(back,Motion::Hub,rear);
            b.tube({0,hub.y,hub.z},hub+V(s*.06f,0,0),.061f,graphite);
            b.tube(hub+V(s*.057f,0,0),hub+V(s*.074f,0,0),.041f,gold,Metal,8);
        }
        b.section();
        if(!b.detail) continue;
        for(int i=0;i<6;++i){
            const V p=glm::mix(damper,anchor,.41f+i*.081f);
            b.section(back,Motion::Link,damper,anchor);
            b.tube(p,p+(anchor-damper)*.038f,.057f,carbon,Matte,10);
            b.section();
            b.box({.213f*s,.568f,-.158f+i*.061f},{.013f,.112f,.013f},alloy,Metal,.005f);
        }
        for(float z:{-1.107f,-.83f}){
            b.box({.439f*s,.874f,z},{.009f,.132f,.026f},carbon,Fabric);
            b.box({.448f*s,.99f,z},{.015f,.044f,.036f},alloy,Metal,.009f);
            b.tube({.16f*s,1.042f,z},{.16f*s,1.118f,z},.016f,graphite);
            b.tube({0,1.118f,z},{.16f*s,1.118f,z},.014f,alloy);
        }
        b.box({.44f*s,.874f,-.968f},{.006f,.052f,.078f},ivory,Paint,.004f);
        for(int i=0;i<3;++i){
            float z=.129f+i*.06f;
            b.beam({s*.167f,.864f,z-.035f},
                   {s*(.147f+.21f*z),1.015f,z+.04f},.012f,.018f,ivory,Paint);
        }
        b.section(nose,Motion::Fork,front,crown,axle);
        b.tube({.218f*s,.504f,.827f},{.257f*s,.504f,.827f},.031f,ember,Light,10);
        b.section();
        b.tube({.225f*s,.495f,-.274f},{.257f*s,.495f,-.274f},.048f,alloy,Metal,8);
        b.box({s*.168f,1.294f,.68f},{.045f,.019f,.024f},gold,Light,.009f);
        const V wire(s*.252f,.77f,.661f);
        b.section(nose,Motion::Fork,front,crown,axle);
        b.tube(axle,wire,.008f,carbon,Rubber,6);
        b.tube(wire,crown,.008f,carbon,Rubber,6);
        b.section();
    }
}

namespace Bike {
inline void duct(Builder& b,V center,V paint){
    // Rounded annular inlets. Keep the bore open around pitched blades so
    // the skyline and ground are visible through the fan from either side.
    const int n=b.detail?32:12;
    for(int i=0;i<n;++i){
        const auto rim=[&](int j,float radius,float height){
            const float t=6.2831853f*j/n;
            return center+V(radius*std::cos(t),height,radius*std::sin(t));
        };
        const auto course=[&](float r,float h,float q,float k,V c,int m){
            b.quad(rim(i,r,h),rim(i,q,k),rim(i+1,q,k),rim(i+1,r,h),c,m);
        };
        course(.365f,-.103f,.385f,.053f,paint,Paint);
        course(.385f,.053f,.345f,.102f,paint,Paint);
        course(.345f,.102f,.297f,.102f,ivory,Paint);
        course(.297f,.102f,.269f,.067f,graphite,Metal);
        course(.269f,.067f,.269f,-.103f,carbon,Matte);
        course(.269f,-.103f,.365f,-.103f,graphite,Metal);
        if(b.detail && i%4==0){
            V p=rim(i,.322f,.101f);
            b.tube(p,p+V(0,.006f,0),.009f,graphite,Metal,6);
        }
    }
    const V up(0,1,0);
    b.cone(center-.086f*up,center+.047f*up,.045f,.087f,graphite);
    b.cone(center+.047f*up,center+.119f*up,.087f,.031f,gold);
    if(b.detail){
        b.ring(center+.041f*up,up,.267f,.005f,ice,Light);
        b.ring(center-.103f*up,up,.341f,.008f,ice,Light);
    }
    const int blades=b.detail?13:7;
    for(int i=0;i<blades;++i){
        const float t=6.2831853f*i/blades;
        const V radial(std::cos(t),0,std::sin(t)), tangent(-radial.z,0,radial.x);
        const V start=center+radial*.061f, tip=center+radial*.25f+tangent*.06f;
        const V chord=tangent*.032f+up*.013f;
        const V p=start-chord*.6f, q=start+chord*.6f, r=tip+chord, w=tip-chord;
        b.quad(p,q,r,w,alloy,Metal);
        b.quad(w,r,q,p,graphite,Metal);
    }
    for(int i=0;i<3;++i){
        const float t=6.2831853f*i/3;
        const V p=center-.061f*up;
        b.tube(p,p+V(std::cos(t)*.288f,0,std::sin(t)*.288f),.012f,graphite,Metal,6);
    }
}
} // namespace Bike

inline void FluxBody(Builder& b){
    using namespace Bike;
    const V jade(.024f,.441f,.426f), deep(.023f,.11f,.159f), accent(.982f,.498f,.068f);
    // A narrow step-through dorsal frame above the power bus and belly pan.
    shell(b,0,graphite,Metal,{{-1.513f,.584f,.794f,.154f},{-.89f,.304f,.92f,.338f},
                             {-.13f,.21f,.73f,.224f},{.681f,.293f,.9f,.254f},{1.572f,.527f,.71f,.113f}});
    shell(b,0,jade,Paint,{{-1.56f,.695f,.999f,.226f},{-1.024f,.529f,1.052f,.374f},
                          {-.592f,.477f,.989f,.301f},{-.06f,.53f,.837f,.155f},
                          {.39f,.589f,1.05f,.198f},{1.378f,.672f,.821f,.114f}});
    shell(b,0,deep,Paint,{{-1.547f,.988f,1.047f,.221f},{-1.053f,1.016f,1.135f,.328f},
                          {-.692f,.955f,1.133f,.23f},{-.49f,.891f,.975f,.186f}});
    shell(b,0,carbon,Fabric,{{-.715f,.965f,1.132f,.21f},{-.554f,.84f,1.069f,.201f},
                             {-.319f,.779f,.949f,.186f},{.019f,.787f,.925f,.144f},
                             {.235f,.88f,1.008f,.119f}});
    shell(b,0,ivory,Paint,{{.182f,.887f,1.002f,.132f},{.517f,.815f,1.143f,.233f},
                           {1.126f,.65f,1.01f,.155f},{1.779f,.598f,.723f,.068f}});
    shell(b,0,deep,Paint,{{.598f,1.065f,1.165f,.163f},{1.169f,.93f,1.033f,.148f},
                          {1.776f,.694f,.754f,.052f}});
    shell(b,0,V(.054f,.238f,.326f),Glass,{{.493f,1.129f,1.34f,.151f},
                                         {.81f,1.071f,1.202f,.188f},{1.098f,.992f,1.062f,.118f}});
    controls(b,3,{0,1.067f,.404f},jade);
    saddle(b,3,accent);
    b.box({0,.674f,1.78f},{.05f,.039f,.011f},ice,Light,.008f);
    b.box({0,.942f,-1.563f},{.19f,.021f,.01f},brake,Light,.009f);
    for(float s:{-1.f,1.f}){
        // Sparse swept outriggers meet the duct wall, leaving the bore clear.
        const V rotor(s*.51f,.605f,1.049f);
        Bike::duct(b,rotor,jade);
        b.beam({s*.136f,.542f,.43f},{s*.498f,.6f,.708f},.065f,.063f,deep,Paint,.021f);
        b.beam({s*.073f,.632f,1.327f},{s*.253f,.615f,1.306f},.05f,.045f,graphite);
        b.box({s*.514f,.64f,1.429f},{.09f,.028f,.017f},ice,Light,.011f);
        // Dual, independently canted aft thrust pods. Each bell has a hot
        // annular lip around a recessed throat and a central plug.
        const float x=s*.564f;
        shell(b,x,jade,Paint,{{-1.401f,.417f,.92f,.23f},{-1.113f,.345f,.988f,.289f},
                              {-.654f,.407f,.951f,.273f},{-.333f,.503f,.759f,.166f}});
        shell(b,x,deep,Paint,{{-1.438f,.827f,.975f,.188f},{-1.109f,.889f,1.019f,.247f},
                              {-.65f,.86f,.997f,.18f},{-.369f,.711f,.793f,.125f}});
        shell(b,x,accent,Paint,{{-1.433f,.946f,.987f,.043f},{-1.131f,.97f,1.034f,.065f},
                                {-.664f,.95f,1.012f,.048f},{-.396f,.767f,.832f,.031f}});
        const V root(x,.664f,-1.305f), axis=glm::normalize(V(.109f*s,-.158f,-1.f));
        const auto aft=[&](float t){return root+axis*t;};
        b.cone(root,aft(.174f),.244f,.221f,graphite);
        b.cone(aft(.153f),aft(.335f),.215f,.157f,alloy);
        b.cone(aft(.32f),aft(.406f),.154f,.187f,graphite);
        b.tube(aft(.404f),aft(.416f),.165f,carbon,Matte);
        b.cone(aft(.411f),aft(.461f),.086f,.041f,alloy);
        if(b.detail){
            b.ring(aft(.416f),axis,.133f,.012f,ice,Light);
            b.ring(aft(.397f),axis,.178f,.013f,gold);
            b.ring(aft(.141f),axis,.229f,.014f,gold);
            for(int i=0;i<12;++i){
                const float t=6.2831853f*i/12;
                const V a=glm::normalize(glm::cross(axis,V(0,1,0)));
                const V out=a*std::cos(t)+glm::cross(axis,a)*std::sin(t);
                b.beam(aft(.158f)+out*.216f,aft(.315f)+out*.165f,.014f,.011f,graphite);
            }
        }
        b.box({x,.639f,-.328f},{.144f,.094f,.017f},carbon,Matte,.014f);
        // Strut knuckles, toe boards and articulated landing shoes.
        b.beam({s*.16f,.382f,-.065f},{s*.352f,.394f,.167f},.049f,.037f,graphite);
        shell(b,s*.368f,deep,Paint,{{-.277f,.394f,.463f,.059f},{.278f,.374f,.469f,.112f},
                                   {.45f,.465f,.58f,.081f}});
        if(!b.detail) continue;
        for(int i=0;i<5;++i){
            b.box({x,.567f+i*.036f,-.311f},{.128f,.007f,.012f},alloy,Metal);
            const float z=-1.17f+i*.084f;
            b.beam({s*.831f,.56f,z},{s*.852f,.754f,z-.093f},.019f,.016f,deep,Paint);
        }
        b.beam({s*.299f,.423f,-.714f},{s*.195f,.352f,.124f},.019f,.022f,gold);
        b.beam({s*.211f,.748f,.454f},{s*.332f,.677f,.699f},.012f,.013f,accent,Paint);
        b.box({s*.831f,.655f,-1.262f},{.033f,.019f,.071f},brake,Light,.014f);
        const V servo(x+.174f*s,.831f,-1.218f), lug=aft(.296f)+V(.151f*s,.075f,0);
        b.tube(servo,lug,.021f,alloy);
        b.tube(servo,glm::mix(servo,lug,.58f),.033f,graphite);
        b.tube(lug,lug+V(.037f*s,0,0),.033f,gold,Metal,8);
    }
}

inline void BikeStand(Builder& b,int model){
    using namespace Bike;
    for(float s:{-1.f,1.f}){
        if(model==2){
            // Broad centre stand keeps the parked bike upright on soft ground.
            const V stand(s*.172f,.363f,-.235f), shoe(s*.334f,.027f,-.329f);
            b.tube(stand,shoe,.019f,graphite);
            b.box(shoe,{.065f,.027f,.09f},graphite,Metal,.013f);
            if(b.detail){
                b.tube(stand,glm::mix(stand,shoe,.49f),.028f,alloy);
                b.tube({s*.204f,.45f,-.318f},glm::mix(stand,shoe,.63f),.009f,gold);
            }
            continue;
        }
        const V deep(.023f,.11f,.159f),accent(.982f,.498f,.068f);
        for(float end:{-1.f,1.f}){
            const V knee(s*.391f,.29f,.602f*end-.079f);
            const V foot(s*.487f,.068f,.837f*end-.079f);
            b.beam({s*.166f,.5f,.442f*end-.079f},knee,.061f,.049f,deep,Paint,.018f);
            b.tube(knee,foot,.034f,alloy);
            b.tube(knee,glm::mix(knee,foot,.56f),.056f,gold);
            b.tube(knee-V(.067f,0,0),knee+V(.067f,0,0),.061f,graphite);
            b.box({foot.x,.042f,foot.z},{.094f,.042f,.173f},graphite,Metal,.026f);
            if(!b.detail)continue;
            b.tube(foot,{.193f*s,.398f,.235f*end-.079f},.019f,graphite);
            b.tube(knee+V(.069f*s,0,0),knee+V(.077f*s,0,0),.035f,alloy,Metal,8);
            b.box({foot.x,.061f,foot.z+.133f},{.067f,.024f,.03f},accent,Paint,.012f);
        }
    }
}

inline void Kestrel(Builder& b){KestrelBody(b);BikeStand(b,2);}
inline void Flux(Builder& b){FluxBody(b);BikeStand(b,3);}
} // namespace Fleet
