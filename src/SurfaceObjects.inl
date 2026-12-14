// Included by WindowManager.cpp. All simulation coordinates are rotating
// planet-frame metres, including remote vehicle and cargo snapshots.
#include "CargoVehicles.h"
#include "VehicleRider.h"
#include "SeatedSuit.h"
namespace {
const SurfaceWalls& VehicleWalls(int index){
    // Imported geometry uses its rigid box. A later session may assign
    // different bounds to the same catalog slot.
    struct Entry {std::unique_ptr<SurfaceWalls> mesh;glm::vec3 half{};};
    static std::array<Entry,Fleet::models.size()+SharedProp::limit> cache{};
    const auto& model=Fleet::Get(index);
    const bool imported=SharedProp::IsId(index);
    auto& entry=cache[imported?Fleet::models.size()+(index-SharedProp::first):index];
    if(!entry.mesh || entry.half!=model.halfSize){
        std::vector<AstronautMesh::Vertex> vertices;
        Fleet::Builder builder{vertices,false};
        entry.half=model.halfSize;
        if(imported)builder.box({0,entry.half.y,0},entry.half,glm::vec3(1));
        else model.generate(builder);
        entry.mesh=std::make_unique<SurfaceWalls>();
        entry.mesh->Build(vertices.data(),vertices.size());
    }
    return *entry.mesh;
}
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
    if(!Fleet::Known(object.model) || object.body!=body || object.condition.Destroyed() || body<0 || body==WormholeTransit::MouthBody)return false;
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

void WindowManager::CollectVehicles(SurfaceCollision& contacts,int body,const ParkedVehicle* ignore) const{
    auto collect=[&](const ParkedVehicle& object){
        // Small loose items should never block the suit or chase camera.
        if(&object==ignore || object.held || !VehicleHere(object,body) || PickupMesh::IsItem(object.model))return;
        if(const auto* prop=Fleet::Shared(object.model);prop && prop->handling==SharedProp::Handling::Hand)return;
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
    pose.childSeat=std::uint8_t(passenger<vacant?passenger+1:0);
    pose.modMask=modMask;
    pose.wheels=wheels;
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

void WindowManager::CycleVehicle(bool pack,int requested){
    if(driving){ShowStatusToast("Exit the vehicle before spawning");return;}
    if(pack){
        bool packed=false,occupied=false;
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
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed)){
        ShowStatusToast("V   Enter astronaut mode on dry ground first");return;
    }
    DeploySurfaceModel(requested>=0?requested:nextSurfaceModel,false);
}

void WindowManager::DeploySurfaceModel(int index,bool placing){
    if(!Fleet::Known(index))return;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    if(LandingWater()>.08 || astronaut.SwimmingFully()){
        ShowStatusToast("Find dry ground for the vehicle");return;
    }
    const auto& model=Fleet::Get(index);
    const bool prop=model.kind==Fleet::Kind::Prop;
    const bool pickup=Fleet::Portable(index);
    if(prop && !placing && surfaceVehicles[cargoSlot].held){ShowStatusToast("E   Drop the held item first");return;}
    const unsigned slot=prop?cargoSlot:fleetSlots.Next();
    if(!prop && slot>=cargoSlot){
        ShowStatusToast("20 vehicles deployed   Z removes the oldest");return;
    }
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
    SpawnPlacement target;
    target.id=index;
    target.body=body;
    target.system=inStarSystem?activeSystemTarget:0;
    target.gaze=gaze;
    const auto right=glm::cross(up,gaze);
    // Quick spawn may try nearby patches. The placement tool always tests
    // exactly the footprint under the reticle.
    for(int patch=0;patch<(placing?1:prop?3:35);++patch){
        const int column=patch%7;
        const double side=((column+1)/2)*(column%2?-1.:1.)*(prop?2.5:5.5);
        const double distance=prop?std::max(pickup?1.2:2.2,model.halfSize.z+.9):7.+7.*(patch/7);
        target.radial=glm::normalize(up*datum+gaze*distance+right*side);
        if(!FitSpawn(target,false))continue;
        SpawnSurfaceAt(target,slot,placing,false);
        return;
    }
    ShowStatusToast(placing?"Aim at clear, level ground to place the item":"Aim at clear, level ground to deploy");
}

bool WindowManager::FitSpawn(SpawnPlacement& target,bool aimed){
    const int index=target.id,body=target.body;
    const bool ship=index<0,carrier=index==SpawnCatalog::Carrier;
    if(!ship && !Fleet::Known(index))return false;
    const auto* planet=inStarSystem?&starSystem.Planets()[body]:nullptr;
    const double radiusAu=(planet?planet->radiusEarth:InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    const double datum=(planet?radiusAu:double(float(radiusAu)))*Astronomy::metresPerAu;
    // The Wayfarer origin is at the forward cabin. Its cargo deck and
    // deployed ramp extend much farther aft than the nose reaches forward.
    constexpr double stern=CargoDeck::rear-CargoDeck::rampLength;
    constexpr double fore=9.,carrierCentre=(fore+stern)*.5,carrierHalfLength=(fore-stern)*.5;
    const auto half=ship?(carrier?glm::dvec2(33,carrierHalfLength):glm::dvec2(8,10)):
        glm::dvec2(Fleet::Get(index).halfSize.x,Fleet::Get(index).halfSize.z);
    const double width=half.x*.77,length=carrier?half.y:half.y*.74;
    const double centre=carrier?carrierCentre:0.;
    const auto radial=target.radial;
    const auto x=glm::normalize(glm::cross(radial,target.gaze));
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
            starSystem.GatherSuitContacts(body,path,false);
            return glm::length(path.Sweep(2.*span))>=2.*length-.001;
        };
        if(!sweep(0) || (aimed && width>.35 && (!sweep(-width) || !sweep(width))))return false;
    }
    const bool prop=!ship && Fleet::Get(index).kind==Fleet::Kind::Prop;
    const double margin=glm::length(half)+.2;
    auto overlap=[&](const ParkedVehicle& other){
        return (!prop || &other!=&surfaceVehicles[cargoSlot]) && VehicleHere(other,body) &&
               VehicleRange(other,footprint)<margin;
    };
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),overlap) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),overlap))return false;
    if(!aimed && !SharedProp::IsId(index))return true;
    const auto inside=[&](glm::dvec3 person){
        const auto local=glm::transpose(target.axes)*(person-footprint);
        return std::abs(local.x)<half.x+.65 && std::abs(local.z)<half.y+.65 &&
               std::abs(local.y)<(ship?14.:5.);
    };
    if(inside(SuitInteractionPoint()))return false;
    if(session.Active())for(const auto& visitor:session.Visitors()){
        const auto& peer=visitor.pose;
        if(peer.mode==Multiplayer::Pose::Suit && !peer.walking && peer.system==target.system &&
           peer.body==body && inside(peer.position*Astronomy::metresPerAu))return false;
    }
    if(!aimed)return true;
    if(prop?surfaceVehicles[cargoSlot].held:fleetSlots.Next()>=cargoSlot)return false;
    for(const auto& hull:WorldShips()){
        if(hull.system!=target.system || hull.body!=body || hull.health<=0)continue;
        const auto delta=glm::transpose(glm::dmat3(hull.axes))*(footprint-hull.position);
        if(std::abs(delta.x)<margin+(hull.carrier?33.:8.) &&
           std::abs(delta.z-(hull.carrier?carrierCentre:0.))<margin+(hull.carrier?carrierHalfLength:10.) &&
           std::abs(delta.y)<(hull.carrier?16.:8.)+(ship?12.:0.))return false;
    }
    // A wall between the camera and the target must block remote placement.
    return SuitCameraFraction(body,target.origin,ground+normal*.32-target.origin)>=.995;
}

void WindowManager::SpawnSurfaceAt(const SpawnPlacement& target,unsigned slot,bool dropping,bool aimed){
    const int index=target.id;
    if(!Fleet::Known(index))return;
    const auto& model=Fleet::Get(index);
    const bool pickup=Fleet::Portable(index),prop=model.kind==Fleet::Kind::Prop;
    auto& object=surfaceVehicles[slot];
    if(dropping){
        const auto condition=object.condition;
        SpawnObject(object,index,target.position,target.axes);
        object.condition=condition;
        object.held=false;
        pickupUV=glm::vec2(-1);
        ShowStatusToast(std::string("Placed ")+model.label);
        return;
    }
    if(prop)gearBag.Return(object.model,object.modMask);
    object.modMask=GearMods::Default(index);
    object.model=index;
    object.system=target.system;
    object.body=target.body;
    object.seed=inStarSystem?starSystem.Planets()[target.body].seed:0;
    const bool lift=prop && !aimed && !Fleet::Fixed(index);
    SpawnObject(object,index,target.position+target.axes[1]*(lift?.25:0.),target.axes);
    if(!prop){
        wheelTerrain[slot].Reset();
        fleetSlots.Add(slot,false);
        PublishSurfaceFleet();
        nextSurfaceModel=(index+1)%int(Fleet::models.size());
        while(Fleet::models[nextSurfaceModel].kind!=Fleet::Kind::Vehicle)
            nextSurfaceModel=(nextSurfaceModel+1)%int(Fleet::models.size());
    }
    if(prop)pickupUV=glm::vec2(-1);
    if(Fleet::Fixed(index)){
        ShowStatusToast(std::string(model.label)+"   Fixed scenery   Shift+M pack");
        return;
    }
    if(index==Fleet::changingPod){
        ShowStatusToast("Changing pod   Step inside and press E");
        return;
    }
    ShowStatusToast(std::string(model.label)+(pickup?"   E pick up   Hold F for actions":prop?"   E push   Hold F for actions":"   E drive   Hold F for actions   Z remove oldest"));
}

void WindowManager::ShowParkedVehicle(glm::dvec3 eye){
    pickupUV=glm::vec2(-1);
    if(blackHoleJourney.inside || interiorVehicle || quantumMode)return;
    const double now=glfwGetTime();
    auto draw=[&](const ParkedVehicle& object){
        const int body=object.body;
        if(!VehicleHere(object,body))return;
        const auto center=ShipCenter(body,simulationTime);
        const auto frame=ShipFrame(body,simulationTime);
        const auto relative=frame*object.position-(eye-center)*Astronomy::metresPerAu;
        if(glm::length(relative)>500.)return;
        glm::mat4 transform{glm::mat3(frame*object.axes)};
        transform[3]=glm::vec4(glm::vec3(relative),1.f);
        // Idle motion is visual only. A held prop already follows the
        // wearer's hands, including on the remote snapshot.
        if(const auto* prop=Fleet::Shared(object.model);prop && !object.held){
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
            figure.axes=glm::mat3(transform)*glm::mat3(glm::rotate(glm::mat4(1.f),3.14159265f,glm::vec3(0,1,0)));
            const float scale=.395f*AstronautMesh::Scale(AstronautMesh::Style(figure.style));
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
            const auto rider=VehicleRider::Sample(object.model,mine?riderMotion:remoteDrivers[object.driver].motion,style);
            astronaut.AddVehicle(object.model,transform,float(object.condition.wear),float(object.condition.Health()),style,&rider,
                                 object.HasWheels()?&object.wheels:nullptr);
            transform*=rider.chassis;
            Multiplayer::Pose suit;
            suit.mode=Multiplayer::Pose::Suit;
            suit.axes=glm::mat3(transform);
            suit.bones=rider.bones;
            suit.style=unsigned(style);
            suit.inventory=mine?astronaut.inventory:remoteDrivers[object.driver].inventory;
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
                const float scale=AstronautMesh::Scale(style);
                model=PickupMesh::ForSize(model,scale<1.f);
                transform=glm::scale(transform,glm::vec3(scale));
            }
            astronaut.AddGear(model,transform,object.modMask,float(object.condition.wear),float(object.condition.Health()),
                              glm::vec3(frame*glm::normalize(object.position)),object.held?object.propMotion:0.f);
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
        }else astronaut.AddVehicle(object.model,transform,float(object.condition.wear),float(object.condition.Health()),
                                   AstronautMesh::Style::Man,nullptr,object.HasWheels()?&object.wheels:nullptr);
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
    for(const auto& object:surfaceVehicles)draw(object);
    for(const auto& object:remoteVehicles)draw(object);
}

void WindowManager::ExitVehicle(){
    if(!driving)return;
    const unsigned target=vehicleControls.target,slot=vehicleControls.slot;
    auto& car=drivingRemote?remoteVehicles[target*surfaceStride+slot]:surfaceVehicles[slot];
    const bool child=vehicleControls.keys==ChildSeat;
    if(!drivingRemote)(child?car.passenger:car.driver)=vacant;
    driving=drivingRemote=false;
    vehicleControls={};
    if(car.model>=0 && car.system==(inStarSystem?activeSystemTarget:0) && ValidShipBody(car.body) && car.body!=WormholeTransit::MouthBody){
        auto landing=car.position+car.axes[0]*(child?-1.:1.)*(car.half.x+1.25)+car.axes[1]*.9;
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
    if(SharedProp::IsId(hand)){
        ShowStatusToast("Imported props cannot be stowed   E drop   Hold F to place");return;
    }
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
    GearMods::Set incoming=0;
    if(slot<2){
        incoming=astronaut.wornMods[slot];
        astronaut.wornMods[slot]=item.modMask;
    }
    astronaut.pickupView={};
    item={};
    pickupUV=glm::vec2(-1);
    if(hand>=0){
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
        item.model=hand;item.system=inStarSystem?activeSystemTarget:0;item.body=body;
        item.modMask=incoming;
        item.seed=inStarSystem?starSystem.Planets()[body].seed:0;
        const double height=anchor.radiusAu*Astronomy::metresPerAu-Astronomy::observerClearanceAu*Astronomy::metresPerAu+1.;
        item.Spawn(hand,anchor.direction*height,glm::dmat3(1),glm::dvec3(Fleet::models[hand].halfSize));
        item.held=true;
        ShowStatusToast(std::string(Fleet::models[hand].label)+(hand==GearMods::butterfly?"   N skins   Left click animate":PickupMesh::Melee(hand)?"   Left click animate":PickupView::Supported(hand)?"   Left click animate   RMB aim   N attachments":"")+"   Q stow   E drop");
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
    return nullptr;
}

bool WindowManager::PodKey(int key){
    if(podChoice<0 && key!=GLFW_KEY_E)return false;
    if(!InsideChangingPod()){podChoice=-1;return false;}
    using Style=AstronautMesh::Style;
    constexpr int count=int(Style::Count);
    if(podChoice<0)podChoice=int(astronaut.style);
    else if(key==GLFW_KEY_ESCAPE){
        podChoice=-1;
        ShowStatusToast("Suit unchanged");
        return true;
    }else if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER || key==GLFW_KEY_E){
        astronaut.style=Style(podChoice);
        ShowStatusToast(std::string("Equipped   ")+AstronautMesh::styles[podChoice]);
        podChoice=-1;
        sceneCacheValid=false;
        return true;
    }else if(key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT){
        podChoice=(podChoice+count+(key==GLFW_KEY_LEFT?-1:1))%count;
    }else return key==GLFW_KEY_F || key==GLFW_KEY_V || key==1488;
    sceneCacheValid=false;
    ShowStatusToast(std::string("<   ")+AstronautMesh::styles[podChoice]+"   >     Left / Right     E equip     Esc cancel");
    speedToastUntil=glfwGetTime()+12.;
    return true;
}

bool WindowManager::CanReachItem(bool requireAim){
    if(!astronaut.active || eva.active || driving || (inStarSystem?!starSystem.IsLanded():!landed))return false;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto& item=surfaceVehicles[cargoSlot];
    if(!Fleet::Portable(item.model) || !VehicleHere(item,body))return false;
    if(requireAim && (RescueBusy() || astronaut.Recovering() || astronaut.SwimmingFully() || LandingWater()>.08))return false;
    if(item.held)return true;
    const auto point=SuitInteractionPoint();
    const auto centre=item.position+item.axes[1]*item.half.y;
    const auto target=centre+glm::normalize(point)*(SurfaceCollision::cameraRadius+.12);
    return VehicleRange(item,point)<=2.25 && SuitCameraFraction(body,point,target-point,true,&item)>=.99;
}

// An F hold may begin before the target comes into reach. Only acquire a
// menu here. Boarding, pickup and driving need a click or a separate tap.
void WindowManager::ScanInteractions(double now){
    auto& scan=contextSearch;
    if(!scan.held)return;
    if(!astronaut.active || eva.active || driving || pilot.Active() || EditingText() ||
       placement.Active() || engineMenu.Open() || zoomDragging || mainMenu.Visible()){
        EndShipFocus();
        return;
    }
    if(now<scan.next)return;
    scan.next=now+.09;
    if(shipFocus){
        bool valid=true;
        if(surfacePad.focused)valid=surfacePad.ship<Multiplayer::MaxShips;
        else if(reader.focus<Multiplayer::MaxShips)
            valid=NearbyReader()==reader.focus && !ShipAllowed(reader.focus);
        else if(itemFocus)valid=CanReachItem(true);
        else if(vehicleFocus.model>=0)valid=vehicleFocus==FindVehicle();
        else if(companionPanel.open)valid=CompanionInReach();
        else if(rescue.target<Multiplayer::MaxPlayers)
            valid=rescue.target==RescueTarget() || rescue.target==RescueTarget(true);
        else if(socialPanel.open && socialPanel.state.status==Multiplayer::SocialStatus::None){
            Multiplayer::Pose peer;
            glm::dvec3 delta;
            valid=SocialPeer(socialPanel.target,peer,delta);
        }
        if(valid)return;
        const auto held=scan;
        EndShipFocus();
        scan=held;
    }
    const bool nearby=now-scan.started>=.30;
    const auto acquire=[&]{
        if(scan.preferCompanion && BeginCompanionFocus(true))return;
        const auto rescueId=RescueTarget(nearby);
        if(rescueId<Multiplayer::MaxPlayers){
            rescue.target=rescueId;
            BeginShipFocus();
            ShowStatusToast(session.PlayerName(rescueId)+"   Click an action   Release F to cancel");
            return;
        }
        if(RescueBusy() || astronaut.Recovering())return;
        const auto ship=NearbyReader();
        if(ship<Multiplayer::MaxShips && !ShipAllowed(ship) && (HasCrewCard() || nearby)){
            reader.focus=ship;BeginShipFocus();return;
        }
        if(BeginSocialFocus())return;
        if(companionMotion.loose && BeginCompanionFocus(false))return;
        if(BeginItemFocus())return;
        bool occupied=false;
        const auto target=FindVehicle(false,&occupied);
        // Tap F still boards. Holding F frees the cursor for a pad click
        // only after aimed player, gear and vehicle interactions had priority.
        if(nearby && !target.aimed && surfacePad.ship<Multiplayer::MaxShips){
            surfacePad.focused=true;
            BeginShipFocus();
            return;
        }
        if(nearby && !target.aimed && BeginSocialFocus(true))return;
        if(!starSystem.HoldingAnimal() && target.model>=0 && (target.aimed || nearby)){
            if(Fleet::Portable(target.model)){
                if(nearby && BeginItemFocus(true))return;
            }else{
                vehicleFocus=target;
                BeginShipFocus();
                speedToastUntil=0;
                return;
            }
        }
        if(!occupied && CarriedCompanion())BeginCompanionFocus(false);
    };
    acquire();
    if(shipFocus)shipFocusStart=scan.started;
}

bool WindowManager::BeginItemFocus(bool nearby){
    if(zoomDragging || !CanReachItem(true))return false;
    if(!nearby && !surfaceVehicles[cargoSlot].held &&
       (std::abs(pickupUV.x-.5f)>.16f || std::abs(pickupUV.y-.5f)>.32f))return false;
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
        astronaut.pickupView={};
        item.held=false;
        ShowStatusToast(std::string("Dropped ")+Fleet::Get(item.model).label);
        return;
    }
    if(action!=ShipAction::GrabItem && action!=ShipAction::StowItem)return;
    if(action==ShipAction::StowItem && SharedProp::IsId(item.model)){
        ShowStatusToast("Imported props cannot be stowed");return;
    }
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
            if(!CanReachItem(false))return;
        }else if(SuitCameraFraction(body,point,offset,true,&object)<.99)return;
        best={owner,slot,object.model,aimed};
        bestScore=score;
    };
    for(unsigned i=0;i<surfaceStride;++i)consider(surfaceVehicles[i],session.Self(),i);
    for(unsigned i=0;i<remoteVehicles.size();++i)consider(remoteVehicles[i],i/surfaceStride,i%surfaceStride);
    return best;
}

bool WindowManager::InteractVehicle(bool childSeat){
    if(driving){ExitVehicle();return true;}
    if(!astronaut.active || eva.active || (inStarSystem?!starSystem.IsLanded():!landed))return false;
    if(surfaceVehicles[cargoSlot].held){
        UseItemControl(ShipAction::DropItem,false);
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
        UseItemControl(ShipAction::GrabItem,false);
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
    const auto self=session.Self();
    auto& item=surfaceVehicles[cargoSlot];
    const bool child=vehicleControls.keys==ChildSeat;
    if(item.held && (!astronaut.active || eva.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       RescueBusy() || astronaut.SwimmingFully() || !VehicleHere(item,inStarSystem?starSystem.LandingBody():landedPlanet)))
        item.held=false;
    if(podChoice<0 && !session.Active() && !driving && !vehicleActionUntil &&
       std::none_of(surfaceVehicles.begin(),surfaceVehicles.end(),[](const auto& v){return v.model>=0;}) &&
       std::none_of(remoteVehicles.begin(),remoteVehicles.end(),[](const auto& v){return v.model>=0;}))return;
    const auto visitors=WorldVisitors();
    const auto ships=WorldShips();
    std::array<const Multiplayer::Pose*,vacant> peers{};
    for(const auto& v:visitors)if(v.id<vacant && v.pose.mode!=Multiplayer::Pose::Ship)peers[v.id]=&v.pose;
    // The pod belongs to the driver. Only the vehicle's transform comes from its owner.
    for(unsigned i=0;i<vacant;++i)driverCompanions[i]=peers[i] && peers[i]->mode==Multiplayer::Pose::Camera
        ?peers[i]->companion:0;
    for(unsigned i=0;i<vacant;++i){
        const auto* p=peers[i];
        auto& driver=remoteDrivers[i];
        driver={};
        if(p && p->mode==Multiplayer::Pose::Suit)driver.style=AstronautMesh::Style(p->style);
        if(!p || p->mode!=Multiplayer::Pose::Camera || p->controls.target>=vacant)continue;
        driver.inventory=p->inventory;
        driver.wornMods=p->prop.wornMods;
        driver.style=AstronautMesh::Style(p->style);
        if(glm::all(glm::lessThanEqual(glm::abs(p->crew),glm::vec3(1))) && std::abs(p->crew.y)>=.5f)
            driver.motion=p->crew;
    }
    for(unsigned owner=0;owner<vacant;++owner){
        const auto* peer=peers[owner];
        // A hidden avatar (menus or another scene) still owns its vehicles.
        const auto* fleet=session.Active() && owner!=self?&session.Vehicles(owner):nullptr;
        for(unsigned slot=0;slot<surfaceStride;++slot){
            auto& object=remoteVehicles[owner*surfaceStride+slot];
            const auto* packet=slot==cargoSlot?(peer?&peer->prop:nullptr):(fleet?&(*fleet)[slot]:nullptr);
            const bool valid=packet && Fleet::Known(packet->model) && packet->health>0 &&
                (Fleet::Get(packet->model).kind==Fleet::Kind::Prop)==(slot==cargoSlot) &&
                (slot!=cargoSlot || packet->driver==vacant || (packet->driver==owner && Fleet::Portable(packet->model)));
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
            object.driver=packet->driver;
            object.modMask=GearMods::Normalize(packet->model,packet->modMask);
            object.passenger=packet->childSeat?packet->childSeat-1:vacant;
            object.held=Fleet::Portable(object.model) && packet->driver==owner;
            object.propMotion=object.held && slot==cargoSlot && peer?float(peer->propMotion)/255.f:0.f;
            SpawnObject(object,object.model,packet->position,glm::dmat3(packet->axes));
            if(!object.fixed)object.velocity=packet->velocity;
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
            const double side=glm::dot(selected.axes[0],SuitInteractionPoint()-selected.position);
            riderMotion={VehicleSeats::Bike(selected.model)?0.f:1.f,side<0?-1.f:1.f,0.f};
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
    if(driving && !child){
        const auto held=[&](int key){return isFocused && !EditingText() && !engineMenu.Open() &&
                                                   glfwGetKey(window,key)==GLFW_PRESS;};
        vehicleControls.keys=static_cast<std::uint8_t>((held(GLFW_KEY_D)?DriveRight:0) |
            (held(GLFW_KEY_A)?DriveLeft:0) | (held(GLFW_KEY_W)?DriveAhead:0) |
            (held(GLFW_KEY_S)?DriveBack:0) | (held(GLFW_KEY_SPACE)?DriveBrake:0));
        if(VehicleSeats::Bike(selected.model)){
            const auto velocity=selected.deck.Active()?selected.deck.motion.velocity:selected.velocity;
            const bool grounded=drivingRemote?std::abs(glm::dot(velocity,selected.axes[1]))<.25:selected.grounded;
            VehicleRider::Advance(riderMotion,dt,float(glm::length(velocity)),grounded);
            if(riderMotion.x<1.f)vehicleControls.keys=DriveBrake;
        }
        const float turn=float(bool(vehicleControls.keys&DriveRight))-float(bool(vehicleControls.keys&DriveLeft));
        riderMotion.z=glm::mix(riderMotion.z,turn,1.f-std::exp(-7.f*glm::max(0.f,dt)));
        if(local)keys[slot]=vehicleControls.keys;
    }

    std::array<glm::dvec3,Multiplayer::MaxShips> shipVelocities{};
    for(const auto& ship:ships)if(ship.owner<shipVelocities.size())shipVelocities[ship.owner]=ship.velocity;
    auto advance=[&](ParkedVehicle& object,unsigned controls,WheelTerrain& terrain){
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
        const auto sampleRadius=[&](glm::dvec3 direction){return FlightSurface(body,frame*direction);};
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
            if(!object.HasWheels())return sampleRadius(direction);
            if(rocks)return datum+rocks->ContactHeight(direction,datum,&terrain.rocks);
            return terrain.Sample(object.system,body,object.seed,direction,datum,sampleRadius);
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
    for(unsigned i=0;i<surfaceStride;++i)advance(surfaceVehicles[i],keys[i],wheelTerrain[i]);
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
                      <<(child?"%   Baby seat   E exit":"%   WASD drive   Space brake   E exit");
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
