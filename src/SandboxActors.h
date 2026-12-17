#pragma once
#include "Astronaut.h"
#include <cmath>
#include <vector>

namespace SandboxActors {
enum class Clip { Idle, Walk, Run, Sneak, Crouch, Jump, Scan, HoldHands, Count };
inline constexpr const char* names[]={"Idle","Walk","Run","Sneak","Crouch","Jump","Scan","Hold hands"};
static_assert(std::size(names)==unsigned(Clip::Count));
inline constexpr double Duration(Clip clip){return clip==Clip::Scan?3.:clip==Clip::Crouch?5.:8.;}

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
