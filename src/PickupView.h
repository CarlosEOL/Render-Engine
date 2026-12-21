#pragma once
#include "PickupItems.h"
#include <glm/glm.hpp>
#include <cmath>

// Local camera animation. The resulting hand pose and prop transform
// travel through the existing suit and inventory replication paths.
struct PickupView {
    static constexpr int pulse=PickupMesh::first+int(PickupMesh::Kind::Pulse);
    static constexpr int arc=PickupMesh::first+int(PickupMesh::Kind::Arc);
    static constexpr bool Compact(int model){
        return model==PickupMesh::Id(PickupMesh::Kind::Heritage) || model==PickupMesh::Id(PickupMesh::Kind::Night) ||
            model==PickupMesh::Id(PickupMesh::Kind::Prism);
    }
    static constexpr bool Supported(int model){
        return model==pulse || model==arc || model==PickupMesh::Id(PickupMesh::Kind::Miner) ||
            PickupMesh::Blaster(model) ||
            (model>=PickupMesh::first+int(PickupMesh::Kind::Heritage) && model<=PickupMesh::Id(PickupMesh::Kind::Vector));
    }
    // Palm centres in the prop's authored grip frame. The right hand
    // holds the handle. The support hand wraps the grip, takes the magazine
    // well or cups the fore-end, depending on the authored shell.
    static constexpr bool MagazineGrip(int model){
        return model==PickupMesh::Id(PickupMesh::Kind::Ridge) || model==PickupMesh::Id(PickupMesh::Kind::Vector);
    }
    static constexpr glm::vec3 CivilianPalm(int model,int hand){
        if(Compact(model))return hand?glm::vec3(-.046f,-.026f,-.022f):glm::vec3(.048f,-.042f,.012f);
        if(hand)return {-.046f,-.006f,-.012f};
        if(MagazineGrip(model))return {.058f,-.028f,.155f};
        return model==pulse?glm::vec3(.018f,.009f,.128f):glm::vec3(.018f,.007f,.174f);
    }

    int item=-1,pressed=-1;
    float blend=0;
    bool zoom=false;

    bool Raised()const{return pressed>=0 || blend>0;}
    float Focus()const{return glm::smoothstep(0.f,1.f,blend);}
    float Magnification()const{return glm::mix(1.f,item==arc || zoom?2.f:1.15f,Focus());}
    float Fov(float base)const{
        return Raised()?glm::degrees(2.f*std::atan(std::tan(glm::radians(.5f*base))/Magnification())):base;
    }
    static float Extension(glm::vec3 arm,glm::vec3 axis,float radius){
        const float along=glm::dot(arm,axis);
        const float lateral2=glm::dot(arm,arm)-along*along;
        return std::sqrt(glm::max(0.f,radius*radius-lateral2))-along;
    }

    // When looking steeply up, shorten the common reach instead of letting
    // the palms slide. With arms t*mid +/- half, the longer squared length
    // is a*t*t + 2*b*t + dot(half,half). Solve for t in [0,1].
    static glm::vec3 ReachShift(glm::vec3 left,glm::vec3 right,float radius){
        const auto mid=.5f*(left+right),half=.5f*(left-right);
        const float a=glm::dot(mid,mid),b=std::abs(glm::dot(mid,half));
        const float available=radius*radius-glm::dot(half,half);
        if(a+2*b<=available || a<1e-8f)return glm::vec3(0);
        if(available<=0)return -mid;
        return mid*(available/(std::sqrt(b*b+a*available)+b)-1.f);
    }

    void Advance(int held,bool allowFocus,float seconds){
        if(!Supported(held)){*this={};return;}
        if(pressed!=held || !allowFocus)pressed=-1;
        if(item!=held || !allowFocus){
            blend=0;
            item=held;
        }
        const float dt=glm::clamp(seconds,0.f,.25f);
        blend=glm::clamp(blend+dt*(pressed>=0?5.5f:-7.5f),0.f,1.f);
    }
};
