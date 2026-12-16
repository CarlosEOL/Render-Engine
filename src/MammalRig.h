#pragma once
#include <glm/glm.hpp>
#include <array>
#include <cmath>

namespace Mammal {
using V=glm::vec3;
enum Species:unsigned { Wolf,Deer,BrownBear,Fox,Rabbit,Moose,Elk,Bison,Boar,Horse,
    MountainGoat,Coyote,Lynx,BlackBear,Hare,Raccoon,Badger,Sheep,Ibex,Cougar,Count };
enum Joint:unsigned { Hip,Chest,Neck,Head,Nose,Tail,Tip,Leg0,Withers=23,JointCount=24 };
constexpr unsigned Leg(int i,int j=0){return Leg0+4*i+j;}
using Pose=std::array<V,JointCount>;
// Metres, kg and m/s. Length runs between the girdles, height to the shoulder
// joint, width across the rib cage. Head and tail lengths follow their bones.
struct Breed { const char* name; float length,height,width,head,neck,tail,mass,speed; };
inline constexpr Breed breeds[Count]={
    {"Wolf",.78f,.70f,.31f,.245f,.46f,.49f,48,14},
    {"Deer",.91f,.94f,.35f,.265f,.65f,.21f,82,16},
    {"Brown bear",1.17f,.94f,.74f,.34f,.72f,.14f,320,12},
    {"Red fox",.48f,.35f,.18f,.164f,.28f,.49f,7,12},
    {"Rabbit",.225f,.15f,.123f,.084f,.135f,.069f,2,8},
    {"Moose",1.42f,1.53f,.62f,.48f,.95f,.15f,485,14},
    {"Elk",1.27f,1.29f,.51f,.35f,.84f,.19f,290,15},
    {"Bison",1.52f,1.31f,.92f,.46f,.93f,.73f,720,12},
    {"Wild boar",.79f,.58f,.43f,.28f,.44f,.26f,110,10},
    {"Horse",1.10f,1.21f,.61f,.515f,.86f,1.23f,510,17},
    {"Mountain goat",.81f,.79f,.38f,.224f,.51f,.15f,93,10},
    {"Coyote",.61f,.545f,.236f,.21f,.35f,.41f,16,15},
    {"Lynx",.58f,.48f,.257f,.15f,.32f,.14f,21,13},
    {"Black bear",.958f,.70f,.57f,.29f,.55f,.12f,156,11},
    {"Hare",.31f,.216f,.14f,.096f,.161f,.091f,4,14},
    {"Raccoon",.379f,.235f,.185f,.126f,.215f,.295f,8,6},
    {"Badger",.46f,.205f,.241f,.15f,.24f,.145f,12,7},
    {"Sheep",.775f,.63f,.405f,.205f,.444f,.2f,74,8},
    {"Ibex",.825f,.77f,.347f,.231f,.467f,.164f,87,11},
    {"Cougar",.962f,.641f,.335f,.206f,.416f,.82f,68,17}
};
inline constexpr const Breed& Info(Species s){return breeds[s];}
inline constexpr unsigned Parent(unsigned j){
    if(j==Withers)return Chest;
    if(j>=Leg0)return (j-Leg0)%4?j-1:(j<Leg(2)?Chest:Hip);
    return j==Hip || j==Tail?Hip:j-1;
}
inline float Radius(Species s,unsigned j){
    const auto& b=Info(s);
    if(j==Withers)return b.width*.135f;
    if(j>=Leg0){
        constexpr float fraction[]={.21f,.146f,.091f,.118f};
        return glm::min(b.width*fraction[(j-Leg0)%4],.109f*b.height);
    }
    if(j==Tail || j==Tip)return b.width*(j==Tail?.101f:.071f);
    if(j==Head || j==Nose)return b.head*(j==Head?.485f:.235f);
    return b.width*(j==Neck?.315f:j==Hip?.441f:.49f);
}
inline Pose Rest(Species s){
    const auto& b=Info(s);
    const bool rabbit=s==Rabbit||s==Hare;
    const bool tall=s==Deer||s==Horse||s==Elk||s==Ibex||s==Sheep||s==MountainGoat;
    const bool low=s==Bison||s==Boar||s==Badger;
    const bool ungulate=tall || s==Moose || s==Bison || s==Boar;
    const bool predator=s==Wolf || s==Fox || s==Lynx || s==Cougar || s==Coyote;
    // Keep the hock above the hoof in a standing ungulate. Dogs and
    // cats carry a deeper bend, with the stifle forward of the flank.
    const float stifle=rabbit?.47f:ungulate?.137f:predator?.176f:.218f;
    const float hock=rabbit?-.29f:ungulate?-.117f:predator?-.139f:-.16f;
    const float h=b.height,w=b.width;
    Pose p{};
    p[Hip]={-.5f*b.length,h*(rabbit?1.17f:s==Bison?.88f:.99f),0};
    if(s==BlackBear)p[Hip].y=.82f;
    p[Chest]={.5f*b.length,h,0};
    p[Withers]=p[Chest]+V(0,.43f*w,0);
    const float rise=s==Horse?.704f:tall?.79f:s==Moose?.48f:rabbit?.59f:low?-.09f:s==BrownBear||s==BlackBear?.09f:.37f;
    p[Head]=p[Chest]+b.neck*V(std::sqrt(1-rise*rise),rise,0);
    p[Neck]=glm::mix(p[Chest],p[Head],.49f)+V(0,.088f*w,0);
    const float pitch=tall?-.639f:s==Moose?-.55f:low?-.31f:-.234f;
    p[Nose]=p[Head]+b.head*V(std::sqrt(1-pitch*pitch),pitch,0);
    const float drop=rabbit?-.27f:b.tail>h?(.55f*h/b.tail):tall||s==Bison?.88f:.59f;
    p[Tail]=p[Hip]+glm::normalize(V(-1,.18f-drop,0))*b.tail*.5f;
    p[Tip]=p[Tail]+glm::normalize(V(-1,-drop*1.67f,0))*b.tail*.5f;
    if(s==Horse){
        p[Tail]=p[Hip]+V(-.44f,-.31f,0);
        p[Tip]=p[Hip]+V(-.51f,-1,0);
    }
    for(int i=0;i<4;++i){
        const bool fore=i<2;
        const float flank=(i%2?1.f:-1.f)*w;
        const V socket=p[fore?Chest:Hip]+V(0,0,flank*.344f);
        const float x=socket.x,y=socket.y;
        p[Leg(i)]=socket;
        p[Leg(i,1)]={x+y*(fore?-.116f:stifle),y*.64f,flank*.37f};
        p[Leg(i,2)]={x+y*(fore?.019f:hock),y*(fore?.266f:rabbit?.215f:predator?.307f:.35f),flank*.366f};
        p[Leg(i,3)]={x+y*(fore?.084f:rabbit?.203f:-.089f),Radius(s,Leg(i,3)),flank*.374f};
        if(s==Horse){
            // The hock and cannon sit just inside the plumb line from
            // the point of the buttock. The pastern angles forward below.
            p[Leg(i,1)]={x+(fore?-.034f:.117f),h*(fore?.49f:.724f),flank*.36f};
            p[Leg(i,2)]={x+(fore?-.052f:-.259f),h*(fore?.15f:.448f),flank*.36f};
            p[Leg(i,3)]={x+(fore?.063f:-.154f),.072f,flank*.37f};
        }else if(s==BlackBear){
            p[Leg(i,2)]={x-(fore?.036f:.109f),fore?.165f:.139f,flank*.37f};
            p[Leg(i,3)]={x+(fore?.068f:.013f),.067f,flank*.38f};
        }
    }
    return p;
}
} // namespace Mammal
