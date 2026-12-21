#pragma once
#include "ExplorerMesh.h"
#include "VehicleBuilder.h"
#include "VesperCabin.h"

// Vesper shares the pressure vessel, ramp, glazing and thrust sockets with
// Explorer. Its outer lifting body uses different sections and planform.
namespace FighterMesh {
using V=glm::vec3;
inline constexpr V Glow(float side){return {side*4.68f,-.26f,2.62f};}

inline void AppendAirframe(std::vector<AstronautMesh::Vertex>& batch,bool detailed){
    using namespace ExplorerMesh;
    using namespace AstronautMesh;
    Fleet::Builder b{batch,detailed};
    const V ink(.021,.034,.055),obsidian(.057,.079,.121),alloy(.19,.25,.33),
            pearl(.79,.86,.89),deep(.012,.135,.21),aqua(.021,.65,.79),
            blue(.057,.32,.52),glow(.16,1.13,1.54),edge(.49,.57,.64);
    const int coat=Enamel;
    for(float s:{-1.f,1.f}){
        auto p=[&](float x,float y,float z){return V(x*s,y,z);};
        // The first ring is the exact sill of the sloping windscreen.
        struct Bow { V crown,sill,chine,keel; };
        const Bow prow[]={
            {p(.61f,.14f,5.76f),p(.71f,.02f,5.76f),p(.65f,-.26f,5.76f),p(.45f,-.4f,5.76f)},
            {p(.37f,.057f,7.83f),p(.47f,-.016f,7.83f),p(.42f,-.21f,7.83f),p(.26f,-.30f,7.83f)},
            {p(.078f,-.041f,9.47f),p(.10f,-.073f,9.47f),p(.09f,-.147f,9.47f),p(.071f,-.16f,9.47f)},
            {p(.036f,-.078f,9.65f),p(.047f,-.091f,9.65f),p(.039f,-.126f,9.65f),p(.022f,-.142f,9.65f)}
        };
        auto centre=[](V v){return V(0,v.y,v.z);};
        for(int i=0;i<3;++i){
            auto& a=prow[i];auto& c=prow[i+1];
            auto across=[](V v,float t){return V(v.x*t,v.y,v.z);};
            auto band=[&](float l,float r,V tint){
                b.quad(across(a.crown,l),across(c.crown,l),across(c.crown,r),across(a.crown,r),tint,coat);
            };
            band(0,.31f,ink); band(.31f,.38f,aqua);band(.38f,.73f,obsidian);band(.73f,1,pearl);
            b.quad(a.crown,c.crown,c.sill,a.sill,i==2?edge:alloy,Metal);
            b.quad(a.sill,c.sill,c.chine,a.chine,i==2?aqua:ink,Thermal);
            b.quad(a.chine,c.chine,c.keel,a.keel,obsidian,coat);
            b.quad(a.keel,c.keel,centre(c.keel),centre(a.keel),alloy,Thermal);
        }
        const auto& cap=prow[3];
        b.quad(cap.crown,cap.sill,centre(cap.sill),centre(cap.crown),alloy,Metal);
        b.quad(cap.sill,cap.chine,centre(cap.chine),centre(cap.sill),edge,Metal);
        b.quad(cap.chine,cap.keel,centre(cap.keel),centre(cap.chine),alloy,Metal);

        // The inset light ribbon recedes under the cockpit's side strakes.
        struct Cheek {float x,y,z,w,h;};
        constexpr float root=ExplorerCabin::liningX+.05f;
        const Cheek flanks[]={{root,-.21f,2.29f,.45f,.51f},{root,-.18f,3.02f,.35f,.42f},
                              {1.04f,-.13f,4.06f,.77f,.30f},
                              {.49f,-.12f,6.41f,.52f,.16f},{.29f,-.105f,7.93f,.12f,.072f}};
        for(int j=0;j<4;++j){
            auto point=[&](int i,float u,float v){
                auto& f=flanks[i];
                return p(f.x+f.w*u,f.y+f.h*v,f.z);
            };
            auto strip=[&](float x,float y,float u,float v,V tint,int material){
                b.quad(point(j,x,y),point(j+1,x,y),point(j+1,u,v),point(j,u,v),tint,material);
            };
            strip(0,.71f,.62f,.87f,obsidian,coat);
            strip(.62f,.87f,.82f,.6f,pearl,coat);
            strip(.82f,.6f,1,.15f,alloy,Metal);
            strip(1,.15f,1,-.14f,j==2?glow:deep,j==2?Lamp:Metal);
            strip(1,-.14f,.55f,-.97f,ink,Thermal);
            strip(.55f,-.97f,0,-.57f,alloy,Metal);
            if(j==3){
                auto t=[&](float u,float v){return point(4,u,v);};
                b.quad(t(0,.71f),t(.62f,.87f),t(.82f,.6f),t(1,.15f),obsidian,coat);
                b.quad(t(0,.71f),t(1,.15f),t(1,-.14f),t(0,-.57f),ink,Metal);
                b.tri(t(0,-.57f),t(1,-.14f),t(.55f,-.97f),ink,Thermal);
            }
        }

        // Spanwise stations specify the whole lifting surface, including the
        // two cranks at the wing roots and a short, raised outboard blade.
        struct Station{float x,y,zFore,zAft,h;};
        const Station spans[]={
            {1.58f,-.28f,3.77f,-4.27f,.48f},{3.36f,-.41f,2.04f,-4.55f,.40f},
            {4.68f,-.46f,.92f,-5.56f,.34f},{5.06f,-.435f,.41f,-5.32f,.32f},
            {6.32f,-.34f,-1.71f,-5.26f,.245f},{6.54f,-.34f,-2.04f,-5.29f,.23f},
            {7.88f,-.11f,-4.54f,-6.28f,.116f},{8.2f,.08f,-5.07f,-6.45f,.078f}
        };
        // Round the cranks into a crescent planform. Keep the hard points
        // at each station so that the pod, rudders and tip lights still fit.
        const auto skinPoint=[&](int i,float u,float chord,float thick){
            const auto& a=spans[i];const auto& c=spans[i+1];
            const float hump=4.f*u*(1.f-u);
            constexpr float sweep[]={.16f,.039f,.031f,.18f,0.f,.285f,.021f};
            constexpr float scallop[]={.038f,-.098f,.011f,.276f,.01f,.164f,.01f};
            const float fore=glm::mix(a.zFore,c.zFore,u)+hump*sweep[i];
            const float aft=glm::mix(a.zAft,c.zAft,u)+hump*scallop[i];
            const float lift=i==5?-.076f:i==6?-.021f:0.f;
            return p(glm::mix(a.x,c.x,u),glm::mix(a.y,c.y,u)+lift*hump+
                     glm::mix(a.h,c.h,u)*thick,glm::mix(fore,aft,chord));
        };
        for(int i=0;i<7;++i){
            const int steps=(i==2 || i==4)?1:detailed?6:2;
            auto panel=[&](float a,float h,float c,float k,V color,int mat=Enamel){
                for(int j=0;j<steps;++j){
                    const float l=float(j)/steps,r=float(j+1)/steps;
                    b.quad(skinPoint(i,l,a,h),skinPoint(i,r,a,h),
                           skinPoint(i,r,c,k),skinPoint(i,l,c,k),color,mat);
                }
            };
            V skin=i==4?pearl:i==6?deep:obsidian;
            panel(0,.06f,.045f,.50f,alloy,Metal);
            panel(.045f,.50f,.105f,.63f,i==4?aqua:pearl);
            panel(.105f,.63f,.28f,1,skin);
            panel(.28f,1,.73f,.59f,skin);
            panel(.73f,.59f,.782f,.41f,ink,Thermal);
            panel(.782f,.41f,.962f,.18f,i==4?aqua:i==6?pearl:alloy);
            panel(.962f,.18f,1,.025f,ink);
            panel(1,.025f,1,-.29f,i==5?glow:deep,i==5?Lamp:Metal);
            panel(1,-.29f,.30f,-.89f,ink,Thermal);
            panel(.30f,-.89f,0,.06f,i==4?alloy:obsidian,Thermal);
            // Graphics and vent shutters ride exactly on the cambered face.
            if(!detailed)continue;
            auto surface=[&](float u,float v,float raise=.012f){
                float t=glm::mix(.28f,.73f,v),h=glm::mix(1.f,.59f,v);
                return skinPoint(i,u,t,h)+V(0,raise,0);
            };
            auto slash=[&](float l,float r,float v,float t,float width,V tint,int mat){
                const int parts=r-l>.3f?steps:1;
                for(int j=0;j<parts;++j){
                    const float a=float(j)/parts,c=float(j+1)/parts;
                    const float x=glm::mix(l,r,a),y=glm::mix(l,r,c),e=glm::mix(v,t,a),f=glm::mix(v,t,c);
                    b.quad(surface(x,e),surface(y,f),surface(y,f+width),surface(x,e+width),tint,mat);
                }
            };
            if(i==3 || i==5){
                slash(.12f,.88f,.215f,.012f,.14f,pearl,Matte);
                slash(.12f,.88f,.383f,.18f,.043f,aqua,Matte);
                slash(.12f,.88f,.445f,.242f,.018f,edge,Metal);
                for(int j=0;j<5;++j)
                    slash(.16f+.145f*j,.244f+.145f*j,.845f,.814f,.062f,ink,Metal);
            }
            if(i==1 || i==3){
                for(int j=0;j<6;++j){
                    float t=.565f+.043f*j;
                    slash(.12f,.54f,t,t-.066f,.036f,ink,Thermal);
                    b.quad(surface(.12f,t+.022f),surface(.54f,t-.044f),
                           surface(.54f,t-.033f,.038f),surface(.12f,t+.033f,.038f),alloy,Metal);
                }
            }
        }

        // Close the visible tip section without changing its projected outline.
        auto tip=[&](float chord,float h){return skinPoint(6,1,chord,h);};
        const V section[]={tip(0,.06f),tip(.045f,.5f),tip(.105f,.63f),tip(.28f,1),
                           tip(.73f,.59f),tip(.782f,.41f),tip(.962f,.18f),tip(1,.025f),
                           tip(1,-.29f),tip(.30f,-.89f)};
        for(int i=0;i<10;++i)b.tri(tip(.5f,0),section[i],section[(i+1)%10],alloy,Metal);
        if(detailed){
            b.beam(tip(.22f,.66f),tip(.55f,.46f),.014f,.024f,s>0?V(1,.047,.018):V(.015,1,.34),Lamp,.006f);
            b.beam(tip(.68f,.41f),tip(.90f,.21f),.014f,.024f,glow,Lamp,.006f);
        }

        // Paired luminous vanes grow from the aft camber. Wrap the stripe
        // through both skins and close the narrow edge returns at each end.
        struct Vane {float x,y,lead,trail,half;};
        const Vane fins[]={
            {3.52f,-.43f,-2.63f,-4.48f,.183f},
            {3.88f,.46f,-3.11f,-4.96f,.144f},
            {4.94f,2.37f,-4.08f,-5.77f,.082f},
            {5.08f,2.61f,-4.40f,-5.91f,.073f},
            {5.31f,3.02f,-4.94f,-6.13f,.059f},
            {5.43f,3.20f,-5.17f,-6.23f,.044f}
        };
        auto fin=[&](int i,float chord,float side){
            auto a=fins[i];
            return p(a.x+side*a.half,a.y,glm::mix(a.lead,a.trail,chord));
        };
        for(int j=0;j<5;++j){
            V tint=j==2?pearl:j==4?deep:j==0?alloy:obsidian;
            for(float side:{-1.f,1.f}){
                auto plate=[&](float a,float c,V color,int mat=Enamel){
                    b.quad(fin(j,a,side),fin(j+1,a,side),fin(j+1,c,side),fin(j,c,side),color,mat);
                };
                plate(0,.072f,edge,Metal);
                plate(.072f,.14f,j==2?obsidian:aqua);
                plate(.14f,.751f,tint);
                plate(.751f,.78f,ink,Metal);
                plate(.78f,1,j==0?ink:tint);
            }
            for(float chord:{0.f,1.f})
                b.quad(fin(j,chord,-1),fin(j+1,chord,-1),fin(j+1,chord,1),fin(j,chord,1),j==4?glow:alloy,j==4?Lamp:Metal);
        }
        b.quad(fin(5,0,-1),fin(5,1,-1),fin(5,1,1),fin(5,0,1),glow,Lamp);
        if(detailed){
            // Vesper badge: a descending star and two offset trails in the
            // plane of the outer fin. Keep every facet clear of the hinge.
            auto badge=[&](float u,float v){
                float h=.48f+v;
                auto f=glm::mix(fin(1,0,1),fin(2,0,1),h);
                return p(s*f.x+.009f,f.y,-4.05f+u-1.1f*v);
            };
            for(float t:{-1.f,1.f}){
                b.quad(badge(0,.23f),badge(.292f*t,-.098f),badge(.10f*t,-.047f),badge(0,.055f),pearl,Matte);
                b.tri(badge(.245f*t,-.17f),badge(.043f*t,-.085f),badge(0,-.26f),aqua,Matte);
            }
            for(int j=0;j<3;++j){
                float u=.239f+.073f*j;
                b.quad(badge(u,.05f),badge(u+.033f,.05f),badge(u+.14f,.20f),badge(u+.107f,.20f),edge,Metal);
            }
        }

        // A lozenge-shaped light pod continues through the wing. The bezel,
        // recessed crystal and filaments end on the same local glow plane
        // used by the renderer. The model does not carry any moving parts.
        const V node=Glow(s);
        // Dip under the lateral exhaust, rising to the light at the nose.
        auto podY=[&](float z){return node.y-.2f*(1.f-glm::smoothstep(.96f,2.49f,z));};
        const int facets=detailed?24:12;
        auto pod=[&](float z,float w,float h,int i){
            const float angle=6.2831853f*(float(i%facets)+.5f)/facets;
            return p(4.68f+w*std::cos(angle),podY(z)+h*std::sin(angle),z);
        };
        struct Band {float z,w,h;V color;int mat;};
        const Band rings[]={
            {-5.90f,.096f,.12f,alloy,Metal},{-5.33f,.252f,.225f,ink,Thermal},
            {-4.46f,.302f,.342f,deep,coat},{-4.26f,.306f,.362f,aqua,coat},
            {-1.70f,.385f,.475f,obsidian,coat},{-.48f,.379f,.46f,ink,Metal},
            { .78f,.345f,.406f,obsidian,coat},{ .96f,.337f,.383f,pearl,coat},
            {1.97f,.273f,.263f,obsidian,coat},{2.13f,.258f,.235f,alloy,Metal},
            {2.28f,.225f,.197f,blue,coat},{2.49f,.185f,.151f,ink,Metal},
            {2.56f,.148f,.114f,pearl,coat},{2.53f,.117f,.088f,deep,Metal},
            {2.58f,.085f,.061f,glow,Lamp}
        };
        auto loop=[&](int k,int i){auto& t=rings[k];return pod(t.z,t.w,t.h,i);};
        constexpr int last=sizeof(rings)/sizeof(rings[0])-1;
        for(int i=0;i<facets;++i){
            int k=0;
            for(int j=1;j<=last;++j){
                if(!detailed && j!=2 && j!=4 && j!=7 && j!=9 && j!=12 && j!=last)continue;
                bool highlight=i>=facets/8 && i<facets/4 && j>2 && j<11;
                b.quad(loop(k,i),loop(k,i+1),loop(j,i+1),loop(j,i),
                       highlight?pearl:rings[j].color,highlight?coat:rings[j].mat);
                k=j;
            }
            b.tri(loop(0,i),loop(0,i+1),p(4.68f,podY(-5.92f),-5.92f),blue,Lamp);
            b.tri(loop(last,i),loop(last,i+1),node,glow,Lamp);
        }
        if(detailed){
            // Dorsal stabiliser rails and segmented radiator vanes.
            for(float t:{-1.f,1.f}){
                for(int j=0;j<6;++j){
                    const float z=-1.61f+j*.199f;
                    V a=p(4.68f+t*.126f,-.017f,z),c=p(4.68f+t*.306f,-.167f,z-.092f);
                    b.beam(a,c,.034f,.013f,j==0?aqua:alloy,Metal,.007f);
                }
                const V front=p(4.68f+t*.327f,podY(1.13f),1.13f),rear=p(4.68f+t*.356f,podY(.11f),.11f);
                b.beam(front,rear,.022f,.018f,glow,Lamp,.005f);
            }
        }

        // Armour over the shoulders bridges each engine and the upper
        // pressure deck. The two pairs of vertical jets remain uncovered.
        struct Rail{float z,outer,high,low;};
        const Rail rails[]={
            {-4.55f,2.24f,1.29f,.54f},{-3.37f,2.19f,1.75f,1.01f},
            {-1.96f,2.08f,1.86f,1.08f},{.82f,2.08f,1.88f,.87f},
            {2.81f,2.01f,1.68f,.085f},{3.02f,1.94f,1.51f,.063f},{3.72f,1.72f,.93f,-.01f}
        };
        auto rail=[&](int i,float x,float y){
            auto& r=rails[i];
            // Keep the return buried in the sidewall. Only the cap follows
            // the canted roof and only past the windshield can it taper in.
            const float height=(x==0 && y<1 && r.high>1.12f)
                ?glm::mix(r.low,1.12f,y/.61f):glm::mix(r.low,r.high,y);
            const float inner=r.z>3.02f?1.36f:root-.39f*glm::max(height-1.12f,0.f);
            return p(glm::mix(inner,r.outer,x),height,r.z);
        };
        for(int j=0;j<6;++j){
            auto seam=[&](float x,float y,float u,float v,V col,int mat=Enamel){
                b.quad(rail(j,x,y),rail(j+1,x,y),rail(j+1,u,v),rail(j,u,v),col,mat);
            };
            seam(0,.61f,0,1,ink);
            seam(0,1,.24f,.91f,obsidian);
            seam(.24f,.91f,.38f,.81f,j==2?pearl:alloy);
            seam(.38f,.81f,.42f,.76f,aqua);
            seam(.42f,.76f,.91f,.195f,obsidian);
            seam(.91f,.195f,1,0,alloy,Metal);
            seam(1,0,0,.25f,ink,Thermal);
            seam(0,.25f,0,.61f,ink,Thermal);
        }
        // Flush, swept racing stripes on the forward cabin roof.
        auto paint=[&](float x,float z){return p(x,1.83f,z);};
        b.quad(paint(.13f,2.80f),paint(.55f,.04f),paint(.91f,-.50f),paint(.22f,2.80f),pearl,Matte);
        b.quad(paint(.28f,2.70f),paint(1.01f,-.51f),paint(1.08f,-.51f),paint(.31f,2.70f),aqua,Matte);
    }
}
inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed=true,
                   ShipLandingGear::Parts* movingGear=nullptr){
    AppendAirframe(batch,detailed);
    if(detailed){
        Fleet::Builder b{batch,detailed};
        VesperCabin::Append(b);
    }
    ExplorerMesh::Append(batch,doors,ramp,detailed,true,true,false,FleetArt::Service::Expedition,
                         ExplorerMesh::Airframe::Standard,movingGear);
}
}
