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

bool Session::State::CanWatchTable(unsigned slot,const Lounge::View& v)const{
    const auto& p=peers[slot].pose;
    const auto matches=[&](const PropPose& prop){
        return prop.health>0 && prop.system==p.system && prop.body==p.body &&
               Fleet::Game(prop.model) && unsigned(Fleet::GameIndex(prop.model))==v.station;
    };
    if(v.ship>=surfaceGameBase && v.ship<deckGameBase){
        if(p.walking)return false;
        const unsigned id=v.ship-surfaceGameBase,owner=ShipPlayer(id),index=ShipSlot(id);
        const auto& fleet=fleets[owner];
        if(!(fleet.mask&(1u<<index)) || v.generation!=(owner?peers[owner].occupant:1u))return false;
        const auto& item=fleet.vehicles[index];
        return matches(item) && glm::distance(p.position*Astronomy::metresPerAu,item.position)<=20.;
    }
    if(!p.walking || p.walking>MaxShips || v.ship>=gameLimit)return false;
    const unsigned id=p.walking-1;
    const auto& hull=ships[id].current;
    if(!hull.generation || !hull.ship.health || hull.ship.body!=p.body || hull.ship.system!=p.system)return false;
    if(v.ship<MaxShips)return v.ship==id && v.generation==hull.generation && GrandYacht(hull.ship.variant);
    const auto& prop=peers[v.ship-deckGameBase].pose.prop;
    return matches(prop) && prop.DeckShip()==id && prop.seed==hull.generation && prop.DeckSerial()==v.generation;
}

void Session::State::RecordTable(const Lounge::View& v,unsigned seq,double now,double remaining,bool focused){
    if(!v.generation || v.ship>=gameLimit || v.station>=4 || !std::isfinite(remaining))return;
    // All stations in one host tick share a sequence. Order updates per station,
    // independently of the one private snapshot that acknowledges player moves.
    auto& frame=tableScenes[Lounge::TableKey(v.ship,v.station)];
    if(seq<=frame.sequence)return;
    double stop=now+std::clamp(remaining,0.,Lounge::spinDuration);
    if(frame.view.generation==v.generation && frame.view.round==v.round && frame.expires>now)
        stop=std::min(stop,frame.stop);
    frame={v,seq,now+.65,stop,focused};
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
        auto publish=[&](const Lounge::View& v,bool focused){
            // Remaining wall time fits the existing header and needs no shared clock.
            const double remaining=v.Slots()?std::max(0.,tables.at(Lounge::TableKey(v.ship,v.station)).deadline-now):0.;
            if(!i){
                if(focused)tableView=v;
                RecordTable(v,tableSequence,now,remaining,focused);
                return;
            }
            Message m;
            m.kind=focused?TableSnapshot:TableSpectator;m.ticket=peers[i].ticket;m.nonce=peers[i].nonce;
            m.recipient=i;m.seq=tableSequence;m.seconds=remaining;m.Set(v);
            Send(peers[i].address,m);
        };
        if(i?(peers[i].seq && now-peers[i].last<.6):!dedicated){
            for(const auto& [key,table]:tables){
                const auto& game=table.game;
                if(key==station[i] || (!game.joined && !game.playing && !(game.Slots() && game.round)))continue;
                // No spectator owns a hand, including the house bot's hand.
                if(CanWatchTable(i,game))publish(table.For(Lounge::bot+1,now),false);
            }
        }
        // Clear the previous private view when a station is packed or left.
        // Repeat the empty snapshot briefly to cover dropped datagrams.
        if(station[i]!=~0u)accounts[i].tableVisibleUntil=now+.65;
        else if(i && actor!=i && now>=accounts[i].tableVisibleUntil)continue;
        auto v=station[i]==~0u?Lounge::View{}:tables.at(station[i]).For(i,now);
        v.ack=accounts[i].playSerial;v.result=accounts[i].playResult;
        publish(v,true);
    }
}

Lounge::View Session::TableView()const{return state?state->tableView:Lounge::View{};}
Lounge::View Session::TableScene(unsigned source,unsigned station,float& spinFrame)const{
    spinFrame=float(Lounge::spinFrames);
    if(!state || source>=gameLimit || station>=4)return {};
    const auto it=state->tableScenes.find(Lounge::TableKey(source,station));
    if(it==state->tableScenes.end())return {};
    const auto& frame=it->second;
    const double now=Now();
    // A change of focus invalidates the old private hand immediately, even
    // when the replacement public packet was lost or arrives out of order.
    if(now>=frame.expires || (frame.focused && frame.sequence!=state->tableSequence))return {};
    if(frame.view.Slots())spinFrame=Lounge::SpinFrame(frame.stop,now);
    return frame.view;
}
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
