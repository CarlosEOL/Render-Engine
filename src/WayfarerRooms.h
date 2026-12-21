#pragma once
#include "WayfarerLayout.h"
#include "VehicleBuilder.h"
#include "LuxuryMesh.h"
#include "CasinoArt.h"
#include "CargoDeck.h"

namespace Wayfarer {
namespace Rooms {
struct Decor {
    using V=glm::vec3;
    Fleet::Builder& b;
    float s;
    bool night,wayfarer=false;
    static constexpr int wood=15,metal=19,lamp=3,cloth=18,hide=17,stone=16;
    const V teal=night?V(.232f,.026f,.038f):V(.027f,.131f,.155f);
    const V jade=night?V(.495f,.050f,.054f):V(.049f,.283f,.274f);
    const V gold=night?V(.921f,.354f,.165f):V(.84f,.562f,.208f);
    const V cream{.895,.819,.674},linen{.961,.909,.815},ink{.025,.048,.072};
    const V walnut=night?V(.113f,.051f,.042f):V(.279f,.108f,.053f);
    const V oak=night?V(.29f,.119f,.085f):V(.44f,.216f,.111f);
    const V glow{1.22,.79,.415};
    const V shell=night?V(.168f,.171f,.212f):V(.80f,.762f,.665f);
    static constexpr V marine{.043f,.108f,.154f},nickel{.45f,.55f,.59f},
        enamel{.74f,.789f,.781f},safety{.974f,.216f,.042f},ice{.352f,.89f,1.06f};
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
    // A tucked hem with a soft roll at each edge. The centre stays on the
    // sleep plane used by the rig even where the foot runner changes colour.
    void coverlet(){
        constexpr int across=36,along=34;
        const float foot=bed.z+bed.length*.5f;
        V grid[across+1][along+1],normals[across+1][along+1];
        for(int i=0;i<=across;++i)for(int j=0;j<=along;++j){
            const float u=2.f*i/across-1.f,v=float(j)/along;
            const float edge=glm::max(0.f,(std::abs(u)-.83333f)*6.f);
            const float roll=glm::max(0.f,(v-.88235f)*8.5f);
            const float tuck=glm::max(0.f,1.f-v*25.f);
            const float line=std::cos(8.f*glm::pi<float>()*u)*std::cos(16.f*glm::pi<float>()*v);
            const float fold=.007f*std::sin(21*u+4*v)+.004f*std::sin(15*v-19*u);
            const float drop=.218f*(edge*edge+roll*roll*.8f)+.102f*tuck*tuck;
            const float h=quilt+.006f*line+fold-.008f-drop;
            const float span=.976f*glm::min(1.f,std::abs(u)*1.2f)+.081f*std::sin(2.61f*edge);
            const float x=bed.x*s+std::copysign(span,u);
            const float z=foot-1.925f+1.83f*glm::min(1.f,v*34.f/30.f)+.087f*std::sin(2.64f*roll);
            grid[i][j]={x,ExplorerCabin::upperDeck+h,z};
        }
        for(int i=0;i<=across;++i)for(int j=0;j<=along;++j){
            const auto dx=grid[std::min(across,i+1)][j]-grid[std::max(0,i-1)][j];
            const auto dz=grid[i][std::min(along,j+1)]-grid[i][std::max(0,j-1)];
            normals[i][j]=glm::normalize(glm::cross(dz,dx));
        }
        for(int i=0;i<across;++i)for(int j=0;j<along;++j){
            const bool braid=j==22 || j==29;
            const V color=braid?gold:j>22?teal:j<3?linen:cream;
            auto emit=[&](int x,int z){b.vertex(grid[x][z],normals[x][z],color,braid?20:cloth);};
            emit(i,j);emit(i,j+1);emit(i+1,j+1);
            emit(i,j);emit(i+1,j+1);emit(i+1,j);
        }
    }
    void closet(){
        const auto& f=wardrobe;
        const float back=f.z+f.length*.5f,front=f.z-f.length*.5f;
        if(!b.detail){slab(f,1.54f,3.07f,walnut);return;}
        // A recessed open bay and bypass doors share a continuous cornice.
        box(f.x,1.57f,back-.037f,f.width,3.13f,.074f,walnut);
        for(float x:{2.78f,4.015f,6.61f})box(x,1.572f,f.z,.098f,3.124f,.701f,oak,.024f);
        for(float h:{.122f,3.024f}){
            slab(f,h,.149f,walnut,.026f);
            box(f.x,h,front,.99f*f.width,.019f,.009f,gold,0,metal);
        }
        for(int k=0;k<3;++k){
            const float x=4.484f+k*.827f;
            box(x,1.566f,front+.112f,.817f,2.725f,.094f,shell,.036f,hide);
            box(x,1.578f,front+.065f,.705f,2.398f,.042f,k==1?walnut:oak,.015f);
            for(int j=0;j<4;++j)
                box(x-.27f+j*.043f,1.57f,front+.041f,.009f,2.30f,.011f,walnut);
            box(x+.242f,1.294f,front+.042f,.092f,.682f,.028f,ink,.011f,hide);
            box(x+.242f,1.294f,front+.019f,.025f,.574f,.026f,gold,.01f,metal);
        }
        for(int shelf=0;shelf<5;++shelf){
            const float y=.689f+shelf*.54f;
            box(3.397f,y,f.z,1.139f,.061f,.649f,oak,.018f);
            box(3.397f,y-.036f,front+.145f,1.029f,.016f,.031f,glow,0,lamp);
            box(3.397f,y,front+.031f,1.109f,.014f,.014f,gold,0,metal);
            if(shelf==4)continue;
            if(shelf==0 || shelf==3){
                for(float x:{3.137f,3.66f}){
                    box(x,y+.181f,front+.371f,.481f,.300f,.52f,teal,.039f,hide);
                    box(x,y+.236f,front+.106f,.181f,.045f,.021f,gold,.007f,metal);
                }
                continue;
            }
            for(int i=0;i<9;++i){
                const V binding[]={jade,cream,walnut,ink,teal};
                const float x=2.927f+.082f*i,h=.28f+.026f*((i*5+shelf)%7);
                box(x,y+.031f+.5f*h,front+.352f,.078f,h,.283f,binding[(i+shelf)%5],0,hide);
                for(float dy:{.11f,.15f})box(x,y+dy,front+.209f,.073f,.01f,.006f,gold,0,metal);
            }
            // A captive polished sphere rests in a rimmed display cup.
            drum(3.784f,y+.031f,f.z,.136f,.065f,gold);
            b.oval(at(3.784f,y+.212f,f.z),V(.121f),shelf==2?jade:cream,stone);
        }
        box(3.397f,.432f,front+.102f,1.124f,.455f,.106f,shell,.025f,hide);
        box(3.397f,.512f,front+.029f,.394f,.03f,.044f,gold,.01f,metal);
        box(f.x,3.142f,f.z,f.width,.066f,.71f,cream,.023f,stone);
        box(f.x,3.184f,f.z,3.66f,.025f,.148f,glow,0,lamp);
    }
    void berth(bool grand){
        slab(Divider(grand),1.725f,3.45f,walnut);
        slab(screen,1.725f,3.45f,ink);
        slab(jamb,1.725f,3.45f,ink);
        closet();
        if(!b.detail){
            slab(bed,.38f,.75f,linen);
            slab(head,1.03f,2.06f,teal);
            slab(desk,.399f,.798f,oak);
            return;
        }
        // Recessed entry, illuminated jambs, brass inlay along the corridor.
        box(1.75f,3.f,-12.8f,.30f,.90f,1.66f,ink);
        box(1.75f,2.55f,-12.8f,.334f,.061f,1.71f,gold,.016f,metal);
        box(1.75f,2.509f,-12.8f,.204f,.024f,1.46f,glow,0,lamp);
        for(float z:{-13.66f,-11.94f}){
            box(1.75f,1.28f,z,.318f,2.56f,.06f,gold,0,metal);
            box(1.585f,1.28f,z,.01f,2.56f,.022f,glow,0,lamp);
        }
        for(const auto& f:{screen,jamb}){
            const int bays=f.length>2?5:2;
            const float pitch=f.length/bays;
            for(float face:{-1.f,1.f}){
                float x=f.x+.168f*face;
                for(int i=0;i<bays;++i){
                    const float z=f.z+(i+.5f-bays*.5f)*pitch;
                    box(x,1.64f,z,.045f,2.739f,pitch-.025f,shell,.018f,hide);
                    box(x,.536f,z,.048f,.019f,pitch-.062f,gold,0,metal);
                    box(x,3.157f,z,.053f,.223f,pitch-.025f,walnut,.018f);
                }
                box(x,.14f,f.z,.046f,.046f,f.length,gold,0,metal);
                box(x,.225f,f.z,.049f,.018f,f.length,glow,0,lamp);
                box(x,3.307f,f.z,.052f,.036f,f.length,glow,0,lamp);
            }
        }
        // Inlaid carpet, floating plinth, tucked quilt and piped bolsters.
        box(bed.x,.012f,-15.20f,3.92f,.016f,4.57f,teal,0,cloth);
        for(float v:{-1.f,1.f})box(bed.x+v*1.83f,.022f,-15.20f,.033f,.005f,4.43f,gold);
        box(bed.x,.098f,bed.z,1.86f,.156f,2.32f,ink,.045f);
        box(bed.x,.169f,bed.z,1.884f,.026f,2.349f,glow,.01f,lamp);
        box(bed.x,.254f,bed.z,2.12f,.15f,2.637f,walnut,.044f);
        box(bed.x,.329f,bed.z,2.102f,.031f,2.614f,gold,.012f,metal);
        LuxuryMesh::Yacht tailor{b,night};
        tailor.upholstery(at(bed.x,.507f,-16.308f),{1.027f,.176f,1.272f},linen,teal,cloth,0,.235f);
        coverlet();
        box(head.x,1.44f,-17.83f,4.01f,2.85f,.226f,walnut,.047f);
        for(int k=-4;k<=4;++k)
            tailor.upholstery(at(bed.x+.255f*k,1.16f,-17.65f),{.124f,.621f,.078f},teal,teal,hide,0,.41f);
        for(float v:{-1.f,1.f}){
            const float lane=bed.x+v*pillowSide;
            tailor.upholstery(at(lane,.756f,pillowZ),{.452f,.106f,.243f},linen,gold,cloth,v*.024f,.54f);
            tailor.upholstery(at(lane,.961f,-17.498f),{.441f,.302f,.084f},jade,gold,hide,0,.45f);
            b.tube(at(lane,.963f,-17.418f),at(lane,.963f,-17.402f),.022f,gold,metal,12);
            float x=bed.x+v*1.592f;
            box(x,.417f,head.z,.779f,.38f,.891f,oak,.046f);
            box(x,.64f,head.z,.794f,.07f,.911f,cream,.028f,stone);
            box(x,.49f,-17.033f,.316f,.035f,.036f,gold,0,metal);
            drum(x,1.34f,-17.32f,.026f,2.102f,gold);
            b.cone(at(x,1.055f,-17.32f),at(x,1.355f,-17.32f),.164f,.085f,shell,stone,18);
            drum(x,1.342f,-17.32f,.091f,.027f,gold);
            drum(x,1.044f,-17.32f,.163f,.014f,gold);
            drum(x,1.031f,-17.32f,.139f,.015f,glow,lamp);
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
        if(wayfarer){
            // Acoustic pads wrap the aft pressure wall within its reserved
            // clearance. The nightstands return to the deck on narrow feet.
            for(float end:{-1.f,1.f}){
                const float x=head.x+1.592f*end;
                box(x,.113f,head.z,.539f,.22f,.63f,marine,.044f,metal);
                box(x,.215f,head.z,.56f,.024f,.65f,glow,0,lamp);
                const float centre=end<0?2.405f:7.677f;
                const float w=end<0?.859f:1.551f;
                box(centre,1.699f,-17.781f,w,2.946f,.201f,marine,.067f,metal);
                for(int k=0;k<4;++k){
                    box(centre,.694f+k*.674f,-17.669f,w-.065f,.654f,.12f,enamel,.043f,hide);
                    box(centre,.476f+k*.674f,-17.603f,w-.211f,.016f,.015f,nickel,0,metal);
                }
            }
            box(head.x,3.068f,-17.639f,4.016f,.437f,.446f,marine,.09f,metal);
            for(int k=-2;k<=2;++k)
                box(head.x,3.064f+k*.052f,-17.41f,3.653f,.023f,.018f,nickel,0,metal);
            Fleet::Casino::Lettering(b,s>0?"CABIN B":"CABIN A",at(1.595f,2.781f,-12.8f),{0,0,s},{0,1,0},.124f,ice,lamp);
        }
    }
    // Roll the backed seat shell around both ends of the bench. The top
    // rail falls away at the armrests, leaving the aisle-facing corners low.
    void seatShell(Footprint f){
        const float half=.5f*f.width,back=f.z-.5f*f.length;
        constexpr float r=.127f;
        const V up(0,1,0);
        auto end=[&](int i){
            const float a=glm::half_pi<float>()*(i<0?i:i>16?i-16:0)/6.f;
            const float t=glm::clamp((i-8)*.125f,-1.f,1.f);
            const V radial(std::sin(a),0,-std::cos(a));
            const V p(f.x*s+t*(half-r),8.20f,back+r);
            const float top=1.018f-.288f*t*t*t*t;
            struct End {V p,radial;float top;};
            return End{p,radial,top};
        };
        for(int i=-6;i<22;++i){
            const auto a=end(i),c=end(i+1);
            auto strip=[&](float low,float inset,float high,float depth,V color,int mat){
                auto edge=[&](const auto& e,float y,float d){
                    return e.p+e.radial*(r-d)+up*(y<0?e.top+y:y);
                };
                // The rounded returns share normals, including the rolled lip.
                const V rise=edge(a,high,depth)-edge(a,low,inset);
                auto normal=[&](const auto& e){
                    return glm::normalize(e.radial*rise.y+up*(depth-inset));
                };
                const V l=edge(a,low,inset),h=edge(a,high,depth);
                const V u=edge(c,high,depth),v=edge(c,low,inset);
                const V m=normal(a),n=normal(c);
                b.vertex(l,m,color,mat);b.vertex(h,m,color,mat);b.vertex(u,n,color,mat);
                b.vertex(l,m,color,mat);b.vertex(u,n,color,mat);b.vertex(v,n,color,mat);
            };
            strip(.291f,.028f,.349f,.005f,nickel,metal);
            strip(.349f,.005f,.493f,.005f,ink,hide);
            strip(.493f,.005f,.511f,.003f,i<0||i>=16?ice:safety,i<0||i>=16?lamp:metal);
            strip(.511f,.003f,-.053f,.003f,marine,metal);
            strip(-.053f,.003f,-.017f,.013f,enamel,stone);
            strip(-.017f,.013f,-.007f,.041f,nickel,metal);
            strip(-.007f,.041f,.292f,.059f,ink,hide);
        }
        // Recessed grab slots and a seat identifier face the lift approach.
        for(float side:{-1.f,1.f}){
            const float x=f.x+side*half*.58f;
            box(x,.697f,back+.001f,.532f,.149f,.019f,nickel,.007f,metal);
            box(x,.697f,back-.009f,.496f,.116f,.008f,ink,.003f,hide);
            b.tube(at(x-.237f,.712f,back-.012f),at(x+.237f,.712f,back-.012f),.021f,enamel,metal,10);
        }
        Fleet::Casino::Lettering(b,f.z>0?(s>0?"01 B":"01 A"):(s>0?"02 B":"02 A"),
            at(f.x,.705f,back-.002f),{-1,0,0},up,.124f,enamel,stone);
    }
    void sofaGroup(Footprint f,int n){
        if(!b.detail){
            slab(f,.235f,.47f,teal);
            box(f.x,.721f,f.z-.416f,f.width,.79f,.19f,jade);
            return;
        }
        LuxuryMesh::Yacht tailor{b,night};
        const float w=(f.width-.374f)/n;
        box(f.x,.09f,f.z,f.width-.235f,.164f,f.length-.196f,ink,.041f);
        box(f.x,.145f,f.z,f.width-.175f,.024f,f.length-.13f,glow,.009f,lamp);
        slab(f,.22f,.148f,walnut,.048f);
        box(f.x,.297f,f.z,f.width-.014f,.018f,f.length-.019f,gold,0,metal);
        if(wayfarer)seatShell(f);
        const V seat=night?jade:cream;
        const V seam=night?V(.68f,.171f,.102f):oak;
        // The seat sits 12 cm below the seated pelvis. Keep the centre
        // clear for a life-support pack and the cushions at the armrests.
        for(int k=0;k<n;++k){
            float x=f.x+w*(k+.5f-.5f*n);
            tailor.upholstery(at(x,.388f,f.z+.084f),{w*.494f,.094f,.5f*f.length-.094f},seat,seam,hide,0,.34f);
            const float back=f.z-.5f*f.length+.112f;
            const float inset=wayfarer?.028f:0.f;
            tailor.upholstery(at(x,.773f,back+inset),{w*.496f,.468f,.106f-inset},jade,seam,hide,0,.315f);
            tailor.upholstery(at(x,.594f,back+.075f),{w*.473f,.117f,.081f},teal,jade,hide,0,.45f);
            for(float t:{-.33f,.33f})
                b.tube(at(x+t*w,.846f,back+.091f),at(x+t*w,.846f,back+.11f),.013f,seam,20,8);
        }
        for(float v:{-1.f,1.f}){
            const float end=f.x+v*(f.width*.5f-.094f);
            const float recess=wayfarer?.043f:0.f;
            box(end,.514f,f.z+recess,.183f,.428f,f.length-.014f-2*recess,shell,.065f,hide);
            box(end,.728f,f.z,.152f,.025f,f.length-.103f,gold,.01f,metal);
            tailor.upholstery(at(end,.773f,f.z),{.075f,.054f,f.length*.438f},teal,teal,hide,0,.45f);
            tailor.upholstery(at(end-.37f*v,.692f,f.z-.107f),{.245f,.264f,.134f},
                v>0?cream:teal,gold,20,.24f*s*v,.62f);
        }
    }
    void lowTable(Footprint f){
        slab(f,.536f,.073f,cream,.029f,stone);
        slab(f,.484f,.042f,gold,.016f,metal);
        box(f.x,.248f,f.z,f.width*.58f,.459f,f.length*.54f,walnut,.071f);
        box(f.x,.046f,f.z,f.width*.78f,.07f,f.length*.79f,teal,.028f);
        box(f.x+.23f,.605f,f.z,.424f,.063f,.288f,teal,.021f);
        box(f.x+.23f,.639f,f.z,.393f,.014f,.271f,linen);
        box(f.x+.23f,.649f,f.z,.415f,.008f,.287f,teal);
        box(f.x+.23f,.655f,f.z,.194f,.005f,.029f,gold);
        const float x=f.x-.35f;
        drum(x,.573f,f.z,.143f,.012f,gold);
        drum(x,.585f,f.z,.128f,.009f,cream,stone);
        b.cone(at(x,.594f,f.z),at(x,.705f,f.z),.051f,.079f,linen,stone,20);
        b.ring(at(x,.706f,f.z),V(0,1,0),.076f,.004f,gold,metal);
        drum(x,.705f,f.z,.072f,.002f,walnut,wood);
        b.ring(at(x-.077f,.648f,f.z),V(0,0,1),.039f,.008f,linen,stone);
    }
    // A relief model on the port bulkhead gives crews a fixed reference
    // for a loading brief. Scale the deck, hinge and deployed ramp together.
    void loadingPlan(){
        constexpr float scale=1.f/36.f,w=CargoDeck::halfWidth*scale;
        constexpr float length=(CargoDeck::front-CargoDeck::rear)*scale;
        constexpr float ramp=CargoDeck::rampLength*scale,hinge=1.16f+ramp;
        const V right(1,0,0),up(0,1,0);
        const auto label=[&](const char* text,float x,float h,float size,V tint){
            Fleet::Casino::Lettering(b,text,at(x,h,-9.704f),right,up,size,tint,stone);
        };
        const float x=counter.x;
        box(x,2.056f,-9.87f,counter.width,2.082f,.23f,marine,.058f,metal);
        box(x,2.044f,-9.748f,1.88f,2.014f,.061f,nickel,.024f,metal);
        box(x,2.044f,-9.716f,1.816f,1.958f,.019f,ink,.009f,hide);
        label("VEHICLE DECK",x+.146f,2.938f,.109f,linen);
        label("1:36",x-.649f,2.939f,.089f,safety);
        box(x,hinge+.5f*length,-9.69f,2*w,length,.036f,teal,.012f,metal);
        box(x,hinge-.5f*ramp,-9.692f,CargoDeck::rampWidth*scale,ramp,.038f,oak,.009f,metal);
        box(x,hinge,-9.663f,2*w,.021f,.024f,safety,0,metal);
        Fleet::Casino::Lettering(b,"RAMP 12 M",at(x,hinge-.5f*ramp,-9.67f),right,up,.088f,linen,stone);
        // Keep the four marked parking envelopes on either side of the
        // centreline, leaving the approach to the crew passage visible.
        for(float side:{-1.f,1.f}){
            box(x+side*w,hinge+.5f*length,-9.669f,.016f,length,.013f,nickel,0,metal);
            box(x+side*(w+.125f),hinge+.5f*length,-9.703f,.011f,length,.009f,nickel,0,metal);
            for(int j=0;j<=12;++j){
                const float y=hinge+length*j/12.f;
                box(x+side*(w+.126f),y,-9.697f,j%3?.056f:.119f,.011f,.006f,cream,0,stone);
            }
            for(float end:{-1.f,1.f}){
                const float centre=x+side*w*.5f,h=hinge+length*(.5f+.23f*end)-.76f*scale;
                box(centre,h,-9.666f,16.64f*scale,19.68f*scale,.019f,enamel,.007f,metal);
                box(centre,h,-9.654f,16.64f*scale-.038f,19.68f*scale-.038f,.009f,marine,0,hide);
                for(float t:{-1.f,1.f})
                    box(centre,h+t*.162f,-9.646f,.023f,.109f,.012f,safety,0,metal);
            }
        }
        // Wall-mounted restraint reels with webbing, a spindle lock and
        // a captive ring. Faces sit behind the edge of the work surface.
        for(float side:{-1.f,1.f}){
            const float lane=x+side*1.73f;
            box(lane,2.047f,-9.726f,1.388f,1.879f,.117f,ink,.049f,hide);
            Fleet::Casino::Lettering(b,"TIE DOWN",at(lane,2.87f,-9.662f),right,up,.087f,linen,stone);
            for(float dx:{-.303f,.303f}){
                const float pin=lane+dx;
                auto axle=[&](float z,float end,float radius,V tint,int finish){
                    b.tube(at(pin,2.378f,z),at(pin,2.378f,end),radius,tint,finish,24);
                };
                axle(-9.696f,-9.577f,.271f,nickel,metal);
                axle(-9.577f,-9.312f,.227f,side>0?safety:jade,cloth);
                axle(-9.312f,-9.273f,.266f,nickel,metal);
                axle(-9.273f,-9.257f,.222f,marine,metal);
                axle(-9.257f,-9.22f,.092f,gold,metal);
                axle(-9.22f,-9.21f,.047f,ink,hide);
                for(int k=0;k<6;++k){
                    const V d=.161f*Fleet::Builder::circle(k,6);
                    const V p=at(pin,2.378f,-9.25f)+d;
                    b.tube(p,p-V(0,0,.009f),.039f,ink,hide,10);
                }
                const float strap=pin+std::copysign(.211f,-dx);
                box(strap,1.994f,-9.44f,.024f,.777f,.226f,side>0?safety:jade,0,cloth);
                box(strap,1.671f,-9.439f,.104f,.151f,.275f,nickel,.023f,metal);
                b.ring(at(strap,1.483f,-9.422f),right,.128f,.022f,nickel,metal);
            }
            box(lane,1.27f,-9.54f,1.287f,.152f,.29f,teal,.026f,hide);
            box(lane,1.291f,-9.381f,1.163f,.028f,.037f,nickel,0,metal);
        }
        box(x,3.099f,-9.684f,5.078f,.088f,.597f,enamel,.035f,metal);
        box(x,3.042f,-9.426f,4.94f,.025f,.057f,glow,0,lamp);
    }
    void galley(){
        slab(counter,.46f,.919f,walnut);
        slab(island,.46f,.918f,teal);
        const bool loadmaster=wayfarer && s<0;
        if(loadmaster && !b.detail)box(counter.x,2.05f,-9.75f,counter.width,2.1f,.47f,marine);
        if(!b.detail)return;
        slab(counter,.967f,.095f,cream,.028f,stone);
        slab(island,.964f,.095f,cream,.028f,stone);
        slab(island,.9f,.035f,gold,0,metal);
        for(int k=-5;k<=5;++k)
            box(island.x+.38f*k,.46f,-6.704f,.33f,.81f,.012f,jade);
        for(float y:{.131f,.814f})box(island.x,y,-6.689f,4.19f,.037f,.019f,gold,0,metal);
        if(loadmaster)loadingPlan();
        else{
            box(counter.x,1.564f,-9.96f,5.078f,1.095f,.074f,teal);
            box(counter.x,2.48f,-9.69f,5.078f,.898f,.619f,oak);
            box(counter.x,2.f,-9.415f,4.997f,.061f,.046f,glow,0,lamp);
        }
        for(int i=-3;i<=3;++i){
            float x=counter.x+i*.72f;
            if(!loadmaster){
                box(x,2.48f,-9.353f,.704f,.865f,.061f,cream,.022f);
                box(x,2.16f,-9.302f,.344f,.025f,.047f,gold,0,metal);
            }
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
        }else if(!loadmaster){
            for(float y:{1.05f,1.505f}){
                box(counter.x,y,-9.703f,4.64f,.05f,.425f,oak,.019f);
                box(counter.x,y,-9.491f,4.64f,.019f,.018f,gold,0,metal);
                box(counter.x,y-.029f,-9.538f,4.49f,.014f,.023f,glow,0,lamp);
                for(int k=-7;k<=7;++k){
                    const int style=(k+7)%5;
                    const float x=counter.x+k*.29f,h=.131f+.024f*style,r=.079f-.006f*style;
                    const V bottle[]={jade,ink,V(.304f,.085f,.044f),V(.033f,.181f,.108f),teal};
                    const V tint=bottle[style];
                    drum(x,y+.025f,-9.651f,r,h,tint,20);
                    b.cone(at(x,y+.025f+h,-9.651f),at(x,y+.067f+h,-9.651f),r,.024f,tint,20,12);
                    drum(x,y+.067f+h,-9.651f,.024f,.061f,tint,20);
                    drum(x,y+.128f+h,-9.651f,.026f,.022f,gold);
                    drum(x,y+.069f,-9.651f,r+.0015f,.067f,k%2?cream:ink,hide);
                    drum(x,y+.078f,-9.651f,r+.003f,.007f,gold);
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
    // Stiffeners run from the window posts into the roof. Return air is
    // drawn through the central louvres in each annular downlight.
    void carrierCeiling(){
        const V up(0,1,0);
        for(float z:{-6.6f,-2.8f,1.f}){
            box(3.84f,3.375f,z,4.84f,.147f,.247f,marine,.042f,metal);
            box(3.84f,3.294f,z,4.72f,.018f,.069f,glow,0,lamp);
            auto turn=[&](int i){
                const float a=glm::half_pi<float>()*i/16;
                return at(6.22f+2.687f*std::sin(a),2.194f+1.181f*std::cos(a),z);
            };
            for(int i=0;i<16;++i){
                const V a=turn(i),c=turn(i+1);
                b.beam(a,c,.119f,.071f,marine,metal);
                const auto n=glm::normalize(glm::cross(V(0,0,-s),c-a));
                b.beam(a+n*.074f,c+n*.074f,.033f,.012f,i<12?glow:nickel,i<12?lamp:metal);
            }
        }
        const V p=at(table.x,2.92f,table.z);
        b.cone(p,p+up*.53f,.844f,.958f,marine,metal,48);
        b.cone(p-up*.037f,p,.778f,.805f,nickel,metal,48);
        b.tube(p-up*.048f,p-up*.037f,.72f,glow,lamp,48);
        b.tube(p-up*.069f,p-up*.048f,.562f,ink,hide,48);
        for(int i=-6;i<=6;++i){
            const float z=i*.078f;
            b.box(p+V(0,-.078f,z),{std::sqrt(.277f-z*z),.022f,.018f},nickel,metal,.006f);
        }
    }
    void lounge(){
        sofaGroup(sofa,4);
        sofaGroup(bench,3);
        slab(chaise,.158f,.294f,walnut,.052f);
        if(!b.detail)return;
        LuxuryMesh::Yacht tailor{b,night};
        for(int i=-1;i<=1;++i){
            float z=chaise.z+.911f*i;
            tailor.upholstery(at(chaise.x-.095f,.388f,z),{.428f,.094f,.449f},night?jade:cream,oak,hide,0,.34f);
            tailor.upholstery(at(chaise.x+.423f,.773f,z),{.10f,.468f,.449f},jade,teal,hide,.025f*s,.32f);
        }
        lowTable(table);
        lowTable(tea);
        box(4.42f,.010f,-1.72f,5.18f,.009f,4.85f,teal,0,cloth);
        for(float v:{-1.f,1.f}){
            box(4.42f+v*2.475f,.016f,-1.72f,.041f,.005f,4.68f,gold);
            box(4.42f,.016f,-1.72f+v*2.35f,4.99f,.005f,.034f,gold);
            if(wayfarer)continue;
            box(4.42f+v*2.267f,3.39f,-1.37f,.121f,.095f,7.72f,walnut,.029f);
            box(4.42f+v*2.267f,3.337f,-1.37f,.038f,.022f,7.63f,glow,0,lamp);
        }
        if(wayfarer){carrierCeiling();return;}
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
inline void Furnish(Fleet::Builder& b,bool night,bool grand,bool wayfarer){
    for(float side:{-1.f,1.f}){
        Rooms::Decor d{b,side,night,wayfarer};
        d.berth(grand);
        d.galley();
        d.lounge();
    }
}
}
