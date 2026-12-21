#pragma once
#include <glm/glm.hpp>
#include <cmath>
#include <type_traits>

namespace Disco {
inline constexpr const char* names[]={"Silent","Solar Tide","Red Shift","Night Ferry","Blue Orbit"};
inline constexpr float Bpm(int id){return id==1?120.f:id==2?132.f:id==3?108.f:126.f;}
inline constexpr float Duration(int id){return 64.f*60.f/Bpm(id);}
inline bool AtBooth(glm::vec3 p){
    return p.x>4.87f && p.x<6.04f && p.y>=8.20f && p.y<10.28f && std::abs(p.z-100.30f)<1.49f;
}
// Store eight selections in play order, including the current track.
// Each hull owns a queue. A silent room stays silent until someone plays.
struct Mix {
    unsigned queue=0;
    float elapsed=0;
    int Track()const{return int(queue&15u);}
    int Count()const{
        int n=0;
        for(unsigned rest=queue;rest;rest>>=4)++n;
        return n;
    }
    bool Valid()const{
        for(unsigned q=queue;q;q>>=4)if(!(q&15u) || (q&15u)>4)return false;
        return elapsed>=0 && (queue?elapsed<Duration(Track()):elapsed==0);
    }
    bool Command(int cmd){
        if(cmd==5 || cmd==6){
            if(!queue)return false;
            queue=cmd==5?queue>>4:0;
            elapsed=0;
            return true;
        }
        const int n=Count();
        if(cmd<1 || cmd>4 || n>=8)return false;
        queue|=unsigned(cmd)<<(n*4);
        return true;
    }
    void Advance(float dt){
        if(!queue || !(dt>0))return;
        elapsed+=dt;
        while(queue && elapsed>=Duration(Track())){
            elapsed-=Duration(Track());
            queue>>=4;
        }
        if(!queue)elapsed=0;
    }
};
static_assert(std::is_trivially_copyable_v<Mix>);
}
