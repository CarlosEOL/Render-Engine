#pragma once
#include <algorithm>
#include <cmath>

namespace CrewStyles {
inline constexpr unsigned Count=11;
constexpr unsigned Valid(unsigned value){return value<Count?value:0u;}
inline constexpr const char* names[2][Count]={
    {"Short crop","Side part","Textured curls","Swept back",
     "Coil fade","Cornrows","Curtain waves","Textured crest",
     "Side sweep","Nape braid","Feather crop"},
    {"Classic bun","Loose bob","High ponytail","Twin braids",
     "Coil halo","Braided crown","Long waves","Twin puffs",
     "Cascade curls","High pony braid","Wave pixie"}
};

// Shared by the fitted scalp and the roots of the simulated locks. Input
// is the unit direction round the head, with +Z pointing out of the face.
inline float Hairline(bool woman,float x,float z){
    auto rise=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);};
    auto bell=[](float t){return std::exp(-t*t);};
    const float brow=rise((z-.195f)/.51f);
    const float temple=bell((z-.205f)/.119f);
    const float peak=bell((x+.065f)/.25f);
    const float nape=1.681f+.019f*std::abs(x);
    float line=nape+(1.751f-nape)*rise((z+.725f)/.76f);
    line+=brow*((woman?.049f:.055f)-.004f*peak-.003f*x)-(woman?.011f:.014f)*temple;
    const float a=std::atan2(x,z);
    return line+.0011f*std::sin(10*a)+.00058f*std::cos(21*a)+.00034f*std::sin(38*a);
}
}
