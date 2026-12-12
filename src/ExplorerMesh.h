#pragma once
#include "AstronautMesh.h"
#include "ExplorerCabin.h"
#include <cmath>

namespace ExplorerMesh {
// Static sections run from the engine deck (-Z) to the bow (+Z), in metres.
// Bake each level into the shared suit buffer once. The distant exterior
// keeps the same moving ranges but strips out the walkable cabin fittings.
inline void Append(std::vector<AstronautMesh::Vertex>& batch,int& doors,int& ramp,bool detailed=true){
    using namespace AstronautMesh;
    using V=glm::vec3;
    const V ivory(.84,.87,.9),titanium(.31,.37,.45),carbon(.038,.057,.085);
    const V orange(.95,.21,.038),glass(.025,.18,.26),ice(.3,.8,1);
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
            }else face(p,q,point(b,bx,by,j+1),point(b,bx,by,j),tint,material);
        }
    };
    // Walkable pressure shell. The cockpit windscreen and the stern
    // hatch are actual openings in the geometry.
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
    constexpr int cabin=6;
    const V cyan(.085,.63,.9),amber(1,.36,.037),teal(.02,.2,.29);
    auto keypad=[&](float side,bool inside){
        const V center=ExplorerCabin::HatchPad(side,inside);
        const float w=inside?.1075f:.14f;
        const V normal(0,0,inside?1.f:-1.f);
        // The face sits ahead of the sliding panels on both sides.
        box(center-normal*.047f,{w,.18f,.022f},orange,cabin);
        box(center-normal*.025f,{w-.012f,.165f,.014f},carbon,cabin);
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
    const float deck=ExplorerCabin::deck;
    box({0,deck-.13f,-.9f},{1.53f,.13f,3.9f},dark,cabin);
    box({0,1.39f,-.93f},{1.38f,.12f,3.87f},titanium,cabin);
    if(detailed)for(int j=0;j<10;++j){
        float z=-4.405f+j*.77f;
        box({0,deck+.013f,z},{.75f,.013f,.372f},lining,cabin);
        // Stamped tread and inlaid edge markers only need their visible faces.
        for(float s:{-1.f,1.f}){
            auto tread=[&](float x,float offset){return V(s*x,deck+.028f,z+offset);};
            for(int i=-3;i<=3;++i){
                float t=i*.087f;
                face(tread(.04f,t),tread(.52f,t-.067f),tread(.52f,t-.049f),tread(.04f,t+.018f),dark,cabin);
            }
            face(tread(.60f,-.34f),tread(.705f,-.34f),tread(.705f,.34f),tread(.60f,.34f),titanium,cabin);
        }
    }
    for(float s:{-1.f,1.f}){
        // Chamfered shoulders, split maintenance panels and deck lighting.
        for(int j=0;j<(detailed?6:2);++j){
            float a=-4.78f+1.30f*j,b=(!detailed && j==1)?3.f:a+1.28f;
            face({1.64f*s,.88f,a},{1.36f*s,1.52f,a},{1.36f*s,1.52f,b},{1.64f*s,.88f,b},j==0?orange:ivory);
            if(!detailed){
                face({0,1.55f,a},{s*1.36f,1.55f,a},{s*1.36f,1.55f,b},{0,1.55f,b},j==0?orange:ivory);
                face({s*1.63f,-1.19f,a},{s*1.63f,1.09f,a},{s*1.63f,1.09f,b},{s*1.63f,-1.19f,b},titanium,cabin);
                continue;
            }
            box({s*.69f,1.53f,(a+b)/2},{.669f,.022f,.634f},j==0?orange:ivory);
            box({s*1.46f,-.05f,(a+b)/2},{.17f,1.14f,.65f},titanium,cabin);
            box({s*1.277f,.06f,(a+b)/2},{.022f,.97f,.62f},lining,cabin);
            float z=(a+b)/2;
            box({s*1.236f,.41f,z},{.025f,.35f,.5f},dark,cabin);
            if(j%2==0){
                // Slanted louvres over the return ducts.
                for(int k=-2;k<=2;++k){
                    float y=.41f+k*.112f;
                    face({s*1.21f,y+.035f,z-.435f},{s*1.175f,y-.02f,z-.435f},
                         {s*1.175f,y-.02f,z+.435f},{s*1.21f,y+.035f,z+.435f},titanium,cabin);
                }
            }else{
                for(float end:{-.235f,.235f}){
                    box({s*1.204f,.41f,z+end},{.016f,.306f,.221f},titanium,cabin);
                    box({s*1.18f,.25f,z+end},{.015f,.034f,.096f},carbon,cabin);
                    box({s*1.159f,.25f,z+end},{.009f,.012f,.063f},lining,cabin);
                }
            }
            box({s*1.2f,.06f,a},{.082f,1.16f,.046f},carbon,cabin);
            face({s*1.117f,.82f,a-.046f},{s*.76f,1.222f,a-.046f},
                 {s*.76f,1.222f,a+.046f},{s*1.117f,.82f,a+.046f},titanium,cabin);
            box({s*.88f,1.23f,z},{.093f,.05f,.57f},dark,cabin);
            box({s*.88f,1.179f,z},{.054f,.009f,.50f},V(.79f,1.1f,1.3f),Lamp);
            box({s*.83f,deck+.024f,(a+b)/2},{.024f,.013f,.55f},V(.02f,.44f,.58f),Lamp);
            box({s*1.195f,-.46f,(a+b)/2},{.022f,.041f,.49f},orange,cabin);
        }
        box({1.277f*s,.09f,-4.8f},{.337f,1.29f,.091f},ivory);
        box({1.058f*s,.02f,-4.91f},{.045f,1.09f,.021f},carbon);
        box({1.058f*s,.06f,-4.94f},{.021f,.95f,.022f},ice,Lamp);
        if(!detailed)continue;
        box({1.18f*s,.29f,-4.685f},{.038f,.127f,.056f},titanium,cabin);
        keypad(s,true);
        // Recessed side banks with paired tactile keys and lit indicators.
        box({s*.99f,-.49f,1.86f},{.22f,.55f,.95f},dark,cabin);
        box({s*.99f,.08f,1.88f},{.19f,.022f,.69f},carbon,cabin);
        // Forearm pads rest on the console rails, clear of the centre aisle.
        for(float z:{1.24f,1.59f})
            box({s*.923f,.125f,z},{.098f,.026f,.044f},titanium,cabin);
        box({s*.923f,.155f,1.415f},{.126f,.012f,.285f},dark,cabin);
        box({s*.923f,.17f,1.415f},{.119f,.005f,.277f},orange,cabin);
        for(float z:{1.285f,1.545f}){
            const V base(s*.923f,.175f,z),top=base+V(0,.058f,0);
            const V u(.118f,0,0),v(0,0,.128f),x(.094f,0,0),y(0,0,.104f);
            face(top-x-y,top-x+y,top+x+y,top+x-y,dark,cabin);
            for(float k:{-1.f,1.f}){
                face(base+k*u-v,base+k*u+v,top+k*x+y,top+k*x-y,carbon,cabin);
                face(base+k*v-u,base+k*v+u,top+k*y+x,top+k*y-x,carbon,cabin);
            }
        }
        for(int j=0;j<5;++j){
            float z=1.80f+j*.13f;
            for(float x:{.887f,1.007f})
                box({s*x,.115f,z},{.047f,.014f,.051f},j==1?orange:titanium,cabin);
            box({s*1.115f,.107f,z},{.018f,.006f,.044f},j==1?amber:cyan,Lamp);
        }
        box({s*1.2f,.66f,2.83f},{.11f,.83f,.12f},titanium);
        box({s*.544f,.57f,2.89f},{.025f,.79f,.045f},carbon);
    }
    box({0,1.315f,-4.8f},{1.4f,.195f,.099f},titanium);
    if(detailed)for(int j=0;j<6;++j){
        float z=-4.1f+j*1.27f;
        box({0,1.254f,z},{.61f,.03f,.61f},dark,cabin);
        box({0,1.216f,z},{.56f,.022f,.57f},titanium,cabin);
        for(int k=-2;k<=2;++k)box({k*.125f,1.188f,z},{.041f,.008f,.43f},carbon,cabin);
        for(float s:{-1.f,1.f}){
            box({s*1.186f,.88f,z},{.026f,.062f,.27f},dark,cabin);
            box({s*1.15f,.88f,z-.11f},{.017f,.021f,.094f},j%2?ice:orange,Lamp);
        }
    }
    box({0,1.3f,-4.91f},{.78f,.034f,.018f},ice,Lamp);
    box({0,-.59f,2.73f},{1.4f,.58f,.19f},dark,cabin);
    box({0,.019f,2.62f},{1.15f,.054f,.24f},titanium,cabin);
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
            face(point(a*outer,-.14f),point(b*outer,-.14f),point(b*outer,-.024f),point(a*outer,-.024f),dark,cabin);
            face(point(a*outer,-.024f),point(b*outer,-.024f),point(b*frame,0),point(a*frame,0),titanium,cabin);
            plate(a*P(.266f,.119f),P(.005f),.002f,lining,cabin);
        }
        plate(P(0),outer,-.14f,dark,cabin);
        plate(P(0),frame,0,carbon,cabin);
        plate(P(0),{.242f,.108f},.002f,V(.001,.008,.018));
        for(int i=-3;i<=3;++i)
            plate({i*.059f,-.125f},{.021f,.006f},.003f,i==-3?cyan:titanium,i==-3?Lamp:cabin);
        for(float s:{-1.f,1.f}){
            for(int i=-2;i<=2;++i)
                plate({s*.264f,i*.039f},{.011f,.013f},.003f,i==2?orange:lining,cabin);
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
    const V ceramic(.61f,.69f,.75f),steel(.16f,.22f,.29f);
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
        // Continuous chines tie the canopy to the heat shield. Leave the
        // forward pane open, with the coaming below the pilot's sightline.
        struct Bow { V roof,sill,chine,keel; };
        const Bow cabinFront{pt(1.36f,1.51f,2.94f),pt(1.63f,.27f,3.f),
                             pt(1.63f,-1.19f,3.f),pt(1.53f,-1.31f,3.f)};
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
            face(a.sill,b.sill,lowB,lowA,radome?steel:orange);
            face(lowA,lowB,b.chine,a.chine,radome?carbon:ivory);
            face(a.chine,b.chine,b.keel,a.keel,steel);
            face(a.keel,b.keel,center(b.keel),center(a.keel),carbon);
            face(a.roof,b.roof,b.sill,a.sill,radome?steel:glass,radome?Metal:Visor);
            if(panel==Panel::Window)
                face(a.roof,b.roof,b.roof-pt(.05f,0,0),a.roof-pt(.07f,0,0),carbon);
            else
                face(a.roof,b.roof,center(b.roof),center(a.roof),radome?carbon:ivory);
        };
        bow(cabinFront,brow,Panel::Roof);
        bow(brow,nose,Panel::Window);
        bow(nose,cap,Panel::Radome);
        face(cap.roof,cap.sill,center(cap.sill),center(cap.roof),titanium);
        face(cap.sill,cap.chine,center(cap.chine),center(cap.sill),carbon);
        face(cap.chine,cap.keel,center(cap.keel),center(cap.chine),titanium);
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
        gear(2.46f,-.98f,-3.42f,2.95f);
        gear(1.39f,-1.22f,1.64f,1.99f);
        // Loft a cambered section across the crank and upturned tip.
        // The last fifth of the chord forms the split elevons.
        auto section=[&](float x,float chord,float height){
            float tip=glm::max(0.f,x-5.76f);
            float y=.16f-.073f*x+.82f*tip;
            float front=4.8f-1.17f*x-.43f*tip,back=-3.18f-.205f*x-.31f*tip;
            return pt(x,y+(.44f-.05f*x)*height,glm::mix(front,back,chord));
        };
        auto wing=[&](float start,float end,V color){
            auto strip=[&](float a,float h,float b,float k,V tint){
                face(section(start,a,h),section(end,a,h),section(end,b,k),section(start,b,k),tint);
            };
            if(!detailed){
                strip(0,0,.33f,.72f,color);
                strip(.33f,.72f,1,-.11f,color);
                strip(1,-.11f,.33f,-.71f,steel);
                strip(.33f,-.71f,0,0,titanium);
                return;
            }
            strip(0,0,.06f,.48f,titanium);
            strip(.06f,.48f,.33f,.72f,color);
            strip(.33f,.72f,.765f,.39f,color);
            strip(.765f,.39f,.79f,.35f,carbon);
            strip(.79f,.35f,.958f,.08f,(start<4.42f || start>=5)?ceramic:color);
            strip(.958f,.08f,1,-.11f,steel);
            strip(1,-.11f,1,-.49f,start==4.58f?orange:carbon);
            strip(1,-.49f,.33f,-.71f,steel);
            strip(.33f,-.71f,0,0,titanium);
        };
        wing(1.55f,3.84f,ceramic);wing(3.84f,4.42f,ivory);
        wing(4.42f,4.58f,carbon);wing(4.58f,5,orange);
        wing(5,5.76f,ivory);wing(5.76f,5.84f,steel);
        wing(5.84f,6.41f,ivory);wing(6.41f,6.61f,carbon);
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
                         side+glm::mix(b,c,v),side+glm::mix(a,d,v),tint);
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
        // Keep the throat axis in sync with the throttle falloff in Astronaut.
        constexpr int exhaust=5;
        auto engine=[&](float z,float r,float end,float q,V color,int material=Metal){
            pod(pt(2.52f,.03f,z),pt(2.52f,.03f,end),r,r,q,q,color,detailed?36:12,material);
        };
        // Rounded intake lip, recessed stators and a central spinner.
        if(detailed){
            engine(2.91f,.12f,3.08f,0,carbon);
            engine(2.91f,.12f,2.31f,.226f,steel);
            engine(2.31f,.226f,2.28f,.514f,carbon);
            engine(2.28f,.514f,2.53f,.49f,steel);
            engine(2.53f,.49f,2.59f,.54f,titanium);
            engine(2.59f,.54f,2.52f,.59f,ceramic);
        }else{
            engine(2.52f,.59f,2.53f,.21f,carbon);
            engine(2.53f,.21f,3.08f,0,steel);
        }
        engine(2.52f,.59f,2.16f,.65f,carbon);
        engine(2.16f,.65f,.85f,.93f,ceramic);engine(.85f,.93f,.57f,.98f,orange);
        engine(.57f,.98f,-.97f,1.075f,ivory);
        engine(-.97f,1.075f,-1.04f,1.075f,steel);
        engine(-1.04f,1.075f,-2.85f,1.12f,ivory);engine(-2.85f,1.12f,-3.17f,1.12f,carbon);
        engine(-3.17f,1.12f,-4.12f,1.04f,ivory);engine(-4.12f,1.04f,-4.29f,.94f,orange);
        engine(-4.29f,.94f,-4.85f,.82f,carbon);
        if(detailed){
            engine(-4.36f,.96f,-4.47f,.945f,titanium);
            engine(-4.62f,.91f,-4.73f,.895f,titanium);
            engine(-4.85f,.82f,-5.46f,1.01f,dark);
            engine(-5.46f,1.01f,-5.49f,.78f,carbon);
        }else{
            engine(-4.85f,.82f,-5.46f,1.055f,steel);
            engine(-5.46f,1.055f,-5.56f,.98f,ceramic);
            engine(-5.56f,.98f,-5.49f,.78f,steel);
        }
        // The intake vanes and stepped ceramic nozzle petals share the
        // same rotational spacing. Keep the exhaust core exposed.
        if(detailed)for(int i=0;i<18;++i){
            auto radial=[&](float u,float r,float z){
                float a=6.2831853f*(i+u)/18;
                return pt(2.52f+r*std::cos(a),.03f+r*std::sin(a),z);
            };
            auto petal=[&](float r,float z,float q,float end,V tint){
                face(radial(.09f,r,z),radial(.91f,r,z),
                     radial(.91f,q,end),radial(.09f,q,end),tint);
            };
            face(radial(0,.20f,2.32f),radial(.56f,.20f,2.42f),
                 radial(.98f,.515f,2.42f),radial(.42f,.515f,2.32f),titanium);
            petal(.874f,-4.88f,1.055f,-5.43f,i%2?steel:titanium);
            petal(1.055f,-5.43f,.979f,-5.56f,i%3?ceramic:ivory);
            petal(.979f,-5.56f,.856f,-5.54f,i%3?steel:orange);
            petal(.856f,-5.54f,.81f,-5.48f,carbon);
            face(radial(.42f,.76f,-5.49f),radial(.58f,.76f,-5.49f),
                 radial(.59f,.54f,-5.21f),radial(.41f,.54f,-5.21f),steel);
        }
        engine(-5.49f,.78f,-5.45f,.73f,titanium);
        engine(-5.45f,.73f,-5.15f,.54f,ice,exhaust);
        engine(-5.15f,.54f,-5.13f,.465f,carbon);
        engine(-5.13f,.465f,-5.16f,.412f,titanium);
        engine(-5.16f,.412f,-5.12f,.341f,carbon);
        engine(-5.12f,.341f,-5.07f,0,ice,exhaust);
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
        // Paired dorsal radiators and recessed louvers. The fairings return
        // flush with the roof well aft of the pilot's field of view.
        pod(pt(.53f,1.51f,-4.69f),pt(.53f,1.51f,-4.15f),.32f,.06f,.5f,.24f,steel,8);
        pod(pt(.53f,1.51f,-4.15f),pt(.53f,1.51f,-1.53f),.5f,.24f,.5f,.24f,ceramic,8);
        pod(pt(.53f,1.51f,-1.53f),pt(.53f,1.51f,-.54f),.5f,.24f,.23f,.04f,ivory,8);
        box(pt(.53f,1.729f,-2.84f),{.192f,.017f,1.19f},dark);
        if(detailed)for(int j=0;j<9;++j){
            float z=-3.89f+j*.26f;
            box(pt(.53f,1.753f,z),{.173f,.023f,.063f},steel);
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
    doors=int(batch.size());
    for(float s:{-1.f,1.f}){
        box({s*.474f,.039f,-4.75f},{.475f,1.086f,.047f},titanium,cabin);
        box({s*.461f,.08f,-4.75f},{.371f,.903f,.058f},lining,cabin);
        box({s*.461f,-.63f,-4.75f},{.371f,.082f,.072f},orange,cabin);
        box({s*.461f,.43f,-4.75f},{.283f,.22f,.077f},carbon,cabin);
        box({s*.461f,.43f,-4.75f},{.238f,.174f,.079f},glass,Visor);
        box({s*.058f,.03f,-4.75f},{.025f,.82f,.081f},dark,cabin);
    }
    ramp=int(batch.size());
    // Telescoping ramp is transformed about the sill at draw time.
    box({0,-.057f,-3},{1.04f,.057f,3},titanium,cabin);
    if(detailed){
        for(int j=0;j<24;++j)
            box({0,.006f,-.13f-.25f*j},{.85f,.007f,.071f},dark,cabin);
    }else face({-.85f,.013f,0},{.85f,.013f,0},{.85f,.013f,-6},{-.85f,.013f,-6},steel,cabin);
    for(float s:{-1.f,1.f}){
        box({s*.989f,.037f,-3},{.054f,.054f,3},orange,cabin);
        for(int j=0;j<8;++j){
            const float z=-.34f-j*.75f;
            if(detailed)box({s*.904f,.02f,z},{.02f,.017f,.22f},ice,Lamp);
            else face({s*.884f,.037f,z-.22f},{s*.924f,.037f,z-.22f},
                      {s*.924f,.037f,z+.22f},{s*.884f,.037f,z+.22f},ice,Lamp);
        }
    }
}
}
