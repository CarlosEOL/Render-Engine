#pragma once
#include "RingDeck.h"
#include "VehicleBuilder.h"

namespace RingInterior {
// Work in each module's own gravity frame. Positive x points into the
// mounting wall and the +z edge follows the tangent on the starboard side.
inline void Habitat(Fleet::Builder& b){
    using V=glm::vec3;
    using F=RingDeck::Fixture;
    constexpr V enamel(.78f,.79f,.72f),carbon(.026f,.046f,.069f),suede(.05f,.22f,.27f),
        brass(.76f,.41f,.14f),warm(1.16f,.78f,.43f),aqua(.18f,1.f,1.05f),red(.77f,.095f,.044f);
    for(int m=0;m<12;++m)RingDeck::Furnish(m,[&](RingDeck::Bay f){
        const float side=f.lane<0?-1.f:1.f,d=f.length,w=f.width;
        auto frame=RingDeck::Basis(f.arc/RingDrive::radius);
        const V base=V(0,RingDrive::axisHeight+f.lane,0)-frame[1]*RingDrive::radius;
        frame[0]*=side;frame[2]*=side;
        const auto at=[&](float x,float h,float z){return base+frame*V(x,h,z);};
        auto box=[&](float x,float y,float z,float a,float h,float l,V color,int mat=6,float edge=0){
            b.box(at(x,y,z),{a,h,l},color,mat,edge,frame);
        };
        // Recessed toe kick and a continuous night light under the plinth.
        box(.025f,.115f,0,w-.075f,.109f,d-.06f,carbon);
        box(.096f-w,.137f,0,.006f,.011f,d-.12f,warm,Fleet::Light);
        if(f.type==F::Bench){
            box(0,.26f,0,w,.062f,d,brass,Fleet::Metal,.026f);
            box(.209f,.73f,0,.087f,.42f,d-.02f,suede,Fleet::Fabric,.048f);
            for(int j=-1;j<=1;++j){
                box(-.09f,.409f,j*.67f,.225f,.087f,.328f,suede,Fleet::Fabric,.045f);
                box(.069f,.812f,j*.67f,.061f,.293f,.328f,enamel,Fleet::Fabric,.044f);
                if(b.detail)box(.006f,.98f,j*.67f,.004f,.014f,.25f,brass);
            }
            for(float s:{-1.f,1.f})box(-.024f,.461f,s*1.04f,.279f,.17f,.034f,carbon,6,.025f);
            return;
        }
        box(w-.073f,1.35f,0,.052f,1.14f,d-.03f,carbon);
        for(float s:{-1.f,1.f}){
            box(0,1.335f,s*(d-.042f),w,.113f+1.f,.04f,enamel,6,.021f);
            box(.005f-w,1.8f,s*(d-.042f),.009f,.337f,.013f,brass,Fleet::Metal);
        }
        box(0,2.485f,0,w,.065f,d,carbon,6,.025f);
        box(-.092f,2.409f,0,.084f,.009f,d-.12f,warm,Fleet::Light);
        if(f.type==F::Bunk){
            for(float h:RingDeck::bunkBase){
                box(0,h,0,w,.052f,d-.086f,enamel,6,.02f);
                box(0,h+.144f,0,w-.018f,.091f,d-.10f,suede,Fleet::Fabric,.043f);
                box(-.027f,h+.28f,-.892f,.259f,.071f,.225f,enamel,Fleet::Fabric,.058f);
                box(-.027f,h+.294f,.411f,.304f,.059f,.68f,{.19f,.33f,.47f},Fleet::Fabric,.043f);
                box(-.035f,h+.359f,-.172f,.288f,.009f,.042f,brass);
                box(.22f,h+.692f,-.879f,.022f,.044f,.17f,warm,Fleet::Light);
                if(b.detail)for(int j=0;j<5;++j)
                    box(-.31f,h+.616f,.866f+.055f*j,.037f,.476f,.021f,suede,Fleet::Fabric,.012f);
            }
            return;
        }
        box(.018f,.54f,0,w-.064f,.319f,d-.089f,suede,6,.029f);
        box(0,.903f,0,w,.048f,d-.081f,enamel,6,.018f);
        for(int j=-1;j<=1;++j){
            const float z=j*(d-.1f)*.66f;
            box(.064f-w,.543f,z,.016f,.282f,(d-.1f)*.318f,carbon,6,.01f);
            box(.043f-w,.746f,z,.007f,.014f,.154f,brass,Fleet::Metal);
        }
        if(f.type==F::Garden){
            for(float h:{.98f,1.71f}){
                box(-.033f,h,0,.268f,.047f,d-.1f,carbon);
                box(-.116f,h-.053f,0,.077f,.006f,1.16f,aqua,Fleet::Light);
                for(int j=-3;j<=3;++j){
                    const float z=j*.364f;
                    b.cone(at(-.04f,h+.047f,z),at(-.04f,h+.227f,z),.088f,.133f,enamel,6,8);
                    const int leaves=b.detail?7:3;
                    for(int k=0;k<leaves;++k){
                        const float a=k*2.4f+j;
                        const V bud=at(-.04f,h+.214f,z);
                        const V spread=frame*V(.161f*std::cos(a),.197f+.147f*std::abs(std::sin(3*a)),.161f*std::sin(a));
                        const auto v=frame*V(-.07f*std::sin(a),0,.07f*std::cos(a));
                        const V mid=bud+.56f*spread;
                        b.quad(bud,mid-v,bud+spread,mid+v,k%2?V(.074f,.39f,.21f):V(.26f,.56f,.14f),6);
                    }
                }
            }
            return;
        }
        if(f.type==F::Medical){
            box(-.04f,1.645f,-.53f,.22f,.608f,.49f,enamel,6,.038f);
            for(bool vertical:{false,true})
                box(-.267f,1.655f,-.53f,.006f,vertical?.26f:.07f,vertical?.07f:.26f,red);
            box(.035f,1.64f,.582f,.194f,.46f,.47f,carbon,6,.028f);
            for(int j=0;j<15;++j){
                auto pt=[&](int k){return at(-.168f,1.65f+(k==6?.21f:k==7?-.13f:k==9?.065f:0),.185f+k*.052f);};
                b.beam(pt(j),pt(j+1),.008f,.009f,aqua,Fleet::Light);
            }
            return;
        }
        // Twin drink dispensers and a lit fruit rack.
        box(.086f,1.682f,0,.131f,.667f,d-.13f,suede);
        for(int j=0;j<2;++j){
            const float z=.29f+j*.627f;
            box(-.088f,1.563f,z,.058f,.516f,.295f,carbon,6,.023f);
            box(-.22f,1.86f,z,.111f,.201f,.285f,enamel,6,.022f);
            box(-.337f,1.866f,z,.008f,.107f,.169f,j?aqua:warm,Fleet::Light);
            b.tube(at(-.239f,1.552f,z),at(-.239f,1.662f,z),.046f,brass,Fleet::Metal);
            b.cone(at(-.227f,.954f,z),at(-.227f,1.155f,z),.061f,.085f,enamel,6,12);
        }
        for(int j=0;j<3;++j){
            const float h=1.04f+j*.391f;
            box(-.157f,h,-.68f,.163f,.027f,.54f,brass,Fleet::Metal);
            for(int k=-2;k<=2;++k){
                const auto p=at(-.195f,h+.118f,-.681f+k*.193f);
                const V color=j==0?red:j==1?V(1,.43f,.027f):V(.42f,.69f,.06f);
                for(float s:{-1.f,1.f})b.cone(p,p+frame[1]*(s*.089f),.087f,.046f,color,6,8);
            }
        }
    });
}
}
