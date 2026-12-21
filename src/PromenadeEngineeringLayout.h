#pragma once

namespace Wayfarer::Engineering {
// Coordinates on deck two. The service bays share a pressure shell, but
// their working clearances differ. Keep x signed until choosing a room.
using Rooms::Footprint;
inline constexpr Footprint aft{5.815f,18.766f,5.39f,.188f},forward{5.815f,24.34f,5.39f,.2f},
    outer{8.61f,21.60f,.2f,5.66f},jambA{3.12f,19.65f,.22f,1.58f},
    jambB{3.12f,23.45f,.22f,1.58f},console{4.7f,19.015f,1.91f,.31f},
    bench{6.01f,19.32f,4.29f,.92f},rack{8.06f,22.02f,.9f,3.46f};
inline constexpr glm::vec2 core(6.76f,22.10f);
inline constexpr float radius=1.19f;
inline bool Clear(glm::vec2 p){
    if(p.y<18.30f || p.y>24.82f || glm::abs(p.x)<2.62f)return true;
    const bool drive=p.x>0;
    p.x=glm::abs(p.x);
    for(auto f:{aft,forward,outer,jambA,jambB})if(f.blocks(p))return false;
    if(drive)return !console.blocks(p) && glm::distance(p,core)>=radius+.35f;
    return !bench.blocks(p) && !rack.blocks(p);
}
}
