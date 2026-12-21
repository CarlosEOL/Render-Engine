// Included by WindowManager.cpp. All simulation coordinates are rotating
// planet-frame metres, including remote vehicle and cargo snapshots.
#include "CargoVehicles.h"
#include "CabinProps.h"
#include "SuitImpact.h"
#include "VehicleRider.h"
#include "SeatedSuit.h"
namespace {
void SpawnObject(VehiclePhysics::State& object,int index,glm::dvec3 feet,glm::dmat3 axes){
    object.Spawn(index,feet,axes,glm::dvec3(Fleet::Get(index).halfSize),
                 Fleet::Shared(index)?Fleet::SharedMassKg(index):0.,Fleet::Fixed(index));
}
enum VehicleKey : unsigned { DriveRight=1,DriveLeft=2,DriveAhead=4,DriveBack=8,DriveBrake=16,PushCargo=32,
                             ChildSeat=DriveBrake|PushCargo };
constexpr unsigned vacant=Multiplayer::MaxPlayers;

glm::dvec3 VehicleOffset(const VehiclePhysics::State& object,glm::dvec3 position){
    const auto local=glm::transpose(object.axes)*(position-object.position)-glm::dvec3(0,object.half.y,0);
    return object.axes*(glm::clamp(local,-object.half,object.half)-local);
}
double VehicleRange(const VehiclePhysics::State& object,glm::dvec3 position){
    return glm::length(VehicleOffset(object,position));
}
void PushObject(VehiclePhysics::State& object,glm::dvec3 from){
    const auto up=glm::normalize(object.position);
    auto direction=object.position-from;
    direction-=up*glm::dot(direction,up);
    if(glm::length(direction)<.01)return;
    // Limit the launch speed of very light imported cargo.
    object.Kick(std::min(320.,object.mass*4.)*(glm::normalize(direction)+up*.25));
}
}

bool WindowManager::VehicleHere(const ParkedVehicle& object,int body) const {
    if(object.cabinProp || object.drifting)return false; // Only landed objects enter terrain physics.
    if(!Fleet::Known(object.model) || object.body!=body || object.condition.Destroyed() || body<0 ||
       body==WormholeTransit::MouthBody || OrbitalBody(body))return false;
    if(!inStarSystem)return showBlackHole && object.system==0 && body<3;
    return object.system==activeSystemTarget && body<int(starSystem.Planets().size()) &&
           object.seed==starSystem.Planets()[body].seed;
}

// Run after ship movement. WorldShips also includes other players' hulls,
// but in solo play the actively piloted ship has no network replica.
void WindowManager::UpdateCargoTransforms(float dt){
    if(std::none_of(surfaceVehicles.begin(),surfaceVehicles.end(),[](const auto& v){return v.deck.Active();}) &&
       std::none_of(remoteVehicles.begin(),remoteVehicles.end(),[](const auto& v){return v.cabinProp;}) &&
       !AnyPlaced([](const auto& v){return v.cabinProp;}))return;
    const auto ships=WorldShips();
    const auto active=pilot.Active()?ShipSnapshot():Multiplayer::ShipState{};
    auto carrierFor=[&](unsigned id)->const Multiplayer::ShipState*{
        if(active.owner==id)return &active;
        for(const auto& ship:ships)if(ship.owner==id)return &ship;
        return nullptr;
    };
    // Only the player who placed the prop integrates its hull-local motion.
    // Everyone else combines that snapshot with their live ship transform.
    auto syncProp=[&](ParkedVehicle& item,bool local){
        if(!item.cabinProp)return;
        const auto id=item.deck.owner;
        const auto* ship=carrierFor(id);
        if(!ship || ship->health<=0 || session.ShipGeneration(id)!=item.deck.generation ||
           !Fleet::Known(item.model) || item.condition.Destroyed()){
            if(&item==&surfaceVehicles[cargoSlot])DismissVehicle(cargoSlot);
            else item={};
            return;
        }
        const auto before=item.deck.position;
        CabinProps::Advance(item,*ship,local?dt:0.,local?ParkedGravity(*ship):0.);
        if(local && &item!=&surfaceVehicles[cargoSlot] && before!=item.deck.position)placedDirty=true;
        item.body=ship->body;
        item.system=ship->system;
    };
    syncProp(surfaceVehicles[cargoSlot],true);
    for(auto& item:placedProps)syncProp(item,true);
    if(std::erase_if(placedProps,[](const auto& v){return v.model<0;}))placedDirty=true;
    for(auto& page:peerProps)for(auto& item:page.objects)syncProp(item,false);
    for(unsigned i=cargoSlot;i<remoteVehicles.size();i+=surfaceStride)syncProp(remoteVehicles[i],false);
    for(auto& car:surfaceVehicles){
        if(car.cabinProp || !car.deck.Active())continue;
        const auto id=car.deck.owner;
        const auto* carrier=carrierFor(id);
        if(!carrier || !carrier->carrier || carrier->health<=0 ||
           session.ShipGeneration(id)!=car.deck.generation){
            car.ReleaseDeck();
            continue;
        }
        CargoVehicles::Advance(car,*carrier,dt,ParkedGravity(*carrier));
        car.body=carrier->body;
        car.system=carrier->system;
        if(inStarSystem && car.system==activeSystemTarget && car.body>=0 && car.body<int(starSystem.Planets().size()))
            car.seed=starSystem.Planets()[car.body].seed;
    }
    PublishSurfaceFleet();
}

bool WindowManager::VehiclePresent(int body) const {
    for(const auto& object:surfaceVehicles)if(VehicleHere(object,body))return true;
    for(const auto& object:remoteVehicles)if(VehicleHere(object,body))return true;
    return AnyPlaced([&](const auto& v){return VehicleHere(v,body);});
}

void WindowManager::CollectVehicles(SurfaceCollision& contacts,int body,const ParkedVehicle* ignore) const{
    auto collect=[&](const ParkedVehicle& object){
        if(&object==ignore || object.held || !VehicleHere(object,body))return;
        FleetCollision::Object(object.model).Collect(contacts,object.axes,object.position);
    };
    for(const auto& object:surfaceVehicles)collect(object);
    for(const auto& object:remoteVehicles)collect(object);
    VisitPlaced(collect);
    if(!HasUnattended() && !session.Active())return;
    const auto ships=WorldShips();
    for(const auto& ship:ships){
        if(pilot.Active() && ship.owner==ShipOwner())continue;
        if(FleetCollision::Present(ship,inStarSystem?activeSystemTarget:0,body))
            FleetCollision::Collect(contacts,ship,FleetCollision::Enclosed(ship,ships),GearPosition(ship.owner));
    }
}

// Static sweeps alone miss a moving vehicle striking a stationary suit.
// Work entirely in hull metres for deck cargo, planet metres everywhere else.
double WindowManager::VehicleImpact(int body,glm::dvec3 start,glm::dvec3 travel,double dt,bool deck)const{
    if(!(dt>0))return 0;
    using V=glm::dvec3;
    const V velocity=travel/dt;
    const V up=deck?V(0,1,0):glm::normalize(start);
    const auto aboard=deck?ShipOwner():Multiplayer::MaxShips;
    const auto generation=deck?session.ShipGeneration(aboard):0;
    double impact=0;
    // Reject distant passes and slow relative motion before collecting any
    // triangles. The sphere encloses the rotating model and the entire suit.
    auto candidate=[&](V centre,V speed,V spin,double radius){
        if(speed==V(0) && spin==V(0))return false;
        const V path=travel-speed*dt;
        const V end=start+travel-centre;
        const double t=glm::clamp(glm::dot(end,path)/std::max(1e-16,glm::dot(path,path)),0.,1.);
        const V closest=end-t*path;
        return glm::dot(closest,closest)<=radius*radius &&
               SuitImpact::Hard(glm::length(velocity-speed)+glm::length(spin)*radius);
    };
    const auto turn=[&](V spin){
        const double rate=glm::length(spin);
        return rate>1e-9?glm::mat3_cast(glm::angleAxis(rate*dt,spin/rate)):glm::dmat3(1);
    };
    auto check=[&](const ParkedVehicle& object){
        if(object.held || object.fixed || object.model<0)return;
        const auto& cargo=object.deck;
        if(deck){
            if(!cargo.Active() || cargo.owner!=aboard || cargo.generation!=generation ||
               !Fleet::Known(object.model) || object.condition.Destroyed())return;
        }else if(!VehicleHere(object,body))return;
        const auto& axes=deck?cargo.axes:object.axes;
        const V offset=object.half.y*axes[1];
        const V centre=(deck?cargo.position:object.position)+offset;
        const V speed=deck?cargo.motion.velocity:object.velocity;
        const V spin=deck?cargo.motion.spin:object.angularVelocity;
        if(!candidate(centre,speed,spin,glm::length(object.half)+1.1))return;
        // Rebase both endpoints to the current mesh. Motion is specified at
        // its centre of mass, whereas the stored mesh origin is at the base.
        const V from=turn(spin)*(start-centre+speed*dt);
        const V end=start+travel-centre;
        V relative=velocity-speed-glm::cross(spin,end);
        SurfaceCollision contacts(from,end-from,SurfaceCollision::Shape::Flying,{},0,up);
        FleetCollision::Object(object.model).Collect(contacts,axes,-offset);
        contacts.Sweep(end-from,&relative,&impact);
    };
    for(const auto& object:surfaceVehicles)check(object);
    for(const auto& object:remoteVehicles)check(object);
    VisitPlaced(check);
    if(deck || (!HasUnattended() && !session.Active()))return impact;
    for(const auto& ship:WorldShips()){
        if(pilot.Active() && ship.owner==ShipOwner())continue;
        if(!FleetCollision::Present(ship,inStarSystem?activeSystemTarget:0,body) ||
           !candidate(ship.position,ship.velocity,ship.angularVelocity,
                      Multiplayer::CarrierVariant(ship.variant) || Multiplayer::LightFleet(ship.variant)?
                          FleetShapes::Hull(ship.variant).radius+1.1:
                      ship.carrier?91.1:ship.variant==Multiplayer::EnduranceHull?RingDrive::envelope+1.1:25.1))continue;
        auto previous=ship;
        previous.position-=ship.velocity*dt;
        previous.axes=glm::mat3(glm::transpose(turn(ship.angularVelocity))*glm::dmat3(ship.axes));
        V position=start+travel,speed=velocity;
            FleetCollision::Sweep(ship,start,position,speed,up,dt,&previous,&impact,false,GearPosition(ship.owner));
    }
    return impact;
}

Multiplayer::VehiclePose WindowManager::ParkedVehicle::Snapshot()const{
    Multiplayer::VehiclePose pose;
    pose.model=model;pose.system=system;pose.body=body;pose.seed=seed;
    pose.position=position;pose.axes=glm::mat3(axes);pose.velocity=glm::vec3(velocity);
    pose.health=float(condition.Health());pose.wear=float(condition.wear);
    pose.driver=drifting?Multiplayer::PropPose::freeFlight:driver;
    pose.childSeat=std::uint8_t(passenger<vacant?passenger+1:0);
    pose.modMask=modMask;
    pose.wheels=wheels;
    if(cabinProp){
        pose.SetDeckShip(deck.owner,deck.generation,deckSerial);
        pose.position=deck.position;
        pose.axes=glm::mat3(deck.axes);
        pose.velocity=glm::vec3(deck.motion.velocity);
    }
    return pose;
}

void WindowManager::PublishSurfaceFleet(){
    if(!session.Active())return;
    Multiplayer::SurfaceFleet fleet{};
    for(unsigned i=0;i<cargoSlot;++i)
        if(surfaceVehicles[i].model>=0)fleet[i]=surfaceVehicles[i].Snapshot();
    session.PublishVehicles(fleet);
}

void WindowManager::StoreProp(){
    auto& item=surfaceVehicles[cargoSlot];
    if(item.model<0 || item.held)return;
    placedProps.push_back(std::move(item));
    item={};
    placedDirty=true;
    pickupUV=glm::vec2(-1);
}

WindowManager::ParkedVehicle& WindowManager::NewPropSlot(){
    // Leave the hand and its network slot untouched while carrying an item.
    auto& hand=surfaceVehicles[cargoSlot];
    if(hand.held){
        placedDirty=true;
        return placedProps.emplace_back();
    }
    StoreProp();
    return hand;
}

// Reuse the suit's normal grab, stow and push actions for an older object.
// Select on interaction only, so looking around doesn't churn network pages.
void WindowManager::SelectPlacedProp(){
    auto& active=surfaceVehicles[cargoSlot];
    if(placedProps.empty() || active.held || MarketLocked() || shipFocus || driving ||
       !astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed))return;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto point=SuitInteractionPoint();
    const glm::dvec3 look(glm::transpose(LandingFrame())*cameraFront);
    auto score=[&](const ParkedVehicle& item){
        if(!VehicleHere(item,body) || item.fixed || item.model==Fleet::changingPod)return 1.e6;
        const auto offset=VehicleOffset(item,point);
        const auto range=glm::length(offset);
        if(range>2.75)return 1.e6;
        const auto centre=item.position+item.axes[1]*item.half.y-point;
        const double facing=glm::dot(look,centre)/std::max(.01,glm::length(centre));
        return range+4.*(1.-facing);
    };
    auto best=score(active);
    auto chosen=placedProps.end();
    for(auto it=placedProps.begin();it!=placedProps.end();++it){
        const auto distance=score(*it);
        if(distance<best){chosen=it;best=distance;}
    }
    if(chosen==placedProps.end())return;
    std::swap(*chosen,active);
    if(chosen->model<0)placedProps.erase(chosen);
    placedDirty=true;
    pickupUV=glm::vec2(-1);
}

void WindowManager::SyncPlacedProps(double now){
    if(!session.Active() || session.Self()>=Multiplayer::MaxPlayers)return;
    if(placedDirty && now>=nextPropSync){
        std::vector<Multiplayer::PropPose> page;
        page.reserve(placedProps.size());
        for(const auto& item:placedProps)page.push_back(item.Snapshot());
        session.PublishPlacedProps(page);
        placedDirty=false;
        nextPropSync=now+.20;
    }
    for(unsigned owner=0;owner<peerProps.size();++owner){
        if(owner==session.Self())continue;
        auto& page=peerProps[owner];
        const auto revision=session.PlacedRevision(owner);
        if(page.revision==revision)continue;
        page.revision=revision;
        page.objects.clear();
        for(const auto& p:session.PlacedProps(owner)){
            if(!Fleet::Known(p.model) || p.health<=0 || Fleet::Get(p.model).kind==Fleet::Kind::Vehicle)continue;
            const auto hull=p.DeckShip();
            if(hull<Multiplayer::MaxShips && (!p.seed || p.seed!=session.ShipGeneration(hull)))continue;
            auto& item=page.objects.emplace_back();
            item.model=p.model;item.body=p.body;item.system=p.system;item.seed=p.seed;
            item.drifting=p.Drifting();
            item.modMask=GearMods::Normalize(p.model,p.modMask);
            SpawnObject(item,p.model,p.position,glm::dmat3(p.axes));
            item.condition.Restore(p.health,p.wear);
            if(hull<Multiplayer::MaxShips){
                item.cabinProp=true;
                item.deck={hull,p.seed,p.position,glm::dmat3(p.axes)};
                item.deckSerial=p.DeckSerial();
                item.deck.motion.velocity=p.velocity;
            }else item.velocity=p.velocity;
        }
    }
}

// Tables use a live interaction ID while playing. Reuse one only when
// the owner walks up to a stored table and the previous table is away.
void WindowManager::SelectPlacedTable(){
    if(placedProps.empty() || MarketLocked() || driving || shipFocus || placement.Active())return;
    auto& active=surfaceVehicles[cargoSlot];
    const bool hub=concourse.Inside(),aboard=pilot.Active() || hub;
    if(active.held || (hub?concourse.InTransit():aboard?!RescueDeck():!RescueSurface()))return;
    const auto point=hub?fallingSuit.boots.pelvis:aboard?glm::dvec3(cabin.ring.aboard?
        glm::transpose(cabin.ring.drive.Rotation())*cabin.Pelvis():cabin.Pelvis()):SuitInteractionPoint();
    const auto distance=[&](const ParkedVehicle& item){
        if(!Fleet::Game(item.model) || item.cabinProp!=aboard)return 100.;
        if(aboard){
            if(item.deck.owner!=PropDeck())return 100.;
            return Fleet::GameDistance(item.model,glm::transpose(item.deck.axes)*(point-item.deck.position));
        }
        if(!VehicleHere(item,inStarSystem?starSystem.LandingBody():landedPlanet))return 100.;
        return Fleet::GameDistance(item.model,glm::transpose(item.axes)*(point-item.position));
    };
    const auto close=[&](const auto& item){return distance(item)<1.45;};
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),close))return;
    const auto found=std::find_if(placedProps.begin(),placedProps.end(),close);
    if(found==placedProps.end())return;
    auto slot=cargoSlot;
    if(!aboard){
        slot=fleetSlots.Next();
        if(slot==cargoSlot){
            for(unsigned i=0;i<cargoSlot;++i)if(Fleet::Game(surfaceVehicles[i].model)){
                slot=i;break;
            }
            if(slot==cargoSlot)return;
            fleetSlots.Remove(slot);
        }
        // Bringing an existing table into range is not another spawn.
        fleetSlots.Add(slot,false,found->spawnOrder);
    }
    std::swap(surfaceVehicles[slot],*found);
    if(found->model<0)placedProps.erase(found);
    if(slot!=cargoSlot)PublishSurfaceFleet();
    placedDirty=true;
    gamePanel.ResetSource(aboard?Multiplayer::deckGameBase:Multiplayer::surfaceGameBase+Multiplayer::ShipId(0,slot));
    gamePanel.hinted=Multiplayer::gameLimit;
}

void WindowManager::DismissVehicle(unsigned slot){
    if(slot>=surfaceStride || surfaceVehicles[slot].model<0)return;
    if(slot==cargoSlot && MarketLocked())return;
    if(Fleet::Game(surfaceVehicles[slot].model)){
        const auto key=slot==cargoSlot?Multiplayer::deckGameBase:Multiplayer::surfaceGameBase+Multiplayer::ShipId(0,slot);
        gamePanel.ResetSource(key);
        gamePanel.hinted=Multiplayer::gameLimit;
    }
    if(vehicleFocus.model>=0 && vehicleFocus.owner==session.Self() && vehicleFocus.slot==slot)EndShipFocus();
    // Disembark at the previous transform before the slot can be reused.
    if(driving && !drivingRemote && vehicleControls.slot==slot)ExitVehicle();
    if(vehicleActionUntil>0 && vehicleControls.target==session.Self() && vehicleControls.slot==slot){
        vehicleControls={};
        vehicleActionUntil=0;
    }
    if(slot==cargoSlot)gearBag.Return(surfaceVehicles[slot].model,surfaceVehicles[slot].modMask);
    surfaceVehicles[slot]={};
    if(slot==cargoSlot){
        astronaut.pickupView={};
        pickupUV=glm::vec2(-1);
    }
    if(slot<cargoSlot){
        fleetSlots.Remove(slot);
        PublishSurfaceFleet();
    }
}

glm::dvec2 WindowManager::MoveAmongHubProps(glm::dvec2 start,double previousHeight,glm::dvec2 step){
    auto& suit=fallingSuit.boots.suit;
    const auto delta=HubDeck::Lift(step,suit.Height()-previousHeight);
    SurfaceCollision contacts(HubDeck::Lift(start,previousHeight),delta,SurfaceCollision::Shape::Flying,{},0,{0,1,0});
    const auto collect=[&](const ParkedVehicle& item){
        if(!item.cabinProp || item.deck.owner!=concourse.hub || item.deck.generation!=concourse.generation ||
           !Fleet::Known(item.model) || item.condition.Destroyed())return;
        FleetCollision::Object(item.model).Collect(contacts,item.deck.axes,item.deck.position);
    };
    collect(surfaceVehicles[cargoSlot]);
    for(const auto& item:remoteVehicles)collect(item);
    VisitPlaced(collect);
    const auto free=contacts.Sweep(delta);
    if(std::abs(free.y-delta.y)>.00001)suit.ConstrainHeight(float(previousHeight+free.y));
    const auto point=HubDeck::Walk(start,HubDeck::Flat(free));
    return HubRooms::Walk(start,point-start);
}

const char* WindowManager::CabinPropBlock(int id)const{
    if(!Fleet::Known(id) || (!Fleet::Game(id) && Fleet::Get(id).kind!=Fleet::Kind::Prop))return "Select a prop";
    if(concourse.Inside()){
        if(!concourse.GroundFloor() || concourse.InTransit() || fallingSuit.downed || RescueBusy())return "Reach the concourse to place a prop";
        if(session.ShipGeneration(concourse.hub)!=concourse.generation)return "Station unavailable";
    }else{
        if(!RescueDeck() || RescueBusy() || cabin.inPortLift || pilot.passage.Active() || !CabinProps::Inside(cabin))
            return "Move inside the ship to place a prop";
        if(!ShipAllowed(ShipOwner()))return "Security clearance required   Scan your keycard at the hatch";
    }
    if(session.Active() && !session.ShipGeneration(PropDeck()))return "Waiting for the deck to synchronize";
    return nullptr;
}

bool WindowManager::ClearCabinProp(const SpawnPlacement& p)const{
    const glm::dvec3 half(Fleet::Get(p.id).halfSize);
    if(concourse.Inside()?!CabinProps::HubFits(fallingSuit.boots.pelvis,p.position,p.axes,half):
                          !CabinProps::Fits(cabin,p.position,p.axes,half))return false;
    const auto inverse=glm::transpose(p.axes);
    const auto centre=p.position+p.axes[1]*half.y;
    auto overlap=[&](const ParkedVehicle& other){
        if(!other.cabinProp || other.deck.owner!=p.hull || other.deck.generation!=p.generation)return false;
        const auto axes=inverse*other.deck.axes;
        const auto extent=glm::abs(axes[0])*other.half.x+glm::abs(axes[1])*other.half.y+glm::abs(axes[2])*other.half.z;
        const auto delta=inverse*(other.deck.position+other.deck.axes[1]*other.half.y-centre);
        return glm::all(glm::lessThan(glm::abs(delta),half+extent+.02));
    };
    if(overlap(surfaceVehicles[cargoSlot]) || AnyPlaced(overlap) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),overlap))return false;
    const auto deck=!concourse.Inside() && cabin.ring.aboard?glm::transpose(glm::dmat3(cabin.ring.drive.Rotation())):glm::dmat3(1);
    if(session.Active())for(const auto& v:session.Visitors()){
        if(v.id==session.Self() || v.pose.walking!=p.hull+1)continue;
        const auto delta=inverse*(deck*glm::dvec3(v.pose.crew)-centre);
        if(glm::all(glm::lessThan(glm::abs(delta),half+glm::dvec3(.42,1.,.42))))return false;
    }
    return true;
}

bool WindowManager::FitCabinProp(SpawnPlacement& p,bool aimed,glm::vec3 seatOffset)const{
    const bool hub=concourse.Inside(),ring=!hub && cabin.ring.aboard;
    const auto inverse=glm::transpose(glm::dmat3(hub?fallingSuit.boots.view:ring?shipAxes*cabin.ring.Frame():shipAxes));
    const auto ray=inverse*glm::dvec3(cameraFront);
    const glm::dvec2 start=hub?HubDeck::Flat(fallingSuit.boots.pelvis):
        ring?glm::dvec2(cabin.ring.lane,cabin.ring.arc):glm::dvec2(cabin.feet);
    glm::dvec2 gaze(ray.x,ray.z);
    gaze=glm::length(gaze)>.001?glm::normalize(gaze):glm::dvec2(0,1);
    const glm::dvec2 right(gaze.y,-gaze.x);
    const glm::dmat3 facing(glm::dvec3(right.x,0,right.y),glm::dvec3(0,1,0),glm::dvec3(gaze.x,0,gaze.y));
    const auto half=Fleet::Get(p.id).halfSize;
    auto tryPoint=[&](glm::dvec2 point){
        if(ring){
            const glm::dmat3 frame(RingDeck::Basis(float(point.y/RingDrive::radius)));
            auto tryYaw=[&](glm::dmat3 yaw){
                p.axes=frame*yaw;
                p.position=glm::dvec3(0,RingDrive::axisHeight+point.x,0)-
                           frame[1]*CabinProps::RestRadius(yaw,glm::dvec3(half));
                return ClearCabinProp(p);
            };
            return tryYaw(facing) || tryYaw(glm::dmat3(1));
        }
        // Centre wide boxes down the narrow aisle between the seats.
        if(!hub && cabin.chairs && !cabin.upper && half.x>.4f && std::abs(point.x)<.45)point.x=0;
        p.position={point.x,hub?0.:CabinProps::Floor(cabin,point),point.y};
        p.axes=facing;
        if(ClearCabinProp(p))return true;
        p.axes=glm::dmat3(1);
        return ClearCabinProp(p);
    };
    if(aimed){
        const auto eye=inverse*glm::dvec3(seatOffset);
        if(ring){
            // In this frame the cylinder is centred at y=z=0. Intersect
            // the actual floor so the preview follows the reticle on bends.
            const double a=ray.y*ray.y+ray.z*ray.z,b=eye.y*ray.y+eye.z*ray.z;
            const double c=eye.y*eye.y+eye.z*eye.z-RingDrive::radius*RingDrive::radius;
            const double t=a>.00001?(-b+std::sqrt(std::max(0.,b*b-a*c)))/a:-1.;
            const auto hit=eye+ray*std::clamp(t,0.,10.);
            return tryPoint({hit.x-RingDrive::axisHeight,start.y+RingDrive::radius*std::atan2(hit.z,-hit.y)})
                   && t>0 && t<=10.;
        }
        const double floor=hub?0.:CabinProps::Floor(cabin,start);
        const double t=ray.y<-.001?(floor-eye.y)/ray.y:-1.;
        const auto hit=eye+ray*std::clamp(t,0.,10.);
        return tryPoint(t>0?glm::dvec2(hit.x,hit.z):start+gaze*2.) && t>0 && t<=10.;
    }
    const double reach=half.z+.78;
    for(const auto dir:{gaze,right,-right,-gaze,glm::normalize(gaze+right),glm::normalize(gaze-right),
                        glm::normalize(-gaze+right),glm::normalize(-gaze-right)}){
        for(double distance=reach;distance<=4.5;distance+=.42)
            if(tryPoint(start+dir*distance))return true;
    }
    // The two narrow stowage spaces alongside the lift track can fall
    // between the radial samples, particularly when facing the hatch.
    if(!hub && !ring && cabin.endurance){
        const double z=(PassengerSeats::Origin(0).z+PassengerSeats::Origin(2).z)*.5;
        const double x=(ExplorerCabin::liningX-.025+.78)*.5;
        for(double side:{-x,x})for(double offset:{0.,.24,-.24})if(tryPoint({side,z+offset}))return true;
    }
    return false;
}

// Moving a held item must not allocate a second copy, repair it, or reset its mods.
WindowManager::ParkedVehicle& WindowManager::PrepareProp(const SpawnPlacement& p,glm::dvec3 position,glm::dmat3 axes){
    auto& item=p.fromHand?surfaceVehicles[cargoSlot]:NewPropSlot();
    const auto condition=item.condition;
    SpawnObject(item,p.id,position,axes);
    item.model=p.id;
    if(p.fromHand){
        item.condition=condition;
        item.held=false;
        item.propMotion=0;
        astronaut.pickupView={};
    }else item.modMask=GearMods::Default(p.id);
    if(!item.spawnOrder)item.spawnOrder=fleetSlots.NextSpawnOrder();
    return item;
}

void WindowManager::SpawnCabinProp(const SpawnPlacement& p){
    if(MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    Multiplayer::ShipState hull;
    if(concourse.Inside()){
        const auto ships=WorldShips();
        const auto* hub=HubDeck::Find(ships,p.hull);
        if(!hub || !HubDeck::Present(*hub,inStarSystem?activeSystemTarget:0,fallingSuit.body)){
            ShowStatusToast("Station unavailable");
            return;
        }
        hull=*hub;
    }else hull=ShipSnapshot();
    const auto mount=glm::dmat3(hull.axes)*CabinProps::Mount(hull,p.position);
    auto& item=PrepareProp(p,hull.position+mount*p.position,mount*p.axes);
    item.system=inStarSystem?activeSystemTarget:0;
    item.body=hull.body;
    item.fixed=false;
    item.cabinProp=true;
    item.deck={p.hull,p.generation,p.position,p.axes};
    item.deckSpawn=glm::vec3(p.position);
    const auto basis=!concourse.Inside() && cabin.ring.aboard?glm::transpose(CabinProps::Tangent(p.position))*p.axes:p.axes;
    item.deckYaw=float(std::atan2(basis[2].x,basis[2].z));
    cabinSpawnSerial=cabinSpawnSerial%0xffffffu+1;
    item.deckSerial=cabinSpawnSerial;
    cabin.gesture.Wrist();
    gamePanel.ResetSource(Multiplayer::deckGameBase);
    if(!surfaceVehicles[cargoSlot].held)pickupUV=glm::vec2(-1);
    sceneCacheValid=false;
    nextFlightStatus=glfwGetTime()+1.6;
    ShowStatusToast(std::string(Fleet::Get(p.id).label)+(Fleet::Game(p.id)?"   Hold F to play   Shift+M to pack":"   Placed aboard   Shift+M to pack"));
}

// EVA releases use the astronaut's orbital frame and linear velocity. Test
// the swept volume as well as the endpoint so a thin hull blocks the ray.
bool WindowManager::FitEvaProp(SpawnPlacement& p)const{
    const auto& suit=fallingSuit;
    if(!suit.Active() || suit.downed || RescueBusy() || concourse.Inside() || !Fleet::Known(p.id) ||
       !ValidShipBody(suit.body))return false;
    p.body=suit.body;p.system=inStarSystem?activeSystemTarget:0;p.orbital=true;
    const auto frame=ShipFrame(p.body,simulationTime);
    const auto inverse=glm::transpose(frame);
    const auto orientation=ExplorerDrop::ViewAxes(cameraUp,cameraFront);
    p.axes=inverse*glm::dmat3(orientation);
    const auto half=glm::dvec3(Fleet::Get(p.id).halfSize);
    const double radius=glm::length(half)+.05;
    const auto start=suit.position+p.axes[1]*double(DropEyeOffset());
    const auto step=inverse*glm::dvec3(cameraFront)*(radius+1.65);
    const auto centre=start+step;
    p.position=centre-p.axes[1]*half.y;
    p.velocity=suit.velocity;
    if(suit.radius>0 && glm::length(centre)-suit.radius<30000.){
        const double ground=OrbitalBody(p.body)?suit.radius:FlightSurface(p.body,frame*glm::normalize(centre));
        if(glm::length(centre)<ground+radius)return false;
    }
    auto contacts=SurfaceCollision::SphereSweep(start,step,radius);
    const auto ships=WorldShips();
    for(const auto& hull:ships){
        if(hull.system!=p.system || hull.body!=p.body || hull.health<=0)continue;
        FleetCollision::Collect(contacts,hull,FleetCollision::Enclosed(hull,ships));
        const auto local=glm::transpose(glm::dmat3(hull.axes))*(centre-hull.position);
        if(hull.variant==Multiplayer::StationHub){
            if(std::abs(local.y-3.4)<3.5+radius && glm::length(HubDeck::Flat(local))<HubDeck::wall+radius)return false;
            if(local.y>=0 && local.y<HubLift::crown+7+radius &&
               glm::length(HubDeck::Flat(local))<HubLift::roomRadius+radius)return false;
        }else if(!Multiplayer::Station(hull.variant) &&
                CabinProps::Contains(CabinProps::Layout(hull,glm::vec3(local)),local))return false;
    }
    if(glm::distance(contacts.Sweep(step),step)>.001)return false;
    const auto overlap=[&](const ParkedVehicle& other){
        return other.model>=0 && !other.held && other.body==p.body && other.system==p.system &&
               VehicleRange(other,centre)<radius;
    };
    if(AnyPlaced(overlap) || std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),overlap) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),overlap))return false;
    if(session.Active())for(const auto& visitor:session.Visitors()){
        const auto& peer=visitor.pose;
        if(peer.mode==Multiplayer::Pose::Suit && peer.body==p.body && peer.system==p.system &&
           glm::distance(peer.position*Astronomy::metresPerAu,centre)<radius+1.)return false;
    }
    return true;
}

void WindowManager::SpawnEvaProp(const SpawnPlacement& p){
    if(MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    auto& item=PrepareProp(p,p.position,p.axes);
    item.system=p.system;item.body=p.body;
    if(inStarSystem && p.body<int(starSystem.Planets().size()))item.seed=starSystem.Planets()[p.body].seed;
    item.fixed=item.grounded=false;
    item.velocity=p.velocity;
    item.drifting=true;
    item.orbitRadius=fallingSuit.radius;
    item.orbitMu=fallingSuit.mu;
    item.orbitDensity=fallingSuit.density;
    sceneCacheValid=false;
    ShowStatusToast(std::string(Fleet::Get(p.id).label)+"   Released in EVA");
}

void WindowManager::AdvanceEvaProp(ParkedVehicle& item,double dt){
    if(dt<=0 || item.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(item.body))return;
    if(item.body==WormholeTransit::MouthBody){
        WormholeTransit::AdvanceDrop(item.position,item.velocity,inStarSystem,simulationTime,dt);
        return;
    }
    ExplorerDrop motion;
    motion.body=item.body;
    motion.radius=item.orbitRadius;motion.mu=item.orbitMu;motion.density=item.orbitDensity;
    motion.position=item.position;motion.velocity=item.velocity;
    const bool orbital=OrbitalBody(item.body);
    const bool hit=motion.Advance(dt,[&](glm::dvec3 up){
        const double ground=orbital?motion.radius:PropFloorRadius(item.body,up);
        return ground-ExplorerDrop::clearance;
    });
    item.position=motion.position;item.velocity=motion.velocity;
    if(!hit)return;
    if(orbital){item={};return;}
    const auto up=glm::normalize(item.position);
    item.axes=glm::dmat3(ExplorerDrop::ViewAxes(glm::vec3(up),glm::vec3(item.axes[2])));
    item.drifting=false;
    item.fixed=Fleet::Fixed(item.model);
    item.grounded=true;
}

void WindowManager::CycleVehicle(bool pack,int requested){
    if(pack && MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    if(driving){ShowStatusToast("Exit the vehicle before spawning");return;}
    const bool aboard=pilot.Active() || concourse.Inside();
    if(pack && aboard){
        const auto onDeck=[&](const ParkedVehicle& item){return item.cabinProp && item.deck.owner==PropDeck();};
        if(onDeck(surfaceVehicles[cargoSlot]))DismissVehicle(cargoSlot);
        else{
            const auto found=std::find_if(placedProps.rbegin(),placedProps.rend(),onDeck);
            if(found==placedProps.rend()){ShowStatusToast("No cabin props here");return;}
            gearBag.Return(found->model,found->modMask);
            placedProps.erase(std::prev(found.base()));
            placedDirty=true;
        }
        cabin.gesture.Wrist();
        ShowStatusToast("Cabin prop packed");
        return;
    }
    if(pack){
        bool packed=!placedProps.empty(),occupied=false;
        for(const auto& item:placedProps)gearBag.Return(item.model,item.modMask);
        placedProps.clear();
        placedDirty=true;
        for(unsigned i=0;i<surfaceStride;++i){
            if(surfaceVehicles[i].model<0)continue;
            if(surfaceVehicles[i].driver!=vacant || surfaceVehicles[i].passenger!=vacant){occupied=true;continue;}
            DismissVehicle(i);
            packed=true;
        }
        nextSurfaceModel=0;
        ShowStatusToast(occupied?"Occupied vehicles remain deployed":packed?"Surface vehicles and cargo packed":"Nothing deployed");
        return;
    }
    if(aboard && Fleet::Known(requested) && (Fleet::Game(requested) || Fleet::Get(requested).kind==Fleet::Kind::Prop)){
        nextFlightStatus=glfwGetTime()+1.6;
        if(const auto* reason=CabinPropBlock(requested)){ShowStatusToast(reason);return;}
        SpawnPlacement target;
        target.id=requested;
        target.hull=PropDeck();
        target.generation=session.ShipGeneration(target.hull);
        if(!FitCabinProp(target,false)){ShowStatusToast("No room   Right click the prop to aim at clear deck");return;}
        SpawnCabinProp(target);
        return;
    }
    if(fallingSuit.Active() && !concourse.Inside() && Fleet::Known(requested) &&
       (Fleet::Game(requested) || Fleet::Get(requested).kind==Fleet::Kind::Prop)){
        SpawnPlacement target;
        target.id=requested;
        if(FitEvaProp(target))SpawnEvaProp(target);
        else ShowStatusToast("Blocked   Aim into open space");
        return;
    }
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed)){
        ShowStatusToast("Player > Astronaut Mode   Enter on a planet first");return;
    }
    DeploySurfaceModel(requested>=0?requested:nextSurfaceModel,false);
}

bool WindowManager::SurfacePlacementAllowed(int id)const{
    if(!astronaut.active || eva.active || driving || pilot.Active() || RescueBusy() ||
       (inStarSystem?!starSystem.IsLanded():!landed))return false;
    return (Fleet::Known(id) && Fleet::Get(id).kind==Fleet::Kind::Prop) ||
           (LandingWater()<=.08 && !astronaut.SwimmingFully());
}

// Preview, placement and subsequent physics all rest on the same solid floor.
double WindowManager::PropFloorRadius(int body,glm::dvec3 direction)const{
    if(!inStarSystem && body==0)
        return double(float(InterstellarWorlds::Get(0).radiusEarth*Astronomy::earthRadiusAu))*
               Astronomy::metresPerAu-BlackHole::MillerOceanDepthMetres;
    const auto site=LandingSite();
    if(site.body==body && body>=0 && (inStarSystem || landed)){
        const double datum=LandingDatum();
        const double surface=datum+LandingElevation(direction);
        return EarthExcavation::Local(site).Floor(direction,surface,astronaut.active?datum+astronaut.Height():surface);
    }
    const auto surface=FlightSurface(body,ShipFrame(body,simulationTime)*direction);
    return inStarSystem?surface-starSystem.WaterDepth(body,glm::vec3(direction),simulationTime):surface;
}

void WindowManager::DeploySurfaceModel(int index,bool placing){
    if(!Fleet::Known(index))return;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    if(!SurfacePlacementAllowed(index)){
        ShowStatusToast("Find dry ground for the vehicle");return;
    }
    const auto& model=Fleet::Get(index);
    const bool prop=model.kind==Fleet::Kind::Prop;
    const bool pickup=Fleet::Portable(index);
    const unsigned slot=prop?cargoSlot:fleetSlots.Next();
    if(model.kind==Fleet::Kind::Vehicle && slot>=cargoSlot){
        ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;
    }
    const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
    const auto up=anchor.direction;
    const auto frame=inStarSystem?starSystem.WeatherFrame(body,simulationTime):
        BlackHole::PlanetRotationDouble(simulationTime,body);
    auto gaze=glm::transpose(frame)*glm::dvec3(cameraFront);
    gaze-=up*glm::dot(gaze,up);
    if(glm::length(gaze)<.001){
        if(!prop){ShowStatusToast("Look toward the horizon to deploy");return;}
        gaze=glm::cross(up,std::abs(up.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
    }
    gaze=glm::normalize(gaze);
    const auto* planet=inStarSystem?&starSystem.Planets()[body]:nullptr;
    const double radiusAu=(planet?planet->radiusEarth:InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    const double datum=(planet?radiusAu:double(float(radiusAu)))*Astronomy::metresPerAu;
    if(planet)starSystem.PrepareFooting();
    SpawnPlacement target;
    target.id=index;
    target.body=body;
    target.system=inStarSystem?activeSystemTarget:0;
    target.gaze=gaze;
    const auto right=glm::cross(up,gaze);
    // Quick spawn may try nearby patches. The placement tool always tests
    // exactly the footprint under the reticle.
    for(int patch=0;patch<(placing?1:35);++patch){
        const int column=patch%7;
        const double side=((column+1)/2)*(column%2?-1.:1.)*(prop?2.5:5.5);
        const double distance=Fleet::Game(index)?model.halfSize.z+1.+3.*(patch/7):
            prop?std::max(pickup?1.2:2.2,model.halfSize.z+.9)+2.5*(patch/7):7.+7.*(patch/7);
        target.radial=glm::normalize(up*datum+gaze*distance+right*side);
        if(!FitSpawn(target,false))continue;
        SpawnSurfaceAt(target,slot,placing,false);
        return;
    }
    ShowStatusToast(placing?"Aim at clear, level ground to place the item":"Aim at clear, level ground to deploy");
}

bool WindowManager::FitSpawn(SpawnPlacement& target,bool aimed){
    const int index=target.id,body=target.body;
    const bool ship=index<0,carrier=SpawnCatalog::IsCarrier(index);
    const bool ring=index==SpawnCatalog::Endurance;
    constexpr double ringRadius=CargoFlight::Dimensions(false,Multiplayer::EnduranceHull).width;
    if(!ship && !Fleet::Known(index))return false;
    const bool prop=!ship && Fleet::Get(index).kind==Fleet::Kind::Prop;
    const auto* planet=inStarSystem?&starSystem.Planets()[body]:nullptr;
    const double radiusAu=(planet?planet->radiusEarth:InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    const double datum=(planet?radiusAu:double(float(radiusAu)))*Astronomy::metresPerAu;
    // The Wayfarer origin is at the forward cabin. Its cargo deck and
    // deployed ramp extend much farther aft than the nose reaches forward.
    constexpr double stern=CargoDeck::rear-CargoDeck::rampLength;
    const auto variant=SpawnCatalog::Variant(index);
    const bool shaped=carrier || Multiplayer::LightFleet(variant);
    const auto bounds=FleetShapes::Hull(variant);
    const double aft=carrier?stern:std::min(bounds.stern,double(ExplorerCabin::edge));
    const auto half=ship?(shaped?glm::dvec2(bounds.beam,(bounds.bow-aft)*.5):ring?glm::dvec2(ringRadius):glm::dvec2(8,10)):
        glm::dvec2(Fleet::Get(index).halfSize.x,Fleet::Get(index).halfSize.z);
    // Place diagonal probes on the ring rather than at the corners of its bounding box.
    const double width=half.x*(ring?std::sqrt(.5):.77),length=ring?width:shaped?half.y:half.y*.74;
    const double centre=shaped?(bounds.bow+aft)*.5:0.;
    const auto radial=target.radial;
    const auto x=glm::normalize(glm::cross(radial,target.gaze));
    const auto z=glm::cross(x,radial);
    bool dry=true;
    auto sample=[&](double a,double b){
        const auto direction=glm::normalize(radial*datum+x*a+z*b);
        if(prop)return PropFloorRadius(body,direction)-datum;
        if(planet && planet->HasSurfaceLiquid() && PlanetTerrain::WaterDepthMetres(glm::vec3(direction),planet->seed,
           planet->seaLevel,datum,planet->earthPoles,planet->earthPoles?PlanetTerrain::ArcticWinter(simulationTime):0,
           !starSystem.IsSolarSystem())>.08f)dry=false;
        if(!ship)return PropFloorRadius(body,direction)-datum;
        if(!planet)return InterstellarWorlds::Elevation(glm::vec3(direction),body,0)*radiusAu*Astronomy::metresPerAu;
        return double(starSystem.LandingFloor(direction));
    };
    const double middle=sample(0,0),a=sample(-width,centre-length),b=sample(width,centre-length),
                 c=sample(-width,centre+length),d=sample(width,centre+length);
    const double h=(a+b+c+d)*.25,dx=(b+d-a-c)/(4.*width),dz=(c+d-a-b)/(4.*length);
    const auto normal=ship?radial:glm::normalize(radial-x*dx-z*dz);
    const auto lateral=ship?x:glm::normalize(x+radial*dx);
    const auto position=ship?radial*(FlightSurface(body,ShipFrame(body,simulationTime)*radial)+ExplorerFlight::clearance):
        radial*(datum+h+(Fleet::Portable(index)?.002:SharedProp::IsId(index)?0.:-.012));
    target.position=position;
    target.axes=glm::dmat3(lateral,normal,glm::cross(lateral,normal));
    if(!dry || dx*dx+dz*dz>.25)return false;
    if(ship){
        for(double corner:{a,b,c,d})if(std::abs(corner-middle)>1.8)return false;
        if((Multiplayer::CarrierVariant(variant) || Multiplayer::LightFleet(variant)) &&
           !ShipDeployment::ClearYacht(position,target.axes,[&](glm::dvec3 n){
            return FlightSurface(body,ShipFrame(body,simulationTime)*n);
        },variant))return false;
        if(ring){
            for(double edge:{sample(half.x,0),sample(-half.x,0),sample(0,half.y),sample(0,-half.y)})
                if(!dry || std::abs(edge-middle)>1.8)return false;
        }
        const auto foot=position+z*double(ExplorerCabin::edge);
        target.rampFoot=float(FlightSurface(body,ShipFrame(body,simulationTime)*glm::normalize(foot))-glm::length(foot));
        if(std::abs(target.rampFoot)>9)return false;
    }else if(std::abs(middle-h)>.24 || std::abs(a+d-b-c)>.64)return false;
    const auto ground=ship?position-normal*ExplorerFlight::clearance:position;
    const auto footprint=ground+z*centre;
    if(planet){
        const auto span=target.axes[2]*length;
        const auto sweep=[&](double offset){
            SurfaceCollision path(footprint+normal*.82+lateral*offset-span,2.*span,SurfaceCollision::Shape::Camera);
            starSystem.GatherSuitContacts(body,path,prop && astronaut.SwimmingFully());
            return glm::length(path.Sweep(2.*span))>=2.*length-.001;
        };
        if(!sweep(0) || (aimed && width>.35 && (!sweep(-width) || !sweep(width))))return false;
    }
    const double margin=(ring?half.x:glm::length(half))+.2;
    auto overlap=[&](const ParkedVehicle& other){
        return !other.held && VehicleHere(other,body) &&
               VehicleRange(other,footprint)<margin;
    };
    if(AnyPlaced(overlap) || std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),overlap) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),overlap))return false;
    if(!aimed && !prop && !SharedProp::IsId(index) && !Fleet::Game(index))return true;
    const auto inside=[&](glm::dvec3 person){
        const auto local=glm::transpose(target.axes)*(person-footprint);
        if(ring)return std::hypot(local.x,local.z)<half.x+.65 && std::abs(local.y)<22.;
        return std::abs(local.x)<half.x+.65 && std::abs(local.z)<half.y+.65 &&
               std::abs(local.y)<(ship?14.:5.);
    };
    if(inside(SuitInteractionPoint()))return false;
    if(session.Active())for(const auto& visitor:session.Visitors()){
        const auto& peer=visitor.pose;
        if(peer.mode==Multiplayer::Pose::Suit && !peer.walking && peer.system==target.system &&
           peer.body==body && inside(peer.position*Astronomy::metresPerAu))return false;
    }
    if(!aimed && !prop)return true;
    if((ship || Fleet::Get(index).kind==Fleet::Kind::Vehicle) && fleetSlots.Next()>=cargoSlot)return false;
    for(const auto& hull:WorldShips()){
        if(hull.system!=target.system || hull.body!=body || hull.health<=0)continue;
        const auto delta=glm::transpose(glm::dmat3(hull.axes))*(footprint-hull.position);
        if(hull.variant==Multiplayer::EnduranceHull){
            if(std::hypot(delta.x,delta.z)<margin+ringRadius && std::abs(delta.y)<(ship?41.:22.))return false;
            continue;
        }
        const auto other=FleetShapes::Hull(hull.variant);
        const auto back=hull.carrier?stern:std::min(other.stern,double(ExplorerCabin::edge));
        const bool extended=hull.carrier || Multiplayer::LightFleet(hull.variant);
        if(std::abs(delta.x)<margin+(extended?other.beam:8.) &&
           std::abs(delta.z-(extended?(other.bow+back)*.5:0.))<margin+(extended?(other.bow-back)*.5:10.) &&
           std::abs(delta.y)<(hull.carrier?16.:8.)+(ring?22.:ship?12.:0.))return false;
    }
    // A wall between the camera and the target must block remote placement.
    return !aimed || SuitCameraFraction(body,target.origin,ground+normal*.32-target.origin)>=.995;
}

void WindowManager::SpawnSurfaceAt(const SpawnPlacement& target,unsigned slot,bool dropping,bool aimed){
    if(slot==cargoSlot && MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    const int index=target.id;
    if(!Fleet::Known(index))return;
    const auto& model=Fleet::Get(index);
    const bool pickup=Fleet::Portable(index),prop=model.kind==Fleet::Kind::Prop;
    // A station can always be placed, even when all network vehicle IDs
    // are in use. The live table is selected by proximity.
    const bool stored=model.kind==Fleet::Kind::Station && (slot>=cargoSlot || index==Fleet::changingPod);
    if(!stored && Fleet::Game(index))
        gamePanel.ResetSource(Multiplayer::surfaceGameBase+Multiplayer::ShipId(0,slot));
    auto& object=stored?placedProps.emplace_back():prop && !dropping?NewPropSlot():surfaceVehicles[slot];
    if(dropping){
        const auto condition=object.condition;
        SpawnObject(object,index,target.position,target.axes);
        object.condition=condition;
        object.held=false;
        pickupUV=glm::vec2(-1);
        ShowStatusToast(std::string("Placed ")+model.label);
        return;
    }
    object.modMask=GearMods::Default(index);
    object.model=index;
    object.system=target.system;
    object.body=target.body;
    object.seed=inStarSystem?starSystem.Planets()[target.body].seed:0;
    // Archived props sleep until moved. Only the active slot simulates a drop from rest.
    const bool lift=prop && !aimed && !Fleet::Fixed(index) && &object==&surfaceVehicles[cargoSlot];
    SpawnObject(object,index,target.position+target.axes[1]*(lift?.25:0.),target.axes);
    object.spawnOrder=fleetSlots.NextSpawnOrder();
    if(stored)placedDirty=true;
    else if(!prop){
        wheelTerrain[slot].Reset();
        fleetSlots.Add(slot,false,object.spawnOrder);
        PublishSurfaceFleet();
        nextSurfaceModel=(index+1)%int(Fleet::models.size());
        while(Fleet::models[nextSurfaceModel].kind!=Fleet::Kind::Vehicle)
            nextSurfaceModel=(nextSurfaceModel+1)%int(Fleet::models.size());
    }
    if(prop && !surfaceVehicles[cargoSlot].held)pickupUV=glm::vec2(-1);
    if(Fleet::Game(index)){
        astronaut.panelGesture.Wrist();
        ShowStatusToast(std::string(model.label)+"   Hold F to play   Shift+M to pack");
        return;
    }
    if(Fleet::Fixed(index)){
        ShowStatusToast(std::string(model.label)+"   Fixed scenery   Shift+M pack");
        return;
    }
    if(index==Fleet::changingPod){
        ShowStatusToast("Changing pod   Step inside and press E");
        return;
    }
    ShowStatusToast(std::string(model.label)+(pickup?"   E pick up   Hold F for actions":prop?"   E push   Hold F for actions":"   E drive   Hold F for actions   Z undo latest spawn"));
}

void WindowManager::ShowParkedVehicle(glm::dvec3 eye,glm::vec3 seatOffset){
    pickupUV=glm::vec2(-1);
    if(blackHoleJourney.inside || interiorVehicle || quantumMode)return;
    const double now=glfwGetTime();
    if((astronaut.active || concourse.Inside()) && !shipFocus && !spawnMenu.open && !placement.Active() && now>=gamePanel.nextHint){
        gamePanel.nextHint=now+.25;
        unsigned key=Multiplayer::gameLimit;
        const int game=NearbyGame(&key);
        if(game>=0 && key!=gamePanel.hinted)
            ShowStatusToast(std::string(Fleet::Get(Fleet::firstGame+game).label)+"   Hold F to play");
        gamePanel.hinted=key;
    }
    const ParkedVehicle* focused=nullptr;
    if(vehicleFocus.model>=0 && vehicleFocus.slot<surfaceStride){
        if(vehicleFocus.owner==session.Self())focused=&surfaceVehicles[vehicleFocus.slot];
        else if(vehicleFocus.owner<Multiplayer::MaxPlayers)
            focused=&remoteVehicles[vehicleFocus.owner*surfaceStride+vehicleFocus.slot];
    }
    auto draw=[&](const ParkedVehicle& object,unsigned owner=Multiplayer::MaxPlayers,unsigned slot=surfaceStride){
        const int body=object.body;
        glm::mat4 transform(1);
        if(object.cabinProp && (pilot.Active() || concourse.Inside()) && object.deck.owner==PropDeck()){
            const auto frame=concourse.Inside()?fallingSuit.boots.view:
                shipAxes*glm::mat3(CabinProps::Mount(ShipSnapshot(),object.deck.position));
            transform=glm::mat4(frame*glm::mat3(object.deck.axes));
            transform[3]=glm::vec4(frame*glm::vec3(object.deck.position)-seatOffset,1.f);
        }else{
            if(object.cabinProp || object.drifting || object.held){
                if(!ValidShipBody(body) || object.system!=(inStarSystem?activeSystemTarget:0) ||
                   (!inStarSystem && !showBlackHole) || pilot.passage.Active())return;
            }else if(!VehicleHere(object,body))return;
            const auto center=ShipCenter(body,simulationTime);
            const auto frame=ShipFrame(body,simulationTime);
            const auto relative=object.held && &object==&surfaceVehicles[cargoSlot] && pilot.Active()?
                frame*(object.position-pilot.position)-glm::dvec3(seatOffset):frame*object.position-(eye-center)*Astronomy::metresPerAu;
            if(glm::length(relative)>500.)return;
            transform=glm::mat4(glm::mat3(frame*object.axes));
            transform[3]=glm::vec4(glm::vec3(relative),1.f);
        }
        // Idle motion is visual only. A held prop already follows the
        // wearer's hands, including on the remote snapshot.
        if(const auto* prop=Fleet::Shared(object.model);prop && !object.held && !object.cabinProp){
            switch(prop->animation){
            case SharedProp::Animation::Still:break;
            case SharedProp::Animation::Spin:
                transform=glm::rotate(transform,float(std::fmod(now*.85,glm::two_pi<double>())),glm::vec3(0,1,0));
                break;
            case SharedProp::Animation::Bob:{
                const float lift=std::min(.14f,.12f*prop->size)*(1.2f+float(std::sin(now*2.2)));
                transform=glm::translate(transform,glm::vec3(0,lift,0));
                break;
            }
            case SharedProp::Animation::Rock:{
                const float tilt=.12f*float(std::sin(now*1.8));
                const float lift=float(object.half.x)*std::abs(std::sin(tilt));
                transform=glm::translate(transform,glm::vec3(0,lift,0));
                transform=glm::rotate(transform,tilt,glm::vec3(0,0,1));
                break;
            }
            }
        }
        if(&object==focused)interactionOffset=glm::vec3(transform*glm::vec4(0,object.half.y,0,1));
        // Offline the local player and a vacant slot share the same sentinel.
        // Bind the rider to the selected vehicle, never to a world-space camera.
        const bool aboard=driving && &object==(drivingRemote
            ?&remoteVehicles[vehicleControls.target*surfaceStride+vehicleControls.slot]
            :&surfaceVehicles[vehicleControls.slot]);
        const bool mine=aboard && vehicleControls.keys!=ChildSeat;
        const bool child=aboard && !mine;
        if(object.model==Fleet::changingPod && &object==InsideChangingPod()){
            Multiplayer::Pose figure{};
            figure.mode=Multiplayer::Pose::Suit;
            figure.style=podChoice<0?unsigned(astronaut.style):unsigned(podChoice);
            figure.haircut=podChoice<0?astronaut.Haircut(figure.style):std::uint8_t(podHaircut);
            figure.look=astronaut.look;
            figure.axes=glm::mat3(transform)*glm::mat3(glm::rotate(glm::mat4(1.f),3.14159265f,glm::vec3(0,1,0)));
            const float scale=.395f*AstronautMesh::Scale(AstronautMesh::Style(figure.style),figure.look);
            figure.bones.fill(glm::scale(glm::mat4(1.f),glm::vec3(scale)));
            astronaut.AddVisitor(figure,glm::vec3(transform*glm::vec4(Fleet::projector,1)));
        }
        unsigned carried=0;
        if((child || object.passenger<vacant) && VehicleSeats::HasChildSeat(object.model)){
            const auto style=child?astronaut.style:remoteDrivers[object.passenger].style;
            if(AstronautMesh::Scale(style)<1.f){
                Multiplayer::Pose suit;
                suit.mode=Multiplayer::Pose::Suit;
                suit.style=unsigned(style);
                suit.look=child?astronaut.look:remoteDrivers[object.passenger].look;
                suit.outfit=child?astronaut.outfit:remoteDrivers[object.passenger].outfit;
                suit.visorRaised=child?astronaut.visorRaised:remoteDrivers[object.passenger].visorRaised;
                suit.haircut=child?astronaut.Haircut(suit.style):remoteDrivers[object.passenger].haircut;
                suit.axes=glm::mat3(transform);
                suit.bones=SeatedSuit::Pose(1,true);
                SuitPhysics::SizePose(suit.bones,style,{});
                astronaut.AddVisitor(suit,glm::vec3(transform*glm::vec4(VehicleSeats::ChildDeck(object.model),1)));
                carried=child?CarriedCompanion():driverCompanions[object.passenger];
            }
        }
        if((mine || object.driver<vacant) && (object.model<VehicleSeats::count || Formula::Car(object.model)) &&
           Fleet::Get(object.model).kind==Fleet::Kind::Vehicle){
            const auto style=mine?astronaut.style:remoteDrivers[object.driver].style;
            const auto& look=mine?astronaut.look:remoteDrivers[object.driver].look;
            const auto rider=VehicleRider::Sample(object.model,mine?riderMotion:remoteDrivers[object.driver].motion,
                style,CabinMotion::RigFor(style,look),mine?riderOrigin:remoteDrivers[object.driver].origin,look);
            astronaut.AddVehicle(object.model,transform,float(object.condition.wear),float(object.condition.Health()),style,&rider,
                                 object.HasWheels()?&object.wheels:nullptr);
            transform*=rider.chassis;
            Multiplayer::Pose suit;
            suit.mode=Multiplayer::Pose::Suit;
            suit.axes=glm::mat3(transform);
            suit.bones=rider.bones;
            suit.style=unsigned(style);
            suit.inventory=mine?astronaut.inventory:remoteDrivers[object.driver].inventory;
            suit.haircut=mine?astronaut.Haircut(suit.style):remoteDrivers[object.driver].haircut;
            suit.look=look;
            suit.outfit=mine?astronaut.outfit:remoteDrivers[object.driver].outfit;
            suit.visorRaised=mine?astronaut.visorRaised:remoteDrivers[object.driver].visorRaised;
            if(AstronautMesh::Helmeted(style,suit.look))SuitPhysics::SeatHelmet(suit.bones);
            suit.prop.wornMods=mine?astronaut.wornMods:remoteDrivers[object.driver].wornMods;
            astronaut.AddVisitor(suit,glm::vec3(transform*glm::vec4(rider.pelvis,1)));
            const auto species=mine?CarriedCompanion():driverCompanions[object.driver];
            if(species && !Formula::Car(object.model))carried=species;
        }else if(PickupMesh::IsItem(object.model)){
            int model=object.model;
            if(object.held && PickupMesh::Melee(model)){
                if(PickupMesh::Pair(model))return; // Each forearm supplies its own transform.
                const auto style=(&object==&surfaceVehicles[cargoSlot] || object.driver>=vacant)?
                    astronaut.style:remoteDrivers[object.driver].style;
                const auto& wearer=(&object==&surfaceVehicles[cargoSlot] || object.driver>=vacant)?
                    astronaut.look:remoteDrivers[object.driver].look;
                const float scale=AstronautMesh::Scale(style,wearer);
                model=PickupMesh::ForSize(model,AstronautMesh::Scale(style)<1.f);
                transform=glm::scale(transform,glm::vec3(scale));
            }
            if(object.held && PickupView::Supported(model)){
                const bool local=&object==&surfaceVehicles[cargoSlot];
                if(!local && object.driver>=vacant)return;
                const auto style=local?astronaut.style:remoteDrivers[object.driver].style;
                if(PickupView::Compact(model))transform=glm::scale(transform,glm::vec3(AstronautMesh::Scale(style)));
                // Recover the exact camera-relative socket used by the displayed
                // prop, including the interpolated rotation on other clients.
                const auto bind=PickupMesh::mount(PickupMesh::Kind(model-PickupMesh::first));
                const auto wearer=local?(pilot.Active() || fallingSuit.Active()?localPlayer.prop.driver:vacant):object.driver;
                astronaut.BindPickup(wearer,model,
                    glm::translate(transform,bind.origin)*glm::mat4(bind.rest()));
            }
            const auto up=object.cabinProp?glm::normalize(glm::vec3(transform[1])):
                glm::vec3(ShipFrame(body,simulationTime)*glm::normalize(object.position));
            astronaut.AddGear(model,transform,object.modMask,float(object.condition.wear),float(object.condition.Health()),
                              up,object.held?object.propMotion:0.f);
            if(object.held && PickupMesh::Wardrobe::Supports(model)){
                const auto kind=PickupMesh::Kind(model-PickupMesh::first);
                const auto kit=GearMods::Kit(model,object.modMask);
                const auto bind=PickupMesh::mount(kind);
                if(kit.lit && kit.Ready(kind)){
                    const auto view=glm::lookAt(glm::vec3(0),cameraFront,cameraUp);
                    const auto art=view*glm::translate(transform,bind.origin)*glm::mat4(bind.rest());
                    const auto axis=glm::normalize(glm::vec3(art[2]));
                    for(int i=0;i<2;++i)if(kit.lit&(1<<i)){
                        const auto origin=PickupMesh::Wardrobe::LightOrigin(kind,i)*PickupMesh::Wardrobe::ArtScale(kind);
                        const auto spot=glm::vec3(art*glm::vec4(origin,1))+axis*.018f;
                        flashlights.push_back({spot,axis,i?0.f:1200.f,false,i!=0});
                    }
                }
            }
        }else{
            astronaut.AddVehicle(object.model,transform,float(object.condition.wear),float(object.condition.Health()),
                                 AstronautMesh::Style::Man,nullptr,object.HasWheels()?&object.wheels:nullptr);
            if(Fleet::Game(object.model) && !object.condition.Destroyed() && owner<Multiplayer::MaxPlayers &&
               (object.cabinProp?slot==cargoSlot:slot<cargoSlot)){
                const auto source=object.cabinProp?Multiplayer::deckGameBase+owner:
                    Multiplayer::surfaceGameBase+Multiplayer::ShipId(owner,slot);
                // GameFurniture turns the complete stationary model through 180 degrees.
                QueueGame(source,Fleet::GameIndex(object.model),object.cabinProp?object.deckSerial:0,
                          glm::scale(transform,glm::vec3(-1,1,-1)));
            }
        }
        if(carried){
            auto mount=Fleet::Get(object.model).companionMount;
            if(Hybrid::Human(carried))mount.y+=.036f;
            astronaut.AddCompanion(carried,glm::translate(transform,mount));
        }
        if(&object!=&surfaceVehicles[cargoSlot] || !Fleet::Portable(object.model))return;
        // Use the same camera-relative pose as the mesh, including the chase boom.
        const auto point=glm::lookAt(glm::vec3(0),cameraFront,cameraUp)*transform*glm::vec4(0,object.half.y,0,1);
        int w,h;
        glfwGetWindowSize(window,&w,&h);
        w-=scenePanel.Width();
        if(point.z>=-.01f || w<=0 || h<=0)return;
        const float focal=.5f/std::tan(glm::radians(.5f*fieldOfView));
        const auto uv=.5f+glm::vec2(point.x*h/w,-point.y)*(focal/-point.z);
        if(uv.x>=0 && uv.x<=1 && uv.y>=0 && uv.y<=1)pickupUV=uv;
    };
    const unsigned localOwner=session.Active()?session.Self():0;
    for(unsigned slot=0;slot<surfaceStride;++slot)draw(surfaceVehicles[slot],localOwner,slot);
    for(unsigned i=0;i<remoteVehicles.size();++i)draw(remoteVehicles[i],i/surfaceStride,i%surfaceStride);
    VisitPlaced(draw); // Stored props do not own a live game key.
}

void WindowManager::ExitVehicle(){
    if(!driving)return;
    EndPilotLook();
    pilotLook={};
    const unsigned target=vehicleControls.target,slot=vehicleControls.slot;
    auto& car=drivingRemote?remoteVehicles[target*surfaceStride+slot]:surfaceVehicles[slot];
    const bool child=vehicleControls.keys==ChildSeat;
    if(!drivingRemote)(child?car.passenger:car.driver)=vacant;
    driving=drivingRemote=false;
    vehicleControls={};
    if(car.model>=0 && car.system==(inStarSystem?activeSystemTarget:0) && ValidShipBody(car.body) &&
       car.body!=WormholeTransit::MouthBody && !OrbitalBody(car.body)){
        auto landing=car.position+car.axes[0]*(child?-1.:1.)*(car.half.x+1.25)+car.axes[1]*.9;
        for(const auto& ship:WorldShips()){
            if(!CargoVehicles::Nearby(ship,car.system,car.body,car.position))continue;
            const auto local=CargoVehicles::Local(ship,car.position);
            if(!CargoDeck::Inside(local) && !(ship.GateReady() && CargoDeck::OnRamp(local)))continue;
            // Try both doors, then the rear and nose. Never put a driver
            // over a rail or inside a vehicle in the neighbouring bay.
            for(int i:{1,-1,2,-2}){
                const int axis=std::abs(i)==1?0:2;
                const auto point=car.position+car.axes[axis]*((i>0?1.:-1.)*(car.half[axis]+1.1));
                auto p=CargoVehicles::Local(ship,point);
                if(!CargoDeck::Inside(p,.5) && !(ship.GateReady() && CargoDeck::OnRamp(p)))continue;
                p.y=CargoDeck::Level(p)+.9;
                const auto exit=ship.position+glm::dmat3(ship.axes)*p;
                auto blocked=[&](const ParkedVehicle& other){
                    return &car!=&other && VehicleHere(other,car.body) && VehicleRange(other,exit)<.6;
                };
                if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),blocked) ||
                   std::any_of(remoteVehicles.begin(),remoteVehicles.end(),blocked))continue;
                landing=exit;
                break;
            }
            break;
        }
        LandSuit(car.body,landing,astronaut.firstPerson);
    }
    else if(!visionProfile){ApplyVisionProfile(priorLens);fieldOfView=priorField;}
    UpdatePlaybackControls();
    sceneCacheValid=false;
}

void WindowManager::UseInventory(int slot){
    if(MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    if(!CanHandleEquipment()){ShowStatusToast("Leave your seat or recover to change gear");return;}
    auto& item=surfaceVehicles[cargoSlot];
    auto& slots=astronaut.inventory;
    int hand=item.held?item.model:-1;
    if(SharedProp::IsId(hand)){
        ShowStatusToast("Imported props cannot be stowed   Hold F to place or drop");return;
    }
    if(slot<0){
        if(hand<0){ShowStatusToast("Hold F to pick up an item first");return;}
        slot=backpack.Available(slots,hand);
        if(slot<0){ShowStatusToast("No free space   I   Choose an item to swap");return;}
    }
    SuitBackpack::Entry held{hand,item.held?item.modMask:GearMods::Set{}};
    if(!backpack.Exchange(slots,astronaut.wornMods,slot,held)){
        ShowStatusToast(item.held?"Choose a compatible mount or backpack slot":"Empty slot");return;
    }
    if(!item.held)StoreProp();
    hand=held.model;
    EquipPickup(hand,held.mods);
    if(hand>=0){
        if(pilot.Active() || fallingSuit.Active() || PickupMesh::Provision(hand)){
            ShowStatusToast(std::string(Fleet::models[hand].label)+"   Hold F for actions");return;
        }
        ShowStatusToast(std::string(Fleet::models[hand].label)+(hand==GearMods::butterfly?"   N skins   Left click animate":PickupMesh::Melee(hand)?"   Left click animate":PickupView::Supported(hand)?"   Left click animate   RMB aim   N attachments":"")+"   Q stow   E drop");
    }else{
        const auto where=SuitBackpack::Pocket(slot)?"Backpack":SuitInventory::labels[slot];
        ShowStatusToast(std::string(where)+"   "+Fleet::models[backpack.Item(slots,slot)].label);
    }
}

void WindowManager::EquipPickup(int model,GearMods::Set mods){
    auto& item=surfaceVehicles[cargoSlot];
    astronaut.pickupView={};
    item={};
    pickupUV=glm::vec2(-1);
    if(model<0)return;
    const int body=pilot.Active()?pilot.body:fallingSuit.Active()?fallingSuit.body:
        inStarSystem?starSystem.LandingBody():landedPlanet;
    item.model=model;item.system=inStarSystem?activeSystemTarget:0;item.body=body;
    item.modMask=mods;
    item.seed=inStarSystem && body>=0 && body<int(starSystem.Planets().size())?starSystem.Planets()[body].seed:0;
    const auto origin=pilot.Active()?pilot.position:fallingSuit.Active()?fallingSuit.position:SuitInteractionPoint();
    item.Spawn(model,origin,glm::dmat3(1),glm::dvec3(Fleet::models[model].halfSize));
    item.held=true;
}

glm::dvec3 WindowManager::SuitInteractionPoint() const{
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
    // The landing anchor is the free-camera reference, several metres above
    // the ground. Measure reach at the suit, including slopes and jumps.
    const double radius=(inStarSystem?starSystem.Planets()[body].radiusEarth:
        InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    return anchor.direction*((inStarSystem?radius:double(float(radius)))*Astronomy::metresPerAu+astronaut.Height());
}

const WindowManager::ParkedVehicle* WindowManager::InsideChangingPod() const{
    if(!astronaut.active || eva.active || driving || RescueBusy() || astronaut.Recovering() ||
       (inStarSystem?!starSystem.IsLanded():!landed))return nullptr;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto p=SuitInteractionPoint();
    auto inside=[&](const ParkedVehicle& obj){
        return obj.model==Fleet::changingPod && VehicleHere(obj,body) && !obj.condition.Broken() &&
            Fleet::InsidePod(glm::transpose(obj.axes)*(p-obj.position));
    };
    for(const auto& obj:surfaceVehicles)if(inside(obj))return &obj;
    for(const auto& obj:remoteVehicles)if(inside(obj))return &obj;
    for(const auto& obj:placedProps)if(inside(obj))return &obj;
    for(const auto& page:peerProps)for(const auto& obj:page.objects)if(inside(obj))return &obj;
    return nullptr;
}

bool WindowManager::PodKey(int key){
    if(podChoice<0 && key!=GLFW_KEY_E)return false;
    if(!InsideChangingPod()){podChoice=-1;return false;}
    using Style=AstronautMesh::Style;
    constexpr int count=int(Style::Count);
    if(podChoice<0){
        podChoice=int(astronaut.style);
        podHaircut=astronaut.Haircut(podChoice);
    }
    else if(key==GLFW_KEY_ESCAPE){
        podChoice=-1;
        ShowStatusToast("Suit unchanged");
        return true;
    }else if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER || key==GLFW_KEY_E){
        astronaut.style=Style(podChoice);
        SyncSuitEquipment();
        const bool saved=podChoice>=2 || ApplyHaircut(podChoice,podHaircut);
        ShowStatusToast(std::string("Equipped   ")+AstronautMesh::styles[podChoice]+
                        (saved?"":"   Hair saved for this session only"));
        podChoice=-1;
        sceneCacheValid=false;
        return true;
    }else if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT){
        podChoice=(podChoice+count+(key==GLFW_KEY_LEFT?-1:1))%count;
        podHaircut=astronaut.Haircut(podChoice);
    }else if(podChoice<2 && (key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)){
        podHaircut=(podHaircut+(key==GLFW_KEY_UP?CrewStyles::Count-1:1))%CrewStyles::Count;
    }else return key==GLFW_KEY_F || key==GLFW_KEY_V || key==1488;
    sceneCacheValid=false;
    const auto hair=podChoice<2?std::string("     Up / Down   ")+CrewStyles::names[podChoice][podHaircut]:"";
    ShowStatusToast(std::string("Left / Right   ")+AstronautMesh::styles[podChoice]+hair+"     E equip     Esc cancel");
    speedToastUntil=glfwGetTime()+12.;
    return true;
}

bool WindowManager::CanHandleEquipment()const{
    if(eva.active || driving || RescueBusy() || astronaut.Recovering() ||
       (astronaut.active && inStarSystem && starSystem.HoldingAnimal()))return false;
    if(pilot.Active())return RescueDeck() && !cabin.inPortLift && !pilot.passage.Active() && cabin.seatTime<=0;
    if(fallingSuit.Active())return !fallingSuit.downed && !concourse.InTransit() &&
        concourse.fixture<0 && ValidShipBody(fallingSuit.body);
    return astronaut.active && (inStarSystem?starSystem.IsLanded():landed);
}

// Score only this player's props. Use the actual support frame for reach and
// visibility, even before the prop has been rendered or promoted from storage.
double WindowManager::ItemReachScore(const ParkedVehicle& item,bool aimed){
    if(!Fleet::Portable(item.model) || item.fixed || item.condition.Destroyed() || item.driver!=vacant)return -1;
    if(item.held)return 0;
    const bool hub=concourse.Inside(),deck=pilot.Active() || hub;
    const bool ring=deck && !hub && cabin.ring.aboard;
    const bool outside=fallingSuit.Active() && !hub;
    using V=glm::dvec3;
    V point,look;
    if(deck){
        if((!item.cabinProp && !item.deck.Active()) || item.deck.owner!=PropDeck() ||
           item.deck.generation!=session.ShipGeneration(PropDeck()) || CabinPropBlock(item.model))return -1;
        point=hub?fallingSuit.boots.pelvis:V(ring?glm::transpose(cabin.ring.drive.Rotation())*cabin.Pelvis():cabin.Pelvis());
        const auto frame=hub?fallingSuit.boots.view:ring?shipAxes*cabin.ring.drive.Rotation():shipAxes;
        look=glm::transpose(glm::dmat3(frame))*V(cameraFront);
    }else if(outside){
        if(item.cabinProp || item.body!=fallingSuit.body || item.system!=(inStarSystem?activeSystemTarget:0) ||
           (!item.drifting && !VehicleHere(item,item.body)))return -1;
        point=fallingSuit.position;
        look=glm::transpose(ShipFrame(item.body,simulationTime))*V(cameraFront);
    }else{
        if(!VehicleHere(item,inStarSystem?starSystem.LandingBody():landedPlanet))return -1;
        point=SuitInteractionPoint();
        look=V(glm::transpose(LandingFrame())*cameraFront);
    }
    const auto& axes=deck?item.deck.axes:item.axes;
    const auto& position=deck?item.deck.position:item.position;
    const V centre=position+axes[1]*item.half.y;
    const V delta=centre-point;
    const auto range=glm::length(glm::max(glm::abs(glm::transpose(axes)*delta)-item.half,V(0)));
    if(range>2.25)return -1;
    const double distance=glm::length(delta);
    const double facing=glm::dot(look,delta)/std::max(.001,distance);
    if(aimed && facing<.70)return -1;
    if(hub){
        const auto start=HubDeck::Flat(point),end=HubDeck::Flat(centre);
        if(glm::distance(HubDeck::Walk(start,end-start),end)>.01 ||
           glm::distance(HubRooms::Walk(start,end-start),end)>.01)return -1;
    }else if(deck){
        if(!CabinProps::Contained(cabin,position,axes,item.half))return -1;
        for(double d=.1;d<distance;d+=.1){
            const auto p=point+delta*(d/distance);
            if(ring){
                const auto address=RingDeck::Address(glm::vec3(p));
                if(!RingDeck::Clear(address.x,address.y,.04f))return -1;
            }else if(!CabinProps::Clear(cabin,{p.x,p.z}))return -1;
        }
    }else{
        const V target=outside?centre:centre+glm::normalize(point)*(SurfaceCollision::cameraRadius+.12);
        if(SuitCameraFraction(item.body,point,target-point,true,&item)<.99)return -1;
    }
    return range+4.*(1.-std::clamp(facing,-1.,1.));
}

bool WindowManager::CanReachItem(){
    return CanHandleEquipment() && ItemReachScore(surfaceVehicles[cargoSlot],false)>=0;
}

// An F hold may begin before the target comes into reach. Only acquire a
// menu here. Boarding, pickup and driving need a click or a separate tap.
void WindowManager::ScanInteractions(double now){
    auto& scan=contextSearch;
    if(!scan.held)return;
    const bool deck=concourse.Inside() || RescueDeck();
    const bool outside=fallingSuit.Active() && !fallingSuit.downed && !concourse.Inside();
    if((!astronaut.active && !outside && !deck) || eva.active || driving || EditingText() ||
       placement.Active() || engineMenu.Open() || zoomDragging || mainMenu.Visible()){
        EndShipFocus();
        return;
    }
    if(now<scan.next)return;
    scan.next=now+.09;
    const bool nearby=now-scan.started>=.30;
    const bool pad=!deck && nearby && surfacePad.ship<Multiplayer::MaxShips;
    if(shipFocus){
        bool valid=true;
        if(surfacePad.focused)valid=surfacePad.ship<Multiplayer::MaxShips;
        else if(reader.focus<Multiplayer::MaxShips)
            valid=NearbyReader()==reader.focus && !ShipAllowed(reader.focus);
        else if(itemFocus)valid=CanReachItem() && !(pad && surfaceVehicles[cargoSlot].held);
        else if(vehicleFocus.model>=0)valid=vehicleFocus==FindVehicle();
        else if(companionPanel.open)valid=CompanionInReach();
        else if(rescue.target<Multiplayer::MaxPlayers)
            valid=rescue.target==RescueTarget() || rescue.target==RescueTarget(true);
        else if(socialPanel.open && socialPanel.state.status==Multiplayer::SocialStatus::None){
            Multiplayer::Pose peer;
            glm::dvec3 delta;
            valid=SocialPeer(socialPanel.target,peer,delta);
        }
        else if(deck && !scan.preferCompanion && !interactionClicked && !interactionChoice.scrolled &&
                interactionChoice.selected<0 && NearbyGame()<0 && BeginItemFocus(nearby))return;
        if(valid)return;
        // A carried item is always in reach, but it must not hide a hull panel.
        const auto panel=surfacePad;
        ClearInteractionTarget();
        if(pad)surfacePad=panel;
    }
    const auto acquire=[&]{
        if(deck){
            if(!concourse.Inside() && RescueInput(GLFW_KEY_F,0))return;
            if(!scan.preferCompanion && !surfaceVehicles[cargoSlot].held && BeginItemFocus())return;
            if(NearbyGame()>=0){BeginShipFocus();return;}
            if(!concourse.Inside() && (BeginSocialFocus() ||
               ((companionMotion.loose || CarriedCompanion()) && BeginCompanionFocus(false))))return;
            BeginShipFocus();
            // Keep an available hatch, helm or station control under the cursor.
            if(!scan.preferCompanion && surfaceVehicles[cargoSlot].held &&
               ShipControls(false)==ShipAction::None)BeginItemFocus();
            return;
        }
        if(pad && (outside || surfaceVehicles[cargoSlot].held)){
            surfacePad.focused=true;
            BeginShipFocus();
            return;
        }
        if(outside){
            const auto id=NearbyReader();
            if(id<Multiplayer::MaxShips && !ShipAllowed(id) && (HasCrewCard() || nearby)){
                reader.focus=id;
                BeginShipFocus();
            }else BeginItemFocus(nearby);
            return;
        }
        if(scan.preferCompanion && BeginCompanionFocus(true))return;
        const auto rescueId=RescueTarget(nearby);
        if(rescueId<Multiplayer::MaxPlayers){
            rescue.target=rescueId;
            BeginShipFocus();
            ShowStatusToast(session.PlayerName(rescueId)+"   Click an action   Release F to cancel");
            return;
        }
        if(RescueBusy() || astronaut.Recovering())return;
        if(!surfaceVehicles[cargoSlot].held && BeginItemFocus())return;
        if(NearbyGame()>=0){BeginShipFocus();return;}
        const auto ship=NearbyReader();
        if(ship<Multiplayer::MaxShips && !ShipAllowed(ship) && (HasCrewCard() || nearby)){
            reader.focus=ship;BeginShipFocus();return;
        }
        if(BeginSocialFocus())return;
        if(companionMotion.loose && BeginCompanionFocus(false))return;
        if(surfaceVehicles[cargoSlot].held && BeginItemFocus())return;
        SelectPlacedProp();
        bool occupied=false;
        const auto target=FindVehicle(false,&occupied);
        // Tap F still boards. Holding F frees the cursor for a pad click
        // only after aimed player, gear and vehicle interactions had priority.
        if(pad && !target.aimed){
            surfacePad.focused=true;
            BeginShipFocus();
            return;
        }
        if(nearby && !target.aimed && BeginSocialFocus(true))return;
        if(!starSystem.HoldingAnimal() && target.model>=0 && (target.aimed || nearby)){
            if(Fleet::Portable(target.model)){
                // The previous frame may still show the temporary helmet
                // view. Trust the live reach and aim test for rapid F taps.
                if(BeginItemFocus(true))return;
            }else{
                vehicleFocus=target;
                BeginShipFocus();
                speedToastUntil=0;
                return;
            }
        }
        if(nearby && !occupied && BeginItemFocus(true))return;
        if(!occupied && CarriedCompanion())BeginCompanionFocus(false);
    };
    acquire();
    if(shipFocus)shipFocusStart=scan.started;
}

bool WindowManager::BeginItemFocus(bool nearby){
    if(zoomDragging || MarketLocked() || !CanHandleEquipment())return false;
    auto& hand=surfaceVehicles[cargoSlot];
    auto best=ItemReachScore(hand,!nearby);
    if(!hand.held){
        auto chosen=placedProps.end();
        for(auto it=placedProps.begin();it!=placedProps.end();++it){
            const auto score=ItemReachScore(*it,!nearby);
            if(score>=0 && (best<0 || score<best)){chosen=it;best=score;}
        }
        if(chosen!=placedProps.end()){
            std::swap(*chosen,hand);
            if(chosen->model<0)placedProps.erase(chosen);
            placedDirty=true;
            pickupUV=glm::vec2(-1);
        }
    }
    if(best<0)return false;
    BeginShipFocus();
    itemFocus=true;
    speedToastUntil=0;
    return true;
}

void WindowManager::UseItemControl(ShipAction action){
    if(action==ShipAction::None)return;
    if(MarketLocked()){ShowStatusToast("Wait for the pending sale");return;}
    if(!CanReachItem()){ShowStatusToast("Move closer to the item");return;}
    auto& item=surfaceVehicles[cargoSlot];
    if(action==ShipAction::ItemInventory){SetInventoryOpen(true);return;}
    if(action==ShipAction::ReadCatalogue){
        if(!PickupMesh::Catalogue(item.model))return;
        if(!item.held)UseItemControl(ShipAction::GrabItem);
        if(item.held)ReadCatalogue(true);
        return;
    }
    if(action==ShipAction::ConsumeItem){
        if(!PickupMesh::Provision(item.model))return;
        const auto kind=PickupMesh::Kind(item.model-PickupMesh::first);
        const auto label=Fleet::Get(item.model).label;
        const bool drink=PickupMesh::Drink(item.model);
        const bool medicine=PickupMesh::Medicine(item.model);
        if(!medicine && !CheckMouthAccess())return;
        const double alcohol=PickupMesh::AlcoholUnits(item.model);
        if((alcohol>0 || medicine) && unsigned(astronaut.style)>=2){
            ShowStatusToast(std::string(label)+" is for adult crew");return;
        }
        if(medicine){
            if(!PickupMesh::ApplyMedicine(condition,kind)){
                ShowStatusToast(std::string(label)+"   No effect, item kept");return;
            }
            activity.dirty=true;
            FitAppearance();
        }else{
            if(alcohol>0){
                if(!condition.Drink(alcohol))return;
                activity.dirty=true;
            }
            Consume(PickupMesh::Calories(kind));
        }
        item={};
        pickupUV=glm::vec2(-1);
        ShowStatusToast(std::string(medicine?"Used   ":drink?"Drank   ":"Ate   ")+label);
        return;
    }
    if(item.held && (action==ShipAction::PlaceItem || action==ShipAction::DropItem) &&
       (pilot.Active() || fallingSuit.Active())){
        const bool deck=pilot.Active() || concourse.Inside();
        SpawnPlacement target;
        target.id=item.model;
        target.fromHand=true;
        if(deck){
            if(const auto* reason=CabinPropBlock(item.model)){ShowStatusToast(reason);return;}
            target.hull=PropDeck();
            target.generation=session.ShipGeneration(target.hull);
        }else{
            target.orbital=true;
            target.system=inStarSystem?activeSystemTarget:0;
            target.body=fallingSuit.body;
        }
        if(action==ShipAction::PlaceItem){
            EndShipFocus();
            target.restoreMouse=mouseCaptured;
            placement=target;
            if(!mouseCaptured)SetMouseCaptured(true);
            ShowStatusToast(deck?"Aim at the deck   Click to place   Esc to cancel":"Aim into open space   Click to release   Esc to cancel");
        }else if(deck){
            if(FitCabinProp(target,false))SpawnCabinProp(target);
            else ShowStatusToast("No clear deck space   Still holding item");
        }else if(FitEvaProp(target))SpawnEvaProp(target);
        else ShowStatusToast("Blocked   Aim into open space");
        return;
    }
    if(action==ShipAction::PlaceItem && item.held){DeploySurfaceModel(item.model,true);return;}
    if(action==ShipAction::DropItem && item.held){
        astronaut.pickupView={};
        item.held=false;
        ShowStatusToast(std::string("Dropped ")+Fleet::Get(item.model).label);
        return;
    }
    if(action!=ShipAction::GrabItem && action!=ShipAction::StowItem)return;
    if(action==ShipAction::StowItem && SharedProp::IsId(item.model)){
        ShowStatusToast("Imported props cannot be stowed");return;
    }
    if(action==ShipAction::StowItem && backpack.Available(astronaut.inventory,item.model)<0){
        ShowStatusToast("No free space   I   Choose an item to swap");return;
    }
    if(!item.held){
        item.ReleaseDeck();
        item.cabinProp=item.drifting=false;
        item.velocity=item.angularVelocity={};
        item.grounded=false;
        item.held=true;
    }
    if(action==ShipAction::StowItem)UseInventory(-1);
    else if(PickupMesh::Catalogue(item.model))ShowStatusToast("Ship catalogue   Left click to read   Q to stow");
    else if(PickupMesh::Provision(item.model))ShowStatusToast(std::string(Fleet::Get(item.model).label)+
        (PickupMesh::Medicine(item.model)?"   Hold F to use":PickupMesh::Drink(item.model)?"   Hold F to drink":"   Hold F to eat")+"   I backpack");
    else if(pilot.Active() || fallingSuit.Active())ShowStatusToast(std::string(Fleet::Get(item.model).label)+"   Hold F for actions");
    else if(SharedProp::IsId(item.model))ShowStatusToast(std::string(Fleet::Get(item.model).label)+"   E drop   Hold F to place");
    else ShowStatusToast(std::string(Fleet::models[item.model].label)+(item.model==GearMods::butterfly?"   N skins   Left click animate":PickupMesh::Melee(item.model)?"   Left click animate":PickupView::Supported(item.model)?"   Left click animate   RMB aim   N attachments":"")+"   Q stow   I inventory   E drop");
}

WindowManager::VehicleTarget WindowManager::FindVehicle(bool childSeat,bool* occupiedAim){
    VehicleTarget best;
    if(!astronaut.active || eva.active || driving || RescueBusy() || astronaut.Recovering() ||
       (inStarSystem?!starSystem.IsLanded():!landed))return best;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto point=SuitInteractionPoint();
    const auto up=glm::normalize(point);
    const glm::dvec3 look(glm::transpose(LandingFrame())*cameraFront);
    const auto forward=look-up*glm::dot(look,up);
    double bestScore=0;
    auto consider=[&](const ParkedVehicle& object,unsigned owner,unsigned slot){
        if(!VehicleHere(object,body) || object.held || object.fixed || object.model==Fleet::changingPod)return;
        if(childSeat){
            if(!VehicleSeats::HasChildSeat(object.model) || object.passenger!=vacant)return;
        }else if(object.driver!=vacant && !occupiedAim)return;
        const bool pickup=Fleet::Portable(object.model);
        if(pickup && owner!=session.Self())return; // Inventory is local to each suit.
        if(slot!=cargoSlot && object.condition.Broken())return;
        const auto offset=VehicleOffset(object,point);
        const double range=glm::length(offset);
        if(range>2.75)return;
        // Rank the side facing the suit, so aiming at the end of a long
        // rover works even when its centre is well outside arm's reach.
        const auto flat=offset-up*glm::dot(offset,up);
        const double scale=glm::length(flat)*glm::length(forward);
        const double facing=scale>.001?glm::dot(forward,flat)/scale:glm::dot(look,offset)/std::max(.001,range);
        const bool aimed=facing>.7;
        if(!childSeat && object.driver!=vacant){
            // An occupied seat is still what F is aimed at. Do not let the
            // fallback carrier menu consume the click for this vehicle.
            if(aimed && occupiedAim)*occupiedAim=true;
            return;
        }
        const double score=range+3.*(1.-facing);
        if(best.aimed && !aimed)return;
        if(best.model>=0 && aimed==best.aimed && score>=bestScore)return;
        if(pickup){
            if(!CanReachItem())return;
        }else if(SuitCameraFraction(body,point,offset,true,&object)<.99)return;
        best={owner,slot,object.model,aimed};
        bestScore=score;
    };
    for(unsigned i=0;i<surfaceStride;++i)consider(surfaceVehicles[i],session.Self(),i);
    for(unsigned i=0;i<remoteVehicles.size();++i)consider(remoteVehicles[i],i/surfaceStride,i%surfaceStride);
    return best;
}

bool WindowManager::InteractVehicle(bool childSeat){
    if(!childSeat)SelectPlacedProp();
    if(driving){ExitVehicle();return true;}
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed))return false;
    if(surfaceVehicles[cargoSlot].held){
        UseItemControl(ShipAction::DropItem);
        return true;
    }
    if(starSystem.HoldingAnimal())return AnimalInteraction(0);
    const auto target=FindVehicle(childSeat);
    if(childSeat){
        if(target.model>=0)UseVehicle(target,true);
        else ShowStatusToast("No free baby seat nearby   Meridian / Pioneer / Atlas");
        return true;
    }
    if(!target.aimed){
        if(AnimalInteraction(0))return true;
        if(BoardNearby(true))return true;
        if(target.model<0)return false;
    }
    UseVehicle(target);
    return true;
}

void WindowManager::FinishVehicleFocus(bool activate){
    const auto target=vehicleFocus;
    EndShipFocus();
    if(!activate)return;
    if(target!=FindVehicle()){ShowStatusToast("Target no longer available");return;}
    UseVehicle(target);
}

void WindowManager::UseVehicle(VehicleTarget target,bool childSeat){
    if(!Fleet::Known(target.model) || Fleet::Fixed(target.model))return;
    const bool prop=target.slot==cargoSlot;
    if(Fleet::Portable(target.model)){
        UseItemControl(ShipAction::GrabItem);
    }else if(prop && target.owner==session.Self()){
        PushObject(surfaceVehicles[cargoSlot],SuitInteractionPoint());
        ShowStatusToast("Cargo pushed");
    }else{
        vehicleControls.target=static_cast<std::uint8_t>(target.owner);
        vehicleControls.slot=static_cast<std::uint8_t>(target.slot);
        vehicleControls.keys=static_cast<std::uint8_t>(prop?PushCargo:childSeat?ChildSeat:0);
        vehicleActionUntil=glfwGetTime()+(prop?.2:1.4);
        if(!prop)ShowStatusToast(childSeat?"Requesting baby seat":"Requesting driver seat");
    }
}

void WindowManager::UpdateVehicles(float dt){
    const double now=glfwGetTime();
    if(!placedProps.empty() && now>=nextTableCheck){
        nextTableCheck=now+.25;
        SelectPlacedTable();
    }
    SyncPlacedProps(now);
    const auto self=session.Self();
    auto& item=surfaceVehicles[cargoSlot];
    const bool child=vehicleControls.keys==ChildSeat;
    if(item.held && !pilot.Active() && !fallingSuit.Active() &&
       (!astronaut.active || eva.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       RescueBusy() || !VehicleHere(item,inStarSystem?starSystem.LandingBody():landedPlanet)))
        item.held=false;
    if(podChoice<0 && placedProps.empty() && !session.Active() && !driving && !vehicleActionUntil &&
       std::none_of(surfaceVehicles.begin(),surfaceVehicles.end(),[](const auto& v){return v.model>=0;}) &&
       std::none_of(remoteVehicles.begin(),remoteVehicles.end(),[](const auto& v){return v.model>=0;}))return;
    const auto ships=WorldShips();
    const auto visitors=WorldVisitors(ships);
    std::array<const Multiplayer::Pose*,vacant> peers{};
    for(const auto& v:visitors)if(v.id<vacant && v.pose.mode!=Multiplayer::Pose::Ship)peers[v.id]=&v.pose;
    // The pod belongs to the driver. Only the vehicle's transform comes from its owner.
    for(unsigned i=0;i<vacant;++i)driverCompanions[i]=peers[i] && peers[i]->mode==Multiplayer::Pose::Camera
        ?peers[i]->companion:0;
    for(unsigned i=0;i<vacant;++i){
        const auto* p=peers[i];
        auto& driver=remoteDrivers[i];
        driver={};
        if(p){driver.haircut=p->haircut;driver.look=p->look;}
        if(p && p->mode==Multiplayer::Pose::Suit)driver.style=AstronautMesh::Style(p->style);
        if(!p || p->mode!=Multiplayer::Pose::Camera || p->controls.target>=vacant)continue;
        driver.inventory=p->inventory;
        driver.outfit=p->outfit;
        driver.visorRaised=p->visorRaised;
        driver.wornMods=p->prop.wornMods;
        driver.style=AstronautMesh::Style(p->style);
        if(glm::all(glm::lessThanEqual(glm::abs(p->crew),glm::vec3(1))) && std::abs(p->crew.y)>=.5f &&
           (p->crew.x>=0 || glm::all(glm::lessThanEqual(glm::abs(p->radial),glm::vec3(8))))){
            driver.motion=p->crew;
            if(p->crew.x<0)driver.origin=p->radial;
        }
    }
    for(unsigned owner=0;owner<vacant;++owner){
        const auto* peer=peers[owner];
        // A hidden avatar (menus or another scene) still owns its vehicles.
        const auto* fleet=session.Active() && owner!=self?&session.Vehicles(owner):nullptr;
        for(unsigned slot=0;slot<surfaceStride;++slot){
            auto& object=remoteVehicles[owner*surfaceStride+slot];
            const auto* packet=slot==cargoSlot?(peer?&peer->prop:owner!=self?session.DeckProp(owner):nullptr)
                                              :(fleet?&(*fleet)[slot]:nullptr);
            const auto hull=packet && slot==cargoSlot?packet->DeckShip():Multiplayer::MaxShips;
            const bool onboard=hull<Multiplayer::MaxShips && packet->seed && packet->seed==session.ShipGeneration(hull);
            const bool valid=packet && Fleet::Known(packet->model) && packet->health>0 &&
                (Fleet::Get(packet->model).kind==Fleet::Kind::Prop || ((onboard || packet->Drifting()) && Fleet::Game(packet->model)))==(slot==cargoSlot) &&
                (slot!=cargoSlot || onboard || packet->Drifting() || packet->driver==vacant || (packet->driver==owner && Fleet::Portable(packet->model)));
            if(driving && drivingRemote && vehicleControls.target==owner && vehicleControls.slot==slot &&
               (!valid || (child?packet->childSeat!=self+1:packet->driver!=self) ||
                packet->system!=object.system || packet->body!=object.body ||
                packet->model!=object.model))ExitVehicle();
            if(!valid){
                if(object.model>=0)object={};
                continue;
            }
            object.model=packet->model;
            object.system=packet->system;object.body=packet->body;object.seed=packet->seed;
            object.cabinProp=onboard;
            object.drifting=packet->Drifting();
            object.driver=onboard || object.drifting?vacant:packet->driver;
            object.modMask=GearMods::Normalize(packet->model,packet->modMask);
            object.passenger=packet->childSeat?packet->childSeat-1:vacant;
            object.held=Fleet::Portable(object.model) && packet->driver==owner;
            object.propMotion=object.held && slot==cargoSlot && peer?float(peer->propMotion)/255.f:0.f;
            SpawnObject(object,object.model,packet->position,glm::dmat3(packet->axes));
            if(onboard){
                object.fixed=false;
                object.deck={hull,packet->seed,packet->position,glm::dmat3(packet->axes)};
                object.deckSerial=packet->DeckSerial();
                object.deck.motion.velocity=packet->velocity;
            }else if(!object.fixed)object.velocity=packet->velocity;
            if(object.HasWheels() && slot!=cargoSlot)object.wheels=(*fleet)[slot].wheels;
            object.condition.Restore(packet->health,packet->wear);
        }
    }
    // A remotely owned station may have disappeared in this very snapshot.
    if(podChoice>=0 && !InsideChangingPod()){
        podChoice=-1;
        speedToastUntil=now;
    }
    // Drivers send only their input. The spawner grants each seat
    // and continues to own physics, damage and the replicated transform.
    std::array<unsigned,surfaceStride> keys{};
    for(unsigned slot=0;slot<cargoSlot;++slot){
        auto& car=surfaceVehicles[slot];
        if(car.passenger<vacant){
            const auto* guest=peers[car.passenger];
            const bool staying=car.passenger==self?driving && !drivingRemote && child && vehicleControls.slot==slot:
                guest && guest->controls.target==self && guest->controls.slot==slot &&
                guest->controls.keys==ChildSeat && guest->system==car.system &&
                AstronautMesh::Scale(AstronautMesh::Style(guest->style))<1.f;
            if(!staying || !VehicleSeats::HasChildSeat(car.model))car.passenger=vacant;
        }
        if(car.driver==vacant)continue;
        if(car.driver==self){
            if(!driving || drivingRemote || child || vehicleControls.slot!=slot)car.driver=vacant;
            continue;
        }
        const auto* driver=peers[car.driver];
        if(!driver || driver->controls.target!=self || driver->controls.slot!=slot ||
           driver->controls.keys&PushCargo || driver->system!=car.system || !VehicleHere(car,car.body))
            car.driver=vacant;
        else keys[slot]=driver->controls.keys;
    }
    if(self<vacant)for(unsigned i=0;i<vacant;++i){
        const auto* p=peers[i];
        if(!p || p->controls.target!=self || p->mode!=Multiplayer::Pose::Suit || p->walking || p->ragdoll ||
           session.PassengerOf(i)!=vacant)continue;
        const bool seat=p->controls.keys==ChildSeat;
        const bool push=!seat && (p->controls.keys&PushCargo)!=0;
        const auto slot=p->controls.slot;
        if(slot>cargoSlot || push!=(slot==cargoSlot))continue;
        auto& object=surfaceVehicles[slot];
        const auto from=p->position*Astronomy::metresPerAu;
        if(!VehicleHere(object,p->body) || p->system!=object.system || VehicleRange(object,from)>3.5)continue;
        if(object.model==Fleet::changingPod || object.fixed || (push && Fleet::Portable(object.model)))continue;
        if(seat){
            if(VehicleSeats::HasChildSeat(object.model) && object.passenger==vacant && !object.condition.Broken() && AstronautMesh::Scale(AstronautMesh::Style(p->style))<1.f &&
               object.driver!=i)object.passenger=i;
        }else if(push){
            if(now>=pushedAt[i]){PushObject(object,from);pushedAt[i]=now+.5;}
        }else if(object.driver==vacant && !object.condition.Broken())object.driver=i;
    }

    const unsigned target=vehicleControls.target,slot=vehicleControls.slot;
    const bool local=target==self || target==vacant;
    auto& selected=local?surfaceVehicles[slot]:remoteVehicles[target*surfaceStride+slot];
    const unsigned driver=child?selected.passenger:selected.driver;
    if(driving && (!VehicleHere(selected,selected.body) || driver!=self || selected.condition.Broken())){
        ExitVehicle();
        ShowStatusToast(child?"Baby seat released":"Driver seat released");
    }else if(!driving && vehicleActionUntil>0){
        const bool push=!child && (vehicleControls.keys&PushCargo)!=0;
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        if(now>vehicleActionUntil || !astronaut.active || eva.active || astronaut.Ragdoll() ||
           astronaut.Recovering() || RescueBusy() || (inStarSystem?!starSystem.IsLanded():!landed) ||
             !VehicleHere(selected,body) || VehicleRange(selected,SuitInteractionPoint())>2.75 ||
             (child && (!VehicleSeats::HasChildSeat(selected.model) || AstronautMesh::Scale(astronaut.style)>=1.f)) ||
           (!push && (selected.condition.Broken() || (driver!=vacant && driver!=self)))){
            if(!push && astronaut.active)ShowStatusToast(child?"Baby seat unavailable":"Driver seat unavailable");
            vehicleActionUntil=0;vehicleControls={};
        }else if(!push && (local?driver==vacant:driver==self)){
            riderOrigin=glm::vec3(glm::transpose(selected.axes)*(SuitInteractionPoint()-selected.position));
            const float side=riderOrigin.x<0?-1.f:1.f;
            riderMotion={child?1.f:-1.f,side,0.f};
            LeaveAstronaut();
            priorLens=visionProfile;priorField=fieldOfView;
            ApplyVisionProfile(0);fieldOfView=66;
            starSystem.ReleaseCamera();
            landed=followSelected=followSpacecraft=followPlanet=observerGravity=false;
            vehicleControls.target=static_cast<std::uint8_t>(target);
            vehicleControls.slot=static_cast<std::uint8_t>(slot);
            if(child)vehicleControls.keys=ChildSeat;
            if(local)(child?selected.passenger:selected.driver)=self;
            drivingRemote=!local;
            driving=true;vehicleActionUntil=0;nextVehicleStatus=0;
            UpdatePlaybackControls();
        }
    }
    if(driving && !selected.deck.Active()){
        const int body=selected.body;
        const double datum=(inStarSystem?starSystem.Planets()[body].radiusEarth:InterstellarWorlds::Get(body).radiusEarth)
            *Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        PrepareExcavations({selected.system,body},glm::normalize(selected.position),datum,glm::length(selected.position)-datum);
    }
    if(driving && !child){
        const auto held=[&](int key){return isFocused && !EditingText() && !engineMenu.Open() &&
                                                   engineMenu.bindings.Get(window,key)==GLFW_PRESS;};
        vehicleControls.keys=static_cast<std::uint8_t>((held(GLFW_KEY_D)?DriveRight:0) |
            (held(GLFW_KEY_A)?DriveLeft:0) | (held(GLFW_KEY_W)?DriveAhead:0) |
            (held(GLFW_KEY_S)?DriveBack:0) | (held(GLFW_KEY_SPACE)?DriveBrake:0));
        if(selected.model<VehicleSeats::count || Formula::Car(selected.model)){
            const auto velocity=selected.deck.Active()?selected.deck.motion.velocity:selected.velocity;
            const bool grounded=drivingRemote?std::abs(glm::dot(velocity,selected.axes[1]))<.25:selected.grounded;
            VehicleRider::Advance(riderMotion,dt,float(glm::length(velocity)),grounded,selected.model,riderOrigin);
            if(riderMotion.x<1.f)vehicleControls.keys=DriveBrake;
        }
        const float turn=float(bool(vehicleControls.keys&DriveRight))-float(bool(vehicleControls.keys&DriveLeft));
        riderMotion.z=glm::mix(riderMotion.z,turn,1.f-std::exp(-7.f*glm::max(0.f,dt)));
        if(local)keys[slot]=vehicleControls.keys;
    }

    std::array<glm::dvec3,Multiplayer::MaxShips> shipVelocities{};
    for(const auto& ship:ships)if(ship.owner<shipVelocities.size())shipVelocities[ship.owner]=ship.velocity;
    auto advance=[&](ParkedVehicle& object,unsigned controls,WheelTerrain& terrain,bool archived=false){
        const int body=object.body;
        if(object.held || object.fixed || !VehicleHere(object,body))return;
        const bool occupied=object.driver!=vacant || (driving && !child && local && &selected==&object);
        if(object.deck.Active()){
            if(!occupied)return;
            object.ReleaseDeck();
        }
        const auto frame=ShipFrame(body,simulationTime);
        const auto gravity=[](const auto& p){return 9.80665*p.massEarth/(p.radiusEarth*p.radiusEarth);};
        const double g=inStarSystem?gravity(starSystem.Planets()[body]):gravity(InterstellarWorlds::Get(body));
        const glm::dvec2 input(int(bool(controls&DriveRight))-int(bool(controls&DriveLeft)),
                               int(bool(controls&DriveAhead))-int(bool(controls&DriveBack)));
        const auto start=object.position;
        std::vector<const Multiplayer::ShipState*> carriers;
        for(const auto& s:ships)if(CargoVehicles::Nearby(s,object.system,body,start))carriers.push_back(&s);
        const double radius=glm::length(start);
        const double datum=(inStarSystem?starSystem.Planets()[body].radiusEarth:
            InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        const auto* rocks=object.HasWheels() && inStarSystem?
            starSystem.PrepareWheelRocks(body,terrain.rocks,start,object.velocity*double(dt)):nullptr;
        const bool prop=Fleet::Get(object.model).kind==Fleet::Kind::Prop;
        const auto& field=EarthExcavation::Local({object.system,body});
        const auto sampleRadius=[&](glm::dvec3 direction){
            return prop?PropFloorRadius(body,direction):FlightSurface(body,frame*direction);
        };
        if(Formula::Car(object.model)){
            object.airDensity=0.;
            if(inStarSystem){
                const auto& planet=starSystem.Planets()[body];
                if(planet.atmosphere)object.airDensity=planet.pressureBars>0?
                    std::clamp(planet.pressureBars,0.,2.):(planet.earthPoles?1.:0.);
            }
        }
        object.Advance(dt,g,input,(controls&DriveBrake)!=0 || !occupied,[&](glm::dvec3 direction){
            for(const auto* ship:carriers){
                double height;
                if(CargoDeck::Supported(*ship,direction*radius,height))return height;
            }
            // Keep the wheel cache independent of mutable terrain cuts.
            const double ground=!object.HasWheels()?sampleRadius(direction):
                rocks?datum+rocks->ContactHeight(direction,datum,&terrain.rocks):
                terrain.Sample(object.system,body,object.seed,direction,datum,sampleRadius);
            return prop || field.Volumes().empty()?ground:field.Floor(direction,ground,radius+.2);
        });
        for(const auto* ship:carriers)CargoVehicles::Walls(object,*ship);
        if(inStarSystem && glm::distance(start,object.position)>1.e-4){
            const auto delta=object.position-start;
            const auto radial=glm::normalize(start);
            const auto travel=delta-radial*glm::dot(delta,radial);
            SurfaceCollision walls(start+radial*std::min(.9,object.half.y),travel,object.half.x);
            starSystem.GatherSuitContacts(body,walls,false,true,&terrain.rocks);
            object.Constrain(object.position+(walls.SlideMetres()-travel));
        }
        // Resolve impulses against snapshots, changing only the owned body.
        const double travelled=glm::distance(start,object.position);
        const double reach=glm::length(object.half)+object.half.y+travelled;
        auto collide=[&](const ParkedVehicle& remote){
            if(remote.held || !VehicleHere(remote,body) ||
               glm::distance(object.position,remote.position)>reach+glm::length(remote.half)+remote.half.y)return;
            auto obstacle=static_cast<const VehiclePhysics::State&>(remote);
            object.Collide(obstacle);
        };
        for(const auto& remote:remoteVehicles)collide(remote);
        if(!archived)VisitPlaced(collide);
        for(const auto& v:visitors){
            const auto& p=v.pose;
            if(p.body!=body || p.system!=object.system)continue;
            const auto pos=p.position*Astronomy::metresPerAu;
            if(p.mode==Multiplayer::Pose::Suit && !p.walking){
                if(glm::distance(object.position,pos)>reach+1.1)continue;
                auto suit=BodyPhysics::Suit(pos,{});
                object.Collide(suit,glm::dmat3(p.axes),false,pos);
            }else if(p.mode==Multiplayer::Pose::Ship){
                if(std::any_of(carriers.begin(),carriers.end(),[&](const auto* s){
                    return s->owner==v.id && CargoDeck::Inside(CargoVehicles::Local(*s,object.position));
                }))continue;
                const auto velocity=v.id<shipVelocities.size()?shipVelocities[v.id]:glm::dvec3{};
                if(glm::distance(object.position,pos)>reach+9.+glm::length(velocity)*dt)continue;
                auto hull=BodyPhysics::Ship(pos,velocity,30000.);
                object.Collide(hull,glm::dmat3(p.axes),true,pos-velocity*double(dt));
            }
        }
    };
    for(unsigned i=0;i<surfaceStride;++i){
        if(surfaceVehicles[i].drifting)AdvanceEvaProp(surfaceVehicles[i],dt);
        else advance(surfaceVehicles[i],keys[i],wheelTerrain[i]);
    }
    // Resting objects stay asleep. Archived cargo has no driver or wheel
    // state, so moving items can share scratch space without N² pair tests.
    for(auto& prop:placedProps){
        if(prop.drifting){
            AdvanceEvaProp(prop,dt);
            placedDirty=true;
            continue;
        }
        if(prop.fixed || prop.cabinProp || prop.deck.Active() ||
           (glm::dot(prop.velocity,prop.velocity)<1.e-8 && glm::dot(prop.angularVelocity,prop.angularVelocity)<1.e-8))continue;
        const auto before=prop.position;
        advance(prop,0,wheelTerrain[cargoSlot],true);
        if(prop.position!=before)placedDirty=true;
    }
    // Each pair is evaluated once, with both bodies receiving its impulse.
    for(unsigned i=0;i<surfaceStride;++i){
        auto& car=surfaceVehicles[i];
        if(car.held || !VehicleHere(car,car.body))continue;
        for(unsigned j=i+1;j<surfaceStride;++j){
            auto& other=surfaceVehicles[j];
            if(!other.held && VehicleHere(other,car.body))car.Collide(other);
        }
        if(car.fixed || car.deck.Active() || car.driver!=vacant || (driving && local && &selected==&car))continue;
        for(const auto& ship:ships){
            if(!CargoVehicles::Nearby(ship,car.system,car.body,car.position))continue;
            if(CargoVehicles::Secure(car,ship,session.ShipGeneration(ship.owner)))break;
        }
    }

    if(driving){
        if(selected.condition.Broken()){
            ExitVehicle();ShowStatusToast("Vehicle disabled");
        }else{
            const int body=selected.body;
            const auto frame=ShipFrame(body,simulationTime);
            const auto centre=ShipCenter(body,simulationTime);
            const auto& axes=selected.axes;
            const double range=4.+selected.half.z*1.6,rise=selected.half.y+2.2;
            const auto anchor=selected.position+axes[1]*(selected.half.y+.5);
            auto chase=axes;
            if(pilotLook!=glm::vec2(0)){
                // Orbit the eye and its lead point together around the driver.
                // Limit the boom above the road and short of the overhead pole.
                const double slope=std::atan2(rise,range);
                const double tilt=glm::clamp(double(pilotLook.y),slope-glm::radians(80.),
                    slope+std::asin((selected.half.y+.25)/std::hypot(range,rise)));
                const auto turn=glm::rotate(glm::dmat4(1),double(pilotLook.x),glm::dvec3(0,1,0));
                chase*=glm::dmat3(glm::rotate(turn,-tilt,glm::dvec3(1,0,0)));
            }
            // Sweep from above the roof even when looking back at the front bumper.
            const auto pivot=anchor+axes[1]*selected.half.y;
            const auto boom=chase[1]*rise-chase[2]*range-axes[1]*selected.half.y;
            auto& eye=inStarSystem?starSystem.camera:cameraPos;
            const auto position=pivot+boom*SuitCameraFraction(body,pivot,boom);
            eye=centre+frame*position/Astronomy::metresPerAu;
            cameraUp=glm::vec3(frame*axes[1]);
            cameraFront=glm::normalize(glm::vec3(frame*(anchor+chase[2]*2.-position)));
            if(!pilotLooking)SyncCameraAngles(); // Sync resets the next mouse delta.
            sceneCacheValid=false;
            if(now>=nextVehicleStatus){
                nextVehicleStatus=now+.3;
                std::ostringstream status;
                status<<Fleet::models[selected.model].label<<"   "<<int(glm::length(selected.velocity)*3.6)
                      <<" km/h   Health "<<int(std::round(selected.condition.Health()*100))
                      <<"%   Wear "<<int(std::round(selected.condition.wear*100))
                      <<(child?"%   Baby seat":riderMotion.x<1.f?"%   Boarding":"%   WASD drive   Space brake")
                      <<"   Hold Alt to look   E exit";
                ShowStatusToast(status.str());
            }
        }
    }
    for(unsigned i=0;i<surfaceStride;++i){
        auto& object=surfaceVehicles[i];
        if(!Fleet::Known(object.model) || !object.condition.Broken())continue;
        object.driver=vacant;
        object.passenger=vacant;
        if(!object.condition.Destroyed())continue;
        ShowStatusToast(std::string(Fleet::Get(object.model).label)+" destroyed");
        DismissVehicle(i);
    }
    PublishSurfaceFleet();
}
