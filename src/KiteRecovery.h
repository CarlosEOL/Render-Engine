#pragma once
#include "Astronomy.h"
#include "CargoDeck.h"
#include "CrewRemains.h"
#include "Multiplayer.h"

namespace KiteRecovery {
inline constexpr double reach=2000.;
struct Contact {
    unsigned id=Multiplayer::MaxPlayers;
    glm::dvec3 offset{}; // Metres from the middle of the stern opening in hull axes
    double distance=0;
};

// Only inspect the visible, interpolated visitors already sampled for this
// frame. Both the ship and the visitors must be in the same AU frame.
inline Contact Nearest(const std::vector<Multiplayer::Visitor>& visible,unsigned self,unsigned owner,
                       int system,int body,glm::dvec3 centreAu,glm::dmat3 hullAxes){
    Contact best;
    const auto inverse=glm::transpose(hullAxes);
    constexpr glm::dvec3 sill(0,0,CargoDeck::threshold);
    for(const auto& v:visible){
        const auto& p=v.pose;
        if(v.id>=Multiplayer::MaxPlayers || v.id==self || p.mode!=Multiplayer::Pose::Suit ||
           p.body!=body || p.system!=system || p.walking || p.rescuable || p.sleepSlot ||
           p.vitality>=CrewRemains::fresh || !(p.hatch==1.f || p.hatch<0.f))continue;
        auto local=inverse*((p.position-centreAu)*Astronomy::metresPerAu);
        if(!(glm::length(local-sill)<=reach))continue;
        // Near our own hatch use the airlock reference to cancel snapshot
        // lag at orbital speeds. This is advisory and never grants boarding.
        if(owner<Multiplayer::MaxShips && p.hatch==-float(owner+1) && glm::length(p.crew)<81.f)
            local=glm::dvec3(p.crew);
        const auto delta=local-sill;
        const double distance=glm::length(delta);
        if(best.id==Multiplayer::MaxPlayers || distance<best.distance)best={v.id,delta,distance};
    }
    return best;
}
}
