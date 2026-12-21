// Included by WindowManager.cpp. The bed and galley need ship clearance.
#include "BedOccupancy.h"
namespace {
struct BedSpots : BedOccupancy {
    const ExplorerCabin& cabin;
    BedSpots(const Multiplayer::Session& session,unsigned hull,const ExplorerCabin& room):cabin(room){
        const bool salon=cabin.GrandSalon();
        for(const auto& peer:session.Visitors()){
            const auto& p=peer.pose;
            if(peer.id==session.Self() || p.mode!=Multiplayer::Pose::Suit || p.walking!=hull+1 ||
               p.ragdoll || p.rescuable || p.vitality || !session.CanAccess(hull,peer.id))continue;
            if(cabin.ResidenceBed()?!p.carrier:salon?!Multiplayer::GrandYacht(p.variant):!Multiplayer::LuxuryTier(p.variant))continue;
            const auto style=AstronautMesh::Style(p.style);
            if(AstronautMesh::Helmeted(style,p.look))continue;
            const auto scale=AstronautMesh::Scale(style,p.look);
            int slot=int(p.sleepSlot)-1;
            if(!p.sleepSlot){
                // Older clients used a single fixed anchor close to the centre pillow.
                if(salon || cabin.ResidenceBed())continue;
                const glm::vec3 previous(-2.565f-.70f*(1-scale),ExplorerCabin::deck+.70f+.32f*scale,-3.52f);
                if(glm::distance(p.crew,previous)>.06f)continue;
                occupants[1]=std::min(occupants[1],peer.id);
                continue;
            }else if(!cabin.OnBed(p.crew,scale,slot,CabinMotion::RigFor(style,p.look)))continue;
            Claim(slot,peer);
        }
    }
    int Free()const{return int(std::count(occupants.begin(),occupants.begin()+cabin.BedPlaces(),Multiplayer::MaxPlayers));}
    int Nearest()const{
        // Prefer the adjoining pillow to reaching across an empty lane.
        if(cabin.BedPlaces()==3 && Free()==2 && occupants[1]==Multiplayer::MaxPlayers)return 1;
        int best=-1;
        const auto distance=[&](int i){
            const auto p=cabin.BedAnchor(1,i,CabinMotion::ArmRig::Suit);
            return glm::distance(cabin.feet,glm::vec2(p.x,p.z));
        };
        for(int i=0;i<cabin.BedPlaces();++i){
            if(occupants[i]!=Multiplayer::MaxPlayers)continue;
            if(best<0 || distance(i)<distance(best))best=i;
        }
        return best;
    }
};
}

bool WindowManager::UseAmenity(ShipAction action){
    if(!ExplorerInteraction::Amenity(action))return false;
    if(action==ShipAction::Sleep && cabin.ring.aboard){UseRingBunk();return true;}
    auto& service=cabin.amenities;
    if(action==ShipAction::Sleep && service.Sleeping()){
        if(cabin.seatTime>0)return true;
        cabin.WakeFromBed(glm::transpose(shipAxes)*cameraFront);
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
        if(astronaut.Helmeted()){
            ShowStatusToast("Remove space suit to sleep");
            nextFlightStatus=glfwGetTime()+1.5;
            return true;
        }
        const BedSpots spots(session,ShipOwner(),cabin);
        const int slot=spots.Nearest();
        if(slot<0){
            ShowStatusToast("Bed full   All spots are occupied");
            nextFlightStatus=glfwGetTime()+1.5;
            return true;
        }
        cabin.suit.style=astronaut.style;
        cabin.SleepInBed(glm::transpose(shipAxes)*cameraFront,slot,astronaut.PilotRig());
        cameraFront=shipAxes*cabin.InitialCrewLook();
    }else if(CheckMouthAccess())service={item};
    sceneCacheValid=false;
    nextFlightStatus=0;
    return true;
}

// Replicated requests can cross. Resolve them even when the player has
// a menu open, and keep the other sleepers in their original positions.
void WindowManager::ResolveBedSpot(float dt){
    auto& service=cabin.amenities;
    if(!service.Sleeping() || cabin.ring.aboard || cabin.seatTime>0)return;
    if(astronaut.Helmeted() || !ShipAllowed(ShipOwner())){
        UseAmenity(ShipAction::Sleep);
        return;
    }
    if(!session.Connected() && service.partner.weight<=0)return;
    const BedSpots spots(session,ShipOwner(),cabin);
    if(spots.occupants[service.sleepSlot]<session.Self()){
        sceneCacheValid=false;
        const int slot=spots.Nearest();
        if(slot<0){
            cabin.WakeFromBed(glm::transpose(shipAxes)*cameraFront);
            ShowStatusToast("Bed full   All spots are occupied");
            nextFlightStatus=glfwGetTime()+1.5;
            return;
        }
        service.sleepSlot=slot;
        service.partner={};
    }
    const float previous=service.partner.weight;
    spots.Animate(service.partner,service.sleepSlot,cabin.Pelvis(),cabin.BedAxes(),dt);
    if(previous!=service.partner.weight)sceneCacheValid=false;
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
        ShowStatusToast(aim==ShipAction::Sleep && astronaut.Helmeted()?"Remove space suit to sleep":
            aim==ShipAction::Sleep?"E or hold F   Sleep in bed":
            aim>=ShipAction::Water?"Hold F   Flask and rations":
            aim>=ShipAction::Tea?"Hold F   Tea and sweets":
            aim==ShipAction::Champagne?"Hold F   Sip champagne":
            aim<ShipAction::OrangeSoda?"Hold F   Choose a snack":
            "Hold F   Sodas and chocolate fountain");
    }
    return true;
}
