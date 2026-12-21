#pragma once
#include "CasinoArt.h"
#include "ExplorerNozzles.h"
#include "PilotSeat.h"

namespace FlightEquipment {
using V=glm::vec3;
inline constexpr V ink(.022f,.037f,.055f),graphite(.067f,.088f,.109f),
                   alloy(.31f,.37f,.45f),ceramic(.74f,.79f,.80f),
                   safety(.95f,.21f,.038f),up(0,1,0),ahead(0,0,1);
inline constexpr int cabin=6,light=AstronautMesh::Lamp;

struct Console {
    Fleet::Builder b;
    V trim,fascia,accent;
    bool combat,heavy;

    // Upholstered leading edge. Leave the two flat spots on the rail at
    // the existing gimbal flange datum. The top carries all three screens.
    void shelf(){
        const V cover=combat?graphite:fascia;
        b.box({0,.019f,2.647f},{.944f,.054f,.213f},cover,cabin);
        auto edge=[](float x,int i){
            const float t=i*.261799388f;
            return V(x,.019f+.054f*std::cos(t),2.434f-.054f*std::sin(t));
        };
        for(int i=0;i<12;++i){
            const V color=i==2?trim:i==9?alloy:cover;
            b.quad(edge(-.944f,i),edge(.944f,i),edge(.944f,i+1),edge(-.944f,i+1),color,cabin);
        }
        // Separate annunciators share the shader's actual main and lift
        // channels. Each is on the same side as its corresponding stick.
        for(float s:{-1.f,1.f}){
            const V p(s*.216f,.019f,2.382f);
            b.box(p,{.128f,.015f,.006f},ink,cabin,.004f);
            b.box(p-.007f*ahead,{.111f,.005f,.002f},
                  s>0?V(.87f,.245f,.028f):V(.005f,.148f,.265f),
                  s>0?ExplorerNozzles::mainGlow:ExplorerNozzles::liftGlow);
        }
    }

    // Recessed eyeball register with a spun rim, return lip and pitched
    // louvers. The vertical feed disappears through the switch bank.
    void registerVent(V centre,float r){
        b.tube(centre-up*(r*1.69f),centre,r*.62f,graphite,cabin,10);
        auto point=[&](int i,float radius,float depth){
            return centre+r*(radius*Fleet::Builder::circle(i,20)+depth*ahead);
        };
        for(int i=0;i<20;++i){
            auto band=[&](float a,float z,float c,float t,V color){
                b.quad(point(i,a,z),point(i+1,a,z),point(i+1,c,t),point(i,c,t),color,cabin);
            };
            band(.02f,.84f,.84f,.55f,fascia);
            band(.84f,.55f,1,-.35f,graphite);
            band(1,-.35f,.95f,-.62f,trim);
            band(.95f,-.62f,.78f,-.65f,alloy);
            band(.78f,-.65f,.72f,-.42f,ink);
        }
        b.tube(centre-.43f*r*ahead,centre+.56f*r*ahead,.734f*r,ink,cabin,20);
        for(int k=-2;k<=2;++k){
            const float x=std::sqrt(.50f-.076f*k*k)*r;
            const V p=centre+r*(.27f*k*up-.51f*ahead);
            b.quad(p-V(x,.052f*r,0),p+V(-x,.052f*r,.072f*r),
                   p+V(x,.052f*r,.072f*r),p+V(x,-.052f*r,0),alloy,cabin);
        }
    }

    void sideBank(float s){
        constexpr float z=PilotSeat::bankEdge;
        const V base(s*1.17f,-.49f,z+.275f);
        b.box(base,{.24f,.55f,.275f},graphite,cabin,.046f);
        b.box({s*1.167f,.076f,z+.249f},{.234f,.03f,.245f},fascia,cabin,.022f);
        // Staggered banks leave room for the demister duct and its bezel.
        for(int j=0;j<4;++j){
            const float row=z+.054f+j*.075f;
            for(int k=0;k<3;++k){
                const V p(s*(1.012f+.109f*k),.115f,row);
                b.box(p,{.044f,.014f,.029f},j==1?trim:alloy,cabin,.006f);
                b.box(p+.014f*up,{.021f,.002f,.003f},k==j?accent:ink,k==j?light:cabin);
            }
            b.box({s*1.333f,.11f,row},{.012f,.006f,.019f},j==1?safety:accent,light);
        }
        registerVent({s*1.128f,.202f,z+.411f},combat?.078f:.089f);
        // Armoured face surrounding a recessed, removable electrical tray.
        b.box({s*1.17f,-.442f,z-.004f},{.183f,.392f,.009f},ink,cabin,.007f);
        b.box({s*1.17f,-.442f,z-.014f},{.169f,.367f,.005f},fascia,cabin);
        for(float d:{-1.f,1.f}){
            const V rail(s*1.17f+d*.18f,-.442f,z-.014f);
            b.box(rail,{.012f,.387f,.014f},trim,cabin,.006f);
        }
        const V face(s*1.17f,-.136f,z-.021f);
        Fleet::Casino::Lettering(b,s>0?"BUS A":"BUS B",face,{-1,0,0},up,.045f,accent,light);
        for(int k=0;k<5;++k){
            const V p=face-V(.096f-.048f*k,.112f,0);
            b.box(p,{.019f,.048f,.005f},alloy,cabin);
            b.box(p+V(0,.007f,-.005f),{.012f,.023f,.004f},k?ink:safety,cabin);
        }
        for(int k=0;k<7;++k){
            const V p=face-(.31f+.039f*k)*up;
            b.box(p,{.126f,.009f,.004f},graphite,cabin);
        }
        b.box(face-.589f*up,{.13f,.009f,.004f},accent,light);
    }

    void services(float s){
        // Keep the foot and knee sweep open. Both assemblies sit wholly
        // behind the shelf nose and connect to the bulkhead at z=2.54.
        auto p=[&](float x,float y,float z){return V(s*x,y,z);};
        b.box(p(.633f,-.52f,2.524f),{.256f,.432f,.023f},graphite,cabin,.017f);
        b.box(p(.63f,-.516f,2.502f),{.223f,.398f,.011f},ink,cabin,.009f);
        const int lines=heavy?3:2;
        for(int k=0;k<lines;++k){
            const float x=.432f+.036f*k;
            const float top=-.128f-.036f*k;
            const V a=p(x,-.84f,2.469f),c=p(x,top-.052f,2.469f);
            V color=k==0?(s>0?safety:accent):k==1?alloy:trim;
            b.tube(a,c,.012f,color,cabin,8);
            b.tube(c,p(x+.052f,top,2.469f),.012f,color,cabin,8);
            b.tube(p(x+.052f,top,2.469f),p(.667f,top,2.469f),.012f,color,cabin,8);
        }
        for(float h:{-.841f,-.593f,-.264f})
            b.box(p(.469f,h,2.467f),{.059f,.014f,.026f},trim,cabin,.006f);
        if(s>0){
            // Replaceable power converter, with the heat sink exposed
            // below the guarded connector row.
            b.box(p(.689f,-.507f,2.47f),{.144f,.367f,.033f},alloy,cabin,.018f);
            b.box(p(.689f,-.302f,2.437f),{.12f,.118f,.008f},fascia,cabin);
            for(int i=0;i<4;++i){
                const V c=p(.603f+.057f*i,-.314f,2.43f);
                b.tube(c,c-.021f*ahead,.021f,trim,cabin,8);
                b.tube(c-.022f*ahead,c-.029f*ahead,.013f,ink,cabin,8);
                b.box(c+V(0,.071f,-.006f),{.012f,.005f,.003f},accent,light);
            }
            for(int i=0;i<9;++i)
                b.box(p(.689f,-.48f-.04f*i,2.426f),{.12f,.008f,.013f},graphite,cabin);
        }else{
            // Removable breathing-air reserve and isolation valve.
            const V c=p(.683f,-.58f,2.466f);
            b.tube(c-.228f*up,c+.228f*up,.072f,ceramic,cabin,16);
            for(float d:{-1.f,1.f}){
                b.cone(c+d*.228f*up,c+d*.267f*up,.072f,.033f,alloy,cabin,16);
                b.tube(c+d*.139f*up,c+d*.174f*up,.076f,trim,cabin,16);
                b.box(c+d*.156f*up+.038f*ahead,{.101f,.018f,.011f},alloy,cabin);
            }
            b.tube(c+.266f*up,c+.466f*up,.023f,alloy,cabin,10);
            b.tube(c+.32f*up,c+.32f*up-.053f*ahead,.035f,safety,cabin,12);
            b.box(c+.32f*up-.055f*ahead,{.047f,.01f,.005f},graphite,cabin);
        }
        b.box(p(.225f,-.092f,2.501f),{.132f,.02f,.04f},ink,cabin,.012f);
        b.box(p(.225f,-.113f,2.493f),{.115f,.004f,.027f},accent,light);
    }

    void shade(int panel,V origin){
        // A swept, tapered hood rolls around both top corners. All return
        // edges stay outside the display and above the key cap travel.
        for(float s:{-1.f,1.f}){
            auto p=[&](int i,float offset,float depth){
                const float a=std::max(i-1,0)*.261799388f;
                const float x=i?.256f+(.037f+offset)*std::sin(a):0.f;
                const float y=.115f+(.037f+offset)*std::cos(a);
                return origin+PilotSeat::Screen(panel,{s*x,y},depth);
            };
            auto lip=[&](int i){return (combat?.058f:.043f)-.005f*std::max(0,i-1);};
            for(int i=0;i<7;++i){
                auto band=[&](float a,float z,float c,float t,V tint){
                    const float left=lip(i),right=lip(i+1);
                    V q=p(i,a,left+z),r=p(i+1,a,right+z),u=p(i+1,c,right+t),v=p(i,c,left+t);
                    if(s>0)b.quad(q,r,u,v,tint,cabin);else b.quad(v,u,r,q,tint,cabin);
                };
                band(0,-.078f,0,0,ink);
                band(0,0,.006f,0,graphite);
                band(.006f,0,.01f,-.005f,trim);
                band(.01f,-.005f,.005f,-.098f,fascia);
                band(.005f,-.098f,0,-.098f,graphite);
            }
        }
    }
};
}
