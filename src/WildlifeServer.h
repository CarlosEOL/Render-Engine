#pragma once
#include "Wildlife.h"

namespace Wildlife {
// One page fits alongside the session header in a single datagram.
struct Interests {
    unsigned count=0;
    std::array<Site,8> sites{};
};
inline bool Valid(const Site& s){
    if(s.key.body<0 || s.key.body>=128 || s.key.type>Goose || s.tropical>1)return false;
    if(s.key.type==Ocean)return s.depth>=1.4f && s.depth<=150.f &&
        s.bottom>=s.depth+.9f && s.bottom<1.e7f;
    if(!(glm::length(s.wind)<=3.01f))return false;
    for(float floor:s.floor)if(!(std::abs(floor)<50000.f))return false;
    return true;
}

template<unsigned Players>
class World {
    struct Cell {
        Site site;
        Group group;
        std::array<double,Players> until{};
        double touched=0,remainder=0;
        unsigned surveyor=0;
    };
    std::vector<Cell> cells;
    double previous=0;
    bool started=false;
public:
    void Forget(unsigned slot){
        for(auto& c:cells)c.until[slot]=0;
    }
    void Subscribe(unsigned slot,const Site& site,double now){
        if(!Valid(site))return;
        const auto found=std::find_if(cells.begin(),cells.end(),[&](const Cell& c){return c.site.key==site.key;});
        Cell* cell=found==cells.end()?nullptr:&*found;
        // A host refreshes its nearby cells every frame. Only a new subscription can exceed the cap.
        if((!cell || cell->until[slot]<=now) && cells.size()>=MaxSites*2){
            unsigned active=0;
            for(const auto& c:cells)if(c.until[slot]>now && ++active>=MaxSites*2)return;
        }
        if(!cell){
            // Retain empty schools and recent deaths across short trips out of range.
            if(cells.size()>=Players*MaxSites*3){
                auto oldest=std::min_element(cells.begin(),cells.end(),[](const Cell& a,const Cell& b){return a.touched<b.touched;});
                if(now-oldest->touched<1.)return;
                *oldest=Cell{site,Spawn(site)};
                cell=&*oldest;
            }else cell=&cells.emplace_back(Cell{site,Spawn(site)});
            cell->surveyor=slot;
        }
        // Only one observer supplies terrain samples. Prefer a local host.
        if(!slot || cell->until[cell->surveyor]<=now)cell->surveyor=slot;
        if(slot==cell->surveyor && site.key.type!=Ocean)cell->site=site;
        cell->touched=now;
        cell->until[slot]=now+1.;
    }
    void Advance(double seconds,double now){
        const double elapsed=started?seconds-previous:0.;
        started=true;previous=seconds;
        const double delta=std::clamp(elapsed,0.,.25);
        bool expired=false;
        for(auto& c:cells){
            const double idle=now-c.touched;
            if(idle>30.){expired=true;continue;}
            if(elapsed<0){
                c.group=Spawn(c.site);c.remainder=0;
            }
            if(idle>1. || delta==0.)continue;
            const double step=Step(c.site.key);
            c.remainder+=delta;
            while(c.remainder>=step){
                if(c.site.key.type==Ocean)Swim(c.group,float(step));
                else Fly(c.group,c.site,float(step));
                c.remainder-=step;
            }
        }
        if(expired)std::erase_if(cells,[&](const auto& c){return now-c.touched>30.;});
    }
    template<class Emit>
    void Publish(unsigned slot,double now,Emit emit)const{
        for(const auto& c:cells)if(c.until[slot]>now)emit(Snapshot{c.site.key,c.group},previous-c.remainder);
    }
};
}
