// The menu is a quote. Validate the item, hull generation and price again
// when the player accepts it. Only an approved sale removes anything.
namespace {
constexpr int marketBalance=15000;
int MarketModel(const Multiplayer::ShipState& ship){
    if(ship.variant)return SpawnCatalog::VariantId(ship.variant);
    return ship.carrier?SpawnCatalog::Carrier:ship.fighter?SpawnCatalog::Fighter:SpawnCatalog::Ship;
}
std::wstring CreditPrice(Economy::Money price){
    return std::to_wstring(price)+L" cr";
}
}

bool WindowManager::MarketLocked()const{
    const auto* sale=session.PendingSale();
    return sale && (sale->action==Economy::Action::Held || sale->action==Economy::Action::Buy);
}

bool WindowManager::MarketLocked(unsigned slot)const{
    const auto* sale=session.PendingSale();
    return sale && sale->slot==slot &&
           (sale->action==Economy::Action::Ore || sale->action==Economy::Action::Hull);
}

Multiplayer::ShipState WindowManager::MarketShip(unsigned slot)const{
    if(!fleetSlots.IsShip(slot))return {};
    if(pilot.Active() && ShipOwner()==LocalShipId(slot))return ShipSnapshot();
    auto ship=unattended[slot];
    ship.owner=LocalShipId(slot);
    return ship;
}

const char* WindowManager::SaleBlock(const Multiplayer::ShipState& ship,bool hull)const{
    using namespace Multiplayer;
    const auto id=ship.owner;
    if(id>=MaxShips || ship.body<0 || ship.health<=0 || ship.InTransit())return "Ship unavailable";
    const bool aboard=pilot.Active() && ShipOwner()==id;
    if((aboard && (replica || pilotPending)) || (ship.pilot<MaxPlayers && ship.pilot!=session.Self()))
        return "Another pilot is aboard";
    if(!hull)return nullptr;
    if(aboard || ship.pilot<MaxPlayers)return "Leave ship to sell";
    if(!ship.grounded)return "Land before selling";
    if(Economy::OrePrice(ship.minerals))return "Sell the ore first";
    if((dock.Active() && dock.partner==id) || visitingDocks[ShipSlot(id)].Active())return "Undock first";
    for(const auto& peer:session.Visitors())
        if(peer.pose.mode==Pose::Suit && peer.pose.walking==id+1)return "Crew aboard";
    if(companionMotion.loose && companionMotion.pose.walking==id+1)return "Companion aboard";
    for(unsigned i=0;i<MaxPlayers;++i){
        if(session.SeatedShip(i)==id || session.CompanionOf(i).walking==id+1)return "Occupied";
        if(const auto* prop=session.DeckProp(i);prop && prop->DeckShip()==id)return "Unload cargo first";
    }
    const auto onDeck=[&](const auto& object){
        return object.model>=0 && object.deck.Active() && object.deck.owner==id;
    };
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),onDeck) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),onDeck))return "Unload cargo first";
    for(unsigned i=0;i<MaxShips;++i)if(freight.Linked(i,id))return "Clear the carrier deck";
    return nullptr;
}

void WindowManager::FillMarket(EngineMenu::Page& page){
    using namespace Economy;
    marketOffers.clear();
    const auto wallet=session.Active()?session.Balance():offlineWallet;
    page.Add(marketBalance,L"Balance    "+ChatPanel::Wide(wallet.Label()));
    if(session.SalePending() || (session.Active() && !session.ChatReady())){
        page.Add(0,session.SalePending()?L"Sale pending":L"Waiting for the server",false,false);
        return;
    }
    auto offer=[&](EngineMenu::Page& list,std::wstring text,Order order,Money price,int model){
        marketOffers.push_back({order,price,model});
        list.Add(marketBalance+int(marketOffers.size()),text+L"    "+CreditPrice(price));
    };
    page.Separator();
    const bool sandbox=session.SandboxMarket();
    const auto& hand=surfaceVehicles[cargoSlot];
    if(!sandbox)page.Add(0,L"This server buys mined ore only",false,false);
    else if(const auto price=hand.held?Price(hand.model):0)
        offer(page,L"Sell "+ChatPanel::Wide(Fleet::Get(hand.model).label),
              {Action::Held,unsigned(hand.model)},price,hand.model);
    else page.Add(0,L"Hold a mineral or weapon to sell it",false,false);
    page.Separator();
    bool any=false;
    for(unsigned slot=0;slot<marketPages.size();++slot){
        const auto ship=MarketShip(slot);
        if(ship.body<0)continue;
        const auto ore=OrePrice(ship.minerals);
        if(!sandbox && !ore)continue;
        any=true;
        const int model=MarketModel(ship);
        auto name=L"#"+std::to_wstring(slot+1)+L"   ";
        if(const auto custom=session.ShipNickname(ship.owner);!custom.empty())name+=ChatPanel::Wide(custom)+L"   /   ";
        name+=ChatPanel::Wide(SpawnCatalog::ShipName(model));
        if(const auto* reason=SaleBlock(ship,!ore)){
            page.Add(0,name+L"    "+ChatPanel::Wide(reason),false,false);
            continue;
        }
        auto& list=marketPages[slot];
        list.items.clear();
        const auto generation=session.ShipGeneration(ship.owner);
        if(ore){
            page.Group(&list,name+L"    Ore "+CreditPrice(ore));
            offer(list,L"Sell all ore",{Action::Ore,3,slot,generation},ore,model);
            list.Separator();
            for(unsigned i=0;i<ship.minerals.size();++i)if(ship.minerals[i]){
                const auto label=L"Sell "+std::to_wstring(ship.minerals[i])+L" kg  "+ChatPanel::Wide(MineField::names[i]);
                offer(list,label,{Action::Ore,i,slot,generation},OrePrice(ship.minerals,i),model);
            }
        }else{
            const auto price=HullPrice(ship);
            page.Group(&list,name+L"    Hull "+CreditPrice(price));
            list.Add(0,L"This removes the ship from your fleet",false,false);
            offer(list,L"Confirm ship sale",{Action::Hull,0,slot,generation},price,model);
        }
    }
    if(!any)page.Add(0,sandbox?L"Park an empty ship or collect ore to sell":
                               L"Collect ore with a mining ship to sell it",false,false);
}

void WindowManager::MarketCommand(int id){
    using namespace Economy;
    if(id==marketBalance){
        ShowStatusToast((session.Active()?session.Balance():offlineWallet).Label());
        nextFlightStatus=glfwGetTime()+2.;
        return;
    }
    if(id<=marketBalance || id>marketBalance+int(marketOffers.size()))return;
    const auto offer=marketOffers[id-marketBalance-1];
    marketOffers.clear();
    const auto& order=offer.order;
    if(order.action!=Action::Held){
        const auto ship=MarketShip(order.slot);
        const auto price=order.action==Action::Hull?HullPrice(ship):OrePrice(ship.minerals,order.item);
        if(order.generation!=session.ShipGeneration(ship.owner) ||
           MarketModel(ship)!=offer.model || price!=offer.price){
            ShowStatusToast("Offer changed   Reopen Market");
            return;
        }
    }
    RequestSale(order);
}

void WindowManager::RequestSale(Economy::Order order){
    using namespace Economy;
    if(!order.Sale())return;
    nextFlightStatus=glfwGetTime()+2.;
    if(session.SalePending()){ShowStatusToast("Sale pending");return;}
    if(order.action!=Action::Ore && !session.SandboxMarket()){
        ShowStatusToast("This server buys mined ore only");
        return;
    }
    Receipt receipt;
    if(order.action==Action::Held){
        const auto& hand=surfaceVehicles[cargoSlot];
        if(!hand.held || hand.model<0 || (order.item && unsigned(hand.model)!=order.item) || !Price(hand.model)){
            ShowStatusToast("Hold a mineral or weapon to sell it");
            return;
        }
        order.item=unsigned(hand.model);
        receipt.paid=Price(hand.model);
    }else{
        const auto ship=MarketShip(order.slot);
        if(const auto* reason=SaleBlock(ship,order.action==Action::Hull)){
            ShowStatusToast(reason);
            return;
        }
        if(order.action==Action::Hull)receipt.paid=HullPrice(ship);
        else{
            const auto i=order.item;
            if(i>3 || (order.quantity && (i==3 || order.quantity>ship.minerals[i]))){
                ShowStatusToast("Invalid ore quantity");return;
            }
            receipt.remaining=ship.minerals;
            if(i==3)receipt.remaining={};
            else receipt.remaining[i]-=order.quantity?order.quantity:ship.minerals[i];
            receipt.paid=OrePrice(ship.minerals)-OrePrice(receipt.remaining);
        }
    }
    if(!receipt.paid){ShowStatusToast("Nothing to sell");return;}
    if(session.Active()){
        if(!session.Sell(order))ShowStatusToast("Sale unavailable   Check the server connection");
        return;
    }
    if(!offlineWallet.Add(receipt.paid)){ShowStatusToast("Credit limit reached");return;}
    receipt.wallet=offlineWallet;
    receipt.order=order;
    receipt.result=Result::Accepted;
    ApplySale(receipt);
}

void WindowManager::ApplySales(){
    Economy::Receipt receipt;
    while(session.TakeSale(receipt))ApplySale(receipt);
}

void WindowManager::ApplySale(const Economy::Receipt& receipt){
    using namespace Economy;
    if(receipt.order.action==Action::Buy){StationReceipt(receipt);return;}
    if(receipt.result!=Result::Accepted || !receipt.paid)return;
    const auto& order=receipt.order;
    if(order.action==Action::Held){
        if(surfaceVehicles[cargoSlot].model==int(order.item)){
            if(itemFocus)EndShipFocus();
            DismissVehicle(cargoSlot);
            localPlayer.prop={};
            localPlayer.prop.wornMods=astronaut.wornMods;
        }
    }else if(fleetSlots.IsShip(order.slot)){
        const unsigned id=LocalShipId(order.slot);
        if(session.Active() && session.ShipGeneration(id)!=order.generation)return;
        if(order.action==Action::Hull){
            // A carry or teleport can board the ship while the host is confirming.
            if(pilot.Active() && ShipOwner()==id)LeaveHull(true);
            ForgetShip(order.slot);
        }else if(order.action==Action::Ore){
            if(pilot.Active() && ShipOwner()==id){
                minerals=receipt.remaining;
                PublishShip();
            }else{
                auto& ship=unattended[order.slot];
                ship.minerals=receipt.remaining;
                session.PublishShip(ship);
            }
        }
    }
    sceneCacheValid=false;
    nextFlightStatus=glfwGetTime()+2.;
    ShowStatusToast("Sold for "+std::to_string(receipt.paid)+" credits   Balance "+
                    std::to_string(receipt.wallet.credits));
}
