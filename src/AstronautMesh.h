#pragma once
#include "Appearance.h"

#include <glm/glm.hpp>
#include <array>
#include <cmath>
#include <vector>

namespace AstronautMesh {
enum class Style : unsigned char { Man, Woman, Boy, Girl, Aurora, Count };
inline constexpr const char* styles[]={"Man","Woman","Baby boy","Baby girl","Aurora / anime woman"};
static_assert(sizeof(styles)/sizeof(*styles)==unsigned(Style::Count));
inline constexpr float Scale(Style style){
    return style==Style::Boy || style==Style::Girl?.56f:1.f;
}
// The style-only size selects junior equipment. Adult stature is a
// separate, per-wearer transform shared by the suit and civilian rigs.
inline constexpr float Scale(Style style,const Appearance::Look& look){
    return style==Style::Man || style==Style::Woman?Appearance::HeightScale(look):Scale(style);
}
inline bool Helmeted(Style style,const Appearance::Look& look){
    return (style!=Style::Man && style!=Style::Woman) || !look[Appearance::Mode];
}
inline bool CanEat(Style style,const Appearance::Look& look,bool visorRaised){
    return !Helmeted(style,look) || visorRaised;
}

// Bind pose in metres, Y up and Z forward. The arms and legs are paired
// proximal/distal joints, starting on the positive X side.
enum Joint { Body, Head, ArmX, ForearmX, ArmNegX, ForearmNegX,
             ThighX, ShinX, ThighNegX, ShinNegX, BootX, BootNegX, JointCount };
enum Material { Matte, Visor, Metal, Lamp, Fabric, Headlamp=7 }; // Ship uses 5 and 6.
// Fractional fabric tags select the flexible parts of civilian clothing.
inline constexpr float TrouserKnee=float(Fabric)+.0625f;

struct Vertex {
    glm::vec3 position,normal,color;
    float joint,material;
};

// Lid and lash morphs need only two displacements. The skin material's
// fractional range [27.5,28) holds exactly 18 free bits in a float, so
// the shared fleet vertex and the network pose need no extra attributes.
namespace Blink {
inline float Encode(float dy,float dz){
    const int y=glm::clamp(int(glm::round(dy*20000.f))+400,0,511);
    const int z=glm::clamp(int(glm::round(dz*32000.f))+256,0,511);
    return 27.5f+float(y*512+z)/524288.f;
}
inline bool IsLid(float tag){return tag>=27.5f && tag<28.f;}
inline glm::vec2 Offset(float tag){
    const int bits=int((tag-27.5f)*524288.f);
    return {float(bits/512-400)/20000.f,float(bits%512-256)/32000.f};
}
// Give each wearer a staggered cadence, with a faster downstroke and
// occasional second blink. Use animation seconds, independent of time warp.
inline float Closure(double seconds,unsigned wearer){
    const float phase=float(glm::mod(seconds+wearer*2.791,18.75));
    for(float start:{1.83f,6.61f,9.82f,10.17f,15.88f}){
        const float t=phase-start;
        if(t>=0.f && t<.226f)return glm::smoothstep(0.f,.076f,t)*(1.f-glm::smoothstep(.101f,.226f,t));
    }
    return 0.f;
}
// Hold each fixation between short eye movements. The two eyes share
// a target in head space, independent of the camera and the time scale.
inline glm::vec3 Motion(double seconds,unsigned wearer,bool sleeping=false){
    if(sleeping)return {1,0,0};
    struct Fixation { float start,x,y; };
    constexpr Fixation points[]={
        {0.f,0,0},{1.13f,.38f,-.12f},{1.55f,.19f,-.09f},{2.87f,-.52f,.08f},
        {4.98f,-.28f,.03f},{5.34f,.08f,-.05f},{7.61f,.61f,.14f},
        {8.26f,.06f,-.03f},{10.79f,-.23f,-.16f},{11.22f,-.39f,-.12f},{12.38f,0,0}
    };
    const float phase=float(glm::mod(seconds+wearer*3.193,13.87));
    int i=0;
    while(i+1<int(std::size(points)) && phase>=points[i+1].start)++i;
    const auto& from=points[std::max(i-1,0)];
    const auto& to=points[i];
    const float t=.001f*glm::smoothstep(0.f,.068f,phase-to.start);
    return {Closure(seconds,wearer),.001f*from.x+t*(to.x-from.x),.001f*from.y+t*(to.y-from.y)};
}
}

// The digit lofts are contiguous in each bind mesh, including their end
// caps. Keep their identity through seam remapping without expanding Vertex.
struct Digits {
    enum Part : unsigned char { Palm, Little, Ring, Middle, Index, Thumb };
    unsigned first=0,thumb=0,end=0;
    Part At(unsigned vertex,bool detailed)const{
        if(vertex<first || vertex>=end)return Palm;
        if(vertex>=thumb)return Thumb;
        return detailed?Part(Little+4*(vertex-first)/(thumb-first)):Middle;
    }
};
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned> indices;
    std::array<unsigned,2> sleeveCount{};
    std::array<Digits,2> digits{};
};

// The wrist is the end of the arm IK chain. The hand bone can rotate
// independently of the elbow. It is derived locally, outside JointCount.
struct HandRig {
    static constexpr glm::vec3 BindWrist(int i){return {i?-.355f:.355f,.932f,.016f};}
    // The compact glove pair is authored around one shared prop socket.
    static constexpr glm::vec3 Wrist(int i){
        return i?glm::vec3(-.069f,-.054f,-.126f):glm::vec3(.087f,-.077f,-.089f);
    }
};
Mesh BuildCompactGloves(bool detailed);
Mesh Build(bool detailed=true,Style style=Style::Man);
Mesh BuildCrew(bool detailed=true,Style style=Style::Man,const Appearance::Look& look={});
Mesh BuildUnderlayer(Style style,int* baseIndexCount=nullptr,const Appearance::Look& look={},
                     bool detailed=true,unsigned cut=0);
Mesh Wardrobe(bool detailed,Style style,const Appearance::Look& look);
void FitBody(Mesh& mesh,Style style,const Appearance::Look& look);
glm::vec3 FittedAnchor(glm::vec3 base,Style style,const Appearance::Look& look);
glm::vec3 CrewSkin(bool woman,const Appearance::Look& look);
// Everyday clothing has a lower neckline than the pressure collar. Fit the
// skull, hair and accessories together in bind space, tapering to the fixed
// clavicles. Keep the bone rotations rigid for skinning and head tracking.
inline constexpr float casualHeadScale=1.084f;
inline glm::vec3 CasualHeadPoint(glm::vec3 p,glm::vec3* normal=nullptr){
    constexpr float base=1.554f,length=.077f;
    if(p.y<=base)return p;
    const float u=glm::min(1.f,(p.y-base)/length);
    const float t=u*u*(3.f-2.f*u);
    const auto delta=(casualHeadScale-1.f)*(p-glm::vec3(0,1.707f,0))-glm::vec3(0,.024f,0);
    if(normal && u<1.f){
        // Inverse transpose of the blended scale and neck compression.
        const float slope=6.f*u*(1.f-u)/length;
        normal->y-=slope*glm::dot(delta,*normal)/(1.f+t*(casualHeadScale-1.f)+slope*delta.y);
        *normal=glm::normalize(*normal);
    }
    return p+delta*t;
}

// The cap and independently simulated locks share one dye palette.
inline glm::vec3 HairTint(Style style,const Appearance::Look& look){
    static constexpr glm::vec3 dyes[]={
        {.042f,.020f,.012f},{.011f,.010f,.015f},{.104f,.040f,.019f},
        {.267f,.054f,.023f},{.618f,.357f,.125f},{.803f,.693f,.541f},
        {.432f,.461f,.50f},{.015f,.192f,.201f},{.287f,.173f,.391f},{.010f,.009f,.014f},
        {.655f,.088f,.021f},{.874f,.534f,.277f}
    };
    static_assert(std::size(dyes)==Appearance::options[Appearance::HairColor].Max()+1);
    const unsigned dye=look[Appearance::HairColor];
    return dye && dye<std::size(dyes)?dyes[dye]:style==Style::Woman?glm::vec3(.107f,.04f,.019f):dyes[0];
}
// This forelock is dyed in the rest pose so it moves with the strands.
inline glm::vec3 PearlStreak(glm::vec3 p){
    const float across=p.x-.25f*(1.85f-p.y);
    const float band=glm::smoothstep(.004f,.018f,across)*(1.f-glm::smoothstep(.062f,.079f,across));
    return glm::mix(glm::vec3(1),glm::vec3(75,73,40),band*glm::smoothstep(.012f,.057f,p.z));
}
// Work in the same rest coordinates on the cap, the loose locks and
// the distant shell. Dye boundaries must travel with a swinging tip.
inline glm::vec3 HairPattern(unsigned dye,glm::vec3 p){
    if(dye==9)return PearlStreak(p);
    if(dye!=11)return glm::vec3(1);
    const float depth=1.834f-p.y+.15f*p.x+.009f*std::sin(67.f*p.x+38.f*p.z);
    return glm::mix(glm::vec3(1),glm::vec3(.96f,.275f,.975f),
                    glm::smoothstep(.01f,.17f,depth));
}

// Independent indexed sections let the crew swap equipment without rebuilding
// the body mesh or duplicating a full rig for each possible outfit.
enum class Part { UnderHelmet, Glazing, Survey, Elite, ScoutX, ScoutNegX,
                  HeavyX, HeavyNegX, Insignia, RaisedVisor, Count };
Mesh Wearable(bool detailed,Style style,Part part,const Appearance::Look& look={});

}
