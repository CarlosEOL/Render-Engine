#pragma once
#include "GrandDeck.h"
#include "LuxuryMesh.h"
#include "LoungeModels.h"

namespace GrandDeck {
using Mesh=std::vector<AstronautMesh::Vertex>;
constexpr int oak=15,stone=16,hide=17,cloth=18,brass=19,silk=20;
constexpr V ink(.026f,.042f,.065f),steel(.43f,.53f,.61f),milk(.94f,.86f,.72f),ice(.24f,.91f,1.23f);
inline V at(float x,float h,float z){return {x,floor+h,z+origin};}

struct Salon {
    Fleet::Builder b;
    bool night;
    const V enamel=night?V(.058f,.097f,.16f):V(.91f,.85f,.71f);
    const V suede=night?V(.39f,.091f,.139f):V(.024f,.25f,.26f);
    const V gold=night?V(.93f,.35f,.16f):V(.94f,.62f,.22f);
    const V glow=night?V(.81f,.53f,1.12f):V(1.18f,.77f,.41f);
    const V timber=night?V(.17f,.062f,.043f):V(.49f,.24f,.086f);
    const V marble=night?V(.14f,.195f,.25f):V(.75f,.76f,.69f);
    void box(float x,float y,float z,float w,float h,float d,V color,int mat=6,float bevel=0){
        b.box(at(x,y,z),V(w,h,d)*.5f,color,mat,bevel);
    }
    void post(float x,float z,float low,float high,float radius,V color,int mat=brass){
        b.tube(at(x,low,z),at(x,high,z),radius,color,mat,b.detail?20:8);
    }
    void panoramicBow(){
        // The canopy, deck and windscreen follow the same half ellipse,
        // tangent to the side galleries. No rectangular slab past the glass.
        const int bends=b.detail?36:18,edge=bends+1;
        const V up(0,1,0),light=night?ice:V(.77f,1.06f,1.18f);
        auto point=[&](int i){
            if(std::abs(i)>=bends)
                return at(std::copysign(bridgeWidth,float(i)),0,std::abs(i)==edge?bulkhead:sideEnd);
            const float angle=glm::half_pi<float>()*i/bends;
            return at(bridgeWidth*std::sin(angle),0,sideEnd+bowDepth*std::cos(angle));
        };
        auto inward=[&](int i){
            if(std::abs(i)>=bends)return V(i<0?1.f:-1.f,0,0);
            return glm::normalize(glm::cross(up,point(i+1)-point(i-1)));
        };
        for(int i=-edge;i<edge;++i){
            const V a=point(i),c=point(i+1),u=inward(i),v=inward(i+1);
            auto strip=[&](float y,float d,float top,float inset,V tint,int mat){
                b.quad(a+y*up+d*u,c+y*up+d*v,c+top*up+inset*v,a+top*up+inset*u,tint,mat);
            };
            auto cap=[&](float y,float d,bool upper,V tint,int mat){
                const V centre=at(0,y,bulkhead),p=a+y*up+d*u,q=c+y*up+d*v;
                if(upper)b.tri(centre,p,q,tint,mat);
                else b.tri(centre,q,p,tint,mat);
            };
            cap(-.59f,.46f,false,enamel,9);
            strip(-.59f,.46f,-.52f,-.14f,enamel,9);
            strip(-.52f,-.14f,-.26f,-.26f,ink,23);
            strip(-.26f,-.26f,-.18f,-.27f,gold,brass);
            strip(-.18f,-.27f,0,-.11f,enamel,9);
            cap(0,-.11f,true,ink,23);
            strip(0,-.11f,.54f,-.11f,marble,stone);
            strip(.54f,-.11f,.6f,.12f,gold,brass);
            strip(.6f,.12f,.5f,.17f,enamel,9);
            strip(.5f,.17f,.472f,.17f,light,Fleet::Light);
            strip(.472f,.17f,.16f,.12f,marble,stone);
            strip(.16f,.12f,0,.16f,ink,23);
            // Flare the glazing outward to a raised, rolled eyebrow.
            // Keep the view from both wing stations free of pillars.
            strip(.557f,0,3.09f,-.19f,V(.07f,.18f,.25f),ExplorerMesh::Windscreen);
            strip(3.06f,-.26f,3.20f,-.32f,enamel,9);
            strip(3.06f,.04f,3.06f,-.26f,ink,23);
            strip(3.10f,.10f,3.06f,.04f,gold,brass);
            strip(3.10f,.18f,3.10f,.10f,light,Fleet::Light);
            const int bendsInCove=b.detail?8:4;
            auto arc=[](float t){return glm::vec2(3.1f+.32f*std::sin(t),.18f+1.04f*(1.f-std::cos(t)));};
            for(int k=0;k<bendsInCove;++k){
                const auto lo=arc(glm::half_pi<float>()*k/bendsInCove);
                const auto hi=arc(glm::half_pi<float>()*(k+1)/bendsInCove);
                strip(hi.x,hi.y,lo.x,lo.y,enamel,9);
            }
            strip(3.42f,1.31f,3.42f,1.22f,ink,23);
            strip(3.42f,1.35f,3.42f,1.31f,glow,Fleet::Light);
            cap(3.42f,1.35f,false,enamel,9);
            strip(3.20f,-.32f,3.29f,-.27f,gold,brass);
            strip(3.29f,-.27f,3.53f,.36f,enamel,9);
            strip(3.53f,.36f,3.6f,.73f,ink,23);
            strip(3.6f,.73f,3.71f,1.08f,enamel,9);
            cap(3.71f,1.08f,true,enamel,9);
            if(std::abs(i)==bends*2/3){
                const V top=a+3.08f*up-.19f*u;
                b.beam(a+.566f*up,top,.062f,.046f,ink,23,.023f);
                b.beam(a+.566f*up+.068f*u,top+.068f*u,.014f,.021f,gold,brass);
            }
            if(b.detail){
                strip(.007f,.63f,.007f,.674f,gold,brass);
                strip(.007f,.70f,.007f,.721f,marble,stone);
            }
        }
    }
    void hull(){
        // Continuous sills, window ribbons and lintels overlap at all four corners.
        constexpr float span=bulkhead+aft,mid=(bulkhead-aft)*.5f;
        box(0,-.295f,mid-.08f,14.73f,.59f,span+.16f,enamel,9,.14f);
        box(0,-.14f,mid-.12f,14.9f,.095f,span+.24f,gold,brass,.03f);
        box(0,.003f,(bulkhead-aft)*.5f,14.46f,.01f,bulkhead+aft+.06f,timber,oak);
        box(0,3.37f,mid-.115f,14.87f,.35f,span+.23f,enamel,9,.115f);
        box(0,3.56f,mid,13.91f,.23f,span-.55f,ink,9,.105f);
        box(0,3.68f,mid,13.5f,.09f,span-.96f,enamel,9,.037f);
        box(0,-.30f,bulkhead-.12f,2*bridgeWidth,.55f,.28f,enamel,9,.08f);
        box(0,3.43f,bulkhead-.12f,2*bridgeWidth+.4f,.56f,.28f,enamel,9,.08f);
        panoramicBow();
        constexpr float sideCentre=mid;
        for(float s:{-1.f,1.f})for(bool end:{false,true}){
            if(end && s>0)continue;
            const float w=end?width:span*.5f,edge=end?aft:width;
            auto frame=[&](float u,float y,float v,float a,float h,float d,V c,int mat){
                if(end)box(u,y,s*(edge+v),a,h,d,c,mat);
                else box(s*(edge+v),y,u+sideCentre,d,h,a,c,mat);
            };
            frame(0,.39f,0,w*2+.21f,.82f,.18f,marble,stone);
            frame(0,2.98f,0,w*2+.21f,.48f,.2f,enamel,9);
            for(float y:{.77f,2.77f}){
                frame(0,y,0,w*2+.28f,.086f,.29f,gold,brass);
                frame(0,y,-.15f,w*2,.015f,.019f,glow,Fleet::Light);
            }
            const V normal=end?V(0,0,s):V(s,0,0),up(0,1,0);
            const V a=glm::cross(up,normal)*(w+.02f),p=at(0,0,end?0.f:sideCentre)+normal*edge;
            b.quad(p-a+.76f*up,p+a+.76f*up,p+a+2.8f*up,p-a+2.8f*up,V(.07f,.18f,.25f),ExplorerMesh::Windscreen);
            const int panes=end?6:7;
            for(int i=0;i<=panes;++i){
                const float u=w*(2.f*i/panes-1.f);
                frame(u,1.76f,0,.116f,2.10f,.23f,ink,6);
                frame(u,1.76f,-.126f,.036f,2.06f,.028f,gold,brass);
            }
        }
        for(float s:{-1.f,1.f}){
            // Swept buttresses outside the panoramic glass.
            for(int k=0;k<5;k++){
                const float z=.4f-aft+k*(span-.8f)*.25f;
                const auto base=at(s*7.55f,-.63f,z-.38f),top=at(s*7.32f,3.41f,z+.37f);
                b.beam(base,top,.16f,.125f,enamel,9,.064f);
                b.beam(base+V(.17f*s,0,0),top+V(.17f*s,0,0),.022f,.052f,gold,brass);
            }
            box(s*.88f,.019f,0,.024f,.016f,15.84f,gold,brass);
            box(s*.91f,3.15f,.05f,.12f,.09f,16.34f,timber,oak);
            box(s*.91f,3.094f,.05f,.05f,.024f,16.28f,glow,Fleet::Light);
        }
        box(0,.013f,0,1.71f,.012f,15.84f,suede,cloth);
    }
    // Use the game tables' continuous quarter-round sweep for fitted
    // joinery too. Dimensions are full spans, the same as salon boxes.
    using Course=Fleet::Casino::Tables::Course;
    template<std::size_t N>
    void mould(V centre,float w,float d,float radius,const Course (&profile)[N],
               bool capped=true,glm::mat3 frame=glm::mat3(1)){
        const auto start=b.vertices.size();
        Fleet::Casino::Tables::Moulding(b,w*.5f,d*.5f,radius,profile,capped);
        for(auto i=start;i<b.vertices.size();++i){
            auto& vertex=b.vertices[i];
            vertex.position=centre+frame*vertex.position;
            vertex.normal=frame*vertex.normal;
        }
    }
    static glm::mat3 wallFrame(float z){
        return glm::mat3(V(1,0,0),V(0,0,z),V(0,-z,0));
    }
    void cove(float x,float z,float w,float d,float r){
        if(!b.detail)return;
        // Curved canopy dropping from the ceiling, with the light hidden
        // just behind a projecting metal lip. Entire assembly is above 2.9 m.
        mould(at(x,0,z),w,d,r,{
            {.352f,3.199f,timber,oak},{.348f,3.115f,timber,oak},
            {.329f,3.054f,enamel,9},{.295f,3.021f,enamel,9},
            {.262f,3.013f,glow,Fleet::Light},{.236f,3.008f,glow,Fleet::Light},
            {.219f,2.963f,ink,23},{.209f,2.947f,gold,brass},
            {.182f,2.942f,gold,brass},{.151f,2.952f,timber,oak},
            {.074f,3.010f,timber,oak},{.028f,3.073f,timber,oak},
            {0,3.15f,timber,oak},{0,3.199f,gold,brass}
        },false);
    }
    void conferenceDoor(){
        // The inner curve begins above a standing helmet. The jamb
        // remains flush with the original opening on the lift side.
        constexpr float x=-.66f, spring=2.215f,bend=.49f,flat=1.01f-bend;
        constexpr float top=3.195f,head=spring+bend;
        box(x,(head+top)*.5f,0,.16f,top-head,2*flat,marble,stone);
        box(x,head-.012f,0,.20f,.024f,2*flat,gold,brass);
        box(x,head-.025f,0,.044f,.006f,2*flat,glow,Fleet::Light);
        for(float s:{-1.f,1.f}){
            box(x,spring*.5f,s*1.015f,.20f,spring,.058f,gold,brass);
            box(x,spring*.5f,s*.985f,.044f,spring,.006f,glow,Fleet::Light);
            const int n=b.detail?12:4;
            const auto edge=[&](int k,float inset){
                const auto q=Fleet::Builder::circle(k,4*n);
                return at(x,spring+(bend-inset)*q.y,s*(flat+(bend-inset)*q.x));
            };
            for(int k=0;k<n;++k){
                const V a=edge(k,0),c=edge(k+1,0);
                V highA=a,highC=c;
                highA.y=highC.y=floor+top;
                const V side(.08f*s,0,0);
                b.quad(a+side,c+side,highC+side,highA+side,marble,stone);
                b.quad(c-side,a-side,highA-side,highC-side,marble,stone);
                const V lip(.10f*s,0,0),strip(.022f*s,0,0);
                const V p=edge(k,.024f),q=edge(k+1,.024f);
                b.quad(p+lip,p-lip,q-lip,q+lip,gold,brass);
                b.quad(a+lip,p+lip,q+lip,c+lip,gold,brass);
                b.quad(a-lip,c-lip,q-lip,p-lip,gold,brass);
                b.quad(a+lip,c+lip,c+side,a+side,gold,brass);
                b.quad(a-side,c-side,c-lip,a-lip,gold,brass);
                const V u=edge(k,.028f),v=edge(k+1,.028f);
                b.quad(u+strip,u-strip,v-strip,v+strip,glow,Fleet::Light);
            }
        }
    }
    void conference(){
        conferenceDoor();
        cove(boardX,.23f,5.78f,7.27f,1.16f);
        for(float wall:{boardAft,boardFore}){
            const float s=std::copysign(1.f,wall);
            const float span=std::abs(wall)-1.01f;
            box(-3.89f,1.60f,wall,6.62f,3.21f,.18f,timber,oak);
            box(-.66f,1.6f,wall-s*.5f*span,.16f,3.21f,span,marble,stone);
            mould(at(-4.13f,1.59f,wall-s*.09f),3.83f,1.97f,.41f,{
                {.018f,-.005f,timber,oak},{0,.029f,timber,oak},{.024f,.071f,gold,brass},
                {.063f,.078f,gold,brass},{.092f,.075f,ink,23},{.11f,.074f,steel,2},
                {.119f,.068f,ink,23}
            },true,wallFrame(-s));
            for(int j=0;j<19;++j){
                const float h=.09f+.48f*std::abs(std::sin(float(j)*.47f+s));
                box(-5.52f+j*.154f,1.22f+h*.5f,wall-s*.179f,.093f,h,.014f,j%3?ice:glow,Fleet::Light);
            }
            if(b.detail){
                for(int j=0;j<5;++j)
                    box(-4.13f,1.202f+.177f*j,wall-s*.163f,3.08f,.008f,.005f,steel,2);
                for(float dx:{-2.56f,2.56f}){
                    const float u=boardX+dx;
                    mould(at(u,1.62f,wall-s*.09f),.347f,2.17f,.16f,{
                        {.027f,0,ink,23},{0,.016f,ink,23},{.013f,.039f,gold,brass},
                        {.046f,.042f,gold,brass},{.064f,.038f,suede,hide}
                    },true,wallFrame(-s));
                    box(u,1.62f,wall-s*.135f,.021f,1.66f,.01f,glow,Fleet::Light);
                }
                box(-3.89f,.118f,wall-s*.10f,6.39f,.046f,.034f,gold,brass);
            }
            post(boardX,s*1.36f,0,.74f,.18f,gold);
            post(boardX,s*1.36f,0,.048f,.44f,ink);
        }
        mould(at(boardX,0,0),5.63f,5.66f,1.25f,{
            {0,.009f,suede,cloth},{.012f,.026f,suede,cloth},{.066f,.026f,suede,cloth},
            {.087f,.026f,gold,brass},{.116f,.026f,suede,cloth},{.123f,.027f,gold,brass},
            {.129f,.028f,suede,cloth}
        });
        mould(at(boardX,0,0),1.38f,3.58f,.60f,{
            {.091f,.694f,ink,23},{.04f,.71f,timber,oak},{.016f,.743f,timber,oak},
            {.009f,.755f,gold,brass},{.009f,.763f,glow,Fleet::Light},
            {0,.772f,gold,brass},{0,.794f,gold,brass},{.006f,.802f,ink,23},
            {.006f,.821f,marble,stone},{.013f,.836f,marble,stone},{.026f,.843f,marble,stone}
        });
        box(boardX,.85f,0,.13f,.015f,3.32f,ink,23);
        for(int i=0;i<4;++i){
            const float x=boardX+(i%2?.41f:-.41f),z=Seat(i).z-origin;
            box(x,.859f,z,.31f,.03f,.44f,ink,23,.014f);
            box(x,.876f,z,.28f,.006f,.4f,V(.035f,.33f,.48f),Fleet::Light);
            if(b.detail)LuxuryMesh::Serve(b,at(x,.912f,z+.36f),LuxuryMesh::Flute);
        }
        for(float z:{-1.28f,0.f,1.28f}){
            post(boardX,z,2.68f,3.2f,.018f,gold);
            b.ring(at(boardX,2.67f,z),{0,1,0},.51f,.042f,gold,brass);
            b.ring(at(boardX,2.631f,z),{0,1,0},.49f,.022f,glow,Fleet::Light);
        }
    }
    void chair(int i){
        const auto p=Seat(i)-V(0,.6f,0);
        const auto rot=glm::mat3(glm::rotate(glm::mat4(1),Facing(i),V(0,1,0)));
        auto pad=[&](V centre,V half,V c,int mat,float bevel){b.box(p+rot*centre,half,c,mat,bevel,rot);};
        for(int j=0;j<5;++j){
            const float a=j*1.25663706f;
            const V leg(.38f*std::cos(a),0,.38f*std::sin(a));
            b.beam(p+V(0,.17f,0),p+leg+V(0,.095f,0),.031f,.029f,gold,brass,.01f);
            b.tube(p+leg+V(0,.087f,-.034f),p+leg+V(0,.087f,.034f),.059f,ink,13,10);
        }
        b.tube(p+V(0,.11f,0),p+V(0,.42f,0),.07f,steel,2,14);
        // The seat and shell turn together about the original swivel.
        // Keep the pack well and the padded upper surface at their datums.
        mould(p,.714f,.686f,.139f,{
            {.051f,.348f,ink,23},{.013f,.378f,gold,brass},{.008f,.4f,gold,brass},
            {0,.419f,suede,hide},{0,.466f,suede,hide},{.009f,.488f,suede,hide},
            {.021f,.498f,gold,brass},{.029f,.502f,suede,hide},{.048f,.507f,suede,hide}
        },true,rot);
        mould(p+rot*V(0,.969f,-.51f),.73f,1.11f,.131f,{
            {.088f,-.044f,suede,hide},{.076f,-.049f,gold,brass},{.068f,-.049f,gold,brass},
            {.058f,-.053f,timber,oak},{.029f,-.053f,timber,oak},{.01f,-.039f,timber,oak},
            {0,-.012f,timber,oak},{0,.016f,gold,brass},{.026f,.053f,timber,oak}
        },true,rot*wallFrame(1));
        for(int k=0;k<6;++k)
            pad({0,.582f+k*.16f,-.442f},{.343f,.078f,.041f},suede,hide,.037f);
        for(float s:{-1.f,1.f}){
            pad({s*.39f,.61f,0},{.021f,.21f,.042f},gold,brass,.015f);
            pad({s*.39f,.829f,0},{.047f,.034f,.27f},suede,hide,.026f);
        }
    }
    void spaRail(float z){
        // Each foot is bolted to the centre of the lowest tread. A single
        // swept section shares its edge rings across both quarter bends.
        constexpr float top=1.27f,bend=.166f,run=railReach-bend;
        constexpr int slices=12;
        const int count=b.detail?slices:6,steps=b.detail?8:3;
        const V axis(0,0,-1);
        V ring[slices],normal[slices];
        bool first=true;
        auto section=[&](float x,float h,V outward){
            const auto centre=at(tubEntry+x,h,z);
            V next[slices],n[slices];
            for(int k=0;k<count;++k){
                const auto d=Fleet::Builder::circle(k,count);
                n[k]=outward*d.x+axis*d.y;
                next[k]=centre+n[k]*railRadius;
            }
            if(!first)for(int k=0;k<count;++k){
                const int j=(k+1)%count;
                b.vertex(ring[k],normal[k],gold,brass);b.vertex(next[k],n[k],gold,brass);
                b.vertex(next[j],n[j],gold,brass);b.vertex(ring[k],normal[k],gold,brass);
                b.vertex(next[j],n[j],gold,brass);b.vertex(ring[j],normal[j],gold,brass);
            }
            for(int k=0;k<count;++k){ring[k]=next[k];normal[k]=n[k];}
            first=false;
        };
        for(float side:{-1.f,1.f}){
            const float x=tubEntry+side*railReach;
            post(x,z,stepRise-.005f,stepRise+.023f,.081f,gold);
            if(b.detail)post(x,z,stepRise+.022f,stepRise+.059f,.046f,steel,2);
        }
        section(-railReach,stepRise+.012f,V(-1,0,0));
        for(float side:{-1.f,1.f})for(int i=0;i<=steps;++i){
            const float a=1.57079633f*(side<0?i:steps-i)/steps;
            const V n(side*std::cos(a),std::sin(a),0);
            section(side*run+bend*n.x,top-bend+bend*n.y,n);
        }
        section(railReach,stepRise+.012f,V(1,0,0));
    }
    // Sweep one bevelled profile around all four sides. Neighbouring mitres
    // share a diagonal, without overlapping top faces at the corners.
    void spaBand(float y,float h,float half,V tint,int material,float bevel){
        const float cut=b.detail?bevel:0.f;
        const float lo=y-h*.5f,hi=y+h*.5f,outer=tubHalf+half,inner=tubHalf-half;
        const glm::vec2 edge[]={{outer,lo+cut},{outer,hi-cut},{outer-cut,hi},{inner+cut,hi},
            {inner,hi-cut},{inner,lo+cut},{inner+cut,lo},{outer-cut,lo}};
        const auto corner=[&](int i,int k){
            const auto p=edge[i%8];
            return at(spaX+((k+1)%4<2?p.x:-p.x),p.y,spaZ+(k%4<2?-p.x:p.x));
        };
        for(int i=0;i<8;++i){
            if(!cut && i%2)continue;
            for(int k=0;k<4;++k)
                b.quad(corner(i,k),corner(i,k+1),corner(i+1,k+1),corner(i+1,k),tint,material);
        }
    }
    void spa(){
        // The display projects 84 mm from the solid partition. Its outer
        // edge stays short of the wardrobe wall, the steps and the doorway.
        const float h=tvWidth*9.f/16.f;
        box(spaX,tvHeight,tvZ+.05f,tvWidth+.11f,h+.11f,.078f,gold,brass,.02f);
        box(spaX,tvHeight,tvZ+.017f,tvWidth+.072f,h+.072f,.028f,ink,23,.011f);
        const V right(-tvWidth*.5f,0,0),vertical(0,h*.5f,0);
        b.quad(television-right-vertical,television+right-vertical,
               television+right+vertical,television-right+vertical,V(.009f,.016f,.029f),26);
        box(spaX,tvHeight-h*.5f-.019f,tvZ,.083f,.007f,.009f,ice,Fleet::Light);
        // Immersed ledge aligned with the three multiplayer seat anchors.
        box(spaX,.208f,benchZ,2.56f,.411f,.622f,marble,stone,.052f);
        for(int i=officeSeats;i<seatCount;++i)
            box(Seat(i).x,.429f,benchZ,.834f,.054f,.584f,night?ink:milk,stone,.022f);
        box(4.11f,1.60f,-1.99f,6.18f,3.21f,.18f,marble,stone);
        box(1.1f,1.60f,-2.55f,.16f,3.21f,1.12f,timber,oak);
        box(1.1f,1.60f,-7.28f,.16f,3.21f,2.04f,timber,oak);
        box(4.11f,.015f,-5.19f,6.19f,.016f,6.21f,marble,stone);
        const V pool=at(spaX,0,spaZ);
        constexpr float top=4*stepRise,inner=tubHalf-rimHalf;
        const auto coping=night?V(.23f,.25f,.31f):milk;
        spaBand(.302f,.565f,.112f,marble,stone,.02f);
        spaBand(.106f,.045f,.119f,gold,brass,.008f);
        spaBand(.536f,.018f,.118f,glow,Fleet::Light,0);
        spaBand(top-.052f,.104f,rimHalf,coping,stone,.036f);
        // One open basin. Treads cross the port rim and continue inside it.
        for(float s:{-1.f,1.f}){
            for(int step=1;step<=3;++step){
                const float x=tubEntry+s*(rimHalf+(3.5f-step)*stepRun);
                const float h=stepRise*step;
                box(x,(h-.032f)*.5f,spaZ,stepRun-.004f,h-.032f,2*entryHalf-.008f,marble,stone,.013f);
                box(x,h-.018f,spaZ,stepRun,.036f,2*entryHalf,timber,oak,.011f);
                box(x+s*.133f,h+.001f,spaZ,.019f,.006f,2*entryHalf,gold,brass);
            }
            spaRail(spaZ+s*railOffset);
        }
        // The animated water is drawn after the submerged steps and crew.
        // The overhead rain plate leaves full standing room above the highest tread.
        constexpr float head=2.56f;
        box(spaX,3.11f,spaZ,head-.15f,.18f,head-.15f,timber,oak,.045f);
        box(spaX,3.04f,spaZ,head,.09f,head,gold,brass,.032f);
        box(spaX,2.991f,spaZ,head-.094f,.015f,head-.094f,glow,Fleet::Light);
        box(spaX,2.978f,spaZ,head-.14f,.014f,head-.14f,ink,23);
        box(spaX,2.964f,spaZ,head-.26f,.024f,head-.26f,steel,2,.01f);
        // Keep the filler on the side rim, clear of all three suit helmets.
        const float side=spaX+tubHalf;
        box(side,.89f,spaZ,.15f,.56f,1.38f,marble,stone,.044f);
        box(side-.19f,1.08f,spaZ,.45f,.044f,.46f,gold,brass,.014f);
        if(!b.detail)return;
        box(side-.375f,1.055f,spaZ,.045f,.012f,.4f,ink,2);
        for(float s:{-1.f,1.f}){
            const auto valve=at(side-.07f,.93f,spaZ+.47f*s);
            b.tube(valve,valve-V(.096f,0,0),.092f,gold,brass,20);
            b.tube(valve-V(.096f,0,0),valve-V(.104f,0,0),.062f,ink,23,20);
            box(side-.176f,.968f,spaZ+.47f*s,.006f,.038f,.01f,s<0?ice:V(1,.18f,.05f),Fleet::Light);
            for(int i=-2;i<=2;++i){
                const auto jet=pool+V(i*.64f,.549f,s*inner);
                b.tube(jet,jet-s*.045f*V(0,0,1),.041f,steel,2,12);
            }
        }
        // Recessed light wells and a drip groove around the rain head.
        for(float s:{-1.f,1.f}){
            for(bool across:{false,true}){
                const auto trim=[&](float radius,float y,float width,float height,V color,int finish){
                    box(spaX+(across?0:s*radius),y,spaZ+(across?s*radius:0),
                        across?2*radius:width,height,across?width:2*radius,color,finish);
                };
                trim(1.113f,2.949f,.016f,.009f,gold,brass);
                trim(1.18f,2.966f,.028f,.014f,glow,Fleet::Light);
                trim(1.36f,3.16f,.10f,.084f,ink,23);
                trim(1.36f,3.115f,.044f,.009f,night?glow:milk,Fleet::Light);
            }
            // Tile inlays and a line of diffusers just beneath the water.
            box(spaX,.395f,spaZ+s*(inner+.018f),3.20f,.099f,.03f,ink,23,.009f);
            for(int j=-3;j<=3;++j)
                box(spaX+.442f*j,.399f,spaZ+s*(inner+.001f),.402f,.026f,.012f,
                    night?V(.31,.68,1.49):V(.37,1.21,1.14),Fleet::Light,.005f);
        }
        // The visible ports and the spray emitter use the same pitch.
        for(int i=-nozzleRadius;i<=nozzleRadius;++i)for(int j=-nozzleRadius;j<=nozzleRadius;++j){
            const V p=showerPlate+V(i*nozzleSpacing,0,j*nozzleSpacing);
            const V dx(.017f,0,0),dz(0,0,.017f);
            b.quad(p-dx,p-dz,p+dx,p+dz,ink,23);
            const auto centre=p-V(0,.001f,0);
            b.quad(centre-.48f*dx,centre-.48f*dz,centre+.48f*dx,centre+.48f*dz,ice,2);
        }
    }

    void flowers(V base){
        const V up(0,1,0),leaf(.033f,.19f,.115f);
        const V vase=night?V(.092f,.017f,.038f):V(.018f,.206f,.208f);
        b.cone(base,base+.20f*up,.118f,.163f,vase,stone,16);
        b.cone(base+.20f*up,base+.327f*up,.163f,.071f,vase,stone,16);
        b.tube(base+.317f*up,base+.35f*up,.079f,gold,brass,16);
        b.tube(base+.025f*up,base+.041f*up,.126f,gold,brass,16);
        // Folded petals give the gilt lilies a pointed silhouette. The
        // Vespera arrangement uses shorter, overlapping crimson whorls.
        for(int i=0;i<5;++i){
            float angle=i*2.40f;
            const V out(std::cos(angle),0,std::sin(angle));
            const V start=base+.32f*up;
            const V bloom=base+(.87f-.081f*(i%3))*up+out*(i==0?.018f:.206f);
            const V axis=glm::normalize(up+1.14f*out);
            const V side=glm::cross(up,out),across=glm::cross(axis,side);
            b.tube(start,bloom,.006f,leaf,6,6);
            const V node=glm::mix(start,bloom,.42f);
            b.quad(node,node+.089f*out+.046f*side+.06f*up,node+.246f*out+.105f*up,
                node+.086f*out-.043f*side+.07f*up,leaf,6);
            const int petals=night?14:6;
            for(int j=0;j<petals;++j){
                const float a=angle+j*(night?2.40f:1.047198f);
                const V r=std::cos(a)*side+std::sin(a)*across;
                const V t=glm::cross(axis,r);
                const float size=night?.102f-.0045f*j:.141f;
                const V centre=bloom+r*(size*.62f)+axis*.052f;
                const V tip=bloom+r*size+axis*(night?.081f+.001f*j:.034f);
                const V tint=night?V(.50f+.021f*j,.017f,.041f):V(.995f,.63f+.045f*(j%3),.13f);
                const auto material=night?cloth:brass;
                for(float sign:{-1.f,1.f}){
                    const V edge=centre+t*(.047f*sign)+axis*.019f;
                    if(sign>0)b.quad(bloom,centre,tip,edge,tint,material);
                    else b.quad(bloom,edge,tip,centre,tint,material);
                }
            }
            b.tube(bloom,bloom+axis*.069f,.021f,night?gold:V(.75f,.31f,.045f),brass,8);
        }
    }

    void suiteArtwork(){
        // Raised metal inlay on the shared bulkhead, clear of the wardrobe.
        const V centre=at(2.96f,1.73f,-1.828f);
        b.box(centre-V(0,0,.035f),{.904f,.522f,.035f},gold,brass,.015f);
        b.box(centre,{.878f,.496f,.008f},night?ink:V(.019f,.095f,.123f),hide);
        const auto face=centre+V(0,0,.012f);
        const V out(0,0,1);
        if(night){
            for(int i=0;i<32;++i){
                const auto d=Fleet::Builder::circle(i,32);
                const float r=(i%4==0?.448f:i%2?.257f:.325f);
                b.beam(face+d*.147f,face+d*r,.006f,.004f,gold,brass);
            }
            b.tube(face,face+.014f*out,.112f,gold,brass,32);
            b.ring(face,out,.135f,.009f,milk,stone);
        }else{
            const auto sun=face+V(-.237f,.119f,0);
            b.tube(sun,sun+.01f*out,.173f,gold,brass,32);
            for(int i=0;i<5;++i){
                const auto wave=[&](int j){
                    const float x=j/12.f;
                    return face+V(.823f*x,-.117f-i*.052f+.081f*std::sin(4*x+i*.25f),.013f);
                };
                for(int j=-12;j<12;++j)b.beam(wave(j),wave(j+1),.006f,.005f,i%2?milk:gold,brass);
            }
        }
    }
    void bedroom(){
        const V velvet=night?V(.47f,.018f,.04f):V(.018f,.166f,.175f);
        const V ribbon=night?V(1.f,.63f,.235f):V(.93f,.755f,.42f);
        const float z=bedZ-origin;
        // Three solid walls enclose the suite against the window ribbon.
        // The fourth side shares the spa bulkhead. Enter facing the window.
        box(4.11f,1.60f,3.95f,6.18f,3.21f,.18f,timber,oak);
        const float a=bedroomDoor-doorHalf,c=bedroomDoor+doorHalf;
        box(1.10f,1.60f,(a-1.90f)*.5f,.16f,3.21f,a+1.90f,timber,oak);
        box(1.10f,1.60f,(c+3.95f)*.5f,.16f,3.21f,3.95f-c,timber,oak);
        box(1.10f,2.83f,bedroomDoor,.16f,.75f,2*doorHalf,timber,oak);
        for(float edge:{a,c}){
            box(1.10f,1.24f,edge,.20f,2.48f,.055f,gold,brass);
            box(.996f,1.24f,edge,.012f,2.38f,.018f,glow,Fleet::Light);
        }
        box(1.10f,2.47f,bedroomDoor,.20f,.053f,2*doorHalf,gold,brass);
        box(1.28f,1.6f,z,.201f,3.2f,3.79f,night?ink:marble,night?hide:stone);
        box(3.20f,.016f,z,3.94f,.015f,3.88f,velvet,cloth);
        box(1.76f,.39f,-1.42f,.88f,.71f,.63f,timber,oak,.043f);
        box(1.76f,.747f,-1.42f,.90f,.062f,.64f,marble,stone,.023f);
        if(b.detail)flowers(at(1.76f,.778f,-1.42f));
        box(5.43f,1.53f,-1.59f,2.72f,3.04f,.62f,timber,oak,.043f);
        // Reuse the Solenne quilt, three piped pillows, reading lamps and
        // fretwork screen with the same floor and pillow anchors as sleep.
        const auto first=b.vertices.size();
        LuxuryMesh::Yacht suite{b,night};
        suite.bespokeBerth(true);
        const auto shift=V(bedX,floor,bedZ)-LuxuryMesh::Yacht::at(LuxuryMesh::berthX,0,LuxuryMesh::berthZ);
        for(auto i=first;i<b.vertices.size();++i)b.vertices[i].position+=shift;
        if(!b.detail)return;

        suiteArtwork();
        // Fluted dressing cabinets and recessed brass pulls.
        for(int i=0;i<4;++i){
            const float x=4.425f+.67f*i;
            box(x,1.544f,-1.264f,.652f,2.84f,.052f,night?suede:milk,hide,.021f);
            for(int j=-3;j<=3;++j)
                box(x+.076f*j,1.56f,-1.233f,.012f,2.69f,.012f,timber,oak);
            box(x+(i%2?-.246f:.246f),1.28f,-1.212f,.032f,.51f,.042f,ribbon,brass,.011f);
        }
        for(int i=0;i<2;++i){
            box(2.20f,.226f+.312f*i,-1.42f,.033f,.286f,.572f,velvet,hide,.012f);
            box(2.227f,.28f+.312f*i,-1.42f,.026f,.022f,.206f,ribbon,brass);
        }
        for(float s:{-1.f,1.f}){
            box(3.2f,.026f,z+s*1.84f,3.73f,.006f,.023f,ribbon,brass);
            box(3.53f,3.128f,z+s*1.79f,4.58f,.11f,.12f,timber,oak,.027f);
            box(3.53f,3.067f,z+s*1.79f,4.50f,.018f,.04f,glow,Fleet::Light);
            for(int j=0;j<5;++j)
                box(1.399f,1.57f,z+s*(1.27f+.131f*j),.051f,2.96f,.052f,
                    j%2?gold:timber,j%2?brass:oak,.017f);
        }
        // Small silk bows on the two velvet accent cushions.
        for(float side:{-1.f,1.f}){
            const float lane=z+side*LuxuryMesh::berthPitch*.5f;
            const V knot=at(bedX-.394f,.891f,lane);
            for(float s:{-1.f,1.f}){
                auto bow=[&](float t){
                    return knot+V(.017f*std::sin(t),.025f*std::sin(2*t)+.012f*std::sin(t),s*.084f*std::sin(t));
                };
                for(int j=0;j<12;++j)
                    b.beam(bow(j*.2617994f),bow((j+1)*.2617994f),.009f,.002f,ribbon,silk);
                b.beam(knot,knot+V(.037f,-.095f,.049f*s),.01f,.002f,ribbon,silk);
            }
            b.oval(knot,{.017f,.017f,.017f},ribbon,silk);
        }
    }
    void coldCabinet(int index){
        const float x=fridgeX[index];
        // The two telescoping leaves run behind the valance. Nothing swings
        // out over the worktop or into the narrow aisle in front of the bar.
        box(x,1.854f,-8.086f,1.05f,1.73f,.068f,ink,23);
        for(float s:{-1.f,1.f}){
            box(x+.492f*s,1.854f,-7.688f,.066f,1.73f,.812f,enamel,9,.02f);
            box(x+.479f*s,1.853f,-7.273f,.073f,1.717f,.056f,gold,brass,.012f);
            box(x+.442f*s,1.553f,-7.414f,.026f,1.016f,.018f,ice,Fleet::Light);
        }
        box(x,1.021f,-7.674f,.929f,.069f,.754f,steel,2,.012f);
        box(x,2.687f,-7.666f,.931f,.074f,.849f,enamel,9,.015f);
        box(x,2.382f,-7.223f,.941f,.6f,.066f,enamel,9,.03f);
        mould(at(x,2.386f,-7.19f),.802f,.339f,.142f,{
            {.007f,-.003f,steel,2},{0,.009f,gold,brass},{.009f,.023f,gold,brass},
            {.021f,.021f,ink,23}
        },true,wallFrame(1));
        box(x,2.085f,-7.187f,.916f,.019f,.032f,gold,brass);
        if(!b.detail)return;
        for(int i=-6;i<=6;++i)box(x+.053f*i,2.607f,-7.184f,.036f,.032f,.016f,ink,23,.006f);
        // Backlit six-point snowflake, a temperature strip and the selector.
        for(int i=0;i<6;++i){
            const V q=Fleet::Builder::circle(i,6);
            const V d(q.x,q.y,0),n(-q.y,q.x,0),p=at(x-.218f,2.389f,-7.161f);
            b.beam(p,p+d*.105f,.004f,.004f,ice,Fleet::Light);
            for(float s:{-.029f,.029f})b.beam(p+.052f*d,p+.079f*d+s*n,.004f,.004f,ice,Fleet::Light);
        }
        for(int i=0;i<7;++i)
            box(x-.013f+.038f*i,2.386f,-7.162f,.023f,.058f,.009f,i<=3?ice:steel,i<=3?Fleet::Light:2);
        b.tube(at(x+.31f,2.386f,-7.171f),at(x+.31f,2.386f,-7.143f),.049f,gold,brass,20);
        for(int row=0;row<3;++row){
            const float y=1.118f+(2-row)*.319f;
            box(x,y-.015f,-7.751f,.875f,.03f,.60f,steel,2,.008f);
            box(x,y-.014f,-7.439f,.867f,.038f,.025f,gold,brass,.007f);
            box(x,y-.038f,-7.475f,.826f,.014f,.02f,ice,Fleet::Light);
            for(int j=-2;j<=2;++j){
                const float u=x+j*.152f;
                const float z=-7.56f+.025f*float(j&1);
                if(index){
                    post(u,z,y,y+.018f,.068f,milk,stone);
                    post(u,z,y+.015f,y+.019f,.069f,gold);
                }
                // One presentation serving per shelf and simpler duplicates
                // use the same grip and base heights as the handheld models.
                constexpr float foot[3]={.022f,.018f,.009f};
                Fleet::Builder stock{b.vertices,j==0};
                LuxuryMesh::Serve(stock,at(u,y+(index?.019f+foot[row]:.068f),z),
                                  (index?LuxuryMesh::Strawberry:LuxuryMesh::Orange)+row,true);
            }
        }
    }
    void coldDoors(){
        // Each of the four independently translated panels has an equal
        // vertex count, including the small raised finger rail.
        for(float x:fridgeX)for(int part=0;part<2;++part){
            const float y=1.062f+fridgePanel*(.5f+part),z=-7.364f+.066f*part;
            box(x,y,z,.872f,fridgePanel+.008f,.034f,ink,23,.014f);
            mould(at(x,y,z),.83f,fridgePanel-.072f,.097f,{
                {.007f,.015f,ink,23},{0,.021f,gold,brass},{.01f,.025f,gold,brass},
                {.017f,.025f,night?suede:marble,night?hide:stone}
            },true,wallFrame(1));
            box(x,y-.213f,z+.031f,.774f,.032f,.019f,gold,brass,.007f);
            box(x,y-.184f,z+.026f,.33f,.008f,.01f,ice,Fleet::Light);
        }
    }
    void lounge(){
        cove(-4.06f,-6.01f,5.96f,4.19f,1.31f);
        // The bar top retains its original serving height. A curved stone
        // edge rolls down into a narrow brass rail above the drawer fronts.
        mould(at(-4.16f,0,-7.71f),5.96f,1.16f,.175f,{
            {.096f,.008f,ink,23},{.096f,.062f,ink,23},{.084f,.078f,glow,Fleet::Light},
            {.015f,.091f,timber,oak},{.015f,.869f,timber,oak},{.007f,.877f,gold,brass},
            {.007f,.896f,gold,brass},{.016f,.907f,ink,23},{.002f,.921f,marble,stone},
            {0,.954f,marble,stone},{.009f,.973f,marble,stone},{.031f,.9845f,marble,stone}
        });
        // Racetrack island, with a fluted timber apron and a narrow toe recess.
        mould(at(-5.96f,0,-4.39f),2.4f,.92f,.441f,{
            {.153f,.008f,ink,23},{.153f,.084f,ink,23},{.143f,.093f,glow,Fleet::Light},
            {.092f,.108f,gold,brass},{.067f,.137f,timber,oak},{.067f,.674f,timber,oak},
            {.052f,.704f,gold,brass},{.018f,.717f,gold,brass},{.018f,.746f,ink,23},
            {0,.764f,marble,stone},{0,.807f,marble,stone},{.01f,.827f,marble,stone},
            {.034f,.84f,marble,stone}
        });
        if(b.detail){
            flowers(at(-6.58f,.84f,-4.39f));
            for(int i=-8;i<=8;++i)
                box(-5.96f+i*.088f,.404f,-4.001f,.034f,.516f,.015f,ink,oak,.006f);
            for(float s:{-1.f,1.f})for(int i=1;i<=13;++i){
                const auto q=Fleet::Builder::circle(i,28);
                const auto p=at(-5.96f+s*(.759f+.37f*q.y),.147f,-4.39f+.37f*q.x);
                b.tube(p,p+V(0,.517f,0),.009f,i%4?ink:gold,i%4?oak:brass,8);
            }
        }
        for(int i=0;i<6;++i){
            const float x=-4.16f+(i-2.5f)*.96f;
            mould(at(x,.479f,-7.145f),.912f,.756f,.129f,{
                {.012f,-.003f,ink,23},{0,.021f,ink,23},{.014f,.037f,gold,brass},
                {.025f,.039f,gold,brass},{.037f,.034f,ink,23},{.052f,.037f,suede,hide}
            },true,wallFrame(1));
            box(x,.739f,-7.079f,.64f,.035f,.064f,gold,brass,.012f);
            box(x,.636f,-7.097f,.109f,.046f,.014f,ice,Fleet::Light);
        }
        coldCabinet(0);coldCabinet(1);
        box(-3.04f,1.845f,-8.074f,3.397f,1.634f,.088f,ink,23,.018f);
        for(float x:{-4.73f,-1.35f})box(x,1.837f,-7.844f,.051f,1.717f,.535f,gold,brass,.018f);
        box(-3.04f,2.65f,-7.85f,3.35f,.081f,.51f,timber,oak,.026f);
        box(-3.04f,2.60f,-7.66f,3.26f,.022f,.024f,glow,Fleet::Light);
        for(int layer=0;layer<3;++layer){
            const float y=1.22f+.39f*layer;
            box(-3.04f,y,-7.89f,3.33f,.062f,.50f,timber,oak);
            box(-3.04f,y-.024f,-7.62f,3.33f,.022f,.036f,glow,Fleet::Light);
            if(b.detail)for(int j=0;j<12;++j){
                const float x=-4.42f+j*.252f;
                constexpr V tints[]={{.038f,.22f,.17f},{.52f,.135f,.034f},{.237f,.047f,.081f},
                                     {.048f,.169f,.365f},{.69f,.357f,.06f}};
                const V tint=tints[(j+3*layer)%5];
                const float h=.148f+.017f*((j+layer)%4),r=.043f+.008f*((j+2*layer)%3);
                const float z=-7.848f+.036f*(j%2);
                LuxuryMesh::ServingProfile(b,at(x,y+.031f,z),Fleet::Paint,{
                    {0,0,tint},{0,r*.89f,tint},{.008f,r,tint},{h-.014f,r,tint},{h,r*.93f,tint},
                    {h+.032f,.024f,tint},{h+.048f,.018f,tint},{h+.091f,.018f,tint},
                    {h+.093f,.021f,gold},{h+.11f,.021f,gold},{h+.11f,0,gold}},12);
                post(x,z,y+.069f,y+.141f,r+.001f,(j+layer)%2?milk:ink,6);
                post(x,z,y+.127f,y+.133f,r+.002f,gold);
                box(x,y+.101f,z+r+.001f,.027f,.021f,.004f,gold,brass);
            }
        }
        if(b.detail)for(int i=0;i<barCount;++i){
            // Each model is held at its grip. Rest its actual base on a
            // brass-trimmed saucer instead of lining up the grips in air.
            constexpr float gripHeight[]={.069f,.022f,.018f,.009f,.068f,.068f,.068f,.060f};
            const float x=barX+i*barPitch;
            const int item=i%8;
            post(x,-7.34f,.9845f,.990f,.083f,gold);
            post(x,-7.34f,.990f,.994f,.077f,milk,stone);
            LuxuryMesh::Serve(b,at(x,.994f+gripHeight[item],-7.34f),item);
        }
    }
    void games(){
        for(int i=0;i<4;++i){
            const auto& s=stations[i];
            if(i<2){
                cove(s.x,s.z,3.03f,2.39f,.92f);
                if(b.detail){
                    // Concentric inlays follow the curved table ends but
                    // leave the approach level with the surrounding parquet.
                    mould(at(s.x,0,s.z),3.04f,2.37f,.91f,{
                        {0,.011f,timber,oak},{.024f,.011f,gold,brass},
                        {.084f,.011f,suede,cloth},{.093f,.011f,gold,brass},
                        {.215f,.011f,suede,cloth},{.23f,.011f,gold,brass}
                    },false);
                    for(float side:{-1.f,1.f}){
                        const float x=s.x+side*.64f;
                        post(x,s.z,2.72f,3.2f,.019f,gold);
                        b.cone(at(x,2.62f,s.z),at(x,2.76f,s.z),.21f,.064f,suede,hide,24);
                        post(x,s.z,2.604f,2.622f,.214f,gold);
                        post(x,s.z,2.592f,2.605f,.184f,glow,Fleet::Light);
                    }
                }
            }
            Fleet::GameFurniture(b,i,at(s.x,0,s.z),night);
        }
        if(!b.detail)return;
        const float x=(stations[2].x+stations[3].x)*.5f;
        mould(at(x,2.48f,boardFore+.09f),2.06f,.525f,.246f,{
            {.023f,-.003f,timber,oak},{0,.036f,gold,brass},{.012f,.078f,gold,brass},
            {.035f,.088f,ink,23},{.045f,.088f,glow,Fleet::Light},{.064f,.077f,ink,23}
        },true,wallFrame(1));
        Fleet::Casino::Lettering(b,"CASINO",at(x,2.48f,boardFore+.173f),V(1,0,0),V(0,1,0),
                                 .218f,night?ice:glow,Fleet::Light);
    }
    void navigation(){
        // Keep the entire chart between the console bezel and the seated
        // horizon. The forward gallery is walkable on all four sides.
        const V p=at(chartX,0,chartZ),up(0,1,0),centre=p+globeY*up;
        const V blue(.036f,.36f,.76f),aqua(.12f,1.12f,1.38f);
        const int sides=b.detail?36:14;
        auto taper=[&](float a,float c,float r,float s,V color,int mat){
            b.cone(p+a*up,p+c*up,r,s,color,mat,sides);
        };
        taper(.002f,.085f,chartRadius,.93f,ink,23);
        taper(.085f,.115f,.91f,.86f,ice,Fleet::Light);
        taper(.115f,.28f,.88f,.69f,enamel,9);
        taper(.28f,.37f,.69f,.98f,gold,brass);
        taper(.37f,.445f,.98f,.96f,ink,23);
        taper(.445f,.459f,.59f,.57f,blue,Fleet::Light);
        taper(3.08f,3.43f,.67f,.88f,enamel,9);
        taper(2.97f,3.08f,.42f,.67f,ink,23);
        taper(2.962f,2.97f,.28f,.28f,blue,Fleet::Light);
        if(!b.detail)return;
        b.ring(p+.45f*up,up,.89f,.012f,aqua,Fleet::Light);
        b.ring(p+2.981f*up,up,.44f,.014f,aqua,Fleet::Light);
        for(float radius:{1.21f,1.93f,2.0f}){
            b.ring(p+3.406f*up,up,radius,.026f,radius<1.5f?ice:gold,radius<1.5f?Fleet::Light:brass);
            b.ring(p+.007f*up,up,radius,.009f,gold,brass);
        }
        for(int i=0;i<60;++i){
            const V q=Fleet::Builder::circle(i,60),r(q.x,0,q.y),t=glm::cross(up,r)*.009f;
            const V a=p+.452f*up+.84f*r,c=a-(i%5?.053f:.16f)*r;
            b.quad(a-t,a+t,c+t,c-t,i%5?blue:aqua,Fleet::Light);
            const V e=p+.007f*up+1.82f*r,f=e-(i%5?.09f:.24f)*r;
            b.quad(e+t,e-t,f-t,f+t,i%5?steel:gold,brass);
        }
        // Narrow luminous ribbons form a transparent graticule. Offset the
        // latitude and meridian paths from one another at their crossings.
        auto orbit=[&](V o,V axis,float radius,float weight,V color){
            const auto basis=Fleet::Builder::axes(axis);
            const V half=weight*basis[2];
            V a=o+radius*basis[0];
            for(int i=1;i<=40;++i){
                const V c=o+radius*(basis*Fleet::Builder::circle(i,40));
                b.quad(a-half,c-half,c+half,a+half,color,Fleet::Light);
                a=c;
            }
        };
        const auto polar=Fleet::Builder::axes(V(.27f,1,.19f));
        for(int i=-5;i<=5;++i){
            const float angle=i*.26f;
            orbit(centre+globeRadius*std::sin(angle)*polar[2],polar[2],globeRadius*std::cos(angle),i?.004f:.009f,i?blue:aqua);
        }
        for(int i=0;i<12;++i)orbit(centre,polar*Fleet::Builder::circle(i,24),globeRadius-.003f,.0035f,blue);
        for(float sign:{-1.f,1.f}){
            const V axis(.39f*sign,1,.26f),r=Fleet::Builder::axes(axis)*Fleet::Builder::circle(sign<0?5:8,12);
            const float radius=.846f+.078f*sign;
            b.ring(centre,axis,radius,.008f,aqua,Fleet::Light);
            b.box(centre+radius*r,V(.034f),sign>0?milk:glow,Fleet::Light,.021f);
        }
    }
    // Sweep the layered work surface, fascia and padded wrist rest around
    // each operator. The same curve places the hand and the collision lip.
    void wingDesk(float x){
        using Profile=std::array<V,10>;
        auto section=[&](float u){
            const float z=helmZ+DeskCurve(u);
            auto p=[&](float h,float d){return at(x+u,h,z+d);};
            return Profile{p(.855f,-.49f),p(.855f,.48f),p(.914f,deskHalfDepth),p(1.001f,deskHalfDepth),
                           p(1.051f,.54f),p(1.051f,-.53f),p(1.03f,-deskHalfDepth),p(.984f,-deskHalfDepth),
                           p(.966f,-.581f),p(.922f,-.58f)};
        };
        const int steps=b.detail?24:10;
        auto a=section(-deskHalfWidth);
        for(int j=1;j<=steps;++j){
            const auto c=section(deskHalfWidth*(2.f*j/steps-1.f));
            for(int i=0;i<10;++i){
                const int k=(i+1)%10;
                const int mat=i==7?Fleet::Light:i==5 || i==6?hide:i==2 || i==8?brass:23;
                const auto tint=mat==hide?suede:mat==brass?gold:mat==Fleet::Light?ice:ink;
                b.quad(a[i],c[i],c[k],a[k],tint,mat);
                if(j==1)b.tri((a[2]+a[8])*.5f,a[i],a[k],gold,brass);
                if(j==steps)b.tri((c[2]+c[8])*.5f,c[k],c[i],gold,brass);
            }
            a=c;
        }
    }
    void bridge(){
        navigation();
        using P=glm::vec2;
        const V bright=night?V(.59f,.41f,1.05f):ice,amber(1.08f,.53f,.115f),dim(.032f,.19f,.26f);
        const V up(0,1,0);
        // A full-height acoustic bulkhead wraps both faces of a chamfered
        // arch. The casino and the bridge have independent lighting.
        const float wings=bridgeWidth-portalHalf;
        box(0,2.96f,bulkhead,2*portalHalf,.48f,2*wallDepth,enamel,9);
        // One continuous carpet follows the entire flight line. The hem
        // shares its edges with the pile and stops short of the jambs,
        // chart ring and console plinths. Keep it out of the desk rotations.
        constexpr float back=bulkhead+.37f,front=helmZ+1.45f;
        constexpr float middle=(back+front)*.5f,edge=helmX+2.57f;
        const int steps=b.detail?10:4;
        auto point=[&](int i,float inset,float h){
            const int corner=i/(steps+1);
            const float a=(corner+float(i%(steps+1))/steps)*glm::half_pi<float>();
            constexpr float r=1.32f;
            return at((corner==0 || corner==3?1.f:-1.f)*(edge-r)+(r-inset)*std::cos(a),h,
                      middle+(corner<2?1.f:-1.f)*((front-back)*.5f-r)+(r-inset)*std::sin(a));
        };
        constexpr float pile=.006f;
        const int vertices=4*(steps+1);
        for(int i=0;i<vertices;++i){
            const int j=(i+1)%vertices;
            auto border=[&](float lo,float y,float hi,V tint){
                b.quad(point(i,lo,y),point(i,hi,pile),point(j,hi,pile),point(j,lo,y),tint,cloth);
            };
            border(0,.0004f,.028f,suede*.52f);
            border(.028f,pile,.067f,gold);
            border(.067f,pile,.17f,suede*.70f);
            border(.17f,pile,.188f,gold);
            b.tri(at(0,pile,middle),point(j,.188f,pile),point(i,.188f,pile),suede,cloth);
        }
        for(float s:{-1.f,1.f}){
            const float x=s*(portalHalf+wings*.5f);
            box(x,1.60f,bulkhead,wings,3.2f,.24f,ink,23);
            for(float face:{-1.f,1.f}){
                const float z=bulkhead+face*.15f;
                box(x,1.57f,z,wings-.08f,2.94f,.08f,enamel,9,.038f);
                box(x,1.54f,z+.043f*face,wings-.54f,1.84f,.024f,timber,oak,.01f);
                for(float y:{.59f,2.49f})
                    box(x,y,z+.045f*face,wings-.36f,.025f,.028f,gold,brass);
                if(b.detail)for(int j=0;j<14;++j)
                    box(s*(bridgeWidth-.42f-j*.13f),1.54f,z+.062f*face,.054f,1.79f,.031f,gold,brass,.009f);
            }
            const V jamb=at(s*portalHalf,2.21f,bulkhead),corner=at(s*(portalHalf-.51f),2.72f,bulkhead);
            for(float face:{-1.f,1.f}){
                const V dz(0,0,.19f*face);
                const V tip=jamb+.51f*up;
                if(face==s)b.tri(jamb+dz,tip+dz,corner+dz,enamel,9);
                else b.tri(jamb+dz,corner+dz,tip+dz,enamel,9);
            }
            box(s*portalHalf,1.10f,bulkhead,.17f,2.24f,.42f,steel,2,.045f);
            b.beam(jamb,corner,.207f,.086f,steel,2,.042f);
            box(s*(portalHalf-.09f),1.09f,bulkhead,.035f,2.19f,.13f,glow,Fleet::Light);
            b.beam(jamb-V(s*.09f,.03f,0),corner-V(s*.03f,.09f,0),.065f,.016f,glow,Fleet::Light);
            // Recessed strip lights and ribs around the panoramic glazing.
            for(float u:{2.58f,8.12f}){
                const float back=bulkhead+.24f,end=WindowZ(u)-1.92f;
                const float centre=.5f*(back+end);
                box(s*u,3.36f,centre,.40f,.122f,end-back,ink,23,.049f);
                box(s*u,3.293f,centre,.14f,.016f,end-back-.17f,glow,Fleet::Light);
                const int ribs=8;
                if(b.detail)for(int k=0;k<ribs;++k)
                    box(s*u,3.278f,glm::mix(back,end,(k+.5f)/ribs),.23f,.023f,.046f,steel,2);
            }
        }
        box(0,2.72f,bulkhead,2*portalHalf-1.f,.17f,.42f,steel,2,.04f);
        box(0,2.63f,bulkhead,2*portalHalf-1.04f,.035f,.13f,glow,Fleet::Light);
        // Lower centre station carries the three live flight displays and
        // articulated sticks. Leave an unobstructed view above their bezel.
        box(0,.084f,helmZ,1.94f,.15f,.95f,ink,23,.065f);
        box(0,.17f,helmZ,1.83f,.03f,.83f,glow,Fleet::Light);
        box(0,.53f,helmZ,1.73f,.70f,.79f,enamel,9,.078f);
        box(0,.92f,helmZ,2.24f,.15f,1.20f,gold,brass,.048f);
        box(0,.993f,helmZ+.005f,2.22f,.07f,1.16f,ink,23,.027f);
        // Match the lower shelf so the display feet and flanges of the
        // articulated sticks seat against the same machined front edge.
        b.box(helmOffset+V(0,.019f,2.62f),V(1.03f,.054f,.24f),steel,2,.011f);
        if(b.detail)for(int i=-9;i<=9;++i)
            box(.078f*i,.58f,helmZ-.399f,.028f,.36f,.026f,steel,2,.008f);
        // Cant both displays and turn the desks toward the central pilot.
        const glm::mat3 frame(V(-1,0,0),V(0,.978148f,.207912f),V(0,.207912f,-.978148f));
        for(float x:{helmX,-helmX}){
            const bool flight=x>0;
            const auto first=b.vertices.size();
            auto orient=[&]{
                const V pivot=at(x,0,helmZ);
                const float sine=std::copysign(wingSin,x);
                const glm::mat3 turn(V(wingCos,0,-sine),up,V(sine,0,wingCos));
                for(auto i=first;i<b.vertices.size();++i){
                    auto& vertex=b.vertices[i];
                    vertex.position=pivot+turn*(vertex.position-pivot);
                    vertex.normal=turn*vertex.normal;
                }
            };
            for(float s:{-1.f,1.f}){
                const float u=x+s*1.07f;
                box(u,.082f,helmZ,.57f,.15f,1.01f,ink,23,.055f);
                box(u,.158f,helmZ,.48f,.026f,.93f,glow,Fleet::Light);
                box(u,.52f,helmZ,.45f,.73f,.88f,timber,oak,.074f);
                box(u,.525f,helmZ-.444f,.28f,.61f,.025f,enamel,9,.012f);
                box(u,.525f,helmZ-.464f,.023f,.53f,.02f,gold,brass);
            }
            box(x,.815f,helmZ+.08f,2.67f,.18f,.61f,timber,oak,.045f);
            wingDesk(x);
            const V origin=at(x,1.495f,helmZ+.21f);
            auto face=[&](float z,V half,V tint,int mat,float edge){
                b.box(origin+z*frame[2],half,tint,mat,edge,frame);
            };
            face(0,{1.435f,.478f,.08f},enamel,9,.052f);
            face(.072f,{1.404f,.452f,.019f},gold,brass,.014f);
            face(.09f,{1.392f,.443f,.018f},ink,23,.014f);
            face(.109f,{1.306f,.377f,.005f},V(.006f,.026f,.047f),Fleet::Light,0);
            if(!b.detail){orient();continue;}
            auto pixel=[&](P p,float z){return origin+frame*V(p,.115f+z);};
            auto line=[&](P a,P c,float w,V color,float z=.004f){
                const P t=glm::normalize(P(a.y-c.y,c.x-a.x))*(w*.5f);
                b.quad(pixel(a-t,z),pixel(c-t,z),pixel(c+t,z),pixel(a+t,z),color,Fleet::Light);
            };
            auto radial=[](float a){return P(std::sin(a),std::cos(a));};
            auto arc=[&](P p,float r,float span,float w,V tint){
                for(int k=-20;k<20;++k)
                    line(p+radial(k*span/20)*r,p+radial((k+1)*span/20)*r,w,tint);
            };
            for(float s:{-1.f,1.f}){
                for(int j=-3;j<=3;++j){
                    const V key=pixel({s*1.35f,j*.096f},0);
                    b.box(key,{.026f,.032f,.013f},steel,2,.005f,frame);
                    b.box(key+.014f*frame[2],{.012f,.003f,.002f},j?bright:amber,Fleet::Light,0,frame);
                }
                for(int j=0;j<3;++j){
                    const float u=x+s*(.775f+j*.217f);
                    post(u,helmZ-.35f,1.05f,1.08f,.079f,gold);
                    post(u,helmZ-.35f,1.08f,1.136f,.064f,ink,13);
                    const auto c=at(u,1.138f,helmZ-.35f);
                    b.beam(c,c+.05f*V(.36f*(j-1),0,1),.006f,.003f,ice,Fleet::Light);
                    for(int k=0;k<2;++k){
                        box(u,1.074f,helmZ-.14f+.12f*k,.165f,.05f,.087f,steel,2,.012f);
                        box(u,1.101f,helmZ-.14f+.12f*k,.1f,.005f,.019f,k || j?bright:amber,Fleet::Light);
                    }
                }
            }
            if(flight){
                // Attitude horizon, pitch ladder, bank scale and two vertical tapes.
                for(float s:{-1.f,1.f}){
                    line({-.46f,.168f*s},{.46f,.168f*s},.333f,
                         s>0?V(.02f,.13f,.285f):V(.125f,.055f,.025f),0);
                    for(int j=-6;j<=6;++j)
                        line({s*.53f,j*.055f},{s*(j%3?.58f:.63f),j*.055f},.012f,ice);
                    line({s*.58f,-.024f},{s*.72f,-.024f},.041f,bright);
                    for(int j=1;j<=5;++j){
                        const float w=j%2?.075f:.145f;
                        line({-w,s*j*.055f},{w,s*j*.055f},.009f,milk);
                    }
                    line({s*.26f,.011f},{s*.085f,.011f},.023f,amber,.009f);
                    line({s*.085f,.011f},{s*.041f,-.038f},.019f,amber,.009f);
                }
                line({-.46f,0},{.46f,0},.011f,ice);
                for(int j=-5;j<=5;++j)line(radial(j*.15f)*.29f,radial(j*.15f)*.325f,.012f,milk);
                // A route with illuminated fixes on the outboard scope.
                const P scope(-1,0);
                for(float r:{.13f,.26f})arc(scope,r,3.141593f,.008f,dim);
                for(P p:{P(-.18f,-.13f),P(-.06f,.095f),P(.105f,.15f)}){
                    line(scope+p,scope+p+P(.035f,.065f),.017f,bright);
                    arc(scope+p,.026f,3.141593f,.009f,amber);
                }
                line({-1.18f,-.13f},{-1.06f,.095f},.009f,ice);
                line({-1.06f,.095f},{-.895f,.15f},.009f,ice);
                for(float s:{-1.f,1.f}){
                    post(x+s*.27f,helmZ-.25f,1.05f,1.119f,.104f,steel,2);
                    const V base=at(x+s*.27f,1.119f,helmZ-.25f),tip=base+V(.038f*s,.165f,-.048f);
                    b.tube(base,tip,.026f,steel,2,12);
                    b.box(tip,{.055f,.099f,.06f},suede,hide,.032f);
                    b.box(tip+.10f*up,{.032f,.009f,.031f},amber,Fleet::Light,.006f);
                }
            }else{
                // Independent thrust needles and quadrant levers.
                for(float s:{-1.f,1.f}){
                    const P hub(.385f*s,-.028f);
                    arc(hub,.288f,2.38f,.023f,bright);
                    for(int j=-8;j<=8;++j){
                        const auto d=radial(j*.29f);
                        line(hub+d*(j%2?.237f:.211f),hub+d*.265f,.012f,j>5?amber:ice);
                    }
                    line(hub,hub+.248f*radial(.74f+.33f*s),.025f,amber,.009f);
                    arc(hub,.045f,3.141593f,.021f,milk);
                    const float u=x+.145f*s;
                    box(u,1.084f,helmZ-.22f,.245f,.081f,.54f,steel,2,.032f);
                    box(u,1.125f,helmZ-.22f,.071f,.01f,.464f,ink,13);
                    const V a=at(u,1.13f,helmZ-.20f),c=a+V(0,.146f,-.082f+s*.035f);
                    b.beam(a,c,.022f,.028f,gold,brass);
                    b.tube(c-V(.11f,0,0),c+V(.11f,0,0),.056f,suede,hide,16);
                    b.box(c+.055f*up,{.079f,.005f,.009f},bright,Fleet::Light);
                }
            }
            for(float s:{-1.f,1.f})if(!flight || s>0)for(int j=0;j<6;++j){
                const P p(s-.2f,.255f-.101f*j);
                line(p,p+P(.4f,0),.036f,dim);
                line(p,p+P(.09f+.048f*((3*j+int(s)+7)%7),0),.024f,j==2?amber:bright,.008f);
            }
            orient();
        }
    }
};

inline void Append(Mesh& mesh,bool night,bool detailed,int* chairStart){
    Salon salon{{mesh,detailed},night};
    salon.hull();salon.spa();salon.conference();salon.bedroom();salon.lounge();salon.bridge();salon.games();
    if(chairStart)*chairStart=int(mesh.size());
    for(int i=0;i<4;++i)salon.chair(i);
}
}
