#pragma once
#include "CasinoCards.h"
#include "GrandDeck.h"

namespace Fleet::Casino {
namespace Tables {
inline constexpr V ink(.028f,.016f,.028f),wood(.245f,.065f,.032f),hide(.105f,.032f,.029f);
inline constexpr V gold(.94f,.58f,.175f),print(.99f,.775f,.366f),ivory(.949f,.882f,.737f);
inline constexpr V jade(.016f,.272f,.161f),wine(.218f,.025f,.081f),teal(.012f,.437f,.348f);
inline constexpr V across(1,0,0),away(0,0,-1),up(0,1,0);
constexpr float felt=.930f;

// Each course runs continuously around four quarter circles and the straights.
// The profile goes up the outside, over the cushion and down to the baize.
struct Course {
    float inset,y;
    V color;
    int material;
};
template<std::size_t N>
inline void Moulding(Builder& b,float w,float d,float radius,const Course (&profile)[N],bool closed){
    const int steps=b.detail?9:3;
    const int total=4*(steps+1);
    auto point=[&](int index,const Course& c){
        const int corner=index/(steps+1),step=index%(steps+1);
        const auto u=Builder::circle(corner*steps+step,4*steps);
        return V((corner==0 || corner==3?w-radius:radius-w)+u.x*(radius-c.inset),c.y,
                 (corner<2?d-radius:radius-d)+u.y*(radius-c.inset));
    };
    for(int k=0;k<total;++k){
        const int j=(k+1)%total;
        auto p=point(k,profile[0]),q=point(j,profile[0]);
        if(closed)b.tri({0,p.y,0},p,q,profile[0].color,profile[0].material);
        for(std::size_t n=1;n<N;++n){
            const auto& c=profile[n];
            const auto a=point(k,c),z=point(j,c);
            b.quad(p,a,z,q,c.color,c.material);
            p=a;q=z;
        }
        if(closed)b.tri({0,p.y,0},q,p,profile[N-1].color,profile[N-1].material);
    }
}

inline void Apron(Builder& b,float w,float d,V cloth,V trim){
    constexpr float radius=.263f;
    if(!b.detail){
        const Course simple[]={{.056f,.728f,wood,Wood},{.036f,.877f,wood,Wood},
            {0,.894f,trim,Metal},{0,.952f,hide,Leather},{.10f,.952f,hide,Leather},
            {.106f,felt,trim,Metal},{.11f,felt,cloth,Fabric}};
        Moulding(b,w,d,radius,simple,true);
        return;
    }
    const Course profile[]={
        {.080f,.715f,ink,Wood},{.052f,.726f,wood,Wood},{.045f,.739f,trim,Metal},
        {.045f,.748f,trim,Metal},{.049f,.752f,ink,Wood},{.049f,.843f,wood,Wood},
        {.045f,.847f,trim,Metal},{.045f,.855f,trim,Metal},{.046f,.870f,ink,Leather},
        {.018f,.881f,wood,Wood},{.012f,.890f,trim,Metal},{.012f,.896f,trim,Metal},
        {.006f,.903f,ink,Leather},{0,.913f,hide,Leather},{0,.942f,hide,Leather},
        {.004f,.955f,hide,Leather},{.016f,.964f,hide,Leather},{.032f,.968f,hide,Leather},
        {.077f,.968f,hide,Leather},{.093f,.963f,hide,Leather},{.103f,.954f,hide,Leather},
        {.108f,.942f,hide,Leather},{.108f,.937f,trim,Metal},{.114f,felt,trim,Metal},
        {.120f,felt,cloth,Fabric}
    };
    Moulding(b,w,d,radius,profile,true);
    for(float offset:{.133f,.144f}){
        const Course border[]={{offset,felt+.0008f,print,Matte},{offset+.0026f,felt+.0008f,print,Matte}};
        Moulding(b,w,d,radius,border,false);
    }
    const Course piping[]={{.027f,.9688f,trim,Metal},{.030f,.9688f,trim,Metal}};
    Moulding(b,w,d,radius,piping,false);

    for(int side=0;side<4;++side){
        const auto dir=Builder::circle(side,4);
        const V outward(dir.y,0,dir.x),right=glm::cross(up,outward);
        const float span=side%2?d:w,depth=side%2?w:d;
        const int bays=side%2?2:4;
        const float step=2*(span-radius)/bays;
        for(int k=0;k<bays;++k){
            const V center=outward*(depth-.048f)+up*.798f+right*((k+.5f-.5f*bays)*step);
            for(int j=0;j<3;++j){
                const auto x=right*(.043f-j*.012f),y=up*(.036f-j*.010f),p=center+.0008f*j*outward;
                b.quad(p-x,p-y,p+x,p+y,j==0?trim:j==1?ink:teal,j==2?Polished:Metal);
            }
            for(int row=-1;row<=1;++row)for(float sign:{-1.f,1.f}){
                const auto x=sign*right;
                const auto l=center+row*.012f*up+x*.054f,r=l+x*(.5f*step-.060f-.021f*std::abs(row));
                const V y=sign*.002f*up;
                b.quad(l-y,r-y,r+y,l+y,trim,Metal);
            }
        }
        const int stitches=int((span-radius)/.034f);
        for(int j=-stitches;j<=stitches;++j){
            const auto p=outward*(depth-.085f)+up*.9678f+right*(.034f*j);
            const auto x=right*.001f,y=-outward*.0042f;
            b.quad(p-x-y,p+x-y,p+x+y,p-x+y,V(.60f,.306f,.12f),Fabric);
        }
    }
}

inline void Pedestals(Builder& b,V trim){
    const int sides=b.detail?24:8;
    for(float sign:{-1.f,1.f}){
        const V axis(sign*.56f,0,0);
        auto turn=[&](float bottom,float top,float r,float end,V color,int finish){
            b.cone(axis+bottom*up,axis+top*up,r,end,color,finish,sides);
        };
        turn(0,.052f,.286f,.272f,ink,Polished);
        turn(.052f,.068f,.272f,.262f,trim,Metal);
        turn(.068f,.136f,.262f,.145f,wood,Wood);
        turn(.136f,.635f,.145f,.122f,wood,Wood);
        turn(.635f,.728f,.143f,.265f,ink,Wood);
        if(!b.detail)continue;
        turn(.139f,.157f,.155f,.155f,trim,Metal);
        turn(.613f,.634f,.137f,.148f,trim,Metal);
        turn(.676f,.690f,.204f,.220f,trim,Metal);
        for(int n=0;n<16;++n){
            const auto dir=Builder::circle(n,16);
            const V ray(dir.x,0,dir.y);
            b.beam(axis+.145f*ray+.157f*up,axis+.124f*ray+.613f*up,.004f,.004f,
                   n%4==0?trim:ink,n%4==0?Metal:Wood);
        }
        for(float z:{-1.f,1.f}){
            const auto p=axis+.188f*up;
            b.tube(p+V(0,0,z*.130f),p+V(0,0,z*.466f),.016f,trim,Metal,10);
        }
    }
    if(!b.detail)return;
    // A continuous brass foot bar with curved returns.
    for(float s:{-1.f,1.f}){
        b.tube({-.70f,.188f,s*.466f},{.70f,.188f,s*.466f},.020f,trim,Metal,12);
        b.tube({s*.852f,.188f,-.314f},{s*.852f,.188f,.314f},.020f,trim,Metal,12);
    }
    for(int i=0;i<24;++i){
        const V hub((i<6 || i>=18)?.70f:-.70f,.188f,i<12?.314f:-.314f);
        auto end=[&](int k){
            const V v=Builder::circle(k,24);
            return hub+.152f*V(v.x,0,v.y);
        };
        b.tube(end(i),end(i+1),.020f,trim,Metal,10);
    }
}

// Flat foil and ceramic inserts are single-sided and share a consistent
// front face with the lettering. r and d are the two radii in the felt plane.
inline void Oval(Builder& b,V p,float r,float d,float line,V color,int material=Matte,int steps=32){
    for(int j=0;j<steps;++j){
        const V u=Builder::circle(j,steps),v=Builder::circle(j+1,steps);
        const V a=p+r*u.x*across+d*u.y*away,c=p+r*v.x*across+d*v.y*away;
        if(line<=0)b.tri(p,a,c,color,material);
        else b.quad(a,c,c-line*(v.x*across+v.y*away),a-line*(u.x*across+u.y*away),color,material);
    }
}

inline void Sun(Builder& b,V p,float r,V tint){
    for(int j=0;j<24;++j){
        const V d=Builder::circle(j,24);
        const V ray=d.x*across+d.y*away,edge=.060f*r*glm::cross(up,ray);
        b.tri(p+.49f*r*ray-edge,p+(j%2?.79f:1.f)*r*ray,p+.49f*r*ray+edge,tint,Matte);
    }
    Oval(b,p,.436f*r,.436f*r,.060f*r,tint);
    Oval(b,p,.30f*r,.30f*r,0,tint);
}

inline void Chips(Builder& b,V p,int count,V color){
    constexpr float r=.027f,thickness=.0072f;
    const V top=p+up*(count*thickness);
    if(!b.detail){
        b.tube(p,top,r,color,Matte,8);
        return;
    }
    // Edge spots run through the clay. Thin dark bands separate the wafers
    // without spending triangles on buried caps inside the stack.
    constexpr int steps=20;
    for(int k=0;k<steps;++k){
        const V d=Builder::circle(k,steps),e=Builder::circle(k+1,steps);
        const V a=r*V(d.x,0,d.y),c=r*V(e.x,0,e.y);
        b.quad(p+a,top+a,top+c,p+c,k%4==0?ivory:color,Matte);
        b.tri(top,top+c,top+a,color,Matte);
        if(k%4==0)b.quad(top+a+.0002f*up,top+.72f*a+.0002f*up,
                         top+.72f*c+.0002f*up,top+c+.0002f*up,ivory,Matte);
        for(int j=1;j<count;++j){
            const V q=p+thickness*j*up,v=up*.00075f;
            b.quad(q+1.012f*a,q+1.012f*a+v,q+1.012f*c+v,q+1.012f*c,ink,Matte);
        }
    }
    Oval(b,top+.0003f*up,.017f,.017f,.0016f,ivory,Matte,20);
    Oval(b,top+.0004f*up,.010f,.010f,0,gold,Metal,16);
    Oval(b,top+.0006f*up,.006f,.006f,0,color,Matte,12);
}

inline void DealerKit(Builder& b,V trim,bool poker){
    const V blue(.027f,.136f,.632f),red(.707f,.021f,.050f),violet(.357f,.060f,.484f);
    const V colors[]={blue,red,jade,violet,gold};
    const V rack(.119f,felt,-.384f);
    b.box(rack+.008f*up,{.307f,.008f,.078f},wood,Wood,.005f);
    b.box(rack+.016f*up,{.296f,.002f,.067f},ink,Leather);
    for(float side:{-1.f,1.f}){
        b.box(rack+V(0,.021f,.071f*side),{.305f,.012f,.005f},trim,Metal);
        b.box(rack+V(.301f*side,.021f,0),{.006f,.015f,.067f},wood,Wood);
    }
    for(int k=0;k<10;++k){
        const V p=rack+V((k-4.5f)*.058f,.018f,0);
        Chips(b,p+.030f*away,6+k%3,colors[k/2]);
        if(b.detail)Chips(b,p-.030f*away,3+k%3,colors[k/2]);
    }

    const V deck(-.307f,felt,-.373f),shoe(.665f,felt,-.345f);
    b.box(deck+.008f*up,{.071f,.008f,.089f},wood,Wood,.005f);
    b.box(deck+.017f*up,{.069f,.002f,.087f},trim,Metal);
    b.box(deck+.040f*up,{.054f,.021f,.076f},ivory,Matte);
    b.box(shoe+.010f*up,{.09f,.010f,.114f},wood,Wood,.006f);
    b.box(shoe+.022f*up,{.086f,.002f,.110f},trim,Metal);
    b.box(shoe+.026f*up,{.080f,.002f,.104f},ink,Matte);
    if(!b.detail)return;
    for(int k=1;k<7;++k)b.box(deck+(.019f+.006f*k)*up,{.0543f,.0004f,.0763f},V(.58f,.41f,.24f),Matte);
    Card(b,deck+.061f*up,.108f,0,'*',' ');
    Card(b,shoe+V(0,.028f,.061f),.108f,0,'*',' ');

    // A sloping shoe over a card protruding through the delivery opening.
    for(float side:{-1.f,1.f}){
        const auto x=side*.069f*across;
        b.box(shoe+x+V(0,.058f,-.023f),{.011f,.031f,.079f},wood,Wood,.005f);
        b.box(shoe+x+V(0,.090f,-.023f),{.011f,.002f,.078f},trim,Metal);
    }
    const glm::mat3 slope(across,V(0,.970143f,.242536f),V(0,-.242536f,.970143f));
    const V pos=shoe+V(0,.065f,-.019f);
    b.box(pos,{.061f,.012f,.078f},ink,Polished,.005f,slope);
    b.box(pos+.013f*slope[1],{.058f,.0015f,.074f},trim,Metal,0,slope);
    b.box(pos+.015f*slope[1],{.053f,.0010f,.069f},V(.015f,.062f,.103f),Leather,0,slope);
    Lettering(b,poker?"A":"21",pos+.0166f*slope[1],across,-slope[2],.039f,print,Matte);
}

inline void Plaque(Builder& b,bool poker,V trim){
    const glm::mat3 frame(across,V(0,.953939f,.30f),V(0,-.30f,.953939f));
    const V p(-.595f,felt+.052f,-.101f),normal=frame[1],rise=-frame[2];
    b.box(p+V(0,-.041f,0),{.198f,.011f,.097f},wood,Wood,.006f);
    for(float s:{-1.f,1.f})b.beam(p+V(s*.165f,-.031f,-.060f),p+s*.165f*across+.060f*rise,.012f,.016f,trim);
    b.box(p,{.242f,.010f,.119f},wood,Wood,.008f,frame);
    b.box(p+.011f*normal,{.233f,.002f,.110f},trim,Metal,.001f,frame);
    b.box(p+.013f*normal,{.229f,.001f,.106f},ink,Polished,0,frame);
    if(!b.detail)return;
    const V face=p+.0148f*normal;
    auto label=[&](const char* text,float y,float height,V tint){
        Lettering(b,text,face+y*rise,across,rise,height,tint,Matte);
    };
    label(poker?"FIVE CARD DRAW":"HOUSE RULES",.066f,.023f,print);
    label(poker?"ONE DRAW":"BLACKJACK 3:2",0,.029f,ivory);
    label(poker?"REPLACE UP TO 3":"DEALER STANDS ON 17",-.065f,.017f,print);
    for(float s:{-1.f,1.f}){
        const V q=face+s*.034f*rise;
        b.quad(q-.20f*across-.001f*rise,q+.20f*across-.001f*rise,
               q+.20f*across+.001f*rise,q-.20f*across+.001f*rise,trim,Metal);
    }
}

inline void Layout(Builder& b,bool poker){
    constexpr float y=felt+.001f,x=.097f;
    auto title=[&](const char* name,float z,float height){
        Lettering(b,name,{x,y,z},across,away,height,print,Matte);
    };
    title(poker?"P O K E R":"BLACKJACK",0,.049f);
    if(!b.detail)return;
    for(float sign:{-1.f,1.f}){
        const V c(x,y,.039f*sign);
        b.quad(c-.345f*across,c+.345f*across,c+.333f*across+.0026f*away,c-.333f*across+.0026f*away,print,Matte);
        const V p(x+.362f*sign,y,0);
        Sun(b,p,.030f,print);
        for(int k=-1;k<=1;++k){
            const auto q=V(x+sign*.262f,y,.009f*k);
            const V r=across*(.046f-.009f*std::abs(k)),v=.0014f*away;
            b.quad(q-r-v,q+r-v,q+r+v,q-r+v,print,Matte);
        }
        const V score(.667f,y,sign*.118f);
        Oval(b,score,.115f,.076f,.003f,print);
        Oval(b,score,.106f,.068f,.0013f,print);
        const char* top=sign<0?(poker?"POT":"DEALER"):(poker?"SEATS":"PLAYER");
        Lettering(b,top,score+.024f*away,across,away,.017f,print,Matte);
    }

    // Two sweeps of foil around the player position.
    for(float depth:{.271f,.347f}){
        auto arc=[&](int k){
            const float t=k/16.f-1.f;
            return V(x+t*.557f,y,depth-.036f*t*t);
        };
        for(int k=0;k<32;++k){
            const auto a=arc(k),z=arc(k+1);
            b.quad(a,z,z+.003f*away,a+.003f*away,print,Matte);
        }
    }
    title(poker?"FIVE CARD DRAW":"BLACKJACK PAYS 3:2",.305f,.025f);
    const V spot(x,y,.410f);
    Oval(b,spot,.122f,.049f,.003f,print);
    Oval(b,spot,.114f,.042f,.0015f,print);
    Sun(b,spot,.036f,print);
    for(float sign:{-1.f,1.f})for(int row=-1;row<=1;++row){
        const auto p=spot+sign*.212f*across+row*.009f*away;
        const auto u=(.072f-.008f*std::abs(row))*across,v=.001f*away;
        b.quad(p-u-v,p+u-v,p+u+v,p-u+v,print,Matte);
    }
}

inline void Table(Builder& b,int i,bool night){
    const auto& station=GrandDeck::stations[i];
    const bool poker=i==1;
    const V trim=night?V(.92f,.435f,.195f):gold;
    Pedestals(b,trim);
    Apron(b,station.hx,station.hz,poker?wine:jade,trim);
    DealerKit(b,trim,poker);
    Layout(b,poker);
    Plaque(b,poker,trim);
    if(!b.detail)return;
    for(float side:{-1.f,1.f}){
        const V well(.569f*side,.969f,.575f);
        b.cone(well-.003f*up,well+.004f*up,.048f,.044f,trim,Metal,32);
        Oval(b,well+.0044f*up,.039f,.039f,0,ink,Polished);
        Oval(b,well+.0048f*up,.036f,.036f,.002f,V(.26f,.112f,.034f));
    }
}
}
}
