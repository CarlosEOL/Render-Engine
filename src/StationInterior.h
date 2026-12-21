#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include <string_view>

// One 30 degree bay, seen from the centre of the concourse. +Z faces
// the visitor, so distances to a shop or a lift are measured along -Z.
namespace StationInterior {
using V=glm::vec3;
using Fleet::Builder;
using Fleet::Metal;
using Fleet::Polished;
using Fleet::Light;
using ExplorerMesh::Cabin;
inline constexpr V enamel(.82f,.86f,.87f),ink(.018f,.034f,.062f),alloy(.32f,.42f,.5f),
    brass(.88f,.54f,.185f),white(.81f,.9f,.98f),amber(1.f,.56f,.18f),
    cyan(.085f,.78f,1.15f),mint(.12f,.95f,.64f),rose(1.08f,.26f,.38f),
    up(0,1,0),right(1,0,0),front(0,0,1);

// Each pair is an x,y grid point on a six by eight cap. Separate paths
// let a single stroke font serve both the cases and the berth pylons.
inline std::string_view Strokes(char c){
    switch(c){
    case 'A':return "083068 1555"; case 'B':return "08005061635404 5465675808";
    case 'C':return "601001071868"; case 'D':return "08004062664808";
    case 'E':return "60000868 0454"; case 'F':return "600008 0454";
    case 'G':return "601001071858676434";case 'H':return "0008 0464 6068";
    case 'I':return "0060 3038 0868";case 'J':return "10606758180706";
    case 'K':return "0008 6005 2468";case 'L':return "000868";
    case 'M':return "0800346068";case 'N':return "08006860";
    case 'O':case '0':return "105061675818070110";
    case 'P':return "08005061635404";case 'Q':return "105061675818070110 4568";
    case 'R':return "08005061635404 3468";case 'S':return "60100103145465675808"; case '5':return "6000045465675808";
    case 'T':return "0060 3038";case 'U':return "000718586760";
    case 'V':return "003860";case 'W':return "0008346860";
    case 'X':return "0068 0860";case 'Y':return "003460 3438";case 'Z':return "00600868";
    case '1':return "023038 0868";case '2':return "005061635414050868";
    case '3':return "005061635465675808 2454";case '4':return "000565 5058";
    case '6':return "60100107185867655404";case '7':return "006028";
    case '8':return "105061675818070110 0464";case '9':return "6454140301105061675808";
    default:return {};
    }
}
inline constexpr int guide=30,occupied=31,vacant=32;

inline void Label(Builder& b,V centre,std::string_view text,float height,V tint,
                  V across=right,V above=up,int mat=Light){
    const V origin=centre-across*(.444f*height*float(text.size()-1));
    const V normal=glm::cross(across,above);
    for(unsigned k=0;k<text.size();++k){
        const V at=origin+across*(.888f*height*k);
        const auto strokes=Strokes(text[k]);
        for(size_t begin=0;begin<strokes.size();){
            const auto end=std::min(strokes.find(' ',begin),strokes.size());
            const auto point=[&](size_t j){
                return at+height*(across*(.106f*(strokes[j]-'3'))+above*(.125f*('4'-strokes[j+1])));
            };
            const bool closed=strokes.substr(begin,2)==strokes.substr(end-2,2);
            // Adjacent strokes meet on the angle bisector. Square-ended
            // segments used to leave spurs around curved letters and zeros.
            V previous{},prevHalf{};
            for(size_t j=begin;j<end;j+=2){
                V q=point(j);
                const bool first=j==begin,last=j==end-2;
                const V in=first&&!closed?V(0):glm::normalize(q-point(first?end-4:j-2));
                const V out=last&&!closed?V(0):glm::normalize(point(last?begin+2:j+2)-q);
                const float w=.052f*height;
                if(!closed && (first || last))q+=w*(in-out);
                const V half=glm::cross(normal,in+out)*(w/std::max(.42f,1.f+glm::dot(in,out)));
                if(!first)b.quad(previous-prevHalf,q-half,q+half,previous+prevHalf,tint,mat);
                previous=q;prevHalf=half;
            }
            begin=end+1;
        }
    }
}

inline void Inlay(Builder& b,V centre,V x,V y,V tint,int mat=Light){
    b.quad(centre-x-y,centre+x-y,centre+x+y,centre-x+y,tint,mat);
}

inline void PressureCar(Builder& b){
    b.box({0,-.064f,3.45f},{1,.069f,1.88f},alloy,Metal);
    b.box({0,2.415f,3.45f},{1,.06f,1.88f},ink,Cabin);
    for(float s:{-1.f,1.f}){
        b.box({s*.988f,1.18f,3.45f},{.063f,1.2f,1.88f},ink,Cabin);
        for(int i=0;i<4;++i){
            const float z=2.07f+.92f*i;
            b.box({s*.93f,1.17f,z},{.041f,.91f,.445f},alloy,Metal,.028f);
            b.box({s*.886f,1.49f,z},{.009f,.26f,.433f},ink,Cabin);
            b.box({s*.88f,1.244f,z},{.009f,.012f,.428f},cyan,Light);
            b.box({s*.65f,2.35f,z},{.06f,.014f,.421f},white,Light);
        }
        b.box({s*.90f,.99f,3.45f},{.029f,.033f,1.62f},brass,Polished,.02f);
        for(float z:{1.9f,3.45f,5.f})b.box({s*.91f,.99f,z},{.037f,.03f,.036f},brass,Metal);
        b.box({s*.72f,.009f,3.45f},{.017f,.004f,1.81f},mint,Light);
        Label(b,{s*.87f,1.51f,3.45f},"PORT TRANSIT",.146f,white,s*front);
    }
}
inline void PressureDoor(Builder& b){
    b.box({0,1.18f,0},{.472f,1.18f,.044f},ink,Metal);
    b.box({0,1.16f,0},{.424f,1.08f,.049f},alloy,Cabin,.034f);
    b.box({0,1.55f,0},{.415f,.134f,.053f},ink,Metal);
    for(float s:{-1.f,1.f}){
        Label(b,{0,1.576f,s*.056f},"AIRLOCK",.078f,white,s*right);
        for(int j=-5;j<=5;++j)
            b.box({.07f*j,1.475f,s*.057f},{.026f,.011f,.004f},j%3?amber:brass,Light);
        for(int j=0;j<5;++j)
            b.box({0,.42f+.064f*j,s*.052f},{.235f,.017f,.005f},ink,Metal);
    }
}
inline void Terminal(Builder& b,unsigned i,V tone){
    const char number[]={char('0'+(i+1)/10),char('0'+(i+1)%10),0};
    constexpr V petrol(.026f,.087f,.106f),ceramic(.495f,.57f,.61f),champagne(.82f,.585f,.32f);
    // The approaching pressure car opens a passage through the middle
    // panels. Number, lane and status lights follow the live port mask.
    b.box({0,3.38f,-39.42f},{4.98f,3.38f,.50f},ink,Metal,.27f);
    b.box({0,5.23f,-38.83f},{4.61f,.99f,.21f},petrol,Cabin,.18f);
    Inlay(b,{0,4.445f,-38.608f},right*4.16f,up*.018f,champagne,Polished);
    Inlay(b,{0,6.014f,-38.608f},right*4.16f,up*.028f,tone*.48f,guide);
    Label(b,{-1.49f,5.23f,-38.60f},"PORT",.82f,white);
    Label(b,{1.89f,5.23f,-38.60f},number,1.18f,tone,right,up,guide);
    b.box({0,4.045f,-38.66f},{2.83f,.15f,.21f},champagne,Metal,.072f);
    Inlay(b,{0,4.05f,-38.436f},right*1.67f,up*.039f,white*.75f);
    for(float s:{-1.f,1.f}){
        b.box({s*1.116f,1.946f,-38.82f},{1.10f,1.94f,.139f},alloy,Metal,.055f);
        // Recessed glazed band with a solid gasket and panel reveals.
        for(int row=0;row<2;++row){
            const float h=row?.592f:.862f,y=row?3.19f:.97f;
            b.box({s*1.1f,y,-38.663f},{.986f,h,.045f},ceramic,Cabin,.042f);
            Inlay(b,{s*1.1f,y-h+.117f,-38.61f},right*.868f,up*.014f,alloy,Metal);
        }
        b.box({s*1.11f,2.215f,-38.66f},{.99f,.282f,.054f},ink,Metal,.042f);
        Inlay(b,{s*1.11f,2.215f,-38.595f},right*.93f,up*.212f,petrol,Fleet::Glass);
        Inlay(b,{s*1.11f,2.08f,-38.584f},right*.82f,up*.014f,tone*.56f,guide);
        b.box({s*2.59f,1.98f,-38.72f},{.34f,1.98f,.405f},ink,Metal,.135f);
        b.box({s*2.59f,1.98f,-38.35f},{.208f,1.89f,.082f},enamel,Cabin,.078f);
        Inlay(b,{s*2.59f,2.07f,-38.26f},right*.053f,up*1.41f,tone*.75f,guide);
        for(int j=0;j<3;++j)
            Inlay(b,{s*2.59f,.32f+.109f*j,-38.256f},right*.116f,up*.022f,petrol,Metal);
        // Occupancy is legible even without the sector colour. The two
        // legends occupy separate rows on the same gate status panel.
        const V board(s*3.815f,1.74f,-38.91f);
        b.box(board,{.72f,.83f,.06f},petrol,Cabin,.047f);
        Inlay(b,board+front*.068f,right*.63f,up*.72f,ink,Metal);
        Label(b,board+V(0,.42f,.078f),number,.366f,white);
        Inlay(b,board+V(0,.111f,.078f),right*.522f,up*.012f,champagne,Metal);
        Label(b,board+V(0,-.13f,.078f),"DOCKED",.176f,mint,right,up,occupied);
        Label(b,board+V(0,-.46f,.078f),"VACANT",.176f,white,right,up,vacant);
        // Fins wrap the pressure cylinder, with an inset louvred vent and
        // a champagne-coloured sill between each adjacent pair of doors.
        for(int j=0;j<4;++j){
            const V p(s*(5.52f+1.21f*j),3.25f,-38.88f+.18f*j);
            b.box(p,{.164f,3.25f,.35f},j==0?champagne:alloy,Metal);
            Inlay(b,p+front*.36f,right*.031f,up*(1.45f+.41f*j),tone*.45f);
        }
        const V p(s*7.36f,2.88f,-38.48f);
        for(int k=0;k<9;++k)
            Inlay(b,p+up*(.445f*k-1.78f),right*1.49f,up*.065f,petrol,Cabin);
        b.box({s*7.36f,.28f,-38.65f},{2.23f,.21f,.39f},champagne,Metal);
    }
    // Flush lift inlays. Keep marks on their own planes to avoid fighting
    // the polished floor and the pad ring at grazing camera angles.
    constexpr V pad(0,.004f,-33);
    V previous=right;
    for(int j=1;j<=48;++j){
        const V d=Builder::circle(j,48),next(d.x,0,-d.y);
        b.tri(pad,pad+previous*2.41f,pad+next*2.41f,petrol,Cabin);
        const auto band=[&](float lo,float hi,V colour,int finish){
            b.quad(pad+previous*lo,pad+previous*hi,pad+next*hi,pad+next*lo,colour,finish);
        };
        band(2.41f,2.56f,champagne,Polished);
        band(2.56f,2.669f,j%4?tone:ink,j%4?guide:Metal);
        band(2.669f,2.87f,ink,Metal);
        previous=next;
    }
    Label(b,pad+up*.007f,number,1.7f,tone,right,-front,guide);
    Label(b,{0,.005f,-5.83f},number,.74f,tone,right,-front,guide);
    // Each pair of guide strips bypasses the counter and ends just
    // short of the lift. The port directory highlights one pair in gold.
    for(float s:{-1.f,1.f}){
        // Continue the pad markings across the sill to the car's floor
        // lights. The open passage has room for one suit at a time.
        Inlay(b,{s*.72f,.008f,-37.16f},right*.019f,-front*1.245f,mint,occupied);
        for(int j=0;j<3;++j){
            const V mark(0,.008f,-36.15f-j*.72f),wing(s*.35f,0,.17f);
            Inlay(b,mark+wing*.5f,wing*(s*.5f),-front*.043f,tone,occupied);
        }
        Inlay(b,{s*1.902f,.004f,-19.22f},right*.117f,-front*11.18f,ink,Metal);
        Inlay(b,{s*1.902f,.008f,-19.22f},right*.029f,-front*11.14f,tone*.34f,guide);
        for(int j=0;j<3;++j){
            V p(0,.007f,-26.8f-.83f*j),d(s*.74f,0,.33f);
            Inlay(b,p+d*.5f,d*(.5f*s),-front*.076f,tone*.48f,guide);
        }
        // Paired overhead trusses rise from the door shoulders into the
        // acoustic vault. Linear lamps sit inside the dark aluminium rail.
        const V root(s*3.23f,7.53f,-13.72f),tip(s*7.66f,7.12f,-36.9f);
        b.beam(root,tip,.192f,.251f,petrol,Metal);
        b.beam(root-up*.25f,tip-up*.25f,.069f,.026f,tone*.66f,guide);
        b.beam(tip,{s*7.69f,6.47f,-38.85f},.212f,.25f,champagne,Metal);
        for(float t:{.038f,.42f,.77f}){
            const V p=glm::mix(root,tip,t);
            // Terminate the innermost support under the promenade slab.
            const float h=t<.1f?.13f:.54f;
            b.box(p+up*(h+.07f),{.21f,h,.116f},champagne,Metal);
        }
    }
}

// All the shop fittings are in the same working display case. A common
// plinth height keeps the merchandise above the illuminated touch counter.
inline void Exhibit(Builder& b,unsigned i,V tone){
    const V center(0,1.073f,-12.f);
    const auto slab=[&](float x,float y,float z,float w,float h,float d,V tint,int mat=Cabin){
        b.box(center+V(x,y,z),{w,h,d},tint,mat);
    };
    const auto column=[&](V p,float h,float r,V tint,int mat=Metal){
        b.tube(center+p,center+p+up*h,r,tint,mat,10);
    };
    switch(i){
    case 0:{ // Bank the model so visitors can see the wing planform.
        column(V(0),.074f,.29f,ink);
        column(up*.074f,.017f,.258f,tone,Light);
        column(up*.091f,.47f,.038f,brass,Polished);
        const V axis=glm::normalize(V(.87f,.16f,.48f));
        const V span=glm::normalize(glm::cross(V(.26f,.86f,.46f),axis));
        const V top=glm::cross(axis,span);
        const V hub=center+up*.635f,nose=hub+.71f*axis,tail=hub-.47f*axis;
        b.cone(tail,nose,.167f,.04f,enamel,Cabin,12);
        b.cone(tail,tail-.075f*axis,.131f,.149f,ink,Metal,12);
        b.tube(tail-.076f*axis,tail-.08f*axis,.102f,tone,Light,12);
        b.oval(hub+.15f*axis+.083f*top,{.10f,.08f,.186f},ink,Fleet::Glass,Builder::axes(axis));
        for(float s:{-1.f,1.f}){
            const V wing=hub+.51f*s*span-.108f*axis;
            const V inner=tail+.14f*axis,tip=wing-.094f*axis,edge=wing+.12f*axis,root=hub+.35f*axis;
            auto plate=[&](V a,V c,V d,V e){if(s>0)b.quad(a,c,d,e,enamel,Cabin);else b.quad(e,d,c,a,enamel,Cabin);};
            const V thickness=top*.032f;
            plate(root,edge,tip,inner);
            plate(inner-thickness,tip-thickness,edge-thickness,root-thickness);
            plate(inner,tip,tip-thickness,inner-thickness);
            plate(edge,root,root-thickness,edge-thickness);
            b.beam(wing-.09f*axis,wing-.25f*axis+.20f*top,.018f,.055f,brass,Metal);
            b.tube(wing-axis*.24f,wing+axis*.237f,.084f,ink,Metal,10);
            b.tube(wing+axis*.237f,wing+axis*.26f,.078f,tone,Light,10);
            b.tube(wing-axis*.242f,wing-axis*.16f,.092f,brass,Polished,10);
        }
        break;
    }
    case 1:case 2:{ // Meal trays or bottle shelves.
        for(float s:{-1.f,1.f})
            slab(.79f*s,.28f,-.306f,.032f,.28f,.061f,alloy,Metal);
        for(int j=0;j<2;++j){
            float y=.046f+.522f*j;
            slab(0,y-.023f,0,.804f,.023f,.38f,brass,Fleet::Wood);
            Inlay(b,center+V(0,y-.024f,.383f),right*.72f,up*.008f,white*.62f);
            for(int n=-1;n<=1;++n){
                V p(.474f*n,y,.06f);
                V tint=(n+j)%2?tone:amber;
                if(i==1){
                    slab(p.x,y+.013f,p.z,.216f,.013f,.18f,ink);
                    const V soup=(n+j)%2?V(.768f,.136f,.032f):V(.876f,.393f,.064f);
                    // Recess the broth under the bowl's lip. The profile
                    // rolls back on itself to show the glazed inner wall.
                    const int sides=b.detail?20:10;
                    b.sweep<6>(sides,6,false,[&](auto& row,V q){
                        const V r(q.x,0,-q.y);
                        auto rim=[&](int k,float h,float radius,V normal,V color,int finish){
                            row[k]={center+p+h*up+radius*r,glm::normalize(normal),color,0,float(finish)};
                        };
                        rim(0,.026f,.091f,r-up,enamel,Cabin);
                        rim(1,.054f,.126f,r-.65f*up,enamel,Cabin);
                        rim(2,.144f,.167f,r-.2f*up,enamel,Cabin);
                        rim(3,.157f,.17f,r,brass,Polished);
                        rim(4,.162f,.165f,up,brass,Polished);
                        rim(5,.157f,.159f,-r,brass,Polished);
                        rim(6,.137f,.155f,-r,enamel,Cabin);
                    });
                    b.tube(center+p+up*.135f,center+p+up*.143f,.157f,soup,Fleet::Paint,sides);
                    if(!b.detail)continue;
                    // A spiral of cream, toasted croutons and folded basil.
                    const V surface=center+p+.143f*up;
                    auto cream=[&](int k,float w){
                        const V a=Builder::circle(k+3*n+j,23);
                        return surface+V(a.x,0,a.y)*(.012f+.0029f*k+w)+.0006f*up;
                    };
                    for(int k=0;k<33;++k)
                        b.quad(cream(k,0),cream(k+1,0),cream(k+1,.006f),cream(k,.006f),V(.975f,.859f,.597f),Fleet::Matte);
                    for(int k=0;k<3;++k){
                        const V a=Builder::circle(5*k+n+2*j,14),r(a.x,0,a.y),t(-a.y,0,a.x);
                        b.box(surface+.088f*r+.004f*up,{.019f,.013f,.016f},V(.76f,.402f,.114f),
                              Fleet::Matte,.005f,glm::mat3(r,up,t));
                        const V tip=surface+.064f*r+.005f*up,mid=surface+.033f*r+.012f*up;
                        b.tri(surface,mid+.014f*t,tip,V(.211f,.426f,.048f),Fleet::Matte);
                        b.tri(surface,tip,mid-.014f*t,V(.138f,.327f,.031f),Fleet::Matte);
                    }
                }else{
                    column(p,.282f,.111f,tint,Fleet::Paint);
                    b.cone(center+p+up*.282f,center+p+up*.35f,.111f,.051f,tint,Fleet::Paint,10);
                    column(p+up*.35f,.051f,.059f,brass,Polished);
                    column(p+up*.071f,.148f,.113f,ink,Cabin);
                    Inlay(b,center+p+V(0,.145f,.117f),right*.045f,up*.012f,tint);
                    Inlay(b,center+p+V(0,.145f,.118f),right*.012f,up*.045f,tint);
                }
            }
        }
        break;
    }
    case 3: // Gold and gemstone window.
        for(int j=-1;j<=1;++j){
            const float h=j?.214f:.48f;
            V p(j*.49f,0,0);
            column(p,h,.182f,ink,Fleet::Leather);
            column(p+up*h,.026f,.195f,brass,Polished);
            const V tip=center+p+up*(h+.028f),rim=tip+up*.196f;
            const V gem=j==1?rose:j?mint:cyan;
            b.cone(tip,rim,.015f,.17f,gem,Polished,7);
            b.cone(rim,rim+up*.102f,.17f,.097f,gem,Light,7);
        }
        break;
    case 4:{ // Fabric rolls.
        constexpr V dye[]={white,V(.96f,.183f,.049f),V(.029f,.52f,.49f)};
        for(int j=0;j<3;++j){
            const V p((j-1)*.484f,0,0);
            float h=j==1?1.016f:.82f;
            column(p,h,.185f,dye[j],Fleet::Fabric);
            for(float y:{.097f,h-.14f})column(p+up*y,.041f,.193f,brass,Polished);
            column(p+up*h,.031f,.069f,ink);
        }
        break;
    }
    case 5: // Glazed helmets on individual collar stands.
        for(float s:{-1.f,1.f}){
            V p(.422f*s,0,0);
            column(p,.32f,.14f,alloy);
            column(p+up*.292f,.063f,.225f,brass);
            b.box(center+p+up*.59f,{.279f,.279f,.28f},s>0?enamel:alloy,Cabin,.141f);
            b.box(center+p+V(0,.61f,.176f),{.246f,.152f,.141f},ink,Fleet::Glass,.085f);
            for(float edge:{-1.f,1.f}){
                const V lug=center+p+V(.264f*edge,.596f,0);
                b.tube(lug,lug+right*(edge*.047f),.122f,brass,Polished,12);
                b.box(center+p+V(.094f*edge,.848f,.204f),{.066f,.039f,.049f},ink,Cabin,.014f);
                Inlay(b,center+p+V(.094f*edge,.848f,.255f),right*.043f,up*.014f,s>0?white:tone);
            }
        }
        break;
    case 6: // Chest and pauldrons.
        column(V(0),.41f,.104f,alloy);
        b.cone(center+up*.165f,center+up*.816f,.215f,.367f,alloy,Cabin,9);
        for(float s:{-1.f,1.f}){
            b.beam(center+V(.29f*s,.81f,0),center+V(.553f*s,.679f,0),.148f,.13f,enamel,Cabin,.053f);
            b.beam(center+V(.208f*s,.656f,.285f),center+V(0,.54f,.285f),.043f,.043f,tone,Light);
        }
        column(up*.816f,.063f,.19f,brass);
        break;
    case 8: // Four individually numbered sliding locker drawers.
        for(int j=0;j<4;++j){
            const float x=j%2?.39f:-.39f,y=j<2?.276f:.818f;
            slab(x,y,0,.37f,.253f,.425f,alloy);
            slab(x,y+.081f,.452f,.126f,.021f,.029f,ink,Metal);
            const char n[]={char('1'+j),0};
            Label(b,center+V(x,y-.085f,.435f),n,.093f,tone);
        }
        break;
    case 9: // Service station, paired pressure tanks with illuminated gauges.
        for(float s:{-1.f,1.f}){
            const V p(.368f*s,0,0);
            column(p,.819f,.231f,enamel,Cabin);
            column(p+up*.82f,.13f,.085f,brass);
            for(float y:{.094f,.642f})column(p+up*y,.063f,.245f,alloy);
            slab(p.x,.4f,.238f,.032f,.145f,.014f,mint,Light);
        }
        break;
    case 10: // Market ticker on tinted inlay.
        slab(0,.58f,-.07f,.82f,.58f,.057f,ink,Cabin);
        Label(b,center+V(-.36f,.978f,-.005f),"MARKET",.12f,white);
        for(int j=0;j<4;++j)Inlay(b,center+V(0,.24f+j*.18f,-.008f),right*.732f,up*.004f,alloy,Metal);
        for(int j=0;j<15;++j){
            const float h=.23f+.023f*j+.12f*std::sin(2.f*j);
            Inlay(b,center+V(.097f*(j-7),.24f+h*.5f,0),right*.029f,up*(.5f*h),j%3?mint:rose);
        }
        break;
    case 11:{ // Orbital map with an inclined ellipse.
        column(V(0),.074f,.293f,ink);
        column(up*.074f,.025f,.209f,tone,Light);
        column(up*.099f,.245f,.049f,brass);
        const V focus=center+up*.583f;
        b.oval(focus,V(.27f),V(.013f,.18f,.3f),Fleet::Paint);
        b.ring(focus,{-.4f,1,.45f},.58f,.012f,brass,Polished);
        const V normal(.61f,1,.32f);
        b.ring(focus,normal,.435f,.009f,tone,Light);
        b.oval(focus+Builder::axes(normal)[0]*.435f,V(.056f),white,Light);
        break;
    }
    }
}

inline void Shop(Builder& b,unsigned i,V tone){
    constexpr std::string_view signs[]={"SHIPYARD","GALLEY","DRINKS","BOUTIQUE","LIVERY","HELMETS",
                                        "ARMOUR","BODY POD","LOCKERS","SERVICE","MARKET","NAV"};
    const V centre(0,0,-12);
    // Continuous cut-corner profiles keep the metal reveal, light guide
    // and painted fascia aligned through each turn without buried caps.
    struct Edge{float y,w,d,cut;V tint;int finish;};
    const auto wrap=[&](std::initializer_list<Edge> edges){
        const auto rim=[&](const Edge& e,int n){
            const int k=n%8;
            const float x=(k==0 || k==3 || k==4 || k==7)?e.w-e.cut:e.w;
            const float z=(k==1 || k==2 || k==5 || k==6)?e.d-e.cut:e.d;
            return centre+V(k<4?x:-x,e.y,k<2 || k>5?z:-z);
        };
        for(int n=0;n<8;++n){
            auto p=edges.begin();
            b.tri(centre+up*p->y,rim(*p,n+1),rim(*p,n),p->tint,p->finish);
            for(;p+1!=edges.end();++p)
                b.quad(rim(*p,n),rim(*p,n+1),rim(p[1],n+1),rim(p[1],n),p->tint,p->finish);
            b.tri(centre+up*p->y,rim(*p,n),rim(*p,n+1),p->tint,p->finish);
        }
    };
    constexpr V navy(.016f,.055f,.079f),champagne(.81f,.555f,.31f),cream(.97f,.839f,.64f);
    const bool dining=i==1 || i==2;
    const V fascia=dining?V(.257f,.108f,.056f):i==3?V(.155f,.034f,.043f):navy;
    wrap({{.003f,1.039f,.69f,.145f,ink,Metal},{.067f,1.039f,.69f,.145f,tone*.68f,Light},
          {.086f,1.039f,.69f,.145f,ink,Metal},{.123f,1.112f,.759f,.145f,champagne,Polished},
          {.154f,1.112f,.759f,.145f,navy,Cabin},{.213f,1.067f,.714f,.145f,ink,Metal}});
    wrap({{2.34f,1.056f,.692f,.153f,champagne,Polished},{2.408f,1.18f,.823f,.166f,ink,Metal},
          {2.459f,1.18f,.823f,.166f,fascia,Cabin},{2.923f,1.18f,.823f,.166f,tone,Light},
          {2.946f,1.18f,.823f,.166f,champagne,Polished},{2.975f,1.18f,.823f,.166f,ink,Metal},
          {3.089f,1.036f,.702f,.14f,navy,Cabin}});
    const float size=glm::min(.272f,1.776f/(.888f*float(signs[i].size())));
    const char number[]={char('0'+(i+1)/10),char('0'+(i+1)%10),0};
    for(float s:{-1.f,1.f}){
        Label(b,centre+V(0,2.689f,.832f*s),signs[i],size,dining?cream:white,s*right);
        Label(b,centre+V(1.188f*s,2.689f,0),number,.233f,tone,-s*front);
        const V foot=centre+right*(s*.954f);
        b.box(foot+up*1.27f,{.107f,1.066f,.665f},fascia,Metal,.058f);
        for(float t:{-1.f,1.f}){
            const V trim=foot+V(0,1.273f,.665f*t);
            b.box(trim,{.061f,1.084f,.038f},champagne,Polished,.017f);
            Inlay(b,trim+front*(.042f*t),right*(.025f*t),up*.978f,ink,Cabin);
            Inlay(b,trim+front*(.046f*t),right*(.012f*t),up*.923f,tone);
        }
        for(int k=-2;k<=2;++k)
            Inlay(b,foot+V(.112f*s,1.268f,k*.171f),front*(-s*.059f),up*.928f,dining?fascia:alloy,dining?Fleet::Wood:Metal);
    }
    if(i==7){
        // Leave the centre clear behind the head and torso in the mirror.
        b.box(centre+up*1.276f,{.852f,1.063f,.615f},ink,Cabin);
        for(float t:{-1.f,1.f}){
            for(float s:{-1.f,1.f}){
                b.box(centre+V(s*.424f,1.276f,.635f*t),{.421f,1.061f,.063f},alloy,Cabin,.037f);
                Inlay(b,centre+V(s*.723f,1.27f,.705f*t),right*(.05f*t),up*.917f,ink,Metal);
                Inlay(b,centre+V(s*.723f,1.27f,.709f*t),right*(.016f*t),up*.856f,tone);
            }
            const V reader=centre+V(.555f*t,1.248f,.723f*t);
            b.box(reader,{.098f,.166f,.039f},navy,Metal,.017f);
            Inlay(b,reader+front*(.043f*t),right*(.061f*t),up*.031f,tone);
        }
        return;
    }
    b.box(centre+up*.536f,{.851f,.324f,.617f},fascia,dining?Fleet::Wood:Cabin,.027f);
    wrap({{.858f,1.044f,.694f,.145f,champagne,Polished},{.933f,1.117f,.812f,.146f,ink,Metal},
          {.981f,1.117f,.812f,.146f,tone,Light},{1.f,1.117f,.812f,.146f,champagne,Polished},
          {1.024f,1.117f,.812f,.146f,cream,Cabin},{1.073f,1.063f,.757f,.146f,i<4?navy:alloy,Cabin}});
    for(float s:{-1.f,1.f}){
        // Number each counter on both approaches to match the sector in the menu.
        const V badge=centre+V(-.57f*s,.524f,.625f*s);
        Label(b,badge,number,.189f,tone,right*s);
        Inlay(b,badge+right*(.265f*s),right*(.009f*s),up*.146f,champagne,Polished);
        for(int k=-2;k<=2;++k)
            Inlay(b,centre+V(.25f*s,.529f+k*.064f,.623f*s),right*(s*.422f),up*.013f,ink,Metal);
    }
    Inlay(b,centre+up*2.336f,right*.726f,front*.458f,cream*.57f);
    Exhibit(b,i,tone);
}

inline void Sector(Builder& b,unsigned i){
    constexpr V colours[]={cyan,amber,rose,mint};
    const V tone=colours[i/3];
    Terminal(b,i,tone);
    Shop(b,i,tone);
}
} // namespace StationInterior
