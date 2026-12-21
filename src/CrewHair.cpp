#include "CrewHair.h"
#include "CrewGroom.h"
#include "CrewStyles.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#ifdef RENDER_ENGINE_NVCLOTH
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d11.h>
#include <wrl/client.h>
#include <NvCloth/Callbacks.h>
#include <NvCloth/Factory.h>
#include <NvCloth/DxContextManagerCallback.h>
#include <NvCloth/Cloth.h>
#include <NvCloth/Fabric.h>
#include <NvCloth/PhaseConfig.h>
#include <NvCloth/Solver.h>
#include <foundation/PxErrorCallback.h>
#endif

namespace CrewHair {
namespace {
using V=glm::vec3;
using Mesh=std::vector<AstronautMesh::Vertex>;
using CrewGroom::Nodes;
constexpr V center(0,1.75f,0);
constexpr float lockLength=.04f;
bool Reduced(const Input& a){return a.distance>(a.helmet?1.5f:2.75f);}
float Wet(const Input& a){return a.helmet || a.fur?0.f:std::clamp(a.wetness,0.f,1.f);}
float Snow(const Input& a){return a.helmet || a.fur?0.f:std::clamp(a.snow,0.f,1.f);}
V AirLoad(const Input& a){
    if(a.helmet || a.fur)return V(0);
    const V wind=glm::transpose(a.axes)*a.wind;
    const float speed=glm::length(wind);
    if(!(speed>0.f && std::isfinite(speed)))return V(0);
    // Quadratic pressure at walking speeds, saturating as locks stream
    // with a gust. Saturation keeps very high vehicle speeds bounded.
    return wind*(36.f*speed/(64.f+speed*speed))*(1.f-.58f*Wet(a)-.21f*Snow(a));
}
struct LockMotion {float slack,spring;};
LockMotion Motion(const Input& a,CrewGroom::Bundle kind){
    using B=CrewGroom::Bundle;
    if(a.fur)return {.013f,1600.f};
    if(a.helmet)return {.006f,2350.f};
    switch(kind){
    case B::Bob:case B::Pony:case B::Cascade:return {.033f,740.f};
    case B::Fringe:return {.023f,780.f};
    case B::Braid:case B::Hem:case B::Lining:return {.025f,925.f};
    case B::Knot:case B::Undercoat:case B::Lace:return {.007f,2100.f};
    case B::Puff:case B::Curl:return {.012f,1540.f};
    default:return a.woman?LockMotion{.019f,1020.f}:LockMotion{.012f,1450.f};
    }
}
struct Groom {
    std::vector<CrewGroom::Guide> guides;
    std::vector<V> rest;
    Mesh mesh,reduced;
    Groom(){
        for(int axis=0;axis<3;++axis)for(float sign:{1.f,-1.f}){
            V normal(0);normal[axis]=sign;
            V flow(-1.f,-.65f,0);
            flow-=normal*glm::dot(flow,normal);
            for(int i=0;i<Nodes;++i){
                const float t=float(i)/(Nodes-1);
                rest.push_back(center+normal*.08f+glm::normalize(normal+flow*(.8f*t))*(lockLength*t));
            }
        }
    }
    Groom(bool woman,bool helmet,unsigned haircut):guides(CrewGroom::Build(woman,helmet,haircut)){
        for(const auto& g:guides)rest.insert(rest.end(),g.rest.begin(),g.rest.end());
        CrewGroom::Tessellate(guides,rest,mesh);
        CrewGroom::Tessellate(guides,rest,reduced,true);
    }
    const Mesh& Surface(const Input& a)const{return Reduced(a)?reduced:mesh;}
};
const Groom& Style(bool woman,bool helmet,unsigned haircut){
    // The renderer and solver may request a cut simultaneously. Build its
    // immutable rest mesh once, without allocating every unseen variant.
    struct Entry {std::once_flag once;std::optional<Groom> groom;};
    static Entry styles[4*CrewStyles::Count];
    const auto cut=CrewStyles::Valid(haircut);
    auto& entry=styles[woman+2*helmet+4*cut];
    std::call_once(entry.once,[&]{entry.groom.emplace(woman,helmet,cut);});
    return *entry.groom;
}
template<class T> const Groom& Style(const T& actor){
    if(actor.fur){static const Groom coat;return coat;}
    return Style(actor.woman,actor.helmet,actor.haircut);
}
template<class T> bool Matches(const Input& a,const T& b){
    return a.id==b.id && a.fur==b.fur && a.woman==b.woman && a.helmet==b.helmet &&
           CrewStyles::Valid(a.haircut)==CrewStyles::Valid(b.haircut);
}
// Dye and headwear are rendering choices. Keep the solver's rest pose
// shared per cut and avoid resetting its motion when a player changes dye.
bool Goggles(const Input& a){
    const auto hat=a.look[Appearance::Hat];
    return !a.helmet && (hat==Appearance::PilotGoggles || hat==Appearance::BandGoggles);
}
constexpr unsigned reducedBit=2048;
unsigned Finish(const Input& a){
    return a.look[Appearance::HairColor]+(!a.helmet && Appearance::FullHat(a.look)?256:0)+
           (!a.helmet && a.look[Appearance::Mode]?512:0)+(Goggles(a)?1024:0)+(Reduced(a)?reducedBit:0);
}
void Dress(Mesh& vertices,const Input& a){
    if(!(Finish(a)&~reducedBit))return;
    const V tint=a.look[Appearance::HairColor]?
        AstronautMesh::HairTint(a.woman?AstronautMesh::Style::Woman:AstronautMesh::Style::Man,a.look)/
            (a.woman?V(.116f,.044f,.021f):V(.051f,.025f,.015f)):V(1);
    const auto dye=a.look[Appearance::HairColor];
    const auto* rest=(dye==9 || dye==11)?&Style(a).Surface(a):nullptr;
    const bool covered=!a.helmet && Appearance::FullHat(a.look),goggles=Goggles(a);
    for(size_t i=0;i<vertices.size();++i){
        auto& v=vertices[i];
        if(v.color!=V(.24f,.12f,.042f)){
            v.color*=tint;
            if(rest && i<rest->size())v.color*=AstronautMesh::HairPattern(dye,(*rest)[i].position);
        }
        if(covered){
            auto& p=v.position;
            const float inside=glm::smoothstep(1.764f,1.80f,p.y);
            // Gather the high pony beneath the rear edge of the cap. Keep
            // the loose lengths free to swing below the nape.
            if(a.woman && (a.haircut==2 || a.haircut==9) && p.z<-.082f)
                p.y-=.064f*glm::smoothstep(.082f,.126f,-p.z)*glm::smoothstep(1.61f,1.79f,p.y);
            if(a.haircut==4 || a.haircut==7){
                p.x*=1.f-.21f*inside;
                p.y-=.028f*inside;
            }
            p.x*=1.f-.30f*inside;
            p.z*=1.f-.22f*inside;
            p.y-=.41f*inside*(p.y-1.77f);
        }else if(goggles && v.position.z>.074f){
            auto& p=v.position;
            const float band=1.f-glm::smoothstep(.024f,.042f,std::abs(p.y-1.817f));
            const float lens=1.f-glm::smoothstep(.030f,.042f,std::abs(std::abs(p.x)-.044f));
            p.z-=band*lens*std::max(0.f,p.z-.095f);
        }
        if(!a.helmet && a.look[Appearance::Mode])v.position=AstronautMesh::CasualHeadPoint(v.position,&v.normal);
    }
}
#ifdef RENDER_ENGINE_NVCLOTH
namespace nc=nv::cloth;
using physx::PxVec4;
using physx::PxVec3;

struct Callbacks final : physx::PxAllocatorCallback,physx::PxErrorCallback,nc::PxAssertHandler {
    Callbacks(){nc::InitializeNvCloth(this,this,this,nullptr);}
    void* allocate(size_t n,const char*,const char*,int)override{return _aligned_malloc(n,16);}
    void deallocate(void* p)override{_aligned_free(p);}
    void reportError(physx::PxErrorCode::Enum,const char* msg,const char* file,int line)override{
        std::fprintf(stderr,"Crew hair NvCloth %s (%s:%d)\n",msg,file,line);
    }
    void operator()(const char* expr,const char* file,int line,bool&)override{
        std::fprintf(stderr,"Crew hair NvCloth assertion %s (%s:%d)\n",expr,file,line);
    }
};

// A single worker uses this private DirectCompute device, even when the
// main graphics context is OpenGL. Never send compute work to WARP.
struct Compute final : nc::DxContextManagerCallback {
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    bool Open(){
        Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
        if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))return false;
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        for(unsigned i=0;SUCCEEDED(factory->EnumAdapters1(i,adapter.ReleaseAndGetAddressOf()));++i){
            DXGI_ADAPTER_DESC1 desc{};
            if(FAILED(adapter->GetDesc1(&desc)) || desc.VendorId!=0x10de || (desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))continue;
            const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
            if(SUCCEEDED(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,0,&level,1,
                D3D11_SDK_VERSION,&device,nullptr,&context))){
                std::printf("Crew hair: NVIDIA NvCloth DirectCompute on %ls\n",desc.Description);
                return true;
            }
        }
        return false;
    }
    void acquireContext()override{}
    void releaseContext()override{}
    ID3D11Device* getDevice()const override{return device.Get();}
    ID3D11DeviceContext* getContext()const override{return context.Get();}
    bool synchronizeResources()const override{return false;}
};
template<class T> nc::Range<const T> View(const std::vector<T>& x){return {x.data(),x.data()+x.size()};}
PxVec3 Px(V p){return {p.x,p.y,p.z};}
struct Locks {
    Input pose;
    const Groom& groom;
    nc::Solver& solver;
    nc::Cloth* cloth=nullptr;
    std::vector<V> points;
    std::vector<LockMotion> locks;
    V linear{},angular{};
    Locks(const Input& a,nc::Solver& s):pose(a),groom(Style(a)),solver(s),points(groom.rest){}
    ~Locks(){
        if(cloth){solver.removeCloth(cloth);delete cloth;}
    }
    bool Attach(nc::Factory& factory){
        for(unsigned root=0;root<points.size();root+=Nodes){
            const auto kind=pose.fur?CrewGroom::Bundle::Loose:groom.guides[root/Nodes].bundle;
            locks.push_back(Motion(pose,kind));
        }
        std::vector<unsigned> phases,ends,pairs;
        std::vector<float> lengths;
        std::vector<nc::PhaseConfig> config;
        std::vector<PxVec4> particles;
        for(unsigned i=0;i<points.size();++i)
            particles.emplace_back(Px(points[i]-center),i%Nodes==0?0.f:1.f);
        // One fabric per head. Adjacent nodes preserve arc length and skip
        // links resist bending. No two constraints in a phase share a node.
        for(unsigned gap:{1u,2u})for(unsigned parity:{0u,1u}){
            for(unsigned root=0;root<points.size();root+=Nodes){
                for(unsigned j=0;j+gap<Nodes;++j){
                    if((j/gap)%2!=parity)continue;
                    unsigned i=root+j;
                    pairs.push_back(i);
                    pairs.push_back(i+gap);
                    lengths.push_back(glm::distance(points[i],points[i+gap]));
                }
            }
            config.emplace_back(uint16_t(phases.size()));
            config.back().mStiffness=gap==1?1.f:.72f;
            phases.push_back(unsigned(phases.size()));
            ends.push_back(unsigned(lengths.size()));
        }
        auto fabric=factory.createFabric(unsigned(points.size()),View(phases),View(ends),View(lengths),{},
                                         View(pairs),{},{},{});
        if(!fabric)return false;
        cloth=factory.createCloth(View(particles),*fabric);
        fabric->decRefCount();
        if(!cloth)return false;
        cloth->setPhaseConfig(View(config));
        cloth->setSolverFrequency(360.f);
        cloth->setStiffnessFrequency(180.f);
        cloth->setDamping(PxVec3(.16f+.16f*Wet(pose)+.06f*Snow(pose)));
        cloth->setAcceleationFilterWidth(1);
        // Independent scalp exclusion spheres follow each rest normal.
        // Short helmet locks get less room than the uncovered nape.
        auto motion=cloth->getMotionConstraints();
        auto scalp=cloth->getSeparationConstraints();
        for(unsigned i=0;i<points.size();++i){
            const float u=float(i%Nodes)/(Nodes-1);
            const V p=points[i]-center;
            const V normal=glm::normalize(p*V(1.64f,.8f,1.f));
            motion[i]=PxVec4(Px(p),locks[i/Nodes].slack*u*u);
            scalp[i]=PxVec4(Px(p-normal*(.045f+.003f*u)),.045f);
        }
        solver.addCloth(cloth);
        return true;
    }
    void Forces(const Input& a,float dt){
        auto limit=[](V v,float maxLength){return v*(maxLength/std::max(maxLength,glm::length(v)));};
        // Express inertia in head space. A moving observer must not impart
        // acceleration, and a snap turn at the pod must not launch the hair.
        const auto inverse=glm::transpose(a.axes);
        V spin(0);
        for(int i=0;i<3;++i)spin+=glm::cross(pose.axes[i],a.axes[i]);
        const V velocity=limit((a.pivot-pose.pivot)/dt,2.f);
        const V omega=limit(spin*(.5f/dt),9.f);
        V acceleration=limit((velocity-linear)/dt,32.f);
        V alpha=inverse*limit((omega-angular)/dt,280.f);
        const V w=inverse*omega;
        const float wet=Wet(a),snow=Snow(a);
        if(wet!=Wet(pose) || snow!=Snow(pose))
            cloth->setDamping(PxVec3(.16f+.16f*wet+.06f*snow));
        pose=a;
        linear=velocity;
        angular=omega;
        cloth->setGravity(Px(inverse*(a.gravity-acceleration)));
        const V pressure=AirLoad(a);
        const float weight=1.f/(1.f+.38f*wet+.12f*snow);
        auto forces=cloth->getParticleAccelerations();
        for(unsigned i=0;i<points.size();++i){
            if(i%Nodes==0){forces[i]=PxVec4(0.f);continue;}
            const V r=points[i]-center;
            const float u=float(i%Nodes)/(Nodes-1);
            const V restoring=(groom.rest[i]-points[i])*(locks[i/Nodes].spring*weight);
            const V force=restoring+pressure*(u*u)-glm::cross(alpha,r)-glm::cross(w,glm::cross(w,r));
            forces[i]=PxVec4(Px(force),0);
        }
    }
    bool Read(){
        const auto mapped=std::as_const(*cloth).getCurrentParticles();
        for(unsigned i=0;i<points.size();++i){
            const auto& p=mapped[i];
            points[i]=V(p.x,p.y,p.z)+center;
            if(!(glm::distance(points[i],groom.rest[i])<.04f))return false;
        }
        return true;
    }
};
#endif
}

struct Solver::State {
    Backend backend=Backend::Static;
#ifdef RENDER_ENGINE_NVCLOTH
    Compute compute;
    nc::Factory* factory=nullptr;
    nc::Solver* solver=nullptr;
    std::vector<std::unique_ptr<Locks>> heads;
    double last=-1;
    void Clear(){
        heads.clear();
        delete solver;
        solver=nullptr;
        if(factory)NvClothDestroyFactory(factory);
        factory=nullptr;
        backend=Backend::Static;
        last=-1;
    }
    ~State(){Clear();}
    void Start(bool hardware){
        static Callbacks callbacks;
        if(hardware && NvClothCompiledWithDxSupport() && compute.Open()){
            factory=NvClothCreateFactoryDX11(&compute);
            if(factory)solver=factory->createSolver();
            if(solver && !solver->hasError()){backend=Backend::GPU;return;}
            Clear();
        }
        factory=NvClothCreateFactoryCPU();
        if(factory)solver=factory->createSolver();
        if(solver && !solver->hasError()){
            backend=Backend::CPU;
            std::puts("Crew hair: NVIDIA NvCloth CPU");
        }else Clear();
    }
    bool Advance(std::span<const Input> actors,double seconds){
        if(last<0 || seconds<last || seconds-last>.25){
            heads.clear();
            last=seconds;
        }
        const auto removed=std::erase_if(heads,[&](const auto& head){
            return std::none_of(actors.begin(),actors.end(),[&](const auto& a){return Matches(a,head->pose);});
        });
        // NvCloth repacks DX buffers on removal and sorts the dispatch list
        // on insertion. Re-register survivors so their cached particle and
        // fabric offsets follow the new layout, preserving their motion.
        if(backend==Backend::GPU && !heads.empty() && (removed || heads.size()!=actors.size())){
            std::vector<nc::Cloth*> current;
            for(const auto& head:heads){
                solver->removeCloth(head->cloth);
                current.push_back(head->cloth);
            }
            solver->addCloths({current.data(),current.data()+current.size()});
        }
        for(const auto& a:actors){
            if(std::any_of(heads.begin(),heads.end(),[&](const auto& h){return Matches(a,h->pose);}))continue;
            auto head=std::make_unique<Locks>(a,*solver);
            if(!head->Attach(*factory))return false;
            heads.push_back(std::move(head));
        }
        if(heads.empty()){last=seconds;return true;}
        // Bound work after a slow frame and accumulate sub-tick intervals.
        constexpr double tick=1./90.;
        int steps=std::min(4,int((seconds-last)/tick+1.e-6));
        if(!steps)return true;
        last=seconds-std::fmod(seconds-last+1.e-9,tick);
        for(int n=0;n<steps;++n){
            for(auto& head:heads){
                auto target=*std::find_if(actors.begin(),actors.end(),[&](const auto& a){return Matches(a,head->pose);});
                if(n+1<steps){
                    const float k=1.f/(steps-n);
                    target.pivot=glm::mix(head->pose.pivot,target.pivot,k);
                    for(int i=0;i<3;++i)target.axes[i]=glm::mix(head->pose.axes[i],target.axes[i],k);
                }
                head->Forces(target,float(tick));
            }
            if(!solver->beginSimulation(float(tick)))return false;
            for(int i=0;i<solver->getSimulationChunkCount();++i)solver->simulateChunk(i);
            solver->endSimulation();
            if(solver->hasError() || (backend==Backend::GPU && FAILED(compute.device->GetDeviceRemovedReason())))return false;
            for(auto& head:heads)if(!head->Read())return false;
        }
        return true;
    }
#endif
};

std::vector<AstronautMesh::Vertex> RestMesh(bool woman,bool helmet,unsigned cut,const Appearance::Look& look){
    auto vertices=Style(woman,helmet,cut).mesh;
    Input request{0,woman,helmet};
    request.haircut=cut; // Dye against this cut's guides, including the pearl forelock.
    request.look=look;
    Dress(vertices,request);
    return vertices;
}

Solver::Solver(bool hardware):state(std::make_unique<State>()){
#ifdef RENDER_ENGINE_NVCLOTH
    state->Start(hardware);
#endif
}
Solver::~Solver()=default;
Backend Solver::Device()const{return state->backend;}

std::vector<Result> Solver::Step(std::span<const Input> actors,double seconds){
    std::vector<Result> result;
    result.reserve(actors.size());
#ifdef RENDER_ENGINE_NVCLOTH
    if(state->solver && !state->Advance(actors,seconds)){
        const bool retry=Device()==Backend::GPU;
        std::fputs("Crew hair: simulation unavailable, switching hair backend\n",stderr);
        state->Clear();
        if(retry)state->Start(false);
    }
    if(!state->heads.empty()){
        for(auto& h:state->heads)
            result.push_back({h->pose.id,h->pose.woman,h->pose.helmet,h->points,CrewStyles::Valid(h->pose.haircut),h->pose.fur});
        return result;
    }
#endif
    for(const auto& a:actors){
        result.push_back({a.id,a.woman,a.helmet,Style(a).rest,CrewStyles::Valid(a.haircut),a.fur});
        // A build without NvCloth can still bend each guide in steady
        // airflow. Apply the same tip limit and pinned root as the solver.
        const V load=AirLoad(a);
        if(glm::dot(load,load)>0){
            const auto& guides=Style(a).guides;
            for(size_t i=0;i<guides.size();++i){
                const auto m=Motion(a,guides[i].bundle);
                const V tip=load/std::max(m.spring,glm::length(load)/m.slack);
                for(int j=1;j<Nodes;++j){
                    const float u=float(j)/(Nodes-1);
                    result.back().positions[i*Nodes+j]+=tip*(u*u);
                }
            }
        }
    }
    return result;
}

struct Animator::Worker {
    struct Output {unsigned id;bool woman,helmet;unsigned haircut,finish;Mesh mesh;bool fur;FurPose coat;};
    std::vector<Output> ready,visible;
    std::vector<Input> pending,frame;
    std::mutex mutex;
    std::condition_variable signal;
    double time=0;
    bool quit=false,queued=false,changed=false,active=false;
    std::thread thread;
    Worker():thread([this]{Run();}){}
    ~Worker(){
        {
            std::lock_guard lock(mutex);
            quit=true;
        }
        signal.notify_one();
        thread.join();
    }
    void Run(){
#ifdef RENDER_ENGINE_DX12
        // WARP must also keep the separate DirectCompute solver off the GPU.
        Solver solver(!NativeDX12::UsingSoftwareRasterizer());
#else
        Solver solver(true);
#endif
        std::vector<Input> actors;
        std::vector<Output> meshes;
        for(;;){
            double seconds;
            {
                std::unique_lock lock(mutex);
                signal.wait(lock,[&]{return quit || queued;});
                if(quit)return;
                actors.swap(pending);
                seconds=time;
                queued=false;
            }
            auto results=solver.Step(actors,seconds);
            meshes.resize(results.size());
            for(size_t i=0;i<results.size();++i){
                auto& r=results[i];
                auto& out=meshes[i];
                out.id=r.id;
                out.woman=r.woman;
                out.helmet=r.helmet;
                out.haircut=r.haircut;
                out.fur=r.fur;
                if(r.fur){
                    const auto& bind=Style(r).rest;
                    for(size_t k=0;k<out.coat.tip.size();++k){
                        const size_t i=(k+1)*Nodes-1;
                        out.coat.tip[k]=(r.positions[i]-bind[i])/lockLength;
                    }
                    continue;
                }
                out.finish=0;
                for(const auto& actor:actors)if(Matches(actor,out)){
                    out.finish=Finish(actor);
                    CrewGroom::Tessellate(Style(r).guides,r.positions,out.mesh,Reduced(actor),Wet(actor));
                    Dress(out.mesh,actor);
                    break;
                }
            }
            std::lock_guard lock(mutex);
            ready.swap(meshes);
            changed=true;
        }
    }
};
Animator::Animator()=default;
Animator::~Animator()=default;
void Animator::Release(){worker.reset();}
FurPose Animator::Fur(Input a){
#ifdef RENDER_ENGINE_NVCLOTH
    a.fur=true;
    if(!worker)worker=std::make_unique<Worker>();
    auto& w=*worker;
    if(w.frame.size()<8 && std::none_of(w.frame.begin(),w.frame.end(),[&](const auto& x){return x.fur && x.id==a.id;}))
        w.frame.push_back(a);
    for(const auto& out:w.visible)if(Matches(a,out))return out.coat;
#endif
    return {};
}
std::span<const AstronautMesh::Vertex> Animator::Strands(const Input& a){
    // Below about 30 pixels a cached shell still shows the silhouette
    // without consuming a simulation slot or rebuilding the mesh each tick.
    bool animate=a.distance<(a.helmet?3.f:6.f);
#ifndef RENDER_ENGINE_NVCLOTH
    animate=animate && !a.helmet && (Wet(a)>0.f || glm::dot(a.wind,a.wind)>0.f);
#endif
    if(animate){
        if(!worker)worker=std::make_unique<Worker>();
        auto& w=*worker;
        if(w.frame.size()<8 && std::none_of(w.frame.begin(),w.frame.end(),[&](const auto& x){return !x.fur && x.id==a.id;}))
            w.frame.push_back(a);
        for(const auto& out:w.visible)if(Matches(a,out) && out.finish==Finish(a))return out.mesh;
    }
    const auto& mesh=Style(a).Surface(a);
    if(!(Finish(a)&~reducedBit))return mesh;
    styled=mesh;
    Dress(styled,a);
    return styled;
}
void Animator::Submit(double seconds){
    if(!worker)return;
    auto& w=*worker;
    if(!w.active && w.frame.empty())return;
    w.active=!w.frame.empty();
    {
        std::lock_guard lock(w.mutex);
        if(w.changed){
            w.visible.swap(w.ready);
            w.changed=false;
        }
        // Replace an unconsumed pose instead of building up a backlog.
        w.pending.swap(w.frame);
        w.frame.clear();
        w.time=seconds;
        w.queued=true;
    }
    w.signal.notify_one();
}
}
