#pragma once
#include "MammalRig.h"
#include "Wildlife.h"
#include "WildlifeTissue.h"
#include <cstdint>

namespace Hybrid {
// Samples are one-based. Keep all previous infant IDs stable on the wire.
inline constexpr unsigned speciesCount=unsigned(Mammal::Count)+unsigned(Wildlife::KindCount)+3;
inline constexpr unsigned formCount=speciesCount*2;
inline constexpr unsigned babyBoy=61,babyGirl=62,lastForm=babyGirl;
static_assert(formCount+1==babyBoy);
inline constexpr bool Human(unsigned form){return form==babyBoy || form==babyGirl;}

// Local render history for a single animal. The feet or carrier provide
// the orientation, never the camera-relative translation of the mount.
struct Cushion {
    WildlifeTissue::Motion motion{};
    glm::vec3 anchor{};
    float lastGait=0;
    glm::vec4 Advance(unsigned sample,bool adult,const glm::mat3& mount,const glm::mat4& body,
                      float gait,double time){
        const bool land=sample<Mammal::Count;
        const float centre=land?(adult?.143f:.095f):(adult?.136f:.092f);
        const auto axes=mount/glm::length(mount[1]);
        const auto point=axes*glm::vec3(body*glm::vec4(0,centre,0,1));
        const float dt=float(time-motion.last);
        const glm::mat3 orientation=axes*glm::mat3(body);
        if(motion.sampled && dt>=0 && dt<.001f)
            return {glm::transpose(orientation)*motion.spring.offset,centre};
        const auto delta=point-anchor;
        const bool reset=!motion.sampled || !(dt>0 && dt<=.16f) || glm::dot(delta,delta)>.01f;
        if(reset)motion={};
        // CompanionActions advances the gait by nine radians per metre.
        // Resolve the wrap before filtering uneven network samples.
        glm::vec3 speed{};
        if(!reset){
            const float stride=std::remainder(gait-lastGait,glm::two_pi<float>());
            const float travel=gait>0 && lastGait>0?glm::clamp(stride/(9.f*dt),0.f,9.f):0.f;
            speed=glm::mix(motion.previous,delta/dt+axes[2]*travel,1.f-std::exp(-32.f*dt));
        }
        anchor=point;
        lastGait=gait;
        const float softness=land?WildlifeTissue::Softness(Mammal::Species(sample)):
            sample==unsigned(Mammal::Count)+unsigned(Wildlife::Dolphin)?.54f:.30f;
        const auto offset=motion.Advance(time,speed,softness,(adult?.006f:.005f)*softness);
        return {glm::transpose(orientation)*offset,centre};
    }
};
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
