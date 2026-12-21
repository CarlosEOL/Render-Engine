#pragma once
#include "AppearancePreset.h"
#include "AstronautMesh.h"
#include "SuitPhysics.h"
#include "BodyPresets.h"
#include "FacePresets.h"
#include <vector>

namespace Appearance {
enum Page { Inventory,Body,Features,Beauty,Clothes,ArmorPage,Movement };
enum Activity { Walk,Run,Jump,Crouch,Sneak };
inline constexpr const wchar_t* activities[]={L"Walk",L"Run",L"Jump",L"Crouch",L"Sneak"};
inline constexpr const wchar_t* descriptions[]={
    L"Even strides and a steady posture",
    L"Loose shoulders and an easy stride",
    L"Upright posture and purposeful steps",
    L"Springy steps and a stronger arm swing",
    L"Shorter steps and restrained gestures",
    L"Catwalk sway and a poised, springy run"
};
static_assert(std::size(descriptions)==options[Personality].Max()+1);
inline constexpr int bodyChoice=Count,hairChoice=Count+1,presetChoice=Count+2,faceChoice=Count+3;
struct Editor {
    Profile draft{},saved{};
    Page page=Inventory;
    unsigned slot=1;
    bool face=false;
    Activity activity=Walk;
    bool playing=true;
    unsigned equippedBody=0;
    int gain=0,fullness=0;
    std::array<std::uint8_t,4> bruises{};
    int calories=0,burned=0,fitness=0,fatigue=0,cold=0;
    float angle=-.18f;
    float dragX=0,startAngle=0;
    int drag=-1,hot=-1;
    bool dirty=true;
    std::wstring notice;
    struct Preview {
        Profile profile{};
        bool face=false,ready=false,dragging=false,skinScattering=true;
        unsigned form=0;
        int activity=-1;
        SuitPhysics gait;
        double lastFrame=0;
        float elapsed=0;
        bool posed=false;
        SuitPhysics::Pose bones{};
        float angle=0;
        unsigned outfit=0,visor=0;
        AstronautMesh::Mesh mesh;
        std::vector<std::uint32_t> pixels;
    } preview;
    void Select(Page tab){
        if(tab==Movement && page!=Movement)angle=-.88f;
        else if(page==Movement && tab!=Movement)angle=-.18f;
        page=tab;
        face=tab==Features || tab==Beauty;
        drag=hot=-1;
        notice.clear();dirty=true;
    }
    int Value(int id)const{
        if(id==faceChoice)return FacePresets::Find(draft.look);
        if(id==presetChoice)return BodyPresets::Find(draft.look,draft.body==1);
        return id==bodyChoice?int(draft.body):id==hairChoice?int(draft.hair):draft.look.values[id];
    }
    void Change(int id,int value){
        if(id==faceChoice)FacePresets::Apply(draft.look,value);
        else if(id==presetChoice)BodyPresets::Apply(draft.look,draft.body==1,value);
        else if(id==bodyChoice){
            const int preset=Value(presetChoice);
            draft.body=value;
            if(preset>=0)BodyPresets::Apply(draft.look,draft.body==1,preset);
        }
        else if(id==hairChoice)draft.hair=value;
        else{
            draft.look.values[id]=std::uint8_t(value);
            // Show the face immediately without unequipping the EVA suit.
            if(id==Species)face=true;
            if((id>=Top && id<=Accessory) || id==Hosiery || id==Footwear)draft.look[Mode]=1;
            if(id==Top && value==Leotard && draft.look[Bottom]>=Briefs)draft.look[Bottom]=0;
            if(id==Bottom && value>=Briefs && draft.look[Top]==Leotard)
                draft.look[Top]=value==Briefs?Brassiere:BikiniTop;
            if(id==Suit || id==Armor)draft.look[Mode]=0;
        }
        notice.clear();dirty=true;
    }
};
}
