#include "SuitPhysics.h"
#include "HelmAim.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using glm::vec2;
using glm::vec3;
constexpr vec2 forward(0,1);
float Flat(vec2){return 0;}
void Check(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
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
            auto& boot=pose[AstronautMesh::BootX+i];
            auto actual=vec3(boot*glm::vec4(i?-.145f:.145f,0,0,1));
            auto wanted=vec3(foot.offset.x,foot.height-suit.Height(),foot.offset.y);
            worst=std::max(worst,glm::length(actual-wanted));
            Check(glm::length(vec3(boot[1])-foot.normal)<.001f,"Sole did not align to terrain");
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

void LimbClearance(float gravity,bool run,bool rapid=false){
    using namespace AstronautMesh;
    SuitPhysics suit;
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
            hip[i]=point(Body,.145f,.91f);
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
            if(foot.planted){
                vec3 target(foot.offset.x,foot.height-suit.Height(),foot.offset.y);
                contact=std::max(contact,glm::distance(target,point(BootX+i,.145f,0)));
            }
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
    for(auto style:{Style::Man,Style::Girl}){
        auto pose=SuitPhysics::EvaPose();
        const auto roll=glm::rotate(glm::mat4(1),1.3f,vec3(0,0,1));
        for(auto& joint:pose)joint=roll*joint;
        SuitPhysics::SizePose(pose,style,{0,-.91f,0});
        const glm::vec4 neck(0,1.59f,0,1);
        const auto pivot=pose[Head]*neck;
        const auto hand=pose[ForearmX];
        const auto axes=glm::mat3(roll);
        const auto track=[&](vec3 gaze){
            SuitPhysics::TrackHead(pose,axes*gaze);
            Check(glm::distance(pivot,pose[Head]*neck)<1.e-5f && pose[ForearmX]==hand,
                  "Helmet tracking disturbed a hand or moved the neck");
            Check(std::abs(glm::length(vec3(pose[Head][2]))-Scale(style))<1.e-5f,"Helmet size changed");
            return glm::transpose(axes)*glm::normalize(vec3(pose[Head][2]));
        };
        Check(glm::distance(track(aim),aim)<1.e-5f,"Reachable cursor missed on a tilted deck");
        Check(track({1,0,0}).z>.15f && track(up).y<.8f && track(-up).y>-.85f,"Neck limits exceeded");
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
                Check(glm::dot(aim,vec3(pose[Head][2]))>.99999f,"Helmet missed aim");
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
        for(int i=0;i<2*hz;++i){
            travel+=walker.Advance(1.f/hz,input,forward,false,9.81f,0,Flat,true);
            Check(walker.Bones(0,0,1,0)[Body][2].z>.95f,"Strafing turned the astronaut away from the camera");
        }
        Check(glm::dot(travel,vec2(-input.x,input.y))>2.f,"First-person strafe or backpedal stalled");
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
