#pragma once
#include "PromenadePoolLayout.h"
#include "WayfarerRooms.h"
#include <glm/gtc/constants.hpp>

namespace Wayfarer::Pool {
// Each frond curves over a central rib. Fold both edges down separately so
// even a low overhead light picks out the crown against the dark glazing.
inline void Palm(Fleet::Builder& b,glm::vec3 p,const Rooms::Decor& d){
    using V=glm::vec3;
    const V up(0,1,0);
    b.cone(p,p+.584f*up,.332f,.46f,d.ink,d.stone,b.detail?24:12);
    b.tube(p+.574f*up,p+.609f*up,.48f,d.gold,d.metal,b.detail?24:12);
    b.tube(p+.609f*up,p+.624f*up,.441f,d.walnut,d.wood,14);
    for(int j=0;j<3;++j){
        const auto u=Fleet::Builder::circle(j,3);
        V root=p+up*.617f+V(u.x,0,u.y)*.084f;
        V tip=root+up*(.76f+.223f*j)+V(u.x,0,u.y)*.184f;
        b.cone(root,tip,.057f,.029f,d.oak,d.wood,8);
        for(int i=0;i<(b.detail?8:5);++i){
            const auto q=Fleet::Builder::circle(i+3*j,8);
            const V dir(q.x,0,q.y),edge=glm::cross(up,dir);
            const V leaf=glm::mix(V(.029f,.165f,.096f),V(.259f,.402f,.132f),float((i+3*j)%7)/6.f);
            auto point=[&](float t,float s){
                const float w=(.014f+.087f*std::sin(glm::pi<float>()*t));
                return tip+dir*(.593f*t)+edge*(s*w)+up*(t*(1.14f-.116f*(i%3)-1.078f*t)-std::abs(s)*.41f*w);
            };
            const int bends=b.detail?6:3;
            for(int k=0;k<bends;++k)for(int h=-1;h<=0;++h){
                const float l=float(k)/bends,r=float(k+1)/bends;
                const auto a=point(l,h),c=point(r,h),v=point(r,h+1),w=point(l,h+1);
                b.quad(a,c,v,w,leaf,d.cloth);
                b.quad(w,v,c,a,.72f*leaf,d.cloth);
            }
        }
    }
}

inline void SunDeck(Fleet::Builder& b,Rooms::Decor& d){
    using V=glm::vec3;
    const V teak(.176f,.081f,.041f),steel(.366f,.44f,.50f);
    for(float s:{-1.f,1.f})Palm(b,d.at(loungeX,0,z+s*palmOffset),d);
    // Keep both the pool-side passage and the stair rails completely open.
    for(float c:loungers){
        const V p=d.at(loungeX,0,c);
        for(float t:{-1.f,1.f}){
            b.box(p+V(0,.152f,t*.771f),{.441f,.152f,.069f},steel,d.metal,.039f);
            b.box(p+V(.496f*t,.316f,0),{.036f,.077f,daybedHalf.y},teak,d.wood,.026f);
        }
        b.box(p+V(0,.314f,0),{.479f,.039f,1.126f},teak,d.wood,.027f);
        b.box(p+V(0,.433f,.369f),{.451f,.086f,.736f},d.cream,d.hide,.071f);
        const float a=.432f;
        const V normal(0,std::cos(a),std::sin(a)),tangent(0,-std::sin(a),std::cos(a));
        const glm::mat3 tilt(V(1,0,0),normal,tangent);
        const V back=p+V(0,.432f,-.391f)-tangent*.377f;
        b.box(back,{.451f,.088f,.374f},d.cream,d.hide,.073f,tilt);
        b.box(back+.115f*normal-.222f*tangent,{.357f,.067f,.119f},d.jade,d.cloth,.058f,tilt);
        if(!b.detail)continue;
        for(float t:{-1.f,1.f}){
            b.beam(back+V(.359f*t,-.215f,0),back+V(.359f*t,-.074f,0),.019f,.023f,steel,d.metal);
            b.box(p+V(.494f*t,.398f,0),{.015f,.007f,1.056f},d.gold,d.metal);
        }
        b.box(p+V(0,.532f,.805f),{.45f,.022f,.231f},d.teal,d.cloth,.02f);
        for(float t:{-1.f,1.f})b.box(p+V(0,.556f,.805f+t*.169f),{.449f,.003f,.011f},d.gold,d.cloth);
    }
}

inline void Build(Fleet::Builder& b,bool night){
    using V=glm::vec3;
    using D=Rooms::Decor;
    D d{b,1,night};
    SunDeck(b,d);
    const V stone=night?V(.067f,.089f,.129f):V(.142f,.186f,.204f),liner=night?V(.033f,.128f,.254f):V(.059f,.341f,.379f);
    const V poolLight=night?V(.092f,.81f,1.29f):V(.076f,1.11f,1.04f);
    const V ceramic=night?V(.039f,.09f,.185f):V(.111f,.431f,.436f);
    const V up(0,1,0);
    // The tile bed covers the existing promenade floor. Its square
    // corners are buried in the rounded plinth.
    d.box(x,tile*.5f,z,2*halfX,tile,2*halfZ,ceramic,0,D::stone);
    for(float s:{-1.f,1.f}){
        V a=d.at(x+s*rail,0,mouth),u(0,0,-1);
        auto section=[&](V c,V v){
            auto strip=[&](float left,float low,float right,float high,V tint,int material){
                const V p=a+left*u+low*up,q=c+left*v+low*up;
                const V r=c+right*v+high*up,t=a+right*u+high*up;
                if(s>0)b.quad(p,q,r,t,tint,material);
                else b.quad(t,r,q,p,tint,material);
            };
            // Recessed light behind the waterline, rolled stone coping,
            // and bronze inlay over the double curve of the hull side.
            strip(0,0,0,.79f,liner,D::stone);
            strip(0,.79f,.032f,.82f,d.gold,D::metal);
            strip(.032f,.82f,.032f,.879f,poolLight,D::lamp);
            strip(.032f,.879f,0,.91f,d.marine,D::stone);
            strip(0,.91f,0,rim-.038f,liner,D::stone);
            strip(0,rim-.038f,.04f,rim,stone,D::stone);
            strip(.04f,rim,.245f,rim,stone,D::stone);
            strip(.245f,rim,.269f,rim,poolLight,D::lamp);
            strip(.269f,rim,.328f,rim,stone,D::stone);
            strip(.328f,rim,wall,rim-.042f,stone,D::stone);
            strip(wall,rim-.042f,wall,1.034f,stone,D::stone);
            strip(wall,1.034f,wall-.042f,1.001f,d.gold,D::metal);
            strip(wall-.042f,1.001f,wall-.042f,.978f,poolLight,D::lamp);
            strip(wall-.042f,.978f,wall-.074f,.21f,d.walnut,D::wood);
            strip(wall-.074f,.21f,wall-.035f,.172f,d.gold,D::metal);
            strip(wall-.035f,.172f,wall-.035f,.142f,d.ink,D::stone);
            strip(wall-.035f,.142f,wall-.117f,.13f,poolLight,D::lamp);
            strip(wall-.117f,.13f,wall-.117f,0,d.ink,D::stone);
            a=c;u=v;
        };
        for(int end:{-1,1}){
            const V origin=d.at(x+s*(halfX-corner),0,z+end*(halfZ-corner));
            const int count=b.detail?12:5;
            for(int k=0;k<=count;++k){
                const float t=glm::half_pi<float>()*(float(k)/count+(end<0?-1.f:0.f));
                const V normal(s*std::cos(t),0,std::sin(t));
                section(origin+normal*corner,normal);
            }
        }
        section(d.at(x,0,z+halfZ),{0,0,1});
    }

    // Continuous brass rails climb over a dry landing and descend
    // between the same seven risers represented in the walking solver.
    d.box(x,rim*.5f,(landing+mouth)*.5f,rail*2,rim,mouth-landing,stone,.018f,D::stone);
    for(int i=0;i<steps;++i){
        for(bool wet:{false,true}){
            const float top=wet?rim-(i+1)*drop:(i+1)*rise;
            const float centre=(wet?mouth:approach)+(i+.5f)*run;
            d.box(x,top*.5f,centre,2*rail,top,run,wet?liner:d.oak,.013f,wet?D::stone:D::wood);
            d.box(x,top+.002f,centre+(wet?1.f:-1.f)*.127f,2*rail-.048f,.004f,.028f,
                  wet?poolLight:d.glow,0,D::lamp);
            if(b.detail)for(float offset:{-.038f,.038f})
                d.box(x,top+.001f,centre+offset,2*rail-.09f,.003f,.012f,d.ink,0,D::stone);
        }
    }
    for(float s:{-1.f,1.f}){
        const float edge=x+s*rail;
        V prev{};
        auto post=[&](float q,float base,float h){
            const V top=d.at(edge,h,q);
            b.tube(d.at(edge,base,q),top,.032f,d.gold,D::metal,10);
            d.drum(edge,base,q,.074f,.041f,d.nickel);
            if(prev.y!=0)b.tube(prev,top,.044f,d.gold,D::metal,12);
            b.oval(top,V(.047f),d.gold,D::metal);
            prev=top;
        };
        post(approach+.07f,0,.924f);
        post(landing+.075f,0,rim+.84f);
        post(mouth-.075f,0,rim+.84f);
        post(exit-.07f,tile,.924f);
        if(!b.detail)continue;
        // Ribbed veneer catches light on the promenade side of the hull.
        for(int i=-12;i<=12;++i){
            const float q=z+.455f*i;
            const V bottom=d.at(x+s*(halfX+wall-.073f),.215f,q);
            b.beam(bottom,bottom+V(s*.031f,.758f,0),.012f,.023f,i%4?d.oak:d.gold,
                   i%4?D::wood:D::metal,.006f);
        }
        for(int i=-5;i<=5;++i){
            const float q=z+.99f*i;
            const V point=d.at(x+s*halfX,.55f,q);
            b.tube(point,point-V(s*.019f,0,0),.103f,d.gold,D::metal,14);
            b.tube(point-V(s*.019f,0,0),point-V(s*.027f,0,0),.079f,poolLight,D::lamp,14);
        }
    }
    if(!b.detail)return;
    // Bronze-edged compass rose under the water, paired with an oval
    // luminaire. The shader reflects the same opening above the swimmer.
    for(int k=-11;k<=11;++k)d.box(x+k*.244f,tile+.001f,z,.008f,.002f,13.12f,liner,0,D::stone);
    for(int k=-26;k<=26;++k)d.box(x,tile+.001f,z+k*.25f,5.36f,.002f,.008f,liner,0,D::stone);
    constexpr int count=64;
    for(int i=0;i<count;++i){
        auto radial=[](int k){
            const float t=glm::two_pi<float>()*k/count;
            return V(std::sin(t),0,std::cos(t));
        };
        const V a=radial(i),c=radial(i+1);
        const V centre=d.at(x,tile+.005f,z);
        b.tri(centre,centre+a*1.47f,centre+c*1.47f,d.marine,D::stone);
        b.quad(centre+a*1.47f,centre+a*1.52f,centre+c*1.52f,centre+c*1.47f,d.gold,D::metal);
        if(i%8==0){
            const V root=centre+.004f*up,tip=root+a*(i%16?.96f:1.36f);
            b.tri(root,root+radial(i-4)*.344f,tip,d.gold,D::metal);
            b.tri(root,tip,root+radial(i+4)*.344f,d.cream,D::stone);
        }
        const V oval=d.at(x,3.075f,z),r(1.88f,0,4.16f);
        const V p=oval+a*r,q=oval+c*r;
        b.quad(q,p,p+up*.122f,q+up*.122f,d.gold,D::metal);
        b.quad(p,q,q+c*.12f,p+a*.12f,d.glow,D::lamp);
        b.quad(p+a*.12f,q+c*.12f,q+c*.12f+up*.122f,p+a*.12f+up*.122f,d.gold,D::metal);
        if(i%16==0)b.tube(p+up*.09f,p+up*.369f,.027f,d.gold,D::metal,8);
    }
}
}
