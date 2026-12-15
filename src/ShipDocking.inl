// Only the approaching ship owns the flight controller. Either helm can
// recognize a mated port and release its own half of the connection.
bool WindowManager::DockEngaged()const{
    if(dock.Active())return true;
    // A pending invitation must not disable the recipient's flight controls.
    if(pilot.Active() && session.Docking(ShipOwner()).phase>=Multiplayer::DockPhase::Approved)return true;
    if(!pilot.Active() || pilot.grounded)return false;
    const auto own=ShipSnapshot();
    return ShipDocking::Ready(own) && ShipDocking::Partner(own,WorldShips())!=nullptr;
}

bool WindowManager::ShowDockStatus(){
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
    if(dock.waiting || link.phase==Multiplayer::DockPhase::Approved){
        ShowStatusToast(link.phase==Multiplayer::DockPhase::Approved?
            "Docking approved   Aligning ports   Alt+D to cancel":"Waiting for docking approval   Alt+D to cancel");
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
        else if(Multiplayer::ShipPlayer(own.owner)!=Multiplayer::ShipPlayer(other->owner))message<<"Alt+D   Request docking";
        else message<<"Alt+D   Dock";
        ShowStatusToast(message.str());
        return true;
    }
    if(!other || (carrierHull && !cabin.loading)){
        ShowStatusToast("Docking   Extending ramps   Alt+D to release");
    }else if(ShipDocking::Bottom(own) || ShipDocking::Bottom(*other)){
        ShowStatusToast(ShipDocking::Bottom(own)?"Docked   Hold Y, then F on floor hatch   Alt+D release":
            "Docked   Hold Y, then F at end of airlock   Alt+D release");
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
    const auto own=ShipSnapshot();
    if(dock.automaticPort && dock.Active()){
        const auto slot=Multiplayer::ShipSlot(dock.partner);
        if(ShipDocking::Automatic(unattended[slot],LocalShipId(slot)) && dock.partner==LocalShipId(slot) &&
           session.ShipGeneration(dock.partner)==dock.generation){
            ShipDocking::SetPort(unattended[slot],false);
            unattended[slot].cargoOpen=0;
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

void WindowManager::ToggleDock(){
    using namespace Multiplayer;
    auto notice=[&](const char* text){ShowStatusToast(text);nextFlightStatus=glfwGetTime()+2.;};
    if(cabin.walking || replica || pilotPending){notice("Take flight control before docking");return;}
    const auto own=ShipSnapshot();
    if(!ShipAllowed(own.owner)){notice("Ship access required");return;}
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
    // Parked cargo moves with this hull and cannot block its own approach.
    std::erase_if(ships,[&](const auto& s){return freight.Linked(own.owner,s.owner);});
    const char* reason="Dock   19-180 m   Match velocity within 12 m/s";
    double nearest=ShipDocking::range+1.;
    double best=ShipDocking::range+1.;
    for(const auto& s:ships){
        if(!ShipDocking::InRange(own,s))continue;
        const double d=glm::distance(own.position,s.position);
        if(d>=best)continue;
        auto reject=[&](const char* message){if(d<nearest){nearest=d;reason=message;}};
        const bool automatic=ShipPlayer(own.owner)==ShipPlayer(s.owner) &&
            ShipDocking::Automatic(s,LocalShipId(ShipSlot(s.owner)));
        if(session.Docking(s.owner).token || ShipDocking::Partner(s,ships)){reject("Receiving port busy");continue;}
        ShipDocking candidate;
        candidate.Begin(own,s,session.ShipGeneration(s.owner),automatic);
        if(!candidate.ClearApproach(own,s,ships)){reject("Docking path blocked by another ship");continue;}
        dock=candidate;
        best=d;
    }
    if(!dock.Active()){
        notice(reason);
        return;
    }
    if(!dock.automaticPort){
        dock.request=session.RequestDock(own.owner,dock.partner);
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
    notice(dock.floorLink?"Aligning floor airlock   Alt+D to cancel":"Aligning aft ports   Alt+D to cancel");
}

bool WindowManager::FollowDock(float dt,glm::dvec3& front,glm::dvec3& viewUp){
    if(dock.releaseToken){
        const auto link=session.Docking(ShipOwner());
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
    if(!dock.Active()){
        // A new pilot may take the helm on an already coupled follower.
        if(replica || !ShipDocking::Deployed(ShipSnapshot()))return false;
        const auto link=session.Docking(ShipOwner());
        if(link.phase!=Multiplayer::DockPhase::Linked || link.source!=ShipOwner())return false;
        const auto target=session.ShipById(link.target);
        if(!target || !ShipDocking::Ready(*target))return false;
        dock.Begin(ShipSnapshot(),*target,session.ShipGeneration(link.target),false);
        dock.request=link.request;
        dock.elapsed=dock.duration;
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
            using namespace Multiplayer;
            const auto link=session.Docking(own.owner);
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
                if(!dock.ClearApproach(own,s,ships))break;
                dock.waiting=false;
                pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=false;
                pilot.steering={};pilot.requestedVelocity={};pilot.rollRate=0;
                pilot.CutThrust();
                cabin.ConsoleSwitch(1);
            }
        }
        if(!dock.Receiving(s,LocalShipId(slot)) ||
           (!(dock.request && dock.Locked()) && !dock.Nearby(own,s,dt)))break;
        const bool locked=dock.Locked();
        dock.elapsed+=dt;
        glm::dmat3 axes;
        const auto motion=dock.Pose(s,dock.elapsed,own.position,axes);
        own.axes=glm::mat3(axes);
        if(!ShipDocking::Clear(own,s,ships) || glm::length(own.position)-pilot.radius<40.)break;
        if(!locked && dock.Locked()){
            if(dock.automaticPort){
                ShipDocking::SetPort(unattended[slot],true);
                unattended[slot].cargoOpen=s.carrier;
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
    if(!cabin.open || cabin.door<.999f || !cabin.rampEnabled || cabin.ramp<.999f ||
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
            const float height=suit.Airborne()?std::min(cabin.HeightLimit(feet),float(to.y+from.y)-suit.Height()):
                cabin.suit.Height();
            const auto v=suit.Velocity();
            cabin.suit.SetAirborneMotion(height,{v.x,suit.Airborne()?-suit.VerticalSpeed():0.f,-v.y});
        }else{
            suit.ReverseDeck(float(to.y-from.y));
            cabin.suit=suit;
        }
        cabin.gait=gait;
        // EnterCabin initially placed the eye at the default standing height.
        auto& eye=inStarSystem?starSystem.camera:cameraPos;
        eye=ShipCenter(pilot.body,simulationTime)+shipFrame*(pilot.position+heading*glm::dvec3(cabin.Eye()))/Astronomy::metresPerAu;
        return true;
    }
    return partner<MaxShips?stop():false;
}

#include "PortLift.inl"
