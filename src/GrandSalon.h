#pragma once
#include "GrandDeck.h"
#include "SolenneService.h"
#include "ExplorerMesh.h"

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
        for(float y:{8.23f,floor+.027f}){
            b.tube({0,y,origin},{0,y+.008f,origin},.78f,ink,6,36);
            b.ring({0,y+.014f,origin},{0,1,0},.73f,.015f,gold,brass);
            for(float s:{-1.f,1.f})
                b.beam({.26f*s,y+.016f,origin-.11f},{0,y+.016f,origin+.11f},.02f,.01f,glow,Fleet::Light);
        }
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
            if(b.detail)LuxuryMesh::Serve(b,at(x,.915f,z+.36f),LuxuryMesh::Flute);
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
    void spa(){
        box(4.11f,1.60f,-1.99f,6.18f,3.21f,.18f,marble,stone);
        box(1.1f,1.60f,-2.55f,.16f,3.21f,1.12f,timber,oak);
        box(1.1f,1.60f,-6.96f,.16f,3.21f,2.68f,timber,oak);
        box(4.11f,.015f,-5.19f,6.19f,.016f,6.21f,marble,stone);
        const V up(0,1,0),pool=at(spaX,0,spaZ);
        b.tube(pool,pool+.62f*up,1.43f,marble,stone,48);
        for(float h:{.09f,.54f})b.ring(pool+h*up,up,1.43f,.024f,gold,brass);
        b.ring(pool+.668f*up,up,1.32f,.126f,milk,stone);
        b.tube(pool+.621f*up,pool+.665f*up,1.24f,V(.032f,.41f,.48f),25,48);
        for(int j=0;j<12;++j){
            const float a=j*.523599f;
            const V axis(std::sin(a),0,std::cos(a));
            b.tube(pool+.696f*up+axis*1.23f,pool+.696f*up+axis*1.17f,.043f,steel,2,12);
            if(b.detail)for(int k=0;k<7;++k){
                const V bubble=axis*(.85f+.041f*k)+glm::cross(up,axis)*(.093f*std::sin(j*1.31f+k*2.47f));
                b.ring(pool+.668f*up+bubble,up,.012f+.007f*((k+3*j)%4),.003f,milk,2);
            }
        }
        post(spaX,spaZ-1.43f,.39f,1.07f,.045f,gold);
        b.tube(at(spaX,1.07f,spaZ-1.43f),at(spaX,1.07f,spaZ-.97f),.046f,gold,brass);
        // Walk-in rainfall shower, thermostatic controls and channel drain.
        box(6.16f,1.59f,-7.99f,1.98f,3.2f,.52f,marble,stone);
        box(5.18f,1.54f,-7.19f,.104f,3.08f,2.18f,marble,stone);
        box(5.18f,1.55f,-6.08f,.13f,3.1f,.046f,gold,brass);
        post(6.12f,-6.92f,2.67f,3.19f,.043f,gold);
        post(6.12f,-6.92f,2.59f,2.68f,.42f,gold);
        post(6.12f,-6.92f,2.581f,2.60f,.39f,ink);
        for(int j=-3;j<=3;++j)for(int k=-3;k<=3;++k)if(j*j+k*k<13)
            post(6.12f+.10f*j,-6.92f+.10f*k,2.566f,2.585f,.012f,steel);
        box(6.12f,.033f,-7.58f,1.43f,.017f,.118f,ink,2);
        for(int i=0;i<14;++i)box(5.48f+.097f*i,.044f,-7.58f,.026f,.006f,.109f,steel,2);
        for(float s:{-1.f,1.f})b.tube(at(6.12f+.15f*s,1.14f,-7.74f),at(6.12f+.15f*s,1.14f,-7.66f),.067f,gold,brass);
    }

    void lounge(){
        // Tufted L-shaped banquette, inset reading lamps and two marble tables.
        for(bool side:{true,false}){
            const V centre=side?at(6.45f,0,.76f):at(4.35f,0,3.1f);
            auto part=[&](V p,V size,V tint,int mat,float r){
                if(!side){std::swap(p.x,p.z);std::swap(size.x,size.z);}
                b.box(centre+p,size*.5f,tint,mat,r);
            };
            part({0,.21f,0},{1.12f,.32f,3.91f},timber,oak,.07f);
            part({0,.109f,0},{1.128f,.045f,3.92f},gold,brass,.014f);
            for(int i=-1;i<=1;++i){
                part({-.12f,.452f,1.281f*i},{.901f,.21f,1.25f},milk,hide,.088f);
                part({.337f,.792f,1.281f*i},{.35f,.854f,1.25f},suede,cloth,.122f);
                part({.071f,.764f,1.281f*i},{.22f,.45f,.55f},i?enamel:gold,silk,.104f);
            }
        }
        for(float s:{-1.f,1.f}){
            const float z=.76f+s*.66f;
            post(4.2f,z,0,.40f,.29f,gold);
            post(4.2f,z,.4f,.48f,.61f,marble,stone);
            if(b.detail)for(int i=0;i<4;++i)LuxuryMesh::Serve(b,at(4.05f+i*.102f,.55f,z),i);
        }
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
        if(b.detail)for(int i=0;i<12;++i)
            LuxuryMesh::Serve(b,at(-4.5f+i*.23f,1.057f,-7.34f),i%8);
    }
    void bridge(){
        for(int i=-1;i<=1;++i){
            const float x=i*2.86f;
            box(x,.47f,6.99f,2.12f,.94f,.82f,timber,oak,.08f);
            box(x,.93f,6.96f,2.47f,.15f,1.19f,gold,brass,.066f);
            box(x,1.007f,6.96f,2.43f,.088f,1.16f,ink,23,.04f);
            box(x,1.479f,7.29f,2.26f,.93f,.147f,ink,23,.061f);
            box(x,1.479f,7.21f,2.13f,.809f,.017f,V(.014f,.072f,.12f),Fleet::Light);
            for(int j=0;j<3;++j)b.ring(at(x-.43f,1.48f,7.19f-j*.002f),{0,0,1},.113f+j*.093f,.008f,j==i+1?glow:ice,Fleet::Light);
            for(int j=0;j<9;++j){
                const float w=.24f+.51f*std::abs(std::cos(j*.78f+i));
                box(x+.04f+w*.5f,1.19f+j*.071f,7.19f,w,.024f,.012f,j==4?glow:ice,Fleet::Light);
            }
            if(b.detail)for(int row=0;row<4;++row)for(int j=-6;j<=6;++j){
                const float u=x+.107f*j,z=6.56f+row*.12f;
                box(u,1.072f,z,.091f,.045f,.091f,steel,2,.012f);
                box(u,1.098f,z,.049f,.007f,.036f,(j+row)%5?ice:glow,Fleet::Light);
            }
            for(float s:{-1.f,1.f}){
                post(x+.94f*s,6.73f,1.04f,1.13f,.118f,gold);
                post(x+.94f*s,6.73f,1.13f,1.29f,.06f,ink);
            }
        }
    }
};

inline void Append(Mesh& mesh,bool night,bool detailed,int* chairStart){
    Salon salon{{mesh,detailed},night};
    salon.hull();salon.spa();salon.conference();salon.lounge();salon.bridge();
    if(chairStart)*chairStart=int(mesh.size());
    for(int i=0;i<4;++i)salon.chair(i);
}
}
