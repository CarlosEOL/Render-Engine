// Start the ride here. WalkShip advances the car with the moving hull.
void WindowManager::TransferRing(){
    if(shipVariant!=Multiplayer::EnduranceHull || !cabin.RingLift() || RescueBusy())return;
    if(!cabin.ring.aboard && !ShipAllowed(ShipOwner())){
        ShowStatusToast("Access required   Scan a keycard at the hatch");return;
    }
    if(!LiftAvailable(ExplorerCabin::ringCar) || !cabin.CallRingLift())return;
    EndShipFocus();
    packThrust=0;
    sceneCacheValid=false;nextFlightStatus=0;
}

static const char* EnduranceGravityStatus(bool enabled){
    return enabled?"Endurance   Gravity on   Ring spinning up":"Endurance   Gravity off   Ring slowing down";
}

void WindowManager::ToggleCentrifuge(){
    using namespace Multiplayer;
    if(!pilot.Active() || cabin.downed || RescueBusy())return;
    auto request=[&](unsigned id,bool enable){
        if(!ShipAllowed(id)){ShowStatusToast("Endurance access required");return;}
        if(id==ShipOwner())cabin.SetGravity(enable);
        else if(!session.Active() && id==LocalShipId(ShipSlot(id)))unattended[ShipSlot(id)].SetGravity(enable);
        if(session.Active())session.SetCentrifuge(id,enable);
        ShowStatusToast(EnduranceGravityStatus(enable));
        nextFlightStatus=glfwGetTime()+1.5;
    };
    if(shipVariant==EnduranceHull && cabin.ring.aboard){
        request(ShipOwner(),!cabin.gravity);return;
    }
    if(shipVariant==RangerHull && (!cabin.walking || cabin.Inside())){
        if(!ShipAllowed(ShipOwner())){ShowStatusToast("Ranger access required");return;}
        const auto ranger=ShipSnapshot();
        for(const auto& s:WorldShips())if(s.variant==EnduranceHull && ShipDocking::Joined(ranger,s)){
            request(s.owner,!s.gravity);return;
        }
    }
    ShowStatusToast("Centrifuge   Enter the ring or dock a Ranger with Endurance");
    nextFlightStatus=glfwGetTime()+2.;
}

void WindowManager::WalkRing(float dt,glm::vec2 input,bool run){
    auto& ring=cabin.ring;
    auto& suit=cabin.suit;
    dt=glm::clamp(dt,0.f,.1f);
    suit.style=astronaut.style;
    if(cabin.amenities.Busy())cabin.amenities.Advance(dt,ShipAllowed(ShipOwner()) && !cabin.downed,input);
    const float startHeight=suit.Height();
    const auto frame=ring.Frame();
    const bool flying=CabinEva();
    if(flying)RotateEva(dt);
    else evaTurn={};
    const auto inverse=glm::transpose(shipAxes*frame);
    const auto look=inverse*cameraFront,up=inverse*cameraUp;
    glm::vec2 flat(look.x,look.z);
    flat=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,1);
    const auto acceleration=DeckAcceleration();
    float gravity=std::max(0.f,-acceleration.y);
    if(gravity<.04f && MagneticBoots::OnDeck(suit,0,suitFlight,CabinBootsAllowed()))
        gravity=MagneticBoots::traction;
    glm::vec2 step{};
    if(gravity<.04f){
        const auto input3=PackInput(input,run);
        const auto initial=cabin.Velocity();
        const auto drive=SuitPack::Direction(input3,look,up);
        auto speed=initial+drive*((run?5.f:2.5f)*dt);
        // The pack's speed cap must not brake motion carried into free fall.
        const float limit=std::max(glm::length(initial),run?3.6f:1.65f);
        speed*=limit/std::max(limit,glm::length(speed));
        speed+=acceleration*dt;
        const auto travel=.5f*(initial+speed)*dt;
        step=glm::vec2(travel.x,travel.z);
        const float h=suit.Height()+travel.y;
        if(h<.88f || h>2.f)speed.y=0;
        suit.SetAirborneMotion(glm::clamp(h,.88f,2.f),speed);
    }else{
        step=suit.Advance(dt,input,flat,run,gravity,0,[](glm::vec2){return 0.f;},
                          !cabin.thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
        if(suit.Height()>2.f)suit.ConstrainHeight(2.f);
    }
    // Sweep placed items in the suit's tangent frame, not the stationary
    // ship axes. Keep the same collision hull during spin-up and freeflight.
    const auto tangent=glm::transpose(glm::dmat3(RingDeck::Basis(ring.arc/RingDrive::radius)));
    const glm::dvec3 start(ring.lane+RingDrive::axisHeight,startHeight-RingDrive::radius,0);
    const glm::dvec3 delta(step.x,suit.Height()-startHeight,step.y);
    SurfaceCollision contacts(start,delta,SurfaceCollision::Shape::Flying,{},0,{0,1,0});
    const auto owner=ShipOwner();
    const auto collect=[&](const ParkedVehicle& object){
        if(!object.cabinProp || object.deck.owner!=owner || object.deck.generation!=session.ShipGeneration(owner) ||
           !Fleet::Known(object.model) || object.condition.Destroyed() || !CabinProps::OnRotor(object.deck.position))return;
        FleetCollision::Object(object.model).Collect(contacts,tangent*object.deck.axes,tangent*object.deck.position);
    };
    collect(surfaceVehicles[cargoSlot]);
    for(const auto& object:remoteVehicles)collect(object);
    VisitPlaced(collect);
    const auto free=contacts.Sweep(delta);
    if(std::abs(free.y-delta.y)>.00001)suit.ConstrainHeight(startHeight+float(free.y));
    const auto accepted=ring.Move({free.x,free.z});
    suit.ConstrainMotion(step,accepted);
    if(!suit.Airborne())PlayFootfall(suit.Footfall(),suit.RunningStep(),glm::length(accepted),dt);
    cabin.gait=std::fmod(cabin.gait+glm::length(accepted)*4.f,RingDrive::turn);
    const auto basis=shipAxes*ring.Frame();
    cameraUp=deckAlignTime>0 || CabinFloating()?glm::normalize(basis*up):basis[1];
    cameraFront=glm::normalize(basis*look);
}
