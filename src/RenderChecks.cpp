#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#endif
#include "UiTheme.h"
#include "SpawnPanel.h"
#include "PropImportPanel.h"
#include "GearPanel.h"
#include "AppearancePanel.h"
#include "WindowManager.h"
#include "CrewOutfit.h"
#include "RingInterior.h"
#include "StationDock.h"
#include "HubDeck.h"
#include "CabinProps.h"
#include "StationShop.h"
#include "SurfaceFleet.h"
#include "FighterGame.h"
#include "SeatedSuit.h"
#include "GrandSalon.h"
#include "ShipReaders.h"
#include "ServerAddressIds.h"
#include "WorldClock.h"
#ifdef _WIN32
#include <GLFW/glfw3native.h>
#endif
#include "InterstellarWorlds.h"
#include "GalacticCore.h"
#include "CelestialPhenomena.h"
#include "MilkyWayModel.h"
#include "GiantAtmosphere.h"
#include "PlanetTerrain.h"
#include "NearbyGalaxies.h"
#include "WormholePhysics.h"
#include "WormholeTransit.h"
#include "TesseractSpace.h"
#include "CameraZoom.h"
#include "FlightUnits.h"
#include "../tests/KerrCaptureReference.h"
#include "ObjectLoader.h"
#include "AssetManager.h"
#include "glad/glad.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>
#include <set>
#include <source_location>
#include <chrono>
#include <thread>
#include <functional>
#include <map>
#include <numeric>
#include <tuple>
unsigned int compileShaderProgram(const char*,const char*);

bool WindowManager::RunAstronautPerformanceCheck(){
    if(!starSystemReady || !blackHoleReady || !opticsReady)return false;
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetSceneSwapInterval(0);
#else
    glfwSwapInterval(0);
#endif
    using Clock=std::chrono::steady_clock;
    auto timeMs=[](auto work){
        auto start=Clock::now();
        work();
        return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
    };
    StartSolarSystem();
    scenePanel.SetVisible(false);ResizeInterface();
    isFocused=false;simulationPlaying=false;
    starSystem.SelectPlanet(3);
    const auto mars=starSystem.Position(3,simulationTime);
    starSystem.camera=mars+glm::normalize(-mars)*.00003;
    starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    if(!starSystem.IsLanded())return false;
    float dt=1.f/60;
    auto frame=[&]{Update(dt);};
    auto measure=[&](const char* label,auto work){
        for(int i=0;i<5;++i)work();
        glFinish();
        std::array<double,5> samples{};
        for(auto& ms:samples)ms=timeMs([&]{for(int i=0;i<10;++i)work();glFinish();})/10;
        std::sort(samples.begin(),samples.end());
        std::cout<<"Mars "<<label<<" median "<<samples[2]<<" ms/frame\n";
    };
    measure("surface",[&]{sceneCacheValid=false;frame();});
    const double entry=timeMs([&]{ToggleAstronaut();glFinish();});
    if(!astronaut.active)return false;
    const double first=timeMs([&]{frame();glFinish();});
    std::cout<<"Suit entry "<<entry<<" ms, first frame "<<first<<" ms, "<<astronaut.TriangleCount()<<" triangles\n";
    measure("chase",frame);
    astronaut.firstPerson=true;fieldOfView=73;
    measure("helmet",frame);
    astronaut.firstPerson=false;fieldOfView=54;
    auto walk=[&]{MoveAstronaut({0,0,1},false,dt);};
    const auto step=timeMs([&]{for(int i=0;i<180;++i)walk();})/180;
    std::cout<<"Moving physics and terrain "<<step<<" ms/step\n";
    measure("walking",[&]{walk();frame();});
    ToggleAstronaut();
    if(astronaut.active)return false;
    frame();glFinish();
    const double repeat=timeMs([&]{ToggleAstronaut();frame();glFinish();});
    std::cout<<"Suit re-entry including first frame "<<repeat<<" ms\n";
    return astronaut.active && starSystem.IsLanded() && glGetError()==GL_NO_ERROR;
}

bool WindowManager::RunLocationPerformanceCheck(bool isolate,bool flightViews,bool sweep,bool loopback){
    if(!blackHoleReady || !starSystemReady || !opticsReady)return false;
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetSceneSwapInterval(0);
#else
    glfwSwapInterval(0);
#endif
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    constexpr int warmup=32,batches=9,frames=20;
    std::cout<<"Location timings | "<<width<<"x"<<height<<" | "<<batches<<" batches of "<<frames
             <<" frames | 1x playback | uncapped | "<<(loopback?"host + loopback camera":"solo")<<"\n";
    Multiplayer::Session guest;
    double guestSeconds=0;
    int guestRate=0;
    bool guestPlaying=true;
    const auto frameStep=[&](float dt){
        if(loopback){
            Multiplayer::Pose observer{};
            observer.mode=Multiplayer::Pose::Camera;
            observer.position=inStarSystem?starSystem.camera:cameraPos;
            observer.system=inStarSystem?activeSystemTarget:0;
            guest.Tick(observer,guestSeconds,guestRate,guestPlaying);
        }
        RenderFrame(dt);
    };
    const auto prepare=[&]{
        scenePanel.SetVisible(false);
        ResizeInterface();
        trajectories=false;
        simulationPlaying=true;
        isFocused=false;
        sceneCacheValid=false;
    };
    const auto measure=[&](const char* label,bool city=false){
        using Clock=std::chrono::steady_clock;
        constexpr float dt=1.f/60;
        // Drain window events outside the timer. A focus event must not let
        // live camera input change the benchmark's field of view or position.
        const auto poll=[&]{glfwPollEvents();isFocused=false;};
        poll();
        for(int i=0;i<warmup;++i)frameStep(dt);
        const auto streaming=[&]{return city && (starSystem.CityNeedsFrame() || starSystem.EarthWondersNeedFrame());};
        for(int i=0;i<120 && streaming();++i)frameStep(dt);
        glFinish();
        const unsigned tiles=city?starSystem.VisibleCityTiles():0;
        if(city && (tiles<12 || streaming())){
            std::cerr<<label<<" did not finish loading the skyline ("<<tiles<<" tiles)\n";
            return false;
        }
        std::array<double,batches> samples{};
        const bool piloting=pilot.Active();
        const float fov=fieldOfView;
        for(auto& ms:samples){
            poll();
            const auto start=Clock::now();
            for(int frame=0;frame<frames;++frame)frameStep(dt);
            // Retire the GPU queue once per batch to retain normal CPU/GPU overlap.
            glFinish();
            ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count()/frames;
            if(loopback && (!guest.Connected() || !session.PlayerConnected(guest.Self()))){
                std::cerr<<label<<" lost the loopback guest\n";
                return false;
            }
            const bool anchored=piloting ? pilot.Active() && pilot.body==2 && !pilot.grounded && !cabin.walking
                                        : starSystem.Selected()==2 && starSystem.IsRotationFollowing();
            // Flying crosses tile boundaries. Keep those streaming costs in the samples.
            const bool lostCity=piloting ? starSystem.VisibleCityTiles()<12 :
                streaming() || starSystem.VisibleCityTiles()!=tiles;
            if(city && (!anchored || lostCity ||
                        std::abs(fieldOfView-fov)>.001f)){
                std::cerr<<label<<" changed during measurement ("<<tiles<<" to "
                         <<starSystem.VisibleCityTiles()<<" tiles)\n";
                return false;
            }
        }
        std::sort(samples.begin(),samples.end());
        const auto median=samples[batches/2];
        std::cout<<label<<" | "<<median<<" ms/frame | "<<1000/median<<" FPS | batch range "
                 <<samples.front()<<".."<<samples.back()<<" ms";
        if(city)std::cout<<" | "<<tiles<<" city tiles";
        std::cout<<" | scene scale "<<renderedSceneScale;
        if(piloting)std::cout<<" | "<<pilot.Speed()<<" m/s";
        std::cout<<"\n";
        return !idleFrame && !isClosed() && glGetError()==GL_NO_ERROR;
    };

    const auto cityView=[&](const char* label){
        if(!sweep)return measure(label,true);
        const auto saved=performancePreset;
        const auto initial=pilot;
        for(int level:{3,2,1,0}){
            pilot=initial;
            ApplyPerformancePreset(level);
            if(!measure(label,true))return false;
        }
        ApplyPerformancePreset(saved);
        return true;
    };
    StartSolarSystem();
    if(loopback && (!session.Host(0,false,true) || !guest.Join("127.0.0.1",session.BoundPort())))return false;
    for(const auto* key:{"NYC","SF"}){
        const auto cities=navigationCatalog.Find(key,simulationTime);
        if(cities.size()!=1 || !cities.front().city)return false;
        const auto& city=cities.front();
        double best=-2;
        for(int hour=0;hour<24;++hour){
            const double t=hour*3600.;
            const double sun=glm::dot(starSystem.WeatherFrame(2,t)*city.surfaceNormal,glm::normalize(-starSystem.Position(2,t)));
            if(sun>best){best=sun;simulationTime=t;}
        }
        ActivateNavigation(NavigationPanel::Action::Go,city);
        if(!starSystem.IsRotationFollowing())starSystem.ToggleRotationFollow(simulationTime);
        prepare();
        if(!starSystem.IsRotationFollowing() || !cityView(city.name.c_str()))return false;
        if(isolate){
            starSystem.SetEarthClouds(false);
            if(!measure("  without clouds",true))return false;
            starSystem.SetEarthClouds(true);
        }
        if(flightViews){
            cockpitView=true;
            const bool east=city.name=="New York City";
            const auto variant=east?Multiplayer::MeridianHull:Multiplayer::VesperaHull;
            ToggleShip(false,true,variant);
            if(!pilot.Active() || shipVariant!=variant || pilot.grounded || cabin.walking)return false;
            pilot.inertial=true;
            pilot.velocity=glm::transpose(shipFrame)*glm::dvec3(cameraFront)*30.;
            const auto initial=pilot;
            if(!cityView(east?"  Meridian cockpit":"  Vespera cockpit"))return false;
            pilot=initial;
            cockpitView=false;
            fieldOfView=54.f;
            if(!cityView(east?"  Meridian chase":"  Vespera chase"))return false;
            LeaveAstronaut();
        }
    }

    SelectCatalogue(GalacticCores::tonId);
    EnterSelectedSystem(true);
    prepare();
    fieldOfView=55;
    if(!starSystem.IsCore() || activeSystemTarget!=GalacticCores::tonId || !measure("TON 618"))return false;

    StartGargantua();
    prepare();
    selectedTarget=-1;
    fieldOfView=55;
    const auto disk=InterstellarWorlds::Orientation();
    cameraPos=disk*glm::dvec3(0,1.44,12)*double(BlackHole::HorizonRadius());
    cameraFront=glm::normalize(glm::vec3(-cameraPos));
    cameraUp=glm::vec3(disk[1]);
    SyncCameraAngles();
    if(!measure("Gargantua"))return false;
    if(isolate){
        blackHole.SetAccretionCloudsEnabled(false);
        if(!measure("  without disk volume"))return false;
        blackHole.SetAccretionCloudsEnabled(true);
    }

    // Anchor to the sea surface so orbital motion cannot carry Miller out of view.
    const auto centre=BlackHole::PlanetPosition(simulationTime);
    const auto toward=glm::normalize(-centre);
    const auto side=glm::normalize(glm::cross(toward,glm::dvec3(0,1,0)));
    const auto radial=glm::normalize(toward*.02+side);
    cameraPos=centre+radial*(Astronomy::millerRadiusAu*1.01);
    cameraFront=glm::vec3(toward);cameraUp=glm::vec3(radial);
    fieldOfView=65;
    blackHole.SetWeather(1,0);
    ToggleLanding();
    SyncCameraAngles();
    if(!landed || landedPlanet!=0 || !measure("Miller's Planet"))return false;
    if(isolate){
        blackHole.SetWeatherCloudsEnabled(false);
        if(!measure("  without weather clouds"))return false;
        blackHole.SetWeatherCloudsEnabled(true);
        blackHole.SetOceanReflectionsEnabled(false);
        if(!measure("  without ocean reflections"))return false;
        blackHole.SetOceanReflectionsEnabled(true);
    }
    return true;
}

bool WindowManager::RunSolarPerformanceCheck(){
    if(!blackHoleReady || !starSystemReady || !opticsReady)return false;
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetSceneSwapInterval(0);
#else
    glfwSwapInterval(0);
#endif
    StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
    lensFlareStrength=0;
    const auto benchmark=[&](const char* label){
        float dt=1.f/60;
        sceneCacheValid=false;
        for(int warmup=0;warmup<6;++warmup)Update(dt);
        glFinish();
        auto ms=std::array<double,3>{};
        constexpr int frames=12;
        for(double& batch:ms){
            const auto start=std::chrono::steady_clock::now();
            for(int frame=0;frame<frames;++frame)Update(dt);
            glFinish();
            batch=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/frames;
        }
        std::sort(ms.begin(),ms.end());
        std::cout<<label<<" | "<<ms[1]<<" ms/frame | "<<1000/ms[1]<<" FPS | "
            <<blackHole.LastSubmittedStars()<<" stars submitted";
        if(inStarSystem)std::cout<<" | "<<starSystem.DrawnAsteroidMarkers()<<" belt markers";
        std::cout<<"\n";
    };
    benchmark("Solar overview paused");
    const auto cachedPaths=starSystem.OrbitPathBuilds();
    simulationPlaying=true;
    benchmark("Solar overview playing");
    trajectories=false;
    benchmark("Solar overview without orbits");
    trajectories=true;
    float dt=1.f/60;
    sceneCacheValid=false;Update(dt);
    if(cachedPaths==0 || starSystem.OrbitPathBuilds()!=cachedPaths){
        std::cerr<<"Planetary paths rebuilt during playback or F2 toggle\n";
        return false;
    }
    const auto originalHost=starSystem.Host();
    auto host=originalHost;
    host.luminositySolar*=.95;
    simulationPlaying=false;
    Update(dt);
    starSystem.SetHost(host);
    Update(dt);
    if(starSystem.OrbitPathBuilds()!=cachedPaths+1){
        std::cerr<<"Host star change failed to rebuild planetary paths\n";
        return false;
    }
    starSystem.SetHost(originalHost);
    simulationPlaying=true;
    trajectories=false;
    std::cout<<"Orbit path cache: reused through playback and F2, rebuilt after host edit\n";
    const auto earth=starSystem.Position(2,0);
    const auto sun=glm::normalize(-earth);
    const auto tangent=glm::normalize(glm::cross(glm::dvec3(0,1,0),sun));
    const auto radial=glm::normalize(sun*.25+tangent);
    starSystem.camera=earth+radial*(Astronomy::earthRadiusAu*2.2);
    cameraFront=-glm::vec3(radial);cameraUp={0,1,0};
    benchmark("Earth orbit");
    starSystem.SetEarthClouds(false);
    benchmark("Earth orbit without clouds");
    starSystem.SetEarthClouds(true);
    starSystem.camera=earth+radial*(Astronomy::earthRadiusAu+4000/Astronomy::metresPerAu);
    cameraFront=glm::vec3(glm::normalize(sun-radial*.40));cameraUp=glm::vec3(radial);
    benchmark("Earth atmosphere");
    starSystem.SetEarthClouds(false);
    benchmark("Earth atmosphere without clouds");
    starSystem.SetEarthClouds(true);
#ifdef RENDER_ENGINE_DX12
    if(NativeDX12::SetHardwareRays(true))benchmark("Earth atmosphere DXR");
    NativeDX12::SetHardwareRays(false);
#endif
    StartGargantua();scenePanel.SetVisible(false);ResizeInterface();
    simulationPlaying=true;selectedTarget=-1;trajectories=false;
    const auto diskFrame=InterstellarWorlds::Orientation();
    for(double radii:{12.,180.}){
        cameraPos=diskFrame*glm::dvec3(0,.12*radii,radii)*double(BlackHole::HorizonRadius());
        cameraFront=glm::normalize(glm::vec3(-cameraPos));cameraUp=glm::vec3(diskFrame[1]);
        benchmark(radii==12.?"Gargantua near":"Gargantua distant");
    }
    return !isClosed() && glGetError()==GL_NO_ERROR;
}

// Optional hidden-window GPU smoke checks; normal application startup never runs this.
bool WindowManager::RunRenderChecks(const std::string &directory,RenderCheck check)
{
    const bool cataloguePhotos=check==RenderCheck::Catalogue;
    if ((!cataloguePhotos && (!blackHoleReady || !starSystemReady)) || !quantumReady || !opticsReady)
        return false;
    std::filesystem::create_directories(directory);
    // Authored reference captures teleport between poses. Test actual motion
    // adaptation separately below rather than treating those jumps as flight.
    blackHole.SetAdaptiveSkyQuality(false);
    adaptiveBlackHoleQuality=false;
#ifdef RENDER_ENGINE_DX12
    NativeDX12::SetSceneSwapInterval(0);
#else
    glfwSwapInterval(0);
#endif
    // Exercise the real startup transition, including the menu's OpenGL clear-color state.
    float menuFrame=.016f;
    if(!cataloguePhotos)Update(menuFrame);
    bool success = true;
    std::set<unsigned> failedLines;
    unsigned captures=0,uiCaptures=0;
    const auto fail=[&](const std::source_location where=std::source_location::current()){
        success=false;
        if(failedLines.insert(where.line()).second)
            std::cerr<<"RENDER CHECK FAILED at "<<where.file_name()<<":"<<where.line()<<"\n";
    };
#ifdef _WIN32
    // Capture our own native controls without showing or moving a desktop
    // window. This complements the GPU-only scene captures below.
    const auto captureUi=[&](const char* name,void* target=nullptr){
        ++uiCaptures;
        const HWND native=target?static_cast<HWND>(target):glfwGetWin32Window(window);RECT rect{};GetClientRect(native,&rect);
        HDC screen=GetDC(native),dc=CreateCompatibleDC(screen);
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=rect.right;info.bmiHeader.biHeight=-rect.bottom;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        unsigned char* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(screen,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
        ReleaseDC(native,screen);
        if(!bitmap || !dc){std::cerr<<"UI capture allocation failed\n";fail();if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);return;}
        auto previous=SelectObject(dc,bitmap);UiTheme::Fill(dc,rect,UiTheme::Background);
        if(!target && !mainMenu.Visible()){
            std::vector<unsigned char> scene(static_cast<size_t>(rect.right)*rect.bottom*3);
            glReadBuffer(GL_FRONT);glPixelStorei(GL_PACK_ALIGNMENT,1);
            glReadPixels(0,0,rect.right,rect.bottom,GL_RGB,GL_UNSIGNED_BYTE,scene.data());
            for(int y=0;y<rect.bottom;++y)for(int x=0;x<rect.right;++x){
                const auto p=pixels+(static_cast<size_t>(y)*rect.right+x)*4;
                const auto source=scene.data()+(static_cast<size_t>(rect.bottom-1-y)*rect.right+x)*3;
                p[0]=source[2];p[1]=source[1];p[2]=source[0];p[3]=255;
            }
        }
        std::vector<HWND> children;
        EnumChildWindows(native,+[](HWND child,LPARAM data)->BOOL{
            if(GetWindowLongPtrW(child,GWL_STYLE)&WS_VISIBLE)reinterpret_cast<std::vector<HWND>*>(data)->push_back(child);
            return TRUE;
        },reinterpret_cast<LPARAM>(&children));
        // The capture composites the background first. Also check the real
        // Win32 stacking order so a repaint cannot hide a valid title.
        const bool home=std::string_view(name).starts_with("ui-main-menu");
        RECT titleBounds{};
        if(home){
            const auto title=GetDlgItem(native,3001),background=GetDlgItem(native,3000);
            const auto heading=std::find(children.begin(),children.end(),title);
            const auto canvas=std::find(children.begin(),children.end(),background);
            if(canvas==children.end() || heading>=canvas || UiTheme::Label(title)!=L"Render Engine" ||
               !(GetWindowLongPtrW(background,GWL_STYLE)&WS_CLIPSIBLINGS)){
                std::cerr<<name<<" missing or obscured startup title\n";fail();
            }
            GetWindowRect(title,&titleBounds);
            MapWindowPoints(nullptr,native,reinterpret_cast<POINT*>(&titleBounds),2);
        }
        std::stable_sort(children.begin(),children.end(),[](HWND a,HWND b){return (GetDlgCtrlID(a)==3000 || GetDlgCtrlID(a)==2099) && GetDlgCtrlID(b)!=3000 && GetDlgCtrlID(b)!=2099;});
        for(auto child:children){
            const int id=GetDlgCtrlID(child);
            if(id>=3010 && id<=3013 && !GetPropW(child,L"RenderEngineCardArt")){
                std::cerr<<name<<" missing preview for card "<<id<<"\n";fail();
            }
            if(GetDlgCtrlID(child)==3020){
                const auto selected=SendMessageW(child,LB_GETCURSEL,0,0);
                RECT row{},client{};GetClientRect(child,&client);
                const auto found=SendMessageW(child,LB_GETITEMRECT,selected,reinterpret_cast<LPARAM>(&row));
                if(selected==LB_ERR || found==LB_ERR || row.top<0 || row.bottom>client.bottom || row.bottom-row.top!=UiTheme::Px(child,35)){
                    std::cerr<<name<<" selected Quantum row is hidden or incorrectly sized\n";fail();
                }
            }
            RECT bounds;GetWindowRect(child,&bounds);MapWindowPoints(nullptr,native,reinterpret_cast<POINT*>(&bounds),2);
            if(bounds.left<0 || bounds.top<0 || bounds.right>rect.right || bounds.bottom>rect.bottom){std::cerr<<name<<" control clipped: "<<GetDlgCtrlID(child)<<"\n";fail();}
            const int saved=SaveDC(dc);SetViewportOrgEx(dc,bounds.left,bounds.top,nullptr);
            IntersectClipRect(dc,0,0,bounds.right-bounds.left,bounds.bottom-bounds.top);
            // Single-line edits skip WM_PRINT when the test window is hidden.
            wchar_t className[32]{};
            GetClassNameW(child,className,32);
            const bool edit=lstrcmpiW(className,L"EDIT")==0;
            SendMessageW(child,edit?WM_PRINTCLIENT:WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_ERASEBKGND|PRF_CHILDREN);
            RestoreDC(dc,saved);
        }
        if(!target && engineMenu.Visible())engineMenu.Composite(dc);
        GdiFlush();std::ofstream file(std::filesystem::path(directory)/(std::string(name)+".ppm"),std::ios::binary);
        if(home){
            RECT area{};
            IntersectRect(&area,&rect,&titleBounds);
            unsigned ink=0;
            for(int y=area.top;y<area.bottom;++y)for(int x=area.left;x<area.right;++x){
                const auto p=pixels+(static_cast<size_t>(y)*rect.right+x)*4;
                if(p[0]>150 && p[1]>150 && p[2]>150)++ink;
            }
            if(ink<80){std::cerr<<name<<" title appears blank\n";fail();}
        }
        file<<"P6\n"<<rect.right<<' '<<rect.bottom<<"\n255\n";
        for(int y=0;y<rect.bottom;++y)for(int x=0;x<rect.right;++x){const auto p=pixels+(static_cast<size_t>(y)*rect.right+x)*4;const char rgb[]={char(p[2]),char(p[1]),char(p[0])};file.write(rgb,3);}
        if(!file){std::cerr<<"UI capture save failed\n";fail();}
        SelectObject(dc,previous);DeleteObject(bitmap);DeleteDC(dc);
        std::cout<<"UI capture: "<<name<<"; controls="<<children.size()<<"\n";
    };
    const HWND inputWindow=glfwGetWin32Window(window);
    const HWND playButton=GetDlgItem(inputWindow,2107);
    // Focused scene checks don't need to repeat the launcher screenshots,
    // input probes and background catalogue search on every invocation.
    if(check==RenderCheck::UI || check==RenderCheck::All){
    captureUi("ui-main-menu");
    mainMenu.Show(AppMenu::Page::Planetorium);captureUi("ui-destinations");
    HandleInterfaceCommand(3011,BN_CLICKED);captureUi("ui-quantum-library");
    int uiWidth,uiHeight;glfwGetWindowSize(window,&uiWidth,&uiHeight);
    glfwSetWindowSize(window,997,733);
    mainMenu.Show(AppMenu::Page::Home);captureUi("ui-main-menu-compact");
    mainMenu.Show(AppMenu::Page::Planetorium);captureUi("ui-destinations-compact");
    HandleInterfaceCommand(3011,BN_CLICKED);captureUi("ui-quantum-library-compact");
    glfwSetWindowSize(window,uiWidth,uiHeight);
    mainMenu.Show(AppMenu::Page::Home);
    StartSolarSystem();
    if(visionProfile!=LensCalibration::hubbleProfile ||
        std::abs(CameraOptics::FieldOfView(visionProfile,1.f)*3600.f-162.f)>.01f ||
        fieldOfView<40.f || fieldOfView>50.f ||
        glm::length(starSystem.camera)>100 ||
        std::abs(CameraMagnification()-1)>.01f)fail();
    const float wideMagnitude=EffectiveMagnitudeLimit();
    KeyCallback(window,1020,0,GLFW_PRESS,0);
    if(std::abs(fieldOfView-CameraOptics::FieldOfView(visionProfile,lensAspect))>.00001f ||
        CameraMagnification()<900 || wideMagnitude!=EffectiveMagnitudeLimit())fail();
    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_PRESS,0);
    if(std::abs(CameraMagnification()-1)>.01f || fieldOfView<40.f)fail();
    const bool startupFocus=isFocused;
    isFocused=true;
    const int startupFrameLimit=GetFrameLimit();
    isFocused=startupFocus;
    std::cout<<"Active startup frame limit: "<<startupFrameLimit<<" FPS\n";
    if(startupFrameLimit!=120)fail();
    if(blackHole.Catalogue().Positions().size()!=Universe::StarCount || Universe::StarCount<2000000)fail();
    for(int index:{Universe::LegacyStarCount,Universe::LegacyStarCount+262143,800000,1500000,Universe::StarCount-1}){
        const int id=Universe::StarId(index);const auto p=Universe::StarPosition(index);
        if(Universe::StarIndex(id)!=index || GalacticCores::IsCore(id) || CelestialPhenomena::IsNebula(id)
            || p!=blackHole.Catalogue().Positions()[index] || !Universe::GalaxyAt(Universe::GalaxyForStar(index)).Contains(p))fail();
        if(blackHole.NearestStar(p)!=id)fail();
        if(blackHole.PickCatalogueStar(p+glm::dvec3(0,0,10),glm::vec3(0,0,-1),.00001)!=id)fail();
        StarSystem first,again;first.Generate(id,Universe::StarName(index));again.Generate(id,Universe::StarName(index));
        if(first.Planets().size()!=again.Planets().size() || first.Planets().front().seed!=again.Planets().front().seed)fail();
    }
    const auto remoteName=Universe::StarName(Universe::StarCount-1);
    const auto remoteFound=navigationCatalog.Find(remoteName,0);
    if(remoteFound.empty() || remoteFound.front().name!=remoteName || remoteFound.front().system!=Universe::StarId(Universe::StarCount-1))fail();
    std::cout<<"Procedural catalogue: "<<Universe::StarCount<<" stars; sampled galaxy bounds, stable IDs, nearest lookup, planets and name search passed\n";
    const HWND information=GetDlgItem(inputWindow,2102);
    const auto informationShown=[&](){return (GetWindowLongPtrW(information,GWL_STYLE)&WS_VISIBLE)!=0;};
    const bool initialInformation=informationShown(),initialTrajectories=trajectories;
    KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(informationShown()==initialInformation || trajectories!=initialTrajectories)fail();
    KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,0);
    if(informationShown()!=initialInformation || trajectories==initialTrajectories)fail();
    KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,0);
    HandleInterfaceCommand(1362,0);
    if(informationShown()==initialInformation || trajectories!=initialTrajectories)fail();
    HandleInterfaceCommand(1362,0);
    const bool initialPlayback=simulationPlaying;
    const auto inputFront=cameraFront,inputUp=cameraUp;
    for(int click=0;click<2;++click){
        SetFocus(playButton);SendMessageW(playButton,BM_CLICK,0,0);
        if(GetFocus()!=inputWindow || !isFocused || simulationPlaying!=(click==0?!initialPlayback:initialPlayback)){
            std::cerr<<"Play/pause click did not restore viewport input\n";fail();
        }
        SetMouseCaptured(false);
        const auto beforeLook=cameraFront;
        MouseButtonCallback(window,GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS,0);
        MouseCallback(window,100,100);MouseCallback(window,120,100);
        if(cameraFront==beforeLook){std::cerr<<"Mouse look stopped after Play/pause\n";fail();}
        SetMouseCaptured(false);
    }
    cameraFront=inputFront;cameraUp=inputUp;
    std::cout<<"Input checks: Shift+F2 information, F2 orbits, menu action and Play/pause mouse look\n";
    for(int profile=0;profile<LensCalibration::profileCount;++profile){
        ApplyVisionProfile(profile);SetMouseCaptured(false);zoomDragging=true;
        const bool fixed=LensCalibration::IsInstrument(profile);
        const float initialLimit=EffectiveMagnitudeLimit();
        MouseCallback(window,100,100);MouseCallback(window,100,-10000);
        const double expected=LensCalibration::IsSpaceTelescope(profile)
            ?CameraZoom::Magnification(LensCalibration::NavigationFieldOfView(profile,lensAspect),CameraOptics::FieldOfView(profile,lensAspect))
            :CameraZoom::Maximum;
        if(std::abs(CameraMagnification()-expected)>1e-3 ||
            std::abs(EffectiveMagnitudeLimit()-(fixed?initialLimit:13.50515f))>.001f || limitingMagnitude!=7)fail();
        zoomDragging=false;MouseButtonCallback(window,GLFW_MOUSE_BUTTON_MIDDLE,GLFW_PRESS,0);
        if(std::abs(CameraMagnification()-1)>1e-5 || EffectiveMagnitudeLimit()!=initialLimit)fail();
    }
    ApplyVisionProfile(0);SyncCameraMagnitude();speedToastUntil=0;
    std::cout<<"Zoom checks: space telescopes reach their native fields; all lenses reset and keep instrument magnitude fixed\n";
    const auto finderCamera=starSystem.camera;const double finderTime=simulationTime;
    navigationPanel.Toggle(NavigationPanel::Mode::Finder,false);navigationPanel.SetQuery("Earth");navigationPanel.Refresh();
    captureUi("ui-object-finder",navigationPanel.NativeHandle());
    const auto foundEarth=navigationCatalog.Find("Earth",simulationTime);
    if(foundEarth.empty())fail();else {
        ListView_SetItemState(GetDlgItem(static_cast<HWND>(navigationPanel.NativeHandle()),5),0,LVIS_SELECTED,LVIS_SELECTED);
        if(!navigationSelectionValid || navigationSelection.name!="Earth" || starSystem.Selected()!=2){std::cerr<<"Click selection did not reach the selected object\n";fail();}
        if(GetDlgItem(static_cast<HWND>(navigationPanel.NativeHandle()),7)){std::cerr<<"Redundant Select button remains\n";fail();}
    }
    if(starSystem.camera!=finderCamera || simulationTime!=finderTime){std::cerr<<"Object selection moved the camera\n";fail();}
    navigationScope=navigationCatalog.Object(-2,2,simulationTime);
    navigationPanel.Toggle(NavigationPanel::Mode::Overview,false);captureUi("ui-earth-satellites",navigationPanel.NativeHandle());
    ActivateNavigation(NavigationPanel::Action::Back,{});navigationPanel.Refresh();captureUi("ui-solar-hierarchy",navigationPanel.NativeHandle());
    navigationScope=navigationCatalog.Object(-2,4,simulationTime);navigationPanel.Refresh();captureUi("ui-jupiter-satellites",navigationPanel.NativeHandle());
    KeyCallback(window,GLFW_KEY_F3,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(navigationPanel.CurrentMode()!=NavigationPanel::Mode::Nearby || !navigationPanel.Searching())fail();
    navigationPanel.SetQuery("20");navigationPanel.Refresh();
    if(!navigationPanel.Searching())fail();
    const auto searchDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(30);
    int searchFrames=0;
    while(navigationPanel.Searching() && std::chrono::steady_clock::now()<searchDeadline){
        float searchStep=.016f;
        Update(searchStep);
        ++searchFrames;
    }
    if(!searchFrames || navigationPanel.Searching() ||
       ListView_GetItemCount(GetDlgItem(static_cast<HWND>(navigationPanel.NativeHandle()),5))<=0)fail();
    std::cout<<"Shift+F3 background search and replacement completed in "<<searchFrames<<" frames\n";
    captureUi("ui-nearby-systems",navigationPanel.NativeHandle());
    navigationPanel.Hide();navigationSelectionValid=false;mainMenu.Show(AppMenu::Page::Home);
    if(check==RenderCheck::UI){
        const auto menuX=[&](const wchar_t* label,int width,int dpi){
            const auto& tabs=engineMenu.root.items;
            const int span=std::min(width,MulDiv(666,dpi,96));
            for(int i=0;i<int(tabs.size());++i)
                if(tabs[i].text==label)return (width-span)/2+span*(2*i+1)/(2*int(tabs.size()));
            fail();return 0;
        };
        OpenMainMenu();
        RECT windowedBounds{};
        GetWindowRect(inputWindow,&windowedBounds);
        MONITORINFO monitor{sizeof(MONITORINFO)};
        const bool haveMonitor=GetMonitorInfoW(MonitorFromWindow(inputWindow,MONITOR_DEFAULTTONEAREST),&monitor);
        const auto sendFullscreenKey=[](HWND target){
            const auto scan=static_cast<LPARAM>(MapVirtualKeyW(VK_F11,MAPVK_VK_TO_VSC))<<16;
            SendMessageW(target,WM_KEYDOWN,VK_F11,scan|1);
            SendMessageW(target,WM_KEYUP,VK_F11,scan|1|(3LL<<30));
        };
        sendFullscreenKey(GetDlgItem(inputWindow,3010));
        RECT fullscreenBounds{};
        GetWindowRect(inputWindow,&fullscreenBounds);
        if(!haveMonitor || !EqualRect(&fullscreenBounds,&monitor.rcMonitor) || GetMenu(inputWindow))fail();
        StartSolarSystem();
        if(GetMenu(inputWindow))fail();
        sendFullscreenKey(inputWindow);
        RECT restoredBounds{};
        GetWindowRect(inputWindow,&restoredBounds);
        if(!EqualRect(&restoredBounds,&windowedBounds) || GetMenu(inputWindow)!=nullptr)fail();
        std::cout<<"Fullscreen check: F11 from launcher control and viewport, monitor bounds, and restored menu and placement\n";
        const bool startsHidden=!scenePanel.IsBrowserVisible();
        KeyCallback(window,GLFW_KEY_F4,0,GLFW_PRESS,GLFW_MOD_CONTROL);
        const bool opens=scenePanel.IsBrowserVisible() && !scenePanel.IsCurrentSystemBrowser();
        float dt=.016f;Update(dt);captureUi("ui-star-browser-and-clock");
        const auto orbitCamera=starSystem.camera;
        const auto generatedChecked=[&]{return engineMenu.Checked(HideGeneratedCommand);};
        const auto browserCount=[&]{return SendDlgItemMessageW(inputWindow,2101,LB_GETCOUNT,0,0);};
        const auto rows=browserCount();
        const auto savedLimit=limitingMagnitude;
        SetMagnitudeLimit(15.f);
        const auto point=blackHole.Catalogue().Position(0);
        const auto pick=[&]{return blackHole.PickCatalogueStar(point+glm::dvec3(0,0,10),glm::vec3(0,0,-1),.00001);};
        if(generatedChecked() || pick()!=Universe::StarId(0))fail();
        SelectCatalogue(Universe::StarId(0));
        SendMessageW(inputWindow,WM_COMMAND,HideGeneratedCommand,0);
        Update(dt);
        if(!generatedChecked() || pendingSystemTarget!=-2 || starSystem.camera!=orbitCamera ||
            blackHole.LastSubmittedStars()!=0 || pick()==Universe::StarId(0) || browserCount()!=9 ||
            !navigationCatalog.Find(remoteName,0).empty() || !navigationCatalog.Find("Field galaxy",0).empty() ||
            navigationCatalog.Find("Andromeda",0).empty())fail();
        SendMessageW(inputWindow,WM_COMMAND,HideGeneratedCommand,0);
        Update(dt);
        if(generatedChecked() || browserCount()!=rows || blackHole.LastSubmittedStars()==0 ||
            pick()!=Universe::StarId(0) || navigationCatalog.Find(remoteName,0).empty() ||
            limitingMagnitude!=15.f || starSystem.camera!=orbitCamera)fail();
        SetMagnitudeLimit(savedLimit);
        std::cout<<"Generated visibility: menu, draw submissions, selection, picking, browser and finder checked\n";
        const auto moveAboveEarth=[&](double longitude) {
            const double angle=glm::radians(longitude);
            const auto radial=starSystem.WeatherFrame(2,simulationTime)*
                glm::dvec3(std::cos(angle),0,-std::sin(angle));
            starSystem.camera=starSystem.Position(2,simulationTime)+radial*(2*Astronomy::earthRadiusAu);
        };
        moveAboveEarth(-75);
        if(starSystem.LocalCalendar(simulationTime)!="2000/01/01 07:00:00")fail();
        simulationTime=58.5*Astronomy::secondsPerDay;
        moveAboveEarth(0);
        if(starSystem.LocalCalendar(simulationTime)!="2000/02/29 00:00:00")fail();
        simulationTime+=1;
        moveAboveEarth(90);
        RefreshPanel();
        UpdateTitle();
        const auto hwnd=glfwGetWin32Window(window);
        if(UiTheme::Label(GetDlgItem(hwnd,2108)).find(L"LOCAL 2000/02/29 06:00:01")==std::wstring::npos ||
            UiTheme::Label(hwnd).find(L"Local 2000/02/29 06:00:01")==std::wstring::npos)fail();
        captureUi("ui-earth-local-calendar");
        starSystem.camera=orbitCamera;
        starSystem.SelectPlanet(3);
        const auto mars=starSystem.LocalCalendar(Astronomy::secondsPerDay);
        if(!mars.starts_with("2000/01/02 11:") || mars.size()!=19)fail();
        starSystem.SelectPlanet(4);
        if(!starSystem.LocalCalendar(simulationTime).empty())fail();
        simulationTime=0;
        starSystem.SelectPlanet(-1);
        std::cout<<"Local calendars: Earth longitude and leap day, Mars solar day, and gas giant fallback checked\n";
        KeyCallback(window,GLFW_KEY_F4,0,GLFW_PRESS,GLFW_MOD_CONTROL);
        const bool closes=!scenePanel.IsBrowserVisible();
        std::cout<<"Ctrl+F4 browser: starts hidden="<<startsHidden<<"; opens="<<opens<<"; closes="<<closes<<"\n";
        if(!startsHidden || !opens || !closes)fail();
        const bool before=simulationPlaying;HandleInterfaceCommand(2107,BN_CLICKED);
        if(simulationPlaying==before)fail();HandleInterfaceCommand(2107,BN_CLICKED);
        // Exercise the guest's real menu and frame loop. Require a fresh host
        // clock and lamp update for each set of local preferences.
        Multiplayer::Session host;
        Multiplayer::Pose remote{};
        remote.mode=Multiplayer::Pose::Camera;
        remote.position=starSystem.camera;
        const auto command=[&](int id){SendMessageW(inputWindow,WM_COMMAND,id,0);};
        const auto checked=[&](int id){
            return engineMenu.Checked(id);
        };
        const auto receive=[&](double seconds){
            int rate=0;bool playing=false;
            for(int i=0;i<100;++i){
                host.Tick(remote,seconds,rate,playing);
                Update(dt);
                const auto peers=session.Visitors();
                if(simulationTime>=seconds && simulationTime<seconds+1 && peers.size()==1 &&
                   peers.front().pose.candela==remote.candela)return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return false;
        };
        if(!checked(1302) || !checked(1310) || !checked(1341) || !checked(PresetCommand+1))fail();
        {
            const bool persist=saveAppearance;
            saveAppearance=false;
            for(int i=0;i<CameraOptics::EffectCount;++i){
                const int key=PostCommand+1+i;
                const auto effect=CameraOptics::Effect(i);
                if(!postProcessing.Has(effect) || !checked(key))fail();
                command(key);
                if(postProcessing.Has(effect) || checked(key) || sceneCacheValid)fail();
                command(key);
            }
            command(PostCommand+2);
            command(PostCommand);
            if(checked(PostCommand) || postProcessing.Has(CameraOptics::Bloom))fail();
            command(PostCommand);
            if(checked(PostCommand+2) || !postProcessing.Has(CameraOptics::Bloom))fail();
            command(PostCommand+2);
            const bool scattering=astronaut.skinScattering;
            if(checked(SkinScatteringCommand)!=scattering)fail();
            for(bool enabled:{!scattering,scattering}){
                sceneCacheValid=true;
                appearance.dirty=false;
                command(SkinScatteringCommand);
                if(astronaut.skinScattering!=enabled || checked(SkinScatteringCommand)!=enabled ||
                   sceneCacheValid || !appearance.dirty)fail();
            }
            saveAppearance=persist;
            std::cout<<"Five post-processing toggles, master preference restore and skin scattering checked\n";
        }
        for(int level:{3,2,0,1}){
            command(PresetCommand+level);
            if(performancePreset!=level || !checked(PresetCommand+level) || sceneCacheValid ||
               !checked(ShadowCommand+std::min(level,2)) || frameLimit!=120 || renderPercent!=0)fail();
            Update(dt);
        }
        {
            const int dpi=GetDpiForWindow(inputWindow);
            int w,h,selected=0;
            glfwGetWindowSize(window,&w,&h);
            engineMenu.Resize(w,h,dpi);
            engineMenu.Move(menuX(L"Settings",w,dpi),0);
            engineMenu.Advance(.25f);
            if(!engineMenu.Click(selected) || !engineMenu.Open())fail();
            engineMenu.Key(GLFW_KEY_DOWN,selected);
            engineMenu.Key(GLFW_KEY_ENTER,selected);
            engineMenu.Key(GLFW_KEY_DOWN,selected);
            engineMenu.Key(GLFW_KEY_DOWN,selected);
            for(int key:{GLFW_KEY_END,GLFW_KEY_LEFT,GLFW_KEY_HOME,GLFW_KEY_RIGHT,GLFW_KEY_HOME}){
                selected=0;
                engineMenu.Key(key,selected);
                if(selected!=ResolutionCommand){fail();break;}
                command(selected);
                const int expected=key==GLFW_KEY_END?100:key==GLFW_KEY_LEFT?99:key==GLFW_KEY_RIGHT?1:0;
                Update(dt);
                if(renderPercent!=expected || std::abs(renderedSceneScale-(expected?expected*.01f:1.f))>.0001f ||
                   glGetError()!=GL_NO_ERROR)fail();
            }
            command(GraphCommand);
            for(int i=0;i<18;++i)Update(dt);
            if(!checked(GraphCommand) || !performanceGraph.visible)fail();
            captureUi("ui-performance");
            // Exercise the visible path to the effects as well as the commands.
            for(int key:{GLFW_KEY_DOWN,GLFW_KEY_DOWN,GLFW_KEY_RIGHT,GLFW_KEY_DOWN})
                engineMenu.Key(key,selected);
            engineMenu.Advance(.25f);
            captureUi("ui-post-processing");
            selected=0;
            engineMenu.Key(GLFW_KEY_ENTER,selected);
            if(selected!=PostCommand)fail();
            engineMenu.Reset();
            captureUi("ui-performance-graph");
            command(GraphCommand);
            if(checked(GraphCommand) || performanceGraph.visible)fail();
        }
        if(!checked(ShadowCommand+1))fail();
        for(int level:{0,2,1}){
            command(ShadowCommand+level);
            if(shadowQuality!=ShadowQuality(level) || sceneCacheValid)fail();
            for(int i=0;i<3;++i)if(checked(ShadowCommand+i)!=(i==level))fail();
            Update(dt);
        }
        std::cout<<"Low, Medium and High shadow choices and paused refresh checked\n";
        const bool previousFocus=isFocused,previousIdle=idleFrame;
        isFocused=true;
        idleFrame=false;
        command(UnlimitedFpsCommand);
        if(GetFrameLimit()!=0 || !checked(UnlimitedFpsCommand) || checked(1300) || checked(1301) || checked(1302))fail();
        idleFrame=true;
        if(GetFrameLimit()!=30)fail();
        idleFrame=false;
        isFocused=false;
        if(GetFrameLimit()!=30)fail();
        isFocused=true;
        if(GetFrameLimit()!=0)fail();
        command(1302);
        if(GetFrameLimit()!=120 || !checked(1302) || checked(UnlimitedFpsCommand))fail();
        isFocused=previousFocus;
        idleFrame=previousIdle;
        std::cout<<"Unlimited FPS, background throttling and fixed cap restoration checked\n";
        command(1311);command(1342);command(1201);command(1105);command(WeatherMenuCommand);
        if(!host.Host(0,false,true))fail();
        else{
            command(1455);
            if(!addressDialog)return false;
            SetDlgItemTextW(addressDialog,IDC_JOIN_ADDRESS,L"127.0.0.1:65536");
            SendMessageW(addressDialog,WM_COMMAND,IDOK,0);
            if(!addressDialog || session.Active())return false;
            SetDlgItemTextA(addressDialog,IDC_JOIN_ADDRESS,host.LocalAddresses().front().c_str());
            SetFocus(GetDlgItem(addressDialog,IDOK));
            captureUi("ui-join-by-ip",addressDialog);
            SendMessageW(addressDialog,WM_COMMAND,IDOK,0);
            if(addressDialog || !session.Client())return false;
            remote.candela=1600;
            if(!receive(42) || flashlightEnabled || frameLimit!=120 || blackHoleResolution!=.75f ||
                blackHole.RayBudget()!=256 || hdrMode || exposureEv!=4 || weatherEnabled ||
                !checked(1302) || !checked(1311) || !checked(1342))fail();
            command(2107);command(GLFW_KEY_PERIOD);
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(!simulationPlaying || timeRateIndex!=0 || IsWindowEnabled(playButton))fail();
            command(1303);command(1340);command(1200);command(1102);command(WeatherMenuCommand);
            remote.candela=0;
            if(!receive(84) || frameLimit!=30 || blackHoleResolution!=.5f || blackHole.RayBudget()!=96 ||
                !hdrMode || exposureEv!=-2 || !weatherEnabled || !checked(1300) || !checked(1310) ||
                !checked(1340) || checked(1302) || checked(1311) || checked(1342))fail();
            command(1445);
            if(session.Active() || !IsWindowEnabled(playButton) || frameLimit!=30 || blackHole.RayBudget()!=96 || exposureEv!=-2)fail();
            std::cout<<"Multiplayer graphics: guest preferences checked on join, live updates and disconnect\n";
        }
        // Enter on foot from a paused world at a rate above the live cap.
        StartSolarSystem();
#ifdef RENDER_ENGINE_DX12
        // The controls stay at native size. Leave enough CPU time for the
        // loopback guest while WARP draws the Mars landscape behind them.
        if(NativeDX12::UsingSoftwareRasterizer())renderPercent=15;
#endif
        starSystem.SelectPlanet(3);
        const auto marsCenter=starSystem.Position(3,simulationTime);
        starSystem.camera=marsCenter+glm::normalize(-marsCenter)*.00003;
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        timeRateIndex=WorldClock::soloLimit;
        ToggleAstronaut();
        const auto checkRunning=[&]{
            if(!simulationPlaying || IsWindowEnabled(playButton) || WorldClock::rates[timeRateIndex]!=1000.)fail();
            command(2107);command(GLFW_KEY_SPACE);
            if(!simulationPlaying)fail();
            command(GLFW_KEY_COMMA);
            if(WorldClock::rates[timeRateIndex]!=60.)fail();
            command(GLFW_KEY_PERIOD);command(GLFW_KEY_PERIOD);
            const double start=simulationTime;
            Update(dt);
            if(!simulationPlaying || std::abs(simulationTime-start-1000.*dt)>1e-5)fail();
        };
        if(!astronaut.active)fail();
        command(ShadowCommand+2);
        checkRunning();
        LeaveAstronaut();
        command(ShadowCommand+1);
        command(2107);command(GLFW_KEY_PERIOD);
        if(simulationPlaying || !IsWindowEnabled(playButton) || WorldClock::rates[timeRateIndex]<=1000.)fail();
        Multiplayer::Session guest;
        if(!session.Host(0,false,true) || !guest.Join("127.0.0.1",session.BoundPort()))fail();
        else{
            RefreshServerMenu();
            command(1454);
            if(!addressDialog)return false;
            const auto port=std::to_wstring(session.BoundPort());
            if(UiTheme::Label(GetDlgItem(addressDialog,IDC_LAN_ADDRESSES))!=L"127.0.0.1:"+port ||
               !IsWindowEnabled(GetDlgItem(addressDialog,IDC_COPY_LAN)) ||
               IsWindowEnabled(GetDlgItem(addressDialog,IDC_COPY_PUBLIC)) || publicLookup.valid())fail();
            // Simulate a translated port without contacting a router or ipify.
            std::promise<std::vector<Multiplayer::Forward>> mappings;
            routerLookup=mappings.get_future();
            mappings.set_value({{session.BoundPort(),41000}});
            SendMessageW(addressDialog,WM_TIMER,2,0);
            if(invitePort!=41000 || !IsWindowEnabled(GetDlgItem(addressDialog,IDC_USE_FORWARD)) ||
               UiTheme::Label(GetDlgItem(addressDialog,IDC_LAN_ADDRESSES))!=L"127.0.0.1:"+port)fail();
            std::promise<std::string> reply;
            publicLookup=reply.get_future();
            reply.set_value("203.0.113.7:"+std::to_string(invitePort));
            SendMessageW(addressDialog,WM_TIMER,1,0);
            if(UiTheme::Label(GetDlgItem(addressDialog,IDC_PUBLIC_ADDRESS))!=L"203.0.113.7:41000" ||
               !IsWindowEnabled(GetDlgItem(addressDialog,IDC_COPY_PUBLIC)))fail();
            captureUi("ui-server-addresses",addressDialog);
            // Write only to a private, inactive console buffer, never to the user's terminal.
            const HANDLE buffer=CreateConsoleScreenBuffer(GENERIC_READ|GENERIC_WRITE,0,nullptr,CONSOLE_TEXTMODE_BUFFER,nullptr);
            if(buffer!=INVALID_HANDLE_VALUE){
                nextConsoleTime=0;
                UpdateConsole(buffer);
                CONSOLE_SCREEN_BUFFER_INFO info{};
                if(!GetConsoleScreenBufferInfo(buffer,&info))fail();
                const int row=info.dwCursorPosition.Y-4;
                nextConsoleTime=0;
                UpdateConsole(buffer);
                if(row<0 || !GetConsoleScreenBufferInfo(buffer,&info) ||
                   info.dwCursorPosition.Y!=row+4)fail();
                for(int i=0;i<4;++i){
                    char text[81]{};
                    DWORD length=0;
                    if(!ReadConsoleOutputCharacterA(buffer,text,80,{0,SHORT(row+i)},&length) ||
                       !std::string_view(text,length).starts_with(i==0?"Player position":i==1?"Server  Host":i==2?"Internet  203.0.113.7:41000":"Ping  0 ms  [1]"))fail();
                }
                std::cout<<"Console position, server and host ping checked in private buffer\n";
            }
            double seconds=0;int rate=0;bool playing=false;
            for(int i=0;i<150 && (!session.Connected() || session.PingMs(guest.Self())<0);++i){
                guest.Tick({},seconds,rate,playing);
                // Exercise the UI's connection transition, then poll the
                // round trip without timing a full scene render per packet.
                if(!session.Connected())Update(dt);
                else session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            const int ping=session.PingMs(guest.Self());
            if(!session.Connected() || ping<0)fail();
            if(buffer!=INVALID_HANDLE_VALUE){
                nextConsoleTime=0;
                UpdateConsole(buffer);
                CONSOLE_SCREEN_BUFFER_INFO info{};
                char text[81]{};
                DWORD length=0;
                if(!GetConsoleScreenBufferInfo(buffer,&info) ||
                   !ReadConsoleOutputCharacterA(buffer,text,80,{0,SHORT(info.dwCursorPosition.Y-1)},&length) ||
                   !std::string_view(text,length).starts_with("Ping  "+std::to_string(ping)+" ms  [2]"))fail();
                CloseHandle(buffer);
                console={};
            }
            SendMessageW(addressDialog,WM_CLOSE,0,0);
            if(addressDialog || !session.Connected())fail();
            std::cout<<"Server addresses: host panel, pasted endpoint, custom port and modeless join checked\n";
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            checkRunning();
            const double menuStart=simulationTime;
            int menuWidth=0,menuHeight=0,selected=0;
            glfwGetWindowSize(window,&menuWidth,&menuHeight);
            const int dpi=GetDpiForWindow(inputWindow);
            const int multiplayerX=menuX(L"Multiplayer",menuWidth,dpi);
            engineMenu.Resize(menuWidth,menuHeight,dpi);
            engineMenu.Move(multiplayerX,0);
            engineMenu.Advance(.09f);
            if(engineMenu.Reveal()<=0 || engineMenu.Reveal()>=1)fail();
            engineMenu.Advance(.1f);
            if(!engineMenu.Click(selected) || !engineMenu.Open() || !engineMenu.Layer() || GetMenu(inputWindow))fail();
            if(playerMenu->items.front().sub!=serverMenu)fail();
            engineMenu.Key(GLFW_KEY_DOWN,selected);
            engineMenu.Key(GLFW_KEY_ENTER,selected);
            engineMenu.Key(GLFW_KEY_DOWN,selected);
            Update(dt);
            if(simulationTime<=menuStart || !session.Connected() || !engineMenu.Open())fail();
            captureUi("ui-server-controls");
            engineMenu.Key(GLFW_KEY_ENTER,selected);
            if(selected!=1454 || engineMenu.Open())fail();
            engineMenu.Move(10,menuHeight-5);
            engineMenu.Advance(.6f);
            if(engineMenu.Visible())fail();
            std::cout<<"Top menu frame, slide, live host clock and server controls checked\n";
            OpenMainMenu();
            const double start=simulationTime;
            Update(dt);
            StartSolarSystem();
            if(!simulationPlaying || std::abs(simulationTime-start-1000.*dt)>1e-5)fail();
            guest.Leave();Update(dt);
            if(session.Connected() || !IsWindowEnabled(playButton))fail();
            command(2107);
            if(simulationPlaying)fail();
            session.Leave();
            RefreshServerMenu();
            if(playerMenu->items.front().id!=1440 || playerMenu->items.front().sub)fail();
            std::cout<<"World clock: astronaut, hidden guest, host menu, 1000x cap and solo controls checked\n";
            StartSolarSystem();
            simulationPlaying=false;
            ActivateNavigation(NavigationPanel::Action::Select,navigationCatalog.Object(-2,2,simulationTime));
            const auto departure=starSystem.camera;
            KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
            if(!flight.active || !flight.switched || starSystem.camera!=departure)fail();
            AdvanceSystemFlight(.016);
            if(starSystem.camera==departure)fail();
            for(int i=0;i<700 && flight.active;++i)AdvanceSystemFlight(.016);
            if(flight.active || std::abs(glm::length(starSystem.camera-starSystem.Position(2,simulationTime))/
                Astronomy::earthRadiusAu-5)>.001)fail();
            std::cout<<"G local flight: continuous launch, same-system handoff and Earth arrival checked\n";
        }
        std::cout<<"UI checks "<<(success?"PASSED":"FAILED")<<": "<<uiCaptures<<" captures; "<<failedLines.size()<<" assertion locations failed\n";
        return success;
    }
    }else if(!cataloguePhotos)StartSolarSystem();
#endif
    const auto capture = [&](const char *name,bool keepToast=false,const std::function<void()>& renderOverride={},bool allowDark=false) {
        ++captures;
        std::cout<<"[Capture] "<<name<<"\n";
        if(!keepToast)speedToastUntil = 0;
        float dt = .016f;
        const auto renderStart=std::chrono::steady_clock::now();
        if(renderOverride)renderOverride();else Update(dt);
        glFinish();
        if(check==RenderCheck::Galaxy)std::cout<<"Galaxy frame including bake/readiness: "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-renderStart).count()<<" ms\n";
        if(selectedTarget==9 && showBlackHole){
            const auto relative=blackHole.ObservedSpacecraftPosition(cameraPos,simulationTime)-cameraPos;
            std::cout<<"Craft distance="<<glm::length(relative)*Astronomy::metresPerAu
                <<" m; aim="<<glm::dot(glm::normalize(relative),glm::dvec3(cameraFront))
                <<"; age="<<blackHole.SpacecraftLightAge(cameraPos,simulationTime)<<" s\n";
        }
        const auto error = glGetError();
        if (error != GL_NO_ERROR)
        {
            std::cerr << name << " GL error " << error << "\n";
            fail();
        }
        int width, height, logicalWidth, logicalHeight;
        glfwGetFramebufferSize(window, &width, &height);
        glfwGetWindowSize(window, &logicalWidth, &logicalHeight);
        width -= scenePanel.Width() * width / logicalWidth;
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
        glReadBuffer(GL_FRONT);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        const auto readError=glGetError();
        if(readError!=GL_NO_ERROR){std::cerr<<name<<" readback error "<<readError<<"\n";fail();}
        std::ofstream image(std::filesystem::path(directory) / (std::string(name) + ".ppm"), std::ios::binary);
        image << "P6\n" << width << " " << height << "\n255\n";
        for (int y = height - 1; y >= 0; --y)
            image.write(reinterpret_cast<const char *>(pixels.data() + static_cast<size_t>(y) * width * 3),
                        static_cast<std::streamsize>(width) * 3);
        image.flush();
        if(!image){std::cerr<<"Could not save capture "<<name<<"\n";fail();}
        size_t lit = 0;
        for (size_t i = 0; i < pixels.size(); i += 3)
            if (pixels[i] > 20 || pixels[i + 1] > 20 || pixels[i + 2] > 20)
                ++lit;
        std::cout << name << ": " << width << "x" << height << ", lit=" << lit << ", GL=" << error << "\n";
        if (lit < 10 && !allowDark)
            fail();
        return pixels;
    };
    if(check==RenderCheck::Aurora){
        StartSolarSystem();
        if(weatherInternetAllowed || auroraLive.Pending() || earthWeatherLive.Pending())return false;
        KeyCallback(window,GLFW_KEY_SLASH,0,GLFW_PRESS,0);
        for(char c:std::string("/weather Live"))AppendChat(c);
        KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
        if(typingChat || !liveWeather || earthWeatherLive.Pending() || hasWeatherReading ||
            !SubmitWeatherCommand("/weather Randomized") || liveWeather)return false;
        HandleInterfaceCommand(WeatherModeCommand+1,0);
        if(!liveWeather || earthWeatherLive.Pending())return false;
        HandleInterfaceCommand(WeatherModeCommand,0);
        if(liveWeather || !SubmitWeatherCommand("/WeAtHeR AuRoRa LiVe") || auroraMode!=AuroraMode::Live ||
            auroraLive.Pending() || starSystem.WeatherState(2,0).auroraAxis.w!=0)return false;
        if(!SubmitWeatherCommand("/weather aurora randomized") || auroraMode!=AuroraMode::Randomized ||
            SubmitWeatherCommand("/weather rain") || !SubmitWeatherCommand("/weather aurora half extra") ||
            auroraMode!=AuroraMode::Randomized)return false;
        HandleInterfaceCommand(AuroraCommand+int(AuroraMode::Half),0);
        if(auroraMode!=AuroraMode::Half || starSystem.WeatherState(2,0).auroraScale.x!=.5f)return false;
        if(!SubmitWeatherCommand("/weather aurora off") || auroraMode!=AuroraMode::Off ||
            !SubmitWeatherCommand("/weather aurora full") || auroraMode!=AuroraMode::Full)return false;
        std::cout<<"Weather and aurora controls: solo input, menus, invalid commands, offline Live passed\n";
        scenePanel.SetVisible(false);ResizeInterface();ApplyVisionProfile(0);
        simulationPlaying=false;trajectories=false;lensFlareStrength=0;hdrMode=true;
        optics.SetAutoExposure(false);
        starSystem.ClearSelection();
        starSystem.SetEarthClouds(false);
        std::vector<unsigned char> firstCurtain;
        // Measure the aurora alone. Stars, surface detail and the planet's spin
        // can all change between frames even with a body-fixed observer.
        const auto emission=[&](const std::string& name,int dominantChannel){
            starSystem.SetAuroraMode(AuroraMode::Off);sceneCacheValid=false;
            const auto off=capture((name+"-off").c_str(),false,{},true);
            starSystem.SetAuroraMode(AuroraMode::Full);sceneCacheValid=false;
            auto on=capture(name.c_str());
            std::vector<unsigned char> signal(on.size()/3);
            if(off.size()!=on.size()){fail();return signal;}
            size_t lit=0,coloured=0;
            for(size_t p=0;p<on.size();p+=3){
                const int rgb[]{on[p]-off[p],on[p+1]-off[p+1],on[p+2]-off[p+2]};
                signal[p/3]=static_cast<unsigned char>(std::max({0,rgb[0],rgb[1],rgb[2]}));
                lit+=signal[p/3]>5;
                const int c=rgb[dominantChannel];
                coloured+=c>5 && c>rgb[(dominantChannel+1)%3] && c>rgb[(dominantChannel+2)%3];
            }
            std::cout<<name<<" emitting pixels="<<lit<<", "<<"RGB"[dominantChannel]<<"-dominant="<<coloured<<"\n";
            if(lit<signal.size()/2000 || coloured<40)fail();
            if(name=="earth-aurora-curtains"){
                starSystem.SetAuroraMode(AuroraMode::Half);sceneCacheValid=false;
                const auto half=capture("earth-aurora-half");
                starSystem.SetAuroraMode(AuroraMode::Full);sceneCacheValid=false;
                if(half.size()!=on.size()){fail();return signal;}
                double fullLight=0,halfLight=0;
                for(size_t i=0;i<on.size();++i){
                    fullLight+=std::max(0,on[i]-off[i]);
                    halfLight+=std::max(0,half[i]-off[i]);
                }
                // The displayed image is tone mapped, so the measured signal
                // should be dimmer but need not be exactly half.
                if(!(halfLight>.20*fullLight && halfLight<.97*fullLight))fail();
                std::cout<<"Half versus Full display signal: "<<halfLight/std::max(1.,fullLight)<<"\n";
                firstCurtain=std::move(on);
            }
            return signal;
        };
        for(int body:{2,4,5,6,7}){
            simulationTime=0;
            const auto frame=starSystem.WeatherFrame(body,0);
            const auto center=starSystem.Position(body,0);
            const auto sun=glm::transpose(frame)*glm::normalize(-center);
            const auto axis=starSystem.WeatherState(body,0).auroraAxis;
            if(axis.w<=0 || glm::length(glm::dvec3(axis))<.99){fail();continue;}
            auto pole=glm::normalize(glm::dvec3(axis));
            if(glm::dot(pole,sun)>0)pole=-pole;
            const auto midnight=glm::normalize(pole*glm::dot(pole,sun)-sun);
            const auto radial=[&](double degrees){
                const double a=glm::radians(degrees);
                return pole*std::cos(a)+midnight*std::sin(a);
            };
            const auto* giant=GiantAtmosphere::SolarProfile(true,body);
            const double radius=giant?giant->RadiusAu():Astronomy::earthRadiusAu;
            const auto view=frame*radial(23);
            starSystem.camera=center+view*(2.5*radius);
            cameraFront=glm::vec3(-view);cameraUp=glm::vec3(frame*pole);
            fieldOfView=53;exposureEv=0;
            if(giant){
                constexpr const char* names[]{"jupiter","saturn","uranus","neptune"};
                emission(std::string(names[body-GiantAtmosphere::firstSolarGiant])+"-aurora-polar-orbit",
                    giant==&GiantAtmosphere::saturn?0:2);
                if(giant==&GiantAtmosphere::jupiter){
                    const auto observer=radial(16)*1.7;
                    starSystem.camera=center+frame*observer*radius;
                    cameraFront=glm::vec3(frame*glm::normalize(pole-observer));
                    cameraUp=glm::vec3(frame*pole);
                    fieldOfView=47;sceneCacheValid=false;
                    capture("jupiter-aurora-close");
                }
                continue;
            }
            emission("earth-aurora-polar-orbit",1);
            const auto lookPoleward=[&](double time,double colatitude,double heightKm,double elevation,float fov){
                simulationTime=time;
                const auto up=radial(colatitude);
                const auto tangent=glm::normalize(pole-up*glm::dot(up,pole));
                const auto rotation=starSystem.WeatherFrame(body,time);
                const double pitchAngle=glm::radians(elevation);
                starSystem.camera=starSystem.Position(body,time)+rotation*up*(radius+heightKm/GiantAtmosphere::kmPerAu);
                cameraUp=glm::vec3(rotation*up);
                cameraFront=glm::vec3(rotation*(tangent*std::cos(pitchAngle)+up*std::sin(pitchAngle)));
                fieldOfView=fov;sceneCacheValid=false;
            };
            lookPoleward(0,35,780,-25,38);
            capture("earth-aurora-orbital-limb");
            // Above the terrain, just equatorward of the midnight oval.
            lookPoleward(0,25.4,6,24,76);
            const auto first=emission("earth-aurora-curtains",1);
            lookPoleward(1./60.,25.4,6,24,76);
            const auto next=capture("earth-aurora-curtains-next");
            lookPoleward(24,25.4,6,24,76);
            const auto later=emission("earth-aurora-curtains-24s",1);
            if(first.size()!=later.size())return false;
            size_t moving=0;
            for(size_t i=0;i<first.size();++i)moving+=std::abs(first[i]-later[i])>4;
            std::cout<<"Auroral motion after 24 seconds: "<<moving<<" pixels\n";
            if(moving<first.size()/2000)fail();
            lookPoleward(0,25.4,6,24,76);
            const auto replay=capture("earth-aurora-curtains-replay");
            if(firstCurtain.size()!=next.size() || replay.size()!=next.size() || next.size()!=3*first.size())return false;
            // Readback is bottom-up. Restrict the comparison to bright aurora
            // on dark sky above the horizon, excluding stars and reflections.
            size_t sky=0,jumps=0,mismatches=0;
            for(size_t i=first.size()/2;i<first.size();++i){
                const size_t p=3*i;
                if(first[i]<20 || std::max({firstCurtain[p],firstCurtain[p+1],firstCurtain[p+2]})>first[i]+20)continue;
                ++sky;
                int change=0;
                for(size_t c=p;c<p+3;++c){
                    change=std::max(change,std::abs(next[c]-firstCurtain[c]));
                    mismatches+=replay[c]!=firstCurtain[c];
                }
                jumps+=change>16;
            }
            std::cout<<"Aurora at 60 Hz: "<<jumps<<" large changes in "<<sky<<" sky pixels, "
                     <<mismatches<<" mismatched channels after rewind\n";
            // Individual glints may change quickly, but the curtain should not flash.
            if(sky<first.size()/2000 || jumps>sky/20 || mismatches)fail();
            lookPoleward(0,24,3,43,82);
            capture("earth-aurora-overhead");
            // Resolve individual rays and the gaps between overlapping folds.
            lookPoleward(0,24,3,34,31);
            capture("earth-aurora-rays");
        }
        // Exercise the same local observation path without granting network
        // access. Compare a dry and a wet report at exactly the same instant.
        simulationTime=0;
        starSystem.SetEarthClouds(true);
        const auto earth=starSystem.Position(2,0);
        const auto frame=starSystem.WeatherFrame(2,0);
        const auto up=glm::normalize(-earth);
        const auto local=glm::vec3(glm::transpose(frame)*up);
        const double ground=std::max(0.f,PlanetTerrain::EarthGeography(local).x);
        starSystem.camera=earth+up*(Astronomy::earthRadiusAu+(ground+120.)/Astronomy::metresPerAu);
        cameraUp=glm::vec3(up);
        cameraFront=glm::normalize(glm::cross(cameraUp,glm::vec3(0,1,0))+.24f*cameraUp);
        fieldOfView=68;exposureEv=0;
        starSystem.SetEarthWeather(EarthObservation{18,.30f,0,3,90,0,0},local);sceneCacheValid=false;
        const auto clear=capture("earth-weather-clear-fixture");
        starSystem.SetEarthWeather(EarthObservation{13,.98f,1,10,90,6,65},local);sceneCacheValid=false;
        const auto wet=capture("earth-weather-rain-fixture");
        if(clear.size()!=wet.size())return false;
        size_t changed=0;
        for(size_t i=0;i<wet.size();++i)changed+=std::abs(wet[i]-clear[i])>5;
        if(changed<wet.size()/50)fail();
        starSystem.SetEarthWeather({},{});sceneCacheValid=false;
        std::cout<<"Weather fixture changed channels: "<<changed<<"\n";
        std::cout<<"Aurora checks "<<(success?"PASSED":"FAILED")<<" with "<<captures<<" captures\n";
        return success;
    }
    const auto dropModel=[&](const std::filesystem::path& path){
        const auto utf8=path.u8string();
        const char* files[]={reinterpret_cast<const char*>(utf8.c_str())};
        DropCallback(window,1,files);
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        while(!propImport.model && std::chrono::steady_clock::now()<deadline){
            PollPropImport();
            if(!propImport.model)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if(propImport.model)return true;
        std::cerr<<"No import preview for "<<path<<" after 5 seconds\n";
        fail();
        return false;
    };
    const auto releaseItem=[&](){KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);};
    const auto finishPickupHold=[&](VehicleSlots::Stamp order,bool click,
                                    std::source_location where=std::source_location::current()){
        const auto& item=surfaceVehicles[cargoSlot];
        contextSearch.started-=.5;
        contextSearch.next=0;
        shipFocusStart=contextSearch.started;
        ScanInteractions(glfwGetTime());
        // Leave the pointer off the menu to use the default first row.
        shipCursor=glm::vec2(-1);
        if(!shipFocus || !itemFocus || item.held || item.spawnOrder!=order ||
           ShipControls(false)!=ShipAction::GrabItem){fail(where);releaseItem();return;}
        if(click){
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
            if(!item.held)fail(where);
        }
        releaseItem();
        if(InteractionView() || item.held!=click || item.spawnOrder!=order)fail(where);
    };
    const auto checkDeckPickup=[&](const std::source_location where=std::source_location::current()){
        const auto savedFront=cameraFront;
        const bool hub=concourse.Inside();
        const auto frame=hub?fallingSuit.boots.view:shipAxes*cabin.ring.drive.Rotation();
        cameraFront=hub?fallingSuit.boots.view[2]:shipAxes*cabin.ring.Frame()[2];
        const auto& item=surfaceVehicles[cargoSlot];
        CycleVehicle(false,PickupMesh::Id(PickupMesh::Kind::Crew));
        if(!item.cabinProp || item.deck.owner!=PropDeck()){fail(where);cameraFront=savedFront;return;}
        const auto point=hub?fallingSuit.boots.pelvis:glm::dvec3(glm::transpose(cabin.ring.drive.Rotation())*cabin.Pelvis());
        cameraFront=frame*glm::vec3(glm::normalize(item.deck.position+item.deck.axes[1]*item.half.y-point));
        const auto order=item.spawnOrder;
        KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
        finishPickupHold(order,true,where);
        if(item.cabinProp || item.deck.Active())fail(where);
        UpdateVehicles(0);
        capture(hub?"station-held-equipment":"ring-held-equipment",false,[&]{RenderFrame(.016f);});
        if(!item.held || localPlayer.prop.model!=item.model || localPlayer.prop.DeckShip()!=Multiplayer::MaxShips ||
           localPlayer.prop.position!=item.position || !std::isfinite(glm::length(item.position)))fail(where);
        UseItemControl(ShipAction::PlaceItem);
        if(!placement.fromHand || !PlacementContext())fail(where);
        CancelPlacement();
        if(!item.held || item.spawnOrder!=order)fail(where);
        UseItemControl(ShipAction::DropItem);
        if(item.held || !item.cabinProp || item.spawnOrder!=order || item.deck.owner!=PropDeck())fail(where);
        DismissVehicle(cargoSlot);
        cameraFront=savedFront;
    };
    if(check==RenderCheck::Explorer || cataloguePhotos){
        if(cataloguePhotos){
#ifdef RENDER_ENGINE_DX12
            if(!NativeDX12::SetHardwareRays(true)){
                std::cerr<<"Catalogue photos require hardware ray tracing.\n";
                return false;
            }
            // Enabling DXR normally selects Balanced DLSS. Photograph at native
            // resolution instead, independent of the player's performance preset.
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
            ApplyPerformancePreset(3);
            renderPercent=100;
            glfwSetWindowSize(window,3960,2160);
            glfwPollEvents();
#else
            std::cerr<<"Use the DX12 launcher with hardware ray tracing for catalogue photos.\n";
            return false;
#endif
        }
        scenePanel.SetVisible(false);
        ResizeInterface();
        optics.SetAutoExposure(false);
        if(!astronaut.Prepare())return false;
        int w,h;
        glfwGetFramebufferSize(window,&w,&h);
        if(cataloguePhotos && (w!=3960 || h!=2160)){
            std::cerr<<"Catalogue framebuffer is "<<w<<"x"<<h<<", expected 3960x2160.\n";
            return false;
        }
        using V=glm::vec3;
        int exhaustFrame=-1;
        std::vector<Multiplayer::Pose> sleepers;
        const auto view=[&](const char* name,V eye,V focus,V up,float fov,float power=0.f,
                            V thrust=V(0,0,1),float hatch=0.f,float density=0.f,V sun=V(0),int vehicle=-1,
                            bool fighter=false,const Multiplayer::Pulse* pulse=nullptr,bool practice=false,unsigned variant=0,
                            bool carrier=false,bool seated=false,glm::vec4 sticks={},bool holo=false,float burstAge=-1.f,
                            bool runningWater=false,int pilotForm=-1,glm::vec2 shutters={},
                            const ExplorerCabin* transfer=nullptr,V airVelocity={},float moisture=0,
                            AtmosphericFlight::Coating coating={},
                            HelmTelemetry::State instruments=HelmTelemetry::Sample({0,0,6371700},
                                glm::dmat3({1,0,0},{0,0,1},{0,-1,0}),{0,0,0},6371000)){
            Multiplayer::Pose ship{};
            ship.mode=Multiplayer::Pose::Ship;
            ship.throttle=power;
            // The shield portrait is taken on the sunward side of a rolled
            // spaceplane. Its local horizon must turn with the studio light.
            if(std::string_view(name)=="sirocco-shield")ship.radial=-up;
            ship.fighter=fighter;
            ship.variant=variant;
            ship.carrier=carrier;
            instruments.fuelKg=float(ExplorerFlight::capacityKg);
            if(std::string_view(name)=="vespera-dj" || std::string_view(name)=="vespera-disco"){
                for(int track:{2,1,4})instruments.music.Command(track);
                instruments.music.Advance(.94f);
            }
            ship.hatch=hatch;ship.ramp=hatch;
            if(variant==Multiplayer::LyraHull){
                ship.hatch=glm::min(2*hatch,1.f);
                ship.ramp=glm::max(2*hatch-1.f,0.f);
            }
            ShipLifts lifts;
            if(transfer)lifts.Sample(transfer->SeatPelvis(),transfer->LiftSignal());
            astronaut.ClearVisitors();
            if(vehicle==-2){
                Multiplayer::Pose wearer{};
                wearer.mode=Multiplayer::Pose::Suit;
                wearer.bones.fill(glm::mat4(1));
                using K=PickupMesh::Kind;
                for(K kind:{K::Pulse,K::Miner,K::Quartz,K::Amethyst,K::Sheath,K::Science}){
                    int item=PickupMesh::first+int(kind);
                    if(!wearer.inventory.Exchange(wearer.inventory.Available(item),item))fail();
                }
                astronaut.AddVisitor(wearer,-eye);
            }else if(vehicle>=0)astronaut.AddVehicle(vehicle,glm::translate(glm::mat4(1),-eye));
            else astronaut.AddVisitor(ship,-eye,true,thrust,density,1.e6f,carrier?hatch:0.f,sticks,holo,
                                      lifts,true,0,false,{},0,
                                      (variant==Multiplayer::SundiverHull || variant==Multiplayer::VigilHull ||
                                       variant==Multiplayer::NacreHull || variant==Multiplayer::ShrikeHull ||
                                       variant==Multiplayer::LongwaveHull || variant==Multiplayer::KingfisherHull ||
                                       variant==Multiplayer::CirrusHull || variant==Multiplayer::KiteHull ||
                                       variant==Multiplayer::IbexHull || variant==Multiplayer::SiroccoHull ||
                                       variant==Multiplayer::LyraHull) && hatch==0?1.f:0.f,
                                      false,runningWater,{},shutters,airVelocity,moisture,Multiplayer::MaxShips,0,coating,instruments);
            for(unsigned i=0;i<sleepers.size();++i)
                astronaut.AddCrew(sleepers[i],sleepers[i].crew-eye,i,9.81f);
            if(transfer){
                Multiplayer::Pose rider{};
                rider.mode=Multiplayer::Pose::Suit;
                rider.crew=transfer->HelmPelvis();
                rider.bones=Astronaut::PilotPose({},ExplorerInteraction::CockpitLook());
                V anchor{};
                transfer->AnimateCrew(rider.bones,rider.crew,anchor,{});
                astronaut.AddVisitor(rider,rider.crew-eye);
            }
            if(pilotForm>=0){
                Multiplayer::Pose rider{};
                rider.mode=Multiplayer::Pose::Suit;
                rider.crew=PilotSeat::pelvis;
                rider.style=pilotForm;
                rider.look[Appearance::Mode]=1;
                rider.look[Appearance::Top]=pilotForm?2:4;
                rider.SetPilotSticks(sticks);
                rider.bones=Astronaut::PilotPose(sticks,ExplorerInteraction::CockpitLook(),1.f,
                    pilotForm?CabinMotion::ArmRig::Woman:CabinMotion::ArmRig::Man);
                if(pilotForm)astronaut.AddCrew(rider,rider.crew-eye,0,9.81f);
                else astronaut.AddVisitor(rider,rider.crew-eye,true);
            }
            if(seated){
                Multiplayer::Pose passenger{};
                passenger.mode=Multiplayer::Pose::Suit;
                const bool escort=variant==Multiplayer::VigilHull;
                for(int i=0;i<PassengerSeats::JumpSeatCount(variant)+int(escort);++i){
                    passenger.bones=SeatedSuit::Pose(PassengerSeats::Side(i));
                    astronaut.AddVisitor(passenger,PassengerSeats::Origin(i,false,escort)-eye);
                }
            }
            const bool longRangeMiner=Multiplayer::LightFleet(variant) && Multiplayer::MineralCapacity(variant);
            if(variant==3 || variant==4 || (longRangeMiner && power>0)){
                const float distance=longRangeMiner?62.f:28.f;
                astronaut.AddRock(longRangeMiner?2:variant-3,V(0,0,distance)-eye,glm::mat3(1),5.f);
                astronaut.ExtractBeam(-eye,glm::mat3(1),V(0,0,distance-4)-eye,variant,.038f);
            }
            if(practice){
                ship.fighter=0;ship.variant=0;
                astronaut.AddVisitor(ship,V(0,0,43)-eye,true);
            }
            if(pulse)astronaut.AddPulse(V(pulse->start)-eye,pulse->axes,V(pulse->end)-eye,
                                      .037f,pulse->target!=Multiplayer::MaxShips);
            if(burstAge>=0)astronaut.AddExplosion(V(0,0,43)-eye,burstAge);
            const auto projection=glm::perspective(glm::radians(fov),float(w)/h,
                float(.04/Astronomy::metresPerAu),20000.f);
            const auto vp=projection*glm::lookAt(V(0),focus-eye,up);
            const auto light=glm::normalize(glm::dot(sun,sun)>0.f?sun:
                V(-.54f,.84f,.39f)+.64f*glm::normalize(eye));
            return capture(name,false,[&]{
                glViewport(0,0,w,h);
                glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
                optics.BeginFrame();
                glClearColor(.004f,.007f,.013f,0);
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
#ifdef RENDER_ENGINE_DX12
                const auto before=NativeDX12::RayPassCount();
                const bool tracing=cataloguePhotos && NativeDX12::BeginRayScene({vp,V(0),light,125000.f,true,0.f});
#endif
                // Adding unrelated cabin views must not shift the sampled exhaust phase.
                astronaut.Draw(vp,light,double(exhaustFrame>=0?exhaustFrame++:captures)/60.);
#ifdef RENDER_ENGINE_DX12
                if(cataloguePhotos){
                    using namespace NativeDX12;
                    if(!tracing || !ResolveRayScene() || RayPassCount()<=before ||
                       !HardwareRaysEnabled() || GetDlssMode()!=DlssMode::Off || !RayGeometryCount(RayKind::Solid)){
                        std::cerr<<"Missing native DXR geometry or pass for "<<name<<"\n";
                        fail();
                    }else std::cout<<"DXR photo "<<name<<" solid draw ranges="<<RayGeometryCount(RayKind::Solid)<<"\n";
                }
#endif
                // Catalogue photographs use the same contact lighting as flight.
                // Keep focus and lens distortion out of the reference photographs.
                CameraOptics::PostProcessing photo;
                photo.effects={false,false,false,true,true};
                optics.SetPostProcessing(photo,glm::vec4(0,0,0,220),true,projection);
                optics.SetFlashlights({},projection,true,0,up,true);
                optics.Render(0,fov,0,true,0,false,.016f);
                optics.SetPostProcessing(postProcessing,glm::vec4(0),true,projection);
#ifdef RENDER_ENGINE_DX12
                NativeDX12::PresentScene();
#else
                glfwSwapBuffers(window);
#endif
            });
        };
        const V up(0,1,0),ahead(0,0,1);
        ExplorerCabin boarding;
        boarding.walking=true;
        boarding.feet={0,PilotSeat::stand};
        boarding.StandOn(ExplorerCabin::deck);
        if(!boarding.SitAtHelm(ahead))fail();
        for(const auto& [name,t]:std::array<std::pair<const char*,float>,4>{{
            {"pilot-grasp",.11f},{"pilot-turn",.48f},{"pilot-sit",.735f},{"pilot-ready",1.f}}}){
            boarding.seatTime=(1.f-t)*boarding.TransferDuration();
            view(name,{-1.23f,.60f,-.42f},{.20f,.04f,1.19f},up,67,0,ahead,0,0,{-.43f,.82f,-.49f},
                 -1,false,nullptr,false,0,false,false,{},false,-1,false,-1,{},&boarding);
        }
        view("station-hub",{525,442,654},{0,0,0},up,39,0,ahead,0,0,{-.45f,.8f,.3f},-1,false,nullptr,false,Multiplayer::StationHub);
        if(!cataloguePhotos){
            view("inventory-front",{1.7f,1.24f,2.35f},{0,1.04f,0},up,41,0,ahead,0,0,{.6f,.52f,.8f},-2);
            view("inventory-back",{-1.7f,1.24f,-2.35f},{0,1.04f,0},up,41,0,ahead,0,0,{-.6f,.52f,-.8f},-2);
            for(int id=PickupMesh::first;id<PickupMesh::end;++id){
                const auto size=Fleet::models[id].halfSize;
                const V focus(0,size.y,0);
                const auto direction=glm::normalize(size.y<.01f?V(-.15f,1,-.55f):V(-.46f,1,-.57f));
                const auto name="pickup-"+std::to_string(id-PickupMesh::first);
                view(name.c_str(),focus+direction*(3.65f*glm::length(size)),focus,up,35,0,ahead,0,0,{-.38f,.85f,-.45f},id);
            }
        }
        const auto enduranceView=[&](const char* name,V eye,V focus,V vertical,float fov,V sun){
            return view(name,eye,focus,vertical,fov,0,ahead,0,0,sun,-1,false,nullptr,false,Multiplayer::EnduranceHull);
        };
        const V hub(0,RingDrive::axisHeight,0),outward(.96592583f,0,-.25881905f);
        const V port=hub+outward*RingInterior::portRadius;
        enduranceView("endurance-array",hub+V(64,154,92),hub,up,42,V(-.35f,.87f,.47f));
        enduranceView("endurance-window-sun",port+up*9.f,port,-outward,38,up);
        enduranceView("endurance-window-night",port+up*9.f,port,-outward,38,-up);
        enduranceView("endurance-corridor",port,port+V(1.8f,2.f,8.f),-outward,78,up);
        const auto yachtView=[&](const char* name,V eye,V target,float fov,bool dark=false){
            view(name,eye,target,up,fov,0,ahead,0,0,{-.43f,.86f,.58f},-1,false,nullptr,false,
                 dark?Multiplayer::VesperaHull:Multiplayer::MeridianHull,true);
        };
        const auto room=GrandDeck::at;
        // Photograph the actual flight models in a clean frame for the catalogue.
        const auto fleetPhoto=[&](unsigned type,const char* name,V eye,V at,float fov,float power=0.f){
            view(name,eye,at,up,fov,power,ahead,0,0,{-.43f,.86f,.58f},-1,false,nullptr,false,
                 type,Multiplayer::CarrierVariant(type));
        };
        fleetPhoto(Multiplayer::WrenHull,"wren-exterior",{-12,9,16},{0,0,0},46);
        fleetPhoto(Multiplayer::IbexHull,"ibex-exterior",{19,17,25},{0,.4f,.5f},34);
        fleetPhoto(Multiplayer::IbexHull,"ibex-plan",{0,33,.7f},{0,0,.5f},36);
        fleetPhoto(Multiplayer::IbexHull,"ibex-underside",{-13,-8,24},{0,-.3f,.7f},35);
        fleetPhoto(Multiplayer::IbexHull,"ibex-aft",{-14,8,-23},{0,.5f,-1},35,.5f);
        view("ibex-boarding",{3,1,-16},{0,-.55f,-4},up,48,0,ahead,1,0,{.43f,.86f,-.58f},
             -1,false,nullptr,false,Multiplayer::IbexHull);
        fleetPhoto(Multiplayer::IbexHull,"ibex-interior",{0,.5f,-4.47f},{.2f,.06f,1},78);
        fleetPhoto(Multiplayer::IbexHull,"ibex-archive",{-.78f,.28f,-2.11f},{1.09f,.03f,-2.08f},62);
        fleetPhoto(Multiplayer::IbexHull,"ibex-scanner",{-.35f,.24f,-1.92f},{1.18f,.27f,-1.37f},46);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-exterior",{-22,19,29},{-1.25f,.25f,.75f},32);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-plan",{0,42,2.12f},{0,0,2},34);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-front",{3,4,32},{0,.62f,1},30);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-aft",{17,10,-31},{0,.4f,.56f},31,.68f);
        view("sirocco-boarding",{4,1,-16},{0,-.55f,-4},up,48,0,ahead,1,0,{.43f,.86f,-.58f},
             -1,false,nullptr,false,Multiplayer::SiroccoHull);
        view("sirocco-shield",{16,-22,32},{1,0,1},up,29,0,ahead,0,0,
             {.51f,-.79f,.49f},-1,false,nullptr,false,Multiplayer::SiroccoHull);
        view("sirocco-entry",{17,-12,34},{1,0,1},up,35,0,ahead,0,.00049f,
             {.51f,.28f,.89f},-1,false,nullptr,false,Multiplayer::SiroccoHull,
             false,false,{},false,-1,false,-1,{},nullptr,{0,-4800,4800});
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-interior",{0,.49f,-4.45f},{0,.04f,.64f},80);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-samples",{.77f,.30f,-2.18f},{-1.21f,.072f,-2.18f},62);
        fleetPhoto(Multiplayer::SiroccoHull,"sirocco-bench",{-.73f,.46f,-1.78f},{1.17f,.03f,-1.58f},65);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-exterior",{-23,21,33},{-2.1f,.9f,-1.38f},24);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-plan",{0,39,1.21f},{0,0,1.10f},33);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-front",{5,3,33},{0,.9f,0},29);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-aft",{14,9,-30},{0,.9f,-1},31,.56f);
        view("cirrus-boarding",{4,1,-16},{0,-.55f,-4},up,48,0,ahead,1,0,{.43f,.86f,-.58f},
             -1,false,nullptr,false,Multiplayer::CirrusHull);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-interior",{0,.50f,-4.4f},{0,.06f,1},80);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-tunnel",{-.76f,.42f,-2.155f},{1.19f,.17f,-2.155f},64);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-probes",{.72f,.35f,-1.5f},{-1.20f,.14f,-1.5f},64);
        fleetPhoto(Multiplayer::CirrusHull,"cirrus-window",{-.87f,.53f,-.82f},{1.77f,.62f,.33f},69);
        view("cirrus-wake",{-28,17,22},{1,.7f,-6},up,42,0,ahead,0,.71f,
             {-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::CirrusHull,
             false,false,{},false,-1,false,-1,{},nullptr,{0,-8,126},1);
        // Keep the camera still while the light crosses the bow.
        for(float side:{-1.f,1.f})
            view(side<0?"nocturne-rake-left":"nocturne-rake-right",{0,-.25f,14},{0,.3f,4.5f},up,
                 30,0,ahead,0,0,{side*.92f,.31f,.49f},-1,false,nullptr,false,2u);
        fleetPhoto(2u,"nocturne-stem",{6.7f,3.7f,12.5f},{0,.38f,4.45f},32);
        fleetPhoto(2u,"nocturne-service",{2.62f,.67f,1.57f},{2.71f,.24f,2.66f},53);
        fleetPhoto(Multiplayer::KiteHull,"kite-exterior",{-13,13,19},{.55f,.13f,-.21f},28);
        fleetPhoto(Multiplayer::KiteHull,"kite-plan",{0,24,.16f},{0,0,.14f},36);
        fleetPhoto(Multiplayer::KiteHull,"kite-front",{4,3,22},{0,.1f,.4f},29);
        fleetPhoto(Multiplayer::KiteHull,"kite-aft",{10,7,-22},{0,.1f,-1},34,.5f);
        view("kite-boarding",{4,1,-16},{0,-.55f,-4},up,48,0,ahead,1,0,{.43f,.86f,-.58f},
             -1,false,nullptr,false,Multiplayer::KiteHull);
        view("kite-lift",{-10,-14,17},{0,-.2f,0},up,37,.65f,{0,1,0},0,0,{-.43f,-.86f,.58f},
             -1,false,nullptr,false,Multiplayer::KiteHull);
        fleetPhoto(Multiplayer::KiteHull,"kite-interior",{0,.5f,-4.44f},{0,.14f,1.5f},80);
        fleetPhoto(Multiplayer::KiteHull,"kite-kit",{-.94f,.31f,-2.07f},{1.24f,-.02f,-2.17f},60);
        view("kite-passenger",{.75f,.55f,-4.21f},{-.94f,.16f,-2.62f},up,70,0,ahead,0,0,{-.43f,.86f,.58f},
             -1,false,nullptr,false,Multiplayer::KiteHull,false,true);
        for(unsigned type:{1u,2u}){
            const bool day=type==1;
            fleetPhoto(type,day?"aurelia-bow":"nocturne-bow",day?V(-16,10,21):V(18,11,20),{0,0,.1f},36);
            fleetPhoto(type,day?"aurelia-front":"nocturne-front",{0,1.81f,28},{},28);
            fleetPhoto(type,day?"aurelia-profile":"nocturne-profile",{24,1.1f,3.9f},{0,0,.1f},25);
            fleetPhoto(type,day?"aurelia-overhead":"nocturne-overhead",{0,29,3},{},27);
            fleetPhoto(type,day?"aurelia-canopy":"nocturne-canopy",{-1.86f,.62f,.12f},{.53f,.45f,3.03f},82);
        }
        fleetPhoto(Multiplayer::WrenHull,"wren-interior",{-.64f,.66f,-4.31f},{.42f,.1f,.68f},76);
        fleetPhoto(Multiplayer::PetrelHull,"petrel-exterior",{-21,13,24},{0,0,1},44);
        fleetPhoto(Multiplayer::PetrelHull,"petrel-interior",{.58f,.56f,.77f},{-.27f,.08f,-2.7f},81);
        fleetPhoto(Multiplayer::MantaHull,"manta-exterior",{-34,26,46},{0,0,8},48);
        fleetPhoto(Multiplayer::MantaHull,"manta-interior",{.77f,.51f,-3.75f},{-.77f,.22f,.34f},72);
        fleetPhoto(Multiplayer::MantaHull,"manta-extraction",{-60,27,1},{0,0,25},45,.25f);
        fleetPhoto(Multiplayer::BreakwaterHull,"breakwater-exterior",{-91,57,74},{0,4,-14},39);
        fleetPhoto(Multiplayer::BreakwaterHull,"breakwater-interior",{13,4,-54},{-5,1,-18},68);
        fleetPhoto(Multiplayer::BreakwaterHull,"breakwater-salon",{0,10.32f,-7.85f},{0,9.28f,-.5f},65);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-exterior",{-96,99,113},{0,4,-10},34);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-plan",{0,146,2},{0,4,-11},47);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-front",{24,23,157},{0,6,0},33);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-aft",{87,71,-147},{0,4,-15},31,.69f);
        const auto stern=[&](const char* name,V eye,V at,float fov,float phase){
            view(name,eye,at,up,fov,0,ahead,phase,0,{.56f,.74f,-.74f},-1,false,nullptr,false,
                 Multiplayer::LongwaveHull,true);
        };
        stern("longwave-sealed",{21,14,-94},{0,3.6f,-58},41,0);
        stern("longwave-extending",{-24,8,-88},{0,3,-63},41,.5f);
        stern("longwave-deployed",{16,9,-82},{0,-.7f,-64},54,1);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-cooler",{21,37,-61},{0,11,-29},48);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-dish",{-61,41,55},{-21,7,25},40);
        view("longwave-boarding",{-14,3,-91},{0,2,-50},up,49,0,ahead,1,0,
             {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::LongwaveHull,true);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-interior",{0,10.12f,-5.62f},{0,9.81f,1.55f},62);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-lounge",{-7.38f,9.85f,-2.82f},{3.38f,9.43f,1.94f},70);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-hangar",{1.24f,3.95f,-30.f},{0,3.5f,-11.f},54);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-passage",{.42f,.36f,-13.45f},{0,.29f,-5.3f},66);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-vault",{-.86f,.43f,-9.9f},{.72f,.69f,-5.26f},76);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-return",{.12f,.48f,-5.59f},{0,.22f,-14.f},75);
        fleetPhoto(Multiplayer::CirrusHull,"helm-fittings",{.94f,.08f,1.35f},{.08f,-.3f,2.54f},68);
        // Photograph the production bridge of every variant. In particular
        // the carrier's hangar and upper flight deck are separate spaces.
        SpawnCatalog flightLine;
        flightLine.AddShips(false);
        for(const auto& entry:flightLine.entries){
            const unsigned variant=SpawnCatalog::Variant(entry.id);
            auto id=entry.name;
            for(char& c:id)c=c==' '?'-':char(std::tolower(static_cast<unsigned char>(c)));
            const auto name="bridge-"+id;
            const bool upper=Multiplayer::GrandYacht(variant);
            const V offset=upper?GrandDeck::helmOffset:V(0);
            const float side=variant%2?1.f:-1.f;
            const V eye=upper?V(side*2.36f,1.07f,-.62f):V(side*.72f,.73f,.52f);
            view(name.c_str(),offset+eye,offset+V(0,.31f,2.73f),up,upper?64:70,0,ahead,0,0,
                 {-.43f,.86f,.58f},-1,entry.id==SpawnCatalog::Fighter,nullptr,false,variant,SpawnCatalog::IsCarrier(entry.id));
        }
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-quarters",{3.02f,9.84f,-12.45f},{5.16f,9.46f,-16.72f},54);
        fleetPhoto(Multiplayer::LongwaveHull,"longwave-atlas",{0,10.1f,1.17f},{0,8.21f,4.06f},65);
        fleetPhoto(Multiplayer::ZenithHull,"zenith-exterior",{176,145,202},{0,5,46},39);
        fleetPhoto(Multiplayer::ZenithHull,"zenith-interior",room(-7.92f,2.26f,9.64f),room(.44f,1.36f,15.45f),58);
        fleetPhoto(Multiplayer::ZenithOnyxHull,"zenith-onyx-exterior",{-166,127,-133},{0,5,25},40);
        fleetPhoto(Multiplayer::ZenithOnyxHull,"zenith-onyx-interior",{16,4.4f,-36},{-3,3.4f,-11},69);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-exterior",{-21,14,26},{0,0,2},41);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-profile",{31,6,9},{0,0,3},32);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-overhead",{0,31,5},{0,0,3},43);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-interior",{-.45f,.63f,-4.32f},{-.12f,.06f,-1.28f},76);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-service",{-.92f,.72f,-2.83f},{.68f,.07f,-2.02f},53);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-cabinet",{.42f,.46f,-.48f},{-1.29f,.16f,-1.05f},60);
        fleetPhoto(Multiplayer::KestrelHull,"kestrel-cockpit",{.54f,.61f,-.14f},{-.14f,.06f,2.2f},76);
        fleetPhoto(Multiplayer::VigilHull,"vigil-exterior",{-25,19,34},{-3,.2f,0},30);
        fleetPhoto(Multiplayer::VigilHull,"vigil-aft",{21,9,-34},{2,-.81f,-1},32,.46f);
        fleetPhoto(Multiplayer::VigilHull,"vigil-plan",{0,46,4},{0,0,2},41);
        fleetPhoto(Multiplayer::VigilHull,"vigil-front",{5,4,34},{-1,.77f,-1},28);
        fleetPhoto(Multiplayer::VigilHull,"vigil-drive",{-13,3.12f,-15.8f},{-9.18f,.86f,-8.45f},44,.65f);
        fleetPhoto(Multiplayer::VigilHull,"vigil-intake",{12,2.65f,6.6f},{8.92f,.86f,-2.92f},35);
        view("vigil-boarding",{-5,.05f,-15},{0,-.12f,-4},up,48,0,ahead,1,0,
             {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::VigilHull);
        fleetPhoto(Multiplayer::VigilHull,"vigil-interior",{.36f,.64f,-4.37f},{-.48f,.20f,-.58f},79);
        fleetPhoto(Multiplayer::VigilHull,"vigil-gunner",{.47f,.53f,-2.58f},{-1.95f,.06f,-1.47f},54);
        view("vigil-crew",{.03f,.47f,-4.48f},{-.43f,.04f,-1.33f},up,82,0,ahead,0,0,
             {-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::VigilHull,false,true);
        fleetPhoto(Multiplayer::VigilHull,"vigil-monitor",{-1.80f,.36f,-1.74f},{-1.72f,.309f,-1.068f},39);
        fleetPhoto(Multiplayer::VigilHull,"vigil-emitter",{-2.88f,4.19f,.42f},{0,2.73f,-1.45f},38);
        fleetPhoto(Multiplayer::VigilHull,"vigil-schematic",{.8f,.49f,-2.03f},{2.39f,.45f,-1.54f},39);
        fleetPhoto(Multiplayer::VigilHull,"vigil-vault",{0,-.57f,-3.93f},{0,1.61f,-2.42f},87);
        fleetPhoto(Multiplayer::LyraHull,"lyra-exterior",{-18,13,24},{-1.65f,.32f,-1.36f},31);
        fleetPhoto(Multiplayer::LyraHull,"lyra-plan",{0,33,.46f},{0,0,.38f},42);
        fleetPhoto(Multiplayer::LyraHull,"lyra-front",{7,3,25},{0,.25f,-.24f},29);
        fleetPhoto(Multiplayer::LyraHull,"lyra-aft",{13,9,-30},{0,.26f,-1},35,.57f);
        fleetPhoto(Multiplayer::LyraHull,"lyra-interior",{-.13f,.59f,-4.42f},{.02f,.10f,.28f},77);
        fleetPhoto(Multiplayer::LyraHull,"lyra-helm",{0,.54f,1.79f},{0,.22f,4.41f},77);
        fleetPhoto(Multiplayer::LyraHull,"lyra-daybed",{.55f,.31f,-3.53f},{-1.25f,-.13f,-2.07f},58);
        const auto hatchView=[&](const char* name,float state){
            view(name,{-4,.17f,-15.95f},{0,-.61f,-5.45f},up,44,0,ahead,state,0,
                 {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::LyraHull);
        };
        hatchView("lyra-closed",0);
        hatchView("lyra-fold",.29f);
        hatchView("lyra-extend",.76f);
        hatchView("lyra-boarding",1);
        // All four cases are unpowered. Aerodynamic effects depend on
        // air-relative motion, independently of the blue engine plumes.
        const auto flyby=[&](const char* name,V velocity,float density,float moisture,AtmosphericFlight::Coating coat={}){
            view(name,{-28,17,22},{1,.7f,-6},up,42,0,ahead,0,density,
                 {-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::LyraHull,
                 false,false,{},false,-1,false,-1,{},nullptr,velocity,moisture,coat);
        };
        flyby("lyra-vacuum",{0,-470,7200},0,1);
        flyby("lyra-cloud",{0,-8,126},.71f,1);
        flyby("lyra-entry",{0,-470,7200},.001f,0);
        AtmosphericFlight::Coating coat;
        coat.Expose({0,-470,7200},.001*1.225,.72f,14.);
        flyby("lyra-cooled",{},1,0,coat);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-exterior",{-31,27,39},{1.4f,.18f,2},26);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-plan",{0,49,3.2f},{0,.1f,3},38);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-aft",{18,15,-43},{0,.4f,1},34,.6f);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-front",{8,7,49},{0,.3f,1},32);
        view("kingfisher-keel",{9.7f,-4.61f,3.12f},{5.26f,-1.51f,.68f},up,38,0,ahead,0,0,
             {.85f,-.28f,.46f},-1,false,nullptr,false,Multiplayer::KingfisherHull);
        view("kingfisher-boarding",{-4,.24f,-16},{0,-.12f,-4},up,46,0,ahead,1,0,
             {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::KingfisherHull);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-interior",{0,.54f,-4.35f},{0,.25f,1.25f},72);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-window",{-.40f,.68f,1.27f},{1.72f,.76f,1.70f},62);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-helm",{.48f,.70f,.65f},{-.86f,.56f,2.5f},77);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-sonar",{.59f,.48f,-2.03f},{-1.53f,.45f,-1.54f},43);
        fleetPhoto(Multiplayer::KingfisherHull,"kingfisher-samples",{-.59f,.48f,-2.03f},{1.53f,.45f,-1.54f},43);
        fleetPhoto(Multiplayer::NacreHull,"nacre-exterior",{-29,34,43},{0,.4f,1},30);
        fleetPhoto(Multiplayer::NacreHull,"nacre-plan",{0,51,4},{0,.8f,2},42);
        fleetPhoto(Multiplayer::NacreHull,"nacre-aft",{19,23,-46},{0,.2f,2},30,.62f);
        fleetPhoto(Multiplayer::NacreHull,"nacre-front",{6,6,47},{0,1,1},33);
        view("nacre-boarding",{-5,.24f,-16},{0,-.12f,-4},up,46,0,ahead,1,0,
             {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::NacreHull);
        view("nacre-jets",{41,12,14},{7,1,1},up,40,.96f,{-1,0,0},0,0,
             {.23f,.94f,.39f},-1,false,nullptr,false,Multiplayer::NacreHull);
        fleetPhoto(Multiplayer::NacreHull,"nacre-interior",{.5f,.44f,-4.17f},{-.45f,.39f,-1.02f},79);
        fleetPhoto(Multiplayer::NacreHull,"nacre-window",{.40f,.68f,1.27f},{-1.72f,.76f,1.70f},62);
        fleetPhoto(Multiplayer::NacreHull,"nacre-helm",{-.48f,.70f,.65f},{.86f,.56f,2.5f},77);
        fleetPhoto(Multiplayer::NacreHull,"nacre-ferns",{.12f,.49f,-1.92f},{-1.51f,.46f,-1.54f},37);
        fleetPhoto(Multiplayer::NacreHull,"nacre-flowers",{-.12f,.49f,-1.92f},{1.51f,.46f,-1.54f},37);
        fleetPhoto(Multiplayer::NacreHull,"nacre-atrium",{-.38f,-.40f,-3.73f},{.10f,1.55f,-1.82f},85);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-exterior",{-16,13,22},{0,.4f,1},34);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-plan",{0,32,5},{0,.4f,2.4f},46);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-aft",{14,8,-22},{0,.4f,-1},33,.62f);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-front",{4,3,27},{0,.6f,1},29);
        view("shrike-boarding",{-3,.79f,-18},{0,.13f,-5},up,46,0,ahead,1,0,
             {-.43f,.86f,-.58f},-1,false,nullptr,false,Multiplayer::ShrikeHull);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-interior",{.31f,.55f,-4.4f},{-.26f,.31f,-.65f},79);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-number",{.12f,.47f,-1.91f},{-1.5f,.45f,-1.54f},38);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-route",{-.12f,.47f,-1.91f},{1.5f,.45f,-1.54f},38);
        fleetPhoto(Multiplayer::ShrikeHull,"shrike-service",{.16f,.4f,-2.93f},{-1.5f,.41f,-2.84f},46);
        fleetPhoto(Multiplayer::SolsticeHull,"solstice-exterior",{228,139,285},{0,8,53},34);
        fleetPhoto(Multiplayer::SolsticeHull,"solstice-aft",{-186,118,-195},{0,8,43},39);
        fleetPhoto(Multiplayer::SolsticeHull,"solstice-interior",{1.96f,9.86f,24.36f},{6.01f,9.46f,30.1f},61);
        fleetPhoto(Multiplayer::SolsticeHull,"solstice-aisle",{0,9.89f,22},{0,9.72f,34},68);
        fleetPhoto(Multiplayer::AlbatrossHull,"albatross-exterior",{-32,23,38},{0,.75f,1.5f},40);
        fleetPhoto(Multiplayer::AlbatrossHull,"albatross-aft",{31,9,-35},{0,1,1},42);
        fleetPhoto(Multiplayer::AlbatrossHull,"albatross-interior",{-.55f,.47f,-4.1f},{.42f,.39f,.7f},76);
        fleetPhoto(Multiplayer::AlbatrossHull,"albatross-observation",{-.17f,.16f,-3.9f},{.1f,1.69f,-1.2f},80);
        fleetPhoto(Multiplayer::PeregrineHull,"peregrine-exterior",{-27,16,29},{0,0,1.2f},42);
        fleetPhoto(Multiplayer::PeregrineHull,"peregrine-profile",{31,7,9},{0,0,3},34);
        fleetPhoto(Multiplayer::PeregrineHull,"peregrine-interior",{-.64f,.60f,-4.f},{1.05f,.30f,-1.f},72);
        fleetPhoto(Multiplayer::PeregrineHull,"peregrine-cabin",{.5f,.53f,1.f},{-.37f,.24f,-2.1f},78);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-exterior",{-25,27,40},{0,.2f,5},39);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-aft",{22,13,-31},{0,.3f,4},42);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-plan",{0,47,8},{0,.2f,5},40);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-extraction",{-58,35,-1},{0,.5f,24},42,.25f);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-interior",{.52f,.62f,-4.35f},{-.40f,.25f,-1.f},76);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-samples",{.18f,.47f,-2.25f},{-1.49f,.45f,-1.54f},43);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-strata",{-.18f,.46f,-2.35f},{1.49f,.45f,-1.54f},41);
        fleetPhoto(Multiplayer::SundiverHull,"sundiver-helm",{0,.51f,1.64f},{0,.22f,5.f},78);
        fleetPhoto(Multiplayer::HalcyonHull,"halcyon-exterior",{-228,163,306},{0,8,62},34);
        fleetPhoto(Multiplayer::HalcyonHull,"halcyon-aft",{218,144,-217},{0,8,52},38);
        fleetPhoto(Multiplayer::HalcyonHull,"halcyon-overhead",{0,325,112},{0,5,62},44);
        fleetPhoto(Multiplayer::HalcyonHull,"halcyon-interior",{1.8f,10.2f,27},{-2.4f,9.4f,46},72);
        fleetPhoto(Multiplayer::HalcyonHull,"halcyon-bridge",room(-7.92f,2.26f,9.64f),room(.44f,1.36f,15.45f),58);
        const V yachtCentre(0.f,5.f,float(CapitalYacht::centre));
        yachtView("meridian",{-151,103,188},yachtCentre,36);
        yachtView("vespera",{151,114,182},yachtCentre,37,true);
        yachtView("meridian-broadside",{-225,28,39.5f},yachtCentre,34);
        yachtView("vespera-prow",{53,30,218},{0,5,74},37,true);
        yachtView("meridian-docking-channel",{0,.65f,5.7f},{0,.65f,35},70);
        yachtView("meridian-spa",room(1.28f,1.54f,-2.19f),room(4.26f,1.40f,-5.12f),79);
        yachtView("meridian-spa-water",room(2.55f,2.65f,-3.40f),room(4.4f,.53f,-4.92f),57);
        yachtView("vespera-spa-water",room(2.55f,2.65f,-3.40f),room(4.4f,.53f,-4.92f),57,true);
        view("meridian-shower",room(1.28f,1.54f,-2.19f),room(4.26f,1.40f,-5.12f),up,79,
             0,ahead,0,0,{-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::MeridianHull,true,false,{},false,-1,true);
        view("vespera-rainfall",room(2.63f,1.74f,-3.54f),room(4.72f,.71f,-5.18f),up,66,
             0,ahead,0,0,{-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::VesperaHull,true,false,{},false,-1,true);
        yachtView("meridian-suite",room(5.98f,1.54f,1.39f),room(2.49f,1.02f,.16f),54);
        yachtView("vespera-suite",room(5.98f,1.54f,1.39f),room(2.49f,1.02f,.16f),54,true);
        {
            ExplorerCabin suite;
            suite.carrier=suite.upper=suite.grand=suite.sky=true;
            sleepers.resize(2);
            const auto paired=[&](const char* name,float weight,bool side=false){
                LuxuryAmenities rest[2];
                float scale[2];
                for(int i=0;i<2;++i){
                    auto& p=sleepers[i];
                    p.mode=Multiplayer::Pose::Suit;
                    p.style=unsigned(i?AstronautMesh::Style::Woman:AstronautMesh::Style::Man);
                    p.look[Appearance::Mode]=1;p.look[Appearance::Top]=i?2:4;
                    p.look[Appearance::Skin]=i?54:29;
                    p.haircut=i?2:0;
                    const auto style=AstronautMesh::Style(p.style);
                    scale[i]=AstronautMesh::Scale(style,p.look);
                    rest[i].active=LuxuryAmenities::bed;
                    rest[i].sleepSlot=i;
                    rest[i].age=1.3f;
                    rest[i].rig=CabinMotion::RigFor(style,p.look);
                    p.crew=suite.BedAnchor(scale[i],i,rest[i].rig);
                    p.sleepSlot=std::uint8_t(i+1);
                }
                for(int i=0;i<2;++i){
                    auto& p=sleepers[i];
                    rest[i].partner={sleepers[1-i].crew-p.crew,rest[1-i].rig,scale[1-i],weight};
                    p.bones=rest[i].RestPose(scale[i],suite.BedSurface());
                    SuitPhysics::SizePose(p.bones,AstronautMesh::Style(p.style),V(0),p.look);
                }
                yachtView(name,side?room(2.44f,2.45f,-1.46f):room(4.14f,2.64f,.27f),
                         room(2.31f,.92f,-.15f),side?52.f:49.f);
            };
            paired("meridian-rest",0);
            paired("meridian-turn",.5f);
            paired("meridian-cuddle",1);
            paired("meridian-cuddle-side",1,true);
            sleepers.clear();
        }
        yachtView("vespera-boardroom",room(.21f,1.64f,0),room(-4.f,1.08f,0),76,true);
        yachtView("meridian-bridge",room(0,1.97f,8.85f),room(0,1.30f,GrandDeck::helmZ),69);
        yachtView("meridian-panorama",room(-7.92f,2.26f,9.64f),room(.44f,1.36f,15.45f),58);
        yachtView("vespera-bridge",room(6.72f,1.88f,9.28f),room(-.92f,1.35f,GrandDeck::helmZ),66,true);
        yachtView("meridian-carpet",room(-2.36f,3.f,9.15f),room(.03f,.25f,13.46f),76);
        // Identical lenses on the six liners make deck layouts comparable.
        for(auto [type,id]:{std::pair{Multiplayer::MeridianHull,"meridian"},
            {Multiplayer::VesperaHull,"vespera"},{Multiplayer::ZenithHull,"zenith"},
            {Multiplayer::ZenithOnyxHull,"zenith-onyx"},{Multiplayer::HalcyonHull,"halcyon"},
            {Multiplayer::SolsticeHull,"solstice"}}){
            auto deck=[&](const char* space,V eye,V target,float fov){
                fleetPhoto(type,(std::string(id)+"-"+space).c_str(),eye,target,fov);
            };
            deck("reception",{-.1f,3.92f,-3.73f},{0,3.53f,-6.94f},83);
            deck("gunnery",{-2.4f,18.15f,-2.5f},{0,18.35f,3},74);
            deck("conference",{2.8f,14.65f,22.72f},{6.15f,13.9f,15.1f},73);
            deck("engineering",{1.23f,6.91f,-3.61f},{2.98f,6.55f,-1.14f},75);
            deck("office",{2.72f,14.27f,2.7f},{6.27f,13.98f,-2.04f},70);
        }
        yachtView("meridian-panel",{-.46f,3.64f,.05f},CruiseDeck::Panel(6),51);
        yachtView("meridian-lobby-lift",{-.44f,3.96f,-4.11f},{.15f,3.56f,.05f},65);
        {
            ExplorerCabin ride;
            ride.grand=ride.carrier=ride.walking=true;
            ride.SetCruiseLevel(6);
            ride.feet={0,CruiseDeck::passengerZ};
            ride.StandOn(CruiseDeck::levels[6].floor);
            if(!ride.RidePassengerLift(3))fail();
            ride.RideLift(ride.liftDuration*.5f);
            const V eye(-.36f,ride.LiftFloor()+1.58f,-.27f);
            view("meridian-elevator",eye,eye+V(.96f,-.16f,.98f),up,77,0,ahead,0,0,{-.43f,.86f,.58f},
                -1,false,nullptr,false,Multiplayer::MeridianHull,true,false,{},false,-1,false,-1,{},&ride);
        }
        yachtView("meridian-garden",{0,14.31f,3.38f},{4.55f,13.94f,6.55f},73);
        yachtView("meridian-landing",{4.85f,6.83f,-5.08f},{3.82f,3.44f,-.2f},77);
        yachtView("meridian-garage",{2.36f,3.85f,-8.54f},{0,3.04f,-24},70);
        yachtView("meridian-wine",{7.32f,9.9f,59.02f},{10.67f,9.47f,59},71);
        yachtView("meridian-ensuite",{8.84f,9.85f,80.62f},{10.03f,9.4f,81.72f},80);
        yachtView("meridian-utilities",{1.64f,6.85f,-2.29f},{2.94f,6.56f,-4.16f},69);
        for(bool powered:{false,true}){
            view(powered?"meridian-thrust":"meridian-exhaust",{35,5.2f,-72},{26,1.37f,-62},up,41,powered?.65f:0.f,
                 ahead,0,0,{.46f,.68f,-.59f},-1,false,nullptr,false,Multiplayer::MeridianHull,true);
        }
        yachtView("vespera-dining",{5.47f,9.59f,55.9f},{7.55f,8.82f,56},49,true);
        yachtView("meridian-guest",{5.47f,9.9f,43.92f},{7.57f,9.33f,40},65);
        yachtView("vespera-captain",{3.15f,14.18f,-5.27f},{6.3f,13.68f,-10.14f},70,true);
        yachtView("meridian-vip",{5.55f,9.94f,82.88f},{7.42f,9.33f,78},60);
        yachtView("meridian-pool",{-1.12f,9.90f,67.04f},{-5.84f,9.14f,76.03f},75);
        yachtView("vespera-pool",{-2,10.55f,66.9f},{-7.2f,9,71.7f},63,true);
        yachtView("meridian-drive",{3.35f,9.77f,21.84f},{6.7f,9.68f,21.43f},73);
        yachtView("vespera-workshop",{-3.35f,9.76f,22.23f},{-6.6f,9.43f,20.15f},70,true);
        yachtView("meridian-drive-panel",{4.7f,9.79f,20.35f},{4.7f,9.73f,18.95f},43);
        yachtView("vespera-disco",{0,9.87f,94.5f},{0,9.58f,100.55f},74,true);
        yachtView("meridian-club-bar",{-2.55f,9.82f,99.15f},{-4.12f,9.36f,100.3f},64);
        yachtView("vespera-dj",{5.48f,9.94f,100.3f},{4.08f,9.48f,100.3f},66,true);
        yachtView("vespera-gallery",room(3.42f,2.12f,20.25f),room(-.32f,1.26f,GrandDeck::helmZ),69,true);
        const auto chartTarget=room(GrandDeck::chartX,GrandDeck::globeY,GrandDeck::chartZ);
        yachtView("meridian-navigation",room(1.96f,1.74f,16.49f),chartTarget,55);
        yachtView("vespera-navigation",room(-1.24f,1.57f,20.45f),chartTarget,58,true);
        yachtView("meridian-helm",GrandDeck::helmOffset+PilotSeat::eye,room(0,1.56f,GrandDeck::helmZ),73);
        yachtView("vespera-bridge-entry",room(0,1.67f,4.68f),room(0,1.53f,GrandDeck::bulkhead),80,true);
        yachtView("vespera-bar",room(-1.97f,1.65f,-4.07f),room(-4.12f,1.31f,-7.59f),70,true);
        view("meridian-fridges",room(-5.79f,1.71f,-5.63f),room(-5.94f,1.79f,-7.49f),up,67,0,ahead,0,0,
             {-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::MeridianHull,true,false,{},false,-1,false,-1,{1,1});
        view("vespera-fridges",room(-4.29f,1.62f,-5.86f),room(-5.78f,1.74f,-7.47f),up,59,0,ahead,0,0,
             {-.43f,.86f,.58f},-1,false,nullptr,false,Multiplayer::VesperaHull,true,false,{},false,-1,false,-1,{.45f,0});
        yachtView("meridian-hangar",{0,2.4f,-15.f},{0,1.1f,-55.f},76);
        yachtView("meridian-residence",{3.06f,9.82f,-11.74f},{4.81f,9.39f,-16.70f},65);
        yachtView("vespera-residence",{-5.98f,9.72f,-11.95f},{-4.86f,9.35f,-16.66f},68,true);
        yachtView("meridian-wardrobe",{3.45f,9.76f,-14.82f},{4.63f,9.64f,-10.54f},63);
        yachtView("vespera-lounge",{1.42f,9.64f,.79f},{4.15f,9.03f,-3.12f},68,true);
        yachtView("meridian-lounge",{-1.45f,9.68f,.76f},{-4.31f,9.11f,-3.26f},68);
        yachtView("meridian-observation",{0,9.86f,.82f},{0,9.49f,8.48f},83);
        yachtView("vespera-observation",{8.74f,9.78f,1.2f},{-.63f,9.26f,6.77f},81,true);
        yachtView("meridian-promenade",{0,9.88f,13.05f},{0,9.55f,32.f},75);
        yachtView("vespera-promenade",{1.44f,9.84f,36.82f},{6.87f,9.33f,40.46f},67,true);
        yachtView("meridian-bow-windows",{-5.38f,9.91f,96.11f},{1.56f,9.46f,101.39f},83);
        yachtView("vespera-promenade-return",{-2.36f,9.84f,92.72f},{2.96f,9.44f,75.58f},71,true);
        view("explorer-side",{-38,0,.4f},{0,0,.4f},up,13);
        view("explorer-top",{0,42,0},{},ahead,21);
        const V bow(-10,6,16);
        const auto frontLit=view("explorer-bow",bow,{},up,31);
        const auto rimLit=view("explorer-rim",bow,{},up,31,0,ahead,0,0,{.72f,.36f,-.66f});
        const V aft(-16,6,-16),target(0,0,-2.8f);
        exhaustFrame=75; // Start the four-frame sequence at 1.25 s.
        const auto idle=view("explorer-idle",aft,target,up,32);
        const auto burn=view("explorer-burn",aft,target,up,32,1);
        const auto next=view("explorer-flow",aft,target,up,32,1);
        const auto cutoff=view("explorer-cutoff",aft,target,up,32);
        exhaustFrame=-1;
        const auto changed=[](const auto& a,const auto& b){
            size_t count=0;
            for(size_t i=0;i<a.size();i+=3)
                if(std::abs(int(a[i])-b[i])+std::abs(int(a[i+1])-b[i+1])+std::abs(int(a[i+2])-b[i+2])>12)++count;
            return count;
        };
        const auto relit=changed(frontLit,rimLit);
        {
            const glm::dvec3 site(0,0,6372310);
            const glm::dmat3 level({-1,0,0},{0,0,1},{0,1,0});
            const auto state=HelmTelemetry::Sample(site,level,{0,95,0},6371000);
            const auto panel=[&](const char* name,HelmTelemetry::State data,V thrust=V(0)){
                return view(name,{0,.81f,1.49f},{0,.216f,2.566f},up,47,1,thrust,0,0,
                    {-.43f,.86f,.58f},-1,false,nullptr,false,0,false,false,{},false,-1,false,-1,
                    {},nullptr,{},0,{},data);
            };
            const auto idlePanel=panel("helm-level",state);
            auto off=state;off.powered=false;
            const auto dark=changed(idlePanel,panel("helm-off",off));
            const auto mainOnly=changed(idlePanel,panel("helm-main",state,ahead));
            const auto liftOnly=changed(idlePanel,panel("helm-lift",state,up));
            const glm::dmat3 axes=level*glm::dmat3(glm::rotate(glm::dmat4(1),glm::radians(-69.),glm::dvec3(0,1,0))*
                glm::rotate(glm::dmat4(1),glm::radians(-14.),glm::dvec3(1,0,0))*
                glm::rotate(glm::dmat4(1),glm::radians(38.),glm::dvec3(0,0,1)));
            const auto bank=HelmTelemetry::Sample(site,axes,{125,48,22},6371000);
            const auto turn=changed(idlePanel,panel("helm-bank",bank,{0,.6f,.8f}));
            panel("helm-inverted",HelmTelemetry::Sample(site,glm::dmat3(-level[0],-level[1],level[2]),{0,56,-18},6371000));
            panel("helm-no-reference",{});
            std::cout<<"Helm pixel changes power="<<dark<<" main="<<mainOnly<<" lift="<<liftOnly<<" bank="<<turn<<"\n";
            if(dark<2000 || mainOnly<500 || liftOnly<500 || turn<3000)fail();
        }
        std::cout<<"Explorer pixels changed under reversed light="<<relit<<"\n";
        if(relit<frontLit.size()/300)fail();
        const auto firing=changed(idle,burn),flowing=changed(burn,next),residual=changed(idle,cutoff);
        std::cout<<"Explorer pixels changed under thrust="<<firing<<" in flow="<<flowing<<" after cutoff="<<residual<<"\n";
        if(!cataloguePhotos && (firing<1500 || flowing<100 || residual>firing/10))fail();
        view("explorer-lift",{-14,-4,12},{0,-1,0},up,36,1,up,0,1);
        view("explorer-braking",{-12,4,16},{0,0,1},up,34,1,-ahead);
        const auto hatch=[&](const char* name,float amount){
            return view(name,{.65f,.42f,-9.6f},{0,.02f,-4.8f},up,37,0,ahead,amount);
        };
        const auto closed=hatch("explorer-closed",0);
        const auto partial=hatch("explorer-partial",.5f);
        const auto open=hatch("explorer-open",1);
        if(changed(closed,partial)<1000 || changed(partial,open)<1000)fail();
        view("explorer-cabin",{0,.55f,-4.36f},{0,.21f,2.8f},up,74);
        view("explorer-aft",{.32f,.58f,1.95f},{0,.19f,-4.7f},up,76);
        view("explorer-helm",{-.44f,.51f,-.72f},{0,.13f,2.85f},up,70);
        if(!cataloguePhotos)for(int i=0;i<int(Fleet::models.size());++i){
            const auto& model=Fleet::models[i];
            if(model.kind!=Fleet::Kind::Vehicle)continue;
            const V size=model.halfSize,focus(0,size.y,0);
            const std::string name=std::string("fleet-")+std::to_string(i);
            auto study=[&](const char* suffix,V offset,V vertical,float fov){
                return view((name+suffix).c_str(),focus+offset,focus,vertical,fov,0,ahead,0,0,
                            {-.68f,.86f,.42f},i);
            };
            float side=std::max(size.y,size.z*float(h)/w);
            const auto profile=study("-side",{-8.8f*side,0,0},up,16.5f);
            const auto plan=study("-top",{0,8.2f*size.z,0},ahead,16.5f);
            float distance=4.2f*std::max(size.y+.27f*size.z,.7f*size.z);
            const auto studio=study("-studio",glm::normalize(V(-1,.44f,.83f))*distance,up,36);
            if(changed(profile,plan)<w*h/45 || changed(profile,studio)<w*h/45)fail();
        }
        const auto cabinView=[&](const char* name,bool seated){
            return view(name,{0,.45f,-4.4f},{0,.15f,2.4f},up,74,0,ahead,0,0,{},-1,false,nullptr,false,0,false,seated);
        };
        const auto seatedPixels=changed(cabinView("explorer-empty",false),cabinView("explorer-passengers",true));
        std::cout<<"Passenger pixels="<<seatedPixels<<" suit triangles="<<astronaut.TriangleCount()<<"\n";
        if(seatedPixels<w*h/100)fail();
        auto helmView=[&](const char* name,glm::vec4 sticks,bool holo){
            const auto eye=ExplorerInteraction::CockpitEye();
            return view(name,eye,eye+ExplorerInteraction::CockpitLook(),up,73,0,ahead,0,0,{},-1,false,
                        nullptr,false,0,true,false,sticks,holo);
        };
        const glm::vec4 deflection(-.6f,.88f,.78f,-.5f);
        auto neutral=helmView("helm-analogue",{},false);
        auto tilted=helmView("helm-turned",deflection,false);
        auto projected=helmView("helm-holographic",deflection,true);
        std::cout<<"Stick movement pixels="<<changed(neutral,tilted)<<" projection="<<changed(tilted,projected)<<"\n";
        if(changed(neutral,tilted)<500 || changed(tilted,projected)<500)fail();
        // The hull-only views above cannot detect a missing or rigid pilot hand.
        const auto handView=[&](const char* name,int form){
            return view(name,{.19f,.41f,1.97f},{.48f,.232f,2.04f},up,50,0,ahead,0,0,
                        {},-1,false,nullptr,false,0,true,false,deflection,false,-1,false,form);
        };
        const auto emptyGrip=handView("helm-grip-empty",-1);
        const auto localGrip=handView("helm-grip-local",0);
        const auto crewGrip=handView("helm-grip-crew",1);
        if(changed(emptyGrip,localGrip)<w*h/100 || changed(emptyGrip,crewGrip)<w*h/100)fail();
        view("wayfarer-salon",{0,10.32f,-7.85f},{0,9.28f,-.5f},up,65,0,ahead,0,0,{},-1,false,nullptr,false,0,true);
        view("wayfarer-loading-plan",{-3.5f,10,-5.25f},{-4.99f,9.98f,-9.59f},up,51,0,ahead,0,0,{},-1,false,nullptr,false,0,true);
        view("wayfarer-hangar",{-9,1.25f,-54},{1,1.82f,-23},up,60,0,ahead,1,0,{},-1,false,nullptr,false,0,true);
        view("wayfarer-bow",{49,36,44},{0,2,-29},up,43,0,ahead,0,0,{-.43f,.86f,.58f},-1,false,nullptr,false,0,true);
        view("wayfarer-stern",{-36,24,-106},{0,1,-35},up,44,0,ahead,0,0,{-.45f,.68f,-.61f},-1,false,nullptr,false,0,true);
        view("wayfarer-quarters",{2.3f,9.96f,-10.68f},{4.86f,9.24f,-15.91f},up,58,0,ahead,0,0,{},-1,false,nullptr,false,0,true);
        const auto deck=view("wayfarer-open",{-32,29,-97},{0,0,-36},up,51,0,ahead,1,0,{},-1,false,nullptr,false,0,true);
        const auto gate=view("wayfarer-closed",{-32,29,-97},{0,0,-36},up,51,0,ahead,0,0,{},-1,false,nullptr,false,0,true);
        const float midway=CargoDeck::AdvanceGate(0,true,CargoDeck::gateSeconds*.5f);
        const auto opening=view("wayfarer-opening",{-32,29,-97},{0,0,-36},up,51,0,ahead,midway,0,{},-1,false,nullptr,false,0,true);
        if(changed(deck,gate)<w*h/100 || changed(deck,opening)<w*h/300 || changed(gate,opening)<w*h/300)fail();
        view("meridian-blast-door",{-27,11,-82},{0,2,-62},up,48,0,ahead,midway,0,{-.41f,.74f,-.54f},-1,false,nullptr,false,
             Multiplayer::MeridianHull,true);
        const auto transom=[&](unsigned type,const char* name,float phase){
            return view(name,{-16,10,-91},{0,2,-59},up,46,0,ahead,phase,0,
                        {-.41f,.74f,-.54f},-1,false,nullptr,false,type,true);
        };
        if(changed(transom(Multiplayer::MeridianHull,"meridian-stern",0),
                   transom(Multiplayer::MeridianHull,"meridian-ramp",1))<w*h/60)fail();
        transom(Multiplayer::VesperaHull,"vespera-stern",0);
        transom(Multiplayer::SolsticeHull,"solstice-ramp",1);
        const auto cabinStudy=[&](const char* name,unsigned variant){
            return view(name,{0,.55f,-4.45f},{.25f,.1f,.25f},up,78,0,ahead,0,0,{},-1,false,nullptr,false,variant);
        };
        if(changed(cabinStudy("aurelia",1),cabinStudy("nocturne",2))<w*h/100)fail();
        const auto miner=[&](const char* name,unsigned variant){
            return view(name,{-24,14,-16},{0,0,8},up,37,0,ahead,0,0,{},-1,false,nullptr,false,variant);
        };
        if(changed(miner("prospector",3),miner("borealis",4))<w*h/150)fail();
        view("ranger-exterior",{-20,13,24},{0,0,-1},up,38,0,ahead,0,0,{},-1,false,nullptr,false,Multiplayer::RangerHull);
        view("ranger-interior",{.77f,.53f,-3.92f},{-.22f,.14f,.82f},up,74,0,ahead,0,0,{},-1,false,nullptr,false,Multiplayer::RangerHull);
        view("vesper-interior",PilotSeat::eye,PilotSeat::eye+ExplorerInteraction::CockpitLook(),up,80,0,ahead,0,0,{},-1,true);
        view("vesper-aisle",{0,.48f,-4.42f},{0,.19f,-1.24f},up,77,0,ahead,0,0,{},-1,true);
        view("vesper-lift",{.62f,1.18f,.09f},{0,-.50f,-1.64f},up,78,0,ahead,0,0,{},-1,true);
        for(unsigned v:{3u,4u})
            view(v==3?"prospector-interior":"borealis-interior",{v==3?.93f:-.93f,.57f,-3.62f},
                 {0,.05f,1.5f},up,72,0,ahead,0,0,{},-1,false,nullptr,false,v);
        const V look(0,.25f,1.6f);
        view("vesper-side",{-92,.25f,1.6f},look,up,6.9f,0,ahead,0,0,{},-1,true);
        view("vesper-top",{0,104,1.6f},look,ahead,10.6f,0,ahead,0,0,{},-1,true);
        view("vesper-studio",{-17,11,21},look,up,30,0,ahead,0,0,{},-1,true);
        if(cataloguePhotos){
            std::cout<<"Catalogue DXR checks "<<(success?"PASSED":"FAILED")<<": "<<captures<<" photographs\n";
            return success;
        }
        Multiplayer::ShipState source{},targetShip{};
        source.owner=0;source.fighter=1;source.body=targetShip.body=2;
        targetShip.owner=1;targetShip.position={0,0,43};
        const auto hit=Multiplayer::TracePulse(source,std::span<const Multiplayer::ShipState>(&targetShip,1));
        const V chase(-17,10,-25),aim(0,0,7);
        const auto beforeShot=view("vesper-coast",chase,aim,up,37,0,ahead,0,0,{},-1,true,nullptr,true);
        const auto duringShot=view("vesper-pulse",chase,aim,up,37,0,ahead,0,0,{},-1,true,&hit,true);
        const auto beamPixels=changed(beforeShot,duringShot);
        std::cout<<"Vesper pulse changed pixels="<<beamPixels<<" hit="<<hit.target<<"\n";
        if(hit.target!=1 || beamPixels<400)fail();
        {
            auto escort=source;
            escort.fighter=0;escort.variant=Multiplayer::VigilHull;
            const auto volley=Multiplayer::TracePulse(escort,std::span<const Multiplayer::ShipState>(&targetShip,1));
            if(volley.target!=1)fail();
            view("vigil-pulse",V(-19,13,-29),aim,up,43,0,ahead,0,0,{},-1,false,&volley,true,escort.variant);
        }
        {
            // Keep the observer and foreground ship fixed as the wreck dissipates.
            const auto burst=[&](const char* label,float age){
                return view(label,chase,V(targetShip.position),up,37,0,ahead,0,0,{},-1,true,
                            nullptr,false,0,false,false,{},false,age);
            };
            const auto clear=burst("ship-clear",-1.f);
            const auto early=burst("ship-explosion",.30f);
            const auto late=burst("ship-debris",1.6f);
            const auto expired=burst("ship-expired",FighterEffects::explosionLifetime);
            const auto flash=changed(clear,early),debris=changed(clear,late);
            const auto evolving=changed(early,late),remaining=changed(clear,expired);
            std::cout<<"Ship explosion pixels="<<flash<<" debris="<<debris
                     <<" changed="<<evolving<<" expired="<<remaining<<"\n";
            if(flash<clear.size()/600 || debris<100 || debris>=flash || evolving<flash/2 || remaining>debris/20)fail();
        }
        astronaut.ClearVisitors();
        StartSolarSystem();
#include "AstronautModeChecks.inl"
        const auto earth=starSystem.Position(2,simulationTime);
        starSystem.camera=earth+glm::normalize(-earth)*(1.2*Astronomy::earthRadiusAu);
        {
            // Drain pending focus changes before injecting the Tab and mouse sequence.
            glfwPollEvents();
            const auto menuFrame=[&]{RenderFrame(.016f);};
            const auto press=[&](int key){KeyCallback(window,key,0,GLFW_PRESS,0);};
            const auto releaseTab=[&](){KeyCallback(window,GLFW_KEY_TAB,0,GLFW_RELEASE,0);};
            const auto entry=starSystem.camera;
            const auto front=cameraFront,up=cameraUp;
            const bool oldPack=suitFlight,oldCapture=mouseCaptured;
            cameraFront=glm::vec3(glm::normalize(earth-entry));
            cameraUp=glm::normalize(glm::cross(glm::cross(cameraFront,glm::vec3(0,1,0)),cameraFront));
            press(GLFW_KEY_V);
            if(astronaut.active)fail();
            press(AstronautCommand);
            if(!fallingSuit.FreeFlight() || fallingSuit.body!=2 || starSystem.IsLanded() ||
               glm::distance(entry,starSystem.camera)*Astronomy::metresPerAu>.001 ||
               std::abs(glm::dot(glm::normalize(fallingSuit.position),fallingSuit.velocity))>.001 ||
               std::abs(glm::length(fallingSuit.velocity)-std::sqrt(fallingSuit.mu/glm::length(fallingSuit.position)))>.001)fail();
            press(GLFW_KEY_M);
            capture("suit-orbit",true);
            {
                const auto position=fallingSuit.position,eye=starSystem.camera;
                const auto view=cameraFront;
                const auto selected=starSystem.Selected();
                starSystem.SelectPlanet(3);
                press(GLFW_KEY_G);
                KeyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                press(704);press(705);press(GLFW_KEY_HOME);
                HandleInterfaceCommand(2104,0);
                GoToNavigation(NavigationEntry{.kind=NavigationEntry::Kind::Star,.system=0});
                if(!fallingSuit.FreeFlight() || flight.active || position!=fallingSuit.position ||
                   eye!=starSystem.camera || view!=cameraFront || starSystem.IsFollowing())fail();
                if(selected==StarSystem::NoSelection)starSystem.ClearSelection();else starSystem.SelectPlanet(selected);
            }
            if(!suitMap.visible || suitMap.system || !shipPrompts[4].texture)fail();
            KeyCallback(window,GLFW_KEY_M,0,GLFW_PRESS,GLFW_MOD_ALT);
            if(!suitMap.visible || !suitMap.system)fail();
            press(GLFW_KEY_M);
            capture("eva-gas-coast",false,menuFrame);
            if(!MeteringPack() || !propulsionPrompt.texture || propulsionPrompt.label.find("0.00 kg/s")==std::string::npos)
                fail();
            const double freeSpeed=cameraSpeed,systemSpeed=starSystem.speedAu,power=shipPower;
            ScrollCallback(window,0,-2.);
            press(GLFW_KEY_RIGHT_BRACKET);
            if(cameraSpeed!=freeSpeed || starSystem.speedAu!=systemSpeed || shipPower!=power)fail();
            const auto suitFront=cameraFront;
            // An EVA prop inherits the suit's orbital motion. A second
            // release along the same ray must respect the first object.
            {
                SpawnPlacement target;
                target.id=6;
                if(!FitEvaProp(target))fail();
                else{
                    SpawnEvaProp(target);
                    auto& cargo=surfaceVehicles[cargoSlot];
                    if(!cargo.drifting || !cargo.Snapshot().Drifting() || cargo.velocity!=fallingSuit.velocity ||
                       FitEvaProp(target))fail();
                    auto before=fallingSuit;
                    before.Advance(.05,[&](glm::dvec3){return before.radius;});
                    const auto relative=cargo.position-fallingSuit.position;
                    AdvanceEvaProp(cargo,.05);
                    if(glm::distance(cargo.position-before.position,relative)>.01)fail();
                    DismissVehicle(cargoSlot);
                }
                target.id=PickupMesh::Id(PickupMesh::Kind::Copper);
                if(!FitEvaProp(target))fail();
                else{
                    SpawnEvaProp(target);
                    const auto& ore=surfaceVehicles[cargoSlot];
                    const auto order=ore.spawnOrder;
                    press(GLFW_KEY_F);
                    if(!itemFocus || ore.model!=target.id)fail();
                    finishPickupHold(order,true);
                    capture("eva-held-equipment",false,menuFrame);
                    if(!ore.held || ore.drifting || localPlayer.prop.model!=ore.model ||
                       !(glm::distance(ore.position,fallingSuit.position)<2.25))fail();
                    UseItemControl(ShipAction::DropItem);
                    if(ore.held || !ore.drifting || ore.spawnOrder!=order || ore.velocity!=fallingSuit.velocity)fail();
                    DismissVehicle(cargoSlot);
                }
            }
            // Build a station from the same orbital preview used by the player.
            {
                const auto startPosition=fallingSuit.position;
                const auto suitUp=cameraUp;
                const auto side=glm::normalize(glm::cross(suitFront,suitUp));
                const auto aim=glm::angleAxis(.98f,side);
                cameraFront=aim*suitFront;cameraUp=aim*suitUp;
                const auto stationFront=cameraFront;
                const auto core=fleetSlots.Next();
                BeginPlacement(SpawnCatalog::StationHub,true);
                if(!fleetSlots.IsShip(core) || unattended[core].variant!=Multiplayer::StationHub)fail();
                else{
                    auto& centre=unattended[core];
                    const auto frame=ShipFrame(centre.body,simulationTime);
                    for(unsigned i=0;i<Multiplayer::HubPorts;++i){
                        const auto port=StationDock::Port(centre,i);
                        cameraFront=glm::vec3(frame*glm::normalize(port-startPosition));
                        const auto slot=fleetSlots.Next();
                        BeginPlacement(SpawnCatalog::stationVariants[1+i%3],true);
                        if(!fleetSlots.IsShip(slot) || unattended[slot].stationParent!=centre.owner ||
                           unattended[slot].stationPort!=i){fail();break;}
                    }
                    if(fallingSuit.position!=startPosition)fail();
                    cameraFront=stationFront;
                    const auto oldFov=fieldOfView;
                    fieldOfView=48.f;
                    capture("station-orbit",false,menuFrame);
                    fieldOfView=oldFov;
                    if(DeployedStations()!=13 || DeployedShips(false)!=0)fail();
                    const auto partSlot=std::find_if(unattended.begin(),unattended.end(),[&](const auto& s){
                        return s.stationParent==centre.owner && !s.stationPort;
                    });
                    if(partSlot==unattended.end())fail();
                    else{
                        auto& part=*partSlot;
                        if(!ChangeMooring(part,WorldShips()) || part.Moored() ||
                           !ChangeMooring(part,WorldShips()) || !part.Moored())fail();
                        const auto drop=fallingSuit;
                        const auto oldStyle=astronaut.style;
                        const auto kit=soloKit;
                        const auto account=offlineWallet;
                        const auto third=cabin.thirdPerson;
                        cabin.thirdPerson=false;
                        fallingSuit.position=centre.position+glm::dmat3(centre.axes)*glm::dvec3(0,26,332);
                        fallingSuit.velocity=centre.velocity;
                        auto lift=[&]{KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,GLFW_MOD_ALT);};
                        lift();
                        if(!concourse.Inside() || !centre.gravity || CanMineGround())fail();
                        capture("station-concourse",false,menuFrame);
                        const auto startHeight=fallingSuit.boots.pelvis.y;
                        press(GLFW_KEY_SPACE);
                        double peak=startHeight;
                        for(int frame=0;frame<120;++frame){
                            WalkHub(centre,1.f/60,{},false);
                            peak=std::max(peak,fallingSuit.boots.pelvis.y);
                        }
                        if(peak<startHeight+.12 || fallingSuit.boots.suit.Airborne() ||
                           std::abs(fallingSuit.boots.pelvis.y-startHeight)>.08)fail();
                        CycleVehicle(false,6);
                        const auto& box=surfaceVehicles[cargoSlot];
                        if(!box.cabinProp || box.deck.owner!=centre.owner || std::abs(box.deck.position.y)>.003)fail();
                        const auto origin=HubDeck::Flat(fallingSuit.boots.pelvis);
                        const auto path=HubDeck::Flat(box.deck.position)-origin;
                        if(glm::distance(origin,MoveAmongHubProps(origin,fallingSuit.boots.pelvis.y,path))>=glm::length(path))fail();
                        CycleVehicle(true);
                        checkDeckPickup();
                        {
                            const auto id=PickupMesh::Id(PickupMesh::Kind::Catalogue);
                            const auto& item=surfaceVehicles[cargoSlot];
                            const auto front=cameraFront;
                            cameraFront=fallingSuit.boots.view[2];
                            CycleVehicle(false,id);
                            if(item.model!=id || !item.cabinProp || !CanReachItem())return false;
                            const bool restoreView=cabin.thirdPerson;
                            cabin.thirdPerson=true;
                            UseItemControl(ShipAction::ReadCatalogue);
                            if(!item.held || !catalogue.open || cabin.thirdPerson)return false;
                            capture("catalogue-open",false,menuFrame);
                            if(!panels.program || book.cache[0].spread!=0)fail();
                            ScrollCallback(window,0,1);
                            if(catalogue.turn)fail();
                            if(ShipCatalogue::PageCount()>=4){
                                ScrollCallback(window,0,-1);
                                catalogue.Advance(.17f);
                                capture("catalogue-turn",false,menuFrame);
                                catalogue.Advance(.6f);
                                if(catalogue.spread!=1)fail();
                                capture("catalogue-next",false,menuFrame);
                                KeyCallback(window,GLFW_KEY_LEFT,0,GLFW_PRESS,0);
                                catalogue.Advance(.6f);
                                if(catalogue.spread)fail();
                            }
                            const auto& pages=ShipCatalogue::Pages();
                            auto indexKey=[&](int key,int mods=0){KeyCallback(window,key,0,GLFW_PRESS,mods);};
                            indexKey(GLFW_KEY_TAB);
                            auto& index=book.index;
                            capture("catalogue-index",false,menuFrame);
                            if(!index.open || !index.texture || index.matches.size()!=pages.size())fail();
                            indexKey(GLFW_KEY_M,GLFW_MOD_CONTROL);
                            if(index.matches.empty() || index.matches.size()>=pages.size())fail();
                            indexKey(GLFW_KEY_DELETE);
                            indexKey(GLFW_KEY_S,GLFW_MOD_CONTROL);
                            if(index.matches.empty() || index.matches.size()>=pages.size())fail();
                            indexKey(GLFW_KEY_DELETE);
                            for(char c:std::string("vigil"))AppendChat(c);
                            capture("catalogue-search",false,menuFrame);
                            if(index.matches.size()!=1 || pages[index.matches.front()].id!="vigil")fail();
                            indexKey(GLFW_KEY_ENTER);
                            if(index.open || pages[catalogue.spread].id!="vigil")fail();
                            indexKey(GLFW_KEY_TAB);
                            indexKey(GLFW_KEY_DELETE);
                            indexKey(GLFW_KEY_ESCAPE);
                            if(!catalogue.open || index.open)fail();
                            const int selectedShip=catalogue.spread;
                            indexKey(GLFW_KEY_B);
                            capture("catalogue-blueprint",false,menuFrame);
                            if(catalogue.view!=ShipCatalogue::Reader::Blueprint || book.plateSpread!=selectedShip)fail();
                            ScrollCallback(window,0,-1);
                            if(catalogue.spread!=selectedShip+1 || catalogue.turn)fail();
                            indexKey(GLFW_KEY_LEFT);
                            indexKey(GLFW_KEY_ESCAPE);
                            if(!catalogue.open || catalogue.spread!=selectedShip || catalogue.view!=ShipCatalogue::Reader::Book)fail();
                            catalogue.spread=0;
                            indexKey(GLFW_KEY_2);
                            capture("catalogue-interior",false,menuFrame);
                            if(book.plateSpread!=0 || book.plateView!=ShipCatalogue::Reader::Interior)fail();
                            for(int i=1;i<=int(pages.front().extraInteriors.size());++i){
                                indexKey(GLFW_KEY_2);
                                const auto label="catalogue-interior-"+std::to_string(i+1);
                                capture(label.c_str(),false,menuFrame);
                                if(book.plateSpread!=0 || book.platePhoto!=i || catalogue.view!=ShipCatalogue::Reader::Interior)fail();
                            }
                            indexKey(GLFW_KEY_RIGHT);
                            if(catalogue.spread!=1 || catalogue.photo || catalogue.turn)fail();
                            indexKey(GLFW_KEY_ESCAPE);
                            for(int spread=0;spread<int(pages.size());++spread){
                                const auto& page=pages[spread];
                                catalogue.spread=spread;
                                auto validateImage=[&](const std::string& name){
                                    Gdiplus::Bitmap bitmap((ShipCatalogue::Manifest().parent_path()/name).c_str());
                                    if(bitmap.GetLastStatus()!=Gdiplus::Ok || bitmap.GetWidth()<960 ||
                                       bitmap.GetWidth()*9!=bitmap.GetHeight()*16){
                                        std::cerr<<"Missing or invalid catalogue image "<<name<<"\n";fail();
                                    }
                                };
                                validateImage(page.exterior);
                                validateImage(page.interior);
                                validateImage(page.BlueprintFile());
                                for(const auto& photo:page.extraInteriors)validateImage(photo);
                                const auto label="catalogue-"+page.id;
                                capture(label.c_str(),false,menuFrame);
                                if(book.cache[catalogue.spread%2].spread!=catalogue.spread)fail();
                            }
                            catalogue.spread=0;
                            KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
                            if(catalogue.open || !cabin.thirdPerson || !item.held)fail();
                            cabin.thirdPerson=restoreView;
                            UseItemControl(ShipAction::DropItem);
                            if(item.held || !item.cabinProp)fail();
                            DismissVehicle(cargoSlot);
                            cameraFront=front;
                            std::cout<<"Spawned, read, turned and dropped the ship catalogue on the hub\n";
                        }
                        {
                            // Sample both cars on the same 44-second station clock.
                            // WalkHub drives the camera, crew attachment and platform
                            // from the same sample even during a slow capture.
                            auto& rider=fallingSuit.boots;
                            const auto stand=[&](glm::dvec3 feet,glm::vec3 gaze,int car,double t){
                                concourse.liftCar=car;concourse.deckY=feet.y;
                                rider.pelvis=feet+glm::dvec3(0,rider.suit.Height(),0);
                                cameraFront=rider.view*glm::normalize(gaze);
                                concourse.playbackSeconds=t;
                                WalkHub(centre,0,{},false);
                                concourse.noticeUntil=0;
                            };
                            const bool third=cabin.thirdPerson;
                            cabin.thirdPerson=false;
                            stand({0,0,8.7},{0,.06f,-1},-1,0);
                            capture("station-atrium",false,menuFrame);
                            stand({0,0,3.5},{0,-.09f,-1},HubLift::central,0);
                            const auto ride=[&](int id,int start,int stop){
                                for(int tick=1;tick<=30*(stop-start);++tick){
                                    const double t=start+tick/30.;
                                    const auto last=rider.pelvis;
                                    concourse.playbackSeconds=t;
                                    WalkHub(centre,1.f/30,{},false);
                                    if(concourse.liftCar!=id || glm::distance(last,rider.pelvis)>.30 ||
                                       std::abs(rider.pelvis.y-rider.suit.Height()-HubLift::Sample(id,t).y)>.001){
                                        std::cerr<<"Lost station lift "<<id<<" at "<<t<<" s\n";fail();break;
                                    }
                                }
                            };
                            ride(HubLift::central,0,8);
                            capture("station-flowers",false,menuFrame);
                            ride(HubLift::central,8,11);
                            cameraFront=rider.view*glm::normalize(glm::vec3(.65f,0,1));
                            capture("station-garden",false,menuFrame);
                            ride(HubLift::central,11,22);
                            stand({6.4,16,1.4},{1,.02f,-.3f},-1,0);
                            capture("station-express",false,menuFrame);
                            stand({11,16,0},{-1,.07f,.5f},HubLift::express,0);
                            ride(HubLift::express,0,22);
                            capture("station-crown",false,menuFrame);
                            if(concourse.deckY!=HubLift::crown || AtStationAirlock() || HubFixtureLabel())fail();
                            cabin.thirdPerson=third;
                            concourse.playbackSeconds.reset();
                            concourse.liftCar=-1;
                            concourse.deckY=HubLift::command;
                            std::cout<<"Hub atrium, garden, command and crown lift rides checked\n";
                        }
                        {
                            const auto slot=fleetSlots.Next();
                            if(slot>=unattended.size())fail();
                            else{
                                auto& ship=unattended[slot];
                                ship={};ship.owner=LocalShipId(slot);ship.body=centre.body;ship.system=centre.system;
                                ship.position=centre.position+glm::dmat3(centre.axes)*glm::dvec3(440,480,860);
                                ship.velocity=centre.velocity-glm::dmat3(centre.axes)*glm::dvec3(11,7,65);
                                ship.fighter=1;
                                fleetSlots.Add(slot,true);
                                const auto desk=HubCommand::desks[1];
                                fallingSuit.boots.pelvis=HubDeck::Lift(desk+HubDeck::Point(0,1.92),HubLift::command+.88);
                                cameraFront=fallingSuit.boots.view*glm::vec3(0,0,-1);
                                WalkHub(centre,0,{},false);
                                capture("station-command-deck",false,menuFrame);
                                press(GLFW_KEY_F);
                                if(!InteractionView() || ShipControls(false)!=ShipAction::StationAccess)fail();
                                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                                if(concourse.kiosk!=HubCommand::panel || concourse.track!=ship.owner)fail();
                                press(GLFW_KEY_ENTER);
                                if(HubTarget(centre.owner)!=Multiplayer::MaxShips)fail();
                                press(GLFW_KEY_Y);
                                UpdateHubBatteries();
                                if(HubTarget(centre.owner)!=ship.owner || ship.health!=1-Multiplayer::PulseDamage)fail();
                                capture("station-command-radar",false,menuFrame);
                                press(GLFW_KEY_BACKSPACE);
                                if(HubTarget(centre.owner)!=Multiplayer::MaxShips)fail();
                                press(GLFW_KEY_E);
                                if(concourse.kiosk!=-1)fail();
                                ForgetShip(slot);
                            }
                        }
                        concourse.deckY=0;
                        auto visit=[&](int index){
                            fallingSuit.boots.pelvis=HubDeck::Lift(HubDeck::axes[index]*9.,.88);
                            cameraFront=fallingSuit.boots.view*glm::vec3(HubDeck::Lift(HubDeck::axes[index],0));
                            WalkHub(centre,0,{},false);
                            press(GLFW_KEY_F);
                            if(!InteractionView() || concourse.kiosk>=0 || ShipControls(false)!=ShipAction::StationAccess)fail();
                            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                            if(concourse.kiosk!=index)fail();
                        };
                        offlineWallet.credits=50000;
                        visit(0);
                        capture("station-dealer",false,menuFrame);
                        press(GLFW_KEY_ENTER);
                        if(offlineWallet.credits!=50000 || DeployedShips(false))fail();
                        ForgetShip(Multiplayer::ShipSlot(part.owner));
                        press(GLFW_KEY_ENTER);
                        if(offlineWallet.credits!=36000 || concourse.route!=0 || DeployedShips(false)!=1)fail();
                        capture("station-route",false,menuFrame);
                        visit(1);
                        astronaut.visorRaised=false;
                        press(GLFW_KEY_ENTER);
                        if(offlineWallet.credits!=36000 || concourse.kiosk!=1)fail();
                        astronaut.visorRaised=true;
                        press(GLFW_KEY_ENTER);
                        visit(2);press(GLFW_KEY_ENTER);
                        astronaut.visorRaised=false;
                        visit(9);press(GLFW_KEY_ENTER);
                        if(StrideScale()<=1.f || soloKit.service<=glfwGetTime() || offlineWallet.credits!=35968)fail();
                        visit(11);press(GLFW_KEY_ENTER);
                        if(concourse.route!=0)fail();
                        visit(7);
                        if(concourse.selection==0)press(GLFW_KEY_DOWN);
                        press(GLFW_KEY_ENTER);
                        if(astronaut.style!=AstronautMesh::Style::Woman)fail();
                        visit(5);press(GLFW_KEY_V);
                        capture("station-try-on",false,menuFrame);
                        if(offlineWallet.credits!=35968 || (StationOutfit()&6)!=0)fail();
                        press(GLFW_KEY_V);press(GLFW_KEY_ENTER);
                        visit(6);press(GLFW_KEY_DOWN);press(GLFW_KEY_ENTER);
                        visit(4);press(GLFW_KEY_DOWN);press(GLFW_KEY_ENTER);
                        visit(3);press(GLFW_KEY_ENTER);
                        visit(7);press(GLFW_KEY_DOWN);press(GLFW_KEY_ENTER);
                        if(!astronaut.visorRaised || (StationOutfit()&6)!=2)fail();
                        cabin.thirdPerson=true;
                        capture("station-outfit",false,menuFrame);
                        // Let the feet and torso turn fully toward the pod.
                        for(int n=0;n<24;++n)WalkHub(centre,.05f,{},false);
                        visit(7);press(GLFW_KEY_V);
                        if(!concourse.fitting)fail();
                        capture("station-fitting",false,menuFrame);
                        press(GLFW_KEY_UP);
                        if(astronaut.style!=AstronautMesh::Style::Woman)fail();
                        press(GLFW_KEY_ENTER);
                        if(astronaut.style!=AstronautMesh::Style::Man)fail();
                        concourse.noticeUntil=0;
                        capture("station-fitting-alt",false,menuFrame);
                        const auto priorCredits=offlineWallet.credits;
                        for(unsigned body=0;body<2;++body){
                            if(body)press(GLFW_KEY_DOWN);
                            press(GLFW_KEY_H);
                            if(concourse.fitting!=Concourse::Hair || concourse.haircut!=0)fail();
                            capture(body?"station-portrait-female":"station-portrait-male",false,menuFrame);
                            press(GLFW_KEY_A);
                            for(unsigned index=0;index<CrewStyles::Count;++index){
                                if(concourse.haircut!=index || astronaut.Haircut(body)!=0)fail();
                                const auto label=std::string(body?"station-hair-female-":"station-hair-male-")+std::to_string(index);
                                capture(label.c_str(),false,menuFrame);
                                press(GLFW_KEY_S);
                            }
                            press(GLFW_KEY_UP);
                            if(concourse.haircut!=CrewStyles::Count-1)fail();
                            press(GLFW_KEY_ESCAPE);
                            if(concourse.fitting!=Concourse::CloseUp || astronaut.Haircut(body)!=0)fail();
                            press(GLFW_KEY_H);
                            press(GLFW_KEY_DOWN);
                            if(body)press(GLFW_KEY_DOWN);
                            press(GLFW_KEY_ENTER);
                            if(astronaut.Haircut(body)!=body+1 || unsigned(astronaut.style)!=body ||
                               priorCredits!=offlineWallet.credits)fail();
                            press(GLFW_KEY_H);
                            capture(body?"station-hair-female-helmet":"station-hair-male-helmet",false,menuFrame);
                        }
                        if(astronaut.Haircut(0)!=1 || astronaut.Haircut(1)!=2)fail();
                        press(GLFW_KEY_UP);
                        press(GLFW_KEY_ENTER);
                        concourse.noticeUntil=0;
                        press(GLFW_KEY_V);
                        if(concourse.fitting!=Concourse::BaseLayer)fail();
                        capture("station-underlayer",false,menuFrame);
                        press(GLFW_KEY_DOWN);
                        if(astronaut.style!=AstronautMesh::Style::Man || concourse.selection!=1)fail();
                        capture("station-underlayer-alt",false,menuFrame);
                        press(GLFW_KEY_A);
                        if(std::abs(concourse.turn+glm::radians(45.f))>.001f)fail();
                        capture("station-tailoring",false,menuFrame);
                        press(GLFW_KEY_D);
                        if(std::abs(concourse.turn)>.001f)fail();
                        press(GLFW_KEY_DOWN);
                        if(concourse.fitting!=Concourse::CloseUp)fail();
                        press(GLFW_KEY_ESCAPE);
                        if(concourse.fitting || concourse.kiosk>=0)fail();
                        visit(8);press(GLFW_KEY_ENTER);
                        if((StationOutfit()&128)==0 || offlineWallet.credits!=33928)fail();
                        cabin.thirdPerson=false;
                        for(int id:{0,1,3,6}){
                            const auto& item=HubRooms::fixtures[id];
                            const auto p=HubDeck::Flat(item.point)+item.facing*(id<=1?1.82:1.12);
                            fallingSuit.boots.pelvis=HubDeck::Lift(p,.91);
                            cameraFront=fallingSuit.boots.view*glm::vec3(HubDeck::Lift(-item.facing,0));
                            WalkHub(centre,0,{},false);
                            if(!HubFixtureLabel())fail();
                            if(id==1)capture("station-medical",false,menuFrame);
                            const auto previousMode=baseLook[Appearance::Mode];
                            if(id==0){
                                // Raising the visor is sufficient at a counter, never in bed.
                                press(GLFW_KEY_E);
                                if(concourse.fixture>=0)fail();
                                baseLook[Appearance::Mode]=1;FitAppearance();
                            }
                            press(GLFW_KEY_E);
                            if(id==6){if(concourse.fixture>=0 || Kit().drink<=glfwGetTime())fail();continue;}
                            if(concourse.fixture!=id)fail();
                            for(int frame=0;frame<200;++frame)WalkHub(centre,1.f/60,{},false);
                            press(GLFW_KEY_E);
                            if(concourse.fixture>=0 || glm::distance(p,HubDeck::Flat(fallingSuit.boots.pelvis))>.01)fail();
                            if(id==0){baseLook[Appearance::Mode]=previousMode;FitAppearance();}
                        }
                        fallingSuit.boots.pelvis={0,.88,33};
                        cameraFront=fallingSuit.boots.view*glm::normalize(glm::vec3(0,.14f,1));
                        concourse.noticeUntil=0;
                        WalkHub(centre,0,{},false);
                        capture("station-lift",false,menuFrame);
                        // Exercise every shortcut. At a fixed orbital instant
                        // the world position must stay continuous, including
                        // both changes of moving frame at the open doors.
                        auto ride=[&](int key,bool toShip){
                            const auto position=[&]{
                                return pilot.Active()?pilot.position+heading*glm::dvec3(cabin.Pelvis()):fallingSuit.position;
                            };
                            auto previous=position();
                            if(key==GLFW_KEY_F){
                                press(key);
                                if(!InteractionView() || ShipControls(false)!=ShipAction::StationAccess)fail();
                                KeyCallback(window,key,0,GLFW_RELEASE,0);
                            }else if(key==GLFW_KEY_UNKNOWN)lift();
                            else press(key);
                            if(glm::distance(previous,position())>.03)fail();
                            bool sealed=false;
                            for(int tick=0;tick<1800;++tick){
                                if(pilot.Active())WalkShip(1.f/60,{},false);
                                else WalkHub(centre,1.f/60,{},false);
                                if(glm::distance(previous,position())>1.5){fail();break;}
                                previous=position();
                                if(concourse.InTransit() && concourse.progress>.1 && concourse.progress<.9){
                                    if(concourse.shutter<1)fail();
                                    sealed=true;
                                }
                                if(sealed && (toShip?pilot.Active():concourse.Inside() && !concourse.InTransit()))return;
                            }
                            fail();
                        };
                        ride(GLFW_KEY_E,true);
                        if(!pilot.Active() || !cabin.walking || pilot.stationParent!=centre.owner ||
                           !astronaut.visorRaised || (StationOutfit()&6)!=2)fail();
                        press(VisorCommand);
                        if(astronaut.visorRaised || (StationOutfit()&6)!=2)fail();
                        ride(GLFW_KEY_UNKNOWN,false);
                        if(!concourse.Inside() || pilot.Active())fail();
                        // Walk all the way to the numbered pressure doors,
                        // beyond the old interaction radius on the floor.
                        fallingSuit.boots.pelvis={0,.88,36.5};
                        cameraFront=fallingSuit.boots.view[2];
                        WalkHub(centre,0,{},false);
                        bool crossed=false;
                        for(int frame=0;frame<1200 && concourse.Inside();++frame){
                            const auto previous=fallingSuit.position;
                            WalkHub(centre,1.f/60,{0,1},false);
                            if(concourse.Inside() && glm::distance(previous,fallingSuit.position)>1.5)fail();
                            if(concourse.InTransit() && concourse.progress>.45 && !crossed){
                                crossed=true;
                                capture("station-passage",false,menuFrame);
                            }
                        }
                        if(!crossed)fail();
                        if(!pilot.Active() || !AtStationAirlock() || pilot.stationParent!=centre.owner)fail();
                        cameraFront=-shipAxes[2];
                        for(int frame=0;frame<90 && pilot.Active();++frame)WalkShip(1.f/60,{0,1},false);
                        if(!concourse.InTransit())fail();
                        for(int frame=0;frame<1200 && concourse.InTransit();++frame)
                            WalkHub(centre,1.f/60,{0,1},false);
                        if(!concourse.Inside() || concourse.InTransit() || !AtStationAirlock())fail();
                        ride(GLFW_KEY_Y,true);
                        if(!pilot.Active() || !AtStationAirlock())fail();
                        ride(GLFW_KEY_F,false);
                        if(!concourse.Inside() || pilot.Active())fail();
                        fallingSuit.boots.pelvis={1.3,.88,33};
                        WalkHub(centre,0,{},false);
                        ride(GLFW_KEY_F,true);
                        if(!pilot.Active() || !AtStationAirlock())fail();
                        ride(GLFW_KEY_E,false);
                        if(!concourse.Inside() || pilot.Active())fail();
                        fallingSuit.boots.pelvis={0,.88,33};
                        lift();
                        if(concourse.Inside() || !fallingSuit.Active() || fallingSuit.boots.Locked())fail();
                        fallingSuit=drop;astronaut.style=oldStyle;soloKit=kit;offlineWallet=account;
                        cabin.thirdPerson=third;fieldOfView=oldFov;
                        UpdateDropView();
                    }
                }
                cameraFront=suitFront;cameraUp=suitUp;
                for(unsigned i=0;i<cargoSlot;++i)if(fleetSlots.IsShip(i))ForgetShip(i);
            }
            // Use the actual EVA callbacks with two ships. The cargo gate is
            // almost 60 m behind the second hull's origin, clear of the first.
            {
                const auto startingSuit=fallingSuit;
                const auto startingUp=cameraUp;
                const bool third=cabin.thirdPerson;
                const auto first=fleetSlots.Next();
                DeployShip(false,false,0);
                cameraFront=glm::angleAxis(1.57f,cameraUp)*suitFront;
                const auto second=fleetSlots.Next();
                DeployShip(false,true,Multiplayer::VesperaHull);
                if(!fleetSlots.IsShip(first) || !fleetSlots.IsShip(second) || first==second)fail();
                else{
                    const auto approach=[&](const Multiplayer::ShipState& s,glm::dvec3 point){
                        const auto axes=glm::mat3(ShipFrame(s.body,simulationTime))*s.axes;
                        cameraFront=axes[2];cameraUp=axes[1];
                        fallingSuit.position=s.position+glm::dmat3(s.axes)*point;
                        fallingSuit.velocity=s.velocity;
                        UpdateDropView();
                    };
                    const auto& scout=unattended[first];
                    const auto& yacht=unattended[second];
                    approach(yacht,{0,-.7,-73.});
                    cabin.thirdPerson=true;
                    press(GLFW_KEY_F);
                    contextSearch.started-=.5;
                    contextSearch.next=0;
                    menuFrame();
                    contextSearch.next=0;
                    capture("eva-vespera-blast-door",true);
                    if(!surfacePad.focused || surfacePad.ship!=yacht.owner || !surfacePad.blastDoor ||
                       ShipControls(false)!=ShipAction::BlastDoor)fail();
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                    if(!yacht.cargoOpen || yacht.open || scout.open || !suitFlight || InteractionView() || !cabin.thirdPerson)fail();
                    if(yacht.GateReady() || yacht.GateOpening()>.02f)fail();
                    for(int i=0;i<55;++i)AdvanceUnattended(.05f);
                    if(std::abs(yacht.GateOpening()-.5f)>.01f || yacht.GateReady())fail();
                    approach(yacht,{0,-.7,-77.});
                    capture("eva-vespera-blast-door-opening",true);
                    approach(scout,{0,-.18,-5.6});
                    press(GLFW_KEY_E);
                    if(!evaDoorPress || !scout.open || scout.rampEnabled || yacht.open || !suitFlight)fail();
                    KeyCallback(window,GLFW_KEY_E,0,GLFW_RELEASE,0);
                    if(evaDoorPress)fail();
                }
                for(unsigned i=0;i<cargoSlot;++i)if(fleetSlots.IsShip(i))ForgetShip(i);
                fallingSuit=startingSuit;cameraFront=suitFront;cameraUp=startingUp;cabin.thirdPerson=third;
                UpdateDropView();
            }
            // Record the position after the station frame has advanced the
            // orbit. Subsequent placements must not move the observer.
            const auto suitPosition=fallingSuit.position;
            const auto roofSlot=fleetSlots.Next();
            for(int i=0;i<4;++i){
                cameraFront=glm::angleAxis(float(i)*1.56f,cameraUp)*suitFront;
                BeginPlacement(SpawnCatalog::Ship);
                if(i==3){
                    if(placement.Active())fail();
                    break;
                }
                if(!placement.orbital || !FitOrbitalShip(placement)){fail();break;}
                placement.valid=true;
                const auto slot=fleetSlots.Next();
                ConfirmPlacement();
                if(!fleetSlots.IsShip(slot) || unattended[slot].grounded ||
                   unattended[slot].velocity!=fallingSuit.velocity || pilot.Active())fail();
            }
            if(DeployedShips(false)!=3 || DeployedShips(true) || fallingSuit.position!=suitPosition)fail();
            // Disengage the flight pack while facing into a moving roof.
            // The suit initially has a shoulder against it, not its soles.
            if(const auto slot=roofSlot;slot<unattended.size() && fleetSlots.IsShip(slot)){
                const auto& hull=unattended[slot];
                const auto frame=glm::mat3(ShipFrame(hull.body,simulationTime))*hull.axes;
                const auto restorePack=orbitAutoPack;
                fallingSuit.position=hull.position+glm::dmat3(hull.axes)*glm::dvec3(.32,2.18,.3);
                fallingSuit.velocity=hull.velocity;
                cameraFront=-frame[1];cameraUp=frame[2];
                press(GLFW_KEY_C);
                for(int i=0;i<20;++i){
                    const auto before=hull;
                    AdvanceUnattended(1.f/60);
                    AdvanceDrop(1.f/60,{before});
                }
                if(suitFlight || fallingSuit.boots.owner!=int(hull.owner) ||
                   glm::dot(cameraUp,frame[1])<.95f || glm::distance(fallingSuit.velocity,hull.velocity)>.3)fail();
                press(GLFW_KEY_C);
                if(!suitFlight || fallingSuit.boots.Locked())fail();
                orbitAutoPack=restorePack;
            }
            for(unsigned i=0;i<cargoSlot;++i)if(fleetSlots.IsShip(i))ForgetShip(i);
            if(!ShipQuotaAvailable(false,true))fail();
            cameraFront=suitFront;
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            if(!fallingSuit.Active())fail();
            press(1453);
            if(suitMap.visible || fallingSuit.Active() || astronaut.active || suitFlight!=oldPack)fail();
            if(mouseCaptured!=oldCapture)SetMouseCaptured(oldCapture);
            starSystem.camera=entry;
            cameraFront=front;cameraUp=up;
            SyncCameraAngles();
            press(GLFW_KEY_TAB);
            if(!spawnMenu.open || mouseCaptured)return false;
            const auto* entries=spawnMenu.entries.data();
            releaseTab();
            if(spawnMenu.open)fail();
            press(GLFW_KEY_TAB);
            AppendChat('q');
            releaseTab();
            if(!spawnMenu.open || spawnMenu.query!="q")fail();
            press(GLFW_KEY_ESCAPE);
            press(GLFW_KEY_TAB);
            if(spawnMenu.entries.data()!=entries || !spawnMenu.query.empty())fail();
            capture("spawn-menu",false,menuFrame);
            if(!spawnHud.texture || spawnHud.dirty)fail();
            spawnMenu.Choose(SpawnCatalog::Stations);
            spawnHud.dirty=true;
            capture("spawn-stations",false,menuFrame);
            spawnMenu.Choose(SpawnCatalog::All);
            spawnHud.dirty=true;
            const auto speed=starSystem.speedAu;
            ScrollCallback(window,0,-1);
            if(starSystem.speedAu!=speed || spawnMenu.topRow!=1)fail();
            press(GLFW_KEY_DELETE);
            int width,height;
            glfwGetWindowSize(window,&width,&height);
            const SpawnPanel::Layout grid(width-scenePanel.Width(),height,GetDpiForWindow(inputWindow));
            const auto click=[&](Gdiplus::RectF r){
                const double x=grid.x+(r.X+r.Width*.5)*grid.w/grid.width;
                const double y=grid.y+(r.Y+r.Height*.5)*grid.h/grid.height;
                SpawnMouse(GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,x,y);
                SpawnMouse(GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,x,y);
            };
            click(grid.Button(SpawnPanel::Search));
            releaseTab();
            if(!spawnMenu.open || spawnHud.held)fail();
            click(grid.Category(SpawnCatalog::Gear));
            if(spawnMenu.group!=SpawnCatalog::Gear || !PickupMesh::IsItem(spawnMenu.Selected()))fail();
            capture("spawn-equipment",false,menuFrame);
            press(GLFW_KEY_DELETE);
            for(char c:std::string("#ship xyz"))AppendChat(c);
            press(GLFW_KEY_ENTER);
            if(!spawnMenu.open || !spawnMenu.hits.empty() || pilot.Active())fail();
            press(GLFW_KEY_ESCAPE);
            if(spawnMenu.open)fail();
            press(GLFW_KEY_TAB);
            click(grid.Tile(0));
            if(spawnMenu.open)fail();
        }
        if(!pilot.Active() || pilot.grounded || pilot.body!=2)return false;
        {
            const auto range=chaseRange;
            const bool viewBefore=cockpitView,drift=pilot.inertial;
            const double freeSpeed=cameraSpeed,systemSpeed=starSystem.speedAu,limit=pilot.speedLimit;
            cockpitView=true;pilot.inertial=false;
            ScrollCallback(window,0,-4.5);
            if(std::abs(shipPower-.775)>1e-6)fail();
            cockpitView=false;pilot.inertial=true;
            ScrollCallback(window,0,-.5);
            if(std::abs(shipPower-.75)>1e-6 || pilot.speedLimit!=limit || chaseRange!=range)fail();
            capture("pilot-power",false,[&]{RenderFrame(.016f);});
            if(shipPowered?glass.power!=75:propulsionPrompt.label.find("75%")==std::string::npos)fail();
            const bool powered=shipPowered,focus=isFocused,fighter=fighterHull;
            shipPowered=true;cockpitView=true;
            speedToastUntil=0;
            const auto glassFrame=[&]{RenderFrame(.016f);};
            const auto composite=capture("flight-glass",false,glassFrame);
            if(!glass.atlas || glass.power!=75 || glass.mesh.empty() || shipFocus)fail();
            {
                const auto oldVariant=shipVariant;
                const auto oldLoad=pilot.load;
                shipVariant=Multiplayer::NacreHull;
                auto nf=heading[2],nu=heading[1];
                if(FollowDock(0,nf,nu) || pilot.load.fixedKg!=72000 || pilot.load.driveN!=5300000 ||
                   HasPulseBank() || pilot.AmbientDensity(glm::length(pilot.position))!=0)fail();
                sceneCacheValid=false;
                capture("nacre-glass",false,glassFrame);
                const auto orbitPosition=pilot.position,orbitVelocity=pilot.velocity;
                pilot.position=glm::normalize(orbitPosition)*(pilot.radius+8500.);
                pilot.velocity=glm::normalize(orbitVelocity)*135.;
                if(!(pilot.AmbientDensity(glm::length(pilot.position))>0.))fail();
                sceneCacheValid=false;
                capture("nacre-air",false,glassFrame);
                pilot.position=orbitPosition;pilot.velocity=orbitVelocity;
                pilot.load=oldLoad;shipVariant=oldVariant;
                std::cout<<"Checked Nacre flight load, orbital vacuum and atmospheric density\n";
            }
            {
                const auto oldVariant=shipVariant;
                const auto original=pilot;
                const auto oldHeading=heading;
                const auto oldAxes=shipAxes;
                const auto oldFront=cameraFront,oldUp=cameraUp;
                const auto oldEye=starSystem.camera;
                shipVariant=Multiplayer::KiteHull;
                auto nf=heading[2],nu=heading[1];
                if(FollowDock(0,nf,nu) || pilot.load.fixedKg!=10500 || pilot.load.driveN!=2060000 ||
                   HasPulseBank())fail();
                sceneCacheValid=false;
                capture("kite-recovery",false,glassFrame);
                shipVariant=Multiplayer::CirrusHull;
                if(FollowDock(0,nf,nu) || pilot.load.fixedKg!=25500 || pilot.load.driveN!=3550000 ||
                   HasPulseBank())fail();
                sceneCacheValid=false;
                capture("cirrus-vacuum",false,glassFrame);
                shipVariant=Multiplayer::SiroccoHull;
                if(FollowDock(0,nf,nu) || pilot.load.fixedKg!=27800 || pilot.load.driveN!=3920000 ||
                   HasPulseBank())fail();
                sceneCacheValid=false;
                capture("sirocco-vacuum",false,glassFrame);
                shipVariant=Multiplayer::KingfisherHull;
                if(FollowDock(0,nf,nu) || pilot.load.fixedKg!=64000 || pilot.load.driveN!=5100000 ||
                   HasPulseBank())fail();
                const auto depth=[&](glm::dvec3 p){
                    return starSystem.WaterDepth(pilot.body,glm::vec3(p),simulationTime);
                };
                // Find the Pacific shoreline and fly a short transect into it.
                const auto coast=[](double lon){
                    const double lat=glm::radians(36.75);
                    return glm::dvec3(std::cos(lat)*std::cos(glm::radians(lon)),std::sin(lat),
                                      -std::cos(lat)*std::sin(glm::radians(lon)));
                };
                auto sea=coast(-123.),land=coast(-117.);
                if(depth(sea)<=0 || depth(land)>0)fail();
                for(int i=0;i<18;++i){
                    const auto mid=glm::normalize(sea+land);
                    if(depth(mid)>0)sea=mid;else land=mid;
                }
                const auto west=glm::normalize(glm::cross(sea,glm::dvec3(0,1,0)));
                const auto radial=glm::normalize(sea+west*(1250./pilot.radius));
                const auto left=glm::normalize(glm::cross(radial,-west));
                heading={left,radial,glm::cross(left,radial)};
                const auto trace=Kingfisher::Profile(radial,heading[2],pilot.radius,depth);
                if(!trace.ahead || trace.depth.front()<=0 || trace.depth.back()>0 ||
                   Kingfisher::Profile(radial,radial,pilot.radius,depth).ahead)fail();
                pilot.position=radial*(pilot.radius+1300.);
                pilot.velocity=heading[2]*98.;
                shipAxes=glm::mat3(shipFrame*heading);
                cameraFront=shipAxes[2];cameraUp=shipAxes[1];
                starSystem.camera=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                sceneCacheValid=false;
                capture("kingfisher-sounding",false,glassFrame);
                {
                    shipVariant=Multiplayer::SiroccoHull;
                    const auto coating=hullCoating;
                    const auto previousPilot=pilot;
                    const auto previousCamera=starSystem.camera;
                    hullCoating={};
                    pilot.position=radial*(pilot.radius+58000.);
                    pilot.grounded=false;
                    starSystem.camera=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                    pilot.velocity=heading*glm::dvec3(60,-4750,4750);
                    sceneCacheValid=false;
                    capture("sirocco-trim",false,glassFrame);
                    pilot.velocity=heading*glm::dvec3(1800,500,5400);
                    hullCoating.charred[2]=25600;
                    sceneCacheValid=false;
                    capture("sirocco-slip",false,glassFrame);
                    hullCoating=coating;
                    pilot=previousPilot;
                    starSystem.camera=previousCamera;
                }
                {
                    const auto oldPosition=pilot.position,oldVelocity=pilot.velocity;
                    const auto oldHeading=heading;
                    shipVariant=Multiplayer::IbexHull;
                    const auto landingScan=[&](glm::dvec3 n,const char* name){
                        const auto x=glm::normalize(glm::cross(n,glm::dvec3(0,1,0)));
                        heading={x,n,glm::cross(x,n)};
                        pilot.position=n*(ShipWater(pilot.body,n).surface+40.);
                        pilot.velocity=heading[2]*2.-n*.65;
                        shipAxes=glm::mat3(shipFrame*heading);
                        cameraFront=shipAxes[2];cameraUp=shipAxes[1];
                        starSystem.camera=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                        sceneCacheValid=false;
                        capture(name,false,glassFrame);
                    };
                    landingScan(coast(-117.),"ibex-lidar");
                    landingScan(radial,"ibex-water");
                    pilot.position=oldPosition;pilot.velocity=oldVelocity;heading=oldHeading;
                    shipAxes=glm::mat3(shipFrame*heading);
                    cameraFront=shipAxes[2];cameraUp=shipAxes[1];
                    starSystem.camera=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                }
                shipVariant=Multiplayer::CirrusHull;
                const bool previousWeather=weatherEnabled;
                weatherEnabled=true;
                starSystem.SetWeatherEnabled(true);
                starSystem.SetForecast({Multiplayer::WeatherOverride::Thunderstorm,activeSystemTarget,2,pilot.position});
                sceneCacheValid=false;
                capture("cirrus-wind",false,glassFrame);
                starSystem.SetForecast(localForecast);
                starSystem.SetWeatherEnabled(previousWeather);
                weatherEnabled=previousWeather;
                shipVariant=Multiplayer::KingfisherHull;
                // Use the real rotating shoreline and bathymetry for the
                // splashdown, neutral trim, bottom contact and resurfacing.
                auto site=radial;
                for(double offset=1250.;depth(site)<18. && offset<200000.;offset*=1.4)
                    site=glm::normalize(sea+west*(offset/pilot.radius));
                if(depth(site)<18.)fail();
                auto shoal=land;
                for(int i=0;i<23;++i){
                    auto next=glm::normalize(site+shoal);
                    if(depth(next)>24.)site=next;else shoal=next;
                }
                const auto water=ShipWater(pilot.body,site);
                const auto side=glm::normalize(glm::cross(site,-west));
                heading={side,site,glm::cross(side,site)};
                shipAxes=glm::mat3(shipFrame*heading);
                cameraFront=shipAxes[2];cameraUp=shipAxes[1];
                for(unsigned type:{Multiplayer::KingfisherHull,Multiplayer::NacreHull}){
                    shipVariant=type;
                    pilot=original;
                    pilot.grounded=false;pilot.velocity={};
                    pilot.position=site*(water.surface+ExplorerFlight::clearance);
                    pilot.manualPower=1.;
                    if(FollowDock(0,nf,nu))fail();
                    auto dive=[&](int ticks,double lift){
                        for(int i=0;i<ticks;++i){
                            pilot.DiveControls(heading[2],site,{0,lift,0},false);
                            pilot.Advance(1./30.,{},[&](glm::dvec3 n){return HullFloor(pilot.body,n,type);},
                                          nullptr,true);
                        }
                    };
                    auto photo=[&](const char* name){
                        starSystem.camera=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
                        if(!SurveyWater(pilot,type).Wet(glm::length(pilot.position)) || starSystem.DepthBelowWater()<=0)fail();
                        sceneCacheValid=false;capture(name,false,glassFrame);
                    };
                    dive(42,-1);
                    dive(105,0);
                    if(pilot.Speed()>.01 || pilot.grounded)fail();
                    photo(type==Multiplayer::KingfisherHull?"kingfisher-hover":"nacre-hover");
                    pilot.Toggle(ExplorerFlight::Assist::Landing,{});
                    for(int i=0;i<1500 && !pilot.grounded;++i)dive(1,0);
                    if(!pilot.grounded || pilot.gearUp || std::abs(glm::length(pilot.position)-
                       HullFloor(pilot.body,glm::normalize(pilot.position),type)-ExplorerFlight::clearance)>.025)fail();
                    photo(type==Multiplayer::KingfisherHull?"kingfisher-bed":"nacre-bed");
                    dive(12,1);
                    if(pilot.grounded || glm::dot(pilot.velocity,site)<1.)fail();
                    std::cout<<"Submersible hover, seabed landing and ascent passed for hull "<<type<<"\n";
                }
                pilot=original;shipVariant=oldVariant;heading=oldHeading;shipAxes=oldAxes;
                cameraFront=oldFront;cameraUp=oldUp;starSystem.camera=oldEye;
                sceneCacheValid=false;
                std::cout<<"Checked Kingfisher flight load, Pacific depth, shoreline and vertical heading\n";
            }
            {
                const auto oldVariant=shipVariant;
                const auto oldLoad=pilot.load;
                shipVariant=Multiplayer::ShrikeHull;
                auto nose=heading[2],vertical=heading[1];
                if(FollowDock(0,nose,vertical) || pilot.load.fixedKg!=16600 ||
                   pilot.load.driveN!=4600000 || !SlalomAvailable())fail();
                KeyCallback(window,GLFW_KEY_I,0,GLFW_PRESS,0);
                if(!slalom.Running() || inventoryOpen)fail();
                speedToastUntil=0;
                sceneCacheValid=false;
                capture("shrike-start",false,glassFrame);
                const auto initialPosition=pilot.position,initialVelocity=pilot.velocity;
                if(!KeplerCoast::Advance(pilot.position,pilot.velocity,pilot.mu,3.,slalom.Floor(pilot)))fail();
                pilot.position+=heading[2]*1100.;
                pilot.velocity+=heading*glm::dvec3(-38,12,365);
                slalom.Advance(pilot,initialPosition,3.);
                if(slalom.gate!=1 || slalom.time<=0)fail();
                sceneCacheValid=false;
                capture("shrike-slalom",false,glassFrame);
                cockpitView=false;
                capture("shrike-chase",false,glassFrame);
                cockpitView=true;
                pilot.position=initialPosition;pilot.velocity=initialVelocity;
                KeyCallback(window,GLFW_KEY_I,0,GLFW_PRESS,0);
                if(slalom.phase!=ShrikeSlalom::Phase::Idle || inventoryOpen)fail();
                pilot.load=oldLoad;shipVariant=oldVariant;
                std::cout<<"Checked Shrike flight load, gate start, timing and cancellation\n";
            }
            {
                const auto original=shipVariant;
                const auto oldPosition=pilot.position;
                const bool carrier=carrierHull;
                shipVariant=Multiplayer::LongwaveHull;carrierHull=true;
                const auto toStar=-glm::transpose(shipFrame)*ShipCenter(pilot.body,simulationTime);
                if(glm::length(toStar)<1.e-9)fail();
                const auto radial=glm::normalize(toStar)*glm::length(oldPosition);
                for(bool occulted:{false,true}){
                    pilot.position=occulted?-radial:radial;
                    const auto local=glm::transpose(heading);
                    const auto fix=Longwave::Measure(local*(toStar*Astronomy::metresPerAu-pilot.position),
                                                     local*(-pilot.position),pilot.radius);
                    if(occulted!=fix.occulted || !(fix.seconds>0) || !(std::abs(fix.delayNs)<161.))fail();
                    sceneCacheValid=false;
                    capture(occulted?"longwave-shadow":"longwave-signal",false,glassFrame);
                }
                pilot.position=oldPosition;carrierHull=carrier;shipVariant=original;
                std::cout<<"Checked Longwave primary light time, receiver delay and occultation\n";
            }
            postProcessing.enabled=false;
            sceneCacheValid=false;
            const auto plain=capture("flight-without-post",false,glassFrame);
            if(optics.UsesScreenOcclusion() || changed(composite,plain)<500)fail();
            std::cout<<"Post-processing comparison changed "<<changed(composite,plain)<<" cockpit pixels\n";
            postProcessing.enabled=true;
            sceneCacheValid=false;
            fighterHull=true;isFocused=true;
            PracticeShip();
            if(!fighterView.drill.active)fail();
            speedToastUntil=0;nextFlightStatus=glfwGetTime()+3.;
            capture("fighter-glass",false,[&]{RenderFrame(.016f);});
            if(fighterView.track.id!=fighterView.practice.owner || fighterView.track.seconds<=0)fail();
            isFocused=true;
            KeyCallback(window,GLFW_KEY_T,0,GLFW_PRESS,0);
            if(!fighterView.track.pinned)fail();
            const auto savePosition=pilot.position;
            for(int i=0;i<161;++i){
                pilot.position+=pilot.velocity/60.;
                UpdateFighter(1./60.);
            }
            fighterView.practice.position+=savePosition-pilot.position;pilot.position=savePosition;
            capture("fighter-track",false,[&]{RenderFrame(.016f);});
            if(!fighterView.track.pinned || glm::distance(fighterView.track.lead,fighterView.track.sight)<.01)fail();
            cockpitView=false;
            capture("fighter-chase",false,[&]{RenderFrame(.016f);});
            isFocused=true;
            KeyCallback(window,GLFW_KEY_T,0,GLFW_PRESS,0);
            if(fighterView.track.pinned)fail();
            fighterView.practice={};fighterView.drill.Reset();fighterView.track={};
            fighterView.replyAt=-1;fighterView.incomingUntil=0;
            {
                const auto previousEscort=shipVariant;
                const auto priorEscortLoad=pilot.load;
                const auto priorView=fighterView;
                shipVariant=Multiplayer::VigilHull;
                fighterHull=false;cockpitView=true;isFocused=true;
                auto vf=heading[2],vu=heading[1];
                if(FollowDock(0,vf,vu) || pilot.load.fixedKg!=67100. || pilot.load.driveN!=7200000.)fail();
                PracticeShip();
                speedToastUntil=0;
                capture("vigil-glass",false,[&]{RenderFrame(.016f);});
                if(!fighterView.drill.active || fighterView.track.id!=fighterView.practice.owner || !HasPulseBank())fail();
                isFocused=true;
                KeyCallback(window,GLFW_KEY_T,0,GLFW_PRESS,0);
                if(!fighterView.track.pinned)fail();
                fighterView.nextFire=0;
                KeyCallback(window,GLFW_KEY_J,0,GLFW_PRESS,0);
                if(!fighterView.queued)fail();
                UpdateFighter(1./60.);
                if(fighterView.queued || fighterView.nextFire<=0)fail();
                const auto oldCabin=cabin;
                const auto oldFront=cameraFront,oldUp=cameraUp;
                const auto oldEye=starSystem.camera;
                const auto oldFov=fieldOfView;
                cabin={};cabin.walking=true;cabin.chairs=true;
                cabin.combat=CombatDeck::Layout::Escort;
                const auto chair=Multiplayer::TurretSeat;
                const auto stand=PassengerSeats::Stand(chair,false,true);
                cabin.feet={stand.x,stand.z};
                cameraFront=-shipAxes[0];cameraUp=shipAxes[1];
                if(NearbyChair()!=chair || !UseChair() || !GunnerSeat() || CanFire())fail();
                cabin.seatTime=0;
                if(!GunnerView() || !CanFire())fail();
                starSystem.camera=ShipCenter(pilot.body,simulationTime)+
                    (shipFrame*pilot.position+glm::dvec3(shipAxes*cabin.Eye()))/Astronomy::metresPerAu;
                fighterView.drill.Reset();
                fighterView.practice.health=1;
                fighterView.practice.velocity=pilot.velocity;
                fighterView.nextFire=0;
                fighterView.firedAt=fighterView.replyAt=-1;
                fighterView.confirmedUntil=fighterView.incomingUntil=0;
                // Fire off-axis. A shot from the pilot's bank must miss the target.
                turretAngles={.39f,.08f};
                const auto gun=Multiplayer::TurretSource(ShipSnapshot(),GunnerAim());
                fighterView.practice.position=gun.position+glm::dvec3(gun.axes[2])*96.;
                sceneCacheValid=false;
                // Freeze the instant of alignment. The scripted target no
                // longer integrates its orbital velocity after drill.Reset().
                capture("vigil-camera",false,[&]{RenderFrame(0);});
                isFocused=true;
                if(!fighterView.track.onTarget || fighterView.track.id!=fighterView.practice.owner ||
                   std::abs(fighterView.track.distance-96.)>.1 || !fighterView.visible ||
                   glm::length(fighterView.aim)>.01f)fail();
                KeyCallback(window,GLFW_KEY_J,0,GLFW_PRESS,0);
                UpdateFighter(1./60.);
                if(!fighterView.shot.turret || fighterView.shot.target!=fighterView.practice.owner ||
                   glm::distance(fighterView.shot.start,gun.position)>.01 || fighterView.practice.health>=1)fail();
                for(float s:{-1.f,1.f}){
                    turretAngles={s*2.07f,0};
                    if(CanFire())fail();
                    if(s<0){
                        sceneCacheValid=false;
                        capture("vigil-mask",false,[&]{RenderFrame(0);});
                        isFocused=true;
                        if(fighterView.visible || fighterView.track.onTarget)fail();
                    }
                    turretAngles.y=.2f;
                    if(!CanFire())fail();
                }
                KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,0);
                if(GunnerView() || CanFire() || !GunnerSeat())fail();
                KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
                if(cabin.passenger>=0 || !cabin.CanStand(cabin.feet))fail();
                cabin=oldCabin;starSystem.camera=oldEye;fieldOfView=oldFov;
                cameraFront=oldFront;cameraUp=oldUp;SyncCameraAngles();
                sceneCacheValid=false;
                std::cout<<"Checked Vigil wing-root gunner, remote camera, independent hit, wing interlock and exit\n";
                fighterView=priorView;shipVariant=previousEscort;pilot.load=priorEscortLoad;cockpitView=false;
                std::cout<<"Checked Vigil flight load, cockpit targeting, pin and firing controls\n";
            }
            fighterHull=fighter;isFocused=focus;shipPowered=powered;nextFlightStatus=0;
            std::cout<<"Cockpit and chase holograms, moving practice, pin, pulse lead and release passed\n";
            ScrollCallback(window,0,-100);
            if(shipPower!=0)fail();
            ScrollCallback(window,0,100);
            if(shipPower!=1 || cameraSpeed!=freeSpeed || starSystem.speedAu!=systemSpeed)fail();
            cockpitView=viewBefore;pilot.inertial=drift;
            std::cout<<"Wheel adjusts only manual thrust in cockpit and chase views\n";
        }
        const auto clickHelm=[&](){
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
        };
        {
            KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
            int width,height;
            glfwGetWindowSize(window,&width,&height);
            const glm::vec2 size(width-scenePanel.Width(),height);
            ExplorerInteraction helm;
            helm.Layout(cabin,false,true,false,false,helmAim.front,
                ExplorerInteraction::PanelFov(size.x/size.y),size);
            const auto tab=[&](float x,ShipAction action){
                shipCursor=helm.orbitGlass.origin+helm.orbitGlass.size*glm::vec2(x,.115f);
                if(ShipControls(false)!=action)fail();
                clickHelm();
                if(!shipFocus || !flightNav.targets.empty())fail();
            };
            tab(.70f,ShipAction::PlanetMap);
            capture("helm-planet",true);
            if(!shipPrompts[3].texture || helmMap.system)fail();
            tab(.89f,ShipAction::SystemMap);
            capture("helm-system",true);
            if(!helmMap.system)fail();
            shipCursor=helm.orbitGlass.origin+helm.orbitGlass.size*glm::vec2(.3f,.5f);
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
            shipCursor+=glm::vec2(54,25);
            capture("helm-rotated",true);
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
            if(helmMap.dragging || glm::length(helmMap.angles)<.1f || !shipFocus)fail();
            tab(.70f,ShipAction::PlanetMap);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
        }
        {
            const auto press=[&](int key){KeyCallback(window,key,0,GLFW_PRESS,0);};
            const auto edit=[&]{
                press(GLFW_KEY_F);
                int width,height;
                glfwGetWindowSize(window,&width,&height);
                const glm::vec2 size(width-scenePanel.Width(),height);
                ExplorerInteraction helm;
                helm.Layout(cabin,false,true,false,false,{},ExplorerInteraction::PanelFov(size.x/size.y),
                            size,holographicSticks,showShipMarkers,true,CanRenameShip());
                const auto end=helm.targets.begin()+helm.count;
                const auto button=std::find_if(helm.targets.begin(),end,[](const auto& t){return t.action==ShipAction::Rename;});
                if(button==end || !shipFocus)return false;
                shipCursor=button->pixel;
                if(ShipControls(false)!=ShipAction::Rename)return false;
                clickHelm();
                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                return !shipFocus && shipNameEditor.Open() && ShipNameEditorValid();
            };
            if(!edit())return false;
            for(char c:std::string("Aurora"))AppendChat(c);
            AppendChat(0x03a9);press(GLFW_KEY_BACKSPACE);
            capture("ship-rename",true);
            if(shipPrompts.back().label!="rename/Aurora")fail();
            press(GLFW_KEY_ENTER);
            if(EditingText() || session.ShipNickname(ShipOwner())!="Aurora" || !edit())return false;
            press(GLFW_KEY_DELETE);press(GLFW_KEY_ESCAPE);
            if(session.ShipNickname(ShipOwner())!="Aurora" || !edit() || shipNameEditor.draft!="Aurora")return false;
            press(GLFW_KEY_DELETE);press(GLFW_KEY_ENTER);
            if(EditingText() || !session.ShipNickname(ShipOwner()).empty())return false;
            std::cout<<"Cockpit naming, save, cancel and reset passed\n";
        }
        const auto navClick=[&](int control){shipCursor=flightNav.Center(control);clickHelm();};
        const auto plotCourse=[&](int body){
            const double fuel=pilot.fuel;
            KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
            const auto& nav=flightNav;
            int width,height;
            glfwGetWindowSize(window,&width,&height);
            const glm::vec2 size(width-scenePanel.Width(),height);
            ExplorerInteraction helm;
            helm.Layout(cabin,false,true,false,false,{},ExplorerInteraction::PanelFov(size.x/size.y),
                        size,holographicSticks,showShipMarkers,true);
            const auto end=helm.targets.begin()+helm.count;
            const auto ftl=std::find_if(helm.targets.begin(),end,[](const auto& t){return t.action==ShipAction::FlightNav;});
            if(ftl==end || !shipFocus)return false;
            shipCursor=ftl->pixel;
            if(ShipControls(false)!=ShipAction::FlightNav || !nav.targets.empty())return false;
            clickHelm();
            ShipControls(false);
            if(!shipFocus || nav.targets.empty() || nav.selected!=-1)return false;
            for(const auto& t:nav.targets)if(t.system==-2 && t.body==pilot.body)return false;
            for(int i=0;i<int(nav.targets.size());++i){
                if(nav.targets[i].system!=-2 || nav.targets[i].body!=body)continue;
                for(int page=0;page<i/nav.perPage;++page)navClick(nav.next);
                navClick(i%nav.perPage);
                return shipFocus && nav.selected==i && !flight.active && pilot.fuel==fuel;
            }
            return false;
        };
        if(!plotCourse(3))return false;
        capture("ship-ftl-navigation",true);
        if(!shipPrompts.back().texture || shipPrompts.back().label.empty())fail();
        navClick(flightNav.next);
        if(!shipFocus || flightNav.page!=1 || flightNav.selected!=-1)fail();
        navClick(flightNav.previous);
        navClick(0);
        const double reserve=pilot.fuel;
        // A live panel must re-check clearance when the ship drops below
        // the atmosphere limit between plotting the course and ignition.
        const auto high=pilot.position;
        pilot.position=glm::normalize(high)*(pilot.radius+ExplorerFlight::atmosphereTop-1.);
        navClick(flightNav.burn);
        if(!shipFocus || flight.active || pilot.fuel!=reserve || pilot.AboveAtmosphere())fail();
        pilot.position=high;
        const auto limb=glm::dvec3((pilot.radius+ExplorerFlight::atmosphereTop+1.)/Astronomy::metresPerAu,0,0);
        if(!FtlPathClear(earth+limb,earth+limb*2.) || FtlPathClear(earth-limb,earth+limb))fail();
        pilot.fuel=0;
        navClick(flightNav.burn);
        if(!shipFocus || flight.active || pilot.fuel!=0)fail();
        pilot.fuel=reserve;
        KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
        if(shipFocus || !flightNav.targets.empty() || flight.active || pilot.fuel!=reserve)fail();
        const auto hull=ShipSnapshot();
        const auto go=[&](int mods=0){KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,mods);};
        const double interstellarFuel=Multiplayer::FtlCostKg(-2,0);
        SelectCatalogue(0);
        pilot.inertial=true;
        go();
        if(flight.active || !pilot.Active())fail();
        pilot.inertial=false;
        pilot.fuel=interstellarFuel-1.;
        go(GLFW_MOD_CONTROL);
        if(flight.active || pilot.fuel!=interstellarFuel-1.)fail();
        pilot.fuel=hull.fuel;
        go();
        AdvanceSystemFlight(.05);
        if(!flight.Piloted() || flight.drive!=SystemFlight::Drive::Assisted ||
           flight.elapsed!=0 || pilot.fuel!=hull.fuel)fail();
        go();
        AdvanceSystemFlight(.05);
        if(!flight.Piloted() || flight.elapsed<=0 || pilot.fuel!=hull.fuel-interstellarFuel)fail();
        KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
        if(flight.active || !pilot.Active() || pilot.body!=2 || !inStarSystem ||
           pilot.fuel!=hull.fuel-interstellarFuel)fail();
        const auto fly=[&](bool standing=false){
            const double afterIgnition=pilot.fuel;
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
            bool fasterThanLight=false;
            while(flight.active && std::chrono::steady_clock::now()<deadline){
                const auto previous=flight.remainingAu;
                if(standing && flight.duration-flight.elapsed<=.1){
                    float dt=.05f;
                    Update(dt);
                }else AdvanceSystemFlight(.05);
                fasterThanLight|=previous-flight.remainingAu>Astronomy::lightSpeedAu*.05;
                if(!flight.switched && !arrivingSystem)std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if(flight.active || !fasterThanLight || !pilot.Active() || pilot.Speed()!=0 ||
               pilot.fuel!=afterIgnition || ShipOwner()!=hull.owner || cabin.walking!=standing ||
               !std::isfinite(pilot.Altitude()) || pilot.Altitude()<=0 || !ValidShipBody(pilot.body))fail();
        };
        // The survey shortcut shares I with the inventory. A plotted burn
        // must stop both beams and carry the ore across the system handoff.
        const auto priorVariant=shipVariant;
        const auto priorLoad=pilot.load;
        const auto priorOre=minerals;
        const auto priorDeposits=deposits;
        shipVariant=Multiplayer::SundiverHull;
        deposits={};
        KeyCallback(window,GLFW_KEY_I,0,GLFW_PRESS,0);
        if(inventoryOpen || deposits.rocks.empty() || deposits.body!=pilot.body)fail();
        minerals={1400,650,200};
        auto surveyFront=heading[2],surveyUp=heading[1];
        if(FollowDock(0,surveyFront,surveyUp) || pilot.load.fixedKg!=92500.+2250. ||
           pilot.load.driveN!=6200000.)fail();
        mining=true;miningAim=0;
        go(GLFW_MOD_CONTROL);
        if(mining || miningAim!=-1 || pilot.fuel!=hull.fuel-2.*interstellarFuel)fail();
        fly();
        if(inStarSystem || pilot.body!=0)return false;
        if(ShipSnapshot().minerals!=std::array<unsigned,3>{1400,650,200})fail();
        std::cout<<"Checked Sundiver survey shortcut, flight load, beam cutoff and FTL ore transfer\n";
        shipVariant=priorVariant;
        pilot.load=priorLoad;
        minerals=priorOre;
        deposits=priorDeposits;
        ActivateNavigation(NavigationPanel::Action::Go,navigationCatalog.System(-2,simulationTime));
        go();
        fly();
        if(!inStarSystem || !starSystem.IsSolarSystem() || pilot.body!=2 ||
           std::abs(glm::length(pilot.position)/pilot.radius-5.)>1e-5)fail();
        for(int body:{3,2}){
            if(!plotCourse(body))return false;
            const double fuel=pilot.fuel;
            navClick(flightNav.burn);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(shipFocus || !flight.Piloted() || flight.drive!=SystemFlight::Drive::FTL ||
               flight.body!=body || pilot.fuel!=fuel-Multiplayer::FtlCostKg(-2,-2))return false;
            // Exercise the real input path while the course is in progress,
            // including the arrival frame with no one in the pilot's seat.
            for(int i=0;i<2000 && flight.active && flight.elapsed<flight.duration*.4;++i)
                AdvanceSystemFlight(.05);
            if(!flight.Piloted() || flight.WarpEnvelope()<=.5)return false;
            if(body==3){
                cockpitView=true;
                capture("ftl-helm");
            }
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            cabin.Animate(ExplorerCabin::helmDuration);
            const auto startTime=flight.elapsed;
            const auto startPos=pilot.position;
            const auto look=glm::normalize(glm::vec3(.35f,.08f,1.f));
            cameraFront=shipAxes*look;
            KeyCallback(window,GLFW_KEY_W,0,GLFW_PRESS,0);
            KeyCallback(window,GLFW_KEY_W,0,GLFW_RELEASE,0);
            float step=.05f;
            Update(step);
            if(!flight.Piloted() || !cabin.walking || flight.elapsed<=startTime ||
               pilot.position==startPos || glm::dot(cameraFront,shipAxes*look)<.99f)return false;
            if(body==3)capture("ftl-walk");
            else fly(true);
            if(!cabin.CanSitAtHelm())return false;
            KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
            cabin.Animate(ExplorerCabin::helmDuration);
            UseShipControl(ShipAction::FlightControl);
            if(cabin.walking || flight.active!=(body==3))return false;
            if(body==3)fly();
            if(pilot.body!=body || !starSystem.IsSolarSystem())fail();
        }
        std::cout<<"Cockpit FTL: selection, fuel lockout, walking, re-seating and unseated arrival checked\n";
        const auto saturnRoute=navigationCatalog.Object(-2,WormholePhysics::SaturnIndex,simulationTime);
        const auto beforeSaturn=pilot.fuel;
        ActivateNavigation(NavigationPanel::Action::Go,saturnRoute);
        if(!flight.Piloted() || !flightView.saturnApproach || !flight.switched)return false;
        go();AdvanceSystemFlight(.05);
        KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
        if(flight.active || pilot.body!=2 || !pilot.Active() ||
           pilot.fuel!=beforeSaturn-Multiplayer::FtlCostKg(-2,-2))fail();
        // Target a seeded star, letting the computer choose an arrival body.
        for(int i=0;i<32 && !flight.active;++i){
            SelectCatalogue(Universe::StarId(i));
            go(GLFW_MOD_CONTROL);
        }
        if(!flight.Piloted())return false;
        const int targetSystem=flight.system;
        fly();
        if(!inStarSystem || activeSystemTarget!=targetSystem || pilot.body!=flight.body)fail();
        ActivateNavigation(NavigationPanel::Action::Go,saturnRoute);
        go();fly();
        if(!inStarSystem || !starSystem.IsSolarSystem() || pilot.body!=127 ||
           std::abs(glm::length(pilot.position)-WormholePhysics::ThroatRadiusKm*1000.-20000.)>.1 ||
           glm::dot(glm::normalize(-pilot.position),glm::dvec3(cameraFront))<.9999)return false;
        scenePanel.SetVisible(false);ResizeInterface();
        cockpitView=true;fieldOfView=73.f;nextFlightStatus=glfwGetTime()+5.;
        capture("saturn-ftl-cockpit");
        if(shipContacts.size()!=1 || shipContacts.front().slot!=saturnTag ||
           shipTags[saturnTag].label.find("20.0 km to entry")==std::string::npos)fail();
        ToggleShipMarkers();
        capture("saturn-ftl-marker-off");
        if(!shipContacts.empty())fail();
        ToggleShipMarkers();
        cockpitView=false;fieldOfView=54.f;cameraFront=-cameraFront;
        shipTags[saturnTag].nextUpdate=0;
        capture("saturn-ftl-behind");
        if(shipTags[saturnTag].label.find("Behind")==std::string::npos)fail();
        std::cout<<"FTL: assist, cancellation, Earth to Miller, solar return, generated star and Saturn approach checked\n";
        // Exercise the real detached-suit path, including the key callback,
        // unattended hatch animation and the change back to deck coordinates.
        pilot.velocity={};pilot.angularVelocity={};pilot.rollRate=0;
        heading=glm::dmat3(1);
        cameraUp=glm::vec3(ShipFrame(pilot.body,simulationTime)[1]);
        cameraFront=glm::vec3(ShipFrame(pilot.body,simulationTime)[2]);
        cabin.open=false;cabin.door=0;cabin.rampEnabled=false;cabin.ramp=0;cabin.gravity=true;
        suitFlight=true;
        LeaveHull();
        if(!pilot.Active() || fallingSuit.Active())return false;
        cabin.walking=true;cabin.feet={0,ExplorerCabin::edge-1.f};
        cabin.StandOn(cabin.rampFoot);
        LeaveHull();
        auto& parked=unattended[activeShipSlot];
        if(!fallingSuit.Active() || parked.body<0)return false;
        const auto preImpactHealth=condition;
        const auto preImpactActivity=activity;
        condition={};
        fallingSuit.position=parked.position+glm::dvec3(.32,5,.3);
        fallingSuit.velocity={0,-160,0};
        AdvanceDrop(.05f,{parked});
        const auto roof=fallingSuit.position-parked.position;
        std::cout<<"EVA roof contact y="<<roof.y<<" m\n";
        if(!fallingSuit.Active() || !fallingSuit.downed || roof.y<2 || roof.y>=5 || BoardFromSpace(true))return false;
        UpdateCollapse();
        KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);
        if(!condition.Unconscious() || !fallingSuit.downed){fail();return false;}
        // Only the injury clock advances. Keep the two orbital reference
        // frames fixed while checking the recovery transition.
        condition.Advance(25,true,false);
        UpdateCollapse();
        if(Incapacitated() || fallingSuit.downed){fail();return false;}
        condition=preImpactHealth;activity=preImpactActivity;FitAppearance();
        std::cout<<"Roof impact blackout blocked manual recovery until shock cleared\n";
        // Fly clear of the roof, aft and down to the outside of the door.
        const auto flyTo=[&](glm::dvec3 target){
            fallingSuit.velocity=(parked.position+target-fallingSuit.position)/.05;
            AdvanceDrop(.05f,{parked});
            return fallingSuit.Active() && glm::distance(fallingSuit.position-parked.position,target)<.01;
        };
        if(!flyTo({0,6,.3}) || !flyTo({0,6,-6.5}) || !flyTo({0,-.1,-6.5})){fail();return false;}
        fallingSuit.velocity={};
        {
            const bool chase=cabin.thirdPerson;
            cabin.thirdPerson=true;
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            capture("eva-helmet-light");
            if(!astronaut.headlamp || !localPlayer.candela || flashlights.size()!=1 ||
               glm::length(flashlights[0].mount)<1.f || glm::length(flashlights[0].axis)<.99f)fail();
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            cabin.thirdPerson=chase;
        }
        KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
        KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
        // Opening the hatch must leave the ramp stowed and the suit outside.
        if(!parked.open || parked.rampEnabled || pilot.Active()){fail();return false;}
        const auto advanceEva=[&](){
            const auto before=parked;
            AdvanceUnattended(1.f/60);
            AdvanceDrop(1.f/60,{before});
        };
        for(int i=0;i<90;++i){
            advanceEva();
            if(pilot.Active() || !fallingSuit.Active() || parked.ramp>0){fail();return false;}
        }
        if(parked.hatch<.999f){fail();return false;}
        // Cross the sill under the suit's own momentum, then walk clear.
        fallingSuit.velocity=parked.velocity+glm::dvec3(0,0,1.5);
        for(int i=0;i<100 && fallingSuit.Active();++i)advanceEva();
        if(!pilot.Active() || fallingSuit.Active() || !cabin.walking || !cabin.Inside() ||
           cabin.feet.y>ExplorerCabin::sill+.05f){fail();return false;}
        cameraFront=shipAxes[2];
        for(int i=0;i<120 && cabin.OnThreshold();++i)WalkShip(1.f/60,{0,1},false);
        if(cabin.OnThreshold() || !cabin.CanToggleRamp(pilot.grounded)){fail();return false;}
        SetAirlock(true,true);
        for(int i=0;i<90;++i)cabin.Animate(1.f/60);
        if(cabin.ramp<.999f){fail();return false;}
        // Re-enter with gravity off. Preserve the incoming velocity relative
        // to the ship, so an unpowered suit can coast across the threshold.
        cabin.SetGravity(false);
        cabin.feet={0,cabin.RampTip()-1.f};
        LeaveHull();
        fallingSuit.position=parked.position+glm::dvec3(0,-.2,-6.);
        fallingSuit.velocity=parked.velocity+glm::dvec3(0,0,1.5);
        const auto entryUp=cameraUp=shipAxes[0];
        const auto entryLook=cameraFront=shipAxes[2];
        AdvanceDrop(1.f/60,{parked});
        if(!pilot.Active() || cabin.gravity || !cabin.OnRamp() || cabin.Velocity().z<1.49f ||
           glm::dot(cameraUp,entryUp)<.999f || glm::dot(cameraFront,entryLook)<.999f){fail();return false;}
        for(int i=0;i<100 && !cabin.Inside();++i)WalkShip(1.f/60,{},false);
        if(!cabin.Inside())return false;
        cabin.feet={0,-2.5f};
        cabin.suit.SetAirborneMotion(ExplorerCabin::deck+1.38f,{0,.12f,.02f});
        cameraFront=shipAxes[2];cameraUp=shipAxes[0];
        {
            const auto savedStyle=astronaut.style;
            const auto savedLook=baseLook;
            const auto drift=cabin.Velocity();
            if(!suitFlight)return false;
            astronaut.style=AstronautMesh::Style::Woman;
            baseLook[Appearance::Mode]=1;
            FitAppearance();
            if(suitFlight || CabinEva() || cabin.Velocity()!=drift)fail();
            KeyCallback(window,GLFW_KEY_C,0,GLFW_PRESS,0);
            SetFlightPack(true,true);
            if(suitFlight || orbitAutoPack || CabinEva() || cabin.Velocity()!=drift)fail();
            astronaut.style=savedStyle;
            baseLook=savedLook;
            FitAppearance();
            SetFlightPack(true);
        }
        KeyCallback(window,GLFW_KEY_C,0,GLFW_PRESS,0);
        if(suitFlight || !cabin.suit.Airborne() || CabinFloating())return false;
        for(int i=0;i<100;++i)FlyShip(1.f/60);
        if(cabin.gravity || cabin.suit.Airborne() || glm::dot(cameraUp,shipAxes[1])<.99f)return false;
        KeyCallback(window,GLFW_KEY_C,0,GLFW_PRESS,0);
        std::cout<<"EVA roof, airlock opening, ramp attachment and cabin entry with gravity on/off passed\n";
        // Approach the seat sideways while drifting and rolled. E must still
        // reach the helm, and the pack must not turn the pilot or the ship.
        cabin.feet={.98f,.53f};
        cabin.suit.SetAirborneMotion(.38f,{.1f,0,0});
        cameraFront=shipAxes[2];cameraUp=shipAxes[0];
        FlyShip(1.f/60);
        if(!CabinEva() || glm::dot(cameraUp,shipAxes[0])<.999f || !cabin.CanSitAtHelm())return false;
        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
        if(!cabin.helmSeated || CabinEva() || cabin.gravity || !suitFlight || cabin.CanTakeControl())return false;
        cabin.Animate(ExplorerCabin::helmDuration);
        UseShipControl(ShipAction::FlightControl);
        if(cabin.walking || cabin.gravity || !suitFlight)return false;
        InteractShip();
        cabin.Animate(ExplorerCabin::helmDuration);
        if(!CabinEva() || cabin.Velocity()!=glm::vec3(0))return false;
        std::cout<<"Rolled cabin EVA, E to sit, flight control and zero-g release passed\n";
        // Stowed ramps, facing airlocks, no artificial gravity. Test the
        // rendered camera at both handoffs and coast between them in EVA.
        {
            const unsigned source=activeShipSlot,target=source==0?1:0;
            cabin.thirdPerson=true;cabin.open=true;cabin.door=1;
            cabin.rampEnabled=false;cabin.ramp=0;
            cabin.feet={0,ExplorerCabin::sill+.19f};
            cabin.suit.SetAirborneMotion(-.1f,{0,0,-5.93f});
            cameraFront=-shipAxes[2];cameraUp=shipAxes[1];SyncCameraAngles();
            auto destination=ShipSnapshot();
            destination.owner=LocalShipId(target);
            destination.axes[0]*=-1.f;destination.axes[2]*=-1.f;
            destination.position-=heading[2]*30.;
            unattended[target]=destination;
            suitChase={};boardingBlend=deckAlignTime=0;
            constexpr float dt=1.f/60;
            RenderFrame(dt);
            if(!pilot.Active() || activeShipSlot!=source)return false;
            const auto exitRay=suitChase.lastRay;
            RenderFrame(dt);
            if(!fallingSuit.Active() || glm::distance(exitRay,suitChase.lastRay)>.2f)return false;
            for(int i=0;i<240 && fallingSuit.Active();++i){
                const auto before=suitChase.lastRay;
                RenderFrame(dt);
                if(glm::distance(before,suitChase.lastRay)>.35f){
                    std::cerr<<"EVA camera discontinuity at frame "<<i<<"\n";return false;
                }
                if((i%30)==0)glfwPollEvents();
            }
            if(!pilot.Active() || activeShipSlot!=target || !cabin.Inside() || !CabinEva() ||
               std::abs(cabin.Velocity().z-5.93f)>.02f)return false;
            std::cout<<"Ship-to-ship EVA, velocity and chase camera continuity passed\n";
        }
        suitFlight=false;
        // A Ranger can command only the Endurance at its own mated port.
        Multiplayer::ShipState ranger;
        ranger.variant=Multiplayer::RangerHull;ranger.owner=LocalShipId(0);
        ranger.body=2;ranger.system=activeSystemTarget;ranger.position={0,6900000,0};
        ranger.floorDock=1;ranger.rampFoot=ExplorerCabin::deck;
        unattended={};
        // Walk, stop and reverse without a boarding command. Test continuity
        // in metres at the actual seal, not just the two corridor endpoints.
        {
            auto a=ranger;
            a.floorDock=0;a.variant=1;
            a.open=a.rampEnabled=1;a.hatch=a.ramp=1;
            a.SetGravity(true);
            auto b=a;b.owner=LocalShipId(1);b.variant=2;
            ShipDocking::Follow(b,a);
            unattended[1]=b;
            EnterCabin(a,{.08f,-3.5f},true);
            dock.Begin(a,b,session.ShipGeneration(b.owner));
            dock.elapsed=dock.duration;
            cameraFront=-shipAxes[2];cameraUp=shipAxes[1];
            fieldOfView=73;
            const auto walkAcross=[&](float key,unsigned target){
                for(int i=0;i<660;++i){
                    WalkShip(1.f/60,{0,key},false);
                    const auto before=pilot.position+heading*glm::dvec3(cabin.Pelvis());
                    const auto velocity=heading*glm::dvec3(cabin.Velocity());
                    const auto front=cameraFront;
                    if(CrossDock()){
                        if(glm::distance(before,pilot.position+heading*glm::dvec3(cabin.Pelvis()))>.001 ||
                           glm::distance(velocity,heading*glm::dvec3(cabin.Velocity()))>.001 ||
                           glm::dot(front,cameraFront)<.9999f || !cabin.thirdPerson || fieldOfView!=73)return false;
                    }
                    if(cabin.SteppedOffRamp(false) || cabin.inPortLift)return false;
                    if(ShipOwner()==target && cabin.Inside())return true;
                }
                return false;
            };
            if(!walkAcross(1,b.owner))return false;
            for(int i=0;i<60;++i)WalkShip(1.f/60,{},false);
            if(glm::length(cabin.suit.Velocity())>.02f || !walkAcross(-1,a.owner))return false;
            std::cout<<"Aft bridge walk, stop, reverse and continuous camera passed\n";
            // Take the helm again on the original ship after the round trip.
            // Drive and rotate together, then return to coasting and undock.
            cabin.walking=false;shipPowered=true;cockpitView=true;
            cameraFront=shipAxes[2];cameraUp=shipAxes[1];
            pilot.velocity={7500.,0.,0.};pilot.inertial=true;
            unattended[1].velocity=pilot.velocity;
            if(DockControlScope()!=ExplorerInteraction::DockControl::Own)return false;
            UseShipControl(ShipAction::ControlPair);
            if(!DockControlWhole())return false;
            const auto prior=heading;
            for(int i=0;i<120;++i){
                AdvanceUnattended(1.f/60);
                if(i<80)pilot.steering.x+=.003;
                FlyShip(1.f/60);
                const auto ship=ShipSnapshot();
                if(!ShipDocking::Joined(ship,unattended[1]) || !ShipDocking::Stable(ship,unattended[1]) ||
                   !DockControlWhole() || pilot.load.steeringAuthority>=1.)return false;
            }
            if(glm::dot(heading[2],prior[2])>.995)return false;
            KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
            capture("helm-paired-flight",true);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            UseShipControl(ShipAction::ControlOwn);
            if(DockControlWhole())return false;
            AdvanceUnattended(1.f/60);FlyShip(1.f/60);
            if(!ShipDocking::Joined(ShipSnapshot(),unattended[1]) || pilot.load.fixedKg!=ExplorerFlight::dryKg)return false;
            ToggleDock();
            if(dock.Active() || ShipDocking::Deployed(ShipSnapshot()) || ShipDocking::Deployed(unattended[1]))return false;
            std::cout<<"Paired flight, rigid turn, control release and undock passed\n";
            dock={};unattended={};
        }
        auto station=ranger;
        station.variant=Multiplayer::EnduranceHull;station.owner=LocalShipId(1);
        if(station.gravity || !station.rotor.off || station.rotor.rate)return false;
        station.rotor={0,65535,0}; // Begin the spin-down test at full speed.
        station.SetGravity(true);
        station.floorDock=0;station.hatch=station.ramp=1;ShipDocking::SetPort(station,true);
        station.position.z=-50;
        ShipDocking mount;
        mount.Begin(station,ranger,0);
        glm::dmat3 stationAxes;
        mount.Pose(ranger,mount.duration,station.position,stationAxes);
        station.axes=glm::mat3(stationAxes);
        unattended[1]=station;
        const auto floorPad=ShipDocking::Lift::Pad(ranger);
        EnterCabin(ranger,{floorPad.x,floorPad.z},false);
        const auto spinKey=[&](){KeyCallback(window,GLFW_KEY_C,0,GLFW_PRESS,GLFW_MOD_ALT);};
        spinKey();
        if(!unattended[1].rotor.off || unattended[1].gravity || !PortLiftAvailable())return false;
        unattended[1].position.x+=2;
        spinKey();
        if(!unattended[1].rotor.off || PortLiftAvailable())return false;
        unattended[1].position.x-=2;
        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
        if(!cabin.inPortLift)return false;
        for(int i=0;i<420 && cabin.inPortLift;++i)RidePortLift(1.f/60);
        std::cout<<"Docking lift hull="<<shipVariant<<" z="<<cabin.feet.y<<"\n";
        if(cabin.inPortLift || shipVariant!=Multiplayer::EnduranceHull || !cabin.enclosedBridge)return false;
        // Walk onto both pad types with the same movement key. The moving
        // frame must carry the gaze across the seal and face down the next aisle.
        for(auto destination:{ranger.owner,station.owner}){
            cameraFront=-shipAxes[2];
            for(int i=0;i<90 && !cabin.inPortLift;++i)WalkShip(1.f/60,{0,1},false);
            if(!cabin.inPortLift)return false;
            for(int i=0;i<420 && cabin.inPortLift;++i){
                const auto eyeBefore=pilot.position+heading*glm::dvec3(cabin.Eye());
                const auto lookBefore=cameraFront;
                RidePortLift(1.f/60);
                if(glm::distance(eyeBefore,pilot.position+heading*glm::dvec3(cabin.Eye()))>.15 ||
                   glm::dot(lookBefore,cameraFront)<.99f)return false;
            }
            if(cabin.inPortLift || ShipOwner()!=destination || glm::dot(cameraFront,shipAxes[2])<.999f)return false;
        }
        std::cout<<"Hands-free floor and aft pad transfers in both directions passed\n";
        // The Endurance deck collar is a reachable call point separate
        // from the amber ring elevator, even with their proximity overlap.
        cabin.feet={0,ShipDocking::floorZ-.42f};
        WalkShip(0,{},false);
        if(!PortLiftAvailable())return false;
        const auto flightPad=cabin.Pelvis();
        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
        if(cabin.RingRide() || cabin.inPortLift || !cabin.approachTime ||
           glm::distance(cabin.Pelvis(),flightPad)>.01f)return false;
        cameraFront=shipAxes[0];
        for(int tick=0;tick<960 && !cabin.inPortLift;++tick)WalkShip(1.f/60,{},false);
        if(!cabin.inPortLift || cabin.feet.y>ExplorerCabin::edge+1.2f)return false;
        for(int i=0;i<420 && cabin.inPortLift;++i)RidePortLift(1.f/60);
        if(cabin.inPortLift || ShipOwner()!=ranger.owner || !CallPortLift())return false;
        for(int i=0;i<420 && cabin.inPortLift;++i)RidePortLift(1.f/60);
        if(cabin.inPortLift || ShipOwner()!=station.owner)return false;
        cameraFront=shipAxes[2];
        for(int i=0;i<360 && !cabin.RingLift();++i)WalkShip(1.f/60,{0,1},false);
        CycleVehicle(false,7);
        if(!surfaceVehicles[cargoSlot].cabinProp || surfaceVehicles[cargoSlot].deck.owner!=ShipOwner()){
            std::cerr<<"No stowage space beside the Endurance lift\n";return false;
        }
        CycleVehicle(true);
        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
        auto& ring=cabin.ring;
        const auto ringFailure=[&](const char* stage){
            std::cerr<<"Endurance ring check failed at "<<stage<<" ride="<<cabin.RingRide()
                     <<" aboard="<<ring.aboard<<" gravity="<<cabin.gravity<<" g="<<ring.drive.Gravity()
                     <<" arc="<<ring.arc<<" lane="<<ring.lane<<" deck z="<<cabin.feet.y<<"\n";
            return false;
        };
        const auto finishRide=[&](){
            for(int i=0;i<1450 && cabin.RingRide();++i){
                ring.drive.Advance(1.f/60);
                WalkShip(1.f/60,{},false);
            }
        };
        if(!cabin.RingRide() || ring.aboard)return ringFailure("outbound lift departure");
        finishRide();
        if(!ring.aboard || !ring.drive.off || cabin.gravity)return ringFailure("outbound lift arrival");
        cameraFront=shipAxes*ring.Frame()[2];
        CycleVehicle(false,6);
        const auto& fixture=surfaceVehicles[cargoSlot];
        if(!fixture.cabinProp || !CabinProps::OnRotor(fixture.deck.position))return ringFailure("zero-g crate");
        const auto anchor=fixture.deck.position;
        for(int i=0;i<490;++i)ring.drive.Advance(1.f/60);
        if(ring.drive.Gravity()>.001f)return ringFailure("spin down");
        spinKey();
        if(ring.drive.off || !cabin.gravity)return ringFailure("spin up command");
        for(int i=0;i<490;++i)ring.drive.Advance(1.f/60);
        if(std::abs(ring.drive.Gravity()-RingDrive::earthG)>.01f)return ringFailure("full speed");
        UpdateCargoTransforms(.1f);
        if(fixture.deck.position!=anchor || glm::distance(fixture.position,
           pilot.position+glm::dmat3(ShipSnapshot().axes)*glm::dmat3(ring.drive.Rotation())*anchor)>.003)
            return ringFailure("rotating crate");
        CycleVehicle(true);
        {
            const auto transfer=ring;
            const auto gait=cabin.suit;
            ring.arc=6.f;ring.lane=0;
            cabin.StandOn(0);
            checkDeckPickup();
            const auto rigMode=baseLook[Appearance::Mode];
            baseLook[Appearance::Mode]=1;FitAppearance();
            for(int slot=0;slot<RingDeck::bunkCount;++slot){
                ring.lane=1.16f;
                ring.arc=RingDeck::BunkArc(slot);
                cabin.StandOn(0);
                cameraFront=shipAxes*ring.Frame()[0];
                cameraUp=shipAxes*ring.Frame()[1];
                KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,slot&1?GLFW_MOD_SHIFT:0);
                cabin.AnimateCrewTime(ExplorerCabin::bedDuration);
                if(!cabin.BedView() || cabin.SleepSlot()!=slot+1)return ringFailure("bunk selection");
                ring.drive.Advance(.1f);
                if(glm::distance(cabin.Pelvis(),cabin.BedAnchor(AstronautMesh::Scale(astronaut.style),slot,
                    astronaut.PilotRig()))>.002f)return ringFailure("bunk rotation");
                KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
                cabin.AnimateCrewTime(ExplorerCabin::bedDuration);
                if(cabin.BedView() || cabin.SleepSlot() || ring.BunkPair()!=(slot&~1))return ringFailure("bunk wake");
            }
            std::cout<<"All Endurance bunks selected and released on the rotating ring\n";
            baseLook[Appearance::Mode]=rigMode;FitAppearance();
            ring=transfer;
            cabin.suit=gait;
        }
        cameraFront=shipAxes*ring.Frame()[2];
        cameraUp=shipAxes*ring.Frame()[1];
        bool opposite=false;
        constexpr int lapTimeout=int(60.f*RingDeck::circumference/2.4f)+60;
        for(int i=0;i<lapTimeout;++i){
            const auto basis=ring.Frame();
            ring.drive.Advance(1.f/60);
            cameraFront=shipAxes*ring.Frame()*glm::transpose(basis)*glm::transpose(shipAxes)*cameraFront;
            WalkShip(1.f/60,{0,1},true);
            if(!RingDrive::InRing(cabin.Pelvis()))return ringFailure("outside deck");
            if(ring.arc< -.45f*RingDeck::circumference)opposite=true;
            if(opposite && ring.AtTransfer())break;
        }
        if(!opposite || !ring.AtTransfer())return ringFailure("lap timeout");
        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
        if(!cabin.RingRide() || !ring.aboard)return ringFailure("return lift departure");
        finishRide();
        if(ring.aboard || !cabin.Inside())return ringFailure("return lift arrival");
        std::cout<<"Ranger docking lift, dock-only controls, spin down/up and full ring walk passed\n";
        const auto checkBed=[&](glm::vec2 aisle,bool woman){
            const auto savedFeet=cabin.feet;
            const auto savedLook=baseLook;
            const auto savedStyle=astronaut.style;
            const auto front=cameraFront,up=cameraUp;
            astronaut.style=woman?AstronautMesh::Style::Woman:AstronautMesh::Style::Man;
            baseLook[Appearance::Mode]=1;FitAppearance();
            cabin.suit.style=astronaut.style;
            cabin.feet=aisle;
            const float floor=cabin.upper?cabin.UpperFloor():ExplorerCabin::deck;
            cabin.StandOn(floor);
            cameraFront=shipAxes*glm::normalize(cabin.BedCenter()+glm::vec3(0,.74f,0)-cabin.Eye());
            cameraUp=shipAxes[1];
            const auto use=[&]{KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);};
            if(!cabin.CanStand(aisle) || ShipControls(false,true)!=ShipAction::Sleep){
                std::cerr<<"No bed interaction at "<<aisle.x<<","<<aisle.y<<" on deck "<<floor<<"\n";fail();
            }else{
                const bool savedVisor=astronaut.visorRaised;
                baseLook[Appearance::Mode]=0;FitAppearance();
                for(bool raised:{false,true}){
                    astronaut.visorRaised=raised;
                    use();
                    if(cabin.amenities.Busy() || cabin.SleepSlot() || cabin.feet!=aisle)fail();
                }
                baseLook[Appearance::Mode]=1;FitAppearance();
                astronaut.visorRaised=savedVisor;
                use();
                if(!cabin.amenities.Sleeping() || cabin.amenities.rig!=astronaut.PilotRig())fail();
                cabin.AnimateCrewTime(ExplorerCabin::bedDuration);
                if(!cabin.BedView() || !cabin.SleepSlot() || cabin.SleepSlot()>cabin.BedPlaces())fail();
                use();
                cabin.AnimateCrewTime(ExplorerCabin::bedDuration);
                if(cabin.BedView() || cabin.SleepSlot() || cabin.feet!=aisle || !cabin.CanStand(cabin.feet))fail();
            }
            baseLook=savedLook;astronaut.style=savedStyle;FitAppearance();
            cameraFront=front;cameraUp=up;
            cabin.suit.style=savedStyle;cabin.feet=savedFeet;cabin.StandOn(floor);
        };
        const auto checkResidences=[&]{
            for(float side:{-1.f,1.f})checkBed({side*Wayfarer::Rooms::bed.x,-14.3f},side>0);
        };
        for(unsigned tier:{1u,2u}){
            auto suite=ranger;
            suite.variant=tier;
            suite.SetGravity(true);
            unattended={};
            EnterCabin(suite,{2.64f,1.65f},false);
            WalkShip(0,{},false);
            const auto sweet=tier==2?ShipAction::Praline:ShipAction::TrayMacaron;
            const bool oldVisor=astronaut.visorRaised;
            astronaut.visorRaised=false;
            if(!UseAmenity(sweet) || cabin.amenities.Busy())fail();
            astronaut.visorRaised=true;
            for(auto choice:{sweet,ShipAction::Tea}){
                const auto target=choice==sweet?LuxuryMesh::confections:LuxuryMesh::decanter;
                cameraFront=shipAxes*glm::normalize(target-cabin.Eye());
                cameraUp=shipAxes[1];
                if(ShipControls(false,true)!=choice)fail();
                if(choice==sweet){
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                        // Exercise the aimed row without hovering a neighbour
                        // at the desktop pointer's position in a hidden window.
                        shipCursor={0,0};
                    if(tier==2)capture("nocturne-tray",true);
                    if(ShipControls(false)!=choice)fail();
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                }else KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
                const auto item=ExplorerInteraction::ServingIndex(choice);
                for(int i=0;i<60;++i)WalkShip(1.f/60,{},false);
                if(cabin.amenities.active!=item || (cabin.amenities.Serving()&15)!=item+1)fail();
                for(int i=0;i<110;++i)WalkShip(1.f/60,{},false);
                if(cabin.amenities.Busy())fail();
            }
            checkBed({-1.f,LuxuryMesh::berthZ},tier==2);
            astronaut.visorRaised=oldVisor;
        }
        {
            auto carrier=ranger;carrier.carrier=1;carrier.variant=0;
            carrier.open=0;carrier.hatch=0;carrier.rampEnabled=0;carrier.ramp=0;
            unattended={};
            EnterCabin(carrier,{0,CargoDeck::landing},false);
            auto ride=[&](int mods=0){
                KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,mods);
                if(cabin.liftTime<=0)return false;
                for(int i=0;i<360 && cabin.liftTime>0;++i){
                    cabin.Animate(1.f/60);
                    WalkShip(1.f/60,{},false);
                    if(cabin.OnThreshold() && cabin.door<.999f)return false;
                }
                return cabin.liftTime==0;
            };
            if(!ride() || !cabin.AtLift() || cabin.upper || !ride() || !cabin.upper)return false;
            checkResidences();
            if(!ride() || cabin.upper || !ride(GLFW_MOD_SHIFT) || !cabin.AtParkingLift()){
                std::cerr<<"Wayfarer elevator route failed at "<<cabin.feet.y<<" upper="<<cabin.upper<<"\n";
                return false;
            }
            std::cout<<"Wayfarer parking, flight deck and crew elevator round trip passed\n";
        }
        for(unsigned variant:{Multiplayer::MeridianHull,Multiplayer::VesperaHull}){
            auto yacht=ranger;yacht.carrier=1;yacht.variant=variant;
            // Put the Earth limb in the forward window for the seated flight test.
            const auto sunward=glm::normalize(glm::transpose(ShipFrame(2,simulationTime)) *
                -starSystem.Position(2,simulationTime));
            const auto right=glm::normalize(glm::cross(sunward,glm::dvec3(0,1,0)));
            const auto forward=glm::normalize(glm::cross(right,sunward)-.48*sunward);
            yacht.position=sunward*6900000.;
            yacht.axes=glm::mat3(glm::dmat3(right,glm::cross(forward,right),forward));
            unattended={};
            EnterCabin(yacht,{0,-2.5f},false);
            const auto use=[&](){KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);};
            use();
            for(int i=0;i<360 && cabin.liftTime>0;++i)WalkShip(1.f/60,{},false);
            if(!cabin.upper || !cabin.grand)return false;
            checkResidences();
            cameraFront=-shipAxes[2];
            for(int i=0;i<220 && !cabin.AtSkyLift();++i)WalkShip(1.f/60,{0,1},false);
            use();
            if(!cabin.SkyRide() || cabin.GrandSalon())return false;
            for(int i=0;i<240 && cabin.SkyRide();++i)WalkShip(1.f/60,{},false);
            if(!cabin.GrandSalon())return false;
            cabin.feet={GrandDeck::spaX-.24f,GrandDeck::origin+GrandDeck::spaZ};
            WalkShip(0,{},false);
            UseShipControl(ShipAction::Shower);
            if(!cabin.shower || !ShipSnapshot().shower)fail();
            UseShipControl(ShipAction::Shower);
            if(cabin.shower || ShipSnapshot().shower)fail();
            for(int index=0;index<2;++index){
                cabin.feet={GrandDeck::fridgeX[index],GrandDeck::origin-6.35f};
                WalkShip(0,{},false);
                use();
                if(ShipSnapshot().fridges!=(1u<<index) || surfaceVehicles[cargoSlot].held){fail();break;}
                auto& doors=landingGear[ShipOwner()].shutters;
                doors=GrandDeck::FridgeTravel({},cabin.fridges,1.f);
                UseShipControl(ShipAction::TakeMiddle);
                auto& item=surfaceVehicles[cargoSlot];
                if(!item.held || item.model!=PickupMesh::Id(index?PickupMesh::Kind::Macaron:PickupMesh::Kind::Cola))fail();
                item={};
                use();
                if(ShipSnapshot().fridges)fail();
                doors={};
            }
            for(int i=0;i<4;++i){
                const auto place=GrandDeck::Stand(i);
                cabin.feet={place.x,place.z};WalkShip(0,{},false);
                use();
                if(cabin.passenger!=i)return false;
                cabin.AnimateCrewTime(cabin.TransferDuration());
                const auto facing=cabin.swivel;
                for(int k=0;k<60;++k)WalkShip(1.f/60,{1,0},false);
                if(std::abs(cabin.swivel-facing)<1.f)return false;
                const auto side=i%2?1.f:-1.f;
                cameraFront=shipAxes[0]*side;
                use();
                if(cabin.passenger!=-1 || !cabin.CanStand(cabin.feet) || cabin.departingChair!=i ||
                   side*(cabin.feet.x-GrandDeck::Seat(i).x)<1.09f ||
                   std::abs(std::remainder(cabin.ExitSwivel()-cabin.swivel+facing,6.2831853f))>.001f)return false;
                cabin.AnimateCrewTime(cabin.TransferDuration()*.21f);
                if(glm::distance(cabin.SeatPelvis(),GrandDeck::Seat(i))>.001f)return false;
                cabin.AnimateCrewTime(cabin.seatTime);
            }
            checkBed({GrandDeck::bedX+LuxuryMesh::berthHalfLength+.65f,GrandDeck::bedZ},variant==Multiplayer::VesperaHull);
            const auto previousMode=baseLook[Appearance::Mode];
            baseLook[Appearance::Mode]=1;FitAppearance();
            cabin.feet={GrandDeck::bedX+LuxuryMesh::berthHalfLength+.65f,GrandDeck::bedZ};
            WalkShip(0,{},false);
            if(!cabin.CanStand(cabin.feet))return false;
            for(bool sleeping:{true,false}){
                if(!UseAmenity(ShipAction::Sleep) || cabin.amenities.Sleeping()!=sleeping ||
                   !cabin.bedTransfer || cabin.seatTime!=ExplorerCabin::bedDuration)return false;
                cabin.AnimateCrewTime(ExplorerCabin::bedDuration*.5f);
                if(!cabin.BedView())return false;
                cabin.AnimateCrewTime(cabin.seatTime);
                if(cabin.BedView()!=sleeping)return false;
            }
            cabin.feet={0,GrandDeck::helmStand};
            WalkShip(0,{},false);
            if(!cabin.CanSitAtHelm() || cabin.CanTakeControl())return false;
            use();
            if(!cabin.helmSeated)return false;
            cabin.AnimateCrewTime(cabin.TransferDuration());
            UseShipControl(ShipAction::FlightControl);
            if(cabin.walking || !cabin.SeatedPilot() || !cabin.GrandSalon())return false;
            const bool oldCockpit=cockpitView;
            cockpitView=true;
            capture(variant==Multiplayer::MeridianHull?"meridian-orbit":"vespera-orbit",true);
            cockpitView=false;
            capture(variant==Multiplayer::MeridianHull?"meridian-chase":"vespera-chase",true);
            cockpitView=oldCockpit;
            InteractShip();
            cabin.AnimateCrewTime(cabin.TransferDuration());
            if(!cabin.walking || !cabin.CanSitAtHelm() || !cabin.GrandSalon())return false;
            for(float panel:{-GrandDeck::helmX,GrandDeck::helmX}){
                cabin.feet={panel,GrandDeck::origin+GrandDeck::captainZ};
                if(!cabin.CanStand(cabin.feet) || !cabin.AtControls()){
                    std::cerr<<"Blocked bridge console at "<<panel<<"\n";return false;
                }
                const auto point=cabin.Pelvis();
                const auto eye=cabin.Eye();
                use();
                if(!cabin.walking || cabin.Pelvis()!=point)return false;
                KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                shipCursor={0,0};
                if(!shipFocus || ShipControls(false)!=ShipAction::FlightControl)return false;
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                if(!shipFocus || cabin.walking || !cabin.consolePilot || cabin.PilotEye()!=eye)return false;
                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                if(!cabin.GrandSalon() || cabin.Pelvis()!=point)return false;
                InteractShip();
                if(!cabin.walking || !cabin.GrandSalon() || cabin.Pelvis()!=point || cabin.Eye()!=eye)return false;
            }
            // Direct servings are now on the open counter beside the two
            // cabinets. Check a drink and a dessert at their actual plates.
            for(int plate:{int(LuxuryMesh::Orange),int(LuxuryMesh::Macaron)}){
                const float stationX=GrandDeck::barX+plate*GrandDeck::barPitch;
                cabin.feet={stationX,GrandDeck::origin-6.43f};
                if(!cabin.CanStand(cabin.feet)){std::cerr<<"Blocked bar at "<<stationX<<"\n";return false;}
                use();
                if(cabin.amenities.active!=plate){std::cerr<<"Wrong serving at "<<stationX<<"\n";return false;}
                for(int i=0;i<165;++i)WalkShip(1.f/60,{},false);
                if(cabin.amenities.Busy()){std::cerr<<"Still serving at "<<stationX<<"\n";return false;}
            }
            baseLook[Appearance::Mode]=previousMode;FitAppearance();
            cabin.feet={0,GrandDeck::origin};use();
            if(!cabin.SkyRide() || !cabin.GrandSalon())return false;
            for(int i=0;i<240 && cabin.SkyRide();++i)WalkShip(1.f/60,{},false);
            if(!cabin.upper || cabin.sky)return false;
            cabin.feet={0,-2.5f};use();
            for(int i=0;i<360 && cabin.liftTime>0;++i)WalkShip(1.f/60,{},false);
            if(cabin.upper || cabin.sky)return false;
            std::cout<<"Three decks, berth transfers and all four swivelling chairs passed for hull "<<variant<<"\n";
        }
        std::cout<<"Explorer checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::EdmundAtmosphere){
        StartGargantua();
        scenePanel.SetVisible(false);
        ResizeInterface();
        simulationPlaying=false;
        selectedTarget=-1;
        trajectories=false;
        visionProfile=0;
        fieldOfView=48;
        lensFlareStrength=0;
        hdrMode=true;
        optics.SetAutoExposure(false);
        blackHoleResolution=1;
        const auto target=blackHole.ResolveTarget(3,simulationTime);
        const auto source=glm::normalize(-target.position);
        const auto east=glm::normalize(glm::cross(source,glm::dvec3(0,1,0)));
        const auto north=glm::cross(east,source);
        const auto view=[&](double elevation){
            const double angle=glm::radians(elevation);
            auto radial=glm::dvec3(0);
            double surfaceRadius=0;
            // Exercise the horizon below the reference ellipsoid, where the
            // terrain depth can disagree with an analytic ground intersection.
            for(int index=0;index<32;++index){
                const double longitude=index*glm::two_pi<double>()/32;
                radial=source*std::sin(angle)+(east*std::cos(longitude)+north*std::sin(longitude))*std::cos(angle);
                surfaceRadius=blackHole.PlanetSurfaceRadius(glm::vec3(radial),simulationTime,2);
                if(surfaceRadius<target.radius-500./Astronomy::metresPerAu)break;
            }
            const auto tangent=glm::normalize(glm::cross(radial,source));
            cameraPos=target.position+radial*(surfaceRadius+2./Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(tangent+.03*radial));
            cameraUp=glm::vec3(radial);
            SyncCameraAngles();
        };
        const auto render=[&](const char* name,bool enabled,int& width,int& height){
            blackHole.SetAtmospheresEnabled(enabled);
            sceneCacheValid=false;
            capture(name,false,{},true);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
            std::vector<float> pixels(static_cast<size_t>(width)*height*4);
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());
            if(glGetError()!=GL_NO_ERROR || pixels.empty())fail();
            return pixels;
        };
        const auto addedSkyLight=[&](double angle,const char* label){
            view(angle);
            int width=0,height=0;
            const auto vacuum=render((std::string(label)+"-no-air").c_str(),false,width,height);
            const auto sky=render(label,true,width,height);
            if(vacuum.size()!=sky.size() || sky.empty()){fail();return 0.;}
            double brightestRow=0;
            for(int y=height*48/100;y<height*85/100;++y){
                double light=0;
                for(int x=width*2/5;x<width*3/5;++x){
                    const auto p=(static_cast<size_t>(y)*width+x)*4;
                    const float difference=sky[p+2]-vacuum[p+2];
                    if(!std::isfinite(difference))fail();
                    light+=std::max(0.f,difference);
                }
                brightestRow=std::max(brightestRow,light/(width*3/5-width*2/5));
            }
            return brightestRow;
        };
        const double night=addedSkyLight(-28,"edmund-night-horizon");
        const double twilight=addedSkyLight(-3,"edmund-twilight-horizon");
        const double day=addedSkyLight(20,"edmund-day-horizon");
        std::cout<<"Edmund atmospheric blue radiance night="<<night<<" twilight="<<twilight<<" day="<<day<<"\n";
        if(night>2e-5 || twilight<night+1e-4 || day<twilight+.002)fail();
        std::cout<<"Edmund atmosphere checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    const auto checkModelRays=[&](const char* name,unsigned minimum){
#ifdef RENDER_ENGINE_DX12
        using namespace NativeDX12;
        const auto previousMode=GetDlssMode();
        const bool enabled=HardwareRaysEnabled();
        if(!SetHardwareRays(true))return;
        SetDlssMode(DlssMode::Off);
        const auto passes=RayPassCount();
        sceneCacheValid=false;
        capture(name);
        const auto solids=RayGeometryCount(RayKind::Solid)+RayGeometryCount(RayKind::Helmet);
        std::cout<<name<<" solid draw ranges="<<solids<<"\n";
        if(RayPassCount()<=passes || solids<minimum || optics.UsesScreenOcclusion())fail();
        SetHardwareRays(enabled);
        SetDlssMode(previousMode);
        sceneCacheValid=false;
#endif
    };
    const auto flyUntil=[&](double fraction=1.){
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        while(flight.active && flight.elapsed<flight.duration*fraction){
            if(std::chrono::steady_clock::now()>deadline){
                std::cerr<<"System flight stalled\n";fail();CancelSystemFlight();break;
            }
            const double prior=flight.elapsed;
            AdvanceSystemFlight(1./60.);
            if(prior==flight.elapsed || (!flight.switched && !arrivingSystem && flight.elapsed>.35*flight.duration))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    if(check==RenderCheck::Planet){
        StartSolarSystem();
        scenePanel.SetVisible(false);
        ResizeInterface();
        {
            const auto go=[&](int id){SelectCatalogue(id);KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);};
            const auto origin=starSystem.camera;
            go(47);
            if(!flight.active || activeSystemTarget!=-2 || starSystem.camera!=origin)fail();
            flyUntil(.28);
            if(starSystem.camera==origin || activeSystemTarget!=-2 || !flight.active)fail();
            capture("travel-departure",false,{},true);
            KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
            auto stopped=starSystem.camera;
            AdvanceSystemFlight(.1);
            if(flight.active || starSystem.camera!=stopped)fail();
            go(49);
            go(47);
            flyUntil(.57);
            if(!flight.active || activeSystemTarget!=47 || !flight.switched)fail();
            capture("travel-cruise",false,{},true);
            flyUntil();
            auto radius=starSystem.Host().radiusSolar*Astronomy::solarRadiusAu;
            if(activeSystemTarget!=47 || std::abs(glm::length(starSystem.camera)/radius-5)>.00001 ||
               starSystem.Host().systemSeed!=Universe::SystemSeed(47))fail();
            capture("travel-arrival");
            ActivateNavigation(NavigationPanel::Action::Go,navigationCatalog.Object(-2,2,0));
            if(!flight.active || activeSystemTarget!=47)fail();
            flyUntil();
            if(activeSystemTarget!=-2 || starSystem.Selected()!=2 || starSystem.AsteroidCount()!=4096 ||
               std::abs(glm::length(starSystem.camera-starSystem.Position(2,0))/Astronomy::earthRadiusAu-5)>.001)fail();
            capture("travel-return-earth");
            if(!starSystem.IsRotationFollowing())fail();
            std::cout<<"Flight checks: departure, cancel, retarget, catalogue arrival, return to Earth\n";
        }
        {
            // Later walking checks land at the same Mars coordinates on intact ground.
            auto priorTerrain=std::exchange(EarthExcavation::World(),EarthExcavation::Terrain{});
            // Fire through the same terrain trace as the hand tool. Compare the
            // ground from a fixed free camera before and after leaving the suit.
            const auto dig=[&](int body,const char* before,const char* after){
                simulationPlaying=false;
                trajectories=false;
                const auto centre=inStarSystem?starSystem.Position(body,simulationTime):
                    BlackHole::PlanetPosition(simulationTime,body);
                const auto day=glm::normalize(-centre);
                const auto tangent=glm::vec3(glm::normalize(glm::cross(day,glm::dvec3(0,1,0))));
                cameraFront=tangent;
                cameraUp=glm::vec3(day);
                if(inStarSystem){
                    starSystem.SelectPlanet(body);
                    starSystem.camera=centre+day*(starSystem.Planets()[body].radiusEarth*Astronomy::earthRadiusAu*1.01);
                    starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
                }else{
                    cameraPos=centre+day*(InterstellarWorlds::Get(body).radiusEarth*Astronomy::earthRadiusAu*1.01);
                    ToggleLanding();
                }
                const auto site=LandingSite();
                if(site.body!=body || !(inStarSystem?starSystem.IsLanded():landed)){fail();return;}
                const auto up=(inStarSystem?starSystem.LandingAnchor():planetLanding).direction;
                const auto photo=[&](const char* name){
                    cameraFront=glm::normalize(.14f*tangent-glm::vec3(day));
                    cameraUp=glm::vec3(day);
                    SyncCameraAngles();
                    sceneCacheValid=false;
                    return capture(name,false,[&]{RenderFrame(.016f);});
                };
                const auto original=photo(before);
                ToggleAstronaut();
                const double ground=LandingDatum()+LandingElevation(up);
                animalAimOrigin=up*(ground+1.6);
                animalAimDirection=-up;
                miningHeld=true;
                MineGround(animalAimOrigin,animalAimOrigin-up*.2);
                if(!miningBeam || PropFloorRadius(body,up)>ground-1.5 ||
                   SuitCameraFraction(body,animalAimOrigin,-up*2.)<.99)fail();
                LeaveAstronaut();
                // A landed observer should see the cut again after streaming the patch out.
                EarthExcavation::World().Deactivate();
                const auto edited=photo(after);
                if(!EarthExcavation::Local(site).Contains(up*ground))fail();
                size_t changed=0;
                for(size_t i=0;i<std::min(original.size(),edited.size());i+=3)
                    if(std::abs(int(original[i])-int(edited[i]))>8)++changed;
                std::cout<<"Excavation system="<<site.system<<" body="<<body<<" changed pixels="<<changed<<"\n";
                if(changed<1000)fail();
            };
            dig(13,"moon-ground","moon-excavation");
            starSystem.ReleaseCamera();
            dig(3,"mars-ground","mars-excavation");
            // Exercise procedural relief on a dry world, independent of ocean placement.
            bool generated=false;
            for(int id=47;id<57 && !generated;++id){
                SelectCatalogue(id);
                EnterSelectedSystem(true);
                const auto& planets=starSystem.Planets();
                for(int i=0;i<int(planets.size());++i){
                    if(planets[i].gas || planets[i].wormhole || planets[i].HasSurfaceLiquid())continue;
                    dig(i,"generated-ground","generated-excavation");
                    generated=true;
                    break;
                }
            }
            if(!generated)fail();
            StartGargantua();
            dig(2,"edmund-ground","edmund-excavation");
            ToggleLanding();
            EarthExcavation::World()=std::move(priorTerrain);
        }
        StartSolarSystem();
        scenePanel.SetVisible(false);
        ResizeInterface();
        trajectories=false;
        simulationPlaying=false;
        simulationTime=0;
        visionProfile=0;
        fieldOfView=48;
        {
            // The corona must reach the limb and stay behind the photosphere.
            const auto old=starSystem.Host();
            const auto flare=lensFlareStrength;
            lensFlareStrength=0;
            starSystem.SetStellarActivity(false);
            starSystem.camera={0,0,6*Astronomy::solarRadiusAu};
            cameraFront={0,0,-1};cameraUp={0,1,0};
            const auto corona=[&](float temperature,bool enable,const char* label){
                auto source=old;source.temperature=temperature;
                starSystem.SetHost(source);starSystem.SetStellarCorona(enable);sceneCacheValid=false;
                return capture(label);
            };
            // The on-frame is also the launcher preview. Suppress the selected
            // planet marker in both exposures so it cannot contaminate the limb.
            const auto priorBody=starSystem.Selected();
            starSystem.ClearSelection();
            auto off=corona(5772,false,"corona-reference");
            auto on=corona(5772,true,"corona-sun");
            starSystem.SelectPlanet(priorBody);
            int width=0,height=0;glfwGetFramebufferSize(window,&width,&height);
            const double radius=height*.5/(std::tan(glm::radians(24.))*std::sqrt(35.));
            int samples=0,lit=0,changed=0;
            for(int y=0;y<height;++y)for(int x=0;x<width;++x){
                double r=std::hypot(x+.5-width*.5,y+.5-height*.5)/radius;
                const auto i=3*(size_t(y)*width+x);
                if(i+2>=on.size() || i+2>=off.size()){fail();break;}
                if(r>.99 && r<1.02){++samples;if(on[i]>24)++lit;}
                if(r>1.02 && r<1.20 && int(on[i])>int(off[i])+4)++changed;
            }
            std::cout<<"Solar limb continuity "<<lit<<"/"<<samples<<", coronal pixels "<<changed<<"\n";
            if(!samples || lit<samples*.97 || changed<100)fail();
            const auto coolOff=corona(3100,false,"corona-cool-reference");
            const auto cool=corona(3100,true,"corona-cool");
            int maxDifference=0;
            for(int y=-int(.45*radius);y<=int(.45*radius);++y)for(int x=-int(.45*radius);x<=int(.45*radius);++x){
                size_t i=3*((height/2+y)*width+width/2+x);
                if(i+2>=cool.size() || i+2>=coolOff.size()){fail();break;}
                for(int c=0;c<3;++c)maxDifference=std::max(maxDifference,std::abs(int(cool[i+c])-coolOff[i+c]));
            }
            std::cout<<"Corona effect inside photosphere: "<<maxDifference<<" code values\n";
            if(maxDifference>2)fail();
            starSystem.SetStellarActivity(true);
            corona(3100,true,"corona-cool-active");
            cameraFront=glm::normalize(glm::vec3(.34,.07,-1));
            corona(16000,true,"corona-hot");
            starSystem.SetHost(old);starSystem.SetStellarActivity(true);
            lensFlareStrength=flare;
            const auto& moon=starSystem.Planets().at(13);
            for(double fraction:{0.,.25,.5,.75,1.,365.25}){
                double seconds=fraction*moon.daySeconds;
                auto earth=glm::normalize(starSystem.Position(2,seconds)-starSystem.Position(13,seconds));
                if(glm::dot(earth,starSystem.WeatherFrame(13,seconds)[0])<.98)fail();
            }
            for(int side:{1,-1}){
                simulationTime=(side==1?18.:4.)*Astronomy::secondsPerDay;
                const auto center=starSystem.Position(13,simulationTime);
                const auto frame=starSystem.WeatherFrame(13,simulationTime);
                starSystem.camera=center+frame[0]*(side*moon.radiusEarth*Astronomy::earthRadiusAu*3.1);
                cameraFront=-float(side)*glm::vec3(frame[0]);cameraUp=glm::vec3(frame[1]);
                sceneCacheValid=false;
                capture(side==1?"moon-nearside":"moon-farside");
            }
            simulationTime=0;
        }
        const auto orbit=[&](int index){
            const auto& body=starSystem.Planets()[index];
            const auto center=starSystem.Position(index,simulationTime);
            const auto day=glm::normalize(-center);
            const auto up=glm::dvec3(0,1,0);
            const auto radial=glm::normalize(day+.27*glm::cross(up,day)+.24*up);
            cameraFront=glm::vec3(-radial);
            cameraUp=glm::vec3(glm::normalize(up-radial*glm::dot(up,radial)));
            SyncCameraAngles();
            starSystem.camera=center+radial*body.radiusEarth*Astronomy::earthRadiusAu*3.65;
            sceneCacheValid=false;
            capture(body.name.c_str());
        };
        for(int index=0;index<8;++index)orbit(index);
        {
            // Find a shallow marine cell in the Bahamas and survey its horizon.
            glm::dvec3 site(0);
            for(double lat=23.;lat<27 && site==glm::dvec3(0);lat+=.075)
                for(double lon=-80.5;lon<-76;lon+=.075){
                    double p=glm::radians(lat),t=glm::radians(lon);
                    glm::dvec3 n(std::cos(p)*std::cos(t),std::sin(p),-std::cos(p)*std::sin(t));
                    auto map=PlanetTerrain::EarthGeography(n);
                    if(map.x<-14 && map.x>-22 && map.y>.98){site=n;break;}
                }
            if(site==glm::dvec3(0)){fail();return false;}
            double best=-2;
            for(int h=0;h<24;++h){
                const double t=h*3600.;
                const double light=glm::dot(starSystem.WeatherFrame(2,t)*site,glm::normalize(-starSystem.Position(2,t)));
                if(light>best){simulationTime=t;best=light;}
            }
            auto up=starSystem.WeatherFrame(2,simulationTime)*site;
            auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),up));
            starSystem.camera=starSystem.Position(2,simulationTime)+up*(Astronomy::earthRadiusAu-6./Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(glm::cross(up,east)-up*.12));cameraUp=glm::vec3(up);
            fieldOfView=80;size_t turtles=0,tropical=0;
            constexpr std::array species{OceanFish::Turtle,OceanFish::Pennant,OceanFish::Clownfish,
                OceanFish::BlueTang,OceanFish::Shark,OceanFish::Dolphin};
            constexpr std::array names{"earth-turtle","earth-reef-fish","earth-clownfish",
                "earth-blue-tang","earth-shark","earth-dolphin"};
            std::array<OceanFish::Sighting,species.size()> sightings{};
            const auto diveCamera=starSystem.camera;
            {
                auto direction=cameraFront;
                auto sun=glm::normalize(-starSystem.Position(2,simulationTime));
                auto tangent=sun-up*glm::dot(sun,up);
                if(glm::length(tangent)<.001)tangent=east;
                cameraFront=glm::vec3(glm::normalize(glm::normalize(tangent)+up*.6));
                sceneCacheValid=false;
                capture("earth-reef-sun");
                cameraFront=direction;
            }
            for(int heading=0;heading<4;++heading){
                sceneCacheValid=false;SyncCameraAngles();
                capture(("earth-reef-"+std::to_string(heading)).c_str());
                turtles+=starSystem.VisibleSeaTurtles();tropical+=starSystem.VisibleTropicalFish();
                for(size_t kind=0;kind<species.size();++kind){
                    const auto animal=starSystem.NearestAnimal(species[kind]);
                    auto& best=sightings[kind];
                    if(glm::length(animal.offset)>0 && (glm::length(best.offset)==0 ||
                        glm::length(animal.offset)<glm::length(best.offset)))best=animal;
                }
                CameraMotion::Look(cameraFront,cameraUp,glm::half_pi<float>(),0,true);
            }
            std::cout<<"Reef views: turtle draws="<<turtles<<", tropical fish draws="<<tropical<<"\n";
            if(!turtles || !tropical)fail();
            for(size_t kind=0;kind<species.size();++kind){
                const auto& subject=sightings[kind];
                const bool optional=species[kind]==OceanFish::Dolphin || species[kind]==OceanFish::Shark;
                if(subject.length<=0){if(!optional)fail();continue;}
                const auto forward=glm::dvec3(subject.heading);
                const auto side=glm::normalize(glm::cross(forward,up));
                const auto offset=(species[kind]==OceanFish::Turtle?side*1.25+forward*.74+up*.92:
                    optional?side*1.45+forward*.48+up*.16:side*1.93+forward*.42+up*.25)*double(subject.length);
                const auto target=glm::dvec3(subject.offset)+(species[kind]==OceanFish::Pennant?up*.058*double(subject.length):glm::dvec3(0));
                starSystem.camera=diveCamera+(target+offset)/Astronomy::metresPerAu;
                cameraFront=glm::vec3(glm::normalize(-offset));cameraUp=glm::vec3(up);
                SyncCameraAngles();fieldOfView=kind==0?40.f:kind==1?32.f:28.f;sceneCacheValid=false;
                capture(names[kind]);
                if(!optional && starSystem.NearestAnimal(species[kind]).length<=0)fail();
            }
            // Exercise the actual renderer's multiplayer subscriptions. Follow a
            // naturally caught fish in planet-local coordinates through two frames.
            if(session.Host(0,false,true)){
                const auto start=simulationTime;
                const auto anchor=glm::transpose(starSystem.WeatherFrame(2,start))*east;
                bool framed=false;
                float dt=.016f;
                for(int patch=0;patch<12 && !framed;++patch){
                    const auto local=site*(Astronomy::earthRadiusAu-6./Astronomy::metresPerAu)
                        +anchor*(patch*45./Astronomy::metresPerAu);
                    const auto place=[&](){
                        const auto frame=starSystem.WeatherFrame(2,simulationTime);
                        starSystem.camera=starSystem.Position(2,simulationTime)+frame*local;
                        up=frame*site;cameraUp=glm::vec3(up);cameraFront=glm::vec3(frame*anchor);
                        SyncCameraAngles();sceneCacheValid=false;
                    };
                    fieldOfView=75;place();Update(dt);
                    auto& samples=session.Animals()->samples;
                    const auto found=[&](bool caught){
                        return std::any_of(samples.begin(),samples.end(),[&](const auto& sample){
                            return sample.wanted && sample.group.hasShark && (!caught || sample.group.dead.remaining>0);
                        });
                    };
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    if(!found(false))continue;
                    for(int step=0;step<80 && !found(true);++step){
                        simulationTime+=.15;
                        session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    }
                    if(!found(true))continue;
                    for(int shot=0;shot<2;++shot){
                        for(int step=0;step<(shot?6:2);++step){
                            simulationTime+=.125;
                            session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                        }
                        place();Update(dt);
                        const auto fish=starSystem.NearestDriftingFish();
                        if(!fish.length)break;
                        const auto side=glm::normalize(glm::cross(glm::dvec3(fish.heading),up));
                        const auto offset=(side*2.45+up*.32)*double(fish.length);
                        starSystem.camera+=(glm::dvec3(fish.offset)+offset)/Astronomy::metresPerAu;
                        cameraFront=glm::vec3(glm::normalize(-offset));fieldOfView=32;
                        SyncCameraAngles();sceneCacheValid=false;
                        capture(shot?"multiplayer-fish-drift":"multiplayer-fish-catch");
                        if(!starSystem.DriftingFish())break;
                        framed=shot==1;
                    }
                }
                if(!framed)fail();
                session.Leave();
            }else fail();
            fieldOfView=48;simulationTime=0;
        }
        {
            const auto initialFocus=isFocused;
            isFocused=false; // Drive motion directly, independent of the physical keyboard.
            const auto switchView=[&](){KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,0);};
            const auto toggle=[&](){KeyCallback(window,astronaut.active?1453:AstronautCommand,0,GLFW_PRESS,0);};
            const auto advance=[&](glm::vec3 input,bool run,int frames){
                for(int i=0;i<frames;++i)MoveAstronaut(input,run,1.f/60);
            };
            // Hold the helmet and exposure fixed so the coating is the only
            // material responding to the test beam. Skip the post-pass lamp.
            {
                Multiplayer::Pose suit{};
                suit.mode=Multiplayer::Pose::Suit;
                suit.bones.fill(glm::mat4(1));
                astronaut.AddVisitor(suit,{0,-1.745f,-1.45f});
                int w,h;
                glfwGetFramebufferSize(window,&w,&h);
                const auto projection=glm::perspective(glm::radians(21.f),float(w)/h,
                    float(.04/Astronomy::metresPerAu),20000.f);
                auto portrait=[&](const char* name,glm::vec3 light,float power,bool testRays=false){
                    const CameraOptics::Flashlight beam{{.24f,.12f,0},glm::normalize(glm::vec3(-.24f,-.12f,-1.25f)),power,true};
                    astronaut.LightVisors(glm::mat3(1),{&beam,1});
                    return capture(name,false,[&](){
                        glViewport(0,0,w,h);
                        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
                        optics.BeginFrame();
                        glClearColor(.009f,.014f,.022f,0);
                        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
#ifdef RENDER_ENGINE_DX12
                        const bool tracing=testRays && NativeDX12::BeginRayScene(
                            {projection,glm::vec3(0),glm::normalize(light),100.f});
                        if(testRays && tracing!=NativeDX12::HardwareRaysEnabled())fail();
#endif
                        // Freeze the hair behind the visor across the lighting comparisons.
                        astronaut.Draw(projection,glm::normalize(light),0.0);
#ifdef RENDER_ENGINE_DX12
                        if(tracing && !NativeDX12::ResolveRayScene())fail();
#endif
                        optics.Render(0,21,0,true,0,false,.016f);
#ifdef RENDER_ENGINE_DX12
                        NativeDX12::PresentScene();
#else
                        glfwSwapBuffers(window);
#endif
                    });
                };
                const auto centerRed=[&](const auto& frame){
                    double red=0;
                    for(int y=h/2-h/12;y<h/2+h/12;++y)
                        for(int x=w/2-h/12;x<w/2+h/12;++x)red+=frame[(y*w+x)*3];
                    return red/(4.*(h/12)*(h/12));
                };
                const glm::vec3 sun(.45f,.57f,.69f);
                const auto daylight=portrait("visor-day",sun,0);
                const auto bright=centerRed(daylight);
                const auto dark=centerRed(portrait("visor-night",{0,-1,0},0));
                const auto lit=centerRed(portrait("visor-flashlight",{0,-1,0},400));
                std::cout<<"Visor centre red channel, daylight / dark / flashlight = "<<bright<<" / "<<dark<<" / "<<lit<<"\n";
                if(dark<1 || bright<dark+15 || lit<dark+15)fail();
                const auto changes=[&](const auto& a,const auto& b){
                    int pixels=0;
                    for(int y=h/2-h/9;y<h/2+h/9;++y)
                        for(int x=w/2-h/9;x<w/2+h/9;++x){
                            const int i=(y*w+x)*3;
                            if(std::abs(int(a[i])-int(b[i]))>5)++pixels;
                        }
                    return pixels;
                };
                auto raised=suit;
                raised.visorRaised=true;
                astronaut.ClearVisitors();
                astronaut.AddVisitor(raised,{0,-1.745f,-1.45f});
                const auto exposed=portrait("visor-raised",sun,0);
                if(centerRed(exposed)<3 || changes(daylight,exposed)<100)fail();
                // Alternate suits have a closed dome baked into the original
                // head. Each needs an open head, even on a remote player.
                astronaut.ClearVisitors();
                for(unsigned i=0;i<3;++i){
                    auto alternate=raised;
                    alternate.style=unsigned(AstronautMesh::Style::Boy)+i;
                    astronaut.AddVisitor(alternate,{(float(i)-1)*.48f,-1.77f,-2.45f});
                }
                portrait("visor-raised-alternates",sun,0);
                // Inspect the rear seal at full down-look and the visor
                // clearance in profile at full up-look on both adult rigs.
                astronaut.ClearVisitors();
                for(unsigned i=0;i<2;++i){
                    auto tilted=suit;
                    tilted.style=i;
                    tilted.axes=glm::mat3(glm::rotate(glm::mat4(1),glm::radians(i?111.f:180.f),glm::vec3(0,1,0)));
                    SuitPhysics::TrackHead(tilted.bones,{i?-.38f:.1f,i?2.f:-2.f,1},true);
                    astronaut.AddVisitor(tilted,{i?.32f:-.32f,-1.69f,-1.72f});
                }
                portrait("visor-collar-clearance",sun,0);
                {
                    const bool previous=astronaut.skinScattering;
                    auto crew=suit;
                    crew.style=unsigned(AstronautMesh::Style::Man);
                    crew.haircut=0; // Short crop leaves the pinna visible.
                    crew.look[Appearance::Mode]=1;
                    crew.look[Appearance::Top]=2;
                    const glm::vec3 backlight(.18f,.29f,-1.f);
                    // Negative yaw brings the +X side towards the camera (+Z).
                    // Aim at the ear or finger webs so the same narrow crop
                    // compares thin tissue, independent of the rest of the rig.
                    const auto skinPair=[&](const std::string& name,glm::vec3 centre,float distance,float yaw){
                        crew.axes=glm::mat3(glm::rotate(glm::mat4(1),yaw,glm::vec3(0,1,0)));
                        astronaut.ClearVisitors();
                        astronaut.AddVisitor(crew,glm::vec3(0,0,-distance)-crew.axes*centre);
                        astronaut.skinScattering=false;
                        const auto off=portrait((name+"-off").c_str(),backlight,0);
                        astronaut.skinScattering=true;
                        const auto on=portrait((name+"-on").c_str(),backlight,0);
                        int warm=0;
                        for(int y=h/2-h/10;y<h/2+h/10;++y)
                            for(int x=w/2-h/10;x<w/2+h/10;++x){
                                const int i=(y*w+x)*3;
                                const int red=int(on[i])-off[i],blue=int(on[i+2])-off[i+2];
                                if(red>5 && red>blue+3)++warm;
                            }
                        std::cout<<name<<" backlit warm pixels = "<<warm<<"\n";
                        if(warm<100)fail();
                    };
                    const auto& kinds=Appearance::options[Appearance::Species];
                    for(int i=0;i<=kinds.Max();++i){
                        crew.look[Appearance::Species]=std::uint8_t(i);
                        skinPair(std::string("skin-ear-")+kinds.choices[i],{.082f,1.708f,.006f},.83f,-.88f);
                    }
                    crew.look[Appearance::Species]=Appearance::Human;
                    // Flex the elbow to put the bare fingers clear of the trousers.
                    const glm::vec3 elbow(.34f,1.16f,0);
                    crew.bones[AstronautMesh::ForearmX]=glm::translate(glm::rotate(
                        glm::translate(glm::mat4(1),elbow),-.42f,glm::vec3(1,0,0)),-elbow);
                    const auto fitted=Appearance::CasualPose(crew.bones,false);
                    skinPair("skin-hand",glm::vec3(fitted[AstronautMesh::ForearmX]*
                        glm::vec4(.239f,.812f,.084f,1)),.60f,-1.17f);
                    astronaut.skinScattering=previous;
                    astronaut.ClearVisitors();
                }
#ifdef RENDER_ENGINE_DX12
                if(NativeDX12::HardwareRaysAvailable()){
                    using namespace NativeDX12;
                    const bool previous=HardwareRaysEnabled();
                    const auto dlss=GetDlssMode();
                    // The second suit is behind the camera. Keep its angular
                    // size fixed when moving it beyond the secondary ray limit.
                    const auto pair=[&](float scale){
                        astronaut.ClearVisitors();
                        astronaut.AddVisitor(suit,{0,-1.745f,-1.45f});
                        auto target=suit;
                        target.axes=glm::mat3(-scale,0,0,0,scale,0,0,0,-scale);
                        astronaut.AddVisitor(target,{0,-1.25f*scale,1.8f*scale-1.25f});
                    };
                    pair(1);
                    SetHardwareRays(false);
                    SetDlssMode(DlssMode::Off);
                    const auto passes=RayPassCount();
                    const auto disabled=portrait("visor-rays-off",sun,0,true);
                    if(RayPassCount()!=passes || changes(daylight,disabled))fail();
                    SetHardwareRays(true);
                    SetDlssMode(DlssMode::Off);
                    const auto reflected=portrait("visor-rays-on",sun,0,true);
                    if(RayPassCount()<=passes || !RayGeometryCount(RayKind::Helmet))fail();
                    pair(float(visorRangeMetres));
                    const auto clipped=portrait("visor-rays-clipped",sun,0,true);
                    const auto visible=changes(disabled,reflected),distant=changes(disabled,clipped);
                    std::cout<<"Visor reflection changed pixels near="<<visible<<" clipped="<<distant<<"\n";
                    if(visible<100 || distant>visible/10)fail();
                    astronaut.ClearVisitors();
                    astronaut.AddVisitor(suit,{0,-1.745f,-float(visorRangeMetres)-2});
                    portrait("visor-distant",sun,0,true);
                    if(RayGeometryCount(RayKind::Helmet))fail();
                    astronaut.ClearVisitors();
                    astronaut.AddVisitor(raised,{0,-1.745f,-1.45f});
                    portrait("visor-raised-rays",sun,0,true);
                    if(RayGeometryCount(RayKind::Helmet) || !RayGeometryCount(RayKind::Solid))fail();
                    SetHardwareRays(previous);
                    SetDlssMode(dlss);
                }
#endif
                astronaut.ClearVisitors();
                sceneCacheValid=false;
            }
            starSystem.SelectPlanet(4);
            starSystem.camera=starSystem.Position(4,simulationTime)+glm::dvec3(.0007,0,0);
            toggle();
            if(!fallingSuit.FreeFlight() || fallingSuit.body!=4 || starSystem.IsLanded())fail();
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            if(!fallingSuit.Active())fail();
            KeyCallback(window,1453,0,GLFW_PRESS,0);
            if(fallingSuit.Active() || astronaut.active)fail();
            starSystem.SelectPlanet(3);
            const auto mars=starSystem.Position(3,0);
            starSystem.camera=mars+glm::normalize(-mars)*.00003;
            // Above the atmosphere V now enters EVA. Land before the walking checks.
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            toggle();
            // Verify that the whole detailed suit reached the renderer, even
            // when the mesh builder reduces tessellation on small parts.
            const auto suitMesh=AstronautMesh::BuildCrew(true);
            const auto suitTriangles=astronaut.TriangleCount();
            std::array<bool,AstronautMesh::JointCount> articulated{};
            for(auto index:suitMesh.indices)articulated.at(size_t(suitMesh.vertices.at(index).joint))=true;
            if(!astronaut.active || !starSystem.IsLanded() ||
               size_t(suitTriangles)*3!=suitMesh.indices.size() ||
               suitMesh.indices.size()<=AstronautMesh::Build(false).indices.size() ||
               !std::all_of(articulated.begin(),articulated.end(),[](bool present){return present;})){
                std::cerr<<"Mars entry active="<<astronaut.active<<" landed="<<starSystem.IsLanded()
                    <<" uploaded triangles="<<suitTriangles<<" expected="<<suitMesh.indices.size()/3<<"\n";
                fail();return false;
            }
            const auto origin=starSystem.camera;
            advance({0,0,1},false,60);
            const auto walk=astronaut.Speed();
            // The world clock keeps running in the suit. Check for motion
            // relative to the moving planet across camera mode changes.
            const auto anchorPoint=[&](){
                const auto& a=starSystem.LandingAnchor();
                return a.direction*(a.radiusAu*Astronomy::metresPerAu);
            };
            const auto at=anchorPoint();
            const bool moved=starSystem.camera!=origin;
            capture("astronaut-walk");
            if(glm::distance(at,anchorPoint())>.002 || !moved)fail();
#ifdef RENDER_ENGINE_DX12
            // A downward chase view exposes any copies of the suit cast
            // sideways by undersampled indirect lighting on dry terrain.
            {
                const auto front=cameraFront,up=cameraUp;
                CameraMotion::Look(cameraFront,cameraUp,0,-.49f,true);
                sceneCacheValid=false;
                checkModelRays("astronaut-ground-contact-dxr",AstronautMesh::JointCount);
                cameraFront=front;cameraUp=up;sceneCacheValid=false;
            }
#endif
            switchView();
            capture("astronaut-first-person");
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            capture("astronaut-first-person-light");
            if(!astronaut.headlamp || flashlights.size()!=1 || flashlights[0].axis.z>-.95f)fail();
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_ALT);
            if(!astronaut.visorRaised || !astronaut.firstPerson || !astronaut.headlamp)fail();
            HandleInterfaceCommand(VisorCommand,0);
            if(astronaut.visorRaised || !astronaut.firstPerson || !astronaut.headlamp)fail();
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            if(!astronaut.active || !astronaut.firstPerson || glm::distance(at,anchorPoint())>.002)fail();
            switchView();
            if(astronaut.firstPerson || fieldOfView!=54)fail();
            // Search before any target is available. The visor is temporary,
            // and an empty click must not act on the world or close the cursor.
            KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
            if(!InteractionView() || shipFocus)fail();
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
            capture("astronaut-search-visor",true);
            if(!InteractionView() || !astronaut.HelmetView() || astronaut.firstPerson || fieldOfView!=54)fail();
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(InteractionView() || astronaut.firstPerson || fieldOfView!=54)fail();
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            if(!astronaut.active || astronaut.firstPerson)fail();
            {
                // Park Vespera second, with its starboard jamb in front of the
                // player. The crew hatch and the first ship must stay closed.
                const auto look=cameraFront;
                const auto axes=ExplorerDrop::ViewAxes(cameraUp,look);
                const auto local=glm::mat3(glm::transpose(ShipFrame(3,simulationTime)))*axes;
                auto park=[&](glm::dvec3 relative,bool yacht){
                    const auto slot=fleetSlots.Next();
                    fleetSlots.Add(slot,true);
                    auto& s=unattended[slot];
                    s={};s.owner=LocalShipId(slot);s.system=activeSystemTarget;s.body=3;
                    s.carrier=yacht;s.grounded=1;s.variant=yacht?Multiplayer::VesperaHull:0;
                    s.axes=local;s.position=SuitInteractionPoint()-glm::dmat3(local)*relative;
                    return slot;
                };
                const auto scout=park({-48.,-1.35,-12.},false);
                const auto yacht=park({19.77,-1.35,-61.},true);
                cameraFront=axes*glm::normalize(glm::vec3(-.32f,.08f,1.f));
                KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                contextSearch.started-=.5;contextSearch.next=0;
                RenderFrame(.016f);
                contextSearch.next=0;
                capture("vespera-hangar-panel",true);
                if(!surfacePad.focused || surfacePad.ship!=LocalShipId(yacht) || ShipControls(false)!=ShipAction::BlastDoor)fail();
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                if(!unattended[yacht].cargoOpen || unattended[yacht].open || unattended[scout].open)fail();
                for(int i=0;i<55;++i)AdvanceUnattended(.05f);
                if(std::abs(unattended[yacht].GateOpening()-.5f)>.01f || unattended[yacht].GateReady())fail();
                ForgetShip(yacht);ForgetShip(scout);cameraFront=look;
            }
            advance({1,0,1},true,75);
            const auto run=astronaut.Speed();
            capture("astronaut-run");
            if(astronaut.HelmetView())fail();
            if(walk<.5 || run<=walk || run>4.4)fail();
            CameraMotion::Look(cameraFront,cameraUp,2.35f,0,true);
            capture("astronaut-portrait");
#ifdef RENDER_ENGINE_DX12
            if(!NativeDX12::HardwareRaysEnabled() && !optics.UsesScreenOcclusion())fail();
#else
            if(!optics.UsesScreenOcclusion())fail();
#endif
            checkModelRays("astronaut-portrait-dxr",AstronautMesh::JointCount);
            const bool worldPlaying=simulationPlaying;
            if(!worldPlaying)fail();
#ifdef _WIN32
            if(IsWindowEnabled(playButton) || engineMenu.Enabled(GLFW_KEY_SPACE))fail();
            HandleInterfaceCommand(2107,BN_CLICKED);
            HandleInterfaceCommand(GLFW_KEY_SPACE,0);
            advance({},false,1);
            if(astronaut.Airborne() || simulationPlaying!=worldPlaying)fail();
#endif
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(simulationPlaying!=worldPlaying)fail();
            advance({},false,26);
            if(!astronaut.Airborne())fail();
            capture("astronaut-jump");
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(simulationPlaying!=worldPlaying)fail();
            advance({},false,120);
            if(astronaut.Airborne())fail();
            capture("astronaut-landing");
            Multiplayer::Pose fallenSuit;
            {
                const auto site=anchorPoint();
                const auto look=glm::transpose(LandingFrame())*cameraFront;
                const float standing=astronaut.Height();
                const auto ragdollKey=[&](){KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);};
                switchView();
                ragdollKey();
                if(!astronaut.Ragdoll() || astronaut.firstPerson || astronaut.Carried())fail();
                advance({},false,270);
                const float settled=astronaut.Height();
                advance({},false,30);
                if(!std::isfinite(settled) || standing-settled<.25f ||
                   std::abs(astronaut.Height()-settled)>.08f)fail();
                sceneCacheValid=false;
                capture("astronaut-ragdoll");
                astronaut.Export(fallenSuit);
                ragdollKey();
                advance({},false,90);
                if(astronaut.Ragdoll() || !astronaut.firstPerson ||
                   astronaut.Height()<settled+.25f || simulationPlaying!=worldPlaying)fail();
                switchView();
                // Preserve the starting patch for the uneven-rock footing test.
                starSystem.MoveOnSurface(glm::dmat3(LandingFrame())*(site-anchorPoint())/Astronomy::metresPerAu,
                                         0,cameraFront,cameraUp);
                cameraFront=LandingFrame()*look;
                std::cout<<"Mars ragdoll pelvis drop="<<standing-settled<<" m, first-person recovery checked\n";
            }
            {
                // Keep medical fixtures out of the local player's saved profile.
                const auto oldCondition=condition;
                const auto oldActivity=activity;
                const auto oldStats=metabolism;
                const auto oldRate=timeRateIndex;
                const bool persist=saveAppearance;
                const auto count=remains.size();
                const auto oldItem=surfaceVehicles[cargoSlot];
                saveAppearance=false;
                condition={};
                auto consume=[&](PickupMesh::Kind kind){
                    auto& item=surfaceVehicles[cargoSlot];
                    item={};item.model=PickupMesh::Id(kind);item.held=true;
                    UseItemControl(ShipAction::ConsumeItem);
                    if(item.held)fail();
                };
                using K=PickupMesh::Kind;
                astronaut.visorRaised=false;
                auto& sealed=surfaceVehicles[cargoSlot];
                sealed={};sealed.model=PickupMesh::Id(K::Beer);sealed.held=true;
                UseItemControl(ShipAction::ConsumeItem);
                if(!sealed.held || condition.Alcohol()!=0)fail();
                astronaut.visorRaised=true;
                consume(K::Beer);consume(K::Wine);consume(K::Whiskey);
                astronaut.visorRaised=false;
                if(condition.Alcohol()<.55)fail();
                capture("crew-impairment");
                consume(K::Antidote);
                condition.Hit(CrewHealth::Chest,CrewHealth::Injury::Puncture,.18);
                consume(K::Coagulant);consume(K::TraumaGel);consume(K::Morphine);
                if(condition.InternalBleeding()>0 || condition.Morphine()<=0)fail();
                capture("crew-treatment");
                surfaceVehicles[cargoSlot]=oldItem;
                condition={};
                if(!OutsidePressure() || !astronaut.Helmeted())fail();
                astronaut.visorRaised=true;
                UpdateCondition(5.f);
                if(condition.Hypoxia()<=0 || Incapacitated())fail();
                capture("crew-pressure");
                astronaut.visorRaised=false;
                UpdateCondition(5.f);
                if(condition.Hypoxia()>0)fail();
                astronaut.visorRaised=true;
                UpdateCondition(15.f);
                advance({},false,240);
                KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);
                if(!condition.Unconscious() || !astronaut.Ragdoll())fail();
                capture("crew-unconscious");
                UpdateCondition(61.f);
                capture("crew-death");
                KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                if(!condition.Dead() || !astronaut.Ragdoll() || !astronaut.active || !lastBody)fail();
                timeRateIndex=0;
                KeyCallback(window,GLFW_KEY_PERIOD,0,GLFW_PRESS,0);
                if(timeRateIndex!=1)fail();
                timeRateIndex=WorldClock::soloLimit;
                AdvanceRemains(24.*WorldClock::rates[timeRateIndex]);
                capture("crew-remains");
                if(astronaut.vitality!=255 || !astronaut.Ragdoll())fail();
                timeRateIndex=oldRate;
                KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_CONTROL|GLFW_MOD_ALT);
                if(astronaut.active || remains.size()!=count+1 || condition.Dead())fail();
                if(remains.size()>count){
                    const auto& body=remains.back().pose;
                    const auto back=glm::dvec3(cameraFront)*-3.1;
                    const auto offset=back-glm::dvec3(cameraUp)*glm::dot(back,glm::dvec3(cameraUp));
                    starSystem.MoveOnSurface(glm::dvec3(offset)/Astronomy::metresPerAu,0,cameraFront,cameraUp);
                    const auto delta=(ShipCenter(body.body,simulationTime)-starSystem.camera+
                                      ShipFrame(body.body,simulationTime)*body.position)*Astronomy::metresPerAu;
                    cameraFront=glm::vec3(glm::normalize(delta));
                    capture("crew-departure");
                    if(!astronaut.HasModels())fail();
                    // On a witness's client, switching to freecam must retain
                    // exactly one body, including when the peer respawns later.
                    const unsigned peer=Multiplayer::MaxPlayers-1;
                    renderVisitors={{peer,body}};
                    ShowRemains(starSystem.camera,{});
                    if(!fallenGuests[peer] || remains.size()!=count+1)fail();
                    auto& witnessPose=renderVisitors.front().pose;
                    witnessPose={};
                    witnessPose.mode=Multiplayer::Pose::Camera;
                    ShowRemains(starSystem.camera,{});
                    if(fallenGuests[peer] || remains.size()!=count+2)fail();
                    witnessPose.mode=Multiplayer::Pose::Suit;
                    ShowRemains(starSystem.camera,{});
                    if(remains.size()!=count+2)fail();
                    renderVisitors.clear();
                }
                remains.resize(count);
                condition=oldCondition;activity=oldActivity;metabolism=oldStats;
                astronaut.visorRaised=false;saveAppearance=persist;
                FitAppearance();
                std::cout<<"Checked provisions, pressure recovery, sustained blackout, death, ageing and voluntary departure\n";
            }
            if(astronaut.active || !starSystem.IsLanded() || visionProfile!=0 || fieldOfView!=48)fail();
#ifdef _WIN32
            if(!IsWindowEnabled(playButton) || !engineMenu.Enabled(GLFW_KEY_SPACE))fail();
#endif
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(simulationPlaying==worldPlaying)fail();
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(simulationPlaying!=worldPlaying)fail();
            // Find an actual raised foothold in the generated Mars field.
            // Check the rendered boot transforms, including the chase-camera offset.
            starSystem.PrepareFooting();
            const auto& anchor=starSystem.LandingAnchor();
            const auto up=anchor.direction;
            const auto rotation=starSystem.WeatherFrame(3,0);
            auto x=glm::normalize(glm::cross(up,glm::transpose(rotation)*glm::dvec3(cameraFront)));
            auto z=glm::cross(x,up);
            auto ground=[&](glm::dvec3 p){
                return starSystem.LandingFloor(glm::normalize(up+p/(anchor.radiusAu*Astronomy::metresPerAu)));
            };
            glm::dvec3 place(0);
            float best=1e6f;
            for(int i=-15;i<=15;++i)for(int j=-15;j<=15;++j){
                auto p=(x*double(i)+z*double(j))*.14;
                float left=ground(p+x*.16),right=ground(p-x*.16);
                float score=std::abs(left-right-.19f);
                for(double s:{-.16,.16}){
                    float h=s>0?left:right;
                    score+=.25f*(std::abs(h-ground(p+x*s+z*.19))+std::abs(h-ground(p+x*s-z*.1)));
                }
                if(score<best){place=p;best=score;}
            }
            starSystem.MoveOnSurface(rotation*place/Astronomy::metresPerAu,0,cameraFront,cameraUp);
            toggle();
            advance({},false,60);
            CameraMotion::Look(cameraFront,cameraUp,3.05f,0,true);
            auto oldRange=astronaut.range;
            astronaut.range=2.42f;
            capture("astronaut-footing");
            auto soles=astronaut.Soles();
            float difference=glm::dot(soles[0]-soles[1],cameraUp);
            std::cout<<"Mars boot elevation difference="<<difference<<" m\n";
            if(!(difference>.06f && difference<.4f))fail();
            const auto savedField=fieldOfView;
            fieldOfView=24;
            sceneCacheValid=false;
            capture("astronaut-weave");
            {
                // Keep the lighting, camera and terrain fixed across materials.
                const auto prior=astronaut.weather;
                const auto original=baseLook;
                const auto body=astronaut.style;
                const auto hair=astronaut.haircuts;
                const auto surface=[&](const char* name){
                    sceneCacheValid=false;
                    return capture(name,false,[&]{RenderFrame(.016f);});
                };
                const auto measure=[&](const auto& a,const auto& b){
                    size_t pixels=0;
                    for(size_t i=0;i<a.size();i+=3)
                        if(std::abs(int(a[i])-b[i])+std::abs(int(a[i+1])-b[i+1])+std::abs(int(a[i+2])-b[i+2])>15)++pixels;
                    return pixels;
                };
                auto& worn=astronaut.weather;
                worn={};
                const auto dry=surface("weather-dry");
                worn.Advance(.1f,0,0,0,0,1,{});
                fieldOfView=49;
                surface("weather-trail");
                fieldOfView=24;
                worn.Advance(20,0,0,1,0,0,{});
                const auto rain=surface("weather-rain");
                worn={};
                worn.Advance(32,0,0,0,1,0,{});
                const auto frost=surface("weather-snow");
                const auto wetPixels=measure(dry,rain),snowPixels=measure(dry,frost);
                if(wetPixels<500 || snowPixels<500)fail();
                std::cout<<"Suit weather pixels wet="<<wetPixels<<" snow="<<snowPixels<<"\n";
                astronaut.style=AstronautMesh::Style::Woman;
                astronaut.haircuts[1]=6;
                baseLook={};
                baseLook[Appearance::Mode]=1;
                baseLook[Appearance::Top]=7;
                baseLook[Appearance::Bottom]=5;
                baseLook[Appearance::FabricColor]=4;
                baseLook[Appearance::HairColor]=1;
                FitAppearance();
                fieldOfView=48;
                worn={};
                const auto still=surface("weather-skirt-still");
                worn.Advance(1,0,0,0,0,0,{17,3});
                const auto gust=surface("weather-skirt-wind");
                if(measure(still,gust)<120)fail();
                worn.Advance(32,0,0,0,1,0,{3,1});
                fieldOfView=46;
                surface("weather-hair-snow");
                worn.Advance(30,0,0,1,0,0,{2,-1});
                surface("weather-hair-rain");
                fieldOfView=24;
                worn=prior;astronaut.style=body;astronaut.haircuts=hair;baseLook=original;
                FitAppearance();
                sceneCacheValid=false;
            }
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            capture("astronaut-headlamps");
            if(!astronaut.headlamp || flashlights.size()!=1 || glm::length(flashlights[0].mount)<1.f)fail();
            KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
            fieldOfView=savedField;
            if(session.Host(0,false,true)){
                Multiplayer::Session peer;
                if(!peer.Join("127.0.0.1",session.BoundPort()))fail();
                astronaut.range=4.1f;
                float dt=.016f;
                Update(dt);
                auto guest=localPlayer;
                guest.candela=1600;
                guest.adaptiveLamp=1;
                guest.position+=glm::dvec3(guest.axes[0])/Astronomy::metresPerAu;
                double time=0;int rate=0;bool play=false;
                for(int i=0;i<180 && (session.Visitors().empty() || !peer.ChatReady());++i){
                    peer.Tick(guest,time,rate,play);
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                if(session.Visitors().empty() || guest.mode!=Multiplayer::Pose::Suit)fail();
                sceneCacheValid=false;
                capture("astronaut-multiplayer");
                if(astronaut.headlamp || flashlights.size()!=1 || flashlights[0].candela!=1600)fail();
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                capture("astronaut-multiplayer-lights");
                if(!astronaut.headlamp || flashlights.size()!=2 || localPlayer.candela!=1600)fail();
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                const bool playingBefore=simulationPlaying;
                KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
                if(!typingChat || simulationPlaying!=playingBefore)fail();
                for(char c:std::string("Meet at the ridge"))AppendChat(c);
                AppendChat(0x1f422);
                KeyCallback(window,GLFW_KEY_BACKSPACE,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                if(typingChat || !peer.SendChat("I see you!"))fail();
                for(int i=0;i<160 && (session.ChatRevision()<2 || peer.ChatRevision()<2);++i){
                    peer.Tick(guest,time,rate,play);
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                if(session.ChatRevision()!=2 || session.ChatHistory()!=peer.ChatHistory())fail();
                auto command=[&](const char* text){
                    KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                    while(*text)AppendChat(*text++);
                    KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                    if(typingChat)fail();
                };
                unsigned move=0;
                if(!peer.SubmitChat("/name Red Dune",move))fail();
                auto networkTick=[&]{
                    peer.Tick(guest,time,rate,play);
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                };
                command("/name Nova");
                for(int i=0;i<150 && session.PlayerName(1)!="Red Dune";++i)networkTick();
                command("/players");
                capture("astronaut-chat-feed",true);
                if(!chatHud.texture || chatHud.typing || chatHud.revision!=session.ChatRevision())fail();
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                for(char c:std::string("Heading to the landing site"))AppendChat(c);
                capture("astronaut-multiplayer-chat",true);
                const auto& history=session.ChatHistory();
                const auto containsLine=[&](const char* text){
                    return std::any_of(history.begin(),history.end(),[&](const auto& line){return line.find(text)!=std::string::npos;});
                };
                if(!chatHud.texture || !chatHud.typing || chatHud.draft!=chatDraft || chatHud.name!="Nova" ||
                   !containsLine("Meet at the ridge") || !containsLine("[1] Nova (you)   [2] Red Dune"))fail();
                KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
                if(typingChat)fail();
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                for(char c:std::string("Hold position"))AppendChat(c);
                if(!typingChat || !partyDraft || !DrawChat(800,600) || !chatHud.party)fail();
                KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                if(!typingChat || partyDraft || !chatDraft.empty())fail();
                KeyCallback(window,GLFW_KEY_ESCAPE,0,GLFW_PRESS,0);
                {
                    using Status=Multiplayer::SocialStatus;
                    using Action=Multiplayer::SocialAction;
                    const auto previous=guest;
                    const auto normal=starSystem.LandingAnchor().direction;
                    const glm::dvec3 look(glm::transpose(LandingFrame())*cameraFront);
                    const auto forward=glm::normalize(look-normal*glm::dot(normal,look));
                    guest=localPlayer;
                    guest.position+=1.45*forward/Astronomy::metresPerAu;
                    guest.axes[0]*=-1;guest.axes[2]*=-1;
                    for(int i=0;i<24;++i)networkTick();
                    const auto agree=[&](Status status){
                        for(int i=0;i<120;++i){
                            networkTick();
                            if(session.SocialOf(session.Self()).status==status &&
                               peer.SocialOf(peer.Self()).status==status)return true;
                        }
                        return false;
                    };
                    const auto select=[&](int row,int count,const char* shot=nullptr){
                        KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                        if(!socialPanel.open || socialPanel.count!=count || socialPanel.target!=peer.Self())return false;
                        if(row!=socialPanel.selected)ScrollCallback(window,0,socialPanel.selected-row);
                        if(shot){
                            capture(shot,true);
                            if(!socialPrompt.texture || !socialPanel.open)return false;
                        }
                        if(socialPanel.selected!=row)return false;
                        MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                        KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                        return !shipFocus && !socialPanel.open;
                    };
                    if(!select(0,3,"player-interaction-menu") || !agree(Status::Pending)){fail();return false;}
                    const auto invitation=peer.SocialOf(peer.Self());
                    if(invitation.action!=Action::HoldHands || invitation.initiator!=session.Self()){fail();return false;}
                    capture("player-hand-offer",true);
                    if(!peer.AcceptSocial(invitation.serial) || !agree(Status::Active)){fail();return false;}
                    capture("player-hand-hold",true);
                    if(!select(0,1) || !agree(Status::None)){fail();return false;}
                    if(!peer.RequestSocial(session.Self(),Action::HoldHands) || !agree(Status::Pending)){fail();return false;}
                    if(!select(0,2,"player-incoming-invitation") || !agree(Status::Active)){fail();return false;}
                    if(!peer.CancelSocial() || !agree(Status::None)){fail();return false;}
                    if(!select(1,3) || !agree(Status::Pending) ||
                       peer.SocialOf(peer.Self()).action!=Action::Kiss || !peer.DeclineSocial() ||
                       !agree(Status::None)){fail();return false;}
                    if(!select(2,3) || !agree(Status::Pending) ||
                       peer.SocialOf(peer.Self()).action!=Action::Procreate){fail();return false;}
                    capture("player-family-invitation",true);
                    if(!peer.DeclineSocial() || !agree(Status::None) || session.ConsumeNewBaby()){fail();return false;}
                    SyncSocial(0);
                    guest=previous;
                    for(int i=0;i<24;++i)networkTick();
                    std::cout<<"Checked player invitations, both hand leaders, and cancellation through the interaction menu\n";
                }
                const auto companionCommand=[&](int row,bool captureMenu=false){
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                    if(!shipFocus || !companionPanel.open || companionPanel.selected!=0)return false;
                    if(row)ScrollCallback(window,0,-row);
                    if(captureMenu){
                        capture("companion-commands",true);
                        if(!companionPrompt.texture || !companionPanel.open || localPlayer.companion)return false;
                    }
                    if(companionPanel.selected!=row)return false;
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                    return !shipFocus && !companionPanel.open;
                };
                {
                    // A downed guest lies just ahead of the player's boots. Use the
                    // same hold-F targets and host arbitration as a live rescue.
                    const auto upright=guest;
                    const auto normal=starSystem.LandingAnchor().direction;
                    const glm::dvec3 look(glm::transpose(LandingFrame())*cameraFront);
                    const auto forward=glm::normalize(look-normal*glm::dot(normal,look));
                    guest=localPlayer;
                    guest.ragdoll=guest.rescuable=1;
                    guest.bones=fallenSuit.bones;
                    guest.position+=(1.35*forward-.55*normal)/Astronomy::metresPerAu;
                    for(int i=0;i<32;++i)networkTick();
                    const auto choose=[&](int row,ShipAction action,Multiplayer::Carry style){
                        KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                        shipCursor={0,0}; // Wheel selection is independent of the projected player position.
                        if(row)ScrollCallback(window,0,-1);
                        if(action==ShipAction::CarryBack)capture("astronaut-rescue-controls",true);
                        if(!shipFocus || ShipControls(false)!=action)fail();
                        MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                        KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                        const auto confirmed=[&](){
                            return session.CarryStyle(peer.Self())==style && peer.CarryStyle(peer.Self())==style;
                        };
                        for(int i=0;i<100 && !confirmed();++i)networkTick();
                        if(shipFocus || !confirmed())fail();
                        sceneCacheValid=false;
                    };
                    choose(0,ShipAction::CarryBack,Multiplayer::Carry::Back);
                    capture("astronaut-carry-back");
                    choose(0,ShipAction::CarryShoulder,Multiplayer::Carry::Shoulder);
                    capture("astronaut-carry-shoulder");
                    choose(1,ShipAction::SetDown,Multiplayer::Carry::None);
                    if(session.PassengerOf(session.Self())!=Multiplayer::MaxPlayers)fail();
                    // Carry the guest from the ground through an open hatch. The
                    // network pair must survive the change to hull coordinates.
                    SyncRescue(0);
                    choose(1,ShipAction::CarryShoulder,Multiplayer::Carry::Shoulder);
                    SyncRescue(0);
                    const auto site=SuitInteractionPoint();
                    const auto surfacePose=localPlayer;
                    const auto front=cameraFront;
                    const bool first=astronaut.firstPerson;
                    const auto slot=fleetSlots.Next();
                    if(!fleetSlots.Add(slot,true)){fail();return false;}
                    auto& parked=unattended[slot];
                    parked.owner=LocalShipId(slot);parked.system=activeSystemTarget;parked.body=3;
                    parked.grounded=parked.open=parked.rampEnabled=1;parked.hatch=parked.ramp=1;
                    parked.axes=glm::mat3(glm::dmat3(glm::cross(normal,forward),normal,forward));
                    parked.position=site+normal*(ExplorerCabin::belly-.88)+forward*10.4;
                    session.PublishShip(parked);
                    for(int i=0;i<20;++i)networkTick();
                    KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,0);
                    if(!pilot.Active() || !cabin.walking || !cabin.OnRamp() || ShipOwner()!=LocalShipId(slot) ||
                       rescue.passenger!=peer.Self()){fail();return false;}
                    cameraFront=shipAxes[2];
                    for(int step=0;step<600 && cabin.feet.y< -3.f;++step){
                        WalkShip(1.f/60,{0,1},false);
                        if(step%4)continue;
                        ShareView(starSystem.camera,false,{},720);
                        if(!localPlayer.rescuable || localPlayer.walking!=ShipOwner()+1){fail();return false;}
                        guest.walking=localPlayer.walking;
                        guest.axes=localPlayer.axes;
                        guest.crew=localPlayer.crew+SuitRagdoll::CarryOffset(true);
                        guest.position=(pilot.position+heading*glm::dvec3(guest.crew))/Astronomy::metresPerAu;
                        networkTick();
                        SyncRescue(1.f/60);
                    }
                    if(!cabin.Inside() || guest.crew.z<=ExplorerCabin::sill || rescue.passenger!=peer.Self() ||
                       peer.CarrierOf(peer.Self())!=session.Self()){fail();return false;}
                    KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);
                    for(int i=0;i<100 && peer.CarrierOf(peer.Self())!=Multiplayer::MaxPlayers;++i)networkTick();
                    SyncRescue(0);
                    if(RescueBusy() || peer.CarrierOf(peer.Self())!=Multiplayer::MaxPlayers || !cabin.Inside())fail();
                    // Replay the rider's side, including the transition from a
                    // moving shoulder socket to a resting body on the deck.
                    rescue.carrier=peer.Self();
                    rescue.style=Multiplayer::Carry::Shoulder;
                    FollowRescuer(localPlayer);
                    if(!cabin.downed || !(glm::distance(cabin.feet,cabin.rescuerFeet)<1.2f))fail();
                    PlacePassenger();
                    ResetRescue();
                    for(int i=0;i<90;++i)WalkShip(1.f/60,{},false);
                    if(!cabin.Inside() || !cabin.CanStand(cabin.feet) || !cabin.downed)fail();
                    KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);
                    if(cabin.downed || !cabin.walking)fail();
                    std::cout<<"Checked carrying a player aboard, deck release and recovery\n";
                    {
                        const auto savedCabin=cabin;
                        const auto toggleFall=[&]{KeyCallback(window,GLFW_KEY_X,0,GLFW_PRESS,0);};
                        const auto peerSeesFall=[&](bool down){
                            ShareView(starSystem.camera,true,{},720);
                            for(int i=0;i<120;++i){
                                networkTick();
                                for(const auto& v:peer.Visitors())
                                    if(v.id==session.Self() && v.pose.walking==ShipOwner()+1 &&
                                       v.pose.rescuable && bool(v.pose.ragdoll)==down &&
                                       glm::distance(v.pose.crew,cabin.Pelvis())<.03f)return true;
                            }
                            return false;
                        };
                        // Fall from a standing pose in the aisle, without a rescuer.
                        cabin.feet={0,-1.6f};
                        cabin.suit={};
                        cabin.thirdPerson=false;
                        WalkShip(0,{},false);
                        const auto standing=cabin.suit.Height();
                        toggleFall();
                        if(!cabin.downed || !cabin.thirdPerson || !RescueBusy())fail();
                        for(int i=0;i<180;++i)WalkShip(1.f/60,{},false);
                        const auto settled=cabin.suit.Height();
                        if(!(settled>ExplorerCabin::deck && settled<standing-.25f) ||
                           !cabin.Inside() || !peerSeesFall(true))fail();
                        capture("player-ship-ragdoll");
                        toggleFall();
                        if(cabin.downed || cabin.thirdPerson || RescueBusy() ||
                           cabin.suit.Height()<settled+.25f || !peerSeesFall(false))fail();
                        // A floating suit keeps its hull-relative momentum until gravity returns.
                        cabin.thirdPerson=true;
                        cabin.SetGravity(false);
                        cabin.suit.SetAirborneMotion(.12f,{0,0,1});
                        const auto start=cabin.feet;
                        toggleFall();
                        for(int i=0;i<18;++i)WalkShip(1.f/60,{},false);
                        if(!cabin.downed || cabin.feet.y-start.y<.12f || cabin.suit.Height()<-.04f)fail();
                        cabin.SetGravity(true);
                        for(int i=0;i<180;++i)WalkShip(1.f/60,{},false);
                        if(!(cabin.suit.Height()<standing-.25f))fail();
                        toggleFall();
                        if(cabin.downed || !cabin.thirdPerson || !cabin.walking)fail();
                        MoveToChair(0);
                        // Ordinary mouse look must take over mid-sit without skipping the animation.
                        const auto captured=mouseCaptured;
                        const auto focused=isFocused;
                        isFocused=true;
                        SetMouseCaptured(true);
                        cabin.AnimateCrewTime(cabin.TransferDuration()*.5f);
                        const auto remaining=cabin.seatTime;
                        auto eye=cabin.Eye();
                        auto gaze=glm::transpose(shipAxes)*cameraFront;
                        cabin.BlendSeat(eye,gaze);
                        MouseCallback(window,100,100);
                        MouseCallback(window,320,160);
                        if(!cabin.manualSeatLook || remaining<=0 || cabin.seatTime!=remaining ||
                           glm::distance(cameraFront,shipAxes*gaze)<.001f)fail();
                        const auto manual=glm::transpose(shipAxes)*cameraFront;
                        gaze=manual;
                        cabin.BlendSeat(eye,gaze);
                        if(gaze!=manual)fail();
                        cabin.AnimateCrewTime(remaining);
                        const auto forward=cameraFront;
                        SetMouseCaptured(false);
                        KeyCallback(window,GLFW_KEY_RIGHT_ALT,0,GLFW_PRESS,0);
                        MouseCallback(window,100,100);
                        MouseCallback(window,320,160);
                        isFocused=focused;
                        if(!pilotLooking || glm::length(pilotLook)<.1f || cameraFront!=forward)fail();
                        toggleFall();
                        if(cabin.downed || cabin.passenger!=0)fail();
                        MoveToChair(-1);
                        if(pilotLooking || mouseCaptured || pilotLook!=glm::vec2(0))fail();
                        SetMouseCaptured(captured);
                        cabin=savedCabin;
                        std::cout<<"Checked voluntary cabin ragdoll, peer recovery, zero-G drift and camera restoration\n";
                    }
                    AdoptBaby(Hybrid::babyGirl);
                    if(!companionCommand(0) || CarriedCompanion() || companionMotion.pose.walking!=ShipOwner()+1 ||
                       companionMotion.pose.form!=Hybrid::babyGirl || !companionCommand(0) ||
                       CarriedCompanion()!=Hybrid::babyGirl){fail();return false;}
                    companion={};
                    LeaveAstronaut();
                    ForgetShip(slot);
                    cameraFront=front;
                    LandSuit(3,site,first);
                    localPlayer=surfacePose;
                    guest=upright;
                    for(int i=0;i<24;++i)networkTick();
                }
                const auto savedEye=starSystem.camera;
                const auto savedFront=cameraFront;
                const auto savedSite=anchorPoint();
                const auto savedLook=glm::transpose(LandingFrame())*savedFront;
                // Mars keeps moving during the captures. Return to the same
                // planet-fixed patch and replant the boots after each exit.
                const auto restoreSite=[&]{
                    LeaveAstronaut();
                    starSystem.MoveOnSurface(ShipFrame(3,simulationTime)*(savedSite-anchorPoint())/Astronomy::metresPerAu,
                                             0,cameraFront,cameraUp);
                    cameraFront=LandingFrame()*savedLook;
                    ToggleAstronaut();
                    cameraFront=LandingFrame()*savedLook;
                };
                command("/tp nobody");
                if(starSystem.camera!=savedEye || !astronaut.active)fail();
                for(int i=0;i<24;++i)networkTick();
                command("/tp red dune");
                const double moved=glm::length(starSystem.camera-savedEye)*Astronomy::metresPerAu;
                if(!astronaut.active || starSystem.LandingBody()!=3 || moved<2 || moved>10)fail();
                std::cout<<"Named teleport on Mars moved "<<moved<<" m\n";
                restoreSite();
                const auto syncCompanion=[&](unsigned carried,unsigned ground){
                    ShareView(starSystem.camera,false,{},720);
                    if(localPlayer.companion!=carried || CarriedCompanion()!=carried)return false;
                    session.PublishCompanion(companionMotion.loose?companionMotion.pose:Multiplayer::CompanionPose{});
                    for(int i=0;i<120;++i){
                        networkTick();
                        if(peer.CompanionOf(session.Self()).form!=ground)continue;
                        for(const auto& player:peer.Visitors())
                            if(player.id==session.Self() && player.pose.companion==carried)return true;
                    }
                    return false;
                };
                AdoptBaby(Hybrid::babyBoy);
                if(!syncCompanion(Hybrid::babyBoy,0)){fail();return false;}
                // Scrolling highlights a command. Releasing F without clicking must cancel it.
                KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,0);
                if(!shipFocus || !companionPanel.open){fail();return false;}
                ScrollCallback(window,0,-1);
                if(companionPanel.selected!=1)fail();
                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                if(shipFocus || companionPanel.open || CarriedCompanion()!=Hybrid::babyBoy)fail();
                if(!companionCommand(0) || companionMotion.order!=CompanionOrder::Stay ||
                   !syncCompanion(0,Hybrid::babyBoy)){fail();return false;}
                if(!companionCommand(1) || companionMotion.order!=CompanionOrder::Follow){fail();return false;}
                const auto beforeFollow=companionMotion.pose.position;
                StepCompanion(.1f);
                if(glm::distance(beforeFollow,companionMotion.pose.position)<.01 ||
                   glm::distance(SuitInteractionPoint(),beforeFollow)<=glm::distance(SuitInteractionPoint(),companionMotion.pose.position))fail();
                if(!companionCommand(2) || companionMotion.order!=CompanionOrder::Stay){fail();return false;}
                const auto beforeStay=companionMotion.pose.position;
                StepCompanion(.1f);
                if(companionMotion.pose.position!=beforeStay)fail();
                for(int row:{3,4}){
                    if(!companionCommand(row)){fail();return false;}
                    StepCompanion(.1f);
                    if(companionMotion.order!=CompanionOrder::Stay || companionMotion.pose.position!=beforeStay)fail();
                }
                if(!companionCommand(0) || !syncCompanion(Hybrid::babyBoy,0)){fail();return false;}
                // Companion actions require keyboard focus, including dismissal.
                const bool previousFocus=isFocused;
                isFocused=true;
                KeyCallback(window,GLFW_KEY_N,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                isFocused=previousFocus;
                if(companion.species || !syncCompanion(0,0)){fail();return false;}
                constexpr unsigned fox=Mammal::Fox+1;
                companion.Start(fox,10);
                companion.Start(Mammal::Wolf+1,20);
                AdvanceCompanion(69.99);
                if(companion.Riding())fail();
                AdvanceCompanion(70);
                if(companion.Riding()!=fox)fail();
                capture("astronaut-companion");
                if(localPlayer.companion!=fox)fail();
                if(!companionCommand(0) || !syncCompanion(0,fox)){fail();return false;}
                if(!companionCommand(0,true) || !syncCompanion(fox,0)){fail();return false;}
                std::cout<<"Checked companion commands on deck and Mars, including remote pickup and release\n";
                // Exercise the same inputs as both socket endpoints. Slot zero
                // belongs to a different player after reversing the connection.
                auto ownSpawns=[&](unsigned player){
                    auto press=[&](int key){KeyCallback(window,key,0,GLFW_PRESS,0);};
                    if(session.Self()!=player || !astronaut.active){fail();return false;}
                    auto& prop=surfaceVehicles[cargoSlot];
                    // The other endpoint publishes while our filtered catalog
                    // is open. Reverse host and guest to test both directions.
                    SyncProps();
                    press(GLFW_KEY_TAB);
                    spawnMenu.ResetFilters();
                    for(char c:std::string("#custom relay"))AppendChat(c);
                    if(!spawnMenu.open || !spawnMenu.hits.empty()){fail();return false;}
                    auto asset=std::make_shared<SharedProp::Model>();
                    asset->name="Relay "+std::to_string(player);
                    asset->handling=SharedProp::Handling::Static;
                    for(auto v:{glm::vec3(-.5f,0,0),glm::vec3(.5f,0,0),glm::vec3(0,1,0)})
                        asset->vertices.push_back({v,{0,0,1},{.2f,.8f,1},{}});
                    for(int i=0;i<200 && !peer.ChatReady();++i)networkTick();
                    if(!peer.SubmitProp(asset)){fail();return false;}
                    for(int i=0;i<250 && !session.PropRevision();++i)networkTick();
                    SyncProps();
                    const int shared=spawnMenu.Selected();
                    if(!spawnMenu.open || spawnMenu.query!="#custom relay" || !Fleet::Fixed(shared) ||
                       Fleet::Shared(shared)->name!=asset->name){fail();return false;}
                    press(GLFW_KEY_ENTER);
                    if(prop.model!=shared || !prop.fixed){fail();return false;}
                    DismissVehicle(cargoSlot);
                    std::cout<<"Live prop catalog refreshed for player "<<player<<"\n";
                    CycleVehicle(false,PickupMesh::first);
                    press(GLFW_KEY_E);
                    if(!prop.held){fail();return false;}
                    press(GLFW_KEY_E);
                    if(prop.held){fail();return false;}
                    DismissVehicle(cargoSlot);
                    CycleVehicle(false,6);
                    if(prop.model!=6){fail();return false;}
                    press(GLFW_KEY_F);
                    if(!shipFocus || vehicleFocus.owner!=player || vehicleFocus.slot!=cargoSlot){fail();return false;}
                    int w,h;
                    glfwGetWindowSize(window,&w,&h);
                    shipCursor=glm::vec2(w-scenePanel.Width(),h)*.5f;
                    if(!player)capture("astronaut-cargo-actions",true);
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                    if(shipFocus || glm::length(prop.velocity)<1.){fail();return false;}
                    CycleVehicle(false,2);
                    auto& bike=surfaceVehicles[0];
                    if(bike.model!=2){fail();return false;}
                    // A closer crate behind the player must not steal the bike's input.
                    const auto point=SuitInteractionPoint();
                    bike.position=point+bike.axes[2]*3.-bike.axes[1]*.9;
                    prop.position=point-bike.axes[2]*1.4-bike.axes[1]*.9;
                    const auto parked=bike.position;
                    press(GLFW_KEY_E);
                    if(vehicleControls.target!=player || vehicleControls.slot!=0){fail();return false;}
                    DismissVehicle(cargoSlot);
                    bike.position+=bike.axes[2]*10.;
                    UpdateVehicles(0);
                    if(driving || vehicleActionUntil>0){fail();return false;}
                    bike.position=parked;
                    bike.driver=peer.Self();
                    press(GLFW_KEY_F);
                    if(shipFocus || vehicleActionUntil>0){fail();return false;}
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                    bike.driver=Multiplayer::MaxPlayers;
                    press(GLFW_KEY_F);
                    KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
                    UpdateVehicles(0);
                    if(!driving || drivingRemote || bike.driver!=player){fail();return false;}
                    const auto checkRideLook=[&]{
                        const bool focus=isFocused,captured=mouseCaptured;
                        const auto forward=cameraFront;
                        const auto keys=vehicleControls.keys;
                        SetMouseCaptured(false);
                        press(GLFW_KEY_RIGHT_ALT);
                        press(GLFW_KEY_LEFT_ALT);
                        KeyCallback(window,GLFW_KEY_RIGHT_ALT,0,GLFW_RELEASE,0);
                        isFocused=true;
                        MouseCallback(window,100,110);
                        MouseCallback(window,410,110);
                        isFocused=focus;
                        UpdateVehicles(0);
                        if(!pilotLooking || !mouseCaptured || !driving || vehicleControls.keys!=keys ||
                           glm::dot(cameraFront,forward)>.98f)fail();
                        KeyCallback(window,GLFW_KEY_LEFT_ALT,0,GLFW_RELEASE,0);
                        if(pilotLooking || mouseCaptured)fail();
                        SetMouseCaptured(captured);
                    };
                    const auto axesBefore=bike.axes;
                    checkRideLook();
                    if(bike.axes!=axesBefore)fail();
                    if(riderMotion.x>=0){fail();return false;}
                    for(int tick=0;tick<300 && riderMotion.x<.50f;++tick)UpdateVehicles(1.f/60);
                    if(!driving || riderMotion.x<.50f || riderMotion.x>.52f){fail();return false;}
                    if(!player)capture("bike-mount");
                    for(int tick=0;tick<75;++tick)UpdateVehicles(1.f/60);
                    if(!driving || riderMotion.x!=1){fail();return false;}
                    if(!player)capture("bike-free-look");
                    // Exercise the same wheel-to-fleet path used when a guest
                    // borrows a moving bike. Only the front wheel meets the lip.
                    auto rolling=bike;
                    const double road=glm::length(parked);
                    rolling.Advance(.05,9.81,{.6,1},false,[&](glm::dvec3 n){
                        return road+(glm::dot(n*road-parked,bike.axes[2])>.45?.07:0.);
                    });
                    auto borrowed=rolling.Snapshot();
                    borrowed.axes=glm::mat3(bike.axes);
                    if(borrowed.wheels[0].angle<.001f || borrowed.wheels[1].steer>=0 ||
                       borrowed.wheels[1].travel<=borrowed.wheels[0].travel){fail();return false;}
                    press(GLFW_KEY_E);
                    if(driving || !astronaut.active || bike.driver!=Multiplayer::MaxPlayers){fail();return false;}
                    DismissVehicle(0);
                    restoreSite();
                    if(!astronaut.active || astronaut.firstPerson){fail();return false;}
                    // Keep the same pod when the other endpoint owns the bike.
                    Multiplayer::SurfaceFleet other{};
                    borrowed.driver=Multiplayer::MaxPlayers;
                    borrowed.position=parked;
                    borrowed.velocity={};
                    other[1]=borrowed;
                    auto syncBike=[&]{
                        peer.PublishVehicles(other);
                        for(int i=0;i<160;++i){
                            networkTick();
                            UpdateVehicles(0);
                            const auto& remote=remoteVehicles[peer.Self()*surfaceStride+1];
                            const unsigned guest=other[1].childSeat?other[1].childSeat-1:Multiplayer::MaxPlayers;
                            if(remote.model==other[1].model && remote.driver==other[1].driver &&
                               remote.passenger==guest)return true;
                        }
                        return false;
                    };
                    if(!syncBike()){fail();return false;}
                    press(GLFW_KEY_E);
                    if(vehicleControls.target!=peer.Self() || vehicleControls.slot!=1){fail();return false;}
                    other[1].driver=player;
                    if(!syncBike() || !driving || !drivingRemote){fail();return false;}
                    checkRideLook();
                    const auto& remoteWheels=remoteVehicles[peer.Self()*surfaceStride+1].wheels;
                    if(std::abs(remoteWheels[1].travel-borrowed.wheels[1].travel)>.004f ||
                       std::abs(remoteWheels[1].steer-borrowed.wheels[1].steer)>.006f)fail();
                    ShareView(starSystem.camera,false,{},720);
                    if(localPlayer.companion!=fox || localPlayer.mode!=Multiplayer::Pose::Camera)fail();
                    if(!player)capture("companion-borrowed-bike");
                    press(GLFW_KEY_E);
                    other[1]={};
                    if(!syncBike() || driving || !astronaut.active || companion.Riding()!=fox){fail();return false;}
                    restoreSite();
                    const auto savedStyle=astronaut.style;
                    astronaut.style=player?AstronautMesh::Style::Girl:AstronautMesh::Style::Boy;
                    for(int model:{0,1,4}){
                        other[1]=borrowed;
                        other[1].model=model;
                        other[1].driver=peer.Self();
                        if(!syncBike()){fail();return false;}
                        KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                        if(vehicleControls.target!=peer.Self() || vehicleControls.slot!=1){fail();return false;}
                        other[1].childSeat=player+1;
                        if(!syncBike() || !driving || !drivingRemote){fail();return false;}
                        UpdateVehicles(.03f);
                        checkRideLook();
                        if(!player && model==1)capture("pioneer-baby-seat");
                        press(GLFW_KEY_E);
                        other[1]={};
                        if(!syncBike() || driving || !astronaut.active){fail();return false;}
                        restoreSite();
                    }
                    std::cout<<"Checked Alt free look on owned, borrowed and passenger vehicles\n";
                    // A visitor can change appearance in a borrowed pod without
                    // requesting a seat. Walking away cancels an uncommitted preview.
                    other[1]=borrowed;
                    other[1].model=Fleet::changingPod;
                    other[1].position=SuitInteractionPoint()-glm::dvec3(borrowed.axes[1])*.95;
                    if(!syncBike() || !InsideChangingPod()){fail();return false;}
                    astronaut.style=AstronautMesh::Style::Man;
                    const auto oldCut=astronaut.Haircut(0);
                    press(GLFW_KEY_E);
                    press(GLFW_KEY_DOWN);
                    if(podHaircut!=(oldCut+1u)%CrewStyles::Count || astronaut.Haircut(0)!=oldCut)fail();
                    press(GLFW_KEY_ESCAPE);
                    if(podChoice>=0 || astronaut.Haircut(0)!=oldCut)fail();
                    press(GLFW_KEY_E);
                    press(GLFW_KEY_LEFT);
                    if(podChoice!=int(AstronautMesh::Style::Aurora)){fail();return false;}
                    press(GLFW_KEY_ENTER);
                    if(podChoice>=0 || astronaut.style!=AstronautMesh::Style::Aurora || driving){fail();return false;}
                    press(GLFW_KEY_E);
                    press(GLFW_KEY_RIGHT);
                    other[1]={};
                    if(!syncBike() || podChoice>=0 || astronaut.style!=AstronautMesh::Style::Aurora){fail();return false;}
                    astronaut.style=savedStyle;
                    std::cout<<"Spawn interaction passed for player "<<player<<"\n";
                    return true;
                };
                if(!ownSpawns(0)){fail();return false;}
                session.Leave();
                peer.Leave();
                if(!peer.Host(0,false,true) || !session.Join("127.0.0.1",peer.BoundPort())){fail();return false;}
                time=simulationTime;rate=timeRateIndex;play=simulationPlaying;
                for(int i=0;i<180 && !session.Connected();++i)networkTick();
                if(!ownSpawns(1)){fail();return false;}
                companion={};
                std::cout<<"Checked companion incubation and borrowed vehicles on both endpoints\n";
                {
                    for(int i=0;i<180 && !session.ChatReady();++i)networkTick();
                    if(!session.ChatReady())fail();
                    const auto savedFunds=offlineWallet;
                    offlineWallet={9876543,12};
                    SetInventoryOpen(true);
                    capture("astronaut-wallet-online");
                    if(!inventoryOpen || inventoryHud.wallet.credits || inventoryHud.wallet.tokens)fail();
                    const auto grant=[&](const char* command,Economy::Money credits,Economy::Money tokens,const char* shot){
                        unsigned target=0;
                        if(!peer.SubmitChat(command,target))fail();
                        for(int i=0;i<180 && (session.Balance().credits!=credits || session.Balance().tokens!=tokens);++i)
                            networkTick();
                        capture(shot);
                        if(!inventoryOpen || inventoryHud.wallet.credits!=credits || inventoryHud.wallet.tokens!=tokens)fail();
                    };
                    grant("/addcurrency credits 2 12500",12500,0,"astronaut-wallet-credits");
                    grant("/addcurrency tokens 2 75",12500,75,"astronaut-wallet-grant");
                    SetInventoryOpen(false);
                    offlineWallet=savedFunds;
                    std::cout<<"Checked both server grants with guest inventory open\n";
                }
                session.Leave();
            }else fail();
            sceneCacheValid=false;
            astronaut.range=oldRange;
            auto shipKey=[&](int key){KeyCallback(window,key,0,GLFW_PRESS,0);};
            shipKey(GLFW_KEY_TAB);
            if(!spawnMenu.open || !spawnHud.held || !spawnMenu.query.empty())fail();
            KeyCallback(window,GLFW_KEY_TAB,0,GLFW_RELEASE,0);
            if(spawnMenu.open)fail();
            {
                const auto initialFront=cameraFront;
                const bool captured=mouseCaptured;
                const auto before=fleetSlots.Count();
                const auto slot=fleetSlots.Next();
                int w,h;
                glfwGetWindowSize(window,&w,&h);
                const SpawnPanel::Layout grid(w-scenePanel.Width(),h,GetDpiForWindow(inputWindow));
                const auto preview=[&](){
                    shipKey(GLFW_KEY_TAB);
                    for(char c:std::string("kestrel bike"))AppendChat(c);
                    const auto tile=grid.Tile(0);
                    SpawnMouse(GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS,grid.x+(tile.X+90)*grid.w/grid.width,
                               grid.y+(tile.Y+60)*grid.h/grid.height);
                    MouseButtonCallback(window,GLFW_MOUSE_BUTTON_RIGHT,GLFW_RELEASE,0);
                    KeyCallback(window,GLFW_KEY_TAB,0,GLFW_RELEASE,0);
                    if(spawnMenu.open || placement.id!=2 || !mouseCaptured)fail();
                };
                preview();
                shipKey(GLFW_KEY_ESCAPE);
                if(placement.Active() || mouseCaptured!=captured || fleetSlots.Count()!=before)fail();
                preview();
                const auto level=glm::normalize(initialFront-cameraUp*glm::dot(initialFront,cameraUp));
                cameraFront=glm::normalize(level-.24f*cameraUp);
                const auto cyanPixels=[&](const std::vector<unsigned char>& pixels){
                    size_t count=0;
                    for(size_t i=0;i<pixels.size();i+=3)
                        count+=pixels[i+1]>pixels[i]+40 && pixels[i+2]>pixels[i]+60;
                    return count;
                };
                const auto visible=cyanPixels(capture("spawn-hologram"));
                const auto point=placement.position;
                std::cout<<"Hologram visible pixels "<<visible<<", valid "<<placement.valid<<"\n";
                if(!placement.valid || fleetSlots.Count()!=before || visible<250)fail();
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                const double drift=glm::distance(surfaceVehicles[slot].position,point);
                if(placement.Active() || fleetSlots.Count()!=before+1 || surfaceVehicles[slot].model!=2 || drift>.002){
                    std::cerr<<"Spawn preview mismatch, active="<<placement.Active()<<" slots="<<fleetSlots.Count()
                             <<" model="<<surfaceVehicles[slot].model<<" drift="<<drift<<" m\n";
                    fail();
                }
                preview();
                capture("spawn-blocked");
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                if(!placement.Active() || placement.valid || fleetSlots.Count()!=before+1)fail();
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_RIGHT,GLFW_PRESS,0);
                if(placement.Active() || mouseCaptured!=captured)fail();
                DismissVehicle(slot);
                const auto berth=fleetSlots.Next();
                shipKey(GLFW_KEY_TAB);
                BeginPlacement(SpawnCatalog::Ship);
                cameraFront=glm::normalize(level-.052f*cameraUp);
                const auto hullPixels=cyanPixels(capture("spawn-spacecraft"));
                std::cout<<"Spacecraft preview pixels "<<hullPixels<<", valid "<<placement.valid<<"\n";
                const auto pad=placement.position;
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                if(placement.Active() || pilot.Active() || !astronaut.active || !fleetSlots.IsShip(berth) ||
                   !unattended[berth].grounded || glm::distance(unattended[berth].position,pad)>.002 ||
                   hullPixels<250)fail();
                CancelPlacement();
                ForgetShip(berth);
                cameraFront=initialFront;
                const auto count=fleetSlots.Count();
                // Exercise deployment beyond the fleet size without relying
                // on finding two dozen level terrain samples in this shot.
                SpawnPlacement prop;
                prop.id=6;
                prop.system=activeSystemTarget;
                prop.body=starSystem.LandingBody();
                prop.axes=glm::dmat3(1.);
                for(int i=0;i<28;++i){
                    prop.position=pad+glm::dvec3(i*3.,0,0);
                    SpawnSurfaceAt(prop,cargoSlot,false,true);
                }
                if(placedProps.size()!=27 || placedProps.front().position!=pad ||
                   surfaceVehicles[cargoSlot].position!=prop.position || fleetSlots.Count()!=count)fail();
                // Quick and aimed spawns must both preserve the hand and its undo order.
                auto& hand=surfaceVehicles[cargoSlot];
                const auto handOrder=hand.spawnOrder;
                hand.held=true;
                for(const bool aimed:{false,true}){
                    SpawnSurfaceAt(prop,cargoSlot,false,aimed);
                    if(!hand.held || hand.spawnOrder!=handOrder || placedProps.size()!=28 ||
                       placedProps.back().spawnOrder<=handOrder)fail();
                    UndoSpawn();
                    if(!hand.held || hand.spawnOrder!=handOrder || placedProps.size()!=27)fail();
                }
                hand.held=false;
                // A proximity swap must not change what Z undoes. Exercise both
                // directions of the boundary between fleet and prop storage.
                std::swap(placedProps.front(),surfaceVehicles[cargoSlot]);
                shipKey(GLFW_KEY_Z);
                if(placedProps.size()!=26 || surfaceVehicles[cargoSlot].position!=pad ||
                   placedProps.back().position!=prop.position-glm::dvec3(3,0,0))fail();
                const auto truck=fleetSlots.Next();
                prop.id=0;
                SpawnSurfaceAt(prop,truck,false,true);
                shipKey(GLFW_KEY_Z);
                if(fleetSlots.Count()!=count || surfaceVehicles[truck].model!=-1 || placedProps.size()!=26)fail();
                prop.id=6;
                SpawnSurfaceAt(prop,cargoSlot,false,true);
                shipKey(GLFW_KEY_Z);
                if(surfaceVehicles[cargoSlot].model!=-1 || placedProps.size()!=27 || placedProps.back().position!=pad)fail();
                CycleVehicle(true);
                if(!placedProps.empty() || surfaceVehicles[cargoSlot].model!=-1)fail();
            }
            shipKey(GLFW_KEY_TAB);
            for(const char ch:std::string("#pickup quartz"))AppendChat(ch);
            shipKey(GLFW_KEY_ENTER);
            auto& sample=surfaceVehicles[cargoSlot];
            if(sample.model!=PickupMesh::first+int(PickupMesh::Kind::Quartz))fail();
            {
                // A newer prop pushes the reachable quartz into stored objects.
                const auto quartz=sample.spawnOrder;
                SpawnPlacement crate;
                crate.id=6;
                crate.system=activeSystemTarget;
                crate.body=starSystem.LandingBody();
                crate.axes=sample.axes;
                crate.position=sample.position+sample.axes[2]*10.;
                SpawnSurfaceAt(crate,cargoSlot,false,true);
                const auto newer=sample.spawnOrder;
                if(placedProps.size()!=1 || placedProps.front().spawnOrder!=quartz || newer<=quartz)fail();
                shipKey(GLFW_KEY_F);
                finishPickupHold(quartz,false);
                shipKey(GLFW_KEY_F);
                finishPickupHold(quartz,true);
                if(placedProps.size()!=1 || placedProps.front().spawnOrder!=newer)fail();
                UndoSpawn();
                UseItemControl(ShipAction::DropItem);
                if(!placedProps.empty() || sample.held || sample.spawnOrder!=quartz)fail();
            }
            capture("astronaut-item-ground");
            shipKey(GLFW_KEY_F);
            if(!itemFocus)fail();
            capture("astronaut-item-actions",true);
            shipFocusStart=glfwGetTime()-1;
            releaseItem();
            if(itemFocus || sample.held)fail();
            shipKey(GLFW_KEY_F);
            releaseItem();
            if(!sample.held || itemFocus)fail();
            shipKey(GLFW_KEY_F);
            if(!itemFocus)fail();
            capture("astronaut-item-held");
            EndShipFocus();
            UseItemControl(ShipAction::PlaceItem);
            if(sample.held || glm::length(sample.velocity)>.001)fail();
            shipKey(GLFW_KEY_E);
            if(!sample.held)fail();
            shipKey(GLFW_KEY_Q);
            if(sample.model!=-1 || astronaut.inventory.Item(2)!=PickupMesh::first+int(PickupMesh::Kind::Quartz))fail();
            shipKey(GLFW_KEY_I);
            capture("astronaut-inventory");
            {
                const auto savedFunds=offlineWallet;
                if(inventoryHud.wallet.credits!=savedFunds.credits || inventoryHud.wallet.tokens!=savedFunds.tokens)fail();
                offlineWallet={Economy::Wallet::limit,Economy::Wallet::limit};
                capture("astronaut-wallet-limit");
                if(inventoryHud.wallet.credits!=offlineWallet.credits || inventoryHud.wallet.tokens!=offlineWallet.tokens)fail();
                offlineWallet=savedFunds;
                std::cout<<"Checked solo inventory and maximum balances\n";
            }
            {
                namespace A=Appearance;
                const auto original=appearance.saved;
                const auto originalHair=astronaut.haircuts;
                const auto originalBody=astronaut.style;
                shipKey(GLFW_KEY_I);
                HandleInterfaceCommand(AppearanceCommand,0);
                if(!inventoryOpen || appearance.page!=A::Body)fail();
                const auto click=[&](float x,float y){
                    const int action=AppearancePanel::Hit(appearance,{x,y});
                    if(action<0){fail();return;}
                    AppearanceAction(action,x);
                    appearance.drag=-1;
                };
                const auto clickField=[&](int field,float x=438.f){
                    const auto page=appearance.page;
                    for(int n=0;AppearancePanel::rows[page][n]>=0;++n){
                        if(AppearancePanel::rows[page][n]!=field)continue;
                        click(x,AppearancePanel::RowY(page,n));
                        return;
                    }
                    fail();
                };
                if(!appearance.draft.body)clickField(A::bodyChoice);
                if(appearance.draft.body!=1)fail();
                clickField(A::presetChoice);
                if(appearance.Value(A::presetChoice)!=1)fail();
                const auto heightSetting=appearance.draft.look[A::Height];
                clickField(A::Height,213);
                if(A::HeightInches(appearance.draft.look)!=59)fail();
                clickField(A::Height,405);
                if(A::HeightInches(appearance.draft.look)!=83)fail();
                capture("appearance-height");
                appearance.Change(A::Height,heightSetting);
                clickField(A::Muscle,213);
                if(appearance.draft.look[A::Muscle]!=0)fail();
                clickField(A::Muscle,405);
                if(appearance.draft.look[A::Muscle]!=100)fail();
                appearance.Change(A::presetChoice,5);
                appearance.Change(A::hairChoice,3);
                appearance.Change(A::Makeup,1);
                appearance.Change(A::HairColor,4);
                appearance.Change(A::EyeColor,5);
                appearance.Change(A::Lashes,84);
                appearance.Change(A::Top,3);
                appearance.Change(A::Bottom,5);
                appearance.Change(A::Accessory,1);
                capture("appearance-body");
                click(155,140);
                if(appearance.page!=A::Features)fail();
                capture("appearance-portrait");
                const auto initialFace=appearance.draft.look;
                click(438,191);
                if(appearance.Value(A::faceChoice)!=1)fail();
                click(405,255);
                if(appearance.draft.look[A::Cheekbones]!=100 || appearance.Value(A::faceChoice)!=-1)fail();
                capture("appearance-face-profile");
                appearance.draft.look=initialFace;appearance.dirty=true;
                click(409,142);
                if(appearance.page!=A::Movement)fail();
                click(438,208);
                click(438,208);
                if(appearance.draft.look[A::Personality]!=2)fail();
                click(156,315);
                capture("appearance-motion");
                click(330,315);
                capture("appearance-crouch");
                for(int i=2;i<A::feminine;++i)click(438,208);
                click(74,315);
                if(appearance.draft.look[A::Personality]!=A::feminine || appearance.activity!=A::Walk)fail();
                capture("appearance-feminine-walk");
                click(156,315);
                if(appearance.activity!=A::Run)fail();
                capture("appearance-feminine-run");
                appearance.Change(A::Personality,2);
                click(155,140);
                const auto braided=appearance.draft;
                appearance.Change(A::hairChoice,1);
                appearance.Change(A::HairColor,9);
                appearance.Change(A::Skin,18);
                appearance.Change(A::Makeup,5);
                appearance.Change(A::EyeColor,4);
                appearance.Change(A::Accessory,2);
                appearance.angle=.32f;
                capture("appearance-pearl");
                appearance.draft=braided;
                appearance.angle=-.18f;
                click(461,37);
                if(appearance.page!=A::Clothes)fail();
                capture("appearance-wardrobe");
                const auto dressed=appearance.draft;
                for(int i=0;i<int(std::size(A::collection));++i){
                    const auto rect=AppearancePanel::EnsembleButton(i);
                    click(rect.X+rect.Width*.5f,rect.Y+rect.Height*.5f);
                    if(!A::collection[i].Matches(appearance.draft.look))fail();
                    if(i==0)capture("appearance-rose");
                    if(i==2)capture("appearance-bikini");
                }
                click(439,336);
                click(439,380);
                if(!appearance.draft.look[A::Hosiery] || !appearance.draft.look[A::Footwear])fail();
                appearance.draft=dressed;appearance.dirty=true;
                click(914,670);
                shipKey(GLFW_KEY_I);
                if(inventoryOpen || astronaut.look!=appearance.draft.look || !astronaut.look[A::Mode])fail();
                capture("appearance-dressed");
                shipKey(AppearanceCommand);
                appearance.Change(A::bodyChoice,0);
                appearance.Change(A::hairChoice,2);
                appearance.Change(A::HairColor,2);
                click(277,140);
                clickField(A::Skin,326);
                if(appearance.draft.look[A::Skin]!=59)fail();
                {
                    const auto before=appearance.draft;
                    clickField(A::FacialHair);
                    clickField(A::Blemishes);
                    clickField(A::Scars);
                    if(!appearance.draft.look[A::FacialHair] || !appearance.draft.look[A::Blemishes] ||
                       !appearance.draft.look[A::Scars])fail();
                    capture("appearance-skin-details");
                    appearance.draft=before;appearance.dirty=true;
                }
                appearance.Change(A::Makeup,0);
                appearance.Change(A::EyeColor,2);
                appearance.Change(A::Lashes,38);
                appearance.Change(A::Muscle,85);
                appearance.Select(A::Beauty);
                capture("appearance-style");
                {
                    // Exercise every species and the new cuts through the
                    // real hit targets without applying or saving a preset.
                    const auto previous=appearance.draft;
                    const auto angle=appearance.angle;
                    appearance.draft={};
                    appearance.Change(A::Top,5);
                    appearance.Change(A::Bottom,3);
                    struct Portrait {const char* file;unsigned body,hair;int dye,tone,face;float turn;};
                    constexpr Portrait portraits[]={
                        {"appearance-species-human",0,5,1,86,10,-.68f},
                        {"appearance-species-vampire",0,3,6,26,5,.21f},
                        {"appearance-species-fairy",1,7,8,34,6,-.42f},
                        {"appearance-species-elf",1,5,4,57,2,.58f},
                        {"appearance-species-genie",0,4,1,40,7,-.58f},
                        {"appearance-species-succubus",1,6,1,53,8,.32f},
                        {"appearance-species-orc",0,7,2,62,3,-.45f},
                        {"appearance-species-merfolk",1,4,7,26,4,.5f},
                        {"appearance-species-sylvan",0,6,3,49,9,-.49f}
                    };
                    static_assert(std::size(portraits)==A::options[A::Species].Max()+1);
                    for(unsigned i=0;i<std::size(portraits);++i){
                        const auto& shot=portraits[i];
                        if(appearance.draft.body!=shot.body)clickField(A::bodyChoice);
                        appearance.Change(A::hairChoice,int(shot.hair)-1);
                        clickField(A::hairChoice);
                        appearance.Change(A::HairColor,shot.dye);
                        appearance.Change(A::Skin,shot.tone);
                        appearance.Change(A::faceChoice,shot.face);
                        clickField(A::Undertone);
                        appearance.angle=shot.turn;
                        auto expected=appearance.draft;
                        expected.look[A::Species]=std::uint8_t(i);
                        if(i)clickField(A::Species);
                        if(appearance.draft!=expected || !appearance.draft.Valid() || !appearance.face ||
                           appearance.draft.body!=shot.body || appearance.draft.hair!=shot.hair ||
                           appearance.Value(A::faceChoice)!=shot.face || appearance.Value(A::Undertone)!=int((i+1)%7))fail();
                        capture(shot.file);
                        if(i==A::Fairy || i==A::Elf || i==A::Sylvan){
                            click(896,106);
                            if(appearance.face)fail();
                            if(i==A::Sylvan)appearance.Change(A::Suit,2);
                            if(i==A::Elf)appearance.angle=1.15f;
                            capture(i==A::Fairy?"appearance-fairy-wings":i==A::Elf?"appearance-elf-profile":"appearance-sylvan-eva");
                            if(i==A::Sylvan)appearance.Change(A::Mode,1);
                            click(896,106);
                            if(!appearance.face)fail();
                        }
                    }
                    clickField(A::Species);
                    if(appearance.draft.look[A::Species]!=A::Human)fail();
                    // Match each style with both a portrait and an outfit or
                    // accessory view. Use the normal editor preview mesh.
                    appearance.draft={};
                    appearance.Change(A::bodyChoice,1);
                    appearance.Change(A::faceChoice,11);
                    appearance.Change(A::Skin,37);
                    appearance.Change(A::Undertone,2);
                    appearance.Change(A::Lashes,84);
                    appearance.Change(A::Makeup,2);
                    appearance.Change(A::Top,4);
                    appearance.Change(A::Bottom,2);
                    auto portrait=[&](int hair,int dye,int eyes,int hat,float turn,const char* name){
                        appearance.Select(A::Beauty);
                        appearance.Change(A::hairChoice,hair);
                        appearance.Change(A::HairColor,dye);
                        appearance.Change(A::EyeColor,eyes);
                        appearance.Change(A::Hat,hat);
                        appearance.angle=turn;
                        if(!appearance.draft.Valid() || !appearance.face || appearance.Value(A::faceChoice)!=11)fail();
                        capture(name);
                    };
                    portrait(8,11,2,0,-.30f,"appearance-utility-portrait");
                    appearance.Select(A::Clothes);
                    capture("appearance-utility-jacket");
                    appearance.Change(A::FabricColor,A::BlackIvory);
                    appearance.Change(A::Makeup,1);
                    portrait(9,10,3,A::PilotGoggles,.48f,"appearance-flight-goggles");
                    appearance.Select(A::Clothes);
                    capture("appearance-flight-kit");
                    appearance.Change(A::Top,2);
                    appearance.Change(A::Makeup,0);
                    portrait(10,1,4,A::CatBand,-.54f,"appearance-cat-band");
                    portrait(10,1,4,A::BandGoggles,.16f,"appearance-cat-goggles");
                    appearance.draft=previous;
                    appearance.angle=angle;
                    appearance.dirty=true;
                }
                click(648,38);
                if(appearance.page!=A::ArmorPage)fail();
                appearance.Change(A::Suit,2);
                appearance.Change(A::Armor,2);
                capture("appearance-armor");
                ApplyAppearance();
                shipKey(GLFW_KEY_I);
                if(astronaut.look[A::Mode] || astronaut.look[A::Armor]!=2)fail();
                capture("appearance-armored");
                const auto savedStats=metabolism;
                const auto savedCondition=condition;
                const auto savedActivity=activity;
                const auto oldService=cabin.amenities;
                cabin.amenities.active=LuxuryMesh::Ration;
                Serve(.04f,false,{});
                if(metabolism.Energy()!=savedStats.Energy())fail();
                const bool mealVisor=astronaut.visorRaised;
                astronaut.visorRaised=true;
                cabin.amenities.active=LuxuryMesh::Flute;
                Serve(.4f,true,{});
                astronaut.visorRaised=false;
                Serve(cabin.amenities.Duration(),true,{});
                if(cabin.amenities.Busy() || metabolism.Energy()!=savedStats.Energy() || condition.Alcohol()>0)fail();
                astronaut.visorRaised=true;
                for(int serving:{int(LuxuryMesh::Ration),int(LuxuryMesh::Flute),int(LuxuryMesh::Ration)}){
                    cabin.amenities.active=serving;
                    Serve(cabin.amenities.Duration(),true,{});
                }
                cabin.amenities=oldService;
                astronaut.visorRaised=mealVisor;
                if(metabolism.Bloat()<=0 || condition.Alcohol()<=0 || astronaut.look[A::Abdomen]<=baseLook[A::Abdomen])fail();
                RecordImpact(13,true);
                const auto firstInjury=condition.Encode();
                RecordImpact(13,false,true);
                if(condition.Encode()!=firstInjury)fail();
                activity.impactDelay=0;
                RecordImpact(13,false,true);
                if(condition.Encode()==firstInjury)fail();
                condition.Hit(CrewHealth::LeftHand,CrewHealth::Injury::Missing);
                condition.Hit(CrewHealth::Chest,CrewHealth::Injury::Puncture,.25);
                shipKey(GLFW_KEY_H);
                if(!vitalHud.open)fail();
                vitalHud.selected=CrewHealth::Chest;
                // Inspect this synthetic injury without advancing the actor
                // into the blackout tested in the preceding outdoor sequence.
                const auto inspect=[&](){RenderFrame(0);};
                capture("crew-health",false,inspect);
                vitalHud.back=true;vitalHud.selected=CrewHealth::LeftHand;vitalHud.refresh=0;
                capture("crew-health-back",false,inspect);
                shipKey(GLFW_KEY_H);
                if(vitalHud.open || inventoryOpen)fail();
                metabolism=savedStats;condition=savedCondition;activity=savedActivity;
                baseLook=original.look;astronaut.style=originalBody;astronaut.haircuts=originalHair;
                FitAppearance();
                shipKey(GLFW_KEY_I);
            }
            {
                auto& slots=astronaut.inventory;
                const auto original=slots;
                using K=PickupMesh::Kind;
                const auto mount=[&](int slot,K kind){
                    int item=PickupMesh::first+int(kind);
                    if(!slots.Exchange(slot,item) || item!=-1)fail();
                };
                mount(1,K::Miner);
                mount(3,K::Amethyst);
                mount(4,K::Science);
                capture("astronaut-inventory-mixed");
                auto dragGear=[&](int from,int to){inventoryHud.pressed=from;InventoryRelease(to);};
                dragGear(4,5);
                if(slots.Item(4)!=-1 || slots.Item(5)!=PickupMesh::first+int(K::Science))fail();
                dragGear(5,0);
                if(slots.Item(0)!=-1 || slots.Item(5)<0)fail();
                dragGear(5,4);

                // With quartz in hand, the left hip can store it and the right can swap it.
                dragGear(2,SuitInventory::count);
                const int quartz=original.Item(2),amethyst=PickupMesh::first+int(K::Amethyst);
                if(!inventoryOpen || !sample.held || sample.model!=quartz ||
                   slots.Available(quartz)!=2 || slots.Item(3)!=amethyst)fail();
                capture("astronaut-inventory-held");
                dragGear(SuitInventory::count,3);
                if(!sample.held || sample.model!=amethyst || slots.Item(3)!=quartz)fail();
                shipKey(GLFW_KEY_4);
                shipKey(GLFW_KEY_3);
                if(sample.model!=-1 || slots.Item(2)!=quartz || slots.Item(3)!=amethyst)fail();
                dragGear(2,SuitBackpack::first);
                if(slots.Item(2)!=-1 || backpack.Item(slots,SuitBackpack::first)!=quartz)fail();
                dragGear(SuitBackpack::first,2);
                if(slots.Item(2)!=quartz || backpack.Item(slots,SuitBackpack::first)!=-1)fail();
                slots=original;
            }
            shipKey(GLFW_KEY_3);
            shipKey(GLFW_KEY_I);
            if(inventoryOpen || !sample.held || astronaut.inventory.Item(2)!=-1)fail();
            capture("astronaut-pickup");
            const auto dropOrigin=sample.position;
            shipKey(GLFW_KEY_E);
            UpdateVehicles(.08f);
            if(sample.held || glm::length(sample.position)>=glm::length(dropOrigin))fail();
            DismissVehicle(cargoSlot);
            {
                const auto priorStats=metabolism;
                const auto priorActivity=activity;
                const auto priorStyle=astronaut.style;
                astronaut.style=AstronautMesh::Style::Man;
                metabolism={};
                const int ration=PickupMesh::Id(PickupMesh::Kind::Ration);
                shipKey(GLFW_KEY_TAB);
                for(char ch:std::string("#food ration"))AppendChat(ch);
                if(spawnMenu.Selected()!=ration)fail();
                shipKey(GLFW_KEY_ENTER);
                if(sample.model!=ration || sample.held)fail();
                UseItemControl(ShipAction::StowItem);
                if(sample.model!=-1 || backpack.Item(astronaut.inventory,SuitBackpack::first)!=ration)fail();
                shipKey(GLFW_KEY_I);
                capture("astronaut-backpack");
                inventoryHud.pressed=SuitBackpack::first;
                InventoryRelease(SuitPanel::hand);
                if(!sample.held || sample.model!=ration || backpack.Item(astronaut.inventory,SuitBackpack::first)!=-1)fail();
                const bool savedVisor=astronaut.visorRaised;
                astronaut.visorRaised=false;
                inventoryHud.pressed=SuitPanel::consume;
                InventoryRelease(SuitPanel::consume);
                if(!sample.held || sample.model!=ration || metabolism.Energy()!=0)fail();
                astronaut.visorRaised=true;
                inventoryHud.pressed=SuitPanel::consume;
                InventoryRelease(SuitPanel::consume);
                if(sample.model!=-1 || metabolism.Energy()!=420)fail();
                astronaut.visorRaised=savedVisor;
                shipKey(GLFW_KEY_I);
                astronaut.style=priorStyle;
                metabolism=priorStats;
                activity=priorActivity;
                FitAppearance();
            }
            {
                const auto selectedCamera=astronaut.firstPerson,captured=mouseCaptured;
                const auto baseFov=fieldOfView;
                const auto right=[&](int action){MouseButtonCallback(window,GLFW_MOUSE_BUTTON_RIGHT,action,0);};
                const auto priorBag=gearBag;
                shipKey(GLFW_KEY_TAB);
                for(const char ch:std::string("#attachment aurora"))AppendChat(ch);
                if(spawnMenu.Selected()!=GearMods::CatalogId(0))fail();
                shipKey(GLFW_KEY_ENTER);
                if(gearBag.stock[0]!=priorBag.stock[0]+1 || sample.model!=-1)fail();
                {
                    const auto previousLook=baseLook;
                    const auto previousStyle=astronaut.style;
                    baseLook[Appearance::Mode]=1;
                    for(const int model:{PickupMesh::Id(PickupMesh::Kind::Heritage),PickupView::arc}){
                        const bool pistol=PickupView::Compact(model);
                        astronaut.style=pistol?AstronautMesh::Style::Woman:AstronautMesh::Style::Man;
                        FitAppearance();
                        int held=model;
                        if(!astronaut.inventory.Exchange(0,held) || held!=-1){fail();break;}
                        UseInventory(0);
                        SetMouseCaptured(true);
                        astronaut.firstPerson=false;
                        capture(pistol?"civilian-pistol-chase":"civilian-arc-chase",false,[&]{RenderFrame(.15f);});
                        astronaut.firstPerson=true;
                        capture(pistol?"civilian-pistol-ready":"civilian-arc-ready");
                        right(GLFW_PRESS);
                        capture(pistol?"civilian-pistol-sights":"civilian-arc-sights",false,[&]{RenderFrame(.21f);});
                        if(astronaut.Helmeted() || astronaut.pickupView.Focus()!=1 || !sample.held ||
                           sample.model!=model || !mouseCaptured)fail();
                        right(GLFW_RELEASE);
                        astronaut.pickupView.Advance(model,true,.16f);
                        DismissVehicle(cargoSlot);
                    }
                    baseLook=previousLook;
                    astronaut.style=previousStyle;
                    FitAppearance();
                }
                for(int model:{PickupView::pulse,PickupView::arc}){
                    // Start once in the visor and once on the chase boom.
                    astronaut.firstPerson=model==PickupView::pulse;
                    fieldOfView=astronaut.firstPerson?73.f:54.f;
                    const float lens=fieldOfView;
                    int held=model;
                    if(!astronaut.inventory.Exchange(0,held) || held!=-1){fail();break;}
                    UseInventory(0);
                    SetMouseCaptured(true);
                    const bool visor=astronaut.firstPerson;
                    capture(visor?"pulse-ready":"arc-chase");
                    if(visor){
                        shipKey(GLFW_KEY_N);
                        if(!modPanel.Open() || !inventoryOpen || mouseCaptured)fail();
                        shipKey(GLFW_KEY_ENTER);
                        if(!GearMods::Installed(sample.modMask,0) || gearBag.stock[0]!=priorBag.stock[0])fail();
                        ScrollCallback(window,0,-1);
                        if(modPanel.selected!=1)fail();
                        capture("attachments-pulse");
                        shipKey(GLFW_KEY_N);
                        const auto mask=sample.modMask;
                        UseInventory(0);
                        if(astronaut.wornMods[0]!=mask || sample.held)fail();
                        UseInventory(0);
                        if(!sample.held || sample.Snapshot().modMask!=mask || astronaut.wornMods[0])fail();
                        SetMouseCaptured(true);
                    }
                    right(GLFW_PRESS);
                    capture(visor?"pulse-sights":"arc-focus",false,[&]{RenderFrame(.21f);});
                    if(astronaut.pickupView.Focus()!=1 || !mouseCaptured || fieldOfView!=lens ||
                       astronaut.firstPerson!=visor || !sample.held || sample.model!=model)fail();
                    right(GLFW_RELEASE);
                    astronaut.pickupView.Advance(model,true,.16f);
                    if(astronaut.pickupView.Raised() || !mouseCaptured || astronaut.firstPerson!=visor)fail();
                    if(visor){
                        const auto local=glm::transpose(LandingFrame());
                        const auto floor=[h=astronaut.Height()](glm::vec3){return h;};
                        auto stride=[&](int steps,bool run){
                            for(int i=0;i<steps;++i)astronaut.Step({0,0,run?1.f:0.f},run,1.f/60,
                                local*cameraFront,local*cameraUp,0,9.81f,floor);
                        };
                        stride(54,true);
                        capture("pulse-running");
                        if(glm::dot(sample.axes[2],glm::dvec3(local*cameraFront))>.9)fail();
                        stride(90,false);
                    }
                    right(GLFW_PRESS);
                    SetInventoryOpen(true);
                    right(GLFW_RELEASE);
                    SetInventoryOpen(false);
                    if(astronaut.pickupView.Raised())fail();
                    DismissVehicle(cargoSlot);
                }
                for(auto kind:{PickupMesh::Kind::Heritage,PickupMesh::Kind::Night,
                               PickupMesh::Kind::Ridge,PickupMesh::Kind::Vector}){
                    const int model=PickupMesh::first+int(kind);
                    int held=model;
                    if(!astronaut.inventory.Exchange(0,held) || held!=-1){fail();break;}
                    astronaut.wornMods[0]=GearMods::Default(model);
                    UseInventory(0);
                    shipKey(GLFW_KEY_N);
                    if(modPanel.model!=model)fail();
                    if(kind==PickupMesh::Kind::Ridge){
                        AcquireMod(GearMods::rail);
                        AcquireMod(GearMods::scope);
                        ToggleMod(GearMods::scope);
                        if(!GearMods::Installed(sample.modMask,GearMods::scope))fail();
                        capture("attachments-ridge");
                    }
                    if(kind==PickupMesh::Kind::Vector){
                        const auto prior=sample.modMask;
                        const auto stock=gearBag;
                        int w,h;glfwGetWindowSize(window,&w,&h);
                        const GearPanel::Layout layout(w-scenePanel.Width(),h,GetDpiForWindow(inputWindow),model);
                        auto power=[&](int part){
                            for(int row=0;row<layout.count;++row)if(layout.parts[row]==part){
                                const auto box=layout.Power(row);
                                const auto hit=layout.Hit(layout.x+(box.X+.5f*box.Width)*layout.w/layout.width,
                                    layout.y+(box.Y+.5f*box.Height)*layout.h/layout.height,sample.modMask);
                                if(hit!=GearPanel::powerBase+part){fail();return;}
                                ModAction(hit);
                                return;
                            }
                            fail();
                        };
                        power(GearMods::laser);
                        power(GearMods::light);
                        capture("attachments-powered");
                        if(GearMods::Kit(model,sample.modMask).lit!=3 || gearBag!=stock ||
                           GearMods::Visible(model,sample.modMask)!=prior)fail();
                        shipKey(GLFW_KEY_SPACE);
                        if(GearMods::Kit(model,sample.modMask).lit!=2 || gearBag!=stock)fail();
                        shipKey(GLFW_KEY_N);
                        const auto look=cameraFront;
                        const auto first=astronaut.firstPerson;
                        const auto fov=fieldOfView;
                        astronaut.firstPerson=true;fieldOfView=73;
                        cameraFront=glm::normalize(look-cameraUp*.53f);
                        const auto pixels=capture("attachment-red-spot");
                        for(auto& l:flashlights)if(l.redSpot)
                            std::cout<<"Decal mount "<<l.mount.x<<" "<<l.mount.y<<" "<<l.mount.z
                                     <<" direction "<<l.axis.x<<" "<<l.axis.y<<" "<<l.axis.z<<"\n";
                        if(std::none_of(flashlights.begin(),flashlights.end(),[](auto& l){return l.redSpot;}))fail();
                        shipKey(GLFW_KEY_N);
                        power(GearMods::laser);
                        power(GearMods::light);
                        shipKey(GLFW_KEY_N);
                        const auto white=capture("attachment-white-light");
                        int fw,fh;
                        glfwGetFramebufferSize(window,&fw,&fh);
                        size_t red=0,lit=0;
                        // Compare the same patch of ground, excluding the suit trim and HUD.
                        if(pixels.size()!=size_t(fw)*fh*3 || white.size()!=pixels.size())fail();
                        else for(int y=fh/5;y<fh*4/5;++y)for(int x=fw*4/10;x<fw*57/100;++x){
                            const auto i=3*(size_t(y)*fw+x);
                            red+=pixels[i]>175 && pixels[i]>pixels[i+1]+95 && pixels[i]>pixels[i+2]+95 &&
                                 pixels[i]>white[i]+35;
                            lit+=white[i+1]>pixels[i+1]+12 && white[i+2]>pixels[i+2]+12;
                        }
                        std::cout<<"Ground effect pixels red="<<red<<" white="<<lit<<"\n";
                        if(red<3 || lit<200)fail();
                        if(std::none_of(flashlights.begin(),flashlights.end(),[](auto& l){return l.candela==1200 && !l.redSpot;}))fail();
                        shipKey(GLFW_KEY_N);
                        power(GearMods::light);
                        if(sample.modMask!=prior || gearBag!=stock)fail();
                        cameraFront=look;astronaut.firstPerson=first;fieldOfView=fov;
                        std::cout<<"Checked independent attachment power switches and unchanged pouch\n";
                    }
                    shipKey(GLFW_KEY_N);
                    right(GLFW_PRESS);
                    const std::string title="gear-view-"+std::to_string(model);
                    capture(title.c_str(),false,[&]{RenderFrame(.21f);});
                    if(astronaut.pickupView.Focus()!=1 || sample.model!=model)fail();
                    if(kind==PickupMesh::Kind::Vector){
                        // Exercise the solo action path against a temporary cargo
                        // crate in the same rotating coordinate system as the suit.
                        auto& crate=surfaceVehicles[cargoSlot-1];
                        const auto saved=crate;
                        crate={};
                        crate.model=6;
                        crate.system=activeSystemTarget;
                        crate.body=starSystem.LandingBody();
                        crate.seed=starSystem.Planets().at(crate.body).seed;
                        const glm::dvec3 half(Fleet::Get(crate.model).halfSize);
                        crate.Spawn(crate.model,animalAimOrigin+animalAimDirection*1.5-
                                    glm::dvec3(0,half.y,0),glm::dmat3(1),half);
                        ItemAction(model);
                        const auto hp=crate.condition.Health();
                        crate=saved;
                        if(session.Active() || hp!=.75)fail();
                        std::cout<<"Solo cargo health after one action "<<hp<<"\n";
                    }
                    right(GLFW_RELEASE);
                    DismissVehicle(cargoSlot);
                }
                gearBag=priorBag;
                SetMouseCaptured(captured);
                astronaut.firstPerson=selectedCamera;
                fieldOfView=baseFov;
                std::cout<<"Checked ready, running, sight alignment and prior camera restoration\n";
            }
            {
                const bool captured=mouseCaptured;
                const auto priorProps=offlineProps.size();
                const auto path=std::filesystem::path(directory)/"Aurora Prism.obj";
                // A faceted crystal with per-vertex RGB and texture coordinates.
                {
                    std::ofstream model(path);
                    model<<"v 0 1 0 0.85 1 1\nv 1 0 0 0.05 0.9 1\nv 0 0 1 0.2 0.45 1\n"
                           "v -1 0 0 0.75 0.2 1\nv 0 0 -1 0.05 1 0.7\nv 0 -1 0 0.4 0.1 0.9\n"
                           "vt 0.5 1\nvt 0 0.5\nvt 0.33 0.5\nvt 0.67 0.5\nvt 1 0.5\nvt 0.5 0\n"
                           "f 1/1 3/3 2/2\nf 1/1 4/4 3/3\nf 1/1 5/5 4/4\nf 1/1 2/2 5/5\n"
                           "f 6/6 2/2 3/3\nf 6/6 3/3 4/4\nf 6/6 4/4 5/5\nf 6/6 5/5 2/2\n";
                    if(!model.flush()){fail();return false;}
                }
                if(!dropModel(path))return false;
                if(!propImport.model->hasUV || !propImport.model->hasColor){fail();return false;}
                PropAction(PropPanel::handling);
                PropAction(PropPanel::animation);
                PropAction(PropPanel::size);
                capture("prop-import-preview");
                shipKey(GLFW_KEY_ENTER);
                if(propImport.model || !astronaut.active || offlineProps.size()!=priorProps+1){fail();return false;}
                shipKey(GLFW_KEY_TAB);
                if(!spawnMenu.open){fail();return false;}
                spawnMenu.ResetFilters();
                for(char ch:std::string("#custom"))AppendChat(ch);
                const int model=spawnMenu.Selected();
                const auto* asset=Fleet::Shared(model);
                if(!asset || asset->name!="Aurora Prism" || !asset->hasUV || !asset->hasColor ||
                   asset->handling!=SharedProp::Handling::Carry || asset->animation!=SharedProp::Animation::Spin ||
                   asset->size!=.75f || !Fleet::Portable(model)){fail();return false;}
                capture("imported-spawn-menu");
                shipKey(GLFW_KEY_ENTER);
                if(spawnMenu.open || sample.model!=model || sample.held){fail();return false;}
                // Start F before the item comes within reach, then approach
                // without the reticle on the item. A long release cannot grab.
                const auto spawned=sample.position;
                sample.position+=sample.axes[2]*30.;
                shipKey(GLFW_KEY_F);
                if(!contextSearch.held || itemFocus){fail();return false;}
                const auto pointer=shipCursor=glm::vec2(90,70);
                sample.position=spawned;
                pickupUV=glm::vec2(-1);
                contextSearch.started-=.5;
                contextSearch.next=0;
                ScanInteractions(glfwGetTime());
                if(!itemFocus || !shipFocus || shipCursor!=pointer){fail();return false;}
                capture("imported-prop-actions",true);
                releaseItem();
                if(shipFocus || contextSearch.held || sample.held){fail();return false;}
                std::cout<<"Checked continuous F search and long release cancellation\n";
                shipKey(GLFW_KEY_E);
                if(!sample.held){fail();return false;}
                const auto oldLook=cameraFront;
                const float oldField=fieldOfView;
                const bool oldView=astronaut.firstPerson;
                astronaut.firstPerson=true;
                fieldOfView=73.f;
                cameraFront=glm::normalize(oldLook-cameraUp*.42f);
                const auto carriedPixels=capture("imported-prop-carried");
                size_t blue=0;
                for(size_t i=0;i<carriedPixels.size();i+=3)
                    blue+=carriedPixels[i+2]>carriedPixels[i]+40 && carriedPixels[i+2]>120;
                std::cout<<"Imported mesh visible pixels "<<blue<<"\n";
                if(!sample.held || blue<300)fail();
                astronaut.firstPerson=oldView;
                fieldOfView=oldField;
                cameraFront=oldLook;
                shipKey(GLFW_KEY_E);
                if(sample.held || sample.model!=model){fail();return false;}
                DismissVehicle(cargoSlot);
                if(sample.model!=-1){fail();return false;}
                offlineProps.resize(priorProps);
                SyncProps();
                spawnMenu.ResetFilters();
                if(mouseCaptured!=captured)SetMouseCaptured(captured);
                std::cout<<"Checked colored OBJ import, UVs, #custom spawn, pickup and drop\n";
            }
            auto shipOrigin=(starSystem.camera-starSystem.Position(3,simulationTime))*Astronomy::metresPerAu;
            auto startUp=glm::normalize(shipOrigin);
            std::cout<<"Ship site altitude "<<glm::length(shipOrigin)-FlightSurface(3,startUp)
                     <<" m, floor delta "<<FlightSurface(3,glm::normalize(shipOrigin+glm::dvec3(cameraFront)*14.))-FlightSurface(3,startUp)<<" m\n";
            const auto beforeSpawn=cameraFront;
            const bool spawnThirdPerson=!astronaut.firstPerson;
            shipKey(GLFW_KEY_TAB);
            for(const char ch:std::string("#ship"))AppendChat(ch);
            if(!spawnMenu.open || spawnMenu.Selected()!=SpawnCatalog::Ship)fail();
            shipKey(GLFW_KEY_ENTER);
            if(spawnMenu.open)fail();
            std::cout<<"Spawn body "<<pilot.body<<" grounded "<<pilot.grounded<<" walking "<<cabin.walking<<"\n";
            if(!pilot.Active() || !pilot.grounded || !cabin.walking){fail();return false;}
            if(glm::dot(cameraFront,beforeSpawn)<.9999f || cabin.thirdPerson!=spawnThirdPerson)fail();
            if(cabin.thirdPerson)switchView();
            const auto deck=shipAxes;
            cameraFront=deck[2];
            CameraMotion::Look(cameraFront,cameraUp,.55f,.47f,true);
            const auto aimed=cameraFront;
            for(int i=0;i<60;++i)FlyShip(1.f/60);
            if(glm::dot(cameraFront,aimed)<.9999f || glm::dot(shipAxes[2],deck[2])<.9999f)fail();
            capture("player-ship-look-up");
            // The camera can look above the mechanical pitch stop. The
            // helmet still follows its azimuth, relative to the tilted suit.
            {
                const auto& torso=localPlayer.bones[AstronautMesh::Body];
                const auto& head=localPlayer.bones[AstronautMesh::Head];
                const auto inverse=glm::transpose(glm::mat3(torso));
                const auto aim=glm::normalize(inverse*glm::transpose(shipAxes)*cameraFront);
                const auto actual=glm::normalize(inverse*glm::vec3(head[2]));
                const auto flat=[](glm::vec3 v){return glm::normalize(glm::vec2(v.x,v.z));};
                const float limit=std::sin(SuitPhysics::helmetPitch);
                const glm::vec4 center(SuitPhysics::helmetCenter,1);
                if(glm::dot(flat(aim),flat(actual))<.9999f ||
                   std::abs(actual.y-glm::clamp(aim.y,-limit,limit))>.0001f ||
                   glm::distance(torso*center,head*center)>.0001f)fail();
            }
            cameraFront=shipAxes[2];
            for(int i=0;i<60;++i)FlyShip(1.f/60);
            capture("player-ship-parked",true);
            checkModelRays("player-ship-parked-dxr",3);
            auto releaseF=[&](){KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);};
            auto clickShip=[&](){
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                releaseF();
                if(shipFocus)fail();
            };
            shipKey(GLFW_KEY_F);
            capture("player-ship-hatch-controls",true);
            if(ShipControls(false,true)!=ShipAction::Hatch)fail();
            shipFocusStart=glfwGetTime()-1;
            releaseF();
            if(cabin.open || shipFocus)fail();
            shipKey(GLFW_KEY_F);
            releaseF();
            if(!cabin.open || cabin.rampEnabled || shipPowered)fail();
            shipKey(GLFW_KEY_F);
            shipCursor={0,0};
            ScrollCallback(window,0,-1);
            if(ShipControls(false)!=ShipAction::Ramp)fail();
            clickShip();
            if(!cabin.open || !cabin.rampEnabled)fail();
            for(int i=0;i<80;++i)FlyShip(1.f/60);
            if(cabin.door!=1 || cabin.ramp!=1)fail();
            nextFlightStatus=0;
            capture("player-ship-ramp",true);
            // The suit starts behind the ramp, beyond automatic boarding range.
            const auto parkedSlot=activeShipSlot;
            const auto parkedPosition=pilot.position;
            switchView();
            LeaveHull();
            if(!astronaut.active || astronaut.firstPerson || pilot.Active() || unattended[parkedSlot].body!=3){fail();return false;}
            shipKey(GLFW_KEY_E);
            if(astronaut.active || !pilot.Active() || !pilot.grounded || !cabin.walking || !cabin.thirdPerson || !cabin.open || !cabin.rampEnabled ||
               activeShipSlot!=parkedSlot || ShipOwner()!=LocalShipId(parkedSlot) || pilot.position!=parkedPosition ||
               unattended[parkedSlot].body>=0 || fleetSlots.Count()!=1){fail();return false;}
            switchView();
            auto walkTo=[&](float z,bool aft=false){
                const auto approaching=[&]{return aft?cabin.feet.y>z:cabin.feet.y<z;};
                for(int i=0;i<1800 && approaching();++i){
                    const auto before=cabin.Eye();
                    WalkShip(1.f/60,{0,1},false);
                    if(glm::length(cabin.Eye()-before)>.16f){fail();break;}
                }
                if(approaching())fail();
                nextFlightStatus=0;
            };
            walkTo(-3.65f);
            capture("player-ship-cabin",true);
            switchView();
            capture("player-ship-cabin-chase",true);
            if(!cabin.walking || !cabin.thirdPerson || !pilot.grounded)fail();
            shipKey(GLFW_KEY_K);
            capture("player-ship-cabin-lamp",true);
            {
                const auto& head=localPlayer.bones[AstronautMesh::Head];
                const auto view=glm::mat3(glm::lookAt(glm::vec3(0),cabin.lastView.look,glm::vec3(0,1,0)));
                const auto lens=localPlayer.crew+glm::vec3(head*glm::vec4(0,1.831f,.21f,1))-cabin.lastView.eye;
                const auto aim=glm::normalize(glm::vec3(head[2]-.20f*head[1]));
                if(!localPlayer.candela || !astronaut.headlamp || flashlights.size()!=1 ||
                   glm::distance(flashlights[0].mount,view*lens)>.002f ||
                   glm::distance(flashlights[0].axis,view*aim)>.002f)fail();
            }
            shipKey(GLFW_KEY_K);
            switchView();
            walkTo(PilotSeat::stand);
            capture("player-ship-helm",true);
            const auto consoleEye=cabin.Eye();
            const auto finishSeatTransfer=[&](){
                const int frames=int(std::ceil(cabin.TransferDuration()*60.f))+1;
                for(int i=0;i<frames && cabin.seatTime>0;++i)FlyShip(1.f/60);
                if(cabin.seatTime>0)fail();
            };
            const auto takeControl=[&](){
                if(!cabin.helmSeated){
                    shipKey(GLFW_KEY_F);
                    if(!shipFocus || ShipControls(false)!=ShipAction::Sit)fail();
                    clickShip();
                }
                if(!cabin.walking || !cabin.helmSeated || cabin.CanTakeControl())fail();
                finishSeatTransfer();
                if(!cabin.CanTakeControl() || cabin.SeatWeight()!=1.f)fail();
                shipKey(GLFW_KEY_F);
                int w,h;glfwGetWindowSize(window,&w,&h);
                ExplorerInteraction seats;
                seats.Layout(cabin,true,shipPowered,false,false,{},68,{w-scenePanel.Width(),h});
                shipCursor=seats.targets[0].pixel;
                if(!shipFocus || ShipControls(false)!=ShipAction::FlightControl)fail();
                if(!shipPowered)capture("player-ship-seated-ready",true);
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                if(!shipFocus || !cabin.SeatedPilot() || cabin.PilotEye()!=PilotSeat::eye)fail();
                releaseF();
            };
            shipKey(GLFW_KEY_F);
            releaseF();
            if(!cabin.walking || cabin.Eye()!=consoleEye || cabin.gravity || !pilot.grounded || DeckAcceleration().y>=0)fail();
            takeControl();
            if(!cockpitView || cabin.walking || !pilot.Active() || !pilot.grounded || shipPowered)fail();
            // The headless checks don't open an audio device. Exercise the
            // game's listener directly with a large apparent orbital step.
            const glm::dvec3 orbitalStep(4.e5/Astronomy::metresPerAu,0,0);
            UpdateWindListener(.016f,orbitalStep);
            switchView();
            UpdateWindListener(.016f,orbitalStep);
            if(windSource!=WindSource::ShipExterior || glm::length(audioVelocity)>.01f)fail();
            switchView();
            UpdateWindListener(.016f,orbitalStep);
            if(windSource!=WindSource::Cabin || glm::length(audioVelocity)>.01f)fail();
            shipKey(GLFW_KEY_O);
            if(pilot.assist!=ExplorerFlight::Assist::Manual)fail();
            shipKey(GLFW_KEY_F);
            int sw,sh;
            glfwGetWindowSize(window,&sw,&sh);
            const glm::vec2 bounds(sw-scenePanel.Width(),sh);
            ExplorerInteraction panels;
            panels.Layout(cabin,true,false,false,false,{},ExplorerInteraction::PanelFov(bounds.x/bounds.y),bounds);
            if(panels.count!=9 || panels.targets[0].action!=ShipAction::Power || panels.targets[8].action!=ShipAction::Ramp ||
               panels.targets[3].action!=ShipAction::Gravity || panels.targets[7].action!=ShipAction::Markers){fail();return false;}
            shipCursor=panels.targets[7].pixel;
            if(ShipControls(false)!=ShipAction::Markers || !showShipMarkers)fail();
            clickShip();
            if(showShipMarkers || engineMenu.Checked(ShipMarkersCommand))fail();
            HandleInterfaceCommand(ShipMarkersCommand,0);
            if(!showShipMarkers || !engineMenu.Checked(ShipMarkersCommand))fail();
            shipKey(GLFW_KEY_F);
            shipCursor=panels.targets[3].pixel;
            capture("player-ship-console-controls",true);
            if(ShipControls(false)!=ShipAction::Gravity)fail();
            clickShip();
            if(!cabin.gravity)fail();
            shipKey(GLFW_KEY_F);
            shipCursor=panels.targets[3].pixel;
            clickShip();
            if(cabin.gravity)fail();
            UseShipControl(ShipAction::Gravity); // Walk the aisle under artificial gravity later in flight.
            shipKey(GLFW_KEY_F);
            shipCursor=panels.targets[0].pixel;
            if(ShipControls(false)!=ShipAction::Power)fail();
            clickShip();
            if(!shipPowered || cabin.open || cabin.rampEnabled)fail();
            for(int i=0;i<80;++i)FlyShip(1.f/60);
            shipKey(GLFW_KEY_F);
            // Pick the actual grip heads with both sticks deflected. Holding
            // either grip must leave the panel faces and pilot hands visible.
            const auto neutral=flightSticks;
            flightSticks={-.82f,.92f,.88f,-.76f};
            sceneCacheValid=false;
            ExplorerInteraction tilted;
            tilted.Layout(cabin,true,true,false,false,helmAim.front,ExplorerInteraction::PanelFov(bounds.x/bounds.y),
                          bounds,holographicSticks,showShipMarkers,false,false,flightSticks);
            int picked=0;
            for(int i=0;i<tilted.count;++i){
                const auto& t=tilted.targets[i];
                if(t.action!=ShipAction::TranslateGrip && t.action!=ShipAction::SteerGrip)continue;
                if(glm::distance(t.pixel,panels.targets[i].pixel)<.03f*bounds.y)fail();
                shipCursor=t.pixel;
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                if(heldGrip!=t.action)fail();
                if(t.action==ShipAction::SteerGrip)capture("player-ship-pilot-grips",true);
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_RELEASE,0);
                if(heldGrip!=ShipAction::None)fail();
                ++picked;
            }
            if(picked!=2)fail();
            flightSticks=neutral;
            sceneCacheValid=false;
            shipCursor=panels.targets[2].pixel;
            clickShip();
            if(cabin.open || !shipPowered)fail();
            shipKey(GLFW_KEY_U);
            if(shipPowered)fail();
            const bool capturedBeforePower=mouseCaptured;
            shipKey(GLFW_KEY_LEFT_ALT);
            KeyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,GLFW_MOD_ALT);
            KeyCallback(window,GLFW_KEY_LEFT_ALT,0,GLFW_RELEASE,0);
            if(!shipPowered || mouseCaptured!=capturedBeforePower || pilotLooking)fail();
            shipKey(GLFW_KEY_Y);
            KeyCallback(window,GLFW_KEY_Y,0,GLFW_RELEASE,0);
            if(cabin.walking)fail();
            shipKey(GLFW_KEY_Y);
            leaveSeatStart=glfwGetTime()-.6;
            isFocused=true;
            FlyShip(0);
            isFocused=false;
            if(!cabin.walking || cabin.helmSeated || !cabin.Inside() || cabin.CanTakeControl())fail();
            finishSeatTransfer();
            shipKey(GLFW_KEY_E);
            if(!cabin.walking || !cabin.helmSeated || cabin.Eye()!=PilotSeat::eye)fail();
            takeControl();
            for(int i=0;i<36;++i)FlyShip(1.f/60);
            capture("player-ship-cockpit",true);
            if(!cockpitView || cabin.walking || !shipPowered)fail();
            switchView();
            shipKey(GLFW_KEY_O);
            for(int i=0;i<90;++i)FlyShip(.1f);
            if(cabin.walking || cabin.door!=0 || cabin.ramp!=0 || pilot.grounded || pilot.Speed()<50)fail();
            nextFlightStatus=0;
            capture("player-ship-ascent",true);
            UpdateWindListener(.016f,orbitalStep);
            const auto exteriorVelocity=ShipFrame(pilot.body,simulationTime)*pilot.velocity;
            if(windSource!=WindSource::ShipExterior || glm::distance(glm::dvec3(audioVelocity),
                exteriorVelocity*std::min(1.,180./pilot.Speed()))>.01)fail();
            {
                const bool captured=mouseCaptured;
                SetMouseCaptured(true);
                const auto nose=cameraFront;
                shipKey(GLFW_KEY_LEFT_ALT);
                isFocused=true;
                MouseCallback(window,100,100);
                MouseCallback(window,500,25);
                isFocused=false;
                const float angle=glm::length(pilotLook);
                if(!pilotLooking || angle<.3f || cameraFront!=nose || pilot.steering!=glm::dvec2(0) ||
                   glm::dot(PilotView(cameraFront,cameraUp),nose)>.98f)fail();
                capture("player-ship-chase-look");
                switchView();
                capture("player-ship-cockpit-look");
                UpdateWindListener(.016f,orbitalStep);
                if(windSource!=WindSource::Cabin || audioVelocity!=glm::vec3(0))fail();
                if(!cockpitView || !pilotLooking || glm::dot(cameraFront,shipAxes[2])<.9999f ||
                   glm::dot(nose,cameraFront)<.9999f || pilot.steering!=glm::dvec2(0))fail();
                KeyCallback(window,GLFW_KEY_LEFT_ALT,0,GLFW_RELEASE,0);
                RenderFrame(.04f);
                if(pilotLooking || !mouseCaptured || glm::length(pilotLook)>=angle || pilotLook==glm::vec2(0))fail();
                for(int i=0;i<7;++i)RenderFrame(.1f);
                if(pilotLook!=glm::vec2(0) || glm::dot(cameraFront,shipAxes[2])<.9999f)fail();
                switchView();
                SetMouseCaptured(captured);
            }
            shipKey(GLFW_KEY_U);
            if(!shipPowered)fail();
            shipKey(GLFW_KEY_F);
            shipKey(GLFW_KEY_ESCAPE);
            releaseF();
            if(shipFocus || cockpitView || cabin.walking || pilot.assist!=ExplorerFlight::Assist::Orbit)fail();
            shipKey(GLFW_KEY_C);
            if(!pilot.inertial || pilot.assist!=ExplorerFlight::Assist::Manual)fail();
            double fuel=pilot.fuel;
            CameraMotion::Look(cameraFront,cameraUp,.45f,.36f,false);
            FlyShip(.1f);
            if(pilot.fuel!=fuel || glm::dot(shipAxes[2],cameraFront)<.999f)fail();
            UpdateWindListener(.016f,orbitalStep);
            if(windSource!=WindSource::ShipExterior || glm::length(audioVelocity)<10.f)fail();
            audioSampleElapsed=0;
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            const auto from=pilot.position;
            FlyShip(.1f);
            if(!cabin.walking || !cabin.Inside() || glm::length(pilot.position-from)<5)fail();
            UpdateWindListener(.016f,orbitalStep);
            if(cabin.thirdPerson || windSource!=WindSource::Cabin || audioVelocity!=glm::vec3(0) ||
               audioSampleElapsed<.08f)fail();
            // Shift+V releases control immediately, but E is reserved until the suit stands.
            if(!cabin.leavingSeat || !cabin.pilotTransfer || cabin.seatTime<=0)fail();
            finishSeatTransfer();
            // Open from the rear keypad. Ship and suit must keep their
            // separate ballistic trajectories once the astronaut clears it.
            cameraFront=-shipAxes[2];
            walkTo(ExplorerCabin::sill+1,true);
            if(!cabin.Inside() || !cabin.CanToggleDoor(pilot.grounded))fail();
            shipKey(GLFW_KEY_E);
            const auto opening=pilot.position;
            for(int i=0;i<80;++i)FlyShip(1.f/60);
            if(!cabin.open || cabin.door<.999f || cabin.rampEnabled || cabin.ramp>0 || glm::distance(pilot.position,opening)<5)fail();
            for(int i=0;i<600 && !cabin.SteppedOffRamp(false);++i)WalkShip(1.f/60,{0,1},false);
            const auto release=pilot.velocity;
            const auto departedSlot=activeShipSlot;
            FlyShip(1.f/60);
            if(pilot.Active() || !fallingSuit.Active() || fleetSlots.Count()!=1 ||
               !fleetSlots.IsShip(departedSlot) || unattended[departedSlot].body!=3 ||
               glm::distance(fallingSuit.velocity,release)>10){fail();return false;}
            const auto separated=fallingSuit.position;
            UpdateWindListener(.016f,orbitalStep);
            if(windSource!=WindSource::Freefall || glm::length(audioVelocity)<10.f)fail();
            std::cout<<"Flight wind checked at rest, in chase view, cockpit, first-person seat exit and freefall\n";
            AdvanceDrop(.1f);AdvanceUnattended(.1f);
            if(!fallingSuit.Active() || glm::distance(separated,fallingSuit.position)<1)fail();
            const auto beforeRemoval=fallingSuit.position;
            shipKey(GLFW_KEY_Z);
            if(fleetSlots.Count() || unattended[departedSlot].body>=0 || !fallingSuit.Active() ||
               fallingSuit.position!=beforeRemoval)fail();
            AdvanceDrop(.1f);
            if(!fallingSuit.Active() || glm::distance(beforeRemoval,fallingSuit.position)<1)fail();
            LeaveAstronaut();
            {
                // Use a sunlit site above the atmosphere, independent of the
                // previous launch trajectory and the exact height of nearby rocks.
                const auto centre=starSystem.Position(3,simulationTime);
                starSystem.camera=centre+glm::normalize(-centre)*
                    (starSystem.Planets()[3].radiusEarth*Astronomy::earthRadiusAu+50000./Astronomy::metresPerAu);
                shipKey(GLFW_KEY_P);
                if(!pilot.Active() || pilot.grounded || cabin.walking || fleetSlots.Count()!=1){fail();return false;}
                const auto oldest=activeShipSlot;
                const auto newest=fleetSlots.Next();
                shipKey(GLFW_KEY_TAB);
                if(!spawnMenu.open || spawnMenu.Selected()!=SpawnCatalog::Ship){fail();return false;}
                shipKey(GLFW_KEY_ENTER);
                if(!pilot.Active() || pilot.grounded || cabin.walking || activeShipSlot!=oldest ||
                   fleetSlots.Count()!=2 || fleetSlots.Newest()!=newest || !fleetSlots.IsShip(oldest) ||
                   !fleetSlots.IsShip(newest) || unattended[newest].body!=3){fail();return false;}
                // Check actual chase projection, including the difference between
                // range from the ship and range from the offset camera.
                if(cockpitView)switchView();
                auto& nearby=unattended[newest];
                nearby.position=pilot.position+heading*glm::dvec3(-54,0,72);
                const auto distant=fleetSlots.Next();
                unattended[distant]=nearby;
                unattended[distant].position=pilot.position+heading*glm::dvec3(960,0,1800);
                unattended[distant].carrier=1;
                capture("flight-ship-markers",true);
                if(shipContacts.size()!=2 ||
                   shipTags[LocalShipId(newest)].label!="Explorer   90 m" ||
                   shipTags[LocalShipId(distant)].label!="Wayfarer   2.04 km")fail();
                KeyCallback(window,GLFW_KEY_M,0,GLFW_PRESS,GLFW_MOD_CONTROL);
                RenderFrame(.016f);
                if(!shipContacts.empty() || showShipMarkers || engineMenu.Checked(ShipMarkersCommand))fail();
                HandleInterfaceCommand(ShipMarkersCommand,0);
                switchView();
                RenderFrame(.016f);
                if(!shipContacts.empty() || !cockpitView || !showShipMarkers)fail();
                switchView();
                unattended[distant]={};
                // Undo the parked hull first. The original ship remains under
                // the pilot's control until the second press.
                shipKey(GLFW_KEY_Z);
                if(!pilot.Active() || activeShipSlot!=oldest || fleetSlots.Count()!=1 ||
                   fleetSlots.Newest()!=oldest || HasUnattended()){fail();return false;}
                if(cockpitView)switchView();
                shipKey(GLFW_KEY_O);
                for(int i=0;i<12;++i)FlyShip(.1f);
                const auto seat=pilot.position+heading[2]*double(ExplorerCabin::helmsman);
                const auto velocity=pilot.velocity;
                const auto beforeUndo=condition.Encode();
                shipKey(GLFW_KEY_Z);
                if(pilot.Active() || fallingSuit.body!=3 || !cabin.thirdPerson || fleetSlots.Count()!=0 ||
                   condition.Encode()!=beforeUndo ||
                   glm::length(velocity)<1 || glm::distance(seat,fallingSuit.position)>.05 ||
                   glm::distance(velocity,fallingSuit.velocity)>.05){fail();return false;}
                shipKey(GLFW_KEY_Z);
                if(fleetSlots.Count() || HasUnattended() || !fallingSuit.Active())fail();
                capture("astronaut-ship-despawn");
                if(!fallingSuit.Active() || glm::distance(seat,fallingSuit.position)<.01)fail();
                const auto evaPoint=fallingSuit.position;
                shipKey(GLFW_KEY_P);
                if(pilot.Active() || !fallingSuit.Active() || fallingSuit.position!=evaPoint ||
                   fleetSlots.Count()!=1 || glm::distance(unattended[fleetSlots.Newest()].position,evaPoint)<14.)fail();
                shipKey(GLFW_KEY_Z);
                LeaveAstronaut();

                // Exercise the actual contact, wreck and suit handoff. Start
                // with a healthy pilot and restore the user's condition after.
                starSystem.camera=centre+glm::normalize(-centre)*
                    (starSystem.Planets()[3].radiusEarth*Astronomy::earthRadiusAu+50000./Astronomy::metresPerAu);
                shipKey(GLFW_KEY_P);
                if(!pilot.Active() || pilot.grounded || cabin.walking){fail();return false;}
                const auto savedCondition=condition;
                const auto savedActivity=activity;
                condition={};activity.dirty=false;
                shipPowered=false;
                pilot.assist=ExplorerFlight::Assist::Manual;
                const auto up=glm::normalize(pilot.position);
                const auto left=glm::normalize(glm::cross(up,heading[2]));
                heading={left,up,glm::cross(left,up)};
                shipAxes=glm::mat3(shipFrame*heading);
                pilot.position=up*(FlightSurface(pilot.body,shipFrame*up)+ExplorerFlight::clearance+.10);
                pilot.velocity=-40.*up;
                FlyShip(.02f);
                const bool injured=!pilot.Active() && activity.dirty && condition[CrewHealth::Chest].trauma>0 &&
                    condition[CrewHealth::Abdomen].trauma>0 && condition[CrewHealth::LeftLeg].trauma>.5 &&
                    condition[CrewHealth::RightLeg].trauma>.5;
                condition=savedCondition;activity=savedActivity;
                if(!injured){fail();return false;}
                LeaveAstronaut();
                starSystem.ReleaseCamera();
                std::cout<<"Checked directional pilot injuries on impact and safe ship undo\n";
            }
            starSystem.SelectPlanet(2);
            const auto earth=starSystem.Position(2,0);
            const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),earth));
            for(int i=0;i<90;++i){
                auto radial=glm::normalize(glm::normalize(-earth)+east*(i*.03-1.35));
                starSystem.camera=earth+radial*(Astronomy::earthRadiusAu*1.01);
                starSystem.ToggleLanding(0,cameraFront,cameraUp);
                if(LandingWater()>12)break;
                starSystem.ToggleLanding(0,cameraFront,cameraUp);
            }
            if(!starSystem.IsLanded()){fail();return false;}
            toggle();
            advance({0,0,1},false,60);
            capture("astronaut-swim");
            advance({0,1,0},false,250);
            const double dive=astronaut.depth;
            capture("astronaut-dive");
            switchView();
            capture("astronaut-dive-pov");
            if(!astronaut.firstPerson || !astronaut.active || std::abs(astronaut.depth-dive)>.08)fail();
            {
                // An item within arm's reach underwater uses the same context menu.
                if(!astronaut.SwimmingFully() || sample.model!=-1){fail();return false;}
                const auto point=SuitInteractionPoint();
                const auto look=glm::transpose(LandingFrame())*cameraFront;
                SpawnPlacement card;
                card.id=PickupMesh::Id(PickupMesh::Kind::Crew);
                card.system=activeSystemTarget;
                card.body=starSystem.LandingBody();
                card.axes=glm::dmat3(ExplorerDrop::ViewAxes(glm::vec3(glm::normalize(point)),look));
                card.position=point+card.axes[2];
                SpawnSurfaceAt(card,cargoSlot,false,true);
                shipKey(GLFW_KEY_F);
                finishPickupHold(sample.spawnOrder,true);
                DismissVehicle(cargoSlot);
            }
            const bool divePlaying=simulationPlaying;
            KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);
            if(simulationPlaying!=divePlaying)fail();
            switchView();
            advance({0,-1,0},false,310);
            if(dive<3 || astronaut.depth>.01)fail();
            std::cout<<"Astronaut triangles="<<astronaut.TriangleCount()<<" walk="<<walk<<" run="<<run<<" dive="<<dive<<"\n";
            const auto surfaceEye=starSystem.camera;
            KeyCallback(window,GLFW_KEY_L,0,GLFW_PRESS,0);
            KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
            KeyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            if(!astronaut.active || !starSystem.IsLanded() || flight.active || starSystem.camera!=surfaceEye)fail();
            KeyCallback(window,1453,0,GLFW_PRESS,0);
            KeyCallback(window,GLFW_KEY_L,0,GLFW_PRESS,0);
            if(astronaut.active || starSystem.IsLanded())fail();
            isFocused=initialFocus;
        }
        {
            simulationPlaying=false;
            const auto mars=starSystem.Position(3,simulationTime),sun=glm::normalize(-mars);
            const auto frame=starSystem.WeatherFrame(3,simulationTime);
            const auto side=glm::normalize(glm::cross(frame[1],sun));
            const auto place=[&](glm::dvec3 radial,double height){
                const double ground=PlanetTerrain::MarsElevationMetres(glm::transpose(frame)*radial);
                starSystem.camera=mars+radial*(starSystem.Planets()[3].radiusEarth*Astronomy::earthRadiusAu
                    +(ground+height)/Astronomy::metresPerAu);
                cameraUp=glm::vec3(radial);
                cameraFront=glm::vec3(sun);
                SyncCameraAngles();sceneCacheValid=false;
            };
            place(glm::normalize(side+sun*.26),90);
            capture("mars-dust-day");
            place(glm::normalize(side+sun*.035),15);
            const auto sunset=capture("mars-dust-sunset");
            int width,height;
            glfwGetFramebufferSize(window,&width,&height);
            width=int(sunset.size()/(3*height));
            const auto brightness=[&](int x){
                size_t i=3*((height/2)*width+width/2+x);
                return int(sunset[i])+sunset[i+1]+sunset[i+2];
            };
            std::cout<<"Mars sunset disk="<<brightness(0)<<" adjacent sky="<<brightness(width/100)<<"\n";
            if(brightness(0)<brightness(width/100))fail();
            place(sun,1.7);
            cameraFront=glm::vec3(glm::normalize(side-.44*sun));
            SyncCameraAngles();
            capture("mars-rock-field");
            const auto& rocks=starSystem.MartianSurface();
            if(glm::length(rocks.NearbyTarget())<1)fail();
            else{
                cameraFront=glm::normalize(rocks.NearbyTarget());
                fieldOfView=12;SyncCameraAngles();sceneCacheValid=false;
                const auto rockImage=capture("mars-rock-inspection");
                ShowZoomToast(true);
                capture("mars-rock-zoom-toast",true);
                if(rocks.Focus()<0 || rocks.Focus()!=rockKind)fail();
                // The sunlit, dust-coated rock must be warm across the central patch.
                int warm=0;
                for(int y=-16;y<16;++y)for(int x=-16;x<16;++x){
                    size_t p=3*((height/2+y)*width+width/2+x);
                    if(rockImage[p]>40 && rockImage[p]>rockImage[p+1] && rockImage[p+1]>rockImage[p+2])++warm;
                }
                std::cout<<"Sunlit Martian rock warm pixels="<<warm<<"/1024\n";
                if(warm<900)fail();
            }
            fieldOfView=48;
            visionProfile=2;lensFlareStrength=1;
            starSystem.camera={0,0,1.65};cameraUp={0,1,0};
            float last=0,lastCenter=1;
            for(int i=0;i<5;++i){
                cameraFront=glm::normalize(glm::vec3(.011f+i*.00035f,0,-1));
                SyncCameraAngles();sceneCacheValid=false;
                capture(("solar-flare-pan-"+std::to_string(i)).c_str());
                if(rocks.Focus()!=-1)fail();
                glActiveTexture(GL_TEXTURE1);
                GLint w=0,h=0;
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
                std::array<float,64> sources{};
                if(w==16 && h==1)glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,sources.data());
                glActiveTexture(GL_TEXTURE0);
                std::cout<<"Solar flare center="<<sources[0]<<" energy="<<sources[2]<<"\n";
                if(!(sources[0]<lastCenter && sources[2]>0) || (i && std::abs(sources[2]-last)>.25f*last))fail();
                lastCenter=sources[0];
                last=sources[2];
            }
            visionProfile=0;lensFlareStrength=0;
        }
        if(!std::filesystem::exists(PlanetTerrain::MercuryAssetPath("messenger-mosaic.jpg")))fail();
        const auto venusCenter=starSystem.Position(1,simulationTime);
        const auto venusDay=glm::normalize(-venusCenter);
        const auto venusHorizon=glm::normalize(glm::cross(venusDay,glm::dvec3(0,1,0)));
        cameraFront=glm::vec3(glm::normalize(venusHorizon-venusDay*.04));
        cameraUp=glm::vec3(venusDay);
        SyncCameraAngles();
        starSystem.camera=venusCenter+venusDay*(6059e3/Astronomy::metresPerAu);
        sceneCacheValid=false;
        capture("venus-below-cloud-deck");

        StarSystem survey;
        int giantSystem=-1,giantIndex=-1,oceanSystem=-1,oceanIndex=-1;
        int rocky=0,giants=0,oceans=0;
        for(int id=10;id<160;++id){
            survey.Generate(id,Universe::StarName(Universe::StarIndex(id)));
            const auto& worlds=survey.Planets();
            for(int index=0;index<static_cast<int>(worlds.size());++index){
                const auto& body=worlds[index];
                const auto* giant=survey.GiantProfile(index);
                if(giant){
                    ++giants;
                    if(!body.gas || giant->polarKm>=giant->equatorialKm || giant->depthScale<=0 || body.HasSurfaceLiquid())fail();
                    if(giantSystem<0){giantSystem=id;giantIndex=index;}
                }else{
                    ++rocky;
                    if(body.gas || body.atmosphere!=(body.pressureBars>0))fail();
                    if(body.HasSurfaceLiquid()){
                        ++oceans;
                        if(oceanSystem<0){oceanSystem=id;oceanIndex=index;}
                        const double boiling=1/(1/373.15-std::log(body.pressureBars)/4890.);
                        if(body.pressureBars<.00612 || body.temperature<273.16 || body.temperature>=boiling)fail();
                    }else if(body.life!=StarSystem::Planet::Life::None)fail();
                }
            }
        }
        std::cout<<"Generated bodies sampled: "<<rocky<<" solid, "<<giants<<" giant, "<<oceans<<" with surface water\n";
        if(rocky==0 || giantSystem<0 || oceans==0)fail();
        if(oceanSystem>=0){
            SelectCatalogue(oceanSystem);
            EnterSelectedSystem(true);
            orbit(oceanIndex);
        }
        if(giantSystem>=0){
            SelectCatalogue(giantSystem);
            EnterSelectedSystem(true);
            orbit(giantIndex);
            const auto& giant=*starSystem.GiantProfile(giantIndex);
            const auto center=starSystem.Position(giantIndex,simulationTime);
            const auto pole=starSystem.WeatherFrame(giantIndex,simulationTime)[1];
            const auto day=glm::normalize(-center);
            const auto radial=glm::normalize(day-pole*glm::dot(day,pole));
            const auto tangent=glm::normalize(glm::cross(radial,pole));
            cameraFront=glm::vec3(glm::normalize(tangent-.20*radial));
            cameraUp=glm::vec3(radial);
            SyncCameraAngles();
            const auto sample=[&](const char* name,double scaledAltitude){
                starSystem.camera=center+radial*(giant.RadiusAu()+scaledAltitude*giant.depthScale/GiantAtmosphere::kmPerAu);
                sceneCacheValid=false;
                const auto pixels=capture(name,false,{},true);
                return std::accumulate(pixels.begin(),pixels.end(),0.0)/pixels.size();
            };
            const auto upper=sample("generated-giant-upper-clouds",5);
            const auto deep=sample("generated-giant-deep-clouds",-420);
            std::cout<<"Generated giant cloud luminance upper="<<upper<<" deep="<<deep<<"\n";
            if(upper<=deep+3)fail();
        }
        // A typed /tp can switch systems without launching a normal system
        // flight. The host clock must survive both directions of travel.
        if(session.Host(0,false,true)){
            Multiplayer::Session guest;
            if(!guest.Join("127.0.0.1",session.BoundPort()))fail();
            Multiplayer::Pose destination{};
            destination.mode=Multiplayer::Pose::Camera;
            destination.position={2,4,100};
            simulationTime=3256.25;
            const auto clockBefore=simulationTime;
            auto teleport=[&](){
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
                for(char c:std::string("/tp 2"))AppendChat(c);
                KeyCallback(window,GLFW_KEY_ENTER,0,GLFW_PRESS,0);
            };
            double seconds=0;int rate=0;bool playing=false;
            for(int system:{0,-2}){
                destination.system=system;
                for(int i=0;i<160;++i){
                    guest.Tick(destination,seconds,rate,playing);
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    const auto players=session.Visitors();
                    if(!players.empty() && players[0].pose.system==system)break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                teleport();
                const double distance=glm::length((inStarSystem?starSystem.camera:cameraPos)-destination.position)*Astronomy::metresPerAu;
                std::cout<<"Teleport to system "<<system<<" arrived "<<distance<<" m from player\n";
                if((inStarSystem?activeSystemTarget:0)!=system || flight.active ||
                   simulationTime!=clockBefore || !(distance>3 && distance<5))fail();
            }
            // A pilot publishes a seated suit attached to a hull, whose ID can
            // differ from the player ID. Wait for the displayed hull to catch up.
            Multiplayer::ShipState hull;
            hull.owner=Multiplayer::ShipId(guest.Self(),Multiplayer::VehiclesPerPlayer-1);
            hull.pilot=guest.Self();hull.body=2;hull.powered=1;
            hull.position={0,6750000,0};hull.velocity={0,0,7500};
            destination.walking=std::uint8_t(hull.owner+1);
            destination.mode=Multiplayer::Pose::Suit;
            destination.crew=PilotSeat::pelvis;
            destination.SetPilotSticks({.6f,-.7f,.15f,.1f});
            destination.bones=Astronaut::PilotPose(destination.PilotSticks(),ExplorerInteraction::CockpitLook());
            auto publishHull=[&](bool approveScan=false){
                destination.body=hull.body;
                destination.position=(hull.position+glm::dvec3(destination.crew))/Astronomy::metresPerAu;
                bool answered=false;
                for(int i=0;i<160;++i){
                    guest.PublishShip(hull);
                    guest.Tick(destination,seconds,rate,playing);
                    session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
                    UpdateReaders();
                    if(approveScan && !answered && guest.PendingCard(hull.owner)==session.Self()){
                        guest.DecideCard(hull.owner,session.Self(),true);
                        answered=true;
                    }
                    const auto ships=session.Ships();
                    if(ships.size()==1 && ships[0].owner==hull.owner && ships[0].pilot==guest.Self() &&
                       (!approveScan || (answered && ShipAllowed(hull.owner))) &&
                       session.ShipGeneration(hull.owner)==guest.ShipGeneration(hull.owner) &&
                       glm::distance(ships[0].position,hull.position)<.01)return true;
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                return false;
            };
            // A scan grants access at the hatch. Neither rendezvous shortcut boards the ship.
            // Simulate a suit beside the reader in the moving hull frame.
            const auto panel=ShipReaders::Hull(false);
            const auto atReader=glm::dvec3(panel.Face()+panel.normal);
            if(!publishHull() || ShipAllowed(hull.owner)){fail();return false;}
            teleport();
            if(pilot.Active()){fail();return false;}
            localPlayer={};
            localPlayer.system=hull.system;localPlayer.body=hull.body;
            localPlayer.mode=Multiplayer::Pose::Suit;
            localPlayer.bones.fill(glm::mat4(1));
            localPlayer.position=(hull.position+atReader)/Astronomy::metresPerAu;
            int crewCard=PickupMesh::Id(PickupMesh::Kind::Crew);
            if(!localPlayer.inventory.Exchange(4,crewCard)){fail();return false;}
            session.ScanCard(hull.owner);
            if(!publishHull(true)){fail();return false;}
            teleport();
            if(pilot.Active()){fail();return false;}
            MeetPlayer(0);
            if(pilot.Active()){fail();return false;}
            // Seed the separate moving-deck tracking check inside the hull.
            EnterCabin(hull,{0,-1.55f},false);
            if(!pilot.Active() || !replica || !cabin.walking || !cabin.Inside() || ShipOwner()!=hull.owner ||
               boardedGeneration!=guest.ShipGeneration(hull.owner) || pilotPending || cabin.open){fail();return false;}
            const auto aisle=cabin.feet;
            const auto firstEye=starSystem.camera;
            ShareView(firstEye,false,{},720);
            if(localPlayer.mode!=Multiplayer::Pose::Suit || localPlayer.walking!=destination.walking)fail();
            hull.position+=hull.velocity*.1;
            if(!publishHull()){fail();return false;}
            SyncShip();
            if(!pilot.Active() || !replica || !cabin.walking){fail();return false;}
            FlyShip(0);
            if(cabin.feet!=aisle || glm::distance(pilot.position,hull.position)>.01 ||
               std::abs(glm::distance(firstEye,starSystem.camera)*Astronomy::metresPerAu-750.)>.05)fail();
            LeaveAstronaut();
            // An open cargo gate admits visitors independently of the crew door.
            const auto priorInventory=astronaut.inventory;
            const auto standOutside=[&](){
                LandSuit(3,{0,FlightSurface(3,ShipFrame(3,simulationTime)[1]),0},astronaut.firstPerson);
                astronaut.inventory={};
                return astronaut.active;
            };
            const auto atRamp=[&](){return SuitInteractionPoint()+glm::dvec3(0,ExplorerCabin::belly-.9,10.4);};
            guest.DismissShip(hull.owner);
            hull.body=3;hull.grounded=hull.carrier=hull.cargoOpen=1;hull.powered=0;hull.velocity={};
            if(!standOutside()){fail();return false;}
            hull.position=atRamp();
            if(!publishHull() || ShipAllowed(hull.owner) || BoardNearby(false)){fail();return false;}
            BoardNearby(true);
            if(!astronaut.active || pilot.Active()){fail();return false;}
            const double gateZ=CargoDeck::rear-CargoDeck::rampLength*.5;
            hull.position=SuitInteractionPoint()-glm::dvec3(0,CargoDeck::Level({0,0,gateZ})+.9,gateZ);
            if(!publishHull() || !BoardNearby(false) || !replica || !cabin.walking || !cabin.loading ||
               cabin.open || !CargoDeck::OnRamp(glm::dvec3(cabin.Pelvis())) || ShipAllowed(hull.owner)){fail();return false;}
            LeaveAstronaut();
            hull.cargoOpen=0;hull.open=hull.rampEnabled=1;hull.hatch=hull.ramp=1;
            companion.Start(Mammal::Lynx+1,0);
            AdvanceCompanion(60);
            const auto walkToControls=[&](bool approved){
                hull.position=atRamp();
                const auto blocked=[&](const char* stage){
                    std::cerr<<"Boarding check failed at "<<stage<<" variant="<<unsigned(hull.variant)
                             <<" fighter="<<unsigned(hull.fighter)<<" carrier="<<unsigned(hull.carrier)
                             <<" approved="<<approved<<" feet="<<cabin.feet.x<<","<<cabin.feet.y
                             <<" height="<<cabin.suit.Height()<<" ramp="<<cabin.ramp<<" door="<<cabin.door
                             <<" downed="<<cabin.downed<<" allowed="<<ShipAllowed(hull.owner)<<"\n";
                    return false;
                };
                if(!publishHull())return blocked("ship replication");
                if(!BoardNearby(approved) || !cabin.walking || !cabin.OnRamp() || !replica ||
                   ShipOwner()!=hull.owner || boardedGeneration!=guest.ShipGeneration(hull.owner) ||
                   fighterHull!=(hull.fighter!=0) || carrierHull!=(hull.carrier!=0) || shipVariant!=hull.variant)
                    return blocked("ramp entry");
                cameraFront=shipAxes[2];
                FlyShip(0);
                for(int step=0;step<720 && !cabin.AtControls();++step)WalkShip(1.f/60,{0,1},false);
                constexpr int cargoCrate=6;
                if(!cabin.AtControls() || !replica || !cabin.walking)return blocked("walk to helm");
                if(ShipAllowed(hull.owner)!=approved || (CabinPropBlock(cargoCrate)==nullptr)!=approved)
                    return blocked("crew permissions");
                return true;
            };
            for(unsigned model=0;model<=Multiplayer::LastHull+2;++model){
                if(model>2 && Multiplayer::Station(model-2))continue;
                const auto previousGeneration=session.ShipGeneration(hull.owner);
                guest.DismissShip(hull.owner);
                hull.fighter=model==1;hull.variant=model>2?model-2:0;
                hull.carrier=model==2 || Multiplayer::CarrierVariant(hull.variant);
                // Respawning drops prior grants. The open door still permits a walk to the helm.
                if(!standOutside() || !walkToControls(false) || session.ShipGeneration(hull.owner)==previousGeneration){
                    fail();return false;
                }
                const bool gravity=cabin.gravity;
                UseShipControl(ShipAction::Gravity);
                UseShipControl(ShipAction::Sit);
                if(cabin.gravity!=gravity || cabin.helmSeated || cabin.pendingSeat>=0){fail();return false;}
                LeaveAstronaut();
                if(!standOutside()){fail();return false;}
                hull.position=SuitInteractionPoint()-atReader;
                if(!publishHull() || NearbyReader()!=hull.owner){fail();return false;}
                int card=PickupMesh::first+int(model%3);
                if(!astronaut.inventory.Exchange(4,card)){fail();return false;}
                localPlayer={};
                astronaut.Export(localPlayer);
                localPlayer.system=hull.system;localPlayer.body=hull.body;
                localPlayer.position=SuitInteractionPoint()/Astronomy::metresPerAu;
                KeyCallback(window,GLFW_KEY_E,0,GLFW_PRESS,GLFW_MOD_SHIFT);
                if(reader.request!=hull.owner || !publishHull(true) || !walkToControls(true)){fail();return false;}
                ShareView(starSystem.camera,true,{},720);
                if(localPlayer.companion!=Mammal::Lynx+1 || localPlayer.walking!=hull.owner+1)fail();
                LeaveAstronaut();
            }
            astronaut.inventory=priorInventory;
            companion={};
            std::cout<<"Checked public boarding, locked controls and keycard approvals on all flyable hulls\n";
            session.Leave();
        }else fail();
        // Empty clicks must clear local and remote targets, and leave the
        // camera alone. The host star is itself a selectable object.
        for(bool solar:{true,false}){
            if(solar)StartSolarSystem();else StartGargantua();
            int w,h;glfwGetWindowSize(window,&w,&h);w-=scenePanel.Width();
            auto& eye=solar?starSystem.camera:cameraPos;
            eye={0,0,solar?.1:100.};
            cameraFront={0,0,-1};cameraUp={0,1,0};
            fieldOfView=48;visionProfile=0;
            const auto before=eye;
            auto clickEmpty=[&](){
                for(double x:{.15,.85,.25,.75}){
                    SelectAtScreen(w*x,.12*h);
                    if(!HasSelection())break;
                }
                if(HasSelection() || navigationSelectionValid || pendingSystemTarget!=(solar?-2:0))fail();
                KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_T,0,GLFW_PRESS,0);
                if(flight.active || eye!=before || inStarSystem!=solar || followSelected ||
                    (solar && starSystem.IsFollowing()))fail();
            };
            SelectAtScreen(.5*w,.5*h);
            if(!HasSelection() || (solar?starSystem.Selected()!=-1:selectedTarget!=0))fail();
            KeyCallback(window,GLFW_KEY_T,0,GLFW_PRESS,0);
            clickEmpty();
            SelectCatalogue(47);
            clickEmpty();
            SelectAtScreen(.5*w,.5*h);
            if(!HasSelection() || (solar?starSystem.Selected()!=-1:selectedTarget!=0))fail();
        }
        std::cout<<"Checked empty clicks, follow, go-to and reselection in both systems\n";
        StartGargantua();
        simulationPlaying=false;
        const bool focused=isFocused;
        isFocused=false;
        const auto press=[&](int key){KeyCallback(window,key,0,GLFW_PRESS,0);};
        press(702);press(AstronautCommand);
        if(!eva.active || !astronaut.active)fail();
        else{
            capture("endurance-eva");
            press(GLFW_KEY_F);
            if(!InteractionView())fail();
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(!eva.active)fail();
            for(int i=0;i<360 && !eva.AtHatch();++i){
                simulationTime+=1./60;
                blackHole.Update(simulationTime);
                WalkEndurance({0,1},1.f/60,false);
            }
            if(!eva.AtHatch())fail();
            capture("endurance-hatch");
            press(GLFW_KEY_F);
            if(!eva.active || ShipControls(false)!=ShipAction::EnduranceHatch)fail();
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(stationMode!=StationMode::Walking || interiorVehicle!=1)fail();
            capture("endurance-boarding");
            {
                const auto savedCabin=stationCabin;
                if(stationCabin.gravity)fail();
                stationCabin.gravity=true; // Exercise a fall onto the deck.
                press(GLFW_KEY_X);
                if(!stationCabin.downed)fail();
                for(int i=0;i<180;++i)WalkEndurance({},1.f/60,false);
                if(!(deckRagdoll.Height()>EnduranceCabin::floorY &&
                     deckRagdoll.Height()<EnduranceCabin::floorY+.63f))fail();
                capture("endurance-cabin-ragdoll");
                press(GLFW_KEY_X);
                if(stationCabin.downed || stationMode!=StationMode::Walking)fail();
                stationCabin=savedCabin;
                std::cout<<"Checked Endurance cabin ragdoll and recovery\n";
            }
            for(int i=0;i<36;++i)WalkEndurance({1,0},1.f/60,false);
            for(int i=0;i<60;++i)WalkEndurance({0,1},1.f/60,false);
            auto toggleStationGravity=[&](){
                press(GLFW_KEY_F);
                shipCursor={0,0};
                if(stationMode==StationMode::Walking)ScrollCallback(window,0,-1);
                if(!shipFocus || ShipControls(false)!=ShipAction::Gravity)fail();
                if(stationMode==StationMode::Helm){
                    ScrollCallback(window,0,-.5);
                    if(ShipControls(false)!=ShipAction::Gravity)fail();
                    ScrollCallback(window,0,-.5);
                    if(ShipControls(false)!=ShipAction::Markers)fail();
                    ScrollCallback(window,0,1);
                    if(ShipControls(false)!=ShipAction::Gravity)fail();
                    capture("endurance-gravity",true);
                }
                MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            };
            toggleStationGravity();
            if(!stationCabin.gravity || !blackHole.CentrifugeEnabled() || stationMode!=StationMode::Walking)fail();
            const auto consoleEye=stationCabin.Eye();
            press(GLFW_KEY_E);
            press(GLFW_KEY_F);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(stationMode!=StationMode::Walking || stationCabin.Eye()!=consoleEye || CanMineGround())fail();
            press(GLFW_KEY_F);
            shipCursor={0,0};
            if(ShipControls(false)!=ShipAction::FlightControl)fail();
            MouseButtonCallback(window,GLFW_MOUSE_BUTTON_LEFT,GLFW_PRESS,0);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(stationMode!=StationMode::Helm || stationCabin.Eye()!=consoleEye)fail();
            toggleStationGravity();
            if(stationCabin.gravity || blackHole.CentrifugeEnabled() || stationMode!=StationMode::Helm)fail();
            capture("endurance-helm");
            checkModelRays("endurance-helm-dxr",1);
            press(GLFW_KEY_V);
            if(stationMode!=StationMode::Chase)fail();
            capture("endurance-chase");
            checkModelRays("endurance-chase-dxr",1);
            {
                const auto forward=cameraFront;
                const auto position=cameraPos;
                const auto bearing=glm::transpose(glm::mat3(lastCabinRotation))*forward;
                const bool captured=mouseCaptured;
                press(GLFW_KEY_RIGHT_ALT);
                isFocused=true;
                MouseCallback(window,120,100);
                MouseCallback(window,360,150);
                isFocused=false;
                if(!pilotLooking || glm::length(pilotLook)<.2f || cameraFront!=forward || cameraPos!=position)fail();
                capture("endurance-chase-look",false,[&]{RenderFrame(.016f);});
                // The craft can move while looking. Verify the restored chase
                // camera against its updated pose in the rotating cabin frame.
                const auto restored=glm::transpose(glm::mat3(lastCabinRotation))*cameraFront;
                const auto chase=blackHole.SpacecraftPosition()-glm::dvec3(cameraFront)*(184./Astronomy::metresPerAu);
                if(glm::distance(bearing,restored)>.0001f || glm::distance(chase,cameraPos)>1.e-10)fail();
                KeyCallback(window,GLFW_KEY_RIGHT_ALT,0,GLFW_RELEASE,0);
                if(pilotLooking || mouseCaptured!=captured)fail();
            }
            press(GLFW_KEY_V);
            if(stationMode!=StationMode::Helm)fail();
            press(GLFW_KEY_U);press(GLFW_KEY_U);
            press(GLFW_KEY_Y);
            if(stationMode!=StationMode::Walking || stationCabin.Eye()!=consoleEye)fail();
            for(int i=0;i<60;++i)WalkEndurance({0,-1},1.f/60,false);
            press(GLFW_KEY_F);
            KeyCallback(window,GLFW_KEY_F,0,GLFW_RELEASE,0);
            if(!eva.active || !astronaut.active || interiorVehicle)fail();
            KeyCallback(window,GLFW_KEY_V,0,GLFW_PRESS,GLFW_MOD_SHIFT);
            if(!eva.active)fail();
            KeyCallback(window,1453,0,GLFW_PRESS,0);
            if(eva.active || astronaut.active || interiorVehicle)fail();
        }
        isFocused=focused;
        std::cout<<"Planet checks "<<(success?"PASSED":"FAILED")<<" with "<<captures<<" captures\n";
        return success;
    }
    if(check==RenderCheck::EarthAtmosphere){
        static_assert(Atmosphere::EarthScattering(.499)==Atmosphere::Scattering::DetailedEarth);
        static_assert(Atmosphere::EarthScattering(.5)==Atmosphere::Scattering::DetailedEarth);
        static_assert(Atmosphere::EarthScattering(.501)==Atmosphere::Scattering::Earth);
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;hdrMode=true;
        starSystem.SetEarthClouds(false);
        const auto earth=starSystem.Position(2,simulationTime);
        const auto sun=glm::normalize(-earth);
        const auto tangent=glm::normalize(glm::cross(sun,glm::dvec3(0,1,0)));
        const auto view=glm::normalize(sun+.8*tangent);
        for(double distance:{.501,.499,3.0*Astronomy::earthRadiusAu}){
            starSystem.camera=earth+view*distance;
            cameraFront=glm::vec3(-view);cameraUp={0,1,0};
            // Match the apparent diameter on both sides of the quality boundary.
            fieldOfView=glm::degrees(2.f*std::atan(float(1.6*Astronomy::earthRadiusAu/distance)));
            sceneCacheValid=false;
            const char* name=distance>.5?"earth-atmosphere-outside-0.5-au":
                distance>.1?"earth-atmosphere-inside-0.5-au":"earth-atmosphere-orbital-limb";
            capture(name);
        }
        const double sunAngle=glm::radians(1.0);
        const auto localUp=sun*std::sin(sunAngle)+tangent*std::cos(sunAngle);
        starSystem.camera=earth+localUp*(3.0*Astronomy::earthRadiusAu);
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        const auto horizon=glm::normalize(sun-localUp*std::sin(sunAngle));
        cameraFront=glm::vec3(horizon*std::cos(glm::radians(8.0))+localUp*std::sin(glm::radians(8.0)));
        cameraUp=glm::vec3(localUp);fieldOfView=70;sceneCacheValid=false;
        capture("earth-atmosphere-surface-sunrise");
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        const auto earthFrame=starSystem.WeatherFrame(2,simulationTime);
        const auto side=glm::cross(sun,tangent);
        for(double elevation:{6.0,65.0}){
            const double angle=glm::radians(elevation);
            for(int sample=0;sample<32;++sample){
                const double azimuth=glm::two_pi<double>()*sample/32;
                const auto radial=sun*std::sin(angle)+
                    (tangent*std::cos(azimuth)+side*std::sin(azimuth))*std::cos(angle);
                const auto local=glm::vec3(glm::transpose(earthFrame)*radial);
                const auto geography=PlanetTerrain::EarthGeography(local,false);
                if(std::abs(local.y)>.8f || geography.y<.98f || geography.x>-200.f)continue;
                const auto towardsSun=glm::normalize(sun-radial*std::sin(angle));
                starSystem.camera=earth+radial*(Astronomy::earthRadiusAu+8.0/Astronomy::metresPerAu);
                cameraFront=glm::vec3(towardsSun*std::cos(angle)-radial*std::sin(angle));
                cameraUp=glm::vec3(radial);
                fieldOfView=55;
                sceneCacheValid=false;
                capture(elevation<10?"earth-water-sunrise-filtered":"earth-water-high-sun-filtered");
                break;
            }
        }
        starSystem.SetEarthClouds(true);
        for(double elevation:{1.0,5.0,12.0}){
            const auto up=sun*std::sin(glm::radians(elevation))+tangent*std::cos(glm::radians(elevation));
            const auto toward=glm::normalize(sun-up*glm::dot(sun,up));
            starSystem.camera=earth+up*(Astronomy::earthRadiusAu+12/Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(toward+up*.34));
            cameraUp=glm::vec3(up);fieldOfView=64;
            sceneCacheValid=false;
            capture(("earth-cloud-sunrise-"+std::to_string(static_cast<int>(elevation))).c_str());
        }
        const double coastalAngle=glm::radians(7.0);
        const auto coastalUp=sun*std::sin(coastalAngle)+tangent*std::cos(coastalAngle);
        const auto coastalSun=glm::normalize(sun-coastalUp*glm::dot(sun,coastalUp));
        const auto coastalSide=glm::cross(coastalUp,coastalSun);
        starSystem.camera=earth+coastalUp*(Astronomy::earthRadiusAu+8/Astronomy::metresPerAu);
        cameraFront=glm::vec3(glm::normalize(coastalSun+coastalSide*.40+coastalUp*.34));
        cameraUp=glm::vec3(coastalUp);
        starSystem.SetWeather(1,0);
        sceneCacheValid=false;
        capture("earth-sunrise-oblique-cloud-reflection");
        starSystem.SetEarthClouds(false);
        sceneCacheValid=false;
        capture("earth-sunrise-oblique-clear-sky");
        starSystem.SetEarthClouds(true);
        sceneCacheValid=false;
        exposureEv=2;
        capture("earth-sunrise-oblique-bright");
        exposureEv=0;
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::HardwareRaysAvailable()){
            NativeDX12::SetHardwareRays(true);
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
            sceneCacheValid=false;
            capture("earth-sunrise-oblique-ray-traced");
            if(NativeDX12::DlssAvailable()){
                NativeDX12::SetDlssMode(NativeDX12::DlssMode::Balanced);
                sceneCacheValid=false;
                capture("earth-sunrise-oblique-dlss-balanced");
            }
            NativeDX12::SetHardwareRays(false);
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
        }
#endif
        starSystem.SetWeather(1,1);
        starSystem.SetEarthClouds(false);
        const double sunElevation=glm::radians(23.0);
        const auto dayUp=sun*std::sin(sunElevation)+tangent*std::cos(sunElevation);
        const auto towardSun=glm::normalize(sun-dayUp*std::sin(sunElevation));
        starSystem.camera=earth+dayUp*(Astronomy::earthRadiusAu+3500/Astronomy::metresPerAu);
        cameraFront=glm::vec3(glm::normalize(towardSun+dayUp*.11));
        cameraUp=glm::vec3(dayUp);
        SyncCameraAngles();
        hdrMode=false;
        sceneCacheValid=false;
        KeyCallback(window,1203,0,GLFW_PRESS,0);
        const auto manual=capture("earth-atmosphere-exposure-manual");
        KeyCallback(window,1202,0,GLFW_PRESS,0);
        const auto automatic=capture("earth-atmosphere-exposure-auto");
        exposureEv=-1;
        const auto biased=capture("earth-atmosphere-exposure-auto-minus-one");
        exposureEv=0;
        int exposureWidth,exposureHeight;
        glfwGetFramebufferSize(window,&exposureWidth,&exposureHeight);
        const auto meanLinear=[](const std::vector<unsigned char>& pixels,int width,int height,int rowMin,int rowMax){
            double sum=0;
            int count=0;
            const auto linear=[](unsigned char value){
                const double encoded=value/255.;
                return encoded<=.04045?encoded/12.92:std::pow((encoded+.055)/1.055,2.4);
            };
            for(int y=rowMin*height/100;y<rowMax*height/100;y+=3)
                for(int x=width/5;x<width*2/5;x+=3){
                    const auto i=(static_cast<std::size_t>(y)*width+x)*3;
                    sum+=.2126*linear(pixels[i])+.7152*linear(pixels[i+1])+.0722*linear(pixels[i+2]);
                    ++count;
                }
            return sum/count;
        };
        const auto patch=[&](const auto& pixels,int first,int last){
            return meanLinear(pixels,exposureWidth,exposureHeight,first,last);
        };
        const auto autoSky=patch(automatic,66,86),autoGround=patch(automatic,8,25);
        const auto skyGain=autoSky/patch(manual,66,86),groundGain=autoGround/patch(manual,8,25);
        const auto skyBias=patch(biased,66,86)/autoSky,groundBias=patch(biased,8,25)/autoGround;
        std::cout<<"Earth local exposure: auto/manual sky="<<skyGain<<"; terrain="<<groundGain
            <<"; -1 EV sky="<<skyBias<<"; terrain="<<groundBias<<"\n";
        if(skyGain<.80 || std::abs(groundGain-skyGain)>.08 ||
            std::abs(skyBias-.5)>.075 || std::abs(groundBias-.5)>.075)fail();
        const char* probeVertex=R"(#version 330 core
void main(){
    vec2 corner=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
    gl_Position=vec4(corner*2.0-1.0,0,1);
})";
        const auto probeFragment=std::string("#version 330 core\n")+Atmosphere::SunlightShaderFunctions()+R"(
out vec4 color;
void main(){
    int sampleColumn=int(gl_FragCoord.x);
    float solarElevation=sampleColumn==0?1.0:sampleColumn==2?-.06:.10;
    int model=sampleColumn==3?0:sampleColumn==4?2:1;
    color=vec4(surfaceSunlight(model,model==2?3389.5:6371.0,0.0,solarElevation),1);
})";
        const auto probe=compileShaderProgram(probeVertex,probeFragment.c_str());
        if(probe){
            unsigned texture,fbo,vao;
            glGenTextures(1,&texture);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,5,1,0,GL_RGBA,GL_FLOAT,nullptr);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
            glGenVertexArrays(1,&vao);glBindVertexArray(vao);
            glViewport(0,0,5,1);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
            glUseProgram(probe);glDrawArrays(GL_TRIANGLES,0,3);
            std::array<glm::vec4,5> transmission{};
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,transmission.data());
            const auto noon=glm::vec3(transmission[0]),low=glm::vec3(transmission[1]),mars=glm::vec3(transmission[4]);
            std::cout<<"Surface solar transmission R/B: high="<<noon.r/noon.b<<"; low="<<low.r/low.b
                <<"; Mars low="<<mars.r/mars.b<<"\n";
            if(noon.b<.70f || low.r>=noon.r || low.r/low.b<2.f*noon.r/noon.b ||
                glm::length(glm::vec3(transmission[2]))>.001f ||
                glm::distance(glm::vec3(transmission[3]),glm::vec3(1))>.001f || mars.b<=mars.r)fail();
            glBindFramebuffer(GL_FRAMEBUFFER,0);glBindVertexArray(0);
            glDeleteVertexArrays(1,&vao);glDeleteFramebuffers(1,&fbo);glDeleteTextures(1,&texture);glDeleteProgram(probe);
        }else fail();
        std::cout<<"Earth atmosphere checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::City){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;hdrMode=true;
        starSystem.SetEarthClouds(false);
        const auto city=navigationCatalog.Find("NYC",simulationTime);
        if(city.size()!=1 || !city[0].city){std::cerr<<"New York City missing from the finder\n";fail();return success;}
        for(const auto* name:{"Manhattan","The Bronx","Brooklyn","Queens","Staten Island"}){
            const auto results=navigationCatalog.Find(name,simulationTime);
            if(results.empty() || !results.front().city)fail();
        }
        double best=-2;
        for(int hour=0;hour<24;++hour){
            const double time=hour*3600.;
            const auto frame=starSystem.WeatherFrame(2,time);
            const double illumination=glm::dot(frame*city[0].surfaceNormal,glm::normalize(-starSystem.Position(2,time)));
            if(illumination>best){best=illumination;simulationTime=time;}
        }
        const auto warm=[&](){
            sceneCacheValid=false;
            for(int frame=0;frame<35;++frame){
                float elapsed=.016f;Update(elapsed);
                if(!starSystem.CityNeedsFrame())break;
            }
        };
        ActivateNavigation(NavigationPanel::Action::Go,city[0]);warm();capture("new-york-city-skyline");
        const auto skyline=starSystem.VisibleCityTiles();
        const auto footprints=starSystem.CityBuildingFootprints();
        if(skyline<12 || footprints<1000000 || starSystem.CityNeedsFrame())fail();

        const double lat=glm::radians(40.7577),lon=glm::radians(-73.9856);
        const glm::dvec3 street(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        const auto earthFrame=starSystem.WeatherFrame(2,simulationTime);
        const auto up=earthFrame*street,centre=starSystem.Position(2,simulationTime);
        const auto north=glm::normalize(glm::dvec3(0,1,0)-street*street.y);
        cameraFront=glm::vec3(glm::normalize(earthFrame*north+up*.15));cameraUp=glm::vec3(up);
        const auto ground=PlanetTerrain::EarthGeography(glm::vec3(street));
        starSystem.camera=centre+up*(Astronomy::earthRadiusAu+(ground.x+8)/Astronomy::metresPerAu);
        warm();capture("new-york-city-street");
        const auto detailed=starSystem.DetailedCityTiles();
        if(!detailed || ground.y>.5f)fail();
        starSystem.camera=centre+up*(Astronomy::earthRadiusAu+1550/Astronomy::metresPerAu);
        cameraFront=glm::vec3(glm::normalize(earthFrame*north-up*.72));
        warm();capture("new-york-city-distance-lod");
        if(starSystem.DetailedCityTiles()!=0 || starSystem.VisibleCityTiles()<10)fail();
        std::cout<<"NYC footprints="<<footprints<<"; skyline tiles="<<skyline<<"; street detail tiles="<<detailed
            <<"; detail radius="<<NewYorkCity::detailMetres<<" m; distant detail tiles="<<starSystem.DetailedCityTiles()<<"\n";
        const auto sf=navigationCatalog.Find("SF",simulationTime);
        if(sf.size()!=1 || sf.front().name!="San Francisco" || !sf.front().city){fail();return false;}
        const auto citySun=[&](double time){
            return glm::dot(starSystem.WeatherFrame(2,time)*sf.front().surfaceNormal,
                            glm::normalize(-starSystem.Position(2,time)));
        };
        for(int hour=0;hour<24;++hour)if(citySun(hour*3600.)>citySun(simulationTime))simulationTime=hour*3600.;
        const auto visit=[&](const char* name,const char* file){
            const auto destinations=navigationCatalog.Find(name,simulationTime);
            if(destinations.empty() || !destinations.front().city){std::cerr<<"Missing "<<name<<"\n";fail();return;}
            ActivateNavigation(NavigationPanel::Action::Go,destinations.front());
            warm();capture(file);
            if(starSystem.CityNeedsFrame())fail();
        };
        visit("SF","sf-skyline");
        const auto sfTiles=starSystem.VisibleCityTiles();const auto sfParts=starSystem.SanFranciscoFootprints();
        if(sfTiles<12 || sfParts<170000)fail();
        visit("Golden Gate Bridge","sf-golden-gate");
        visit("Bay Bridge","sf-bay-bridge");
        visit("Ferry Building","sf-ferry");
        visit("Twin Peaks","sf-twin-peaks");
        visit("San Francisco City Hall","sf-city-hall");
        visit("Transamerica Pyramid","sf-pyramid");
        visit("Salesforce Tower","sf-salesforce");
        visit("Coit Tower","sf-coit");
        // Verify the navigable waterway, the high ground and a street-level LOD transition.
        const auto cityPoint=[](double latitude,double longitude){
            const double lat=glm::radians(latitude),lon=glm::radians(longitude);
            return glm::dvec3(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        };
        // The shared western anchorage is a concrete island. Sample the open span,
        // 200 m northeast along the bridge axis, rather than the anchor itself.
        const auto bay=PlanetTerrain::EarthGeography(cityPoint(37.79956,-122.37638));
        const auto gate=PlanetTerrain::EarthGeography(cityPoint(37.81973,-122.47850));
        const auto peaks=PlanetTerrain::EarthGeography(cityPoint(37.75444,-122.44639));
        if(bay.y<.5 || gate.y<.5 || peaks.x<240 || peaks.x>300)fail();
        const auto market=cityPoint(37.788721152,-122.402065729);
        const auto streetUp=starSystem.WeatherFrame(2,simulationTime)*market;
        const auto streetEast=glm::normalize(glm::cross(starSystem.WeatherFrame(2,simulationTime)[1],streetUp));
        const auto groundLevel=PlanetTerrain::EarthGeography(glm::vec3(market));
        starSystem.camera=starSystem.Position(2,simulationTime)+streetUp*
            (Astronomy::earthRadiusAu+(groundLevel.x+4)/Astronomy::metresPerAu);
        cameraUp=glm::vec3(streetUp);
        cameraFront=glm::normalize(glm::vec3(streetEast+glm::cross(streetUp,streetEast))+cameraUp*.24f);
        warm();capture("sf-street");
        if(!starSystem.DetailedCityTiles() || groundLevel.y>.5f)fail();
        const auto sfFrame=NewYorkCity::Frame(NewYorkCity::City::SanFrancisco);
        const auto localEarth=starSystem.WeatherFrame(2,simulationTime)*sfFrame;
        const auto sfCentre=starSystem.Position(2,simulationTime);
        starSystem.camera=sfCentre+(localEarth[1]*(Astronomy::earthRadiusAu*Astronomy::metresPerAu+12800.)
            +localEarth[2]*650.)/Astronomy::metresPerAu;
        cameraUp=glm::vec3(-localEarth[2]);cameraFront=glm::vec3(-localEarth[1]);
        warm();capture("sf-overhead");
        if(starSystem.DetailedCityTiles()!=0 || starSystem.DistantSanFranciscoBuildings()<130000)fail();
        const auto uploads=starSystem.SanFranciscoInstanceUploads();
        warm(); // Force a new scene draw with exactly the same visible tiles.
        if(!uploads || starSystem.SanFranciscoInstanceUploads()!=uploads)fail();
        std::cout<<"SF distant instances="<<starSystem.DistantSanFranciscoBuildings()
            <<" repeat uploads="<<starSystem.SanFranciscoInstanceUploads()-uploads
            <<" Twin Peaks elevation="<<peaks.x<<" water at both bridges="<<bay.y<<","<<gate.y<<"\n";
        // Enter from above midspan, run across the traffic lanes and keep
        // pressing against the railing. Then repeat the crossing in freecam.
        {
            constexpr double x=-5191.21,z=-4986.51,r=6371000.;
            const auto radial=glm::normalize(glm::dvec3(x,std::sqrt(r*r-x*x-z*z),z));
            const auto across=glm::normalize(glm::dvec3(1,0,-.109));
            starSystem.SelectPlanet(2);
            starSystem.camera=sfCentre+localEarth*radial*((r+110.)/Astronomy::metresPerAu);
            cameraUp=glm::vec3(localEarth*radial);
            cameraFront=glm::vec3(localEarth*across);
            ToggleAstronaut();
            if(!astronaut.active || !starSystem.IsLanded()){fail();return false;}
            const auto origin=starSystem.LandingAnchor().direction;
            auto travelled=[&](){return glm::dot(starSystem.LandingAnchor().direction-origin,sfFrame*across)*r;};
            cameraFront=glm::vec3(localEarth*across);
            for(int i=0;i<225;++i)MoveAstronaut({0,0,1},true,1.f/60);
            const double suit=travelled(),height=astronaut.Height();
            if(suit<8.8 || suit>9.45 || height<75 || height>77 || astronaut.SwimmingFully())fail();
            // Back the camera into the rail. The opposite direction should
            // immediately be clear and neither query may move the avatar.
            const auto datum=starSystem.Planets()[2].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            const auto pivot=starSystem.LandingAnchor().direction*(datum+height+.11);
            const auto boom=sfFrame*across*4.1;
            const auto blocked=SuitCameraFraction(2,pivot,boom);
            const auto clear=SuitCameraFraction(2,pivot,-boom);
            std::cout<<"Bridge camera travel toward rail="<<blocked*4.1<<" m, away="<<clear*4.1<<" m\n";
            if(blocked>.3 || clear<.99 || travelled()!=suit)fail();
            cameraFront=-glm::vec3(localEarth*across);
            capture("sf-suit-camera-rail");
            cameraFront=glm::vec3(localEarth*across);
            ToggleAstronaut();
            starSystem.MoveOnSurface((localEarth*across)*(4./Astronomy::metresPerAu),0,cameraFront,cameraUp);
            if(astronaut.active || travelled()<suit+3.99)fail();
            std::cout<<"Golden Gate suit travelled="<<suit<<" height="<<height
                     <<" freecam continued="<<travelled()-suit<<"\n";
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        }
        // Exercise narrow waterways where a coarse elevation sample or the
        // near-shore shelf used to leave the suit standing on the bottom.
        const auto swimAt=[&](const char* name,double latitude,double longitude){
            const auto point=cityPoint(latitude,longitude);
            const auto frame=starSystem.WeatherFrame(2,simulationTime);
            const auto radial=frame*point;
            starSystem.SelectPlanet(2);
            starSystem.camera=starSystem.Position(2,simulationTime)+radial*(Astronomy::earthRadiusAu+3./Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);
            cameraFront=glm::vec3(frame*glm::normalize(glm::dvec3(0,1,0)-point.y*point));
            ToggleAstronaut();
            if(!astronaut.active || !starSystem.IsLanded()){fail();return;}
            const auto column=starSystem.LandingWaterDepth();
            const auto start=starSystem.LandingAnchor().direction;
            if(column<3.4 || !astronaut.SwimmingFully())fail();
            const auto datum=starSystem.Planets()[2].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            if(!SurfacePlacementAllowed(6) || SurfacePlacementAllowed(0) ||
               std::abs(PropFloorRadius(2,start)-datum-starSystem.LandingFloor(start))>.001)fail();
            for(int i=0;i<120;++i)MoveAstronaut({0,1,0},false,1.f/60);
            const auto dive=astronaut.depth;
            if(dive<1.5 || column-dive<1.14)fail();
            for(int i=0;i<150;++i)MoveAstronaut({0,-1,0},false,1.f/60);
            if(astronaut.depth>.01 || !astronaut.SwimmingFully())fail();
            for(int i=0;i<45;++i)MoveAstronaut({0,0,1},false,1.f/60);
            const double travel=glm::distance(start,starSystem.LandingAnchor().direction)*6371000.;
            std::cout<<name<<" water="<<column<<" dive="<<dive<<" swim travel="<<travel<<" m\n";
            if(travel<.25 || !astronaut.SwimmingFully())fail();
            ToggleAstronaut();
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        };
        swimAt("East River",40.717,-73.969);
        swimAt("East River north",40.740,-73.966);
        swimAt("San Francisco waterfront",37.811,-122.410);
        {
            // Sea Cliff transect from dry land through the surf. Exercise
            // gameplay as well as the city atlas and the underwater pass.
            const auto coast=cityPoint(37.787320,-122.49653);
            const auto rotation=starSystem.WeatherFrame(2,simulationTime);
            const auto radial=rotation*coast;
            const auto seaward=rotation*glm::normalize(glm::dvec3(0,1,0)-coast.y*coast);
            starSystem.SelectPlanet(2);
            starSystem.camera=starSystem.Position(2,simulationTime)+radial*(Astronomy::earthRadiusAu+20./Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);
            cameraFront=glm::vec3(seaward);
            ToggleAstronaut();
            if(!astronaut.active || !starSystem.IsLanded() || astronaut.SwimmingFully()){fail();return false;}
            cameraFront=glm::vec3(seaward);
            const auto start=starSystem.LandingAnchor().direction;
            // Keep swimming after entering deep water, even on a steep shore.
            for(int i=0;i<4800 && (starSystem.LandingWaterDepth()<3.5 ||
                    glm::distance(start,starSystem.LandingAnchor().direction)*6371000. < 15.);++i)
                MoveAstronaut({0,0,1},true,1.f/60);
            const auto distance=glm::distance(start,starSystem.LandingAnchor().direction)*6371000.;
            const auto depth=starSystem.LandingWaterDepth();
            std::cout<<"Sea Cliff distance="<<distance<<" water="<<depth<<" swim="<<astronaut.SwimmingFully()<<"\n";
            if(distance<12 || depth<3.4 || !astronaut.SwimmingFully())fail();
            const auto checkSwimLook=[&]{
                const auto& anchor=starSystem.LandingAnchor();
                for(bool helmet:{false,true}){
                    astronaut.firstPerson=helmet;
                    for(float pitch:{-2.f,0.f,2.f}){
                        const auto aim=glm::normalize(glm::vec3(seaward)+cameraUp*pitch);
                        auto look=aim;
                        astronaut.Follow(look,cameraUp,LandingFrame(),LandingWater(),anchor.DescentMetres(),
                            anchor.radiusAu,1.f/60,[](glm::dvec3,glm::dvec3){return 1.;});
                        if(glm::distance(look,aim)>1e-5f)fail();
                    }
                }
                astronaut.firstPerson=false;
            };
            checkSwimLook();
            cameraFront=glm::normalize(-glm::vec3(seaward)-cameraUp*.15f);
            capture("sf-swim");
            for(int i=0;i<230;++i)MoveAstronaut({0,1,0},false,1.f/60);
            const double clearance=starSystem.LandingWaterDepth()-astronaut.depth;
            std::cout<<"Sea Cliff dive="<<astronaut.depth<<" bottom clearance="<<clearance<<"\n";
            if(astronaut.depth<2 || clearance<1.14 || clearance>1.20)fail();
            checkSwimLook();
            const auto previousRange=astronaut.range;
            astronaut.range=2.6f;
            cameraFront=glm::normalize(glm::vec3(seaward)-cameraUp*.32f);
            capture("sf-dive");
            astronaut.range=previousRange;
            astronaut.firstPerson=true;
            cameraFront=glm::normalize(glm::vec3(seaward)-cameraUp*.55f);
            capture("sf-seabed");
            astronaut.firstPerson=false;
            for(int i=0;i<210;++i)MoveAstronaut({0,-1,0},false,1.f/60);
            if(astronaut.depth>.01 || !astronaut.SwimmingFully())fail();
            ToggleAstronaut();
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        }
        simulationTime+=43200;
        visit("SF","sf-night");
        simulationTime-=43200;
        starSystem.SetEarthClouds(true);
        for(bool ny:{true,false}){
            ActivateNavigation(NavigationPanel::Action::Go,ny?city.front():sf.front());
            cockpitView=true;
            ToggleShip(false,true,ny?Multiplayer::MeridianHull:Multiplayer::VesperaHull);
            if(!pilot.Active() || pilot.grounded || cabin.walking)return false;
            warm();capture(ny?"nyc-meridian-cockpit":"sf-vespera-cockpit");
            if(renderedSceneScale>=1.f || starSystem.VisibleCityTiles()<12)fail();
            cockpitView=false;fieldOfView=54.f;
            warm();capture(ny?"nyc-meridian-chase":"sf-vespera-chase");
            LeaveAstronaut();
        }
        std::cout<<"SF parts="<<sfParts<<" skyline tiles="<<sfTiles<<"\n";
        std::cout<<"City checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::Circuits){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;hdrMode=true;
        starSystem.SetEarthClouds(false);
        const auto entries=navigationCatalog.Find("F1",simulationTime);
        for(unsigned i=0;i<Racing::count;++i){
            const auto& site=EarthWonders::circuits[i];
            const auto& track=Racing::tracks[i];
            auto entry=std::find_if(entries.begin(),entries.end(),[&](const auto& e){
                return e.earthWonder==int(EarthWonders::firstCircuit+i);
            });
            if(entry==entries.end()){std::cerr<<"Missing "<<site.name<<"\n";fail();continue;}
            const auto path=Racing::Centerline(track);
            double lap=0;
            for(size_t j=0;j<path.size();++j){
                const auto p=path[j];
                lap+=glm::length(path[(j+1)%path.size()]-p);
                const auto dir=glm::normalize(site.Frame()*glm::dvec3(p.x,6371008.4,p.y));
                const auto surface=PlanetTerrain::EarthGeography(glm::vec3(dir),true);
                if(std::abs(surface.x-track.elevation)>.01 || surface.y>.01 || surface.z>.01)fail();
            }
            if(!std::isfinite(lap) || std::abs(lap-track.lap)>track.lap*.015)fail();
            double best=-2;
            for(int hour=0;hour<24;++hour){
                const double date=hour*3600.;
                const double light=glm::dot(starSystem.WeatherFrame(2,date)*site.Direction(),glm::normalize(-starSystem.Position(2,date)));
                if(light>best){best=light;simulationTime=date;}
            }
            ActivateNavigation(NavigationPanel::Action::Go,*entry);
            // Place the production fleet on the grid and test wheel support
            // against the same Earth samples as the suit and landing patch.
            const auto& earth=starSystem.Planets()[2];
            const double radius=earth.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            const auto frame=site.Frame();
            const auto f=glm::normalize(frame*glm::dvec3(path[1].x,0,path[1].y));
            const auto up=frame[1],right=glm::cross(up,f);
            const auto ground=[&](glm::dvec3 n){return radius+PlanetTerrain::EarthGeography(glm::vec3(n),true).x;};
            for(int j=0;j<Formula::count;++j){
                auto& car=surfaceVehicles[j];
                car.model=Formula::first+j;car.system=-2;car.body=2;car.seed=earth.seed;
                const auto dir=glm::normalize(up*radius+right*(j%2?3.:-3.)-f*(4.+j*5.));
                car.Spawn(car.model,dir*ground(dir),glm::dmat3(right,up,f),glm::dvec3(Fleet::models[car.model].halfSize));
                auto moving=car;
                for(int t=0;t<114;++t)moving.Advance(1./60,9.81,{0,1},false,ground);
                if(!moving.grounded || !(glm::dot(moving.velocity,f)>9.) || glm::dot(moving.axes[1],up)<.98)fail();
                for(int t=0;t<150;++t)moving.Advance(1./60,9.81,{},true,ground);
                if(!(glm::length(moving.velocity)<.1))fail();
            }
            sceneCacheValid=false;
            capture(site.key);
            for(int j=0;j<Formula::count;++j)surfaceVehicles[j]={};
            SurfaceCollision barrier(up*(radius+track.elevation+.55),right*14.,1.);
            starSystem.GatherSuitContacts(2,barrier,false,false);
            if(glm::length(barrier.SlideMetres())>13.9)fail();
            std::cout<<site.name<<"  "<<lap<<" m, target "<<track.lap<<" m, depth "<<DepthBelowWater()<<" m\n";
            if(DepthBelowWater()>0 || !inStarSystem || activeSystemTarget!=-2 || starSystem.VisibleCircuit()!=int(i))fail();
        }
        return success;
    }
    if(check==RenderCheck::Wonders){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;hdrMode=true;
        starSystem.camera={0,8.5,6};
        cameraFront=glm::normalize(glm::vec3(-starSystem.camera));cameraUp={0,1,0};
        const auto beltWithoutOrbits=capture("asteroid-belt-orbits-off");
        const auto markerCount=starSystem.DrawnAsteroidMarkers();
        KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,0);
        const auto beltWithOrbits=capture("asteroid-belt-orbits-on");
        if(!trajectories || starSystem.DrawnAsteroidMarkers()!=markerCount || beltWithoutOrbits==beltWithOrbits)fail();
        KeyCallback(window,GLFW_KEY_F2,0,GLFW_PRESS,0);
        capture("asteroid-belt-orbits-off-again");
        std::cout<<"Asteroid markers after F2 on/off: "<<starSystem.DrawnAsteroidMarkers()<<" (initially "<<markerCount<<")\n";
        if(trajectories || markerCount!=4096 || starSystem.DrawnAsteroidMarkers()!=markerCount)fail();
        // Look through Jupiter toward the belt. Isolate the post-optics guides
        // on black so a single dot inside the silhouette is measurable.
        {
            const auto savedCamera=starSystem.camera;
            const auto jupiter=starSystem.Position(4,simulationTime);
            const auto outward=glm::normalize(jupiter);
            starSystem.camera=jupiter+outward*(3*starSystem.Planets()[4].radiusEarth*Astronomy::earthRadiusAu);
            const glm::vec3 front(-outward);
            int width,height;
            glfwGetFramebufferSize(window,&width,&height);
            const float aspect=float(width)/height;
            const auto guides=[&](const char* name,bool withPlanet){
                return capture(name,false,[&]{
                    // Exercise different scene and display resolutions.
                    glViewport(0,0,width/2,height/2);
                    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
                    optics.BeginFrame();
                    glClearColor(0,0,0,0);
                    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                    if(withPlanet)starSystem.Render(55,aspect,front,cameraUp,simulationTime,false);
                    glBindFramebuffer(GL_FRAMEBUFFER,0);
                    glViewport(0,0,width,height);
                    glClear(GL_COLOR_BUFFER_BIT);
                    starSystem.RenderOverlays(55,aspect,front,cameraUp,simulationTime,false,false,0,optics.SceneDepthTexture());
#ifdef RENDER_ENGINE_DX12
                    NativeDX12::PresentScene();
#else
                    glfwSwapBuffers(window);
#endif
                });
            };
            const auto clear=guides("belt-clear-sky",false);
            const auto blocked=guides("belt-behind-jupiter",true);
            int hidden=0,leaks=0,visible=0;
            for(int y=0;y<height;++y)for(int x=0;x<width;++x){
                const int i=3*(y*width+x);
                const float r=glm::length(glm::vec2(x+.5f-width*.5f,y+.5f-height*.5f))/height;
                if(r<.27f){
                    hidden+=clear[i]>10;
                    leaks+=blocked[i]>10;
                }else if(r>.39f && blocked[i]>10)++visible;
            }
            std::cout<<"Guide occlusion: behind="<<hidden<<", leaked="<<leaks<<", outside="<<visible<<"\n";
            if(hidden<10 || leaks || visible<10)fail();
            starSystem.camera=savedCamera;
            sceneCacheValid=false;
        }
        const auto group=navigationCatalog.Find("Wonders of the World",simulationTime);
        const auto parent=navigationCatalog.Object(-2,2,simulationTime);
        const auto children=navigationCatalog.Children(parent,simulationTime);
        if(group.size()!=EarthWonders::sites.size() || navigationCatalog.Find("Pyrimids",simulationTime).empty())fail();
        const auto daylight=[&](const EarthWonders::Site& site){
            double bestLight=-2;
            for(int hour=0;hour<24;++hour){
                const double date=hour*3600.;
                const double light=glm::dot(starSystem.WeatherFrame(2,date)*site.Direction(),glm::normalize(-starSystem.Position(2,date)));
                if(light>bestLight){bestLight=light;simulationTime=date;}
            }
        };
        for(unsigned i=0;i<EarthWonders::sites.size();++i){
            const auto& site=EarthWonders::sites[i];
            daylight(site);
            const auto matches=navigationCatalog.Find(site.name,simulationTime);
            const auto result=std::find_if(matches.begin(),matches.end(),[&](const auto& e){return e.earthWonder==static_cast<int>(i);});
            if(result==matches.end() || std::none_of(children.begin(),children.end(),[&](const auto& e){return e.key==result->key;})){
                std::cerr<<"Missing Earth navigation entry for "<<site.name<<"\n";fail();continue;
            }
            ActivateNavigation(NavigationPanel::Action::Go,*result);
            capture(site.key);
            const unsigned visible=starSystem.VisibleEarthWonders();
            const double depth=DepthBelowWater();
            std::cout<<site.name<<" visible="<<((visible>>i)&1)<<"; depth="<<depth<<" m\n";
            if(!(visible & (1u<<i)) || (site.submerged?depth<12:depth>0) || !inStarSystem || activeSystemTarget!=-2)fail();
            if(site.submerged){
                starSystem.MoveOnSurface(glm::dvec3(cameraFront)*3.0/Astronomy::metresPerAu,-1,cameraFront,cameraUp);
                sceneCacheValid=false;capture("atlantis-diving-route");
                if(!(starSystem.VisibleEarthWonders() & (1u<<i)) || DepthBelowWater()>=depth)fail();
            }
        }
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;
        starSystem.SetEarthClouds(false);
        const auto global=navigationCatalog.Find("Earth landmarks",simulationTime);
        std::set<std::string> countries;
        for(const auto& entry:global){
            const auto& site=EarthWonders::Destination(entry.earthWonder);
            countries.insert(site.aliases);
        }
        std::cout<<"Earth landmarks: "<<global.size()<<" model destinations in "<<countries.size()<<" countries and jurisdictions\n";
        if(global.size()!=std::size(EarthWonders::landmarks) || countries.size()!=global.size() || global.size()<195)fail();
        for(const char* name:{"France","United States","United Arab Emirates","Australia",
                             "Brazil","Ethiopia","United Kingdom","Italy","Saudi Arabia"}){
            const auto result=navigationCatalog.Find(name,simulationTime);
            const auto found=std::find_if(result.begin(),result.end(),[&](const auto& entry){
                return entry.earthWonder>=static_cast<int>(EarthWonders::sites.size()+EarthWonders::wallViews.size()) &&
                    std::string_view(EarthWonders::Destination(entry.earthWonder).aliases)==name;
            });
            if(found==result.end()){fail();continue;}
            const auto& site=EarthWonders::Destination(found->earthWonder);
            daylight(site);
            ActivateNavigation(NavigationPanel::Action::Go,*found);
            capture(site.key);
            std::cout<<site.name<<" meshes="<<starSystem.VisibleEarthLandmarks()<<" depth="<<DepthBelowWater()<<" m\n";
            if(starSystem.VisibleEarthLandmarks()!=1 || DepthBelowWater()>0)fail();
        }
        for(const auto& site:EarthWonders::wallViews){
            daylight(site);
            const auto result=navigationCatalog.Find(site.name,simulationTime);
            if(result.empty() || result.front().name!=site.name){fail();continue;}
            ActivateNavigation(NavigationPanel::Action::Go,result.front());
            for(int i=0;i<8;++i){float dt=.016f;Update(dt);}
            capture(site.key);
            std::cout<<site.name<<" rendered tiles="<<starSystem.VisibleGreatWallTiles()<<"\n";
            if(!starSystem.VisibleGreatWallTiles() || starSystem.EarthWondersNeedFrame())fail();
        }
        const auto mosque=navigationCatalog.Find("Omar Ali Saifuddien Mosque",simulationTime);
        if(mosque.empty())fail();
        else{
            const auto& site=EarthWonders::Destination(mosque.front().earthWonder);
            daylight(site);
            ActivateNavigation(NavigationPanel::Action::Go,mosque.front());
            const auto day=capture("earth-landmark-daylight");
            double lowest=1;
            for(int hour=0;hour<24;++hour){
                const double date=hour*3600.;
                const double sun=glm::dot(starSystem.WeatherFrame(2,date)*site.Direction(),glm::normalize(-starSystem.Position(2,date)));
                if(sun<lowest){lowest=sun;simulationTime=date;}
            }
            ActivateNavigation(NavigationPanel::Action::Go,mosque.front());
            const auto night=capture("earth-landmark-night-lights");
            int w,h;glfwGetFramebufferSize(window,&w,&h);
            size_t amber=0;
            double dayLight=0,nightLight=0;
            for(int y=h/4;y<h*3/4;++y)for(int x=w/4;x<w*3/4;++x){
                const auto p=(static_cast<size_t>(y)*w+x)*3;
                amber+=night[p]>145 && night[p]-night[p+1]>20 && night[p+1]-night[p+2]>12;
                dayLight+=day[p+1];nightLight+=night[p+1];
            }
            std::cout<<"Landmark solar response: night/day luminance proxy="<<nightLight/dayLight
                <<"; warm night pixels="<<amber<<"\n";
            if(lowest>-.1 || nightLight>=dayLight*.8 || amber<50 || starSystem.VisibleEarthLandmarks()!=1)fail();
#ifdef RENDER_ENGINE_DX12
            if(NativeDX12::HardwareRaysAvailable()){
                NativeDX12::SetHardwareRays(true);NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
                sceneCacheValid=false;
                const auto lit=capture("earth-landmark-night-ray-traced-gi");
                size_t spill=0;
                for(int y=h/15;y<h/5;++y)for(int x=w/5;x<w*4/5;++x){
                    const auto p=(static_cast<size_t>(y)*w+x)*3;
                    spill+=night[p]<38 && lit[p]-night[p]>8 && lit[p]>lit[p+2]+4;
                }
                std::cout<<"DXR landmark light spill: brighter warm ground pixels="<<spill<<"\n";
                if(spill<500)fail();
                NativeDX12::SetHardwareRays(false);
            }
#endif
        }
        const auto liberty=navigationCatalog.Find("Statue of Liberty",simulationTime);
        if(liberty.empty())fail();
        else{
            const auto& site=EarthWonders::Destination(liberty.front().earthWonder);
            double darkest=1;
            for(int hour=0;hour<24;++hour){
                const double date=hour*3600.;
                const double sun=glm::dot(starSystem.WeatherFrame(2,date)*site.Direction(),glm::normalize(-starSystem.Position(2,date)));
                if(sun<darkest){darkest=sun;simulationTime=date;}
            }
            starSystem.SetWeatherEnabled(false);
            ActivateNavigation(NavigationPanel::Action::Go,liberty.front());
            const auto picture=capture("liberty-night-floodlights");
            int w,h;glfwGetFramebufferSize(window,&w,&h);
            size_t copper=0;
            for(int y=h*2/5;y<h*4/5;++y)for(int x=w/3;x<w*2/3;++x){
                const auto p=(static_cast<size_t>(y)*w+x)*3;
                copper+=picture[p+1]>60 && picture[p+1]>picture[p]+10 && picture[p+1]>picture[p+2]+5;
            }
            std::cout<<"Liberty night floodlights: visible patina pixels="<<copper<<"\n";
            if(darkest>-.1 || copper<200 || starSystem.VisibleEarthLandmarks()!=1)fail();
            starSystem.SetWeatherEnabled(true);
        }
        if(!mosque.empty()){
            starSystem.SetEarthClouds(true);
            const auto& site=EarthWonders::Destination(mosque.front().earthWonder);
            const auto eye=site.Direction()*(Astronomy::earthRadiusAu+site.Elevation()/Astronomy::metresPerAu)
                +site.Frame()*site.viewpoint/Astronomy::metresPerAu;
            const auto direction=glm::vec3(glm::normalize(eye));
            const float height=std::max(static_cast<float>((glm::length(eye)-Astronomy::earthRadiusAu)*Astronomy::metresPerAu),
                PlanetTerrain::EarthGeography(direction,true).x+12.f);
            const auto weatherAt=[&](double date){
                return PlanetWeather::Conditions(starSystem.WeatherState(2,date),direction,height,date);
            };
            double strike=-1;
            for(int hour=0;hour<24*45 && strike<0;++hour){
                const double date=hour*3600.;
                if(glm::dot(starSystem.WeatherFrame(2,date)*site.Direction(),glm::normalize(-starSystem.Position(2,date)))>-.2 ||
                   weatherAt(date).rain<.68f)continue;
                for(int sample=0;sample<2400;++sample){
                    const double time=date+.024*sample;
                    if(weatherAt(time).flash>.32f){strike=time;break;}
                }
            }
            if(strike<0)fail();
            else{
#ifdef RENDER_ENGINE_DX12
                if(NativeDX12::HardwareRaysAvailable()){
                    NativeDX12::SetHardwareRays(true);NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
                }
#endif
                simulationTime=strike;
                ActivateNavigation(NavigationPanel::Action::Go,mosque.front());
                const auto active=capture("earth-landmark-lightning-flash");
                simulationTime=strike+.65;
                ActivateNavigation(NavigationPanel::Action::Go,mosque.front());
                const auto calm=capture("earth-landmark-lightning-after");
                int w,h;glfwGetFramebufferSize(window,&w,&h);
                size_t illuminated=0;
                for(int y=h/4;y<h*3/4;++y)for(int x=w*2/5;x<w*3/5;++x){
                    const auto p=(static_cast<size_t>(y)*w+x)*3;
                    illuminated+=active[p+2]-calm[p+2]>16;
                }
                std::cout<<"Landmark lightning: brightened surface pixels="<<illuminated<<"\n";
                if(illuminated<800)fail();
#ifdef RENDER_ENGINE_DX12
                NativeDX12::SetHardwareRays(false);
#endif
            }
        }
        std::cout<<"Earth wonder checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::Precipitation){
        Precipitation::Shelters rooms;
        const glm::mat3 axes=glm::mat3(glm::rotate(glm::mat4(1),.83f,glm::vec3(0,0,1)));
        const glm::vec3 origin(1,0,-2);
        rooms.Add(origin,axes,{-1,-1,-4},{1,1,3});
        if(!rooms.Covers(origin,.06f) || !rooms.Covers(origin+axes[1]*1.03f,.06f) ||
           rooms.Covers(origin+axes[2]*3.2f,.06f))fail();
        rooms.Clear();
        rooms.Add({},axes,{-54,6,-54},{54,12,54},50.f);
        if(rooms.Covers({0,0,0},.06f) || !rooms.Covers(axes*glm::vec3(51,9,0),.06f) ||
           rooms.Covers(axes*glm::vec3(0,9,0),.06f))fail();
        constexpr double earthRadiusMetres=Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        PlanetWeather::State stillAir;
        stillAir.climate.oceanOnly=true;
        stillAir.parameters.w=static_cast<float>(earthRadiusMetres);
        PlanetWeather::LocalConditions shower;
        shower.rain=shower.snow=.5f;
        const glm::dvec3 testEye(earthRadiusMetres+4.0,0,0);
        Precipitation::Volume still,gust;
        auto windy=shower;
        windy.wind={0,0,-12};
        for(int frame=0;frame<=120;++frame){
            const double time=frame/60.;
            still.Update(stillAir,shower,testEye,earthRadiusMetres,9.80665f,time);
            gust.Update(stillAir,windy,testEye,earthRadiusMetres,9.80665f,time);
        }
        float rainFall=0,snowFall=0,windDrift=0;
        unsigned drops=0,flakes=0;
        for(const auto& p:still.Particles()){
            if(p.position.y< -4.01f || p.position.y>Precipitation::top ||
                glm::length(glm::vec2(p.position.x,p.position.z))>Precipitation::radius)fail();
            if(p.snow){snowFall-=p.velocity.y;++flakes;}
            else{rainFall-=p.velocity.y;++drops;}
        }
        for(const auto& p:gust.Particles())windDrift+=p.velocity.x;
        const auto stillFrame=still.Particles();
        still.Update(stillAir,shower,testEye,earthRadiusMetres,9.80665f,2);
        if(still.Particles().size()!=stillFrame.size() ||
            !std::equal(still.Particles().begin(),still.Particles().end(),stillFrame.begin(),stillFrame.end(),
                [](const auto& a,const auto& b){return a.position==b.position && a.velocity==b.velocity;}))fail();
        if(!drops || !flakes || !still.Impacts() || rainFall/drops<=snowFall/flakes*3 ||
            gust.Particles().empty() || windDrift/gust.Particles().size()<3)fail();
        std::cout<<"Precipitation physics: surface impacts="<<still.Impacts()
            <<"; rain drops="<<drops<<"; snowflakes="<<flakes<<"\n";
        still.Update(stillAir,{},testEye,earthRadiusMetres,9.80665f,2);
        if(!still.Particles().empty())fail();
        const auto terrainMesh=PlanetTerrain::SurfaceLodVertices(earthRadiusMetres);
        std::map<std::array<float,4>,unsigned> edgeUse;
        for(std::size_t i=0;i<terrainMesh.size();i+=3){
            const auto ab=terrainMesh[i+1]-terrainMesh[i],ac=terrainMesh[i+2]-terrainMesh[i];
            if(ab.x*ac.y-ab.y*ac.x<=0)fail();
            for(int k=0;k<3;++k){
                auto a=terrainMesh[i+k],b=terrainMesh[i+(k+1)%3];
                if(std::tie(b.x,b.y)<std::tie(a.x,a.y))std::swap(a,b);
                ++edgeUse[{a.x,a.y,b.x,b.y}];
            }
        }
        const double patchRadius=earthRadiusMetres*std::tan(.020);
        for(const auto& [edge,count]:edgeUse){
            const glm::dvec2 a(edge[0],edge[1]),b(edge[2],edge[3]);
            const auto span=b-a;
            if(count>2 || (count==1 && glm::length(a+span*glm::clamp(-glm::dot(a,span)/glm::dot(span,span),0.,1.))<patchRadius))
                fail();
        }
        if(terrainMesh.indices.empty() || terrainMesh.size()/3>22000)fail();
        std::cout<<"Earth terrain mesh: "<<terrainMesh.size()/3<<" triangles; "
            <<terrainMesh.vertices.size()*sizeof(glm::vec2)<<" vertex bytes; "
            <<terrainMesh.indices.size()*sizeof(unsigned)<<" index bytes\n";
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;hdrMode=true;
        using SpherePoint=glm::dvec3;
        const auto normal=[](double latitude,double longitude){
            const auto lat=glm::radians(latitude),lon=glm::radians(longitude);
            return SpherePoint(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        };
        const auto localWeather=[&](SpherePoint site,double time,float height){
            const float surface=std::max(0.f,PlanetTerrain::EarthGeography(glm::vec3(site)).x);
            return PlanetWeather::Conditions(starSystem.WeatherState(2,time),glm::vec3(site),surface+height,time);
        };
        const auto setCamera=[&](SpherePoint site,double time,double height,bool towardSun){
            simulationTime=time;
            const auto earth=starSystem.Position(2,time);
            const auto rotation=starSystem.WeatherFrame(2,time);
            const auto up=rotation*site;
            const auto surface=std::max(0.f,PlanetTerrain::EarthGeography(glm::vec3(site)).x);
            starSystem.camera=earth+up*(Astronomy::earthRadiusAu+(surface+height)/Astronomy::metresPerAu);
            const auto toward= towardSun ? glm::normalize(-earth) : rotation*glm::normalize(glm::cross(SpherePoint(0,1,0),site));
            const auto tangent=glm::normalize(toward-up*glm::dot(up,toward));
            cameraFront=glm::vec3(glm::normalize(tangent+.19*up));cameraUp=glm::vec3(up);
            sceneCacheValid=false;
        };
        const auto tropical=normal(7.3,109.1),alpine=normal(27.9858,86.9239),tundra=normal(68.3,-133.7);
        double humidDate=0,tundraDate=0;
        float humidity=0;
        double tundraSun=-1;
        double rainDate=0,snowDate=0,shaftDate=0,boltDate=0,thunderDelay=0;
        float rain=0,snow=0,shaftScore=0;
        for(int step=0;step<1200;++step){
            const double time=step*1800.0;
            const auto solarUp=[&](SpherePoint n){
                return glm::dot(starSystem.WeatherFrame(2,time)*n,glm::normalize(-starSystem.Position(2,time)));
            };
            const auto warm=localWeather(tropical,time,96),cold=localWeather(alpine,time,80);
            if(warm.rain>rain && warm.snow==0 && solarUp(tropical)>.24){rain=warm.rain;rainDate=time;}
            if(cold.snow>snow && cold.rain==0 && solarUp(alpine)>.24){snow=cold.snow;snowDate=time;}
            const float sun=static_cast<float>(solarUp(tropical));
            if(warm.rain<.012f && sun>.14f && sun<.36f && warm.humidity>humidity){
                humidity=warm.humidity;humidDate=time;
            }
            if(solarUp(tundra)>tundraSun){tundraSun=solarUp(tundra);tundraDate=time;}
            const float score=warm.rain<.012f && sun>.28f && sun<.65f?1-std::abs(sun-.42f):0.f;
            if(score>shaftScore){shaftScore=score;shaftDate=time;}
        }
        if(rain<.55f || snow<.43f || shaftScore<.5f)fail();
        // Find rainy lowland away from ocean, grass and snow. Keep camera,
        // weather and exposure fixed while switching the reflection path.
        const auto& earthBody=starSystem.Planets()[2];
        const PlanetVegetation::Profile land{earthBody.seed,6371000.,earthBody.temperature,earthBody.seaLevel,true,true};
        SpherePoint plain{};
        double showerDate=0;
        float plainRain=0;
        for(int lat=-30;lat<=30 && plainRain<.78f;lat+=2){
            for(int lon=-178;lon<180 && plainRain<.78f;lon+=3){
                const auto site=normal(lat,lon);
                const auto map=PlanetTerrain::EarthGeography(glm::vec3(site),false);
                if(map.x<8 || map.x>180 || std::max(map.y,map.z)>.01f || PlanetVegetation::Sample(land,site).suitable)continue;
                for(int i=0;i<480;++i){
                    const double time=i*1800.;
                    const auto storm=localWeather(site,time,1.6f);
                    if(storm.rain<=plainRain || storm.flash>0 || storm.snow>0)continue;
                    const auto sun=glm::dot(starSystem.WeatherFrame(2,time)*site,glm::normalize(-starSystem.Position(2,time)));
                    if(sun>.20 && sun<.74){plain=site;plainRain=storm.rain;showerDate=time;}
                }
            }
        }
        if(plainRain<.55f)fail();
        else{
            setCamera(plain,showerDate,1.6,true);
            cameraFront=glm::normalize(cameraFront-.40f*cameraUp);
            SyncCameraAngles();
            starSystem.SetOceanReflections(false);
            const auto matte=capture("rain-puddles-off");
            starSystem.SetOceanReflections(true);sceneCacheValid=false;
            const auto reflected=capture("rain-puddles-ssr");
            if(matte==reflected)fail();
            std::cout<<"Rain on bare ground="<<plainRain<<", SSR changed frame="<<(matte!=reflected)<<"\n";
#ifdef RENDER_ENGINE_DX12
            checkModelRays("rain-puddles-dxr",0);
#endif
        }
        setCamera(tropical,rainDate,96,false);
        const auto rainFrame=capture("weather-tropical-rain");
        setCamera(tropical,rainDate+.18,96,false);
        if(capture("weather-tropical-rain-motion")==rainFrame)fail();
        const float rainWind=glm::length(localWeather(tropical,rainDate,96).wind);
        starSystem.SetWeather(2.4f,1);
        setCamera(tropical,rainDate,96,false);
        if(capture("weather-tropical-rain-gust")==rainFrame || glm::length(localWeather(tropical,rainDate,96).wind)<=rainWind*1.5f)fail();
        starSystem.SetWeather(1,1);
        setCamera(alpine,snowDate,80,false);
        const auto snowFrame=capture("weather-alpine-snow");
        setCamera(alpine,snowDate+.34,80,false);
        if(capture("weather-alpine-snow-motion")==snowFrame)fail();
        const float steadyWind=glm::length(localWeather(alpine,snowDate,80).wind);
        starSystem.SetWeather(2.4f,1);
        const float gustWind=glm::length(localWeather(alpine,snowDate,80).wind);
        setCamera(alpine,snowDate,80,false);
        if(capture("weather-alpine-snow-gust")==snowFrame || gustWind<=steadyWind*1.5f)fail();
        starSystem.SetWeather(1,1);
        setCamera(alpine,snowDate,4,false);
        const auto mountainUp=glm::dvec3(cameraUp);
        const auto mountainAhead=glm::normalize(glm::dvec3(cameraFront)-mountainUp*glm::dot(mountainUp,glm::dvec3(cameraFront)));
        cameraFront=glm::vec3(-mountainUp);
        cameraUp=glm::vec3(mountainAhead);
        SyncCameraAngles();
        const auto mountainSnow=capture("weather-mountain-snow-down");
        starSystem.SetWeatherEnabled(false);sceneCacheValid=false;
        const auto mountainClear=capture("weather-mountain-clear-down");
        if(mountainClear==mountainSnow)fail();
        int mountainWidth,mountainHeight;
        glfwGetFramebufferSize(window,&mountainWidth,&mountainHeight);
        unsigned hardEdges=0,samples=0;
        // Measure the ground alone so moving flakes cannot hide a mesh seam.
        for(int y=9*mountainHeight/20;y<3*mountainHeight/4;++y)
            for(int x=mountainWidth/4;x<3*mountainWidth/4;++x){
                const auto i=3*(static_cast<std::size_t>(y)*mountainWidth+x)+1;
                hardEdges+=std::abs(int(mountainClear[i])-mountainClear[i+3])>60 ||
                    std::abs(int(mountainClear[i])-mountainClear[i+3*mountainWidth])>60;
                ++samples;
            }
        std::cout<<"Mountain ground sharp edges: "<<hardEdges<<" of "<<samples<<" pixels\n";
        if(hardEdges>samples*.008)fail();
        starSystem.SetWeatherEnabled(true);
        setCamera(alpine,snowDate,24,false);
        cameraFront=glm::normalize(cameraFront-.44f*cameraUp);
        SyncCameraAngles();
        capture("weather-mountain-snow-slope");
        setCamera(alpine,snowDate,80,false);
        starSystem.SetWeatherEnabled(false);sceneCacheValid=false;
        if(capture("weather-alpine-weather-off")==snowFrame || localWeather(alpine,snowDate,80).snow>0)fail();
        starSystem.SetWeatherEnabled(true);
        for(bool frozen:{false,true}){
            const auto site=frozen?alpine:tropical;
            const double date=frozen?snowDate:rainDate;
            setCamera(site,date,80,false);
            const auto weather=localWeather(site,date,80);
            const auto audio=starSystem.LocalAudio(date,glm::normalize(glm::cross(cameraFront,cameraUp)));
            if(std::abs(audio.rain-weather.rain)>.01f || std::abs(audio.snow-weather.snow)>.01f || audio.wind<=0)fail();
            const auto altitude=(glm::length(starSystem.camera-starSystem.Position(2,date))-Astronomy::earthRadiusAu)*Astronomy::metresPerAu;
            if(weather.rain+weather.snow<.40f || weather.cloudBaseMetres<altitude+140)fail();
            cameraFront=cameraUp;
            cameraUp=glm::vec3(glm::normalize(starSystem.WeatherFrame(2,date)*glm::cross(site,SpherePoint(0,1,0))));
            capture(frozen?"weather-snow-cloud-overhead":"weather-rain-cloud-overhead");
        }
        for(int step=0;step<24000;++step){
            const double time=rainDate+step*.025;
            const auto storm=localWeather(tropical,time,96);
            if(storm.flash>.24f && storm.thunderTime>time){
                boltDate=time;thunderDelay=storm.thunderTime-time;break;
            }
        }
        if(thunderDelay<2 || thunderDelay>20)fail();
        if(thunderDelay>0){
            setCamera(tropical,boltDate,96,false);
            const auto conditions=localWeather(tropical,boltDate,96);
            const auto audio=starSystem.LocalAudio(boltDate,glm::normalize(glm::cross(cameraFront,cameraUp)));
            if(std::abs(audio.thunderTime-conditions.thunderTime)>.03 || audio.thunderRange<1000)fail();
            std::cout<<"Environmental audio matched Earth rain, snow and a thunder delay of "<<thunderDelay<<" s\n";
            cameraFront=glm::normalize(glm::vec3(starSystem.WeatherFrame(2,boltDate)*glm::dvec3(conditions.bolt)));
            const auto flash=capture("weather-lightning");
            setCamera(tropical,boltDate+.5,96,false);
            cameraFront=glm::normalize(glm::vec3(starSystem.WeatherFrame(2,boltDate+.5)*glm::dvec3(conditions.bolt)));
            if(capture("weather-lightning-after")==flash)fail();
        }
        setCamera(tropical,shaftDate,120,true);
        cameraFront=glm::normalize(cameraFront+.28f*cameraUp);
        capture("weather-cloud-sunbeams");
        setCamera(tropical,shaftDate,17400,true);
        cameraFront=glm::normalize(cameraFront-1.40f*cameraUp);
        capture("weather-cloud-layers-from-above");
        setCamera(alpine,snowDate,14600,true);
        cameraFront=glm::normalize(cameraFront-.78f*cameraUp);
        capture("weather-alpine-cloud-tops");
        if(humidity<.72f)fail();
        std::cout<<"Tropical humidity without rain="<<humidity<<'\n';
        setCamera(tropical,humidDate,96,true);
        capture("weather-humid-sunbeams");
        setCamera(tundra,tundraDate,5100,true);
        cameraFront=glm::normalize(cameraFront-.64f*cameraUp);
        capture("weather-tundra-deck");
        // Isolate mineral aerosols from water clouds and precipitation.
        const auto mars=starSystem.Position(3,simulationTime);
        const auto frame=starSystem.WeatherFrame(3,simulationTime);
        const auto sun=glm::normalize(-mars);
        const auto radial=glm::normalize(glm::cross(frame[1],sun)+sun*.26);
        const double ground=PlanetTerrain::MarsElevationMetres(glm::transpose(frame)*radial);
        starSystem.camera=mars+radial*((3389500.0+ground+90.0)/Astronomy::metresPerAu);
        cameraUp=glm::vec3(radial);
        cameraFront=glm::vec3(sun);
        SyncCameraAngles();
        sceneCacheValid=false;
        const auto dusty=capture("weather-mars-dust-shafts");
        if(starSystem.WeatherState(3,simulationTime).dustWind<=0)fail();
        starSystem.SetWeatherEnabled(false);
        sceneCacheValid=false;
        const auto clear=capture("weather-mars-clear");
        if(starSystem.WeatherState(3,simulationTime).dustWind!=0 || dusty==clear)fail();
        starSystem.SetWeatherEnabled(true);
        // Drive the same local forecast path used by a host on the ground.
        using Forecast=Multiplayer::WeatherOverride;
        setCamera(tundra,tundraDate,20,false);
        starSystem.SelectPlanet(2);
        ToggleAstronaut();
        if(!astronaut.active || !starSystem.IsLanded() || astronaut.SwimmingFully()){fail();return false;}
        const auto location=starSystem.LandingAnchor().direction*earthRadiusMetres;
        astronaut.firstPerson=false;
        astronaut.range=2.65f;
        fieldOfView=47;
        CameraMotion::Look(cameraFront,cameraUp,3.1f,0,true);
        const auto stormFrame=[&]{sceneCacheValid=false;RenderFrame(.016f);};
        wildlifeGore=0;
        starSystem.SetForecast({Forecast::Blizzard,activeSystemTarget,2,location});
        for(int i=0;i<250;++i)UpdateSuitFinish(.1f);
        capture("weather-suit-blizzard",false,stormFrame);
        auto& layers=astronaut.weather;
        if(layers.snow.w<.5f || glm::length(layers.wind)<10 || astronaut.showBlood)fail();
        starSystem.SetForecast({Forecast::Rain,activeSystemTarget,2,location});
        layers.mud.x=.9f;
        layers.blood.x=.5f;
        UpdateSuitFinish(.1f);
        if(layers.blood.x!=0 || layers.water.w<=0)fail();
        for(int i=0;i<600;++i)UpdateSuitFinish(.1f);
        capture("weather-suit-rinsed",false,stormFrame);
        if(layers.snow.w>.01f || layers.water.w<.5f || layers.mud.x>.02f)fail();
        weatherEnabled=false;
        UpdateSuitFinish(.1f);
        if(layers.wind!=glm::vec2(0))fail();
        std::cout<<"Surface weather on clothing with gore disabled, wash-off and still air checked\n";
        std::cout<<"Tropical rain="<<rain<<"; alpine snow="<<snow<<"; thunder delay="<<thunderDelay<<" s\n";
        std::cout<<"Precipitation checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::RayTracing){
#ifdef RENDER_ENGINE_DX12
        using namespace NativeDX12;
        if(HardwareRaysEnabled() || !ScreenSpaceReflectionsEnabled())fail();
        if(!HardwareRaysAvailable()){
            if(SetHardwareRays(true) || !ScreenSpaceReflectionsEnabled())fail();
            std::cout<<"DXR unavailable. Screen-space reflection fallback checked.\n";
            return success;
        }
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;lensFlareStrength=0;
        fieldOfView=72;visionProfile=0;exposureEv=0;
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        starSystem.SetEarthClouds(false);
        glm::dvec3 shallows(0);
        for(double lat=23.;lat<27. && shallows==glm::dvec3(0);lat+=.075)
            for(double lon=-80.5;lon<-76.;lon+=.075){
                const double p=glm::radians(lat),t=glm::radians(lon);
                const glm::dvec3 n(std::cos(p)*std::cos(t),std::sin(p),-std::cos(p)*std::sin(t));
                const auto map=PlanetTerrain::EarthGeography(glm::vec3(n));
                if(map.y>.98f && map.x>-22 && map.x<-14){shallows=n;break;}
            }
        if(shallows==glm::dvec3(0))return false;
        double brightest=-2;
        for(int hour=0;hour<24;++hour){
            const double time=hour*3600.;
            const auto n=starSystem.WeatherFrame(2,time)*shallows;
            const double light=glm::dot(n,glm::normalize(-starSystem.Position(2,time)));
            if(light>brightest){brightest=light;simulationTime=time;}
        }
        const auto n=starSystem.WeatherFrame(2,simulationTime)*shallows;
        const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),n));
        // The mapped ocean surface can sit above Earth's mean radius.
        const auto& earth=starSystem.Planets()[2];
        const auto weather=starSystem.WeatherState(2,simulationTime);
        const double radius=earth.radiusEarth*Astronomy::earthRadiusAu;
        const auto wavePhase=static_cast<float>(std::remainder(simulationTime,glm::two_pi<double>()));
        const float elevation=PlanetTerrain::SurfaceElevation(glm::vec3(shallows),earth.seed,wavePhase,
            earth.seaLevel,.003f,static_cast<float>(2/(radius*Astronomy::metresPerAu)),false,&weather,true,
            PlanetTerrain::ArcticWinter(simulationTime));
        starSystem.camera=starSystem.Position(2,simulationTime)+n*(radius*(1.0+elevation)+4./Astronomy::metresPerAu);
        cameraFront=glm::vec3(glm::normalize(east-n*.22));cameraUp=glm::vec3(n);
        SyncCameraAngles();sceneCacheValid=false;
        const auto before=capture("earth-water-screen-space");
        const auto previousPasses=RayPassCount();
        HandleInterfaceCommand(ShadowCommand,0);
        const auto savedResolution=blackHoleResolution;
        const auto savedBudget=blackHole.RayBudget();
        KeyCallback(window,RayTracingMenuCommand,0,GLFW_PRESS,0);
        for(int id:{ShadowCommand,ShadowCommand+1,1303,1310,1311,1340,1341}){
            if(engineMenu.Enabled(id))fail();
            HandleInterfaceCommand(id,0);
        }
        if(shadowQuality!=ShadowQuality::High || !engineMenu.Checked(ShadowCommand+2) ||
           blackHoleResolution!=1.f || blackHole.RayBudget()!=256 ||
           !engineMenu.Checked(1312) || !engineMenu.Checked(1342))fail();
        const bool balanced=!DlssAvailable() || GetDlssMode()==DlssMode::Balanced;
        if(!HardwareRaysEnabled() || ScreenSpaceReflectionsEnabled() || !balanced)fail();
        sceneCacheValid=false;
        capture("earth-water-dxr-balanced");
        SetDlssMode(DlssMode::Off);sceneCacheValid=false;
        const auto traced=capture("earth-water-dxr");
        std::vector<float> clearEnvironment,cloudyEnvironment;
        const auto rays=InspectRayCoverage(&clearEnvironment);
        std::size_t changed=0;
        for(std::size_t i=0;i<before.size() && i<traced.size();i+=3)
            changed+=std::abs(int(before[i])-traced[i])+std::abs(int(before[i+1])-traced[i+1])+std::abs(int(before[i+2])-traced[i+2])>10;
        const auto surface=RayGeometryCount(RayKind::Surface), bottom=RayGeometryCount(RayKind::Bottom);
        const auto wildlife=RayGeometryCount(RayKind::Submerged);
        std::cout<<"DXR Earth water: surface batches="<<surface<<"; seabed batches="<<bottom
            <<"; submerged NPC batches="<<wildlife<<"; changed pixels="<<changed<<"; DLSS Balanced="<<balanced
            <<"; receivers="<<rays.receivers<<"; reflection samples="<<rays.sampled
            <<"; wave normals="<<rays.waterNormals<<"\n";
        if(RayPassCount()<=previousPasses || !surface || !bottom || !wildlife || changed<1000 ||
            rays.receivers<200000 || rays.sampled<100000 || rays.waterNormals<100000)fail();
        starSystem.SetEarthClouds(true);sceneCacheValid=false;
        capture("earth-water-dxr-volumetric-clouds");
        const auto cloudy=InspectRayCoverage(&cloudyEnvironment);
        size_t cloudPixels=0;
        for(size_t i=0;i<clearEnvironment.size() && i<cloudyEnvironment.size();++i){
            if(clearEnvironment[i]<0 || cloudyEnvironment[i]<0)continue;
            if(std::abs(clearEnvironment[i]-cloudyEnvironment[i])>.01f)++cloudPixels;
        }
        std::cout<<"DXR reflected Earth clouds: clear="<<rays.meanEnvironmentLuminance
            <<"; clouded="<<cloudy.meanEnvironmentLuminance<<"; changed reflection samples="<<cloudPixels<<"\n";
        if(!reflectionSkyTexture || cloudPixels<100)fail();

        // A grazing view near the coast exposes proxy-mesh seams and
        // screen-space reconstruction mistakes that a downward view hides.
        const auto shorePoint=[](double longitude){
            const double lat=glm::radians(24.91),lon=glm::radians(longitude);
            return glm::dvec3(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        };
        glm::dvec3 shore(0);
        for(double lon=-80.72;lon<-79.82;lon+=.012){
            const auto a=shorePoint(lon),b=shorePoint(lon+.012);
            if(PlanetTerrain::EarthGeography(glm::vec3(a)).y>=.5f ||
                PlanetTerrain::EarthGeography(glm::vec3(b)).y<.5f)continue;
            auto land=a,water=b;
            for(int step=0;step<20;++step){
                const auto middle=glm::normalize(land+water);
                if(PlanetTerrain::EarthGeography(glm::vec3(middle)).y<.5f)land=middle;else water=middle;
            }
            shore=glm::normalize(shorePoint(lon+.012)*.36+water*.64);
            break;
        }
        if(shore==glm::dvec3(0)){std::cerr<<"No coastal ray-tracing test location\n";fail();}
        else{
            float best=2;
            for(int hour=0;hour<144;++hour){
                const double date=hour*600.;
                const auto radial=starSystem.WeatherFrame(2,date)*shore;
                const float error=static_cast<float>(std::abs(glm::dot(radial,glm::normalize(-starSystem.Position(2,date)))-.04));
                if(error<best){best=error;simulationTime=date;}
            }
            const auto radial=starSystem.WeatherFrame(2,simulationTime)*shore;
            const auto tangent=glm::normalize(glm::cross(glm::dvec3(0,1,0),radial));
            starSystem.camera=starSystem.Position(2,simulationTime)+radial*(Astronomy::earthRadiusAu+3.5/Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);
            cameraFront=glm::vec3(glm::normalize(-tangent+glm::cross(radial,tangent)*.72-radial*.035));
            SyncCameraAngles();SetHardwareRays(false);sceneCacheValid=false;
            capture("earth-dxr-shoreline-raster");
            SetHardwareRays(true);SetDlssMode(DlssMode::Off);sceneCacheValid=false;
            capture("earth-dxr-shoreline-native");
            const auto coastCoverage=InspectRayCoverage();
            if(coastCoverage.waterNormals<1000 || coastCoverage.sampled<1000)fail();
            if(DlssAvailable()){
                SetDlssMode(DlssMode::Balanced);sceneCacheValid=false;
                capture("earth-dxr-shoreline-balanced");
                const auto move=glm::normalize(glm::cross(glm::dvec3(cameraFront),radial));
                starSystem.camera+=move*(1.0/Astronomy::metresPerAu);
                capture("earth-dxr-shoreline-balanced-moving");
                SetDlssMode(DlssMode::Off);
            }
        }

        // A reflected red panel is behind the camera and a blue panel is
        // below the water. Neither panel is present in the raster image.
        const char* rayVertex=R"(#version 330 core
layout(location=0) in vec3 position;
uniform mat4 vp;
out vec3 relativeMetres;
void main(){relativeMetres=position;gl_Position=vp*vec4(position,1);}
)";
        const char* rayFragment=R"(#version 330 core
in vec3 relativeMetres;
out vec4 color;
uniform bool dryTerrain;
uniform float panelHighlight;
void main(){
    color=vec4(vec3(.028+relativeMetres.x*.0001),dryTerrain?0.0:.22);
    if(abs(relativeMetres.z+3.)<.01)color.r+=panelHighlight;
}
)";
        const auto probe=compileShaderProgram(rayVertex,rayFragment);
        unsigned probeVao,probeData;
        glGenVertexArrays(1,&probeVao);glGenBuffers(1,&probeData);
        glBindVertexArray(probeVao);glBindBuffer(GL_ARRAY_BUFFER,probeData);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);glEnableVertexAttribArray(0);
        const auto testProjection=glm::perspective(glm::radians(64.f),1.f,.08f,70.f);
        SkyCubeCapture<16> directionalSky;
        const unsigned sky=directionalSky.Capture([](const glm::vec3& direction,const glm::vec3&){
            glClearColor(.02f,direction.z>.5f?.9f:.02f,.02f,0);
            glClear(GL_COLOR_BUFFER_BIT);
        });
        const auto sample=[&](bool reflected,bool transmitted,unsigned environment=0,bool lighting=false,bool occluded=false,
                             bool dry=false,float transport=0.f,bool sideWall=false,bool shade=false,bool object=false,
                             float panelHighlight=-1.f){
            glViewport(0,0,128,128);optics.BeginFrame();
            glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
            glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            const glm::vec3 probeLight=dry?glm::vec3(.6f,0,.8f):glm::vec3(0,0,-1);
            if(!BeginRayScene({testProjection,glm::vec3(0),probeLight,65,false,0.f,reflected,transmitted}))fail();
            glUseProgram(probe);
            glUniform1i(glGetUniformLocation(probe,"dryTerrain"),dry);
            glUniform1f(glGetUniformLocation(probe,"panelHighlight"),panelHighlight);
            glUniformMatrix4fv(glGetUniformLocation(probe,"vp"),1,GL_FALSE,glm::value_ptr(testProjection));
            glBindVertexArray(probeVao);glBindBuffer(GL_ARRAY_BUFFER,probeData);
            const auto panel=[&](float z,RayMaterial material,bool hidden,float center=0,float halfWidth=18){
                const float left=center-halfWidth,right=center+halfWidth;
                const float vertices[]{left,-18,z,right,-18,z,right,18,z,left,-18,z,right,18,z,left,18,z};
                glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_DYNAMIC_DRAW);
                SetRayMaterial(material,hidden);
                glDrawArrays(GL_TRIANGLES,0,6);
            };
            panel(-4,{object?RayKind::Solid:RayKind::Surface,RaySpace::RelativeMetres,{.028f,.028f,.028f},0,true,false,transport},false);
            if(dry){
                // Ray-only blockers cannot be detected by screen-space effects.
                const RayMaterial black{RayKind::Solid,RaySpace::RelativeMetres,glm::vec3(0),0};
                if(sideWall)panel(object?-3.89f:-3.55f,black,true,-1.6f,1.50f);
                if(shade)panel(-3.6f,black,true,.32f,.06f);
                if(panelHighlight>=0)panel(-3,{RayKind::Solid,RaySpace::RelativeMetres,glm::vec3(.5f),0},false,.58f,.26f);
            }
            else if(!environment)panel(3,{RayKind::Solid,RaySpace::RelativeMetres,{.94f,.04f,.03f},0},true);
            panel(-11,{RayKind::Bottom,RaySpace::RelativeMetres,{.03f,.09f,.97f},0},true);
            if(lighting)AddRayAreaLight({{9,0,-1,1},{-1,0,0,25},{18,8,2,16}});
            if(occluded)panel(-2.5f,{RayKind::Solid,RaySpace::RelativeMetres,{.1f,.1f,.1f},0},true,4.5f,1.f);
            if(!ResolveRayScene(environment))fail();
            optics.Render(0,64,0,true,0,false,.016f);
            std::vector<float> pixels(128*128*4);
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());
            const auto center=(64*128+64)*4;
            if(panelHighlight>=0 && std::abs(pixels[(64*128+84)*4+0]-(.028f+panelHighlight))>.01f)fail();
            return glm::vec3(pixels[center],pixels[center+1],pixels[center+2]);
        };
        const auto plain=sample(false,false);
        const auto mirror=sample(true,false);
        const auto mirrorHits=InspectRayCoverage().reflectedHits;
        const auto refraction=sample(false,true);
        const auto offscreenSky=sample(true,false,sky);
        std::cout<<"DXR offscreen reflection: "<<mirrorHits<<" ray hits; red gain="<<mirror.r-plain.r
            <<"; submerged transmission blue gain="<<refraction.b-plain.b<<"\n";
        if(mirrorHits<4000 || mirror.r-plain.r<.005f || refraction.b-plain.b<.025f)fail();
        std::cout<<"DXR offscreen environment: green gain="<<offscreenSky.g-plain.g<<"\n";
        if(!sky || offscreenSky.g-plain.g<.012f)fail();
        const auto emissive=sample(false,false,0,true);
        const auto covered=sample(false,false,0,true,true);
        std::cout<<"DXR offscreen emissive bounce: red gain="<<emissive.r-plain.r
            <<"; with blocker="<<covered.r-plain.r<<"\n";
        if(emissive.r-plain.r<.007f || std::abs(covered.r-plain.r)>.003f)fail();
        const auto terrainSignal=[&](float transport,bool wall,bool shade){
            return sample(false,false,0,false,false,true,transport,wall,shade);
        };
        const auto open=terrainSignal(0,false,false);
        // A view-dependent highlight on a nearby object must not appear as
        // a second image on the matte floor. Keep geometry and albedo fixed.
        const auto floorWithPanel=[&](float highlight){
            return sample(false,false,0,false,false,true,0,false,false,false,highlight);
        };
        const auto noGlint=floorWithPanel(0),glint=floorWithPanel(1);
        std::cout<<"DXR dry ground highlight leakage="<<glm::length(glint-noGlint)<<"\n";
        if(glm::length(glint-noGlint)>.0001f)fail();
        const auto openObject=sample(false,false,0,false,false,true,0,false,false,true);
        const auto enclosedObject=sample(false,false,0,false,false,true,0,true,false,true);
        std::cout<<"DXR object AO open="<<openObject.r<<" hidden blocker="<<enclosedObject.r<<"\n";
        if(!(openObject.r>enclosedObject.r+.0005f && enclosedObject.r>0))fail();
        const auto enclosed=terrainSignal(0,true,false);
        const auto shade=terrainSignal(0,false,true);
        const auto ice=terrainSignal(.19f,false,true);
        const auto rock=terrainSignal(.008f,false,true);
        const auto flat=terrainSignal(.19f,false,false);
        std::cout<<"DXR terrain open="<<open.r<<" occluded="<<enclosed.r<<" shadow="<<shade.r
            <<" rock="<<rock.r<<" ice="<<ice.r<<" ice blue="<<ice.b<<" flat="<<flat.r<<"\n";
        if(!(open.r>enclosed.r+.001f && shade.r<open.r*.6f && ice.r>shade.r+.001f && ice.b>ice.r
            && std::abs(rock.r-shade.r)<.0003f && glm::length(flat-open)<.0003f))fail();
        directionalSky.Release();
        glDeleteProgram(probe);glDeleteBuffers(1,&probeData);glDeleteVertexArrays(1,&probeVao);

        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();
        simulationTime=0;simulationPlaying=false;trajectories=false;selectedTarget=-1;
        const auto centre=BlackHole::PlanetPosition(0),toward=glm::normalize(-centre);
        const auto side=glm::normalize(glm::cross(toward,glm::dvec3(0,1,0)));
        const auto radial=glm::normalize(toward*.11+side);
        cameraPos=centre+radial*(blackHole.PlanetSurfaceRadius(glm::vec3(radial),0)+3/Astronomy::metresPerAu);
        cameraUp=glm::vec3(radial);cameraFront=glm::vec3(glm::normalize(toward-radial*.3));
        SyncCameraAngles();blackHole.SetWeatherCloudsEnabled(false);sceneCacheValid=false;
        capture("miller-dxr-gargantua-reflection");
        const auto brightDisk=InspectRayCoverage();
        const float diskRadius=blackHole.GargantuaDiskOuterRadius()/BlackHole::HorizonRadius();
        const float diskBrightness=blackHole.GargantuaDiskBrightness();
        blackHole.SetGargantuaDisk(diskRadius,0);sceneCacheValid=false;
        capture("miller-dxr-reflection-no-disk-emission");
        const auto darkDisk=InspectRayCoverage();
        blackHole.SetGargantuaDisk(diskRadius,diskBrightness);blackHole.SetWeatherCloudsEnabled(true);
        std::cout<<"DXR reflected Gargantua: peak="<<brightDisk.brightestEnvironment
            <<"; unlit disk peak="<<darkDisk.brightestEnvironment<<"\n";
        if(brightDisk.brightestEnvironment-darkDisk.brightestEnvironment<.1f)fail();

        if(DlssAvailable()){
            SetDlssMode(DlssMode::Balanced);
            const auto modeEvaluations=DlssEvaluationCount();
            const auto aimed=cameraFront;
            const float originalFov=fieldOfView;
            const auto sizeOf=[](unsigned texture){
                GLint w=0,h=0;
                glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
                return glm::ivec2(w,h);
            };
            sceneCacheValid=false;capture("miller-dlss-facing-gargantua");
            const auto raster=sizeOf(optics.SceneInputTexture()),resolved=sizeOf(optics.SceneTexture());
            const auto graded=sizeOf(optics.HdrDiskTexture());
            cameraFront=-aimed;SyncCameraAngles();capture("miller-dlss-away-from-gargantua");
            const auto away=sizeOf(optics.SceneTexture());
            std::cout<<"Miller DLSS sizing: raster="<<raster.x<<"x"<<raster.y<<"; resolved="<<resolved.x<<"x"<<resolved.y
                <<"; HDR grade="<<graded.x<<"x"<<graded.y<<"; facing away="<<away.x<<"x"<<away.y<<"\n";
            if(DlssEvaluationCount()<modeEvaluations+2 || graded!=raster || away!=resolved || resolved.x<=raster.x || fieldOfView!=originalFov)fail();
        }

        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationTime=.20*365.2422*Astronomy::secondsPerDay;simulationPlaying=false;trajectories=false;
        if(DlssAvailable())SetDlssMode(DlssMode::Balanced);
        const auto arcticFrame=starSystem.WeatherFrame(2,simulationTime);
        const auto arcticCentre=starSystem.Position(2,simulationTime);
        const auto arcticFlyover=[&](bool ray){
            SetHardwareRays(ray);sceneCacheValid=false;
            std::array<double,12> times{};
            const auto passes=RayPassCount();
            const auto packIcePasses=PackIceRayPassCount();
            for(size_t i=0;i<=times.size();++i){
                const auto worldUp=arcticFrame*glm::normalize(glm::dvec3(.025,1,.035+i*.00012));
                const auto forward=glm::normalize(glm::cross(arcticFrame[0],worldUp));
                starSystem.camera=arcticCentre+worldUp*(Astronomy::earthRadiusAu+16/Astronomy::metresPerAu);
                cameraUp=glm::vec3(worldUp);cameraFront=glm::vec3(glm::normalize(forward-worldUp*.21));
                float dt=.016f;
                const auto start=std::chrono::steady_clock::now();
                Update(dt);glFinish();
                if(i)times[i-1]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            }
            std::sort(times.begin(),times.end());
            std::cout<<"Arctic flyover RT="<<ray<<": median="<<times[times.size()/2]<<" ms; max="<<times.back()
                <<" ms; ray frames="<<RayPassCount()-passes<<"; pack ice frames="<<PackIceRayPassCount()-packIcePasses<<"\n";
            if(ray && (RayPassCount()-passes<times.size() || PackIceRayPassCount()-packIcePasses<times.size()
                || !RayGeometryCount(RayKind::Surface) || RayGeometryCount(RayKind::Bottom)))fail();
        };
        arcticFlyover(false);
        arcticFlyover(true);
        const bool arcticWaterTarget=InspectRayCoverage().hasWaterNormalTarget;
        const bool arcticReceivers=starSystem.HasLocalReflectionReceivers(simulationTime);
        std::cout<<"Arctic water-normal target="<<arcticWaterTarget<<"; reflection sky needed="<<arcticReceivers<<"\n";
        if(arcticWaterTarget || arcticReceivers)fail();
        const unsigned arcticCube=reflectionSkyTexture;
        const auto shifted=arcticFrame*glm::normalize(glm::dvec3(.025,1,.039));
        starSystem.camera=arcticCentre+shifted*(Astronomy::earthRadiusAu+16/Astronomy::metresPerAu);
        pendingReflectionFace=-1;
        reflectionSkyUpdated=glfwGetTime()-1;
        float dt=.016f;
        Update(dt);
        if(reflectionSkyTexture!=arcticCube || pendingReflectionFace>=0)fail();
        if(shore!=glm::dvec3(0)){
            const auto radial=starSystem.WeatherFrame(2,simulationTime)*shore;
            starSystem.camera=starSystem.Position(2,simulationTime)+radial*
                (Astronomy::earthRadiusAu+10.0/Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);
            cameraFront=glm::vec3(glm::normalize(glm::cross(arcticFrame[0],radial)-radial*.13));
            SyncCameraAngles();
            Update(dt);
        }
        const unsigned oldCube=reflectionSkyTexture;
        reflectionSkyTime=simulationTime-20;
        reflectionSkyUpdated=glfwGetTime()-1;
        for(int face=0;face<6;++face){
            Update(dt);
            if(face<5 && (reflectionSkyTexture!=oldCube || pendingReflectionFace!=face+1))fail();
        }
        const bool rollComplete=reflectionSkyTexture && reflectionSkyTexture!=oldCube && pendingReflectionFace<0;
        std::cout<<"Coastal reflection sky: one face per frame; complete cube swapped="<<rollComplete<<"\n";
        if(!rollComplete)fail();

        KeyCallback(window,RayTracingMenuCommand,0,GLFW_PRESS,0);
        if(HardwareRaysEnabled() || !ScreenSpaceReflectionsEnabled())fail();
        if(shadowQuality!=ShadowQuality::Low || !engineMenu.Checked(ShadowCommand) ||
           !engineMenu.Enabled(ShadowCommand) || !engineMenu.Enabled(1303) ||
           blackHoleResolution!=savedResolution || blackHole.RayBudget()!=savedBudget)fail();
        std::cout<<"DXR High shadow override, full shader quality and restoration checked\n";
        std::cout<<"Ray tracing checks "<<(success?"PASSED":"FAILED")<<"\n";
#else
        std::cout<<"DXR unavailable in the OpenGL renderer. Screen-space reflections remain enabled.\n";
#endif
        return success;
    }
    const auto checkLandingPlayback=[&](const char* name,bool catalogue,int planet){
        const double start=simulationTime;
        const auto pose=[&](){
            const auto centre=catalogue?starSystem.Position(planet,simulationTime):BlackHole::PlanetPosition(simulationTime,planet);
            const auto rotation=catalogue?starSystem.WeatherFrame(planet,simulationTime):BlackHole::PlanetRotationDouble(simulationTime,planet);
            const auto inverse=glm::transpose(rotation);
            return std::array<glm::dvec3,3>{inverse*((catalogue?starSystem.camera:cameraPos)-centre),
                inverse*glm::dvec3(cameraFront),inverse*glm::dvec3(cameraUp)};
        };
        const auto advance=[&](double seconds){
            const double previous=simulationTime;
            simulationTime=seconds;
            if(catalogue)starSystem.Update(seconds,cameraFront,cameraUp);
            else UpdateObserver(previous,.016f);
        };
        const auto origin=pose();
        simulationPlaying=true;
        capture(name);
        if(simulationTime<=start || !(catalogue?starSystem.IsLanded():landed))fail();
        double drift=0,aimError=0;
        const auto measure=[&](){
            const auto current=pose();
            drift=std::max(drift,glm::length(current[0]-origin[0])*Astronomy::metresPerAu);
            for(int axis:{1,2})aimError=std::max(aimError,glm::length(current[axis]-origin[axis]));
        };
        measure();
        for(int i=0;i<360;++i){
            advance(simulationTime+(i%3==0?.008:i%3==1?.016:.033));
            measure();
        }
        simulationPlaying=false;advance(start);measure();sceneCacheValid=false;
        std::cout<<name<<": stationary drift="<<drift<<" m; aim error="<<aimError<<"\n";
        if(drift>.005 || aimError>2e-6)fail();
    };
    const auto readSceneInput=[&](){
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
        std::vector<float> result(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,result.data());return result;
    };
    const auto checkOceanWeather=[&](){
        StartSolarSystem();starSystem.SelectPlanet(2);simulationPlaying=false;
        const auto cloudEarth=starSystem.Position(2,simulationTime),cloudRadial=glm::normalize(-cloudEarth);
        trajectories=false;lensFlareStrength=0;
        // Cloud changes in the sky alone cannot satisfy the water-only
        // difference-of-differences check.
        const auto weatherState=starSystem.WeatherState(2,simulationTime);
        const auto weatherFrame=starSystem.WeatherFrame(2,simulationTime);
        int stormIndex=0;double mostLight=-2;
        for(int i=0;i<3;++i)if(weatherState.storms[i].w>0){
            const double light=glm::dot(weatherFrame*glm::dvec3(weatherState.storms[i]),cloudRadial);
            if(light>mostLight){mostLight=light;stormIndex=i;}
        }
        const auto stormCentre=glm::dvec3(weatherState.storms[stormIndex]);
        const auto stormEast=glm::normalize(glm::cross(glm::dvec3(0,1,0),stormCentre));
        const auto stormNorth=glm::cross(stormCentre,stormEast);
        bool oceanFound=false;
        for(int pose=0;pose<12 && !oceanFound;++pose){
            if(starSystem.IsLanded())starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);

            const double azimuth=pose*glm::two_pi<double>()/12;
            const double wall=.22*weatherState.shapes[stormIndex].x;
            const auto radial=weatherFrame*glm::normalize(stormCentre*std::cos(wall)
                +(stormEast*std::cos(azimuth)+stormNorth*std::sin(azimuth))*std::sin(wall));
            starSystem.camera=cloudEarth+radial*(Astronomy::earthRadiusAu*1.1);
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            const auto acrossEye=weatherFrame*stormCentre-radial*glm::dot(weatherFrame*stormCentre,radial);
            cameraFront=glm::normalize(glm::vec3(acrossEye)-cameraUp*.003f);
            cameraFront=glm::normalize(cameraFront-cameraUp*.12f);fieldOfView=100;visionProfile=0;exposureEv=0;
            starSystem.SetOceanReflections(false);starSystem.SetEarthClouds(false);sceneCacheValid=false;float dt=.016f;Update(dt);
            const auto water=readSceneInput();size_t receivers=0;
            for(size_t p=0;p<water.size();p+=4)if(water[p+3]>=.049f && water[p+3]<=.405f)++receivers;
            oceanFound=receivers>10000;
        }
        if(!oceanFound){std::cerr<<"No ocean receiver found for weather reflection check\n";fail();}
        else{
            capture("earth-ocean-clear-ssr-off");const auto clearOff=readSceneInput();
            starSystem.SetOceanReflections(true);sceneCacheValid=false;capture("earth-ocean-clear-ssr-on");const auto clearOn=readSceneInput();
            starSystem.SetEarthClouds(true);starSystem.SetOceanReflections(false);sceneCacheValid=false;capture("earth-ocean-clouds-ssr-off");const auto cloudsOff=readSceneInput();
            starSystem.SetOceanReflections(true);sceneCacheValid=false;capture("earth-ocean-clouds-ssr-on");const auto cloudsOn=readSceneInput();
            size_t reflectedWeather=0;
            for(size_t p=0;p<clearOff.size();p+=4)if(clearOff[p+3]>=.049f && clearOff[p+3]<=.405f){
                float change=0;for(int c=0;c<3;++c)change+=std::abs((cloudsOn[p+c]-cloudsOff[p+c])-(clearOn[p+c]-clearOff[p+c]));
                if(change>.0001f)++reflectedWeather;
            }
            std::cout<<"Volumetric weather reflected on ocean pixels="<<reflectedWeather<<"\n";
            if(reflectedWeather<100)fail();
            starSystem.SetWeather(0,0);sceneCacheValid=false;const auto calm=capture("earth-ocean-calm-wind");
            starSystem.SetWeather(3,1);sceneCacheValid=false;const auto windy=capture("earth-ocean-strong-wind");
            if(calm==windy){std::cerr<<"Wind speed made no visible change to water/reflections\n";fail();}
            checkLandingPlayback("earth-ocean-landing-playback",true,2);
            starSystem.SetWeather(1,1);
        }
        starSystem.SetOceanReflections(true);starSystem.SetEarthClouds(true);
        if(starSystem.IsLanded())starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    };
    const auto checkLiquidOptics=[&](){
        const auto waterTag=[](float alpha){return alpha>=.049f && alpha<=.405f;};
        const auto compare=[&](const std::string& label,auto toggle,bool onlyWater){
            toggle(false);sceneCacheValid=false;capture((label+"-off").c_str());const auto before=readSceneInput();
            toggle(true);sceneCacheValid=false;capture((label+"-on").c_str());const auto after=readSceneInput();
            size_t liquid=0,other=0;
            for(size_t p=0;p<before.size();p+=4){
                const float difference=std::abs(before[p]-after[p])+std::abs(before[p+1]-after[p+1])+std::abs(before[p+2]-after[p+2]);
                if(difference<.0005f)continue;
                if(waterTag(before[p+3]))++liquid;else ++other;
            }
            std::cout<<label<<": liquid pixels="<<liquid<<"; outside water="<<other<<"\n";
            if(liquid<100 || (onlyWater && other>0))fail();
        };
        const auto refract=[&](bool enabled){starSystem.SetWaterRefraction(enabled);};
        const auto reflect=[&](bool enabled){starSystem.SetOceanReflections(enabled);};
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();simulationPlaying=false;
        KeyCallback(window,1200,0,GLFW_PRESS,0);trajectories=false;visionProfile=0;lensFlareStrength=0;exposureEv=0;
        starSystem.SetEarthClouds(false);reflect(false);
        glm::dvec3 earthShallows(0);
        for(double lat=23.0;lat<27.0 && earthShallows==glm::dvec3(0);lat+=.075)
            for(double lon=-80.5;lon<-76.0;lon+=.075){
                const double p=glm::radians(lat),t=glm::radians(lon);
                const glm::dvec3 radial(std::cos(p)*std::cos(t),std::sin(p),-std::cos(p)*std::sin(t));
                const auto geography=PlanetTerrain::EarthGeography(glm::vec3(radial));
                if(geography.x<-14 && geography.x>-22 && geography.y>.98){earthShallows=radial;break;}
            }
        if(earthShallows==glm::dvec3(0)){
            std::cerr<<"No mapped shallow shelf found in the Bahamas\n";fail();
        }else{
            double daylight=-1,time=0;
            for(int hour=0;hour<24;++hour){
                const double candidate=hour*3600.0;
                const auto radial=starSystem.WeatherFrame(2,candidate)*earthShallows;
                const double light=glm::dot(radial,glm::normalize(-starSystem.Position(2,candidate)));
                if(light>daylight){daylight=light;time=candidate;}
            }
            simulationTime=time;
            const auto radial=starSystem.WeatherFrame(2,time)*earthShallows;
            const auto tangent=glm::normalize(glm::cross(glm::dvec3(0,1,0),radial));
            starSystem.camera=starSystem.Position(2,time)+radial*(Astronomy::earthRadiusAu+12.0/Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(-radial+tangent*.36));cameraUp=glm::vec3(tangent);fieldOfView=60;
            SyncCameraAngles();compare("earth-shallow-water-refraction",refract,false);
            starSystem.SelectPlanet(2);
            starSystem.ToggleLanding(time,cameraFront,cameraUp);
            const auto landedCamera=starSystem.camera;
            starSystem.MoveOnSurface({},Astronomy::observerLengthMetres*.5+6,cameraFront,cameraUp);
            const double depth=starSystem.DepthBelowWater();
            if(!starSystem.IsLanded() || !starSystem.CanDive() || depth<2.0)fail();
            fieldOfView=86;
            const auto tangentForward=glm::normalize(glm::cross(radial,tangent));
            cameraFront=glm::vec3(glm::normalize(tangentForward-radial*.18));cameraUp=glm::vec3(radial);
            size_t fishDrawn=0;
            for(int heading=0;heading<4 && fishDrawn<3;++heading){
                if(heading)CameraMotion::Look(cameraFront,cameraUp,glm::half_pi<float>(),0,true);
                SyncCameraAngles();sceneCacheValid=false;
                float dt=.016f;Update(dt);fishDrawn=starSystem.VisibleFish();
            }
            sceneCacheValid=false;capture("earth-underwater-fish");const auto withFish=readSceneInput();
            starSystem.SetFishEnabled(false);sceneCacheValid=false;
            capture("earth-underwater-water-only");const auto waterOnly=readSceneInput();
            const auto fishAt=[](const std::vector<float>& with,const std::vector<float>& without,size_t p){
                return std::abs(with[p]-without[p])+std::abs(with[p+1]-without[p+1])
                    +std::abs(with[p+2]-without[p+2])>.01f;
            };
            size_t fishPixels=0;
            for(size_t p=0;p<withFish.size();p+=4)fishPixels+=fishAt(withFish,waterOnly,p);
            starSystem.SetFishEnabled(true);
            simulationTime=time+1.25;sceneCacheValid=false;capture("earth-underwater-fish-swimming");
            const auto swimming=readSceneInput();
            starSystem.SetFishEnabled(false);sceneCacheValid=false;
            float dt=.016f;Update(dt);const auto laterWater=readSceneInput();
            starSystem.SetFishEnabled(true);
            size_t movedPixels=0;
            for(size_t p=0;p<withFish.size();p+=4)
                movedPixels+=fishAt(withFish,waterOnly,p)!=fishAt(swimming,laterWater,p);
            size_t sharks=0;
            bool huntCaptured=false;
            // An off-camera catch can precede the first view of the shark.
            // Keep surveying until both independent checks have succeeded.
            for(int tick=0;tick<96 && (!sharks || starSystem.FishCaught()==0);++tick){
                simulationTime+=.23;
                if(tick%12==0)CameraMotion::Look(cameraFront,cameraUp,glm::half_pi<float>(),0,true);
                sceneCacheValid=false;Update(dt);
                sharks=std::max(sharks,starSystem.VisibleSharks());
                if(!huntCaptured && starSystem.VisibleSharks()){
                    capture("earth-shark-hunt");
                    huntCaptured=true;
                }
            }
            std::cout<<"Ocean predator trial: sharks="<<sharks<<"; fish caught="<<starSystem.FishCaught()<<"\n";
            if(!sharks || !starSystem.FishCaught())fail();
            for(int turn=0;turn<4 && !starSystem.DriftingFish();++turn){
                CameraMotion::Look(cameraFront,cameraUp,glm::half_pi<float>(),0,true);
                sceneCacheValid=false;Update(dt);
            }
            if(starSystem.DriftingFish())capture("earth-fish-ragdoll");
            starSystem.MoveOnSurface({},1000,cameraFront,cameraUp);
            const double floorDepth=starSystem.DepthBelowWater();
            starSystem.MoveOnSurface({},-1000,cameraFront,cameraUp);
            const bool surfaced=starSystem.DepthBelowWater()==0 && starSystem.IsLanded();
            const double heightError=std::abs(glm::length(starSystem.camera-starSystem.Position(2,simulationTime))
                -glm::length(landedCamera-starSystem.Position(2,time)))*Astronomy::metresPerAu;
            std::cout<<"Earth dive and fish: depth="<<depth<<" m; floor limit="<<floorDepth
                <<" m; fish drawn="<<fishDrawn<<"; fish pixels="<<fishPixels
                <<"; moving fish pixels="<<movedPixels<<"; surfaced="<<surfaced<<"\n";
            if(fishDrawn<3 || fishPixels<100 || movedPixels<100 || floorDepth<depth || floorDepth>22 || !surfaced || heightError>.02)fail();
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            bool breached=false;
            fieldOfView=100;
            for(int frame=0;frame<48 && !breached;++frame){
                simulationTime=time+frame*.67;
                const auto pose=starSystem.WeatherFrame(2,simulationTime);
                const auto up=pose*earthShallows;
                const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),up));
                const auto north=glm::cross(up,east);
                const double heading=glm::half_pi<double>()*(frame%4);
                starSystem.camera=starSystem.Position(2,simulationTime)+up*(Astronomy::earthRadiusAu+3.5/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(east*std::cos(heading)+north*std::sin(heading)-up*.045));
                cameraUp=glm::vec3(up);
                sceneCacheValid=false;Update(dt);
                breached=starSystem.VisibleDolphins()>0;
            }
            if(breached)capture("earth-dolphins-breaching");
            std::cout<<"Ocean dolphin breach: "<<breached<<"\n";
            if(!breached)fail();
        }
        StarSystem survey;
        int systemId=-1,planetIndex=-1;
        for(int id=10;id<650 && systemId<0;++id){
            survey.Generate(id,"Liquid optics");
            const auto& planets=survey.Planets();
            for(size_t planet=0;planet<planets.size();++planet){
                const auto& body=planets[planet];
                if(body.HasSurfaceLiquid() && body.seaLevel<0 && body.life==StarSystem::Planet::Life::None && body.radiusEarth>.55){
                    systemId=id;planetIndex=static_cast<int>(planet);break;
                }
            }
        }
        if(systemId<0){
            std::cerr<<"No generated lifeless ocean with a negative sea level found\n";fail();
        }else{
            simulationTime=0;SelectCatalogue(systemId);EnterSelectedSystem(true);
            scenePanel.SetVisible(false);ResizeInterface();starSystem.SelectPlanet(planetIndex);
            const auto& body=starSystem.Planets()[planetIndex];
            const auto center=starSystem.Position(planetIndex,0);
            const auto frame=starSystem.WeatherFrame(planetIndex,0);
            const auto light=glm::normalize(glm::transpose(frame)*-center);
            const double radius=body.radiusEarth*Astronomy::earthRadiusAu;
            const auto depth=[&](const glm::dvec3& n){
                const float ground=PlanetTerrain::SurfaceElevation(glm::vec3(n),body.seed,0,-1,.003f,0,false,nullptr,false,0,true);
                return (body.seaLevel*.003-ground)*radius*Astronomy::metresPerAu;
            };
            glm::dvec3 deep(0),dry(0),lowSunOcean(0);
            for(int i=0;i<640;++i){
                const double y=1-2*(i+.5)/640,angle=i*2.3999632297286533,r=std::sqrt(1-y*y);
                const glm::dvec3 n(r*std::cos(angle),y,r*std::sin(angle));
                const double daylight=glm::dot(n,light),waterDepth=depth(n);
                if(daylight>.55 && waterDepth>35)deep=n;
                if(daylight>.55 && waterDepth<-35 && (dry==glm::dvec3(0) || waterDepth<depth(dry)))dry=n;
                if(daylight>.08 && daylight<.22 && waterDepth>120)lowSunOcean=n;
            }
            if(deep==glm::dvec3(0) || dry==glm::dvec3(0) || lowSunOcean==glm::dvec3(0)){
                std::cerr<<"Generated ocean poses did not include a daylit coast and open water\n";fail();
            }else{
                const auto mountain=frame*dry;
                for(int i=0;i<24;++i){
                    const auto middle=glm::normalize(deep+dry);
                    if(depth(middle)>6)deep=middle;else dry=middle;
                }
                const auto shore=frame*deep;
                const auto downCoast=glm::normalize(glm::cross(glm::dvec3(0,1,0),shore));
                starSystem.camera=center+shore*(radius*(1+body.seaLevel*.003)+12/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(-shore+downCoast*.36));cameraUp=glm::vec3(downCoast);fieldOfView=60;
                SyncCameraAngles();compare("generated-shallow-water-refraction",refract,false);
                const auto radial=frame*lowSunOcean;
                const auto tangent=glm::normalize(-center+radial*glm::dot(center,radial));
                fieldOfView=95;
                for(bool orbit:{false,true}){
                    starSystem.camera=center+radial*(radius*(1+body.seaLevel*.003+(orbit?.07:0))+3/Astronomy::metresPerAu);
                    cameraFront=glm::vec3(glm::normalize(tangent-radial*(orbit?.37:.10)));cameraUp=glm::vec3(radial);
                    SyncCameraAngles();compare(orbit?"generated-liquid-orbit-ssr":"generated-liquid-surface-ssr",reflect,true);
                }
                starSystem.SetWeather(0,0);
                starSystem.ToggleLanding(0,cameraFront,cameraUp);
                starSystem.MoveOnSurface({},Astronomy::observerLengthMetres*.5+8,cameraFront,cameraUp);
                sceneCacheValid=false;capture("generated-planet-underwater");
                if(starSystem.DepthBelowWater()<7.9 || body.life!=StarSystem::Planet::Life::None || starSystem.VisibleFish()!=0)fail();
                starSystem.ToggleLanding(0,cameraFront,cameraUp);
                starSystem.SetWeather(1,1);
                const auto across=glm::normalize(glm::cross(glm::dvec3(0,1,0),mountain));
                const auto terrain=center+mountain*(radius*(1+body.seaLevel*.003)-depth(glm::transpose(frame)*mountain)/Astronomy::metresPerAu);
                starSystem.camera=terrain+(mountain*7500.+across*12000.)/Astronomy::metresPerAu;
                cameraFront=glm::vec3(glm::normalize(terrain-starSystem.camera));cameraUp=glm::vec3(mountain);fieldOfView=60;
                SyncCameraAngles();sceneCacheValid=false;capture("generated-layered-mountains");
            }
        }
        int microbialSystem=-1,microbialPlanet=-1;
        glm::dvec3 microbialLanding(0);
        for(int id=10;id<1034 && microbialSystem<0;++id){
            survey.Generate(id,"Microbial ocean check");
            for(int planet=0;planet<static_cast<int>(survey.Planets().size()) && microbialSystem<0;++planet){
                const auto& body=survey.Planets()[planet];
                if(body.life!=StarSystem::Planet::Life::Microbial || !body.HasSurfaceLiquid())continue;
                const auto light=glm::normalize(glm::transpose(survey.WeatherFrame(planet,0))*-survey.Position(planet,0));
                const double radiusMetres=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
                for(int i=0;i<128;++i){
                    const double y=1-2*(i+.5)/128,angle=i*2.3999632297286533,r=std::sqrt(1-y*y);
                    const glm::dvec3 n(r*std::cos(angle),y,r*std::sin(angle));
                    if(glm::dot(n,light)<.55 || PlanetTerrain::WaterDepthMetres(glm::vec3(n),body.seed,body.seaLevel,radiusMetres,false,0,true)<20)continue;
                    microbialSystem=id;microbialPlanet=planet;microbialLanding=n;break;
                }
            }
        }
        if(microbialSystem<0){
            std::cerr<<"No generated microbial ocean found for the fish eligibility check\n";fail();
        }else{
            simulationTime=0;SelectCatalogue(microbialSystem);EnterSelectedSystem(true);
            scenePanel.SetVisible(false);ResizeInterface();starSystem.SelectPlanet(microbialPlanet);
            const auto center=starSystem.Position(microbialPlanet,0);
            const auto radial=starSystem.WeatherFrame(microbialPlanet,0)*microbialLanding;
            const double radius=starSystem.Planets()[microbialPlanet].radiusEarth*Astronomy::earthRadiusAu;
            starSystem.camera=center+radial*(radius*1.02);
            starSystem.SetWeather(0,0);
            starSystem.ToggleLanding(0,cameraFront,cameraUp);
            starSystem.MoveOnSurface({},Astronomy::observerLengthMetres*.5+7,cameraFront,cameraUp);
            sceneCacheValid=false;capture("microbial-ocean-underwater");
            const auto count=starSystem.VisibleFish();
            std::cout<<"Microbial ocean: depth="<<starSystem.DepthBelowWater()<<" m; fish="<<count<<"\n";
            if(starSystem.DepthBelowWater()<6.9 || count!=0 ||
                starSystem.Information(0).find("Microbial life")==std::string::npos)fail();
            starSystem.SetWeather(1,1);
        }
        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();
        const auto miller=BlackHole::PlanetPosition(simulationTime);
        const auto light=glm::normalize(-miller);
        const auto shore=glm::normalize(light*.45+glm::normalize(glm::cross(light,glm::dvec3(0,1,0))));
        cameraPos=miller+shore*(Astronomy::millerRadiusAu*1.1);
        ToggleLanding();
        MoveOnPlanetSurface({},Astronomy::observerLengthMetres*.5+7);
        fieldOfView=80;sceneCacheValid=false;
        capture("miller-underwater");
        if(DepthBelowWater()<6.9 || !landed)fail();
        MoveOnPlanetSurface({},-30);
        if(DepthBelowWater()>0 || !landed)fail();
        ToggleLanding();
        StartSolarSystem();reflect(true);refract(true);starSystem.SetEarthClouds(true);
    };
    const auto checkWeather=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();showWireframe=false;glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        simulationPlaying=false;simulationTime=0;trajectories=false;selectedTarget=-1;
        visionProfile=0;fieldOfView=45;lensFlareStrength=0;exposureEv=0;KeyCallback(window,1200,0,GLFW_PRESS,0);
        GLint target,viewport[4];glGetIntegerv(GL_FRAMEBUFFER_BINDING,&target);glGetIntegerv(GL_VIEWPORT,viewport);
        const char* vertex=R"(#version 330 core
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(p*2.0-1.0,0,1);})";
        const auto fragment=std::string("#version 330 core\n")+PlanetTerrain::ShaderFunctions()+PlanetTerrain::SurfaceDetailShaderFunctions()+R"(
uniform vec3 windNormal;
uniform float tileOffset;
uniform bool probeSurface;
uniform bool probeEarth;
uniform bool probeGround;
out vec4 result;
void main(){
    if(probeGround){
        vec3 p=vec3(gl_FragCoord.x*.013,.173,6.24);
        vec2 nearDetail=groundMicrostructure(p,.002,8.0);
        vec2 cutoffDetail=groundMicrostructure(p,.002,25.0);
        vec2 filtered=groundMicrostructure(p,.35,8.0);
        result=vec4(nearDetail,abs(cutoffDetail.x)+abs(cutoffDetail.y),abs(filtered.x)+abs(filtered.y));
        return;
    }
    if(probeEarth){
        float height=terrainHeight(windNormal);
        result=vec4(height,liquidCoverage(windNormal,height),
            earthMapped?earthMappedElevation(windNormal,earthGeography(windNormal)):0,
            earthMapped?liquidDepthMetres(windNormal,height,6371000.0):0);
        return;
    }
    float i=gl_FragCoord.x-.5;
    vec3 p=vec3(i*3.25+tileOffset,10,21);
    if(probeSurface)result=vec4(weatherWaveGradient(p,windNormal,false),weatherOceanFoam(p,windNormal));
    else result=vec4(weatherWaveHeight(p,windNormal),weatherWind(windNormal),0,1);
})";
        const auto program=compileShaderProgram(vertex,fragment.c_str());unsigned texture,fbo,vao;
        glGenTextures(1,&texture);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,128,1,0,GL_RGBA,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        glGenVertexArrays(1,&vao);glBindVertexArray(vao);glViewport(0,0,128,1);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
        const auto profile=PlanetWeather::Miller();
        const auto probeNormal=glm::normalize(glm::vec3(.3,.4,.7));
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"earthReliefMap"),4);
        // Unit zero holds the probe's render target, including before the Earth samples.
        glUniform1i(glGetUniformLocation(program,"earthDetailMap"),6);
        glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,0);glActiveTexture(GL_TEXTURE0);
        glUniform3fv(glGetUniformLocation(program,"windNormal"),1,glm::value_ptr(probeNormal));
        const auto probe=[&](const PlanetWeather::State& state,float tileOffset){
            PlanetWeather::Upload(program,state);
            glUniform1f(glGetUniformLocation(program,"tileOffset"),tileOffset);
            glDrawArrays(GL_TRIANGLES,0,3);glBindTexture(GL_TEXTURE_2D,texture);
            std::array<float,512> values{};
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,values.data());
            return values;
        };
        glUniform1i(glGetUniformLocation(program,"probeGround"),1);
        const auto detail=probe({},0);
        glUniform1i(glGetUniformLocation(program,"probeGround"),0);
        float heightSpan=0,materialSpan=0,leakedDetail=0;
        for(std::size_t i=0;i<detail.size();i+=4){
            heightSpan=std::max(heightSpan,std::abs(detail[i]-detail[0]));
            materialSpan=std::max(materialSpan,std::abs(detail[i+1]-detail[1]));
            leakedDetail=std::max(leakedDetail,detail[i+2]+detail[i+3]);
        }
        std::cout<<"Ground noise within 25 m: relief="<<heightSpan<<"; material="<<materialSpan<<"; outside and filtered="<<leakedDetail<<"\n";
        if(heightSpan<.001f || materialSpan<.02f || leakedDetail>1e-6f)fail();
        double maximumError=0;
        for(float wind:{0.f,1.f,3.f}){
            const auto state=PlanetWeather::Make(profile,4321,wind,1);
            const auto values=probe(state,0);
            for(int i=0;i<128;++i){maximumError=std::max(maximumError,std::abs(values[i*4]-PlanetWeather::WaveHeight(state,{i*3.25,10,21},probeNormal)));
                if(std::abs(values[i*4+1]-PlanetWeather::WindSpeed(state,probeNormal))>.01)fail();}
        }
        std::cout<<"CPU/GPU wind-wave maximum height error="<<maximumError<<" metres\n";if(maximumError>.002)fail();
        glUniform1i(glGetUniformLocation(program,"probeSurface"),1);
        const auto windy=PlanetWeather::Make(profile,0,3,0);
        const auto maxChange=[](const auto& a,const auto& b){
            float change=0;
            for(size_t i=0;i<a.size();++i)change=std::max(change,std::abs(a[i]-b[i]));
            return change;
        };
        float largestPhaseStep=0;
        for(int band=0;band<4;++band){
            const double omega=std::sqrt(9.81*glm::length(glm::vec3(windy.spectrum[band])));
            const double wrapTime=(band*1.618+glm::pi<double>())/omega;
            const auto before=PlanetWeather::Make(profile,wrapTime-.00005,3,0);
            const auto after=PlanetWeather::Make(profile,wrapTime+.00005,3,0);
            if(before.phases[band]>-3.f || after.phases[band]<3.f)fail();
            largestPhaseStep=std::max(largestPhaseStep,maxChange(probe(before,0),probe(after,0)));
        }
        const float tileStep=maxChange(probe(windy,0),probe(windy,4096));
        std::cout<<"Ocean shader continuity: max ripple/foam phase step="<<largestPhaseStep<<", max tile change="<<tileStep<<"\n";
        if(largestPhaseStep>.002f || tileStep>.0005f){std::cerr<<"Ocean highlights jumped at a phase or tile wrap\n";fail();}
        const auto& polarEarth=starSystem.Planets()[2];
        const double year=365.2422*Astronomy::secondsPerDay;
        glUniform1i(glGetUniformLocation(program,"probeEarth"),1);
        glUniform1i(glGetUniformLocation(program,"earthPoles"),1);
        glActiveTexture(GL_TEXTURE4);
        const auto earthRelief=PlanetTerrain::LoadEarthReliefTexture();
        glUniform1i(glGetUniformLocation(program,"earthMapped"),earthRelief!=0);
        glActiveTexture(GL_TEXTURE0);
        if(!earthRelief)fail();
        glUniform1f(glGetUniformLocation(program,"terrainSeed"),static_cast<float>(polarEarth.seed));
        glUniform1f(glGetUniformLocation(program,"seaLevel"),polarEarth.seaLevel);
        unsigned earthDetail=0;
        glm::ivec2 earthDetailOrigin(0);
        const auto samplePolar=[&](const glm::vec3& normal,double date){
            const float winter=PlanetTerrain::ArcticWinter(date);
            glUniform3fv(glGetUniformLocation(program,"windNormal"),1,glm::value_ptr(normal));
            glUniform1f(glGetUniformLocation(program,"arcticWinter"),winter);
            PlanetTerrain::BindEarthReliefDetail(normal,earthDetail,earthDetailOrigin);
            glUniform1i(glGetUniformLocation(program,"earthDetailed"),true);
            glUniform2f(glGetUniformLocation(program,"earthDetailOrigin"),float(earthDetailOrigin.x),float(earthDetailOrigin.y));
            const auto values=probe({},0);
            const float cpuHeight=PlanetTerrain::SurfaceElevation(normal,polarEarth.seed,0,polarEarth.seaLevel,1,0,
                false,nullptr,true,winter);
            const float cpuWater=PlanetTerrain::WaterCoverage(normal,polarEarth.seed,values[0],polarEarth.seaLevel,true,winter);
            if(std::abs(values[0]-cpuHeight)>.0001f || std::abs(values[1]-cpuWater)>.002f){
                std::cerr<<"Earth terrain CPU/GPU mismatch at "<<normal.x<<','<<normal.y<<','<<normal.z
                    <<"; height "<<cpuHeight<<'/'<<values[0]<<"; liquid "<<cpuWater<<'/'<<values[1]<<"\n";
                fail();
            }
            return glm::vec4(values[0],values[1],values[2],values[3]);
        };
        const auto antarctica=samplePolar({0,-1,0},year*.20);
        const auto arctic=samplePolar({0,1,0},year*.70);
        const auto margin=glm::normalize(glm::vec3(-.26f,.96f,.025f));
        const auto winterMargin=samplePolar(margin,year*.20),summerMargin=samplePolar(margin,year*.70);
        if(antarctica.x<.12f || antarctica.y>.01f ||
            std::abs(arctic.x)>.0001f || arctic.y>.01f || summerMargin.y-winterMargin.y<.25f){
            std::cerr<<"Earth polar terrain or seasonal sea ice failed\n";fail();
        }
        const auto geographicDirection=[](double latitude,double longitude){
            latitude=glm::radians(latitude);longitude=glm::radians(longitude);
            return glm::dvec3(std::cos(latitude)*std::cos(longitude),std::sin(latitude),-std::cos(latitude)*std::sin(longitude));
        };
        for(const auto& site:std::array{
            std::tuple{"Himalayas",27.9881,86.9253,7900.f,8300.f,false},
            std::tuple{"Alps",45.8326,6.8652,3970.f,4180.f,false},
            std::tuple{"Rockies",39.74,-104.99,900.f,5000.f,false},
            std::tuple{"Iceland",65.0,-18.0,300.f,2600.f,false},
            std::tuple{"Black Hills",43.866,-103.532,1860.f,1990.f,false},
            std::tuple{"Death Valley",36.25,-116.825,-105.f,-60.f,false},
            std::tuple{"Mariana Trench",11.3693,142.5889,-10600.f,-10200.f,true},
            std::tuple{"Puerto Rico Trench",19.70,-67.30,-8500.f,-8150.f,true},
            std::tuple{"Tonga Trench",-23.255,-174.726,-10900.f,-10500.f,true},
            std::tuple{"Pacific",0.0,-145.0,-8000.f,-1000.f,true},
            std::tuple{"Lake Michigan",44.0,-87.0,120.f,240.f,true}}){
            const auto& [name,latitude,longitude,minimum,maximum,water]=site;
            const auto n=glm::vec3(geographicDirection(latitude,longitude));
            const auto sample=samplePolar(n,0);
            const float elevation=sample.z;
            std::cout<<"Earth map "<<name<<": elevation="<<elevation<<" m, liquid coverage="<<sample.y<<"\n";
            if(elevation<minimum || elevation>maximum || (water?sample.y<.95f:sample.y>.05f)
                || std::abs(PlanetTerrain::EarthGeography(n).x-elevation)>8.f
                || (elevation<-1000 && std::abs(sample.w+elevation)>1.f))fail();
        }
        glUniform1i(glGetUniformLocation(program,"earthMapped"),0);
        glUniform1i(glGetUniformLocation(program,"earthPoles"),0);
        glUniform1i(glGetUniformLocation(program,"layeredTerrain"),1);
        glUniform1f(glGetUniformLocation(program,"terrainSeed"),514239.f);
        glUniform1f(glGetUniformLocation(program,"seaLevel"),-1);
        int varyingSamples=0;
        float stackError=0;
        for(int index=0;index<28;++index){
            const auto n=glm::vec3(geographicDirection(-65+index*5.1,-165+index*29.17));
            glUniform3fv(glGetUniformLocation(program,"windNormal"),1,glm::value_ptr(n));
            const float gpu=probe({},0)[0];
            const float cpu=PlanetTerrain::SurfaceElevation(n,514239,0,-1,1,0,false,nullptr,false,0,true);
            const float original=PlanetTerrain::SurfaceElevation(n,514239,0,-1,1,0);
            stackError=std::max(stackError,std::abs(cpu-gpu));
            varyingSamples+=std::abs(cpu-original)>.004f;
        }
        std::cout<<"Generated terrain stacks: changed samples="<<varyingSamples<<"; CPU/GPU error="<<stackError<<"\n";
        if(varyingSamples<16 || stackError>.001f)fail();
        glBindFramebuffer(GL_FRAMEBUFFER,target);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glEnable(GL_DEPTH_TEST);glBindVertexArray(0);
        glDeleteProgram(program);glDeleteTextures(1,&earthRelief);glDeleteTextures(1,&earthDetail);glDeleteTextures(1,&texture);
        glDeleteFramebuffers(1,&fbo);glDeleteVertexArrays(1,&vao);
        starSystem.SetEarthClouds(false);
        for(const auto& [name,n]:std::array{
            std::pair{"earth-geography-americas",geographicDirection(18,-93)},
            std::pair{"earth-geography-africa-europe",geographicDirection(21,24)},
            std::pair{"earth-geography-asia-pacific",geographicDirection(20,115)}}){
            double bestAlignment=-2,bestTime=0;
            for(int hour=0;hour<24;++hour){const double date=hour*3600.;
                const double alignment=glm::dot(starSystem.WeatherFrame(2,date)*n,glm::normalize(-starSystem.Position(2,date)));
                if(alignment>bestAlignment){bestAlignment=alignment;bestTime=date;}
            }
            simulationTime=bestTime;
            const auto frame=starSystem.WeatherFrame(2,bestTime);
            const auto radial=frame*n;
            starSystem.camera=starSystem.Position(2,bestTime)+radial*(Astronomy::earthRadiusAu*3.4);
            cameraFront=glm::vec3(-radial);cameraUp=glm::vec3(frame[1]);
            sceneCacheValid=false;capture(name);
        }
        for(const auto& [query,shot]:std::array{
            std::pair{"Mount Everest","earth-everest-terrain"},
            std::pair{"Black Hills","earth-black-hills-terrain"},
            std::pair{"Mariana Trench","earth-mariana-trench-seafloor"}}){
            const auto sites=navigationCatalog.Find(query,simulationTime);
            if(sites.empty() || sites.front().kind!=NavigationEntry::Kind::SurfaceRegion){fail();continue;}
            const auto& site=sites.front();
            if(site.surfaceView==NavigationEntry::SurfaceView::Terrain){
                double brightest=-1;
                for(int hour=0;hour<24;++hour){
                    const double time=hour*3600.;
                    const auto radial=starSystem.WeatherFrame(2,time)*site.surfaceNormal;
                    const double light=glm::dot(radial,glm::normalize(-starSystem.Position(2,time)));
                    if(light>brightest){brightest=light;simulationTime=time;}
                }
            }
            GoToNavigation(site);
            scenePanel.SetVisible(false);ResizeInterface();sceneCacheValid=false;
            if(site.surfaceView==NavigationEntry::SurfaceView::Seafloor){
                // At trench depth the seafloor needs artificial light.
                const bool hadLight=flashlightEnabled;
                if(hadLight)KeyCallback(window,FlashlightMenuCommand,0,GLFW_PRESS,0);
                const auto unlit=capture("earth-mariana-trench-unlit",false,{},true);
                KeyCallback(window,FlashlightMenuCommand,0,GLFW_PRESS,0);
                if(capture(shot)==unlit)fail();
                if(!hadLight)KeyCallback(window,FlashlightMenuCommand,0,GLFW_PRESS,0);
                const double depth=starSystem.DepthBelowWater();
                std::cout<<"Mariana waypoint: underwater depth="<<depth<<" m\n";
                if(depth<10000 || depth>10600)fail();
                if(starSystem.IsLanded())starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            }else{
                capture(shot);
                const auto offset=starSystem.camera-starSystem.Position(site.body,simulationTime);
                const auto n=glm::vec3(glm::transpose(starSystem.WeatherFrame(site.body,simulationTime))*glm::normalize(offset));
                const double clearance=(glm::length(offset)-Astronomy::earthRadiusAu)*Astronomy::metresPerAu-PlanetTerrain::EarthGeography(n).x;
                std::cout<<query<<" waypoint: clearance="<<clearance<<" m\n";
                if(clearance<3200 || clearance>10000 || starSystem.DepthBelowWater()>0)fail();
            }
        }
        starSystem.SetEarthClouds(true);
        simulationTime=0;
        const auto weather=starSystem.WeatherState(2,0);const auto earth=starSystem.Position(2,0);
        int active=-1;double illumination=-2;
        for(int i=0;i<3;++i)if(weather.storms[i].w>0){const double day=glm::dot(starSystem.WeatherFrame(2,0)*glm::dvec3(weather.storms[i]),glm::normalize(-earth));if(day>illumination){active=i;illumination=day;}}
        if(active<0){std::cerr<<"Earth has no visible seeded cyclone\n";fail();return;}
        const auto normal=glm::dvec3(weather.storms[active]);
        const auto orientation=starSystem.WeatherFrame(2,0);
        const auto radial=orientation*normal;
        starSystem.camera=earth+radial*(Astronomy::earthRadiusAu*4);
        cameraFront=glm::vec3(-radial);cameraUp=glm::vec3(orientation[1]);
        starSystem.SetWeather(1,0);sceneCacheValid=false;const auto quiet=capture("weather-earth-cloud-distribution");
        starSystem.SetWeather(1,1);sceneCacheValid=false;const auto storm=capture("weather-earth-typhoon-eye-and-bands");
        if(quiet==storm){std::cerr<<"Cyclone winds/clouds made no visible contribution\n";fail();}
        KeyCallback(window,WeatherMenuCommand,0,GLFW_PRESS,0);
        const auto weatherOff=starSystem.WeatherState(2,0);
        const auto clearWeather=capture("weather-earth-menu-off");
        if(weatherEnabled || clearWeather==storm || weatherOff.parameters.x!=0 ||
            weatherOff.storms[active].w!=0 || weatherOff.auroraAxis!=weather.auroraAxis)fail();
#ifdef _WIN32
        if(engineMenu.Checked(WeatherMenuCommand))fail();
#endif
        KeyCallback(window,WeatherMenuCommand,0,GLFW_PRESS,0);
#ifdef _WIN32
        if(!engineMenu.Checked(WeatherMenuCommand))fail();
#endif
        sceneCacheValid=false;const auto paused=capture("weather-earth-storm-paused");if(paused!=storm)fail();
        simulationTime=3600;const auto nextEarth=starSystem.Position(2,simulationTime);
        const auto nextRadial=starSystem.WeatherFrame(2,simulationTime)*normal;
        starSystem.camera=nextEarth+nextRadial*(Astronomy::earthRadiusAu*4);cameraFront=glm::vec3(-nextRadial);cameraUp=glm::vec3(starSystem.WeatherFrame(2,simulationTime)[1]);
        sceneCacheValid=false;if(capture("weather-earth-storm-one-hour")==storm)fail();
        starSystem.SetWeather(1,1);simulationTime=0;
        for(int hemisphere:{1,-1}){
            const auto pole=glm::dvec3(starSystem.WeatherState(2,0).auroraAxis);
            const auto east=glm::normalize(glm::cross(glm::dvec3(0,0,1),pole)),north=glm::cross(pole,east);
            glm::dvec3 oval{};double darkest=2;
            double darkDate=0,brightDate=0,bestSun=-2;
            for(int month=0;month<12;++month){
              const double date=year*month/12;
              const auto polarFrame=starSystem.WeatherFrame(2,date);
              const auto sun=glm::normalize(-starSystem.Position(2,date));
              const double polarDay=glm::dot(polarFrame[1]*double(hemisphere),sun);
              if(polarDay>bestSun){bestSun=polarDay;brightDate=date;}
              for(int i=0;i<16;++i){
                const double angle=i*glm::two_pi<double>()/16;
                const auto n=pole*(hemisphere*std::cos(.32))+(east*std::cos(angle)+north*std::sin(angle))*std::sin(.32);
                const double day=glm::dot(polarFrame*n,sun);
                if(day<darkest){darkest=day;oval=n;darkDate=date;}
              }
            }
            const auto results=navigationCatalog.Find(hemisphere>0?"Artic":"Antarctica",brightDate);
            if(results.empty() || results.front().kind!=NavigationEntry::Kind::SurfaceRegion ||
                results.front().surfaceNormal.y!=hemisphere){fail();continue;}
            starSystem.SetEarthClouds(false);simulationTime=brightDate;
            GoToNavigation(results.front());
            const auto brightFrame=starSystem.WeatherFrame(2,brightDate);
            const auto offset=starSystem.camera-starSystem.Position(2,brightDate);
            if(glm::dot(glm::normalize(offset),brightFrame[1]*double(hemisphere))<.999)fail();
            capture(hemisphere>0?"earth-arctic-pack-ice":"earth-antarctica-ice-sheet");
            // The daylight site enabled rotation follow. Release it before
            // jumping seasons so it cannot move the manually placed night camera.
            starSystem.ReleaseCamera();
            starSystem.SetEarthClouds(true);simulationTime=darkDate;
            const auto darkFrame=starSystem.WeatherFrame(2,darkDate);
            const auto radial=darkFrame*oval;
            starSystem.camera=starSystem.Position(2,darkDate)+radial*(Astronomy::earthRadiusAu*2.2);
            cameraFront=glm::vec3(-radial);cameraUp=glm::vec3(darkFrame*east);
            const std::string name=hemisphere>0?"earth-aurora-borealis":"earth-aurora-australis";
            starSystem.SetAuroraMode(AuroraMode::Off);sceneCacheValid=false;const auto off=capture((name+"-off").c_str());
            starSystem.SetAuroraMode(AuroraMode::Full);sceneCacheValid=false;const auto on=capture(name.c_str());
            size_t green=0;for(size_t p=0;p<on.size();p+=3)if(on[p+1]>off[p+1]+3 && on[p+1]>on[p]*1.2)++green;
            std::cout<<name<<" green emission pixels="<<green<<"\n";
            if(green<40){std::cerr<<"Earth is missing a night-side auroral oval\n";fail();}
        }
        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();selectedTarget=-1;trajectories=false;simulationPlaying=false;
        blackHoleResolution=1;blackHole.SetWeather(1,1);blackHole.SetAtmospheresEnabled(true);
        const auto centre=BlackHole::PlanetPosition(0),toward=glm::normalize(-centre);
        const auto side=glm::normalize(glm::cross(toward,glm::dvec3(0,1,0)));
        landed=followPlanet=followSelected=followSpacecraft=false;
        fieldOfView=65;visionProfile=0;lensFlareStrength=0;exposureEv=0;
        const auto readLinearScene=[&](){
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            std::vector<float> pixels(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());return pixels;
        };
        for(bool sunset:{false,true}){
            const auto radial=glm::normalize(toward*(sunset?.02:.5)+side*(sunset?.9998:.866));
            cameraPos=centre+radial*(blackHole.PlanetSurfaceRadius(glm::vec3(radial),0)+2/Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);cameraFront=glm::vec3(toward);
            KeyCallback(window,1200,0,GLFW_PRESS,0);sceneCacheValid=false;capture(sunset?"miller-sunset-gargantua-hdr":"miller-daylight-gargantua-hdr");
            const auto throughCloud=readLinearScene();
            if(sunset){
                // Compare a cold march with a warm history after cycling every
                // strip. Force scene redraws at the same camera and world time.
                const auto priorHits=blackHole.CloudHistoryHits();
                for(int i=0;i<6;++i){
                    sceneCacheValid=false;
                    float dt=.016f;
                    Update(dt);
                }
                sceneCacheValid=false;
                capture("miller-sunset-cloud-history");
                const auto reused=readLinearScene();
                if(reused.empty() || reused.size()!=throughCloud.size()){fail();return;}
                double relativeError=0;
                for(size_t i=0;i<reused.size();++i)
                    relativeError+=std::abs(reused[i]-throughCloud[i])/std::max(1.f,std::abs(throughCloud[i]));
                relativeError/=reused.size();
                const auto hits=blackHole.CloudHistoryHits()-priorHits;
                std::cout<<"Miller cloud history reuses "<<hits<<", mean normalized error "<<relativeError<<"\n";
                if(hits<6 || !(relativeError<.002))fail();
            }
            blackHole.SetWeatherCloudsEnabled(false);sceneCacheValid=false;
            capture(sunset?"miller-sunset-disc-clear-air":"miller-disc-clear-air");
            const auto clearAir=readLinearScene();
            size_t extinguished=0,partial=0,gained=0;
            for(size_t p=0;p<clearAir.size();p+=4){
                const float clearSignal=clearAir[p+3]-2.f,cloudSignal=throughCloud[p+3]-2.f;
                if(clearSignal<.9f || std::max({clearAir[p],clearAir[p+1],clearAir[p+2]})<=1.f)continue;
                extinguished+=cloudSignal>=0 && cloudSignal<.0005f;
                partial+=cloudSignal>.01f && cloudSignal<clearSignal-.035f;
                gained+=cloudSignal>clearSignal+.005f;
            }
            std::cout<<"Kerr disk through Miller clouds ("<<(sunset?"sunset":"daylight")
                <<"): "<<partial<<" partially attenuated, "<<extinguished<<" extinguished, "<<gained<<" gained emission\n";
            // The daylight view is under a dense bank. The sunset view
            // crosses its thinner edge and exercises partial transmission.
            if((sunset?partial:extinguished)<100 || gained>0){
                std::cerr<<"Clouds did not consistently attenuate Kerr disk emission\n";fail();
            }
            if(!sunset){
                blackHole.SetAccretionPlaneEnabled(false);sceneCacheValid=false;
                capture("miller-daylight-disk-volume-clear");
                const auto clearVolume=readLinearScene();
                blackHole.SetWeatherCloudsEnabled(true);sceneCacheValid=false;
                capture("miller-daylight-disk-volume-through-weather");
                const auto coveredVolume=readLinearScene();
                blackHole.SetAccretionCloudsEnabled(false);sceneCacheValid=false;
                capture("miller-daylight-weather-only");
                const auto weatherOnlyScene=readLinearScene();
                blackHole.SetWeatherCloudsEnabled(false);sceneCacheValid=false;
                capture("miller-daylight-background");
                const auto background=readLinearScene();
                blackHole.SetAccretionCloudsEnabled(true);
                blackHole.SetAccretionPlaneEnabled(true);
                size_t emitting=0,obscured=0,leaks=0;
                for(size_t p=0;p<clearVolume.size();p+=4){
                    const float clearGas=clearVolume[p]-background[p];
                    if(clearVolume[p+3]<2.9f || clearGas<.10f)continue;
                    ++emitting;
                    const float visibility=(coveredVolume[p+3]-2.f)/(clearVolume[p+3]-2.f);
                    const float coveredGas=coveredVolume[p]-weatherOnlyScene[p];
                    if(visibility<.12f && coveredGas<clearGas*.2f)++obscured;
                    if(visibility>1.005f)++leaks;
                }
                std::cout<<"Miller foreground cloud occlusion of volume-only disk rays: "<<obscured
                    <<" of "<<emitting<<"; brightened="<<leaks<<"\n";
                if(emitting<100 || obscured<100 || leaks){
                    std::cerr<<"Disk gas without a plane hit escaped foreground clouds\n";fail();
                }
            }
            if(!sunset){
                blackHole.SetAtmospheresEnabled(false);sceneCacheValid=false;capture("miller-disc-without-atmosphere");
                blackHole.SetAccretionCloudsEnabled(false);sceneCacheValid=false;capture("miller-disc-plane-only");
                blackHole.SetAccretionCloudsEnabled(true);blackHole.SetAtmospheresEnabled(true);
            }
            if(sunset){
                // Frame the upper arc and the ocean together at the terminator.
                const auto tangent=glm::normalize(toward-radial*glm::dot(toward,radial));
                cameraFront=glm::vec3(glm::normalize(tangent+radial*.44));
                fieldOfView=60;sceneCacheValid=false;
                const auto hdrCapture=capture("miller-ocean-marine-haze-hdr");
                const auto marine=readLinearScene();
                GLint width,height;
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
                const auto skyBand=[&](float bottom,float top){
                    glm::dvec3 total(0);size_t samples=0;
                    for(int y=static_cast<int>(height*bottom);y<height*top;++y){
                        for(int x=width/3;x<2*width/3;++x){
                            const size_t p=(static_cast<size_t>(y)*width+x)*4;
                            if(marine[p+3]>1.5f)continue;
                            total+=glm::dvec3(marine[p],marine[p+1],marine[p+2]);++samples;
                        }
                    }
                    return total/static_cast<double>(std::max<size_t>(samples,1));
                };
                const auto horizon=skyBand(.20f,.27f),upperSky=skyBand(.77f,.86f);
                std::cout<<"Miller marine haze: horizon RGB="<<horizon.r<<","<<horizon.g<<","<<horizon.b
                    <<"; upper sky RGB="<<upperSky.r<<","<<upperSky.g<<","<<upperSky.b<<"\n";
                if(horizon.g<.34 || horizon.b<horizon.r*.80 || horizon.g<upperSky.g*1.8){
                    std::cerr<<"Miller is missing a pale scattering layer near its ocean horizon\n";fail();
                }
                // The faint outer gas changes the disk tag with almost no
                // change in the scene's air light across the same edge.
                size_t edgeSamples=0,seams=0;
                int largestDarkStep=0;
                if(hdrCapture.size()==static_cast<size_t>(width)*height*3){
                    for(int y=height/4;y<height*3/5;++y){
                        for(int x=width/3;x<width/2;++x){
                            const size_t pixel=static_cast<size_t>(y)*width+x;
                            const size_t left=(pixel-2)*4,right=(pixel+2)*4;
                            if(marine[left+3]>1.5f || marine[right+3]<=1.5f ||
                                std::abs(marine[left+1]-marine[right+1])>.12f*marine[left+1])continue;
                            const int darkStep=hdrCapture[(pixel-2)*3+1]-hdrCapture[(pixel+2)*3+1];
                            largestDarkStep=std::max(largestDarkStep,darkStep);
                            ++edgeSamples;
                            if(darkStep>16)++seams;
                        }
                    }
                }
                std::cout<<"Miller HDR haze across disk rim: "<<edgeSamples<<" edge samples; "<<seams
                    <<" dark seams; largest drop="<<largestDarkStep<<"\n";
                if(edgeSamples<50 || seams){
                    std::cerr<<"HDR darkened foreground air at the disk boundary\n";fail();
                }
                KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);sceneCacheValid=false;
                capture("miller-ocean-marine-haze-auto");
                cameraFront=glm::vec3(toward);fieldOfView=65;
            }
            blackHole.SetWeatherCloudsEnabled(true);sceneCacheValid=false;
            KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);sceneCacheValid=false;
            capture(sunset?"miller-sunset-gargantua-pure":"miller-daylight-gargantua-pure");
            if(!sunset){
                cameraFront=glm::normalize(glm::vec3(-toward+radial*glm::dot(toward,radial)));
                optics.SetAutoExposure(true);sceneCacheValid=false;const auto horizon=capture("miller-pure-daylight-away-from-gargantua");
                double luminance=0;for(auto value:horizon)luminance+=value;luminance/=horizon.size();
                std::cout<<"Miller daylight away from Gargantua mean display="<<luminance<<"\n";
                if(luminance<8){std::cerr<<"Miller daytime remained dark when the bright disk left view\n";fail();}
            }
        }
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto waveRadius=blackHole.PlanetSurfaceRadius(glm::vec3(toward),0);
        KeyCallback(window,WeatherMenuCommand,0,GLFW_PRESS,0);
        const auto calmRadius=blackHole.PlanetSurfaceRadius(glm::vec3(toward),0);
        KeyCallback(window,WeatherMenuCommand,0,GLFW_PRESS,0);
        const auto restoredRadius=blackHole.PlanetSurfaceRadius(glm::vec3(toward),0);
        if(calmRadius!=blackHole.ResolveTarget(1,0).radius ||
            std::abs(waveRadius-calmRadius)*Astronomy::metresPerAu<.01 || restoredRadius!=waveRadius)fail();
        const auto millerPole=BlackHole::PlanetRotationDouble(0,0)[1];
        int width,height;
        glfwGetFramebufferSize(window,&width,&height);
        for(int hemisphere:{1,-1}){
            const auto radial=glm::normalize(millerPole*(.97*hemisphere)+toward*.24);
            cameraPos=centre+radial*(Astronomy::millerRadiusAu*3);
            cameraFront=glm::vec3(-radial);
            cameraUp=glm::vec3(side);
            fieldOfView=45;
            const std::string label=hemisphere>0?"miller-north-polar-ocean":"miller-south-polar-ocean";
            blackHole.SetWeatherCloudsEnabled(false);sceneCacheValid=false;
            const auto clear=capture((label+"-clear").c_str());
            blackHole.SetWeatherCloudsEnabled(true);sceneCacheValid=false;
            const auto cloudy=capture(label.c_str());
            int clearOcean=0,visibleOcean=0,samples=0;
            for(int y=height/2-height/12;y<height/2+height/12;y+=4){
                for(int x=width/2-height/12;x<width/2+height/12;x+=4){
                    const size_t p=(static_cast<size_t>(y)*width+x)*3;
                    clearOcean+=clear[p+2]>1.25f*clear[p] && clear[p+2]>clear[p+1]+4;
                    visibleOcean+=cloudy[p+2]>1.25f*cloudy[p] && cloudy[p+2]>cloudy[p+1]+4;
                    ++samples;
                }
            }
            std::cout<<label<<": blue ocean "<<visibleOcean<<"/"<<samples<<" with clouds, "<<clearOcean<<" in clear air\n";
            if(clearOcean<samples*.95 || visibleOcean<samples*.65 || cloudy==clear){
                std::cerr<<"Miller polar view lost open water or cloud detail\n";fail();
            }
        }
        const auto mann=BlackHole::PlanetPosition(0,1),toGargantua=glm::normalize(-mann);
        const auto mannSide=glm::normalize(glm::cross(toGargantua,glm::dvec3(0,1,0)));
        for(bool ground:{false,true}){
            const auto radial=glm::normalize(toGargantua*(ground?.35:-.6)+mannSide*(ground?.93675:.8));
            cameraPos=mann+radial*(ground?blackHole.PlanetSurfaceRadius(glm::vec3(radial),0,1)+2/Astronomy::metresPerAu:InterstellarWorlds::Get(1).radiusEarth*Astronomy::earthRadiusAu*5);
            cameraFront=glm::vec3(ground?glm::normalize(toGargantua-radial*glm::dot(toGargantua,radial)+radial*.10):glm::normalize(-radial+toGargantua*.4));cameraUp=glm::vec3(radial);
            if(!ground)cameraUp=glm::vec3(mannSide);fieldOfView=ground?65:100;
            KeyCallback(window,1200,0,GLFW_PRESS,0);sceneCacheValid=false;capture(ground?"mann-frozen-daylight-hdr":"mann-orbit-hdr");
            KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);sceneCacheValid=false;
            capture(ground?"mann-frozen-daylight-pure":"mann-orbit-pure");
        }
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto ship=blackHole.SpacecraftPosition();
        const auto shipFrame=glm::dmat3(blackHole.TargetRotation(9,simulationTime));
        fieldOfView=45;
        for(bool oblique:{false,true}){
            const auto offset=glm::normalize(shipFrame*(oblique?glm::dvec3(.65,.25,1):glm::dvec3(0,0,1)));
            cameraPos=ship+offset*((oblique?180.:140.)/Astronomy::metresPerAu);
            cameraFront=glm::normalize(glm::vec3(blackHole.ObservedSpacecraftPosition(cameraPos,simulationTime)-cameraPos));
            cameraUp=glm::vec3(shipFrame[1]);sceneCacheValid=false;
            capture(oblique?"endurance-module-details-oblique":"endurance-twelve-module-face");
        }
        // Inspect both instrument banks in the same light as the hull.
        for(int view:{1,2}){
            SetVehicleView(view);
            CameraMotion::Look(cameraFront,cameraUp,0,-.24f,true);
            capture(view==1?"endurance-flight-deck":"ranger-flight-deck");
            checkModelRays(view==1?"endurance-flight-deck-dxr":"ranger-flight-deck-dxr",1);
        }
        SetVehicleView(0);
        std::cout<<"Weather checks "<<(success?"PASSED":"FAILED")<<"\n";
    };
    const auto checkLensing=[&](){
        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();
        // A fixed geodesic-reference camera, independent of cinematic framing.
        cameraPos={0,0,BlackHole::HorizonRadius()*12.0};cameraFront={0,0,-1};cameraUp={0,1,0};
        selectedTarget=-1;trajectories=false;visionProfile=0;lensFlareStrength=0;
        fieldOfView=45;blackHoleResolution=1;exposureEv=0;
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        for(double testSpin:{.8,.98,-.8})for(int pass:{0,1,2}){
            const int budget=pass==0?160:384;
            if(pass==2 && testSpin!=.8)continue;
            blackHole.SetSpin(testSpin);blackHole.SetRayBudget(budget);sceneCacheValid=false;
            KeyCallback(window,pass==2?1345:1343,0,GLFW_PRESS,0);
            const double charge=blackHole.Charge();
            const std::string suffix=(charge>0?"-charged":"")+std::string("-")+std::to_string(budget)
                +"-spin-"+std::to_string(static_cast<int>(std::round(testSpin*100)));
            blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::None);
            capture(("kerr-shadow"+suffix).c_str());
            blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::RayStatus);sceneCacheValid=false;
            const auto mask=capture(("kerr-ray-status"+suffix).c_str());
            int w,h;glfwGetFramebufferSize(window,&w,&h);
            size_t captured=0,unresolved=0,total=0;
            for(int y=h/2-h/25;y<h/2+h/25;++y)for(int x=w/2-h/25;x<w/2+h/25;++x){
                const auto p=(static_cast<size_t>(y)*w+x)*3;
                if(mask[p]>100 && mask[p+1]<30){if(mask[p+2]<30)++captured;else if(mask[p+2]>100)++unresolved;}
                ++total;
            }
            std::cout<<"Ray status spin="<<testSpin<<" charge="<<charge<<" budget="<<budget<<"; center captured="<<captured<<" unresolved="<<unresolved<<" total="<<total<<"\n";
            if(captured<total*.9){std::cerr<<"Center of Kerr shadow was not captured\n";fail();}
            unsigned compared=0,mismatches=0,unfinished=0;
            const auto toDisk=glm::transpose(InterstellarWorlds::Orientation());
            for(int y=h/16;y<h*15/16;y+=std::max(1,h/60))for(int x=w/16;x<w*15/16;x+=std::max(1,w/80)){
                const auto p=(static_cast<size_t>(y)*w+x)*3;
                const bool red=mask[p]>100 && mask[p+1]<30 && mask[p+2]<30;
                const bool blue=mask[p+2]>100 && mask[p]<30 && mask[p+1]<30;
                const bool purple=mask[p]>100 && mask[p+2]>100 && mask[p+1]<30;
                if(!red && !blue && !purple)continue;
                const double u=(2*(x+.5)/w-1)*static_cast<double>(w)/h*std::tan(glm::radians(22.5));
                const double v=(2*(y+.5)/h-1)*std::tan(glm::radians(22.5));
                const auto right=glm::normalize(glm::cross(glm::dvec3(cameraFront),glm::dvec3(cameraUp)));
                const auto up=glm::normalize(glm::cross(right,glm::dvec3(cameraFront)));
                const auto ray=KerrSpacetime::PastRay(toDisk*cameraPos,toDisk*glm::normalize(glm::dvec3(cameraFront)+right*u+up*v),BlackHole::HorizonRadius(),blackHole.Spin(),charge);
                const auto reference=KerrCaptureReference::Evaluate(ray,BlackHole::HorizonRadius(),blackHole.Spin(),charge);
                if(std::abs(reference.margin)<.02)continue; // Exclude the critical curve's pixel-scale ambiguity.
                ++compared;
                if(purple)++unfinished;else if(red!=reference.captured)++mismatches;
            }
            std::cout<<"Carter capture reference: compared="<<compared<<" mismatches="<<mismatches<<" unfinished="<<unfinished<<"\n";
            if(mismatches || (budget==384 && unfinished)){std::cerr<<"GPU rays disagree with the independent capture potential\n";fail();}

        }
        blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::None);blackHole.SetSpin(0);sceneCacheValid=false;
        capture("schwarzschild-shadow-reference");
        blackHole.SetSpin(.8);blackHole.SetRayBudget(160);sceneCacheValid=false;
        // Compare the real pre/post-lens sky with an independent, small-angle
        // point-lens prediction on both sides of the Einstein ring.
        fieldOfView=6.f;
        for(double lightYears:{1.0,4.0}){
            const double distance=lightYears*Astronomy::auPerLightYear;
            const double einstein=std::sqrt(2.0*BlackHole::HorizonRadius()/distance);
            const double offset=.75*einstein;
            const auto aim=glm::normalize(MilkyWayModel::CenterAu());
            const auto right=glm::normalize(glm::cross(aim,MilkyWayModel::Orientation()[1]));
            cameraPos=glm::normalize(-aim+right*offset)*distance;
            cameraFront=glm::vec3(aim);cameraUp=glm::vec3(glm::cross(right,aim));sceneCacheValid=false;
            capture(lightYears==1?"gargantua-galaxy-lensing-1ly":"gargantua-galaxy-lensing-4ly");
            const auto lensed=readSceneInput();
            glBindTexture(GL_TEXTURE_2D,blackHole.LensingSourceColorTexture());
            int w=0,h=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            std::vector<float> source(size_t(w)*h*4);
            if(source.empty() || source.size()!=lensed.size()){fail();continue;}
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,source.data());
            const double focal=.5*h/std::tan(glm::radians(double(fieldOfView))*.5);
            const glm::dvec2 center(.5*w-.5-offset*focal,.5*h-.5);
            const double ring=focal*einstein;
            const auto pixel=[w](const auto& image,int x,int y){
                const auto i=(size_t(y)*w+x)*4;
                return glm::dvec3(image[i],image[i+1],image[i+2]);
            };
            int tested=0,matched=0;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                const glm::dvec2 delta=glm::dvec2(x,y)-center;
                const double r2=glm::dot(delta,delta)/(ring*ring);
                if(r2<.49 || r2>2.56)continue;
                const auto mapped=glm::dvec2(x,y)-delta/r2;
                const glm::ivec2 lo(glm::floor(mapped));
                if(lo.x<0 || lo.y<0 || lo.x+1>=w || lo.y+1>=h)continue;
                const auto t=glm::fract(mapped);
                const auto predicted=glm::mix(glm::mix(pixel(source,lo.x,lo.y),pixel(source,lo.x+1,lo.y),t.x),
                    glm::mix(pixel(source,lo.x,lo.y+1),pixel(source,lo.x+1,lo.y+1),t.x),t.y);
                const double movement=glm::length(predicted-pixel(source,x,y));
                if(movement<.0001)continue;
                ++tested;
                if(glm::length(predicted-pixel(lensed,x,y))<movement*.20)++matched;
            }
            std::cout<<"Gargantua galaxy at "<<lightYears<<" ly: predicted ring "<<ring
                     <<" px; matched "<<matched<<" of "<<tested<<" sky samples\n";
            if(tested<100 || matched<tested*.90)fail();
        }
        fieldOfView=45;
        std::cout<<"Lensing checks "<<(success?"PASSED":"FAILED")<<"\n";
    };
    const auto checkWormhole=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);navigationPanel.Hide();ResizeInterface();
        simulationPlaying=false;simulationTime=0;trajectories=false;lensFlareStrength=0;visionProfile=0;
        navigationSelectionValid=false;fieldOfView=45;exposureEv=0;
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto paired=navigationCatalog.Find("Gargantua Wormhole",0);
        if(paired.size()!=1 || paired.front().system!=0 || paired.front().body!=12 || !paired.front().wormhole){
            std::cerr<<"Paired mouth lookup failed\n";fail();return;
        }
        ActivateNavigation(NavigationPanel::Action::Go,navigationCatalog.Object(-2,2,0));
        flyUntil();
        capture("earth-before-wormhole-go-to");
        if(!inStarSystem || starSystem.Selected()!=2)fail();
        const auto jumpStart=std::chrono::steady_clock::now();
#ifdef _WIN32
        navigationPanel.Toggle(NavigationPanel::Mode::Finder,false);
        navigationPanel.SetQuery("Gargantua Wormhole");navigationPanel.Refresh();
        const auto finder=static_cast<HWND>(navigationPanel.NativeHandle());
        ListView_SetItemState(GetDlgItem(finder,5),0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
        SendMessageW(finder,WM_COMMAND,MAKEWPARAM(8,BN_CLICKED),0);
#else
        ActivateNavigation(NavigationPanel::Action::Go,paired.front());
#endif
        const auto jumpMouth=BlackHole::GargantuaWormholePosition(simulationTime);
        const double jumpDistance=glm::length(cameraPos-jumpMouth)/WormholePhysics::ThroatRadiusAu();
        if(inStarSystem || !showBlackHole || selectedTarget!=12 || jumpDistance<2 || jumpDistance>20){
            std::cerr<<"Earth Go to did not reach the Gargantua mouth\n";fail();
        }
        capture("gargantua-wormhole-go-to-from-earth");
        if(!solarPortalSky){std::cerr<<"Wormhole view of Saturn did not load after Go to\n";fail();}
        std::cout<<"Earth to Gargantua Go to and first frame: "
            <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-jumpStart).count()<<" ms\n";

        ActivateNavigation(NavigationPanel::Action::Go,navigationCatalog.Object(-2,2,0));
        flyUntil();
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        if(!inStarSystem || !starSystem.IsLanded())fail();
#ifdef RENDER_ENGINE_DX12
        const bool hardwareRays=NativeDX12::SetHardwareRays(true);
#endif
        capture("earth-surface-before-wormhole-jump",false,{},true);
        KeyCallback(window,1020,0,GLFW_PRESS,0);
        const float nativeField=fieldOfView;
        ActivateNavigation(NavigationPanel::Action::Select,paired.front());
        KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
        flyUntil();
        const double narrowDistance=glm::length(cameraPos-jumpMouth);
        const double visibleFraction=WormholePhysics::ThroatRadiusAu()/
            (narrowDistance*std::tan(glm::radians(fieldOfView*.5)));
        if(inStarSystem || selectedTarget!=12 || fieldOfView!=nativeField ||
            visibleFraction<.25 || visibleFraction>.55){
            std::cerr<<"Gargantua wormhole did not fit the native Hubble field after the keyboard jump\n";fail();
        }
        capture("gargantua-wormhole-go-to-hubble-native");
        if(!solarPortalSky)fail();
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::HardwareRaysEnabled()!=hardwareRays)fail();
        NativeDX12::SetHardwareRays(false);
        NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
#endif
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();trajectories=false;
        KeyCallback(window,1000,0,GLFW_PRESS,0);
        int mouth=-1;
        for(int i=0;i<static_cast<int>(starSystem.Planets().size());++i)if(starSystem.Planets()[i].wormhole)mouth=i;
        if(mouth<0){std::cerr<<"Saturn wormhole missing\n";fail();return;}
        const auto& body=starSystem.Planets()[mouth];
        const double mu=Astronomy::solarGravityAu*starSystem.Planets()[5].massEarth*5.97217e24/1.98847e30;
        const double period=glm::two_pi<double>()/OrbitalMechanics::MeanMotion(mu,body.orbit.semiMajorAxis);
        const auto relative=[&](double t){return starSystem.Position(mouth,t)-starSystem.Position(5,t);};
        if(body.parent!=5 || body.massEarth!=0 || !body.wormhole || body.atmosphere
            || glm::length(relative(0)-relative(period))>1e-12
            || glm::length(relative(0)-relative(period*.25))<.01){std::cerr<<"Wormhole Saturn-relative orbit failed\n";fail();}
        const double M=WormholePhysics::MassLength(),a=WormholePhysics::SpinLength();
        if(M+std::sqrt(M*M-a*a)>=1 || 1-2*M+a*a<=0){std::cerr<<"Wormhole throat is not outside the Kerr horizon\n";fail();}
        const auto entries=navigationCatalog.Find("Saturn Kerr Wormhole",0);
        if(entries.size()!=1 || !entries.front().wormhole || navigationCatalog.Parent(entries.front()).name!="Saturn"){
            std::cerr<<"Wormhole name/hierarchy lookup failed\n";fail();return;
        }
        const auto beforeSelection=starSystem.camera;
        ActivateNavigation(NavigationPanel::Action::Select,entries.front());
        if(starSystem.camera!=beforeSelection || starSystem.Selected()!=mouth){std::cerr<<"Wormhole selection moved the camera\n";fail();}
        ActivateNavigation(NavigationPanel::Action::Go,entries.front());
        const auto followOffset=starSystem.camera-starSystem.Position(mouth,0);
        if(std::abs(glm::length(followOffset)/WormholePhysics::ThroatRadiusAu()-12)>1e-6){std::cerr<<"Go to wormhole failed\n";fail();}
        starSystem.ToggleFollow(0);starSystem.Update(period*.25,cameraFront,cameraUp);
        if(glm::length(starSystem.camera-starSystem.Position(mouth,period*.25)-followOffset)>1e-12){std::cerr<<"Wormhole orbital follow failed\n";fail();}
        starSystem.SelectPlanet(mouth);starSystem.GoToSelected(0,cameraFront,cameraUp);
        const auto nonmaterialFront=cameraFront,nonmaterialUp=cameraUp;
        starSystem.ToggleRotationFollow(0);starSystem.Update(period*.25,cameraFront,cameraUp);
        if(glm::length(cameraFront-nonmaterialFront)>1e-6 || glm::length(cameraUp-nonmaterialUp)>1e-6){std::cerr<<"Wormhole acquired a material surface rotation\n";fail();}
        starSystem.SelectPlanet(mouth);
        starSystem.ToggleLanding(0,cameraFront,cameraUp);
        if(starSystem.IsLanded()){std::cerr<<"Wormhole acquired a planetary surface\n";fail();}
#ifdef _WIN32
        navigationPanel.Toggle(NavigationPanel::Mode::Finder,false);navigationPanel.SetQuery("wormhole");navigationPanel.Refresh();
        captureUi("ui-saturn-wormhole-finder",navigationPanel.NativeHandle());
        navigationScope=navigationCatalog.Object(-2,5,0);navigationPanel.Toggle(NavigationPanel::Mode::Overview,false);
        captureUi("ui-saturn-wormhole-hierarchy",navigationPanel.NativeHandle());navigationPanel.Hide();
#endif
        std::cout<<"Saturn wormhole orbit: "<<period/86400<<" days; selection, Go to, follow and hierarchy checked\n";
        const auto center=starSystem.Position(mouth,0);
        const auto offset=glm::normalize(glm::dvec3(0,.15,1))*WormholePhysics::ThroatRadiusAu()*12.0;
        starSystem.camera=center+offset;cameraFront=glm::normalize(glm::vec3(-offset));cameraUp={0,1,0};
        starSystem.SetWormholeEnabled(false);sceneCacheValid=false;const auto off=capture("saturn-wormhole-disabled");
        starSystem.SetWormholeEnabled(true);sceneCacheValid=false;const auto view=capture("saturn-wormhole-exterior");
        sceneCacheValid=false;const auto paused=capture("saturn-wormhole-paused");
        if(view!=paused){std::cerr<<"Paused wormhole view changed\n";fail();}
        size_t changed=0;for(size_t p=0;p<view.size();p+=3)if(std::abs(int(view[p])-int(off[p]))+std::abs(int(view[p+1])-int(off[p+1]))+std::abs(int(view[p+2])-int(off[p+2]))>8)++changed;
        if(changed<1000){std::cerr<<"Wormhole did not refract the scene\n";fail();}
        starSystem.SetWormholeDiagnostic(true);sceneCacheValid=false;const auto mask=capture("saturn-wormhole-ray-sides");
        size_t other=0,local=0,unfinished=0;
        for(size_t p=0;p<mask.size();p+=3){
            if(mask[p]<30 && mask[p+1]>100 && mask[p+2]<30)++other;
            if(mask[p]<30 && mask[p+1]<30 && mask[p+2]>100)++local;
            if(mask[p]>100 && mask[p+1]<30 && mask[p+2]>100)++unfinished;
        }
        std::cout<<"Wormhole rays: other exterior="<<other<<"; same exterior="<<local<<"; unresolved="<<unfinished<<"; refracted="<<changed<<"\n";
        if(other<5000 || local<5000 || unfinished>mask.size()/3*.01){std::cerr<<"Wormhole exterior classification failed\n";fail();}
        starSystem.camera=center+glm::dvec3(0,12*WormholePhysics::ThroatRadiusAu(),0);cameraFront={0,-1,0};cameraUp={0,0,-1};sceneCacheValid=false;
        const auto polar=capture("saturn-wormhole-spin-axis-status");size_t polarUnresolved=0,polarOther=0;
        for(size_t p=0;p<polar.size();p+=3){if(polar[p]>100 && polar[p+1]<30 && polar[p+2]>100)++polarUnresolved;if(polar[p]<30 && polar[p+1]>100 && polar[p+2]<30)++polarOther;}
        std::cout<<"Wormhole polar rays: other exterior="<<polarOther<<"; unresolved="<<polarUnresolved<<"\n";
        if(polarOther<5000 || polarUnresolved>polar.size()/3*.01){std::cerr<<"Spin-axis coordinate singularity\n";fail();}
        starSystem.SetWormholeDiagnostic(false);
        // Put Saturn directly in front of the mouth. No lens operation may
        // overwrite the opaque disk in front of the local metric patch.
        const auto saturn=starSystem.Position(5,0);
        const auto toward=glm::normalize(center-saturn);
        starSystem.camera=saturn-toward*starSystem.Planets()[5].radiusEarth*Astronomy::earthRadiusAu*3.0;
        cameraFront=glm::vec3(toward);cameraUp={0,1,0};
        starSystem.SetWormholeEnabled(false);sceneCacheValid=false;const auto foreground=capture("saturn-wormhole-occluded-off");
        starSystem.SetWormholeEnabled(true);sceneCacheValid=false;const auto blocked=capture("saturn-wormhole-occluded-on");
        int w,h;glfwGetFramebufferSize(window,&w,&h);
        for(int y=h/2-20;y<h/2+20;++y)for(int x=w/2-20;x<w/2+20;++x){const auto p=(static_cast<size_t>(y)*w+x)*3;for(int c=0;c<3;++c)if(foreground[p+c]!=blocked[p+c]){std::cerr<<"Wormhole overwrote foreground Saturn\n";fail();y=h;x=w;break;}}
        starSystem.camera=center+offset*.19;cameraFront=glm::normalize(glm::vec3(-offset));cameraUp={0,1,0};sceneCacheValid=false;
        capture("saturn-wormhole-approach");
        starSystem.camera=starSystem.Position(2,0)+glm::dvec3(0,0,Astronomy::earthRadiusAu*5);
        cameraFront={0,0,-1};cameraUp={0,1,0};
        starSystem.SetWormholeEnabled(false);sceneCacheValid=false;const auto distant=capture("saturn-wormhole-distant-off");
        starSystem.SetWormholeEnabled(true);sceneCacheValid=false;if(distant!=capture("saturn-wormhole-distant-on")){std::cerr<<"Distant wormhole changed Earth view\n";fail();}
        const double throat=WormholePhysics::ThroatRadiusAu();
        const auto saturnMouth=StarSystem::SaturnWormholePosition(0),gargantuaMouth=BlackHole::GargantuaWormholePosition(0);
        const auto transfer=WormholePhysics::SaturnToGargantuaRotation();
        // A grazing view used to lose the entire lens when its center
        // moved behind the camera, leaving a sharp light/dark divide.
        starSystem.camera=saturnMouth+glm::dvec3(0,0,throat*1.001);
        cameraUp={0,1,0};
        const auto tangent=[&](float z,const char* name){
            cameraFront=glm::normalize(glm::vec3(1,0,z));
            sceneCacheValid=false;
            return capture(name);
        };
        const auto beforeRim=tangent(-1.e-6f,"wormhole-tangent-before");
        const auto afterRim=tangent(1.e-6f,"wormhole-tangent-after");
        if(beforeRim.empty() || beforeRim.size()!=afterRim.size())fail();
        else{
            double change=0;
            for(size_t i=0;i<beforeRim.size();++i)change+=std::abs(int(beforeRim[i])-int(afterRim[i]));
            if(change>beforeRim.size()*1.5){std::cerr<<"Wormhole popped at the tangent plane\n";fail();}
        }
        starSystem.camera=saturnMouth+glm::dvec3(0,0,-throat*2);starSystem.speedAu=throat;
        cameraFront={0,0,-1};cameraUp={0,1,0};wormholeCooldown=0;
        UpdateWormholeTransit(saturnMouth+glm::dvec3(0,0,throat*2),0,.016f);
        if(inStarSystem || !showBlackHole || !followSelected || followingTarget!=12 || followSelectedRotation ||
            glm::length(cameraPos-gargantuaMouth)>6*throat || cameraSpeed!=throat
            || glm::length(cameraFront-glm::vec3(transfer*glm::dvec3(0,0,-1)))>1e-5){std::cerr<<"Saturn to Gargantua camera transfer failed\n";fail();}
        capture("wormhole-arrival-gargantua");
        cameraPos=gargantuaMouth+glm::dvec3(0,0,throat*12);cameraFront={0,0,-1};cameraUp={0,1,0};sceneCacheValid=false;
        capture("gargantua-wormhole-saturn-destination");
        cameraPos=gargantuaMouth+glm::dvec3(0,0,-throat*2);wormholeCooldown=0;
        UpdateWormholeTransit(gargantuaMouth+glm::dvec3(0,0,throat*2),0,.016f);
        if(!inStarSystem || !starSystem.IsSolarSystem() || !starSystem.IsFollowing() || starSystem.Selected()!=mouth ||
            glm::length(starSystem.camera-saturnMouth)>6*throat || starSystem.speedAu!=throat
            || glm::length(cameraFront-glm::vec3(glm::transpose(transfer)*glm::dvec3(0,0,-1)))>1e-5){std::cerr<<"Gargantua to Saturn camera transfer failed\n";fail();}
        capture("wormhole-arrival-saturn");
        starSystem.camera=saturnMouth+glm::dvec3(0,0,-throat*2);
        UpdateWormholeTransit(saturnMouth+glm::dvec3(0,0,throat*2),0,.016f);
        if(!inStarSystem){std::cerr<<"Wormhole arrival cooldown did not prevent bounce\n";fail();}
        wormholeCooldown=0;
        // A stationary observer should watch the same hull recede before,
        // during and after the switch. Unrelated traffic on the far side
        // must not leak through the reverse view.
        {
            const float savedField=fieldOfView;
            fieldOfView=7.f;
            const double rim=WormholePhysics::ThroatRadiusKm*1000.;
            starSystem.camera=saturnMouth+glm::dvec3(0,0,rim+260.)/Astronomy::metresPerAu;
            cameraFront={0,0,-1};cameraUp={0,1,0};sceneCacheValid=false;
            const auto empty=capture("observer-empty");
            auto& hull=unattended.back();
            const auto saved=hull;
            hull={};hull.body=WormholeTransit::MouthBody;hull.system=-2;
            hull.position={0,0,rim+20.};hull.velocity={0,0,-200.};
            hull.axes=glm::mat3(-1,0,0,0,1,0,0,0,-1);
            const auto visible=[&](const char* name){
                sceneCacheValid=false;
                const auto pixels=capture(name);
                size_t changed=0;
                for(size_t i=0;i<pixels.size();++i)changed+=std::abs(int(pixels[i])-int(empty[i]))>8;
                if(changed<60 || !astronaut.HasModels()){std::cerr<<name<<" lost the hull\n";fail();}
                return changed;
            };
            const auto beforeEntry=visible("observer-approach");
            const unsigned slot=unsigned(unattended.size()-1);
            AdvanceOneShip(hull,slot,.12f,{});
            if(!hull.InPassage())fail();
            const auto path=WormholePassage::Unpack(hull.orbitNormal);
            const double duration=path.Duration(hull.position,glm::length(hull.velocity));
            AdvanceOneShip(hull,slot,float(.5*duration),{});
            const auto midway=visible("observer-halfway");
            AdvanceOneShip(hull,slot,float(.5*duration),{});
            if(hull.InPassage() || hull.system!=0)fail();
            const auto emerged=visible("observer-emerged");
            AdvanceOneShip(hull,slot,2.f,{});
            const auto leaving=visible("observer-receding");
            std::cout<<"Observer hull coverage: "<<beforeEntry<<", "<<midway<<", "<<emerged<<", "<<leaving<<"\n";
            if(!(beforeEntry>midway && midway>emerged && emerged>leaving))fail();
            wormholeSightlines.clear();
            sceneCacheValid=false;
            if(capture("observer-unrelated-traffic")!=empty || astronaut.HasModels())fail();
            hull=saved;fieldOfView=savedField;
        }
        // Exercise the actual piloted handoff. The free camera above uses
        // the direct path and cannot catch a skipped interior or lost hull.
        const bool oldCockpit=cockpitView;
        cockpitView=false;
        starSystem.camera=saturnMouth+glm::dvec3(0,0,throat+2./Astronomy::metresPerAu);
        cameraFront={0,0,-1};cameraUp={0,1,0};
        ToggleShip();
        if(pilot.body!=WormholeTransit::MouthBody){std::cerr<<"Cannot launch at mouth\n";fail();return;}
        const auto fuel=pilot.fuel;
        const auto initialHeading=heading;
        const auto coast=[&](double seconds){
            while(seconds>1.e-7){
                const float dt=float(std::min(.04,seconds));
                const auto start=pilot.position;
                FlyShip(dt);
                TransitShip(start,simulationTime,dt);
                seconds-=dt;
            }
        };
        for(const bool solar:{true,false}){
            pilot.velocity=-glm::normalize(pilot.position)*200.;
            pilot.inertial=true;
            coast(.1);
            if(inStarSystem!=solar || !pilot.passage.Active()){std::cerr<<"Premature ship exit\n";fail();break;}
            const auto duration=pilot.passage.Duration(pilot.position,pilot.Speed());
            coast(duration*.24);
            const auto insideHull=ShipSnapshot();
            const auto otherSlot=(activeShipSlot+1)%unattended.size();
            auto& otherHull=unattended[otherSlot];
            const auto savedHull=otherHull;
            const auto otherVisible=[&](){
                const auto visitors=WorldVisitors();
                return std::any_of(visitors.begin(),visitors.end(),[&](const auto& v){
                    return v.pose.mode==Multiplayer::Pose::Ship && v.id==LocalShipId(unsigned(otherSlot));
                });
            };
            otherHull=insideHull;
            otherHull.orbitNormal={};
            if(otherVisible()){std::cerr<<"Exterior hull visible inside passage\n";fail();}
            otherHull=savedHull;
            if(solar){
                const auto early=capture("wormhole-ship-entry");
                coast(duration*.24);
                const auto middle=capture("wormhole-ship-fold");
                if(early==middle || !solarPortalSky || !gargantuaPortalSky || !pilot.passage.Active()){
                    std::cerr<<"Ship sky did not evolve through the throat\n";fail();
                }
                cockpitView=true;fieldOfView=73;
                capture("wormhole-cockpit-fold");
                cockpitView=false;fieldOfView=54;
            }
            // Finish just outside the mouth so the reverse leg can enter
            // in its first 100 ms, independent of the capture cadence.
            coast(duration*(1.-pilot.passage.fraction)+.04);
            if(inStarSystem==solar || pilot.passage.Active() || pilot.body!=WormholeTransit::MouthBody ||
               std::abs(pilot.Speed()-200.)>.02 || pilot.fuel!=fuel || glm::dot(pilot.position,pilot.velocity)<=0.){
                std::cerr<<"Ship failed to emerge intact\n";fail();break;
            }
            otherHull=insideHull;
            if(otherVisible()){std::cerr<<"Transit anchor left a solid hull outside\n";fail();}
            otherHull=ShipSnapshot();
            if(!otherVisible()){std::cerr<<"Emerging ship remained hidden\n";fail();}
            otherHull=savedHull;
            capture(solar?"wormhole-ship-gargantua":"wormhole-ship-saturn");
        }
        if(glm::distance(heading[2],initialHeading[2])>1.e-5)fail();
        LeaveAstronaut();ForgetShip(activeShipSlot);cockpitView=oldCockpit;
        std::cout<<"Wormhole checks "<<(success?"PASSED":"FAILED")<<": "<<failedLines.size()<<" failed locations\n";
    };
    if(check==RenderCheck::Wormhole){checkWormhole();return success;}
    const auto checkGalaxy=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        showWireframe=false;glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        trajectories=false;visionProfile=0;lensFlareStrength=0;fieldOfView=75;
        KeyCallback(window,1200,0,GLFW_PRESS,0);exposureEv=0;
        SetMagnitudeLimit(10.2f);
        const auto galaxyView=[&](const glm::dvec3& modelCamera,const glm::dvec3& modelAim,const char* name){
            const auto world=MilkyWayModel::ToWorldAu(modelCamera);
            starSystem.camera=world-systemOriginAu;
            cameraFront=glm::normalize(glm::vec3(MilkyWayModel::Orientation()*(modelAim-modelCamera)));
            const auto north=glm::vec3(MilkyWayModel::Orientation()[1]);
            cameraUp=std::abs(glm::dot(cameraFront,north))>.98f?glm::vec3(MilkyWayModel::Orientation()[2]):north;
            blackHole.InvalidateSky();sceneCacheValid=false;
            return capture(name);
        };
        fieldOfView=65;
        const auto face=galaxyView({0,32,0},{0,0,0},"milky-way-face-on");
        size_t blueArms=0,warmCore=0;
        for(size_t p=0;p<face.size();p+=3){
            if(face[p+2]>face[p]*1.15 && face[p+2]>35)++blueArms;
            if(face[p]>face[p+2]*1.12 && face[p]>70)++warmCore;
        }
        std::cout<<"Milky Way color structure: blue-arm pixels="<<blueArms<<"; warm-core pixels="<<warmCore<<"\n";
        if(blueArms<500 || warmCore<50)fail();
        const auto builds=blackHole.MilkyWayCacheBuilds();
        cameraFront=glm::normalize(cameraFront+cameraUp*.15f);sceneCacheValid=false;
        capture("milky-way-face-on-rotated");
        if(blackHole.MilkyWayCacheBuilds()!=builds){std::cerr<<"Galaxy cache rebuilt on rotation\n";fail();}
        galaxyView({0,16,27},{0,0,0},"milky-way-inclined");
        galaxyView({0,0,34},{0,0,0},"milky-way-edge-on");
        const glm::dvec3 sun(MilkyWayModel::solarRadiusKpc,0,0);
        galaxyView(sun+glm::dvec3(.015,.048,0),sun,"solar-neighbourhood-from-165-ly");
        fieldOfView=100;
        const auto interior=galaxyView({MilkyWayModel::solarRadiusKpc,.000001,0},{0,0,0},"milky-way-solar-dust-lanes");
        int viewWidth,viewHeight;glfwGetFramebufferSize(window,&viewWidth,&viewHeight);
        double polar=0;for(int x=0;x<viewWidth;++x)for(int c=0;c<3;++c)polar+=interior[(static_cast<size_t>(viewHeight-1)*viewWidth+x)*3+c];
        polar/=viewWidth*3;
        std::cout<<"Interior off-plane mean display value="<<polar<<"\n";
        if(polar>40){std::cerr<<"Interior galaxy became an all-sky fog\n";fail();}
        if(check==RenderCheck::Galaxy){
            // A clear night over the South Pacific keeps the Galactic core
            // above the horizon and tests the same sky through Earth's air.
            const double latitude=glm::radians(-32.0),longitude=glm::radians(-110.0);
            const glm::dvec3 site(std::cos(latitude)*std::cos(longitude),
                std::sin(latitude),-std::cos(latitude)*std::sin(longitude));
            const auto galacticCentre=glm::normalize(MilkyWayModel::CenterAu());
            const double originalTime=simulationTime;
            double best=2.0;
            for(int hour=0;hour<365*24;hour+=3){
                const double time=hour*3600.0;
                const auto up=starSystem.WeatherFrame(2,time)*site;
                const auto sunward=glm::normalize(-starSystem.Position(2,time));
                if(glm::dot(up,sunward)>-.42)continue;
                const double score=std::abs(glm::dot(up,galacticCentre)-.54);
                if(score<best){best=score;simulationTime=time;}
            }
            if(best>.08){std::cerr<<"Galactic centre remained below the test sky\n";fail();}
            const auto up=starSystem.WeatherFrame(2,simulationTime)*site;
            const double ground=std::max(0.f,PlanetTerrain::EarthGeography(glm::vec3(site)).x);
            starSystem.camera=starSystem.Position(2,simulationTime)+up*
                (starSystem.Planets()[2].radiusEarth*Astronomy::earthRadiusAu+(ground+80.0)/Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(galacticCentre-up*.14));cameraUp=glm::vec3(up);
            fieldOfView=68;exposureEv=2.5f;starSystem.SetWeatherEnabled(false);
            sceneCacheValid=false;capture("earth-milky-way-dark-nebulae");
            std::cout<<"Earth galaxy view: altitude above sea level="<<ground+80.0
                <<" m; water depth="<<DepthBelowWater()<<" m; exposure EV="<<exposureEv<<"\n";
            starSystem.SetWeatherEnabled(weatherEnabled);simulationTime=originalTime;
            fieldOfView=100;exposureEv=0;
        }
        galaxyView({7,.42,0},{5,0,0},"milky-way-volume-transition-low");
        galaxyView({7,1.48,0},{5,0,0},"milky-way-volume-transition-high");
        // Isolate galactic light from stars/planets so a backwards projected
        // image cannot hide inside a merely nonempty scene capture.
        MilkyWaySky isolatedSky;GalaxyBackground isolatedGalaxies;
        if(!isolatedSky.Initialize() || !isolatedGalaxies.Initialize()){fail();return;}
        auto spiralPath=std::filesystem::path("assets/galaxy.png");
#ifdef _WIN32
        wchar_t executablePath[32768];GetModuleFileNameW(nullptr,executablePath,32768);
        spiralPath=std::filesystem::path(executablePath).parent_path()/spiralPath;
#endif
        const auto porousSpiral=AssetManager::LoadTexture(spiralPath.string().c_str(),true);
        GLint sw,sh;glBindTexture(GL_TEXTURE_2D,porousSpiral);
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&sw);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&sh);
        std::vector<float> spiralPixels(static_cast<size_t>(sw)*sh*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,spiralPixels.data());
        size_t alphaSamples=0,openGaps=0,translucent=0;
        for(int y=0;y<sh;++y)for(int x=0;x<sw;++x){const double dx=(x+.5)/sw*2-1,dy=(y+.5)/sh*2-1,r=std::hypot(dx,dy);
            if(r<.2 || r>.8)continue;const float a=spiralPixels[(static_cast<size_t>(y)*sw+x)*4+3];
            ++alphaSamples;if(a<.25)++openGaps;if(a>=.25 && a<.95)++translucent;
        }
        std::cout<<"Spiral interior alpha: open gaps="<<openGaps<<" translucent="<<translucent<<" samples="<<alphaSamples<<"\n";
        if(!alphaSamples || openGaps<alphaSamples*.10 || translucent<alphaSamples*.10){std::cerr<<"Spiral PNG became an opaque filled disk\n";fail();}
        glDeleteTextures(1,&porousSpiral);
        const auto isolatedView=[&](const char* name,const glm::dvec3& modelCamera,const glm::dvec3& aim,bool backdrop=false,float limit=10.2f,bool allowDark=false,bool resetSky=true){
            const auto world=MilkyWayModel::ToWorldAu(modelCamera);
            const auto front=glm::normalize(glm::vec3(MilkyWayModel::Orientation()*(aim-modelCamera)));
            auto up=glm::vec3(MilkyWayModel::Orientation()[1]);if(std::abs(glm::dot(front,up))>.98f)up=glm::vec3(MilkyWayModel::Orientation()[2]);
            const auto vp=glm::perspective(glm::radians(65.f),static_cast<float>(viewWidth)/viewHeight,.00001f,20000.f)*glm::lookAt(glm::vec3(0),front,up);
            if(resetSky)isolatedSky.Invalidate();
            return capture(name,false,[&](){
                glViewport(0,0,viewWidth,viewHeight);optics.BeginFrame();glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                if(backdrop)isolatedGalaxies.Render(vp,world,limit);else isolatedSky.Render(vp,world);
                optics.Render(0,65,0,true,0,false,.016f);
#ifdef RENDER_ENGINE_DX12
                NativeDX12::PresentScene();
#else
                glfwSwapBuffers(window);
#endif
            },allowDark);
        };
        // Measure the actual sprite over a coloured sky, with a bright source
        // underneath its outskirts. A soft halo must survive without covering
        // background light or retaining a plate-like perimeter.
        {
            const auto& m31=NearbyGalaxies::Catalog[0];const float fov=static_cast<float>(m31.majorArcmin/60*2.4);
            const auto front=glm::vec3(m31.Direction()),up=glm::vec3(m31.Frame()[0]);
            const auto vp=glm::perspective(glm::radians(fov),static_cast<float>(viewWidth)/viewHeight,.00001f,20000.f)*glm::lookAt(glm::vec3(0),front,up);
            const double ry=std::tan(glm::radians(m31.majorArcmin/120))/std::tan(glm::radians(static_cast<double>(fov))*.5)*viewHeight*.5;
            const double rx=ry*m31.minorArcmin/m31.majorArcmin;
            const int markerX=viewWidth/2,markerY=viewHeight/2+static_cast<int>(ry*.85);
            capture("galaxy-translucent-edge-sky",false,[&](){
                glViewport(0,0,viewWidth,viewHeight);optics.BeginFrame();glClearColor(.01f,.015f,.02f,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                glEnable(GL_SCISSOR_TEST);glScissor(markerX,markerY,1,1);glClearColor(.6f,.7f,.8f,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
                isolatedGalaxies.Render(vp,glm::dvec3(0),10.2f);optics.Render(0,fov,0,true,0,false,.016f);
#ifdef RENDER_ENGINE_DX12
                NativeDX12::PresentScene();
#else
                glfwSwapBuffers(window);
#endif
            });
            glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());std::vector<float> pixels(static_cast<size_t>(viewWidth)*viewHeight*4);
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());
            double flux[3]={};size_t samples[3]={};
            for(int y=0;y<viewHeight;++y)for(int x=0;x<viewWidth;++x){
                if(std::abs(x-markerX)<3 && std::abs(y-markerY)<3)continue;
                const double r=std::hypot((x+.5-viewWidth*.5)/rx,(y+.5-viewHeight*.5)/ry);
                const int bin=r<.15?0:r>.45 && r<.6?1:r>.8 && r<.92?2:-1;if(bin<0)continue;
                const auto p=(static_cast<size_t>(y)*viewWidth+x)*4;
                flux[bin]+=std::max(0.f,pixels[p]-.01f)+std::max(0.f,pixels[p+1]-.015f)+std::max(0.f,pixels[p+2]-.02f);++samples[bin];
            }
            for(int i=0;i<3;++i)flux[i]/=std::max<size_t>(samples[i],1);
            const auto marker=(static_cast<size_t>(markerY)*viewWidth+markerX)*4;
            std::cout<<"Galaxy core/mid/outskirts signal="<<flux[0]<<" / "<<flux[1]<<" / "<<flux[2]<<"\n";
            if(flux[0]<.02 || flux[2]<=0 || flux[2]>flux[0]*.08 || flux[1]<flux[2]*3
                || pixels[marker]<.595 || pixels[marker+1]<.695 || pixels[marker+2]<.795){std::cerr<<"Galaxy outskirts failed feathering/background transmission\n";fail();}
        }
        for(const auto p:std::array<glm::dvec3,3>{{{18.2,.68,0},{0,8,0},{0,-8,0}}}){
            const auto away=p.x>0?glm::dvec3(1,0,0):glm::dvec3(0,p.y>0?1:-1,0);
            const auto image=isolatedView(("mw-no-mirror-"+std::to_string(int(p.x>0?0:p.y>0?1:2))).c_str(),p,p+away,false,10.2f,true);
            if(*std::max_element(image.begin(),image.end())>1){std::cerr<<"Milky Way projected behind the observer\n";fail();}
        }
        std::vector<unsigned char> previousAngle;double previousFlux=0;
        for(int degrees=90;degrees>=0;degrees-=5){
            const double angle=glm::radians(static_cast<double>(degrees));
            const auto image=isolatedView(("mw-inclination-"+std::to_string(degrees)).c_str(),{0,32*std::sin(angle),32*std::cos(angle)},{0,0,0});
            double flux=0;for(auto value:image)flux+=value;
            if(!previousAngle.empty()){
                const double ratio=flux/std::max(previousFlux,1.0);
                std::cout<<"Milky Way inclination "<<degrees<<" integrated display ratio="<<ratio<<"\n";
                if(ratio<.65 || ratio>1.35){std::cerr<<"Abrupt top/side galactic transition\n";fail();}
            }
            previousFlux=flux;previousAngle=image;
        }
        const auto distant=isolatedView("galaxies-outside-milky-way",{0,80,0},{0,80,-100},true,12.f);
        isolatedView("galaxies-default-magnitude",{0,80,0},{0,80,-100},true,7.f);
        if(distant==isolatedView("galaxies-magnitude-low",{0,80,0},{0,80,-100},true,4.f,true)){std::cerr<<"Galaxy magnitude filtering had no effect\n";fail();}
        if(distant!=isolatedView("galaxies-outside-paused",{0,80,0},{0,80,-100},true,12.f)){std::cerr<<"Static distant galaxies changed\n";fail();}
        for(int i=1;i<=3;++i){
            const auto group=Universe::GalaxyAt(i);
            for(int edge=0;edge<=1;++edge){
                const auto position=group.centerAu+group.rotation[edge?0:1]*group.axesAu.x*6.0;
                const auto image=isolatedView(("nearby-galaxy-"+std::to_string(i)+(edge?"-edge":"-face")).c_str(),MilkyWayModel::ToModelKpc(position),MilkyWayModel::ToModelKpc(group.centerAu),true,12.f);
                size_t centerLit=0;
                for(int y=viewHeight/2-20;y<viewHeight/2+20;++y)for(int x=viewWidth/2-20;x<viewWidth/2+20;++x){const auto p=(static_cast<size_t>(y)*viewWidth+x)*3;if(std::max({image[p],image[p+1],image[p+2]})>20)++centerLit;}
                std::cout<<"Nearby galaxy "<<i<<(edge?" edge":" face")<<" center samples="<<centerLit<<"\n";
                if(centerLit<30){std::cerr<<"Nearby galaxy disappeared with inclination\n";fail();}
            }
        }
        // Exercise real translation, then stopping, without resetting the
        // cache/motion sample between frames. The authored views above reset
        // independently so camera teleports never masquerade as flight.
        isolatedSky.Invalidate();
        glm::dvec3 adaptivePosition(0,.35,32);
        auto adaptiveWorld=MilkyWayModel::ToWorldAu(adaptivePosition);
        isolatedSky.ObserveCamera(adaptiveWorld,.016,65,viewHeight);
        isolatedView("mw-adaptive-stationary-start",adaptivePosition,{0,0,0},false,10.2f,false,false);
        adaptivePosition.x+=.03;adaptiveWorld=MilkyWayModel::ToWorldAu(adaptivePosition);
        isolatedSky.ObserveCamera(adaptiveWorld,.016,65,viewHeight);
        isolatedView("mw-adaptive-motion-start",adaptivePosition,{0,0,0},false,10.2f,false,false);
        if(!isolatedSky.BakedMovingQuality() || isolatedSky.CacheWidth()!=1024 || isolatedSky.RaySteps()!=48){std::cerr<<"Fast translation did not choose preview quality\n";fail();}
        glfwSetTime(isolatedSky.CacheTimestamp()+.12);
        isolatedSky.ObserveCamera(adaptiveWorld,.016,65,viewHeight);
        const auto preview=isolatedView("mw-adaptive-moving-preview",adaptivePosition,{0,0,0},false,10.2f,false,false);
        glfwSetTime(isolatedSky.CacheTimestamp()+.30);
        isolatedSky.ObserveCamera(adaptiveWorld,.016,65,viewHeight);
        if(!isolatedSky.NeedsFrame(adaptiveWorld)){std::cerr<<"Stopping failed to wake sky refinement\n";fail();}
        isolatedView("mw-adaptive-refinement-start",adaptivePosition,{0,0,0},false,10.2f,false,false);
        if(isolatedSky.BakedMovingQuality() || isolatedSky.CacheWidth()!=2048 || isolatedSky.RaySteps()!=192){std::cerr<<"Stationary sky failed to choose refined quality\n";fail();}
        glfwSetTime(isolatedSky.CacheTimestamp()+.35);
        isolatedSky.ObserveCamera(adaptiveWorld,.016,65,viewHeight);
        const auto refined=isolatedView("mw-adaptive-stationary-refined",adaptivePosition,{0,0,0},false,10.2f,false,false);
        const auto detailEnergy=[&](const std::vector<unsigned char>& image){
            // Measure the resolved dust lane, not the enormous faint halo:
            // 8-bit quantization of that smooth halo otherwise dominates a
            // whole-frame Laplacian despite containing no resolved structure.
            const int halfHeight=std::max(3,viewHeight/175);
            double sum=0;for(int y=viewHeight/2-halfHeight;y<viewHeight/2+halfHeight;++y)for(int x=viewWidth/4;x<viewWidth*3/4;++x){
                const auto p=(static_cast<size_t>(y)*viewWidth+x)*3;
                const double center=image[p]+image[p+1]+image[p+2];
                const auto intensity=[&](size_t i){return image[i]+image[i+1]+image[i+2];};
                const double laplacian=intensity(p-3)+intensity(p+3)+intensity(p-viewWidth*3)+intensity(p+viewWidth*3)-4*center;
                sum+=laplacian*laplacian;
            }return sum;
        };
        std::cout<<"Adaptive galaxy: preview 1024x512 / 48 steps; refined 2048x1024 / 192 steps; detail energy "<<detailEnergy(preview)<<" -> "<<detailEnergy(refined)<<"\n";
        if(preview==refined || detailEnergy(refined)<=detailEnergy(preview)*1.2 || isolatedSky.NeedsFrame(adaptiveWorld)){std::cerr<<"Stationary sky failed to sharpen and return to idle\n";fail();}
        const auto refinedBuilds=isolatedSky.CacheBuilds();
        isolatedView("mw-adaptive-refined-rotation",adaptivePosition,{.3,0,0},false,10.2f,false,false);
        if(isolatedSky.CacheBuilds()!=refinedBuilds || isolatedSky.MovingQuality())fail();
        isolatedSky.ObserveCamera(adaptiveWorld+glm::dvec3(1,0,0),.016,65,viewHeight);
        if(isolatedSky.MovingQuality()){std::cerr<<"Subpixel navigation degraded galaxy quality\n";fail();}
        // Isolate Andromeda's diffuse light: stars cannot conceal the old
        // 1.25-radius disappearance, and a rear-facing billboard cannot pass.
        isolatedGalaxies.SetAdaptiveQuality(false);
        const auto& m31=NearbyGalaxies::Catalog[0];
        const auto closeView=[&](const std::string& name,const glm::dvec3& local,const glm::dvec3& aim,bool allowDark=false,bool localVolumes=true){
            const auto world=m31.Center()+m31.Frame()*local*m31.Radius();
            const auto front=glm::normalize(glm::vec3(m31.Frame()*(aim-local)));
            auto up=glm::vec3(m31.Frame()[1]);if(std::abs(glm::dot(front,up))>.98f)up=glm::vec3(m31.Frame()[2]);
            const auto vp=glm::perspective(glm::radians(65.f),static_cast<float>(viewWidth)/viewHeight,.00001f,20000.f)*glm::lookAt(glm::vec3(0),front,up);
            return capture(name.c_str(),false,[&](){
                glViewport(0,0,viewWidth,viewHeight);optics.BeginFrame();glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                isolatedGalaxies.Render(vp,world,10.2f,localVolumes);optics.Render(0,65,0,true,0,false,.016f);
#ifdef RENDER_ENGINE_DX12
                NativeDX12::PresentScene();
#else
                glfwSwapBuffers(window);
#endif
            },allowDark);
        };
        const auto incoming=glm::transpose(m31.Frame())*(-m31.Direction());
        for(const double radius:{4.,3.25,3.,2.75,2.25,1.3,1.,.5}){
            const auto image=closeView("andromeda-approach-"+std::to_string(radius),incoming*radius,glm::dvec3(0));
            size_t lit=0;double flux=0;for(size_t i=0;i<image.size();i+=3){const auto peak=std::max({image[i],image[i+1],image[i+2]});if(peak>12)++lit;flux+=peak;}
            std::cout<<"Andromeda approach radius="<<radius<<" diffuse pixels="<<lit<<" mean="<<flux/(image.size()/3)<<"\n";
            if(lit<100){std::cerr<<"Andromeda disappeared on approach\n";fail();}
        }
        const auto inside=glm::dvec3(.55,.008,.05);
        closeView("andromeda-diffuse-interior",inside,{0,0,0});
        const auto cachedBuilds=isolatedGalaxies.VolumeBuilds();
        closeView("andromeda-interior-look-around",inside,{0,.15,.4});
        if(isolatedGalaxies.VolumeBuilds()!=cachedBuilds || isolatedGalaxies.NeedsFrame()){
            std::cerr<<"Looking around rebaked the galaxy volume or prevented idle reuse\n";fail();
        }
        // The background-only remote sky must not invalidate the local cache.
        closeView("andromeda-remote-sky",inside,{0,0,0},false,false);
        closeView("andromeda-interior-cache-reuse",inside,{0,0,0});
        if(isolatedGalaxies.VolumeBuilds()!=cachedBuilds)fail();
        const auto away=closeView("andromeda-forward-only",{0,2.2,0},{0,3.2,0},true);
        const int cx=viewWidth/2,cy=viewHeight/2;
        for(int y=cy-30;y<cy+30;++y)for(int x=cx-30;x<cx+30;++x){const auto i=(static_cast<size_t>(y)*viewWidth+x)*3;
            if(std::max({away[i],away[i+1],away[i+2]})>2){std::cerr<<"Andromeda reflected onto its rear hemisphere\n";fail();y=cy+30;break;}}
        for(const double boundary:{2.25,3.25}){
            const auto before=closeView("andromeda-blend-before-"+std::to_string(boundary),incoming*(boundary-.0001),glm::dvec3(0));
            const auto after=closeView("andromeda-blend-after-"+std::to_string(boundary),incoming*(boundary+.0001),glm::dvec3(0));
            double delta=0;for(size_t i=0;i<before.size();++i)delta+=std::abs(int(before[i])-int(after[i]));delta/=before.size();
            std::cout<<"Andromeda blend boundary="<<boundary<<" mean RGB delta="<<delta<<"\n";
            if(delta>1){std::cerr<<"Discontinuous Andromeda approach blend\n";fail();}
        }
        const auto& m32=NearbyGalaxies::Catalog[5];
        const auto toM31=[&](const glm::dvec3& world){return glm::transpose(m31.Frame())*(world-m31.Center())/m31.Radius();};
        closeView("andromeda-m32-close-volumes",toM31(m32.Center()+m32.Frame()[1]*m32.Radius()),toM31(m32.Center()));
        if(isolatedGalaxies.VolumeWidth(4)==0 || isolatedGalaxies.VolumeWidth(9)==0){std::cerr<<"Andromeda/companion volume handoff lost a host\n";fail();}
        // Fast translation uses the preview; stopping refines exactly once,
        // finishes the fade and returns the paused scene to idle reuse.
        isolatedGalaxies.SetAdaptiveQuality(true);
        const auto at=[&](const glm::dvec3& p){return m31.Center()+m31.Frame()*p*m31.Radius();};
        isolatedGalaxies.ObserveCamera(at(inside),.1);
        const auto flight=inside+glm::dvec3(.005,0,0);
        isolatedGalaxies.ObserveCamera(at(flight),.1);
        closeView("andromeda-moving-volume",flight,{0,0,0});
        if(isolatedGalaxies.VolumeWidth(4)!=512){std::cerr<<"Fast galaxy travel missed preview quality\n";fail();}
        glfwSetTime(glfwGetTime()+.5);isolatedGalaxies.ObserveCamera(at(flight),.016);
        closeView("andromeda-refinement-start",flight,{0,0,0});
        if(isolatedGalaxies.VolumeWidth(4)!=1024 || !isolatedGalaxies.NeedsFrame())fail();
        // Translation while the first fade is unfinished must remain pending.
        const auto pendingLocal=flight+glm::dvec3(.0003,0,0);
        isolatedGalaxies.ObserveCamera(at(pendingLocal),1.0);
        const auto refinementBuilds=isolatedGalaxies.VolumeBuilds();
        glfwSetTime(glfwGetTime()+.4);
        closeView("andromeda-refinement-terminal",pendingLocal,{0,0,0});
        if(isolatedGalaxies.VolumeBuilds()!=refinementBuilds || !isolatedGalaxies.NeedsFrame())fail();
        closeView("andromeda-pending-translation",pendingLocal,{0,0,0});
        if(isolatedGalaxies.VolumeBuilds()!=refinementBuilds+1)fail();
        glfwSetTime(glfwGetTime()+.4);
        closeView("andromeda-refined-idle",pendingLocal,{0,0,0});
        if(isolatedGalaxies.NeedsFrame()){std::cerr<<"Settled galaxy volume prevented idle reuse\n";fail();}
        isolatedSky.Release();isolatedGalaxies.Release();sceneCacheValid=false;
        const auto difference=[](const std::vector<unsigned char>& a,const std::vector<unsigned char>& b){
            double sum=0;if(a.size()!=b.size())return 1e9;for(size_t i=0;i<a.size();++i)sum+=std::abs(int(a[i])-int(b[i]));return sum/a.size();
        };
        struct Boundary {double value;bool radial;};
        int pair=0;
        for(const auto boundary:std::array<Boundary,6>{{{.2,false},{.4,false},{1.5,false},{2.6,false},{12.5,true},{20,true}}}){
            const auto p=boundary.radial?glm::dvec3(boundary.value,.8,0):glm::dvec3(7,boundary.value,0);
            const auto delta=boundary.radial?glm::dvec3(.0001,0,0):glm::dvec3(0,.0001,0);
            const auto before=galaxyView(p-delta,{0,0,0},("mw-lod-boundary-"+std::to_string(pair)+"-before").c_str());
            const auto after=galaxyView(p+delta,{0,0,0},("mw-lod-boundary-"+std::to_string(pair)+"-after").c_str());
            const double error=difference(before,after);std::cout<<"Milky Way LOD boundary "<<pair++<<" mean RGB delta="<<error<<"\n";
            if(error>1.0){std::cerr<<"Discontinuous Milky Way LOD boundary\n";fail();}
        }
        galaxyView({8.277,.2,0},{0,0,0},"mw-cache-flight-start");
        const double startTime=glfwGetTime();
        glfwSetTime(0); // Hold the refresh pending independently of GPU/readback duration.
        const auto newWorld=MilkyWayModel::ToWorldAu({8.277,.85,0});
        starSystem.camera=newWorld-systemOriginAu;
        const auto pending=capture("mw-cache-flight-pending");
        const auto count=blackHole.MilkyWayCacheBuilds();
        glfwSetTime(startTime+5.0);const auto refresh=capture("mw-cache-refresh-start");
        if(blackHole.MilkyWayCacheBuilds()!=count+1){std::cerr<<"Pending translation refresh was lost\n";fail();}
        const double refreshTime=blackHole.MilkyWayCacheTimestamp();
        glfwSetTime(refreshTime+.16);std::cout<<"Cache midpoint blend="<<blackHole.MilkyWayCacheBlend()<<"\n";const auto midpoint=capture("mw-cache-refresh-midpoint");
        std::cout<<"Actual cache draw blend="<<blackHole.MilkyWayLastDrawBlend()<<"; age="<<glfwGetTime()-blackHole.MilkyWayCacheTimestamp()<<"; bakes="<<blackHole.MilkyWayCacheBuilds()<<"\n";
        glfwSetTime(refreshTime+.50);const auto settled=capture("mw-cache-refresh-settled");
        std::cout<<"Galaxy cache crossfade: refresh step="<<difference(pending,refresh)<<"; midpoint delta="<<difference(refresh,midpoint)<<"; remaining="<<difference(midpoint,settled)<<"; total change="<<difference(refresh,settled)<<"\n";
        if(difference(pending,refresh)>.15 || difference(refresh,settled)<.02 || midpoint==refresh || midpoint==settled){std::cerr<<"Volume cache did not crossfade\n";fail();}
        float idleDelta=.016f;Update(idleDelta);
        if(!idleFrame){std::cerr<<"Settled sky prevented paused-frame reuse\n";fail();}
        const auto settledBuilds=blackHole.MilkyWayCacheBuilds();
        cameraFront=glm::normalize(cameraFront+cameraUp*.03f);capture("mw-cache-rotation-reuse");
        if(blackHole.MilkyWayCacheBuilds()!=settledBuilds)fail();
        starSystem.camera=MilkyWayModel::ToWorldAu({8.277,1.0,0})-systemOriginAu;
        glfwSetTime(glfwGetTime()+1);capture("mw-cache-continued-flight-start");
        const auto flightBuilds=blackHole.MilkyWayCacheBuilds();
        starSystem.camera=MilkyWayModel::ToWorldAu({8.277,1.2,0})-systemOriginAu;
        glfwSetTime(blackHole.MilkyWayCacheTimestamp()+.6);capture("mw-cache-continued-flight-terminal");
        if(blackHole.MilkyWayCacheBuilds()!=flightBuilds || blackHole.MilkyWayLastDrawBlend()!=1.f){std::cerr<<"Continued travel replaced an unfinished fade\n";fail();}
        capture("mw-cache-continued-flight-next-refresh");
        if(blackHole.MilkyWayCacheBuilds()!=flightBuilds+1){std::cerr<<"Continued travel lost its next refresh\n";fail();}
        glfwSetTime(blackHole.MilkyWayCacheTimestamp()+.6);capture("mw-cache-continued-flight-settled");
        Update(idleDelta);if(!idleFrame)fail();
        std::cout<<"Galaxy checks "<<(success?"PASSED":"FAILED")<<": "<<captures<<" scene captures; "<<failedLines.size()<<" assertion locations failed\n";
    };
    const auto checkSagittarius=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();SelectCatalogue(GalacticCores::firstId);EnterSelectedSystem(true);
        simulationPlaying=false;simulationTime=0;trajectories=false;visionProfile=0;fieldOfView=55;lensFlareStrength=0;exposureEv=0;SetMagnitudeLimit(7);
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto flow=capture("sgr-a-hot-flow-hdr");
        size_t blue=0;for(size_t p=0;p<flow.size();p+=3)if(flow[p+2]>flow[p]*1.5 && flow[p+2]>50)++blue;
        if(blue<1000){std::cerr<<"Sagittarius flow has no resolved blue volume\n";fail();}
        if(flow!=capture("sgr-a-hot-flow-paused")){std::cerr<<"Paused Sagittarius plasma changed\n";fail();}
        simulationTime=120;const auto moved=capture("sgr-a-hot-flow-120-seconds");if(moved==flow){std::cerr<<"Sagittarius flow did not advance with simulation time\n";fail();}
        blackHole.SetHotFlowDiagnostic(true);sceneCacheValid=false;capture("sgr-a-flow-transmission");
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
        std::vector<float> transmission(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,transmission.data());
        float minimum=1;size_t measured=0;
        for(int y=h/3;y<h*2/3;++y)for(int x=w/3;x<w*2/3;++x){const auto p=(static_cast<size_t>(y)*w+x)*4;
            if(transmission[p]>.5f && std::abs(transmission[p]-transmission[p+1])<.0001f && std::abs(transmission[p]-transmission[p+2])<.0001f){minimum=std::min(minimum,transmission[p]);++measured;}}
        std::cout<<"Sgr A flow: blue pixels="<<blue<<"; sampled transmission minimum="<<minimum<<"; samples="<<measured<<"\n";
        if(measured<1000 || minimum<.75f){std::cerr<<"Sagittarius flow became optically thick\n";fail();}
        blackHole.SetHotFlowDiagnostic(false);blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::RayStatus);sceneCacheValid=false;
        const auto status=capture("sgr-a-ray-status");size_t disk=0,unresolved=0;
        for(size_t p=0;p<status.size();p+=3){if(status[p]<30 && status[p+1]>100 && status[p+2]<30)++disk;if(status[p]>100 && status[p+1]<30 && status[p+2]>100)++unresolved;}
        if(disk>50 || unresolved>status.size()/3*.03){std::cerr<<"Sagittarius used an opaque disk or exhausted excessive rays\n";fail();}
        blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::None);sceneCacheValid=false;KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);
        const auto automatic=capture("sgr-a-hot-flow-auto");
        size_t clipped=0;
        for(size_t p=0;p<automatic.size();p+=3)
            if(std::min({automatic[p],automatic[p+1],automatic[p+2]})>248)++clipped;
        if(clipped>automatic.size()/300){
            std::cerr<<"Sagittarius was washed out by automatic exposure\n";fail();
        }
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        std::cout<<"Sagittarius checks "<<(success?"PASSED":"FAILED")<<"\n";
    };
    const auto checkGalacticDisks=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;simulationTime=0;trajectories=false;visionProfile=0;
        fieldOfView=55;lensFlareStrength=0;exposureEv=0;
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        double previousEmission=0,brightestGenerated=0,quasarLight=0,quasarMean=0,hotFlowMean=0;
        for(int id=GalacticCores::firstId;id<GalacticCores::firstId+GalacticCores::count;++id){
            const auto core=GalacticCores::Get(id);
            const double isco=KerrSpacetime::ProgradeIsco(core.RadiusAu(),core.spin);
            if(core.DiskOuterRadiusAu()<=isco || core.diskOuterRadii>20 || core.emission<=0)fail();
            if(!core.hotFlow && !core.quasar){
                if(core.emission!=GalacticCores::Get(id).emission || core.emission==previousEmission)fail();
                previousEmission=core.emission;
            }
            SelectCatalogue(id);EnterSelectedSystem(true);
            const double radiusInView=glm::length(starSystem.camera)/core.DiskOuterRadiusAu();
            if(radiusInView<2.5 || radiusInView>3.0)fail();
            const std::string label=core.hotFlow?"sgr-a-disk":core.quasar?"ton-618-disk":
                "generated-black-hole-"+std::to_string(id-GalacticCores::firstId);
            const auto pixels=capture((label+"-hdr").c_str());
            size_t illuminated=0;
            double light=0;
            for(size_t p=0;p<pixels.size();p+=3){
                const double luma=.2126*pixels[p]+.7152*pixels[p+1]+.0722*pixels[p+2];
                if(luma>42){++illuminated;light+=luma;}
            }
            if(illuminated<pixels.size()/3000 || illuminated>pixels.size()/8)fail();
            std::cout<<label<<" outer radius="<<core.DiskOuterRadiusAu()<<" AU; emission="<<core.emission
                <<"; illuminated pixels="<<illuminated<<"; display light="<<light<<"\n";
            const double mean=light/std::max<size_t>(1,illuminated);
            if(core.hotFlow)hotFlowMean=mean;
            else if(core.quasar){quasarLight=light;quasarMean=mean;}
            else brightestGenerated=std::max(brightestGenerated,light);
            if(core.quasar || id==GalacticCores::firstId+1){
                starSystem.camera*=12;
                sceneCacheValid=false;
                const auto distant=capture((label+"-distant").c_str());
                size_t distantLit=0;
                for(size_t p=0;p<distant.size();p+=3)
                    if(.2126*distant[p]+.7152*distant[p+1]+.0722*distant[p+2]>42)++distantLit;
                if(distantLit>=illuminated/2)fail();
            }
            // Keep the same optics for each distance pair. Check source coordinates
            // even where the actual sky is too faint to identify individual stars.
            fieldOfView=6.f;
            const auto aim=core.hotFlow?glm::normalize(MilkyWayModel::Orientation()[2]):
                glm::normalize(MilkyWayModel::CenterAu()-core.position);
            const auto right=glm::normalize(glm::cross(aim,MilkyWayModel::Orientation()[1]));
            cameraFront=glm::vec3(aim);cameraUp=glm::vec3(glm::cross(right,aim));
            const double firstDistanceLy=core.quasar?100.0:core.hotFlow?1.0:10.0;
            for(const double lightYears:{firstDistanceLy,4*firstDistanceLy}){
                const double distance=lightYears*Astronomy::auPerLightYear;
                const double einstein=std::sqrt(2*core.RadiusAu()/distance);
                const double offset=.75*einstein;
                starSystem.camera=glm::normalize(-aim+right*offset)*distance;
                sceneCacheValid=false;
                capture((label+"-galaxy-"+std::to_string(int(lightYears))+"ly").c_str(),false,{},true);
                blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::SkyCoordinates);
                sceneCacheValid=false;
                float dt=.016f;Update(dt);glFinish();
                const auto coords=readSceneInput();
                int w,h;
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
                glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
                const double focal=.5*h/std::tan(glm::radians(double(fieldOfView))*.5);
                const glm::dvec2 center(.5*w-.5-offset*focal,.5*h-.5);
                const double ring=focal*einstein;
                double maxError=0;
                for(double multiple:{.75,1.0,1.5,2.0})for(int i=0;i<16;++i){
                    const double angle=i*glm::two_pi<double>()/16;
                    const glm::ivec2 point(glm::round(center+multiple*ring*glm::dvec2(std::cos(angle),std::sin(angle))));
                    if(point.x<0 || point.x>=w || point.y<0 || point.y>=h){fail();continue;}
                    const auto delta=glm::dvec2(point)-center;
                    const auto predicted=glm::dvec2(point)-delta*(ring*ring/glm::dot(delta,delta));
                    const auto p=(size_t(point.y)*w+point.x)*4;
                    const glm::dvec2 measured(coords[p]*w-.5,coords[p+1]*h-.5);
                    const double error=glm::length(measured-predicted);
                    if(coords[p+2]!=1.f || !std::isfinite(error))fail();
                    maxError=std::max(maxError,error);
                }
                std::cout<<core.name<<" at "<<lightYears<<" ly: Einstein radius "<<ring
                         <<" px; maximum sky mapping error "<<maxError<<" px\n";
                if(maxError>1.5)fail();
                blackHole.SetLensingDiagnostic(BlackHole::LensDiagnostic::None);
            }
            fieldOfView=55;sceneCacheValid=false;
        }
        // Sagittarius fills more of the image with thin gas. Compare the
        // brightness of lit pixels instead of penalizing its wider halo.
        if(quasarLight<=brightestGenerated || quasarMean<=hotFlowMean)fail();
        std::cout<<"Galactic disk checks "<<(success?"PASSED":"FAILED")<<"\n";
    };
    if(check==RenderCheck::Lensing){checkLensing();checkGalacticDisks();checkSagittarius();return success;}
    const auto checkCoastAndBirds=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;lensFlareStrength=0;fieldOfView=74;visionProfile=0;exposureEv=0;
        KeyCallback(window,1200,0,GLFW_PRESS,0);starSystem.SetEarthClouds(false);
        const auto normal=[](double lat,double lon){
            lat=glm::radians(lat);lon=glm::radians(lon);
            return glm::dvec3(std::cos(lat)*std::cos(lon),std::sin(lat),-std::cos(lat)*std::sin(lon));
        };
        const auto map=[](const glm::dvec3& n){return PlanetTerrain::EarthGeography(glm::vec3(n));};
        glm::dvec3 land(0),sea(0);
        for(double lat=24.8;lat<26.25 && land==glm::dvec3(0);lat+=.055)
            for(double lon=-80.72;lon<-79.8;lon+=.014){
                const auto a=normal(lat,lon),b=normal(lat,lon+.014);
                if(map(a).y<.5 && map(b).y>=.5 && std::abs(map(a).x)<16){
                    land=a;sea=b;break;
                }
            }
        if(land==glm::dvec3(0)){std::cerr<<"No low coastal land for shore verification\n";fail();return;}
        for(int i=0;i<20;++i){
            const auto middle=glm::normalize(land+sea);
            if(map(middle).y<.5)land=middle;else sea=middle;
        }
        const auto coast=glm::normalize(land+sea);
        const auto earthDay=[&](const glm::dvec3& n){
            double best=-2,time=0;
            for(int hour=0;hour<24;++hour){
                const double candidate=hour*3600.;
                const auto alignment=glm::dot(starSystem.WeatherFrame(2,candidate)*n,glm::normalize(-starSystem.Position(2,candidate)));
                if(alignment>best){time=candidate;best=alignment;}
            }
            return time;
        };
        const auto changed=[](const auto& first,const auto& second){
            std::size_t count=0;
            for(std::size_t i=0;i<first.size();i+=3){
                const int difference=std::abs(int(first[i])-second[i])+std::abs(int(first[i+1])-second[i+1])+std::abs(int(first[i+2])-second[i+2]);
                count+=difference>9;
            }
            return count;
        };
        simulationTime=earthDay(coast);
        const auto frame=starSystem.WeatherFrame(2,simulationTime);
        const auto up=frame*coast;
        const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),up));
        const auto along=glm::cross(up,east);
        starSystem.camera=starSystem.Position(2,simulationTime)+up*Astronomy::earthRadiusAu+
            (up*42.+east*56.+along*42.)/Astronomy::metresPerAu;
        cameraFront=glm::vec3(glm::normalize(-up*.53-east*.7-along*.52));cameraUp=glm::vec3(up);
        starSystem.SetBirdsEnabled(false);starSystem.SetFishEnabled(false);
        starSystem.SetEarthShoreDetail(false);sceneCacheValid=false;const auto original=capture("earth-shore-detail-off");
        starSystem.SetEarthShoreDetail(true);sceneCacheValid=false;const auto shoreline=capture("earth-beach-shoreline");
        const auto beachPixels=changed(original,shoreline);
        std::cout<<"Earth shoreline detail: changed pixels="<<beachPixels<<"\n";
        if(beachPixels<1000)fail();
        if(check==RenderCheck::Shoreline){
            const auto& earth=starSystem.Planets()[2];
            const double radius=Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            const auto across=glm::normalize(glm::cross(glm::dvec3(0,1,0),coast));
            const auto offshore=[&](double metres){return glm::normalize(coast+across*(metres/radius));};
            const auto depthAt=[&](double metres){
                return PlanetTerrain::WaterDepthMetres(glm::vec3(offshore(metres)),earth.seed,earth.seaLevel,radius,true);
            };
            const auto floorAt=[&](double metres){
                const auto d=glm::vec3(offshore(metres));
                return PlanetTerrain::SurfaceElevation(d,earth.seed,0,earth.seaLevel,.003f,0,false,nullptr,true)*radius-depthAt(metres);
            };
            const double waterlineDepth=depthAt(1);
            const double floorStep=std::abs(floorAt(-1)-floorAt(1));
            if(depthAt(-2)>.001 || waterlineDepth>.18 || floorStep>.25)fail();

            const auto centre=starSystem.Position(2,simulationTime);
            const auto horizontal=frame*across;
            const auto alongCoast=glm::cross(up,horizontal);
            starSystem.camera=centre+frame*offshore(7)*(Astronomy::earthRadiusAu+2.2/Astronomy::metresPerAu);
            cameraFront=glm::vec3(glm::normalize(alongCoast-horizontal*.21-up*.11));cameraUp=glm::vec3(up);
            sceneCacheValid=false;const auto waterline=capture("earth-shore-waterline");
            const auto fixedOffset=glm::transpose(frame)*(starSystem.camera-centre);
            const auto fixedLook=glm::transpose(frame)*glm::dvec3(cameraFront);
            simulationTime+=1.85;
            const auto afterFrame=starSystem.WeatherFrame(2,simulationTime);
            starSystem.camera=starSystem.Position(2,simulationTime)+afterFrame*fixedOffset;
            cameraFront=glm::vec3(afterFrame*fixedLook);cameraUp=glm::vec3(afterFrame*coast);
            sceneCacheValid=false;
            const auto surfPixels=changed(waterline,capture("earth-shore-surf-runup"));
            if(surfPixels<300)fail();

            // Florida's tidal flats can stay too shallow for a diver within
            // view of the waterline. Pick a Pacific transect with a visible bed.
            glm::dvec3 diveCoast(0),seaward(0);
            double distance=0;
            for(double lat=33.0;lat<37.2 && distance==0;lat+=.055){
                for(double lon=-117.0;lon>-123.0 && distance==0;lon-=.025){
                    auto inland=normal(lat,lon),ocean=normal(lat,lon-.025);
                    if(PlanetTerrain::EarthGeography(glm::vec3(inland),false).y>=.5 ||
                        PlanetTerrain::EarthGeography(glm::vec3(ocean),false).y<.5)continue;
                    for(int step=0;step<17;++step){
                        const auto mid=glm::normalize(inland+ocean);
                        if(PlanetTerrain::EarthGeography(glm::vec3(mid),false).y<.5)inland=mid;else ocean=mid;
                    }
                    const auto edge=glm::normalize(inland+ocean);
                    const auto west=glm::normalize(glm::cross(edge,glm::dvec3(0,1,0)));
                    for(double offset=12;offset<=180;offset+=12){
                        const auto direction=glm::vec3(glm::normalize(edge+west*(offset/radius)));
                        const double depth=PlanetTerrain::WaterDepthMetres(direction,earth.seed,earth.seaLevel,radius,true);
                        if(depth>=1.8 && depth<=8.0){diveCoast=edge;seaward=west;distance=offset;break;}
                    }
                }
            }
            if(distance==0){std::cerr<<"No coastal site with a shallow dive near shore\n";fail();return;}
            simulationTime=earthDay(diveCoast);
            const auto diveFrame=starSystem.WeatherFrame(2,simulationTime);
            const auto diveDirection=glm::normalize(diveCoast+seaward*(distance/radius));
            const auto diveUp=diveFrame*diveDirection;
            const auto shoreward=-diveFrame*seaward;
            starSystem.SelectPlanet(2);
            starSystem.camera=starSystem.Position(2,simulationTime)+diveUp*(Astronomy::earthRadiusAu+5.0/Astronomy::metresPerAu);
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            starSystem.MoveOnSurface({},Astronomy::observerClearanceAu*Astronomy::metresPerAu+.9,cameraFront,cameraUp);
            cameraFront=glm::vec3(glm::normalize(shoreward+glm::cross(diveUp,shoreward)*.45-diveUp*.10));cameraUp=glm::vec3(diveUp);
            sceneCacheValid=false;const auto landedDive=capture("earth-shore-submerged");
            const double dive=starSystem.DepthBelowWater();
            if(dive<.6)fail();
            const auto plants=starSystem.VisibleOceanPlants();
            starSystem.SetVegetationEnabled(false);sceneCacheValid=false;
            const auto bareBottom=capture("earth-shore-seabed-without-plants");
            starSystem.SetVegetationEnabled(true);
            const auto plantPixels=changed(landedDive,bareBottom);
            std::cout<<"Earth seabed plants: draws="<<plants<<"; visible pixels changed="<<plantPixels<<'\n';
            if(!plants || plantPixels<150)fail();
#ifdef _WIN32
            const auto sendMotionKey=[&](WPARAM key,UINT message) {
                const auto scan=static_cast<LPARAM>(MapVirtualKeyW(static_cast<UINT>(key),MAPVK_VK_TO_VSC))<<16;
                SendMessageW(glfwGetWin32Window(window),message,key,scan|1|(message==WM_KEYUP?3LL<<30:0));
            };
            const auto checkSwimControls=[&](const char* name,glm::dvec3& position,double& speedAu,auto move){
                constexpr float interval=.12f;
                const auto travel=[&](WPARAM key){
                    const auto start=position;
                    sendMotionKey(key,WM_KEYDOWN);
                    move(interval);
                    sendMotionKey(key,WM_KEYUP);
                    return glm::length(position-start)*Astronomy::metresPerAu;
                };
                for(const double speed:{1.3,9.0}){
                    speedAu=speed/Astronomy::metresPerAu;
                    const double sideways=travel('D');
                    travel('A');
                    const double down=travel('F'),upward=travel('R');
                    const double expected=interval*std::min(speed,FlightUnits::swimSpeedAu*Astronomy::metresPerAu);
                    std::cout<<name<<" swim at "<<speed<<" m/s: lateral="<<sideways<<" m; dive="<<down<<" m; rise="<<upward<<" m\n";
                    if(std::abs(sideways-expected)>.008 || std::abs(down-expected)>.008 || std::abs(upward-expected)>.008)fail();
                }
            };
            checkSwimControls("Earth",starSystem.camera,starSystem.speedAu,
                [&](float dt){starSystem.Move(window,dt,cameraFront,cameraUp);});
            const auto diveCamera=starSystem.camera;
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            starSystem.camera=diveCamera+diveUp*((dive+1.5)/Astronomy::metresPerAu);
            starSystem.speedAu=(dive+1.5)/Astronomy::metresPerAu;
            if(starSystem.DepthBelowWater()>0)fail();
            sendMotionKey('F',WM_KEYDOWN);
            starSystem.Move(window,1.f,cameraFront,cameraUp);
            sendMotionKey('F',WM_KEYUP);
            const double freeDepth=starSystem.DepthBelowWater();
            if(starSystem.IsLanded() || std::abs(freeDepth-dive)>.05)fail();
            sceneCacheValid=false;const auto freeDive=capture("earth-shore-free-dive");
            const auto unmatched=changed(landedDive,freeDive);
            if(unmatched>landedDive.size()/30 || starSystem.DrawnAsteroidMarkers()!=0)fail();
#ifdef RENDER_ENGINE_DX12
            if(NativeDX12::SetHardwareRays(true)){
                sceneCacheValid=false;const auto tracedDive=capture("earth-shore-free-dive-dxr");
                const auto rayDifference=changed(freeDive,tracedDive);
                std::cout<<"DXR dive: pixels differing from raster dive="<<rayDifference<<'\n';
                if(rayDifference>freeDive.size()/20)fail();
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                const auto litDive=capture("earth-dive-flashlight-dxr");
                if(changed(tracedDive,litDive)<1000)fail();
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                NativeDX12::SetHardwareRays(false);
                NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
            }
#endif
            sendMotionKey('R',WM_KEYDOWN);
            starSystem.Move(window,1.f,cameraFront,cameraUp);
            sendMotionKey('R',WM_KEYUP);
            const bool resurfaced=starSystem.DepthBelowWater()==0;
            if(!resurfaced)fail();
            starSystem.speedAu=200.0/Astronomy::metresPerAu;
            sendMotionKey('F',WM_KEYDOWN);
            starSystem.Move(window,1.f,cameraFront,cameraUp);
            sendMotionKey('F',WM_KEYUP);
            const double floorDepth=starSystem.DepthBelowWater();
            const double column=PlanetTerrain::WaterDepthMetres(glm::vec3(diveDirection),earth.seed,earth.seaLevel,radius,true);
            if(std::abs(floorDepth-(column-.35+dive-.9))>.05)fail();
            std::cout<<"Free-camera dive: depth="<<freeDepth<<" m; pixels differing from landed dive="<<unmatched
                <<"; resurfaced="<<resurfaced<<"; stopped at seabed depth="<<floorDepth<<" m\n";
#endif
            if(starSystem.IsLanded())starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            starSystem.SetEarthClouds(true);
            const auto diveView=[&](const char* name,const glm::dvec3& local,double time,double depth){
                simulationTime=time;
                const auto rotation=starSystem.WeatherFrame(2,time);
                const auto radial=rotation*local;
                const auto tangent=rotation*glm::normalize(glm::cross(glm::dvec3(0,1,0),local));
                starSystem.camera=starSystem.Position(2,time)+radial*((earth.radiusEarth*radius-depth)/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(radial*.93+tangent*.36));
                cameraUp=glm::vec3(radial);
                sceneCacheValid=false;
                auto pixels=capture(name,false,{},true);
                const double actualDepth=starSystem.DepthBelowWater();
                std::cout<<name<<": depth="<<actualDepth<<" m\n";
                if(std::abs(actualDepth-depth)>1.4 || actualDepth<=0)fail();
                return pixels;
            };
            const double shallowTime=simulationTime;
            const auto surface=diveView("earth-underwater-surface-refraction",diveDirection,shallowTime,.9);
            const auto moved=diveView("earth-underwater-surface-in-motion",diveDirection,shallowTime+1.67,.9);
            const auto openOcean=normal(24.0,-67.0);
            const auto deep=diveView("earth-underwater-deep-light",openOcean,earthDay(openOcean),78.0);
            const auto meanLight=[](const auto& pixels){
                double light=0;
                for(std::size_t p=0;p<pixels.size();p+=3)
                    light+=.2126*pixels[p]+.7152*pixels[p+1]+.0722*pixels[p+2];
                return light/(pixels.size()/3);
            };
            const auto movingSurface=changed(surface,moved);
            const double shallowLight=meanLight(surface),deepLight=meanLight(deep);
            if(movingSurface<1200 || shallowLight<50 || deepLight>shallowLight*.6 || starSystem.VisibleOceanPlants()!=0)fail();
            std::cout<<"Underwater optics: animated surface pixels="<<movingSurface<<"; shallow light="<<shallowLight
                <<"; deep light="<<deepLight<<'\n';
            glm::dvec3 kelpSite(0);
            double shelfDepth=0;
            for(double metres=distance+12;metres<=650;metres+=12){
                const auto candidate=glm::normalize(diveCoast+seaward*(metres/radius));
                const double depth=PlanetTerrain::WaterDepthMetres(glm::vec3(candidate),earth.seed,earth.seaLevel,radius,true);
                if(depth>=6.0 && depth<=16.0){kelpSite=candidate;shelfDepth=depth;break;}
            }
            if(shelfDepth>0){
                simulationTime=earthDay(kelpSite);
                const auto localFrame=starSystem.WeatherFrame(2,simulationTime);
                const auto radial=localFrame*kelpSite;
                const auto alongShore=glm::normalize(glm::cross(radial,localFrame*seaward));
                starSystem.camera=starSystem.Position(2,simulationTime)+radial*((earth.radiusEarth*radius-shelfDepth+1.45)/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(alongShore-localFrame*seaward*.12-radial*.08));
                cameraUp=glm::vec3(radial);
                sceneCacheValid=false;const auto plantBed=capture("earth-ocean-plant-bed");
                const auto kinds=starSystem.VisibleOceanPlantKinds();
                const auto rocks=starSystem.VisibleSeabedRocks();
                std::cout<<"Earth plant bed: depth="<<shelfDepth<<" m; instances="<<starSystem.VisibleOceanPlants()
                    <<"; species mask="<<kinds<<"; seabed rocks="<<rocks<<'\n';
                if(kinds!=7 || starSystem.VisibleOceanPlants()<=plants || rocks==0)fail();
                KeyCallback(window,FlashlightBrightnessCommand,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                const auto dim=capture("earth-ocean-flashlight-low");
                KeyCallback(window,FlashlightBrightnessCommand+2,0,GLFW_PRESS,0);
                const auto bright=capture("earth-ocean-flashlight-high");
                KeyCallback(window,FlashlightStaticCommand,0,GLFW_PRESS,0);
                const auto staticBeam=capture("earth-ocean-flashlight-static");
                KeyCallback(window,FlashlightAdaptiveCommand,0,GLFW_PRESS,0);
                if(!flashlightAdaptive || changed(bright,staticBeam)<1000)fail();
                KeyCallback(window,FlashlightReachCommand+3,0,GLFW_PRESS,0);
                const auto longReach=capture("earth-ocean-flashlight-long-reach");
                KeyCallback(window,FlashlightMenuCommand,0,GLFW_PRESS,0);
                const auto restored=capture("earth-ocean-flashlight-off");
                KeyCallback(window,FlashlightBrightnessCommand+1,0,GLFW_PRESS,0);
                KeyCallback(window,FlashlightReachCommand+2,0,GLFW_PRESS,0);
                const auto brightnessPixels=changed(dim,bright),reachPixels=changed(bright,longReach);
                const auto litPixels=changed(plantBed,bright),offPixels=changed(plantBed,restored);
                std::cout<<"Flashlight underwater: lit pixels="<<litPixels<<"; brightness changes="<<brightnessPixels
                    <<"; reach changes="<<reachPixels<<"; switched-off changes="<<offPixels<<'\n';
                if(litPixels<1000 || brightnessPixels<1000 || reachPixels<1000 || offPixels>300)fail();
#ifdef RENDER_ENGINE_DX12
                if(NativeDX12::SetHardwareRays(true)){
                    // Compare at the same resolution, isolating the effect of ray-traced lighting.
                    NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
                    const auto passes=NativeDX12::RayPassCount();
                    sceneCacheValid=false;const auto tracedBed=capture("earth-ocean-plant-bed-dxr");
                    std::size_t shadowed=0;
                    for(std::size_t pixel=1;pixel<plantBed.size();pixel+=3)
                        if(int(plantBed[pixel])-int(tracedBed[pixel])>4)++shadowed;
                    const auto geometry=NativeDX12::RayGeometryCount(NativeDX12::RayKind::Submerged);
                    std::cout<<"DXR plant bed: shadowed pixels="<<shadowed<<"; submerged draws="<<geometry<<'\n';
                    if(NativeDX12::RayPassCount()<=passes || geometry<4 || shadowed<80 || shadowed>plantBed.size()/9)fail();
                    NativeDX12::SetHardwareRays(false);
                }
#endif
                const auto dayTime=simulationTime;
                const auto dayCamera=starSystem.camera;
                const auto dayFront=cameraFront,dayUp=cameraUp;
                // At night the lamp is the only directional light on the bed.
                simulationTime=dayTime+earth.daySeconds*.5;
                const auto dayToNight=starSystem.WeatherFrame(2,simulationTime)*glm::transpose(localFrame);
                starSystem.camera=starSystem.Position(2,simulationTime)+dayToNight*(dayCamera-starSystem.Position(2,dayTime));
                cameraFront=glm::vec3(glm::normalize(dayToNight*(glm::dvec3(dayFront)-radial*.23)));
                cameraUp=glm::vec3(dayToNight*radial);
                KeyCallback(window,FlashlightBrightnessCommand+2,0,GLFW_PRESS,0);
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                capture("earth-ocean-tilted-flashlight-shadows");
                KeyCallback(window,GLFW_KEY_K,0,GLFW_PRESS,0);
                KeyCallback(window,FlashlightBrightnessCommand+1,0,GLFW_PRESS,0);
                simulationTime=dayTime;starSystem.camera=dayCamera;cameraFront=dayFront;cameraUp=dayUp;
            }else{std::cerr<<"No shallow temperate shelf for the ocean plant bed check\n";fail();}
            std::cout<<"Earth coast: depth 1 m offshore="<<waterlineDepth<<" m; seabed change across 2 m="<<floorStep
                <<" m; diver depth="<<dive<<" m; distance from shore="<<distance<<" m; moving surf pixels="<<surfPixels<<"\n";
            for(unsigned i=0;i<EarthWonders::coastViews.size();++i){
                const auto& site=EarthWonders::coastViews[i];
                const auto& profile=CoastalRelief::sites[i];
                const auto inland=glm::normalize(profile.up+profile.inland*(60.0/radius));
                const auto seaPoint=glm::normalize(profile.up-profile.inland*(60.0/radius));
                const double top=PlanetTerrain::SurfaceElevation(glm::vec3(inland),earth.seed,0,earth.seaLevel,.003f,0,false,nullptr,true)*radius;
                const float shelf=PlanetTerrain::WaterDepthMetres(glm::vec3(seaPoint),earth.seed,earth.seaLevel,radius,true);
                std::cout<<site.name<<" crown="<<top<<" m, shelf="<<shelf<<" m\n";
                if(!(top>profile.height*.7 && top<profile.height*1.4 && shelf>.1))fail();
                simulationTime=earthDay(site.Direction());
                const auto results=navigationCatalog.Find(site.name,simulationTime);
                const auto view=std::find_if(results.begin(),results.end(),[&](const auto& entry){
                    return entry.earthWonder==static_cast<int>(EarthWonders::firstCoast+i);
                });
                if(view==results.end()){fail();continue;}
                ActivateNavigation(NavigationPanel::Action::Go,*view);
                sceneCacheValid=false;
                capture(site.key);
            }
#ifdef _WIN32
            StartGargantua();
            const auto miller=BlackHole::PlanetPosition(simulationTime);
            cameraPos=miller+glm::dvec3(0,0,1.02*Astronomy::millerRadiusAu);
            ToggleLanding();
            MoveOnPlanetSurface({},Astronomy::observerLengthMetres*.5+2.0);
            const auto oldFocus=isFocused;
            isFocused=true;
            checkSwimControls("Miller",cameraPos,cameraSpeed,[&](float dt){ProcessCamera(window,dt);});
            isFocused=oldFocus;
            if(!landed || landedPlanet!=0 || DepthBelowWater()<1.9)fail();
#endif
            return;
        }
        starSystem.SetBirdsEnabled(true);
        unsigned species=0;std::size_t birds=0,birdMovement=0;
        for(const auto n:{coast,normal(25.85,-80.72),normal(29.3,-82.3)}){
            const double time=earthDay(n);
            const auto pose=[&](double offset,int heading){
                simulationTime=time+offset;
                const auto radial=starSystem.WeatherFrame(2,simulationTime)*n;
                const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),radial)),north=glm::cross(radial,east);
                const double angle=glm::half_pi<double>()*heading;
                starSystem.camera=starSystem.Position(2,simulationTime)+radial*(Astronomy::earthRadiusAu+
                    (std::max(0.f,map(n).x)+24.0)/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(east*std::cos(angle)+north*std::sin(angle)+radial*.045));
                cameraUp=glm::vec3(radial);sceneCacheValid=false;
            };
            for(int heading=0;heading<4;++heading){
                pose(0,heading);float dt=.016f;Update(dt);
                const auto visible=starSystem.VisibleBirds();
                species|=starSystem.VisibleBirdSpecies();
                if(visible>birds){
                    birds=visible;
                    if(birdMovement==0 && visible>=3){
                        const auto resting=capture("earth-bird-flocks");
                        pose(.18,heading);const auto moving=capture("earth-bird-flocks-in-flight");
                        birdMovement=changed(resting,moving);
                        pose(0,heading);
                    }
                }
            }
        }
        std::cout<<"Bird flocks: birds="<<birds<<"; species mask="<<species<<"; motion pixels="<<birdMovement<<"\n";
        if(birds<3 || (species&(species-1))==0 || birdMovement<30)fail();
        starSystem.SetFishEnabled(true);starSystem.SetEarthClouds(true);
    };
    const auto checkNatureJourney=[&](){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();simulationTime=0;simulationPlaying=false;
        trajectories=false;lensFlareStrength=0;fieldOfView=75;visionProfile=0;exposureEv=0;KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto earth=starSystem.Position(2,0);const auto rotation=starSystem.WeatherFrame(2,0);const auto& body=starSystem.Planets()[2];
        const PlanetVegetation::Profile profile{body.seed,body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu,body.temperature,body.seaLevel,body.HasMulticellularLife(),body.earthPoles};
        const double nightTime=body.daySeconds*.5;
        const auto nightEarth=starSystem.Position(2,nightTime);
        const auto nightRotation=starSystem.WeatherFrame(2,nightTime);
        std::array<bool,3> seen{};
        for(int i=0;i<24000 && !std::all_of(seen.begin(),seen.end(),[](bool b){return b;});++i){
            const double y=1-2*(i+.5)/24000,angle=i*2.399963229728653;
            const glm::dvec3 n(std::sqrt(1-y*y)*std::cos(angle),y,std::sqrt(1-y*y)*std::sin(angle));
            const auto habitat=PlanetVegetation::Sample(profile,n);
            if(!habitat.suitable || habitat.grass<.4 || habitat.forest<.08 || seen[habitat.species] || glm::dot(rotation*n,glm::normalize(-earth))<.2)continue;
            if(habitat.species==2 && glm::dot(nightRotation*n,glm::normalize(-nightEarth))>-.2)continue;
            const auto radial=rotation*n;const auto east=glm::normalize(glm::cross(glm::dvec3(0,1,0),radial));
            starSystem.camera=earth+radial*((profile.radiusMetres*(1+habitat.elevation)+3)/Astronomy::metresPerAu);
            cameraUp=glm::vec3(radial);cameraFront=glm::normalize(glm::vec3(east)-cameraUp*.06f);
            starSystem.SetVegetationEnabled(true);sceneCacheValid=false;float dt=.016f;Update(dt);
            if(starSystem.VisibleTrees()==0 || starSystem.VisibleGrassSprites()==0)continue;
            const auto name="life-earth-species-"+std::to_string(habitat.species);
            const auto on=capture(name.c_str());const auto trees=starSystem.VisibleTrees(),grass=starSystem.VisibleGrassSprites();
            starSystem.SetVegetationEnabled(false);sceneCacheValid=false;const auto off=capture((name+"-off").c_str());
            size_t change=0;for(size_t p=0;p<on.size();p+=3)if(std::abs(int(on[p])-off[p])+std::abs(int(on[p+1])-off[p+1])+std::abs(int(on[p+2])-off[p+2])>5)++change;
            std::cout<<name<<": trees="<<trees<<" grass="<<grass<<" changed="<<change<<" pixels\n";
            if(change<50 || trees>2000 || grass>6000)fail();seen[habitat.species]=true;starSystem.SetVegetationEnabled(true);
            if(habitat.species==2){
                const auto groundView=[&](double time){
                    simulationTime=time;
                    const auto frame=starSystem.WeatherFrame(2,time);
                    starSystem.camera=starSystem.Position(2,time)+frame*n*((profile.radiusMetres*(1+habitat.elevation)+3)/Astronomy::metresPerAu);
                    cameraUp=glm::vec3(frame*n);
                    cameraFront=glm::normalize(glm::vec3(frame*glm::transpose(rotation)*east)-cameraUp*.06f);
                    sceneCacheValid=false;
                };
                starSystem.SetEarthClouds(false);
                starSystem.SetWeather(0,0);groundView(0);
                const auto calm=capture("life-foliage-calm");
                {
                    // Freeze sun, camera and weather. Render the same grass directly so
                    // visitor collection cannot replace this synthetic ground contact.
                    int w,h;glfwGetFramebufferSize(window,&w,&h);
                    const auto forward=glm::transpose(rotation)*east;
                    const glm::dmat3 axes(glm::cross(n,forward),n,forward);
                    const auto ground=n*(profile.radiusMetres*(1+habitat.elevation));
                    const auto front=glm::normalize(glm::vec3(east)-cameraUp*.48f);
                    auto& contacts=starSystem.PlantContacts();
                    const auto meadow=[&](const char* shot,double now,bool press){
                        contacts.Begin(starSystem.SystemId(),now);
                        if(press)contacts.Add(2,ground+forward*6.,axes,glm::dvec3(3.,1.5,4.));
                        return capture(shot,false,[&]{
                            glViewport(0,0,w,h);
                            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
                            optics.BeginFrame();
                            glClearColor(0,0,0,0);
                            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                            starSystem.Render(fieldOfView,float(w)/h,front,cameraUp,simulationTime,false);
                            optics.Render(0,fieldOfView,0,true,0);
#ifdef RENDER_ENGINE_DX12
                            NativeDX12::PresentScene();
#else
                            glfwSwapBuffers(window);
#endif
                        });
                    };
                    const auto upright=meadow("life-grass-upright",0,false);
                    const auto pressed=meadow("life-grass-pressed",1,true);
                    const auto held=meadow("life-grass-released",1.05,false);
                    const auto raised=meadow("life-grass-recovered",30,false);
                    size_t flattened=0,retained=0,residual=0;
                    for(size_t p=0;p<upright.size();p+=3){
                        const auto differs=[&](const auto& shot){
                            int delta=0;
                            for(int c=0;c<3;++c)delta+=std::abs(int(shot[p+c])-upright[p+c]);
                            return delta>12;
                        };
                        if(!differs(pressed))continue;
                        ++flattened;retained+=differs(held);residual+=differs(raised);
                    }
                    std::cout<<"Grass contact: changed="<<flattened<<" held="<<retained
                        <<" residual="<<residual<<" pixels\n";
                    if(flattened<100 || retained<flattened*9/10 || residual>flattened/10)fail();
                }
                starSystem.SetVegetationEnabled(false);sceneCacheValid=false;
                const auto calmGround=capture("life-foliage-calm-ground");
                starSystem.SetWeather(3,0);sceneCacheValid=false;
                const auto windyGround=capture("life-foliage-windy-ground");
                starSystem.SetVegetationEnabled(true);sceneCacheValid=false;
                const auto windy=capture("life-foliage-windy");
                if(starSystem.VisibleTrees()!=trees || starSystem.VisibleGrassSprites()!=grass)fail();
                starSystem.SetWeather(0,0);groundView(nightTime);
                const auto night=capture("life-foliage-night");
                size_t windPixels=0;double dayLight=0,nightLight=0;
                for(size_t p=0;p<calm.size();p+=3){
                    int foliage=0,motion=0;
                    for(int c=0;c<3;++c){
                        foliage+=std::abs(int(calm[p+c])-calmGround[p+c]);
                        motion+=std::abs((int(windy[p+c])-windyGround[p+c])-(int(calm[p+c])-calmGround[p+c]));
                    }
                    if(motion>8)++windPixels;
                    if(foliage>12){dayLight+=calm[p+1];nightLight+=night[p+1];}
                }
                std::cout<<"Foliage response: wind changed "<<windPixels<<" pixels; night/day luminance="<<nightLight/std::max(dayLight,1.)<<"\n";
                if(windPixels<250 || dayLight<1000 || nightLight>dayLight*.55)fail();
                starSystem.SetWeather(1,1);starSystem.SetEarthClouds(true);groundView(0);
            }
        }
        if(!std::all_of(seen.begin(),seen.end(),[](bool b){return b;})){std::cerr<<"Missing visible living-planet tree species / grass\n";fail();}
        for(int id=GalacticCores::firstId;id<GalacticCores::firstId+GalacticCores::count;++id){
            SelectCatalogue(id);EnterSelectedSystem(true);const auto core=GalacticCores::Get(id);
            const auto frame=core.diskFrame;
            const double horizon=KerrSpacetime::Horizon(core.RadiusAu(),core.spin);
            starSystem.camera=frame*glm::dvec3(horizon*.98,0,0);horizonReached=observerGravity=false;blackHoleJourney.Reset();
            UpdateBlackHoleJourney(frame*glm::dvec3(horizon*1.1,0,0),.25f);
            if(!observerGravity || !blackHoleJourney.inside){std::cerr<<"Core horizon entry blocked: "<<id<<"\n";fail();}
            for(int step=0;step<64;++step)UpdateBlackHoleJourney(starSystem.camera,.25f);
            if(blackHoleJourney.tesseract){std::cerr<<"Ordinary black hole acquired Gargantua destination\n";fail();}
        }
        StartGargantua();trajectories=false;selectedTarget=-1;const auto frame=InterstellarWorlds::Orientation();
        const double horizon=KerrSpacetime::Horizon(BlackHole::HorizonRadius(),blackHole.Spin());
        const double kmToAu=1000/Astronomy::metresPerAu;
        cameraPos=frame*glm::dvec3(0,0,horizon-999*kmToAu);cameraFront=glm::normalize(glm::vec3(-cameraPos));cameraUp=glm::vec3(frame[1]);
        const auto originalFront=cameraFront,originalUp=cameraUp;fieldOfView=63;cameraSpeed=.013;
        UpdateBlackHoleJourney(frame*glm::dvec3(0,0,horizon*1.1),.25f);
        if(!blackHoleJourney.inside || observerGravity)fail();
        const auto horizonView=capture("gargantua-event-horizon-interior",false,{},true);
        const auto horizonPosition=cameraPos;
        const bool focusBefore=isFocused,captureBefore=mouseCaptured;
        isFocused=true;SetMouseCaptured(true);
        KeyCallback(window,GLFW_KEY_H,0,GLFW_PRESS,0);
        if(!observerGravity || cameraUp!=originalUp || !mouseCaptured)fail();
        MouseCallback(window,100,100);MouseCallback(window,160,135);
        const auto aimedFront=cameraFront,aimedUp=cameraUp;
        UpdateObserver(simulationTime,.016f);
        if(aimedFront==originalFront || aimedUp==originalUp || cameraFront!=aimedFront || cameraUp!=aimedUp)
            {std::cerr<<"Mouse look was lost during the horizon fall\n";fail();}
        SetMouseCaptured(captureBefore);isFocused=focusBefore;
        if(capture("gargantua-event-horizon-look-around",false,{},true)==horizonView)fail();
        observerGravity=kerrObserverValid=false;horizonReached=true;pendingObserverProper=0;
        cameraPos=horizonPosition;cameraFront=originalFront;cameraUp=originalUp;
        for(int step=0;step<64;++step)UpdateBlackHoleJourney(cameraPos,.25f);
        if(blackHoleJourney.tesseract){std::cerr<<"Tesseract is visible less than 1,000 km below the horizon\n";fail();}
        cameraPos=frame*glm::dvec3(0,0,horizon-1001*kmToAu);
        UpdateBlackHoleJourney(cameraPos,.016f);
        if(!blackHoleJourney.tesseract || blackHoleJourney.gridBlend>=1 || blackHoleJourney.interiorBlend!=0){
            std::cerr<<"Tesseract did not begin a distant reveal just past 1,000 km\n";fail();
        }
        cameraPos=frame*glm::dvec3(0,0,horizon-6500*kmToAu);
        UpdateBlackHoleJourney(cameraPos,.016f);
        if(blackHoleJourney.gridBlend!=1 || blackHoleJourney.interiorBlend!=0)fail();
        sceneCacheValid=false;capture("gargantua-tesseract-distant-grid");
        for(double depth:{.91,.80,.65,.54}){
            cameraPos=frame*glm::dvec3(0,0,horizon*depth);const auto position=cameraPos;
            simulationPlaying=true;
            const double time=simulationTime;const bool playback=simulationPlaying;
            UpdateBlackHoleJourney(position,.016f);
            if(cameraPos!=position || cameraFront!=originalFront || cameraUp!=originalUp || fieldOfView!=63 || cameraSpeed!=.013
                || simulationTime!=time || simulationPlaying!=playback){std::cerr<<"Spatial reveal reset the observer pose or controls\n";fail();}
            simulationPlaying=false;
            if((depth>=.80 && blackHoleJourney.interiorBlend!=0) || (depth==.65 && !(blackHoleJourney.interiorBlend>0 && blackHoleJourney.interiorBlend<1)))fail();
            sceneCacheValid=false;capture(("gargantua-descent-depth-"+std::to_string(int(depth*100))).c_str(),false,{},true);
        }
        if(blackHoleJourney.interiorBlend!=1 || observerGravity || blackHoleJourney.atLimit)fail();
        const double scale=TesseractSpace::Scale(BlackHole::HorizonRadius());
        cameraFront=glm::vec3(frame[2]);cameraUp=glm::vec3(frame[1]);
        const auto transitionStart=cameraPos;
        for(int i=0;i<10;++i){MoveThroughInterior({0,0,1},.1f,false);UpdateBlackHoleJourney(transitionStart,.1f);}
        if(!InTesseractRoom() || KerrSpacetime::Radius(glm::transpose(frame)*cameraPos,BlackHole::HorizonRadius(),blackHole.Spin())<=
            horizon*BlackHoleJourney::furnishedRadiusFraction)fail();
        cameraPos=frame*glm::dvec3(0,2,1.48)*scale;
        cameraFront=glm::normalize(glm::vec3(frame*glm::dvec3(0,-.26,-1)));cameraUp=glm::vec3(frame[1]);fieldOfView=78;
        UpdateBlackHoleJourney(cameraPos,.016f);const auto landingStart=cameraPos;
        ToggleLanding();if(cameraPos!=landingStart || !interiorLanding)fail();
        double maximumStep=0;
        for(int step=0;step<100;++step){const auto before=cameraPos;MoveInterior({},.05f);maximumStep=std::max(maximumStep,glm::length(cameraPos-before)/scale);}
        const auto foot=glm::transpose(frame)*cameraPos/scale;
        if(!interiorGrounded || std::abs(foot.y-TesseractSpace::deckTop-TesseractSpace::eyeHeight)>1e-8 || maximumStep>.8){std::cerr<<"Interior landing snapped or missed its deck\n";fail();}
        const auto grounded=cameraPos;MoveThroughInterior({1,0,0},.05f,false);
        if(!interiorGrounded || std::abs(glm::length(cameraPos-grounded)/scale-.1)>1e-5)fail();
        sceneCacheValid=false;capture("gargantua-tesseract-bedroom-landed");
        const auto liftoff=cameraPos;ToggleLanding();if(cameraPos!=liftoff || interiorLanding)fail();
        const double exteriorSpeed=.13*Astronomy::lightSpeedAu;
        cameraSpeed=exteriorSpeed;
        KeyCallback(window,GLFW_KEY_LEFT_BRACKET,0,GLFW_PRESS,0);
        if(cameraSpeed!=exteriorSpeed || TesseractSpeed()!=TesseractSpace::defaultFlightSpeed*.5)fail();
        KeyCallback(window,GLFW_KEY_RIGHT_BRACKET,0,GLFW_PRESS,0);
        cameraPos=frame*glm::dvec3(-2.1,1.65,1.48)*scale;
        const auto startFlight=cameraPos;
        observerGravity=true;
        for(int i=0;i<12;++i)MoveThroughInterior({1,0,0},.1f,false);
        const auto travel=glm::transpose(frame)*(cameraPos-startFlight)/scale;
        if(observerGravity || glm::length(travel-glm::dvec3(4.2,0,0))>1e-5 || cameraSpeed!=exteriorSpeed)
            {std::cerr<<"Bedroom flight did not use its own metre-scale speed\n";fail();}
        cameraFront=glm::normalize(glm::vec3(frame*glm::dvec3(-.48,-.26,-1)));
        sceneCacheValid=false;capture("gargantua-tesseract-bedroom-freecam");
        observerGravity=true;kerrObserverValid=false;interiorDrift=false;const auto fallingStart=cameraPos;
        const int savedTimeRate=timeRateIndex;timeRateIndex=4;
        UpdateObserver(simulationTime,.1f);
        timeRateIndex=savedTimeRate;
        if(glm::length(cameraPos-fallingStart)<=0 || glm::length(cameraPos-fallingStart)>scale*.01 || !observerGravity){std::cerr<<"Continuous interior free fall failed\n";fail();}
        observerGravity=false;
        cameraPos=frame*glm::dvec3(3.5,4.1,4.3)*scale;
        cameraFront=glm::normalize(glm::vec3(frame*glm::dvec3(-.58,-.38,-1)));sceneCacheValid=false;capture("gargantua-tesseract-bedroom-lattice");
        std::cout<<"Seamless interior: mouse look during free fall, stable reveal, gradual landing, and "
            <<travel.x<<" m bedroom flight in 1.2 seconds\n";
        KeyCallback(window,GLFW_KEY_HOME,0,GLFW_PRESS,0);if(blackHoleJourney.inside || blackHoleJourney.tesseract)fail();
        std::cout<<"Nature and interior journey checks "<<(success?"PASSED":"FAILED")<<"\n";
    };
    const auto checkGargantua=[&](){
        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();simulationPlaying=false;simulationTime=0;
        selectedTarget=-1;trajectories=false;visionProfile=0;fieldOfView=55;lensFlareStrength=0;exposureEv=0;
        blackHole.SetSpin(.8);blackHole.SetRayBudget(256);KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto emission=[](unsigned texture){
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);GLint w,h;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            std::vector<float> pixels(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());
            double sum=0;size_t area=0;for(size_t p=0;p<pixels.size();p+=4){const float peak=std::max({pixels[p],pixels[p+1],pixels[p+2]});if(pixels[p+3]>.5f && peak>.2f){sum+=peak;++area;}}
            return std::pair<double,size_t>(sum,area);
        };
        blackHole.SetGargantuaDisk(1.03f/.24f,3.f);sceneCacheValid=false;capture("gargantua-disc-previous-baseline");const auto old=emission(optics.SceneInputTexture());
        blackHole.SetGargantuaDisk(8.f,3.f);sceneCacheValid=false;capture("gargantua-disc-larger");const auto larger=emission(optics.SceneInputTexture());
        blackHole.SetGargantuaDisk(8.f,6.4f);sceneCacheValid=false;const auto bright=capture("gargantua-cinematic-hdr");const auto brighter=emission(optics.SceneInputTexture());
        std::cout<<"Gargantua disc: emissive area "<<old.second<<" -> "<<larger.second<<"; linear flux "<<larger.first<<" -> "<<brighter.first<<"\n";
        if(larger.second<old.second*1.3 || brighter.first<larger.first*1.6){std::cerr<<"Gargantua disc did not become larger and brighter\n";fail();}
        size_t clipped=0;for(size_t p=0;p<bright.size();p+=3)if(bright[p]>250 && bright[p+1]>250 && bright[p+2]>250)++clipped;
        if(clipped>bright.size()/3*.01){std::cerr<<"HDR erased the disc's highlight detail\n";fail();}
        blackHole.SetHotFlowDiagnostic(true);sceneCacheValid=false;capture("gargantua-disc-transmission");
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint tw,th;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&tw);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&th);
        std::vector<float> trans(static_cast<size_t>(tw)*th*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,trans.data());
        size_t translucent=0;
        for(size_t p=0;p<trans.size();p+=4)if(trans[p]>.02f && trans[p]<.98f
            && std::abs(trans[p]-trans[p+1])<.0001f && std::abs(trans[p]-trans[p+2])<.0001f)++translucent;
        std::cout<<"Thin disk partially transmitting pixels="<<translucent<<"\n";
        if(translucent<300){std::cerr<<"Accretion disk is an opaque cutout\n";fail();}
        blackHole.SetHotFlowDiagnostic(false);sceneCacheValid=false;
        KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);const auto pure=capture("gargantua-cinematic-auto");
        glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint pw,ph;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&pw);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&ph);
        std::vector<float> diskPixels(static_cast<size_t>(pw)*ph*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,diskPixels.data());
        std::vector<int> diskDisplay;
        if(static_cast<size_t>(pw)*ph*3==pure.size())for(size_t p=0;p<diskPixels.size();p+=4){
            if(diskPixels[p+3]>.9 && std::max({diskPixels[p],diskPixels[p+1],diskPixels[p+2]})>1){const auto q=p/4*3;diskDisplay.push_back(std::max({pure[q],pure[q+1],pure[q+2]}));}
        }
        if(!diskDisplay.empty()){
            std::sort(diskDisplay.begin(),diskDisplay.end());const int upperMid=diskDisplay[diskDisplay.size()*3/4];
            std::cout<<"Gargantua Pure Exposure disk upper quartile="<<upperMid<<" / 255\n";
            if(upperMid<145){std::cerr<<"Pure Exposure hid the broad emitting disk\n";fail();}
        }
        KeyCallback(window,1200,0,GLFW_PRESS,0);blackHole.SetRayBudget(160);
        adaptiveBlackHoleQuality=true;blackHoleResolution=.5f;sceneCacheValid=false;
        capture("gargantua-hdr-travel-preview");
        if(renderedBlackHoleScale!=.5f)fail();
        glfwSetTime(lastBlackHoleCameraChange+.4);capture("gargantua-hdr-paused-native-clouds");
        if(renderedBlackHoleScale!=1.f){std::cerr<<"Paused accretion clouds did not refine to native resolution\n";fail();}
        glfwSetTime(glfwGetTime()+.4);float dt=.016f;Update(dt);
        if(!idleFrame){std::cerr<<"Refined black hole failed to reuse its paused frame\n";fail();}
        adaptiveBlackHoleQuality=false;blackHoleResolution=1;
        // Resolve a small disk natively, and verify camera adaptation after
        // turning away without resetting exposure history or simulation time.
        for(double distance:{650.0,5000.0,Astronomy::auPerLightYear}){
            const auto axis=glm::normalize(glm::dvec3(.2,.25,1));
            cameraPos=axis*distance;cameraFront=glm::vec3(-axis);cameraUp={0,1,0};
            fieldOfView=distance>20000?1.f:45.f;blackHole.SetRayBudget(160);
            KeyCallback(window,1200,0,GLFW_PRESS,0);sceneCacheValid=false;
            const std::string label="gargantua-distant-"+std::to_string(int(distance));
            const auto hdr=capture((label+"-hdr").c_str());
            glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            std::vector<float> raw(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,raw.data());
            const auto percentile=[&](const auto& display){
                std::vector<int> signals;
                if(display.size()==static_cast<size_t>(w)*h*3)for(size_t p=0;p<raw.size();p+=4)
                    if(raw[p+3]>2.9f && std::max({raw[p],raw[p+1],raw[p+2]})>.5f){const auto q=p/4*3;signals.push_back(std::max({display[q],display[q+1],display[q+2]}));}
                if(signals.empty())return 0;std::sort(signals.begin(),signals.end());return signals[signals.size()*3/4];
            };
            const int hdrSignal=percentile(hdr);
            KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);sceneCacheValid=false;
            const auto automatic=capture((label+"-auto").c_str());const int autoSignal=percentile(automatic);
            const auto exposure=[&](){glActiveTexture(GL_TEXTURE2);std::array<float,4> state{};glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,state.data());glActiveTexture(GL_TEXTURE0);return state;};
            const auto facing=exposure();
            cameraFront=glm::vec3(axis);sceneCacheValid=false;
            const auto firstAway=capture((label+"-away-first").c_str());float dt=.25f;
            for(int frame=0;frame<24;++frame)Update(dt);
            const auto adaptedAway=capture((label+"-away-adapted").c_str());const auto away=exposure();
            double firstLight=0,adaptedLight=0;for(auto c:firstAway)firstLight+=c;for(auto c:adaptedAway)adaptedLight+=c;
            std::cout<<label<<": HDR P75="<<hdrSignal<<" Auto P75="<<autoSignal<<"; EV facing="<<facing[0]<<" away="<<away[0]<<" target="<<away[1]<<"\n";
            if(hdrSignal<140 || autoSignal<200 || away[0]<facing[0]+.5f || std::abs(away[0]-away[1])>.1f
                || adaptedLight<=firstLight){std::cerr<<"Distant disk grading or look-away adaptation failed\n";fail();}
        }
        KeyCallback(window,1200,0,GLFW_PRESS,0);
    };
    if(check==RenderCheck::Exposure){
        StartSolarSystem();scenePanel.SetVisible(false);ResizeInterface();
        simulationPlaying=false;trajectories=false;lensFlareStrength=0;exposureEv=0;
        KeyCallback(window,1000+LensCalibration::hubbleProfile,0,GLFW_PRESS,0);
        KeyCallback(window,1201,0,GLFW_PRESS,0);
        const auto finder=capture("hubble-wide-finder-solar-system");
        if(finder.empty() || std::abs(CameraMagnification()-1)>.01f)fail();
        KeyCallback(window,1020,0,GLFW_PRESS,0);
        const auto aimAtSaturn=[&](glm::dvec3 offset,glm::dvec3 up,double distance){
            offset=glm::normalize(offset);
            starSystem.camera=starSystem.Position(5,simulationTime)+offset*distance;
            cameraFront=glm::vec3(-offset);cameraUp=glm::vec3(up);
            SyncCameraAngles();sceneCacheValid=false;
        };
        aimAtSaturn(-starSystem.Position(5,simulationTime),{0,1,0},2.6);
        const auto saturnPixels=capture("hubble-wfc3-saturn-fixed-exposure");
        int saturnWidth,saturnHeight;glfwGetFramebufferSize(window,&saturnWidth,&saturnHeight);
        int skyPixels=0,blackPixels=0;
        for(int y=0;y<saturnHeight;y+=4)for(int x=0;x<saturnWidth;x+=4){
            if((x>=saturnWidth/18 && x<saturnWidth-saturnWidth/18) ||
               (y>=saturnHeight/18 && y<saturnHeight-saturnHeight/18))continue;
            const auto index=(static_cast<size_t>(y)*saturnWidth+x)*3;
            ++skyPixels;
            blackPixels+=std::max({saturnPixels[index],saturnPixels[index+1],saturnPixels[index+2]})==0;
        }
        const auto diskCenter=(static_cast<size_t>(saturnHeight/2+saturnHeight/20)*saturnWidth+saturnWidth/2)*3;
        std::cout<<"Hubble Saturn black sky samples: "<<blackPixels<<" / "<<skyPixels
            <<"; cloud brightness="<<int(saturnPixels[diskCenter])<<"\n";
        if(blackPixels<skyPixels*.99 || saturnPixels[diskCenter]<130)fail();
        starSystem.SelectPlanet(5);
        EnterSelectedSystem(false);
        const double ringExtent=SaturnRings::outerRadiusKm*1000/Astronomy::metresPerAu;
        const double angularRadius=std::asin(glm::clamp(ringExtent/
            glm::length(starSystem.camera-starSystem.Position(5,simulationTime)),0.0,1.0));
        if(angularRadius>=glm::radians(fieldOfView*.5) || visionProfile!=LensCalibration::hubbleProfile)fail();
        capture("saturn-hubble-go-to");
        starSystem.SelectPlanet(-1);

        KeyCallback(window,1000+LensCalibration::webbProfile,0,GLFW_PRESS,0);
        if(visionProfile!=LensCalibration::webbProfile || std::abs(CameraMagnification()-1.)>.01 ||
           optics.UsesAutoExposure(visionProfile,false))fail();
        KeyCallback(window,1021,0,GLFW_PRESS,0);
        const float webbWidth=glm::degrees(2.f*std::atan(std::tan(glm::radians(fieldOfView*.5f))*std::max(1.f,lensAspect)))*3600.f;
        std::cout<<"Webb NIRCam calibrated module width="<<webbWidth<<" arcseconds\n";
        if(std::abs(webbWidth-132.f)>.01f)fail();
        aimAtSaturn(-starSystem.Position(5,simulationTime),{0,1,0},3.3);
        capture("saturn-webb-nircam-framing");
        KeyCallback(window,1020,0,GLFW_PRESS,0);

        // View Saturn's northern hemisphere from above the ring plane during
        // the season of Cassini's natural-color polar portrait.
        simulationTime=5030*Astronomy::secondsPerDay;
        const auto solarDirection=glm::normalize(-starSystem.Position(5,simulationTime));
        const auto pole=SaturnRings::Orientation(simulationTime)[1];
        const auto crossSun=glm::normalize(glm::cross(pole,solarDirection));
        aimAtSaturn(pole*.88+crossSun*.47,pole,2.8);
        capture("saturn-cassini-north-pole");
        aimAtSaturn(-solarDirection-pole*.10,pole,2.6);
        capture("saturn-cassini-backlit-rings");
        for(int hemisphere:{1,-1}){
            simulationTime=hemisphere>0?0:5030*Astronomy::secondsPerDay;
            const auto axis=SaturnRings::Orientation(simulationTime)[1];
            const auto sunlight=glm::normalize(-starSystem.Position(5,simulationTime));
            aimAtSaturn(-sunlight+axis*(.65*hemisphere),axis,2.6);
            const std::string label=hemisphere>0?"saturn-north-aurora":"saturn-south-aurora";
            starSystem.SetAuroraMode(AuroraMode::Off);sceneCacheValid=false;
            const auto without=capture((label+"-off").c_str());
            starSystem.SetAuroraMode(AuroraMode::Full);sceneCacheValid=false;
            const auto with=capture(label.c_str());
            size_t colored=0;
            for(size_t i=0;i<with.size();i+=3)
                if(with[i]>without[i]+3 && with[i+2]>without[i+2]+3 && with[i+1]<=without[i+1]+3)++colored;
            std::cout<<label<<" illuminated pixels="<<colored<<"\n";
            if(colored<12)fail();
        }
        KeyCallback(window,1000,0,GLFW_PRESS,0);
        if(visionProfile!=0 || fieldOfView!=45.f || !optics.UsesAutoExposure(visionProfile,false))fail();
        simulationTime=0;
        const auto center=starSystem.Position(5,simulationTime);
        const auto day=glm::normalize(-center);
        const auto axis=SaturnRings::Orientation(simulationTime)[1];
        const auto sunTangent=glm::normalize(glm::cross(day,axis));
        const auto above=glm::normalize(day+sunTangent*.22);
        const double unitHeight=GiantAtmosphere::kmPerAu*
            glm::length(GiantAtmosphere::EllipsoidCoordinates(GiantAtmosphere::saturn,above,axis));
        const auto atHeight=[&](double km){
            return above*((SaturnRings::equatorialRadiusKm+km)/unitHeight);
        };
        const auto approach=atHeight(9000);
        const auto limited=GiantAtmosphere::LimitFlight(GiantAtmosphere::saturn,approach,-above*.5,axis,1.0/60.0);
        const auto entry=GiantAtmosphere::AltitudeKm(GiantAtmosphere::saturn,approach+limited,axis);
        const auto firstDeck=atHeight(.1);
        const auto descent=GiantAtmosphere::LimitFlight(GiantAtmosphere::saturn,firstDeck,-above*.5,axis,1.0/60.0);
        const auto belowReference=GiantAtmosphere::AltitudeKm(GiantAtmosphere::saturn,firstDeck+descent,axis);
        const auto ascent=GiantAtmosphere::LimitFlight(GiantAtmosphere::saturn,firstDeck,above*.5,axis,1.0/60.0);
        if(entry<3500 || entry>=3600 || belowReference>=0 || belowReference<-.4 ||
           GiantAtmosphere::AltitudeKm(GiantAtmosphere::saturn,firstDeck+ascent,axis)<=.1)fail();

        ApplyVisionProfile(0);
        fieldOfView=65;
        optics.SetAutoExposure(false);
        const auto horizon=glm::normalize(glm::cross(above,axis));
        cameraFront=glm::vec3(glm::normalize(horizon-above*.20));
        cameraUp=glm::vec3(above);
        SyncCameraAngles();
        const auto deckCapture=[&](const char* label,double altitude){
            starSystem.camera=center+atHeight(altitude);
            sceneCacheValid=false;
            const auto pixels=capture(label,false,{},true);
            double mean=0,meanSquare=0;
            for(size_t i=0;i<pixels.size();i+=3){
                const double y=.2126*pixels[i]+.7152*pixels[i+1]+.0722*pixels[i+2];
                mean+=y;meanSquare+=y*y;
            }
            mean/=pixels.size()/3;meanSquare/=pixels.size()/3;
            const double contrast=std::sqrt(std::max(0.0,meanSquare-mean*mean));
            std::cout<<label<<" at "<<altitude<<" km: mean="<<mean<<"; contrast="<<contrast<<"\n";
            return std::pair{mean,contrast};
        };
        const auto aboveClouds=deckCapture("saturn-descent-cloud-tops",155);
        const auto ammonia=deckCapture("saturn-descent-ammonia",5);
        const auto gap=deckCapture("saturn-descent-between-decks",-48);
        const auto middle=deckCapture("saturn-descent-hydrosulfide",-97);
        const auto water=deckCapture("saturn-descent-water-clouds",-194);
        const auto deep=deckCapture("saturn-descent-deep-atmosphere",-420);
        if(aboveClouds.second<5 || ammonia.second<3 || gap.first<8 || middle.second<2 ||
           water.first<=deep.first+3 || deep.first>45 || ammonia.first<=middle.first+8)fail();
        for(int index:{4,6,7}){
            const auto& giant=*GiantAtmosphere::SolarProfile(true,index);
            const auto giantCenter=starSystem.Position(index,simulationTime);
            const auto pole=starSystem.WeatherFrame(index,simulationTime)[1];
            const auto daySide=glm::normalize(-giantCenter);
            const auto tangent=glm::normalize(glm::cross(daySide,pole));
            const auto radial=glm::normalize(daySide+tangent*.22);
            const auto scaled=GiantAtmosphere::EllipsoidCoordinates(giant,radial,pole);
            const auto positionAtAltitude=[&](double altitude){
                return radial*((giant.equatorialKm+altitude)/(glm::length(scaled)*GiantAtmosphere::kmPerAu));
            };
            const auto start=positionAtAltitude(9000);
            const auto step=GiantAtmosphere::LimitFlight(giant,start,-radial*.5,pole,1.0/60.0);
            const auto entryAltitude=GiantAtmosphere::AltitudeKm(giant,start+step,pole);
            const auto startAbove=positionAtAltitude(.05);
            const auto crossHorizon=GiantAtmosphere::LimitFlight(giant,startAbove,-radial*.5,pole,1.0/60.0);
            if(entryAltitude<3500*giant.depthScale || entryAltitude>=3600*giant.depthScale ||
                GiantAtmosphere::AltitudeKm(giant,startAbove+crossHorizon,pole)>=0)fail();
            cameraFront=glm::vec3(glm::normalize(glm::cross(radial,pole)-radial*.20));
            cameraUp=glm::vec3(radial);
            SyncCameraAngles();
            const std::string bodyName=index==4?"jupiter":index==6?"uranus":"neptune";
            const auto sample=[&](const char* deck,double altitude){
                starSystem.camera=giantCenter+positionAtAltitude(altitude*giant.depthScale);
                sceneCacheValid=false;
                const auto pixels=capture((bodyName+deck).c_str(),false,{},true);
                double total=0;
                for(const auto value:pixels)total+=value;
                return total/pixels.size();
            };
            const auto top=sample("-cloud-descent-upper",5);
            const auto mid=sample("-cloud-descent-middle",-97);
            const auto deep=sample("-cloud-descent-deep",-420);
            std::cout<<bodyName<<" cloud luminance upper="<<top<<" middle="<<mid<<" deep="<<deep<<"\n";
            if(top<=mid+5 || mid<=deep+2 || deep>45)fail();
        }
        const auto marsCenter=starSystem.Position(3,simulationTime);
        const auto marsRotation=starSystem.WeatherFrame(3,simulationTime);
        const auto marsDirection=[](double latitude,double longitude){
            latitude=glm::radians(latitude);
            longitude=glm::radians(longitude);
            return glm::dvec3(std::cos(latitude)*std::cos(longitude),std::sin(latitude),-std::cos(latitude)*std::sin(longitude));
        };
        const auto olympus=marsDirection(18.65,226.2),hellas=marsDirection(-42.4,70.5);
        const auto summit=PlanetTerrain::MarsElevationMetres(olympus),basin=PlanetTerrain::MarsElevationMetres(hellas);
        std::cout<<"MOLA Olympus Mons "<<summit<<" m, Hellas "<<basin<<" m\n";
        const double marsRadius=3389500.0/Astronomy::metresPerAu;
        if(summit<19000 || summit>22000 || basin>-5000 || basin<-8000)fail();
        const int previousSelection=starSystem.Selected();
        starSystem.camera=marsCenter+marsRotation*olympus*(marsRadius*1.03);
        starSystem.SelectPlanet(3);
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        const double landingMetres=(glm::length(starSystem.camera-marsCenter)-marsRadius)*Astronomy::metresPerAu;
        if(!starSystem.IsLanded() || std::abs(landingMetres-summit-Astronomy::observerClearanceAu*Astronomy::metresPerAu)>1.0)fail();
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        starSystem.SelectPlanet(previousSelection);
        const auto marsDay=glm::normalize(-marsCenter),marsPole=marsRotation[1];
        const auto orbit=glm::normalize(marsDay+glm::normalize(glm::cross(marsDay,marsPole))*.55);
        cameraFront=glm::vec3(-orbit);
        cameraUp=glm::vec3(glm::normalize(marsPole-orbit*glm::dot(marsPole,orbit)));
        SyncCameraAngles();
        starSystem.camera=marsCenter+orbit*marsRadius*2.6;
        sceneCacheValid=false;
        capture("mars-viking-mola-orbit",false,{},true);
        const auto surface=glm::normalize(glm::cross(marsPole,marsDay)+marsDay*.17);
        const double terrain=PlanetTerrain::MarsElevationMetres(glm::transpose(marsRotation)*surface);
        starSystem.camera=marsCenter+surface*(marsRadius+(terrain+6.0)/Astronomy::metresPerAu);
        const auto traverse=glm::normalize(marsDay-surface*glm::dot(marsDay,surface));
        cameraFront=glm::vec3(glm::normalize(traverse+glm::cross(surface,traverse)*1.7-surface*.20));
        cameraUp=glm::vec3(surface);
        SyncCameraAngles();
        sceneCacheValid=false;
        capture("mars-dust-and-relief-surface",false,{},true);

        cameraFront=glm::vec3(glm::normalize(horizon-above*.20));
        cameraUp=glm::vec3(above);
        SyncCameraAngles();
        starSystem.camera=center+atHeight(5);
        float cloudTestFrame=1.f/60;
        sceneCacheValid=false;Update(cloudTestFrame);glFinish();
        const auto cloudBenchmark=std::chrono::steady_clock::now();
        for(int frame=0;frame<4;++frame){sceneCacheValid=false;Update(cloudTestFrame);glFinish();}
        std::cout<<"Saturn descent GPU + frame submission: "
            <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-cloudBenchmark).count()/4<<" ms/frame\n";
        optics.SetAutoExposure(true);
        CameraOptics instrument;
        if(!instrument.Initialize())return false;
        const auto instrumentSignal=[&](int profile,bool hdr,bool bright,float ev){
            constexpr int size=128;
            glViewport(0,0,size,size);
            instrument.BeginFrame();
            glClearColor(.019f,.019f,.019f,0);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            if(bright){
                glEnable(GL_SCISSOR_TEST);glScissor(0,0,48,size);
                glClearColor(900.f,900.f,900.f,3.f);
                glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
            }
            instrument.SetBlackHoleHint(bright?glm::vec3(.16f,.50f,.25f):glm::vec3(-1,-1,0));
            instrument.SetStellarHint(bright?glm::vec3(.16f,.50f,.1f):glm::vec3(-1,-1,0));
            instrument.Render(profile,CameraOptics::FieldOfView(profile,1),ev,hdr,0,false,.25f);
            const auto read=[&](){
                std::array<unsigned char,4> pixel{};
                glReadBuffer(GL_BACK);
                glReadPixels(64,64,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel.data());
                return pixel[0];
            };
            const auto first=read();
            for(int i=0;i<8;++i)
                instrument.Render(profile,CameraOptics::FieldOfView(profile,1),ev,hdr,0,true,.25f);
            if(first!=read())fail();
            return first;
        };
        const auto toLinear=[](unsigned char value){
            const double encoded=value/255.;
            return encoded<.04045?encoded/12.92:std::pow((encoded+.055)/1.055,2.4);
        };
        for(int profile=2;profile<LensCalibration::profileCount;++profile){
            const auto dark=instrumentSignal(profile,false,false,0);
            const auto bright=instrumentSignal(profile,false,true,0);
            const auto longExposure=instrumentSignal(profile,false,true,1);
            const auto hdrDark=instrumentSignal(profile,true,false,0);
            const auto hdrBright=instrumentSignal(profile,true,true,0);
            const auto ratio=toLinear(longExposure)/std::max(1e-8,toLinear(dark));
            if(!dark || dark!=bright || hdrDark!=hdrBright || std::abs(ratio-2)>.16)fail();
            std::cout<<CameraOptics::Name(profile)<<" fixed exposure: dim/bright context "
                <<int(dark)<<'/'<<int(bright)<<"; +1 EV linear signal ratio "<<ratio<<"\n";
        }
        constexpr int diffractionSize=256;
        glViewport(0,0,diffractionSize,diffractionSize);
        instrument.BeginFrame();
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);glScissor(127,127,2,2);
        glClearColor(18,16,13,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
        instrument.SetStellarHint({.5f,.5f,.002f});
        instrument.SetSystemSources({},-1);
        instrument.Render(LensCalibration::webbProfile,CameraOptics::FieldOfView(LensCalibration::webbProfile,1),0,false,1);
        glReadBuffer(GL_BACK);
        const auto diffractionAt=[](int x,int y){
            std::array<unsigned char,4> pixel{};
            glReadPixels(x,y,1,1,GL_RGB,GL_UNSIGNED_BYTE,pixel.data());
            return int(pixel[0]);
        };
        const int mainSpike=diffractionAt(128,144),horizontalSpike=diffractionAt(144,128),offSpike=diffractionAt(139,139);
        std::cout<<"Webb diffraction main="<<mainSpike<<" horizontal="<<horizontalSpike<<" between="<<offSpike<<"\n";
        if(mainSpike<=horizontalSpike+8 || horizontalSpike<=offSpike+4)fail();
        instrument.Release();glReadBuffer(GL_FRONT);
        StartGargantua();scenePanel.SetVisible(false);ResizeInterface();
        // Keep the ordinary cloud layer and avoid a rain deck covering the disk.
        blackHole.SetWeather(1,0);
        simulationPlaying=false;simulationTime=0;selectedTarget=-1;trajectories=false;
        fieldOfView=65;visionProfile=0;lensFlareStrength=0;exposureEv=0;adaptiveBlackHoleQuality=false;
        const auto centre=BlackHole::PlanetPosition(0),toward=glm::normalize(-centre);
        const auto tangent=glm::normalize(glm::cross(toward,glm::dvec3(0,1,0)));
        // Sweep the grazing views where only part of the lensed arc is above the ocean.
        KeyCallback(window,1200,0,GLFW_PRESS,0);
        const auto checkGrazing=[&](const std::string& suffix,std::initializer_list<int> elevations,bool close=false){
            fieldOfView=close?28.f:65.f;
            const double pitchSlope=close?.17:.23;
            const double yawSlope=close?.02:.13;
            for(int elevation:elevations){
                const double angle=glm::radians(static_cast<double>(elevation));
                const auto up=glm::normalize(toward*std::sin(angle)+tangent*std::cos(angle));
                const auto forward=glm::normalize(toward-up*glm::dot(up,toward));
                const auto right=glm::cross(forward,up);
                cameraPos=centre+up*(blackHole.PlanetSurfaceRadius(glm::vec3(up),0)+1.5/Astronomy::metresPerAu);
                cameraFront=glm::vec3(glm::normalize(forward+up*pitchSlope+right*yawSlope));
                cameraUp=glm::vec3(up);SyncCameraAngles();sceneCacheValid=false;
                const auto name="miller-grazing-horizon-"+std::to_string(elevation)+suffix;
                const auto pixels=capture(name.c_str());
                int width,height;glfwGetFramebufferSize(window,&width,&height);
                const double horizon=.5-pitchSlope/(2*std::tan(glm::radians(fieldOfView*.5f)));
                const size_t waterEnd=static_cast<size_t>(width)*static_cast<int>(height*horizon)*3;
                size_t orangeSky=0,orangeWater=0;
                for(size_t p=0;p<pixels.size();p+=3){
                    if(pixels[p]-pixels[p+1]<=45 || pixels[p+1]-pixels[p+2]<=35)continue;
                    if(p<waterEnd)++orangeWater;else ++orangeSky;
                }
                std::cout<<name<<" strongly orange sky="<<orangeSky<<" water="<<orangeWater<<"\n";
                if(orangeSky>pixels.size()/3/400)fail();
            }
        };
        checkGrazing("",{-14,-10,-6,-3,0});
        checkGrazing("-close",{-6,0},true);
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::HardwareRaysAvailable()){
            const auto passes=NativeDX12::RayPassCount();
            NativeDX12::SetHardwareRays(true);
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
            checkGrazing("-dxr-native",{-10,-6,0});
            checkGrazing("-close-dxr-native",{-6,0},true);
            if(NativeDX12::DlssAvailable()){
                NativeDX12::SetDlssMode(NativeDX12::DlssMode::Balanced);
                checkGrazing("-dxr-balanced",{-10,-6,0});
                checkGrazing("-close-dxr-balanced",{-6,0},true);
            }
            if(NativeDX12::RayPassCount()<=passes)fail();
            NativeDX12::SetHardwareRays(false);
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
        }
#endif
        fieldOfView=65;
        const auto radial=glm::normalize(toward*.02+tangent);
        cameraPos=centre+radial*(blackHole.PlanetSurfaceRadius(glm::vec3(radial),0)+2/Astronomy::metresPerAu);
        cameraFront=glm::vec3(toward);cameraUp=glm::vec3(radial);SyncCameraAngles();
        KeyCallback(window,1200,0,GLFW_PRESS,0);sceneCacheValid=false;
        capture("miller-sea-level-hdr");
        KeyCallback(window,1201,0,GLFW_PRESS,0);
        KeyCallback(window,1203,0,GLFW_PRESS,0);
        const auto manual=capture("miller-sea-level-manual");
        KeyCallback(window,1202,0,GLFW_PRESS,0);
        const auto automatic=capture("miller-sea-level-auto");
        const auto clipped=[](const auto& pixels,double frameFraction=1.0){
            const auto samples=static_cast<size_t>(pixels.size()/3*frameFraction);
            size_t count=0;
            for(size_t i=0;i<samples*3;i+=3)count+=pixels[i]>=254 && pixels[i+1]>=254 && pixels[i+2]>=254;
            return double(count)/samples;
        };
        const auto meter=[](){
            std::array<float,4> state{};
            glActiveTexture(GL_TEXTURE2);
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,state.data());
            glActiveTexture(GL_TEXTURE0);
            return state;
        };
        const auto facing=meter();
        double highlightMean=0;
        std::size_t highlightSamples=0;
        for(size_t i=0;i<manual.size();i+=3)if(manual[i]>=254 && manual[i+1]>=254 && manual[i+2]>=254){
            highlightMean+=.2126*automatic[i]+.7152*automatic[i+1]+.0722*automatic[i+2];
            ++highlightSamples;
        }
        highlightMean/=std::max<std::size_t>(highlightSamples,1);
        std::cout<<"Miller sea-level highlights: manual clipped="<<clipped(manual)
            <<"; auto clipped="<<clipped(automatic)
            <<"; ocean clipped="<<clipped(automatic,.43)<<"; auto EV="<<facing[0]
            <<"; former white areas mean display="<<highlightMean<<"\n";
        // The clearer sky increases metered disk coverage. Keep the recovered
        // area visibly lit and leave headroom below white.
        if(clipped(automatic)>.018 || facing[0]>=0 || highlightSamples<1000 ||
            highlightMean<105 || highlightMean>246)fail();
        cameraFront=glm::vec3(glm::normalize(-toward+radial*glm::dot(toward,radial)));SyncCameraAngles();
        capture("miller-sea-level-auto-away-first");
        float settle=.25f;for(int i=0;i<24;++i)Update(settle);
        const auto away=capture("miller-sea-level-auto-away-adapted");
        const auto settled=meter();
        double displayMean=0;for(auto pixel:away)displayMean+=pixel;
        displayMean/=away.size();
        std::cout<<"Miller sea-level look-away: EV "<<facing[0]<<" -> "<<settled[0]
            <<"; mean display value="<<displayMean<<"\n";
        if(settled[0]<=facing[0]+.3f || std::abs(settled[0]-settled[1])>.10f || displayMean<8)fail();
#ifdef RENDER_ENGINE_DX12
        if(NativeDX12::HardwareRaysAvailable()){
            cameraFront=glm::vec3(toward);SyncCameraAngles();
            const auto rayPasses=NativeDX12::RayPassCount();
            KeyCallback(window,1200,0,GLFW_PRESS,0);
            fieldOfView=85;
            cameraFront=glm::vec3(glm::normalize(toward+radial*.15));SyncCameraAngles();
            sceneCacheValid=false;
            capture("miller-disk-hdr-ssr");
            NativeDX12::SetHardwareRays(true);
            for(const auto mode:{NativeDX12::DlssMode::Off,NativeDX12::DlssMode::Balanced}){
                if(mode==NativeDX12::DlssMode::Balanced && !NativeDX12::DlssAvailable())continue;
                NativeDX12::SetDlssMode(mode);sceneCacheValid=false;
                capture(mode==NativeDX12::DlssMode::Balanced?"miller-disk-hdr-dxr-balanced":"miller-disk-hdr-dxr-native");
            }
            KeyCallback(window,1201,0,GLFW_PRESS,0);
            fieldOfView=65;
            cameraFront=glm::vec3(toward);SyncCameraAngles();
            for(const auto mode:{NativeDX12::DlssMode::Off,NativeDX12::DlssMode::Balanced}){
                if(mode==NativeDX12::DlssMode::Balanced && !NativeDX12::DlssAvailable())continue;
                NativeDX12::SetDlssMode(mode);
                optics.SetAutoExposure(true);sceneCacheValid=false;
                const bool balanced=mode==NativeDX12::DlssMode::Balanced;
                const auto picture=capture(balanced?"miller-sea-level-dxr-balanced":"miller-sea-level-dxr-native");
                const auto rayMeter=meter();
                std::cout<<"Miller sea-level DXR "<<(balanced?"Balanced":"native")
                    <<": auto clipped="<<clipped(picture)<<"; ocean clipped="<<clipped(picture,.43)
                    <<"; auto EV="<<rayMeter[0]<<"\n";
                if(clipped(picture)>.018)fail();
            }
            if(NativeDX12::RayPassCount()<=rayPasses)fail();
            NativeDX12::SetHardwareRays(false);
            NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);
        }
#endif
        blackHole.SetWeather(1,1);
        CameraOptics test;
        if(!test.Initialize())return false;
        constexpr int width=1600,height=900;
        const auto draw=[&](bool hdr,bool disk,bool reuse){
            if(!reuse){
                glViewport(0,0,width,height);
                test.BeginFrame();
                glClearColor(.012f,.016f,.021f,0);
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                glEnable(GL_SCISSOR_TEST);
                glScissor(440,300,720,300);
                glClearColor(2.1f,1.2f,.64f,disk?3.f:0.f);
                glClear(GL_COLOR_BUFFER_BIT);
                glScissor(729,408,142,84);
                glClearColor(18.f,13.f,7.f,disk?3.f:0.f);
                glClear(GL_COLOR_BUFFER_BIT);
                glDisable(GL_SCISSOR_TEST);
            }
            test.SetBlackHoleHint(disk?glm::vec3(.5f,.5f,.42f):glm::vec3(-1,-1,0));
            glViewport(0,0,width,height);
            test.Render(0,45,0,hdr,0,reuse,1.f/60);
        };
        for(bool hdr:{false,true})for(bool disk:{false,true})for(bool reuse:{false,true}){
            draw(hdr,disk,false);
            for(int i=0;i<4;++i)draw(hdr,disk,reuse);
            glFinish();
            std::array<double,3> elapsed;
            for(auto& ms:elapsed){
                const auto start=std::chrono::steady_clock::now();
                for(int i=0;i<16;++i)draw(hdr,disk,reuse);
                glFinish();
                ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/16.0;
            }
            std::sort(elapsed.begin(),elapsed.end());
            std::cout<<"Optics 1600x900 "<<(hdr?"HDR":"Auto")<<' '<<(disk?"disk":"scene")<<' '
                     <<(reuse?"cached":"fresh")<<": "<<elapsed[1]<<" ms/frame\n";
            if(glGetError()!=GL_NO_ERROR)fail();
        }
        test.Release();
        checkGargantua();
        std::cout<<"Exposure checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::Galaxy){checkGalaxy();checkSagittarius();checkGargantua();return success;}
    if(check==RenderCheck::Shoreline){
        checkCoastAndBirds();
        // Measure the same matte surface at two distances in the linear HDR
        // buffer. Display exposure and tone mapping would obscure the ratio.
        CameraOptics lamp;
        if(lamp.Initialize()){
            const unsigned target=compileShaderProgram(R"(#version 330 core
void main(){
    vec2 corner=vec2(float((gl_VertexID << 1) & 2),float(gl_VertexID & 2));
    gl_Position=vec4(corner*2.0-1.0,0,1);
}
)",R"(#version 330 core
uniform float planeDepth;
uniform bool blocker;
out vec4 result;
void main(){
    if(blocker && (gl_FragCoord.x<35.0 || gl_FragCoord.x>=42.0 ||
                   gl_FragCoord.y<33.0 || gl_FragCoord.y>=39.0))discard;
    gl_FragDepth=planeDepth;
    result=vec4(.08,.08,.08,0);
}
)");
            unsigned mesh=0;
            glGenVertexArrays(1,&mesh);
            constexpr int extent=64;
            const auto lens=glm::perspective(glm::radians(70.f),1.f,.01f,2000.f);
            const int edge=static_cast<int>(extent*.5f*(1.f+std::tan(glm::radians(24.f))/std::tan(glm::radians(35.f))));
            const auto measure=[&](float distance,bool enable,bool surface,bool blocker=false,bool adaptive=true,bool ao=false){
                glViewport(0,0,extent,extent);
                lamp.BeginFrame();
                glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
                glClearColor(.08f,.08f,.08f,0);
                glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
                if(surface){
                    const auto point=lens*glm::vec4(0,0,-distance,1);
                    glUseProgram(target);
                    glUniform1f(glGetUniformLocation(target,"planeDepth"),.5f+.5f*point.z/point.w);
                    glUniform1i(glGetUniformLocation(target,"blocker"),false);
                    glBindVertexArray(mesh);
                    glDrawArrays(GL_TRIANGLES,0,3);
                    if(blocker){
                        const auto panel=lens*glm::vec4(0,0,-2,1);
                        glUniform1f(glGetUniformLocation(target,"planeDepth"),.5f+.5f*panel.z/panel.w);
                        glUniform1i(glGetUniformLocation(target,"blocker"),true);
                        glDrawArrays(GL_TRIANGLES,0,3);
                    }
                }
                const CameraOptics::Flashlight beam{{},{},1600,adaptive};
                if(enable)lamp.SetFlashlights({&beam,1},lens,false,0,{0,0,0});
                if(ao)lamp.SetFlashlights({},lens,false,0,{0,0,0},true);
                lamp.Render(0,70,0,true,0);
                std::array<float,extent*extent*4> pixels{};
                glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,lamp.SceneInputTexture());
                glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());
                if(ao)return glm::vec2(pixels[(extent*36+34)*4+1],pixels[(extent*36+48)*4+1]);
                return glm::vec2(pixels[(extent*extent/2+extent/2)*4+1],pixels[(extent*extent/2+edge)*4+1]);
            };
            const auto unlit=measure(2,false,true);
            const auto flatAO=measure(2.09f,false,true,false,true,true);
            const auto contactAO=measure(2.09f,false,true,true,true,true);
            const auto distantAO=measure(4.f,false,true,true,true,true);
            std::cout<<"Screen AO flat="<<flatAO.x<<" near blocker="<<contactAO.x<<" distant blocker="<<distantAO.x<<"\n";
            if(!(contactAO.x<flatAO.x-.001f && std::abs(flatAO.x-unlit.x)<.0002f &&
                 std::abs(distantAO.x-flatAO.x)<.0002f && std::abs(contactAO.y-flatAO.y)<.0002f))fail();
            const auto atTwo=measure(2,true,true)-unlit;
            const auto atFour=measure(4,true,true)-unlit;
            const auto occluded=measure(4,true,true,true)-unlit;
            const float closeWall=(measure(.25f,true,true)-unlit).x;
            const float closeWallStatic=(measure(.25f,true,true,false,false)-unlit).x;
            const float empty=(measure(2,true,false)-unlit).x;
            const float ratio=atTwo.x/std::max(.00001f,atFour.x);
            const float coverage=atFour.y/std::max(.00001f,atFour.x);
            std::cout<<"Flashlight in air: 2 m / 4 m illuminance="<<ratio
                <<"; off-axis/centre at 24 degrees="<<coverage<<"; at 25 cm adaptive/static="<<closeWall<<'/'<<closeWallStatic
                <<"; empty-space light="<<empty
                <<"; blocked/direct light="<<occluded.x/std::max(.00001f,atFour.x)<<'\n';
            if(atFour.x<.01f || ratio<3.65f || ratio>4.15f || coverage<.42f || coverage>.70f ||
                closeWall<=atTwo.x || closeWallStatic>closeWall*.05f ||
                occluded.x>atFour.x*.30f || std::abs(empty)>.001f || glGetError()!=GL_NO_ERROR)fail();
            glDeleteVertexArrays(1,&mesh);glDeleteProgram(target);
        }else fail();
        lamp.Release();
        std::cout<<"Shoreline checks "<<(success?"PASSED":"FAILED")<<"\n";
        return success;
    }
    if(check==RenderCheck::Weather){checkOceanWeather();checkLiquidOptics();checkWeather();checkCoastAndBirds();checkNatureJourney();checkGargantua();return success;}
    // Check many seeds before GPU captures. A range error must become a
    // named failure, not an interactive CRT assertion hidden behind the app.
    try {
        for(int id=10;id<1034;++id){StarSystem survey;survey.Generate(id,"Render-check survey");}
        std::cout<<"Generator preflight: 1024 systems passed\n";
    }catch(const std::exception& error){std::cerr<<"Generator preflight: "<<error.what()<<"\n";fail();return false;}
    // Exercise the legacy model-viewer layout and real import path as well as
    // the simulation scenes. The FBX deliberately has three vertices/one face
    // and a translated node, covering the previous face-count/transform bugs.
    const auto objPath=std::filesystem::path(directory)/"probe.obj";
    {std::ofstream model(objPath);model<<"v -1 -1 0\nv 1 -1 0\nv 0 1 0\nvn 0 0 1\nf 1//1 2//1 3//1\n";}
    if(!dropModel(objPath))return false;
    PropAction(PropPanel::viewer);
    showWireframe=false;capture("model-imported-obj");
    const auto fbxPath=std::filesystem::path(directory)/"probe.fbx";
    {std::ofstream model(fbxPath);model<<R"(; FBX 7.4.0 project file
FBXHeaderExtension: {
 FBXHeaderVersion: 1003
 FBXVersion: 7400
}
Objects: {
 Geometry: 1, "Geometry::Triangle", "Mesh" {
  Vertices: *9 { a: -1,-1,0,1,-1,0,0,1,0 }
  PolygonVertexIndex: *3 { a: 0,1,-3 }
 }
 Model: 2, "Model::Triangle", "Mesh" {
  Version: 232
  Properties70: {
   P: "Lcl Translation", "Lcl Translation", "", "A",2,0,0
  }
 }
}
Connections: {
 C: "OO",1,2
 C: "OO",2,0
}
)";}
    std::vector<float> importedFbx;glm::vec3 importedCenter;
    const auto fbxFile=fbxPath.string();
    if(!ObjectLoader::LoadFBX(fbxFile,importedFbx,importedCenter) || importedFbx.size()!=18 || std::abs(importedCenter.x-2)>1e-4){
        std::cerr<<"FBX import lost geometry or node translation\n";fail();
    }else{
        if(!dropModel(fbxPath))return false;
        PropAction(PropPanel::viewer);
        capture("model-imported-fbx");
    }
    const auto &examples = QuantumStates::Examples();
    for (int index = 0; index < static_cast<int>(examples.size()); ++index)
    {
        const auto &e = examples[index];
        if (e.family == QuantumStates::Family::Hydrogen && e.state == 4)
        {
            StartQuantum(index);
            capture("quantum-hydrogen-3d");
        }
        if (e.family == QuantumStates::Family::Oscillator && e.state == 7)
        {
            StartQuantum(index);
            quantum.Advance(1.2);
            capture("quantum-coherent-3d");
        }
        if (e.family == QuantumStates::Family::Numerical && e.state == 0)
        {
            StartQuantum(index);
            quantum.Advance(3);
            capture("quantum-tunneling-3d");
        }
        if((e.family==QuantumStates::Family::Box && e.state==2)
            || (e.family==QuantumStates::Family::Packet && e.state==1)
            || (e.family==QuantumStates::Family::Spin && e.state==5)
            || (e.family==QuantumStates::Family::Bell && e.state==1)){
            StartQuantum(index);quantum.Advance(.75);
            capture((std::string("quantum-family-")+std::to_string(static_cast<int>(e.family))).c_str());
        }
    }
    StartSolarSystem();
    if(scenePanel.IsBrowserVisible())fail();
    KeyCallback(window, GLFW_KEY_F4, 0, GLFW_PRESS, 0);
    if (!scenePanel.IsBrowserVisible() || scenePanel.IsCurrentSystemBrowser())
        fail();
    SelectCatalogue(20);
    KeyCallback(window, GLFW_KEY_F4, 0, GLFW_PRESS, GLFW_MOD_SHIFT);
    if (!scenePanel.IsCurrentSystemBrowser() || pendingSystemTarget != activeSystemTarget)
        fail();
    KeyCallback(window, GLFW_KEY_F4, 0, GLFW_PRESS, GLFW_MOD_SHIFT);
    KeyCallback(window, GLFW_KEY_F2, 0, GLFW_PRESS, GLFW_MOD_SHIFT);
    if (scenePanel.Width() != 0)
        fail();
    KeyCallback(window, GLFW_KEY_F2, 0, GLFW_PRESS, GLFW_MOD_SHIFT);
    KeyCallback(window, GLFW_KEY_F4, 0, GLFW_PRESS, GLFW_MOD_SHIFT);
    capture("solar-overview");
#ifdef _WIN32
    captureUi("ui-star-browser-and-clock");
    const bool wasPlaying=simulationPlaying;HandleInterfaceCommand(2107,BN_CLICKED);
    if(simulationPlaying==wasPlaying)fail();HandleInterfaceCommand(2107,BN_CLICKED);
#endif
    // A visible background star can be selected from inside another system.
    // This goes through the same screen-coordinate routine as a mouse click.
    visionProfile=0;fieldOfView=45;
    SetMagnitudeLimit(20);
    const int clickedStar=47;
    cameraFront=glm::normalize(glm::vec3(blackHole.ResolveTarget(clickedStar,simulationTime).position-
        systemOriginAu-starSystem.camera));cameraUp={0,1,0};
    int clickW,clickH;glfwGetWindowSize(window,&clickW,&clickH);
    const auto clickCamera=starSystem.camera;const auto clickDirection=cameraFront;
    SelectAtScreen((clickW-scenePanel.Width())*.5,clickH*.5);
    if(pendingSystemTarget!=clickedStar || starSystem.camera!=clickCamera || cameraFront!=clickDirection){
        std::cerr<<"On-screen star selection failed or moved camera\n";fail();
    }
    capture("visible-star-selected-from-solar");
    KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
    if(!flight.active || starSystem.camera!=clickCamera)fail();
    flyUntil();
    if(activeSystemTarget!=clickedStar || starSystem.Host().systemSeed!=Universe::SystemSeed(clickedStar))fail();
    const auto clickedPlanets=starSystem.Planets();capture("visible-star-visited-system");
    StartSolarSystem();SelectCatalogue(clickedStar);KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
    flyUntil();
    if(starSystem.Planets().size()!=clickedPlanets.size() || starSystem.Planets()[0].seed!=clickedPlanets[0].seed)fail();
    StartSolarSystem();
    starSystem.SelectPlanet(2);
    starSystem.GoToSelected(simulationTime, cameraFront, cameraUp);
    capture("solar-earth");
    const auto cloudEarth=starSystem.Position(2,simulationTime),cloudRadial=glm::normalize(-cloudEarth);
    const auto cloudTangent=glm::normalize(glm::cross(cloudRadial,glm::dvec3(0,1,0)));
    trajectories=false;lensFlareStrength=0;
    for(double altitudeKm:{500.0,80.0,5.0}){
        starSystem.camera=cloudEarth+cloudRadial*(Astronomy::earthRadiusAu+altitudeKm*1000/Astronomy::metresPerAu);
        cameraFront=glm::vec3(altitudeKm>100?-cloudRadial:glm::normalize(cloudTangent+cloudRadial*.3));cameraUp=glm::vec3(altitudeKm>100?cloudTangent:cloudRadial);fieldOfView=65;
        starSystem.SetEarthClouds(false);sceneCacheValid=false;const auto clear=capture(("earth-clouds-"+std::to_string(int(altitudeKm))+"km-off").c_str());
        starSystem.SetEarthClouds(true);sceneCacheValid=false;const auto cloudy=capture(("earth-clouds-"+std::to_string(int(altitudeKm))+"km-on").c_str());
        if(altitudeKm==500 && clear==cloudy){std::cerr<<"Earth cloud shell made no visible contribution\n";fail();}
    }
    checkOceanWeather();
    starSystem.SelectPlanet(2);starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);fieldOfView=45;
    const auto moon=std::find_if(starSystem.Planets().begin(),starSystem.Planets().end(),[](const auto& p){return p.name=="Moon";});
    if(moon==starSystem.Planets().end())return false;
    const int moonIndex=static_cast<int>(moon-starSystem.Planets().begin());
    const auto moonCenter=starSystem.Position(moonIndex,simulationTime);
    starSystem.SelectPlanet(moonIndex);
    starSystem.camera=moonCenter+glm::normalize(-moonCenter)*(3*moon->radiusEarth*Astronomy::earthRadiusAu);
    cameraFront=glm::normalize(glm::vec3(moonCenter-starSystem.camera));cameraUp={0,1,0};fieldOfView=45;
    visionProfile=0;lensFlareStrength=0;exposureEv=0;
    const auto lunar=capture("moon-neutral-regolith");
    int moonWidth,moonHeight,moonLogicalW,moonLogicalH;
    glfwGetFramebufferSize(window,&moonWidth,&moonHeight);glfwGetWindowSize(window,&moonLogicalW,&moonLogicalH);
    moonWidth-=scenePanel.Width()*moonWidth/moonLogicalW;
    size_t moonBright=0,moonNeutral=0;
    for(int y=moonHeight*2/5;y<moonHeight*3/5;++y)for(int x=moonWidth*2/5;x<moonWidth*3/5;++x){
        const size_t p=(static_cast<size_t>(y)*moonWidth+x)*3;
        const int r=lunar[p],g=lunar[p+1],b=lunar[p+2];
        if(std::max({r,g,b})>30){++moonBright;if(std::abs(r-g)<4 && std::abs(g-b)<8)++moonNeutral;}
    }
    std::cout<<"Lunar neutral pixels: "<<moonNeutral<<" / "<<moonBright<<"\n";
    if(moonBright<100 || moonNeutral<moonBright*.98){std::cerr<<"Moon received a climate colour palette\n";fail();}
    trajectories=false;
    starSystem.SelectPlanet(5);starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
    const auto saturn=starSystem.Position(5,simulationTime);
    const double saturnRadius=starSystem.Planets()[5].radiusEarth*Astronomy::earthRadiusAu;
    starSystem.camera=saturn+glm::normalize(glm::dvec3(0,.8,1))*(saturnRadius*6);
    cameraFront=glm::normalize(glm::vec3(saturn-starSystem.camera));cameraUp={0,1,0};
    capture("saturn-banded-ice-rings");
    const auto ringFrame=SaturnRings::Orientation(simulationTime);
    starSystem.camera=saturn+ringFrame*glm::dvec3(105000000/Astronomy::metresPerAu,30/Astronomy::metresPerAu,0);
    cameraFront=glm::vec3(ringFrame*glm::dvec3(0,-.06,-1));cameraUp=glm::vec3(ringFrame[1]);fieldOfView=80;
    capture("saturn-ring-particle-proximity");
    starSystem.SelectPlanet(2);starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
    const auto scatteringEarth=starSystem.Position(2,simulationTime),sun=glm::normalize(-scatteringEarth);
    const auto tangent=glm::normalize(glm::cross(sun,glm::dvec3(0,1,0)));
    for(int low=0;low<2;++low){
        const double angle=glm::radians(low?1.0:25.0);
        const auto upright=sun*std::sin(angle)+tangent*std::cos(angle);
        starSystem.camera=scatteringEarth+upright*(Astronomy::earthRadiusAu*3);
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        const auto horizon=glm::normalize(sun-upright*std::sin(angle));
        cameraFront=glm::vec3(horizon*std::cos(glm::radians(8.0))+upright*std::sin(glm::radians(8.0)));
        cameraUp=glm::vec3(upright);fieldOfView=70;
        capture(low?"earth-low-sun-scattering":"earth-day-sun-scattering");
        starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    }
    StartGargantua();
    const auto beforeSelectionPosition=cameraPos;const auto beforeSelectionFront=cameraFront;
    SelectCatalogue(100);
    if(cameraPos!=beforeSelectionPosition || cameraFront!=beforeSelectionFront){std::cerr<<"Single selection moved camera\n";fail();}
    SelectCatalogue(0);
    const auto original = capture("gargantua-lensing");
    const auto cached = capture("gargantua-cached");
    if (!idleFrame || original != cached)
    {
        std::cerr << "Cached frame mismatch\n";
        fail();
    }
    KeyCallback(window,1330,0,GLFW_PRESS,0);
    const auto nonSpinning=capture("gargantua-spin-zero");
    KeyCallback(window,1332,0,GLFW_PRESS,0);
    const auto spinning=capture("gargantua-kerr-spin-08");
    if(nonSpinning==spinning){std::cerr<<"Kerr spin did not alter light propagation\n";fail();}
    const auto cameraBeforeEditor=cameraPos;const auto timeBeforeEditor=simulationTime;
    KeyCallback(window,GLFW_KEY_F5,0,GLFW_PRESS,0);
    if(!objectEditor.Visible() || !objectEditor.Editable())fail();
#ifdef _WIN32
    const auto editor=static_cast<HWND>(objectEditor.NativeHandle());
    if(!editor)return false;
    SetDlgItemTextA(editor,ObjectEditor::SpinValue,"0.650000");
    SendMessageW(editor,WM_COMMAND,MAKEWPARAM(ObjectEditor::Apply,BN_CLICKED),0);
    if(blackHole.Spin()!=.65 || sceneCacheValid)fail();
    const auto editedSpin=capture("object-editor-spin-065");
    if(editedSpin==spinning)fail();
    for(const char* invalid:{"1.0","nan","infinity","0.4junk",""}){
        SetDlgItemTextA(editor,ObjectEditor::SpinValue,invalid);
        SendMessageW(editor,WM_COMMAND,MAKEWPARAM(ObjectEditor::Apply,BN_CLICKED),0);
        if(blackHole.Spin()!=.65)fail();
    }
    SendDlgItemMessageW(editor,ObjectEditor::SpinSlider,TBM_SETPOS,TRUE,-5000);
    SendMessageW(editor,WM_HSCROLL,TB_THUMBTRACK,reinterpret_cast<LPARAM>(GetDlgItem(editor,ObjectEditor::SpinSlider)));
    if(blackHole.Spin()!=-.5)fail();
    capture("object-editor-reverse-spin");
    KeyCallback(window,1331,0,GLFW_PRESS,0);
    char editorValue[40];GetDlgItemTextA(editor,ObjectEditor::SpinValue,editorValue,40);
    if(std::string(editorValue)!="0.500000")fail();
    SelectCatalogue(10);
    if(objectEditor.Editable() || IsWindowEnabled(GetDlgItem(editor,ObjectEditor::SpinSlider)))fail();
    SendMessageW(editor,WM_COMMAND,MAKEWPARAM(ObjectEditor::Reset,BN_CLICKED),0);
    if(blackHole.Spin()!=.5)fail();
    SelectCatalogue(0);
    SendMessageW(editor,WM_COMMAND,MAKEWPARAM(ObjectEditor::Reset,BN_CLICKED),0);
    if(blackHole.Spin()!=.8)fail();
#endif
    KeyCallback(window,GLFW_KEY_F5,0,GLFW_PRESS,0);
    if(objectEditor.Visible() || cameraPos!=cameraBeforeEditor || simulationTime!=timeBeforeEditor)fail();
    const auto displayBrightness=[](const auto& pixels){double sum=0;for(auto value:pixels)sum+=value;return sum;};
    lensFlareStrength=0;exposureEv=0;KeyCallback(window,1200,0,GLFW_PRESS,0);
    KeyCallback(window,1205,0,GLFW_PRESS,0);const auto hdrDiskOff=capture("black-hole-hdr-unassisted");
    KeyCallback(window,1204,0,GLFW_PRESS,0);const auto hdrDiskOn=capture("black-hole-hdr-visible");
    if(hdrDiskOn==hdrDiskOff){std::cerr<<"HDR disk detail response made no contribution\n";fail();}
    KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);
    KeyCallback(window,1205,0,GLFW_PRESS,0);const auto pureDiskOff=capture("black-hole-auto-unassisted");
    KeyCallback(window,1204,0,GLFW_PRESS,0);const auto pureDiskOn=capture("black-hole-auto-visible");
    std::cout<<"Black hole display sums HDR "<<displayBrightness(hdrDiskOff)<<" -> "<<displayBrightness(hdrDiskOn)
        <<"; Auto "<<displayBrightness(pureDiskOff)<<" -> "<<displayBrightness(pureDiskOn)<<"\n";
    // Compare faint background directly. A brighter Auto disk may legitimately
    // make the total image sum exceed HDR without changing its background.
    int backgroundW,backgroundH,logicalW,logicalH;glfwGetFramebufferSize(window,&backgroundW,&backgroundH);
    glfwGetWindowSize(window,&logicalW,&logicalH);backgroundW-=scenePanel.Width()*backgroundW/logicalW;
    size_t cornerLight=0;int backgroundChange=0;
    for(int corner=0;corner<4;++corner)for(int y=4;y<20;++y)for(int x=4;x<20;++x){
        const int px=corner%2?backgroundW-1-x:x,py=corner/2?backgroundH-1-y:y;
        const auto p=(static_cast<size_t>(py)*backgroundW+px)*3;
        for(int c=0;c<3;++c){cornerLight+=hdrDiskOn[p+c];backgroundChange=std::max(backgroundChange,std::abs(int(hdrDiskOn[p+c])-int(hdrDiskOff[p+c])));}
    }
    if(!cornerLight || backgroundChange>1){std::cerr<<"HDR disk response changed faint background light\n";fail();}
    KeyCallback(window,1200,0,GLFW_PRESS,0);lensFlareStrength=.45f;
    cameraPos={0,0,650};cameraFront={0,0,-1};cameraUp={0,1,0};fieldOfView=4;
    capture("gargantua-visible-from-mann-distance");
    ResetView();
    KeyCallback(window, 701, 0, GLFW_PRESS, 0);
    capture("miller-orbit");
    ToggleLanding();
    fieldOfView = 80;
    capture("miller-surface");
    checkLandingPlayback("miller-landing-playback",false,0);
    // Grazing, near-ground view: both the bright lensed disk and its reflected
    // direction fit on screen. SSR must affect the ocean, never the sky.
    const auto reflectionCenter=BlackHole::PlanetPosition(simulationTime);
    const auto radialOut=glm::normalize(reflectionCenter);
    const auto sideways=glm::normalize(glm::cross(radialOut,glm::dvec3(0,1,0)));
    const auto surfaceUp=glm::normalize(sideways-radialOut*.045);
    cameraPos=reflectionCenter+surfaceUp*(blackHole.PlanetSurfaceRadius(glm::vec3(surfaceUp),simulationTime,0)+2.0/Astronomy::metresPerAu);
    cameraFront=glm::normalize(glm::vec3(-radialOut-surfaceUp*.10));cameraUp=glm::vec3(surfaceUp);
    landed=false;followPlanet=followSelected=followSpacecraft=false;selectedTarget=-1;
    fieldOfView=90;visionProfile=0;lensFlareStrength=0;
    blackHole.SetOceanReflectionsEnabled(false);sceneCacheValid=false;
    const auto oceanUnreflected=capture("miller-water-reflections-off");
    blackHole.SetOceanReflectionsEnabled(true);sceneCacheValid=false;
    const auto oceanReflected=capture("miller-water-reflections-on");
    size_t reflectionPixels=0,replacedSpecular=0;
    for(size_t p=0;p<oceanReflected.size();p+=3)if(std::abs(int(oceanReflected[p])-int(oceanUnreflected[p]))
        +std::abs(int(oceanReflected[p+1])-int(oceanUnreflected[p+1]))+std::abs(int(oceanReflected[p+2])-int(oceanUnreflected[p+2]))>3)++reflectionPixels;
    std::cout<<"Miller reflection pixels="<<reflectionPixels<<"\n";
    if(reflectionPixels<20)fail();
    for(size_t p=0;p<oceanReflected.size();p+=3){
        const int before=int(oceanUnreflected[p])+oceanUnreflected[p+1]+oceanUnreflected[p+2];
        const int after=int(oceanReflected[p])+oceanReflected[p+1]+oceanReflected[p+2];
        if(after+20<before)++replacedSpecular;
    }
    std::cout<<"Miller fallback specular pixels replaced="<<replacedSpecular<<"\n";
    if(replacedSpecular<20)fail();
    // Air-only comparisons below keep the reflection contribution fixed.
    blackHole.SetOceanReflectionsEnabled(false);
    // Foreground air must only affect rays intersecting its own shell, even
    // when the accretion disk is directly behind the planet. Disable camera
    // optics here so this tests atmospheric/lensing composition in scene RGB.
    followPlanet=false;followSpacecraft=false;followSelected=false;
    trajectories=false;selectedTarget=-1;lensFlareStrength=0;visionProfile=0;exposureEv=0;
    const auto millerCenter=BlackHole::PlanetPosition(simulationTime);
    const auto millerOutward=glm::normalize(millerCenter);
    const auto millerUp=glm::normalize(glm::cross(millerOutward,glm::dvec3(0,1,0)));
    const auto millerSide=glm::normalize(glm::cross(millerOutward,millerUp));
    fieldOfView=65;
    for(double radii:{3.0,1.029,1.031,1.000001}){
        const auto offset=glm::normalize(millerOutward*(radii>2?.94:.35)+millerSide*(radii>2?.35:.94));
        cameraPos=millerCenter+offset*(Astronomy::millerRadiusAu*radii);
        const auto toPlanet=-offset;
        const auto skyTangent=glm::normalize(-millerOutward-toPlanet*glm::dot(-millerOutward,toPlanet));
        cameraFront=glm::vec3(radii>2?toPlanet:glm::normalize(toPlanet*.2+skyTangent*.98));
        cameraUp=glm::vec3(radii>2?millerUp:glm::normalize(offset-glm::dvec3(cameraFront)*glm::dot(offset,glm::dvec3(cameraFront))));
        const auto label=std::string("miller-atmosphere-")+std::to_string(radii);
        blackHole.SetAtmospheresEnabled(false);sceneCacheValid=false;
        capture((label+"-off").c_str());
        GLint width=0,height=0;glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
        std::vector<float> noAir(static_cast<size_t>(width)*height*4);
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,noAir.data());
        blackHole.SetAtmospheresEnabled(true);sceneCacheValid=false;
        capture((label+"-on").c_str());
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());std::vector<float> air(noAir.size());
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,air.data());
        const double aspect=static_cast<double>(width)/height,tangent=std::tan(glm::radians(static_cast<double>(fieldOfView))*.5);
        const auto right=glm::normalize(glm::cross(glm::dvec3(cameraFront),glm::dvec3(cameraUp)));
        const auto up=glm::normalize(glm::cross(right,glm::dvec3(cameraFront)));
        const auto origin=cameraPos-millerCenter;
        // Include the finite auroral layer and four pixels of linear reconstruction.
        const double auroraTop=std::min(350000.0/Astronomy::metresPerAu,Astronomy::millerRadiusAu*.09);
        const double shellRadius=std::max(Astronomy::millerRadiusAu*1.025,Astronomy::millerRadiusAu+auroraTop)+glm::length(origin)*tangent*8/height;
        size_t leaked=0,affected=0,nonfinite=0;
        for(int y=0;y<height;++y)for(int x=0;x<width;++x){
            const auto direction=glm::normalize(glm::dvec3(cameraFront)+right*((2*(x+.5)/width-1)*tangent*aspect)+up*((2*(y+.5)/height-1)*tangent));
            const double along=glm::dot(origin,direction);
            const bool intersects=glm::length(origin)<shellRadius || (along<0 && glm::dot(origin,origin)-along*along<shellRadius*shellRadius);
            const size_t pixel=(static_cast<size_t>(y)*width+x)*4;
            bool changed=false;
            for(int c=0;c<3;++c){
                if(!std::isfinite(air[pixel+c])){fail();++nonfinite;}
                if(std::abs(air[pixel+c]-noAir[pixel+c])>.00001f)changed=true;
            }
            if(changed){++affected;if(!intersects)++leaked;}
        }
        std::cout<<label<<" texture="<<width<<"x"<<height<<" affected="<<affected<<"; air outside shell="<<leaked<<"; nonfinite="<<nonfinite<<"\n";
        if(leaked>0 || affected<100){std::cerr<<"Miller atmosphere escaped its foreground shell\n";fail();}
    }
    blackHole.SetOceanReflectionsEnabled(true);
    StartSolarSystem();
    starSystem.SelectPlanet(-1);
    starSystem.GoToSelected(simulationTime, cameraFront, cameraUp);
    starSystem.camera = glm::dvec3(0, 0, 2);
    cameraFront={0,0,-1};cameraUp={0,1,0};
    trajectories=false;
    exposureEv = 4;
    ApplyVisionProfile(2);
    capture("camera-flare");
    // Isolate actual plasma outside the photosphere from the camera's optical flare.
    lensFlareStrength=0;
    exposureEv=-2;
    ApplyVisionProfile(0);
    fieldOfView=45;
    starSystem.camera={0,0,3.5*Astronomy::solarRadiusAu};
    KeyCallback(window,1321,0,GLFW_PRESS,0);
    KeyCallback(window,1322,0,GLFW_PRESS,0);
    const auto active=capture("solar-prominences");
    const auto paused=capture("solar-prominences-paused");
    if(active!=paused || !idleFrame) {
        std::cerr<<"Stellar activity changed while paused\n";
        fail();
    }
    KeyCallback(window,1320,0,GLFW_PRESS,0);
    const auto disabled=capture("solar-prominences-disabled");
    size_t exteriorPlasma=0;
    for(size_t i=0;i<active.size();i+=3)
        if(int(active[i])>int(disabled[i])+20 || int(active[i+1])>int(disabled[i+1])+20
            || int(active[i+2])>int(disabled[i+2])+20)++exteriorPlasma;
    std::cout<<"Exterior plasma pixels: "<<exteriorPlasma<<"\n";
    if(exteriorPlasma<100)fail();
    KeyCallback(window,1321,0,GLFW_PRESS,0);
    simulationTime+=180;
    if(active==capture("solar-prominences-evolved"))fail();
    StartGargantua();
    const auto companion=blackHole.ResolveTarget(4,simulationTime);
    cameraPos=companion.position+glm::dvec3(0,0,companion.radius*3.5);
    cameraFront={0,0,-1};cameraUp={0,1,0};
    selectedTarget=4;
    capture("gargantua-stellar-prominences");
    StartSolarSystem();
    starSystem.SelectPlanet(-1);
    starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
    trajectories=false;
    exposureEv=0;
    lensFlareStrength=0;
    starSystem.camera={0,0,3.5*Astronomy::solarRadiusAu};
    cameraFront={0,0,-1};cameraUp={0,1,0};
    ApplyVisionProfile(2);fieldOfView=45;
    KeyCallback(window,1325,0,GLFW_PRESS,0);
    const auto natural=capture("solar-natural-color");
    KeyCallback(window,1324,0,GLFW_PRESS,0);
    const auto warm=capture("solar-warm-color");
    if(natural==warm)fail();
    // Keep angular size, view direction and exposure fixed across lens comparisons.
    starSystem.camera={0,0,.25};
    cameraFront=glm::normalize(glm::vec3(.18,.06,-1));
    std::vector<std::vector<unsigned char>> profileDifferences;
    for(int lens=1;lens<=6;++lens) {
        ApplyVisionProfile(lens);fieldOfView=45;
        lensFlareStrength=0;
        const auto off=capture(("lens-"+std::to_string(lens)+"-off").c_str());
        lensFlareStrength=.45f;
        const auto on=capture(("lens-"+std::to_string(lens)+"-on").c_str());
        size_t changed=0;
        size_t darkened=0;
        std::vector<unsigned char> difference(on.size());
        for(size_t i=0;i<on.size();++i) {
            if(int(on[i])+1<int(off[i]))++darkened;
            difference[i]=static_cast<unsigned char>(std::max(0,int(on[i])-int(off[i])));
            if(difference[i]>8)++changed;
        }
        std::cout<<"Lens "<<lens<<" flare channels changed: "<<changed<<"\n";
        if(changed<100 || darkened>0)fail();
        for(const auto& other:profileDifferences)if(difference==other)fail();
        profileDifferences.push_back(std::move(difference));
    }
    // A fully occulted Sun must not leave a synthetic flare on top of the foreground planet.
    const auto earth=starSystem.Position(2,simulationTime);
    const auto outward=glm::normalize(earth);
    starSystem.camera=earth+outward*(3*Astronomy::earthRadiusAu);
    cameraFront=glm::vec3(-outward);cameraUp={0,1,0};
    ApplyVisionProfile(2);fieldOfView=45;
    lensFlareStrength=0;
    const auto occultedOff=capture("solar-occulted-flare-off");
    lensFlareStrength=.45f;
    const auto occultedOn=capture("solar-occulted-flare-on");
    glActiveTexture(GL_TEXTURE1);std::array<float,64> occultedSources;
    glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,occultedSources.data());glActiveTexture(GL_TEXTURE0);
    for(int source=0;source<8;++source)
        if(occultedSources[source*8+2]>0 && glm::length(glm::vec2(occultedSources[source*8]-.5f,occultedSources[source*8+1]-.5f))<.005f){
            std::cerr<<"Occluded Sun produced lens flare\n";fail();
        }
    // Reference-like framing: bright source above the optical center.
    starSystem.camera={0,0,.8};
    cameraFront=glm::normalize(glm::vec3(0,-.15,-1));cameraUp={0,1,0};
    ApplyVisionProfile(2);fieldOfView=45;
    optics.SetReferenceGlare(false);
    const auto referenceOff=capture("reference-glare-off");
    optics.SetReferenceGlare(true);
    const auto referenceOn=capture("reference-glare-on");
    if(referenceOff==referenceOn)fail();
    // A genuine line-of-sight eclipse: Moon covers the photosphere while the
    // separate corona remains outside its silhouette. No scripted animation.
    KeyCallback(window,1200,0,GLFW_PRESS,0);lensFlareStrength=0;exposureEv=0;
    const auto eclipseMoon=starSystem.Position(13,simulationTime);
    const double lunarRadius=starSystem.Planets()[13].radiusEarth*Astronomy::earthRadiusAu;
    const auto eclipseRay=glm::normalize(eclipseMoon);
    const double lunarDistance=lunarRadius*glm::length(eclipseMoon)/(Astronomy::solarRadiusAu*1.03-lunarRadius);
    starSystem.camera=eclipseMoon+eclipseRay*lunarDistance;cameraFront=glm::vec3(-eclipseRay);cameraUp={0,1,0};fieldOfView=3;
    starSystem.SetStellarActivity(false);starSystem.SetStellarCorona(false);sceneCacheValid=false;
    const auto eclipseOff=capture("solar-eclipse-corona-off");
    const auto centerRadiance=[&](){glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);std::vector<float> pixels(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,pixels.data());const auto p=(static_cast<size_t>(h/2)*w+w/2)*4;return glm::vec3(pixels[p],pixels[p+1],pixels[p+2]);};
    const auto coveredOff=centerRadiance();
    starSystem.SetStellarCorona(true);sceneCacheValid=false;const auto eclipseOn=capture("solar-eclipse-corona-on");
    if(eclipseOff==eclipseOn || glm::length(centerRadiance()-coveredOff)>.00001f){std::cerr<<"Corona missing or leaking through the lunar silhouette\n";fail();}
    starSystem.SetStellarActivity(true);ApplyVisionProfile(0);starSystem.camera={0,0,.8};cameraFront=glm::normalize(glm::vec3(0,-.15,-1));cameraUp={0,1,0};fieldOfView=45;
    SetMagnitudeLimit(7);lensFlareStrength=.45f;
    // Camera adaptation continues independently of paused scene dynamics.
    KeyCallback(window,1201,0,GLFW_PRESS,0);
    KeyCallback(window,1202,0,GLFW_PRESS,0);
    exposureEv=0;
    const auto autoStar=capture("pure-auto-star");
    exposureEv=2;
    if(autoStar==capture("pure-auto-positive-bias"))fail();
    exposureEv=0;
    cameraFront={0,0,1};
    // Looking away from a star before adaptation may correctly be almost
    // black now that distant points no longer have a brightness floor.
    const auto darkFirst=capture("pure-auto-dark-first",false,{},true);
    float adaptationStep=.1f;
    for(int frame=0;frame<80;++frame)Update(adaptationStep);
    const auto darkAdapted=capture("pure-auto-dark-adapted");
    unsigned long long darkBefore=0,darkAfter=0;
    for(size_t i=0;i<darkFirst.size();++i){darkBefore+=darkFirst[i];darkAfter+=darkAdapted[i];}
    if(darkAfter<=darkBefore){std::cerr<<"Exposure did not brighten after turning away from the star\n";fail();}
    cameraFront=glm::normalize(glm::vec3(0,-.15,-1));
    const auto brightFirst=capture("pure-auto-bright-first");
    for(int frame=0;frame<30;++frame)Update(adaptationStep);
    const auto brightAdapted=capture("pure-auto-bright-adapted");
    if(!idleFrame || brightFirst==brightAdapted)fail();
    KeyCallback(window,1203,0,GLFW_PRESS,0);
    if(autoStar==capture("pure-manual-star"))fail();
    // Glare controls must not affect the free camera's metered exposure.
    KeyCallback(window,1201,0,GLFW_PRESS,0);
    exposureEv=0;
    const auto meterState=[](){
        GLint active;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glActiveTexture(GL_TEXTURE2);
        std::array<float,4> state;
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,state.data());
        glActiveTexture(active);return state;
    };
    optics.SetAutoExposure(true);optics.SetReferenceGlare(false);lensFlareStrength=0;
    const auto cleanFrame=capture("exposure-independent-glare-off");
    const auto glareOffState=meterState();
    optics.SetAutoExposure(true);optics.SetReferenceGlare(true);lensFlareStrength=1;
    const auto glareFrame=capture("exposure-independent-glare-on");
    const auto glareOnState=meterState();
    for(size_t i=0;i<cleanFrame.size();++i)
        if(int(glareFrame[i])+1<int(cleanFrame[i])){fail();std::cerr<<"Glare darkened the scene\n";break;}
    if(glareOffState[0]!=glareOnState[0] || glareOffState[1]!=glareOnState[1]){
        std::cerr<<"Optical glare affected metered exposure\n";fail();
    }
    float minPanEv=glareOffState[1],maxPanEv=glareOffState[1];
    for(int side:{-1,1}){
        cameraFront=glm::normalize(glm::vec3(side*.18f,-.15,-1));
        optics.SetAutoExposure(true);
        capture(side<0?"exposure-pan-left":"exposure-pan-right");
        const auto state=meterState();
        minPanEv=std::min(minPanEv,state[1]);maxPanEv=std::max(maxPanEv,state[1]);
    }
    std::cout<<"Glare-independent EV: "<<glareOffState[0]<<", "<<glareOnState[0]
             <<"; pan span="<<maxPanEv-minPanEv<<"\n";
    if(maxPanEv-minPanEv>.2f)fail();
    KeyCallback(window,1200,0,GLFW_PRESS,0);
    // A resolved, erupting star must contribute one centered optical source.
    StartSolarSystem();starSystem.SelectPlanet(-1);
    starSystem.camera={0,0,3.5*Astronomy::solarRadiusAu};
    cameraFront={0,0,-1};cameraUp={0,1,0};
    ApplyVisionProfile(2);fieldOfView=45;exposureEv=0;lensFlareStrength=1;trajectories=false;
    KeyCallback(window,1321,0,GLFW_PRESS,0);KeyCallback(window,1322,0,GLFW_PRESS,0);
    const auto readSources=[](){
        GLint active;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);glActiveTexture(GL_TEXTURE1);
        std::array<float,64> sources;
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,sources.data());
        glActiveTexture(active);return sources;
    };
    for(int activity=1;activity>=0;--activity){
        KeyCallback(window,activity?1321:1320,0,GLFW_PRESS,0);
        capture(activity?"erupting-star-one-glare-center":"quiet-star-one-glare-center");
        const auto sources=readSources();int count=0,hostCenters=0;
        for(int source=0;source<8;++source)if(sources[source*8+2]>0){
            ++count;
            const glm::vec2 offset(sources[source*8]-.5f,sources[source*8+1]-.5f);
            if(glm::length(offset)<1e-5f)++hostCenters;
            else {
                const float hostRadius=.5f/(3.5f*std::tan(glm::radians(22.5f)));
                GLint sourceViewport[4];glGetIntegerv(GL_VIEWPORT,sourceViewport);
                const float aspect=static_cast<float>(sourceViewport[2])/sourceViewport[3];
                if(glm::length(offset*glm::vec2(aspect,1))<hostRadius*1.9f+.004f)fail();
            }
        }
        std::cout<<"Stellar activity "<<activity<<" optical sources="<<count<<"; host centers="<<hostCenters<<"\n";
        if(hostCenters!=1)fail();
    }
    KeyCallback(window,1321,0,GLFW_PRESS,0);
    // Crossing the asteroid belt and the sphere/point LOD boundary must never
    // transfer ownership to a distant catalogue highlight.
    StartSolarSystem();trajectories=true;fieldOfView=45;ApplyVisionProfile(2);lensFlareStrength=1;
    for(double distance:{2.5,5.0,50.0,starSystem.DetailRadiusAu()*.99,starSystem.DetailRadiusAu()*1.01,10000.0}){
        starSystem.camera={0,0,distance};cameraFront={0,0,-1};cameraUp={0,1,0};sceneCacheValid=false;
        capture(("solar-system-flare-"+std::to_string(static_cast<int>(distance))+"-au").c_str());
        const auto sources=readSources();int count=0;
        for(int i=0;i<8;++i)if(sources[i*8+2]>0){++count;if(glm::length(glm::vec2(sources[i*8]-.5f,sources[i*8+1]-.5f))>1e-5f)fail();}
        std::cout<<"Solar flare at "<<distance<<" AU: "<<count<<" local optical sources\n";
        if(count!=1)fail();
    }
    cameraFront=glm::normalize(glm::vec3(.2,.05,-1));sceneCacheValid=false;capture("solar-off-axis-owned-flare");
    {const auto sources=readSources();int count=0;for(int i=0;i<8;++i)if(sources[i*8+2]>0)++count;if(count!=1 || std::abs(sources[0]-.5f)<.03f)fail();}
    cameraFront=glm::normalize(glm::vec3(2,0,-1));sceneCacheValid=false;capture("solar-offscreen-no-distant-flare");
    {const auto sources=readSources();for(int i=0;i<8;++i)if(sources[i*8+2]>0)fail();}
    StartSolarSystem();const auto nextHost=blackHole.ResolveTarget(10,simulationTime);
    starSystem.camera=nextHost.position+glm::dvec3(0,0,50);cameraFront={0,0,-1};cameraUp={0,1,0};sceneCacheValid=false;
    capture("nearest-system-flare-independent-of-selection");
    {const auto sources=readSources();int count=0;for(int i=0;i<8;++i)if(sources[i*8+2]>0){++count;if(glm::length(glm::vec2(sources[i*8]-.5f,sources[i*8+1]-.5f))>1e-5f)fail();}if(count!=1)fail();}
    // Isolated eligibility test: identical bright pixels with alpha zero are
    // visible plasma, whereas alpha one is a potential optical emitter.
    CameraOptics sourceProbe;
    if(!sourceProbe.Initialize())return false;
    Atmosphere maskAtmosphere;
    if(!maskAtmosphere.Initialize())return false;
    GLint oldViewport[4];GLfloat oldClear[4];
    glGetIntegerv(GL_VIEWPORT,oldViewport);glGetFloatv(GL_COLOR_CLEAR_VALUE,oldClear);
    for(int eligible=0;eligible<=1;++eligible){
        glViewport(0,0,128,128);sourceProbe.BeginFrame();
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);glScissor(56,56,16,16);
        glClearColor(12,3,1,static_cast<float>(eligible));glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        maskAtmosphere.Render(glm::perspective(glm::radians(45.f),1.f,.1f,100.f),
            glm::vec3(0),glm::vec3(0,0,-4),1,false,glm::vec3(0,10,0));
        sourceProbe.Render(2,45,0,true,1,false,0);
        const auto sources=readSources();int count=0;
        for(int source=0;source<8;++source)if(sources[source*8+2]>0)++count;
        std::cout<<"Optical eligibility "<<eligible<<" source count="<<count<<"\n";
        if((eligible==0 && count!=0) || (eligible==1 && count==0) || glGetError()!=GL_NO_ERROR)fail();
    }
    GLint readBuffer;glGetIntegerv(GL_READ_BUFFER,&readBuffer);
    int brightnessSignals[2]={};
    for(int level=0;level<2;++level){
        const float radiance=level==0?2.f:8.f;
        glViewport(0,0,128,128);sourceProbe.BeginFrame();
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);glScissor(56,56,16,16);
        glClearColor(radiance,radiance*.4f,radiance*.1f,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
        sourceProbe.Render(2,45,0,true,1,false,0);
        unsigned char sample[4]={};glReadBuffer(GL_BACK);glReadPixels(14,64,1,1,GL_RGB,GL_UNSIGNED_BYTE,sample);
        brightnessSignals[level]=int(sample[0])+sample[1]+sample[2];
    }
    glReadBuffer(readBuffer);
    std::cout<<"Glare brightness response: "<<brightnessSignals[0]<<" -> "<<brightnessSignals[1]<<"\n";
    if(brightnessSignals[1]<=brightnessSignals[0])fail();
    // Independent synthetic scene: a bright emitter, a dim distant background
    // and finite non-emissive geometry must receive three distinct treatments.
    const auto exposureScene=compileShaderProgram(R"(#version 330 core
out vec2 uv;void main(){vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));uv=p;gl_Position=vec4(p*2.0-1.0,0,1);})",
R"(#version 330 core
in vec2 uv;out vec4 color;uniform float brightness;
void main(){color=vec4(.01,.01,.01,0);gl_FragDepth=.999999;
if(uv.x<.30 && uv.y>.35 && uv.y<.65){color=vec4(.2,.16,.1,0);gl_FragDepth=.5;}
if(length(uv-vec2(.75,.75))<.08){color=vec4(vec3(brightness),uv.x<.75?1.0:0.0);gl_FragDepth=.999;}})");
    unsigned int exposureVao;glGenVertexArrays(1,&exposureVao);
    std::array<std::array<unsigned char,3>,2> planetSignals{};
    for(int bright=0;bright<2;++bright){
        sourceProbe.SetAutoExposure(true);sourceProbe.SetStellarHint({.75f,.75f,.08f});
        glViewport(0,0,128,128);sourceProbe.BeginFrame();glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glEnable(GL_DEPTH_TEST);
        glUseProgram(exposureScene);glUniform1f(glGetUniformLocation(exposureScene,"brightness"),bright?32000.f:8000.f);
        glBindVertexArray(exposureVao);glDrawArrays(GL_TRIANGLES,0,3);
        sourceProbe.Render(0,45,0,false,0,false,0);
        unsigned char sky[3]={},emitter[3]={};glReadBuffer(GL_BACK);
        glReadPixels(10,10,1,1,GL_RGB,GL_UNSIGNED_BYTE,sky);
        glReadPixels(20,64,1,1,GL_RGB,GL_UNSIGNED_BYTE,planetSignals[bright].data());
        glReadPixels(96,96,1,1,GL_RGB,GL_UNSIGNED_BYTE,emitter);
        std::cout<<"Auto exposure probe: sky="<<int(sky[0])<<" planet="<<int(planetSignals[bright][0])<<" emitter="<<int(emitter[0])<<"\n";
        if(sky[0]>3 || planetSignals[bright][0]<80 || emitter[0]<130 || emitter[0]>245)fail();
    }
    if(planetSignals[0]!=planetSignals[1]){std::cerr<<"Bright emitter hid local planet geometry\n";fail();}
    sourceProbe.Render(0,45,0,true,0,true,0);
    unsigned char exposedSurface[3]={},plasmaCoveredSurface[3]={};
    glReadPixels(91,96,1,1,GL_RGB,GL_UNSIGNED_BYTE,exposedSurface);
    glReadPixels(100,96,1,1,GL_RGB,GL_UNSIGNED_BYTE,plasmaCoveredSurface);
    std::cout<<"HDR photosphere with optical mask cleared: "<<int(exposedSurface[0])<<" -> "<<int(plasmaCoveredSurface[0])<<"\n";
    if(std::abs(int(exposedSurface[0])-int(plasmaCoveredSurface[0]))>5)fail();
    glDeleteVertexArrays(1,&exposureVao);glDeleteProgram(exposureScene);glReadBuffer(readBuffer);
    // Two local stars in the same old extraction tile must retain two centres,
    // despite a much brighter unrelated background emitter elsewhere.
    std::array<glm::vec4,8> binaryHints{};
    binaryHints[0]={.15f,.25f,.01f,1};binaryHints[1]={.23f,.25f,.01f,1};
    for(int mode=0;mode<3;++mode){
        sourceProbe.SetSystemSources(binaryHints,mode==2?0:2);
        glViewport(0,0,128,128);sourceProbe.BeginFrame();glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);
        for(int i=0;i<2;++i){glScissor(int(binaryHints[i].x*128),31,2,2);glClearColor(i==0?8.f:4.f,2,1,mode==1 && i==0?0.f:1.f);glClear(GL_COLOR_BUFFER_BIT);}
        glScissor(98,98,8,8);glClearColor(60,40,20,1);glClear(GL_COLOR_BUFFER_BIT);glDisable(GL_SCISSOR_TEST);
        sourceProbe.Render(2,45,0,true,1,false,0);
        const auto sources=readSources();int count=0;
        for(int i=0;i<8;++i)if(sources[i*8+2]>0){++count;if(i>1 || glm::length(glm::vec2(sources[i*8],sources[i*8+1])-glm::vec2(binaryHints[i]))>1e-5f)fail();}
        std::cout<<"Scoped binary mode "<<mode<<": "<<count<<" centres\n";
        if(count!=(mode==0?2:mode==1?1:0))fail();
    }
    glUseProgram(0);sourceProbe.Release();maskAtmosphere.Release();glActiveTexture(GL_TEXTURE0);
    glViewport(oldViewport[0],oldViewport[1],oldViewport[2],oldViewport[3]);
    glClearColor(oldClear[0],oldClear[1],oldClear[2],oldClear[3]);
    // Cool stellar photospheres remain emissive after a landed planet has used
    // the shared draw program's terrain uniforms and local high-detail mesh.
    StartSolarSystem();SelectCatalogue(6);EnterSelectedSystem(false);
    starSystem.SelectPlanet(-1);starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
    starSystem.camera={0,0,3.5*starSystem.Host().radiusSolar*Astronomy::solarRadiusAu};
    cameraFront={0,0,-1};cameraUp={0,1,0};fieldOfView=45;visionProfile=0;lensFlareStrength=0;exposureEv=0;
    const auto stellarCamera=starSystem.camera;
    const auto starBefore=capture("cool-star-emissive-before-landing");
    starSystem.SelectPlanet(0);starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
    starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    capture("generated-planet-surface-lod");
    starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
    starSystem.SelectPlanet(-1);starSystem.camera=stellarCamera;
    cameraFront={0,0,-1};cameraUp={0,1,0};
    const auto starAfter=capture("cool-star-emissive-after-landing");
    if(starBefore!=starAfter){std::cerr<<"Planet state contaminated stellar rendering\n";fail();}
    size_t brightStellarPixels=0;
    for(size_t i=0;i<starAfter.size();i+=3)if(starAfter[i]>160)++brightStellarPixels;
    if(brightStellarPixels<1000){std::cerr<<"Cool star lacks emissive radiance\n";fail();}
    StartSolarSystem();
    const auto galaxyTarget=blackHole.ResolveTarget(1610,simulationTime);
    const glm::dvec3 arrivalOffset(0,0,galaxyTarget.radius*5.0);
    starSystem.camera=galaxyTarget.position+arrivalOffset;
    cameraFront={0,0,-1};cameraUp={0,1,0};
    const auto arrivalTime=simulationTime;
    const auto firstGalaxyImage=capture("camera-proximity-galaxy-star");
    if(activeSystemTarget!=1610 || starSystem.Host().id!=1610)fail();
    const auto firstPlanetSeed=starSystem.Planets()[0].seed;
    starSystem.camera={0,0,starSystem.DetailRadiusAu()*100};
    const auto beforeFarSolves=starSystem.PositionEvaluations();
    simulationPlaying=true;
    capture("distant-star-gpu-only-tier");
    simulationPlaying=false;
    const auto farSolves=starSystem.PositionEvaluations()-beforeFarSolves;
    std::cout<<"Inactive-system orbital evaluations="<<farSolves<<"\n";
    if(farSolves!=0)fail();
    SelectCatalogue(-2);EnterSelectedSystem(false);
    simulationTime=arrivalTime;
    starSystem.camera=galaxyTarget.position+arrivalOffset;
    cameraFront={0,0,-1};cameraUp={0,1,0};
    const auto revisitedGalaxyImage=capture("camera-proximity-same-star-revisit");
    if(activeSystemTarget!=1610 || starSystem.Planets()[0].seed!=firstPlanetSeed)fail();
    if(firstGalaxyImage!=revisitedGalaxyImage){std::cerr<<"Galaxy revisit changed the same seeded view\n";fail();}
    StartGargantua();
    for(int planet=1;planet<=2;++planet){
        const auto target=blackHole.ResolveTarget(planet+1,simulationTime);
        selectedTarget=planet+1;
        const auto radial=glm::normalize(-target.position);
        cameraPos=target.position+radial*(static_cast<double>(target.radius)*5.0);
        cameraFront=glm::vec3(-radial);cameraUp={0,1,0};
        ToggleLanding();fieldOfView=80;
        capture(planet==1?"mann-ice-surface-lod":"edmunds-rock-surface-lod");
        ToggleLanding();
    }
    StartGargantua();
    trajectories=false;selectedTarget=-1;visionProfile=0;lensFlareStrength=0;exposureEv=0;fieldOfView=100;
    const double infallRs=BlackHole::HorizonRadius();observerSpin=blackHole.Spin();
    kerrObserver=KerrSpacetime::MakeStationaryObserver({infallRs*3,.1,.05},infallRs,observerSpin);
    kerrObserverValid=true;observerGravity=false;horizonReached=true;
    const double outerHorizon=KerrSpacetime::Horizon(infallRs,observerSpin);
    std::vector<unsigned char> beforeHorizon;
    const double acrossHorizon=500000/Astronomy::metresPerAu/outerHorizon;
    const double outside=1+acrossHorizon,inside=1-acrossHorizon;
    for(double fraction:{1.02,outside,inside,.98,.85}){
        const double targetRadius=outerHorizon*fraction;
        for(int step=0;step<100000;++step){
            const double remaining=KerrSpacetime::Radius(kerrObserver.state.position,infallRs,observerSpin)-targetRadius;
            if(remaining<=0)break;
            // Keep the comparison on the two sides of the horizon and
            // inside the 1,000 km gap before the tesseract can appear.
            const double interval=std::clamp(remaining/Astronomy::lightSpeedAu*.25,1e-6,.1);
            KerrSpacetime::AdvanceObserver(kerrObserver,infallRs,observerSpin,interval,Astronomy::lightSpeedAu);
        }
        cameraPos=InterstellarWorlds::Orientation()*kerrObserver.state.position;
        observer.position=cameraPos;
        observer.velocity=InterstellarWorlds::Orientation()*KerrSpacetime::ObserverCoordinateVelocity(kerrObserver,infallRs,observerSpin)*Astronomy::lightSpeedAu;
        cameraFront=glm::normalize(glm::vec3(cameraPos));cameraUp=glm::vec3(InterstellarWorlds::Orientation()*glm::dvec3(0,0,1));
        sceneCacheValid=false;
        const auto view=capture((std::string("kerr-infall-horizon-")+std::to_string(fraction)).c_str());
        if(fraction==outside)beforeHorizon=view;
        if(fraction==inside){
            double change=0;for(size_t i=0;i<view.size();++i)change+=std::abs(int(view[i])-int(beforeHorizon[i]));change/=view.size();
            std::cout<<"Horizon-crossing mean display change: "<<change<<" / 255\n";
            if(change>12){std::cerr<<"Horizon crossing introduced a display discontinuity\n";fail();}
        }
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
        GLint w,h;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
        std::vector<float> hdr(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,hdr.data());glBindTexture(GL_TEXTURE_2D,0);
        for(float value:hdr)if(!std::isfinite(value)){std::cerr<<"Nonfinite interior-observer radiance\n";fail();break;}
    }
    kerrObserverValid=false;horizonReached=false;
    // The actual H control advances a physical observer while world playback
    // is paused, without manufacturing an infinite outside-time jump.
    cameraPos=InterstellarWorlds::Orientation()*glm::dvec3(infallRs*3,.1,.05);
    const int previousRate=timeRateIndex;timeRateIndex=3;const double pausedWorld=simulationTime,oldLocal=localTime;
    KeyCallback(window,GLFW_KEY_H,0,GLFW_PRESS,0);
    for(int frame=0;frame<200 && !horizonReached;++frame)UpdateObserver(simulationTime,.05f);
    if(!horizonReached || simulationTime!=pausedWorld || localTime<=oldLocal || !std::isfinite(cameraClockRate)){
        std::cerr<<"Physical H camera did not cross the horizon with paused world time\n";fail();
    }
    observerGravity=false;kerrObserverValid=false;horizonReached=false;pendingObserverProper=0;timeRateIndex=previousRate;
    StartGargantua();
    KeyCallback(window,702,0,GLFW_PRESS,0);
    capture("mann-spacecraft-departure");
    simulationTime=111*Astronomy::secondsPerDay;
    capture("gargantua-spacecraft-periapsis");
    cameraPos=blackHole.SpacecraftPosition()+glm::normalize(blackHole.SpacecraftPosition())*(500/Astronomy::metresPerAu);
    lastSpacecraftPosition=blackHole.SpacecraftPosition();cameraUp={0,1,0};
    cameraFront=glm::normalize(glm::vec3(blackHole.ObservedSpacecraftPosition(cameraPos,simulationTime)-cameraPos));
    const auto nearKerrShip=capture("endurance-close-kerr");
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,blackHole.LensingSourceDepthTexture());
    GLint shipWidth,shipHeight;
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&shipWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&shipHeight);
    std::vector<float> shipDepth(static_cast<size_t>(shipWidth)*shipHeight);
    glGetTexImage(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT,GL_FLOAT,shipDepth.data());
    glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
    std::vector<float> shipKerrHdr(shipDepth.size()*4);
    glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,shipKerrHdr.data());
    KeyCallback(window,1330,0,GLFW_PRESS,0);
    const auto nearStaticShip=capture("endurance-close-schwarzschild");
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneTexture());
    GLint hdrWidth,hdrHeight;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&hdrWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&hdrHeight);
    std::vector<float> shipHdr(static_cast<size_t>(hdrWidth)*hdrHeight*4);
    glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,shipHdr.data());glBindTexture(GL_TEXTURE_2D,0);
    size_t solidShipPixels=0;
    if(hdrWidth!=shipWidth || hdrHeight!=shipHeight)fail();
    else for(size_t pixel=0;pixel<shipDepth.size();++pixel){
        const double metres=(std::exp2(shipDepth[pixel]*std::log2(1.0+20000.0*1e12))-1.0)/1e12*Astronomy::metresPerAu;
        if(metres<1000000){
            ++solidShipPixels;
            for(int c=0;c<3;++c)if(std::abs(shipKerrHdr[pixel*4+c]-shipHdr[pixel*4+c])>.00001f)fail();
        }
    }
    std::cout<<"Depth-identified foreground ship pixels stable across spin: "<<solidShipPixels<<"\n";
    if(solidShipPixels<100)fail();
    for(float value:shipHdr)if(!std::isfinite(value)){std::cerr<<"Nonfinite ship HDR radiance\n";fail();break;}
    KeyCallback(window,1332,0,GLFW_PRESS,0);
    simulationTime=180*Astronomy::secondsPerDay;
    capture("gargantua-spacecraft-escape");
    if(blackHole.SpacecraftEnergy()<=0 || !blackHole.RangersDetached())fail();
    SetVehicleView(1);capture("endurance-interior");
    const auto cabinUp=cameraUp;
    KeyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(followSelected || followSpacecraft || cameraUp!=cabinUp)fail();
    KeyCallback(window,GLFW_KEY_L,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    capture("endurance-interior-looking-at-planet");
    if(glm::dot(cameraUp,glm::vec3(lastCabinRotation[1]))<.99999f)fail();
    SetVehicleView(2);capture("ranger-1-detached-interior");
    SetVehicleView(3);capture("ranger-2-detached-interior");
    SetVehicleView(0);
    StartSolarSystem();starSystem.SelectPlanet(2);
    KeyCallback(window,GLFW_KEY_F,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(!starSystem.IsFollowing())fail();
    capture("compact-position-follow-notification",true);
    fieldOfView=22.5;
    const auto beforeZoom=capture("zoom-readout-base");
    ShowZoomToast(true);
    if(speedToastUntil-glfwGetTime()>1.01 || speedToastUntil-glfwGetTime()<.8)fail();
    const auto duringZoom=capture("compact-zoom-readout",true);
    speedToastUntil=glfwGetTime()-1;
    const auto expiredZoom=capture("zoom-readout-expired",true);
    if(beforeZoom==duringZoom || beforeZoom!=expiredZoom){std::cerr<<"Zoom toast did not appear/disappear independently\n";fail();}
    fieldOfView=45;
    KeyCallback(window,GLFW_KEY_R,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(!starSystem.IsRotationFollowing())fail();
    KeyCallback(window,GLFW_KEY_L,0,GLFW_PRESS,GLFW_MOD_SHIFT);
    if(glm::dot(cameraFront,glm::normalize(glm::vec3(starSystem.Position(2,simulationTime)-starSystem.camera)))<.99f)fail();
    int originalWidth,originalHeight;glfwGetWindowSize(window,&originalWidth,&originalHeight);
    glfwSetWindowSize(window,997,733);sceneCacheValid=false;capture("window-resize-odd-small");
    glfwSetWindowSize(window,1235,811);sceneCacheValid=false;capture("window-resize-odd-medium");
    glfwSetWindowSize(window,originalWidth,originalHeight);sceneCacheValid=false;capture("window-resize-restored");
#ifdef RENDER_ENGINE_DX12
    // Exercise actual NGX evaluations, convergence caching, invalidation and
    // resource retirement. Unsupported hardware keeps the native path.
    StartGargantua();trajectories=false;
    NativeDX12::SetDlssMode(NativeDX12::DlssMode::Quality);
    const auto dlssBefore=NativeDX12::DlssEvaluationCount();
    capture("dlss-quality-first-frame");
    if(NativeDX12::DlssEvaluationCount()>dlssBefore){
        for(int frame=0;frame<32;++frame){float dt=.016f;Update(dt);}
        const auto settledCount=NativeDX12::DlssEvaluationCount();
        capture("dlss-quality-converged");
        if(!idleFrame || NativeDX12::DlssEvaluationCount()!=settledCount)fail();
        const auto verifyOpticalMask=[&](const CameraOptics& camera,bool requireExcluded){
        GLint inputW,inputH,outputW,outputH;
        const auto readOpticalMask=[&](unsigned texture,GLint& w,GLint& h){
            glBindTexture(GL_TEXTURE_2D,texture);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
            std::vector<float> image(static_cast<size_t>(w)*h*4);
            glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,image.data());return image;
        };
        const auto maskInput=readOpticalMask(camera.SceneInputTexture(),inputW,inputH);
        const auto maskOutput=readOpticalMask(camera.SceneTexture(),outputW,outputH);
        size_t protectedMask=0,eligibleMask=0,maskErrors=0;
        for(int y=0;y<outputH;++y)for(int x=0;x<outputW;++x){
            const int sx=std::clamp(static_cast<int>((x+.5)*inputW/outputW),1,inputW-2);
            const int sy=std::clamp(static_cast<int>((y+.5)*inputH/outputH),1,inputH-2);
            float low=1,high=0;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                const auto alpha=maskInput[(static_cast<size_t>(sy+dy)*inputW+sx+dx)*4+3];low=std::min(low,alpha);high=std::max(high,alpha);
            }
            const auto alpha=maskOutput[(static_cast<size_t>(y)*outputW+x)*4+3];
            if(high<.01f){++protectedMask;if(alpha>.01f)++maskErrors;}
            if(low>.99f){++eligibleMask;if(alpha<.99f)++maskErrors;}
        }
        std::cout<<"DLSS optical eligibility: excluded="<<protectedMask<<" eligible="<<eligibleMask<<" errors="<<maskErrors<<"\n";
        if((requireExcluded && protectedMask<100) || eligibleMask<100 || maskErrors)fail();
        };
        verifyOpticalMask(optics,false);
        auto resets=NativeDX12::DlssResetCount();cameraFront=glm::normalize(cameraFront+glm::vec3(.01,0,0));
        capture("dlss-camera-history-reset");
        if(NativeDX12::DlssResetCount()<=resets)fail();
        resets=NativeDX12::DlssResetCount();simulationPlaying=true;
        capture("dlss-playing-history-reset");simulationPlaying=false;
        if(NativeDX12::DlssResetCount()<=resets)fail();
        for(int mode=2;mode<=4;++mode){
            NativeDX12::SetDlssMode(static_cast<NativeDX12::DlssMode>(mode));sceneCacheValid=false;
            capture((std::string("dlss-mode-")+std::to_string(mode)).c_str());
        }
        glfwSetWindowSize(window,1001,735);sceneCacheValid=false;capture("dlss-resize-odd");
        glfwSetWindowSize(window,originalWidth,originalHeight);sceneCacheValid=false;
        CameraOptics dlssMaskProbe;
        if(!dlssMaskProbe.Initialize())return false;
        NativeDX12::SetDlssMode(NativeDX12::DlssMode::Quality);
        for(int eligible=0;eligible<=1;++eligible){
            const auto maskSize=NativeDX12::PrepareSceneReconstruction(256,256,false);
            glViewport(0,0,maskSize.x,maskSize.y);dlssMaskProbe.BeginFrame();
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            glEnable(GL_SCISSOR_TEST);glScissor(maskSize.x/3,maskSize.y/3,maskSize.x/3,maskSize.y/3);
            glClearColor(12,3,1,static_cast<float>(eligible));glClear(GL_COLOR_BUFFER_BIT);
            glDisable(GL_SCISSOR_TEST);glViewport(0,0,256,256);
            dlssMaskProbe.Render(2,45,0,true,1,false,.016f);
            verifyOpticalMask(dlssMaskProbe,eligible==0);
            const auto sources=readSources();int count=0;
            for(int source=0;source<8;++source)if(sources[source*8+2]>0)++count;
            std::cout<<"DLSS optical source count, eligibility "<<eligible<<": "<<count<<"\n";
            if((eligible==0 && count!=0) || (eligible==1 && count==0))fail();
        }
        dlssMaskProbe.Release();glUseProgram(0);glActiveTexture(GL_TEXTURE0);
        std::cout<<"DLSS actual evaluations="<<NativeDX12::DlssEvaluationCount()<<"; history resets="<<NativeDX12::DlssResetCount()<<"\n";
    }else std::cout<<"DLSS fallback: "<<NativeDX12::DlssStatus()<<"\n";
    NativeDX12::SetDlssMode(NativeDX12::DlssMode::Off);sceneCacheValid=false;
    capture("dlss-disabled-native-fallback");
#endif
    // Synthetic HDR input makes exposure response measurable without relying on
    // scene composition. Readback here is confined to this opt-in test harness.
    ExposureMeter probe;
    if(!probe.Initialize())return false;
    unsigned int meterInput;glGenTextures(1,&meterInput);
    const glm::vec3 noHost(-1,-1,0);
    const auto input=[&](float value,float sourceRadius,float sourceValue=-1){
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,meterInput);
        std::vector<float> values(32*18*4,value);
        if(sourceValue>=0){
            const int extent=sourceRadius<.005f?1:8;
            for(int y=0;y<extent;++y)for(int x=0;x<extent;++x)
                for(int channel=0;channel<3;++channel)values[((y+4)*32+x+8)*4+channel]=sourceValue;
        }
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,32,18,0,GL_RGBA,GL_FLOAT,values.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,0);
    };
    const auto read=[&](){
        std::array<float,4> state;
        glBindTexture(GL_TEXTURE_2D,probe.Texture());
        glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,state.data());
        glBindTexture(GL_TEXTURE_2D,0);return state;
    };
    input(.01f,.05f);probe.Update(meterInput,noHost,0);
    const auto initial=read();
    input(100,.05f);probe.Update(meterInput,noHost,0);
    const auto frozen=read();
    probe.Update(meterInput,noHost,.1f);
    const auto darkening=read();
    for(int frame=0;frame<20;++frame)probe.Update(meterInput,noHost,.25f);
    const auto settled=read();
    input(.01f,.05f);probe.Update(meterInput,noHost,.1f);
    const auto brightening=read();
    input(0,0);probe.Reset();probe.Update(meterInput,noHost,0);
    const auto black=read();
    input(.1f,.0001f,10000);probe.Reset();probe.Update(meterInput,noHost,0);
    const auto unresolved=read();
    input(.1f,.05f,10000);probe.Reset();probe.Update(meterInput,noHost,0);
    const auto resolved=read();
    const auto probeError=glGetError();
    const bool meterValid=std::isfinite(initial[0]) && frozen[0]==initial[0]
        && darkening[0]<initial[0] && darkening[0]>darkening[1]
        && std::abs(settled[0]-settled[1])<.01f
        && brightening[0]>settled[0] && brightening[0]<brightening[1]
        && (initial[0]-darkening[0])>(brightening[0]-settled[0])
        && black[0]==8 && unresolved[0]>resolved[0]+4 && probeError==GL_NO_ERROR;
    std::cout<<"Exposure meter EV: "<<initial[0]<<" -> "<<darkening[0]
             <<" -> "<<settled[0]<<"; brightening "<<brightening[0]
             <<"; black "<<black[0]<<"; valid="<<meterValid<<"\n";
    if(!meterValid)fail();
    probe.Release();glDeleteTextures(1,&meterInput);
    StartSolarSystem();trajectories=false;visionProfile=2;exposureEv=0;lensFlareStrength=.45f;
    for(int core:{GalacticCores::firstId,GalacticCores::tonId}){
        SelectCatalogue(core);EnterSelectedSystem(true);fieldOfView=55;
        KeyCallback(window,1200,0,GLFW_PRESS,0);capture(core==GalacticCores::tonId?"ton-618-hdr":"sagittarius-a-hdr");
        KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);capture(core==GalacticCores::tonId?"ton-618-auto":"sagittarius-a-auto");
    }
    KeyCallback(window,1200,0,GLFW_PRESS,0);
    const auto tonDefault=capture("ton-618-volume-default");
#ifdef _WIN32
    KeyCallback(window,GLFW_KEY_F5,0,GLFW_PRESS,0);
    const auto tonEditor=static_cast<HWND>(objectEditor.NativeHandle());
    if(!IsWindowEnabled(GetDlgItem(tonEditor,ObjectEditor::Thickness)))fail();
    SetDlgItemTextA(tonEditor,ObjectEditor::Thickness,"2.0");SetDlgItemTextA(tonEditor,ObjectEditor::Temperature,"8500");
    SendMessageW(tonEditor,WM_COMMAND,MAKEWPARAM(ObjectEditor::ApplyDisk,BN_CLICKED),0);
    if(blackHole.DiskAppearance(GalacticCores::tonId)!=glm::vec2(2,8500))fail();
    SetDlgItemTextA(tonEditor,ObjectEditor::Temperature,"nan");
    SendMessageW(tonEditor,WM_COMMAND,MAKEWPARAM(ObjectEditor::ApplyDisk,BN_CLICKED),0);
    if(blackHole.DiskAppearance(GalacticCores::tonId)!=glm::vec2(2,8500))fail();
    SetDlgItemTextA(tonEditor,ObjectEditor::Temperature,"8500");
    SendMessageW(tonEditor,WM_COMMAND,MAKEWPARAM(ObjectEditor::ApplyDisk,BN_CLICKED),0);
    RefreshObjectEditor();captureUi("ui-ton-disk-editor",tonEditor);
    KeyCallback(window,GLFW_KEY_F5,0,GLFW_PRESS,0);
#else
    blackHole.SetDiskAppearance(GalacticCores::tonId,2.f,8500.f);
#endif
    sceneCacheValid=false;
    const auto tonThick=capture("ton-618-volume-thick-cool");
    if(tonDefault==tonThick)fail();
    blackHole.SetDiskAppearance(GalacticCores::tonId,1.f,12500.f);
    for(size_t i=0;i<NearbyGalaxies::Catalog.size();++i){
        const char* aliases[]={"NGC224","M33","LMC","SMC","Haog's Object","NGC221"};
        const auto& galaxy=NearbyGalaxies::Catalog[i];const auto found=navigationCatalog.Find(aliases[i],simulationTime);
        const auto entry=std::find_if(found.begin(),found.end(),[&](const auto& e){return e.kind==NavigationEntry::Kind::Galaxy && e.system==NearbyGalaxies::firstId+static_cast<int>(i);});
        if(entry==found.end()){fail();continue;}
        if(std::abs(glm::length(entry->anchorAu)/Astronomy::auPerLightYear-galaxy.distanceLy)>.001)fail();
        StartSolarSystem();starSystem.camera={0,0,2};cameraFront=glm::vec3(galaxy.Direction());cameraUp=glm::vec3(galaxy.Frame()[0]);
        visionProfile=0;lensFlareStrength=0;fieldOfView=static_cast<float>(galaxy.majorArcmin/60.0*3);sceneCacheValid=false;
        capture(("nearby-galaxy-"+std::to_string(i)+"-from-sun").c_str(),false,{},galaxy.morphology==4);
        if(galaxy.morphology==4){
            const float baseLimit=galaxyLimitingMagnitude;SetGalaxyMagnitudeLimit(18);sceneCacheValid=false;
            capture("hoags-object-distant-sensitive-camera");SetGalaxyMagnitudeLimit(baseLimit);
        }
        GoToNavigation(*entry);sceneCacheValid=false;capture(("nearby-galaxy-"+std::to_string(i)+"-approach").c_str());
        if(galaxy.morphology==4){
            capture("hoags-object-hubble-ring");glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint rw,rh;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&rw);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&rh);
            std::vector<float> ringPixels(static_cast<size_t>(rw)*rh*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,ringPixels.data());
            const double ry=rh/(2*std::tan(glm::radians(static_cast<double>(fieldOfView))*.5)*3.5),rx=ry*galaxy.minorArcmin/galaxy.majorArcmin;
            double coreRed=0,coreBlue=0,ringRed=0,ringBlue=0,gap=0;size_t coreN=0,ringN=0,gapN=0;
            for(int y=0;y<rh;++y)for(int x=0;x<rw;++x){const double r=std::hypot((x+.5-rw*.5)/rx,(y+.5-rh*.5)/ry);const auto p=(static_cast<size_t>(y)*rw+x)*4;
                if(r<.12){coreRed+=ringPixels[p];coreBlue+=ringPixels[p+2];++coreN;}
                if(r>.69 && r<.84){ringRed+=ringPixels[p];ringBlue+=ringPixels[p+2];++ringN;}
                if(r>.43 && r<.50){gap+=ringPixels[p]+ringPixels[p+1]+ringPixels[p+2];++gapN;}
            }
            const double ringMean=(ringRed+ringBlue)/std::max<size_t>(1,ringN),gapMean=gap/std::max<size_t>(1,gapN);
            std::cout<<"Hoag ring: core R/B="<<coreRed<<"/"<<coreBlue<<" ring B/R="<<ringBlue<<"/"<<ringRed<<" gap="<<gapMean<<" ring="<<ringMean<<"\n";
            if(!coreN || !ringN || coreRed<coreBlue*1.2 || ringBlue<ringRed*1.1 || gapMean>ringMean*.3){std::cerr<<"Hoag lost its yellow nucleus, detached gap or blue ring\n";fail();}
        }
        const auto submitted=blackHole.LastSubmittedStars();
        KeyCallback(window,1201,0,GLFW_PRESS,0);optics.SetAutoExposure(true);sceneCacheValid=false;
        capture(("nearby-galaxy-"+std::to_string(i)+"-auto").c_str());
        if(blackHole.LastSubmittedStars()!=submitted){std::cerr<<"Galaxy exposure altered star population\n";fail();}
        KeyCallback(window,1200,0,GLFW_PRESS,0);
    }
    StartSolarSystem();trajectories=false;fieldOfView=55;visionProfile=0;lensFlareStrength=0;
    KeyCallback(window,1200,0,GLFW_PRESS,0);SetMagnitudeLimit(7);
    const auto stellarPixels=[&](){
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,optics.SceneInputTexture());GLint w,h;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&h);
        std::vector<float> rgba(static_cast<size_t>(w)*h*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_FLOAT,rgba.data());
        size_t count=0;for(size_t p=0;p<rgba.size();p+=4)
            if(rgba[p+3]>.9f && std::max({rgba[p],rgba[p+1],rgba[p+2]})>.02f)++count;
        return count;
    };
    for(int galaxy:{0,4,9,Universe::MainStreamGalaxies}){
        StartSolarSystem();
        const auto group=Universe::GalaxyAt(galaxy);
        const auto position=galaxy==0?MilkyWayModel::ToWorldAu({14.8,0,0}):group.centerAu+group.rotation*glm::dvec3(group.axesAu.x*.55,0,0);
        starSystem.camera=position-systemOriginAu;cameraFront=glm::normalize(glm::vec3(group.rotation*glm::dvec3(-1,0,.2)));cameraUp=glm::vec3(group.rotation[1]);sceneCacheValid=false;
        capture(("seeded-galaxy-"+std::to_string(galaxy)+"-interior").c_str(),false,{},true);
        const auto localStars=galaxy==0?0:stellarPixels();
        const auto lowCount=blackHole.ResidentStreamStars();
        if(!lowCount || !blackHole.ResidentStarCells()){std::cerr<<"Galaxy interior has no streamed stars\n";fail();}
        SetMagnitudeLimit(13);sceneCacheValid=false;capture(("seeded-galaxy-"+std::to_string(galaxy)+"-deep-camera").c_str(),false,{},true);
        if(galaxy!=0){
            // The diffuse interior can illuminate every display pixel. Count
            // actual stellar cores using their emitter class, excluding the
            // galaxy volume, rather than mistaking the bright band for stars.
            const auto deepStars=stellarPixels();
            std::cout<<"Camera sensitivity: "<<localStars<<" -> "<<deepStars<<" stellar core pixels\n";
            if(deepStars<=localStars)fail();
        }
        std::cout<<"Seeded galaxy "<<galaxy<<": stars "<<lowCount<<" -> "<<blackHole.ResidentStreamStars()<<"; cells="<<blackHole.ResidentStarCells()<<"\n";
        if(blackHole.ResidentStreamStars()<lowCount)fail();
        SetMagnitudeLimit(7);
    }
    StartSolarSystem();starSystem.camera=MilkyWayModel::ToWorldAu({18,2,0});cameraFront=glm::normalize(glm::vec3(-starSystem.camera));cameraUp=glm::vec3(MilkyWayModel::Orientation()[1]);fieldOfView=55;sceneCacheValid=false;
    capture("milky-way-no-solar-star-sphere");
    KeyCallback(window,1200,0,GLFW_PRESS,0);visionProfile=0;lensFlareStrength=0;
    for(const auto& nebula:CelestialPhenomena::Nebulae()){
        const auto found=navigationCatalog.Find(nebula.name,simulationTime);
        if(found.empty()){fail();continue;}
        ActivateNavigation(NavigationPanel::Action::Go,found.front());capture(("nebula-"+std::to_string(nebula.id-CelestialPhenomena::firstId)).c_str());
    }
    StartSolarSystem();trajectories=false;starSystem.camera={0,0,100};cameraFront=glm::normalize(glm::vec3(MilkyWayModel::CenterAu()));cameraUp={0,1,0};fieldOfView=75;
    const unsigned beforeSky=blackHole.MilkyWayCacheBuilds();
    SetMagnitudeLimit(3.6f);capture("magnitude-limit-3-60");
    SetMagnitudeLimit(7);capture("magnitude-limit-7-00");
    SetMagnitudeLimit(10.2f);capture("magnitude-limit-10-20");
    fieldOfView=CameraZoom::MinimumFieldOfView(45);SetMagnitudeLimit(7);capture("zoom-20x-magnitude-13-51");
    std::cout<<"20x star submission: "<<blackHole.LastSubmittedStars()<<" / "<<Universe::StarCount<<" catalogue points; effective magnitude="<<blackHole.MagnitudeLimit()<<"\n";
    if(std::abs(blackHole.MagnitudeLimit()-13.50515f)>.001 || blackHole.LastSubmittedStars()>=Universe::StarCount)fail();
    fieldOfView=75;SetMagnitudeLimit(10.2f);
    cameraFront=glm::normalize(glm::vec3(MilkyWayModel::Orientation()[1]));capture("milky-way-galactic-pole");
    if(blackHole.MilkyWayCacheBuilds()>beforeSky+1){std::cerr<<"Sky rebaked on rotation or magnitude changes\n";fail();}
    SetMagnitudeLimit(7);
    checkWormhole();
    checkLensing();
    checkGalaxy();
    checkLiquidOptics();
    checkCoastAndBirds();
    checkWeather();
    checkNatureJourney();
    checkSagittarius();
    checkGargantua();
    std::cout<<"Render checks "<<(success?"PASSED":"FAILED")<<": "<<captures<<" scene captures; "<<uiCaptures<<" UI captures; "<<failedLines.size()<<" assertion locations failed\n";
    return success;
}
