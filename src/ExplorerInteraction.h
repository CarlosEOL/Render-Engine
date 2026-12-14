#pragma once
#include "ExplorerCabin.h"
#include <array>

// All targets live in the hull frame, in metres. Project before adding the
// astronomical world position so a keypad stays pickable at interstellar scales.
struct ExplorerInteraction {
    enum class Action { None, Hatch, Ramp, FlightControl, Power, Leave, Land, Mode, Gravity,
                        CarryBack, CarryShoulder, SetDown, Sticks, TranslateGrip, SteerGrip, Markers,
                        GrabItem, StowItem, PlaceItem, DropItem, ItemInventory, UseVehicle, FlightNav, ScanCard,
                        Champagne, Strawberry, Macaron, ChocolateSquare, OrangeSoda, Cola, LimeSoda, Chocolate, Sleep, Lift, Television, Rename };
    static bool Amenity(Action action){return action>=Action::Champagne && action<=Action::Sleep;}
    static int ServingIndex(Action action){return int(action)-int(Action::Champagne);}
    static_assert(int(Action::Sleep)-int(Action::Champagne)==LuxuryAmenities::bed);
    struct Target {
        Action action;
        glm::vec2 pixel;
        const char* label;
        bool enabled;
    };
    static constexpr int maxTargets=12;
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
    void Airlock(glm::vec2 anchor,bool doors,bool ramp,bool canDoors=true,bool canRamp=true){
        targets[0]={Action::Hatch,anchor,DoorLabel(doors),canDoors};
        targets[1]={Action::Ramp,anchor,RampLabel(ramp),canRamp};
        count=2;
    }
    static glm::vec3 CockpitEye(){return PilotSeat::eye;}
    static glm::vec3 CockpitLook(){return glm::normalize(glm::vec3(0,-.105f,1));}
    static glm::vec3 FlightNavScreen(){return {0,.92f,2.566f};}
    // Surface cameras may be following the suit from several metres back.
    // Aim with the rendered eye, but only offer a panel the suit can reach.
    struct ExteriorPad {
        glm::vec3 eye{},pelvis{};
        glm::mat3 cameraToHull{1};
        float fov=60.f;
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
            return !cursor && visible;
        }
    };
    static float PanelFov(float aspect){
        return glm::max(73.f,glm::degrees(2.f*std::atan(.95f/glm::max(.1f,aspect))));
    }

    void Layout(const ExplorerCabin& cabin, bool grounded, bool powered, bool landing, bool drift,
                glm::vec3 look, float fov, glm::vec2 size,bool holographic=false,bool markers=true,
                bool showFtl=false,bool canRename=false){
        count=0;
        if(size.x<=0 || size.y<=0 || cabin.liftTime>0)return;
        if(cabin.walking && cabin.amenities.Sleeping()){
            targets[count++]={Action::Sleep,.5f*size,"Wake up",true};
            return;
        }
        const auto eye=cabin.walking?cabin.Eye():CockpitEye();
        if(!cabin.walking)look=CockpitLook();
        const auto right=glm::cross(look,glm::vec3(0,1,0));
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
                if(count)return;
            }
            if((cabin.luxury || cabin.GrandSalon()) && cabin.Inside() && !cabin.downed && cabin.passenger<0 &&
               cabin.seatTime<=0 && !cabin.amenities.Busy()){
                // Aim at the physical setting. Stack the available servings
                // on one tray so adjacent small items never overlap in the HUD.
                int best=-1;
                glm::vec2 anchor{};
                float nearest=.46f*size.y;
                for(int item:{int(LuxuryMesh::Flute),int(LuxuryMesh::Strawberry),int(LuxuryMesh::Orange),
                              int(LuxuryMesh::DippedBerry),LuxuryAmenities::bed}){
                    if(!cabin.CanReachAmenity(item))continue;
                    const auto shift=cabin.BedOffset();
                    const auto delta=shift+LuxuryAmenities::Target(item,ExplorerCabin::deck,cabin.Pelvis().z-shift.z)-eye;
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
                        targets[count++]={action,anchor,label,true};
                    };
                    if(galley){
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
            if(cabin.CanTakeControl()){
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
                }
            }
            if(cabin.AtLift() && cabin.liftTime<=0){
                const char* destination=cabin.upper?"Elevator to flight deck":"Elevator to observation deck";
                const int before=count;
                if(cabin.upper)add(Action::Lift,{0,ExplorerCabin::upperDeck,-2.5f},destination);
                else add(Action::Lift,{look.x<0?-1.34f:1.34f,.1f,-2.5f},destination);
                if(before==count)targets[count++]={Action::Lift,.5f*size,destination,true};
            }
            return;
        }
        // The three slanted displays on the flight deck.
        add(grounded?Action::Power:Action::Mode,{.625f,.216f,2.566f},
            grounded?(powered?"Power off":"Flight ready"):(drift?"Assist on":"Drift mode"));
        add(Action::Leave,{0,.216f,2.566f},cabin.consolePilot?"Release control":"Exit seat");
        add(grounded?Action::Hatch:Action::Land,{-.625f,.216f,2.566f},
            grounded?(powered?"Power off first":DoorLabel(cabin.open)):
            landing?"Cancel landing":"Auto land",!grounded || !powered);
        if(!grounded)add(Action::Hatch,{0,.60f,2.566f},DoorLabel(cabin.open));
        add(Action::Gravity,{.625f,.60f,2.566f},gravity);
        add(Action::Sticks,{0,.056f,2.45f},holographic?"Analogue sticks":"Holographic sticks");
        add(Action::TranslateGrip,PilotSeat::Pivot(1)+glm::vec3(0,.147f,0),"Drag to move",powered);
        add(Action::SteerGrip,PilotSeat::Pivot(-1)+glm::vec3(0,.147f,0),"Drag to steer",powered);
        add(Action::Markers,{-.625f,.60f,2.566f},MarkerLabel(markers));
        add(Action::Ramp,{0,grounded?.60f:.405f,2.566f},RampLabel(cabin.rampEnabled),!grounded || !powered);
        if(showFtl)add(Action::FlightNav,FlightNavScreen(),"FTL");
        if(canRename)add(Action::Rename,{.625f,.92f,2.566f},"Rename ship");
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
