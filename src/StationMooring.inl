// Spawn previews and placement use the same sight cone and socket frame.
bool WindowManager::SnapStation(SpawnPlacement& p,const std::vector<Multiplayer::ShipState>& ships)const{
    using namespace Multiplayer;
    ShipState part;
    part.system=p.system;part.body=p.body;part.variant=SpawnCatalog::Variant(p.id);
    double best=1.e9;
    for(const auto& s:ships){
        if(s.body!=p.body || s.system!=p.system)continue;
        for(unsigned port=0;port<StationDock::PortCount(s);++port){
            const auto delta=StationDock::Port(s,port)-p.origin;
            const auto along=glm::dot(delta,p.gaze);
            // At the default 920 m stand-off the far rim is 1280 m away.
            if(along<0 || along>920.+HubRadius+1.)continue;
            const auto miss=glm::length(delta-p.gaze*along);
            if(miss>std::clamp(along*.07,8.,45.))continue;
            const double score=miss+along*.004;
            if(score>=best || !StationDock::Free(s,port,ships))continue;
            part.stationParent=std::uint8_t(s.owner);part.stationPort=std::uint8_t(port);
            StationDock::Follow(part,s);
            if(ShipDeployment::Envelope(part).Contains(p.origin,1.))continue;
            best=score;
            p.stationAnchor=s.owner;p.stationPort=port;
            p.axes=part.axes;p.position=part.position;p.velocity=part.velocity;p.angularVelocity=part.angularVelocity;
        }
    }
    return p.stationAnchor<MaxShips;
}

bool WindowManager::ChangeMooring(Multiplayer::ShipState& child,const std::vector<Multiplayer::ShipState>& ships){
    using namespace Multiplayer;
    if(child.owner>=MaxShips)return false;
    const bool module=Station(child.variant);
    if(child.Moored()){
        StationDock::Release(child);
        ShowStatusToast("Station clamps released");
    }else{
        if(module && !StationDock::Free(child,0,ships)){
            ShowStatusToast("Free the module's first socket before docking");return true;
        }
        double best=1.e9;
        ShipState selected;
        bool blocked=false;
        for(const auto& s:ships){
            if(!Station(s.variant) || s.owner==child.owner || s.body!=child.body || s.system!=child.system)continue;
            if(module && StationDock::Cycle(child.owner,s,ships))continue;
            for(unsigned port=0;port<StationDock::PortCount(s);++port){
                if(!StationDock::CanReach(child,s,port) || !StationDock::Free(s,port,ships))continue;
                if(!module){
                    const auto d=glm::distance(child.position+StationDock::Arm(child),StationDock::Port(s,port));
                    if(d>=best)continue;
                    if(StationDock::Begin(dock,child,s,port,session.ShipGeneration(s.owner),ships))best=d;
                    else blocked=true;
                    continue;
                }
                auto proposed=child;
                proposed.stationParent=std::uint8_t(s.owner);proposed.stationPort=std::uint8_t(port);
                StationDock::Follow(proposed,s);
                const auto d=glm::distance(child.position,proposed.position);
                if(d>=best)continue;
                if(fallingSuit.Active() && ShipDeployment::Envelope(proposed).Contains(fallingSuit.position,1.))continue;
                if(std::any_of(ships.begin(),ships.end(),[&](const auto& other){
                    return other.owner!=child.owner && other.owner!=s.owner && ShipDeployment::Overlap(proposed,other);
                }))continue;
                selected=proposed;best=d;
            }
        }
        if(!module){
            if(dock.stationBerth<0){
                if(blocked)ShowStatusToast("Docking path blocked   Approach from outside the berth");
                return blocked;
            }
            pilot.assist=ExplorerFlight::Assist::Manual;
            pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=pilot.launching=false;
            pilot.steering={};pilot.requestedVelocity={};pilot.rollRate=0;pilot.CutThrust();
            cabin.ConsoleSwitch(1);
            ShowDockStatus();nextFlightStatus=glfwGetTime()+.5;
            return true;
        }
        if(!selected.Moored())return false;
        child=selected;
        ShowStatusToast("Station berth "+std::to_string(child.stationPort+1)+"   Clamps engaged");
    }
    if(!module){
        pilot.stationParent=child.stationParent;pilot.stationPort=child.stationPort;
        pilot.position=child.position;pilot.velocity=child.velocity;pilot.angularVelocity=child.angularVelocity;
        pilot.assist=ExplorerFlight::Assist::Manual;pilot.stabilizing=false;pilot.CutThrust();
        heading=child.axes;
        shipAxes=glm::mat3(shipFrame*heading);
        cameraFront=shipAxes[2];cameraUp=shipAxes[1];
    }
    mooringPending[child.owner]=glfwGetTime()+.7;
    session.PublishShip(child);
    sceneCacheValid=false;nextFlightStatus=glfwGetTime()+1.8;
    return true;
}

void WindowManager::AdjustStation(){
    ExplorerDrop orbit;
    if(!fallingSuit.Active() && !OrbitAtCamera(orbit))return;
    const auto& observer=fallingSuit.Active()?fallingSuit:orbit;
    const auto gaze=glm::normalize(glm::transpose(ShipFrame(observer.body,simulationTime))*glm::dvec3(cameraFront));
    Multiplayer::ShipState* selected=nullptr;
    double nearest=1.e9;
    for(auto& s:unattended){
        if(!Multiplayer::Station(s.variant) || s.body!=observer.body || s.system!=(inStarSystem?activeSystemTarget:0))continue;
        const auto delta=s.position-observer.position;
        const auto along=glm::dot(delta,gaze);
        const auto radius=StationDock::Reach(s);
        if(along<0 || along>1200.+radius || glm::length(delta-gaze*along)>radius)continue;
        const double score=glm::length(delta-gaze*along)+along*.01;
        if(score<nearest){nearest=score;selected=&s;}
    }
    if(!selected)ShowStatusToast("Aim at one of your station sections");
    else if(!ChangeMooring(*selected,WorldShips()))ShowStatusToast("No clear station socket within 1.2 km");
}
