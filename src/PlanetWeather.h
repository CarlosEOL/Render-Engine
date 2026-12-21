#pragma once
#include "Astronomy.h"
#include "AuroraMode.h"
#include "EarthObservation.h"
#include "PlanetTerrain.h"
#include "WeatherOverride.h"
#include "glad/glad.h"
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <deque>
#include <optional>
#include <cmath>
#include <cstdint>

// Seeded visual weather, shared by clouds, ocean geometry and reflections.
// It represents circulation/storms, not a numerical atmospheric forecast.
namespace PlanetWeather {
struct Profile {
    unsigned seed=0;
    float radiusMetres=6371000,seaLevel=.035f,temperature=288,wind=8;
    bool oceanOnly=false,enabled=true;
    bool metalCore=false,magneticField=false,atmosphere=false;
    bool thinPolarClouds=false;
    bool mappedEarth=false;
    bool layeredTerrain=false;
    bool waterCycle=true;
};
struct State {
    glm::vec4 parameters{}; // ambient wind m/s, humidity, seed offset, radius m
    glm::vec3 advection{};
    std::array<glm::vec4,3> storms{}; // unit centre, current maximum wind m/s
    std::array<glm::vec4,3> shapes{}; // angular radius, hemisphere, phase, life
    std::array<glm::vec4,4> spectrum{}; // periodic wave vector (rad/m), amplitude
    glm::vec4 phases{};
    glm::vec4 ripplePhases{};
    float foamPhase=0,rainPhase=0;
    glm::vec4 auroraAxis{};   // Body-fixed dipole, w = precipitation activity (zero disables).
    glm::vec4 auroraMotion{}; // Wrapped convection, fold and ray phases, then fixed longitude seed.
    glm::vec2 auroraScale{1,0}; // Relative brightness/sample budget and additional oval expansion.
    bool thinPolarClouds=false;
    Profile climate{};
    float stormActivity=0;
    float dustWind=0;
    Multiplayer::WeatherOverride forecast{};
    std::optional<EarthObservation> observation;
    glm::vec3 observationCenter{};

    Multiplayer::WeatherOverride::Mode ForecastAt(const glm::vec3& n)const{
        using Forecast=Multiplayer::WeatherOverride;
        if(forecast.mode==Forecast::Auto)return Forecast::Auto;
        const double radius=glm::length(forecast.center);
        return radius>0 && glm::distance(glm::dvec3(n)*radius,forecast.center)<=Forecast::radius?
            forecast.mode:Forecast::Auto;
    }
    const EarthObservation* ObservationAt(const glm::vec3& n)const{
        if(!observation || !climate.mappedEarth || ForecastAt(n)!=Multiplayer::WeatherOverride::Auto)return nullptr;
        return glm::distance(n,observationCenter)*climate.radiusMetres<=20000.f?&*observation:nullptr;
    }
};
inline float Season(double seconds){
    return float(std::cos(std::remainder(seconds/(365.25*86400.),1.0)*glm::two_pi<double>()));
}
inline float Unit(unsigned value){value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;value^=value>>16;return (value&0xffffffu)/16777215.f;}
inline glm::vec3 Dipole(float tilt,float eastLongitude){
    return {std::sin(tilt)*std::cos(eastLongitude),std::cos(tilt),-std::sin(tilt)*std::sin(eastLongitude)};
}
inline constexpr glm::vec4 rippleFrequencies{8,21,55,144};
inline bool Ocean(const Profile& p,const glm::vec3& n){
    if(p.mappedEarth && PlanetTerrain::HasEarthMap())return PlanetTerrain::EarthGeography(n,false).y>.95f;
    return p.oceanOnly || PlanetTerrain::SurfaceElevation(n,p.seed,0,p.seaLevel,1,0,false,nullptr,false,0,p.layeredTerrain)<=p.seaLevel+1e-6f;
}
inline std::array<glm::vec3,3> Centres(const Profile& p){
    struct Entry{unsigned seed;float sea;bool ocean,earth,layered;std::array<glm::vec3,3> centres;};
    static std::deque<Entry> cache;
    for(const auto& entry:cache)if(entry.seed==p.seed && entry.sea==p.seaLevel && entry.ocean==p.oceanOnly && entry.earth==p.mappedEarth &&
        entry.layered==p.layeredTerrain)return entry.centres;
    std::array<glm::vec3,3> centres{};
    for(unsigned i=0;i<3;++i)for(unsigned attempt=0;attempt<48;++attempt){
        const unsigned h=p.seed+i*1337+attempt*7907;
        const float latitude=glm::radians(12.f+20*Unit(h+31))*(i==1?-1.f:1.f),longitude=glm::two_pi<float>()*Unit(h+79);
        const glm::vec3 n{std::cos(latitude)*std::cos(longitude),std::sin(latitude),std::cos(latitude)*std::sin(longitude)};
        if(!Ocean(p,n))continue;
        bool separate=true;for(unsigned j=0;j<i;++j)if(glm::dot(n,centres[j])>.92f)separate=false;
        if(separate){centres[i]=n;break;}
    }
    if(cache.size()==32)cache.pop_front();cache.push_back({p.seed,p.seaLevel,p.oceanOnly,p.mappedEarth,p.layeredTerrain,centres});return centres;
}
// Keep the ocean and the short indoor spectrum on the same dispersion law.
inline void SetWave(State& s,int i,glm::vec3 k,float height,double seconds){
    s.spectrum[i]={k,height};
    const double omega=std::sqrt(9.81*glm::length(k));
    const double phase=-seconds*omega+i*1.618;
    const auto wrap=[](double angle){return static_cast<float>(std::remainder(angle,glm::two_pi<double>()));};
    s.phases[i]=wrap(phase);
    // Scale the continuous phase first. Scaling a wrapped angle by a
    // fractional factor makes its sine or cosine jump at each base cycle.
    s.ripplePhases[i]=wrap(phase*std::sqrt(static_cast<double>(rippleFrequencies[i])));
    if(i==0)s.foamPhase=wrap(phase*.3);
}
inline State Make(const Profile& p,double seconds,float windScale=1,float stormScale=1,AuroraSettings aurora={}){
    State s;
    s.climate=p;
    s.thinPolarClouds=p.thinPolarClouds;
    if(!std::isfinite(seconds))seconds=0;
    // Keep sub-frame timing even when the simulation epoch is years away.
    s.rainPhase=float(glm::mod(seconds*1.25,256.));
    if(aurora.mode!=AuroraMode::Off && p.metalCore && p.magneticField && p.atmosphere){
        // WMM2025 geocentric pole for Earth. Other worlds keep their seeded dipoles.
        const auto axis=p.mappedEarth?Dipole(glm::radians(9.21f),glm::radians(-72.76f)):
            Dipole(.12f+.12f*Unit(p.seed+907),-Unit(p.seed+1009)*glm::two_pi<float>());
        const float seed=Unit(p.seed+797)*glm::two_pi<float>();
        float activity=1.f;
        if(aurora.Simulated(p.mappedEarth)){
            // Seeded storm windows. Below threshold there is no aurora pass,
            // but the dipole remains available for arriving stellar ejecta.
            const double driver=.50*std::cos(seconds/3960.+seed)+.32*std::sin(seconds/890.+3*seed)
                +.18*std::cos(seconds/227.+7*seed);
            activity=glm::smoothstep(0.f,.67f,float(driver));
        }else if(aurora.mode==AuroraMode::Live){
            // Kp describes Earth only. Keep synthetic eruptions separate from
            // the observation. A missing or invalid report fails dark.
            const float kp=aurora.liveKp>=0 && aurora.liveKp<=9?aurora.liveKp:0.f;
            activity=glm::smoothstep(0.f,6.f,kp);
            s.auroraScale.y=.16f*glm::smoothstep(3.f,9.f,kp);
        }else if(aurora.mode==AuroraMode::Half){
            s.auroraScale.x=.5f;
        }
        s.auroraAxis={axis,activity};
        const auto phase=[seconds](double scale){return float(std::remainder(seconds/scale,glm::two_pi<double>()));};
        s.auroraMotion={phase(137.),phase(23.),phase(4.7),seed};
    }
    windScale=std::isfinite(windScale)?glm::clamp(windScale,0.f,4.f):1.f;
    // Dry worlds can lift dust even when the water cycle is disabled.
    if(p.atmosphere && !p.waterCycle)s.dustWind=glm::clamp(p.wind*windScale,0.f,60.f);
    if(!p.enabled)return s;
    stormScale=std::isfinite(stormScale)?glm::clamp(stormScale,0.f,2.f):1.f;
    s.stormActivity=stormScale;
    const float wind=glm::clamp(p.wind*windScale,0.f,60.f);
    const float humidity=p.oceanOnly?.62f:p.seaLevel>-.2f?.58f:.28f;
    s.parameters={wind,humidity,Unit(p.seed)*127,p.radiusMetres};
    for(int i=0;i<3;++i)s.advection[i]=static_cast<float>(std::remainder(seconds*wind/p.radiusMetres*(i==0?-.6:i==1?1.1:-.35),glm::two_pi<double>()));
    if(p.temperature>=273 && p.temperature<=320 && stormScale>0){
        const auto centres=Centres(p);
        for(int i=0;i<3;++i){
            auto centre=centres[i];if(glm::length(centre)<.5f)continue;
            const double period=(6+3*Unit(p.seed+i+19))*86400.;
            const float age=static_cast<float>(glm::fract(seconds/period+.20+.50*Unit(p.seed+i+43)));
            const float life=glm::smoothstep(0.f,.18f,age)*(1-glm::smoothstep(.70f,1.f,age));
            const double drift=.018*std::sin(seconds/(86400.*2.5)+i);
            centre=glm::vec3(centre.x*std::cos(drift)-centre.z*std::sin(drift),centre.y,centre.x*std::sin(drift)+centre.z*std::cos(drift));
            const float ocean=Ocean(p,centre)?1.f:0.f;
            s.storms[i]={centre,(42+20*Unit(p.seed+i+71))*life*ocean*stormScale*windScale};
            s.shapes[i]={.055f+.035f*Unit(p.seed+i+101),centre.y>0?1.f:-1.f,
                static_cast<float>(std::remainder(seconds/(1800.+1200*Unit(p.seed+i+181)),glm::two_pi<double>())),life*ocean*stormScale};
        }
    }
    const float heading=glm::two_pi<float>()*Unit(p.seed+401);
    const float wavelength[4]={256,100,32,10},height[4]={.44f,.19f,.075f,.022f};
    for(int i=0;i<4;++i){
        const float angle=heading+(i%2?-.35f:.22f)*i;
        const float count=4096/wavelength[i];
        // A three-dimensional directional spectrum avoids every swell collapsing
        // into parallel stripes at equatorial surface locations.
        const float elevation=(i%2?-.65f:.45f)+.3f*Unit(p.seed+421+i);
        const auto direction=glm::vec3(std::cos(angle)*std::cos(elevation),std::sin(elevation),std::sin(angle)*std::cos(elevation));
        const auto k=glm::round(direction*count)*(glm::two_pi<float>()/4096.f);
        SetWave(s,i,k,height[i],seconds);
    }
    return s;
}
inline Profile Miller(){
    Profile profile{731,6371000,.035f,288,14,true,true,true,true,true};
    profile.thinPolarClouds=true;
    return profile;
}
inline float StormWind(const State& s,int index,const glm::vec3& n){
    const auto& storm=s.storms[index];
    if(storm.w<=0)return 0;
    const float r=std::acos(glm::clamp(glm::dot(n,glm::vec3(storm)),-1.f,1.f))/s.shapes[index].x;
    return storm.w*glm::smoothstep(.05f,.20f,r)*std::exp(-r*r*3.f);
}
inline float WindSpeed(const State& s,const glm::vec3& direction){
    if(s.parameters.w<=0)return 0;
    const auto n=glm::normalize(direction);float wind=s.parameters.x*(.72f+.28f*std::cos(n.y*6));
    for(int i=0;i<3;++i)wind+=StormWind(s,i,n);
    return std::min(wind,85.f);
}
// Planet-fixed wind in m/s, tangent to the surface. The prevailing flow
// follows the primary swell, with circulation from each local storm.
inline glm::vec3 SurfaceWind(const State& s,const glm::vec3& n){
    if(const auto* live=s.ObservationAt(n)){
        // A meteorological bearing gives the direction the wind comes from.
        const auto east=std::abs(n.y)<.999999f?glm::normalize(glm::cross(glm::vec3(0,1,0),n)):glm::vec3(0,0,-1);
        const float bearing=glm::radians(live->windFrom);
        return -live->windSpeed*(std::cos(bearing)*glm::cross(n,east)+std::sin(bearing)*east);
    }
    if(s.parameters.w<=0 || s.parameters.x<=0)return glm::vec3(0);
    const auto prevailing=glm::vec3(s.spectrum[0]);
    const auto tangent=prevailing-n*glm::dot(n,prevailing);
    const float ambient=s.parameters.x*(.72f+.28f*std::cos(n.y*6));
    auto wind=tangent*(ambient/std::max(glm::length(tangent),.002f));
    for(int i=0;i<3;++i){
        const float speed=StormWind(s,i,n);
        if(speed<=0)continue;
        const auto around=glm::cross(glm::vec3(s.storms[i]),n);
        wind+=around*(speed*s.shapes[i].y/std::max(glm::length(around),1e-6f));
    }
    return wind*(85.f/std::max(glm::length(wind),85.f));
}

struct LocalConditions {
    float rain=0,snow=0,flash=0;
    float humidity=0,dust=0,groundMetres=0;
    float cloudBaseMetres=0;
    glm::vec3 wind{},bolt{};
    double thunderTime=-1;
};

inline float LocalTemperature(const Profile& climate,const glm::vec3& n,float altitude,double seconds){
    const float latitude=std::abs(n.y);
    return climate.temperature+(climate.oceanOnly?9.f*(.3f-latitude):
        23.f-52.f*std::pow(latitude,1.65f)-n.y*Season(seconds)*11.f)-.0062f*std::max(0.f,altitude);
}
inline LocalConditions Conditions(const State& s,const glm::vec3& n,float altitude,double seconds) {
    LocalConditions result;
    const auto& climate=s.climate;
    using Forecast=Multiplayer::WeatherOverride;
    const auto* live=s.ObservationAt(n);
    if(!climate.atmosphere || !climate.waterCycle || (!live && s.stormActivity<=0 && s.forecast.mode==Forecast::Auto) ||
        altitude>13500 || !std::isfinite(seconds))return result;
    const float ground=climate.oceanOnly?0.f:climate.mappedEarth?
        std::max(0.f,PlanetTerrain::EarthGeography(n).x):
        PlanetTerrain::SurfaceElevation(n,climate.seed,0,climate.seaLevel,.003f,0,
            false,nullptr,false,0,climate.layeredTerrain)*climate.radiusMetres;
    const float height=altitude-ground;
    const float cloudBase=std::max(ground+650.f,altitude+150.f);
    if(height>3400 || cloudBase>12400)return result;

    const float latitude=std::abs(n.y);
    const float temperature=LocalTemperature(climate,n,altitude,seconds);
    const float seed=s.parameters.z;
    const float day=float(std::remainder(seconds/86400.,200*glm::two_pi<double>()));
    const glm::vec3 advected=n+SurfaceWind(s,n)*day*.00025f;
    const float front=.50f+.27f*std::sin(glm::dot(advected,glm::vec3(19,-33,14))+day*.65f+seed)
        +.16f*std::sin(glm::dot(n,glm::vec3(-35,53,42))-day*1.3f+seed*1.7f)
        +.07f*std::sin(glm::dot(n,glm::vec3(211,114,-134))+day*2.5f);
    const float tropics=1-glm::smoothstep(.05f,.42f,latitude);
    const float dryBelt=std::exp(-std::pow((latitude-.43f)/.13f,2));
    const float upland=glm::smoothstep(250.f,2400.f,ground)*(1-.55f*latitude);
    const float humidity=glm::clamp(s.parameters.y+.13f*tropics+.13f*upland-.13f*dryBelt-.18f*latitude*latitude,0.f,1.f);
    float storm=0;
    for(int i=0;i<3;++i)storm+=StormWind(s,i,n)/42.f;
    const float wetness=glm::smoothstep(.73f,1.06f,front+.53f*humidity+.40f*storm);
    const float boundaryLayer=1-glm::smoothstep(1900.f,3400.f,height);
    result.groundMetres=ground;
    result.humidity=glm::clamp(humidity+.29f*wetness,0.f,1.f)*boundaryLayer;
    if(!climate.oceanOnly && dryBelt>.001f && temperature>275.f && !Ocean(climate,n)){
        result.dust=dryBelt*glm::smoothstep(275.f,295.f,temperature)*(1-wetness)
            *glm::smoothstep(3.f,10.f,WindSpeed(s,n))*boundaryLayer;
    }
    // Seeded weather windows drift across the planet. Blend adjacent draws
    // so storms build and dissipate without jumping across a cell boundary.
    const double window=(seconds+glm::dot(glm::dvec3(n),glm::dvec3(133000,67000,-105000)))/14400.;
    const double whole=std::floor(window);
    const auto eventKey=[&](double slot){
        const auto wrapped=static_cast<unsigned>(glm::mod(slot,16777216.0));
        return Unit(climate.seed+51371u+wrapped*747796405u);
    };
    const float opportunity=glm::smoothstep(.13f,.48f,glm::mix(eventKey(whole),eventKey(whole+1),
        glm::smoothstep(.12f,.88f,static_cast<float>(window-whole))));
    float amount=glm::clamp(wetness*s.stormActivity,0.f,1.f)*opportunity
        *boundaryLayer;
    float liquid=glm::smoothstep(272.f,275.f,temperature);
    // Host overrides take priority inside their own fixed area. A live
    // report replaces local precipitation, never the whole planet's climate.
    auto mode=s.ForecastAt(n);
    if(mode==Forecast::Clear){result.humidity=.25f;result.dust=0;return result;}
    if(live){
        const int code=live->code;
        const bool snow=(code>=71 && code<=77) || code==85 || code==86;
        const bool thunder=code>=95;
        const bool precipitation=snow || thunder || (code>=51 && code<=67) || (code>=80 && code<=82);
        result.humidity=live->humidity*boundaryLayer;
        result.dust=0;
        liquid=snow?0.f:precipitation?1.f:glm::smoothstep(-1.f,2.f,live->temperatureC);
        // WMO can report drizzle even if the accumulated amount rounded to 0.
        const float minimum=thunder?.65f:precipitation?.16f:0.f;
        amount=std::max(minimum,1.f-std::exp(-.48f*live->precipitation))*boundaryLayer;
        mode=thunder?Forecast::Thunderstorm:snow?Forecast::Snow:Forecast::Rain;
    }else if(mode!=Forecast::Auto){
        result.humidity=boundaryLayer;result.dust=0;
        liquid=(mode==Forecast::Snow || mode==Forecast::Blizzard)?0.f:1.f;
        amount=boundaryLayer*(mode==Forecast::Rain || mode==Forecast::Snow?.78f:1.f);
    }
    result.rain=amount*liquid;
    result.snow=amount*(1-liquid);
    if(amount<.012f)return result;
    result.cloudBaseMetres=cloudBase;
    result.wind=SurfaceWind(s,n);
    if(!live && (mode==Forecast::Blizzard || mode==Forecast::Thunderstorm)){
        const auto east=glm::normalize(glm::cross(glm::vec3(0,std::abs(n.y)<.99f?1.f:0.f,std::abs(n.y)<.99f?0.f:1.f),n));
        const float speed=glm::length(result.wind);
        result.wind=(speed>.1f?result.wind/speed:east)*std::max(speed,mode==Forecast::Blizzard?25.f:16.f);
    }

    // A seeded electrical cell produces repeatable lightning and delayed thunder.
    const float electric=mode==Forecast::Thunderstorm?1.f:mode!=Forecast::Auto?0.f:
        opportunity*glm::smoothstep(.66f,.98f,wetness)*glm::smoothstep(278.f,297.f,temperature)
        *glm::clamp(.35f+.60f*tropics+storm,0.f,1.f);
    if(electric<.18f)return result;
    const glm::ivec3 cell(glm::floor(n*(climate.radiusMetres/18000.f)));
    const unsigned key=climate.seed+unsigned(cell.x)*73856093u+unsigned(cell.y)*19349663u+unsigned(cell.z)*83492791u;
    const double period=23.+25.*Unit(key+11),offset=period*Unit(key+17);
    const double start=std::floor((seconds+offset)/period)*period-offset;
    if(Unit(key+31+unsigned(std::fmod(std::abs(std::floor(start/period)),16777216.)))>electric)return result;
    const float age=float(seconds-start);
    const float range=1300.f+4200.f*Unit(key+57);
    const glm::vec3 east=glm::normalize(glm::cross(glm::vec3(0,std::abs(n.y)<.99f?1.f:0.f,std::abs(n.y)<.99f?0.f:1.f),n));
    const float heading=glm::two_pi<float>()*Unit(key+89);
    result.bolt=(east*std::cos(heading)+glm::cross(n,east)*std::sin(heading))*range+n*(2200.f-height);
    result.flash=electric*(std::exp(-age*31.f)+.40f*std::exp(-std::abs(age-.092f)*85.f));
    result.thunderTime=start+std::sqrt(range*range+(2200.f-height)*(2200.f-height))/343.;
    return result;
}
inline LocalConditions ConditionsAtView(const State& weather,const glm::dvec3& offsetAu,double radiusAu,
                                        const glm::dmat3& rotation,double seconds) {
    const auto relative=glm::transpose(rotation)*offsetAu;
    const double distance=glm::length(relative);
    if(distance<=0)return {};
    const float altitude=static_cast<float>((glm::length(offsetAu)-radiusAu)*Astronomy::metresPerAu);
    return Conditions(weather,glm::vec3(relative/distance),altitude,seconds);
}
inline const char* LightningShaderFunctions(){return R"(
uniform vec4 weatherLightning; // Camera-relative metres, flash strength.
vec3 lightningIllumination(vec3 location,vec3 normal){
    if(weatherLightning.w<=.008)return vec3(0);
    vec3 delta=weatherLightning.xyz-location;
    float squared=dot(delta,delta);
    if(squared>256e6)return vec3(0);
    float distance=sqrt(max(squared,1.0));
    float strength=weatherLightning.w*16e6/(squared+1.8e6)*(1.0-smoothstep(10400.0,16000.0,distance));
    return vec3(.69,.80,1)*strength*max(0.0,dot(normal,delta/distance));
}
)";}
inline double WaveHeight(const State& s,const glm::dvec3& metres,const glm::vec3& n){
    const float wind=WindSpeed(s,n);double height=0;
    const auto p=glm::mod(metres,glm::dvec3(4096));
    for(int i=0;i<4;++i){const auto k=glm::vec3(s.spectrum[i]);const double length=glm::length(k);if(length==0)continue;
        const double amplitude=std::min(s.spectrum[i].w*std::pow(wind/8.,1.65),.20/length);
        const double phase=glm::dot(p,glm::dvec3(k))+s.phases[i],steepness=std::min(.20,.5*length*amplitude);
        height+=amplitude*(std::sin(phase)-steepness*std::cos(2*phase));
    }return height;
}
// A program keeps these locations until it is relinked. Keep the values
// per renderer because the same weather state also feeds reflection views.
struct Uniforms {
    int weatherParameters,weatherAdvection,weatherStorms,weatherShapes,weatherSpectrum;
    int weatherPhases,weatherRipplePhases,weatherRippleFrequencies,weatherFoamPhase,weatherRainPhase;
    int auroraAxis,auroraMotion,auroraScale,thinPolarClouds;
    void Resolve(unsigned program){
        weatherParameters=glGetUniformLocation(program,"weatherParameters");
        weatherAdvection=glGetUniformLocation(program,"weatherAdvection");
        weatherStorms=glGetUniformLocation(program,"weatherStorms");
        weatherShapes=glGetUniformLocation(program,"weatherShapes");
        weatherSpectrum=glGetUniformLocation(program,"weatherSpectrum");
        weatherPhases=glGetUniformLocation(program,"weatherPhases");
        weatherRipplePhases=glGetUniformLocation(program,"weatherRipplePhases");
        weatherRippleFrequencies=glGetUniformLocation(program,"weatherRippleFrequencies");
        weatherFoamPhase=glGetUniformLocation(program,"weatherFoamPhase");
        weatherRainPhase=glGetUniformLocation(program,"weatherRainPhase");
        auroraAxis=glGetUniformLocation(program,"auroraAxis");
        auroraMotion=glGetUniformLocation(program,"auroraMotion");
        auroraScale=glGetUniformLocation(program,"auroraScale");
        thinPolarClouds=glGetUniformLocation(program,"thinPolarClouds");
    }
    void Upload(const State& s)const{
        glUniform4fv(weatherParameters,1,glm::value_ptr(s.parameters));
        glUniform3fv(weatherAdvection,1,glm::value_ptr(s.advection));
        glUniform4fv(weatherStorms,3,glm::value_ptr(s.storms[0]));
        glUniform4fv(weatherShapes,3,glm::value_ptr(s.shapes[0]));
        glUniform4fv(weatherSpectrum,4,glm::value_ptr(s.spectrum[0]));
        glUniform4fv(weatherPhases,1,glm::value_ptr(s.phases));
        glUniform4fv(weatherRipplePhases,1,glm::value_ptr(s.ripplePhases));
        glUniform4fv(weatherRippleFrequencies,1,glm::value_ptr(rippleFrequencies));
        glUniform1f(weatherFoamPhase,s.foamPhase);
        glUniform1f(weatherRainPhase,s.rainPhase);
        glUniform4fv(auroraAxis,1,glm::value_ptr(s.auroraAxis));
        glUniform4fv(auroraMotion,1,glm::value_ptr(s.auroraMotion));
        glUniform2f(auroraScale,s.auroraScale.x,s.auroraScale.y);
        glUniform1i(thinPolarClouds,s.thinPolarClouds);
    }
};
inline void Upload(unsigned program,const State& s){
    Uniforms uniforms;
    uniforms.Resolve(program);
    uniforms.Upload(s);
}
inline const char* ShaderFunctions(){return R"(
uniform vec4 weatherParameters,weatherPhases;
uniform vec4 auroraAxis,auroraMotion;
uniform vec2 auroraScale;
uniform vec3 weatherAdvection;
uniform vec4 weatherStorms[3],weatherShapes[3],weatherSpectrum[4];
float weatherWind(vec3 n){
    float wind=weatherParameters.x*(.72+.28*cos(n.y*6.0));
    for(int i=0;i<3;++i){
        if(weatherStorms[i].w<=0.0)continue;
        float r=acos(clamp(dot(n,weatherStorms[i].xyz),-1.0,1.0))/weatherShapes[i].x;
        wind+=weatherStorms[i].w*smoothstep(.05,.20,r)*exp(-r*r*3.0);
    }return min(wind,85.0);
}
float weatherWaveAmplitude(int i,float wind){
    return min(weatherSpectrum[i].w*pow(max(wind,0.0)/8.0,1.65),.20/max(length(weatherSpectrum[i].xyz),1e-6));
}
float weatherWaveHeight(vec3 metres,vec3 n){
    vec3 p=mod(metres,4096.0);float height=0.0,wind=weatherWind(n);
    for(int i=0;i<4;++i){
        float amplitude=weatherWaveAmplitude(i,wind),phase=dot(p,weatherSpectrum[i].xyz)+weatherPhases[i];
        float steepness=min(.20,.5*length(weatherSpectrum[i].xyz)*amplitude);
        height+=amplitude*(sin(phase)-steepness*cos(2.0*phase));
    }
    return height;
}
)";}
inline const char* SurfaceShaderFunctions(){return R"(
uniform vec4 weatherRipplePhases,weatherRippleFrequencies;
uniform float weatherFoamPhase,weatherRainPhase;
float weatherWaveFootprint(vec3 k,vec3 dx,vec3 dy){
    return abs(dot(k,dx))+abs(dot(k,dy));
}
vec3 weatherFilteredWaveGradient(vec3 metres,vec3 n,vec3 dx,vec3 dy){
    vec3 gradient=vec3(0),p=mod(metres,4096.0);float wind=weatherWind(n);
    for(int i=0;i<4;++i){
        vec3 k=weatherSpectrum[i].xyz;if(length(k)<1e-6)continue;float a=dot(p,k)+weatherPhases[i];
        float visible=1.0-smoothstep(.7,3.0,weatherWaveFootprint(k,dx,dy));
        float amplitude=weatherWaveAmplitude(i,wind),steepness=min(.20,.5*length(k)*amplitude);
        gradient+=amplitude*k*(cos(a)+2.0*steepness*sin(2.0*a))*visible;
        // Fine capillary/wind detail remains in the material, not coarse mesh
        // displacement. Integer frequency multiples retain coordinate wrapping.
        vec3 rippleK=k*weatherRippleFrequencies[i];float ripple=dot(p,rippleK)+weatherRipplePhases[i];
        float rippleVisible=1.0-smoothstep(.7,3.0,weatherWaveFootprint(rippleK,dx,dy));
        gradient+=normalize(rippleK)*(.025+.025*float(i))*smoothstep(0.0,14.0,wind)*cos(ripple)*rippleVisible;
    }
    return gradient-n*dot(gradient,n);
}
// Each half-metre cell has a jittered impact point and its own clock.
// Two offset layers allow overlapping wavefronts without a neighbour loop.
vec3 puddleDrop(vec2 p,vec2 slope,float rain,float blur){
    vec2 q=p*2.0;
    vec2 cell=mod(floor(q),8192.0);
    vec3 seed=fract(cell.xyx*vec3(.1031,.11369,.13787));
    seed+=dot(seed,seed.yzx+19.19);
    float clock=weatherRainPhase+fract((seed.x+seed.y)*seed.z);
    float age=fract(clock);
    seed+=mod(floor(clock),256.0)*vec3(.073,.171,.263);
    vec3 drop=fract((seed.xxy+seed.yzz)*seed.zyx);
    float strength=smoothstep(drop.z*.87,drop.z*.87+.13,rain);
    vec2 delta=.5*(fract(q)-.5)+.16*(drop.xy-.5);
    // Correct the projected circles for the slope of the local tangent.
    float r=length(vec3(delta,dot(delta,slope)));
    float front=r-age*.153;
    float first=front/(.008+blur);
    float wake=(front+.034)/(.010+blur);
    float crest=exp(-first*first);
    float trail=exp(-wake*wake)*smoothstep(.19,.34,age);
    float fade=strength*smoothstep(0.,.035,age)*(1.-smoothstep(.18,1.,age))*(1.-smoothstep(.148,.17,r));
    float splash=(1.-smoothstep(.003,.022+blur,r))*(1.-smoothstep(.04,.13,age));
    vec2 gradient=(delta+slope*dot(delta,slope))/max(.001,r);
    return fade*vec3(gradient*(first*crest+.56*wake*trail)*.31,splash+.19*crest+.08*trail);
}
vec3 puddleNormal(vec3 metres,vec3 up,float rain,float rangeMetres,out float splash){
    vec3 tilt=.008*sin(mod(metres,1.0)*25.132741+weatherPhases.xyz);
    splash=0.;
    if(rain>.012 && rangeMetres<32.){
        // Dominant-plane projection keeps both raster and SSR anchored to the
        // same 4096 m planet tile, independent of camera position or heading.
        vec3 u=abs(up);
        bool yz=u.x>max(u.y,u.z),xz=!yz && u.y>u.z;
        vec2 p=yz?metres.yz:xz?metres.xz:metres.xy;
        vec2 slope=yz?up.yz/up.x:xz?up.xz/up.y:up.xy/up.z;
        float blur=min(.01,rangeMetres*.0005);
        vec3 drops=puddleDrop(p,slope,rain,blur)+puddleDrop(p+vec2(21.216,7.284),slope,rain,blur);
        drops*=1.-smoothstep(7.,32.,rangeMetres);
        tilt-=yz?vec3(0.,drops.xy):xz?vec3(drops.x,0.,drops.y):vec3(drops.xy,0.);
        splash=drops.z;
    }
    return normalize(up+tilt-up*dot(up,tilt));
}
vec3 weatherWaveGradient(vec3 metres,vec3 n,bool filtering){
    return weatherFilteredWaveGradient(metres,n,filtering?dFdx(metres):vec3(0),filtering?dFdy(metres):vec3(0));
}
float weatherFilteredOceanFoam(vec3 metres,vec3 n,vec3 dx,vec3 dy){
    vec3 p=mod(metres,4096.0);float wind=weatherWind(n),compression=0.0;
    for(int i=0;i<4;++i){
        vec3 k=weatherSpectrum[i].xyz;float a=dot(p,k)+weatherPhases[i];
        float visible=1.0-smoothstep(.8,3.0,weatherWaveFootprint(k,dx,dy));
        compression+=weatherWaveAmplitude(i,wind)*length(k)*pow(max(sin(a),0.0),3.0)*visible;
    }
    // Whole cycles per spatial tile keep the breakup continuous at its edges.
    const float tileFrequency=6.283185307179586/4096.0;
    float breakup=.65+.35*sin(dot(p,vec3(476,189,346)*tileFrequency)+weatherFoamPhase)
        *sin(dot(p,vec3(-202,398,150)*tileFrequency));
    return smoothstep(.09,.34,compression)*smoothstep(7.0,22.0,wind)*breakup;
}
float weatherOceanFoam(vec3 metres,vec3 n){
    return weatherFilteredOceanFoam(metres,n,dFdx(metres),dFdy(metres));
}
)";}
}
