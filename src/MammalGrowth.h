#pragma once
#include "MammalRig.h"

namespace Mammal {
// Approximate visible growth after young animals start accompanying adults.
// Simulation days drive growth independently of the fixed physics timestep.
inline constexpr float GrowDays(Species s){
    constexpr float days[]={540,730,1825,300,165,1095,1095,1460,600,1460,915,365,540,1825,185,365,400,550,1095,730};
    return days[s];
}
struct Growth {
    float body=1,head=1,legs=1,tail=1,horns=1;
    Growth()=default;
    Growth(Species s,float maturity){
        const float u=glm::clamp(maturity,0.f,1.f);
        const bool bear=s==BlackBear || s==BrownBear;
        const bool ungulate=s==Horse || s==Deer || s==Moose || s==Elk || s==Bison || s==Ibex || s==MountainGoat || s==Sheep;
        const float f=1.f-std::pow(1.f-u,s==Horse?2.9f:bear?1.8f:2.2f);
        body=glm::mix(bear?.30f:ungulate?.46f:.40f,1.f,f);
        head=glm::mix(ungulate?.64f:.53f,1.f,f);
        legs=glm::mix(ungulate?.63f:bear?.29f:.355f,1.f,f);
        tail=glm::mix(s==Horse?.24f:body,1.f,s==Horse?glm::smoothstep(0.f,.87f,u):0.f);
        horns=glm::smoothstep(.29f,.96f,u);
    }
    float Scale(unsigned j)const{
        if(j==Nose)return head;
        if(j==Tip || j==Tail)return tail;
        if(j>=Leg0 && j<Withers && (j-Leg0)%4)return legs;
        return body;
    }
    void Apply(Pose& pose)const{
        if(body==1)return;
        const auto before=pose;
        pose[Hip]*=legs;
        // Scale the trunk about the midpoint, leaving feet on the ground.
        pose[Hip].x=before[Hip].x*body;
        for(unsigned j=1;j<JointCount;++j){
            auto a=Parent(j);
            pose[j]=pose[a]+(before[j]-before[a])*Scale(j);
        }
    }
};
}
