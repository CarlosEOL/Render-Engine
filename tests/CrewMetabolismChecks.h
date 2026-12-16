#pragma once
#include "CrewMetabolism.h"
#include <limits>

inline int CrewMetabolismChecks(){
    using CrewMetabolism::State;
    auto close=[](double a,double b){return std::abs(a-b)<1.e-7;};
    State idle;
    const auto initial=idle.Encode();
    const double invalid=std::numeric_limits<double>::quiet_NaN();
    if(idle.Feed(550,false) || idle.Feed(invalid) || idle.Feed(-1))return 1;
    idle.Advance(120,100,true,false,true,0,false);
    idle.Exposure(120,-40,18,true,false,false,.2,0,false);
    idle.Advance(0,100,true,false,true);
    idle.Advance(3,invalid,false,false,false);
    idle.Exposure(5,invalid,15,false,false,false,.2,0);
    if(idle.Encode()!=initial || idle.SpeedScale()!=1)return 2;

    // One normal serving has no appearance effect. Closely spaced servings
    // cause fullness immediately, while persistent changes require play time.
    if(!idle.Feed(550) || idle.Bloat()!=0 || idle.FatGain()!=0)return 3;
    idle.Feed(650);
    if(idle.Bloat()<=0 || idle.FatGain()!=0)return 4;
    auto trained=idle;
    idle.Advance(900,0,false,false,false);
    trained.Advance(900,0,false,false,true);
    if(idle.Bloat()!=0 || idle.FatGain()<=0 || trained.FatGain()>=idle.FatGain() ||
       trained.Energy()>=idle.Energy() || trained.Fitness()<=idle.Fitness())return 5;
    const auto tired=trained.Fatigue();
    trained.Advance(320,0,false,false,false);
    if(tired<=0 || trained.Fatigue()>.01 || trained.SpeedScale()<=idle.SpeedScale())return 6;

    State rest,walk,run,swim,loaded;
    rest.Advance(10,500,false,false,false); // coordinate jump
    walk.Advance(10,12,false,false,false);
    run.Advance(10,12,true,false,false);
    swim.Advance(10,12,false,true,false);
    loaded.Advance(10,12,false,false,false,1);
    if(!close(rest.Burned(),1.6) || !(walk.Burned()>rest.Burned() && run.Burned()>walk.Burned() &&
        swim.Burned()>run.Burned() && loaded.Burned()>walk.Burned() && loaded.SpeedScale(1)<walk.SpeedScale()))return 7;

    State low,high;
    low.Exposure(120,-40,18,true,false,false,0,0);
    high.Exposure(120,-40,18,true,false,false,1,0);
    if(!(low.Cold()>high.Cold() && high.Cold()>.35 && low.SpeedScale()<high.SpeedScale()))return 8;
    high.Exposure(900,-40,18,true,false,false,1,0);
    if(high.Cold()<.99)return 9;
    low.Exposure(240,-40,18,true,true,false,0,0);
    high.Exposure(240,-40,18,true,false,true,1,0);
    if(low.Cold()>.01 || high.Cold()>.01)return 10;
    State dry,wet,active;
    dry.Exposure(120,4,0,false,false,false,.2,0);
    wet.Exposure(120,4,15,true,false,false,.2,0);
    active.Exposure(120,4,0,false,false,false,.2,1);
    if(!(wet.Cold()>dry.Cold() && dry.Cold()>active.Cold()))return 11;

    // Same walk, then the same training session. Cross the reserve threshold
    // in a single large step and again in thousands of small ones.
    auto simulate=[](int count){
        State state;
        state.Feed(1000);
        for(int i=0;i<count;++i)state.Advance(90./count,135./count,false,false,false,.1);
        for(int i=0;i<count;++i){
            state.Advance(450./count,0,false,false,true,.25);
            state.Exposure(450./count,-5.,4.,true,false,false,.6,.8);
        }
        return state;
    };
    const auto a=simulate(1),b=simulate(54000);
    if(!close(a.FatGain(),b.FatGain()) || !close(a.Energy(),b.Energy()) ||
       !close(a.Burned(),b.Burned()) || !close(a.Fitness(),b.Fitness()) ||
       !close(a.Fatigue(),b.Fatigue()) || !close(a.Cold(),b.Cold()))return 12;
    auto original=b;
    for(int i=0;i<50;++i)original.Feed(1000);
    if(original.Bloat()!=1 || original.Energy()!=5200)return 13;
    State restored;
    if(!restored.Decode(original.Encode()) || restored.Encode()!=original.Encode())return 14;
    for(auto bad:{"","1,0","1,,,,,,,","2,1,1,1,1,1,1,1","1,0,0,0,0,0,0,0,1",
                  "1,1,1,1,1,nan,1,1","1,1,1,1,1,1,1,-1","1,0,0,0,0,0,0,9"})
        if(restored.Decode(bad) || restored.Encode()!=original.Encode())return 15;
    return 0;
}
