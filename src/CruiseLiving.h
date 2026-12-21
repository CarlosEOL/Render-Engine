#pragma once
#include "CruiseLivingLayout.h"
#include "CasinoTables.h"
#include "LuxuryMesh.h"
#include <array>

namespace CruiseLiving {
namespace Detail {
using V=glm::vec3;
using Course=Fleet::Casino::Tables::Course;
constexpr V up(0,1,0),fore(0,0,1),across(1,0,0);
constexpr V ink(.021f,.031f,.053f),graphite(.077f,.094f,.119f),silver(.55f,.625f,.68f);
constexpr V white(.942f,.9f,.828f),navy(.022f,.047f,.107f),cyan(.26f,.91f,1.1f);
constexpr int timber=15,stone=16,hide=17,cloth=18,brass=19,silk=20;
constexpr float height=ceiling-floor;
constexpr V at(float x,float h,float z){return {x,floor+h,z};}

struct Interior {
    Fleet::Builder& b;
    bool night;
    const V shell=night?V(.105f,.132f,.197f):V(.897f,.838f,.725f);
    const V oak=night?V(.201f,.080f,.065f):V(.433f,.209f,.084f);
    const V walnut=night?V(.095f,.034f,.036f):V(.197f,.079f,.042f);
    const V gold=night?V(.98f,.399f,.157f):V(.89f,.607f,.252f);
    const V light=night?V(1.12f,.548f,.29f):V(1.12f,.842f,.518f);
    const V leather=night?V(.307f,.034f,.069f):V(.031f,.192f,.196f);

    void box(float x,float y,float z,float w,float h,float d,V tint,int mat,float edge=0){
        b.box(at(x,y,z),.5f*V(w,h,d),tint,mat,edge);
    }
    void slab(Rect r,float y,float h,V tint,int mat,float edge=0){
        box(r.x,y,r.z,r.w,h,r.d,tint,mat,edge);
    }
    template<std::size_t N>
    void sweep(V p,float w,float d,float radius,const Course (&profile)[N],bool cap=true){
        const auto first=b.vertices.size();
        Fleet::Casino::Tables::Moulding(b,w*.5f,d*.5f,radius,profile,cap);
        for(auto i=first;i<b.vertices.size();++i)b.vertices[i].position+=p;
    }
    void pad(V p,V radii,V tint,int finish,float roll=0){
        if(b.detail)LuxuryMesh::Yacht{b,night}.upholstery(p,radii,tint,gold,finish,roll);
        else b.box(p,radii,tint,finish);
    }
    void canopy(float x,float z,float w,float d,float radius){
        sweep(at(x,height,z),w,d,radius,{
            {.30f,0,ink,23},{.28f,-.12f,walnut,timber},{.235f,-.16f,shell,stone},
            {.185f,-.168f,light,Fleet::Light},{.14f,-.168f,gold,brass},
            {0,-.087f,shell,stone},{0,0,shell,stone}
        },false);
    }
    // Orient a single unit about the vertical through its mounting point.
    void turn(std::size_t first,V p,float yaw){
        const float s=std::sin(yaw),c=std::cos(yaw);
        const glm::mat3 rotation(V(c,0,-s),up,V(s,0,c));
        for(auto i=first;i<b.vertices.size();++i){
            auto& v=b.vertices[i];
            v.position=p+rotation*(v.position-p);
            v.normal=rotation*v.normal;
        }
    }
    void doorway(float side,float z,const char* name){
        const float x=side*passage;
        constexpr float spring=2.13f,curve=.47f,top=spring+curve,flat=doorHalf-curve;
        box(x,(height+top)*.5f,z,.22f,height-top,2*doorHalf,walnut,timber);
        box(x,top-.045f,z,.29f,.09f,2*flat,gold,brass);
        box(x,top-.092f,z,.042f,.009f,2*flat,light,Fleet::Light);
        box(x-.124f*side,2.89f,z,.048f,.389f,1.96f,ink,23,.02f);
        Fleet::Casino::Lettering(b,name,at(x-.152f*side,2.89f,z),side*fore,up,.195f,light,Fleet::Light);
        for(float s:{-1.f,1.f}){
            box(x,spring*.5f,z+s*(doorHalf-.045f),.29f,spring,.09f,gold,brass);
            box(x,spring*.5f,z+s*(doorHalf-.092f),.042f,spring,.009f,light,Fleet::Light);
            const int n=b.detail?10:3;
            for(int i=0;i<n;++i){
                const auto point=[&](int k,float inset){
                    const auto q=Fleet::Builder::circle(k,n*4);
                    return at(x,spring+q.y*(curve-inset),z+s*(flat+q.x*(curve-inset)));
                };
                const V a=point(i,0),c=point(i+1,0),p=point(i,.09f),q=point(i+1,.09f);
                const V trim=.145f*across,led=.021f*across;
                for(float face:{-1.f,1.f}){
                    const V t=face*trim,w=.11f*face*across;
                    b.quad(a+w,c+w,at(x,height,z+(c.z-z))+w,at(x,height,z+(a.z-z))+w,walnut,timber);
                    b.quad(a+t,p+t,q+t,c+t,gold,brass);
                    b.quad(a+t,c+t,c+w,a+w,gold,brass);
                }
                b.quad(p+trim,p-trim,q-trim,q+trim,gold,brass);
                const auto l=point(i,.096f),r=point(i+1,.096f);
                b.quad(l+led,l-led,r-led,r+led,light,Fleet::Light);
            }
        }
    }
    void joinery(float s){
        for(const auto& span:corridor){
            const float x=s*passage,z=.5f*(span.start+span.end),length=span.end-span.start;
            box(x,height*.5f,z,.23f,height,length,ink,23);
            const int panels=b.detail?int(length/1.29f)+1:1;
            const float pitch=length/panels;
            for(float face:{-1.f,1.f}){
                for(int i=0;i<panels;++i){
                    const float station=span.start+(i+.5f)*pitch;
                    box(x+face*.13f,1.68f,station,.044f,2.89f,pitch-.026f,shell,stone,.018f);
                    if(b.detail)box(x+face*.154f,.589f,station,.008f,.023f,pitch-.05f,gold,brass);
                }
                for(float y:{.172f,3.16f}){
                    box(x+face*.132f,y,z,.051f,.075f,length,gold,brass);
                    box(x+face*.134f,y-.048f,z,.039f,.019f,length,light,Fleet::Light);
                }
            }
        }
        doorway(s,nightDoor,s>0?"CAPTAIN":"CREW");
        doorway(s,officeDoor,s>0?"OFFICE":"DRESSING");
        doorway(s,meeting,s>0?"BOARDROOM":"CLUB LOUNGE");
        for(float z:walls){
            const float w=outer-passage;
            box(s*rooms,height*.5f,z,w,height,.23f,walnut,timber);
            for(float face:{-1.f,1.f}){
                const float u=z+face*.13f;
                box(s*rooms,1.62f,u,w-.14f,2.95f,.06f,shell,stone,.02f);
                box(s*rooms,.148f,u,w-.11f,.048f,.078f,gold,brass);
                if(!b.detail)continue;
                for(int i=0;i<10;++i)
                    box(s*(outer-.35f-.152f*i),1.68f,u+.04f*face,.066f,2.72f,.039f,oak,timber);
            }
        }
        // The centre path crosses a moving lift. Only the side rooms
        // receive hardwood so no trim travels across the shaft.
        for(const Run run:{Run{-11.01f,divider},Run{divider,gardenAft},Run{gardenFore,23.78f}}){
            const float w=outer-passage-.238f;
            const int n=b.detail?23:1;
            for(int i=0;i<n;++i){
                const float x=rooms+.04f+(i-.5f*(n-1))*w/n;
                const float dx=glm::max(0.f,x+w*.5f/n-cornerX);
                const float end=glm::min(run.end-.15f,cornerZ+std::sqrt(cornerR*cornerR-dx*dx)-.04f);
                const float start=run.start+.15f;
                const float stain=.745f+.051f*((i*3)%5);
                box(s*x,.003f,(start+end)*.5f,w/n-.004f,.013f,end-start,oak*stain,timber);
            }
        }
    }
    void books(V first,int count,float spacing=.083f){
        if(!b.detail)return;
        const V color[]{ink,leather,white,walnut,graphite,V(.37f,.116f,.066f)};
        for(int i=0;i<count;++i){
            const float h=.246f+.021f*((i*7+1)%6);
            const auto p=first+float(i)*spacing*across;
            b.box(p+.5f*h*up,{.47f*spacing,.5f*h,.107f},color[(i+i/3)%6],cloth);
            for(float t:{.15f,.77f})
                b.box(p+t*h*up+.108f*fore,{spacing*.393f,.005f,.002f},gold,brass);
        }
    }
    void decanter(V p,V tint){
        if(!b.detail)return;
        auto part=[&](float lo,float hi,float a,float c,V v,int mat){
            b.cone(p+lo*up,p+hi*up,a,c,v,mat,12);
        };
        part(0,.019f,.055f,.069f,gold,brass);
        part(.019f,.199f,.069f,.061f,tint,23);
        part(.199f,.246f,.061f,.023f,tint,23);
        part(.246f,.315f,.023f,.022f,tint,23);
        part(.308f,.342f,.026f,.028f,gold,brass);
        part(.069f,.158f,.068f,.065f,white,cloth);
    }

    void quilt(float x,float z,float width,bool captain){
        const int ribs=b.detail?24:8,rows=b.detail?26:5;
        const float half=.5f*width;
        const V fabric=captain?navy:leather;
        // Carry each stitched channel over the mattress edge. Pin the
        // centre of the quilt to the same 70 cm height used for sleeping.
        auto point=[&](int i,int j){
            const float u=2.f*i/ribs-1.f,v=float(j)/rows;
            const float fold=std::sin(v*21.f+u)*.011f+.005f*std::sin(v*37.f);
            const float edge=std::abs(u);
            const float drop=glm::smoothstep(.825f,1.f,edge);
            const float xx=std::copysign(glm::min(1.f,edge/.851f)*(half+.045f+fold*drop),u);
            const float y=.695f+(i%2?.005f:-.003f)+fold*drop-.241f*drop-.011f*v*v;
            return at(x+xx,y,z-.507f+1.88f*v+.018f*std::sin(8.f*u)*v);
        };
        for(int i=0;i<ribs;++i)for(int j=0;j<rows;++j){
            const bool stripe=j==rows-2 || (b.detail && j==rows-5);
            const V tint=stripe?gold:j<1?white:fabric*(i%2?.97f:1.03f);
            const auto a=point(i,j),c=point(i,j+1),d=point(i+1,j+1),e=point(i+1,j);
            b.quad(a,c,d,e,tint,stripe?silk:cloth);
            if(j==rows-1){
                const auto hem=[&](V p){
                    return at(p.x,.407f+.012f*std::sin(17.f*(p.x-x)),p.z+.019f);
                };
                b.quad(c,hem(c),hem(d),d,fabric,cloth);
            }
        }
        pad(at(x,.698f,z-.49f),{half-.017f,.052f,.103f},white,cloth);
    }
    void stateroom(bool captain){
        const float side=captain?1.f:-1.f,x=side*rooms;
        const float w=outer-passage-.15f;
        box(x,height*.5f,-11.15f,w,height,.30f,walnut,timber);
        box(x,1.574f,-10.966f,w-.09f,3.07f,.082f,graphite,23,.03f);
        canopy(x,-7.86f,7.95f,5.66f,1.04f);
        sweep(at(x,0,-7.87f),7.17f,5.18f,.74f,{
            {0,.012f,ink,cloth},{.015f,.025f,ink,cloth},{.08f,.025f,gold,brass},
            {.093f,.026f,graphite,cloth}
        });
        for(int i=captain?0:1;i<(captain?1:beds);++i){
            const auto p=Bed(i);
            const float width=BedWidth(i),z=p.z;
            sweep(at(p.x,0,z),width+.14f,bedLength+.16f,.201f,{
                {.158f,.023f,ink,23},{.139f,.17f,graphite,23},{.118f,.19f,light,Fleet::Light},
                {.046f,.213f,white,stone},{0,.264f,white,stone},{0,.336f,white,stone},
                {.015f,.359f,silver,Fleet::Metal},{.03f,.365f,white,stone}
            });
            pad(at(p.x,.512f,z),{.5f*width,.154f,1.33f},white,cloth);
            quilt(p.x,z,width,captain);
            const int pieces=captain?5:3;
            for(int k=0;k<pieces;++k)
                pad(at(p.x+(k-(pieces-1)*.5f)*width/pieces,1.04f,-10.818f),
                    {.495f*width/pieces,.665f,.10f},navy,hide);
            for(int lane=0;lane<(captain?2:1);++lane){
                const float a=p.x+(captain?(lane?.514f:-.514f):0.f);
                pad(at(a,.989f,z-1.065f),{.473f,.304f,.123f},captain?leather:graphite,hide);
                pad(at(a,.734f,z-.82f),{.475f,.11f,.261f},white,cloth,lane?.038f:-.038f);
            }
            if(!captain){
                box(p.x,2.25f,-10.86f,1.67f,.79f,.148f,oak,timber,.062f);
                box(p.x,2.23f,-10.779f,1.54f,.67f,.027f,shell,stone,.011f);
                box(p.x,1.831f,-10.817f,1.26f,.022f,.082f,light,Fleet::Light);
                if(b.detail)Fleet::Casino::Lettering(b,i==1?"01":i==2?"02":"03",
                    at(p.x,2.23f,-10.761f),across,up,.294f,walnut,timber);
            }
        }
        if(!captain)return;
        // Warm light follows a sloping reveal between the headboard and
        // the two built-in bookcases. The lower shelf joins the bed frame.
        const auto reveal=[&](float z,float inset,float top){
            const float low=1.51f+inset,high=top-inset;
            const float bottom=1.54f-inset,upper=2.32f-inset;
            return std::array<V,4>{at(6.15f-bottom,low,z),at(6.15f+bottom,low,z),
                                   at(6.15f+upper,high,z),at(6.15f-upper,high,z)};
        };
        const auto path=[&](float z,float margin,V tint,int finish){
            const auto q=reveal(z,margin,2.97f);
            b.quad(q[0],q[1],q[2],q[3],tint,finish);
        };
        path(-10.91f,0,silver,Fleet::Metal);path(-10.90f,.033f,light,Fleet::Light);
        path(-10.887f,.098f,white,stone);path(-10.874f,.147f,shell,cloth);
        for(float s:{-1.f,1.f}){
            const auto& r=bookcases[s>0?1:0];
            box(6.15f+s*1.391f,.279f,-10.36f,.45f,.159f,1.218f,white,stone,.042f);
            slab(r,.263f,.216f,white,stone,.068f);
            box(r.x,.139f,r.z,r.w-.22f,.035f,1.12f,light,Fleet::Light);
            box(r.x,.077f,r.z,r.w-.29f,.123f,1.07f,ink,23,.039f);
            const float end=6.15f+3.24f*s;
            for(float side:{-1.f,1.f})
                box(end+side*.641f,1.64f,-10.52f,.084f,2.553f,.722f,white,stone,.03f);
            for(int k=0;k<6;++k){
                const float y=.417f+.488f*k;
                box(end,y,-10.52f,1.22f,.056f,.721f,white,stone,.021f);
                if(k)box(end,y-.036f,-10.28f,1.09f,.017f,.052f,light,Fleet::Light);
                if(k%2==0)books(at(end-.469f+.067f*k,y+.029f,-10.39f),7);
            }
            const float post=6.15f+s*1.961f;
            b.tube(at(post,.371f,-10.14f),at(post,1.245f,-10.14f),.033f,gold,brass);
            b.cone(at(post,1.064f,-10.14f),at(post,1.36f,-10.14f),.212f,.117f,white,stone);
            b.tube(at(post,1.044f,-10.14f),at(post,1.064f,-10.14f),.186f,light,Fleet::Light);
        }
    }
    void chair(V base,float yaw,bool executive){
        const auto first=b.vertices.size();
        const V trim=executive?silver:gold,skin=executive?graphite:leather;
        const V x=across,z=fore;
        b.tube(base+.018f*up,base+.078f*up,.344f,ink,23,b.detail?24:8);
        b.cone(base+.076f*up,base+.158f*up,.329f,.093f,trim,Fleet::Metal,b.detail?24:8);
        b.tube(base+.15f*up,base+.41f*up,.078f,silver,Fleet::Metal,b.detail?14:6);
        b.box(base+.388f*up,{.34f,.047f,.331f},walnut,timber,.027f);
        pad(base+.459f*up,{.359f,.052f,.345f},skin,hide);
        b.box(base+.952f*up-.494f*z,{.365f,.533f,.061f},walnut,timber,.043f);
        pad(base+.994f*up-.422f*z,{.349f,.482f,.057f},skin,hide);
        for(float s:{-1.f,1.f}){
            const auto arm=base+s*.384f*x;
            b.beam(base+.383f*up+s*.29f*x-.27f*z,base+.49f*up+s*.29f*x-.495f*z,
                   .031f,.047f,trim,Fleet::Metal);
            b.beam(arm+.399f*up-.17f*z,arm+.758f*up+.052f*z,.024f,.028f,trim,Fleet::Metal);
            b.box(arm+.77f*up,{.042f,.04f,.264f},skin,hide,.026f);
            if(b.detail)b.box(base+.95f*up+s*.277f*x-.557f*z,{.016f,.427f,.011f},trim,Fleet::Metal);
        }
        turn(first,base,yaw);
    }

    void library(){
        const float centre=rooms;
        box(centre,1.46f,-4.14f,6.24f,2.89f,.23f,walnut,timber,.038f);
        for(float side:{-1.f,1.f}){
            for(int i=0;i<3;++i){
                const float x=centre+side*(1.08f+.88f*i);
                box(x,1.49f,-3.73f,.051f,2.84f,.59f,oak,timber,.015f);
            }
            box(centre+side*3.50f,1.47f,-2.59f,.10f,2.87f,.72f,walnut,timber,.035f);
        }
        // The shelves turn through a quarter circle at each end. The
        // outer rail carries the veneer and the inner lip hides the lamps.
        const int n=b.detail?10:3;
        for(int k=0;k<6;++k){
            const float y=.174f+.537f*k;
            box(centre,y,-3.732f,5.68f,.076f,.592f,oak,timber,.017f);
            box(centre,y,-3.435f,5.68f,.023f,.014f,gold,brass);
            if(k)box(centre,y-.047f,-3.524f,5.61f,.019f,.055f,light,Fleet::Light);
            for(float side:{-1.f,1.f}){
                const V corner=at(centre+side*2.84f,y,-3.30f);
                auto pt=[&](int j,float r,float h){
                    const auto v=Fleet::Builder::circle(j,n*4);
                    return corner+V(side*r*v.y,h,-r*v.x);
                };
                const auto face=[&](V a,V c,V d,V e,V v,int mat){
                    if(side>0)b.quad(a,c,d,e,v,mat);
                    else b.quad(e,d,c,a,v,mat);
                };
                for(int j=0;j<n;++j){
                    const V a=pt(j,.136f,0),c=pt(j+1,.136f,0),d=pt(j+1,.728f,0),e=pt(j,.728f,0);
                    const V h=.038f*up;
                    face(a+h,c+h,d+h,e+h,oak,timber);
                    face(e-h,d-h,c-h,a-h,walnut,timber);
                    face(a-h,c-h,c+h,a+h,gold,brass);
                    face(d-h,e-h,e+h,d+h,walnut,timber);
                    if(k)face(e-.50f*up,d-.50f*up,d-h,e-h,walnut,timber);
                }
                box(centre+side*3.272f,y,-2.83f,.592f,.076f,.94f,oak,timber,.016f);
                if(k==5)continue;
                const float x=centre+side*1.51f;
                books(at(x-.314f,y+.039f,-3.624f),k%2?6:8);
                if(k%2)books(at(x+.88f*side-.30f,y+.039f,-3.64f),7);
                else for(int j=0;j<3;++j)
                    decanter(at(x+.885f*side+.197f*(j-1),y+.039f,-3.664f),j?leather:walnut);
            }
            if(!b.detail || k==5)continue;
            if(k%2)books(at(centre-.87f,y+.039f,-3.676f),15);
            else{
                const V p=at(centre,y+.058f,-3.706f);
                b.box(p,{.35f,.018f,.163f},ink,23,.012f);
                for(int i=-1;i<=1;++i)
                    b.ring(p+.215f*up+float(i)*.135f*across,V(.63f*i,.18f,1),.185f,.019f,gold,brass);
            }
        }
    }
    void office(){
        library();
        canopy(rooms,-.27f,7.89f,6.70f,2.5f);
        const auto p=at(rooms,0,desk.z);
        b.cone(p+.013f*up,p+.027f*up,2.993f,2.986f,graphite,cloth,b.detail?64:20);
        b.cone(p+.027f*up,p+.03f*up,2.83f,2.83f,gold,brass,b.detail?64:20);
        b.cone(p+.03f*up,p+.032f*up,2.812f,2.812f,ink,cloth,b.detail?64:20);
        for(float s:{-1.f,1.f}){
            const V low=p+V(1.054f*s,.102f,0),high=p+V(1.486f*s,.788f,0);
            b.box(low,{.359f,.068f,.51f},graphite,23,.055f);
            b.beam(low,high,.46f,.125f,silver,Fleet::Metal,.052f);
            b.beam(low+.461f*fore,high+.461f*fore,.015f,.054f,walnut,timber);
        }
        sweep(p,desk.w,desk.d,.46f,{
            {.115f,.734f,graphite,23},{.054f,.756f,silver,Fleet::Metal},
            {0,.798f,silver,Fleet::Metal},{0,.836f,silver,Fleet::Metal},
            {.023f,.851f,oak,timber},{.044f,.86f,walnut,timber}
        });
        b.box(p+.866f*up,{.71f,.006f,.497f},graphite,hide);
        if(b.detail){
            b.box(p+V(.32f,.884f,-.20f),{.281f,.012f,.20f},white,cloth,.004f);
            b.tube(p+V(.576f,.896f,-.356f),p+V(.324f,.896f,-.208f),.011f,gold,brass,10);
            b.box(p+V(-.64f,.882f,.244f),{.474f,.022f,.203f},ink,23,.015f);
            b.box(p+V(-.64f,1.116f,.348f),{.056f,.213f,.044f},silver,Fleet::Metal,.016f);
            b.box(p+V(-.64f,1.348f,.338f),{.657f,.331f,.032f},silver,Fleet::Metal,.017f);
            b.box(p+V(-.64f,1.348f,.301f),{.632f,.309f,.011f},ink,23);
            for(int i=0;i<11;++i)
                b.box(p+V(-.753f,1.58f-.046f*i,.286f),{.41f-.038f*(i%5),.005f,.002f},i%4?white:cyan,Fleet::Light);
            decanter(p+V(1.27f,.86f,.33f),leather);
        }
        for(int i=0;i<3;++i){
            const auto& c=officeChairs[i];
            chair(at(c.x,.02f,c.z),i==0?0.f:i==1?2.84f:-2.84f,true);
        }
    }
    void wardrobe(Rect r,int panels){
        const float side=std::copysign(1.f,r.x),front=r.x-side*r.w*.5f;
        slab(r,1.43f,2.85f,walnut,timber,.062f);
        for(int i=0;i<panels;++i){
            const float pitch=r.d/panels,z=r.z+(i+.5f-.5f*panels)*pitch;
            box(front,1.478f,z,.069f,2.59f,pitch-.046f,shell,stone,.029f);
            box(front-side*.04f,1.272f,z+pitch*.31f,.051f,.764f,.061f,ink,23,.021f);
            box(front-side*.066f,1.28f,z+pitch*.31f,.027f,.682f,.024f,gold,brass,.01f);
            if(!b.detail)continue;
            box(front-side*.042f,2.349f,z,.014f,.121f,.241f,graphite,23);
            for(int j=-1;j<=1;++j)box(front-side*.039f,.39f+j*.054f,z,.015f,.023f,.487f,ink,23);
        }
        box(front,.122f,r.z,.034f,.035f,r.d-.094f,light,Fleet::Light);
    }
    void dressing(){
        wardrobe(captainCloset,4);wardrobe(crewLockers,3);wardrobe(linen,5);
        canopy(wash.x,-.22f,6.06f,6.15f,1.26f);
        slab(wash,.45f,.88f,oak,timber,.059f);
        slab(wash,.908f,.078f,white,stone,.032f);
        for(int i=-1;i<=1;++i){
            const float x=wash.x+i*2.17f;
            box(x,1.872f,-4.182f,1.93f,1.53f,.119f,gold,brass,.053f);
            box(x,1.872f,-4.11f,1.84f,1.456f,.035f,silver,23,.016f);
            for(float s:{-1.f,1.f})box(x+s*.885f,1.872f,-4.084f,.036f,1.34f,.023f,light,Fleet::Light);
            const V a=at(x,.952f,-3.645f);
            b.oval(a,{.443f,.125f,.312f},white,stone);
            b.oval(a+.049f*up,{.398f,.091f,.279f},shell,stone);
            const auto tap=a-.379f*fore;
            b.tube(tap,tap+.331f*up,.029f,silver,Fleet::Metal);
            b.tube(tap+.331f*up,tap+.331f*up+.224f*fore,.029f,silver,Fleet::Metal);
            box(x,.499f,-3.172f,1.99f,.663f,.016f,walnut,timber);
            box(x,.729f,-3.145f,.736f,.041f,.058f,gold,brass);
            for(int j=0;j<3;++j)
                box(x+.726f,.999f+.102f*j,-3.633f,.358f,.102f,.549f,j==1?leather:white,cloth,.048f);
        }
        slab(ottoman,.209f,.38f,walnut,timber,.076f);
        for(int i=-1;i<=1;++i)pad(at(ottoman.x+i*1.245f,.467f,ottoman.z),{.616f,.111f,.548f},leather,hide);
    }
    void pendant(V p,float r){
        for(int j=0;j<3;++j){
            const auto v=Fleet::Builder::circle(j,3);
            const auto t=p+r*V(v.x,0,v.y);
            b.tube(t,{t.x,ceiling,t.z},.012f,gold,brass,6);
        }
        b.ring(p,up,r,.046f,gold,brass);
        b.ring(p-.034f*up,up,r,.026f,light,Fleet::Light);
    }
    void conference(){
        canopy(tableX,meeting,7.29f,12.86f,1.69f);
        const auto base=at(tableX,0,meeting);
        sweep(base,5.67f,11.81f,1.25f,{
            {0,.013f,ink,cloth},{.01f,.021f,leather,cloth},{.12f,.021f,gold,brass},{.134f,.022f,graphite,cloth}
        });
        for(int i=-1;i<=1;++i){
            const auto p=base+i*3.35f*fore;
            b.cone(p+.023f*up,p+.093f*up,.534f,.48f,gold,brass);
            b.cone(p+.093f*up,p+.501f*up,.461f,.309f,walnut,timber);
            b.cone(p+.501f*up,p+.749f*up,.309f,.484f,gold,brass);
            pendant(p+2.617f*up,i?.781f:1.112f);
        }
        sweep(base,board.w,board.d,.82f,{
            {.087f,.733f,walnut,timber},{.013f,.771f,walnut,timber},{0,.79f,gold,brass},
            {0,.807f,gold,brass},{.014f,.853f,oak,timber},{.062f,.855f,walnut,timber},
            {.073f,.855f,gold,brass},{.081f,.855f,walnut,timber}
        });
        box(tableX,.86f,meeting,.329f,.011f,8.98f,ink,23);
        for(float s:{-1.f,1.f})box(tableX+s*.15f,.867f,meeting,.011f,.005f,8.87f,light,Fleet::Light);
        for(int i=0;i<chairs;++i){
            const auto seat=Seat(i);
            chair(seat-.60f*up,Facing(i),false);
            const auto p=at(tableX+Side(i)*.533f,.861f,seat.z);
            b.box(p,{.306f,.006f,.475f},leather,hide);
            if(!b.detail)continue;
            b.box(p+.014f*up,{.215f,.008f,.166f},white,cloth);
            b.tube(p+V(-.11f,.032f,.082f),p+V(.159f,.032f,-.044f),.009f,gold,brass,8);
            const auto cup=p+.335f*fore+.006f*up;
            b.tube(cup,cup+.009f*up,.093f,gold,brass,14);
            b.cone(cup+.009f*up,cup+.153f*up,.052f,.066f,silver,Fleet::Metal,14);
            b.tube(cup+.153f*up,cup+.155f*up,.060f,ink,23,14);
        }
        // Framed relief of a planetary system on the presentation wall.
        const float z=gardenFore+.22f;
        box(tableX,1.761f,z,5.45f,1.98f,.122f,walnut,timber,.043f);
        box(tableX,1.761f,z+.065f,5.28f,1.855f,.026f,gold,brass);
        box(tableX,1.761f,z+.082f,5.24f,1.815f,.012f,navy,23);
        const auto p=at(tableX-.834f,1.761f,z+.096f);
        b.oval(p,{.243f,.242f,.042f},light,Fleet::Light);
        for(int i=0;i<4;++i){
            const float r=.344f+.151f*i;
            b.ring(p,fore,r,.006f,gold,brass);
            const auto v=Fleet::Builder::circle(i*3,11);
            b.oval(p+r*v,{.056f,.056f,.033f},cyan,Fleet::Light);
        }
        Fleet::Casino::Lettering(b,"SOL",p+2.24f*across,across,up,.398f,light,Fleet::Light);
    }
    void lounge(){
        canopy(galley.x,13.01f,7.42f,5.47f,1.04f);
        canopy(-6.21f,19.65f,7.42f,7.18f,2.12f);
        slab(galley,.469f,.918f,walnut,timber,.043f);
        slab(galley,.939f,.086f,white,stone,.028f);
        const float pitch=galley.w/8;
        for(int i=0;i<8;++i){
            const float x=galley.x+(i-3.5f)*pitch;
            box(x,.524f,10.80f,pitch-.018f,.743f,.047f,shell,stone,.02f);
            box(x,.812f,10.84f,.448f,.031f,.049f,gold,brass);
            box(x,2.524f,10.01f,pitch-.014f,.922f,.662f,oak,timber,.027f);
            box(x,2.035f,10.241f,pitch-.051f,.047f,.047f,light,Fleet::Light);
            if(i<3){
                for(int j=0;j<4;++j)decanter(at(x+.198f*(j-1.5f),.982f,10.373f),j%2?leather:navy);
            }else if(i>4)for(int j=0;j<5;++j){
                const auto p=at(x,.982f+.032f*j,10.412f);
                b.cone(p,p+.032f*up,.13f,.202f,white,stone,14);
            }
        }
        box(galley.x,.991f,10.334f,1.18f,.018f,.651f,silver,Fleet::Metal);
        box(galley.x,1.001f,10.334f,1.052f,.006f,.552f,graphite,23);
        const auto tap=at(galley.x,.979f,9.944f);
        b.tube(tap,tap+.417f*up,.04f,silver,Fleet::Metal);
        b.tube(tap+.417f*up,tap+.417f*up+.297f*fore,.04f,silver,Fleet::Metal);
        sweep(at(island.x,0,island.z),island.w,island.d,.489f,{
            {.174f,.01f,ink,23},{.174f,.14f,walnut,timber},{.084f,.205f,gold,brass},
            {.084f,.874f,oak,timber},{.058f,.886f,light,Fleet::Light},{0,.914f,white,stone},
            {0,.973f,white,stone},{.022f,.99f,white,stone}
        });
        for(int i=-1;i<=1;++i)pendant(at(island.x+1.43f*i,2.493f,island.z),.371f);
        settee(sofa,5);
        sweep(at(coffee.x,0,coffee.z),coffee.w,coffee.d,.492f,{
            {.227f,.013f,walnut,timber},{.16f,.32f,walnut,timber},{.056f,.354f,gold,brass},
            {0,.39f,graphite,23},{.017f,.43f,shell,stone}
        });
        for(int j=0;j<3;++j)
            box(coffee.x,.456f+.052f*j,coffee.z-.70f,.418f,.05f,.315f,j%2?white:navy,cloth,.012f);
        decanter(at(coffee.x,.431f,coffee.z+.64f),leather);
    }
    void settee(Rect r,int count){
        const float s=std::copysign(1.f,r.x);
        slab(r,.196f,.33f,walnut,timber,.112f);
        box(r.x-s*r.w*.49f,.127f,r.z,.037f,.032f,r.d-.34f,light,Fleet::Light);
        box(r.x+s*(r.w*.5f-.099f),.783f,r.z,.193f,1.00f,r.d,oak,timber,.074f);
        const float pitch=(r.d-.272f)/count;
        for(int i=0;i<count;++i){
            const float z=r.z+(i-.5f*(count-1))*pitch;
            pad(at(r.x-s*.151f,.455f,z),{.5f*r.w-.16f,.116f,pitch*.493f},leather,hide);
            pad(at(r.x+s*(.5f*r.w-.305f),.912f,z),{.148f,.411f,pitch*.493f},leather,hide);
        }
        for(float sign:{-1.f,1.f})box(r.x,.552f,r.z+sign*(.5f*r.d-.071f),r.w,.519f,.137f,shell,stone,.053f);
    }
    void garden(float side){
        const V base=at(side*gardenX,0,gardenZ);
        settee({side*8.98f,gardenZ,1.15f,3.29f},3);
        pendant(base+2.976f*up,1.51f);
        const int n=b.detail?48:16;
        b.cone(base,base+.174f*up,1.393f,1.406f,walnut,timber,n);
        b.tube(base+.174f*up,base+.217f*up,1.448f,light,Fleet::Light,n);
        b.cone(base+.217f*up,base+.47f*up,1.496f,gardenRadius,shell,stone,n);
        b.ring(base+.471f*up,up,gardenRadius-.043f,.045f,gold,brass);
        b.tube(base+.47f*up,base+.492f*up,1.525f,walnut,timber,n);
        const auto radial=[&](int i,int count){
            const auto v=Fleet::Builder::circle(i,count);
            return V(side*v.x,0,v.y);
        };
        // Leaves fold about a raised midrib. Each branch carries several
        // differently pitched fans instead of an opaque clump of foliage.
        const auto fan=[&](V p,int seed,float size,V green){
            const int count=b.detail?11:5;
            for(int i=0;i<count;++i){
                const auto r=radial(i*7+seed,2*count);
                const V tangent=glm::cross(r,up);
                const float lift=.14f+.19f*((i+seed)%5);
                const V end=p+size*(r*(1.f-.064f*(i%5))+lift*up);
                const V fold=.5f*(p+end)+size*.235f*up;
                const V a=fold+size*(.163f*tangent-.10f*up);
                const V c=fold+size*(-.163f*tangent-.10f*up);
                b.quad(a,end,fold,p,green,cloth);
                b.quad(c,p,fold,end,green*1.22f,cloth);
            }
        };
        const V root=base+.473f*up,knee=root+V(-.183f*side,.663f,.114f);
        const V crown=knee+V(.287f*side,.742f,-.16f);
        b.cone(root,knee,.233f,.134f,walnut,timber,12);
        b.cone(knee-.076f*up,crown,.141f,.076f,walnut,timber,12);
        for(int i=0;i<8;++i){
            const auto r=radial(3*i,8);
            const V joint=glm::mix(knee,crown,i/7.f);
            const V elbow=joint+.59f*r+.22f*up;
            const V tip=elbow+(.316f-.036f*i)*r+.287f*up;
            b.cone(joint,elbow,.071f,.043f,walnut,timber,7);
            b.cone(elbow,tip,.044f,.018f,walnut,timber,7);
            const auto green=i%2?V(.055f,.339f,.139f):V(.194f,.418f,.091f);
            fan(tip,i,.413f,green);
            if(b.detail){
                fan(elbow,i+5,.363f,.76f*green);
                for(float s:{-1.f,1.f}){
                    const auto off=elbow+.342f*s*glm::cross(r,up)+.11f*up;
                    b.cone(elbow,off,.032f,.011f,walnut,timber,6);
                    fan(off,3*i,.322f,.92f*green);
                }
            }
        }
        const int groups=b.detail?24:10;
        for(int i=0;i<groups;++i){
            const auto p=base+.486f*up+(.92f+.24f*(i%2))*radial(i,groups);
            fan(p,i,.367f,i%2?V(.041f,.241f,.158f):V(.176f,.34f,.071f));
            if(!b.detail || i%3)continue;
            const auto top=p+.472f*up;
            b.tube(p,top,.012f,V(.155f,.293f,.126f),cloth,5);
            for(int j=0;j<6;++j){
                const auto r=radial(j,6);
                const V v=.073f*glm::cross(r,up),q=top+.086f*r+.031f*up;
                b.quad(top,q+v,top+.159f*r+.099f*up,q-v,night?V(.98f,.19f,.27f):white,silk);
            }
            b.cone(top,top+.076f*up,.036f,.029f,gold,cloth,7);
        }
    }
};
}

inline void Build(Fleet::Builder& b,bool night){
    Detail::Interior m{b,night};
    for(float s:{-1.f,1.f}){
        m.joinery(s);
        m.garden(s);
    }
    m.stateroom(true);
    m.stateroom(false);
    m.dressing();
    m.office();
    m.lounge();
    m.conference();
}
}
