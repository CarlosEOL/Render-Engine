#include "SuitPhysics.h"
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
    for(int hz:{30,60,120})for(bool run:{false,true})Contacts(hz,run);
    for(bool run:{false,true})Stride(run);
    for(float g:{1.62f,3.71f,9.81f,19.6f})Jump(g);
    Transitions();
}

#ifdef SUIT_CHECK_MAIN
int main(){
    try{CheckSuitPhysics();}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
#endif
