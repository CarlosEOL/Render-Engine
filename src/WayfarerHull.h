#pragma once
#include "VehicleBuilder.h"
#include "ExplorerMesh.h"

namespace Wayfarer {
inline void Hangar(Fleet::Builder& b)
{
    using V=Fleet::V;
    using AstronautMesh::Metal;
    using AstronautMesh::Lamp;
    using ExplorerMesh::Enamel;
    using ExplorerMesh::Thermal;
    using ExplorerMesh::Windscreen;
    const V porcelain(.808f,.837f,.835f), pearl(.606f,.676f,.71f), alloy(.31f,.394f,.448f);
    const V ink(.026f,.046f,.069f), shale(.071f,.122f,.161f), navy(.03f,.133f,.205f);
    const V glass(.023f,.195f,.267f), red(.963f,.164f,.048f), amber(1,.446f,.056f);
    const V ice(.375f,.892f,1), warm(1,.83f,.644f);
    const V X(1,0,0),Y(0,1,0),Z(0,0,1);
    // Half-sections run from the bow to the aftermost hangar frame. The
    // shoulder sweeps inboard of the lift jets and tapers into the drives.
    struct Frame { float z,width,crown,base,keel; };
    constexpr Frame frames[]={
        {5.96f,4.08f,7.89f,6.48f,6.28f}, {3.91f,5.91f,7.89f,4.58f,4.23f},
        {1,8.21f,7.89f,2.24f,2.76f}, {-2,11.96f,7.89f,.65f,2.36f},
        {-5,17.09f,7.89f,-.27f,2.31f}, {-8.6f,21.12f,7.89f,-.29f,2.91f},
        {-10.95f,22.17f,7.89f,-.29f,3.15f}, {-18,22.66f,7.89f,.08f,0},
        {-24,22.87f,8.37f,.08f,0}, {-31,22.66f,8.54f,.08f,0},
        {-40,22.48f,8.42f,.08f,0}, {-47,22.96f,8.24f,.08f,0},
        {-54,22.51f,7.99f,.08f,0}, {-57.68f,21.93f,7.63f,.08f,0}
    };
    constexpr int count=int(sizeof(frames)/sizeof(Frame));
    constexpr int throat=6;
    constexpr float roofY=7.31f;
    for(float s:{-1.f,1.f}){
        auto face=[&](V a,V c,V d,V e,V tint,int mat){
            if(s>0)b.quad(a,c,d,e,tint,mat);
            else b.quad(e,d,c,a,tint,mat);
        };
        // Curved ceramic upper fairing, a recessed optical belt and a
        // reverse-chined heat shield. Keep the leading edge below the salon.
        auto point=[&](int i,float u,float v){
            const auto& f=frames[i];
            return V(s*f.width*u,glm::mix(f.base,f.crown,v),f.z);
        };
        for(int i=0;i<count-1;++i){
            int j=i+1;
            auto strip=[&](float u,float v,float a,float h,V tint,int mat=Enamel){
                face(point(i,u,v),point(i,a,h),point(j,a,h),point(j,u,v),tint,mat);
            };
            // The central cutout is entirely under the salon's lift well.
            auto axis=[&](int k){
                return V(k>4?0:s*1.56f,frames[k].crown,frames[k].z);
            };
            face(axis(i),point(i,.41f,1),point(j,.41f,1),axis(j),porcelain,Enamel);
            strip(.41f,1,.583f,.993f,i==7?red:porcelain);
            strip(.583f,.993f,.604f,.985f,navy);
            strip(.604f,.985f,.618f,.985f,red);
            strip(.618f,.985f,.785f,.974f,i==11?red:pearl);
            strip(.785f,.974f,.854f,.947f,porcelain);
            strip(.854f,.947f,.913f,.891f,pearl);
            strip(.913f,.891f,.952f,.812f,alloy,Metal);
            strip(.952f,.812f,.957f,.777f,ink,Thermal);
            strip(.957f,.777f,.951f,.609f,glass,Windscreen);
            strip(.951f,.609f,.974f,.573f,ink,Thermal);
            strip(.974f,.573f,.991f,.54f,i==1 || i==10?ice:red,i==1 || i==10?Lamp:Enamel);
            strip(.991f,.54f,1,.416f,navy);
            strip(1,.416f,.989f,.236f,shale,Metal);
            strip(.989f,.236f,.956f,.076f,alloy,Metal);
            strip(.956f,.076f,.92f,0,ink,Thermal);
            if(i<throat){
                auto lip=[&](int k){return V(s*(k>=4?2.f:1.58f),frames[k].keel,frames[k].z);};
                face(point(i,.92f,0),lip(i),lip(j),point(j,.92f,0),shale,Thermal);
                if(i>=4){
                    V a=lip(i),c=lip(j);
                    face(a,V(a.x,-.42f,a.z),V(c.x,-.42f,c.z),c,alloy,Metal);
                }
            }else{
                // Close the two lips above the windows and sill. The liner
                // has genuine openings aligned with the exterior glazing.
                strip(.92f,0,.915f,.044f,shale,Metal);
                strip(.915f,.044f,.915f,.586f,pearl);
                strip(.915f,.586f,.949f,.609f,alloy,Metal);
                strip(.949f,.609f,.955f,.777f,glass,Windscreen);
                strip(.955f,.777f,.915f,.794f,alloy,Metal);
                strip(.915f,.794f,.915f,.849f,pearl);
                V inner(s*20,roofY,frames[i].z), aft(s*20,roofY,frames[j].z);
                face(point(i,.915f,.849f),inner,aft,point(j,.915f,.849f),shale,Metal);
                face(inner,V(0,roofY,inner.z),V(0,roofY,aft.z),aft,shale,Metal);
            }
            if(!b.detail)continue;
            // Narrow joints in the outer armour and glazed mullions.
            for(int k=0;k<3;++k){
                float t=k/3.f;
                V a=glm::mix(point(i,.961f,.786f),point(j,.961f,.786f),t);
                V c=glm::mix(point(i,.959f,.596f),point(j,.959f,.596f),t);
                b.beam(a,c,.112f,.112f,ink,Metal);
            }
            V a=point(i,.627f,.990f),c=point(i,.847f,.956f);
            b.beam(a,c,.037f,.038f,shale,Metal);
            V shield=point(i,1.002f,.396f),rear=point(j,1.002f,.396f);
            b.beam(shield,rear,.052f,.061f,alloy,Metal);
        }
        // Aft arch and front bulkhead, both recessed from the moving gate.
        const int last=count-1;
        const float back=frames[last].z;
        b.box({s*10.43f,7.38f,back+.15f},{10.43f,.364f,.162f},shale,Metal,.082f);
        b.box({s*20.534f,3.638f,back+.168f},{.531f,3.614f,.24f},alloy,Metal,.128f);
        b.box({s*10.f,7.21f,back-.018f},{8.86f,.065f,.042f},ice,Lamp);
        b.box({s*11.f,3.474f,-10.77f},{8.977f,3.936f,.168f},pearl,Enamel,.106f);
        b.box({s*1.02f,5.253f,-10.77f},{1.033f,2.122f,.168f},alloy,Metal,.067f);
        b.box({s*2.071f,1.357f,-8.02f},{.064f,1.652f,2.943f},shale,Metal);
        b.box({s*2.014f,1.914f,-8.02f},{.014f,.037f,2.686f},ice,Lamp);
        b.box({s*11.f,3.765f,-10.955f},{8.68f,.608f,.042f},navy,Enamel);
        b.box({s*11.f,3.017f,-10.955f},{8.68f,.065f,.042f},red,Enamel);
        b.box({s*1.334f,3.478f,-10.956f},{.669f,.063f,.039f},amber,Lamp);
        auto prow=[&](float t,float h){return point(0,t,h);};
        face(prow(0,1),prow(0,0),prow(.954f,0),prow(.954f,1),shale,Thermal);
        b.box({s*2.f,7.208f,5.979f},{1.756f,.083f,.036f},ice,Lamp,.026f);
        // Exposed sandwich construction along the aft edge of the shell.
        auto rim=[&](float u,float v,float x,float y){
            V a=point(last,u,v),c=point(last,x,y),pivot(s*20.13f,7.06f,back);
            if(s>0)b.tri(a,c,pivot,alloy,Metal);
            else b.tri(c,a,pivot,alloy,Metal);
        };
        rim(0,1,.583f,.993f);rim(.583f,.993f,.785f,.974f);
        rim(.785f,.974f,.854f,.947f);rim(.854f,.947f,.913f,.891f);
        rim(.913f,.891f,.957f,.777f);rim(.957f,.777f,1,.416f);
        rim(1,.416f,.989f,.236f);rim(.989f,.236f,.92f,0);
        // The roof stays clear of the salon. A swept red Keelworks K on
        // twin dark cooling spines can be read in chase view and from orbit.
        V rail(6.32f*s,8.112f,-36.62f);
        b.box(rail,{2.376f,.657f,15.94f},navy,Enamel,.628f);
        b.box(rail+.617f*Y,{1.852f,.132f,13.533f},ink,Thermal,.099f);
        b.box(rail+V(0,.76f,5.3f),{1.827f,.027f,3.21f},porcelain,Enamel);
        b.box(rail+V(-.972f,.818f,5.3f),{.261f,.045f,2.495f},red,Enamel);
        for(float t:{-1.f,1.f})
            b.beam(rail+V(-.92f,.814f,5.31f),rail+V(1.254f,.814f,5.31f+t*2.46f),.298f,.043f,red,Enamel);
        if(b.detail){
            for(int k=0;k<25;++k){
                const float z=-12.508f+1.024f*k;
                if(z>1.5f && z<9.1f)continue;
                b.beam(rail+V(0,.727f,z-.24f),rail+V(0,1.024f,z+.185f),
                       1.576f,.072f,alloy,Metal);
            }
            for(float edge:{-1.f,1.f}){
                b.box(rail+V(2.006f*edge,.568f,0),{.041f,.037f,14.62f},amber,Lamp);
            }
        }
        // Compression frames sit just outside the loading envelope. Broad
        // light panels alternate with recessed service ducts above the lanes.
        b.box({s*17.68f,7.194f,-34.27f},{.481f,.128f,23.24f},ink,Thermal,.064f);
        b.box({s*17.68f,7.052f,-34.27f},{.118f,.022f,23.11f},ice,Lamp);
        if(!b.detail){
            b.box({s*7.5f,7.25f,-34.27f},{.296f,.077f,23.11f},warm,Lamp);
            continue;
        }
        for(int bay=0;bay<6;++bay){
            const float pitch=7.736f;
            const float z=-11.11f-bay*pitch;
            const float center=z-.5f*pitch;
            b.box({s*20.392f,3.476f,z},{.363f,3.469f,.246f},alloy,Metal,.117f);
            b.box({s*20.101f,3.607f,z},{.078f,2.983f,.156f},shale,Metal,.046f);
            b.box({s*20.036f,2.761f,z},{.033f,1.622f,.066f},ice,Lamp,.022f);
            b.box({s*20.247f,1.34f,center},{.21f,1.031f,3.706f},navy,Enamel,.12f);
            b.box({s*20.067f,1.868f,center},{.055f,.109f,3.576f},amber,Enamel);
            for(float edge:{-1.f,1.f}){
                V low(s*20.244f,2.25f,center+edge*3.633f),high(s*20.244f,6.919f,center);
                b.beam(low,high,.151f,.117f,porcelain,Enamel,.039f);
                b.beam(low-.18f*s*X,high-.18f*s*X,.036f,.051f,alloy,Metal);
                b.box({s*20.066f,.892f,center+edge*2.457f},{.041f,.197f,.758f},ink,Thermal);
            }
            b.box({s*10.09f,6.972f,z},{10.082f,.301f,.194f},alloy,Metal,.087f);
            b.box({s*10.f,6.704f,z},{9.875f,.046f,.183f},ink,Thermal);
            b.box({s*10.f,6.657f,z},{8.675f,.023f,.052f},ice,Lamp);
            for(float x:{3.12f,10.14f,14.526f}){
                b.box({s*x,7.289f,center},{1.616f,.081f,3.534f},pearl,Enamel,.055f);
                b.box({s*x,7.192f,center},{.372f,.064f,2.97f},shale,Metal,.033f);
                b.box({s*x,7.127f,center},{.201f,.022f,2.838f},warm,Lamp);
            }
            for(float p : {-1.f,1.f}) {
                V a(s*(6.524f+p*.34f),7.057f,z-.11f);
                b.tube(a,a-(pitch-.22f)*Z,.087f,p>0?alloy:red,Metal,8);
            }
            for(int j=-3;j<=3;++j)
                b.box({s*6.524f,7.132f,center+j*.97f},{.767f,.173f,.056f},ink,Metal);
        }
    }
    // Fair the belly over the pilot without crossing the reserved lift
    // footprint (x +/-1.5 and z -4 .. -1). The upper seam lies in the salon floor.
    auto bridge=[&](float a,float h,float half,float z,float k,float width){
        b.quad({-half,h,a},{-width,k,z},{width,k,z},{half,h,a},shale,Metal);
    };
    bridge(5.96f,6.28f,1.58f,3.91f,4.23f,1.58f);
    bridge(3.91f,4.23f,1.58f,1,2.76f,1.58f);
    bridge(1,2.76f,1.58f,-.94f,2.5013f,1.58f);
    bridge(-4.06f,2.326f,1.869f,-5,2.31f,2);
    bridge(-5,2.31f,2,-8.6f,2.91f,2);
    bridge(-8.6f,2.91f,2,-10.95f,3.15f,2);
}
} // namespace Wayfarer
