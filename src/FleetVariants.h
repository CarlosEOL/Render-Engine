#pragma once

// Stable ship IDs shared by the spawn menu, flight systems and network.
// Variant zero uses separate flags for Explorer, Vesper and Wayfarer.
namespace Multiplayer {
constexpr unsigned RangerHull=5, EnduranceHull=6, MeridianHull=7, VesperaHull=8;
constexpr unsigned StationHub=9, StationHabitat=10, StationSolar=11, StationLab=12;
constexpr unsigned WrenHull=13, PetrelHull=14, MantaHull=15, BreakwaterHull=16, ZenithHull=17;
constexpr unsigned ZenithOnyxHull=18, KestrelHull=19, SolsticeHull=20;
constexpr unsigned HalcyonHull=21, AlbatrossHull=22, PeregrineHull=23, SundiverHull=24, VigilHull=25;
constexpr unsigned NacreHull=26, ShrikeHull=27, LongwaveHull=28, KingfisherHull=29, LyraHull=30;
constexpr unsigned KiteHull=31, CirrusHull=32, IbexHull=33, SiroccoHull=34, LastHull=SiroccoHull;
constexpr bool SingleJumpSeat(unsigned v){return v==KiteHull || v==IbexHull;}
constexpr bool Submersible(unsigned v){return v==KingfisherHull || v==NacreHull;}
constexpr bool ZenithVariant(unsigned v){return v==ZenithHull || v==ZenithOnyxHull;}
constexpr bool Station(unsigned v){return v>=StationHub && v<=StationLab;}
constexpr bool SurveyCabin(unsigned v){
    return v==PetrelHull || v==AlbatrossHull || v==PeregrineHull || v==SundiverHull ||
           v==VigilHull || v==NacreHull || v==KingfisherHull;
}
constexpr bool LightFleet(unsigned v){
    return v==WrenHull || SingleJumpSeat(v) || SurveyCabin(v) || v==MantaHull || v==KestrelHull ||
           v==ShrikeHull || v==LyraHull || v==CirrusHull || v==SiroccoHull;
}
// Zenith shares the seven-deck layout and upper helm with the two yachts.
constexpr bool GrandYacht(unsigned v){return v==MeridianHull || v==VesperaHull || ZenithVariant(v) ||
                                           v==SolsticeHull || v==HalcyonHull;}
constexpr bool CarrierVariant(unsigned v){return GrandYacht(v) || v==BreakwaterHull || v==LongwaveHull;}
constexpr unsigned LuxuryTier(unsigned v){return v<=2?v:0;}
constexpr bool StandardCabin(unsigned v){
    return v==0 || v==RangerHull || v==EnduranceHull || SingleJumpSeat(v) || SurveyCabin(v);
}
constexpr bool FtlEquipped(unsigned variant,bool fighter){
    return !fighter && variant!=KiteHull && (LuxuryTier(variant) || StandardCabin(variant) || variant==BreakwaterHull ||
                        variant==KestrelHull || GrandYacht(variant) ||
                        variant==LongwaveHull || variant==LyraHull || variant==CirrusHull || variant==SiroccoHull);
}
// The fighter bit identifies Vesper's variant-zero mesh on the wire.
// Other armed hulls retain their own IDs in every pose.
constexpr bool PulseEquipped(unsigned variant,bool fighter){
    return fighter?variant==0:variant==KestrelHull || variant==VigilHull;
}
constexpr unsigned MineralCapacity(unsigned variant){
    return variant==3?2000u:variant==4?12000u:variant==MantaHull?24000u:variant==SundiverHull?8000u:0u;
}
}
