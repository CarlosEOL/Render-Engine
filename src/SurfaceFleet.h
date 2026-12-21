#pragma once
#include "SurveyRovers.h"
#include "SurfaceBikes.h"
#include "UtilityVehicles.h"
#include "SurfaceProps.h"
#include "PickupCollectibles.h"
#include "FleetArt.h"
#include "PickupEquipment.h"
#include "DisplayProps.h"
#include "MeleeProps.h"
#include "Provisions.h"
#include "ChangingPod.h"
#include "FormulaCars.h"
#include "LoungeModels.h"
#include "SharedProp.h"
#include <array>

namespace Fleet {
inline void CompanionRack(Builder& b,int model){
    const V base=VehicleSeats::PodBase(model),rim(.226f,.29f,.335f),pad(.042f,.082f,.106f);
    b.box(base+V(0,.003f,0),{.174f,.018f,.16f},rim,Metal,.012f);
    b.box(base+V(0,.026f,0),{.158f,.008f,.148f},pad,Fabric,.006f);
    for(float s:{-1.f,1.f}){
        if(model==5){
            // The Scout's stereo camera and dish occupy the central deck.
            const V lug=base+V(s*.129f,-.029f,-.108f);
            b.beam(lug,lug+V(0,0,.442f),.016f,.018f,rim,Metal);
            b.beam(lug,lug+V(0,-.212f,.331f),.012f,.011f,rim,Metal);
        }
        for(float t:{-1.f,1.f}){
            const V post=base+V(s*.17f,0,t*.154f);
            b.tube(post,post+V(0,.123f,0),.009f,rim);
            if(b.detail)b.tube(post+V(0,.103f,0),post+V(0,.12f,0),.011f,V(.06f,.82f,1.f),Light);
        }
        const V rail=base+V(s*.17f,.122f,0);
        b.tube(rail-V(0,0,.154f),rail+V(0,0,.154f),.009f,rim);
        b.box(base+V(0,.093f,s*.161f),{.171f,.014f,.008f},V(.96f,.253f,.04f),Fabric,.004f);
        b.box(base+V(0,.093f,s*.17f),{.028f,.02f,.008f},pad,Metal,.004f);
    }
}
template<int model,void (*body)(Builder&)>
inline void WithRack(Builder& b){
    body(b);
    CompanionRack(b,model);
}
enum class Kind { Vehicle, Prop, Station };
struct Vehicle {
    const char* label;
    V halfSize;
    void (*generate)(Builder&);
    const char* tags="";
    Kind kind=Kind::Vehicle;
    V companionMount{}; // Centre of the suit pod on the seat or cargo rack, in metres.
};
inline void ShipBook(Builder& b){
    constexpr float board=ShipCatalogue::board;
    const float h=.5f*ShipCatalogue::Thickness();
    const V navy(.019f,.074f,.117f),gold(.89f,.61f,.21f),ivory(.95f,.89f,.72f),sea(.034f,.52f,.53f);
    const V up(0,1,0),z(0,0,1);
    b.box({0,0,0},{.106f,h-board,.140f},ivory,Matte);
    for(float side:{-1.f,1.f})
        b.box({0,side*(h-board*.5f),0},{.11f,board*.5f,.145f},navy,Leather,.0012f);
    b.box({-.106f,0,0},{.004f,h,.145f},navy,Leather,.002f);
    const V cover(.004f,h,0);
    b.tube(cover,cover+.00026f*up,.044f,sea,Paint,b.detail?48:12);
    if(!b.detail)return;
    for(float side:{-1.f,1.f}){
        b.box({side*.097f,h,.133f*side},{.001f,.00015f,.001f},gold,Polished);
        b.box({side*.097f,h,0},{.0007f,.00018f,.133f},gold,Polished);
        b.box({0,h,.133f*side},{.097f,.00018f,.0007f},gold,Polished);
        for(float d:{.093f,.099f,.126f})
            b.box({-.106f,0,side*d},{.0043f,h+.00024f,.0012f},gold,Polished,.0005f);
    }
    V previous;
    for(int i=0;i<=64;++i){
        const auto q=Builder::circle(i,64);
        const auto p=cover+V(.073f*q.x,.00047f,.029f*q.x+.012f*q.y);
        if(i)b.tube(previous,p,.00045f,gold,Polished,5);
        previous=p;
    }
    // A delta silhouette crossing a foil orbit and a ribbon at the foot.
    const V nose=cover+V(0,.0008f,.037f),tail=cover+V(0,.0008f,-.011f);
    for(float sign:{-1.f,1.f}){
        const V wing=cover+V(sign*.026f,.0008f,-.025f);
        b.tri(nose,sign>0?wing:tail,sign>0?tail:wing,ivory,Paint);
    }
    b.box(cover-.086f*z,{.053f,.00023f,.0025f},gold,Polished);
    b.box(cover-.096f*z,{.031f,.00023f,.0008f},ivory,Matte);
    b.box({.076f,0,-.142f},{.006f,.00025f,.003f},sea,Fabric);
}
template<PickupMesh::Kind kind>
inline Vehicle Pickup(const char* label,const char* tags){
    return {label,PickupMesh::mount(kind).half,[](Builder& b){
        const auto start=b.vertices.size();
        // The baked fleet predates the energy props and has no entries for them.
        if constexpr(kind==PickupMesh::Kind::Catalogue)ShipBook(b);
        else if constexpr(PickupMesh::Provision(PickupMesh::Id(kind)))PickupMesh::AppendProvision(b,kind);
        else if constexpr(kind>=PickupMesh::Kind::Prism)PickupMesh::Energy::Append(b,kind);
        else if(!b.detail || !FleetArt::Append(b.vertices,2+int(kind))){
            if constexpr(kind>=PickupMesh::Kind::Rod)PickupMesh::MeleeArt::Append(b,kind);
            else if constexpr(kind>=PickupMesh::Kind::Heritage)
                PickupMesh::Wardrobe::Append(b,kind,PickupMesh::Wardrobe::Default(kind));
            else if constexpr(kind<PickupMesh::Kind::Pulse)PickupMesh::AppendCollectible(b.vertices,kind,b.detail);
            else PickupMesh::AppendEquipment(b.vertices,kind,b.detail);
        }
        const auto binding=PickupMesh::mount(kind);
        const auto rotation=binding.rest();
        for(size_t i=start;i<b.vertices.size();++i){
            auto& v=b.vertices[i];
            v.position=rotation*v.position+binding.origin;
            v.normal=rotation*v.normal;
        }
    },tags,Kind::Prop};
}
inline const std::array<Vehicle,firstGame+gameCount> models{{
    {"Meridian expedition rover",{1.60f,1.875f,2.79f},WithRack<0,Meridian>,"vehicle rover expedition exploration transport truck",Kind::Vehicle,VehicleSeats::CompanionMount(0)},
    {"Pioneer survey rover",{1.16f,1.23f,1.82f},WithRack<1,Pioneer>,"vehicle rover scout survey science buggy",Kind::Vehicle,VehicleSeats::CompanionMount(1)},
    {"Kestrel trail bike",{.52f,.765f,1.37f},WithRack<2,Kestrel>,"vehicle bike motorbike motorcycle trail wheels",Kind::Vehicle,VehicleSeats::CompanionMount(2)},
    {"Flux speeder",{.9f,.67f,1.8f},WithRack<3,Flux>,"vehicle bike speeder hoverbike hover transport",Kind::Vehicle,VehicleSeats::CompanionMount(3)},
    {"Atlas cargo crawler",{1.69f,1.52f,3.15f},WithRack<4,Atlas>,"vehicle crawler tracked cargo hauler freight truck",Kind::Vehicle,VehicleSeats::CompanionMount(4)},
    {"Scout sampling robot",{.85f,.975f,1.475f},WithRack<5,Scout>,"vehicle scout robot rover sampling science drone",Kind::Vehicle,VehicleSeats::CompanionMount(5)},
    {"Cargo crate",{.63f,.43f,.46f},CargoCrate,"prop crate box cargo freight storage container",Kind::Prop},
    {"Storage barrel",{.33f,.47f,.33f},StorageBarrel,"prop barrel drum storage tank container canister",Kind::Prop},
    Pickup<PickupMesh::Kind::Crew>("Crew keycard","pickup access card blue"),
    Pickup<PickupMesh::Kind::Science>("Science keycard","pickup access card green"),
    Pickup<PickupMesh::Kind::Command>("Command keycard","pickup access card orange"),
    Pickup<PickupMesh::Kind::Quartz>("Quartz cluster","pickup mineral crystal sample"),
    Pickup<PickupMesh::Kind::Copper>("Native copper","pickup mineral ore sample"),
    Pickup<PickupMesh::Kind::Amethyst>("Amethyst cluster","pickup mineral crystal sample"),
    Pickup<PickupMesh::Kind::Pulse>("Pulse","pickup sci-fi weapon prop"),
    Pickup<PickupMesh::Kind::Arc>("Arc","pickup sci-fi weapon prop"),
    Pickup<PickupMesh::Kind::Miner>("Mining laser gun","pickup tool miner prop"),
    Pickup<PickupMesh::Kind::Sheath>("Sheathed utility knife","pickup tool case leg compact prop"),
    Pickup<PickupMesh::Kind::Heritage>("1911 Heritage","pickup classic original pistol m1911 1911 heritage cosmetic rail"),
    Pickup<PickupMesh::Kind::Night>("1911 Nightfall","pickup tactical pistol m1911 1911 nightfall optics flashlight"),
    Pickup<PickupMesh::Kind::Ridge>("Ridge rifle","pickup rifle ridge sport cosmetic rail"),
    Pickup<PickupMesh::Kind::Vector>("Vector rifle","pickup rifle vector tactical dual optics laser light"),
    Pickup<PickupMesh::Kind::Rod>("Stun rod","pickup melee stun rod baton electric"),
    Pickup<PickupMesh::Kind::Rapier>("Rapier","pickup melee rapier fencing sword"),
    Pickup<PickupMesh::Kind::Longsword>("Medieval longsword","pickup melee medieval longsword steel"),
    Pickup<PickupMesh::Kind::Spear>("Spear","pickup melee spear polearm"),
    Pickup<PickupMesh::Kind::Axe>("Iron axe","pickup melee iron axe hatchet"),
    Pickup<PickupMesh::Kind::Stick>("Wooden stick","pickup melee wooden stick branch wood"),
    Pickup<PickupMesh::Kind::Novelty>("Pink novelty - 7 in","pickup melee pink novelty dildo 7 inch"),
    Pickup<PickupMesh::Kind::Gloves>("Boxing gloves","pickup melee boxing gloves padded"),
    Pickup<PickupMesh::Kind::Wraps>("Boxing wraps","pickup melee boxing wraps tape"),
    Pickup<PickupMesh::Kind::Butterfly>("Butterfly knife","pickup melee butterfly knife skins balisong"),
    Pickup<PickupMesh::Kind::Stunner>("Stun gun","pickup melee stun gun electric"),
    Pickup<PickupMesh::Kind::Foam>("Pink foam baton","pickup melee pink foam baton toy"),
    Pickup<PickupMesh::Kind::Prism>("Prism pistol","pickup sci-fi blaster energy cyan"),
    Pickup<PickupMesh::Kind::Nova>("Nova carbine","pickup sci-fi blaster energy amber"),
    Pickup<PickupMesh::Kind::Echo>("Echo cannon","pickup sci-fi blaster energy violet"),
    Pickup<PickupMesh::Kind::Shock>("Shock charge","pickup c4 c-4 shockwave burst"),
    Pickup<PickupMesh::Kind::Cling>("Cling sticky bomb","pickup sticky burst"),
    Pickup<PickupMesh::Kind::Flash>("Flashbang","pickup flash bang burst"),
    Pickup<PickupMesh::Kind::PrismCell>("Prism magazine","pickup energy cell ammo cyan"),
    Pickup<PickupMesh::Kind::NovaCell>("Nova magazine","pickup energy cell ammo amber"),
    Pickup<PickupMesh::Kind::EchoCell>("Echo magazine","pickup energy cell ammo violet"),
    Pickup<PickupMesh::Kind::Flute>("Champagne flute","pickup drink sparkling wine alcohol"),
    Pickup<PickupMesh::Kind::Strawberry>("Fresh strawberry","pickup food fruit berry snack"),
    Pickup<PickupMesh::Kind::Macaron>("Pistachio macaron","pickup food green pastry snack"),
    Pickup<PickupMesh::Kind::Chocolate>("Chocolate square","pickup food cocoa sweet snack"),
    Pickup<PickupMesh::Kind::Orange>("Orange soda","pickup drink can citrus fizz"),
    Pickup<PickupMesh::Kind::Cola>("Cola","pickup drink can soda"),
    Pickup<PickupMesh::Kind::Lime>("Lime soda","pickup drink can citrus fizz"),
    Pickup<PickupMesh::Kind::DippedBerry>("Chocolate-dipped strawberry","pickup food fruit berry skewer fountain"),
    Pickup<PickupMesh::Kind::Tea>("Cup of tea","pickup drink hot teacup"),
    Pickup<PickupMesh::Kind::Praline>("Chocolate praline","pickup food cocoa confection"),
    Pickup<PickupMesh::Kind::TrayMacaron>("Pink macaron","pickup food pastry tea tray"),
    Pickup<PickupMesh::Kind::Water>("Water flask","pickup drink bottle hydration"),
    Pickup<PickupMesh::Kind::Ration>("Ration pack","pickup food bar provisions"),
    Pickup<PickupMesh::Kind::HotMeal>("Hot meal","pickup food station stew bowl"),
    Pickup<PickupMesh::Kind::Electrolyte>("Electrolyte drink","pickup drink station sports bottle"),
    Pickup<PickupMesh::Kind::Catalogue>("Ship catalogue","pickup book catalog catalogue ship fleet guide manual photos"),
    Pickup<PickupMesh::Kind::Beer>("Beer","pickup drink beer alcohol lager can"),
    Pickup<PickupMesh::Kind::Wine>("Red wine","pickup drink wine alcohol bottle"),
    Pickup<PickupMesh::Kind::Whiskey>("Whiskey","pickup drink whiskey whisky alcohol spirits tumbler"),
    Pickup<PickupMesh::Kind::Morphine>("Morphine","pickup medicine medical medkit morphine pain relief"),
    Pickup<PickupMesh::Kind::Coagulant>("Coagulant","pickup medicine medical medkit coagulant bleeding"),
    Pickup<PickupMesh::Kind::TraumaGel>("Trauma gel","pickup medicine medical medkit trauma gel wounds"),
    Pickup<PickupMesh::Kind::Antidote>("Antidote","pickup medicine medical medkit antidote toxicity"),
    Pickup<PickupMesh::Kind::Stimulant>("Stimulant","pickup medicine medical medkit stimulant fatigue"),
    {"Changing pod",{1.255f,1.393f,1.21f},ChangingPod,"player model change wardrobe suit astronaut station prop",Kind::Station},
    {"Veloce F1-01",{1.05f,.55f,2.61f},FormulaCar<0>,"vehicle car race racing f1 formula 1 one open wheel veloce red"},
    {"Kestrel F1-R",{1.05f,.55f,2.61f},FormulaCar<1>,"vehicle car race racing f1 formula 1 one open wheel kestrel green"},
    {"Aster F1-X",{1.05f,.55f,2.66f},FormulaCar<2>,"vehicle car race racing f1 formula 1 one open wheel aster blue"},
    {"Blackjack Table",{1.04f,.519f,.63f},GameModel<0>,"casino black jack blackjack tables 21 card game multiplayer prop",Kind::Station},
    {"Poker Table",{1.04f,.519f,.63f},GameModel<1>,"casino poker tables five card draw game multiplayer prop",Kind::Station},
    {"Slot Machine",{.475f,1.027f,.39f},GameModel<2>,"casino slots slot machines reels spin game multiplayer prop",Kind::Station}
}};

// Render-thread catalog. Built-in indices stay stable across sessions.
inline SharedProp::Catalog shared;
inline std::array<Vehicle,SharedProp::limit> imported{};
inline void SetShared(const SharedProp::Catalog& assets){
    shared=assets;
    imported={};
    for(size_t i=0;i<shared.size();++i){
        const auto& model=*shared[i];
        imported[i]={model.name.c_str(),SharedProp::Half(model),nullptr,"prop custom shared imported",Kind::Prop};
    }
}
inline const SharedProp::Model* Shared(int id){
    return SharedProp::IsId(id) && size_t(id-SharedProp::first)<shared.size()?shared[id-SharedProp::first].get():nullptr;
}
inline bool Known(int id){return unsigned(id)<models.size() || Shared(id);}
inline const Vehicle& Get(int id){
    return SharedProp::IsId(id)?imported.at(id-SharedProp::first):models.at(id);
}
inline bool Portable(int id){
    const auto* prop=Shared(id);
    return prop?SharedProp::Portable(prop->handling):PickupMesh::IsItem(id);
}
inline bool Fixed(int id){
    if(Game(id))return true;
    const auto* prop=Shared(id);
    return prop && prop->handling==SharedProp::Handling::Static;
}
inline double SharedMassKg(int id){
    const auto half=Get(id).halfSize;
    return std::clamp(8.*half.x*half.y*half.z*50.,.05,Portable(id)?15.:2500.);
}
}
