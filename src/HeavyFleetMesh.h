#pragma once
#include "HeavyFleetParts.h"
#include "ExplorerMesh.h"
#include "GrandSalon.h"
#include "PassengerSeats.h"
#include "VehicleBuilder.h"
#include "WayfarerLoft.h"
#include "LongwaveMesh.h"

namespace HeavyFleet {
using Fleet::V;
using Fleet::Builder;
using Fleet::Metal;
using Fleet::Paint;
using Fleet::Light;
inline constexpr V up(0,1,0),ahead(0,0,1);
inline constexpr V basalt(.041f,.071f,.116f),iron(.205f,.259f,.335f),alloy(.555f,.655f,.716f);
inline constexpr V ivory(.88f,.894f,.843f),amber(1.f,.444f,.044f),orange(.902f,.222f,.027f);
inline constexpr V navy(.062f,.143f,.267f),peacock(.025f,.445f,.465f),ice(.23f,1.18f,1.32f);
inline constexpr V onyx(.009f,.012f,.016f),graphite(.048f,.057f,.071f),carbon(.017f,.021f,.028f);
inline constexpr V platinum(.637f,.739f,.785f),cyan(.041f,1.36f,1.84f);
inline constexpr V pearl(.872f,.926f,.984f),lapis(.018f,.179f,.422f),sun(.95f,.498f,.096f);
inline constexpr V candle(1.37f,.849f,.378f),sky(.168f,.486f,.681f);

// Finish the common pressure hull and cabin before fitting the new shells.
// Leave display illumination, glazing, door indicators and jet colors intact.
inline void Finish(Builder& b,size_t first,bool flagship,bool black){
    for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel) || v.material==float(Paint)){
            if(black){
                if(c.x>1.38f*c.y && c.x>.54f)c=platinum;
                else if(c.x>.48f && c.y>.44f && c.z>.42f)c=c.x>.78f?onyx:graphite;
                else if(c.z>c.x*2.f)c=carbon;
            }else if(c.x>.48f && c.y>.44f && c.z>.42f)
                c*=flagship?V(.13f,.246f,.413f):V(.54f,.598f,.624f);
            else if(c.x>1.38f*c.y && c.x>.54f)c=flagship?peacock:amber;
            else if(!flagship && c.z>c.x*2.f && c.z<.33f)c=basalt;
        }else if(black && v.material==float(Metal) && c.x>.9f && c.z<.25f){
            c=platinum;
        }else if(v.material==float(ExplorerMesh::Cabin)){
            if(c.x>.52f && c.y>.43f && c.z>.42f)
                c*=flagship?V(.58f,.79f,.98f):V(1.04f,.91f,.735f);
        }else if(v.material==float(Fleet::Leather) || v.material==GrandDeck::hide || v.material==GrandDeck::cloth){
            c=flagship?V(.056f,.218f,.42f):V(.51f,.143f,.037f);
        }else if(v.material==GrandDeck::brass && c.x>.38f){
            c=flagship?V(.43f,.826f,.877f):amber;
        }
    }
}

// A sealed chine with a recessed band of optical ports. The same
// longitudinal stations also define the rigid contact shapes.
template<size_t N>
inline void Shell(Builder& b,float side,const std::array<Station,N>& hull,bool flagship,bool black=false,bool liner=false){
    const V body=liner?lapis:black?onyx:flagship?navy:orange,mark=liner?sun:black?platinum:flagship?peacock:amber;
    const V trim=liner?pearl:black?graphite:flagship?alloy:ivory,guide=liner?candle:black?cyan:flagship?ice:V(1.22f,.75f,.18f);
    const V frame=black?carbon:iron,shadow=black?onyx:basalt;
    struct Edge {float u,h; V color; int material;};
    const Edge edges[]={
        {.0f,.56f,frame,Metal}, {.07f,.91f,trim,Paint}, {.12f,1,body,Paint},
        {.29f,1,mark,Metal}, {.32f,1,body,Paint}, {.66f,1,shadow,Metal},
        {.67f,.964f,frame,Metal}, {.72f,.964f,shadow,Metal}, {.73f,1,body,Paint},
        {.81f,1,trim,Paint}, {.982f,.79f,frame,Metal}, {1,.73f,shadow,Metal},
        {.967f,.71f,shadow,Fleet::Polished}, {.967f,.51f,guide,Light},
        {.995f,.50f,black?graphite:mark,Paint}, {1,.40f,frame,Metal}, {.88f,.095f,shadow,Metal},
        {.62f,0,frame,Metal}, {.22f,0,shadow,Metal}, {.016f,.28f,black?carbon:mark,Paint}
    };
    constexpr size_t count=std::size(edges);
    struct StripNormals {V first,second;};
    std::array<StripNormals,count> previous{},normals{};
    std::array<V,count> last{},ring{},tangent{};
    const size_t slices=b.detail?6:3;
    const size_t steps=(N-1)*slices;
    for(size_t step=0;step<=steps;++step){
        const size_t i=step?(step-1)/slices+1:1;
        const float t=float(step-(i-1)*slices)/slices;
        const auto sample=[&](auto field){return Wayfarer::SampleLoft(hull,i-1,t,field);};
        const auto inner=sample(&Station::inner),outer=sample(&Station::outer);
        const auto low=sample(&Station::low),high=sample(&Station::high);
        const float z=glm::mix(hull[i-1].z,hull[i].z,t);
        const float span=(hull[i].z-hull[i-1].z)/slices;
        auto point=[&](float u,float y){
            return V(side*glm::mix(inner.value,outer.value,u),glm::mix(low.value,high.value,y),z);
        };
        for(size_t k=0;k<count;++k){
            const auto& e=edges[k];
            ring[k]=point(e.u,e.h);
            tangent[k]={side*glm::mix(inner.dz,outer.dz,e.u),glm::mix(low.dz,high.dz,e.h),1.f};
        }
        for(size_t k=0;k<count;++k){
            const size_t j=(k+1)%count;
            // Share the loft normals fore and aft. Each strip owns its two
            // sides so the port recess, armour bevel and vents keep their lips.
            const V across=ring[j]-ring[k];
            normals[k]={side*glm::normalize(glm::cross(tangent[k],across)),
                        side*glm::normalize(glm::cross(tangent[j],across))};
            if(!step || step==steps){
                const V centre=point(.5f,.51f);
                if((side>0)==(step==0))b.tri(centre,ring[k],ring[j],frame,Metal);
                else b.tri(centre,ring[j],ring[k],frame,Metal);
            }
            if(!step)continue;
            auto panel=[&](float lo,float hi,V color,int material){
                // Split paint and lamps on the same surface as the plating.
                auto emit=[&](size_t index,float u){
                    const V n=index==k?glm::mix(previous[k].first,normals[k].first,u):
                                       glm::mix(previous[k].second,normals[k].second,u);
                    b.vertex(glm::mix(last[index],ring[index],u),glm::normalize(n),color,material);
                };
                const float start=side>0?lo:hi,end=side>0?hi:lo;
                emit(k,start);emit(k,end);emit(j,end);
                emit(k,start);emit(j,end);emit(j,start);
            };
            const auto& edge=edges[k];
            if(b.detail && edge.material==Fleet::Polished){
                const int n=glm::max(1,int(span/1.75f+.5f));
                for(int u=0;u<n;++u){
                    const bool lit=(u+3*step)%7<2;
                    panel(float(u)/n,(u+.86f)/n,lit?guide*.57f:shadow,lit?Light:Fleet::Polished);
                    panel((u+.86f)/n,float(u+1)/n,frame,Metal);
                }
            }else if(edge.h==1 && edge.u<.66f && i%3==1 && (step-1)%slices==0){
                // A continuous transverse paint band across the armour.
                const float width=.104f*slices,end=width+(black?.015f:.045f)*slices;
                panel(0,width,trim,Paint);
                panel(width,end,mark,Paint);
                panel(end,1,edge.color,edge.material);
            }else panel(0,1,edge.color,edge.material);
        }
        // Vented heat sinks in the depressed channel on each long vane.
        if(step && flagship && hull[i].z-hull[i-1].z>=8.f){
            const int n=b.detail?glm::max(1,int(span*.74f+.5f)):1;
            for(int j=0;j<n;++j){
                const float t=(j+.5f)/n;
                const V a=glm::mix(last[6],ring[6],t),c=glm::mix(last[7],ring[7],t);
                const bool lit=(step+j)%7==0;
                b.beam(a+up*.07f,c+up*.07f,.206f,.124f,lit?guide:shadow,lit?Light:Metal);
            }
        }
        last=ring;
        previous=normals;
    }
}

inline void RecoveryBoom(Builder& b,float s){
    Shell(b,s,booms,false);
    // Recessed capstan above each fork, surrounded by a service ring.
    const V hub(s*16.75f,4.8f,18);
    const int facets=b.detail?36:12;
    b.cone(hub-up*.8f,hub+up*.55f,4.76f,4.48f,iron,Metal,facets);
    b.tube(hub+up*.54f,hub+up*.66f,4.17f,basalt,Metal,facets);
    b.ring(hub+up*.63f,up,4.26f,.138f,ivory,Paint);
    b.tube(hub+up*.65f,hub+up*.96f,2.41f,alloy,Metal,facets);
    b.cone(hub+up*.95f,hub+up*1.47f,2.07f,1.65f,amber,Paint,facets);
    b.tube(hub+up*1.46f,hub+up*1.53f,1.18f,basalt,Metal,facets);
    if(b.detail){
        for(int i=0;i<24;++i){
            const auto d=Builder::circle(i,24);
            const V p(d.x,0,d.y);
            b.beam(hub+up*.7f+p*2.62f,hub+up*.7f+p*3.84f,.144f,.081f,i%6?iron:ivory,Metal);
        }
        for(int i=-2;i<=2;++i)
            b.box({16.5f*s+i*1.38f,3.316f,30.54f},{.511f,.126f,.335f},basalt,Metal,.06f);
    }
    // The rails bridge the existing side outlets without covering their
    // mouths. Four saddles retain three sealed external equipment pods.
    for(float z:{-41.f,-30.f,-19.f,-8.f}){
        b.beam({s*21.f,5.3f,z},{s*30.f,6.f,z},1.05f,1.2f,iron,Metal,.33f);
        b.beam({s*21.f,6.38f,z},{s*30.f,7.08f,z},.74f,.22f,amber,Paint,.09f);
        b.box({s*33.f,4.61f,z},{3.93f,5.65f,.65f},basalt,Metal,.48f);
        b.box({s*33.f,4.61f,z},{4.f,5.71f,.32f},amber,Paint,.22f);
    }
    // Recessed inspection plates and chevrons protect both end saddles.
    for(float d:{-1.f,1.f}){
        const V p(33.f*s,4.61f,d>0?-8.f:-41.f),n=d*ahead;
        b.box(p+n*.72f,{3.32f,5.04f,.15f},iron,Metal,.11f);
        b.box(p+n*.87f,{2.53f,3.23f,.09f},basalt,Metal,.076f);
        for(float k:{-1.f,1.f}){
            b.box(p+up*(4.24f*k)+n*.891f,{2.79f,.33f,.075f},orange,Paint);
            b.box(p+V(k*2.88f,0,0)+n*.89f,{.085f,3.28f,.052f},ivory,Light);
            for(int j=-1;j<=1;++j){
                const V a=p+up*(j*1.53f+.56f)+n*.99f;
                b.beam(a,a+V(2.24f*k,-1.14f,0),.069f,.196f,amber,Paint);
            }
        }
    }
    for(float z:{-35.5f,-24.5f,-13.5f}){
        const V p(s*33.f,4.52f,z);
        b.tube(p-up*4.48f,p+up*4.43f,3.72f,ivory,Paint,facets);
        b.cone(p+up*4.42f,p+up*5.54f,3.72f,2.15f,iron,Metal,facets);
        b.cone(p-up*5.5f,p-up*4.47f,2.61f,3.72f,iron,Metal,facets);
        b.tube(p+up*5.52f,p+up*5.68f,1.62f,amber,Paint,facets);
        b.tube(p+up*5.67f,p+up*5.77f,1.1f,basalt,Metal,facets);
        for(float y:{-3.63f,0.f,3.63f}){
            b.tube(p+up*(y-.45f),p+up*(y+.45f),3.82f,y==0?orange:iron,Paint,facets);
        }
        if(!b.detail)continue;
        for(float side:{-1.f,1.f}){
            const V a=p+ahead*4.11f*side;
            b.tube(a-up*4.3f,a+up*5.17f,.25f,alloy,Metal,8);
            b.beam(a+up*5.17f,p+ahead*side*1.42f+up*5.69f,.22f,.22f,iron,Metal);
        }
    }
}

inline void Gantry(Builder& b){
    const V crown(0,14.32f,-36);
    b.box(crown,{16.74f,1.12f,6.21f},orange,Paint,.81f);
    b.box(crown+up*1.04f,{12.64f,.2f,4.64f},basalt,Metal,.17f);
    for(float s:{-1.f,1.f}){
        const V end(s*15.84f,0,-36);
        b.box(end+up*10.82f,{1.42f,3.27f,6.15f},iron,Metal,.85f);
        b.box(end+up*14.21f,{1.85f,1.62f,6.18f},amber,Paint,.89f);
        for(float z:{-4.57f,0.f,4.57f}){
            b.beam(end+V(s*1.68f,8.05f,z),end+V(s*1.45f,13.52f,z),.346f,.53f,orange,Paint);
        }
        for(float d:{-1.f,1.f}){
            b.box(crown+V(s*6.72f,0,d*6.19f),{6.13f,.55f,.093f},basalt,Metal);
            b.box(crown+V(s*6.72f,0,d*6.28f),{5.92f,.083f,.03f},ivory,Light);
        }
        if(b.detail)for(int i=0;i<14;++i){
            const V p=crown+V(s*(i*.88f+.7f),1.26f,0);
            b.beam(p+ahead*4.1f,p-ahead*4.1f,.246f,.134f,iron,Metal,.076f);
        }
    }
}

inline void Array(Builder& b,bool black){
    const V hub(0,13.31f,-36);
    const int n=b.detail?64:24;
    b.cone(hub-up*4.f,hub,9.47f,8.67f,black?onyx:navy,Paint,n);
    b.tube(hub-up*.53f,hub+up*.07f,8.99f,black?graphite:alloy,Metal,n);
    b.tube(hub+up*.06f,hub+up*.28f,8.56f,black?carbon:basalt,Metal,n);
    b.ring(hub+up*.36f,up,7.96f,.122f,black?cyan:ice,Light);
    b.oval(hub+up*.18f,{4.46f,3.03f,4.46f},black?graphite:peacock,Fleet::Polished);
    b.ring(hub+up*.47f,up,4.65f,.26f,alloy,Metal);
    for(int i=0;i<(b.detail?40:10);++i){
        const auto d=Builder::circle(i,b.detail?40:10);
        const V p(d.x,0,d.y);
        b.beam(hub+up*.37f+p*5.02f,hub+up*.55f+p*7.45f,.21f,.142f,
               i%5?iron:black?cyan:ice,i%5?Metal:Light);
    }
}

// A gold sun over a blue horizon, repeated in the hangar and above each
// pair of reservable berths. The centre and spokes sit on the same plane.
inline void Sunburst(Builder& b,V p,float r){
    const V right(1,0,0);
    b.tube(p,p-ahead*(r*.025f),r*.32f,sun,GrandDeck::brass,b.detail?24:10);
    for(int i=0;i<12;++i){
        const V ray=Builder::circle(i,12);
        b.beam(p+r*.408f*ray,p+r*(i%2?.652f:.835f)*ray,r*.036f,r*.017f,candle,Light);
    }
    b.beam(p-r*(right+.90f*up),p+r*(right-.90f*up),r*.015f,r*.028f,sky,Paint);
}

// A continuous curved dorsal fairing joins the two nacelles above the
// hangar. The same parabola defines the contact slices in ExtraBoxes.
inline void Crown(Builder& b){
    const int count=crownSteps*(b.detail?6:2);
    struct Edge {float z,h;V color;int finish;};
    const Edge profile[]={
        {-4.40f,-.09f,lapis,Paint},{-4.24f,.79f,pearl,Paint},{-3.28f,1.24f,sun,Metal},
        {-2.85f,1.33f,lapis,Paint},{0,1.5f,lapis,Paint},{2.85f,1.33f,sun,Metal},
        {3.28f,1.24f,pearl,Paint},{4.24f,.79f,lapis,Paint},{4.4f,-.09f,iron,Metal},
        {4.16f,-.75f,basalt,Metal},{2.72f,-1.27f,candle,Light},{2.51f,-1.31f,navy,Metal},
        {-2.51f,-1.31f,candle,Light},{-2.72f,-1.27f,basalt,Metal},{-4.16f,-.75f,iron,Metal}
    };
    for(int i=-count;i<count;++i){
        auto pt=[&](int n,int k){
            const float x=30.f*n/count;
            const auto& e=profile[k];
            return V(x,CrownY(x)+e.h,-33.f+e.z);
        };
        for(int k=0;k<int(std::size(profile));++k){
            const int j=(k+1)%std::size(profile);
            const auto& e=profile[k];
            b.quad(pt(i,k),pt(i,j),pt(i+1,j),pt(i+1,k),e.color,e.finish);
        }
    }
}

inline void DrivePod(Builder& b,float side){
    const V hub(33.f*side,9.5f,-56.38f);
    const int facets=b.detail?40:16;
    b.cone(hub,hub+ahead*7.8f,5.34f,5.49f,lapis,Paint,facets);
    b.cone(hub+ahead*7.8f,hub+ahead*16.f,5.49f,4.66f,pearl,Paint,facets);
    b.tube(hub+ahead*6.68f,hub+ahead*7.63f,5.5f,sun,Metal,facets);
    b.tube(hub-ahead*.037f,hub,5.03f,basalt,Metal,facets);
    b.ring(hub,-ahead,5.09f,.332f,pearl,Paint);
    b.ring(hub,-ahead,4.69f,.078f,candle,Light);
    for(int i=0;i<3;++i){
        const auto a=Builder::circle(i,3);
        const V c=hub+V(a.y,a.x,0)*2.39f-ahead*.08f;
        b.cone(c-ahead*.45f,c,1.92f,2.f,iron,Metal,facets);
        b.ring(c-ahead*.448f,-ahead,1.78f,.104f,sun,Metal);
        b.tube(c-ahead*.475f,c-ahead*.448f,1.61f,basalt,Metal,facets);
        b.ring(c-ahead*.48f,-ahead,1.33f,.034f,ice,Light);
        b.ring(c-ahead*.49f,-ahead,.91f,.075f,sky,Light);
    }
    const V badge(side*11,4.02f,-11.038f);
    b.tube(badge-ahead*.063f,badge,2.38f,lapis,Paint,facets);
    b.ring(badge-ahead*.063f,-ahead,2.28f,.055f,sun,Metal);
    Sunburst(b,badge-ahead*.132f,1.86f);
}

inline void PromenadeSuite(Builder& b,int index,float side){
    using namespace Wayfarer::Promenade;
    const V right(side,0,0);
    const V table(seatX*side,8.2f,Centre(index));
    // A suspended halo frames each booth. Its lowest edge is 2.64 m
    // above the deck, with no post in either boarding aisle.
    const V pendant=table+up*2.75f;
    for(float s:{-1.f,1.f}){
        const V p=pendant+right*(s*.73f);
        b.tube(p,p+up*.71f,.022f,sun,GrandDeck::brass,6);
    }
    b.ring(pendant,up,.738f,.065f,sun,GrandDeck::brass);
    b.ring(pendant-up*.064f,up,.738f,.034f,candle,Light);
    b.ring(pendant+up*.108f,up,.934f,.029f,pearl,Metal);
    // Two high-backed window seats share the aft bench. A reading rail
    // and a sunk solar crest mark the forward-facing cushions.
    const V crest=table-ahead*2.078f+up*1.11f;
    b.box(crest,{.391f,.316f,.064f},lapis,GrandDeck::hide,.059f);
    if(b.detail)Sunburst(b,crest-ahead*.081f,.264f);
    for(int k=0;k<2;++k){
        const int id=PassengerSeats::firstPromenade+4*index+(side>0?1:0)+2*k;
        const V origin=PassengerSeats::Origin(id,true);
        const V back=origin+up*1.17f-ahead*.371f;
        b.box(back,{.446f,.268f,.105f},lapis,GrandDeck::hide,.09f);
        b.box(back+ahead*.064f+up*.065f,{.359f,.19f,.104f},pearl,GrandDeck::cloth,.086f);
        b.box(back+up*.262f,{.326f,.014f,.081f},sun,GrandDeck::brass);
        b.box(back-ahead*.114f,{.316f,.068f,.012f},navy,Fleet::Polished);
        b.box(back-ahead*.128f,{.254f,.011f,.004f},ice,Light);
    }
    if(!b.detail)return;
    const V vase=table+up*.576f+((index==2 || index==3)?V(.825f*side,0,.3f):right*.53f);
    b.cone(vase,vase+up*.21f,.085f,.119f,pearl,GrandDeck::stone,12);
    b.cone(vase+up*.21f,vase+up*.305f,.119f,.045f,sun,GrandDeck::brass,12);
    for(int i=0;i<5;++i){
        const V a=Builder::circle(i,5);
        const V end=vase+up*(.538f+.092f*a.y)+right*(.102f*a.x)+ahead*(.087f*a.y);
        b.beam(vase+up*.298f,end,.007f,.007f,peacock,Paint);
        b.tube(end,end+up*.062f,.045f,i%2?pearl:sun,GrandDeck::cloth,6);
    }
}

inline void Solstice(Builder& b,size_t first){
    // Pearl laminate and blue leather keep the passenger decks light.
    // Retain instrument colours, warning lamps and transparent materials.
    for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel) || v.material==float(Paint)){
            if(c.x>.5f && c.y>.45f && c.z>.42f)c=pearl;
            else if(c.x>1.35f*c.y && c.x>.48f)c=sun;
            else if(c.z>c.x*1.6f)c=lapis;
        }else if(v.material==GrandDeck::hide || v.material==float(Fleet::Leather)){
            c=c.x>.62f?pearl:c.y>.21f?sky:lapis;
        }else if(v.material==GrandDeck::brass && c.x>.35f)c=sun;
        else if(v.material==GrandDeck::oak && c.x>.22f && c.y<c.x*.75f)c*=V(1.22f,1.64f,2.06f);
        else if(v.material==GrandDeck::stone && c.x>.59f)c=pearl;
        else if(v.material==GrandDeck::cloth && c.z>c.x*1.5f)c=lapis;
    }
    Crown(b);
    for(float side:{-1.f,1.f}){
        Shell(b,side,arcs,false,false,true);
        Shell(b,side,prows,false,false,true);
        DrivePod(b,side);
        for(int i=0;i<Wayfarer::Promenade::bays;++i)PromenadeSuite(b,i,side);
    }
}

namespace Halcyon {
inline constexpr V patina(.018f,.182f,.173f),opal(.016f,.031f,.056f),plum(.121f,.045f,.143f);
inline constexpr V copper(.794f,.309f,.139f),glow(.42f,1.38f,1.11f),linen(.953f,.815f,.647f);

// A continuous lenticular section lets the highlight roll around the two
// flying arches. The stations are also used by the damage and contact tests.
inline void Foil(Builder& b,float side){
    const int n=b.detail?48:24,sub=b.detail?6:2;
    const int steps=int(halcyonFoils.size()-1)*sub;
    auto frame=[&](int k){
        const size_t i=size_t(k?((k-1)/sub):0);
        const float t=float(k-int(i)*sub)/sub;
        auto loft=[&](auto field){return Wayfarer::Loft(halcyonFoils,i,t,field);};
        return Station{glm::mix(halcyonFoils[i].z,halcyonFoils[i+1].z,t),
            loft(&Station::inner),loft(&Station::outer),loft(&Station::low),loft(&Station::high)};
    };
    auto point=[&](Station f,V q){
        return V(side*glm::mix(f.inner,f.outer,.5f+.5f*q.x),glm::mix(f.low,f.high,.5f+.5f*q.y),f.z);
    };
    struct Sample {V p,normal,color;};
    std::array<Sample,48> a{},c{};
    for(int k=0;k<=steps;++k){
        const auto f=frame(k),prev=frame(std::max(0,k-1)),next=frame(std::min(steps,k+1));
        for(int j=0;j<n;++j){
            const V q=Builder::circle(j,n);
            const V tangent(-side*q.y*(f.outer-f.inner),q.x*(f.high-f.low),0);
            const V normal=side*glm::normalize(glm::cross(tangent,point(next,q)-point(prev,q)));
            const float phase=.5f+.5f*std::sin(.035f*f.z+q.y*3.f+q.x);
            c[j]={point(f,q),normal,glm::mix(opal,glm::mix(plum,patina,phase),.29f+.57f*q.y*q.y)};
        }
        for(int j=0;j<n;++j){
            const int l=(j+1)%n;
            if(k==0 || k==steps){
                const bool reverse=(side>0)==(k==0);
                b.tri(point(f,V(0)),c[reverse?l:j].p,c[reverse?j:l].p,copper,Metal);
            }
            if(!k)continue;
            // Inlaid conductors track both lips of each blade with only
            // short lit segments along the inner return.
            const bool line=j==n/24 || (j==n/2-1 && k%7<3);
            const bool rail=j==n/6 || j==n*3/8 || j==n*5/6;
            const bool seam=k%(4*sub)==0 && b.detail && j>n/6 && j<n*3/8;
            auto emit=[&](const Sample& v){
                b.vertex(v.p,v.normal,line?glow:rail?copper:seam?graphite:v.color,
                         line?Light:rail?Metal:Fleet::Polished);
            };
            auto triangle=[&](const Sample& u,const Sample& v,const Sample& w){
                emit(u);emit(side>0?v:w);emit(side>0?w:v);
            };
            triangle(a[j],a[l],c[l]);triangle(a[j],c[l],c[j]);
        }
        a=c;
    }
}

inline void Propulsion(Builder& b,float s){
    const V hub(38.f*s,10,-56);
    const int n=b.detail?40:16;
    b.cone(hub,hub+ahead*7.f,5.14f,5.49f,opal,Paint,n);
    b.cone(hub+ahead*7.f,hub+ahead*16.f,5.49f,4.46f,patina,Metal,n);
    b.ring(hub,-ahead,5.08f,.31f,copper,Metal);
    b.ring(hub,-ahead,4.51f,.088f,glow,Light);
    b.ring(hub,-ahead,2.88f,.17f,graphite,Metal);
    b.ring(hub,-ahead,2.58f,.071f,glow,Light);
    if(b.detail)for(int i=0;i<16;++i){
        const V q=Builder::circle(i,16);
        b.beam(hub+q*3.f-ahead*.05f,hub+q*4.23f-ahead*.05f,.096f,.044f,copper,Metal);
    }
    const V p(49*s,5,32);
    b.box(p,{11,1.83f,2.92f},opal,Paint,1.24f);
    b.box(p+up*1.81f,{10.97f,.079f,.65f},copper,Metal,.07f);
    b.box(p+up*1.899f,{10.89f,.022f,.103f},glow,Light);
}

inline void Cabin(Builder& b,float side){
    // Twin crescents on the bay bulkhead and matching copper pendants
    // above the conversation tables. No posts on the walkways.
    const V badge(side*11,4.12f,-11.034f);
    b.tube(badge-ahead*.08f,badge,2.25f,opal,Paint,b.detail?48:16);
    const V face=badge-ahead*.13f;
    b.ring(face,-ahead,2.12f,.052f,copper,Metal);
    for(float s:{-1.f,1.f}){
        auto arc=[&](float t){return face+V(s*(.23f+1.04f*std::cos(t*1.56f)),1.58f*t,0);};
        const int n=b.detail?20:8;
        for(int i=0;i<n;++i)
            b.beam(arc(2.f*i/n-1.f),arc(2.f*(i+1)/n-1.f),.046f,.059f,s>0?glow:copper,s>0?Light:Metal);
    }
    for(int i=0;i<Wayfarer::Promenade::bays;++i){
        const V p(side*Wayfarer::Promenade::seatX,11.04f,Wayfarer::Promenade::Centre(i));
        b.tube(p,p+up*.62f,.036f,copper,Metal,8);
        b.cone(p,p+up*.23f,.58f,.07f,patina,Fleet::Polished,b.detail?28:12);
        b.ring(p,up,.59f,.039f,copper,Metal);
        b.ring(p-up*.026f,up,.52f,.023f,candle,Light);
        if(b.detail)b.ring(p-up*.012f,up,.33f,.021f,linen,Light);
    }
}

inline void Fit(Builder& b,size_t first){
    for(size_t i=first;i<b.vertices.size();++i){
        auto& v=b.vertices[i];
        auto& c=v.color;
        if(v.material==float(ExplorerMesh::Enamel) || v.material==float(Paint)){
            if(c.x>.48f && c.y>.44f && c.z>.42f)c=glm::mix(opal,patina,.31f*std::abs(v.normal.x));
            else if(c.x>1.38f*c.y && c.x>.54f)c=copper;
            else if(c.z>2.f*c.x)c=plum;
        }else if(v.material==GrandDeck::brass && c.x>.35f)c=copper;
        else if(v.material==GrandDeck::hide || v.material==float(Fleet::Leather))c=c.x>.52f?linen:patina;
        else if(v.material==GrandDeck::cloth && c.z>c.x*1.4f)c=plum;
        else if(v.material==GrandDeck::oak && c.x>.21f)c*=V(.69f,.48f,.45f);
        else if(v.material==GrandDeck::stone && c.x>.59f)c=linen;
    }
    for(float s:{-1.f,1.f}){Foil(b,s);Propulsion(b,s);Cabin(b,s);}
}
}

inline void Build(Builder& b,unsigned variant,size_t first){
    if(variant==Multiplayer::LongwaveHull){LongwaveMesh::Append(b,first);return;}
    if(variant==Multiplayer::HalcyonHull){Halcyon::Fit(b,first);return;}
    if(variant==Multiplayer::SolsticeHull){Solstice(b,first);return;}
    const bool flagship=Multiplayer::ZenithVariant(variant);
    const bool black=variant==Multiplayer::ZenithOnyxHull;
    if(!flagship && variant!=Multiplayer::BreakwaterHull)return;
    Finish(b,first,flagship,black);
    if(flagship)Array(b,black);
    else Gantry(b);
    for(float s:{-1.f,1.f}){
        if(flagship){
            Shell(b,s,vanes,true,black);
            Shell(b,s,lances,true,black);
        }else RecoveryBoom(b,s);
        // Raised ship insignia on the forward hangar bulkhead. The crew
        // passage and the full parking envelope remain unobstructed.
        const V badge(s*11.f,4.12f,-11.028f);
        b.box(badge,{2.51f,2.22f,.048f},basalt,Metal,.048f);
        const V centre=badge-ahead*.065f;
        if(flagship){
            b.ring(centre,-ahead,1.54f,.071f,ice,Light);
            for(int i=0;i<8;++i){
                const V d=Builder::circle(i,8);
                b.beam(centre+d*.54f,centre+d*(i%2?1.23f:1.91f),.085f,.059f,alloy,Metal);
            }
        }else{
            for(float d:{-1.f,1.f})for(int i=-1;i<=1;++i){
                const auto p=centre+up*(.47f+i*1.03f);
                b.beam(p,p+V(d*1.72f,-.96f,0),.092f,.17f,i?amber:ivory,Paint);
            }
        }
    }
}
}
