#pragma once
#include "Appearance.h"

// Editable starting silhouettes. No body preset ID is saved or transmitted.
// The values are the same nine sliders exposed by the appearance editor.
namespace BodyPresets {
inline constexpr const wchar_t* names[]={
    L"Neutral",L"Ectomorph",L"Mesomorph",L"Endomorph",L"Defined",L"Athletic",L"Broad",L"Fuller"
};
inline constexpr int count=int(std::size(names));
using Shape=std::array<std::uint8_t,Appearance::Abdomen-Appearance::Muscle+1>;
// Muscle, fat, chest, breast, shoulders, hips, thighs, calves, abdomen.
inline constexpr Shape man[]={
    {50,50,50,50,50,50,50,50,50},
    {33,23,28,38,29,31,29,30,30},
    {76,39,73,50,78,51,68,65,40},
    {52,73,62,58,63,70,65,61,72},
    {91,19,78,55,81,41,78,76,23},
    {64,28,54,46,59,46,63,59,29},
    {69,57,79,54,91,59,59,51,54},
    {46,88,67,66,56,78,75,64,87}
};
inline constexpr Shape woman[]={
    {50,50,50,50,50,50,50,50,50},
    {33,25,32,33,31,35,30,30,27},
    {75,42,61,48,69,60,74,64,39},
    {51,71,57,66,54,76,69,57,66},
    {89,22,72,43,78,49,77,72,26},
    {64,32,51,44,54,57,67,60,28},
    {69,55,77,56,87,61,61,53,50},
    {46,88,65,73,55,87,80,65,82}
};
static_assert(std::size(man)==count && std::size(woman)==count && std::tuple_size_v<Shape> == 9);
inline constexpr void Apply(Appearance::Look& look,bool female,int index){
    if(index<0 || index>=count)return;
    const auto& values=female?woman[index]:man[index];
    for(unsigned i=0;i<values.size();++i)look.values[Appearance::Muscle+i]=values[i];
}
inline constexpr int Find(const Appearance::Look& look,bool female){
    Shape values{};
    for(unsigned i=0;i<values.size();++i)values[i]=look.values[Appearance::Muscle+i];
    for(int i=0;i<count;++i)if(values==(female?woman[i]:man[i]))return i;
    return -1;
}
}
