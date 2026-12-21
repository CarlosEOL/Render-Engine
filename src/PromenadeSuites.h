#pragma once
#include "WayfarerRooms.h"

namespace Wayfarer::Suites {
struct Interior {
    using V=glm::vec3;
    using D=Rooms::Decor;
    Fleet::Builder& b;
    const Room& r;
    D d;
    const float end=r.length(),x=r.mattress().x;
    const bool captain=r.grade==Grade::Captain,vip=r.grade==Grade::VIP;
    const V leather=captain?V(.034f,.084f,.142f):vip?V(.394f,.121f,.102f):d.teal;
    const V weave=captain?V(.14f,.24f,.31f):vip?V(.714f,.358f,.228f):d.jade;
    static constexpr V up{0,1,0},front{0,0,1};
    static constexpr float top=3.14f;
    V at(float u,float h,float z)const{return d.at(u,h,r.aft+z);}
    void box(float u,float h,float z,float w,float height,float depth,V color,int mat,float cut=0){
        d.box(u,h,r.aft+z,w,height,depth,color,cut,mat);
    }
    void slab(Footprint f,float h,float height,V color,int mat,float cut=0){
        box(f.x,h,f.z,f.width,height,f.length,color,mat,cut);
    }
    void envelope(){
        for(auto wall:{r.endWall(.08f),r.endWall(end-.08f),r.jamb(0),r.jamb(1)})
            slab(wall,top*.5f,top,d.shell,D::hide);
        const float z=r.entry();
        box(inner+.095f,2.819f,z,.19f,.642f,doorWidth,d.walnut,D::wood);
        box(.5f*(inner+outer),top-.032f,end*.5f,outer-inner,.064f,end,d.shell,D::stone);
        // The promenade's real optical glazing continues behind this reveal.
        // Don't lay a second transparent sheet over the observation window.
        for(float h:{.258f,2.822f})
            box(outer-.07f,h,end*.5f,.14f,.516f,end-.32f,d.walnut,D::wood);
        for(float h:{.519f,2.562f})
            box(outer-.071f,h,end*.5f,.14f,.024f,end-.32f,d.gold,D::metal);
        const auto locker=r.locker();
        slab(locker,1.524f,3.048f,d.walnut,D::wood,.04f);
        if(!b.detail)return;
        // A full-height wardrobe screens the pillows even with both leaves
        // parked in the wall. The opening stays flush with the through route.
        const float jamb=.5f*doorWidth;
        for(float side:{-1.f,1.f}){
            const float p=z+side*jamb;
            box(inner+.088f,1.165f,p,.216f,2.33f,.057f,d.gold,D::metal,.014f);
            box(inner+.059f,1.166f,p-side*.033f,.052f,2.332f,.012f,d.glow,D::lamp);
            auto arch=[&](int i){
                const float a=glm::half_pi<float>()*i/10;
                return at(inner+.081f,2.33f+.173f*std::sin(a),p-side*.176f*(1-std::cos(a)));
            };
            for(int i=0;i<10;++i)b.beam(arch(i),arch(i+1),.099f,.022f,d.gold,D::metal);
            box(inner+.013f,1.427f,p+side*.21f,.042f,2.71f,.307f,leather,D::hide,.017f);
            box(inner-.012f,1.383f,p+side*.21f,.02f,1.56f,.025f,d.gold,D::metal);
        }
        box(inner+.08f,2.50f,z,.202f,.047f,doorWidth-.343f,d.gold,D::metal);
        box(inner+.077f,2.47f,z,.063f,.018f,doorWidth-.37f,d.glow,D::lamp);
        Fleet::Casino::Lettering(b,r.name,at(inner-.005f,2.77f,z),{0,0,r.side},up,.155f,d.glow,D::lamp);
        // Recesses and brass rails break up the long corridor side.
        const auto wall=r.jamb(0);
        const int bays=r.large()?5:3;
        const float pitch=(wall.length-.48f)/bays;
        for(int i=0;i<bays;++i){
            const float w=.246f+(i+.5f)*pitch;
            box(inner+.008f,1.54f,w,.054f,2.541f,pitch-.016f,leather,D::hide,.022f);
            box(inner-.016f,1.54f,w,.017f,2.399f,pitch-.106f,d.shell,D::hide,.007f);
            box(inner-.027f,.625f,w,.01f,.031f,pitch-.128f,d.gold,D::metal);
        }
        for(float h:{.177f,2.88f})
            box(inner-.007f,h,wall.z,.019f,.021f,wall.length-.086f,d.glow,D::lamp);
        const float panel=locker.length/bays;
        for(int i=0;i<bays;++i){
            const float w=locker.z+panel*(i+.5f-.5f*bays);
            box(4.797f,1.504f,w,.049f,2.713f,panel-.021f,d.oak,D::wood,.021f);
            box(4.821f,1.511f,w,.02f,2.597f,panel-.104f,d.shell,D::hide);
            box(4.843f,1.194f,w+.31f*panel,.03f,.418f,.028f,d.gold,D::metal);
        }
        // Set a reading recess into the end cheek facing the vestibule.
        const float face=locker.z+.5f*locker.length;
        box(locker.x,1.54f,face,1.228f,2.572f,.032f,leather,D::hide,.015f);
        for(int j=0;j<3;++j){
            const float h=.852f+.567f*j;
            box(locker.x,h,face+.085f,1.147f,.054f,.184f,d.oak,D::wood,.019f);
            box(locker.x,h-.037f,face+.141f,1.025f,.018f,.022f,d.glow,D::lamp);
            for(int k=0;k<6;++k){
                const float height=.238f+.038f*((j*5+k*3)%6);
                const float u=locker.x+(.456f-.092f*k)*(j==1?-1:1);
                box(u,h+.027f+.5f*height,face+.092f,.085f,height,.147f,
                    k%3==0?d.cream:k%3==1?weave:d.walnut,D::hide);
                box(u,h+.105f,face+.167f,.071f,.014f,.009f,d.gold,D::metal);
            }
        }
        for(float u:{5.13f,9.92f}){
            box(u,3.036f,.5f*end,.184f,.089f,end-.321f,d.walnut,D::wood,.023f);
            box(u,2.981f,.5f*end,.072f,.022f,end-.401f,d.glow,D::lamp);
        }
        for(float h:{.35f,2.711f})
            box(outer-.148f,h,end*.5f,.022f,.021f,end-.52f,d.glow,D::lamp);
    }
    void headboard(){
        const auto head=r.head();
        box(x,1.519f,.233f,head.width,2.718f,.152f,d.walnut,D::wood,.047f);
        box(x,2.819f,.349f,head.width-.134f,.028f,.092f,d.glow,D::lamp);
        for(int k=-4;k<=4;++k){
            const float h=1.129f-.017f*k*k;
            box(x+.254f*k,.668f+h*.5f,.396f,.247f,h,.175f,leather,D::hide,.069f);
        }
        for(float side:{-1.f,1.f}){
            const float u=x+1.58f*side;
            box(u,.333f,.791f,.823f,.642f,.94f,leather,D::hide,.052f);
            box(u,.684f,.791f,.839f,.069f,.963f,d.cream,D::stone,.026f);
            box(u,.493f,1.265f,.381f,.027f,.03f,d.gold,D::metal);
            for(int i=-2;i<=2;++i)box(u+i*.143f,1.706f,.34f,.056f,1.88f,.073f,d.oak,D::wood);
            b.tube(at(u,1.526f,.785f),at(u,3.085f,.785f),.016f,d.gold,D::metal,8);
            b.cone(at(u,1.219f,.785f),at(u,1.54f,.785f),.174f,.087f,weave,D::hide,18);
            b.tube(at(u,1.197f,.785f),at(u,1.22f,.785f),.155f,d.glow,D::lamp,18);
        }
        const V centre=at(x,2.261f,.365f);
        box(x,2.261f,.317f,2.391f,.84f,.07f,d.gold,D::metal,.028f);
        box(x,2.261f,.345f,2.332f,.79f,.035f,leather,D::hide);
        if(captain){
            // An engraved compass rose with four long cardinal points.
            for(int k=0;k<16;++k){
                const V a=Fleet::Builder::circle(k,16),tangent=glm::cross(front,a);
                const V tip=centre+a*(k%4==0?.365f:k%2==0?.251f:.171f);
                b.tri(centre,tip,centre+tangent*.037f,d.gold,D::metal);
                b.tri(centre,centre-tangent*.037f,tip,d.cream,D::stone);
            }
            b.ring(centre,front,.299f,.009f,d.gold,D::metal);
            for(float side:{-1.f,1.f})box(x+side*.693f,2.261f,.366f,.521f,.018f,.006f,d.gold,D::metal);
        }else{
            // A fan of sun rays in the VIP suite, tides in the guest rooms.
            for(int k=-10;k<=10;++k){
                const float t=k*.1f;
                const float h=vip?.67f-.52f*t*t:.316f+.192f*std::cos(5*t+r.side);
                box(x+t*1.049f,1.912f+.5f*h,.367f,.081f,h,.011f,k%2?weave:d.gold,D::metal);
            }
        }
    }
    void berth(){
        const auto bed=r.mattress();
        if(!b.detail){
            slab(bed,.383f,.765f,d.linen,D::cloth);
            box(x,1.326f,.319f,r.head().width,2.636f,.318f,leather,D::hide);
            return;
        }
        headboard();
        box(x,.017f,2.871f,4.414f,.018f,r.large()?5.012f:4.39f,leather,D::cloth);
        for(float side:{-1.f,1.f})
            box(x+side*2.084f,.028f,2.871f,.026f,.006f,r.large()?4.89f:4.27f,d.gold,D::metal);
        box(x,.127f,bed.z,1.84f,.221f,2.411f,d.walnut,D::wood,.082f);
        box(x,.227f,bed.z,1.938f,.024f,2.465f,d.glow,D::lamp);
        slab(bed,.29f,.10f,d.oak,D::wood,.041f);
        LuxuryMesh::Yacht tailor{b,d.night};
        const auto cushion=[&](float u,float y,float z,V radius,V tint,V edge){
            tailor.upholstery(at(u,y,z),radius,tint,edge,D::cloth,0,.313f);
        };
        // Keep the same sleep plane and bolster spacing as the aft rooms.
        cushion(x,.511f,bed.z,{1.044f,.173f,1.338f},d.linen,leather);
        cushion(x,Rooms::quilt-.062f,bed.z+.394f,{1.057f,.062f,.954f},d.cream,d.linen);
        cushion(x,.734f,bed.z+.972f,{1.061f,.041f,.293f},weave,d.gold);
        for(float side:{-1.f,1.f}){
            const float lane=x+Rooms::pillowSide*side;
            cushion(lane,.757f,bed.z+Rooms::pillowZ-Rooms::bed.z,{.456f,.109f,.245f},d.linen,d.gold);
            cushion(lane,.951f,.658f,{.437f,.263f,.117f},weave,d.cream);
        }
    }
    void bathroom(){
        const V porcelain(.895f,.924f,.947f);
        for(auto f:{screenA,screenB,cisternWall,privacyWall,showerWall})
            slab(f,1.455f,2.91f,f.x<9.f?d.walnut:d.shell,D::stone,.021f);
        for(auto f:{screenA,screenB}){
            box(f.x-.058f,1.436f,f.z,.018f,2.733f,f.length-.073f,leather,D::hide,.009f);
            for(float s:{-1.f,1.f})
                box(f.x-.067f,1.439f,f.z+s*(f.length*.5f-.053f),.024f,2.76f,.022f,d.gold,D::metal);
        }
        box(8.84f,2.671f,5.23f,.111f,.478f,1.546f,d.walnut,D::wood);
        box(8.842f,2.427f,5.23f,.047f,.016f,1.46f,d.glow,D::lamp);
        box(9.78f,.012f,6.03f,1.764f,.023f,5.22f,d.ink,D::stone);
        const V bowl=at(toilet.x,0,toilet.z+.123f);
        box(toilet.x,.49f,3.579f,.669f,.937f,.312f,porcelain,D::stone,.085f);
        b.cone(bowl+.023f*up,bowl+.315f*up,.178f,.289f,porcelain,D::stone,20);
        b.oval(bowl+.301f*up,{.357f,.155f,.396f},porcelain,D::stone);
        b.oval(bowl+.431f*up,{.264f,.046f,.278f},d.ink,Fleet::Polished);
        b.ring(bowl+.439f*up,up,.301f,.051f,porcelain,D::stone);
        const V shower=at(showerWall.x,2.434f,7.54f);
        b.tube(shower,shower+.618f*up,.042f,d.gold,D::metal,16);
        b.tube(shower,shower+.066f*up,.327f,d.gold,D::metal,28);
        b.tube(shower-.009f*up,shower,.298f,d.ink,D::metal,28);
        if(!b.detail)return;
        Fleet::Casino::Lettering(b,"BATH",at(8.781f,2.675f,5.23f),{0,0,1},up,.115f,d.linen,D::lamp);
        // Stone tiles and a flush grated waste keep the walk-in stall dry.
        for(int i=0;i<3;++i)for(int j=0;j<9;++j)
            box(9.199f+.58f*i,.025f,3.714f+.579f*j,.575f,.005f,.574f,D::nickel,D::stone);
        box(9.79f,.03f,8.323f,1.179f,.006f,.135f,d.ink,D::metal);
        for(int i=-20;i<=20;++i)
            box(9.79f+.028f*i,.035f,8.323f,.011f,.004f,.127f,D::enamel,D::metal);
        for(int i=0;i<10;++i)
            box(10.66f,1.422f,3.681f+i*.52f,.021f,2.712f,.514f,porcelain,D::stone,.01f);
        for(float y:{.16f,2.664f})
            box(10.645f,y,6.021f,.018f,.026f,5.157f,d.glow,D::lamp);
        for(int i=0;i<32;++i){
            const V a=Fleet::Builder::circle(i,32);
            const V jet=shower+V(a.x,0,a.y)*(i%2?.246f:.166f);
            b.tube(jet-.021f*up,jet-.009f*up,.011f,D::nickel,D::metal,6);
        }
        box(toilet.x,.961f,3.56f,.144f,.024f,.083f,d.gold,D::metal,.01f);
        box(9.79f,1.153f,8.596f,.616f,.214f,.057f,d.ink,D::metal,.025f);
        for(float s:{-1.f,1.f}){
            const V p=at(9.79f+.157f*s,1.153f,8.567f);
            b.tube(p,p-.066f*front,.067f,d.gold,D::metal,16);
            b.ring(p-.066f*front,front,.048f,.007f,s<0?D::ice:D::safety,D::lamp);
            const V rail=at(9.79f+.584f*s,1.433f,8.49f);
            b.tube(rail-.47f*up,rail+.47f*up,.024f,d.gold,D::metal,12);
            for(float h:{-.47f,.47f})
                b.tube(rail+h*up,rail+h*up+.138f*front,.027f,d.gold,D::metal,10);
        }
    }
    void study(){
        const auto desk=r.desk();
        slab(desk,.79f,.114f,d.oak,D::wood,.043f);
        for(float side:{-1.f,1.f})
            box(desk.x+side*(desk.width*.5f-.249f),.367f,desk.z,.441f,.734f,.702f,leather,D::hide,.047f);
        if(vip)bathroom();
        if(captain){
            const auto f=r.divan();
            slab(f,.173f,.33f,d.walnut,D::wood,.085f);
            if(b.detail){
                LuxuryMesh::Yacht tailor{b,d.night};
                for(int i=-1;i<=1;++i){
                    tailor.upholstery(at(f.x-.095f,.418f,f.z+i*1.16f),{.447f,.118f,.572f},
                                      weave,d.gold,D::hide);
                    tailor.upholstery(at(f.x+.437f,.745f,f.z+i*1.16f),{.104f,.48f,.572f},leather,weave,D::hide);
                }
                for(float side:{-1.f,1.f})box(f.x,.48f,f.z+side*1.821f,1.065f,.51f,.165f,d.cream,D::hide,.065f);
            }
        }
        if(!b.detail)return;
        box(desk.x,.86f,desk.z,1.177f,.023f,.585f,leather,D::hide,.009f);
        box(desk.x-.167f,.882f,desk.z,.548f,.019f,.383f,d.linen,D::cloth);
        box(desk.x+.247f,.882f,desk.z,.026f,.021f,.374f,d.gold,D::metal);
        if(captain){
            // A brass armillary for the captain's chart desk.
            const V p=at(desk.x+1.034f,1.249f,desk.z);
            b.tube(p-up*.404f,p-up*.333f,.236f,d.gold,D::metal,20);
            for(V n:{V(0,0,1),V(1,0,.44f),V(.3f,1,.04f)})
                b.ring(p,n,.344f,.012f,d.gold,D::metal);
            b.oval(p,V(.183f),weave,D::stone);
        }else{
            const V p=at(desk.x+.793f,.846f,desk.z);
            b.cone(p,p+up*.282f,.138f,.074f,d.cream,D::stone,16);
            for(int i=0;i<9;++i){
                const V a=Fleet::Builder::circle(i,9);
                const V tip=p+V(.219f*a.x,.517f+.178f*std::cos(4.f*i),.218f*a.y);
                b.beam(p+up*.257f,tip,.012f,.011f,d.jade,D::cloth);
                b.cone(tip,tip+up*.083f,.021f,.063f,vip?weave:d.linen,D::hide,8);
            }
        }
        // Keep both the wall treatment and its reading light within the
        // writing desk so there's a straight route back to the door.
        box(desk.x,1.952f,end-.20f,desk.width,1.92f,.094f,d.walnut,D::wood,.041f);
        box(desk.x,1.947f,end-.256f,desk.width-.106f,1.789f,.038f,weave,D::hide,.016f);
        box(desk.x,2.789f,end-.343f,desk.width-.173f,.091f,.326f,d.gold,D::metal,.024f);
        box(desk.x,2.736f,end-.444f,desk.width-.296f,.024f,.059f,d.glow,D::lamp);
        Fleet::Casino::Lettering(b,r.name,at(desk.x,2.253f,end-.283f),{-1,0,0},up,.142f,d.linen,D::stone);
    }
};

inline void Build(Fleet::Builder& b,bool night){
    for(const auto& room:rooms){
        Interior cabin{b,room,{b,room.side,night}};
        cabin.envelope();
        cabin.berth();
        cabin.study();
    }
}
}
