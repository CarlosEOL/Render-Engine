#pragma once
#include "AstronautMesh.h"
#include "ExplorerCabin.h"
#include "ShipLandingGear.h"
#include "FleetArt.h"
#include "ExplorerNozzles.h"
#include "ExplorerSeats.h"
#include "LuxuryLayout.h"
#include <array>
#include <cmath>
#include <initializer_list>
#include <iterator>

namespace ExplorerMesh {
// These finish IDs are read by the shared suit/vehicle shader in Astronaut.cpp.
enum Finish { Cabin=6, Enamel=9, Thermal=10, Windscreen=11 };
enum class Airframe { Standard, Ranger, Endurance, CarrierDeck };

// Sweep a stepped seal around the crown and both jambs. The 120 mm inner
// radius clears the corner of the passage at (0.94,1.12) on both LODs.
template<class Face>
inline void PressureFrame(Face& face,bool detailed,glm::vec3 ceramic){
    using V=glm::vec3;
    using namespace AstronautMesh;
    const V gasket(.016f,.027f,.045f),graphite(.064f,.088f,.13f),steel(.33f,.41f,.51f);
    const V signal(.95f,.29f,.04f),strip(.43f,.82f,1.05f);
    struct Step {float radius,depth;V tint;};
    const Step profile[]={
        {.120f,0,gasket},{.124f,.014f,steel},{.137f,.018f,graphite},
        {.149f,.018f,gasket},{.157f,.010f,gasket},{.166f,.010f,steel},
        {.179f,.034f,graphite},{.213f,.034f,steel},{.221f,.043f,signal},
        {.228f,.043f,ceramic},{.238f,.055f,ceramic},{.27f,.055f,steel},
        {.280f,.047f,graphite},{.280f,0,graphite}
    };
    const Step distant[]={{.120f,0,gasket},{.15f,.026f,graphite},{.215f,.026f,ceramic},
                          {.255f,.051f,ceramic},{.28f,0,graphite}};
    const auto steps=detailed?profile:distant;
    const int count=detailed?int(std::size(profile)):int(std::size(distant));
    const int arcs=detailed?8:2;
    for(float s:{-1.f,1.f})for(float n:{-1.f,1.f}){
        const bool inside=n>0;
        if(inside && !detailed)continue;
        const float base=inside?-4.655f:-4.900f;
        auto surface=[&](V a,V b,V c,V d,V tint,int mat=Cabin){
            if(s*n>0)face(a,b,c,d,tint,mat);else face(d,c,b,a,tint,mat);
        };
        auto point=[&](Step p,int i){
            const float z=!inside && p.depth==0?-4.89f:base+n*p.depth*(inside?.12f:1.f);
            if(i==0)return V(s*(.86f+p.radius),-1.02f,z);
            if(i==1)return V(s*(.86f+p.radius),-.285f,z);
            if(i==2)return V(s*(.86f+p.radius),.535f,z);
            if(i==arcs+4)return V(0,1.04f+p.radius,z);
            const float a=(i-3)*1.57079633f/arcs;
            return V(s*(.86f+p.radius*std::cos(a)),1.04f+p.radius*std::sin(a),z);
        };
        for(int j=1;j<count;++j){
            const auto a=steps[j-1],b=steps[j];
            for(int i=0;i<arcs+4;++i){
                if(inside && i==1)continue; // Flat instrument bay.
                surface(point(a,i),point(b,i),point(b,i+1),point(a,i+1),a.tint);
            }
        }
        if(!detailed)continue;
        // Flush ice-blue locator strips in the recessed graphite band.
        const float z=base+n*(inside?.005f:.035f);
        for(float y:{-.878f,.71f}){
            const float x=1.056f*s;
            surface({x-.009f*s,y,z},{x+.009f*s,y,z},{x+.009f*s,y+.163f,z},
                    {x-.009f*s,y+.163f,z},strip,Lamp);
        }
        surface({.014f*s,1.226f,z},{.43f*s,1.226f,z},{.43f*s,1.246f,z},
                {.014f*s,1.246f,z},strip,Lamp);
    }
}

// Both faces of every leaf get the same topology. The slim dark inserts
// and stamped ceramic skins fit inside the original 42 mm track envelope.
template<class Face>
inline void PressureSkin(Face& face,float s,float start,float z,glm::vec3 ceramic,
                         glm::vec3 steel,glm::vec3 stripe){
    using V=glm::vec3;
    using P=glm::vec2;
    using namespace AstronautMesh;
    const V gasket(.017f,.027f,.046f);
    const bool outer=start>0;
    for(float n:{-1.f,1.f}){
        auto at=[&](P p,float depth){return V(s*(start+p.x),p.y,z+n*depth);};
        auto quad=[&](V a,V b,V c,V d,V tint,int mat=Cabin){
            if(s*n>0)face(a,b,c,d,tint,mat);else face(d,c,b,a,tint,mat);
        };
        auto line=[&](P a,P b,float width,V tint,int mat=Cabin){
            const P v=glm::normalize(P(a.y-b.y,b.x-a.x))*(width*.5f);
            quad(at(a-v,.0205f),at(b-v,.0205f),at(b+v,.0205f),at(a+v,.0205f),tint,mat);
        };
        // A bevel surrounds the eight-sided skin; use the same loops for
        // the inset and its reflection-catching inner lip.
        auto plate=[&](P low,P high,float cut,float inset,float base,float height,V rim,V tint,int mat){
            auto corners=[&](float pad){
                const auto a=low+pad,b=high-pad;
                const float c=cut-.5f*pad;
                return std::array<P,8>{{{a.x+c,a.y},{b.x-c,a.y},{b.x,a.y+c},{b.x,b.y-c},
                                        {b.x-c,b.y},{a.x+c,b.y},{a.x,b.y-c},{a.x,a.y+c}}};
            };
            const auto a=corners(0),b=corners(inset);
            for(int i=0;i<8;++i){
                const int j=(i+1)%8;
                quad(at(a[i],base),at(a[j],base),at(b[j],height),at(b[i],height),rim);
            }
            for(int i=0;i<3;++i)
                quad(at(b[0],height),at(b[i*2+1],height),at(b[i*2+2],height),at(b[i*2+3],height),tint,mat);
        };
        plate({.008f,-.998f},{.472f,1.097f},outer?.103f:.056f,.014f,.012f,.017f,steel,ceramic,Cabin);
        const float x=outer?.331f:.138f;
        plate({x-.06f,.034f},{x+.06f,.51f},.024f,.012f,.017f,.019f,steel,gasket,Cabin);
        plate({x-.043f,.052f},{x+.043f,.492f},.014f,.006f,.019f,.020f,gasket,
              outer?steel:V(.024f,.104f,.155f),outer?Cabin:Visor);
        line({x-.029f,.457f},{x+.029f,.457f},.008f,V(.33f,.78f,.94f),Lamp);
        const float u=outer?.427f:.053f;
        line({u,-.56f},{u,.55f},.007f,stripe);
        for(float y:{-.589f,.579f}){
            const float d=outer?-.022f:.022f;
            for(float sign:{-1.f,1.f})line({u,y},{u+d,y+sign*.015f},.006f,gasket);
        }
        line({.104f,-.79f},{.376f,-.79f},.009f,steel);
        for(int j=0;j<5;++j){
            const float t=.145f+j*.044f;
            line({t,-.86f},{t+.017f,-.824f},.018f,stripe);
        }
    }
}
// Static sections run from the engine deck (-Z) to the bow (+Z), in metres.
// Bake each level into the shared suit buffer once. The distant exterior
// keeps the same moving ranges but strips out the walkable cabin fittings.
inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed=true,
                   bool fighter=false,bool passengerSeats=true,bool suite=false,
                   FleetArt::Service tier=FleetArt::Service::Expedition,Airframe airframe=Airframe::Standard,
                   ShipLandingGear::Parts* movingGear=nullptr){
    const bool hasSeats=!fighter && passengerSeats && !suite;
    using namespace AstronautMesh;
    using V=glm::vec3;
    const bool nocturne=tier==FleetArt::Service::Nocturne;
    const V ivory=suite?(nocturne?V(.052,.075,.108):V(.888,.847,.752)):
                  fighter?V(.065,.086,.126):V(.84,.87,.9);
    const V titanium(.31,.37,.45),carbon(.038,.057,.085);
    const V orange=fighter?V(.028,.62,.79):V(.95,.21,.038);
    const V glass(.025,.18,.26),ice(.3,.8,1);
    auto face=[&](V a,V b,V c,V d,V tint,int material=Metal){
        auto n=glm::normalize(glm::cross(b-a,c-a));
        for(auto p:{a,b,c,c,d,a})batch.push_back({p,n,tint,0,float(material)});
    };
    auto pod=[&](V a,V b,float rx,float ry,float bx,float by,V tint,int sides=12,int material=Metal){
        auto point=[&](V center,float w,float h,int j){
            float angle=(j+.5f)*6.2831853f/sides;
            return center+V(w*std::cos(angle),h*std::sin(angle),0);
        };
        for(int j=0;j<sides;++j){
            const V p=point(a,rx,ry,j),q=point(a,rx,ry,j+1);
            if(bx==0 && by==0){
                const V n=glm::normalize(glm::cross(q-p,b-p));
                for(auto v:{p,q,b})batch.push_back({v,n,tint,0,float(material)});
            }else if(sides>=12 && rx==ry && bx==by && a.z!=b.z){
                // Analytic cone normals keep highlights continuous around
                // each machined cylinder, while shoulder joins stay crisp.
                auto normal=[&](V radial){
                    return glm::normalize(V(radial.x,radial.y,(rx-bx)/(b.z-a.z)));
                };
                // Aft-running rings need the opposite winding. Otherwise the
                // outside of a nacelle shades as the back of its smooth shell.
                const bool aft=b.z<a.z;
                const auto u=aft?q:p,v=aft?p:q;
                const auto endV=point(b,bx,by,j+!aft),endU=point(b,bx,by,j+aft);
                const auto n=normal((u-a)/rx),m=normal((v-a)/rx);
                for(auto vtx:{Vertex{u,n,tint,0,float(material)},Vertex{v,m,tint,0,float(material)},
                            Vertex{endV,m,tint,0,float(material)},Vertex{endV,m,tint,0,float(material)},
                            Vertex{endU,n,tint,0,float(material)},Vertex{u,n,tint,0,float(material)}})
                    batch.push_back(vtx);
            }else face(p,q,point(b,bx,by,j+1),point(b,bx,by,j),tint,material);
        }
    };
    // Walkable pressure shell. The stern hatch is a real opening.
    auto box=[&](V center,V half,V tint,int mat=Metal){
        V x(half.x,0,0),y(0,half.y,0),z(0,0,half.z);
        auto sides=[&](V a,V b,V h){
            for(float k:{-1.f,1.f}){
                auto p=center+k*h;
                face(p-a-b,p+a-b,p+a+b,p-a+b,tint,mat);
            }
        };
        sides(x,y,z);sides(z,y,x);sides(x,z,y);
    };
    const V lining(.39,.46,.51),dark(.065,.088,.12);
    // Cabin picks up the internal lighting rig on both daytime and night flights.
    const V cyan(.085,.63,.9),amber(1,.36,.037),teal(.02,.2,.29);
    // Match the bridge hardware to the ship's livery. Keep the flight
    // colours of the displays independent of the surrounding trim.
    const V bezel=suite?(nocturne?V(.82,.35,.172):V(.86,.591,.232)):
                  fighter?V(.098,.178,.238):tier==FleetArt::Service::Industrial?V(.67,.32,.075):
                  tier==FleetArt::Service::Carrier?V(.222,.278,.316):titanium;
    const V fascia=suite?(nocturne?V(.105,.042,.041):V(.035,.106,.108)):carbon;
    const V accent=suite?(nocturne?V(.56,.388,.94):V(1.04,.662,.292)):fighter?ice:cyan;
    constexpr float deck=ExplorerCabin::deck,ceiling=ExplorerCabin::ceiling;
    constexpr float wall=ExplorerCabin::liningX,roof=ceiling+.18f;
    const V shell(.74f,.79f,.80f),slate(.16f,.23f,.28f),warm(1,.60f,.26f);
    if(!suite)box({0,deck-.13f,-.9f},{wall,.13f,3.9f},dark,Cabin);
    if(!suite)box({0,ceiling+.09f,-.93f},{1.38f,.09f,3.87f},titanium,Cabin);
    if(detailed && !suite)for(int j=0;j<10;++j){
        float z=-4.405f+j*.77f;
        box({0,deck+.007f,z},{.79f,.007f,.372f},slate,Cabin);
        // Stamped tread and inlaid edge markers only need their visible faces.
        for(float s:{-1.f,1.f}){
            auto tread=[&](float x,float offset){return V(s*x,deck+.016f,z+offset);};
            for(int i=-3;i<=3;++i){
                float t=i*.087f;
                face(tread(.06f,t),tread(.54f,t-.067f),tread(.54f,t-.049f),tread(.06f,t+.018f),dark,Cabin);
            }
            face(tread(.65f,-.35f),tread(.705f,-.35f),tread(.705f,.35f),tread(.65f,.35f),lining,Cabin);
            box({s*1.17f,deck+.007f,z},{.32f,.007f,.372f},titanium,Cabin);
            // Flush tie-down tracks and paired battery-backed escape lights.
            for(int i=-2;i<=2;++i){
                const float t=i*.14f;
                face(tread(1.33f,t-.045f),tread(1.39f,t-.045f),
                     tread(1.39f,t+.045f),tread(1.33f,t+.045f),carbon,Cabin);
            }
            box({s*.82f,deck+.007f,z},{.014f,.007f,.31f},j<2?warm:V(.035,.42,.63),Lamp);
        }
    }
    for(float s:{-1.f,1.f}){
        if(!suite){
        // A continuous pressure liner behind the equipment bays. Keep it
        // continuous even across the expansion joints in the armour tiles.
        box({s*(1.63f+wall)*.5f,-.025f,-.84f},{(1.63f-wall)*.5f,1.165f,3.84f},dark,Cabin);
        face({s*1.63f,1.12f,-4.78f},{s*1.36f,roof,-4.78f},
             {s*1.36f,roof,3},{s*1.63f,1.12f,3},dark,Cabin);
        // Cap the canted roof shoulders where the shell meets the flat
        // hatch header and windshield frame. These stay above the leaves.
        for(float end:{-4.78f,2.94f}){
            face({s*1.34f,1.12f,end},{s*1.63f,1.12f,end},
                 {s*1.36f,roof,end},{s*1.34f,roof,end},titanium,Cabin);
        }
        // Close the wedge between the lining and the sloping windshield post.
        // This sits aft of the pane, leaving the sightline through glass clear.
        face({s*1.63f,.27f,3.f},{s*1.63f,1.12f,3.f},
             {s*1.36f,roof,3.f},{s*1.36f,roof,2.94f},titanium,Cabin);
        face({s*1.63f,.27f,3.f},{s*1.36f,roof,2.94f},
             {s*1.34f,roof,2.94f},{s*1.34f,.27f,3.f},carbon,Cabin);
        // Chamfered shoulders, split maintenance panels and deck lighting.
        for(int j=0;j<(detailed?6:2);++j){
            float a=-4.78f+1.30f*j,b=(!detailed && j==1)?3.f:a+1.28f;
            face({1.647f*s,1.12f,a},{1.36f*s,roof+.018f,a},
                 {1.36f*s,roof+.018f,b},{1.647f*s,1.12f,b},j==0?orange:ivory,Enamel);
            if(!detailed){
                face({0,roof+.04f,a},{s*1.36f,roof+.04f,a},{s*1.36f,roof+.04f,b},{0,roof+.04f,b},j==0?orange:ivory);
                continue;
            }
            box({s*.69f,roof+.02f,(a+b)/2},{.669f,.022f,.634f},j==0?orange:ivory,Enamel);
            if(j==0)a=-4.60f; // Leave room behind the first rib for the door cassette.
            float z=(a+b)/2;
            const float span=(b-a)*.5f-.045f;
            using UV=glm::vec2;
            // Equipment modules use a common inset rail. Only the front
            // bevel and face are visible after installation in the wall.
            auto mount=[&](float depth,UV p){return V(s*(wall-depth),p.y,z+p.x);};
            auto module=[&](UV p,UV h,float depth,V color){
                const UV x(h.x,0),y(0,h.y);
                const UV corners[]={p-x-y,p+x-y,p+x+y,p-x+y};
                const auto edge=[&](int i){
                    return mount(depth-.018f,p+glm::sign(corners[i]-p)*(h+UV(.016f)));
                };
                for(int i=0;i<4;++i){
                    const int k=(i+1)%4;
                    face(edge(i),edge(k),mount(depth,corners[k]),mount(depth,corners[i]),color*.65f,Cabin);
                }
                face(mount(depth,corners[0]),mount(depth,corners[1]),
                     mount(depth,corners[2]),mount(depth,corners[3]),color,Cabin);
            };
            auto mark=[&](UV p,UV h,float depth,V color,int material=Cabin){
                const UV x(h.x,0),y(0,h.y);
                face(mount(depth,p-x-y),mount(depth,p+x-y),mount(depth,p+x+y),mount(depth,p-x+y),color,material);
            };
            // Pressure ribs with an ochre grab rail between stations.
            box(mount(.045f,{a-z,.02f}),{.045f,1.16f,.041f},slate,Cabin);
            box(mount(.094f,{a-z,.04f}),{.008f,.92f,.022f},lining,Cabin);
            if(hasSeats && (j==1 || j==3)){
                // Seating bays replace the grab rail and locker doors. The
                // port navigation repeater moves to the next clear panel.
                module({0,.02f},{span-.021f,.962f},.018f,slate);
                for(float t:{-1.f,1.f}){
                    box(mount(.035f,{t*.308f,.011f}),{.021f,.665f,.041f},titanium,Cabin);
                    mark({t*.492f,.036f},{.009f,.76f},.022f,lining);
                }
                mark({0,.897f},{.388f,.013f},.022f,cyan,Lamp);
            }else{
                for(float t:{-1.f,1.f})
                    box(mount(.049f,{t*(span-.082f),-.16f}),{.049f,.04f,.026f},titanium,Cabin);
                pod(mount(.087f,{.064f-span,-.16f}),mount(.087f,{span-.064f,-.16f}),
                    .018f,.018f,.018f,.018f,orange,8,Cabin);
                // Two independently latched underfloor service accesses.
                for(float t:{-1.f,1.f}){
                    const UV door(t*span*.50f,-.566f);
                    module(door,{span*.5f-.034f,.30f},.018f,lining);
                    mark(door+UV(0,.19f),{.107f,.038f},.021f,dark);
                    box(mount(.035f,door+UV(0,.19f)),{.017f,.015f,.082f},shell,Cabin);
                    for(float u:{-1.f,1.f})
                        mark(door+UV(u*.16f,-.266f),{.036f,.009f},.021f,slate);
                }
                module({0,.494f},{span-.032f,.53f},.018f,shell);
                mark({0,.955f},{span-.065f,.029f},.021f,slate);
                mark({.14f-span,.955f},{.055f,.009f},.024f,j==0?amber:cyan,Lamp);
                if((j==2 && (s>0 || hasSeats)) || (j==3 && s<0)){
                    // Navigation repeater, bearing scale and separate power tape.
                    module({0,.45f},{.502f,.367f},.036f,carbon);
                    mark({0,.45f},{.466f,.336f},.039f,V(.004,.018,.032),Lamp);
                    for(int k=0;k<32;++k){
                        auto ring=[&](int i,float r){
                            float q=i*.19634954f;
                            return mount(.042f,UV(-.13f,.45f)+r*UV(std::cos(q),std::sin(q)));
                        };
                        face(ring(k,.229f),ring(k+1,.229f),ring(k+1,.236f),ring(k,.236f),teal,Lamp);
                        face(ring(k,k%4?.253f:.245f),ring(k+1,.253f),ring(k+1,.262f),ring(k,.262f),k%4?teal:cyan,Lamp);
                    }
                    mark({-.13f,.45f},{.044f,.004f},.044f,ice,Lamp);
                    mark({-.13f,.45f},{.004f,.044f},.044f,ice,Lamp);
                    mark({-.242f,.54f},{.013f,.013f},.044f,warm,Lamp);
                    for(int k=0;k<11;++k){
                        float y=.221f+.046f*k,w=.036f+.008f*((j+k*3)%9);
                        mark({.284f,y},{.118f,.011f},.043f,teal,Lamp);
                        mark({.166f+w,y},{w,.011f},.046f,k==3?amber:cyan,Lamp);
                    }
                }else if(j==0 && s>0){
                    // Easily identifiable rescue kit facing the boarding ramp.
                    module({0,.454f},{.351f,.312f},.037f,dark);
                    module({0,.454f},{.309f,.278f},.055f,V(.64f,.05f,.025f));
                    mark({0,.454f},{.129f,.037f},.059f,ivory);
                    mark({0,.454f},{.037f,.129f},.059f,ivory);
                    for(float t:{-1.f,1.f}){
                        mark({.234f*t,.454f},{.028f,.276f},.059f,carbon);
                        box(mount(.07f,{.234f*t,.293f}),{.012f,.032f,.039f},lining,Cabin);
                    }
                }else if((j==1 && s<0) || j==4){
                    module({0,.48f},{.47f,.345f},.036f,slate);
                    for(int k=-4;k<=4;++k){
                        const float y=.48f+.069f*k;
                        face(mount(.036f,{-.429f,y+.026f}),mount(.036f,{.429f,y+.026f}),
                             mount(.074f,{.429f,y-.016f}),mount(.074f,{-.429f,y-.016f}),lining,Cabin);
                    }
                    for(float t:{-1.f,1.f})box(mount(.058f,{.21f*t,.48f}),{.022f,.326f,.009f},dark,Cabin);
                }else if(j==0 && s<0 && !FleetArt::parts[FleetArt::cabin].empty()){
                    // The port refreshment bay replaces the locker faces.
                    module({0,.389f},{.534f,.365f},.026f,slate);
                }else{
                    // Paired crew lockers with recessed handles, hinge pins and
                    // tactile colour bars keyed to the bay.
                    for(float t:{-1.f,1.f}){
                        const UV lid(t*(span*.5f-.014f),.434f);
                        module(lid,{span*.5f-.061f,.38f},.036f,j%2?lining:V(.53,.63,.67));
                        mark(lid+UV(-.124f*t,0),{.044f,.115f},.039f,dark);
                        box(mount(.056f,lid+UV(-.124f*t,0)),{.021f,.086f,.016f},titanium,Cabin);
                        for(float d:{-1.f,1.f})
                            box(mount(.044f,lid+UV((span*.5f-.058f)*t,d*.25f)),{.011f,.055f,.017f},slate,Cabin);
                        mark(lid+UV(.024f,.303f),{.088f,.012f},.041f,j%2?orange:teal);
                    }
                }
            }
            // Splayed light coves: a warm reflected wash along the curved
            // corner and a separate, cooler, downward-facing task light.
            auto cove=[&](float t,float shift,float end){
                return V(s*(wall-.29f*t-shift),1.09f+t*.51f,z+end);
            };
            auto band=[&](float lo,float hi,float shift,float length,V color,int material=Cabin){
                face(cove(lo,shift,-length),cove(hi,shift,-length),
                     cove(hi,shift,length),cove(lo,shift,length),color,material);
            };
            band(0,1,0,span+.046f,dark);
            band(.05f,.93f,.016f,span,shell);
            band(.12f,.33f,.021f,span-.042f,slate);
            band(.171f,.24f,.025f,span-.073f,warm,Lamp);
            band(.37f,.84f,.021f,span-.042f,lining);
            box({s*.91f,ceiling-.027f,z},{.142f,.029f,span},slate,Cabin);
            box({s*.91f,ceiling-.064f,z},{.082f,.014f,span-.037f},V(.78f,1.02f,1.18f),Lamp);
            box({s*1.13f,ceiling-.036f,z},{.036f,.036f,span+.05f},carbon,Cabin);
            box({s*1.132f,ceiling-.072f,z},{.018f,.009f,span-.036f},titanium,Cabin);
        }
        }
        // Hollow jamb, with the control pads fixed to its two skins. The
        // telescoping leaves stack inside the pocket, clear of the nacelles.
        // Terminate the outer jamb above the sliding ramp cassette.
        box({1.277f*s,.1725f,-4.85f},{.337f,1.2075f,.041f},ivory);
        box({1.277f*s,.09f,-4.667f},{.337f,1.29f,.012f},ivory);
        box({1.546f*s,.09f,-4.744f},{.068f,1.29f,.065f},dark,Cabin);
        if(!detailed)continue;
        box({s*1.075f,.29f,-4.645f},{.112f,.205f,.013f},carbon,Cabin);
        // Keep the switch banks forward of the side aisles. The armrests
        // are on the chair itself, leaving room to step around its back.
        const float bank=PilotSeat::bankEdge;
        box({s*1.17f,-.49f,bank+.275f},{.24f,.55f,.275f},slate,Cabin);
        box({s*1.15f,.08f,bank+.207f},{.255f,.022f,.207f},fascia,Cabin);
        box({s*1.17f,-.45f,bank-.01f},{.197f,.415f,.01f},lining,Cabin);
        box({s*1.17f,-.732f,bank-.025f},{.151f,.014f,.006f},warm,Lamp);
        for(int j=0;j<5;++j){
            float z=bank+.049f+j*.078f;
            for(float x:{.991f,1.111f,1.231f})
                box({s*x,.115f,z},{.047f,.014f,.030f},j==1?orange:titanium,Cabin);
            box({s*1.339f,.107f,z},{.018f,.006f,.028f},j==1?amber:accent,Lamp);
        }
        box({s*1.2f,.72f,2.83f},{.11f,.89f,.12f},titanium,Cabin);
        box({s*.544f,.73f,2.89f},{.025f,.88f,.045f},carbon,Cabin);
    }
    box({0,(roof+1.12f)*.5f,-4.777f},{1.4f,(roof-1.12f)*.5f,.122f},titanium,Cabin);
    if(detailed && !suite)for(int j=0;j<6;++j){
        const float z=-4.14f+j*1.3f;
        box({0,ceiling-.01f,z},{.71f,.012f,.647f},dark,Cabin);
        box({0,ceiling-.025f,z},{.663f,.012f,.593f},shell,Cabin);
        // Segmented overhead service spine with paired captive fasteners.
        box({0,ceiling-.047f,z},{.135f,.012f,.594f},slate,Cabin);
        for(int k=-3;k<=3;++k)
            box({0,ceiling-.061f,z+k*.143f},{.092f,.005f,.019f},carbon,Cabin);
        for(float s:{-1.f,1.f}){
            box({s*.585f,ceiling-.042f,z},{.011f,.006f,.546f},lining,Cabin);
            for(float t:{-1.f,1.f})
                box({s*.507f,ceiling-.043f,z+t*.50f},{.034f,.008f,.036f},slate,Cabin);
        }
    }
    // Tie the suite floor and both jamb pockets to the ramp threshold.
    box({0,deck-.041f,-4.757f},{1.615f,.044f,.13f},titanium,Cabin);
    // Fixed outer stops cover the clearance above and below the leaves.
    // Keep both outside the swept tracks and above the ramp hinge.
    box({0,-1.023f,-4.818f},{1.01f,.036f,.018f},carbon,Cabin);
    box({0,1.113f,-4.818f},{1.01f,.034f,.018f},carbon,Cabin);
    PressureFrame(face,detailed,ivory);
    if(detailed){
        FleetArt::Append(batch,0);
        // LuxuryMesh supplies the suite's tray with the actual serving models.
        if(!suite){
            FleetArt::Append(batch,FleetArt::cabin);
            FleetArt::Append(batch,FleetArt::service(fighter?FleetArt::Service::Pilot:tier));
        }
    }
    box({0,-.59f,2.73f},{1.4f,.58f,.19f},dark,Cabin);
    box({0,.019f,2.62f},{1.15f,.054f,.24f},bezel,Cabin);
    // Removable avionics covers, guarded breakers and footwell lamps.
    // Keep the hardware behind the leading lip of the console at z=2.38.
    if(detailed)for(float s:{-1.f,1.f}){
        box({.63f*s,-.52f,2.519f},{.249f,.43f,.023f},carbon,Cabin);
        box({.63f*s,-.52f,2.486f},{.224f,.403f,.012f},lining,Cabin);
        box({.63f*s,-.3f,2.47f},{.174f,.119f,.006f},dark,Cabin);
        for(int k=0;k<5;k++){
            float x=s*(.50f+.065f*k);
            box({x,-.316f,2.452f},{.021f,.052f,.014f},carbon,Cabin);
            box({x,-.292f,2.433f},{.017f,.02f,.008f},k==0?orange:titanium,Cabin);
            box({x,-.221f,2.46f},{.012f,.005f,.005f},k==0?amber:cyan,Lamp);
        }
        for(int k=0;k<6;k++)
            box({s*.63f,-.57f-.035f*k,2.47f},{.153f,.008f,.006f},slate,Cabin);
        box({s*.25f,-.089f,2.492f},{.181f,.017f,.04f},carbon,Cabin);
        box({s*.25f,-.107f,2.49f},{.152f,.005f,.031f},ice,Lamp);
        box({s*.18f,-.85f,2.493f},{.117f,.13f,.042f},slate,Cabin);
        for(int k=0;k<5;k++)
            box({s*.18f,-.774f-.038f*k,2.445f},{.09f,.008f,.009f},titanium,Cabin);
    }
    // The three canted displays share the hull draw. Use thin face markings
    // in panel space so the scales stay aligned on the angled glass.
    using P=glm::vec2;
    if(detailed)for(int panel=-1;panel<=1;++panel){
        auto point=[&](P p,float depth){
            return PilotSeat::Screen(panel,p,depth);
        };
        auto plate=[&](P center,P half,float depth,V color,int material=Lamp){
            P x(half.x,0),y(0,half.y);
            face(point(center-x-y,depth),point(center-x+y,depth),
                 point(center+x+y,depth),point(center+x-y,depth),color,material);
        };
        auto line=[&](P a,P b,float width,V color){
            P n=glm::normalize(P(a.y-b.y,b.x-a.x))*(width*.5f);
            face(point(a-n,.009f),point(a+n,.009f),point(b+n,.009f),point(b-n,.009f),color,Lamp);
        };
        // A shared vertical edge at the tip keeps each chevron closed.
        auto chevron=[&](P tip,P span,float width,V color,int material=Lamp){
            const P half(0,width*.5f),left=tip-P(span.x,span.y),right=tip+P(span.x,-span.y);
            face(point(left-half,.009f),point(left+half,.009f),point(tip+half,.009f),point(tip-half,.009f),color,material);
            face(point(tip-half,.009f),point(tip+half,.009f),point(right+half,.009f),point(right-half,.009f),color,material);
        };
        const P frame(.286f,.141f),outer(.30f,.154f);
        const P corners[]={{-1,-1},{-1,1},{1,1},{1,-1}};
        for(int i=0;i<4;++i){
            P a=corners[i],b=corners[(i+1)%4];
            face(point(a*outer,-.14f),point(b*outer,-.14f),point(b*outer,-.024f),point(a*outer,-.024f),dark,Cabin);
            face(point(a*outer,-.024f),point(b*outer,-.024f),point(b*frame,0),point(a*frame,0),bezel,Cabin);
            plate(a*P(.266f,.119f),P(.006f),.002f,titanium,Cabin);
            plate(a*P(.266f,.119f),P(.0038f,.001f),.003f,carbon,Cabin);
        }
        plate(P(0),outer,-.14f,dark,Cabin);
        plate(P(0),frame,0,fascia,Cabin);
        plate(P(0),{.248f,.114f},.001f,V(.012,.018,.023),Cabin);
        plate(P(0),{.242f,.108f},.002f,V(.001,.008,.018));
        // Chamfered key caps sit wholly outside the projected control area.
        // The lights are inset in their crowns, clear of the moving sticks.
        auto key=[&](P center,P size,V color,V backlight){
            const P cap=size-P(.0025f);
            for(int i=0;i<4;++i){
                P a=corners[i],b=corners[(i+1)%4];
                face(point(center+a*size,0),point(center+b*size,0),
                     point(center+b*cap,.007f),point(center+a*cap,.007f),dark,Cabin);
            }
            plate(center,cap,.007f,color,Cabin);
            plate(center,P(cap.x*.52f,.0014f),.008f,backlight);
        };
        for(int i=-3;i<=3;++i)
            key({i*.059f,-.127f},{.024f,.009f},i==-3?slate:titanium,i==-3?accent:teal);
        for(float s:{-1.f,1.f}){
            plate({s*.158f,.127f},{.08f,.0018f},.002f,bezel,Cabin);
            for(int i=-2;i<=2;++i)
                key({s*.264f,i*.039f},{.012f,.014f},i==2?orange:slate,i==2?amber:accent);
        }
        for(int i=0;i<panel+2;++i)
            plate({(i-.5f*(panel+1))*.024f,.127f},{.007f,.0026f},.002f,accent);
        const V drive(.87f,.245f,.028f),lift(.005f,.148f,.265f);
        if(panel==0){
            // Attitude reference, pitch ladder and altitude tapes.
            plate({0,.052f},{.145f,.052f},.004f,V(.007,.079,.144));
            plate({0,-.052f},{.145f,.052f},.004f,V(.035,.023,.021));
            plate(P(0),{.145f,.0015f},.006f,ice);
            for(float s:{-1.f,1.f}){
                for(int i=-3;i<=3;++i){
                    if(i!=0)plate({s*.036f,i*.026f},{i%2?.012f:.022f,.0015f},.006f,ice);
                    plate({s*.17f,i*.028f},{i%2?.009f:.016f,.002f},.006f,cyan);
                }
                line({s*.012f,-.012f},{s*.035f,.01f},.006f,amber);
                line({s*.035f,.01f},{s*.105f,.01f},.006f,amber);
                // Repeat the two thrust lamps beside the attitude tapes.
                plate({s*.212f,0},{.018f,.012f},.004f,s>0?amber*.35f:teal);
                plate({s*.212f,0},{.015f,.009f},.006f,s>0?drive:lift,
                      s>0?ExplorerNozzles::mainGlow:ExplorerNozzles::liftGlow);
            }
        }else if(panel>0){
            // Local +X reads left from the pilot's seat. Fixed, thin-stroke
            // legends stay readable while the symbols brighten with thrust.
            auto legend=[&](float x,std::initializer_list<glm::vec4> strokes){
                auto p=[&](float u,float v){return P(x+(8.5f-u)*.006f,.061f+v*.006f);};
                for(auto s:strokes){
                    P a=p(s.x,s.y),b=p(s.z,s.w),cap=glm::normalize(b-a)*.0015f;
                    line(a-cap,b+cap,.0046f,ice);
                }
            };
            legend(.12f,{ // MAIN
                {0,0,0,5},{0,5,2,2},{2,2,4,5},{4,5,4,0},
                {6,0,8,5},{8,5,10,0},{6.8f,2,9.2f,2},
                {12,0,12,5},{14,0,14,5},{14,5,17,0},{17,0,17,5}});
            legend(-.12f,{ // LIFT
                {0,5,0,0},{0,0,3,0},{5,0,5,5},
                {8,0,8,5},{8,5,11,5},{8,2.5f,10.4f,2.5f},
                {13,5,17,5},{15,5,15,0}});
            plate(P(0),{.0015f,.092f},.004f,teal*.46f);
            for(float s:{-1.f,1.f}){
                float x=.12f*s;
                V keyColor=s>0?amber:cyan;
                for(float edge:{-1.f,1.f}){
                    plate({x+edge*.082f,.076f},{.017f,.002f},.005f,keyColor);
                    for(int j=-2;j<=2;++j)
                        plate({x+edge*.094f,j*.022f-.016f},{j?.005f:.009f,.0015f},.005f,teal);
                }
                plate({x,-.085f},{.097f,.008f},.004f,keyColor*.19f);
                plate({x,-.085f},{.094f,.005f},.006f,s>0?drive:lift,
                      s>0?ExplorerNozzles::mainGlow:ExplorerNozzles::liftGlow);
                // Twin drive bells and their responsive exhaust traces.
                float bell=.12f+.036f*s;
                plate({bell,.027f},{.018f,.004f},.005f,amber);
                plate({bell,-.008f},{.028f,.003f},.005f,ice);
                for(float edge:{-1.f,1.f}){
                    line({bell+.013f*edge,.021f},{bell+.024f*edge,-.007f},.005f,ice);
                    plate({bell+.013f*edge,-.031f},{.003f,.013f},.006f,drive,ExplorerNozzles::mainGlow);
                }
                plate({bell,-.04f},{.005f,.022f},.006f,drive,ExplorerNozzles::mainGlow);
            }
            // Lift chevrons rise from the deck reference line.
            for(int j=0;j<3;++j)
                chevron({-.12f,.033f-.029f*j},{.051f,.024f},j?.011f:.005f,
                        j?lift:cyan,j?ExplorerNozzles::liftGlow:Lamp);
            plate({-.12f,-.06f},{.06f,.002f},.006f,ice);
        }else{
            // Ship-relative bearing reticle. Do not draw phantom contacts.
            auto radial=[](int i){
                float a=(i%24)*6.2831853f/24;
                return P(std::cos(a),std::sin(a));
            };
            for(int i=0;i<24;++i){
                P a=radial(i),b=radial(i+1);
                for(float r:{.046f,.089f})
                    face(point(a*(r-.002f),.005f),point(b*(r-.002f),.005f),
                         point(b*(r+.002f),.005f),point(a*(r+.002f),.005f),teal,Lamp);
                if(i%2==0)line(a*(i%6?.075f:.061f),a*.086f,i%6?.003f:.005f,i==6?amber:ice);
            }
            chevron({0,.024f},{.019f,.04f},.008f,ice);
            chevron({0,-.006f},{.019f,.01f},.005f,ice);
            for(float s:{-1.f,1.f}){
                for(int i=-3;i<=3;++i)
                    plate({s*.169f,i*.026f},{.046f-.009f*std::abs(i),.003f},.006f,i==0?cyan:teal);
            }
        }
    }
    const V ceramic=fighter?V(.116,.16,.22):V(.61f,.69f,.75f);
    const V steel(.16f,.22f,.29f);
    // The landing shocks and diagonal stays lie in the transverse plane.
    auto strut=[&](V a,V b,float radius,V tint,float endRadius=0.f){
        const V u=glm::normalize(glm::cross(b-a,V(0,0,1))),v(0,0,1);
        if(!endRadius)endRadius=radius;
        auto edge=[&](int j){
            float t=j*.78539816f;
            return u*std::cos(t)+v*std::sin(t);
        };
        for(int j=0;j<8;++j){
            V p=edge(j),q=edge(j+1);
            face(a+radius*p,b+endRadius*p,b+endRadius*q,a+radius*q,tint);
        }
    };
    for(float sign:{-1.f,1.f}){
        auto pt=[&](float x,float y,float z){return V(sign*x,y,z);};
        // Continuous chines tie the canopy to the heat shield. The shoulders
        // carry a dark glass seal above a narrow orange rescue stripe.
        struct Bow { V roof,sill,chine,keel; };
        const Bow cabinFront{pt(1.36f,roof,2.94f),pt(1.63f,.27f,3.f),
                             pt(1.63f,-1.19f,3.f),pt(wall,-1.31f,3.f)};
        const Bow brow{pt(.89f,1.15f,3.88f),pt(1.3f,.21f,3.88f),
                       pt(1.26f,-.63f,3.88f),pt(.94f,-.99f,3.88f)};
        const Bow nose{pt(.61f,.14f,5.76f),pt(.71f,.02f,5.76f),
                       pt(.65f,-.26f,5.76f),pt(.45f,-.4f,5.76f)};
        const Bow cap{pt(.14f,.02f,6.51f),pt(.18f,-.045f,6.51f),
                      pt(.16f,-.14f,6.51f),pt(.11f,-.18f,6.51f)};
        auto center=[](V p){return V(0,p.y,p.z);};
        enum class Panel { Roof, Window, Radome };
        auto bow=[&](const Bow& a,const Bow& b,Panel panel){
            const bool radome=panel==Panel::Radome;
            const V lowA=glm::mix(a.sill,a.chine,.16f),lowB=glm::mix(b.sill,b.chine,.16f);
            face(a.sill,b.sill,lowB,lowA,radome?steel:orange,Enamel);
            face(lowA,lowB,b.chine,a.chine,radome?carbon:ivory,radome?Thermal:Enamel);
            face(a.chine,b.chine,b.keel,a.keel,steel,Thermal);
            face(a.keel,b.keel,center(b.keel),center(a.keel),carbon,Thermal);
            if(radome){
                face(a.roof,b.roof,b.sill,a.sill,steel,Thermal);
            }else{
                auto pane=[&](float u,float v){
                    return glm::mix(glm::mix(a.roof,b.roof,u),glm::mix(a.sill,b.sill,u),v);
                };
                const auto p=pane(.055f,.062f),q=pane(.932f,.062f);
                const auto r=pane(.904f,.915f),s=pane(.081f,.915f);
                face(a.roof,b.roof,q,p,carbon);
                face(b.roof,b.sill,r,q,carbon);
                face(b.sill,a.sill,s,r,carbon);
                face(a.sill,a.roof,p,s,carbon);
                face(p,q,r,s,V(.018f,.088f,.137f),Visor);
            }
            if(panel==Panel::Window){
                const V aEdge=a.roof-pt(.064f,0,0),bEdge=b.roof-pt(.046f,0,0);
                face(a.roof,b.roof,bEdge,aEdge,carbon);
                const V aGlass=glm::mix(aEdge,bEdge,.046f),bGlass=glm::mix(aEdge,bEdge,.91f);
                face(aEdge,center(aEdge),center(aGlass),aGlass,carbon);
                face(bGlass,center(bGlass),center(bEdge),bEdge,carbon);
                // Both normals must point toward the sky for single-sided
                // glazing, including the mirrored half of the canopy.
                const V coating(.015f,.083f,.14f);
                if(sign>0)face(aGlass,center(aGlass),center(bGlass),bGlass,coating,Windscreen);
                else face(aGlass,bGlass,center(bGlass),center(aGlass),coating,Windscreen);
            }else
                face(a.roof,b.roof,center(b.roof),center(a.roof),radome?carbon:ivory,radome?Thermal:Enamel);
        };
        // The Ranger loft already includes its own glazing and ceramic bow.
        const bool ranger=airframe==Airframe::Ranger;
        if(!ranger){
            bow(cabinFront,brow,Panel::Roof);
            bow(brow,nose,Panel::Window);
        }
        // Vesper joins a longer prow at the forward edge of the glazing.
        if(!fighter && !ranger){
            bow(nose,cap,Panel::Radome);
            face(cap.roof,cap.sill,center(cap.sill),center(cap.roof),titanium);
            face(cap.sill,cap.chine,center(cap.chine),center(cap.sill),carbon);
            face(cap.chine,cap.keel,center(cap.keel),center(cap.chine),titanium);
        }
        if(detailed && !fighter && !ranger){
            // Recessed pairs of forward illumination optics in the chines.
            auto projector=[&](float z,float r,float end,float q,V color,int material){
                pod(pt(1.31f,-.185f,z),pt(1.31f,-.185f,end),r,r*.69f,q,q*.69f,color,12,material);
            };
            projector(3.42f,.236f,4.24f,.164f,titanium,Metal);
            projector(4.24f,.164f,4.295f,.134f,carbon,Metal);
            projector(4.295f,.134f,4.281f,.108f,steel,Metal);
            projector(4.281f,.108f,4.273f,0,V(.58f,.76f,.84f),Lamp);
            // A flush sensor strip on the underside of the radome.
            pod(pt(.109f,-.093f,6.47f),pt(.109f,-.093f,6.52f),.042f,.038f,.042f,.038f,carbon,10);
            pod(pt(.109f,-.093f,6.52f),pt(.109f,-.093f,6.534f),.033f,.033f,0,0,glass,10,Visor);
        }
        // A wide aft track keeps the deployed ramp clear of the feet.
        auto gear=[&](bool front,float x,float track){
            const float y=front?ShipLandingGear::frontY:ShipLandingGear::rearY;
            const float z=front?ShipLandingGear::frontZ:ShipLandingGear::rearZ;
            const float ground=-ExplorerCabin::belly;
            const V mount=pt(x,y,z),axle=pt(track,ShipLandingGear::AxleHeight(detailed),z);
            const V brace=pt(front?1.24f:x-.34f,y,z);
            const auto shockPart=front?ShipLandingGear::FrontShock:ShipLandingGear::RearShock;
            const auto footPart=front?ShipLandingGear::FrontFoot:ShipLandingGear::RearFoot;
            if(detailed)box(mount,{.26f,.145f,.34f},steel);
            const auto first=batch.size();
            if(!detailed){
                strut(mount,axle,.15f,titanium);
                strut(brace,axle,.073f,steel);
                ShipLandingGear::Take(movingGear,shockPart,batch,first);
                box(pt(track,ground+.11f,z),{.45f,.11f,.69f},steel);
                ShipLandingGear::Take(movingGear,footPart,batch,first);
                return;
            }
            auto shock=[&](float t){return glm::mix(mount,axle,t);};
            // Use a single continuous barrel profile. The previous nested
            // cylinders left a visible opening around the piston rod.
            strut(mount,shock(.42f),.16f,titanium);
            strut(shock(.42f),shock(.45f),.16f,steel,.18f);
            strut(shock(.45f),shock(.49f),.18f,carbon);
            strut(shock(.49f),shock(.55f),.18f,suite?bezel:orange);
            strut(shock(.55f),shock(.60f),.18f,carbon);
            strut(shock(.60f),shock(.625f),.18f,titanium,.153f);
            strut(shock(.625f),shock(.637f),.153f,steel,.108f);
            strut(shock(.637f),shock(.662f),.108f,carbon,.093f);
            strut(shock(.662f),axle,.093f,ceramic);
            strut(brace,axle,.073f,steel);
            ShipLandingGear::Take(movingGear,shockPart,batch,first);
            pod(axle-V(0,0,.19f),axle+V(0,0,.19f),.157f,.157f,.157f,.157f,carbon,10);
            for(float side:{-1.f,1.f}){
                // Reverse the winding of the aft hub with its axial direction.
                auto cap=[&](float a,float r,float b,float w,V color){
                    pod(axle+V(0,0,a*side),axle+V(0,0,b*side),r,r*side,w,w*side,color,10);
                };
                cap(.19f,.157f,.205f,.128f,titanium);
                cap(.205f,.128f,.197f,.085f,steel);
                cap(.197f,.085f,.214f,.078f,bezel);
                cap(.214f,.078f,.214f,0,carbon);
            }
            // Broad bevelled sole and a load-spreading saddle.
            auto pad=[&](float h,float w,float l,int j){
                float t=(j+.5f)*.78539816f;
                return pt(track+w*std::cos(t),ground+h,l*std::sin(t)+z);
            };
            for(int j=0;j<8;++j){
                face(pad(0,.48f,.73f,j),pad(0,.48f,.73f,j+1),
                     pad(.098f,.51f,.76f,j+1),pad(.098f,.51f,.76f,j),carbon);
                face(pad(.098f,.51f,.76f,j),pad(.098f,.51f,.76f,j+1),
                     pad(.204f,.24f,.34f,j+1),pad(.204f,.24f,.34f,j),j%2?titanium:steel);
            }
            for(int j=0;j<3;++j){
                face(pad(0,.48f,.73f,j),pad(0,.48f,.73f,j+1),
                     pad(0,.48f,.73f,6-j),pad(0,.48f,.73f,7-j),carbon);
                face(pad(.204f,.24f,.34f,j),pad(.204f,.24f,.34f,j+1),
                     pad(.204f,.24f,.34f,6-j),pad(.204f,.24f,.34f,7-j),dark);
            }
            ShipLandingGear::Take(movingGear,footPart,batch,first);
        };
        gear(true,1.39f,1.99f);
        // The fixed bridge rests on the carrier's shoulders. Its hull already
        // supplies the wings, engines and aft skids.
        if(airframe==Airframe::CarrierDeck)continue;
        const float offset=suite?LuxuryMesh::engineOffset:0.f;
        gear(false,2.46f+offset,2.95f+offset);
        if(!fighter && !suite && airframe==Airframe::Standard){
        // Loft a cambered section across the crank and upturned tip.
        // The last fifth of the chord forms the split elevons.
        auto section=[&](float x,float chord,float height){
            float tip=glm::max(0.f,x-5.76f);
            float y=.16f-.073f*x+.82f*tip;
            float front=4.8f-1.17f*x-.43f*tip,back=-3.18f-.205f*x-.31f*tip;
            return pt(x,y+(.44f-.05f*x)*height,glm::mix(front,back,chord));
        };
        auto wing=[&](float start,float end,V color){
            auto strip=[&](float a,float h,float b,float k,V tint,int material=Enamel){
                face(section(start,a,h),section(end,a,h),section(end,b,k),section(start,b,k),tint,material);
            };
            if(!detailed){
                strip(0,0,.33f,.72f,color);
                strip(.33f,.72f,1,-.11f,color);
                strip(1,-.11f,.33f,-.71f,steel);
                strip(.33f,-.71f,0,0,titanium);
                return;
            }
            strip(0,0,.043f,.39f,carbon,Thermal);
            strip(.043f,.39f,.06f,.48f,titanium,Metal);
            strip(.06f,.48f,.33f,.72f,color);
            strip(.33f,.72f,.342f,.716f,steel,Metal);
            strip(.342f,.716f,.765f,.39f,color);
            strip(.765f,.39f,.79f,.35f,carbon,Metal);
            strip(.79f,.35f,.958f,.08f,(start<4.42f || start>=5)?ceramic:color);
            strip(.958f,.08f,1,-.11f,steel);
            strip(1,-.11f,1,-.49f,start==4.58f?orange:carbon);
            strip(1,-.49f,.33f,-.71f,steel,Thermal);
            strip(.33f,-.71f,0,0,dark,Thermal);
        };
        wing(1.55f,3.84f,ceramic);wing(3.84f,4.42f,ivory);
        wing(4.42f,4.58f,carbon);wing(4.58f,5,orange);
        wing(5,5.76f,ivory);wing(5.76f,5.84f,steel);
        wing(5.84f,6.41f,ivory);wing(6.41f,6.61f,carbon);
        if(detailed){
            // Conformal elevon hinge caps extending across the hinge gap.
            for(float x:{3.76f,4.22f,5.18f,5.57f,6.05f}){
                auto hinge=[&](float chord,float width,float height){
                    return section(x+width,chord,0)+V(0,height,0);
                };
                const auto y=.44f-.05f*x;
                for(float s:{-1.f,1.f}){
                    V a=hinge(.66f,s*.052f,.44f*y),b=hinge(.764f,s*.072f,.425f*y+.022f);
                    V c=hinge(.876f,s*.047f,.19f*y);
                    face(a,b,hinge(.764f,0,.53f*y+.029f),hinge(.66f,0,.45f*y),titanium);
                    face(b,c,hinge(.876f,0,.2f*y),hinge(.764f,0,.53f*y+.029f),steel);
                }
            }
        }
        const V nav=sign>0?V(1,.05,.02):V(.01,.9,.43);
        const V tip=section(6.61f,1,0);
        pod(tip,tip+V(0,0,1.43f),.11f,.11f,.06f,.06f,steel,8);
        pod(tip,tip-V(0,0,.103f),.106f,.106f,0,0,nav,8,Lamp);
        pod(tip+V(0,0,1.43f),tip+V(0,0,1.59f),.06f,.06f,0,0,nav,8,Lamp);
        // Canted rudders with dark hinges and protected leading edges.
        auto fin=[&](float s,float t,V color){
            auto fore=[&](float y){return pt(3.28f+.42f*y,y,-.33f-1.49f*y);};
            auto aft=[&](float y){return pt(3.28f+.42f*y,y,-4.07f-.4f*y);};
            auto a=fore(s),b=fore(t),c=aft(t),d=aft(s),h=pt(.13f,0,0);
            for(V side:{V(0),h}){
                auto panel=[&](float u,float v,V tint){
                    face(side+glm::mix(a,d,u),side+glm::mix(b,c,u),
                         side+glm::mix(b,c,v),side+glm::mix(a,d,v),tint,Enamel);
                };
                if(!detailed){panel(0,1,color);continue;}
                panel(0,.1f,steel); panel(.1f,.74f,color);
                panel(.74f,.78f,carbon); panel(.78f,1,s<1?ceramic:color);
            }
            face(c,d,d+h,c+h,steel);face(a,b,b+h,a+h,carbon);
            if(t==2.39f)face(b,c,c+h,b+h,color);
        };
        fin(-.26f,.63f,steel);fin(.63f,1.82f,ivory);
        fin(1.82f,2.14f,orange);fin(2.14f,2.39f,carbon);
        if(detailed){
            // Split orbital roundel and ascent chevron on each outboard fin.
            auto insignia=[&](float u,float v,float lift=.005f){
                const float y=1.21f+v;
                return pt(3.41f+.42f*y+lift,y,-3.112f+u-.58f*v);
            };
            auto ring=[&](int i,float radius){
                const float a=i*6.2831853f/32;
                return insignia(radius*std::cos(a),radius*std::sin(a));
            };
            for(int i=0;i<32;++i){
                if(i==4 || i==20)continue;
                face(ring(i,.29f),ring(i+1,.29f),ring(i+1,.34f),ring(i,.34f),i<4 || i>20?carbon:steel,Matte);
            }
            for(float s:{-1.f,1.f})
                face(insignia(0,.416f,.009f),insignia(s*.197f,-.174f,.009f),
                     insignia(s*.08f,-.09f,.009f),insignia(0,.112f,.009f),orange,Matte);
            // Flush rudder knuckles and a cap rail with a narrow formation light.
            for(float y:{.80f,1.50f,1.975f}){
                float z=glm::mix(-.33f-1.49f*y,-4.07f-.4f*y,.762f);
                pod(pt(3.345f+.42f*y,y,z+.111f),pt(3.345f+.42f*y,y,z-.105f),.09f,.05f,.09f,.05f,steel,8);
            }
            const auto tail=pt(4.3488f,2.347f,-5.006f);
            pod(tail,tail+V(0,0,.59f),.085f,.056f,.079f,.045f,titanium,8);
            pod(tail,tail-V(0,0,.057f),.08f,.051f,0,0,ice,8,Lamp);
        }
        }
        const auto nacelle=batch.size();
        // The nacelle's last station meets the nozzle flange.
        auto engine=[&](float z,float r,float end,float q,V color,int material=Metal){
            const auto first=batch.size();
            pod(pt(2.52f,.03f,z),pt(2.52f,.03f,end),r,r,q,q,color,detailed?36:12,material);
            // Flatten only the buried inner arc of each engine casing.
            // Leave the round intake and nozzle flange at their true radii.
            for(auto i=first;i<batch.size();++i)
                batch[i].position.x=sign*glm::max(wall+.02f,sign*batch[i].position.x);
        };
        // Rounded intake lip and recessed stators around the braking jet.
        if(detailed){
            engine(2.91f,.18f,2.31f,.226f,steel);
            engine(2.31f,.226f,2.28f,.514f,carbon);
            engine(2.28f,.514f,2.53f,.49f,steel);
            engine(2.53f,.49f,2.59f,.54f,titanium);
            engine(2.59f,.54f,2.52f,.59f,ceramic);
        }else{
            engine(2.52f,.59f,2.53f,.21f,carbon);
            engine(2.53f,.21f,2.91f,.16f,steel);
        }
        engine(2.52f,.59f,2.16f,.65f,carbon);
        engine(2.16f,.65f,.85f,.93f,ceramic,Enamel);engine(.85f,.93f,.57f,.98f,orange,Enamel);
        engine(.57f,.98f,-.97f,1.075f,ivory,Enamel);
        engine(-.97f,1.075f,-1.04f,1.075f,steel);
        engine(-1.04f,1.075f,-2.85f,1.12f,ivory,Enamel);engine(-2.85f,1.12f,-3.17f,1.12f,carbon,Thermal);
        engine(-3.17f,1.12f,-4.12f,1.04f,ivory,Enamel);engine(-4.12f,1.04f,-4.29f,.94f,orange);
        if(detailed)for(int i=0;i<18;++i){
            auto radial=[&](float u,float r,float z){
                float a=6.2831853f*(i+u)/18;
                return pt(2.52f+r*std::cos(a),.03f+r*std::sin(a),z);
            };
            face(radial(0,.20f,2.32f),radial(.56f,.20f,2.42f),
                 radial(.98f,.515f,2.42f),radial(.42f,.515f,2.32f),titanium);
        }
        // Raised cooling ducts break up the long nacelles in chase view.
        // The lower edges bury into the casing at both tapered ends.
        auto ductPanel=[&](float z,float width,float h,float end,float w,float y,V color){
            auto front=[&](float offset){return pt(2.52f+offset*width,h,z);};
            auto back=[&](float offset){return pt(2.52f+offset*w,y,end);};
            face(front(-1),front(1),back(1),back(-1),color);
            for(float side:{-1.f,1.f})
                face(front(side),back(side),pt(2.52f+side*(w+.082f),.88f,end),
                     pt(2.52f+side*(width+.082f),.88f,z),ceramic);
        };
        ductPanel(.44f,.13f,.94f,-.98f,.27f,1.19f,steel);
        ductPanel(-.98f,.27f,1.19f,-3.17f,.27f,1.19f,carbon);
        ductPanel(-3.17f,.27f,1.19f,-3.97f,.19f,.98f,titanium);
        for(int i=0;i<7;++i){
            float z=-1.05f-.3f*i;
            face(pt(2.27f,1.19f,z),pt(2.77f,1.19f,z),
                 pt(2.77f,1.28f,z-.19f),pt(2.27f,1.28f,z-.19f),i==6?orange:titanium);
        }
        if(suite){
            for(auto k=nacelle;k<batch.size();++k)batch[k].position.x+=offset*sign;
        }else{
        // Paired dorsal radiators and recessed louvers. The fairings return
        // flush with the roof well aft of the pilot's field of view.
        pod(pt(.53f,roof,-4.69f),pt(.53f,roof+.045f,-4.15f),.32f,.06f,.5f,.2f,steel,8);
        pod(pt(.53f,roof+.045f,-4.15f),pt(.53f,roof+.045f,-1.53f),.5f,.2f,.5f,.2f,ceramic,8);
        pod(pt(.53f,roof+.045f,-1.53f),pt(.53f,roof,-.54f),.5f,.2f,.23f,.04f,ivory,8);
        box(pt(.53f,roof+.219f,-2.84f),{.192f,.017f,1.19f},dark);
        if(detailed)for(int j=0;j<9;++j){
            float z=-3.89f+j*.26f;
            box(pt(.53f,roof+.243f,z),{.173f,.023f,.063f},steel);
        }
        }
    }
    // External service covers stay outside the sliding door pockets.
    for(float sign:{-1.f,1.f}){
        auto pt=[&](float x,float y,float z){return V(sign*x,y,z);};
        // A pair of luminous approach guides brackets the pressure seal.
        // The reader stays on the outboard face, clear of the mating area.
        box(pt(1.045f,.025f,-4.971f),{.074f,1.073f,.042f},carbon,Thermal);
        for(float y:{-.86f,-.40f,.06f,.52f,.94f}){
            box(pt(1.045f,y,-5.024f),{.061f,.142f,.011f},titanium,Metal);
            box(pt(1.045f,y,-5.04f),{.019f,.116f,.005f},ice,Lamp);
            if(detailed)for(float d:{-1.f,1.f})
                box(pt(1.045f+d*.042f,y,-5.039f),{.005f,.092f,.004f},carbon);
        }
        box(pt(1.34f,.04f,-4.908f),{.171f,1.039f,.018f},steel);
        box(pt(1.34f,.67f,-4.933f),{.138f,.375f,.017f},ceramic);
        box(pt(1.34f,-.69f,-4.933f),{.138f,.264f,.017f},titanium);
        box(pt(1.315f,-.155f,-4.94f),{.133f,.163f,.022f},carbon);
        if(detailed)box(pt(1.315f,-.155f,-4.962f),{.149f,.207f,.013f},carbon,Cabin);
        box(pt(1.34f,.936f,-4.959f),{.092f,.036f,.012f},ice,Lamp);
        box(pt(1.34f,-.817f,-4.96f),{.136f,.055f,.015f},orange);
        face(pt(1.1f,1.126f,-4.943f),pt(1.56f,1.126f,-4.943f),
             pt(1.34f,1.51f,-4.943f),pt(.911f,1.51f,-4.943f),ceramic);
        box(pt(1.151f,1.307f,-4.954f),{.121f,.04f,.013f},orange);
    }
    ExplorerSeats::Append(batch,detailed,hasSeats);
    const auto jets=batch.size();
    if(airframe!=Airframe::CarrierDeck)ExplorerNozzles::Append(batch,detailed);
    if(suite)for(auto k=jets;k<batch.size();++k){
        auto& x=batch[k].position.x;
        x+=glm::sign(x)*LuxuryMesh::engineOffset;
    }
    doors=int(batch.size());
    for(int leaf=0;leaf<ExplorerCabin::leafCount;++leaf){
        const float s=leaf<2?-1.f:1.f;
        const float start=ExplorerCabin::leafPitch*(leaf%2);
        const float x=s*(start+ExplorerCabin::leafWidth*.5f);
        const float z=ExplorerCabin::sill+(leaf%2?.089f:.031f);
        // Recess the returns on separate tracks, with a light trap at the overlap.
        box({x,.040f,z},{ExplorerCabin::leafWidth*.5f,1.07f,.012f},detailed?carbon:ivory,Cabin);
        const float lip=leaf%2?start+.013f:ExplorerCabin::leafWidth-.013f;
        box({s*lip,.040f,z+(leaf%2?-.015f:.015f)},{.023f,1.07f,.007f},carbon,Cabin);
        if(detailed){
            PressureSkin(face,s,start,z,ivory,suite?bezel:V(.28,.37,.44),suite?accent:V(.94,.26,.044));
            FleetArt::Append(batch,1,{x,0,z});
        }
    }
    ramp=int(batch.size());
    // Telescoping ramp is transformed about the sill at draw time.
    // Bevel the last 75 cm into the ground plane. A rectangular end cap
    // would bury the underside and leave a hard step at the tip.
    box({0,-.057f,-2.625f},{ExplorerCabin::rampHalfWidth,.057f,2.625f},titanium,Cabin);
    const V r(ExplorerCabin::rampHalfWidth,0,0),heel(0,0,-5.25f),toe(0,0,-6);
    const V low=heel-V(0,.114f,0);
    face(heel-r,heel+r,toe+r,toe-r,titanium,Cabin);
    face(low+r,low-r,toe-r,toe+r,titanium,Cabin);
    for(float side:{-1.f,1.f}){
        const auto edge=side*r;
        for(auto p:{heel+edge,low+edge,toe+edge})
            batch.push_back({p,V(side,0,0),titanium,0,float(Cabin)});
    }
    if(detailed){
        for(int j=0;j<24;++j)
            box({0,.006f,-.13f-.25f*j},{.85f,.007f,.071f},dark,Cabin);
    }else face({-.85f,.013f,0},{.85f,.013f,0},{.85f,.013f,-6},{-.85f,.013f,-6},steel,Cabin);
    for(float s:{-1.f,1.f}){
        box({s*.886f,.037f,-2.935f},{.048f,.049f,2.935f},orange,Cabin);
        for(int j=0;j<8;++j){
            const float z=-.34f-j*.75f;
            if(detailed)box({s*.886f,.086f,z},{.018f,.003f,.22f},ice,Lamp);
            else face({s*.868f,.089f,z-.22f},{s*.904f,.089f,z-.22f},
                      {s*.904f,.089f,z+.22f},{s*.868f,.089f,z+.22f},ice,Lamp);
        }
    }
}
}
