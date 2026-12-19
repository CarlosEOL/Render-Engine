// Standalone entry point. The sandbox never constructs WindowManager,
// connects to a server or modifies the player's saved settings.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#ifdef RENDER_ENGINE_DX12
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include "dx12/Dx12SceneBridge.h"
#endif
#include "Astronaut.h"
#include "AppearancePreset.h"
#include "FacePresets.h"
#include "Astronomy.h"
#include "SpawnCatalog.h"
#include <glm/gtc/matrix_transform.hpp>
#include <filesystem>
#include <iostream>
#include <chrono>
#include <thread>
#include <memory>
#include <string_view>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <charconv>
#include <cctype>
#include <format>
#include "SandboxLibrary.h"
#include "SandboxStage.h"
#include "SandboxOverlay.h"
#include "SandboxWorld.h"

namespace Sandbox {
constexpr float studioFov=32.f;
constexpr double frameStep=1./60.;
#ifdef RENDER_ENGINE_DX12
constexpr auto backend="DX12";
#else
constexpr auto backend="OpenGL";
#endif
namespace fs=std::filesystem;
using V=glm::vec3;
constexpr const char* backgrounds[]={"Studio","Black","Earth","Gargantua"};
constexpr V keys[]={{.48f,.65f,.79f},{-.78f,.35f,.55f},{.26f,.43f,-.85f},{0,1,.09f}};

void SaveFrame(const fs::path& output,int w,int h){
    if(!SuitPanel::DrawingReady())throw std::runtime_error("GDI+ unavailable");
    if(output.has_parent_path())fs::create_directories(output.parent_path());
    std::vector<unsigned char> pixels(size_t(w)*h*4);
    glReadBuffer(GL_BACK);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Frame readback failed");
    for(size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);
    Gdiplus::Bitmap image(w,h,-4*w,PixelFormat32bppRGB,pixels.data()+size_t(w)*4*(h-1));
    constexpr CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    if(image.Save(output.c_str(),&png)!=Gdiplus::Ok)throw std::runtime_error("Could not save "+output.string());
    std::cout<<"Saved "<<output.string()<<'\n';
}

struct View {
    V target{};
    float yaw=0,pitch=0,distance=4.6f;
    V Direction()const{return {std::cos(pitch)*std::sin(yaw),std::sin(pitch),std::cos(pitch)*std::cos(yaw)};}
    void Reset(const Subject& s){
        target={0,s.centre,0};
        yaw=s.Person()?0.f:.72f;
        if(s.Person() && s.id>=int(Clip::Kestrel))yaw=s.id==int(Clip::Chair)?.95f:1.25f;
        pitch=s.Person()?.06f:.23f;
        distance=s.radius*(s.Person()?5.1f:4.6f);
        if(s.group==Group::Props && Fleet::Game(s.id)){
            // The controls face -Z. Look down onto the hands and felt for
            // card games, but keep the reels almost square to the camera.
            const bool table=Fleet::GameIndex(s.id)<2;
            yaw=glm::radians(table?165.f:158.f);
            pitch=glm::radians(table?38.f:11.f);
        }
        if(s.Person() && s.id==int(Clip::Bed)){
            target={.21f,.81f,0};
            yaw=.35f;
            pitch=.54f;
            distance=4.25f;
        }
    }
    void Zoom(float factor,const Subject& s){
        distance=std::clamp(distance*factor,std::max(.055f,.004f*s.radius),s.radius*32.f);
    }
};

std::string Slug(std::string_view s){
    std::string name;
    for(unsigned char c:s)if(std::isalnum(c))name+=char(std::tolower(c));
    return name;
}

struct Options {
    std::vector<Subject> items=Library();
    View view;
    int index=int(Clip::HoldHands),width=1152,height=720,frames=1,rate=30;
    int outfit=0,background=0,light=0,lens=0,hair=0;
    float ev=0,speed=1;
    double time=0;
    bool woman=false,playing=true,warp=false,overlay=true,help=false,save=false;
    bool hdr=true,ao=true,lamp=false,rays=false,wire=false,visor=false,clouds=true;
    fs::path output;
    Appearance::Look look;
    Options(){
        look[Appearance::Top]=1;
        look[Appearance::Bottom]=1;
    }
    bool LoadAppearance(const fs::path& path){
        Appearance::Profile profile;
        if(path.extension()!=".xml" || !Appearance::Load(path,profile))return false;
        look=profile.look;
        outfit=look[Appearance::Mode];
        woman=profile.body==1;
        hair=int(profile.hair);
        return true;
    }
    const Subject& Item()const{return items[index];}
    float Fov()const{return lens?LensCalibration::NavigationFieldOfView(lens,float(width)/height):studioFov;}
    float EyeDistance()const{
        return view.distance*std::tan(.5f*glm::radians(studioFov))/std::tan(.5f*glm::radians(Fov()));
    }
    void Select(int i){
        index=(i+int(items.size()))%int(items.size());
        view.Reset(Item());
        time=0;
    }
    void Seek(double t){
        time=std::fmod(t,Item().Duration());
        if(time<0)time+=Item().Duration();
    }
    void NextGroup(int delta){
        const auto group=Item().group;
        do Select(index+delta);while(Item().group==group);
        if(delta<0)while(index>0 && items[index-1].group==Item().group)Select(index-1);
    }
    void Focus(std::string_view part){
        view.Reset(Item());
        if(!Item().Person())return;
        const bool pair=index==int(Clip::HoldHands);
        if(index==int(Clip::Bed)){
            view.target={part=="head"?-.69f:part=="knees"?.57f:0.f,.88f,0};
            view.distance=1.9f;
            view.pitch=.76f;
        }else if(part=="knees"){
            view.target={pair?-.51f:0,.48f,.18f};
            view.distance=1.65f;
            view.yaw=1.85f;
        }else if(part=="head"){
            view.target={pair?-.51f:0,1.74f,.03f};
            view.distance=1.16f;
        }else if(index==int(Clip::Pistol) || index==int(Clip::Carbine)){
            view.target={0,1.52f,.43f};
            view.distance=1.21f;
        }else{
            view.target={0,pair?.97f:1.34f,pair?.22f:.36f};
            view.distance=pair?1.55f:2.f;
        }
        if(index<int(Clip::Kestrel) || index==int(Clip::Pistol) || index==int(Clip::Carbine))
            view.target.y*=Appearance::HeightScale(look);
    }
    bool Parse(int argc,char** argv){
        std::string focus;
        float yaw=0,pitch=0,zoom=1;
        bool setYaw=false,setPitch=false,captureUI=false;
        for(int i=1;i<argc;++i){
            const std::string_view arg=argv[i];
            auto value=[&]()->std::string_view{
                if(++i>=argc)throw std::runtime_error("Missing value for "+std::string(arg));
                return argv[i];
            };
            auto number=[&](auto lo,auto hi){
                auto x=lo;
                const auto v=value();
                const auto end=v.data()+v.size();
                const auto result=std::from_chars(v.data(),end,x);
                if(result.ec!=std::errc{} || result.ptr!=end || !(x>=lo && x<=hi))
                    throw std::runtime_error("Invalid value for "+std::string(arg));
                return x;
            };
            const auto detail=[&](Appearance::Field field){
                const auto name=Slug(value());
                const auto& option=Appearance::options[field];
                for(int n=0;n<=option.Max();++n)if(Slug(option.choices[n])==name){
                    look[field]=std::uint8_t(n);
                    return;
                }
                throw std::runtime_error("Unknown "+std::string(option.label));
            };
            if(arg=="--list"){
                for(const auto& s:items)std::cout<<groups[int(s.group)]<<"  "<<s.name<<'\n';
                return false;
            }else if(arg=="--help"){
                std::cout<<"Render Sandbox | "<<backend<<"\n"
                    "--list | --model NAME | --clip NAME   --woman --hair 0..3 --outfit suit|civilian|mixed\n"
                    "--collection rose|noir|bikini|leotard|g-string\n"
                    "--face balanced|high-bridge|high-cheeks|strong-jaw|soft-oval|angular\n"
                    "--height-inches 59..83 --facial-hair clean-shaven|stubble|moustache|goatee|short-beard|full-beard\n"
                    "--skin-detail none|freckles|beauty-marks|blemishes|vitiligo --scars none|brow|cheek|chin|multiple --bruises 0..100\n"
                    "--appearance FILE.xml   Load an exported crew appearance before other overrides\n"
                    "--background studio|black|earth|gargantua   --light 0..3 --lamp --auto --ev -8..8 --no-ao --no-clouds\n"
                    "--wire --visor --lens INDEX (0 to "<<LensCalibration::profileCount-1<<")\n"
                    "--focus head|hands|knees --yaw DEGREES --pitch DEGREES --zoom FACTOR --paused --time SECONDS\n"
                    "--capture FILE.png [--frames N --fps 30 --ui] --width PX --height PX --no-ui\n"
                    "DX12 only: --warp (software) or --rays. Press F1 for interactive controls.\n";
                return false;
            }else if(arg=="--model" || arg=="--clip"){
                const auto name=Slug(value());
                auto it=std::find_if(items.begin(),items.end(),[&](const auto& s){return Slug(s.name)==name;});
                if(it==items.end() || (arg=="--clip" && !it->Person()))throw std::runtime_error("Unknown subject. Use --list.");
                index=int(it-items.begin());
            }else if(arg=="--appearance"){
                if(!LoadAppearance(value()))throw std::runtime_error("Cannot load crew appearance XML");
            }else if(arg=="--height-inches"){
                look[Appearance::Height]=Appearance::HeightSetting(number(59,83));
            }else if(arg=="--facial-hair"){
                detail(Appearance::FacialHair);
            }else if(arg=="--skin-detail"){
                detail(Appearance::Blemishes);
            }else if(arg=="--scars"){
                detail(Appearance::Scars);
            }else if(arg=="--bruises"){
                const int strength=number(0,100);
                look[Appearance::Bruises]=std::uint8_t(strength);
                const auto paired=std::uint8_t(9*((7*strength+50)/100));
                look[Appearance::TorsoBruises]=look[Appearance::ArmBruises]=look[Appearance::LegBruises]=paired;
            }else if(arg=="--face"){
                const auto name=Slug(value());
                int index=0;
                while(index<FacePresets::count && Slug(FacePresets::shapes[index].name)!=name)++index;
                if(index>=FacePresets::count)throw std::runtime_error("Unknown face preset");
                FacePresets::Apply(look,index);
            }else if(arg=="--collection"){
                const auto name=Slug(value());
                const auto& sets=Appearance::collection;
                const auto it=std::find_if(std::begin(sets),std::end(sets),[&](const auto& set){return Slug(set.name)==name;});
                if(it==std::end(sets))throw std::runtime_error("Unknown clothing set");
                it->Wear(look);
                outfit=1;
            }else if(arg=="--outfit"){
                const auto s=value();
                if(s=="suit")outfit=0;
                else if(s=="civilian")outfit=1;
                else if(s=="mixed")outfit=2;
                else throw std::runtime_error("Unknown outfit");
            }else if(arg=="--background"){
                const auto name=Slug(value());
                background=0;
                while(background<int(std::size(backgrounds)) && Slug(backgrounds[background])!=name)++background;
                if(background==std::size(backgrounds))throw std::runtime_error("Unknown background");
            }else if(arg=="--focus")focus=value();
            else if(arg=="--time")time=number(0.,86400.);
            else if(arg=="--light")light=number(0,3);
            else if(arg=="--lens")lens=number(0,LensCalibration::profileCount-1);
            else if(arg=="--hair")hair=number(0,3);
            else if(arg=="--width")width=number(320,4096);
            else if(arg=="--height")height=number(200,4096);
            else if(arg=="--frames")frames=number(1,600);
            else if(arg=="--fps")rate=number(1,60);
            else if(arg=="--ev")ev=number(-8.f,8.f);
            else if(arg=="--yaw"){yaw=number(-360.f,360.f);setYaw=true;}
            else if(arg=="--pitch"){pitch=number(-88.f,88.f);setPitch=true;}
            else if(arg=="--zoom")zoom=number(.04f,100.f);
            else if(arg=="--capture")output=value();
            else if(arg=="--woman")woman=true;
            else if(arg=="--visor")visor=true;
            else if(arg=="--ui")captureUI=true;
            else if(arg=="--no-ui")overlay=false;
            else if(arg=="--paused")playing=false;
            else if(arg=="--auto")hdr=false;
            else if(arg=="--no-ao")ao=false;
            else if(arg=="--no-clouds")clouds=false;
            else if(arg=="--lamp")lamp=true;
            else if(arg=="--wire")wire=true;
            else if(arg=="--warp")warp=true;
            else if(arg=="--rays")rays=true;
            else throw std::runtime_error("Unknown option "+std::string(arg));
        }
        if(!output.empty()){
            if(output.extension()!=".png")throw std::runtime_error("Specify a .png capture path");
            overlay=captureUI;
        }else if(frames!=1)throw std::runtime_error("--frames requires --capture");
#ifndef RENDER_ENGINE_DX12
        if(warp || rays)throw std::runtime_error("Use Render-Sandbox-DX12.exe for WARP or ray tracing");
#endif
        if(warp && rays)throw std::runtime_error("Hardware ray tracing is unavailable on WARP");
        view.Reset(Item());
        if(focus=="head" || focus=="hands" || focus=="knees")Focus(focus);
        else if(!focus.empty())throw std::runtime_error("Unknown focus target");
        if(setYaw)view.yaw=glm::radians(yaw);
        if(setPitch)view.pitch=glm::radians(pitch);
        view.Zoom(1.f/zoom,Item());
        Seek(time);
        return true;
    }
};
}

namespace Sandbox {
class Preview {
    GLFWwindow* window=nullptr;
    Options o;
    Astronaut actors;
    SandboxActors::Playback motion;
    SandboxStage studio;
    SandboxWorld world;
    SandboxWildlife wildlife;
    SandboxOverlay ui;
    CameraOptics optics;
    int drag=0;
    glm::dvec2 previous{};
    std::string note;
    double until=0;
    bool bridge=false;

    void Notify(std::string message){
        note=std::move(message);
        std::cout<<note<<'\n';
        until=glfwGetTime()+2;
    }
    void Key(int key,int action,int mods){
        if(action==GLFW_RELEASE || (action==GLFW_REPEAT && key!=GLFW_KEY_LEFT && key!=GLFW_KEY_RIGHT &&
               key!=GLFW_KEY_EQUAL && key!=GLFW_KEY_MINUS))return;
        if(key>=GLFW_KEY_1 && key<=GLFW_KEY_8){o.Select(key-GLFW_KEY_1);return;}
        switch(key){
        case GLFW_KEY_ESCAPE:glfwSetWindowShouldClose(window,true);break;
        case GLFW_KEY_F1:o.help=!o.help;o.overlay=true;break;
        case GLFW_KEY_F2:o.overlay=!o.overlay;o.help=false;break;
        case GLFW_KEY_F12:o.save=true;break;
        case GLFW_KEY_SPACE:o.playing=!o.playing;break;
        case GLFW_KEY_LEFT:case GLFW_KEY_RIGHT:
            o.Seek(o.time+(key==GLFW_KEY_LEFT?-frameStep:frameStep));o.playing=false;break;
        case GLFW_KEY_LEFT_BRACKET:o.speed=std::max(.125f,o.speed*.5f);break;
        case GLFW_KEY_RIGHT_BRACKET:o.speed=std::min(4.f,o.speed*2.f);break;
        case GLFW_KEY_TAB:o.NextGroup(mods&GLFW_MOD_SHIFT?-1:1);break;
        case GLFW_KEY_UP:o.Select(o.index-1);break;
        case GLFW_KEY_DOWN:o.Select(o.index+1);break;
        case GLFW_KEY_R:o.view.Reset(o.Item());break;
        case GLFW_KEY_J:o.Focus("hands");break;
        case GLFW_KEY_K:o.Focus("head");break;
        case GLFW_KEY_U:o.Focus("knees");break;
        case GLFW_KEY_M:o.woman=!o.woman;break;
        case GLFW_KEY_Z:{
            const int index=(FacePresets::Find(actors.look)+1)%FacePresets::count;
            FacePresets::Apply(actors.look,index);
            Notify(FacePresets::shapes[index].name);
            break;
        }
        case GLFW_KEY_C:o.outfit=(o.outfit+1)%(o.index==int(Clip::HoldHands)?3:2);break;
        case GLFW_KEY_X:{
            const auto& sets=Appearance::collection;
            int i=0;
            while(i<int(std::size(sets)) && !sets[i].Matches(actors.look))++i;
            if(i==int(std::size(sets)))i=-1;
            if(++i==int(std::size(sets))){
                for(const auto field:{Appearance::Top,Appearance::Bottom,Appearance::FabricColor,
                                      Appearance::Hosiery,Appearance::Footwear})
                    actors.look[field]=o.look[field];
                o.outfit=o.look[Appearance::Mode];
                Notify("Original outfit");
            }else{
                sets[i].Wear(actors.look);
                o.outfit=1;
                Notify(sets[i].name);
            }
            break;
        }
        case GLFW_KEY_H:o.hair=(o.hair+1)%CrewStyles::Count;break;
        case GLFW_KEY_V:o.visor=!o.visor;break;
        case GLFW_KEY_B:o.background=(o.background+1)%std::size(backgrounds);break;
        case GLFW_KEY_Y:o.clouds=!o.clouds;Notify(o.clouds?"Earth clouds on":"Earth clouds off");break;
        case GLFW_KEY_L:
            if(o.background<2)o.light=(o.light+1)%std::size(keys);
            else Notify("The scene supplies the light in orbit");
            break;
        case GLFW_KEY_T:o.hdr=!o.hdr;break;
        case GLFW_KEY_F:o.lamp=!o.lamp;Notify(o.lamp?"Flashlight on":"Flashlight off");break;
        case GLFW_KEY_W:o.wire=!o.wire;break;
        case GLFW_KEY_P:{
            auto& p=actors.look[Appearance::Personality];
            p=(p+1)%(Appearance::options[Appearance::Personality].Max()+1);
            Notify(Appearance::options[Appearance::Personality].choices[p]);break;
        }
        case GLFW_KEY_N:o.lens=(o.lens+1)%LensCalibration::profileCount;Notify(CameraOptics::Name(o.lens));break;
        case GLFW_KEY_MINUS:o.ev=std::max(-8.f,o.ev-.25f);break;
        case GLFW_KEY_EQUAL:o.ev=std::min(8.f,o.ev+.25f);break;
        case GLFW_KEY_O:o.ao=!o.ao;Notify(o.ao?"Screen occlusion on":"Screen occlusion off");break;
#ifdef RENDER_ENGINE_DX12
        case GLFW_KEY_G:
            if(!NativeDX12::HardwareRaysAvailable())Notify("Hardware ray tracing unavailable");
            else o.rays=NativeDX12::SetHardwareRays(!o.rays);
            break;
        case GLFW_KEY_D:
            if(!NativeDX12::DlssAvailable())Notify("DLSS unavailable");
            else{
                NativeDX12::SetDlssMode(NativeDX12::DlssMode((int(NativeDX12::GetDlssMode())+1)%5));
                Notify(NativeDX12::DlssStatus());
            }
            break;
#else
        case GLFW_KEY_G:case GLFW_KEY_D:Notify("Use the DX12 sandbox for ray tracing and DLSS");break;
#endif
        }
    }
    glm::dvec2 Cursor(){
        double x,y;
        int width,height;
        glfwGetCursorPos(window,&x,&y);
        glfwGetWindowSize(window,&width,&height);
        return {x*o.width/std::max(1,width),y*o.height/std::max(1,height)};
    }
    void Drag(){
        const auto p=Cursor();
        const auto delta=glm::vec2(p-previous);
        previous=p;
        auto& v=o.view;
        if(drag==1){
            v.yaw-=.006f*delta.x;
            v.pitch=std::clamp(v.pitch+.006f*delta.y,-1.54f,1.54f);
        }else if(drag==2){
            const auto axis=v.Direction();
            const auto right=glm::normalize(glm::cross(V(0,1,0),axis));
            v.target+=(glm::cross(axis,right)*delta.y-right*delta.x)*
                (2.f*v.distance*std::tan(.5f*glm::radians(studioFov))/std::max(o.height,1));
        }else if(drag==3){
            o.playing=false;
            o.Seek(std::clamp((p.x/std::max(1,o.width)-.1)/.8,0.,.999999)*o.Item().Duration());
        }
    }
    void Click(int button,int action){
        if(action==GLFW_RELEASE){drag=0;return;}
        previous=Cursor();
        drag=button==GLFW_MOUSE_BUTTON_RIGHT?2:1;
        if(o.overlay && drag==1 && previous.y>=o.height-75){
            const double x=previous.x-.1*o.width,r=.9*o.width-previous.x;
            if(x>=0 && r>=0){
                if(previous.y>o.height-40)drag=3;
                else{
                    drag=0;
                    const int span=o.width-2*(o.width/10-18);
                    if(r<88 && span>=410)o.help=!o.help;
                    else if(r<180 && span>=555)o.overlay=false;
                    else if(r>=187 && r<=296 && span>=705){
                        o.playing=false;
                        o.Seek(o.time+(r>273?-frameStep:frameStep));
                    }
                    else o.playing=!o.playing;
                }
            }
        }
        Drag();
    }
    static Preview& Instance(GLFWwindow* w){return *static_cast<Preview*>(glfwGetWindowUserPointer(w));}
    void Open(){
        if(!glfwInit())throw std::runtime_error("Cannot initialize GLFW");
        glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
#ifdef RENDER_ENGINE_DX12
        glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API);
        NativeDX12::ConfigureSceneBridge(false,o.warp);
#else
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
#endif
        const std::string title=std::string("Render Sandbox   /   ")+backend+(o.warp?"   /   WARP":"");
        std::cout<<title<<'\n';
        window=glfwCreateWindow(o.width,o.height,title.c_str(),nullptr,nullptr);
        if(!window)throw std::runtime_error("Cannot create preview window");
#ifdef RENDER_ENGINE_DX12
        NativeDX12::InitializeSceneBridge(glfwGetWin32Window(window));
        bridge=true;
        NativeDX12::SetSceneSwapInterval(1);
        if(o.rays && !NativeDX12::SetHardwareRays(true))throw std::runtime_error("Hardware ray tracing unavailable");
#else
        glfwMakeContextCurrent(window);
        if(!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))throw std::runtime_error("GLAD unavailable");
        bridge=true;
        glfwSwapInterval(1);
#endif
        glEnable(GL_DEPTH_TEST);
        glViewport(0,0,o.width,o.height);
        if(!actors.Prepare() || !optics.Initialize())throw std::runtime_error("Failed to load preview graphics");
        actors.look=o.look;
        optics.SetAutoExposure(true);
        glfwSetWindowUserPointer(window,this);
        glfwSetDropCallback(window,[](GLFWwindow* w,int count,const char** paths){
            auto& app=Instance(w);
            if(count!=1 || !app.o.LoadAppearance(std::u8string(reinterpret_cast<const char8_t*>(paths[0])))){
                app.Notify("Drop one exported appearance XML file");
                return;
            }
            app.actors.look=app.o.look;
            if(!app.o.Item().Person())app.o.Select(int(Clip::Idle));
            app.Notify("Loaded appearance for this preview");
        });
        glfwSetKeyCallback(window,[](GLFWwindow* w,int k,int,int action,int mods){Instance(w).Key(k,action,mods);});
        glfwSetCursorPosCallback(window,[](GLFWwindow* w,double,double){Instance(w).Drag();});
        glfwSetMouseButtonCallback(window,[](GLFWwindow* w,int b,int a,int){Instance(w).Click(b,a);});
        glfwSetScrollCallback(window,[](GLFWwindow* w,double,double y){
            auto& o=Instance(w).o;o.view.Zoom(std::exp(-float(y)*.13f),o.Item());
        });
        if(o.output.empty()){
            glfwSetWindowSizeLimits(window,600,400,GLFW_DONT_CARE,GLFW_DONT_CARE);
            glfwShowWindow(window);
        }
    }
    std::string Caption()const{
        if(until>glfwGetTime())return note;
        std::string text=groups[int(o.Item().group)];
        if(o.Item().Person()){
            text+=o.index==int(Clip::HoldHands)?"  /  Pair":o.woman?"  /  Female":"  /  Male";
            text+=o.outfit==1?"  /  Civilian":o.outfit==2 && o.index==int(Clip::HoldHands)?"  /  Mixed":"  /  Suit";
        }
        return text+std::format("    {}    {}{}  {:+.2f} EV    {}{}",backgrounds[o.background],
            o.wire?"Wire  ":"",o.hdr?"HDR":optics.UsesAutoExposure(o.lens,o.hdr)?"Auto":"Fixed",
            o.ev,backend,o.warp?" WARP":o.rays?" DXR":"");
    }
    void Frame(float dt,int frame);
public:
    ~Preview(){
        if(bridge){
            ui.Release();studio.Release();world.Release();wildlife.Release();actors.Release();optics.Release();
#ifdef RENDER_ENGINE_DX12
            NativeDX12::ReleaseSceneBridge();
#endif
        }
        if(window){glfwDestroyWindow(window);glfwTerminate();}
    }
    int Run(int argc,char** argv);
};

void Preview::Frame(float dt,int frame){
    const Subject& item=o.Item();
    const float fov=o.Fov();
    const auto eye=o.view.target+o.EyeDistance()*o.view.Direction();
    const V front=-o.view.Direction();
    const V up=glm::normalize(glm::cross(glm::cross(front,V(0,1,0)),front));
    const auto view=glm::lookAt(V(0),front,up);
    const float aspect=float(o.width)/o.height;
    const auto projection=glm::perspective(glm::radians(fov),aspect,float(.04/Astronomy::metresPerAu),20000.f);
    const auto vp=projection*view;
    const V light=glm::normalize(keys[o.light]);
    const bool animal=item.group==Group::Wildlife;
    if(item.Person()){
        actors.haircuts.fill(std::uint8_t(o.hair));
        actors.visorRaised=o.visor;
        if(!motion.Stage(actors,Clip(item.id),o.time,eye,o.woman,o.outfit!=1,o.outfit==2))
            throw std::runtime_error("Could not stage animation");
    }else{
        StageModel(actors,item,eye,o.time);
        motion.footCount=animal?SandboxWildlife::Feet(item.id,o.time,motion.feet):0;
        motion.travel=animal?float(o.time)*SandboxWildlife::Speed(item.id):0.f;
    }
    const CameraOptics::Flashlight lamp{{.14f,-.09f,0},glm::normalize(V(-.05f,.03f,-1)),680.f,true};
    const std::span<const CameraOptics::Flashlight> lights(&lamp,o.lamp?1:0);
    actors.LightVisors(glm::mat3(view),lights);
    int w=o.width,h=o.height;
#ifdef RENDER_ENGINE_DX12
    const auto resolution=NativeDX12::PrepareSceneReconstruction(w,h,false);
    if(NativeDX12::ReconstructionNeedsFrame()){w=resolution.x;h=resolution.y;}
    const auto before=NativeDX12::RayPassCount();
#endif
    glViewport(0,0,w,h);
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    optics.SetBlackHoleHint({-1,-1,0});
    optics.SetStellarHint({-1,-1,0});
    optics.SetSystemSources({},0);
    optics.BeginFrame();
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    if(o.background>=2){
        // Draw before the world's ray resolve and atmosphere composition.
        Astronaut::PreviewFrame preview(o.time);
        preview.wire=o.wire;
        if(animal)preview.wildlife=[&](const glm::mat4& camera,V key){
            wildlife.Draw(item.id,camera,eye,key,o.time);
        };
        world.Draw(o.background==2,o.clouds,actors,optics,vp,front,up,fov,aspect,o.lens,o.hdr,preview);
    }else{
        if(!o.background)studio.Draw(vp,eye,light,item.Scale(),item.floor,motion.travel,motion.footCount,motion.feet);
        glPolygonMode(GL_FRONT_AND_BACK,o.wire?GL_LINE:GL_FILL);
#ifdef RENDER_ENGINE_DX12
        if(!o.wire)NativeDX12::BeginRayScene({vp,V(0),light,std::max(100.f,item.radius*12)});
#endif
        if(animal)wildlife.Draw(item.id,vp,eye,light,o.time);
        else actors.Draw(vp,light,o.time);
    }
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    bool screenAO=o.ao && !o.wire;
#ifdef RENDER_ENGINE_DX12
    if(o.background<2 && NativeDX12::CapturingRayScene())NativeDX12::ResolveRayScene();
    screenAO=screenAO && NativeDX12::RayPassCount()==before;
#endif
    if(o.lamp || screenAO)optics.SetFlashlights(lights,projection,true,0,{},screenAO);
    glViewport(0,0,o.width,o.height);
    optics.Render(o.lens,fov,o.ev,o.hdr,.45f,false,dt);
    if(o.overlay && !o.save)ui.Draw(o.width,o.height,item.name,Caption(),o.time,item.Duration(),o.playing,o.speed,o.help);
    if(!o.output.empty() || o.save){
        auto path=o.output;
        if(o.save){
            const auto stamp=std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            path=fs::path("captures")/std::format("{}-{}.png",Slug(item.name),stamp);
        }else if(o.frames>1)path.replace_filename(path.stem().string()+std::format("-{:04}.png",frame));
        SaveFrame(path,o.width,o.height);
        if(o.save)Notify("Saved "+path.string());
        o.save=false;
    }
#ifdef RENDER_ENGINE_DX12
    NativeDX12::PresentScene();
#else
    glfwSwapBuffers(window);
#endif
}

int Preview::Run(int argc,char** argv){
    if(!o.Parse(argc,argv))return 0;
    const bool capture=!o.output.empty();
    if(capture)o.output=fs::absolute(o.output);
    // Assets are deployed beside the sandbox, independent of the caller's working directory.
    wchar_t path[32768];
    const auto size=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if(!size || size>=std::size(path))throw std::runtime_error("Cannot locate the sandbox assets");
    fs::current_path(fs::path(path).parent_path());
    Open();
    std::cout<<o.items.size()<<" subjects. Previewing "<<o.Item().name<<'\n';
    const double start=o.time;
    using Clock=std::chrono::steady_clock;
    auto previousFrame=Clock::now();
    for(int frame=0;!glfwWindowShouldClose(window);){
        const auto now=Clock::now();
        const double elapsed=std::min(.10,std::chrono::duration<double>(now-previousFrame).count());
        previousFrame=now;
        if(capture)o.Seek(start+double(frame)/o.rate);
        else if(o.playing)o.Seek(o.time+elapsed*o.speed);
        glfwPollEvents();
        glfwGetFramebufferSize(window,&o.width,&o.height);
        if(o.width<=0 || o.height<=0){
            if(capture)throw std::runtime_error("Empty preview framebuffer");
            glfwWaitEventsTimeout(.1);continue;
        }
        Frame(capture?1.f/o.rate:float(elapsed),frame);
        ++frame;
        if(capture && frame>=o.frames)break;
        std::this_thread::sleep_until(now+std::chrono::microseconds(o.warp?33333:16667));
    }
#ifdef RENDER_ENGINE_DX12
    if(NativeDX12::SceneValidationErrors())throw std::runtime_error("DX12 reported rendering errors");
#endif
    return 0;
}
}

int main(int argc,char** argv){
    std::cout<<std::unitbuf;
    try{return std::make_unique<Sandbox::Preview>()->Run(argc,argv);}
    catch(const std::exception& error){std::cerr<<"Render Sandbox: "<<error.what()<<'\n';return 1;}
}
