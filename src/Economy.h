#pragma once
#include "FleetVariants.h"
#include "PickupItems.h"
#include <array>
#include <cstdint>
#include <string>

// The host and the local market use identical integer units and price lists.
namespace Economy {
using Money=std::uint64_t;
struct Wallet {
    Money credits=0,tokens=0;
    static constexpr Money limit=9'999'999'999'999ull;
    bool Add(Money value,bool toTokens=false){
        auto& balance=toTokens?tokens:credits;
        if(!value || value>limit-balance)return false;
        balance+=value;
        return true;
    }
    std::string Label()const{
        return std::to_string(credits)+" credits   "+std::to_string(tokens)+" tokens";
    }
};

enum class Action:unsigned { Balance,Grant,Held,Ore,Hull,Buy };
enum class Result:unsigned { Accepted,Denied,Invalid,Missing,Occupied,Loaded,Limit,Busy };
// No client-provided identity, price or resulting balance. The connection
// authenticates the seller. Hull identifiers are personal, zero-based slots.
struct Order {
    Action action=Action::Balance;
    unsigned item=0,slot=0,generation=0,quantity=0,serial=0;
    bool operator==(const Order&)const=default;
    bool Sale()const{return action==Action::Held || action==Action::Ore || action==Action::Hull;}
};
struct Receipt {
    Order order{};
    Wallet wallet{};
    Money paid=0;
    // Ore sales return cargo. Station purchases return outfit, ownership
    // bits and port. Only a ship delivery allocates a fleet generation.
    std::array<unsigned,3> remaining{};
    Result result=Result::Invalid;
    unsigned delivery=0;
};
static_assert(sizeof(Order)==24 && sizeof(Receipt)==72);

constexpr Money Price(int model){
    using namespace PickupMesh;
    if(!IsItem(model) || Provision(model) || Catalogue(model))return 0;
    const auto kind=Kind(model-first);
    if(kind==Kind::Quartz)return 35;
    if(kind==Kind::Copper)return 50;
    if(kind==Kind::Amethyst)return 100;
    if(kind==Kind::Sheath || Keycard(model))return 0;
    return Melee(model)?250:500;
}
inline constexpr std::array<Money,3> oreRates{4,9,2};
constexpr Money OrePrice(const std::array<unsigned,3>& cargo,unsigned index=3){
    Money price=0;
    for(unsigned i=0;i<3;++i)if(index==3 || i==index)price+=oreRates[i]*cargo[i];
    return price;
}
template<class Ship> Money HullPrice(const Ship& ship){
    if(!(ship.health>0 && ship.health<=1))return 0;
    constexpr Money hulls[]{12000,32000,36000,16000,25000,22000,85000,95000,110000,
                            0,0,0,0, // Station modules are not flyable ships.
                            6500,19500,46000,68000,145000,145000,28000,185000,
                            198000,52000,26500,58500,49500,58000,31000,92000,55500,42000,9800,43000,38500,47500};
    static_assert(std::size(hulls)==Multiplayer::LastHull+1);
    const auto value=ship.carrier && !ship.variant?45000:ship.fighter?18000:
        ship.variant<std::size(hulls)?hulls[ship.variant]:0;
    return Money(value*double(ship.health)+.5);
}
}
