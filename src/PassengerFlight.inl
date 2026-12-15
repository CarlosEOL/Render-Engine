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
    const int lastSeat=grand?(spa?GrandDeck::seatCount:GrandDeck::officeSeats):PassengerSeats::count;
    const auto pelvis=cabin.Pelvis();
    const auto limit=grand?GrandDeck::chairReach:PassengerSeats::Reach(upper);
    const auto owner=ShipOwner();
    unsigned occupied=0;
    bool checkedSeats=false;
    for(int i=spa?GrandDeck::officeSeats:0;i<lastSeat;++i){
        const auto delta=(grand?GrandDeck::Seat(i):PassengerSeats::Pelvis(i,upper))-pelvis;
        const glm::vec2 across(delta.x,delta.z);
        const float distance2=glm::dot(across,across);
        if(distance2>limit*limit || std::abs(delta.y)>1.1f)continue;
        if(upper && !grand && delta.z>0)continue; // No boarding through the sofa back.
        if(!checkedSeats && session.Active()){
            for(unsigned player=0;player<Multiplayer::MaxPlayers;++player){
                if(session.SeatedShip(player)!=owner)continue;
                const int seat=session.SeatOf(player)-(grand?PassengerSeats::count:0);
                if(seat>=0 && seat<lastSeat)occupied|=1u<<seat;
            }
            checkedSeats=true;
        }
        if(occupied&(1u<<i))continue;
        // Both sides are often in reach. Looking across the aisle selects
        // the opposite seat without having to walk through its armrest.
        const float score=std::sqrt(distance2)-.4f*glm::dot(across,glm::vec2(look.x,look.z));
        if(score<best){selected=i;best=score;}
    }
    return selected;
}

void WindowManager::MoveToChair(int seat){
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
    EndPilotLook();
    pilotLook={};
    cabin.Transfer(cabin.Eye(),glm::transpose(shipAxes)*cameraFront);
    const bool upper=carrierHull && cabin.upper;
    const auto place=cabin.GrandSalon()?(seat>=0?GrandDeck::Seat(seat):GrandDeck::Stand(cabin.passenger)):
        seat>=0?PassengerSeats::Origin(seat,upper):
        PassengerSeats::Stand(cabin.passenger,upper);
    cabin.passenger=seat;
    cabin.suit={};cabin.suit.style=astronaut.style;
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
        session.RequestSeat(Multiplayer::MaxShips,0);
        MoveToChair(-1);
        nextFlightStatus=0;
        return true;
    }
    const bool helm=cabin.CanSitAtHelm();
    if(helm && RescueBusy())return true;
    const int seat=helm?int(Multiplayer::HelmSeat):NearbyChair();
    if(seat<0)return false;
    if(!ShipAllowed(ShipOwner())){ShowStatusToast("Seat access required   Scan at the hatch");return true;}
    if(session.Self()>=Multiplayer::MaxPlayers){
        MoveToChair(seat);
    }else{
        session.RequestSeat(ShipOwner(),unsigned(seat+(cabin.GrandSalon()?PassengerSeats::count:0)));
        cabin.pendingSeat=seat;
        cabin.seatTimeout=glfwGetTime()+1.6;
        nextFlightStatus=cabin.seatTimeout;
        ShowStatusToast(helm?"Requesting helm seat   /   E  Cancel":"Requesting passenger seat   /   E  Cancel");
    }
    return true;
}

void WindowManager::UpdatePassenger(){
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
    if(!ShipAllowed(ShipOwner())){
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
    nextFlightStatus=glfwGetTime()+1.6;
    if(replica || cabin.walking){
        ShowStatusToast("Take flight control to operate the cargo ramp");
        return;
    }
    if(DockEngaged()){ShowStatusToast("Alt+D   Release the dock first");return;}
    if(!pilot.grounded && !cargoOpen && (!cabin.open || !cabin.rampEnabled)){
        ShowStatusToast("Open crew doors and enable the ramp to receive a docking ship");return;
    }
    const auto inverse=glm::transpose(heading);
    // Test the complete swing from the ground to the upright gate, including
    // wing tips and bumpers even when the centre is already on the deck.
    auto inSweep=[&](glm::dvec3 world,const glm::dmat3& axes,glm::dvec3 half){
        const auto point=inverse*(world-pilot.position);
        const auto local=inverse*axes;
        const auto extent=glm::abs(local[0])*half.x+glm::abs(local[1])*half.y+glm::abs(local[2])*half.z;
        if(std::abs(point.x)>CargoDeck::rampWidth*.5+extent.x ||
           point.z-extent.z>CargoDeck::rear || point.y+extent.y<CargoDeck::ground-.15)return false;
        const double aft=std::max(0.,CargoDeck::rear-point.z-extent.z);
        const double high=std::max(0.,point.y-extent.y-CargoDeck::floor);
        return std::hypot(aft,high)<=CargoDeck::rampLength+.15;
    };
    auto vehicleBlocks=[&](const ParkedVehicle& car){
        return VehicleHere(car,pilot.body) && inSweep(car.position+car.axes[1]*car.half.y,car.axes,car.half);
    };
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),vehicleBlocks) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),vehicleBlocks)){
        ShowStatusToast("Move the vehicle clear of the loading ramp");return;
    }
    const auto system=ShipSnapshot().system;
    for(const auto& visitor:WorldVisitors()){
        const auto& pose=visitor.pose;
        if(pose.system!=system || pose.body!=pilot.body)continue;
        const auto world=pose.position*Astronomy::metresPerAu;
        const glm::dmat3 axes(pose.axes);
        if(pose.mode==Multiplayer::Pose::Suit && inSweep(world,axes,{.42,1.,.42})){
            ShowStatusToast("Wait for the crew to clear the loading ramp");return;
        }
        if(pose.mode!=Multiplayer::Pose::Ship || visitor.id==ShipOwner())continue;
        const CargoFlight::Footprint hull(world,axes,pose.fighter!=0,pose.variant);
        const bool blocked=pose.carrier?
            inSweep(world-axes[2]*32.,axes,{32.,6.,39.}):
            inSweep(hull.center,axes,{hull.w,CargoFlight::gear,hull.h});
        if(blocked){
            ShowStatusToast("Move the spacecraft clear of the loading ramp");return;
        }
    }
    cargoOpen=!cargoOpen;
    cabin.ConsoleSwitch(1);
    PublishShip();
    ShowStatusToast(cargoOpen?"Opening blast door and lowering ramp":"Sealing the hangar blast door");
}
