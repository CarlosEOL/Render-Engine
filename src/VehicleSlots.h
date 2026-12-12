#pragma once
#include <array>
#include "Multiplayer.h"

// Slot IDs survive removals. Only the deployment order is compacted.
class VehicleSlots {
public:
    static constexpr unsigned capacity=Multiplayer::VehiclesPerPlayer;
    unsigned Next()const{
        for(unsigned i=0;i<capacity;++i)if(!used[i])return i;
        return capacity;
    }
    unsigned Oldest()const{return count?order[0]:capacity;}
    unsigned Count()const{return count;}
    bool IsShip(unsigned slot)const{return slot<capacity && used[slot] && ship[slot];}
    bool Add(unsigned slot,bool spacecraft){
        if(slot>=capacity || used[slot])return false;
        used[slot]=true;
        ship[slot]=spacecraft;
        order[count++]=slot;
        return true;
    }
    void Remove(unsigned slot){
        if(slot>=capacity || !used[slot])return;
        used[slot]=false;
        unsigned i=0;
        while(order[i]!=slot)++i;
        for(++i;i<count;++i)order[i-1]=order[i];
        --count;
    }
private:
    std::array<bool,capacity> used{},ship{};
    std::array<unsigned,capacity> order{};
    unsigned count=0;
};
