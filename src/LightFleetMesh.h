#pragma once
#include "LightFleetParts.h"
#include "PeregrineMesh.h"
#include "SundiverMesh.h"
#include "VigilMesh.h"
#include "NacreMesh.h"
#include "KingfisherMesh.h"
#include "LyraMesh.h"
#include "KiteMesh.h"
#include "CirrusMesh.h"
#include "IbexMesh.h"
#include "SiroccoMesh.h"
#include "KestrelCabin.h"
#include "ShrikeMesh.h"

namespace LightFleetMesh {
namespace detail {

// Wren's flared fenders wrap the engine shoulders. Open gaps beneath
// the rails leave the transverse manoeuvring jets unobstructed.
inline void Wren(Builder& b){
    for(float s:{-1.f,1.f}){
        auto p=[s](float x,float y,float z){return V(x*s,y,z);};
        Shell(b,s,{
            {-6.39f,3.70f,.70f,.22f,.22f,graphite},{-6.19f,3.74f,.72f,.30f,.32f,wren.trim},
            {-5.63f,3.82f,.85f,.34f,.36f,wren.hull},{-4.78f,3.92f,1.03f,.46f,.40f,wren.hull},
            {-4.44f,3.96f,1.08f,.48f,.42f,graphite},{-4.30f,3.97f,1.08f,.49f,.42f,wren.hull},
            {-2.66f,4.f,1.08f,.5f,.42f,wren.hull},{-.42f,3.95f,1.08f,.47f,.42f,wren.trim},
            {.18f,3.88f,1.07f,.458f,.41f,wren.hull},{1.19f,3.68f,.97f,.42f,.37f,wren.hull},
            {1.68f,3.56f,.85f,.406f,.362f,wren.hull},{2.32f,3.39f,.49f,.38f,.35f,wren.hull},
            {2.74f,3.29f,.29f,.36f,.35f,graphite},{3.16f,3.25f,.18f,.34f,.29f,wren.trim}});
        // The plated saddle rolls from the roof into the exhaust housing.
        Shell(b,s,{
            {-4.56f,2.36f,.76f,.28f,.15f,graphite},{-4.18f,2.29f,.87f,.72f,.32f,wren.band},
            {-3.76f,1.96f,.98f,.39f,.39f,wren.hull},{-3.37f,1.96f,1.04f,.39f,.38f,wren.hull},
            {-3.21f,2.30f,1.12f,.73f,.38f,wren.trim},
            {-2.85f,2.28f,1.15f,.71f,.38f,wren.hull},{-1.75f,2.22f,1.17f,.65f,.37f,wren.hull},
            {-.54f,2.18f,1.13f,.61f,.34f,wren.hull},{-.16f,1.95f,1.09f,.38f,.32f,wren.hull},
            {.22f,1.95f,1.07f,.38f,.32f,wren.hull},{.52f,2.13f,1.03f,.56f,.32f,wren.hull},
            {1.44f,2.05f,.85f,.48f,.28f,wren.trim},{1.92f,1.90f,.66f,.33f,.20f,graphite}});
        // Twin links on each rail carry the load into the nacelle saddle.
        for(float z:{-4.18f,-1.15f,1.36f}){
            b.beam(p(2.66f,.54f,z),p(3.9f,.93f,z-.24f),.27f,.17f,steel,Metal,.052f);
            b.beam(p(1.46f,1.40f,z+.05f),p(3.91f,1.22f,z-.21f),.20f,.115f,wren.band,Enamel,.054f);
            if(b.detail)b.beam(p(1.54f,1.518f,z+.029f),p(3.63f,1.38f,z-.178f),.035f,.019f,wren.trim,Enamel);
        }
        const int n=b.detail?24:8;
        b.tube(p(3.25f,.18f,3.14f),p(3.25f,.18f,3.20f),.24f,graphite,Thermal,n);
        b.tube(p(3.25f,.18f,3.2f),p(3.25f,.18f,3.214f),.183f,wren.light,Lamp,n);
        b.box(p(3.7f,.70f,-6.392f),{.12f,.054f,.008f},Nav(s),Lamp);
        if(!b.detail)continue;
        for(int i=0;i<7;++i){
            float z=-3.68f+.21f*i;
            b.box(p(3.98f,1.48f,z),{.24f,.031f,.062f},graphite,Thermal,.015f);
            b.box(p(3.98f,1.512f,z-.039f),{.23f,.023f,.014f},silver,Metal);
        }
        b.beam(p(4.14f,1.5f,-2.06f),p(4.08f,1.5f,-.49f),.048f,.017f,graphite,Metal);
        b.beam(p(4.138f,1.52f,-2.f),p(4.084f,1.52f,-.56f),.029f,.007f,wren.light,Lamp);
    }
    // A low roof beacon behind the optical blister.
    b.box({0,1.87f,1.09f},{.66f,.09f,1.13f},graphite,Thermal,.073f);
    b.oval({0,1.89f,1.09f},{.61f,.32f,1.05f},wren.trim,Enamel);
    b.tube({0,1.98f,.78f},{0,2.29f,.78f},.29f,wren.band,Metal);
    b.tube({0,2.29f,.78f},{0,2.39f,.78f},.27f,wren.light,Lamp);
    b.cone({0,2.39f,.78f},{0,2.45f,.78f},.29f,.17f,silver,Metal);
}

// A double cranked lifting surface with an inset trailing flap. The
// high-visibility band follows the sweep instead of crossing the chord.
inline void Petrel(Builder& b){
    struct Section {float x,y,fore,aft,h;V tint;};
    constexpr Section wing[]={
        {1.6f,-.25f,2.98f,-3.39f,.32f,petrel.hull},{2.87f,-.39f,1.83f,-4.14f,.26f,petrel.hull},
        {4.29f,-.42f,1.34f,-5.12f,.22f,petrel.trim},{4.71f,-.39f,1.64f,-5.19f,.21f,petrel.band},
        {4.97f,-.35f,1.89f,-5.11f,.19f,petrel.hull},{5.41f,-.314f,2.32f,-4.82f,.18f,petrel.hull},
        {5.98f,-.254f,2.81f,-4.21f,.167f,petrel.hull},{6.76f,-.15f,3.31f,-3.06f,.159f,petrel.hull},
        {7.48f,-.08f,3.64f,-1.61f,.14f,petrel.hull},{8.22f,.02f,3.86f,-.19f,.12f,petrel.trim},
        {8.52f,.113f,3.933f,.45f,.11f,petrel.trim},{8.76f,.28f,3.98f,.99f,.09f,petrel.band},
        {9.f,.54f,4.f,1.44f,.056f,petrel.band}};
    for(float s:{-1.f,1.f}){
        const auto p=[s](float x,float y,float z){return V(x*s,y,z);};
        const auto edge=[&](const Section& a,float u,float h){
            return p(a.x,a.y+h*a.h,glm::mix(a.fore,a.aft,u));
        };
        for(int j=1;j<int(std::size(wing));++j){
            const Section& a=wing[j-1];const Section& c=wing[j];
            auto skin=[&](float u,float r,float v,float t,V tint,int mat=Enamel){
                const auto left=edge(a,u,r),right=edge(c,u,r),back=edge(c,v,t),base=edge(a,v,t);
                if(s>0)b.quad(left,right,back,base,tint,mat);
                else b.quad(left,base,back,right,tint,mat);
                if(j+1==int(std::size(wing)))b.tri(right,edge(c,.4f,0),back,steel,Metal);
            };
            skin(0,0,.037f,.51f,silver,Metal);
            skin(.037f,.51f,.063f,.66f,graphite,Thermal);
            skin(.063f,.66f,.32f,1.f,a.tint);
            skin(.32f,1,.735f,.52f,a.tint);
            skin(.735f,.52f,.75f,.5f,graphite,Thermal);
            skin(.75f,.5f,.96f,.18f,j<4?petrel.hull:petrel.trim);
            skin(.96f,.18f,1,-.18f,steel,Metal);
            skin(1,-.18f,.38f,-1,steel,Metal);
            skin(.38f,-1,0,0,a.tint);
        }
        // Stabilisers lean in over the tail. The split rudders protect
        // two rear-facing passive arrays below the trailing edge.
        Shell(b,s,{
            {-8,5.02f,-.10f,.15f,.18f,graphite},{-7.85f,5.02f,-.10f,.21f,.21f,petrel.trim},
            {-6.19f,4.98f,-.16f,.358f,.34f,petrel.hull},{-3.35f,4.85f,-.29f,.43f,.45f,petrel.hull},
            {-.52f,4.78f,-.32f,.36f,.244f,petrel.trim},{1.31f,4.72f,-.34f,.11f,.056f,steel}});
        for(float face:{-1.f,1.f}){
            auto fin=[&](float u,float t,float offset){
                return p(5.f-.85f*t+offset*(.12f-.075f*t),-.11f+3.41f*t,
                         glm::mix(-1.36f-4.97f*t,-7.46f-.31f*t,u));
            };
            auto panel=[&](float a,float c,float u,float v,V tint){
                b.quad(fin(u,a,face),fin(u,c,face),fin(v,c,face),fin(v,a,face),tint,Enamel);
            };
            panel(0,1,0,.07f,steel);
            panel(0,.70f,.07f,.74f,petrel.hull);
            panel(.70f,.82f,.07f,.74f,petrel.trim);
            panel(.82f,1,.07f,.74f,petrel.band);
            panel(0,1,.74f,.77f,graphite);
            panel(0,1,.77f,1,petrel.trim);
            const float u=face>0?0.f:1.f;
            b.quad(fin(u,0,-1),fin(u,1,-1),fin(u,1,1),fin(u,0,1),steel,Metal);
            if(face>0)b.quad(fin(0,1,-1),fin(0,1,1),fin(1,1,1),fin(1,1,-1),petrel.band,Enamel);
        }
        b.beam(p(8.944f,.553f,1.61f),p(8.944f,.568f,3.66f),.033f,.038f,Nav(s),Lamp);
        if(b.detail){
            for(int i=0;i<3;++i){
                float z=-6.47f+i*.34f;
                b.box(p(5.24f,-.13f,z),{.14f,.077f,.052f},graphite,Thermal,.024f);
            }
        }
    }
    // The sensor lance grows from the radome below the canopy sill.
    Shell(b,1,{
        {5.65f,0,-.18f,.67f,.28f,petrel.hull},{6.45f,0,-.15f,.59f,.208f,petrel.hull},
        {8.4f,0,-.146f,.384f,.163f,petrel.trim},{8.91f,0,-.146f,.34f,.15f,petrel.band},
        {9.19f,0,-.146f,.31f,.146f,petrel.trim},{11.94f,0,-.146f,.133f,.10f,graphite},
        {12.87f,0,-.146f,.073f,.066f,silver},{13.f,0,-.146f,.039f,.035f,graphite}});
}

// Three individual ore canisters per side mounted in a longitudinal
// cradle. Banding and external transfer pipes remain visible from above.
inline void Canisters(Builder& b,float s){
    const int n=b.detail?20:8;
    const auto p=[s](float z){return V(s*10.76f,.83f,z);};
    Shell(b,s,{
        {-10.f,10.7f,.85f,1.55f,1.72f,steel},{-9.51f,10.7f,.85f,2.21f,2.29f,manta.hull},
        {-8.47f,10.7f,.85f,2.46f,2.49f,graphite},{-8.1f,10.7f,.85f,2.36f,2.41f,steel}});
    for(int i=0;i<3;++i){
        const float z=-8.25f+7.04f*i;
        b.cone(p(z),p(z+.29f),1.63f,2.085f,graphite,Thermal,n);
        b.cone(p(z+.29f),p(z+.68f),2.085f,2.27f,steel,Metal,n);
        b.tube(p(z+.68f),p(z+6.20f),2.27f,manta.trim,Enamel,n);
        b.cone(p(z+6.2f),p(z+6.62f),2.27f,2.08f,steel,Metal,n);
        b.cone(p(z+6.62f),p(z+6.92f),2.08f,1.63f,graphite,Thermal,n);
        b.tube(p(z+6.86f),p(z+7.14f),1.54f,graphite,Thermal,n);
        for(float t:{1.07f,5.54f}){
            b.tube(p(z+t),p(z+t+.39f),2.39f,manta.hull,Enamel,n);
            if(b.detail)b.tube(p(z+t+.14f),p(z+t+.24f),2.41f,silver,Metal,n);
        }
        if(!b.detail)continue;
        b.tube(p(z+1.67f),p(z+2.33f),2.30f,manta.band,Enamel,n);
        for(int j=0;j<=i;++j)
            b.tube(p(z+2.63f+.29f*j),p(z+2.78f+.29f*j),2.30f,graphite,Thermal,n);
    }
    b.cone(p(12.70f),p(13.06f),2.20f,2.12f,manta.hull,Enamel,n);
    b.cone(p(13.06f),p(13.45f),2.12f,1.84f,manta.hull,Enamel,n);
    b.cone(p(13.45f),p(13.73f),1.84f,1.38f,manta.hull,Enamel,n);
    b.ring(p(13.74f),{0,0,1},1.18f,.055f,manta.band,Enamel);
    b.tube(p(13.73f),p(14.f),1.01f,graphite,Thermal,n);
    for(float h:{-.62f,2.31f}){
        b.box({s*13.17f,h,1.61f},{.49f,.31f,10.55f},steel,Metal,.16f);
        b.box({s*13.64f,h,1.61f},{.09f,.12f,10.35f},manta.band,Enamel);
    }
    for(int i=0;i<4;++i){
        const float z=-8.32f+7.04f*i;
        b.box({s*13.4f,.85f,z},{.58f,1.85f,.21f},manta.hull,Enamel,.13f);
        b.box({s*10.84f,3.14f,z},{1.99f,.22f,.25f},manta.hull,Enamel,.09f);
        for(float axis:{-1.f,1.f}){
            b.beam({s*12.39f,.85f+axis*2.28f,z},{s*13.53f,.85f+axis*1.41f,z},
                   .21f,.28f,manta.hull,Enamel,.09f);
        }
        if(b.detail || i==3){
            b.box({s*13.96f,.82f,z},{.033f,.79f,.105f},graphite,Thermal);
            b.box({s*13.995f,.82f,z},{.005f,.62f,.055f},i==3?Nav(s):manta.light,Lamp);
        }
    }
    b.tube({s*9.86f,3.35f,-8.39f},{s*9.86f,3.35f,12.93f},.17f,steel,Metal,n);
    for(int j=0;j<(b.detail?3:1);++j){
        const float z=4.87f*j-7.f;
        b.tube({s*9.86f,3.35f,z},{s*9.86f,3.35f,z+.26f},.25f,manta.band,Enamel,n);
    }
}

inline void Manta(Builder& b){
    for(float s:{-1.f,1.f}){
        Canisters(b,s);
        auto p=[s](float x,float y,float z){return V(x*s,y,z);};
        // Three load paths converge at the compressor. Keep the middle of
        // the foredeck clear from the pilot's eye through the bow glass.
        for(float z:{-3.66f,-1.13f,1.19f}){
            b.beam(p(1.68f,-.03f,z),p(9.4f,.28f,z),.49f,.49f,manta.hull,Enamel,.13f);
            b.beam(p(1.66f,.63f,z),p(8.92f,.86f,z),.29f,.12f,steel,Metal,.047f);
            if(b.detail)b.tube(p(1.72f,.88f,z),p(8.54f,1.02f,z),.082f,manta.band,Metal,8);
        }
        // An arched rib joins the tank rack to each collector arm.
        Shell(b,s,{
            {-8.87f,7.97f,.49f,.49f,.71f,graphite},{-7.28f,8.05f,.62f,.89f,1.16f,steel},
            {-5.69f,8.06f,.82f,1.01f,1.33f,manta.hull},{-3.74f,8.09f,1.f,1.04f,1.47f,manta.hull},
            {-2.86f,8.10f,1.08f,1.05f,1.53f,manta.band},{-2.39f,8.1f,1.10f,1.06f,1.54f,manta.hull},
            {.47f,8.1f,1.12f,1.06f,1.56f,manta.hull},{3.57f,8.1f,1.f,1.06f,1.52f,graphite},
            {6.61f,8.08f,.82f,.98f,1.38f,graphite},{9.4f,8.06f,.61f,.93f,1.18f,steel},
            {11.39f,7.95f,.54f,.84f,1.07f,manta.hull},{12.51f,7.93f,.46f,.73f,.71f,graphite}});
        auto axis=[&](float z){return p(6.5f,-.14f,z);};
        const int n=b.detail?20:8;
        b.tube(axis(-9.f),axis(24.68f),.874f,steel,Metal,n);
        for(int i=0;i<6;++i){
            const float z=-8.77f+5.52f*i;
            b.tube(axis(z),axis(z+4.62f),1.064f,i%3?manta.hull:graphite,Enamel,n);
            b.tube(axis(z+4.62f),axis(z+5.08f),1.138f,manta.band,Enamel,n);
            b.box(p(6.5f,1.08f,z+4.88f),{.61f,.24f,.26f},steel,Metal,.067f);
        }
        for(float rail:{-1.f,1.f}){
            const float x=6.5f+.43f*rail;
            b.tube(p(x,1.18f,-7.99f),p(x,1.18f,25.38f),.108f,manta.trim,Enamel,n);
            b.beam(p(x,1.16f,25.28f),p(x,.54f,26.0f),.12f,.12f,steel,Metal);
            if(!b.detail)continue;
            // The exposed end of the boom is a truss. Run the diagonals
            // outside the pressure vessel, anchored to both longerons.
            const float u=6.5f+1.153f*rail;
            for(float h:{.32f,-.60f}){
                b.beam(p(u,h,12.48f),p(u,h,25.9f),.086f,.084f,graphite,Thermal,.027f);
                for(float z:{12.67f,18.19f,23.71f})
                    b.beam(p(6.5f+rail*.94f,h,z),p(u,h,z),.13f,.099f,steel,Metal);
            }
            for(int j=0;j<10;++j){
                const float z=12.56f+1.32f*j;
                b.beam(p(u,j%2?.32f:-.60f,z),p(u,j%2?-.60f:.32f,z+1.32f),.066f,.058f,manta.trim,Enamel);
            }
        }
        b.cone(axis(24.42f),axis(25.71f),.82f,1.3f,graphite,Thermal,n);
        b.tube(axis(25.71f),axis(26.47f),1.30f,manta.band,Enamel,n);
        b.cone(axis(26.47f),axis(27.60f),1.22f,.924f,steel,Metal,n);
        b.tube(axis(27.60f),axis(27.68f),.83f,manta.light,Lamp,n);
        b.tube(axis(27.68f),axis(27.89f),.71f,graphite,Thermal,n);
        b.tube(axis(27.89f),Collector(s),.38f,V(.3f,1.18f,1.63f),Lamp,n);
        for(int j=0;j<8;++j){
            const auto u=Builder::circle(j,8);
            const V r(u.x,u.y,0);
            b.beam(axis(26.13f)+r*1.25f,axis(27.78f)+r*1.02f,.146f,.102f,manta.hull,Enamel,.056f);
        }
    }
}

// A thin ogee delta. The belly carries a continuous dark heat shield.
// Sample normals across the stations so the leading edge takes a single
// moving highlight even where the colour changes at the outer wrist.
inline void KestrelWing(Builder& b,float side){
    struct Station {float x,y,fore,aft,h;};
    constexpr Station span[]={
        {1.56f,-.445f,5.97f,-3.86f,.372f},{1.96f,-.478f,4.83f,-3.98f,.361f},
        {2.48f,-.495f,3.81f,-4.23f,.354f},{3.08f,-.49f,3.05f,-4.81f,.337f},
        {3.71f,-.468f,2.45f,-5.57f,.314f},{4.19f,-.43f,2.01f,-6.03f,.295f},
        {4.68f,-.409f,1.51f,-6.37f,.27f},{5.23f,-.396f,.87f,-6.52f,.243f},
        {5.72f,-.369f,.17f,-6.50f,.215f},{6.12f,-.334f,-.51f,-6.48f,.192f},
        {6.5f,-.282f,-1.29f,-6.54f,.167f},{6.85f,-.214f,-2.14f,-6.69f,.151f},
        {7.18f,-.126f,-3.03f,-6.91f,.128f},{7.5f,-.022f,-3.95f,-7.19f,.11f},
        {7.83f,.119f,-4.93f,-7.51f,.09f},{8.11f,.24f,-5.71f,-7.77f,.078f},
        {8.34f,.339f,-6.39f,-7.94f,.061f},{8.5f,.395f,-7.14f,-8.f,.047f}};
    constexpr glm::vec2 profile[]={
        {0,-.04f},{.007f,.28f},{.021f,.459f},{.035f,.583f},{.064f,.736f},
        {.145f,.912f},{.279f,1},{.43f,.942f},{.632f,.719f},{.738f,.54f},
        {.751f,.518f},{.926f,.174f},{.985f,.041f},{1,-.054f},{1,-.242f},
        {.66f,-.523f},{.316f,-.72f},{.095f,-.613f},{.018f,-.401f}};
    constexpr int last=int(std::size(span))-1,loop=int(std::size(profile));
    auto point=[&](int i,int j){
        const auto& a=span[i];const auto q=profile[(j+loop)%loop];
        return V(side*a.x,a.y+a.h*q.y,glm::mix(a.fore,a.aft,q.x));
    };
    struct Sample {V p,n;};
    std::array<Sample,loop> left{},right{};
    for(int i=0;i<=last;++i){
        if(!b.detail && i%2 && i!=last)continue;
        for(int j=0;j<loop;++j){
            const auto along=point(std::min(i+1,last),j)-point(std::max(0,i-1),j);
            const auto chord=glm::normalize(point(i,j+1)-point(i,j))+
                             glm::normalize(point(i,j)-point(i,j-1));
            right[j]={point(i,j),glm::normalize(glm::cross(along,chord))*side};
        }
        if(i)for(int j=0;j<loop;++j){
            const int k=(j+1)%loop;
            const bool heat=j<2 || j>=13;
            const bool slash=i==10 || i==11;
            const V tint=heat?graphite:j==2?silver:j==3?kestrel.band:j==9?graphite:
                         j==12?steel:slash?kestrel.trim:i>=16?graphite:kestrel.hull;
            const int material=heat?Thermal:j==2 || j==12?Metal:Enamel;
            auto emit=[&](const Sample& v){b.vertex(v.p,v.n,tint,material);};
            const auto& a=side>0?left:right;
            const auto& c=side>0?right:left;
            emit(a[j]);emit(c[j]);emit(c[k]);emit(c[k]);emit(a[k]);emit(a[j]);
            if(i==last)b.tri(V(side*8.5f,.395f,-7.53f),right[j].p,right[k].p,steel,Metal);
        }
        left=right;
    }
    b.tube({side*8.45f,.40f,-7.86f},{side*8.45f,.40f,-7.22f},.048f,Nav(side),Lamp,8);
}

inline void Kestrel(Builder& b){
    const V heat(.027f,.032f,.041f),copper=kestrel.band,ivory=kestrel.trim,red=kestrel.hull;
    // Dip the thermal nose below the glass sill, then sweep back to the
    // shoulders. Its entire top stays beneath the seated pilot's horizon.
    Shell(b,1,{
        {5.69f,0,-.177f,.659f,.283f,red},{6.18f,0,-.2f,.787f,.278f,red},
        {6.87f,0,-.216f,.859f,.269f,red},{7.81f,0,-.24f,.843f,.257f,ivory},
        {8.32f,0,-.252f,.791f,.246f,red},{9.16f,0,-.263f,.667f,.218f,red},
        {10.57f,0,-.285f,.431f,.184f,red},{12.46f,0,-.301f,.23f,.121f,heat},
        {14.34f,0,-.311f,.106f,.071f,steel},{14.92f,0,-.312f,.049f,.042f,heat},
        {15,0,-.312f,.016f,.014f,heat}});
    for(float s:{-1.f,1.f}){
        auto p=[s](float x,float y,float z){return V(s*x,y,z);};
        KestrelWing(b,s);
        Shell(b,s,{
            {1.73f,1.81f,-.36f,.23f,.44f,heat},{2.46f,1.88f,-.32f,.30f,.51f,red},
            {3.01f,1.85f,-.32f,.39f,.5f,red},{3.75f,1.58f,-.343f,.561f,.471f,red},
            {4.95f,1.29f,-.364f,.632f,.374f,red},{5.78f,1.04f,-.37f,.663f,.292f,red},
            {6.67f,.883f,-.37f,.57f,.222f,red},{7.81f,.676f,-.374f,.433f,.191f,ivory},
            {8.32f,.591f,-.366f,.373f,.17f,red},{9.39f,.485f,-.352f,.24f,.132f,red},
            {10.63f,.26f,-.33f,.134f,.084f,steel}});
        // Keep the collector axes common with the pulse renderer. The
        // tapered barrels curve beneath both transverse manoeuvring jets.
        const V muzzle=FighterMesh::Glow(s);
        Shell(b,s,{
            {-6.77f,4.68f,-.427f,.113f,.104f,heat},{-6.32f,4.68f,-.446f,.257f,.219f,steel},
            {-5.62f,4.68f,-.463f,.36f,.328f,red},{-3.43f,4.68f,-.478f,.435f,.391f,ivory},
            {-2.91f,4.68f,-.477f,.441f,.388f,red},{-.69f,4.68f,-.466f,.377f,.361f,red},
            {.68f,4.68f,-.407f,.312f,.31f,heat},{1.38f,4.68f,-.32f,.24f,.256f,steel},
            {1.96f,4.68f,-.262f,.204f,.209f,heat},{2.27f,4.68f,-.26f,.198f,.20f,copper},
            {2.43f,4.68f,-.26f,.17f,.17f,heat}});
        const V forward(0,0,1);
        const int n=b.detail?24:8;
        b.tube(muzzle-.21f*forward,muzzle-.037f*forward,.149f,steel,Metal,n);
        b.tube(muzzle-.037f*forward,muzzle,.103f,kestrel.light,Lamp,n);
        if(b.detail)b.ring(muzzle-.033f*forward,forward,.139f,.014f,heat,Thermal);

        // A pair of outward-canted tail planes rise from the delta.
        // The broad root follows the wing's upper camber down to the skin.
        struct Fin {float x,y,front,aft,w;V tint;};
        const Fin fins[]={
            {6.01f,-.35f,-2.69f,-6.38f,.179f,steel},{6.15f,.06f,-3.33f,-6.62f,.162f,red},
            {6.39f,.56f,-4.19f,-6.89f,.141f,red},{6.63f,1.19f,-4.91f,-7.22f,.112f,red},
            {6.86f,1.89f,-5.55f,-7.55f,.082f,ivory},{6.96f,2.23f,-5.82f,-7.69f,.066f,copper},
            {6.99f,2.32f,-5.91f,-7.72f,.063f,red},{7.11f,2.74f,-6.38f,-7.79f,.042f,heat},
            {7.15f,2.87f,-6.75f,-7.8f,.029f,heat}};
        auto fin=[&](const Fin& f,float u,float w){
            return p(f.x+f.w*w,f.y,glm::mix(f.front,f.aft,u));
        };
        for(int i=1;i<int(std::size(fins));++i){
            const auto& a=fins[i-1];const auto& c=fins[i];
            auto strip=[&](float u,float v,float x,float y,V tint){
                b.quad(fin(a,u,x),fin(c,u,x),fin(c,v,y),fin(a,v,y),tint,Enamel);
            };
            for(float face:{-1.f,1.f}){
                strip(0,.115f,0,face,heat);
                strip(.115f,.78f,face,.75f*face,a.tint);
                strip(.78f,.803f,.75f*face,.72f*face,graphite);
                strip(.803f,1,.72f*face,0,i<5?steel:a.tint);
            }
        }
        const auto& tip=fins[std::size(fins)-1];
        b.quad(fin(tip,0,0),fin(tip,.115f,1),fin(tip,1,0),fin(tip,.115f,-1),heat,Thermal);

        // The FTL radiator rails bridge the engine shoulders clear of
        // the vertical jets. Leave slots between the copper exchanger fins.
        Shell(b,s,{
            {-5.1f,3.23f,.21f,.14f,.073f,graphite},{-4.49f,3.15f,.46f,.281f,.268f,red},
            {-3.86f,3.14f,.6f,.392f,.37f,red},{-3.17f,3.16f,.65f,.43f,.4f,steel},
            {-.81f,3.16f,.65f,.43f,.4f,red},{-.27f,3.17f,.57f,.399f,.367f,ivory},
            {.13f,3.135f,.51f,.348f,.30f,red},{.92f,3.05f,.31f,.291f,.244f,red},
            {1.87f,3.f,.1f,.128f,.135f,heat}});
        b.box(p(3.16f,1.04f,-1.99f),{.237f,.039f,1.176f},heat,Thermal,.036f);
        if(!b.detail)continue;
        for(int i=0;i<15;++i){
            const float z=-3.04f+.15f*i;
            b.beam(p(2.965f,1.084f,z),p(3.35f,1.14f,z-.072f),.034f,.056f,copper,Metal,.012f);
        }
        for(float z:{-5.09f,-4.68f,-4.27f}){
            b.beam(p(4.38f,-.22f,z),p(4.98f,-.19f,z+.19f),.048f,.07f,heat,Thermal,.021f);
        }
    }
}

// A continuous high-aspect gull wing with photovoltaic bays set into the
// upper skin. Chord subdivisions share the same section at each spar,
// including the bus bars. No floating decals over a curved surface.
inline void SolarWing(Builder& b,float side){
    struct Section {float x,y,fore,aft,depth;};
    constexpr Section span[]={
        {2.86f,.34f,2.16f,-3.45f,.34f},{3.49f,.67f,2.81f,-3.86f,.48f},
        {4.61f,.97f,3.98f,-4.75f,.57f},{5.86f,1.42f,4.36f,-5.12f,.53f},
        {6.67f,1.91f,4.16f,-5.09f,.38f},{7.51f,2.23f,3.77f,-4.91f,.32f},
        {8.50f,2.44f,3.50f,-4.71f,.29f},{9.78f,2.49f,3.21f,-4.58f,.26f},
        {11.16f,2.38f,2.94f,-4.51f,.24f},{12.58f,2.18f,2.62f,-4.47f,.23f},
        {14.f,1.96f,2.25f,-4.48f,.20f},{15.44f,1.68f,1.81f,-4.55f,.19f},
        {16.88f,1.43f,1.27f,-4.73f,.18f},{18.32f,1.22f,.59f,-4.98f,.17f},
        {19.73f,1.14f,-.14f,-5.32f,.16f},{21.f,1.19f,-1.02f,-5.67f,.15f},
        {22.21f,1.34f,-1.88f,-5.99f,.14f},{23.28f,1.57f,-2.71f,-6.26f,.13f},
        {24.19f,1.86f,-3.53f,-6.49f,.12f},{24.98f,2.21f,-4.34f,-6.66f,.11f},
        {25.53f,2.57f,-5.04f,-6.76f,.09f},{25.84f,2.94f,-5.58f,-6.82f,.075f},
        {26.f,3.19f,-5.87f,-6.86f,.053f}};
    constexpr int last=int(std::size(span))-1;
    for(int i=0;i<last;++i){
        const auto& a=span[i];const auto& c=span[i+1];
        auto point=[&](float t,float u,float h){
            const V p(side*a.x,a.y+h*a.depth,glm::mix(a.fore,a.aft,u));
            const V q(side*c.x,c.y+h*c.depth,glm::mix(c.fore,c.aft,u));
            return glm::mix(p,q,t);
        };
        auto skin=[&](float lo,float hi,float front,float aft,float h0,float h1,V color,int mat){
            const V A=point(lo,front,h0),B=point(hi,front,h0),C=point(hi,aft,h1),D=point(lo,aft,h1);
            if(side>0)b.quad(A,B,C,D,color,mat);
            else b.quad(A,D,C,B,color,mat);
            if(i==last)b.tri(point(1,.4f,0),B,C,steel,Metal);
        };
        auto strip=[&](float front,float aft,float h0,float h1,V color,int mat=Enamel){
            skin(0,1,front,aft,h0,h1,color,mat);
        };
        const bool solar=i>=5 && i<19;
        const V enamel=i==4 || i==20?albatross.band:i>20?albatross.trim:albatross.hull;
        strip(0,.012f,0,.39f,graphite,Thermal);
        strip(.012f,.045f,.39f,.73f,silver,Metal);
        strip(.045f,.123f,.73f,.96f,enamel);
        strip(.123f,.142f,.96f,1,albatross.band);
        if(solar){
            // Each module has a separate gold collector at its inboard
            // edge. A fine electrical grid resolves on approach.
            const float seam=b.detail?.026f:.049f;
            skin(0,seam,.142f,.78f,1,.51f,i%4==1?albatross.band:steel,Metal);
            const int rows=b.detail?7:2;
            for(int j=0;j<rows;++j){
                const float u=float(j)/rows,v=float(j+1)/rows;
                const float r=u+(b.detail?.006f:.012f);
                auto cell=[&](float p,float q,V tint,int mat){
                    skin(seam,1,.142f+.638f*p,.142f+.638f*q,1-.49f*p,1-.49f*q,tint,mat);
                };
                cell(u,r,V(.188f,.282f,.39f),Metal);
                const V tint=glm::mix(V(.022f,.042f,.155f),V(.064f,.139f,.331f),
                                      .14f*((5*i+3*j)%7));
                cell(r,v,tint,Enamel);
            }
        }else strip(.142f,.78f,1,.51f,enamel);
        strip(.78f,.805f,.51f,.47f,graphite,Thermal);
        strip(.805f,.956f,.47f,.16f,enamel);
        strip(.956f,1,.16f,-.06f,albatross.trim);
        strip(1,.748f,-.06f,-.48f,steel,Metal);
        strip(.748f,.285f,-.48f,-.88f,solar?albatross.trim:enamel);
        strip(.285f,.086f,-.88f,-.75f,enamel);
        strip(.086f,0,-.75f,0,graphite,Thermal);
    }
    b.tube({side*25.91f,3.06f,-6.72f},{side*25.91f,3.06f,-5.84f},.081f,Nav(side),Lamp,9);
}

inline void Albatross(Builder& b){
    constexpr V ivory=albatross.hull,indigo=albatross.trim,gold=albatross.band;
    const int n=b.detail?32:10;
    for(float s:{-1.f,1.f}){
        SolarWing(b,s);
        // Two isolated optical benches provide a ten-metre baseline.
        // Their long axes run outside the cockpit glass and engine bells.
        auto p=[s](float z){return V(s*5.f,.31f,z);};
        Shell(b,s,{
            {-10.f,5,.61f,.37f,.39f,steel},{-9.85f,5,.61f,.55f,.56f,indigo},
            {-9.38f,5,.60f,.68f,.72f,ivory},{-8.49f,5,.59f,.89f,.88f,ivory},
            {-6.1f,5,.56f,1.18f,1.13f,ivory},{-4.86f,5,.56f,1.29f,1.23f,gold},
            {-4.52f,5,.56f,1.31f,1.25f,indigo},{-3.21f,5,.56f,1.39f,1.29f,ivory},
            {.43f,5,.56f,1.44f,1.29f,ivory},{2.84f,5,.53f,1.34f,1.19f,indigo},
            {3.27f,5,.51f,1.29f,1.12f,ivory},{4.73f,5,.46f,1.08f,.985f,ivory},
            {5.89f,5,.39f,.88f,.84f,gold},{6.26f,5,.37f,.85f,.79f,indigo},
            {6.95f,5,.31f,.756f,.719f,steel}});
        b.cone(p(6.88f),p(10.8f),.695f,.597f,ivory,Enamel,n);
        b.cone(p(10.8f),p(11.22f),.597f,.58f,gold,Metal,n);
        b.cone(p(11.22f),p(14.9f),.58f,.43f,indigo,Enamel,n);
        b.tube(p(14.90f),p(17.62f),.365f,steel,Metal,n);
        b.cone(p(17.62f),p(18.34f),.37f,.47f,ivory,Enamel,n);
        b.tube(p(18.34f),p(19.71f),.47f,ivory,Enamel,n);
        b.tube(p(19.71f),p(19.94f),.471f,gold,Metal,n);
        b.tube(p(19.94f),p(19.956f),.41f,graphite,Thermal,n);
        b.tube(p(19.956f),p(20.f),.135f,V(.058f,.255f,.375f),Lamp,n);
        if(b.detail){
            for(int j=0;j<4;++j){
                const float z=15.05f+.666f*j;
                b.tube(p(z),p(z+.089f),.421f,indigo,Enamel,n);
            }
            for(float r:{.155f,.252f,.331f})
                b.ring(p(19.973f),{0,0,1},r,.018f,albatross.light,Lamp);
        }
        // The canted aft rudder is a loft of elliptical slices with
        // separate tips, staggered survey markings and a rounded root.
        auto fin=[s](float t,float phase){
            const float end=-9.67f+.13f*t-.12f*std::sin(3.141593f*t);
            const float chord=5.64f-4.5f*t+.27f*std::sin(5.44f*t);
            return V(s*(5.f+1.21f*t+(.29f-.20f*t)*std::sin(phase)),
                     1.04f+3.56f*t,end+chord*(.5f+.5f*std::cos(phase)));
        };
        constexpr float levels[]={0,.13f,.29f,.47f,.60f,.63f,.79f,.88f,.955f,1};
        const int steps=b.detail?16:6;
        for(int i=0;i<steps;++i){
            const float a=6.2831853f*i/steps,c=6.2831853f*(i+1)/steps;
            for(int j=1;j<int(std::size(levels));++j){
                const float lo=levels[j-1],hi=levels[j];
                const V tint=j==5 || j==8?gold:j==1 || j>=6?indigo:ivory;
                if(s>0)b.quad(fin(lo,a),fin(lo,c),fin(hi,c),fin(hi,a),tint,Enamel);
                else b.quad(fin(lo,a),fin(hi,a),fin(hi,c),fin(lo,c),tint,Enamel);
            }
            b.tri(.5f*(fin(1,0)+fin(1,3.141593f)),fin(1,s*a),fin(1,s*c),silver,Metal);
        }
        if(!b.detail)continue;
        // Shadowed radiator slots and heat pipes along the outboard cheek.
        for(int i=0;i<11;++i){
            const float z=-2.78f+.255f*i;
            const V q(s*(6.44f+.013f*z),.55f,z);
            b.box(q,{.026f,.39f,.099f},graphite,Thermal,.012f);
            b.box(q+V(s*.029f,.018f,-.047f),{.01f,.35f,.018f},gold,Metal);
        }
    }
}

inline void Observatory(Builder& b){
    // A long zenith port over the aisle. Its sealed rim fits the raised
    // vault and leaves the EVA pack and all four headrests clear.
    constexpr float fore=1.70f,aft=-3.48f,half=.51f;
    for(float side:{-1.f,1.f}){
        b.box({side*half,1.755f,-.89f},{.046f,.096f,2.635f},albatross.trim,Enamel,.024f);
        b.box({side*.465f,1.742f,-.89f},{.012f,.071f,2.594f},albatross.band,Metal);
        if(b.detail)b.box({side*.492f,1.657f,-.89f},{.017f,.004f,2.53f},albatross.light,Lamp);
    }
    for(int j=0;j<=4;++j){
        const float z=glm::mix(aft,fore,.25f*j);
        b.box({0,1.766f,z},{.48f,.086f,.048f},steel,Metal,.023f);
        if(j==4)break;
        for(int k=0;k<(b.detail?8:2);++k){
            auto pane=[&](int col,float t){
                const float u=2.f*col/(b.detail?8:2)-1.f;
                return V(.46f*u,1.81f+.033f*(1-u*u),z+t*(fore-aft)*.25f);
            };
            b.quad(pane(k,0),pane(k,1),pane(k+1,1),pane(k+1,0),V(.024f,.094f,.171f),ExplorerMesh::Windscreen);
        }
    }
    if(!b.detail)return;
    // Inlaid brass meridian and a compass rose directly below the
    // skylight. The emblem sits flush above the deck treads.
    constexpr float y=ExplorerCabin::deck+.018f;
    const V center(0,y,-1.54f);
    for(int i=0;i<32;++i){
        const float angle=i*.19634954f;
        const V r(std::sin(angle),0,std::cos(angle)),t(r.z,0,-r.x);
        const V a=center+r*(i%4?.296f:.266f);
        const V c=center+r*.324f;
        b.quad(a-.006f*t,c-.006f*t,c+.006f*t,a+.006f*t,albatross.band,Cabin);
        if(i%4)continue;
        const V tip=center+r*(i%8?.167f:.25f),shoulder=center+r*.054f;
        b.tri(center,shoulder-.037f*t,tip,albatross.band,Cabin);
        b.tri(center,tip,shoulder+.037f*t,albatross.hull,Cabin);
    }
    for(float s:{-1.f,1.f}){
        const V a=center+V(0,0,s*.36f),c=center+V(0,0,s*(s>0?2.10f:2.84f));
        b.beam(a,c,.009f,.001f,albatross.band,Cabin);
    }
    // Survey chart and diffraction spectrum face each other across the
    // middle equipment bay, between the two rows of folding seats.
    for(float s:{1.f,-1.f}){
        auto p=[s](float z,float y,float d=0.f){return V(s*(1.484f-d),.475f+y,-1.54f+z);};
        b.box(p(0,0),{.018f,.382f,.521f},albatross.trim,Cabin,.014f);
        b.box(p(0,0,.019f),{.003f,.321f,.484f},V(.004f,.017f,.034f),Lamp);
        b.box(p(0,-.35f,.021f),{.004f,.008f,.409f},albatross.band,Metal);
        if(s>0){
            const V o=p(-.057f,0,.029f);
            for(float r:{.093f,.176f,.265f})b.ring(o,{1,0,0},r,.003f,V(.028f,.236f,.353f),Lamp);
            b.tube(o,o-V(.008f,0,0),.029f,albatross.band,Lamp,16);
            for(int i=0;i<9;++i){
                const float r=.093f+.085f*(i%3);
                const V v=o+V(-.004f,r*std::sin(i*4.1f),r*std::cos(i*4.1f));
                b.tube(v,v-V(.008f,0,0),.011f,albatross.light,Lamp,8);
            }
        }else for(int i=0;i<39;++i){
            const float z=.023f*(i-19);
            const float h=.035f+.077f*std::pow(std::sin(i*1.31f),2.f)+.108f*std::pow(std::sin(i*.34f),6.f);
            const V c=glm::mix(albatross.light,albatross.band,float(i)/38);
            b.box(p(z,h-.24f,.025f),{.002f,h,.007f},c,Lamp);
        }
    }
}

inline void CabinTrim(Builder& b,unsigned variant,const Scheme& paint){
    if(variant==Multiplayer::KestrelHull)return KestrelCabin::Append(b);
    // The raised surfaces stay within the existing wall handle envelope.
    // Petrel leaves both rows of jump seats and their restraints untouched.
    const bool crew=variant==Multiplayer::PetrelHull || variant==Multiplayer::AlbatrossHull;
    for(float s:{-1.f,1.f}){
        b.box({s*1.50f,-.89f,-1.39f},{.034f,.023f,3.06f},paint.light,Lamp);
        if(variant==Multiplayer::AlbatrossHull)continue;
        for(int j=0;j<5;++j){
            const float z=-4.14f+j*1.3f;
            b.box({s*.47f,1.552f,z},{.063f,.009f,.413f},paint.hull,Cabin);
            b.box({s*.47f,1.546f,z-.32f},{.062f,.008f,.024f},paint.light,Lamp);
        }
        if(crew)continue;
        // Recessed field instruments behind the pilot. Wren carries a row
        // of quick-release tools, while Manta carries mineral core tubes.
        const float z=s>0?-.24f:-1.54f;
        b.box({s*1.493f,.439f,z},{.026f,.391f,.528f},graphite,Cabin,.018f);
        for(int i=0;i<5;++i){
            const float t=z+(i-2)*.196f;
            const V shade=i%2?paint.trim:paint.hull;
            if(variant==Multiplayer::WrenHull){
                b.box({s*1.461f,.48f,t},{.012f,.228f,.055f},shade,Cabin,.009f);
                b.box({s*1.453f,.61f,t},{.009f,.072f,.072f},steel,Cabin,.006f);
                b.box({s*1.453f,.32f,t},{.009f,.043f,.062f},paint.band,Cabin);
            }else{
                const V a(s*1.475f,.20f,t),c(s*1.475f,.669f,t);
                b.tube(a,c,.027f,shade,Cabin,8);
                b.tube(c,c+V(0,.04f,0),.031f,paint.band,Cabin,8);
                b.tube(a,a+V(0,.045f,0),.031f,silver,Cabin,8);
            }
            b.box({s*1.459f,.126f,t},{.01f,.013f,.052f},paint.light,Lamp);
        }
    }
}
}

inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed,
                   unsigned variant,ShipLandingGear::Parts* movingGear=nullptr){
    // Draw, spawn preview and collision must all resolve the same airframe.
    if(variant==Multiplayer::PeregrineHull)
        return PeregrineMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::SundiverHull)
        return SundiverMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::VigilHull)
        return VigilMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::KingfisherHull)
        return KingfisherMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::LyraHull)
        return LyraMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::KiteHull)
        return KiteMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::CirrusHull)
        return CirrusMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::IbexHull)
        return IbexMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::SiroccoHull)
        return SiroccoMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::NacreHull)
        return NacreMesh::Append(batch,doors,ramp,detailed,movingGear);
    if(variant==Multiplayer::ShrikeHull)
        return ShrikeMesh::Append(batch,doors,ramp,detailed,movingGear);
    Fleet::Builder b{batch,detailed};
    const bool survey=variant==Multiplayer::AlbatrossHull;
    const bool snub=variant==Multiplayer::WrenHull,crew=variant==Multiplayer::PetrelHull || survey;
    const bool interceptor=variant==Multiplayer::KestrelHull;
    const auto& paint=survey?detail::albatross:snub?detail::wren:crew?detail::petrel:interceptor?detail::kestrel:detail::manta;
    if(survey){detail::Albatross(b);detail::Observatory(b);}
    else if(snub)detail::Wren(b);
    else if(crew)detail::Petrel(b);
    else if(interceptor)detail::Kestrel(b);
    else detail::Manta(b);
    if(detailed)detail::CabinTrim(b,variant,paint);
    // Use the bare pressure cell without Explorer wings. Keep door leaves
    // and telescoping ramp at the end of the batch for independent motion.
    const auto first=batch.size();
    const auto service=(snub || interceptor)?FleetArt::Service::Pilot:
                       crew?FleetArt::Service::Expedition:FleetArt::Service::Industrial;
    ExplorerMesh::Append(batch,doors,ramp,detailed,false,crew,false,service,ExplorerMesh::Airframe::Endurance,movingGear);
    if(survey){
        const int delta=Wayfarer::CutShaft(batch,int(first),doors,{-.51f,1.59f,-3.48f},{.51f,2.12f,1.70f});
        doors+=delta;ramp+=delta;
    }
    for(auto i=first;i<size_t(ramp);++i){
        auto& v=batch[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel)){
            if(c.r>.8f && c.g<.4f)c=paint.band;
            else if(c.r>.79f)c=paint.hull;
            else if(c.r>.55f)c=paint.trim;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c==V(.74f,.79f,.80f))c=paint.liner;
            else if(c==V(.16f,.23f,.28f))c=glm::mix(detail::graphite,paint.hull,.36f);
            else if(c==V(.95f,.21f,.038f) || c==V(.64f,.156f,.041f))c=paint.band;
        }else if(v.material==float(AstronautMesh::Lamp) && c==V(.035f,.42f,.63f)){
            c=paint.light*.58f;
        }
    }
}
}
