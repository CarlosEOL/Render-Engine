#pragma once
#include <glm/glm.hpp>
#include <cmath>

namespace Wayfarer::Pool {
inline constexpr float x=-7.2f,z=76.7f,deck=8.2f;
inline constexpr float halfX=2.94f,halfZ=6.85f,corner=.78f,wall=.36f;
inline constexpr float rim=1.155f,water=1.095f,tile=.035f;
inline constexpr float mouth=z-halfZ,landing=mouth-.49f,run=.36f,rail=1.22f;
inline constexpr int steps=6;
inline constexpr float approach=landing-steps*run,exit=mouth+steps*run;
inline constexpr float rise=rim/(steps+1),drop=(rim-tile)/(steps+1);
inline constexpr float loungeX=-2.54f,palmOffset=7.47f;
inline constexpr float loungers[]={z-4.57f,z,z+4.57f};
inline constexpr glm::vec2 daybedHalf(.532f,1.146f);

// Signed distance from the rounded inner face of the coping. A positive
// value lies on the rim or the dry promenade outside it.
inline float Edge(glm::vec2 p){
    const auto d=glm::abs(p-glm::vec2(x,z))-glm::vec2(halfX-corner,halfZ-corner);
    return glm::length(glm::max(d,glm::vec2(0)))+glm::min(0.f,glm::max(d.x,d.y))-corner;
}
inline bool Clear(glm::vec2 p){
    constexpr float suit=.39f;
    if(std::abs(p.x-loungeX)<daybedHalf.x+suit){
        if(glm::length(glm::vec2(p.x-loungeX,std::abs(p.y-z)-palmOffset))<.48f+suit)return false;
        for(float centre:loungers){
            const auto d=glm::max(glm::abs(p-glm::vec2(loungeX,centre))-daybedHalf,glm::vec2(0));
            if(glm::dot(d,d)<suit*suit)return false;
        }
    }
    if(p.y<approach-.5f || p.y>z+halfZ+wall+suit || std::abs(p.x-x)>halfX+wall+suit)return true;
    const float lateral=std::abs(p.x-x);
    const glm::vec2 railDistance(lateral-rail,p.y-glm::clamp(p.y,approach,exit));
    if(glm::length(railDistance)<suit+.047f)return false;
    if(lateral<rail && p.y<mouth+1.f)return true;
    const float edge=Edge(p);
    return edge<=-suit || edge>=wall+suit;
}
inline float Height(glm::vec2 p){
    if(p.y<approach || p.y>z+halfZ || std::abs(p.x-x)>halfX)return 0;
    if(std::abs(p.x-x)<=rail && p.y<exit){
        if(p.y<landing)return rise*(1.f+std::floor((p.y-approach)/run));
        if(p.y<mouth)return rim;
        return rim-drop*(1.f+std::floor((p.y-mouth)/run));
    }
    return Edge(p)<0?tile:0;
}
inline float Depth(glm::vec2 p){
    if(p.y<mouth || p.y>z+halfZ || std::abs(p.x-x)>halfX || Edge(p)>0)return 0;
    return glm::max(0.f,water-Height(p));
}
// Keep long strokes and flutter kicks in open water. Approach the
// handrails and the curved returns upright with the boots on the tiles.
inline float Swim(glm::vec2 p){
    if(p.y<exit || p.y>z+halfZ || std::abs(p.x-x)>halfX)return 0;
    return glm::smoothstep(.64f,1.26f,glm::min(-Edge(p),p.y-exit));
}
}
