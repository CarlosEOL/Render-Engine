#pragma once
#include "AuroraLive.inl"

void CheckAuroraLive(){
    AuroraLive source;
    Require(!source.Pending() && !source.Update(false) && !source.Pending(),
        "Live auroras started an unapproved request");
    EarthWeatherLive weather;
    Require(!weather.Update(false,43.65,-79.38) && !weather.Pending(),
        "Live weather started an unapproved request");
    const auto toronto=EarthWeatherLive::Location(43.652,-79.384);
    Require(toronto && toronto->Path().starts_with(L"/v1/forecast?latitude=43.7&longitude=-79.4&") &&
        toronto->Path().ends_with(L"&wind_speed_unit=ms&timeformat=unixtime") &&
        EarthWeatherLive::Location(0,-179.99)==EarthWeatherLive::Location(0,179.99) &&
        !EarthWeatherLive::Location(91,0),"Invalid live weather location or units");
#ifdef _WIN32
    using namespace std::chrono;
    const auto now=sys_days{year{2026}/12/19}+hours{11}+minutes{18};
    const auto kp=AuroraLive::Parse(R"([
        {"time_tag":"2026-12-19T11:15:00","kp_index":3,"estimated_kp":2.67,"kp":"3M"},
        {"estimated_kp":7.33,"time_tag":"2026-12-19T11:17:00Z"},
        {"time_tag":"2026-12-19T11:16:00","estimated_kp":2.33},
        {"time_tag":"2026-12-19T11:18:00","estimated_kp":12}
    ])",now);
    Require(kp && kp->kp==7.33f && kp->observation==now-minutes{1} && !kp->Current(now+minutes{10}),
        "Live auroras need the freshest valid fractional Kp with UTC expiry");
    const auto quiet=AuroraLive::Parse(R"([{"time_tag":"2026-12-19T11:18:00","estimated_kp":0}])",now);
    Require(quiet && quiet->kp==0,"A quiet Kp observation must be distinguishable from a failed fetch");
    for(const auto invalid:{
        R"([{"time_tag":"2026-12-19T10:20:00","estimated_kp":5}])",
        R"([{"time_tag":"2026-12-19T11:28:00","estimated_kp":5}])",
        R"([{"time_tag":"2026-12-19T11:18:00","estimated_kp":-1}])",
        R"([{"time_tag":"2026-12-19T11:18:00","kp_index":7}])",
        R"([{"time_tag":"2026-12-19T11:18:00","estimated_kp":"4.5"}])",
        R"([{"time_tag":"2026-12-19T11:18:00","estimated_kp":4.5})",
        "[]","<html>unavailable</html>"})
        Require(!AuroraLive::Parse(invalid,now),"Live auroras accepted missing, invalid or stale data");
    const auto modelTime=sys_seconds{seconds{1800000000}};
    const std::string payload=R"({"current":{"time":1800000000,"interval":900,
        "temperature_2m":-2.5,"relative_humidity_2m":81,"cloud_cover":95,"wind_speed_10m":5.3,
        "wind_direction_10m":290,"precipitation":0.75,"weather_code":73}})";
    const auto current=EarthWeatherLive::Parse(payload,modelTime+minutes{8});
    Require(current && current->conditions==EarthObservation{-2.5f,.81f,.95f,5.3f,290,3,73},
        "Open-Meteo conditions or rainfall accumulation converted incorrectly");
    Require(!EarthWeatherLive::Parse(payload,modelTime+minutes{31}) &&
        !EarthWeatherLive::Parse(payload,modelTime-minutes{5}) &&
        !EarthWeatherLive::Parse(R"({"current":{}})",modelTime) &&
        !EarthWeatherLive::Parse(std::string(payload).replace(payload.find("900"),3,"0"),modelTime) &&
        !EarthWeatherLive::Parse(std::string(payload).replace(payload.find("95"),2,"null"),modelTime),
        "Live weather accepted invalid or stale values");
#endif
}
