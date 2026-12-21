// The game and network keep positions in rotating, body-local metres.
void WindowManager::LocalEffect(PlanetAudio::Effect effect,int system,int body,glm::dvec3 position){
    if(EvaOutside() && (eva.active || fallingSuit.InVacuum()))return;
    if(!environmentAudioEnabled || !environmentAudio.Running() || mainMenu.Visible() ||
       (!inStarSystem && !showBlackHole) || system!=(inStarSystem?activeSystemTarget:0) ||
       !ValidShipBody(body))return;
    const auto& eye=inStarSystem?starSystem.camera:cameraPos;
    const auto offset=ShipFrame(body,simulationTime)*position-
                      (eye-ShipCenter(body,simulationTime))*Astronomy::metresPerAu;
    const double distance=glm::length(offset);
    const double radius=effect==PlanetAudio::Effect::Explosion?240.:45.;
    if(!(distance<radius*10.))return;
    const auto right=glm::dvec3(glm::cross(cameraFront,cameraUp));
    const float pan=float(glm::dot(offset,right)/std::max(2.,distance));
    environmentAudio.Play(effect,float(radius/(radius+distance)),pan);
}

void WindowManager::ShipDestroyed(const Multiplayer::ShipState& ship,unsigned generation){
    // Local physics and the authoritative reply can report the same crash.
    const auto now=glfwGetTime();
    if(generation)for(const auto& burst:shipBursts)
        if(burst.id==ship.owner && burst.generation==generation)return;
    if(shipBursts.size()>=Multiplayer::MaxShips)shipBursts.erase(shipBursts.begin());
    shipBursts.push_back({ship.system,ship.body,ship.owner,generation,ship.position,now,
                          ship.carrier?25.f:ship.fighter?9.f:7.f});
    LocalEffect(PlanetAudio::Effect::Explosion,ship.system,ship.body,ship.position);
    sceneCacheValid=false;
}

void WindowManager::ApplyGameHit(const Multiplayer::ActionEvent& event){
    using namespace Multiplayer;
    const auto& hit=event.hit;
    if(event.actor==MaxPlayers && hit.kind==HitKind::Ship && event.health<=0){
        ShipState ship;
        ship.system=event.system;ship.body=event.body;ship.position=event.origin;ship.owner=hit.id;
        for(const auto& current:session.Ships())if(current.owner==hit.id){
            ship.carrier=current.carrier;
            ship.fighter=current.fighter;
            break;
        }
        ShipDestroyed(ship,event.seed);
        // A passenger can receive the loss before the zero-health snapshot.
        // Check the boarded generation so a late report cannot hit a replacement hull.
        if(pilot.Active() && ShipOwner()==hit.id && event.seed &&
           (event.pilot==session.Self() || !astronaut.Helmeted()) &&
           event.seed==(riding<MaxShips?boardedGeneration:session.ShipGeneration(hit.id))){
            if(const auto current=session.ShipById(hit.id);current && !current->health &&
               current->system==(inStarSystem?activeSystemTarget:0) && current->body==pilot.body){
                pilot.velocity=current->velocity;pilot.angularVelocity=current->angularVelocity;
            }
            LeaveWreck(event.SeatMotion());
        }
        return;
    }
    const auto self=session.Active()?session.Self():0u;
    if(event.actor!=self){
        LocalEffect(PlanetAudio::PickupEffect(event.model),event.system,event.body,event.origin);
    }
    if(PickupMesh::Burst(event.model) && session.Active())
        ArcadeBurst({event.actor,event.model,event.system,event.body,event.origin});
    if(event.model==PickupMesh::Id(PickupMesh::Kind::Flash))return;
    if(hit.kind==HitKind::None)return;
    if(hit.kind==HitKind::Vehicle && ShipPlayer(hit.id)==self){
        auto& object=surfaceVehicles[ShipSlot(hit.id)];
        if(object.model!=event.vehicleModel || object.seed!=event.seed ||
           object.body!=event.body || object.system!=event.system)return;
        object.condition.Restore(std::min(double(event.health),object.condition.Health()),object.condition.wear);
        PublishSurfaceFleet();
    }
    if(hit.kind==HitKind::Suit && hit.id==self && RescueSurface() &&
       event.system==(inStarSystem?activeSystemTarget:0) &&
       event.body==(inStarSystem?starSystem.LandingBody():landedPlanet)){
        // This event has no limb hitbox. Record only a general suit breach.
        if(unsigned(astronaut.style)<2 && event.health<1){
            condition.Hit(CrewHealth::Chest,CrewHealth::Injury::Puncture,
                          std::clamp(.10+.25*(1.-event.health),.10,.35));
            activity.dirty=true;
        }
        if(event.health<=0){
            if(RescueBusy())session.ReleaseCarry();
            EndShipFocus();
            astronaut.SetRagdoll(true);
            fieldOfView=54.f;
            ShowStatusToast("Suit down   X to get up");
        }else ShowStatusToast("Suit   "+std::to_string(std::lround(event.health*100))+" HP");
    }
    if(event.actor==self){
        const char* label=hit.kind==HitKind::Ship?"Hull":hit.kind==HitKind::Vehicle?"Object":"Suit";
        ShowStatusToast(std::string(label)+"   "+std::to_string(std::lround(event.health*100))+" HP");
    }
    sceneCacheValid=false;
}

void WindowManager::ItemAction(int model){
    using namespace Multiplayer;
    if(!RescueSurface() || !ActionCost(model) || glm::length(animalAimDirection)<.99)return;
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto self=session.Active()?session.Self():0u;
    GameAction action{self,model,inStarSystem?activeSystemTarget:0,body,
                      animalAimOrigin,animalAimDirection,ActionReach(model)};
    if(environmentAudioEnabled)environmentAudio.Play(PlanetAudio::PickupEffect(model));
    const auto clear=SuitCameraFraction(body,action.origin,action.direction*action.reach,false,nullptr,true);
    action.reach*=glm::clamp(clear,0.,1.);
    if(model==PickupMesh::Id(PickupMesh::Kind::Flash)){
        if(session.Active())session.SubmitAction(action);
        else ArcadeBurst(action);
        return;
    }
    // Local fauna use the existing joint contacts and health. Stop at solid
    // obstacles so one action cannot also damage an entity behind the animal.
    if(inStarSystem){
        auto result=starSystem.AnimalAction(body,action.origin,action.direction,
            ActionCost(model)*100.f,AnimalReach(action.reach));
        if(!result.empty()){
            ShowStatusToast(result);
            if(!session.Active() && PickupMesh::Burst(model))ArcadeBurst(action);
            action.reach=0;
        }
    }
    if(session.Active()){session.SubmitAction(action);return;}
    if(action.reach<=0)return;
    std::vector<Visitor> objects;
    for(unsigned i=0;i<cargoSlot;++i){
        const auto& object=surfaceVehicles[i];
        if(!object.held && VehicleHere(object,body)){
            auto& v=objects.emplace_back();
            v.id=ShipId(self,i);
            v.pose.prop=object.Snapshot();
        }
    }
    const auto hit=EvaluateAction(action,{},WorldShips(),objects);
    if(PickupMesh::Burst(model)){
        if(hit.kind!=HitKind::None)action.reach=hit.distance;
        ArcadeBurst(action);
    }
    ActionEvent event{self,model,action.system,body,action.origin,hit};
    if(hit.kind==HitKind::Vehicle){
        const auto& object=surfaceVehicles[ShipSlot(hit.id)];
        event.health=RemainingHealth(float(object.condition.Health()),model);
        event.seed=object.seed;
        event.vehicleModel=object.model;
    }else if(hit.kind==HitKind::Ship){
        const auto slot=ShipSlot(hit.id);
        auto& ship=unattended[slot];
        event.health=ship.health=RemainingHealth(ship.health,model);
        if(ship.health<=.25f)ship.powered=0;
        if(ship.health<=0){ShipDestroyed(ship);ForgetShip(slot);}
    }
    ApplyGameHit(event);
}
