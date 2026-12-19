#pragma once
#include "Astronaut.h"
#include "ExplorerCabin.h"
#include "ExplorerSeats.h"
#include "FlightSticks.h"
#include "LuxuryMesh.h"
#include "VehicleRider.h"
#include <cmath>
#include <vector>

namespace SandboxActors {
enum class Clip { Idle, Walk, Run, Sneak, Crouch, Jump, Scan, HoldHands,
                  Kestrel, Flux, Meridian, Pioneer, Atlas, Scout, FormulaCar, Chair, Helm,
                  Pistol, Carbine, Bed, Count };
inline constexpr const char* names[]={"Idle","Walk","Run","Sneak","Crouch","Jump","Scan","Hold hands",
    "Mount Kestrel","Mount Flux","Enter Meridian","Enter Pioneer","Enter Atlas","Enter Scout",
    "Enter Formula","Passenger seat","Pilot seat","Aim pistol","Aim carbine","Sleep in bed"};
static_assert(std::size(names)==unsigned(Clip::Count));
inline constexpr int Vehicle(Clip clip){
    constexpr int models[]={2,3,0,1,4,5,Formula::first};
    return clip>=Clip::Kestrel && clip<=Clip::FormulaCar?models[int(clip)-int(Clip::Kestrel)]:-1;
}
inline constexpr double Duration(Clip clip){
    if(clip==Clip::Bed)return 8.;
    return clip==Clip::Scan?3.:clip==Clip::Crouch || clip>=Clip::Chair?5.:Vehicle(clip)>=0?3.5:8.;
}

class Playback {
    static constexpr int rate=120;
    static constexpr float gravity=9.81f;
    using Style=AstronautMesh::Style;
    struct Frame {
        SuitPhysics gait;
        double distance=0;
    };
    // Sample each physics tick once. Rewinding and changing the camera simply
    // read that tick again, before any arm or head constraints are applied.
    struct Track {
        Clip clip=Clip::Count;
        Appearance::Look look{};
        std::vector<Frame> frames;

        const Frame& Sample(Clip motion,Style style,const Appearance::Look& choice,unsigned tick,unsigned player){
            const bool moving=motion==Clip::Walk || motion==Clip::Run || motion==Clip::Sneak ||
                              motion==Clip::Jump || motion==Clip::HoldHands;
            const auto step=[&](SuitPhysics& gait,bool lowWalk=false){
                return gait.Advance(1.f/rate,{0,float(moving || lowWalk)},{0,1},motion==Clip::Run,gravity,0,
                                    [](glm::vec2){return 0.f;}).y;
            };
            if(clip!=motion || look!=choice || frames.empty() || frames.front().gait.style!=style){
                clip=motion;
                look=choice;
                frames.clear();
                frames.reserve(unsigned(Duration(clip)*rate)+1);
                auto& gait=frames.emplace_back().gait;
                gait.style=style;
                gait.SetMovement(look,false,clip==Clip::Sneak);
                // Settle the stance before frame zero. Give the second walker
                // a slightly different phase while keeping both at full pace.
                for(unsigned i=0;i<rate*3/4+player*rate/5;++i)step(gait);
            }
            while(frames.size()<=tick){
                const auto start=frames.size()-1;
                auto& next=frames.emplace_back(frames.back());
                if(clip==Clip::Jump && start%(2*rate)==rate/4)next.gait.Jump();
                // Use the same stance and movement inputs as gameplay so
                // scrubbing covers entry, a hold, low steps and recovery.
                if(clip==Clip::Crouch && (start==rate/4 || start==rate*15/4))
                    next.gait.SetMovement(look,start==rate/4,false);
                next.distance+=step(next.gait,clip==Clip::Crouch && start>=rate*5/4 && start<rate*3);
            }
            return frames[tick];
        }
    } tracks[2];

    SharedProp::Catalog chairs;
    SharedProp::Catalog berth;
    void StageBed(Astronaut& actors,Multiplayer::Pose& guest,glm::vec3 eye,float seconds){
        const auto origin=LuxuryMesh::Yacht::at(LuxuryMesh::berthX,0,LuxuryMesh::berthZ);
        if(berth.empty()){
            std::vector<AstronautMesh::Vertex> mesh;
            LuxuryMesh::Yacht suite{{mesh,true},false};
            suite.bespokeBerth();
            auto bed=std::make_shared<SharedProp::Model>();
            bed->size=1;
            for(const auto& v:mesh)bed->vertices.push_back({v.position-origin,v.normal,v.color});
            berth.push_back(bed);
        }
        actors.SetSharedProps(berth);
        actors.AddVehicle(SharedProp::first,glm::translate(glm::mat4(1),-eye));
        ExplorerCabin cabin;
        cabin.walking=true;
        cabin.luxury=1;
        cabin.suit.style=actors.style;
        cabin.suit.SetMovement(guest.look,false,false);
        cabin.feet={-1.f,LuxuryMesh::berthZ};
        cabin.StandOn(cabin.deck);
        const auto rig=actors.PilotRig();
        const glm::vec3 look(-1,0,0);
        cabin.SleepInBed(look,1,rig);
        const float wake=float(Duration(Clip::Bed))-ExplorerCabin::bedDuration-.25f;
        cabin.AnimateCrewTime(glm::max(0.f,glm::min(seconds,wake)-.25f));
        cabin.amenities.age=glm::max(0.f,glm::min(seconds,wake)-.25f);
        if(seconds>=wake){
            cabin.WakeFromBed(look);
            cabin.AnimateCrewTime(seconds-wake);
        }
        guest.crew=cabin.Pelvis();
        guest.bones=cabin.WalkingPose(look);
        auto anchor=glm::vec3(0,cabin.amenities.Sleeping()?0.f:-.91f,0);
        cabin.AnimateCrew(guest.bones,guest.crew,anchor,{},rig);
        SuitPhysics::SizePose(guest.bones,actors.style,anchor,guest.look);
        guest.sleepSlot=cabin.SleepSlot();
        actors.AddCrew(guest,guest.crew-origin-eye,0,gravity);
    }
    void StageChair(Astronaut& actors,Multiplayer::Pose& guest,glm::vec3 eye,bool helm,float seconds){
        // Isolate one actual Explorer seat so the orbit camera can inspect
        // either side of the transfer without the hull obscuring the view.
        if(chairs.empty()){
            for(int i:{-1,0}){
                std::vector<AstronautMesh::Vertex> mesh;
                ExplorerSeats::Append(mesh,true,true,i);
                if(i<0){
                    Fleet::Builder controls{mesh,true};
                    FlightSticks::Append(controls);
                }
                auto chair=std::make_shared<SharedProp::Model>();
                const auto origin=i<0?PilotSeat::origin:PassengerSeats::Origin(i);
                chair->size=1;
                for(const auto& v:mesh)chair->vertices.push_back({v.position-origin,v.normal,v.color});
                chairs.push_back(chair);
            }
        }
        actors.SetSharedProps(chairs);
        actors.AddVehicle(SharedProp::first+int(!helm),glm::translate(glm::mat4(1),-eye));
        const auto origin=helm?PilotSeat::origin:PassengerSeats::Origin(0);
        const glm::vec3 look(0,0,1);
        ExplorerCabin c;
        c.walking=true;
        c.suit.style=actors.style;
        c.suit.SetMovement(guest.look,false,false);
        c.feet={0,helm?PilotSeat::stand:origin.z};
        c.StandOn(c.deck);
        const auto rig=actors.PilotRig();
        c.Transfer(c.Eye(),look,helm,false,rig);
        if(helm)c.helmSeated=true;
        else c.passenger=0;
        c.AnimateCrewTime(glm::max(0.f,glm::min(seconds,5.f-seconds)-.20f));
        guest.crew=c.Pelvis();
        guest.bones=helm?Astronaut::PilotPose({},look,1,rig,c.suit.Size()):c.ChairPose(rig);
        auto anchor=helm?c.PilotAnchor():c.ChairAnchor();
        c.AnimateCrew(guest.bones,guest.crew,anchor,{},rig);
        SuitPhysics::SizePose(guest.bones,actors.style,anchor,guest.look);
        actors.AddCrew(guest,guest.crew-origin-eye,0,gravity);
    }

public:
    // Metres in the stage frame, Y up and +Z forward. Keep the pelvis over
    // the origin and pass the accumulated forward travel to the floor.
    glm::vec3 feet[4]{};
    int footCount=0;
    float travel=0;

    bool Stage(Astronaut& actors,Clip clip,double seconds,glm::vec3 eye,bool woman,bool suited,bool mixed=false){
        actors.active=false;
        actors.ClearVisitors();
        footCount=0;
        travel=0;
        if(unsigned(clip)>=unsigned(Clip::Count) || !std::isfinite(seconds) || !actors.Prepare())return false;
        seconds=std::fmod(seconds,Duration(clip));
        if(seconds<0)seconds+=Duration(clip);
        const unsigned tick=unsigned(std::floor(seconds*rate+1.e-8));
        const bool pair=clip==Clip::HoldHands;
        constexpr float spacing=1.02f; // Adult follow distance in PlayerSocial.
        const Multiplayer::SocialState link{Multiplayer::SocialAction::HoldHands,Multiplayer::SocialStatus::Active,
                                             0,1,1,seconds};
        const Style styles[]={woman?Style::Woman:Style::Man,woman?Style::Man:Style::Woman};
        actors.style=styles[0];
        actors.look[Appearance::Mode]=!suited;
        for(unsigned i=0;i<(pair?2u:1u);++i){
            const auto style=styles[i];
            Multiplayer::Pose guest;
            guest.mode=Multiplayer::Pose::Suit;
            guest.style=unsigned(style);
            guest.look=actors.look;
            if(i && mixed)guest.look[Appearance::Mode]=suited;
            guest.haircut=actors.Haircut(guest.style);
            guest.outfit=actors.outfit;
            guest.visorRaised=actors.visorRaised;
            if(clip==Clip::Bed){
                StageBed(actors,guest,eye,float(seconds));
                return true;
            }
            if(clip==Clip::Chair || clip==Clip::Helm){
                StageChair(actors,guest,eye,clip==Clip::Helm,float(seconds));
                return true;
            }
            if(const int model=Vehicle(clip);model>=0){
                const auto origin=VehicleSeats::Stand(model,1)+glm::vec3(.38f,0,-.68f);
                glm::vec3 motion(-1,1,0);
                for(unsigned j=0;j<tick;++j)VehicleRider::Advance(motion,1.f/rate,0,true,model,origin);
                const auto frame=VehicleRider::Sample(model,motion,style,actors.PilotRig(),origin,guest.look);
                actors.AddVehicle(model,glm::translate(glm::mat4(1),-eye),0,1,style,&frame);
                guest.axes=glm::mat3(frame.chassis);
                guest.bones=frame.bones;
                if(actors.Helmeted())SuitPhysics::SeatHelmet(guest.bones);
                actors.AddCrew(guest,CabinMotion::Point(frame.chassis,frame.pelvis)-eye,0,gravity);
                return true;
            }
            const auto& frame=tracks[i].Sample(clip,style,guest.look,tick,i);
            if(!i)travel=float(frame.distance);
            const float x=pair?(float(i)-.5f)*spacing:0.f;
            const glm::vec3 root(x,frame.gait.Height(),0);
            guest.bones=frame.gait.Bones(0,0,0,0);
            glm::vec3 gaze(0,0,1);
            if(clip==Clip::Scan){
                const float phase=float(seconds/2.35);
                actors.ScanPose(phase,&guest.bones);
                gaze.y=-.53f*glm::smoothstep(0.f,.29f,phase)*(1.f-glm::smoothstep(.75f,1.f,phase));
            }
            if(pair && !i && seconds<Astronaut::handJoinSeconds)
                actors.PoseSocial(link,i,{spacing,0,0},styles[1],&guest.bones);
            SuitPhysics::TrackHead(guest.bones,gaze,AstronautMesh::Helmeted(style,guest.look));
            SuitPhysics::SizePose(guest.bones,style,{0,frame.gait.FootAnchor(),0},guest.look);
            if(clip==Clip::Pistol || clip==Clip::Carbine){
                const auto kind=clip==Clip::Pistol?PickupMesh::Kind::Heritage:PickupMesh::Kind::Ridge;
                actors.StagePickup(guest,root-eye,PickupMesh::Id(kind),float(seconds));
            }
            for(int side=0;side<2;++side){
                const auto& boot=guest.bones[AstronautMesh::BootX+side];
                feet[footCount++]=root+glm::vec3(boot*glm::vec4(side?-.145f:.145f,0,0,1));
            }
            actors.AddCrew(guest,root-eye,i,gravity);
        }
        if(pair)actors.LinkHands(link);
        return true;
    }
};
}
