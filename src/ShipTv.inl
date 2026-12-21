// Included by Multiplayer.cpp. TV messages use the session's authenticated
// addresses, including on Steam. No media bytes are uploaded or relayed.
namespace {
bool CleanTvUrl(std::string_view input,std::string& output){
    if(input.empty()){output.clear();return true;}
    if(input.size()>TvPacket::maxUrlBytes)return false;
    std::wstring wide(input.size(),0);
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,input.data(),int(input.size()),wide.data(),int(wide.size()));
    if(!n)return false;
    wide.resize(n);
    wide=SpaMediaUrl::Normalize(wide);
    if(wide.empty())return false;
    output.resize(TvPacket::maxUrlBytes);
    const int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),int(wide.size()),
                                        output.data(),int(output.size()),nullptr,nullptr);
    output.resize(bytes);
    return bytes>0;
}
bool ReadTv(const TvPacket& packet,TvState& state){
    if(packet.length>packet.url.size() || packet.playing>1 || packet.controller>MaxPlayers ||
       !(packet.seconds>=0 && packet.seconds<=1.e9) ||
       !CleanTvUrl({packet.url.data(),packet.length},state.url))return false;
    state.playing=packet.playing && !state.url.empty();
    state.seconds=state.url.empty()?0:packet.seconds;
    state.controller=packet.controller;
    return true;
}
void WriteTv(Message& message,const TvRoom& room,TvVisit visit,double now){
    const auto& state=room.state;
    TvPacket packet{};
    packet.visit=visit;
    packet.controller=state.controller;
    packet.seconds=room.Position(now);
    packet.playing=state.playing;
    packet.length=unsigned(state.url.size());
    std::copy(state.url.begin(),state.url.end(),packet.url.begin());
    message.seq=state.revision;
    message.Set(packet);
}
}

unsigned Session::State::TvShip(unsigned slot,double now)const{
    if(slot>=MaxPlayers || (dedicated && !slot) ||
       (!host && (!clockSeq || !peers[0].supportsTv || now-lastServer>.6)))return MaxShips;
    const auto& peer=peers[slot];
    const auto& p=peer.pose;
    if(slot!=self && (!peer.seq || now-peer.last>.6))return MaxShips;
    if(p.mode!=Pose::Suit || !p.walking || p.walking>MaxShips)return MaxShips;
    const unsigned id=p.walking-1;
    const auto& record=ships[id];
    const auto& ship=record.current.ship;
    if(!record.current.generation || !ship.health || !GrandYacht(ship.variant) ||
       !record.Allows(slot) || ship.system!=p.system || ship.body!=p.body)return MaxShips;
    // A grounded ship retains the walking frame for suits outside the ramp.
    // Allow the enclosed decks, lift and hold, including seated passengers.
    const auto c=p.crew;
    const auto x=std::abs(c.x);
    const int deck=CruiseDeck::At(c.y);
    const auto& level=CruiseDeck::levels[deck];
    const bool gallery=CruiseDeck::Intermediate(deck) && c.y<=level.ceiling &&
        x<=level.width && c.z>=level.aft && c.z<=level.fore;
    const bool shaft=x<.82f && std::abs(c.z-GrandDeck::origin)<.82f &&
        c.y>=ExplorerCabin::upperDeck && c.y<GrandDeck::floor;
    const bool inside=gallery || shaft ? true : c.y>=GrandDeck::floor ?
        c.y<=GrandDeck::ceiling && GrandDeck::Inside({c.x,c.z}) :
        c.y>=ExplorerCabin::upperDeck ?
        c.y<=ExplorerCabin::upperCeiling && Wayfarer::InsideResidence({c.x,c.z},true) :
        (c.y>=ExplorerCabin::deck && x<=1.8f && c.z>ExplorerCabin::sill && c.z<=3 &&
            (c.y<=2 || (x<=1 && std::abs(c.z+2.5f)<=1))) ||
        (c.y>=CargoDeck::floor && c.y<=5.5f && (CargoDeck::Inside(glm::dvec3(c)) ||
            (x<=2 && c.z>=CargoDeck::front && c.z<=ExplorerCabin::sill)));
    if(!inside)return MaxShips;
    if(host && slot!=self){
        const auto delta=p.position*Astronomy::metresPerAu-ship.position;
        if(glm::distance(delta,glm::dmat3(ship.axes)*glm::dvec3(c))>4.+.75*glm::length(ship.velocity))return MaxShips;
    }
    return id;
}

void Session::State::ReceiveTv(unsigned slot,const Message& m,double now){
    const auto visit=m.Get<TvVisit>();
    if(!visit.serial || visit.ship>=MaxShips || visit.ship!=TvShip(host?slot:self,now) ||
       visit.generation!=ships[visit.ship].current.generation)return;
    auto& peer=peers[slot];
    auto& link=host?peer.tv:viewer;
    if(m.kind==TvAck){
        if(visit!=link.visit)return;
        if(host){
            const auto it=televisions.find(visit.ship);
            if(it!=televisions.end() && it->second.state.revision==m.seq){
                link.acknowledged=m.seq;
                link.retry=0;
            }
        }else if(m.seq && m.seq==pendingTv.state.revision){
            link.acknowledged=m.Get<TvReceipt>().revision;
            pendingTv={};
        }
        return;
    }
    if(host){
        if(visit.serial<link.visit.serial)return;
        if(m.kind==TvWatch){
            if(visit.serial>link.visit.serial)link={};
            else if(link.visit.ship!=MaxShips && visit!=link.visit)return;
            link.visit=visit;
            auto& room=televisions[visit.ship];
            if(room.generation!=visit.generation){
                room={};room.generation=visit.generation;room.state.revision=++tvSerial;
            }
            return;
        }
        if(visit!=link.visit || !televisions.contains(visit.ship))return;
    }else if(visit!=viewer.visit)return;
    if(!m.seq)return;
    // A lost acknowledgement may repeat a command. Never restart playback
    // or take control back from another viewer for a duplicate serial.
    if(m.seq>link.command){
        if(host && now<link.nextChange)return;
        TvState state;
        if(!ReadTv(m.Get<TvPacket>(),state))return;
        if(host){
            state.controller=state.url.empty()?MaxPlayers:slot;
            state.revision=++tvSerial;
            link.nextChange=now+.15;
        }else state.revision=m.seq;
        const auto delay=peers[host?slot:self].ping.Reading(now);
        televisions[visit.ship]={std::move(state),visit.generation,now-std::max(delay,0)*.0005};
        link.command=m.seq;
    }
    Message ack{};
    ack.kind=TvAck;ack.seq=m.seq;ack.slot=self;ack.recipient=slot;
    ack.ticket=m.ticket;ack.nonce=m.nonce;
    ack.Set(TvReceipt{visit,host?televisions.at(visit.ship).state.revision:m.seq});
    Send(host?peer.address:server,ack);
}

void Session::State::SyncTv(double now){
    if(!host){
        const auto id=TvShip(self,now);
        const auto generation=id<MaxShips?ships[id].current.generation:0;
        if(viewer.visit.ship!=id || viewer.visit.generation!=generation){
            televisions.clear();pendingTv={};viewer={};
            if(id<MaxShips)viewer.visit={id,generation,++tvSerial};
        }
        if(id>=MaxShips)return;
        const bool renew=now>=viewer.watchAt;
        const bool sendChange=pendingTv.state.revision && viewer.command &&
                              now>=viewer.retry && now>=viewer.nextChange;
        if(!renew && !sendChange)return;
        Message m{};
        m.ticket=ticket;m.nonce=nonce;m.slot=self;
        // Renew membership after a missed pose or a briefly empty cabin.
        // No URL or playback data is sent with a watch request.
        if(renew){
            m.kind=TvWatch;m.Set(viewer.visit);
            Send(server,m);
            viewer.watchAt=now+(viewer.command?3.:.5);
        }
        if(!sendChange)return;
        m.kind=TvChange;WriteTv(m,pendingTv,viewer.visit,now);
        Send(server,m);
        viewer.nextChange=now+.15;
        viewer.retry=now+.5;
        return;
    }
    if(televisions.empty() || now<nextTvBroadcast)return;
    nextTvBroadcast=now+PoseInterval;
    std::array<unsigned,MaxPlayers> aboard;
    for(unsigned i=0;i<MaxPlayers;++i){
        aboard[i]=TvShip(i,now);
        auto& link=peers[i].tv;
        if(link.visit.ship!=aboard[i]){
            // Reject old commands without losing the serial high-water mark.
            link.visit.ship=MaxShips;
            link.acknowledged=0;
        }
    }
    for(auto it=televisions.begin();it!=televisions.end();){
        const auto id=it->first;
        auto& room=it->second;
        if(room.generation!=ships[id].current.generation){
            it=televisions.erase(it);continue;
        }
        if(std::find(aboard.begin(),aboard.end(),id)==aboard.end()){
            // Missing pose samples must not stop the programme for everyone.
            // Never send a snapshot to someone without current membership.
            if(!room.emptySince)room.emptySince=now;
            if(now-room.emptySince>4.)it=televisions.erase(it);
            else ++it;
            continue;
        }
        room.emptySince=0;
        if(room.state.controller<MaxPlayers && aboard[room.state.controller]!=id){
            room.state.controller=MaxPlayers;room.state.revision=++tvSerial;
        }
        for(unsigned i=1;i<MaxPlayers;++i){
            auto& peer=peers[i];
            auto& link=peer.tv;
            if(aboard[i]!=id || link.visit.ship!=id || link.visit.generation!=room.generation ||
               link.acknowledged==room.state.revision || now<link.retry)continue;
            Message m{};
            m.kind=TvSnapshot;m.ticket=peer.ticket;m.nonce=peer.nonce;m.recipient=i;
            WriteTv(m,room,link.visit,now);
            Send(peer.address,m);
            link.retry=now+.5;
        }
        ++it;
    }
}

TvState Session::ShipTv(unsigned owner)const{
    if(!state || owner>=MaxShips)return {};
    // Commands and authoritative snapshots can arrive in either order.
    // Do not let an older snapshot undo a local seek or programme change.
    if(!state->host && (state->pendingTv.state.revision ||
       state->viewer.command<state->viewer.acknowledged))return {};
    const auto it=state->televisions.find(owner);
    if(it==state->televisions.end())return {};
    const auto now=Now();
    if(state->TvShip(Self(),now)!=owner || it->second.generation!=state->ships[owner].current.generation)return {};
    auto result=it->second.state;
    result.seconds=it->second.Position(now);
    return result;
}

bool Session::SetShipTv(unsigned owner,const std::string& url,double seconds,bool playing){
    const auto now=Now();
    if(!state || owner>=MaxShips || state->TvShip(Self(),now)!=owner || !(seconds>=0 && seconds<=1.e9))return false;
    auto& s=*state;
    TvRoom room;
    if(!CleanTvUrl(url,room.state.url))return false;
    room.generation=s.ships[owner].current.generation;
    if(!s.host && (s.viewer.visit.ship!=owner || s.viewer.visit.generation!=room.generation))s.SyncTv(now);
    room.state.seconds=url.empty()?0:seconds;
    room.state.playing=!url.empty() && playing;
    room.state.controller=url.empty()?MaxPlayers:Self();
    room.state.revision=++s.tvSerial;
    room.updated=now;
    if(s.host)s.televisions[owner]=std::move(room);
    else{
        s.pendingTv=std::move(room);
        s.viewer.retry=0;
    }
    return true;
}
