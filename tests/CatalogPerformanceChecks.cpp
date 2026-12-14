// Compile with UniverseCatalog.cpp and MilkyWayModel.cpp using the Release flags.
// Compare the optional trace file byte-for-byte between builds, separately from timings.
#include "UniverseCatalog.h"
#include "Astronomy.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string_view>

int main(int argc,char** argv){
    using namespace Universe;
    using Clock=std::chrono::steady_clock;
    std::ofstream trace;
    if(argc==2){trace.open(argv[1]);if(!trace)return 2;}
    Catalog catalog;
    catalog.Generate();
    const auto record=[&](int id,bool changed){
        if(!trace.is_open())return;
        trace<<id<<' '<<changed<<' '<<catalog.StreamRevision()<<' '<<catalog.ResidentCells()<<' '<<catalog.StreamStars().size();
        if(changed){
            std::uint64_t digest=0;
            for(const auto& star:catalog.StreamStars())digest=(digest^star.index)*1099511628211ull;
            trace<<' '<<digest;
        }
        trace<<'\n';
    };
    const auto run=[&](std::string_view name,const glm::dvec3& centre,const Galaxy& galaxy,bool jumps){
        catalog.UpdateStream(centre,13);
        const size_t count=jumps?512:4096;
        std::vector<glm::dvec3> path;
        for(size_t i=0;i<count;++i){
            const double t=i*.021;
            // One AU per frame in normal flight, then multi-light-year steps
            // through the same resident catalogue to exercise cache misses.
            const auto offset=jumps?glm::dvec3(350*std::cos(t),70*std::sin(t*1.2),450*std::sin(t))*Astronomy::auPerLightYear
                                   :glm::dvec3(double(i),4*std::sin(t),3*std::cos(t));
            path.push_back(centre+galaxy.rotation*offset);
        }
        std::vector<int> reference(count),actual(count);
        for(size_t i=0;i<count;++i){
            const bool changed=!jumps && catalog.UpdateStream(path[i],13);
            reference[i]=catalog.Nearest(path[i]);
            record(reference[i],changed);
        }
        std::array<double,7> timings{};
        for(auto& elapsed:timings){
            const auto start=Clock::now();
            for(size_t i=0;i<count;++i){
                if(!jumps)catalog.UpdateStream(path[i],13);
                actual[i]=catalog.Nearest(path[i]);
            }
            elapsed=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/count;
            if(actual!=reference)return false;
        }
        std::sort(timings.begin(),timings.end());
        std::cout<<name<<(jumps?" jump-nearest":" moving-stream+nearest")<<" ns/query="<<timings[3]<<std::endl;
        return true;
    };
    for(bool jumps:{false,true}){
        if(!run("Solar",glm::dvec3(0),GalaxyAt(0),jumps))return 1;
        for(int i:{0,4,22}){
            const auto galaxy=GalaxyAt(i);
            if(!run(i==0?"MilkyWayCore":i==4?"Andromeda":"Field",galaxy.centerAu,galaxy,jumps))return 1;
        }
        if(!run("Empty",{8e13,-2e13,3e13},GalaxyAt(0),jumps))return 1;
    }
    // Cross galaxy and grid boundaries from either side, including small
    // movements that must not accumulate past the original anchor.
    const auto galaxy=GalaxyAt(22);
    const auto half=StreamHalfSize(22),width=half*(2./CellGrid(22));
    for(float magnitude:{-2.f,7.f,13.f}){
        const double radius=std::min(12000*Astronomy::auPerLightYear*std::pow(10.,.08*(magnitude-13)),
                                     3*std::max({width.x,width.y,width.z}));
        for(double edge:{half.x+radius,radius,radius+.15*glm::length(width)}){
            for(double delta:{-1000.,-10.,-.01,0.,.01,10.,1000.,-.01}){
                const auto p=galaxy.centerAu+galaxy.rotation*glm::dvec3(edge+delta,0.,0.);
                const bool changed=catalog.UpdateStream(p,magnitude);
                record(catalog.Nearest(p),changed);
            }
        }
    }
    return 0;
}
