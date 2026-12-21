// Included by WindowManager.cpp. Only the ship's simulation owner moves
// its landing gear or publishes its position aboard another hull.
bool WindowManager::CarryShip(Multiplayer::ShipState& s,float dt){
    if(s.owner>=Multiplayer::MaxShips || s.carrier)return false;
    auto& mount=freight.mounting[s.owner];
    if(!s.grounded || !s.health){mount={};return false;}
    if(mount.released){
        // Dismissing a loaded carrier must not leave parked ships suspended.
        mount={};
        s.grounded=0;
        return false;
    }
    const bool attached=mount.parent<Multiplayer::MaxShips;
    if(!attached && !session.Active() && !carrierHull && !HasUnattended())return false;
    auto follow=[&](const Multiplayer::ShipState& parent){
        if(!parent.carrier || !parent.health || parent.owner>=Multiplayer::MaxShips)return false;
        const auto generation=session.ShipGeneration(parent.owner);
        if(attached){
            if(mount.parent!=parent.owner || (mount.generation && generation && generation!=mount.generation))
                return false;
        }else if(!CargoFlight::Latch(s,parent,mount,generation))return false;
        if(generation)mount.generation=generation;
        if(!freight.Advance(s,parent,dt,ParkedGravity(parent)))return false;
        freight.Place(s,parent);
        return true;
    };
    if(pilot.Active() && carrierHull && follow(ShipSnapshot()))return true;
    for(const auto& other:WorldShips())if(follow(other))return true;
    if(attached){
        // The carrier was removed. Resume ballistic motion with the last
        // inherited velocity rather than freezing the payload in space.
        mount={};
        s.grounded=0;
    }
    return false;
}

void WindowManager::FollowCargo(){
    if(!pilot.Active() || !carrierHull)return;
    const auto parent=ShipSnapshot();
    for(auto& s:unattended){
        if(s.body<0 || s.pilot<Multiplayer::MaxPlayers || s.owner>=Multiplayer::MaxShips ||
           freight.mounting[s.owner].parent!=parent.owner)continue;
        freight.Place(s,parent);
        session.PublishShip(s);
    }
}

bool WindowManager::TaxiShip(float dt,glm::dvec3& front,glm::dvec3& viewUp,
                             float right,float ahead,int vertical,bool controls){
    using namespace CargoFlight;
    const unsigned id=ShipOwner();
    if(carrierHull || id>=none)return false;
    auto& mount=freight.mounting[id];
    if(!pilot.grounded){mount={};return false;}
    if(!mount.released && mount.parent==none && !session.Active() && !HasUnattended()){pilot.velocity={};return false;}
    const auto priorSpeed=glm::length(pilot.velocity);
    auto current=ShipSnapshot();
    const auto localView=glm::transpose(heading)*front;
    const bool onDeck=CarryShip(current,dt);
    if(current.health<hullCondition.Health())hullCondition.Restore(current.health,current.wear);
    if(onDeck || !current.grounded){
        pilot.position=current.position;
        pilot.velocity=current.velocity;
        pilot.angularVelocity=current.angularVelocity;
        heading=Axes(current.axes);
        front=heading*localView;
        viewUp=heading[1];
        cabin.rampFoot=current.rampFoot;
    }
    if(!current.grounded){pilot.grounded=false;return false;}
    const auto ships=WorldShips();
    const Ship* nearby=nullptr;
    double distance=180.;
    for(const auto& other:ships){
        if(other.owner==id || !other.carrier || !other.health ||
           other.body!=pilot.body || other.system!=current.system)continue;
        if(onDeck && other.owner==mount.parent){nearby=&other;break;}
        const double range=glm::distance(pilot.position,other.position);
        if(other.grounded && range<distance){nearby=&other;distance=range;}
    }
    if(!nearby){pilot.velocity={};return false;}
    const bool yacht=Multiplayer::GrandYacht(nearby->variant);
    if(onDeck && yacht && controls && vertical>0){
        // The flight integrator will add the inherited velocity over this
        // tick. Start at the old pose to avoid taking the parent step twice.
        pilot.position-=pilot.velocity*double(dt);
        mount={};
        return false;
    }
    if(onDeck && (!nearby->grounded || mount.motion.loose)){
        pilot.CutThrust();
        if(controls && (right || ahead || vertical)){
            const std::string ship=SpawnCatalog::ShipName(SpawnCatalog::HullId(nearby->variant,false,true));
            ShowStatusToast(yacht?"Aboard "+ship+"   Space to lift off":
                mount.motion.loose?"Floating on "+ship+"   Restore deck gravity to taxi":"Secured to "+ship+" until landing");
        }
        return true;
    }
    // Ordinary launch/assist remains available away from the carrier. On
    // the deck Space is deliberate lift-off and reverse rolls down the ramp.
    if(controls && vertical>0){mount={};return false;}
    if(!onDeck && pilot.assist!=ExplorerFlight::Assist::Manual)return false;
    pilot.CutThrust();
    pilot.angularVelocity={};pilot.velocity={};pilot.requestedVelocity={};
    pilot.boost=pilot.braking=pilot.stabilizing=pilot.launching=false;
    pilot.steering={};pilot.impactSpeed=0;
    if(!controls || dt<=0)return true;
    const double strafe=isFocused && !EditingText() && !engineMenu.Open() ?
        (shipFocus ? (heldGrip==ShipAction::TranslateGrip?gripInput.x:0.f) :
         float((engineMenu.bindings.Get(window,GLFW_KEY_Q)==GLFW_PRESS)-(engineMenu.bindings.Get(window,GLFW_KEY_E)==GLFW_PRESS))) : 0.;
    if(!ahead && !right && !strafe)return true;
    const auto slide=V(strafe,0,ahead);
    const double yaw=-double(right)*dt*.72;
    const auto normal=glm::normalize(pilot.position);
    auto side=glm::normalize(glm::cross(normal,heading[2]));
    Axes rotated(side,normal,glm::cross(side,normal));
    rotated*=Axes(glm::rotate(glm::dmat4(1),yaw,V(0,1,0)));
    // Report actual taxi velocity to the pair solver and to the host.
    // Build speed from rest, so sustained input against a stopped hull
    // cannot repeatedly charge full-speed impacts.
    const auto speed=std::min(5.,priorSpeed+dt*8.);
    const auto velocity=rotated*slide*(speed/std::max(1.,glm::length(slide)));
    V next=pilot.position+velocity*double(dt);
    auto up=glm::normalize(next);
    double surface=FlightSurface(pilot.body,shipFrame*up);
    const Ship* support=nullptr;
    for(const auto& ship:ships){
        if(ship.owner==id || !ship.health || ship.body!=pilot.body || ship.system!=current.system)continue;
        const Axes inverse=glm::transpose(Axes(ship.axes));
        const auto local=inverse*(next-ship.position);
        if(std::abs(local.y)>5.)continue;
        const Footprint footprint(local,inverse*rotated,fighterHull,shipVariant);
        if(ship.carrier){
            // Guide the taxi across an open ramp. On the apron the
            // continuous hull sweep handles other ships and closed gates.
            const bool lowered=ship.GateReady();
            if((lowered || onDeck) && footprint.Blocked(lowered))return true;
            if(ship.grounded && (lowered || onDeck) &&
               (CargoDeck::Inside(local) || (lowered && CargoDeck::OnRamp(local)))){
                CargoDeck::Supported(ship,next,surface);
                support=&ship;
                up=V(ship.axes[1]);
                next=ship.position+Axes(ship.axes)*V(local.x,CargoDeck::Level(local)+gear,local.z);
            }
        }else if(onDeck && footprint.Overlap(Footprint({},Axes(1),ship.fighter!=0,ship.variant)))return true;
    }
    if(!support)next=up*(surface+gear);
    if(glm::distance(next,pilot.position)>1.45)return true;
    side=glm::normalize(glm::cross(up,rotated[2]));
    const Axes attitude(side,up,glm::cross(side,up));
    const Footprint bounds(next,attitude,fighterHull,shipVariant);
    auto obstructs=[&](const auto& car){
        if(!VehicleHere(car,pilot.body))return false;
        const auto delta=glm::transpose(attitude)*(car.position+car.axes[1]*car.half.y-bounds.center);
        const auto extent=glm::abs(glm::transpose(attitude)*car.axes[0])*car.half.x+
                          glm::abs(glm::transpose(attitude)*car.axes[1])*car.half.y+
                          glm::abs(glm::transpose(attitude)*car.axes[2])*car.half.z;
        return std::abs(delta.y)<2.3+extent.y && std::abs(delta.x)<bounds.w+extent.x &&
               std::abs(delta.z)<bounds.h+extent.z;
    };
    if(std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),obstructs) ||
       std::any_of(remoteVehicles.begin(),remoteVehicles.end(),obstructs))return true;
    pilot.position=next;
    pilot.velocity=velocity;
    heading=attitude;front=heading[2];viewUp=heading[1];
    const auto foot=next+heading[2]*double(ExplorerCabin::edge);
    double footRadius=0;
    if(!support || !CargoDeck::Supported(*support,foot,footRadius))
        footRadius=FlightSurface(pilot.body,shipFrame*glm::normalize(foot));
    cabin.rampFoot=float(glm::clamp(footRadius-glm::length(foot),-9.,9.));
    mount={};
    if(support && Latch(ShipSnapshot(),*support,mount,session.ShipGeneration(support->owner)) && !onDeck){
        ShowStatusToast("Secured on deck   /   Reverse to unload");
        nextFlightStatus=glfwGetTime()+1.8;
    }
    return true;
}
