#pragma once
#include "BlackHole.h"
#include "GalacticCore.h"
#include "InterstellarWorlds.h"
#include "Multiplayer.h"
#include "StarSystem.h"
#include "UniverseCatalog.h"
#include "WormholePhysics.h"
#include "WormholeTransit.h"
#include <array>
#include <limits>
#include <memory>

namespace Multiplayer {
// Called only for live console rows. Share CPU-only orbit catalogues between
// players and bound the cache even when clients visit many different stars.
inline const StarSystem& ConsoleSystem(int id){
    if(id==-2)return StarSystem::SolarCatalogue();
    static thread_local std::array<std::unique_ptr<StarSystem>,MaxPlayers> systems;
    static thread_local unsigned next=0;
    for(const auto& model:systems)if(model && model->Host().id==id)return *model;
    const auto name=Universe::IsStar(id)?Universe::StarName(Universe::StarIndex(id)):
        id==InterstellarWorlds::neutronStarId?"Panurge":"Orbiting star "+std::to_string(id-3);
    auto& model=systems[next++%systems.size()];
    if(!model)model=std::make_unique<StarSystem>();
    model->Generate(id,name);
    return *model;
}

inline std::string ConsoleLocation(int system,int body,const glm::dvec3& positionAu,double seconds){
    if(GalacticCores::IsCore(system))return GalacticCores::Get(system).name;
    if(system!=-2 && system!=0 && !(system>=4 && system<=8) && !Universe::IsStar(system))
        return "Location unavailable";
    if(body==WormholeTransit::MouthBody){
        if(system==-2)return "Saturn wormhole / Solar System";
        if(system==0)return "Gargantua wormhole";
        return "Location unavailable";
    }
    // Attached poses use a rotating body frame. Only a free camera reports
    // system coordinates. Avoid labelling a camera in deep space as a planet.
    double nearest=std::numeric_limits<double>::infinity();
    int candidate=-1;
    const auto consider=[&](int i,const glm::dvec3& center,double radiusAu){
        const double distance=glm::distance(positionAu,center);
        if(distance<nearest && distance<=128.*radiusAu){nearest=distance;candidate=i;}
    };
    if(system==0){
        if(body<0){
            for(int i=0;i<3;++i)
                consider(i,BlackHole::PlanetPosition(seconds,i),
                         InterstellarWorlds::Get(i).radiusEarth*Astronomy::earthRadiusAu);
            consider(3,WormholePhysics::GargantuaPosition(seconds),WormholePhysics::ThroatRadiusAu());
            if(candidate==3)return "Gargantua wormhole";
            body=candidate;
        }
        if(body>=0 && body<3)return std::string(InterstellarWorlds::Get(body).name)+" / Gargantua";
        return "Gargantua system";
    }
    const auto& model=ConsoleSystem(system);
    const auto& planets=model.Planets();
    if(body<0){
        for(int i=0;i<int(planets.size());++i)
            consider(i,model.Position(i,seconds),planets[i].radiusEarth*Astronomy::earthRadiusAu);
        body=candidate;
    }
    if(body>=0 && body<int(planets.size())){
        const auto& planet=planets[body];
        if(planet.wormhole)return "Saturn wormhole / Solar System";
        // Procedural planet and moon names already include their parent star.
        return system==-2?planet.name+" / Solar System":planet.name;
    }
    return system==-2?"Solar System":model.Host().name+" system";
}
}
