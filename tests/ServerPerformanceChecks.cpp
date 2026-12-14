#include "Multiplayer.h"
#include "WildlifeServer.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <iostream>
#include <thread>

using namespace Multiplayer;
using namespace std::chrono_literals;
namespace {
using Clock=std::chrono::steady_clock;
constexpr unsigned Clients=MaxPlayers-1;
Wildlife::Site Habitat(unsigned player,unsigned site){
    Wildlife::Site s{};
    s.key={-2,2,site,glm::ivec3(player,site,42),site%4};
    s.depth=4;s.bottom=8;s.tropical=1;
    return s;
}

// Compare the pairwise pass to independent directed sums, including mixed
// spacing, coincident agents, a point on the sight boundary and empty groups.
bool CheckSteering(){
    using namespace FlockSteering;
    auto group=Wildlife::School(17,4,8,true,false).members;
    group[0].kind=Wildlife::Fish;
    group[1].position=group[0].position;
    group[2].position=group[0].position+glm::vec3(1,0,0);
    group[3].position=group[0].position+glm::vec3(0,0,9);
    group[4].velocity={};
    const auto spacing=[](const Wildlife::Agent& a){return a.kind==Wildlife::Fish?1.45f:.63f;};
    for(std::size_t count=0;count<=group.size();++count){
        const auto directions=Headings(group,count);
        const auto sums=GatherNeighbors(group,directions,count,9.f,spacing);
        for(std::size_t i=0;i<count;++i){
            glm::vec3 separation(0),headings(0),offsets(0);
            float weight=0;
            for(std::size_t j=0;j<count;++j){
                const auto delta=group[j].position-group[i].position;
                const auto distance2=glm::dot(delta,delta);
                if(i==j || distance2>=81.f)continue;
                const float distance=std::sqrt(distance2),w=1-distance/9.f;
                if(distance<spacing(group[i]))
                    separation-=(delta/std::max(distance,.001f))*(1-distance/spacing(group[i]));
                headings+=directions[j]*w;
                offsets+=delta*w;
                weight+=w;
            }
            if(sums[i].separation!=separation || sums[i].headings!=headings ||
               sums[i].offsets!=offsets || sums[i].weight!=weight)return false;
        }
    }
    return true;
}

// Fixed input and timestep separate the simulation cost from scheduling
// and sockets. The digest is for comparing runs with the same x64 compiler.
bool CheckWildlife(){
    std::array<double,5> runs{};
    std::uint64_t expected=0;
    for(auto& elapsed:runs){
        Wildlife::World<MaxPlayers> world;
        std::uint64_t digest=0;
        unsigned count=0;
        for(int i=0;i<3000;++i){
            const double time=i*.005;
            if(i%50==0)
                for(unsigned slot=1;slot<=Clients;++slot)
                    for(unsigned j=0;j<Wildlife::MaxSites;++j)world.Subscribe(slot,Habitat(slot,j),time);
            auto start=Clock::now();
            world.Advance(time,time);
            elapsed+=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            if(i%20==0)
                for(unsigned slot=1;slot<=Clients;++slot)world.Publish(slot,time,[&](const auto& packet,double){
                    ++count;
                    for(auto byte:std::bit_cast<std::array<unsigned char,sizeof(packet)>>(packet))
                        digest=(digest^byte)*1099511628211ULL;
                });
        }
        if(count!=150*Clients*Wildlife::MaxSites || (expected && expected!=digest))return false;
        expected=digest;
    }
    std::sort(runs.begin(),runs.end());
    std::cout<<"Wildlife 3000 ticks, median of five "<<runs[2]<<" ms. Snapshot digest "<<expected<<'\n';
    return true;
}

bool CheckHost(){
    Session host;
    if(!host.Host(0,true,true))return false;
    const auto port=host.BoundPort();
    std::atomic<unsigned> ticks=0;
    std::atomic<long long> workNs=0;
    std::jthread server([&](std::stop_token stop){
        const auto start=Clock::now();
        int rate=0;
        bool play=true;
        while(!stop.stop_requested()){
            auto before=Clock::now();
            double time=std::chrono::duration<double>(before-start).count();
            host.Tick({},time,rate,play);
            workNs+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-before).count();
            ++ticks;
            host.WaitForActivity();
        }
    });
    std::this_thread::sleep_for(4s);
    std::cout<<"Idle ticks in 4 s "<<ticks.load()<<'\n';
    std::array<Session,Clients> players;
    Pose pose;
    pose.mode=Pose::Camera;pose.system=-2;pose.body=2;
    for(unsigned j=0;j<Clients;++j){
        if(!players[j].Join("127.0.0.1",port))return false;
        for(unsigned k=0;k<Wildlife::MaxSites;++k){
            Wildlife::Group group;
            float residual;
            players[j].Animals()->Observe(Habitat(j+1,k),0,group,residual);
        }
    }
    auto pump=[&](){
        double time=0;int rate=0;bool play=true;
        for(auto& p:players)p.Tick(pose,time,rate,play);
    };
    auto ready=[&](){
        for(auto& p:players){
            if(!p.ChatReady() || p.Visitors().size()!=Clients-1)return false;
            for(const auto& sample:p.Animals()->samples)if(!sample.sequence)return false;
        }
        return true;
    };
    const auto warmup=Clock::now();
    do{
        pump();
        std::this_thread::sleep_for(1ms);
        if(Clock::now()-warmup>6s)return false;
    }while(Clock::now()-warmup<1200ms || !ready());

    std::array<double,35> latency{};
    const auto start=Clock::now();
    auto activeWork=workNs.load();
    for(unsigned i=0;i<latency.size();++i){
        auto& p=players[i%Clients];
        auto before=Clock::now();
        unsigned rev=p.ChatRevision();
        if(!p.SendChat("hello"))return false;
        while(p.ChatRevision()==rev){
            pump();
            if(Clock::now()-before>1s)return false;
            std::this_thread::yield();
        }
        latency[i]=std::chrono::duration<double,std::milli>(Clock::now()-before).count();
        while(Clock::now()-before<93ms){pump();std::this_thread::sleep_for(1ms);}
    }
    double duration=std::chrono::duration<double>(Clock::now()-start).count();
    std::sort(latency.begin(),latency.end());
    std::cout<<Clients<<" loopback clients, "<<Clients*Wildlife::MaxSites<<" sites. Host tick work "
             <<(workNs.load()-activeWork)/1e6/duration<<" ms/s. Chat RTT median "
             <<latency[latency.size()/2]<<" ms, p95 "<<latency[latency.size()*95/100]<<" ms\n";
    return ready();
}
}

int main(){
    if(CheckSteering() && CheckWildlife() && CheckHost())return 0;
    std::cerr<<"Server performance checks failed\n";
    return 1;
}
