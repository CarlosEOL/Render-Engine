#pragma once
#include "PickupItems.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstddef>

namespace PickupMesh::Handling {
using Point=glm::vec3;
struct Frame {
    Point hand,other;
    glm::mat4 turn;
    bool both;
    Point torso{}; // Local upper-body pitch, yaw and roll in radians.
    float socket=0; // Signed distance to a second palm on the same prop.
    float offset=0;
};

inline constexpr float Duration(Kind kind){
    switch(kind){
    case Kind::Pulse:case Kind::Arc:return .24f;
    case Kind::Heritage:case Kind::Night:return .30f;
    case Kind::Ridge:case Kind::Vector:return .26f;
    case Kind::Gloves:return .65f;
    case Kind::Wraps:return .48f;
    case Kind::Longsword:return 1.09f;
    case Kind::Axe:return 1.14f;
    case Kind::Spear:return .93f;
    case Kind::Rapier:return .65f;
    case Kind::Butterfly:return .78f;
    case Kind::Stunner:return .39f;
    case Kind::Novelty:return .72f;
    case Kind::Foam:return .68f;
    case Kind::Stick:return .63f;
    default:return .58f;
    }
}

// The wrist turn trails the hand translation. Both curves ease through a
// small overshoot and come to rest even when the last frame runs late.
inline glm::vec2 Reaction(float phase){
    if(!(phase>0.f && phase<1.f))return glm::vec2(0);
    auto bounce=[phase](float peak,float settle,float overshoot){
        if(phase<peak)return glm::smoothstep(0.f,peak,phase);
        if(phase<settle)return glm::mix(1.f,-overshoot,glm::smoothstep(peak,settle,phase));
        return -overshoot*(1.f-glm::smoothstep(settle,1.f,phase));
    };
    return {bounce(.14f,.61f,.065f),bounce(.23f,.70f,.105f)};
}

// Shorter second channel for the moving shell. Independent of frame rate.
inline float ShellMotion(float phase){
    if(!(phase>0.f && phase<.50f))return 0;
    return glm::smoothstep(0.f,.11f,phase)*(1.f-glm::smoothstep(.17f,.50f,phase));
}

// Local poses for the common suit rig. The torso starts moving before
// the prop, then settles while the wrists are still finding their rest.
struct Key {
    float time;
    Point hand,angles,torso;
    Point freeHand{};
};

// Time-aware cubic Hermite curves keep velocities continuous through
// the keys. Limit each tangent to avoid overshooting tight IK bounds.
template<std::size_t N>
inline Frame Clip(const Key (&keys)[N],float t,float socket,float offset=0){
    std::size_t i=0;
    while(i+2<N && t>keys[i+1].time)++i;
    const float span=keys[i+1].time-keys[i].time;
    const float u=(t-keys[i].time)/span;
    auto sample=[&](Point Key::*channel){
        auto tangent=[&](std::size_t j){
            Point speed(0);
            if(j && j+1<N){
                const Point a=(keys[j].*channel-keys[j-1].*channel)/(keys[j].time-keys[j-1].time);
                const Point b=(keys[j+1].*channel-keys[j].*channel)/(keys[j+1].time-keys[j].time);
                for(int k=0;k<3;++k)if(a[k]*b[k]>0)speed[k]=2*a[k]*b[k]/(a[k]+b[k]);
            }
            return speed;
        };
        return glm::mix(keys[i].*channel,keys[i+1].*channel,u*u*(3-2*u))+
               span*u*(1-u)*((1-u)*tangent(i)-u*tangent(i+1));
    };
    const Point hand=sample(&Key::hand);
    const Point angles=sample(&Key::angles);
    // Apply roll about the artwork's longitudinal axis. Both palm
    // contacts stay on the same rigid mesh throughout the animation.
    auto turn=glm::rotate(glm::mat4(1),angles.y,Point(0,1,0));
    turn=glm::rotate(turn,angles.x,Point(1,0,0));
    turn=glm::rotate(turn,angles.z,Point(0,0,1));
    const Point other=socket?hand+Point(turn[2])*socket:sample(&Key::freeHand);
    // Single-hand artwork sits forward of the palm to clear the suit cuff.
    return {hand,other,turn,true,sample(&Key::torso),socket,offset};
}

// Key columns: phase, primary palm, prop rotation, chest rotation,
// optional counterbalancing wrist. The last key always rejoins idle.
inline constexpr Key rapier[]={
    {0,    {-.312f,1.31f,.377f},{-.52f,-.10f, .06f},{ .00f, .04f, .00f},{.332f,1.15f,.226f}},
    {.19f, {-.366f,1.34f,.302f},{-.41f,-.26f, .14f},{-.05f,-.15f, .03f},{.367f,1.21f,.257f}},
    {.33f, {-.304f,1.41f,.428f},{-.19f,-.11f, .38f},{ .04f, .07f,-.03f},{.407f,1.24f,.172f}},
    {.47f, {-.235f,1.46f,.595f},{-.03f, .02f, .69f},{ .10f, .24f,-.05f},{.439f,1.19f,.051f}},
    {.57f, {-.224f,1.43f,.576f},{ .04f, .08f, .73f},{ .08f, .22f,-.04f},{.443f,1.15f,.049f}},
    {.80f, {-.287f,1.28f,.414f},{-.24f, .05f, .32f},{ .01f, .02f, .01f},{.362f,1.11f,.184f}},
    {1,    {-.312f,1.31f,.377f},{-.52f,-.10f, .06f},{ .00f, .04f, .00f},{.332f,1.15f,.226f}}
};
inline constexpr Key longsword[]={
    {0,    {-.072f,1.33f,.449f},{-.96f,-.56f,.61f},{ .01f,-.05f, .00f}},
    {.19f, {-.169f,1.37f,.418f},{-1.1f,-.93f,.44f},{-.04f,-.32f, .07f}},
    {.32f, {-.197f,1.49f,.427f},{-1.1f,-1.09f,.37f},{-.03f,-.29f, .09f}},
    {.46f, {-.136f,1.43f,.506f},{-.84f,-.54f,.56f},{ .04f,-.03f, .02f}},
    {.60f, {-.039f,1.34f,.510f},{-.80f, .07f,.86f},{ .19f, .36f,-.08f}},
    {.71f, { .048f,1.29f,.439f},{-.78f, .88f,.97f},{ .16f, .41f,-.09f}},
    {.85f, {-.012f,1.29f,.454f},{-.82f, .41f,.80f},{ .03f, .09f,-.04f}},
    {1,    {-.072f,1.33f,.449f},{-.96f,-.56f,.61f},{ .01f,-.05f, .00f}}
};
inline constexpr Key spear[]={
    {0,    {-.291f,1.20f,.302f},{-.39f,1.42f, .16f},{ .00f,-.18f, .01f}},
    {.21f, {-.364f,1.17f,.246f},{-.26f,1.24f, .06f},{-.05f,-.04f, .07f}},
    {.34f, {-.371f,1.24f,.241f},{-.18f,1.06f,-.04f},{ .01f,-.20f, .04f}},
    {.54f, {-.211f,1.34f,.352f},{-.09f,1.08f,-.21f},{ .11f,-.57f,-.04f}},
    {.65f, {-.213f,1.31f,.369f},{ .00f,1.14f,-.19f},{ .09f,-.51f,-.05f}},
    {.83f, {-.266f,1.19f,.330f},{-.15f,1.38f, .03f},{ .01f,-.22f,-.01f}},
    {1,    {-.291f,1.20f,.302f},{-.39f,1.42f, .16f},{ .00f,-.18f, .01f}}
};
inline constexpr Key axe[]={
    {0,    {-.349f,1.20f,.345f},{-.86f,-.26f,-.83f},{ .01f, .00f, .01f},{.326f,1.12f,.242f}},
    {.15f, {-.416f,1.23f,.309f},{-.69f,-.57f,-.88f},{-.03f,-.21f, .03f},{.301f,1.19f,.318f}},
    {.35f, {-.452f,1.51f,.242f},{-1.23f,-.68f,-1.f},{-.08f,-.28f,-.07f},{.263f,1.32f,.365f}},
    {.47f, {-.397f,1.55f,.366f},{-1.36f,-.47f,-1.f},{ .00f,-.09f,-.09f},{.289f,1.29f,.324f}},
    {.60f, {-.232f,1.32f,.512f},{-.44f,-.05f,-1.1f},{ .15f, .19f,-.03f},{.359f,1.20f,.207f}},
    {.71f, {-.156f,1.10f,.449f},{ .34f, .17f,-1.1f},{ .18f, .24f, .05f},{.392f,1.16f,.142f}},
    {.85f, {-.322f,1.10f,.432f},{ .09f, .04f,-.95f},{ .07f, .08f, .04f},{.381f,1.11f,.184f}},
    {1,    {-.349f,1.20f,.345f},{-.86f,-.26f,-.83f},{ .01f, .00f, .01f},{.326f,1.12f,.242f}}
};

// Sample in the shared skeleton's bind space. Apply the character's scale
// once, after solving the arms. The pulse and its slope vanish at both ends.
inline Frame Sample(Kind kind,float phase){
    const float t=glm::clamp(phase,0.f,1.f);
    switch(kind){
    case Kind::Rapier:return Clip(rapier,t,0,.091f);
    case Kind::Longsword:return Clip(longsword,t,-.169f);
    case Kind::Spear:return Clip(spear,t,.47f);
    case Kind::Axe:return Clip(axe,t,0,.121f);
    default:break;
    }
    auto pulse=[](float x){
        const float s=std::sin(3.14159265f*glm::clamp(x,0.f,1.f));
        return s*s;
    };
    const float a=pulse(t),arc=a*std::sin(6.2831853f*t);
    Point hand(-.30f,1.27f,.39f),other(.28f,1.27f,.39f);
    float pitch=-.92f,yaw=-.27f,roll=0;
    switch(kind){
    case Kind::Rod:
        hand+=Point(.15f*a,.12f*arc,.10f*a);
        pitch+=.84f*a; yaw+=.92f*arc; break;
    case Kind::Stick:
        hand+=Point(.19f*arc,.06f*a,.08f*a);
        yaw=-.52f+1.33f*a; pitch=-.76f+.59f*a; break;
    case Kind::Novelty:
        hand+=Point(.06f*arc,.19f*a,.09f*a);
        roll=1.1f*arc; pitch=-1.14f-.27f*a; break;
    case Kind::Foam:
        hand+=Point(.16f*arc,.23f*a,.03f*a);
        roll=-1.6f*arc; pitch=-1.35f; break;
    case Kind::Gloves:
        hand=Point(-.205f,1.51f,.37f+.23f*pulse(t*1.75f));
        other=Point(.205f,1.51f,.37f+.23f*pulse(t*1.75f-.75f)); break;
    case Kind::Wraps:
        hand=Point(-.27f+.09f*a,1.40f+.15f*a,.36f+.185f*a);
        other=Point(.24f+.08f*arc,1.43f-.09f*a,.39f+.1f*arc); break;
    case Kind::Butterfly:
        hand+=Point(.105f*a,.17f*a,.09f*a);
        roll=6.2831853f*glm::smoothstep(0.f,1.f,t);
        yaw=-.32f+.7f*arc; break;
    case Kind::Stunner:
        hand+=Point(.08f*a,.09f*a,.12f*a);
        pitch=.26f-.49f*a; yaw=-.06f; roll=.12f*arc; break;
    default:
        // New equipment after the melee boundary gets a complete motion.
        hand+=Point(.14f*a,.10f*arc,.105f*a);
        pitch+=.70f*a; yaw+=.60f*a; break;
    }
    auto turn=glm::rotate(glm::mat4(1),roll,Point(0,0,1));
    turn=glm::rotate(turn,yaw,Point(0,1,0));
    turn=glm::rotate(turn,pitch,Point(1,0,0));
    return {hand,other,turn,Pair(Id(kind))};
}
}
