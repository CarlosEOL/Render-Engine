#pragma once
#include "CabinMotion.h"
#include "KeplerCoast.h"
#include "RingDeck.h"

// Contact gives the wearer traction without changing gravity for the ship.
struct MagneticBoots {
    static constexpr float reach=.16f,traction=6.5f;
    static constexpr double maxGravity=.5*RingDrive::earthG;
    static bool LowGravity(double acceleration){
        return acceleration>=0 && acceleration<=maxGravity;
    }
    // Measure the supporting ship in the same two-body frame as the suit.
    // In orbit both fall together, even where the planet's field is strong.
    static bool Allowed(const auto& parent,const auto& support,bool grounded){
        if(!parent.Active())return false;
        if(parent.mu==0)return parent.radius==0;
        const double r2=glm::dot(support.position,support.position);
        if(!(parent.mu>0 && r2>0 && std::isfinite(r2)))return false;
        if(LowGravity(parent.mu/r2))return true;
        return !grounded && KeplerCoast::Measure(support.position,support.velocity,parent.mu,parent.radius).periapsis>0;
    }
    static bool OnDeck(const SuitPhysics& suit,float floor,bool pack,bool allowed){
        if(pack || !allowed)return false;
        const float gap=suit.Height()+suit.StanceDrop()-.88f-floor;
        return gap>=-.32f && gap<=reach && (!suit.Airborne() || suit.VerticalSpeed()<=.05f);
    }
    // In an enclosed cabin the deck direction is known. With the pack
    // off, settle towards it before applying walking traction on contact.
    // Ease off as descent approaches 1.2 m/s, even in a tall cargo bay.
    static float Settle(float verticalSpeed){
        return glm::clamp(2.f*(1.2f+verticalSpeed),.05f,3.2f);
    }

    // Exterior attachment lives in the rigid hull or rotating ring frame.
    int owner=-1;
    unsigned generation=0;
    bool rotor=false;
    glm::dvec3 pelvis{};
    glm::dmat3 tangent{1};
    glm::mat3 view{1};
    // On pack disengagement a suit can be broadside to the hull. Ease
    // the visible pose into the support frame as the feet take weight.
    glm::quat tilt{1,0,0,0};
    glm::vec3 supportUp{};
    double standOff=0;
    bool seekHull=false;
    SuitPhysics suit;
    float gait=0,contact=0;
    bool Locked()const{return owner>=0;}
    void Release(){owner=-1;seekHull=false;}
    void Animate(float dt){
        contact=glm::clamp(contact+(Locked()?dt:-dt)/.2f,0.f,1.f);
    }
    float Weight()const{return glm::smoothstep(0.f,1.f,contact);}
    // Skip the flight rig completely once both boots are supporting a stride.
    SuitPhysics::Pose BlendPose(glm::mat3 axes,const auto& flight)const{
        if(contact<=0)return flight();
        auto pose=suit.Bones(0,gait,glm::min(1.f,glm::length(suit.Velocity())),0);
        // During release the camera can already be rolling under pack
        // control. Express the departing stance in those same axes.
        if(!Locked()){
            const glm::mat4 relative(glm::transpose(axes)*view);
            for(auto& joint:pose)joint=relative*joint;
        }
        if(contact<1)CabinMotion::Blend(pose,flight(),Weight());
        return pose;
    }
    SuitPhysics::Pose Pose(glm::mat3 axes,float thrust)const{
        return BlendPose(axes,[&]{return SuitPhysics::EvaPose(thrust);});
    }
};
