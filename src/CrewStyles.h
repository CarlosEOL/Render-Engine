#pragma once

namespace CrewStyles {
inline constexpr unsigned Count=4;
constexpr unsigned Valid(unsigned value){return value<Count?value:0u;}
inline constexpr const char* names[2][Count]={
    {"Short crop","Side part","Textured curls","Swept back"},
    {"Classic bun","Loose bob","High ponytail","Twin braids"}
};
}
