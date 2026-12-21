#pragma once
#include "PickupItems.h"
#include "SolenneService.h"
#include "CrewHealth.h"

namespace PickupMesh {
// The table service, held pickup and world prop use the same grip and
// serving size. The last two entries come from the hub's food kiosks.
constexpr int ServingIndex(Kind kind){return int(kind)-int(Kind::Flute);}
static_assert(ServingIndex(Kind::HotMeal)==LuxuryMesh::ServingCount);
inline constexpr int calories[]={105,9,95,62,150,145,130,48,5,85,95,0,420,550,80};
static_assert(std::size(calories)==ServingIndex(Kind::Electrolyte)+1);

// The fixed tray indices predate the catalogue and the loose pickups.
inline constexpr double Calories(Kind kind){
    if(kind>=Kind::Flute && kind<=Kind::Electrolyte)return calories[ServingIndex(kind)];
    return kind==Kind::Beer?155:kind==Kind::Wine?126:kind==Kind::Whiskey?98:0;
}

inline bool ApplyMedicine(CrewHealth::State& condition,Kind kind){
    using R=CrewHealth::Remedy;
    switch(kind){
    case Kind::Morphine: return condition.Apply(R::Morphine);
    case Kind::Coagulant: return condition.Apply(R::Coagulant);
    case Kind::TraumaGel: return condition.Apply(R::TraumaGel);
    case Kind::Antidote: return condition.Apply(R::Antidote);
    case Kind::Stimulant: return condition.Apply(R::Stimulant);
    default: return false;
    }
}

inline void AppendMedicine(Fleet::Builder& b,Kind kind){
    using V=glm::vec3;
    // Long sealed cartridges, a low gel jar and two colour-coded vials.
    const bool slim=kind==Kind::Morphine || kind==Kind::Stimulant;
    const bool jar=kind==Kind::TraumaGel;
    const V dark(.036f,.054f,.083f),shell(.84f,.91f,.94f);
    const V band=kind==Kind::Morphine?V(.47f,.19f,.86f):kind==Kind::Coagulant?V(.80f,.035f,.09f):
        kind==Kind::Antidote?V(.055f,.56f,.24f):jar?V(.02f,.49f,.73f):V(.99f,.40f,.04f);
    const float h=slim?.071f:jar?.038f:.051f,r=slim?.020f:jar?.037f:.029f;
    LuxuryMesh::ServingProfile(b,{},Fleet::Paint,{
        {-h,0,dark},{-h,r*.78f,dark},{-h+.003f,r*.92f,dark},{-h+.008f,r,dark},
        {-h+.010f,r,band},{-h+.015f,r,band},{-h+.016f,r,shell},
        {h*.38f,r,shell},{h*.40f,r,band},{h*.50f,r,band},{h*.54f,r,dark},
        {h*.61f,jar?r:r*.83f,dark},{h*.65f,r,dark},{h*.69f,r,band},
        {h-.004f,r,band},{h,r*.88f,band},{h,0,band}});
    if(!b.detail)return;
    for(float s:{-1.f,1.f}){
        const V p(0,-.003f,s*r);
        b.box(p,{.003f,.011f,.0011f},band);
        b.box(p,{.011f,.003f,.001f},band);
    }
    for(int i=0;i<12;++i){
        const auto v=Fleet::Builder::circle(i,12);
        b.box({v.x*r,.80f*h,v.y*r},{.0013f,.073f*h,.0013f},band*.64f);
    }
    b.tube({0,h,0},{0,h+.0008f,0},r*.55f,shell,Fleet::Paint,16);
}

inline void AppendSpirits(Fleet::Builder& b,Kind kind){
    using V=glm::vec3;
    const V gold(.93f,.56f,.13f),ivory(.98f,.87f,.62f),silver(.68f,.73f,.77f);
    if(kind==Kind::Beer){
        const V green(.023f,.22f,.154f);
        LuxuryMesh::ServingProfile(b,{},Fleet::Metal,{
            {-.078f,0,silver},{-.078f,.026f,silver},{-.074f,.031f,silver},{-.070f,.034f,green},
            {-.059f,.034f,green},{-.057f,.034f,gold},{-.051f,.034f,gold},{-.049f,.034f,green},
            {.033f,.034f,green},{.038f,.034f,ivory},{.049f,.034f,ivory},{.051f,.034f,gold},
            {.064f,.034f,gold},{.071f,.029f,silver},{.076f,.029f,silver},{.076f,0,silver}});
        if(b.detail){
            b.box({0,.077f,0},{.006f,.001f,.012f},V(.25f),Fleet::Metal);
            for(float s:{-1.f,1.f})for(int i=-1;i<=1;++i)
                b.box({.008f*i,0,.034f*s},{.002f,i?.012f:.022f,.0012f},gold,Fleet::Paint);
        }
    }else if(kind==Kind::Wine){
        const V glass(.081f,.014f,.034f),wax(.41f,.016f,.046f);
        LuxuryMesh::ServingProfile(b,{},Fleet::Polished,{
            {-.085f,0,glass},{-.085f,.033f,glass},{-.081f,.039f,glass},{-.075f,.040f,glass},
            {-.052f,.040f,glass},{-.050f,.040f,gold},{-.048f,.040f,ivory},{.016f,.040f,ivory},
            {.019f,.040f,gold},{.021f,.040f,glass},{.049f,.040f,glass},{.062f,.038f,glass},
            {.076f,.031f,glass},{.085f,.018f,glass},{.094f,.014f,glass},{.106f,.014f,glass},
            {.108f,.015f,wax},{.120f,.015f,wax},{.122f,.017f,gold},{.126f,.017f,gold},
            {.128f,.016f,wax},{.131f,.016f,wax},{.131f,0,wax}});
        if(b.detail)for(float s:{-1.f,1.f}){
            b.tube({0,-.010f,s*.037f},{0,-.010f,s*.041f},.013f,wax,Fleet::Paint,18);
            b.box({0,-.032f,s*.040f},{.012f,.0014f,.001f},glass);
        }
    }else{
        const V amber(.74f,.23f,.034f),crystal(.58f,.67f,.75f);
        LuxuryMesh::ServingProfile(b,{},Fleet::Polished,{
            {-.054f,0,crystal},{-.054f,.034f,crystal},{-.049f,.039f,crystal},{-.035f,.039f,crystal},
            {-.032f,.039f,amber},{.017f,.043f,amber},{.019f,.043f,crystal},{.050f,.044f,crystal},
            {.054f,.044f,ivory},{.054f,.041f,ivory},{.051f,.041f,crystal},
            {.019f,.040f,crystal},{.016f,.039f,amber},{.016f,0,amber}});
        if(b.detail)for(float s:{-1.f,1.f})
            b.box({s*.015f,.019f,.008f*s},{.012f,.009f,.012f},crystal,Fleet::Polished,.003f);
    }
}

inline void AppendProvision(Fleet::Builder& b,Kind kind){
    using V=glm::vec3;
    const V cream(.97f,.87f,.67f),teal(.02f,.32f,.38f),amber(.98f,.38f,.04f);
    if(Medicine(Id(kind)))AppendMedicine(b,kind);
    else if(kind>=Kind::Beer && kind<=Kind::Whiskey)AppendSpirits(b,kind);
    else if(kind==Kind::Electrolyte){
        LuxuryMesh::ServingProfile(b,{},Fleet::Paint,{
            {-.068f,0,teal},{-.068f,.029f,teal},{-.062f,.034f,teal},
            {-.043f,.034f,teal},{-.04f,.034f,cream},{-.026f,.032f,cream},
            {-.024f,.032f,amber},{-.018f,.032f,amber},{-.016f,.032f,cream},
            {.021f,.034f,cream},{.024f,.034f,teal},{.035f,.034f,teal},
            {.051f,.016f,teal},{.055f,.016f,teal},{.056f,.018f,amber},
            {.067f,.018f,amber},{.069f,.016f,amber},{.069f,0,amber}});
        if(b.detail)for(float side:{-1.f,1.f}){
            b.box({0,.003f,side*.033f},{.004f,.013f,.001f},teal);
            b.box({0,.003f,side*.033f},{.013f,.004f,.0011f},teal);
        }
    }else if(kind==Kind::HotMeal){
        const V stew(.61f,.15f,.027f);
        LuxuryMesh::ServingProfile(b,{},Fleet::Paint,{
            {-.043f,0,teal},{-.043f,.054f,teal},{-.036f,.06f,teal},
            {-.017f,.073f,teal},{-.012f,.076f,cream},{.018f,.086f,cream},
            {.023f,.088f,teal},{.03f,.092f,teal},{.033f,.091f,teal},
            {.033f,.087f,cream},{.026f,.083f,cream},{.023f,.081f,stew},{.023f,0,stew}});
        if(b.detail)for(int i=0;i<18;++i){
            const auto p=Fleet::Builder::circle(i*7,18);
            const float r=.013f+.003f*i;
            b.box({p.x*r,.026f,p.y*r},{.009f,.008f,.008f},
                  i%3==0?cream:i%3==1?amber:V(.21f,.45f,.035f),Fleet::Matte,.004f);
        }
    }else LuxuryMesh::Serve(b,{},ServingIndex(kind));
}
}
