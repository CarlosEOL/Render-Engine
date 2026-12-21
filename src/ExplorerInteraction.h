#pragma once
#include "ExplorerCabin.h"
#include "Multiplayer.h"
#include <array>

// All targets live in the hull frame, in metres. Project before adding the
// astronomical world position so a keypad stays pickable at interstellar scales.
struct ExplorerInteraction {
    enum class Action { None, Hatch, Ramp, BlastDoor, Sit, FlightControl, Power, Leave, Land, Mode, Gravity,
                        CarryBack, CarryShoulder, SetDown, Sticks, TranslateGrip, SteerGrip, Markers,
                        GrabItem, StowItem, PlaceItem, DropItem, ItemInventory, UseVehicle, FlightNav, ScanCard, Table,
                        Champagne, Strawberry, Macaron, ChocolateSquare, OrangeSoda, Cola, LimeSoda, Chocolate,
                        Tea, Praline, TrayMacaron, Water, Ration, Sleep, Lift, Television, Rename, Dock, Gear,
                        AcceptDock, DeclineDock, AutoDock, PlanetMap, SystemMap, RotateMap, ControlOwn, ControlPair, CancelPair,
                        PassengerSeat, StationAccess, EnduranceHatch, PortLift, RingLift, RingSnack, Shower,
                        LowerBunk, UpperBunk, HeldEquipment, ConsumeItem,
                        Fridge, TakeUpper, TakeMiddle, TakeLower, ReadCatalogue,
                        PassengerDeck3, PassengerDeck4, PassengerDeck5, PassengerDeck6 };
    static constexpr int PassengerDestination(Action action){
        return action>=Action::PassengerDeck3 && action<=Action::PassengerDeck6?
            3+int(action)-int(Action::PassengerDeck3):0;
    }
    static constexpr const char* LiftStop(int deck){
        return CruiseDeck::PassengerStop(deck)?CruiseDeck::FloorName(deck):
               deck==1?"Bridge":deck==2?"Gunnery & analytics":"Loading deck";
    }
    enum class DockControl { None, Own, Pair, Busy, Pending, Offered };
    static bool ControlChoice(Action action){
        return action==Action::ControlOwn || action==Action::ControlPair || action==Action::CancelPair;
    }
    static Action ControlChange(DockControl scope){
        switch(scope){
        case DockControl::Own:return Action::ControlPair;
        case DockControl::Pair:case DockControl::Busy:return Action::ControlOwn;
        case DockControl::Pending:return Action::CancelPair;
        default:return Action::None;
        }
    }
    static bool Amenity(Action action){return action>=Action::Champagne && action<=Action::Sleep;}
    // Losing clearance must not strand a visitor in a seat, bed or upper deck.
    // At the inside pad they can still open the way out, never close it.
    static bool GuestAction(Action action,const ExplorerCabin& cabin){
        if(action==Action::Markers || action==Action::Leave)return true;
        if(!cabin.walking)return false;
        if(action==Action::PassengerSeat)return cabin.passenger>=0;
        if(action==Action::PortLift)return true;
        if(action==Action::Sleep)return cabin.amenities.Sleeping();
        if(action==Action::Lift)return cabin.upper || (cabin.grand && cabin.AtLift());
        if(const int destination=PassengerDestination(action))
            return cabin.AtPassengerLift() && destination!=3 && destination!=cabin.CruiseLevel();
        return cabin.Inside() && cabin.AtDoor() &&
               ((action==Action::Hatch && !cabin.open) || (action==Action::Ramp && !cabin.rampEnabled));
    }
    static int ServingIndex(Action action){return int(action)-int(Action::Champagne);}
    static_assert(int(Action::Sleep)-int(Action::Champagne)==LuxuryAmenities::bed);
    struct Target {
        Action action;
        glm::vec2 pixel;
        const char* label;
        bool enabled;
        int panel=-1,row=0;
        bool selected=false;
    };
    static constexpr std::array panelRows{4,4,4};
    static constexpr int maxTargets=panelRows[0]+panelRows[1]+panelRows[2]+3; // grips and optional auto dock
    std::array<Target,maxTargets> targets{};
    int count=0;
    // A stationary cursor must not override the wheel on the next frame.
    // Consume wheel ticks when the latest visible rows are known, including
    // when a click arrives before the next redraw.
    struct Choice {
        int selected=-1;
        double wheel=0;
        bool moved=false,scrolled=false;
        void Scroll(double delta){
            if(delta==0 || !std::isfinite(delta))return;
            wheel+=delta;
            scrolled=true;
        }
        template<class Rows> int Select(const Rows& rows,int count,int hover){
            if(count<=0)return -1;
            if(selected<0 || selected>=count)selected=0;
            if(moved && hover>=0 && hover<count)selected=hover;
            moved=false;
            const double steps=std::trunc(wheel+std::copysign(1e-9,wheel));
            wheel-=steps;
            if(steps==0)return selected;
            int enabled=0;
            for(int i=0;i<count;++i)if(rows[i].enabled)++enabled;
            if(enabled){
                const int direction=steps>0?-1:1;
                // A disabled hovered row has no index in the cycle.
                int remaining=int(std::fmod(std::abs(steps),enabled));
                if(!remaining && !rows[selected].enabled)remaining=enabled;
                while(remaining){
                    selected=(selected+direction+count)%count;
                    if(rows[selected].enabled)--remaining;
                }
            }
            return selected;
        }
    };
    static const char* MarkerLabel(bool visible){return visible?"Hide markers":"Show markers";}
    static const char* DoorLabel(bool open){return open?"Close doors":"Open doors";}
    static const char* RampLabel(bool enabled){return enabled?"Disable ramp":"Enable ramp";}
    static const char* GateLabel(bool open){return open?"Raise stern ramp":"Lower stern ramp";}
    void Airlock(glm::vec2 anchor,bool doors,bool ramp,bool canDoors=true,bool canRamp=true){
        targets[0]={Action::Hatch,anchor,DoorLabel(doors),canDoors};
        targets[1]={Action::Ramp,anchor,RampLabel(ramp),canRamp};
        count=2;
    }
    bool AddDockReply(const ExplorerCabin& cabin,unsigned ship,unsigned player,const Multiplayer::DockStatus& offer){
        if(offer.phase!=Multiplayer::DockPhase::Requested || !offer.OfferedTo(player) ||
           offer.target!=ship || !cabin.walking || !cabin.Inside() ||
           !cabin.AtDoor() || cabin.downed || cabin.passenger>=0 || cabin.liftTime>0 ||
           count<2 || count+2>maxTargets || targets[0].action!=Action::Hatch || targets[1].action!=Action::Ramp)return false;
        const auto pad=targets[0].pixel;
        targets[count++]={Action::AcceptDock,pad,"Accept docking",true};
        targets[count++]={Action::DeclineDock,pad,"Decline docking",true};
        return true;
    }
    static glm::vec3 CockpitEye(){return PilotSeat::eye;}
    static glm::vec3 CockpitLook(){return glm::normalize(glm::vec3(0,-.105f,1));}
    static glm::vec3 PanelLook(){return glm::normalize(glm::vec3(0,-.48f,1));}
    // Surface cameras may be following the suit from several metres back.
    // Aim with the rendered eye, but only offer a panel the suit can reach.
    struct ExteriorPad {
        glm::vec3 eye{},pelvis{};
        glm::mat3 cameraToHull{1};
        float fov=60.f;
        // When an astronaut is close enough to fill the visor with a door,
        // both jambs can be off screen. Aim at the visible door plane.
        bool FacingDoor(glm::vec2 size,float z,float halfWidth,float lower,float upper,glm::vec2* anchor)const{
            const auto forward=-cameraToHull[2];
            if(std::abs(forward.z)<.08f)return false;
            const float t=(z-eye.z)/forward.z;
            if(t<=.02f)return false;
            const auto hit=eye+t*forward;
            if(std::abs(hit.x)>halfWidth || hit.y<lower || hit.y>upper)return false;
            if(anchor)*anchor=size*.5f;
            return true;
        }
        bool Gate(glm::vec2 size,glm::vec2* anchor=nullptr)const{
            if(size.x<=0 || size.y<=0 || !CargoDeck::NearGate(pelvis))return false;
            if(FacingDoor(size,CargoDeck::rear,CargoDeck::halfWidth,float(CargoDeck::ground),
                          CargoDeck::floor+CargoDeck::GateLength(),anchor))return true;
            const glm::vec3 target(glm::clamp(eye.x,-CargoDeck::halfWidth,CargoDeck::halfWidth),
                glm::clamp(eye.y,CargoDeck::floor,CargoDeck::floor+CargoDeck::GateLength()),CargoDeck::rear);
            const auto p=glm::transpose(cameraToHull)*(target-eye);
            if(p.z>=-.06f)return false;
            const auto focal=.5f*size.y/std::tan(glm::radians(.5f*fov));
            const auto offset=glm::vec2(-p.x,p.y)*(focal/p.z);
            if(std::abs(offset.x)>.5f*size.x || std::abs(offset.y)>.5f*size.y)return false;
            if(anchor)*anchor=.5f*size+offset;
            return true;
        }
        bool Test(glm::vec2 size,const glm::vec2* cursor=nullptr,glm::vec2* anchor=nullptr)const{
            if(size.x<=0 || size.y<=0 || std::abs(pelvis.x)>=3.f)return false;
            const float focal=.5f*size.y/std::tan(glm::radians(.5f*fov));
            float nearest=size.x+size.y;
            bool visible=false;
            for(float side:{1.f,-1.f}){
                const auto pad=ExplorerCabin::HatchPad(side,false)-glm::vec3(0,0,.018f);
                if(pelvis.z>=pad.z || eye.z>=pad.z || glm::distance(pelvis,pad)>2.15f)continue;
                const auto point=glm::transpose(cameraToHull)*(pad-eye);
                if(point.z>=-.06f)continue;
                const auto mid=.5f*size;
                const auto offset=glm::vec2(-point.x,point.y)*(focal/point.z);
                if(std::abs(offset.x)>mid.x || std::abs(offset.y)>mid.y)continue;
                visible=true;
                if(anchor && glm::length(offset)<nearest){
                    nearest=glm::length(offset);
                    *anchor=mid+offset;
                }
                if(!cursor)continue;
                // Intersect the actual face, so a grazing view does not leave
                // an oversized rectangular click target beside the jamb.
                const auto ray=cameraToHull*glm::vec3(cursor->x-mid.x,mid.y-cursor->y,-focal);
                if(ray.z<=0.f)continue;
                const auto d=glm::abs(eye+ray*((pad.z-eye.z)/ray.z)-pad);
                if(d.x<=.155f && d.y<=.215f){
                    if(anchor)*anchor=mid+offset;
                    return true;
                }
            }
            if(cursor)return false;
            if(visible)return true;
            return pelvis.z<ExplorerCabin::sill && pelvis.z>=ExplorerCabin::sill-2.7f &&
                   std::abs(pelvis.x)<1.85f && pelvis.y>=-2.f && pelvis.y<1.5f &&
                   eye.z<ExplorerCabin::sill && FacingDoor(size,ExplorerCabin::sill,1.45f,
                       -ExplorerCabin::belly,ExplorerCabin::ceiling,anchor);
        }
    };
    static float PanelFov(float aspect){
        return glm::max(55.f,glm::degrees(2.f*std::atan(1.03f/glm::max(.1f,aspect))));
    }
    struct Glass {
        glm::vec2 origin{},size{};
        int extraRows=0;
        glm::vec2 Center()const{return origin+size*.5f;}
        bool Contains(glm::vec2 p)const{
            const auto d=p-origin;
            return d.x>=0 && d.y>=0 && d.x<size.x && d.y<size.y;
        }
        Glass Button(int panel,int row)const{
            const float pitch=size.y*.80f/(panelRows[panel]+extraRows);
            return {origin+glm::vec2(size.x*.025f,size.y*.18f+row*pitch),
                    {size.x*.95f,pitch*.94f}};
        }
    };
    // Hold F frames the actual glass square-on. Both callbacks and rendering
    // use the same camera, even when walking in third person or in zero G.
    struct PassengerTouch {
        static glm::vec3 Eye(int deck){
            auto eye=CruiseDeck::Panel(deck);
            eye.x=-.46f;
            return eye;
        }
        static float Fov(float aspect){
            const float depth=CruiseDeck::Panel(3).x-Eye(3).x;
            return glm::degrees(2.f*std::atan(std::max(.64f,.49f/aspect)/depth));
        }
        glm::vec2 size;
        int deck;
        Glass Row(int destination)const{
            const float depth=CruiseDeck::Panel(deck).x-Eye(deck).x;
            const float scale=.5f*size.y/(depth*std::tan(glm::radians(.5f*Fov(size.x/size.y))));
            const auto center=.5f*size-glm::vec2(0,CruiseDeck::PanelRow(destination)*scale);
            const auto extent=glm::vec2(.76f,.2f)*scale;
            return {center-.5f*extent,extent};
        }
        Action Hit(glm::vec2 cursor)const{
            for(int d=3;d<=6;++d)
                if(Row(d).Contains(cursor))return Action(int(Action::PassengerDeck3)+d-3);
            return Action::None;
        }
    };
    std::array<Glass,3> screens{};
    Glass orbitGlass{};
    void Helm(const ExplorerCabin& cabin,bool grounded,bool powered,bool landing,bool drift,
              glm::vec2 size,bool holographic,bool markers,bool showFtl,bool canRename,glm::vec4 sticks,
              glm::vec3 look,glm::vec3 viewUp,float fov,bool autoDock,DockControl scope=DockControl::None){
        const bool linked=!grounded && scope!=DockControl::None;
        if(linked)autoDock=false;
        look=glm::dot(look,look)>.001f?glm::normalize(look):PanelLook();
        const auto across=glm::cross(look,viewUp);
        if(glm::dot(across,across)<.0001f)return;
        const auto right=glm::normalize(across),up=glm::cross(right,look);
        const float focal=.5f*size.y/std::tan(glm::radians(.5f*fov));
        // Project against the helm-local instrument and gimbal coordinates.
        const auto eye=cabin.HelmEye()-cabin.HelmOffset();
        const auto project=[&](glm::vec3 p){
            const auto d=p-eye;
            const float z=glm::dot(d,look);
            if(z<.06f)return glm::vec2(-100000.f);
            return .5f*size+glm::vec2(glm::dot(d,right),-glm::dot(d,up))*(focal/z);
        };
        // The hologram rises from the centre bezel and follows the helm as
        // the player looks around. Its tabs share these exact canvas bounds.
        const auto base=PilotSeat::Screen(0,{0,.14f});
        const auto at=project(base);
        const float depth=glm::dot(base-eye,look);
        if(depth>.15f){
            const float w=std::min(.96f*size.x,.97f*focal/depth);
            const glm::vec2 extent(w,w*.365f);
            orbitGlass={at-glm::vec2(.5f*extent.x,extent.y),extent};
        }
        for(int i=0;i<3;i++){
            // Inset the touch area inside all four projected bezel edges.
            auto a=project(PilotSeat::Screen(1-i,{.242f,.108f},.01f));
            auto b=project(PilotSeat::Screen(1-i,{-.242f,-.108f},.01f));
            auto c=project(PilotSeat::Screen(1-i,{-.242f,.108f},.01f));
            auto d=project(PilotSeat::Screen(1-i,{.242f,-.108f},.01f));
            const glm::vec2 topLeft(std::max(a.x,d.x),std::max(a.y,c.y));
            const glm::vec2 bottomRight(std::min(c.x,b.x),std::min(d.y,b.y));
            if(glm::min(glm::min(a.x,b.x),glm::min(c.x,d.x))<=-100000.f ||
               bottomRight.x<=0 || bottomRight.y<=0 || topLeft.x>=size.x || topLeft.y>=size.y ||
               bottomRight.x-topLeft.x>size.x*1.5f || bottomRight.y-topLeft.y>size.y)continue;
            screens[i]={glm::floor(topLeft),glm::max(glm::floor(bottomRight-topLeft),glm::vec2(0)),
                        int(autoDock && i==2 && !grounded && !cabin.helmSeated)};
        }
        const auto key=[&](int panel,int row,Action action,const char* name,bool enabled=true,bool selected=false){
            targets[count++]={action,screens[panel].Button(panel,row).Center(),name,enabled,panel,row,selected};
        };
        const auto gravity=cabin.gravity?"Disable gravity":"Enable gravity";
        if(cabin.helmSeated){
            if(!cabin.CanTakeControl())return;
            key(1,1,Action::FlightControl,"Flight control");
            key(1,3,Action::Leave,"Stand up");
            key(0,1,Action::Gravity,gravity);
            if(canRename)key(0,3,Action::Rename,"Rename ship");
            return;
        }
        key(0,0,grounded?Action::Power:Action::Mode,
            grounded?(powered?"Power off":"Flight ready"):(drift?"Assist on":"Drift mode"));
        key(1,3,Action::Leave,cabin.consolePilot?"Release control":"Exit seat");
        if(linked){
            // Reuse the FTL and landing rows. Keep the same physical controls
            // under the cursor when the other pilot claims or releases flight.
            const bool paired=ControlChange(scope)==Action::ControlOwn;
            key(1,0,Action::ControlOwn,"Own ship",true,!paired);
            if(scope==DockControl::Pending)key(1,1,Action::CancelPair,"Cancel request");
            else if(scope==DockControl::Offered)key(1,1,Action::ControlPair,"Pair requested",false);
            else key(1,1,Action::ControlPair,scope==DockControl::Busy?"Pair in use":"Docked pair",
                     scope!=DockControl::Busy,paired);
        }else if(!grounded)key(1,1,Action::Land,landing?"Cancel landing":"Auto land");
        key(2,0,Action::Hatch,grounded && powered?"Power off first":DoorLabel(cabin.open),!grounded || !powered);
        key(0,1,Action::Gravity,gravity);
        key(0,2,Action::Sticks,holographic?"Analogue sticks":"Holographic sticks");
        for(float side:{1.f,-1.f}){
            const auto handle=PilotSeat::GripFrame(side,sticks);
            const auto p=project(glm::vec3(handle*glm::vec4(PilotSeat::GripHeadOffset(side),1)));
            targets[count++]={side>0?Action::TranslateGrip:Action::SteerGrip,p,side>0?"Move":"Steer",powered};
        }
        key(2,2,Action::Markers,MarkerLabel(markers));
        key(2,1,Action::Ramp,RampLabel(cabin.rampEnabled),!grounded || !powered);
        if(showFtl && !linked)key(1,0,Action::FlightNav,"FTL");
        if(canRename)key(0,3,Action::Rename,"Rename ship");
        if(!grounded)key(2,3,Action::Dock,linked?"Undock":"Manual dock");
        else if(cabin.carrier)key(2,3,Action::BlastDoor,GateLabel(false));
        if(!grounded)key(1,2,Action::Gear,"Extend gear");
        if(!grounded && autoDock)key(2,4,Action::AutoDock,"Auto dock");
    }

    void Layout(const ExplorerCabin& cabin, bool grounded, bool powered, bool landing, bool drift,
                glm::vec3 look, float fov, glm::vec2 size,bool holographic=false,bool markers=true,
                bool showFtl=false,bool canRename=false,glm::vec4 sticks={},glm::vec3 viewUp={0,1,0},bool autoDock=false,
                DockControl scope=DockControl::None){
        count=0;
        screens={};orbitGlass={};
        if(size.x<=0 || size.y<=0 || cabin.liftTime>0 || cabin.seatTime>0)return;
        if(!cabin.walking || cabin.helmSeated){
            Helm(cabin,grounded,powered,landing,drift,size,holographic,markers,showFtl,canRename,sticks,
                 look,viewUp,fov,autoDock,scope);
            return;
        }
        if(cabin.walking && cabin.amenities.Sleeping()){
            targets[count++]={Action::Sleep,.5f*size,"Wake up",true};
            return;
        }
        const auto eye=cabin.Eye();
        const auto right=glm::cross(look,viewUp);
        if(glm::length(right)<.001f)return;
        const auto x=glm::normalize(right),y=glm::cross(x,look);
        const float focal=.5f*size.y/std::tan(glm::radians(fov*.5f));
        const auto add=[&](Action action,glm::vec3 point,const char* label,bool enabled=true){
            const auto delta=point-eye;
            const float depth=glm::dot(delta,look);
            if(depth<.06f)return;
            const auto p=.5f*size+glm::vec2(glm::dot(delta,x),-glm::dot(delta,y))*(focal/depth);
            if(p.x<0 || p.x>size.x || p.y<0 || p.y>size.y)return;
            targets[count++]={action,p,label,enabled};
        };
        const char* gravity=cabin.gravity?"Disable gravity":"Enable gravity";
        if(cabin.walking){
            if(cabin.GrandSalon() && GrandDeck::InSpa(cabin.feet) && !cabin.downed){
                add(Action::Television,GrandDeck::television,"Spa TV   Watch together");
                const auto valve=count;
                const auto label=cabin.shower?"Turn shower off":"Turn shower on";
                add(Action::Shower,GrandDeck::showerValve,label);
                if(count==valve)add(Action::Shower,GrandDeck::showerPlate,label);
                if(count)return;
            }
            if(cabin.Inside() && !cabin.downed && cabin.passenger<0 && cabin.pendingSeat<0 &&
               cabin.seatTime<=0 && !cabin.amenities.Busy()){
                // Aim at the physical setting. Stack the available servings
                // on one tray so adjacent small items never overlap in the HUD.
                int best=-1;
                glm::vec2 anchor{};
                float nearest=.46f*size.y;
                if(const int fridge=cabin.Fridge();fridge>=0){
                    const bool open=(cabin.fridges&(1u<<fridge))!=0;
                    const auto p=.5f*size;
                    targets[count++]={Action::Fridge,p,open?"Close fridge":fridge?"Open dessert fridge":"Open drinks fridge",true};
                    if(open){
                        targets[count++]={Action::TakeUpper,p,fridge?"Take strawberry":"Take orange soda",true};
                        targets[count++]={Action::TakeMiddle,p,fridge?"Take macaron":"Take cola",true};
                        targets[count++]={Action::TakeLower,p,fridge?"Take chocolate":"Take lime soda",true};
                    }
                    return;
                }
                if(cabin.BarServing()>=0){
                    if(!cabin.GrandSalon()){
                        const int serving=cabin.BarServing();
                        targets[count++]={Action(int(Action::Champagne)+serving),.5f*size,
                                          cabin.feet.y>96.f?"Take a drink":"Take dessert",true};
                        return;
                    }
                    for(const auto& option:std::array{
                        Target{Action::Champagne,.5f*size,"Sip champagne",true},
                        Target{Action::Strawberry,.5f*size,"Eat a strawberry",true},
                        Target{Action::OrangeSoda,.5f*size,"Drink orange soda",true},
                        Target{Action::Cola,.5f*size,"Drink cola",true},
                        Target{Action::LimeSoda,.5f*size,"Drink lime soda",true}})
                        targets[count++]=option;
                    return;
                }
                for(int item:{int(LuxuryMesh::Flute),int(LuxuryMesh::Strawberry),int(LuxuryMesh::Orange),
                              int(LuxuryMesh::DippedBerry),int(LuxuryMesh::Tea),int(LuxuryMesh::Praline),
                              int(LuxuryMesh::TrayMacaron),int(LuxuryMesh::Water),int(LuxuryMesh::Ration),LuxuryAmenities::bed}){
                    if(!cabin.CanReachAmenity(item))continue;
                    const auto shift=cabin.AmenityOffset(item);
                    const auto point=item==LuxuryAmenities::bed?cabin.BedTarget(eye,look):
                        shift+LuxuryAmenities::Target(item,ExplorerCabin::deck,cabin.Pelvis().z-shift.z);
                    const auto delta=point-eye;
                    const float depth=glm::dot(delta,look);
                    if(depth<.06f)continue;
                    const auto offset=glm::vec2(glm::dot(delta,x),-glm::dot(delta,y))*(focal/depth);
                    const float dist=glm::length(offset);
                    if(dist>=nearest)continue;
                    nearest=dist;
                    best=item;
                    anchor=.5f*size+offset;
                }
                if(best>=0){
                    const bool galley=best==LuxuryMesh::Orange || best==LuxuryMesh::DippedBerry;
                    auto row=[&](Action action,const char* label){
                        if(cabin.CanReachAmenity(ServingIndex(action)))targets[count++]={action,anchor,label,true};
                    };
                    if(best==LuxuryMesh::Tea || best==LuxuryMesh::Praline || best==LuxuryMesh::TrayMacaron){
                        if(best==LuxuryMesh::Tea)row(Action::Tea,"Pour a cup of tea");
                        if(cabin.luxury==2)row(Action::Praline,"Eat a praline");
                        else row(Action::TrayMacaron,"Eat a macaron");
                        if(best!=LuxuryMesh::Tea)row(Action::Tea,"Pour a cup of tea");
                    }else if(best==LuxuryMesh::Water || best==LuxuryMesh::Ration){
                        if(best==LuxuryMesh::Ration)row(Action::Ration,"Eat a ration");
                        row(Action::Water,"Drink from flask");
                        if(best!=LuxuryMesh::Ration)row(Action::Ration,"Eat a ration");
                    }else if(galley){
                        row(Action::OrangeSoda,"Drink orange soda");
                        row(Action::Cola,"Drink cola");
                        row(Action::LimeSoda,"Drink lime soda");
                        row(Action::Chocolate,"Dip berry in chocolate");
                    }else if(best==LuxuryMesh::Strawberry){
                        row(Action::Strawberry,"Eat a strawberry");
                        row(Action::Macaron,"Eat a pistachio macaron");
                        row(Action::ChocolateSquare,"Eat a chocolate square");
                    }else if(best==LuxuryAmenities::bed)row(Action::Sleep,"Sleep in bed");
                    else row(Action::Champagne,"Sip champagne");
                    return;
                }
            }
            if(cabin.CanSitAtHelm()){
                targets[count++]={Action::Sit,.5f*size,"Sit at helm",true};
            }else if(cabin.CanTakeControl()){
                const auto anchor=.5f*size;
                targets[count++]={Action::FlightControl,anchor,"Flight control",true};
                targets[count++]={Action::Gravity,anchor,gravity,true};
                if(canRename)targets[count++]={Action::Rename,anchor,"Rename ship",true};
            }else if(cabin.AtDoor()){
                const bool inside=cabin.Inside();
                for(float side:{1.f,-1.f}){
                    const auto pad=ExplorerCabin::HatchPad(side,inside);
                    if((inside?1.f:-1.f)*(eye.z-pad.z)>.03f)add(Action::Hatch,pad,DoorLabel(cabin.open));
                }
                // Both jambs expose the same pair of actions. Anchor the list at the nearer one.
                if(count){
                    const bool second=count==2 && glm::distance(targets[1].pixel,.5f*size)<glm::distance(targets[0].pixel,.5f*size);
                    Airlock(targets[second?1:0].pixel,cabin.open,cabin.rampEnabled,
                            cabin.CanToggleDoor(grounded),cabin.CanToggleRamp(grounded));
                }else if(cabin.CanReachPad(grounded) && std::abs(eye.x)<ExplorerCabin::halfDoor &&
                         std::abs(eye.z-ExplorerCabin::sill)<1.65f && (inside?-look.z:look.z)>.35f){
                    // At arm's length both jamb controls can be off screen.
                    Airlock(.5f*size,cabin.open,cabin.rampEnabled,
                            cabin.CanToggleDoor(grounded),cabin.CanToggleRamp(grounded));
                }
            }
            if(cabin.AtLift() && cabin.liftTime<=0){
                const char* destination=cabin.grand?(cabin.upper?"Express to loading deck":"Express to promenade"):
                    cabin.upper?"Elevator to flight deck":"Elevator to observation deck";
                const int before=count;
                if(cabin.upper)add(Action::Lift,{0,cabin.UpperFloor(),-2.5f},destination);
                else add(Action::Lift,{look.x<0?-1.34f:1.34f,.1f,-2.5f},destination);
                if(before==count)targets[count++]={Action::Lift,.5f*size,destination,true};
            }
            return;
        }
    }

    // Screen right is negative hull X. Use a circular dead zone with
    // smooth take-up and saturate at a tenth of the viewport height.
    static glm::vec2 GripInput(glm::vec2 delta,float height){
        float length=glm::length(delta);
        float range=glm::max(40.f,.10f*height);
        if(length<=3.f)return {};
        return -delta*(glm::smoothstep(3.f,range,length)/length);
    }

    // A tap is deliberately limited to actions on foot. The helm requires a
    // positive click, so releasing the key can never launch or land the craft.
    Action Quick(glm::vec2 size)const{
        auto pick=Action::None;
        float nearest=.45f*size.y;
        for(int i=0;i<count;++i){
            const auto& t=targets[i];
            if(!t.enabled || (!Amenity(t.action) && t.action!=Action::Hatch))continue;
            const float distance=glm::distance(t.pixel,.5f*size);
            if(distance<nearest){nearest=distance;pick=t.action;}
        }
        return pick;
    }
};
