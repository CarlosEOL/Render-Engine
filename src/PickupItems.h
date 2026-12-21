#pragma once
#include <array>
#include <cstdint>
#include <utility>

// Keep the original vehicle, crate and barrel IDs stable on the wire.
namespace PickupMesh {
enum class Kind { Crew, Science, Command, Quartz, Copper, Amethyst, Pulse, Arc, Miner, Sheath, Heritage, Night, Ridge, Vector,
    Rod, Rapier, Longsword, Spear, Axe, Stick, Novelty, Gloves, Wraps, Butterfly, Stunner, Foam,
    Prism, Nova, Echo, Shock, Cling, Flash, PrismCell, NovaCell, EchoCell,
    Flute, Strawberry, Macaron, Chocolate, Orange, Cola, Lime, DippedBerry,
    Tea, Praline, TrayMacaron, Water, Ration, HotMeal, Electrolyte, Catalogue,
    Beer, Wine, Whiskey, Morphine, Coagulant, TraumaGel, Antidote, Stimulant, Count };
inline constexpr int first=8, end=first+int(Kind::Count);
inline constexpr bool IsItem(int model){return model>=first && model<end;}
inline constexpr int Id(Kind k){return first+int(k);}
inline constexpr bool Medicine(int id){return id>=Id(Kind::Morphine) && id<=Id(Kind::Stimulant);}
inline constexpr bool Provision(int id){
    return (id>=Id(Kind::Flute) && id<=Id(Kind::Electrolyte)) || (id>=Id(Kind::Beer) && id<=Id(Kind::Stimulant));
}
// Relative strengths for the fictional crew impairment meter.
inline constexpr double AlcoholUnits(int id){
    return id==Id(Kind::Beer)?.6:id==Id(Kind::Flute)?1.:id==Id(Kind::Wine)?1.25:id==Id(Kind::Whiskey)?1.85:0.;
}
inline constexpr bool Catalogue(int id){return id==Id(Kind::Catalogue);}
inline constexpr bool Drink(int id){
    return AlcoholUnits(id)>0 || (id>=Id(Kind::Orange) && id<=Id(Kind::Lime)) ||
           id==Id(Kind::Tea) || id==Id(Kind::Water) || id==Id(Kind::Electrolyte);
}
inline constexpr bool Keycard(int id){return id>=first && id<=Id(Kind::Command);}
inline constexpr bool Melee(int id){return id>=Id(Kind::Rod) && id<=Id(Kind::Foam);}
inline constexpr bool Blaster(int id){return id>=Id(Kind::Prism) && id<=Id(Kind::Echo);}
inline constexpr bool Burst(int id){return id>=Id(Kind::Shock) && id<=Id(Kind::Flash);}
inline constexpr bool Magazine(int id){return id>=Id(Kind::PrismCell) && id<=Id(Kind::EchoCell);}
inline constexpr bool Pair(int id){return id==Id(Kind::Gloves) || id==Id(Kind::Wraps);}
inline constexpr int ForSize(int id,bool junior){
    return junior && id==Id(Kind::Novelty)?Id(Kind::Foam):id;
}
inline constexpr std::array<double,int(Kind::Count)> massKg{
    .035,.035,.035,.62,.91,.54,.82,1.45,2.2,.18,1.06,1.21,2.71,2.58,
    0.63,0.92,1.54,1.71,1.34,0.38,0.22,0.45,0.14,0.18,0.44,0.09,
    .85,1.65,2.1,.39,.22,.18,.16,.27,.32,
    .24,.025,.03,.012,.36,.36,.36,.042,.29,.021,.03,.72,.12,.46,.39,.48,
    .42,.56,.35,.089,.13,.18,.092,.085
};
}

// The chest pair uses five bits per slot. The smaller mineral codes only
// need three, leaving the leg pair and the network signature unchanged.
struct SuitInventory {
    static constexpr int count=6;
    static constexpr const char* labels[count]={"Chest","Back","Left hip","Right hip","Left leg","Right leg"};
    static_assert(int(PickupMesh::Kind::Echo)<31);
    static constexpr unsigned Offset(int slot){return slot<2?5*slot:slot<4?10+3*(slot-2):4*slot;}
    static constexpr unsigned Mask(int slot){return slot<2?31u:slot<4?7u:15u;}
    static constexpr int FirstSlot(int model){
        using namespace PickupMesh;
        if(!IsItem(model) || Provision(model) || Catalogue(model))return -1;
        const auto kind=Kind(model-first);
        if(kind<=Kind::Command || kind==Kind::Sheath || Burst(model))return 4;
        return kind<=Kind::Amethyst || Magazine(model)?2:0;
    }
    int Item(int slot)const{
        if(slot<0 || slot>=count || (packed>>24)!=signature)return -1;
        const int code=(packed>>Offset(slot))&Mask(slot);
        // Reuse formerly invalid hip and leg codes. Existing loadouts keep
        // their original values and the replicated inventory stays 32 bits.
        const int model=(slot==2 || slot==3) && code>=1 && code<=3?PickupMesh::Id(PickupMesh::Kind::PrismCell)+code-1:
            slot>=4 && code>=5 && code<=7?PickupMesh::Id(PickupMesh::Kind::Shock)+code-5:PickupMesh::first+code-1;
        return code && FirstSlot(model)==(slot&~1)?model:-1;
    }
    int Available(int model)const{
        const int start=FirstSlot(model);
        if(start<0)return -1;
        return Item(start)<0?start:Item(start+1)<0?start+1:-1;
    }
    bool Move(int from,int to){
        if(from==to || Item(from)<0 || (from&~1)!=(to&~1))return false;
        // Moving between paired mounts also works when both hands are occupied.
        const unsigned shift=Offset(from),other=Offset(to);
        const unsigned difference=((packed>>shift)^(packed>>other))&Mask(from);
        packed^=(difference<<shift)|(difference<<other);
        return true;
    }
    bool Exchange(int slot,int& hand){
        if(slot<0 || slot>=count || (hand!=-1 && FirstSlot(hand)!=(slot&~1)))return false;
        const int prior=Item(slot);
        if(prior==-1 && hand==-1)return false;
        const unsigned code=hand<0?0:PickupMesh::Magazine(hand)?hand-PickupMesh::Id(PickupMesh::Kind::PrismCell)+1:
            PickupMesh::Burst(hand)?hand-PickupMesh::Id(PickupMesh::Kind::Shock)+5:hand-PickupMesh::first+1;
        packed=(signature<<24)|((packed&0xffffffu)&~(Mask(slot)<<Offset(slot)))|(code<<Offset(slot));
        hand=prior;
        return true;
    }
private:
    static constexpr unsigned signature=0xadu;
    std::uint32_t packed=0;
};

// Only equipped gear goes into the replicated mount word. The hand occupies
// index 6 in the inventory UI, followed by the player's private pack.
struct SuitBackpack {
    static constexpr int hand=SuitInventory::count,first=hand+1,count=8,end=first+count;
    using Mods=std::array<std::uint8_t,2>;
    struct Entry {int model=-1;std::uint8_t mods=0;};
    std::array<Entry,count> pockets{};
    static constexpr bool Pocket(int slot){return slot>=first && slot<end;}
    static constexpr bool Accepts(int slot,int model){
        if(Pocket(slot))return model==-1 || PickupMesh::IsItem(model);
        return unsigned(slot)<hand && (model==-1 || SuitInventory::FirstSlot(model)==(slot&~1));
    }
    int Item(const SuitInventory& suit,int slot)const{
        return Pocket(slot)?pockets[slot-first].model:suit.Item(slot);
    }
    int Available(const SuitInventory& suit,int model)const{
        if(!PickupMesh::IsItem(model))return -1;
        const int mount=suit.Available(model);
        if(mount>=0)return mount;
        for(int i=0;i<count;++i)if(pockets[i].model<0)return first+i;
        return -1;
    }
    bool Exchange(SuitInventory& suit,Mods& mods,int slot,Entry& held){
        if(!Accepts(slot,held.model) || (held.model<0 && Item(suit,slot)<0))return false;
        if(Pocket(slot))std::swap(held,pockets[slot-first]);
        else{
            if(!suit.Exchange(slot,held.model))return false;
            if(slot<2)std::swap(held.mods,mods[slot]);
        }
        return true;
    }
    bool Move(SuitInventory& suit,Mods& mods,int from,int to){
        const int source=Item(suit,from),target=Item(suit,to);
        if(from==to || source<0 || !Accepts(to,source) || !Accepts(from,target))return false;
        Entry moving;
        Exchange(suit,mods,from,moving);
        Exchange(suit,mods,to,moving);
        if(target>=0)Exchange(suit,mods,from,moving);
        return true;
    }
};
