#pragma once
#include "MammalRig.h"
#include "Wildlife.h"
#include <cstdint>

namespace Hybrid {
// Samples are one-based. Keep all previous infant IDs stable on the wire.
inline constexpr unsigned speciesCount=unsigned(Mammal::Count)+unsigned(Wildlife::KindCount)+3;
inline constexpr unsigned formCount=speciesCount*2;
inline constexpr unsigned babyBoy=61,babyGirl=62,lastForm=babyGirl;
static_assert(formCount+1==babyBoy);
inline constexpr bool Human(unsigned form){return form==babyBoy || form==babyGirl;}
inline constexpr double hatchSeconds=60.,adultSeconds=1800.;
inline const char* Name(unsigned sample){
    static constexpr const char* wild[]={"Silver fish","Shark","Dolphin","Sea turtle","Blue tang",
        "Clownfish","Pennant fish","Gull","Swallow","Goose"};
    static_assert(sizeof(wild)/sizeof(*wild)+Mammal::Count==speciesCount);
    if(Human(sample))return sample==babyBoy?"Baby boy":"Baby girl";
    if(!sample || sample>formCount)return "Unknown";
    if(sample>speciesCount)sample-=speciesCount;
    return sample<=Mammal::Count?Mammal::breeds[sample-1].name:wild[sample-1-Mammal::Count];
}

struct Companion {
    std::uint8_t species=0;
    bool clockPending=false;
    double readyAt=0,age=0,lastClock=0;
    bool Adult()const{return !Human(species) && age>=adultSeconds;}
    std::uint8_t Riding()const{
        return !species || readyAt>0?0:std::uint8_t(species+(Adult()?speciesCount:0));
    }
    void Adopt(unsigned form){
        if(!form || form>lastForm)return;
        *this={};
        const bool adult=form>speciesCount && form<=formCount;
        species=std::uint8_t(adult?form-speciesCount:form);
        age=adult?adultSeconds:0.;
        clockPending=form<=speciesCount;
    }
    void Start(unsigned sample,double now){
        if(!species && sample && sample<=speciesCount){
            species=std::uint8_t(sample);
            readyAt=now+hatchSeconds;
        }
    }
    // The pod timer is real time. Growth follows positive simulation time,
    // retaining the animal's age across pauses and clock resets.
    bool Advance(double now,double clock){
        if(!species || Human(species) || Adult())return false;
        // Adoption has no hatch event to establish the simulation clock.
        if(clockPending){
            lastClock=clock;
            clockPending=false;
            return false;
        }
        if(readyAt){
            if(now<readyAt)return false;
            readyAt=0;
            lastClock=clock;
            return true;
        }
        age=glm::clamp(age+glm::max(0.,clock-lastClock),0.,adultSeconds);
        lastClock=clock;
        return Adult();
    }
};
}
