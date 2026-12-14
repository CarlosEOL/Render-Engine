#pragma once
#include "FlockSteering.h"
#include <glm/gtc/constants.hpp>
#include <array>
#include <cstdint>
#include <vector>

// CPU only. The same fixed-step simulation runs offline, on a player host
// and in a headless server. All positions here are cell-local metres.
namespace Wildlife {
enum Kind : unsigned { Fish, Shark, Dolphin, Turtle, BlueTang, Clownfish, Pennant, KindCount };
enum Habitat : unsigned { Ocean, Gull, Swallow, Goose };
struct Key {
    int system=0,body=0;
    unsigned seed=0;
    glm::ivec3 cell{};
    unsigned type=Ocean;
    bool operator==(const Key&)const=default;
};
struct Site {
    Key key{};
    float depth=0,bottom=0;
    unsigned tropical=0;
    glm::vec3 wind{};
    std::array<float,12> floor{};
};
struct Agent {
    glm::vec3 position{},velocity{};
    float phase=0,scale=1,tint=0;
    Kind kind=Fish;
    unsigned id=0;
    float bank=0;
};
struct Ragdoll {
    // Head, trunk and tail. One carcass per school, shorter than the bite cooldown.
    std::array<glm::vec3,3> joint{},velocity{};
    Agent prey{};
    float remaining=0,roll=0,spin=0;
};
struct Group {
    std::array<Agent,12> members{};
    Agent shark{};
    Ragdoll dead{};
    unsigned count=0,hasShark=0,caught=0;
    float depth=0,maxDepth=0,age=0,biteCooldown=0,course=0,flightHeight=0;
};
struct Snapshot {
    Key key{};
    Group group{};
};
inline float Unit(std::uint32_t value){
    value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;value^=value>>16;
    return static_cast<float>(value&0xffffffu)/16777216.f;
}
inline unsigned Hash(unsigned seed,const glm::ivec3& cell){
    return seed^static_cast<unsigned>(cell.x)*374761393u
        ^static_cast<unsigned>(cell.y)*668265263u^static_cast<unsigned>(cell.z)*2246822519u;
}
inline float StrokeRate(const Agent& animal){
    if(animal.kind==Shark)return 2.2f+.58f*glm::length(animal.velocity);
    const float cruise=animal.kind==Fish?6.f:11.f;
    return cruise*(.88f+.24f*animal.tint)+2.1f*glm::length(animal.velocity);
}
// Keep the existing clearance margins and damp only the inward normal speed.
inline void ConstrainHeight(Agent& animal,float low,float high){
    if(animal.position.y<low){
        animal.position.y=low;
        if(animal.velocity.y<0)animal.velocity.y*=-.12f;
    }else if(animal.position.y>high){
        animal.position.y=high;
        if(animal.velocity.y>0)animal.velocity.y*=-.12f;
    }
}
inline void Collapse(Group& group,const Agent& fish){
    auto& dead=group.dead;
    dead={};
    dead.prey=fish;
    dead.remaining=3.f;
    dead.spin=fish.tint>.5f?5.f:-5.f;
    const auto axis=FlockSteering::Direction(fish.velocity);
    for(int i=0;i<3;++i){
        dead.joint[i]=fish.position+axis*((1-i)*.34f*fish.scale);
        dead.velocity[i]=.46f*fish.velocity+(.15f+.14f*i)*group.shark.velocity;
    }
}
inline void Drift(Group& group,float dt){
    auto& dead=group.dead;
    if(dead.remaining<=0)return;
    dead.remaining=std::max(0.f,dead.remaining-dt);
    dead.spin+=dt*(3.5f*std::sin(dead.roll)-1.85f*dead.spin);
    dead.roll+=dead.spin*dt;
    const auto old=dead.joint;
    for(int i=0;i<3;++i){
        dead.velocity[i].y-=dt*(.86f-.21f*i);
        dead.joint[i]+=dead.velocity[i]*(dt/(1+dt*(1.25f+.48f*i)));
    }
    // Project segment lengths, then rebuild velocities from corrected positions.
    for(int pass=0;pass<5;++pass){
        for(int i=0;i<2;++i){
            const auto delta=dead.joint[i+1]-dead.joint[i];
            const auto correction=.5f*(delta-FlockSteering::Direction(delta)*(.34f*dead.prey.scale));
            dead.joint[i]+=correction;
            dead.joint[i+1]-=correction;
        }
        for(auto& p:dead.joint)p.y=glm::clamp(p.y,group.depth-group.maxDepth+.25f,group.depth-.18f);
    }
    for(int i=0;i<3;++i)dead.velocity[i]=(dead.joint[i]-old[i])/dt;
}
inline Group School(unsigned key,float depth,float bottom,bool tropical,bool predator){
    Group school{};
    school.depth=depth;school.maxDepth=bottom;school.count=10;school.hasShark=predator;
    const float direction=Unit(key+4)*glm::two_pi<float>();
    for(unsigned i=0;i<school.count;++i){
        const unsigned member=key+51*static_cast<unsigned>(i);
        school.members[i]={{(Unit(member+6)-.5f)*5.6f,(Unit(member+7)-.5f)*1.15f,(Unit(member+8)-.5f)*5.6f},
            {1.4f*std::cos(direction),0,1.4f*std::sin(direction)},Unit(member+12)*6,
            .48f+.50f*Unit(member+15),Unit(member+17)};
        school.members[i].id=static_cast<unsigned>(i);
        if(tropical){
            auto& fish=school.members[i];
            const float choice=Unit(member+26);
            fish.kind=choice<.38f?BlueTang:choice<.68f?Clownfish:Pennant;
            fish.scale=(fish.kind==Clownfish?.17f:.30f)*(.78f+.48f*Unit(member+15));
            fish.position*=.70f;
            fish.velocity*=.55f;
        }
    }
    school.shark={{std::sin(direction)*9.f,0,std::cos(direction)*9.f},
        {std::cos(direction),0,-std::sin(direction)},Unit(key+11)*6,2.7f+.65f*Unit(key+12),Unit(key+13),Shark};
    return school;
}
inline void Swim(Group& school,float step){
    using namespace FlockSteering;
    school.age+=step;
    Drift(school,step);
    const auto snapshot=school.members;
    const auto directions=Headings(snapshot,school.count);
    const auto neighbors=GatherNeighbors(snapshot,directions,school.count,9.f,
        [](const Agent& fish){return fish.kind==Fish?1.45f:.63f;});
    const float course=school.age*.53f+snapshot[0].tint*glm::two_pi<float>();
    const glm::vec3 heading(std::cos(course),0,std::sin(course));
    const float low=school.depth-school.maxDepth+.65f, high=school.depth-.85f;
    for(std::size_t i=0;i<school.count;++i){
        const auto& previous=snapshot[i];
        auto& fish=school.members[i];
        const glm::vec3 horizontal(previous.position.x,0,previous.position.z);
        const bool tropical=fish.kind!=Fish;
        glm::vec3 desired=heading*(tropical?.80f:1.65f)
            +neighbors[i].Steering(tropical?.86f:1.7f)-horizontal*.27f;
        desired.y+=glm::clamp(-previous.position.y*.75f,-1.f,1.f);
        if(school.hasShark){
            const auto away=previous.position-school.shark.position;
            desired+=Direction(away)*(5.1f*(1-glm::smoothstep(1.f,10.f,glm::length(away))));
        }
        fish.velocity=previous.velocity+Limit(desired-previous.velocity,6.4f)*step;
        fish.velocity=Direction(fish.velocity)*glm::clamp(glm::length(fish.velocity),tropical?.31f:.65f,3.65f);
        fish.position=previous.position+fish.velocity*step;
    }
    // The shark's mouth uses the capture test below, not a repulsive contact.
    ResolveContacts(school.members,snapshot,school.count,.21f);
    for(std::size_t i=0;i<school.count;++i){
        auto& fish=school.members[i];
        ConstrainHeight(fish,low,high);
        fish.phase=std::remainder(fish.phase+step*StrokeRate(fish),glm::two_pi<float>());
    }
    if(!school.hasShark)return;
    auto& shark=school.shark;
    const float angle=school.age*.28f;
    glm::vec3 target(std::cos(angle)*11.f,0,std::sin(angle)*11.f);
    std::size_t prey=school.count;
    float closest=19.f;
    school.biteCooldown=std::max(0.f,school.biteCooldown-step);
    if(school.biteCooldown<=0)for(std::size_t i=0;i<school.count;++i){
        const auto& fish=school.members[i];
        const float distance=glm::length(fish.position-shark.position);
        if(distance>=closest)continue;
        closest=distance;prey=i;target=fish.position+fish.velocity*.36f;
    }
    const float cruise=prey<school.count?4.9f:2.6f;
    shark.velocity+=Limit(Direction(target-shark.position)*cruise-shark.velocity,7.9f)*step;
    shark.position+=shark.velocity*step;
    ConstrainHeight(shark,low,std::max(low,school.depth-1.35f));
    shark.phase=std::remainder(shark.phase+step*StrokeRate(shark),glm::two_pi<float>());
    if(prey<school.count && glm::length(shark.position+Direction(shark.velocity)*1.05f-school.members[prey].position)<.80f){
        Collapse(school,school.members[prey]);
        school.members[prey]=school.members[--school.count];
        school.biteCooldown=3.4f;
        ++school.caught;
    }
}


inline constexpr std::array<float,3> speeds{13.f,11.f,17.f};
inline constexpr std::array<float,3> bodyRadii{.24f,.085f,.36f};
inline Group Flock(unsigned key,unsigned species){
    Group flock{};
    flock.count=species==Swallow?12:7;
    flock.course=glm::two_pi<float>()*Unit(key+2);
    flock.flightHeight=(species==Swallow?19.f:33.f)+18.f*Unit(key+3);
    const float speed=speeds[species-1];
    for(std::size_t i=0;i<flock.count;++i){
        const unsigned bird=key+59*static_cast<unsigned>(i);
        const auto heading=flock.course+.55f*(Unit(bird+4)-.5f);
        flock.members[i]={
            {(Unit(bird+5)-.5f)*26,flock.flightHeight+(Unit(bird+6)-.5f)*7,
                (Unit(bird+7)-.5f)*26},
            speed*glm::vec3(std::cos(heading),0,std::sin(heading)),
            glm::two_pi<float>()*Unit(bird+8),.88f+.24f*Unit(bird+9)};
        flock.members[i].id=static_cast<unsigned>(i);
    }
    return flock;
}
inline void Fly(Group& flock,const Site& site,float step){
    using namespace FlockSteering;
    const auto species=site.key.type-1;
    const float cruise=speeds[species], sight=site.key.type==Swallow?23.f:40.f;
    const float spacing=site.key.type==Swallow?2.3f:5.7f;
    const auto previous=flock.members;
    const auto directions=Headings(previous,flock.count);
    const auto neighbors=GatherNeighbors(previous,directions,flock.count,sight,
        [spacing](const Agent&){return spacing;});
    flock.age+=step;
    const float age=static_cast<float>(flock.age);
    const float course=flock.course+age*(site.key.type==Goose?.105f:.22f);
    const glm::vec3 heading(std::cos(course),0,std::sin(course));
    const auto wind=site.wind;
    for(std::size_t i=0;i<flock.count;++i){
        const auto& old=previous[i];
        auto& bird=flock.members[i];
        const glm::vec3 horizontal(old.position.x,0,old.position.z);
        const float ground=site.floor[i];
        const float tether=glm::smoothstep(36.f,120.f,glm::length(horizontal));
        const auto goal=Direction(heading*(1-tether)-Direction(horizontal)*tether);
        glm::vec3 desired=goal*cruise+neighbors[i].Steering(cruise)+wind;
        desired.y+=glm::clamp((ground+flock.flightHeight+2.2f*std::sin(age*.6f+bird.phase)-old.position.y)*.7f,-5.f,5.f);
        glm::vec3 velocity=old.velocity+Limit(desired-old.velocity,site.key.type==Goose?8.f:12.f)*step;
        velocity=Direction(velocity)*glm::clamp(glm::length(velocity),cruise*.55f,cruise*1.35f);
        bird.position=old.position+velocity*step;
        bird.velocity=velocity;
    }
    ResolveContacts(flock.members,previous,flock.count,bodyRadii[species]);
    for(std::size_t i=0;i<flock.count;++i){
        auto& bird=flock.members[i];
        ConstrainHeight(bird,site.floor[i]+8.f,INFINITY);
        const float turn=glm::cross(directions[i],Direction(bird.velocity)).y/step;
        bird.bank=glm::mix(bird.bank,glm::clamp(turn*.60f,-.65f,.65f),step*4.f);
    }
}
inline Group Spawn(const Site& site){
    const auto key=Hash(site.key.seed,site.key.cell);
    if(site.key.type!=Ocean)return Flock(key,site.key.type);
    // Use a stable predator test independent of which other cells a camera loaded.
    return School(key,site.depth,site.bottom,site.tropical!=0,site.depth>2.2f && site.bottom>7 && Unit(key+9)<.13f);
}
inline double Step(const Key& key){return key.type==Ocean?.025:1./60.;}

// Cameras report habitat and interest only. The host chooses the animals,
// advances their joints and sends complete, independently usable snapshots.
constexpr unsigned MaxSites=24;
struct View {
    struct Sample {
        Site site{};
        Group group{};
        unsigned sequence=0;
        double seconds=0;
        bool wanted=false;
    };
    std::vector<Sample> samples;
    bool changed=false;

    void BeginFrame(){
        std::erase_if(samples,[](const auto& s){return !s.wanted;});
        for(auto& s:samples)s.wanted=false;
        changed=false;
    }
    Sample* Find(const Key& key){
        for(auto& s:samples)if(s.site.key==key)return &s;
        return nullptr;
    }
    // Limit prediction to short packet gaps. Only the host resolves bites.
    bool Observe(const Site& site,double seconds,Group& group,float& residual){
        auto* s=Find(site.key);
        if(!s){
            if(samples.size()>=MaxSites*2)return false;
            s=&samples.emplace_back();
        }
        s->site=site;
        s->wanted=true;
        if(!s->sequence)return false;
        group=s->group;
        residual=float(std::clamp(seconds-s->seconds,0.,.15));
        return true;
    }
    void Receive(const Snapshot& snap,unsigned sequence,double time){
        auto* s=Find(snap.key);
        if(!s || sequence<=s->sequence || !std::isfinite(time))return;
        const auto& g=snap.group;
        if(g.count>g.members.size() || g.hasShark>1 || !(g.dead.remaining>=0 && g.dead.remaining<=3)
            || !std::isfinite(g.age+g.depth+g.maxDepth))return;
        const auto valid=[](const Agent& a){
            return a.kind<KindCount && a.id<12 && glm::length(a.position)<1e5f && glm::length(a.velocity)<1e3f
                && a.scale>0 && a.scale<=10 && std::isfinite(a.phase+a.tint+a.bank);
        };
        for(unsigned i=0;i<g.count;++i)if(!valid(g.members[i]))return;
        if(g.hasShark && !valid(g.shark))return;
        if(g.dead.remaining>0){
            if(!valid(g.dead.prey) || !std::isfinite(g.dead.roll))return;
            for(unsigned i=0;i<3;++i)if(!(glm::length(g.dead.joint[i])<1e5f &&
                glm::length(g.dead.velocity[i])<1e3f))return;
        }
        if(!s->sequence || s->seconds!=time)changed=true;
        s->sequence=sequence;s->seconds=time;s->group=g;
    }
};
struct Scope {
    View* view=nullptr;
    int system=0,body=0;
};
}
