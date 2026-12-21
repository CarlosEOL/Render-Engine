#pragma once
#include "WayfarerRooms.h"
#include "ExplorerMesh.h"
#include "PromenadeSuites.h"
#include "PromenadeClub.h"
#include "PromenadePool.h"
#include "PromenadeEngineering.h"

namespace Wayfarer::Promenade {
inline void Reception(Fleet::Builder& b,bool night){
    using D=Rooms::Decor;
    D d{b,1,night};
    constexpr float x=reception.x,z=reception.z;
    d.slab(reception,1.011f,.105f,d.cream,.043f,D::stone);
    d.box(x,.501f,z,1.088f,.916f,3.116f,d.teal,.142f,D::hide);
    d.box(x,.073f,z,.957f,.145f,2.983f,d.walnut,.062f,D::wood);
    d.box(x+.38f,1.814f,z,.14f,1.54f,2.758f,d.gold,.055f,D::metal);
    if(!b.detail)return;
    d.box(x+.316f,1.813f,z,.042f,1.456f,2.679f,d.ink,.019f,D::hide);
    // This face looks toward the through aisle. The desk ends sit well
    // inside the gap between the two reception planters.
    auto line=[&](const char* text,float h,float size,glm::vec3 color){
        Fleet::Casino::Lettering(b,text,d.at(x+.29f,h,z),{0,0,1},{0,1,0},size,color,D::lamp);
    };
    line("CONCIERGE",2.325f,.172f,d.glow);
    line("01 FLIGHT   02 GUNNERY",2.011f,.104f,d.linen);
    line("03 OFFICERS AND CREW",1.767f,.104f,d.linen);
    line("04 DINING  POOL  CLUB",1.59f,.104f,d.linen);
    line("05 GUESTS   06 LOBBY",1.331f,.104f,d.linen);
    line("07 LOADING",1.168f,.104f,d.linen);
    for(float h:{1.45f,1.883f,2.151f})d.box(x+.291f,h,z,.01f,.01f,2.38f,d.gold,0,D::metal);
    for(float h:{.192f,.886f})d.box(x-.546f,h,z,.024f,.042f,2.836f,d.gold,0,D::metal);
    for(int k=-9;k<=9;++k)d.box(x-.548f,.536f,z+k*.146f,.031f,.632f,.012f,d.jade,0,D::hide);
    for(float s:{-1.f,1.f}){
        const float end=z+1.509f*s;
        d.drum(x-.153f,1.064f,end,.086f,.041f,d.gold);
        d.drum(x-.153f,1.105f,end,.029f,.447f,d.gold);
        b.cone(d.at(x-.153f,1.506f,end),d.at(x-.153f,1.741f,end),.164f,.117f,d.glow,D::lamp,18);
    }
}

// Secured bottles behind retaining rails. The adjacent tables retain
// their own interaction points for drinks and desserts.
inline void WineCellar(Rooms::Decor& d){
    using D=Rooms::Decor;
    using V=glm::vec3;
    constexpr float x=cellar.x,z=cellar.z;
    d.slab(cellar,.297f,.594f,d.walnut,.045f,D::wood);
    d.slab(cellar,2.082f,.213f,d.oak,.046f,D::wood);
    d.box(x+.287f,1.286f,z,.134f,1.383f,3.042f,d.ink,.04f,D::hide);
    for(float sign:{-1.f,1.f}){
        d.box(x,1.285f,z+sign*1.545f,.704f,1.398f,.11f,d.walnut,.021f,D::wood);
        d.box(x-.35f,1.285f,z+sign*1.545f,.016f,1.375f,.033f,d.gold,0,D::metal);
    }
    if(!d.b.detail)return;
    Fleet::Casino::Lettering(d.b,"PRIVATE CELLAR",d.at(x-.373f,2.081f,z),{0,0,d.s},{0,1,0},.113f,d.linen,D::lamp);
    for(int i=-4;i<=4;++i)
        d.box(x-.369f,.287f,z+i*.332f,.019f,.446f,.312f,d.oak,.009f,D::wood);
    for(int row=0;row<3;++row){
        const float h=.646f+.46f*row;
        d.box(x,h-.026f,z,.701f,.052f,2.982f,d.oak,.012f,D::wood);
        d.box(x-.249f,h+.413f,z,.046f,.014f,2.917f,d.glow,0,D::lamp);
        d.box(x-.12f,h+.065f,z,.024f,.037f,2.984f,d.gold,.01f,D::metal);
        for(int k=0;k<10;++k){
            const float u=z+.294f*(k-4.5f);
            const int type=(k/3+row)%3;
            const V glass=type==0?V(.033f,.111f,.089f):type==1?V(.146f,.039f,.047f):V(.298f,.151f,.056f);
            const auto p=[&](float y){return d.at(x-.024f,h+y,u);};
            d.b.tube(p(0),p(.225f),.059f,glass,Fleet::Polished,10);
            d.b.cone(p(.225f),p(.277f),.059f,.022f,glass,Fleet::Polished,10);
            d.b.tube(p(.277f),p(.345f),.022f,glass,Fleet::Polished,10);
            d.b.tube(p(.345f),p(.374f),.024f,d.gold,D::metal,10);
            d.b.tube(p(.102f),p(.183f),.06f,type==2?d.teal:d.cream,D::cloth,10);
        }
    }
}

// One setting at each short end. Keep the two desserts closest to the
// crew approach and use the very same grips as the held service meshes.
inline void Dinner(Rooms::Decor& d,float z){
    using D=Rooms::Decor;
    using V=glm::vec3;
    auto& b=d.b;
    for(float side:{-1.f,1.f}){
        const float x=seatX+d.s*side*.42f;
        d.box(x,.579f,z,.658f,.009f,.851f,d.teal,0,D::cloth);
        d.drum(x,.584f,z,.186f,.013f,d.gold);
        d.drum(x,.597f,z,.18f,.014f,d.linen,D::stone);
        // Seared fillet, herb spears and a citrus garnish.
        b.box(d.at(x-.046f,.638f,z),{.063f,.028f,.095f},V(.793f,.268f,.143f),D::cloth,.021f);
        for(int j=-2;j<=2;++j){
            d.box(x-.046f,.666f,z+.029f*j,.092f,.004f,.007f,d.walnut);
            const float u=x+.083f+.019f*j;
            b.tube(d.at(u,.62f,z-.081f),d.at(u,.62f,z+.084f),.009f,{.239f,.451f,.115f},D::cloth,6);
        }
        d.drum(x-.034f,.668f,z+.045f,.044f,.009f,{.97f,.73f,.141f},D::cloth);
        for(float t:{-1.f,1.f}){
            d.box(x+t*.234f,.589f,z,.018f,.011f,.283f,d.gold,0,D::metal);
            d.box(x+t*.234f,.59f,z+.104f,.042f,.013f,.084f,d.gold,0,D::metal);
        }
        d.drum(x,.584f,z-.31f,.092f,.011f,d.cream,D::stone);
        const int treat=side<0?LuxuryMesh::Macaron:LuxuryMesh::Strawberry;
        LuxuryMesh::Serve(b,d.at(x,side<0?.613f:.617f,z-.31f),treat);
        LuxuryMesh::Serve(b,d.at(x,.653f,z+.306f),LuxuryMesh::Flute);
    }
}

// Six pairs of conversation bays look out on either side of the ship.
// Use a single swept seat profile for the long run of repeated upholstery.
inline void ConversationBay(Rooms::Decor& d,int index){
    using V=glm::vec3;
    const float z=Centre(index);
    const V leather=(index&1)?d.jade:d.teal,stone=d.night?d.shell:d.cream;
    auto& b=d.b;
    for(float end:{-1.f,1.f}){
        const auto centre=z+end*1.65f;
        d.box(seatX,.115f,centre,3.04f,.222f,.89f,d.ink);
        d.box(seatX,.22f,centre,3.12f,.018f,.94f,d.glow,0,d.lamp);
        d.box(seatX,.261f,centre,3.28f,.082f,1.04f,d.walnut,.034f);
        if(!b.detail){
            d.box(seatX,.419f,centre,3.24f,.24f,1.01f,leather);
            d.box(seatX,.786f,centre+end*.38f,3.24f,.62f,.25f,leather);
            continue;
        }
        for(int i=-1;i<=1;++i){
            // Welted rolls over a raked back. Each segment is capped so
            // the narrow shadow between two adjacent cushions stays dark.
            constexpr glm::vec2 profile[]={
                {-.413f,.30f},{-.504f,.36f},{-.51f,.447f},{-.45f,.502f},
                {-.08f,.52f},{.177f,.49f},{.15f,.59f},{.168f,.674f},
                {.214f,.744f},{.239f,1.018f},{.291f,1.088f},{.414f,1.108f},
                {.493f,1.058f},{.516f,.94f},{.476f,.302f}
            };
            constexpr int n=sizeof(profile)/sizeof(*profile);
            auto point=[&](float x,glm::vec2 h){
                return d.at(seatX+.988f*i+x,h.y,centre+end*h.x);
            };
            const float edge=.49f*d.s*end;
            for(int j=0;j<n;++j){
                const auto a=profile[j],c=profile[(j+1)%n];
                const V tint=j==6?d.jade:j<5 && !(index&1)?d.cream:leather;
                b.quad(point(edge,a),point(-edge,a),point(-edge,c),point(edge,c),tint,d.hide);
                for(float side:{-1.f,1.f}){
                    const auto joint=point(edge*side,{.34f,.432f});
                    b.tri(joint,point(edge*side,side>0?a:c),point(edge*side,side>0?c:a),d.teal,d.hide);
                }
            }
        }
        for(float t:{-1.f,1.f}){
            d.box(seatX+t*1.56f,.509f,centre,.157f,.447f,1.015f,stone,.058f,d.stone);
            d.box(seatX+t*1.56f,.727f,centre,.145f,.038f,.956f,d.gold,.013f,d.metal);
        }
    }
    d.box(seatX,.245f,z,1.21f,.49f,.54f,d.walnut,.071f);
    d.box(seatX,.485f,z,1.88f,.057f,.94f,d.gold,.021f,d.metal);
    d.box(seatX,.537f,z,1.94f,.075f,1.02f,stone,.034f,d.stone);
    // Bronze jardinieres and a crown of arching, individually folded leaves.
    const auto origin=d.at(potX,0,z);
    const V Y(0,1,0);
    const int count=b.detail?20:8;
    b.cone(origin,origin+Y*.66f,.445f,potRadius,d.shell,d.stone,count);
    b.tube(origin+Y*.66f,origin+Y*.691f,potRadius,d.gold,d.metal,count);
    if(b.detail){
        b.tube(origin+Y*.691f,origin+Y*.706f,.641f,d.walnut,d.wood,count);
        b.tube(origin+Y*.056f,origin+Y*.093f,.486f,d.glow,d.lamp,count);
        if(index==2 || index==3)Dinner(d,z);
        else{
            d.box(seatX-.24f,.611f,z,.466f,.069f,.33f,d.walnut,.02f);
            d.box(seatX-.24f,.65f,z,.44f,.023f,.322f,d.cream);
            d.box(seatX-.24f,.665f,z,.461f,.009f,.331f,d.teal);
        }
    }
    for(int k=0;k<count;++k){
        const float angle=k*2.399963f+index;
        const V radial(std::cos(angle),0,std::sin(angle));
        const float t=float(k)/count,r=.71f-.57f*t,h=.87f+1.36f*t;
        const auto stem=origin+Y*.687f+radial*(r*.23f);
        const auto ridge=origin+Y*(h+.166f)+radial*(r*.68f);
        const auto tip=origin+Y*(h+.42f*t)+radial*r;
        const V leaf=glm::mix(V(.015,.134,.098),V(.303,.528,.142),t);
        for(float side:{-1.f,1.f}){
            const V edge=ridge+glm::cross(Y,radial)*(.112f*side)-Y*.065f;
            b.tri(stem,edge,ridge,leaf*(1.f+.23f*side),d.cloth);
            b.tri(ridge,edge,tip,leaf*(1.24f+.22f*side),d.cloth);
        }
    }
}

inline void Build(Fleet::Builder& b,bool night){
    using V=glm::vec3;
    constexpr float y=8.20f,ceiling=11.65f,roof=11.85f;
    const V Y(0,1,0),glass(.021,.137,.205);
    for(float side:{-1.f,1.f}){
        Rooms::Decor d{b,side,night};
        const auto wood=night?V(.177,.076,.059):V(.335,.175,.092);
        const auto cap=night?V(.305,.053,.077):V(.85,.79,.676);
        V a(side*halfGate,0,gateZ),u(-side,0,0);
        // One station list carries the curved glazing, both faces of the
        // pressure roof, sill, cove, floor and inlays through every turn.
        auto section=[&](V c,V v,bool post){
            auto face=[&](V p,V q,V r,V s,V tint,int mat){
                if(side>0)b.quad(p,q,r,s,tint,mat);
                else b.quad(s,r,q,p,tint,mat);
            };
            auto band=[&](float lower,float inner,float upper,float inset,V tint,int mat){
                face(a+Y*lower+u*inner,a+Y*upper+u*inset,c+Y*upper+v*inset,c+Y*lower+v*inner,tint,mat);
            };
            auto surface=[&](float h,V tint,int mat,bool top){
                const V p(0,h,a.z),q(0,h,c.z),l=a+h*Y,r=c+h*Y;
                if(top)face(p,q,r,l,tint,mat);
                else face(l,r,q,p,tint,mat);
            };
            surface(y-.38f,d.ink,ExplorerMesh::Thermal,false);
            surface(y,wood,d.wood,true);
            surface(ceiling,d.shell,d.stone,false);
            surface(roof,cap,ExplorerMesh::Enamel,true);
            band(y-.38f,0,y-.25f,-.23f,d.ink,23);
            band(y-.25f,-.23f,y+.32f,-.23f,cap,ExplorerMesh::Enamel);
            band(y+.32f,-.23f,y+.423f,-.104f,d.gold,d.metal);
            band(y+.423f,-.104f,y+.423f,.318f,d.walnut,d.wood);
            band(y+.423f,.318f,y+.36f,.371f,d.gold,d.metal);
            band(y+.36f,.371f,y+.114f,.223f,d.shell,d.stone);
            band(y+.114f,.223f,y+.08f,.212f,d.glow,d.lamp);
            band(y+.08f,.212f,y,.212f,d.ink,23);
            band(y+.417f,0,ceiling-.292f,0,glass,ExplorerMesh::Windscreen);
            band(ceiling-.312f,-.21f,roof,-.21f,cap,ExplorerMesh::Enamel);
            band(roof,-.21f,roof,0,cap,ExplorerMesh::Enamel);
            band(ceiling-.312f,.092f,ceiling-.312f,-.21f,d.ink,23);
            band(ceiling-.274f,.182f,ceiling-.312f,.092f,d.gold,d.metal);
            band(ceiling-.107f,.506f,ceiling-.274f,.182f,d.shell,d.stone);
            band(ceiling-.107f,.592f,ceiling-.107f,.506f,d.glow,d.lamp);
            band(ceiling,.78f,ceiling-.107f,.592f,d.shell,d.stone);
            if(b.detail){
                band(y+.005f,.911f,y+.005f,.858f,d.gold,d.metal);
                band(y+.005f,.955f,y+.005f,.922f,d.ink,23);
                band(roof+.004f,1.04f,roof+.004f,.56f,d.ink,23);
                band(roof+.004f,1.173f,roof+.004f,1.12f,d.gold,d.metal);
            }
            if(post){
                b.beam(a+Y*(y+.42f),a+Y*(ceiling-.295f),.061f,.073f,d.ink,23);
                b.beam(a+u*.094f+Y*(y+.434f),a+u*.094f+Y*(ceiling-.297f),.025f,.021f,d.gold,d.metal);
            }
            a=c;u=v;
        };
        section({side*halfGate,0,neck},u,true);
        for(int k=1;k<=16;++k){
            const float t=k/16.f,z=glm::mix(neck,flare,t);
            const float slope=(Beam(true)-halfGate)*6*t*(1-t)/(flare-neck);
            section({side*Width(z),0,z},glm::normalize(V(-side,0,slope)),k%4==1);
        }
        for(int k=1;k<=2*bays;++k)section({side*Beam(true),0,flare+.5f*bay*k},u,true);
        for(int k=1;k<=24;++k){
            const float t=k*glm::half_pi<float>()/24.f;
            const float x=k==24?0:side*Beam(true)*std::cos(t),z=(bow-fore)*std::sin(t);
            section({x,0,fore+z},-glm::normalize(V(x/(Beam(true)*Beam(true)),0,z/((bow-fore)*(bow-fore)))),k%8==1);
        }
        // A single sill-free arch frames the view from the lounge. The
        // curved inner reveal stays above a standing suit at either jamb.
        d.box(halfGate-.055f,1.726f,gateZ,.318f,3.452f,.372f,d.shell,.07f,d.stone);
        constexpr float spring=2.39f,reach=halfGate-.222f;
        d.box(halfGate-.219f,spring*.5f,gateZ,.022f,spring,.108f,d.glow,0,d.lamp);
        const int divisions=b.detail?16:8;
        V a0=d.at(reach,spring,gateZ);
        for(int j=1;j<=divisions;++j){
            const float angle=glm::half_pi<float>()*j/divisions;
            const V a1=d.at(reach*std::cos(angle),spring+.922f*std::sin(angle),gateZ);
            for(float face:{-1.f,1.f}){
                const V offset(0,0,.176f*face);
                const V p=a0+offset,q=a1+offset;
                const V highP(p.x,ceiling,p.z),highQ(q.x,ceiling,q.z);
                if(side==face)b.quad(p,highP,highQ,q,d.shell,d.stone);
                else b.quad(q,highQ,highP,p,d.shell,d.stone);
                b.beam(p,q,.047f,.043f,d.gold,d.metal);
            }
            b.beam(a0,a1,.18f,.052f,d.shell,d.stone);
            b.beam(a0-Y*.055f,a1-Y*.055f,.053f,.013f,d.glow,d.lamp);
            a0=a1;
        }
        // Fine inlays follow the full length of the walking lane. Wider
        // lines on the roof break up glare in the view from the bridge.
        constexpr float runEnd=fore+4.f,span=runEnd-gateZ,mid=(gateZ+runEnd)*.5f;
        d.box(.485f,.006f,mid,.97f,.008f,span,d.teal,0,d.cloth);
        d.box(.944f,.011f,mid,.029f,.004f,span,d.gold,0,d.metal);
        d.box(.87f,.011f,mid,.016f,.004f,span,d.gold,0,d.metal);
        d.box(1.02f,3.394f,mid,.123f,.104f,span,d.walnut,0,d.wood);
        d.box(1.02f,3.335f,mid,.051f,.014f,span,d.glow,0,d.lamp);
        // Matte centre insert beneath the projected globe's sightline.
        d.box(.91f,roof-y+.006f,57.f,1.82f,.005f,84.f,d.ink,ExplorerMesh::Thermal);
        d.box(3.12f,roof-y+.006f,58.f,2.57f,.005f,72.f,d.ink,0,23);
        if(b.detail)for(int i=0;i<16;++i)
            d.box(1.44f+.51f*i,.003f,58.f,.009f,.004f,72.f,wood*.465f);
        WineCellar(d);
        for(int i=0;i<bays;++i){
            ConversationBay(d,i);
            const float z=flare+(i+.5f)*bay;
            d.box(3.12f,roof-y+.012f,z,2.46f,.005f,11.85f,glass,0,23);
            d.box(4.75f,3.493f,z,6.57f,.093f,11.96f,d.ink,0,23);
            d.box(4.75f,3.459f,z,6.39f,.094f,11.79f,d.shell,0,d.stone);
            for(float x:{1.478f,8.02f})
                d.box(x,3.359f,z,.044f,.021f,11.73f,d.glow,0,d.lamp);
            for(float t:{-1.f,1.f}){
                d.box(5.14f,3.266f,z+t*5.87f,9.03f,.151f,.178f,d.shell,.04f,d.stone);
                d.box(5.14f,3.19f,z+t*5.87f,8.99f,.013f,.062f,d.gold,0,d.metal);
                const float end=z+t*5.87f;
                auto sweep=[&](float a){
                    return d.at(9.51f+(Beam(true)-9.62f)*std::sin(a),2.37f+.87f*std::cos(a),end);
                };
                V prev=sweep(0);
                for(int k=1;k<=8;++k){
                    const V next=sweep(glm::half_pi<float>()*k/8);
                    b.beam(prev,next,.09f,.092f,d.shell,d.stone);
                    prev=next;
                }
            }
        }
    }
    Reception(b,night);
    Suites::Build(b,night);
    Club::Build(b,night);
    Engineering::Build(b,night);
    Pool::Build(b,night);
}
}
