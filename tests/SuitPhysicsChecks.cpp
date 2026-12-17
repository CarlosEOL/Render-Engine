#include "SuitPhysics.h"
#include "Appearance.h"
#include "AppearanceEditor.h"
#include "CrewOutfit.h"
#include "HelmAim.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>

namespace {
using glm::vec2;
using glm::vec3;
constexpr vec2 forward(0,1);
float Flat(vec2){return 0;}
void Check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}

// The heel can lift while the toe stays planted. Check the toe against
// the original terrain plane and make sure the shoe rolls on that axis.
float ToeError(const SuitPhysics& suit,const SuitPhysics::Pose& pose,int i){
    const auto& foot=suit.Boot(i);
    const auto& boot=pose[AstronautMesh::BootX+i];
    const vec3 right=glm::normalize(glm::cross(foot.normal,vec3(foot.forward.x,0,foot.forward.y)));
    const vec3 base(foot.offset.x,foot.height-suit.Height(),foot.offset.y);
    const vec3 expected=base+.21f*glm::cross(right,foot.normal);
    const float x=i?-.145f:.145f;
    const vec3 toe(boot*glm::vec4(x,0,.21f,1)),heel(boot*glm::vec4(x,0,-.11f,1));
    Check(glm::distance(vec3(boot[0]),right)<.001f,"Boot rolled sideways off the ground");
    Check(glm::dot(heel-base,foot.normal)>=-.001f,"Planted heel went below the ground");
    if(glm::dot(foot.offset,foot.forward)>=-.05f)
        Check(glm::distance(vec3(boot[1]),foot.normal)<.001f,"Flat sole did not align to terrain");
    return glm::distance(toe,expected);
}

enum class Motion {Walk,Run,Jump,Crouch,Sneak};
struct MotionTrace {
    // Shoulder, wrist and knee in the moving player's frame, in metres.
    std::array<std::array<vec3,3>,8> samples{};
    float travel=0,peak=0;
    int airborne=0;
};
MotionTrace Trace(AstronautMesh::Style style,const Appearance::Look& look,Motion motion){
    using namespace AstronautMesh;
    constexpr float dt=1.f/120;
    const bool jump=motion==Motion::Jump,crouch=motion==Motion::Crouch,sneak=motion==Motion::Sneak;
    SuitPhysics suit;
    suit.style=style;
    MotionTrace trace;
    float launch=0;
    for(int frame=0;frame<192;++frame){
        suit.SetMovement(look,crouch,sneak);
        if(frame==120 && jump){launch=suit.Height();suit.Jump();}
        const auto left=suit.Boot(0),right=suit.Boot(1);
        // Holding run must not override crouch or sneak.
        const auto step=suit.Advance(dt,jump?vec2(0):forward,forward,motion!=Motion::Walk && !jump,9.81f,0,Flat);
        trace.travel+=step.y;
        if(suit.Airborne()){
            ++trace.airborne;
            trace.peak=std::max(trace.peak,suit.Height()-launch);
        }
        const auto bones=suit.Bones(0,0,jump?0.f:1.f,0);
        const auto dressed=Appearance::CasualPose(bones,style==Style::Woman);
        for(int side=0;side<2;++side){
            const int leg=ThighX+2*side,boot=BootX+side;
            const float sign=side?-1.f:1.f;
            const glm::vec4 knee(.113f*sign,.49f,.016f,1),ankle(.145f*sign,.13f,0,1);
            Check(glm::distance(dressed[leg]*knee,dressed[leg+1]*knee)<1.e-5f &&
                  glm::distance(dressed[leg+1]*ankle,dressed[boot]*ankle)<1.e-5f,
                  "Civilian leg separated at knee or ankle");
            Check(dressed[boot]==bones[boot],"Civilian fitting moved the boot off its terrain target");
            const auto& foot=suit.Boot(side);
            if(!foot.planted)continue;
            const auto& prior=side?right:left;
            if(prior.planted)Check(glm::length(foot.offset+step-prior.offset)<.0001f,"Profile slid a planted boot");
            Check(ToeError(suit,bones,side)<.001f,"Profile lost visible foot contact");
        }
        // Sample across the stride, or during free flight before touchdown.
        if(frame>=124 && frame<=166 && (frame-124)%6==0){
            Check(suit.Airborne()==jump,"Unexpected gait flight state");
            trace.samples[(frame-124)/6]={vec3(bones[Body]*glm::vec4(.2f,1.48f,0,1)),
                vec3(bones[ForearmX]*glm::vec4(.355f,.932f,.016f,1)),
                vec3(bones[ShinX]*glm::vec4(.145f,.49f,0,1))};
        }
    }
    if(jump)Check(trace.airborne>0 && !suit.Airborne(),"Profile failed to land");
    else{
        const float speed=motion==Motion::Run?4.3f:1.55f*(crouch?.55f:sneak?.70f:1.f);
        Check(std::abs(suit.Velocity().y-speed)<.01f,"Wrong movement speed for stance");
    }
    return trace;
}

void MovementProfiles(){
    using AstronautMesh::Style;
    auto compare=[](const MotionTrace& a,const MotionTrace& b,Motion mode,Style rig,const char* change){
        Check(std::abs(a.travel-b.travel)<.01f && std::abs(a.peak-b.peak)<.005f &&
              std::abs(a.airborne-b.airborne)<=1,"Appearance changed travel or jump performance");
        for(int joint=0;joint<3;++joint){
            float delta=0;
            for(size_t i=0;i<a.samples.size();++i)
                delta=std::max(delta,glm::distance(a.samples[i][joint],b.samples[i][joint]));
            if(delta>.001f)continue;
            constexpr const char* names[]={"walk","run","jump","crouch","sneak"};
            std::cerr<<names[int(mode)]<<" "<<(rig==Style::Man?"man":"woman")<<" "<<change<<" delta="<<delta<<" m\n";
            throw std::runtime_error(joint==0?"Torso motion unchanged":joint==1?"Arm motion unchanged":"Leg motion unchanged");
        }
    };
    Appearance::Look build,fuller;
    build[Appearance::Muscle]=95;build[Appearance::Shoulders]=90;build[Appearance::Thighs]=85;
    fuller[Appearance::Fat]=90;fuller[Appearance::Hips]=85;fuller[Appearance::Chest]=75;
    const auto& personality=Appearance::options[Appearance::Personality];
    for(auto mode:{Motion::Walk,Motion::Run,Motion::Jump,Motion::Crouch,Motion::Sneak}){
        const auto man=Trace(Style::Man,{},mode),woman=Trace(Style::Woman,{},mode);
        compare(man,woman,mode,Style::Woman,"vs man");
        for(auto style:{Style::Man,Style::Woman}){
            const auto& baseline=style==Style::Man?man:woman;
            Appearance::Look clothes;
            clothes[Appearance::Mode]=1;
            const auto civilian=Trace(style,clothes,mode);
            compare(baseline,civilian,mode,style,"suit vs clothes");
            clothes[Appearance::Personality]=2;
            compare(civilian,Trace(style,clothes,mode),mode,style,"confident in clothes");
            compare(baseline,Trace(style,build,mode),mode,style,"athletic");
            compare(baseline,Trace(style,fuller,mode),mode,style,"fuller");
            for(int i=1;i<=personality.Max();++i){
                Appearance::Look custom;
                custom[Appearance::Personality]=std::uint8_t(i);
                compare(baseline,Trace(style,custom,mode),mode,style,personality.choices[i]);
            }
        }
        auto customized=build;
        customized[Appearance::Personality]=3;
        customized[Appearance::Mode]=1;
        for(auto style:{Style::Boy,Style::Girl})
            Check(Trace(style,{},mode).samples==Trace(style,customized,mode).samples,"Adult movement affected a child rig");
    }
    for(auto style:{Style::Man,Style::Woman}){
        SuitPhysics gait;
        gait.style=style;
        gait.Advance(0,{},forward,false,9.81f,1,Flat);
        const auto suited=gait.Bones(1,1,1,0);
        Appearance::Look clothes;
        clothes[Appearance::Mode]=1;
        gait.SetMovement(clothes,false,false);
        const auto swim=gait.Bones(1,1,1,0);
        for(auto j:{AstronautMesh::ArmX,AstronautMesh::ThighX})
            Check(glm::distance(swim[j][1],suited[j][1])>.025f,"Clothes retained the suited swimming stroke");
        gait.SetMovement({},false,false);
        Check(gait.Bones(1,1,1,0)==suited,"Suit did not restore the original swimming stroke");
    }
    std::cout<<"Outfit and gait differences, swimming, pace, jump, planted feet and child isolation passed\n";
}

void AdultCadence(){
    using AstronautMesh::Style;
    for(auto style:{Style::Man,Style::Woman})for(bool clothes:{false,true})
        for(bool runway:{false,true})for(bool run:{false,true}){
            Appearance::Look look;
            look[Appearance::Mode]=clothes;
            look[Appearance::Personality]=runway?Appearance::feminine:0;
            SuitPhysics suit;
            suit.style=style;
            suit.SetMovement(look,false,false);
            int plants=0,flight=0,last=-1;
            float lift=0;
            vec2 low(1),high(-1);
            constexpr int hz=120;
            for(int tick=0;tick<5*hz;++tick){
                suit.Advance(1.f/hz,forward,forward,run,9.81f,0,Flat);
                if(tick<hz)continue;
                Check(!suit.Airborne(),"Stride triggered a jump");
                // Use the pose available to another player. The belt must
                // rock and turn independently of the rib cage in both rigs.
                auto bones=suit.Bones(0,0,0,0);
                if(clothes)bones=Appearance::CasualPose(bones,style==Style::Woman);
                const auto& chest=bones[AstronautMesh::Body];
                const auto hips=Appearance::Pelvis(bones,clothes).Apply(chest);
                const vec2 motion(glm::dot(hips[0],chest[1]),glm::dot(hips[0],chest[2]));
                low=glm::min(low,motion);
                high=glm::max(high,motion);
                if(!suit.Boot(0).planted && !suit.Boot(1).planted)++flight;
                for(int i=0;i<2;++i)lift=std::max(lift,suit.Boot(i).height);
                if(suit.Footfall()<0)continue;
                Check(last!=suit.Footfall(),"Repeated footfall");
                last=suit.Footfall();
                ++plants;
            }
            Check(run?(plants>=11 && plants<=14):(plants>=8 && plants<=10),"Adult stride cadence drifted");
            Check(run?(flight>hz && flight<3*hz):flight==0,"Wrong running flight or walking support");
            Check(run?lift>.23f:lift<.16f,"Heel recovery did not match the stride");
            Check(low.x<-.01f && high.x>.01f && low.y<-.04f && high.y>.04f,
                  "Pelvis stopped alternating relative to the chest");
        }
    std::cout<<"Adult cadence, hip motion, walking support, running flight and heel recovery passed\n";
}

void FacingAndTravel(){
    using namespace AstronautMesh;
    for(auto direction:{vec2(1,0),vec2(-1,0),-forward}){
        SuitPhysics suit;
        suit.style=Style::Man;
        float low=1,high=-1;
        for(int tick=0;tick<360;++tick){
            suit.Advance(1.f/120,direction,forward,false,9.81f,0,Flat,true);
            if(tick<120)continue;
            const auto pose=suit.Bones(0,0,0,0);
            const auto& chest=pose[Body];
            const auto hips=Appearance::Pelvis(pose,false).Apply(chest);
            const float tilt=glm::dot(hips[0],chest[1]);
            low=std::min(low,tilt);
            high=std::max(high,tilt);
        }
        Check(low<-.01f && high>.01f,"Hips locked while facing away from travel");
    }
    // Sweep aim across the planted legs without moving the thigh sockets.
    SuitPhysics::Pose pose;
    pose.fill(glm::mat4(1));
    vec3 previous(1,0,0);
    for(int degree=0;degree<=180;++degree){
        auto& chest=pose[Body];
        chest=glm::rotate(glm::mat4(1),glm::radians(float(degree)),vec3(0,1,0));
        const vec3 axis(Appearance::Pelvis(pose,false).Apply(chest)[0]);
        Check(glm::dot(axis,previous)>.997f,"Hip rotation snapped while aiming");
        previous=axis;
    }
    std::cout<<"First-person sidesteps, reverse walking and aim turns passed\n";
}

void TrouserKnees(){
    using namespace AstronautMesh;
    // Track the back seam through heel recovery, where thigh and calf
    // compress. A good bone angle alone cannot catch inverted cloth.
    float clearance=1.f,sharpest=1.f;
    for(auto style:{Style::Man,Style::Woman})for(bool detailed:{false,true})for(bool heavy:{false,true}){
        Appearance::Look look;
        look[Appearance::Mode]=1;
        look[Appearance::Bottom]=heavy?2:1;
        if(heavy)look[Appearance::Thighs]=look[Appearance::Calves]=look[Appearance::Muscle]=look[Appearance::Fat]=100;
        const auto mesh=Appearance::Dressed(detailed,style,0,look);
        // Follow the most posterior sample on every ring, including the
        // additional close-up rows. A cargo fold can offset its height.
        std::vector<const Vertex*> rear[2];
        for(const auto& v:mesh.vertices){
            if(v.material!=TrouserKnee || v.position.y<.42f || v.position.y>.571f)continue;
            auto& samples=rear[int(v.joint)>=ThighNegX];
            if(samples.empty() || v.position.y>samples.back()->position.y+.005f)samples.push_back(&v);
            else if(v.position.z<samples.back()->position.z)samples.back()=&v;
        }
        for(const auto& seam:rear)Check(seam.size()>=(detailed?14u:7u),"Sparse rear knee seam");
        SuitPhysics suit;
        suit.style=style;
        suit.SetMovement(look,false,false);
        for(int tick=0;tick<300;++tick){
            suit.Advance(1.f/120,forward,forward,true,9.81f,0,Flat);
            if(tick<120)continue;
            const auto pose=Appearance::CasualPose(suit.Bones(0,0,0,0),style==Style::Woman);
            const Appearance::NeckRig rig(pose);
            for(int i=0;i<2;++i){
                const auto& thigh=pose[ThighX+2*i];
                const auto& shin=pose[ShinX+2*i];
                const auto axis=glm::normalize(vec3(thigh[1]+shin[1]));
                const auto front=glm::normalize(vec3(thigh[2]+shin[2]));
                const vec3 centre(thigh*glm::vec4(i?-.113f:.113f,.49f,.016f,1));
                vec2 previous{},tangent{};
                int count=0;
                for(const auto* v:rear[i]){
                    const auto p=vec3(rig(*v)*glm::vec4(v->position,1))-centre;
                    const vec2 point(glm::dot(p,axis),glm::dot(p,front));
                    if(count){
                        const auto delta=point-previous;
                        Check(delta.x>.001f,"Rear knee seam folded through itself");
                        clearance=std::min(clearance,delta.x);
                        const auto direction=glm::normalize(delta);
                        if(detailed && !heavy && count>1)
                            sharpest=std::min(sharpest,glm::dot(direction,tangent));
                        tangent=direction;
                    }
                    previous=point;
                    ++count;
                    if(std::abs(v->position.y-.49f)<.005f)
                        Check(point.y<-.055f,"Rear knee lost volume");
                }
            }
        }
    }
    std::cout<<"Minimum rear knee seam spacing "<<1000.f*clearance<<" mm, largest close-up seam turn "
             <<glm::degrees(std::acos(sharpest))<<" degrees\n";
    Check(sharpest>.866f,"Abrupt corner behind knee");
}

void GroundTransitions(){
    using namespace AstronautMesh;
    constexpr float dt=1.f/120,gravity=9.81f;
    float peakDrop=0,peakBrake=0;
    for(auto style:{Style::Man,Style::Woman}){
        Appearance::Look look;
        look[Appearance::Mode]=1;
        if(style==Style::Woman)look[Appearance::Personality]=Appearance::feminine;
        for(bool sprint:{false,true}){
            SuitPhysics moving;
            moving.style=style;
            moving.SetMovement(look,false,false);
            // Change direction at different points in the cycle, including
            // the interval when a runner has both feet off the ground.
            for(int tick=0;tick<360;++tick){
                moving.Advance(dt,forward,forward,sprint,gravity,0,Flat);
                if(tick<240)continue;
                for(vec2 command:{vec2(0),forward,vec2(1,0),-forward}){
                    auto suit=moving;
                    const bool straight=command.x==0 && command.y>=0;
                    for(int i=0;i<120;++i){
                        const float height=suit.Height();
                        const auto prior=suit.Velocity();
                        suit.Advance(dt,command,forward,sprint && !straight,gravity,0,Flat);
                        Check(!suit.Airborne(),"Direction change caused a spurious jump");
                        peakDrop=std::max(peakDrop,height-suit.Height());
                        if(straight)peakBrake=std::max(peakBrake,glm::distance(prior,suit.Velocity()));
                    }
                    if(command==vec2(0)){
                        Check(suit.Boot(0).planted && suit.Boot(1).planted &&
                              glm::length(suit.Velocity())<.01f,"Stop did not settle");
                    }else Check(glm::dot(suit.Velocity(),vec2(-command.x,command.y))>1.45f,
                               "Direction change stalled");
                }
            }
        }
    }
    std::cout<<"Peak hip drop="<<peakDrop<<" m, straight braking="<<peakBrake<<" m/s per tick\n";
    Check(peakBrake<1.35f*gravity*dt+.001f,"Releasing sprint bypassed ground traction");
    Check(peakDrop<.035f,"Hip snapped down at a change of direction");
}

void RunwayWalk(){
    using namespace AstronautMesh;
    for(auto style:{Style::Man,Style::Woman})for(bool clothes:{false,true}){
        float sway[2]{};
        for(bool run:{false,true}){
            Appearance::Look look;
            look[Appearance::Mode]=clothes;
            look[Appearance::Personality]=Appearance::feminine;
            const auto motion=run?Motion::Run:Motion::Walk;
            auto neutral=look;
            neutral[Appearance::Personality]=0;
            Check(std::abs(Trace(style,look,motion).travel-Trace(style,neutral,motion).travel)<.01f,
                  "Runway style changed travel speed");
            SuitPhysics gait;
            gait.style=style;
            gait.SetMovement(look,false,false);
            float left=0,right=0;
            for(int tick=0;tick<360;++tick){
                gait.Advance(1.f/120,forward,forward,run,9.81f,0,Flat);
                if(tick<120)continue;
                const auto pose=gait.Bones(0,0,1,0);
                const float hip=(pose[Body]*glm::vec4(0,.91f,0,1)).x;
                left=std::min(left,hip);
                right=std::max(right,hip);
                const float gap=gait.Boot(0).offset.x-gait.Boot(1).offset.x;
                Check(gap>=(clothes?.147f:.207f) && gap<(clothes?.22f:.26f),
                      "Runway steps lost their narrow track or crossed");
            }
            Check(left<-.009f && right>.009f,"Missing lateral weight transfer");
            sway[run]=right-left;
            for(int tick=0;tick<120;++tick)gait.Advance(1.f/120,{},forward,false,9.81f,0,Flat);
            Check(std::abs((gait.Bones(0,0,0,0)[Body]*glm::vec4(0,.91f,0,1)).x)<.001f,
                  "Runway sway persisted at rest");
        }
        Check(sway[0]>1.4f*sway[1],"Runway run retained full walking sway");
    }
    std::cout<<"Feminine walk and run, footwear clearance, sway and stop passed\n";
}

void CivilianWrists(){
    using namespace AstronautMesh;
    Appearance::Look look;
    look[Appearance::Mode]=1;
    look[Appearance::Top]=1; // Crew tee
    for(auto style:{Style::Man,Style::Woman})for(bool detailed:{false,true}){
        const auto mesh=Appearance::Dressed(detailed,style,0,look);
        SuitPhysics suit;
        suit.style=style;
        suit.SetMovement(look,false,false);
        for(int frame=0;frame<120;++frame)suit.Advance(1.f/120,forward,forward,true,9.81f,0,Flat);
        const auto pose=Appearance::CasualPose(suit.Bones(0,0,1,0),style==Style::Woman);
        const Appearance::NeckRig rig(pose);
        // Follow triangle indices through the wrist. Overlapping, separately
        // capped surfaces can look attached but have no path across the seam.
        struct Links {bool palm=false,arm=false;};
        std::map<unsigned,Links> links;
        for(size_t t=0;t<mesh.indices.size();t+=3)for(int k=0;k<3;++k){
            const auto i=mesh.indices[t+k];
            const auto& a=mesh.vertices[i];
            if((a.joint!=float(ForearmX) && a.joint!=float(ForearmNegX)) || a.position.y<.89f || a.position.y>.97f)continue;
            // The thumb's closed root overlaps this height interval.
            // Only the palm itself should continue into the forearm.
            const auto& digits=mesh.digits[a.joint==float(ForearmNegX)];
            if(digits.At(i,detailed)!=Digits::Palm)continue;
            const auto& b=mesh.vertices[mesh.indices[t+(k+1)%3]];
            Check(a.material==27 && b.material==27 && a.joint==b.joint,"Bare wrist lost its skin or forearm binding");
            auto& link=links[i];
            link.palm|=b.position.y<a.position.y;
            link.arm|=b.position.y>a.position.y;
            const auto edge=rig(a)*glm::vec4(a.position,1)-rig(b)*glm::vec4(b.position,1);
            Check(std::abs(glm::length(edge)-glm::distance(a.position,b.position))<1.e-5f,"Running stretched the wrist");
        }
        int samples[2]{};
        for(const auto& [i,link]:links){
            Check(link.palm && link.arm,"Civilian palm disconnected from forearm");
            ++samples[mesh.vertices[i].joint==float(ForearmNegX)];
        }
        Check(samples[0] && samples[1],"Missing civilian wrist");
    }
}

void StanceChanges(){
    for(auto style:{AstronautMesh::Style::Man,AstronautMesh::Style::Woman}){
        SuitPhysics suit;suit.style=style;
        const auto change=[&](bool crouch,bool sneak){
            const float drop=crouch?.25f:sneak?.115f:0.f;
            for(int i=0;i<120;++i){
                const float height=suit.Height(),previous=suit.StanceDrop();
                suit.SetMovement({},crouch,sneak);
                const auto move=suit.Advance(1.f/120,{},forward,false,9.81f,0,Flat);
                Check(glm::length(move)<1.e-6f && suit.Boot(0).planted && suit.Boot(1).planted,
                      "Changing stance shifted the player");
                Check(std::abs(suit.StanceDrop()-previous)<.04f && std::abs(suit.Height()-height)<.03f,
                      "Abrupt stance transition");
            }
            Check(std::abs(suit.StanceDrop()-drop)<.005f,"Stance blend did not settle");
            const auto bones=suit.Bones(0,0,0,0);
            const auto hip=bones[AstronautMesh::Body]*glm::vec4(0,.91f,0,1);
            const auto knee=bones[AstronautMesh::ShinX]*glm::vec4(.145f,.49f,0,1);
            Check(crouch?hip.z<-.12f && knee.z<.235f:sneak?hip.z<-.035f:std::abs(hip.z)<.001f,
                  "Low stance did not balance the pelvis over the feet");
            return suit.Height();
        };
        suit.Advance(0,{},forward,false,9.81f,0,Flat);
        const float standing=change(false,false);
        // In the editor, Appearance::Body is a page, not the torso joint.
        // A head turn must not drag the sleeves or change the leg solve.
        auto pose=suit.Bones(0,0,0,0);
        const bool woman=style==AstronautMesh::Style::Woman;
        const auto still=Appearance::CasualPose(pose,woman);
        SuitPhysics::TrackHead(pose,glm::normalize(vec3(-.7f,-.38f,.6f)),false);
        const auto turned=Appearance::CasualPose(pose,woman);
        Check(glm::length(turned[AstronautMesh::Head][2]-still[AstronautMesh::Head][2])>.3f,
              "Test gaze did not turn");
        for(int j=AstronautMesh::ArmX;j<AstronautMesh::JointCount;++j)
            Check(still[j]==turned[j],"Turning the head moved a fitted limb");
        Check(std::abs(standing-change(true,false)-.25f)<.03f,"Incorrect crouch depth");
        Check(std::abs(standing-change(false,true)-.115f)<.03f,"Incorrect sneak depth");
        Check(std::abs(standing-change(true,true)-.25f)<.03f,"Crouch must take priority over sneaking");
        Check(std::abs(standing-change(false,false))<.005f,"Did not stand back up");

        for(float grade:{-.32f,.32f}){
            SuitPhysics slope;
            slope.style=style;
            const auto ground=[grade](vec2 p){return grade*p.x+.18f*p.y;};
            slope.Advance(0,{},forward,false,9.81f,0,ground);
            slope.SetMovement({},true,false);
            for(int frame=0;frame<120;++frame){
                slope.Advance(1.f/120,{},forward,false,9.81f,0,ground);
                const auto pose=slope.Bones(0,0,0,0);
                for(int i=0;i<2;++i){
                    const auto& foot=slope.Boot(i);
                    const auto sole=pose[AstronautMesh::BootX+i]*glm::vec4(i?-.145f:.145f,0,0,1);
                    const vec3 target(foot.offset.x,foot.height-slope.Height(),foot.offset.y);
                    Check(foot.planted && glm::distance(vec3(sole),target)<.001f,"Crouching on a slope detached the sole");
                }
            }
            const auto hips=[&](){return slope.Bones(0,0,0,0)[AstronautMesh::Body]*glm::vec4(0,.91f,0,1);};
            const auto start=hips();
            slope.Jump();
            slope.Advance(1.f/120,{},forward,false,9.81f,0,ground);
            Check(slope.Airborne() && glm::distance(hips(),start)<.01f,"Pelvis snapped on takeoff from crouch");
        }
    }
}

void Contacts(int hz,bool run){
    SuitPhysics suit;
    vec2 pos(0);
    auto floor=[&](vec2 p){
        p+=pos;
        return .26f*p.x+.08f*std::sin(p.y*1.4f);
    };
    float dt=1.f/hz;
    suit.Advance(0,{},forward,false,9.81f,0,floor);
    Check(suit.Boot(0).height-suit.Boot(1).height>.08f,"Boots ignored the cross slope");
    Check(suit.Boot(0).normal.x<-.2f,"Ankle did not tilt on the grade");
    int contacts[2]{};
    float worst=0;
    for(int frame=0;frame<hz*5;++frame){
        const auto a=suit.Boot(0),b=suit.Boot(1);
        vec2 input=frame<hz*3?forward:vec2(0);
        vec2 motion=suit.Advance(dt,input,forward,run,9.81f,0,floor);
        pos+=motion;
        auto pose=suit.Bones(0,0,1,0);
        for(const auto& bone:pose)
            Check(std::abs(glm::determinant(glm::mat3(bone))-1)<.001f,"Invalid rigid body transform");
        for(int i=0;i<2;++i){
            auto& foot=suit.Boot(i);
            if(!foot.planted)continue;
            const auto& prior=i?b:a;
            if(prior.planted){
                Check(glm::length(foot.offset+motion-prior.offset)<.0001f,"Planted foot slid");
                Check(foot.height==prior.height,"Planted foot changed elevation");
            }else ++contacts[i];
            worst=std::max(worst,ToeError(suit,pose,i));
        }
    }
    std::cout<<hz<<" Hz "<<(run?"run":"walk")<<" distance="<<pos.y<<" contact error="<<worst<<" m\n";
    Check(worst<.001f,"Visible boot detached from contact");
    Check(contacts[0]>=3 && contacts[1]>=3,"Both feet must step");
    Check(suit.Boot(0).planted && suit.Boot(1).planted && !suit.Airborne(),"Did not settle after stopping");
}

void Stride(bool run){
    using namespace AstronautMesh;
    SuitPhysics suit;
    constexpr float dt=1.f/120;
    int plants=0;
    bool toeDown=false,toeUp=false;
    float maxTravel=0;
    for(int frame=0;frame<360;++frame){
        const auto a=suit.Boot(0),b=suit.Boot(1);
        const auto motion=suit.Advance(dt,forward,forward,run,9.81f,0,Flat);
        if(frame<120)continue;
        const auto pose=suit.Bones(0,0,1,0);
        for(int i=0;i<2;++i){
            const auto& before=i?b:a;
            const auto& foot=suit.Boot(i);
            maxTravel=std::max(maxTravel,glm::length(foot.offset+motion-before.offset));
            if(!foot.planted){
                toeDown|=pose[BootX+i][2].y<-.05f;
                toeUp|=pose[BootX+i][2].y>.02f;
            }else if(!before.planted){
                ++plants;
                Check(suit.Boot(1-i).offset.y<-.15f,"Support boot never passed behind the hips");
                float left=(pose[ForearmX]*glm::vec4(.355f,.932f,.016f,1)).z;
                float right=(pose[ForearmNegX]*glm::vec4(-.355f,.932f,.016f,1)).z;
                Check((i?left-right:right-left)>.2f,"Arms did not oppose the leading leg");
            }
        }
    }
    std::cout<<(run?"Run":"Walk")<<" plants in 2 s="<<plants<<" max boot travel per tick="<<maxTravel<<" m\n";
    Check(plants>=4 && plants<=14,"Unexpected step cadence");
    Check(maxTravel<(run?.13f:.05f),"Swing boot skipped part of the stride");
    Check(toeDown && toeUp,"Missing ankle roll during swing");

    const auto before=suit.Bones(0,0,1,0);
    suit.Jump();
    suit.Advance(dt,forward,forward,run,9.81f,0,Flat);
    const auto after=suit.Bones(0,0,1,0);
    Check(suit.Airborne(),"Failed to jump mid-stride");
    for(int i=0;i<2;++i){
        glm::vec4 ankle(i?-.145f:.145f,.13f,0,1);
        Check(glm::length(after[BootX+i]*ankle-before[BootX+i]*ankle)<.025f,"Boot snapped at takeoff");
    }
}

void LimbClearance(float gravity,bool run,bool rapid=false,bool runway=false){
    using namespace AstronautMesh;
    SuitPhysics suit;
    if(runway){
        suit.style=Style::Woman;
        Appearance::Look look;
        look[Appearance::Personality]=Appearance::feminine;
        suit.SetMovement(look,false,false);
    }
    vec2 pos(0);
    const auto floor=[&](vec2 p){
        p+=pos;
        return rapid?.29f*p.x+.06f*std::sin(5*p.y):.18f*p.x+.06f*std::sin(3*p.y);
    };
    const vec2 directions[]{forward,{1,0},{-1,0},-forward,forward,{},vec2(.65f,.76f),{}};
    vec3 previous[2]{};
    float boots=1,legs=1,sleeves=1,contact=0,travel=0;
    for(int frame=0;frame<(rapid?9600:1440);++frame){
        // Vary turn and jump timing independently to exercise reversals
        // throughout both the swing and the weight transfer.
        const int index=rapid?(frame/51)*7+(frame/193)*3:frame/90;
        const auto input=directions[index%8];
        if(rapid?frame%277==260:(frame==260 || frame==799))suit.Jump();
        pos+=suit.Advance(1.f/120,input,forward,run,gravity,0,floor);
        const auto pose=suit.Bones(0,0,1,0);
        vec3 hip[2],knee[2],ankle[2],heel[2],toe[2],elbow[2],hand[2];
        for(int i=0;i<2;++i){
            float s=i?-1.f:1.f;
            auto point=[&](int joint,float x,float y,float z=0.f){
                return vec3(pose[joint]*glm::vec4(s*x,y,z,1));
            };
            hip[i]=point(ThighX+2*i,.145f,.91f);
            knee[i]=point(ShinX+2*i,.145f,.49f);
            ankle[i]=point(BootX+i,.145f,.13f);
            if(frame)travel=std::max(travel,glm::distance(ankle[i],previous[i]));
            previous[i]=ankle[i];
            heel[i]=point(BootX+i,.145f,.085f,-.04f);
            toe[i]=point(BootX+i,.145f,.085f,.14f);
            elbow[i]=point(ArmX+2*i,.34f,1.16f);
            hand[i]=point(ForearmX+2*i,.34f,.765f,.016f);
            Check(glm::length(elbow[i]-point(ForearmX+2*i,.34f,1.16f))<.0001f,"Elbow detached");
            Check(glm::length(knee[i]-point(ThighX+2*i,.145f,.49f))<.0001f,"Knee detached");
            Check(glm::length(ankle[i]-point(ShinX+2*i,.145f,.13f))<.0001f,"Ankle detached");
            const auto& foot=suit.Boot(i);
            if(foot.planted)contact=std::max(contact,ToeError(suit,pose,i));
        }
        // Independently sample the rendered bones, including their interiors.
        for(int k=0;k<=12;++k){
            const float t=k/12.f;
            auto distance=[&](vec3 p,vec3 a,vec3 b){
                float u=glm::clamp(glm::dot(p-a,b-a)/glm::dot(b-a,b-a),0.f,1.f);
                return glm::distance(p,glm::mix(a,b,u));
            };
            boots=std::min(boots,distance(glm::mix(heel[0],toe[0],t),heel[1],toe[1]));
            for(int i=0;i<2;++i){
                for(vec3 p:{glm::mix(hip[i],knee[i],t),glm::mix(knee[i],ankle[i],t)}){
                    legs=std::min({legs,distance(p,hip[1-i],knee[1-i]),distance(p,knee[1-i],ankle[1-i])});
                    for(int arm=0;arm<2;++arm)sleeves=std::min(sleeves,distance(p,elbow[arm],hand[arm]));
                }
            }
        }
    }
    std::cout<<"Turns g="<<gravity<<" run="<<run<<" rapid="<<rapid<<" boots="<<boots<<" legs="<<legs
             <<" sleeves="<<sleeves<<" contact error="<<contact<<" m\n";
    Check(boots>.20f && legs>.19f && sleeves>.18f,"Limbs interpenetrated during a turn");
    Check(contact<.001f,"Turn displaced a planted boot");
    Check(travel<.19f,"Ankle skipped a swing during a reversal");
}

void HelmGaze(){
    using namespace AstronautMesh;
    const vec2 size(1536,864);
    constexpr float fov=60.f;
    const vec3 up(0,1,0);
    HelmAim view;
    auto cursor=size*.5f;
    view.Move(cursor,{120,-27},size,fov,false,false);
    Check(view.front==vec3(0,0,1) && cursor==vec2(888,405),"Pointer movement steered the camera");
    view.Move(cursor,{105,-44},size,fov,true,false);
    Check(view.front.x<0 && view.front.y>0 && cursor==vec2(888,405),"Free-look failed to hold the cursor");
    const auto front=view.front;
    view.Move(cursor,{900,0},size,fov,false,true);
    Check(view.front==front && cursor.x==size.x,"Stick or map drag panned the camera");
    view.Move(cursor,{30,0},size,fov,false,false);
    Check(view.front.x<front.x && cursor.x==size.x,"Edge pan failed");
    view.Move(cursor,{0,0},size,fov,false,false);
    const vec3 right=glm::normalize(glm::cross(view.front,up));
    const vec3 target=glm::normalize(view.front+.4f*right-.17f*glm::cross(right,view.front));
    cursor=size*.5f+vec2(.4f,.17f)*(.5f*size.y/std::tan(glm::radians(.5f*fov)));
    const auto aim=HelmAim::Ray(view.front,up,cursor,size,fov);
    Check(glm::distance(target,aim)<1.e-5f,"Cursor missed its projected target after free-look");
    for(auto style:{Style::Man,Style::Woman,Style::Girl}){
        auto pose=SuitPhysics::EvaPose();
        const auto roll=glm::rotate(glm::mat4(1),1.3f,vec3(0,0,1));
        for(auto& joint:pose)joint=roll*joint;
        SuitPhysics::SizePose(pose,style,{0,-.91f,0});
        const glm::vec4 center(0,1.755f,0,1);
        const auto pivot=pose[Body]*center;
        const auto hand=pose[ForearmX];
        const auto axes=glm::mat3(roll);
        if(Scale(style)==1.f){
            SuitPhysics::TrackHead(pose,axes*aim,false);
            Check(glm::distance(vec3(pose[Head][2]),axes*aim)<1.e-5f,"Bare head missed cursor");
            SuitPhysics::TrackHead(pose,axes*up,false);
            Check(glm::dot(vec3(pose[Head][2]),axes*up)>.7f,"Helmet stop affected uncovered head");
        }
        const auto track=[&](vec3 gaze){
            SuitPhysics::TrackHead(pose,axes*gaze,true);
            Check(glm::distance(pivot,pose[Head]*center)<1.e-5f && pose[ForearmX]==hand,
                  "Helmet tracking disturbed a hand or moved the shell off the collar");
            Check(std::abs(glm::dot(axes*up,vec3(pose[Head][0])))<1.e-5f,"Helmet rolled inside collar");
            Check(std::abs(glm::length(vec3(pose[Head][2]))-Scale(style))<1.e-5f,"Helmet size changed");
            return glm::transpose(axes)*glm::normalize(vec3(pose[Head][2]));
        };
        const auto level=glm::normalize(vec3(aim.x,0,aim.z));
        Check(glm::distance(track(level),level)<1.e-5f,"Helmet missed horizontal cursor on a tilted deck");
        const float limit=std::sin(glm::radians(4.f));
        Check(track({1,0,0}).z>.15f && std::abs(track(up).y-limit)<1.e-5f &&
              std::abs(track(-up).y+limit)<1.e-5f,"Helmet pitch stops failed");
        const auto left=track({-.001f,0,-1});
        Check(glm::distance(left,track({.001f,0,-1}))<.01f,"Helmet flipped behind the shoulders");
    }
    std::cout<<"Helm free-look, cursor rays, grip isolation and helmet tracking passed\n";
}

void FirstPerson(int hz){
    using namespace AstronautMesh;
    SuitPhysics suit;
    suit.Advance(0,{},forward,false,9.81f,0,Flat);
    bool stepped=false;
    auto look=[&](float degrees,float elevation,float seconds,bool first=true){
        const float yaw=glm::radians(degrees);
        const vec2 gaze(std::sin(yaw),std::cos(yaw));
        const vec3 aim(gaze.x*std::cos(elevation),std::sin(elevation),gaze.y*std::cos(elevation));
        SuitPhysics::Pose pose;
        for(int i=0;i<int(seconds*hz);++i){
            const auto prior=suit.Boot(0);
            const auto travel=suit.Advance(1.f/hz,{},gaze,false,9.81f,0,Flat,first,elevation);
            Check(glm::length(travel)<1e-6f,"Looking moved the player");
            if(prior.planted && suit.Boot(0).planted)
                Check(prior.offset==suit.Boot(0).offset,"Pivot slid the planted boot");
            stepped|=!suit.Boot(0).planted || !suit.Boot(1).planted;
            pose=suit.Bones(0,0,0,0);
            if(first){
                glm::vec4 neck(0,1.59f,0,1);
                const auto pivot=pose[Head]*neck;
                SuitPhysics::AimHead(pose,aim);
                Check(glm::distance(pivot,pose[Head]*neck)<1.e-5f,"Head detached from neck");
                Check(glm::dot(aim,vec3(pose[Head][2]))>.99999f,"Intermediate gaze missed aim");
                SuitPhysics::SeatHelmet(pose);
                Check(std::abs(glm::dot(vec3(pose[Body][1]),vec3(pose[Head][2])))<.070f,
                      "Helmet pierced collar during first-person movement");
            }
        }
        return vec3(pose[Body][2]);
    };
    Check(std::abs(look(10,0,.5f).x)<.01f,"Small glance turned torso");
    auto shoulder=look(40,-.9f,.5f);
    Check(shoulder.x>.15f && shoulder.x<.4f && shoulder.y<-.09f && !stepped,"Shoulders failed to follow look");
    const auto facing=look(110,0,2);
    Check(stepped && facing.x>.9f && facing.z<0 && suit.Boot(0).planted && suit.Boot(1).planted,
          "Large yaw did not finish the pivot");
    const auto chase=look(-80,0,1,false);
    Check(glm::dot(chase,facing)>.99f,"Chase orbit turned the suit");
    look(179,0,1);
    Check(look(-179,0,1).z<-.95f,"Turn crossed the yaw seam the long way");
    for(vec2 input:{vec2(1,0),vec2(-1,0),-forward}){
        SuitPhysics walker;
        vec2 travel{};
        int plants=0;
        for(int i=0;i<2*hz;++i){
            travel+=walker.Advance(1.f/hz,input,forward,false,9.81f,0,Flat,true);
            if(walker.Footfall()>=0)++plants;
            Check(walker.Bones(0,0,1,0)[Body][2].z>.95f,"Strafing turned the astronaut away from the camera");
        }
        Check(glm::dot(travel,vec2(-input.x,input.y))>2.f,"First-person strafe or backpedal stalled");
        Check(plants>=4 && plants<=9,"Steady lateral or reverse walk used rapid pivot steps");
    }
}

void CornerSupport(){
    SuitPhysics suit;
    auto rock=[](vec2 p){return p.x>.22f && p.y>.18f?.075f:0.f;};
    suit.Advance(0,{},forward,false,9.81f,0,rock);
    const auto& foot=suit.Boot(0);
    const vec3 corner(.09f,0,.21f);
    Check(foot.height-glm::dot(foot.normal,corner)/foot.normal.y>=.0749f,
          "Outer toe sank through a raised corner");
    Check(suit.Boot(1).height==0,"Corner displaced the opposite boot");
}

void Transitions(){
    SuitPhysics suit;
    constexpr float dt=1.f/60;
    vec2 pos(0);
    auto ledge=[&](vec2 p){return (p+pos).y>=1.f?-.7f:0.f;};
    bool fell=false;
    for(int i=0;i<170;++i){
        pos+=suit.Advance(dt,forward,forward,false,9.81f,0,ledge);
        fell|=suit.Airborne();
    }
    Check(fell && !suit.Airborne() && suit.Height()<.25f,"Failed to fall from a ledge and land");
    for(int i=0;i<180;++i)pos+=suit.Advance(dt,-forward,forward,false,9.81f,0,ledge);
    Check(pos.y>1.f,"Walked straight through a high ledge");
    for(int i=0;i<60;++i)suit.Advance(dt,forward,forward,true,9.81f,1,Flat);
    suit.Jump();
    suit.Advance(dt,{},forward,false,9.81f,1,Flat);
    Check(!suit.Airborne() && !suit.Boot(0).planted && !suit.Boot(1).planted,"Unexpected underwater stance");
    for(int i=0;i<180;++i)suit.Advance(dt,{},forward,false,9.81f,0,Flat);
    Check(suit.Boot(0).planted && suit.Boot(1).planted && std::abs(suit.Height()-.89f)<.01f,
          "Failed to regain footing after swimming");

    // One boot lands on the rock first. The upper leg must compress so
    // the lower boot can settle, without bouncing repeatedly into flight.
    auto rock=[](vec2 p){return p.x>0?.26f:0.f;};
    SuitPhysics uneven;
    uneven.Advance(0,{},forward,false,3.71f,0,rock);
    uneven.Jump();
    for(int i=0;i<240;++i){
        uneven.Advance(dt,{},forward,false,3.71f,0,rock);
        if(i>90)Check(!uneven.Airborne(),"Lost support after landing on a rock");
    }
    Check(uneven.Boot(0).planted && uneven.Boot(1).planted,"Did not settle on uneven ground");
}

void Jump(float g){
    SuitPhysics suit;
    constexpr float dt=1.f/120;
    for(int i=0;i<120;++i)suit.Advance(dt,{},forward,false,g,0,Flat);
    float start=suit.Height(),peak=start;
    suit.Jump();
    int frames=0;
    do {
        suit.Advance(dt,{},forward,false,g,0,Flat);
        if(++frames==4)suit.Jump();
        peak=std::max(peak,suit.Height());
        if(suit.Airborne())Check(!suit.Boot(0).planted && !suit.Boot(1).planted,"Boot pinned in flight");
    }while(suit.Airborne() && frames<600);
    std::cout<<"g="<<g<<" airtime="<<frames*dt<<" height="<<peak-start<<"\n";
    Check(std::abs(peak-start-2.15f*2.15f/(2*g))<.004f,"Wrong ballistic peak");
    Check(std::abs(frames*dt-4.3f/g)<.025f,"Wrong time of flight");
    float compression=0;
    for(int i=0;i<240;++i){
        suit.Advance(dt,{},forward,false,g,0,Flat);
        compression=std::max(compression,start-suit.Height());
    }
    Check(compression>.04f && std::abs(start-suit.Height())<.005f,"Landing did not absorb and recover");
}
}

void CheckSuitPhysics(){
    MovementProfiles();
    AdultCadence();
    FacingAndTravel();
    TrouserKnees();
    GroundTransitions();
    RunwayWalk();
    for(bool run:{false,true})LimbClearance(9.81f,run,true,true);
    CivilianWrists();
    StanceChanges();
    HelmGaze();
    Check(!SuitImpact::Hard(19.99/3.6) && SuitImpact::Hard(20./3.6),"Impact threshold is not inclusive");
    Check(!SuitImpact::Hard(SuitImpact::NormalSpeed({900,0,-2},{0,0,1})) &&
          !SuitImpact::Hard(SuitImpact::NormalSpeed({0,0,10},{0,0,1})) &&
          SuitImpact::Hard(SuitImpact::NormalSpeed({0,0,-6},{0,0,1})),
          "Glancing, separating or direct contact misclassified");
    for(float speed:{4.f,7.f}){
        SuitPhysics suit;
        suit.Advance(0,{},forward,false,9.81f,0,Flat);
        suit.SetAirborneMotion(.92f,{0,-speed,0});
        suit.Advance(.05f,{},forward,false,9.81f,0,Flat);
        Check(suit.Impact().Hard()==(speed>6) && suit.Impact().velocity.y<=-speed,
              "Lost the incoming velocity when the boots touched down");
        suit.Advance(.05f,{},forward,false,9.81f,0,Flat);
        Check(!suit.Impact().Hard(),"Contact leaked into the next step");
    }
    for(int hz:{30,60,120})for(bool run:{false,true})Contacts(hz,run);
    for(bool run:{false,true})Stride(run);
    for(float g:{1.62f,3.71f,9.81f,19.6f})Jump(g);
    Transitions();
    CornerSupport();
    for(int hz:{30,60,120})FirstPerson(hz);
    for(float g:{9.81f,3.71f,1.62f})for(bool run:{false,true}){
        LimbClearance(g,run);
        LimbClearance(g,run,true);
    }
}

#ifdef SUIT_CHECK_MAIN
int main(){
    try{CheckSuitPhysics();}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
#endif
