#pragma once
#include "Appearance.h"

// Presets write ordinary sliders. Preserve the user's complexion, makeup,
// hair, expression details and other settings when comparing silhouettes.
namespace FacePresets {
inline constexpr Appearance::Field fields[]={
    Appearance::Face,Appearance::Cheekbones,Appearance::Bridge,Appearance::NoseShape,
    Appearance::EyeShape,Appearance::EyeSpacing,Appearance::Jaw
};
struct Shape {
    const char* name;
    std::array<std::uint8_t,std::size(fields)> values;
};
inline constexpr Shape shapes[]={
    {"Balanced",   {50,50,50,50,50,50,50}},
    {"High bridge",{35,44,85,27,33,48,43}},
    {"High cheeks",{54,89,28,47,82,57,44}},
    {"Strong jaw", {74,61,35,77,32,53,86}},
    {"Soft oval",  {29,39,46,52,79,45,21}},
    {"Angular",    {70,80,76,42,21,46,68}},
    {"Heart",      {23,78,46,35,65,64,27}},
    {"Round",      {69,38,31,65,83,56,22}},
    {"Diamond",    {44,93,57,60,29,61,52}},
    {"Broad",      {84,58,40,87,51,72,59}},
    {"Long oval",  {21,48,67,58,46,36,75}},
    {"Sculpted",   {36,68,53,31,88,49,46}}
};
inline constexpr int count=int(std::size(shapes));
inline void Apply(Appearance::Look& look,int index){
    if(index<0 || index>=count)return;
    for(size_t i=0;i<std::size(fields);++i)look[fields[i]]=shapes[index].values[i];
}
inline int Find(const Appearance::Look& look){
    for(int index=0;index<count;++index){
        size_t i=0;
        while(i<std::size(fields) && look[fields[i]]==shapes[index].values[i])++i;
        if(i==std::size(fields))return index;
    }
    return -1;
}
}
