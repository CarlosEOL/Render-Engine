#pragma once
#include "Multiplayer.h"
#include "BodyPhysics.h"
#include "Astronomy.h"
#include "PickupView.h"
#include "SurfaceFleet.h"
#include "SuitRagdoll.h"
#include <span>

namespace Multiplayer {
// These are game balance values shared by the host and solo sessions.
inline constexpr double ActionReach(int model){
    return PickupView::Supported(model)?80.:PickupMesh::Burst(model)?14.:PickupMesh::Melee(model)?2.5:0.;
}
inline constexpr float ActionCost(int model){
    return PickupView::Supported(model)?.25f:PickupMesh::Burst(model)?.4f:PickupMesh::Melee(model)?.2f:0.f;
}
inline constexpr float RemainingHealth(float health,int model){
    const float remaining=health-ActionCost(model);
    return remaining>1.e-6f?remaining:0.f;
}

// Use the same hull and suit contacts as the rest of the game. Only the
// closest eligible entity on the current planet receives the action.
inline GameHit EvaluateAction(const GameAction& action,std::span<const Visitor> visitors,
                              std::span<const ShipState> ships,std::span<const Visitor> vehicles){
    const double length=glm::length(action.direction);
    if(action.model==PickupMesh::Id(PickupMesh::Kind::Flash))return {};
    if(!(action.reach>0 && action.reach<=ActionReach(action.model) &&
         length>.999 && length<1.001 && std::isfinite(glm::length(action.origin))))return {};
    const auto travel=action.direction*(action.reach/length);
    GameHit result{};
    auto consider=[&](HitKind kind,unsigned id,double fraction){
        const double distance=fraction*action.reach;
        if(fraction>=0 && fraction<1 && (result.kind==HitKind::None || distance<result.distance))
            result={kind,id,distance};
    };
    for(const auto& v:visitors){
        const auto& p=v.pose;
        if(v.id==action.actor || v.id>=MaxPlayers || p.mode!=Pose::Suit || p.walking ||
           p.system!=action.system || p.body!=action.body)continue;
        const auto inverse=glm::transpose(glm::dmat3(p.axes));
        const auto origin=inverse*(action.origin-p.position*Astronomy::metresPerAu);
        consider(HitKind::Suit,v.id,p.ragdoll?SuitRagdoll::HitFraction(p.bones,origin,inverse*travel):
                 BodyPhysics::CameraFraction(origin,inverse*travel,0.,false));
    }
    for(const auto& ship:ships){
        if(ship.owner>=MaxShips || ship.health<=0 || ship.system!=action.system || ship.body!=action.body)continue;
        const auto inverse=glm::transpose(glm::dmat3(ship.axes));
        consider(HitKind::Ship,ship.owner,BodyPhysics::CameraFraction(inverse*(action.origin-ship.position),
                 inverse*travel,0.,true));
    }
    for(const auto& v:vehicles){
        const auto& p=v.pose.prop;
        if(v.id>=MaxShips || p.system!=action.system || p.body!=action.body ||
           p.health<=0 || !Fleet::Known(p.model))continue;
        const glm::dvec3 half(Fleet::Get(p.model).halfSize);
        BodyPhysics::Detail::Hit hit;
        BodyPhysics::Detail::Sweep(action.origin,travel,glm::dmat3(1),{{},{}},
            p.position,glm::dmat3(p.axes),{{0,half.y,0},half},hit,false);
        consider(HitKind::Vehicle,v.id,hit.time);
    }
    return result;
}
}
