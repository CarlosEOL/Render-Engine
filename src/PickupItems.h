#pragma once
#include <array>
#include <cstdint>

// Keep the original vehicle, crate and barrel IDs stable on the wire.
namespace PickupMesh {
enum class Kind { Crew, Science, Command, Quartz, Copper, Amethyst, Pulse, Arc, Miner, Sheath, Count };
inline constexpr int first=8, end=first+int(Kind::Count);
inline constexpr bool IsItem(int model){return model>=first && model<end;}
inline constexpr std::array<double,int(Kind::Count)> massKg{
    .035,.035,.035,.62,.91,.54,.82,1.45,2.2,.18
};
}

// Three pairs of attachment points. Four bits per slot keep the entire
// loadout inside the old four-byte tail padding of the multiplayer pose.
struct SuitInventory {
    static constexpr int count=6;
    static constexpr const char* labels[count]={"Chest","Back","Left hip","Right hip","Left leg","Right leg"};
    static_assert(int(PickupMesh::Kind::Count)<=15);
    static constexpr int FirstSlot(int model){
        using namespace PickupMesh;
        if(!IsItem(model))return -1;
        const auto kind=Kind(model-first);
        if(kind<=Kind::Command || kind==Kind::Sheath)return 4;
        return kind<=Kind::Amethyst?2:0;
    }
    int Item(int slot)const{
        if(slot<0 || slot>=count || (packed>>24)!=signature)return -1;
        const int code=(packed>>(4*slot))&15;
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
        const unsigned shift=4*from,other=4*to;
        const unsigned difference=((packed>>shift)^(packed>>other))&15u;
        packed^=(difference<<shift)|(difference<<other);
        return true;
    }
    bool Exchange(int slot,int& hand){
        if(slot<0 || slot>=count || (hand!=-1 && FirstSlot(hand)!=(slot&~1)))return false;
        const int prior=Item(slot);
        if(prior==-1 && hand==-1)return false;
        const unsigned code=hand<0?0:hand-PickupMesh::first+1;
        packed=(signature<<24)|((packed&0xffffffu)&~(15u<<(4*slot)))|(code<<(4*slot));
        hand=prior;
        return true;
    }
private:
    static constexpr unsigned signature=0xadu;
    std::uint32_t packed=0;
};
