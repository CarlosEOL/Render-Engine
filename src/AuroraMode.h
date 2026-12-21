#pragma once

enum class AuroraMode { Off, Half, Full, Randomized, Live };

struct AuroraSettings {
    AuroraMode mode=AuroraMode::Randomized;
    float liveKp=-1.f; // A missing observation is distinct from a quiet Kp of zero.

    bool Simulated(bool earth)const{
        return mode==AuroraMode::Randomized || (mode==AuroraMode::Live && !earth);
    }
    bool operator==(const AuroraSettings&)const=default;
};
