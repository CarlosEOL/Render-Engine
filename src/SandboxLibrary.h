#pragma once
#include "SandboxActors.h"
#include "SandboxWildlife.h"
#include "SpawnCatalog.h"
#include "FleetShapes.h"
#include "SurfaceFleet.h"
#include "RingDeck.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <string>
#include <vector>

namespace Sandbox {
enum class Group { Crew, Ships, Stations, Vehicles, Props, Equipment, Wildlife };
inline constexpr const char* groups[]={"Crew","Spacecraft","Stations","Vehicles","Props","Equipment","Wildlife"};
using Clip=SandboxActors::Clip;

struct Subject {
    Group group;
    int id;
    std::string name;
    float radius,centre,floor;
    bool Person()const{return group==Group::Crew;}
    bool Ship()const{return group==Group::Ships || group==Group::Stations;}
    double Duration()const{return Person()?SandboxActors::Duration(Clip(id)):8.;}
    float Scale()const{return Person()?1.f:std::max(.05f,radius);}
};

inline std::vector<Subject> Library(){
    std::vector<Subject> result;
    for(int i=0;i<int(Clip::Count);++i){
        const int model=SandboxActors::Vehicle(Clip(i));
        const float radius=model<0?1.f:VehicleSeats::Bike(model)?1.35f:1.87f;
        const float centre=model<0?(i==int(Clip::Jump)?1.10f:.97f):.65f+.45f*VehicleSeats::Pelvis(model).y;
        result.push_back({Group::Crew,i,SandboxActors::names[i],radius,centre,0});
    }
    using S=SpawnCatalog;
    S ships;
    ships.AddShips(false);
    ships.AddStations();
    for(const auto& item:ships.entries){
        const int id=item.id;
        const bool hub=id==S::StationHub,station=S::IsStation(id),ring=id==S::Endurance;
        const float size=hub?float(Multiplayer::HubRadius)+5.f:station?63.f:ring?RingDrive::envelope:
                         Multiplayer::CarrierVariant(S::Variant(id)) || Multiplayer::LightFleet(S::Variant(id))?
                         float(FleetShapes::Hull(S::Variant(id)).radius):S::IsCarrier(id)?56.f:id==S::Ranger?10.f:9.f;
        const float centre=ring?RingDrive::axisHeight:0.f;
        result.push_back({station?Group::Stations:Group::Ships,id,item.name,size,centre,centre-size});
    }
    // Use the same IDs, dimensions and mesh generators as the spawn menu.
    for(auto group:{Group::Vehicles,Group::Props,Group::Equipment}){
        for(int i=0;i<int(Fleet::models.size());++i){
            const auto& model=Fleet::models[i];
            const auto type=PickupMesh::IsItem(i)?Group::Equipment:
                (model.kind==Fleet::Kind::Prop || i==Fleet::changingPod || Fleet::Game(i))?Group::Props:Group::Vehicles;
            if(type!=group)continue;
            const auto half=model.halfSize;
            result.push_back({type,i,model.label,std::max({half.x,half.y,half.z,.025f}),half.y,0.f});
        }
    }
    for(int i=0;i<SandboxWildlife::Count();++i)
        result.push_back({Group::Wildlife,i,SandboxWildlife::Name(i),SandboxWildlife::Radius(i),
                          .5f*SandboxWildlife::Height(i),0.f});
    return result;
}

inline void StageModel(Astronaut& actors,const Subject& item,glm::vec3 eye,double seconds){
    actors.active=false;
    actors.ClearVisitors();
    if(item.group==Group::Wildlife)return;
    if(!item.Ship()){
        const auto model=glm::translate(glm::mat4(1),-eye);
        if(item.group==Group::Equipment)actors.AddGear(item.id,model,0);
        else actors.AddVehicle(item.id,model);
        return;
    }
    using S=SpawnCatalog;
    Multiplayer::Pose ship;
    ship.mode=Multiplayer::Pose::Ship;
    ship.fighter=item.id==S::Fighter;
    ship.carrier=S::IsCarrier(item.id);
    ship.variant=std::uint8_t(S::Variant(item.id));
    const float t=float(seconds);
    const float open=glm::smoothstep(.5f,2.f,t)*(1.f-glm::smoothstep(3.f,4.5f,t));
    ship.hatch=open;
    ship.ramp=ship.carrier?0.f:open;
    ship.throttle=glm::smoothstep(4.6f,5.5f,t)*(1.f-glm::smoothstep(7.f,7.9f,t));
    const float spin=item.id==S::Endurance?t*glm::two_pi<float>()/8.f:0.f;
    actors.AddVisitor(ship,-eye,false,{0,0,1},0,1.e6f,ship.carrier?open:0.f,{},false,{},true,spin);
}
}
