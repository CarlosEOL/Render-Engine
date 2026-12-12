// Move the ordinary landing anchor in planet-fixed metres. SurfaceAnchor
// transports the view across the sphere and handles the terrain elevation.
void WindowManager::MoveRescueAnchor(glm::dvec3 delta){
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto motion=ShipFrame(body,simulationTime)*delta/Astronomy::metresPerAu;
    if(inStarSystem)starSystem.MoveOnSurface(motion,0,cameraFront,cameraUp);
    else MoveOnPlanetSurface(motion,0);
}

void WindowManager::PlacePassenger(){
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
        ShowStatusToast(astronaut.Ragdoll()?"Set down   X to get up":"Passenger released");
    };
    if(other>=MaxPlayers || !RescueSurface() || aboard!=astronaut.Ragdoll()){
        release();
        return;
    }
    const auto visitors=session.Visitors();
    const auto peer=std::find_if(visitors.begin(),visitors.end(),[&](const auto& v){return v.id==other;});
    const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
    const double radiusAu=(inStarSystem?starSystem.Planets()[body].radiusEarth:
        InterstellarWorlds::Get(body).radiusEarth)*Astronomy::earthRadiusAu;
    const double datum=(inStarSystem?radiusAu:double(float(radiusAu)))*Astronomy::metresPerAu;
    const auto up=(inStarSystem?starSystem.LandingAnchor():planetLanding).direction;
    const auto position=up*(datum+astronaut.Height());
    // The link and its remote pose can arrive in different packets. Wait
    // for the first matching snapshot, then detach on disconnect or travel.
    if(peer==visitors.end() || peer->pose.mode!=Pose::Suit || !peer->pose.rescuable ||
       peer->pose.walking || bool(peer->pose.ragdoll)==aboard || peer->pose.body!=body ||
       peer->pose.system!=(inStarSystem?activeSystemTarget:0)){
        if(linked)release();
        return;
    }
    if(glm::distance(position,peer->pose.position*Astronomy::metresPerAu)>10.){
        release();
        return;
    }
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
