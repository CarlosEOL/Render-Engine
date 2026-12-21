#pragma once
#include "ShipCatalogue.h"
#include "SpawnCatalog.h"
#include "Multiplayer.h"
#include "GrandDeck.h"
#include "PassengerSeats.h"

namespace ShipCatalogue {
struct Stats {
    std::string size;
    int seats=0;
    int credits=0;
};

inline Stats Specifications(const Spread& s){
    struct Model {std::string id,name;Stats stats;};
    static const auto models=[]{
        SpawnCatalog menu;
        menu.AddShips(false);
        std::vector<Model> fleet;
        for(const auto& entry:menu.entries){
            const auto variant=SpawnCatalog::Variant(entry.id);
            Multiplayer::ShipState hull;
            hull.variant=std::uint16_t(variant);
            hull.fighter=entry.id==SpawnCatalog::Fighter;
            hull.carrier=SpawnCatalog::IsCarrier(entry.id);

            // The older menu entries classify by role instead of size.
            Stats stats;
            if(Multiplayer::GrandYacht(variant))stats.size="Capital";
            else if(entry.role=="Snub" || entry.role=="Small" || entry.role=="Medium" ||
                    entry.role=="Large" || entry.role=="Capital")stats.size=entry.role;

            // Count the helm once and each selectable seat in SupportsSeat.
            // The session's player limit is independent of installed seating.
            stats.seats=1;
            if(!hull.fighter)stats.seats+=PassengerSeats::JumpSeatCount(variant);
            if(variant==Multiplayer::VigilHull)++stats.seats;
            if(Multiplayer::GrandYacht(variant))
                stats.seats+=GrandDeck::seatCount+PassengerSeats::endGunner-PassengerSeats::firstBoard;
            if(variant==Multiplayer::SolsticeHull)
                stats.seats+=PassengerSeats::endPromenade-PassengerSeats::firstPromenade;
            stats.credits=int(Economy::HullPrice(hull)); // Full-health resale value.

            auto id=entry.name;
            for(char& c:id)c=c==' '?'-':char(std::tolower(static_cast<unsigned char>(c)));
            fleet.push_back({id,entry.name,stats});
        }
        return fleet;
    }();
    // Manifest IDs survive editorial changes to the displayed name.
    for(const auto& m:models)if(m.id==s.id)return m.stats;
    for(const auto& m:models)if(m.name==s.name)return m.stats;
    return {};
}
}
