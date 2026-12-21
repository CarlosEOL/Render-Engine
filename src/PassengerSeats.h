#pragma once
#include "WayfarerLayout.h"
#include "CombatDeck.h"
#include "CruiseLivingLayout.h"
#include "CruiseGunneryLayout.h"
#include <glm/glm.hpp>

namespace PassengerSeats {
inline constexpr int count=4;
// Number of ordinary passenger claims. The upper-deck and turret IDs
// remain fixed even on ships that install only one lower-deck seat.
inline constexpr int JumpSeatCount(unsigned variant){
    if(Multiplayer::SingleJumpSeat(variant))return 1;
    return Multiplayer::StandardCabin(variant) || Multiplayer::CarrierVariant(variant)?count:0;
}
// The escort has an extra crew station between the two starboard jump
// seats. Its local index is only valid on Vigil's lower pressure deck.
inline constexpr int gunner=count;
// The local and wire identifiers for the liner's window seats follow the
// four lounge and seven sky-deck claims. Keep the existing claims stable.
inline constexpr int firstPromenade=11,endPromenade=firstPromenade+4*Wayfarer::Promenade::bays;
inline constexpr int firstBoard=endPromenade,firstGunner=firstBoard+12,endGunner=firstGunner+2;
inline constexpr bool Board(int i){return i>=firstBoard && i<firstGunner;}
inline constexpr bool Battery(int i){return i>=firstGunner && i<endGunner;}
inline constexpr bool Promenade(int i){return i>=firstPromenade && i<endPromenade;}
inline constexpr float Side(int i){return (Promenade(i)?i-firstPromenade:i)%2?1.f:-1.f;}
inline constexpr float Cushion(int i){return (i-firstPromenade)%4<2?-.988f:.988f;}
inline constexpr float Reach(bool upper=false){return upper?1.90f:1.55f;}
inline constexpr glm::vec3 Origin(int i,bool upper=false,bool escort=false){
    if(upper && Board(i))return CruiseLiving::Seat(i-firstBoard)-glm::vec3(0,.60f,0);
    if(upper && Battery(i))return CruiseGunnery::Seat(i-firstGunner)-glm::vec3(0,.60f,0);
    if(upper && Promenade(i)){
        using namespace Wayfarer::Promenade;
        return {(seatX+Cushion(i))*Side(i),8.20f,Centre((i-firstPromenade)/4)-1.65f};
    }
    if(upper)return {(i<2?3.67f:4.42f)*Side(i),8.20f,i<2?2.07f:-3.60f};
    const float offset=escort || i==gunner?CombatDeck::wingBay:0.f;
    return {(1.03f+offset)*Side(i),-1.05f,i==gunner?-1.54f:i<2?-2.84f:-.24f};
}
inline constexpr glm::vec3 Pelvis(int i,bool upper=false,bool escort=false){
    return Origin(i,upper,escort)+glm::vec3(0,.60f,0);
}
inline constexpr glm::vec3 Facing(int i,bool upper=false){
    if(upper && (Board(i)||Battery(i))){
        const float yaw=Board(i)?CruiseLiving::Facing(i-firstBoard):CruiseGunnery::Facing(i-firstGunner);
        return {std::sin(yaw),0,std::cos(yaw)};
    }
    return upper?glm::vec3(0,0,1):glm::vec3(-Side(i),0,0);
}
inline constexpr glm::vec3 Stand(int i,bool upper=false,bool escort=false){
    if(upper && Board(i))return CruiseLiving::Stand(i-firstBoard);
    if(upper && Battery(i))return CruiseGunnery::Stand(i-firstGunner);
    const auto seat=Origin(i,upper,escort);
    if(!upper)return {seat.x-1.03f*Side(i),seat.y,seat.z};
    if(Promenade(i))return {seat.x+1.21f*Side(i)*Cushion(i),seat.y,seat.z+.68f};
    // Clear the tea table at the bow and the low table in front of each sofa.
    return {i<2?2.4f*Side(i):seat.x,seat.y,i<2?3.20f:-2.55f};
}
}
