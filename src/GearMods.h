#pragma once
#include "PickupView.h"
#include "DisplayProps.h"
#include <array>
#include <cstdint>

namespace GearMods {
using Set=std::uint8_t;
// Stable bit positions are shared with other players. Parts with the
// same socket replace each other and return the previous item to the bag.
struct Part {const char* name;const char* description;int socket;};
inline constexpr Part parts[]={
    {"Aurora fins","Cyan light fins",0},
    {"Nova crest","Amber light fins",0},
    {"Halo projector","Violet hologram",1},
    {"Orbit charm","Miniature ringed planet",2},
    {"Rail","Cosmetic mount",0},
    {"Reflex","Open display",1},
    {"Scope","Magnified display",1},
    {"Dual optic","Twin display",1},
    {"Flashlight","White spotlight",2},
    {"Laser","Red light spot",3},
    {"Carbon","Graphite and steel",0},
    {"Lagoon","Glacial blue",0},
    {"Orchid","Deep magenta",0},
    {"Acid","Lime green",0},
    {"Solar","Warm brass",0},
};
inline constexpr int count=int(std::size(parts));
inline constexpr int rail=4,reflex=5,scope=6,dual=7,light=8,laser=9;
inline constexpr int skinFirst=10;
inline constexpr int butterfly=PickupMesh::Id(PickupMesh::Kind::Butterfly);
static_assert(skinFirst-rail<=6 && count-skinFirst<=8);
// Each item has its own network byte. The art families use disjoint
// parts, so their bit positions can be reused within that byte.
inline constexpr Set Bit(int part){return Set(1u<<(part>=skinFirst?part-skinFirst:part>=rail?part-rail:part));}
inline constexpr int CatalogId(int part){return -100-part;}
inline constexpr int FromCatalog(int id){
    return id<=CatalogId(0) && id>=CatalogId(skinFirst-1)?CatalogId(0)-id:-1;
}
inline constexpr bool Compatible(int model,int part){
    using namespace PickupMesh;
    if(part<0 || part>=count)return false;
    if(model==butterfly)return part>=skinFirst;
    if(part>=skinFirst || !PickupView::Supported(model))return false;
    if(!Wardrobe::Supports(model))return part<rail;
    const Kind kind=Kind(model-first);
    if(part==rail)return !Wardrobe::Modular(kind);
    if(part==dual)return Wardrobe::Long(kind);
    return part>rail;
}
inline constexpr bool Installed(Set mask,int part){
    return part>=0 && part<count && (mask&Bit(part));
}
inline constexpr int SkinIndex(Set mask){
    for(int i=skinFirst;i<count;++i)if(Installed(mask,i))return i-skinFirst;
    return 0;
}
inline constexpr Set Visible(int model,Set mask){
    if(model==butterfly)return Bit(skinFirst+SkinIndex(mask));
    Set visible=0;
    unsigned used=0;
    for(int part=0;part<count;++part){
        if(!Installed(mask,part) || !Compatible(model,part))continue;
        const unsigned socket=1u<<parts[part].socket;
        if(used&socket)continue;
        used|=socket;
        visible|=Bit(part);
    }
    return visible;
}
// The high bits belong to the two independently switchable lights. The
// decorative family has four spare bits and starts with its artwork lit.
inline constexpr Set EffectBit(int part){
    if(part==light)return 0x40;
    if(part==laser)return 0x80;
    return part>=0 && part<rail?Set(0x10u<<part):0;
}
inline constexpr bool Switchable(int model,int part){
    return Compatible(model,part) && EffectBit(part)!=0;
}
inline constexpr bool Enabled(int model,Set mask,int part){
    return Switchable(model,part) && Installed(mask,part) && bool(mask&EffectBit(part))==(part>=rail);
}
inline constexpr Set Normalize(int model,Set raw){
    Set result=Visible(model,raw);
    for(int i=0;i<skinFirst;++i)if(Switchable(model,i) && Installed(result,i))
        result|=raw&EffectBit(i);
    return result;
}
inline constexpr bool ToggleEffect(int model,Set& mask,int part){
    if(!Switchable(model,part) || !Installed(mask,part))return false;
    mask^=EffectBit(part);
    return true;
}
inline constexpr Set Default(int model){
    using namespace PickupMesh;
    if(model==butterfly)return Bit(skinFirst);
    if(!Wardrobe::Supports(model))return 0;
    const auto kit=Wardrobe::Default(Kind(model-first));
    return Set((kit.glass?Bit(rail+kit.glass):0) | (kit.utility&1?Bit(light):0) |
               (kit.utility&2?Bit(laser):0) | (kit.rail?Bit(rail):0));
}
inline constexpr PickupMesh::Wardrobe::Kit Kit(int model,Set mask){
    if(!PickupMesh::Wardrobe::Supports(model))return {};
    mask=Normalize(model,mask);
    return {Installed(mask,dual)?3:Installed(mask,scope)?2:Installed(mask,reflex)?1:0,
            (Installed(mask,light)?1:0)+(Installed(mask,laser)?2:0),Installed(mask,rail),
            (Enabled(model,mask,light)?1:0)+(Enabled(model,mask,laser)?2:0)};
}

struct Bag {
    std::array<unsigned,count> stock{};
    bool operator==(const Bag&)const=default;
    void Return(int model,Set mask){
        if(model==butterfly)return;
        for(int i=0;i<count;++i)if(Compatible(model,i) && Installed(mask,i))++stock[i];
    }
    bool Toggle(int model,Set& mask,int part){
        if(!Compatible(model,part))return false;
        if(model==butterfly){mask=Bit(part);return true;}
        const bool remove=Installed(mask,part);
        if(!remove && stock[part]==0)return false;
        if(part>rail && !remove && Compatible(model,rail) && !Installed(mask,rail)){
            if(!stock[rail])return false;
            --stock[rail];
            mask|=Bit(rail);
        }
        if(part==rail && remove){
            Return(model,mask);
            mask=0;
            return true;
        }
        for(int i=0;i<count;++i){
            if(!Compatible(model,i) || parts[i].socket!=parts[part].socket || !Installed(mask,i))continue;
            ++stock[i];
            mask^=Bit(i);
            mask&=~EffectBit(i);
        }
        if(!remove){
            --stock[part];
            mask|=Bit(part);
        }
        return true;
    }
};
}
