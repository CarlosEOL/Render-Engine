void WindowManager::ToggleDock(){
    using namespace Multiplayer;
    auto notice=[&](const char* text){ShowStatusToast(text);nextFlightStatus=glfwGetTime()+2.;};
    if(cabin.walking || replica || pilotPending){notice("Take flight control before docking");return;}
    const auto own=ShipSnapshot();
    auto ships=WorldShips();
    if(dock.Active()){
        for(const auto& visitor:session.Visitors()){
            const auto& p=visitor.pose;
            if((p.walking==dock.follower+1 && ShipDocking::OnBridge(own,p.crew)) ||
               (p.walking==dock.partner+1 && std::any_of(ships.begin(),ships.end(),[&](const auto& s){
                   return s.owner==dock.partner && ShipDocking::OnBridge(s,p.crew);
               }))){notice("Wait for the bridge to clear");return;}
        }
        if(dock.Locked()){
            const auto slot=ShipSlot(dock.partner);
            if(dock.partner==LocalShipId(slot) && unattended[slot].pilot==MaxPlayers){
                unattended[slot].open=unattended[slot].rampEnabled=unattended[slot].cargoOpen=0;
                unattended[slot].rampFoot=-ExplorerCabin::belly;
                if(session.Active())session.SetDockPort(dock.partner,false);
            }
            cargoOpen=false;
            SetAirlock(false,false);
        }
        dock={};
        cabin.ConsoleSwitch(1);
        notice("Dock released   Manual flight");
        return;
    }
    if(!ShipAllowed(ShipOwner()) || !shipPowered || pilot.grounded || pilot.passage.Active() ||
       pilot.body==WormholeTransit::MouthBody || pilot.Altitude()<55. || cabin.door>0 || cabin.open ||
       cabin.rampEnabled || cabin.ramp>0 || (carrierHull && (cargoOpen || cargoRamp>0))){
        notice("Dock above 55 m with doors closed and ramps retracted");return;
    }
    // Parked cargo moves with this hull and cannot block its own approach.
    std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
    bool blocked=false;
    double best=ShipDocking::range+1.;
    for(const auto& s:ships){
        if(!ShipDocking::InRange(own,s) || !ShipAllowed(s.owner))continue;
        const bool local=s.owner==LocalShipId(ShipSlot(s.owner));
        if(local?s.pilot!=MaxPlayers:!ShipDocking::Ready(s))continue;
        const double d=glm::distance(own.position,s.position);
        if(d>=best)continue;
        ShipDocking candidate;
        candidate.Begin(own,s,session.ShipGeneration(s.owner),local);
        if(!candidate.ClearApproach(own,s,ships)){blocked=true;continue;}
        dock=candidate;
        best=d;
    }
    if(!dock.Active()){
        notice(blocked?"Docking path blocked by another ship":
            "Dock   19-180 m   Match within 12 m/s   Other players must open doors and enable ramp");
        return;
    }
    pilot.assist=ExplorerFlight::Assist::Manual;
    pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=false;
    pilot.steering={};pilot.requestedVelocity={};pilot.rollRate=0;
    pilot.CutThrust();
    cabin.ConsoleSwitch(1);
    notice("Aligning aft ports   Alt+D to cancel");
}

bool WindowManager::FollowDock(float dt,glm::dvec3& front,glm::dvec3& viewUp){
    if(!dock.Active())return false;
    auto own=ShipSnapshot();
    auto ships=WorldShips();
    std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
    const auto slot=Multiplayer::ShipSlot(dock.partner);
    const bool local=dock.partner==LocalShipId(slot);
    for(const auto& s:ships)if(s.owner==dock.partner){
        if(replica || own.owner!=dock.follower || !ShipDocking::Compatible(own,s) ||
           !ShipAllowed(own.owner) || !ShipAllowed(s.owner) || session.ShipGeneration(s.owner)!=dock.generation ||
           (local?s.pilot!=Multiplayer::MaxPlayers:!ShipDocking::Ready(s)) ||
           !dock.Nearby(own,s,dt) || pilot.Altitude()<40.)break;
        const bool locked=dock.Locked();
        dock.elapsed+=dt;
        glm::dmat3 axes;
        dock.Pose(s,dock.elapsed,own.position,axes);
        own.axes=glm::mat3(axes);
        if(!ShipDocking::Clear(own,s,ships) || glm::length(own.position)-pilot.radius<40.)break;
        if(!locked && dock.Locked()){
            if(local){
                unattended[slot].open=unattended[slot].rampEnabled=1;
                unattended[slot].cargoOpen=s.carrier;
                unattended[slot].rampFoot=dock.bridge;
                if(session.Active())session.SetDockPort(s.owner,true);
            }
            cargoOpen=carrierHull;
            SetAirlock(true,true);
        }
        if(locked && (!s.open || !s.rampEnabled || !cabin.open || !cabin.rampEnabled) &&
           dock.elapsed>dock.duration+.5)break;
        const auto rotation=axes*glm::transpose(heading);
        heading=axes;
        front=cabin.walking?rotation*front:heading[2];
        viewUp=heading[1];
        pilot.position=own.position;
        pilot.velocity=s.velocity+glm::cross(s.angularVelocity,own.position-s.position);
        pilot.angularVelocity=s.angularVelocity;
        pilot.assist=ExplorerFlight::Assist::Manual;
        pilot.impactSpeed=0;pilot.steering={};pilot.CutThrust();
        cabin.rampFoot=dock.bridge;
        return true;
    }
    dock={};
    ShowStatusToast("Docking link lost   Manual flight");nextFlightStatus=glfwGetTime()+2;
    return false;
}

bool WindowManager::CrossDock(){
    using namespace Multiplayer;
    const auto edge=ShipDocking::Edge(carrierHull);
    if(!cabin.open || cabin.door<.999f || !cabin.rampEnabled || cabin.ramp<.999f ||
       cabin.feet.y>=edge || cabin.upper || pilot.grounded || (carrierHull && !cabin.loading))return false;
    const auto own=ShipSnapshot();
    for(const auto& s:WorldShips()){
        if(dock.Active() && s.owner!=dock.partner)continue;
        if(std::abs(cabin.feet.x)>=(carrierHull && s.carrier?CargoDeck::rampWidth*.5f-.44f:ExplorerCabin::rampHalfWidth))continue;
        const bool joined=ShipDocking::Joined(own,s);
        if(!joined && !dock.Locked())continue;
        if(!joined || !ShipAllowed(s.owner) || RescueBusy() || cabin.downed){
            cabin.feet.y=edge+.02f;
            return true;
        }
        const bool roll=glm::dot(own.axes[1],s.axes[1])<0;
        const auto feet=ShipDocking::Across(cabin.feet,carrierHull,s.carrier,roll);
        const auto savedLens=priorLens;
        const auto savedField=priorField;
        const bool bothLocal=dock.Locked() && riding==MaxShips && s.owner==LocalShipId(ShipSlot(s.owner));
        if(dock.Locked() && !bothLocal && !replica && riding==MaxShips)
            visitingDocks[activeShipSlot]=dock;
        StoreShip();
        dock={};
        EnterCabin(s,feet,cabin.thirdPerson);
        priorLens=savedLens;priorField=savedField;
        if(bothLocal){
            dock.Begin(s,own,session.ShipGeneration(own.owner));
            dock.elapsed=dock.duration;
        }
        return true;
    }
    return false;
}
