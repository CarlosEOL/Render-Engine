namespace HubCommand {
inline double Closing(const ShipState& hub,const ShipState& ship){
    const auto delta=ship.position-hub.position;
    return glm::dot(hub.velocity-ship.velocity,delta)/std::max(1.,glm::length(delta));
}
inline auto Traffic(const ShipState& hub,const std::vector<ShipState>& ships){
    std::vector<const ShipState*> list;
    for(const auto& s:ships)if(Contact(hub,s))list.push_back(&s);
    std::sort(list.begin(),list.end(),[&](const auto* a,const auto* b){
        const bool arriving=!a->Moored() && Closing(hub,*a)>.5;
        if(arriving!=(!b->Moored() && Closing(hub,*b)>.5))return arriving;
        return glm::distance(a->position,hub.position)<glm::distance(b->position,hub.position);
    });
    return list;
}
}

unsigned WindowManager::HubTarget(unsigned hub)const{
    if(hub>=Multiplayer::MaxShips)return Multiplayer::MaxShips;
    return session.Active()?session.HubTarget(hub):hubBatteries[Multiplayer::ShipSlot(hub)].target;
}

void WindowManager::CommandKey(int key){
    using namespace Multiplayer;
    auto& h=concourse;
    sceneCacheValid=false;
    if(key==GLFW_KEY_ESCAPE || key==GLFW_KEY_E || key==GLFW_KEY_F || RescueBusy() ||
       fallingSuit.downed || HubCommand::DeskAt(fallingSuit.boots.pelvis)<0){
        h.kiosk=-1;h.armUntil=0;h.noticeUntil=0;return;
    }
    const auto ships=WorldShips();
    const auto* hub=HubDeck::Find(ships,h.hub);
    if(!hub || session.ShipGeneration(h.hub)!=h.generation){h.kiosk=-1;return;}
    const auto list=HubCommand::Traffic(*hub,ships);
    const auto selected=std::find_if(list.begin(),list.end(),[&](const auto* s){return s->owner==h.track;});
    const bool previous=key==GLFW_KEY_W || key==GLFW_KEY_UP;
    if(!key || previous || key==GLFW_KEY_S || key==GLFW_KEY_DOWN){
        h.armUntil=0;h.noticeUntil=0;
        if(list.empty()){h.track=MaxShips;return;}
        const int n=int(list.size());
        int index=selected==list.end()?0:(int(selected-list.begin())+(previous?n-1:1))%n;
        if(!key && HubCommand::DeskAt(fallingSuit.boots.pelvis)==1){
            for(int i=0;i<n;++i)if(list[i]->owner==HubTarget(h.hub))index=i;
        }
        h.track=list[index]->owner;
        h.trackGeneration=session.ShipGeneration(h.track);
        return;
    }
    const bool clear=key==GLFW_KEY_BACKSPACE;
    const bool arm=key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER;
    if(!arm && !clear && key!=GLFW_KEY_Y)return;
    if(session.Active() && ShipPlayer(h.hub)!=session.Self()){HubNotice("Only the hub owner can direct fire");return;}
    const auto now=glfwGetTime();
    if(!clear){
        if(selected==list.end() || h.trackGeneration!=session.ShipGeneration(h.track)){
            h.armUntil=0;HubNotice("Contact lost    Select a ship");return;
        }
        const auto& ship=**selected;
        if(!HubCommand::CanTrack(*hub,ship) ||
           (session.Active()?session.HubProtected(h.hub,ship.owner):ship.pilot!=MaxPlayers)){
            h.armUntil=0;HubNotice("Protected or outside the 10 km tracking zone");return;
        }
        if(arm){h.noticeUntil=0;h.armUntil=now+5.;return;}
        if(now>=h.armUntil)return;
    }
    h.armUntil=0;h.noticeUntil=0;
    const auto id=clear?MaxShips:h.track;
    if(session.Active()){
        if(!session.Designate(h.hub,h.generation,id,clear?0:h.trackGeneration))
            HubNotice("Contact changed    Select the ship again");
    }else hubBatteries[ShipSlot(h.hub)].target=id;
}

void WindowManager::UpdateHubBatteries(){
    using namespace Multiplayer;
    // Network play always consumes authoritative shot events. Never carry
    // a solo lock over to a new server or a reused local deployment slot.
    const auto now=glfwGetTime();
    for(unsigned i=0;i<hubBatteries.size();++i){
        auto& battery=hubBatteries[i];
        if(battery.target>=MaxShips)continue;
        const auto slot=ShipSlot(battery.target);
        auto& target=unattended[slot];
        const auto& hub=unattended[i];
        if(session.Active() || !fleetSlots.IsShip(i) || !fleetSlots.IsShip(slot) ||
           target.owner!=battery.target || target.pilot!=MaxPlayers || hub.body<0 ||
           !HubCommand::CanTrack(hub,target)){
            battery.target=MaxShips;continue;
        }
        if(now<battery.firedAt+HubCommand::interval || glm::distance(hub.position,target.position)>PulseRange)continue;
        const auto shot=HubCommand::Fire(hub,target,WorldShips());
        if(shot.target!=battery.target)continue;
        battery.shot=shot;battery.firedAt=now;
        LocalEffect(PlanetAudio::Effect::Pulse,shot.system,shot.body,shot.start);
        LocalEffect(PlanetAudio::Effect::Impact,shot.system,shot.body,shot.end);
        target.health=std::max(0.f,target.health-PulseDamage);
        if(target.health<=.25f)target.powered=0;
        if(target.health<=0){
            if(concourse.hub==hub.owner)HubNotice("Target destroyed    Batteries standing by");
            ShipDestroyed(target);ForgetShip(slot);
        }
    }
}
