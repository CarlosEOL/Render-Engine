// Included in namespace Multiplayer. A wallet and moderator rights belong
// to one authenticated session occupant, never to a display name or IP.
std::vector<ModeratorCandidate> Session::Moderators()const{
    std::vector<ModeratorCandidate> result;
    if(!DirectHost())return result;
    for(unsigned slot=1;slot<MaxPlayers;++slot)if(PlayerConnected(slot))
        result.push_back({slot,state->peers[slot].occupant,PlayerName(slot),state->accounts[slot].moderator});
    return result;
}

bool Session::SetModerator(unsigned slot,unsigned occupant,bool enabled){
    if(!DirectHost() || !slot || !PlayerConnected(slot) || !occupant ||
       state->peers[slot].occupant!=occupant)return false;
    state->accounts[slot].moderator=enabled;
    state->chat.Notify(slot,enabled?"Moderator enabled. Use /addcurrency credits <player> <amount>.":
                                     "The host removed your moderator role.");
    return true;
}

Economy::Wallet Session::Balance()const{
    if(!state)return {};
    return state->host?state->accounts[0].wallet:state->chat.wallet;
}
std::uint8_t Session::StationOutfit()const{
    return Self()<MaxPlayers?state->accounts[Self()].outfit:0;
}
unsigned Session::StationOwned()const{
    return Self()<MaxPlayers?state->accounts[Self()].wardrobe:0;
}

constexpr char oreOnlyNotice[]="This server buys mined ore only.";

Economy::Receipt Session::State::Exchange(unsigned seller,const Economy::Order& order){
    using namespace Economy;
    Receipt reply{order};
    if(!host || seller>=MaxPlayers || (seller?!peers[seller].seq:dedicated) || !order.serial)return reply;
    auto& account=accounts[seller];
    reply.wallet=account.wallet;
    // A lost reply can be retried after TCP reconnects. An earlier order
    // can never be applied again, even if its asset has since been replaced.
    if(order==account.last.order){
        reply=account.last;
        reply.wallet=account.wallet;
        return reply;
    }
    if(order.serial!=account.last.order.serial+1)return reply;
    auto finish=[&](Result result){
        reply.result=result;
        reply.wallet=account.wallet;
        account.last=reply;
        return reply;
    };
    // Free catalogue spawns have no purchase cost or proof of acquisition.
    if(!sandboxMarket && (order.action==Action::Held || order.action==Action::Hull))
        return finish(Result::Denied);
    if(order.action==Action::Buy){
        const auto hubId=order.quantity;
        if(hubId>=MaxShips || !order.generation || order.item>=StationShop::products.size())
            return finish(Result::Invalid);
        const auto& peer=peers[seller];
        const auto& buyer=peer.pose;
        const auto& frame=ships[hubId].current;
        const auto& hub=frame.ship;
        if(peer.deckGeneration!=order.generation || frame.generation!=order.generation ||
           hub.owner!=hubId || buyer.mode!=Pose::Suit || buyer.walking!=hubId+1 ||
           buyer.ragdoll || buyer.system!=hub.system || buyer.body!=hub.body ||
           glm::distance(buyer.position*Astronomy::metresPerAu-hub.position,
                         glm::dmat3(hub.axes)*glm::dvec3(buyer.crew))>4.+.75*glm::length(hub.velocity))
            return finish(Result::Missing);
        const auto& product=StationShop::products[order.item];
        if(product.Refreshment() && !AstronautMesh::CanEat(AstronautMesh::Style(buyer.style),buyer.look,buyer.visorRaised))
            return finish(Result::Invalid);
        const bool delivery=product.kiosk==0;
        std::vector<ShipState> fleet;
        if(delivery){
            if(order.slot>=VehiclesPerPlayer || requests[seller].spawned[order.slot] ||
               (fleets[seller].mask&(1u<<order.slot)))return finish(Result::Limit);
            const auto ids=ActiveShipIds();
            fleet.reserve(ids.size());
            for(const auto id:ids)fleet.push_back(ships[id].current.ship);
        }
        reply=StationShop::Purchase(order,account.wallet,account.wardrobe,account.outfit,
                                    hub,buyer.crew,fleet,seller);
        if(delivery && reply.result==Result::Accepted){
            const auto hull=StationShop::Delivery(reply,hub,seller);
            do reply.delivery=unsigned(RandomToken());
            while(!reply.delivery || reply.delivery==account.soldHulls[order.slot]);
            StoreShip(hull.owner,{hull,reply.delivery,1},0,Now());
        }
        return finish(reply.result);
    }
    if(order.action==Action::Grant){
        if(seller!=0 && !account.moderator)return finish(Result::Denied);
        const unsigned target=order.slot;
        if(order.item>1 || !order.quantity || target>=MaxPlayers)return finish(Result::Invalid);
        if((target?!peers[target].seq:dedicated) ||
           (target!=seller && order.generation!=(target?peers[target].occupant:1u)))
            return finish(Result::Missing);
        auto& wallet=accounts[target].wallet;
        if(!wallet.Add(order.quantity,order.item==1))return finish(Result::Limit);
        reply.paid=order.quantity;
        if(target!=seller){
            const auto notice=chat.Label(seller)+" granted "+std::to_string(order.quantity)+
                (order.item?" tokens. ":" credits. ")+wallet.Label();
            if(target){chat.PublishWallet(target,wallet);chat.Notify(target,notice);}
            else chat.AppendLocal(notice);
        }
        if(seller && target)chat.AppendLocal(chat.Label(seller)+" granted "+std::to_string(order.quantity)+
            (order.item?" tokens to ":" credits to ")+chat.Label(target)+".");
        return finish(Result::Accepted);
    }
    if(order.action==Action::Held){
        auto& player=peers[seller].pose;
        auto& item=player.prop;
        if(player.mode!=Pose::Suit || player.walking || player.ragdoll || item.driver!=seller ||
           !PickupMesh::IsItem(item.model) || unsigned(item.model)!=order.item ||
           item.health<=0 || item.body!=player.body || item.system!=player.system ||
           account.soldItem>=0 || !Price(item.model))return finish(Result::Missing);
        reply.paid=Price(item.model);
        if(!account.wallet.Add(reply.paid))return finish(Result::Limit);
        account.soldItem=item.model;
        ClearProp(item);
        return finish(Result::Accepted);
    }
    if(order.action!=Action::Ore && order.action!=Action::Hull)return finish(Result::Invalid);
    if(order.slot>=VehiclesPerPlayer || !order.generation)return finish(Result::Missing);
    const unsigned id=ShipId(seller,order.slot);
    auto& entry=ships[id];
    auto& ship=entry.current.ship;
    if(entry.current.generation!=order.generation || requests[seller].spawned[order.slot]!=order.generation ||
       ship.owner!=id || ship.health<=0 || ship.InTransit())return finish(Result::Missing);
    if(order.action==Action::Ore){
        if(!MineralCapacity(ship.variant) || order.item>3 || (order.item==3 && order.quantity))
            return finish(Result::Invalid);
        if(ship.pilot!=MaxPlayers && ship.pilot!=seller)return finish(Result::Occupied);
        auto cargo=ship.minerals;
        if(order.item==3){
            reply.paid=OrePrice(cargo);
            cargo={};
        }else{
            const auto kg=order.quantity?order.quantity:cargo[order.item];
            if(kg>cargo[order.item])return finish(Result::Missing);
            reply.paid=oreRates[order.item]*kg;
            cargo[order.item]-=kg;
        }
        if(!reply.paid)return finish(Result::Missing);
        if(!account.wallet.Add(reply.paid))return finish(Result::Limit);
        ship.minerals=reply.remaining=cargo;
        // Retire all pre-sale physics packets, including the current pilot's.
        entry.Assign(ship.pilot);
        return finish(Result::Accepted);
    }
    if(!ship.grounded || ship.pilot!=MaxPlayers)return finish(Result::Occupied);
    for(const auto& seat:seats)if(seat.ship==id)return finish(Result::Occupied);
    for(const auto& peer:peers){
        if((peer.pose.mode==Pose::Suit && peer.pose.walking==id+1) ||
           peer.companion.current.pose.walking==id+1)return finish(Result::Occupied);
        if(peer.pose.prop.DeckShip()==id)return finish(Result::Loaded);
    }
    if(OrePrice(ship.minerals) || !HoldEmpty(ship))return finish(Result::Loaded);
    reply.paid=HullPrice(ship);
    if(!account.wallet.Add(reply.paid))return finish(Result::Limit);
    account.soldHulls[order.slot]=order.generation;
    EmptyCabin(id);
    ClearShip(id);
    return finish(Result::Accepted);
}

bool Session::State::StartTrade(Economy::Order order){
    if(self>=MaxPlayers || dedicated || !chat.Ready())return false;
    if(pendingTrade.serial || localSale.order.serial){
        chat.AppendLocal("Wait for the previous transaction to finish.");
        return true;
    }
    if(order.action==Economy::Action::Hull || order.action==Economy::Action::Ore){
        if(order.slot>=VehiclesPerPlayer || !input.spawned[order.slot] ||
           (order.generation && order.generation!=input.spawned[order.slot])){
            chat.AppendLocal("Ship unavailable. Open Market to refresh your fleet.");
            return true;
        }
        order.generation=input.spawned[order.slot];
    }
    order.serial=++tradeSerial;
    pendingTrade=order;
    if(host)FinishTrade(Exchange(self,order));
    else chat.SendOrder(order);
    return true;
}

void Session::State::FinishTrade(const Economy::Receipt& reply){
    using namespace Economy;
    const auto order=reply.order;
    if(!order.serial || order!=pendingTrade)return;
    pendingTrade={};
    if(order.action==Action::Buy){
        if(reply.result==Result::Accepted){
            auto& account=accounts[self];
            account.outfit=std::uint8_t(reply.remaining[0]);
            account.wardrobe=reply.remaining[1];
            if(reply.delivery && order.slot<VehiclesPerPlayer)
                input.spawned[order.slot]=reply.delivery;
        }
        localSale=reply;
        return;
    }
    switch(reply.result){
    case Result::Denied:chat.AppendLocal(order.action==Action::Grant?
        "Only the host and moderators can use /addcurrency.":oreOnlyNotice);return;
    case Result::Missing:chat.AppendLocal(order.action==Action::Grant?"Player unavailable. Try /players.":
        "Sale declined. Check the item, quantity and ownership in Market.");return;
    case Result::Occupied:chat.AppendLocal(order.action==Action::Ore?"Another pilot is aboard.":
        "Land the ship and clear the crew before selling.");return;
    case Result::Loaded:chat.AppendLocal("Unload cargo, carried vehicles and ore before selling the ship.");return;
    case Result::Limit:chat.AppendLocal("Wallet limit reached. No money moved.");return;
    case Result::Accepted:break;
    default:chat.AppendLocal("Transaction declined. Try /market.");return;
    }
    if(order.action==Action::Grant){
        chat.AppendLocal("Granted "+std::to_string(reply.paid)+(order.item?" tokens to ":" credits to ")+
            chat.Label(order.slot)+"."+(self==order.slot?"   "+reply.wallet.Label():std::string{}));
        return;
    }
    if(!order.Sale())return;
    if(order.action==Action::Ore){
        const auto id=ShipId(self,order.slot);
        if(ships[id].current.generation==order.generation)ships[id].current.ship.minerals=reply.remaining;
        if(outgoing[id].generation==order.generation)outgoing[id].ship.minerals=reply.remaining;
    }
    localSale=reply;
    chat.AppendLocal("Sold for "+std::to_string(reply.paid)+" credits.   "+reply.wallet.Label());
}

bool Session::Sell(Economy::Order order){
    return state && order.Sale() && state->StartTrade(order);
}
bool Session::Buy(Economy::Order order){
    if(Self()>=MaxPlayers || order.action!=Economy::Action::Buy || order.item>=StationShop::products.size() ||
       order.quantity>=MaxShips || !order.generation || state->pendingTrade.serial || state->localSale.order.serial)
        return false;
    if(!StationShop::products[order.item].kiosk &&
       (order.slot>=VehiclesPerPlayer || state->input.spawned[order.slot] ||
        (state->fleets[Self()].mask&(1u<<order.slot))))return false;
    return state->StartTrade(order);
}
const Economy::Order* Session::PendingSale()const{
    if(!state)return nullptr;
    if(state->pendingTrade.Sale() || state->pendingTrade.action==Economy::Action::Buy)return &state->pendingTrade;
    return state->localSale.order.serial?&state->localSale.order:nullptr;
}
bool Session::TakeSale(Economy::Receipt& receipt){
    if(!state || !state->localSale.order.serial)return false;
    receipt=state->localSale;
    state->localSale={};
    return true;
}

bool Session::State::MarketChat(const std::string& command,const std::string& arg){
    using namespace Economy;
    auto say=[&](const std::string& message){chat.AppendLocal(message);return true;};
    const auto wallet=host?accounts[0].wallet:chat.wallet;
    if(command=="/balance")return say(wallet.Label());
    if(command=="/market" || (command=="/sell" && arg.empty())){
        say(wallet.Label()+"   Multiplayer > Market shows prices and ship numbers.");
        say(sandboxMarket?"/sell held   /sell weapon   /sell ore <ship #>   /sell ship <ship #>":
                          "Mined ore only   /sell ore <ship #>");
        return say("/sell iron|nickel|ice <ship #> [kg]   Rates per kg  4 / 9 / 2 credits");
    }
    std::istringstream words(arg);
    std::string type,rest;
    words>>type;
    for(char& c:type)if(c>='A' && c<='Z')c+=char('a'-'A');
    std::getline(words>>std::ws,rest);
    if(command=="/addcurrency"){
        constexpr auto usage="Use /addcurrency <credits or tokens> <player name or number> <positive amount>";
        const auto last=rest.find_last_of(' ');
        unsigned amount=0;
        if(last==std::string::npos || !Number(std::string_view(rest).substr(last+1),amount))return say(usage);
        auto name=rest.substr(0,last);
        name.erase(name.find_last_not_of(' ')+1);
        if(name.size()>=2 && name.front()=='"' && name.back()=='"')name=name.substr(1,name.size()-2);
        if(name.empty() || name.size()>96)return say(usage);
        const bool tokens=type=="tokens" || type=="token";
        if(!tokens && type!="credits" && type!="credit" && type!="cr")return say(usage);
        unsigned number=0;
        const bool numbered=Number(name,number);
        for(unsigned i=0;i<MaxPlayers;++i){
            const unsigned occupant=i?peers[i].occupant:host?(dedicated?0u:1u):peers[0].occupant;
            if(i!=self && (!occupant || (!i && occupant!=1) || (host && i && !peers[i].seq)))continue;
            if(numbered?number==i+1:TcpChat::SameName(name,chat.Label(i)))
                return StartTrade({Action::Grant,unsigned(tokens),i,occupant,amount});
        }
        return say("Player unavailable. Use /players to find their name or number.");
    }
    const bool held=type=="held" || type=="weapon" || type=="raw";
    if(!sandboxMarket && (held || type=="ship"))return say(oreOnlyNotice);
    if(held){
        const auto& prop=peers[self].pose.prop;
        const bool mineral=prop.model>=PickupMesh::Id(PickupMesh::Kind::Quartz) &&
                           prop.model<=PickupMesh::Id(PickupMesh::Kind::Amethyst);
        if(!rest.empty() || !Price(prop.model) || prop.driver!=self ||
           (type=="raw" && !mineral) || (type=="weapon" && mineral))
            return say("Hold the item you want to sell and use /sell held.");
        return StartTrade({Action::Held,unsigned(prop.model)});
    }
    const unsigned material=type=="iron"?0:type=="nickel"?1:type=="ice"?2:3;
    if(type!="ship" && type!="ore" && material==3)return say("Unknown sale. Try /market.");
    unsigned number=0,kg=0;
    std::istringstream parts(rest);
    std::string ship,amount,extra;
    parts>>ship>>amount>>extra;
    if(!Number(ship,number) || number>VehiclesPerPlayer || !extra.empty() ||
       (!amount.empty() && (material==3 || !Number(amount,kg))))
        return say("Use a ship number from Multiplayer > Market. Try /market for sale commands.");
    return StartTrade({type=="ship"?Action::Hull:Action::Ore,material,number-1,0,kg});
}
