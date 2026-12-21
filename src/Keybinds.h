#pragma once
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <string>
#include <utility>

// Existing gameplay actions consume canonical GLFW keys. Remap at the input
// boundary so menu commands, scripted checks and network actions stay logical.
class Keybinds {
public:
    struct Chord {
        int key=0,mods=0;
        bool operator==(const Chord&)const=default;
        int Code()const{return key|(mods<<9);}
    };
    enum Group { Movement, Suit, Ship, Dock, View, Time, Slots, Groups };
    struct Action { Group group; const wchar_t* label; Chord logical; };
    static constexpr const wchar_t* categories[]={L"Movement",L"Astronaut & vehicles",L"Flight deck",
        L"Docking & crew",L"Camera & navigation",L"Time & display",L"Inventory slots"};
    static constexpr Action actions[]={
        {Movement,L"Forward",{GLFW_KEY_W}},
        {Movement,L"Reverse",{GLFW_KEY_S}},
        {Movement,L"Left",{GLFW_KEY_A}},
        {Movement,L"Right",{GLFW_KEY_D}},
        {Movement,L"Rise",{GLFW_KEY_R}},
        {Movement,L"Descend / interact",{GLFW_KEY_F}},
        {Movement,L"Jump / lift / pause",{GLFW_KEY_SPACE}},
        {Movement,L"Roll left / holster",{GLFW_KEY_Q}},
        {Movement,L"Roll right / use",{GLFW_KEY_E}},
        {Movement,L"Brake",{GLFW_KEY_BACKSPACE}},
        {Movement,L"Boost",{GLFW_KEY_B}},
        {Movement,L"Sneak (hold)",{GLFW_KEY_GRAVE_ACCENT}},
        {Suit,L"Toggle astronaut mode",{GLFW_KEY_V,GLFW_MOD_CONTROL|GLFW_MOD_ALT}},
        {Suit,L"Switch camera",{GLFW_KEY_V}},
        {Suit,L"Release flight controls",{GLFW_KEY_V,GLFW_MOD_SHIFT}},
        {Suit,L"Change suit",{GLFW_KEY_V,GLFW_MOD_CONTROL}},
        {Suit,L"Toggle helmet visor",{GLFW_KEY_V,GLFW_MOD_ALT}},
        {Suit,L"Flight pack / drift",{GLFW_KEY_C}},
        {Suit,L"Astronaut map",{GLFW_KEY_M}},
        {Suit,L"Switch map view",{GLFW_KEY_M,GLFW_MOD_ALT}},
        {Suit,L"Pack vehicle",{GLFW_KEY_M,GLFW_MOD_SHIFT}},
        {Suit,L"Inventory / cargo",{GLFW_KEY_I}},
        {Suit,L"Spawn menu",{GLFW_KEY_TAB}},
        {Suit,L"Undo latest spawn",{GLFW_KEY_Z}},
        {Suit,L"Flashlight",{GLFW_KEY_K}},
        {Suit,L"Companion / mods",{GLFW_KEY_N}},
        {Suit,L"Jump / primary action",{GLFW_KEY_J}},
        {Ship,L"Deploy spacecraft",{GLFW_KEY_P}},
        {Ship,L"Power",{GLFW_KEY_U}},
        {Ship,L"Release controls",{GLFW_KEY_Y}},
        {Ship,L"Landing gear",{GLFW_KEY_G,GLFW_MOD_SHIFT}},
        {Ship,L"Landing assist",{GLFW_KEY_L}},
        {Ship,L"Orbit assist",{GLFW_KEY_O}},
        {Ship,L"Escape assist / boots",{GLFW_KEY_X}},
        {Ship,L"Spacecraft markers",{GLFW_KEY_M,GLFW_MOD_CONTROL}},
        {Dock,L"Manual dock / release",{GLFW_KEY_D,GLFW_MOD_ALT}},
        {Dock,L"Automatic docking",{GLFW_KEY_D,GLFW_MOD_ALT|GLFW_MOD_SHIFT}},
        {Dock,L"Accept docking",{GLFW_KEY_Y,GLFW_MOD_ALT}},
        {Dock,L"Decline docking",{GLFW_KEY_N,GLFW_MOD_ALT}},
        {Dock,L"Meet player",{GLFW_KEY_J,GLFW_MOD_CONTROL}},
        {Dock,L"Grant access",{GLFW_KEY_PAGE_UP}},
        {Dock,L"Deny access",{GLFW_KEY_PAGE_DOWN}},
        {Dock,L"Revoke access",{GLFW_KEY_E,GLFW_MOD_SHIFT}},
        {View,L"Go to selection",{GLFW_KEY_G}},
        {View,L"Follow target",{GLFW_KEY_T}},
        {View,L"Follow position",{GLFW_KEY_F,GLFW_MOD_SHIFT}},
        {View,L"Follow rotation",{GLFW_KEY_R,GLFW_MOD_SHIFT}},
        {View,L"Look at planet",{GLFW_KEY_L,GLFW_MOD_SHIFT}},
        {View,L"Gravity / crew health",{GLFW_KEY_H}},
        {View,L"Reset view",{GLFW_KEY_HOME}},
        {View,L"Slower flight",{GLFW_KEY_LEFT_BRACKET}},
        {View,L"Faster flight",{GLFW_KEY_RIGHT_BRACKET}},
        {View,L"Overview",{GLFW_KEY_F1}},
        {View,L"Orbit paths",{GLFW_KEY_F2}},
        {View,L"Object information",{GLFW_KEY_F2,GLFW_MOD_SHIFT}},
        {View,L"Find object",{GLFW_KEY_F3}},
        {View,L"Nearby systems",{GLFW_KEY_F3,GLFW_MOD_SHIFT}},
        {View,L"Star systems",{GLFW_KEY_F4}},
        {View,L"Current system",{GLFW_KEY_F4,GLFW_MOD_SHIFT}},
        {View,L"Object editor",{GLFW_KEY_F5}},
        {View,L"Cycle vehicle view",{GLFW_KEY_F8}},
        {Time,L"Slower time",{GLFW_KEY_COMMA}},
        {Time,L"Faster time",{GLFW_KEY_PERIOD}},
        {Time,L"Increase exposure",{GLFW_KEY_EQUAL}},
        {Time,L"Decrease exposure",{GLFW_KEY_MINUS}},
        {Time,L"Photon view",{GLFW_KEY_F6}},
        {Time,L"HDR / auto exposure",{GLFW_KEY_F7}},
        {Time,L"Restart experiment",{GLFW_KEY_R,GLFW_MOD_CONTROL}},
        {Time,L"Show fewer stars",{GLFW_KEY_LEFT_BRACKET,GLFW_MOD_CONTROL}},
        {Time,L"Show fainter stars",{GLFW_KEY_RIGHT_BRACKET,GLFW_MOD_CONTROL}},
        {Time,L"Controls",{GLFW_KEY_F9}},
        {Time,L"Main menu",{GLFW_KEY_F10}},
        {Time,L"Fullscreen",{GLFW_KEY_F11}},
        {Slots,L"Slot 1",{GLFW_KEY_1}},{Slots,L"Slot 2",{GLFW_KEY_2}},
        {Slots,L"Slot 3",{GLFW_KEY_3}},{Slots,L"Slot 4",{GLFW_KEY_4}},
        {Slots,L"Slot 5",{GLFW_KEY_5}},{Slots,L"Slot 6",{GLFW_KEY_6}},
    };
    static constexpr int count=int(std::size(actions));
    static constexpr int modifiers=GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SHIFT;
    using Layout=std::array<Chord,count>;
    static Layout Defaults(){
        Layout result{};
        for(int i=0;i<count;++i)result[i]=actions[i].logical;
        return result;
    }
    static int Find(const Layout& layout,Chord key){
        for(int i=0;i<count;++i)if(layout[i]==key)return i;
        return -1;
    }
    static bool Allowed(int index,Chord value){
        const int key=value.key;
        if((value.mods&~modifiers) || (value.mods && actions[index].logical.mods==0) ||
           (key==GLFW_KEY_F4 && (value.mods&GLFW_MOD_ALT)))return false;
        return (key>=GLFW_KEY_A && key<=GLFW_KEY_Z) || (key>=GLFW_KEY_0 && key<=GLFW_KEY_9) ||
            (key>=GLFW_KEY_BACKSPACE && key<=GLFW_KEY_END) || (key>=GLFW_KEY_F1 && key<=GLFW_KEY_F24) ||
            (key>=GLFW_KEY_KP_0 && key<=GLFW_KEY_KP_MULTIPLY) ||
            key==GLFW_KEY_TAB || key==GLFW_KEY_SPACE || key==GLFW_KEY_APOSTROPHE ||
            (key>=GLFW_KEY_COMMA && key<=GLFW_KEY_SLASH) || key==GLFW_KEY_SEMICOLON ||
            key==GLFW_KEY_EQUAL || key==GLFW_KEY_GRAVE_ACCENT ||
            (key>=GLFW_KEY_LEFT_BRACKET && key<=GLFW_KEY_RIGHT_BRACKET);
    }
    const Layout& Current()const{return assigned;}
    bool Apply(const Layout& next){
        for(int i=0;i<count;++i)if(!Allowed(i,next[i]) || Find(next,next[i])!=i)return false;
        assigned=next;
        physical.fill(0);
        for(int i=0;i<count;++i)
            if(!actions[i].logical.mods)physical[actions[i].logical.key]=assigned[i].key;
        return true;
    }
    Keybinds(){Apply(Defaults());}
    static std::wstring Label(Chord key){
        std::wstring name;
        if(key.mods&GLFW_MOD_CONTROL)name+=L"Ctrl+";
        if(key.mods&GLFW_MOD_ALT)name+=L"Alt+";
        if(key.mods&GLFW_MOD_SHIFT)name+=L"Shift+";
        if(key.key==GLFW_KEY_SPACE)return name+L"Space";
        if(key.key==GLFW_KEY_TAB)return name+L"Tab";
        if(key.key>=GLFW_KEY_F1 && key.key<=GLFW_KEY_F24)return name+L"F"+std::to_wstring(key.key-GLFW_KEY_F1+1);
        if(key.key>=GLFW_KEY_BACKSPACE && key.key<=GLFW_KEY_END){
            constexpr const wchar_t* special[]={L"Backspace",L"Insert",L"Delete",L"Right",L"Left",L"Down",L"Up",L"PgUp",L"PgDn",L"Home",L"End"};
            return name+special[key.key-GLFW_KEY_BACKSPACE];
        }
        if(key.key>=GLFW_KEY_KP_0 && key.key<=GLFW_KEY_KP_MULTIPLY)
            return name+L"Num "+L"0123456789./*"[key.key-GLFW_KEY_KP_0];
        return name+wchar_t(key.key);
    }
    std::wstring Name(int key,int mods=0)const{
        for(int i=0;i<count;++i)if(actions[i].logical==Chord{key,mods})return Label(assigned[i]);
        return Label({key,mods});
    }
    std::string Hint(int key,int mods=0)const{
        const auto name=Name(key,mods);
        std::string result;
        for(auto c:name)result+=char(c);
        return result;
    }
    // Rewrite complete shortcut tokens once. A swap must not rewrite its own output.
    template<class T> std::basic_string<T> Prompts(const std::basic_string<T>& text)const{
        std::basic_string<T> output;
        size_t copy=0;
        for(size_t i=0;i<text.size();++i){
            if(i && text[i-1]!=' ' && text[i-1]!='(')continue;
            if(text[i]<'A' || text[i]>'Z')continue;
            for(int j=0;j<count;++j){
                const Chord source=actions[j].logical;
                if(source==assigned[j])continue;
                const auto old=Label(source);
                const size_t end=i+old.size();
                if(end>text.size() || (end<text.size() && text[end]!=' ' && text[end]!=')' && text[end]!=',' && text[end]!='.'))continue;
                if(!std::equal(old.begin(),old.end(),text.begin()+i))continue;
                output.append(text,copy,i-copy);
                const auto replacement=Label(assigned[j]);
                for(auto c:replacement)output.push_back(T(c));
                copy=end;
                i=end-1;
                break;
            }
        }
        if(!copy)return text;
        return output.append(text,copy);
    }
    // Translate once at key down, retaining the same action for repeats and
    // release even when a modifier is released first or a text field opens.
    Chord Resolve(Chord key)const{
        if(key.mods&~modifiers)return key;
        const auto exact=Find(assigned,key);
        if(exact>=0)return actions[exact].logical;
        if(key.mods){
            const auto base=Find(assigned,{key.key});
            if(base>=0 && !actions[base].logical.mods)key.key=actions[base].logical.key;
            else if(key.key>=0 && key.key<=GLFW_KEY_LAST && physical[key.key])return {};
        }
        for(const auto& action:actions)if(action.logical==key &&
           (key.mods!=0 || physical[key.key]!=key.key))return {};
        return key;
    }
    Chord Event(int key,int mods,int action,bool raw=false,bool consume=false){
        if(key<=0 || key>GLFW_KEY_LAST)return {key,mods};
        auto& press=held[key];
        if(action==GLFW_PRESS)press=consume?Chord{}:raw?Chord{key,mods}:Resolve({key,mods});
        spawnCharacter=action!=GLFW_RELEASE && press.key==GLFW_KEY_TAB && key!=GLFW_KEY_TAB;
        const auto result=press;
        if(action==GLFW_RELEASE)press={};
        return result;
    }
    void Release(){held.fill({});spawnCharacter=false;}
    bool SpawnCharacter()const{return spawnCharacter;}
    int Get(GLFWwindow* window,int key)const{
        const int scan=key>=0 && key<=GLFW_KEY_LAST?physical[key]:0;
        if(!scan)return glfwGetKey(window,key);
        const auto active=held[scan];
        if(active.key!=key)return GLFW_RELEASE;
        if(active.mods)for(const auto& a:actions)if(a.logical==active)return GLFW_RELEASE;
        return glfwGetKey(window,scan);
    }
private:
    bool spawnCharacter=false;
    Layout assigned{};
    std::array<int,GLFW_KEY_LAST+1> physical{};
    std::array<Chord,GLFW_KEY_LAST+1> held{};
};
