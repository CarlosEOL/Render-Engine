// Move the ordinary landing anchor in planet-fixed metres. SurfaceAnchor
// transports the view across the sphere and handles the terrain elevation.
void WindowManager::MoveRescueAnchor(glm::dvec3 delta){
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto motion=ShipFrame(body,simulationTime)*delta/Astronomy::metresPerAu;
    if(inStarSystem)starSystem.MoveOnSurface(motion,0,cameraFront,cameraUp);
    else MoveOnPlanetSurface(motion,0);
}

// The carrier's bones and crew offset are relative to the deck. Never turn
// the orbital motion of the ship into a drop velocity inside the cabin.
void WindowManager::FollowRescuer(const Multiplayer::Pose& carrier){
    auto local=carrier;
    local.axes=glm::mat3(1);
    Multiplayer::Pose carried;
    Astronaut::CarryPose(carried,local,unsigned(rescue.style));
    for(auto& bone:carried.bones)bone=glm::mat4(carried.axes)*bone;
    rescue.deckPose=carried.bones;
    cabin.SetDowned(true);
    if(carrierHull && cabin.grand)CabinProps::LocateCruiseDeck(cabin,carrier.crew);
    else cabin.SetCruiseLevel(carrierHull && carrier.crew.y>6.f?4:7);
    cabin.rescuerFeet={carrier.crew.x,carrier.crew.z};
    cabin.feet={carried.crew.x,carried.crew.z};
    cabin.suit.ConstrainHeight(carried.crew.y);
}

void WindowManager::ToggleDeckRagdoll(const glm::vec3* incoming){
    if(stationMode==StationMode::Walking){
        // Endurance uses a separate first-person controller with a flat deck.
        constexpr float standing=EnduranceCabin::floorY+.88f;
        if(!stationCabin.downed){
            const auto look=glm::transpose(glm::mat3(lastCabinRotation))*cameraFront;
            const glm::vec2 flat(look.x,look.z);
            SuitPhysics suit;
            suit.style=astronaut.style;
            suit.Advance(0,{},glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,-1),
                         false,0,0,[](glm::vec2){return EnduranceCabin::floorY;});
            deckRagdoll.Begin(suit.Bones(0,0,0,0),standing+stationCabin.lift,
                              incoming?*incoming:stationCabin.velocity,!incoming);
        }else{
            stationCabin.lift=glm::clamp(deckRagdoll.Height()-standing,0.f,EnduranceCabin::headroom);
            stationCabin.velocity=deckRagdoll.Velocity();
        }
        stationCabin.downed=!stationCabin.downed;
        ShowStatusToast(stationCabin.downed?"Ragdoll   X to get up":"Getting up");
        return;
    }
    // Keep the simulation in metres relative to the hull. Ship motion is
    // already applied to every occupant when the ship is drawn.
    if(!cabin.downed){
        const auto pose=cabin.WalkingPose(glm::transpose(shipAxes)*cameraFront);
        deckRagdoll.Begin(pose,cabin.suit.Height(),incoming?*incoming:cabin.Velocity(),!incoming);
        cabin.SetDowned(true);
        ShowStatusToast("Ragdoll   X to get up");
    }else{
        cabin.SetDowned(false);
        cabin.suit={};
        WalkShip(0,{},false);
        // Replant the boots on a solid deck, but keep drifting in zero G.
        if(DeckAcceleration().y>-.04f || deckRagdoll.Airborne()){
            const float height=std::max(cabin.suit.Height(),deckRagdoll.Height());
            cabin.suit.SetAirborneMotion(height,deckRagdoll.Velocity());
        }
        ShowStatusToast("Getting up");
    }
    nextFlightStatus=glfwGetTime()+1.;
}

void WindowManager::StepDeckRagdoll(float seconds){
    if(stationMode==StationMode::Walking){
        const auto motion=deckRagdoll.Advance(seconds,stationCabin.gravity?9.81f:0.f,
            [](glm::vec2){return EnduranceCabin::floorY;});
        const auto start=stationCabin.feet;
        stationCabin.Move(motion);
        deckRagdoll.ConstrainMotion(motion,stationCabin.feet-start);
        constexpr float limit=EnduranceCabin::floorY+.88f+EnduranceCabin::headroom;
        if(deckRagdoll.Height()>limit)deckRagdoll.ConstrainHeight(limit);
        if(seconds>0)RecordImpact(deckRagdoll.Impact().speed,false,true);
        return;
    }
    const glm::dvec3 start(cabin.feet.x,deckRagdoll.Height(),cabin.feet.y);
    const auto floor=[&](glm::vec2 delta){return cabin.Floor(cabin.feet+delta,cabin.rampFoot);};
    const auto motion=deckRagdoll.Advance(seconds,std::max(0.f,-DeckAcceleration().y),floor);
    auto step=motion;
    if(!cabin.HatchStep(cabin.feet+glm::vec2(step.x,0)))step.x=0;
    if(!cabin.HatchStep(cabin.feet+step))step.y=0;
    deckRagdoll.ConstrainMotion(motion,step);
    cabin.feet+=step;
    if(cabin.upper && cabin.intermediate>=5 && CruiseDeck::Stairs(cabin.feet))
        cabin.SetCruiseLevel(cabin.feet.y<(CruiseDeck::top+CruiseDeck::bottom)*.5f?5:6);
    if(cabin.Inside() || (cabin.OnRamp() && cabin.feet.y>ExplorerCabin::sill-.38f)){
        const auto limit=cabin.HeightLimit(cabin.feet);
        if(deckRagdoll.Height()>limit)deckRagdoll.ConstrainHeight(limit);
    }
    cabin.suit.SetAirborneMotion(deckRagdoll.Height(),deckRagdoll.Velocity());
    if(seconds>0){
        const glm::dvec3 travel(step.x,deckRagdoll.Height()-start.y,step.y);
        const auto cargo=VehicleImpact(pilot.body,start,travel,seconds,true);
        RecordImpact(std::max(cargo,deckRagdoll.Impact().speed),false,true);
    }
}

void WindowManager::PlacePassenger(){
    if(RescueDeck() && cabin.downed && rescue.carrier<Multiplayer::MaxPlayers){
        cabin.SetDownPassenger();
        deckRagdoll.Begin(rescue.deckPose,cabin.suit.Height(),{},false);
        return;
    }
    if(!astronaut.Carried())return;
    if(RescueSurface()){
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        const auto up=(inStarSystem?starSystem.LandingAnchor():planetLanding).direction;
        const glm::dvec3 away(rescue.outward);
        const auto side=glm::cross(up,away);
        // Prefer setting the suit down away from the carrier. If a wall
        // blocks that path, try the diagonal with the most clearance.
        glm::dvec3 best{};
        for(double direction:{0.,1.,-1.}){
            const auto delta=.6*(direction==0?away:.6*away+.8*direction*side);
            const auto path=delta*SuitCameraFraction(body,rescue.position,delta);
            if(glm::length(path)>glm::length(best))best=path;
            if(glm::length(best)>.59)break;
        }
        MoveRescueAnchor(best);
    }
    astronaut.Detach();
}

void WindowManager::SyncRescue(float seconds){
    using namespace Multiplayer;
    const auto self=session.Self();
    const auto carrier=session.CarrierOf(self),passenger=session.PassengerOf(self);
    const bool aboard=carrier<MaxPlayers;
    const unsigned other=aboard?carrier:passenger;
    const bool linked=rescue.carrier<MaxPlayers || rescue.passenger<MaxPlayers;
    const auto release=[&]{
        if(other<MaxPlayers)session.ReleaseCarry();
        if(!linked)return;
        PlacePassenger();
        ResetRescue();
        sceneCacheValid=false;
        ShowStatusToast(astronaut.Ragdoll() || (RescueDeck() && cabin.downed)?
                        "Set down   X to get up":"Passenger released");
    };
    const bool deck=RescueDeck();
    if(other>=MaxPlayers || (!deck && !RescueSurface()) || aboard!=(deck?cabin.downed:astronaut.Ragdoll())){
        release();
        return;
    }
    const auto visitors=session.Visitors();
    const auto peer=std::find_if(visitors.begin(),visitors.end(),[&](const auto& v){return v.id==other;});
    const int body=deck?pilot.body:inStarSystem?starSystem.LandingBody():landedPlanet;
    // The link and its remote pose can arrive in different packets. Wait
    // for the first matching snapshot, then detach on disconnect or travel.
    if(peer==visitors.end() || peer->pose.mode!=Pose::Suit || !peer->pose.rescuable ||
       bool(peer->pose.ragdoll)==aboard || peer->pose.body!=body ||
       peer->pose.system!=(inStarSystem?activeSystemTarget:0)){
        if(linked)release();
        return;
    }
    // Only the carried client follows the other suit across the hatch.
    // The carrier can still see a surface snapshot for one round trip.
    if(aboard && peer->pose.walking && !deck){
        const auto ships=WorldShips();
        const auto ship=std::find_if(ships.begin(),ships.end(),[&](const auto& s){
            return s.owner+1==peer->pose.walking && s.body==body && s.system==peer->pose.system && s.health>0;
        });
        if(ship==ships.end())return;
        if((GrandYacht(ship->variant) && CruiseDeck::At(peer->pose.crew.y)==3 && !session.CrewAccess(ship->owner)) ||
           !ship->grounded || glm::distance(SuitInteractionPoint(),ship->position+
           glm::dmat3(ship->axes)*glm::dvec3(peer->pose.crew))>10.){release();return;}
        LeaveAstronaut(true);
        EnterCabin(*ship,{peer->pose.crew.x,peer->pose.crew.z},true);
    }else if(aboard && !peer->pose.walking && deck){
        if(!pilot.grounded){release();return;}
        LeaveHull();
        if(!RescueSurface()){release();return;}
        astronaut.SetRagdoll(true);
    }
    if(RescueDeck() && peer->pose.walking && peer->pose.walking!=ShipOwner()+1){release();return;}
    if(aboard && RescueDeck() && cabin.grand && CruiseDeck::At(peer->pose.crew.y)==3 &&
       !session.CrewAccess(ShipOwner())){release();return;}
    const auto style=session.CarryStyle(aboard?self:passenger);
    const bool changed=rescue.carrier!=carrier || rescue.passenger!=passenger || rescue.style!=style;
    rescue.carrier=carrier;
    rescue.passenger=passenger;
    rescue.style=style;
    if(changed){
        sceneCacheValid=false;
        const auto name=session.PlayerName(other);
        if(aboard)ShowStatusToast("Carried by "+name+"   X to be set down");
        else ShowStatusToast("Carrying "+name+(style==Carry::Shoulder?" on shoulder":" on back")+"   Hold F for options");
    }
    if(!aboard){
        astronaut.SetCarrying(unsigned(style));
        return;
    }
    if(RescueDeck()){
        FollowRescuer(peer->pose);
        return;
    }
    const auto position=SuitInteractionPoint();
    if(glm::distance(position,peer->pose.position*Astronomy::metresPerAu)>10.){release();return;}
    const double datum=glm::length(position)-astronaut.Height();
    Pose sample;
    Astronaut::CarryPose(sample,peer->pose,unsigned(style));
    const auto target=sample.position*Astronomy::metresPerAu;
    const auto radial=glm::normalize(target);
    const auto offset=(sample.position-peer->pose.position)*Astronomy::metresPerAu;
    const auto outward=offset-radial*glm::dot(offset,radial);
    if(glm::length(outward)>.001)rescue.outward=glm::vec3(glm::normalize(outward));
    // Discontinuous grabs and style switches must not turn into launch
    // velocities. Filter network jitter but retain a moving rescuer's pace.
    if(changed)rescue.velocity={};
    else if(seconds>0){
        auto velocity=glm::vec3((target-rescue.position)/double(seconds));
        velocity*=6.f/std::max(6.f,glm::length(velocity));
        rescue.velocity=glm::mix(rescue.velocity,velocity,1.f-std::exp(-12.f*seconds));
    }
    rescue.position=target;
    MoveRescueAnchor(target-position);
    astronaut.Attach(unsigned(style),sample.axes,float(glm::length(target)-datum),
                     rescue.velocity,glm::vec3(radial));
}
