#pragma once
#include <array>
#include <algorithm>

namespace WorldClock {
inline constexpr std::array rates{1.,60.,1000.,3600.,86400.,2592000.,31557600.};
inline constexpr int liveLimit=2;
inline constexpr int soloLimit=int(rates.size())-1;
static_assert(rates[liveLimit]==1000.);

inline void RequireRunning(int& rate,bool& playing){
    playing=true;
    rate=std::clamp(rate,0,liveLimit);
}
}
