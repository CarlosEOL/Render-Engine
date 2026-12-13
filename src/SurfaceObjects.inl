// Included by WindowManager.cpp. All simulation coordinates are rotating
// planet-frame metres, including remote vehicle and cargo snapshots.
#include "CargoVehicles.h"
namespace {
const SurfaceWalls& VehicleWalls(int index){
    // A single collision mesh per model, irrespective of the number of owners.
    static std::array<std::unique_ptr<SurfaceWalls>,Fleet::models.size()> cache{};
    if(!cache[index]){
        std::vector<AstronautMesh::Vertex> vertices;
        Fleet::Builder builder{vertices,false};
        Fleet::models[index].generate(builder);
        auto mesh=std::make_unique<SurfaceWalls>();
        mesh->Build(vertices.data(),vertices.size());
        cache[index]=std::move(mesh);
    }
    return *cache[index];
}
enum VehicleKey : unsigned { DriveRight=1,DriveLeft=2,DriveAhead=4,DriveBack=8,DriveBrake=16,PushCargo=32 };
constexpr unsigned vacant=Multiplayer::MaxPlayers;

double VehicleRange(const VehiclePhysics::State& object,glm::dvec3 position){
    const auto local=glm::transpose(object.axes)*(position-object.position)-glm::dvec3(0,object.half.y,0);
    return glm::length(local-glm::clamp(local,-object.half,object.half));
}
void PushObject(VehiclePhysics::State& object,glm::dvec3 from){
    const auto up=glm::normalize(object.position);
    auto direction=object.position-from;
    direction-=up*glm::dot(direction,up);
    if(glm::length(direction)<.01)return;
    object.Kick(320.*glm::normalize(direction)+up*80.);
}
}

bool WindowManager::VehicleHere(const ParkedVehicle& object,int body) const {
    if(object.model<0 || object.body!=body || object.condition.Destroyed() || body<0 || body==WormholeTransit::MouthBody)return false;
    if(!inStarSystem)return showBlackHole && object.system==0 && body<3;
    return object.system==activeSystemTarget && body<int(starSystem.Planets().size()) &&
           object.seed==starSystem.Planets()[body].seed;
}

// Run after ship movement. WorldShips also includes other players' hulls,
// but in solo play the actively piloted ship has no network replica.
void WindowManager::UpdateCargoTransforms(float dt){
    if(std::none_of(surfaceVehicles.begin(),surfaceVehicles.end(),[](const auto& v){return v.deck.Active();}))return;
    const auto ships=WorldShips();
    const auto active=pilot.Active()?ShipSnapshot():Multiplayer::ShipState{};
    for(auto& car:surfaceVehicles){
        if(!car.deck.Active())continue;
        const auto id=car.deck.owner;
        const Multiplayer::ShipState* carrier=nullptr;
        if(active.owner==id)carrier=&active;
        else for(const auto& ship:ships)if(ship.owner==id){carrier=&ship;break;}
        if(!carrier || !carrier->carrier || carrier->health<=0 ||
           session.ShipGeneration(id)!=car.deck.generation){
            car.ReleaseDeck();
            continue;
        }
        CargoVehicles::Advance(car,*carrier,dt);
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
    return false;
}

void WindowManager::CollectVehicles(SurfaceCollision& contacts,int body) const{
    auto collect=[&](const ParkedVehicle& object){
        // Small loose items should never block the suit or chase camera.
        if(!PickupMesh::IsItem(object.model) && VehicleHere(object,body))
            VehicleWalls(object.model).Collect(contacts,object.axes,object.position);
    };
    for(const auto& object:surfaceVehicles)collect(object);
    for(const auto& object:remoteVehicles)collect(object);
}

Multiplayer::VehiclePose WindowManager::ParkedVehicle::Snapshot()const{
    Multiplayer::VehiclePose pose;
    pose.model=model;pose.system=system;pose.body=body;pose.seed=seed;
    pose.position=position;pose.axes=glm::mat3(axes);pose.velocity=glm::vec3(velocity);
    pose.health=float(condition.Health());pose.wear=float(condition.wear);
    pose.driver=driver;
    return pose;
}

void WindowManager::PublishSurfaceFleet(){
    if(!session.Active())return;
    Multiplayer::SurfaceFleet fleet{};
    for(unsigned i=0;i<cargoSlot;++i)
        if(surfaceVehicles[i].model>=0)fleet[i]=surfaceVehicles[i].Snapshot();
    session.PublishVehicles(fleet);
}

void WindowManager::DismissVehicle(unsigned slot){
    if(slot>=surfaceStride || surfaceVehicles[slot].model<0)return;
    // Disembark at the previous transform before the slot can be reused.
    if(driving && !drivingRemote && vehicleControls.slot==slot)ExitVehicle();
    if(vehicleActionUntil>0 && vehicleControls.target==session.Self() && vehicleControls.slot==slot){
        vehicleControls={};
        vehicleActionUntil=0;
    }
    surfaceVehicles[slot]={};
    if(slot==cargoSlot)pickupUV=glm::vec2(-1);
    if(slot<cargoSlot){
        fleetSlots.Remove(slot);
        PublishSurfaceFleet();
    }
}

void WindowManager::CycleVehicle(bool pack,int requested){
    if(driving){ShowStatusToast("Exit the vehicle before spawning");return;}
    if(pack){
        bool packed=false,occupied=false;
        for(unsigned i=0;i<surfaceStride;++i){
            if(surfaceVehicles[i].model<0)continue;
            if(surfaceVehicles[i].driver!=vacant){occupied=true;continue;}
            DismissVehicle(i);
            packed=true;
        }
        nextSurfaceModel=0;
        ShowStatusToast(occupied?"Occupied vehicles remain deployed":packed?"Surface vehicles and cargo packed":"Nothing deployed");
        return;
    }
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed)){
        ShowStatusToast("V   Enter astronaut mode on dry ground first");return;
    }
    DeploySurfaceModel(requested>=0?requested:nextSurfaceModel,false);
}

void WindowManager::DeploySurfaceModel(int index,bool placing){
    if(index<0 || index>=int(Fleet::models.size()))return;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    if(LandingWater()>.08 || astronaut.SwimmingFully()){
        ShowStatusToast("Find dry ground for the vehicle");return;
    }
    const auto& model=Fleet::models[index];
    const bool prop=model.kind==Fleet::Kind::Prop;
    const bool pickup=PickupMesh::IsItem(index);
    if(prop && !placing && surfaceVehicles[cargoSlot].held){ShowStatusToast("E   Drop the held item first");return;}
    const unsigned slot=prop?cargoSlot:fleetSlots.Next();
    if(!prop && slot>=cargoSlot){
        ShowStatusToast("20 vehicles deployed   Z removes the oldest");return;
    }
    auto& object=surfaceVehicles[slot];
    const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
    const auto up=anchor.direction;
    const auto frame=inStarSystem?starSystem.WeatherFrame(body,simulationTime):
        BlackHole::PlanetRotationDouble(simulationTime,body);
    auto gaze=glm::transpose(frame)*glm::dvec3(cameraFront);
    gaze-=up*glm::dot(gaze,up);
    if(glm::length(gaze)<.001){ShowStatusToast("Look toward the horizon to deploy");return;}
    gaze=glm::normalize(gaze);
    const auto* planet=inStarSystem?&starSystem.Planets()[body]:nullptr;
    const double radiusAu=(planet?planet->radiusEarth:InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    const double datum=(planet?radiusAu:double(float(radiusAu)))*Astronomy::metresPerAu;
    if(planet)starSystem.PrepareFooting();
    // Sample the footprint in body space. Fit a plane through the wheel
    // contacts, and try a nearby patch if a rut or the shoreline crosses it.
    const auto right=glm::cross(up,gaze);
    const double width=model.halfSize.x*.77,length=model.halfSize.z*.74;
    // Expand outwards from the reticle in rows, allowing repeated deployments
    // from one position while preserving every earlier vehicle.
    for(int patch=0;patch<(placing?1:prop?3:35);++patch){
        const int column=patch%7;
        const double side=((column+1)/2)*(column%2?-1.:1.)*(prop?2.5:5.5);
        const auto radial=glm::normalize(up*datum+gaze*(pickup?1.2:prop?2.2:7.+7.*(patch/7))+right*side);
        const auto x=glm::normalize(glm::cross(radial,gaze));
        const auto z=glm::cross(x,radial);
        bool dry=true;
        auto sample=[&](double a,double b){
            const auto direction=glm::normalize(radial*datum+x*a+z*b);
            if(!planet)return InterstellarWorlds::Elevation(glm::vec3(direction),body,0)*radiusAu*Astronomy::metresPerAu;
            if(planet->HasSurfaceLiquid() && PlanetTerrain::WaterDepthMetres(glm::vec3(direction),planet->seed,
               planet->seaLevel,datum,planet->earthPoles,planet->earthPoles?PlanetTerrain::ArcticWinter(simulationTime):0,
               !starSystem.IsSolarSystem())>.08f)dry=false;
            return double(starSystem.LandingFloor(direction));
        };
        const double middle=sample(0,0),a=sample(-width,-length),b=sample(width,-length),
                     c=sample(-width,length),d=sample(width,length);
        const double h=(a+b+c+d)*.25,dx=(b+d-a-c)/(4.*width),dz=(c+d-a-b)/(4.*length);
        if(!dry || dx*dx+dz*dz>.25 || std::abs(middle-h)>.24 || std::abs(a+d-b-c)>.64)continue;
        const auto normal=glm::normalize(radial-x*dx-z*dz);
        const auto lateral=glm::normalize(x+radial*dx);
        const auto position=radial*(datum+h+(pickup?.002:-.012));
        const glm::dmat3 axes(lateral,normal,glm::cross(lateral,normal));
        if(planet){
            const auto span=axes[2]*length;
            SurfaceCollision path(position+normal*.82-span,2.*span,SurfaceCollision::Shape::Camera);
            starSystem.GatherSuitContacts(body,path,false);
            if(glm::length(path.Sweep(2.*span))<2.*length-.001)continue;
        }
        auto overlap=[&](const ParkedVehicle& other){
            return &other!=&object && VehicleHere(other,body) &&
                VehicleRange(other,position)<glm::length(glm::dvec2(model.halfSize.x,model.halfSize.z))+.2;
        };
        if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),overlap) ||
           std::any_of(remoteVehicles.begin(),remoteVehicles.end(),overlap))continue;
        if(placing){
            // Only release the hand once the aimed patch has passed all checks.
            const auto condition=object.condition;
            object.Spawn(index,position,axes,glm::dvec3(model.halfSize));
            object.condition=condition;
            object.held=false;
            pickupUV=glm::vec2(-1);
            ShowStatusToast(std::string("Placed ")+model.label);
            return;
        }
        object.model=index;
        object.system=inStarSystem?activeSystemTarget:0;
        object.body=body;
        object.seed=planet?planet->seed:0;
        object.Spawn(index,position+normal*(prop?.25:0.),axes,glm::dvec3(model.halfSize));
        if(!prop){
            fleetSlots.Add(slot,false);
            PublishSurfaceFleet();
            nextSurfaceModel=(index+1)%int(Fleet::models.size());
            if(Fleet::models[nextSurfaceModel].kind==Fleet::Kind::Prop)nextSurfaceModel=0;
        }
        if(pickup)pickupUV=glm::vec2(-1);
        ShowStatusToast(std::string(model.label)+(pickup?"   E pick up   Hold F for actions":prop?"   E push":"   E drive   M next   Z remove oldest"));
        return;
    }
    ShowStatusToast(placing?"Aim at clear, level ground to place the item":"Aim at clear, level ground to deploy");
}

void WindowManager::ShowParkedVehicle(glm::dvec3 eye){
    pickupUV=glm::vec2(-1);
    if(blackHoleJourney.inside || interiorVehicle || quantumMode)return;
    auto draw=[&](const ParkedVehicle& object){
        const int body=object.body;
        if(!VehicleHere(object,body))return;
        const auto center=ShipCenter(body,simulationTime);
        const auto frame=ShipFrame(body,simulationTime);
        const auto relative=frame*object.position-(eye-center)*Astronomy::metresPerAu;
        if(glm::length(relative)>500.)return;
        glm::mat4 transform{glm::mat3(frame*object.axes)};
        transform[3]=glm::vec4(glm::vec3(relative),1.f);
        astronaut.AddVehicle(object.model,transform,float(object.condition.wear),float(object.condition.Health()));
        if(&object!=&surfaceVehicles[cargoSlot] || !PickupMesh::IsItem(object.model))return;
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
    for(const auto& object:surfaceVehicles)draw(object);
    for(const auto& object:remoteVehicles)draw(object);
}

void WindowManager::ExitVehicle(){
    if(!driving)return;
    const unsigned target=vehicleControls.target,slot=vehicleControls.slot;
    auto& car=drivingRemote?remoteVehicles[target*surfaceStride+slot]:surfaceVehicles[slot];
    if(!drivingRemote)car.driver=vacant;
    driving=drivingRemote=false;
    vehicleControls={};
    if(car.model>=0 && car.system==(inStarSystem?activeSystemTarget:0) && ValidShipBody(car.body) && car.body!=WormholeTransit::MouthBody){
        auto landing=car.position+car.axes[0]*(car.half.x+1.25)+car.axes[1]*.9;
        for(const auto& ship:WorldShips()){
            if(!CargoVehicles::Nearby(ship,car.system,car.body,car.position))continue;
            const auto local=CargoVehicles::Local(ship,car.position);
            if(!CargoDeck::Inside(local) && !(ship.cargoOpen && CargoDeck::OnRamp(local)))continue;
            // Try both doors, then the rear and nose. Never put a driver
            // over a rail or inside a vehicle in the neighbouring bay.
            for(int i:{1,-1,2,-2}){
                const int axis=std::abs(i)==1?0:2;
                const auto point=car.position+car.axes[axis]*((i>0?1.:-1.)*(car.half[axis]+1.1));
                auto p=CargoVehicles::Local(ship,point);
                if(!CargoDeck::Inside(p,.5) && !(ship.cargoOpen && CargoDeck::OnRamp(p)))continue;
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
    if(!astronaut.active || eva.active || RescueBusy() || astronaut.Recovering() || astronaut.SwimmingFully()){
        ShowStatusToast("Stand on dry ground to change gear");return;
    }
    auto& item=surfaceVehicles[cargoSlot];
    auto& slots=astronaut.inventory;
    int hand=item.held?item.model:-1;
    if(slot<0){
        if(hand<0){ShowStatusToast("E   Pick up an item first");return;}
        slot=slots.Available(hand);
        if(slot<0){ShowStatusToast("Both mounts full   I   Choose an item to swap");return;}
    }
    if(!item.held && item.model>=0){
        ShowStatusToast("Pick up deployed equipment or pack it with Shift+M first");return;
    }
    if(!slots.Exchange(slot,hand)){
        ShowStatusToast(item.held?"Choose a compatible mount":"Empty mount");return;
    }
    item={};
    pickupUV=glm::vec2(-1);
    if(hand>=0){
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
        item.model=hand;item.system=inStarSystem?activeSystemTarget:0;item.body=body;
        item.seed=inStarSystem?starSystem.Planets()[body].seed:0;
        const double height=anchor.radiusAu*Astronomy::metresPerAu-Astronomy::observerClearanceAu*Astronomy::metresPerAu+1.;
        item.Spawn(hand,anchor.direction*height,glm::dmat3(1),glm::dvec3(Fleet::models[hand].halfSize));
        item.held=true;
        ShowStatusToast(std::string(Fleet::models[hand].label)+"   Q stow   E drop");
    }else ShowStatusToast(std::string(SuitInventory::labels[slot])+"   "+Fleet::models[slots.Item(slot)].label);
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

bool WindowManager::CanReachItem(bool requireAim){
    if(!astronaut.active || eva.active || driving || (inStarSystem?!starSystem.IsLanded():!landed))return false;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto& item=surfaceVehicles[cargoSlot];
    if(!PickupMesh::IsItem(item.model) || !VehicleHere(item,body))return false;
    if(requireAim && (RescueBusy() || astronaut.Recovering() || astronaut.SwimmingFully() || LandingWater()>.08))return false;
    if(item.held)return true;
    if(requireAim && (std::abs(pickupUV.x-.5f)>.16f || std::abs(pickupUV.y-.5f)>.32f))return false;
    const auto point=SuitInteractionPoint();
    const auto centre=item.position+item.axes[1]*item.half.y;
    const auto target=centre+glm::normalize(point)*(SurfaceCollision::cameraRadius+.12);
    return VehicleRange(item,point)<=2.25 && SuitCameraFraction(body,point,target-point)>=.99;
}

bool WindowManager::BeginItemFocus(){
    if(zoomDragging || !CanReachItem(true))return false;
    BeginShipFocus();
    itemFocus=true;
    speedToastUntil=0;
    return true;
}

void WindowManager::UseItemControl(ShipAction action,bool requireAim){
    if(action==ShipAction::None)return;
    if(!CanReachItem(requireAim)){ShowStatusToast("Move closer to the item");return;}
    auto& item=surfaceVehicles[cargoSlot];
    if(action==ShipAction::ItemInventory){SetInventoryOpen(true);return;}
    if(action==ShipAction::PlaceItem && item.held){DeploySurfaceModel(item.model,true);return;}
    if(action==ShipAction::DropItem && item.held){
        item.held=false;
        ShowStatusToast(std::string("Dropped ")+Fleet::models[item.model].label);
        return;
    }
    if(action!=ShipAction::GrabItem && action!=ShipAction::StowItem)return;
    if(action==ShipAction::StowItem && astronaut.inventory.Available(item.model)<0){
        ShowStatusToast("Both mounts full   I   Choose an item to swap");return;
    }
    if(!item.held){
        item.ReleaseDeck();
        item.velocity=item.angularVelocity={};
        item.grounded=false;
        item.held=true;
    }
    if(action==ShipAction::StowItem)UseInventory(-1);
    else ShowStatusToast(std::string(Fleet::models[item.model].label)+"   Q stow   I inventory   E drop");
}

bool WindowManager::InteractVehicle(){
    if(driving){ExitVehicle();return true;}
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed))return false;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto point=SuitInteractionPoint();
    auto& item=surfaceVehicles[cargoSlot];
    if(item.held){
        UseItemControl(ShipAction::DropItem,false);
        return true;
    }
    double range=2.75;
    ParkedVehicle* nearest=nullptr;
    unsigned owner=vacant,slot=0;
    auto consider=[&](ParkedVehicle& object,unsigned player,unsigned index){
        if(!VehicleHere(object,body))return;
        if(PickupMesh::IsItem(object.model) && &object!=&item)return;
        const double distance=VehicleRange(object,point);
        if(distance>=range)return;
        nearest=&object;
        owner=player;slot=index;range=distance;
    };
    for(unsigned i=0;i<surfaceStride;++i)consider(surfaceVehicles[i],session.Self(),i);
    for(unsigned i=0;i<remoteVehicles.size();++i)consider(remoteVehicles[i],i/surfaceStride,i%surfaceStride);
    if(!nearest)return false;
    const bool prop=Fleet::models[nearest->model].kind==Fleet::Kind::Prop;
    if(!prop && nearest->condition.Broken()){ShowStatusToast("Broken vehicle");return true;}
    if(PickupMesh::IsItem(nearest->model)){
        UseItemControl(ShipAction::GrabItem,false);
    }else if(prop && owner==session.Self()){
        PushObject(*nearest,point);
        ShowStatusToast("Cargo pushed");
    }else{
        vehicleControls.target=static_cast<std::uint8_t>(owner);
        vehicleControls.slot=static_cast<std::uint8_t>(slot);
        vehicleControls.keys=static_cast<std::uint8_t>(prop?PushCargo:0);
        vehicleActionUntil=glfwGetTime()+(prop?.2:1.4);
        if(!prop)ShowStatusToast("Requesting driver seat");
    }
    return true;
}

void WindowManager::UpdateVehicles(float dt){
    const double now=glfwGetTime();
    const auto self=session.Self();
    auto& item=surfaceVehicles[cargoSlot];
    if(item.held && (!astronaut.active || eva.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       RescueBusy() || astronaut.SwimmingFully() || !VehicleHere(item,inStarSystem?starSystem.LandingBody():landedPlanet)))
        item.held=false;
    if(!session.Active() && !driving && !vehicleActionUntil &&
       std::none_of(surfaceVehicles.begin(),surfaceVehicles.end(),[](const auto& v){return v.model>=0;}) &&
       std::none_of(remoteVehicles.begin(),remoteVehicles.end(),[](const auto& v){return v.model>=0;}))return;
    const auto visitors=WorldVisitors();
    const auto ships=WorldShips();
    std::array<const Multiplayer::Pose*,vacant> peers{};
    for(const auto& v:visitors)if(v.id<vacant && v.pose.mode!=Multiplayer::Pose::Ship)peers[v.id]=&v.pose;
    for(unsigned owner=0;owner<vacant;++owner){
        const auto* peer=peers[owner];
        // A hidden avatar (menus or another scene) still owns its vehicles.
        const auto* fleet=session.Active() && owner!=self?&session.Vehicles(owner):nullptr;
        for(unsigned slot=0;slot<surfaceStride;++slot){
            auto& object=remoteVehicles[owner*surfaceStride+slot];
            const auto* packet=slot==cargoSlot?(peer?&peer->prop:nullptr):(fleet?&(*fleet)[slot]:nullptr);
            const bool valid=packet && packet->model>=0 && packet->model<int(Fleet::models.size()) &&
                (Fleet::models[packet->model].kind==Fleet::Kind::Prop)==(slot==cargoSlot) && packet->health>0;
            if(driving && drivingRemote && vehicleControls.target==owner && vehicleControls.slot==slot &&
               (!valid || packet->driver!=self || packet->system!=object.system || packet->body!=object.body ||
                packet->model!=object.model))ExitVehicle();
            if(!valid){
                if(object.model>=0)object={};
                continue;
            }
            object.model=packet->model;
            object.system=packet->system;object.body=packet->body;object.seed=packet->seed;
            object.driver=packet->driver;
            object.held=PickupMesh::IsItem(object.model) && packet->driver==owner;
            object.Spawn(object.model,packet->position,glm::dmat3(packet->axes),glm::dvec3(Fleet::models[object.model].halfSize));
            object.velocity=packet->velocity;
            object.condition.Restore(packet->health,packet->wear);
        }
    }
    // Drivers send only their input. The spawner grants a single seat
    // and continues to own physics, damage and the replicated transform.
    std::array<unsigned,surfaceStride> keys{};
    for(unsigned slot=0;slot<cargoSlot;++slot){
        auto& car=surfaceVehicles[slot];
        if(car.driver==vacant)continue;
        if(car.driver==self){
            if(!driving || drivingRemote || vehicleControls.slot!=slot)car.driver=vacant;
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
        const bool push=(p->controls.keys&PushCargo)!=0;
        const auto slot=p->controls.slot;
        if(slot>cargoSlot || push!=(slot==cargoSlot))continue;
        auto& object=surfaceVehicles[slot];
        const auto from=p->position*Astronomy::metresPerAu;
        if(!VehicleHere(object,p->body) || p->system!=object.system || VehicleRange(object,from)>3.5)continue;
        if(push && PickupMesh::IsItem(object.model))continue;
        if(push){
            if(now>=pushedAt[i]){PushObject(object,from);pushedAt[i]=now+.5;}
        }else if(object.driver==vacant && !object.condition.Broken())object.driver=i;
    }

    const unsigned target=vehicleControls.target,slot=vehicleControls.slot;
    const bool local=target==self || target==vacant;
    auto& selected=local?surfaceVehicles[slot]:remoteVehicles[target*surfaceStride+slot];
    const unsigned driver=selected.driver;
    if(driving && (!VehicleHere(selected,selected.body) || driver!=self || selected.condition.Broken())){
        ExitVehicle();
        ShowStatusToast("Driver seat released");
    }else if(!driving && vehicleActionUntil>0){
        const bool push=(vehicleControls.keys&PushCargo)!=0;
        if(now>vehicleActionUntil || !astronaut.active || astronaut.Ragdoll() || RescueBusy()){
            if(!push && astronaut.active)ShowStatusToast("Driver seat unavailable");
            vehicleActionUntil=0;vehicleControls={};
        }else if(!push && !selected.condition.Broken() && VehicleHere(selected,selected.body) &&
                 (local?driver==vacant:driver==self)){
            LeaveAstronaut();
            priorLens=visionProfile;priorField=fieldOfView;
            ApplyVisionProfile(0);fieldOfView=66;
            starSystem.ReleaseCamera();
            landed=followSelected=followSpacecraft=followPlanet=observerGravity=false;
            vehicleControls.target=static_cast<std::uint8_t>(target);
            vehicleControls.slot=static_cast<std::uint8_t>(slot);
            if(local)selected.driver=self;
            drivingRemote=!local;
            driving=true;vehicleActionUntil=0;nextVehicleStatus=0;
            UpdatePlaybackControls();
        }
    }
    if(driving){
        const auto held=[&](int key){return isFocused && !EditingText() && !engineMenu.Open() &&
                                                   glfwGetKey(window,key)==GLFW_PRESS;};
        vehicleControls.keys=static_cast<std::uint8_t>((held(GLFW_KEY_D)?DriveRight:0) |
            (held(GLFW_KEY_A)?DriveLeft:0) | (held(GLFW_KEY_W)?DriveAhead:0) |
            (held(GLFW_KEY_S)?DriveBack:0) | (held(GLFW_KEY_SPACE)?DriveBrake:0));
        if(local)keys[slot]=vehicleControls.keys;
    }

    std::array<glm::dvec3,Multiplayer::MaxShips> shipVelocities{};
    for(const auto& ship:ships)if(ship.owner<shipVelocities.size())shipVelocities[ship.owner]=ship.velocity;
    auto advance=[&](ParkedVehicle& object,unsigned controls){
        const int body=object.body;
        if(object.held || !VehicleHere(object,body))return;
        const bool occupied=object.driver!=vacant || (driving && local && &selected==&object);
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
        object.Advance(dt,g,input,(controls&DriveBrake)!=0 || !occupied,[&](glm::dvec3 direction){
            for(const auto* ship:carriers){
                double height;
                if(CargoDeck::Supported(*ship,direction*radius,height))return height;
            }
            return FlightSurface(body,frame*direction);
        });
        for(const auto* ship:carriers)CargoVehicles::Walls(object,*ship);
        if(inStarSystem && glm::distance(start,object.position)>1.e-4){
            const auto delta=object.position-start;
            const auto radial=glm::normalize(start);
            const auto travel=delta-radial*glm::dot(delta,radial);
            SurfaceCollision walls(start+radial*std::min(.9,object.half.y),travel,object.half.x);
            starSystem.GatherSuitContacts(body,walls,false);
            object.Constrain(object.position+(walls.SlideMetres()-travel));
        }
        // Resolve impulses against snapshots, changing only the owned body.
        const double travelled=glm::distance(start,object.position);
        const double reach=glm::length(object.half)+object.half.y+travelled;
        for(const auto& remote:remoteVehicles)if(!remote.held && VehicleHere(remote,body)){
            if(glm::distance(object.position,remote.position)>reach+glm::length(remote.half)+remote.half.y)continue;
            auto obstacle=static_cast<const VehiclePhysics::State&>(remote);
            object.Collide(obstacle);
        }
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
    for(unsigned i=0;i<surfaceStride;++i)advance(surfaceVehicles[i],keys[i]);
    // Each pair is evaluated once, with both bodies receiving its impulse.
    for(unsigned i=0;i<surfaceStride;++i){
        auto& car=surfaceVehicles[i];
        if(car.held || !VehicleHere(car,car.body))continue;
        for(unsigned j=i+1;j<surfaceStride;++j){
            auto& other=surfaceVehicles[j];
            if(!other.held && VehicleHere(other,car.body))car.Collide(other);
        }
        if(car.deck.Active() || car.driver!=vacant || (driving && local && &selected==&car))continue;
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
            const auto pivot=selected.position+axes[1]*(selected.half.y*2.+.5);
            const auto boom=axes[1]*2.2-axes[2]*(4.+selected.half.z*1.6);
            auto& eye=inStarSystem?starSystem.camera:cameraPos;
            const auto position=pivot+boom*SuitCameraFraction(body,pivot,boom);
            eye=centre+frame*position/Astronomy::metresPerAu;
            cameraUp=glm::vec3(frame*axes[1]);
            cameraFront=glm::normalize(glm::vec3(frame*(axes[2]*2.-axes[1]*selected.half.y+pivot-position)));
            SyncCameraAngles();sceneCacheValid=false;
            if(now>=nextVehicleStatus){
                nextVehicleStatus=now+.3;
                std::ostringstream status;
                status<<Fleet::models[selected.model].label<<"   "<<int(glm::length(selected.velocity)*3.6)
                      <<" km/h   Health "<<int(std::round(selected.condition.Health()*100))
                      <<"%   Wear "<<int(std::round(selected.condition.wear*100))
                      <<"%   WASD drive   Space brake   E exit";
                ShowStatusToast(status.str());
            }
        }
    }
    for(unsigned i=0;i<surfaceStride;++i){
        auto& object=surfaceVehicles[i];
        if(object.model<0 || !object.condition.Broken())continue;
        object.driver=vacant;
        if(!object.condition.Destroyed())continue;
        ShowStatusToast(std::string(Fleet::models[object.model].label)+" destroyed");
        DismissVehicle(i);
    }
    PublishSurfaceFleet();
}
