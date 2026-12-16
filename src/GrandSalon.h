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
    void hull(){
        // Continuous sills, window ribbons and lintels overlap at all four corners.
        box(0,-.43f,0,14.73f,.86f,16.92f,enamel,9,.18f);
        box(0,-.14f,0,14.9f,.095f,17.08f,gold,brass,.03f);
        box(0,.003f,0,14.46f,.01f,16.66f,timber,oak);
        box(0,3.37f,0,14.87f,.35f,17.06f,enamel,9,.115f);
        box(0,3.56f,0,13.91f,.23f,16.05f,ink,9,.105f);
        box(0,3.68f,0,13.5f,.09f,15.64f,enamel,9,.037f);
        for(float s:{-1.f,1.f})for(bool end:{false,true}){
            const float w=end?width:length,edge=end?length:width;
            auto frame=[&](float u,float y,float v,float a,float h,float d,V c,int mat){
                if(end)box(u,y,s*(edge+v),a,h,d,c,mat);
                else box(s*(edge+v),y,u,d,h,a,c,mat);
            };
            frame(0,.39f,0,w*2+.21f,.82f,.18f,marble,stone);
            frame(0,2.98f,0,w*2+.21f,.48f,.2f,enamel,9);
            for(float y:{.77f,2.77f}){
                frame(0,y,0,w*2+.28f,.086f,.29f,gold,brass);
                frame(0,y,-.15f,w*2,.015f,.019f,glow,Fleet::Light);
            }
            const V normal=end?V(0,0,s):V(s,0,0),up(0,1,0);
            const V a=glm::cross(up,normal)*(w+.02f),p=at(0,0,0)+normal*edge;
            b.quad(p-a+.76f*up,p+a+.76f*up,p+a+2.8f*up,p-a+2.8f*up,V(.07f,.18f,.25f),ExplorerMesh::Windscreen);
            for(int i=-3;i<=3;++i){
                frame(w*i/3,1.76f,0,.116f,2.10f,.23f,ink,6);
                frame(w*i/3,1.76f,-.126f,.036f,2.06f,.028f,gold,brass);
            }
        }
        for(float s:{-1.f,1.f}){
            // Swept buttresses outside the panoramic glass.
            for(int k=0;k<4;k++){
                const float z=-7.9f+k*5.25f;
                const auto base=at(s*7.55f,-.63f,z-.38f),top=at(s*7.32f,3.41f,z+.37f);
                b.beam(base,top,.16f,.125f,enamel,9,.064f);
                b.beam(base+V(.17f*s,0,0),top+V(.17f*s,0,0),.022f,.052f,gold,brass);
            }
            box(s*.88f,.019f,0,.024f,.016f,15.84f,gold,brass);
            box(s*.91f,3.15f,0,.12f,.09f,16.24f,timber,oak);
            box(s*.91f,3.094f,0,.05f,.024f,16.18f,glow,Fleet::Light);
        }
        box(0,.013f,0,1.71f,.012f,15.84f,suede,cloth);
    }
    void conference(){
        for(float s:{-1.f,1.f}){
            box(-3.89f,1.60f,s*3.22f,6.62f,3.21f,.18f,timber,oak);
            box(-.66f,1.6f,s*2.13f,.16f,3.21f,2.24f,marble,stone);
            box(-.66f,1.6f,s*1.03f,.18f,3.21f,.055f,gold,brass);
            box(-4.13f,1.59f,s*3.10f,3.47f,1.69f,.089f,ink,23,.04f);
            for(int j=0;j<19;++j){
                const float h=.09f+.48f*std::abs(std::sin(float(j)*.47f+s));
                box(-5.52f+j*.154f,1.22f+h*.5f,s*3.05f,.093f,h,.014f,j%3?ice:glow,Fleet::Light);
            }
            post(boardX,s*1.36f,0,.74f,.18f,gold);
            post(boardX,s*1.36f,0,.048f,.44f,ink);
        }
        box(boardX,.019f,0,5.63f,.018f,5.66f,suede,cloth);
        box(boardX,.75f,0,1.38f,.112f,3.58f,gold,brass,.049f);
        box(boardX,.813f,0,1.37f,.06f,3.57f,marble,stone,.025f);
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
        pad({0,.389f,0},{.351f,.041f,.336f},gold,brass,.034f);
        pad({0,.455f,0},{.357f,.052f,.343f},suede,hide,.042f);
        pad({0,.969f,-.51f},{.365f,.555f,.053f},timber,oak,.043f);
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
        const V up(0,1,0),pool=at(spaX,0,spaZ);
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
        const auto aqua=night?V(.04f,.22f,.36f):V(.025f,.40f,.46f);
        box(spaX,.526f,spaZ,2*inner+.06f,.008f,2*inner+.06f,aqua,25);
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
                for(int k=0;k<5;++k){
                    const V p=jet+V(.09f*std::sin(i+2.47f*k),-.014f,-s*(.11f+.055f*k));
                    b.ring(p,up,.016f+.005f*((k+i+3)%3),.003f,milk,2);
                }
            }
        }
        // Flush nozzles use a single downward-facing quad each.
        const V dx(.013f,0,0),dz(0,0,.013f);
        for(int i=-7;i<=7;++i)for(int j=-7;j<=7;++j){
            const V p=pool+V(i*.15f,2.950f,j*.15f);
            b.quad(p-dx,p-dz,p+dx,p+dz,ink,23);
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
    void lounge(){
        // Refrigerated drawers with recessed handles and open bottle display.
        box(-4.16f,.45f,-7.71f,5.96f,.9f,1.16f,timber,oak,.05f);
        box(-4.16f,.942f,-7.71f,5.96f,.085f,1.16f,marble,stone,.035f);
        box(-5.96f,.37f,-4.39f,2.4f,.74f,.92f,timber,oak,.06f);
        box(-5.96f,.79f,-4.39f,2.4f,.10f,.92f,marble,stone,.03f);
        for(int i=0;i<6;++i){
            const float x=-6.64f+.99f*i;
            box(x,.479f,-7.126f,.94f,.79f,.05f,ink,23,.023f);
            box(x,.739f,-7.079f,.64f,.035f,.064f,gold,brass,.012f);
            box(x,.636f,-7.097f,.109f,.046f,.014f,ice,Fleet::Light);
        }
        for(float x:{-6.54f,-5.43f}){
            box(x,1.86f,-7.75f,1.06f,1.77f,.85f,steel,2,.037f);
            box(x,1.86f,-7.32f,1.03f,1.75f,.075f,ink,23,.033f);
            box(x+.418f,1.86f,-7.23f,.035f,1.27f,.107f,gold,brass,.014f);
            box(x-.18f,2.27f,-7.276f,.32f,.12f,.021f,ice,Fleet::Light);
        }
        for(int layer=0;layer<3;++layer){
            const float y=1.22f+.39f*layer;
            box(-3.04f,y,-7.89f,3.33f,.062f,.50f,timber,oak);
            box(-3.04f,y-.024f,-7.62f,3.33f,.022f,.036f,glow,Fleet::Light);
            if(b.detail)for(int j=0;j<12;++j){
                const float x=-4.42f+j*.252f;
                post(x,-7.86f,y+.031f,y+.209f,.061f,j%2?suede:gold,23);
                post(x,-7.86f,y+.209f,y+.30f,.024f,gold);
                post(x,-7.86f,y+.068f,y+.145f,.062f,milk,6);
            }
        }
        if(b.detail)for(int i=0;i<12;++i){
            // Each model is held at its grip. Rest its actual base on a
            // brass-trimmed saucer instead of lining up the grips in air.
            constexpr float gripHeight[]={.069f,.022f,.018f,.009f,.068f,.068f,.068f,.060f};
            const float x=-4.5f+i*.23f;
            const int item=i%8;
            post(x,-7.34f,.9845f,.990f,.083f,gold);
            post(x,-7.34f,.990f,.994f,.077f,milk,stone);
            LuxuryMesh::Serve(b,at(x,.994f+gripHeight[item],-7.34f),item);
        }
    }
    void games(){
        for(int i=0;i<4;++i){
            const auto& s=stations[i];
            Fleet::GameFurniture(b,i,at(s.x,0,s.z),night);
        }
    }
    void bridge(){
        using P=glm::vec2;
        const V bright=night?V(.59f,.41f,1.05f):ice,amber(1.08f,.53f,.115f),dim(.032f,.19f,.26f);
        const V up(0,1,0);
        // The two consoles share a low sill. Cant the glass toward a standing
        // pilot, with screen coordinates running right and up when facing +Z.
        const glm::mat3 frame(V(-1,0,0),V(0,.978148f,.207912f),V(0,.207912f,-.978148f));
        for(float x:{helmX,-helmX}){
            const bool flight=x>0;
            for(float s:{-1.f,1.f}){
                const float u=x+s*1.07f;
                box(u,.082f,helmZ,.57f,.15f,1.01f,ink,23,.055f);
                box(u,.158f,helmZ,.48f,.026f,.93f,glow,Fleet::Light);
                box(u,.52f,helmZ,.45f,.73f,.88f,timber,oak,.074f);
                box(u,.525f,6.516f,.28f,.61f,.025f,enamel,9,.012f);
                box(u,.525f,6.496f,.023f,.53f,.02f,gold,brass);
            }
            box(x,.815f,7.14f,2.67f,.18f,.61f,timber,oak,.045f);
            box(x,.93f,helmZ,2*deskHalfWidth,.15f,2*deskHalfDepth,gold,brass,.058f);
            box(x,1.007f,helmZ,2.96f,.088f,1.165f,ink,23,.036f);
            box(x,.995f,6.388f,2.68f,.082f,.056f,suede,hide,.022f);
            const V origin=at(x,1.495f,7.24f);
            auto face=[&](float z,V half,V tint,int mat,float edge){
                b.box(origin+z*frame[2],half,tint,mat,edge,frame);
            };
            face(0,{1.435f,.478f,.08f},enamel,9,.052f);
            face(.072f,{1.404f,.452f,.019f},gold,brass,.014f);
            face(.09f,{1.392f,.443f,.018f},ink,23,.014f);
            face(.109f,{1.306f,.377f,.005f},V(.006f,.026f,.047f),Fleet::Light,0);
            if(!b.detail)continue;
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
                    post(u,6.61f,1.05f,1.08f,.079f,gold);
                    post(u,6.61f,1.08f,1.136f,.064f,ink,13);
                    const auto c=at(u,1.138f,6.61f);
                    b.beam(c,c+.05f*V(.36f*(j-1),0,1),.006f,.003f,ice,Fleet::Light);
                    for(int k=0;k<2;++k){
                        box(u,1.074f,6.82f+.12f*k,.165f,.05f,.087f,steel,2,.012f);
                        box(u,1.101f,6.82f+.12f*k,.1f,.005f,.019f,k || j?bright:amber,Fleet::Light);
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
                    post(x+s*.27f,6.71f,1.05f,1.119f,.104f,steel,2);
                    const V base=at(x+s*.27f,1.119f,6.71f),tip=base+V(.038f*s,.165f,-.048f);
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
                    box(u,1.084f,6.74f,.245f,.081f,.54f,steel,2,.032f);
                    box(u,1.125f,6.74f,.071f,.01f,.464f,ink,13);
                    const V a=at(u,1.13f,6.76f),c=a+V(0,.146f,-.082f+s*.035f);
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
