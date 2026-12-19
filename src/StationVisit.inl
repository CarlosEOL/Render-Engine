#include "HubDeck.h"
#include "StationShop.h"

namespace HubDeck {
inline constexpr const char* names[]={"Shipyard","Galley","Drinks","Boutique","Suit livery","Helmets",
    "Armour","Changing pod","Equipment locker","Suit service","Market","Port directory"};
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
    return session.Active()?session.StationOutfit():soloKit.outfit;
}

float WindowManager::StrideScale(){
    const auto armor=(StationOutfit()>>3)&3;
    const auto& kit=Kit();
    const auto now=glfwGetTime();
    return AthleticScale()*(armor==1?1.08f:armor==2?.94f:1.f)*(kit.meal>now?1.12f:1.f)*(kit.drink>now?1.08f:1.f);
}

void WindowManager::HubNotice(std::string text){
    if(!concourse.Inside()){ShowStatusToast(text);return;}
    concourse.notice=std::move(text);
    concourse.noticeUntil=glfwGetTime()+3.5;
}

void WindowManager::EnterHub(const Multiplayer::ShipState& hub,int dockPort,bool transit){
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
    concourse.route=dockPort;
    if(dockPort>=0)concourse.occupied=std::uint16_t(1u<<dockPort);
    const auto entry=dockPort<0?HubDeck::Point(3.7,1.8):HubDeck::axes[dockPort]*30.;
    auto& boots=fallingSuit.boots;
    boots={};boots.owner=int(hub.owner);boots.generation=concourse.generation;
    boots.contact=1;
    evaTurn={};packThrust=0;
    if(transit)return;
    boots.pelvis=HubDeck::Lift(entry,.88);
    boots.view=glm::mat3(ShipFrame(hub.body,simulationTime))*hub.axes;
    const auto target=dockPort<0?HubDeck::Point(0,12):HubDeck::Point(0,0);
    cameraUp=boots.view[1];
    cameraFront=boots.view*glm::vec3(HubDeck::Lift(glm::normalize(target-entry),0));
    fieldOfView=cabin.thirdPerson?54.f:72.f;
    WalkHub(hub,0,{},false);
    SyncCameraAngles();UpdatePlaybackControls();
    speedToastUntil=0;
    HubNotice(dockPort<0?"Concourse   Approach a counter and press F":
              "Concourse   Return at port "+HubDeck::Number(dockPort));
}

// Pressure car coordinates run from the concourse (+0) to the cabin (+6).
// The carriage follows the rigid docking tree, including any intervening
// modules. Both thresholds coincide with the original walk planes.
namespace HubDeck {
constexpr double carCentre=3.45,shipThreshold=ExplorerCabin::innerStop+.15f;
inline glm::dmat3 PortBasis(int port){
    const auto outward=Lift(axes[port],0);
    const glm::dvec3 up(0,1,0);
    return {glm::cross(up,outward),up,outward};
}
inline glm::mat2 DeckRotation(glm::dmat3 basis){
    return {glm::vec2(Flat(basis[0])),glm::vec2(Flat(basis[2]))};
}
}

void WindowManager::StartStationPassage(const Multiplayer::ShipState& hub,const Multiplayer::ShipState& ship,
                                        int port,bool fromShip){
    using namespace HubDeck;
    const auto startAxes=PortBasis(port);
    const auto front=cameraFront;
    auto& b=fallingSuit.boots;
    if(fromShip){
        const auto feet=cabin.Pelvis();
        const auto gait=cabin.suit;
        EnterHub(hub,port,true);
        if(!concourse.Inside())return;
        b.suit=gait;
        b.suit.TranslateSupport(-ExplorerCabin::deck);
        b.pelvis={feet.x,b.suit.Height(),6.+feet.z-shipThreshold};
    }else{
        b.pelvis=glm::transpose(startAxes)*b.pelvis;
        b.pelvis.z-=threshold;
        b.suit.ReorientDeck(glm::transpose(DeckRotation(startAxes)),0);
    }
    auto& h=concourse;
    h.transitPort=port;h.route=port;h.noticeUntil=0;
    h.berth=ship.owner;h.berthGeneration=session.ShipGeneration(ship.owner);
    h.progress=fromShip?1.:0.;h.towardShip=!fromShip;h.departed=false;h.shutter=0;
    const auto inverse=glm::transpose(glm::dmat3(hub.axes));
    h.endAxes=inverse*glm::dmat3(ship.axes);
    h.endCentre=inverse*(ship.position-hub.position)+h.endAxes*
        glm::dvec3(0,ExplorerCabin::deck,shipThreshold-6.+carCentre);
    const auto distance=glm::distance(h.endCentre,startAxes[2]*(threshold+carCentre));
    h.duration=std::max(4.,distance/42.);
    b.view=glm::mat3(ShipFrame(hub.body,simulationTime))*(fromShip?ship.axes:hub.axes*glm::mat3(startAxes));
    cameraFront=front;
    WalkStationPassage(hub,0,{},false);
    UpdatePlaybackControls();
}

void WindowManager::WalkStationPassage(const Multiplayer::ShipState& hub,float dt,glm::vec2 input,bool run){
    using namespace HubDeck;
    auto& h=concourse;
    auto& b=fallingSuit.boots;
    auto& gait=b.suit;
    const auto startAxes=PortBasis(h.transitPort);
    const auto look=glm::transpose(b.view)*cameraFront;
    const auto ships=WorldShips();
    const auto* ship=Occupant(ships,hub.owner,h.transitPort);
    // A departing ship cannot strand the passenger or substitute another ship
    // at the same berth. The stored endpoint is fixed relative to the Hub.
    if(!ship || ship->owner!=h.berth || session.ShipGeneration(h.berth)!=h.berthGeneration ||
       ship->health<=.25f || !ShipAllowed(h.berth)){
        h.towardShip=false;h.departed=true;
    }
    if(!h.departed && (h.towardShip?b.pelvis.z>=2.42:b.pelvis.z<=4.48))h.departed=true;
    const double dest=h.towardShip?1.:0.;
    if(h.departed && h.progress!=dest){
        h.shutter=std::min(1.f,h.shutter+dt*3.f);
        if(h.shutter>=1)h.progress=glm::clamp(h.progress+(h.towardShip?dt:-dt)/h.duration,0.,1.);
    }else h.shutter=std::max(0.f,h.shutter-dt*3.f);
    const double blend=glm::smoothstep(0.,1.,h.progress);
    const auto centre=glm::mix(startAxes[2]*(threshold+carCentre),h.endCentre,blend);
    const auto axes=glm::mat3_cast(glm::slerp(glm::quat_cast(startAxes),glm::quat_cast(h.endAxes),blend));
    const auto basis=glm::dmat3(hub.axes)*axes;
    b.view=glm::mat3(ShipFrame(hub.body,simulationTime)*basis);
    cameraFront=glm::normalize(b.view*look);cameraUp=b.view[1];
    const auto delta=gait.Advance(dt,input,HullWalk::Flat(look),run,9.81f,0,
        [](glm::vec2){return 0.f;},!cabin.thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
    const auto before=Flat(b.pelvis);
    const bool sealed=h.shutter>0 || (h.departed && h.progress!=dest);
    // Allow a comfortable view of both pressure doors even with W held.
    const double lower=sealed || h.progress>0?2.44:0.;
    const double upper=sealed || h.progress<1?4.46:6.;
    const auto point=glm::clamp(before+Point(delta),Point(-carHalfWidth,lower),Point(carHalfWidth,upper));
    gait.ConstrainMotion(delta,glm::vec2(point-before));
    if(gait.Height()>1.43f)gait.ConstrainHeight(1.43f);
    b.pelvis=Lift(point,gait.Height());
    const auto offset=glm::dmat3(hub.axes)*centre+basis*(b.pelvis-glm::dvec3(0,0,carCentre));
    const auto previous=fallingSuit.position;
    fallingSuit.position=hub.position+offset;
    fallingSuit.velocity=dt>0?(fallingSuit.position-previous)/double(dt):HullWalk::Velocity(hub,false,offset);
    if(dt>0 && !gait.Airborne())PlayFootfall(gait.Footfall(),gait.RunningStep(),float(glm::distance(before,point)),dt);
    nextFlightStatus=glfwGetTime()+1;
    UpdateDropView();
    if(dt<=0 || sealed)return;
    if(point.y<=0 && delta.y<0){
        b.pelvis=startAxes*glm::dvec3(point.x,gait.Height(),threshold-.001);
        gait.ReorientDeck(DeckRotation(startAxes),0);
        b.view=glm::mat3(ShipFrame(hub.body,simulationTime))*hub.axes;
        h.transitPort=-1;
        WalkHub(hub,0,{},false);
        SyncCameraAngles();
    }else if(point.y>=6 && delta.y>0 && ship){
        auto stance=gait;
        const auto third=cabin.thirdPerson;
        const auto front=cameraFront,up=cameraUp;
        const auto fov=fieldOfView;
        LeaveAstronaut(true);
        cameraFront=front;cameraUp=up;
        EnterCabin(*ship,{float(point.x),float(shipThreshold+.001)},third);
        fieldOfView=fov;
        stance.TranslateSupport(ExplorerCabin::deck);
        cabin.suit=stance;
        WalkShip(0,{},false);
    }
}

const char* WindowManager::HubFixtureLabel()const{
    if(concourse.fixture>=0)return "Stand up";
    if(!concourse.Inside() || concourse.InTransit())return nullptr;
    const int id=HubRooms::Near(HubDeck::Flat(fallingSuit.boots.pelvis));
    if(id<0)return nullptr;
    switch(HubRooms::fixtures[id].action){
        case HubRooms::Action::Medical:return "Start medical decontamination";
        case HubRooms::Action::Bed:return "Rest in bed";
        case HubRooms::Action::Seat:return "Sit in lounge";
        case HubRooms::Action::Refresh:return "Drink water";
    }
    return nullptr;
}

namespace {
struct HubRest {
    LuxuryAmenities rest;
    LuxuryAmenities::Bed surface;
    glm::mat3 frame;
    float scale;
    HubRest(const HubRooms::Fixture& fixture,float age,const Astronaut& actor)
        :rest{LuxuryAmenities::bed,age,1,actor.PilotRig()},
         surface(fixture.action==HubRooms::Action::Bed?LuxuryAmenities::Bed::Suite:LuxuryAmenities::Bed::Medical),
         scale(AstronautMesh::Scale(actor.style,actor.look)){
        const auto facing=glm::vec3(HubDeck::Lift(fixture.facing,0));
        constexpr glm::vec3 up(0,1,0);
        frame={facing,up,glm::cross(facing,up)};
    }
};
}

bool WindowManager::UseHubFixture(){
    auto& h=concourse;
    auto& b=fallingSuit.boots;
    if(h.fixture>=0){
        b.pelvis=h.standPoint;
        h.fixture=-1;h.noticeUntil=0;
        return true;
    }
    const int id=HubRooms::Near(HubDeck::Flat(b.pelvis));
    if(id<0)return false;
    if(b.suit.Airborne() || RescueBusy()){HubNotice("Stand on the deck first");return true;}
    const auto& item=HubRooms::fixtures[id];
    if(item.action==HubRooms::Action::Refresh){
        Kit().drink=std::max(Kit().drink,glfwGetTime()+60.);
        HubNotice("Hydrated    Faster strides for one minute");return true;
    }
    for(const auto& visitor:renderVisitors){
        if(visitor.pose.mode==Multiplayer::Pose::Suit && visitor.pose.walking==h.hub+1 &&
           glm::distance(glm::dvec3(visitor.pose.crew),item.point)<.6){
            HubNotice("Occupied");return true;
        }
    }
    h.standPoint=b.pelvis;h.fixture=id;h.restSeconds=0;
    b.pelvis=item.point;
    if(item.Reclined())b.pelvis.y+=LuxuryAmenities::BackClearance(AstronautMesh::Scale(astronaut.style,astronaut.look),astronaut.PilotRig());
    b.suit.ConstrainMotion(b.suit.Velocity(),{});
    if(item.action==HubRooms::Action::Medical)HubNotice("Decontamination    Remain on the cot for three seconds");
    else if(item.action==HubRooms::Action::Bed)HubNotice("Resting    Move or press E to stand");
    return true;
}

void WindowManager::WalkHub(const Multiplayer::ShipState& hub,float dt,glm::vec2 input,bool run){
    if(concourse.InTransit()){WalkStationPassage(hub,dt,input,run);return;}
    auto& b=fallingSuit.boots;
    const auto look=glm::transpose(b.view)*cameraFront;
    const auto frame=ShipFrame(hub.body,simulationTime);
    b.view=glm::mat3(frame)*hub.axes;
    cameraFront=glm::normalize(b.view*look);
    cameraUp=b.view[1];
    auto& gait=b.suit;
    gait.style=astronaut.style;
    const auto now=glfwGetTime();
    if(concourse.fixture>=0 && glm::dot(input,input)>.001f)UseHubFixture();
    if(concourse.fixture>=0){
        const auto& fixture=HubRooms::fixtures[concourse.fixture];
        const auto offset=glm::dmat3(hub.axes)*b.pelvis;
        fallingSuit.position=hub.position+offset;
        fallingSuit.velocity=HullWalk::Velocity(hub,false,offset);
        const bool pending=concourse.restSeconds<3;
        concourse.restSeconds+=dt;
        if(pending && concourse.restSeconds>=3){
            if(fixture.action==HubRooms::Action::Medical){
                astronaut.UpdateSuitResidue(0,false,0,0);
                HubNotice("Treatment underway    H for health    E to stand");
            }else if(fixture.action==HubRooms::Action::Bed){
                Kit().meal=std::max(Kit().meal,now+90.);
                HubNotice("Rested    Faster strides for 90 seconds");
            }
        }
        nextFlightStatus=now+1;
        UpdateDropView();
        if(fixture.Reclined()){
            const HubRest bed(fixture,concourse.restSeconds,astronaut);
            const glm::dvec3 eye(bed.frame*bed.rest.RestEye(bed.scale,bed.surface));
            (inStarSystem?starSystem.camera:cameraPos)+=glm::dmat3(b.view)*(eye-glm::dvec3(0,.78,0))/Astronomy::metresPerAu;
        }
        return;
    }
    gait.strideScale=StrideScale();
    const double previousHeight=b.pelvis.y;
    const auto step=gait.Advance(dt,input,HullWalk::Flat(look),run,9.81f,0,
        [](glm::vec2){return 0.f;},!cabin.thirdPerson,std::asin(glm::clamp(look.y,-1.f,1.f)));
    const auto start=HubDeck::Flat(b.pelvis);
    const auto point=MoveAmongHubProps(start,previousHeight,glm::dvec2(step));
    const auto accepted=glm::vec2(point-start);
    gait.ConstrainMotion(step,accepted);
    const float distance=glm::length(accepted);
    b.gait=std::fmod(b.gait+4.f*distance,RingDrive::turn);
    b.pelvis=HubDeck::Lift(point,gait.Height());
    const auto basis=glm::dmat3(hub.axes);
    const auto offset=basis*b.pelvis;
    fallingSuit.position=hub.position+offset;
    fallingSuit.velocity=HullWalk::Velocity(hub,false,offset)+basis*HubDeck::Lift(glm::dvec2(gait.Velocity()),gait.VerticalSpeed());
    if(dt>0 && !gait.Airborne())PlayFootfall(gait.Footfall(),gait.RunningStep(),distance,dt);
    if(concourse.kiosk>=0 && HubDeck::Counter(point)!=concourse.kiosk){
        concourse.kiosk=-1;concourse.fitting=Concourse::Off;
    }
    nextFlightStatus=now+1;
    UpdateDropView();
    if(concourse.kiosk<0 && !shipFocus && !session.SalePending() &&
       HubDeck::CrossedDoor(start,point,HubDeck::Port(point)))UseStationAirlock(true);
}

bool WindowManager::AtStationAirlock()const{
    if(concourse.Inside()){
        if(concourse.kiosk>=0 || concourse.InTransit())return false;
        const int port=HubDeck::Port(HubDeck::Flat(fallingSuit.boots.pelvis));
        return port>=0 && (concourse.occupied&(1u<<port)) &&
               HubDeck::Occupant(WorldShips(),concourse.hub,port)!=nullptr;
    }
    if(!pilot.Active() || pilot.stationParent>=Multiplayer::MaxShips || !cabin.FreeToFly() ||
       cabin.upper || cabin.ring.aboard || cabin.amenities.Busy())return false;
    const auto p=cabin.feet;
    // Keep the aft crew airlock usable as well as the ventral lift, even
    // on carriers whose cargo gate is several decks behind this doorway.
    if(std::abs(p.x)<1.18f && std::abs(p.y-ExplorerCabin::sill)<1.85f)return true;
    if(carrierHull)return CargoDeck::NearGate(cabin.Pelvis());
    return (ShipDocking::Bottom(false,shipVariant) || shipVariant==Multiplayer::EnduranceHull) &&
           !cabin.RingLift() && std::abs(p.x)<.64f && std::abs(p.y-ShipDocking::floorZ)<.64f;
}

bool WindowManager::UseStationAirlock(bool walking){
    if(!AtStationAirlock())return false;
    if(RescueBusy() || session.SalePending()){
        HubNotice("Clear the airlock and finish pending transactions first");
        return true;
    }
    const auto ships=WorldShips();
    if(concourse.Inside()){
        const int port=HubDeck::Port(HubDeck::Flat(fallingSuit.boots.pelvis));
        const auto* hub=HubDeck::Find(ships,concourse.hub);
        if(hub && session.ShipGeneration(hub->owner)==concourse.generation){
            if(walking){
                const auto* ship=HubDeck::Occupant(ships,hub->owner,port);
                if(ship && ship->health>.25f && ShipAllowed(ship->owner))
                    StartStationPassage(*hub,*ship,port,false);
                else HubNotice("Boarding unavailable   Check crew clearance");
            }else TransferHub(*hub,port,false);
        }
    }else{
        int port=-1;
        if(const auto* hub=HubDeck::Destination(ships,ShipSnapshot(),port)){
            if(walking)StartStationPassage(*hub,ShipSnapshot(),port,true);
            else EnterHub(*hub,port);
        }
        else ShowStatusToast("No concourse connected to this berth");
    }
    return true;
}

void WindowManager::TransferHub(const Multiplayer::ShipState& hub,int port,bool toSpace){
    using namespace Multiplayer;
    const auto ships=WorldShips();
    const auto* occupant=HubDeck::Occupant(ships,hub.owner,port);
    if(!toSpace && occupant){
        if(occupant->health<=.25f || !ShipAllowed(occupant->owner)){
            HubNotice("Boarding unavailable   Check crew clearance");return;
        }
        const auto s=*occupant;
        const bool third=cabin.thirdPerson;
        LeaveAstronaut(true);
        cameraFront=glm::mat3(ShipFrame(s.body,simulationTime))*s.axes[2];
        EnterCabin(s,{0,ExplorerCabin::sill+.86f},third);
        ShowStatusToast("Aboard   Walk into the rear airlock or press F to return");
        nextFlightStatus=glfwGetTime()+3.;
        return;
    }
    // A clear EVA egress above the arm, short of the mating face and
    // beyond the communications masts. Inherit the hub's velocity here.
    if(!astronaut.Helmeted()){HubNotice("Equip a space suit to use EVA");return;}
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
    SetFlightPack(true,true);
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
        const bool stored=!file.empty() && WritePrivateProfileStringW(L"Appearance",body?L"FemaleHair":L"MaleHair",
                                                                      std::to_wstring(cut).c_str(),file.c_str());
        if(body==unsigned(astronaut.style))return Appearance::Save(Appearance::PresetPath(0),{baseLook,body,cut});
        return stored;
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
            if(!UseStationAirlock())ShowStatusToast("Walk to the rear airlock for station transit");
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
    if(h.InTransit() && (key==GLFW_KEY_E || key==GLFW_KEY_Y || key==GLFW_KEY_F ||
                         key==GLFW_KEY_J || key==GLFW_KEY_SPACE))return true;
    if(h.fixture>=0 && (key==GLFW_KEY_SPACE || key==GLFW_KEY_J || key==GLFW_KEY_E))return UseHubFixture();
    if(key==GLFW_KEY_SPACE || key==GLFW_KEY_J){
        if(!shipFocus && !fallingSuit.downed){fallingSuit.boots.suit.Jump();sceneCacheValid=false;}
        return true;
    }
    if(key==GLFW_KEY_Y && !mods && UseStationAirlock())return true;
    if(key==GLFW_KEY_E){
        if(!transfer && NearbyGame()>=0){HubNotice("Hold F to use the table");return true;}
        if(!transfer && UseHubFixture())return true;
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
    if(key==GLFW_KEY_P || key==1447 ||
       key==GLFW_KEY_C || key==1461 ||
       (key==GLFW_KEY_D && (mods&GLFW_MOD_ALT))){
        HubNotice(astronaut.Helmeted()?"Use a numbered lift to return to EVA":"Equip a space suit for EVA");return true;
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
        Consume(550);
        kit.meal=std::max(kit.meal,now)+300;
        HubNotice("Meal consumed   Faster strides for five minutes");
    }else if(item.kiosk==2){
        Consume(80);
        kit.drink=std::max(kit.drink,now)+180;
        HubNotice("Hydrated   Faster strides for three minutes");
    }else if(item.kiosk==9){
        kit.service=std::max(kit.service,now)+600;
        HubNotice("Pack calibrated   Faster EVA braking for ten minutes");
    }else{
        if(item.visor!=StationShop::Visor::Keep)SetVisorRaised(item.visor==StationShop::Visor::Open);
        if(item.mask==1){
            astronaut.style=item.bits?AstronautMesh::Style::Woman:AstronautMesh::Style::Man;
            SyncSuitEquipment();
        }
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
