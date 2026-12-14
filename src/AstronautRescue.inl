// Rescue actions reuse the same hold-to-interact pointer as the cockpit.
// Both endpoints are in the rotating planet frame, even at high time rates.
bool WindowManager::RescueSurface() const {
    return astronaut.active && !eva.active && !driving && !pilot.Active() &&
        (inStarSystem?starSystem.IsLanded():landed) && LandingWater()<.82;
}

bool WindowManager::RescueDeck() const {
    return pilot.Active() && cabin.walking && !cabin.helmSeated && cabin.passenger<0 && cabin.pendingSeat<0 && cabin.liftTime<=0 &&
           !cabin.amenities.Sleeping();
}

bool WindowManager::RescueBusy() const {
    return astronaut.Ragdoll() || astronaut.Carried() || (RescueDeck() && cabin.downed) ||
           rescue.passenger<Multiplayer::MaxPlayers;
}

bool WindowManager::RescuePartner(unsigned id) const {
    return id<Multiplayer::MaxPlayers && (id==rescue.carrier || id==rescue.passenger);
}

void WindowManager::ResetRescue(){
    if(rescue.target<Multiplayer::MaxPlayers)EndShipFocus();
    if(astronaut.Carried())astronaut.Detach();
    astronaut.SetCarrying(0);
    rescue={};
}

unsigned WindowManager::RescueTarget(bool nearby){
    using namespace Multiplayer;
    const bool deck=RescueDeck();
    if(!session.Connected() || (!deck && !RescueSurface()) ||
       (deck?cabin.downed:astronaut.Ragdoll()))return MaxPlayers;
    const auto aboard=session.PassengerOf(session.Self());
    if(aboard<MaxPlayers)return aboard;
    if((!deck && astronaut.Airborne()) || !localPlayer.rescuable || localPlayer.ragdoll)return MaxPlayers;
    const auto up=deck?glm::dvec3(0,1,0):glm::normalize(localPlayer.position);
    auto gaze=glm::dvec3(glm::transpose(deck?shipAxes:LandingFrame())*cameraFront);
    gaze-=up*glm::dot(gaze,up);
    const double length=glm::length(gaze);
    if(length>1e-4)gaze/=length;
    double best=1e9;
    unsigned selected=MaxPlayers;
    for(const auto& v:session.Visitors()){
        const auto& p=v.pose;
        if(p.mode!=Pose::Suit || !p.ragdoll || !p.rescuable || p.walking!=localPlayer.walking ||
           p.body!=localPlayer.body || p.system!=localPlayer.system ||
           session.CarrierOf(v.id)!=MaxPlayers)continue;
        const auto delta=deck?glm::dvec3(p.crew-cabin.Pelvis()):(p.position-localPlayer.position)*Astronomy::metresPerAu;
        const double distance=glm::length(delta);
        if(distance>CarryReachMetres)continue;
        const auto flat=delta-up*glm::dot(up,delta);
        const double facing=length<1e-4 || glm::length(flat)<.4?1.:glm::dot(gaze,glm::normalize(flat));
        const double score=distance+2.*(1.-facing);
        if((!nearby && facing<.36) || score>=best)continue;
        if(deck){
            if(cabin.door<.999f && (cabin.feet.y>ExplorerCabin::sill)!=(p.crew.z>ExplorerCabin::sill))continue;
            selected=v.id;best=score;
            continue;
        }
        // Do not offer a pickup through a wall or a parked vehicle.
        const auto origin=localPlayer.position*Astronomy::metresPerAu+up*.28;
        SurfaceCollision line(origin,delta,SurfaceCollision::Shape::Camera);
        if(inStarSystem)starSystem.GatherSuitContacts(p.body,line,false);
        CollectVehicles(line,p.body);
        if(glm::distance(line.Sweep(delta),delta)>.05)continue;
        selected=v.id;
        best=score;
    }
    return selected;
}

bool WindowManager::RescueInput(int key,int mods){
    using namespace Multiplayer;
    const bool deck=RescueDeck();
    if((!astronaut.active && !deck) || eva.active)return false;
    if(key==GLFW_KEY_X){
        if(astronaut.Carried() || rescue.carrier<MaxPlayers || rescue.passenger<MaxPlayers){
            session.ReleaseCarry();
            ShowStatusToast("Setting down");
        }else if(deck){
            if(!cabin.downed && (pilotPending || cabin.seatTime>0)){
                ShowStatusToast("Finish changing seats first");
            }else if(!cabin.downed && !cabin.SupportedAtLaunch(false)){
                ShowStatusToast("Step aboard or leave the ship first");
            }else ToggleDeckRagdoll();
        }else if(astronaut.Ragdoll()){
            astronaut.SetRagdoll(false);
            fieldOfView=astronaut.firstPerson?73.f:54.f;
            ShowStatusToast("Getting up");
        }else if(RescueSurface()){
            astronaut.SetRagdoll(true);
            fieldOfView=54.f;
            ShowStatusToast("Ragdoll   X to get up");
        }else ShowStatusToast("Ragdoll requires a solid surface");
        sceneCacheValid=false;
        return true;
    }
    if(key==GLFW_KEY_F && !zoomDragging){
        const unsigned id=RescueTarget();
        if(id<MaxPlayers){
            rescue.target=id;
            BeginShipFocus();
            ShowStatusToast(session.PlayerName(id)+"   Click an action   Release F to cancel");
            return true;
        }
    }
    if(!RescueBusy())return false;
    if(key==GLFW_KEY_E && rescue.passenger<MaxPlayers){
        if(!deck){
            if(!BoardNearby(true))ShowStatusToast("Approach the rear ramp to board");
        }else if(cabin.CanReachPad(pilot.grounded))InteractShip();
        else ShowStatusToast("Hold F to set down your passenger");
        return true;
    }
    if(key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT) && (astronaut.Ragdoll() || (deck && cabin.downed)))return true;
    if((deck && (key==1450 || key==GLFW_KEY_I)) ||
       key==GLFW_KEY_SPACE || key==GLFW_KEY_J || key==GLFW_KEY_F || key==GLFW_KEY_E ||
       key==GLFW_KEY_P || key==1447 || key==GLFW_KEY_M || key==1459 || key==GLFW_KEY_TAB || key==1460){
        ShowStatusToast(rescue.carrier<MaxPlayers?"X   Ask to be set down":
            rescue.passenger<MaxPlayers?"Hold F to set down your passenger":"X   Get up first");
        return true;
    }
    return false;
}

void WindowManager::RescueMenu(ExplorerInteraction& view,glm::vec2 size) const {
    using namespace Multiplayer;
    const bool loaded=session.PassengerOf(session.Self())==rescue.target;
    const bool back=loaded && session.CarryStyle(rescue.target)==Carry::Back;
    view.targets[view.count++]={back?ShipAction::CarryShoulder:ShipAction::CarryBack,
        size*glm::vec2(.5f,.44f),back?"Switch to shoulder":loaded?"Switch to back":"Carry on back",true};
    view.targets[view.count++]={loaded?ShipAction::SetDown:ShipAction::CarryShoulder,
        size*glm::vec2(.5f,.56f),loaded?"Set down":"Carry over shoulder",true};
}

void WindowManager::UseRescueControl(ShipAction action){
    using namespace Multiplayer;
    if(action==ShipAction::None)return;
    if(rescue.target!=RescueTarget() && rescue.target!=RescueTarget(true)){
        ShowStatusToast("Player is no longer in reach");
        return;
    }
    if(action==ShipAction::SetDown)session.ReleaseCarry();
    else if(action==ShipAction::CarryBack || action==ShipAction::CarryShoulder)
        session.RequestCarry(rescue.target,action==ShipAction::CarryBack?Carry::Back:Carry::Shoulder);
}
