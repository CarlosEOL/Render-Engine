// Included in namespace Multiplayer. Commands carry no cards, payouts,
// player identity or balance. The authenticated peer supplies the identity.
unsigned Session::State::NearTable(unsigned slot,unsigned& generation,SurfaceTables& surface)const{
    const auto& p=peers[slot].pose;
    if((slot?!peers[slot].seq:dedicated) || p.ragdoll || rescue.Busy(slot) ||
       !Rescue::OnFoot(slot,p,ships,seats))return ~0u;
    unsigned best=~0u;
    double reach=1.45;
    auto consider=[&](const PropPose& prop,unsigned source,unsigned serial,glm::dvec3 point){
        if(prop.health<=0 || prop.body!=p.body || prop.system!=p.system)return;
        const auto local=glm::transpose(glm::dmat3(prop.axes))*(point-prop.position);
        const auto distance=Fleet::GameDistance(prop.model,local);
        if(distance>=reach)return;
        reach=distance;best=source*4+Fleet::GameIndex(prop.model);generation=serial;
    };
    if(!p.walking){
        // Share one fleet scan across on-foot players, keeping the original tie order.
        // Rebuild per update so a newly packed or replaced table cannot linger.
        if(!surface.indexed){
            surface.indexed=true;
            for(unsigned owner=0;owner<MaxPlayers;++owner){
                const auto& fleet=fleets[owner];
                for(unsigned bits=fleet.mask;bits;bits&=bits-1){
                    const auto i=std::countr_zero(bits);
                    if(i<VehiclesPerPlayer && Fleet::Game(fleet.vehicles[i].model))
                        surface.ids[surface.count++]=static_cast<unsigned char>(ShipId(owner,i));
                }
            }
        }
        if(!surface.count)return best;
        const auto point=p.position*Astronomy::metresPerAu;
        for(unsigned n=0;n<surface.count;++n){
            const unsigned id=surface.ids[n],owner=ShipPlayer(id);
            consider(fleets[owner].vehicles[ShipSlot(id)],surfaceGameBase+id,
                owner?peers[owner].occupant:1u,point);
        }
        return best;
    }
    const unsigned id=p.walking-1;
    const auto& entry=ships[id];
    const auto& hull=entry.current.ship;
    if(!entry.current.generation || !hull.health ||
       (hull.variant!=StationHub && !entry.Allows(slot)) || p.body!=hull.body || p.system!=hull.system)return ~0u;
    for(unsigned owner=0;owner<MaxPlayers;++owner){
        const auto& prop=peers[owner].pose.prop;
        if(prop.DeckShip()==id && prop.seed==entry.current.generation && Fleet::Game(prop.model))
            consider(prop,deckGameBase+owner,prop.DeckSerial(),
                     glm::transpose(CabinProps::Mount(hull,prop.position))*glm::dvec3(p.crew));
    }
    if(best!=~0u || !GrandYacht(hull.variant))return best;
    generation=entry.current.generation;
    const int station=GrandDeck::Station(p.crew);
    return station<0?~0u:id*4+unsigned(station);
}

void Session::State::Tables(double now,unsigned actor,Lounge::Request request){
    nextTableSync=now+.14;
    if(!host){
        if(ticket && clockSeq && pendingPlay.serial){
            Message m;
            m.kind=TableAction;m.nonce=nonce;m.ticket=ticket;m.slot=self;m.Set(pendingPlay);
            Send(server,m);
        }
        return;
    }
    SurfaceTables surface;
    std::array<unsigned,MaxPlayers> station;
    Lounge::Accounts wallets;
    std::array<Economy::Money,MaxPlayers> before;
    for(unsigned i=0;i<MaxPlayers;++i){
        wallets[i]=&accounts[i].wallet;before[i]=wallets[i]->credits;
        unsigned generation=0;
        station[i]=NearTable(i,generation,surface);
        if(station[i]!=~0u){
            auto& table=tables[station[i]];
            const unsigned id=station[i]/4;
            if(table.game.generation!=generation)table.Reset(id,generation,station[i]%4);
        }
    }
    for(auto it=tables.begin();it!=tables.end();){
        unsigned nearby=0;
        for(unsigned i=0;i<MaxPlayers;++i)if(station[i]==it->first)nearby|=1u<<i;
        auto& table=it->second;
        table.Update(now,nearby,wallets);
        if(!nearby && now>=table.deadline)it=tables.erase(it);
        else ++it;
    }
    if(actor<MaxPlayers && request.serial>accounts[actor].playSerial){
        auto& account=accounts[actor];
        account.playSerial=request.serial;
        account.playResult=station[actor]==~0u?Lounge::Result::Unavailable:
            tables.at(station[actor]).Act(actor,request,now,wallets,tableRandom);
    }
    ++tableSequence;
    for(unsigned i=0;i<MaxPlayers;++i){
        if(i && before[i]!=wallets[i]->credits)chat.PublishWallet(i,*wallets[i]);
        // Clear the previous private view when a station is packed or left.
        // Repeat the empty snapshot briefly to cover dropped datagrams.
        if(station[i]!=~0u)accounts[i].tableVisibleUntil=now+.65;
        else if(i && actor!=i && now>=accounts[i].tableVisibleUntil)continue;
        auto v=station[i]==~0u?Lounge::View{}:tables.at(station[i]).For(i,now);
        v.ack=accounts[i].playSerial;v.result=accounts[i].playResult;
        if(!i){tableView=v;continue;}
        Message m;
        m.kind=TableSnapshot;m.ticket=peers[i].ticket;m.nonce=peers[i].nonce;
        m.recipient=i;m.seq=tableSequence;m.Set(v);
        Send(peers[i].address,m);
    }
}

Lounge::View Session::TableView()const{return state?state->tableView:Lounge::View{};}
bool Session::PlayTable(unsigned ship,unsigned station,Lounge::Move move,unsigned discard){
    if(!state || ship>=gameLimit || station>=4)return false;
    auto& s=*state;
    const auto& v=s.tableView;
    if(!v.generation || v.ship!=ship || v.station!=station || s.pendingPlay.serial)return false;
    const Lounge::Request play{ship,v.generation,station,++s.tableSerial,v.round,move,discard};
    if(s.host)s.Tables(Now(),0,play);
    else{s.pendingPlay=play;s.nextTableSync=0;}
    return true;
}
