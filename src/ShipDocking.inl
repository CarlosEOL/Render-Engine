// Either helm can request combined flight. Clearance to walk across the
// docking seal is independent of permission to move the other hull.
bool WindowManager::DockControlAvailable()const{
    using namespace Multiplayer;
    if(!pilot.Active() || pilot.grounded || cabin.walking || replica || pilotPending ||
       dock.releaseToken || !ShipAllowed(ShipOwner()))return false;
    if(session.Active())return session.Docking(ShipOwner()).phase==DockPhase::Linked;
    if(!dock.Locked() || !dock.automaticPort)return false;
    const auto slot=ShipSlot(dock.partner);
    return dock.partner==LocalShipId(slot) && ShipDocking::Joined(ShipSnapshot(),unattended[slot]);
}

bool WindowManager::DockControlWhole()const{
    if(!pilot.Active() || replica || cabin.walking || dock.releaseToken)return false;
    if(!session.Active())return dock.Locked() && dock.pairFlight;
    const auto link=session.Docking(ShipOwner());
    return link.Controller()==ShipOwner() && link.pilot==session.Self();
}

bool WindowManager::DockControlBusy()const{
    const auto id=session.Docking(ShipOwner()).Controller();
    return id<Multiplayer::MaxShips && id!=ShipOwner();
}

bool WindowManager::DockControlPending()const{
    const auto link=session.Docking(ShipOwner());
    return link.phase==Multiplayer::DockPhase::Linked && link.Requester()==ShipOwner();
}

void WindowManager::ToggleDockControl(){
    if(!DockControlAvailable())return;
    const bool claim=!DockControlWhole() && !DockControlBusy() && !DockControlPending();
    if(claim && (!shipPowered || hullCondition.Broken())){
        ShowStatusToast("Flight power required");return;
    }
    if(session.Active()){
        const bool sent=session.SetDockControl(ShipOwner(),claim);
        ShowStatusToast(!sent?"Paired flight unavailable":claim?"Paired flight requested":"Releasing paired flight");
    }else{
        dock.pairFlight=claim;
        ShowStatusToast(claim?"Paired flight   Both ships connected":"Own ship   Coasting together");
    }
    nextFlightStatus=glfwGetTime()+1.25;
    sceneCacheValid=false;
}

// Move an idle local mate after integrating the controlling hull, in the
// same simulation tick. Never publish a pose on behalf of another pilot.
void WindowManager::SyncDockedMate(){
    using namespace Multiplayer;
    const auto link=session.Docking(ShipOwner());
    const auto partner=link.phase==DockPhase::Linked && link.Anchor()==ShipOwner()?link.Follower():
        !session.Active() && dock.Locked() && dock.pairFlight?dock.partner:MaxShips;
    if(partner>=MaxShips || partner!=LocalShipId(ShipSlot(partner)))return;
    auto& other=unattended[ShipSlot(partner)];
    if(other.body<0 || other.pilot!=MaxPlayers)return;
    ShipDocking::Follow(other,ShipSnapshot());
    session.PublishShip(other);
}

bool WindowManager::DockEngaged()const{
    if(pilot.Active() && pilot.stationParent<Multiplayer::MaxShips)return true;
    if(dock.Active())return true;
    // A pending invitation must not disable the recipient's flight controls.
    if(pilot.Active() && session.Docking(ShipOwner()).phase>=Multiplayer::DockPhase::Approved)return true;
    if(!pilot.Active() || pilot.grounded)return false;
    const auto own=ShipSnapshot();
    return ShipDocking::Ready(own) && ShipDocking::Partner(own,WorldShips())!=nullptr;
}

bool WindowManager::ShowDockStatus(){
    if(dock.stationBerth>=0){
        ShowStatusToast("Station berth "+std::to_string(dock.stationBerth+1)+
            (dock.elapsed<dock.turn && !dock.direct?"   Aligning   ":"   Final approach   ")+
            std::to_string(int(std::ceil(dock.duration-dock.elapsed)))+" s   Alt+D cancel");
        return true;
    }
    if(pilot.stationParent<Multiplayer::MaxShips){
        ShowStatusToast("Station berth "+std::to_string(pilot.stationPort+1)+"   Hold Y to walk   Alt+D release clamps");
        return true;
    }
    const auto link=session.Docking(ShipOwner());
    if(dock.releaseToken){
        ShowStatusToast("Waiting for undocking clearance");
        return true;
    }
    if(link.target==ShipOwner() && link.phase==Multiplayer::DockPhase::Requested){
        ShowStatusToast(Multiplayer::ShipPlayer(link.target)==session.Self()?
            "Docking request   Alt+D to accept and share clearance   /dock decline":"Waiting for the owner to approve docking");
        return true;
    }
    if(dock.ManualApproach()){
        const auto own=ShipSnapshot();
        const auto& target=dock.reference;
        const auto inverse=glm::transpose(glm::dmat3(own.axes));
        const auto delta=inverse*(ShipDocking::Port(target)-own.position)-dock.manualTip;
        std::ostringstream guide;
        guide<<"Manual   "<<std::fixed<<std::setprecision(2)<<glm::length(delta)<<" m   "
             <<glm::distance(ShipDocking::PortVelocity(own),ShipDocking::PortVelocity(target))<<" m/s   ";
        if(!ShipDocking::Aligned(own,target)){
            auto q=glm::normalize(glm::quat_cast(inverse*glm::dmat3(target.axes)*ShipDocking::MatingFrame(own,target)));
            if(q.w<0)q=-q;
            const auto angle=glm::axis(q)*glm::degrees(glm::angle(q));
            guide<<std::setprecision(0);
            if(std::abs(angle.y)>.5)guide<<(angle.y>0?"Left ":"Right ")<<std::abs(angle.y)<<" deg   ";
            if(std::abs(angle.x)>.5)guide<<(angle.x<0?"Up ":"Down ")<<std::abs(angle.x)<<" deg   ";
            if(std::abs(angle.z)>.5)guide<<(angle.z>0?"Roll E ":"Roll Q ")<<std::abs(angle.z)<<" deg   ";
        }else if(glm::length(delta)<.35){
            guide<<"Backspace to match velocity   ";
        }else{
            if(std::abs(delta.x)>.10)guide<<(delta.x>0?"A ":"D ")<<std::abs(delta.x)<<" m   ";
            if(std::abs(delta.y)>.10)guide<<(delta.y>0?"Space ":"Ctrl ")<<std::abs(delta.y)<<" m   ";
            if(std::abs(delta.z)>.10)guide<<(delta.z>0?"W ":"S ")<<std::abs(delta.z)<<" m   ";
        }
        ShowStatusToast(guide.str()+"Alt+D cancel");
        return true;
    }
    if(dock.waiting || link.phase==Multiplayer::DockPhase::Approved){
        ShowStatusToast(link.phase==Multiplayer::DockPhase::Approved?
            "Docking approved   Aligning ports   Alt+D to cancel":"Waiting for docking approval   Alt+D to cancel");
        return true;
    }
    if(DockControlPending()){
        ShowStatusToast("Docked   Waiting for paired flight approval   Hold F to cancel");
        return true;
    }
    if(DockControlWhole()){
        std::ostringstream status;
        status<<"Paired flight   "<<std::fixed<<std::setprecision(1)
              <<(pilot.load.fixedKg+pilot.fuel)*.001<<" t   "
              <<pilot.AvailableAcceleration(1./60.)<<" m/s^2 max   Hold F for own ship";
        ShowStatusToast(status.str());
        return true;
    }
    if(DockControlBusy()){
        ShowStatusToast(pilot.inertial?"Other helm flying   C   Enable rotation assist":"Other helm flying   C   Disable rotation assist");
        return true;
    }
    if(dock.Active() && !dock.Locked()){
        ShowStatusToast("Aligning airlocks   Alt+D to cancel");
        return true;
    }
    if(pilot.grounded || replica || !shipPowered)return false;
    const auto ships=WorldShips();
    const auto own=ShipSnapshot();
    const auto* other=ShipDocking::Partner(own,ships);
    if(!other && !dock.Active()){
        const auto point=ShipDocking::Port(own);
        double closest=ShipDocking::range*1.6;
        const Multiplayer::ShipState* station=nullptr;
        unsigned berth=0;
        for(const auto& s:ships){
            if(s.body!=own.body || s.system!=own.system || !Multiplayer::Station(s.variant))continue;
            for(unsigned i=0;i<StationDock::PortCount(s);++i){
                const auto d=glm::distance(own.position+StationDock::Arm(own),StationDock::Port(s,i));
                if(d>=closest || !StationDock::Free(s,i,ships))continue;
                closest=d;station=&s;berth=i;
            }
        }
        if(station){
            const auto socket=StationDock::Port(*station,berth);
            const double relative=glm::distance(ShipDocking::VelocityAt(own,StationDock::Arm(own)),
                ShipDocking::VelocityAt(*station,socket-station->position));
            std::ostringstream guide;
            guide<<"Station berth "<<(berth+1)<<"   "<<std::fixed<<std::setprecision(1)<<closest<<" m   "
                 <<relative<<" m/s   "<<(StationDock::CanReach(own,*station,berth)?
                    "Alt+D   Dock":"Approach within 180 m and 12 m/s");
            ShowStatusToast(guide.str());
            return true;
        }
        double distance=ShipDocking::range+1;
        for(const auto& candidate:ships){
            if(!ShipDocking::Compatible(own,candidate) || freight.Linked(own.owner,candidate.owner))continue;
            const double d=glm::distance(own.position,candidate.position);
            if(d<distance){distance=d;other=&candidate;}
        }
        if(!other)return false;
        std::ostringstream message;
        message<<(ShipDocking::Bottom(own)?"Floor":"Aft")<<" port to "
               <<(ShipDocking::Bottom(*other)?"floor":"aft")<<"   "<<std::fixed<<std::setprecision(1)
               <<glm::distance(ShipDocking::Port(own),ShipDocking::Port(*other))<<" m   "
               <<glm::distance(own.velocity,other->velocity)<<" m/s   ";
        if(!ShipDocking::InRange(own,*other))message<<"Align ports and match within 12 m/s";
        else if(cabin.door>0 || cabin.ramp>0 || cargoRamp>0)message<<"Seal doors and retract ramps";
        else{
            message<<"Alt+D manual";
            if(ShipDocking::AutoEquipped(own.carrier,own.variant))message<<"   Alt+Shift+D auto";
        }
        ShowStatusToast(message.str());
        return true;
    }
    if(!other || (carrierHull && !cabin.loading)){
        ShowStatusToast("Docking   Extending ramps   Alt+D to release");
    }else if(ShipDocking::Bottom(own) || ShipDocking::Bottom(*other)){
        ShowStatusToast(ShipDocking::Bottom(own)?"Docked   Hold Y, walk onto floor hatch   Alt+D release":
            "Docked   Hold Y, walk down airlock to lift   Alt+D release");
    }else{
        const auto name=session.ShipNickname(other->owner);
        const auto id=other->carrier && !other->variant?SpawnCatalog::Carrier:
            other->fighter?SpawnCatalog::Fighter:SpawnCatalog::VariantId(other->variant);
        ShowStatusToast("Docked to "+(name.empty()?std::string(SpawnCatalog::ShipName(id)):name)+
            "   Hold Y to walk   Alt+D to release");
    }
    return true;
}

void WindowManager::ReleaseDock(){
    pilot.load={};
    const auto own=ShipSnapshot();
    if(dock.automaticPort && dock.Active()){
        const auto slot=Multiplayer::ShipSlot(dock.partner);
        if(ShipDocking::Automatic(unattended[slot],LocalShipId(slot)) && dock.partner==LocalShipId(slot) &&
           session.ShipGeneration(dock.partner)==dock.generation){
            ShipDocking::SetPort(unattended[slot],false);
            unattended[slot].TargetGate(false);
            unattended[slot].rampFoot=-ExplorerCabin::belly;
            if(session.Active())session.SetDockPort(dock.partner,false);
        }
    }
    cargoOpen=false;
    if(ShipDocking::Bottom(own))cabin.floorDock=false;
    else SetAirlock(false,false);
    // Retain the velocity of this point on the coupled pair, including
    // rotation about the receiver. Only add the normal separation impulse.
    pilot.assist=ExplorerFlight::Assist::Manual;
    pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=false;
    pilot.requestedVelocity={};pilot.CutThrust();
    pilot.inertial=true;
    pilot.velocity+=ShipDocking::Separation(own);
    dock={};
    ShowStatusToast("Dock released   Manual flight");
    nextFlightStatus=glfwGetTime()+2.;
}

void WindowManager::ToggleDock(bool automatic){
    using namespace Multiplayer;
    auto notice=[&](const char* text){ShowStatusToast(text);nextFlightStatus=glfwGetTime()+2.;};
    if(cabin.walking || replica || pilotPending){notice("Take flight control before docking");return;}
    auto own=ShipSnapshot();
    if(!ShipAllowed(own.owner)){notice("Ship access required");return;}
    if(dock.stationBerth>=0){
        dock={};cabin.ConsoleSwitch(1);
        notice("Station approach cancelled   Manual flight");
        return;
    }
    if(own.Moored()){ChangeMooring(own,WorldShips());return;}
    if(dock.releaseToken){notice("Waiting for undocking clearance");return;}
    const auto link=session.Docking(own.owner);
    if(!dock.Active() && link.phase==DockPhase::Requested && link.target==own.owner){
        if(ShipPlayer(own.owner)!=session.Self()){notice("Only the ship owner can approve docking");return;}
        if(session.AnswerDock(link,true))notice("Docking approval sent");
        return;
    }
    auto ships=WorldShips();
    const ShipState* incoming=dock.Active()?nullptr:ShipDocking::Partner(own,ships);
    if(dock.Active() || incoming || link.token){
        const auto partner=link.token?link.Other(own.owner):dock.Active()?dock.partner:incoming->owner;
        for(const auto& visitor:session.Visitors()){
            const auto& p=visitor.pose;
            if((p.walking==own.owner+1 || p.walking==partner+1) &&
               (p.rampFoot==ShipDocking::Lift::signal || p.rampFoot==ShipDocking::Lift::signal+1)){
                notice("Wait for the docking lift to stop");return;
            }
            if((p.walking==own.owner+1 && ShipDocking::OnBridge(own,p.crew)) ||
               (p.walking==partner+1 && std::any_of(ships.begin(),ships.end(),[&](const auto& s){
                   return s.owner==partner && ShipDocking::OnBridge(s,p.crew);
               }))){notice("Wait for the bridge to clear");return;}
        }
        if(link.token)session.CancelDock(link.source,link.target,link.request);
        else if(dock.request)session.CancelDock(dock.follower,dock.partner,dock.request);
        cabin.ConsoleSwitch(1);
        if(link.phase==DockPhase::Linked){
            // The host can veto release if another crew member has just
            // stepped onto the bridge. Stay mated until it clears this token.
            dock.releaseToken=link.token;
            dock.replyBy=glfwGetTime()+1.5;
            if(!dock.Active())dock.follower=own.owner;
            notice("Waiting for undocking clearance");
        }else if(dock.Locked() || incoming)ReleaseDock();
        else{
            dock={};
            notice("Docking cancelled   Manual flight");
        }
        return;
    }
    if(!shipPowered || pilot.grounded || pilot.passage.Active() ||
       pilot.body==WormholeTransit::MouthBody || pilot.Altitude()<55. || cabin.door>0 || cabin.open ||
       cabin.rampEnabled || cabin.ramp>0 || (carrierHull && (cargoOpen || cargoRamp>0))){
        notice("Dock above 55 m with doors closed and ramps retracted");return;
    }
    if(automatic && !ShipDocking::AutoEquipped(own.carrier,own.variant)){
        notice("Manual docking only on this ship   Use Alt+D");return;
    }
    // Parked cargo moves with this hull and cannot block its own approach.
    std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
    if(ChangeMooring(own,ships))return;
    const char* reason="Dock   19-180 m   Match velocity within 12 m/s";
    double nearest=ShipDocking::range+1.;
    double best=ShipDocking::range+1.;
    for(const auto& s:ships){
        if(!ShipDocking::InRange(own,s))continue;
        const double d=glm::distance(own.position,s.position);
        if(d>=best)continue;
        auto reject=[&](const char* message){if(d<nearest){nearest=d;reason=message;}};
        const bool ownPort=!session.Active() && ShipPlayer(own.owner)==ShipPlayer(s.owner) &&
            ShipDocking::Automatic(s,LocalShipId(ShipSlot(s.owner)));
        if(session.Docking(s.owner).token || ShipDocking::Partner(s,ships)){reject("Receiving port busy");continue;}
        ShipDocking candidate;
        candidate.manual=!automatic;
        candidate.Begin(own,s,session.ShipGeneration(s.owner),ownPort);
        if(automatic && !candidate.ClearApproach(own,s,ships)){reject("Docking path blocked by another ship");continue;}
        dock=candidate;
        best=d;
    }
    if(!dock.Active()){
        notice(reason);
        return;
    }
    if(!dock.automaticPort){
        dock.request=session.RequestDock(own.owner,dock.partner,automatic);
        if(!dock.request){dock={};notice("Docking unavailable   Wait for ship sync");return;}
        dock.waiting=true;
        dock.replyBy=glfwGetTime()+3.;
        notice(ShipPlayer(own.owner)==ShipPlayer(dock.partner)?"Opening receiving port":"Docking request sent   Alt+D to cancel");
        return;
    }
    pilot.assist=ExplorerFlight::Assist::Manual;
    pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=false;
    pilot.steering={};pilot.requestedVelocity={};pilot.rollRate=0;
    pilot.CutThrust();
    cabin.ConsoleSwitch(1);
    if(dock.manual)notice("Manual docking   Align ports under 0.35 m and 0.5 m/s   Alt+D cancel");
    else notice(dock.floorLink?"Aligning floor airlock   Alt+D to cancel":"Aligning aft ports   Alt+D to cancel");
}

bool WindowManager::FollowDock(float dt,glm::dvec3& front,glm::dvec3& viewUp){
    using namespace Multiplayer;
    pilot.load={};
    if(shipVariant==SundiverHull || shipVariant==VigilHull || shipVariant==NacreHull ||
       shipVariant==ShrikeHull || shipVariant==KingfisherHull || shipVariant==LyraHull ||
       shipVariant==KiteHull || shipVariant==CirrusHull || shipVariant==IbexHull || shipVariant==SiroccoHull){
        const auto own=ShipSnapshot();
        pilot.load.fixedKg=ShipDocking::DryAndCargo(own);
        pilot.load.driveN=ShipDocking::Drive(own).newtons;
    }
    if(dock.stationBerth>=0 || (pilot.stationParent<MaxShips && !replica)){
        auto own=ShipSnapshot();
        if(dock.stationBerth>=0){
            auto ships=WorldShips();
            std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
            const auto* station=HubDeck::Find(ships,dock.partner);
            if(!dock.generation && dock.partner==LocalShipId(ShipSlot(dock.partner)))
                dock.generation=session.ShipGeneration(dock.partner);
            if(replica || !station || !shipPowered || cabin.walking || cabin.open || cabin.rampEnabled ||
               cargoOpen || !ShipAllowed(own.owner) || session.ShipGeneration(dock.partner)!=dock.generation ||
               session.Docking(own.owner).token || !StationDock::Advance(dock,own,*station,dt,ships) ||
               glm::length(own.position)-pilot.radius<40.){
                dock={};ShowStatusToast("Station approach interrupted   Check berth and clearance");
                nextFlightStatus=glfwGetTime()+2.;
                return false;
            }
            pilot.impactSpeed=0;pilot.steering={};pilot.CutThrust();
            if(own.Moored()){
                pilot.stationParent=own.stationParent;pilot.stationPort=own.stationPort;
                dock={};mooringPending[own.owner]=glfwGetTime()+.7;
                session.PublishShip(own);
                sceneCacheValid=false;
                ShowStatusToast("Station clamps engaged   Hold Y to leave the helm");
                nextFlightStatus=glfwGetTime()+2.;
            }
        }else if(!StationDock::Resolve(own,session.Ships(),unattended,LocalShipId(0))){
            pilot.stationParent=MaxShips;
            return false;
        }
        const glm::dmat3 axes(own.axes);
        front=cabin.walking?axes*glm::transpose(heading)*front:axes[2];
        viewUp=axes[1];heading=axes;
        pilot.position=own.position;pilot.velocity=own.velocity;pilot.angularVelocity=own.angularVelocity;
        return true;
    }
    const auto link=session.Docking(ShipOwner());
    if(dock.releaseToken){
        if(link.token!=dock.releaseToken){
            if(!link.token && !replica && !cabin.walking && dock.follower==ShipOwner() && ShipAllowed(ShipOwner()))
                ReleaseDock();
            else dock={};
            return false;
        }
        if(glfwGetTime()>=dock.replyBy){
            dock.releaseToken=0;
            ShowStatusToast("Still docked   Check the bridge and try again");
            nextFlightStatus=glfwGetTime()+2.;
        }
    }
    // The link endpoints keep their identities even when the opposite
    // pilot takes control. Never restart the approach on a helm handover.
    if(link.phase==DockPhase::Linked){
        if(replica){dock={};return false;}
        const auto mate=link.Other(ShipOwner());
        auto other=session.ShipById(mate);
        if(!other)return true;
        const auto slot=ShipSlot(mate);
        if(mate==LocalShipId(slot) && unattended[slot].body>=0 && other->pilot==MaxPlayers)
            other=unattended[slot];
        auto own=ShipSnapshot();
        if(!dock.Locked() || dock.partner!=mate || dock.request!=link.request || dock.automaticPort){
            dock.Begin(own,*other,session.ShipGeneration(mate),false);
            dock.request=link.request;
            dock.elapsed=dock.duration;
        }
        if(link.Anchor()==own.owner){
            if(DockControlWhole())pilot.load=ShipDocking::TowLoad(own,*other);
            return false;
        }
        ShipDocking::Follow(own,*other);
        const auto axes=glm::dmat3(own.axes);
        front=cabin.walking?axes*glm::transpose(heading)*front:axes[2];
        viewUp=axes[1];heading=axes;
        pilot.position=own.position;pilot.velocity=own.velocity;
        pilot.angularVelocity=own.angularVelocity;
        return true;
    }
    if(!dock.Active())return false;
    if(dock.Locked() && dock.request && !link.token){
        // The other helm released us. Only clear the local side. The host
        // already decided whether the bridge was empty.
        if(!replica)ReleaseDock();else dock={};
        return false;
    }
    if(!session.Active() && dock.Locked() && dock.pairFlight){
        const auto& mate=unattended[ShipSlot(dock.partner)];
        const auto own=ShipSnapshot();
        if(mate.owner==dock.partner && ShipDocking::Joined(own,mate)){
            pilot.load=ShipDocking::TowLoad(own,mate);
            return false;
        }
        dock.pairFlight=false;
    }
    auto own=ShipSnapshot();
    auto ships=WorldShips();
    std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
    const auto slot=Multiplayer::ShipSlot(dock.partner);
    for(const auto& s:ships)if(s.owner==dock.partner){
        if(!dock.generation && dock.automaticPort)dock.generation=session.ShipGeneration(s.owner);
        if(replica || own.owner!=dock.follower || !ShipDocking::Compatible(own,s) ||
           !ShipAllowed(own.owner) || session.ShipGeneration(s.owner)!=dock.generation || pilot.Altitude()<40.)break;
        if(dock.request){
            if(link.source!=own.owner || link.target!=dock.partner || link.request!=dock.request){
                if(dock.waiting && glfwGetTime()<dock.replyBy)return false;
                break;
            }
            if(dock.waiting){
                dock.replyBy=0;
                if(link.phase==DockPhase::Requested || !ShipDocking::Ready(s))return false;
                // Either hull may have moved while the owner considered the request.
                // The receiving ship is already at this frame's simulation time.
                own.position+=own.velocity*double(dt);
                dt=0;
                if(!shipPowered || cabin.open || cabin.rampEnabled || cargoOpen || !ShipDocking::InRange(own,s))break;
                dock.Begin(own,s,dock.generation,false);
                if(!dock.manual && !dock.ClearApproach(own,s,ships))break;
                dock.waiting=false;
                pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=false;
                pilot.steering={};pilot.requestedVelocity={};pilot.rollRate=0;
                pilot.CutThrust();
                cabin.ConsoleSwitch(1);
            }
        }
        if(!dock.Receiving(s,LocalShipId(slot)))break;
        const bool locked=dock.Locked();
        if(dock.ManualApproach()){
            if(!shipPowered || cabin.walking || cabin.open || cabin.rampEnabled || cargoOpen)break;
            dock.AimAt(s);
            // The receiver was sampled after its flight update. Compare at
            // a common time, without writing to the pilot's simulated pose.
            own.position+=own.velocity*double(dt);
            if(glm::distance(own.position,s.position)>ShipDocking::range+20.)break;
            if(!dock.CanLatch(own))return false;
            dock.elapsed=dock.duration;
        }else{
            if(!(dock.request && locked) && !dock.Nearby(own,s,dt))break;
            dock.elapsed+=dt;
        }
        glm::dmat3 axes;
        const auto motion=dock.Pose(s,dock.elapsed,own.position,axes);
        own.axes=glm::mat3(axes);
        if(!ShipDocking::Clear(own,s,ships) || glm::length(own.position)-pilot.radius<40.)break;
        if(!locked && dock.Locked()){
            if(dock.automaticPort){
                ShipDocking::SetPort(unattended[slot],true);
                unattended[slot].TargetGate(s.carrier!=0);
                unattended[slot].rampFoot=dock.bridge;
                if(session.Active())session.SetDockPort(s.owner,true);
            }
            cargoOpen=carrierHull;
            if(ShipDocking::Bottom(own))cabin.floorDock=true;
            else SetAirlock(true,true);
        }
        if(locked && (!ShipDocking::Deployed(s) || (s.carrier && !s.cargoOpen) ||
           !ShipDocking::Deployed(own) || (carrierHull && !cargoOpen)) &&
           dock.elapsed>dock.duration+.5)break;
        const auto rotation=axes*glm::transpose(heading);
        heading=axes;
        front=cabin.walking?rotation*front:heading[2];
        viewUp=heading[1];
        pilot.position=own.position;
        pilot.velocity=motion.velocity;
        pilot.angularVelocity=motion.angularVelocity;
        pilot.assist=ExplorerFlight::Assist::Manual;
        pilot.impactSpeed=0;pilot.steering={};pilot.CutThrust();
        cabin.rampFoot=dock.bridge;
        if(dock.request)session.SetDockApproach(own,s);
        return true;
    }
    if(dock.request)session.CancelDock(dock.follower,dock.partner,dock.request);
    ShowStatusToast(dock.waiting?"Docking declined, expired or unavailable":"Docking link lost   Manual flight");
    cabin.floorDock=false;
    dock={};nextFlightStatus=glfwGetTime()+2;
    return false;
}

bool WindowManager::CrossDock(){
    using namespace Multiplayer;
    const auto edge=ShipDocking::Edge(carrierHull);
    if(cabin.inPortLift || !cabin.open || cabin.door<.999f || !cabin.rampEnabled || cabin.ramp<.999f ||
       cabin.feet.y>=edge || cabin.upper || cabin.ring.aboard || pilot.grounded || (carrierHull && !cabin.loading))return false;
    const auto own=ShipSnapshot();
    if(ShipDocking::Bottom(own))return false; // The rear EVA ramp is independent.
    const auto link=session.Docking(own.owner);
    const auto partner=dock.Locked()?dock.partner:link.phase==DockPhase::Linked?link.Other(own.owner):MaxShips;
    auto stop=[&](){
        // Remove only the rejected travel. The walker can still back up
        // or move sideways into the narrower of the two openings.
        cabin.suit.ConstrainMotion({0,cabin.feet.y-edge},{});
        cabin.feet.y=edge;
        return false;
    };
    for(const auto& s:WorldShips()){
        if(partner<MaxShips && s.owner!=partner)continue;
        if(!ShipDocking::Joined(own,s))continue;
        const auto halfWidth=carrierHull && s.carrier?CargoDeck::rampWidth*.5f-.44f:ExplorerCabin::rampHalfWidth-.44f;
        if(ShipDocking::Bottom(s) || !ShipDocking::Stable(own,s) || std::abs(cabin.feet.x)>halfWidth ||
           RescueBusy() || cabin.downed || dock.releaseToken)return stop();
        const bool roll=ShipDocking::Rolled(own,s);
        auto suit=cabin.suit;
        const auto gait=cabin.gait;
        const auto feet=ShipDocking::Across(cabin.feet,carrierHull,s.carrier,roll);
        ChangeDeck(own,s,feet);
        const auto from=ShipDocking::Tip(own,own.rampFoot),to=ShipDocking::Tip(s,s.rampFoot);
        if(roll){
            // The opposite ceiling is the new floor. Release the old stance
            // and let gravity or the boots pick up the new support.
            const float height=float(to.y+from.y)-suit.Height();
            const auto v=suit.Velocity();
            // A grounded walker pushes off toward the opposite deck in
            // free fall. Without that impulse the boots stay beyond reach.
            const float vertical=!suit.Airborne() && !suitFlight && !cabin.gravity?-.7f:-suit.VerticalSpeed();
            cabin.suit.SetAirborneMotion(height,{v.x,vertical,-v.y});
            deckAlignTime=.82f;
        }else{
            suit.ReverseDeck(float(to.y-from.y));
            cabin.suit=suit;
        }
        cabin.gait=gait;
        SyncCameraAngles();
        // EnterCabin initially placed the eye at the default standing height.
        auto& eye=inStarSystem?starSystem.camera:cameraPos;
        eye=ShipCenter(pilot.body,simulationTime)+shipFrame*(pilot.position+heading*glm::dvec3(cabin.Eye()))/Astronomy::metresPerAu;
        return true;
    }
    return partner<MaxShips?stop():false;
}

#include "PortLift.inl"
