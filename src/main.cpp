#include <iostream>
#include <array>
#include <string_view>
#include <chrono>
#include <thread>
#include <vector>

#include "WindowManager.h"
#include "ConsoleLocation.h"
#include "InterstellarWorlds.h"
#include "ReleaseVersion.h"
#include "StartupScreen.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

using namespace std;

int RunEngine(int argc,char** argv) {
    using clock = chrono::steady_clock;
    const std::string_view option=argc>1?argv[1]:"";
    if(option=="--version"){
        std::cout<<RENDER_ENGINE_RELEASE_NAME<<'\n';
        return 0;
    }
    if(option=="--audio-check")return PlanetAudio::RunChecks()?0:1;
    Multiplayer::Session::SetLocationLookup(Multiplayer::ConsoleLocation);
    Multiplayer::Session::SetImmersionCheck([](const Multiplayer::ShipState& ship,double seconds){
        const int id=ship.system,body=ship.body;
        if(body<0 || body>=40)return false;
        const double r=glm::length(ship.position);
        // Miller's rendered body stores its radius in single-precision AU.
        if(id==0)return body==0 && ExplorerFlight::Submerged(r,
            double(float(Astronomy::millerRadiusAu))*Astronomy::metresPerAu,BlackHole::MillerOceanDepthMetres);
        if(id!=-2 && !(id>=4 && id<=8) && !Universe::IsStar(id))return false;
        const auto& system=Multiplayer::ConsoleSystem(id);
        const auto& planets=system.Planets();
        if(body>=int(planets.size()) || !planets[body].HasSurfaceLiquid())return false;
        const double radius=planets[body].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        if(!(r>1.) || r>radius+ExplorerFlight::terrainBand)return false;
        // Network positions already rotate with the planet. Only the
        // surface sampler expects the radial direction in world space.
        const auto local=ship.position/r;
        const auto surface=system.FlightSurface(body,system.WeatherFrame(body,seconds)*local,seconds);
        return ExplorerFlight::Submerged(r,surface,system.WaterDepth(body,glm::vec3(local),seconds));
    });
    Multiplayer::Session::SetBodyCheck([](int id,int body,double distance,bool mining){
        const auto minimum=[&](double earthRadii,bool atmosphere){
            if(mining)return earthRadii*Astronomy::earthRadiusAu*Astronomy::metresPerAu+ExplorerFlight::terrainBand;
            return atmosphere?ExplorerFlight::AtmosphereRadius(earthRadii):0.;
        };
        if(id==0 && body==Multiplayer::StellarBody)
            return distance>Astronomy::gargantuaHorizonAu*Astronomy::metresPerAu+ExplorerFlight::terrainBand;
        if(id==0)return body>=0 && body<3 &&
            distance>=minimum(InterstellarWorlds::Get(body).radiusEarth,true);
        // Validate both ends of each transition without regenerating the
        // departure system when checking an arrival or a retransmission.
        struct Surface {double radiusEarth;bool atmosphere;};
        struct Clearance {int id=0;double primary=0;std::vector<Surface> radii;};
        static thread_local std::array<Clearance,2> cache;
        static thread_local unsigned recent=0;
        if(cache[recent].id!=id)recent^=1;
        auto& limits=cache[recent];
        if(limits.id!=id){
            try{
                std::unique_ptr<StarSystem> model;
                if(id!=-2){
                    model=std::make_unique<StarSystem>();
                    model->Generate(id,{});
                }
                const auto& system=model?*model:StarSystem::SolarCatalogue();
                limits.primary=system.Host().radiusSolar*Astronomy::solarRadiusAu*Astronomy::metresPerAu;
                const auto& planets=system.Planets();
                limits.radii.resize(planets.size());
                for(size_t i=0;i<planets.size();++i){
                    const auto& p=planets[i];
                    limits.radii[i]={p.wormhole?-1.:p.radiusEarth,bool(p.atmosphere || p.gas)};
                }
                limits.id=id;
            }catch(const std::exception&){return false;}
        }
        if(body==Multiplayer::StellarBody)return distance>limits.primary+ExplorerFlight::terrainBand;
        if(body<0 || body>=int(limits.radii.size()))return false;
        const auto& surface=limits.radii[body];
        return surface.radiusEarth>=0 && distance>=minimum(surface.radiusEarth,surface.atmosphere);
    });
    if(option=="--server")return Multiplayer::Session::Server(argc,argv);
    if(option=="--multiplayer-check"){
        using Multiplayer::ConsoleLocation;
        const auto earth=StarSystem::SolarCatalogue().Position(2,4242.);
        if(ConsoleLocation(-2,-1,earth,4242.)!="Earth / Solar System" ||
           ConsoleLocation(-2,-1,{500,0,0},4242.)!="Solar System" ||
           ConsoleLocation(0,-1,BlackHole::PlanetPosition(4242.,0),4242.)!="Miller's planet / Gargantua" ||
           ConsoleLocation(-2,127,{},0)!="Saturn wormhole / Solar System" ||
           ConsoleLocation(Universe::StarId(0),0,{},0)!=Universe::StarName(0)+" b" ||
           ConsoleLocation(-99,-1,{},0)!="Location unavailable")return 462;
        return Multiplayer::Session::Check();
    }

    std::cout << "[Startup] Initializing the window system..." << std::endl;
    WindowManager window;
    using Check=WindowManager::RenderCheck;
    static constexpr struct { std::string_view option; Check check; } checks[]={
        {"--ui-check",Check::UI},
        {"--galaxy-check",Check::Galaxy},
        {"--lensing-check",Check::Lensing},
        {"--wormhole-check",Check::Wormhole},
        {"--weather-check",Check::Weather},
        {"--aurora-check",Check::Aurora},
        {"--raytracing-check",Check::RayTracing},
        {"--wonders-check",Check::Wonders},
        {"--circuit-check",Check::Circuits},
        {"--precipitation-check",Check::Precipitation},
        {"--shoreline-check",Check::Shoreline},
        {"--city-check",Check::City},
        {"--explorer-check",Check::Explorer},
        {"--catalogue-check",Check::Catalogue},
        {"--earth-atmosphere-check",Check::EarthAtmosphere},
        {"--exposure-check",Check::Exposure},
        {"--planet-check",Check::Planet},
        {"--edmund-atmosphere-check",Check::EdmundAtmosphere},
        {"--solar-performance-check",Check::SolarPerformance},
        {"--location-performance-check",Check::LocationPerformance},
        {"--astronaut-performance-check",Check::AstronautPerformance},
        {"--render-check",Check::All}
    };
    auto check=Check::Disabled;
    for(const auto& entry:checks){
        if(option==entry.option){check=entry.check;break;}
    }
    const bool renderChecks=check!=Check::Disabled;
    if(renderChecks){std::cout<<std::unitbuf;std::cerr<<std::unitbuf;}
    const auto hasOption=[&](std::string_view flag){
        for(int i=1;i<argc;++i)if(std::string_view(argv[i])==flag)return true;
        return false;
    };
#ifdef RENDER_ENGINE_DX12
    // Measure the same command submission path as a normal Release session.
    NativeDX12::ConfigureSceneBridge(renderChecks && check!=Check::LocationPerformance,hasOption("--warp"));
#endif
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    window.MakeNewWindow(!renderChecks,check==Check::Catalogue);
    cout << "Made a new window.\n" << endl;
    if(renderChecks) {
        bool success=check==Check::AstronautPerformance?window.RunAstronautPerformanceCheck():
            check==Check::LocationPerformance?window.RunLocationPerformanceCheck(
                hasOption("--isolate"),hasOption("--flight"),hasOption("--sweep"),hasOption("--loopback")):
            check==Check::SolarPerformance?window.RunSolarPerformanceCheck():
            window.RunRenderChecks(argc>2?argv[2]:"build/render-checks",check);
#ifdef RENDER_ENGINE_DX12
        const auto errors=NativeDX12::SceneValidationErrors();
        std::cout<<"DX12 scene validation errors="<<errors<<"\n";
        success=success && errors==0;
#endif
        window.ReleaseGraphics();
#ifdef RENDER_ENGINE_DX12
        NativeDX12::ReleaseSceneBridge();
#endif
        glfwTerminate();return success?0:1;
    }

    if(!window.ConfigureMultiplayer(argc,argv)){
        std::cerr<<"Unable to start multiplayer. Check the IPv4 address, UDP port or Steam configuration.\n";
        window.ReleaseGraphics();
#ifdef RENDER_ENGINE_DX12
        NativeDX12::ReleaseSceneBridge();
#endif
        glfwTerminate();return 1;
    }
    window.StartEnvironmentalAudio();
    // Main application loop
    while (!window.isClosed()) {
        auto now = clock::now();
        window.UpdateInteractive();
        const int limit=window.GetFrameLimit();
        if(limit>0)std::this_thread::sleep_until(now+chrono::duration_cast<clock::duration>(chrono::duration<double>(1.0/limit)));
    }

    window.ReleaseGraphics();
#ifdef RENDER_ENGINE_DX12
    const auto errors=NativeDX12::SceneValidationErrors();
    NativeDX12::ReleaseSceneBridge();
    if(errors)return 1;
#endif
    glfwTerminate();
    return 0;
}

int main(int argc,char** argv){
    try{return RunEngine(argc,argv);}
    catch(const StartupScreen::Cancelled&){glfwTerminate();return 0;}
    catch(const std::exception& error){std::cerr<<"Render-Engine: "<<error.what()<<"\n";return 1;}
}
