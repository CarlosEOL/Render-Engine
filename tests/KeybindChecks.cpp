#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "EngineMenu.h"
#include <iostream>
#include <stdexcept>

// Isolate keyboard polling from the user's real window and keyboard state.
static std::array<bool,GLFW_KEY_LAST+1> physical{};
extern "C" int glfwGetKey(GLFWwindow*,int key){return physical[key]?GLFW_PRESS:GLFW_RELEASE;}
static void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}

int wmain(int argc,wchar_t** argv)try{
    if(argc!=2)return 2;
    std::wstring file=argv[1];
    check(GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES,"use a fresh temporary settings file");
    check(WritePrivateProfileStringW(L"Performance",L"Preset",L"High",file.c_str()),"fixture");
    using C=Keybinds::Chord;
    const C manual{GLFW_KEY_D,GLFW_MOD_ALT},automatic{GLFW_KEY_D,GLFW_MOD_ALT|GLFW_MOD_SHIFT};
    EngineMenu menu;
    menu.AddSettings(file);
    menu.Resize(1050,720,96);
    int command=0;
    auto press=[&](int key){check(menu.Key(key,command) && command==0,"menu command leaked");};
    auto enter=[&]{press(GLFW_KEY_ENTER);};
    auto select=[&](int index){
        menu.Reset();menu.Move(525,0);menu.Advance(.3f);
        check(menu.Click(command) && menu.Open(),"settings tab");
        press(GLFW_KEY_DOWN);enter();
        const int group=index<Keybinds::count?Keybinds::actions[index].group:Keybinds::Groups;
        for(int i=0;i<=group;++i)press(GLFW_KEY_DOWN);
        enter();
        if(index<Keybinds::count){
            for(int i=0;i<=index;++i)if(Keybinds::actions[i].group==group)press(GLFW_KEY_DOWN);
            enter();
        }
        check(menu.Capturing(),"select shortcut");
    };
    auto& keys=menu.bindings;
    auto index=[](C key){return Keybinds::Find(Keybinds::Defaults(),key);};
    for(auto a:Keybinds::actions)check(keys.Resolve(a.logical)==a.logical,"default changed");
    select(index({GLFW_KEY_W}));
    menu.CaptureKey(GLFW_KEY_UP,GLFW_MOD_CONTROL);
    check(menu.Capturing(),"modifier cannot replace continuous movement");
    menu.CaptureKey(GLFW_KEY_UP,0);
    check(!menu.Capturing() && keys.Resolve({GLFW_KEY_W})==C{},"old binding still active");
    physical[GLFW_KEY_UP]=true;
    check(keys.Event(GLFW_KEY_UP,GLFW_MOD_SHIFT,GLFW_PRESS)==C{GLFW_KEY_W,GLFW_MOD_SHIFT} &&
          keys.Get(nullptr,GLFW_KEY_W)==GLFW_PRESS,"sprint on remapped key");
    check(keys.Event(GLFW_KEY_UP,0,GLFW_RELEASE)==C{GLFW_KEY_W,GLFW_MOD_SHIFT},"held action release");
    physical[GLFW_KEY_UP]=false;
    check(keys.Event(GLFW_KEY_UP,0,GLFW_PRESS,true)==C{GLFW_KEY_UP},"text editor navigation");
    keys.Release();
    select(index({GLFW_KEY_M}));press(GLFW_KEY_I);
    check(menu.Capturing() && keys.Name(GLFW_KEY_M)==L"M","swap without confirmation");
    press(GLFW_KEY_ESCAPE);
    check(!menu.Capturing() && keys.Name(GLFW_KEY_M)==L"M","cancel swap");
    select(index({GLFW_KEY_M}));press(GLFW_KEY_I);enter();
    check(keys.Resolve({GLFW_KEY_I})==C{GLFW_KEY_M} && keys.Resolve({GLFW_KEY_M})==C{GLFW_KEY_I},"swap");
    select(index(manual));menu.CaptureKey(GLFW_KEY_F4,GLFW_MOD_ALT);
    check(menu.Capturing(),"system shortcut reserved");
    menu.CaptureKey(GLFW_KEY_D,GLFW_MOD_CONTROL);
    select(index(automatic));menu.CaptureKey(GLFW_KEY_F12,0);
    check(keys.Resolve(manual)==C{} && keys.Resolve(automatic)==C{} &&
          keys.Resolve({GLFW_KEY_F12})==automatic,"dock bindings");
    check(keys.Prompts(std::wstring(L"Map (M)  I  Alt+M"))==L"Map (I)  M  Alt+M" &&
          keys.Prompts(std::string("Alt+D manual  Alt+Shift+D auto"))=="Ctrl+D manual  F12 auto","updated hints");
    physical[GLFW_KEY_D]=true;
    check(keys.Event(GLFW_KEY_D,GLFW_MOD_CONTROL,GLFW_PRESS)==manual &&
          keys.Get(nullptr,GLFW_KEY_D)==GLFW_RELEASE,"docking caused strafe");
    check(keys.Event(GLFW_KEY_D,0,GLFW_RELEASE)==manual,"modifier released early");
    EngineMenu restored;
    restored.AddSettings(file);
    check(restored.bindings.Current()==keys.Current(),"settings did not round trip");
    select(Keybinds::count);enter();
    EngineMenu reset;
    reset.AddSettings(file);
    check(keys.Current()==Keybinds::Defaults() && reset.bindings.Current()==keys.Current(),"reset defaults");
    wchar_t label[8]{};
    GetPrivateProfileStringW(L"Performance",L"Preset",L"",label,8,file.c_str());
    check(std::wstring(label)==L"High","reset changed unrelated settings");
    std::cout<<"Keyboard capture, polling, shortcuts, swaps, persistence and reset passed\n";
    return 0;
}catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';return 1;
}
