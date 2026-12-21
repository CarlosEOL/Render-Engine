#pragma once
#include "AstronautMesh.h"
#include "CombatDeck.h"
#include "ExplorerCabin.h"
#include "ShipLandingGear.h"
#include "FleetArt.h"
#include "ExplorerNozzles.h"
#include "FlightEquipment.h"
#include "ExplorerSeats.h"
#include "LyraRamp.h"
#include "LuxuryLayout.h"
#include <array>
#include <cmath>
#include <initializer_list>
#include <iterator>

namespace ExplorerMesh {
// These finish IDs are read by the shared suit/vehicle shader in Astronaut.cpp.
enum Finish { Cabin=6, Enamel=9, Thermal=10, Windscreen=11 };
enum class Airframe { Standard, Ranger, Endurance, CarrierDeck, Escort, Lyra, Kite, Survey };
inline constexpr float escortBrow=CombatDeck::wingBay*.55f;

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
                   ShipLandingGear::Parts* movingGear=nullptr,bool upperHelm=false,
                   const std::array<ExplorerNozzles::Jet,4>& lateral=ExplorerNozzles::sideJets){
    const bool hasSeats=!fighter && passengerSeats && !suite;
    const bool escort=airframe==Airframe::Escort;
    const float extra=escort?CombatDeck::wingBay:0.f;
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
            const V p=center+h,q=center-h;
            face(p-a-b,p+a-b,p+a+b,p-a+b,tint,mat);
            face(q+a-b,q-a-b,q-a+b,q+a+b,tint,mat);
        };
        sides(x,y,z);sides(y,z,x);sides(z,x,y);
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
    const bool patrol=fighter || escort || (tier==FleetArt::Service::Pilot && airframe==Airframe::Endurance);
    const bool utility=tier==FleetArt::Service::Industrial || tier==FleetArt::Service::Carrier;
    FlightEquipment::Console console{{batch,detailed},bezel,fascia,accent,patrol,utility};
    constexpr float deck=ExplorerCabin::deck,ceiling=ExplorerCabin::ceiling;
    constexpr float roof=ceiling+.18f;
    // Extend the pressure cell into the wing roots without scaling seats,
    // hatches or the controls at the pilot's centreline.
    const float wall=ExplorerCabin::liningX+extra,skin=1.63f+extra,roofEdge=1.36f+extra;
    const V shell(.74f,.79f,.80f),slate(.16f,.23f,.28f),warm(1,.60f,.26f);
    if(!suite)box({0,deck-.13f,-.9f},{wall,.13f,3.9f},dark,Cabin);
    if(!suite)box({0,roof-.018f,-.93f},{1.38f+extra,.018f,3.87f},titanium,Cabin);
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
            if(escort){
                box({s*(.85f+.5f*extra),deck+.007f,z},{.5f*extra-.012f,.007f,.372f},dark,Cabin);
                box({s*(.82f+extra),deck+.007f,z},{.013f,.007f,.28f},lining,Cabin);
            }
            box({s*(1.17f+extra),deck+.007f,z},{.32f,.007f,.372f},titanium,Cabin);
            // Flush tie-down tracks and paired battery-backed escape lights.
            for(int i=-2;i<=2;++i){
                const float t=i*.14f;
                face(tread(1.33f+extra,t-.045f),tread(1.39f+extra,t-.045f),
                     tread(1.39f+extra,t+.045f),tread(1.33f+extra,t+.045f),carbon,Cabin);
            }
            box({s*.82f,deck+.007f,z},{.014f,.007f,.31f},j<2?warm:V(.035,.42,.63),Lamp);
        }
    }
    for(float s:{-1.f,1.f}){
        if(!suite){
        // A continuous pressure liner behind the equipment bays. Keep it
        // continuous even across the expansion joints in the armour tiles.
        box({s*(skin+wall)*.5f,-.025f,-.84f},{(skin-wall)*.5f,1.165f,3.84f},dark,Cabin);
        face({s*skin,1.12f,-4.78f},{s*roofEdge,roof,-4.78f},
             {s*roofEdge,roof,3},{s*skin,1.12f,3},dark,Cabin);
        // Cap the canted roof shoulders where the shell meets the flat
        // hatch header and windshield frame. These stay above the leaves.
        for(float end:{-4.78f,2.94f}){
            face({s*(1.34f+extra),1.12f,end},{s*skin,1.12f,end},
                 {s*roofEdge,roof,end},{s*(1.34f+extra),roof,end},titanium,Cabin);
        }
        // Close the wedge between the lining and the sloping windshield post.
        // This sits aft of the pane, leaving the sightline through glass clear.
        face({s*skin,.27f,3.f},{s*skin,1.12f,3.f},
             {s*roofEdge,roof,3.f},{s*roofEdge,roof,2.94f},titanium,Cabin);
        face({s*skin,.27f,3.f},{s*roofEdge,roof,2.94f},
             {s*(1.34f+extra),roof,2.94f},{s*(1.34f+extra),.27f,3.f},carbon,Cabin);
        // Chamfered shoulders, split maintenance panels and deck lighting.
        for(int j=0;j<(detailed?6:2);++j){
            float a=-4.78f+1.30f*j,b=(!detailed && j==1)?3.f:a+1.28f;
            face({(1.647f+extra)*s,1.12f,a},{roofEdge*s,roof+.018f,a},
                 {roofEdge*s,roof+.018f,b},{(1.647f+extra)*s,1.12f,b},j==0?orange:ivory,Enamel);
            if(!detailed){
                face({0,roof+.04f,a},{s*roofEdge,roof+.04f,a},{s*roofEdge,roof+.04f,b},{0,roof+.04f,b},j==0?orange:ivory);
                continue;
            }
            const float mid=(a+b)*.5f;
            box({s*(.69f+extra*.5f),roof+.02f,mid},{.669f+extra*.5f,.022f,.634f},j==0?orange:ivory,Enamel);
            // A narrow removable spine runs between the radiator pods and
            // the sloped shoulders, outside the centre transfer hatch.
            if(j<4){
                const float spine=s*(1.192f+extra);
                box({spine,roof+.044f,mid},{.106f,.006f,.549f},carbon,Thermal);
                box({spine,roof+.051f,mid},{.089f,.006f,.527f},bezel,Enamel);
                for(float d:{-1.f,1.f})
                    box({spine,roof+.059f,mid+d*.452f},{.056f,.003f,.018f},dark);
                box({spine,roof+.059f,mid},{.016f,.003f,.301f},j?slate:accent,j?Metal:Lamp);
            }
            if(j==0)a=-4.60f; // Leave room behind the first rib for the door cassette.
            float z=(a+b)/2;
            const float span=(b-a)*.5f-.045f;
            using UV=glm::vec2;
            // Equipment modules use a common inset rail. Only the front
            // bevel and face are visible after installation in the wall.
            auto mount=[&](float depth,UV p){return V(s*(wall-depth),p.y,z+p.x);};
            auto module=[&](UV p,UV h,float depth,V color){
                const float r=std::min(.103f,std::min(h.x,h.y)*.29f);
                // Paired rounded rectangles form a rolled reveal. Build
                // each front from the centre so the rim has no T-junctions.
                auto corner=[&](int k,float lip){
                    const int j=k%20;
                    const float angle=((j/5)+(j%5)*.25f)*1.57079633f;
                    const UV side(j<5 || j>=15?1.f:-1.f,j<10?1.f:-1.f);
                    return mount(depth-lip,p+side*(h-UV(r))+UV(std::cos(angle),std::sin(angle))*(r+lip));
                };
                for(int k=0;k<20;++k){
                    const V a=corner(k,0),b=corner(k+1,0);
                    face(corner(k,.016f),corner(k+1,.016f),b,a,color*.69f,Cabin);
                    for(auto v:{mount(depth,p),a,b})batch.push_back({v,{-s,0,0},color,0,Cabin});
                }
            };
            auto mark=[&](UV p,UV h,float depth,V color,int material=Cabin){
                const UV x(h.x,0),y(0,h.y);
                face(mount(depth,p-x-y),mount(depth,p+x-y),mount(depth,p+x+y),mount(depth,p-x+y),color,material);
            };
            // Pressure ribs with an ochre grab rail between stations.
            box(mount(.026f,{a-z,.02f}),{.026f,1.16f,.041f},slate,Cabin);
            box(mount(.055f,{a-z,.04f}),{.005f,.92f,.022f},lining,Cabin);
            if((escort && j==2 && s<0) || (airframe==Airframe::Kite && s>0 && (j==1 || j==2))){
                // The gunner's pack recess and Kite's equipment bay need a flat back.
                module({0,-.036f},{span-.018f,.967f},.018f,slate);
            }else if((hasSeats && (j==1 || j==3)) || (airframe==Airframe::Kite && j==1 && s<0)){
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
                    box(mount(.028f,{t*(span-.082f),-.16f}),{.028f,.04f,.026f},titanium,Cabin);
                constexpr float grip=ExplorerCabin::handleDepth,r=ExplorerCabin::handleRadius;
                pod(mount(grip,{.064f-span,-.16f}),mount(grip,{span-.064f,-.16f}),r,r,r,r,orange,8,Cabin);
                // Two independently latched underfloor service accesses.
                for(float t:{-1.f,1.f}){
                    const UV door(t*span*.50f,-.566f);
                    module(door,{span*.5f-.034f,.30f},.018f,lining);
                    mark(door+UV(0,.19f),{.107f,.038f},.021f,dark);
                    box(mount(.035f,door+UV(0,.19f)),{.017f,.015f,.082f},shell,Cabin);
                    for(float u:{-1.f,1.f})
                        mark(door+UV(u*.16f,-.266f),{.036f,.009f},.021f,slate);
                    // Flush pressure vents and a recessed latch indicator.
                    mark(door+UV(0,-.092f),{.152f,.077f},.021f,carbon);
                    for(int i=-2;i<=2;++i)
                        mark(door+UV(0,-.092f+.028f*i),{.14f,.008f},.024f,slate);
                    mark(door+UV(0,.067f),{.063f,.009f},.021f,bezel);
                    mark(door+UV(-.09f,.067f),{.012f,.009f},.021f,accent,Lamp);
                }
                const bool observation=airframe==Airframe::Survey && j>=4;
                if(!observation){
                    module({0,.494f},{span-.032f,.53f},.018f,shell);
                    mark({0,.955f},{span-.065f,.029f},.021f,slate);
                    mark({.14f-span,.955f},{.055f,.009f},.024f,j==0?amber:cyan,Lamp);
                }
                if(observation){
                    // Return air now exits below the observation sill.
                    module({0,.018f},{span-.028f,.073f},.018f,slate);
                    for(int i=-1;i<=1;++i)
                        mark({0,.018f+.026f*i},{span-.085f,.006f},.021f,dark);
                }else if(escort && j==2){
                    // The escort's illuminated planform occupies this bezel.
                    module({0,.45f},{.522f,.377f},.022f,carbon);
                }else if((j==2 && (s>0 || hasSeats)) || (j==3 && s<0)){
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
                        box(mount(.049f,lid+UV(-.124f*t,0)),{.012f,.086f,.016f},titanium,Cabin);
                        for(float d:{-1.f,1.f})
                            box(mount(.044f,lid+UV((span*.5f-.058f)*t,d*.25f)),{.011f,.055f,.017f},slate,Cabin);
                        mark(lid+UV(.024f,.303f),{.088f,.012f},.041f,j%2?orange:teal);
                    }
                }
            }
            // Elliptical ribs run from the locker lintels to a raised vault.
            auto cove=[&](float t,float inset,float end){
                const float angle=t*1.57079633f;
                const float x=(wall-.012f)*std::cos(angle)-.26f*std::sin(angle)*(1-t);
                return V(s*(x-inset*std::cos(angle)),
                         1.064f+(.536f+ExplorerCabin::vault-inset)*std::sin(angle),z+end);
            };
            auto band=[&](float t,float u,float inset,float start,float end,V color,int mat){
                const auto A=cove(t,inset,start),B=cove(u,inset,start),C=cove(u,inset,end),D=cove(t,inset,end);
                if(s>0)face(A,D,C,B,color,mat);else face(A,B,C,D,color,mat);
            };
            constexpr float cut[]={0,.046f,.11f,.18f,.26f,.33f,.365f,.42f,.43f,.475f,.5f,.54f,.62f,.70f,.78f,.84f,.91f,.96f,1};
            for(int k=0;k+1<int(std::size(cut));++k){
                const float a=cut[k],b=cut[k+1];
                const bool recess=k==1 || (k>=7 && k<=9) || k>=15;
                band(a,b,0,-span-.045f,span+.045f,recess?dark:k<5?lining:shell,Cabin);
                for(float d:{-1.f,1.f}){
                    const float end=span+.044f,inner=span+.009f;
                    band(a,b,.026f,d>0?inner:-end,d>0?end:-inner,k==5?bezel:slate,Cabin);
                    face(cove(a,0,d*inner),cove(b,0,d*inner),cove(b,.026f,d*inner),cove(a,.026f,d*inner),lining,Cabin);
                }
            }
            band(.059f,.086f,.004f,-span+.06f,span-.06f,j==0?warm:accent,Lamp);
            band(.338f,.35f,.005f,-span,span,bezel,Cabin);
            band(.434f,.469f,.006f,-span+.027f,span-.027f,V(.72f,1.03f,1.17f),Lamp);
            for(int i=-3;i<=3;++i)
                band(.87f,.933f,.009f,i*.121f-.024f,i*.121f+.024f,lining,Cabin);
        }
        }
        // Hollow jamb, with the control pads fixed to its two skins. The
        // telescoping leaves stack inside the pocket, clear of the nacelles.
        // Terminate the outer jamb above the sliding ramp cassette.
        const float jamb=s*(1.277f+extra*.5f);
        box({jamb,.1725f,-4.85f},{.337f+extra*.5f,1.2075f,.041f},ivory);
        box({jamb,.09f,-4.667f},{.337f+extra*.5f,1.29f,.012f},ivory);
        box({(1.546f+extra)*s,.09f,-4.744f},{.068f,1.29f,.065f},dark,Cabin);
        if(!detailed)continue;
        box({s*1.075f,.29f,-4.645f},{.112f,.205f,.013f},carbon,Cabin);
        // Keep the switch banks forward of the side aisles. The armrests
        // are on the chair itself, leaving room to step around its back.
        console.sideBank(s);
        if(!suite){
            box({s*(1.32f+extra),.72f,2.83f},{.052f,.89f,.12f},titanium,Cabin);
        }
    }
    box({0,(roof+1.12f)*.5f,-4.777f},{1.4f+extra,(roof-1.12f)*.5f,.122f},titanium,Cabin);
    if(detailed && !suite)for(float s:{-1.f,1.f})
        box({s*.105f,ceiling+.093f,-.86f},{.008f,.008f,3.71f},accent,Lamp);
    // Tie the suite floor and both jamb pockets to the ramp threshold.
    box({0,deck-.041f,-4.757f},{1.615f+extra,.044f,.13f},titanium,Cabin);
    if(airframe==Airframe::Lyra){
        // A fold-out panel seats against an inboard seal. A stop across
        // the outside of the header would trap the door as it pivots.
        box({0,1.111f,-4.753f},{1.01f,.028f,.015f},carbon,Cabin);
        for(float s:{-1.f,1.f})
            box({s*.945f,.022f,-4.753f},{.02f,1.068f,.015f},carbon,Cabin);
    }else{
        // Fixed outer stops cover the clearance above and below the leaves.
        // Keep both outside the swept tracks and above the ramp hinge.
        box({0,-1.023f,-4.818f},{1.01f,.036f,.018f},carbon,Cabin);
        box({0,1.113f,-4.818f},{1.01f,.034f,.018f},carbon,Cabin);
    }
    PressureFrame(face,detailed,ivory);
    if(detailed){
        FleetArt::Append(batch,0);
        // LuxuryMesh supplies the suite's tray with the actual serving models.
        if(!suite){
            // Retain the roof strakes. The old internal crossbars sat
            // below the vault and would hang free of the new liner.
            const auto& roofArt=FleetArt::parts[FleetArt::cabin];
            for(size_t i=0;i+2<roofArt.size();i+=3)if(roofArt[i].position.y>roof)
                batch.insert(batch.end(),roofArt.begin()+i,roofArt.begin()+i+3);
            FleetArt::Append(batch,FleetArt::service(fighter?FleetArt::Service::Pilot:tier),{-extra,0,0});
        }
    }
    box({0,-.59f,2.73f},{1.4f+extra,.58f,.19f},dark,Cabin);
    if(detailed){
        console.shelf();
        for(float s:{-1.f,1.f}){
            console.services(s);
            if(upperHelm)console.registerVent(GrandDeck::helmOffset+V(s*.992f,.161f,2.606f),.055f);
        }
    }else box({0,.019f,2.62f},{1.15f,.054f,.24f},bezel,Cabin);
    // Only the surrounds and key caps are static. HelmDisplay draws the
    // instruments from this ship's telemetry in the same panel frame.
    using P=glm::vec2;
    if(detailed)for(int index=0;index<(upperHelm?6:3);++index){
        const int panel=index%3-1;
        const V panelOffset=index>=3?GrandDeck::helmOffset:V(0);
        console.shade(panel,panelOffset);
        auto point=[&](P p,float depth){
            return PilotSeat::Screen(panel,p,depth)+panelOffset;
        };
        auto plate=[&](P center,P half,float depth,V color,int material=Lamp){
            P x(half.x,0),y(0,half.y);
            face(point(center-x-y,depth),point(center-x+y,depth),
                 point(center+x+y,depth),point(center+x-y,depth),color,material);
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
        const Bow cabinFront{pt(roofEdge,roof,2.94f),pt(skin,.27f,3.f),
                             pt(skin,-1.19f,3.f),pt(wall,-1.31f,3.f)};
        const bool rescue=airframe==Airframe::Kite;
        const float taper=escort?escortBrow:rescue?.123f:0.f;
        const Bow brow{pt(1.08f+taper,1.33f,3.88f),pt(1.3f+taper,.21f,3.88f),
                       pt(1.26f+taper,-.63f,3.88f),pt(.94f+taper,-.99f,3.88f)};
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
                if(sign>0)face(p,q,r,s,V(.018f,.088f,.137f),Windscreen);
                else face(s,r,q,p,V(.018f,.088f,.137f),Windscreen);
            }
            if(!radome){
                const V aEdge=a.roof-pt(rescue && panel==Panel::Window?.046f:.064f,0,0),bEdge=b.roof-pt(.046f,0,0);
                face(a.roof,b.roof,bEdge,aEdge,carbon);
                // Continuous curved glazing over the brow, without a bar
                // crossing the pilot's horizon or join at the centre line.
                auto dome=[&](float u,float t){
                    V p=glm::mix(aEdge,bEdge,t);
                    const float lift=panel==Panel::Roof?t:1-t;
                    // Kite's deeper observation bubble curves along the
                    // centreline as well as across it. Both end seals stay flush.
                    const float crown=rescue?.255f*lift+.61f*t*(1-t):.138f*lift;
                    return V(p.x*u,p.y+crown*(1-u*u),p.z);
                };
                const int count=detailed?10:3;
                for(int i=0;i<count;++i){
                    const float u=float(i)/count,v=float(i+1)/count;
                    auto strip=[&](float lo,float hi,V col,int finish){
                        auto A=dome(u,lo),B=dome(u,hi),C=dome(v,hi),D=dome(v,lo);
                        if(sign>0)face(A,B,C,D,col,finish);else face(D,C,B,A,col,finish);
                    };
                    if(panel==Panel::Roof)strip(0,.072f,carbon,Metal);
                    else strip(.91f,1,carbon,Metal);
                    const float lo=panel==Panel::Roof?.072f:0.f,hi=panel==Panel::Roof?1.f:.91f;
                    const int rows=rescue?(detailed?8:3):1;
                    for(int j=0;j<rows;++j)
                        strip(glm::mix(lo,hi,float(j)/rows),glm::mix(lo,hi,float(j+1)/rows),
                              V(.015f,.083f,.14f),Windscreen);
                }
            }else
                face(a.roof,b.roof,center(b.roof),center(a.roof),radome?carbon:ivory,radome?Thermal:Enamel);
        };
        // The Ranger loft already includes its own glazing and ceramic bow.
        const bool ranger=airframe==Airframe::Ranger;
        if(!ranger && !suite){
            bow(cabinFront,brow,Panel::Roof);
            bow(brow,nose,Panel::Window);
        }
        // Vesper joins a longer prow at the forward edge of the glazing.
        if(!fighter && !ranger && !suite){
            bow(nose,cap,Panel::Radome);
            face(cap.roof,cap.sill,center(cap.sill),center(cap.roof),titanium);
            face(cap.sill,cap.chine,center(cap.chine),center(cap.sill),carbon);
            face(cap.chine,cap.keel,center(cap.keel),center(cap.chine),titanium);
        }
        if(detailed && !fighter && !ranger && !suite){
            // Recessed pairs of forward illumination optics in the chines.
            auto projector=[&](float z,float r,float end,float q,V color,int material){
                pod(pt(1.31f+taper,-.185f,z),pt(1.31f+taper,-.185f,end),r,r*.69f,q,q*.69f,color,12,material);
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
        gear(true,1.39f,ShipLandingGear::frontTrack);
        // The fixed bridge rests on the carrier's shoulders. Its hull already
        // supplies the wings, engines and aft skids.
        if(airframe==Airframe::CarrierDeck)continue;
        const float offset=suite?LuxuryMesh::engineOffset:extra;
        gear(false,2.46f+offset,ShipLandingGear::rearTrack+offset);
        if(!fighter && !suite && airframe==Airframe::Standard){
        // Loft a cambered section across the crank and upturned tip.
        // The last fifth of the chord forms the split elevons.
        auto section=[&](float x,float chord,float height){
            // A progressive roll into the tip keeps the low midspan clear
            // of the transverse jets. The navigation pod remains at 6.61 m.
            const float u=glm::clamp((x-3.38f)/3.23f,0.f,1.f);
            const float bow=4.f*u*(1.f-u);
            const float tip=glm::max(0.f,(x-5.03f)/1.58f);
            const float rise=.85f*tip*tip;
            const float y=.16f-.073f*x+.82f*rise;
            const float front=4.8f-1.17f*x-.43f*rise+.49f*bow;
            const float back=-3.18f-.205f*x-.31f*rise+.267f*bow;
            return pt(x,y+(.44f-.05f*x)*height,glm::mix(front,back,chord));
        };
        auto wing=[&](float start,float end,V color){
            auto strip=[&](float a,float h,float b,float k,V tint,int material=Enamel){
                const int cuts=detailed?1+int(5.f*(end-start)):1;
                for(int i=0;i<cuts;++i){
                    const float l=glm::mix(start,end,float(i)/cuts),r=glm::mix(start,end,float(i+1)/cuts);
                    face(section(l,a,h),section(r,a,h),section(r,b,k),section(l,b,k),tint,material);
                }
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
                batch[i].position.x=sign*glm::max(ExplorerCabin::liningX+.02f,sign*batch[i].position.x);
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
        if(detailed){
            engine(2.16f,.65f,1.91f,.723f,ceramic,Enamel);
            engine(1.91f,.723f,1.39f,.842f,ceramic,Enamel);
            engine(1.39f,.842f,.85f,.93f,ceramic,Enamel);
        }else engine(2.16f,.65f,.85f,.93f,ceramic,Enamel);
        engine(.85f,.93f,.57f,.98f,orange,Enamel);
        engine(.57f,.98f,-.16f,1.043f,ivory,Enamel);
        engine(-.16f,1.043f,-.97f,1.075f,ivory,Enamel);
        engine(-.97f,1.075f,-1.04f,1.075f,steel);
        engine(-1.04f,1.075f,-2.85f,1.12f,ivory,Enamel);engine(-2.85f,1.12f,-3.17f,1.12f,carbon,Thermal);
        engine(-3.17f,1.12f,-3.81f,1.093f,ivory,Enamel);
        engine(-3.81f,1.093f,-4.12f,1.04f,ivory,Enamel);
        engine(-4.12f,1.04f,-4.29f,.94f,orange);
        if(!fighter && !suite && airframe==Airframe::Standard){
            // Compound fillet between the cabin shoulder and the engine.
            // The end of the return stays inboard of both dorsal jets.
            struct Shoulder {float z,reach,crest,foot;};
            constexpr Shoulder ribs[]={{-4.53f,1.84f,1.36f,.37f},{-4.22f,2.13f,1.59f,.63f},
                {-3.71f,2.26f,1.72f,.93f},{-2.28f,2.34f,1.83f,1.03f},{-.77f,2.31f,1.78f,.99f},
                {.41f,2.21f,1.66f,.91f},{1.4f,2.11f,1.45f,.65f},{2.05f,2.f,1.13f,.39f},
                {2.27f,1.92f,.87f,.24f}};
            const int steps=detailed?9:3;
            auto shoulder=[&](const Shoulder& r,int i){
                const float t=1.57079633f*i/steps;
                const float root=1.61f-.27f*glm::clamp((r.crest-1.12f)/(roof-1.12f),0.f,1.f);
                return pt(glm::mix(root,r.reach,std::sin(t)),
                          glm::mix(r.foot,r.crest,std::cos(t)),r.z);
            };
            for(int j=1;j<int(std::size(ribs));++j){
                const auto& a=ribs[j-1];const auto& c=ribs[j];
                for(int i=0;i<steps;++i){
                    const auto tint=i==steps-2?orange:i==steps-1?steel:j==2?carbon:ceramic;
                    face(shoulder(a,i),shoulder(c,i),shoulder(c,i+1),shoulder(a,i+1),tint,Enamel);
                }
                face(shoulder(a,steps),shoulder(c,steps),pt(1.61f,c.foot-.26f,c.z),
                     pt(1.61f,a.foot-.26f,a.z),steel,Metal);
            }
            for(int j:{0,int(std::size(ribs))-1}){
                const auto& r=ribs[j];
                const auto base=pt(1.61f,r.foot-.26f,r.z);
                for(int i=0;i<steps;++i){
                    const auto a=shoulder(r,i+(j!=0)),c=shoulder(r,i+(j==0));
                    const auto n=glm::normalize(glm::cross(a-base,c-base));
                    for(V v:{base,a,c})batch.push_back({v,n,steel,0,float(Metal)});
                }
            }
        }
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
        if(offset!=0)for(auto k=nacelle;k<batch.size();++k)batch[k].position.x+=offset*sign;
        if(!suite && airframe!=Airframe::Kite){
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
        if(detailed){
            // Pressure equalizer above the reader and a recessed release
            // below. Neither crosses the adjacent telescoping leaf tracks.
            box(pt(1.34f,.578f,-4.952f),{.111f,.163f,.005f},carbon,Thermal);
            for(int i=-3;i<=3;++i)
                box(pt(1.34f,.578f+i*.042f,-4.962f),{.096f,.012f,.008f},bezel);
            box(pt(1.34f,-.574f,-4.952f),{.111f,.082f,.005f},dark,Thermal);
            for(float d:{-1.f,1.f})
                box(pt(1.34f+d*.077f,-.574f,-4.968f),{.012f,.024f,.014f},bezel);
            box(pt(1.34f,-.574f,-4.984f),{.088f,.012f,.009f},orange,Enamel);
        }
        face(pt(1.1f,1.126f,-4.943f),pt(1.56f,1.126f,-4.943f),
             pt(1.34f,1.51f,-4.943f),pt(.911f,1.51f,-4.943f),ceramic);
        box(pt(1.151f,1.307f,-4.954f),{.121f,.04f,.013f},orange);
    }
    // The helm is instanced independently so the footplates stay fixed
    // while the pan, back and armrests turn together.
    ExplorerSeats::Append(batch,detailed,hasSeats,-2,ExplorerSeats::Helm::Omit,escort);
    const auto jets=batch.size();
    if(airframe!=Airframe::CarrierDeck)ExplorerNozzles::Append(batch,detailed,lateral,extra);
    if(suite)for(auto k=jets;k<batch.size();++k){
        auto& x=batch[k].position.x;
        x+=glm::sign(x)*LuxuryMesh::engineOffset;
    }
    doors=int(batch.size());
    if(airframe==Airframe::Lyra){
        Fleet::Builder leaf{batch,detailed};
        return LyraRamp::Append(leaf,ramp,Cabin,Enamel);
    }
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
    // Separate each tread from the two sliding runners. A broken stripe
    // marks the usable edges and warms to amber near the hinge and toe.
    constexpr float runner=.886f, runnerHalf=.048f, treadHalf=runner-runnerHalf-.015f;
    if(detailed){
        for(int j=0;j<24;++j){
            const float z=-.13f-.25f*j;
            box({0,.006f,z},{treadHalf,.007f,.071f},dark,Cabin);
            for(float s:{-1.f,1.f}){
                const V p(s*(treadHalf-.07f),.015f,z),x(.032f,0,0),d(0,0,.063f);
                face(p-x+d,p+x+d,p+x-d,p-x-d,j<2 || j>=22?amber:bezel,Enamel);
            }
        }
    }else face({-treadHalf,.013f,0},{treadHalf,.013f,0},{treadHalf,.013f,-6},{-treadHalf,.013f,-6},steel,Cabin);
    for(float s:{-1.f,1.f}){
        box({s*runner,.037f,-2.935f},{runnerHalf,.049f,2.935f},orange,Cabin);
        for(int j=0;j<8;++j){
            const float z=-.34f-j*.75f;
            if(detailed)box({s*.886f,.086f,z},{.018f,.003f,.22f},ice,Lamp);
            else face({s*.868f,.089f,z-.22f},{s*.904f,.089f,z-.22f},
                      {s*.904f,.089f,z+.22f},{s*.868f,.089f,z+.22f},ice,Lamp);
        }
    }
}
}
