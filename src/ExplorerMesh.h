#pragma once
#include "AstronautMesh.h"
#include "ExplorerCabin.h"
#include "ExplorerNozzles.h"
#include "ExplorerSeats.h"
#include "LuxuryLayout.h"
#include <cmath>

namespace ExplorerMesh {
// These finish IDs are read by the shared suit/vehicle shader in Astronaut.cpp.
enum Finish { Cabin=6, Enamel=9, Thermal=10, Windscreen=11 };
// Static sections run from the engine deck (-Z) to the bow (+Z), in metres.
// Bake each level into the shared suit buffer once. The distant exterior
// keeps the same moving ranges but strips out the walkable cabin fittings.
inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed=true,
                   bool fighter=false,bool passengerSeats=true,bool suite=false){
    const bool hasSeats=!fighter && passengerSeats && !suite;
    using namespace AstronautMesh;
    using V=glm::vec3;
    const V ivory=fighter?V(.065,.086,.126):V(.84,.87,.9);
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
                const auto endQ=point(b,bx,by,j+1),endP=point(b,bx,by,j);
                const auto n=normal((p-a)/rx),m=normal((q-a)/rx);
                for(auto v:{Vertex{p,n,tint,0,float(material)},Vertex{q,m,tint,0,float(material)},
                            Vertex{endQ,m,tint,0,float(material)},Vertex{endQ,m,tint,0,float(material)},
                            Vertex{endP,n,tint,0,float(material)},Vertex{p,n,tint,0,float(material)}})
                    batch.push_back(v);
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
    auto keypad=[&](float side,bool inside){
        const V center=ExplorerCabin::HatchPad(side,inside);
        const float w=inside?.1075f:.14f;
        const V normal(0,0,inside?1.f:-1.f);
        // The face sits ahead of the sliding panels on both sides.
        box(center-normal*.047f,{w,.18f,.022f},orange,Cabin);
        box(center-normal*.025f,{w-.012f,.165f,.014f},carbon,Cabin);
        box(center+V(0,-.118f,0)-normal*.006f,{w*.66f,.021f,.007f},amber,Lamp);
        for(int i=-1;i<=1;++i)for(int j=-1;j<=1;++j){
            const V key=center+V(w*.49f*i,.049f*j,0);
            box(key-normal*.006f,{w*.181f,.018f,.006f},i==0 && j==0?cyan:teal,Lamp);
        }
        // Opposing chevrons mark the split hatch.
        for(float sign:{-1.f,1.f})for(float dy:{-.028f,.028f}){
            V tip=center+V(sign*w*.62f,.118f,0)-normal*.009f;
            V tail=center+V(sign*w*.28f,.118f+dy,0)-normal*.009f;
            V stroke(sign*.014f,0,0);
            face(tail,tip,tip+stroke,tail+stroke,ice,Lamp);
        }
    };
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
        box({1.277f*s,.09f,-4.85f},{.337f,1.29f,.041f},ivory);
        box({1.277f*s,.09f,-4.667f},{.337f,1.29f,.012f},ivory);
        box({1.546f*s,.09f,-4.744f},{.068f,1.29f,.065f},dark,Cabin);
        box({1.058f*s,.02f,-4.91f},{.045f,1.09f,.021f},carbon);
        box({1.058f*s,.06f,-4.94f},{.021f,.95f,.022f},ice,Lamp);
        if(!detailed)continue;
        keypad(s,true);
        // Recessed side banks with paired tactile keys and lit indicators.
        box({s*1.17f,-.49f,1.86f},{.24f,.55f,.95f},slate,Cabin);
        box({s*1.15f,.08f,1.88f},{.255f,.022f,.69f},carbon,Cabin);
        box({s*1.17f,-.45f,.902f},{.197f,.415f,.01f},lining,Cabin);
        box({s*1.17f,-.732f,.886f},{.151f,.014f,.01f},warm,Lamp);
        // Forearm pads rest on the console rails, clear of the centre aisle.
        for(float z:{1.24f,1.59f})
            box({s*1.055f,.125f,z},{.098f,.026f,.044f},titanium,Cabin);
        box({s*1.055f,.155f,1.415f},{.126f,.012f,.285f},dark,Cabin);
        box({s*1.055f,.17f,1.415f},{.119f,.005f,.277f},orange,Cabin);
        for(float z:{1.285f,1.545f}){
            const V base(s*1.055f,.175f,z),top=base+V(0,.058f,0);
            const V u(.118f,0,0),v(0,0,.128f),x(.094f,0,0),y(0,0,.104f);
            face(top-x-y,top-x+y,top+x+y,top+x-y,dark,Cabin);
            for(float k:{-1.f,1.f}){
                face(base+k*u-v,base+k*u+v,top+k*x+y,top+k*x-y,carbon,Cabin);
                face(base+k*v-u,base+k*v+u,top+k*y+x,top+k*y-x,carbon,Cabin);
            }
        }
        for(int j=0;j<5;++j){
            float z=1.80f+j*.13f;
            for(float x:{.991f,1.111f,1.231f})
                box({s*x,.115f,z},{.047f,.014f,.051f},j==1?orange:titanium,Cabin);
            box({s*1.339f,.107f,z},{.018f,.006f,.044f},j==1?amber:cyan,Lamp);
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
    box({0,1.3f,-4.91f},{.78f,.034f,.018f},ice,Lamp);
    box({0,-.59f,2.73f},{1.4f,.58f,.19f},dark,Cabin);
    box({0,.019f,2.62f},{1.15f,.054f,.24f},titanium,Cabin);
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
            return V(panel*.625f+p.x,.216f+p.y,2.566f+.44f*p.y-panel*.16f*p.x-depth);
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
        const P frame(.286f,.141f),outer(.30f,.154f);
        const P corners[]={{-1,-1},{-1,1},{1,1},{1,-1}};
        for(int i=0;i<4;++i){
            P a=corners[i],b=corners[(i+1)%4];
            face(point(a*outer,-.14f),point(b*outer,-.14f),point(b*outer,-.024f),point(a*outer,-.024f),dark,Cabin);
            face(point(a*outer,-.024f),point(b*outer,-.024f),point(b*frame,0),point(a*frame,0),titanium,Cabin);
            plate(a*P(.266f,.119f),P(.005f),.002f,lining,Cabin);
        }
        plate(P(0),outer,-.14f,dark,Cabin);
        plate(P(0),frame,0,carbon,Cabin);
        plate(P(0),{.242f,.108f},.002f,V(.001,.008,.018));
        for(int i=-3;i<=3;++i)
            plate({i*.059f,-.125f},{.021f,.006f},.003f,i==-3?cyan:titanium,i==-3?Lamp:Cabin);
        for(float s:{-1.f,1.f}){
            for(int i=-2;i<=2;++i)
                plate({s*.264f,i*.039f},{.011f,.013f},.003f,i==2?orange:lining,Cabin);
        }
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
                plate({s*.212f,0},{.016f,.01f},.006f,amber);
            }
        }else if(panel>0){
            // Two engine banks with staggered levels and amber limits.
            for(int i=0;i<8;++i){
                float x=(i-3.5f)*.054f+(i<4?-.012f:.012f);
                for(int j=0;j<9;++j){
                    bool active=j<7-(3*i%5);
                    plate({x,-.078f+j*.019f},{.017f,.006f},.005f,j==8?amber:(active?cyan:teal));
                }
            }
        }else{
            // Navigation scope with bearing rings and contact blips.
            for(float r:{.045f,.089f}){
                auto tick=[&](int i){
                    float a=i*6.2831853f/24;
                    return P(std::cos(a),std::sin(a))*r;
                };
                for(int i=0;i<24;++i)line(tick(i),tick(i+1),.003f,teal);
            }
            for(float s:{-1.f,1.f}){
                line({0,.019f},{s*.014f,-.014f},.005f,ice);
                for(int i=-3;i<=3;++i)
                    plate({s*.169f,i*.026f},{.046f-.009f*std::abs(i),.003f},.006f,i==0?cyan:teal);
            }
            plate({-.046f,.028f},P(.006f),.012f,amber);
            plate({.029f,-.066f},P(.004f),.012f,cyan);
        }
    }
    const V ceramic=fighter?V(.116,.16,.22):V(.61f,.69f,.75f);
    const V steel(.16f,.22f,.29f);
    // The landing shocks and diagonal stays lie in the transverse plane.
    auto strut=[&](V a,V b,float radius,V tint){
        const V u=radius*glm::normalize(glm::cross(b-a,V(0,0,1))),v(0,0,radius);
        auto edge=[&](int j){
            float t=j*.78539816f;
            return u*std::cos(t)+v*std::sin(t);
        };
        for(int j=0;j<8;++j){
            V p=edge(j),q=edge(j+1);
            face(a+p,a+q,b+q,b+p,tint);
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
        bow(cabinFront,brow,Panel::Roof);
        bow(brow,nose,Panel::Window);
        // Vesper joins a longer prow at the forward edge of the glazing.
        if(!fighter){
            bow(nose,cap,Panel::Radome);
            face(cap.roof,cap.sill,center(cap.sill),center(cap.roof),titanium);
            face(cap.sill,cap.chine,center(cap.chine),center(cap.sill),carbon);
            face(cap.chine,cap.keel,center(cap.keel),center(cap.chine),titanium);
        }
        if(detailed && !fighter){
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
        auto gear=[&](float x,float y,float z,float track){
            const float ground=-ExplorerCabin::belly;
            V mount=pt(x,y,z),axle=pt(track,ground+(detailed?.28f:.15f),z);
            if(!detailed){
                strut(mount,axle,.15f,titanium);
                strut(pt(1.24f,-1.21f,z),axle,.073f,steel);
                box(pt(track,ground+.11f,z),{.45f,.11f,.69f},steel);
                return;
            }
            auto shock=[&](float t){return glm::mix(mount,axle,t);};
            box(mount,{.26f,.145f,.34f},steel);
            strut(mount,shock(.56f),.16f,titanium);
            strut(shock(.44f),shock(.62f),.18f,carbon);
            strut(shock(.49f),shock(.55f),.185f,orange);
            strut(shock(.6f),axle,.093f,ceramic);
            strut(pt(1.24f,-1.21f,z),axle,.073f,steel);
            pod(axle-V(0,0,.19f),axle+V(0,0,.19f),.157f,.157f,.157f,.157f,carbon,10);
            for(float side:{-1.f,1.f})
                pod(axle+V(0,0,.19f*side),axle+V(0,0,.205f*side),.157f,.157f,0,0,titanium,10);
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
        };
        const float offset=suite?LuxuryMesh::engineOffset:0.f;
        gear(2.46f+offset,-.98f,-3.42f,2.95f+offset);
        gear(1.39f,-1.22f,1.64f,1.99f);
        if(!fighter && !suite){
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
        // External service covers stay outside the sliding door pockets.
        box(pt(1.34f,.04f,-4.908f),{.171f,1.039f,.018f},steel);
        box(pt(1.34f,.67f,-4.933f),{.138f,.375f,.017f},ceramic);
        box(pt(1.34f,-.69f,-4.933f),{.138f,.264f,.017f},titanium);
        box(pt(1.315f,-.155f,-4.94f),{.133f,.163f,.022f},carbon);
        if(detailed)keypad(sign,false);
        box(pt(1.34f,.936f,-4.959f),{.092f,.036f,.012f},ice,Lamp);
        box(pt(1.34f,-.817f,-4.96f),{.136f,.055f,.015f},orange);
        face(pt(1.1f,1.126f,-4.943f),pt(1.56f,1.126f,-4.943f),
             pt(1.34f,1.51f,-4.943f),pt(.911f,1.51f,-4.943f),ceramic);
        box(pt(1.151f,1.307f,-4.954f),{.121f,.04f,.013f},orange);
    }
    if(hasSeats)ExplorerSeats::Append(batch,detailed);
    const auto jets=batch.size();
    ExplorerNozzles::Append(batch,detailed);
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
        // Equal draw ranges on both tracks. The leading leaf overlaps its
        // partner by 10 mm when sealed, with 16 mm between their trims.
        box({x,.05f,z},{ExplorerCabin::leafWidth*.5f,1.06f,.012f},titanium,Cabin);
        if(!detailed)continue;
        box({x,.08f,z},{.197f,.903f,.014f},lining,Cabin);
        box({x,-.63f,z},{.197f,.082f,.016f},orange,Cabin);
        box({x,.43f,z},{.166f,.22f,.018f},carbon,Cabin);
        box({x,.43f,z},{.143f,.193f,.020f},glass,Visor);
        box({s*(start+.021f),.03f,z},{.013f,1.029f,.021f},dark,Cabin);
        box({x,.927f,z},{.114f,.012f,.016f},ice,Lamp);
    }
    ramp=int(batch.size());
    // Telescoping ramp is transformed about the sill at draw time.
    box({0,-.057f,-3},{1.04f,.057f,3},titanium,Cabin);
    if(detailed){
        for(int j=0;j<24;++j)
            box({0,.006f,-.13f-.25f*j},{.85f,.007f,.071f},dark,Cabin);
    }else face({-.85f,.013f,0},{.85f,.013f,0},{.85f,.013f,-6},{-.85f,.013f,-6},steel,Cabin);
    for(float s:{-1.f,1.f}){
        box({s*.989f,.037f,-3},{.054f,.054f,3},orange,Cabin);
        for(int j=0;j<8;++j){
            const float z=-.34f-j*.75f;
            if(detailed)box({s*.904f,.02f,z},{.02f,.017f,.22f},ice,Lamp);
            else face({s*.884f,.037f,z-.22f},{s*.924f,.037f,z-.22f},
                      {s*.924f,.037f,z+.22f},{s*.884f,.037f,z+.22f},ice,Lamp);
        }
    }
}
}
