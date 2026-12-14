#pragma once
#include "ExplorerCabin.h"
#include <array>

// All targets live in the hull frame, in metres. Project before adding the
// astronomical world position so a keypad stays pickable at interstellar scales.
struct ExplorerInteraction {
    enum class Action { None, Hatch, Sit, Power, Leave, Land, Mode, Gravity,
                        CarryBack, CarryShoulder, SetDown, Sticks, TranslateGrip, SteerGrip, Markers,
                        GrabItem, StowItem, PlaceItem, DropItem, ItemInventory, UseVehicle, FlightNav, ScanCard };
    struct Target {
        Action action;
        glm::vec2 pixel;
        const char* label;
        bool enabled;
    };
    static constexpr int maxTargets=9;
    std::array<Target,maxTargets> targets{};
    int count=0;
    static const char* MarkerLabel(bool visible){return visible?"Hide markers":"Show markers";}
    static glm::vec3 CockpitEye(){return PilotSeat::eye;}
    static glm::vec3 CockpitLook(){return glm::normalize(glm::vec3(0,-.105f,1));}
    static glm::vec3 GravitySwitch(){return {.625f,.34f,2.615f};}
    // Surface cameras may be following the suit from several metres back.
    // Aim with the rendered eye, but only offer a panel the suit can reach.
    struct ExteriorPad {
        glm::vec3 eye{},pelvis{};
        glm::mat3 cameraToHull{1};
        float fov=60.f;
        bool Test(glm::vec2 size,const glm::vec2* cursor=nullptr)const{
            if(size.x<=0 || size.y<=0 || std::abs(pelvis.x)>=3.f)return false;
            const float focal=.5f*size.y/std::tan(glm::radians(.5f*fov));
            for(float side:{1.f,-1.f}){
                const auto pad=ExplorerCabin::HatchPad(side,false)-glm::vec3(0,0,.018f);
                if(pelvis.z>=pad.z || eye.z>=pad.z || glm::distance(pelvis,pad)>2.15f)continue;
                const auto point=glm::transpose(cameraToHull)*(pad-eye);
                if(point.z>=-.06f)continue;
                const auto mid=.5f*size;
                const auto offset=glm::abs(glm::vec2(point)*(focal/point.z));
                if(offset.x>mid.x || offset.y>mid.y)continue;
                if(!cursor)return true;
                // Intersect the actual face, so a grazing view does not leave
                // an oversized rectangular click target beside the jamb.
                const auto ray=cameraToHull*glm::vec3(cursor->x-mid.x,mid.y-cursor->y,-focal);
                if(ray.z<=0.f)continue;
                const auto d=glm::abs(eye+ray*((pad.z-eye.z)/ray.z)-pad);
                if(d.x<=.155f && d.y<=.215f)return true;
            }
            return false;
        }
    };
    static float PanelFov(float aspect){
        return glm::max(73.f,glm::degrees(2.f*std::atan(.95f/glm::max(.1f,aspect))));
    }

    void Layout(const ExplorerCabin& cabin, bool grounded, bool powered, bool landing, bool drift,
                glm::vec3 look, float fov, glm::vec2 size,bool holographic=false,bool markers=true){
        count=0;
        if(size.x<=0 || size.y<=0)return;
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
            if(cabin.AtControls()){
                add(Action::Sit,{0,.63f,1.04f},"Pilot seat");
                add(Action::Gravity,GravitySwitch(),gravity);
            }else if(cabin.AtDoor()){
                const bool inside=cabin.Inside();
                const bool enabled=cabin.CanToggleDoor(grounded);
                const char* label=cabin.OnRamp()?"Clear ramp":
                    cabin.open?"Close ramp":"Open ramp";
                for(float side:{1.f,-1.f}){
                    const auto pad=ExplorerCabin::HatchPad(side,inside);
                    if((inside?1.f:-1.f)*(eye.z-pad.z)>.03f)add(Action::Hatch,pad,label,enabled);
                }
            }
            return;
        }
        // The three slanted displays on the flight deck.
        add(grounded?Action::Power:Action::Mode,{.625f,.216f,2.566f},
            grounded?(powered?"Power off":"Flight ready"):(drift?"Assist on":"Drift mode"));
        add(Action::Leave,{0,.216f,2.566f},"Exit seat");
        add(grounded?Action::Hatch:Action::Land,{-.625f,.216f,2.566f},
            grounded?(powered?"Power off first":cabin.open?"Close ramp":"Open ramp"):
            landing?"Cancel landing":"Auto land",!grounded || !powered);
        if(!grounded)add(Action::Hatch,{0,.60f,2.566f},cabin.open?"Close ramp":"Open ramp");
        add(Action::Gravity,{.625f,.60f,2.566f},gravity);
        add(Action::Sticks,{0,.056f,2.45f},holographic?"Analogue sticks":"Holographic sticks");
        add(Action::TranslateGrip,PilotSeat::Pivot(1)+glm::vec3(0,.147f,0),"Drag to move",powered);
        add(Action::SteerGrip,PilotSeat::Pivot(-1)+glm::vec3(0,.147f,0),"Drag to steer",powered);
        add(Action::Markers,{-.625f,.60f,2.566f},MarkerLabel(markers));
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
            if(!t.enabled || (t.action!=Action::Sit && t.action!=Action::Hatch && t.action!=Action::Gravity))continue;
            const float distance=glm::distance(t.pixel,.5f*size);
            if(distance<nearest){nearest=distance;pick=t.action;}
        }
        return pick;
    }
};
