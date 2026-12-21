// Included by WindowManager.cpp. Keep the hull, its pilot, and each suit
// separate. A passenger always moves in the same local frame as the ramp.
unsigned WindowManager::ShipOwner()const{
    return riding==Multiplayer::MaxShips?LocalShipId(activeShipSlot):riding;
}

bool WindowManager::ValidShipBody(int body)const{
    if(body==Multiplayer::StellarBody)return inStarSystem || showBlackHole;
    if(body==WormholeTransit::MouthBody)return inStarSystem?starSystem.IsSolarSystem():showBlackHole;
    return body>=0 && body<(inStarSystem?int(starSystem.Planets().size()):3) &&
        (!inStarSystem || !starSystem.Planets()[body].wormhole);
}
bool WindowManager::OrbitalBody(int body)const{
    return body==Multiplayer::StellarBody || (inStarSystem && body>=0 &&
           body<int(starSystem.Planets().size()) && starSystem.Planets()[body].gas);
}
double WindowManager::PrimaryRadius()const{
    return (inStarSystem?starSystem.Host().radiusSolar*Astronomy::solarRadiusAu:
            Astronomy::gargantuaHorizonAu)*Astronomy::metresPerAu;
}
double WindowManager::PrimaryMass()const{
    return (inStarSystem?starSystem.Host().massSolar:Astronomy::gargantuaMassSolar)*332946.0487;
}

glm::dvec3 WindowManager::ShipCenter(int body,double time)const{
    if(body==Multiplayer::StellarBody)return {};
    if(body==WormholeTransit::MouthBody)
        return inStarSystem?StarSystem::SaturnWormholePosition(time):WormholePhysics::GargantuaPosition(time);
    return inStarSystem?starSystem.Position(body,time):BlackHole::PlanetPosition(time,body);
}
glm::dmat3 WindowManager::ShipFrame(int body,double time)const{
    if(body==Multiplayer::StellarBody || body==WormholeTransit::MouthBody)return glm::dmat3(1);
    return inStarSystem?starSystem.WeatherFrame(body,time):BlackHole::PlanetRotationDouble(time,body);
}
bool WindowManager::OrbitAtCamera(ExplorerDrop& orbit,int* localBody)const{
    constexpr double au=Astronomy::metresPerAu;
    constexpr double earthMu=Astronomy::solarGravityAu*au*au*au/332946.0487;
    const auto eye=inStarSystem?starSystem.camera:cameraPos;
    int body=Multiplayer::StellarBody;
    double radius=PrimaryRadius(),mass=PrimaryMass();
    double nearest=std::numeric_limits<double>::max();
    const auto consider=[&](int i,const auto& planet,int parent){
        if(!(planet.massEarth>0 && planet.radiusEarth>0))return;
        const auto centre=ShipCenter(i,simulationTime);
        const double metres=planet.radiusEarth*Astronomy::earthRadiusAu*au;
        const double distance=glm::length(eye-centre)*au;
        if(distance-metres>=nearest)return;
        // Use the local Hill sphere so a distant moon cannot capture the
        // suit when it should be orbiting the planet or the system primary.
        const auto origin=parent<0?glm::dvec3(0):ShipCenter(parent,simulationTime);
        const double parentMass=parent<0?PrimaryMass():starSystem.Planets()[parent].massEarth;
        const double hill=glm::length(centre-origin)*au*std::cbrt(planet.massEarth/(3.*parentMass));
        if(distance>std::max(metres+ExplorerFlight::atmosphereTop,hill))return;
        body=i;
        radius=metres;
        mass=planet.massEarth;
        nearest=distance-metres;
    };
    if(inStarSystem){
        const auto& planets=starSystem.Planets();
        for(int i=0;i<int(planets.size());++i)
            if(!planets[i].wormhole)consider(i,planets[i],planets[i].parent);
    }else for(int i=0;i<3;++i)consider(i,InterstellarWorlds::Get(i),-1);
    if(localBody)*localBody=body;
    const auto local=glm::transpose(ShipFrame(body,simulationTime));
    const auto offset=local*((eye-ShipCenter(body,simulationTime))*au);
    const double pressure=body==Multiplayer::StellarBody?0.:FlightPressure(body);
    return orbit.BeginOrbit(body,radius,mass*earthMu,1.225*pressure,offset,
                            local*glm::dvec3(cameraFront),local*glm::dvec3(cameraUp));
}
void WindowManager::RefreshGravitySource(){
    auto& source=gravitySource;
    if(!pilot.Active() || pilot.grounded || pilot.passage.Active() ||
       (cabin.gravity && !cabin.ring.aboard) || !cabin.walking){
        source.parent=-1;
        return;
    }
    const int system=inStarSystem?activeSystemTarget:0;
    const double now=glfwGetTime();
    const auto travel=pilot.position-source.sampledAt;
    // The expensive catalogue search runs at most four times per real
    // second in normal flight. Fast travel and clock jumps invalidate it.
    if(source.parent!=pilot.body || source.system!=system || now>=source.next ||
       std::abs(simulationTime-source.time)>10 || glm::dot(travel,travel)>1.e10){
        source={system,pilot.body,pilot.body,simulationTime,now+.25,pilot.position,{}};
        const auto origin=ShipCenter(pilot.body,simulationTime);
        const auto here=origin+shipFrame*pilot.position/Astronomy::metresPerAu;
        double nearest=pilot.mu>0?std::max(0.,pilot.Altitude()):std::numeric_limits<double>::max();
        auto consider=[&](int id,const auto& p){
            if(id==pilot.body || !(p.massEarth>0 && p.radiusEarth>0))return;
            const double distance=glm::length(here-ShipCenter(id,simulationTime))*Astronomy::metresPerAu
                -p.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            if(distance>=nearest)return;
            nearest=distance;
            source.nearest=id;
            source.field.gm=p.massEarth*Astronomy::solarGravityAu*std::pow(Astronomy::metresPerAu,3)/332946.0487;
        };
        if(inStarSystem){
            const auto& planets=starSystem.Planets();
            for(int i=0;i<int(planets.size());++i)if(!planets[i].wormhole)consider(i,planets[i]);
        }else for(int i=0;i<3;++i)consider(i,InterstellarWorlds::Get(i));
    }
    if(source.nearest!=pilot.body){
        const auto delta=ShipCenter(pilot.body,simulationTime)-ShipCenter(source.nearest,simulationTime);
        source.field.radial=pilot.position+glm::transpose(shipFrame)*delta*Astronomy::metresPerAu;
    }
}
glm::vec3 WindowManager::DeckAcceleration()const{
    if(cabin.gravity && !cabin.ring.aboard && (cabin.Inside() || !pilot.grounded))
        return {0,-RingDrive::earthG,0};
    const bool other=!pilot.grounded && gravitySource.parent==pilot.body &&
        gravitySource.system==(inStarSystem?activeSystemTarget:0) && gravitySource.nearest!=pilot.body;
    const auto field=other?gravitySource.field:ExplorerFlight::Field{pilot.position,pilot.mu};
    const auto point=cabin.OccupantPosition();
    auto relative=glm::dvec3(cabin.Velocity());
    if(cabin.ring.aboard){
        const glm::dvec3 rotor(0,-cabin.ring.drive.Speed(),0);
        relative=glm::dmat3(cabin.ring.Frame())*relative+glm::cross(rotor,point);
    }
    const auto spin=pilot.angularVelocity+heading[2]*(DockControlWhole()?0.:pilot.rollRate);
    auto local=glm::vec3(glm::transpose(heading)*pilot.CabinAcceleration(field,heading*point,heading*relative,spin));
    if(cabin.ring.aboard){
        local=glm::transpose(cabin.ring.Frame())*local;
        local.y-=cabin.ring.drive.Gravity(cabin.suit.Height());
    }
    return local;
}
bool WindowManager::CabinFloating()const{
    return pilot.Active() && cabin.FreeToFly() &&
        (cabin.ring.aboard || cabin.Inside() || (!pilot.grounded && (cabin.OnRamp() || cabin.CargoFloor(cabin.feet)))) &&
        (suitFlight || cabin.suit.Airborne()) &&
        cabin.WalkingGravity(DeckAcceleration(),suitFlight,pilot.passage.Active(),astronaut.Helmeted())<.04f;
}
bool WindowManager::CabinEva()const{
    return suitFlight && CabinFloating();
}
bool WindowManager::StationEva()const{
    return suitFlight && stationMode==StationMode::Walking && !stationCabin.gravity && !stationCabin.downed;
}
bool WindowManager::CabinBootsAllowed()const{
    return astronaut.Helmeted() && pilot.Active() && cabin.FreeToFly() && !pilot.passage.Active() &&
        MagneticBoots::LowGravity(glm::length(DeckAcceleration()));
}
bool WindowManager::EvaBootsAllowed()const{
    return astronaut.Helmeted() && !fallingSuit.downed && MagneticBoots::Allowed(fallingSuit,fallingSuit,false);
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
        scenePanel.SetCurrentSystemName(system==-2?"Sun / Solar System":starSystem.Host().name);
    }
    cameraFront=front;cameraUp=up;
    navigationSelectionValid=sceneCacheValid=false;
    blackHole.InvalidateSky();
    RefreshPanel();UpdateTitle();
}
Multiplayer::ShipState WindowManager::ShipSnapshot()const{
    Multiplayer::ShipState s;
    s.owner=ShipOwner();
    if(pilot.stationParent<Multiplayer::MaxShips){
        s.stationParent=std::uint8_t(pilot.stationParent);
        s.stationPort=std::uint8_t(pilot.stationPort);
    }
    s.pilot=cabin.walking && !flight.Piloted() && flightView.awaitingArrival!=s.owner?
        Multiplayer::MaxPlayers:session.Self();
    s.system=inStarSystem?activeSystemTarget:0;s.body=pilot.body;
    s.position=pilot.position;s.velocity=pilot.velocity;s.axes=heading;
    s.orbitNormal=pilot.body==WormholeTransit::MouthBody?pilot.passage.Pack():pilot.orbitNormal;
    s.angularVelocity=pilot.angularVelocity;
    s.thrust=glm::vec3(glm::transpose(heading)*pilot.thrustDirection);
    s.fuel=pilot.fuel;s.speedLimit=pilot.speedLimit;s.throttle=pilot.throttle;
    s.hatch=cabin.door;s.rampFoot=cabin.rampFoot;s.grounded=pilot.grounded;
    s.gearUp=pilot.gearUp;
    s.floorDock=cabin.floorDock;
    s.manualGear=pilot.manualGear;
    s.ramp=cabin.ramp;s.rampEnabled=cabin.rampEnabled;
    s.powered=shipPowered;s.open=cabin.open;s.assist=unsigned(pilot.assist);
    s.inertial=pilot.inertial;s.stabilizing=pilot.stabilizing;s.landingMode=pilot.landingMode;
    s.fighter=fighterHull;s.variant=shipVariant;s.minerals=minerals;
    s.rotor=cabin.ring.drive;s.SetGravity(cabin.gravity);
    s.shower=Multiplayer::GrandYacht(shipVariant) && cabin.shower;
    s.fridges=Multiplayer::GrandYacht(shipVariant)?cabin.fridges:0;
    s.carrier=carrierHull;s.cargoOpen=cargoOpen;
    if(carrierHull)s.SetGateOpening(cargoRamp);
    s.health=float(hullCondition.Health());s.wear=float(hullCondition.wear);
    s.coating=hullCoating;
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
    flight.stationParent=s.stationParent;flight.stationPort=s.stationPort;
    flight.fuel=s.fuel;flight.speedLimit=s.speedLimit;flight.throttle=s.throttle;
    flight.thrustDirection=glm::dmat3(s.axes)*glm::dvec3(s.thrust);
    flight.grounded=s.grounded!=0;flight.assist=ExplorerFlight::Assist(s.assist);
    flight.gearUp=!flight.grounded && s.gearUp;
    flight.manualGear=!flight.grounded && s.manualGear;
    flight.inertial=s.inertial!=0;flight.stabilizing=s.stabilizing!=0;flight.landingMode=s.landingMode!=0;
    return flight;
}

ExplorerFlight WindowManager::ShipMotion(const Multiplayer::ShipState& s)const{
    if(s.body==WormholeTransit::MouthBody)return RestoreFlight(s,0,0,0);
    if(s.body==Multiplayer::StellarBody)
        return RestoreFlight(s,PrimaryRadius()/(Astronomy::earthRadiusAu*Astronomy::metresPerAu),PrimaryMass(),0);
    if(inStarSystem){
        const auto& p=starSystem.Planets()[s.body];
        return RestoreFlight(s,p.radiusEarth,p.massEarth,FlightPressure(s.body));
    }
    const auto& p=InterstellarWorlds::Get(s.body);
    return RestoreFlight(s,p.radiusEarth,p.massEarth,FlightPressure(s.body));
}

double WindowManager::ParkedGravity(const Multiplayer::ShipState& s)const{
    if(!s.grounded || s.gravity || s.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(s.body))return 0.;
    return glm::length(ShipMotion(s).CabinAcceleration());
}

void WindowManager::RestoreShip(const Multiplayer::ShipState& s){
    const auto inverse=glm::transpose(shipAxes*cabin.ring.Frame());
    const auto look=inverse*cameraFront,up=inverse*cameraUp;
    pilot=ShipMotion(s);
    fighterHull=s.fighter!=0;shipVariant=s.variant;minerals=s.minerals;
    carrierHull=s.carrier!=0;cargoOpen=carrierHull && s.cargoOpen;
    cargoRamp=s.GateOpening();
    cabin.loading=s.GateReady();
    hullCondition.Restore(s.health,s.wear);
    hullCoating=s.coating;
    heading=glm::dmat3(s.axes);
    shipFrame=ShipFrame(s.body,simulationTime);
    shipAxes=glm::mat3(shipFrame*heading);
    cabin.endurance=shipVariant==Multiplayer::EnduranceHull;
    cabin.SetFittings(shipVariant,fighterHull,carrierHull);
    cabin.ring.drive=s.rotor;cabin.SetGravity(s.gravity!=0);
    cabin.shower=s.shower;
    cabin.fridges=s.fridges;
    const auto basis=shipAxes*cabin.ring.Frame();
    cameraFront=glm::normalize(basis*look);
    cameraUp=deckAlignTime>0 || CabinFloating()?glm::normalize(basis*up):basis[1];
    cabin.open=s.open!=0;cabin.door=s.hatch;cabin.rampFoot=s.rampFoot;shipPowered=s.powered!=0;
    cabin.floorDock=s.floorDock;
    cabin.rampEnabled=s.rampEnabled!=0;cabin.ramp=s.ramp;
}

void WindowManager::PublishShip(){
    if(pilot.Active() && !replica && session.Self()<Multiplayer::MaxPlayers){
        if(flight.Piloted() && cabin.walking)flightView.awaitingArrival=ShipOwner();
        session.PublishShip(ShipSnapshot(),mining?&deposits.Source():nullptr);
    }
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
    if(pilot.Active() && HasPulseBank() && !flight.active && !session.Active() && fighterView.practice.body>=0)
        ships.push_back(fighterView.practice);
    const auto active=ShipOwner();
    const int here=inStarSystem?activeSystemTarget:0;
    // The entry anchor is only a reference frame. It must never leave a
    // stationary hull or passenger in the path of the next approaching ship.
    if(pilot.passage.Active() || PassengerWarping() ||
       (flight.Piloted() && flight.drive==SystemFlight::Drive::FTL && !flightView.ignitionDeadline)){
        ships.clear();
        std::erase_if(visitors,[&](const auto& v){return v.pose.walking!=active+1;});
    }else{
        std::array<bool,Multiplayer::MaxShips> crossing{};
        const auto hidden=std::erase_if(ships,[&](const auto& s){
            if(!s.InTransit())return false;
            if(s.owner<crossing.size() && !(pilot.Active() && s.owner==active))crossing[s.owner]=true;
            return true;
        });
        if(hidden)std::erase_if(visitors,[&](const auto& v){
            const unsigned slot=v.pose.walking-1;
            return slot<crossing.size() && crossing[slot];
        });
    }
    // The wearer and the ring arrive in different packets. Rotate the
    // transmitted resting pose onto the displayed bunk, including the
    // orientation of the limbs, rather than letting it trail the pillow.
    const auto placeSleeper=[](Multiplayer::Pose& p,RingDrive drive){
        if(p.variant!=Multiplayer::EnduranceHull || !p.sleepSlot || p.sleepSlot>RingDeck::bunkCount ||
           p.ragdoll || !RingDrive::InRing(p.crew))return;
        const auto style=AstronautMesh::Style(p.style);
        const float scale=AstronautMesh::Scale(style,p.look);
        const auto rig=CabinMotion::RigFor(style,p.look);
        const auto point=RingDeck{drive}.BunkPoint(p.sleepSlot-1,scale,LuxuryAmenities::BackClearance(scale,rig));
        const auto tangent=[](glm::vec3 x){return RingDeck::Basis(std::atan2(x.z,x.x));};
        const glm::mat4 turn(tangent(point)*glm::transpose(tangent(p.crew)));
        for(auto& bone:p.bones)bone=turn*bone;
        p.crew=point;
    };
    // A passenger's sampled system can lag behind the hull. Resolve
    // attachments before filtering remote systems for rendering.
    for(auto& visitor:visitors){
        auto& p=visitor.pose;
        if(p.mode!=Multiplayer::Pose::Suit || !p.walking)continue;
        const unsigned slot=p.walking-1;
        if(pilot.Active() && slot==active){
            if(cabin.endurance)placeSleeper(p,cabin.ring.drive);
            p.body=pilot.body;p.system=here;
            p.position=(pilot.position+heading*glm::dvec3(p.crew))/Astronomy::metresPerAu;
            p.axes=glm::mat3(heading);
        }else for(const auto& s:ships)if(s.owner==slot){
            if(s.variant==Multiplayer::EnduranceHull)placeSleeper(p,s.rotor);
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
        visitor.cargoRamp=s.GateOpening();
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
        astronaut.AddVisitor(pose,glm::vec3(image),false,s.thrust,0,1.e6f,s.GateOpening(),
                             {},false,{},true,0,false,{},0,float(s.gearUp!=0));
    }
    std::erase_if(wormholeSightlines,[&](const auto& link){return !tracked[link.owner];});
}

void WindowManager::SetAirlock(bool doors,bool ramp){
    if(((doors && !cabin.open) || (ramp && !cabin.rampEnabled)) &&
       SurveyWater(pilot,shipVariant).Wet(glm::length(pilot.position))){
        ShowStatusToast("Pressure lock   Surface before opening the hatch");return;
    }
    if(cabin.foldingRamp){
        if(doors==cabin.open)doors=ramp;
        ramp=doors;
    }
    if((flight.Piloted() || PassengerWarping()) && (doors || ramp)){ShowStatusToast("Ship sealed during FTL");return;}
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
        if(session.Active() && !cabin.foldingRamp)session.SetRamp(ShipOwner(),ramp);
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
    if(!pilot.Active()){passengerWarp={};return;}
    const auto self=session.Self();
    const auto owner=ShipOwner();
    const bool borrowed=riding<Multiplayer::MaxShips;
    if(borrowed && session.ShipGeneration(owner)!=boardedGeneration){LeaveHull(true);return;}
    const auto current=session.ShipById(owner);
    if(flightView.awaitingArrival!=Multiplayer::MaxShips){
        if(owner!=flightView.awaitingArrival || !session.Connected() || !cabin.walking)
            flightView.awaitingArrival=Multiplayer::MaxShips;
        else if(!flight.Piloted() && current && current->system==(inStarSystem?activeSystemTarget:0) &&
                current->body==pilot.body){
            flightView.awaitingArrival=Multiplayer::MaxShips;
            session.RequestPilot(Multiplayer::MaxShips);
            if(cabin.helmSeated || cabin.passenger>=0){
                const int seat=cabin.helmSeated?int(Multiplayer::HelmSeat):
                    cabin.passenger+(cabin.GrandSalon()?PassengerSeats::count:0);
                session.RequestSeat(owner,unsigned(seat));
                cabin.seatTimeout=glfwGetTime()+1.6;
            }
        }
    }
    if(current){
        const auto& s=*current;
        const int here=inStarSystem?activeSystemTarget:0;
        if(!replica && !cabin.walking && s.pilot==self && s.system!=here)return;
        if(!s.health){
            // A zero-health snapshot may beat the repeated loss event.
            // Never subtract velocities from different planet frames or
            // treat an ordinary network position correction as an impact.
            glm::dvec3 motion{};
            if(s.system==here && s.body==pilot.body && session.TakeShipImpact(owner)){
                motion=ShipCollision::SeatMotion(heading,s.velocity-pilot.velocity,
                                                s.angularVelocity-pilot.angularVelocity);
                pilot.velocity=s.velocity;pilot.angularVelocity=s.angularVelocity;
            }
            LeaveWreck(motion);return;
        }
        // The arrival packet may be the first one after a gap. Follow the
        // validated same-generation hull, even if no tunnel packets arrived.
        const bool mouth=s.body==WormholeTransit::MouthBody && (s.system==0 || s.system==-2) &&
            (here==0 || here==-2);
        if(s.system!=here && replica && (mouth || (borrowed && s.HasFtl())))SelectShipSystem(s.system);
        if(s.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(s.body)){
            if(borrowed)LeaveHull(true);
            else replica=false;
            return;
        }
        const bool remote=s.pilot!=self && (borrowed || s.pilot!=Multiplayer::MaxPlayers);
        if(remote && borrowed && s.Warping()){
            if(passengerWarp.owner!=owner){
                passengerWarp={owner};
                ShowStatusToast("FTL engaged   E to stand");
                nextFlightStatus=glfwGetTime()+2.;
            }
            passengerWarp.strength=s.WarpStrength();
            if(pilotPending){session.RequestPilot(Multiplayer::MaxShips);pilotPending=false;}
        }else passengerWarp={};
        const bool impact=session.TakeShipImpact(owner);
        if(impact && s.grounded && !s.carrier)CargoFlight::RecoverLanding(freight,s,session.Ships());
        if(remote || replica || pilotPending || impact){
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
            hullCoating.Retain(s.coating);
            if(glfwGetTime()>=mooringPending[owner]){
                pilot.stationParent=s.stationParent;pilot.stationPort=s.stationPort;
            }
            if(session.Docking(owner).phase==Multiplayer::DockPhase::Linked)
                pilot.fuel=std::min(pilot.fuel,s.fuel);
            cabin.open=s.open!=0;cabin.rampEnabled=s.rampEnabled!=0;
            if(!dock.Active())cabin.floorDock=s.floorDock;
            if(s.carrier){
                if(!dock.Locked())cargoOpen=s.cargoOpen!=0;
                cargoRamp=s.GateOpening();
                cabin.loading=s.GateReady();
            }
            cabin.SetGravity(s.gravity!=0);
            cabin.shower=s.shower;
            cabin.fridges=s.fridges;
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
    FleetCollision::GroundBoarding boarding;
    std::optional<glm::vec3> climb;
    for(const auto& s:ships){
        if(!s.grounded || !s.health || s.system!=(inStarSystem?activeSystemTarget:0) || s.body!=body)continue;
        const auto inverse=glm::transpose(glm::dmat3(s.axes));
        boarding.Consider(s,inverse*(suit-s.position),inverse*glm::dvec3(astronaut.EvaVelocity()),interact);
    }
    const auto nearest=boarding.ship;
    if(!nearest)return interact && OpenNearbyDoor();
    const auto local=boarding.local;
    const glm::vec2 feet(local.x,local.z);
    const bool crossed=boarding.contact==boarding.Gate || boarding.contact==boarding.Hatch;
    const unsigned slot=Multiplayer::ShipSlot(nearest->owner);
    if(nearest->owner==LocalShipId(slot) && MarketLocked(slot)){
        if(interact)ShowStatusToast("Wait for the pending sale");
        return interact;
    }
    const bool allowed=ShipAllowed(nearest->owner);
    const bool open=nearest->open && nearest->hatch>=.999f;
    if(!allowed && !crossed && !open){
        if(interact){
            if(NearbyReader()==nearest->owner)ScanReader(nearest->owner);
            else ShowStatusToast("Private ship   Approach the amber reader beside the ramp");
        }
        return interact;
    }
    if(nearest->variant==Multiplayer::LyraHull && (nearest->open || nearest->hatch>0) &&
       (!open || nearest->ramp<.999f)){
        if(interact)ShowStatusToast("Wait for the folding ramp");
        return interact;
    }
    if(!crossed && open && (!nearest->rampEnabled || nearest->ramp<.999f)){
        // Climb over the sill without changing either control on the hull.
        if(!interact || std::abs(feet.x)>1.5f || feet.y<ExplorerCabin::sill-2.f){
            if(interact)ShowStatusToast("Move closer to the open doors   E   Climb in");
            return interact;
        }
        climb=glm::vec3(local);
    }else if(!crossed && !allowed && (std::abs(feet.x)>1.5f || feet.y<ExplorerCabin::edge-1.f)){
        if(interact)ShowStatusToast("Walk up the open ramp");
        return interact;
    }else if(!crossed && nearest->powered && (!nearest->open || !nearest->rampEnabled)){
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
    const bool walking=!climb && !astronaut.SwimmingFully() && !astronaut.Ragdoll() &&
                       !astronaut.Recovering() && !astronaut.Carried();
    LeaveAstronaut(hand.held || rescue.passenger<Multiplayer::MaxPlayers);
    EnterCabin(*nearest,feet,thirdPerson,climb);
    if(walking && glm::length(astronaut.EvaVelocity())>.01f && std::abs(local.y-cabin.suit.Height())<.85){
        const float before=cabin.suit.Height();
        astronaut.BoardOnFoot(cabin,glm::mat3(heading),float(local.y));
        auto& eye=inStarSystem?starSystem.camera:cameraPos;
        eye+=shipFrame*heading[1]*double(cabin.suit.Height()-before)/Astronomy::metresPerAu;
    }
    if(interact && allowed && !crossed && !open && (!nearest->open || !nearest->rampEnabled))
        SetAirlock(true,true);
    return true;
}

// Cross the ramp or dock seam without taking control of the hull.
void WindowManager::EnterCabin(const Multiplayer::ShipState& s,glm::vec2 feet,bool thirdPerson,
                               std::optional<glm::vec3> climb){
    boardingBlend=deckAlignTime=0;
    const auto look=cameraFront,up=cameraUp;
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
    }else if(mine && !replica && ShipDocking::Ready(s)){
        for(unsigned i=0;i<visitingDocks.size();++i){
            auto& link=visitingDocks[i];
            if(!link.Locked() || link.partner!=s.owner || !ShipDocking::Joined(s,unattended[i]))continue;
            const auto& host=unattended[i];
            dock.Begin(s,host,session.ShipGeneration(host.owner));
            dock.elapsed=dock.duration;
            link={};
            break;
        }
    }
    cabin={};cabin.walking=true;cabin.thirdPerson=thirdPerson;
    cabin.feet=feet;
    RestoreShip(s);
    cabin.carrier=carrierHull;
    cabin.luxury=Multiplayer::LuxuryTier(shipVariant);cabin.grand=Multiplayer::GrandYacht(shipVariant);
    if(climb)cabin.StartClimb(*climb);
    cameraUp=CabinEva()?up:shipAxes[1];
    cameraFront=std::abs(glm::dot(look,cameraUp))<.999f?look:shipAxes[2];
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

// Only a confirmed hull loss can harm the crew. A sale, undo, lost
// network connection or a reused fleet slot also calls LeaveHull(true).
void WindowManager::LeaveWreck(glm::dvec3 seatMotion){
    const bool inside=!cabin.walking || cabin.helmSeated || cabin.passenger>=0 || cabin.inPortLift ||
        (cabin.liftTime>0 && !cabin.Climbing()) || cabin.CoveredDeck();
    // Eject everyone into the actual surrounding pressure. A grounded wreck
    // on Earth and a breached hull in orbit have different outcomes.
    const bool injured=inside && !replica && !pilotPending && !cabin.walking && unsigned(astronaut.style)<2;
    if(injured){
        condition.HullLoss(seatMotion.x,seatMotion.y,seatMotion.z);
        activity.dirty=true;
    }
    LeaveHull(true); // Clears pilot.Active() before any duplicate report.
    if(injured)ShowStatusToast(std::string("Ship lost   ")+condition.Warning()+"   H for health");
}

void WindowManager::ReleaseHull(bool destroy){
    slalom={};
    if(pilot.Active()){
        passengerWarp={};
        boardingBlend=deckAlignTime=0;
        evaTurn={};
        if(riding==Multiplayer::MaxShips){
            // A crash must reach the host before this slot can be recycled.
            if(destroy && !(hullCondition.Destroyed() && session.Connected()))ForgetShip(activeShipSlot);
            else StoreShip();
        }
        session.RequestPilot(Multiplayer::MaxShips);
        if(cabin.helmSeated || cabin.passenger>=0 || cabin.pendingSeat>=0)session.RequestSeat(Multiplayer::MaxShips,0);
    }
    pilot={};replica=pilotPending=false;riding=Multiplayer::MaxShips;boardedGeneration=0;
}

void WindowManager::LeaveHull(bool destroy){
    if(!destroy && (flight.Piloted() || PassengerWarping())){ShowStatusToast("Ship sealed during FTL");return;}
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
    if(!ground && fallingSuit.Begin(pilot,cabin,heading,true) && cabin.downed){
        fallingSuit.BeginRagdoll(cabin,glm::mat3(heading));
        fallingSuit.priorThirdPerson=cabin.priorThirdPerson;
    }
    ReleaseHull(destroy);
    if(ground){
        LandSuit(body,point,first);
        if(!destroy && astronaut.active && !astronaut.SwimmingFully() && cabin.FreeToFly() && cabin.suit.Stepping() &&
           rescue.carrier==Multiplayer::MaxPlayers)
            astronaut.DisembarkOnFoot(cabin,glm::mat3(heading),glm::length(point));
    }
    else{
        cabin.thirdPerson=!first;
        fieldOfView=first?73.f:54.f;
        AdvanceDrop(0);
    }
    UpdatePlaybackControls();sceneCacheValid=false;
    if(destroy)ShowStatusToast("Ship lost");
}

bool WindowManager::BoardFromSpace(bool interact){
    if(!fallingSuit.Active() || (interact && fallingSuit.downed) || RescueBusy())return false;
    SampleWorldShips(evaShips);
    return BoardFromSpace(interact,evaShips);
}

bool WindowManager::BoardFromSpace(bool interact,const std::vector<Multiplayer::ShipState>& ships,
                                   glm::dvec3 before,double dt,const PriorHulls& previous){
    if(!fallingSuit.Active() || (interact && fallingSuit.downed) || RescueBusy())return false;
    const int system=inStarSystem?activeSystemTarget:0;
    HullWalk::Boarding entry;
    for(const auto& s:ships){
        if(Multiplayer::Station(s.variant) || !FleetCollision::Present(s,system,fallingSuit.body) ||
           s.owner>=Multiplayer::MaxShips)continue;
        const unsigned slot=Multiplayer::ShipSlot(s.owner);
        if(s.owner==LocalShipId(slot) && MarketLocked(slot))continue;
        const auto old=previous[slot];
        entry.Consider(s,fallingSuit,interact,before,dt,
                       old && old->owner==s.owner && s.pilot==Multiplayer::MaxPlayers?old:nullptr);
    }
    if(!entry.ship)return false;
    const auto& s=*entry.ship;
    if(entry.contact==HullWalk::Boarding::Door){
        if(!s.open && !ShipAllowed(s.owner)){
            if(NearbyReader()==s.owner)ScanReader(s.owner);
            else ShowStatusToast("Private ship   Scan your card beside the hatch");
            return true;
        }
        if(!s.open){
            const auto slot=Multiplayer::ShipSlot(s.owner);
            if(session.Active())session.SetHatch(s.owner,true);
            else if(s.owner==LocalShipId(slot)){
                unattended[slot].open=1;
                if(s.variant==Multiplayer::LyraHull)unattended[slot].rampEnabled=1;
            }
        }
        ShowStatusToast(!s.open || s.hatch<.999f?"Airlock opening   Fly through the centre":
            "Hatch clear   Align with the deck and fly through");
        nextFlightStatus=glfwGetTime()+1.5;
        return true;
    }
    const bool downed=fallingSuit.downed;
    const bool third=downed?fallingSuit.priorThirdPerson:cabin.thirdPerson;
    const auto front=cameraFront,up=cameraUp;
    const bool onBoots=fallingSuit.boots.Locked() && fallingSuit.boots.owner==int(s.owner);
    const float stride=onBoots?fallingSuit.boots.gait:0;
    boardingFov=fieldOfView;
    LeaveAstronaut(true);
    EnterCabin(s,{float(entry.local.x),float(entry.local.z)},third);
    const auto velocity=glm::vec3(entry.velocity);
    cabin.suit.SetAirborneMotion(float(entry.local.y),velocity);
    cabin.gait=stride;
    cameraFront=front;cameraUp=up;
    boardingBlend=1;
    deckAlignTime=.38f;
    if(downed)ToggleDeckRagdoll(&velocity);
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    // RenderFrame applies the rolled helmet offset once, including the first frame.
    eye=ShipCenter(s.body,simulationTime)+shipFrame*(pilot.position+heading*glm::dvec3(cabin.Eye()))/Astronomy::metresPerAu;
    SyncCameraAngles();
    if(!downed)ShowStatusToast(entry.contact==HullWalk::Boarding::Interior?
        "Aboard   Hold F at a control panel":"Ramp secured   Move forward through the airlock");
    nextFlightStatus=glfwGetTime()+1.5;
    return true;
}

void WindowManager::AdvanceDrop(float dt,const std::vector<Multiplayer::ShipState>& previous){
    auto& suit=fallingSuit;
    const int body=suit.body;
    const auto frame=ShipFrame(body,simulationTime);
    const bool mouth=body==WormholeTransit::MouthBody;
    const auto before=suit.position;
    const int system=inStarSystem?activeSystemTarget:0;
    bool touchedGround=false;
    const auto hardImpact=[&](double speed){
        const bool heavy=(StationOutfit()&24)==16;
        return SuitImpact::Hard(speed*(heavy?.78:1.));
    };
    const auto land=[&](glm::dvec3 incoming,double closingSpeed){
        // LandSuit clears the drop. Transfer the impact and the player's
        // original camera preference before switching controllers.
        const bool downed=suit.downed || hardImpact(closingSpeed);
        if(hardImpact(closingSpeed))RecordImpact(closingSpeed,!suit.downed,suit.downed);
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
    if(!concourse.Inside())suit.AdvanceRagdoll(dt);
    suit.boots.Animate(dt);
    if(suit.CanManeuver())RotateEva(dt);
    else evaTurn={};
    const auto held=[&](int key){return engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.f:0.f;};
    const bool fast=held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT);
    const auto motion=glm::vec2(held(GLFW_KEY_D)-held(GLFW_KEY_A),held(GLFW_KEY_W)-held(GLFW_KEY_S));
    const bool wasLocked=suit.boots.Locked();
    auto& ships=evaShips;
    if(dt>0 || wasLocked || concourse.Inside())SampleWorldShips(ships);
    if(concourse.Inside()){
        const auto* hub=HubDeck::Find(ships,concourse.hub);
        if(hub && HubDeck::Present(*hub,system,body) && session.ShipGeneration(hub->owner)==concourse.generation){
            concourse.occupied=hub->Moored()?1:0;
            for(const auto& s:ships)if(s.stationParent==hub->owner && s.stationPort<Multiplayer::HubPorts)
                concourse.occupied|=std::uint16_t(1u<<s.stationPort);
            const bool move=isFocused && !EditingText() && !engineMenu.Open() && !mainMenu.Visible() &&
                !session.SalePending() && !shipFocus && concourse.kiosk<0;
            WalkHub(*hub,dt,move?motion:glm::vec2(0),move && fast);
            return;
        }
        concourse={};suit.boots={};
        nextFlightStatus=0;
    }
    if(wasLocked){
        const auto id=unsigned(suit.boots.owner);
        const auto target=std::find_if(ships.begin(),ships.end(),[&](const auto& s){return s.owner==id;});
        const bool controls=isFocused && !EditingText() && !engineMenu.Open() && !mainMenu.Visible() &&
            !shipFocus && !contextSearch.held && !spawnMenu.open && !inventoryOpen;
        const auto start=suit.boots.pelvis;
        if(target!=ships.end() && HullWalk::Step(suit,*target,session.ShipGeneration(id),system,suitFlight,
            frame,cameraFront,cameraUp,controls?motion:glm::vec2(0),fast,!cabin.thirdPerson,dt,ships,GearPosition(id))){
            const auto& gait=suit.boots.suit;
            if(!suit.boots.Locked())nextFlightStatus=0;
            if(!gait.Airborne())PlayFootfall(gait.Footfall(),gait.RunningStep(),float(glm::distance(start,suit.boots.pelvis)),dt);
            if(!BoardFromSpace(false,ships))UpdateDropView();
            return;
        }
        suit.boots.Release();
        nextFlightStatus=0;
    }
    const auto input=suit.CanManeuver() && dt>0?PackInput(motion,fast):glm::vec3(0);
    const auto drive=SuitPack::Direction(input,cameraFront,cameraUp);
    const auto axis=glm::transpose(frame)*glm::dvec3(drive);
    auto halfBurn=suit.LiftImpulse(fast?2:1,axis,.5*dt);
    if(suitFlight && suit.CanManeuver() && dt>0 && held(GLFW_KEY_BACKSPACE) &&
       isFocused && !EditingText() && !engineMenu.Open() && !mainMenu.Visible() &&
       !shipFocus && !contextSearch.held && !spawnMenu.open && !inventoryOpen){
        const double limit=SuitPack::acceleration*(fast?2.:1.)*dt*(Kit().service>glfwGetTime()?1.45:1.);
        const auto burn=HullWalk::MatchVelocity(suit,ships,system,limit);
        halfBurn=.5*burn;
        const auto local=glm::vec3(frame*(burn/limit));
        packDrive={glm::dot(local,glm::normalize(glm::cross(cameraFront,cameraUp))),
                   glm::dot(local,cameraUp),glm::dot(local,cameraFront)};
        packThrust=glm::length(local)*(fast?1.f:.64f);
    }
    packAcceleration=dt>0?2.*glm::length(halfBurn)/dt:0.;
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
    }else if(OrbitalBody(body)){
        // Gas giants and the system primary have no walkable surface.
        if(suit.Advance(dt,[&](glm::dvec3){return suit.radius;}) || !suit.FreeFlight()){
            UpdateDropView();
            LeaveAstronaut();
            ShowStatusToast("Leaving orbital EVA   Free camera");
            return;
        }
    }else touchedGround=suit.Advance(dt,[&](glm::dvec3 up){return FlightSurface(body,frame*up);},suitFlight);
    if(!mouth){
        packThrust=std::max(packThrust,suit.brakeOutput);
        if(dt>0)packAcceleration+=suit.brakeDeltaV/dt;
        suit.velocity+=halfBurn;
        if(!suit.FreeFlight() && !(suitFlight && suit.CanManeuver())){
            const auto up=glm::vec3(frame*glm::normalize(suit.position));
            cameraFront=glm::normalize(glm::quat(cameraUp,up)*cameraFront);
            cameraUp=up;
        }
    }
    if(dt>0 && system==(inStarSystem?activeSystemTarget:0)){
        // Rolling the suit cannot make a wall into a landing surface.
        const auto vertical=suit.FreeFlight()?glm::transpose(frame)*glm::dvec3(cameraUp):glm::normalize(suit.position);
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
        const auto attach=[&](const Multiplayer::ShipState& ship){
            if(wasLocked || suitFlight || !astronaut.Helmeted() || suit.downed || ship.owner>=Multiplayer::MaxShips ||
               !FleetCollision::Near(ship,suit.position-ship.position,1.1))return false;
            if(!HullWalk::Attach(suit,ship,session.ShipGeneration(ship.owner),system,suitFlight,
                                 frame,cameraFront,cameraUp,astronaut.style))return false;
            nextFlightStatus=0;
            return true;
        };
        PriorHulls oldBySlot{};
        for(const auto& prior:previous){
            const auto slot=Multiplayer::ShipSlot(prior.owner);
            if(slot<oldBySlot.size() && prior.pilot==Multiplayer::MaxPlayers &&
               prior.owner==LocalShipId(slot) && FleetCollision::Present(prior,system,body))
                oldBySlot[slot]=&prior;
        }
        for(const auto& ship:ships){
            if(!FleetCollision::Present(ship,system,body) || ship.owner>=Multiplayer::MaxShips)continue;
            const auto old=oldBySlot[Multiplayer::ShipSlot(ship.owner)];
            const auto incoming=suit.velocity;
            if(FleetCollision::Sweep(ship,before,suit.position,suit.velocity,vertical,dt,
                                     old && old->owner==ship.owner && ship.pilot==Multiplayer::MaxPlayers?old:nullptr,
                                     &impactSpeed,FleetCollision::Enclosed(ship,ships),
                                     GearPosition(ship.owner),!suit.downed && suit.FreeFlight())){
                touchedGround=false;
                if(ship.grounded && supported(incoming)){
                    // A parked hull can still supply magnetic footing in weak gravity.
                    if(!hardImpact(impactSpeed) && attach(ship)){
                        if(!BoardFromSpace(false,ships))UpdateDropView();
                    }else land(incoming,impactSpeed);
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
        if(hardImpact(impactSpeed))RecordImpact(impactSpeed,false,suit.downed);
        if(!suit.downed && hardImpact(impactSpeed)){
            const auto axes=ExplorerDrop::ViewAxes(cameraUp,cameraFront);
            suit.BeginRagdoll(cabin,glm::transpose(glm::mat3(frame))*axes);
            fieldOfView=54.f;
            packThrust=0;
            nextFlightStatus=0;
        }
        if(!(touchedGround && hardImpact(suit.touchdownSpeed)) && BoardFromSpace(false,ships,before,dt,oldBySlot))return;
        if(!touchedGround)for(const auto& ship:ships)if(attach(ship))break;
    }
    if(touchedGround){
        land(suit.touchdownVelocity,suit.touchdownSpeed);
        return;
    }
    UpdateDropView();
}

void WindowManager::UpdateDropView(){
    const auto& suit=fallingSuit;
    const auto frame=ShipFrame(suit.body,simulationTime);
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=ShipCenter(suit.body,simulationTime)+(frame*suit.position+glm::dvec3(cameraUp)*double(DropEyeOffset()))/Astronomy::metresPerAu;
    sceneCacheValid=false;
    if(glfwGetTime()>=nextFlightStatus){
        nextFlightStatus=glfwGetTime()+.25;
        if(suit.downed){
            ShowStatusToast("Hard impact   X to recover");
            return;
        }
        if(suit.boots.Locked()){
            ShowStatusToast("Magnetic boots locked   WASD walk   Space push off   C flight pack");
            return;
        }
        for(const auto& hub:evaShips)if(HubDeck::Present(hub,inStarSystem?activeSystemTarget:0,suit.body) &&
            HubDeck::AtLift(glm::transpose(glm::dmat3(hub.axes))*(suit.position-hub.position))){
            ShowStatusToast(suitFlight?"Alt+E   Station concourse   Backspace   Match velocity":
                "Alt+E   Station concourse");return;
        }
        std::ostringstream info;
        info<<(suitFlight?"EVA   ":"Free fall   ")<<std::fixed<<std::setprecision(1)
            <<(glm::length(suit.position)-suit.radius)*.001<<" km   |   "<<glm::length(suit.velocity)
            <<" m/s   |   F  Aft hatch   |   "<<(!astronaut.Helmeted()?"Equip a space suit for EVA":
                !suitFlight?(EvaBootsAllowed()?"Boots armed   Approach slowly   C pack":"C flight pack on"):
                "WASD   Space / Ctrl   Q / E roll   Backspace match hull")<<(suit.brakeOutput>0?"   Descent brake active":"")
            <<"   |   V Camera";
        ShowStatusToast(info.str());
    }
}

void WindowManager::AdvanceUnattended(float dt){
    if(!HasUnattended())return;
    const auto ships=session.Ships();
    // Update free anchors first, then each module after its parent. Fleet
    // slots can be recycled, so their numerical order is not a hierarchy.
    std::array<bool,Multiplayer::VehiclesPerPlayer> pending{};
    for(bool following:{false,true})for(unsigned slot=0;slot<unattended.size();++slot)
        if(unattended[slot].body>=0 && visitingDocks[slot].Locked()==following){
            fleetStarts[slot]=ShipCollision::Previous(unattended[slot]);
            pending[slot]=unattended[slot].Moored() ||
                freight.mounting[LocalShipId(slot)].parent<Multiplayer::MaxShips;
            if(!pending[slot])AdvanceOneShip(unattended[slot],slot,dt,ships);
        }
    auto advance=[&](auto&& self,unsigned slot)->void{
        if(!pending[slot])return;
        pending[slot]=false;
        const unsigned parent=unattended[slot].Moored()?unattended[slot].stationParent:
            freight.mounting[LocalShipId(slot)].parent;
        const auto index=Multiplayer::ShipSlot(parent);
        if(parent==LocalShipId(index))self(self,index);
        AdvanceOneShip(unattended[slot],slot,dt,ships);
    };
    for(unsigned slot=0;slot<pending.size();++slot)advance(advance,slot);
    if(session.Active() || dt<=0)return;
    for(unsigned i=0;i<unattended.size();++i){
        auto& a=unattended[i];
        if(a.body<0)continue;
        for(unsigned j=i+1;j<unattended.size() && a.health>0;++j){
            auto& b=unattended[j];
            if(b.body!=a.body || freight.Linked(a.owner,b.owner))continue;
            if((visitingDocks[i].Locked() && visitingDocks[i].partner==b.owner) ||
               (visitingDocks[j].Locked() && visitingDocks[j].partner==a.owner))continue;
            if(ShipCollision::Advance(a,fleetStarts[i],b,fleetStarts[j],
                visitingDocks[i].Locked() || (dock.Locked() && dock.partner==a.owner),
                visitingDocks[j].Locked() || (dock.Locked() && dock.partner==b.owner),{},nullptr,nullptr,&freight) &&
                b.health<=0){ShipDestroyed(b);ForgetShip(j);}
        }
        if(a.health<=0){ShipDestroyed(a);ForgetShip(i);}
    }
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
        const bool impact=session.TakeShipImpact(s.owner);
        if(current.pilot!=Multiplayer::MaxPlayers){
            // A remote pilot can drive off, or return to another berth.
            // Reacquire the deck transform when ownership comes back.
            visitingDocks[slot]={};
            freight.mounting[s.owner]={};
            s=current;return;
        }
        if(s.pilot!=Multiplayer::MaxPlayers || impact)s=current;
        if(impact && s.grounded && !s.carrier)CargoFlight::RecoverLanding(freight,s,ships);
        if(glfwGetTime()>=mooringPending[s.owner]){
            s.stationParent=current.stationParent;s.stationPort=current.stationPort;
        }
        if(session.Docking(s.owner).phase==Multiplayer::DockPhase::Linked)
            s.fuel=std::min(s.fuel,current.fuel);
        s.minerals=current.minerals;
        s.coating.Retain(current.coating);
        s.health=std::min(s.health,current.health);
        if(s.health<=.25f)s.powered=0;
        s.open=current.open;s.rampEnabled=current.rampEnabled;
        s.floorDock=current.floorDock;
        if(s.carrier){
            s.cargoOpen=current.cargoOpen;
            s.cargoTravel=current.cargoTravel;
        }
        s.SetGravity(current.gravity!=0);
        s.shower=current.shower;
        s.fridges=current.fridges;
    }
    if(s.variant==Multiplayer::EnduranceHull)s.rotor.Advance(dt);
    if(!session.Active())CargoDeck::AdvanceGate(s,dt);
    ExplorerCabin::AdvanceAirlock(s.variant==Multiplayer::LyraHull,s.open,s.rampEnabled,s.hatch,s.ramp,dt);
    if(s.Moored()){
        if(StationDock::Resolve(s,ships,unattended,LocalShipId(0))){
            session.PublishShip(s);
            return;
        }
        StationDock::Release(s);
    }
    // Resolve exposure before the docked paths return. The anchor
    // integrates the pair but does not own the follower's coating.
    if(!s.grounded && !Multiplayer::Station(s.variant) && s.body!=WormholeTransit::MouthBody &&
       s.system==(inStarSystem?activeSystemTarget:0) && ValidShipBody(s.body) &&
       glm::dot(s.velocity,s.velocity)>900.*900.){
        const auto motion=ShipMotion(s);
        s.coating.Expose(glm::transpose(glm::dmat3(s.axes))*s.velocity,
            motion.AmbientDensity(glm::length(s.position)),
            AtmosphericFlight::NoseRadius(s.variant,s.carrier,s.fighter),dt);
    }
    auto& link=visitingDocks[slot];
    const auto clearance=session.Docking(s.owner);
    // A locally driven pair gets a single integration below in FlyShip.
    // Advancing its second hull here would drift it by one orbital tick.
    if(pilot.Active() && !replica && !session.Active() && dock.Locked() &&
       dock.pairFlight && s.owner==dock.partner)return;
    if(clearance.phase==Multiplayer::DockPhase::Linked && clearance.Follower()==s.owner){
        if(pilot.Active() && !replica && clearance.Anchor()==ShipOwner())return;
        for(const auto& receiver:ships)if(receiver.owner==clearance.Anchor()){
            ShipDocking::Follow(s,receiver);
            session.PublishShip(s);
            return;
        }
    }
    if(clearance.phase==Multiplayer::DockPhase::Linked){
        link={};
        s.assist=0;s.stabilizing=0;s.thrust={};s.throttle=0;
    }
    if(link.request && link.request!=clearance.request)link={};
    if(link.Locked()){
        // Use the same snapshot as the guest's deck. Independently coasting
        // the empty follower would pull the ramp away when the host turns.
        const auto index=Multiplayer::ShipSlot(link.partner);
        const Multiplayer::ShipState* host=nullptr;
        if(link.partner==LocalShipId(index) && unattended[index].body>=0)host=&unattended[index];
        else for(const auto& other:ships)if(other.owner==link.partner){host=&other;break;}
        if(host && !link.generation && link.automaticPort)link.generation=session.ShipGeneration(host->owner);
        if(host && s.owner==link.follower && ShipDocking::Compatible(s,*host) &&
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
        if(!WormholeTransit::AdvanceUnpiloted(motion,s.axes,s.system,simulationTime,dt)){
            const auto water=SurveyWater(motion,s.variant);
            const bool wet=water.Wet(glm::length(motion.position));
            motion.Advance(dt,{},[&](glm::dvec3 up){
                return wet || (water.depth>.4 && !s.open && !s.rampEnabled)?
                    ShipWater(s.body,up).Floor():FlightSurface(s.body,frame*up);
            },nullptr,wet,s.powered!=0);
            glm::dmat3 axes(s.axes);
            if(motion.RotateDeck(dt,axes))s.axes=glm::mat3(axes);
        }
        VehiclePhysics::Condition life;
        life.Restore(s.health,s.wear);
        life.Fly(s.powered?dt:0.,fuel-motion.fuel);
        life.Impact(motion.impactSpeed);
        s.health=float(life.Health());s.wear=float(life.wear);
        s.velocity=motion.velocity;s.position=motion.position;s.grounded=motion.grounded;
        s.gearUp=motion.gearUp;
        s.manualGear=motion.manualGear;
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
            s.rampFoot=float(glm::clamp(HullFloor(s.body,glm::normalize(foot),s.variant)-glm::length(foot),-9.,9.));
        }
    }
    session.PublishShip(s);
}
