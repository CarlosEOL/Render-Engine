// Start the ride here. WalkShip advances the car with the moving hull.
void WindowManager::TransferRing(){
    if(shipVariant!=Multiplayer::EnduranceHull || !cabin.RingLift() || RescueBusy())return;
    if(!cabin.ring.aboard && !ShipAllowed(ShipOwner()))return;
    if(!LiftAvailable(ExplorerCabin::ringCar) || !cabin.CallRingLift())return;
    EndShipFocus();
    packThrust=0;
    sceneCacheValid=false;nextFlightStatus=0;
}

void WindowManager::ToggleCentrifuge(){
    using namespace Multiplayer;
    if(!pilot.Active() || cabin.downed || RescueBusy())return;
    auto request=[&](unsigned id,bool enable){
        if(!ShipAllowed(id)){ShowStatusToast("Endurance access required");return;}
        if(session.Active())session.SetCentrifuge(id,enable);
        else if(id==ShipOwner())cabin.ring.drive.off=!enable;
        else if(id==LocalShipId(ShipSlot(id)))unattended[ShipSlot(id)].rotor.off=!enable;
        ShowStatusToast(enable?"Endurance   Spinning up":"Endurance   Spinning down");
        nextFlightStatus=glfwGetTime()+1.5;
    };
    if(shipVariant==EnduranceHull && cabin.ring.aboard){
        request(ShipOwner(),cabin.ring.drive.off!=0);return;
    }
    if(shipVariant==RangerHull && (!cabin.walking || cabin.Inside())){
        const auto ranger=ShipSnapshot();
        for(const auto& s:WorldShips())if(s.variant==EnduranceHull && ShipDocking::Joined(ranger,s)){
            request(s.owner,s.rotor.off!=0);return;
        }
    }
    ShowStatusToast("Centrifuge   Enter the ring or dock a Ranger with Endurance");
    nextFlightStatus=glfwGetTime()+2.;
}

void WindowManager::WalkRing(float dt,glm::vec2 input,bool run){
    auto& ring=cabin.ring;
    auto& suit=cabin.suit;
    const auto frame=ring.Frame();
    const auto look=glm::transpose(shipAxes*frame)*cameraFront;
    glm::vec2 flat(look.x,look.z);
    flat=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,1);
    const float gravity=ring.drive.Gravity(suit.Height());
    glm::vec2 step{};
    if(gravity<.04f){
        const auto input3=PackInput(input,run);
        auto speed=cabin.Velocity();
        const auto drive=SuitPack::Direction(input3,look,{0,1,0});
        speed+=drive*((run?5.f:2.5f)*dt);
        const float limit=run?3.6f:1.65f;
        speed*=limit/std::max(limit,glm::length(speed));
        step=glm::vec2(speed.x,speed.z)*dt;
        const float h=suit.Height()+speed.y*dt;
        if(h<.88f || h>2.f)speed.y=0;
        suit.SetAirborneMotion(glm::clamp(h,.88f,2.f),speed);
    }else{
        step=suit.Advance(dt,input,flat,run,gravity,0,[](glm::vec2){return 0.f;},
                          !cabin.thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
        if(suit.Height()>2.f)suit.ConstrainHeight(2.f);
    }
    const auto accepted=ring.Move(step);
    suit.ConstrainMotion(step,accepted);
    if(!suit.Airborne())PlayFootfall(suit.Footfall(),suit.RunningStep(),glm::length(accepted),dt);
    cabin.gait=std::fmod(cabin.gait+glm::length(accepted)*4.f,RingDrive::turn);
    const auto basis=shipAxes*ring.Frame();
    cameraUp=basis[1];cameraFront=glm::normalize(basis*look);
}
