#pragma once
#include <array>
#include <iterator>
#include <glm/glm.hpp>

// Included by WayfarerLayout after the common furniture footprints.
namespace Wayfarer::Suites {
using Rooms::Footprint;
enum class Grade { Guest, Captain, VIP };
inline constexpr float inner=3.10f,outer=10.98f,doorWidth=1.92f;
// In the VIP cabin the outboard divan becomes a private wet room. Two
// short screen returns leave a 1.54 m opening opposite the foot of the bed.
inline constexpr Footprint screenA{8.84f,3.91f,.112f,1.10f},screenB{8.84f,7.37f,.112f,2.74f},
    cisternWall{9.81f,3.36f,2.04f,.112f},privacyWall{10.73f,6.074f,.124f,5.476f},
    toilet{9.78f,3.984f,.806f,1.11f},showerWall{9.79f,8.69f,1.86f,.126f};

// Furniture is laid out from the aft bulkhead on the positive half of
// the deck. Only the last transform into ship space mirrors a port room.
struct Room {
    float side,aft;
    Grade grade;
    const char* name;
    constexpr bool large()const{return grade!=Grade::Guest;}
    constexpr float length()const{return large()?9.f:7.f;}
    constexpr float entry()const{return length()-1.75f;}
    constexpr Footprint mattress()const{return {7.40f,1.95f,Rooms::bed.width,Rooms::bed.length};}
    constexpr glm::vec2 center()const{return {side*mattress().x,aft+mattress().z};}
    constexpr Footprint head()const{return {mattress().x,.72f,4.04f,1.12f};}
    constexpr Footprint locker()const{
        const float depth=length()-2.88f;
        return {4.045f,.16f+depth*.5f,1.51f,depth};
    }
    constexpr Footprint desk()const{
        return {large()?6.58f:7.12f,length()-.56f,large()?3.24f:2.36f,.80f};
    }
    constexpr Footprint divan()const{return {10.22f,4.97f,1.10f,3.82f};}
    constexpr Footprint endWall(float z)const{return {(outer+inner)*.5f,z,outer-inner,.16f};}
    constexpr Footprint jamb(int end)const{
        const float a=end?entry()+doorWidth*.5f:.16f;
        const float c=end?length()-.16f:entry()-doorWidth*.5f;
        return {inner+.095f,.5f*(a+c),.19f,c-a};
    }
    bool clear(glm::vec2 p)const{
        p={side*p.x,p.y-aft};
        if(p.x<inner-.35f || p.y<-.35f || p.y>length()+.35f)return true;
        for(auto f:{endWall(.08f),endWall(length()-.08f),jamb(0),jamb(1),
                    Footprint{outer-.07f,length()*.5f,.14f,length()},
                    locker(),head(),mattress(),desk()})
            if(f.blocks(p))return false;
        if(grade==Grade::VIP){
            for(auto f:{screenA,screenB,cisternWall,privacyWall,toilet,showerWall})
                if(f.blocks(p))return false;
        }
        return grade!=Grade::Captain || !divan().blocks(p);
    }
};
inline constexpr Room rooms[]={
    {-1,38.5f,Grade::Guest,"GUEST 01"},{-1,45.5f,Grade::Guest,"GUEST 02"},
    { 1,38.5f,Grade::Guest,"GUEST 03"},{ 1,45.5f,Grade::Guest,"GUEST 04"},
    { 1,66.5f,Grade::Captain,"CAPTAIN"},{ 1,75.5f,Grade::VIP,"VIP"}
};
inline constexpr auto beds=[]{
    std::array<glm::vec2,std::size(rooms)> centers{};
    for(std::size_t i=0;i<centers.size();++i)centers[i]=rooms[i].center();
    return centers;
}();

inline glm::vec2 Bed(glm::vec2 p){
    for(const auto& room:rooms)
        if(room.side*p.x>inner && room.side*p.x<outer && p.y>room.aft && p.y<room.aft+room.length())
            return room.center();
    return {};
}
inline bool Clear(glm::vec2 p){
    for(const auto& room:rooms)if(!room.clear(p))return false;
    return true;
}
}
