#pragma once
#include <glm/glm.hpp>
#include <cmath>

// All points are in ship metres, +Z forward. The deck shell, lift and
// glazing belong to the ship. These are the interior partitions and fittings.
namespace CruiseLiving {
inline constexpr float floor=12.65f,ceiling=15.94f;
// Rounded shoulders of the third-deck gallery and the radius of the outer shell.
inline constexpr float cornerX=8.68f,cornerZ=21.88f,cornerR=2.12f;
inline constexpr float passage=1.95f,outer=10.58f,doorHalf=1.20f;
inline constexpr float rooms=(passage+outer)*.5f;
// Both office and dressing-room entrances face the open forward end of
// the passenger car, leaving a clear cross-passage past its glass sides.
inline constexpr float nightDoor=-7.15f,officeDoor=2.02f,meeting=16.30f;
inline constexpr float divider=-4.45f,gardenAft=3.65f,gardenFore=9.45f;
inline constexpr float gardenX=4.58f,gardenZ=6.55f,gardenRadius=1.69f;
inline constexpr float tableX=6.15f,seatOffset=1.79f;
inline constexpr int chairs=12,beds=4;
constexpr float Side(int i){return i%2?1.f:-1.f;}
constexpr glm::vec3 Seat(int i){
    return {tableX+Side(i)*seatOffset,floor+.60f,meeting+1.60f*(float(i/2)-2.5f)};
}
constexpr float Facing(int i){return -Side(i)*1.570796327f;}
constexpr glm::vec3 Stand(int i){
    const auto p=Seat(i);
    return {p.x+Side(i)*1.23f,floor,p.z};
}
// The pillow centre sits 82 cm aft of the centre of the mattress.
constexpr glm::vec3 Bed(int i){
    return {i==0?6.15f:-3.60f-2.60f*float(i-1),floor+.70f,-9.55f};
}
constexpr float BedWidth(int i){return i==0?2.34f:1.48f;}
inline constexpr float bedLength=2.70f;

struct Rect {
    float x,z,w,d;
    bool blocks(glm::vec2 p)const{
        const auto gap=glm::max(glm::abs(p-glm::vec2(x,z))-.5f*glm::vec2(w,d),glm::vec2(0));
        return glm::dot(gap,gap)<.35f*.35f;
    }
};
struct Circle {
    float x,z,r;
    bool blocks(glm::vec2 p)const{
        const auto gap=p-glm::vec2(x,z);
        return glm::dot(gap,gap)<(r+.35f)*(r+.35f);
    }
};
struct Run {float start,end;};
inline constexpr Run corridor[]{
    {-12.94f,nightDoor-doorHalf},{nightDoor+doorHalf,officeDoor-doorHalf},
    {officeDoor+doorHalf,gardenAft},{gardenFore,meeting-doorHalf},
    {meeting+doorHalf,23.94f}
};
inline constexpr float walls[]{divider,gardenAft,gardenFore};
inline constexpr float doors[]{nightDoor,officeDoor,meeting};
inline constexpr Rect board{tableX,meeting,1.94f,9.82f},desk{rooms,-.42f,3.61f,1.38f};
inline constexpr Rect captainCloset{9.92f,-7.47f,1.02f,3.56f};
inline constexpr Rect crewLockers{-9.82f,-5.92f,1.14f,2.14f};
inline constexpr Rect bookcases[]{{3.41f,-10.36f,2.38f,1.315f},{8.98f,-10.36f,2.56f,1.315f}};
inline constexpr Rect wash{-6.14f,-3.70f,6.84f,1.05f},linen{-9.84f,.76f,1.10f,4.78f};
inline constexpr Rect ottoman{-6.33f,.76f,3.75f,1.12f};
inline constexpr Rect galley{-6.19f,10.23f,7.36f,1.13f},island{-6.20f,13.03f,4.72f,1.20f};
inline constexpr Rect sofa{-9.32f,19.24f,1.28f,5.66f},coffee{-7.10f,19.24f,1.15f,3.34f};
inline constexpr Circle officeChairs[]{{rooms,-1.91f,.60f},{rooms-1.06f,1.15f,.60f},{rooms+1.06f,1.15f,.60f}};
inline constexpr Rect fixtures[]{
    // No inaccessible strip behind the headboards.
    {rooms,-12.03f,outer-passage,2.12f},{-rooms,-12.03f,outer-passage,2.12f},
    captainCloset,crewLockers,
    bookcases[0],bookcases[1],
    {rooms,-3.83f,7.29f,1.02f},{3.07f,-2.96f,.78f,1.46f},{9.46f,-2.96f,.78f,1.46f},
    desk,wash,linen,ottoman,board,galley,island,sofa,coffee
};
inline bool Clear(glm::vec2 p){
    const float x=std::abs(p.x);
    if(x<passage-.56f)return true;
    for(const auto& span:corridor){
        const Rect wall{passage,.5f*(span.start+span.end),.34f,span.end-span.start+.06f};
        if(wall.blocks({x,p.y}))return false;
    }
    for(float z:walls)if(Rect{rooms,z,outer-passage+.22f,.39f}.blocks({x,p.y}))return false;
    if(Circle{gardenX,gardenZ,gardenRadius}.blocks({x,p.y}) ||
       Rect{8.98f,gardenZ,1.15f,3.29f}.blocks({x,p.y}))return false;
    for(const auto& f:fixtures)if(f.blocks(p))return false;
    for(int i=0;i<beds;++i){
        const auto bed=Bed(i);
        if(Rect{bed.x,bed.z,BedWidth(i)+.14f,bedLength+.16f}.blocks(p))return false;
    }
    for(const auto& c:officeChairs)if(c.blocks(p))return false;
    for(int i=0;i<chairs;++i){
        const auto c=Seat(i);
        if(Circle{c.x,c.z,.64f}.blocks(p))return false;
    }
    return true;
}
}
