#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Fictional environmental ageing. A body follows its own elapsed world time,
// independent of scene changes, wall clock and the active-play medical timers.
namespace CrewRemains {
inline constexpr std::uint8_t awake=0, unconscious=1, fresh=2;
inline float Wear(std::uint8_t state){
    return state<=fresh?0.f:float(state-fresh)/(255-fresh);
}
struct Age {
    double days=0,equivalentDays=0,rate=1;
    static double Rate(double temperature,bool vacuum,bool wet,bool sealed){
        if(vacuum)return .012;
        const double warmth=std::clamp((temperature-20.)/12.,-6.,1.6);
        return std::exp2(warmth)*(sealed?.36:wet?1.25:1.);
    }
    void Advance(double seconds){
        if(!std::isfinite(seconds) || seconds<=0)return;
        days+=seconds/86400.;
        equivalentDays=std::min(90.,equivalentDays+rate*seconds/86400.);
    }
    std::uint8_t Visual()const{
        // Spend more precision on the first days. The last stage persists.
        return std::uint8_t(fresh+std::lround((255-fresh)*std::log1p(equivalentDays)/std::log(91.)));
    }
    const char* Stage()const{
        if(equivalentDays<.5)return "Fresh";
        if(equivalentDays<3)return "Early decay";
        if(equivalentDays<14)return "Active decay";
        if(equivalentDays<45)return "Advanced decay";
        return "Dry remains";
    }
};
}
