#include <iostream>
#include <string_view>
#include <chrono>
#include <thread>

#include "WindowManager.h"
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
    Multiplayer::Session::SetFtlBodyCheck([](int id,int body){
        // The host validates generated destinations against the same deterministic catalogue.
        auto model=std::make_unique<StarSystem>();
        try{model->Generate(id,{});}
        catch(const std::exception&){return false;}
        const auto& planets=model->Planets();
        return body>=0 && body<int(planets.size()) && !planets[body].gas && !planets[body].wormhole;
    });
    if(option=="--server")return Multiplayer::Session::Server(argc,argv);
    if(option=="--multiplayer-check")return Multiplayer::Session::Check();

    std::cout << "[Startup] Initializing the window system..." << std::endl;
    WindowManager window;
    using Check=WindowManager::RenderCheck;
    static constexpr struct { std::string_view option; Check check; } checks[]={
        {"--ui-check",Check::UI},
        {"--galaxy-check",Check::Galaxy},
        {"--lensing-check",Check::Lensing},
        {"--wormhole-check",Check::Wormhole},
        {"--weather-check",Check::Weather},
        {"--raytracing-check",Check::RayTracing},
        {"--wonders-check",Check::Wonders},
        {"--circuit-check",Check::Circuits},
        {"--precipitation-check",Check::Precipitation},
        {"--shoreline-check",Check::Shoreline},
        {"--city-check",Check::City},
        {"--explorer-check",Check::Explorer},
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
    window.MakeNewWindow(!renderChecks);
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
