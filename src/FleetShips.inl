// Each client keeps simulating its unoccupied hulls. Boarding changes the
// pilot, never the identity of the ship or its place in deployment order.
unsigned WindowManager::LocalShipId(unsigned slot) const {
    const auto self=session.Self();
    return Multiplayer::ShipId(self<Multiplayer::MaxPlayers?self:0,slot);
}

bool WindowManager::CanRenameShip()const{
    return pilot.Active() && riding==Multiplayer::MaxShips && fleetSlots.IsShip(activeShipSlot) &&
           !hullCondition.Broken() && !cabin.downed && (!cabin.walking || cabin.AtControls()) &&
           (!session.Active() || session.Self()<Multiplayer::MaxPlayers);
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
    // Either pilot can supply a newer pose than the last broadcast.
    if(pilot.Active() && !replica){
        const auto link=session.Docking(ShipOwner());
        if(link.phase==Multiplayer::DockPhase::Linked && link.Anchor()==ShipOwner())
            for(auto& other:ships)if(other.owner==link.Follower())ShipDocking::Follow(other,ShipSnapshot());
    }
}

void WindowManager::ForgetShip(unsigned slot){
    if(!fleetSlots.IsShip(slot))return;
    const auto id=LocalShipId(slot);
    hubBatteries[slot]={};
    offlineMusic[id]={};
    for(auto& battery:hubBatteries)if(battery.target==id)battery.target=Multiplayer::MaxShips;
    if(concourse.track==id){concourse.track=Multiplayer::MaxShips;concourse.armUntil=0;}
    mooringPending[id]=0;
    if(surfacePad.ship==id)ClearInteractionTarget();
    for(auto& child:unattended)if(child.body>=0 && child.stationParent==id)StationDock::Release(child);
    if(pilot.stationParent==id)pilot.stationParent=Multiplayer::MaxShips;
    // Offline slots have no generation counter and can be reused before
    // the next simulation tick. Keep the suit at its release position.
    if(fallingSuit.boots.owner==int(LocalShipId(slot)))fallingSuit.boots.Release();
    visitingDocks[slot]={};
    if(dock.Active() && LocalShipId(slot)==dock.partner)dock={};
    if(surfaceVehicles[cargoSlot].cabinProp && surfaceVehicles[cargoSlot].deck.owner==LocalShipId(slot))
        DismissVehicle(cargoSlot);
    if(std::erase_if(placedProps,[&](const auto& p){return p.cabinProp && p.deck.owner==LocalShipId(slot);}))
        placedDirty=true;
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

bool WindowManager::OtherCrewAboard(unsigned id)const{
    using namespace Multiplayer;
    if(!session.Active())return false;
    const auto self=session.Self();
    if(const auto ship=session.ShipById(id);ship && ship->pilot<MaxPlayers && ship->pilot!=self)return true;
    for(const auto& peer:session.Visitors())
        if(peer.pose.mode==Pose::Suit && peer.pose.walking==id+1)return true;
    for(unsigned i=0;i<MaxPlayers;++i)
        if(i!=self && (session.SeatedShip(i)==id || session.CompanionOf(i).walking==id+1))return true;
    return false;
}

void WindowManager::UndoSpawn(){
    using namespace Multiplayer;
    // Look at live local objects only. Selection swaps the active prop with
    // stored ones, so neither the hand nor the end of the vector is newest.
    const auto slot=fleetSlots.Newest();
    const auto& active=surfaceVehicles[cargoSlot];
    const auto fleetOrder=fleetSlots.SpawnOrder(slot);
    const auto handOrder=active.model<0?0:active.spawnOrder;
    auto latest=std::max(fleetOrder,handOrder);
    auto stored=placedProps.end();
    for(auto it=placedProps.begin();it!=placedProps.end();++it){
        if(it->model<0 || it->spawnOrder<=latest)continue;
        latest=it->spawnOrder;
        stored=it;
    }
    if(!latest){ShowStatusToast("Nothing to undo");return;}
    // A protected target blocks undo. Never fall through to an older object.
    if(MarketLocked() || (latest==fleetOrder && MarketLocked(slot))){
        ShowStatusToast("Wait for the pending sale");return;
    }
    if(stored!=placedProps.end()){
        gearBag.Return(stored->model,stored->modMask);
        placedProps.erase(stored);
        placedDirty=true;
    }else if(latest==handOrder)DismissVehicle(cargoSlot);
    else if(!fleetSlots.IsShip(slot)){
        const auto& vehicle=surfaceVehicles[slot];
        if((vehicle.driver<MaxPlayers && vehicle.driver!=session.Self()) ||
           (vehicle.passenger<MaxPlayers && vehicle.passenger!=session.Self())){
            ShowStatusToast("Another player is using this vehicle");return;
        }
        DismissVehicle(slot);
    }else{
        const auto id=LocalShipId(slot);
        const bool aboard=pilot.Active() && riding==MaxShips && activeShipSlot==slot;
        if(concourse.hub==id || concourse.InTransit() || OtherCrewAboard(id) ||
           (aboard && (replica || pilotPending || pilot.passage.Active()))){
            ShowStatusToast("Ship or station in use   Undo unavailable");return;
        }
        if(aboard)LeaveHull(true);
        else ForgetShip(slot);
    }
    sceneCacheValid=false;
    ShowStatusToast("Latest spawn removed");
    nextFlightStatus=glfwGetTime()+1.4;
}

#include "ShipDeployment.h"

unsigned WindowManager::DeployedShips(bool grounded)const{
    unsigned deployed=0;
    for(unsigned slot=0;slot<unattended.size();++slot){
        if(!fleetSlots.IsShip(slot))continue;
        const bool flyingThis=pilot.Active() && riding==Multiplayer::MaxShips && activeShipSlot==slot;
        if(!flyingThis && (unattended[slot].body<0 || Multiplayer::Station(unattended[slot].variant)))continue;
        if((flyingThis?pilot.grounded:bool(unattended[slot].grounded))==grounded)++deployed;
    }
    return deployed;
}

unsigned WindowManager::DeployedStations()const{
    return unsigned(std::count_if(unattended.begin(),unattended.end(),[](const auto& s){
        return s.body>=0 && Multiplayer::Station(s.variant);
    }));
}

// Check deployments only. A landing, launch or pilot handoff must never
// despawn a hull, even if the destination already has a full complement.
bool WindowManager::ShipQuotaAvailable(bool grounded,bool silent,bool station){
    if(station){
        if(DeployedStations()<Multiplayer::StationLimit)return true;
        if(!silent)ShowStatusToast(std::to_string(Multiplayer::StationLimit)+" station parts already in space");
        return false;
    }
    const unsigned limit=Multiplayer::ShipLimit(grounded);
    if(DeployedShips(grounded)<limit)return true;
    if(!silent)ShowStatusToast(std::to_string(limit)+(grounded?" ships already on the ground":" ships already in space"));
    return false;
}

// The picker can deploy another ship without deleting an occupied hull.
// Deploy alongside the current hull. Everyone stays at their station.
void WindowManager::DeployShip(bool fighter,bool carrier,unsigned variant){
    if(Multiplayer::Station(variant)){
        BeginPlacement(SpawnCatalog::VariantId(variant),true);
        return;
    }
    if(DockEngaged()){ShowStatusToast("Alt+D   Release the dock first");return;}
    if(pilot.passage.Active()){ShowStatusToast("Wait for wormhole exit before deploying ships");return;}
    const bool fromSuit=fallingSuit.Active();
    if(!pilot.Active() && !fromSuit){ToggleShip(fighter,carrier,variant);return;}
    if(!ShipQuotaAvailable(!fromSuit && pilot.grounded))return;
    const unsigned slot=fleetSlots.Next();
    if(slot>=VehicleSlots::capacity){ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;}
    const auto ships=WorldShips();
    auto next=fromSuit?Multiplayer::ShipState{}:ShipSnapshot();
    if(fromSuit){
        next.system=inStarSystem?activeSystemTarget:0;
        next.body=fallingSuit.body;
        next.velocity=fallingSuit.velocity;
        next.inertial=1;
        next.axes=glm::transpose(glm::mat3(ShipFrame(next.body,simulationTime)))*
                  ExplorerDrop::ViewAxes(cameraUp,cameraFront);
    }
    const auto frame=fromSuit?ShipFrame(next.body,simulationTime):shipFrame;
    const auto axes=fromSuit?glm::dmat3(next.axes):heading;
    next.owner=LocalShipId(slot);
    next.fighter=fighter;
    next.variant=variant;next.minerals={};
    next.carrier=carrier;next.cargoOpen=carrier && next.grounded;
    next.pilot=Multiplayer::MaxPlayers;
    next.health=1;next.wear=0;next.coating={};
    next.fuel=Multiplayer::ShipState{}.fuel;
    next.open=0;next.hatch=0;next.rampEnabled=0;next.ramp=0;next.rotor={};
    next.gravity=variant==Multiplayer::StationHub;
    next.assist=0;next.stabilizing=next.landingMode=0;
    next.gearUp=!next.grounded;
    next.thrust={};next.throttle=0;
    next.angularVelocity={};
    const bool mouth=next.body==WormholeTransit::MouthBody;
    const bool ring=variant==Multiplayer::EnduranceHull,fromRing=shipVariant==Multiplayer::EnduranceHull;
    const bool shaped=Multiplayer::CarrierVariant(variant) || Multiplayer::LightFleet(variant);
    const bool fromShaped=!fromSuit && (Multiplayer::CarrierVariant(shipVariant) || Multiplayer::LightFleet(shipVariant));
    const auto extent=FleetShapes::Hull(variant);
    const auto beam=[](unsigned v,bool carrier){
        return v==Multiplayer::EnduranceHull?ShipDeployment::ringEnvelope:
               carrier || Multiplayer::LightFleet(v)?FleetShapes::Hull(v).beam:13.;
    };
    const double spacing=shaped || fromShaped?
                         (fromSuit?extent.Length()+18.:beam(variant,carrier)+beam(shipVariant,carrierHull)+6.):
                         ring && fromRing?2.*ShipDeployment::ringEnvelope+2.:
                         ring || fromRing?ShipDeployment::ringEnvelope+(carrier || carrierHull?37.:15.):
                         carrier && carrierHull?72.:carrier || carrierHull?49.:
                         variant==Multiplayer::RangerHull || shipVariant==Multiplayer::RangerHull?26.:22.;
    bool clear=false;
    for(unsigned i=0;i<VehicleSlots::capacity*2 && !clear;++i){
        // Place the aft approach ahead of a drifting suit, matching its
        // velocity. The player remains in EVA until crossing the ramp.
        if(fromSuit)next.position=fallingSuit.position+axes[2]*((carrier?80.:ring?ShipDeployment::ringEnvelope+5.:15.)+i*spacing);
        else next.position=pilot.position+heading[0]*((i%2?-1.:1.)*spacing*(1+i/2));
        if(carrierHull && !carrier && !ring && next.grounded && i<8)
            next.position=pilot.position+heading*glm::dvec3(i%2?-9.:9.,0.,-87.-22.*(i/2));
        if(!mouth){
            const auto up=glm::normalize(next.position);
            const double floor=FlightSurface(next.body,frame*up);
            if(next.grounded){
                if(std::abs(glm::length(next.position)-floor-ExplorerFlight::clearance)>1.8)continue;
                next.position=up*(floor+ExplorerFlight::clearance);
                const auto foot=next.position+heading[2]*double(ExplorerCabin::edge);
                next.rampFoot=float(FlightSurface(next.body,shipFrame*glm::normalize(foot))-glm::length(foot));
                if(std::abs(next.rampFoot)>9)continue;
            }else if(glm::length(next.position)<floor+ExplorerFlight::clearance+1)continue;
            if(shaped && glm::length(next.position)-floor<extent.radius &&
               !ShipDeployment::ClearYacht(next.position,axes,[&](glm::dvec3 n){
                    return FlightSurface(next.body,frame*n);
               },variant))continue;
            if(ring && glm::length(next.position)-floor<ShipDeployment::ringEnvelope+25.){
                if(!ShipDeployment::ClearRim(next.position,axes,[&](glm::dvec3 radial){
                    return FlightSurface(next.body,frame*radial);
                }))continue;
                const auto blocked=[&](const ParkedVehicle& v){
                    return !v.held && VehicleHere(v,next.body) &&
                           VehicleRange(v,next.position)<ShipDeployment::ringEnvelope;
                };
                if(AnyPlaced(blocked) || std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),blocked) ||
                   std::any_of(remoteVehicles.begin(),remoteVehicles.end(),blocked))continue;
            }
        }
        clear=std::none_of(ships.begin(),ships.end(),[&](const auto& s){
            return ShipDeployment::Overlap(next,s);
        });
    }
    if(!clear){ShowStatusToast("No clear deployment space beside the ship");return;}
    fleetSlots.Add(slot,true);
    next.powered=!next.grounded;
    unattended[slot]=next;
    if(ring)AttachRanger(unattended[slot],visitingDocks[slot]);
    session.PublishShip(unattended[slot]);
    sceneCacheValid=false;
    ShowStatusToast("Spacecraft deployed   "+std::to_string(DeployedShips(next.grounded))+
        " / "+std::to_string(Multiplayer::ShipLimit(next.grounded))+(next.grounded?" on ground":" in space"));
    nextFlightStatus=glfwGetTime()+1.4;
}
