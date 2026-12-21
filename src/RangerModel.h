#pragma once
#include "EnduranceModel.h"

// Metres about the flight reference point. +Z is prograde, -Z meets the
// Endurance docking lip. A separate glass batch preserves DXR classification.
namespace RangerModel {
using V=glm::vec3;
using Vertices=std::vector<EnduranceModel::Vertex>;
struct Geometry { Vertices hull,glass; };
inline constexpr V pilot{0,.18f,3.92f};

inline Geometry Build(bool detailed,bool crewCabin=false){
    Geometry mesh;
    mesh.hull.reserve(detailed?12000:1000);
    struct Finish { V tint; float roughness,ao=1,metal=0; bool glazing=false; };
    const Finish enamel{{.78f,.808f,.80f},.46f},pearl{{.61f,.66f,.68f},.54f},
        heat{{.036f,.044f,.054f},.84f},seal{{.012f,.017f,.023f},.83f,.61f},
        titanium{{.46f,.52f,.55f},.32f,.94f,1},alloy{{.21f,.24f,.27f},.45f,.78f,1},
        ochre{{.85f,.225f,.042f},.49f},glass{{.027f,.10f,.155f},.095f,.92f,0,true},
        foil{{.83f,.51f,.17f},.35f,.88f,1};
    // Negative visibility selects self-lit lenses in the solid pass. Keep
    // the dark canopy in the dedicated glass batch, even beside a cabin lamp.
    const Finish port{{1.f,.022f,.01f},.24f,-3.2f},starboard{{.012f,1.f,.19f},.24f,-3.2f},
        cabin{{1.f,.59f,.26f},.28f,-1.05f},work{{.65f,.86f,1.f},.19f,-3.6f},
        guidance{{.12f,.74f,1.f},.29f,-1.75f};
    const auto tri=[&](V a,V b,V c,const Finish& f){
        auto& batch=f.glazing?mesh.glass:mesh.hull;
        for(V p:{a,b,c})batch.push_back({p,f.tint,{f.roughness,f.ao,f.metal}});
    };
    const auto quad=[&](V a,V b,V c,V d,const Finish& f){
        tri(a,b,c,f);tri(a,c,d,f);
    };
    // Successive transverse sections give the bow a continuous chine, a low
    // thermal skirt and a raised, narrower pressure cabin between the wings.
    struct Station { float z,span,roof,crown,sill,deck,belt,keel; };
    constexpr Station shuttle[]={
        {-.16f,2.98f,1.26f,1.36f,1.54f,.51f,-.30f,-1.27f},
        { .82f,3.67f,1.34f,1.45f,1.61f,.56f,-.26f,-1.30f},
        {2.05f,3.47f,1.29f,1.56f,1.57f,.55f,-.24f,-1.28f},
        {3.78f,3.02f,1.20f,1.61f,1.49f,.46f,-.22f,-1.23f},
        {4.76f,2.72f,1.11f,1.57f,1.42f,.32f,-.22f,-1.18f},
        {6.44f,2.08f,1.34f, .38f,1.53f,.11f,-.25f,-1.05f},
        {7.96f,1.48f, .96f, .02f,1.16f,-.13f,-.32f,-.79f},
        {8.72f, .83f, .54f,-.24f, .65f,-.31f,-.42f,-.62f}
    };
    // The walkable version wraps the fleet pressure vessel. Widen the swept
    // chines and lengthen the nose without scaling the cockpit or the hatch.
    constexpr Station crew[]={
        {-4.79f,5.13f,1.88f,1.98f,2.57f,.82f,-.30f,-1.36f},
        {-3.20f,6.38f,1.94f,2.03f,2.69f,.86f,-.26f,-1.36f},
        {-1.18f,6.03f,1.91f,2.06f,2.61f,.84f,-.24f,-1.36f},
        { 1.50f,5.28f,1.85f,2.09f,2.52f,.70f,-.22f,-1.36f},
        { 3.03f,4.66f,1.80f,2.02f,2.45f,.52f,-.22f,-1.36f},
        { 5.80f,3.48f,1.96f, .12f,2.21f,-.11f,-.34f,-1.14f},
        { 8.28f,2.41f,1.45f,-.16f,1.78f,-.32f,-.50f,-.96f},
        { 9.52f,1.38f, .82f,-.39f,1.03f,-.49f,-.60f,-.82f}
    };
    const auto& loft=crewCabin?crew:shuttle;
    using Section=std::array<V,7>;
    const auto section=[crewCabin](float sign,const Station& s)->Section{
        // Turn up the thermal skirt just outside the deck, leaving the
        // four downward-facing fleet thrusters exposed below the wing.
        const float keelWidth=crewCabin?glm::min(s.span*.67f,1.68f):s.span*.67f;
        return {V(0,s.crown,s.z),V(sign*s.roof,s.crown-.068f,s.z),
            V(sign*s.sill,s.deck,s.z),V(sign*s.span,s.belt,s.z),
            V(sign*s.span*.965f,s.belt+(s.keel-s.belt)*.34f,s.z),
            V(sign*keelWidth,s.keel+.054f,s.z),V(0,s.keel,s.z)};
    };
    // Inset panels follow the loft. Borders and panes share edge vertices,
    // so there are no coplanar decals or gaps between the windscreen facets.
    const auto panel=[&](V a,V b,V c,V d,V lift,const Finish& rim,const Finish& face,float inset,
                         bool centreSeam=false){
        const auto p=[&](float u,float v){
            return glm::mix(glm::mix(a,b,u),glm::mix(d,c,u),v)+lift;
        };
        const float u=centreSeam?0.f:inset;
        const V e=p(u,inset),f=p(1-inset,inset),g=p(1-inset,1-inset),h=p(u,1-inset);
        quad(a,b,f,e,rim);quad(b,c,g,f,rim);quad(c,d,h,g,rim);
        if(!centreSeam)quad(d,a,e,h,rim);
        quad(e,f,g,h,face);
    };
    // Turned axial fittings. Profiles include their return wall and throat.
    const auto lathe=[&](V origin,int count,float z0,float r0,float z1,float r1,const Finish& f){
        const auto at=[&](int i,float z,float r){
            const float theta=glm::two_pi<float>()*(i%count)/count;
            return origin+V(std::cos(theta)*r,std::sin(theta)*r,z);
        };
        for(int i=0;i<count;++i){
            V a=at(i,z0,r0),b=at(i+1,z0,r0),c=at(i+1,z1,r1),d=at(i,z1,r1);
            tri(a,b,c,f);
            if(r1>0)tri(a,c,d,f);
        }
    };
    for(float side:{-1.f,1.f}){
        for(int i=0;i<7;++i){
            const auto a=section(side,loft[i]),b=section(side,loft[i+1]);
            // Sweep the wing skirt around the pressure cell, leaving the
            // window seams and keel fixed. The leading corners and the
            // trailing edge share the same section with the rescue stripe.
            auto skin=[&](int edge,float v){
                constexpr float fullness[]={.29f,.048f,.024f,.012f,.039f,.042f,.146f};
                V p=glm::mix(a[edge],b[edge],v);
                if(edge==3 || edge==4)
                    p.x+=side*(crewCabin?1.f:.57f)*fullness[i]*4.f*v*(1.f-v);
                return p;
            };
            const int cuts=detailed?6:2;
            const auto wing=[&](float u,float v,float rise){
                const float bow=(crewCabin?.17f:.095f)*glm::min(1.f,(skin(3,v).x-skin(2,v).x)*side*.4f);
                return glm::mix(skin(2,v),skin(3,v),u)+V(0,rise+4.f*u*(1-u)*bow,0);
            };
            for(int k=0;k<6;++k){
                if(k>=2 && k<=4){
                    const int bands=k==2?(detailed?6:2):1;
                    for(int j=0;j<cuts;++j){
                        const float l=float(j)/cuts,r=float(j+1)/cuts;
                        auto point=[&](int band,float v){
                            const float u=float(band)/bands;
                            return k==2?wing(u,v,0):glm::mix(skin(k,v),skin(k+1,v),u);
                        };
                        for(int band=0;band<bands;++band){
                            const auto& paint=k>=3 || i==6?heat:band==bands-1?pearl:enamel;
                            quad(point(band,l),point(band+1,l),point(band+1,r),point(band,r),paint);
                        }
                    }
                    continue;
                }
                const V p=a[k],q=a[k+1],r=b[k+1],s=b[k];
                const bool windscreen=k==0 && i==4;
                const bool sideWindow=k==1 && i>=2 && i<=4;
                if(windscreen || sideWindow){
                    const V recess=windscreen?V(0,-.022f,-.02f):V(-side*.026f,0,0);
                    // The fleet helm is on the centreline. Join the two
                    // panes without putting a mullion in the pilot's view.
                    panel(p,q,r,s,recess,seal,glass,windscreen?.047f:.076f,crewCabin && windscreen);
                    if(sideWindow && i==2 && detailed){
                        // A pair of short overhead strips stops at the rear
                        // cabin window to keep the pilot's sightline clear.
                        const auto lamp=[&](float u,float v){
                            return glm::mix(glm::mix(p,q,u),glm::mix(s,r,u),v)+recess*.48f;
                        };
                        for(float v:{.14f,.53f})
                            quad(lamp(.126f,v),lamp(.18f,v),lamp(.18f,v+.33f),lamp(.126f,v+.33f),cabin);
                    }
                }else if(!detailed || i==6){
                    quad(p,q,r,s,k>=3 || i==6?heat:enamel);
                }else{
                    V n=glm::normalize(glm::cross(s-p,q-p))*side;
                    const auto& paint=k>=4?heat:(i+k)%3==0?pearl:enamel;
                    panel(p,q,r,s,n*.017f,alloy,paint,.015f);
                }
            }
            // Aft pressure bulkhead and the blunt ceramic nose cap.
            if(i==0 || i==6){
                const auto& end=i==0?a:b;
                const V centre(0,(end[0].y+end[6].y)*.5f,end[0].z);
                if(i==0 && crewCabin){
                    // Close the stern around the jamb, leaving the moving
                    // leaves and the full width of the ramp unobstructed.
                    const float z=centre.z,x=1.36f*side;
                    const Section inner{{{0,1.29f,z},{x,1.29f,z},{x,.88f,z},{x,-.3f,z},
                                         {x,-.77f,z},{x,-1.19f,z},{0,-1.19f,z}}};
                    for(int j=0;j<6;++j)quad(inner[j],end[j],end[j+1],inner[j+1],alloy);
                }else for(int j=0;j<6;++j)tri(centre,end[j],end[j+1],i==0?alloy:heat);
            }
            // The tip lens wraps around the chine at the widest section.
            // +Z is forward and the pilot's right points along -X.
            if(i==0 || i==1){
                const auto& nav=side>0?port:starboard;
                const auto lens=[&](float v,int edge){
                    const V tip=skin(3,v);
                    if(edge==0)return wing(.947f,v,.032f);
                    if(edge==1)return tip+V(side*.025f,.021f,0);
                    return glm::mix(tip,skin(4,v),.49f)+V(side*.022f,0,0);
                };
                const float start=i==0?.86f:0.f,end=i==0?1.f:.43f;
                for(int edge=0;edge<2;++edge)
                    quad(lens(start,edge),lens(end,edge),lens(end,edge+1),lens(start,edge+1),nav);
            }
            // Recessed louvres and the rescue stripe follow the swept wing.
            const auto stripe=[&](float u,float v,float w,float h,float rise,const Finish& f){
                for(int j=0;j<cuts;++j){
                    const float l=glm::mix(v,h,float(j)/cuts),r=glm::mix(v,h,float(j+1)/cuts);
                    quad(wing(u,l,rise),wing(w,l,rise),wing(w,r,rise),wing(u,r,rise),f);
                }
            };
            if(i==5){
                // A slanted white lens faces forward over a dark recess.
                const auto a0=wing(.54f,.69f,.056f),a1=wing(.94f,.69f,.056f);
                const auto b0=wing(.54f,.81f,.145f),b1=wing(.94f,.81f,.145f);
                const auto c0=wing(.54f,.85f,.056f),c1=wing(.94f,.85f,.056f);
                quad(a0,a1,b1,b0,heat);
                tri(a0,b0,c0,alloy);tri(a1,c1,b1,alloy);
                panel(b0,b1,c1,c0,V(0,.004f,.006f),seal,work,.12f);
            }
            if(!detailed)continue;
            if(i<6){
                stripe(.78f,0,.94f,1,.037f,heat);
                stripe(.81f,0,.897f,1,.045f,ochre);
            }
            if(i==1 || i==2){
                stripe(.12f,.09f,.66f,.91f,.049f,seal);
                for(int j=0;j<8;++j){
                    const float v=.126f+j*.097f;
                    quad(wing(.154f,v,.056f),wing(.629f,v,.056f),
                         wing(.629f,v+.052f,.092f),wing(.154f,v+.052f,.092f),titanium);
                }
            }
        }
        // Fleet nacelles have their own thrust-driven nozzles.
        if(!crewCabin){
            V engine(side*2.12f,-.225f,0);
            const int segments=detailed?24:8;
            const auto bell=[&](float a,float r,float b,float t,const Finish& f){
                lathe(engine,segments,a,r,b,t,f);
            };
            bell(-.14f,.735f,-.395f,.656f,alloy);
            bell(-.395f,.656f,-.51f,.47f,titanium);
            bell(-.51f,.47f,-1.03f,.647f,alloy);
            bell(-1.03f,.647f,-1.03f,.569f,titanium);
            bell(-1.03f,.569f,-.44f,.276f,heat);
            bell(-.44f,.276f,-.44f,0,seal);
            if(detailed)for(int band=0;band<4;++band){
                const float t=band*.116f;
                bell(-.56f-t,.49f+t*.34f,-.586f-t,.528f+t*.34f,titanium);
                bell(-.586f-t,.528f+t*.34f,-.61f-t,.503f+t*.34f,heat);
            }
        }
        if(!detailed)continue;
        // Flush inspection covers along the cabin roof with captive fasteners.
        for(int i=0;i<3;++i){
            const auto a=section(side,loft[i]),b=section(side,loft[i+1]);
            const auto cap=[&](float u,float v){
                return glm::mix(glm::mix(a[0],a[1],u),glm::mix(b[0],b[1],u),v)+V(0,.032f,0);
            };
            panel(cap(.16f,.13f),cap(.81f,.13f),cap(.81f,.87f),cap(.16f,.87f),
                  V(0,.022f,0),heat,i==0?titanium:pearl,.044f);
            for(float u:{.23f,.74f})for(float v:{.2f,.8f}){
                const V c=cap(u,v)+V(0,.031f,0),x(.025f,0,0),z(0,0,.025f);
                quad(c-x-z,c+x-z,c+x+z,c-x+z,alloy);
            }
        }
    }
    if(crewCabin)return mesh;
    // Aft transfer tunnel centres on the station collar. The flanged rim
    // ends exactly on its mating plane, clear of the two recessed engines.
    const auto hub=[&](float a,float r,float b,float t,const Finish& f){
        lathe(V(0),detailed?32:10,a,r,b,t,f);
    };
    hub(-.15f,1.26f,-.72f,1.18f,enamel);
    hub(-.72f,1.18f,-1.11f,1.415f,alloy);
    hub(-1.11f,1.415f,-1.30f,1.415f,titanium);
    hub(-1.30f,1.415f,-1.30f,1.015f,pearl);
    hub(-1.30f,1.015f,-.71f,.91f,heat);
    hub(-.71f,.91f,-.71f,0,alloy);
    hub(-.71f,.88f,-.731f,.859f,seal);
    hub(-.731f,.859f,-.731f,.811f,guidance);
    hub(-.731f,.811f,-.71f,.795f,seal);
    if(detailed){
        hub(-.72f,.79f,-.76f,.74f,titanium);
        hub(-.76f,.74f,-.76f,0,pearl);
        hub(-.765f,.35f,-.765f,.273f,seal);
        hub(-.765f,.273f,-.765f,0,glass);
        for(int i=0;i<12;++i){
            const float theta=i*glm::two_pi<float>()/12;
            const V n(std::cos(theta),std::sin(theta),0),t(-n.y,n.x,0);
            const V c=n*1.179f+V(0,0,-1.297f);
            const V u=n*.091f,v=t*.102f,lift(0,0,-.058f);
            panel(c-u-v,c+u-v,c+u+v,c-u+v,lift,seal,i%3==0?foil:titanium,.15f);
        }
    }
    return mesh;
}
}
