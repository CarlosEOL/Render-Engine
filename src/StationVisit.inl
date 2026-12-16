#include "HubDeck.h"
#include "StationShop.h"

namespace HubDeck {
inline constexpr const char* names[]={"Shipyard","Galley","Drinks","Boutique","Suit livery","Helmets",
    "Armour","Changing pod","Equipment locker","Suit service","Market","Port directory"};
inline const Multiplayer::ShipState* Find(const std::vector<Multiplayer::ShipState>& ships,unsigned id){
    for(const auto& ship:ships)if(ship.owner==id)return &ship;
    return nullptr;
}
inline const Multiplayer::ShipState* Occupant(const std::vector<Multiplayer::ShipState>& ships,unsigned hub,int port){
    for(const auto& ship:ships)if(ship.stationParent==hub && ship.stationPort==port && ship.health>0)return &ship;
    return nullptr;
}
struct List {
    std::array<unsigned,StationShop::products.size()> items{};
    int count=0;
    List(int kiosk,unsigned owned){
        if(kiosk==11){count=Multiplayer::HubPorts;return;}
        if(kiosk==10){count=2;return;}
        for(unsigned i=0;i<StationShop::products.size();++i)
            if(StationShop::Available(i,kiosk,owned))items[count++]=i;
    }
};
}

std::uint8_t WindowManager::StationOutfit()const{
    auto mask=session.Active()?session.StationOutfit():soloKit.outfit;
    if(!concourse.Inside() && (mask&6)==6)mask&=~6;
    return mask;
}

float WindowManager::StrideScale(){
    const auto armor=(StationOutfit()>>3)&3;
    const auto& kit=Kit();
    const auto now=glfwGetTime();
    return (armor==1?1.08f:armor==2?.94f:1.f)*(kit.meal>now?1.12f:1.f)*(kit.drink>now?1.08f:1.f);
}

void WindowManager::HubNotice(std::string text){
    if(!concourse.Inside()){ShowStatusToast(text);return;}
    concourse.notice=std::move(text);
    concourse.noticeUntil=glfwGetTime()+3.5;
}

void WindowManager::EnterHub(const Multiplayer::ShipState& hub,int dockPort){
    if(pilot.Active()){
        if(!fallingSuit.Begin(pilot,cabin,heading,true))return;
        EndShipFocus();EndPilotLook();
        StoreShip();
        session.RequestPilot(Multiplayer::MaxShips);
        pilot={};replica=pilotPending=false;riding=Multiplayer::MaxShips;boardedGeneration=0;
        dock={};
    }
    CancelPlacement();
    concourse={};
    concourse.hub=hub.owner;concourse.generation=session.ShipGeneration(hub.owner);
    const auto entry=dockPort<0?HubDeck::Point(3.7,1.8):HubDeck::axes[dockPort]*30.;
    auto& boots=fallingSuit.boots;
    boots={};boots.owner=int(hub.owner);boots.generation=concourse.generation;
    boots.contact=1;
    boots.pelvis=HubDeck::Lift(entry,.88);
    boots.view=glm::mat3(ShipFrame(hub.body,simulationTime))*hub.axes;
    const auto target=dockPort<0?HubDeck::Point(0,12):HubDeck::Point(0,0);
    cameraUp=boots.view[1];
    cameraFront=boots.view*glm::vec3(HubDeck::Lift(glm::normalize(target-entry),0));
    evaTurn={};packThrust=0;
    fieldOfView=cabin.thirdPerson?54.f:72.f;
    WalkHub(hub,0,{},false);
    SyncCameraAngles();UpdatePlaybackControls();
    speedToastUntil=0;
    HubNotice("Concourse   Approach a counter and press F");
}

void WindowManager::WalkHub(const Multiplayer::ShipState& hub,float dt,glm::vec2 input,bool run){
    auto& b=fallingSuit.boots;
    const auto look=glm::transpose(b.view)*cameraFront;
    const auto frame=ShipFrame(hub.body,simulationTime);
    b.view=glm::mat3(frame)*hub.axes;
    cameraFront=glm::normalize(b.view*look);
    cameraUp=b.view[1];
    auto& gait=b.suit;
    gait.style=astronaut.style;
    const auto now=glfwGetTime();
    gait.strideScale=StrideScale();
    const auto step=gait.Advance(dt,input,HullWalk::Flat(look),run,9.81f,0,
        [](glm::vec2){return 0.f;},!cabin.thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
    const auto start=HubDeck::Flat(b.pelvis);
    const auto point=HubDeck::Walk(start,glm::dvec2(step));
    const auto accepted=glm::vec2(point-start);
    gait.ConstrainMotion(step,accepted);
    const float distance=glm::length(accepted);
    b.gait=std::fmod(b.gait+4.f*distance,RingDrive::turn);
    b.pelvis=HubDeck::Lift(point,gait.Height());
    const auto basis=glm::dmat3(hub.axes);
    const auto offset=basis*b.pelvis;
    fallingSuit.position=hub.position+offset;
    fallingSuit.velocity=HullWalk::Velocity(hub,false,offset)+basis*HubDeck::Lift(glm::dvec2(gait.Velocity()),0);
    if(dt>0)PlayFootfall(gait.Footfall(),gait.RunningStep(),distance,dt);
    if(concourse.kiosk>=0 && HubDeck::Counter(point)!=concourse.kiosk){
        concourse.kiosk=-1;concourse.fitting=Concourse::Off;
    }
    nextFlightStatus=now+1;
    UpdateDropView();
}

void WindowManager::TransferHub(const Multiplayer::ShipState& hub,int port,bool toSpace){
    using namespace Multiplayer;
    const auto ships=WorldShips();
    const auto* occupant=HubDeck::Occupant(ships,hub.owner,port);
    if(!toSpace && occupant && !Station(occupant->variant)){
        if(occupant->health<=.25f || !ShipAllowed(occupant->owner)){
            HubNotice("Boarding unavailable   Check crew clearance");return;
        }
        const auto s=*occupant;
        const bool third=cabin.thirdPerson;
        LeaveAstronaut(true);
        cameraFront=glm::mat3(ShipFrame(s.body,simulationTime))*s.axes[2];
        EnterCabin(s,{0,ExplorerCabin::sill+.86f},third);
        ShowStatusToast("Aboard   Alt+E at the rear airlock returns to the concourse");
        nextFlightStatus=glfwGetTime()+3.;
        return;
    }
    // A clear EVA egress above the arm, short of the mating face and
    // beyond the communications masts. Inherit the hub's velocity here.
    const auto radial=StationDock::Direction(hub,port);
    const auto axes=glm::dmat3(hub.axes);
    const auto offset=axes*(radial*332.+glm::dvec3(0,26,0));
    const auto point=hub.position+offset;
    for(const auto& s:ships)if(s.owner!=hub.owner && s.body==hub.body && s.system==hub.system &&
        ShipDeployment::Envelope(s).Contains(point,1.5)){
        HubNotice("Airlock obstructed   Try another port");return;
    }
    concourse={};
    fallingSuit.boots={};
    fallingSuit.position=point;
    fallingSuit.velocity=HullWalk::Velocity(hub,false,offset);
    const auto basis=ShipFrame(hub.body,simulationTime)*axes;
    cameraFront=glm::vec3(basis*glm::normalize(radial-glm::dvec3(0,.68,0)));
    cameraUp=glm::vec3(basis[1]);
    if(!suitFlight)orbitAutoPack=true;
    suitFlight=true;
    engineMenu.Check(1461,true);
    nextFlightStatus=glfwGetTime()+3.;
    SyncCameraAngles();UpdateDropView();
    ShowStatusToast("EVA   Alt+E near the arm to return");
}

bool WindowManager::ApplyHaircut(unsigned body,unsigned cut){
    if(body>=astronaut.haircuts.size() || cut>=CrewStyles::Count)return false;
    astronaut.haircuts[body]=std::uint8_t(cut);
#ifdef _WIN32
    // Hidden capture and test windows must not edit the player's profile.
    if(saveAppearance){
        const auto file=PlayerSettingsPath(true);
        return !file.empty() && WritePrivateProfileStringW(L"Appearance",body?L"FemaleHair":L"MaleHair",
                                                          std::to_wstring(cut).c_str(),file.c_str());
    }
#endif
    return true;
}

bool WindowManager::StationKey(int key,int mods){
    using namespace Multiplayer;
    auto& h=concourse;
    if(inventoryOpen || engineMenu.Open() || mainMenu.Visible())return false;
    const bool transfer=key==GLFW_KEY_E && (mods&GLFW_MOD_ALT);
    if(!h.Inside()){
        if(!transfer || RescueBusy() || session.SalePending() || shipFocus)return false;
        const int system=inStarSystem?activeSystemTarget:0;
        if(pilot.Active() && pilot.stationParent<MaxShips){
            if(!cabin.walking || cabin.helmSeated || !cabin.AtDoor() || cabin.passenger>=0 ||
               cabin.pendingSeat>=0 || cabin.amenities.Busy() || cabin.downed || cabin.ring.aboard){
                ShowStatusToast("Walk to the rear airlock for station transit");return true;
            }
            const auto ships=WorldShips();
            if(auto* s=HubDeck::Find(ships,pilot.stationParent);s && HubDeck::Present(*s,system,pilot.body))
                EnterHub(*s,pilot.stationPort);
            else ShowStatusToast("No concourse at this berth");
            return true;
        }
        if(!fallingSuit.Active() || fallingSuit.downed)return false;
        for(const auto& hub:WorldShips())if(HubDeck::Present(hub,system,fallingSuit.body)){
            const auto offset=fallingSuit.position-hub.position;
            if(!HubDeck::AtLift(glm::transpose(glm::dmat3(hub.axes))*offset))continue;
            if(glm::distance(fallingSuit.velocity,HullWalk::Velocity(hub,false,offset))>12.){
                ShowStatusToast("Match station velocity before entering");return true;
            }
            EnterHub(hub);return true;
        }
        ShowStatusToast("Approach the tower or a numbered docking arm");return true;
    }
    if(session.SalePending() && (h.kiosk>=0 || key==GLFW_KEY_E || key==GLFW_KEY_F))return true;
    if(h.kiosk>=0){
        const int k=h.kiosk;
        const HubDeck::List list(k,session.Active()?session.StationOwned():soloKit.owned);
        if(k==7 && h.selection<2 && (key==GLFW_KEY_H || (key==GLFW_KEY_ESCAPE && h.fitting==Concourse::Hair))){
            if(h.fitting==Concourse::Hair)h.fitting=h.previousMirror;
            else{
                h.previousMirror=h.fitting;
                h.fitting=Concourse::Hair;
                h.haircut=astronaut.Haircut(h.selection);
                h.turn=0;
            }
            h.noticeUntil=0;
            sceneCacheValid=false;
            return true;
        }
        if(key==GLFW_KEY_ESCAPE || key==GLFW_KEY_E || key==GLFW_KEY_F){
            h.kiosk=-1;h.fitting=Concourse::Off;return true;
        }
        if(key==GLFW_KEY_V && k>=3 && k<=8 && h.fitting!=Concourse::Hair){
            if(!h.fitting)h.fitting=Concourse::CloseUp;
            else if(k==7 && h.fitting==Concourse::CloseUp && h.selection<2){
                h.fitting=Concourse::BaseLayer;h.turn=0;
            }
            else h.fitting=Concourse::Off;
            sceneCacheValid=false;return true;
        }
        if(!list.count)return true;
        if(h.Unhelmeted() &&
           (key==GLFW_KEY_A || key==GLFW_KEY_D || key==GLFW_KEY_LEFT || key==GLFW_KEY_RIGHT)){
            const auto step=key==GLFW_KEY_A || key==GLFW_KEY_LEFT?-1.f:1.f;
            h.turn=std::remainder(h.turn+step*glm::radians(45.f),glm::two_pi<float>());
            sceneCacheValid=false;
            return true;
        }
        h.selection=std::clamp(h.selection,0,list.count-1);
        if(h.fitting==Concourse::Hair){
            if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER){
                // Use the station's normal body selection transaction. The
                // cut is cosmetic and stays local until acceptance.
                StationOrder(list.items[h.selection]);
            }else if(key==GLFW_KEY_UP || key==GLFW_KEY_W || key==GLFW_KEY_DOWN || key==GLFW_KEY_S){
                const bool previous=key==GLFW_KEY_UP || key==GLFW_KEY_W;
                h.haircut=(h.haircut+(previous?CrewStyles::Count-1:1))%CrewStyles::Count;
                h.noticeUntil=0;
            }
            sceneCacheValid=false;
            return true;
        }
        if(key==GLFW_KEY_UP || key==GLFW_KEY_W)h.selection=(h.selection+list.count-1)%list.count;
        if(key==GLFW_KEY_DOWN || key==GLFW_KEY_S)h.selection=(h.selection+1)%list.count;
        if(h.fitting==Concourse::BaseLayer && h.selection>=2)h.fitting=Concourse::CloseUp;
        sceneCacheValid=false;
        if(key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER){
            if(k==11){
                h.route=h.selection;h.kiosk=-1;
                HubNotice("Route set to port "+HubDeck::Number(h.route));
            }else if(k==10){
                h.kiosk=-1;
                if(!h.selection)HubNotice((session.Active()?session.Balance():offlineWallet).Label());
                else{
                    const auto& hand=surfaceVehicles[cargoSlot];
                    if(!hand.held || !Economy::Price(hand.model))HubNotice("Hold a market item to sell");
                    else RequestSale({Economy::Action::Held,unsigned(hand.model)});
                }
            }else StationOrder(list.items[h.selection]);
        }
        return true;
    }
    if(key==GLFW_KEY_F || key==GLFW_KEY_E){
        const auto p=HubDeck::Flat(fallingSuit.boots.pelvis);
        const int port=HubDeck::Port(p);
        if(port>=0){
            const auto ships=WorldShips();
            if(const auto* s=HubDeck::Find(ships,h.hub))TransferHub(*s,port,transfer);
        }else if(const auto k=HubDeck::Counter(p);k>=0){
            h.kiosk=k;h.selection=k==7 && astronaut.style==AstronautMesh::Style::Woman?1:0;
            h.noticeUntil=0;suitMap.visible=false;
        }else HubNotice("Move closer to a counter or a numbered lift");
        return true;
    }
    if(key==GLFW_KEY_TAB || key==1460 || key==GLFW_KEY_P || key==1447 || key==GLFW_KEY_Z ||
       key==GLFW_KEY_C || key==1461 || key==GLFW_KEY_J || key==GLFW_KEY_SPACE ||
       key==1459 || (key==GLFW_KEY_D && (mods&GLFW_MOD_ALT))){
        HubNotice("Use a numbered lift to return to EVA");return true;
    }
    return false;
}

void WindowManager::StationOrder(unsigned item){
    if(!concourse.Inside() || concourse.kiosk<0 || session.SalePending() ||
       !StationShop::Available(item,concourse.kiosk,session.Active()?session.StationOwned():soloKit.owned))return;
    const bool hull=!StationShop::products[item].kiosk;
    const auto slot=hull?fleetSlots.Next():0u;
    if(hull && (slot>=VehicleSlots::capacity || !ShipQuotaAvailable(false,true))){
        HubNotice("A free fleet slot and space launch allowance are required");return;
    }
    const Economy::Order order{Economy::Action::Buy,item,slot,concourse.generation,concourse.hub};
    if(session.Active()){
        if(!session.Buy(order))HubNotice("Order unavailable   Check server connection");
        return;
    }
    const auto ships=WorldShips();
    if(auto* hub=HubDeck::Find(ships,concourse.hub)){
        StationReceipt(StationShop::Purchase(order,offlineWallet,soloKit.owned,soloKit.outfit,*hub,
            fallingSuit.boots.pelvis,ships,Multiplayer::ShipPlayer(LocalShipId(0))));
    }
}

void WindowManager::StationReceipt(const Economy::Receipt& receipt){
    using Economy::Result;
    const auto& order=receipt.order;
    if(order.item>=StationShop::products.size())return;
    if(receipt.result!=Result::Accepted){
        HubNotice(receipt.result==Result::Denied?"Insufficient credits":
                  receipt.result==Result::Limit?"Space fleet full":
                  receipt.result==Result::Occupied?"No unobstructed berth available":
                  receipt.result==Result::Missing?"Move closer to the counter":"Order declined");
        return;
    }
    const auto& item=StationShop::products[order.item];
    if(!concourse.fitting)concourse.kiosk=-1;
    const auto now=glfwGetTime();
    const std::string name=item.name;
    sceneCacheValid=false;
    if(!item.kiosk){
        const auto ships=WorldShips();
        const auto* hub=HubDeck::Find(ships,order.quantity);
        if(!hub || order.slot>=unattended.size()){
            HubNotice("Station left the area   Check the fleet list");return;
        }
        auto ship=StationShop::Delivery(receipt,*hub,Multiplayer::ShipPlayer(LocalShipId(0)));
        if(ship.owner>=Multiplayer::MaxShips)return;
        unattended[order.slot]=ship;
        fleetSlots.Add(order.slot,true);
        mooringPending[ship.owner]=now+.7;
        session.PublishShip(ship);
        concourse.route=ship.stationPort;
        concourse.occupied|=std::uint16_t(1u<<ship.stationPort);
        HubNotice(name+" delivered   Port "+HubDeck::Number(ship.stationPort));
        return;
    }
    auto& kit=Kit();
    if(item.kiosk==1){
        kit.meal=std::max(kit.meal,now)+300;
        HubNotice("Meal consumed   Faster strides for five minutes");
    }else if(item.kiosk==2){
        kit.drink=std::max(kit.drink,now)+180;
        HubNotice("Hydrated   Faster strides for three minutes");
    }else if(item.kiosk==9){
        kit.service=std::max(kit.service,now)+600;
        HubNotice("Pack calibrated   Faster EVA braking for ten minutes");
    }else{
        if(item.mask==1)astronaut.style=item.bits?AstronautMesh::Style::Woman:AstronautMesh::Style::Man;
        astronaut.outfit=StationOutfit();
        if(item.mask==1 && concourse.fitting==Concourse::Hair && item.bits==unsigned(concourse.selection)){
            const bool saved=ApplyHaircut(item.bits,concourse.haircut);
            HubNotice(saved?std::string(CrewStyles::names[item.bits][concourse.haircut])+"   Equipped":
                           "Equipped for this session only");
            return;
        }
        HubNotice(name+"   Equipped");
    }
}
