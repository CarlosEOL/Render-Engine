// Included by WindowManager.cpp. The bed and galley need ship clearance.
namespace {
struct BedSpots {
    std::array<unsigned,LuxuryMesh::berthSpots> occupants;
    BedSpots(const Multiplayer::Session& session,unsigned hull,const ExplorerCabin& cabin){
        occupants.fill(Multiplayer::MaxPlayers);
        const bool salon=cabin.GrandSalon();
        const auto shift=cabin.BedOffset();
        for(const auto& peer:session.Visitors()){
            const auto& p=peer.pose;
            if(peer.id==session.Self() || p.mode!=Multiplayer::Pose::Suit || p.walking!=hull+1 ||
               p.ragdoll || p.rescuable)continue;
            if(salon?!Multiplayer::GrandYacht(p.variant):!Multiplayer::LuxuryTier(p.variant))continue;
            const auto scale=AstronautMesh::Scale(AstronautMesh::Style(p.style));
            int slot=int(p.sleepSlot)-1;
            if(!p.sleepSlot){
                // Older clients used a single fixed anchor close to the centre pillow.
                if(salon)continue;
                const glm::vec3 previous(-2.565f-.70f*(1-scale),ExplorerCabin::deck+.70f+.32f*scale,-3.52f);
                if(glm::distance(p.crew,previous)>.06f)continue;
                slot=1;
            }else if(slot>=LuxuryMesh::berthSpots ||
                     glm::distance(p.crew,shift+LuxuryAmenities::Berth(ExplorerCabin::deck,scale,slot))>.10f)continue;
            occupants[slot]=std::min(occupants[slot],peer.id);
        }
    }
    int Free()const{return int(std::count(occupants.begin(),occupants.end(),Multiplayer::MaxPlayers));}
    int Nearest(float z)const{
        int best=-1;
        for(int i=0;i<LuxuryMesh::berthSpots;++i){
            if(occupants[i]!=Multiplayer::MaxPlayers)continue;
            if(best<0 || std::abs(LuxuryMesh::BerthLane(i)-z)<std::abs(LuxuryMesh::BerthLane(best)-z))best=i;
        }
        return best;
    }
};
}

bool WindowManager::UseAmenity(ShipAction action){
    if(!ExplorerInteraction::Amenity(action))return false;
    auto& service=cabin.amenities;
    if(action==ShipAction::Sleep && service.Sleeping()){
        if(cabin.seatTime>0)return true;
        cabin.Transfer(cabin.Eye(),glm::transpose(shipAxes)*cameraFront,false,true);
        service={};
        nextFlightStatus=0;
        sceneCacheValid=false;
        return true;
    }
    const int item=ExplorerInteraction::ServingIndex(action);
    if(!RescueDeck() || !ShipAllowed(ShipOwner()) || !cabin.Inside() || cabin.seatTime>0 || service.Busy() ||
       !cabin.CanReachAmenity(item))return true;
    if(RescueBusy() || socialStatus!=Multiplayer::SocialStatus::None || surfaceVehicles[cargoSlot].held){
        ShowStatusToast("Finish the current interaction first");
        nextFlightStatus=glfwGetTime()+1.5;
        return true;
    }
    if(action==ShipAction::Sleep){
        const BedSpots spots(session,ShipOwner(),cabin);
        const int slot=spots.Nearest(cabin.feet.y-cabin.BedOffset().z);
        if(slot<0){
            ShowStatusToast("Bed full   All three spots are occupied");
            nextFlightStatus=glfwGetTime()+1.5;
            return true;
        }
        cabin.Transfer(cabin.Eye(),glm::transpose(shipAxes)*cameraFront,false,true);
        service={item};
        service.sleepSlot=slot;
        // Retain the last valid spot in the aisle for waking up. Stop any
        // residual stride so a full-speed approach cannot fling the suit.
        cabin.suit={};
        cabin.suit.style=astronaut.style;
        cabin.suit.Advance(0,{},glm::vec2(0,1),false,9.81f,0,[&](glm::vec2){return cabin.LiftFloor();});
        cameraFront=shipAxes*cabin.InitialCrewLook();
    }else service={item};
    sceneCacheValid=false;
    nextFlightStatus=0;
    return true;
}

// Replicated requests can cross. Resolve them even when the player has
// a menu open, and keep the other sleepers in their original positions.
void WindowManager::ResolveBedSpot(){
    auto& service=cabin.amenities;
    if(!service.Sleeping() || cabin.seatTime>0 || !session.Connected())return;
    const BedSpots spots(session,ShipOwner(),cabin);
    if(spots.occupants[service.sleepSlot]>=session.Self())return;
    const int slot=spots.Nearest(cabin.feet.y-cabin.BedOffset().z);
    if(slot>=0)service.sleepSlot=slot;
    else{
        service={};
        ShowStatusToast("Bed full   All three spots are occupied");
        nextFlightStatus=glfwGetTime()+1.5;
    }
    sceneCacheValid=false;
}

bool WindowManager::AmenityStatus(){
    if(!cabin.walking || cabin.downed || cabin.passenger>=0)return false;
    auto& service=cabin.amenities;
    if(service.Sleeping()){
        ShowStatusToast("Resting   Mouse to look   V  Change view   E, Space or WASD to wake");
    }else if(service.Busy()){
        static constexpr const char* messages[]{
            "Sipping champagne","Eating a strawberry","Eating a pistachio macaron","Eating a chocolate square",
            "Drinking orange soda","Drinking cola","Drinking lime soda","Enjoying a chocolate-dipped strawberry",
            "Sipping tea","Eating a praline","Eating a macaron","Drinking water","Eating a ration"
        };
        static_assert(std::size(messages)==LuxuryAmenities::bed);
        ShowStatusToast(messages[service.active]);
    }else{
        const auto aim=ShipControls(false,true);
        if(!ExplorerInteraction::Amenity(aim))return false;
        ShowStatusToast(aim==ShipAction::Sleep?"Hold F   Sleep in bed":
            aim>=ShipAction::Water?"Hold F   Flask and rations":
            aim>=ShipAction::Tea?"Hold F   Tea and sweets":
            aim==ShipAction::Champagne?"Hold F   Sip champagne":
            aim<ShipAction::OrangeSoda?"Hold F   Choose a snack":
            "Hold F   Sodas and chocolate fountain");
    }
    return true;
}
