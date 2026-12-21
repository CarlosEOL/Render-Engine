#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "SuitInventoryPanel.h"
#include "AppearancePanel.h"
#include "CrewHealthPanel.h"
#include "InteractionList.h"
#include "GearPanel.h"
#include "PropImportPanel.h"
#include "PropLoader.h"
#include "SpawnPanel.h"
#include "ChatPanel.h"
#define GLFW_EXPOSE_NATIVE_WIN32
#endif
#include "glad/glad.h"
#include "UiTheme.h"
#include "FlightUnits.h"
#include "GalacticCore.h"
#include "NearbyGalaxies.h"
#include "CelestialPhenomena.h"
#include "WindowManager.h"
#ifdef _WIN32
#include "CrewHealthEffects.h"
#endif
#include "EarthExcavation.h"
#include "MeleeMotion.h"
#include "SurfaceCollision.h"
#include "SurfaceFleet.h"
#include "FleetCollision.h"
#include "HullWalk.h"
#include "FighterGame.h"
#include "GameAction.h"
#include "WorldClock.h"
#include "ReleaseVersion.h"
#include "StartupScreen.h"
#include "CameraZoom.h"
#include "InterstellarWorlds.h"
#include "ObjectLoader.h"
#include "SurfaceMaterial.h"
#include "Astronomy.h"
#include "CameraMotion.h"
#include "WormholeTransit.h"
#include "WormholePhysics.h"
#include "TesseractSpace.h"
#ifdef _WIN32
#include <GLFW/glfw3native.h>
#endif
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <iomanip>
#include <sstream>
#include "AuroraLive.inl"
using namespace std;

// Static definitions
bool WindowManager::isFocused = false;
double WindowManager::mouseX = 0.0;
double WindowManager::mouseY = 0.0;
glm::dvec3 WindowManager::cameraPos = glm::dvec3(0.0,0.0,3.0);
glm::vec3 WindowManager::cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 WindowManager::cameraUp    = glm::vec3(0.0f, 1.0f, 0.0f);
std::vector<float> WindowManager::currentModelVertices;

namespace {
    ObjectLoader::Ranges modelRanges;

    void SetApplicationTitle(GLFWwindow* window,const std::string& title) {
        std::string identified=RENDER_ENGINE_RELEASE_NAME " | "+title;
#ifdef RENDER_ENGINE_DX12
        identified+=" | DX12";
#endif
        glfwSetWindowTitle(window,identified.c_str());
    }
    void PresentFrame(GLFWwindow* window) {
#ifdef RENDER_ENGINE_DX12
        NativeDX12::PresentScene();
#else
        glfwSwapBuffers(window);
#endif
    }
    bool firstMouse = true;
    float yaw   = -90.0f;
    float pitch = 0.0f;
    double lastX = WIDTH / 2.0;
    double lastY = HEIGHT / 2.0;

    constexpr double quantumRates[] = {.1, .25, 1, 2, 4};
    constexpr std::array flashlightPowerPercent{25,100,200,400};
    constexpr std::array flashlightMetres{20,40,80,160};
    constexpr std::array frameLimits{30,60,120};
    constexpr std::array blackHoleScales{.5f,.75f,1.f};
    constexpr std::array rayBudgets{96,160,256};
    constexpr std::array weatherLevels{L"Randomized",L"Live"};
    constexpr std::array auroraLevels{L"Off",L"Half",L"Full",L"Randomized",L"Live"};
    constexpr auto weatherUsage="/weather Randomized | Live";
    constexpr auto auroraUsage="/weather aurora Off | Half | Full | Randomized | Live";
    struct GraphicsPreset {
        const wchar_t* name;
        float flightScale,blackHoleScale;
        int steps;
        ShadowQuality shadows;
    };
    constexpr std::array presets{
        GraphicsPreset{L"Low",.5f,.5f,96,ShadowQuality::Low},
        GraphicsPreset{L"Medium",.6f,.5f,160,ShadowQuality::Medium},
        GraphicsPreset{L"High",.8f,.75f,160,ShadowQuality::High},
        GraphicsPreset{L"Ultra",1.f,1.f,256,ShadowQuality::High}
    };
#ifdef _WIN32
    constexpr std::array wildlifeLevels{L"Off",L"Reduced",L"Full"};
    constexpr auto skinScatteringKey=L"SkinScattering";
    struct PostSetting {const wchar_t* key;const wchar_t* label;};
    constexpr std::array<PostSetting,CameraOptics::EffectCount+1> postSettings{{
        {L"PostProcessing",L"Enable post-processing"},
        {L"Bloom",L"Bloom in lighting volumes"},
        {L"DepthOfField",L"Depth of field"},
        {L"ChromaticAberration",L"Chromatic aberration"},
        {L"ScreenOcclusion",L"Screen-space ambient occlusion"},
        {L"ColorGrade",L"Full-screen color correction"}
    }};
    constexpr std::array shadowLevels{L"Low",L"Medium",L"High"};
    std::wstring PlayerSettingsPath(bool create){
        const auto size=GetEnvironmentVariableW(L"LOCALAPPDATA",nullptr,0);
        if(!size)return {};
        std::wstring dir(size,L'\0');
        const auto chars=GetEnvironmentVariableW(L"LOCALAPPDATA",dir.data(),size);
        if(!chars || chars>=size)return {};
        dir.resize(chars);
        dir+=L"\\Render-Engine";
        if(create && !CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS)return {};
        return dir+L"\\settings.ini";
    }
    template<size_t N>
    int ReadPerformanceLevel(const wchar_t* key,const std::array<const wchar_t*,N>& levels,int fallback=1){
        const auto file=PlayerSettingsPath(false);
        if(file.empty())return fallback;
        wchar_t label[32]{};
        GetPrivateProfileStringW(L"Performance",key,levels[fallback],label,32,file.c_str());
        for(int i=0;i<int(levels.size());++i)
            if(lstrcmpiW(label,levels[i])==0)return i;
        return fallback;
    }
    void UploadPanel(unsigned& texture,int width,int height,const std::vector<unsigned char>& pixels){
        if(!texture)glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    }

    WNDPROC originalWindowProcedure = nullptr;

    LRESULT CALLBACK InterfaceKeyProcedure(HWND control, UINT message, WPARAM key, LPARAM detail) {
        const auto previous = reinterpret_cast<WNDPROC>(GetPropW(control,L"RenderEnginePreviousControlProc"));
        const int id = GetDlgCtrlID(control);
        const HWND parent = GetParent(control);
        const bool launcher = id>=3000;
        const bool searching = id==2100;
        const bool listBox = id==2101 || id==2103;
        const bool infoBox = id==2102;
        const bool listNavigation = key==VK_UP || key==VK_DOWN || key==VK_PRIOR || key==VK_NEXT;
        const bool textNavigation = listNavigation || key==VK_LEFT || key==VK_RIGHT
            || key==VK_HOME || key==VK_END;

        if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
            if (key == VK_F11) {
                SendMessageW(parent,message,key,detail);
                return 0;
            }
            if (key == VK_TAB) {
                const HWND next = GetNextDlgTabItem(parent,control,GetKeyState(VK_SHIFT)<0);
                if (next) SetFocus(next);
                return 0;
            }
            if (searching) {
                if (key == VK_RETURN) {
                    SetFocus(GetDlgItem(parent,2101));
                    return 0;
                }
                if (key == VK_ESCAPE) {
                    SendMessageW(parent,message,key,detail);
                    SetFocus(GetDlgItem(parent,2101));
                    return 0;
                }
                if (key>=VK_F1 && key<=VK_F10)
                    SendMessageW(parent,message,key,detail);
                return CallWindowProcW(previous,control,message,key,detail);
            }
            if (launcher) {
                if(key==VK_RETURN && id>=3010 && id<=3015){
                    SendMessageW(control,BM_CLICK,0,0);
                    return 0;
                }
                if((key==VK_LEFT || key==VK_RIGHT) && id>=3010 && id<=3013){
                    SetFocus(GetDlgItem(parent,id^1));
                    return 0;
                }
                if (key == VK_RETURN && id==3020) {
                    SendMessageW(parent,WM_COMMAND,3014,0);
                    return 0;
                }
                if ((key>=VK_F1 && key<=VK_F10) || key==VK_ESCAPE)
                    SendMessageW(parent,message,key,detail);
                return CallWindowProcW(previous,control,message,key,detail);
            }
            if (key == VK_RETURN && (listBox || id==2104)) {
                SendMessageW(parent,WM_COMMAND,2104,0);
                return 0;
            }
            // Arrow/Page keys still drive the lists and the information box,
            // but every other key is forwarded to the GLFW window so global
            // shortcuts and camera movement keep working while the browser
            // owns keyboard focus.
            if ((listBox && listNavigation) || (infoBox && textNavigation))
                return CallWindowProcW(previous,control,message,key,detail);
            if (GetKeyState(VK_CONTROL)<0 || GetKeyState(VK_MENU)<0)
                return CallWindowProcW(previous,control,message,key,detail);
            SendMessageW(parent,message,key,detail);
            return 0;
        }
        if (message == WM_KEYUP || message == WM_SYSKEYUP) {
            SendMessageW(parent,message,key,detail);
            return CallWindowProcW(previous,control,message,key,detail);
        }
        if (message == WM_CHAR) {
            // Letters are global shortcuts here; the search field handles
            // filtering, so suppress the list box type-ahead.
            if (listBox || infoBox)
                return 0;
        }
        return CallWindowProcW(previous,control,message,key,detail);
    }

    bool BuildToastTexture(const std::string& text, int dpi, int& width, int& height,
                           std::vector<unsigned char>& pixels,int fontPixels=30) {
        const int wideLength = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (wideLength <= 1)
            return false;
        std::wstring wide(static_cast<size_t>(wideLength), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, &wide[0], wideLength);
        wide.resize(static_cast<size_t>(wideLength - 1));

        HDC screen = GetDC(nullptr);
        HDC dc = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        if (!dc)
            return false;

        const int fontSize = -MulDiv(fontPixels, dpi, 96);
        HFONT font = UiFont::Native(fontSize, FW_BOLD, ANTIALIASED_QUALITY);
        HGDIOBJ oldFont = SelectObject(dc, font);

        const auto px=[dpi](int n){return MulDiv(n,dpi,96);};
        const bool multiline=wide.find(L'\n')!=std::wstring::npos;
        const int paddingX=px(multiline?18:16),paddingY=px(multiline?12:8);
        TEXTMETRICW metrics{};
        GetTextMetricsW(dc,&metrics);
        const int gap=multiline?px(3):0;
        const int lineHeight=std::max(1,int(metrics.tmHeight)+gap);
        struct Row { int start,count,accentEnd; };
        std::vector<Row> rows;
        int textWidth=0;
        for(size_t start=0;start<wide.size();){
            const auto end=std::min(wide.find(L'\n',start),wide.size());
            const int count=int(end-start);
            SIZE extent{};
            GetTextExtentPoint32W(dc,wide.data()+start,count,&extent);
            textWidth=std::max(textWidth,int(extent.cx));
            // HUD actions and chat both separate a short label from its value
            // with three spaces. Tint just that label, keeping the run intact.
            int accentEnd=0;
            const auto split=wide.find(L"   ",start);
            if(split<end && split>start && split-start<=24 && wide.find(L"  ",start)==split){
                SIZE label{};
                GetTextExtentPoint32W(dc,wide.data()+start,int(split-start),&label);
                accentEnd=paddingX+label.cx+px(2);
            }
            rows.push_back({int(start),count,accentEnd});
            start=end+1;
        }
        width=textWidth+paddingX*2;
        height=int(rows.size())*lineHeight-gap+paddingY*2;
        if (width <= 0 || height <= 0) {
            SelectObject(dc, oldFont);
            DeleteObject(font);
            DeleteDC(dc);
            return false;
        }

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = width;
        bmi.bmiHeader.biHeight = -height;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap || !bits) {
            SelectObject(dc, oldFont);
            DeleteObject(font);
            DeleteDC(dc);
            return false;
        }
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        std::memset(bits, 0, static_cast<size_t>(width) * height * 4);

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        int top=paddingY;
        for(const auto& row:rows){
            TextOutW(dc,paddingX,top,wide.data()+row.start,row.count);
            top+=lineHeight;
        }
        GdiFlush(); // Finish the glyph mask before reading the DIB directly.

        const auto* source = static_cast<const unsigned char*>(bits);
        pixels.resize(static_cast<size_t>(width) * height * 4);
        const int radius=px(multiline?9:6),stroke=std::max(1,px(1));
        const int markerLeft=px(7),markerRight=px(9);
        const int markerTop=paddingY+px(3),markerBottom=paddingY+metrics.tmHeight-px(3);
        // Composite the rim, indicator and glyphs in one pass. The backing
        // stays dark enough for legible labels even against a sunlit sky.
        for(int y=0;y<height;++y){
            const int edgeY=std::min(y,height-1-y);
            const int row=std::clamp((y-paddingY)/lineHeight,0,int(rows.size())-1);
            const int shade=9*(height-y)/height;
            for(int x=0;x<width;++x){
                const int edgeX=std::min(x,width-1-x);
                float edge=float(std::min(edgeX,edgeY))+1.f;
                if(edgeX<radius && edgeY<radius){
                    const float dx=radius-edgeX-.5f,dy=radius-edgeY-.5f;
                    edge=radius+.5f-std::sqrt(dx*dx+dy*dy);
                }
                const bool marker=x>=markerLeft && x<markerRight && y>=markerTop && y<markerBottom;
                const auto color=marker || x<rows[row].accentEnd?UiTheme::Accent:UiTheme::Text;
                const size_t i=(size_t(y)*width+x)*4;
                const int ink=marker?255:std::max({source[i],source[i+1],source[i+2]});
                const int base=255-ink;
                const int rim=int((27+shade)*std::clamp(stroke+1.f-edge,0.f,1.f));
                pixels[i]=((7+shade+rim/2)*base+GetRValue(color)*ink)/255;
                pixels[i+1]=((14+shade+rim)*base+GetGValue(color)*ink)/255;
                pixels[i+2]=((24+shade+rim)*base+GetBValue(color)*ink)/255;
                pixels[i+3]=static_cast<unsigned char>((ink+230*base/255)*std::clamp(edge,0.f,1.f));
            }
        }

        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
        SelectObject(dc, oldFont);
        DeleteObject(font);
        DeleteDC(dc);
        return true;
    }
#endif
}

namespace _UTILITY_
{
    bool EndsWith(const std::string& str, const std::string& suffix) {
        return str.size() >= suffix.size() &&
               str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    std::string SpeedLabel(double speed,bool physical) {
        return FlightUnits::Label(speed,physical);
    }
}

void WindowManager::FramebufferSizeCallback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
    auto* manager = static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (manager) manager->ResizeInterface();
}

void WindowManager::ScrollCallback(GLFWwindow* window, double, double yOffset) {
    auto& manager = *static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if(manager.catalogue.open){
        if(std::isfinite(yOffset) && yOffset!=0){
            const int step=yOffset<0?1:-1;
            if(manager.book.index.open)manager.book.index.Scroll(step);
            else manager.catalogue.Flip(step,int(ShipCatalogue::Pages().size()));
        }
        return;
    }
    if(manager.propImport.model || manager.shipNameEditor.Open())return;
    if(manager.spawnMenu.open){manager.ScrollSpawn(yOffset);return;}
    if(manager.modPanel.Open()){manager.ScrollMods(yOffset);return;}
    if(manager.companionPanel.open){manager.companionPanel.Scroll(yOffset);return;}
    if(manager.socialPanel.open){manager.socialPanel.Scroll(yOffset);return;}
    if(manager.engineMenu.Open()){manager.engineMenu.Scroll(yOffset);return;}
    if(manager.InteractionView()){manager.interactionChoice.Scroll(yOffset);return;}
    if (!std::isfinite(yOffset) || yOffset == 0.0 || manager.mainMenu.Visible() || manager.inventoryOpen)
        return;
    const double factor = std::pow(1.15,glm::clamp(yOffset,-8.0,8.0));
    if(manager.AtFlightControls()){
        // Ctrl is descent at the helm. Alt retains the two view-specific
        // wheel shortcuts without changing power during camera adjustments.
        const bool alt=glfwGetKey(window,GLFW_KEY_LEFT_ALT)==GLFW_PRESS ||
                       glfwGetKey(window,GLFW_KEY_RIGHT_ALT)==GLFW_PRESS;
        if(alt){
            if(manager.pilot.Active() && !manager.cockpitView)
                manager.chaseRange=glm::clamp(manager.chaseRange/float(factor),14.f,64.f);
            else if(manager.pilot.Active() && !manager.pilot.inertial)
                manager.pilot.speedLimit=glm::clamp(manager.pilot.speedLimit*factor,5.,1100.);
        }else{
            manager.shipPower=glm::clamp(manager.shipPower+.05*yOffset,0.,1.);
            manager.nextPropulsionLabel=0;
        }
        manager.nextFlightStatus=0;
        return;
    }
    if(manager.pilot.Active() || manager.interiorVehicle)return;
    if(glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS){
        if(manager.InPlayerMode())return;
        manager.cameraLift.descend=-1;
        manager.SetMagnitudeLimit(manager.limitingMagnitude+static_cast<float>(yOffset)*.2f);
        return;
    }
    if(manager.astronaut.active){
        if(manager.astronaut.firstPerson || manager.astronaut.pickupView.Raised())return;
        manager.astronaut.range=glm::clamp(manager.astronaut.range/float(factor),2.6f,9.f);
        return;
    }
    if(manager.InPlayerMode())return;
    if (manager.inStarSystem) {
        manager.starSystem.speedAu = FlightUnits::Step(manager.starSystem.speedAu,yOffset);
        manager.ShowSpeedToast(manager.starSystem.speedAu, true);
    } else if(manager.InTesseractRoom()){
        manager.AdjustTesseractSpeed(factor);
        manager.ShowSpeedToast(manager.cameraSpeed,false);
    } else {
        manager.cameraSpeed = glm::clamp(manager.cameraSpeed * factor, manager.showBlackHole?FlightUnits::minimumAu:.001, manager.showBlackHole?FlightUnits::maximumAu:100000.0);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
    }
    manager.UpdateTitle();
}

void WindowManager::AppendChat(unsigned codepoint){
    if(catalogue.open){
        if(book.index.open)book.index.Type(codepoint);
        return;
    }
    if(propImport.model)return;
    if(spawnMenu.open){
        if(engineMenu.bindings.SpawnCharacter())return;
        if(codepoint<32 || codepoint>=127)return;
        spawnHud.held=false;
        spawnMenu.Type(codepoint);
        spawnHud.hover=spawnHud.pressed=-1;
        spawnHud.dirty=true;
        return;
    }
    const bool naming=shipNameEditor.Open();
    if((!typingChat && !naming) || codepoint<32 || codepoint>0x10ffff || (codepoint>=0xd800 && codepoint<=0xdfff))return;
    if(naming && (codepoint=='|' || (codepoint>=127 && codepoint<=159)))return;
    wchar_t chars[2]={static_cast<wchar_t>(codepoint),0};
    if(codepoint>0xffff){
        codepoint-=0x10000;
        chars[0]=wchar_t(0xd800+(codepoint>>10));
        chars[1]=wchar_t(0xdc00+(codepoint&1023));
    }
    char bytes[4];
    const int n=WideCharToMultiByte(CP_UTF8,0,chars,chars[1]?2:1,bytes,4,nullptr,nullptr);
    auto& draft=naming?shipNameEditor.draft:chatDraft;
    if(draft.size()+n<=(naming?Multiplayer::MaxShipNameBytes:256u))draft.append(bytes,n);
}

bool WindowManager::SubmitWeatherCommand(const std::string& draft){
    const auto first=draft.find_first_not_of(" \t");
    if(first==std::string::npos || draft[first]!='/')return false;
    std::istringstream input(draft.substr(first));
    std::string command,option,value,extra;
    input>>command>>option;
    if(_stricmp(command.c_str(),"/weather"))return false;
    // Only consume local preferences. Shared forecasts still go through host authorization.
    const bool aurora=!_stricmp(option.c_str(),"aurora");
    if(aurora){
        if((input>>value) && !(input>>extra)){
            const auto label=ChatPanel::Wide(value);
            for(int i=0;i<int(auroraLevels.size());++i){
                if(lstrcmpiW(label.c_str(),auroraLevels[i])!=0)continue;
                SetAuroraMode(AuroraMode(i));
                return true;
            }
        }
    }else{
        const bool live=!_stricmp(option.c_str(),"live");
        if(!live && _stricmp(option.c_str(),"randomized"))return false;
        if(!(input>>extra)){
            SetLiveWeather(live);
            return true;
        }
    }
    ShowStatusToast(aurora?auroraUsage:weatherUsage);
    speedToastUntil=glfwGetTime()+4;
    return true;
}

bool WindowManager::InPlayerMode()const{
    return astronaut.active || pilot.Active() || driving || fallingSuit.Active() ||
           eva.active || stationMode!=StationMode::Off || flight.Piloted();
}

bool WindowManager::AtFlightControls()const{
    if(AtStationHelm())return true;
    if(interiorVehicle>=2)return blackHole.berths[interiorVehicle-2].controlled;
    return pilot.Active() && !cabin.walking && !replica && !pilotPending && !flight.Piloted();
}

bool WindowManager::FreeSpaceCamera() const {
    if(!isFocused || EditingText() || engineMenu.Open() || mainMenu.Visible() || shipFocus ||
       quantumMode || observerGravity || InPlayerMode() || interiorVehicle)return false;
    return inStarSystem?!starSystem.IsLanded():
        showBlackHole && !landed && !blackHoleJourney.atLimit && !(InTesseractRoom() && interiorLanding);
}

int WindowManager::SuitLift(bool swimming) const {
    if(!isFocused || EditingText() || engineMenu.Open() || mainMenu.Visible() || shipFocus)return 0;
    const auto down=[&](int key){return engineMenu.bindings.Get(window,key)==GLFW_PRESS;};
    return (down(GLFW_KEY_SPACE) || (swimming && down(GLFW_KEY_R)))-
        (down(GLFW_KEY_LEFT_CONTROL) || down(GLFW_KEY_RIGHT_CONTROL));
}

void WindowManager::SyncSuitEquipment(){
    engineMenu.Enable(1461,astronaut.Helmeted());
    if(!astronaut.Helmeted())SetFlightPack(false);
}

void WindowManager::SetFlightPack(bool enabled,bool automatic){
    const bool suited=astronaut.Helmeted();
    enabled=enabled && suited;
    // An automatic launch must preserve an existing manual choice.
    orbitAutoPack=enabled && automatic && (!suitFlight || orbitAutoPack);
    suitFlight=enabled;
    evaTurn={};
    packDrive={};
    packThrust=0;
    fallingSuit.brakeOutput=0;
    // The concourse also uses the boots frame for ordinary indoor walking.
    if(!concourse.Inside()){
        if(enabled || !suited)fallingSuit.boots.Release();
        else if(fallingSuit.CanManeuver())fallingSuit.boots.seekHull=true;
    }
    engineMenu.Check(1461,enabled);
    nextFlightStatus=0;
}

void WindowManager::RotateEva(float dt){
    if(!suitFlight || !isFocused || EditingText() || engineMenu.Open() || mainMenu.Visible() ||
       shipFocus || contextSearch.held || spawnMenu.open || inventoryOpen){evaTurn={};return;}
    const auto held=[&](int key){return engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.f:0.f;};
    // Leave E available for seats, lifts and doors in cabin EVA.
    const int bankRight=pilot.Active() || stationMode==StationMode::Walking?GLFW_KEY_R:GLFW_KEY_E;
    evaTurn.Turn(cameraFront,cameraUp,(evaDoorPress?0.f:held(bankRight))-held(GLFW_KEY_Q),dt);
}

bool WindowManager::EvaOutside()const{
    return astronaut.Helmeted() && (eva.active ||
        (fallingSuit.Active() && !concourse.Inside() && !concourse.InTransit()));
}

bool WindowManager::MeteringPack()const{
    return EvaOutside() || (suitFlight && (CabinFloating() || StationEva() ||
        (astronaut.active && astronaut.Gait().Airborne())));
}

glm::vec3 WindowManager::PackInput(glm::vec2 motion,bool fast){
    if(!suitFlight || !isFocused || EditingText() || engineMenu.Open() || mainMenu.Visible() ||
       shipFocus || contextSearch.held || spawnMenu.open || inventoryOpen)return {};
    const glm::vec3 input(motion.x,float(SuitLift()),motion.y);
    packDrive=input;
    packAcceleration=glm::min(1.f,glm::length(input))*SuitPack::acceleration*(fast?2.:1.);
    packThrust=glm::min(1.f,glm::length(input))*(fast?1.f:.64f);
    return input;
}

void WindowManager::PlayFootfall(int side,bool running,float distance,float dt){
    if(side<0 || dt<=0 || distance<=dt*.12f || !environmentAudioEnabled || !environmentAudio.Running())return;
    using PlanetAudio::Footing;
    auto material=Footing::Metal;
    if(pilot.Active() && cabin.GrandSalon())material=Footing::Padded;
    else if(!pilot.Active() && !eva.active && !fallingSuit.Active() && stationMode==StationMode::Off){
        if(inStarSystem)material=starSystem.SoundUnderfoot();
        else if(landed){
            const auto terrain=InterstellarWorlds::Get(landedPlanet).surface;
            material=terrain==InterstellarWorlds::Surface::Ocean?Footing::Water:
                terrain==InterstellarWorlds::Surface::Ice?Footing::Ice:Footing::Sand;
        }
    }
    environmentAudio.Play(running?PlanetAudio::Effect::Run:PlanetAudio::Effect::Walk,
                          EvaOutside()?.51f:.86f,side?.13f:-.13f,material);
}

void WindowManager::KeyCallback(GLFWwindow* window, int key, int, int action, int mods) {
    auto& manager = *static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    const bool enter=key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER;
    if(manager.InPlayerMode() && manager.Incapacitated() && !manager.mainMenu.Visible() &&
       !manager.engineMenu.Open() && !manager.typingChat && action!=GLFW_RELEASE){
        // Keep the medical readout and host clock accessible during blackout.
        if(manager.condition.Dead() && action==GLFW_PRESS && (key==AstronautCommand ||
           key==LeaveAstronautCommand || (key==GLFW_KEY_V && mods==(GLFW_MOD_CONTROL|GLFW_MOD_ALT)))){
            manager.ToggleAstronaut();
            manager.UpdateTitle();
        }
        else if(key==GLFW_KEY_H && action==GLFW_PRESS){
            manager.SetInventoryOpen(!manager.vitalHud.open);
            if(manager.inventoryOpen)manager.vitalHud={true};
        }else if(key==GLFW_KEY_COMMA || key==GLFW_KEY_PERIOD){
            if(action!=GLFW_PRESS)return;
            if(manager.session.Client()){manager.ShowStatusToast("The host controls world speed");return;}
            const int limit=manager.WorldClockLocked()?WorldClock::liveLimit:WorldClock::soloLimit;
            manager.timeRateIndex=std::clamp(manager.timeRateIndex+(key==GLFW_KEY_PERIOD?1:-1),0,limit);
            manager.RefreshPanel();
        }else if(key==GLFW_KEY_ESCAPE && action==GLFW_PRESS){
            if(manager.vitalHud.open)manager.SetInventoryOpen(false);
            else manager.SetMouseCaptured(false);
        }
        return;
    }
    const bool control=key==GLFW_KEY_LEFT_CONTROL || key==GLFW_KEY_RIGHT_CONTROL;
    const unsigned alt=key==GLFW_KEY_LEFT_ALT?1u:key==GLFW_KEY_RIGHT_ALT?2u:0u;
    if(key==GLFW_KEY_E && action!=GLFW_REPEAT)manager.evaDoorPress=false;
    if(manager.catalogue.open){
        if(action!=GLFW_RELEASE)manager.CatalogueKey(key,action,mods);
        return;
    }
    if(action==GLFW_RELEASE){
        if(manager.pilotLooking&alt){
            manager.pilotLooking&=~alt;
            if(!manager.pilotLooking)manager.EndPilotLook();
        }
        if(control && glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)!=GLFW_PRESS &&
           glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)!=GLFW_PRESS)manager.cameraLift.descend=-1;
        if(key==GLFW_KEY_SPACE && manager.cameraLift.ReleaseSpace(glfwGetTime()) &&
           manager.FreeSpaceCamera() && !manager.WorldClockLocked()){
            manager.simulationPlaying=!manager.simulationPlaying;
            manager.RefreshPanel();
            manager.UpdateTitle();
        }
    }
    if(action==GLFW_PRESS && (mods&GLFW_MOD_CONTROL) &&
       (key==GLFW_KEY_LEFT_BRACKET || key==GLFW_KEY_RIGHT_BRACKET || key==GLFW_KEY_V ||
        key==GLFW_KEY_J || key==GLFW_KEY_M || key==GLFW_KEY_R))manager.cameraLift.descend=-1;
    if(manager.propImport.model){
        if(action==GLFW_PRESS && (enter || key==GLFW_KEY_ESCAPE))
            manager.PropAction(enter?PropPanel::confirm:PropPanel::cancel);
        return;
    }
    if(key==GLFW_KEY_Y && action==GLFW_RELEASE)manager.leaveSeatStart=-1;
    if(manager.InteractionView() && key==GLFW_KEY_F && action==GLFW_RELEASE){
        const bool shortPress=!manager.interactionClicked && !manager.interactionChoice.scrolled &&
            glfwGetTime()-manager.shipFocusStart<.30;
        if(!manager.shipFocus){
            manager.EndShipFocus();
            if(shortPress && !manager.EditingText() && !manager.RescueBusy()){
                if(manager.fallingSuit.Active()){
                    if(!manager.OpenNearbyDoor() && !manager.BoardFromSpace(true))
                        manager.ShowStatusToast("Approach the aft hatch to board");
                }else manager.BoardNearby(true);
            }
            return;
        }
        if(manager.surfacePad.focused || manager.passengerPanelDeck){manager.EndShipFocus();return;}
        if(manager.companionPanel.open || manager.socialPanel.open){manager.EndShipFocus();return;}
        if(manager.rescue.target<Multiplayer::MaxPlayers){manager.EndShipFocus();return;}
        if(manager.reader.focus<Multiplayer::MaxShips){
            const auto ship=manager.reader.focus;
            manager.EndShipFocus();
            if(shortPress)manager.ScanReader(ship);
            return;
        }
        if(manager.vehicleFocus.model>=0){
            manager.FinishVehicleFocus(shortPress);
            return;
        }
        if(manager.itemFocus){
            manager.EndShipFocus();
            const auto& item=manager.surfaceVehicles[cargoSlot];
            if(shortPress)manager.UseItemControl(!item.held?ShipAction::GrabItem:
                SharedProp::IsId(item.model)?ShipAction::DropItem:ShipAction::StowItem);
            return;
        }
        if(manager.concourse.Inside() || manager.eva.active || manager.stationMode!=StationMode::Off){
            manager.EndShipFocus();
            if(shortPress){
                if(manager.concourse.Inside()){
                    if(manager.NearbyGame()<0)manager.StationKey(GLFW_KEY_E,0);
                }
                else if(!manager.AtStationConsole())manager.InteractEndurance();
            }
            return;
        }
        const bool tap=manager.pilot.Active() && manager.cabin.walking && shortPress && manager.NearbyGame()<0;
        const auto target=tap?manager.ShipControls(false,true):ShipAction::None;
        manager.EndShipFocus();
        if(tap && (manager.UseStationAirlock() || manager.CallPortLift()))return;
        manager.UseShipControl(target);
        return;
    }
    const bool suitToggle=key==GLFW_KEY_V && mods==(GLFW_MOD_CONTROL|GLFW_MOD_ALT);
    if(manager.spawnMenu.open){
        if(!suitToggle && (key<=GLFW_KEY_LAST || key==1460)){manager.SpawnKey(key,action,mods);return;}
        manager.CloseSpawnMenu();
    }
    if(manager.placement.Active() && action==GLFW_PRESS){
        if(key==GLFW_KEY_ESCAPE){manager.CancelPlacement();return;}
        if(enter || key==GLFW_KEY_TAB || key==GLFW_KEY_I || key==GLFW_KEY_F ||
           (key>=GLFW_KEY_F1 && key<=GLFW_KEY_F10) ||
           key==GLFW_KEY_E || key==GLFW_KEY_M || key==GLFW_KEY_P || key==GLFW_KEY_Q ||
           (key>=GLFW_KEY_1 && key<=GLFW_KEY_6) || key>GLFW_KEY_LAST)
            manager.CancelPlacement();
    }
    if((manager.typingChat || manager.shipNameEditor.Open()) && key<=GLFW_KEY_LAST){
        auto& editor=manager.shipNameEditor;
        auto& draft=editor.Open()?editor.draft:manager.chatDraft;
        if(key==GLFW_KEY_BACKSPACE && action!=GLFW_RELEASE && !draft.empty()){
            auto at=draft.size()-1;
            while(at && (draft[at]&0xc0)==0x80)--at;
            draft.resize(at);
        }
        if(editor.Open()){
            if(action!=GLFW_PRESS)return;
            if(key==GLFW_KEY_DELETE)draft.clear();
            if(enter && manager.ShipNameEditorValid()){
                if(!manager.session.RenameShip(editor.ship,draft)){
                    manager.ShowStatusToast("Unable to save ship name   Check the name and try again");
                    manager.nextFlightStatus=glfwGetTime()+1.6;
                    return;
                }
                const auto name=manager.session.ShipNickname(editor.ship);
                manager.ShowStatusToast(name.empty()?"Default ship name restored":"Ship renamed to "+name);
                manager.nextFlightStatus=glfwGetTime()+1.6;
            }
            if(enter || key==GLFW_KEY_ESCAPE)editor={};
            return;
        }
        if(action==GLFW_PRESS && (enter || key==GLFW_KEY_ESCAPE)){
            unsigned teleportPlayer=0;
            // Keep the party route outside the editable text so backspacing
            // cannot turn a private message into a session broadcast.
            if(enter && draft.find_first_not_of(' ')!=std::string::npos &&
               (manager.partyDraft || !manager.SubmitWeatherCommand(draft))){
                if(!manager.session.Active()){
                    manager.ShowStatusToast(std::string(weatherUsage)+"\n"+auroraUsage);
                    manager.speedToastUntil=glfwGetTime()+4;
                }else if(!manager.session.SubmitChat(manager.partyDraft?"/p "+draft:draft,teleportPlayer)){
                    manager.ShowStatusToast("Chat unavailable or invalid message");return;
                }
            }
            draft.clear();manager.typingChat=manager.partyDraft=false;
            if(teleportPlayer)manager.MeetPlayer(teleportPlayer);
        }
        return;
    }
    if(action==GLFW_PRESS && manager.engineMenu.Open()){
        if(key==GLFW_KEY_SPACE || control)return;
        int command=0;
        if(manager.engineMenu.Key(key,command)){
            if(command)manager.HandleInterfaceCommand(command,0);
            return;
        }
    }
    if(action!=GLFW_PRESS)return;
    // Dispatch before inventory, station, seat and EVA handlers can consume the exit.
    if(key==AstronautCommand || key==LeaveAstronautCommand ||
       (suitToggle && !manager.mainMenu.Visible())){
        if(manager.MarketLocked()){manager.ShowStatusToast("Wait for the pending sale");return;}
        if(!manager.InPlayerMode()){
            if(key==LeaveAstronautCommand)return;
            if(manager.flight.active)manager.CancelSystemFlight();
        }
        manager.ToggleAstronaut();
        manager.UpdateTitle();
        return;
    }
    if(manager.vitalHud.open){
        if(key==GLFW_KEY_H || key==GLFW_KEY_ESCAPE || key==GLFW_KEY_I){
            manager.SetInventoryOpen(false);
            if(key==GLFW_KEY_I)manager.SetInventoryOpen(true);
        }
        return;
    }
    if(key==GLFW_KEY_H && !mods && manager.InPlayerMode() && !manager.mainMenu.Visible() &&
       !manager.EditingText() && !manager.engineMenu.Open()){
        manager.EndShipFocus();
        manager.SetInventoryOpen(true);
        manager.vitalHud={true};
        return;
    }
    // At an occupied helm I operates the ship's special equipment. The same
    // key still opens the backpack when walking or sitting as a passenger.
    const bool helmShortcut=key==GLFW_KEY_I && manager.pilot.Active() && manager.AtFlightControls() &&
        (manager.carrierHull || Multiplayer::MineralCapacity(manager.shipVariant) ||
         manager.shipVariant==Multiplayer::ShrikeHull);
    if(key==AppearanceCommand || (key==GLFW_KEY_I && !helmShortcut && !manager.inventoryOpen && !mods &&
       manager.InPlayerMode() && !manager.mainMenu.Visible() && manager.concourse.kiosk<0)){
        manager.EndShipFocus();
        manager.modPanel.model=-1;
        manager.SetInventoryOpen(true);
        manager.appearance.Select(key==AppearanceCommand?Appearance::Body:Appearance::Inventory);
        return;
    }
    if(manager.inventoryOpen && !manager.modPanel.Open() && manager.appearance.page!=Appearance::Inventory){
        if(key==GLFW_KEY_ESCAPE || key==GLFW_KEY_I)manager.SetInventoryOpen(false);
        else if(enter)manager.ApplyAppearance();
        return;
    }
    if(key==CommsCommand || (key==GLFW_KEY_F12 && !mods)){
        auto& enabled=manager.session.commsEnabled;
        enabled=!enabled;
        manager.engineMenu.Check(CommsCommand,enabled);
        manager.ShowStatusToast(enabled?"Boarding announcements on":"Silent boarding   Party chat stays on");
        return;
    }
    if(key==VisorCommand || (key==GLFW_KEY_V && mods==GLFW_MOD_ALT)){
        manager.SetVisorRaised(!manager.astronaut.visorRaised);
        manager.ShowStatusToast(manager.astronaut.visorRaised?"Visor raised":"Visor lowered");
        return;
    }
    // Shift+V only relinquishes a helm.
    if(key==GLFW_KEY_V && (mods&GLFW_MOD_SHIFT) && !manager.pilot.Active() && !manager.AtStationHelm())return;
    if(manager.StationKey(key,mods))return;
    if(mods==GLFW_MOD_ALT && (key==GLFW_KEY_Y || key==GLFW_KEY_N) &&
       manager.dockNotice.displayed.token && manager.DockNoticeVisible()){
        manager.EndShipFocus();
        manager.ReplyToDock(manager.dockNotice.displayed,key==GLFW_KEY_Y);
        return;
    }
    // Don't drop a pending sale by changing vehicle or leaving the suit
    // between the request and its receipt. Movement and chat stay live.
    if(manager.MarketLocked() && (key==GLFW_KEY_E || key==GLFW_KEY_P || key==1447 ||
       key==GLFW_KEY_M || key==1459 || (key==GLFW_KEY_V && (mods&GLFW_MOD_SHIFT)) ||
       key==GLFW_KEY_F10 || key==3030 || key==GLFW_KEY_G || key==GLFW_KEY_HOME ||
       key==GLFW_KEY_F8 || (key>=700 && key<=710))){
        manager.ShowStatusToast("Wait for the pending sale");
        return;
    }
    if(manager.inventoryOpen){
        manager.inventoryHud.pressed=-1;
        if(manager.modPanel.Open()){
            if(key==GLFW_KEY_UP || key==GLFW_KEY_DOWN)manager.ScrollMods(key==GLFW_KEY_UP?1:-1);
            else if(key==GLFW_KEY_SPACE && manager.modPanel.model!=GearMods::butterfly)
                manager.SwitchMod(manager.modPanel.selected);
            else if(key==GLFW_KEY_SPACE)manager.ToggleMod(manager.modPanel.selected);
            else if(enter)manager.ToggleMod(manager.modPanel.selected);
            else if(key==GLFW_KEY_I)manager.modPanel.model=-1;
            else if(key==GLFW_KEY_N || key==GLFW_KEY_ESCAPE || key==GLFW_KEY_TAB)manager.SetInventoryOpen(false);
            if(key!=GLFW_KEY_TAB)return;
        }else if(key==GLFW_KEY_N && !mods && manager.HandViewModel()>=0){
            manager.OpenMods();return;
        }
        if(key==GLFW_KEY_I || key==GLFW_KEY_ESCAPE){manager.SetInventoryOpen(false);return;}
        if(key==GLFW_KEY_E){
            manager.UseItemControl(manager.surfaceVehicles[cargoSlot].held?ShipAction::DropItem:ShipAction::GrabItem);
            return;
        }
        if(key==GLFW_KEY_TAB || key==GLFW_KEY_F10)manager.SetInventoryOpen(false);
        else if(key==GLFW_KEY_Q || (key>=GLFW_KEY_1 && key<=GLFW_KEY_6)){
            manager.UseInventory(key==GLFW_KEY_Q?-1:key-GLFW_KEY_1);return;
        }else return;
    }
    if(manager.pilot.Active() && manager.cabin.grand && !mods && key>=GLFW_KEY_1 && key<=GLFW_KEY_7 &&
       (manager.cabin.AtSkyLift() || manager.cabin.AtLift())){
        auto& cabin=manager.cabin;
        const int destination=key-GLFW_KEY_0;
        const bool high=cabin.AtSkyLift();
        const int here=cabin.CruiseLevel();
        const bool serves=high?destination<=4:
            ((here==4 || here==6) && destination==7) || (here==7 && (destination==4 || destination==6));
        if(destination==here)manager.ShowStatusToast(ExplorerInteraction::LiftStop(here));
        else if(!serves)manager.ShowStatusToast(high?"Change at the promenade for the passenger lift":
            "Use the passenger lift for the lobby and floors 1 to 3");
        else if(destination==3 && !manager.session.CrewAccess(manager.ShipOwner())){
            manager.ShowStatusToast("Crew & boardroom   Join the ship owner's party");
            manager.nextFlightStatus=glfwGetTime()+1.6;
        }
        else if(!manager.RescueBusy() && manager.LiftAvailable(high?ExplorerCabin::skyCar:ExplorerCabin::crewCar) &&
                cabin.SelectDeck(destination)){
            manager.nextFlightStatus=0;
            manager.sceneCacheValid=false;
        }
        return;
    }
    if(manager.pilot.Active() && manager.cabin.AtDjBooth() && !mods && key>=GLFW_KEY_1 && key<=GLFW_KEY_6){
        const auto id=manager.ShipOwner();
        if(id>=Multiplayer::MaxShips || !manager.ShipAllowed(id)){
            manager.ShowStatusToast("DJ booth   Ship access required");return;
        }
        const int cmd=key-GLFW_KEY_0;
        const bool ok=manager.session.Active()?manager.session.ClubCommand(id,cmd):
            manager.offlineMusic[id].Command(cmd);
        manager.ShowStatusToast(!ok?"DJ booth   Queue unavailable":cmd==6?"Queue cleared":
            cmd==5?"Skipped track":std::string("Queued   ")+Disco::names[cmd]);
        manager.nextFlightStatus=glfwGetTime()+1.2;
        return;
    }
    if(manager.InteractionView()){
        if(alt || control || key==GLFW_KEY_SPACE || key==GLFW_KEY_LEFT_SHIFT || key==GLFW_KEY_RIGHT_SHIFT ||
           key==GLFW_KEY_W || key==GLFW_KEY_A || key==GLFW_KEY_S || key==GLFW_KEY_D)return;
        manager.EndShipFocus();
        if(key==GLFW_KEY_ESCAPE)return;
    }
    if(manager.ReaderKey(key,mods))return;
    if(manager.PodKey(key))return;
    if(key==1488 || (key==GLFW_KEY_V && mods==GLFW_MOD_CONTROL)){
        if(manager.driving){manager.ShowStatusToast("E   Leave your seat to change suits");return;}
        using Style=AstronautMesh::Style;
        const unsigned next=(unsigned(manager.astronaut.style)+1)%unsigned(Style::Count);
        manager.astronaut.style=Style(next);
        manager.SyncSuitEquipment();
        manager.sceneCacheValid=false;
        manager.ShowStatusToast(std::string("Astronaut   ")+AstronautMesh::styles[next]+"   Ctrl+V to change");
        return;
    }
    // GLFW's character callback supplies the leading slash of the command.
    if(key==GLFW_KEY_SLASH && !mods && !manager.session.Active() &&
       !manager.mainMenu.Visible() && !manager.quantumMode && !manager.EditingText()){
        manager.chatDraft.clear();
        manager.partyDraft=false;
        manager.typingChat=true;
        return;
    }
    if((key==1446 || key==PartyChatCommand || (enter && manager.session.Active())) &&
       !manager.mainMenu.Visible() && !manager.quantumMode){
        if(!manager.session.ChatReady() && !manager.session.Connected())manager.ShowStatusToast("Waiting for connection");
        else if(!manager.typingChat){
            const bool party=key==PartyChatCommand || (enter && (mods&GLFW_MOD_SHIFT));
            // A prop preview can suspend a draft. Never reopen it in another channel.
            if(manager.partyDraft!=party)manager.chatDraft.clear();
            manager.partyDraft=party;
            manager.typingChat=true;
        }
        return;
    }
    manager.sceneCacheValid=false;
#ifdef _WIN32
    if (key == GLFW_KEY_F11) { manager.ToggleFullscreen(); return; }
#endif
    if (key == GLFW_KEY_F10 || key == 3030) { manager.OpenMainMenu(); return; }
    if (manager.mainMenu.Visible()) return;
    if((key==GLFW_KEY_SPACE || control) && manager.FreeSpaceCamera()){
        if(control)manager.cameraLift.PressControl(glfwGetTime());
        else manager.cameraLift.PressSpace(glfwGetTime(),!manager.WorldClockLocked());
        return;
    }
    if(!manager.inStarSystem && !manager.showBlackHole && !manager.quantumMode){
        if(key==GLFW_KEY_I){
            manager.modelPhysics.Toggle(currentModelVertices);
            manager.ShowStatusToast(manager.modelPhysics.Active()?"Rigid body   J impulse   I reset":"Model viewer");
            return;
        }
        if(key==GLFW_KEY_J && !mods && manager.modelPhysics.Active()){
            manager.modelPhysics.Kick(cameraFront);
            return;
        }
    }
    if((key==GLFW_KEY_J && (mods&GLFW_MOD_CONTROL)) || key==1444){manager.MeetPlayer();return;}
#ifdef _WIN32
    if(key>=1456 && key<=1458 && manager.session.DirectHost()){
        if(key==1458){
            unsigned target=0;
            if(manager.session.SubmitChat("/players",target))manager.chatUntil=glfwGetTime()+9;
            return;
        }
        std::string value;
        if(key==1457)value=manager.consoleInternet;
        else if(const auto local=manager.session.LocalAddresses();!local.empty())value=local.front();
        if(value.empty()){manager.ShowAddressDialog(false);return;}
        glfwGetError(nullptr);
        glfwSetClipboardString(window,value.c_str());
        manager.ShowStatusToast(glfwGetError(nullptr)==GLFW_NO_ERROR?"Server address copied":"Clipboard busy");
        return;
    }
    if(key==1454 || key==1455 || (key==1440 && manager.session.DirectHost())){
        manager.ShowAddressDialog(key==1455);
        return;
    }
#endif
    if(key>=1440 && key<=1445){
        auto& session=manager.session;
        bool ok=true;
        if(key==1440)ok=session.Host() || session.Host(0);
        if(key==1441){
            const char* address=glfwGetClipboardString(window);
            ok=address && session.Join(address);
        }
        if(key==1442)ok=session.Steam();
        if(key==1443)ok=session.Invite();
        if(key==1445)session.Leave();
        if(key!=1443 && (ok || !session.Active()))manager.SessionChanged();
        manager.ShowStatusToast(ok?session.Status():key==1441?"Copy an IPv4 address or IPv4:port before joining":
            key==1440?"Cannot open a UDP and TCP port":"Requires Steamworks build and Steam overlay");
#ifdef _WIN32
        if(ok && key==1440)manager.ShowAddressDialog(false);
#endif
        manager.UpdateTitle();return;
    }
    if(alt && manager.VehicleLookAvailable() && !manager.zoomDragging){
        if(!manager.pilotLooking){
            if(manager.pilot.Active() && !manager.cabin.walking)manager.pilot.steering={};
            manager.pilotLookGrabbed=!manager.mouseCaptured;
            if(manager.pilotLookGrabbed)manager.SetMouseCaptured(true);
        }
        manager.pilotLooking|=alt;
        return;
    }
    if(key==ShipGearCommand || (key==GLFW_KEY_G && mods==GLFW_MOD_SHIFT && manager.pilot.Active())){
        if(!manager.pilot.Active() || manager.cabin.walking || manager.replica)
            manager.ShowStatusToast("Take flight control to operate the landing gear");
        else manager.UseShipControl(ShipAction::Gear);
        return;
    }
    if(manager.flight.Piloted()){
        const bool cruise=manager.flight.drive==SystemFlight::Drive::FTL;
        const bool walking=cruise && manager.cabin.walking;
        if(key==GLFW_KEY_G){
            if(manager.flight.drive==SystemFlight::Drive::Assisted)manager.EngageFTL();
            return;
        }
        if(key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT) && !walking){
            manager.cockpitView=!manager.cockpitView;
            manager.flightView.startFov=manager.flightView.endFov=manager.cockpitView?73.f:54.f;
            return;
        }
        if(key==GLFW_KEY_ESCAPE){
            manager.CancelSystemFlight();manager.ShowStatusToast("Flight cancelled");return;
        }
        if(!walking && (key==GLFW_KEY_W || key==GLFW_KEY_A || key==GLFW_KEY_S || key==GLFW_KEY_D)){
            manager.CancelSystemFlight();
        }else if(key==GLFW_KEY_P || key==1447 || key==GLFW_KEY_Z ||
                 (key==GLFW_KEY_D && (mods&GLFW_MOD_ALT)) || (key==GLFW_KEY_I && manager.carrierHull)){
            manager.ShowStatusToast("Ship sealed during FTL");return;
        }else if(!walking && !(cruise && (key==GLFW_KEY_Y || key==GLFW_KEY_F || key==GLFW_KEY_V)))
            return;
    }else if(manager.flight.active && (key==GLFW_KEY_ESCAPE || key==GLFW_KEY_W || key==GLFW_KEY_A ||
        key==GLFW_KEY_S || key==GLFW_KEY_D || key==GLFW_KEY_R || key==GLFW_KEY_F ||
        key==GLFW_KEY_Q || key==GLFW_KEY_E || key==GLFW_KEY_V || key==GLFW_KEY_L ||
        key==GLFW_KEY_H || key==GLFW_KEY_HOME || key==GLFW_KEY_T || key==GLFW_KEY_F8 ||
        (key>=700 && key<=710))){
        manager.CancelSystemFlight();
        if(key==GLFW_KEY_ESCAPE){manager.ShowStatusToast("Flight cancelled");return;}
    }
    if((key==GLFW_KEY_K && !(mods&~GLFW_MOD_SHIFT)) || key==FlashlightMenuCommand){
        manager.flashlightEnabled=!manager.flashlightEnabled;
#ifdef _WIN32
        manager.engineMenu.Check(FlashlightMenuCommand,manager.flashlightEnabled);
#endif
        manager.ShowStatusToast(manager.astronaut.active?(manager.flashlightEnabled?"Helmet lights on":"Helmet lights off"):
            (manager.flashlightEnabled?"Flashlight on":"Flashlight off"));
        return;
    }
    if(key>=FlashlightBrightnessCommand && key<FlashlightReachCommand){
        manager.flashlightBrightness=key-FlashlightBrightnessCommand;
#ifdef _WIN32
        manager.engineMenu.Radio(FlashlightBrightnessCommand,FlashlightReachCommand-1,key);
#endif
        manager.ShowStatusToast("Flashlight brightness "+std::to_string(flashlightPowerPercent[manager.flashlightBrightness])+"%");
        return;
    }
    if(key>=FlashlightReachCommand && key<FlashlightReachCommand+static_cast<int>(flashlightMetres.size())){
        manager.flashlightReach=key-FlashlightReachCommand;
#ifdef _WIN32
        manager.engineMenu.Radio(FlashlightReachCommand,
            FlashlightReachCommand+static_cast<int>(flashlightMetres.size())-1,key);
#endif
        const auto reach=flashlightMetres[manager.flashlightReach]
            *std::sqrt(flashlightPowerPercent[manager.flashlightBrightness]*.01f);
        manager.ShowStatusToast("Flashlight reach "+std::to_string(static_cast<int>(std::lround(reach)))+" m at 0.25 lux in air");
        return;
    }
    if(key==FlashlightAdaptiveCommand || key==FlashlightStaticCommand){
        manager.flashlightAdaptive=key==FlashlightAdaptiveCommand;
#ifdef _WIN32
        manager.engineMenu.Radio(FlashlightAdaptiveCommand,FlashlightStaticCommand,key);
#endif
        manager.ShowStatusToast(manager.flashlightAdaptive?"Adaptive flashlight beam":"Static flashlight beam");
        return;
    }
    if(key==ShipMarkersCommand || (key==GLFW_KEY_M && mods==GLFW_MOD_CONTROL)){
        manager.ToggleShipMarkers();
        return;
    }
    if(key==HideGeneratedCommand){
        manager.ToggleGeneratedObjects();
        return;
    }
    if(key==EnvironmentalAudioMenuCommand){
        manager.environmentAudioEnabled=!manager.environmentAudioEnabled;
        manager.environmentAudio.MuteEffects(!manager.environmentAudioEnabled);
        manager.audioSampleElapsed=.08f;
        if(!manager.environmentAudioEnabled)manager.environmentAudio.Set({});
#ifdef _WIN32
        manager.engineMenu.Check(EnvironmentalAudioMenuCommand,manager.environmentAudioEnabled);
#endif
        manager.ShowStatusToast(manager.environmentAudioEnabled?"Environmental audio on":"Environmental audio off");
        return;
    }
    if(key==WeatherMenuCommand){
        manager.SetWeatherEnabled(!manager.weatherEnabled);
        if(manager.liveWeather)manager.UpdateLiveWeather(true);
        if(!manager.liveWeather || !manager.weatherEnabled)
            manager.ShowStatusToast(manager.weatherEnabled?"Weather on":"Weather off");
        return;
    }
#ifdef RENDER_ENGINE_DX12
    if(key==RayTracingMenuCommand){
        const bool enabled=NativeDX12::SetHardwareRays(!NativeDX12::HardwareRaysEnabled());
        if(enabled){
            manager.rasterQuality=RasterQuality{manager.shadowQuality,manager.blackHoleResolution,manager.blackHole.RayBudget()};
            manager.blackHoleResolution=blackHoleScales.back();
            manager.blackHole.SetRayBudget(rayBudgets.back());
            manager.SetShadowQuality(ShadowQuality::High);
        }else if(manager.rasterQuality){
            const auto saved=*manager.rasterQuality;
            manager.rasterQuality.reset();
            manager.blackHoleResolution=saved.resolution;
            manager.blackHole.SetRayBudget(saved.rayBudget);
            manager.SetShadowQuality(saved.shadows);
        }
        manager.blackHole.SetAdaptiveSkyQuality(!enabled && manager.adaptiveBlackHoleQuality);
        manager.UpdatePerformanceMenu();
        manager.RefreshPanel();
        manager.engineMenu.Check(RayTracingMenuCommand,enabled);
        manager.engineMenu.Radio(1350,1354,
            1350+static_cast<unsigned>(NativeDX12::GetDlssMode()));
        manager.ShowStatusToast(enabled?"Hardware ray tracing on  |  High shadows and full shader quality":"Screen-space reflections on");
        return;
    }
    if(key>=1350 && key<=1354){
        NativeDX12::SetDlssMode(static_cast<NativeDX12::DlssMode>(key-1350));
        manager.engineMenu.Radio(1350,1354,key);
        manager.UpdatePerformanceMenu();
        manager.ShowStatusToast(key==1350?"DLSS off":NativeDX12::DlssStatus());
        return;
    }
#endif
    if((manager.InPlayerMode() || manager.interiorVehicle) &&
       ((key>=1370 && key<=1372) || key==GLFW_KEY_LEFT_BRACKET || key==GLFW_KEY_RIGHT_BRACKET))return;
    if(key==1370 || key==1371 || key==1372){manager.SetMagnitudeLimit(key==1371?7.f:manager.limitingMagnitude+(key==1370?-.2f:.2f));return;}
    if((mods&GLFW_MOD_CONTROL) && (key==GLFW_KEY_LEFT_BRACKET || key==GLFW_KEY_RIGHT_BRACKET)){manager.SetMagnitudeLimit(manager.limitingMagnitude+(key==GLFW_KEY_LEFT_BRACKET?-.2f:.2f));return;}
    if(key==1326 || key==1327){manager.starSystem.SetStellarCorona(key==1326);manager.blackHole.SetStellarCorona(key==1326);return;}
    if(key==1202 || key==1203){manager.optics.SetAutoExposure(key==1202);manager.sceneCacheValid=false;manager.UpdateTitle();return;}
    if(key==1204 || key==1205){manager.optics.SetBlackHoleVisibility(key==1204);return;}
    if(key==1223 || key==1224){manager.optics.SetReferenceGlare(key==1223);return;}
    if(key==1324 || key==1325){
        manager.starSystem.SetWarmStellarColor(key==1324);
        manager.blackHole.SetWarmStellarColor(key==1324);
        return;
    }
    if(key==1320 || key==1321){
        manager.starSystem.SetStellarActivity(key==1321);
        manager.blackHole.SetStellarActivity(key==1321);
        return;
    }
    if(key==1322){
        if(manager.inStarSystem){
            manager.starSystem.SetStellarActivity(true);
            manager.starSystem.TriggerStellarFlare(manager.simulationTime);
        }else{
            manager.blackHole.SetStellarActivity(true);
            manager.blackHole.TriggerStellarFlare(manager.simulationTime);
        }
        return;
    }
    if((key>=1300 && key<=UnlimitedFpsCommand) || (key>=1310 && key<=1312) || (key>=1340 && key<=1342)){
        if(manager.rasterQuality && (key==1303 || key>=1310))return;
        if(key<=UnlimitedFpsCommand){
            const bool unlimited=key==UnlimitedFpsCommand;
            if(unlimited!=(manager.frameLimit==0)){
#ifdef RENDER_ENGINE_DX12
                NativeDX12::SetSceneSwapInterval(unlimited?0:1);
#else
                glfwSwapInterval(unlimited?0:1);
#endif
            }
            if(key==1303){
                manager.frameLimit=frameLimits.front();
                manager.blackHoleResolution=blackHoleScales.front();
            }else manager.frameLimit=unlimited?0:frameLimits[key-1300];
        }else if(key<=1312)manager.blackHoleResolution=blackHoleScales[key-1310];
        else{
            manager.blackHole.SetRayBudget(rayBudgets[key-1340]);
            manager.RefreshPanel();
        }
#ifdef _WIN32
        manager.UpdatePerformanceMenu();
#endif
        return;
    }
    if(key>=1330 && key<=1333){
        const double values[]={0,.5,.8,.98};manager.blackHole.SetSpin(values[key-1330]);manager.RefreshPanel();return;
    }
    if(key>=1343 && key<=1347){
        const double fractions[]={0,.25,.50,.75,.90};
        manager.blackHole.SetChargeFraction(fractions[key-1343]);
#ifdef _WIN32
        manager.engineMenu.Radio(1343,1347,key);
#endif
        std::ostringstream label;
        label<<"Gargantua charge |Q/M| "<<std::fixed<<std::setprecision(3)<<manager.blackHole.Charge();
        manager.ShowStatusToast(label.str());
        manager.RefreshPanel();return;
    }
    if(key>=1220 && key<=1222){manager.lensFlareStrength=key==1220?0:key==1221?.45f:1;return;}
    if (key == GLFW_KEY_F9) { manager.SetMouseCaptured(false);manager.controlsPanel.Toggle();return; }
    if(key==GLFW_KEY_F3 || key==1360 || key==1361){
        manager.OpenNavigation((mods&GLFW_MOD_SHIFT) || key==1361?NavigationPanel::Mode::Nearby:NavigationPanel::Mode::Finder);return;
    }
    if(key==GLFW_KEY_F1){
        if(mods&GLFW_MOD_SHIFT){manager.showWireframe=!manager.showWireframe;glPolygonMode(GL_FRONT_AND_BACK,manager.showWireframe?GL_LINE:GL_FILL);}
        else manager.OpenNavigation(NavigationPanel::Mode::Overview);return;
    }
    if ((key == GLFW_KEY_F2 && (mods & GLFW_MOD_SHIFT)) || key == 1362) {
        manager.scenePanel.ToggleInformation(); manager.ResizeInterface(); return;
    }
    if (key == GLFW_KEY_F2) { manager.trajectories=!manager.trajectories; return; }
    if (key == GLFW_KEY_F5) { manager.SetMouseCaptured(false);manager.RefreshObjectEditor();manager.objectEditor.Toggle();return; }
    if (manager.quantumMode) {
        if (key==GLFW_KEY_SPACE) manager.quantumPlaying=!manager.quantumPlaying;
        else if ((key==GLFW_KEY_R && (mods&GLFW_MOD_CONTROL)) || key==703) manager.quantum.Select(manager.quantum.Selected());
        else if (key==GLFW_KEY_COMMA) manager.quantumRateIndex=glm::max(0,manager.quantumRateIndex-1);
        else if (key==GLFW_KEY_PERIOD) manager.quantumRateIndex=glm::min(4,manager.quantumRateIndex+1);
        else if (key==GLFW_KEY_HOME) {
            cameraPos={0,0,manager.quantum.ViewDistance()};cameraFront={0,0,-1};cameraUp={0,1,0};
        }
        manager.UpdateTitle();
        return;
    }
    const bool onFoot=manager.astronaut.active || manager.fallingSuit.Active() ||
        (manager.pilot.Active() && manager.cabin.FreeToFly()) ||
        manager.stationMode==StationMode::Walking;
    if(key==GLFW_KEY_M && (mods==0 || mods==GLFW_MOD_ALT) && manager.SuitMapAvailable()){
        auto& map=manager.suitMap;
        if(!map.visible)map.system=manager.fallingSuit.Active()?
            manager.fallingSuit.body<0 || manager.fallingSuit.body==Multiplayer::StellarBody:
            manager.pilot.Active() && manager.pilot.body==Multiplayer::StellarBody;
        if(mods==GLFW_MOD_ALT){map.system=!map.system;map.visible=true;}
        else map.visible=!map.visible;
        map.refresh=0;
        manager.sceneCacheValid=false;
        return;
    }
    const bool switchView=key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT);
    if(manager.pilot.Active() && manager.cabin.liftTime>0 && !switchView && key!=GLFW_KEY_F){
        if(!manager.cabin.Climbing() && !manager.cabin.PassengerRide() &&
           (key==GLFW_KEY_SPACE || key==GLFW_KEY_J))manager.cabin.suit.Jump();
        return;
    }
    if(manager.pilot.Active() && key==GLFW_KEY_C && mods==GLFW_MOD_ALT){
        manager.ToggleCentrifuge();return;
    }
    if(manager.pilot.Active() && manager.shipVariant==Multiplayer::EnduranceHull){
        if(key==GLFW_KEY_E && manager.cabin.RingLift() && !manager.AtStationAirlock() &&
           !manager.PortLiftAvailable()){manager.TransferRing();return;}
        if(manager.cabin.ring.aboard){
            if((key==GLFW_KEY_E || key==GLFW_KEY_SPACE || key==GLFW_KEY_J) &&
               (manager.cabin.amenities.Sleeping() || manager.cabin.seatTime>0 ||
                (key==GLFW_KEY_E && manager.cabin.ring.BunkPair()>=0))){
                manager.UseRingBunk((mods&GLFW_MOD_SHIFT)!=0);
                return;
            }
            if(key==GLFW_KEY_F && (!manager.CanHandleEquipment() || (mods&GLFW_MOD_SHIFT))){
                if(!manager.zoomDragging)manager.BeginShipFocus();
                return;
            }
            if(key==GLFW_KEY_E && manager.cabin.ring.AtGalley()){
                if(!manager.ShipAllowed(manager.ShipOwner()))manager.ShowStatusToast("Crew clearance required");
                else if(!manager.cabin.amenities.Busy() && !manager.RescueBusy() && !manager.surfaceVehicles[cargoSlot].held){
                    if(!manager.CheckMouthAccess())return;
                    manager.cabin.amenities.active=(mods&GLFW_MOD_SHIFT)?LuxuryMesh::Strawberry:LuxuryMesh::Orange;
                    manager.nextFlightStatus=0;
                }
                return;
            }
            if(key==GLFW_KEY_SPACE || key==GLFW_KEY_J){
                if(manager.DeckAcceleration().y<=-.04f)manager.cabin.suit.Jump();
                return;
            }
            if(key==GLFW_KEY_E || key==GLFW_KEY_X || key==GLFW_KEY_P ||
               key==GLFW_KEY_Y || key==GLFW_KEY_I){
                manager.ShowStatusToast("Return to the amber transfer bay   E   Flight deck");return;
            }
        }
    }
    if(key==1461 || (key==GLFW_KEY_C && onFoot)){
        if(!onFoot || manager.driving){manager.ShowStatusToast("Leave the seat to use the backpack");return;}
        if(!manager.astronaut.Helmeted()){
            manager.ShowStatusToast("Equip a space suit to use EVA");
            manager.nextFlightStatus=glfwGetTime()+1.8;
            return;
        }
        manager.SetFlightPack(!manager.suitFlight);
        manager.nextFlightStatus=glfwGetTime()+1.8;
        const bool deckBoots=(manager.stationMode==StationMode::Walking && !manager.stationCabin.gravity) ||
            manager.CabinBootsAllowed();
        manager.ShowStatusToast(manager.suitFlight?
            manager.CabinEva() || manager.StationEva()?"EVA   WASD + Space / Ctrl   Q / R roll   E interact":
            manager.fallingSuit.Active() || manager.eva.active?"EVA   WASD + Space / Ctrl   Mouse turn   Q / E roll":
            "Pack armed   EVA in free fall   Automatic descent brake":
            deckBoots?"Pack off   Magnetic boots   Deck priority":
            manager.EvaBootsAllowed() || manager.eva.active?"Pack off   Magnetic boots armed   Approach the hull slowly":
            "Flight pack off   C to enable");
        return;
    }
    if(manager.eva.active || manager.stationMode!=StationMode::Off){
        const bool walking=manager.stationMode==StationMode::Walking;
        if(manager.eva.active && manager.astronaut.Ragdoll()){
            if(key==GLFW_KEY_X){
                manager.astronaut.SetRagdoll(false);
                manager.fieldOfView=manager.astronaut.firstPerson?73.f:54.f;
                manager.sceneCacheValid=false;
                manager.ShowStatusToast("Recovering");
                return;
            }
            if(key==GLFW_KEY_F || key==GLFW_KEY_E || key==1450 ||
               (key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT)))return;
        }
        if(walking && key==GLFW_KEY_X){
            manager.ToggleDeckRagdoll();
            manager.sceneCacheValid=false;
            return;
        }
        if(walking && manager.stationCabin.downed &&
           (key==GLFW_KEY_F || key==GLFW_KEY_E || key==GLFW_KEY_Y || key==1450 ||
            (key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT)))){
            manager.ShowStatusToast("X   Get up first");
            return;
        }
        if(manager.AtStationHelm() && key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT)){
            const bool chase=manager.stationMode==StationMode::Helm;
            manager.stationMode=chase?StationMode::Chase:StationMode::Helm;
            manager.sceneCacheValid=false;
            manager.ShowStatusToast(chase?"Endurance   Chase camera":"Endurance   Cockpit");
            return;
        }
        if(key==GLFW_KEY_F){
            if(!manager.zoomDragging)manager.BeginShipFocus();
            return;
        }
        if(manager.suitFlight && manager.eva.Drifting() && (key==GLFW_KEY_Q || key==GLFW_KEY_E))return;
        if(key==GLFW_KEY_E || key==1450 ||
           (!manager.eva.active && (key==GLFW_KEY_Y || key==GLFW_KEY_V))){
            manager.InteractEndurance();
            return;
        }
        if(manager.AtStationHelm() && (key==GLFW_KEY_U || key==GLFW_KEY_B)){
            manager.stationGesture.Wrist();
            manager.blackHole.Update(manager.simulationTime);
            const bool burn=manager.blackHole.ToggleSpacecraftBurn();
            manager.ShowStatusToast(burn?"Endurance   WASD steer burn   Release for prograde   U coast":"Endurance   Coasting");
            return;
        }
        if((walking || (manager.eva.active && (manager.suitFlight || manager.eva.Drifting()))) &&
           (key==GLFW_KEY_SPACE || key==GLFW_KEY_J))return;
        if(key==GLFW_KEY_P || key==1447){manager.ShowStatusToast("Endurance   F to interact");return;}
    }
    // Do not turn navigation into an implicit exit from a suit, seat or EVA.
    // G at the controls belongs to the ship's flight computer.
    if(key==GLFW_KEY_T && !mods && manager.CanFire()){
        auto& track=manager.fighterView.track;
        if(track.id<Multiplayer::MaxShips)track.pinned=!track.pinned;
        return;
    }
    if(manager.InPlayerMode() && (key==GLFW_KEY_T || key==GLFW_KEY_HOME || key==GLFW_KEY_F8 ||
       (key>=700 && key<=710 && key!=706) ||
       (key==GLFW_KEY_G && (!manager.pilot.Active() || manager.cabin.walking || manager.replica))))return;
    const bool needsSelection=key==GLFW_KEY_G || key==GLFW_KEY_T || key==704 || key==705 ||
        ((key==GLFW_KEY_R || key==GLFW_KEY_F) && (mods&GLFW_MOD_SHIFT) && !manager.pilot.Active() && !manager.astronaut.active);
    if(needsSelection && (manager.inStarSystem || manager.showBlackHole) && !manager.HasSelection()){
        manager.ShowStatusToast("Select an object first");
        return;
    }
    if(manager.interiorVehicle>=2){
        auto& berth=manager.blackHole.berths[manager.interiorVehicle-2];
        if(key==GLFW_KEY_D && mods==GLFW_MOD_ALT){
            if(manager.blackHole.RangersDetached() && !berth.controlled)
                manager.ShowStatusToast("Ranger is on its orbital departure trajectory");
            else if(!berth.Toggle())
                manager.ShowStatusToast("Return within 16 m of the collar at under 2.5 m/s");
            else manager.ShowStatusToast(berth.phase==RangerBerth::Releasing?"Ranger   Releasing clamps":"Ranger   Automatic capture");
            manager.nextFlightStatus=glfwGetTime()+1.6;
            return;
        }
        if(berth.controlled && (key==GLFW_KEY_SPACE || control))return;
    }
    if(manager.pilot.Active() && manager.cabin.inPortLift && key!=GLFW_KEY_F)return;
    if(!manager.pilot.Active() && key==GLFW_KEY_D && mods==GLFW_MOD_ALT &&
       (manager.fallingSuit.FreeFlight() || (!manager.astronaut.active && !manager.driving))){
        manager.AdjustStation();return;
    }
    if(manager.pilot.Active() && key==GLFW_KEY_D && (mods&~GLFW_MOD_SHIFT)==GLFW_MOD_ALT){
        manager.ToggleDock((mods&GLFW_MOD_SHIFT)!=0);return;
    }
    if((key==GLFW_KEY_G || key==GLFW_KEY_O || key==GLFW_KEY_X || key==1448 || key==1449) &&
       !manager.cabin.walking && manager.DockEngaged()){
        manager.ShowStatusToast("Alt+D   Release the dock before manoeuvring");return;
    }
    if(key==GLFW_KEY_G && manager.pilot.Active()){
        manager.BeginSystemFlight(manager.navigationSelectionValid?&manager.navigationSelection:nullptr,true,
                                  (mods&GLFW_MOD_CONTROL)!=0);
        return;
    }
    if(key==GLFW_KEY_Z){manager.UndoSpawn();return;}
    if(manager.pilot.Active() && manager.cabin.seatTime>0 &&
       (key==GLFW_KEY_E || key==GLFW_KEY_SPACE || key==GLFW_KEY_J ||
         key==GLFW_KEY_Y || (key==GLFW_KEY_V && !switchView) || key==1450))return;
    if(manager.pilot.Active() && manager.cabin.amenities.Sleeping()){
        if(key==GLFW_KEY_E || key==GLFW_KEY_SPACE || key==GLFW_KEY_J){
            manager.UseAmenity(ShipAction::Sleep);
            return;
        }
        if(key==GLFW_KEY_F){
            if(!manager.zoomDragging)manager.BeginShipFocus();
            return;
        }
    }
    if(key==GLFW_KEY_F && !mods && manager.pilot.Active() && manager.cabin.AtPassengerLift() &&
       !manager.zoomDragging && !manager.RescueBusy() && !manager.cabin.amenities.Busy()){
        // Keep the glass accessible even while carrying a portable item.
        manager.BeginShipFocus();
        manager.passengerPanelDeck=manager.cabin.CruiseLevel();
        return;
    }
    if(key==GLFW_KEY_F && !manager.driving && (manager.astronaut.active || manager.fallingSuit.Active() ||
       (manager.RescueDeck() && !(mods&GLFW_MOD_SHIFT) && manager.CanHandleEquipment()))){
        if(manager.zoomDragging)return;
        if(manager.fallingSuit.Active() && manager.fallingSuit.downed){manager.ShowStatusToast("X   Recover first");return;}
        const double now=glfwGetTime();
        manager.BeginInteractionView();
        manager.contextSearch={true,(mods&GLFW_MOD_SHIFT)!=0,now,now};
        manager.ScanInteractions(now);
        return;
    }
    if(key==GLFW_KEY_F && (mods&GLFW_MOD_SHIFT) && manager.BeginCompanionFocus(true))return;
    if(manager.RescueInput(key,mods))return;
    if(key==GLFW_KEY_F && !manager.zoomDragging && manager.NearbyGame()>=0){
        manager.BeginShipFocus();return;
    }
    if(key==GLFW_KEY_F && manager.BeginSocialFocus())return;
    if(key==GLFW_KEY_F && manager.companionMotion.loose && manager.BeginCompanionFocus(false))return;
    if(manager.astronaut.active && !manager.eva.active){
        if(key==GLFW_KEY_N && !mods && manager.HandViewModel()>=0){manager.OpenMods();return;}
        if(key==GLFW_KEY_N && !(mods&~GLFW_MOD_SHIFT)){manager.CompanionAction((mods&GLFW_MOD_SHIFT)!=0);return;}
        if(key==GLFW_KEY_B){
            const auto& item=manager.surfaceVehicles[cargoSlot];
            if(item.held && PickupMesh::Wardrobe::Supports(item.model)){
                const int option=mods&GLFW_MOD_CONTROL?2:mods&GLFW_MOD_SHIFT?1:0;
                manager.CycleMods(option);
                return;
            }
        }
        if(key==GLFW_KEY_I){manager.SetInventoryOpen(true);return;}
        if(key==GLFW_KEY_Q || (key>=GLFW_KEY_1 && key<=GLFW_KEY_6)){
            manager.UseInventory(key==GLFW_KEY_Q?-1:key-GLFW_KEY_1);return;
        }
    }
    if(key==GLFW_KEY_TAB || key==1460){
        if(manager.driving){manager.ShowStatusToast("E   Leave vehicle before spawning");return;}
        manager.OpenSpawnMenu(key==GLFW_KEY_TAB);return;
    }
    if(key==GLFW_KEY_E && (manager.astronaut.active || manager.driving) &&
       manager.InteractVehicle((mods&GLFW_MOD_SHIFT) && AstronautMesh::Scale(manager.astronaut.style)<1.f))return;
    if(key==GLFW_KEY_F && manager.CarriedCompanion() && manager.BeginCompanionFocus(false))return;
    if(manager.driving){
        if(key==GLFW_KEY_V || key==GLFW_KEY_M || key==GLFW_KEY_P || key==1459){
            manager.ExitVehicle();return;
        }
        if(key==GLFW_KEY_SPACE || key==GLFW_KEY_F || key==GLFW_KEY_R)return;
    }
    if(manager.fallingSuit.Active()){
        if(manager.fallingSuit.downed){
            if(key==GLFW_KEY_X){
                manager.fallingSuit.Recover(manager.cabin);
                manager.fieldOfView=manager.cabin.thirdPerson?54.f:73.f;
                manager.nextFlightStatus=0;
                manager.sceneCacheValid=false;
                return;
            }
            if(key==GLFW_KEY_F || key==GLFW_KEY_E || (key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT))){
                manager.ShowStatusToast("X   Recover first");
                return;
            }
        }
        if(key==GLFW_KEY_E && !mods && manager.OpenNearbyDoor()){
            manager.evaDoorPress=true;
            manager.evaTurn={};
            return;
        }
        if(manager.suitFlight && manager.fallingSuit.CanManeuver() && (key==GLFW_KEY_Q || key==GLFW_KEY_E))return;
        if((key==GLFW_KEY_SPACE || key==GLFW_KEY_J) && manager.fallingSuit.boots.Locked()){
            auto& drop=manager.fallingSuit;
            const auto frame=manager.ShipFrame(drop.body,manager.simulationTime);
            drop.velocity+=glm::transpose(frame)*glm::dvec3(drop.boots.supportUp)*1.5;
            drop.boots.Release();
            manager.nextFlightStatus=0;
            return;
        }
        if(key==GLFW_KEY_E){
            if(!manager.BoardFromSpace(true))manager.ShowStatusToast("Approach the aft hatch to board");
            return;
        }
        if(key==GLFW_KEY_V && !(mods&GLFW_MOD_SHIFT)){
            manager.cabin.thirdPerson=!manager.cabin.thirdPerson;
            manager.fieldOfView=manager.cabin.thirdPerson?54.f:73.f;
            return;
        }
        if(key==GLFW_KEY_SPACE || key==GLFW_KEY_F || key==GLFW_KEY_R)return;
    }
    if(key==GLFW_KEY_M || key==1459){
        manager.CycleVehicle(key==1459 || (mods&GLFW_MOD_SHIFT));return;
    }
    if(key==GLFW_KEY_P || key==1447){manager.ToggleShip();return;}
    if(key==GLFW_KEY_V){
        const bool leave=mods&GLFW_MOD_SHIFT;
        if(manager.pilot.Active()){
            if(leave){
                if(!manager.cabin.walking || manager.cabin.helmSeated)manager.InteractShip();
                return;
            }
            if(manager.cabin.walking && !manager.cabin.helmSeated){
                if(manager.GunnerSeat()){
                    manager.remoteSight=!manager.remoteSight;
                    manager.fighterView.queued=false;
                    manager.fighterView.track={};
                    manager.sceneCacheValid=false;
                    manager.nextFlightStatus=0;
                    return;
                }
                auto& cabin=manager.cabin;
                cabin.thirdPerson=!cabin.thirdPerson;
                if(cabin.passenger>=0 || cabin.amenities.Sleeping()){
                    cameraFront=manager.shipAxes*cabin.InitialCrewLook();
                    cabin.manualSeatLook=true;
                }
            }else{
                manager.cockpitView=!manager.cockpitView;
                manager.fieldOfView=manager.cockpitView?73.f:54.f;
            }
            manager.nextFlightStatus=0;
        }else if(manager.astronaut.active && !leave){
            auto& suit=manager.astronaut;
            suit.firstPerson=!suit.firstPerson;
            manager.fieldOfView=suit.firstPerson?73.f:54.f;
            manager.ShowStatusToast(suit.firstPerson?"First person   V cinematic":"Cinematic   V first person");
        }else if(!leave)manager.ShowStatusToast("Player > Astronaut Mode");
        manager.UpdateTitle();
        return;
    }
    if(key==GLFW_KEY_O || key==1448 || key==GLFW_KEY_X || key==1449){
        if(!manager.pilot.Active()){manager.ShowStatusToast("Press P near a planet to board a ship");return;}
        if(manager.cabin.walking){manager.ShowStatusToast(manager.cabin.CanTakeControl()?
            "Hold F   Select Flight control":"E   Sit at the helm first");return;}
        if(manager.pilot.body==WormholeTransit::MouthBody){manager.ShowStatusToast("Manual flight near wormhole");return;}
        if(!manager.shipPowered){manager.ShowStatusToast("U   Start ship systems first");return;}
        manager.pilot.Toggle(key==GLFW_KEY_O || key==1448?ExplorerFlight::Assist::Orbit:ExplorerFlight::Assist::Escape,
            glm::transpose(manager.shipFrame)*glm::dvec3(cameraFront));
        manager.cabin.ConsoleSwitch();
        manager.nextFlightStatus=0;
        return;
    }
    if(manager.pilot.Active()){
        if((key==GLFW_KEY_E || key==GLFW_KEY_Y) && !mods && manager.UseStationAirlock())return;
        if(manager.cabin.walking && !manager.ShipAllowed(manager.ShipOwner())){
            // The lift and rear seats overlap the inside pad's reach. Give
            // the exit priority for a visitor standing by a closed hatch.
            const auto& cabin=manager.cabin;
            if(key==GLFW_KEY_E && cabin.passenger<0 && cabin.pendingSeat<0 && !cabin.helmSeated &&
               !cabin.downed && cabin.liftTime<=0 && !(cabin.grand && cabin.AtLift()) &&
               ExplorerInteraction::GuestAction(ShipAction::Hatch,cabin)){
                manager.UseShipControl(ShipAction::Hatch);return;
            }
            if(key==GLFW_KEY_I || (key==GLFW_KEY_E && (cabin.Fridge()>=0 || cabin.BarServing()>=0 ||
               (!cabin.grand && cabin.AtLift() && !cabin.upper)))){
                manager.ShowStatusToast("Access required   Scan a keycard at the hatch");return;
            }
        }
        if(key==GLFW_KEY_E && manager.CallPortLift())return;
        if(key==GLFW_KEY_E && manager.cabin.walking && !manager.cabin.helmSeated && !mods){
            const auto aim=manager.ShipControls(false,true);
            if((aim>=ShipAction::Tea && aim<=ShipAction::Ration) || aim==ShipAction::Sleep){
                manager.UseShipControl(aim);return;
            }
        }
        if(key==GLFW_KEY_E && manager.cabin.Fridge()>=0){
            manager.UseShipControl(ShipAction::Fridge);return;
        }
        if(key==GLFW_KEY_E && manager.cabin.BarServing()>=0){
            if(!manager.RescueBusy() && !manager.cabin.amenities.Busy() &&
               !manager.surfaceVehicles[cargoSlot].held){
                if(!manager.CheckMouthAccess())return;
                manager.cabin.amenities.active=manager.cabin.BarServing();
                manager.nextFlightStatus=0;
            }
            return;
        }
        if(key==GLFW_KEY_E && manager.cabin.AtSkyLift()){
            if(!manager.RescueBusy() && manager.LiftAvailable(ExplorerCabin::skyCar) && manager.cabin.SkyLift()){
                manager.nextFlightStatus=0;manager.sceneCacheValid=false;
            }
            return;
        }
        if(key==GLFW_KEY_E && (manager.cabin.AtParkingLift() ||
           ((mods&GLFW_MOD_SHIFT) && manager.cabin.AtLift() && !manager.cabin.upper))){
            if(!manager.ShipAllowed(manager.ShipOwner())){
                manager.ShowStatusToast("Access required   Scan at the hatch");return;
            }
            if(manager.RescueBusy() || manager.cabin.downed || !manager.LiftAvailable(ExplorerCabin::tramCar))return;
            if(!manager.cabin.open)manager.SetAirlock(true,manager.cabin.rampEnabled);
            if(manager.cabin.CallTram(manager.cabin.AtLift()))manager.nextFlightStatus=0;
            return;
        }
        if(key==GLFW_KEY_E && manager.cabin.AtLift()){
            manager.UseShipControl(ShipAction::Lift);
            return;
        }
        if(key==GLFW_KEY_I && manager.carrierHull){manager.ToggleCargoRamp();return;}
        if(helmShortcut && !mods && manager.shipVariant==Multiplayer::ShrikeHull){
            manager.ToggleSlalom();return;
        }
        if(key==GLFW_KEY_I && Multiplayer::MineralCapacity(manager.shipVariant)){manager.SurveyRocks();return;}
        if(key==GLFW_KEY_F && !manager.zoomDragging){
            manager.BeginShipFocus();
            return;
        }
        if(key==GLFW_KEY_Y && (!manager.cabin.walking || manager.cabin.helmSeated)){
            manager.leaveSeatStart=glfwGetTime();
            manager.nextFlightStatus=0;
            return;
        }
        if(key==GLFW_KEY_SPACE || key==GLFW_KEY_J){
            if(key==GLFW_KEY_J && manager.CanFire())manager.fighterView.queued=true;
            if(manager.cabin.FreeToFly() && manager.DeckAcceleration().y<=-.04f)manager.cabin.suit.Jump();
            return;
        }
        if(key==GLFW_KEY_R && (mods&GLFW_MOD_ALT) && !manager.cabin.walking){
            if(!manager.shipPowered)manager.UseShipControl(ShipAction::Power);
            return;
        }
        if((key==GLFW_KEY_L || key==1451 || key==GLFW_KEY_N) &&
           (manager.pilot.body==WormholeTransit::MouthBody || manager.OrbitalBody(manager.pilot.body)))return;
        if(key==GLFW_KEY_N && !manager.cabin.walking){
            if(!manager.pilot.grounded){
                if(manager.pilot.inertial)manager.pilot.ToggleInertial();
                auto& ship=manager.pilot;
                manager.cabin.ConsoleSwitch();
                ship.landingMode=!ship.landingMode;
                if(ship.landingMode){
                    ship.assist=ExplorerFlight::Assist::Manual;
                    ship.stabilizing=true;
                }
                manager.nextFlightStatus=0;
            }
            return;
        }
        if(key==GLFW_KEY_U && !manager.cabin.walking){manager.UseShipControl(ShipAction::Power);return;}
        if(key==GLFW_KEY_E && manager.cabin.walking && manager.UseChair())return;
        if((key==GLFW_KEY_E && manager.cabin.walking) ||
           key==1450){manager.InteractShip();return;}
        if(key==GLFW_KEY_C || key==1452){
            if(!manager.cabin.walking){
                manager.UseShipControl(ShipAction::Mode);
            }
            return;
        }
        if(key==GLFW_KEY_L || key==1451){
            if(!manager.cabin.walking && !manager.pilot.grounded){
                manager.UseShipControl(ShipAction::Land);
            }
            return;
        }
        if(key==GLFW_KEY_F || key==GLFW_KEY_R || key==GLFW_KEY_W || key==GLFW_KEY_S ||
           key==GLFW_KEY_A || key==GLFW_KEY_D || key==GLFW_KEY_LEFT_BRACKET || key==GLFW_KEY_RIGHT_BRACKET)return;
    }
    if(manager.astronaut.active){
        if(key==GLFW_KEY_SPACE || key==GLFW_KEY_J){manager.astronaut.Jump();return;}
        if(key==GLFW_KEY_F || key==GLFW_KEY_R || key==GLFW_KEY_LEFT_BRACKET || key==GLFW_KEY_RIGHT_BRACKET)return;
    }
    // Shared controls (F for interaction, B for tools, L at the helm) have
    // already had their chance. Never fall through to the free camera.
    if(manager.InPlayerMode() && (key==GLFW_KEY_R || key==GLFW_KEY_F || key==GLFW_KEY_H ||
       key==GLFW_KEY_L || key==GLFW_KEY_B || key==GLFW_KEY_N || key==GLFW_KEY_LEFT_BRACKET ||
       key==GLFW_KEY_RIGHT_BRACKET || (key>=1000 && key<=1021)))return;
    if(key==GLFW_KEY_F8 || (key>=708 && key<=710)){
        manager.SetVehicleView(key==GLFW_KEY_F8?(manager.interiorVehicle+1)%4:key-707);return;
    }
    if((key==GLFW_KEY_L && (mods&GLFW_MOD_SHIFT)) || key==707){manager.LookAtPlanet();return;}
    if((key==GLFW_KEY_F && (mods&GLFW_MOD_SHIFT)) || key==705)key=GLFW_KEY_T;
    if(manager.interiorVehicle && (key==GLFW_KEY_T || key==704 || (key==GLFW_KEY_R && (mods&GLFW_MOD_SHIFT)))){
        manager.ShowStatusToast("Object following is available in free flight");return;
    }
    if(manager.interiorVehicle && key==GLFW_KEY_L){manager.ShowStatusToast("F8 or Home leaves the cockpit");return;}
    if ((key==GLFW_KEY_R && (mods&GLFW_MOD_SHIFT)) || key==704) {
        if (manager.inStarSystem) manager.starSystem.ToggleRotationFollow(manager.simulationTime);
        else if (manager.showBlackHole && manager.selectedTarget>=0) {
            manager.followSelectedRotation=!(manager.followSelected && manager.followSelectedRotation
                && manager.followingTarget==manager.selectedTarget);
            manager.followSelected=manager.followSelectedRotation;
            manager.followingTarget=manager.selectedTarget;
            manager.lastSelectedPosition=manager.blackHole.ResolveTarget(manager.selectedTarget,manager.simulationTime).position;
            manager.lastSelectedRotation=manager.FollowRotation(manager.selectedTarget);
            manager.followPlanet=manager.followSpacecraft=manager.landed=manager.observerGravity=false;
        }
        manager.ShowStatusToast((manager.inStarSystem?manager.starSystem.IsRotationFollowing():manager.followSelectedRotation)
            ?"Rotation follow on":"Rotation follow off");
        manager.RefreshPanel(); manager.UpdateTitle(); return;
    }
    if (key==GLFW_KEY_F4) {
        if(mods&GLFW_MOD_SHIFT)manager.PrepareCurrentBrowser();
        manager.scenePanel.ToggleBrowser((mods&GLFW_MOD_SHIFT)!=0);
        manager.ResizeInterface(); return;
    }
    if (key==706) { manager.PrepareCurrentBrowser(); manager.scenePanel.ToggleBrowser(true); manager.ResizeInterface(); return; }
    if (key==GLFW_KEY_G) {
        if(manager.BeginSystemFlight(manager.navigationSelectionValid?&manager.navigationSelection:nullptr))return;
        if(manager.navigationSelectionValid){manager.GoToNavigation(manager.navigationSelection);return;}
        if (manager.pendingSystemTarget!=0) {
            manager.EnterSelectedSystem(false);
            if(manager.inStarSystem)manager.FollowArrival(manager.starSystem.Selected());
            return;
        }
        if (manager.inStarSystem) {
            manager.inStarSystem=false; manager.showBlackHole=true;
            manager.ResetWorldClock();
            manager.blackHole.ResetSpacecraft(manager.simulationTime); manager.ResetView();
        }
    }
    if (manager.inStarSystem) {
        bool handled = true;
        if (key==GLFW_KEY_L) {
            manager.starSystem.ToggleLanding(manager.simulationTime,cameraFront,cameraUp);
            if(manager.starSystem.IsLanded())manager.ShowStatusToast(manager.starSystem.CanDive()?"Player > Astronaut Mode   F dive   R rise":"Player > Astronaut Mode");
        }
        else if (key==GLFW_KEY_T) {
            manager.starSystem.ToggleFollow(manager.simulationTime);
            manager.ShowStatusToast(manager.starSystem.IsFollowing()?"Position follow on":"Position follow off");
        }
        else if (key==GLFW_KEY_HOME) {manager.starSystem.Overview(cameraFront,cameraUp);manager.blackHoleJourney.Reset();manager.observerGravity=manager.horizonReached=manager.kerrObserverValid=false;}
        else if (key==GLFW_KEY_LEFT_BRACKET) { manager.starSystem.speedAu=glm::max(FlightUnits::minimumAu,manager.starSystem.speedAu*.5); manager.ShowSpeedToast(manager.starSystem.speedAu,true); }
        else if (key==GLFW_KEY_RIGHT_BRACKET) { manager.starSystem.speedAu=glm::min(FlightUnits::maximumAu,manager.starSystem.speedAu*2); manager.ShowSpeedToast(manager.starSystem.speedAu,true); }
        else if (key==GLFW_KEY_N) { /* Catalogued solar surfaces retain their seed. */ }
        else if (key==GLFW_KEY_H && manager.starSystem.IsCore())handled=false;
        else if (key==GLFW_KEY_H || key==GLFW_KEY_B || key==GLFW_KEY_R) return;
        else handled = false;
        if (handled) { manager.SyncCameraAngles(); manager.RefreshPanel(); return; }
    }
    if (key >= 1000 && key < 1000+LensCalibration::profileCount) {
        manager.ApplyVisionProfile(key - 1000);
    } else if (key == 1020 || key == 1021) {
        manager.ApplyVisionProfile(key==1020?LensCalibration::hubbleProfile:LensCalibration::webbProfile);
        manager.fieldOfView = CameraOptics::FieldOfView(manager.visionProfile,manager.lensAspect);
        manager.ShowZoomToast(true);
    } else if (key >= 1100 && key <= 1108) {
        const float exposureLevels[] = {-8, -4, -2, 0, 2, 4, 8, 12, 16};
        manager.exposureEv = exposureLevels[key - 1100];
    } else if (key == 1200 || key == 1201 || key == GLFW_KEY_F7) {
        const bool hdr=key == GLFW_KEY_F7 ? !manager.hdrMode : key == 1200;
        if(hdr!=manager.hdrMode)manager.sceneCacheValid=false;
        manager.hdrMode=hdr;
    } else if (key == GLFW_KEY_EQUAL || key == GLFW_KEY_KP_ADD) {
        manager.exposureEv = glm::min(16.0f, manager.exposureEv + 1.0f);
    } else if (key == GLFW_KEY_MINUS || key == GLFW_KEY_KP_SUBTRACT) {
        manager.exposureEv = glm::max(-12.0f, manager.exposureEv - 1.0f);
    } else if (key == GLFW_KEY_SPACE) {
        if(manager.WorldClockLocked())return;
        manager.simulationPlaying = !manager.simulationPlaying;
    } else if (key == 700 && manager.blackHoleReady) {
        manager.inStarSystem=false;
        manager.pendingSystemTarget=0;
        manager.ResetWorldClock();
        manager.blackHole.ResetSpacecraft(manager.simulationTime);
        manager.showBlackHole = !manager.showBlackHole;
        manager.ResetView();
    } else if (key == 701 && manager.blackHoleReady) {
        if (manager.inStarSystem) { manager.ResetWorldClock(); manager.blackHole.ResetSpacecraft(manager.simulationTime); }
        manager.inStarSystem=false;
        manager.pendingSystemTarget=0;
        manager.followSelected = false;
        manager.landed = false;
        manager.observerGravity = false;
        manager.horizonReached = false;
        cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
        manager.showBlackHole = true;
        manager.followPlanet = true;
        manager.followSpacecraft = false;
        manager.lastPlanetPosition = BlackHole::PlanetPosition(manager.simulationTime);
        const auto sun = glm::normalize(glm::vec3(-manager.lastPlanetPosition));
        const auto side = glm::normalize(glm::cross(sun, glm::vec3(0, 1, 0)));
        const auto approach = glm::normalize(0.35f * sun + 0.94f * side);
        const double radius=manager.blackHole.ResolveTarget(1,manager.simulationTime).radius;
        cameraPos = manager.lastPlanetPosition + radius*5.0 * glm::dvec3(approach);
        cameraFront = -approach;
        yaw = glm::degrees(std::atan2(cameraFront.z, cameraFront.x));
        pitch = glm::degrees(std::asin(cameraFront.y));
        manager.cameraSpeed = static_cast<float>(radius*.25);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
        manager.ApplyVisionProfile(manager.visionProfile);
        firstMouse = true;
    } else if (key == 702 && manager.blackHoleReady) {
        manager.interiorVehicle=0;
        if (manager.inStarSystem) { manager.ResetWorldClock(); manager.blackHole.ResetSpacecraft(manager.simulationTime); }
        manager.inStarSystem=false;
        manager.pendingSystemTarget=0;
        manager.selectedTarget=9;
        manager.followSelected = false;
        manager.landed = false;
        manager.observerGravity = false;
        manager.horizonReached = false;
        cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
        manager.blackHole.Update(manager.simulationTime);
        manager.showBlackHole = true;
        manager.followPlanet = false;
        manager.followSpacecraft = true;
        manager.lastSpacecraftPosition = manager.blackHole.SpacecraftPosition();
        cameraPos = manager.lastSpacecraftPosition
            + glm::normalize(manager.lastSpacecraftPosition) * (500.0/Astronomy::metresPerAu);
        cameraFront = glm::normalize(manager.lastSpacecraftPosition - cameraPos);
        yaw = glm::degrees(std::atan2(cameraFront.z, cameraFront.x));
        pitch = glm::degrees(std::asin(cameraFront.y));
        manager.cameraSpeed = static_cast<float>(10.0/Astronomy::metresPerAu);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
        manager.ApplyVisionProfile(manager.visionProfile);
        manager.RefreshPanel();
        firstMouse = true;
    } else if (key == GLFW_KEY_B && manager.blackHoleReady) {
        manager.blackHole.Update(manager.simulationTime);
        manager.blackHole.BoostSpacecraft();
    } else if ((key == 703 || (key == GLFW_KEY_R && (mods&GLFW_MOD_CONTROL))) && manager.blackHoleReady) {
        manager.blackHole.ResetSpacecraft(manager.simulationTime);
        manager.stationCabin.gravity=false;
    } else if (key == GLFW_KEY_N && manager.blackHoleReady) {
        manager.blackHole.RegenerateTerrain();
    } else if (key == GLFW_KEY_L && manager.blackHoleReady) {
        manager.ToggleLanding();
    } else if (key == GLFW_KEY_G && manager.blackHoleReady && manager.selectedTarget >= 0) {
        const auto target = manager.blackHole.ResolveTarget(manager.selectedTarget, manager.simulationTime);
        manager.ResetView();
        manager.showBlackHole = true;
        auto offset = cameraPos - target.position;
        if (glm::length(offset) < 0.001f)
            offset = glm::vec3(0, 0, 1);
        cameraPos = target.position + glm::normalize(offset) * glm::max(Astronomy::observerClearanceAu*10, static_cast<double>(target.radius) * 6.0);
        cameraFront = glm::normalize(target.position - cameraPos);
        yaw = glm::degrees(std::atan2(cameraFront.z, cameraFront.x));
        pitch = glm::degrees(std::asin(cameraFront.y));
        manager.cameraSpeed = glm::max(static_cast<float>(1.0/Astronomy::metresPerAu),target.radius*.25f);
        manager.FollowArrival(manager.selectedTarget);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
    } else if (key == GLFW_KEY_H && manager.blackHoleReady) {
        manager.interiorDrift=false;
        manager.interiorLanding=manager.interiorGrounded=false;
        if(manager.inStarSystem)manager.starSystem.SelectPlanet(-1);
        manager.followSelected = false;
        manager.showBlackHole = !manager.inStarSystem;
        manager.landed = false;
        manager.followPlanet = false;
        manager.followSpacecraft = false;
        manager.observerGravity = !manager.observerGravity;
        manager.horizonReached = false;
        manager.observer = {manager.inStarSystem?manager.starSystem.camera:cameraPos, glm::dvec3(0.0)};
        manager.kerrObserverValid=false;manager.pendingObserverProper=0;
    } else if (key == GLFW_KEY_F6 && manager.blackHoleReady) {
        manager.showBlackHole = !manager.inStarSystem;
        manager.photonView = !manager.photonView;
        if (manager.inStarSystem && manager.photonView) manager.starSystem.SetPhotonDetector();
        manager.blackHole.SetPhotonView(manager.photonView, cameraPos);
    } else if (key == GLFW_KEY_T && manager.blackHoleReady && manager.selectedTarget >= 0) {
        manager.followSelectedRotation=false;
        manager.followSelected = !manager.followSelected || manager.followingTarget != manager.selectedTarget;
        manager.followingTarget = manager.selectedTarget;
        manager.lastSelectedPosition = manager.blackHole.ResolveTarget(manager.followingTarget, manager.simulationTime).position;
        manager.followPlanet = false;
        manager.followSpacecraft = false;
        manager.landed = false;
        manager.observerGravity = false;
        manager.ShowStatusToast(manager.followSelected?"Position follow on":"Position follow off");
    } else if (key == GLFW_KEY_HOME) {
        manager.ResetView();
    } else if (key == GLFW_KEY_LEFT_BRACKET) {
        if(manager.InTesseractRoom())manager.AdjustTesseractSpeed(.5);
        else manager.cameraSpeed = glm::max(manager.showBlackHole?FlightUnits::minimumAu:.005, manager.cameraSpeed * .5);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
    } else if (key == GLFW_KEY_RIGHT_BRACKET) {
        if(manager.InTesseractRoom())manager.AdjustTesseractSpeed(2);
        else manager.cameraSpeed = glm::min(manager.showBlackHole?FlightUnits::maximumAu:100000.0, manager.cameraSpeed * 2);
        manager.ShowSpeedToast(manager.cameraSpeed, false);
    } else if (key == GLFW_KEY_COMMA || key == GLFW_KEY_PERIOD) {
        if(manager.session.Client()){
            manager.ShowStatusToast("The host controls world speed");return;
        }
        const int limit=manager.WorldClockLocked()?WorldClock::liveLimit:WorldClock::soloLimit;
        manager.timeRateIndex=std::clamp(manager.timeRateIndex+(key==GLFW_KEY_PERIOD?1:-1),0,limit);
        manager.RefreshPanel();
    } else if (key == GLFW_KEY_ESCAPE) {
        if (manager.zoomDragging) {
#ifdef _WIN32
            ReleaseCapture();
#endif
        }
        manager.zoomDragging = false;
        manager.SetMouseCaptured(false);
    }
    manager.UpdateTitle();
}

void WindowManager::ResetView() {
    LeaveAstronaut();
    CancelSystemFlight();
    blackHoleJourney.Reset();kerrObserverValid=false;pendingObserverProper=0;
    interiorLanding=interiorGrounded=interiorDrift=false;interiorVerticalSpeed=0;interiorVelocityAu={0,0,0};
    tesseractSpeedMetres=TesseractSpace::defaultFlightSpeed;
    interiorVehicle=0;
    followSelected = false;
    landed = false;
    observerGravity = false;
    horizonReached = false;
    cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
    followPlanet = false;
    followSpacecraft = false;
    cameraPos = showBlackHole?InterstellarWorlds::Orientation()*glm::dvec3(0,20*BlackHole::HorizonRadius(),2*BlackHole::HorizonRadius()):glm::dvec3(0,0,3);
    cameraFront = showBlackHole?glm::normalize(glm::vec3(-cameraPos)):glm::vec3(0,0,-1);
    if(showBlackHole){const auto normal=glm::vec3(InterstellarWorlds::Orientation()[2]);cameraUp=glm::normalize(normal-cameraFront*glm::dot(normal,cameraFront));}
    yaw = -90.0f;
    pitch = 0.0f;
    ApplyVisionProfile(visionProfile);
    SyncCameraAngles();
    cameraSpeed = 1.0f;
    ShowSpeedToast(cameraSpeed, false);
    firstMouse = true;
}

void WindowManager::SetVehicleView(int vehicle){
    if(!blackHoleReady)return;
    EndPilotLook();
    pilotLook={};
    stationMode=StationMode::Off;
    if(inStarSystem || quantumMode)StartGargantua();
    const int previous=interiorVehicle;
    interiorVehicle=glm::clamp(vehicle,0,3);
    landed=observerGravity=followPlanet=followSpacecraft=followSelected=false;
    inStarSystem=quantumMode=false;showBlackHole=true;pendingSystemTarget=0;selectedTarget=9;
    blackHole.Update(simulationTime);
    const auto pose=blackHole.CockpitPose(interiorVehicle?interiorVehicle:std::max(1,previous),simulationTime);
    if(interiorVehicle){
        cameraPos=pose.position;lastCabinRotation=pose.rotation;
        cameraFront=glm::vec3(pose.rotation*glm::dvec3(0,0,-1));
        cameraUp=glm::vec3(pose.rotation*glm::dvec3(0,1,0));
        fieldOfView=75;
    }else{
        cameraPos=pose.position+pose.rotation*glm::dvec3(0,0,500/Astronomy::metresPerAu);
        cameraFront=glm::normalize(glm::vec3(pose.position-cameraPos));cameraUp=glm::vec3(pose.rotation[1]);
        cameraSpeed=static_cast<float>(10/Astronomy::metresPerAu);
    }
    sceneCacheValid=false;SyncCameraAngles();RefreshPanel();UpdateTitle();
    ShowStatusToast(interiorVehicle==1?"Endurance interior":interiorVehicle==2?"Ranger 1   Alt+D docking clamps":interiorVehicle==3?"Ranger 2   Alt+D docking clamps":"Free flight");
}

void WindowManager::LookAtPlanet(){
    glm::dvec3 target;std::string name;
    if(inStarSystem){
        int planet=starSystem.Selected();
        if(planet<0){
            double closest=std::numeric_limits<double>::infinity();
            for(int i=0;i<static_cast<int>(starSystem.Planets().size());++i){
                const double d=glm::length(starSystem.Position(i,simulationTime)-starSystem.camera);
                if(d<closest){closest=d;planet=i;}
            }
        }
        if(planet<0)return;
        target=starSystem.Position(planet,simulationTime)-starSystem.camera;name=starSystem.Planets()[planet].name;
    }else if(showBlackHole){
        const int planet=selectedTarget>=1 && selectedTarget<=3?selectedTarget-1:BlackHole::NearestPlanet(cameraPos,simulationTime);
        target=BlackHole::PlanetPosition(simulationTime,planet)-cameraPos;name=InterstellarWorlds::Get(planet).name;
    }else return;
    if(glm::length(target)<1e-15)return;
    cameraFront=glm::normalize(glm::vec3(target));
    if(interiorVehicle)cameraUp=glm::vec3(lastCabinRotation[1]);
    if(std::abs(glm::dot(cameraFront,cameraUp))>.999f){
        const auto right=interiorVehicle?glm::vec3(lastCabinRotation[0]):glm::vec3(1,0,0);
        cameraFront=glm::normalize(cameraFront+right*.05f);
    }
    SyncCameraAngles();sceneCacheValid=false;ShowStatusToast("Looking at "+name);
}

void WindowManager::ApplyVisionProfile(int profile) {
    visionProfile = profile;
    sceneCacheValid=false;
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    int logicalWidth,logicalHeight;
    glfwGetWindowSize(window,&logicalWidth,&logicalHeight);
    if (logicalWidth>0) width-=scenePanel.Width()*width/logicalWidth;
    if (width > 0 && height > 0)
        lensAspect = static_cast<float>(width) / height;
    fieldOfView = LensCalibration::NavigationFieldOfView(profile,lensAspect);
}

glm::mat3 WindowManager::LandingFrame() const {
    return glm::mat3(inStarSystem?starSystem.WeatherFrame(starSystem.LandingBody(),simulationTime)
        :BlackHole::PlanetRotationDouble(simulationTime,landedPlanet));
}

double WindowManager::LandingWater() const {
    return inStarSystem?starSystem.LandingWaterDepth():landedPlanet==0?BlackHole::MillerOceanDepthMetres:0.0;
}

EarthExcavation::Body WindowManager::LandingSite() const {
    return inStarSystem?EarthExcavation::Body{starSystem.SystemId(),starSystem.LandingBody()}:
                        EarthExcavation::Body{0,landedPlanet};
}

double WindowManager::LandingDatum() const {
    // Match the float radius used by the Gargantua renderer and landing anchor.
    const double radiusAu=inStarSystem?starSystem.Planets()[starSystem.LandingBody()].radiusEarth*Astronomy::earthRadiusAu:
        double(float(InterstellarWorlds::Get(landedPlanet).radiusEarth*Astronomy::earthRadiusAu));
    return radiusAu*Astronomy::metresPerAu;
}

float WindowManager::LandingElevation(glm::dvec3 direction) const {
    if(inStarSystem)return starSystem.LandingFloor(direction);
    return float(InterstellarWorlds::Elevation(glm::vec3(direction),landedPlanet,0)*LandingDatum());
}

void WindowManager::PrepareExcavations(EarthExcavation::Body site,glm::dvec3 up,double datum,double height){
    EarthExcavation::World().Prepare(site,up,datum,height,session.Active(),[&](glm::dvec3 n){
        return inStarSystem && starSystem.CanExcavate(site.body,n)?double(starSystem.TerrainFloor(site.body,n)):-10000.;
    });
}

#include "PerformanceGraph.inl"
#include "ExplorerTransit.inl"
#include "ShipAccess.inl"
#include "StationDock.h"
#include "StationMooring.inl"
#include "StationVisit.inl"
#include "StationCommand.inl"
#include "CrewCondition.inl"
#include "CrewFate.inl"
void WindowManager::ArcadeBurst(const Multiplayer::GameAction& a){
    if(a.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(a.body))return;
    if(shipBursts.size()>=Multiplayer::MaxShips)shipBursts.erase(shipBursts.begin());
    using namespace PickupMesh;
    const bool cling=a.model==Id(Kind::Cling);
    const auto point=a.origin+a.direction*std::max(0.,a.reach-.08);
    shipBursts.push_back({a.system,a.body,Multiplayer::MaxShips,0,point,glfwGetTime(),
                         cling?.57f:a.model==Id(Kind::Flash)?1.24f:.9f,a.model});
    sceneCacheValid=false;
}
#include "ExplorerSharing.inl"
#include "GameActions.inl"
#include "FighterFlight.inl"

bool WindowManager::SlalomAvailable()const{
    return shipVariant==Multiplayer::ShrikeHull && pilot.Active() && AtFlightControls() &&
        !session.Active() && !pilot.grounded && !dock.Active() && pilot.stationParent>=Multiplayer::MaxShips &&
        ShipOwner()<CargoFlight::none && freight.mounting[ShipOwner()].parent==CargoFlight::none &&
        !flight.active && !pilot.passage.Active() &&
        pilot.body!=WormholeTransit::MouthBody && pilot.body!=Multiplayer::StellarBody &&
        pilot.mu>0 && glm::length(pilot.position)>ShrikeSlalom::Floor(pilot)+8000. &&
        shipPowered && !hullCondition.Broken() && !cabin.open && !cabin.rampEnabled &&
        cabin.door==0 && cabin.ramp==0;
}

void WindowManager::ToggleSlalom(){
    if(shipFocus || leaveSeatStart>=0)return;
    if(slalom.Running()){
        slalom={};
        ShowStatusToast("Slalom cancelled");
    }else if(!SlalomAvailable()){
        ShowStatusToast(session.Active()?"Slalom is a solo flight exercise":
            "Power up, seal the cabin and climb 8 km above the atmosphere or terrain band");
    }else{
        slalom.Begin(pilot,heading);
        ShowStatusToast("Cross the first ring to start the clock   /   I cancels");
    }
    nextFlightStatus=glfwGetTime()+1.6;
}
#include "CargoFlight.inl"
#include "PassengerFlight.inl"
#include "MiningFlight.inl"
#include "SurfaceObjects.inl"
#include "EquipmentGrip.inl"
#include "AstronautRescue.inl"
#include "CompanionActions.inl"
#include "RescueMotion.inl"
#include "PlayerSocial.inl"
#include "FleetShips.inl"
#include "ShipDocking.inl"
#include "RingWalk.inl"

bool WindowManager::WorldClockLocked() const{
    if(interiorVehicle>=2 && blackHole.berths[interiorVehicle-2].controlled)return true;
    return astronaut.active || driving || fallingSuit.Active() || stationMode==StationMode::Walking || (pilot.Active() && cabin.walking) || session.Connected();
}

void WindowManager::ResetWorldClock(){
    if(WorldClockLocked())return;
    simulationTime=localTime=0;
    timeRateIndex=0;
}

void WindowManager::UpdatePlaybackControls(){
    const bool locked=WorldClockLocked();
    if(locked)WorldClock::RequireRunning(timeRateIndex,simulationPlaying);
#ifdef _WIN32
    engineMenu.Check(AstronautCommand,InPlayerMode());
    for(int key:{GLFW_KEY_LEFT_BRACKET,GLFW_KEY_RIGHT_BRACKET})
        engineMenu.Enable(key,!InPlayerMode() && !interiorVehicle);
    const bool pauseDisabled=locked && !quantumMode;
    const bool remote=!quantumMode && session.Client();
    EnableWindow(GetDlgItem(glfwGetWin32Window(window),2107),!pauseDisabled);
    engineMenu.Enable(GLFW_KEY_SPACE,!pauseDisabled);
    for(int key:{GLFW_KEY_COMMA,GLFW_KEY_PERIOD})
        engineMenu.Enable(key,!remote);
#endif
}

void WindowManager::LeaveAstronaut(bool boarding,bool destroyShip){
    if(!boarding && condition.Dead() && InPlayerMode())ArchiveCrew();
    ReadCatalogue(false);
    miningHeld=miningBeam=false;
    miningCooldown=0;
    concourse={};
    CancelPlacement();
    SetInventoryOpen(false);
    if(starSystem.HoldingAnimal())starSystem.AnimalGrip(-1,{});
    animalAimDirection={};
    nextAnimalStrike=animalStrikeDuration=0;
    if(flight.Piloted())CancelSystemFlight();
    EndPilotLook();
    pilotLook={};
    if(!astronaut.active && !pilot.Active() && !fallingSuit.Active() && !driving && stationMode==StationMode::Off)return;
    // Starting in orbit arms propulsion for this outing. Keep an explicit C
    // choice, but don't carry an automatic activation into the next walk.
    if(!boarding && orbitAutoPack)SetFlightPack(false);
    if(!boarding && (astronaut.active || pilot.Active())){
        if(RescueBusy() && session.Active())session.ReleaseCarry();
        ResetRescue();
    }
    auto& hand=surfaceVehicles[cargoSlot];
    if(!boarding && hand.held && (pilot.Active() || fallingSuit.Active()) && CanHandleEquipment()){
        if(backpack.Available(astronaut.inventory,hand.model)>=0)UseInventory(-1);
        else UseItemControl(ShipAction::DropItem);
    }
    if(astronaut.active){
        if(!boarding)hand.held=false;
        astronaut.pickupView={};
        if(astronaut.Ragdoll())astronaut.SetRagdoll(false);
    }
    driving=false;vehicleControls={};vehicleActionUntil=0;
    ReleaseHull(destroyShip);
    fallingSuit={};
    if(eva.active || stationMode!=StationMode::Off){
        stationMode=StationMode::Off;
        eva.active=false;
        interiorVehicle=0;
    }
    EndShipFocus();
    leaveSeatStart=-1;
    dock={};
    astronaut.active=false;
    UpdatePlaybackControls();
    if(visionProfile==0){ApplyVisionProfile(priorLens);fieldOfView=priorField;}
    sceneCacheValid=false;
    SyncCameraAngles();
}

double WindowManager::FlightSurface(int body,glm::dvec3 up)const{
    if(body==Multiplayer::StellarBody)return PrimaryRadius();
    if(OrbitalBody(body))return starSystem.Planets()[body].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    if(inStarSystem)return starSystem.FlightSurface(body,up,simulationTime);
    return blackHole.PlanetSurfaceRadius(glm::vec3(up),simulationTime,body)*Astronomy::metresPerAu;
}

ExplorerFlight::Water WindowManager::ShipWater(int body,glm::dvec3 localUp)const{
    if(!inStarSystem && body==0)
        return {double(float(Astronomy::millerRadiusAu))*
                Astronomy::metresPerAu,BlackHole::MillerOceanDepthMetres};
    const double surface=FlightSurface(body,ShipFrame(body,simulationTime)*localUp);
    return {surface,inStarSystem && body!=Multiplayer::StellarBody && !OrbitalBody(body)?
            starSystem.WaterDepth(body,glm::vec3(localUp),simulationTime):0.};
}

ExplorerFlight::Water WindowManager::SurveyWater(const ExplorerFlight& hull,unsigned variant)const{
    if(!Multiplayer::Submersible(variant) || !hull.Active() || hull.body==WormholeTransit::MouthBody ||
       hull.body==Multiplayer::StellarBody || hull.passage.Active() || hull.Altitude()>ExplorerFlight::terrainBand ||
       OrbitalBody(hull.body) || glm::length(hull.position)<1.)return {};
    return ShipWater(hull.body,glm::normalize(hull.position));
}

double WindowManager::HullFloor(int body,glm::dvec3 localUp,unsigned variant)const{
    if(Multiplayer::Submersible(variant))return ShipWater(body,localUp).Floor();
    return FlightSurface(body,ShipFrame(body,simulationTime)*localUp);
}

double WindowManager::FlightPressure(int body)const{
    if(body==Multiplayer::StellarBody)return 0.;
    if(!inStarSystem)return body==0?1.295:1.;
    const auto& planet=starSystem.Planets()[body];
    if(!planet.atmosphere)return 0.;
    if(planet.pressureBars>0)return planet.pressureBars;
    return starSystem.IsSolarSystem() && body==3?.006:starSystem.IsSolarSystem() && body==1?92.:1.;
}

void WindowManager::ToggleShip(bool fighter,bool carrier,unsigned variant){
    if(pilot.Active()){
        LeaveHull();
        return;
    }
    if(fallingSuit.Active()){
        DeployShip(fighter,carrier,variant);
        return;
    }
    const auto slot=fleetSlots.Next();
    if(slot>=VehicleSlots::capacity){ShowStatusToast("Vehicle slots full   Z undoes the latest spawn");return;}
    if(interiorVehicle || blackHoleJourney.inside || (!inStarSystem && !showBlackHole) || flight.active){
        ShowStatusToast("Move near a planet or moon first");return;
    }
    if(astronaut.active && (eva.active || !RescueSurface() || LandingWater()>.45)){
        ShowStatusToast("Deploy from solid ground or free flight");return;
    }
    const bool ring=variant==Multiplayer::EnduranceHull;
    if((ring || carrier || Multiplayer::LightFleet(variant)) && RescueSurface()){
        // Keep the suit on its planet anchor beyond the full stern ramp
        // or ring. The usual 14 m approach lies inside these hulls.
        SpawnPlacement site;
        site.id=variant?SpawnCatalog::VariantId(variant):SpawnCatalog::Carrier;
        site.body=inStarSystem?starSystem.LandingBody():landedPlanet;
        site.system=inStarSystem?activeSystemTarget:0;
        const auto up=(inStarSystem?starSystem.LandingAnchor():planetLanding).direction;
        site.origin=SuitInteractionPoint()+up*.72;
        site.gaze=glm::transpose(ShipFrame(site.body,simulationTime))*glm::dvec3(cameraFront);
        site.gaze-=up*glm::dot(site.gaze,up);
        if(glm::length(site.gaze)<.001)
            site.gaze=glm::cross(up,std::abs(up.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
        site.gaze=glm::normalize(site.gaze);
        if(inStarSystem)starSystem.PrepareFooting();
        const double approach=carrier?9.-CargoDeck::rear+CargoDeck::rampLength:ring?ShipDeployment::ringEnvelope+5.:15.;
        for(double distance:{approach,approach+16.,approach+32.}){
            site.radial=glm::normalize(site.origin+site.gaze*distance);
            if(FitSpawn(site,true)){ParkShip(site);return;}
        }
        ShowStatusToast(Multiplayer::GrandYacht(variant)?"Find a clear level site for the capital ship and its ramp":
                        carrier?"Clear level ground needed for the hangar and ramp":
                        ring?"Endurance needs 128 m of clear, level ground":"Find a clear landing site for the hull and ramp");
        return;
    }
    const auto& eye=inStarSystem?starSystem.camera:cameraPos;
    const auto blocked=[&](int body,glm::dvec3 position,const glm::dmat3& axes,bool airborne){
        if(!HasUnattended() && !session.Active())return false;
        Multiplayer::ShipState proposed;
        proposed.body=body;proposed.system=inStarSystem?activeSystemTarget:0;
        proposed.position=position;proposed.axes=glm::mat3(axes);
        proposed.carrier=carrier;proposed.variant=variant;
        for(const auto& hull:WorldShips())if((airborne || ring || hull.variant==Multiplayer::EnduranceHull ||
            Multiplayer::CarrierVariant(variant) || Multiplayer::CarrierVariant(hull.variant) ||
            Multiplayer::LightFleet(variant) || Multiplayer::LightFleet(hull.variant)) &&
            ShipDeployment::Overlap(proposed,hull)){
            ShowStatusToast("Move farther from the other ship to deploy");
            return true;
        }
        return false;
    };
    if((inStarSystem?starSystem.IsSolarSystem():showBlackHole) && (HasUnattended() || session.Active())){
        constexpr int mouth=WormholeTransit::MouthBody;
        if(blocked(mouth,(eye-ShipCenter(mouth,simulationTime))*Astronomy::metresPerAu,glm::dmat3(1),true))return;
    }
    activeShipSlot=slot;
    replica=pilotPending=false;riding=Multiplayer::MaxShips;hullCondition={};hullCoating={};
    fighterHull=fighter;carrierHull=carrier;shipVariant=variant;minerals={};
    cargoOpen=false;cargoRamp=0;
    fighterView.practice={};
    fighterView.drill.Reset();
    fighterView.track={};
    fighterView.replyAt=-1;fighterView.incomingUntil=0;
    fighterView.queued=false;fighterView.firedAt=-1;fighterView.nextFire=0;
    if(SpawnAtMouth()){
        if(pilot.Active()){
            fleetSlots.Add(slot,true);
            PublishShip();
        }
        return;
    }
    int body=-1;
    double closest=100,earthRadii=0,mass=0;
    glm::dvec3 delta{};
    // From a free camera use the same orbital frame as EVA, including
    // gas giants and deep space outside every planet's Hill sphere.
    ExplorerDrop orbit;
    const bool orbital=!RescueSurface() && OrbitAtCamera(orbit);
    if(orbital){
        body=orbit.body;
        earthRadii=orbit.radius/(Astronomy::earthRadiusAu*Astronomy::metresPerAu);
        mass=body==Multiplayer::StellarBody?PrimaryMass():inStarSystem?
             starSystem.Planets()[body].massEarth:InterstellarWorlds::Get(body).massEarth;
        delta=ShipFrame(body,simulationTime)*orbit.position;
    }else for(int i=0;i<(inStarSystem?int(starSystem.Planets().size()):3);++i){
        double size,kgEarth;
        if(inStarSystem){
            const auto& p=starSystem.Planets()[i];
            if(p.gas || p.wormhole)continue;
            size=p.radiusEarth;kgEarth=p.massEarth;
        }else{
            const auto& p=InterstellarWorlds::Get(i);
            size=p.radiusEarth;kgEarth=p.massEarth;
        }
        auto offset=eye-(inStarSystem?starSystem.Position(i,simulationTime):BlackHole::PlanetPosition(simulationTime,i));
        double range=glm::length(offset)/(size*Astronomy::earthRadiusAu);
        if(range>.9 && range<closest && kgEarth>0){
            closest=range;body=i;earthRadii=size;mass=kgEarth;
            delta=offset*Astronomy::metresPerAu;
        }
    }
    if(body<0){ShowStatusToast("Move closer to a solid planet or moon first");return;}
    auto frame=ShipFrame(body,simulationTime);
    auto up=glm::normalize(delta);
    auto nose=orbital?frame*glm::normalize(orbit.velocity):glm::dvec3(cameraFront);
    nose-=up*glm::dot(nose,up);
    if(glm::length(nose)<.001)nose=glm::cross(up,std::abs(up.y)<.9?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
    nose=glm::normalize(nose);
    double floor=FlightSurface(body,up);
    const bool landedHere=inStarSystem?starSystem.LandingBody()==body:landed && landedPlanet==body;
    const bool park=!orbital && (landedHere || glm::length(delta)-floor<6);
    if(!ShipQuotaAvailable(park))return;
    bool onFoot=park && !(landedHere && LandingWater()>.45) && (inStarSystem || body!=0);
    if(park){
        auto ahead=onFoot?glm::normalize(delta+nose*14.):up;
        double pad=FlightSurface(body,ahead);
        if(std::abs(pad-floor)>1.8){
            ShowStatusToast("Find flatter ground for the landing gear");return;
        }
        up=ahead;
        delta=up*pad;
        floor=pad;
    }
    const auto x=glm::normalize(glm::cross(up,nose));
    const auto spawnAxes=glm::transpose(frame)*glm::dmat3(x,up,glm::cross(x,up));
    const auto center=glm::transpose(frame)*(park?up*(floor+ExplorerFlight::clearance):delta);
    if(blocked(body,center,spawnAxes,!park))return;
    if((Multiplayer::CarrierVariant(variant) || Multiplayer::LightFleet(variant)) &&
       glm::length(center)-floor<FleetShapes::Hull(variant).radius &&
       !ShipDeployment::ClearYacht(center,spawnAxes,[&](glm::dvec3 n){return FlightSurface(body,frame*n);},variant)){
        ShowStatusToast("Move clear of terrain before deploying the ship");return;
    }
    if(ring && glm::length(center)-floor<ShipDeployment::ringEnvelope+25. && !ShipDeployment::ClearRim(center,spawnAxes,
        [&](glm::dvec3 radial){return FlightSurface(body,frame*radial);})){
        ShowStatusToast("Move clear of the terrain before deploying Endurance");
        return;
    }
    const bool keepLook=onFoot && astronaut.active;
    const bool thirdPerson=astronaut.active && !astronaut.firstPerson;
    const auto priorLook=cameraFront;
    LeaveAstronaut();
    if(!pilot.Spawn(body,earthRadii,mass,FlightPressure(body),glm::transpose(frame)*delta,floor))return;
    if(orbital){
        pilot.velocity=orbit.velocity;
        pilot.orbitNormal=glm::normalize(glm::cross(pilot.position,pilot.velocity));
    }
    fleetSlots.Add(slot,true);
    cargoOpen=carrier && pilot.grounded;cargoRamp=cargoOpen?1.f:0.f;
    starSystem.ReleaseCamera();
    landed=followSelected=followPlanet=followSpacecraft=observerGravity=false;
    priorLens=visionProfile;priorField=fieldOfView;
    ApplyVisionProfile(0);
    shipFrame=frame;
    heading=spawnAxes;
    shipAxes=glm::mat3(frame*heading);
    cameraUp=shipAxes[1];cameraFront=keepLook?priorLook:shipAxes[2];
    cabin={};
    cabin.endurance=ring;
    cabin.SetFittings(shipVariant,fighterHull,carrierHull);
    cabin.walking=onFoot;
    if(!onFoot && Multiplayer::GrandYacht(shipVariant))cabin.StartAtBridge();
    cabin.thirdPerson=onFoot && thirdPerson;
    if(onFoot && isFocused && !mouseCaptured)SetMouseCaptured(true);
    UpdatePlaybackControls();
    shipPowered=!onFoot;
    fieldOfView=onFoot?68.f:cockpitView?73.f:54.f;
    if(park){
        auto foot=pilot.position+heading[2]*double(ExplorerCabin::edge);
        cabin.rampFoot=float(FlightSurface(body,frame*glm::normalize(foot))-glm::length(foot));
        if(onFoot)WalkShip(0,{},false);
    }
    SyncCameraAngles();
    sceneCacheValid=false;
    nextFlightStatus=0;
    if(shipVariant==Multiplayer::EnduranceHull && !pilot.grounded){
        auto ringState=ShipSnapshot();
        if(AttachRanger(ringState,dock)){
            cabin.open=cabin.rampEnabled=true;
            cabin.door=cabin.ramp=1;
            cabin.rampFoot=ExplorerCabin::deck;
        }
    }
    FlyShip(0);
    PublishShip();
}

// Start the visor and cursor immediately. Acquiring or losing a nearby
// target during the same hold must not recenter the pointer or restart a tap.
void WindowManager::BeginInteractionView(){
    sceneCacheValid=false;
    interactionClicked=false;
    interactionChoice={};
    interactionChoice.moved=!mouseCaptured;
    shipFocusStart=glfwGetTime();
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    glfwGetCursorPos(window,&lastX,&lastY);
    shipCursor=mouseCaptured?glm::vec2(w-scenePanel.Width(),h)*.5f:glm::vec2(lastX,lastY);
}

void WindowManager::BeginShipFocus(){
    if(!contextSearch.held)BeginInteractionView();
    shipFocus=true;
    helmAim.front=ExplorerInteraction::PanelLook();
    dockNotice.door={};
    dockNotice.scope=DockControlScope();
    nextFlightStatus=0;
    if(AtStationConsole())ShowStatusToast("Scroll to select   Click to confirm   Release F to cancel");
}

void WindowManager::EndShipFocus(){
    if(InteractionView()){
        firstMouse=true;
        sceneCacheValid=false;
    }
    contextSearch={};
    ClearInteractionTarget();
}

void WindowManager::ClearInteractionTarget(){
    helmMap.dragging=false;
    passengerPanelDeck=0;
    surfacePad={};
    reader.focus=Multiplayer::MaxShips;
    interactionChoice.selected=-1;
    interactionChoice.wheel=0;
    interactionChoice.moved=true;
    heldGrip=ShipAction::None;
    gripInput={};
    if(!shipFocus)return;
    shipFocus=false;
    companionPanel={};
    socialPanel={};
    flightNav={};
    itemFocus=false;
    vehicleFocus={};
    rescue.target=Multiplayer::MaxPlayers;
    nextFlightStatus=0;
}

#include "LuxuryAmenities.inl"

ExplorerInteraction::DockControl WindowManager::DockControlScope()const{
    using Scope=ExplorerInteraction::DockControl;
    if(!DockControlAvailable())return Scope::None;
    if(DockControlPending())return Scope::Pending;
    if(session.Docking(ShipOwner()).Requester()<Multiplayer::MaxShips)return Scope::Offered;
    if(DockControlBusy())return Scope::Busy;
    return DockControlWhole()?Scope::Pair:Scope::Own;
}

void WindowManager::UseShipControl(ShipAction action){
    if(action==ShipAction::Markers){ToggleShipMarkers();return;}
    if(action==ShipAction::StationAccess){
        if(!UseStationAirlock() && concourse.Inside())StationKey(GLFW_KEY_E,0);
        return;
    }
    if(action==ShipAction::EnduranceHatch && (eva.active || stationMode==StationMode::Walking)){
        InteractEndurance();return;
    }
    if(AtStationConsole() && action==ShipAction::FlightControl){
        if(stationMode!=StationMode::Walking || stationCabin.downed)return;
        stationGesture.Wrist();
        stationMode=StationMode::Helm;
        UpdatePlaybackControls();
        sceneCacheValid=false;
        ShowStatusToast("Endurance   U burn/coast   V camera   Y release control");
        return;
    }
    if(AtStationConsole() && action==ShipAction::Gravity){
        stationGesture.Wrist();
        stationCabin.gravity=!stationCabin.gravity;
        blackHole.SetCentrifuge(stationCabin.gravity);
        ShowStatusToast(EnduranceGravityStatus(stationCabin.gravity));
        sceneCacheValid=false;
        return;
    }
    if(!pilot.Active() || action==ShipAction::None)return;
    if(PassengerWarping() && action==ShipAction::FlightControl){
        ShowStatusToast("Flight control in use");return;
    }
    if((flight.Piloted() || PassengerWarping()) && (action==ShipAction::Hatch || action==ShipAction::Ramp ||
       action==ShipAction::BlastDoor || action==ShipAction::Dock || action==ShipAction::AutoDock ||
       action==ShipAction::Land || action==ShipAction::Mode || action==ShipAction::Gear)){
        ShowStatusToast("Flight interlock   Exit FTL first");return;
    }
    if(action==ShipAction::PassengerSeat){UseChair();return;}
    if(action==ShipAction::PortLift){CallPortLift();return;}
    if(action==ShipAction::RingLift){TransferRing();return;}
    if(action==ShipAction::LowerBunk || action==ShipAction::UpperBunk){
        UseRingBunk(action==ShipAction::UpperBunk);return;
    }
    if(action==ShipAction::RingSnack){
        if(cabin.ring.aboard && cabin.ring.AtGalley() && ShipAllowed(ShipOwner()) &&
           !cabin.amenities.Busy() && !RescueBusy() && !surfaceVehicles[cargoSlot].held && CheckMouthAccess())
            cabin.amenities.active=LuxuryMesh::Orange;
        return;
    }
    if(action==ShipAction::AcceptDock || action==ShipAction::DeclineDock){
        if(dockNotice.door.target==ShipOwner() && cabin.walking && cabin.Inside() &&
           cabin.AtDoor() && !cabin.downed && cabin.liftTime<=0){
            cabin.AirlockSwitch(false);
            ReplyToDock(dockNotice.door,action==ShipAction::AcceptDock);
        }
        return;
    }
    if(const int destination=ExplorerInteraction::PassengerDestination(action)){
        if(!PassengerPanelActive() || destination==passengerPanelDeck ||
           !LiftAvailable(ExplorerCabin::passengerCar))return;
        if(destination==3 && !session.CrewAccess(ShipOwner())){
            ShowStatusToast("Crew & boardroom   Join the ship owner's party");return;
        }
        const auto touch=CruiseDeck::Panel(passengerPanelDeck)+glm::vec3(0,CruiseDeck::PanelRow(destination),0);
        if(cabin.RidePassengerLift(destination)){
            cabin.gesture.Panel(touch,{-1,0,0});
            EndShipFocus();
        }else if(cabin.suit.Airborne()){
            ShowStatusToast("Stand on the lift floor before selecting a destination");
            nextFlightStatus=glfwGetTime()+1.5;
        }
        return;
    }
    if(!ShipAllowed(ShipOwner()) && !ExplorerInteraction::GuestAction(action,cabin)){
        ShowStatusToast("Access required   Scan a keycard at the hatch");return;
    }
    if(action==ShipAction::BlastDoor){ToggleCargoRamp();return;}
    if(action==ShipAction::Dock || action==ShipAction::AutoDock){
        ToggleDock(action==ShipAction::AutoDock);return;
    }
    if(ExplorerInteraction::ControlChoice(action)){
        // Recheck the grant before acting. A stale cancel must never request control.
        if(action==ExplorerInteraction::ControlChange(DockControlScope())){
            cabin.ConsoleSwitch();
            ToggleDockControl();
        }
        return;
    }
    if(action==ShipAction::Sit){
        if(cabin.CanSitAtHelm())UseChair();
        return;
    }
    if(action==ShipAction::Leave && cabin.helmSeated){InteractShip();return;}
    if(action==ShipAction::Rename){
        if(CanRenameShip()){
            cabin.ConsoleSwitch();
            const auto id=ShipOwner();
            shipNameEditor={id,session.ShipGeneration(id),cabin.walking,session.ShipNickname(id)};
        }
        return;
    }
    if(action>=ShipAction::Fridge && action<=ShipAction::TakeLower){
        const int index=cabin.Fridge();
        const auto owner=ShipOwner();
        if(index<0 || owner>=landingGear.size() || !ShipAllowed(owner) || !CanHandleEquipment() || MarketLocked())return;
        const auto bit=std::uint8_t(1u<<index);
        if(action==ShipAction::Fridge){
            cabin.fridges^=bit;
            if(session.Active())session.SetFridge(owner,index,(cabin.fridges&bit)!=0);
            ShowStatusToast((cabin.fridges&bit)?"Opening fridge   Hold F to choose a serving":"Closing fridge");
        }else{
            if(!(cabin.fridges&bit) || landingGear[owner].shutters[index]<.99f){
                ShowStatusToast("Wait for the fridge to open");return;
            }
            if(surfaceVehicles[cargoSlot].held){ShowStatusToast("I   Stow the item in your hand first");return;}
            const auto base=index?PickupMesh::Kind::Strawberry:PickupMesh::Kind::Orange;
            const int model=PickupMesh::Id(base)+int(action)-int(ShipAction::TakeUpper);
            StoreProp();
            EquipPickup(model);
            ShowStatusToast(std::string(Fleet::Get(model).label)+"   I   Stow or consume");
        }
        cabin.gesture.Wrist();
        nextFlightStatus=glfwGetTime()+1.5;
        sceneCacheValid=false;
        return;
    }
    if(action==ShipAction::Shower){
        if(cabin.GrandSalon() && GrandDeck::InSpa(cabin.feet) && cabin.walking && !cabin.downed &&
           ShipAllowed(ShipOwner())){
            cabin.gesture.Wrist();
            cabin.shower=!cabin.shower;
            if(session.Active())session.SetShower(ShipOwner(),cabin.shower);
            ShowStatusToast(cabin.shower?"Spa shower on":"Spa shower off");
            sceneCacheValid=false;
        }
        return;
    }
    if(action==ShipAction::Television){
        if(cabin.GrandSalon() && GrandDeck::InSpa(cabin.feet) && cabin.walking && !cabin.downed){
            cabin.gesture.Wrist();
            spaTv.Open(glfwGetWin32Window(window),ShipOwner());
        }
        return;
    }
    if(UseAmenity(action))return;
    if(action==ShipAction::Lift && cabin.AtLift()){
        if(!RescueBusy() && LiftAvailable(ExplorerCabin::crewCar) && cabin.CallLift())nextFlightStatus=0;
        return;
    }
    const bool airlock=action==ShipAction::Hatch || action==ShipAction::Ramp;
    if((action==ShipAction::Land || airlock) && DockEngaged()){
        ShowStatusToast("Alt+D   Release dock from the helm first");return;
    }
    nextFlightStatus=0;
    if(airlock){
        const bool ramp=action==ShipAction::Ramp;
        if(cabin.walking && !(ramp?cabin.CanToggleRamp(pilot.grounded):cabin.CanToggleDoor(pilot.grounded)))return;
        if(!cabin.walking && pilot.grounded && shipPowered)return;
        if(ramp)SetAirlock(cabin.open,!cabin.rampEnabled);
        else SetAirlock(!cabin.open,cabin.rampEnabled);
        return;
    }
    if(action==ShipAction::Gravity && (!cabin.walking || cabin.AtControls())){
        cabin.ConsoleSwitch();
        cabin.SetGravity(!cabin.gravity);
        if(session.Active())session.SetGravity(ShipOwner(),cabin.gravity);
        ShowStatusToast(cabin.endurance?EnduranceGravityStatus(cabin.gravity):
            cabin.gravity?"Artificial gravity on":DeckAcceleration().y<=-.04f?
            "Artificial gravity off   Natural gravity":!astronaut.Helmeted()?
            "Zero G   Equip a space suit for EVA":suitFlight?
            "Zero G   Space rise   Ctrl descend":CabinBootsAllowed()?
            "Zero G   Magnetic boots armed   C flight pack":"Zero G   C to enable flight pack");
        nextFlightStatus=glfwGetTime()+1.6;
        return;
    }
    if(cabin.walking){
        if(action!=ShipAction::FlightControl || !cabin.CanTakeControl() || pilotPending || RescueBusy())return;
        if(hullCondition.Broken()){ShowStatusToast("Ship disabled");nextFlightStatus=glfwGetTime()+1.4;return;}
        if(flight.Piloted() || flightView.awaitingArrival==ShipOwner()){
            TakeFlightControl();
            return;
        }
        if(session.Self()<Multiplayer::MaxPlayers){
            if(const auto s=session.ShipById(ShipOwner());s && s->pilot!=Multiplayer::MaxPlayers && s->pilot!=session.Self()){
                ShowStatusToast("Flight control in use");nextFlightStatus=glfwGetTime()+1.4;return;
            }
            pilotPending=true;seatDeadline=glfwGetTime()+2;
            session.RequestPilot(ShipOwner());
            ShowStatusToast("Requesting flight control");nextFlightStatus=seatDeadline;
        }else TakeFlightControl();
        return;
    }
    switch(action){
    case ShipAction::Sticks:
        cabin.ConsoleSwitch();
        holographicSticks=!holographicSticks;
        return;
    case ShipAction::Power:
        if(!pilot.grounded){
            ShowStatusToast("Power locked in flight");
            nextFlightStatus=glfwGetTime()+1.4;
            return;
        }
        if(hullCondition.Broken()){ShowStatusToast("Ship disabled");return;}
        if(!shipPowered){
            SetAirlock(false,false);
            if(cabin.open || cabin.rampEnabled)return;
            shipPowered=true;
        }else{
            shipPowered=false;
            pilot.assist=ExplorerFlight::Assist::Manual;
            pilot.stabilizing=pilot.boost=pilot.braking=false;
            pilot.CutThrust();
            pilot.requestedVelocity={};
            pilot.launching=false;
        }
        cabin.ConsoleSwitch();
        break;
    case ShipAction::Leave: InteractShip();break;
    case ShipAction::Gear:
        if(replica)return;
        if(pilot.ToggleGear()){
            cabin.ConsoleSwitch();
            ShowStatusToast(pilot.gearUp?"Retracting landing gear":"Extending landing gear");
            sceneCacheValid=false;
        }else ShowStatusToast("Landing gear locked down until lift-off");
        nextFlightStatus=glfwGetTime()+1.4;
        return;
    case ShipAction::Land:
        if(!pilot.grounded && pilot.body!=WormholeTransit::MouthBody && !OrbitalBody(pilot.body)){
            cabin.ConsoleSwitch();
            pilot.Toggle(ExplorerFlight::Assist::Landing,{});
        }
        break;
    case ShipAction::Mode:
        cabin.ConsoleSwitch();
        pilot.ToggleInertial(glm::transpose(shipFrame)*glm::dvec3(cameraFront));
        break;
    default: break;
    }
}

void WindowManager::InteractShip(){
    if(!cabin.walking || cabin.helmSeated){
        if(dock.Active() && (dock.releaseToken || !dock.Locked() || (dock.request &&
           session.Docking(ShipOwner()).phase==Multiplayer::DockPhase::Approved)) && ShipAllowed(ShipOwner())){
            // The host needs the current helm to authorize both airlocks.
            leaveSeatStart=-1;
            ShowStatusToast(dock.releaseToken?"Waiting for undocking clearance":
                            "Finish docking or press Alt+D to cancel before leaving the helm");
            nextFlightStatus=glfwGetTime()+1.5;
            return;
        }
        EndPilotLook();
        pilotLook={};
        dock.pairFlight=false;
        if(!flight.Piloted() && flightView.awaitingArrival!=ShipOwner())session.RequestPilot(Multiplayer::MaxShips);
        pilotPending=false;
        const bool waitingAtHelm=cabin.helmSeated;
        if(waitingAtHelm)session.RequestSeat(Multiplayer::MaxShips,0);
        leaveSeatStart=-1;
        const bool seated=!cabin.consolePilot;
        if(seated){
            const auto look=waitingAtHelm?glm::transpose(shipAxes)*cameraFront:ExplorerInteraction::CockpitLook();
            cabin.Transfer(cabin.HelmEye(),look,true);
            cabin.startBones=Astronaut::PilotPose(flightSticks,look,1.f,astronaut.PilotRig(),cabin.suit.adultScale);
        }else cabin.ConsoleSwitch();
        heading=glm::transpose(shipFrame)*glm::dmat3(shipAxes);
        if(!cabin.walking){
            pilot.boost=false;
            pilot.requestedVelocity={};
            pilot.launching=false;
            pilot.steering={};
            pilot.rollRate=0;
        }
        cabin.ReleaseControl();
        if(seated){
            cabin.thirdPerson=false;
            cabin.feet={0,cabin.HelmOffset().z+PilotSeat::stand};
            cabin.suit=SuitPhysics{};
            WalkShip(0,{},false);
        }
        fieldOfView=68;
        cameraUp=shipAxes[1];
        if(!waitingAtHelm)cameraFront=shipAxes[2];
    }else if(cabin.AtControls()){
        if(!ShipAllowed(ShipOwner())){ShowStatusToast("Access required   Scan a keycard at the hatch");return;}
        ShowStatusToast(cabin.GrandSalon()?"Hold F   Select Flight control":"E   Sit at helm");
        nextFlightStatus=glfwGetTime()+1.4;
        return;
    }else if(cabin.AtDoor() && (flight.Piloted() || PassengerWarping())){
        ShowStatusToast("Ship sealed during FTL");return;
    }else if(cabin.AtDoor() && DockEngaged()){
        ShowStatusToast("Alt+D   Release the dock from the helm first");
        return;
    }else if(pilot.grounded && cabin.AtDoor() && !cabin.Inside() && (!cabin.open || !cabin.rampEnabled)){
        SetAirlock(true,true);
    }else if(cabin.CanToggleDoor(pilot.grounded)){
        SetAirlock(!cabin.open,cabin.rampEnabled);
    }else{
        ShowStatusToast(cabin.OnThreshold()?"Step clear of the doors":
            "Approach the rear hatch or pilot seat");
        nextFlightStatus=glfwGetTime()+1.4;
        return;
    }
    nextFlightStatus=0;
    UpdatePlaybackControls();
    SyncCameraAngles();
}

// Membership can change after boarding, including while the lift is moving.
// Finish the ride before relocating the occupant and preserve any injury.
void WindowManager::EnforceCrewAccess(){
    if(!pilot.Active() || !cabin.grand || cabin.CruiseLevel()!=3 || cabin.liftTime>0 ||
       !session.Active() || session.CrewAccess(ShipOwner()))return;
    if(cabin.passenger>=0 || cabin.pendingSeat>=0 || session.SeatedShip(session.Self())==ShipOwner())
        session.RequestSeat(Multiplayer::MaxShips,0);
    const bool carried=rescue.carrier<Multiplayer::MaxPlayers;
    if(carried || rescue.passenger<Multiplayer::MaxPlayers)session.ReleaseCarry();
    EndShipFocus();
    cabin.ReturnToPromenade();
    if(cabin.downed)
        deckRagdoll.Begin(carried?rescue.deckPose:deckRagdoll.Bones(),cabin.suit.Height(),{},false);
    ResetRescue();
    sceneCacheValid=false;
    ShowStatusToast("Returned to promenade   Crew & boardroom requires the ship owner's party");
    nextFlightStatus=glfwGetTime()+2.;
}

bool WindowManager::PassengerPanelActive()const{
    return shipFocus && passengerPanelDeck && pilot.Active() && cabin.CruiseLevel()==passengerPanelDeck &&
           cabin.AtPassengerLift() && !cabin.downed && !cabin.amenities.Busy() && !RescueBusy();
}

bool WindowManager::LiftAvailable(float car){
    if(!session.Active())return true;
    const auto ship=ShipOwner();
    for(const auto& visitor:session.Visitors()){
        const auto& p=visitor.pose;
        if(p.mode!=Multiplayer::Pose::Suit || p.walking!=ship+1)continue;
        if(std::abs(p.rampFoot-car)<=.5f){
            ShowStatusToast("Elevator occupied   Wait for the other rider to arrive");
            nextFlightStatus=glfwGetTime()+1.5;
            return false;
        }
    }
    return true;
}

void WindowManager::WalkShip(float dt,glm::vec2 input,bool run){
    if(passengerPanelDeck && !PassengerPanelActive())EndShipFocus();
    if(cabin.approachTime>0 && (glm::dot(input,input)>.001f || !cabin.FreeToFly() || cabin.upper ||
       cabin.ring.aboard || shipFocus || RescueBusy() || cabin.amenities.Busy()))cabin.approachTime=0;
    if(cabin.helmSeated || cabin.pendingSeat==Multiplayer::HelmSeat)return;
    if(dt>0 && cabin.seatTime>0)return;
    if(cabin.liftTime>0){
        const auto look=glm::transpose(shipAxes*cabin.ring.Frame())*cameraFront;
        glm::vec2 forward(look.x,look.z);
        forward=glm::length(forward)>.001f?glm::normalize(forward):glm::vec2(0,1);
        cabin.RideLift(glm::clamp(dt,0.f,.1f),input,forward);
        const auto frame=shipAxes*cabin.ring.Frame();
        cameraUp=frame[1];cameraFront=glm::normalize(frame*look);
        if(cabin.liftTime<=0){SyncCameraAngles();nextFlightStatus=0;EnforceCrewAccess();}
        return;
    }
    if(cabin.ring.aboard){WalkRing(dt,input,run);return;}
    cabin.enclosedBridge=(cabin.floorDock || (cabin.open && cabin.rampEnabled)) && !pilot.grounded && (!carrierHull || cabin.loading) &&
        FleetCollision::Enclosed(ShipSnapshot(),WorldShips());
    dt=glm::clamp(dt,0.f,.1f);
    cabin.suit.style=astronaut.style;
    cabin.suit.adultScale=unsigned(astronaut.style)<2?Appearance::HeightScale(astronaut.look):1.f;
    if(cabin.amenities.Sleeping()){
        ResolveBedSpot(dt);
        if(!cabin.amenities.Sleeping())return;
        if(glm::dot(input,input)>0){
            UseAmenity(ShipAction::Sleep);
            return;
        }
    }
    if(Serve(dt,cabin.walking && !cabin.downed &&
                               cabin.passenger<0 && !RescueBusy() && socialStatus==Multiplayer::SocialStatus::None &&
                               ShipAllowed(ShipOwner()),input))return;
    if(cabin.downed){
        if(rescue.carrier==Multiplayer::MaxPlayers)StepDeckRagdoll(dt);
        return;
    }
    if(dt>0)input=SocialWalk(input,run);
    if(rescue.passenger<Multiplayer::MaxPlayers){
        run=false;
        input*=.72f/std::max(1.f,glm::length(input));
    }
    if(cabin.passenger>=0){
        if(cabin.GrandSalon() && cabin.passenger<GrandDeck::officeSeats && input.x!=0){
            const float angle=-input.x*dt*1.86f;
            cabin.swivel=std::remainder(cabin.swivel+angle,glm::two_pi<float>());
            cameraFront=glm::angleAxis(angle,shipAxes[1])*cameraFront;
            sceneCacheValid=false;
        }
        return;
    }
    if(CabinEva())RotateEva(dt);
    else evaTurn={};
    auto look=glm::transpose(shipAxes)*cameraFront;
    auto forward=glm::vec2(look.x,look.z);
    forward=glm::length(forward)>.001f?glm::normalize(forward):glm::vec2(0,1);
    auto ground=[&](glm::vec2 p){
        const auto point=pilot.position+heading*glm::dvec3(p.x,0,p.y);
        return float(HullFloor(pilot.body,glm::normalize(point),shipVariant)-glm::length(point));
    };
    const auto acceleration=DeckAcceleration();
    const float gravity=cabin.WalkingGravity(acceleration,suitFlight,pilot.passage.Active(),astronaut.Helmeted());
    // Sample the local ground once per step. The suit does many foot probes.
    const auto h=(!pilot.grounded || cabin.Inside())?cabin.rampFoot:ground(cabin.feet);
    // The pilot keeps the ship frame while walking outside a parked
    // Explorer, even though the usual planet landing anchor was released.
    const bool outside=pilot.grounded && !cabin.Inside() && !cabin.CargoFloor(cabin.feet);
    auto pelvis=cabin.Pelvis();
    if(dt<=0)pelvis.y=h+.88f;
    const auto start=pilot.position+heading*glm::dvec3(pelvis);
    SurfaceCollision contacts(start,{},SurfaceCollision::Shape::Standing);
    if(outside && inStarSystem)starSystem.GatherSuitContacts(pilot.body,contacts,false);
    if(outside)CollectVehicles(contacts,pilot.body);
    // Interior cargo lives in deck metres, even when the parent is in orbit.
    const bool onDeck=cabin.Inside() || cabin.OnRamp() || cabin.CargoFloor(cabin.feet);
    const bool floating=gravity<.04f && (cabin.Inside() || (!pilot.grounded && onDeck));
    SurfaceCollision deckContacts(glm::dvec3(pelvis),{},floating?SurfaceCollision::Shape::Flying:
        SurfaceCollision::Shape::Standing,{},0,{0,1,0});
    const auto aboard=ShipOwner();
    const auto collectCargo=[&](const ParkedVehicle& item){
        if(!item.deck.Active() || item.deck.owner!=aboard || item.held || !Fleet::Known(item.model) ||
           item.condition.Destroyed() || item.deck.generation!=session.ShipGeneration(aboard))return;
        FleetCollision::Object(item.model).Collect(deckContacts,item.deck.axes,item.deck.position);
    };
    for(const auto& item:surfaceVehicles)collectCargo(item);
    for(const auto& item:remoteVehicles)collectCargo(item);
    VisitPlaced(collectCargo);
    if(outside)FleetCollision::Collect(contacts,ShipSnapshot(),false,GearPosition(ShipOwner()));
    auto footing=[&](glm::vec2 p){
        if(!outside)return h;
        const glm::vec2 delta=p-cabin.feet;
        const auto offset=heading*glm::dvec3(delta.x,0,delta.y);
        return float(pelvis.y+contacts.Floor(offset,h-pelvis.y));
    };
    SuitImpact::Contact contact;
    auto constrain=[&](glm::vec3 attempted){
        if(dt<=0)return attempted;
        const auto incoming=glm::dvec3(attempted)/double(dt);
        auto speed=incoming;
        double peak=VehicleImpact(pilot.body,pelvis,attempted,dt,true);
        auto travel=heading*deckContacts.Sweep(glm::dvec3(attempted),&speed,&peak);
        if(session.Active()){
            auto suit=BodyPhysics::Suit(start+travel,heading*speed);
            if(ResolvePlayerContacts(pilot.body,suit,heading,false,start,&peak))
                travel=suit.position-start;
        }
        if(outside){
            speed=heading*speed;
            peak=std::max(peak,VehicleImpact(pilot.body,start,travel,dt,false));
            travel=contacts.Sweep(travel,&speed,&peak);
        }
        contact.Record(peak,glm::vec3(incoming));
        auto move=glm::vec3(glm::transpose(heading)*travel);
        move.y=glm::clamp(move.y,std::min(0.f,attempted.y),std::max(0.f,attempted.y));
        return move;
    };
    const auto before=cabin.feet;
    using Approach=ExplorerCabin::Approach;
    const bool aftLift=cabin.approach==Approach::AftLift;
    const bool cargoDoor=carrierHull && before.y<CargoDeck::front;
    const float door=float(cargoDoor?HubDeck::cargoThreshold:HubDeck::shipThreshold);
    glm::vec3 guideThrust{};
    if(cabin.approachTime>0){
        cabin.approachTime=std::max(0.f,cabin.approachTime-dt);
        if(aftLift){
            const auto ships=WorldShips();
            const auto* mate=ShipDocking::Partner(ShipSnapshot(),ships);
            if(!mate || mate->owner!=cabin.approachTarget || !ShipDocking::Bottom(*mate) ||
               session.ShipGeneration(mate->owner)!=cabin.approachGeneration || dock.releaseToken)
                cabin.approachTime=0;
        }else if(pilot.stationParent>=Multiplayer::MaxShips || (cabin.approach==Approach::Cargo)!=cargoDoor)
            cabin.approachTime=0;
        if(!cabin.approachTime)ShowStatusToast("Check the docking link and clear the walkway");
        else{
            run=false;
            const float target=aftLift?ShipDocking::Lift::PadZ(false,false):door;
            const auto travel=glm::vec2(0,target-.18f)-before;
            input=HubDeck::GuideInput(travel,forward);
            if(floating){
                // Guide the pack in deck axes, even when the player looks
                // straight up. Brake toward the walk plane below the lintel.
                const float height=cabin.Floor(before,cabin.rampFoot)+.88f;
                auto velocity=glm::vec3(travel.x,height-pelvis.y,travel.y)*2.f;
                velocity/=std::max(1.f,glm::length(velocity)/1.35f);
                const auto drive=(velocity-cabin.Velocity())*3.f;
                guideThrust={-drive.x,drive.y,drive.z};
            }
        }
    }
    const bool guided=cabin.approachTime>0;
    const auto hit=floating?cabin.Float(dt,guided?guideThrust:PackInput(input,run),guided?glm::vec3(0,0,1):look,
                                        run,constrain,guided?glm::vec3(0,1,0):glm::transpose(shipAxes)*cameraUp,acceleration):
        cabin.Walk(dt,input,forward,run,gravity,footing,constrain,std::asin(glm::clamp(look.y,-1.f,1.f)));
    if(pilot.grounded && dt>0){
        const float scale=glm::clamp(std::sqrt(gravity/9.81f),.53f,1.16f);
        const float runWeight=glm::smoothstep(1.7f,3.8f,glm::length(cabin.suit.Velocity())/scale);
        cabin.chaseSprint=glm::mix(cabin.chaseSprint,runWeight,1.f-std::exp(-4.4f*dt));
        cabin.chaseLag=(cabin.chaseLag+pelvis.y-cabin.suit.Height())*
                       std::exp(-dt*(cabin.suit.Airborne()?24.f:10.f));
    }
    contact.Record(hit.speed,hit.velocity);
    if(dt>0 && contact.Hard() && RescueDeck()){
        RecordImpact(contact.speed,std::abs(contact.velocity.y)>contact.speed*.7);
        if(RescueBusy())session.ReleaseCarry();
        EndShipFocus();
        packThrust=0;
        ToggleDeckRagdoll(&contact.velocity);
        sceneCacheValid=false;
    }else{
        if(!floating && !cabin.suit.Airborne())
            PlayFootfall(cabin.suit.Footfall(),cabin.suit.RunningStep(),glm::distance(before,cabin.feet),dt);
        // The station entrance is a pressure lift, not a ramp into vacuum.
        // Trigger on walking into the doorway, never on spawn or return.
        if(pilot.stationParent<Multiplayer::MaxShips && !shipFocus && glm::dot(input,input)>0 &&
           std::abs(cabin.feet.x)<=HubDeck::carHalfWidth && cabin.feet.y<=door &&
           cabin.feet.y>(cargoDoor?CargoDeck::rear:ExplorerCabin::sill) && (guided || cabin.feet.y<before.y ||
           input.y*glm::dot(cameraFront,shipAxes[2])<-.2f) && UseStationAirlock(true))return;
        if(guided && aftLift && cabin.feet.y<=ShipDocking::Lift::PadZ(false,false) &&
           CallPortLift())return;
        // Cross the centre of the pad under walking input. Spawning on it,
        // arriving from the other deck and drifting past in EVA do not cycle it.
        if(cabin.enclosedBridge && !floating && !cabin.upper && glm::dot(input,input)>0 && cabin.feet.y<before.y){
            const auto threshold=ShipDocking::Lift::PadZ(ShipDocking::Bottom(carrierHull,shipVariant),carrierHull)-.03f;
            if(before.y>=threshold && cabin.feet.y<threshold)CallPortLift();
        }
    }
}

bool WindowManager::ResolvePlayerContacts(int body,BodyPhysics::Body& actor,const glm::dmat3& axes,
                                          bool ship,glm::dvec3 start,double* impactSpeed)const{
    // Match the rotating coordinates sent by ShareView. Visitors excludes
    // the local peer. Its snapshots are kinematic, owned by the other client.
    bool contact=false;
    for(const auto& visitor:WorldVisitors()){
        const auto& pose=visitor.pose;
        if(!ship && pose.mode==Multiplayer::Pose::Suit && RescuePartner(visitor.id))continue;
        if(pose.system!=(inStarSystem?activeSystemTarget:0) || pose.body!=body)continue;
        const bool otherShip=pose.mode==Multiplayer::Pose::Ship;
        // Real hulls are resolved in pairs, never as stationary visitors.
        // Their passengers must not act as additional immovable obstacles.
        if(ship && (pose.walking || (otherShip && (session.Active() || fighterView.drill.active ||
                                                  visitor.id!=fighterView.practice.owner))))continue;
        // Suits use the rendered hull and moving door meshes. A second coarse
        // ship box here would seal the doorway and push walkers off the roof.
        if(!ship && otherShip && body>=0)continue;
        if(!otherShip && pose.mode!=Multiplayer::Pose::Suit)continue;
        const glm::dmat3 basis(pose.axes);
        BodyPhysics::Body peer;
        // EVA poses arrive in system coordinates. Subtract the station
        // before converting to metres to retain suit-scale precision.
        peer.position=(body<0?pose.position-blackHole.SpacecraftPosition():pose.position)*Astronomy::metresPerAu;
        if(impactSpeed && !ship && !otherShip){
            if(!pose.walking)peer.velocity=visitor.suitVelocity;
            else if(pilot.Active() && pose.walking==ShipOwner()+1)
                peer.velocity=basis*visitor.suitVelocity;
        }
        BodyPhysics::Ramp ramp;
        if(otherShip && (pose.ramp>.001f || (pose.variant==Multiplayer::LyraHull && pose.hatch>=.999f))){
            ramp.sill={0,ExplorerCabin::deck,ExplorerCabin::sill};
            const auto reach=pose.variant==Multiplayer::LyraHull?
                ExplorerCabin::FoldingExtension(pose.hatch,pose.ramp,pose.rampFoot):ExplorerCabin::RampExtension(pose.ramp);
            ramp.tip=glm::mix(ramp.sill,glm::dvec3(0,pose.rampFoot,ExplorerCabin::edge),double(reach));
        }
        contact|=BodyPhysics::PlayerContact(actor,axes,ship,peer,basis,otherShip,start,ramp,impactSpeed);
        if(otherShip && pose.walking){
            peer.position+=basis*glm::dvec3(pose.crew);
            contact|=BodyPhysics::PlayerContact(actor,axes,ship,peer,basis,false,start);
        }
    }
    return contact;
}

void WindowManager::FlyShip(float dt){
    const int body=pilot.body;
    auto frame=ShipFrame(body,simulationTime);
    UpdatePassenger();
    auto front=glm::transpose(shipFrame)*glm::dvec3(cameraFront);
    auto viewUp=glm::transpose(shipFrame)*glm::dvec3(cameraUp);
    const auto deckInverse=glm::transpose(shipAxes*cabin.ring.Frame());
    const auto deckLook=deckInverse*cameraFront,deckUp=deckInverse*cameraUp;
    if(!replica && shipVariant==Multiplayer::EnduranceHull)cabin.ring.drive.Advance(dt);
    const auto collisionAxes=glm::transpose(shipFrame)*glm::dmat3(shipAxes);
    shipFrame=frame;
    const bool inputEnabled=isFocused && !EditingText() && !engineMenu.Open();
    const auto down=[&](int key){
        // Keep polling forward and reverse at the helm while the cockpit cursor is active.
        const bool thrustKey=!cabin.walking && (key==GLFW_KEY_W || key==GLFW_KEY_S);
        return inputEnabled && (!shipFocus || thrustKey) && engineMenu.bindings.Get(window,key)==GLFW_PRESS;
    };
    const bool fast=down(GLFW_KEY_LEFT_SHIFT) || down(GLFW_KEY_RIGHT_SHIFT);
    const bool alt=down(GLFW_KEY_LEFT_ALT) || down(GLFW_KEY_RIGHT_ALT);
    const float right=float((!alt && down(GLFW_KEY_D))-down(GLFW_KEY_A)),ahead=float(down(GLFW_KEY_W)-down(GLFW_KEY_S));
    dt=glm::clamp(dt,0.f,.1f);
    const bool mouth=body==WormholeTransit::MouthBody;
    if(replica)cabin.AnimateCrewTime(dt);
    else cabin.Animate(dt);
    cabin.SetFittings(shipVariant,fighterHull,carrierHull);
    cabin.luxury=Multiplayer::LuxuryTier(shipVariant);cabin.grand=Multiplayer::GrandYacht(shipVariant);
    cabin.carrier=carrierHull;
    cabin.endurance=shipVariant==Multiplayer::EnduranceHull;
    if(carrierHull){
        if(!session.Active())cargoRamp=CargoDeck::AdvanceGate(cargoRamp,cargoOpen,dt);
        cabin.loading=cargoOpen && cargoRamp>=1.f;
        if(pilot.grounded)cabin.rampFoot=-ExplorerCabin::belly;
    }
    const auto oldUp=glm::normalize(pilot.position);
    glm::dvec3 thrust{};
    const bool attached=FollowDock(dt,front,viewUp);
    const bool coupled=pilot.stationParent<Multiplayer::MaxShips || dock.Locked() ||
        session.Docking(ShipOwner()).phase==Multiplayer::DockPhase::Linked;
    const bool pairedDrive=coupled && !attached && DockControlWhole();
    if(coupled && !pairedDrive && !replica){
        // Own-ship mode keeps local systems available, but neither helm
        // may pull against a sealed docking bridge or brake the other's orbit.
        pilot.assist=ExplorerFlight::Assist::Manual;
        pilot.stabilizing=pilot.boost=pilot.braking=pilot.landingMode=pilot.launching=false;
        pilot.requestedVelocity={};pilot.steering={};pilot.rollRate=0;
        pilot.CutThrust();
    }
    const bool sealed=!cabin.open && !cabin.rampEnabled && cabin.door==0 && cabin.ramp==0 &&
        (!carrierHull || (!cargoOpen && cargoRamp<=0));
    const auto water=SurveyWater(pilot,shipVariant);
    const double keel=glm::length(pilot.position)-ExplorerFlight::clearance;
    const bool diving=!coupled && water.depth>.4 && (sealed || water.Wet(glm::length(pilot.position)));
    const bool wet=diving && keel<=water.surface+.02;
    pilot.immersed=wet;
    if(wet && !replica && (cabin.open || cabin.rampEnabled))SetAirlock(false,false);
    const bool controls=!attached && (!coupled || pairedDrive) && !replica && shipPowered && !cabin.walking && (!pilot.grounded || sealed);
    const int vertical=down(GLFW_KEY_SPACE)-(down(GLFW_KEY_LEFT_CONTROL) || down(GLFW_KEY_RIGHT_CONTROL));
    const bool dragging=controls && shipFocus && heldGrip!=ShipAction::None && inputEnabled &&
        glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
    const auto move=dragging && heldGrip==ShipAction::TranslateGrip?gripInput:glm::vec2(-right,ahead);
    const auto turn=dragging && heldGrip==ShipAction::SteerGrip?gripInput:glm::vec2(0);
    const ShipCollision::Previous shipStart(pilot.position,pilot.velocity,!pilot.grounded);
    glm::dvec3 seatMotion{};
    bool taxi=!attached && !replica && !wet && TaxiShip(dt,front,viewUp,dragging?-turn.x:right,move.y,vertical,controls);
    if(wet && !controls && !replica){
        pilot.requestedVelocity={};
        pilot.boost=pilot.launching=false;
    }
    if(controls && !taxi){
        pilot.manualPower=shipPower;
        if(dragging)pilot.steering+=glm::dvec2(turn)*(1.5*dt);
        pilot.Steer(dt,down(GLFW_KEY_E)-down(GLFW_KEY_Q),front,viewUp);
        if(wet)pilot.DiveControls(front,viewUp,{-move.x,vertical,move.y},down(GLFW_KEY_BACKSPACE));
        else if(dock.ManualApproach())
            thrust=dock.ManualThrust(pilot,front,viewUp,{-move.x,vertical,move.y},down(GLFW_KEY_BACKSPACE),fast,dt);
        else{
            thrust=pilot.Controls(front,viewUp,{-move.x,vertical,move.y},down(GLFW_KEY_BACKSPACE),fast);
            if(!coupled && !carrierHull && shipVariant!=Multiplayer::EnduranceHull &&
               pilot.stabilizing && pilot.assist==ExplorerFlight::Assist::Manual && (session.Active() || HasUnattended()))
                for(const auto& carrier:WorldShips())
                    if(CargoFlight::Guide(pilot,carrier,inStarSystem?activeSystemTarget:0,dt))break;
        }
    }
    // Left stick commands strafe and surge. The right mirrors the flight
    // controller's remaining mouse turn and bank. Smooth at real-time dt.
    glm::vec4 command{};
    if(controls){
        command={move.x,move.y,float(pilot.steering.x*7.-pilot.rollRate*.38),
                 float(-pilot.steering.y*7.)};
        if(taxi)command={float(down(GLFW_KEY_Q)-down(GLFW_KEY_E)),ahead,-right,0};
        if(dragging)command={move.x,move.y,turn.x,turn.y};
    }
    if(!replica)flightSticks=glm::mix(flightSticks,glm::clamp(command,-1.f,1.f),1.f-std::exp(-16.f*dt));
    const auto start=pilot.position;
    const double step=dt; // Boost changes available thrust, never elapsed time.
    const auto fuel=pilot.fuel;
    const bool parkedBefore=pilot.grounded;
    // A docked follower shares its leader's trajectory but its own
    // orientation and nose radius determine which surfaces burn.
    if(!mouth && !replica && !taxi && !wet && !pilot.grounded && !Multiplayer::Station(shipVariant))
        hullCoating.Expose(glm::transpose(heading)*pilot.velocity,pilot.AmbientDensity(glm::length(pilot.position)),
                           AtmosphericFlight::NoseRadius(shipVariant,carrierHull,fighterHull),step);
    if(!attached && !replica && !taxi){
        if(mouth)WormholeTransit::AdvanceNearMouth(pilot,inStarSystem,simulationTime,step,thrust);
        else if(pairedDrive){
            const auto left=glm::normalize(glm::cross(viewUp,front));
            const auto nose=glm::normalize(front);
            const double beforeJets=pilot.load.mateFuel;
            const auto solved=ShipDocking::AdvancePair(pilot,heading,{left,glm::cross(nose,left),nose},step,thrust,
                [&](glm::dvec3 up){return FlightSurface(body,frame*up);});
            front=solved[2];viewUp=solved[1];
            if(beforeJets>pilot.load.mateFuel){
                const auto slot=Multiplayer::ShipSlot(dock.partner);
                if(dock.partner==LocalShipId(slot) && unattended[slot].body>=0)
                    unattended[slot].fuel=std::min(unattended[slot].fuel,pilot.load.mateFuel);
                if(session.Active())session.BurnDockJets(ShipOwner(),beforeJets-pilot.load.mateFuel);
            }
        }
        else if(!pilot.grounded || (shipPowered && sealed))
            pilot.Advance(step,thrust,[&](glm::dvec3 up){
                // Approach the water slowly before switching the landing
                // target to the bottom. Open hulls still stop on the surface.
                if(diving && keel<water.surface+4.)return ShipWater(body,up).Floor();
                return FlightSurface(body,frame*up);
            },nullptr,wet,shipPowered);
        else{pilot.CutThrust();pilot.impactSpeed=0;}
        hullCondition.Fly(shipPowered?step:0.,fuel-pilot.fuel);
        if(!pilot.grounded || parkedBefore)hullCondition.Impact(pilot.impactSpeed);
        if(pilot.impactSpeed>0)seatMotion=ShipCollision::SeatMotion(collisionAxes,pilot.impactDelta,{});
    }
    const bool nearSurface=!mouth && !OrbitalBody(body) && pilot.Altitude()<30000. && glm::distance(start,pilot.position)>1e-6;
    const bool visitors=session.Active() || (HasPulseBank() && fighterView.practice.body>=0);
    if(!attached && !replica && !pilot.passage.Active() && !pilot.grounded && (nearSurface || visitors)){
        auto hull=pilot.RigidBody();
        bool contact=nearSurface && inStarSystem && starSystem.ConstrainShip(body,hull,collisionAxes,start);
        if(nearSurface){
            for(auto& object:surfaceVehicles)if(VehicleHere(object,body) && object.deck.owner!=ShipOwner())
                contact|=object.Collide(hull,collisionAxes,true,start);
            auto collide=[&](const ParkedVehicle& vehicle){
                if(!VehicleHere(vehicle,body) || vehicle.deck.owner==ShipOwner())return;
                auto other=static_cast<const VehiclePhysics::State&>(vehicle);
                contact|=other.Collide(hull,collisionAxes,true,start);
            };
            for(const auto& vehicle:remoteVehicles)collide(vehicle);
            VisitPlaced(collide);
        }
        if(visitors)contact|=ResolvePlayerContacts(body,hull,collisionAxes,true,start);
        if(contact){
            const auto delta=hull.velocity-pilot.velocity;
            hullCondition.Impact(glm::length(delta));
            if(hullCondition.Destroyed())
                seatMotion=ShipCollision::SeatMotion(collisionAxes,delta,hull.angularVelocity-pilot.angularVelocity,
                                                     cabin.OccupantPosition());
            pilot.ApplyContact(hull);
            pilot.assist=ExplorerFlight::Assist::Manual;
            pilot.stabilizing=pilot.boost=pilot.braking=false;
        }
    }
    if(!session.Active() && !pilot.passage.Active() && HasUnattended() && dt>0){
        auto own=ShipSnapshot();
        for(unsigned slot=0;slot<unattended.size() && own.health>0;++slot){
            auto& other=unattended[slot];
            if(other.body!=body || freight.Linked(own.owner,other.owner))continue;
            if(dock.partner==other.owner && (attached || dock.Locked() || dock.InCaptureLane(own)))continue;
            if(!ShipCollision::Advance(own,shipStart,other,fleetStarts[slot],attached || dock.Locked(),
                visitingDocks[slot].Locked(),{},&seatMotion,nullptr,&freight))continue;
            pilot.position=own.position;pilot.velocity=own.velocity;pilot.angularVelocity=own.angularVelocity;
            pilot.grounded=own.grounded!=0;
            if(!parkedBefore && pilot.grounded && other.carrier && freight.Linked(own.owner,other.owner)){
                // Keep the deck frame supplied by touchdown. Terrain
                // transport would tilt the gear and drop the ramp below it.
                taxi=true;
                heading=glm::dmat3(own.axes);front=heading[2];viewUp=heading[1];
                cabin.rampFoot=own.rampFoot;
                pilot.gearUp=pilot.manualGear=pilot.launching=false;
                pilot.requestedVelocity={};pilot.steering={};pilot.rollRate=0;
                pilot.CutThrust();
            }
            pilot.assist=ExplorerFlight::Assist(own.assist);
            pilot.stabilizing=own.stabilizing;pilot.landingMode=own.landingMode;
            pilot.boost=pilot.braking=false;
            if(own.health<float(hullCondition.Health()))hullCondition.Restore(own.health,hullCondition.wear);
            if(other.health<=0){ShipDestroyed(other);ForgetShip(slot);}
        }
    }
    if(!attached && !replica && !taxi && pilot.grounded && !parkedBefore)
        hullCondition.Impact(pilot.impactSpeed);
    if(hullCondition.Destroyed()){
        ShipDestroyed(ShipSnapshot(),session.ShipGeneration(ShipOwner()));
        PublishShip();LeaveWreck(seatMotion);return;
    }
    if(hullCondition.Broken() && shipPowered){
        shipPowered=false;pilot.assist=ExplorerFlight::Assist::Manual;
        pilot.stabilizing=pilot.boost=pilot.braking=false;pilot.CutThrust();
    }
    if(!attached && !replica){
        if(cabin.walking && !pilot.grounded){
            if(pilot.RotateDeck(dt,heading))front=heading*glm::dvec3(deckLook);
        }else if(!pairedDrive && !taxi)pilot.RotateFromContact(dt,front,viewUp);
    }
    auto up=glm::normalize(pilot.position);
    // Parallel transport the view and deck as the local vertical turns in orbit.
    auto transport=[&](glm::dvec3 v){return v-(up+oldUp)*(glm::dot(v,up)/(1.+glm::dot(oldUp,up)));};
    if(taxi || attached){ /* Taxi and docking supply the deck attitude. */ }
    else if(!pilot.grounded){
        // The deck keeps its attitude while the pilot walks around.
        if(!cabin.walking){
            front=glm::normalize(front);
            auto left=glm::normalize(glm::cross(viewUp,front));
            heading=glm::dmat3(left,glm::cross(front,left),front);
        }
    }else{
        // Only tangent vectors can be parallel transported by this formula.
        // Preserve the vertical component of the walking camera separately.
        const double elevation=cabin.walking?glm::dot(front,oldUp):0.;
        front=glm::normalize(transport(front-oldUp*elevation)+up*elevation);
        if(std::abs(glm::dot(front,up))>.997)front=glm::normalize(front+heading[2]*.12);
        auto left=glm::cross(up,cabin.walking?transport(heading[2]):front);
        if(glm::length(left)<.001)left=glm::cross(up,std::abs(up.x)<.9?glm::dvec3(1,0,0):glm::dvec3(0,1,0));
        left=glm::normalize(left);
        heading=glm::dmat3(left,up,glm::cross(left,up));
        if(!cabin.walking)front=heading[2];
    }
    cameraUp=glm::vec3(frame*heading[1]);cameraFront=glm::vec3(frame*front);
    shipAxes=glm::mat3(frame*heading);
    if(!replica && !taxi && pilot.grounded && !parkedBefore){
        const auto foot=pilot.position+heading[2]*double(ExplorerCabin::edge);
        cabin.rampFoot=float(glm::clamp(HullFloor(body,glm::normalize(foot),shipVariant)-glm::length(foot),-9.,9.));
    }
    if(!pilot.grounded && !coupled && !attached && !replica)cabin.rampFoot=-ExplorerCabin::belly;
    if(coupled && !attached && !replica)SyncDockedMate();
    if(dock.ManualApproach() && dock.request)session.SetDockApproach(ShipSnapshot(),dock.reference);
    RefreshGravitySource();
    if(cabin.walking){
        if(cabin.inPortLift){
            // Keep any mouse movement since the previous frame in the lift's
            // moving basis, even as the receiving ship rolls during transit.
            portLift.look=glm::normalize(glm::transpose(cabin.portAxes)*deckLook);
            RidePortLift(dt);
            auto& eye=inStarSystem?starSystem.camera:cameraPos;
            eye=ShipCenter(pilot.body,simulationTime)+shipFrame*(pilot.position+heading*glm::dvec3(cabin.Eye()))/Astronomy::metresPerAu;
            sceneCacheValid=false;
            return;
        }
        const auto basis=shipAxes*cabin.ring.Frame();
        if(CabinFloating()){
            deckAlignTime=.38f;
            cameraFront=glm::normalize(basis*deckLook);
            cameraUp=glm::normalize(basis*deckUp);
        }else if(deckAlignTime>0 && cabin.FreeToFly()){
            // Settle onto the deck over the remaining blend, rotating the
            // entire view together even when entering the hatch upside down.
            const auto up=glm::normalize(basis*deckUp);
            // Opposed docks can meet ceiling-to-floor. At exactly 180 degrees
            // roll about the travel direction, avoiding an arbitrary U-turn.
            auto rotation=glm::quat(up,basis[1]);
            if(glm::dot(up,basis[1])<-.9999f){
                const auto flat=glm::vec3(deckLook.x,0,deckLook.z);
                auto axis=glm::length(flat)>.001f?glm::normalize(flat):glm::vec3(0,0,1);
                // Roll the helmet towards the aisle to clear the wall.
                if(cabin.InTunnel(cabin.feet.y) && axis.z*cabin.feet.x>0)axis=-axis;
                rotation=glm::quat(0.f,basis*axis);
            }
            const auto align=glm::slerp(glm::quat(1,0,0,0),rotation,std::min(1.f,dt/deckAlignTime));
            deckAlignTime=std::max(0.f,deckAlignTime-dt);
            cameraFront=glm::normalize(align*(basis*deckLook));
            cameraUp=glm::normalize(align*up);
        }else{
            deckAlignTime=0;
            evaTurn={};
            if(cabin.ring.aboard || cabin.RingRide())cameraFront=basis*deckLook;
            if(std::abs(glm::dot(cameraFront,basis[1]))>.999f)cameraFront=basis[2];
        }
        if(cabin.ring.aboard && cabin.BedView())cameraUp=basis[1];
        // A newly spawned ship can deploy its ramp in front of a stationary
        // walker. Only a crossing out of the support area is a disembark.
        const bool alreadyOutside=pilot.grounded && cabin.LeftGroundRamp();
        WalkShip(dt,{right,ahead},fast);
        if(!pilot.Active())return; // Crossed a station pressure door.
        if(CrossDock())return;
        if(rescue.carrier==Multiplayer::MaxPlayers && (cabin.SteppedOffRamp(pilot.grounded) ||
           (pilot.grounded && cabin.LeftGroundRamp() && (!alreadyOutside || glm::length(cabin.feet)>18.f)))){
            LeaveHull();return;
        }
    }
    auto center=ShipCenter(body,simulationTime);
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=center+frame*pilot.position/Astronomy::metresPerAu;
    if(cabin.walking && !cabin.helmSeated)eye+=glm::dvec3(shipAxes*cabin.Eye())/Astronomy::metresPerAu;
    sceneCacheValid=false;
    if(glfwGetTime()<nextFlightStatus)return;
    nextFlightStatus=glfwGetTime()+.25;
    if(pilot.passage.Active()){
        const auto remaining=(1.-pilot.passage.fraction)*pilot.passage.Duration(pilot.position,pilot.Speed());
        std::ostringstream message;
        message<<"Wormhole   /   "<<(inStarSystem?"Gargantua":"Saturn")
               <<"   /   "<<std::fixed<<std::setprecision(1)<<remaining<<" s to exit";
        ShowStatusToast(message.str());
    }else if(cabin.RingRide()){
        const float t=cabin.ring.aboard?cabin.liftTime:RingDeck::duration-cabin.liftTime;
        const char* stage=t>RingDeck::duration?"Ring boarding":t<RingDeck::approach?"Flight deck":t<RingDeck::hub?"Axial shaft":
            t<RingDeck::coupled?"Rotating hub":"Radial shaft";
        ShowStatusToast(std::string("Endurance elevator   /   ")+stage+"   /   "+
                        std::to_string(int(std::ceil(cabin.liftTime)))+" s   WASD  Move   Space  Jump");
    }else if(cabin.Climbing()){
        ShowStatusToast("Climbing through the airlock");
    }else if(cabin.liftTime>0 && cabin.liftDestination){
        ShowStatusToast(std::string(cabin.PassengerRide()?"Passenger lift   /   ":cabin.SkyRide()?
            "Command lift   /   ":"Crew lift   /   ")+ExplorerInteraction::LiftStop(cabin.liftDestination));
    }else if(cabin.SkyRide()){
        ShowStatusToast(std::string(cabin.sky?"Elevator   /   Residences":"Elevator   /   Sky lounge")+"   WASD  Move   Space  Jump");
    }else if(cabin.ring.aboard){
        if(cabin.amenities.Sleeping()){AmenityStatus();return;}
        std::ostringstream info;
        info<<"Endurance   "<<std::fixed<<std::setprecision(2)<<cabin.ring.drive.Gravity()/RingDrive::earthG<<" g   ";
        if(ShipAllowed(ShipOwner()))info<<(cabin.gravity?"Alt+C  Disable gravity   ":"Alt+C  Enable gravity   ");
        if(const int game=NearbyGame();game>=0)info<<Lounge::names[game]<<"   Hold F to play";
        else if(cabin.ring.BunkPair()>=0)info<<(astronaut.Helmeted()?"Remove space suit to sleep":
            "E  Lower bunk   Shift+E  Upper bunk");
        else if(cabin.ring.AtGalley())info<<"Galley   E  Juice   Shift+E  Fruit";
        else if(cabin.ring.AtTransfer())info<<"E  Elevator to flight deck";
        else info<<std::setprecision(1)<<std::abs(cabin.ring.arc)<<" m to amber transfer bay";
        if(MagneticBoots::OnDeck(cabin.suit,0,suitFlight,CabinBootsAllowed()))
            info<<"   Magnetic boots   WASD walk   C pack";
        else if(DeckAcceleration().y>-.04f)info<<(astronaut.Helmeted()?"   C  Flight pack":"   Equip a space suit for EVA");
        ShowStatusToast(info.str());
    }else if(cabin.approachTime>0){
        ShowStatusToast("Walking to airlock    WASD to take over");
    }else if(!shipFocus && AtStationAirlock()){
        ShowStatusToast("Station airlock   F or E to enter the concourse");
    }else if(PortLiftAvailable()){
        ShowStatusToast(shipVariant==Multiplayer::EnduranceHull && ShipDocking::FloorPad(cabin.feet)?
            "E or F    Follow the passage to the aft docking lift":
            "Walk aft across the pad   /   E or F to ride the docking lift");
    }else if(shipVariant==Multiplayer::EnduranceHull && cabin.RingLift() && ShipAllowed(ShipOwner())){
        ShowStatusToast("Amber pad   E  Elevator to the rotating ring");
    }else if(!shipFocus && !cabin.walking && leaveSeatStart<0 && ShowDockStatus()){
        return;
    }else if(leaveSeatStart>=0){
        ShowStatusToast(cabin.consolePilot?"Hold Y to release flight control":"Hold Y to leave the pilot seat");
    }else if(PassengerPanelActive()){
        ShowStatusToast(session.CrewAccess(ShipOwner())?"Click a floor on the panel   Release F to cancel":
            "Click L, 1 or 2   /   3 requires the ship owner's party   /   Release F to cancel");
    }else if(cabin.AtPassengerLift() && !shipFocus && !RescueBusy()){
        ShowStatusToast(std::string(CruiseDeck::FloorName(cabin.CruiseLevel()))+"   /   Hold F to choose a floor");
    }else if(const int table=NearbyGame();table>=0){
        ShowStatusToast(std::string(Lounge::names[table])+(shipFocus?"   Click to play   Release F to look away":"   Hold F to play"));
    }else if(shipFocus){
        const auto grip=heldGrip!=ShipAction::None?heldGrip:cabin.walking?ShipAction::None:ShipControls(false);
        ShowStatusToast(grip==ShipAction::TranslateGrip?"Drag to move":grip==ShipAction::SteerGrip?"Drag to steer":
            cabin.walking && !cabin.helmSeated?"Scroll to select   Click to confirm   Release F to cancel":
            "Click to select   RMB to look   Release F to return");
    }else if(AmenityStatus()){
        return;
    }else if(cabin.downed){
        ShowStatusToast(rescue.carrier<Multiplayer::MaxPlayers?"X   Ask to be set down":"Ragdoll   X to get up");
    }else if(cabin.walking && cabin.liftTime<=0 && !(cabin.grand && (cabin.AtLift() || cabin.AtSkyLift())) &&
             !ShipAllowed(ShipOwner())){
        ShowStatusToast(cabin.grand && cabin.upper?(session.CrewAccess(ShipOwner())?
            "Use the lifts to change floors":"Visitor   Crew & boardroom requires the ship owner's party"):
            cabin.upper?"Visitor   E at the lift to return downstairs":
            ExplorerInteraction::GuestAction(ShipAction::Hatch,cabin)?"Visitor   E to open the exit":
            ExplorerInteraction::GuestAction(ShipAction::Ramp,cabin)?"Visitor   Hold F at the hatch to extend the exit ramp":
            "Visitor   Scan a keycard at the hatch for controls and prop placement");
    }else if(cabin.GrandSalon() && cabin.passenger>=0 && cabin.passenger<GrandDeck::officeSeats){
        ShowStatusToast("Boardroom   A / D  Swivel   E  Stand where you look   V  Change view");
    }else if(cabin.AtDjBooth()){
        const auto mix=ClubPlayback(ShipOwner());
        ShowStatusToast(std::string("DJ   ")+Disco::names[mix.Track()]+"   "+std::to_string(mix.Count())+
                        "/8    1-4  Queue track    5  Skip    6  Stop and clear");
    }else if(cabin.PoolDeck() && cabin.walking &&
             glm::distance(cabin.feet,glm::vec2(3.63f,31.f))<2.65f){
        ShowStatusToast("2  Promenade   /   Suites, dining, pool and disco ahead   /   Passenger lift aft");
    }else if(const int fridge=cabin.Fridge();fridge>=0){
        ShowStatusToast((cabin.fridges&(1u<<fridge))?"E   Close fridge     Hold F   Take a serving":
            fridge?"E   Open dessert fridge":"E   Open drinks fridge");
    }else if(cabin.BarServing()>=0){
        ShowStatusToast("E   Sample the refreshments");
    }else if(cabin.AtSkyLift()){
        ShowStatusToast("Command lift    [1] Bridge    [2] Gunnery    [3] Crew (party)    [4] Promenade    E  Express");
    }else if(cabin.GrandSalon() && !cabin.walking){
        ShowStatusToast("Upper bridge   Hold F  Controls   Hold Y  Release controls");
    }else if(cabin.CanSitAtHelm()){
        ShowStatusToast("E   Sit at helm     Hold F   Seat options");
    }else if(cabin.helmSeated){
        ShowStatusToast("Hold F   Flight control     E   Stand up");
    }else if(cabin.CanTakeControl()){
        ShowStatusToast("Hold F   Select Flight control");
    }else if(cabin.GrandSalon() && GrandDeck::InSpa(cabin.feet)){
        const bool showing=session.Active() && !session.ShipTv(ShipOwner()).url.empty() && !spaTv.Texture();
        ShowStatusToast(showing?"Crew screening   Hold F   Spa TV   Join crew TV":
            cabin.passenger>=0?"Hold F   Shower or TV     E   Stand up     V   Change view":
            NearbyChair()>=0?"Hold F   Shower or TV     E   Sit in the spa":"Hold F   Look at the shower valve, overhead plate or TV");
    }else if(cabin.GrandSalon() && NearbyChair()>=0){
        ShowStatusToast("E   Sit in swivel chair");
    }else if(cabin.GrandSalon()){
        ShowStatusToast("Sky lounge   Bridge ahead   Boardroom left   Spa aft   E at the lift");
    }else if(GunnerSeat()){
        if(!shipPowered)ShowStatusToast("Gunner   /   Waiting for ship power     E  Stand up");
        else if(!remoteSight)ShowStatusToast("Gunner   /   V  Turret sight     E  Stand up");
    }else if(cabin.passenger>=0){
        const auto seat=PassengerSeats::Board(cabin.passenger)?"Boardroom seat "+std::to_string(cabin.passenger-PassengerSeats::firstBoard+1):
            cabin.ibex?"Survey seat":cabin.kite?"Rescue seat":PassengerSeats::Promenade(cabin.passenger)?
            "Promenade seat "+std::to_string(cabin.passenger-PassengerSeats::firstPromenade+1):
            "Passenger "+std::to_string(cabin.passenger+1);
        ShowStatusToast(seat+"   |   E  Stand up     V  Change view");
    }else if(cabin.Tram()){
        ShowStatusToast(cabin.door<.999f?"Opening transfer doors":cabin.route==ExplorerCabin::Route::ToFlight?
            "Transfer   /   Flight deck":"Transfer   /   Vehicle bay");
    }else if(cabin.AtParkingLift()){
        ShowStatusToast("E   Transfer to the flight deck and crew elevator");
    }else if(cabin.liftTime>0){
        ShowStatusToast(std::string(cabin.upper?"Lift    /    Flight deck":"Lift    /    Observation deck")+"   WASD  Move   Space  Jump");
    }else if(cabin.AtLift() && cabin.grand){
        ShowStatusToast(cabin.CruiseLevel()==7?"Crew lift    [6] Lobby    E  Express to promenade    Shift+E  Vehicle bay":
            "Crew lift    E  Loading deck    /    Passenger lift forward");
    }else if(cabin.AtLift()){
        ShowStatusToast(cabin.upper?"E or hold F   Lift to flight deck":"E   Crew elevator   /   Shift+E   Vehicle bay");
    }else if(const int seat=cabin.walking?NearbyChair():-1;seat>=0){
        ShowStatusToast(PassengerSeats::Battery(seat)?"E   Take the gunner seat":PassengerSeats::Board(seat)?"E   Sit at the boardroom table":
            cabin.ibex?"E   Sit in survey seat":cabin.kite?"E   Sit in rescue seat":shipVariant==Multiplayer::VigilHull && seat==Multiplayer::TurretSeat?
            "E   Take the dorsal gunner seat":PassengerSeats::Promenade(seat)?
            "E   Sit in promenade seat "+std::to_string(seat-PassengerSeats::firstPromenade+1):
            "E   Sit in passenger seat "+std::to_string(seat+1));
    }else if(cabin.intermediate){
        ShowStatusToast(std::string(ExplorerInteraction::LiftStop(cabin.intermediate))+
            (cabin.intermediate==2?"   /   Command lift aft":"   /   Hold F inside the passenger lift"));
    }else if(cabin.upper){
        const std::string ship=SpawnCatalog::ShipName(SpawnCatalog::HullId(shipVariant,false,true));
        ShowStatusToast(cabin.grand?"2  Promenade    Passenger lift forward    Crew and command lifts aft":
            ship+"    /    Observation lounge forward     Cabins aft     E at lift or seat");
    }else if(cabin.walking){
        const auto aim=ShipControls(false,true);
        ShowStatusToast(aim==ShipAction::Hatch?
            (cabin.open?"F   Close doors   /   Hold F   Ramp":"F   Open doors   /   Hold F   Ramp"):
            cabin.OnThreshold()?"WASD   Clear the doors before closing":cabin.OnRamp()?"WASD   Clear the ramp before retracting":cabin.Inside()?
            (DeckAcceleration().y<=-.04f?"E   Sit at helm     Hold F   Console or rear hatch":!astronaut.Helmeted()?
             "Zero G   Equip a space suit for EVA   E interact   Hold F console":suitFlight?
             "EVA   WASD   Space / Ctrl   Q / R roll   E interact":
             MagneticBoots::OnDeck(cabin.suit,cabin.Floor(cabin.feet,cabin.rampFoot),suitFlight,CabinBootsAllowed())?
             "Magnetic boots   WASD walk   C flight pack   Hold F console":"Zero G   C flight pack on   Hold F   Console"):
            "Hold F   Face the rear hatch   /   P   Leave ship");
    }else if(hullCondition.Broken()){
        ShowStatusToast("Hull disabled   Hold Y to leave seat");
    }else if(carrierHull && (pilot.grounded || !shipPowered || cargoOpen)){
        const auto name=SpawnCatalog::ShipName(SpawnCatalog::HullId(shipVariant,false,true));
        ShowStatusToast(std::string(name)+"   /   I  "+ExplorerInteraction::GateLabel(cargoOpen)+
            (shipPowered?"   |   Space  Lift off with both ramps closed":"   |   U  Power on"));
    }else if(taxi && shipPowered){
        ShowStatusToast("Taxi    W/S  Roll    A/D  Turn    Q/E  Slide    Space  Lift");
    }else if(Multiplayer::MineralCapacity(shipVariant) && shipPowered){
        const auto load=minerals[0]+minerals[1]+minerals[2];
        std::string action=load>=Multiplayer::MineralCapacity(shipVariant)?"HOLD FULL":
            mining?"EXTRACTING":miningAim>=0?"J  Extract":"I  Survey asteroids";
        if(miningAim>=0 && size_t(miningAim)<deposits.rocks.size()){
            const auto& rock=deposits.rocks[miningAim];
            action+="  "+std::string(MineField::names[rock.material])+"  "+std::to_string(rock.remaining)+" kg";
        }
        ShowStatusToast(action+"    |    Fe "+std::to_string(minerals[0])+"   Ni "+std::to_string(minerals[1])+
            "   Ice "+std::to_string(minerals[2])+" kg   |   "+std::to_string(load)+" / "+
            std::to_string(Multiplayer::MineralCapacity(shipVariant))+" kg");
    }else if(HasPulseBank() && shipPowered){
        if(pilot.grounded)ShowStatusToast(session.Active()?"Space   Lift off":"Space   Lift off     Tab   Practice");
    }else if(mouth){
        std::ostringstream message;
        message<<"Wormhole   "<<std::fixed<<std::setprecision(1)
            <<(glm::length(pilot.position)*.001-WormholePhysics::ThroatRadiusKm)<<" km to throat   |   "
            <<pilot.Speed()<<" m/s   |   "<<(pilot.inertial?"Drift":"Assist")<<"   C Toggle   Hold F Controls";
        ShowStatusToast(message.str());
    }else if(!shipPowered){
        ShowStatusToast("Alt+R or U   Flight ready   /   Hold F   Cockpit controls   /   Hold Y   Release control");
    }else{
        std::ostringstream status;
        if(cabin.open || cabin.door>0)status<<(cabin.open?"Doors open":"Closing doors");
        else if(cabin.rampEnabled || cabin.ramp>0)status<<(cabin.rampEnabled?"Ramp enabled":"Retracting ramp");
        else if(wet && pilot.grounded)status<<"On seabed    Space   Rise";
        else if(wet && !cockpitView)status<<"Depth "<<std::lround(std::max(0.,water.surface-glm::length(pilot.position)))
            <<" m    Bed gap "<<std::lround(std::max(0.,keel-water.Floor()))<<" m    Ctrl   Dive    Space   Rise    L   Land";
        else if(pilot.grounded)status<<"Space   Lift off     Hold F   Controls";
        else if(pilot.landingMode)status<<"Ctrl   Descend     N   Cancel landing";
        if(!status.str().empty())ShowStatusToast(status.str());
    }
}

void WindowManager::BeginEnduranceEva(bool atHatch){
    if(!astronaut.Helmeted()){ShowStatusToast("Equip a space suit to use EVA");return;}
    blackHole.Update(simulationTime);
    if(!astronaut.Begin(EnduranceEva::Forward(),EnduranceEva::Up(),0,0,0)){
        ShowStatusToast("Astronaut model could not load");return;
    }
    if(stationMode==StationMode::Off){priorLens=visionProfile;priorField=fieldOfView;}
    stationMode=StationMode::Off;
    interiorVehicle=0;
    landed=observerGravity=followPlanet=followSpacecraft=followSelected=false;
    selectedTarget=9;
    if(atHatch)eva.BeginAtHatch();else eva.Begin();
    evaFrame=blackHole.TargetRotation(9,simulationTime);
    cameraUp=evaFrame*EnduranceEva::Up();
    cameraFront=glm::normalize(evaFrame*EnduranceEva::Forward()-.28f*cameraUp);
    ApplyVisionProfile(0);
    fieldOfView=astronaut.firstPerson?73.f:54.f;
    WalkEndurance({},0,false);
    SyncCameraAngles();UpdatePlaybackControls();sceneCacheValid=false;
    ShowStatusToast("Endurance EVA   WASD move   C flight pack   V camera   F at the hatch");
}

void WindowManager::InteractEndurance(){
    if(eva.active){
        if(!eva.AtHatch() || (!eva.Drifting() && astronaut.Airborne())){
            ShowStatusToast("Walk to the marked hatch on the deck");return;
        }
        eva.active=astronaut.active=false;
        SetVehicleView(1);
        stationMode=StationMode::Walking;
        stationCabin.gravity=blackHole.CentrifugeEnabled();
        stationCabin.Place({0,1.63f});
        ShowStatusToast("Endurance   Hold F at the console   /   F at the hatch");
    }else if(AtStationHelm()){
        stationGesture.Wrist();
        EndPilotLook();
        pilotLook={};
        stationMode=StationMode::Walking;
        ShowStatusToast("Endurance   Walk back to the hatch and press F to exit");
    }else if(stationCabin.AtHatch()){
        BeginEnduranceEva(true);return;
    }else if(stationCabin.AtControls()){
        ShowStatusToast("Hold F   Select Flight control");
    }else ShowStatusToast("Move closer to the helm or hatch");
    UpdatePlaybackControls();
    sceneCacheValid=false;
}

void WindowManager::WalkEndurance(glm::vec2 input,float dt,bool run){
    dt=glm::clamp(dt,0.f,.1f);
    if(eva.active){
        const auto frame=blackHole.TargetRotation(9,simulationTime);
        const auto transport=frame*glm::transpose(evaFrame);
        cameraFront=glm::normalize(transport*cameraFront);
        if(eva.Drifting() && !astronaut.Ragdoll()){
            cameraUp=glm::normalize(transport*cameraUp);
            RotateEva(dt);
        }else{
            cameraUp=frame*EnduranceEva::Up();
            evaTurn={};
        }
        const auto front=glm::transpose(frame)*cameraFront;
        const auto suitUp=glm::transpose(frame)*cameraUp;
        evaFrame=frame;
        const bool nearHatch=eva.AtHatch();
        const auto before=eva.Feet();
        SuitImpact::Contact hit;
        const auto drive=astronaut.Ragdoll()?glm::vec3(0):SuitPack::Direction(PackInput(input,run),front,suitUp);
        const bool boots=astronaut.Helmeted() && !suitFlight;
        if(eva.Drifting() || (!boots && !astronaut.Ragdoll())){
            eva.Fly(drive,run,dt,astronaut.Height(),astronaut.EvaVelocity(),&hit,suitUp,boots && !astronaut.Ragdoll());
            if(eva.Drifting())astronaut.FloatEva(eva.Height(),eva.Velocity(),front,dt);
            else{
                packThrust=0;
                const auto normal=frame*EnduranceEva::Up();
                cameraFront=glm::normalize(glm::quat(cameraUp,normal)*cameraFront);
                cameraUp=normal;
                astronaut.PlantEvaBoots();
                astronaut.Step({},false,0,front,EnduranceEva::Up(),0,4.f,[&](glm::vec3 p){return eva.Floor(p);});
            }
        }else{
            const auto attempted=astronaut.Step({input.x,0,input.y},run,dt,front,EnduranceEva::Up(),0,4.f,
                [&](glm::vec3 p){return eva.Floor(p);});
            auto move=attempted;
            double closing=0;
            if(session.Active() && dt>0){
                const glm::dmat3 station(frame);
                const auto start=station*glm::dvec3(glm::vec2(before),astronaut.Height());
                const auto travel=station*glm::dvec3(attempted);
                auto suit=BodyPhysics::Suit(start+travel,travel/double(dt));
                if(ResolvePlayerContacts(-1,suit,{station[0],station[2],-station[1]},false,start,&closing))
                    move=glm::vec3(glm::transpose(station)*(suit.position-start));
            }
            const auto accepted=eva.Move(move);
            hit.Record(std::max(closing,SuitImpact::BlockedSpeed(move,accepted,dt)),astronaut.EvaVelocity());
            astronaut.ConstrainMotion(attempted,accepted);
            if(!astronaut.Ragdoll() && !astronaut.Airborne())
                PlayFootfall(astronaut.Gait().Footfall(),astronaut.Gait().RunningStep(),glm::length(accepted),dt);
        }
        // The suit supplies the height, including jump and boot contact.
        cameraPos=blackHole.SpacecraftPosition()+glm::dmat3(frame)*glm::dvec3(glm::vec2(eva.Feet()),0)/Astronomy::metresPerAu;
        if(astronaut.Ragdoll() && dt>0){
            RecordImpact(std::max(hit.speed,astronaut.RagdollContact().speed),false,true);
        }else if(dt>0 && (hit.Hard() || astronaut.Gait().Impact().Hard())){
            RecordImpact(std::max(hit.speed,astronaut.Gait().Impact().speed),astronaut.Gait().Impact().Hard());
            if(hit.Hard())astronaut.RagdollImpact(hit.velocity);
            else astronaut.SetRagdoll(true);
            packThrust=0;
            fieldOfView=54.f;
            sceneCacheValid=false;
            ShowStatusToast("Hard impact   X to recover");
        }else if(!astronaut.Ragdoll() && !nearHatch && eva.AtHatch())ShowStatusToast("F   Enter Endurance");
    }else if(stationMode==StationMode::Walking){
        if(stationCabin.downed){
            StepDeckRagdoll(dt);
            return;
        }
        if(StationEva())RotateEva(dt);
        else evaTurn={};
        const auto inverse=glm::transpose(glm::mat3(lastCabinRotation));
        auto aim=inverse*cameraFront;
        const glm::vec2 flat(aim.x,aim.z);
        const auto forward=glm::length(flat)>.001f?glm::normalize(flat):glm::vec2(0,-1);
        auto motion=forward*input.y+glm::vec2(-forward.y,forward.x)*input.x;
        const bool helm=stationCabin.AtControls(),hatch=stationCabin.AtHatch();
        const auto before=stationCabin.feet;
        const bool magnetic=astronaut.Helmeted() && !stationCabin.gravity && !suitFlight;
        const auto drive=stationCabin.gravity || magnetic?glm::vec3(motion.x,0,motion.y):
            SuitPack::Direction(PackInput(input,run),aim,inverse*cameraUp);
        const bool ground=stationCabin.gravity || magnetic;
        const float pace=ground?cabin.suit.StanceSpeed():1.f;
        const float dip=pace<.6f?.25f:pace<1?.115f:0.f;
        stationCabin.stanceDrop=glm::mix(stationCabin.stanceDrop,dip,1-std::exp(-12.f*dt));
        glm::vec2 horizontal(drive.x,drive.z);
        if(pace<1){
            run=false;
            // Normalize before applying the stance penalty so diagonal
            // input cannot cancel a crouch or sneak speed reduction.
            horizontal*=pace/std::max(1.f,glm::length(horizontal));
        }
        stationCabin.Advance(horizontal,drive.y,dt,run,magnetic);
        // This small first-person cabin has no skeletal walking solver.
        if((stationCabin.gravity || magnetic) && stationCabin.lift<=0){
            const float distance=glm::distance(before,stationCabin.feet);
            stationCabin.stepDistance+=distance;
            const float stride=run?.68f:.51f;
            if(distance>0 && stationCabin.stepDistance>=stride){
                stationCabin.stepDistance-=stride;
                PlayFootfall(stationCabin.nextBoot,run,distance,dt);
                stationCabin.nextBoot^=1;
            }
        }else stationCabin.stepDistance=0;
        if(!helm && stationCabin.AtControls())ShowStatusToast("Hold F   Select Flight control");
        if(!hatch && stationCabin.AtHatch())ShowStatusToast(astronaut.Helmeted()?
            "F   Exit to the EVA deck":"Equip a space suit to use EVA");
    }
}

void WindowManager::ToggleAstronaut(double contactRadius){
    if(zoomDragging){
        zoomDragging=false;
#ifdef _WIN32
        ReleaseCapture();
#endif
    }
    if(InPlayerMode() && contactRadius<=0){
        if(pilot.Active() && (pilot.passage.Active() || PassengerWarping())){
            ShowStatusToast("Wait for transit to finish before leaving");return;
        }
        const bool station=eva.active || stationMode!=StationMode::Off;
        if(driving)ExitVehicle();
        LeaveAstronaut();
        suitMap={};helmMap={};suitChase={};cameraLift={};
        if(mouseCaptured)SetMouseCaptured(false);
        if(station){SetVehicleView(0);return;}
        ShowStatusToast((inStarSystem?starSystem.IsLanded():landed)?"Surface free camera":"Free camera");
        return;
    }
    if(!inStarSystem && showBlackHole && !quantumMode && !blackHoleJourney.inside && !landed &&
       (interiorVehicle==1 || (!interiorVehicle && glm::distance(cameraPos,blackHole.SpacecraftPosition())*
            Astronomy::metresPerAu<((selectedTarget==9 || followSpacecraft)?1000.:60.)))){
        BeginEnduranceEva(interiorVehicle==1);return;
    }
    if(quantumMode || interiorVehicle || blackHoleJourney.inside || (!inStarSystem && !showBlackHole)){
        ShowStatusToast("Switch to a space or surface view first");return;
    }
    if(flight.active || pilot.Active() || driving || fallingSuit.Active())return;
    int localBody=Multiplayer::StellarBody;
    const bool freeCamera=contactRadius<=0 && !(inStarSystem?starSystem.IsLanded():landed);
    if(freeCamera && !OrbitAtCamera(fallingSuit,&localBody)){
        if(localBody==Multiplayer::StellarBody){
            // A scene without a gravity source can still host an inertial EVA.
            const auto eye=(inStarSystem?starSystem.camera:cameraPos)*Astronomy::metresPerAu;
            if((PrimaryRadius()>0 && PrimaryMass()>0) || !std::isfinite(glm::dot(eye,eye))){
                ShowStatusToast("Move farther from the primary to start EVA");return;
            }
            fallingSuit={};
            fallingSuit.body=Multiplayer::StellarBody;
            fallingSuit.position=eye-glm::dvec3(cameraUp)*double(DropEyeOffset());
            fallingSuit.velocity=glm::dvec3(0);
        }else if(inStarSystem){
            if(OrbitalBody(localBody)){ShowStatusToast("Move above the atmosphere to start EVA");return;}
            // Land under the camera even with no selection or a distant target.
            starSystem.SelectPlanet(localBody);
        }
    }
    if(fallingSuit.Active()){
        if(!astronaut.Helmeted()){
            fallingSuit={};
            ShowStatusToast("Equip a space suit to use EVA");return;
        }
        if(!astronaut.Prepare()){
            fallingSuit={};
            ShowStatusToast("Astronaut model could not load");return;
        }
        starSystem.ReleaseCamera();
        landed=followSelected=followPlanet=followSpacecraft=observerGravity=false;
        priorLens=visionProfile;priorField=fieldOfView;
        cabin={};
        cabin.thirdPerson=fallingSuit.body==Multiplayer::StellarBody;
        ApplyVisionProfile(0);fieldOfView=cabin.thirdPerson?54.f:73.f;
        SetFlightPack(true,true);
        nextFlightStatus=glfwGetTime()+2.;
        UpdateDropView();
        SyncCameraAngles();
        UpdatePlaybackControls();
        if(isFocused && !mouseCaptured)SetMouseCaptured(true);
        ShowStatusToast(cabin.thirdPerson?"Space EVA   WASD thrust   V camera   Ctrl+Alt+V leave":
            "Orbital EVA   WASD thrust   Space / Ctrl   Q / E roll   M map   V camera");
        return;
    }
    const auto entryCamera=starSystem.camera;
    if(inStarSystem){
        if(!starSystem.IsLanded())starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
        if(!starSystem.IsLanded()){ShowStatusToast("Select a planet with a solid or liquid surface");return;}
    }else if(!landed)ToggleLanding();
    const auto inverse=glm::transpose(LandingFrame());
    const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
    const double radiusAu=inStarSystem?starSystem.Planets()[starSystem.LandingBody()].radiusEarth*Astronomy::earthRadiusAu
        :double(float(InterstellarWorlds::Get(landedPlanet).radiusEarth*Astronomy::earthRadiusAu));
    if(!astronaut.Begin(inverse*cameraFront,inverse*cameraUp,LandingWater(),anchor.DepthBelowWater(),radiusAu)){
        ShowStatusToast("Astronaut model could not load");return;
    }
    priorLens=visionProfile;priorField=fieldOfView;
    ApplyVisionProfile(0);fieldOfView=astronaut.firstPerson?73.f:54.f;
    const auto flat=cameraFront-cameraUp*glm::dot(cameraFront,cameraUp);
    if(glm::length(flat)>.001f)cameraFront=glm::normalize(flat-.23f*glm::length(flat)*cameraUp);
    SyncCameraAngles();
    // Landing anchors can move the camera down to terrain before the first
    // foot probe. Keep the radius of the actual hull contact in that case.
    const double entryRadius=contactRadius>0?contactRadius:inStarSystem?
        glm::distance(entryCamera,starSystem.Position(starSystem.LandingBody(),simulationTime))*Astronomy::metresPerAu:0.;
    MoveAstronaut({},false,0,entryRadius);
    UpdatePlaybackControls();
    ShowStatusToast(inStarSystem && starSystem.Planets()[starSystem.LandingBody()].HasMulticellularLife()
        ?"Astronaut   WASD move   V camera   Wildlife   LMB strike   E lift/drop   N scan for companion"
        :"Astronaut   WASD move   Space jump   X ragdoll   Hold F to interact   V camera");
}

void WindowManager::MoveAstronaut(glm::vec3 input,bool running,float dt,double entryRadius){
    dt=glm::clamp(dt,0.f,.1f);
    const auto gravity=[](const auto& body){return float(9.80665*body.massEarth/(body.radiusEarth*body.radiusEarth));};
    const float g=inStarSystem?gravity(starSystem.Planets()[starSystem.LandingBody()]):gravity(InterstellarWorlds::Get(landedPlanet));
    const auto frame=LandingFrame(),inverse=glm::transpose(frame);
    const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
    if(inStarSystem)starSystem.PrepareFooting();
    const double radius=anchor.radiusAu*Astronomy::metresPerAu;
    const double datum=LandingDatum();
    const auto sample=[&](glm::dvec3 n){return LandingElevation(n);};
    PrepareExcavations(LandingSite(),anchor.direction,datum,dt>0?astronaut.Height():sample(anchor.direction));
    const auto& field=EarthExcavation::Local(LandingSite());
    // Sample the terrain at its fine mesh spacing. Interpolate in metres,
    // avoiding float direction quantization over the length of a boot.
    const auto up=anchor.direction;
    const auto east=glm::normalize(glm::cross(std::abs(up.y)<.99?glm::dvec3(0,1,0):glm::dvec3(1,0,0),up));
    const auto north=glm::cross(east,up);
    constexpr double spacing=25./16;
    float grid[5][5]{};
    bool valid[5][5]{};
    auto vertex=[&](int x,int y){
        auto& h=grid[x+2][y+2];
        if(!valid[x+2][y+2]){
            h=sample(glm::normalize(up+(east*double(x)+north*double(y))*(spacing/radius)));
            valid[x+2][y+2]=true;
        }
        return h;
    };
    double water=LandingWater();
    const int bodyIndex=inStarSystem?starSystem.LandingBody():landedPlanet;
    const double surface=radius+anchor.DescentMetres()-.5*Astronomy::observerLengthMetres;
    // When entering from above a roof or bridge, place the boots on that
    // surface. Swimmers and free cameras underneath keep their own clearance.
    double entryFloor=surface-water;

    if(entryRadius>surface+.5 && !anchor.DepthBelowWater()){
        SurfaceCollision drop(up*(surface+.88),{},SurfaceCollision::Shape::Standing,{},
                              std::min(1000.,entryRadius-surface));
        if(inStarSystem)starSystem.GatherSuitContacts(bodyIndex,drop,false);
        CollectVehicles(drop,bodyIndex);
        entryFloor=surface+.88+drop.Floor({},-water-.88);
    }
    if(entryFloor>surface+.01 || (dt>0 && !astronaut.SwimmingFully() && datum+astronaut.Height()>surface+.30))
        water=0;
    const bool swimming=water>=1.48;
    const double before=swimming?-astronaut.depth:astronaut.Height();
    const double waist=swimming?surface+before:dt>0?datum+before:entryFloor+.88;
    const auto start=up*waist;
    SurfaceCollision contacts(start,{},swimming?SurfaceCollision::Shape::Swimming:
                              (astronaut.Ragdoll() || astronaut.Recovering())?SurfaceCollision::Shape::Ragdoll:SurfaceCollision::Shape::Standing,
                              glm::dvec3(inverse*cameraFront));
    if(inStarSystem)starSystem.GatherSuitContacts(bodyIndex,contacts,swimming);
    CollectVehicles(contacts,bodyIndex);
    const bool rockMesh=inStarSystem && starSystem.IsSolarSystem() && starSystem.LandingBody()==3;
    const bool caves=!swimming && !field.Volumes().empty();
    auto terrain=[&](glm::vec3 offset){
        if(water>=1.48)return 0.f;
        const glm::dvec3 p(offset);
        if(rockMesh || glm::length(p)>2*spacing)return sample(glm::normalize(up+p/radius));
        double x=glm::dot(p,east)/spacing,y=glm::dot(p,north)/spacing;
        int i=glm::clamp(int(std::floor(x)),-2,1),j=glm::clamp(int(std::floor(y)),-2,1);
        return glm::mix(glm::mix(vertex(i,j),vertex(i+1,j),float(x-i)),
                        glm::mix(vertex(i,j+1),vertex(i+1,j+1),float(x-i)),float(y-j));
    };
    const auto decks=WorldShips();
    auto floor=[&](glm::vec3 offset){
        float h=terrain(offset);
        if(caves){
            const auto n=glm::normalize(up+glm::dvec3(offset)/radius);
            h=float(field.Floor(n,datum+h,waist)-datum);
        }
        for(const auto& deck:decks)if(deck.carrier && deck.grounded && deck.body==bodyIndex &&
            deck.system==(inStarSystem?activeSystemTarget:0)){
            double radiusAtDeck=0;
            if(CargoDeck::Supported(deck,start+glm::dvec3(offset),radiusAtDeck))h=std::max(h,float(radiusAtDeck-datum));
        }
        if(swimming)return h;
        return float(contacts.Floor(glm::dvec3(offset),h-(waist-datum))+(waist-datum));
    };
    if(dt>0){
        const auto social=SocialWalk({input.x,input.z},running);
        input.x=social.x;input.z=social.y;
    }
    if(rescue.passenger<Multiplayer::MaxPlayers){
        running=false;
        if(!swimming)input.y=0;
        input*=.72f/std::max(1.f,glm::length(input));
    }
    if(inStarSystem && starSystem.HoldingAnimal())running=false;
    astronaut.SetDescent(float(1.225*FlightPressure(bodyIndex)),suitFlight && !swimming);
    const auto attempted=astronaut.Step(input,running,dt,inverse*cameraFront,inverse*cameraUp,water,g,floor);
    auto delta=attempted;
    const double rise=(swimming?-astronaut.depth:astronaut.Height())-before;
    auto travel=glm::dvec3(attempted)+up*rise;
    const bool exposed=dt>0 && !swimming && !astronaut.Carried();
    double peak=exposed?VehicleImpact(bodyIndex,start,travel,dt,false):0.;
    const auto incoming=dt>0?travel/double(dt):glm::dvec3(0);
    if((session.Active() || HasUnattended()) && dt>0){
        auto suit=BodyPhysics::Suit(start+travel,incoming);
        if(ResolvePlayerContacts(bodyIndex,suit,{east,up,north},false,start,exposed?&peak:nullptr))
            travel=suit.position-start;
    }
    if(dt>0){
        auto velocity=incoming;
        travel=contacts.Sweep(travel,&velocity,&peak);
        if(caves && glm::dot(travel,travel)>1.e-12){
            const auto bed=[&](glm::dvec3 n){return datum+sample(n);};
            // Boots use the gait's step solver. Sweep the torso and helmet
            // separately so a ceiling can't eject the suit onto the roof.
            if(field.Contains(start) || field.Contains(start+travel) || waist<surface+.2){
                const double torso=field.Trace(start,travel,bed,.14);
                const double head=field.Trace(start+up*.61,travel,bed,.14);
                travel*=std::min(torso,head);
            }
        }
        const double vertical=glm::dot(travel,up);
        // Apply the radial part through gravity or buoyancy exactly once.
        astronaut.ConstrainVertical(rise-glm::clamp(vertical,std::min(0.,rise),std::max(0.,rise)),swimming);
        delta=glm::vec3(travel-up*vertical);
    }
    astronaut.ConstrainMotion(attempted,delta);
    if(exposed && astronaut.Ragdoll()){
        // The walking gait is frozen while limp. Its last impact belongs
        // to the fall that started the ragdoll, never the next contact.
        RecordImpact(std::max(peak,astronaut.RagdollContact().speed),false,true);
    }else if(exposed && (astronaut.Gait().Impact().Hard() || SuitImpact::Hard(peak))){
        RecordImpact(std::max(peak,astronaut.Gait().Impact().speed),astronaut.Gait().Impact().Hard());
        if(RescueBusy())session.ReleaseCarry();
        EndShipFocus();
        if(inStarSystem && starSystem.HoldingAnimal())starSystem.AnimalGrip(-1,{});
        if(astronaut.Gait().Impact().Hard() || glm::length(incoming)<.1)astronaut.SetRagdoll(true);
        else astronaut.RagdollImpact(glm::vec3(incoming));
        fieldOfView=54.f;
        packThrust=0;
        sceneCacheValid=false;
        ShowStatusToast("Hard impact   X to get up");
    }
    if(!swimming && !astronaut.Ragdoll() && !astronaut.Carried()){
        const auto& gait=astronaut.Gait();
        if(gait.Airborne()){
            packThrust=gait.BrakeOutput();
            packAcceleration=dt>0?gait.BrakeDeltaV()/dt:0.;
        }
        else{
            const float distance=glm::length(delta);
            if(gait.Footfall()>=0 && dt>0 && distance>dt*.12f && inStarSystem){
                const auto ground=starSystem.SoundUnderfoot();
                using PlanetAudio::Footing;
                if(ground==Footing::Grass || ground==Footing::Sand || ground==Footing::Gravel)
                    pendingMudStep=gait.RunningStep()?.24f:.115f;
            }
            PlayFootfall(gait.Footfall(),gait.RunningStep(),distance,dt);
        }
    }
    const auto displacement=glm::dvec3(frame*delta)/Astronomy::metresPerAu;
    const double target=astronaut.depth>0?astronaut.depth+Astronomy::observerLengthMetres*.5:0;
    const double descent=target-(inStarSystem?starSystem.LandingAnchor():planetLanding).DescentMetres();
    if(inStarSystem)starSystem.MoveOnSurface(displacement,descent,cameraFront,cameraUp);
    else MoveOnPlanetSurface(displacement,descent);
}

bool WindowManager::CanHoldAnimal() const{
    return inStarSystem && RescueSurface() && !RescueBusy() && !astronaut.Recovering() &&
        !astronaut.SwimmingFully() && !surfaceVehicles[cargoSlot].held;
}

void WindowManager::UpdateSuitFinish(float elapsed){
    float immersion=0,rain=0,snow=0,mud=0;
    glm::vec2 wind{};
    astronaut.showBlood=wildlifeGore==2;
    if(!astronaut.showBlood)astronaut.weather.blood={};
    if(astronaut.active && !eva.active && !pilot.Active() && !fallingSuit.Active() &&
       !driving && stationMode==StationMode::Off && (inStarSystem?starSystem.IsLanded():landed)){
        const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
        if(LandingWater()>0){
            // Use the actual boots rather than the camera or seabed. This
            // keeps the suit dry above water on a bridge or during a jump.
            const double surface=anchor.radiusAu*Astronomy::metresPerAu+anchor.DescentMetres()-
                .5*Astronomy::observerLengthMetres;
            const double covered=astronaut.SwimmingFully()?1.38+astronaut.depth:
                surface-glm::length(SuitInteractionPoint())+.88;
            immersion=glm::clamp(float(covered/1.82),0.f,1.f);
        }
        if(weatherEnabled && immersion<1.f && (inStarSystem || landedPlanet==0)){
            const auto sky=inStarSystem?starSystem.WeatherState(starSystem.LandingBody(),simulationTime):
                                        blackHole.MillerWeather(simulationTime);
            const glm::vec3 normal(anchor.direction);
            const auto local=PlanetWeather::Conditions(sky,normal,astronaut.Height(),simulationTime);
            rain=local.rain;
            snow=local.snow;
            if(sky.climate.atmosphere){
                auto breeze=local.wind;
                if(glm::dot(breeze,breeze)<.001f)breeze=PlanetWeather::SurfaceWind(sky,normal);
                if(sky.dustWind>0.f)breeze=sky.dustWind*glm::cross(glm::vec3(0,1,0),normal);
                wind=astronaut.RelativeWind(breeze)*(1.f-immersion);
            }
            // Only a moving boot on loose ground can kick up wet dirt.
            mud=pendingMudStep*glm::smoothstep(.06f,.55f,rain);
        }
    }
    pendingMudStep=0;
    const auto splatter=starSystem.ConsumeAnimalSplatter();
    astronaut.weather.Advance(elapsed,immersion,astronaut.active && astronaut.showBlood?splatter:0.f,
                              rain,snow,mud,wind);
}

float WindowManager::AnimalReach(double reach){
    if(glm::dot(animalAimDirection,animalAimDirection)<.5)return 0;
    // Clip against solid geometry. The animal raycast then tests individual joints.
    const double limit=SuitCameraFraction(starSystem.LandingBody(),animalAimOrigin,animalAimDirection*reach,false);
    return float(std::min(reach,reach*limit+SurfaceCollision::cameraRadius));
}

void WindowManager::AdvanceCompanion(double now){
    const bool incubating=companion.readyAt>0;
    if(!companion.Advance(now,simulationTime))return;
    sceneCacheValid=false;
    if(incubating)hatchFeedbackAt=now;
    else ShowStatusToast(std::string(Hybrid::Name(companion.species))+" hybrid reached adulthood");
}

void WindowManager::CompanionAction(bool release){
    if(!isFocused || EditingText() || engineMenu.Open() || zoomDragging || shipFocus)return;
    const double now=glfwGetTime();
    if(release){
        if(!companion.species){ShowStatusToast("No companion to release");return;}
        if(!CanHoldAnimal() || astronaut.Airborne()){ShowStatusToast("Stand on dry ground to release");return;}
        ShowStatusToast(companion.readyAt?"Incubation cancelled":"Companion released");
        hatchFeedbackAt=-10.;
        companionMotion={};
        companion={};
    }else if(companion.species){
        const std::string name=Hybrid::Name(companion.species);
        if(companion.readyAt)ShowStatusToast(name+" hybrid   Hatching in "+
            std::to_string(int(std::ceil(std::max(0.,companion.readyAt-now))))+" s   Shift+N cancel");
        else if(Hybrid::Human(companion.species))ShowStatusToast(name+"   Hold F for commands   Shift+N release");
        else if(companion.Adult())ShowStatusToast(name+" hybrid   Adult   Shift+N release");
        else ShowStatusToast(name+" hybrid   Baby   "+std::to_string(int(std::ceil((Hybrid::adultSeconds-companion.age)/60.)))+
                             " game min to adulthood   Shift+N release");
    }else{
        if(!inStarSystem || !starSystem.IsLanded() || !astronaut.active || eva.active || RescueBusy() ||
           astronaut.Recovering() || astronaut.Ragdoll() || surfaceVehicles[cargoSlot].held ||
           starSystem.HoldingAnimal() || (astronaut.Airborne() && !astronaut.SwimmingFully())){
            ShowStatusToast("Stand or swim with empty hands to scan");return;
        }
        using Style=AstronautMesh::Style;
        if(astronaut.style!=Style::Man && astronaut.style!=Style::Woman && astronaut.style!=Style::Aurora){
            ShowStatusToast("An adult astronaut is required to start incubation");return;
        }
        const auto sample=starSystem.AnimalSample(starSystem.LandingBody(),animalAimOrigin,animalAimDirection,AnimalReach(180.));
        if(!sample){ShowStatusToast("Aim at an adult mammal (3 m), marine animal (12 m) or bird (180 m)");return;}
        companionMotion={};
        companion.Start(sample,now);
        hatchFeedbackAt=-10.;
        sceneCacheValid=false;
    }
}

bool WindowManager::AnimalInteraction(float damage){
    if(!isFocused || EditingText() || engineMenu.Open() || zoomDragging || shipFocus || !CanHoldAnimal())return false;
    if(starSystem.HoldingAnimal()){
        if(damage>0){ShowStatusToast("E   Release animal first");return true;}
        starSystem.AnimalGrip(-1,{});
        ShowStatusToast("Released animal");
        return true;
    }
    if(glm::dot(animalAimDirection,animalAimDirection)<.5)return false;
    const double now=glfwGetTime();
    if(damage>0 && now<nextAnimalStrike)return true;
    const int body=starSystem.LandingBody();
    auto result=starSystem.AnimalAction(body,animalAimOrigin,animalAimDirection,damage,AnimalReach());
    if(result.empty())return false;
    if(damage>0){
        animalStrikeDuration=damage>40?.8f:.32f;
        nextAnimalStrike=now+animalStrikeDuration;
    }
    if(starSystem.HoldingAnimal())result+="   E   Drop";
    ShowStatusToast(result);
    sceneCacheValid=false;
    return true;
}

void WindowManager::VehicleAnimalImpact(float dt){
    if(!inStarSystem || !driving || dt<=0)return;
    if(vehicleControls.slot>=cargoSlot || (drivingRemote && vehicleControls.target>=Multiplayer::MaxPlayers))return;
    const auto& car=drivingRemote?remoteVehicles[vehicleControls.target*surfaceStride+vehicleControls.slot]
                                 :surfaceVehicles[vehicleControls.slot];
    if(car.deck.Active() || !VehicleHere(car,car.body) || car.condition.Broken())return;
    const double speed=glm::length(car.velocity);
    if(speed<3.)return;
    // Sweep the leading end of the chassis before the wall solver absorbs
    // its incoming velocity. Bikes need extra samples at low frame rates.
    const double radius=std::min(car.half.x,car.half.z);
    const double forward=glm::dot(car.velocity,car.axes[2])<0?-1.:1.;
    const auto bumper=car.position+car.axes[1]*std::min(car.half.y,.52)
        +car.axes[2]*(forward*(car.half.z-radius));
    const int steps=glm::clamp(int(std::ceil(dt*speed/std::max(radius,.25))),1,24);
    for(int i=0;i<=steps;++i)
        starSystem.AnimalImpact(car.body,bumper+car.velocity*(double(dt)*i/steps),car.velocity,float(radius));
}

// Planet-fixed metres on the surface, station-local metres on the EVA deck.
double WindowManager::SuitCameraFraction(int body,glm::dvec3 start,glm::dvec3 motion,bool includeAnimals,
                                         const ParkedVehicle* ignore,bool terrainOnly){
    constexpr double radius=SurfaceCollision::cameraRadius;
    const double distance=glm::length(motion);
    if(distance<1e-7)return 1.;
    double limit=1.;
    const bool space=body==WormholeTransit::MouthBody || OrbitalBody(body) ||
        (pilot.Active() && !pilot.grounded && pilot.Altitude()>=ExplorerFlight::terrainBand) ||
        (fallingSuit.Active() && fallingSuit.FreeFlight());
    if(body<0){
        const auto from=glm::vec3(start);
        const auto end=EnduranceEva::Clip(from,from+glm::vec3(motion),float(radius));
        limit=std::min(1.,glm::length(end-from)/distance);
    }else if(!space){
        SurfaceCollision contacts(start,motion,SurfaceCollision::Shape::Camera);
        if(inStarSystem)starSystem.GatherSuitContacts(body,contacts,astronaut.active && astronaut.SwimmingFully(),includeAnimals);
        if(!terrainOnly)CollectVehicles(contacts,body,ignore);
        const auto ground=[&](glm::dvec3 up){
            if(pilot.Active())return HullFloor(body,up,shipVariant);
            if(driving || fallingSuit.Active())return FlightSurface(body,ShipFrame(body,simulationTime)*up);
            // Water is transparent to the camera. Only the seabed is solid.
            if(inStarSystem)return starSystem.Planets()[body].radiusEarth*Astronomy::earthRadiusAu*
                Astronomy::metresPerAu+starSystem.TerrainFloor(body,up);
            if(body==0)return planetLanding.radiusAu*Astronomy::metresPerAu+
                planetLanding.DescentMetres()-.5*Astronomy::observerLengthMetres-LandingWater();
            return FlightSurface(body,BlackHole::PlanetRotationDouble(simulationTime,body)*up);
        };
        const auto& field=EarthExcavation::Local({inStarSystem?starSystem.SystemId():0,body});
        if(!pilot.Active() && !fallingSuit.Active() && !field.Volumes().empty()){
            const double hit=field.Trace(start,motion,ground,radius);
            limit=std::min(hit,glm::length(contacts.Sweep(motion))/distance);
        }else limit=contacts.CameraFraction(ground);
    }
    if(terrainOnly || (!session.Active() && !HasUnattended()))return limit;
    // No terrain query runs in deep space. Keep the EVA camera on the
    // player's side of the actual hull, including the outer rotor.
    if(body>=0 && space){
        SurfaceCollision contacts(start,motion,SurfaceCollision::Shape::Camera);
        CollectVehicles(contacts,body,ignore);
        limit=std::min(limit,glm::length(contacts.Sweep(motion))/distance);
    }
    for(const auto& visitor:WorldVisitors()){
        const auto& peer=visitor.pose;
        if(peer.mode==Multiplayer::Pose::Suit && RescuePartner(visitor.id))continue;
        if(peer.system!=(inStarSystem?activeSystemTarget:0) || peer.body!=body)continue;
        const bool ship=peer.mode==Multiplayer::Pose::Ship;
        // CollectVehicles already swept these hulls, including open doors.
        // The proxy box would seal the aperture again at the camera radius.
        if(ship && body>=0)continue;
        if(!ship && peer.mode!=Multiplayer::Pose::Suit)continue;
        auto pos=peer.position*Astronomy::metresPerAu;
        glm::dmat3 axes(peer.axes);
        if(body<0){
            const auto inverse=glm::transpose(glm::dmat3(evaFrame));
            pos=inverse*((peer.position-blackHole.SpacecraftPosition())*Astronomy::metresPerAu);
            axes=inverse*axes;
        }
        if(glm::distance(start,pos)>distance+(ship?13.:2.))continue;
        BodyPhysics::Ramp ramp;
        if(ship && (peer.ramp>.001f || (peer.variant==Multiplayer::LyraHull && peer.hatch>=.999f))){
            ramp.sill={0,ExplorerCabin::deck,ExplorerCabin::sill};
            const auto reach=peer.variant==Multiplayer::LyraHull?
                ExplorerCabin::FoldingExtension(peer.hatch,peer.ramp,peer.rampFoot):ExplorerCabin::RampExtension(peer.ramp);
            ramp.tip=glm::mix(ramp.sill,glm::dvec3(0,peer.rampFoot,ExplorerCabin::edge),double(reach));
        }
        const auto from=glm::transpose(axes)*(start-pos),delta=glm::transpose(axes)*motion;
        limit=std::min(limit,BodyPhysics::CameraFraction(from,delta,radius,ship,false,ramp));
        if(ship && peer.walking)
            limit=std::min(limit,BodyPhysics::CameraFraction(from-glm::dvec3(peer.crew),delta,radius,false));
    }
    return limit;
}

void WindowManager::ToggleLanding() {
    if(!inStarSystem && showBlackHole && blackHoleJourney.inside){
        interiorLanding=!interiorLanding;interiorGrounded=false;
        if(interiorLanding){
            const auto axis=InterstellarWorlds::Orientation()[1];
            interiorVerticalSpeed=observerGravity?glm::clamp(glm::dot(observer.velocity,axis)/TesseractSpace::Scale(BlackHole::HorizonRadius()),-4.0,4.0):0;
            observerGravity=false;interiorDrift=false;pendingObserverProper=0;
        }
        ShowStatusToast(interiorLanding?"Tesseract landing on":"Tesseract free camera");return;
    }
    followSelected = followSelectedRotation = false;
    landed = !landed;
    observerGravity = false;
    horizonReached = false;
    showBlackHole = true;
    followPlanet = false;
    followSpacecraft = false;
    if (landed) {
        landedPlanet = BlackHole::NearestPlanet(cameraPos, simulationTime);
        const auto centre=BlackHole::PlanetPosition(simulationTime,landedPlanet);
        const auto rotation=BlackHole::PlanetRotationDouble(simulationTime,landedPlanet);
        planetLanding.Set(rotation,cameraPos-centre,cameraFront);
        planetLanding.radiusAu=BlackHole::PlanetLandingRadius(planetLanding.direction,landedPlanet);
        cameraUp=glm::vec3(rotation*planetLanding.direction);
        auto tangent = cameraFront - cameraUp * glm::dot(cameraFront, cameraUp);
        if (glm::length(tangent) < 0.01f) {
            const auto sun = glm::normalize(glm::vec3(-centre));
            tangent = sun - cameraUp * glm::dot(sun, cameraUp);
        }
        if (glm::length(tangent) < 0.01f) {
            const auto axis = std::abs(cameraUp.y) < 0.9f
                ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0);
            tangent = glm::cross(cameraUp, axis);
        }
        cameraFront = glm::normalize(tangent);
        planetLanding.CaptureLook(rotation,cameraFront);
        planetLanding.Place(rotation,centre,cameraPos,cameraFront,cameraUp);
        cameraSpeed = static_cast<float>(2.0/Astronomy::metresPerAu);
        ShowSpeedToast(cameraSpeed, false);
    } else {
        cameraPos += glm::dvec3(cameraUp) * ((20.0+planetLanding.DepthBelowWater())/Astronomy::metresPerAu);
        cameraUp = glm::vec3(0, 1, 0);
    }
    yaw = glm::degrees(std::atan2(cameraFront.z, cameraFront.x));
    pitch = glm::degrees(std::asin(glm::clamp(cameraFront.y, -1.0f, 1.0f)));
    firstMouse = true;
}

double WindowManager::DepthBelowWater() const {
    if(!inStarSystem && pilot.Active() && pilot.body==0 && Multiplayer::Submersible(shipVariant))
        return std::max(0.,(double(float(Astronomy::millerRadiusAu))-
               glm::distance(cameraPos,ShipCenter(0,simulationTime)))*Astronomy::metresPerAu);
    return inStarSystem?starSystem.DepthBelowWater():landed && landedPlanet==0?planetLanding.DepthBelowWater():0;
}

void WindowManager::MoveOnPlanetSurface(const glm::dvec3& displacementAu,double descentMetres) {
    if(!landed || (displacementAu==glm::dvec3(0) && (landedPlanet!=0 || descentMetres==0)))return;
    const auto centre=BlackHole::PlanetPosition(simulationTime,landedPlanet);
    const auto rotation=BlackHole::PlanetRotationDouble(simulationTime,landedPlanet);
    planetLanding.CaptureLook(rotation,cameraFront);
    if(displacementAu!=glm::dvec3(0))planetLanding.Walk(rotation,displacementAu);
    const double surface=BlackHole::PlanetLandingRadius(planetLanding.direction,landedPlanet)-Astronomy::observerClearanceAu;
    planetLanding.SetSurfaceRadius(surface,landedPlanet==0?BlackHole::MillerOceanDepthMetres:0,descentMetres);
    planetLanding.Place(rotation,centre,cameraPos,cameraFront,cameraUp);
}

glm::dmat3 WindowManager::FollowRotation(int target)const{
    if(target>=1 && target<=3)return BlackHole::PlanetRotationDouble(simulationTime,target-1);
    return glm::dmat3(blackHole.TargetRotation(target,simulationTime));
}

bool WindowManager::FollowArrival(int body){
    if(inStarSystem)return starSystem.FollowArrival(body,simulationTime);
    if(body<1 || body>3 || body!=selectedTarget || landed)return false;
    followingTarget=body;
    lastSelectedPosition=BlackHole::PlanetPosition(simulationTime,body-1);
    lastSelectedRotation=FollowRotation(body);
    followSelected=followSelectedRotation=true;
    return true;
}

void WindowManager::UpdateObserver(double previousTime, float realSeconds) {
    const bool core=inStarSystem && starSystem.IsCore();
    if(inStarSystem && !core)return;
    if(InTesseractRoom() && observerGravity){
        // Continue the incoming velocity in the same world coordinates beyond
        // the physical model. Never replace the observer pose with a scene pose.
        const double seconds=std::clamp(static_cast<double>(realSeconds),0.0,.1);
        if(!interiorDrift){interiorVelocityAu=kerrObserverValid?observer.velocity:glm::dvec3(0);interiorDrift=true;}
        const double scale=TesseractSpace::Scale(BlackHole::HorizonRadius());
        const auto acceleration=-InterstellarWorlds::Orientation()[1]*(scale*.8);
        const auto limit=[scale](const glm::dvec3& velocity){return velocity*(4*scale/std::max(glm::length(velocity),4*scale));};
        interiorVelocityAu=limit(interiorVelocityAu);
        const auto next=limit(interiorVelocityAu+acceleration*seconds);
        cameraPos+=(interiorVelocityAu+next)*(.5*seconds);
        interiorVelocityAu=next;observer.position=cameraPos;observer.velocity=interiorVelocityAu;
        localTime+=seconds;pendingObserverProper=0;return;
    }
    if (landed && !core) {
        const auto center = BlackHole::PlanetPosition(simulationTime, landedPlanet);
        planetLanding.CaptureLook(BlackHole::PlanetRotationDouble(previousTime,landedPlanet),cameraFront);
        planetLanding.Place(BlackHole::PlanetRotationDouble(simulationTime,landedPlanet),center,cameraPos,cameraFront,cameraUp);
    }
    if (!observerGravity)
        return;
    const auto preset=GalacticCores::Get(core?activeSystemTarget:GalacticCores::firstId);
    const auto fromDisk=core?preset.diskFrame:InterstellarWorlds::Orientation(),toDisk=glm::transpose(fromDisk);
    const double rs=core?preset.RadiusAu():BlackHole::HorizonRadius(),spin=core?preset.spin:blackHole.Spin();
    const double charge=core?0:blackHole.Charge();
    const int source=core?activeSystemTarget:0;auto& position=core?starSystem.camera:cameraPos;
    if(!kerrObserverValid || observerSpin!=spin || observerCharge!=charge || observerSourceId!=source){
        if(kerrObserverValid && observerSourceId==source){
            const auto beta=KerrSpacetime::ObserverBeta(kerrObserver,rs,observerSpin,observerCharge);
            kerrObserver=KerrSpacetime::MakeObserver(toDisk*position,rs,spin,beta,charge);
        }else kerrObserver=KerrSpacetime::MakeStationaryObserver(toDisk*position,rs,spin,charge);
        kerrObserverValid=true;observerSpin=spin;observerCharge=charge;observerSourceId=source;
    }
    pendingObserverProper+=std::max(0.0,static_cast<double>(realSeconds))*WorldClock::rates[timeRateIndex];
    const double oldCoordinate=kerrObserver.coordinateSeconds;
    const double horizon=KerrSpacetime::Horizon(rs,spin,charge);
    const double innerLimit=std::max(rs*.03,(rs-horizon)*1.05);
    for(int step=0;step<512 && pendingObserverProper>0;++step){
        const double radius=KerrSpacetime::Radius(kerrObserver.state.position,rs,spin);
        if(radius<=horizon)horizonReached=true;
        if(source==0 && radius<=horizon*BlackHoleJourney::furnishedRadiusFraction)break;
        if(radius<=innerLimit){
            observerGravity=false;pendingObserverProper=0;
            if(!WorldClockLocked())simulationPlaying=false;
            ShowStatusToast(source==0?"Inside Gargantua":"Inside black hole - Home to return",true);break;
        }
        const double interval=std::min(pendingObserverProper,std::max(.001,.002*radius/Astronomy::lightSpeedAu));
        KerrSpacetime::AdvanceObserver(kerrObserver,rs,spin,interval,Astronomy::lightSpeedAu,charge);
        pendingObserverProper-=interval;localTime+=interval;
    }
    position=fromDisk*kerrObserver.state.position;
    if(KerrSpacetime::Radius(kerrObserver.state.position,rs,spin)<=horizon)horizonReached=true;
    observer.position=position;
    observer.velocity=fromDisk*KerrSpacetime::ObserverCoordinateVelocity(kerrObserver,rs,spin,charge)*Astronomy::lightSpeedAu;
    cameraClockRate=1/KerrSpacetime::ObserverTimeComponent(kerrObserver,rs,spin,charge);
    // A local infall must never drive the shared world clock.
    if(simulationPlaying && !WorldClockLocked())simulationTime=previousTime+kerrObserver.coordinateSeconds-oldCoordinate;
}

void WindowManager::UpdateBlackHoleJourney(const glm::dvec3& previousCamera,float realSeconds){
    const bool core=inStarSystem && starSystem.IsCore();
    if(quantumMode || (!core && (inStarSystem || !showBlackHole))){
        blackHoleJourney.Reset();interiorLanding=interiorGrounded=interiorDrift=false;interiorVerticalSpeed=0;return;
    }
    const auto preset=GalacticCores::Get(core?activeSystemTarget:GalacticCores::firstId);
    const auto frame=core?preset.diskFrame:InterstellarWorlds::Orientation();
    const auto inverse=glm::transpose(frame);
    const double rs=core?preset.RadiusAu():BlackHole::HorizonRadius(),spin=core?preset.spin:blackHole.Spin();
    const double charge=core?0:blackHole.Charge();
    const double horizon=KerrSpacetime::Horizon(rs,spin,charge);
    auto& position=core?starSystem.camera:cameraPos;
    const auto metricRadius=[&](const glm::dvec3& p){return KerrSpacetime::Radius(inverse*p,rs,spin);};
    if(!observerGravity && !horizonReached && !blackHoleJourney.atLimit){
        const auto movement=position-previousCamera;const double square=glm::dot(movement,movement);
        const double closest=square>0?glm::clamp(-glm::dot(previousCamera,movement)/square,0.0,1.0):1.0;
        if(metricRadius(position)<horizon || metricRadius(previousCamera+movement*closest)<horizon){
            if(core && metricRadius(previousCamera)>horizon && square>0){
                double low=0,high=closest;
                for(int i=0;i<40;++i){const double middle=(low+high)*.5;if(metricRadius(previousCamera+movement*middle)>horizon)low=middle;else high=middle;}
                position=previousCamera+movement*high;
            }
            if(core && glm::length(position)<rs*.01)position=frame*glm::dvec3(horizon*.98,0,0);
            if(core)observerGravity=true;
            horizonReached=true;kerrObserverValid=false;pendingObserverProper=0;
            landed=followPlanet=followSpacecraft=followSelected=false;
            ShowStatusToast("Event horizon crossed");
        }
    }
    const double radius=metricRadius(position);
    blackHoleJourney.Advance(core?activeSystemTarget:0,radius<=horizon*1.00001,realSeconds,radius,horizon);
    const double innerLimit=std::max(rs*.03,(rs-horizon)*1.05);
    if(core && blackHoleJourney.inside && metricRadius(position)<=innerLimit*1.001)blackHoleJourney.atLimit=true;
    if(!blackHoleJourney.inside){interiorLanding=interiorGrounded=interiorDrift=false;interiorVerticalSpeed=0;}
}

bool WindowManager::InTesseractRoom() const {
    return !inStarSystem && showBlackHole && blackHoleJourney.interiorBlend>=1;
}

double WindowManager::TesseractSpeed(bool boost) const {
    if(interiorLanding)return std::min(tesseractSpeedMetres*(boost?2.0:1.0),boost?3.8:2.0);
    return tesseractSpeedMetres*(boost?2.0:1.0);
}

void WindowManager::AdjustTesseractSpeed(double factor) {
    tesseractSpeedMetres=glm::clamp(tesseractSpeedMetres*factor,.15,12.0);
}

void WindowManager::MoveThroughInterior(const glm::dvec3& input,float realSeconds,bool boost){
    const bool room=InTesseractRoom();
    const bool walking=room && interiorLanding;
    if(observerGravity){
        if(!room || input==glm::dvec3(0))return;
        // Manual flight takes over at the current position without restarting the descent.
        observerGravity=false;interiorDrift=false;pendingObserverProper=0;
    }
    const auto deckUp=glm::vec3(InterstellarWorlds::Orientation()[1]);
    auto forward=cameraFront;
    if(walking){
        forward-=deckUp*glm::dot(forward,deckUp);
        if(glm::length(forward)<.001f)forward=glm::vec3(InterstellarWorlds::Orientation()[2]);
        forward=glm::normalize(forward);
    }
    const auto up=walking?deckUp:cameraUp;
    const auto right=glm::normalize(glm::cross(forward,up));
    auto direction=input.x*glm::dvec3(right)+input.z*glm::dvec3(forward);
    if(!interiorLanding)direction+=input.y*glm::dvec3(up);
    if(room)direction/=std::max(1.0,glm::length(direction));
    const double speed=room?TesseractSpeed(boost)*TesseractSpace::Scale(BlackHole::HorizonRadius()):cameraSpeed*(boost?5.0:1.0);
    const float step=room?glm::clamp(realSeconds,0.f,.1f):realSeconds;
    MoveInterior(direction*(speed*step),step);
}

void WindowManager::MoveInterior(const glm::dvec3& displacement,float realSeconds){
    const auto frame=InterstellarWorlds::Orientation();
    const double scale=TesseractSpace::Scale(BlackHole::HorizonRadius());
    const auto before=glm::transpose(frame)*cameraPos/scale;
    cameraPos+=displacement;
    if(!interiorLanding || blackHoleJourney.interiorBlend<1)return;
    const double seconds=std::max(0.0,static_cast<double>(realSeconds));
    const double velocity=std::max(-20.0,interiorVerticalSpeed-9.81*seconds);
    cameraPos+=frame[1]*(scale*(interiorVerticalSpeed+velocity)*.5*seconds);
    interiorVerticalSpeed=velocity;
    auto after=glm::transpose(frame)*cameraPos/scale;const double height=after.y;
    interiorGrounded=TesseractSpace::Land(before,after);
    if(interiorGrounded){cameraPos+=frame[1]*((after.y-height)*scale);interiorVerticalSpeed=0;}
}

void WindowManager::UpdateWormholeTransit(const glm::dvec3& previousCamera,double previousTime,float realSeconds){
    wormholeCooldown=std::max(0.f,wormholeCooldown-realSeconds);
    const bool fromSaturn=inStarSystem && starSystem.IsSolarSystem();
    const bool fromGargantua=!inStarSystem && showBlackHole;
    if(wormholeCooldown>0 || quantumMode || interiorVehicle || observerGravity || blackHoleJourney.inside
        || (!fromSaturn && !fromGargantua))return;
    // Sweep in mouth-relative coordinates. The other system's orbit is
    // only needed on the frame that actually crosses the throat.
    const auto source=fromSaturn?StarSystem::SaturnWormholePosition:WormholePhysics::GargantuaPosition;
    const auto before=source(previousTime);
    const auto now=previousTime==simulationTime?before:source(simulationTime);
    const auto rotation=WormholeTransit::Rotation(fromSaturn);
    auto crossing=WormholeTransit::Sweep(previousCamera,fromSaturn?starSystem.camera:cameraPos,
        before,now,glm::dvec3(0),rotation,WormholePhysics::ThroatRadiusAu());
    if(!crossing.entered)return;
    const auto destination=fromSaturn?WormholePhysics::GargantuaPosition(simulationTime):
                                      StarSystem::SaturnWormholePosition(simulationTime);
    const bool nearExit=glm::length(crossing.position)<5.*WormholePhysics::ThroatRadiusAu();
    crossing.position+=destination;
    const double speed=fromSaturn?starSystem.speedAu:cameraSpeed;
    const auto front=glm::normalize(glm::vec3(rotation*glm::dvec3(cameraFront))),up=glm::normalize(glm::vec3(rotation*glm::dvec3(cameraUp)));
    blackHoleJourney.Reset();observerGravity=horizonReached=kerrObserverValid=false;pendingObserverProper=0;
    landed=followPlanet=followSpacecraft=followSelected=false;interiorVehicle=0;
    // A free camera emerging close to the throat shares its translation.
    // Otherwise the orbit can sweep the exit back over the camera while
    // the transit cooldown is still active.
    followSelectedRotation=false;
    if(fromSaturn){
        inStarSystem=false;showBlackHole=true;pendingSystemTarget=0;cameraPos=crossing.position;cameraSpeed=speed;
        SelectCatalogue(0);selectedTarget=12;blackHole.Update(simulationTime);
        if(nearExit){
            followingTarget=selectedTarget;
            lastSelectedPosition=destination;
            followSelected=true;
        }
        scenePanel.SetCurrentSystemName("Gargantua system");
    }else{
        SelectCatalogue(-2);EnterSelectedSystem(false);starSystem.camera=crossing.position;starSystem.speedAu=speed;
        if(nearExit){
            const auto& planets=starSystem.Planets();
            for(int i=0;i<int(planets.size());++i)if(planets[i].wormhole){
                starSystem.SelectPlanet(i);
                starSystem.ToggleFollow(simulationTime);
                break;
            }
        }
        scenePanel.SetCurrentSystemName("Sun / Solar System");
    }
    cameraFront=front;cameraUp=up;wormholeCooldown=1.5f;navigationSelectionValid=false;
    sceneCacheValid=false;blackHole.InvalidateSky();SyncCameraAngles();RefreshPanel();UpdateTitle();
    ShowStatusToast(fromSaturn?"Wormhole transit: Gargantua system":"Wormhole transit: Saturn / Solar System");
}

void WindowManager::SyncCameraAngles() {
    yaw=glm::degrees(std::atan2(cameraFront.z,cameraFront.x));
    pitch=glm::degrees(std::asin(glm::clamp(cameraFront.y,-1.0f,1.0f)));
    firstMouse=true;
}

void WindowManager::ResizeInterface() {
    if (!window) return;
    int width,height;
    glfwGetWindowSize(window,&width,&height);
    mainMenu.Resize(width,height);
    scenePanel.Resize(width,height);
    if (visionProfile>0 && height>0 && width>scenePanel.Width()) {
        const float nextAspect=static_cast<float>(width-scenePanel.Width())/height;
        // A telescope's wide finder keeps a constant vertical view. At the
        // detector field, resizing must preserve the calibrated framing.
        const bool nativeTelescope=LensCalibration::IsSpaceTelescope(visionProfile) &&
            std::abs(fieldOfView-CameraOptics::FieldOfView(visionProfile,lensAspect))<.00001f;
        const float oldBase=nativeTelescope
            ?CameraOptics::FieldOfView(visionProfile,lensAspect):LensCalibration::NavigationFieldOfView(visionProfile,lensAspect);
        const float newBase=nativeTelescope
            ?CameraOptics::FieldOfView(visionProfile,nextAspect):LensCalibration::NavigationFieldOfView(visionProfile,nextAspect);
        const float zoom=std::tan(glm::radians(fieldOfView*.5f))/std::tan(glm::radians(oldBase*.5f));
        lensAspect=nextAspect;
        fieldOfView=glm::degrees(2*std::atan(zoom*std::tan(glm::radians(newBase*.5f))));
    }
}

void WindowManager::SetShadowQuality(ShadowQuality quality){
    shadowQuality=quality;
    starSystem.SetShadowQuality(quality);
    blackHole.SetShadowQuality(quality);
    sceneCacheValid=false;
    idleFrame=false;
}

void WindowManager::ApplyPerformancePreset(int level){
    performancePreset=std::clamp(level,0,int(presets.size())-1);
    const auto& preset=presets[performancePreset];
    renderPercent=0;
    blackHoleResolution=preset.blackHoleScale;
    blackHole.SetRayBudget(preset.steps);
    SetShadowQuality(preset.shadows);
}

void WindowManager::SetWeatherEnabled(bool enabled){
    weatherEnabled=enabled;
    audioSampleElapsed=.08f;
    starSystem.SetWeatherEnabled(enabled);
    blackHole.SetWeatherEnabled(enabled);
    engineMenu.Check(WeatherMenuCommand,enabled);
    sceneCacheValid=idleFrame=false;
}

void WindowManager::SetLiveWeather(bool live){
    liveWeather=live;
    if(live && !weatherEnabled)SetWeatherEnabled(true);
    UpdateLiveWeather(true);
    UpdatePerformanceMenu();
    if(window && glfwGetWindowAttrib(window,GLFW_VISIBLE)){
        const auto file=PlayerSettingsPath(true);
        if(file.empty() || !WritePrivateProfileStringW(L"Performance",L"Weather",
                weatherLevels[int(live)],file.c_str()))
            ShowStatusToast("Weather changed for this session only. Could not save settings.");
    }
}

void WindowManager::UpdateLiveWeather(bool settingsChanged){
    // Only request a forecast where this renderer can actually display local
    // weather. The point comes from the rotating virtual Earth, never the OS.
    double latitude=0,longitude=0;
    bool allowed=liveWeather && weatherInternetAllowed && weatherEnabled && inStarSystem &&
        starSystem.IsSolarSystem() && !mainMenu.Visible() && !quantumMode;
    if(allowed){
        const auto offset=starSystem.camera-starSystem.Position(2,simulationTime);
        allowed=std::abs(glm::length(offset)-Astronomy::earthRadiusAu)*Astronomy::metresPerAu<13500;
        if(allowed){
            const auto n=glm::transpose(starSystem.WeatherFrame(2,simulationTime))*glm::normalize(offset);
            latitude=glm::degrees(std::asin(glm::clamp(n.y,-1.,1.)));
            longitude=glm::degrees(std::atan2(-n.z,n.x));
        }
    }
    const auto reading=earthWeatherLive.Update(allowed,latitude,longitude);
    glm::vec3 center(0);
    if(reading){
        const auto cell=EarthWeatherLive::Location(latitude,longitude);
        center=PlanetWeather::Dipole(glm::radians(90.f-.1f*cell->latitude),glm::radians(.1f*cell->longitude));
    }
    if(starSystem.SetEarthWeather(reading,center)){
        sceneCacheValid=idleFrame=false;
        audioSampleElapsed=.08f;
    }
    const bool pending=!reading && earthWeatherLive.Pending();
    const bool announce=settingsChanged || (allowed && !pending &&
        (awaitingWeather || hasWeatherReading!=reading.has_value()));
    awaitingWeather=pending;
    hasWeatherReading=reading.has_value();
    if(!announce)return;
    if(!liveWeather)ShowStatusToast("Weather   Randomized");
    else if(!weatherEnabled)ShowStatusToast("Live weather paused   View > Weather is off");
    else if(!weatherInternetAllowed)ShowStatusToast("Live weather   Allow internet in Settings > Performance > Weather");
    else if(!allowed)ShowStatusToast("Live weather   Active near Earth's surface");
    else if(pending)ShowStatusToast("Live weather   Checking Open-Meteo");
    else if(reading){
        std::ostringstream message;
        message<<"Open-Meteo   "<<std::fixed<<std::setprecision(1)<<reading->temperatureC
            <<" C   Wind "<<reading->windSpeed<<" m/s   Clouds "<<std::lround(100*reading->cloudCover)<<"%";
        ShowStatusToast(message.str());
    }else ShowStatusToast("Open-Meteo unavailable   Using randomized weather until the next report");
    speedToastUntil=glfwGetTime()+4;
}

void WindowManager::SetAuroraMode(AuroraMode mode){
    auroraMode=mode;
    UpdateAurora(true);
    UpdatePerformanceMenu();
    if(window && glfwGetWindowAttrib(window,GLFW_VISIBLE)){
        const auto file=PlayerSettingsPath(true);
        if(file.empty() || !WritePrivateProfileStringW(L"Performance",L"Aurora",
                auroraLevels[int(mode)],file.c_str()))
            ShowStatusToast("Aurora changed for this session only. Could not save settings.");
    }
}

void WindowManager::UpdateAurora(bool settingsChanged){
    const bool live=auroraMode==AuroraMode::Live;
    const float kp=auroraLive.Update(live && weatherInternetAllowed).value_or(-1.f);
    if(!settingsChanged && kp==liveAuroraKp && !(awaitingAurora && !auroraLive.Pending()))return;
    // Announce the first reading and loss of coverage, without a toast every minute.
    const bool announce=settingsChanged || kp<0 || liveAuroraKp<0;
    awaitingAurora=kp<0 && auroraLive.Pending();
    liveAuroraKp=kp;
    starSystem.SetAuroraMode(auroraMode,kp);
    blackHole.SetAuroraMode(auroraMode);
    sceneCacheValid=false;
    if(!announce)return;
    if(!live){
        ShowStatusToast(std::array{"Aurora off","Aurora   Half","Aurora   Full",
            "Aurora   Randomized"}[int(auroraMode)]);
    }else if(!weatherInternetAllowed){
        ShowStatusToast("Live aurora   Allow internet in Settings > Performance > Aurora");
        speedToastUntil=glfwGetTime()+4;
    }else if(kp>=0){
        std::ostringstream message;
        message<<"Live aurora   Earth Kp "<<std::fixed<<std::setprecision(1)<<kp;
        ShowStatusToast(message.str());
    }else ShowStatusToast(awaitingAurora?"Live aurora   Checking Earth's Kp":
        "Live aurora   No current Kp. Earth auroras paused until the next reading.");
}

#ifdef _WIN32
void WindowManager::UpdatePerformanceMenu() {
    // Show this player's choices even when idle throttling or paused sharpening is active.
    const auto check=[&](UINT first,const auto& values,auto value){
        const auto selected=std::find(values.begin(),values.end(),value);
        if(selected!=values.end())engineMenu.Radio(first,first+UINT(values.size())-1,first+UINT(selected-values.begin()));
    };
    for(int i=0;i<static_cast<int>(frameLimits.size());++i)
        engineMenu.Check(1300+i,frameLimit==frameLimits[i]);
    engineMenu.Check(UnlimitedFpsCommand,frameLimit==0);
    engineMenu.Radio(PresetCommand,PresetCommand+3,PresetCommand+performancePreset);
    for(int i=0;i<4;++i)engineMenu.Enable(PresetCommand+i,!rasterQuality);
    engineMenu.SetSlider(ResolutionCommand,renderPercent);
    bool allowScale=!rasterQuality;
#ifdef RENDER_ENGINE_DX12
    allowScale=allowScale && NativeDX12::GetDlssMode()==NativeDX12::DlssMode::Off;
#endif
    engineMenu.Enable(ResolutionCommand,allowScale);
    engineMenu.Check(GraphCommand,performanceGraph.visible);
    engineMenu.Check(SkinScatteringCommand,astronaut.skinScattering);
    engineMenu.Check(PostCommand,postProcessing.enabled);
    for(int i=0;i<CameraOptics::EffectCount;++i){
        engineMenu.Check(PostCommand+1+i,postProcessing.effects[i]);
        engineMenu.Enable(PostCommand+1+i,postProcessing.enabled);
    }
    engineMenu.Radio(WeatherModeCommand,WeatherModeCommand+1,WeatherModeCommand+int(liveWeather));
    engineMenu.Radio(AuroraCommand,AuroraCommand+int(auroraLevels.size())-1,AuroraCommand+int(auroraMode));
    engineMenu.Check(WeatherInternetCommand,weatherInternetAllowed);
    engineMenu.Check(AuroraInternetCommand,weatherInternetAllowed);
    engineMenu.Radio(WildlifeGoreCommand,WildlifeGoreCommand+2,WildlifeGoreCommand+wildlifeGore);
    engineMenu.Radio(ShadowCommand,ShadowCommand+2,ShadowCommand+int(shadowQuality));
    // Cooler mode also lowers the shader resolution. FPS-only choices stay independent.
    for(int id:{1303,ShadowCommand,ShadowCommand+1,1310,1311,1340,1341})
        engineMenu.Enable(id,!rasterQuality);
    check(1310,blackHoleScales,blackHoleResolution);
    check(1340,rayBudgets,blackHole.RayBudget());
}

void WindowManager::ToggleFullscreen() {
    const HWND handle = glfwGetWin32Window(window);
    if (!fullscreen) {
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        windowedPlacement.length = sizeof(windowedPlacement);
        if (!GetMonitorInfoW(MonitorFromWindow(handle,MONITOR_DEFAULTTONEAREST),&monitor) ||
            !GetWindowPlacement(handle,&windowedPlacement)) return;
        windowedStyle = GetWindowLongPtrW(handle,GWL_STYLE);
        if (!IsWindowVisible(handle)) windowedPlacement.showCmd = SW_HIDE;

        fullscreen = true;
        engineMenu.Reset();
        SetWindowLongPtrW(handle,GWL_STYLE,(windowedStyle & ~(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE)) | WS_POPUP);
        const RECT& bounds = monitor.rcMonitor;
        if (SetWindowPos(handle,nullptr,bounds.left,bounds.top,bounds.right-bounds.left,bounds.bottom-bounds.top,
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED)) return;
    }

    fullscreen = false;
    SetWindowLongPtrW(handle,GWL_STYLE,windowedStyle);
    engineMenu.Reset();
    SetWindowPlacement(handle,&windowedPlacement);
    SetWindowPos(handle,nullptr,0,0,0,0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}
#endif

void WindowManager::OpenMainMenu() {
    if(InPlayerMode())LeaveAstronaut();
#ifdef _WIN32
    if(addressDialog)DestroyWindow(addressDialog);
#endif
    SetInventoryOpen(false);
    CloseSpawnMenu();typingChat=partyDraft=false;chatDraft.clear();shipNameEditor={};
    CancelSystemFlight();
    objectEditor.Hide();
    controlsPanel.Hide();
    navigationPanel.Hide();
    interiorVehicle=0;
    if(!WorldClockLocked())simulationPlaying=false;
    SetMouseCaptured(false);
    scenePanel.SetVisible(false);
    mainMenu.Show(AppMenu::Page::Home);
#ifdef _WIN32
    engineMenu.Reset();
#endif
    SetApplicationTitle(window,"Main menu");
}

void WindowManager::PrepareCurrentBrowser() {
    if(quantumMode)return;
    if(inStarSystem) {
        pendingSystemTarget=activeSystemTarget;
        scenePanel.SetCurrentSystemName(starSystem.Host().name);
        std::vector<std::string> names={starSystem.Host().name};
        for(const auto& body:starSystem.Planets())names.push_back(body.name);
        scenePanel.SetPlanets(names);
    }else{
        const int previous=selectedTarget;
        SelectCatalogue(0);selectedTarget=previous;
        scenePanel.SetCurrentSystemName("Gargantua system");
    }
    RefreshPanel();
}

void WindowManager::RefreshSystemCatalogue(){
    std::vector<std::pair<int,std::string>> catalogue={{-2,"Sun / Solar System"},{0,"Gargantua / Black hole"}};
    for(int id=4;id<=8;++id)catalogue.push_back({id,blackHole.ResolveTarget(id,simulationTime).name});
    if(!blackHole.Catalogue().GeneratedHidden()){
        for(int index=0;index<Universe::LegacyStarCount;++index)
            catalogue.push_back({Universe::StarId(index),Universe::StarName(index)});
    }
    for(int id=GalacticCores::firstId;id<GalacticCores::firstId+GalacticCores::count;++id)
        if(navigationCatalog.SystemVisible(id))catalogue.push_back({id,GalacticCores::Get(id).name});
    scenePanel.SetCatalogue(std::move(catalogue));
}

void WindowManager::ToggleGeneratedObjects(){
    const bool hidden=!blackHole.Catalogue().GeneratedHidden();
    blackHole.SetGeneratedHidden(hidden);
    starSystem.InvalidateWormholeSky();
    sceneCacheValid=false;
    idleFrame=false;
#ifdef _WIN32
    engineMenu.Check(HideGeneratedCommand,hidden);
#endif
    if(!quantumMode && (inStarSystem || showBlackHole)){
        // Keep the occupied system and surface anchor. Drop remote destinations
        // before a queued flight or selection can bring a hidden system back.
        const auto visible=[&](int id){
            return (inStarSystem && id==activeSystemTarget) || navigationCatalog.SystemVisible(id);
        };
        if(flight.active && !visible(flight.system))CancelSystemFlight();
        if(!visible(pendingSystemTarget) || (navigationSelectionValid && !navigationCatalog.Visible(navigationSelection)))
            ClearSelection();
        if(!navigationCatalog.Visible(navigationScope))navigationScope=navigationCatalog.UniverseRoot();
        RefreshSystemCatalogue();
        if(navigationPanel.Visible())navigationPanel.Refresh();
        UpdateNavigationAnchor();
        RefreshPanel();
        UpdateTitle();
    }
    ShowStatusToast(hidden?"Generated star systems and galaxies hidden":"Generated star systems and galaxies visible");
}

void WindowManager::StartSolarSystem() {
    CancelSystemFlight();
    navigationSelectionValid=false;
    blackHole.InvalidateSky();
    interiorVehicle=0;
    sceneCacheValid=false;idleFrame=false;
    trajectories=true;
    if (!starSystemReady) return;
    inStarSystem=true; quantumMode=false; showBlackHole=false;
    ResetWorldClock();
    simulationPlaying=WorldClockLocked();
    UpdatePlaybackControls();
    pendingSystemTarget=activeSystemTarget=-2;
    systemOriginAu=glm::dvec3(0);
    starSystem.LoadSolarSystem(); previewSystem.LoadSolarSystem(false);
    mainMenu.Hide(); scenePanel.SetVisible(true);
#ifdef _WIN32
    engineMenu.Reset();
#endif
    scenePanel.SetTitle("Star / object browser");
    RefreshSystemCatalogue();
    std::vector<std::string> bodies={"Sun"};
    for (const auto& body:starSystem.Planets()) bodies.push_back(body.name);
    scenePanel.SetPlanets(bodies);
    scenePanel.SetCurrentSystemName(starSystem.Host().name);
    scenePanel.SetBrowser(true,false);
    starSystem.Overview(cameraFront,cameraUp);
    ApplyVisionProfile(visionProfile); SyncCameraAngles(); ResizeInterface(); RefreshPanel(); UpdateTitle();
#ifdef _WIN32
    SetFocus(glfwGetWin32Window(window));
#endif
}

void WindowManager::StartGargantua() {
    blackHole.InvalidateSky();
    sceneCacheValid=false;idleFrame=false;
    if (!blackHoleReady) return;
    inStarSystem=quantumMode=false; showBlackHole=true; pendingSystemTarget=0;
    ResetWorldClock();
    simulationPlaying=WorldClockLocked();
    UpdatePlaybackControls();
    blackHole.ResetSpacecraft(simulationTime);
    trajectories=false;
    mainMenu.Hide(); scenePanel.SetVisible(true); scenePanel.SetTitle("Star / object browser");
#ifdef _WIN32
    engineMenu.Reset();
#endif
    RefreshSystemCatalogue();
    SelectCatalogue(0);
    scenePanel.SetCurrentSystemName("Gargantua system");scenePanel.SetBrowser(true,false);
    ResetView(); ResizeInterface(); UpdateTitle();
#ifdef _WIN32
    SetFocus(glfwGetWin32Window(window));
#endif
}

void WindowManager::StartQuantum(int index) {
    CancelSystemFlight();
    interiorVehicle=0;
    sceneCacheValid=false;idleFrame=false;
    if (!quantumReady) return;
    inStarSystem=false; showBlackHole=false; quantumMode=true;
    quantumPlaying=false; quantum.Select(index);
    UpdatePlaybackControls();
    landed=observerGravity=horizonReached=followSelected=followPlanet=followSpacecraft=false;
    cameraPos={0,0,quantum.ViewDistance()};cameraFront={0,0,-1};cameraUp={0,1,0};
    cameraSpeed=4;fieldOfView=45;SyncCameraAngles();
    SetMouseCaptured(false); mainMenu.Hide(); scenePanel.SetVisible(true);
#ifdef _WIN32
    engineMenu.Reset();
#endif
    scenePanel.SetTitle("Quantum state browser");
    std::vector<std::pair<int,std::string>> catalogue;
    const auto& examples=QuantumStates::Examples();
    for (int i=0;i<static_cast<int>(examples.size());++i) catalogue.push_back({i,examples[i].name});
    scenePanel.SetCatalogue(std::move(catalogue)); scenePanel.SetPlanets({});
    scenePanel.SetCurrentSystemName("Quantum states");scenePanel.SetBrowser(false,true);
    ResizeInterface(); RefreshPanel(); UpdateTitle();
#ifdef _WIN32
    SetFocus(glfwGetWin32Window(window));
#endif
}

void WindowManager::SelectCatalogue(int id) {
    if (quantumMode) {
        quantum.Select(id); quantumPlaying=false;
        cameraPos={0,0,quantum.ViewDistance()};cameraFront={0,0,-1};cameraUp={0,1,0};
        RefreshPanel(); return;
    }
    navigationSelectionValid=false;
    pendingSystemTarget=id;
    if (id==0) {
        scenePanel.SetPlanets({"Gargantua","Miller's planet","Mann's planet","Edmunds' planet","Orbiting star 1","Orbiting star 2","Orbiting star 3","Orbiting star 4","Panurge (neutron star)","Spacecraft"});
        selectedTarget=0;
    } else {
        if(GalacticCores::IsCore(id))previewSystem.LoadCore(id);
        else if (id==-2) previewSystem.LoadSolarSystem(false);
        else previewSystem.Generate(id,navigationCatalog.System(id,simulationTime).name);
        previewSystem.SelectPlanet(-1);
        if(inStarSystem && id==activeSystemTarget)starSystem.SelectPlanet(-1);
        std::vector<std::string> names={previewSystem.Host().name};
        for (const auto& planet:previewSystem.Planets()) names.push_back(planet.name);
        scenePanel.SetPlanets(names);
        selectedTarget=id>=0?id:-1;
    }
    RefreshPanel();
}

void WindowManager::CancelSystemFlight(){
    if(!flight.active)return;
    if(flightView.ignitionDeadline){
        // Ignition was never confirmed. Restore the preflight server pose
        // before publishing the unsealed hull, including its orbital velocity.
        if(const auto current=session.ShipById(ShipOwner());pilot.Active() && !replica && current &&
           current->pilot==session.Self() && current->body==pilot.body &&
           current->system==(inStarSystem?activeSystemTarget:0))RestoreShip(*current);
        flightView.ignitionDeadline=0;
    }
    if(flight.Piloted())PublishShip();
    flight.active=false;
    arrivingSystem.reset();
    SyncCameraAngles();
    sceneCacheValid=false;
    idleFrame=false;
}

// The preview and final placement share the same surface coordinates. Only
// the preview is moved when planning the flight, leaving the live eye intact.
static void PlaceAtSite(StarSystem& starSystem,const NavigationEntry& entry,double simulationTime,
                        glm::vec3& cameraFront,glm::vec3& cameraUp,float& fieldOfView){
    const auto frame=starSystem.WeatherFrame(entry.body,simulationTime);
    const auto radial=frame*entry.surfaceNormal;
    const double radius=starSystem.Planets()[entry.body].radiusEarth*Astronomy::earthRadiusAu;
    const auto centre=starSystem.Position(entry.body,simulationTime);
    starSystem.camera=centre+radial*(radius*1.85);
    cameraFront=glm::vec3(-radial);cameraUp=glm::vec3(frame[0]);
    fieldOfView=50;starSystem.speedAu=150000/Astronomy::metresPerAu;
    if(entry.city){
        // The local compass rotates with Earth, including its axial tilt.
        const auto east=glm::normalize(glm::cross(frame[1],radial));
        const auto south=glm::cross(east,radial);
        // Bridge and waterfront views use sea level rather than the seabed.
        const double ground=std::max(0.f,PlanetTerrain::EarthGeography(glm::vec3(entry.surfaceNormal)).x);
        const glm::dvec4 view(entry.cityView);
        const auto base=centre+radial*(radius+ground/Astronomy::metresPerAu);
        const auto offset=east*view.x+radial*view.y+south*view.z;
        starSystem.camera=base+offset/Astronomy::metresPerAu;
        cameraFront=glm::vec3(glm::normalize(radial*view.w-offset));cameraUp=glm::vec3(radial);
        fieldOfView=64;starSystem.speedAu=45/Astronomy::metresPerAu;
    }else if(entry.earthWonder>=0 && entry.earthWonder<static_cast<int>(EarthWonders::destinationCount)){
        const auto& site=EarthWonders::Destination(entry.earthWonder);
        const auto localFrame=site.Frame();
        const double elevation=site.Elevation(),metres=Astronomy::metresPerAu;
        const auto origin=localFrame[1]*(radius+elevation/metres);
        const auto eye=origin+localFrame*site.viewpoint/metres;
        const auto eyeDirection=glm::normalize(eye);
        const auto target=centre+frame*(origin+localFrame*site.focus/metres);
        if(site.submerged){
            starSystem.camera=centre+frame*eyeDirection*(radius*1.001);
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            const double depth=std::max(0.0,-elevation-site.viewpoint.y);
            starSystem.MoveOnSurface({},Astronomy::observerClearanceAu*metres+depth,cameraFront,cameraUp);
        }else{
            const double ground=PlanetTerrain::EarthGeography(glm::vec3(eyeDirection),true).x;
            const double minimumRadius=radius+(ground+12)/metres;
            starSystem.camera=centre+frame*eyeDirection*std::max(glm::length(eye),minimumRadius);
        }
        cameraFront=glm::vec3(glm::normalize(target-starSystem.camera));cameraUp=glm::vec3(frame*eyeDirection);
        fieldOfView=57;starSystem.speedAu=(site.submerged?4.0:35.0)/metres;
    }else if(entry.surfaceView!=NavigationEntry::SurfaceView::Orbit){
        const auto geography=PlanetTerrain::EarthGeography(glm::vec3(entry.surfaceNormal));
        const auto tangent=glm::normalize(glm::cross(frame[1],radial));
        if(entry.surfaceView==NavigationEntry::SurfaceView::Terrain){
            const auto terrain=centre+radial*(radius+geography.x/Astronomy::metresPerAu);
            starSystem.camera=terrain+(radial*6500.0+tangent*12000.0)/Astronomy::metresPerAu;
            cameraFront=glm::vec3(glm::normalize(terrain-starSystem.camera));cameraUp=glm::vec3(radial);
            starSystem.speedAu=220/Astronomy::metresPerAu;
        }else if(geography.y>.5f && geography.x<-50){
            starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);
            starSystem.MoveOnSurface({},Astronomy::observerLengthMetres*.5-geography.x-14.0,cameraFront,cameraUp);
            cameraFront=glm::vec3(glm::normalize(tangent*.42-radial));cameraUp=glm::vec3(radial);
        }
    }
}

bool WindowManager::FtlPathClear(glm::dvec3 from,glm::dvec3 to)const{
    // Test the whole movement in system-local AU. A cruise step can cross
    // a planet between two samples that are both well outside its atmosphere.
    const auto step=to-from;
    const double length2=glm::dot(step,step);
    const int count=inStarSystem?int(starSystem.Planets().size()):3;
    for(int i=0;i<count;++i){
        if(inStarSystem && !starSystem.Planets()[i].atmosphere)continue;
        const double radii=inStarSystem?starSystem.Planets()[i].radiusEarth:InterstellarWorlds::Get(i).radiusEarth;
        const double limit=ExplorerFlight::AtmosphereRadius(radii)/Astronomy::metresPerAu;
        const auto centre=ShipCenter(i,simulationTime);
        auto nearest=from-centre;
        if(length2>0){
            const double projection=-glm::dot(nearest,step);
            if(projection>=length2)nearest=to-centre;
            else if(projection>0)nearest+=step*(projection/length2);
        }
        if(glm::dot(nearest,nearest)<limit*limit)return false;
    }
    return true;
}

const char* WindowManager::FlightBlockReason(int destination)const{
    if(!Multiplayer::FtlEquipped(shipVariant,fighterHull))return "No FTL drive on this hull";
    if(DockEngaged())return "Undock before FTL";
    if(cabin.walking || replica || pilotPending || riding!=Multiplayer::MaxShips)
        return "Pilot your own ship first";
    if(!pilot.Active() || !shipPowered || pilot.grounded || pilot.body==WormholeTransit::MouthBody)
        return "Power up and lift off from a planet";
    constexpr auto climb="Climb above the atmosphere (240 km)";
    if(!pilot.AboveAtmosphere())return climb;
    if(pilot.inertial)return "C   Switch to assisted flight";
    if(cabin.open || cabin.door>0 || cabin.rampEnabled || cabin.ramp>0 || (carrierHull && (cargoOpen || cargoRamp>0)))
        return "Close doors and retract ramps";
    if(pilot.fuel<Multiplayer::FtlCostKg(inStarSystem?activeSystemTarget:0,destination))return "Insufficient FTL fuel";
    const auto start=ShipCenter(pilot.body,simulationTime)+ShipFrame(pilot.body,simulationTime)*pilot.position/Astronomy::metresPerAu;
    if(!FtlPathClear(start,start))return climb;
    const auto owner=ShipOwner();
    if((carrierHull && (std::any_of(freight.mounting.begin(),freight.mounting.end(),
        [&](const auto& mount){return mount.parent==owner;}) ||
        std::any_of(surfaceVehicles.begin(),surfaceVehicles.end(),
        [&](const auto& car){return !car.cabinProp && car.deck.Active() && car.deck.owner==owner;}))) ||
       (session.Active() && !session.CanStartFtl(ShipSnapshot())))
        return "Confirm helm, seat crew and empty cargo deck";
    return nullptr;
}

void WindowManager::EngageFTL(){
    if(!flight.active || flight.drive!=SystemFlight::Drive::Assisted)return;
    if(const auto reason=FlightBlockReason(flight.system)){
        CancelSystemFlight();ShowStatusToast(reason);return;
    }
    flight.drive=SystemFlight::Drive::FTL;
    PlanDeparture(glm::length(flight.offset));
    ShowStatusToast("FTL to "+flight.name+"   |   Hold Y to stand   |   Esc to drop out");
    RefreshPanel();UpdateTitle();
}

bool WindowManager::SaturnApproachSelected()const{
    if(pendingSystemTarget!=-2)return false;
    const auto& system=inStarSystem && activeSystemTarget==-2?starSystem:previewSystem;
    const int target=system.Selected();
    return target==WormholePhysics::SaturnIndex ||
        (target>=0 && target<int(system.Planets().size()) && system.Planets()[target].wormhole);
}

bool WindowManager::BeginSystemFlight(const NavigationEntry* destination,bool piloted,bool engage){
    if(InPlayerMode() && (!piloted || !pilot.Active() || cabin.walking || replica))return false;
    CancelSystemFlight();
    if(!starSystemReady || !blackHoleReady || quantumMode || (!inStarSystem && !showBlackHole))return false;
    using Kind=NavigationEntry::Kind;
    const auto kind=destination?destination->kind:Kind::Star;
    const bool saturn=piloted && SaturnApproachSelected() && (kind==Kind::Planet || !destination);
    if(piloted && kind!=Kind::Star && kind!=Kind::Planet && !(kind==Kind::Core && pendingSystemTarget==0)){
        ShowStatusToast("FTL   Select Saturn, a star or a solid planet");
        return false;
    }
    if(kind==Kind::Group || kind==Kind::Universe)return false;
    const bool deepSky=kind==Kind::Galaxy || kind==Kind::Nebula;
    const bool fixed=deepSky || kind==Kind::Asteroid || kind==Kind::Barycentre;
    const int id=deepSky?-2:pendingSystemTarget;
    const bool same=inStarSystem?activeSystemTarget==id:id==0;
    const auto& model=same && inStarSystem?starSystem:previewSystem;
    int body=fixed?-1:id==0?selectedTarget:model.Selected();
    if(piloted){
        if(const auto reason=FlightBlockReason(id)){ShowStatusToast(reason);return false;}
        if(same && !saturn && (id==0?body<=0:body<0)){
            ShowStatusToast("FTL   Select another planet or moon");return false;
        }
        // Saturn arrivals use the moving mouth. Other ships need a solid planet.
        if(id==0){
            if(body==0)body=1;
            if(body<1 || body>3){ShowStatusToast("Choose Miller, Mann or Edmunds for arrival");return false;}
        }else if(!saturn){
            const auto& planets=model.Planets();
            auto solid=[&](int n){return n>=0 && n<int(planets.size()) && !planets[n].gas && !planets[n].wormhole;};
            if(body<0){
                if(id==-2)body=2;
                else for(int i=0;i<int(planets.size());++i)if(solid(i)){body=i;break;}
            }
            if(model.IsCore() || !solid(body)){ShowStatusToast("FTL needs a solid arrival planet or moon");return false;}
        }
        if(same && !saturn && pilot.body==(id==0?body-1:body)){
            ShowStatusToast("Already at that destination");return false;
        }
    }
    if(id==0 && (body<0 || (body>9 && body!=12)))return false;
    if(id!=0 && body>=int(model.Planets().size()))return false;

    if(!piloted)LeaveAstronaut();
    flight={};
    flight.system=id;
    flight.body=body;
    flight.fromAnchor=inStarSystem?systemOriginAu:glm::dvec3(0);
    flight.start=inStarSystem?starSystem.camera:cameraPos;
    flight.toAnchor=same?flight.fromAnchor:navigationCatalog.System(id,simulationTime).anchorAu;
    flightView={};
    flightView.startFov=flightView.endFov=fieldOfView;
    flightView.fixed=fixed;
    flightView.saturnApproach=saturn;
    double radius,standOff;
    if(saturn){
        flight.name="Saturn wormhole";
        flight.initialFocus=StarSystem::SaturnWormholePosition(simulationTime);
        standOff=WormholePhysics::ThroatRadiusAu()+20000./Astronomy::metresPerAu;
        flight.arrivalSpeed=standOff*.08;
    }else if(fixed){
        flight.name=destination->name;
        flight.initialFocus=destination->localAu;
        if(kind==Kind::Nebula){
            const auto& nebula=CelestialPhenomena::Get(destination->system);
            flight.initialFocus=nebula.positionAu;
            standOff=nebula.radiusLy*Astronomy::auPerLightYear*3;
        }else if(kind==Kind::Galaxy){
            if(NearbyGalaxies::IsCatalogued(destination->system)){
                const auto& galaxy=NearbyGalaxies::Catalog.at(destination->system-NearbyGalaxies::firstId);
                flight.initialFocus=galaxy.Center();
                standOff=galaxy.Radius()*3.5;
            }else{
                const int index=destination->system;
                const auto galaxy=Universe::GalaxyAt(index>=10000?index-10000:index);
                flight.initialFocus=galaxy.centerAu;
                standOff=galaxy.axesAu.x*2.4;
            }
        }else standOff=kind==Kind::Asteroid?10000/Astronomy::metresPerAu:
            std::max(.00001,destination->diameterKm*3000/Astronomy::metresPerAu);
        flight.arrivalSpeed=standOff*.08;
        if(deepSky)flightView.endFov=55;
    }else if(id==0){
        auto target=blackHole.ResolveTarget(body,simulationTime);
        flight.name=body==0?"Gargantua":target.name;
        flight.initialFocus=target.position;
        radius=target.radius;
        standOff=std::max(6*radius,10*Astronomy::observerClearanceAu);
        flight.arrivalSpeed=radius*.25;
        if(body==12)standOff=std::max(standOff,2*radius/std::tan(glm::radians(fieldOfView*.5)));
        if(kind==Kind::Craft){
            flightView.craft=destination->body-8;
            flight.name=destination->name;
            flight.initialFocus=blackHole.CockpitPose(flightView.craft,simulationTime).position;
            standOff=105/Astronomy::metresPerAu;
            flight.arrivalSpeed=2/Astronomy::metresPerAu;
        }
    }else{
        flight.name=body<0?model.Host().name:model.Planets()[body].name;
        flight.initialFocus=model.Position(body,simulationTime);
        radius=body<0?model.Host().radiusSolar*Astronomy::solarRadiusAu:
            model.Planets()[body].radiusEarth*Astronomy::earthRadiusAu;
        standOff=body>=0 && model.Planets()[body].wormhole?12*radius:5*radius;
        flight.arrivalSpeed=radius*.5;
        if(kind==Kind::SurfaceRegion && body>=0){
            flightView.surface=true;
            flightView.site=*destination;
            flight.name=destination->name;
            previewSystem.ReleaseCamera();
            previewSystem.SelectPlanet(body);
            glm::vec3 front=cameraFront,up=cameraUp;
            PlaceAtSite(previewSystem,*destination,simulationTime,front,up,flightView.endFov);
            const auto inverse=glm::transpose(previewSystem.WeatherFrame(body,simulationTime));
            flightView.eye=inverse*(previewSystem.camera-flight.initialFocus);
            flightView.axes=inverse*glm::dmat3(glm::transpose(glm::lookAt(glm::vec3(0),front,up)));
            flight.arrivalSpeed=previewSystem.speedAu;
            standOff=radius*1.6;
        }
        if(model.IsCore()){
            standOff=2.9*GalacticCores::Get(id).DiskOuterRadiusAu();
            flight.arrivalSpeed=radius*.2;
        }else if(model.IsSolarSystem() && body==WormholePhysics::SaturnIndex){
            double half=std::atan(std::tan(glm::radians(fieldOfView*.5))*std::min(1.f,lensAspect));
            standOff=std::max(standOff,1.06*SaturnRings::outerRadiusKm*1000/Astronomy::metresPerAu/std::sin(half));
        }
    }
    if(!same && id!=0){
        try{systemLoader.Request(id,model.Host().name,simulationTime);}
        catch(const std::exception& ex){
            std::cerr<<"Could not start system load: "<<ex.what()<<"\n";
            ShowStatusToast("Could not start flight");
            return !piloted;
        }
    }
    if(inStarSystem)starSystem.ReleaseCamera();
    interiorVehicle=0;
    observerGravity=horizonReached=kerrObserverValid=landed=false;
    followSelected=followSelectedRotation=followPlanet=followSpacecraft=false;
    blackHoleJourney.Reset();
    if(piloted){
        flight.drive=engage?SystemFlight::Drive::FTL:SystemFlight::Drive::Assisted;
        mining=false;
        miningAim=-1;
        pilot.assist=ExplorerFlight::Assist::Manual;
        pilot.landingMode=pilot.boost=pilot.braking=pilot.launching=false;
        pilot.stabilizing=true;
        pilot.velocity=pilot.angularVelocity=pilot.requestedVelocity=glm::dvec3(0);
        pilot.steering={};pilot.rollRate=0;pilot.CutThrust();
        leaveSeatStart=-1;nextFlightStatus=0;
        EndPilotLook();pilotLook={};
    }
    PlanDeparture(standOff);
    flight.switched=same;
    sceneCacheValid=idleFrame=false;
    ShowStatusToast(flight.drive==SystemFlight::Drive::Assisted?
        "Course set for "+flight.name+"   |   G engage FTL   |   Esc cancel":
        (piloted?"FTL to "+flight.name+"   |   Hold Y to stand":"Flying to "+flight.name)+"   |   Esc to stop");
    RefreshPanel();UpdateTitle();
    return true;
}

void WindowManager::PlanDeparture(double standOff){
    // Launch from the hull, independent of chase-camera offset or how far
    // the parent body has travelled during assisted alignment.
    if(flight.drive!=SystemFlight::Drive::Camera){
        shipFrame=ShipFrame(pilot.body,simulationTime);
        flight.start=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
    }
    flight.departureLift={};
    auto toward=(flight.toAnchor-flight.fromAnchor)+(flight.initialFocus-flight.start);
    auto axis=glm::length(toward)>1e-14?glm::normalize(toward):glm::dvec3(cameraFront);
    flight.offset=-axis*standOff;

    // Clear the departure world's limb even when the target is below the
    // local horizon. The camera begins exactly at the user's current position.
    double scale=std::max(1e-8,glm::length(flight.start)*.04);
    auto depart=[&](glm::dvec3 center,double r){
        auto relative=flight.start-center;
        double distance=glm::length(relative);
        if(distance>r*12 || distance<1e-14 || r<=0)return;
        scale=std::max(1e-10,r);
        auto normal=relative/distance;
        double inward=glm::dot(axis,normal);
        if(inward>.2)return;
        auto tangent=axis-normal*inward;
        if(glm::length(tangent)<1e-6)
            tangent=glm::cross(normal,std::abs(normal.y)<.99?glm::dvec3(0,1,0):glm::dvec3(1,0,0));
        flight.departureLift=r*(normal*(1.5-inward)+glm::normalize(tangent)*2.2);
    };
    if(inStarSystem && starSystem.InDetailRange()){
        depart({},starSystem.Host().radiusSolar*Astronomy::solarRadiusAu);
        for(int i=0;i<int(starSystem.Planets().size());++i)
            depart(starSystem.Position(i,simulationTime),starSystem.Planets()[i].radiusEarth*Astronomy::earthRadiusAu);
    }else if(!inStarSystem){
        for(int i=1;i<=3;++i){
            const auto planet=blackHole.ResolveTarget(i,simulationTime);
            depart(planet.position,planet.radius);
        }
    }

    flight.Plan(cameraFront,cameraUp,scale,pilot.load.driveN/(pilot.load.fixedKg+pilot.fuel));
    // Wait until the server has accepted the crew's seat assignments. A
    // late unbuckle can otherwise leave the pilot flying a local-only route.
    if(flight.drive==SystemFlight::Drive::FTL){
        flight.launchCenter=ShipCenter(pilot.body,simulationTime);
        if(session.Connected())flightView.ignitionDeadline=glfwGetTime()+3.;
        else pilot.fuel-=Multiplayer::FtlCostKg(inStarSystem?activeSystemTarget:0,flight.system);
    }
}

void WindowManager::AdvanceSystemFlight(double seconds){
    if(!flight.active)return;
    if(flight.Piloted() && (!pilot.Active() || replica)){CancelSystemFlight();return;}
    if(flight.Piloted() && !pilot.AboveAtmosphere()){
        CancelSystemFlight();ShowStatusToast("FTL disengaged at atmosphere");return;
    }
    const int id=flight.system;
    if(!flight.switched && id!=0 && !arrivingSystem){
        try{arrivingSystem=systemLoader.Poll();}
        catch(const std::exception& ex){
            std::cerr<<"Destination load failed: "<<ex.what()<<"\n";
            CancelSystemFlight();
            ShowStatusToast("Destination could not be loaded");
            return;
        }
    }
    if(flightView.ignitionDeadline){
        const auto ship=session.ShipById(ShipOwner());
        if(ship && ship->Warping() && ship->pilot==session.Self()){
            flightView.ignitionDeadline=0;
            pilot.fuel-=Multiplayer::FtlCostKg(inStarSystem?activeSystemTarget:0,id);
        }else if(!session.Connected() || glfwGetTime()>=flightView.ignitionDeadline){
            CancelSystemFlight();
            ShowStatusToast("FTL launch declined   Confirm helm, seat crew and empty cargo deck");
            return;
        }
    }
    const bool aligning=flight.drive==SystemFlight::Drive::Assisted || flightView.ignitionDeadline!=0;
    // Carry the last safe hull position with the parent's orbit. The prior
    // system-space camera can already be inside a fast-moving planet.
    glm::dvec3 previous{};
    if(flight.drive==SystemFlight::Drive::FTL)
        previous=ShipCenter(pilot.body,simulationTime)+shipFrame*pilot.position/Astronomy::metresPerAu;
    const bool ready=flight.switched || id==0 || arrivingSystem;
    const double t=aligning?0.:flight.Advance(seconds,ready);
    if(flight.drive==SystemFlight::Drive::FTL && t<.5)
        flight.FollowLaunch(ShipCenter(pilot.body,simulationTime),t);
    const bool switching=!flight.switched && ready && t>=.5;
    if(switching){
        previous+=flight.fromAnchor-flight.toAnchor;
        inStarSystem=id!=0;
        showBlackHole=!inStarSystem;
        if(inStarSystem){
            starSystem.AdoptArrival(std::move(*arrivingSystem));
            arrivingSystem.reset();
            starSystem.SelectPlanet(flight.body);
            activeSystemTarget=id;
            systemOriginAu=flight.toAnchor;
            starSystem.speedAu=flight.arrivalSpeed;
            starSystem.Update(simulationTime,cameraFront,cameraUp);
        }else{
            cameraSpeed=flight.arrivalSpeed;
            blackHole.Update(simulationTime);
        }
        flight.switched=true;
        scenePanel.SetCurrentSystemName(inStarSystem?starSystem.Host().name:"Gargantua system");
    }
    // A local jump changes the ship's reference body without loading a new system.
    if(flight.Piloted() && flight.switched && t>=.5){
        const int body=flightView.saturnApproach?WormholeTransit::MouthBody:(id==0?flight.body-1:flight.body);
        if(switching || pilot.body!=body){
            auto arrival=ShipSnapshot();
            arrival.body=body;
            arrival.orbitNormal={};
            pilot=ShipMotion(arrival);
        }
    }
    glm::dvec3 focus=flight.initialFocus;
    if(flightView.saturnApproach){
        focus=StarSystem::SaturnWormholePosition(simulationTime);
    }else if(!flightView.fixed){
        if(flightView.craft)focus=blackHole.CockpitPose(flightView.craft,simulationTime).position;
        else if(id==0)focus=blackHole.ResolveTarget(flight.body,simulationTime).position;
        else if(flight.switched)focus=starSystem.Position(flight.body,simulationTime);
        else if(arrivingSystem)focus=arrivingSystem->Position(flight.body,simulationTime);
    }
    auto sample=flight.Evaluate(t,flight.switched,focus);
    const bool interrupted=flight.drive==SystemFlight::Drive::FTL && !FtlPathClear(previous,sample.local);
    if(interrupted)sample.local=previous;
    if(aligning){
        // Hold position above the moving planet while the flight computer aligns the ship.
        sample.local=ShipCenter(pilot.body,simulationTime)+ShipFrame(pilot.body,simulationTime)*pilot.position/Astronomy::metresPerAu;
        const auto toward=glm::normalize((flight.toAnchor-flight.fromAnchor)+(focus-sample.local));
        const auto turn=glm::slerp(glm::dquat(1,0,0,0),glm::dquat(glm::dvec3(cameraFront),toward),
            1.-std::exp(-4.*glm::clamp(seconds,0.,.1)));
        sample.front=glm::normalize(glm::vec3(turn*glm::dvec3(cameraFront)));
        sample.up=glm::normalize(glm::vec3(turn*glm::dvec3(cameraUp)));
    }
    if(flight.Piloted()){
        shipFrame=ShipFrame(pilot.body,simulationTime);
        const auto inverse=glm::transpose(shipFrame);
        if(!aligning)pilot.position=inverse*(sample.local-ShipCenter(pilot.body,simulationTime))*Astronomy::metresPerAu;
        const auto left=glm::normalize(glm::cross(sample.up,sample.front));
        shipAxes=glm::mat3(left,glm::cross(sample.front,left),sample.front);
        heading=inverse*glm::dmat3(shipAxes);
    }
    fieldOfView=glm::mix(flightView.startFov,flightView.endFov,float(glm::smoothstep(.25,.95,t)));
    if(flightView.surface && flight.switched && t>.5){
        // Arc around the planet before descending, even for a far-side site.
        const auto frame=starSystem.WeatherFrame(flight.body,simulationTime);
        const auto eye=frame*flightView.eye;
        const auto relative=sample.local-focus;
        const double distance=glm::length(relative);
        if(distance>1e-15 && glm::length(eye)>1e-15){
            const auto direction=relative/distance;
            const auto turn=glm::slerp(glm::dquat(1,0,0,0),glm::dquat(direction,glm::normalize(eye)),glm::smoothstep(.5,.81,t));
            const double descent=glm::smoothstep(.74,1.,t);
            sample.local=focus+(turn*direction)*glm::mix(distance,glm::length(eye),descent);
            auto view=turn*glm::quat_cast(glm::dmat3(glm::transpose(glm::lookAt(glm::vec3(0),sample.front,sample.up))));
            view=glm::slerp(view,glm::quat_cast(frame*flightView.axes),descent);
            sample.front=glm::vec3(-glm::mat3_cast(view)[2]);
            sample.up=glm::vec3(glm::mat3_cast(view)[1]);
        }
    }
    if(inStarSystem)starSystem.camera=sample.local;
    else cameraPos=sample.local;
    cameraFront=sample.front;
    cameraUp=sample.up;
    flight.remainingAu=sample.remainingAu;
    sceneCacheValid=idleFrame=false;
    if(interrupted){
        CancelSystemFlight();ShowStatusToast("FTL stopped before atmospheric entry");return;
    }
    if(t>=1){
        if(inStarSystem)starSystem.speedAu=flight.arrivalSpeed;
        else cameraSpeed=flight.arrivalSpeed;
        if(flightView.surface)PlaceAtSite(starSystem,flightView.site,simulationTime,cameraFront,cameraUp,fieldOfView);
        const bool piloted=flight.Piloted();
        if(piloted)PublishShip();
        flight.active=false;
        const bool tracking=!piloted && FollowArrival(flight.body);
        SyncCameraAngles();
        ShowStatusToast("Arrived at "+flight.name+(tracking?"   Shift+R   Release rotation follow":""));
        RefreshPanel();UpdateTitle();
    }
}

void WindowManager::EnterSelectedSystem(bool overview,bool continuousFlight) {
    if (!starSystemReady || pendingSystemTarget==0) return;
    interiorVehicle=0;
    if (!inStarSystem || activeSystemTarget!=pendingSystemTarget) {
        if(!continuousFlight)blackHole.InvalidateSky();
        if(GalacticCores::IsCore(pendingSystemTarget))starSystem.LoadCore(pendingSystemTarget);
        else if (pendingSystemTarget==-2) starSystem.LoadSolarSystem();
        else starSystem.Generate(pendingSystemTarget,previewSystem.Host().name);
        starSystem.SelectPlanet(previewSystem.Selected());
        activeSystemTarget=pendingSystemTarget;
        systemOriginAu=activeSystemTarget==-2?glm::dvec3(0):blackHole.ResolveTarget(activeSystemTarget,simulationTime).position;
        inStarSystem=true; showBlackHole=false; observerGravity=landed=false;
    }
    if (overview) starSystem.Overview(cameraFront,cameraUp);
    else {
        starSystem.GoToSelected(simulationTime,cameraFront,cameraUp);
        if(starSystem.IsSolarSystem() && starSystem.Selected()==WormholePhysics::SaturnIndex){
            // Fit the entire ring system inside the active lens, including the
            // narrow telescope field. Preserve the direction of approach.
            const auto center=starSystem.Position(WormholePhysics::SaturnIndex,simulationTime);
            const auto offset=starSystem.camera-center;
            const double halfAngle=std::atan(std::tan(glm::radians(fieldOfView*.5))*
                std::min(1.f,lensAspect));
            const double ringRadius=SaturnRings::outerRadiusKm*1000/Astronomy::metresPerAu;
            const double distance=1.06*ringRadius/std::sin(halfAngle);
            if(glm::length(offset)<distance)starSystem.camera=center+glm::normalize(offset)*distance;
        }
    }
    SyncCameraAngles(); RefreshPanel(); UpdateTitle();
}

void WindowManager::UpdateNearbySystem(){
    if(!blackHoleReady || quantumMode || interiorVehicle || observerGravity || horizonReached || (!inStarSystem && !showBlackHole))return;
    if(inStarSystem && (starSystem.IsLanded() || starSystem.IsFollowing()))return;
    const auto oldAnchor=inStarSystem?systemOriginAu:glm::dvec3(0),oldLocal=inStarSystem?starSystem.camera:cameraPos;
    const auto worldCamera=oldAnchor+oldLocal;
    const int nearest=blackHole.NearestStar(worldCamera);
    // Sun and the authored fictional Gargantua preset have separate local
    // scenes at the same legacy origin. Enter the Sun explicitly from there.
    if(!inStarSystem && nearest==-2)return;
    const auto position=nearest==-2?glm::dvec3(0):blackHole.Catalogue().Position(Universe::StarIndex(nearest));
    const double distance=glm::length((oldAnchor-position)+oldLocal);
    const bool arrival=distance<3;
    const bool rebase=inStarSystem && !starSystem.InDetailRange() && distance<glm::length(starSystem.camera)*.9;
    if((!arrival && !rebase) || (inStarSystem && nearest==activeSystemTarget))return;
    const auto direction=cameraFront,up=cameraUp;const double flightSpeed=inStarSystem?starSystem.speedAu:cameraSpeed;
    const int previousSelection=pendingSystemTarget;
    SelectCatalogue(nearest);EnterSelectedSystem(false,true);
    starSystem.camera=(oldAnchor-systemOriginAu)+oldLocal;starSystem.speedAu=flightSpeed;
    starSystem.Update(simulationTime,cameraFront,cameraUp);cameraFront=direction;cameraUp=up;
    if(rebase && previousSelection!=nearest && navigationCatalog.SystemVisible(previousSelection))SelectCatalogue(previousSelection);
    sceneCacheValid=false;SyncCameraAngles();
}
void WindowManager::UpdateNavigationAnchor(){
    if(quantumMode || !blackHoleReady)return;
    if(inStarSystem && starSystem.InDetailRange()){
        navigationAnchorAu=systemOriginAu;navigationLocalAu=glm::dvec3(0);navigationAnchorName=starSystem.Host().name;
        int nearest=-1;double best=1e100;
        for(int i=0;i<static_cast<int>(starSystem.Planets().size());++i){
            const auto& body=starSystem.Planets()[i];const auto local=starSystem.Position(i,simulationTime);
            const double radius=body.radiusEarth*Astronomy::earthRadiusAu,distance=glm::length(starSystem.camera-local);
            const double parentMass=body.parent<0?starSystem.Host().massSolar*332946.0487:starSystem.Planets()[body.parent].massEarth;
            const double hill=body.orbit.semiMajorAxis*std::cbrt(body.massEarth/(3*parentMass));
            if(distance<std::max(radius*12,hill*.5) && distance/radius<best){nearest=i;best=distance/radius;}
        }
        if(nearest>=0){navigationLocalAu=starSystem.Position(nearest,simulationTime);navigationAnchorName=starSystem.Planets()[nearest].name;}
    }else{
        const auto world=inStarSystem?systemOriginAu+starSystem.camera:cameraPos;const int id=blackHole.NearestStar(world);
        navigationAnchorAu=id==-2?glm::dvec3(0):blackHole.Catalogue().Position(Universe::StarIndex(id));navigationLocalAu=glm::dvec3(0);navigationAnchorName=id==-2?"Sun":Universe::StarName(Universe::StarIndex(id));
    }
}
NavigationEntry WindowManager::CurrentNavigationObject(){
    if(navigationSelectionValid)return navigationSelection;
    if(!HasSelection())return navigationCatalog.System(inStarSystem?activeSystemTarget:0,simulationTime);
    const int system=pendingSystemTarget;
    const int body=system==0?selectedTarget:inStarSystem && activeSystemTarget==system?starSystem.Selected():previewSystem.Selected();
    return navigationCatalog.Object(system,body,simulationTime);
}
void WindowManager::OpenNavigation(NavigationPanel::Mode mode){
    if(quantumMode){ShowStatusToast("Open Planetorium to browse celestial objects");return;}
    SetMouseCaptured(false);
    if(mode==NavigationPanel::Mode::Overview){const auto selected=CurrentNavigationObject();navigationScope=selected.kind==NavigationEntry::Kind::Planet || selected.kind==NavigationEntry::Kind::Galaxy?selected:navigationCatalog.System(pendingSystemTarget);}
    navigationPanel.Toggle(mode,glfwGetWindowAttrib(window,GLFW_VISIBLE)==GLFW_TRUE);
}
void WindowManager::ActivateNavigation(NavigationPanel::Action action,const NavigationEntry& entry){
    using Kind=NavigationEntry::Kind;
    if(action==NavigationPanel::Action::Back){navigationScope=navigationCatalog.Parent(navigationScope,simulationTime);return;}
    if(action==NavigationPanel::Action::Current){navigationScope=CurrentNavigationObject();if(navigationPanel.CurrentMode()==NavigationPanel::Mode::Finder)navigationPanel.SetQuery(navigationScope.name);return;}
    if(action==NavigationPanel::Action::Open){navigationScope=entry;return;}
    if(entry.kind!=Kind::Nebula && entry.kind!=Kind::Galaxy && entry.kind!=Kind::Universe && entry.kind!=Kind::Group){
        SelectCatalogue(entry.system);
        if(entry.kind==Kind::Planet || entry.kind==Kind::Barycentre || entry.kind==Kind::SurfaceRegion){
            if(entry.system==0)selectedTarget=entry.body;
            else{previewSystem.SelectPlanet(entry.body);if(inStarSystem && activeSystemTarget==entry.system)starSystem.SelectPlanet(entry.body);}
        }else if(entry.kind==Kind::Craft)selectedTarget=9;
    }
    navigationSelection=entry;navigationSelectionValid=true;sceneCacheValid=false;RefreshPanel();UpdateTitle();
    if(action==NavigationPanel::Action::Go){GoToNavigation(entry);navigationPanel.Hide();}
}
void WindowManager::GoToNavigation(const NavigationEntry& entry){
    if(InPlayerMode()){
        if(pilot.Active() && !cabin.walking && !replica)BeginSystemFlight(&entry,true);
        return;
    }
    blackHoleJourney.Reset();horizonReached=observerGravity=false;kerrObserverValid=false;
    using Kind=NavigationEntry::Kind;
    if(entry.kind==Kind::Universe || entry.kind==Kind::Group){navigationScope=entry;return;}
    CancelSystemFlight();
    if((entry.kind==Kind::Star || entry.kind==Kind::Core || entry.kind==Kind::Planet)
        && !entry.wormhole && BeginSystemFlight())return;
    if(entry.kind==Kind::SurfaceRegion){
        SelectCatalogue(entry.system);previewSystem.SelectPlanet(entry.body);
        EnterSelectedSystem(false);starSystem.SelectPlanet(entry.body);
        PlaceAtSite(starSystem,entry,simulationTime,cameraFront,cameraUp,fieldOfView);
        FollowArrival(entry.body);
    }
    else if(entry.kind==Kind::Nebula){
        const auto& nebula=CelestialPhenomena::Get(entry.system);const int nearest=blackHole.NearestStar(nebula.positionAu);
        SelectCatalogue(nearest);EnterSelectedSystem(false);
        const double distance=nebula.radiusLy*Astronomy::auPerLightYear*3;
        const auto toward=glm::normalize(nebula.positionAu);starSystem.camera=(nebula.positionAu-systemOriginAu)-toward*distance;
        cameraFront=glm::vec3(toward);cameraUp={0,1,0};fieldOfView=55;starSystem.speedAu=distance*.08;blackHole.InvalidateSky();
    }
    else if(entry.kind==Kind::Galaxy){
        if(NearbyGalaxies::IsCatalogued(entry.system)){
            const auto& galaxy=NearbyGalaxies::Catalog.at(entry.system-NearbyGalaxies::firstId);
            StartSolarSystem();const auto offset=-galaxy.Direction()*galaxy.Radius()*3.5;
            starSystem.camera=galaxy.Center()+offset;cameraFront=glm::normalize(glm::vec3(-offset));cameraUp=glm::vec3(galaxy.Frame()[0]);
            fieldOfView=55;starSystem.speedAu=galaxy.Radius()*.2;blackHole.InvalidateSky();
        }else if(entry.system>=10000){
            const auto galaxy=Universe::GalaxyAt(entry.system-10000);StartSolarSystem();
            const auto offset=galaxy.rotation*glm::dvec3(0,galaxy.axesAu.x*1.7,galaxy.axesAu.x*1.7);
            starSystem.camera=galaxy.centerAu+offset;cameraFront=glm::normalize(glm::vec3(-offset));cameraUp=glm::vec3(galaxy.rotation[2]);
            fieldOfView=55;starSystem.speedAu=galaxy.axesAu.x*.2;blackHole.InvalidateSky();
        }else{
            SelectCatalogue(GalacticCores::firstId+entry.system);EnterSelectedSystem(true);const auto galaxy=Universe::GalaxyAt(entry.system);starSystem.camera=galaxy.rotation*glm::dvec3(0,galaxy.axesAu.x*1.7,galaxy.axesAu.x*1.7);cameraFront=glm::normalize(glm::vec3(-starSystem.camera));cameraUp=glm::vec3(galaxy.rotation[2]);starSystem.speedAu=galaxy.axesAu.x*.2;
        }
    }
    else if(entry.kind==Kind::Craft){
        inStarSystem=false;showBlackHole=true;pendingSystemTarget=0;interiorVehicle=0;landed=observerGravity=followSelected=followSpacecraft=followPlanet=false;
        const auto pose=blackHole.CockpitPose(entry.body-8,simulationTime);cameraPos=pose.position+pose.rotation*glm::dvec3(0,30,100)/Astronomy::metresPerAu;cameraFront=glm::normalize(glm::vec3(pose.position-cameraPos));cameraUp=glm::vec3(pose.rotation[1]);cameraSpeed=2/Astronomy::metresPerAu;selectedTarget=9;
    }else{
        if(entry.system==0){
            inStarSystem=false;showBlackHole=true;interiorVehicle=0;landed=observerGravity=followSelected=followSpacecraft=followPlanet=false;
            const auto target=blackHole.ResolveTarget(entry.body<0?0:entry.body,simulationTime);
            double distance=std::max(static_cast<double>(target.radius)*6,100.0/Astronomy::metresPerAu);
            if(entry.wormhole)
                distance=std::max(distance,2.0*target.radius/std::tan(glm::radians(fieldOfView*.5)));
            cameraPos=target.position+glm::dvec3(0,0,distance);cameraFront={0,0,-1};cameraUp={0,1,0};
            cameraSpeed=target.radius*.25;sceneCacheValid=false;SyncCameraAngles();RefreshPanel();UpdateTitle();return;
        }
        EnterSelectedSystem(false);
        if(entry.kind==Kind::Asteroid || entry.kind==Kind::Barycentre){
            const double distance=entry.kind==Kind::Asteroid?10000/Astronomy::metresPerAu:std::max(.00001,entry.diameterKm*3000/Astronomy::metresPerAu);
            starSystem.camera=entry.localAu+glm::dvec3(0,0,distance);cameraFront={0,0,-1};cameraUp={0,1,0};trajectories=true;
        }
    }
    navigationSelection=entry;navigationSelectionValid=true;
    sceneCacheValid=false;SyncCameraAngles();RefreshPanel();UpdateTitle();
}

void WindowManager::RefreshObjectEditor(){
    if(!objectEditor.NativeHandle())return;
    std::string name="No object selected";
    const bool editable=blackHoleReady && !quantumMode && pendingSystemTarget==0 && selectedTarget==0 && (!navigationSelectionValid || navigationSelection.system==0 && navigationSelection.kind==NavigationEntry::Kind::Core);
    if(navigationSelectionValid)name=navigationSelection.name;
    else if(quantumMode)name="Quantum state";
    else if(pendingSystemTarget!=0 && HasSelection()){
        const auto& system=inStarSystem && activeSystemTarget==pendingSystemTarget?starSystem:previewSystem;
        const int body=system.Selected();
        name=body>=0?system.Planets()[body].name:system.Host().name;
    }else if(selectedTarget>=0)name=selectedTarget==0?"Gargantua":blackHole.ResolveTarget(selectedTarget,simulationTime).name;
    objectEditor.SetObject(name,editable,blackHole.Spin(),BlackHole::HorizonRadius(),blackHole.ChargeFraction());
    const int diskId=editable?0:pendingSystemTarget;
    const bool diskEditable=editable || (!quantumMode && HasSelection() && GalacticCores::IsCore(diskId)
        && (!navigationSelectionValid || navigationSelection.kind==NavigationEntry::Kind::Core));
    const auto disk=blackHole.DiskAppearance(diskEditable?diskId:0);
    objectEditor.SetDisk(diskEditable,disk.x,disk.y,[this,diskId](double thickness,double temperature){
        blackHole.SetDiskAppearance(diskId,static_cast<float>(thickness),static_cast<float>(temperature));
        sceneCacheValid=false;RefreshPanel();UpdateTitle();
    });
}

namespace {
std::string ElapsedClock(double elapsed) {
    const auto seconds = static_cast<std::uint64_t>(std::max(0.0, elapsed));
    std::ostringstream label;
    label << std::setfill('0') << std::setw(2) << seconds / 3600
        << ':' << std::setw(2) << seconds / 60 % 60 << ':' << std::setw(2) << seconds % 60;
    return label.str();
}
}

void WindowManager::RefreshPanel() {
    RefreshObjectEditor();
    scenePanel.SetMagnitude(EffectiveMagnitudeLimit(),limitingMagnitude,EffectiveGalaxyMagnitudeLimit());
    if (mainMenu.Visible()) return;
    std::ostringstream playback;
    if(quantumMode)playback<<"STATE t = "<<std::fixed<<std::setprecision(3)<<quantum.Time()<<"\r\n"<<(quantumPlaying?"PLAYING":"PAUSED")<<"  |  "<<quantumRates[quantumRateIndex]<<"x";
    else{
        const auto calendar = inStarSystem ? starSystem.LocalCalendar(simulationTime) : std::string{};
        if (!calendar.empty()) playback << "LOCAL " << calendar << "\r\n";
        playback << (calendar.empty() ? "LOCAL " : "OBSERVER ") << ElapsedClock(localTime)
            << "   WORLD " << ElapsedClock(simulationTime);
        playback<<"\r\n"<<(simulationPlaying?"PLAYING":"PAUSED")<<"  |  "<<WorldClock::rates[timeRateIndex]<<"x time";
    }
    scenePanel.SetPlayback(quantumMode?quantumPlaying:simulationPlaying,playback.str());
    if(flight.active){
        std::ostringstream info;
        info<<(flight.Piloted()?"FTL to ":"Flying to ")<<flight.name<<"\n";
        if(flight.drive==SystemFlight::Drive::Assisted)info<<"G to engage   |   ";
        else info<<int(100*flight.elapsed/flight.duration)<<"%   |   ";
        if(flight.remainingAu>Astronomy::auPerLightYear)info<<std::setprecision(4)<<flight.remainingAu/Astronomy::auPerLightYear<<" ly";
        else info<<std::setprecision(4)<<flight.remainingAu<<" AU";
        info<<" remaining\nEsc to stop";
        scenePanel.SetInformation(info.str());
        return;
    }
    if(!quantumMode && !HasSelection()){
        scenePanel.SetInformation("No object selected\n\nClick an object or use F3 to find one.");
        return;
    }
    if(navigationSelectionValid && navigationSelection.kind==NavigationEntry::Kind::Nebula){scenePanel.SetInformation(CelestialPhenomena::Information(navigationSelection.system));return;}
    if(navigationSelectionValid && navigationSelection.kind==NavigationEntry::Kind::SurfaceRegion){
        scenePanel.SetInformation(navigationSelection.name+"\n"+navigationSelection.type+"\nEarth");
        return;
    }
    if(navigationSelectionValid && (navigationSelection.kind==NavigationEntry::Kind::Galaxy || navigationSelection.kind==NavigationEntry::Kind::Asteroid || navigationSelection.kind==NavigationEntry::Kind::Barycentre)){
        auto info=navigationSelection.name+"\n"+navigationSelection.type+"\nParent: "+navigationSelection.parent;
        if(navigationSelection.kind==NavigationEntry::Kind::Galaxy && navigationSelection.system==0)
            info+="\n\nAppearance: Courtesy NASA/JPL-Caltech\nPIA10748 artist concept, reconstructed as an illustrative 3D light field.\n";
        if(navigationSelection.kind==NavigationEntry::Kind::Galaxy && NearbyGalaxies::IsCatalogued(navigationSelection.system)){
            const auto& galaxy=NearbyGalaxies::Catalog[navigationSelection.system-NearbyGalaxies::firstId];
            std::ostringstream data;data<<"\n\nDistance from Sun: "<<galaxy.distanceLy<<" ly\nApparent V magnitude: "<<galaxy.magnitude
                <<"\nAngular extent from Sun: "<<galaxy.majorArcmin<<" x "<<galaxy.minorArcmin<<" arcmin\nJ2000 catalogue position\n";
            if(galaxy.morphology==4)data<<"Detached blue stellar ring and yellow nucleus\nAppearance: NASA and the Hubble Heritage Team (STScI/AURA)\nAcknowledgment: Ray A. Lucas (STScI/AURA)\n120,000 ly outer-ring diameter; distance is approximate.\n";
            else data<<"Illustrative galaxy structure\n";info+=data.str();
        }
        scenePanel.SetInformation(info);return;
    }
    if (quantumMode) scenePanel.SetInformation(quantum.Information());
    else if (pendingSystemTarget!=0) {
        const auto& system=inStarSystem && activeSystemTarget==pendingSystemTarget?starSystem:previewSystem;
        auto info=system.Information(simulationTime);
        if(!navigationAnchorName.empty())info+="\nNavigation reference: "+navigationAnchorName+"\n";
        if(navigationSelectionValid){std::ostringstream distance;distance<<std::setprecision(8)<<navigationSelection.Distance(navigationAnchorAu,navigationLocalAu)/Astronomy::auPerLightYear;info+="Selected distance from reference: "+distance.str()+" ly\n";}
        if (system.IsSolarSystem()) info+="\n1:1 physical radii and distances\nJ2000 frozen Keplerian elements\n4096 representative belt/KBO markers\nMercury, Earth, the Moon, Mars and Saturn use observational maps.\n";
        scenePanel.SetInformation(info);
    } else {
        std::string info="GARGANTUA (inspired by Interstellar)\nSupermassive black hole\nMass: 100 million solar masses\nSchwarzschild reference radius: 1.974 AU\nCraft dynamics: Schwarzschild approximation\nAge: fictional / unspecified\n\n";
        if (selectedTarget>=0) info+="Selected: "+blackHole.ResolveTarget(selectedTarget,simulationTime).name+"\n";
        std::ostringstream rayModel;
        rayModel<<"Ray model: "<<(blackHole.Charge()!=0?"GPU Kerr-Newman":std::abs(blackHole.Spin())>.0001?"GPU Kerr":"GPU Schwarzschild")
            <<"\nDimensionless spin: "<<blackHole.Spin()<<"\nCharge |Q/M|: "<<blackHole.Charge()<<"\nMaximum ray steps: "<<blackHole.RayBudget()<<"\n";
        info+=rayModel.str();
        if(kerrObserverValid && (observerGravity || horizonReached))
            info+="Free fall uses rotating black-hole gravity.\nThe outer horizon is crossed continuously.\nThe inner-horizon region is outside this model.\n";
        if(selectedTarget>=1 && selectedTarget<=3){
            const auto& planet=InterstellarWorlds::Get(selectedTarget-1);
            std::ostringstream details;
            details<<planet.classification<<"\nRadius: "<<planet.radiusEarth<<" Earth\nMass: "<<planet.massEarth
                <<" Earth\nOrbit: "<<planet.orbit.semiMajorAxis<<" AU; eccentricity "<<planet.orbit.eccentricity
                <<"\nOrbital elements and masses are illustrative model choices.\n";
            info+=details.str();
        }
        std::ostringstream clock;
        clock<<std::setprecision(12)<<"\nCamera clock / distant clock: "<<cameraClockRate<<"\n";
        info+=clock.str();
        if(selectedTarget==9){
            const double r=glm::length(blackHole.SpacecraftPosition());
            const double speedUnits=Astronomy::metresPerAu/1000;
            std::ostringstream telemetry;
            telemetry<<blackHole.SpacecraftStatus()<<"\nSpeed: "<<blackHole.SpacecraftSpeedAu()*speedUnits
                <<" km/s\nLocal escape speed: "<<std::sqrt(2*BlackHole::GravityParameter()/r)*speedUnits
                <<" km/s\nFuel: "<<blackHole.SpacecraftFuelSeconds()/3600<<" engine hours\n"
                <<"Endurance proper time: "<<blackHole.SpacecraftProperTime()/3600<<" hours\n"
                <<"Rangers: "<<(blackHole.RangersDetached()?"detached / coasting":"docked")<<"\n"
                <<"Orbital energy: "<<(blackHole.SpacecraftEnergy()>0?"positive / unbound":"negative / bound")<<"\n";
            info+=telemetry.str();
        }
        if(landed)info+="\nHigh-detail surface: 100 m around camera\nCoarser terrain beyond 100 m\n";
        info+="\nMann: frozen world, 50-650 AU orbit\nEdmunds: rocky world, 1200 AU semimajor axis\nSpacecraft: departure near Mann, gravity-driven inbound coast and finite-fuel periapsis burn\nEarth and Saturn are in the Solar System preset.\n";
        info+="\nPhysical AU distances and body radii\nMiller radius: 6371 km (Earth scale)\nMiller orbit: 23.7 AU, 12 horizons\nWider illustrative orbit; vehicle dynamics use Schwarzschild.\nObserver envelope: Hubble 13.2 x 4.2 m\n";
        scenePanel.SetInformation(info);
    }
}

void WindowManager::SetVisorRaised(bool raised){
    astronaut.visorRaised=raised;
    engineMenu.Check(VisorCommand,raised);
    sceneCacheValid=false;
}

void WindowManager::HandleInterfaceCommand(int id,int notification) {
#ifdef _WIN32
    if(id>=15000 && id<=15099){MarketCommand(id);return;}
    if(id>=ModeratorCommand && id<ModeratorCommand+int(Multiplayer::MaxPlayers)){
        const auto index=std::size_t(id-ModeratorCommand);
        if(!session.DirectHost() || index>=moderatorRoster.size())return;
        // The slot can change hands between opening the list and the posted click.
        const auto& guest=moderatorRoster[index];
        if(!session.SetModerator(guest.slot,guest.ticket,!guest.moderator))
            ShowStatusToast("Player unavailable   Reopen Add Moderators");
        else ShowStatusToast(guest.name+(guest.moderator?" is no longer a moderator":" is now a moderator"));
        moderatorRoster.clear();
        return;
    }
    if(id>=PostCommand && id<PostCommand+int(postSettings.size())){
        const int index=id-PostCommand;
        if(index && !postProcessing.enabled)return;
        bool& value=index?postProcessing.effects[index-1]:postProcessing.enabled;
        value=!value;
        sceneCacheValid=false;
        UpdatePerformanceMenu();
        if(saveAppearance){
            const auto file=PlayerSettingsPath(true);
            if(file.empty() || !WritePrivateProfileStringW(L"Performance",postSettings[index].key,
                                                         value?L"1":L"0",file.c_str()))
                ShowStatusToast("Could not save post-processing preference");
        }
        return;
    }
    if(id==SkinScatteringCommand){
        astronaut.skinScattering=!astronaut.skinScattering;
        sceneCacheValid=idleFrame=false;
        appearance.dirty=true;
        UpdatePerformanceMenu();
        if(saveAppearance){
            const auto file=PlayerSettingsPath(true);
            if(file.empty() || !WritePrivateProfileStringW(L"Performance",skinScatteringKey,
                    astronaut.skinScattering?L"1":L"0",file.c_str()))
                ShowStatusToast("Skin scattering changed for this session only. Could not save settings.");
        }
        return;
    }
    if(id==GraphCommand){
        performanceGraph.visible=!performanceGraph.visible;
        engineMenu.Check(GraphCommand,performanceGraph.visible);
        return;
    }
    if(id==WeatherModeCommand || id==WeatherModeCommand+1){
        SetLiveWeather(id==WeatherModeCommand+1);
        return;
    }
    if(id>=AuroraCommand && id<AuroraCommand+int(auroraLevels.size())){
        SetAuroraMode(AuroraMode(id-AuroraCommand));
        return;
    }
    if(id==WeatherInternetCommand || id==AuroraInternetCommand){
        // These two menu entries mirror one session-only permission.
        weatherInternetAllowed=!weatherInternetAllowed;
        UpdatePerformanceMenu();
        if(auroraMode==AuroraMode::Live)UpdateAurora(true);
        if(liveWeather)UpdateLiveWeather(true);
        if(!weatherInternetAllowed || (!liveWeather && auroraMode!=AuroraMode::Live))
            ShowStatusToast(weatherInternetAllowed?"Internet allowed for weather and auroras this session":
                "Internet disabled for weather and auroras");
        return;
    }
    if((id>=PresetCommand && id<PresetCommand+int(presets.size())) || id==ResolutionCommand){
        if(!engineMenu.Enabled(id))return;
        if(id==ResolutionCommand)renderPercent=engineMenu.SliderValue(id);
        else ApplyPerformancePreset(id-PresetCommand);
        sceneCacheValid=false;
        UpdatePerformanceMenu();
        RefreshPanel();
        if(glfwGetWindowAttrib(window,GLFW_VISIBLE)){
            const auto file=PlayerSettingsPath(true);
            if(file.empty() ||
                !WritePrivateProfileStringW(L"Performance",L"RenderingResolution",std::to_wstring(renderPercent).c_str(),file.c_str()) ||
                (id!=ResolutionCommand &&
                    (!WritePrivateProfileStringW(L"Performance",L"Preset",presets[performancePreset].name,file.c_str()) ||
                     !WritePrivateProfileStringW(L"Performance",L"Shadow",shadowLevels[int(shadowQuality)],file.c_str()))))
                ShowStatusToast("Graphics settings changed for this session only.");
        }
        return;
    }
    if(id>=ShadowCommand && id<ShadowCommand+int(shadowLevels.size())){
        if(rasterQuality)return;
        SetShadowQuality(ShadowQuality(id-ShadowCommand));
        UpdatePerformanceMenu();
        if(glfwGetWindowAttrib(window,GLFW_VISIBLE)){
            const auto file=PlayerSettingsPath(true);
            if(file.empty() || !WritePrivateProfileStringW(L"Performance",L"Shadow",shadowLevels[int(shadowQuality)],file.c_str()))
                ShowStatusToast("Shadow quality changed for this session only. Could not save settings.");
        }
        return;
    }
    if(id>=WildlifeGoreCommand && id<WildlifeGoreCommand+int(wildlifeLevels.size())){
        wildlifeGore=id-WildlifeGoreCommand;
        starSystem.SetWildlifeGore(wildlifeGore);
        sceneCacheValid=false;
        UpdatePerformanceMenu();
        const auto file=PlayerSettingsPath(true);
        if(file.empty() || !WritePrivateProfileStringW(L"Performance",L"WildlifeGore",wildlifeLevels[wildlifeGore],file.c_str()))
            ShowStatusToast("Wildlife gore updated for this session only. Could not save settings.");
        else ShowStatusToast(wildlifeGore==0?"Wildlife gore off":wildlifeGore==1?"Wildlife gore reduced":"Wildlife gore full");
        return;
    }
    // A menu click is always a time command, independent of the physical Space key.
    if(!quantumMode && (id==2107 || id==GLFW_KEY_SPACE)){
        if(WorldClockLocked())return;
        cameraLift={};
        simulationPlaying=!simulationPlaying;
        RefreshPanel();
        UpdateTitle();
        SetFocus(glfwGetWin32Window(window));
        return;
    }
    if(id==3030){OpenMainMenu();return;}
    if (id==3010) mainMenu.Show(AppMenu::Page::Planetorium);
    else if (id==3011) {
        mainMenu.Show(AppMenu::Page::Quantum);
        mainMenu.SetQuantumInformation(QuantumStates::Examples()[std::max(0,mainMenu.SelectedQuantum())].explanation);
    } else if (id==3015) mainMenu.Show(AppMenu::Page::Home);
    else if (id==3012) StartSolarSystem();
    else if (id==3013) StartGargantua();
    else if (id==3014) StartQuantum(mainMenu.SelectedQuantum());
    else if (id==3020 && notification==LBN_SELCHANGE)
        mainMenu.SetQuantumInformation(QuantumStates::Examples()[std::max(0,mainMenu.SelectedQuantum())].explanation);
    else if (id==3020 && notification==LBN_DBLCLK) StartQuantum(mainMenu.SelectedQuantum());
    else if (id==2100 && notification==EN_CHANGE) scenePanel.Filter();
    else if (id==2101 && (notification==LBN_SELCHANGE || notification==LBN_DBLCLK)) {
        const int choice=scenePanel.SelectedStar();
        if (choice!=-1) SelectCatalogue(choice);
        if (notification==LBN_DBLCLK && !quantumMode) HandleInterfaceCommand(2104,0);
    } else if (id==2103 && (notification==LBN_SELCHANGE || notification==LBN_DBLCLK)) {
        const int body=scenePanel.SelectedPlanet();
        if (body>=0) {
            navigationSelectionValid=false;
            if (pendingSystemTarget==0) selectedTarget=body;
            else {
                previewSystem.SelectPlanet(body-1);
                if (inStarSystem && activeSystemTarget==pendingSystemTarget) starSystem.SelectPlanet(body-1);
            }
            RefreshPanel();
        }
        if (notification==LBN_DBLCLK) HandleInterfaceCommand(2104,0);
    } else if(id>=2110 && id<=2116 && InPlayerMode()){return;
    } else if(id>=2110 && id<=2112){SetMagnitudeLimit(id==2111?7.f:limitingMagnitude+(id==2110?-.2f:.2f));
    } else if(id>=2114 && id<=2116){SetGalaxyMagnitudeLimit(id==2115?14.f:galaxyLimitingMagnitude+(id==2114?-.2f:.2f));
    } else if(id==2107){
        KeyCallback(window,GLFW_KEY_SPACE,0,GLFW_PRESS,0);RefreshPanel();UpdateTitle();
        // The native button takes focus on click; return it before the next
        // viewport mouse press so GLFW does not discard that look gesture.
        SetFocus(glfwGetWin32Window(window));
    } else if (id==2104) {
        KeyCallback(window,GLFW_KEY_G,0,GLFW_PRESS,0);
        SetFocus(glfwGetWin32Window(window));
    } else if (id<2100) KeyCallback(window,id,0,GLFW_PRESS,0);
#endif
}

void WindowManager::UpdateTitle() {
    if (mainMenu.Visible()) return;
    if (quantumMode) {
        std::ostringstream title;
        title<<"Quantum Simulation | "<<QuantumStates::Examples()[quantum.Selected()].name
            <<(quantumPlaying?" | Playing":" | Paused")<<" | t="<<std::fixed<<std::setprecision(3)
            <<quantum.Time()<<" | "<<quantumRates[quantumRateIndex]<<"x | Space play/pause | R restart | F10 menu";
        SetApplicationTitle(window,title.str()); return;
    }
    std::ostringstream title;
    const auto calendar = inStarSystem ? starSystem.LocalCalendar(simulationTime) : std::string{};
    const bool adaptive=optics.UsesAutoExposure(visionProfile,hdrMode);
    if(session.Active())title<<session.Status()<<" | ";
    if(flight.Piloted() && flight.drive==SystemFlight::Drive::Assisted)title<<"Course to "<<flight.name<<"  |  G engage FTL  |  Esc cancel  |  ";
    else if(flight.active)title<<(flight.Piloted()?"FTL to ":"Flying to ")<<flight.name<<"   "<<int(100*flight.elapsed/flight.duration)<<"%  |  Esc to stop  |  ";
    title << (inStarSystem ? starSystem.Host().name : showBlackHole ? "Gargantua-inspired" : "Model")
          << (blackHoleJourney.tesseract?" | Tesseract":"")
          << " | " << CameraOptics::Name(visionProfile)
          << (hdrMode?" | HDR":adaptive?" | Pure exposure (auto)":" | Pure exposure (fixed)")
          << (adaptive?" | EV bias ":" | EV ") << std::showpos << exposureEv << std::noshowpos;
    if(LensCalibration::IsInstrument(visionProfile))
        title<<" | "<<std::setprecision(3)<<LensCalibration::ExposureSeconds(visionProfile,exposureEv)<<" s";
    title
          << (followPlanet ? " | Miller flyby" : "")
          << (followSpacecraft ? " | Spacecraft" : "")
          << (followSelected ? (followSelectedRotation?" | Following rotation":" | Following position") : "")
          << (fallingSuit.Active()?" | Astronaut / EVA  (V camera)": "")
          << (astronaut.active?std::string(" | Astronaut / ")+astronaut.Activity()+
              (astronaut.firstPerson?" / First person":" / Cinematic")+"  (V camera)":
              DepthBelowWater()>0?" | Underwater "+std::to_string(static_cast<int>(std::ceil(DepthBelowWater())))+" m | F dive / R rise":
              landed?(landedPlanet==0?" | Surface free-cam | F dive / R rise":" | Surface free-cam"):
              inStarSystem && starSystem.CanDive()?" | F dive / R rise":"")
          << (observerGravity ? " | Falling free-cam" : "")
          << (horizonReached ? (blackHoleJourney.inside
              ? " | Inside event horizon" : " | Horizon crossed") : "")
          << (photonView ? " | Photon samples: fly aside to inspect" : "")
          << (showBlackHole && selectedTarget >= 0 ? " | Selected " + blackHole.ResolveTarget(selectedTarget, simulationTime).name + " [G]" : "")
          << (simulationPlaying ? " | Playing" : " | Paused")
          << (calendar.empty() ? " | Local " : " | Local " + calendar + " | Observer ")
          << ElapsedClock(localTime) << " | World " << ElapsedClock(simulationTime)
          << " | " << WorldClock::rates[timeRateIndex] << "x time"
          << " | Speed " << _UTILITY_::SpeedLabel(pilot.Active()?pilot.Speed()/Astronomy::metresPerAu:
              astronaut.active?astronaut.Speed()/Astronomy::metresPerAu:InTesseractRoom()?TesseractSpeed()/Astronomy::metresPerAu:
              inStarSystem?starSystem.speedAu:cameraSpeed,inStarSystem || showBlackHole)
          << " | Mag limit "<<std::fixed<<std::setprecision(2)<<EffectiveMagnitudeLimit()
          << (showBlackHole ? std::string(" | Craft ") + blackHole.SpacecraftStatus() : "")
          << (showBlackHole ? " | Light age " + std::to_string(
              blackHole.SpacecraftLightAge(cameraPos, simulationTime)) + " s" : "")
          << (astronaut.active?" | Wheel distance | RMB look | Shift run | Hold F to interact | Ctrl dive / Space rise":" | Wheel speed | Shift+RMB zoom | MMB reset | Esc cursor");
    SetApplicationTitle(window, title.str());
}

bool WindowManager::VehicleLookAvailable()const{
    return driving || (pilot.Active() && (!cabin.walking || cabin.helmSeated || cabin.passenger>=0)) ||
           (interiorVehicle && stationMode!=StationMode::Walking);
}

void WindowManager::EndPilotLook(){
    pilotLooking=0;
    if(pilotLookGrabbed)SetMouseCaptured(false);
}

glm::vec3 WindowManager::PilotView(glm::vec3 front,glm::vec3 up) const {
    if(pilotLook==glm::vec2(0))return front;
    const float elevation=std::asin(glm::clamp(glm::dot(front,up),-1.f,1.f));
    const float limit=glm::radians(80.f);
    const float pitch=glm::clamp(elevation+pilotLook.y,-limit,limit)-elevation;
    CameraMotion::Look(front,up,pilotLook.x,pitch,true);
    return front;
}

int WindowManager::HandViewModel() const{
    const auto& gear=surfaceVehicles[cargoSlot];
    return gear.held && (PickupView::Supported(gear.model) || gear.model==GearMods::butterfly) && astronaut.active && !eva.active &&
        !RescueBusy() && !astronaut.Recovering() && !astronaut.SwimmingFully()?gear.model:-1;
}

bool WindowManager::CanMineGround() const {
    return !session.Active() && RescueSurface() && !fallingSuit.Active() && !concourse.Inside() &&
        stationMode==StationMode::Off && LandingWater()<=.1 && !astronaut.SwimmingFully();
}

void WindowManager::MineGround(glm::dvec3 eye,glm::dvec3 muzzle){
    if(!miningHeld || miningCooldown>0 || !CanMineGround())return;
    miningCooldown=.21f;
    constexpr double reach=12.;
    const auto ray=animalAimDirection*reach;
    const auto site=LandingSite();
    const auto& field=EarthExcavation::Local(site);
    const double datum=LandingDatum();
    const auto surface=[&](glm::dvec3 n){return datum+LandingElevation(n);};
    const double f=field.Trace(animalAimOrigin,ray,surface);
    if(f>=1.)return;
    const auto hit=animalAimOrigin+f*ray;
    const auto centre=hit+animalAimDirection*.36;
    if(inStarSystem && !starSystem.CanExcavate(site.body,glm::normalize(centre))){
        ShowStatusToast("Protected terrain or shoreline");return;
    }
    // Reject deflected sweeps too. A sliding path of equal length could
    // otherwise carve through a solid prop or tree.
    const auto step=hit-muzzle;
    auto contacts=SurfaceCollision::SphereSweep(muzzle,step,.035);
    if(inStarSystem)starSystem.GatherSuitContacts(site.body,contacts,false);
    CollectVehicles(contacts,site.body);
    if(glm::distance(contacts.Sweep(step),step)>.01)return;
    if(field.Contains(centre,1.54))return;
    if(!EarthExcavation::World().Mine(site,centre)){
        ShowStatusToast("Excavation limit reached here");return;
    }
    const glm::dmat3 frame(LandingFrame());
    miningFrom=glm::vec3(frame*(muzzle-eye));
    miningTo=glm::vec3(frame*(hit-eye));
    miningBeam=true;
    sceneCacheValid=false;
}

void WindowManager::SetMouseCaptured(bool captured) {
    if(!captured){
        pilotLooking=0;
        pilotLookGrabbed=false;
        miningHeld=false;
        astronaut.pickupView={};
    }
    mouseCaptured = captured;
    firstMouse = true;
    glfwSetInputMode(window, GLFW_CURSOR, captured && isFocused ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, captured && isFocused ? GLFW_TRUE : GLFW_FALSE);
}

void WindowManager::MouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    auto& manager=*static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if(manager.InPlayerMode() && manager.Incapacitated() && !manager.vitalHud.open &&
       !manager.mainMenu.Visible() && !manager.engineMenu.Open())return;
    if(manager.catalogue.open){
        if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_RIGHT)manager.CatalogueKey(GLFW_KEY_ESCAPE,action,0);
        else if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_LEFT){
            double x,y;
            glfwGetCursorPos(window,&x,&y);
            manager.CatalogueMouse(x,y,true);
        }
        return;
    }
    if(button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_RELEASE)manager.miningHeld=false;
    if(manager.concourse.kiosk>=0)return;
    if(manager.shipNameEditor.Open())return;
    if(manager.propImport.model){manager.PropMouse(button,action);return;}
    // A menu may have opened between the press and the release.
    if(button==GLFW_MOUSE_BUTTON_RIGHT && action==GLFW_RELEASE)manager.astronaut.pickupView.pressed=-1;
    if (manager.mainMenu.Visible()) return;
    if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_LEFT && !manager.mouseCaptured &&
       !manager.InteractionView() && manager.dockNotice.displayed.token && manager.DockNoticeVisible()){
        double x,y;
        glfwGetCursorPos(window,&x,&y);
        const int hit=manager.dockNotice.Hit({x,y});
        if(hit>=0){
            manager.ReplyToDock(manager.dockNotice.displayed,hit==0);
            return;
        }
    }
    if(manager.placement.Active()){
        if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_LEFT)manager.ConfirmPlacement();
        if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_RIGHT)manager.CancelPlacement();
        return;
    }
    if(manager.spawnMenu.open){
        double x,y;
        glfwGetCursorPos(window,&x,&y);
        manager.SpawnMouse(button,action,x,y);
        return;
    }
    if(manager.modPanel.Open()){manager.ModMouse(button,action);return;}
    if(manager.inventoryOpen){manager.InventoryMouse(button,action);return;}
    if(action==GLFW_PRESS && manager.engineMenu.Open()){manager.engineMenu.Reset();return;}
    if(manager.InteractionView()){
        const bool click=button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_PRESS;
        if(click)manager.interactionClicked=true;
        if(!manager.shipFocus){
            if(action==GLFW_PRESS && button==GLFW_MOUSE_BUTTON_RIGHT)manager.EndShipFocus();
            return;
        }
        if(button==GLFW_MOUSE_BUTTON_RIGHT && manager.pilot.Active() &&
           (!manager.cabin.walking || manager.cabin.helmSeated))return;
        if(manager.socialPanel.open || manager.companionPanel.open){
            if(action==GLFW_PRESS && (button==GLFW_MOUSE_BUTTON_LEFT || button==GLFW_MOUSE_BUTTON_RIGHT)){
                const int row=manager.companionPanel.selected;
                const bool social=manager.socialPanel.open;
                if(social && button==GLFW_MOUSE_BUTTON_LEFT)manager.UseSocial();
                manager.EndShipFocus();
                if(!social && button==GLFW_MOUSE_BUTTON_LEFT)manager.UseCompanion(row);
            }
            return;
        }
        if(button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_RELEASE){
            manager.heldGrip=ShipAction::None;
            manager.gripInput={};
            manager.helmMap.dragging=false;
        }
        if(action==GLFW_PRESS){
            const auto control=button==GLFW_MOUSE_BUTTON_LEFT?manager.ShipControls(false):ShipAction::None;
            if(click && control==ShipAction::None)return;
            if(manager.surfacePad.focused){
                if(click)manager.PressSurfacePad(control);
                else manager.EndShipFocus();
                return;
            }
            if(control==ShipAction::ScanCard){
                const auto ship=manager.reader.focus;
                manager.ClearInteractionTarget();manager.ScanReader(ship);return;
            }
            if(control==ShipAction::Table){manager.PlayGame();return;}
            if(control==ShipAction::HeldEquipment){
                if(manager.surfaceVehicles[cargoSlot].held && manager.BeginItemFocus())
                    manager.interactionChoice={};
                return;
            }
            if(control==ShipAction::FlightNav){manager.ClickFlightNav();return;}
            if(control==ShipAction::PlanetMap || control==ShipAction::SystemMap || control==ShipAction::RotateMap){
                auto& map=manager.helmMap;
                map.dragging=control==ShipAction::RotateMap;
                map.last=manager.shipCursor;
                if(!map.dragging){map.system=control==ShipAction::SystemMap;map.angles={};}
                map.refresh=0;
                manager.sceneCacheValid=false;
                return;
            }
            if(control==ShipAction::FlightControl || ExplorerInteraction::ControlChoice(control)){
                // Keep the panel open so the pilot can see the confirmed scope.
                manager.interactionChoice={};
                manager.UseShipControl(control);
                return;
            }
            if(control==ShipAction::TranslateGrip || control==ShipAction::SteerGrip){
                manager.heldGrip=control;
                manager.gripStart=manager.shipCursor;
                manager.gripInput={};
                return;
            }
            if(manager.vehicleFocus.model>=0){
                manager.FinishVehicleFocus(control==ShipAction::UseVehicle);
            }else if(manager.itemFocus){
                if(click && control!=ShipAction::ItemInventory && control!=ShipAction::ReadCatalogue)manager.ClearInteractionTarget();
                else manager.EndShipFocus();
                manager.UseItemControl(control);
            }else if(manager.rescue.target<Multiplayer::MaxPlayers){
                manager.UseRescueControl(control);
                manager.EndShipFocus();
            }else{
                if(!click || control==ShipAction::Rename || control==ShipAction::Television ||
                   control==ShipAction::StationAccess || control==ShipAction::EnduranceHatch ||
                   control==ShipAction::Leave)manager.EndShipFocus();
                manager.UseShipControl(control);
            }
        }
        return;
    }
    if(button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_PRESS && manager.mouseCaptured &&
       !manager.EditingText() && !manager.engineMenu.Open() && !manager.zoomDragging &&
       manager.surfaceVehicles[cargoSlot].held && PickupMesh::Catalogue(manager.surfaceVehicles[cargoSlot].model)){
        manager.UseItemControl(ShipAction::ReadCatalogue);
        return;
    }
    if(button==GLFW_MOUSE_BUTTON_LEFT && manager.mouseCaptured && manager.CanFire()){
        if(action==GLFW_PRESS)manager.fighterView.queued=true;
        return;
    }
    if(button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_PRESS && manager.mouseCaptured &&
       manager.astronaut.active && !manager.eva.active && !manager.driving && !manager.EditingText() &&
       !manager.shipFocus && !manager.placement.Active() && !manager.astronaut.Recovering() &&
       !manager.RescueBusy() && !manager.zoomDragging && !manager.engineMenu.Open()){
        const auto& prop=manager.surfaceVehicles[cargoSlot];
        if(prop.held && PickupMesh::Provision(prop.model)){
            manager.UseItemControl(ShipAction::ConsumeItem);
            return;
        }
        if(prop.held && prop.model==PickupMesh::Id(PickupMesh::Kind::Miner)){
            if(manager.session.Active())manager.ShowStatusToast("Terrain mining is available in solo play");
            else if(!manager.CanMineGround())manager.ShowStatusToast("Mine dry ground on a planet or moon");
            else manager.miningHeld=true;
            return;
        }
        if(prop.held && (PickupMesh::Melee(prop.model) || PickupMesh::Burst(prop.model) || PickupView::Supported(manager.HandViewModel()))){
            if(manager.propActionModel!=prop.model){
                manager.propActionStart=glfwGetTime();
                manager.propActionModel=prop.model;
                manager.ItemAction(prop.model);
            }
            return;
        }
    }
    if(button==GLFW_MOUSE_BUTTON_LEFT && action==GLFW_PRESS && manager.mouseCaptured &&
       manager.AnimalInteraction((mods&GLFW_MOD_SHIFT)?135.f:40.f))return;
    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS) {
            const bool shift = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS
                || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
            if (shift && !manager.InPlayerMode()) {
                manager.zoomDragging = true;
                firstMouse = true;
#ifdef _WIN32
                SetCapture(glfwGetWin32Window(window));
#endif
            } else if(const int model=manager.HandViewModel();PickupView::Supported(model) && !manager.EditingText()){
                if(!manager.mouseCaptured)manager.SetMouseCaptured(true);
                manager.astronaut.pickupView.pressed=model;
            } else {
                manager.SetMouseCaptured(!manager.mouseCaptured);
            }
        } else if (action == GLFW_RELEASE) {
            if (manager.zoomDragging) {
#ifdef _WIN32
                ReleaseCapture();
#endif
                manager.zoomDragging = false;
                manager.ShowZoomToast(true);
            }
        }
    }
    if (button == GLFW_MOUSE_BUTTON_MIDDLE && action == GLFW_PRESS && !manager.InPlayerMode()) {
        manager.fieldOfView = LensCalibration::NavigationFieldOfView(manager.visionProfile,manager.lensAspect);
        if(manager.interiorVehicle)manager.fieldOfView=75;
        manager.ShowZoomToast(true);
    }
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        if ((!manager.showBlackHole && !manager.inStarSystem) || manager.mouseCaptured)
            return;
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        manager.SelectAtScreen(x,y);
    }
}

bool WindowManager::HasSelection() const {
    if(navigationSelectionValid)return true;
    if(pendingSystemTarget==0)return selectedTarget>=0;
    return !inStarSystem || pendingSystemTarget!=activeSystemTarget || starSystem.HasSelection();
}

void WindowManager::ClearSelection(){
    navigationSelectionValid=false;
    followSelected=followSelectedRotation=false;
    // Reset a preview of another system without changing the camera or the
    // surface anchor. The browser should still list the current system.
    if(pendingSystemTarget!=(inStarSystem?activeSystemTarget:0))PrepareCurrentBrowser();
    if(inStarSystem)starSystem.ClearSelection();
    selectedTarget=-1;
    scenePanel.ClearSelection();
    sceneCacheValid=false;
}

void WindowManager::SelectAtScreen(double x,double y) {
    auto& manager=*this;
        int width, height;
        glfwGetWindowSize(window, &width, &height);
        width-=manager.scenePanel.Width();
        if (width <= 0 || height <= 0)
            return;
        if (x<0 || y<0 || x>=width || y>=height) return;
        navigationSelectionValid=false;
        sceneCacheValid=false;
        const auto projection = glm::perspective(glm::radians(manager.fieldOfView),
            static_cast<float>(width) / height, 0.01f, 2000.0f);
        const auto view = glm::lookAt(glm::vec3(0), cameraFront, cameraUp);
        const auto screen = CameraOptics::MapScreen(manager.visionProfile,
            glm::vec2(2.0f * static_cast<float>(x) / width - 1.0f, 1.0f - 2.0f * static_cast<float>(y) / height),
            static_cast<float>(width) / height, manager.fieldOfView);
        const auto point = glm::inverse(projection * view) * glm::vec4(screen, 1.0f, 1.0f);
        const auto direction = glm::normalize(glm::vec3(point));
        const double tolerance=12.0*std::tan(glm::radians(manager.fieldOfView*.5))/height;
        if (manager.inStarSystem) {
            if(manager.starSystem.Pick(direction,manager.simulationTime,tolerance)){
                if(pendingSystemTarget!=activeSystemTarget)PrepareCurrentBrowser();
            }else{
                const int star=manager.blackHole.PickCatalogueStar(manager.systemOriginAu+manager.starSystem.camera,
                    direction,tolerance*.5,manager.activeSystemTarget);
                if(star>=10 || star==-2)manager.SelectCatalogue(star);
                else ClearSelection();
            }
        }
        else {
            const int pick=blackHole.PickTarget(cameraPos,direction,simulationTime,tolerance*.5);
            if(pick<0)ClearSelection();
            else if((pick>=10 && pick!=12) || (pick>=4 && pick<=8))SelectCatalogue(pick);
            else{
                if(pendingSystemTarget!=0)PrepareCurrentBrowser();
                selectedTarget=pick;
            }
        }
        manager.RefreshPanel();
        manager.UpdateTitle();
}

void WindowManager::MouseCallback(GLFWwindow* window, double xpos, double ypos) {
    auto& manager = *static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if (!isFocused)
        return;
    if(manager.catalogue.open){manager.CatalogueMouse(xpos,ypos,false);firstMouse=true;return;}
    if(manager.shipNameEditor.Open()){firstMouse=true;return;}
    if(manager.propImport.model)return;
    if(manager.spawnMenu.open){manager.SpawnMouse(-1,0,xpos,ypos);return;}
    if(manager.InteractionView()){
        if(manager.pilot.Active() && (!manager.cabin.walking || manager.cabin.helmSeated)){
            int w,h;
            glfwGetWindowSize(window,&w,&h);
            const glm::vec2 size(std::max(1,w-manager.scenePanel.Width()),std::max(1,h));
            const bool look=glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_RIGHT)==GLFW_PRESS ||
                glfwGetKey(window,GLFW_KEY_LEFT_ALT)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_ALT)==GLFW_PRESS;
            const bool drag=manager.heldGrip!=ShipAction::None || manager.helmMap.dragging;
            manager.helmAim.Move(manager.shipCursor,glm::vec2(xpos-lastX,ypos-lastY),size,
                                 ExplorerInteraction::PanelFov(size.x/size.y),look,drag);
            if(!manager.mouseCaptured)manager.shipCursor=glm::vec2(xpos,ypos);
            manager.sceneCacheValid=false;
        }else if(manager.mouseCaptured){
            int w,h;
            glfwGetWindowSize(window,&w,&h);
            manager.shipCursor=glm::clamp(manager.shipCursor+glm::vec2(xpos-lastX,ypos-lastY),
                glm::vec2(0),glm::vec2(std::max(1,w-manager.scenePanel.Width()),std::max(1,h)));
        }else manager.shipCursor=glm::vec2(xpos,ypos);
        if(xpos!=lastX || ypos!=lastY){
            manager.interactionChoice.moved=true;
            const auto hover=[&](auto& panel){
                if(!panel.open)return;
                const int row=panel.Hit(manager.shipCursor);
                if(row>=0)panel.selected=row;
            };
            hover(manager.companionPanel);
            hover(manager.socialPanel);
        }
        if(manager.heldGrip!=ShipAction::None){
            int w,h;
            glfwGetWindowSize(window,&w,&h);
            manager.gripInput=ExplorerInteraction::GripInput(manager.shipCursor-manager.gripStart,float(h));
        }
        lastX=xpos;
        lastY=ypos;
        return;
    }
    if (manager.zoomDragging) {
        if (firstMouse) {
            lastX = xpos;
            lastY = ypos;
            firstMouse = false;
            return;
        }
        const float delta = static_cast<float>(lastY - ypos);
        lastX = xpos;
        lastY = ypos;
        const bool telescope=LensCalibration::IsSpaceTelescope(manager.visionProfile) && !manager.interiorVehicle;
        const float base=LensCalibration::NavigationFieldOfView(manager.visionProfile,manager.lensAspect);
        const float next=telescope
            ? glm::degrees(2.f*std::atan(std::tan(glm::radians(manager.fieldOfView*.5f))*std::exp2(-delta*.012f)))
            : manager.fieldOfView-delta*.1f;
        const float minimum=telescope?CameraOptics::FieldOfView(manager.visionProfile,manager.lensAspect)
            :CameraZoom::MinimumFieldOfView(manager.interiorVehicle?75:base);
        manager.fieldOfView = glm::clamp(next,minimum,90.f);
        manager.ShowZoomToast();
        return;
    }
    if (!manager.mouseCaptured)
        return;
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = static_cast<float>(xpos - lastX);
    float yoffset = static_cast<float>(lastY - ypos);
    lastX = xpos;
    lastY = ypos;

    const float sensitivity = 0.1f * std::tan(glm::radians(manager.fieldOfView * 0.5f))
        / std::tan(glm::radians(22.5f)) / manager.astronaut.pickupView.Magnification();
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    if(manager.GunnerView()){
        auto& angles=manager.turretAngles;
        angles.x=std::remainder(angles.x-glm::radians(xoffset),glm::two_pi<float>());
        angles.y=glm::clamp(angles.y+glm::radians(yoffset),-.051f,glm::radians(82.f));
        manager.sceneCacheValid=false;
        return;
    }
    if(manager.CabinEva() || manager.StationEva() || (manager.suitFlight && (manager.fallingSuit.CanManeuver() ||
       (manager.eva.active && manager.eva.Drifting() && !manager.astronaut.Ragdoll())))){
        auto& aim=manager.evaTurn.aim;
        aim+=glm::radians(glm::vec2(-xoffset,yoffset));
        aim/=std::max(1.f,glm::length(aim)/3.14f);
        return;
    }
    if(manager.pilotLooking){
        auto& look=manager.pilotLook;
        look.x=std::remainder(look.x-glm::radians(xoffset),glm::radians(360.f));
        look.y=glm::clamp(look.y+glm::radians(yoffset),glm::radians(-80.f),glm::radians(95.f));
        manager.sceneCacheValid=false;
        return;
    }
    if(manager.pilot.Active() && !manager.cabin.walking){
        if(manager.flight.Piloted())return; // Do not accumulate steering for touchdown.
        if((!manager.dock.Active() || manager.dock.ManualApproach() || manager.DockControlWhole()) &&
           manager.shipPowered && !manager.pilot.grounded){
            auto& steering=manager.pilot.steering;
            steering+=glm::dvec2(glm::radians(-xoffset),glm::radians(yoffset));
            steering/=std::max(1.,glm::length(steering)/.65);
        }
        return;
    }
    // Take over at the current interpolated heading, without interrupting
    // the suit animation or scaling the input by the remaining sit time.
    auto& cabin=manager.cabin;
    if(manager.pilot.Active() && cabin.seatTime>0 && !cabin.manualSeatLook &&
       (xoffset!=0 || yoffset!=0)){
        auto eye=cabin.Eye();
        auto look=glm::transpose(manager.shipAxes)*cameraFront;
        cabin.BlendSeat(eye,look);
        cameraFront=manager.shipAxes*look;
        cabin.manualSeatLook=true;
    }
    // The falling observer owns position and velocity. Mouse look owns the view throughout the fall.
    CameraMotion::Look(cameraFront,cameraUp,glm::radians(-xoffset),glm::radians(yoffset),
        manager.interiorVehicle || manager.eva.active || manager.fallingSuit.Active() || (manager.pilot.Active() && (!manager.pilot.inertial || manager.cabin.walking || manager.pilot.grounded))
        || manager.landed || (manager.inStarSystem && manager.starSystem.IsLanded()));
}

void WindowManager::WindowFocusCallback(GLFWwindow* window, int focused) {
    isFocused = focused;
    auto& manager = *static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if(!focused)manager.engineMenu.bindings.Release();
    if(!focused){manager.cameraLift={};manager.pilotLook={};manager.evaTurn={};manager.CancelPlacement();manager.CloseSpawnMenu();}
    manager.EndShipFocus();
    manager.inventoryHud.pressed=-1;
    manager.modPanel.pressed=GearPanel::none;
    manager.propImport.pressed=PropPanel::none;
    manager.inventoryHud.restoreMouse=false;
    manager.leaveSeatStart=-1;
    if (manager.zoomDragging) {
#ifdef _WIN32
        ReleaseCapture();
#endif
    }
    manager.zoomDragging = false;
    manager.SetMouseCaptured(false);
}

#include "PropImport.inl"

void WindowManager::ProcessCamera(GLFWwindow* window, const float& deltaTime) {
    if (!isFocused)
        return;
    auto& manager = *static_cast<WindowManager*>(glfwGetWindowUserPointer(window));
    if(manager.EditingText() || manager.engineMenu.Open()){
        if(manager.astronaut.active)manager.MoveAstronaut({},false,deltaTime);
        return;
    }
    double speed = manager.cameraSpeed * deltaTime;
    const int lift=manager.FreeSpaceCamera()?manager.cameraLift.Axis(glfwGetTime()):0;
    const bool grounded=manager.landed || (manager.inStarSystem && manager.starSystem.IsLanded())
        || (manager.InTesseractRoom() && manager.interiorLanding);
    if (!grounded && !manager.interiorVehicle && !manager.blackHoleJourney.atLimit) {
        const float bank=(manager.engineMenu.bindings.Get(window,GLFW_KEY_E)==GLFW_PRESS?1.0f:0.0f)
            -(manager.engineMenu.bindings.Get(window,GLFW_KEY_Q)==GLFW_PRESS?1.0f:0.0f);
        if(bank!=0)CameraMotion::Roll(cameraFront,cameraUp,glm::radians(60.0f)*bank*deltaTime);
    }
    if(!manager.inStarSystem && manager.showBlackHole && manager.blackHoleJourney.inside){
        const auto pressed=[&](int key){return manager.engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.0:0.0;};
        const glm::dvec3 input(pressed(GLFW_KEY_D)-pressed(GLFW_KEY_A),glm::clamp(lift+pressed(GLFW_KEY_R)-pressed(GLFW_KEY_F),-1.,1.),
            pressed(GLFW_KEY_W)-pressed(GLFW_KEY_S));
        manager.MoveThroughInterior(input,deltaTime,pressed(GLFW_KEY_LEFT_SHIFT)>0 || pressed(GLFW_KEY_RIGHT_SHIFT)>0);
        return;
    }
    if(manager.blackHoleJourney.atLimit)return;
    if(manager.interiorVehicle)return; // Seated look-around keeps the cockpit's up axis.
    if(manager.astronaut.active && grounded){
        const auto held=[&](int key){return manager.engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.f:0.f;};
        manager.MoveAstronaut({held(GLFW_KEY_D)-held(GLFW_KEY_A),-float(manager.SuitLift(true)),
            held(GLFW_KEY_W)-held(GLFW_KEY_S)},!manager.astronaut.pickupView.Raised() &&
            (held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT)),deltaTime);
        return;
    }
    if (manager.inStarSystem) {
        if(!manager.observerGravity)manager.starSystem.Move(window,deltaTime,cameraFront,cameraUp,lift,&manager.engineMenu.bindings);
        return;
    }
    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));

    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
        speed *= 5.0f;

    glm::dvec3 displacement(0);
    // During a free fall gravity owns the trajectory; the mouse still aims the view.
    if (!manager.observerGravity) {
        if (manager.engineMenu.bindings.Get(window,GLFW_KEY_W) == GLFW_PRESS)
            displacement += speed * glm::dvec3(cameraFront);
        if (manager.engineMenu.bindings.Get(window,GLFW_KEY_S) == GLFW_PRESS)
            displacement -= speed * glm::dvec3(cameraFront);
        if (manager.engineMenu.bindings.Get(window,GLFW_KEY_A) == GLFW_PRESS)
            displacement -= glm::dvec3(right) * speed;
        if (manager.engineMenu.bindings.Get(window,GLFW_KEY_D) == GLFW_PRESS)
            displacement += glm::dvec3(right) * speed;
        const bool modifiers=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS
            || glfwGetKey(window,GLFW_KEY_RIGHT_SHIFT)==GLFW_PRESS
            || glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS
            || glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS;
        if(!manager.landed){
            const int alias=modifiers?0:(manager.engineMenu.bindings.Get(window,GLFW_KEY_R)==GLFW_PRESS)-(manager.engineMenu.bindings.Get(window,GLFW_KEY_F)==GLFW_PRESS);
            displacement+=glm::dvec3(cameraUp)*(speed*glm::clamp(lift+alias,-1,1));
        }
    }

    if (manager.landed) {
        const bool modifiers=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_SHIFT)==GLFW_PRESS
            || glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS;
        double descentAu=!modifiers && !manager.observerGravity?speed*
            ((manager.engineMenu.bindings.Get(window,GLFW_KEY_F)==GLFW_PRESS)-(manager.engineMenu.bindings.Get(window,GLFW_KEY_R)==GLFW_PRESS)):0;
        const glm::dvec3 radial(cameraUp);
        displacement-=radial*glm::dot(radial,displacement);
        const double distance=std::hypot(glm::length(displacement),descentAu);
        const double swimLimit=FlightUnits::swimSpeedAu*deltaTime;
        if(distance>swimLimit && manager.DepthBelowWater()>0){
            displacement*=swimLimit/distance;
            descentAu*=swimLimit/distance;
        }
        manager.MoveOnPlanetSurface(displacement,descentAu*Astronomy::metresPerAu);
        return;
    }
    // Endurance's hull constrains EVA. Freecam can inspect it from either side.
    cameraPos+=displacement;
    if (manager.showBlackHole) {
        const int planet = BlackHole::NearestPlanet(cameraPos, manager.simulationTime);
        const auto planetCenter = BlackHole::PlanetPosition(manager.simulationTime, planet);
        const auto offset = cameraPos - planetCenter;
        const double distance = glm::length(offset);
        const auto radial = distance > 1e-14 ? offset / distance : glm::dvec3(0, 0, 1);
        const double surface = manager.blackHole.PlanetSurfaceRadius(glm::vec3(radial), manager.simulationTime, planet) + Astronomy::observerClearanceAu;
        if (distance < surface)
            cameraPos = planetCenter + radial * surface;
        const float minimumRadius = BlackHole::HorizonRadius() * 0.005f;
        if (glm::length(cameraPos) < minimumRadius)
            cameraPos = glm::normalize(cameraPos + glm::dvec3(0,0,1e-12)) * static_cast<double>(minimumRadius);
    }


}

unsigned int WindowManager::shaderProgram = 0, WindowManager::flatShader = 0, WindowManager::phongShader = 0;
unsigned int WindowManager::VAO, WindowManager::VBO, WindowManager::EBO;
float WindowManager::verticeDistance = 3.0f;

const char* phongVertextSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 FragPos;
out vec3 Normal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const std::string modelFragmentSrc = std::string("#version 330 core\n")+SurfaceMaterial::GLSL+R"(
in vec3 FragPos;
in vec3 Normal;

out vec4 FragColor;

uniform vec3 keyLight;
uniform vec3 viewPos;
uniform vec3 objectColor;
uniform vec2 finish;

void main()
{
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 result=pbrDirect(objectColor,finish.x,finish.y,.04,norm,viewDir,keyLight);
    vec3 sky=mix(vec3(.08,.07,.06),vec3(.21,.24,.29),.5+.5*norm.y);
    result+=sky*pbrAmbient(objectColor,finish.x,finish.y,.04,norm,viewDir);
    FragColor = vec4(result, 1.0);
}
)";

const char* flatVertexSrc = R"(
#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)";

const char* flatFragmentSrc = R"(
#version 330 core
out vec4 FragColor;

void main() {
    FragColor = vec4(1.0);
}
)";

float vertices[] = {
    // Back face (0, 0, -1)
    -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
    -0.5f,  0.5f, -0.5f,  0.0f,  0.0f, -1.0f,
    -0.5f, -0.5f, -0.5f,  0.0f,  0.0f, -1.0f,

    // Front face (0, 0, 1)
    -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
    -0.5f,  0.5f,  0.5f,  0.0f,  0.0f,  1.0f,
    -0.5f, -0.5f,  0.5f,  0.0f,  0.0f,  1.0f,

    // Left face (-1, 0, 0)
    -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f, -0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f, -0.5f,  0.5f, -1.0f,  0.0f,  0.0f,
    -0.5f,  0.5f,  0.5f, -1.0f,  0.0f,  0.0f,

    // Right face (1, 0, 0)
     0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  1.0f,  0.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  1.0f,  0.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  1.0f,  0.0f,  0.0f,

    // Bottom face (0, -1, 0)
    -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
     0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f,  0.5f,  0.0f, -1.0f,  0.0f,
    -0.5f, -0.5f, -0.5f,  0.0f, -1.0f,  0.0f,

    // Top face (0, 1, 0)
    -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
     0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f,  0.5f,  0.0f,  1.0f,  0.0f,
    -0.5f,  0.5f, -0.5f,  0.0f,  1.0f,  0.0f
};


unsigned int createShader(GLenum type, const char* source) {
    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success;
    char infoLog[512];
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        std::cerr << "SHADER CREATE ERROR:\n" << infoLog << std::endl;
    }
    return shader;
}

unsigned int compileShaderProgram(const char* vertexSrc, const char* fragmentSrc) {
    unsigned int vertexShader = createShader(GL_VERTEX_SHADER, vertexSrc);
    unsigned int fragmentShader = createShader(GL_FRAGMENT_SHADER, fragmentSrc);

    unsigned int program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    int success;
    char infoLog[512];
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(program, 512, NULL, infoLog);
        std::cerr << "SHADER LINK ERROR:\n" << infoLog << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

void WindowManager::InitializeOverlay() {
#ifdef _WIN32
    const char* vertex = R"(
#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aUv;
out vec2 vUv;
uniform vec4 bounds;
void main() {
    vUv = vec2(aUv.x, 1.0 - aUv.y);
    gl_Position = vec4(bounds.xy + aPos * bounds.zw, 0.0, 1.0);
}
)";
    const char* fragment = R"(
#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D overlay;
uniform float opacity;
void main() {
    vec4 texel = texture(overlay, vUv);
    fragColor = vec4(texel.rgb, texel.a * opacity);
}
)";
    overlayProgram = compileShaderProgram(vertex, fragment);
    if (!overlayProgram)
        return;
    const float vertices[] = {
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f, -1.0f, 1.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f, -1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &overlayVao);
    {
        const auto loc=[this](const char* name){return glGetUniformLocation(overlayProgram,name);};
        overlayUniform={
            .bounds=loc("bounds"), .opacity=loc("opacity"), .overlay=loc("overlay"),
        };
    }
    glGenBuffers(1, &overlayVbo);
    glBindVertexArray(overlayVao);
    glBindBuffer(GL_ARRAY_BUFFER, overlayVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
#ifdef RENDER_ENGINE_DX12
    // The first surface interaction can also be the first status overlay.
    NativeDX12::PrepareOverlay(overlayProgram);
#endif
    glBindVertexArray(0);
    glGenTextures(1, &overlayTexture);
    glBindTexture(GL_TEXTURE_2D, overlayTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
#endif
}

void WindowManager::ReleaseOverlay() {
    performanceGraph.Release();
    if(socialPrompt.texture)glDeleteTextures(1,&socialPrompt.texture);
    socialPrompt={};
    if(cardPrompt.texture)glDeleteTextures(1,&cardPrompt.texture);
    cardPrompt={};
    if(propulsionPrompt.texture)glDeleteTextures(1,&propulsionPrompt.texture);
    propulsionPrompt={};
    if(dockNotice.panel.texture)glDeleteTextures(1,&dockNotice.panel.texture);
    dockNotice={};
    if(companionPrompt.texture)glDeleteTextures(1,&companionPrompt.texture);
    companionPrompt={};
    for(auto& texture:hybridLayers)if(texture){glDeleteTextures(1,&texture);texture=0;}
    glDeleteTextures(4,medicalTextures);
    for(auto& texture:medicalTextures)texture=0;
    medicalCaption.clear();
    hybridLabel=0;
    for(auto& prompt:shipPrompts){
        if(prompt.texture)glDeleteTextures(1,&prompt.texture);
        prompt={};
    }
    for(auto& tag:shipTags){
        if(tag.texture)glDeleteTextures(1,&tag.texture);
        tag={};
    }
    for(auto* id:{&markerDiamond,&markerStem})if(*id){glDeleteTextures(1,id);*id=0;}
    if(shipPointer){glDeleteTextures(1,&shipPointer);shipPointer=0;}
    for(auto& id:fighterView.reticle)if(id){glDeleteTextures(1,&id);id=0;}
    if(glass.atlas)glDeleteTextures(1,&glass.atlas);
    glass={};
    if(chatHud.texture){glDeleteTextures(1,&chatHud.texture);chatHud={};}
    if(inventoryHud.texture)glDeleteTextures(1,&inventoryHud.texture);
    for(auto& sheet:book.cache)glDeleteTextures(2,sheet.texture);
    if(book.legend)glDeleteTextures(1,&book.legend);
    if(book.plate)glDeleteTextures(1,&book.plate);
    if(book.index.texture)glDeleteTextures(1,&book.index.texture);
    if(book.white)glDeleteTextures(1,&book.white);
    if(panels.program)glDeleteProgram(panels.program);
    if(panels.vao)glDeleteVertexArrays(1,&panels.vao);
    if(panels.vbo)glDeleteBuffers(1,&panels.vbo);
    panels={};
    book={};
    inventoryHud={};
    if(modPanel.texture)glDeleteTextures(1,&modPanel.texture);
    modPanel={};
    if(propImport.texture)glDeleteTextures(1,&propImport.texture);
    propImport.texture=0;
    if(spawnHud.texture)glDeleteTextures(1,&spawnHud.texture);
    spawnHud={};
    if (overlayProgram) { glDeleteProgram(overlayProgram); overlayProgram = 0; }
    if (overlayVao) { glDeleteVertexArrays(1, &overlayVao); overlayVao = 0; }
    if (overlayVbo) { glDeleteBuffers(1, &overlayVbo); overlayVbo = 0; }
    if (overlayTexture) { glDeleteTextures(1, &overlayTexture); overlayTexture = 0; }
    if(rockTexture){glDeleteTextures(1,&rockTexture);rockTexture=0;}
    rockKind=-1;
    overlayWidth = overlayHeight = 0;
}

void WindowManager::ShowSpeedToast(double speed, bool starSystem) {
    if(InTesseractRoom())ShowStatusToast(std::string(interiorLanding?"Walk speed ":"Flight speed ")
        +FlightUnits::Label(TesseractSpeed()/Astronomy::metresPerAu),false);
    else ShowStatusToast("Flight speed "+FlightUnits::Label(speed,starSystem || showBlackHole),false);
}

void WindowManager::ShowStatusToast(const std::string& text,bool compact){
    const double now=glfwGetTime();
    // A running speed/zoom readout updates in place, without restarting
    // the entrance on each wheel tick.
    if(now>=speedToastUntil)toastEntered=now;
    speedToastUntil = now + (compact?1.4:1.0);
#ifdef _WIN32
    if (!overlayProgram || !overlayTexture)
        return;
    int dpi = 96;
    if (window)
        dpi = static_cast<int>(GetDpiForWindow(glfwGetWin32Window(window)));
    int width = 0, height = 0;
    std::vector<unsigned char> pixels;
    const bool shortcut=text.find("Alt+")!=std::string::npos || text.find("Hold ")!=std::string::npos;
    if (!BuildToastTexture(shortcut?engineMenu.bindings.Prompts(text):text, dpi, width, height, pixels,compact?15:18))
        return;
    glBindTexture(GL_TEXTURE_2D, overlayTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    overlayWidth = width;
    overlayHeight = height;
#else
    (void)text;
    (void)compact;
#endif
}

void WindowManager::ShowZoomToast(bool force){
    const double now=glfwGetTime();
    if(!force && now<nextZoomToast)return;
    nextZoomToast=now+.1;
    SyncCameraMagnitude();
    const double magnification=CameraMagnification();
    std::ostringstream message;
    message<<"Zoom "<<std::fixed<<std::setprecision(2)<<magnification<<"x  |  ";
    if(fieldOfView<1.f)message<<std::setprecision(1)<<fieldOfView*3600.f<<" arcsec";
    else message<<std::setprecision(1)<<fieldOfView<<" deg";
    message<<"  |  Mag "<<std::setprecision(2)<<EffectiveMagnitudeLimit();
    ShowStatusToast(message.str());
    speedToastUntil=now+1.0;
}

#include "GearMenu.inl"

void WindowManager::SetInventoryOpen(bool open){
    if(!open)modPanel.model=-1;
    if(open==inventoryOpen)return;
    inventoryOpen=open;
    inventoryHud.pressed=-1;
    if(open){
        appearance.equippedBody=unsigned(astronaut.style);
        const auto body=appearance.equippedBody==unsigned(AstronautMesh::Style::Boy)?0u:std::min(1u,appearance.equippedBody);
        appearance.saved=appearance.draft={baseLook,body,astronaut.Haircut(body)};
        appearance.Select(Appearance::Inventory);
        appearance.angle=-.18f;
        inventoryHud.restoreMouse=mouseCaptured;
        if(mouseCaptured)SetMouseCaptured(false);
    }else{
        appearance.preview={};vitalHud={};
        if(inventoryHud.restoreMouse && isFocused)SetMouseCaptured(true);
    }
}

void WindowManager::ApplyAppearance(){
    auto& e=appearance;
    if(!e.draft.Valid())return;
    const bool bodyChanged=unsigned(astronaut.style)!=e.draft.body;
    astronaut.style=AstronautMesh::Style(e.draft.body);
    baseLook=e.draft.look;
    FitAppearance();
    if(bodyChanged)SyncSuitEquipment();
    const bool saved=ApplyHaircut(e.draft.body,e.draft.hair);
    e.equippedBody=e.draft.body;
    sceneCacheValid=false;
    e.saved=e.draft;
    e.notice=saved?L"Appearance applied":L"Applied for this session only";
    e.dirty=true;
}

void WindowManager::AppearanceAction(int hit,float x){
    namespace A=AppearancePanel;
    auto& e=appearance;
    e.dirty=true;
    if(hit>=0 && hit<=Appearance::Movement)e.Select(Appearance::Page(hit));
    else if(hit>=A::activity && hit<A::activity+5)e.activity=Appearance::Activity(hit-A::activity);
    else if(hit==A::pauseMotion)e.playing=!e.playing;
    else if(hit>=A::ensemble && hit<A::ensemble+int(std::size(Appearance::collection))){
        Appearance::collection[hit-A::ensemble].Wear(e.draft.look);
        e.notice.clear();
    }
    else if(hit==A::rotate){e.drag=hit;e.dragX=x;e.startAngle=e.angle;}
    else if(hit==A::zoom)e.face=!e.face;
    else if(hit==A::close)SetInventoryOpen(false);
    else if(hit==A::apply)ApplyAppearance();
    else if(hit==A::reset){e.draft=e.saved;e.notice=L"Reverted to equipped look";}
    else if(hit==A::prevSlot || hit==A::nextSlot){
        e.slot=1+(e.slot-1+(hit==A::nextSlot?1:Appearance::slots-1))%Appearance::slots;
        e.notice.clear();
    }else if(hit==A::save){
        e.notice=saveAppearance && Appearance::Save(Appearance::PresetPath(e.slot),e.draft)?
            L"Saved to Smoonthy / Appearances":L"Unable to save XML";
    }else if(hit==A::load){
        const bool loaded=saveAppearance && Appearance::Load(Appearance::PresetPath(e.slot),e.draft);
        if(loaded && e.page==Appearance::Inventory)e.Select(Appearance::Body);
        e.notice=loaded?L"Look loaded    Apply to wear":L"Empty slot or invalid XML";
    }else if(hit>=A::slider){
        e.drag=hit;e.Change(hit-A::slider,A::Slide(x));
    }else if(hit>=A::previous){
        const int id=hit%A::previous;
        const int count=A::Maximum(id)+1;
        const int value=e.Value(id);
        e.Change(id,value<0?(hit>=A::next?0:count-1):(value+count+(hit>=A::next?1:-1))%count);
    }
}

void WindowManager::InventoryMouse(int button,int action){
    if(button==GLFW_MOUSE_BUTTON_RIGHT && action==GLFW_PRESS){
        if(inventoryHud.pressed>=0)inventoryHud.pressed=-1;
        else SetInventoryOpen(false);
        return;
    }
    if(button!=GLFW_MOUSE_BUTTON_LEFT)return;
    int w,h;
    double x,y;
    glfwGetWindowSize(window,&w,&h);
    glfwGetCursorPos(window,&x,&y);
    const AppearancePanel::Layout layout(w-scenePanel.Width(),h,GetDpiForWindow(glfwGetWin32Window(window)));
    const auto point=layout.Local(x,y);
    if(vitalHud.open){
        if(action==GLFW_PRESS){
            namespace H=HealthPanel;
            H::View v{};v.selected=vitalHud.selected;v.back=vitalHud.back;
            const int key=H::Hit(v,point,astronaut.style==AstronautMesh::Style::Woman);
            if(H::Click(v,key)){SetInventoryOpen(false);return;}
            vitalHud.selected=v.selected;vitalHud.back=v.back;vitalHud.refresh=0;
        }
        return;
    }
    if(action==GLFW_RELEASE && appearance.drag>=0){
        if(appearance.drag>=AppearancePanel::slider)
            appearance.Change(appearance.drag-AppearancePanel::slider,AppearancePanel::Slide(point.X));
        appearance.drag=-1;appearance.dirty=true;return;
    }
    const auto control=AppearancePanel::Hit(appearance,point);
    if(action==GLFW_PRESS && control>=0){
        inventoryHud.pressed=-1;
        AppearanceAction(control,point.X);return;
    }
    if(appearance.page!=Appearance::Inventory || !CanHandleEquipment())return;
    const auto panel=layout.Bag();
    const auto& item=surfaceVehicles[cargoSlot];
    int hit=panel.Hit(x,y,item.held?item.model:-1);
    if(hit==SuitPanel::outside && point.X>=0 && point.Y>=0 &&
       point.X<AppearancePanel::width && point.Y<AppearancePanel::height)hit=SuitPanel::none;
    if(action==GLFW_PRESS){inventoryHud.pressed=hit;return;}
    InventoryRelease(hit);
}

void WindowManager::InventoryRelease(int hit){
    namespace P=SuitPanel;
    const int from=inventoryHud.pressed;
    inventoryHud.pressed=P::none;
    if(from<0 || !inventoryOpen)return;
    const auto& item=surfaceVehicles[cargoSlot];
    if(from==hit){
        if(hit==P::close)SetInventoryOpen(false);
        else if(hit==P::consume && item.held)
            UseItemControl(PickupMesh::Catalogue(item.model)?ShipAction::ReadCatalogue:ShipAction::ConsumeItem);
        else if(hit==P::hand && item.held && SharedProp::IsId(item.model))UseItemControl(ShipAction::DropItem);
        else if(hit==P::stow || (hit==P::hand && item.held))UseInventory(-1);
        else if(hit==P::interact || hit==P::hand)
            UseItemControl(item.held?ShipAction::DropItem:ShipAction::GrabItem);
        else UseInventory(hit);
        return;
    }
    if(from>=P::interact || (from==P::hand?!item.held:backpack.Item(astronaut.inventory,from)<0))return;
    if(from==P::hand){
        if(hit>=0 && hit<P::interact)UseInventory(hit);
        else if(hit==P::stow)UseInventory(-1);
        else if(hit==P::outside || hit==P::interact)UseItemControl(ShipAction::DropItem);
    }else if(hit==P::hand)UseInventory(from);
    else if(hit==P::outside){
        if(item.held){ShowStatusToast("Clear your hand first");return;}
        UseInventory(from);
        if(item.held)UseItemControl(ShipAction::DropItem);
    }else if(hit>=0 && hit<P::interact){
        if(!CanHandleEquipment() || MarketLocked())return;
        if(!backpack.Move(astronaut.inventory,astronaut.wornMods,from,hit))
            ShowStatusToast("Choose a compatible mount or backpack slot");
    }
}

#include "ShipCatalogue.inl"
#include "FlightGlass.inl"

void WindowManager::DrawInventory(){
    namespace P=SuitPanel;
    int w,h;
    double x,y;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    if(w<1 || h<1)return;
    glfwGetCursorPos(window,&x,&y);
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    namespace A=AppearancePanel;
    const A::Layout panel(w,h,dpi);
    const auto point=panel.Local(x,y);
    auto& e=appearance;
    if(vitalHud.open){
        namespace H=HealthPanel;
        static_assert(H::width==A::width && H::height==A::height);
        auto& hud=inventoryHud;
        H::View v{};v.selected=vitalHud.selected;v.back=vitalHud.back;
        const bool female=astronaut.style==AstronautMesh::Style::Woman;
        v.hot=H::Hit(v,point,female);
        if(v.hot!=vitalHud.hot || glfwGetTime()>=vitalHud.refresh || !hud.texture ||
           hud.width!=panel.w || hud.height!=panel.h){
            std::vector<unsigned char> pixels;
            if(!P::Render(panel.w,panel.h,pixels,[&](auto& g){
                g.ScaleTransform(float(panel.w)/H::width,float(panel.h)/H::height);
                H::Paint(g,v,condition,metabolism,female);
            }))return;
            UploadPanel(hud.texture,panel.w,panel.h,pixels);
            hud.width=panel.w;hud.height=panel.h;
            vitalHud.hot=v.hot;vitalHud.refresh=glfwGetTime()+.25;
        }
        glUniform4f(overlayUniform.bounds,(2.f*panel.x+panel.w)/w-1,
                    1-(2.f*panel.y+panel.h)/h,float(panel.w)/w,float(panel.h)/h);
        glUniform1f(overlayUniform.opacity,1);
        glBindTexture(GL_TEXTURE_2D,hud.texture);
        glDrawArrays(GL_TRIANGLES,0,6);
        return;
    }
    if(e.drag==A::rotate){
        const float angle=e.startAngle+(point.X-e.dragX)*.012f;
        if(e.angle!=angle){e.angle=angle;e.dirty=true;}
    }else if(e.drag>=A::slider){
        const int id=e.drag-A::slider,value=A::Slide(point.X);
        if(value!=e.Value(id))e.Change(id,value);
    }
    const int control=A::Hit(e,point);
    if(control!=e.hot){e.hot=control;e.dirty=true;}
    auto& hud=inventoryHud;
    const auto& item=surfaceVehicles[cargoSlot];
    P::Items items;
    for(int i=0;i<P::interact;++i)items[i]=backpack.Item(astronaut.inventory,i);
    items[P::hand]=item.held?item.model:-1;
    const int hot=e.page==Appearance::Inventory?panel.Bag().Hit(x,y,items[P::hand]):P::none;
    const int drag=hud.pressed>=0 && hud.pressed<P::interact && items[hud.pressed]>=0 &&
        hud.pressed!=hot?hud.pressed:P::none;
    const double clock=glfwGetTime();
    if(e.page==Appearance::Movement && e.playing && clock-e.preview.lastFrame>=.05)e.dirty=true;
    const bool bag=e.page==Appearance::Inventory;
    const auto wallet=bag?CurrentWallet():Economy::Wallet{};
    const bool balanceChanged=bag && (hud.wallet.credits!=wallet.credits || hud.wallet.tokens!=wallet.tokens);
    if(e.dirty || !hud.texture || hud.width!=panel.w || hud.height!=panel.h || hud.items!=items ||
       hud.hover!=hot || hud.drag!=drag || balanceChanged){
        CrewPortrait::Refresh(e,astronaut.outfit,astronaut.visorRaised,clock,astronaut.skinScattering);
        std::vector<unsigned char> pixels;
        if(!P::Render(panel.w,panel.h,pixels,[&](auto& g){
            g.ScaleTransform(float(panel.w)/A::width,float(panel.h)/A::height);
            A::Paint(g,e,items,hot,drag,wallet);
        }))return;
        e.dirty=false;
        UploadPanel(hud.texture,panel.w,panel.h,pixels);
        hud.width=panel.w;hud.height=panel.h;hud.items=items;hud.hover=hot;hud.drag=drag;
        if(bag)hud.wallet=wallet;
    }
    auto draw=[&](unsigned texture,int left,int top,int width,int height){
        glUniform4f(overlayUniform.bounds,(2.f*left+width)/w-1,
                    1-(2.f*top+height)/h,float(width)/w,float(height)/h);
        glUniform1f(overlayUniform.opacity,1);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
    draw(hud.texture,panel.x,panel.y,panel.w,panel.h);
    if(drag<0)return;
    // The floating label moves independently of the cached panel texture.
    auto& tag=shipPrompts.back();
    const std::string label=std::string(hot==P::outside?"Drop   ":"")+Fleet::Get(items[drag]).label;
    if(tag.label!=label || tag.dpi!=dpi){
        std::vector<unsigned char> pixels;
        if(!BuildToastTexture(label,dpi,tag.width,tag.height,pixels,15))return;
        UploadPanel(tag.texture,tag.width,tag.height,pixels);
        tag.dpi=dpi;tag.label=label;
    }
    draw(tag.texture,std::clamp(int(x)+14,0,std::max(0,w-tag.width)),
         std::clamp(int(y)+14,0,std::max(0,h-tag.height)),tag.width,tag.height);
}

#include "SpawnMenu.inl"

bool WindowManager::DrawChat(int availableW,int availableH){
    auto& hud=chatHud;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const unsigned revision=session.ChatRevision();
    const auto name=session.PlayerName(session.Self());
    if(hud.texture && hud.revision==revision && hud.typing==typingChat && hud.party==partyDraft && hud.draft==chatDraft &&
       hud.name==name && hud.dpi==dpi && hud.viewportW==availableW && hud.viewportH==availableH)return true;
    std::vector<unsigned char> pixels;
    int width=0,height=0;
    static const std::vector<std::string> localHelp{weatherUsage,auroraUsage};
    const bool local=!session.Active();
    if(!ChatPanel::Render(local?localHelp:session.ChatHistory(),chatDraft,typingChat,partyDraft,name,
                          availableW,availableH,dpi,width,height,pixels,local))return false;
    UploadPanel(hud.texture,width,height,pixels);
    hud.width=width;hud.height=height;hud.dpi=dpi;
    hud.viewportW=availableW;hud.viewportH=availableH;
    hud.draft=chatDraft;hud.typing=typingChat;hud.party=partyDraft;hud.name=name;hud.revision=revision;
    return true;
}

#include "FlightNavigation.inl"
#include "HelmMap.inl"
#include "CompanionPanel.inl"
#include "PlayerSocialPanel.inl"
#include "DockNotice.inl"
#include "LoungePanel.inl"
#include "StationPanel.inl"

bool WindowManager::ShipNameEditorValid()const{
    return CanRenameShip() && ShipOwner()==shipNameEditor.ship && cabin.walking==shipNameEditor.walking &&
           session.ShipGeneration(shipNameEditor.ship)==shipNameEditor.generation;
}

// Keep networking and the ship simulation running while typing.
void WindowManager::DrawShipNameEditor(glm::vec2 viewport){
    using namespace SuitPanel;
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    const float scale=std::min({InteractionList::Scale(viewport,dpi),.94f*viewport.x/540.f,.85f*viewport.y/170.f});
    const int w=std::max(1,int(540*scale)),h=std::max(1,int(170*scale));
    const auto& draft=shipNameEditor.draft;
    const auto key="rename/"+draft;
    auto& tag=shipPrompts.back();
    if(!tag.texture || tag.width!=w || tag.height!=h || tag.label!=key){
        std::vector<unsigned char> pixels;
        if(!Render(w,h,pixels,[&](Graphics& g){
            g.ScaleTransform(w/540.f,h/170.f);
            Box(g,{1,1,538,168},12,Color(244,5,20,32),Color(87,149,164));
            Text(g,L"RENAME SHIP",24,31,260,20,cyan);
            Text(g,std::to_wstring(draft.size())+L" / "+std::to_wstring(Multiplayer::MaxShipNameBytes)+
                L" bytes",308,31,208,16,sub,StringAlignmentFar);
            Box(g,{22,57,496,54},7,Color(13,38,53),cyan);
            Text(g,draft.empty()?L"Default ship name":ChatPanel::Wide(draft)+L"\u2502",38,83,464,23,draft.empty()?quiet:white);
            Text(g,L"Enter   Save",24,139,116,16,cyan);
            Text(g,L"Delete   Clear to reset",142,139,246,16,sub,StringAlignmentCenter);
            Text(g,L"Esc   Cancel",390,139,126,16,white,StringAlignmentFar);
        }))return;
        UploadPanel(tag.texture,w,h,pixels);
        tag.label=key;tag.width=w;tag.height=h;tag.dpi=dpi;
    }
    glUniform4f(overlayUniform.bounds,0.f,0.f,w/viewport.x,h/viewport.y);
    glUniform1f(overlayUniform.opacity,1.f);
    glBindTexture(GL_TEXTURE_2D,tag.texture);
    glDrawArrays(GL_TRIANGLES,0,6);
}

WindowManager::ShipAction WindowManager::ShipControls(bool draw,bool quick){
    int w,h;
    glfwGetWindowSize(window,&w,&h);
    w-=scenePanel.Width();
    const bool helping=rescue.target<Multiplayer::MaxPlayers;
    const bool vehicle=vehicleFocus.model>=0;
    const bool scanning=reader.focus<Multiplayer::MaxShips;
    if(w<1 || h<1)return ShipAction::None;
    const glm::vec2 size(w,h);
    if(!passengerPanelDeck && !quick && !scanning && !vehicle && !itemFocus && !helping && !surfacePad.focused){
        unsigned source=0;
        if(const int index=NearbyGame(&source);index>=0)return GameControls(index,source,size,draw);
    }
    ExplorerInteraction view;
    const auto nearby=[&](ShipAction action,const char* label,bool enabled=true){
        if(view.count<ExplorerInteraction::maxTargets)
            view.targets[view.count++]={action,size*.5f,label,enabled};
    };
    std::string vehicleLabel;
    if(surfacePad.focused){
        glm::vec2 anchor{};
        if(surfacePad.ship>=Multiplayer::MaxShips)return ShipAction::None;
        if(surfacePad.blastDoor){
            if(!surfacePad.aim.Gate(size,&anchor))return ShipAction::None;
            view.targets[view.count++]={ShipAction::BlastDoor,anchor,ExplorerInteraction::GateLabel(surfacePad.cargoOpen),true};
        }else{
            if(!surfacePad.aim.Test(size,nullptr,&anchor))return ShipAction::None;
            view.Airlock(anchor,surfacePad.open,surfacePad.rampEnabled);
        }
    }else if(scanning){
        view.targets[view.count++]={ShipAction::ScanCard,size*.5f,HasCrewCard()?"Scan keycard":"Keycard required",true};
    }else if(vehicle){
        const auto& model=Fleet::Get(vehicleFocus.model);
        vehicleLabel=std::string(model.kind==Fleet::Kind::Prop?"Push  ":"Drive  ")+model.label;
        view.targets[view.count++]={ShipAction::UseVehicle,size*.5f,vehicleLabel.c_str(),true};
    }else if(helping)RescueMenu(view,size);
    else if(concourse.Inside()){
        const auto p=HubDeck::Flat(fallingSuit.boots.pelvis);
        bool enabled;
        if(const auto label=HubFixtureLabel(&enabled))nearby(ShipAction::StationAccess,label,enabled);
        else if(AtStationAirlock())nearby(ShipAction::StationAccess,"Return to docked ship");
        else if(concourse.GroundFloor() && HubDeck::Port(p)>=0)nearby(ShipAction::StationAccess,"Use docking lift");
        else if(concourse.GroundFloor() && HubDeck::Counter(p)>=0)nearby(ShipAction::StationAccess,"Open counter");
    }
    else if(AtStationConsole()){
        if(stationMode==StationMode::Walking)
            view.targets[view.count++]={ShipAction::FlightControl,size*.5f,"Flight control",!stationCabin.downed};
        view.targets[view.count++]={ShipAction::Gravity,size*.5f,
            stationCabin.gravity?"Disable gravity":"Enable gravity",true};
        if(AtStationHelm())view.targets[view.count++]={ShipAction::Markers,size*.5f,
            ExplorerInteraction::MarkerLabel(showShipMarkers),true};
    }else if(eva.active || stationMode==StationMode::Walking){
        if(eva.active && eva.AtHatch())nearby(ShipAction::EnduranceHatch,"Enter Endurance");
        if(!eva.active && stationCabin.AtHatch())nearby(ShipAction::EnduranceHatch,
            astronaut.Helmeted()?"Exit to EVA deck":"Space suit required for EVA");
    }else if(pilot.Active() && cabin.ring.aboard){
        if(cabin.amenities.Sleeping())nearby(ShipAction::Sleep,"Wake up",cabin.seatTime<=0);
        else if(const int pair=cabin.ring.BunkPair();pair>=0){
            const bool ready=ShipAllowed(ShipOwner()) && !cabin.downed && cabin.seatTime<=0 &&
                !cabin.amenities.Busy() && !RescueBusy() && !surfaceVehicles[cargoSlot].held;
            const bool lower=BunkOccupant(pair)==Multiplayer::MaxPlayers;
            const bool upper=BunkOccupant(pair+1)==Multiplayer::MaxPlayers;
            if(astronaut.Helmeted())nearby(ShipAction::LowerBunk,"Remove space suit to sleep",false);
            else{
                nearby(ShipAction::LowerBunk,lower?"Sleep in lower bunk":"Lower bunk occupied",ready && lower);
                nearby(ShipAction::UpperBunk,upper?"Sleep in upper bunk":"Upper bunk occupied",ready && upper);
            }
        }
        if(cabin.RingLift())nearby(ShipAction::RingLift,"Return to flight deck");
        if(cabin.ring.AtGalley())nearby(ShipAction::RingSnack,"Take a snack",ShipAllowed(ShipOwner()) &&
            !cabin.amenities.Busy() && !RescueBusy() && !surfaceVehicles[cargoSlot].held);
    }else if(pilot.Active() && AtStationAirlock()){
        nearby(ShipAction::StationAccess,"Enter station airlock");
    }else if(pilot.Active() && !itemFocus && !cabin.inPortLift && !passengerPanelDeck){
        // Mouse callbacks run outside RenderFrame's temporary cockpit camera.
        // Project buttons with the exact same hull-space view in both paths.
        const bool helm=!cabin.walking || cabin.helmSeated;
        const float fov=helm?ExplorerInteraction::PanelFov(size.x/size.y):fieldOfView;
        const auto look=helm?helmAim.front:glm::transpose(shipAxes)*cameraFront;
        const auto up=helm?glm::vec3(0,1,0):glm::transpose(shipAxes)*cameraUp;
        const auto scope=DockControlScope();
        // A late approval, refusal or undock may have replaced the controls
        // under the pointer since the last draw. Wait for the new labels.
        if(draw)dockNotice.scope=scope;
        else if(!quick && !cabin.walking && scope!=dockNotice.scope)return ShipAction::None;
        view.Layout(cabin,pilot.grounded,shipPowered,pilot.assist==ExplorerFlight::Assist::Landing,
            pilot.inertial,look,fov,size,holographicSticks,showShipMarkers,
            flightNav.targets.empty() && CanUseFlightNav(),flightNav.targets.empty() && CanRenameShip(),flightSticks,
            up,ShipDocking::AutoEquipped(carrierHull,shipVariant) && !DockEngaged() &&
               !session.Docking(ShipOwner()).token,scope);
        if(!quick && cabin.walking){
            if(!helm && cabin.seatTime<=0 && cabin.liftTime<=0 && !cabin.downed && !cabin.amenities.Busy()){
                if(cabin.passenger>=0)nearby(ShipAction::PassengerSeat,"Stand up");
                else if(cabin.pendingSeat<0){
                    if(carrierHull && !cabin.upper && CargoDeck::NearGate(cabin.Pelvis()))
                        nearby(ShipAction::BlastDoor,ExplorerInteraction::GateLabel(cargoOpen));
                    if(PortLiftAvailable())nearby(ShipAction::PortLift,"Ride docking lift");
                    if(shipVariant==Multiplayer::EnduranceHull && cabin.RingLift())
                        nearby(ShipAction::RingLift,"Ride to the ring");
                    if(const int seat=NearbyChair();seat>=0 && !cabin.CanSitAtHelm())
                        nearby(ShipAction::PassengerSeat,PassengerSeats::Board(seat)?"Sit at the boardroom table":
                            PassengerSeats::Battery(seat)?"Take gunner seat":
                            cabin.ibex?"Sit in survey seat":cabin.kite?"Sit in rescue seat":shipVariant==Multiplayer::VigilHull &&
                            seat==Multiplayer::TurretSeat?"Take dorsal gunner seat":"Sit in passenger seat");
                }
            }
            const auto offer=session.IncomingDock();
            const bool shown=view.AddDockReply(cabin,ShipOwner(),session.Self(),offer);
            // If the menu changed since the last frame, a click on the old
            // row must not operate the hatch or accept a different request.
            if(!draw && dockNotice.door.token!=(shown?offer.token:0u))return ShipAction::None;
            if(draw)dockNotice.door=shown?offer:Multiplayer::DockStatus{};
        }
        // Restrict only the ship's own panel. Rescue, scanning and personal
        // inventory actions must remain available to everyone on the deck.
        if(!ShipAllowed(ShipOwner())){
            const bool panel=!cabin.walking || cabin.helmSeated;
            int keep=0;
            glm::vec2 anchor{};
            for(int i=0;i<view.count;++i){
                auto& t=view.targets[i];
                const bool boardSeat=t.action==ShipAction::PassengerSeat && cabin.grand &&
                    cabin.CruiseLevel()==3 && session.CrewAccess(ShipOwner());
                if(!boardSeat && !ExplorerInteraction::GuestAction(t.action,cabin)){
                    anchor=t.pixel;
                    if(!panel)continue;
                    t.enabled=false;
                }
                view.targets[keep++]=t;
            }
            if(keep<view.count)view.targets[keep++]={ShipAction::None,anchor,"Keycard required",false};
            view.count=keep;
        }
    }
    const bool docking=!surfacePad.focused && pilot.Active() && DockEngaged();
    for(int i=0;i<view.count;++i){
        auto& target=view.targets[i];
        if(target.action==ShipAction::BlastDoor && !surfacePad.focused)
            target.label=ExplorerInteraction::GateLabel(cargoOpen);
        if(target.action==ShipAction::Sleep && !cabin.ring.aboard && !cabin.amenities.Sleeping()){
            static constexpr const char* labels[]={"Bed full","Sleep   1 spot free","Sleep   2 spots free","Sleep   3 spots free"};
            const int free=BedSpots(session,ShipOwner(),cabin).Free();
            target.label=astronaut.Helmeted()?"Remove space suit to sleep":labels[free];
            target.enabled=free>0 && !astronaut.Helmeted();
        }
        if((target.action==ShipAction::FlightControl || target.action==ShipAction::Sit) && pilot.Active()){
            if(pilotPending){target.label="Requesting control";target.enabled=false;}
            else if(!ShipAllowed(ShipOwner())){target.label="Keycard required";target.enabled=false;}
            else if(hullCondition.Broken()){target.label="Ship disabled";target.enabled=false;}
            else if(const auto s=session.ShipById(ShipOwner());s && s->pilot<Multiplayer::MaxPlayers && s->pilot!=session.Self()){
                target.label="Flight control in use";target.enabled=false;
            }
        }
        if(target.action==ShipAction::Land && (pilot.body==WormholeTransit::MouthBody || OrbitalBody(pilot.body))){
            target.label="No surface";target.enabled=false;
        }
        if(target.action==ShipAction::Gear && !pilot.gearUp)target.label="Retract gear";
        if(docking || (target.action==ShipAction::Dock && session.Docking(ShipOwner()).phase==Multiplayer::DockPhase::Requested)){
            if(target.action==ShipAction::Dock){
                const auto link=session.Docking(ShipOwner());
                if(link.phase==Multiplayer::DockPhase::Requested && link.target==ShipOwner()){
                    target.enabled=target.enabled && Multiplayer::ShipPlayer(link.target)==session.Self();
                    target.label=target.enabled?"Accept docking":"Owner approval pending";
                }else target.label=(dock.Active() && !dock.Locked()) || link.phase==Multiplayer::DockPhase::Approved?
                    "Cancel docking":"Undock";
            }
            else if(target.action==ShipAction::Land || target.action==ShipAction::FlightNav ||
                    target.action==ShipAction::Hatch || target.action==ShipAction::Ramp ||
                    target.action==ShipAction::BlastDoor)target.enabled=false;
        }
    }
    if(quick)return cabin.walking?view.Quick(size):ShipAction::None;
    const auto sprite=[&](unsigned texture,glm::vec2 at,glm::vec2 extent,float opacity){
        const auto center=(2.f*at/size-1.f)*glm::vec2(1,-1);
        const auto half=extent/size;
        glUniform4f(overlayUniform.bounds,center.x,center.y,half.x,half.y);
        glUniform1f(overlayUniform.opacity,opacity);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
    const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
    // Cache only the lettering. The same layout moves with the target and
    // defines the selectable rows without a second set of hit rectangles.
    const auto drawList=[&](int slot,const auto& layout,const std::string& key,auto paint){
        auto& tag=shipPrompts[slot];
        const int width=int(layout.size.x),height=int(layout.size.y);
        if(tag.label!=key || tag.width!=width || tag.height!=height || tag.dpi!=dpi){
            std::vector<unsigned char> pixels;
            if(!SuitPanel::Render(width,height,pixels,paint))return;
            UploadPanel(tag.texture,width,height,pixels);
            tag.label=key;tag.width=width;tag.height=height;tag.dpi=dpi;
        }
        sprite(tag.texture,layout.origin+layout.size*.5f,layout.size,1);
    };
    ShipAction hit=ShipAction::None;
    if(passengerPanelDeck){
        if(!PassengerPanelActive())return ShipAction::None;
        const ExplorerInteraction::PassengerTouch panel{size,passengerPanelDeck};
        const auto action=panel.Hit(shipCursor);
        const int destination=ExplorerInteraction::PassengerDestination(action);
        if(!destination || destination==passengerPanelDeck)return ShipAction::None;
        const bool enabled=destination!=3 || session.CrewAccess(ShipOwner());
        if(draw){
            const auto row=panel.Row(destination);
            drawList(0,row,enabled?"lift/hot":"lift/locked",[&](Gdiplus::Graphics& g){
                using namespace SuitPanel;
                const float w=row.size.x,h=row.size.y;
                const auto accent=enabled?cyan:Color(255,175,88);
                Box(g,{2,.05f*h,w-4,.90f*h},.08f*h,enabled?Color(54,51,210,250):Color(66,241,128,33),accent);
                Box(g,{.014f*w,.17f*h,.009f*w,.66f*h},1,accent);
            });
        }
        return enabled?action:ShipAction::None;
    }
    if(itemFocus){
        const auto& item=surfaceVehicles[cargoSlot];
        if(!Fleet::Portable(item.model))return hit;
        SuitPanel::Menu menu(item.model,item.held,backpack.Available(astronaut.inventory,item.model)>=0,
                             pickupUV,size,shipCursor,dpi);
        menu.hot=interactionChoice.Select(menu.rows,menu.count,menu.hot);
        hit=menu.Hit();
        if(!draw)return hit;
        const auto key="item/"+std::to_string(item.model)+"/"+std::to_string(menu.hot)+
            (item.held?"/held":"/ground")+(menu.space?"/free":"/full");
        drawList(0,menu.layout,key,[&](auto& g){menu.PaintMenu(g);});
    }else if(pilot.Active() && (!cabin.walking || cabin.helmSeated) && !scanning && !helping && !vehicle){
        if(flightNav.targets.empty()){
            if(heldGrip==ShipAction::None && view.orbitGlass.size.x>0){
                hit=OrbitPanel(view.orbitGlass,draw);
                if(draw){
                    const auto& tag=shipPrompts[3];
                    if(tag.texture)sprite(tag.texture,view.orbitGlass.Center(),view.orbitGlass.size,1.f);
                }
            }
            // Keep the sticks visible. Their click area follows the physical grip.
            for(int i=0;hit==ShipAction::None && heldGrip==ShipAction::None && i<view.count;++i){
                const auto& t=view.targets[i];
                if(!t.enabled)continue;
                if(t.panel<0){
                    if(glm::distance(shipCursor,t.pixel)<view.screens[1].size.y*.36f)hit=t.action;
                }else if(view.screens[t.panel].Button(t.panel,t.row).Contains(shipCursor))hit=t.action;
            }
            if(!draw)return hit;
            for(int panel=0;panel<3;++panel){
                const auto& screen=view.screens[panel];
                if(screen.size.x<8 || screen.size.y<8)continue;
                std::string key="glass/"+std::to_string(panel);
                bool used=false;
                for(int i=0;i<view.count;++i){
                    const auto& t=view.targets[i];
                    if(t.panel!=panel)continue;
                    used=true;
                    key+="/"+std::to_string(t.row)+(hit==t.action?"*":t.enabled?"+":"-")+t.label;
                    if(t.selected)key+="/selected";
                }
                if(!used)continue;
                drawList(panel,screen,key,[&](Gdiplus::Graphics& g){
                    using namespace SuitPanel;
                    const float w=screen.size.x,h=screen.size.y;
                    const Color ink(5,18,29),amber(255,188,95),muted(124,151,164);
                    const Color accent=panel==1?amber:cyan;
                    const wchar_t* title=panel==0?L"SYSTEMS":panel==1?L"FLIGHT":L"ACCESS";
                    Box(g,{0,0,w,h},2,Color(247,4,17,28));
                    Text(g,title,.05f*w,.092f*h,.7f*w,.104f*h,accent);
                    for(int k=0;k<3;k++)Box(g,{(.84f+.04f*k)*w,.068f*h,.027f*w,.037f*h},.7f,accent);
                    for(int i=0;i<view.count;++i){
                        const auto& t=view.targets[i];
                        if(t.panel!=panel)continue;
                        const auto b=screen.Button(panel,t.row);
                        const auto p=b.origin-screen.origin;
                        const bool hot=hit==t.action;
                        const bool choice=t.action==ShipAction::ControlOwn || t.action==ShipAction::ControlPair;
                        const auto bg=hot?accent:t.selected?Color(72,52,30):t.enabled?Color(18,48,63):Color(13,32,44);
                        const auto fg=hot?ink:t.selected?accent:t.enabled?white:muted;
                        Box(g,{p.x,p.y,b.size.x,b.size.y},2,bg);
                        Box(g,{p.x,p.y,.012f*w,b.size.y},.5f,t.enabled?accent:muted);
                        if(choice){
                            const float r=.24f*b.size.y,x=p.x+b.size.x-.065f*w,y=p.y+.5f*b.size.y;
                            Gdiplus::Pen ring(fg,std::max(1.f,.27f*r));
                            g.DrawEllipse(&ring,x-r,y-r,2*r,2*r);
                            if(t.selected){
                                Gdiplus::SolidBrush dot(fg);
                                g.FillEllipse(&dot,x-.53f*r,y-.53f*r,1.06f*r,1.06f*r);
                            }
                        }
                        Text(g,ChatPanel::Wide(t.label),p.x+.045f*w,p.y+.5f*b.size.y,(choice?.75f:.84f)*w,
                             std::min(.145f*h,.71f*b.size.y),fg);
                    }
                });
            }
        }
    }else if(view.count){
        auto& rows=view.targets;
        // Keep the hatch or console as the default action and offer access to
        // the hand without asking the player to step away from the controls.
        if(view.count<ExplorerInteraction::maxTargets && (pilot.Active() || concourse.Inside()) &&
           !helping && !scanning && surfaceVehicles[cargoSlot].held && CanHandleEquipment() && !MarketLocked())
            rows[view.count++]={ShipAction::HeldEquipment,rows[0].pixel,"Held equipment",true};
        const auto distance=[&](int i){return glm::distance(rows[i].pixel,.5f*size);};
        int nearest=0;
        for(int i=1;i<view.count;++i)if(distance(i)<distance(nearest))nearest=i;
        auto anchor=rows[nearest].pixel;
        if(vehicle || helping)anchor=InteractionList::Project(interactionOffset,cameraFront,cameraUp,fieldOfView,size);
        const InteractionList::Layout menu(view.count,anchor,size,dpi);
        if(interactionChoice.selected<0)interactionChoice.selected=helping?0:nearest;
        const int selected=interactionChoice.Select(rows,view.count,menu.Hit(shipCursor));
        if(rows[selected].enabled)hit=rows[selected].action;
        if(!draw)return hit;
        std::string key="actions/"+std::to_string(selected);
        for(int i=0;i<view.count;++i){
            key+=rows[i].enabled?"/+":"/-";
            key+=rows[i].label;
        }
        drawList(0,menu,key,[&](auto& g){
            for(int i=0;i<view.count;++i)
                menu.Paint(g,i,ChatPanel::Wide(rows[i].label),i==selected,rows[i].enabled);
        });
    }
    if(!flightNav.targets.empty() && heldGrip==ShipAction::None && CanUseFlightNav()){
        if(FlightNavPanel(size,draw))hit=ShipAction::FlightNav;
        const auto& tag=shipPrompts.back();
        if(draw && !tag.label.empty())sprite(tag.texture,flightNav.origin+flightNav.size*.5f,flightNav.size,1);
    }
    return hit;
}

void WindowManager::DrawInteractionPointer(glm::vec2 viewport,bool hot){
    if(!mouseCaptured || viewport.x<=0 || viewport.y<=0)return;
    if(!shipPointer){
        std::vector<unsigned char> pixels;
        if(!SuitPanel::Render(32,32,pixels,[](Gdiplus::Graphics& g){
            using namespace Gdiplus;
            const PointF arrow[]={{4,4},{27,13},{16,17},{9,27}};
            Pen shadow(Color(225,0,14,25),7.f),edge(Color(183,244,255),3.5f);
            shadow.SetLineJoin(LineJoinRound);
            edge.SetLineJoin(LineJoinRound);
            SolidBrush fill(Color(235,24,78,99));
            g.FillPolygon(&fill,arrow,4);
            g.DrawPolygon(&shadow,arrow,4);
            g.DrawPolygon(&edge,arrow,4);
        }))return;
        UploadPanel(shipPointer,32,32,pixels);
    }
    const auto extent=glm::vec2(hot?18.f:16.f)*InteractionList::Scale(viewport,GetDpiForWindow(glfwGetWin32Window(window)));
    const auto center=(2.f*(shipCursor+.375f*extent)/viewport-1.f)*glm::vec2(1,-1);
    const auto half=extent/viewport;
    glUniform4f(overlayUniform.bounds,center.x,center.y,half.x,half.y);
    glUniform1f(overlayUniform.opacity,1.f);
    glBindTexture(GL_TEXTURE_2D,shipPointer);
    glDrawArrays(GL_TRIANGLES,0,6);
}

#include "FlightMarkers.inl"

void WindowManager::RenderSpeedToast() {
    if (!overlayProgram || !overlayTexture)return;
    const double now=glfwGetTime();
    const double remaining=speedToastUntil-now;
    const float elapsed=float(now-(companion.readyAt?companion.readyAt-Hybrid::hatchSeconds:hatchFeedbackAt));
    const bool hybridFeedback=companion.species && !Hybrid::Human(companion.species) &&
        elapsed>=0 && elapsed<4.5f && !shipFocus && !inventoryOpen && !spawnMenu.open && !propImport.model;
    const int kind=inStarSystem && !starSystem.IsCore() && CameraMagnification()>=2.0
        ?starSystem.MartianSurface().Focus():-1;
    const bool showChat=shipNameEditor.Open() || propImport.model || inventoryOpen || catalogue.open || spawnMenu.open ||
        typingChat || (session.Active() && concourse.kiosk<0 && chatUntil>glfwGetTime());
    const bool markShips=showShipMarkers && !spawnMenu.open && !pilot.passage.Active() &&
        (!shipContacts.empty() || (InChaseView() && !inStarSystem));
    const auto readerText=ReaderMessage();
    const auto offer=DockNoticeVisible()?session.IncomingDock():Multiplayer::DockStatus{};
    dockNotice.displayed={};
    if(!SuitMapAvailable())suitMap.visible=false;
    const bool showOrbit=suitMap.visible && !InteractionView() && !inventoryOpen && !spawnMenu.open && !showChat && !engineMenu.Open();
    const bool showPower=AtFlightControls();
    const bool useGlass=(showPower || GunnerView()) && pilot.Active() && shipPowered && !showOrbit && !InteractionView() &&
        !pilot.passage.Active() && !EditingText() && !spawnMenu.open && !inventoryOpen && !catalogue.open &&
        !engineMenu.Open() && !mainMenu.Visible();
    const bool showPropulsion=(showPower || MeteringPack()) && !showOrbit && !showChat && !engineMenu.Open() && !mainMenu.Visible() && !shipFocus;
#ifdef _WIN32
    const bool medical=InPlayerMode() && !mainMenu.Visible() && HealthEffects::Active(condition);
#else
    constexpr bool medical=false;
#endif
    if(!medical && !useGlass && !showPropulsion && !concourse.Inside() && !showOrbit && !offer.token && !performanceGraph.visible && !hybridFeedback && readerText.empty() && remaining<=0 && kind<0 && !showChat && !InteractionView() && !fighterView.visible && !markShips)return;
    const float enter=float(glm::smoothstep(0.,.16,now-toastEntered));
    const float leave=float(glm::smoothstep(0.,.20,remaining));
    const float opacity = (.56f+.44f*enter)*leave;
    int viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] <= 0 || viewport[3] <= 0)
        return;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(overlayProgram);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(overlayUniform.overlay, 0);
    glBindVertexArray(overlayVao);
    if(performanceGraph.visible)performanceGraph.Draw(overlayProgram);
    const auto draw=[&](unsigned texture,int width,int height,bool panel,float panelOpacity=1.f){
        float scale=glm::min(1.f,glm::min(.94f*viewport[2]/width,.84f*viewport[3]/height));
        float w=width*scale/viewport[2],h=height*scale/viewport[3];
        // The helm projection occupies the top centre of the windshield.
        const bool helm=shipFocus && pilot.Active() && (!cabin.walking || cabin.helmSeated);
        const float offset=std::round(height*scale*(.19f*(1-enter)+.08f*(1-leave)))*2.f/viewport[3];
        glUniform4f(overlayUniform.bounds,panel?w-.96f:0.f,panel?h-.94f:helm?h-.94f-offset:.91f-h+offset,w,h);
        glUniform1f(overlayUniform.opacity,panel?panelOpacity:opacity);
        glBindTexture(GL_TEXTURE_2D,texture);
        glDrawArrays(GL_TRIANGLES,0,6);
    };
#ifdef _WIN32
    if(medical)HealthEffects::Draw(medicalTextures,medicalCaption,viewport[2],viewport[3],overlayUniform.bounds,
        overlayUniform.opacity,condition,now,postmortem.Stage(),postmortem.days,WorldClock::rates[timeRateIndex],
        !inventoryOpen && !engineMenu.Open() && !spawnMenu.open && !catalogue.open,UploadPanel);
    if(markShips)DrawShipMarkers(viewport[2],viewport[3]);
    const bool projected=useGlass && DrawFlightGlass(viewport[2],viewport[3]);
    if(showPropulsion && !projected){
        // Keep the gauge visible through coasting and boot lock. Only
        // regenerate text on a changed reading, at most ten times a second.
        auto& tag=propulsionPrompt;
        if(now>=nextPropulsionLabel || !tag.texture){
            nextPropulsionLabel=now+.1;
            std::ostringstream label;
            if(showPower)label<<"MANUAL THRUST    "<<std::lround(100*shipPower)<<"%    |    Wheel";
            else label<<"EVA GAS    "<<std::fixed<<std::setprecision(2)<<packGas.kgPerSecond
                      <<" kg/s    |    "<<packGas.usedKg<<" kg used";
            const int dpi=GetDpiForWindow(glfwGetWin32Window(window));
            if(tag.label!=label.str() || tag.dpi!=dpi){
                std::vector<unsigned char> pixels;
                if(BuildToastTexture(label.str(),dpi,tag.width,tag.height,pixels,16)){
                    UploadPanel(tag.texture,tag.width,tag.height,pixels);
                    tag.label=label.str();tag.dpi=dpi;
                }
            }
        }
        if(tag.texture){
            const float scale=std::min(1.f,.85f*viewport[2]/tag.width);
            const float w=scale*tag.width/viewport[2],h=scale*tag.height/viewport[3];
            glUniform4f(overlayUniform.bounds,.96f-w,h-.94f,w,h);
            glUniform1f(overlayUniform.opacity,1.f);
            glBindTexture(GL_TEXTURE_2D,tag.texture);
            glDrawArrays(GL_TRIANGLES,0,6);
        }
    }
    if(concourse.Inside() && !showOrbit && !showChat && !engineMenu.Open())
        DrawConcourse(viewport[2],viewport[3]);
    if(showOrbit){
        OrbitPanel({{0,0},{HelmChart::width,HelmChart::height}},true,true);
        if(auto texture=shipPrompts[4].texture)
            draw(texture,int(HelmChart::width),int(HelmChart::height),true);
    }
    if(hybridFeedback)DrawHybridFeedback({viewport[2],viewport[3]},elapsed);
    if(!readerText.empty())DrawReaderMessage(readerText,float(viewport[2]),float(viewport[3]));
    if(offer.token)DrawDockNotice(offer);
    if(shipNameEditor.Open())DrawShipNameEditor({viewport[2],viewport[3]});
    else if(propImport.model)DrawPropImport();
    else if(spawnMenu.open)DrawSpawnMenu();
    else if(modPanel.Open())DrawMods();
    else if(inventoryOpen)DrawInventory();
    else if(showChat){
        if(DrawChat(viewport[2],viewport[3])){
            const float fade=typingChat?1.f:glm::smoothstep(0.f,.65f,float(chatUntil-glfwGetTime()));
            draw(chatHud.texture,chatHud.width,chatHud.height,true,fade);
        }
    }else if(kind>=0){
        int dpi=GetDpiForWindow(glfwGetWin32Window(window));
        if(rockKind!=kind || rockDpi!=dpi){
            std::vector<unsigned char> pixels;
            if(BuildToastTexture(MarsRocks::Composition(kind),dpi,rockWidth,rockHeight,pixels,16)){
                if(!rockTexture)glGenTextures(1,&rockTexture);
                glBindTexture(GL_TEXTURE_2D,rockTexture);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,rockWidth,rockHeight,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                rockKind=kind;rockDpi=dpi;
            }
        }
        if(rockKind==kind)draw(rockTexture,rockWidth,rockHeight,true);
    }
#endif
    if(remaining>0 && overlayWidth>0 && overlayHeight>0)draw(overlayTexture,overlayWidth,overlayHeight,false);
    // Draw the pointer even while searching, or if the last target vanished
    // between rendering the scene and building its interaction list.
    if(InteractionView()){
        int w,h;
        glfwGetWindowSize(window,&w,&h);
        const glm::vec2 size(w-scenePanel.Width(),h);
        bool hot=false;
        if(socialPanel.open){DrawSocialPanel(size);hot=socialPanel.Hit(shipCursor)>=0;}
        else if(companionPanel.open){DrawCompanionPanel(size);hot=companionPanel.Hit(shipCursor)>=0;}
        else if(shipFocus)hot=ShipControls(true)!=ShipAction::None;
        DrawInteractionPointer(size,hot);
    }else if(fighterView.visible && !showChat && (!HasPulseBank() || !projected))DrawFighterSight(viewport[2],viewport[3]);
    if(catalogue.open)DrawCatalogue(viewport[2],viewport[3]);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}


#ifdef RENDER_ENGINE_DX12
unsigned WindowManager::PrepareReflectionSky(bool catalogue) {
    const auto origin=catalogue?systemOriginAu+starSystem.camera:cameraPos;
    const double now=glfwGetTime();
    const double travel=glm::length(origin-reflectionSkyOrigin)*Astronomy::metresPerAu;
    const bool sameScene=sceneCacheValid && reflectionSkyTexture && reflectionSkyCatalogue==catalogue &&
        (!catalogue || reflectionSkySystem==activeSystemTarget);
    const bool moved=travel>180.0 || std::abs(simulationTime-reflectionSkyTime)>12.0;
    const bool immediate=!sameScene || travel>=50000.0;
    if(!immediate && pendingReflectionFace<0 && (!moved || now-reflectionSkyUpdated<.6))return reflectionSkyTexture;
    if(immediate || pendingReflectionFace<0){
        pendingReflectionFace=0;
        pendingReflectionCamera=catalogue?starSystem.camera:cameraPos;
        pendingReflectionTime=simulationTime;
    }

    // This is linear HDR scene radiance in world directions, without camera
    // exposure, postprocessing or screen overlays.
    const auto projection=glm::perspective(glm::half_pi<float>(),1.f,
        static_cast<float>(.1/Astronomy::metresPerAu),20000.f);
    // Build routine refreshes one face per frame. Keep using the complete
    // cube until all directions from the new camera and time are ready.
    const auto sampleOrigin=catalogue?systemOriginAu+pendingReflectionCamera:pendingReflectionCamera;
    const auto savedCamera=starSystem.camera;
    if(catalogue)starSystem.camera=pendingReflectionCamera;
    const int faceCount=immediate?6:1;
    const unsigned texture=pendingReflectionEnvironment.Capture([&](const glm::vec3& direction,const glm::vec3& up){
        const auto vp=projection*glm::lookAt(glm::vec3(0),direction,up);
        if(catalogue){
            blackHole.RenderBackground(vp,sampleOrigin,false,0,glm::dvec3(0),true,2.f);
            starSystem.Render(90.f,1.f,direction,up,pendingReflectionTime,false,
                starSystem.IsSolarSystem()?gargantuaPortalSky:0,0,true);
        }else{
            blackHole.Render(vp,sampleOrigin,pendingReflectionTime,glm::vec3(0),false,-1,0,glm::vec3(0),false,false,0,0,true);
        }
    },pendingReflectionFace,faceCount);
    if(catalogue)starSystem.camera=savedCamera;
    if(!texture){pendingReflectionFace=-1;return immediate?0:reflectionSkyTexture;}
    pendingReflectionFace+=faceCount;
    if(pendingReflectionFace<6)return reflectionSkyTexture;

    std::swap(reflectedEnvironment,pendingReflectionEnvironment);
    pendingReflectionFace=-1;
    reflectionSkyTexture=texture;
    reflectionSkyOrigin=sampleOrigin;
    reflectionSkyTime=pendingReflectionTime;
    reflectionSkyUpdated=now;
    reflectionSkyCatalogue=catalogue;
    reflectionSkySystem=activeSystemTarget;
    return reflectionSkyTexture;
}
#endif

void WindowManager::UpdateWindListener(float elapsed,const glm::dvec3& movementAu){
    // The camera moves with the planet and jumps between a hull anchor and
    // the crew's eyes. Only motion relative to the local air produces wind.
    WindSource source=WindSource::World;
    glm::dvec3 velocity{};
    if(pilot.Active()){
        const bool inHold=cabin.CargoFloor(cabin.feet) && cabin.feet.y>=CargoDeck::rear;
        const bool sheltered=cabin.walking?(cabin.Inside() || inHold):!InChaseView();
        source=sheltered?WindSource::Cabin:WindSource::ShipExterior;
        if(!sheltered && !flight.active && !pilot.passage.Active())
            velocity=ShipFrame(pilot.body,simulationTime)*pilot.velocity;
    }else if(fallingSuit.Active()){
        source=WindSource::Freefall;
        velocity=ShipFrame(fallingSuit.body,simulationTime)*fallingSuit.velocity;
    }else if(elapsed>0 && windSource==WindSource::World){
        velocity=movementAu*(Astronomy::metresPerAu/elapsed);
    }
    const double speed=glm::length(velocity);
    if(speed>180.)velocity*=180./speed;
    if(source!=windSource){
        windSource=source;
        audioVelocity=glm::vec3(velocity);
        audioSampleElapsed=.08f; // Refresh the mix on this frame, including seat exits.
    }else if(elapsed>0){
        audioVelocity=glm::mix(audioVelocity,glm::vec3(velocity),1.f-std::exp(-elapsed*12.f));
    }
}

void WindowManager::UpdateEnvironmentalAudio(float elapsed,double previousTime,const glm::dvec3& movementAu){
    if(!session.Active())for(auto& mix:offlineMusic)if(mix.queue)mix.Advance(elapsed);
    if(!environmentAudio.Running() || !environmentAudioEnabled)return;
    const bool packChanged=(lastPackThrust>0)!=(packThrust>0);
    lastPackThrust=packThrust;
    const bool helmet=EvaOutside();
    const bool vacuum=helmet && (eva.active || fallingSuit.InVacuum());
    if(vacuum || mainMenu.Visible() || quantumMode || interiorVehicle || blackHoleJourney.inside ||
        (!inStarSystem && !(showBlackHole && blackHoleReady))){
        PlanetAudio::Environment cabinMix;
        if(!mainMenu.Visible() && !quantumMode && !interiorVehicle && !blackHoleJourney.inside){
            cabinMix.packThrust=packThrust;
            cabinMix.helmet=helmet;
        }
        environmentAudio.Set(cabinMix);
        audioSampleElapsed=.08f;
        audioVelocity=glm::vec3(0);
        lastAudioTime=simulationTime;
        return;
    }
    UpdateWindListener(elapsed,movementAu);
    audioSampleElapsed+=elapsed;
    if(audioSampleElapsed<.08f && !packChanged)return;
    audioSampleElapsed=0;
    const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
    auto conditions=inStarSystem?starSystem.LocalAudio(simulationTime,right,audioVelocity):
        blackHole.LocalAudio(cameraPos,simulationTime,static_cast<float>(DepthBelowWater()),right,audioVelocity);
    conditions.packThrust=packThrust;
    conditions.helmet=helmet;
    if(pilot.Active() && cabin.grand && cabin.walking && cabin.upper && !cabin.sky){
        const auto mix=ClubPlayback(ShipOwner());
        conditions.clubTrack=mix.Track();
        conditions.clubSeconds=mix.elapsed;
        conditions.clubGain=1.f-glm::smoothstep(5.f,18.f,glm::distance(cabin.feet,Wayfarer::Club::center));
    }
    if(windSource==WindSource::Cabin){
        conditions.wind=conditions.flight=conditions.windPan=0;
    }
    if(pilot.Active() && cabin.shower && cabin.GrandSalon()){
        const float distance=glm::distance(cabin.Pelvis(),GrandDeck::showerValve);
        const float spray=.75f*(1.f-glm::smoothstep(2.f,7.f,distance));
        conditions.air=std::max(conditions.air,spray);
        conditions.rain=std::max(conditions.rain,spray);
    }
    const bool delayedThunder=weatherEnabled && simulationPlaying && timeRateIndex==0
        && previousTime<simulationTime && simulationTime-lastAudioTime<.5
        && conditions.thunderTime>=0 && lastAudioTime<conditions.thunderTime && conditions.thunderTime<=simulationTime;
    environmentAudio.Set(conditions,delayedThunder);
    lastAudioTime=simulationTime;
}

void WindowManager::SetInternetAddress(const std::string& value){
    consoleInternet=value;
    engineMenu.Enable(1457,!value.empty());
    nextConsoleTime=0;
}

#include "MarketMenu.inl"

void WindowManager::FillModerators(EngineMenu::Page& page){
    moderatorRoster=session.Moderators();
    if(moderatorRoster.empty()){
        page.Add(0,L"No guests connected",false,false);
        return;
    }
    page.Add(0,L"Moderators can use /addcurrency",false,false);
    page.Separator();
    for(int i=0;i<int(moderatorRoster.size());++i){
        const auto& guest=moderatorRoster[i];
        const auto player=L"["+std::to_wstring(guest.slot+1)+L"] "+ChatPanel::Wide(guest.name);
        page.Add(ModeratorCommand+i,(guest.moderator?L"Remove   ":L"Add   ")+player,guest.moderator);
    }
}

void WindowManager::RefreshServerMenu(){
    if(!playerMenu)return;
    engineMenu.Reset();
    playerMenu->items.clear();
    moderatorRoster.clear();
    if(session.DirectHost()){
        playerMenu->Group(serverMenu,L"Server Management");
        engineMenu.Enable(1457,!consoleInternet.empty());
    }else{
        playerMenu->Add(1440,L"Host LAN / direct IP");
        playerMenu->Add(1455,L"Join by IP...");
        playerMenu->Add(1441,L"Join IP address from clipboard");
#ifdef RENDER_STEAMWORKS
        playerMenu->Add(1442,L"Host Steam friends");
        playerMenu->Add(1443,L"Invite Steam friends");
#endif
    }
    playerMenu->Separator();
    playerMenu->Group(marketMenu,L"Market");
    playerMenu->Add(1444,L"Meet next player (Ctrl+J)");
    playerMenu->Add(1446,L"Session chat (Enter)");
    playerMenu->Add(PartyChatCommand,L"Party chat (Shift+Enter)");
    if(!session.DirectHost())playerMenu->Add(1445,L"Disconnect");
}

void WindowManager::SessionChanged(){
    heardPulse={};
    heardTurret={};
    heardStarboard={};
    shipBursts.clear();
    wormholeSightlines.clear();
    if(vehicleFocus.model>=0 || socialPanel.open || companionPanel.open)EndShipFocus();
    socialSerial=0;socialStatus={};socialMotion={};
    if(companionMotion.pose.walking)companionMotion={};
    ResetRescue();
    if(pilot.Active() && riding!=Multiplayer::MaxShips)LeaveHull(true);
    if(driving)ExitVehicle();
    pilotPending=replica=false;
    vehicleControls={};vehicleActionUntil=0;
    for(auto& object:surfaceVehicles)object.driver=Multiplayer::MaxPlayers;
    std::fill(remoteVehicles.begin(),remoteVehicles.end(),ParkedVehicle{});
    for(auto& page:peerProps)page={};
    placedDirty=true;
    nextPropSync=0;
#ifdef _WIN32
    if(addressDialog)DestroyWindow(addressDialog);
    consoleInternet.clear();
    consolePort=0;
    nextConsoleTime=0;
    RefreshServerMenu();
#endif
    typingChat=partyDraft=false;chatDraft.clear();chatUntil=0;chatRevision=0;shipNameEditor={};
    chatHud.viewportW=0;
    UpdatePlaybackControls();
    RefreshPanel();
}

bool WindowManager::ConfigureMultiplayer(int argc,char** argv){
    if(!session.Start(argc,argv))return false;
    if(session.Active()){RefreshServerMenu();StartSolarSystem();}
    return true;
}

// Crew and hulls often share a rotating body. Reuse its transform only
// within this view, while the system and simulation time are fixed.
struct WindowManager::VisitorFrame {
    int body=-1;
    glm::dvec3 center{};
    glm::dmat3 rotation;

    void Load(const WindowManager& world,int id){
        if(id==body)return;
        body=id;
        center=world.ShipCenter(id,world.simulationTime);
        rotation=world.ShipFrame(id,world.simulationTime);
    }
};

bool WindowManager::ResolveVisitor(Multiplayer::Pose& p,VisitorFrame& frame)const{
    if(p.system!=(inStarSystem?activeSystemTarget:0) || (!showBlackHole && !inStarSystem))return false;
    if(p.body<0)return true;
    if(!ValidShipBody(p.body))return false;
    frame.Load(*this,p.body);
    p.position=frame.center+frame.rotation*p.position;
    p.axes=glm::mat3(frame.rotation)*p.axes;
    if(p.mode==Multiplayer::Pose::Ship)p.radial=glm::vec3(frame.rotation*glm::dvec3(p.radial));
    return true;
}

void WindowManager::ShowRemains(glm::dvec3 eye,glm::vec3 seatOffset){
    // A peer can spend the rest of the session in free camera. Keep the last
    // body as soon as they leave it, even if they never spawn again.
    for(const auto& guest:renderVisitors){
        if(guest.id>=fallenGuests.size())continue;
        auto& last=fallenGuests[guest.id];
        const auto& p=guest.pose;
        if(p.mode==Multiplayer::Pose::Suit && p.ragdoll && p.vitality>=CrewRemains::fresh){
            CrewRemains::Age age;
            age.equivalentDays=std::expm1(CrewRemains::Wear(p.vitality)*std::log(91.));
            age.rate=p.walking?1.:CrewRemains::Age::Rate(20.,p.body<0,false,!p.visorRaised);
            last=FallenCrew{p,age,p.walking?session.ShipGeneration(p.walking-1):0};
        }else if(last && (p.mode==Multiplayer::Pose::Camera || p.mode==Multiplayer::Pose::Ship ||
                          (p.mode==Multiplayer::Pose::Suit && p.vitality==CrewRemains::awake))){
            remains.push_back(*last);
            last.reset();
        }
    }
    VisitorFrame frame;
    for(auto& body:remains){
        auto& p=body.pose;
        glm::dvec3 delta;
        auto axes=p.axes;
        if(body.endurance){
            if(stationMode!=StationMode::Walking)continue;
            delta=lastCabinRotation*glm::dvec3(p.crew-stationCabin.Eye());
            axes=glm::mat3(lastCabinRotation);
        }else{
            const unsigned owner=p.walking?unsigned(p.walking)-1:Multiplayer::MaxShips;
            const bool attached=owner<Multiplayer::MaxShips && session.ShipGeneration(owner)==body.generation;
            const bool aboard=attached && pilot.Active() && owner==ShipOwner();
            if(aboard){
                p.position=(pilot.position+heading*glm::dvec3(p.crew))/Astronomy::metresPerAu;
                p.axes=glm::mat3(heading);p.body=pilot.body;p.system=inStarSystem?activeSystemTarget:0;
                delta=glm::dvec3(shipAxes*p.crew-seatOffset);
                axes=shipAxes;
            }else{
                if(attached)for(const auto& ship:renderShips)if(ship.owner==owner){
                    p.position=(ship.position+glm::dmat3(ship.axes)*glm::dvec3(p.crew))/Astronomy::metresPerAu;
                    p.axes=ship.axes;p.body=ship.body;p.system=ship.system;
                    break;
                }
                if(p.system!=(inStarSystem?activeSystemTarget:0) || !ValidShipBody(p.body))continue;
                frame.Load(*this,p.body);
                delta=(frame.center-eye+frame.rotation*p.position)*Astronomy::metresPerAu;
                axes=glm::mat3(frame.rotation)*p.axes;
            }
        }
        if(glm::dot(delta,delta)>180.*180.)continue;
        auto render=p;
        render.axes=axes;
        render.vitality=body.age.Visual();
        render.candela=0;render.prop={};render.companion=0;
        astronaut.AddVisitor(render,glm::vec3(delta));
    }
}

void WindowManager::ShareView(const glm::dvec3& eye,bool showCrew,glm::vec3 seatOffset,int height){
    interactionOffset={};
    shipContacts.clear();
    auto& shelters=inStarSystem?starSystem.WeatherShelters():blackHole.WeatherShelters();
    shelters.Clear();
    // Resolve the cursor against the final rendered view, including the
    // chase boom and cockpit zoom. Captured flight uses the centre reticle.
    auto gaze=cameraFront;
    // When the app loses focus the OS cursor may be anywhere on the
    // desktop. Only an active interaction retains a meaningful cursor.
    if((InteractionView() || (isFocused && !mouseCaptured)) && (pilot.Active() || astronaut.active || fallingSuit.Active())){
        int w,h;
        glfwGetWindowSize(window,&w,&h);
        const glm::vec2 size(w-scenePanel.Width(),h);
        glm::vec2 cursor=shipCursor;
        if(!InteractionView()){
            double x,y;
            glfwGetCursorPos(window,&x,&y);
            cursor=glm::vec2(x,y);
        }
        gaze=HelmAim::Ray(cameraFront,cameraUp,glm::clamp(cursor,glm::vec2(0),glm::max(size,glm::vec2(0))),size,fieldOfView);
    }
    if(concourse.fitting){
        const auto& boots=fallingSuit.boots;
        gaze=boots.view*glm::vec3(HubDeck::Lift(glm::dvec2(boots.suit.Facing()),0));
        if(concourse.fitting==Concourse::CloseUp){
            // Track the lens instead of staring past the offset fitting panel.
            gaze=glm::normalize(gaze-glm::cross(cameraUp,gaze)*std::min(.46f,.179f*lensAspect));
        }
    }
    const bool chase=InChaseView();
    const bool hadVisitors=astronaut.HasModels() && !astronaut.active;
    astronaut.ClearVisitors();
    astronaut.stationSeconds=concourse.Inside()?concourse.liftSeconds:session.StationSeconds();
    if(concourse.Inside())astronaut.SetPortGuide(concourse.occupied,concourse.route);
    if(astronaut.active)ApplySocialPose();
    const auto& heldProp=surfaceVehicles[cargoSlot];
    if(companion.readyAt && astronaut.active && !eva.active && !heldProp.held && !RescueBusy() &&
       !astronaut.Recovering() && !starSystem.HoldingAnimal() && !animalStrikeDuration &&
       socialStatus==Multiplayer::SocialStatus::None){
        const float phase=float((glfwGetTime()-(companion.readyAt-Hybrid::hatchSeconds))/2.35);
        if(phase>=0 && phase<1)astronaut.ScanPose(phase);
    }
    if(astronaut.active)astronaut.TrackHead(gaze);
    astronaut.ShowInventory(heldProp.held?heldProp.model:-1);
    if(astronaut.active && CarriedCompanion())astronaut.ShowCompanion(CarriedCompanion());
    ShowGroundCompanions(eye,seatOffset);
    if(hadVisitors || flashlights.size()>size_t(flashlightEnabled))sceneCacheValid=false;
    flashlights.clear();
    // Reach is measured at 0.25 lux on axis at 100% power.
    const int reach=flashlightMetres[flashlightReach];
    const auto helmet=(astronaut.outfit>>1)&3;
    const int lampGain=helmet==1?125:helmet==2?150:100;
    const int candela=flashlightEnabled && !concourse.Unhelmeted()?
        std::min(25600,reach*reach*flashlightPowerPercent[flashlightBrightness]*lampGain/40000):0;
    // Exterior EVA and cabin occupants are drawn as suit visitors even
    // in solo play. Reserve the camera-origin fallback for actual cameras.
    astronaut.headlamp=(astronaut.active || fallingSuit.Active() || pilot.Active()) && candela;
    if(!astronaut.headlamp && candela)
        flashlights.push_back({{},{},float(candela),flashlightAdaptive});
    if(concourse.Inside()){
        const auto& boots=fallingSuit.boots;
        const auto relative=(eye-ShipCenter(fallingSuit.body,simulationTime))*Astronomy::metresPerAu-
                            ShipFrame(fallingSuit.body,simulationTime)*fallingSuit.position;
        seatOffset=boots.view*glm::vec3(boots.pelvis)+glm::vec3(relative);
        if(concourse.InTransit()){
            astronaut.pressureCar=glm::translate(glm::mat4(1),-seatOffset)*glm::mat4(boots.view);
            astronaut.pressureDoors={concourse.progress>0?1.f:concourse.shutter,
                                     concourse.progress<1?1.f:concourse.shutter};
        }else if(AtStationAirlock()){
            // Reveal the car before crossing the sill. Its frame is identical
            // to the one used by WalkStationPassage at progress zero.
            const auto port=HubDeck::Port(HubDeck::Flat(boots.pelvis));
            const auto basis=boots.view*glm::mat3(HubDeck::PortBasis(port));
            const auto origin=basis[2]*float(HubDeck::threshold)-seatOffset;
            astronaut.pressureCar=glm::translate(glm::mat4(1),origin)*glm::mat4(basis);
            astronaut.pressureDoors={0,1};
        }
    }else if(pilot.Active() && AtStationAirlock()){
        const bool cargo=carrierHull && cabin.feet.y<CargoDeck::front;
        const float door=float(cargo?HubDeck::cargoThreshold:HubDeck::shipThreshold);
        const float floor=cargo?CargoDeck::floor:ExplorerCabin::deck;
        const auto origin=shipAxes*glm::vec3(0,floor,door-6.f)-seatOffset;
        astronaut.pressureCar=glm::translate(glm::mat4(1),origin)*glm::mat4(shipAxes);
        astronaut.pressureDoors={1,0};
    }
    // Aboard and in EVA the final hand sockets are built with the crew pose below.
    const bool crewGrip=surfaceVehicles[cargoSlot].held && (pilot.Active() || fallingSuit.Active());
    if(!crewGrip)ShowParkedVehicle(eye,seatOffset);
    if(contextSearch.held)ScanInteractions(glfwGetTime());
    if(placement.Active())UpdatePlacement(eye,seatOffset);
    ShowPulses(eye);
    if(miningBeam)astronaut.AddPulse(miningFrom,glm::mat3(0.f),miningTo,.21f-miningCooldown,true);
    ShowRocks(eye);
    // Collect before the solo-view early returns and before any frustum
    // culling. The observer can look back at tracks left behind the camera.
    auto& plants=starSystem.PlantContacts();
    plants.Begin(starSystem.SystemId(),glfwGetTime());
    if(inStarSystem){
        const auto prop=[&](const ParkedVehicle& o){
            if(!o.held && VehicleHere(o,o.body))
                plants.Add(o.body,o.position+o.axes[1]*o.half.y,o.axes,o.half);
        };
        for(const auto& o:surfaceVehicles)prop(o);
        for(const auto& o:remoteVehicles)prop(o);
        VisitPlaced(prop);
        const int planet=starSystem.LandingBody();
        if(astronaut.active && planet>=0 && !fallingSuit.Active() && !pilot.Active()){
            const auto inverse=glm::transpose(ShipFrame(planet,simulationTime));
            const auto feet=inverse*((eye-ShipCenter(planet,simulationTime))*Astronomy::metresPerAu+
                                      glm::dvec3(astronaut.RootOffset()));
            const auto up=glm::normalize(feet);
            const auto side=glm::normalize(glm::cross(up,std::abs(up.x)<.9?glm::dvec3(1,0,0):glm::dvec3(0,0,1)));
            plants.Add(planet,feet+up*.82,glm::dmat3(side,up,glm::cross(side,up)),{.23,.86,.23});
        }
    }
    if(!session.Active() && !pilot.Active() && !fallingSuit.Active() && !HasUnattended() && !astronaut.headlamp &&
       remains.empty() && !condition.Dead())return;
    localPlayer={};
    // A hidden suit can still own a loose prop on another player's ship.
    const auto& cargo=surfaceVehicles[cargoSlot];
    if(cargo.cabinProp){
        localPlayer.prop=cargo.Snapshot();
        localPlayer.deckSpawn=cargo.deckSpawn;
        localPlayer.deckYaw=cargo.deckYaw;
    }
    if((!inStarSystem && !showBlackHole) || blackHoleJourney.inside || (interiorVehicle && !chase))return;
    localPlayer.system=inStarSystem?activeSystemTarget:0;
    localPlayer.inventory=astronaut.inventory;
    localPlayer.style=unsigned(astronaut.style);
    localPlayer.haircut=astronaut.Haircut(localPlayer.style);
    localPlayer.look=astronaut.look;
    localPlayer.weather=astronaut.weather;
    localPlayer.vitality=astronaut.vitality;
    localPlayer.outfit=astronaut.outfit;
    localPlayer.visorRaised=astronaut.visorRaised;
    if(astronaut.active || pilot.Active() || fallingSuit.Active() || driving)localPlayer.companion=CarriedCompanion();
    localPlayer.position=eye;
    if(!cargo.cabinProp)localPlayer.prop=cargo.Snapshot();
    localPlayer.prop.wornMods=astronaut.wornMods;
    // Use the existing occupant field for the owner of a carried prop.
    if(surfaceVehicles[cargoSlot].held){
        localPlayer.prop.driver=session.Self();
        localPlayer.propMotion=std::uint8_t(255.f*surfaceVehicles[cargoSlot].propMotion+.5f);
    }
    localPlayer.controls=vehicleControls;
    // The drive vector stays in hull space for both peers. Sample ambient air
    // and terrain at the ship, independently of the observer's own altitude.
    auto& ships=renderShips;
    SampleWorldShips(ships);
    const auto ownHull=pilot.Active()?ShipSnapshot():Multiplayer::ShipState{};
    session.AlignDockingView(ships,ownHull);
    // Chairs, crew and hulls share a single interpolated passenger snapshot.
    auto& visitors=renderVisitors;
    session.SampleVisitors(visitors,ships.size());
    if(inStarSystem){
        const auto hullContact=[&](const Multiplayer::ShipState& hull){
            if(hull.body<0 || Multiplayer::Station(hull.variant) ||
               !FleetCollision::Present(hull,activeSystemTarget,hull.body))return;
            ShipCollision::Parts(hull,[&](const auto& basis,const auto& box){
                plants.Add(hull.body,hull.position+basis*box.center,basis,box.half);
            });
        };
        if(pilot.Active())hullContact(ownHull);
        for(const auto& hull:ships)if(!pilot.Active() || hull.owner!=ownHull.owner)hullContact(hull);
        if(fallingSuit.Active())plants.Add(fallingSuit.body,fallingSuit.position,glm::dmat3(1),glm::dvec3(.36));
        for(const auto& guest:visitors){
            const auto& p=guest.pose;
            if(p.mode!=Multiplayer::Pose::Suit || p.system!=activeSystemTarget || p.body<0 || p.walking)continue;
            const glm::dmat3 axes(p.axes);
            plants.Add(p.body,p.position*Astronomy::metresPerAu+axes[1]*.82,axes,{.24,.87,.24});
        }
    }
    ShowRemains(eye,seatOffset);
    const auto sampledPlayers=visitors.size();
    const auto incomingDock=session.IncomingDock();
    const double gearNow=glfwGetTime();
    auto addShip=[&](const Multiplayer::Pose& pose,const glm::dvec3& center,glm::vec3 relative,
                     bool self,glm::vec3 thrust,float ramp,unsigned id){
        const bool aboard=&pose==&localPlayer;
        const auto* hull=aboard?&ownHull:nullptr;
        if(!hull)for(const auto& s:ships)if(s.owner==id){hull=&s;break;}
        const auto generation=session.ShipGeneration(id);
        glm::vec3 airVelocity{};
        float density=0,groundDistance=1.e6f,moisture=0;
        const bool moving=hull && !hull->grounded && glm::dot(hull->velocity,hull->velocity)>1.;
        if((pose.throttle>0 || moving || glm::dot(relative,relative)<1800.f*1800.f) && !Multiplayer::Station(pose.variant) &&
           pose.body>=0 && pose.body!=WormholeTransit::MouthBody && pose.body!=Multiplayer::StellarBody){
            const double distance=hull?glm::length(hull->position):glm::length(pose.position-center)*Astronomy::metresPerAu;
            const double radius=inStarSystem?starSystem.Planets()[pose.body].radiusEarth:
                InterstellarWorlds::Get(pose.body).radiusEarth;
            const double altitude=distance-radius*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
            // Render density is relative to 1.225 kg/m^3 at sea level.
            density=float(FlightPressure(pose.body)*ExplorerFlight::DensityFraction(altitude));
            if(pose.throttle>0 && altitude<30000. && distance>0)
                groundDistance=float(std::max(0.,distance-FlightSurface(pose.body,glm::normalize(pose.position-center))));
            if(moving && density>0 && distance>0){
                // ShipState and PlanetWeather both use the rotating planet frame.
                glm::vec3 wind{};
                const float nearView=aboard?1.f:1.f-glm::smoothstep(4000.f,5000.f,glm::length(relative));
                if(weatherEnabled && nearView>0 && altitude<16000. && (inStarSystem || pose.body==0)){
                    const auto sky=inStarSystem?starSystem.WeatherState(pose.body,simulationTime):
                                                blackHole.MillerWeather(simulationTime);
                    const glm::vec3 normal(hull->position/distance);
                    wind=sky.dustWind>0?sky.dustWind*glm::cross(glm::vec3(0,1,0),normal):
                                        PlanetWeather::SurfaceWind(sky,normal);
                    const float metres=float(altitude);
                    if(sky.climate.waterCycle && sky.parameters.w>0 && metres<13800.f &&
                       sky.ForecastAt(normal)!=Multiplayer::WeatherOverride::Clear){
                        // Conditions raises the rain ceiling above its observer. Sample the
                        // column at its base so the bank stays put as the ship climbs.
                        const auto column=PlanetWeather::Conditions(sky,normal,0.f,simulationTime);
                        if(glm::dot(column.wind,column.wind)>.001f)wind=column.wind;
                        const auto* live=sky.ObservationAt(normal);
                        const float precipitation=column.rain+column.snow;
                        const float cover=live?live->cloudCover:glm::smoothstep(.74f,.96f,column.humidity);
                        const float above=metres-column.groundMetres;
                        const float base=column.cloudBaseMetres>0?column.cloudBaseMetres:column.groundMetres+950.f;
                        // Match the low bank, precipitation and cirrus bands in Atmosphere.
                        const float bank=glm::smoothstep(base-350.f,base+200.f,metres)*
                                         (1.f-glm::smoothstep(base+1050.f,base+1800.f,metres));
                        const float rain=precipitation*(1.f-glm::smoothstep(1900.f,3400.f,above));
                        const float top=glm::mix(3400.f,12600.f,glm::smoothstep(.34f,.86f,column.rain));
                        const float tower=column.rain*(1.f-glm::smoothstep(.64f*top,top,metres));
                        const float ice=glm::smoothstep(7400.f,8600.f,metres)*(1.f-glm::smoothstep(11200.f,13800.f,metres));
                        const float cloud=std::max(bank,ice)*std::max(cover,precipitation);
                        // Humid air below the cloud base can condense in a
                        // loaded turn even when the ship is outside the bank.
                        const float humid=.82f*column.humidity*(1.f-glm::smoothstep(1800.f,4800.f,above));
                        moisture=nearView*glm::clamp(std::max({cloud,rain,tower,humid}),0.f,1.f);
                    }
                    wind*=nearView*(1.f-glm::smoothstep(12000.f,16000.f,metres));
                }
                airVelocity=glm::transpose(hull->axes)*(glm::vec3(hull->velocity)-wind);
                if(pose.throttle<=0 && moisture>.35f && altitude<30000.)
                    groundDistance=float(std::max(0.,distance-FlightSurface(pose.body,glm::normalize(pose.position-center))));
            }
        }
        auto sticks=aboard?flightSticks:glm::vec4(thrust.x,thrust.z,0,0)*pose.throttle;
        // Use the same interpolated sample for the controls and the fingers
        // holding them. A seated crew member can be at the helm before taking control.
        if(!aboard || !cabin.SeatedPilot()){
            for(size_t i=0;i<std::min(sampledPlayers,visitors.size());++i){
                const auto& rider=visitors[i].pose;
                if(rider.mode==Multiplayer::Pose::Suit && rider.walking==id+1 &&
                   !rider.ragdoll && (PilotSeat::NearSeat(rider.crew) ||
                   (Multiplayer::GrandYacht(pose.variant) && PilotSeat::NearSeat(rider.crew-GrandDeck::helmOffset)))){
                    sticks=rider.PilotSticks();
                    break;
                }
            }
        }
        ShipLifts lifts;
        if(!Multiplayer::Station(pose.variant)){
            for(size_t i=0;i<std::min(sampledPlayers,visitors.size());++i){
                const auto& rider=visitors[i].pose;
                if(rider.mode==Multiplayer::Pose::Suit && rider.walking==id+1)
                    lifts.Sample(rider.crew,{rider.rampFoot,rider.hatch});
            }
            if(aboard)lifts.Sample(pose.crew,cabin.inPortLift?
                glm::vec2(ShipDocking::Lift::signal+float(portLift.arriving),portLift.t):cabin.LiftSignal());
            if(aboard && cabin.pilotTransfer && cabin.seatTime>0)
                lifts.helmYaw[cabin.GrandSalon()?1:0]=cabin.PilotYaw();
        }
        float spin=0;
        bool tunnel=false;
        float gear=0;
        glm::vec2 shutters{};
        if(hull && id<landingGear.size()){
            // One local animation per hull, including remote and unoccupied ships.
            auto& motion=landingGear[id];
            const float goal=hull->gearUp && !hull->grounded?1.f:0.f;
            const float step=float(gearNow-motion.sampled)/ShipLandingGear::Duration(hull->variant,hull->fighter,hull->carrier);
            if(Multiplayer::GrandYacht(hull->variant)){
                const float elapsed=motion.sampled<0 || motion.generation!=generation?1.f:float(gearNow-motion.sampled);
                motion.shutters=GrandDeck::FridgeTravel(motion.shutters,hull->fridges,elapsed);
                shutters=glm::smoothstep(0.f,1.f,motion.shutters);
            }
            if(motion.sampled<0 || motion.generation!=generation || step>=1 || step<0)
                motion.retraction=goal;
            else motion.retraction+=glm::clamp(goal-motion.retraction,-step,step);
            motion.sampled=gearNow;motion.generation=generation;
            gear=motion.retraction; // Each actuator eases over its own phase window.
        }
        if(hull && hull->Moored() && !Multiplayer::Station(hull->variant)){
            spin=hull->rotor.Angle();
            lifts.stationFloor=ShipDocking::Ring(*hull);
            tunnel=true;
        }else if(pose.variant==Multiplayer::EnduranceHull || (hull && hull->floorDock) || (pose.hatch>=.999f && pose.ramp>=.999f)){
            if(hull){
                spin=hull->rotor.Angle();
                // Prefer the live local transform to its older network echo.
                tunnel=(!hull->carrier || ramp>=.999f) &&
                    (ShipDocking::Enclosed(*hull,ownHull) || std::any_of(ships.begin(),ships.end(),[&](const auto& peer){
                        return peer.owner!=ownHull.owner && ShipDocking::Enclosed(*hull,peer);
                    }));
            }
        }
        glm::vec4 swivel{};
        if(Multiplayer::GrandYacht(pose.variant)){
            if(aboard && cabin.GrandSalon() && cabin.passenger>=0 && cabin.passenger<GrandDeck::officeSeats)
                swivel[cabin.passenger]=cabin.swivel-GrandDeck::Facing(cabin.passenger);
            else if(aboard && cabin.GrandSalon() && cabin.seatTime>0 && cabin.departingChair>=0)
                swivel[cabin.departingChair]=cabin.ExitSwivel();
            // Hulls are appended after the sampled players. Passage can remove players.
            for(size_t i=0;i<std::min(sampledPlayers,visitors.size());++i){
                const auto& guest=visitors[i];
                if(guest.pose.mode!=Multiplayer::Pose::Suit)continue;
                const int seat=session.SeatOf(guest.id)-PassengerSeats::count;
                if(seat<0 || seat>=GrandDeck::officeSeats || session.SeatedShip(guest.id)!=id)continue;
                const auto forward=guest.pose.bones[AstronautMesh::Body][2];
                swivel[seat]=std::atan2(forward.x,forward.z)-GrandDeck::Facing(seat);
            }
        }
        // Use the same interpolated frame as the visible ship. Exterior
        // particles remain visible through windshields and open airlocks.
        if(weatherEnabled && !Multiplayer::Station(pose.variant) && glm::dot(relative,relative)<110.f*110.f){
            const auto room=[&](glm::vec3 low,glm::vec3 high){shelters.Add(relative,pose.axes,low,high);};
            const float width=Multiplayer::LuxuryTier(pose.variant)?LuxuryMesh::wall:
                ExplorerCabin::liningX+(pose.variant==Multiplayer::VigilHull?CombatDeck::wingBay:0.f);
            room({-width,ExplorerCabin::deck,ExplorerCabin::sill},{width,ExplorerCabin::ceiling,3.1f});
            if(pose.carrier){
                room({-2,CargoDeck::floor,CargoDeck::front},{2,3,ExplorerCabin::sill});
                room({-CargoDeck::halfWidth,CargoDeck::floor,CargoDeck::rear},{CargoDeck::halfWidth,6.6f,CargoDeck::front});
                const bool grand=Multiplayer::GrandYacht(pose.variant);
                const auto w=Wayfarer::Beam(grand);
                room({-w,ExplorerCabin::upperDeck,Wayfarer::stern},{w,ExplorerCabin::upperCeiling,Wayfarer::Bow(grand)});
                room({-.95f,ExplorerCabin::deck,-3.5f},{.95f,ExplorerCabin::upperDeck,-1.5f});
                if(grand){
                    for(const int d:{2,3,5,6}){
                        const auto& level=CruiseDeck::levels[d];
                        room({-level.width,level.floor,level.aft},{level.width,level.ceiling,level.fore});
                    }
                    for(float side:{-1.f,1.f}){
                        const float x=side*CruiseDeck::stairX;
                        room({x-CruiseDeck::stairHalf,CruiseDeck::levels[6].ceiling,CruiseDeck::top},
                             {x+CruiseDeck::stairHalf,CruiseDeck::levels[5].floor,CruiseDeck::bottom});
                    }
                    room({-GrandDeck::width,GrandDeck::floor,GrandDeck::origin-GrandDeck::aft},
                         {GrandDeck::width,GrandDeck::ceiling,GrandDeck::origin+GrandDeck::bulkhead});
                    room({-GrandDeck::bridgeWidth,GrandDeck::floor,GrandDeck::origin+GrandDeck::bulkhead},
                         {GrandDeck::bridgeWidth,GrandDeck::ceiling,GrandDeck::origin+GrandDeck::bow});
                    room({-1,ExplorerCabin::upperDeck,GrandDeck::origin-1},{1,GrandDeck::floor,GrandDeck::origin+1});
                }
            }
            if(tunnel && !pose.carrier)
                room({-1.2f,ExplorerCabin::deck,ExplorerCabin::edge},{1.2f,1.35f,ExplorerCabin::sill});
            if(pose.variant==Multiplayer::EnduranceHull){
                constexpr float r=RingDrive::radius;
                shelters.Add(relative,pose.axes,{-r,RingDrive::axisHeight-RingDrive::halfWidth,-r},
                    {r,RingDrive::axisHeight+RingDrive::halfWidth,r},r-RingDrive::deckHeight);
            }
        }
        if(Multiplayer::GrandYacht(pose.variant) && glm::dot(relative,relative)<45.f*45.f){
            const auto hullFrame=glm::translate(glm::mat4(1),relative)*glm::mat4(pose.axes);
            const unsigned generation=session.ShipGeneration(id);
            for(unsigned station=0;station<std::size(GrandDeck::stations);++station){
                const auto& game=GrandDeck::stations[station];
                const glm::vec3 mount(game.x,GrandDeck::floor,GrandDeck::origin+game.z);
                QueueGame(id,station,generation,glm::translate(hullFrame,mount));
            }
        }
        glm::vec3 hubTarget{};
        if(hull && hull->variant==Multiplayer::StationHub){
            if(const auto* target=HubDeck::Find(ships,HubTarget(id)))
                hubTarget=glm::vec3(HubCommand::Local(*hull,*target));
        }
        // Use the replicated, rotating body frame even when the viewer is
        // walking around another pilot's ship. No camera axes enter the gauges.
        HelmTelemetry::State instruments;
        if(hull && !Multiplayer::Station(pose.variant)){
            if(hull->body>=0 && hull->body!=WormholeTransit::MouthBody && hull->body!=Multiplayer::StellarBody){
                const double radius=aboard?pilot.radius:
                    (inStarSystem?starSystem.Planets()[hull->body].radiusEarth:InterstellarWorlds::Get(hull->body).radiusEarth)
                    *Astronomy::earthRadiusAu*Astronomy::metresPerAu;
                instruments=HelmTelemetry::Sample(hull->position,hull->axes,hull->velocity,radius);
            }
            instruments.powered=hull->powered!=0;
            if(Multiplayer::GrandYacht(hull->variant)){
                instruments.music=ClubPlayback(id);
                instruments.fuelKg=float(hull->fuel);
                instruments.ftl=hull->Warping();
                instruments.sealed=hull->GateSealed() && !hull->open && !hull->rampEnabled;
            }
        }
        astronaut.AddVisitor(pose,relative,self,thrust,density,groundDistance,ramp,sticks,
                             aboard && holographicSticks,lifts,ShipAllowed(id),spin,tunnel,swivel,
                             aboard?spaTv.Texture():0,gear,incomingDock.phase==Multiplayer::DockPhase::Requested && incomingDock.target==id,
                             hull && hull->shower,hubTarget,shutters,airVelocity,moisture,id,generation,
                             hull?hull->coating:AtmosphericFlight::Coating{},instruments);
    };
    const glm::mat3 view(glm::lookAt(glm::vec3(0),cameraFront,cameraUp));
    auto addLight=[&](const Multiplayer::Pose& player,glm::vec3 relative){
        if(player.mode==Multiplayer::Pose::Ship || !player.candela)return;
        glm::vec3 axis;
        if(player.mode==Multiplayer::Pose::Suit){
            // Combine the two lenses just ahead of the visor. Both the
            // emitter and its aim follow the interpolated helmet joint.
            auto head=glm::mat4(player.axes)*player.bones[AstronautMesh::Head];
            relative+=glm::vec3(head*glm::vec4(0,1.831f,.21f,1));
            axis=glm::vec3(head[2]-.20f*head[1]);
        }else if(player.mode==Multiplayer::Pose::Camera){
            relative+=player.axes*glm::vec3(-.48f,.22f,.10f);
            axis=player.axes*glm::vec3(.0613f,-.1736f,.9829f);
        }else return;
        if(glm::dot(axis,axis)>.001f)
            flashlights.push_back({view*relative,view*glm::normalize(axis),float(player.candela),player.adaptiveLamp!=0});
    };
    // The ship snapshot reuses these bytes for thrust. Set them on the
    // finished suit pose, before queuing its emissive mesh or sending it.
    const auto attachLamp=[&](glm::vec3 relative){
        localPlayer.candela=static_cast<std::uint16_t>(candela);
        localPlayer.adaptiveLamp=candela && flashlightAdaptive;
        if(candela)addLight(localPlayer,relative);
    };
    VisitorFrame frame;
    if(pilot.Active()){
        localPlayer.mode=Multiplayer::Pose::Ship;
        localPlayer.fighter=fighterHull;localPlayer.carrier=carrierHull;localPlayer.variant=shipVariant;
        if(cabin.walking && cabin.amenities.Busy() && !surfaceVehicles[cargoSlot].held)
            localPlayer.propMotion=cabin.amenities.Serving();
        localPlayer.body=pilot.body;
        localPlayer.axes=shipAxes;
        localPlayer.radial=glm::vec3(shipFrame*glm::normalize(pilot.position));
        localPlayer.throttle=pilot.throttle;
        const auto thrust=glm::vec3(glm::transpose(heading)*pilot.thrustDirection);
        if(session.Active())localPlayer.SetShipThrust(thrust);
        localPlayer.hatch=cabin.door;
        localPlayer.ramp=cabin.ramp;
        localPlayer.rampFoot=cabin.rampFoot;
        const bool seated=cabin.SeatedPilot() && !(cabin.seatTime>0 && cabin.leavingSeat);
        const bool firstPerson=cabin.walking && !cabin.helmSeated?!showCrew:(cockpitView || shipFocus);
        if(seated){
            localPlayer.crew=cabin.HelmPelvis();
            localPlayer.bones=Astronaut::PilotPose(flightSticks,glm::transpose(shipAxes)*gaze,1.f,astronaut.PilotRig(),cabin.suit.adultScale);
        }else{
            localPlayer.walking=1;
            localPlayer.crew=cabin.Pelvis();
            if(cabin.downed){
                localPlayer.bones=rescue.carrier<Multiplayer::MaxPlayers?rescue.deckPose:deckRagdoll.Bones();
            }else if(cabin.passenger>=0){
                localPlayer.bones=cabin.ChairPose(astronaut.PilotRig());
            }else{
                const auto inverse=glm::transpose(shipAxes*cabin.ring.Frame());
                localPlayer.bones=astronaut.evaMotion.Cabin(cabin,CabinFloating(),
                    inverse*ExplorerDrop::ViewAxes(cameraUp,cameraFront),inverse*cameraFront);
            }
            if(rescue.passenger<Multiplayer::MaxPlayers)astronaut.SupportCarry(localPlayer.bones);
        }
        auto anchor=seated?cabin.PilotAnchor():
            cabin.passenger>=0?cabin.ChairAnchor():glm::vec3(0,(cabin.downed || cabin.amenities.Sleeping())?
                0.f:cabin.suit.FootAnchor()*astronaut.evaMotion.DeckWeight(),0);
        if(!cabin.downed && !RescueBusy())
            cabin.AnimateCrew(localPlayer.bones,localPlayer.crew,anchor,flightSticks,astronaut.PilotRig());
        SuitPhysics::SizePose(localPlayer.bones,astronaut.style,anchor,astronaut.look);
        if(cabin.inPortLift){
            localPlayer.bones=astronaut.evaMotion.Flight();
            SuitPhysics::SizePose(localPlayer.bones,astronaut.style,{0,cabin.suit.FootAnchor(),0},astronaut.look);
            for(auto& bone:localPlayer.bones)bone=glm::mat4(cabin.portAxes)*bone;
        }else if(cabin.ring.aboard || cabin.ring.riding){
            for(auto& bone:localPlayer.bones)bone=glm::mat4(cabin.ring.Frame())*bone;
        }else if(RescueDeck())ApplySocialPose(&localPlayer.bones);
        // Track after gestures, seat blends and rotor transforms so local
        // visuals and remote suit snapshots share the same helmet pose.
        // In bed the camera can orbit independently of the supported head.
        if(!cabin.downed && !RescueBusy() && !cabin.BedView()){
            // The gunner looks at the armrest monitor even when the optic faces aft.
            const auto localGaze=GunnerView()?glm::normalize(glm::vec3(cabin.grand?0.f:.43f,-.05f,.64f)):glm::transpose(shipAxes)*gaze;
            SuitPhysics::TrackHead(localPlayer.bones,localGaze,astronaut.Helmeted());
            if(localPlayer.walking && cabin.amenities.Busy() && !surfaceVehicles[cargoSlot].held)
                cabin.amenities.RaiseHand(localPlayer.bones,astronaut.style,localPlayer.look);
        }else if(astronaut.Helmeted())SuitPhysics::SeatHelmet(localPlayer.bones);
        const auto center=ShipCenter(pilot.body,simulationTime);
        // The approach frame moves with the orbiting mouth. Use the final
        // seat/chase eye for projection and the hull centre for range.
        if(showShipMarkers && !shipFocus && !cabin.walking && !flight.active &&
           inStarSystem && starSystem.IsSolarSystem() && pilot.body==WormholeTransit::MouthBody &&
           !pilot.passage.Active())
            shipContacts.push_back({saturnTag,"Saturn wormhole",(center-eye)*Astronomy::metresPerAu,0.f});
        localPlayer.position=center+shipFrame*pilot.position/Astronomy::metresPerAu;
        // Keep the cockpit in metres. Subtracting two light-year coordinates loses the seat offset.
        addShip(localPlayer,center,-seatOffset,true,thrust,cargoRamp,ShipOwner());
        // Publish the occupant separately, even when piloting another player's ship.
        localPlayer.mode=Multiplayer::Pose::Suit;
        const auto relative=shipAxes*localPlayer.crew-seatOffset;
        if(crewGrip){UpdateEquipmentGrip();ShowParkedVehicle(eye,seatOffset);}
        attachLamp(relative);
        const auto lift=cabin.inPortLift?glm::vec2(ShipDocking::Lift::signal+float(portLift.arriving),portLift.t):cabin.LiftSignal();
        localPlayer.rampFoot=lift.x;
        localPlayer.hatch=lift.y;
        localPlayer.SetPilotSticks(cabin.walking && !PilotSeat::NearSeat(localPlayer.crew-cabin.HelmOffset())?glm::vec4(0):flightSticks);
        localPlayer.sleepSlot=cabin.SleepSlot();
        const bool holdingHands=socialStatus==Multiplayer::SocialStatus::Active && RescueDeck() &&
            session.SocialOf(session.Self()).action==Multiplayer::SocialAction::HoldHands;
        if(holdingHands)
            astronaut.AddCrew(localPlayer,relative,session.Self(),cabin.gravity?9.81f:0.f,firstPerson);
        else if(seated || showCrew || cargo.held || cabin.amenities.Serving() || cabin.gesture.Active() ||
                cabin.seatTime>0 || cabin.liftTime>0)
            astronaut.AddVisitor(localPlayer,relative,firstPerson);
        if(!session.Active() && !HasUnattended() && fighterView.practice.body<0 && !condition.Dead())return;
        localPlayer.walking=ShipOwner()<Multiplayer::MaxShips?std::uint8_t(ShipOwner()+1):0;
        localPlayer.rescuable=RescueDeck();
        localPlayer.ragdoll=cabin.walking && cabin.downed;
    }else if(fallingSuit.Active()){
        frame.Load(*this,fallingSuit.body);
        localPlayer.mode=Multiplayer::Pose::Suit;
        localPlayer.ragdoll=fallingSuit.downed;
        if(fallingSuit.downed){
            localPlayer.axes=glm::mat3(frame.rotation)*fallingSuit.ragdollAxes;
            localPlayer.bones=fallingSuit.ragdoll.Bones();
            if(astronaut.Helmeted())SuitPhysics::SeatHelmet(localPlayer.bones);
        }else{
            const auto& boots=fallingSuit.boots;
            localPlayer.axes=boots.Locked()?boots.view:ExplorerDrop::ViewAxes(cameraUp,cameraFront);
            const bool reclining=concourse.fixture>=0 && HubRooms::fixtures[concourse.fixture].Reclined();
            if(concourse.fixture>=0){
                const auto& fixture=HubRooms::fixtures[concourse.fixture];
                if(fixture.action==HubRooms::Action::Seat){
                    const auto facing=glm::vec3(HubDeck::Lift(fixture.facing,0));
                    const glm::vec3 up(0,1,0);
                    const auto right=glm::cross(up,facing);
                    localPlayer.bones=SeatedSuit::Pose(1,true);
                    const auto root=glm::translate(glm::mat4(glm::mat3(right,up,facing)),{0,-.60f,0});
                    for(auto& bone:localPlayer.bones)bone=root*bone;
                }else{
                    const HubRest bed(fixture,concourse.restSeconds,astronaut,concourse.bedPartner);
                    localPlayer.bones=bed.rest.RestPose(bed.scale,bed.surface);
                    for(auto& bone:localPlayer.bones)bone=glm::mat4(bed.frame)*bone;
                    localPlayer.sleepSlot=fixture.action==HubRooms::Action::Bed?concourse.bedSlot:0;
                }
            }else localPlayer.bones=astronaut.evaMotion.Exterior(boots,localPlayer.axes);
            if(!reclining)SuitPhysics::TrackHead(localPlayer.bones,glm::transpose(localPlayer.axes)*gaze,astronaut.Helmeted());
            else if(astronaut.Helmeted())SuitPhysics::SeatHelmet(localPlayer.bones);
        }
        SuitPhysics::SizePose(localPlayer.bones,astronaut.style,{0,fallingSuit.downed || concourse.fixture>=0?0.f:
            fallingSuit.boots.suit.FootAnchor()*fallingSuit.boots.Weight(),0},astronaut.look);
        localPlayer.position=frame.center+frame.rotation*fallingSuit.position/Astronomy::metresPerAu;
        // Keep the metre-scale pose independent of interstellar position precision.
        const auto relative=concourse.Inside() || concourse.InTransit()?
            glm::vec3((localPlayer.position-eye)*Astronomy::metresPerAu):
            suitChase.body==fallingSuit.body && !visorOnly?-suitChase.lastRay:-cameraUp*DropEyeOffset();
        if(crewGrip){UpdateEquipmentGrip();ShowParkedVehicle(eye,seatOffset);}
        attachLamp(relative);
        if(concourse.Inside() && !concourse.InTransit()){
            localPlayer.walking=std::uint8_t(concourse.hub+1);
            localPlayer.crew=glm::vec3(fallingSuit.boots.pelvis);
            localPlayer.rescuable=!concourse.InTransit() && !fallingSuit.downed;
        }
        if(concourse.Unhelmeted()){
            const auto floor=glm::vec3((localPlayer.position-eye)*Astronomy::metresPerAu)
                -cameraUp*float(fallingSuit.boots.pelvis.y);
            const auto side=glm::normalize(glm::cross(cameraUp,-floor));
            const glm::mat3 facing(side,cameraUp,glm::cross(side,cameraUp));
            const auto mirror=glm::translate(glm::mat4(1),floor)*glm::mat4(facing);
            astronaut.AddFittingModel(glm::rotate(mirror,concourse.turn,glm::vec3(0,1,0)),
                concourse.selection==1?AstronautMesh::Style::Woman:AstronautMesh::Style::Man,
                concourse.fitting==Concourse::Hair?concourse.haircut:astronaut.Haircut(concourse.selection));
        }else if(concourse.fitting==Concourse::CloseUp){
            auto preview=localPlayer;
            preview.weather={};
            const HubDeck::List items(concourse.kiosk,session.Active()?session.StationOwned():soloKit.owned);
            if(concourse.selection>=0 && concourse.selection<items.count){
                const auto& piece=StationShop::products[items.items[concourse.selection]];
                preview.outfit=std::uint8_t((preview.outfit&~piece.mask)|piece.bits);
                if(piece.visor!=StationShop::Visor::Keep)preview.visorRaised=piece.visor==StationShop::Visor::Open;
                if(piece.mask==1)preview.style=unsigned(piece.bits?AstronautMesh::Style::Woman:AstronautMesh::Style::Man);
            }
            preview.haircut=astronaut.Haircut(preview.style);
            preview.look[Appearance::Mode]=0;
            SuitPhysics::SeatHelmet(preview.bones);
            astronaut.AddVisitor(preview,relative);
        }else if((cabin.thirdPerson && !visorOnly) || cargo.held)
            astronaut.AddCrew(localPlayer,relative,Multiplayer::MaxPlayers,concourse.Inside()?9.81f:0.f,!cabin.thirdPerson || visorOnly);
    }else if(astronaut.active){
        astronaut.Export(localPlayer);
        attachLamp(astronaut.RootOffset());
        localPlayer.ragdoll=astronaut.Ragdoll();
        localPlayer.rescuable=RescueSurface();
    }
    else{
        const auto z=glm::normalize(cameraFront);
        auto x=glm::cross(cameraUp,z);
        if(glm::length(x)<.0001f)x=glm::cross(std::abs(z.x)<.9f?glm::vec3(1,0,0):glm::vec3(0,0,1),z);
        x=glm::normalize(x);
        localPlayer.axes=glm::mat3(x,glm::cross(z,x),z);
        localPlayer.mode=Multiplayer::Pose::Camera;
        localPlayer.candela=static_cast<std::uint16_t>(candela);
        localPlayer.adaptiveLamp=candela && flashlightAdaptive;
        // Vehicle drivers are drawn in the owner's vehicle frame. Send
        // their mount phase and steering instead of a second drifting suit.
        if(driving){
            localPlayer.crew=riderMotion;
            // A driving camera has no ship radial. Reuse those three
            // floats for the approach point without growing the packet.
            localPlayer.radial=riderOrigin;
        }
    }
    if(!session.Active() && !HasUnattended() && fighterView.practice.body<0 && !condition.Dead())return;
    // Send surface poses in rotating coordinates. Packet delay would
    // otherwise shift a stationary visitor by kilometres in solar space.
    int body=pilot.Active()?pilot.body:fallingSuit.Active()?fallingSuit.body:inStarSystem?starSystem.LandingBody():landed?landedPlanet:-1;
    if(body>=0){
        localPlayer.body=body;
        if(pilot.Active()){
            localPlayer.position=(pilot.position+heading*glm::dvec3(localPlayer.crew))/Astronomy::metresPerAu;
            localPlayer.axes=glm::mat3(heading);
        }else{
            frame.Load(*this,body);
            const auto inverse=glm::transpose(frame.rotation);
            localPlayer.position=fallingSuit.Active()?fallingSuit.position/Astronomy::metresPerAu:
                inverse*(localPlayer.position-frame.center);
            localPlayer.axes=glm::mat3(inverse)*localPlayer.axes;
            if(fallingSuit.Active() && !concourse.InTransit() && session.Active())Multiplayer::TrackEvaAirlock(localPlayer,ships);
        }
    }
    if(condition.Dead() && localPlayer.mode==Multiplayer::Pose::Suit && localPlayer.ragdoll){
        localPlayer.rescuable=0;
        lastBody=FallenCrew{localPlayer,postmortem,localPlayer.walking?session.ShipGeneration(localPlayer.walking-1):0};
    }
    if((astronaut.active || RescueDeck()) && !RescueBusy() && !shipFocus && session.Connected()){
        const auto nearby=RescueTarget();
        if(nearby<Multiplayer::MaxPlayers && nearby!=rescue.hinted)
            ShowStatusToast("Hold F   Carry "+session.PlayerName(nearby));
        rescue.hinted=nearby;
    }
    if(contextSearch.held)FindSurfacePad(ships,eye);
    const double focal=.5*height/std::tan(.5*glm::radians(double(fieldOfView)));
    ShowTransmittedShips(ships,eye,focal);
    ResolvePassengers(ships,visitors,true);
    for(auto& visitor:visitors){
        if(!ResolveVisitor(visitor.pose,frame))continue;
        const bool sameCabin=pilot.Active() && visitor.pose.mode==Multiplayer::Pose::Suit &&
                             visitor.pose.walking==ShipOwner()+1;
        const auto delta=sameCabin?glm::dvec3(shipAxes*visitor.pose.crew-seatOffset):
                                   (visitor.pose.position-eye)*Astronomy::metresPerAu;
        if(shipFocus && visitor.pose.mode==Multiplayer::Pose::Suit &&
           ((socialPanel.open && visitor.id==socialPanel.target) || visitor.id==rescue.target))
            interactionOffset=glm::vec3(delta)+cameraUp*.22f;
        const auto distance=glm::length(delta);
        // Linear snapshot blending can shrink a turning helmet or blend a
        // bare head into a new suit. Re-seat it before sampling either lamp.
        if(distance<350 && visitor.pose.mode==Multiplayer::Pose::Suit &&
           AstronautMesh::Helmeted(AstronautMesh::Style(visitor.pose.style),visitor.pose.look))
            SuitPhysics::SeatHelmet(visitor.pose.bones);
        // Even a player behind us can light the ground in front of us.
        if(distance<350)addLight(visitor.pose,glm::vec3(delta));
        if(visitor.pose.mode==Multiplayer::Pose::Ship){
            if(showShipMarkers && chase && visitor.id<Multiplayer::MaxShips){
                const auto& ship=visitor.pose;
                const int model=ship.carrier && !ship.variant?SpawnCatalog::Carrier:ship.fighter?SpawnCatalog::Fighter:
                    SpawnCatalog::VariantId(ship.variant);
                const bool practice=!session.Active() && visitor.id==Multiplayer::MaxShips-1;
                shipContacts.push_back({visitor.id,practice?(ship.fighter?"Practice Vesper":"Practice Explorer"):SpawnCatalog::ShipName(model),
                                        delta,ship.carrier?18.f:ship.variant==Multiplayer::EnduranceHull?40.f:5.f});
            }
            auto apparent=delta;
            if(visitor.pose.body==WormholeTransit::MouthBody){
                const auto local=(visitor.pose.position-frame.center)*Astronomy::metresPerAu;
                const auto eyeLocal=local-delta;
                constexpr double rim=WormholePhysics::ThroatRadiusKm*1000.;
                if(WormholeTransit::Intersect(eyeLocal,local,rim).half)continue;
                if(glm::length(eyeLocal)<rim+80000.)apparent=WormholeSightline::Approach(delta);
                if(!WormholeSightline::Fit(apparent,visitor.pose.axes,focal,visitor.pose.carrier!=0))continue;
            }else if(distance>=10000.)continue;
            addShip(visitor.pose,frame.center,glm::vec3(apparent),false,visitor.pose.ShipThrust(),visitor.cargoRamp,visitor.id);
        }else if(distance>.35 && distance<250 && glm::dot(delta,glm::dvec3(cameraFront))> -2)
            astronaut.AddCrew(visitor.pose,glm::vec3(delta),visitor.id,
                              sameCabin && !cabin.gravity?0.f:9.81f);
    }
    // Fit both hands to the same displayed snapshot, including for observers.
    if(session.Connected())astronaut.LinkHands(session);
}

void WindowManager::MeetPlayer(unsigned playerNumber){
    // Explicit chat rendezvous between ground suits stays on the same
    // planet. Never let a camera shortcut leave a suit, ship or station.
    const bool onFoot=astronaut.active && !driving && !eva.active && !pilot.Active() &&
        stationMode==StationMode::Off && (inStarSystem?starSystem.IsLanded():landed);
    if(InPlayerMode() && !(onFoot && playerNumber)){ShowStatusToast("Leave astronaut mode before using rendezvous");return;}
    if(session.SalePending()){ShowStatusToast("Wait for the sale to finish");return;}
    auto visitors=session.Visitors();
    if(quantumMode || blackHoleJourney.inside || (!inStarSystem && !showBlackHole)){
        ShowStatusToast("Meeting players is unavailable here");return;
    }
    auto target=std::find_if(visitors.begin(),visitors.end(),[&](const auto& p){
        return playerNumber?p.id+1==playerNumber:p.id>lastVisitor;
    });
    if(!playerNumber && target==visitors.end())target=visitors.begin();
    if(target==visitors.end()){ShowStatusToast("Player unavailable");return;}
    auto& peer=target->pose;
    const auto localPosition=peer.position;
    // A rendezvous must never skip a pressure door or a docking bridge.
    if(interiorVehicle){
        ShowStatusToast("Disembark before meeting another player");return;
    }
    const auto ships=session.Ships();
    if(peer.walking || peer.mode==Multiplayer::Pose::Ship ||
       std::any_of(ships.begin(),ships.end(),[&](const auto& s){return s.pilot==target->id;})){
        if(!playerNumber)lastVisitor=target->id;
        ShowStatusToast("Player aboard a ship   Board via the ramp or dock");return;
    }
    const int id=peer.system;
    const bool changeSystem=id!=(inStarSystem?activeSystemTarget:0);
    if(onFoot){
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        const double radius=(inStarSystem?starSystem.Planets()[body].radiusEarth:InterstellarWorlds::Get(body).radiusEarth)*
            Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        if(changeSystem || peer.body!=body || peer.mode!=Multiplayer::Pose::Suit ||
           glm::length(localPosition)*Astronomy::metresPerAu>radius+ExplorerFlight::terrainBand){
            ShowStatusToast("Choose a player on the same surface");return;
        }
    }
    if(changeSystem){
        if(!starSystemReady || !blackHoleReady ||
           (id!=-2 && id!=0 && !(id>=4 && id<=8) && Universe::StarIndex(id)<0 && !GalacticCores::IsCore(id))){
            ShowStatusToast("Destination unavailable");return;
        }
        SelectCatalogue(id);
        // Ctrl+J keeps normal system travel. Explicit /tp changes systems
        // immediately without resetting the host clock or other players.
        if(!playerNumber){
            if(BeginSystemFlight())ShowStatusToast("Press Ctrl+J again on arrival to meet player");
            return;
        }
        if(peer.body==WormholeTransit::MouthBody ? (id!=0 && id!=-2) :
           peer.body!=Multiplayer::StellarBody && peer.body>=(id==0?3:int(previewSystem.Planets().size()))){
            ShowStatusToast("Destination unavailable");return;
        }
        LeaveAstronaut();
        CancelSystemFlight();
        if(id==0){
            inStarSystem=false;showBlackHole=true;
            blackHole.InvalidateSky();blackHole.Update(simulationTime);
            scenePanel.SetCurrentSystemName("Gargantua system");
        }else{
            EnterSelectedSystem(false);
            scenePanel.SetCurrentSystemName(starSystem.Host().name);
        }
    }
    VisitorFrame frame;
    if(!ResolveVisitor(peer,frame)){ShowStatusToast("Destination unavailable");return;}
    lastVisitor=target->id;
    if(!changeSystem)LeaveAstronaut();
    CancelSystemFlight();starSystem.ReleaseCamera();
    followPlanet=followSelected=followSelectedRotation=followSpacecraft=landed=observerGravity=false;
    interiorVehicle=0;horizonReached=kerrObserverValid=false;pendingObserverProper=0;
    blackHoleJourney.Reset();navigationSelectionValid=false;wormholeCooldown=1.5f;
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    eye=peer.position+glm::dvec3(peer.axes[2]*4.f+peer.axes[1]*.45f)/Astronomy::metresPerAu;
    cameraFront=glm::normalize(-peer.axes[2]*4.f-peer.axes[1]*.45f);
    cameraUp=peer.axes[1];
    // A planet-relative visitor may be in orbit. Do not anchor the
    // rendezvous camera to the ground thousands of kilometres below them.
    const bool airborne=peer.body>=0 && peer.body!=WormholeTransit::MouthBody &&
        (OrbitalBody(peer.body) || glm::length(localPosition)*Astronomy::metresPerAu>
         (inStarSystem?starSystem.Planets()[peer.body].radiusEarth:InterstellarWorlds::Get(peer.body).radiusEarth)*
          Astronomy::earthRadiusAu*Astronomy::metresPerAu+ExplorerFlight::terrainBand);
    if(peer.body==WormholeTransit::MouthBody){
        eye=peer.position+glm::dvec3(peer.axes[1]*6.f-peer.axes[2]*24.f)/Astronomy::metresPerAu;
        cameraFront=glm::normalize(peer.axes[2]*24.f-peer.axes[1]*6.f);
    }else if(peer.body>=0 && !airborne){
        if(inStarSystem){starSystem.SelectPlanet(peer.body);starSystem.ToggleLanding(simulationTime,cameraFront,cameraUp);}
        else{selectedTarget=peer.body+1;ToggleLanding();}
        if(inStarSystem?starSystem.IsLanded():landed){
            // Landing initially faces the local horizon and clears dive depth.
            // Recover the target depth in the rotating frame, clamped by the seabed.
            const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
            const double descent=(anchor.radiusAu-glm::length(localPosition))*Astronomy::metresPerAu;
            if(descent>0 && LandingWater()>0){
                if(inStarSystem)starSystem.MoveOnSurface({},descent,cameraFront,cameraUp);
                else MoveOnPlanetSurface({},descent);
            }
            auto toward=glm::vec3((peer.position-eye)*Astronomy::metresPerAu);
            toward-=cameraUp*glm::dot(cameraUp,toward);
            if(glm::length(toward)>.01f)cameraFront=glm::normalize(toward);
            if(onFoot)ToggleAstronaut();
        }
    }
    sceneCacheValid=idleFrame=false;
    SyncCameraAngles();RefreshPanel();UpdateTitle();
    ShowStatusToast("Meeting "+session.PlayerName(target->id));
}

void WindowManager::UpdateConsole(HANDLE output){
#ifdef _WIN32
    const double now=glfwGetTime();
    if(now<nextConsoleTime)return;
    nextConsoleTime=now+.25;
    const auto position=inStarSystem?starSystem.camera:cameraPos;
    std::ostringstream player;
    player<<std::setprecision(9)<<"Player position ("<<position.x<<", "<<position.y<<", "<<position.z
          <<")  "<<std::setprecision(3)<<"Front ("<<cameraFront.x<<", "<<cameraFront.y<<", "<<cameraFront.z<<")";
    if(session.DirectHost() && consolePort!=session.BoundPort()){
        const auto addresses=session.LocalAddresses();
        consoleLan=addresses.empty()?"":addresses.front();
        consolePort=session.BoundPort();
    }
    std::vector<std::string> rows{player.str()};
    if(session.Active())rows.push_back("Server  "+session.Status()+(session.DirectHost()?"  UDP + TCP  "+consoleLan:""));
    if(session.DirectHost() && !consoleInternet.empty())rows.push_back("Internet  "+consoleInternet);
    console.Refresh(output,session,simulationTime,std::move(rows));
#endif
}

void WindowManager::UpdateInteractive(){
    if(lastFrameTime<0)lastFrameTime=glfwGetTime();
    glfwPollEvents();
    if(isClosed())return;
    const double now=glfwGetTime();
    const float elapsed=float(now-lastFrameTime);
    lastFrameTime=now;
    RenderFrame(elapsed);
    UpdateConsole(GetStdHandle(STD_OUTPUT_HANDLE));
    engineMenu.Update(elapsed,!mainMenu.Visible() && !mouseCaptured && !zoomDragging && !InteractionView() && !EditingText());
}

void WindowManager::Update(float& dT) {
    glfwPollEvents();
    RenderFrame(dT);
}

void WindowManager::RenderFrame(float dT) {
    EarthExcavation::World().SetMultiplayer(session.Active());
    astronaut.outfit=StationOutfit();
    const float pace=StrideScale();
    astronaut.SetStrideScale(pace);
    cabin.suit.strideScale=pace;
    fallingSuit.boots.suit.strideScale=pace;
    // Ctrl retains its vertical thrust / dive role away from a walking surface.
    const bool onFoot=isFocused && !EditingText() && !engineMenu.Open() && !mainMenu.Visible() &&
                      !suitFlight && !shipFocus && !contextSearch.held && InPlayerMode();
    const bool low=onFoot && (glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS ||
                              glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS);
    const bool quiet=onFoot && engineMenu.bindings.Get(window,GLFW_KEY_GRAVE_ACCENT)==GLFW_PRESS;
    astronaut.SetStance(low,quiet);
    for(auto* gait:{&cabin.suit,&fallingSuit.boots.suit}){
        gait->style=astronaut.style;
        gait->SetMovement(astronaut.look,low,quiet);
    }
    packThrust=0;
    packDrive={};
    packAcceleration=0;
    boardingBlend=std::max(0.f,boardingBlend-dT/.38f);
    if (isClosed()) return;
    if(shipNameEditor.Open() && (!ShipNameEditorValid() || propImport.model || spawnMenu.open))shipNameEditor={};
    performanceGraph.Sample(dT,performanceGraph.visible && session.Client()?session.PingMs(session.Self()):-1);
    if(!FreeSpaceCamera())cameraLift={};
    navigationPanel.Poll();
    if(auroraMode==AuroraMode::Live && weatherInternetAllowed)UpdateAurora(false);
    if(liveWeather && weatherInternetAllowed && weatherEnabled)UpdateLiveWeather(false);
    const double previousTime=simulationTime;
    if(session.Active()){
        if(mainMenu.Visible() || quantumMode)localPlayer.mode=Multiplayer::Pose::Hidden;
        const bool connected=session.Connected();
        session.PublishCompanion(companionMotion.loose?companionMotion.pose:Multiplayer::CompanionPose{});
        session.Tick(localPlayer,simulationTime,timeRateIndex,simulationPlaying);
        ApplySales();
        for(const auto& event:session.ConsumeHits())ApplyGameHit(event);
        if(connected!=session.Connected()){
            onlineKit={};
            UpdatePlaybackControls();
            RefreshPanel();
            UpdateTitle();
        }
        if(chatRevision!=session.ChatRevision()){
            chatRevision=session.ChatRevision();chatUntil=glfwGetTime()+9;
        }
    }
    auto forecast=session.Active()?session.Weather():Multiplayer::WeatherOverride{};
    if(forecast.system!=(inStarSystem?activeSystemTarget:0))forecast={};
    if(forecast.mode!=localForecast.mode || forecast.body!=localForecast.body ||
       forecast.system!=localForecast.system || forecast.center!=localForecast.center){
        localForecast=forecast;
        starSystem.SetForecast(inStarSystem?forecast:Multiplayer::WeatherOverride{});
        blackHole.SetForecast(inStarSystem?Multiplayer::WeatherOverride{}:forecast);
        sceneCacheValid=false;
    }
    if(spaTv.Active()){
        const bool onYacht=pilot.Active() && Multiplayer::GrandYacht(shipVariant) && ShipAllowed(ShipOwner()) &&
            !mainMenu.Visible() && !quantumMode &&
            (!cabin.walking || cabin.Inside() || (cabin.CargoFloor(cabin.feet) && cabin.feet.y>=CargoDeck::rear));
        bool visible=onYacht && cabin.GrandSalon() && GrandDeck::InSpa(cabin.feet);
        if(visible && !cabin.thirdPerson && cabin.seatTime<=0){
            // Keep the clock and audio running even when the whole screen
            // is behind the viewer. Only the capture and upload can sleep.
            const auto look=glm::transpose(shipAxes)*cameraFront;
            const float extent=.5f*GrandDeck::tvWidth*(std::abs(look.x)+std::abs(look.y)*9.f/16.f);
            visible=glm::dot(GrandDeck::television-cabin.Eye(),look)+extent>=0;
        }
        if(spaTv.Tick(session,onYacht?ShipOwner():~0u,visible))sceneCacheValid=false;
    }
    UpdateReaders();
    SyncProps();
    PollPropImport();
    int fullWidth,fullHeight,logicalWidth,logicalHeight;
    glfwGetFramebufferSize(window,&fullWidth,&fullHeight);
    glfwGetWindowSize(window,&logicalWidth,&logicalHeight);
    const bool minimized=fullWidth<=0 || fullHeight<=0 || logicalWidth<=0;
    // A shared clock keeps running while the host is minimized or in another scene.
    const bool live=WorldClockLocked();
    if(live)WorldClock::RequireRunning(timeRateIndex,simulationPlaying);
    if(simulationPlaying && !(session.Client() && session.Connected()) &&
       (live || (!minimized && !mainMenu.Visible() && !quantumMode)))
        simulationTime+=static_cast<double>(dT)*WorldClock::rates[timeRateIndex];
    if(simulationPlaying)AdvanceRemains(simulationTime-previousTime);
    if (minimized) {
        environmentAudio.Set({});
        lastAudioTime=simulationTime;
        audioVelocity=glm::vec3(0);
        return;
    }
    const int sceneWidth=fullWidth-scenePanel.Width()*fullWidth/logicalWidth;
    glViewport(0,0,glm::max(1,sceneWidth),fullHeight);
    if (mainMenu.Visible() || propImport.restoreHome) {
        UpdateEnvironmentalAudio(dT,simulationTime);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glClearColor(.005f,.01f,.02f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        if(propImport.model)RenderSpeedToast();
        PresentFrame(window); return;
    }
    if(!quantumMode){if(blackHole.SetSkyRefreshDeferred(zoomDragging))sceneCacheValid=false;SyncCameraMagnitude();}
    if (quantumMode) {
        UpdateEnvironmentalAudio(dT,simulationTime);
        ProcessCamera(window,dT);
        idleFrame=false;
        if (quantumPlaying) quantum.Advance(glm::min(static_cast<double>(dT),.1)*quantumRates[quantumRateIndex]);
        titleUpdateElapsed+=dT;
        if (titleUpdateElapsed>=.2f) { RefreshPanel(); UpdateTitle(); titleUpdateElapsed=0; }
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glClearColor(0.0f,0.0f,0.0f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        quantum.Render(sceneWidth,fullHeight,fieldOfView,cameraPos,cameraFront,cameraUp);
        if(propImport.model)RenderSpeedToast();
        PresentFrame(window); return;
    }
    const auto previousFlightCamera=inStarSystem?starSystem.camera:cameraPos;
    const bool falling = observerGravity;
    UpdateObserver(previousTime,dT);
    if (blackHoleReady && showBlackHole && !inStarSystem && (glm::length(cameraPos)<20000 || interiorVehicle || followSpacecraft || eva.active)){
        glm::dvec3 thrustAxis{};
        if(AtStationHelm() && isFocused && !EditingText() && !engineMenu.Open()){
            auto held=[&](int key){return engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.f:0.f;};
            const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
            thrustAxis=cameraFront*(held(GLFW_KEY_W)-held(GLFW_KEY_S))+right*(held(GLFW_KEY_D)-held(GLFW_KEY_A));
        }
        blackHole.Update(simulationTime,thrustAxis,shipPower);
        for(int i=0;i<2;++i){
            auto& berth=blackHole.berths[i];
            if(!berth.controlled)continue;
            glm::dvec3 translation{};
            const bool here=interiorVehicle==i+2;
            if(here && isFocused && !EditingText() && !engineMenu.Open() && !mainMenu.Visible()){
                auto held=[&](int key){return engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.:0.;};
                translation={held(GLFW_KEY_A)-(held(GLFW_KEY_LEFT_ALT)||held(GLFW_KEY_RIGHT_ALT)?0.:held(GLFW_KEY_D)),
                             double(SuitLift()),held(GLFW_KEY_W)-held(GLFW_KEY_S)};
            }
            berth.Advance(translation,dT,shipPower);
            if(here && glfwGetTime()>=nextFlightStatus){
                nextFlightStatus=glfwGetTime()+.25;
                std::ostringstream info;
                info<<"Ranger "<<i+1<<"   "<<std::fixed<<std::setprecision(1)<<glm::length(berth.offset)<<" m   "
                    <<glm::length(berth.speed)<<" m/s   "<<(berth.phase==RangerBerth::Latched?"Alt+D release":
                    berth.phase==RangerBerth::Releasing?"Clearing ring":berth.phase==RangerBerth::Capturing?
                    "Aligning with collar":"WASD   Space / Ctrl   Alt+D dock within 16 m");
                ShowStatusToast(info.str());
            }
        }
    }
    if(interiorVehicle){
        const auto pose=blackHole.CockpitPose(interiorVehicle,simulationTime);
        cameraFront=glm::normalize(glm::vec3(pose.rotation*glm::transpose(lastCabinRotation)*glm::dvec3(cameraFront)));
        cameraUp=StationEva()?glm::normalize(glm::vec3(pose.rotation*glm::transpose(lastCabinRotation)*glm::dvec3(cameraUp))):
            glm::vec3(pose.rotation[1]);
        if(!StationEva() && std::abs(glm::dot(cameraFront,cameraUp))>.999f)cameraFront=-glm::vec3(pose.rotation[2]);
        cameraPos=pose.position;lastCabinRotation=pose.rotation;
        if(stationMode==StationMode::Chase && !shipFocus)
            cameraPos=blackHole.SpacecraftPosition()-glm::dvec3(cameraFront)*(184./Astronomy::metresPerAu);
    }
    if (inStarSystem) starSystem.Update(simulationTime,cameraFront,cameraUp);
    if (showBlackHole && followPlanet) {
        const auto planetPosition = BlackHole::PlanetPosition(simulationTime);
        cameraPos += planetPosition - lastPlanetPosition;
        lastPlanetPosition = planetPosition;
    }
    if (showBlackHole && followSpacecraft) {
        const auto craftPosition = blackHole.SpacecraftPosition();
        cameraPos += craftPosition - lastSpacecraftPosition;
        lastSpacecraftPosition = craftPosition;
    }
    if (showBlackHole && followSelected) {
        const auto position = blackHole.ResolveTarget(followingTarget, simulationTime).position;
        if (followSelectedRotation) {
            const auto rotation=FollowRotation(followingTarget);
            auto precisePosition=glm::dvec3(cameraPos);
            CameraMotion::Carry(precisePosition,cameraFront,cameraUp,glm::dvec3(lastSelectedPosition),
                glm::dvec3(position),rotation*glm::transpose(lastSelectedRotation));
            cameraPos=precisePosition;
            lastSelectedRotation=rotation;
        } else cameraPos += position - lastSelectedPosition;
        lastSelectedPosition = position;
    }
    // Remove scripted orbital carry from the velocity heard near a planet.
    // In free fall include the observer displacement applied this frame.
    const bool audioSystem=inStarSystem;
    const int audioTarget=activeSystemTarget;
    const auto carriedPosition=inStarSystem?starSystem.camera:cameraPos;
    const auto motionOrigin=falling?previousFlightCamera:carriedPosition;
    if(astronaut.active && !eva.active && !(inStarSystem?starSystem.IsLanded():landed))LeaveAstronaut();
    if(!InPlayerMode() && (inStarSystem?starSystem.IsLanded():landed)){
        const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
        const double datum=LandingDatum();
        PrepareExcavations(LandingSite(),anchor.direction,datum,anchor.radiusAu*Astronomy::metresPerAu-datum);
    }
    if(flight.active && !flight.Piloted() && cameraLift.Axis(glfwGetTime()))CancelSystemFlight();
    const bool travelling=flight.active;
    const float physicalStep=glm::clamp(dT,0.f,.1f);
    astronaut.panelGesture.Advance(physicalStep);
    stationGesture.Advance(physicalStep);
    SyncShip();
    if(slalom.phase!=ShrikeSlalom::Phase::Idle && (!SlalomAvailable() || pilot.body!=slalom.body))slalom={};
    EnforceCrewAccess();
    SyncRescue(physicalStep);
    SyncSocial(physicalStep);
    AdvanceCompanion(glfwGetTime());
    StepCompanion(physicalStep);
    VehicleAnimalImpact(physicalStep);
    UpdateVehicles(physicalStep);
    const int handModel=HandViewModel();
    if(catalogue.open){
        const auto& item=surfaceVehicles[cargoSlot];
        if(!item.held || !PickupMesh::Catalogue(item.model) || !CanHandleEquipment() ||
           mainMenu.Visible() || engineMenu.Open() || session.SalePending())ReadCatalogue(false);
        else catalogue.Advance(physicalStep);
    }
    miningCooldown=std::max(0.f,miningCooldown-physicalStep);
    if(handModel!=PickupMesh::Id(PickupMesh::Kind::Miner) || !isFocused || !mouseCaptured ||
       EditingText() || InteractionView() || shipFocus || placement.Active() || astronaut.Ragdoll() ||
       zoomDragging || engineMenu.Open() || mainMenu.Visible() || !CanMineGround() ||
       glfwGetMouseButton(window,GLFW_MOUSE_BUTTON_LEFT)!=GLFW_PRESS)miningHeld=false;
    if(!miningHeld || miningCooldown<.13f)miningBeam=false;
    if(modPanel.Open() && modPanel.model!=handModel)SetInventoryOpen(false);
    astronaut.pickupView.Advance(handModel,mouseCaptured && !InteractionView() && !EditingText() &&
        !placement.Active() && !zoomDragging && !engineMenu.Open() && !mainMenu.Visible(),dT);
    astronaut.pickupView.zoom=PickupMesh::Wardrobe::Supports(handModel) &&
        GearMods::Kit(handModel,surfaceVehicles[cargoSlot].modMask).glass>=2;
    if(starSystem.HoldingAnimal() && !CanHoldAnimal())starSystem.AnimalGrip(-1,{});
    // Remote hulls already carry their velocities. Only locally simulated
    // ships need a pre-step pose for the suit's swept collision test.
    previousEvaShips.clear();
    if(fallingSuit.Active() && physicalStep>0){
        for(unsigned slot=0;slot<unattended.size();++slot){
            const auto& hull=unattended[slot];
            if(hull.body!=fallingSuit.body || hull.pilot!=Multiplayer::MaxPlayers)continue;
            previousEvaShips.push_back(hull);
            previousEvaShips.back().owner=LocalShipId(slot);
        }
    }
    AdvanceUnattended(physicalStep);
    if(travelling){
        // The course transports the hull. Preserve the player's gaze in deck
        // coordinates even through the reference-system handover and arrival.
        const bool aboard=flight.Piloted() && pilot.Active() && !replica;
        if(aboard)UpdatePassenger();
        const auto deckInverse=glm::transpose(shipAxes*cabin.ring.Frame());
        const auto look=deckInverse*cameraFront,up=deckInverse*cameraUp;
        if(aboard){
            cabin.Animate(physicalStep);
            if(shipVariant==Multiplayer::EnduranceHull)cabin.ring.drive.Advance(physicalStep);
        }
        AdvanceSystemFlight(dT);
        if(aboard && flight.Piloted() && flight.drive==SystemFlight::Drive::FTL && session.Connected())
            session.PublishWarp(ShipOwner(),float(flight.WarpEnvelope()));
        if(aboard && cabin.walking && pilot.Active()){
            const auto basis=shipAxes*cabin.ring.Frame();
            cameraFront=glm::normalize(basis*look);
            cameraUp=CabinFloating()?glm::normalize(basis*up):basis[1];
            fieldOfView=cabin.helmSeated?(cockpitView?73.f:54.f):68.f;
            const auto down=[&](int key){return isFocused && !EditingText() && !engineMenu.Open() &&
                !shipFocus && !inventoryOpen && engineMenu.bindings.Get(window,key)==GLFW_PRESS;};
            const glm::vec2 input(down(GLFW_KEY_D)-down(GLFW_KEY_A),down(GLFW_KEY_W)-down(GLFW_KEY_S));
            RefreshGravitySource();
            WalkShip(physicalStep,input,down(GLFW_KEY_LEFT_SHIFT) || down(GLFW_KEY_RIGHT_SHIFT));
            if(!cabin.helmSeated)
                (inStarSystem?starSystem.camera:cameraPos)+=glm::dvec3(shipAxes*cabin.Eye())/Astronomy::metresPerAu;
        }
    }
    else if(pilot.Active()){
        const auto before=pilot.position;
        if(PassengerWarping())passengerWarp.elapsed+=float(physicalStep);
        FlyShip(physicalStep);
        if(pilot.Active() && !replica){
            TransitShip(before,previousTime,physicalStep);
            if(slalom.Running()){
                if(SlalomAvailable())slalom.Advance(pilot,before,physicalStep);
                else slalom={};
            }
            Mine(physicalStep);
            PublishShip();
            FollowCargo();
            UpdateFighter(physicalStep);
        }else if(pilot.Active() && GunnerSeat()){
            // A remote gunner submits aim only. The pilot retains the
            // flight simulation, ship publication and forward weapons.
            UpdateFighter(physicalStep);
        }
    }
    else if(fallingSuit.Active())AdvanceDrop(physicalStep,previousEvaShips);
    else if(driving){ /* The chase camera follows the vehicle in UpdateVehicles. */ }
    else if(eva.active || stationMode==StationMode::Walking){
        auto held=[&](int key){return isFocused && !shipFocus && !EditingText() && !engineMenu.Open() && engineMenu.bindings.Get(window,key)==GLFW_PRESS?1.f:0.f;};
        WalkEndurance({held(GLFW_KEY_D)-held(GLFW_KEY_A),held(GLFW_KEY_W)-held(GLFW_KEY_S)},dT,
            held(GLFW_KEY_LEFT_SHIFT) || held(GLFW_KEY_RIGHT_SHIFT));
    }
    else{
        if(!astronaut.Carried()){
            if(astronaut.active && (astronaut.Ragdoll() || shipFocus))MoveAstronaut({},false,physicalStep);
            else ProcessCamera(window, dT);
        }
        if(astronaut.active && !astronaut.Ragdoll() && !InteractionView())BoardNearby(false);
        UpdateBlackHoleJourney(previousFlightCamera,dT);
        UpdateWormholeTransit(previousFlightCamera,previousTime,dT);
        UpdateNearbySystem();
    }
    packGas.Advance(MeteringPack(),packAcceleration*physicalStep,physicalStep);
    if(simulationPlaying)UpdateHubBatteries();
    astronaut.evaMotion.Advance(dT,packDrive,packThrust,evaTurn.rollRate);
    UpdateNavigationAnchor();
    // Advance deck-relative physics exactly once, after the hull's movement.
    UpdateCargoTransforms(physicalStep);
    if(simulationPlaying && InPlayerMode() && !mainMenu.Visible() && !minimized)
        UpdateCondition(physicalStep);
    UpdateSuitFinish(simulationPlaying?physicalStep:0.f);
    if(travelling || audioSystem!=inStarSystem || audioTarget!=activeSystemTarget){
        audioVelocity=glm::vec3(0);
        audioSampleElapsed=.08f;
        lastAudioTime=simulationTime;
        UpdateEnvironmentalAudio(dT,previousTime);
    }else{
        const auto motionEnd=inStarSystem?starSystem.camera:cameraPos;
        auto soundMotion=motionEnd-motionOrigin;
        if(astronaut.active && dT>0 && glm::length(soundMotion)*Astronomy::metresPerAu>5*dT)
            soundMotion=glm::normalize(soundMotion)*(astronaut.Speed()*double(dT)/Astronomy::metresPerAu);
        UpdateEnvironmentalAudio(dT,previousTime,soundMotion);
    }
    if(!falling){
        if(inStarSystem)cameraClockRate=starSystem.ObserverClockRate(simulationTime);
        else if(showBlackHole){
            glm::dvec3 velocity(0);
            if(interiorVehicle)velocity=blackHole.CockpitPose(interiorVehicle,simulationTime).velocity;
            else if(landed){
                velocity=(BlackHole::PlanetPosition(simulationTime+.5,landedPlanet)-BlackHole::PlanetPosition(simulationTime-.5,landedPlanet));
                velocity+=(BlackHole::PlanetRotationDouble(simulationTime+.5,landedPlanet)
                    -BlackHole::PlanetRotationDouble(simulationTime-.5,landedPlanet))*(planetLanding.direction*planetLanding.radiusAu);
            }else if(followSpacecraft || (followSelected && followingTarget==9)){
                // Close following shares the craft's physical coordinate velocity.
                velocity=blackHole.SpacecraftVelocity();
            }
            cameraClockRate=blackHole.ObserverClockRate(cameraPos,simulationTime,velocity);
        }else cameraClockRate=1;
        if(showBlackHole && kerrObserverValid && horizonReached && observerSpin==blackHole.Spin() && observerCharge==blackHole.Charge()
            && glm::length(cameraPos-InterstellarWorlds::Orientation()*kerrObserver.state.position)<1e-9)
            cameraClockRate=1/KerrSpacetime::ObserverTimeComponent(kerrObserver,BlackHole::HorizonRadius(),observerSpin,observerCharge);
        if(simulationTime>previousTime)localTime+=(simulationTime-previousTime)*cameraClockRate;
    }
    titleUpdateElapsed += dT;
    if (titleUpdateElapsed >= 0.2f) {
        UpdateTitle();
        RefreshPanel();
        titleUpdateElapsed = 0.0f;
    }

    int framebufferWidth, framebufferHeight;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    framebufferWidth=sceneWidth;
    if (framebufferWidth == 0 || framebufferHeight == 0) {
        return;
    }

    // Only the view is pulled behind the suit. Keep simulation, orbital
    // carry and movement on the precise surface anchor between frames.
    struct RestoreView {
        glm::dvec3& position;glm::vec3& direction;
        glm::dvec3 original;glm::vec3 look,up;
        float& fov;float originalFov;
        ~RestoreView(){position=original;direction=look;WindowManager::cameraUp=up;fov=originalFov;}
    };
    auto& eye=inStarSystem?starSystem.camera:cameraPos;
    RestoreView restore{eye,cameraFront,eye,cameraFront,cameraUp,fieldOfView,fieldOfView};
    float millerDepth=inStarSystem?0.f:static_cast<float>(DepthBelowWater());
    // RestoreView below restores the player's FOV, and Follow never needs to
    // modify the saved V-key preference to temporarily place the eye in the suit.
    const bool inspect=InteractionView();
    if(inspect && (astronaut.active || fallingSuit.Active()))fieldOfView=73.f;
    glm::vec3 dropBoom(0);
    visorOnly=inspect && fallingSuit.Active();
    if(fallingSuit.Active() && concourse.Unhelmeted()){
        // Back into the open aisle on the visitor's side of the display.
        // Pan to leave room for the menu without moving through the pod.
        const auto& boots=fallingSuit.boots;
        const auto axis=HubDeck::axes[concourse.kiosk];
        const bool outside=glm::dot(HubDeck::Flat(boots.pelvis),axis)>=HubDeck::shops;
        const auto back=boots.view*glm::vec3(HubDeck::Lift(outside?axis:-axis,0));
        const float aspect=float(framebufferWidth)/float(framebufferHeight);
        const auto side=glm::cross(cameraUp,back);
        const bool hair=concourse.fitting==Concourse::Hair;
        const double distance=hair?1.13:3.82;
        const double height=(hair?1.695:.94)*boots.suit.adultScale;
        const float halfHeight=std::max(.246f,.289f/aspect);
        fieldOfView=hair?glm::degrees(2.f*std::atan(halfHeight/float(distance))):35.f;
        eye+=(glm::dvec3(back)*distance+glm::dvec3(cameraUp)*(height-boots.pelvis.y-DropEyeOffset()))/Astronomy::metresPerAu;
        const float pan=hair?.48f*halfHeight*aspect/float(distance):.154f*aspect;
        cameraFront=glm::normalize(-back-side*std::min(.48f,pan));
    }else if(fallingSuit.Active() && concourse.fitting){
        // Keep the live gait and head aimed at the fitting mirror. Only
        // this frame's eye is reversed, preserving the player's mouse look.
        const auto& boots=fallingSuit.boots;
        const auto forward=boots.view*glm::vec3(HubDeck::Lift(glm::dvec2(boots.suit.Facing()),0));
        const auto right=glm::cross(cameraUp,forward);
        const float aspect=float(framebufferWidth)/float(framebufferHeight);
        const float scale=AstronautMesh::Scale(astronaut.style,astronaut.look);
        // Hold the lens outside the display case, even on diagonal approaches.
        const auto offset=forward-right*std::min(.46f,.179f*aspect);
        const auto delta=glm::transpose(glm::dmat3(boots.view))*glm::dvec3(offset);
        const auto fraction=HubDeck::Camera(boots.pelvis,delta,concourse.liftSeconds,concourse.liftCar);
        const float distance=std::max(.48f,float(fraction));
        const auto target=offset*(distance*scale);
        fieldOfView=glm::degrees(2.f*std::atan(.352f/distance));
        eye+=glm::dvec3(target+cameraUp*(scale*1.658f-float(boots.pelvis.y)-DropEyeOffset()))/Astronomy::metresPerAu;
        cameraFront=glm::normalize(-offset-right*(std::min(.47f,.163f*aspect)/distance));
    }else if(fallingSuit.Active() && concourse.kiosk>=0 && concourse.kiosk!=HubCommand::panel &&
             framebufferWidth>=framebufferHeight*1.15f){
        const auto& boots=fallingSuit.boots;
        const auto shop=HubDeck::axes[concourse.kiosk]*HubDeck::shops;
        // Frame the actual showroom from its clear inside aisle. This is a
        // local camera only, the network pose stays at the player's feet.
        const auto dir=HubDeck::axes[concourse.kiosk];
        const auto aisle=shop-dir*5.65;
        const auto move=HubDeck::Lift(aisle-HubDeck::Flat(boots.pelvis),1.54-boots.pelvis.y-DropEyeOffset());
        eye+=glm::dmat3(boots.view)*move/Astronomy::metresPerAu;
        const auto forward=boots.view*glm::vec3(HubDeck::Lift(dir,0));
        const float aspect=float(framebufferWidth)/float(framebufferHeight);
        const float tangent=std::max(.414f,.64f/aspect);
        fieldOfView=glm::degrees(2.f*std::atan(tangent));
        cameraFront=glm::normalize(forward-glm::cross(forward,cameraUp)*std::min(.58f,.44f*aspect*tangent));
        visorOnly=true;
    }else if(fallingSuit.Active() && cabin.thirdPerson && !inspect){
        const auto frame=ShipFrame(fallingSuit.body,simulationTime);
        const auto boom=-glm::dvec3(cameraFront)*4.+glm::dvec3(cameraUp)*.45;
        const auto inverse=glm::transpose(frame);
        const auto localBoom=glm::transpose(glm::dmat3(fallingSuit.boots.view))*boom;
        const auto fraction=concourse.InTransit()?HubDeck::PassageCamera(fallingSuit.boots.pelvis,localBoom,
                concourse.progress==0 && !concourse.shutter,concourse.progress==1 && !concourse.shutter):
            concourse.Inside()?HubDeck::Camera(fallingSuit.boots.pelvis,localBoom,concourse.liftSeconds,concourse.liftCar):
            SuitCameraFraction(fallingSuit.body,fallingSuit.position+
                inverse*glm::dvec3(cameraUp)*double(DropEyeOffset()),inverse*boom);
        visorOnly=glm::length(boom)*fraction<.85;
        if(!visorOnly){dropBoom=glm::vec3(boom*fraction);eye+=boom*fraction/Astronomy::metresPerAu;}
    }else if(eva.active){
        const auto inverse=glm::transpose(glm::dmat3(evaFrame));
        const glm::dvec3 deck(glm::vec2(eva.Feet()),0);
        eye+=astronaut.Follow(cameraFront,cameraUp,evaFrame,0,0,0,dT,
            [&](glm::dvec3 pivot,glm::dvec3 motion){
                return SuitCameraFraction(-1,deck+inverse*pivot,inverse*motion);
            },false,eva.Drifting(),inspect)/Astronomy::metresPerAu;
    }else if(astronaut.active){
        const auto& anchor=inStarSystem?starSystem.LandingAnchor():planetLanding;
        const auto frame=LandingFrame();
        const auto inverse=glm::transpose(glm::dmat3(frame));
        const auto base=anchor.direction*(anchor.radiusAu*Astronomy::metresPerAu);
        glm::dvec3 drift{};
        if(LandingWater()>.4 && astronaut.depth<1.5 && astronaut.SwimmingFully()){
            const double wave=inStarSystem?starSystem.LandingWave(simulationTime):
                (blackHole.PlanetSurfaceRadius(cameraUp,simulationTime,0)-anchor.radiusAu)*Astronomy::metresPerAu
                    +Astronomy::observerLengthMetres*.5-anchor.DescentMetres();
            drift=glm::dvec3(cameraUp)*wave*(1-glm::smoothstep(.25,1.5,astronaut.depth));
        }
        const int body=inStarSystem?starSystem.LandingBody():landedPlanet;
        if(!inspect)fieldOfView=astronaut.pickupView.Fov(fieldOfView);
        double clearance=LandingWater();
        const auto& field=EarthExcavation::Local(LandingSite());
        if(!field.Volumes().empty()){
            const double datum=LandingDatum();
            const double ground=datum+LandingElevation(anchor.direction);
            clearance=std::max(clearance,ground-field.Floor(anchor.direction,ground,datum+astronaut.Height()));
        }
        const auto shift=drift+astronaut.Follow(cameraFront,cameraUp,frame,clearance,anchor.DescentMetres(),anchor.radiusAu,dT,
            [&](glm::dvec3 pivot,glm::dvec3 motion){
                return SuitCameraFraction(body,base+inverse*(pivot+drift),inverse*motion);
            },placement.Active(),false,inspect);
        const auto suit=SuitInteractionPoint();
        // Start interactions at the suit even when the camera is behind it.
        animalAimDirection=glm::normalize(inverse*glm::dvec3(cameraFront));
        animalAimOrigin=base+inverse*shift;
        if(!astronaut.HelmetView()){
            const double boom=glm::dot(suit-animalAimOrigin,animalAimDirection);
            animalAimOrigin+=animalAimDirection*std::max(0.,boom);
        }
        if(inStarSystem){
            starSystem.AnimalObserver(body,suit);
            if(starSystem.HoldingAnimal() && CanHoldAnimal()){
                starSystem.AnimalGrip(body,base+inverse*(shift+glm::dvec3(astronaut.HoldAnimal())));
            }else if(animalStrikeDuration>0){
                const float phase=1.f-float(nextAnimalStrike-glfwGetTime())/animalStrikeDuration;
                if(phase>=1 || !CanHoldAnimal())animalStrikeDuration=0;
                else astronaut.StrikePose(phase,animalStrikeDuration>.5f);
            }
        }
        auto& item=surfaceVehicles[cargoSlot];
        item.propMotion=0;
        if(!item.held || item.model!=propActionModel)propActionModel=-1;
        if(item.held){
            const auto grip=EquipmentGrip();
            item.position=base+inverse*(shift+glm::dvec3(grip[3]));
            item.axes=inverse*glm::dmat3(grip);
            if(miningHeld && physicalStep>0 && item.model==PickupMesh::Id(PickupMesh::Kind::Miner))
                MineGround(base+inverse*shift,item.position+item.axes*glm::dvec3(0,.06,.28));
        }
        eye+=shift/Astronomy::metresPerAu;
        if(!inStarSystem && landedPlanet==0){
            // The free-look boom can cross a wave independently of the swimmer.
            const auto offset=eye-BlackHole::PlanetPosition(simulationTime,0);
            const double distance=glm::length(offset);
            const double surface=blackHole.PlanetSurfaceRadius(glm::vec3(offset/distance),simulationTime,0);
            millerDepth=float(std::max(0.,(surface-distance)*Astronomy::metresPerAu));
        }
    }
    // Free look only changes the rendered view. The attitude sent to
    // flight dynamics and other players remains the hull's forward axis.
    if(!VehicleLookAvailable()){
        EndPilotLook();
        pilotLook={};
    }else if(!pilotLooking && pilotLook!=glm::vec2(0)){
        pilotLook*=std::exp(-14.f*glm::clamp(dT,0.f,.1f));
        if(glm::length(pilotLook)<.0002f)pilotLook={};
        sceneCacheValid=false;
    }
    bool showCrew=false;
    glm::vec3 seatOffset{};
    // Frame the destination exactly as it will appear once the transfer
    // finishes, then carry the previous camera boom along the suit path.
    // Switching between two separate camera modes mid-stride snaps the eye.
    const auto seatCamera=[&](glm::vec3& offset){
        auto gaze=glm::transpose(shipAxes)*cameraFront;
        if(cabin.seatTime<=0){
            cabin.lastView={offset,gaze,fieldOfView};
            return;
        }
        cabin.BlendSeat(offset,gaze,&fieldOfView);
        cameraFront=shipAxes*gaze;
        if(!cabin.helmSeated && !cabin.bedTransfer){
            const auto head=cabin.SeatPelvis()+glm::vec3(0,cabin.suit.EyeOffset(),0);
            showCrew=glm::distance(offset,head)>.6f;
        }
    };
    if(PassengerPanelActive()){
        // Move the inspection camera only. The rider's suit stays put.
        const auto offset=ExplorerInteraction::PassengerTouch::Eye(passengerPanelDeck);
        fieldOfView=ExplorerInteraction::PassengerTouch::Fov(float(sceneWidth)/fullHeight);
        cameraFront=shipAxes[0];
        cameraUp=shipAxes[1];
        seatOffset=shipAxes*offset;
        eye+=glm::dvec3(shipAxes*(offset-cabin.Eye()))/Astronomy::metresPerAu;
    }else if(GunnerView()){
        // Move only the rendered eye. Crew position and chair ownership
        // continue to use the occupied seat on the pressure deck.
        const auto aim=GunnerAim();
        const auto offset=CombatDeck::Emitter(shipVariant,cabin.passenger)+aim*(CombatDeck::lensRadius+.01f);
        cameraFront=shipAxes*aim;
        cameraUp=shipAxes[1];
        fieldOfView=64.f;
        seatOffset=shipAxes*offset;
        eye+=glm::dvec3(shipAxes*(offset-cabin.Eye()))/Astronomy::metresPerAu;
        showCrew=true;
    }else if(pilot.Active() && cabin.walking && !cabin.helmSeated){
        const auto clip=[&](glm::vec3 start,glm::vec3 motion){
            const auto fraction=SuitCameraFraction(pilot.body,pilot.position+heading*glm::dvec3(start),
                                                   heading*glm::dvec3(motion));
            return motion*float(fraction);
        };
        auto offset=cabin.Eye();
        const float entry=!shipFocus && cabin.FreeToFly()?glm::smoothstep(0.f,1.f,boardingBlend):0.f;
        if(entry>0)fieldOfView=glm::mix(fieldOfView,boardingFov,entry);
        const float surface=pilot.grounded && !shipFocus?cabin.SurfaceView():0.f;
        if(surface>0)fieldOfView=glm::mix(fieldOfView,cabin.thirdPerson?54.f:73.f,surface);
        if(cabin.FreeToFly() && (deckAlignTime>0 || CabinFloating()))
            offset=cabin.Pelvis()+glm::transpose(shipAxes)*cameraUp*cabin.suit.EyeOffset(astronaut.evaMotion.DeckWeight());
        if(cabin.ring.aboard || cabin.RingRide()){
            // A short, curved corridor needs a swept boom in rotor space.
            if(cabin.thirdPerson && !shipFocus){
                const auto boom=-glm::transpose(shipAxes)*cameraFront*2.05f;
                const glm::dvec3 start(offset),delta(boom);
                SurfaceCollision contacts(start,delta,SurfaceCollision::Shape::Camera);
                const auto ship=ShipSnapshot();
                FleetCollision::Geometry(ship).Collect(contacts,ship,glm::dmat3(1),{},false,true);
                const auto free=glm::vec3(contacts.Sweep(delta));
                showCrew=glm::length(free)>.7f;
                if(showCrew)offset+=free;
            }
        }else if(cabin.PassengerRide())offset.y=std::min(offset.y,cabin.LiftFloor()+2.20f);
        else if(cabin.SkyRide())offset.y=std::min(offset.y,GrandDeck::ceiling-.25f);
        else if(cabin.upper || cabin.liftTime>0)offset.y=std::min(offset.y,cabin.UpperCeiling()-.25f);
        else if(cabin.Inside())offset.y=std::min(offset.y,ExplorerCabin::CameraCeiling(offset.z));
        else offset=cabin.Pelvis()+clip(cabin.Pelvis(),offset-cabin.Pelvis());
        // The wake blend needs the standing chase camera as its destination.
        if(cabin.thirdPerson && !shipFocus && (cabin.passenger>=0 || cabin.amenities.Sleeping())){
            // Orbit around the occupied seat or bed. At the spa keep the
            // elevated eye clear of the helmets, with free aim away from the TV.
            const auto view=cabin.CrewFraming();
            const auto gaze=glm::transpose(shipAxes)*cameraFront;
            const auto boom=view.spa?view.boom:-gaze*glm::length(view.boom);
            const auto ship=ShipSnapshot();
            SurfaceCollision camera(glm::dvec3(view.pivot),glm::dvec3(boom),SurfaceCollision::Shape::Camera);
            FleetCollision::Geometry(ship).Collect(camera,ship,glm::dmat3(1),{},false,true,0,GearPosition(ship.owner));
            const auto travel=glm::vec3(camera.Sweep(glm::dvec3(boom)));
            showCrew=glm::length(travel)>.62f;
            if(showCrew){
                offset=view.pivot+travel;
                if(cabin.BedView()){
                    const float aspect=float(sceneWidth)/fullHeight;
                    fieldOfView=glm::clamp(glm::degrees(2.f*std::atan(1.03f/aspect)),60.f,105.f);
                }
            }
        }else if(!cabin.ring.aboard && !cabin.RingRide() && (!cabin.inPortLift || portLift.t<.24f) &&
                 cabin.thirdPerson && !shipFocus && !cabin.PassengerRide()){
            const auto localFront=glm::transpose(shipAxes)*cameraFront;
            auto boom=cabin.ChaseOffset(localFront,offset);
            const auto visor=offset;
            if(surface>0){
                // Use the same pivot, zoom and pitch as the surface camera at
                // the toe. Blend by travel so reversing mid-ramp is continuous.
                const auto pivot=cabin.Pelvis()+glm::vec3(0,.11f+cabin.chaseLag,0);
                const float floor=cabin.Floor(cabin.feet,cabin.rampFoot);
                const auto outside=astronaut.WalkBoom(localFront,{0,1,0},cabin.chaseSprint,floor+.32f-pivot.y);
                offset=glm::mix(offset,pivot,surface);
                boom=glm::mix(boom,outside,surface);
            }
            const float requested=glm::length(boom);
            // Retract the chase boom before passing through the narrow hatch.
            const float tucked=cabin.inPortLift?glm::smoothstep(0.f,.24f,portLift.t):0.f;
            boom*=1.f-tucked;
            if(entry>0)boom=glm::mix(boom,glm::transpose(shipAxes)*(-cameraFront*4.f+cameraUp*.45f),entry);
            if(!cabin.upper && glm::length(boom)>.01f){
                boom*=float(BodyPhysics::CameraFraction(offset,boom,SurfaceCollision::cameraRadius,true,true));
                if(!cabin.Inside() || offset.z+boom.z<ExplorerCabin::sill)boom=clip(offset,boom);
            }
            if(glm::length(boom)>.01f){
                const auto ship=ShipSnapshot();
                SurfaceCollision camera(glm::dvec3(offset),glm::dvec3(boom),SurfaceCollision::Shape::Camera);
                FleetCollision::Geometry(ship).Collect(camera,ship,glm::dmat3(1),{},cabin.enclosedBridge,true,0,GearPosition(ship.owner));
                boom=glm::vec3(camera.Sweep(glm::dvec3(boom)));
            }
            if(surface>0 && requested>.001f){
                const float limit=glm::length(boom)/requested;
                cabin.chaseFraction=Astronaut::RecoverBoom(cabin.chaseFraction,limit,dT);
                if(limit>0)boom*=cabin.chaseFraction/limit;
            }else cabin.chaseFraction=1.f;
            showCrew=glm::length(boom)>=glm::mix(.68f,.85f,std::max(entry,surface));
            if(showCrew || tucked>0)offset+=boom;
            else offset=visor;
            if(showCrew){
                const auto aim=glm::normalize(-shipAxes*boom-cameraUp*(.39f*(1.f-surface)));
                cameraFront=glm::normalize(glm::mix(aim,cameraFront,std::max(tucked,entry)));
            }
        }
        if(cabin.passenger>=0 && !shipFocus)cameraFront=PilotView(cameraFront,cameraUp);
        seatCamera(offset);
        seatOffset=shipAxes*offset;
        eye+=glm::dvec3(shipAxes*(offset-cabin.Eye()))/Astronomy::metresPerAu;
    }else if(pilot.Active() && (cockpitView || shipFocus)){
        if(shipFocus)fieldOfView=ExplorerInteraction::PanelFov(float(sceneWidth)/fullHeight);
        auto offset=cabin.PilotEye();
        auto look=shipFocus?helmAim.front:cabin.helmSeated?
            glm::transpose(shipAxes)*cameraFront:cabin.consolePilot?glm::vec3(0,0,1):ExplorerInteraction::CockpitLook();
        cameraUp=shipAxes[1];
        cameraFront=shipFocus?shipAxes*look:PilotView(shipAxes*look,cameraUp);
        seatCamera(offset);
        seatOffset=shipAxes*offset;
        eye+=glm::dvec3(seatOffset)/Astronomy::metresPerAu;
    }else if(pilot.Active()){
        cabin.lastView={};
        showCrew=cabin.consolePilot;
        auto offset=(-cameraFront+cameraUp*.29f)*chaseRange;
        if(carrierHull)offset=(-cameraFront+cameraUp*.50f)*std::max(87.f,chaseRange*5.f);
        glm::vec3 focus(0);
        if(Multiplayer::CarrierVariant(shipVariant) || Multiplayer::LightFleet(shipVariant)){
            const auto bounds=FleetShapes::Hull(shipVariant);
            focus=shipAxes*glm::vec3(0,carrierHull?6.f:0.f,float(bounds.Centre()));
            const float span=float(bounds.Length());
            const auto distance=std::max(.94f*span,chaseRange*std::max(.82f,span/18.75f));
            offset=(-cameraFront+cameraUp*(carrierHull?.54f:.36f))*distance;
            // Keep the gates above the fins and out of the top of the frame.
            if(shipVariant==Multiplayer::ShrikeHull)
                offset=(-cameraFront+cameraUp*.225f)*(1.23f*distance);
        }
        if(shipVariant==Multiplayer::EnduranceHull)
            offset=(-cameraFront+cameraUp*.66f)*std::max(110.f,chaseRange*7.f);
        if(pilotLook!=glm::vec2(0)){
            const auto distance=glm::length(offset);
            offset=-PilotView(-offset/distance,cameraUp)*distance;
        }
        offset+=focus;
        if(pilot.body!=WormholeTransit::MouthBody && !OrbitalBody(pilot.body) && (pilot.grounded || pilot.Altitude()<30000)){
            const auto up=glm::normalize(pilot.position);
            double clearance=glm::length(pilot.position)-HullFloor(pilot.body,up,shipVariant);
            const auto radial=glm::vec3(shipFrame*up);
            offset+=radial*glm::max(0.f,3.f-float(clearance)-glm::dot(radial,offset));
        }
        seatOffset=offset;
        eye+=glm::dvec3(offset)/Astronomy::metresPerAu;
        cameraFront=glm::normalize(focus-offset);
    }else if(interiorVehicle && !shipFocus && pilotLook!=glm::vec2(0)){
        cameraFront=PilotView(cameraFront,cameraUp);
        if(stationMode==StationMode::Chase)
            eye=blackHole.SpacecraftPosition()-glm::dvec3(cameraFront)*(184./Astronomy::metresPerAu);
    }
    // An open hatch can switch between visor and chase views in a single
    // frame. Carry the last rendered boom across the suit/deck handoff.
    const bool outside=fallingSuit.Active() && !concourse.Inside() && !concourse.InTransit() && cabin.thirdPerson;
    const bool aboard=pilot.Active() && cabin.thirdPerson && cabin.FreeToFly() && !cabin.ring.aboard &&
        !cabin.RingRide() && !cabin.upper;
    const bool walking=astronaut.active && !astronaut.firstPerson && !eva.active && !driving &&
        (HasUnattended() || session.Active()) && !astronaut.pickupView.Raised() && !placement.Active() && (inStarSystem?starSystem.IsLanded():landed);
    const int system=inStarSystem?activeSystemTarget:0;
    if(inspect || shipFocus || !(outside || aboard || walking))suitChase={};
    else{
        const int body=aboard?pilot.body:outside?fallingSuit.body:inStarSystem?starSystem.LandingBody():landedPlanet;
        const auto basis=ExplorerDrop::ViewAxes(restore.up,restore.look);
        const auto inverse=glm::transpose(basis);
        const auto target=aboard?seatOffset-shipAxes*cabin.Pelvis():walking?-astronaut.RootOffset():
            dropBoom+cameraUp*DropEyeOffset();
        auto boom=target;
        if(suitChase.body==body && suitChase.system==system && physicalStep>0){
            const auto approach=[&](glm::vec3 old,glm::vec3 desired,float rate){
                const auto change=desired-old;
                return old+change*std::min(1.f,rate*physicalStep/std::max(.000001f,glm::length(change)));
            };
            boom=approach(basis*suitChase.offset,target,9.f);
            if(glm::distance(boom,target)>.0001f){
                // Recheck the interpolated line of sight against current
                // geometry. A door closing takes priority over smoothing.
                const auto frame=walking?glm::dmat3(LandingFrame()):ShipFrame(body,simulationTime);
                const auto pelvis=aboard?pilot.position+heading*cabin.OccupantPosition():
                    outside?fallingSuit.position:SuitInteractionPoint();
                const auto clearRay=[&](glm::vec3 ray){
                    if(aboard){
                        const auto local=glm::transpose(glm::dmat3(shipAxes))*glm::dvec3(ray);
                        SurfaceCollision contacts(cabin.OccupantPosition(),local,SurfaceCollision::Shape::Camera);
                        const auto ship=ShipSnapshot();
                        FleetCollision::Geometry(ship).Collect(contacts,ship,glm::dmat3(1),{},cabin.enclosedBridge,
                                                               true,0,GearPosition(ship.owner));
                        ray=shipAxes*glm::vec3(contacts.Sweep(local));
                    }
                    return ray*float(SuitCameraFraction(body,pelvis,glm::transpose(frame)*glm::dvec3(ray)));
                };
                const auto clipped=clearRay(boom);
                // A turning camera may round the jamb before it has room
                // to retract. Pull in along the last clear ray first.
                if(glm::distance(clipped,boom)>.001f){
                    const auto back=clearRay(approach(suitChase.lastRay,glm::vec3(0),9.f));
                    boom=glm::distance(back,suitChase.lastRay)<glm::distance(clipped,suitChase.lastRay)?back:clipped;
                }
                const auto delta=boom-target;
                const bool visor=glm::dot(-restore.look,boom)<.68f;
                eye+=glm::dvec3(delta)/Astronomy::metresPerAu;
                if(aboard){seatOffset+=delta;showCrew=!visor;}
                else if(outside)visorOnly=visor;
                else astronaut.ShiftChaseEye(delta,visor);
            }else boom=target;
            cameraFront=glm::normalize(approach(basis*suitChase.look,cameraFront,1.25f));
            fieldOfView=suitChase.fov+glm::clamp(fieldOfView-suitChase.fov,-70.f*physicalStep,70.f*physicalStep);
        }
        suitChase.lastRay=boom;
        suitChase.offset=inverse*boom;
        suitChase.body=body;suitChase.system=system;
        suitChase.look=inverse*cameraFront;suitChase.fov=fieldOfView;
    }
    ShareView(eye,showCrew,seatOffset,framebufferHeight);
    const bool chaseStation=stationMode==StationMode::Chase && !shipFocus;
    auto stationEye=stationMode!=StationMode::Off && !chaseStation?
        stationCabin.Eye():glm::vec3(0);
    const float stationRise=unsigned(astronaut.style)<2?1.69f*(Appearance::HeightScale(astronaut.look)-1.f):0.f;
    if(stationMode==StationMode::Walking)stationEye.y+=stationRise;
    if(stationMode==StationMode::Walking && stationCabin.downed){
        // Use the cabin sweep to keep the camera clear of the helm and walls.
        const glm::mat3 frame(lastCabinRotation);
        const auto look=glm::transpose(frame)*cameraFront;
        auto chase=stationCabin;
        chase.Move(-1.35f*glm::vec2(look.x,look.z));
        if(glm::distance(chase.feet,stationCabin.feet)<.65f)
            chase.Move({chase.feet.x>0?-.8f:.8f,0});
        stationEye={chase.feet.x,.72f,chase.feet.y};
        const glm::vec3 pelvis(stationCabin.feet.x,deckRagdoll.Height(),stationCabin.feet.y);
        const auto relative=frame*(pelvis-stationEye);
        if(glm::length(glm::cross(relative,cameraUp))>.01f)cameraFront=glm::normalize(relative);
        Multiplayer::Pose suit;
        suit.mode=Multiplayer::Pose::Suit;
        suit.style=unsigned(astronaut.style);
        suit.haircut=astronaut.Haircut(suit.style);
        suit.look=astronaut.look;
        suit.weather=astronaut.weather;
        suit.vitality=astronaut.vitality;
        suit.outfit=astronaut.outfit;
        suit.visorRaised=astronaut.visorRaised;
        suit.axes=frame;
        suit.bones=deckRagdoll.Bones();
        SuitPhysics::SizePose(suit.bones,astronaut.style,{},astronaut.look);
        if(condition.Dead()){
            suit.crew=pelvis;
            lastBody=FallenCrew{suit,postmortem,0,true};
        }
        astronaut.AddVisitor(suit,relative);
    }else if(stationGesture.Active() && stationMode!=StationMode::Off && !chaseStation){
        const glm::mat3 frame(lastCabinRotation);
        const auto front=glm::transpose(frame)*cameraFront;
        auto flat=glm::vec2(front.x,front.z);
        if(glm::length(flat)<.01f)flat={0,-1};
        SuitPhysics wearer;
        wearer.style=astronaut.style;
        wearer.Advance(0,{},glm::normalize(flat),false,9.81f,0,[](glm::vec2){return 0.f;});
        Multiplayer::Pose suit;
        suit.mode=Multiplayer::Pose::Suit;
        suit.style=unsigned(astronaut.style);
        suit.haircut=astronaut.Haircut(suit.style);
        suit.look=astronaut.look;
        suit.weather=astronaut.weather;
        suit.outfit=astronaut.outfit;
        suit.visorRaised=astronaut.visorRaised;
        suit.axes=frame;
        suit.bones=wearer.Bones(0,0,0,0);
        stationGesture.Apply(suit.bones,{},AstronautMesh::Scale(astronaut.style,astronaut.look),{0,-.91f,0});
        SuitPhysics::SizePose(suit.bones,astronaut.style,{0,-.91f,0},astronaut.look);
        astronaut.AddVisitor(suit,-frame[1]*(.78f+stationRise),true);
    }
    if(astronaut.HasModels())
        astronaut.LightVisors(glm::mat3(glm::lookAt(glm::vec3(0),cameraFront,cameraUp)),flashlights);
    glm::mat4 model = glm::mat4(1.0f);
    if(!showBlackHole && !inStarSystem && modelPhysics.Active()){
        modelPhysics.Step(dT);
        model=modelPhysics.Transform();
    }else if (showingDefaultCube) {
        const float angle = static_cast<float>(glm::radians(std::fmod(GetSimulationTime() * 30.0, 360.0)));
        model = glm::rotate(model, angle, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    glm::mat4 view = showBlackHole?glm::lookAt(glm::vec3(0),cameraFront,cameraUp)
        :glm::lookAt(glm::vec3(cameraPos),glm::vec3(cameraPos)+cameraFront,cameraUp);
    const float aspectRatio = static_cast<float>(framebufferWidth) / framebufferHeight;
    glm::mat4 projection = glm::perspective(glm::radians(fieldOfView), aspectRatio,
        showBlackHole ? static_cast<float>(.1/Astronomy::metresPerAu) : .01f, showBlackHole?1e15f:2000.0f);

    const auto preciseCamera=inStarSystem?starSystem.camera:cameraPos;
    optics.SetAtmosphereMetering(inStarSystem ? starSystem.AtmosphereMeteringWeight(simulationTime) : 0.f);
    float stellarAir=0;
    const int worlds=inStarSystem?int(starSystem.Planets().size()):showBlackHole?3:0;
    bool localObjects=worlds==0 || astronaut.HasModels() || interiorVehicle || blackHoleJourney.tesseract ||
        (!inStarSystem && showBlackHole && blackHoleReady &&
         glm::distance(cameraPos,blackHole.SpacecraftPosition())*Astronomy::metresPerAu<220.);
    // A distant system has no rendered planet surfaces to shade or occlude.
    const int nearbyWorlds=inStarSystem && !starSystem.InDetailRange()?0:worlds;
    for(int i=0;i<nearbyWorlds;++i){
        const auto center=inStarSystem?starSystem.Position(i,simulationTime):BlackHole::PlanetPosition(simulationTime,i);
        const auto radius=(inStarSystem?starSystem.Planets()[i].radiusEarth:InterstellarWorlds::Get(i).radiusEarth)*Astronomy::earthRadiusAu;
        double altitude=(glm::length(preciseCamera-center)-radius)*Astronomy::metresPerAu;
        localObjects|=std::abs(altitude)<std::max(15000.,radius*Astronomy::metresPerAu*.005);
        if(inStarSystem && !starSystem.Planets()[i].atmosphere)continue;
        stellarAir=std::max(stellarAir,float(1.-glm::smoothstep(100000.,220000.,altitude)));
    }
    optics.SetStellarAir(stellarAir);
    const bool millerView=!inStarSystem && showBlackHole && blackHoleReady &&
        !interiorVehicle && !blackHoleJourney.inside && millerDepth<=0;
    optics.SetMarineMetering(millerView?blackHole.MarineMeteringWeight(cameraPos,simulationTime):0.f);
    optics.SetGalacticCore(inStarSystem && starSystem.IsCore());
    optics.SetStellarHint(glm::vec3(-1,-1,0));
    optics.SetBlackHoleHint(glm::vec3(-1,-1,0));
    std::array<glm::vec4,8> opticalMembers{};int opticalMemberCount=0;
    const auto projectEmitter=[&](const glm::dvec3& offset,double radius,bool stellar,bool opticalSource=true){
        glm::vec3 hint(-1,-1,0);
        const double along=glm::dot(offset,glm::dvec3(cameraFront));
        if(along>0) {
            const auto right=glm::normalize(glm::cross(cameraFront,cameraUp));
            const auto up=glm::normalize(glm::cross(right,cameraFront));
            const double halfHeight=along*std::tan(glm::radians(static_cast<double>(fieldOfView))*.5);
            hint=glm::vec3(.5+.5*glm::dot(offset,glm::dvec3(right))/(halfHeight*aspectRatio),
                .5+.5*glm::dot(offset,glm::dvec3(up))/halfHeight,
                radius/(halfHeight*2));
            if(opticalSource && opticalMemberCount<8)opticalMembers[opticalMemberCount++]=glm::vec4(hint,stellar?1.f:0.f);
        }
        return hint;
    };
    const bool coreView=(showBlackHole && !inStarSystem) || (inStarSystem && starSystem.IsCore());
    const bool companionView=inStarSystem && activeSystemTarget>=4 && activeSystemTarget<=8;
    bool groupOwnsOptics=coreView || companionView;
    if(groupOwnsOptics && blackHoleReady){
        const auto anchor=inStarSystem?systemOriginAu:glm::dvec3(0),local=inStarSystem?starSystem.camera:cameraPos;
        blackHole.Catalogue().UpdateStream(anchor+local,EffectiveMagnitudeLimit());
        const int nearest=blackHole.NearestStar(anchor+local);
        const auto position=nearest==-2?glm::dvec3(0):blackHole.ResolveTarget(nearest,simulationTime).position;
        double groupDistance=glm::length(inStarSystem && starSystem.IsCore()?local:anchor+local);
        if(!inStarSystem || companionView)for(int id=4;id<=8;++id)groupDistance=std::min(groupDistance,glm::length((blackHole.ResolveTarget(id,simulationTime).position-anchor)-local));
        if(glm::length((position-anchor)-local)<groupDistance*.999)groupOwnsOptics=false;
    }
    // Disk metering follows the visible object, independently of which nearby
    // stellar system owns lens flares at the camera's position.
    const double diskRadius=inStarSystem && starSystem.IsCore()?GalacticCores::Get(activeSystemTarget).DiskOuterRadiusAu()
        :blackHole.GargantuaDiskOuterRadius();
    if(coreView)optics.SetBlackHoleHint(projectEmitter(inStarSystem?-starSystem.camera:-cameraPos,diskRadius,false,false));
    if(groupOwnsOptics){
        const auto coreOffset=inStarSystem?(-systemOriginAu-starSystem.camera):-cameraPos;
        // Core scenes use their own local origin; their world location can be
        // far from the legacy Gargantua origin.
        const auto diskHint=projectEmitter(inStarSystem && starSystem.IsCore()?-starSystem.camera:coreOffset,diskRadius,false);
        optics.SetBlackHoleHint(diskHint);
        if(!inStarSystem || companionView){
            for(int id=4;id<=8;++id){
                const auto member=blackHole.ResolveTarget(id,simulationTime);
                const auto offset=inStarSystem?(member.position-systemOriginAu)-starSystem.camera:member.position-cameraPos;
                const auto hint=projectEmitter(inStarSystem && activeSystemTarget==id?-starSystem.camera:offset,member.radius,true);
                if(id==4 || (inStarSystem && activeSystemTarget==id))optics.SetStellarHint(hint);
            }
        }
    }else if(blackHoleReady && (inStarSystem || showBlackHole)){
        // LOD and the selected object do not determine optical ownership.
        // Outside the active system's detail range, use spatial proximity.
        int nearest=activeSystemTarget;
        if(!inStarSystem || !starSystem.InDetailRange() || coreView || companionView){
            const auto world=inStarSystem?systemOriginAu+starSystem.camera:cameraPos;
            blackHole.Catalogue().UpdateStream(world,EffectiveMagnitudeLimit());
            nearest=blackHole.NearestStar(world);
        }
        const auto member=nearest==-2?BlackHole::Target{glm::dvec3(0),static_cast<float>(Astronomy::solarRadiusAu),"Sun"}:blackHole.ResolveTarget(nearest,simulationTime);
        const auto offset=inStarSystem && nearest==activeSystemTarget?-starSystem.camera:inStarSystem?(member.position-systemOriginAu)-starSystem.camera:member.position-cameraPos;
        optics.SetStellarHint(projectEmitter(offset,member.radius,true));
    }
    optics.SetSystemSources(opticalMembers,visionProfile==LensCalibration::webbProfile?-1:opticalMemberCount);
    const std::array<double,25> signature={preciseCamera.x,preciseCamera.y,preciseCamera.z,
        cameraFront.x,cameraFront.y,cameraFront.z,cameraUp.x,cameraUp.y,cameraUp.z,
        simulationTime,fieldOfView,static_cast<double>(sceneWidth),static_cast<double>(fullHeight),
        static_cast<double>(showBlackHole),static_cast<double>(inStarSystem),static_cast<double>(activeSystemTarget),
        static_cast<double>(selectedTarget),static_cast<double>(starSystem.Selected()),static_cast<double>(trajectories),
        static_cast<double>(photonView),static_cast<double>(observerGravity),static_cast<double>(horizonReached),blackHoleResolution,static_cast<double>(interiorVehicle),
        static_cast<double>(inStarSystem?starSystem.HostRevision():0)};
    if(blackHoleReady)blackHole.ObserveSkyCamera(inStarSystem?systemOriginAu+starSystem.camera:cameraPos,dT,fieldOfView,fullHeight);
    const bool blackHoleView=blackHoleJourney.gridBlend<1 && ((showBlackHole && !inStarSystem) || (inStarSystem && starSystem.IsCore()));
    bool sameCamera=sceneCacheValid && signature[10]==lastSceneSignature[10];
    for(int i=0;i<9;++i)if(signature[i]!=lastSceneSignature[i])sameCamera=false;
    if(!sameCamera)lastBlackHoleCameraChange=glfwGetTime();
    const float blackHoleScale=adaptiveBlackHoleQuality && blackHoleView && !landed && !simulationPlaying
        && glfwGetTime()-lastBlackHoleCameraChange>=.25?1.f:blackHoleResolution;
    idleFrame=sceneCacheValid && !simulationPlaying && !observerGravity && (showBlackHole || inStarSystem) && signature==lastSceneSignature;
    if(inStarSystem && (starSystem.CityNeedsFrame() || starSystem.EarthWondersNeedFrame()))idleFrame=false;
    const bool crossing=pilot.passage.Active();
    const bool passengerTunnel=PassengerWarping();
    const float warp=crossing?0.f:passengerTunnel?passengerWarp.strength:float(flight.WarpEnvelope());
    const bool transit=crossing || warp>0.f;
    if(transit || blackHoleJourney.inside || stationMode==StationMode::Walking || astronaut.HasModels() || flashlights.size()>size_t(flashlightEnabled))idleFrame=false;
    auto* wildlife=session.Animals();
    if(wildlife && wildlife->changed)idleFrame=false;
    if(blackHoleView && renderedBlackHoleScale!=blackHoleScale)idleFrame=false;
    // Use the last completed visibility pass so flight through either city
    // needs no second terrain or building query. Keep HUD and optics at output size.
    const bool flightView=pilot.Active() || interiorVehicle ||
        (inStarSystem && starSystem.IsSolarSystem() && starSystem.VisibleCityTiles()!=0);
    float sceneScale=blackHoleView?blackHoleScale:1.f;
    if(!rasterQuality){
        // An explicit percentage replaces automatic scaling, never compounds it.
        if(renderPercent>0)sceneScale=float(renderPercent)*.01f;
        else if(flightView && !blackHoleView)
            sceneScale=std::min(1.f,std::max(presets[performancePreset].flightScale,432.f/fullHeight));
    }
    if(blackHoleReady && blackHole.SkyNeedsFrame(inStarSystem?systemOriginAu+starSystem.camera:cameraPos))idleFrame=false;
#ifdef RENDER_ENGINE_DX12
    if(pendingReflectionFace>=0)idleFrame=false;
    if(NativeDX12::GetDlssMode()!=NativeDX12::DlssMode::Off)sceneScale=1.f;
#endif
    if(renderedSceneScale!=sceneScale)idleFrame=false;
#ifdef RENDER_ENGINE_DX12
    const auto reconstructionSize=NativeDX12::PrepareSceneReconstruction(sceneWidth,fullHeight,idleFrame);
    if(NativeDX12::ReconstructionNeedsFrame())idleFrame=false;
#endif
    if(idleFrame) {
        glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,sceneWidth,fullHeight);
        optics.Render(visionProfile,fieldOfView,exposureEv,hdrMode,lensFlareStrength,true,dT);
        if(inStarSystem && !starSystem.IsCore())starSystem.RenderOverlays(fieldOfView,aspectRatio,cameraFront,cameraUp,
            simulationTime,trajectories,pendingSystemTarget==activeSystemTarget,visionProfile,optics.SceneDepthTexture());
        RenderSpeedToast();PresentFrame(window);return;
    }
    if(wildlife)wildlife->BeginFrame();
    lastSceneSignature=signature;

    renderedSceneScale=sceneScale;
    starSystem.SetReducedFlightDetail(flightView && !blackHoleView && sceneScale<=.61f);
    if(sceneScale<1.f)
        glViewport(0,0,std::max(1,int(std::round(sceneWidth*sceneScale))),std::max(1,int(std::round(fullHeight*sceneScale))));
    if(blackHoleView)renderedBlackHoleScale=blackHoleScale;
#ifdef RENDER_ENGINE_DX12
    if(NativeDX12::ReconstructionNeedsFrame())glViewport(0,0,reconstructionSize.x,reconstructionSize.y);
#endif
    blackHole.SetGalaxyAutoExposure(optics.UsesAutoExposure(visionProfile,hdrMode));
    blackHole.SetInstrumentSky(LensCalibration::IsInstrument(visionProfile),LensCalibration::IsSpaceTelescope(visionProfile),
        visionProfile==LensCalibration::webbProfile);
    // Bent rays can leave the screen on either side of the throat. Capture
    // both skies together so the first frame of transit already has both.
    if(!blackHoleJourney.inside && blackHoleReady && starSystemReady){
        const auto portalView=projection*glm::lookAt(glm::vec3(0),cameraFront,cameraUp);
        const double throat=WormholePhysics::ThroatRadiusAu();
        const bool visible=inStarSystem ?
            starSystem.IsSolarSystem() && KerrWormhole::InView(portalView,
                StarSystem::SaturnWormholePosition(simulationTime)-starSystem.camera,throat,fullHeight) :
            showBlackHole && KerrWormhole::InView(portalView,
                WormholePhysics::GargantuaPosition(simulationTime)-cameraPos,throat,fullHeight);
        if(crossing || visible){
            // The model viewer restores its wireframe setting between
            // frames. Never cache an outline-only sky for the next hour.
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            gargantuaPortalSky=blackHole.WormholeSky(simulationTime);
            if(!starSystem.IsSolarSystem())starSystem.LoadSolarSystem();
            solarPortalSky=starSystem.WormholeSky(simulationTime,[&](const auto& vp,const auto& mouth){
                blackHole.RenderBackground(vp,mouth,false,simulationTime,glm::dvec3(0),false);
            });
        }
    }
    blackHole.SetWormholeSky(solarPortalSky);
    optics.BeginFrame();
    // The lighting volume follows a vessel, not the chase boom. Surface
    // views use a local bubble, with a larger reach inside the concourse.
    // Photometric reference views retain the calibrated astronomical lens.
    glm::vec4 volume(0);
    if(!quantumMode && !blackHoleJourney.atLimit){
        if(pilot.Active()){
            const auto viewRotation=glm::mat3(glm::lookAt(glm::vec3(0),cameraFront,cameraUp));
            const auto bounds=FleetShapes::Hull(shipVariant);
            const bool sized=Multiplayer::LightFleet(shipVariant) || Multiplayer::CarrierVariant(shipVariant);
            const float reach=sized?float(bounds.radius):carrierHull?94.f:shipVariant==Multiplayer::EnduranceHull?57.f:15.f;
            const auto middle=shipAxes*glm::vec3(0,carrierHull?5.f:0.f,sized?float(bounds.Centre()):carrierHull?-34.f:0.f);
            volume=glm::vec4(viewRotation*(middle-seatOffset),reach*1.24f);
        }else if(localObjects && (InPlayerMode() || !worlds || interiorVehicle || blackHoleJourney.tesseract)){
            volume.w=concourse.Inside()?125.f:46.f;
        }
    }
    const bool room=blackHoleJourney.tesseract;
    const auto localProjection=room?glm::perspective(glm::radians(fieldOfView),aspectRatio,.04f,120.f):projection;
    const bool logarithmic=(showBlackHole || inStarSystem) && !room;
    optics.SetPostProcessing(postProcessing,volume,logarithmic,localProjection);
    // Wireframe is a model-viewer preference. Planet and flight scenes
    // always draw filled surfaces regardless of its saved value.
    bool screenAO=postProcessing.Has(CameraOptics::AmbientOcclusion) && localObjects &&
        (worlds>0 || !showWireframe) && !quantumMode && !blackHoleJourney.atLimit;
#ifdef RENDER_ENGINE_DX12
    const auto rayPassesBeforeScene=NativeDX12::RayPassCount();
#endif
    glClearColor(0.0f,0.0f,0.0f,0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    unsigned reflectionSky=0;
    glm::vec3 transitLight{};

    if(crossing){
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        optics.SetBlackHoleHint({-1,-1,0});optics.SetStellarHint({-1,-1,0});optics.SetSystemSources({},0);
        const auto rotation=glm::mat3(WormholeTransit::Rotation(inStarSystem));
        const auto axis=glm::vec3(pilot.passage.axis);
        const float progress=float(pilot.passage.ArcFraction(pilot.position,pilot.Speed()));
        const float arcRadius=float(pilot.passage.Radius(pilot.position)/(WormholePhysics::ThroatRadiusKm*1000.));
        const auto relativeView=glm::lookAt(glm::vec3(0),cameraFront,cameraUp);
        const auto skyVP=glm::perspective(glm::radians(fieldOfView),aspectRatio,.001f,20000.f)*relativeView;
        const auto inward=glm::vec3(glm::normalize(-pilot.position));
        passageRenderer.Render(skyVP,axis,inward,rotation,inStarSystem?solarPortalSky:gargantuaPortalSky,
            inStarSystem?gargantuaPortalSky:solarPortalSky,progress,arcRadius);
        // Keep both light directions in the entrance frame until the hull
        // actually rotates into the destination system.
        const auto exitCenter=inStarSystem?WormholePhysics::GargantuaPosition(simulationTime):
            StarSystem::SaturnWormholePosition(simulationTime);
        const auto entryLight=glm::vec3(glm::normalize(-preciseCamera));
        const auto exitLight=glm::transpose(rotation)*glm::vec3(glm::normalize(-exitCenter));
        const float blend=glm::smoothstep(0.f,1.f,progress);
        auto light=glm::mix(entryLight,exitLight,blend);
        if(glm::dot(entryLight,exitLight)<-.95f){
            const auto ref=std::abs(entryLight.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0);
            light+=glm::normalize(glm::cross(entryLight,ref))*(4.f*blend*(1.f-blend));
        }
        transitLight=glm::normalize(light);
    }else if(blackHoleJourney.atLimit || warp>=1.f){
        // At cruise the tunnel completely obscures the system.
        optics.SetBlackHoleHint({-1,-1,0});optics.SetStellarHint({-1,-1,0});optics.SetSystemSources({},0);
    }else if (inStarSystem && starSystemReady) {
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
#ifdef RENDER_ENGINE_DX12
        if(blackHoleReady && !starSystem.IsCore() && NativeDX12::HardwareRaysEnabled() &&
            starSystem.HasLocalReflectionReceivers(simulationTime))reflectionSky=PrepareReflectionSky(true);
        else pendingReflectionFace=-1;
#endif
        if(blackHoleReady && !starSystem.IsCore()){
            const auto skyProjection=glm::perspective(glm::radians(fieldOfView),aspectRatio,.00001f,20000.f);
            const auto skyView=glm::lookAt(glm::vec3(0),cameraFront,cameraUp);
            blackHole.RenderBackground(skyProjection*skyView,systemOriginAu+starSystem.camera);
            if(photonView)blackHole.RenderBackground(skyProjection*skyView,systemOriginAu+starSystem.camera,true,simulationTime,systemOriginAu+starSystem.camera);
        }
        if(starSystem.IsCore()){
            const auto core=GalacticCores::Get(activeSystemTarget);
            const bool physical=kerrObserverValid && observerSourceId==activeSystemTarget && (observerGravity || horizonReached);
            const auto beta=physical?glm::vec3(core.diskFrame*KerrSpacetime::ObserverBeta(kerrObserver,core.RadiusAu(),core.spin)):glm::vec3(0);
            blackHole.RenderCore(glm::perspective(glm::radians(fieldOfView),aspectRatio,.00001f,20000.f)*glm::lookAt(glm::vec3(0),cameraFront,cameraUp),starSystem.camera,activeSystemTarget,simulationTime,physical,beta);
        }
        else {
            starSystem.Render(fieldOfView,aspectRatio,cameraFront,cameraUp,simulationTime,photonView,
                blackHoleReady && starSystem.IsSolarSystem()?gargantuaPortalSky:0,reflectionSky,false,!transit && astronaut.HasModels()?&astronaut:nullptr,
                {wildlife,activeSystemTarget});
        }
        if(pendingSystemTarget>=10 && pendingSystemTarget!=activeSystemTarget)
            blackHole.RenderCatalogueSelection(projection*glm::lookAt(glm::vec3(0),cameraFront,cameraUp),
                systemOriginAu+starSystem.camera,pendingSystemTarget,simulationTime);
    } else if (showBlackHole && blackHoleReady && blackHoleJourney.gridBlend<1) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        const bool physicalObserver=kerrObserverValid && observerSpin==blackHole.Spin() && observerCharge==blackHole.Charge() && (observerGravity || horizonReached) && !interiorVehicle
            && glm::length(cameraPos-InterstellarWorlds::Orientation()*kerrObserver.state.position)<1e-9;
        const auto physicalBeta=physicalObserver?InterstellarWorlds::Orientation()*KerrSpacetime::ObserverBeta(kerrObserver,BlackHole::HorizonRadius(),observerSpin,observerCharge):glm::dvec3(0);
#ifdef RENDER_ENGINE_DX12
        if(!blackHoleJourney.inside && millerDepth<=0 && NativeDX12::HardwareRaysEnabled() &&
            blackHole.HasLocalReflectionReceivers(cameraPos,simulationTime))reflectionSky=PrepareReflectionSky(false);
        else pendingReflectionFace=-1;
#endif
        blackHole.Render(projection * view, cameraPos, simulationTime,
            interiorVehicle?glm::vec3(blackHole.CockpitPose(interiorVehicle,simulationTime).velocity)
                :observerGravity || horizonReached ? glm::vec3(observer.velocity) : glm::vec3(0.0f),trajectories,selectedTarget,
            chaseStation?0:interiorVehicle,glm::vec3(physicalBeta),physicalObserver,hdrMode,
            millerDepth,reflectionSky,false,!transit && astronaut.HasModels()?&astronaut:nullptr,
            [&](){
                vehicleInterior.Render(projection*view,glm::mat3(lastCabinRotation),interiorVehicle>=2,
                    static_cast<float>(blackHole.SpacecraftFuelSeconds()/InterstellarWorlds::FuelSeconds),
                    glm::vec3(glm::normalize(-cameraPos)),stationEye);
            },&missionOffsets);
        optics.SetDiskForegroundTexture(blackHole.DiskForegroundTexture());
        glPolygonMode(GL_FRONT_AND_BACK, showWireframe ? GL_LINE : GL_FILL);
    } else if(blackHoleJourney.gridBlend<1) {
        //Apply Lighting When Out of Wireframe Mode
        if (!showWireframe)
        {
            glUseProgram(phongShader);

            glUniformMatrix4fv(glGetUniformLocation(phongShader, "model"), 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(glGetUniformLocation(phongShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(phongShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

            const auto viewPosition=glm::vec3(cameraPos);
            glUniform3fv(glGetUniformLocation(phongShader,"viewPos"),1,glm::value_ptr(viewPosition));
        }
        else
        {
            glUseProgram(flatShader);

            glUniformMatrix4fv(glGetUniformLocation(flatShader, "model"), 1, GL_FALSE, glm::value_ptr(model));
            glUniformMatrix4fv(glGetUniformLocation(flatShader, "view"), 1, GL_FALSE, glm::value_ptr(view));
            glUniformMatrix4fv(glGetUniformLocation(flatShader, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        }

        glBindVertexArray(VAO);

        const GLsizei drawCount=currentModelVertices.empty()?36:GLsizei(currentModelVertices.size()/6);
        const auto key=glm::normalize(glm::vec3(-.48f,.72f,1.f));
        const GLint colorLocation=showWireframe?-1:glGetUniformLocation(phongShader,"objectColor");
        const GLint finishLocation=showWireframe?-1:glGetUniformLocation(phongShader,"finish");
        if(!showWireframe)glUniform3fv(glGetUniformLocation(phongShader,"keyLight"),1,glm::value_ptr(key));
#ifdef RENDER_ENGINE_DX12
        const bool rayModel=!showWireframe && NativeDX12::BeginRayScene(
            {projection*view,glm::vec3(cameraPos),key,2000.f,false,0.f,true,true});
#endif
        const auto applyMaterial=[&](const ObjectLoader::Material& m){
            glUniform3fv(colorLocation,1,glm::value_ptr(m.base));
            glUniform2f(finishLocation,m.roughness,m.metallic);
#ifdef RENDER_ENGINE_DX12
            if(rayModel){
                const float f0=glm::mix(.04f,glm::dot(m.base,glm::vec3(.2126f,.7152f,.0722f)),m.metallic);
                NativeDX12::SetRayMaterial({NativeDX12::RayKind::Solid,NativeDX12::RaySpace::World,
                    m.base,f0,true,false,0.f,m.roughness,m.metallic});
            }
#endif
        };
        if(showWireframe || modelRanges.empty()){
            if(!showWireframe)applyMaterial({});
            glDrawArrays(GL_TRIANGLES,0,drawCount);
        }else{
            for(const auto& range:modelRanges){
                applyMaterial(range.material);
                glDrawArrays(GL_TRIANGLES,range.first,range.count);
            }
        }
        if(modelPhysics.Active()){
            if(!floorVao){
                constexpr float y=float(ModelPhysics::floorY);
                constexpr float floorMesh[]={
                    -12,y,-12,0,1,0, -12,y,12,0,1,0, 12,y,12,0,1,0,
                    -12,y,-12,0,1,0, 12,y,12,0,1,0, 12,y,-12,0,1,0};
                glGenVertexArrays(1,&floorVao);glBindVertexArray(floorVao);
                glGenBuffers(1,&floorVbo);glBindBuffer(GL_ARRAY_BUFFER,floorVbo);
                glBufferData(GL_ARRAY_BUFFER,sizeof(floorMesh),floorMesh,GL_STATIC_DRAW);
                for(unsigned i=0;i<2;++i){
                    glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,6*sizeof(float),reinterpret_cast<void*>(i*3*sizeof(float)));
                    glEnableVertexAttribArray(i);
                }
                glBindBuffer(GL_ARRAY_BUFFER,0);
            }
            glBindVertexArray(floorVao);
            const auto shader=showWireframe?flatShader:phongShader;
            glUniformMatrix4fv(glGetUniformLocation(shader,"model"),1,GL_FALSE,glm::value_ptr(glm::mat4(1)));
            if(!showWireframe)applyMaterial({{.21f,.28f,.38f},.89f,0.f});
            glDrawArrays(GL_TRIANGLES,0,6);
        }
#ifdef RENDER_ENGINE_DX12
        if(rayModel)NativeDX12::ResolveRayScene();
#endif

        glBindVertexArray(0);
    }
    
    // Retain the metre-scale foreground when the scene only has a sky pass.
    if(transit || (inStarSystem && starSystemReady && nearbyWorlds==0 &&
                   !blackHoleJourney.atLimit && astronaut.HasModels())){
        if(!transit){
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            glClear(GL_DEPTH_BUFFER_BIT);
            transitLight=glm::length(preciseCamera)>0?glm::vec3(glm::normalize(-preciseCamera)):cameraUp;
        }
        const auto relativeView=glm::lookAt(glm::vec3(0),cameraFront,cameraUp);
        if(warp>0.f){
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            const auto skyVP=glm::perspective(glm::radians(fieldOfView),aspectRatio,.001f,20000.f)*relativeView;
            passageRenderer.RenderFTL(skyVP,shipAxes,passengerTunnel?passengerWarp.elapsed:float(flight.elapsed),warp);
            if(warp<1.f)glClear(GL_DEPTH_BUFFER_BIT);
            const auto localSun=glm::vec3(inStarSystem?-starSystem.camera:-cameraPos);
            const auto axis=glm::normalize(shipAxes*glm::vec3(.35f,.83f,.45f));
            const auto source=glm::length(localSun)>.000001f?glm::normalize(localSun):axis;
            transitLight=glm::normalize(glm::mix(source,axis,warp)+
                (glm::dot(source,axis)<-.95f?shipAxes[0]*(4.f*warp*(1.f-warp)):glm::vec3(0)));
        }
        const auto shipVP=glm::perspective(glm::radians(fieldOfView),aspectRatio,
            float(.04/Astronomy::metresPerAu),20000.f)*relativeView;
#ifdef RENDER_ENGINE_DX12
        const bool rayShip=astronaut.HasModels() && NativeDX12::BeginRayScene(
            {shipVP,glm::vec3(0),transitLight,125000.f,true,0.f});
#endif
        astronaut.Draw(shipVP,transitLight);
#ifdef RENDER_ENGINE_DX12
        if(rayShip)NativeDX12::ResolveRayScene();
#endif
    }
    if(blackHoleJourney.tesseract){
        optics.SetBlackHoleHint({-1,-1,0});optics.SetStellarHint({-1,-1,0});optics.SetSystemSources({},0);
        const auto inverse=glm::transpose(InterstellarWorlds::Orientation());
        tesseractScene.Render(inverse*cameraPos/TesseractSpace::Scale(BlackHole::HorizonRadius()),
            glm::vec3(inverse*glm::dvec3(cameraFront)),glm::vec3(inverse*glm::dvec3(cameraUp)),aspectRatio,fieldOfView,
            glfwGetTime(),static_cast<float>(blackHoleJourney.gridBlend),static_cast<float>(blackHoleJourney.gridApproach),
            static_cast<float>(blackHoleJourney.interiorBlend));
    }
#ifdef RENDER_ENGINE_DX12
    // The ray pass already shades ambient visibility. Keep the depth fallback
    // if tracing is unavailable or this view could not build a ray scene.
    screenAO=screenAO && NativeDX12::RayPassCount()==rayPassesBeforeScene;
#endif
    if(!flashlights.empty() || screenAO){
        const float immersion=inStarSystem?static_cast<float>(DepthBelowWater()):millerDepth;
        glm::vec3 waterUp(0);
        if(immersion>0){
            const glm::vec3 radial(inStarSystem?starSystem.WaterSurfaceNormal():
                glm::normalize(cameraPos-BlackHole::PlanetPosition(simulationTime)));
            waterUp=glm::mat3(glm::lookAt(glm::vec3(0),cameraFront,cameraUp))*radial;
        }
        optics.SetFlashlights(flashlights,localProjection,logarithmic,immersion,waterUp,screenAO);
    }
    glViewport(0,0,sceneWidth,fullHeight);
#ifdef RENDER_ENGINE_DX12
    if(!reflectionSky)pendingReflectionFace=-1;
#endif
    optics.Render(visionProfile, fieldOfView, exposureEv, hdrMode,lensFlareStrength,false,dT);
    if(!transit && inStarSystem && !starSystem.IsCore())starSystem.RenderOverlays(fieldOfView,aspectRatio,cameraFront,cameraUp,
        simulationTime,trajectories,pendingSystemTarget==activeSystemTarget,visionProfile,optics.SceneDepthTexture());
    sceneCacheValid=!transit;
    RenderSpeedToast();
    glPolygonMode(GL_FRONT_AND_BACK, showWireframe ? GL_LINE : GL_FILL);
    PresentFrame(window);

}

void WindowManager::InitializeGLFW()
{
    glfwInit();
#ifdef RENDER_ENGINE_DX12
    glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif
}

void WindowManager::MakeNewWindow(bool visible,bool catalogueStudio) {
    StartupScreen loading(visible);
    using Stage=StartupScreen::Stage;
    StartupScreen::Report(Stage::Window);
    if(catalogueStudio){
        glfwWindowHint(GLFW_DECORATED,GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE,GLFW_FALSE);
    }
    window = glfwCreateWindow(WIDTH, HEIGHT, RENDER_ENGINE_RELEASE_NAME " | Loading", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }
    StartupScreen::Report(Stage::Device);
#ifdef RENDER_ENGINE_DX12
    NativeDX12::InitializeSceneBridge(glfwGetWin32Window(window));
#else
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        glfwTerminate();
        throw std::runtime_error("Failed to initialize GLAD");
    }
#endif

    glEnable(GL_DEPTH_TEST);

    int framebufferWidth, framebufferHeight;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glfwSetWindowUserPointer(window, this);
    glfwSetScrollCallback(window, ScrollCallback);
    glfwSetKeyCallback(window,[](GLFWwindow* w,int key,int scancode,int action,int mods){
        auto& manager=*static_cast<WindowManager*>(glfwGetWindowUserPointer(w));
        auto& menu=manager.engineMenu;
        const bool capture=menu.Capturing();
        if(capture && action==GLFW_PRESS)menu.CaptureKey(key,mods);
        const bool editing=manager.typingChat || manager.shipNameEditor.Open() || manager.catalogue.open ||
            manager.spawnMenu.open || manager.propImport.model;
        const bool navigation=menu.Open() && (key==GLFW_KEY_ESCAPE || key==GLFW_KEY_ENTER ||
            key==GLFW_KEY_KP_ENTER || (key>=GLFW_KEY_RIGHT && key<=GLFW_KEY_END));
        const auto input=menu.bindings.Event(key,mods,action,editing || navigation,capture);
        if(input.key>0)KeyCallback(w,input.key,scancode,action,input.mods);
    });
    glfwSetCharCallback(window,[](GLFWwindow* w,unsigned c){
        static_cast<WindowManager*>(glfwGetWindowUserPointer(w))->AppendChat(c);
    });
    glfwSetMouseButtonCallback(window, MouseButtonCallback);
    glfwSetFramebufferSizeCallback(window, FramebufferSizeCallback);
    glfwSetWindowFocusCallback(window, WindowFocusCallback);
    WindowFocusCallback(window, 1); // Manually focus the mouse in the window //
    glfwSetCursorPosCallback(window, MouseCallback); // Then read mouse input
    glfwSetDropCallback(window, DropCallback); // Then read dropped files

    StartupScreen::Report(Stage::Models);
    flatShader = compileShaderProgram(flatVertexSrc, flatFragmentSrc);
    phongShader = compileShaderProgram(phongVertextSrc, modelFragmentSrc.c_str());
    // Studio views draw the same spacecraft and optics without loading a
    // universe or compiling the planetary and gravitational lensing shaders.
    blackHoleReady = !catalogueStudio && blackHole.Initialize();
    if (blackHoleReady) {
        StartupScreen::Report(Stage::Navigation);
        navigationCatalog.Initialize(blackHole.Catalogue());
    }
    StartupScreen::Report(Stage::Interiors);
    if(!vehicleInterior.Initialize())blackHoleReady=false;
    if(!tesseractScene.Initialize())blackHoleReady=false;
    if(!passageRenderer.Initialize())throw std::runtime_error("Wormhole passage shader failed to initialize");
    StartupScreen::Report(Stage::Explorer);
    if(!astronaut.Prepare())std::cerr<<"Astronaut preparation failed. Will retry on entry.\n";
    StartupScreen::Report(Stage::Optics);
    opticsReady=optics.Initialize();
    InitializeOverlay();
    StartupScreen::Report(Stage::Planets);
    starSystemReady = !catalogueStudio && starSystem.Initialize();
#ifdef _WIN32
    wildlifeGore=ReadPerformanceLevel(L"WildlifeGore",wildlifeLevels);
    saveAppearance=visible;
    if(visible){
        liveWeather=ReadPerformanceLevel(L"Weather",weatherLevels,0)!=0;
        auroraMode=AuroraMode(ReadPerformanceLevel(L"Aurora",auroraLevels,int(AuroraMode::Randomized)));
        starSystem.SetAuroraMode(auroraMode,-1.f);
        blackHole.SetAuroraMode(auroraMode);
        const auto file=PlayerSettingsPath(false);
        if(!file.empty()){
            for(unsigned body=0;body<astronaut.haircuts.size();++body)
                astronaut.haircuts[body]=std::uint8_t(CrewStyles::Valid(GetPrivateProfileIntW(
                    L"Appearance",body?L"FemaleHair":L"MaleHair",0,file.c_str())));
            wchar_t label[24]{};
            GetPrivateProfileStringW(L"Performance",L"Preset",L"Medium",label,24,file.c_str());
            for(int i=0;i<int(presets.size());++i)
                if(lstrcmpiW(label,presets[i].name)==0)ApplyPerformancePreset(i);
            renderPercent=std::clamp(int(GetPrivateProfileIntW(L"Performance",L"RenderingResolution",0,file.c_str())),0,100);
            astronaut.skinScattering=GetPrivateProfileIntW(L"Performance",skinScatteringKey,1,file.c_str())!=0;
            for(int i=0;i<int(postSettings.size());++i){
                bool& value=i?postProcessing.effects[i-1]:postProcessing.enabled;
                value=GetPrivateProfileIntW(L"Performance",postSettings[i].key,1,file.c_str())!=0;
            }
        }
        Appearance::Profile worn;
        if(Appearance::Load(Appearance::PresetPath(0),worn)){
            astronaut.style=AstronautMesh::Style(worn.body);
            baseLook=worn.look;
            astronaut.haircuts[worn.body]=std::uint8_t(worn.hair);
        }
        metabolism.Load(file);condition.Load(file);
        FitAppearance();
        SetShadowQuality(ShadowQuality(ReadPerformanceLevel(L"Shadow",shadowLevels)));
    }
#endif
    starSystem.SetWildlifeGore(wildlifeGore);
    StartupScreen::Report(Stage::Quantum);
    quantumReady = quantum.Initialize();
    shaderProgram = flatShader;

    cout << "Flat Shader ID: " << flatShader << endl;

    currentModelVertices.assign(std::begin(vertices), std::end(vertices));
    modelRanges.clear();
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    int success;
    char infoLog[512];
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &success);
    if (!success) {
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);
        std::cerr << "SHADER LINK ERROR:\n" << infoLog << endl;
    }

    glUseProgram(shaderProgram);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, currentModelVertices.size() * sizeof(float), currentModelVertices.data(), GL_STATIC_DRAW);

    // Positions
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Normals
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    
    glBindVertexArray(0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    std::cout << "Program ID: " << shaderProgram << endl;
    UpdateTitle();

#ifdef _WIN32
    StartupScreen::Report(Stage::Menus);
    const HWND nativeWindow = glfwGetWin32Window(window);
    auto* menu=&engineMenu.root;
    auto* sceneMenu=engineMenu.NewPage();
    auto* timeMenu=engineMenu.NewPage();
    auto* navigationMenu=engineMenu.NewPage();
    auto* viewMenu=engineMenu.NewPage();
    menu->Group(sceneMenu,L"Scene");
    menu->Group(timeMenu,L"Time");
    menu->Group(navigationMenu,L"Navigation");
    auto* characterMenu=engineMenu.NewPage();
    menu->Group(characterMenu,L"Player");
    menu->Group(viewMenu,L"View");
    playerMenu=engineMenu.NewPage();
    serverMenu=engineMenu.NewPage();
    marketMenu=engineMenu.NewPage();
    marketMenu->onOpen=[this](EngineMenu::Page& page){FillMarket(page);};
    auto* moderators=engineMenu.NewPage();
    moderators->onOpen=[this](EngineMenu::Page& page){FillModerators(page);};
    menu->Group(playerMenu,L"Multiplayer");
    serverMenu->Add(1454,L"Server addresses...");
    serverMenu->Add(1456,L"Copy LAN address");
    serverMenu->Add(1457,L"Copy internet address");
    serverMenu->Add(1458,L"Show players");
    serverMenu->Group(moderators,L"Add Moderators");
    serverMenu->Separator();
    serverMenu->Add(1445,L"Stop server");
    RefreshServerMenu();
    sceneMenu->Add(3030,L"Main menu (F10)");
    sceneMenu->Add(700,L"Black hole / Model");
    sceneMenu->Add(701,L"Miller flyby");
    sceneMenu->Add(703,L"Restart experiment / craft (Ctrl+R)");
    sceneMenu->Add(GLFW_KEY_N,L"New terrain (N)");
    timeMenu->Add(GLFW_KEY_SPACE,L"Play / pause (Space)");
    timeMenu->Add(GLFW_KEY_COMMA,L"Slower time (<)");
    timeMenu->Add(GLFW_KEY_PERIOD,L"Faster time (>)");
    navigationMenu->Add(GLFW_KEY_HOME,L"Overview / leave cockpit (Home)");
    navigationMenu->Add(GLFW_KEY_G,L"Go to selection (G)");
    navigationMenu->Add(707,L"Look at planet (Shift+L)");
    navigationMenu->Add(705,L"Follow position (Shift+F / T)");
    navigationMenu->Add(704,L"Follow rotation (Shift+R)");
    navigationMenu->Add(GLFW_KEY_L,L"Land / lift off (L)");
    characterMenu->Add(AstronautCommand,L"Astronaut Mode (Ctrl+Alt+V)",InPlayerMode());
    characterMenu->Add(AppearanceCommand,L"Appearance");
    characterMenu->Add(GLFW_KEY_V,L"Switch camera (V)");
    characterMenu->Add(VisorCommand,L"Raise helmet visor (Alt+V)",astronaut.visorRaised);
    characterMenu->Add(CommsCommand,L"Announce my boarding (F12)",session.commsEnabled);
    characterMenu->Add(1488,L"Cycle astronaut model (Ctrl+V)");
    characterMenu->Add(LeaveAstronautCommand,L"Leave astronaut or flight controls");
    characterMenu->Separator();
    characterMenu->Add(1461,L"Space suit flight pack (C)");
    SyncSuitEquipment();
    characterMenu->Add(1460,L"Spawn menu (Tab)");
    characterMenu->Add(GLFW_KEY_M,L"Astronaut map (M)");
    navigationMenu->Add(1459,L"Pack surface vehicle (Shift+M)");
    navigationMenu->Add(1447,L"Spawn / dismiss explorer ship (P)");
    navigationMenu->Add(1450,L"Ship / hatch or flight controls (E to sit, hold F to operate, hold Y to leave)");
    navigationMenu->Add(1451,L"Ship / landing assist (L)");
    navigationMenu->Add(ShipGearCommand,L"Ship / landing gear (Shift+G)");
    navigationMenu->Add(1452,L"Ship / toggle inertial flight (C)");
    navigationMenu->Add(1448,L"Ship / circular orbit assist (O)");
    navigationMenu->Add(1449,L"Ship / escape assist (X)");
    navigationMenu->Add(GLFW_KEY_H,L"Gravity (H)");
    navigationMenu->Add(GLFW_KEY_LEFT_BRACKET,L"Slower flight [");
    navigationMenu->Add(GLFW_KEY_RIGHT_BRACKET,L"Faster flight ]");
    navigationMenu->Separator();
    navigationMenu->Add(702,L"Endurance exterior");
    navigationMenu->Add(708,L"Endurance interior");
    navigationMenu->Add(709,L"Ranger 1 interior");
    navigationMenu->Add(710,L"Ranger 2 interior");
    navigationMenu->Add(GLFW_KEY_F8,L"Cycle vehicle view (F8)");
    navigationMenu->Add(GLFW_KEY_B,L"Boost (B)");
    viewMenu->Add(GLFW_KEY_F2,L"Orbits (F2)");
    viewMenu->Add(ShipMarkersCommand,L"Spacecraft markers (Ctrl+M)",showShipMarkers);
    viewMenu->Add(HideGeneratedCommand,L"Hide Generated Star Systems & Galaxies");
    viewMenu->Add(WeatherMenuCommand,L"Weather",true);
    viewMenu->Add(EnvironmentalAudioMenuCommand,L"Environmental audio",true);
    auto* flashlightMenu=engineMenu.NewPage();
    auto* flashlightBrightnessMenu=engineMenu.NewPage();
    auto* flashlightReachMenu=engineMenu.NewPage();
    auto* flashlightBehaviorMenu=engineMenu.NewPage();
    flashlightMenu->Add(FlashlightMenuCommand,L"Flashlight (K)");
    for(int i=0;i<static_cast<int>(flashlightPowerPercent.size());++i){
        const auto label=std::to_wstring(flashlightPowerPercent[i])+L"%";
        flashlightBrightnessMenu->Add(FlashlightBrightnessCommand+i,label.c_str());
    }
    for(int i=0;i<static_cast<int>(flashlightMetres.size());++i){
        const auto label=std::to_wstring(flashlightMetres[i])+L" m at 100%";
        flashlightReachMenu->Add(FlashlightReachCommand+i,label.c_str());
    }
    engineMenu.Radio(FlashlightBrightnessCommand,FlashlightReachCommand-1,
        FlashlightBrightnessCommand+flashlightBrightness);
    engineMenu.Radio(FlashlightReachCommand,FlashlightReachCommand+static_cast<int>(flashlightMetres.size())-1,
        FlashlightReachCommand+flashlightReach);
    flashlightBehaviorMenu->Add(FlashlightAdaptiveCommand,L"Adaptive (HL2-inspired)");
    flashlightBehaviorMenu->Add(FlashlightStaticCommand,L"Static");
    engineMenu.Radio(FlashlightAdaptiveCommand,FlashlightStaticCommand,
        flashlightAdaptive?FlashlightAdaptiveCommand:FlashlightStaticCommand);
    flashlightMenu->Group(flashlightBehaviorMenu,L"Behavior");
    flashlightMenu->Group(flashlightBrightnessMenu,L"Brightness");
    flashlightMenu->Group(flashlightReachMenu,L"Reach");
    viewMenu->Group(flashlightMenu,L"Flashlight");
    viewMenu->Add(1362,L"Object information (Shift+F2)");
    viewMenu->Add(GLFW_KEY_F3,L"Find object (F3)");
    viewMenu->Add(1361,L"Nearby systems (Shift+F3)");
    viewMenu->Add(GLFW_KEY_F1,L"System overview (F1)");
    viewMenu->Add(GLFW_KEY_F9,L"Controls (F9)");
    viewMenu->Add(GLFW_KEY_F11,L"Fullscreen (F11)");
    viewMenu->Add(GLFW_KEY_F4,L"Star systems (F4)");
    viewMenu->Add(706,L"Current system (Shift+F4)");
    viewMenu->Add(GLFW_KEY_F6,L"Photon view (F6)");
    auto* magnitudeMenu=engineMenu.NewPage();
    magnitudeMenu->Add(1370,L"Show fewer stars (Ctrl+[)");
    magnitudeMenu->Add(1371,L"Reset magnitude limit to 7.00");
    magnitudeMenu->Add(1372,L"Show fainter stars (Ctrl+])");
    viewMenu->Group(magnitudeMenu,L"Star magnitude limit");
    viewMenu->Add(GLFW_KEY_F5,L"Object editor (F5)");
    auto* visionMenu=engineMenu.NewPage();
    visionMenu->Add(1000+LensCalibration::hubbleProfile,L"Hubble WFC3 / UVIS (default)");
    visionMenu->Add(1020,L"Hubble native field of view");
    visionMenu->Add(1000+LensCalibration::webbProfile,L"James Webb / NIRCam");
    visionMenu->Add(1021,L"James Webb native field of view");
    visionMenu->Add(1000,L"Free camera");
    visionMenu->Add(1001,L"Human vision (approx.)");
    visionMenu->Add(1002,L"Canon EF 50mm f/1.2L (Lensfun)");
    visionMenu->Add(1003,L"Nikkor 14-24mm at 14mm (Lensfun)");
    visionMenu->Add(1004,L"ZEISS Otus 85mm (Lensfun)");
    visionMenu->Add(1005,L"Ideal 200mm f/4 telephoto");
    visionMenu->Add(1006,L"ZEISS Distagon 35mm f/2 (Lensfun)");
    visionMenu->Separator();
    visionMenu->Add(1326,L"Stellar corona sprites on (default)");
    visionMenu->Add(1327,L"Stellar corona sprites off");
    visionMenu->Add(1220,L"Flare off");
    visionMenu->Add(1221,L"Subtle flare - default");
    visionMenu->Add(1222,L"Standard flare");
    visionMenu->Separator();
    visionMenu->Add(1223,L"Reference glare on - default");
    visionMenu->Add(1224,L"Reference glare off");
    viewMenu->Group(visionMenu,L"Vision / Lens");
    auto* exposureMenu=engineMenu.NewPage();
    exposureMenu->Add(1200,L"HDR tone mapping (F7)");
    exposureMenu->Add(1201,L"Pure exposure (F7)");
    exposureMenu->Add(1202,L"Free camera / human vision auto exposure on");
    exposureMenu->Add(1203,L"Free camera / human vision auto exposure off");
    exposureMenu->Add(1204,L"Free camera / human vision black hole assist on");
    exposureMenu->Add(1205,L"Free camera / human vision black hole assist off");
    exposureMenu->Separator();
    const wchar_t* exposureNames[] = {L"-8 EV", L"-4 EV", L"-2 EV", L"0 EV", L"+2 EV", L"+4 EV", L"+8 EV", L"+12 EV", L"+16 EV"};
    for (int level = 0; level < 9; ++level)
        exposureMenu->Add(1100 + level,exposureNames[level]);
    viewMenu->Group(exposureMenu,L"Exposure / HDR");
    auto* performance=engineMenu.NewPage();
    auto* graphics=engineMenu.NewPage();
    for(int i=0;i<int(presets.size());++i)graphics->Add(PresetCommand+i,presets[i].name);
    performance->Group(graphics,L"Graphics preset");
    performance->Slider(ResolutionCommand,L"Render resolution",renderPercent);
    performance->Add(GraphCommand,L"Performance graph");
    auto* effects=engineMenu.NewPage();
    effects->Add(PostCommand,postSettings.front().label);
    effects->Separator();
    for(int i=1;i<int(postSettings.size());++i)effects->Add(PostCommand+i,postSettings[i].label);
    performance->Group(effects,L"Post-processing");
    performance->Separator();
    auto* shadows=engineMenu.NewPage();
    for(int i=0;i<int(shadowLevels.size());++i)shadows->Add(ShadowCommand+i,shadowLevels[i]);
    performance->Group(shadows,L"Shadow");
    performance->Add(SkinScatteringCommand,L"Skin subsurface scattering");
    constexpr auto internetLabel=L"Allow internet for weather and auroras this session";
    auto* weather=engineMenu.NewPage();
    weather->Add(WeatherModeCommand,L"Randomized (default)");
    weather->Add(WeatherModeCommand+1,L"Live (Earth, Open-Meteo)");
    weather->Separator();
    weather->Add(WeatherInternetCommand,internetLabel);
    performance->Group(weather,L"Weather");
    auto* aurora=engineMenu.NewPage();
    aurora->Add(AuroraCommand+int(AuroraMode::Off),L"Off");
    aurora->Add(AuroraCommand+int(AuroraMode::Half),L"Half (50% brightness and samples)");
    aurora->Add(AuroraCommand+int(AuroraMode::Full),L"Full");
    aurora->Add(AuroraCommand+int(AuroraMode::Randomized),L"Randomized (default)");
    aurora->Add(AuroraCommand+int(AuroraMode::Live),L"Live (Earth, NOAA Kp)");
    aurora->Separator();
    aurora->Add(AuroraInternetCommand,internetLabel);
    performance->Group(aurora,L"Aurora");
    auto* wildlife=engineMenu.NewPage();
    wildlife->Add(WildlifeGoreCommand,L"Off");
    wildlife->Add(WildlifeGoreCommand+1,L"Reduced (default)");
    wildlife->Add(WildlifeGoreCommand+2,L"Full");
    performance->Group(wildlife,L"Wildlife gore");
    performance->Separator();
#ifdef RENDER_ENGINE_DX12
    performance->Add(RayTracingMenuCommand,L"Hardware ray tracing",false,NativeDX12::HardwareRaysAvailable());
    auto* reconstruction=engineMenu.NewPage();
    const wchar_t* dlssModes[]={L"Off - native rendering (default)",L"DLSS Quality",L"DLSS Balanced",L"DLSS Performance",L"DLAA - native resolution"};
    for(int i=0;i<5;++i)reconstruction->Add(1350+i,dlssModes[i]);
    engineMenu.Radio(1350,1354,1350);
    performance->Group(reconstruction,L"NVIDIA DLSS (experimental)");
#endif
    performance->Add(1303,L"Cooler mode: 30 FPS / 50% resolution");
    performance->Separator();
    performance->Add(1300,L"30 FPS");
    performance->Add(1301,L"60 FPS");
    performance->Add(1302,L"120 FPS - default");
    performance->Add(UnlimitedFpsCommand,L"Unlimited");
    performance->Separator();
    performance->Add(1310,L"Black hole 50% in motion - paused view sharpens (default)");
    performance->Add(1311,L"Black hole 75% in motion - paused view sharpens");
    performance->Add(1312,L"Black hole 100% resolution");
    performance->Separator();
    performance->Add(1330,L"Black hole spin 0 - Schwarzschild");
    performance->Add(1331,L"Kerr spin 0.5");
    performance->Add(1332,L"Kerr spin 0.8 - default");
    performance->Add(1333,L"Kerr spin 0.98 - demanding");
    auto* charge=engineMenu.NewPage();
    const wchar_t* charges[]={L"Zero charge (default)",L"25% of the charge limit",L"50% of the charge limit",
        L"75% of the charge limit",L"90% of the charge limit"};
    for(int i=0;i<5;++i)charge->Add(1343+i,charges[i]);
    engineMenu.Radio(1343,1347,1343);
    performance->Group(charge,L"Gargantua electric charge");
    performance->Add(1340,L"Ray budget: 96 - faster / approximate");
    performance->Add(1341,L"Ray budget: 160 - default");
    performance->Add(1342,L"Ray budget: 256 - higher accuracy");
    UpdatePerformanceMenu();
    engineMenu.AddSettings(PlayerSettingsPath(true),performance);
    auto* activity=engineMenu.NewPage();
    activity->Add(1321,L"Stellar activity on - default");
    activity->Add(1320,L"Stellar activity off");
    activity->Separator();
    activity->Add(1322,L"Trigger eruption on visible stars");
    activity->Separator();
    activity->Add(1324,L"Warm stellar color - default (artistic)");
    activity->Add(1325,L"Natural stellar color (three-band spectrum)");
    viewMenu->Group(activity,L"Stellar activity");
    SetPropW(nativeWindow, L"RenderEngineWindow", window);
    originalWindowProcedure = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(nativeWindow, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(+[](HWND handle, UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            auto* glfwWindow=static_cast<GLFWwindow*>(GetPropW(handle,L"RenderEngineWindow"));
            auto* manager=glfwWindow?static_cast<WindowManager*>(glfwGetWindowUserPointer(glfwWindow)):nullptr;
            if (message==WM_COMMAND && manager) {
                if (LOWORD(wParam)==3030) manager->OpenMainMenu();
                else manager->HandleInterfaceCommand(LOWORD(wParam),HIWORD(wParam));
                return 0;
            }
            if (message==WM_SIZE && manager) manager->ResizeInterface();
            if(message==WM_MEASUREITEM){
                auto* item=reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
                if(item && item->CtlType==ODT_LISTBOX){item->itemHeight=UiTheme::Px(handle,item->CtlID==3020?35:33);return TRUE;}
            }
            if(message==WM_DRAWITEM && UiTheme::DrawList(reinterpret_cast<DRAWITEMSTRUCT*>(lParam)))return TRUE;
            if ((message==WM_CTLCOLORSTATIC || message==WM_CTLCOLOREDIT || message==WM_CTLCOLORLISTBOX) && manager) {
                const int id=GetDlgCtrlID(reinterpret_cast<HWND>(lParam));
                if(id==2100){
                    auto dc=reinterpret_cast<HDC>(wParam);
                    SetTextColor(dc,UiTheme::Text);
                    SetBkColor(dc,UiTheme::Raised);
                    SetDCBrushColor(dc,UiTheme::Raised);
                    return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
                }
                return reinterpret_cast<LRESULT>(id>=3000?manager->mainMenu.ControlColor(reinterpret_cast<void*>(wParam),id):
                    manager->scenePanel.ControlColor(reinterpret_cast<void*>(wParam)));
            }
            if (message==WM_GETMINMAXINFO && manager && !manager->fullscreen) {
                auto* bounds=reinterpret_cast<MINMAXINFO*>(lParam);
                // Offline photographs can exceed the desktop's work area.
                // Retain the system's normal limits for interactive windows.
                if(!IsWindowVisible(handle)){
                    bounds->ptMaxTrackSize.x=std::max(bounds->ptMaxTrackSize.x,8192L);
                    bounds->ptMaxTrackSize.y=std::max(bounds->ptMaxTrackSize.y,8192L);
                }
                bounds->ptMinTrackSize={900,640}; return 0;
            }
            return CallWindowProcW(originalWindowProcedure, handle, message, wParam, lParam);
        })));
    engineMenu.Create(nativeWindow);
    scenePanel.Create(nativeWindow);
    scenePanel.SetVisible(false);
    std::vector<std::string> quantumNames;
    for (const auto& example:QuantumStates::Examples()) quantumNames.push_back(example.name);
    mainMenu.Create(nativeWindow,quantumNames);
    EnumChildWindows(nativeWindow,+[](HWND control,LPARAM)->BOOL {
        SetPropW(control,L"RenderEnginePreviousControlProc",reinterpret_cast<HANDLE>(
            SetWindowLongPtrW(control,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(InterfaceKeyProcedure))));
        return TRUE;
    },0);
    if(!objectEditor.Create(nativeWindow,[this](double spin){
        blackHole.SetSpin(spin);sceneCacheValid=false;RefreshPanel();UpdateTitle();
    }))std::cerr<<"Object editor could not be created\n";
    if(!navigationPanel.Create(nativeWindow,
        [this](NavigationPanel::Mode mode,const std::string& query){
            if(mode==NavigationPanel::Mode::Finder)return navigationCatalog.Find(query,simulationTime);
            navigationPanel.SetScopeName(navigationScope.name);return navigationCatalog.Children(navigationScope,simulationTime);
        },[this](double radius){
            return navigationCatalog.PrepareNearby(inStarSystem?systemOriginAu:glm::dvec3(0),
                inStarSystem?starSystem.camera:cameraPos,radius,simulationTime);
        },[this](NavigationPanel::Action action,const NavigationEntry& entry){ActivateNavigation(action,entry);}))std::cerr<<"Navigation panels could not be created\n";
    if(!controlsPanel.Create(nativeWindow))std::cerr<<"Controls panel could not be created\n";
    OpenMainMenu();
    StartupScreen::Report(Stage::Ready);
#endif
    if(visible)glfwShowWindow(window);
}

void WindowManager::ReleaseGraphics() {
#ifdef _WIN32
    SaveCondition();
    if(addressDialog)DestroyWindow(addressDialog);
#endif
    environmentAudio.Stop();
    navigationPanel.Release();
    controlsPanel.Release();
    objectEditor.Release();
    vehicleInterior.Release();
    tesseractScene.Release();
    passageRenderer.Release();
    quantum.Release();
#ifdef RENDER_ENGINE_DX12
    reflectedEnvironment.Release();
    pendingReflectionEnvironment.Release();
#endif
    starSystem.Release();
    spaTv.Release();
    astronaut.Release();
    optics.Release();
    ReleaseOverlay();
    blackHole.Release();
    glDeleteVertexArrays(1, &VAO);
    if(floorVao)glDeleteVertexArrays(1,&floorVao);
    if(floorVbo)glDeleteBuffers(1,&floorVbo);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(flatShader);
    glDeleteProgram(phongShader);
#ifdef _WIN32
    const HWND nativeWindow = glfwGetWin32Window(window);
    EnumChildWindows(nativeWindow,+[](HWND control,LPARAM)->BOOL {
        const auto previous=GetPropW(control,L"RenderEnginePreviousControlProc");
        if (previous) SetWindowLongPtrW(control,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previous));
        RemovePropW(control,L"RenderEnginePreviousControlProc");
        return TRUE;
    },0);
    mainMenu.Release();
    scenePanel.Release();
    engineMenu.Release();
    SetWindowLongPtrW(nativeWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalWindowProcedure));
    RemovePropW(nativeWindow, L"RenderEngineWindow");
#endif
}

bool WindowManager::isClosed() {
    return glfwWindowShouldClose(window);
}

void WindowManager::SetMagnitudeLimit(float value){
    limitingMagnitude=glm::clamp(value,-2.f,30.f);SyncCameraMagnitude();sceneCacheValid=false;
    std::ostringstream message;message<<"Magnitude limit "<<std::fixed<<std::setprecision(2)<<EffectiveMagnitudeLimit();ShowStatusToast(message.str(),false);RefreshPanel();UpdateTitle();
}
double WindowManager::CameraMagnification() const {
    return CameraZoom::Magnification(interiorVehicle?75:LensCalibration::NavigationFieldOfView(visionProfile,lensAspect),fieldOfView);
}
void WindowManager::SetGalaxyMagnitudeLimit(float value){
    galaxyLimitingMagnitude=glm::clamp(value,-2.f,30.f);SyncCameraMagnitude();sceneCacheValid=false;RefreshPanel();UpdateTitle();
}
float WindowManager::EffectiveMagnitudeLimit() const {
    return LensCalibration::IsInstrument(visionProfile)
        ? LensCalibration::InstrumentMagnitudeLimit(visionProfile,limitingMagnitude,exposureEv)
        : CameraZoom::MagnitudeLimit(limitingMagnitude,CameraMagnification());
}
float WindowManager::EffectiveGalaxyMagnitudeLimit() const {
    return LensCalibration::IsInstrument(visionProfile)
        ? LensCalibration::InstrumentMagnitudeLimit(visionProfile,galaxyLimitingMagnitude,exposureEv)
        : CameraZoom::MagnitudeLimit(galaxyLimitingMagnitude,CameraMagnification());
}
void WindowManager::SyncCameraMagnitude(){
    blackHole.SetGalaxyMagnitudeLimit(EffectiveGalaxyMagnitudeLimit());
    const float next=EffectiveMagnitudeLimit();
    if(next!=appliedMagnitudeLimit){appliedMagnitudeLimit=next;blackHole.SetMagnitudeLimit(next);sceneCacheValid=false;}
}
