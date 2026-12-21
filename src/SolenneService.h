#pragma once
#include "LuxuryLayout.h"
#include "VehicleBuilder.h"

namespace LuxuryMesh {
// Joined profiles give the food soft contours without the internal caps
// of stacked cylinders. Radii and heights are in metres from the grip.
struct ServingRing {float y,r;glm::vec3 tint;float crumble=0;};
template<size_t N>
inline void ServingProfile(Fleet::Builder& b,glm::vec3 center,int finish,
                           const ServingRing (&profile)[N],int sides=32){
    using V=glm::vec3;
    b.sweep<N-1>(b.detail?sides:8,N-1,true,[&](auto& row,V q){
        const V radial(q.x,0,-q.y),up(0,1,0);
        const float grain=b.detail?std::sin(32*q.x+17*q.y)*std::cos(13*q.x-27*q.y):0;
        for(size_t i=0;i<N;++i){
            const auto& p=profile[i];
            const auto& a=profile[i?i-1:0];
            const auto& c=profile[i+1<N?i+1:i];
            const V n=glm::normalize(radial*(c.y-a.y)-up*(c.r-a.r));
            const float crumb=p.crumble*grain;
            row[i]={center+radial*(p.r+.0011f*crumb)+up*(p.y+.00045f*crumb),
                    i==0?-up:i+1==N?up:n,p.tint*(1.f+.19f*crumb),0,float(finish)};
        }
    });
}

// Table settings and the item raised to the mouth share a single model.
// The origin is the grip, with the rim or the end of a skewer above it.
inline void Serve(Fleet::Builder& b,glm::vec3 centre,int item,bool onTray=false){
    using V=glm::vec3;
    const V up(0,1,0),silver(.696f,.757f,.808f),gold(.968f,.677f,.238f);
    const V cream(.997f,.894f,.669f),cocoa(.163f,.051f,.024f);
    auto turn=[&](float y,float top,float r,float end,V tint,int material=Fleet::Matte){
        b.cone(centre+y*up,centre+top*up,r,end,tint,material,onTray?16:b.detail?32:7);
    };
    if(item==Flute){
        const V bubbly(1.f,.649f,.172f);
        ServingProfile(b,centre,Fleet::Metal,{
            {-.069f,0,silver},{-.069f,.036f,silver},{-.067f,.038f,gold},{-.065f,.036f,silver},
            {-.063f,.014f,silver},{-.058f,.006f,silver},{-.053f,.004f,silver},
            {.026f,.004f,silver},{.034f,.006f,silver},{.041f,.015f,gold},{.053f,.023f,gold},
            {.068f,.027f,bubbly},{.092f,.0275f,bubbly},{.131f,.0247f,bubbly},
            {.137f,.0244f,cream},{.139f,.0244f,silver},{.151f,.0248f,silver},
            {.152f,.0248f,gold},{.152f,.0235f,gold},{.151f,.0235f,silver},
            {.139f,.0232f,silver},{.138f,.022f,cream},{.138f,0,bubbly}
        });
        if(b.detail)for(int i=0;i<12;++i){
            const V q=Fleet::Builder::circle(i*5,13);
            const V p=centre+.138f*up+(.019f-.004f*(i%3))*V(q.x,0,q.y);
            b.cone(p,p+.001f*up,.0017f,.0008f,cream,Fleet::Paint,6);
        }
    }else if(item>=Orange && item<=Lime){
        const V tint=item==Orange?V(1.f,.247f,.025f):item==Lime?V(.264f,.755f,.035f):V(.711f,.021f,.045f);
        ServingProfile(b,centre,Fleet::Paint,{
            {-.068f,0,silver},{-.068f,.027f,silver},{-.066f,.029f,silver},
            {-.062f,.033f,tint*.79f},{-.059f,.034f,tint*.8f},{.053f,.034f,tint},
            {.057f,.033f,tint},{.062f,.029f,tint},{.064f,.028f,tint},{.065f,.029f,silver},
            {.068f,.029f,silver},{.068f,.0275f,silver},{.066f,.027f,silver*.7f},
            {.065f,.025f,silver},{.065f,0,silver}});
        if(!b.detail)return;
        b.tube(centre+V(0,.065f,-.013f),centre+V(0,.0656f,-.013f),.008f,V(.055f),Fleet::Matte,18);
        b.box(centre+V(0,.066f,.002f),{.006f,.001f,.005f},silver,Fleet::Metal,.0007f);
        b.tube(centre+.067f*up,centre+.068f*up,.0025f,silver*.64f,Fleet::Metal,10);
        b.sweep<4>(16,4,false,[&](auto& row,V q){
            const V normal(q.x,0,-q.y),p=centre+V(.0067f*q.x,.067f,.012f-.008f*q.y);
            for(int i=0;i<=4;++i){
                const V v=Fleet::Builder::circle(i,4);
                row[i]={p+.0016f*v.x*normal+.001f*v.y*up,v.x*normal+v.y*up,silver,0,Fleet::Metal};
            }
        });
        // Printed on the cylinder: a double swoosh and a citrus wheel
        // or a cola starburst on both sides of the tin.
        const V accent=item==Lime?V(.015f,.255f,.126f):item==Orange?V(.805f,.092f,.01f):V(.166f,.018f,.057f);
        auto stripe=[&](float height,float bend,float half,V color){
            b.sweep<1>(32,1,false,[&](auto& row,V q){
                const V r(q.x,0,-q.y),p=centre+.03416f*r+up*(height+bend*q.x*q.y);
                row[0]={p-half*up,r,color,0,Fleet::Matte};
                row[1]={p+half*up,r,color,0,Fleet::Matte};
            });
        };
        stripe(-.036f,.018f,.006f,accent);
        stripe(-.026f,.018f,.002f,cream);
        stripe(.036f,.022f,.003f,cream);
        stripe(.042f,.022f,.001f,accent);
        for(float side:{-1.f,1.f}){
            auto print=[&](float x,float y,float h){
                return centre+V(side*x,y,side*(std::sqrt(.034f*.034f-x*x)+h));
            };
            const V ink=item==Cola?cream:gold;
            for(int i=0;i<32;++i){
                auto dot=[&](int k,float radius){
                    const V p=Fleet::Builder::circle(k,32);
                    return print(p.x*radius,.003f+p.y*radius,.00035f);
                };
                for(int j=0;j<4;++j){
                    const float r=.00475f*j,s=.00475f*(j+1);
                    b.quad(dot(i,r),dot(i,s),dot(i+1,s),dot(i+1,r),item==Cola?accent:cream,Fleet::Matte);
                }
            }
            for(int i=0;i<8;++i){
                auto ray=[&](float a,float r){
                    return print(r*std::cos(a),.003f+r*std::sin(a),.00089f);
                };
                const float a=.785398f*i+.15f;
                if(item==Cola){
                    b.tri(ray(a,0),ray(a-.393f,.005f),ray(a+.393f,.005f),ink,Fleet::Matte);
                    b.quad(ray(a-.393f,.005f),ray(a-.12f,.010f),ray(a+.12f,.010f),ray(a+.393f,.005f),ink,Fleet::Matte);
                    b.tri(ray(a-.12f,.010f),ray(a,(i%2)?.012f:.017f),ray(a+.12f,.010f),ink,Fleet::Matte);
                }else for(int j=-2;j<2;++j)for(int k=0;k<3;++k){
                    const float l=a+j*.17f,h=l+.17f,r=.002f+k*.00465f,s=r+.00465f;
                    b.quad(ray(l,r),ray(l,s),ray(h,s),ray(h,r),i%2?tint*.86f:tint,Fleet::Matte);
                }
            }
        }
    }else if(item==Tea){
        ServingProfile(b,centre,Fleet::Paint,{
            {-.041f,0,cream},{-.041f,.031f,gold},{-.038f,.033f,gold},{-.036f,.032f,cream},
            {-.032f,.036f,cream},{-.021f,.042f,cream},{-.009f,.046f,cream},
            {.019f,.049f,cream},{.036f,.05f,cream},{.040f,.051f,gold},{.042f,.050f,gold},
            {.042f,.048f,gold},{.040f,.0475f,cream},{.030f,.0465f,cream},{.028f,0,cream}},onTray?16:32);
        turn(.031f,.032f,.0468f,.0468f,V(.29f,.091f,.014f),Fleet::Paint);
        if(b.detail){
            const int steps=onTray?9:18;
            b.sweep<18>(onTray?6:10,steps,false,[&](auto& row,V q){
                for(int i=0;i<=steps;++i){
                    const float a=i*3.141593f/steps;
                    const V radial(std::sin(a),std::cos(a),0);
                    const V norm=q.x*radial+V(0,0,q.y);
                    const V p=centre+V(.046f-.006f*i/steps,0,0)+.026f*radial;
                    row[i]={p+.0045f*norm,norm,i==steps/6||i==steps-steps/6?gold:cream,0,Fleet::Paint};
                }
            });
        }
    }else if(item==Praline){
        ServingProfile(b,centre,Fleet::Paint,{
            {-.024f,0,cocoa},{-.024f,.026f,cocoa},{-.019f,.031f,cocoa},{.006f,.029f,cocoa},
            {.017f,.023f,cocoa*1.2f},{.023f,.012f,cocoa*1.3f},{.024f,0,cocoa}},onTray?10:32);
        const int steps=onTray?7:14,outer=onTray?0:1;
        if(b.detail)for(int i=-outer;i<=outer;++i)
            b.sweep<14>(onTray?4:6,steps,true,[&](auto& row,V q){
                for(int k=0;k<=steps;++k){
                    const float x=.042f*k/steps-.021f,z=.008f*i+.25f*x+.0016f*std::sin(170.f*x);
                    // Follow the three slopes of the chocolate dome so
                    // the piped icing stays just above its surface.
                    const float r=std::sqrt(x*x+z*z);
                    const float y=r<.012f?.024f-r/12.f:r<.023f?.023f-(r-.012f)*6.f/11.f:
                                        .017f-(r-.023f)*11.f/6.f;
                    const V surface=glm::normalize(V(x,y*1.5625f,z));
                    const V across=glm::normalize(glm::cross(V(1,0,.25f+.272f*std::cos(170.f*x)),surface));
                    const V n=q.x*surface+q.y*across;
                    const float width=k==0||k==steps?0.f:.0015f;
                    row[k]={centre+V(x,y,z)+width*n,n,i?cream:gold,0,Fleet::Matte};
                }
            });
    }else if(item==Water){
        const V ocean(.09f,.39f,.42f),rubber=ocean*.4f;
        ServingProfile(b,centre,Fleet::Metal,{
            {-.126f,0,rubber},{-.126f,.049f,rubber},{-.124f,.054f,rubber},
            {-.121f,.055f,silver},{-.116f,.055f,silver},{-.115f,.055f,ocean},
            {-.078f,.055f,ocean},{-.074f,.056f,cream},{-.068f,.056f,cream},
            {-.067f,.055f,ocean},{-.056f,.055f,ocean},{-.055f,.056f,cream},
            {-.050f,.056f,cream},{-.049f,.055f,ocean},{-.038f,.055f,ocean},
            {-.037f,.056f,cream},{-.032f,.056f,cream},{-.031f,.055f,ocean},
            {.049f,.055f,ocean},{.053f,.055f,rubber},{.057f,.055f,rubber},
            {.059f,.055f,silver},{.067f,.054f,silver},{.074f,.052f,silver},
            {.094f,.037f,silver},{.102f,.032f,silver},{.107f,.030f,silver},
            {.115f,.030f,silver},{.119f,.031f,silver},{.123f,.031f,silver},
            {.124f,.030f,silver},{.124f,.028f,silver},{.123f,.027f,silver},
            {.117f,.027f,silver*.54f},{.096f,.028f,rubber},{.094f,0,rubber*.4f}
        });
    }else if(item==Ration){
        b.box(centre,{.045f,.069f,.019f},V(.91f,.38f,.09f),Fleet::Paint,.007f);
        b.box(centre+.082f*up,{.038f,.02f,.016f},cocoa,Fleet::Matte,.005f);
        if(b.detail){
            b.box(centre+.067f*up,{.044f,.005f,.0195f},silver,Fleet::Metal,.002f);
            for(int i=-2;i<=2;++i){
                const float z=.007f*std::sin(7.f*i);
                b.box(centre+V(.014f*i,.102f,z),{.005f,.002f,.0035f},cream*.8f,Fleet::Matte,.002f);
            }
        }
    }else if(item==Macaron || item==TrayMacaron){
        const V shell=item==Macaron?V(.465f,.646f,.195f):V(.889f,.387f,.412f);
        const V crimp=shell*.82f;
        if(onTray){
            ServingProfile(b,centre,Fleet::Matte,{
                {-.018f,0,shell},{-.0166f,.017f,shell},{-.01f,.0261f,shell},
                {-.0044f,.026f,crimp,1.f},{-.0027f,.0246f,cream},{.0027f,.0246f,cream},
                {.0044f,.026f,crimp,1.f},{.01f,.0261f,shell},{.0166f,.017f,shell},{.018f,0,shell}},10);
            return;
        }
        ServingProfile(b,centre,Fleet::Matte,{
            {-.018f,0,shell},{-.0178f,.010f,shell},{-.0166f,.017f,shell},{-.015f,.021f,shell},
            {-.0125f,.0245f,shell},{-.010f,.0261f,shell},{-.0077f,.0265f,shell},
            {-.0067f,.0257f,crimp,.5f},{-.0044f,.026f,crimp,1.f},{-.0032f,.025f,crimp,.45f},
            {-.0027f,.0246f,cream},{0,.0257f,cream,.2f},{.0027f,.0246f,cream},
            {.0032f,.025f,crimp,.45f},{.0044f,.026f,crimp,1.f},{.0067f,.0257f,crimp,.5f},
            {.0077f,.0265f,shell},{.010f,.0261f,shell},{.0125f,.0245f,shell},
            {.015f,.021f,shell},{.0166f,.017f,shell},{.0178f,.010f,shell},{.018f,0,shell}});
    }else if(item==Chocolate){
        b.box(centre,{.025f,.009f,.023f},cocoa,Fleet::Paint,.003f);
        for(float x:{-.011f,.011f})for(float z:{-.01f,.01f})
            b.box(centre+V(x,.011f,z),{.010f,.004f,.009f},cocoa*1.25f,Fleet::Paint,.003f);
    }else if(item==Strawberry || item==DippedBerry){
        const bool dipped=item==DippedBerry;
        if(dipped){
            b.tube(centre-.06f*up,centre+.096f*up,.0025f,cream,Fleet::Matte,6);
            centre+=.096f*up;
        }
        const V red(.805f,.023f,.015f),tip=dipped?cocoa:red*.74f;
        ServingProfile(b,centre,Fleet::Paint,{
            {-.022f,0,tip},{-.020f,.007f,tip},{-.015f,.011f,tip},{-.010f,.015f,tip},{-.003f,.0191f,tip},{.001f,.021f,tip},
            {.004f,.022f,dipped?cocoa:red},{.005f,.022f,red},{.011f,.021f,red},
            {.014f,.0189f,red},{.016f,.016f,red*1.08f},{.0174f,.012f,red},{.018f,.008f,red},{.016f,0,red}});
        if(b.detail){
            // Stagger tiny inset seeds; the chocolate covers the lower rows.
            for(int ring=dipped?2:0;ring<3;++ring)for(int k=0;k<8;++k){
                const V q=Fleet::Builder::circle(2*k+(ring&1),16);
                const V r(q.x,0,q.y),x=.00113f*V(q.y,0,-q.x);
                const V p=centre+(.009f*ring-.010f)*up+r*(ring==0?.0145f:ring==1?.0194f:.0210f);
                const V y=.00195f*(up+r*(ring==2?-.15f:.57f));
                const V seed=V(.952f,.578f,.152f),peak=p+.0013f*r;
                for(float side:{-1.f,1.f}){
                    b.tri(p-x*side,p-y*side,peak,seed,Fleet::Matte);
                    b.tri(p-y*side,p+x*side,peak,seed,Fleet::Matte);
                }
            }
        }
        const V green(.112f,.34f,.036f);
        b.cone(centre+.016f*up,centre+V(-.0013f,.023f,.0008f),.0034f,.0014f,green,Fleet::Matte,8);
        for(int k=0;k<7;++k){
            const V q=Fleet::Builder::circle(k,7),leaf(q.x,0,q.y),edge(-q.y,0,q.x);
            b.sweep<6>(b.detail?8:4,6,true,[&](auto& row,V v){
                for(int j=0;j<=6;++j){
                    const float t=j/6.f,w=j==0||j==6?0.f:std::sin(3.14159f*t);
                    const V p=centre+leaf*(.001f+t*((k&1)?.017f:.020f))+
                        up*(.018f+.003f*w-t*t*((k&1)?.0008f:.0037f));
                    const V normal=glm::normalize(up*v.x+edge*v.y*.46f+leaf*(t-.45f)*v.x);
                    row[j]={p+w*(up*(.00065f*v.x+.0008f*(1-std::abs(v.y)))+.004f*edge*v.y),
                            normal,green*(1.f+.27f*v.x+.11f*std::sin(float(k))),0,Fleet::Matte};
                }
            });
        }
    }
}

// Hull-space service shelf. Share the held profiles and use fewer radial
// segments for the repeated sweets. Nothing is built on the exterior LOD.
inline void TeaTray(Fleet::Builder& b,bool night){
    using V=glm::vec3;
    const V gold(.94f,.55f,.143f),ivory(.95f,.875f,.72f),wood(.23f,.086f,.037f);
    const V velvet=night?V(.29f,.016f,.046f):V(.012f,.202f,.23f);
    const V up(0,1,0),shelf(teaShelfX,.085f,confections.z);
    b.box(shelf-.022f*up,{teaShelfHalfWidth,.022f,teaShelfHalfDepth},velvet,Fleet::Leather,.009f);
    b.box(shelf+.006f*up,{.485f,.006f,.145f},wood,Fleet::Wood,.003f);
    b.box(shelf+V(0,.022f,-.157f),{.51f,.022f,.009f},gold,Fleet::Polished,.004f);
    const V pot(decanter.x-.081f,.097f,decanter.z);
    ServingProfile(b,pot,Fleet::Paint,{
        {0,0,gold},{0,.078f,gold},{.004f,.086f,gold},{.012f,.086f,gold},
        {.013f,.071f,velvet},{.033f,.082f,velvet},{.042f,.083f,gold},{.048f,.083f,gold},
        {.051f,.082f,velvet},{.171f,.082f,velvet},{.174f,.081f,gold},{.179f,.08f,gold},
        {.2f,.073f,velvet},{.227f,.035f,velvet},{.242f,.029f,velvet},{.309f,.029f,velvet},
        {.312f,.031f,gold},{.324f,.031f,gold},{.328f,.029f,velvet},{.335f,.035f,velvet},
        {.34f,.035f,gold},{.34f,0,gold}},18);
    ServingProfile(b,pot,Fleet::Polished,{
        {.34f,0,gold},{.34f,.021f,gold},{.355f,.042f,gold},{.37f,.046f,ivory},
        {.392f,.031f,gold},{.395f,.026f,gold},{.395f,0,gold}},12);
    for(float side:{-1.f,1.f}){
        const V saucer=shelf+V(-.14f,.012f,side*.071f);
        ServingProfile(b,saucer,Fleet::Paint,{
            {0,0,ivory},{0,.048f,ivory},{.007f,.065f,gold},{.012f,.065f,gold},
            {.012f,.061f,ivory},{.006f,.043f,ivory},{.006f,0,ivory}},16);
        Serve(b,saucer+.047f*up,Tea,true);
    }
    const V base(confections.x,.097f,confections.z);
    if(night){
        b.box(base+.021f*up,{.207f,.021f,.125f},gold,Fleet::Polished,.006f);
        b.box(base+.045f*up,{.201f,.006f,.119f},velvet,Fleet::Fabric,.003f);
        for(int i=-2;i<=2;++i)for(int j=-1;j<=1;++j){
            const V centre=base+V(.078f*i,.075f,.074f*j);
            ServingProfile(b,centre,Fleet::Polished,{
                {-.024f,0,gold},{-.024f,.031f,gold},{-.016f,.034f,gold},
                {-.016f,.032f,gold},{-.023f,.029f,gold},{-.023f,0,gold}},9);
            Serve(b,centre+.001f*up,Praline,true);
        }
    }else{
        ServingProfile(b,base,Fleet::Polished,{
            {0,0,gold},{0,.072f,gold},{.008f,.071f,gold},{.026f,.018f,gold},
            {.212f,.009f,gold},{.226f,.017f,gold},{.242f,0,gold}},16);
        for(int level=0;level<2;++level){
            const V plate=base+(level?.159f:.053f)*up;
            const float r=level?.102f:.14f;
            const int count=level?5:8;
            ServingProfile(b,plate,Fleet::Paint,{
                {0,0,ivory},{0,r-.011f,ivory},{.005f,r,gold},{.011f,r,gold},
                {.011f,r-.004f,ivory},{.008f,r-.01f,ivory},{.008f,0,ivory}},28);
            for(int i=0;i<count;++i){
                const V q=Fleet::Builder::circle(i,count);
                const V centre=plate+.026f*up+(r-.039f)*V(q.x,0,q.y);
                Serve(b,centre,(i+level)%2?Macaron:TrayMacaron,true);
            }
        }
    }
}
}
