#include "CrewHair.h"
#include "CrewGroom.h"
#include "CrewStyles.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
using namespace CrewHair;

void Check(bool ok,const char* reason){
    if(!ok)throw std::runtime_error(reason);
}

const Result& Find(const std::vector<Result>& frame,unsigned id){
    auto it=std::find_if(frame.begin(),frame.end(),[id](const Result& strand){return strand.id==id;});
    Check(it!=frame.end(),"missing actor");
    return *it;
}

float Difference(const Result& a,const Result& b){
    Check(a.positions.size()==b.positions.size(),"mismatched guide counts");
    float peak=0;
    for(size_t i=0;i<a.positions.size();++i)
        peak=std::max(peak,glm::distance(a.positions[i],b.positions[i]));
    return peak;
}

const auto& Guides(const Input& actor){
    static std::array<std::vector<CrewGroom::Guide>,4*CrewStyles::Count> profiles;
    const auto cut=CrewStyles::Valid(actor.haircut);
    auto& guides=profiles[(2*actor.woman+actor.helmet)*CrewStyles::Count+cut];
    if(guides.empty())guides=CrewGroom::Build(actor.woman,actor.helmet,cut);
    return guides;
}

void Validate(const Result& result,const Input& actor){
    Check(result.woman==actor.woman && result.helmet==actor.helmet &&
          result.haircut==CrewStyles::Valid(actor.haircut),"wrong hairstyle after changing gear");
    const auto& guides=Guides(actor);
    Check(!guides.empty() && result.positions.size()==guides.size()*CrewGroom::Nodes,"wrong particle count");
    for(size_t i=0;i<result.positions.size();++i){
        const auto node=i%CrewGroom::Nodes;
        const auto rest=guides[i/CrewGroom::Nodes].rest[node];
        float distance=glm::distance(result.positions[i],rest);
        Check(std::isfinite(distance) && distance<(actor.helmet?.02f:.04f),"unstable guide");
        if(node==0)Check(distance<.00005f,"root slipped off the scalp");
    }
}

void CheckPreview(){
    // Wait for a real worker result on each cut, then switch while the
    // previous mesh is still visible. The new cut must appear immediately.
    Animator preview;
    Input actor{12,true,false};
    double time=0;
    for(unsigned cut=0;cut<CrewStyles::Count;++cut){
        actor.haircut=cut;
        const auto& guides=Guides(actor);
        std::vector<glm::vec3> points;
        for(const auto& g:guides)points.insert(points.end(),g.rest.begin(),g.rest.end());
        std::vector<AstronautMesh::Vertex> rest;
        CrewGroom::Tessellate(guides,points,rest);
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        bool first=true;
        for(;;){
            const auto mesh=preview.Strands(actor);
            Check(!mesh.empty() && mesh.size()==rest.size(),"worker returned a different haircut");
            float motion=0;
            for(size_t i=0;i<mesh.size();++i){
                const float gap=glm::distance(mesh[i].position,rest[i].position);
                Check(std::isfinite(gap),"invalid simulated hair vertex");
                motion=std::max(motion,gap);
            }
            if(first)Check(motion<1.e-6f,"stale preview after changing haircut");
            preview.Submit(time);
            time+=1./60.;
            if(motion>.0001f)break;
            first=false;
            Check(std::chrono::steady_clock::now()<deadline,"no simulated hair mesh in preview");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

void Run(bool hardware,bool requireGpu){
    Solver solver(hardware);
    double time=0;
    auto advance=[&](std::span<const Input> actors,double dt=1./60.){
        time+=dt;
        auto frame=solver.Step(actors,time);
        Check(frame.size()==actors.size(),"stale or missing actor");
        for(const auto& actor:actors)Validate(Find(frame,actor.id),actor);
        return frame;
    };
    // Two still actors with the same groom expose any transfer of inertia
    // from the turning head when the visible list changes order.
    std::array actors={Input{1,true,false},Input{2,true,false},Input{3,true,false}};
    advance(actors);
    Check(solver.Device()!=Backend::Static,"NvCloth not active");
    if(!hardware)Check(solver.Device()==Backend::CPU,"CPU solver requested but unavailable");
    if(hardware && requireGpu)Check(solver.Device()==Backend::GPU,"hardware solver required but unavailable");
    float excursion=0,leak=0,settled=0;
    for(int i=0;i<180;++i){
        const float turn=i>=30 && i<60?std::sin((i-30)*3.141593f/30.f):0.f;
        actors[0].axes=glm::mat3(glm::rotate(glm::mat4(1),turn*1.2f,glm::vec3(0,1,0)));
        actors[0].pivot={turn*.045f,0,0};
        auto input=actors;
        if(i%2)std::swap(input[0],input[1]);
        auto frame=advance(input);
        float gap=Difference(Find(frame,1),Find(frame,3));
        excursion=std::max(excursion,gap);
        leak=std::max(leak,Difference(Find(frame,2),Find(frame,3)));
        if(i>=170)settled=std::max(settled,gap);
    }
    // Change only the cut on a live actor, including two selections in one
    // physics tick. Newly fitted guides must start at the new rest shape.
    for(bool woman:{false,true})for(bool helmet:{false,true}){
        std::array browse={Input{7,woman,helmet}};
        for(unsigned cut:{0u,1u,2u,3u,1u,0xffu}){
            browse[0].haircut=cut;
            const auto frame=advance(browse,0);
            const auto& points=frame.front().positions;
            const auto& guides=Guides(browse[0]);
            for(size_t j=0;j<points.size();++j)
                Check(glm::distance(points[j],guides[j/CrewGroom::Nodes].rest[j%CrewGroom::Nodes])<1.e-6f,
                      "previous cut leaked into the preview");
        }
    }
    // Two copies of every groom with opposite projected gravity.
    float gravityResponse=0;
    for(unsigned cut=0;cut<CrewStyles::Count;++cut)for(bool woman:{false,true})for(bool helmet:{false,true}){
        std::array pair={Input{1,woman,helmet},Input{2,woman,helmet}};
        pair[0].haircut=pair[1].haircut=cut;
        pair[0].gravity={9.81f,0,0};
        pair[1].gravity={-9.81f,0,0};
        float response=0;
        for(int i=0;i<20;++i){
            const auto frame=advance(pair);
            response=std::max(response,Difference(Find(frame,1),Find(frame,2)));
        }
        Check(response>.0001f,"a hairstyle did not react to gravity");
        gravityResponse=std::max(gravityResponse,response);
    }
    // Only one pilot changes their haircut. Repacking different-sized
    // fabrics in the solver must preserve the motion of the other crew.
    std::array group={Input{8,true,false},Input{9,false,true},Input{10,true,false}};
    group[0].haircut=group[2].haircut=2;
    for(unsigned i=0;i<24;++i){
        group[1].haircut=i%CrewStyles::Count;
        const auto frame=advance(group);
        leak=std::max(leak,Difference(Find(frame,8),Find(frame,10)));
        std::swap(group[0],group[2]);
    }
    // A long visibility gap and an empty scene must each drop old inertia.
    // Keep the final profile so that a change of hairstyle cannot mask a missed reset.
    for(auto& actor:actors){
        actor.helmet=true;
        actor.haircut=CrewStyles::Count-1;
    }
    actors[0].gravity={9.81f,0,0};
    for(int i=0;i<15;++i)advance(actors);
    actors[0].gravity=actors[2].gravity;
    auto reset=advance(actors,.8);
    Check(Difference(Find(reset,1),Find(reset,3))<.0001f,"stale motion after a gap");
    actors[0].gravity={9.81f,0,0};
    for(int i=0;i<15;++i)advance(actors);
    advance({});
    actors[0].gravity=actors[2].gravity;
    auto returned=advance(actors);
    Check(Difference(Find(returned,1),Find(returned,3))<.0001f,"stale motion after leaving view");
    if(hardware && requireGpu)Check(solver.Device()==Backend::GPU,"GPU solver fell back during simulation");
    std::cout<<(solver.Device()==Backend::GPU?"GPU":"CPU")<<" peak motion "<<1000*excursion
             <<" mm, settled "<<1000*settled<<" mm, cross-actor drift "<<1000*leak
             <<" mm, gravity response "<<1000*gravityResponse<<" mm\n";
    Check(excursion>.0001f,"turning head produced no strand motion");
    Check(leak<.0002f,"actor motion transferred after reordering");
    Check(settled<.001f,"hair did not settle");
}
}

int main(int argc,char** argv){
    bool requireGpu=argc==2 && std::string_view(argv[1])=="--require-gpu";
    if(argc!=1 && !requireGpu){
        std::cerr<<"Usage: CrewHairChecks [--require-gpu]\n";
        return 2;
    }
    try{
        Run(false,false);
        Run(true,requireGpu);
        CheckPreview();
    }catch(const std::exception& error){
        std::cerr<<"Crew hair check failed: "<<error.what()<<'\n';
        return 1;
    }
    std::cout<<"Crew hair checks passed for "<<4*CrewStyles::Count<<" profiles and live preview changes\n";
}
