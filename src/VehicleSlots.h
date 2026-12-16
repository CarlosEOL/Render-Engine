#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include "Multiplayer.h"

// A single local sequence lets loose props and fleet slots share undo order
// without keeping references to objects that have since been packed or sold.
class VehicleSlots {
public:
    using Stamp=std::uint64_t;
    static constexpr unsigned capacity=Multiplayer::VehiclesPerPlayer;
    unsigned Next()const{
        for(unsigned i=0;i<capacity;++i)if(!order[i])return i;
        return capacity;
    }
    Stamp NextSpawnOrder(){return ++serial;}
    Stamp SpawnOrder(unsigned slot)const{return slot<capacity?order[slot]:0;}
    unsigned Newest()const{
        return count?unsigned(std::max_element(order.begin(),order.end())-order.begin()):capacity;
    }
    unsigned Count()const{return count;}
    bool IsShip(unsigned slot)const{return SpawnOrder(slot) && ship[slot];}
    bool Add(unsigned slot,bool spacecraft,Stamp existing=0){
        if(slot>=capacity || order[slot])return false;
        order[slot]=existing?existing:NextSpawnOrder();
        ship[slot]=spacecraft;
        ++count;
        return true;
    }
    void Remove(unsigned slot){
        if(!SpawnOrder(slot))return;
        order[slot]=0;
        --count;
    }
private:
    std::array<bool,capacity> ship{};
    std::array<Stamp,capacity> order{};
    Stamp serial=0;
    unsigned count=0;
};
