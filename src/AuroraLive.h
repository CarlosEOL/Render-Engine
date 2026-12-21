#pragma once
#include "EarthObservation.h"
#include <chrono>
#include <future>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

// Each client owns an independent poller per source. Only local opt-in can
// start a request. Use monotonic timers for polling and UTC to age the data.
namespace WeatherFeed {
    using Clock=std::chrono::steady_clock;
    using Time=std::chrono::system_clock::time_point;
    template<class Reading> class Poller {
    public:
        ~Poller(){cancel.request_stop();}
        bool Pending() const {return queued || (request.valid() && !cancel.stop_requested());}
        void Reset(Clock::duration debounce={});
        template<class Fetch> std::optional<Reading> Poll(std::chrono::minutes refresh,Fetch fetch);
    private:
        std::optional<Reading> latest;
        Clock::time_point nextPoll{},throttle{};
        bool queued=false;
        std::stop_source cancel{std::nostopstate};
        std::future<std::optional<Reading>> request;
    };
}

class AuroraLive {
public:
    using Time=WeatherFeed::Time;
    struct Reading {
        Time observation;
        float kp;
        bool Current(Time now) const {
            return observation<=now+std::chrono::minutes(2) && observation>=now-std::chrono::minutes(10);
        }
    };
    static std::optional<Reading> Parse(std::string_view json,Time now);
    std::optional<float> Update(bool allowed);
    bool Pending() const {return feed.Pending();}
private:
    WeatherFeed::Poller<Reading> feed;
};

class EarthWeatherLive {
public:
    using Time=WeatherFeed::Time;
    struct Reading {
        Time observation;
        EarthObservation conditions;
        bool Current(Time now) const {
            return observation<=now+std::chrono::minutes(2) && observation>=now-std::chrono::minutes(30);
        }
    };
    struct Cell {
        int latitude,longitude; // Tenths of a degree in the simulated world.
        bool operator==(const Cell&) const=default;
        std::wstring Path() const;
    };
    static std::optional<Cell> Location(double latitudeDeg,double longitudeDeg);
    static std::optional<Reading> Parse(std::string_view json,Time now);
    std::optional<EarthObservation> Update(bool allowed,double latitudeDeg,double longitudeDeg);
    bool Pending() const {return feed.Pending();}
private:
    WeatherFeed::Poller<Reading> feed;
    std::optional<Cell> location;
};
