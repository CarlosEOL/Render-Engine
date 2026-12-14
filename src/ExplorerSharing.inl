// Included by WindowManager.cpp. Keep the hull, its pilot, and each suit
// separate. A passenger always moves in the same local frame as the ramp.
unsigned WindowManager::ShipOwner()const{
    return riding==Multiplayer::MaxShips?LocalShipId(activeShipSlot):riding;
}

bool WindowManager::ValidShipBody(int body)const{
    if(body==WormholeTransit::MouthBody)return inStarSystem?starSystem.IsSolarSystem():showBlackHole;
    return body>=0 && body<(inStarSystem?int(starSystem.Planets().size()):3) &&
        (!inStarSystem || (!starSystem.Planets()[body].wormhole && !starSystem.Planets()[body].gas));
}

glm::dvec3 WindowManager::ShipCenter(int body,double time)const{
    if(body==WormholeTransit::MouthBody)
        return inStarSystem?StarSystem::SaturnWormholePosition(time):WormholePhysics::GargantuaPosition(time);
    return inStarSystem?starSystem.Position(body,time):BlackHole::PlanetPosition(time,body);
}
glm::dmat3 WindowManager::ShipFrame(int body,double time)const{
    if(body==WormholeTransit::MouthBody)return glm::dmat3(1);
    return inStarSystem?starSystem.WeatherFrame(body,time):BlackHole::PlanetRotationDouble(time,body);
}
void WindowManager::SelectShipSystem(int system){
    if(system==(inStarSystem?activeSystemTarget:0))return;
    const auto front=cameraFront,up=cameraUp;
    blackHoleJourney.Reset();
    observerGravity=horizonReached=kerrObserverValid=landed=followPlanet=followSpacecraft=followSelected=false;
    SelectCatalogue(system);
    if(system==0){
        inStarSystem=false;showBlackHole=true;selectedTarget=12;
        blackHole.Update(simulationTime);
        scenePanel.SetCurrentSystemName("Gargantua system");
    }else{
        EnterSelectedSystem(false);
        starSystem.ReleaseCamera();
        scenePanel.SetCurrentSystemName("Sun / Solar System");
    }
    cameraFront=front;cameraUp=up;
    navigationSelectionValid=sceneCacheValid=false;
    blackHole.InvalidateSky();
    RefreshPanel();UpdateTitle();
}
Multiplayer::ShipState WindowManager::ShipSnapshot()const{
    Multiplayer::ShipState s;
    s.owner=ShipOwner();
    s.pilot=cabin.walking?Multiplayer::MaxPlayers:session.Self();
    s.system=inStarSystem?activeSystemTarget:0;s.body=pilot.body;
    s.position=pilot.position;s.velocity=pilot.velocity;s.axes=heading;
    s.orbitNormal=pilot.body==WormholeTransit::MouthBody?pilot.passage.Pack():pilot.orbitNormal;
    s.angularVelocity=pilot.angularVelocity;
    s.thrust=glm::vec3(glm::transpose(heading)*pilot.thrustDirection);
    s.fuel=pilot.fuel;s.speedLimit=pilot.speedLimit;s.throttle=pilot.throttle;
    s.hatch=cabin.door;s.rampFoot=cabin.rampFoot;s.grounded=pilot.grounded;
    s.ramp=cabin.ramp;s.rampEnabled=cabin.rampEnabled;
    s.powered=shipPowered;s.open=cabin.open;s.assist=unsigned(pilot.assist);
    s.inertial=pilot.inertial;s.stabilizing=pilot.stabilizing;s.landingMode=pilot.landingMode;
    s.gravity=cabin.gravity;s.rotor=cabin.ring.drive;
    s.fighter=fighterHull;s.variant=shipVariant;s.minerals=minerals;
    s.carrier=carrierHull;s.cargoOpen=cargoOpen;
    s.health=float(hullCondition.Health());s.wear=float(hullCondition.wear);
    return s;
}

static ExplorerFlight RestoreFlight(const Multiplayer::ShipState& s,double radius,double mass,double pressure){
    ExplorerFlight flight;
    if(s.body==WormholeTransit::MouthBody)flight.body=s.body;
    else flight.Spawn(s.body,radius,mass,pressure,s.position,0.);
    flight.position=s.position;flight.velocity=s.velocity;
    if(s.body==WormholeTransit::MouthBody)flight.passage=WormholePassage::Unpack(s.orbitNormal);
    else flight.orbitNormal=s.orbitNormal;
    flight.angularVelocity=s.angularVelocity;
    flight.fuel=s.fuel;flight.speedLimit=s.speedLimit;flight.throttle=s.throttle;
    flight.thrustDirection=glm::dmat3(s.axes)*glm::dvec3(s.thrust);
    flight.grounded=s.grounded!=0;flight.assist=ExplorerFlight::Assist(s.assist);
    flight.inertial=s.inertial!=0;flight.stabilizing=s.stabilizing!=0;flight.landingMode=s.landingMode!=0;
    return flight;
}

ExplorerFlight WindowManager::ShipMotion(const Multiplayer::ShipState& s)const{
    if(s.body==WormholeTransit::MouthBody)return RestoreFlight(s,0,0,0);
    if(inStarSystem){
        const auto& p=starSystem.Planets()[s.body];
        return RestoreFlight(s,p.radiusEarth,p.massEarth,FlightPressure(s.body));
    }
    const auto& p=InterstellarWorlds::Get(s.body);
    return RestoreFlight(s,p.radiusEarth,p.massEarth,FlightPressure(s.body));
}

void WindowManager::RestoreShip(const Multiplayer::ShipState& s){
    const auto look=glm::transpose(shipAxes*cabin.ring.Frame())*cameraFront;
    pilot=ShipMotion(s);
    fighterHull=s.fighter!=0;shipVariant=s.variant;minerals=s.minerals;
    carrierHull=s.carrier!=0;cargoOpen=carrierHull && s.cargoOpen;
    if(!replica) cargoRamp=cargoOpen?1.f:0.f;
    hullCondition.Restore(s.health,s.wear);
    heading=glm::dmat3(s.axes);
    shipFrame=ShipFrame(s.body,simulationTime);
    shipAxes=glm::mat3(shipFrame*heading);
    cabin.SetGravity(s.gravity!=0);cabin.ring.drive=s.rotor;
    const auto basis=shipAxes*cabin.ring.Frame();
    cameraFront=glm::normalize(basis*look);cameraUp=basis[1];
    cabin.open=s.open!=0;cabin.door=s.hatch;cabin.rampFoot=s.rampFoot;shipPowered=s.powered!=0;
    cabin.rampEnabled=s.rampEnabled!=0;cabin.ramp=s.ramp;
}

void WindowManager::PublishShip(){
    if(pilot.Active() && !replica && session.Self()<Multiplayer::MaxPlayers)
        session.PublishShip(ShipSnapshot(),mining?&deposits.Source():nullptr);
}

static void SetHullPose(Multiplayer::Pose& p,const Multiplayer::ShipState& s){
    p.mode=Multiplayer::Pose::Ship;p.body=s.body;p.system=s.system;
    p.fighter=s.fighter;p.variant=s.variant;p.carrier=s.carrier;
    p.position=s.position/Astronomy::metresPerAu;p.axes=s.axes;
    p.radial=s.body==WormholeTransit::MouthBody?s.axes[1]:glm::vec3(glm::normalize(s.position));
    p.hatch=s.hatch;p.ramp=s.ramp;p.rampFoot=s.rampFoot;p.throttle=s.throttle;
    p.SetShipThrust(s.thrust);
}

// Pose::walking is one plus the ship slot for attached suits. Resolve the
// offset with the displayed hull rather than interpolating a second path.
std::vector<Multiplayer::Visitor> WindowManager::WorldVisitors(std::vector<Multiplayer::ShipState> ships)const{
    auto visitors=session.Visitors(ships.size());
    ResolvePassengers(ships,visitors,false);
    return visitors;
}

void WindowManager::ResolvePassengers(std::vector<Multiplayer::ShipState>& ships,
                                      std::vector<Multiplayer::Visitor>& visitors,bool renderOnly)const{
    if(pilot.Active() && fighterHull && !session.Active() && fighterView.practice.body>=0)
        ships.push_back(fighterView.practice);
    const auto active=ShipOwner();
    const int here=inStarSystem?activeSystemTarget:0;
    // The entry anchor is only a reference frame. It must never leave a
    // stationary hull or passenger in the path of the next approaching ship.
    if(pilot.passage.Active()){
        ships.clear();
        std::erase_if(visitors,[&](const auto& v){return v.pose.walking!=active+1;});
    }else{
        std::array<bool,Multiplayer::MaxShips> crossing{};
        const auto hidden=std::erase_if(ships,[&](const auto& s){
            if(!s.InPassage())return false;
            if(s.owner<crossing.size())crossing[s.owner]=true;
            return true;
        });
        if(hidden)std::erase_if(visitors,[&](const auto& v){
            const unsigned slot=v.pose.walking-1;
            return slot<crossing.size() && crossing[slot];
        });
    }
    // A passenger's sampled system can lag behind the hull. Resolve
    // attachments before filtering remote systems for rendering.
    for(auto& visitor:visitors){
        auto& p=visitor.pose;
        if(p.mode!=Multiplayer::Pose::Suit || !p.walking)continue;
        const unsigned slot=p.walking-1;
        if(pilot.Active() && slot==active){
            p.body=pilot.body;p.system=here;
            p.position=(pilot.position+heading*glm::dvec3(p.crew))/Astronomy::metresPerAu;
            p.axes=glm::mat3(heading);
        }else for(const auto& s:ships)if(s.owner==slot){
            p.body=s.body;p.system=s.system;
            p.position=(s.position+glm::dmat3(s.axes)*glm::dvec3(p.crew))/Astronomy::metresPerAu;
            p.axes=s.axes;
            break;
        }
    }
    // Rebuild the passenger from the carrier's latest displayed bones. The
    // passenger's independently delayed packet would otherwise trail behind.
    for(auto& v:visitors){
        if(v.pose.mode!=Multiplayer::Pose::Suit || !v.pose.ragdoll || (renderOnly && v.pose.system!=here))continue;
        const auto carrier=session.CarrierOf(v.id);
        if(carrier>=Multiplayer::MaxPlayers)continue;
        const auto* source=carrier==session.Self()?&localPlayer:nullptr;
        if(!source)for(const auto& other:visitors)if(other.id==carrier){source=&other.pose;break;}
        if(source && source->mode==Multiplayer::Pose::Suit && source->body==v.pose.body &&
           source->system==v.pose.system && !source->ragdoll)
            Astronaut::CarryPose(v.pose,*source,unsigned(session.CarryStyle(v.id)));
    }
    visitors.reserve(visitors.size()+ships.size());
    for(const auto& s:ships){
        if((renderOnly && s.system!=here) || (pilot.Active() && s.owner==active) || s.health<=0)continue;
        auto& visitor=visitors.emplace_back();
        visitor.id=s.owner;
        visitor.cargoRamp=float(s.cargoOpen);
        SetHullPose(visitor.pose,s);
    }
}

// Transmitted light is local to the observer. No visitors, lights, contacts
// or HUD markers are sent back through the reverse mouth.
void WindowManager::ShowTransmittedShips(const std::vector<Multiplayer::ShipState>& ships,glm::dvec3 eye,double focal){
    const int here=inStarSystem?activeSystemTarget:0;
    if(pilot.passage.Active() || (here!=-2 && here!=0)){
        wormholeSightlines.clear();
        return;
    }
    const int other=here==-2?0:-2;
    std::optional<glm::dvec3> observer;
    std::array<bool,Multiplayer::MaxShips> tracked{};
    for(const auto& s:ships){
        if(s.body!=WormholeTransit::MouthBody || s.owner>=tracked.size() || s.health<=0 ||
           (pilot.Active() && s.owner==ShipOwner()))continue;
        const bool entering=s.InPassage();
        if(s.system!=(entering?here:other))continue;
        const auto generation=session.ShipGeneration(s.owner);
        auto it=std::find_if(wormholeSightlines.begin(),wormholeSightlines.end(),
            [&](const auto& link){return link.owner==s.owner;});
        double progress=1.;
        glm::dvec3 beyond{};
        glm::dmat3 turn(1);
        if(entering){
            const auto path=WormholePassage::Unpack(s.orbitNormal);
            if(!path.Active())continue;
            if(it==wormholeSightlines.end()){
                wormholeSightlines.emplace_back();
                it=std::prev(wormholeSightlines.end());
            }
            *it={s.owner,generation,here,s.position,path.axis};
            progress=path.ArcFraction(s.position,glm::length(s.velocity));
        }else{
            // Never mirror arbitrary traffic near the opposite mouth. Retain
            // the optical path only for this deployment's outgoing crossing.
            if(it==wormholeSightlines.end() || it->source!=here || it->generation!=generation)continue;
            turn=WormholeTransit::Rotation(other==-2);
            beyond=turn*s.position-it->Exit();
        }
        tracked[s.owner]=true;
        if(!observer)observer=(eye-ShipCenter(WormholeTransit::MouthBody,simulationTime))*Astronomy::metresPerAu;
        glm::dvec3 image;
        if(!it->Project(*observer,progress,beyond,image))continue;
        Multiplayer::Pose pose;
        SetHullPose(pose,s);
        pose.axes=glm::mat3(turn)*s.axes;
        pose.radial=pose.axes[1];
        if(!WormholeSightline::Fit(image,pose.axes,focal,s.carrier!=0))continue;
        astronaut.AddVisitor(pose,glm::vec3(image),false,s.thrust,0,1.e6f,float(s.cargoOpen));
    }
    std::erase_if(wormholeSightlines,[&](const auto& link){return !tracked[link.owner];});
}

void WindowManager::SetAirlock(bool doors,bool ramp){
    const bool closing=cabin.open && !doors,retracting=cabin.rampEnabled && !ramp;
    const bool exit=cabin.walking && cabin.Inside() && cabin.AtDoor() && !closing && !retracting;
    if(!ShipAllowed(ShipOwner()) && !exit){
        ShowStatusToast("Ship locked   Scan a keycard at the hatch");return;
    }
    if(cabin.walking && !cabin.Inside() && !cabin.CargoFloor(cabin.feet) && pilot.grounded && shipPowered &&
       ((doors && !cabin.open) || (ramp && !cabin.rampEnabled))){
        ShowStatusToast("Power off first");return;
    }
    if(closing || retracting){
        const auto blocked=[&](glm::vec2 feet){
            if(closing && cabin.OnThreshold(feet)){ShowStatusToast("Wait for the doors to clear");return true;}
            if(retracting && cabin.OnRamp(feet)){ShowStatusToast("Wait for the ramp to clear");return true;}
            return false;
        };
        if(cabin.walking && blocked(cabin.feet))return;
        if(session.Active())for(const auto& v:session.Visitors()){
            const auto& p=v.pose;
            if(p.mode!=Multiplayer::Pose::Suit || p.walking!=ShipOwner()+1 || p.crew.y>=6.f)continue;
            if(blocked({p.crew.x,p.crew.z}))return;
        }
    }
    // Only transmit the changes requested. Operating the doors must not
    // overwrite a separate ramp request from another crew member.
    if((cabin.open!=doors || cabin.rampEnabled!=ramp) && !dock.Active() && !RescueBusy())
        cabin.AirlockSwitch(cabin.open==doors);
    if(cabin.open!=doors){
        cabin.open=doors;
        if(session.Active())session.SetHatch(ShipOwner(),doors);
    }
    if(cabin.rampEnabled!=ramp){
        cabin.rampEnabled=ramp;
        if(session.Active())session.SetRamp(ShipOwner(),ramp);
    }
}

void WindowManager::TakeFlightControl(){
    pilotPending=false;
    if(!cabin.TakeControl()){
        session.RequestPilot(Multiplayer::MaxShips);
        return;
    }
    cabin.ConsoleSwitch();
    cockpitView=true;
    cameraUp=shipAxes[1];cameraFront=shipAxes[2];
    UpdatePlaybackControls();SyncCameraAngles();nextFlightStatus=0;
}

void WindowManager::SyncShip(){
    if(!pilot.Active())return;
    const auto self=session.Self();
    const auto owner=ShipOwner();
    const bool borrowed=riding<Multiplayer::MaxShips;
    if(borrowed && session.ShipGeneration(owner)!=boardedGeneration){LeaveHull(true);return;}
    const auto current=session.ShipById(owner);
    if(current){
        const auto& s=*current;
        const int here=inStarSystem?activeSystemTarget:0;
        if(s.system!=here && (s.system==0 || s.system==-2) && (here==0 || here==-2) &&
           replica && s.body==WormholeTransit::MouthBody)SelectShipSystem(s.system);
        if(!replica && !cabin.walking && s.pilot==self && s.system!=here)return;
        if(!s.health){LeaveHull(true);return;}
        if(s.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(s.body)){
            if(borrowed)LeaveHull(true);
            else replica=false;
            return;
        }
        const bool remote=s.pilot!=self && (borrowed || s.pilot!=Multiplayer::MaxPlayers);
        if(remote || replica || pilotPending){
            if(pilot.grounded && !s.grounded && cabin.walking &&
               !cabin.SupportedAtLaunch(rescue.carrier<Multiplayer::MaxPlayers)){
                const auto location=pilot.position+heading*glm::dvec3(cabin.Pelvis());
                const auto body=pilot.body;
                const bool first=!cabin.thirdPerson;
                if(!borrowed)unattended[activeShipSlot]=s;
                pilot={};riding=Multiplayer::MaxShips;replica=pilotPending=false;
                LandSuit(body,location,first);
                return;
            }
            RestoreShip(s);
        }else{
            minerals=s.minerals;
            cabin.open=s.open!=0;cabin.rampEnabled=s.rampEnabled!=0;
            cabin.SetGravity(s.gravity!=0);cabin.ring.drive.off=s.rotor.off;
            if(s.health<hullCondition.Health())
                hullCondition.Restore(s.health,std::max(double(s.wear),hullCondition.wear));
        }
        replica=remote;
        if(borrowed && !ShipAllowed(owner)){
            if(pilotPending){session.RequestPilot(Multiplayer::MaxShips);pilotPending=false;}
            if(!cabin.walking && s.pilot!=self){
                InteractShip();
                ShowStatusToast("Ship access revoked   You can leave through the rear ramp");
                nextFlightStatus=glfwGetTime()+2.;
            }
        }
        if(remote)flightSticks=session.PilotSticks(s.pilot,owner);
        if(pilotPending){
            const bool ready=cabin.CanTakeControl() && !RescueBusy() && !hullCondition.Broken();
            if(s.pilot==self && ready){TakeFlightControl();return;}
            if(!ready || s.pilot!=Multiplayer::MaxPlayers || glfwGetTime()>seatDeadline){
                session.RequestPilot(Multiplayer::MaxShips);
                pilotPending=false;
                ShowStatusToast("Flight control unavailable");nextFlightStatus=glfwGetTime()+1.4;
            }
        }
        return;
    }
    if(borrowed){LeaveHull(true);return;}
    replica=false;
}

bool WindowManager::BoardNearby(bool interact){
    if(!astronaut.active || eva.active || driving || MarketLocked() ||
       !(inStarSystem?starSystem.IsLanded():landed))return false;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto suit=SuitInteractionPoint();
    const auto ships=WorldShips();
    const Multiplayer::ShipState* nearest=nullptr;
    glm::vec2 feet{};
    bool cargoEntry=false;
    double best=0;
    for(const auto& s:ships){
        if(!s.grounded || !s.health || s.system!=(inStarSystem?activeSystemTarget:0) || s.body!=body)continue;
        const auto offset=glm::transpose(glm::dmat3(s.axes))*(suit-s.position);
        if(s.carrier && s.cargoOpen && CargoDeck::OnRamp(offset) &&
           std::abs(offset.y-CargoDeck::Level(offset)-.9)<1.25){
            constexpr float side=float(CargoDeck::rampWidth*.5-.44);
            feet={glm::clamp(float(offset.x),-side,side),
                  glm::max(float(offset.z),float(CargoDeck::rear-CargoDeck::rampLength))};
            nearest=&s;
            cargoEntry=true;
            break;
        }
        if(std::abs(offset.x)>2.75 || std::abs(offset.y+ExplorerCabin::belly)>3.5 ||
           offset.z< -15 || offset.z>ExplorerCabin::sill-.1)continue;
        if(!interact && (!s.open || s.hatch<.999f || !s.rampEnabled || s.ramp<.999f || std::abs(offset.x)>1.2 ||
                         offset.z<ExplorerCabin::edge-1.0f))continue;
        const double distance=glm::length(glm::dvec2(offset.x,offset.z-ExplorerCabin::edge));
        if(nearest && distance>=best)continue;
        nearest=&s;best=distance;
        feet={float(offset.x),float(offset.z)};
    }
    if(!nearest)return false;
    const unsigned slot=Multiplayer::ShipSlot(nearest->owner);
    if(nearest->owner==LocalShipId(slot) && MarketLocked(slot)){
        if(interact)ShowStatusToast("Wait for the pending sale");
        return interact;
    }
    if(!ShipAllowed(nearest->owner)){
        if(interact){
            if(NearbyReader()==nearest->owner)ScanReader(nearest->owner);
            else ShowStatusToast("Private ship   Approach the amber reader beside the ramp");
        }
        return interact;
    }
    if(!cargoEntry && nearest->powered && (!nearest->open || !nearest->rampEnabled)){
        if(interact)ShowStatusToast("Power off first");
        return interact;
    }
    const bool thirdPerson=!astronaut.firstPerson;
    const auto& hand=surfaceVehicles[cargoSlot];
    if(hand.held && PickupMesh::Keycard(hand.model) && astronaut.inventory.Available(hand.model)>=0)
        UseInventory(-1);
    // Bring a nearby follower across the planet-to-deck frame change.
    const auto& pet=companionMotion.pose;
    if(companionMotion.order==CompanionOrder::Follow && !pet.walking && pet.body==body &&
       pet.system==nearest->system && glm::distance(pet.position,suit)<3.)companionMotion={};
    LeaveAstronaut(rescue.passenger<Multiplayer::MaxPlayers);
    EnterCabin(*nearest,feet,thirdPerson);
    if(interact && !cargoEntry && (!nearest->open || !nearest->rampEnabled))SetAirlock(true,true);
    return true;
}

// Cross the ramp or dock seam without taking control of the hull.
void WindowManager::EnterCabin(const Multiplayer::ShipState& s,glm::vec2 feet,bool thirdPerson){
    const auto look=cameraFront;
    priorLens=visionProfile;priorField=fieldOfView;
    ApplyVisionProfile(0);fieldOfView=68;
    starSystem.ReleaseCamera();
    landed=followPlanet=followSelected=followSpacecraft=observerGravity=false;
    const auto slot=Multiplayer::ShipSlot(s.owner);
    const bool mine=s.owner==LocalShipId(slot);
    riding=mine?Multiplayer::MaxShips:s.owner;
    boardedGeneration=session.ShipGeneration(s.owner);
    if(mine){activeShipSlot=slot;unattended[slot]={};}
    replica=!mine || s.pilot!=Multiplayer::MaxPlayers;
    if(mine && visitingDocks[slot].Active()){
        if(!replica)dock=visitingDocks[slot];
        visitingDocks[slot]={};
    }
    cabin={};cabin.walking=true;cabin.thirdPerson=thirdPerson;
    cabin.feet=feet;
    RestoreShip(s);
    cargoRamp=carrierHull && s.cargoOpen?1.f:0.f;
    cabin.carrier=carrierHull;
    cabin.loading=cargoRamp>=.999f;
    cabin.luxury=Multiplayer::LuxuryTier(shipVariant);cabin.grand=Multiplayer::GrandYacht(shipVariant);
    cabin.chairs=!fighterHull && !carrierHull && Multiplayer::StandardCabin(shipVariant);
    cameraFront=cabin.Inside()?shipAxes[2]:look;
    WalkShip(0,{},false);
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=ShipCenter(s.body,simulationTime)+shipFrame*(pilot.position+heading*glm::dvec3(cabin.Eye()))/Astronomy::metresPerAu;
    SyncCameraAngles();UpdatePlaybackControls();nextFlightStatus=0;
    sceneCacheValid=false;
}

void WindowManager::LandSuit(int body,glm::dvec3 position,bool firstPerson){
    const auto look=cameraFront;
    fallingSuit={};
    if(visionProfile==0){ApplyVisionProfile(priorLens);fieldOfView=priorField;}
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=ShipCenter(body,simulationTime)+ShipFrame(body,simulationTime)*position/Astronomy::metresPerAu;
    if(inStarSystem){
        starSystem.SelectPlanet(body);
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    }else{
        selectedTarget=body+1;
        ToggleLanding();
    }
    if(!(inStarSystem?starSystem.IsLanded():landed))return;
    if(std::abs(glm::dot(look,cameraUp))<.999f)cameraFront=look;
    astronaut.firstPerson=firstPerson;
    ToggleAstronaut(glm::length(position));
    if(std::abs(glm::dot(look,cameraUp))<.999f)cameraFront=look;
    SyncCameraAngles();
}

void WindowManager::LeaveHull(bool destroy){
    if(!destroy && pilot.passage.Active()){
        ShowStatusToast("Wait for wormhole exit before leaving the ship");return;
    }
    if(!destroy && (!cabin.walking || cabin.Inside() || cabin.CargoFloor(cabin.feet) ||
       cabin.liftTime>0 || (cabin.OnRamp() && !cabin.SteppedOffRamp(pilot.grounded) &&
                           rescue.carrier==Multiplayer::MaxPlayers))){
        ShowStatusToast(!cabin.walking?"Hold Y to leave the controls":
            cabin.upper || cabin.ring.aboard?"Take the elevator to the flight deck":
            carrierHull?"Walk down the rear cargo ramp":"Walk out through the airlock and down the ramp");
        return;
    }
    const auto body=pilot.body;
    dock={};
    const bool ground=pilot.grounded,first=cabin.walking?!cabin.thirdPerson:cockpitView;
    const auto offset=heading*cabin.OccupantPosition();
    const auto point=pilot.position+offset;
    EndShipFocus();EndPilotLook();pilotLook={};leaveSeatStart=-1;
    if(!ground)fallingSuit.Begin(pilot,cabin,heading,true);
    if(riding==Multiplayer::MaxShips){
        // A crash must reach the host before this slot can be recycled.
        if(destroy && !(hullCondition.Destroyed() && session.Connected()))ForgetShip(activeShipSlot);
        else StoreShip();
    }
    session.RequestPilot(Multiplayer::MaxShips);
    if(cabin.helmSeated || cabin.pendingSeat==Multiplayer::HelmSeat)session.RequestSeat(Multiplayer::MaxShips,0);
    pilot={};replica=pilotPending=false;riding=Multiplayer::MaxShips;boardedGeneration=0;
    if(ground)LandSuit(body,point,first);
    else{
        cabin.thirdPerson=!first;
        fieldOfView=first?73.f:54.f;
        AdvanceDrop(0);
    }
    UpdatePlaybackControls();sceneCacheValid=false;
    if(destroy)ShowStatusToast("Ship lost");
}

bool WindowManager::BoardFromSpace(bool interact){
    if(!fallingSuit.Active() || fallingSuit.downed || RescueBusy())return false;
    const int system=inStarSystem?activeSystemTarget:0;
    for(const auto& s:WorldShips()){
        if(!FleetCollision::Present(s,system,fallingSuit.body) || s.owner>=Multiplayer::MaxShips)continue;
        const unsigned slot=Multiplayer::ShipSlot(s.owner);
        if(s.owner==LocalShipId(slot) && MarketLocked(slot))continue;
        const auto delta=fallingSuit.position-s.position;
        const auto inverse=glm::transpose(glm::dmat3(s.axes));
        const auto local=inverse*delta;
        const bool bridge=FleetCollision::OnBridge(s,local);
        if(!bridge && !(interact && FleetCollision::AtAirlock(local)))continue;
        if(!ShipAllowed(s.owner)){
            if(!interact)continue;
            if(NearbyReader()==s.owner)ScanReader(s.owner);
            else ShowStatusToast("Private ship   Scan your card beside the hatch");
            return true;
        }
        if(!bridge){
            if(!s.open || !s.rampEnabled){
                if(session.Active()){
                    if(!s.open)session.SetHatch(s.owner,true);
                    if(!s.rampEnabled)session.SetRamp(s.owner,true);
                }else if(s.owner==LocalShipId(Multiplayer::ShipSlot(s.owner))){
                    auto& parked=unattended[Multiplayer::ShipSlot(s.owner)];
                    parked.open=parked.rampEnabled=1;
                }
            }
            ShowStatusToast(s.hatch<.999f || s.ramp<.999f?"Opening airlock   Approach the ramp":"Move over the centre of the ramp");
            nextFlightStatus=glfwGetTime()+1.5;
            return true;
        }
        const auto velocity=inverse*(fallingSuit.velocity-s.velocity-glm::cross(s.angularVelocity,delta));
        if(glm::length(velocity)>5.){
            if(interact)ShowStatusToast("Match the ship's speed to board");
            return interact;
        }
        const bool third=cabin.thirdPerson;
        LeaveAstronaut(true);
        packThrust=0;
        EnterCabin(s,{float(local.x),float(local.z)},third);
        if(!cabin.gravity)cabin.suit.SetAirborneMotion(float(local.y),glm::vec3(velocity));
        ShowStatusToast("Ramp secured   Move forward through the airlock");
        nextFlightStatus=glfwGetTime()+1.5;
        return true;
    }
    return false;
}

void WindowManager::AdvanceDrop(float dt,const std::vector<Multiplayer::ShipState>& previous){
    auto& suit=fallingSuit;
    const int body=suit.body;
    const auto frame=ShipFrame(body,simulationTime);
    const bool mouth=body==WormholeTransit::MouthBody;
    const auto before=suit.position;
    const int system=inStarSystem?activeSystemTarget:0;
    bool touchedGround=false;
    const auto land=[&](glm::dvec3 incoming,double closingSpeed){
        // LandSuit clears the drop. Transfer the impact and the player's
        // original camera preference before switching controllers.
        const bool downed=suit.downed || SuitImpact::Hard(closingSpeed);
        suit.Recover(cabin);
        packThrust=0;
        LandSuit(body,suit.position,!cabin.thirdPerson);
        if(downed && astronaut.active){
            astronaut.RagdollImpact(glm::vec3(incoming));
            if(astronaut.Ragdoll()){
                fieldOfView=54.f;
                ShowStatusToast("Hard impact   X to get up");
            }
        }
    };
    suit.AdvanceRagdoll(dt);
    const auto held=[&](int key){return glfwGetKey(window,key)==GLFW_PRESS?1.f:0.f;};
    const bool fast=held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT);
    const auto input=!suit.downed && suit.FreeFlight() && dt>0?
        PackInput({held(GLFW_KEY_D)-held(GLFW_KEY_A),held(GLFW_KEY_W)-held(GLFW_KEY_S)},fast):glm::vec3(0);
    const auto drive=SuitPack::Direction(input,cameraFront,cameraUp);
    const auto axis=glm::transpose(frame)*glm::dvec3(drive);
    const auto halfBurn=suit.LiftImpulse(fast?2:1,axis,.5*dt);
    suit.velocity+=halfBurn;
    if(mouth){
        WormholeTransit::AdvanceDrop(suit.position,suit.velocity,inStarSystem,simulationTime,dt);
        suit.velocity+=halfBurn;
        const auto rotation=inStarSystem?WormholePhysics::SaturnToGargantuaRotation():
            glm::transpose(WormholePhysics::SaturnToGargantuaRotation());
        const auto crossing=WormholeTransit::Sweep(before,suit.position,{},{},{},rotation,
            WormholePhysics::ThroatRadiusKm*1000.,suit.velocity);
        if(crossing.entered){
            SelectShipSystem(inStarSystem?0:-2);
            suit.position=crossing.position;suit.velocity=crossing.velocity;
            if(suit.downed)suit.ragdollAxes=glm::mat3(rotation)*suit.ragdollAxes;
            cameraFront=glm::vec3(rotation*glm::dvec3(cameraFront));
            cameraUp=glm::vec3(rotation*glm::dvec3(cameraUp));
        }
    }else touchedGround=suit.Advance(dt,[&](glm::dvec3 up){return FlightSurface(body,frame*up);},suitFlight);
    if(!mouth){
        if(!suit.FreeFlight())packThrust=suit.brakeOutput;
        suit.velocity+=halfBurn;
        const auto up=glm::vec3(frame*glm::normalize(suit.position));
        cameraFront=glm::normalize(glm::quat(cameraUp,up)*cameraFront);
        cameraUp=up;
    }
    if(dt>0 && system==(inStarSystem?activeSystemTarget:0)){
        const auto vertical=glm::transpose(frame)*glm::dvec3(cameraUp);
        double impactSpeed=0;
        // Only a supporting contact should transfer control to walking.
        // A wall or ceiling can knock the suit limp while it is still aloft.
        const auto supported=[&](glm::dvec3 incoming){
            const auto correction=suit.velocity-incoming;
            return !suit.FreeFlight() && glm::dot(suit.velocity,vertical)>-.1 &&
                   glm::dot(correction,vertical)>.67*glm::length(correction);
        };
        // A roof can precede terrain along the same high-speed fall.
        if(touchedGround)suit.velocity=suit.touchdownVelocity;
        const auto ships=WorldShips();
        for(const auto& ship:ships){
            if(!FleetCollision::Present(ship,system,body))continue;
            const auto old=std::find_if(previous.begin(),previous.end(),[&](const auto& v){
                return v.owner==ship.owner && v.pilot==Multiplayer::MaxPlayers &&
                       v.owner==LocalShipId(Multiplayer::ShipSlot(ship.owner)) &&
                       FleetCollision::Present(v,system,body);
            });
            const auto incoming=suit.velocity;
            if(FleetCollision::Sweep(ship,before,suit.position,suit.velocity,vertical,dt,
                                     old==previous.end()?nullptr:&*old,&impactSpeed,FleetCollision::Enclosed(ship,ships))){
                touchedGround=false;
                if(ship.grounded && supported(incoming)){
                    land(incoming,impactSpeed);
                    return;
                }
            }
        }
        if(!mouth && suit.radius>0 && glm::length(suit.position)-suit.radius<30000.){
            const auto travel=suit.position-before;
            SurfaceCollision contacts(before,travel,SurfaceCollision::Shape::Flying,{},0,vertical);
            if(inStarSystem)starSystem.GatherSuitContacts(body,contacts,false);
            const auto object=[&](const ParkedVehicle& v){
                if(!v.held && VehicleHere(v,body))
                    FleetCollision::Object(v.model).Collect(contacts,v.axes,v.position);
            };
            for(const auto& v:surfaceVehicles)object(v);
            for(const auto& v:remoteVehicles)object(v);
            const auto incoming=suit.velocity;
            const auto accepted=contacts.Sweep(travel,&suit.velocity,&impactSpeed);
            if(glm::distance(accepted,travel)>1.e-9){
                suit.position=before+accepted;
                touchedGround=false;
                if(supported(incoming)){
                    land(incoming,impactSpeed);
                    return;
                }
            }
        }
        if(!suit.downed && SuitImpact::Hard(impactSpeed)){
            const auto axes=ExplorerDrop::ViewAxes(cameraUp,cameraFront);
            suit.BeginRagdoll(cabin,glm::transpose(glm::mat3(frame))*axes);
            fieldOfView=54.f;
            packThrust=0;
            nextFlightStatus=0;
        }
        if(!(touchedGround && SuitImpact::Hard(suit.touchdownSpeed)) && BoardFromSpace(false))return;
    }
    if(touchedGround){
        land(suit.touchdownVelocity,suit.touchdownSpeed);
        return;
    }
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=ShipCenter(body,simulationTime)+(frame*suit.position+glm::dvec3(cameraUp)*.78)/Astronomy::metresPerAu;
    sceneCacheValid=false;
    if(glfwGetTime()>=nextFlightStatus){
        nextFlightStatus=glfwGetTime()+.25;
        if(suit.downed){
            ShowStatusToast("Hard impact   X to recover");
            return;
        }
        std::ostringstream info;
        info<<(mouth?"EVA   ":"Free fall   ")<<std::fixed<<std::setprecision(1)
            <<(glm::length(suit.position)-suit.radius)*.001<<" km   |   "<<glm::length(suit.velocity)
            <<" m/s   |   F  Aft hatch   |   "<<(!suitFlight?"C flight pack on":suit.FreeFlight()?"Pack on   WASD   Space / Ctrl":
                packThrust>0?"Descent brake active":"Descent brake armed")<<"   |   V Camera   Shift+V Free camera";
        ShowStatusToast(info.str());
    }
}

void WindowManager::AdvanceUnattended(float dt){
    if(!HasUnattended())return;
    const auto ships=session.Ships();
    for(unsigned slot=0;slot<unattended.size();++slot)
        if(unattended[slot].body>=0)AdvanceOneShip(unattended[slot],slot,dt,ships);
}

void WindowManager::AdvanceOneShip(Multiplayer::ShipState& s,unsigned slot,float dt,
                                   const std::vector<Multiplayer::ShipState>& ships){
    s.owner=LocalShipId(slot);
    if(s.health<=0){
        const auto dead=[&](const auto& ship){return ship.owner==s.owner && ship.health<=0;};
        if(!session.Connected() || std::any_of(ships.begin(),ships.end(),dead))ForgetShip(slot);
        else session.PublishShip(s);
        return;
    }
    for(const auto& current:ships)if(current.owner==s.owner){
        if(current.health<=0){ForgetShip(slot);return;}
        if(current.pilot!=Multiplayer::MaxPlayers){
            // A remote pilot can drive off, or return to another berth.
            // Reacquire the deck transform when ownership comes back.
            visitingDocks[slot]={};
            freight.mounting[s.owner]={};
            s=current;return;
        }
        if(s.pilot!=Multiplayer::MaxPlayers)s=current;
        s.minerals=current.minerals;
        s.health=std::min(s.health,current.health);
        if(s.health<=.25f)s.powered=0;
        s.open=current.open;s.rampEnabled=current.rampEnabled;
        s.gravity=current.gravity;s.rotor.off=current.rotor.off;
    }
    if(s.variant==Multiplayer::EnduranceHull)s.rotor.Advance(dt);
    s.hatch=glm::clamp(s.hatch+(s.open?dt:-dt)*.85f,0.f,1.f);
    s.ramp=glm::clamp(s.ramp+(s.rampEnabled?dt:-dt)*.85f,0.f,1.f);
    auto& link=visitingDocks[slot];
    if(link.Locked()){
        // Use the same snapshot as the guest's deck. Independently coasting
        // the empty follower would pull the ramp away when the host turns.
        const auto host=std::find_if(ships.begin(),ships.end(),[&](const auto& ship){return ship.owner==link.partner;});
        if(host!=ships.end() && s.owner==link.follower && ShipDocking::Compatible(s,*host) &&
           ShipDocking::Ready(s) && ShipDocking::Ready(*host) && ShipAllowed(host->owner) &&
           link.generation==session.ShipGeneration(host->owner) && link.Nearby(s,*host,dt)){
            glm::dmat3 axes;
            link.Pose(*host,link.duration,s.position,axes);
            s.axes=glm::mat3(axes);
            s.angularVelocity=host->angularVelocity;
            s.velocity=host->velocity+glm::cross(host->angularVelocity,s.position-host->position);
            session.PublishShip(s);
            return;
        }
        link={};
    }
    if(s.grounded && !s.carrier && CarryShip(s,dt)){
        session.PublishShip(s);
        return;
    }
    if(s.body!=WormholeTransit::MouthBody && (s.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(s.body))){
        session.PublishShip(s);
        return;
    }
    if(!s.grounded){
        auto motion=ShipMotion(s);
        const auto frame=ShipFrame(s.body,simulationTime);
        const auto fuel=motion.fuel;
        if(!WormholeTransit::AdvanceUnpiloted(motion,s.axes,s.system,simulationTime,dt))
            motion.Advance(dt,{},[&](glm::dvec3 up){return FlightSurface(s.body,frame*up);});
        VehiclePhysics::Condition life;
        life.Restore(s.health,s.wear);
        life.Fly(s.powered?dt:0.,fuel-motion.fuel);
        life.Impact(motion.impactSpeed);
        s.health=float(life.Health());s.wear=float(life.wear);
        s.velocity=motion.velocity;s.position=motion.position;s.grounded=motion.grounded;
        if(life.Destroyed()){
            ShipDestroyed(s,session.ShipGeneration(s.owner));
            if(session.Connected())session.PublishShip(s);
            else ForgetShip(slot);
            return;
        }
        if(motion.body==WormholeTransit::MouthBody)s.orbitNormal=motion.passage.Pack();
        s.thrust=glm::transpose(s.axes)*glm::vec3(motion.thrustDirection);
        s.assist=unsigned(motion.assist);s.fuel=motion.fuel;s.throttle=motion.throttle;
        s.stabilizing=motion.stabilizing;s.angularVelocity=motion.angularVelocity;
        if(s.grounded){
            const auto up=glm::normalize(s.position);
            auto side=glm::cross(up,glm::dvec3(s.axes[2]));
            if(glm::length(side)<1.e-6)side=glm::cross(up,glm::dvec3(s.axes[0]));
            side=glm::normalize(side);
            s.axes=glm::mat3(glm::dmat3(side,up,glm::cross(side,up)));
            const auto foot=s.position+glm::dvec3(s.axes[2])*double(ExplorerCabin::edge);
            s.rampFoot=float(glm::clamp(FlightSurface(s.body,frame*glm::normalize(foot))-glm::length(foot),-9.,9.));
        }
    }
    session.PublishShip(s);
}
