#pragma once
#include "PickupGeometry.h"

// Decorative shells in the game's palm frame. The three families repeat
// their gem colour and crest on the matching inventory cell.
namespace PickupMesh::Energy {
using Fleet::Builder;
using Fleet::Metal;
using Fleet::Paint;
using Fleet::Light;
inline constexpr V x(1,0,0),y(0,1,0),z(0,0,1);
inline constexpr V ink(.022f,.035f,.074f),slate(.096f,.16f,.237f),silver(.46f,.6f,.68f),
    ivory(.85f,.9f,.86f),brass(.91f,.43f,.076f),white(1.25f,1.46f,1.62f);
struct Theme {V enamel,accent,glow;};
inline constexpr Theme prism{ivory,{.016f,.36f,.4f},{.06f,1.26f,1.65f}},
    nova{{.115f,.081f,.24f},{1.f,.224f,.035f},{1.82f,.61f,.048f}},
    echo{{.14f,.065f,.34f},{.64f,.43f,.87f},{1.28f,.16f,1.85f}};

inline constexpr V Glyph(Kind k){
    return k==Kind::Prism?V(0,155,8):k==Kind::Nova?V(0,212,8):V(0,246,8);
}

// Keep a simple silhouette at distance. Up close, cut a second row of
// facets and a small bright table into the floating gemstone.
inline void Gem(Builder& b,V p,V axis,float length,float radius,V color){
    const auto f=Builder::axes(axis);
    const int n=b.detail?10:5;
    const V a=p-f[2]*length,c=p+f[2]*length;
    for(int i=0;i<n;++i){
        const V u=f*Builder::circle(i,n)*radius,v=f*Builder::circle(i+1,n)*radius;
        const V r=p+u,s=p+v;
        if(!b.detail){
            b.tri(a,s,r,color*(i%2?.51f:.24f),Light);
            b.tri(c,r,s,i%2?color:glm::mix(color,white,.39f),Light);
            continue;
        }
        const V foot=p-.58f*length*f[2],crown=p+.62f*length*f[2];
        const V gleam=glm::mix(color,white,.53f);
        b.tri(a,foot+.56f*v,foot+.56f*u,i%2?.63f*color:.32f*color,Light);
        b.quad(foot+.56f*u,foot+.56f*v,s,r,i%2?.23f*color:.49f*color,Light);
        b.tri(r,s,crown+.51f*u,i%2?color:.66f*color,Light);
        b.tri(crown+.51f*u,s,crown+.51f*v,i%2?gleam:color,Light);
        b.quad(crown+.51f*u,crown+.51f*v,c+.16f*v,c+.16f*u,i%2?color:gleam,Light);
        b.tri(c,c+.16f*u,c+.16f*v,gleam,Light);
    }
}

inline void Crest(Builder& b,V p,V normal,float r,unsigned family){
    const V glow=family==0?prism.glow:family==1?nova.glow:echo.glow;
    V u=glm::cross(y,normal);
    if(family==0){
        for(float s:{-1.f,1.f}){
            const V tip=p+s*y*r;
            b.beam(tip,p+u*(r*.66f),r*.1f,r*.1f,glow,Light);
            b.beam(tip,p-u*(r*.66f),r*.1f,r*.1f,glow,Light);
        }
        Gem(b,p,y,r*.46f,r*.24f,white);
    }else if(family==1){
        for(int i=0;i<8;++i){
            const auto q=Builder::circle(i,8);
            const V d=u*q.x+y*q.y;
            b.beam(p+d*(r*.48f),p+d*(i%2?r*.75f:r),r*.084f,r*.084f,glow,Light);
        }
        b.tube(p-normal,p+normal,r*.31f,glow,Light,8);
    }else{
        b.ring(p,normal,r*.82f,r*.086f,glow,Light);
        b.ring(p+normal,normal,r*.4f,r*.065f,white,Light);
    }
}

inline void Body(Builder& b,Kind kind,const Theme& t,float half){
    // A broad loop around the wrist, swept cheek panels and a floating
    // glyph. The outer coin on each side defines the resting contact.
    const float scale=kind==Kind::Prism?1.f:kind==Kind::Nova?1.21f:1.37f;
    b.beam({0,-60,-14},{0,74,8},18,23,ink,Fleet::Rubber,7);
    b.box({0,-65,-14},{23,11,29},t.accent,Paint,6);
    b.beam({0,-61,5},{0,-32,55},9,8,t.enamel,Paint,4);
    b.beam({0,-32,55},{0,69,81},9,8,t.enamel,Paint,4);
    b.box({0,84,8},{half-11,37*scale,76*scale},t.enamel,Paint,16);
    b.box({0,71,11},{half-8,16,70*scale},slate,Metal,8);
    for(float s:{-1.f,1.f}){
        const V p(0,85,4);
        const float r=29*scale;
        b.tube(p+x*(s*(half-15)),p+x*(s*(half-5)),r,brass,Metal,10);
        b.tube(p+x*(s*(half-8)),p+x*(s*(half-6)),r*.86f,ink,Paint,10);
        b.ring(p+x*(s*(half-3)),x,r*.88f,3,silver,Metal);
        Crest(b,p+x*(s*(half-5)),s*x,r*.67f,unsigned(kind)-unsigned(Kind::Prism));
        if(!b.detail)continue;
        // An enamel chapter ring with four gold cardinal marks surrounds
        // each crest. Keep it inside the existing silver lip.
        const V face=p+x*(s*(half-4.8f));
        for(int k=0;k<12;++k){
            const V q=Builder::circle(k,12),d=q.x*y+q.y*z;
            const bool accent=k%3==0;
            b.beam(face+d*(r*(accent?.68f:.723f)),face+d*(r*.778f),
                   accent?1.f:.54f,.56f,accent?brass:t.accent,accent?Metal:Paint);
        }
        for(int i=-2;i<=2;++i)
            b.box({s*18,8.f+12*i,-3.f+2*i},{2.1f,2,16},slate,Metal,1);
        for(int i=0;i<3;++i)
            b.box({s*(half-8),72,-39.f-7*i},{1.25f,6,1.85f},t.glow,Light);
    }
    const V mark=Glyph(kind);
    for(float s:{-1.f,1.f}){
        const V a=mark+V(18*s,-13,0),c=mark+V(11*s,0,0);
        b.beam(a,c,1.6f,1.6f,t.glow,Light);
        b.beam(c,mark+V(18*s,9,0),1.6f,1.6f,t.glow,Light);
    }
}

inline void Prism(Builder& b){
    Body(b,Kind::Prism,prism,49);
    const V p(0,86,147);
    b.ring(p,x,47,6,prism.accent,Paint);
    b.ring(p,x,40,2,prism.glow,Light);
    Gem(b,p,z,38,24,prism.glow);
    for(float s:{-1.f,1.f}){
        const V a(0,86+25*s,47),c(0,86+54*s,127),d(0,86+19*s,225);
        b.beam(a,c,32,13,ivory,Paint,7);
        b.beam(c,d,23,9,prism.accent,Paint,5);
        b.beam(c+V(0,7*s,0),d+V(0,6*s,0),13,4,silver,Metal);
        if(!b.detail)continue;
        for(float t:{-1.f,1.f}){
            const V inset(32*t,0,0);
            b.beam(a+inset,c+inset,1.61f,2,prism.glow,Light);
            b.box({22*t,86+50*s,140},{3,6,9},brass,Metal,2);
        }
    }
}

inline void Nova(Builder& b){
    Body(b,Kind::Nova,nova,64);
    // A pair of small suns between the two swept tails of a comet.
    b.beam({0,113,-71},{0,154,-123},27,13,nova.accent,Paint,8);
    b.beam({0,82,52},{0,92,208},38,34,nova.enamel,Paint,17);
    b.beam({0,48,119},{0,18,177},23,21,slate,Paint,11);
    const V sun(0,103,268);
    b.oval(sun,{34,34,34},nova.glow,Light);
    b.ring(sun,glm::normalize(V(1,.4f,.32f)),51,5,brass,Metal);
    Gem(b,{0,103,351},z,34,13,nova.glow);
    for(float s:{-1.f,1.f}){
        const V a(0,103+22*s,118),c(0,103+72*s,236),d(0,103+51*s,326),e(0,103+16*s,435);
        b.beam(a,c,34,16,nova.accent,Paint,9);
        b.beam(c,d,30,15,nova.enamel,Paint,7);
        b.beam(d,e,17,8,brass,Metal,5);
        b.beam(d-y*(s*7),e-y*(s*7),8,3,nova.glow,Light);
        if(!b.detail)continue;
        for(float t:{-1.f,1.f}){
            const V edge(34*t,0,0);
            b.beam(a+edge,c+edge,1,3,nova.glow,Light);
            for(int i=0;i<5;++i){
                const V v=glm::mix(c,d,.13f+.18f*i)+x*(30*t);
                b.beam(v+V(0,-8,4),v+V(0,8,-4),2,3,i<3?nova.glow:brass,i<3?Light:Metal);
            }
        }
    }
}

inline void Echo(Builder& b){
    Body(b,Kind::Echo,echo,84);
    b.box({0,91,123},{54,53,91},slate,Metal,23);
    b.box({0,38,156},{35,35,49},echo.enamel,Paint,15);
    const V p(0,108,305);
    b.ring(p,x,104,18,echo.accent,Paint);
    b.ring(p,x,82,5,echo.glow,Light);
    b.ring(p,glm::normalize(V(.33f,1,.2f)),57,6,brass,Metal);
    Gem(b,p,y,53,33,echo.glow);
    for(float s:{-1.f,1.f}){
        b.tube({0,92,125},{63*s,92,125},48,echo.enamel,Paint,b.detail?16:8);
        b.beam({49*s,91,135},{31*s,179,234},16,17,echo.accent,Paint,9);
        b.beam({49*s,91,135},{31*s,37,234},16,17,echo.accent,Paint,9);
        b.ring({21*s,108,305},x,102,4,brass,Metal);
        if(!b.detail)continue;
        b.ring({63*s,92,125},x,31,3,echo.glow,Light);
        for(int i=0;i<16;++i){
            const auto d=Builder::circle(i,16);
            const V ray(0,d.x,d.y),origin=p+x*(19*s);
            b.beam(origin+ray*93.f,origin+ray*(i%4?105.f:119.f),2,3,i%4?echo.glow:white,Light);
        }
    }
}

inline V Radial(int i,int count){
    const auto d=Builder::circle(i,count);
    return {d.x,0,d.y};
}

inline void Shock(Builder& b){
    const V glow(1.69f,.051f,.21f),pink(.86f,.05f,.21f);
    b.tube(-41.f*y,-10.f*y,54,ink,Fleet::Rubber,6);
    b.tube(-18.f*y,6.f*y,60,glow,Light,6);
    b.cone(3.f*y,18.f*y,64,42,pink,Paint,6);
    b.ring(17.f*y,y,32,4,brass,Metal);
    Gem(b,21.f*y,y,19,22,glow);
    for(int i=0;i<6;++i){
        const V d=Radial(i,6);
        b.beam(d*49.f-y*28.f,d*63.f+y*9.f,16,8,slate,Paint,5);
        b.beam(d*62.f+y*10.f,d*41.f+y*23.f,13,6,ivory,Paint,4);
        if(b.detail)b.beam(d*61.f+y*16.f,d*44.f+y*27.f,4,2,glow,Light);
    }
}

inline void Cling(Builder& b){
    const V lime(.35f,1.22f,.085f),jade(.032f,.43f,.205f);
    b.tube(-52.f*y,-38.f*y,42,ink,Fleet::Rubber,12);
    b.oval(-3.f*y,{47,47,47},jade,Paint);
    b.ring(-14.f*y,y,44,4,lime,Light);
    b.ring(27.f*y,y,34,4,ink,Paint);
    Gem(b,36.f*y,y,15,18,lime);
    for(int i=0;i<6;++i){
        const V d=Radial(i,6);
        b.beam(d*31.f+y*14.f,d*56.f-y*24.f,9,10,ink,Fleet::Rubber,6);
        b.oval(d*54.f-y*26.f,V(14),ivory,Paint);
        if(!b.detail)continue;
        b.oval(d*62.f-y*23.f,V(7),lime,Light);
        b.oval(d*38.f+y*19.f,V(9),slate,Metal);
        b.oval(d*42.f+y*21.f,V(5),lime,Light);
    }
}

inline void Flash(Builder& b){
    const V sun(1.63f,1.08f,.15f);
    b.tube(-64.f*y,-39.f*y,27,ink,Paint,8);
    b.oval({},{38,48,38},white,Light);
    b.ring({},y,47,5,brass,Metal);
    for(float s:{-1.f,1.f}){
        b.cone(y*(s*32),y*(s*53),34,20,ivory,Paint,8);
        b.tube(y*(s*53),y*(s*59),14,sun,Light,8);
    }
    for(int i=0;i<8;++i){
        const V d=Radial(i,8);
        for(float s:{-1.f,1.f})
            b.beam(d*31.f+y*(s*37),d*48.f,5,6,i%2?ink:brass,Metal,3);
        if(b.detail)Gem(b,d*47.f,d,10,6,sun);
    }
}

inline void Cell(Builder& b,Kind kind){
    const auto family=unsigned(kind)-unsigned(Kind::PrismCell);
    const Theme& t=family==0?prism:family==1?nova:echo;
    const float r=family==0?34.f:family==1?42.f:48.f;
    const float h=family==0?66.f:family==1?73.f:70.f;
    const int n=family==0?6:family==1?8:12;
    for(float s:{-1.f,1.f}){
        b.tube(y*(h*s),y*((h-13)*s),r,ink,Paint,n);
        b.tube(y*((h-13)*s),y*((h-17)*s),r-1,t.glow,Light,n);
        b.cone(y*((h-17)*s),y*((h-27)*s),r,r-7,t.enamel,Paint,n);
    }
    if(!family)Gem(b,{},y,h-20,22,t.glow);
    else if(family==1){
        for(int i=0;i<3;++i)Gem(b,Radial(i,3)*14.f,y,h-21,14,t.glow);
    }else{
        b.oval({},{27,34,27},t.glow,Light);
        for(float level:{-18.f,18.f})b.ring(y*level,y,32,3,brass,Metal);
    }
    for(float s:{-1.f,1.f}){
        b.box(x*((r-8)*s),{5,h-21,9},t.accent,Paint,3);
        const V p=z*((r-8)*s);
        b.tube(p,p+z*(4*s),r*.61f,ink,Paint,n);
        Crest(b,p+z*(5*s),z*s,r*.45f,family);
        if(b.detail)b.box(x*((r-3)*s),{1,h-28,2.6f},t.glow,Light);
    }
}

inline void Append(Builder& b,Kind kind){
    const auto start=b.vertices.size();
    switch(kind){
    case Kind::Prism:Prism(b);break;
    case Kind::Nova:Nova(b);break;
    case Kind::Echo:Echo(b);break;
    case Kind::Shock:Shock(b);break;
    case Kind::Cling:Cling(b);break;
    case Kind::Flash:Flash(b);break;
    case Kind::PrismCell:case Kind::NovaCell:case Kind::EchoCell:Cell(b,kind);break;
    default:return;
    }
    // Convert the artwork from millimetres before applying the common mount.
    for(size_t i=start;i<b.vertices.size();++i)b.vertices[i].position*=.001f;
}
} // namespace PickupMesh::Energy
