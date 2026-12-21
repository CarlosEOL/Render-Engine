#pragma once
#include "GrandSalon.h"
#include "GrandForebodyMesh.h"
#include "WayfarerLayout.h"

namespace GrandDeck {
inline void HangarLiner(Fleet::Builder& b,bool night){
    const V dark=night?V(.042f,.052f,.082f):V(.067f,.117f,.162f);
    const V trim=night?V(.93f,.23f,.072f):V(.96f,.627f,.204f);
    // Return the armoured liner to the closed loading gate and bridge.
    // The gate swings aft, clear of both cheeks and the overhead header.
    b.box({0,7.54f,-58.12f},{20.12f,.28f,.817f},dark,2,.062f);
    b.box({0,7.49f,-58.949f},{19.044f,.155f,.021f},V(.018f,.032f,.042f),2,.012f);
    b.box({0,-1.678f,-4.79f},{2.06f,.613f,.043f},dark,2);
    b.box({0,3.057f,-7.88f},{2.15f,.108f,3.16f},dark,2);
    for(float s:{-1.f,1.f}){
        b.box({s*19.57f,2.93f,-58.32f},{.542f,4.61f,.78f},dark,2,.083f);
        b.box({s*19.116f,3.036f,-59.092f},{.071f,4.19f,.028f},trim,2,.016f);
        b.box({s*19.53f,.09f,-57.50f},{.39f,.056f,.04f},ice,3);
        b.box({s*20.08f,2.79f,-34.87f},{.105f,4.49f,24.06f},dark,2);
        b.box({s*11.f,-.98f,-10.95f},{9.05f,.83f,.088f},dark,2);
        b.box({s*20.08f,3.f,-10.97f},{.22f,4.37f,.105f},dark,2);
        b.box({s*2.04f,.52f,-7.92f},{.08f,2.81f,3.16f},dark,2);
        b.box({s*1.53f,.58f,-4.91f},{.59f,2.87f,.042f},dark,2);
        b.box({s*.53f,2.18f,-4.91f},{.57f,1.07f,.042f},dark,2);
        for(int j=0;j<12;++j){
            const auto z=-13.f-3.89f*j;
            b.box({s*19.96f,3.f,z},{.05f,3.46f,.083f},steel,2);
            b.box({s*19.88f,5.65f,z},{.034f,.69f,.042f},ice,3);
            b.box({s*19.89f,1.62f,z},{.034f,.042f,1.93f},trim,2);
        }
    }
}

inline void Shell(Fleet::Builder& b,bool night){
    Forebody::TwinHull{b,night}.build();
    const V paint=night?V(.285f,.028f,.054f):V(.92f,.87f,.74f);
    const V dark=night?V(.042f,.052f,.082f):V(.067f,.117f,.162f);
    const V trim=night?V(.93f,.23f,.072f):V(.96f,.627f,.204f);
    const V up(0,1,0);
    for(float s:{-1.f,1.f}){
        // Each loft is a closed polygonal airfoil with an inset contrasting chine.
        auto foil=[&](auto shape,int n,V top){
            using Section=std::array<V,8>;
            Section prev{};
            for(int i=0;i<=n;++i){
                const auto [inner,outer,y,h,z]=shape(float(i)/n);
                auto p=[&](float x,float v){return V(s*glm::mix(inner,outer,x),y+h*v,z);};
                Section a={p(0,0),p(.05f,.86f),p(.35f,1),p(.88f,.78f),p(1,.32f),p(.99f,-.24f),p(.78f,-.83f),p(.02f,-.75f)};
                for(int k=0;k<8;++k){
                    const int j=(k+1)%8;
                    if(i)b.quad(prev[k],prev[j],a[j],a[k],k<4?top:k==4?trim:dark,k==4?2:9);
                    if(!i || i==n)b.tri(p(.48f,0),a[k],a[j],dark,9);
                }
                if(i && b.detail)b.beam(prev[4],a[4],.032f,.029f,i>n-4?ice:trim,i>n-4?3:2);
                prev=a;
            }
        };
        auto sweep=[&](float t){
            const float bow=glm::smoothstep(0.f,.39f,t);
            const float shoulder=std::sin(t*glm::pi<float>());
            const float out=night?9.38f+13.92f*bow+9.2f*std::pow(t,2.f):9.38f+14.32f*bow+2.7f*shoulder;
            const float in=night?8.64f+4.6f*bow+16.f*std::pow(t,5.f):8.64f+3.90f*bow;
            // Keep the wing root outboard of the widened picture windows.
            const float shift=(Wayfarer::Beam(true)-8.f)*(1.f-glm::smoothstep(.16f,.39f,t));
            return std::array<float,5>{in+shift,out+shift,7.1f+(night?2.8f:1.55f)*shoulder,1.18f+1.38f*shoulder,3.1f-59.f*t};
        };
        foil(sweep,b.detail?48:14,paint);
        // The first 3.52 m of the spine are directly over deck two. Keep
        // its underside inside the roof liner until both LODs have passed
        // the aft bulkhead, retaining the original dorsal silhouette.
        foil([&](float t){
            const float v=glm::smoothstep(0.f,1.f,t);
            const float depth=.26f+2.64f*(1-v);
            const float roof=9.08f+2.58f*(1-v)+depth;
            const float h=glm::mix((roof-11.96f)/1.83f,depth,glm::smoothstep(.12f,.31f,t));
            return std::array<float,5>{.015f,7.6f+std::sin(t*3.14159f)*(night?7.f:4.7f),
                roof-h,h,-14.48f-t*38.f};
        },b.detail?36:10,paint);
        for(int i=0;i<12;++i){
            float z=-24.f-i*1.6f;
            const auto a=V(12.3f*s,9.04f,z),c=V(18.15f*s,8.22f,z-2.8f);
            b.beam(a,c,.34f,.065f,dark,2,.04f);
            if(b.detail)b.beam(a+up*.086f,c+up*.086f,.04f,.025f,steel,2);
        }
        if(night){
            foil([&](float t){
                const float u=glm::smoothstep(0.f,1.f,t);
                return std::array<float,5>{13.f+14.5f*u,14.f+18.48f*u,5.6f+1.06f*t,.41f+.33f*std::sin(t*3.14f),-7.f-22.f*t};
            },24,dark);
        }
        for(int i=0;i<2;++i){
            const V hub(s*(night?24.f:22.7f),night?12.48f:11.21f,i?-40.f:-30.f);
            const float r=night?2.21f:1.73f;
            b.tube(hub-up*3.42f,hub,r,dark,2,36);
            b.ring(hub,up,r,.137f,steel,2);
            b.ring(hub+up*.06f,up,r*.86f,.036f,ice,3);
            if(b.detail)for(int k=0;k<22;++k){
                const float a=k*glm::two_pi<float>()/22;
                const V d(std::sin(a),0,std::cos(a)),t=glm::cross(up,d);
                b.beam(hub+up*.12f+d*.32f,hub+up*.08f+d*r*.8f+t*.37f,.085f,.047f,steel,2,.02f);
            }
            b.cone(hub,hub+up*.32f,.52f,.28f,trim,2,24);
        }
        for(int i=0;i<6;++i){
            const float x=s*(.64f+i*.97f);
            b.beam({x,14.41f,-17.2f},{x,14.02f,-22.5f},.29f,.07f,dark,2,.036f);
            b.beam({x,14.49f,-17.2f},{x,14.1f,-22.5f},.047f,.022f,trim,2);
        }
        // Carry the dorsal ridge out onto the wraparound canopy. Paired
        // running lights follow the same elliptical arc as the visor.
        const int spans=b.detail?24:12;
        auto visor=[&](int i){
            const float a=glm::half_pi<float>()*i/spans;
            return V(s*(bridgeWidth-1.47f)*std::sin(a),16.38f,
                     origin+sideEnd+(bowDepth-1.47f)*std::cos(a));
        };
        auto ridge=[&](V a,V c){
            b.beam(a,c,.18f,.087f,paint,9,.024f);
            b.beam(a+up*.089f,c+up*.089f,.046f,.012f,ice,3);
        };
        for(int i=0;i<spans;++i)ridge(visor(i),visor(i+1));
        const V elbow(s*7.52f,16.38f,2.74f);
        ridge(visor(spans),elbow);
        ridge(elbow,{s*7.23f,16.19f,-13.34f});
        b.beam({s*.14f,16.36f,13.71f},{s*5.52f,16.54f,-12.18f},.25f,.19f,paint,9,.071f);
    }
}
}
