#pragma once
#include "WayfarerLayout.h"
#include "VehicleBuilder.h"

namespace Wayfarer {
namespace Rooms {
struct Decor {
    using V=glm::vec3;
    Fleet::Builder& b;
    float s;
    static constexpr int wood=9,metal=2,lamp=3,cloth=4;
    const V teal{.032,.163,.167},jade{.063,.298,.274},gold{.84,.522,.168};
    const V cream{.895,.819,.674},linen{.961,.909,.815},ink{.025,.048,.072};
    const V walnut{.279,.102,.043},oak{.44,.216,.111},glow{1.22,.73,.345};
    V at(float x,float h,float z)const{return {x*s,8.20f+h,z};}
    void box(float x,float h,float z,float w,float y,float d,V color,float edge=0,int finish=wood){
        b.box(at(x,h,z),V(w,y,d)*.5f,color,finish,edge);
    }
    void slab(Footprint f,float h,float y,V color,float edge=0,int finish=wood){
        box(f.x,h,f.z,f.width,y,f.length,color,edge,finish);
    }
    void drum(float x,float h,float z,float r,float y,V color,int finish=metal){
        b.tube(at(x,h,z),at(x,h+y,z),r,color,finish,12);
    }
    void berth(){
        slab(bulkhead,1.725f,3.45f,walnut);
        slab(screen,1.725f,3.45f,teal);
        slab(jamb,1.725f,3.45f,teal);
        slab(bed,.35f,.68f,linen,.12f,cloth);
        if(!b.detail)return;
        // Recessed entry, illuminated jambs, brass inlay along the corridor.
        box(1.75f,3.f,-12.8f,.30f,.90f,1.66f,walnut);
        for(float z:{-13.66f,-11.94f}){
            box(1.75f,1.28f,z,.318f,2.56f,.06f,gold,0,metal);
            box(1.585f,1.28f,z,.01f,2.56f,.022f,glow,0,lamp);
        }
        for(auto f:{screen,jamb}){
            for(float y:{.14f,2.99f})box(1.595f,y,f.z,.01f,.046f,f.length,gold,0,metal);
            box(1.59f,.225f,f.z,.012f,.018f,f.length,glow,0,lamp);
        }
        // Floating bed plinth, folded coverlet and buttoned headboard.
        box(bed.x,.011f,-15.20f,3.92f,.019f,4.57f,teal,0,cloth);
        for(float v:{-1.f,1.f})box(bed.x+v*1.83f,.022f,-15.20f,.033f,.005f,4.43f,gold);
        box(bed.x,.16f,bed.z,2.124f,.29f,2.68f,walnut,.035f);
        box(bed.x,.317f,bed.z,2.12f,.042f,2.698f,gold,.014f,metal);
        box(bed.x,.698f,-15.88f,2.11f,.135f,1.76f,cream,.057f,cloth);
        box(bed.x,.786f,-15.41f,2.114f,.056f,.49f,teal,.021f,cloth);
        for(float z:{-15.59f,-15.54f,-15.28f,-15.23f})box(bed.x,.816f,z,2.1f,.006f,.021f,gold);
        box(head.x,1.44f,-17.83f,4.01f,2.85f,.226f,walnut,.047f);
        for(int k=-4;k<=4;++k)
            box(bed.x+.255f*k,1.16f,-17.65f,.246f,1.25f,.16f,teal,.05f,cloth);
        for(float v:{-1.f,1.f}){
            box(bed.x+v*pillowSide,.789f,pillowZ,.89f,.22f,.533f,linen,.092f,cloth);
            // Keep the decorative cushions against the headboard, clear
            // of the sleepers' shoulders and life support packs.
            box(bed.x+v*pillowSide,.94f,-17.51f,.53f,.34f,.106f,jade,.045f,cloth);
            float x=bed.x+v*1.592f;
            box(x,.417f,head.z,.779f,.38f,.891f,oak,.046f);
            box(x,.64f,head.z,.794f,.07f,.911f,cream,.031f);
            box(x,.49f,-17.033f,.316f,.035f,.036f,gold,0,metal);
            drum(x,1.34f,-17.32f,.026f,2.102f,gold);
            drum(x,1.055f,-17.32f,.132f,.30f,cream,cloth);
            drum(x,1.045f,-17.32f,.111f,.012f,glow,lamp);
            for(int k=-2;k<=2;++k)box(x+k*.14f,1.71f,-17.711f,.038f,2.17f,.026f,oak);
        }
        box(head.x,2.822f,-17.681f,3.925f,.026f,.066f,glow,0,lamp);
        // Framed seascape over the double bed.
        box(head.x,2.27f,-17.687f,2.26f,.766f,.068f,gold,.022f,metal);
        box(head.x,2.27f,-17.645f,2.20f,.706f,.022f,ink);
        b.tube(at(5.27f,2.36f,-17.631f),at(5.27f,2.36f,-17.619f),.153f,gold,metal,24);
        for(int k=-3;k<=3;++k){
            float x=head.x+.292f*k,h=2.091f+.071f*std::cos(k*1.49f);
            b.tri(at(x-.223f,1.95f,-17.596f),at(x,h,-17.598f),at(x+.213f,1.95f,-17.597f),k%2?jade:teal,cloth);
        }
        slab(desk,.789f,.092f,oak,.034f);
        for(float v:{-1.f,1.f}){
            box(desk.x,.396f,desk.z+v*1.19f,.711f,.788f,.095f,teal);
            box(desk.x,.729f,desk.z+v*1.19f,.717f,.041f,.099f,gold);
        }
        box(desk.x,.852f,desk.z,.528f,.04f,.81f,teal,.014f,cloth);
        box(desk.x,.881f,desk.z,.314f,.021f,.6f,linen);
    }
    void sofaGroup(Footprint f,int n){
        slab(f,.22f,.416f,teal,.067f,cloth);
        if(!b.detail)return;
        float w=(f.width-.33f)/n;
        for(int k=0;k<n;++k){
            float x=f.x+w*(k+.5f-.5f*n);
            box(x,.415f,f.z+.062f,w-.009f,.13f,f.length-.14f,cream,.052f,cloth);
            box(x,.733f,f.z-.45f,w-.012f,.82f,.14f,jade,.057f,cloth);
            box(x,1.027f,f.z-.372f,w-.045f,.036f,.021f,gold);
        }
        box(f.x,.18f,f.z+.5f*f.length,f.width-.114f,.031f,.017f,gold,0,metal);
        for(float v:{-1.f,1.f}){
            box(f.x+v*(.5f*f.width-.084f),.586f,f.z,.168f,.413f,f.length-.01f,teal,.063f,cloth);
            box(f.x+v*(.5f*f.width-.378f),.69f,f.z-.206f,.39f,.42f,.243f,v>0?oak:teal,.093f,cloth);
        }
    }
    void lowTable(Footprint f){
        slab(f,.536f,.073f,cream,.029f);
        slab(f,.484f,.042f,gold,.016f,metal);
        box(f.x,.248f,f.z,f.width*.58f,.459f,f.length*.54f,walnut,.071f);
        box(f.x,.046f,f.z,f.width*.78f,.07f,f.length*.79f,teal,.028f);
        box(f.x+.23f,.605f,f.z,.424f,.063f,.288f,teal,.021f);
        box(f.x+.23f,.639f,f.z,.393f,.014f,.271f,linen);
        box(f.x+.23f,.649f,f.z,.415f,.008f,.287f,teal);
        box(f.x+.23f,.655f,f.z,.194f,.005f,.029f,gold);
        drum(f.x-.35f,.573f,f.z,.143f,.021f,gold);
        drum(f.x-.35f,.594f,f.z,.08f,.149f,linen,wood);
        drum(f.x-.35f,.743f,f.z,.071f,.003f,walnut,wood);
    }
    void galley(){
        slab(counter,.46f,.919f,walnut);
        slab(island,.46f,.918f,teal);
        if(!b.detail)return;
        slab(counter,.967f,.095f,cream,.028f);
        slab(island,.964f,.095f,cream,.028f);
        slab(island,.9f,.035f,gold,0,metal);
        for(int k=-5;k<=5;++k)
            box(island.x+.38f*k,.46f,-6.704f,.33f,.81f,.012f,jade);
        for(float y:{.131f,.814f})box(island.x,y,-6.689f,4.19f,.037f,.019f,gold,0,metal);
        box(counter.x,1.564f,-9.96f,5.078f,1.095f,.074f,teal);
        box(counter.x,2.48f,-9.69f,5.078f,.898f,.619f,oak);
        box(counter.x,2.f,-9.415f,4.997f,.061f,.046f,glow,0,lamp);
        for(int i=-3;i<=3;++i){
            float x=counter.x+i*.72f;
            box(x,2.48f,-9.353f,.704f,.865f,.061f,cream,.022f);
            box(x,2.16f,-9.302f,.344f,.025f,.047f,gold,0,metal);
            box(x,.47f,-8.895f,.702f,.808f,.061f,oak,.022f);
            box(x,.747f,-8.844f,.331f,.034f,.046f,gold,0,metal);
        }
        if(s>0){
            box(5.96f,1.036f,-9.428f,1.21f,.042f,.68f,gold);
            box(5.96f,1.061f,-9.428f,1.16f,.012f,.62f,ink);
            drum(5.96f,1.016f,-9.82f,.041f,.431f,gold);
            box(5.96f,1.441f,-9.661f,.072f,.061f,.379f,gold,.022f,metal);
            box(3.8f,1.031f,-9.415f,1.277f,.044f,.79f,ink,.017f);
            for(int k=-1;k<=1;++k){
                drum(3.8f+.39f*k,1.053f,-9.415f,.169f,.012f,gold);
                drum(3.8f+.39f*k,1.065f,-9.415f,.153f,.005f,ink);
            }
        }else{
            for(float y:{1.05f,1.535f}){
                box(counter.x,y,-9.703f,4.64f,.05f,.425f,oak);
                for(int k=-5;k<=5;++k){
                    float x=counter.x+k*.39f,h=.216f+.027f*(k%3);
                    drum(x,y+.025f,-9.651f,.093f,h,k%2?jade:ink,wood);
                    drum(x,y+.025f+h,-9.651f,.04f,.092f,gold);
                    drum(x,y+.098f,-9.651f,.094f,.077f,cream,wood);
                }
            }
        }
        for(int k=-2;k<=2;++k){
            float x=island.x+.782f*k;
            drum(x,2.535f,island.z,.019f,.915f,gold);
            b.cone(at(x,2.315f,island.z),at(x,2.564f,island.z),.207f,.076f,teal,metal,14);
            drum(x,2.30f,island.z,.191f,.017f,glow,lamp);
        }
    }
    void lounge(){
        sofaGroup(sofa,4);
        sofaGroup(bench,3);
        slab(chaise,.222f,.429f,teal,.052f);
        if(!b.detail)return;
        for(int i=-1;i<=1;++i){
            float z=chaise.z+.911f*i;
            box(chaise.x-.057f,.414f,z,.938f,.13f,.898f,cream,.053f,cloth);
            box(chaise.x+.445f,.706f,z,.17f,.824f,.903f,jade,.064f,cloth);
        }
        lowTable(table);
        lowTable(tea);
        box(4.42f,.007f,-1.72f,5.18f,.012f,4.85f,teal,0,cloth);
        for(float v:{-1.f,1.f}){
            box(4.42f+v*2.475f,.015f,-1.72f,.041f,.005f,4.721f,gold);
            box(4.42f,.015f,-1.72f+v*2.35f,4.95f,.005f,.034f,gold);
            box(4.42f+v*2.267f,3.39f,-1.37f,.121f,.095f,7.72f,walnut,.029f);
            box(4.42f+v*2.267f,3.337f,-1.37f,.038f,.022f,7.63f,glow,0,lamp);
        }
        // A suspended pair of concentric brass and light hoops above the salon.
        for(int i=0;i<4;++i){
            auto c=Fleet::Builder::circle(i,4);
            drum(table.x+c.x,2.934f,table.z+c.y,.014f,.516f,gold);
        }
        b.ring(at(table.x,2.94f,table.z),V(0,1,0),1.f,.043f,gold,metal);
        b.ring(at(table.x,2.904f,table.z),V(0,1,0),.99f,.024f,glow,lamp);
        b.ring(at(table.x,3.41f,table.z),V(0,1,0),1.46f,.032f,glow,lamp);
    }
};
}
inline void Furnish(Fleet::Builder& b){
    for(float side:{-1.f,1.f}){
        Rooms::Decor d{b,side};
        d.berth();
        d.galley();
        d.lounge();
    }
}
}
