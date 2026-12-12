#include <iostream>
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
    float deltaTime = 0.0f;
    if(argc>1 && std::string(argv[1])=="--version"){
        std::cout<<RENDER_ENGINE_RELEASE_NAME<<'\n';
        return 0;
    }
    if(argc>1 && std::string(argv[1])=="--audio-check")return PlanetAudio::RunChecks()?0:1;
    if(argc>1 && std::string(argv[1])=="--server")return Multiplayer::Session::Server(argc,argv);
    if(argc>1 && std::string(argv[1])=="--multiplayer-check")return Multiplayer::Session::Check();

    std::cout << "[Startup] Initializing the window system..." << std::endl;
    WindowManager window;
    const bool uiChecks=argc>1 && std::string(argv[1])=="--ui-check";
    const bool galaxyChecks=argc>1 && std::string(argv[1])=="--galaxy-check";
    const bool lensingChecks=argc>1 && std::string(argv[1])=="--lensing-check";
    const bool wormholeChecks=argc>1 && std::string(argv[1])=="--wormhole-check";
    const bool weatherChecks=argc>1 && std::string(argv[1])=="--weather-check";
    const bool rayChecks=argc>1 && std::string(argv[1])=="--raytracing-check";
    const bool wondersChecks=argc>1 && std::string(argv[1])=="--wonders-check";
    const bool precipitationChecks=argc>1 && std::string(argv[1])=="--precipitation-check";
    const bool shorelineChecks=argc>1 && std::string(argv[1])=="--shoreline-check";
    const bool cityChecks=argc>1 && std::string(argv[1])=="--city-check";
    const bool earthAtmosphereChecks=argc>1 && std::string(argv[1])=="--earth-atmosphere-check";
    const bool solarPerformanceCheck=argc>1 && std::string(argv[1])=="--solar-performance-check";
    const bool suitCheck=argc>1 && std::string(argv[1])=="--astronaut-performance-check";
    const bool exposureChecks=argc>1 && std::string(argv[1])=="--exposure-check";
    const bool planetChecks=argc>1 && std::string(argv[1])=="--planet-check";
    const bool edmundAtmosphereChecks=argc>1 && std::string(argv[1])=="--edmund-atmosphere-check";
    const bool renderChecks=suitCheck || uiChecks || galaxyChecks || lensingChecks || wormholeChecks || weatherChecks || rayChecks || wondersChecks ||
        precipitationChecks || shorelineChecks || cityChecks || earthAtmosphereChecks || exposureChecks || solarPerformanceCheck || planetChecks || edmundAtmosphereChecks ||
        (argc>1 && std::string(argv[1])=="--render-check");
    if(renderChecks){std::cout<<std::unitbuf;std::cerr<<std::unitbuf;}
#ifdef RENDER_ENGINE_DX12
    bool warp=false;for(int i=1;i<argc;++i)if(std::string(argv[i])=="--warp")warp=true;
    NativeDX12::ConfigureSceneBridge(renderChecks,warp);
#endif
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    window.MakeNewWindow(!renderChecks);
    cout << "Made a new window.\n" << endl;
    if(renderChecks) {
        bool success=suitCheck?window.RunAstronautPerformanceCheck():
            solarPerformanceCheck?window.RunSolarPerformanceCheck():window.RunRenderChecks(argc>2?argv[2]:"build/render-checks",uiChecks,galaxyChecks,lensingChecks,wormholeChecks,
            weatherChecks,rayChecks,wondersChecks,precipitationChecks,shorelineChecks,cityChecks,earthAtmosphereChecks,exposureChecks,planetChecks,edmundAtmosphereChecks);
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
    auto lastTime = clock::now();
    while (!window.isClosed()) {
        auto now = clock::now();
        chrono::duration<float> elapsed = now - lastTime;
        deltaTime = elapsed.count();
        lastTime = now;

        window.Update(deltaTime);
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
