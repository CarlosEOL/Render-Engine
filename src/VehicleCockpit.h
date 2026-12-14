#pragma once
#include "VehicleBuilder.h"
#include "VehicleSeats.h"

namespace Fleet::Cockpit {
inline void ChildSeat(Builder& b,int model,V paint){
    const V foot=VehicleSeats::ChildDeck(model),seat=foot+V(0,.214f,.005f);
    const V trim(.078f,.117f,.156f),pad(.075f,.147f,.174f),belt(.96f,.32f,.057f);
    const float deck=model==0?.937f:model==1?.52f:1.21f;
    const float rise=(seat.y-deck)*.5f;
    b.box(seat-V(0,rise,0),{.184f,rise,.131f},trim,Metal,.017f);
    b.box(seat,{.209f,.019f,.13f},pad,Fabric,.012f);
    b.box(seat+V(0,.221f,-.266f),{.274f,.288f,.022f},trim,Metal,.014f);
    b.box(foot+V(0,-.018f,.275f),{.184f,.016f,.108f},trim,Rubber,.009f);
    for(float s:{-1.f,1.f}){
        const V rail=seat+V(s*.273f,.203f,-.115f);
        b.box(rail,{.017f,.25f,.144f},paint,Paint,.015f);
        b.box(rail+V(s*.018f,.017f,.066f),{.006f,.168f,.019f},belt,Fabric);
        b.beam(seat+V(s*.17f,-.084f,0),foot+V(s*.17f,-.043f,.239f),.012f,.015f,trim,Metal);
        b.box(rail+V(0,.121f,.144f),{.012f,.012f,.022f},V(.05f,.87f,1),Light);
    }
}

// A deep centre well leaves the pressure pack inside the seat frame.
inline void Driver(Builder& b,int model,V paint){
    const auto hip=VehicleSeats::Pelvis(model);
    const V rail(.088f,.119f,.149f),rim(.35f,.414f,.46f),pad(.04f,.068f,.091f);
    const V ice(.43f,.87f,1),inset(.012f,.028f,.04f);
    const float floor=VehicleSeats::Ankle(model,1).y-.13f;
    const float bottom=model==5?1.032f:floor;
    const V base=hip-V(0,.19f,.061f);
    const auto at=[&](V d){return hip+d;};
    b.box(base,{.29f,.04f,.301f},rim,Metal,.022f);
    b.box(at({0,-.155f,.028f}),{.27f,.041f,.234f},pad,Fabric,.038f);
    if(base.y-.04f>bottom){
        float h=(base.y-.04f-bottom)*.5f;
        b.box({hip.x,bottom+h,base.z},{.205f,h,.188f},rail,Metal,.02f);
    }
    b.box(at({0,.251f,-.471f}),{.327f,.468f,.025f},rail,Metal,.019f);
    if(model!=5)b.box(at({0,.734f,-.448f}),{.211f,.094f,.061f},pad,Fabric,.041f);
    for(float side:{-1.f,1.f}){
        const float x=.316f*side;
        b.box(at({x,.24f,-.368f}),{.036f,.445f,.09f},paint,Paint,.031f);
        b.box(at({x,-.14f,-.076f}),{.025f,.048f,.282f},rail,Fabric,.019f);
        b.box(at({x,.246f,-.265f}),{.036f,.36f,.027f},pad,Fabric,.022f);
        const V grip=VehicleSeats::Grip(model,side)-V(side*.032f,0,-.026f);
        const V end=grip+V(0,-.105f,0);
        const V stem(hip.x+side*.297f,grip.y-.131f,grip.z+.157f);
        b.tube(stem,end,.024f,rim,Metal);
        b.tube(end,grip+V(0,.092f,0),.034f,pad,Rubber);
        b.tube(grip+V(0,.086f,0),grip+V(0,.101f,0),.032f,paint,Paint);
        const V foot=VehicleSeats::Ankle(model,side);
        b.box({foot.x,floor-.012f,foot.z+.064f},{.131f,.012f,.208f},rail,Metal,.009f);
        if(!b.detail)continue;
        b.box(at({x,.261f,-.236f}),{.019f,.332f,.005f},paint,Fabric);
        b.box(at({x,.027f,-.227f}),{.028f,.042f,.008f},rim,Metal,.007f);
        b.tube(grip+V(0,.101f,0),grip+V(0,.106f,0),.016f,ice,Light);
        for(int j=-2;j<=2;++j)
            b.box({foot.x,floor+.002f,foot.z+.046f*j+.065f},{.105f,.003f,.009f},pad,Rubber);
    }
    const V screen=at({0,.266f,.729f});
    b.box(screen,{.33f,.104f,.049f},rail,Metal,.025f);
    b.box(screen-V(0,0,.049f),{.291f,.077f,.005f},inset,Glass,.003f);
    b.beam(at({0,-.20f,.814f}),screen,.039f,.048f,rim,Metal,.009f);
    if(!b.detail)return;
    for(int i=-5;i<=5;++i){
        const float h=.016f+.008f*(5-std::abs(i));
        b.box(screen+V(i*.045f,h-.051f,-.056f),{.015f,h,.003f},i==0?paint:ice,Light);
    }
}

// Rim and inset sun strip. Keeping the clear aperture free of opaque
// geometry lets observers see the crew and the driver see the road.
inline void Window(Builder& b,V a,V c,V d,V e,V seal,V glass){
    b.beam(a,c,.035f,.034f,seal,Rubber);
    b.beam(c,d,.035f,.034f,seal,Rubber);
    b.beam(d,e,.035f,.034f,seal,Rubber);
    b.beam(e,a,.035f,.034f,seal,Rubber);
    b.quad(glm::mix(a,c,.85f),c,d,glm::mix(e,d,.85f),glass,Glass);
}
}
