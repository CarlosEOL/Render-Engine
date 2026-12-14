// Each client keeps simulating its unoccupied hulls. Boarding changes the
// pilot, never the identity of the ship or its place in deployment order.
unsigned WindowManager::LocalShipId(unsigned slot) const {
    const auto self=session.Self();
    return Multiplayer::ShipId(self<Multiplayer::MaxPlayers?self:0,slot);
}

bool WindowManager::HasUnattended()const{
    for(const auto& s:unattended)if(s.body>=0)return true;
    return false;
}

std::vector<Multiplayer::ShipState> WindowManager::WorldShips() const {
    std::vector<Multiplayer::ShipState> ships;
    SampleWorldShips(ships);
    return ships;
}

void WindowManager::SampleWorldShips(std::vector<Multiplayer::ShipState>& ships)const{
    session.SampleShips(ships);
    // Local slot order and network owner IDs are both ascending. Merge once,
    // leaving new local deployments after the network prefix as before.
    const auto networkCount=ships.size();
    std::size_t cursor=0;
    for(unsigned slot=0;slot<unattended.size();++slot){
        const auto& s=unattended[slot];
        if(s.body<0)continue;
        const auto id=LocalShipId(slot);
        while(cursor<networkCount && ships[cursor].owner<id)++cursor;
        if(cursor==networkCount || ships[cursor].owner!=id){
            ships.push_back(s);
            ships.back().owner=id;
        }else if(ships[cursor].pilot==Multiplayer::MaxPlayers && ships[cursor].health>0){
            ships[cursor]=s;
            ships[cursor].owner=id;
        }
    }
}

void WindowManager::ForgetShip(unsigned slot){
    if(!fleetSlots.IsShip(slot))return;
    visitingDocks[slot]={};
    if(dock.Active() && LocalShipId(slot)==dock.partner)dock={};
    if(surfaceVehicles[cargoSlot].cabinProp && surfaceVehicles[cargoSlot].deck.owner==LocalShipId(slot))
        DismissVehicle(cargoSlot);
    if(companionMotion.pose.walking==LocalShipId(slot)+1)companionMotion={};
    std::erase_if(wormholeSightlines,[&](const auto& link){return link.owner==LocalShipId(slot);});
    freight.Remove(LocalShipId(slot));
    session.DismissShip(LocalShipId(slot));
    unattended[slot]={};
    fleetSlots.Remove(slot);
}

void WindowManager::StoreShip(){
    if(!pilot.Active() || riding!=Multiplayer::MaxShips)return;
    auto& saved=unattended[activeShipSlot];
    saved=ShipSnapshot();
    saved.pilot=Multiplayer::MaxPlayers;
    if(replica){
        if(const auto ship=session.ShipById(saved.owner))saved=*ship;
    }else session.PublishShip(saved);
}

void WindowManager::DismissOldest(){
    const auto slot=fleetSlots.Oldest();
    if(slot>=VehicleSlots::capacity){ShowStatusToast("No vehicles deployed");return;}
    if(MarketLocked(slot)){ShowStatusToast("Wait for the pending sale");return;}
    if(!fleetSlots.IsShip(slot))DismissVehicle(slot);
    else if(pilot.Active() && riding==Multiplayer::MaxShips && activeShipSlot==slot)
        LeaveHull(true);
    else ForgetShip(slot);
    sceneCacheValid=false;
    ShowStatusToast("Oldest vehicle removed   "+std::to_string(fleetSlots.Count())+" / 20 deployed");
    nextFlightStatus=glfwGetTime()+1.4;
}

#include "ShipDeployment.h"

// The picker can deploy another ship without deleting an occupied hull.
// A seated pilot transfers to the new seat with matching inertial velocity.
// Walking astronauts stay on their current deck.
void WindowManager::DeployShip(bool fighter,bool carrier,unsigned variant){
    if(dock.Active()){ShowStatusToast("Alt+D   Release the dock first");return;}
    if(pilot.passage.Active()){ShowStatusToast("Wait for wormhole exit before deploying ships");return;}
    if(!pilot.Active()){ToggleShip(fighter,carrier,variant);return;}
    const unsigned slot=fleetSlots.Next();
    if(slot>=VehicleSlots::capacity){ShowStatusToast("20 vehicles deployed   Z removes the oldest");return;}
    const auto ships=WorldShips();
    auto next=ShipSnapshot();
    next.owner=LocalShipId(slot);
    next.fighter=fighter;
    next.variant=variant;next.minerals={};
    next.carrier=carrier;next.cargoOpen=carrier && next.grounded;
    next.pilot=Multiplayer::MaxPlayers;
    next.health=1;next.wear=0;
    next.fuel=Multiplayer::ShipState{}.fuel;
    next.open=0;next.hatch=0;next.rampEnabled=0;next.ramp=0;next.gravity=1;
    next.assist=0;next.stabilizing=next.landingMode=0;
    next.thrust={};next.throttle=0;
    next.angularVelocity={};
    const bool mouth=next.body==WormholeTransit::MouthBody;
    const bool ring=variant==Multiplayer::EnduranceHull,fromRing=shipVariant==Multiplayer::EnduranceHull;
    const bool widePair=(ring || carrier) && (fromRing || carrierHull);
    const double spacing=widePair?72.:ring || fromRing?50.:carrier || carrierHull?49.:
                         variant==Multiplayer::RangerHull || shipVariant==Multiplayer::RangerHull?26.:22.;
    bool clear=false;
    for(unsigned i=0;i<VehicleSlots::capacity*2 && !clear;++i){
        const auto offset=heading[0]*((i%2?-1.:1.)*spacing*(1+i/2));
        next.position=pilot.position+offset;
        if(carrierHull && !carrier && !ring && next.grounded && i<8)
            next.position=pilot.position+heading*glm::dvec3(i%2?-9.:9.,0.,-87.-22.*(i/2));
        if(!mouth){
            const auto up=glm::normalize(next.position);
            const double floor=FlightSurface(next.body,shipFrame*up);
            if(next.grounded){
                if(std::abs(glm::length(next.position)-floor-ExplorerFlight::clearance)>1.8)continue;
                next.position=up*(floor+ExplorerFlight::clearance);
                const auto foot=next.position+heading[2]*double(ExplorerCabin::edge);
                next.rampFoot=float(FlightSurface(next.body,shipFrame*glm::normalize(foot))-glm::length(foot));
                if(std::abs(next.rampFoot)>9)continue;
            }else if(glm::length(next.position)<floor+ExplorerFlight::clearance+1)continue;
            if(ring && glm::length(next.position)-floor<60.){
                if(!ShipDeployment::ClearRim(next.position,heading,[&](glm::dvec3 radial){
                    return FlightSurface(next.body,shipFrame*radial);
                }))continue;
                const auto blocked=[&](const ParkedVehicle& v){
                    return !v.held && VehicleHere(v,next.body) &&
                           VehicleRange(v,next.position)<ShipDeployment::ringEnvelope;
                };
                if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),blocked) ||
                   std::any_of(remoteVehicles.begin(),remoteVehicles.end(),blocked))continue;
            }
        }
        clear=std::none_of(ships.begin(),ships.end(),[&](const auto& s){
            return ShipDeployment::Overlap(next,s);
        });
    }
    if(!clear){ShowStatusToast("No clear deployment space beside the ship");return;}
    fleetSlots.Add(slot,true);
    if(cabin.walking){
        next.powered=!next.grounded;
        unattended[slot]=next;
        session.PublishShip(next);
    }else{
        StoreShip();
        session.RequestPilot(Multiplayer::MaxShips);
        riding=Multiplayer::MaxShips;boardedGeneration=0;
        activeShipSlot=slot;pilotPending=replica=false;
        EndPilotLook();pilotLook={};
        cabin={};cabin.walking=false;
        next.powered=1;
        RestoreShip(next);
        fighterView.practice={};
        PublishShip();
        FlyShip(0);
    }
    sceneCacheValid=false;
    ShowStatusToast("Spacecraft deployed   "+std::to_string(fleetSlots.Count())+" / 20");
    nextFlightStatus=glfwGetTime()+1.4;
}
