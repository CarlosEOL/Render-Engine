// Session::State. A request reserves two hull generations. Only the host
// creates a link, and access is derived from that link, never copied to cards.
DockCommand dockCommand{};
std::array<unsigned,MaxPlayers> lastDock{};
unsigned nextDock=0,seenDock=0;
double dockRepeat=0;
struct PortSample {glm::dvec3 position;double time;};
std::array<std::vector<PortSample>,MaxShips> portHistory;

unsigned SendDock(DockVerb verb,unsigned from,unsigned to,unsigned token){
    if(from>=MaxShips || to>=MaxShips || from==to)return 0;
    const auto a=ships[from].current.generation,b=ships[to].current.generation;
    if(!a || !b)return 0;
    dockCommand={dockCommand.serial+1,a,b,token,std::uint8_t(from),std::uint8_t(to),verb};
    dockRepeat=Now()+1.5;
    return dockCommand.serial;
}
void ReleaseDock(DockStatus link){
    portHistory[link.source].clear();
    for(auto id:{link.source,link.target}){
        auto& record=ships[id];
        if(record.dock.token!=link.token)continue;
        record.dock={};
        if(link.phase>=DockPhase::Approved)record.current.ship.floorDock=0;
        if(link.phase!=DockPhase::Linked)continue;
        // Only withdraw seats that depended on the borrowed clearance.
        for(unsigned i=0;i<MaxPlayers;++i)
            if(seats[i].ship==id && !record.Allows(i))seats[i]={};
        const auto pilot=record.current.ship.pilot;
        if(pilot<MaxPlayers && !record.Allows(pilot))record.Assign(MaxPlayers);
    }
}
bool PortsMeet(const ShipState& a,const ShipState& b,double now){
    auto& history=portHistory[a.owner];
    if(!ShipDocking::Ready(b)){history.clear();return false;}
    // The follower targets an interpolated receiver snapshot. Check against
    // the short path actually broadcast, without increasing docking radius.
    std::erase_if(history,[&](const auto& sample){return now-sample.time>.4;});
    history.push_back({ShipDocking::Port(b),now});
    if(ShipDocking::Joined(a,b))return true;
    if(!ShipDocking::Ready(a) || !ShipDocking::Aligned(a,b) ||
       glm::distance(a.velocity,b.velocity)>ShipDocking::speed)return false;
    const auto point=ShipDocking::Port(a);
    for(size_t i=1;i<history.size();++i){
        const auto start=history[i-1].position;
        const auto travel=history[i].position-start;
        const auto t=glm::clamp(glm::dot(point-start,travel)/std::max(1.e-10,glm::dot(travel,travel)),0.,1.);
        if(glm::distance(point,start+t*travel)<.35)return true;
    }
    return false;
}
void ApproveDock(DockStatus link,double now){
    link.phase=DockPhase::Approved;
    auto& source=ships[link.source];
    auto& target=ships[link.target];
    target.dock=source.dock=link;
    source.dockUntil=now+35.;
    auto& port=target.current.ship;
    ShipDocking::SetPort(port,true);
    port.cargoOpen=port.carrier;
}
void ApplyDock(unsigned slot,const DockCommand& cmd,double now){
    if(!cmd.serial || cmd.serial<=lastDock[slot])return;
    lastDock[slot]=cmd.serial;
    if(cmd.from>=MaxShips || cmd.to>=MaxShips || cmd.from==cmd.to)return;
    auto& from=ships[cmd.from];
    auto& to=ships[cmd.to];
    if(!cmd.fromGeneration || !cmd.toGeneration ||
       from.current.generation!=cmd.fromGeneration || to.current.generation!=cmd.toGeneration)return;
    const auto& a=from.current.ship;
    const auto& b=to.current.ship;
    const auto receiver=ShipPlayer(cmd.to);
    if(cmd.verb==DockVerb::Request){
        if(from.dock.token || to.dock.token || a.pilot!=slot || !from.Allows(slot) ||
           !a.powered || a.open || a.rampEnabled || a.cargoOpen || !ShipDocking::InRange(a,b))return;
        // A single outstanding prompt per recipient makes /dock accept unambiguous.
        for(unsigned id:ActiveShipIds()){
            const auto& offer=ships[id].dock;
            if(offer.phase==DockPhase::Requested && ShipPlayer(offer.target)==receiver)return;
            if(ShipDocking::Joined(b,ships[id].current.ship))return;
        }
        if(!++nextDock)++nextDock;
        from.dock=to.dock={nextDock,cmd.serial,cmd.from,cmd.to,std::uint8_t(slot),DockPhase::Requested};
        from.dockUntil=now+30.;
        if(ShipPlayer(cmd.from)==receiver)ApproveDock(from.dock,now);
        return;
    }
    const auto link=from.dock;
    if(!link.token || link.token!=to.dock.token || link.source!=cmd.from || link.target!=cmd.to)return;
    if(cmd.verb==DockVerb::Cancel){
        if(cmd.token!=link.request || (slot!=link.pilot && slot!=receiver && slot!=ShipPlayer(cmd.from) &&
           slot!=a.pilot && slot!=b.pilot))return;
        if(link.phase==DockPhase::Linked && (BridgeOccupied(a) || BridgeOccupied(b)))return;
        ReleaseDock(link);
    }else if(slot==receiver && cmd.token==link.token && link.phase==DockPhase::Requested){
        if(cmd.verb==DockVerb::Decline)ReleaseDock(link);
        else if(cmd.verb==DockVerb::Accept && now<from.dockUntil && a.pilot==link.pilot &&
                from.Allows(a.pilot) && ShipDocking::InRange(a,b))ApproveDock(link,now);
    }
}
void AdvanceDocks(double now){
    for(unsigned id:ActiveShipIds()){
        auto& from=ships[id];
        const auto link=from.dock;
        if(!link.token || link.source!=id)continue;
        auto& to=ships[link.target];
        const auto& a=from.current.ship;
        const auto& b=to.current.ship;
        const bool linked=link.phase==DockPhase::Linked;
        if(to.dock.token!=link.token || !ShipDocking::Compatible(a,b) ||
           (!linked && (now>=from.dockUntil || a.pilot!=link.pilot || !from.Allows(link.pilot))) ||
           (link.phase==DockPhase::Requested && !ShipDocking::InRange(a,b))){
            ReleaseDock(link);
            continue;
        }
        if(link.phase==DockPhase::Requested)continue;
        if(!ShipDocking::Deployed(b) || (linked && (!ShipDocking::Ready(a) || !ShipDocking::Ready(b)))){
            ReleaseDock(link);
            continue;
        }
        if(PortsMeet(a,b,now)){
            from.dock.phase=to.dock.phase=DockPhase::Linked;
            from.dockUntil=now+.6;
        }else if(linked && now>=from.dockUntil)ReleaseDock(link);
    }
}
