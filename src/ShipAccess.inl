#include "ShipReaders.h"

bool WindowManager::ShipAllowed(unsigned id)const{
    return !session.Active() || session.CanAccess(id,session.Self());
}

// E is also a roll key. Only consume it when looking at a closed door
// within suit reach. A tap cannot close a door on an approaching visitor.
bool WindowManager::OpenNearbyDoor(){
    if(!fallingSuit.Active() && !astronaut.active)return false;
    const auto eye=inStarSystem?starSystem.camera:cameraPos;
    FindSurfacePad(WorldShips(),eye);
    const bool gate=surfacePad.blastDoor;
    const bool use=surfacePad.ship<Multiplayer::MaxShips && !(gate?surfacePad.cargoOpen:surfacePad.open);
    if(use){
        surfacePad.focused=true;
        PressSurfacePad(gate?ShipAction::BlastDoor:ShipAction::Hatch);
    }
    surfacePad={};
    return use;
}

void WindowManager::FindSurfacePad(const std::vector<Multiplayer::ShipState>& ships,glm::dvec3 eye){
    using namespace Multiplayer;
    const auto previous=surfacePad;
    surfacePad.ship=MaxShips;
    const bool detached=fallingSuit.Active();
    if(pilot.Active() || driving || eva.active || RescueBusy() || (detached?fallingSuit.downed:
       !astronaut.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       !(inStarSystem?starSystem.IsLanded():landed)))return;
    const int body=detached?fallingSuit.body:inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto pelvis=detached?fallingSuit.position:SuitInteractionPoint();
    const auto frame=ShipFrame(body,simulationTime);
    const auto camera=glm::transpose(frame)*(eye-ShipCenter(body,simulationTime))*Astronomy::metresPerAu;
    const auto view=glm::mat3(glm::lookAt(glm::vec3(0),cameraFront,cameraUp))*glm::mat3(frame);
    int w,h;glfwGetWindowSize(window,&w,&h);
    const glm::vec2 size(w-scenePanel.Width(),h);
    float best=std::numeric_limits<float>::max();
    for(const auto& ship:ships){
        if((!detached && !ship.grounded) || Station(ship.variant) || ship.owner>=MaxShips ||
           !FleetCollision::Present(ship,inStarSystem?activeSystemTarget:0,body) ||
           !ShipAllowed(ship.owner) || glm::distance(pelvis,ship.position)>(ship.carrier?82.:9.))continue;
        const auto generation=session.ShipGeneration(ship.owner);
        if(previous.focused && (ship.owner!=previous.ship || generation!=previous.generation))continue;
        const auto local=glm::transpose(ship.axes);
        ExplorerInteraction::ExteriorPad aim{local*glm::vec3(camera-ship.position),
            local*glm::vec3(pelvis-ship.position),glm::transpose(view*ship.axes),fieldOfView};
        glm::vec2 anchor{};
        const bool gate=ship.carrier && aim.Gate(size,&anchor);
        if(previous.focused && previous.blastDoor!=gate)continue;
        if(!gate && !aim.Test(size,nullptr,&anchor))continue;
        const auto score=glm::distance(anchor,.5f*size);
        if(score>=best)continue;
        best=score;
        surfacePad={ship.owner,generation,previous.focused,ship.open!=0,ship.rampEnabled!=0,aim,gate,ship.cargoOpen!=0};
    }
}

void WindowManager::PressSurfacePad(ShipAction action){
    using namespace Multiplayer;
    const bool movingRamp=action==ShipAction::Ramp;
    const bool gate=action==ShipAction::BlastDoor;
    if(gate!=surfacePad.blastDoor || (!gate && !movingRamp && action!=ShipAction::Hatch))return;
    const auto id=surfacePad.ship;
    const bool detached=fallingSuit.Active();
    if(id>=MaxShips || !surfacePad.focused || !ShipAllowed(id) ||
       session.ShipGeneration(id)!=surfacePad.generation || pilot.Active() ||
       driving || eva.active || RescueBusy() || (detached?fallingSuit.downed:
       !astronaut.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       !(inStarSystem?starSystem.IsLanded():landed)))return;
    const int body=detached?fallingSuit.body:inStarSystem?starSystem.LandingBody():landedPlanet;
    for(const auto& ship:WorldShips()){
        if(ship.owner!=id || (!detached && !ship.grounded) || Station(ship.variant) ||
           !FleetCollision::Present(ship,inStarSystem?activeSystemTarget:0,body))continue;
        const auto inverse=glm::transpose(glm::dmat3(ship.axes));
        auto aim=surfacePad.aim;
        aim.pelvis=glm::vec3(inverse*((detached?fallingSuit.position:SuitInteractionPoint())-ship.position));
        int w,h;glfwGetWindowSize(window,&w,&h);
        if(gate){
            if(aim.Gate({w-scenePanel.Width(),h}) && surfacePad.cargoOpen==bool(ship.cargoOpen))
                OperateCargoGate(ship,aim.pelvis,false);
            return;
        }
        if(!aim.Test({w-scenePanel.Width(),h}))return;
        const bool folding=ship.variant==LyraHull;
        const bool enabled=movingRamp?ship.rampEnabled:ship.open;
        if(ship.grounded && ship.powered && !enabled){ShowStatusToast("Power off first");return;}
        const float progress=movingRamp?ship.ramp:ship.hatch;
        if(enabled!=(movingRamp?surfacePad.rampEnabled:surfacePad.open) || (enabled?progress<.999f:progress>.001f)){
            ShowStatusToast(movingRamp?"Wait for the ramp to stop":"Wait for the doors to stop");return;
        }
        // Check the whole sweep, including a suit still on the ground.
        ExplorerCabin sweep;
        sweep.ramp=1;
        const auto blocks=[&](glm::vec2 p){
            return (movingRamp || folding)?sweep.OnRamp(p):enabled && sweep.OnThreshold(p);
        };
        const auto obstructs=[&](glm::vec3 p){
            return p.y>ship.rampFoot-1.f && p.y<1.5f && blocks({p.x,p.z});
        };
        if(obstructs(aim.pelvis)){ShowStatusToast(movingRamp?"Step clear of the ramp":"Step clear of the doors");return;}
        for(const auto& visitor:session.Visitors()){
            const auto& p=visitor.pose;
            if(p.mode!=Pose::Suit || p.system!=ship.system || p.body!=body)continue;
            if((p.walking==id+1 && p.crew.y<6 && blocks({p.crew.x,p.crew.z})) ||
               (!p.walking && obstructs(glm::vec3(inverse*(p.position*Astronomy::metresPerAu-ship.position))))){
                ShowStatusToast(movingRamp?"Wait for the ramp to clear":"Wait for the doors to clear");return;
            }
        }
        // Let the server arbitrate even the owner's request.
        astronaut.panelGesture.Wrist();
        if(session.Active()){
            if(movingRamp && !folding)session.SetRamp(id,!enabled);
            else session.SetHatch(id,!enabled);
        }else if(id==LocalShipId(ShipSlot(id))){
            auto& hull=unattended[ShipSlot(id)];
            if(folding)hull.open=hull.rampEnabled=!enabled;
            else if(movingRamp)hull.rampEnabled=!enabled;
            else hull.open=!enabled;
        }
        sceneCacheValid=false;
        return;
    }
}

bool WindowManager::HasCrewCard()const{
    const auto& hand=surfaceVehicles[cargoSlot];
    if(hand.held && PickupMesh::Keycard(hand.model))return true;
    for(int i=0;i<SuitInventory::count;++i)if(PickupMesh::Keycard(astronaut.inventory.Item(i)))return true;
    return false;
}

unsigned WindowManager::NearbyReader()const{
    using namespace Multiplayer;
    if(!session.Connected() || driving || eva.active || RescueBusy())return MaxShips;
    if(pilot.Active()){
        if(!cabin.walking || cabin.passenger>=0 || cabin.downed)return MaxShips;
        return ShipReaders::WithinReach(cabin.Pelvis(),carrierHull)?ShipOwner():MaxShips;
    }
    const bool detached=fallingSuit.Active();
    if(!detached && (!astronaut.active || astronaut.Ragdoll() || astronaut.Recovering() ||
       !(inStarSystem?starSystem.IsLanded():landed)))return MaxShips;
    const int body=detached?fallingSuit.body:inStarSystem?starSystem.LandingBody():landedPlanet;
    const auto point=detached?fallingSuit.position:SuitInteractionPoint();
    unsigned result=MaxShips;
    float best=1e6f;
    for(const auto& ship:WorldShips()){
        if((!detached && !ship.grounded) || ship.InTransit() || !ship.health || ship.body!=body ||
           ship.system!=(inStarSystem?activeSystemTarget:0))continue;
        const auto delta=point-ship.position;
        if(glm::dot(delta,delta)>70.*70.)continue;
        const auto local=glm::transpose(ship.axes)*glm::vec3(delta);
        const auto consider=[&](const ShipReaders::Panel& panel){
            if(!ShipReaders::WithinReach(local,panel))return;
            const float d=glm::distance(local,panel.Face());
            if(d<best){best=d;result=ship.owner;}
        };
        consider(ShipReaders::Hull(false));
        if(ship.carrier)consider(ShipReaders::Cargo());
    }
    return result;
}

void WindowManager::ScanReader(unsigned id){
    using namespace Multiplayer;
    if(id>=MaxShips || id!=NearbyReader()){ShowStatusToast("Move closer to the card reader");return;}
    if(ShipAllowed(id)){ShowStatusToast("Ship access active");return;}
    if(!HasCrewCard()){ShowStatusToast("Tab   Gear    Equip a keycard or wear it on your suit");return;}
    if(reader.request==id && glfwGetTime()-reader.started<2.)return;
    const auto pending=session.PendingCard(id);
    if(pending<MaxPlayers && pending!=session.Self()){
        ShowStatusToast("Scanner busy   Try again after the current request");return;
    }
    if(pending!=session.Self())session.ScanCard(id);
    if(pilot.Active())cabin.gesture.Wrist();
    else astronaut.panelGesture.Wrist();
    reader.request=id;
    reader.generation=session.ShipGeneration(id);
    reader.started=glfwGetTime();
    reader.acknowledged=pending==session.Self();
    reader.noticeUntil=0;
    sceneCacheValid=false;
}

enum class ReaderEntrance { Closed, Hatch, Cargo };
static ReaderEntrance OpenReaderEntrance(const Multiplayer::ShipState& ship,glm::dvec3 pelvis){
    const auto local=glm::transpose(ship.axes)*glm::vec3(pelvis-ship.position);
    if(ship.carrier && ShipReaders::WithinReach(local,ShipReaders::Cargo()))
        return ship.GateReady()?ReaderEntrance::Cargo:ReaderEntrance::Closed;
    return ship.open && ship.hatch>=.999f?ReaderEntrance::Hatch:ReaderEntrance::Closed;
}

bool WindowManager::ReaderKey(int key,int mods){
    using namespace Multiplayer;
    if(!session.Connected() || mainMenu.Visible() || EditingText() || engineMenu.Open())return false;
    if((key==GLFW_KEY_PAGE_UP || key==GLFW_KEY_PAGE_DOWN) && reader.ownerShip<MaxShips){
        const auto ship=reader.ownerShip;
        const auto guest=reader.guest;
        if(guest>=MaxPlayers || session.PendingCard(ship)!=guest || ShipPlayer(ship)!=session.Self())return true;
        const bool allow=key==GLFW_KEY_PAGE_UP;
        session.DecideCard(ship,guest,allow);
        ShowStatusToast(session.PlayerName(guest)+(allow?"   Access approved":"   Request declined"));
        reader.ownerShip=MaxShips;
        return true;
    }
    if(key!=GLFW_KEY_E || placement.Active())return false;
    const auto id=NearbyReader();
    if(id>=MaxShips)return false;
    if(ShipPlayer(id)==session.Self() && (mods&GLFW_MOD_SHIFT)){
        session.RevokeCards(id);
        ShowStatusToast("Ship guest access cleared");
        return true;
    }
    if(!ShipAllowed(id)){
        // Plain E is for passage. Shift+E still requests crew privileges.
        if(!(mods&GLFW_MOD_SHIFT)){
            if(pilot.Active() && (cabin.Inside() || cabin.open || cabin.loading))return false;
            if(!pilot.Active()){
                const auto ship=session.ShipById(id);
                const auto point=fallingSuit.Active()?fallingSuit.position:SuitInteractionPoint();
                if(ship && OpenReaderEntrance(*ship,point)!=ReaderEntrance::Closed)
                    return !fallingSuit.Active() && BoardNearby(true);
            }
        }
        ScanReader(id);
        return true;
    }
    const auto& hand=surfaceVehicles[cargoSlot];
    if(!pilot.Active() && hand.held && PickupMesh::Keycard(hand.model))
        return BoardNearby(true);
    return false;
}

void WindowManager::UpdateReaders(){
    using namespace Multiplayer;
    const auto self=session.Self();
    if(!session.Connected() || self>=MaxPlayers){reader={};return;}
    reader.ownerShip=MaxShips;
    for(unsigned slot=0;slot<VehiclesPerPlayer;++slot){
        const unsigned id=ShipId(self,slot);
        const auto guest=session.PendingCard(id);
        if(guest>=MaxPlayers)continue;
        reader.ownerShip=id;
        reader.guest=guest;
        break;
    }
    const auto ship=reader.request;
    if(ship>=MaxShips)return;
    const double now=glfwGetTime();
    if(session.ShipGeneration(ship)!=reader.generation)reader.notice="Ship no longer available";
    else if(ShipAllowed(ship))reader.notice="Access granted   E   Board at the crew ramp";
    else if(session.PendingCard(ship)==self && now-reader.started<32.){reader.acknowledged=true;return;}
    else if(reader.acknowledged)reader.notice="Ship access declined or expired";
    else if(now-reader.started>3.)reader.notice="No response   Return to the reader and scan again";
    else return;
    reader.noticeUntil=now+3.;
    reader.request=MaxShips;
    sceneCacheValid=false;
}

std::string WindowManager::ReaderMessage()const{
    using namespace Multiplayer;
    if(!session.Connected() || EditingText() || mainMenu.Visible() || engineMenu.Open())return {};
    if(reader.ownerShip<MaxShips){
        std::string hull=session.ShipNickname(reader.ownerShip);
        if(hull.empty()){
            const auto s=session.ShipById(reader.ownerShip);
            hull=s?SpawnCatalog::ShipName(s->variant?SpawnCatalog::VariantId(s->variant):
                s->carrier?SpawnCatalog::Carrier:s->fighter?SpawnCatalog::Fighter:SpawnCatalog::Ship):"Ship";
        }
        return session.PlayerName(reader.guest)+" requests full access   /   "+hull+" #"+
            std::to_string(ShipSlot(reader.ownerShip)+1)+"   PgUp  Allow    PgDn  Deny";
    }
    if(reader.noticeUntil>glfwGetTime())return reader.notice;
    if(reader.request<MaxShips)return reader.acknowledged?"Card read   Waiting for ship owner":"Scanning keycard...";
    if(shipFocus)return {};
    const auto id=NearbyReader();
    if(id>=MaxShips)return {};
    if(ShipPlayer(id)==session.Self())return "Owner   Shift + E   Revoke guest access";
    if(ShipAllowed(id))return pilot.Active()?"Ship access granted":"Access granted   E   Board at the crew ramp";
    if(pilot.Active() && (cabin.Inside() || cabin.open || cabin.loading))
        return HasCrewCard()?"Visitor   Shift + E   Request crew access":"Visitor   Keycard required for crew access";
    if(!pilot.Active()){
        const auto ship=session.ShipById(id);
        const auto point=fallingSuit.Active()?fallingSuit.position:SuitInteractionPoint();
        const auto entry=ship?OpenReaderEntrance(*ship,point):ReaderEntrance::Closed;
        if(entry!=ReaderEntrance::Closed){
            std::string hint=fallingSuit.Active()?"Fly through the opening":
                entry==ReaderEntrance::Cargo?"Walk through the cargo gate":"E   Board";
            if(HasCrewCard())hint+="    Shift + E   Request crew access";
            return hint;
        }
    }
    if(!HasCrewCard())return "Locked    Tab / Gear    Equip or wear a keycard";
    return "E   Scan keycard    Hold F   Reader";
}

void WindowManager::DrawReaderMessage(const std::string& text,float width,float height){
#ifdef _WIN32
    auto& tag=cardPrompt;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    if(tag.label!=text || tag.dpi!=dpi){
        std::vector<unsigned char> pixels;
        if(!BuildToastTexture(text,dpi,tag.width,tag.height,pixels,16))return;
        UploadPanel(tag.texture,tag.width,tag.height,pixels);
        tag.label=text;tag.dpi=dpi;
    }
    const float scale=glm::min(1.f,.94f*width/std::max(1,tag.width));
    glUniform4f(glGetUniformLocation(overlayProgram,"bounds"),0,-.74f,scale*tag.width/width,scale*tag.height/height);
    glUniform1f(glGetUniformLocation(overlayProgram,"opacity"),1);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
#endif
}
