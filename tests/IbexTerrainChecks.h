#pragma once
#include "IbexTerrain.h"
#include "ExplorerFlight.h"
#include <limits>
#include <stdexcept>

inline void CheckIbexTerrain(){
    using namespace IbexTerrain;
    using Water=ExplorerFlight::Water;
    using V=glm::dvec3;
    constexpr double radius=6371000.,agl=11.25;
    const V centre(0,radius+agl,0);
    const glm::dmat3 yaw(V(0,0,-1),V(0,1,0),V(1,0,0));
    int calls=0;
    const auto flat=[&](V n){
        ++calls;
        if(std::abs(glm::length(n)-1.)>1.e-10)throw std::runtime_error("Ibex lidar ray was not radial");
        return Water{radius,0};
    };
    const auto level=Sample(centre,yaw,agl,flat);
    if(calls!=4 || level.state!=State::Level || level.relief>1.e-8 || std::abs(level.gap-9.)>1.e-5)
        throw std::runtime_error("Ibex lidar did not measure deployed foot clearance");
    const auto stop=Sample(centre,yaw,ceiling+1.,flat);
    const glm::dmat3 sideways(V(0,1,0),V(-1,0,0),V(0,0,1));
    const auto tilted=Sample(centre,sideways,agl,flat);
    if(stop.state!=State::OutOfRange || tilted.state!=State::Tilted || calls!=4)
        throw std::runtime_error("Ibex lidar sampled in orbit or outside its tilt envelope");

    // With this yaw, the port rear leg points towards -X and -Z.
    const auto shelf=Sample(centre,yaw,agl,[&](V n){
        const bool rearPort=std::abs(n.x*radius-ShipLandingGear::rearZ)<.001 &&
                            std::abs(n.z*radius+ShipLandingGear::rearTrack)<.001;
        return Water{radius+(rearPort?.65:0.),0};
    });
    if(shelf.state!=State::Rough || !shelf.hazard[2] || shelf.hazard[0] || shelf.hazard[1] || shelf.hazard[3] ||
       std::abs(shelf.relief-.65)>1.e-7 || std::abs(shelf.gap-8.35)>1.e-5)
        throw std::runtime_error("Ibex lidar lost the high foot on a rotated approach");
    const auto lake=Sample(centre,yaw,agl,[&](V n){
        const bool frontStarboard=std::abs(n.x*radius-ShipLandingGear::frontZ)<.001 &&
                                  std::abs(n.z*radius-ShipLandingGear::frontTrack)<.001;
        return Water{radius+(frontStarboard?0.:1.),frontStarboard?.3:0.};
    });
    if(lake.state!=State::Water || !lake.hazard[1] || lake.hazard[0] || lake.hazard[2] || lake.hazard[3] ||
       lake.depth!=.3)
        throw std::runtime_error("Ibex lidar missed the wet forward starboard pad at the shoreline");
    const auto hump=Sample(centre,yaw,agl-.5,flat);
    if(hump.state!=State::Rough || std::abs(hump.relief-.5)>1.e-7)
        throw std::runtime_error("Ibex lidar missed raised ground between the feet");
    const auto missing=Sample(centre,yaw,agl,[](V){return Water{std::numeric_limits<double>::quiet_NaN(),0};});
    if(missing.state!=State::OutOfRange)throw std::runtime_error("Ibex lidar offered an invalid landing site");
}
