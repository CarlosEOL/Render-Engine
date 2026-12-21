// Both backends use the same window-space grid for input and the HUD texture.
namespace {
SpawnPanel::Layout SpawnLayout(GLFWwindow* window,int sidebar){
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    return {std::max(1,w-sidebar),std::max(1,h),int(GetDpiForWindow(glfwGetWin32Window(window)))};
}
}

void WindowManager::OpenSpawnMenu(bool held){
    if(spawnMenu.open || zoomDragging)return;
    namespace C=SpawnPanel;
    using S=SpawnCatalog;
    auto& menu=spawnMenu;
    auto& hud=spawnHud;
    const bool training=pilot.Active() && HasPulseBank() && !flight.active && !session.Active();
    // Index the registered models and bake all thumbnails once, including
    // off-screen rows. Switching pilot or network state only changes visibility.
    if(menu.entries.empty()){
        menu.AddShips(true);
        menu.AddStations();
        for(int i=0;i<int(Fleet::models.size());++i){
            const auto& model=Fleet::models[i];
            const bool cargo=model.kind==Fleet::Kind::Prop;
            const bool gear=PickupMesh::IsItem(i);
            const auto kind=PickupMesh::Kind(i-PickupMesh::first);
            const bool pod=i==Fleet::changingPod,game=Fleet::Game(i);
            const bool food=PickupMesh::Provision(i),medicine=PickupMesh::Medicine(i);
            const char* role=medicine?"Medicine":food?(PickupMesh::Drink(i)?"Drink":"Food"):game?"Casino":Formula::Car(i)?"F1 race car":pod?"Changing station":!gear?(cargo?"Cargo prop":"Surface vehicle"):
                kind<=PickupMesh::Kind::Command?"Keycard":kind<=PickupMesh::Kind::Amethyst?"Mineral":"Equipment";
            menu.Add(i,model.label,std::string(model.tags)+(cargo?" equipment prop":""),{},role,
                game?"Place on dry ground or a clear deck. Hold F nearby to play with friends.":
                Formula::Car(i)?"Single seat. Find Earth circuits by searching F1 in navigation.":
                pod?"Step inside and press E to preview and change your astronaut.":
                medicine?"Hold F to use or stow. An ineffective treatment stays in your inventory.":
                PickupMesh::AlcoholUnits(i)>0?"Adult crew only. Hold F to drink or stow. Alcohol impairs movement.":
                food?(PickupMesh::Drink(i)?"Hold F to drink or stow. Press I to open your backpack.":
                                       "Hold F to eat or stow. Press I to open your backpack."):
                i==GearMods::butterfly?"Left click to animate. Press N to select a skin.":
                PickupMesh::Melee(i)?"Left click to animate while held.":
                PickupMesh::Burst(i)?"Arcade effect. Left click while held.":
                PickupMesh::Blaster(i)?"Energy prop. Hold RMB to aim.":
                PickupMesh::Magazine(i)?"Collectible energy magazine. Fits the hip slots.":
                PickupView::Supported(i)?"Cosmetic prop. Hold RMB to aim. Press N for attachments.":
                cargo?"Place on clear ground, seabed or deck, or release in EVA. No fleet slot needed.":
                "Spawns on clear, dry ground ahead of you.",
                gear?S::Gear:(cargo || pod || game)?S::Props:S::Vehicles);
        }
        for(int i=0;i<GearMods::skinFirst;++i){
            const auto& part=GearMods::parts[i];
            menu.Add(GearMods::CatalogId(i),part.name,"attachment gear",{},"Attachment",part.description,S::Gear);
        }
        menu.AddCompanions();
        RefreshSpawnProps();
        const auto path=PlayerSettingsPath(false);
        for(auto& item:menu.entries){
            if(!path.empty())item.favorite=GetPrivateProfileIntW(L"SpawnFavorites",C::Wide(item.name).c_str(),0,path.c_str())!=0;
            C::Preview(item.id);
        }
        menu.practiceEnabled=training;
        menu.Filter();
    }else if(menu.practiceEnabled!=training){
        menu.practiceEnabled=training;
        menu.ResetFilters();
        hud.dirty=true;
    }
    menu.open=true;
    if(hud.held!=held || hud.hover!=C::Nothing || hud.pressed!=C::Nothing)hud.dirty=true;
    hud.held=held;
    hud.restoreMouse=mouseCaptured;
    hud.wheel=0;
    hud.hover=hud.pressed=C::Nothing;
    speedToastUntil=0;
    if(mouseCaptured)SetMouseCaptured(false);
}

void WindowManager::CloseSpawnMenu(){
    if(!spawnMenu.open)return;
    spawnMenu.open=false;
    if(!spawnMenu.query.empty()){
        spawnMenu.ResetFilters();
        spawnHud.dirty=true;
    }
    if(spawnHud.restoreMouse && isFocused)SetMouseCaptured(true);
    spawnHud.restoreMouse=false;
}

void WindowManager::SpawnSelected(bool close){
    const int id=spawnMenu.Selected();
    if(id==SpawnCatalog::None)return;
    // Keep the browser open only for repeated clicks on surface models.
    if(close || id<0 || pilot.Active() || fallingSuit.Active())CloseSpawnMenu();
    if(const int part=GearMods::FromCatalog(id);part>=0)AcquireMod(part);
    else if(SpawnCatalog::IsBaby(id))AdoptBaby(id==SpawnCatalog::BabyBoy?Hybrid::babyBoy:Hybrid::babyGirl);
    else if(id==SpawnCatalog::Practice)PracticeShip();
    else if(id<0)DeployShip(id==SpawnCatalog::Fighter,SpawnCatalog::IsCarrier(id),SpawnCatalog::Variant(id));
    else CycleVehicle(false,id);
}

void WindowManager::BeginPlacement(int id,bool immediate){
    if(SpawnCatalog::IsBaby(id))return;
    const bool restore=spawnHud.restoreMouse;
    CloseSpawnMenu();
    if(const int part=GearMods::FromCatalog(id);part>=0){AcquireMod(part);return;}
    const bool station=SpawnCatalog::IsStation(id);
    if(SpawnCatalog::IsShip(id) && id!=SpawnCatalog::Practice && !RescueSurface() &&
       !interiorVehicle && !blackHoleJourney.inside && (inStarSystem || showBlackHole) && !flight.active && !PassengerWarping()){
        ExplorerDrop orbit;
        const int body=fallingSuit.Active()?fallingSuit.body:pilot.Active()?
            (pilot.grounded || pilot.passage.Active() || DockEngaged()?-1:pilot.body):
            !astronaut.active && OrbitAtCamera(orbit)?orbit.body:-1;
        const bool inSpace=fallingSuit.Active()?fallingSuit.FreeFlight():pilot.Active()?
            ExplorerFlight::SpaceRegion(pilot.Altitude(),pilot.radius,pilot.mu,pilot.density):orbit.Active();
        if(body>=0 && (!station || (inSpace && body!=WormholeTransit::MouthBody))){
            if(!ShipQuotaAvailable(false,false,station))return;
            if(fleetSlots.Next()>=cargoSlot){ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;}
            SpawnPlacement target;
            target.id=id;
            target.body=body;
            target.system=inStarSystem?activeSystemTarget:0;
            target.orbital=true;
            target.restoreMouse=restore;
            if(immediate){
                if(FitOrbitalShip(target))ParkShip(target);
                else ShowStatusToast("Blocked   Aim at a free station port or into open space");
                return;
            }
            placement=target;
            if(!mouseCaptured)SetMouseCaptured(true);
            sceneCacheValid=false;
            ShowStatusToast(station?"Aim at a free port or open space   Left click to deploy   Esc to cancel":
                                    "Aim into open space   Left click to deploy   Right click or Esc to cancel");
            return;
        }
    }
    if(station){
        ShowStatusToast("Deploy station parts in open space from free flight, EVA or an undocked ship");
        return;
    }
    if(fallingSuit.Active() && !concourse.Inside() && Fleet::Known(id) &&
       (Fleet::Game(id) || Fleet::Get(id).kind==Fleet::Kind::Prop)){
        placement={};
        placement.orbital=true;
        placement.id=id;
        placement.body=fallingSuit.body;
        placement.system=inStarSystem?activeSystemTarget:0;
        placement.restoreMouse=restore;
        if(!mouseCaptured)SetMouseCaptured(true);
        sceneCacheValid=false;
        ShowStatusToast("Aim into open space   Left click to release   Esc to cancel");
        return;
    }
    if((pilot.Active() || concourse.Inside()) && Fleet::Known(id) && (Fleet::Game(id) || Fleet::Get(id).kind==Fleet::Kind::Prop)){
        if(const auto* reason=CabinPropBlock(id)){ShowStatusToast(reason);return;}
        placement={};
        placement.id=id;
        placement.hull=PropDeck();
        placement.generation=session.ShipGeneration(placement.hull);
        placement.restoreMouse=restore;
        if(!mouseCaptured)SetMouseCaptured(true);
        sceneCacheValid=false;
        ShowStatusToast("Aim at the deck   Left click to place   Right click or Esc to cancel");
        return;
    }
    if(!SurfacePlacementAllowed(id)){
        ShowStatusToast("Player > Astronaut Mode   Vehicles require dry ground");
        return;
    }
    const bool prop=id>=0 && Fleet::Get(id).kind==Fleet::Kind::Prop;
    if((id<0 || Fleet::Get(id).kind==Fleet::Kind::Vehicle) && fleetSlots.Next()>=cargoSlot){
        ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;
    }
    placement.id=id;
    placement.body=inStarSystem?starSystem.LandingBody():landedPlanet;
    placement.system=inStarSystem?activeSystemTarget:0;
    placement.restoreMouse=restore;
    if(!mouseCaptured)SetMouseCaptured(true);
    sceneCacheValid=false;
    ShowStatusToast(prop?"Aim at clear ground or seabed   Left click to place   Right click or Esc to cancel":
        "Aim at dry ground   Left click to place   Right click or Esc to cancel");
}

void WindowManager::CancelPlacement(){
    if(!placement.Active())return;
    if(mouseCaptured!=placement.restoreMouse)SetMouseCaptured(placement.restoreMouse && isFocused);
    placement={};
    speedToastUntil=0;
    sceneCacheValid=false;
}

bool WindowManager::PlacementContext()const{
    if(placement.fromHand && (!surfaceVehicles[cargoSlot].held ||
       surfaceVehicles[cargoSlot].model!=placement.id || !CanHandleEquipment()))return false;
    if(placement.orbital)
        return !EditingText() && !shipFocus && !mainMenu.Visible() && !flight.active && !PassengerWarping() && !blackHoleJourney.inside &&
               (placement.id<0 || (fallingSuit.Active() && !concourse.Inside() && !fallingSuit.downed && !RescueBusy())) &&
               placement.system==(inStarSystem?activeSystemTarget:0) && ValidShipBody(placement.body) &&
               (fallingSuit.Active()?fallingSuit.body==placement.body:pilot.Active()?
                pilot.body==placement.body && !pilot.grounded && !pilot.passage.Active() && !DockEngaged():!astronaut.active);
    if(placement.hull<Multiplayer::MaxShips)
        return !EditingText() && !shipFocus && !mainMenu.Visible() && !CabinPropBlock(placement.id) &&
            placement.hull==PropDeck() && placement.generation==session.ShipGeneration(placement.hull);
    return SurfacePlacementAllowed(placement.id) && !EditingText() && !shipFocus && !mainMenu.Visible() &&
        placement.body==(inStarSystem?starSystem.LandingBody():landedPlanet) &&
        placement.system==(inStarSystem?activeSystemTarget:0);
}

// An orbital preview tracks the observer in the same rotating metre frame
// as ship physics. Its drift is inherited even while the camera turns.
bool WindowManager::FitOrbitalShip(SpawnPlacement& p)const{
    ExplorerDrop orbit;
    if(fallingSuit.Active()){
        p.origin=fallingSuit.position;
        p.velocity=fallingSuit.velocity;
    }else if(pilot.Active()){
        p.origin=pilot.position;
        p.velocity=pilot.velocity;
    }else{
        if(!OrbitAtCamera(orbit) || orbit.body!=p.body)return false;
        p.origin=orbit.position;
        p.velocity=orbit.velocity;
    }
    const auto frame=ShipFrame(p.body,simulationTime);
    const auto forward=glm::normalize(glm::dvec3(cameraFront));
    auto side=glm::cross(glm::dvec3(cameraUp),forward);
    if(glm::dot(side,side)<1.e-10)
        side=glm::cross(std::abs(forward.y)<.95?glm::dvec3(0,1,0):glm::dvec3(1,0,0),forward);
    side=glm::normalize(side);
    p.axes=glm::transpose(frame)*glm::dmat3(side,glm::cross(forward,side),forward);
    Multiplayer::ShipState proposed;
    proposed.body=p.body;proposed.system=p.system;
    proposed.variant=SpawnCatalog::Variant(p.id);
    proposed.carrier=SpawnCatalog::IsCarrier(p.id);
    proposed.fighter=p.id==SpawnCatalog::Fighter;
    const bool station=Multiplayer::Station(proposed.variant);
    const bool carrier=proposed.carrier || (pilot.Active() && carrierHull);
    const bool capital=Multiplayer::GrandYacht(proposed.variant) ||
                       (pilot.Active() && Multiplayer::GrandYacht(shipVariant));
    const auto wide=[](unsigned v){return Multiplayer::LightFleet(v) && FleetShapes::Hull(v).radius>20.;};
    const bool medium=wide(proposed.variant) || (pilot.Active() && wide(shipVariant));
    const bool ring=p.id==SpawnCatalog::Endurance || (pilot.Active() && shipVariant==Multiplayer::EnduranceHull);
    const auto ships=WorldShips();
    p.gaze=p.axes[2];
    p.position=p.origin+p.gaze*(p.id==SpawnCatalog::StationHub?920.:capital?255.:station?130.:carrier?155.:ring?2.*ShipDeployment::ringEnvelope+16.:medium?70.:35.);
    p.stationAnchor=Multiplayer::MaxShips;
    p.stationPort=0;
    p.angularVelocity={};
    const bool snapped=station && SnapStation(p,ships);
    // A new hub faces the observer at an incline so the near and far
    // sockets are individually targetable even from the initial viewpoint.
    if(!snapped && p.id==SpawnCatalog::StationHub)
        p.axes=p.axes*glm::mat3_cast(glm::angleAxis(-.61,glm::dvec3(1,0,0))*
                                     glm::angleAxis(.16,glm::dvec3(0,1,0)));
    proposed.position=p.position;
    proposed.axes=glm::mat3(p.axes);
    const double floor=p.body==WormholeTransit::MouthBody?WormholePhysics::ThroatRadiusKm*1000.:
        FlightSurface(p.body,frame*glm::normalize(p.position));
    if(station){
        const ShipDeployment::Envelope hull(proposed);
        const double reach=p.id==SpawnCatalog::StationHub?400.:65.;
        const auto clear=[&](const auto& observer){
            return ExplorerFlight::SpaceRegion(glm::length(p.position)-observer.radius-reach,
                                               observer.radius,observer.mu,observer.density);
        };
        if(glm::length(p.position)-floor<reach || hull.Contains(p.origin,1.) ||
           !(fallingSuit.Active()?clear(fallingSuit):pilot.Active()?clear(pilot):clear(orbit)))return false;
        if(session.Active())for(const auto& visitor:session.Visitors()){
            const auto& pose=visitor.pose;
            if(pose.system==p.system && pose.body==p.body && pose.mode==Multiplayer::Pose::Suit &&
               !pose.walking && hull.Contains(pose.position*Astronomy::metresPerAu,1.))return false;
        }
    }else if(glm::length(p.position)-floor<(proposed.carrier || Multiplayer::LightFleet(proposed.variant)?
                FleetShapes::Hull(proposed.variant).radius:ring?ShipDeployment::ringEnvelope+5.:14.))return false;
    if(pilot.Active() && ShipDeployment::Overlap(proposed,ShipSnapshot()))return false;
    for(const auto& other:ships){
        if(snapped && other.owner==p.stationAnchor)continue;
        if(ShipDeployment::Overlap(proposed,other))return false;
    }
    return true;
}

void WindowManager::UpdatePlacement(glm::dvec3 eye,glm::vec3 seatOffset){
    if(!PlacementContext()){CancelPlacement();return;}
    auto& p=placement;
    if(p.hull<Multiplayer::MaxShips){
        p.valid=FitCabinProp(p,true,seatOffset);
        const auto mount=concourse.Inside()?fallingSuit.boots.view:shipAxes*glm::mat3(CabinProps::Mount(ShipSnapshot(),p.position));
        astronaut.AddSpawnPreview(p.id,mount*glm::vec3(p.position)-seatOffset,mount*glm::mat3(p.axes),p.valid);
        sceneCacheValid=false;
        return;
    }
    const auto frame=ShipFrame(p.body,simulationTime);
    const auto inverse=glm::transpose(frame);
    const auto offset=(eye-ShipCenter(p.body,simulationTime))*Astronomy::metresPerAu;
    if(p.orbital){
        p.valid=p.id>=0?FitEvaProp(p):FitOrbitalShip(p);
        astronaut.AddSpawnPreview(p.id,glm::vec3(frame*p.position-offset),glm::mat3(frame*p.axes),p.valid);
        sceneCacheValid=false;
        return;
    }
    p.origin=inverse*offset;
    const auto up=(inStarSystem?starSystem.LandingAnchor():planetLanding).direction;
    const auto ray=glm::normalize(inverse*glm::dvec3(cameraFront));
    p.gaze=ray-up*glm::dot(ray,up);
    if(glm::length(p.gaze)<1e-5)p.gaze=glm::cross(up,std::abs(up.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
    p.gaze=glm::normalize(p.gaze);
    if(inStarSystem)starSystem.PrepareFooting();
    const double datum=inStarSystem?starSystem.Planets()[p.body].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu:0.;
    const double boom=astronaut.firstPerson?0.:std::max(0.,glm::dot(SuitInteractionPoint()-p.origin,ray));
    const bool largeShip=SpawnCatalog::IsCarrier(p.id) || p.id==SpawnCatalog::Endurance;
    const bool prop=p.id>=0 && Fleet::Get(p.id).kind==Fleet::Kind::Prop;
    const double reach=boom+(Multiplayer::GrandYacht(SpawnCatalog::Variant(p.id))?220.:
                             largeShip?130.:p.id<0?65.:Fleet::Portable(p.id)?5.:32.);
    // Find the first crossing in the same rotating frame as the physics.
    // The quadratic spacing keeps close placements precise in chase view.
    auto above=[&](double distance){
        const auto point=p.origin+ray*distance;
        const auto radial=glm::normalize(point);
        const auto ground=prop?PropFloorRadius(p.body,radial):
            inStarSystem?datum+starSystem.LandingFloor(radial):FlightSurface(p.body,frame*radial);
        return glm::length(point)>ground;
    };
    double low=0,high=0;
    bool hit=false;
    for(int i=1;i<=24;++i){
        high=reach*i*i/(24.*24.);
        if(!above(high)){
            for(int j=0;j<10;++j){
                const auto mid=(low+high)*.5;
                if(above(mid))low=mid;else high=mid;
            }
            hit=true;
            break;
        }
        low=high;
    }
    p.radial=glm::normalize(p.origin+ray*high);
    // Always calculate the transform so an invalid footprint still draws red.
    const bool clear=FitSpawn(p,true);
    p.valid=clear && (hit || glm::dot(ray,up)<=.01);
    astronaut.AddSpawnPreview(p.id,glm::vec3(frame*p.position-offset),glm::mat3(frame*p.axes),p.valid);
    sceneCacheValid=false;
}

void WindowManager::ConfirmPlacement(){
    if(!PlacementContext()){CancelPlacement();return;}
    if(placement.orbital){
        auto target=placement;
        if(target.id>=0){
            if(!placement.valid || !FitEvaProp(target)){ShowStatusToast("Blocked   Aim into open space");return;}
            CancelPlacement();
            SpawnEvaProp(target);
            return;
        }
        // A previously free port may become occupied between preview and click.
        if(!placement.valid || !FitOrbitalShip(target) ||
           target.stationAnchor!=placement.stationAnchor || target.stationPort!=placement.stationPort){
            ShowStatusToast(SpawnCatalog::IsStation(placement.id)?"Blocked   Aim at a free station port or into open space":
                                                                 "Blocked   Aim into open space");
            placement.valid=false;
            return;
        }
        CancelPlacement();
        ParkShip(target);
        return;
    }
    if(placement.hull<Multiplayer::MaxShips){
        if(!placement.valid || !ClearCabinProp(placement)){
            ShowStatusToast("Blocked   Aim at a clear section of deck");
            placement.valid=false;
            return;
        }
        const auto target=placement;
        CancelPlacement();
        SpawnCabinProp(target);
        return;
    }
    // Recheck for intruders without replacing the displayed transform with
    // a different terrain sample from the end of the rendered frame.
    auto check=placement;
    if(!placement.valid || !FitSpawn(check,true) || glm::distance(check.position,placement.position)>.24){
        ShowStatusToast("Blocked   Aim at clear, level ground");
        placement.valid=false;
        return;
    }
    const auto target=placement;
    CancelPlacement();
    if(target.id>=0){
        const bool prop=Fleet::Get(target.id).kind==Fleet::Kind::Prop;
        SpawnSurfaceAt(target,prop?cargoSlot:fleetSlots.Next(),false,true);
        return;
    }
    ParkShip(target);
}

// Placement never transfers control or moves the astronaut.
void WindowManager::ParkShip(const SpawnPlacement& target){
    const bool station=SpawnCatalog::IsStation(target.id);
    if(station && !target.orbital)return;
    if(!ShipQuotaAvailable(!target.orbital,false,station))return;
    const unsigned slot=fleetSlots.Next();
    if(slot>=VehicleSlots::capacity){ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;}
    auto& ship=unattended[slot];
    ship={};
    ship.owner=LocalShipId(slot);
    ship.system=target.system;
    ship.body=target.body;
    ship.position=target.position;
    ship.axes=glm::mat3(target.axes);
    ship.grounded=!target.orbital;
    ship.fighter=target.id==SpawnCatalog::Fighter;
    ship.carrier=SpawnCatalog::IsCarrier(target.id);
    ship.cargoOpen=ship.carrier && ship.grounded;
    ship.variant=SpawnCatalog::Variant(target.id);
    if(ship.variant==Multiplayer::StationHub)ship.SetGravity(true);
    ship.stationParent=std::uint8_t(target.stationAnchor);
    ship.stationPort=std::uint8_t(target.stationPort);
    mooringPending[ship.owner]=glfwGetTime()+.7;
    ship.rampFoot=target.rampFoot;
    if(target.orbital){
        ship.velocity=target.velocity;
        ship.angularVelocity=target.angularVelocity;
        ship.inertial=ship.powered=ship.gearUp=1;
    }
    fleetSlots.Add(slot,true);
    if(target.orbital && ship.variant==Multiplayer::EnduranceHull)AttachRanger(ship,visitingDocks[slot]);
    session.PublishShip(ship);
    sceneCacheValid=false;
    ShowStatusToast(std::string(ship.Moored()?"Attached ":target.orbital?"Deployed ":"Parked ")+SpawnCatalog::ShipName(target.id));
}

void WindowManager::SpawnKey(int key,int action,int mods){
    if(action==GLFW_RELEASE){
        if(key==GLFW_KEY_TAB && spawnHud.held)CloseSpawnMenu();
        return;
    }
    auto& menu=spawnMenu;
    if(key==GLFW_KEY_TAB || key==GLFW_KEY_ESCAPE || key==1460){
        if(action==GLFW_PRESS)CloseSpawnMenu();
        return;
    }
    if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER){
        if(action==GLFW_PRESS)SpawnSelected(true);
        return;
    }
    const auto layout=SpawnLayout(window,scenePanel.Width());
    if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT){
        const int direction=key==GLFW_KEY_LEFT?-1:1;
        if(mods&GLFW_MOD_SHIFT)menu.Cycle(true,direction);
        else menu.Move(direction);
    }else if(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN){
        const int n=int(menu.hits.size());
        if(!n)return;
        const int column=menu.cursor%layout.columns;
        const int rows=(n+layout.columns-1)/layout.columns;
        const int row=(menu.cursor/layout.columns+rows+(key==GLFW_KEY_UP?-1:1))%rows;
        menu.cursor=std::min(n-1,row*layout.columns+column);
    }else if(key==GLFW_KEY_PAGE_UP || key==GLFW_KEY_PAGE_DOWN)menu.Cycle(false,key==GLFW_KEY_PAGE_UP?-1:1);
    else if(key==GLFW_KEY_DELETE)menu.ResetFilters();
    else if(key==GLFW_KEY_BACKSPACE){spawnHud.held=false;menu.Type(8);}
    else return;
    menu.Reveal(layout.columns,layout.rows);
    spawnHud.hover=spawnHud.pressed=SpawnPanel::Nothing;
    spawnHud.dirty=true;
}

void WindowManager::ScrollSpawn(double delta){
    auto& hud=spawnHud;
    hud.wheel+=std::clamp(delta,-10.,10.);
    const int lines=int(hud.wheel);
    if(!lines)return;
    hud.wheel-=lines;
    const auto layout=SpawnLayout(window,scenePanel.Width());
    spawnMenu.Scroll(-lines,layout.columns,layout.rows);
    hud.hover=hud.pressed=SpawnPanel::Nothing;
    hud.dirty=true;
}

void WindowManager::SpawnMouse(int button,int action,double x,double y){
    namespace P=SpawnPanel;
    auto& hud=spawnHud;
    auto& menu=spawnMenu;
    const auto layout=SpawnLayout(window,scenePanel.Width());
    const int hit=layout.Hit(x,y,menu);
    if(hit!=hud.hover){
        hud.hover=hit;
        if(hit>=0)menu.cursor=hit;
        hud.dirty=true;
    }
    if(button<0)return;
    if(button==GLFW_MOUSE_BUTTON_RIGHT && action==GLFW_PRESS){
        hud.pressed=P::Nothing;
        if(hit>=0)BeginPlacement(menu.entries[menu.hits[hit]].id);
        else if(hit==P::Maker || hit==P::Role)menu.Cycle(hit==P::Maker,-1);
        hud.dirty=true;
        return;
    }
    if(button!=GLFW_MOUSE_BUTTON_LEFT)return;
    hud.dirty=true;
    if(action==GLFW_PRESS){
        hud.pressed=hit;
        if(hit==P::Search)hud.held=false;
        return;
    }
    const int pressed=hud.pressed;
    hud.pressed=P::Nothing;
    if(pressed!=hit || hit==P::Nothing)return;
    if(hit==P::Close)CloseSpawnMenu();
    else if(hit>=0)SpawnSelected(false);
    else if(hit==P::Reset)menu.ResetFilters();
    else if(hit==P::Clear){menu.query.clear();menu.Filter();}
    else if(hit==P::Maker || hit==P::Role)menu.Cycle(hit==P::Maker,1);
    else if(hit==P::Previous || hit==P::Next)
        menu.Scroll(hit==P::Previous?-layout.rows:layout.rows,layout.columns,layout.rows);
    else if(hit<=P::StarBase){
        const int index=P::StarBase-hit;
        auto& entry=menu.entries[menu.hits[index]];
        menu.ToggleFavorite(index);
        const auto path=PlayerSettingsPath(true);
        if(path.empty() || !WritePrivateProfileStringW(L"SpawnFavorites",P::Wide(entry.name).c_str(),
                                                       entry.favorite?L"1":nullptr,path.c_str()))
            ShowStatusToast("Could not save favorites to disk");
        hud.hover=P::Nothing;
    }else if(hit<=P::GroupBase)menu.Choose(SpawnCatalog::Group(P::GroupBase-hit));
}

void WindowManager::DrawSpawnMenu(){
    const auto l=SpawnLayout(window,scenePanel.Width());
    if(l.w<1 || l.h<1)return;
    auto& hud=spawnHud;
    const int ground=int(DeployedShips(true)),space=int(DeployedShips(false)),stations=int(DeployedStations());
    if(hud.width!=l.w || hud.height!=l.h || hud.columns!=l.columns || hud.rows!=l.rows){
        hud.hover=hud.pressed=SpawnPanel::Nothing;
        hud.dirty=true;
    }
    if(hud.dirty || ground!=hud.groundShips || space!=hud.spaceShips || stations!=hud.stationParts || !hud.texture){
        spawnMenu.Reveal(l.columns,l.rows);
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(l.w,l.h,pixels,[&](auto& g){
            SpawnPanel::Paint(g,l,spawnMenu,hud.hover,hud.pressed,ground,space,stations,hud.held);
        }))return;
        UploadPanel(hud.texture,l.w,l.h,pixels);
        hud.width=l.w;hud.height=l.h;hud.columns=l.columns;hud.rows=l.rows;
        hud.groundShips=ground;hud.spaceShips=space;hud.stationParts=stations;hud.dirty=false;
    }
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<1 || h<1)return;
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),(2.f*l.x+l.w)/w-1,
                1-(2.f*l.y+l.h)/h,float(l.w)/w,float(l.h)/h);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),.93f);
    glBindTexture(GL_TEXTURE_2D,hud.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}
