// Session::State. A request reserves two hull generations. Only the host
// creates a link, and access is derived from that link, never copied to cards.
DockCommand dockCommand{};
std::array<unsigned,MaxPlayers> lastDock{};
unsigned nextDock=0,seenDock=0;
double dockRepeat=0;
DockJets jets{};
double jetsUntil=0;
struct JetBudget {
    unsigned token=0,authority=0;
    double sampled=0,seconds=0;
};
std::array<JetBudget,MaxPlayers> jetBudget{};
std::array<bool,MaxShips> automaticDock{};
struct PortSample {glm::dvec3 position,velocity;double time;};
std::array<std::vector<PortSample>,MaxShips> portHistory;

unsigned SendDock(DockVerb verb,unsigned from,unsigned to,unsigned token){
    if(from>=MaxShips || to>=MaxShips || from==to)return 0;
    const auto a=ships[from].current.generation,b=ships[to].current.generation;
    if(!a || !b)return 0;
    dockCommand={dockCommand.serial+1,a,b,token,std::uint8_t(from),std::uint8_t(to),verb};
    dockRepeat=Now()+1.5;
    return dockCommand.serial;
}
unsigned DockToken(){
    if(!++nextDock)++nextDock;
    return nextDock;
}
// An Endurance may be deployed with its Ranger attached. Register only at
// creation, never by proximity after an intentional undock.
void RegisterMountedRanger(unsigned id){
    const auto& added=ships[id].current.ship;
    if(added.Moored() || (added.variant!=RangerHull && added.variant!=EnduranceHull) || !ShipDocking::Ready(added))return;
    for(unsigned other:ActiveShipIds()){
        if(other==id || ShipPlayer(other)!=ShipPlayer(id) || ships[other].dock.token)continue;
        const auto& partner=ships[other].current.ship;
        if(partner.variant!=(added.variant==RangerHull?EnduranceHull:RangerHull) ||
           !ShipDocking::Joined(added,partner) || !ShipDocking::Stable(added,partner))continue;
        DockStatus link;
        link.token=link.request=DockToken();
        link.source=std::uint8_t(added.variant==EnduranceHull?id:other);
        link.target=std::uint8_t(added.variant==RangerHull?id:other);
        link.phase=DockPhase::Linked;
        ships[id].dock=ships[other].dock=link;
        return;
    }
}
bool DockPromptBusy(unsigned player)const{
    for(unsigned id:ActiveShipIds())if(ships[id].dock.OfferedTo(player))return true;
    return false;
}
static void ReleaseStation(ShipRecord& record){
    StationDock::Release(record.current.ship);
    ++record.current.authority;
    record.previous=record.current.ship;
}
void ReleaseChildren(unsigned parent){
    // Breaking one joint does not disassemble the rest of a module chain.
    for(unsigned id:ActiveShipIds())
        if(ships[id].current.ship.stationParent==parent)ReleaseStation(ships[id]);
}
bool SocketAvailable(const ShipState& child)const{
    for(unsigned id:ActiveShipIds()){
        const auto& other=ships[id].current.ship;
        if(other.stationParent==child.stationParent && other.stationPort==child.stationPort)return false;
        // A previously independent hub may already be using its own socket zero.
        if(other.stationParent==child.owner && !other.stationPort)return false;
    }
    unsigned ancestor=child.stationParent;
    for(unsigned i=0;i<MaxShips && ancestor<MaxShips;++i){
        if(ancestor==child.owner)return false;
        ancestor=ships[ancestor].current.ship.stationParent;
    }
    return ancestor==MaxShips;
}
static bool InStationRange(const ShipState& child,const ShipState& parent,unsigned port){
    if(StationDock::CanReach(child,parent,port))return true;
    // At orbital speeds one snapshot of lag exceeds the capture radius.
    // Check the parent's recent trajectory without broadening that radius.
    const auto socket=StationDock::Port(parent,port);
    const auto offset=socket-(Station(child.variant)?child.position:ShipDocking::Port(child));
    const double age=glm::dot(offset,parent.velocity)/std::max(1.,glm::dot(parent.velocity,parent.velocity));
    auto prior=parent;
    prior.position-=parent.velocity*std::clamp(age,-.2,.4);
    return StationDock::CanReach(child,prior,port);
}
bool ApplyStation(const ShipRecord& record,ShipFrame& next,unsigned generation)const{
    const auto& old=record.current.ship;
    auto& child=next.ship;
    if(record.dock.token)return false;
    if(!child.Moored()){
        if(old.Moored()){
            // A release starts at the captured pose, never a client-supplied location.
            child.stationParent=old.stationParent;
            child.stationPort=old.stationPort;
            StationDock::Follow(child,ships[old.stationParent].current.ship);
            StationDock::Release(child);
            ++next.authority;
        }
        return !Station(child.variant) || BodyClearance(child.system,child.body,glm::length(child.position));
    }
    const auto& anchor=ships[child.stationParent];
    const auto& parent=anchor.current.ship;
    if(!generation || generation!=anchor.current.generation || anchor.dock.token ||
       !StationDock::ValidPort(parent,child.stationPort) ||
       parent.system!=child.system || parent.body!=child.body)return false;
    if(old.Moored()){
        if(old.stationParent!=child.stationParent || old.stationPort!=child.stationPort)return false;
    }else{
        if(!record.current.generation && !Station(child.variant))return false;
        // The submitted child may already be snapped. Validate against the
        // last free pose so a distant ship cannot claim a port by teleporting.
        const auto& free=record.current.generation?old:child;
        if(!InStationRange(free,parent,child.stationPort) || !SocketAvailable(child))return false;
        ++next.authority;
    }
    StationDock::Follow(child,parent);
    return true;
}
void AdvanceStations(){
    // Traverse root-first once per broadcast, regardless of owner or spawn order.
    std::array<bool,MaxShips> done{};
    std::array<std::uint8_t,MaxShips> chain;
    for(unsigned id:ActiveShipIds()){
        unsigned n=0;
        while(!done[id] && ships[id].current.ship.Moored()){
            done[id]=true;
            chain[n++]=std::uint8_t(id);
            id=ships[id].current.ship.stationParent;
        }
        while(n){
            auto& child=ships[chain[--n]].current.ship;
            StationDock::Follow(child,ships[child.stationParent].current.ship);
        }
    }
}
void SampleStation(ShipState& child,double now)const{
    // Sample the same interpolated root for every socket. Interpolating each
    // part independently introduces visible drift when the station rotates.
    std::array<std::uint8_t,MaxShips> chain;
    unsigned id=child.stationParent,n=0;
    while(id<MaxShips && n<MaxShips){
        const auto& parent=ships[id].current;
        if(!parent.generation || !Station(parent.ship.variant))break;
        if(!parent.ship.Moored()){
            auto root=ships[id].Sample(self,now);
            while(n){
                auto part=ships[chain[--n]].current.ship;
                StationDock::Follow(part,root);
                root=part;
            }
            StationDock::Follow(child,root);
            return;
        }
        chain[n++]=std::uint8_t(id);
        id=parent.ship.stationParent;
    }
    // A snapshot of a child may arrive before its parent.
    child.stationParent=MaxShips;child.stationPort=0;
}
bool Piloting(unsigned player,unsigned id)const{
    if(id>=MaxShips || player>=MaxPlayers)return false;
    const auto& record=ships[id];
    return record.current.ship.pilot==player && record.Allows(player) &&
        requests[player].helm==id && requests[player].helmGeneration==record.current.generation;
}
static double JetRate(const ShipState& hull){
    return ShipDocking::jetFraction*ShipDocking::Drive(hull).newtons/ExplorerFlight::exhaustMps;
}
bool CanJet(unsigned slot,const DockJets& use)const{
    if(!use.token || use.driver>=MaxShips || slot>=MaxPlayers)return false;
    const auto& helm=ships[use.driver];
    const auto& link=helm.dock;
    if(link.token!=use.token || link.Controller()!=use.driver || link.Follower()>=MaxShips ||
       link.pilot!=slot || helm.current.ship.pilot!=slot || !helm.current.ship.powered ||
       helm.current.authority!=use.authority)return false;
    const auto& mate=ships[link.Follower()];
    const auto& hull=mate.current.ship;
    return mate.dock.token==use.token && mate.current.authority==use.mateAuthority &&
        hull.powered && !hull.inertial && hull.fuel>0;
}
bool PendingJets(double now)const{
    return now<jetsUntil && CanJet(self,jets) &&
        jets.remaining<ships[ships[jets.driver].dock.Follower()].current.ship.fuel;
}
void ApplyJets(unsigned slot,const DockJets& use,double now){
    if(!CanJet(slot,use) || !Piloting(slot,use.driver))return;
    auto& mate=ships[ships[use.driver].dock.Follower()].current.ship;
    if(!(use.remaining>=0 && use.remaining<mate.fuel))return;
    // The assisted ship may belong to another player. Limit the burn to
    // elapsed full jet thrust, allowing a short burst for network jitter.
    auto& budget=jetBudget[slot];
    if(budget.token!=use.token || budget.authority!=use.authority)
        budget={use.token,use.authority,now,.15};
    budget.seconds=std::clamp(budget.seconds+now-budget.sampled,0.,.6);
    budget.sampled=now;
    const double seconds=(mate.fuel-use.remaining)/JetRate(mate);
    if(seconds>budget.seconds+1e-6)return;
    budget.seconds-=seconds;
    mate.fuel=use.remaining;
}
void SetPairControl(DockStatus link,DockStatus::Control next){
    auto& source=ships[link.source];
    auto& target=ships[link.target];
    const auto old=link.Controller();
    link.control=next;
    if(next==DockStatus::Control::Local)link.pilot=MaxPlayers;
    if(old!=link.Controller()){
        // Resolve the old constraint before reversing it. In-flight packets
        // from the last helm must not rewind the newly driving hull.
        ShipDocking::Follow(ships[source.dock.Follower()].current.ship,ships[source.dock.Anchor()].current.ship);
        for(auto* record:{&source,&target}){
            ++record->current.authority;
            record->current.ship.thrust={};
            record->current.ship.throttle=0;
            record->previous=record->current.ship;
        }
    }
    source.dock=target.dock=link;
}
void PairCommand(unsigned slot,const DockCommand& cmd,DockStatus link,double now){
    using Control=DockStatus::Control;
    if(cmd.token!=link.token || link.Other(cmd.from)!=cmd.to)return;
    if(cmd.verb==DockVerb::Self){
        // Either occupied helm can veto shared flight at any time.
        if(link.control!=Control::Local && Piloting(slot,cmd.from))SetPairControl(link,Control::Local);
        return;
    }
    if(cmd.verb==DockVerb::Pair){
        if(link.control!=Control::Local || !Piloting(slot,cmd.from) || !ships[cmd.from].current.ship.powered)return;
        link.pilot=std::uint8_t(slot);
        const bool source=cmd.from==link.source;
        if(ShipPlayer(cmd.from)==ShipPlayer(cmd.to)){
            SetPairControl(link,source?Control::Source:Control::Target);
            return;
        }
        link.control=source?Control::AskSource:Control::AskTarget;
        if(DockPromptBusy(ShipPlayer(link.Recipient())))return;
        // A fresh nonce for each vote binds the owner's click to this
        // pilot, this link and this request. The docking serial stays put.
        link.token=DockToken();
        ships[link.source].dock=ships[link.target].dock=link;
        ships[link.source].dockUntil=now+30.;
        return;
    }
    if(!link.OfferedTo(slot))return;
    if(cmd.verb==DockVerb::Decline)SetPairControl(link,Control::Local);
    else if(cmd.verb==DockVerb::Accept && now<ships[link.source].dockUntil && Piloting(link.pilot,link.Requester()) &&
            ships[link.Requester()].current.ship.powered)
        SetPairControl(link,link.Requester()==link.source?Control::Source:Control::Target);
}
void ReleaseDock(DockStatus link,bool withdraw=false){
    portHistory[link.source].clear();
    automaticDock[link.source]=false;
    for(auto id:{link.source,link.target}){
        auto& record=ships[id];
        if(record.dock.token!=link.token)continue;
        record.dock={};
        record.approach={};
        if(link.phase>=DockPhase::Approved)record.current.ship.floorDock=0;
        if(link.phase!=DockPhase::Linked)continue;
        if(withdraw){
            // An unattended mate has no pilot to retract its side. Close
            // only the coupling in use and fence off pre-release motion.
            ShipDocking::SetPort(record.current.ship,false);
            if(record.current.ship.carrier)record.current.ship.cargoOpen=0;
            ++record.current.authority;
            record.previous=record.current.ship;
        }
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
    history.push_back({ShipDocking::Port(b),ShipDocking::PortVelocity(b),now});
    if(ShipDocking::Joined(a,b) && ShipDocking::Stable(a,b))return true;
    if(!ShipDocking::Ready(a) || !ShipDocking::Aligned(a,b) ||
       glm::distance(a.velocity,b.velocity)>ShipDocking::speed)return false;
    const auto point=ShipDocking::Port(a);
    for(size_t i=1;i<history.size();++i){
        const auto start=history[i-1].position;
        const auto travel=history[i].position-start;
        const auto t=glm::clamp(glm::dot(point-start,travel)/std::max(1.e-10,glm::dot(travel,travel)),0.,1.);
        if(glm::distance(point,start+t*travel)>=.35)continue;
        // Compare velocity at the same historical point as the port. A
        // common acceleration during network transit is not closing speed.
        const auto velocity=glm::mix(history[i-1].velocity,history[i].velocity,t);
        if(ShipDocking::StableAgainst(a,b,velocity))return true;
    }
    return false;
}
void ApproveDock(DockStatus link,double now){
    link.phase=DockPhase::Approved;
    auto& source=ships[link.source];
    auto& target=ships[link.target];
    target.dock=source.dock=link;
    source.dockUntil=now+(automaticDock[link.source]?35.:240.);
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
        if(cmd.token>1 || (cmd.token && !ShipDocking::AutoEquipped(a.carrier,a.variant)))return;
        if(from.dock.token || to.dock.token || a.pilot!=slot || !from.Allows(slot) ||
           !a.powered || a.open || a.rampEnabled || a.cargoOpen || !ShipDocking::InRange(a,b))return;
        // A single outstanding prompt per recipient makes /dock accept unambiguous.
        if(DockPromptBusy(receiver))return;
        for(unsigned id:ActiveShipIds()){
            if(ShipDocking::Joined(b,ships[id].current.ship))return;
        }
        automaticDock[cmd.from]=cmd.token!=0;
        from.dock=to.dock={DockToken(),cmd.serial,cmd.from,cmd.to,std::uint8_t(slot),DockStatus::Control::Local,DockPhase::Requested};
        from.dockUntil=now+30.;
        if(ShipPlayer(cmd.from)==receiver)ApproveDock(from.dock,now);
        return;
    }
    const auto link=from.dock;
    if(!link.token || link.token!=to.dock.token)return;
    if(link.phase==DockPhase::Linked && cmd.verb!=DockVerb::Cancel){
        PairCommand(slot,cmd,link,now);
        return;
    }
    if(link.source!=cmd.from || link.target!=cmd.to)return;
    if(cmd.verb==DockVerb::Cancel){
        if(cmd.token!=link.request || (slot!=link.pilot && slot!=receiver && slot!=ShipPlayer(cmd.from) &&
           slot!=a.pilot && slot!=b.pilot))return;
        if(link.phase==DockPhase::Linked && (BridgeOccupied(a) || BridgeOccupied(b)))return;
        ReleaseDock(link,true);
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
        if(linked){
            if(link.control!=DockStatus::Control::Local){
                const bool pending=link.Requester()<MaxShips;
                const auto driver=pending?link.Requester():link.Controller();
                if((pending && now>=from.dockUntil) || !Piloting(link.pilot,driver) ||
                   !ships[driver].current.ship.powered)
                    SetPairControl(link,DockStatus::Control::Local);
            }
            // Once latched, the seal is a physical constraint. Derive the
            // follower even if its owner hasn't sent a motion packet lately.
            ShipDocking::Follow(ships[from.dock.Follower()].current.ship,ships[from.dock.Anchor()].current.ship);
        }else if(PortsMeet(a,b,now)){
            from.dock.phase=to.dock.phase=DockPhase::Linked;
            from.dock.pilot=to.dock.pilot=MaxPlayers;
            ShipDocking::Follow(from.current.ship,b);
            portHistory[id].clear();
        }
    }
}
