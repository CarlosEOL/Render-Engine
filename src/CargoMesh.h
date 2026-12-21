#pragma once
#include "CargoDeck.h"
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include "WayfarerHull.h"
#include "WayfarerSalon.h"
#include "WayfarerLift.h"
#include "GrandHull.h"
#include "HeavyFleetMesh.h"
#include "CarrierStern.h"
#include "MeridianDrive.h"
#include "CruiseHull.h"
#include "PassengerLift.h"

namespace CargoMesh {
namespace detail {
using V = glm::vec3;
using Fleet::Builder;
using ExplorerMesh::Enamel;
using ExplorerMesh::Thermal;
using AstronautMesh::Metal;
using AstronautMesh::Lamp;
inline constexpr V ceramic(.783f,.824f,.829f), ash(.435f,.519f,.568f);
inline constexpr V steel(.257f,.321f,.368f), graphite(.061f,.085f,.111f), tile(.027f,.043f,.057f);
inline constexpr V red(.973f,.163f,.049f), amber(1,.474f,.066f), cyan(.17f,.874f,1);
inline constexpr V X(1,0,0), Y(0,1,0), Z(0,0,1);

// One-sided paint marks, kept flush with the deck. All cargo fixtures are
// either inset or outside the usable width, including the hinge hardware.
inline void Paint(Builder& b, V center, float w, float d, V tint, int finish=Enamel)
{
    const V u=w*X, v=d*Z;
    b.quad(center-u+v,center+u+v,center+u-v,center-u-v,tint,finish);
}

inline void Arrows(Builder& b,V center,float width)
{
    for (float s : {-1.f,1.f}) {
        V a=center+.50f*Z, c=center+s*width*X-.35f*Z;
        if(s<0) std::swap(a,c);
        b.quad(a,c,c-.32f*Z,a-.32f*Z,amber,Enamel);
    }
}

// The loading passage is a pressure liner nested inside the rectangular
// structural girder. The smallest elliptic section also bounds EVA motion.
inline void PassageLiner(Builder& b,float s)
{
    using namespace CargoDeck;
    constexpr float back=front-.078f,end=threshold-.153f;
    constexpr int bays=4;
    constexpr float pitch=(end-back)/bays;
    const int n=b.detail?20:10;
    auto arc=[&](int k,float depth,float z){
        const float a=1.57079633f*k/n;
        return V(s*(archWidth+depth)*(k==n?0.f:std::cos(a)),
                 archSpring+(archRise+depth)*std::sin(a),z);
    };
    auto sweep=[&](int k,float r,float z,float t,float u,V color,int mat){
        V a=arc(k,r,z),c=arc(k,t,u),d=arc(k+1,t,u),e=arc(k+1,r,z);
        if(s>0)b.quad(a,c,d,e,color,mat);else b.quad(e,d,c,a,color,mat);
    };
    // Close the haunches at the cargo end with a continuous rolled lip.
    // Its outer edge runs behind the existing armoured bulkhead.
    for(int k=0;k<n;++k){
        const auto outer=[&](int j){
            const float t=float(j)/n;
            return V(s*2.107f*glm::min(1.f,2.f*(1.f-t)),
                     archSpring+2.16f*glm::min(1.f,2.f*t),back+.008f);
        };
        const V a=arc(k,.172f,back+.008f),c=arc(k+1,.172f,back+.008f);
        if(s>0)b.quad(a,c,outer(k+1),outer(k),steel,Metal);
        else b.quad(outer(k),outer(k+1),c,a,steel,Metal);
        sweep(k,.172f,back+.008f,.143f,back-.004f,graphite,Metal);
        sweep(k,.143f,back-.004f,.106f,back-.005f,amber,Lamp);
        sweep(k,.106f,back-.005f,.035f,back+.014f,ash,Metal);
        sweep(k,.035f,back+.014f,0,back+.042f,steel,Metal);
    }
    // Rounded compression frames divide replaceable acoustic shells.
    // Service lights are recessed above the handrails, clear of the hatch.
    for(int bay=0;bay<=bays;++bay){
        const float z=back+pitch*bay;
        const float lo=bay?z-.06f:z+.042f,hi=bay==bays?z:z+.082f;
        for(int k=0;k<n;++k){
            if(bay)sweep(k,.091f,z-.1f,0,lo,steel,Metal);
            sweep(k,0,lo,0,hi,ash,Metal);
            if(bay==bays)continue;
            sweep(k,0,hi,.091f,z+.122f,graphite,Metal);
            const bool lamp=k==n*3/5;
            const bool recess=k>=n/2 && k<n*7/10;
            sweep(k,.091f,z+.122f,.091f,z+pitch-.1f,
                  lamp?cyan:recess?tile:k>=n*9/10?steel:ash,lamp?Lamp:Metal);
        }
        const float mid=(lo+hi)*.5f;
        const float foot=Passage(mid);
        b.box({s*1.902f,(archSpring+foot)*.5f,mid},
              {.058f,(archSpring-foot)*.5f,(hi-lo)*.5f},steel,Metal,.018f);
        b.box({s*1.835f,.52f,mid},{.012f,.298f,.017f},cyan,Lamp);
        if(bay==bays)break;
        const float centre=z+.5f*pitch;
        const float base=Passage(centre);
        // The inset access lid and slotted return duct follow the rise
        // of the deck. Anchor each run of grab rail to its frame.
        b.box({s*1.946f,(archSpring+base)*.5f,centre},
              {.016f,(archSpring-base)*.5f,pitch*.5f-.055f},tile,Thermal);
        b.box({s*1.926f,.343f,centre},{.03f,.682f,.635f},steel,Metal,.026f);
        b.box({s*1.889f,.356f,centre},{.024f,.587f,.552f},ash,Metal,.021f);
        b.box({s*1.858f,.698f,centre},{.009f,.037f,.247f},tile,Metal,.008f);
        b.box({s*1.903f,base+.484f,centre},{.035f,.343f,.613f},graphite,Metal,.026f);
        b.box({s*1.856f,base+.209f,centre},{.014f,.022f,.505f},cyan,Lamp);
        if(b.detail)for(int row=0;row<5;++row)
            b.box({s*1.86f,base+.323f+row*.069f,centre},{.011f,.014f,.462f},steel,Metal);
    }
    for(int bay=0;bay<=bays;++bay){
        const float z=glm::clamp(back+pitch*bay,front,end-.046f);
        const V pin(s*railX,Passage(z)+.91f,z);
        b.tube(pin,pin+s*.123f*X,.032f,ash,Metal,8);
    }
    // A smaller reveal terminates at the original door without entering
    // the moving leaves or narrowing the clear 1.88 m aperture.
    b.box({s*1.124f,.016f,end-.039f},{.153f,1.075f,.035f},graphite,Metal,.026f);
    b.box({s*1.005f,.014f,end-.078f},{.024f,.94f,.009f},cyan,Lamp);
    b.box({s*.568f,1.213f,end-.039f},{.565f,.093f,.036f},steel,Metal,.024f);
    b.box({s*.463f,1.191f,end-.084f},{.398f,.023f,.01f},amber,Lamp);
}

inline void Flatbed(Builder& b)
{
    constexpr float w=CargoDeck::halfWidth, f=CargoDeck::front, r=CargoDeck::rear;
    constexpr float y=CargoDeck::floor, low=-ExplorerCabin::belly, end=f-3.f;
    constexpr float stern=(end+r)*.5f, mid=(f+r)*.5f, half=(f-r)*.5f;
    constexpr float guide=y+.022f;
    b.box({0,(y+low)*.5f,stern},{w,(y-low)*.5f,(end-r)*.5f},graphite,Metal);
    // Continuous threshold from the parking bays to the flight deck.
    b.box({0,(low+y)*.5f,(f+end)*.5f},{w,(y-low)*.5f,1.5f},graphite,Metal);
    constexpr float sill=ExplorerCabin::sill;
    auto point=[](float x,float z,float off=0.f){
        return V(x,CargoDeck::Passage(z)+off,z);
    };
    auto strip=[&](float x,float z,float width,float span,float height,V color,int mat){
        b.quad(point(x-width,z+span,height),point(x+width,z+span,height),
               point(x+width,z-span,height),point(x-width,z-span,height),color,mat);
    };
    strip(0,(f+sill)*.5f,2.f,(sill-f)*.5f,0,steel,Metal);
    b.box({0,(low+y)*.5f,(f+sill)*.5f},{2.f,(y-low)*.5f,(sill-f)*.5f},tile,Thermal);
    for(float s:{-1.f,1.f}){
        const float x=2*s;
        b.tri(point(x,f),point(x,sill),{x,y,sill},graphite,Metal);
        strip(s*1.12f,(f+sill)*.5f,.037f,3.08f,.012f,cyan,Lamp);
        strip(s*1.26f,(f+sill)*.5f,.054f,3.08f,.013f,amber,Enamel);
        PassageLiner(b,s);
        strip(s*1.568f,(f+sill)*.5f,.173f,3.075f,.007f,tile,Thermal);
        if(b.detail)for(int i=0;i<48;++i)
            strip(s*1.568f,f+.088f+i*.128f,.143f,.039f,.011f,steel,Metal);
        const float rail=CargoDeck::railX*s;
        b.beam(point(rail,f,.91f),point(rail,sill,.91f),CargoDeck::railHalf,CargoDeck::railHalf,ash,Metal);
    }
    for(int i=0;i<6;++i)
        strip(0,f+.51f+i*1.01f,1.71f,.019f,.004f,tile,Thermal);
    constexpr float pad=CargoDeck::landing;
    strip(0,pad,.94f,.94f,.015f,graphite,Metal);
    for(float s:{-1.f,1.f}){
        strip(.87f*s,pad,.025f,.89f,.021f,cyan,Lamp);
        strip(0,pad+s*.87f,.87f,.025f,.021f,cyan,Lamp);
        for(float dz:{-.28f,.13f}){
            const V a=point(0,pad+dz+.18f,.027f),c=point(.48f*s,pad+dz-.09f,.027f);
            const V step=point(0,pad+.12f)-point(0,pad);
            b.quad(a,c,c-step,a-step,amber,Lamp);
        }
    }

    // Four cargo positions, each with a painted parking envelope and a
    // centre reference. Large craft can straddle the markings.
    if(b.detail) {
        for(int ix=0;ix<10;++ix) for(int iz=0;iz<12;++iz){
            float x=(ix+.5f)*w*.2f-w, z=r+(iz+.5f)*(f-r)/12;
            if(iz==11 && (ix==4 || ix==5)) continue;
            const V surface=steel*(.65f+.021f*((ix*37+iz*11)%5));
            Paint(b,{x,y+.008f,z},w*.1f-.024f,(f-r)/24-.024f,surface,Metal);
            for(float edge : {-1.f,1.f})
                Paint(b,{x+edge*1.72f,y+.013f,z-1.68f},.086f,.124f,tile,Thermal);
        }
        for(float s : {-1.f,1.f})
            Paint(b,{s*3.f,y+.008f,f-2.f},.974f,1.973f,steel*.69f,Metal);
        Paint(b,{0,y+.008f,f-3.5f},1.986f,.477f,steel*.69f,Metal);
    } else {
        Paint(b,{0,y+.008f,stern},w,(end-r)*.5f,steel*.69f,Metal);
        for(float s : {-1.f,1.f})
            Paint(b,{s*(w+2)*.5f,y+.008f,(end+f)*.5f},(w-2)*.5f,1.5f,steel*.69f,Metal);
    }
    for(float s : {-1.f,1.f}) {
        Paint(b,{s*(w-.67f),guide,mid},.089f,half-.12f,amber);
        for(float region : {-1.f,1.f}) {
            const V bay(s*w*.5f,guide,mid+half*.46f*region-.76f);
            Paint(b,bay,.043f,5.88f,ash);
            for(float x : {-1.f,1.f}) for(float z : {-1.f,1.f}) {
                const V edge=bay+V(x*8.32f,0,z*9.84f);
                Paint(b,edge-x*1.46f*X,1.54f,.081f,ceramic);
                Paint(b,edge-z*1.54f*Z,.08f,1.46f,ceramic);
                if(b.detail){
                    Paint(b,edge-x*.43f*X-z*.43f*Z,.154f,.154f,amber,Lamp);
                    for(int k=1;k<=5;++k)
                        Paint(b,edge-z*(3.48f+k*.86f)*Z,k==3?.354f:.175f,.036f,ash);
                }
            }
            for(float z : {-1.f,1.f}) Arrows(b,bay+z*6.9f*Z,1.17f);
        }
        if(b.detail) for(float x : {1.134f,18.9f}) {
            Paint(b,{x*s,y+.028f,stern},.118f,(end-r)*.5f-.22f,tile,Thermal);
            for(int i=0;i<22;++i) {
                float z=r+1.48f+i*2.f;
                Paint(b,{x*s,y+.035f,z},.069f,.215f,ash,Metal);
                Paint(b,{x*s,y+.041f,z},.037f,.089f,graphite,Thermal);
            }
        }
    }
    for(int i=0;i<14;++i) Paint(b,{0,guide,r+1.67f+i*3.18f},.066f,.916f,amber);
}

// Gate coordinates start at the hinge. Positive run is aft along the
// deployed deck. The pressure skin and every pressed panel share this
// taper so the reveals never cross a second set of armour or the ground.
inline void LoadingRamp(Builder& b,unsigned variant)
{
    constexpr float w=CargoDeck::rampWidth*.5f,leaf=CargoDeck::leafLength;
    const float length=CargoDeck::GateLength();
    const bool onyx=variant==Multiplayer::ZenithOnyxHull;
    const bool survey=variant==Multiplayer::LongwaveHull;
    const bool faired=CargoDeck::FairedRamp(variant);
    const auto finish=CarrierStern::FinishFor(variant);
    const V accent=faired?finish.trim:survey?LongwaveMesh::copper:onyx?HeavyFleet::platinum:
                   Multiplayer::ZenithVariant(variant)?HeavyFleet::peacock:amber;
    const V glow=faired?finish.signal:survey?LongwaveMesh::aqua:onyx?HeavyFleet::cyan:amber;
    const V hull=survey?LongwaveMesh::slate:onyx?HeavyFleet::onyx:steel;
    auto skin=[](float x,float run,float relief=0.f){
        return V(x,-.224f+.013f*run-relief*(.102f-.009f*run),-run);
    };
    const V a(-w,0,0),c(w,0,0),d(w,0,-leaf),e(-w,0,-leaf);
    const V heel=skin(-w,.032f),foot=skin(w,.032f),port=skin(w,leaf),starboard=skin(-w,leaf);
    b.quad(a,c,d,e,steel,Metal);
    if(faired)CarrierStern::Skin(b,finish);
    else b.quad(heel,starboard,port,foot,graphite,Thermal);
    b.quad(heel,foot,c,a,graphite,Metal);
    b.quad(a,e,starboard,heel,steel,Metal);
    b.quad(c,foot,port,d,steel,Metal);

    // An actual slot at the end receives the retracted wedge. The two
    // lips clear its guide stripes above and wear shoe below.
    constexpr float pocket=18.96f,tipWidth=18.93f;
    const V lo(-pocket,-.087f,-leaf),hi(-pocket,-.023f,-leaf),span(2*pocket,0,0);
    b.quad(starboard,lo,lo+span,port,ash,Metal);
    b.quad(hi,e,d,hi+span,ash,Metal);
    b.quad(starboard,e,hi,lo,steel,Metal);
    b.quad(port,lo+span,hi+span,d,steel,Metal);
    const V recess(0,0,length-leaf+.08f);
    b.quad(lo,lo+recess,lo+span+recess,lo+span,tile,Thermal);
    b.quad(hi,hi+span,hi+span+recess,hi+recess,tile,Thermal);
    b.quad(lo,hi,hi+recess,lo+recess,tile,Thermal);
    b.quad(lo+span,lo+span+recess,hi+span+recess,hi+span,tile,Thermal);
    b.quad(lo+recess,hi+recess,hi+span+recess,lo+span+recess,tile,Thermal);

    // Recessed load-bearing cassettes replace the two intersecting sets
    // of box ribs. A rolled perimeter transfers loads to the hinge rail.
    if(!faired)for(int i=0;i<8;++i){
        const float x=(i-3.5f)*4.75f;
        auto corner=[&](int j,float inset,float depth){
            constexpr float xs[]={-1,-1,-1,-1,1,1,1,1};
            constexpr float zs[]={-1,-1,1,1,1,1,-1,-1};
            const bool bevel=(j+1)%4<2;
            return skin(x+xs[j]*(2.296f-inset-(bevel?.36f:0.f)),
                        4.72f+zs[j]*(4.29f-inset-(bevel?0.f:.36f)),depth);
        };
        for(int j=0;j<8;++j){
            const int k=(j+1)%8;
            auto rim=[&](float u,float h,float v,float t,V tint){
                b.quad(corner(j,u,h),corner(k,u,h),corner(k,v,t),corner(j,v,t),tint,Metal);
            };
            rim(0,0,.12f,.95f,hull);
            rim(.12f,.95f,.188f,.95f,j==3 || j==7?accent:ash);
            rim(.188f,.95f,.29f,.38f,graphite);
            b.tri(corner(j,.29f,.38f),corner(k,.29f,.38f),skin(x,4.72f,.38f),hull,Metal);
        }
        auto insert=[&](float mid,float run,float width,float h,float depth,V tint,int material){
            b.quad(skin(mid-width,run-h,depth),skin(mid-width,run+h,depth),
                   skin(mid+width,run+h,depth),skin(mid+width,run-h,depth),tint,material);
        };
        insert(x,2.28f,1.95f,.117f,.63f,graphite,Metal);
        insert(x,2.28f,1.29f,.042f,.91f,glow,Lamp);
        if(!b.detail)continue;
        for(float s:{-1.f,1.f}){
            insert(x+s*1.62f,2.28f,.153f,.042f,.91f,accent,Metal);
            // Chamfered longitudinal wear rails sit on the one skin.
            const float centre=x+s*1.55f;
            const V low=skin(centre,3.05f,.92f),high=skin(centre,7.52f,.92f);
            const V l0=skin(centre-.106f,2.91f,.38f),r0=skin(centre+.106f,2.91f,.38f);
            const V l1=skin(centre-.106f,7.66f,.38f),r1=skin(centre+.106f,7.66f,.38f);
            b.quad(l0,l1,high,low,steel,Metal);
            b.quad(r0,low,high,r1,steel,Metal);
            b.tri(l0,low,r0,steel,Metal);
            b.tri(l1,r1,high,steel,Metal);
        }
    }
    for(float s:{-1.f,1.f}){
        Paint(b,{s*(w-.38f),.012f,-leaf*.5f},.29f,leaf*.5f-.04f,accent);
        for(float lane:{1.14f,10.f})
            Paint(b,{s*lane,.015f,-leaf*.5f},.089f,leaf*.5f-.036f,ceramic);
        for(float z:{-3.f,-8.47f})Arrows(b,{s*10,.019f,z},1.29f);
        for(int i=0;i<7;++i)
            Paint(b,{s*(w-.38f),.019f,-.664f-1.34f*i},.078f,.31f,glow,Lamp);
    }
    if(b.detail)for(int i=0;i<8;++i){
        const float x=(i-3.5f)*4.75f;
        for(int k=0;k<18;++k){
            const V p(x,.006f,-(k+.5f)*leaf/18.f);
            Paint(b,p,2.215f,.079f,graphite,Thermal);
            Paint(b,p+.116f*Z,2.215f,.034f,ash,Metal);
        }
    }

    // A separate rigid draw range in both LODs. Its narrow toe ends at
    // y=0 exactly, including across the full width of the driving surface.
    const V left(-tipWidth,0,-leaf),right(tipWidth,0,-leaf);
    const V farLeft(-tipWidth,0,-length),farRight(tipWidth,0,-length);
    const V shoe(0,-.032f,-.003f);
    b.quad(left,right,farRight,farLeft,steel,Metal);
    b.quad(left+shoe,farLeft,farRight,right+shoe,graphite,Thermal);
    b.quad(left+shoe,right+shoe,right,left,graphite,Metal);
    b.tri(left,farLeft,left+shoe,steel,Metal);
    b.tri(right,right+shoe,farRight,steel,Metal);
    const float reach=length-leaf,mid=-(leaf+.5f*reach);
    for(int i=0;i<8;++i)for(int j=0;j<CargoDeck::toeTreads;++j)
        Paint(b,{(i-3.5f)*4.75f,.006f,-leaf-(j+.5f)*reach/CargoDeck::toeTreads},2.215f,.079f,graphite,Thermal);
    for(float s:{-1.f,1.f}){
        for(float lane:{1.14f,10.f})
            Paint(b,{s*lane,.015f,mid},.089f,.5f*reach-.036f,ceramic);
        Paint(b,{s*(w-.38f),.012f,mid},.29f,.5f*reach-.04f,accent);
        Paint(b,{s*(w-.38f),.019f,mid},.078f,.54f,glow,Lamp);
    }
}

// Revolved, open-throat bells. Every exit plane also serves as the origin
// for a matching plume in the propulsion pass.
inline void Nozzle(Builder& b,V center,V direction,float r,bool main=false)
{
    const ExplorerNozzles::Jet jet{center,direction,r};
    constexpr V copper(.54f,.301f,.14f), liner(.092f,.077f,.064f);
    // Only the main and lift banks have independent power channels.
    // Auxiliary ports show their dark liner until the plume pass fires.
    const int finish=main?ExplorerNozzles::mainGlow:direction.y<0?ExplorerNozzles::liftGlow:Metal;
    if(!b.detail || !main) {
        ExplorerNozzles::detail::Shell(b.vertices,jet,b.detail?18:10,{
            {1.26f*r,-.95f*r,steel},{1.12f*r,-.58f*r,graphite},
            {1.24f*r,-.095f*r,ash},{1.19f*r,0,ceramic},{r,0,steel},
            {.55f*r,-.384f*r,liner},{0,-.388f*r,finish==Metal?graphite:cyan,finish}});
        return;
    }
    ExplorerNozzles::detail::Shell(b.vertices,jet,32,{
        {1.27f*r,-1.08f*r,tile},{1.25f*r,-.95f*r,steel},
        {1.285f*r,-.93f*r,ash},{1.285f*r,-.84f*r,copper},
        {1.146f*r,-.79f*r,graphite},{1.072f*r,-.58f*r,steel},
        {1.127f*r,-.555f*r,ash},{1.128f*r,-.515f*r,copper},
        {1.245f*r,-.112f*r,steel},{1.256f*r,-.077f*r,tile},
        {1.222f*r,-.037f*r,ceramic},{1.081f*r,0,ash},{r,0,copper},
        {.984f*r,-.045f*r,tile},{.791f*r,-.189f*r,liner},
        {.688f*r,-.249f*r,copper},{.556f*r,-.389f*r,graphite},
        {.493f*r,-.431f*r,cyan,finish},{.398f*r,-.452f*r,steel},
        {0,-.462f*r,cyan,finish}},true);
    for(int j=0;j<16;++j) {
        const V v=Builder::circle(j,16);
        b.beam(center+r*(1.097f*v+.592f*Z),center+r*(1.256f*v+.087f*Z),
               .033f*r,.033f*r,j%4?ash:red,j%4?Metal:Enamel);
    }
}

inline void Propulsion(Builder& b,float s,bool meridian)
{
    // Armoured sponson extends forward into a reverse thruster. The three
    // lift outlets have an unobstructed downward path between the feet.
    const float x=24.8f*s;
    b.box({x,-.21f,-29.38f},{2.21f,1.305f,19.93f},graphite,Thermal,.45f);
    b.box({s*22.35f,-.44f,-34.45f},{1.44f,1.22f,24.49f},steel,Metal,.41f);
    b.cone({x,.34f,-12.f},{x,.34f,-7.18f},1.72f,1.09f,ceramic,Enamel,b.detail?18:9);
    Nozzle(b,{x,.34f,-6.45f},Z,.85f);
    for(float z : {-13.f,-29.f,-45.f}) {
        Nozzle(b,{x,-2.05f,z},-Y,1.4f);
        if(z<-40) continue;
        b.box({x,.264f,z},{2.416f,1.641f,2.554f},ceramic,Enamel,.625f);
        b.box({x,.276f,z},{2.452f,1.663f,.25f},red,Enamel,.162f);
        Nozzle(b,{x,2.22f,z},Y,.64f);
        Nozzle(b,{s*27.54f,0,z},s*X,.64f);
    }
    for(float z : {-21.f,-36.f}){
        const float span=z>-30?5.06f:3.96f;
        b.box({x,1.f,z},{2.05f,.514f,span},ash,Enamel,.286f);
        b.box({x,1.51f,z},{1.555f,.083f,span-.52f},tile,Thermal,.056f);
        b.box({s*27.026f,-.22f,z},{.104f,.653f,span-.34f},red,Enamel,.074f);
        if(!b.detail)continue;
        for(int k=0;k<11;++k){
            const float t=z+(k-5)*(span-.94f)*.2f;
            b.beam({x,1.565f,t-.14f},{x,1.788f,t+.17f},1.415f,.053f,steel,Metal,.031f);
        }
        for(float side : {-1.f,1.f}){
            V pt(x+side*1.82f,1.46f,z);
            b.tube(pt-(span-.35f)*Z,pt+(span-.35f)*Z,.091f,graphite,Metal,8);
        }
    }

    // Two staggered main engines per flank. The inner drive has a lifted
    // thrust line to clear the heavier outer bell and fixed landing skids.
    b.box({s*27.594f,-.184f,-50.7f},{1.77f,1.22f,8.341f},steel,Metal,.48f);
    for(bool outer : {false,true}) {
        const V mouth=outer?V(s*30,.48f,-61):V(x,1.2f,-63);
        const float r=outer?1.29f:2.1f;
        const int count=b.detail?24:10;
        auto stage=[&](float a,float ra,float c,float rc,V tint,int mat) {
            b.cone(mouth+(a*r)*Z,mouth+(c*r)*Z,ra*r,rc*r,tint,mat,count);
        };
        stage(.904f,1.277f,1.88f,1.49f,graphite,Thermal);
        stage(1.88f,1.49f,2.59f,1.513f,red,Enamel);
        stage(2.59f,1.513f,6.5f,1.48f,ceramic,Enamel);
        stage(6.5f,1.48f,7.45f,1.43f,graphite,Thermal);
        stage(7.45f,1.43f,9.97f,.969f,ash,Enamel);
        stage(9.97f,.969f,10.95f,.41f,red,Enamel);
        stage(10.95f,.41f,11.02f,.35f,graphite,Thermal);
        if(meridian)MeridianDrive::Exhaust(b,mouth,r);
        else Nozzle(b,mouth,-Z,r,true);
        if(!b.detail) continue;
        for(float t:{3.32f,5.79f,7.04f}){
            const float radial=t>7?1.504f:1.539f;
            stage(t,radial,t+.099f,radial,steel,Metal);
        }
        for(int k=0;k<8;++k) {
            const V v=Builder::circle(k,8);
            b.beam(mouth+r*(1.467f*v+2.61f*Z),mouth+r*(1.47f*v+6.51f*Z),
                   .063f*r,.067f*r,ash,Metal,.021f);
            b.beam(mouth+r*(1.452f*v+7.42f*Z),mouth+r*(.936f*v+10.f*Z),
                   .07f*r,.068f*r,graphite,Metal,.021f);
        }
        b.box(mouth+r*(1.498f*Y+4.537f*Z),r*V(.418f,.087f,1.266f),graphite,Thermal,.047f);
        for(int k=-3;k<=3;++k)
            b.box(mouth+r*(1.596f*Y+(4.537f+.316f*k)*Z),r*V(.361f,.033f,.09f),ash,Metal);
    }
    // Swept vertical stabilizer rooted in the engine bridge.
    const V root(s*27.797f,.72f,-51.3f), tip(s*28.789f,6.177f,-55.54f);
    auto foil=[&](float t,float side,float chord) {
        return glm::mix(root,tip,t)+side*glm::mix(.394f,.134f,t)*X+
               chord*glm::mix(5.18f,1.377f,t)*Z;
    };
    for(float side : {-1.f,1.f}) {
        auto skin=[&](float t,float u,V tint){
            b.quad(foil(t,side,side),foil(t,side,-side),foil(u,side,-side),foil(u,side,side),tint,Enamel);
        };
        skin(0,.43f,steel);skin(.43f,.74f,ceramic);skin(.74f,.91f,red);skin(.91f,1,graphite);
        b.quad(foil(0,-side,side),foil(0,side,side),foil(1,side,side),foil(1,-side,side),graphite,Metal);
    }
    b.quad(foil(1,-1,1),foil(1,1,1),foil(1,1,-1),foil(1,-1,-1),ash,Metal);
    b.box(tip+.049f*Y,{.094f,.053f,.456f},s<0?red:cyan,Lamp,.035f);
}

inline void Structure(Builder& b,float s,ShipLandingGear::Parts* movingGear)
{
    constexpr float w=CargoDeck::halfWidth, f=CargoDeck::front, r=CargoDeck::rear;
    constexpr float mid=(f+r)*.5f, span=(f-r)*.5f;
    // A broad delta shoulder ties the nose and outriggers together. The
    // centre four metres stay open from the cockpit hatch to the deck.
    auto section=[&](float x,float chord,float h){
        const float leading=-1.045f-.347f*x;
        return V(s*x,h,glm::mix(leading,f,chord));
    };
    auto patch=[&](V a,V c,V d,V e,V tint,int mat){
        if(s>0)b.quad(a,c,d,e,tint,mat);
        else b.quad(e,d,c,a,tint,mat);
    };
    auto shoulder=[&](float a,float c,V tint){
        auto band=[&](float t,float h,float u,float k,V color,int mat){
            patch(section(a,t,h),section(c,t,h),section(c,u,k),section(a,u,k),color,mat);
        };
        band(0,-1.21f,.17f,-.56f,graphite,Thermal);
        band(.17f,-.56f,.25f,-.34f,ash,Metal);
        band(.25f,-.34f,.68f,.155f,tint,Enamel);
        band(.68f,.155f,.74f,.155f,steel,Metal);
        band(.74f,.155f,1,-.07f,tint,Enamel);
        band(1,-.07f,1,-2.124f,steel,Metal);
        band(1,-2.124f,.22f,-2.124f,graphite,Thermal);
        band(.22f,-2.124f,0,-1.21f,tile,Thermal);
    };
    shoulder(2,4.13f,ash);shoulder(4.13f,6.15f,red);shoulder(6.15f,12.28f,ceramic);
    shoulder(12.28f,12.54f,graphite);shoulder(12.54f,18.72f,ceramic);
    shoulder(18.72f,19.61f,red);shoulder(19.61f,23.32f,ash);
    for(float x:{2.f,23.32f}) {
        const V center=section(x,.49f,-1);
        auto rim=[&](float t,float h,float u,float k){
            V a=section(x,t,h), c=section(x,u,k);
            if((x>2)==(s>0))std::swap(a,c);
            b.tri(center,a,c,steel,Metal);
        };
        rim(0,-1.21f,.17f,-.56f);rim(.17f,-.56f,.25f,-.34f);
        rim(.25f,-.34f,.68f,.155f);rim(.68f,.155f,.74f,.155f);
        rim(.74f,.155f,1,-.07f);rim(1,-.07f,1,-2.124f);
        rim(1,-2.124f,.22f,-2.124f);rim(.22f,-2.124f,0,-1.21f);
    }
    // Join the fixed bridge liner to the shoulder, outside the hatch tracks.
    b.box({s*1.82f,-.79f,-3.52f},{.22f,.54f,1.22f},steel,Metal,.095f);
    b.box({s*2.61f,-1.31f,-6.56f},{.61f,.861f,4.219f},graphite,Thermal,.121f);
    for(float x : {8.4f,15.47f}){
        const V pos=section(x,.69f,.121f);
        b.box(pos,{1.579f,.21f,.853f},steel,Metal,.158f);
        b.box(pos+.204f*Y,{1.336f,.062f,.662f},tile,Thermal,.05f);
        b.box(pos+V(0,-.075f,.859f),{1.181f,.057f,.066f},cyan,Lamp,.039f);
        if(b.detail)for(int i=-4;i<=4;++i)
            b.box(pos+V(i*.28f,.292f,0),{.079f,.065f,.57f},ash,Metal,.021f);
    }
    // Continuous side box girder with replaceable eight-metre cap plates.
    b.box({s*(w+.958f),-1.127f,mid},{.878f,1.093f,span},graphite,Metal,.184f);
    b.box({s*(w+.89f),.021f,mid},{.89f,.154f,span},tile,Thermal,.072f);
    for(int j=0;j<6;++j) {
        float z=r+(j+.5f)*span/3;
        V cap(s*(w+.913f),.128f,z);
        b.box(cap,{.886f,.122f,span/6-.066f},(j==0||j==5)?red:ceramic,Enamel,.088f);
        b.box({s*(w+.197f),-.85f,z},{.165f,.766f,3.755f},steel,Metal,.106f);
        b.box({s*(w+.038f),-.274f,z},{.037f,.078f,3.67f},amber,Enamel,.023f);
        b.box({s*(w+.045f),-.558f,z},{.045f,.055f,1.354f},j%2?amber:cyan,Lamp,.017f);
        b.box({s*(w+1.78f),-.731f,z},{.526f,1.429f,.308f},ash,Metal,.151f);
        if(!b.detail)continue;
        for(float end : {-1.f,1.f}) {
            V port=cap+V(0,.112f,end*2.948f);
            b.box(port,{.621f,.076f,.436f},graphite,Thermal,.051f);
            b.box(port+.089f*Y,{.417f,.023f,.126f},amber,Lamp,.015f);
        }
        for(int k=-4;k<=4;++k) {
            V p=cap+V(k*.044f,.13f,.468f*k);
            b.beam(p-V(.418f,0,.119f),p+V(.418f,0,.119f),.102f,.014f,graphite,Thermal);
        }
    }
    // The skid soles and the bottom of the platform share the land datum.
    const auto firstSkid=b.vertices.size();
    for(float z : {-18.f,-36.f,-53.f}){
        b.box({s*22.22f,-1.817f,z},{1.071f,.332f,2.137f},steel,Metal,.208f);
        b.box({s*22.22f,-2.103f,z},{1.232f,.147f,2.376f},tile,Thermal,.102f);
        if(b.detail) for(int j=-4;j<=4;++j)
            b.box({s*22.22f,-1.97f,z+j*.47f},{1.249f,.063f,.054f},ash,Metal);
    }
    ShipLandingGear::Take(movingGear,s<0?ShipLandingGear::LeftSkids:ShipLandingGear::RightSkids,b.vertices,firstSkid);
    // Fixed hinge bearings sit outside the swept rectangle of the cargo gate.
    const float x=CargoDeck::rampWidth*.5f;
    b.box({s*(x+.578f),-1.661f,r+.152f},{.489f,.454f,.724f},red,Enamel,.144f);
    b.tube({s*(x+.045f),CargoDeck::floor,r},{s*(x+1.33f),CargoDeck::floor,r},.328f,steel,Metal);
    b.box({s*(w+.726f),-.659f,r},{.46f,.099f,.114f},red,Lamp,.069f);
}

} // namespace detail

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,
                   int& cargoRamp,bool detailed=true,unsigned variant=0,int* chairs=nullptr,int* chairEnd=nullptr,
                   ShipLandingGear::Parts* movingGear=nullptr,int* fridgeEnd=nullptr)
{
    Fleet::Builder b{batch,detailed};
    const auto start=batch.size();
    detail::Flatbed(b);
    for(float s : {-1.f,1.f}) {
        detail::Structure(b,s,movingGear);
        detail::Propulsion(b,s,variant==Multiplayer::MeridianHull);
    }
    Wayfarer::Hangar(b,variant==0);
    GrandDeck::HangarLiner(b,variant==Multiplayer::VesperaHull);
    if(!variant)CarrierStern::Hold(b);

    Wayfarer::Salon(b,variant==Multiplayer::VesperaHull,Multiplayer::GrandYacht(variant),variant==0);
    Wayfarer::Shaft(b);
    if(Multiplayer::GrandYacht(variant)){
        const bool midnight=variant==Multiplayer::VesperaHull;
        for(size_t i=start;i<batch.size();++i){
            auto& v=batch[i];
            if(v.material!=float(ExplorerMesh::Enamel))continue;
            if(v.color.x>v.color.y*1.6f)v.color=midnight?Fleet::V(.92f,.34f,.12f):Fleet::V(.78f,.53f,.21f);
            else if(v.color.x>.48f)v.color*=midnight?Fleet::V(.105f,.16f,.23f):Fleet::V(1.12f,1.04f,.90f);
        }
        GrandDeck::Shell(b,midnight);
        // Reclaim the volume over the crew passage, including the former
        // enclosed lift and the hangar-facing wall of the reception gallery.
        Wayfarer::CutShaft(batch,int(start),int(batch.size()),{-6.24f,2.16f,-11.08f},{6.24f,7.96f,2.18f});

        CruiseHull::Build(b,midnight);
        PassengerLift::Shaft(b,int(start));
        int seats=0;
        GrandDeck::Append(batch,midnight,detailed,&seats);
        constexpr float z=GrandDeck::origin;
        seats+=Wayfarer::CutShaft(batch,int(start),seats,{-.82f,11.3f,z-.82f},{.82f,20.55f,z+.82f});
        seats+=Wayfarer::CutShaft(batch,int(start),seats,{-.82f,7.96f,z-.82f},{.82f,8.31f,z+.82f});
        if(chairs)*chairs=seats;
        if(chairEnd)*chairEnd=int(batch.size());
        GrandDeck::Salon{b,midnight}.coldDoors();
        if(fridgeEnd)*fridgeEnd=int(batch.size());
        Wayfarer::Well(b,ExplorerCabin::upperDeck,z,.82f);
        using namespace detail;
        for(float s:{-1.f,1.f}){
            const auto rim=midnight?Fleet::V(.86f,.34f,.167f):Fleet::V(.94f,.65f,.27f);
            const auto glow=midnight?Fleet::V(.66f,.51f,1.16f):Fleet::V(1.12f,.83f,.48f);
            b.box({s*.85f,12.f,z},{.03f,.64f,.82f},steel,Metal);
            b.box({0,12.f,z+s*.85f},{.88f,.64f,.03f},graphite,Metal);
            for(float y:{8.224f,12.676f,16.576f,20.476f}){
                b.box({s*.839f,y,z},{.025f,.006f,.864f},rim,19);
                b.box({0,y,z+s*.839f},{.813f,.006f,.025f},rim,19);
                b.box({s*.831f,y+.008f,z},{.009f,.002f,.671f},glow,Lamp);
                b.box({0,y+.008f,z+s*.831f},{.671f,.002f,.009f},glow,Lamp);
            }
            for(float t:{-1.f,1.f}){
                b.box({s*.86f,14.325f,z+t*.86f},{.035f,6.125f,.035f},graphite,Metal);
                b.box({s*.821f,14.325f,z+t*.86f},{.006f,6.11f,.016f},glow,Lamp);
                if(detailed)for(int k=0;k<26;++k){
                    const float y=8.45f+k*.46f;
                    b.box({s*.86f,y,z+t*.86f},{.046f,.029f,.046f},rim,19,.008f);
                }
            }
        }
    }
    HeavyFleet::Build(b,variant,start);
    if(CargoDeck::FairedRamp(variant))CarrierStern::Surround(b,CarrierStern::FinishFor(variant));
    const int cockpit=int(batch.size());
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,false,false,FleetArt::Service::Carrier,
                         ExplorerMesh::Airframe::CarrierDeck,movingGear,Multiplayer::GrandYacht(variant));
    Wayfarer::OpenShaft(batch,cockpit,doors,ramp);
    cargoRamp=int(batch.size());
    detail::LoadingRamp(b,variant);
}

} // namespace CargoMesh
