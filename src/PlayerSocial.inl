// Requests and responses are tied to one player and one host-issued serial.
// Never redirect a click to a new visitor or accept a newer request by mistake.
namespace SocialUI {
using namespace Multiplayer;
unsigned Other(const SocialState& state,unsigned self){
    return state.initiator==self?state.partner:state.initiator;
}
bool Adults(AstronautMesh::Style self,unsigned other){
    return self<AstronautMesh::Style::Boy && other<unsigned(AstronautMesh::Style::Boy);
}
const char* Name(SocialAction action){
    switch(action){
        case SocialAction::HoldHands:return "Hold hands";
        case SocialAction::Kiss:return "Kiss";
        case SocialAction::Procreate:return "Procreate";
        default:return "";
    }
}
}

bool WindowManager::SocialPeer(unsigned id,Multiplayer::Pose& peer,glm::dvec3& delta){
    using namespace Multiplayer;
    const bool deck=RescueDeck();
    if(id>=MaxPlayers || !session.Connected() || RescueBusy() || CarriedCompanion() ||
       (!deck && (!RescueSurface() || astronaut.Airborne() || astronaut.Recovering() ||
        surfaceVehicles[cargoSlot].held || starSystem.HoldingAnimal())) ||
       session.CarrierOf(id)<MaxPlayers || session.PassengerOf(id)<MaxPlayers)return false;
    const auto visitors=session.Visitors();
    const auto it=std::find_if(visitors.begin(),visitors.end(),[&](const auto& v){return v.id==id;});
    if(it==visitors.end())return false;
    peer=it->pose;
    if(peer.mode!=Pose::Suit || !peer.rescuable || peer.ragdoll || peer.companion || peer.prop.driver==id ||
       peer.system!=(inStarSystem?activeSystemTarget:0) || peer.walking!=(deck?ShipOwner()+1:0) ||
       peer.body!=(deck?pilot.body:inStarSystem?starSystem.LandingBody():landedPlanet))return false;
    const auto here=deck?glm::dvec3(cabin.Pelvis()):SuitInteractionPoint();
    delta=(deck?glm::dvec3(peer.crew):peer.position*Astronomy::metresPerAu)-here;
    const auto state=session.SocialOf(session.Self());
    const bool leading=state.status==SocialStatus::Active && state.action==SocialAction::HoldHands;
    const auto up=deck?glm::dvec3(0,1,0):glm::normalize(here);
    if(glm::length(delta)>(leading?4.:SocialReachMetres) || std::abs(glm::dot(up,delta))>.92)return false;
    if(deck){
        // Reject intervening closed hatches, chairs and cabin partitions.
        const glm::vec2 target(peer.crew.x,peer.crew.z);
        for(int i=1;i<=12;++i)if(!cabin.CanStand(glm::mix(cabin.feet,target,i/12.f)))return false;
    }else{
        SurfaceCollision line(here+up*.22,delta,SurfaceCollision::Shape::Camera);
        if(inStarSystem)starSystem.GatherSuitContacts(peer.body,line,false);
        CollectVehicles(line,peer.body);
        if(glm::distance(line.Sweep(delta),delta)>.05)return false;
    }
    return true;
}

bool WindowManager::BeginSocialFocus(bool nearby){
    using namespace Multiplayer;
    if(!session.Connected() || zoomDragging || shipFocus || (!RescueSurface() && !RescueDeck()))return false;
    const unsigned self=session.Self();
    const auto state=session.SocialOf(self);
    SocialPanel panel;
    panel.state=state;
    if(state.status==SocialStatus::None){
        const bool deck=RescueDeck();
        const auto up=deck?glm::dvec3(0,1,0):glm::normalize(SuitInteractionPoint());
        const auto gaze=glm::dvec3(glm::transpose(deck?shipAxes:LandingFrame())*cameraFront);
        double best=1.e6;
        for(const auto& visitor:session.Visitors()){
            const auto id=visitor.id;
            if(session.SocialOf(id).status!=SocialStatus::None)continue;
            Pose peer;
            glm::dvec3 delta;
            if(!SocialPeer(id,peer,delta))continue;
            // Aim at the upper body. Looking down still selects a companion
            // at the other player's boots.
            const auto flat=delta-up*glm::dot(delta,up);
            const double facing=glm::dot(gaze,flat)/std::max(.01,glm::length(flat));
            const double score=glm::length(delta)+3.*(1.-facing);
            if((!nearby && facing<.70) || score>=best)continue;
            best=score;
            panel.target=id;
            panel.count=SocialUI::Adults(astronaut.style,peer.style)?3:1;
        }
        if(panel.target>=MaxPlayers)return false;
        panel.title="PLAYER";
        panel.labels={"Hold hands","Kiss","Procreate"};
    }else{
        panel.target=SocialUI::Other(state,self);
        if(state.status==SocialStatus::Pending){
            panel.title=state.action==SocialAction::HoldHands?"HOLD HANDS REQUEST":
                        state.action==SocialAction::Kiss?"KISS REQUEST":"PROCREATE REQUEST";
            if(state.initiator==self){
                panel.count=1;
                panel.labels[0]="Cancel request";
            }else{
                panel.count=2;
                panel.labels={"Accept","Decline"};
            }
        }else{
            panel.title=state.action==SocialAction::HoldHands?"HOLDING HANDS":
                        state.action==SocialAction::Kiss?"KISS":"PROCREATE";
            panel.count=1;
            panel.labels[0]=state.action==SocialAction::HoldHands?"Let go":"Stop";
        }
    }
    panel.name=session.PlayerName(panel.target);
    panel.open=true;
    BeginShipFocus();
    socialPanel=std::move(panel);
    speedToastUntil=0;
    return true;
}

void WindowManager::UseSocial(){
    using namespace Multiplayer;
    const auto& panel=socialPanel;
    const auto state=session.SocialOf(session.Self());
    if(!panel.open || panel.selected<0 || panel.selected>=panel.count)return;
    const bool incoming=state.status==SocialStatus::Pending && state.partner==session.Self();
    if(state.serial!=panel.state.serial || state.status!=panel.state.status ||
       (state.status!=SocialStatus::None && panel.target!=SocialUI::Other(state,session.Self()))){
        ShowStatusToast("Request changed   Hold F again");
        return;
    }
    // A player can always decline or stop, even if their partner has moved.
    if(state.status!=SocialStatus::None && (!incoming || panel.selected==1)){
        if(incoming)session.DeclineSocial(state.serial);
        else session.CancelSocial(state.serial);
        return;
    }
    Pose peer;
    glm::dvec3 delta;
    if(!SocialPeer(panel.target,peer,delta) || panel.name!=session.PlayerName(panel.target)){
        ShowStatusToast("Player no longer available");
        return;
    }
    const auto action=incoming?state.action:panel.selected==0?SocialAction::HoldHands:
                      panel.selected==1?SocialAction::Kiss:SocialAction::Procreate;
    if(action!=SocialAction::HoldHands && !SocialUI::Adults(astronaut.style,peer.style)){
        ShowStatusToast("Both players need adult avatars");
        return;
    }
    if(action==SocialAction::Procreate && !incoming && (companion.species || !CompanionInReach())){
        ShowStatusToast(companion.species?"You already have a companion":"Stand on dry ground or a ship deck");
        return;
    }
    const bool sent=incoming?session.AcceptSocial(state.serial):session.RequestSocial(panel.target,action);
    if(!sent)ShowStatusToast("Player unavailable");
}

void WindowManager::SyncSocial(float seconds){
    using namespace Multiplayer;
    socialMotion={};
    const auto self=session.Self();
    const auto state=session.SocialOf(self);
    const bool changed=state.serial!=socialSerial || state.status!=socialStatus;
    const auto previous=socialStatus;
    const auto previousSerial=socialSerial;
    socialStatus=state.status;
    socialSerial=state.serial;
    if(socialPanel.open && (state.status!=socialPanel.state.status || state.serial!=socialPanel.state.serial ||
       !session.PlayerConnected(socialPanel.target)))EndShipFocus();
    if(changed)sceneCacheValid=false;
    if(session.ConsumeNewBaby()){
        // Only the requester receives the one-shot event after completion.
        // A declined, interrupted or expired invitation never creates a baby.
        if(!companion.species)AdoptBaby((previousSerial&1)?Hybrid::babyGirl:Hybrid::babyBoy);
    }else if(changed && state.status==SocialStatus::None && session.Connected()){
        ShowStatusToast(previous==SocialStatus::Pending?"Request closed":"Interaction ended");
    }
    if(state.status==SocialStatus::None)return;
    const bool leader=self==state.initiator;
    const unsigned other=SocialUI::Other(state,self);
    Pose peer;
    glm::dvec3 delta;
    if(!SocialPeer(other,peer,delta) || (state.action!=SocialAction::HoldHands &&
       !SocialUI::Adults(astronaut.style,peer.style)) ||
       (leader && state.action==SocialAction::Procreate && (companion.species || !CompanionInReach()))){
        session.CancelSocial(state.serial);
        return;
    }
    if(changed){
        const std::string action=SocialUI::Name(state.action),name=session.PlayerName(other);
        if(state.status==SocialStatus::Pending){
            ShowStatusToast(leader?action+" request sent to "+name+"   Hold F to cancel":
                             name+" requests "+action+"   Hold F to accept or decline");
            speedToastUntil=glfwGetTime()+std::max(1.,SocialRequestSeconds-state.elapsed);
        }else if(state.action==SocialAction::HoldHands){
            ShowStatusToast((leader?"Leading ":"Following ")+name+"   Hold F to let go");
        }else ShowStatusToast(name+"   "+action+"   Hold F to stop");
        if(RescueDeck())nextFlightStatus=speedToastUntil;
    }
    if(state.status!=SocialStatus::Active || seconds<=0 ||
       (leader && state.action==SocialAction::HoldHands) || state.action==SocialAction::Procreate)return;
    const bool deck=RescueDeck();
    const auto up=deck?glm::dvec3(0,1,0):glm::normalize(SuitInteractionPoint());
    const auto flat=delta-up*glm::dot(up,delta);
    const auto distance=glm::length(flat);
    const auto scale=.5*(AstronautMesh::Scale(astronaut.style)+AstronautMesh::Scale(AstronautMesh::Style(peer.style)));
    const double separation=state.action==SocialAction::Kiss?.72:std::max(.68,.95*scale);
    if(distance<=separation)return;
    // Express the desired world motion as ordinary walk input. The normal
    // gait, gravity, contacts and terrain solver still own all displacement.
    auto forward=glm::dvec3(glm::transpose(deck?shipAxes:LandingFrame())*cameraFront);
    forward-=up*glm::dot(up,forward);
    if(glm::length(forward)<.001)return;
    forward=glm::normalize(forward);
    const double speed=std::min(state.action==SocialAction::Kiss?1.15:4.3,5.*(distance-separation));
    socialMotion=glm::vec2(glm::dot(flat,glm::cross(forward,up)),glm::dot(flat,forward))*float(speed/distance);
}

glm::vec2 WindowManager::SocialWalk(glm::vec2 input,bool& run){
    using namespace Multiplayer;
    if(socialStatus!=SocialStatus::Active)return input;
    const auto state=session.SocialOf(session.Self());
    if(state.status!=SocialStatus::Active || state.serial!=socialSerial)return input;
    run=false;
    if(state.action==SocialAction::HoldHands && state.initiator==session.Self())return input;
    if(glm::length(input)>.01f){
        session.CancelSocial(state.serial);
        return input;
    }
    run=glm::length(socialMotion)>1.55f;
    return socialMotion/(run?4.3f:1.55f);
}

void WindowManager::ApplySocialPose(SuitPhysics::Pose* deckBones){
    using namespace Multiplayer;
    if(socialStatus==SocialStatus::None)return;
    const auto self=session.Self();
    const auto state=session.SocialOf(self);
    if(state.status==SocialStatus::None || (state.status==SocialStatus::Pending && self!=state.initiator))return;
    Pose peer;
    glm::dvec3 delta;
    if(SocialPeer(SocialUI::Other(state,self),peer,delta))
        astronaut.PoseSocial(state,self,glm::vec3(delta),AstronautMesh::Style(peer.style),deckBones);
}
