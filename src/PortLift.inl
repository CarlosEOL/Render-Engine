// Preserve both ships and change the player's reference frame only at the seal.
void WindowManager::ChangeDeck(const Multiplayer::ShipState& own,const Multiplayer::ShipState& s,glm::vec2 feet){
    using namespace Multiplayer;
    const auto savedLens=priorLens;
    const auto savedField=priorField;
    const auto look=cameraFront,up=cameraUp;
    const auto fov=fieldOfView;
    const auto align=deckAlignTime;
    const auto gesture=cabin.gesture;
    const bool bothLocal=dock.Locked() && dock.automaticPort && riding==MaxShips &&
        ShipDocking::Automatic(s,LocalShipId(ShipSlot(s.owner)));
    if(dock.Locked() && !bothLocal && !replica && riding==MaxShips)
        visitingDocks[activeShipSlot]=dock;
    StoreShip();
    dock={};
    EnterCabin(s,feet,cabin.thirdPerson);
    priorLens=savedLens;priorField=savedField;
    fieldOfView=fov;
    cabin.gesture=gesture;
    cameraFront=look;cameraUp=up;
    deckAlignTime=align;
    if(bothLocal){
        dock.Begin(s,own,session.ShipGeneration(own.owner));
        dock.elapsed=dock.duration;
    }
}

bool WindowManager::PortLiftAvailable()const{
    if(!pilot.Active() || pilot.grounded || !cabin.FreeToFly() || cabin.upper || cabin.ring.aboard ||
       (carrierHull && !cabin.loading))return false;
    const auto own=ShipSnapshot();
    const auto delta=cabin.Pelvis()-ShipDocking::Lift::Pad(own);
    const bool bottom=ShipDocking::Bottom(own);
    // The Endurance flight deck also has a ventral port. At a station it
    // serves the pressure car. With a Ranger attached, call the aft lift
    // from this pad and walk down the connected passage to meet it.
    const bool flightPad=ShipDocking::Ring(own) && ShipDocking::FloorPad(cabin.feet) &&
        std::abs(cabin.Pelvis().y-ExplorerCabin::deck-.88f)<.65f;
    if(!flightPad && (std::abs(delta.x)>(bottom?.52f:.61f) || std::abs(delta.z)>(bottom?.65f:1.1f) ||
       std::abs(delta.y)>.65f))return false;
    const auto ships=WorldShips();
    const auto* target=ShipDocking::Partner(own,ships);
    return target && (ShipDocking::Bottom(own) || ShipDocking::Bottom(*target)) &&
        ShipDocking::Stable(own,*target) && !dock.releaseToken;
}

bool WindowManager::CallPortLift(){
    if(!PortLiftAvailable())return false;
    const auto own=ShipSnapshot();
    const auto ships=WorldShips();
    const auto* target=ShipDocking::Partner(own,ships);
    if(!target)return false;
    if(RescueBusy()){
        ShowStatusToast("Docking lift unavailable   Clear the platform");return true;
    }
    if(ShipDocking::Ring(own) && ShipDocking::FloorPad(cabin.feet)){
        cabin.approach=ExplorerCabin::Approach::AftLift;
        cabin.approachTime=16.f;
        cabin.approachTarget=target->owner;
        cabin.approachGeneration=session.ShipGeneration(target->owner);
        ShowStatusToast("Walking to the aft docking lift    WASD to take over");
        return true;
    }
    cabin.approachTime=0;
    for(const auto& visitor:session.Visitors()){
        const auto& p=visitor.pose;
        if(p.walking!=own.owner+1 && p.walking!=target->owner+1)continue;
        const auto pad=ShipDocking::Lift::Pad(p.walking==own.owner+1?own:*target);
        if(p.rampFoot>=ShipDocking::Lift::signal || glm::distance(p.crew,pad)<1.1f){
            ShowStatusToast("Wait for the docking lift to clear");return true;
        }
    }
    portLift={};
    portLift.start=cabin.Pelvis();
    portLift.partner=target->owner;
    portLift.generation=session.ShipGeneration(target->owner);
    cabin.portAxes=ShipDocking::Lift::Basis(0,false);
    portLift.look=glm::normalize(glm::transpose(shipAxes*cabin.portAxes)*cameraFront);
    cabin.portPelvis=portLift.start;
    cabin.inPortLift=true;
    ShowStatusToast("Docking lift   Transferring to connected ship");
    return true;
}

void WindowManager::RidePortLift(float dt){
    using Lift=ShipDocking::Lift;
    auto own=ShipSnapshot();
    const auto ships=WorldShips();
    const auto* target=ShipDocking::Partner(own,ships);
    const bool connected=target && target->owner==portLift.partner &&
        session.ShipGeneration(target->owner)==portLift.generation && ShipDocking::Stable(own,*target);
    // Once a return begins, a delayed packet must not restart the crossing.
    if(!portLift.arriving && !connected)portLift.returning=true;
    const bool abort=portLift.returning;
    const float step=dt/(ShipDocking::Bottom(own)?4.6f:1.45f);
    portLift.t=glm::clamp(portLift.t+(portLift.arriving || abort?-step:step),0.f,1.f);
    if(!portLift.arriving && !abort && portLift.t>=1){
        const auto pad=Lift::Pad(*target);
        ChangeDeck(own,*target,{pad.x,pad.z});
        portLift.arriving=true;
        portLift.partner=own.owner;
        portLift.start=pad;
        own=*target;
        cabin.inPortLift=true;
    }
    const float t=portLift.t;
    cabin.portPelvis=portLift.Position(own);
    cabin.portAxes=Lift::Basis(ShipDocking::Bottom(own)?t:0.f,portLift.arriving);
    cameraUp=shipAxes*cabin.portAxes[1];
    cameraFront=shipAxes*cabin.portAxes*portLift.look;
    if(t>0 || (!portLift.arriving && !abort))return;
    cabin.inPortLift=false;
    cabin.feet={cabin.portPelvis.x,cabin.portPelvis.z};
    cabin.suit.SetAirborneMotion(cabin.portPelvis.y,{});
    SyncCameraAngles();
    portLift={};nextFlightStatus=glfwGetTime()+1.25;
    ShowStatusToast(abort?"Lift returned   Docking link lost":"Airlock sealed   Deck clear");
}

bool WindowManager::AttachRanger(Multiplayer::ShipState& ring,ShipDocking& link){
    using namespace Multiplayer;
    if(!ShipDocking::Ring(ring) || ring.grounded || ring.body==WormholeTransit::MouthBody || ring.body<0)return false;
    if(!ShipQuotaAvailable(false,true))return false;
    const auto slot=fleetSlots.Next();
    if(slot>=VehicleSlots::capacity || ring.owner==LocalShipId(slot))return false;
    ShipState shuttle;
    shuttle.owner=LocalShipId(slot);
    shuttle.system=ring.system;shuttle.body=ring.body;shuttle.variant=RangerHull;
    shuttle.gearUp=1;
    shuttle.powered=shuttle.floorDock=1;
    shuttle.rampFoot=ExplorerCabin::deck;
    shuttle.position=ring.position-glm::dvec3(ring.axes[2])*50.;
    ShipDocking mount;
    mount.Begin(shuttle,ring,session.ShipGeneration(ring.owner));
    glm::dmat3 frame;
    mount.Pose(ring,mount.duration,shuttle.position,frame);
    shuttle.axes=glm::mat3(frame);
    shuttle.velocity=ring.velocity+glm::cross(ring.angularVelocity,shuttle.position-ring.position);
    shuttle.angularVelocity=ring.angularVelocity;
    if(!ShipDocking::Clear(shuttle,ring,WorldShips()))return false;
    if(pilot.Active() && ShipOwner()!=ring.owner && ShipDeployment::Overlap(shuttle,ShipSnapshot()))return false;
    const auto bodyFrame=ShipFrame(ring.body,simulationTime);
    if(glm::length(shuttle.position)-FlightSurface(ring.body,bodyFrame*glm::normalize(shuttle.position))<40.)return false;
    fleetSlots.Add(slot,true);
    unattended[slot]=shuttle;
    session.PublishShip(shuttle);
    ring.open=ring.rampEnabled=1;ring.hatch=ring.ramp=1;ring.rampFoot=ExplorerCabin::deck;
    link.Begin(ring,shuttle,session.ShipGeneration(shuttle.owner));
    link.elapsed=link.duration;
    return true;
}
