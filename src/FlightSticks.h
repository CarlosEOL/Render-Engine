#pragma once
#include "VehicleBuilder.h"
#include "PilotSeat.h"

// The helm looks down +Z. Positive hull X is the pilot's left hand.
namespace FlightSticks {
using Fleet::Builder;
using Fleet::V;
using PilotSeat::Pivot;

namespace Detail {
constexpr int cabin=6,light=Fleet::Light;
constexpr V black(.018f,.028f,.042f),rubber(.043f,.057f,.071f),graphite(.085f,.123f,.165f);
constexpr V steel(.36f,.444f,.502f),ceramic(.774f,.801f,.809f),safety(.934f,.142f,.038f);
constexpr V ice(.132f,.831f,1.f),amber(.997f,.379f,.052f),pale(.77f,.898f,1.f);
constexpr V up(0,1,0);
inline V Color(float side){return side>0?amber:ice;}

// The optical scales sit between the gimbals and the forward avionics.
// Use thin strips in a plane facing the seated eye. The empty centre
// leaves the head, switches and moving index readable at full travel.
inline void Scale(Builder& b,float side){
    const V center(.685f*side,.226f,2.31f);
    const auto lens=Builder::axes(center-V(0,.65f,1.58f));
    const V accent=Color(side),dim=accent*.357f;
    const auto at=[&](float angle,float radius){
        return center+radius*(std::sin(angle)*lens[0]+std::cos(angle)*lens[1]);
    };
    const auto arc=[&](float from,float to,float r,float w,V color,int count){
        if(from>to)std::swap(from,to);
        for(int i=0;i<count;++i){
            float a=glm::mix(from,to,float(i)/count),c=glm::mix(from,to,float(i+1)/count);
            b.quad(at(a,r),at(a,r+w),at(c,r+w),at(c,r),color,light);
        }
    };
    for(float s:{-1.f,1.f}){
        arc(.135f*s,1.38f*s,.112f,.0024f,dim,18);
        arc(1.75f*s,2.368f*s,.112f,.0024f,dim,9);
        arc(1.476f*s,1.665f*s,.111f,.006f,accent,5);
        arc(2.41f*s,2.594f*s,.112f,.004f,accent,4);
        arc(.39f*s,.883f*s,.137f,.0018f,accent,7);
        for(int j=1;j<=19;++j){
            const float a=s*.130899694f*j;
            const float w=j%4==0?.018f:.011f;
            arc(a-w,a+w,.119f,j%4==0?.014f:.006f,j%4==0?pale:dim,1);
        }
    }
    const V end=center+lens[1]*.13f;
    b.tri(end-lens[0]*.009f,end+lens[0]*.009f,end-lens[1]*.019f,pale,light);
}
} // namespace Detail

inline void Base(Builder& b){
    using namespace Detail;
    for(float s:{-1.f,1.f}){
        const V p=Pivot(s),accent=Color(s);
        // Rear flange mates to the vertical edge of the existing shelf at
        // z=2.38. The carriage is narrower than the side keyboard rails.
        b.box(p+V(0,-.075f,.207f),{.092f,.048f,.125f},graphite,cabin,.011f);
        b.box(p+V(0,-.024f,.207f),{.078f,.006f,.113f},steel,cabin,.004f);
        b.box(p+V(0,-.069f,.006f),{.10f,.031f,.097f},black,cabin,.018f);
        b.box(p+V(0,-.037f,.006f),{.097f,.007f,.093f},steel,cabin,.006f);
        b.box(p+V(0,-.027f,.006f),{.092f,.006f,.089f},rubber,cabin,.005f);
        b.cone(p-.022f*up,p-.002f*up,.078f,.069f,graphite,cabin,b.detail?28:10);
        b.tube(p-.005f*up,p+.003f*up,.061f,black,cabin,b.detail?28:10);
        if(!b.detail)continue;
        for(float d:{-1.f,1.f}){
            b.box(p+V(.088f*d,-.064f,.047f),{.015f,.033f,.075f},graphite,cabin,.008f);
            b.box(p+V(.099f*d,-.064f,.052f),{.005f,.009f,.066f},steel,cabin,.003f);
            for(float z:{-.063f,.076f}){
                V screw=p+V(.074f*d,-.021f,z);
                b.tube(screw,screw+.004f*up,.007f,steel,cabin,8);
                b.tube(screw+.004f*up,screw+.005f*up,.0036f,black,cabin,6);
            }
            // Collimated emitter windows in each pedestal.
            b.box(p+V(d*.045f,-.019f,.079f),{.018f,.003f,.004f},accent,light);
        }
        for(int i=0;i<32;++i){
            const float a=i*.19634954f;
            const V radial(std::sin(a),0,std::cos(a)),tangent=glm::cross(up,radial);
            const float depth=i%4==0?.010f:.005f;
            b.box(p+.0038f*up+radial*(.060f-.5f*depth),{.0014f,.0007f,depth*.5f},
                  i%8==0?accent:steel,i%8==0?light:cabin,0,glm::mat3(tangent,up,radial));
        }
        Scale(b,s);
    }
}

inline void Handle(Builder& b,float side){
    using namespace Detail;
    const V p=Pivot(side),accent=Color(side);
    const V out=glm::normalize(V(.69f*side,0,.724f));
    const V across=glm::cross(up,out);
    // The ball rotates about its centre. The collar clears the fixed
    // bezel through both pitch and roll, including diagonal deflections.
    b.oval(p,{.045f,.045f,.045f},graphite,cabin);
    b.tube(p+.026f*up,p+.082f*up,.019f,steel,cabin);
    b.tube(p+.049f*up,p+.063f*up,.024f,black,cabin);
    b.tube(p+.06f*up,p+.065f*up,.0245f,accent,light);
    const V head=p+PilotSeat::GripHeadOffset(side);
    const auto face=PilotSeat::GripFace(side);
    const auto button=[&](float x,float y,float z){return head+face*V(x,y,z);};
    if(!b.detail){
        b.cone(p+.065f*up,head,.035f,.029f,rubber,cabin);
        b.box(head,{.052f,.039f,.029f},graphite,cabin,0,face);
        return;
    }
    // Oval palm rest, finger scallops and a flared upper shoulder. The
    // profile is a single shell with tangential seams between grip bands.
    struct Grip {float y,r,setback;};
    constexpr Grip rings[]={{.062f,.021f,0},{.067f,.044f,0},{.076f,.046f,0},
       {.082f,.034f,0},{.092f,.032f,.001f},{.101f,.034f,.001f},{.112f,.03f,.003f},
       {.124f,.032f,.005f},{.135f,.028f,.007f},{.148f,.032f,.009f},{.158f,.029f,.01f},
       {.17f,.038f,.011f},{.182f,.039f,.011f}};
    auto point=[&](int j,int k){
        const auto& g=rings[j];
        const float a=(k%16)*.392699082f;
        return p+up*g.y-out*g.setback+g.r*(across*(.907f*std::cos(a))+out*std::sin(a));
    };
    for(int j=0;j<12;++j)for(int k=0;k<16;++k){
        const bool rib=j==2 || j==5 || j==7 || j==9;
        V tint=j==1?steel:j<3?graphite:rib?black:rubber;
        if(k==0 || k==7)tint=graphite;
        b.quad(point(j,k),point(j+1,k),point(j+1,k+1),point(j,k+1),tint,cabin);
    }
    // Floating index moves with the grip against the stationary arc.
    b.box(head,{.052f,.041f,.032f},ceramic,cabin,.014f,face);
    b.box(button(0,0,-.026f),{.05f,.038f,.012f},black,cabin,.009f,face);
    b.box(button(0,0,-.037f),{.046f,.034f,.004f},graphite,cabin,.003f,face);
    b.box(button(0,.04f,0),{.021f,.002f,.009f},accent,light,.001f,face);
    b.tri(button(-.008f,.052f,0),button(0,.068f,0),button(.008f,.052f,0),accent,light);
    // Concave thumb hat on the inboard side, two guarded push buttons
    // and a milled index-finger paddle behind each control head.
    const auto pad=PilotSeat::ThumbPad(side);
    const float h=pad.x;
    auto key=[&](float x,float y,float radius,V top){
        b.tube(button(x,y,-.04f),button(x,y,-.047f),radius*1.23f,black,cabin,16);
        b.cone(button(x,y,-.047f),button(x,y,-.052f),radius,radius*.91f,top,cabin,16);
    };
    key(h,pad.y,.019f,steel);
    b.tube(button(h,pad.y,-.052f),button(h,pad.y,-.053f),.014f,black,cabin,16);
    for(float d:{-1.f,1.f}){
        b.box(button(h+d*.01f,pad.y,pad.z),{.004f,.0014f,.001f},ceramic,cabin,0,face);
        b.box(button(h,pad.y+d*.01f,pad.z),{.0014f,.004f,.001f},ceramic,cabin,0,face);
        b.box(button(-h*1.36f,d*.014f,-.043f),{.016f,.014f,.0025f},black,cabin,.002f,face);
    }
    key(-h*1.36f,.014f,.009f,safety);
    key(-h*1.36f,-.014f,.009f,steel);
    b.tube(button(-h*1.36f,-.014f,-.052f),button(-h*1.36f,-.014f,-.053f),.0055f,accent,light,12);
    b.box(button(h,-.025f,-.042f),{.015f,.0015f,.001f},accent,light,0,face);
    const V hinge=head-.058f*up+out*.030f;
    b.beam(head+out*.021f,hinge,.012f,.003f,steel,cabin,.002f);
    b.box(hinge-.0055f*up,{.009f,.0075f,.0034f},safety,cabin,.002f,glm::mat3(across,up,out));
}
inline void Append(Builder& b){
    Base(b);
    for(float s:{-1.f,1.f})Handle(b,s);
}
} // namespace FlightSticks
