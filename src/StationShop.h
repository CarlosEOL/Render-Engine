#pragma once
#include "StationDock.h"
#include "HubDeck.h"

// The counter and host use the same price list, fitting masks, berth test
// and delivery transform. An order only names a product, hub and empty slot.
namespace StationShop {
using Ship=Multiplayer::ShipState;
enum class Visor { Keep, Open, Close };
struct Product {
    unsigned kiosk;
    const char* name;
    Economy::Money price;
    unsigned variant=0;
    unsigned mask=0,bits=0;
    Visor visor=Visor::Keep;
    constexpr bool Wearable()const{return kiosk>=3 && kiosk<=6;}
    constexpr bool Refreshment()const{return kiosk==1 || kiosk==2;}
};
inline constexpr std::array products{
    Product{0,"Explorer",14000},
    Product{0,"Ranger",25000,Multiplayer::RangerHull},
    Product{0,"Aurelia luxury yacht",38000,1},
    Product{1,"Hot meal",8},
    Product{2,"Electrolyte drink",4},
    Product{3,"Gold trim",750,0,128,128},
    Product{4,"Arctic",120,0,96,32},
    Product{4,"Ember",120,0,96,64},
    Product{4,"Teal",120,0,96,96},
    Product{5,"Survey helmet",320,0,6,2},
    Product{5,"Elite helmet",580,0,6,4},
    Product{6,"Scout armor",450,0,24,8},
    Product{6,"Heavy armor",850,0,24,16},
    Product{7,"Male",0,0,1,0},
    Product{7,"Female",0,0,1,1},
    Product{7,"Open visor",0,0,0,0,Visor::Open},
    Product{7,"Close visor",0,0,0,0,Visor::Close},
    Product{8,"Restore standard suit",0,0,254,0},
    Product{9,"Suit service",20}
};
static_assert(products.size()<=32);
constexpr bool Owned(unsigned item,unsigned wardrobe){
    return item<products.size() && products[item].Wearable() && (wardrobe&(1u<<item));
}
constexpr bool Available(unsigned item,unsigned kiosk,unsigned wardrobe){
    return item<products.size() && (products[item].kiosk==kiosk || (kiosk==8 && Owned(item,wardrobe)));
}
constexpr Economy::Money Price(unsigned item,unsigned wardrobe){
    return item>=products.size() || Owned(item,wardrobe)?0:products[item].price;
}
inline bool OnDeck(glm::dvec3 crew){
    // A jumping crew member stays attached to the same deck.
    return crew.y>.16 && crew.y<3.2 && glm::length(HubDeck::Flat(crew))<=HubDeck::wall+.1;
}
inline bool Near(glm::dvec3 crew,unsigned kiosk){
    return kiosk<HubDeck::axes.size() && OnDeck(crew) &&
           glm::distance(HubDeck::Flat(crew),HubDeck::axes[kiosk]*HubDeck::shops)<=4.5;
}
inline Ship Delivery(const Economy::Receipt& receipt,const Ship& hub,unsigned player){
    using namespace Multiplayer;
    Ship hull;
    const auto& request=receipt.order;
    if(receipt.result!=Economy::Result::Accepted || request.action!=Economy::Action::Buy ||
       request.item>=products.size() || products[request.item].kiosk || player>=MaxPlayers ||
       request.slot>=VehiclesPerPlayer || request.quantity!=hub.owner || receipt.remaining[2]>=HubPorts)return hull;
    hull.owner=ShipId(player,request.slot);
    hull.body=hub.body;
    hull.system=hub.system;
    hull.variant=std::uint16_t(products[request.item].variant);
    hull.stationParent=std::uint8_t(hub.owner);
    hull.stationPort=std::uint8_t(receipt.remaining[2]);
    hull.gearUp=hull.powered=1;
    hull.SetGravity(true);
    StationDock::Follow(hull,hub);
    return hull;
}
inline Economy::Receipt Purchase(const Economy::Order& order,Economy::Wallet& wallet,
                                 unsigned& wardrobe,std::uint8_t& outfit,const Ship& hub,
                                 glm::dvec3 crew,const std::vector<Ship>& ships,unsigned player){
    using namespace Multiplayer;
    using Economy::Result;
    Economy::Receipt reply{order,wallet};
    auto reject=[&](Result why){reply.result=why;return reply;};
    if(order.action!=Economy::Action::Buy || order.item>=products.size() || player>=MaxPlayers)return reply;
    const auto& product=products[order.item];
    if(hub.owner>=MaxShips || order.quantity!=hub.owner || hub.variant!=StationHub ||
       hub.health<=.25f || hub.grounded || hub.body<0 || hub.body==127 ||
       (!Near(crew,product.kiosk) && !(Owned(order.item,wardrobe) && Near(crew,8))))
        return reject(Result::Missing);
    const auto amount=Price(order.item,wardrobe);
    if(amount>wallet.credits)return reject(Result::Denied);
    reply.result=Result::Accepted;
    if(!product.kiosk){
        const auto id=ShipId(player,order.slot);
        if(id==MaxShips || id==hub.owner)return reject(Result::Limit);
        unsigned deployed=0;
        for(const auto& peer:ships){
            if(peer.owner==id)return reject(Result::Limit);
            if(ShipPlayer(peer.owner)==player && !peer.grounded && !Station(peer.variant))++deployed;
        }
        if(deployed>=SpaceShipLimit)return reject(Result::Limit);
        auto& berth=reply.remaining[2];
        for(;berth<HubPorts;++berth){
            if(!StationDock::Free(hub,berth,ships))continue;
            const auto hull=Delivery(reply,hub,player);
            if(std::none_of(ships.begin(),ships.end(),[&](const Ship& other){
                return other.owner!=hub.owner && ShipDeployment::Overlap(hull,other);
            }))break;
        }
        if(berth==HubPorts)return reject(Result::Occupied);
    }
    // Only commit after the requested berth and inventory have been checked.
    wallet.credits-=amount;
    reply.paid=amount;
    reply.wallet=wallet;
    if(product.Wearable())wardrobe|=1u<<order.item;
    outfit=std::uint8_t((outfit&~product.mask)|product.bits);
    reply.remaining[0]=outfit;
    reply.remaining[1]=wardrobe;
    return reply;
}
}
