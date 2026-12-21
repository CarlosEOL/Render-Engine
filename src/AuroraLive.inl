#pragma once
#include "AuroraLive.h"
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"windowsapp.lib")
#endif

namespace {
    constexpr size_t maxWeatherResponse=128*1024;
#ifdef _WIN32
    struct WeatherApartment {
        WeatherApartment(){winrt::init_apartment();}
        ~WeatherApartment(){winrt::uninit_apartment();}
    };
    // A one-shot worker can be the last apartment in the process. Keep
    // its activation factory local so it cannot outlive COM shutdown.
    template<class Statics,class Document>
    bool ParseWeatherJson(std::string_view json,Document& document){
        if(json.empty() || json.size()>maxWeatherResponse)return false;
        const auto factory=winrt::try_get_activation_factory<Document,Statics>();
        return factory && factory.TryParse(winrt::to_hstring(json),document);
    }
#endif
}

std::optional<AuroraLive::Reading> AuroraLive::Parse(std::string_view json,Time now){
#ifdef _WIN32
    try {
        WeatherApartment apartment;
        using namespace winrt::Windows::Data::Json;
        JsonArray rows{nullptr};
        if(!ParseWeatherJson<IJsonArrayStatics>(json,rows))return {};
        std::optional<Reading> newest;
        for(unsigned i=0;i<rows.Size();++i){
            const auto row=rows.GetObjectAt(i);
            const double kp=row.GetNamedNumber(L"estimated_kp",-1.);
            if(!(kp>=0 && kp<=9))continue;
            // NOAA timestamps are UTC even when the Z suffix is omitted.
            auto stamp=winrt::to_string(row.GetNamedString(L"time_tag",L""));
            if(stamp.ends_with('Z'))stamp.pop_back();
            if(stamp.size()!=19)continue;
            std::istringstream input(stamp);
            std::chrono::sys_seconds time;
            if(!(input>>std::chrono::parse("%FT%T",time)) || input.peek()!=std::char_traits<char>::eof())continue;
            Reading reading{time,static_cast<float>(kp)};
            if(reading.Current(now) && (!newest || time>newest->observation))newest=reading;
        }
        return newest;
    }catch(const winrt::hresult_error&){return {};}
#else
    return {};
#endif
}

std::optional<EarthWeatherLive::Cell> EarthWeatherLive::Location(double latitudeDeg,double longitudeDeg){
    if(!std::isfinite(latitudeDeg) || std::abs(latitudeDeg)>90 || !std::isfinite(longitudeDeg))return {};
    const int lat=int(std::round(latitudeDeg*10));
    const int lon=int(std::round(std::remainder(longitudeDeg,360.)*10));
    return Cell{lat,std::abs(lat)==900?0:lon==1800?-1800:lon};
}

std::wstring EarthWeatherLive::Cell::Path() const {
    return std::format(L"/v1/forecast?latitude={:.1f}&longitude={:.1f}"
        L"&current=temperature_2m,relative_humidity_2m,cloud_cover,wind_speed_10m,wind_direction_10m,precipitation,weather_code"
        L"&wind_speed_unit=ms&timeformat=unixtime",latitude/10.,longitude/10.);
}

std::optional<EarthWeatherLive::Reading> EarthWeatherLive::Parse(std::string_view json,Time now){
#ifdef _WIN32
    try {
        WeatherApartment apartment;
        using namespace winrt::Windows::Data::Json;
        JsonObject root{nullptr};
        if(!ParseWeatherJson<IJsonObjectStatics>(json,root))return {};
        const auto current=root.GetNamedObject(L"current");
        const auto number=[&](const wchar_t* key){
            return current.GetNamedNumber(key,std::numeric_limits<double>::quiet_NaN());
        };
        const double time=number(L"time"), interval=number(L"interval");
        const double temperature=number(L"temperature_2m"), humidity=number(L"relative_humidity_2m");
        const double cloud=number(L"cloud_cover"),wind=number(L"wind_speed_10m"),direction=number(L"wind_direction_10m");
        const double precipitation=number(L"precipitation"),code=number(L"weather_code");
        if(!(time>=0 && time<1e10 && time==std::floor(time) && interval>=60 && interval<=3600 &&
             temperature>=-100 && temperature<=70 && humidity>=0 && humidity<=100 && cloud>=0 && cloud<=100 &&
             wind>=0 && wind<=150 && direction>=0 && direction<=360 && precipitation>=0 &&
             precipitation*3600./interval<=1000 && code>=0 && code<=99 && code==std::floor(code)))return {};
        // Open-Meteo reports precipitation over the preceding interval in mm.
        Reading reading{std::chrono::sys_seconds{std::chrono::seconds{static_cast<long long>(time)}},
            {float(temperature),float(humidity/100.),float(cloud/100.),float(wind),float(direction),
             float(precipitation*3600./interval),int(code)}};
        if(reading.Current(now))return reading;
    }catch(const winrt::hresult_error&){return {};}
#endif
    return {};
}

static std::string FetchWeatherJson(std::stop_token stop,const wchar_t* host,const wchar_t* path){
#ifdef _WIN32
    using namespace std::chrono;
    const auto deadline=steady_clock::now()+seconds(10);
    const auto cancelled=[&]{return stop.stop_requested() || steady_clock::now()>=deadline;};
    if(cancelled())return {};
    using Http=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Http client(WinHttpOpen(L"Render-Engine Weather",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        nullptr,nullptr,0),WinHttpCloseHandle);
    if(!client || !WinHttpSetTimeouts(client.get(),2500,2500,2500,3000))return {};
    Http server(WinHttpConnect(client.get(),host,
        INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!server)return {};
    Http query(WinHttpOpenRequest(server.get(),L"GET",path,
        nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH),WinHttpCloseHandle);
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!query || !WinHttpSetOption(query.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled)) ||
       cancelled() || !WinHttpSendRequest(query.get(),nullptr,0,nullptr,0,0,0) ||
       cancelled() || !WinHttpReceiveResponse(query.get(),nullptr))return {};
    DWORD code=0,size=sizeof(code);
    if(!WinHttpQueryHeaders(query.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        nullptr,&code,&size,nullptr) || code!=200)return {};
    std::string json;
    char chunk[8192];
    while(!cancelled()){
        DWORD count=0;
        if(!WinHttpReadData(query.get(),chunk,sizeof(chunk),&count) || cancelled() ||
           json.size()+count>maxWeatherResponse)return {};
        if(!count)return json;
        json.append(chunk,count);
    }
#endif
    return {};
}

template<class Reading>
void WeatherFeed::Poller<Reading>::Reset(Clock::duration debounce){
    cancel.request_stop();
    latest.reset();
    queued=debounce>Clock::duration::zero();
    nextPoll=queued?Clock::now()+debounce:Clock::time_point{};
}

template<class Reading> template<class Fetch>
std::optional<Reading> WeatherFeed::Poller<Reading>::Poll(std::chrono::minutes refresh,Fetch fetch){
    using namespace std::chrono;
    const auto now=Clock::now();
    // A result is bound to the original location and permission. Revoking
    // either cancels that token even if another request is already queued.
    if(request.valid() && request.wait_for(seconds(0))==std::future_status::ready){
        try{
            const auto result=request.get();
            if(!cancel.stop_requested())latest=result;
        }catch(const std::exception&){latest.reset();}
        if(!cancel.stop_requested() && !latest)nextPoll=now+minutes(1);
    }
    if(!request.valid() && now>=nextPoll && now>=throttle){
        queued=false;
        nextPoll=now+refresh;
        throttle=now+seconds(30);
        try{
            cancel=std::stop_source{};
            request=std::async(std::launch::async,fetch,cancel.get_token());
        }catch(const std::exception&){latest.reset();nextPoll=now+minutes(1);}
    }
    if(latest && !latest->Current(system_clock::now()))latest.reset();
    return latest;
}

std::optional<float> AuroraLive::Update(bool allowed){
    if(!allowed){feed.Reset();return {};}
    // AuroraSpotter reads the public NOAA SWPC one-minute series directly.
    const auto reading=feed.Poll(std::chrono::minutes(1),[](std::stop_token stop){
        const auto json=FetchWeatherJson(stop,L"services.swpc.noaa.gov",L"/json/planetary_k_index_1m.json");
        return Parse(json,std::chrono::system_clock::now());
    });
    if(!reading)return {};
    return reading->kp;
}

std::optional<EarthObservation> EarthWeatherLive::Update(bool allowed,double latitudeDeg,double longitudeDeg){
    const auto cell=allowed?Location(latitudeDeg,longitudeDeg):std::nullopt;
    if(!cell){feed.Reset();location.reset();return {};}
    if(cell!=location){
        location=cell;
        feed.Reset(std::chrono::seconds(2));
    }
    const auto reading=feed.Poll(std::chrono::minutes(15),[here=*cell](std::stop_token stop){
        const auto json=FetchWeatherJson(stop,L"api.open-meteo.com",here.Path().c_str());
        return Parse(json,std::chrono::system_clock::now());
    });
    if(!reading)return {};
    return reading->conditions;
}
