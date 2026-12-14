#pragma once
#include <array>
#include <cstdint>

// Keep the original vehicle, crate and barrel IDs stable on the wire.
namespace PickupMesh {
enum class Kind { Crew, Science, Command, Quartz, Copper, Amethyst, Pulse, Arc, Miner, Sheath, Heritage, Night, Ridge, Vector,
    Rod, Rapier, Longsword, Spear, Axe, Stick, Novelty, Gloves, Wraps, Butterfly, Stunner, Foam, Count };
inline constexpr int first=8, end=first+int(Kind::Count);
inline constexpr bool IsItem(int model){return model>=first && model<end;}
inline constexpr int Id(Kind k){return first+int(k);}
inline constexpr bool Keycard(int id){return id>=first && id<=Id(Kind::Command);}
inline constexpr bool Melee(int id){return id>=Id(Kind::Rod) && IsItem(id);}
inline constexpr bool Pair(int id){return id==Id(Kind::Gloves) || id==Id(Kind::Wraps);}
inline constexpr int ForSize(int id,bool junior){
    return junior && id==Id(Kind::Novelty)?Id(Kind::Foam):id;
}
inline constexpr std::array<double,int(Kind::Count)> massKg{
    .035,.035,.035,.62,.91,.54,.82,1.45,2.2,.18,1.06,1.21,2.71,2.58,
    0.63,0.92,1.54,1.71,1.34,0.38,0.22,0.45,0.14,0.18,0.44,0.09
};
}

// The chest pair uses five bits per slot. The smaller mineral codes only
// need three, leaving the leg pair and the network signature unchanged.
struct SuitInventory {
    static constexpr int count=6;
    static constexpr const char* labels[count]={"Chest","Back","Left hip","Right hip","Left leg","Right leg"};
    static_assert(int(PickupMesh::Kind::Count)<=31);
    static constexpr unsigned Offset(int slot){return slot<2?5*slot:slot<4?10+3*(slot-2):4*slot;}
    static constexpr unsigned Mask(int slot){return slot<2?31u:slot<4?7u:15u;}
    static constexpr int FirstSlot(int model){
        using namespace PickupMesh;
        if(!IsItem(model))return -1;
        const auto kind=Kind(model-first);
        if(kind<=Kind::Command || kind==Kind::Sheath)return 4;
        return kind<=Kind::Amethyst?2:0;
    }
    int Item(int slot)const{
        if(slot<0 || slot>=count || (packed>>24)!=signature)return -1;
        const int code=(packed>>Offset(slot))&Mask(slot);
        const int model=PickupMesh::first+code-1;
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
        const unsigned code=hand<0?0:hand-PickupMesh::first+1;
        packed=(signature<<24)|((packed&0xffffffu)&~(Mask(slot)<<Offset(slot)))|(code<<Offset(slot));
        hand=prior;
        return true;
    }
private:
    static constexpr unsigned signature=0xadu;
    std::uint32_t packed=0;
};
