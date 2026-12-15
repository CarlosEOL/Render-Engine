#pragma once
#include "ShipDocking.h"
#include "WayfarerLift.h"

// Rigid parts shared by both detail levels, the ray scene and swept contacts.
// The doors retract in opposite directions below the finished deck.
namespace DockingPort {
using Mesh=std::vector<AstronautMesh::Vertex>;
using V=glm::vec3;
constexpr float z=ShipDocking::floorZ,lip=ShipDocking::floorLip,tip=ShipDocking::floorTip;
constexpr float deck=ExplorerCabin::deck;
constexpr V steel(.32f,.40f,.46f),dark(.035f,.063f,.09f),white(.72f,.79f,.81f);
constexpr V cyan(.11f,.84f,1.16f),amber(1.f,.42f,.055f);
constexpr float half=.68f,depth=.78f;
inline float Slide(float progress){return (half+.018f)*glm::smoothstep(.18f,1.f,progress);}
inline float Drop(float progress){return -.036f*glm::smoothstep(0.f,.18f,progress);}

inline void Cut(Mesh& mesh,int first,int& door,int& ramp){
    const auto delta=Wayfarer::CutShaft(mesh,first,door,{-half,-3,z-depth},{half,deck+.095f,z+depth});
    door+=delta;ramp+=delta;
}

inline void Frame(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    for(float s:{-1.f,1.f}){
        b.box({s*(half+.042f),(deck+lip)*.5f,z},{.042f,(deck-lip)*.5f,depth},dark);
        b.box({0,(deck+lip)*.5f,z+s*(depth+.04f)},{half+.084f,(deck-lip)*.5f,.04f},steel);
        for(float y:{lip,deck+.010f}){
            const float sign=y==lip?-1.f:1.f;
            b.box({s*(half+.035f),y,z},{.035f,.014f,depth},steel,Fleet::Metal);
            b.box({0,y,z+s*(depth+.05f)},{half+.074f,.016f,.05f},dark);
            b.box({s*(half+.035f),y+sign*.017f,z},{.009f,.003f,.50f},cyan,Fleet::Light);
            b.box({0,y+sign*.019f,z+s*(depth+.046f)},{.24f,.003f,.012f},amber,Fleet::Light);
            if(detail)for(float t:{-1.f,1.f}){
                b.box({s*.56f,y+sign*.019f,z+t*.83f},{.082f,.006f,.034f},white,Fleet::Metal,.004f);
                for(float dx:{-.046f,.046f}){
                    V p(s*.56f+dx,y+sign*.025f,z+t*.83f);
                    b.tube(p,p+V(0,sign*.005f,0),.013f,dark);
                }
            }
        }
        if(detail){
            // Recessed vertical tracks under the hatch, clear of the lift envelope.
            for(float t:{-1.f,1.f}){
                b.box({s*.671f,-1.633f,z+t*.606f},{.009f,.385f,.060f},steel,Fleet::Metal,.007f);
                b.box({s*.660f,-1.633f,z+t*.606f},{.002f,.326f,.015f},dark);
                for(int k=0;k<4;++k)
                    b.box({s*.657f,-1.87f+.159f*k,z+t*.606f},{.001f,.042f,.009f},cyan,Fleet::Light);
            }
            for(int k=0;k<5;++k){
                const float x=.089f*k-.178f;
                b.box({x,-1.951f,z+s*.774f},{.034f,.012f,.006f},k==2?amber:white,Fleet::Light);
            }
        }
    }
}

inline void Panel(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    b.box({half*.5f,deck-.05f,z},{half*.5f,.045f,depth},dark,Fleet::Metal,.008f);
    // Recessed return lips form a continuous light trap at the outer tracks.
    for(float s:{-1.f,1.f})
        b.box({half*.5f,deck-.071f,z+s*(depth-.009f)},{half*.5f,.011f,.014f},dark,Fleet::Rubber);
    for(float sign:{1.f,-1.f}){
        const float y=deck-.05f+.048f*sign;
        b.box({half*.5f,y,z},{.324f,.003f,.753f},steel,Fleet::Metal);
        b.box({.042f,y+.004f*sign,z},{.014f,.001f,.65f},amber);
        b.box({.56f,y+.004f*sign,z},{.011f,.001f,.48f},cyan,Fleet::Light);
        if(detail){
            for(int i=-5;i<=5;++i)
                b.box({.31f,y+.004f*sign,z+.121f*i},{.195f,.001f,.013f},dark,Fleet::Rubber);
            for(float d:{-1.f,1.f}){
                b.box({.315f,y+.005f*sign,z+d*.697f},{.219f,.002f,.032f},dark);
                for(int i=-3;i<=3;++i){
                    const V a(.30f+.058f*i,y+.009f*sign,z+d*.673f);
                    b.beam(a,a+V(.028f,0,d*.048f),.011f,.002f,amber);
                }
            }
        }
    }
}

// Widen below the pressure seal so a lift cradle can turn into a level tunnel.
inline void Sleeve(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    const float length=lip-tip;
    for(float s:{-1.f,1.f}){
        b.box({1.055f*s,tip+length*.5f,z},{.053f,length*.5f,1.18f},steel,Fleet::Metal);
        b.box({0,tip+length*.5f,z+s*1.14f},{1.002f,length*.5f,.058f},dark);
        // The adjacent ramp tapers to a knife edge. Seat it on a flush
        // compression gasket so even grazing rays cannot escape the joint.
        b.box({0,tip+.025f,z+s*1.091f},{1.003f,.025f,.013f},dark,Fleet::Rubber);
        b.box({s*.84f,lip-.04f,z},{.16f,.04f,1.082f},white);
        b.box({0,lip-.04f,z+s*.931f},{.68f,.04f,.151f},white);
        for(int i=0;i<7;++i){
            const float y=tip+(i+.5f)*length/7;
            b.box({s*.996f,y,z},{.008f,.196f,.037f},cyan,Fleet::Light);
            b.box({s*1.143f,y,z},{.035f,.069f,1.212f},i?dark:amber,Fleet::Metal);
            b.box({0,y,z+s*1.216f},{1.108f,.069f,.018f},i?dark:amber,Fleet::Metal);
            if(detail)for(float edge:{-1.f,1.f}){
                // Outside alignment lamps leave the flexible joints unobstructed.
                const V pad(s*1.19f,y,z+edge*.86f);
                b.box(pad,{.018f,.062f,.156f},steel,Fleet::Metal,.011f);
                b.box(pad+V(s*.019f,0,0),{.003f,.025f,.104f},i?cyan:amber,Fleet::Light);
                for(float end:{-1.f,1.f}){
                    const auto p=pad+V(s*.018f,0,end*.128f);
                    b.tube(p,p+V(s*.006f,0,0),.012f,dark);
                }
            }
            if(detail)b.box({0,y,z+s*1.07f},{.52f,.02f,.011f},steel,Fleet::Metal);
        }
    }
}

inline void Cradle(Mesh& mesh,bool detail){
    Fleet::Builder b{mesh,detail};
    b.box({0,-.924f,0},{.534f,.044f,.404f},steel,Fleet::Metal,.024f);
    for(float s:{-1.f,1.f}){
        b.box({s*.488f,-.876f,0},{.012f,.004f,.34f},amber,Fleet::Light);
        b.tube({s*.506f,-.88f,-.31f},{s*.506f,.19f,-.31f},.021f,dark);
        b.tube({s*.506f,.19f,-.31f},{s*.506f,.19f,.19f},.023f,amber);
    }
}
}
