#pragma once
#include "CrewHealth.h"
#include <limits>

inline int CrewHealthChecks(){
    using namespace CrewHealth;
    State state;
    const auto fresh=state.Encode();
    const auto invalid=std::numeric_limits<double>::quiet_NaN();
    if(state.Health()!=1 || state.Blood()!=1 || state.SpeedScale()!=1 ||
       std::string_view(state.Warning())!="Stable")return 1;
    state.Advance(invalid,false,true);
    if(state.Hit(Count,Injury::Puncture) || state.Hit(Chest,Injury::Missing) ||
       state.Hit(Head,Injury::Blunt,invalid) || state.Drink(-1) || state.Encode()!=fresh)return 2;
    if(!state.Hit(LeftArm,Injury::Missing) || !state[LeftForearm].missing ||
       !state[LeftHand].missing || state[RightHand].missing || state.MissingCount()!=3 ||
       state.Hit(LeftHand,Injury::Puncture))return 3;
    if(!state.Hit(RightFoot,Injury::Missing) || state[RightLeg].missing ||
       state.MissingCount()!=4 || state.SpeedScale()>=1)return 4;
    state.Hit(LeftThigh,Injury::Fracture,.2);
    state.Hit(Abdomen,Injury::Puncture,.7);
    state.Hit(Chest,Injury::Blunt,.5);
    if(state.FractureCount()!=1 || state[Abdomen].puncture!=.7 || state[Chest].trauma!=.5 ||
       state.InternalBleeding()<=0 || state.BloodLoss()!=0)return 5;
    state.Drink(4);
    const auto incident=state;
    state.Advance(60,false,false,.6,.5);
    if(state.Alcohol()<=0 || state.Alcohol()>=incident.Alcohol() ||
       state.Fatigue()<=0 || state.BloodLoss()<=0 || state.Health()>=incident.Health())return 6;
    state.Advance(15,false,true);
    if(state.FractureCount() || !state.MissingCount() || state.InternalBleeding()>0)return 7;
    state.Advance(15,false,true);
    if(state.MissingCount() || state.Health()<.999 || state.Alcohol()!=0)return 8;
    // Include intervals long enough to see a wound stop bleeding and injuries
    // fade on their independent schedules, with and without station care.
    for(bool treatment:{false,true}){
        auto step=incident,batch=incident;
        const double duration=treatment?30.:480.;
        batch.Advance(duration,true,treatment,.6,.2);
        for(int i=0;i<1800;++i)step.Advance(duration/1800.,true,treatment,.6,.2);
        if(step.Encode()!=batch.Encode())return 9;
    }
    State free,exercise;
    free.Advance(3600,true,false);
    exercise.Advance(3600,true,false,1.);
    if(!(free.BoneDensity()<exercise.BoneDensity() && exercise.BoneDensity()<1))return 10;
    free.Advance(86400,true,false);
    State normal;
    normal.Hit(RightArm,Injury::Blunt,.70);
    free.Hit(RightArm,Injury::Blunt,.70);
    if(!free[RightArm].fractured || normal[RightArm].fractured)return 11;
    State decoded;
    for(auto sample:{incident,free,state}){
        if(!decoded.Decode(sample.Encode()) || sample.Encode()!=decoded.Encode())return 12;
    }
    auto broken=incident.Encode();
    broken[21+13*LeftHand+12]='0'; // a hand cannot be intact without its forearm
    const auto safe=decoded.Encode();
    if(decoded.Decode(broken) || decoded.Decode(fresh.substr(1)) ||
       decoded.Decode(std::string(fresh.size(),'x')) || decoded.Encode()!=safe)return 13;
    State stationary,front,light,left,right,down,up;
    stationary.HullLoss(invalid,0,0);
    if(stationary.Encode()!=fresh)return 14;
    stationary.HullLoss(0,0,0);
    light.HullLoss(0,0,8);
    front.HullLoss(0,0,40);
    if(stationary[Chest].trauma<=0 || stationary[Abdomen].trauma<=0 ||
       !(front.Health()<light.Health() && light.Health()<stationary.Health()) ||
       !front[Chest].fractured || front[Head].trauma<=0 || front[LeftForearm].trauma<=0 ||
       front.InternalBleeding()<=0 || !decoded.Decode(front.Encode()) || decoded.Encode()!=front.Encode())return 15;
    left.HullLoss(32,0,0);right.HullLoss(-32,0,0);
    if(!left[LeftArm].trauma || !left[LeftThigh].trauma || left[RightArm].trauma ||
       right[LeftArm].trauma || left[LeftArm].trauma!=right[RightArm].trauma)return 16;
    down.HullLoss(0,-35,0);up.HullLoss(0,35,0);
    if(!down[LeftLeg].fractured || !down[RightFoot].trauma || !up[Head].fractured ||
       up[RightLeg].trauma || up[Head].trauma<=down[Head].trauma)return 17;
    return 0;
}
