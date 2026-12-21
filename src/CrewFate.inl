// Pressure and age belong to the environment. Medical effects are integrated
// by UpdateCondition in active seconds, even when the orbits run at high speed.
bool WindowManager::OutsidePressure()const{
    if(eva.active)return true;
    if(concourse.Inside() || concourse.InTransit() || stationMode!=StationMode::Off || driving)return false;
    constexpr double thin=.06;
    if(fallingSuit.Active()){
        const double height=glm::length(fallingSuit.position)-fallingSuit.radius;
        return fallingSuit.density*ExplorerFlight::DensityFraction(height)<thin;
    }
    if(pilot.Active()){
        if(!cabin.walking || cabin.inPortLift || cabin.CoveredDeck())return false;
        return pilot.density*ExplorerFlight::DensityFraction(pilot.Altitude())<thin;
    }
    if(!astronaut.active || !(inStarSystem?starSystem.IsLanded():landed))return false;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    return body>=0 && FlightPressure(body)<thin;
}

void WindowManager::UpdateCollapse(){
    const bool dead=condition.Dead();
    const bool limp=dead || condition.Unconscious();
    if(dead && astronaut.vitality<CrewRemains::fresh){
        postmortem={};
        lastBody.reset();
        postmortem.rate=CrewRemains::Age::Rate(activity.temperature,OutsidePressure(),activity.wet,
                                               astronaut.Helmeted() && !astronaut.visorRaised);
        if(session.Active() && RescueBusy())session.ReleaseCarry();
        activity.dirty=true;
        SaveCondition();
    }
    astronaut.vitality=dead?postmortem.Visual():limp?CrewRemains::unconscious:CrewRemains::awake;
    if(!Incapacitated()){
        if(collapsed){
            collapsed=false;
            if(astronaut.Ragdoll() && !astronaut.Carried())astronaut.SetRagdoll(false);
            if(cabin.downed || stationCabin.downed)ToggleDeckRagdoll();
            if(fallingSuit.downed)fallingSuit.Recover(cabin);
            sceneCacheValid=false;
        }
        return;
    }
    if(!collapsed){
        EndShipFocus();
        CloseSpawnMenu();
        CancelPlacement();
        if(catalogue.open)ReadCatalogue(false);
        if(!vitalHud.open)SetInventoryOpen(false);
        if(driving)ExitVehicle();
        miningHeld=false;
        leaveSeatStart=-1;
        propActionModel=-1;
        if(surfaceVehicles[cargoSlot].held)UseItemControl(ShipAction::DropItem);
        collapsed=true;
    }
    if(!limp)return;
    if(AtStationHelm())stationMode=StationMode::Walking;
    if(stationMode==StationMode::Walking && !eva.active){
        if(!stationCabin.downed)ToggleDeckRagdoll();
    }else if(pilot.Active()){
        if(!cabin.walking || cabin.helmSeated){
            pilot.CutThrust();
            pilot.boost=false;
            pilot.requestedVelocity={};
            if(!flight.Piloted())session.RequestPilot(Multiplayer::MaxShips);
            if(cabin.helmSeated)session.RequestSeat(Multiplayer::MaxShips,0);
            if(!cabin.consolePilot){
                cabin.feet={0,cabin.HelmOffset().z+PilotSeat::stand};
                cabin.StandOn(cabin.LiftFloor());
            }
            cabin.ReleaseControl();
            pilotPending=false;
            EndPilotLook();
        }
        if(cabin.passenger>=0 || cabin.pendingSeat>=0){
            MoveToChair(-1);
            session.RequestSeat(Multiplayer::MaxShips,0);
        }
        if(!cabin.downed)ToggleDeckRagdoll();
    }else if(fallingSuit.Active() && !fallingSuit.downed){
        if(concourse.Inside()){
            if(concourse.InTransit())return;
            // Preserve the hub attachment. The station controller supplies
            // deck gravity, even if the station is in free fall.
            auto& b=fallingSuit.boots;
            if(concourse.fixture>=0 && !dead && HubRooms::fixtures[concourse.fixture].action==HubRooms::Action::Medical)return;
            concourse.fixture=-1;
            concourse.approachTime=0;
            fallingSuit.downed=true;
            fallingSuit.priorThirdPerson=cabin.thirdPerson;
            cabin.thirdPerson=true;
            fallingSuit.ragdoll.Begin(b.suit.Bones(0,b.gait,0,0),b.suit.Height(),{},false);
        }else{
            const auto frame=glm::mat3(ShipFrame(fallingSuit.body,simulationTime));
            fallingSuit.BeginRagdoll(cabin,glm::transpose(frame)*ExplorerDrop::ViewAxes(cameraUp,cameraFront));
        }
    }else if(astronaut.active && !astronaut.Carried() && !astronaut.Ragdoll()){
        astronaut.SetRagdoll(true);
    }
    sceneCacheValid=false;
}

void WindowManager::ArchiveCrew(){
    if(!condition.Dead())return;
    if(lastBody){
        lastBody->age=postmortem;
        remains.push_back(*lastBody);
        lastBody.reset();
    }
    // An explicit departure creates a new life for the next astronaut. Do
    // not blend a get-up animation into the last pose of the old one.
    condition={};metabolism={};postmortem={};
    activity={};activity.dirty=true;
    collapsed=false;
    astronaut.vitality=0;
    astronaut.weather={};
    FitAppearance();
    SaveCondition();
}

void WindowManager::AdvanceRemains(double seconds){
    if(!(seconds>0))return;
    if(condition.Dead() && astronaut.vitality>=CrewRemains::fresh){
        postmortem.Advance(seconds);
        astronaut.vitality=postmortem.Visual();
    }
    for(auto& body:remains)body.age.Advance(seconds);
}
