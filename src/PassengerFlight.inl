// Included by WindowManager.cpp. A seat is an attachment to the displayed
// hull, independent of who is flying it or how fast the ship is moving.
#include "SeatedSuit.h"

int WindowManager::NearbyChair()const{
    if(!pilot.Active() || !cabin.walking || cabin.helmSeated || cabin.passenger>=0 || pilotPending)return -1;
    const bool upper=carrierHull && cabin.upper;
    if(!upper && (!cabin.chairs || !cabin.Inside() || cabin.AtControls()))return -1;
    const auto look=glm::transpose(shipAxes)*cameraFront;
    // The rear seats are in reach of the hatch. When facing aft, keep E
    // and its prompt on the ramp. Looking across the aisle selects a seat.
    if(!upper && cabin.CanToggleDoor(pilot.grounded) && look.z<-std::abs(look.x))return -1;
    int selected=-1;
    float best=3.f;
    const bool grand=cabin.GrandSalon();
    const bool spa=grand && GrandDeck::InSpa(cabin.feet);
    if(spa && (cabin.feet.x<GrandDeck::tubEntry+GrandDeck::rimHalf || cabin.feet.y<GrandDeck::origin+GrandDeck::benchZ))return -1;
    if(cabin.intermediate>=5)return -1;
    const bool board=cabin.intermediate==3,battery=cabin.intermediate==2;
    const bool promenade=cabin.PoolDeck() &&
                           cabin.feet.y>=Wayfarer::Promenade::flare;
    const int firstSeat=board?PassengerSeats::firstBoard:battery?PassengerSeats::firstGunner:
        promenade?PassengerSeats::firstPromenade:spa?GrandDeck::officeSeats:0;
    const int lastSeat=board?PassengerSeats::firstGunner:battery?PassengerSeats::endGunner:promenade?PassengerSeats::endPromenade:
        grand?(spa?GrandDeck::seatCount:GrandDeck::officeSeats):
        shipVariant==Multiplayer::VigilHull?Multiplayer::TurretSeat+1:PassengerSeats::JumpSeatCount(shipVariant);
    const auto pelvis=cabin.Pelvis();
    const auto limit=grand?GrandDeck::chairReach:PassengerSeats::Reach(upper);
    const auto owner=ShipOwner();
    std::uint64_t occupied=0;
    bool checkedSeats=false;
    for(int i=firstSeat;i<lastSeat;++i){
        const auto delta=(grand?GrandDeck::Seat(i):PassengerSeats::Pelvis(i,upper,cabin.Escort()))-pelvis;
        const glm::vec2 across(delta.x,delta.z);
        const float distance2=glm::dot(across,across);
        if(distance2>limit*limit || std::abs(delta.y)>1.1f)continue;
        if(upper && !grand && !board && !battery && delta.z>0)continue;
        if(board && glm::dot(delta,PassengerSeats::Facing(i,true))<-.1f)continue;
        if(!checkedSeats && session.Active()){
            for(unsigned player=0;player<Multiplayer::MaxPlayers;++player){
                if(session.SeatedShip(player)!=owner)continue;
                const int seat=session.SeatOf(player)-(grand?PassengerSeats::count:0);
                if(seat>=firstSeat && seat<lastSeat)occupied|=1ull<<seat;
            }
            checkedSeats=true;
        }
        if(occupied&(1ull<<i))continue;
        // Both sides are often in reach. Looking across the aisle selects
        // the opposite seat without having to walk through its armrest.
        const float score=std::sqrt(distance2)-.4f*glm::dot(across,glm::vec2(look.x,look.z));
        if(score<best){selected=i;best=score;}
    }
    return selected;
}

void WindowManager::MoveToChair(int seat,bool voluntary){
    cabin.pendingSeat=-1;
    cabin.seatTimeout=0;
    if(seat==Multiplayer::HelmSeat){
        if(!cabin.SitAtHelm(glm::transpose(shipAxes)*cameraFront)){
            session.RequestSeat(Multiplayer::MaxShips,0);
            return;
        }
        EndPilotLook();
        pilotLook={};
        flightSticks={};
        evaTurn={};
        packThrust=0;
        cockpitView=true;
        cameraUp=shipAxes[1];cameraFront=shipAxes*ExplorerInteraction::CockpitLook();
        SyncCameraAngles();nextFlightStatus=0;
        return;
    }
    if(seat==cabin.passenger)return;
    const auto look=glm::transpose(shipAxes)*cameraFront;
    const bool upper=carrierHull && cabin.upper;
    auto place=cabin.GrandSalon()?(seat>=0?GrandDeck::Seat(seat):GrandDeck::Stand(cabin.passenger)):
        seat>=0?PassengerSeats::Origin(seat,upper,cabin.Escort()):
        PassengerSeats::Stand(cabin.passenger,upper,cabin.Escort());
    if(seat<0 && cabin.GrandSalon() && cabin.passenger>=0 && cabin.passenger<GrandDeck::officeSeats){
        const auto visitors=session.Visitors();
        const auto ship=ShipOwner();
        auto clear=[&](glm::vec2 from,glm::vec2 goal){
            if(cabin.SkyPost(goal))return false;
            const auto d=goal-from;
            for(const auto& guest:visitors){
                const auto& p=guest.pose;
                if(guest.id==session.Self() || p.mode!=Multiplayer::Pose::Suit || p.walking!=ship+1 ||
                   std::abs(p.crew.y-GrandDeck::floor-.88f)>1.25f)continue;
                const glm::vec2 offset(p.crew.x-from.x,p.crew.z-from.y);
                const float t=glm::clamp(glm::dot(offset,d)/glm::dot(d,d),0.f,1.f);
                if(glm::length(offset-t*d)<.75f)return false;
            }
            return true;
        };
        const auto direction=look.x*look.x+look.z*look.z<.000001f?
            glm::vec3(std::sin(cabin.swivel),0,std::cos(cabin.swivel)):look;
        // When the host has already released the claim, the fixed stand
        // point remains a last resort even if the room is crowded.
        if(!GrandDeck::ChairExit(cabin.passenger,direction,place,clear) && voluntary){
            ShowStatusToast("Chair exit blocked   Wait for the aisle to clear");
            nextFlightStatus=glfwGetTime()+1.4;
            return;
        }
    }
    EndPilotLook();
    pilotLook={};
    cabin.Transfer(cabin.Eye(),look,false,false,astronaut.PilotRig());
    cabin.passenger=seat;
    remoteSight=GunnerSeat();
    if(remoteSight){
        turretAngles={0,0};
        fighterView.track={};
        fighterView.queued=false;
    }
    cabin.suit={};cabin.suit.style=astronaut.style;
    cabin.suit.adultScale=unsigned(astronaut.style)<2?Appearance::HeightScale(astronaut.look):1.f;
    cabin.feet={place.x,place.z};
    cameraUp=shipAxes[1];
    if(seat>=0){
        if(cabin.GrandSalon())cabin.swivel=GrandDeck::Facing(seat);
        cameraFront=shipAxes*cabin.InitialCrewLook();
    }else WalkShip(0,{},false);
    SyncCameraAngles();
    nextFlightStatus=0;
}

bool WindowManager::UseChair(){
    if(!cabin.walking)return false;
    if(cabin.seatTime>0 || cabin.liftTime>0 || cabin.amenities.Busy())return true;
    if(cabin.helmSeated){InteractShip();return true;}
    if(cabin.passenger>=0 || cabin.pendingSeat>=0){
        MoveToChair(-1,true);
        if(cabin.passenger<0){
            session.RequestSeat(Multiplayer::MaxShips,0);
            nextFlightStatus=0;
        }
        return true;
    }
    const bool helm=cabin.CanSitAtHelm();
    if(helm && PassengerWarping()){ShowStatusToast("Helm occupied during FTL");return true;}
    if(helm && RescueBusy())return true;
    const int seat=helm?int(Multiplayer::HelmSeat):NearbyChair();
    if(seat<0)return false;
    if(seat>=PassengerSeats::firstBoard && seat<PassengerSeats::firstGunner){
        if(!session.CrewAccess(ShipOwner())){ShowStatusToast("Boardroom   Join the owner's fleet");return true;}
    }else if(!ShipAllowed(ShipOwner())){ShowStatusToast("Seat access required   Scan at the hatch");return true;}
    // During an automated jump the owner retains authority over the ship.
    // The server only accepts passenger seat requests after helm release.
    if(session.Self()>=Multiplayer::MaxPlayers || flight.Piloted() || flightView.awaitingArrival==ShipOwner()){
        MoveToChair(seat);
    }else{
        session.RequestSeat(ShipOwner(),unsigned(seat+(cabin.GrandSalon() && !helm?PassengerSeats::count:0)));
        cabin.pendingSeat=seat;
        cabin.seatTimeout=glfwGetTime()+1.6;
        nextFlightStatus=cabin.seatTimeout;
        ShowStatusToast(helm?"Requesting helm seat   /   E  Cancel":"Requesting passenger seat   /   E  Cancel");
    }
    return true;
}

void WindowManager::UpdatePassenger(){
    if(leaveSeatStart>=0){
        if(!isFocused || EditingText() || shipFocus || engineMenu.Open() || (cabin.walking && !cabin.helmSeated))leaveSeatStart=-1;
        else if(glfwGetTime()-leaveSeatStart>=.55)UseShipControl(ShipAction::Leave);
    }
    if(flight.Piloted() || flightView.awaitingArrival==ShipOwner())return;
    if(cabin.seatTimeout>0 && (cabin.helmSeated || cabin.passenger>=0) && cabin.pendingSeat<0){
        if(session.SeatedShip(session.Self())!=ShipOwner() && glfwGetTime()<cabin.seatTimeout)return;
        cabin.seatTimeout=0;
    }
    if(cabin.helmSeated || cabin.pendingSeat==Multiplayer::HelmSeat){
        // Seat and pilot snapshots can arrive a frame apart during handoff.
        if(pilotPending)return;
        const auto self=session.Self();
        const bool granted=self<Multiplayer::MaxPlayers && session.SeatedShip(self)==ShipOwner() &&
            session.SeatOf(self)==Multiplayer::HelmSeat;
        if(cabin.helmSeated){
            if(self<Multiplayer::MaxPlayers && (!granted || !ShipAllowed(ShipOwner())))InteractShip();
        }else if(!cabin.AtControls() || !ShipAllowed(ShipOwner()) || self>=Multiplayer::MaxPlayers ||
                 glfwGetTime()>=cabin.seatTimeout){
            session.RequestSeat(Multiplayer::MaxShips,0);
            cabin.pendingSeat=-1;
            ShowStatusToast("Helm seat unavailable");nextFlightStatus=glfwGetTime()+1.4;
        }else if(granted)MoveToChair(Multiplayer::HelmSeat);
        return;
    }
    if(cabin.pendingSeat<0 && cabin.passenger<0)return;
    const int chair=cabin.pendingSeat>=0?cabin.pendingSeat:cabin.passenger;
    const bool conference=chair>=PassengerSeats::firstBoard && chair<PassengerSeats::firstGunner;
    if(conference?!session.CrewAccess(ShipOwner()):!ShipAllowed(ShipOwner())){
        // Dock clearance can expire before the host's seat update arrives.
        session.RequestSeat(Multiplayer::MaxShips,0);
        MoveToChair(-1);
        return;
    }
    if(!cabin.walking || (!cabin.chairs && !(carrierHull && cabin.upper))){
        session.RequestSeat(Multiplayer::MaxShips,0);
        cabin.pendingSeat=cabin.passenger=-1;
        return;
    }
    const auto self=session.Self();
    const int granted=session.SeatedShip(self)==ShipOwner()?session.SeatOf(self)-(cabin.GrandSalon()?PassengerSeats::count:0):-1;
    if(cabin.pendingSeat>=0){
        if(glfwGetTime()>=cabin.seatTimeout || self>=Multiplayer::MaxPlayers){
            // Supersede a delayed request, so a late grant cannot reserve a
            // chair that the player believes is still available.
            session.RequestSeat(Multiplayer::MaxShips,0);
            cabin.pendingSeat=-1;
            ShowStatusToast("Passenger seat unavailable");
            nextFlightStatus=glfwGetTime()+1.4;
        }else if(granted==cabin.pendingSeat)MoveToChair(granted);
    }else if(self<Multiplayer::MaxPlayers && granted!=cabin.passenger)MoveToChair(-1);
}

void WindowManager::ToggleCargoRamp(){
    if(!pilot.Active() || !carrierHull)return;
    if(flight.Piloted() || PassengerWarping()){ShowStatusToast("Ship sealed during FTL");return;}
    nextFlightStatus=glfwGetTime()+1.6;
    const bool helm=!cabin.walking && !replica;
    if(!helm && (!cabin.walking || cabin.upper || cabin.downed || !CargoDeck::NearGate(cabin.Pelvis()))){
        ShowStatusToast("Approach the stern ramp or take flight control");
        return;
    }
    if(helm && !pilot.grounded && !cargoOpen && (!cabin.open || !cabin.rampEnabled)){
        ShowStatusToast("Open crew doors and enable the ramp to receive a docking ship");return;
    }
    OperateCargoGate(ShipSnapshot(),cabin.Pelvis(),helm);
}

void WindowManager::OperateCargoGate(const Multiplayer::ShipState& ship,glm::dvec3 pelvis,bool helm){
    const auto id=ship.owner;
    if(!ship.carrier || !ship.health || id>=Multiplayer::MaxShips || !ShipAllowed(id))return;
    const auto slot=Multiplayer::ShipSlot(id);
    const bool aboard=pilot.Active() && id==ShipOwner();
    const bool mine=id==LocalShipId(slot);
    if(mine && MarketLocked(slot)){ShowStatusToast("Wait for the pending sale");return;}
    if((aboard && DockEngaged()) || ship.Moored() || session.Docking(id).phase>=Multiplayer::DockPhase::Approved ||
       (mine && visitingDocks[slot].Active())){
        ShowStatusToast("Release the dock first");return;
    }
    if(!helm){
        if(!CargoDeck::NearGate(pelvis))return;
        if(CargoDeck::SuitInSweep(pelvis)){
            ShowStatusToast("Stand beside a hinge or beyond the end of the ramp");return;
        }
    }
    const auto inverse=glm::transpose(glm::dmat3(ship.axes));
    auto vehicleBlocks=[&](const ParkedVehicle& car){
        if(!VehicleHere(car,ship.body) || car.held)return false;
        const auto local=inverse*car.axes;
        const auto extent=glm::abs(local[0])*car.half.x+glm::abs(local[1])*car.half.y+glm::abs(local[2])*car.half.z;
        return CargoDeck::InGateSweep(inverse*(car.position-ship.position)+local[1]*car.half.y,extent);
    };
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),vehicleBlocks) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),vehicleBlocks) || AnyPlaced(vehicleBlocks)){
        ShowStatusToast("Move the vehicle clear of the loading ramp");return;
    }
    for(const auto& visitor:session.Visitors()){
        const auto& pose=visitor.pose;
        if(pose.mode!=Multiplayer::Pose::Suit || pose.system!=ship.system || pose.body!=ship.body)continue;
        const auto local=pose.walking==id+1?glm::dvec3(pose.crew):
            inverse*(pose.position*Astronomy::metresPerAu-ship.position);
        if(CargoDeck::SuitInSweep(local)){
            ShowStatusToast("Wait for the crew to clear the loading ramp");return;
        }
    }
    for(const auto& other:WorldShips())if(CargoFlight::BlocksGate(ship,other)){
        ShowStatusToast("Move the spacecraft clear of the loading ramp");return;
    }
    const bool open=!ship.cargoOpen;
    if(session.Active())session.SetCargoGate(id,open);
    if(aboard){
        cargoOpen=open;
        cabin.loading=open && cargoRamp>=1.f;
        if(helm)cabin.ConsoleSwitch(1);
        else cabin.gesture.Wrist();
        PublishShip();
    }else{
        if(!session.Active() && mine)unattended[slot].TargetGate(open);
        astronaut.panelGesture.Wrist();
    }
    sceneCacheValid=false;
    ShowStatusToast(open?"Lowering stern ramp   /   Keep clear for 5.5 s":"Raising stern ramp and sealing hangar");
}
