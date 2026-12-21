#pragma once
#include "CruiseLowerLayout.h"
#include "WayfarerRooms.h"
#include "PromenadePool.h"

namespace CruiseLower {
using V=glm::vec3;
using D=Wayfarer::Rooms::Decor;
using B=Fleet::Builder;
inline constexpr V up{0,1,0},right{1,0,0},front{0,0,1};
inline constexpr V marble{.853f,.873f,.864f},graphite{.033f,.049f,.068f},silver{.632f,.704f,.762f};
inline constexpr V lagoon{.073f,.877f,1.24f};

inline void GuestRoom(B& b,const D& d,float s){
    const auto at=[&](float x,float h,float z){return V(s*x,guestFloor+h,z);};
    const auto slab=[&](Footprint f,float h,float depth,V color,int mat,float edge=0.f){
        b.box(at(f.x,h,f.z),{f.width*.5f,depth*.5f,f.length*.5f},color,mat,edge);
    };
    for(auto f:{partition,jambL,jambR})slab(f,headroom*.5f,headroom,d.shell,D::stone,.016f);
    const float x=mattress.x,z=mattress.z;
    b.box(at(x,2.458f,jambL.z),{.993f,.17f,.08f},d.walnut,D::wood,.024f);
    for(float side:{-1.f,1.f}){
        const V post=at(x+.985f*side,1.142f,jambL.z);
        b.box(post,{.033f,1.142f,.092f},d.gold,D::metal,.014f);
        b.box(post+.094f*front,{.013f,1.113f,.005f},d.glow,D::lamp);
    }
    b.box(at(x,2.276f,jambL.z),{.968f,.016f,.062f},d.glow,D::lamp);
    slab(locker,1.227f,2.454f,d.walnut,D::wood,.053f);
    slab(head,.263f,.526f,d.oak,D::wood,.03f);
    b.box(at(x,1.444f,-10.514f),{1.83f,.968f,.112f},d.walnut,D::wood,.056f);
    b.box(at(x,1.327f,-10.349f),{1.181f,.789f,.077f},d.teal,D::hide,.065f);
    b.box(at(x,2.204f,-10.324f),{1.32f,.031f,.073f},d.gold,D::metal,.016f);
    b.box(at(x,2.167f,-10.286f),{1.213f,.013f,.026f},d.glow,D::lamp);
    slab(mattress,.168f,.336f,d.oak,D::wood,.059f);
    if(!b.detail){
        slab(mattress,.551f,.426f,d.linen,D::cloth);
        return;
    }
    Fleet::Casino::Lettering(b,s>0?"GUEST 06":"GUEST 05",at(x,2.452f,jambL.z+.084f),
                             right,up,.123f,d.linen,D::lamp);
    for(int j=0;j<3;++j){
        const auto p=at(locker.x-.367f,1.224f,locker.z+.814f*(j-1));
        b.box(p,{.022f,1.117f,.387f},d.shell,D::hide,.016f);
        b.box(p-s*.043f*right+.247f*front,{.024f,.187f,.018f},d.gold,D::metal,.008f);
    }
    LuxuryMesh::Yacht tailor{b,d.night};
    const auto cushion=[&](V p,V r,V tint){tailor.upholstery(p,r,tint,d.cream,D::cloth,0,.328f);};
    cushion(at(x,.511f,z),{1.045f,.174f,1.331f},d.linen);
    cushion(at(x,Wayfarer::Rooms::quilt-.062f,z+.393f),{1.056f,.062f,.951f},d.cream);
    cushion(at(x,.733f,z+.98f),{1.056f,.042f,.245f},d.jade);
    for(float end:{-1.f,1.f}){
        cushion(at(x+end*Wayfarer::Rooms::pillowSide,.757f,z-.84f),{.45f,.11f,.249f},d.linen);
        const V p=at(x+end*1.461f,.527f,-10.191f);
        b.tube(p,p+up*.039f,.145f,d.gold,D::metal,14);
        b.tube(p+up*.039f,p+up*.423f,.026f,d.gold,D::metal,10);
        b.cone(p+up*.418f,p+up*.654f,.176f,.107f,d.glow,D::lamp,16);
        b.box(at(x+end*.94f,2.592f,z),{.041f,.037f,1.55f},d.glow,D::lamp,.013f);
    }
    for(int i=-6;i<=6;++i){
        const float length=.144f+.078f*std::cos(i*1.19f);
        b.box(at(x+.137f*i,1.592f,-10.262f),{.045f,length,.015f},i%2?d.jade:d.gold,D::metal,.011f);
    }
}

inline void Engine(B& b,const D& d){
    // The +Z face is the exact backplane for HelmDisplay's live telemetry.
    const V panel=displayCenter-.057f*front;
    b.box(panel,{.873f,.524f,.043f},D::nickel,D::metal,.036f);
    b.box(displayCenter-.009f*front,{displayHalf.x,displayHalf.y,.005f},d.ink,Fleet::Polished);
    b.box({console.x,guestFloor+.918f,console.z},{.896f,.049f,.218f},D::marine,D::metal,.039f);
    b.box({console.x,guestFloor+.445f,console.z-.104f},{.795f,.44f,.097f},D::nickel,D::metal,.041f);
    b.box({console.x,guestFloor+.894f,console.z+.22f},{.831f,.013f,.006f},D::ice,D::lamp);
    b.box({console.x,guestFloor+1.745f,console.z-.188f},{.891f,.876f,.037f},D::marine,D::metal);
    const V axis(core.x,guestFloor,core.y);
    auto disk=[&](float lo,float hi,float r,V tint,int mat){
        b.tube(axis+up*lo,axis+up*hi,r,tint,mat,b.detail?28:10);
    };
    disk(0,.098f,radius,D::marine,D::metal);
    disk(.098f,.141f,.689f,D::ice,D::lamp);
    disk(.141f,.32f,.618f,D::nickel,D::metal);
    disk(.32f,2.263f,.211f,d.teal,Fleet::Polished);
    disk(2.263f,2.416f,.544f,D::marine,D::metal);
    disk(2.416f,2.464f,.492f,D::ice,D::lamp);
    disk(2.464f,headroom,.598f,D::nickel,D::metal);
    const int coils=b.detail?8:4;
    for(int j=0;j<coils;++j){
        const float t=(j+.5f)/coils,h=.33f+1.91f*t;
        b.ring(axis+up*h,up,.369f+.091f*std::sin(glm::pi<float>()*t),.048f,d.gold,D::metal);
        disk(h-.058f,h+.058f,.221f,D::ice,D::lamp);
    }
    for(int j=0;j<5;++j){
        const auto q=B::circle(j,5);
        const V n(q.x,0,q.y);
        const auto low=axis+up*.318f+n*.536f,high=axis+up*2.178f+n*.601f;
        b.beam(low,high,.041f,.044f,D::marine,D::metal);
        b.beam(high,axis+up*2.303f+n*.44f,.043f,.04f,D::nickel,D::metal);
    }
    for(float t:{-1.f,1.f}){
        const V p(core.x+.196f*t,guestFloor+2.477f,core.y-.487f);
        b.tube(p,p-2.88f*front,.094f,t>0?D::nickel:d.gold,D::metal,12);
        if(b.detail)for(int j=1;j<=4;++j)
            b.tube(p-j*.66f*front,p-(j*.66f+.086f)*front,.113f,D::marine,D::metal,10);
    }
    if(b.detail)Fleet::Casino::Lettering(b,"FTL",displayCenter+.742f*up-.141f*front,right,up,.162f,D::ice,D::lamp);
}

inline void Workshop(B& b,const D& d){
    const V table(-workshop.x,guestFloor,workshop.z);
    b.box(table+.45f*up,{.808f,.45f,.374f},D::marine,D::metal,.051f);
    b.box(table+.936f*up,{.839f,.045f,.416f},D::nickel,D::metal,.029f);
    b.box(table+1.793f*up-.357f*front,{.837f,.812f,.053f},d.ink,D::metal,.038f);
    b.box(table+2.49f*up-.177f*front,{.82f,.07f,.163f},D::nickel,D::metal,.026f);
    b.box(table+2.406f*up-.122f*front,{.713f,.019f,.056f},D::ice,D::lamp);
    for(int i=0;i<4;++i){
        const float h=.092f+i*.766f;
        const V base(-cargo.x,guestFloor+h,cargo.z);
        b.box(base,{.491f,.047f,1.628f},D::marine,D::metal,.024f);
        if(i==3)break;
        for(int j=-1;j<=1;++j){
            const V p=base+V(0,.369f,j*1.074f);
            b.box(p,{.441f,.322f,.499f},i==1?D::nickel:D::enamel,D::metal,.062f);
            if(!b.detail)continue;
            b.box(p+.445f*right,{.023f,.234f,.415f},graphite,D::metal,.012f);
            for(float s:{-1.f,1.f})
                b.box(p+.469f*right+s*.304f*front,{.018f,.31f,.028f},D::safety,D::hide,.007f);
            b.box(p+.476f*right+.127f*up,{.009f,.023f,.152f},silver,D::metal,.006f);
        }
    }
    if(!b.detail)return;
    for(int j=-3;j<=3;++j){
        const V p=table+V(.197f*j,2.187f,-.254f);
        const float length=.168f+.016f*j;
        b.ring(p,front,.069f,.014f,silver,D::metal);
        b.box(p-up*(length+.06f),{.023f,length,.011f},D::nickel,D::metal,.009f);
        b.box(p-up*(2*length+.139f),{.037f,.108f,.023f},D::safety,D::hide,.018f);
    }
    for(int i=0;i<3;++i){
        b.box(table+V(0,.187f+i*.262f,.38f),{.721f,.115f,.017f},D::nickel,D::metal,.014f);
        b.box(table+V(0,.205f+i*.262f,.404f),{.27f,.022f,.014f},graphite,D::metal,.009f);
    }
}

inline void Services(B& b,const D& d,float s){
    const V a(serviceWall.x*s,guestFloor,serviceWall.z);
    b.box(a+1.31f*up,{.052f,1.31f,2.99f},D::marine,D::metal,.028f);
    const V p(utility.x*s,guestFloor,utility.z);
    b.box(p+up*1.232f,{.86f,1.232f,.358f},graphite,D::metal,.063f);
    for(float t:{-1.f,1.f}){
        const V door=p+V(t*.415f,1.226f,-.358f);
        b.box(door,{.404f,1.13f,.027f},d.shell,D::stone,.022f);
        b.box(door-t*.308f*right-.042f*front,{.022f,.204f,.019f},d.gold,D::metal,.012f);
        if(b.detail)for(int i=0;i<4;++i)
            b.box(door+V(0,.663f+.073f*i,-.03f),{.264f,.016f,.005f},graphite,D::metal);
    }
    b.box(a-s*.089f*right+2.471f*up,{.067f,.052f,2.916f},D::ice,D::lamp,.02f);
    b.box(a-s*.101f*right+.09f*up,{.056f,.082f,2.878f},D::nickel,D::metal,.016f);
}

inline void Rotunda(B& b,const D& d){
    const V o(rotunda.x,lobbyFloor,rotunda.y);
    const int n=b.detail?64:24;
    // Circular inlays and the ceiling recess end before the lift doors.
    auto disk=[&](float y,float h,float r,V color,int mat){
        b.tube(o+y*up,o+(y+h)*up,r,color,mat,n);
    };
    // Leave the full lift aperture free at both floor and ceiling.
    disk(.001f,.006f,2.75f,graphite,D::stone);
    disk(.007f,.004f,2.665f,silver,D::metal);
    disk(.011f,.004f,2.626f,marble,D::stone);
    disk(.015f,.004f,2.511f,graphite,D::stone);
    disk(.019f,.003f,2.476f,d.gold,D::metal);
    disk(.022f,.004f,2.428f,marble,D::stone);
    disk(2.543f,.086f,2.758f,graphite,D::metal);
    disk(2.499f,.044f,2.674f,d.shell,D::stone);
    disk(2.467f,.032f,2.462f,D::nickel,D::metal);
    disk(2.458f,.009f,2.409f,graphite,D::stone);
    b.ring(o+2.479f*up,up,2.313f,.051f,d.glow,D::lamp);
    b.ring(o+2.464f*up,up,1.27f,.039f,silver,D::metal);
    // The recessed blue strip sits behind a projecting marble lip. The
    // rear is open so a suited crew member can stand behind the desk.
    struct Edge{float r,h;V color;int finish;};
    const Edge profile[]={
        {deskInner,.028f,graphite,D::metal},{2.011f,.028f,graphite,D::metal},
        {2.011f,.134f,silver,D::metal},{2.104f,.168f,d.walnut,D::wood},
        {2.104f,.857f,silver,D::metal},{2.066f,.88f,lagoon,D::lamp},
        {2.066f,.931f,graphite,D::metal},{deskOuter,.931f,marble,D::stone},
        {deskOuter,1.036f,marble,D::stone},{2.151f,1.063f,marble,D::stone},
        {deskInner,1.063f,d.teal,D::hide}
    };
    auto radial=[](float a){return V(std::sin(a),0,std::cos(a));};
    for(int i=0;i<n;++i){
        const V u=radial(sweep*(2.f*i/n-1.f)),v=radial(sweep*(2.f*(i+1)/n-1.f));
        for(size_t j=0;j<std::size(profile);++j){
            const auto& a=profile[j];const auto& c=profile[(j+1)%std::size(profile)];
            auto p=[&](V dir,Edge e){return o+dir*e.r+e.h*up;};
            b.quad(p(u,a),p(v,a),p(v,c),p(u,c),a.color,a.finish);
            if(!i)b.tri(o+u*1.81f+.504f*up,p(u,c),p(u,a),silver,D::metal);
            if(i+1==n)b.tri(o+v*1.81f+.504f*up,p(v,a),p(v,c),silver,D::metal);
        }
        if(b.detail){
            const V post=o+2.113f*u;
            b.beam(post+.167f*up,post+.857f*up,.016f,.023f,d.oak,D::wood);
        }
    }
    // Suspended-looking orbital sculpture anchored into a stepped plinth.
    disk(.026f,.119f,plinth,graphite,D::stone);
    disk(.145f,.032f,.598f,silver,D::metal);
    disk(.177f,.524f,.432f,marble,D::stone);
    disk(.701f,.039f,.487f,lagoon,D::lamp);
    disk(.74f,.077f,.521f,silver,D::metal);
    disk(.817f,.67f,.049f,D::nickel,D::metal);
    const V hub=o+1.489f*up;
    b.oval(hub,V(.262f),silver,Fleet::Polished);
    for(int k=0;k<3;++k){
        const V normal=glm::normalize(V(k==1?.83f:-.47f,.239f-.504f*k,.46f));
        const V tangent=glm::normalize(glm::cross(up,normal));
        const V spoke=glm::cross(normal,tangent);
        const float radius=.496f+.118f*k;
        b.ring(hub,normal,radius,.022f,k==1?d.gold:silver,D::metal);
        b.oval(hub+radius*(k==0?spoke:k==1?tangent:-tangent),V(.064f+.017f*k),silver,Fleet::Polished);
    }
    if(!b.detail)return;
    for(int i=0;i<20;++i){
        const V ray=radial(glm::two_pi<float>()*i/20.f);
        const V light=o+2.562f*ray;
        b.tube(light+2.479f*up,light+2.501f*up,.075f,graphite,D::metal,10);
        b.tube(light+2.473f*up,light+2.48f*up,.051f,d.glow,D::lamp,10);
    }
    b.box(o+V(0,1.171f,1.909f),{.774f,.139f,.034f},graphite,D::metal,.026f);
    Fleet::Casino::Lettering(b,"RECEPTION",o+V(0,1.177f,1.946f),right,up,.156f,d.linen,D::lamp);
    for(float s:{-1.f,1.f}){
        const V p=o+radial(s*.684f)*1.874f+1.065f*up;
        b.tube(p,p+.037f*up,.146f,silver,D::metal,14);
        b.tube(p+.037f*up,p+.301f*up,.019f,d.gold,D::metal,10);
        b.cone(p+.301f*up,p+.474f*up,.147f,.101f,d.glow,D::lamp,18);
    }
}

inline void Meeting(B& b,const D& d,float side){
    const V centre(side*tea.x,lobbyFloor,tea.y);
    b.tube(centre,centre+.052f*up,.364f,graphite,D::metal,20);
    b.cone(centre+.052f*up,centre+.439f*up,.187f,.117f,silver,D::metal,20);
    b.tube(centre+.439f*up,centre+.483f*up,teaRadius,silver,D::metal,24);
    b.tube(centre+.483f*up,centre+.506f*up,teaRadius-.013f,marble,D::stone,24);
    for(float end:{-1.f,1.f}){
        const auto area=Chair(end);
        const V p(side*area.x,lobbyFloor,area.z);
        b.tube(p,p+.063f*up,.404f,silver,D::metal,16);
        b.cone(p+.063f*up,p+.234f*up,.264f,.423f,graphite,D::metal,16);
        auto seat=[&](V offset,V r,V color){
            if(b.detail)LuxuryMesh::Yacht{b,d.night}.upholstery(p+offset,r,color,silver,D::hide);
            else b.box(p+offset,r,color,D::hide);
        };
        seat({0,.356f,-.059f*end},{.461f,.135f,.429f},graphite);
        seat({0,.683f,.372f*end},{.526f,.489f,.134f},d.ink);
        for(float s:{-1.f,1.f})seat({s*.483f,.438f,0},{.081f,.232f,.481f},D::marine);
        if(b.detail){
            seat({0,.661f,.171f*end},{.374f,.172f,.104f},d.teal);
            const V cup=centre+V(.085f*side,.508f,.274f*end);
            b.tube(cup,cup+.012f*up,.091f,d.teal,D::stone,14);
            b.cone(cup+.012f*up,cup+.121f*up,.039f,.056f,d.cream,D::stone,14);
            b.tube(cup+.121f*up,cup+.123f*up,.049f,d.walnut,D::wood,14);
        }
    }
}

inline void Build(B& b,bool night){
    const D d{b,1,night};
    Engine(b,d);
    Workshop(b,d);
    Rotunda(b,d);
    for(float side:{-1.f,1.f}){
        GuestRoom(b,d,side);
        Services(b,d,side);
        Meeting(b,d,side);
        Wayfarer::Pool::Palm(b,{side*palm.x,lobbyFloor,palm.y},d);
    }
}
}
