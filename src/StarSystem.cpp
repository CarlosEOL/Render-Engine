#include "StarSystem.h"
#include <memory>
#include "SurfaceMaterial.h"
#include "SurfaceCollision.h"
#include "Astronaut.h"
#include "CameraMotion.h"
#include "Astronomy.h"
#include "PlanetTerrain.h"
#include "EarthExcavation.h"
#include "RaceCircuits.h"
#include "CoastalRelief.h"
#include "AssetManager.h"
#include "UniverseCatalog.h"
#include "glad/glad.h"
#include <GLFW/glfw3.h>
#include "Keybinds.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iomanip>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>
#include "GalacticCore.h"
#include "WormholePhysics.h"
#include "InterstellarWorlds.h"
#include "GiantAtmosphere.h"
#include "LensCalibration.h"
#include "FlightUnits.h"
#ifdef RENDER_ENGINE_DX12
#include "dx12/Dx12SceneBridge.h"
#endif

unsigned int compileShaderProgram(const char *, const char *);

namespace
{
constexpr float surfaceRayRangeMetres=125000.f;
constexpr double SurfaceBound(double radiusAu){
    // Conservative envelope for displaced terrain and oblate planets.
    return radiusAu*1.15+50000./Astronomy::metresPerAu;
}
#ifdef RENDER_ENGINE_DX12
bool FrozenRayArea(const glm::dvec3& local,double metres,float winter) {
    if(local.y<=.90)return false;
    // Include the terrain footprint and the reach of the secondary rays.
    const double sine=glm::clamp(2*surfaceRayRangeMetres/metres,0.0,1.0);
    const double horizontal=glm::length(glm::dvec2(local.x,local.z));
    const double minLatitude=glm::clamp(local.y*std::sqrt(1-sine*sine)-horizontal*sine,-1.0,1.0);
    const double maxIceEdge=glm::mix(.977,.944,static_cast<double>(winter))+.007+.009+
        std::hypot(.026,.016)*std::sqrt(std::max(0.0,1-minLatitude*minLatitude));
    return minLatitude>std::max(.90,maxIceEdge);
}
#endif
double Random(std::mt19937_64 &engine, double lower, double upper)
{
    if(!std::isfinite(lower) || !std::isfinite(upper) || lower>upper)
        throw std::runtime_error("Star generation requested an invalid random range: "+
            std::to_string(lower)+" to "+std::to_string(upper));
    return std::uniform_real_distribution<double>(lower, upper)(engine);
}

} // namespace

StarSystem::Star StarSystem::DescribeStar(int id, const std::string &name)
{
    if(id==InterstellarWorlds::neutronStarId){
        Star result;result.id=id;result.name="Panurge";result.classification="Neutron star / compact companion";result.systemSeed=Universe::SystemSeed(id);
        result.massSolar=InterstellarWorlds::neutronStarMassSolar;
        result.radiusSolar=InterstellarWorlds::neutronStarRadiusMetres/(Astronomy::solarRadiusAu*Astronomy::metresPerAu);
        result.temperature=InterstellarWorlds::neutronStarTemperature;result.ageGyr=1;
        result.luminositySolar=result.radiusSolar*result.radiusSolar*std::pow(result.temperature/5772.,4);return result;
    }
    if(Universe::StarIndex(id)>=Universe::LegacyStarCount){
        const auto p=Universe::Properties(Universe::StarIndex(id));Star result;
        result.id=id;result.name=name;result.systemSeed=Universe::SystemSeed(id);
        result.massSolar=p.massSolar;result.radiusSolar=p.radiusSolar;result.temperature=p.temperature;
        result.luminositySolar=p.luminositySolar;result.ageGyr=p.ageGyr;
        result.classification=std::string(1,p.spectral)+" V procedural main-sequence star";return result;
    }
    if(id>=4 && id<=8) {
        const double temperatures[]={5200,10000,3500,6200,8500};
        const double radii[]={1,2,.65,1.2,1.8};
        const double masses[]={.9,2.4,.4,1.1,1.9};
        const char* types[]={"K0 V main-sequence star","A0 V main-sequence star","M2 V main-sequence star","F8 V main-sequence star","A5 V main-sequence star"};
        Star result;result.id=id;result.name=name;result.classification=types[id-4];
        result.systemSeed=Universe::SystemSeed(id);
        result.temperature=temperatures[id-4];result.radiusSolar=radii[id-4];result.massSolar=masses[id-4];
        result.luminositySolar=result.radiusSolar*result.radiusSolar*std::pow(result.temperature/5772.0,4);
        result.ageGyr=.45*std::min(13.7,10*result.massSolar/result.luminositySolar);
        return result;
    }
    std::mt19937_64 random(Universe::SystemSeed(id));
    Star result;
    result.id = id;
    result.name = name;
    result.systemSeed=Universe::SystemSeed(id);
    const auto population=Universe::IsStar(id)?Universe::StarPopulation(Universe::StarIndex(id)):Universe::Population::LocalDisk;
    const bool oldPopulation=population==Universe::Population::Bulge || population==Universe::Population::Halo;
    double choice = Random(random, 0, 1);
    if(oldPopulation)choice*=.90;
    else if(population==Universe::Population::SpiralArm && choice>.92)choice=Random(random,.985,1);
    char spectral;
    if (choice < 0.55)
    {
        spectral = 'M';
        result.massSolar = Random(random, 0.10, 0.55);
        result.temperature = Random(random, 2700, 3900);
    }
    else if (choice < 0.78)
    {
        spectral = 'K';
        result.massSolar = Random(random, 0.55, 0.85);
        result.temperature = Random(random, 3900, 5200);
    }
    else if (choice < 0.90)
    {
        spectral = 'G';
        result.massSolar = Random(random, 0.85, 1.10);
        result.temperature = Random(random, 5200, 6000);
    }
    else if (choice < 0.96)
    {
        spectral = 'F';
        result.massSolar = Random(random, 1.10, 1.50);
        result.temperature = Random(random, 6000, 7500);
    }
    else if (choice < 0.985)
    {
        spectral = 'A';
        result.massSolar = Random(random, 1.50, 2.50);
        result.temperature = Random(random, 7500, 10000);
    }
    else if (choice < 0.998)
    {
        spectral = 'B';
        result.massSolar = Random(random, 2.50, 12.0);
        result.temperature = Random(random, 10000, 30000);
    }
    else
    {
        spectral = 'O';
        result.massSolar = Random(random, 15, 35);
        result.temperature = Random(random, 30000, 45000);
    }
    result.radiusSolar = std::pow(result.massSolar, 0.8);
    result.luminositySolar = result.radiusSolar * result.radiusSolar * std::pow(result.temperature / 5772.0, 4);
    const double lifetime=10.0*result.massSolar/result.luminositySolar;
    result.ageGyr = oldPopulation?std::min(Random(random,8,13.5),lifetime*.90)
        :population==Universe::Population::SpiralArm?std::min(Random(random,.005,.15),lifetime*.8)
        :Random(random,.02,.90)*std::min(13.7,lifetime);
    const double lower=spectral=='M'?2700:spectral=='K'?3900:spectral=='G'?5200:spectral=='F'?6000:spectral=='A'?7500:spectral=='B'?10000:30000;
    const double upper=spectral=='M'?3900:spectral=='K'?5200:spectral=='G'?6000:spectral=='F'?7500:spectral=='A'?10000:spectral=='B'?30000:45000;
    const int subclass=std::clamp(static_cast<int>(10*(upper-result.temperature)/(upper-lower)),0,9);
    result.classification = std::string(1, spectral) + std::to_string(subclass) + " V main-sequence star";
    return result;
}

void StarSystem::Generate(int id, const std::string &name)
{
    coreId=-1;
    InvalidateCaches();
    solarSystem = false;
    asteroids.clear();
    SetHost(DescribeStar(id, name));
    std::mt19937_64 random(star.systemSeed ^ 0x4f6cdd1dULL);
    // System architecture is chosen once, then composition depends on the
    // frost line and migration. There is no mandatory rock/giant ordering.
    const int architecture=static_cast<int>(random()%5);
    const int count=architecture==0?1+random()%7:architecture==1?5+random()%5:
        architecture==2?2+random()%5:architecture==3?2+random()%6:1+random()%10;
    planets.clear();
    // Build in place. Reserve for all possible satellites so the host
    // references below remain valid as children are appended.
    constexpr int maxMoons=3;
    planets.reserve(count*(1+maxMoons));
    const double frostLine=2.7*std::sqrt(star.luminositySolar);
    const double plane=Random(random,-.5,.5),node=Random(random,0,glm::two_pi<double>());
    double axis = std::max(star.radiusSolar * Astronomy::solarRadiusAu * 12,
        std::sqrt(star.luminositySolar)*Random(random,architecture==2?.2:.035,architecture==2?1.8:.45));
    for (int index = 0; index < count; ++index)
    {
        auto& planet=planets.emplace_back();
        planet.name = name + " " + static_cast<char>('b' + index);
        const double composition=Random(random,0,1);
        const double giantChance=architecture==0?.025:architecture==2?.68:
            axis>frostLine?.48:.08;
        const double subNeptuneChance=architecture==0?.08:axis>frostLine?.35:.22;
        const int category=composition<giantChance?2:composition<giantChance+subNeptuneChance?1:0;
        planet.gas = category > 0;
        if (category == 0)
        {
            planet.radiusEarth = Random(random, 0.18, 1.95);
            planet.massEarth = std::pow(planet.radiusEarth,3.4)*Random(random,.65,1.35);
            planet.classification = planet.radiusEarth<.45?"Dwarf terrestrial planet":planet.radiusEarth > 1.3 ? "Super-Earth" : "Terrestrial planet";
        }
        else if (category == 1)
        {
            planet.radiusEarth = Random(random, 1.9, 4.8);
            planet.massEarth = std::pow(planet.radiusEarth,1.7)*Random(random,1.5,2.7);
            planet.classification = axis>frostLine?"Ice giant":"Sub-Neptune";
        }
        else
        {
            planet.massEarth=std::exp(Random(random,std::log(55.0),std::log(1500.0)));
            planet.radiusEarth=std::clamp(8+2*std::log10(planet.massEarth/55.0)+Random(random,-1,1),6.0,14.0);
            planet.classification=axis<frostLine*.2?"Hot gas giant":"Gas giant";
        }
        const double eccentricity=Random(random,.002,architecture==0?.045:architecture==3?.24:.12);
        if(index>0){
            const auto& previous=planets[index-1];
            const double hill=std::min(.80,4*std::cbrt((previous.massEarth+planet.massEarth)/(3*332946.0487*star.massSolar)));
            axis=std::max({axis,previous.orbit.semiMajorAxis*(1+previous.orbit.eccentricity)/(1-eccentricity)*1.15,
                previous.orbit.semiMajorAxis*(1+hill)/(1-hill)});
        }
        planet.orbit = {axis,eccentricity,plane+Random(random,-.035,.035),node,
                        Random(random,0,glm::two_pi<double>())};
        const double albedo = Random(random, 0.1, 0.65);
        planet.temperature = 278.5 * std::pow(star.luminositySolar * (1.0 - albedo), 0.25) / std::sqrt(axis);
        planet.daySeconds = Random(random, 7, 70) * 3600;
        if(axis<std::sqrt(star.luminositySolar)*.15)
            planet.daySeconds=glm::two_pi<double>()/std::sqrt(Astronomy::solarGravityAu*star.massSolar/(axis*axis*axis));
        planet.tilt = static_cast<float>(Random(random, -0.7, 0.7));
        planet.seed = static_cast<unsigned int>(random() & 0x00ffffffu);
        const float possibleSea = planet.temperature > 160 && planet.temperature < 420
                              ? static_cast<float>(Random(random, -0.18, 0.22))
                              : -1.0f;
        const double escapeKm=11.186*std::sqrt(planet.massEarth/planet.radiusEarth);
        const bool retainsAir=planet.gas || (escapeKm>4 && planet.temperature<850 && Random(random,0,1)>.18);
        const glm::vec3 minerals(Random(random,.12,.65),Random(random,.15,.65),Random(random,.12,.65));
        const double volatileInventory=PlanetVegetation::Unit(planet.seed+739);
        planet.atmosphere=retainsAir;
        planet.seaLevel=-1;
        if(planet.gas){
            planet.pressureBars=1;
            const float heat=glm::smoothstep(220.f,1250.f,static_cast<float>(planet.temperature));
            const glm::vec3 cold=category==1?glm::vec3(.39f,.61f,.65f):glm::vec3(.59f,.50f,.36f);
            const glm::vec3 hot=category==1?glm::vec3(.55f,.53f,.49f):glm::vec3(.70f,.44f,.28f);
            planet.color=glm::mix(glm::mix(cold,hot,heat),minerals,.15f+.22f*static_cast<float>(volatileInventory));
            planet.envelope=GiantAtmosphere::Procedural(planet.radiusEarth*6371,planet.massEarth,
                planet.temperature,planet.daySeconds,category==2,planet.color);
            planet.classification=category==1?(axis>frostLine?"Ice giant":"Sub-Neptune"):
                (planet.temperature>850?"Hot gas giant":"Gas giant");
        }else{
            if(retainsAir){
                planet.pressureBars=glm::clamp(.018*std::pow(260.0,volatileInventory)*std::pow(escapeKm/11.186,2),.008,14.);
                // A bounded greenhouse correction to the equilibrium temperature.
                planet.temperature+=std::min(100.,23.*std::log1p(planet.pressureBars));
            }
            const double boiling=1/(1/373.15-std::log(std::max(.00612,planet.pressureBars))/4890.);
            const bool hasOcean=possibleSea>-1 && volatileInventory>.22 && planet.pressureBars>=.00612 &&
                planet.temperature>=273.16 && planet.temperature<std::min(boiling,360.);
            if(hasOcean)planet.seaLevel=possibleSea;
            planet.palette=hasOcean?Planet::Palette::Climate:planet.temperature>1250?Planet::Palette::Lava:
                planet.temperature<238 && volatileInventory>.27?Planet::Palette::Ice:
                !retainsAir && planet.radiusEarth<.65?Planet::Palette::Lunar:Planet::Palette::DryRock;
            const auto rock=glm::mix(glm::vec3(.34f,.25f,.19f),glm::vec3(.46f,.42f,.38f),minerals.g);
            planet.color=glm::mix(rock,minerals,.28f);
            if(planet.palette==Planet::Palette::Ice)planet.color=glm::vec3(.62,.70,.76);
            if(planet.palette==Planet::Palette::Lava)planet.color=glm::vec3(.22,.17,.14);
        }
        planet.magneticField=planet.gas || (planet.radiusEarth>.5 && star.ageGyr<9 && std::abs(planet.daySeconds)<20*86400);
        if(planet.HasSurfaceLiquid() && planet.temperature>275 && planet.temperature<310 && planet.pressureBars>.15){
            const float biosphere=PlanetVegetation::Unit(planet.seed+991);
            if(biosphere<.58f)planet.life=Planet::Life::Multicellular;
            else if(biosphere<.82f)planet.life=Planet::Life::Microbial;
        }
        axis *= Random(random,architecture==0?1.3:1.5,architecture==3?3.0:2.4);
    }
    // Moons are generated after primary planets so parents precede children
    // in the existing position cache. Their orbits stay inside 22% of the
    // parent's pericentre Hill radius and outside a conservative Roche bound.
    for(int parent=0;parent<count;++parent){
        const auto& host=planets[parent];
        const int moons=host.gas?static_cast<int>(random()%(maxMoons+1)):(random()%7==0?1:0);
        const double outer=host.orbit.semiMajorAxis*(1-host.orbit.eccentricity)*
            std::cbrt(host.massEarth/(3*332946.0487*star.massSolar))*.22;
        double moonAxis=host.radiusEarth*Astronomy::earthRadiusAu*Random(random,3.2,4.5);
        for(int index=0;index<moons && moonAxis<outer;++index){
            auto& moon=planets.emplace_back();
            moon.name=host.name+" - moon "+std::to_string(index+1);moon.parent=parent;
            const double maximumMoonRadius=std::min(.72,host.radiusEarth*.27);
            moon.radiusEarth=Random(random,std::max(.01,maximumMoonRadius*.16),maximumMoonRadius);
            moon.massEarth=std::pow(moon.radiusEarth,3)*Random(random,.35,.8);
            moon.temperature=host.temperature;moon.classification=moon.temperature<180?"Icy moon":"Rocky moon";
            moon.orbit={moonAxis,Random(random,.001,.025),host.orbit.inclination+Random(random,-.08,.08),node,Random(random,0,glm::two_pi<double>())};
            moon.daySeconds=glm::two_pi<double>()/std::sqrt(Astronomy::solarGravityAu*host.massEarth/332946.0487/(moonAxis*moonAxis*moonAxis));
            moon.seed=static_cast<unsigned>(random()&0x00ffffff);moon.seaLevel=-1;moon.gas=false;
            moon.atmosphere=false;moon.tilt=static_cast<float>(Random(random,-.15,.15));
            moon.palette=moon.temperature<180?Planet::Palette::Ice:Planet::Palette::Lunar;
            moon.color=moon.temperature<180?glm::vec3(.55,.59,.63):glm::vec3(.34,.31,.28);
            moonAxis*=Random(random,1.8,2.6);
        }
    }
    selected = -1;
    landed = following = followingRotation = false;
    lastTime = 0;
    camera = glm::dvec3(0, 0, std::max(0.1, star.radiusSolar * Astronomy::solarRadiusAu * 8));
    speedAu = 0.1;
}

const GiantAtmosphere::Profile* StarSystem::GiantProfile(int planet) const {
    if(planet<0 || planet>=static_cast<int>(planets.size()) || !planets[planet].gas)return nullptr;
    if(solarSystem)return GiantAtmosphere::SolarProfile(true,planet);
    return &planets[planet].envelope;
}

void StarSystem::LoadCore(int id){
    const auto core=GalacticCores::Get(id);InvalidateCaches();coreId=id;solarSystem=false;
    planets.clear();asteroids.clear();selected=landedPlanet=-1;landed=following=followingRotation=false;
    SetHost({id,core.name,core.classification,core.massSolar,core.RadiusAu()/Astronomy::solarRadiusAu,0,0,0});
    camera=core.diskFrame*glm::dvec3(0,2.5,1.3)*core.DiskOuterRadiusAu();
    speedAu=core.RadiusAu()*.2;
}

glm::dvec3 StarSystem::Position(int planet, double seconds) const
{
    if (planet < 0)
        return glm::dvec3(0);
    if(cachedPositionTime!=seconds || cachedPositions.size()!=planets.size()) {
        cachedPositions.resize(planets.size());
        for(int index=0;index<static_cast<int>(planets.size());++index) {
            ++positionEvaluations;
            cachedPositions[index]=RelativePosition(index,seconds);
            if(planets[index].parent>=0)cachedPositions[index]+=cachedPositions[planets[index].parent];
        }
        cachedPositionTime=seconds;
    }
    return cachedPositions[planet];
}

void StarSystem::SetHost(Star updated) {
    if(updated==star)return;
    const bool massChanged=star.massSolar!=updated.massSolar;
    star=std::move(updated);
    ++hostRevision;
    orbitPathRanges.clear();
    pendingOrbitVertices.clear();
    if(massChanged)
        cachedPositionTime=cachedAsteroidTime=std::numeric_limits<double>::quiet_NaN();
}

void StarSystem::InvalidateCaches() {
    mammals.Reset();
    birds.Reset();
    fish.Reset();
    wildlifePlanet=-1;
    cachedPositionTime=cachedAsteroidTime=std::numeric_limits<double>::quiet_NaN();
    cachedPositions.clear();orbitPathRanges.clear();cachedAsteroids.clear();
    weatherSamples.clear();
    ejectionTimes.clear();
    observation.reset();
    waterSample={};
    detailRadius=0;
    beltDirty=true;
    pendingOrbitVertices.clear();
}

void StarSystem::ReleaseCamera(){
    landed=following=followingRotation=false;
    landedPlanet=-1;
    landingWaterDepth=0;
    landing={};
}

void StarSystem::PrepareArrival(double seconds){
    if(planets.empty())return;
    Position(0,seconds); // Solves the entire planet and satellite hierarchy.
    CacheAsteroids(seconds);
    PrepareOrbitPaths();
}

void StarSystem::AdoptArrival(StarSystem&& prepared){
    // Preserve renderer-owned buffers, maps, quality settings and counters.
    // Only the catalogue and the derived CPU caches travel between threads.
    InvalidateCaches();
    ReleaseCamera();
    SetHost(std::move(prepared.star));
    solarSystem=prepared.solarSystem;
    coreId=prepared.coreId;
    planets=std::move(prepared.planets);
    asteroids=std::move(prepared.asteroids);
    cachedPositions=std::move(prepared.cachedPositions);
    cachedPositionTime=prepared.cachedPositionTime;
    cachedAsteroids=std::move(prepared.cachedAsteroids);
    cachedAsteroidTime=prepared.cachedAsteroidTime;
    orbitPathRanges=std::move(prepared.orbitPathRanges);
    pendingOrbitVertices=std::move(prepared.pendingOrbitVertices);
    drawnAsteroidMarkers=0;
    selected=-1;
}

double StarSystem::DetailRadiusAu() const {
    if(IsCore())return GalacticCores::Get(coreId).RadiusAu()*10000;
    if(!detailRadius){
        detailRadius=20;
        for(const auto& planet:planets)
            detailRadius=std::max(detailRadius,planet.orbit.semiMajorAxis*(1+planet.orbit.eccentricity)*3);
    }
    return detailRadius;
}

double StarSystem::GravityFor(int planet) const
{
    // Fit the observed lunar sidereal period in the fixed-element orbit.
    // The Earth-only two-body rate slowly drifts out of sync with lunar spin.
    const auto& body=planets[planet];
    if(body.earthMoon){
        const double n=glm::two_pi<double>()/body.daySeconds,a=body.orbit.semiMajorAxis;
        return n*n*a*a*a;
    }
    return Astronomy::solarGravityAu * (planets[planet].parent < 0
                                            ? star.massSolar
                                            : planets[planets[planet].parent].massEarth * 5.97217e24 / 1.98847e30);
}

glm::dvec3 StarSystem::OrbitalVelocity(int planet,double seconds) const
{
    glm::dvec3 velocity{};
    for(int i=planet;i>=0;i=planets[i].parent)
        velocity+=OrbitalMechanics::StateAtTime(planets[i].orbit,GravityFor(i),seconds).velocity;
    return {velocity.x,velocity.z,-velocity.y};
}

glm::dvec3 StarSystem::RelativePosition(int planet, double seconds) const
{
    const auto p = OrbitalMechanics::PositionAtTimeDouble(planets[planet].orbit, GravityFor(planet), seconds);
    return {p.x, p.z, -p.y}; // Ecliptic north is the camera's +Y axis.
}

glm::mat4 StarSystem::Rotation(int planet, double seconds) const
{
    return glm::mat4(glm::mat3(RotationDouble(planet,seconds)));
}

glm::dmat3 StarSystem::RotationDouble(int planet,double seconds) const {
    if(planet>=0 && planets[planet].wormhole)return glm::dmat3(1); // Stationary axisymmetric throat, no material surface spin.
    if(solarSystem && planet==WormholePhysics::SaturnIndex)return SaturnRings::Orientation(seconds);
    if(planet>=0 && planets[planet].earthMoon){
        const auto& body=planets[planet];
        const auto& orbit=body.orbit;
        const glm::dvec3 north(0,1,0);
        auto frame=glm::rotate(glm::dmat4(1),orbit.ascendingNode,north);
        frame=glm::rotate(frame,orbit.inclination-body.tilt,glm::dvec3(1,0,0));
        // Zero longitude faces Earth at mean anomaly, allowing optical libration.
        double phase=orbit.initialMeanAnomaly+orbit.argumentOfPeriapsis+glm::pi<double>()
            +glm::two_pi<double>()*std::remainder(seconds/body.daySeconds,1.);
        return glm::dmat3(glm::rotate(frame,phase,north));
    }
    const double period=planet<0?25.38*Astronomy::secondsPerDay:planets[planet].daySeconds;
    const double tilt=planet<0?0:planets[planet].tilt;
    auto rotation=glm::rotate(glm::dmat4(1),tilt,glm::dvec3(1,0,0));
    return glm::dmat3(glm::rotate(rotation,std::remainder(seconds/period,1.0)*glm::two_pi<double>(),glm::dvec3(0,1,0)));
}

void StarSystem::TriggerStellarFlare(double seconds){
    stellarActivity.Trigger(seconds);
    // The manual eruption includes a plasma pulse. Keep a short history so
    // another flare doesn't cancel a pulse still travelling to an outer planet.
    if(ejectionTimes.size()==8)ejectionTimes.erase(ejectionTimes.begin());
    ejectionTimes.push_back(seconds);
    weatherSamples.clear();
}

const PlanetWeather::State& StarSystem::SampleWeather(int planet,double seconds) const {
    if(weatherSamples.size()!=planets.size())weatherSamples.resize(planets.size());
    auto& sample=weatherSamples[planet];
    const float wind=weatherEnabled?weatherWindScale:0,storm=weatherEnabled?weatherStormScale:0;
    if(sample.time==seconds && sample.wind==wind && sample.storm==storm)
        return sample.state;
    const auto& body=planets[planet];
    const PlanetWeather::Profile profile{body.seed,static_cast<float>(body.radiusEarth*6371000),body.seaLevel,
        static_cast<float>(body.temperature),solarSystem && planet==2?8.f:7.f+5*PlanetWeather::Unit(body.seed+17),false,
        body.atmosphere && body.HasSurfaceLiquid() && body.temperature>185 && body.temperature<335,
        body.metalCore,body.magneticField,body.atmosphere && !body.wormhole,false,body.earthPoles,!solarSystem,
        body.HasSurfaceLiquid()};
    sample.state=PlanetWeather::Make(profile,seconds,wind,storm,auroras);
    auto& dipole=sample.state.auroraAxis;
    if(auroras.Simulated(body.earthPoles) && !ejectionTimes.empty() && glm::length(glm::vec3(dipole))>.5f){
        // An illustrative expanding front at 800 km/s, with a fast arrival
        // and slower recovery. Giant emission is less wind-driven.
        const double travel=glm::length(Position(planet,seconds))*Astronomy::metresPerAu/800000.;
        for(double start:ejectionTimes){
            const double hours=(seconds-start-travel)/3600.;
            if(hours<=0 || hours>=24)continue;
            const double pulse=glm::smoothstep(0.,.5,hours)*(1.-glm::smoothstep(.5,24.,hours));
            dipole.w=glm::mix(dipole.w,1.f,float(pulse)*(body.gas?.25f:.95f));
        }
    }
    if(auroras.mode!=AuroraMode::Off && GiantAtmosphere::SolarProfile(solarSystem,planet)){
        // Approximate centred dipoles for Jupiter, Saturn, Uranus and Neptune.
        // Keep the spin axis and the magnetic axis separate on the ice giants.
        constexpr float tilt[]{9.4f,0.f,58.6f,46.9f};
        constexpr float longitude[]{200.1f,0.f,53.6f,288.f};
        const int index=planet-GiantAtmosphere::firstSolarGiant;
        dipole={PlanetWeather::Dipole(glm::radians(tilt[index]),glm::radians(longitude[index])),dipole.w};
    }
    if(weatherEnabled && planet==forecast.body)sample.state.forecast=forecast;
    if(weatherEnabled && profile.mappedEarth && observation){
        sample.state.observation=observation;
        sample.state.observationCenter=observationCenter;
    }
    sample.time=seconds;
    sample.wind=wind;
    sample.storm=storm;
    return sample.state;
}

PlanetAudio::Environment StarSystem::LocalAudio(double seconds,const glm::vec3& listenerRight,
        const glm::vec3& listenerVelocity) const {
    using PlanetAudio::Terrain;
    using Astronomy::metresPerAu;
    if(IsCore() || !InDetailRange())return {};
    const auto immersion=WaterAtCamera(seconds);
    for(int planet=0;planet<static_cast<int>(planets.size());++planet){
        const auto& body=planets[planet];
        if(body.wormhole || (!body.atmosphere && planet!=immersion.planet))continue;
        const auto offset=camera-Position(planet,seconds);
        const double distance=glm::length(offset);
        const double radius=body.radiusEarth*Astronomy::earthRadiusAu;
        const auto* giant=GiantProfile(planet);
        if(distance<=0 || (distance-(giant?giant->RadiusAu():radius))*metresPerAu>140000)continue;
        const auto radial=offset/distance;
        const auto rotation=RotationDouble(planet,seconds);
        const double altitude=(distance-radius)*metresPerAu;
        const float clearance=static_cast<float>(giant?1000*GiantAtmosphere::AltitudeKm(*giant,offset,rotation[1]):
            (distance-SurfaceRadius(planet,radial,seconds))*metresPerAu);
        const auto local=glm::transpose(rotation)*radial;
        Terrain terrain=Terrain::Temperate;
        if(body.gas)terrain=body.temperature<100?Terrain::IceGiant:Terrain::GasGiant;
        else if(solarSystem && planet==1)terrain=Terrain::DenseAir;
        else if(solarSystem && planet==3)terrain=Terrain::ThinAir;
        else if(body.temperature>375)terrain=Terrain::Desert;
        else if(body.temperature<245)terrain=Terrain::Ice;
        float nearWater=0;
        if(body.HasSurfaceLiquid() && clearance<850){
            if(WaterDepth(planet,glm::vec3(local),seconds)>.25)nearWater=1;
            else {
                const auto east=glm::normalize(glm::cross(std::abs(local.y)<.96?glm::dvec3(0,1,0):glm::dvec3(1,0,0),local));
                const auto north=glm::cross(local,east);
                const double offsetRadius=1050.0/(radius*metresPerAu);
                for(const auto& direction:{east,-east,north,-north}){
                    const auto adjacent=glm::normalize(local+direction*offsetRadius);
                    if(WaterDepth(planet,glm::vec3(adjacent),seconds)>.25){nearWater=.37f;break;}
                }
            }
        }
        const float daylight=glm::smoothstep(-.15f,.23f,
            static_cast<float>(glm::dot(radial,glm::normalize(-Position(planet,seconds)))));
        const float depth=planet==immersion.planet?static_cast<float>(immersion.depthMetres):0.f;
        auto sound=PlanetAudio::Sample(terrain,SampleWeather(planet,seconds),rotation,radial,
            static_cast<float>(altitude),clearance,depth,nearWater,daylight,listenerRight,seconds,listenerVelocity);
        if(!body.atmosphere){
            sound.air=sound.wind=sound.rain=sound.snow=0;
            sound.thunderTime=-1;
        }
        if(body.HasMulticellularLife() && depth<=0 && nearWater<.99f){
            const float polarFade=1.f-glm::smoothstep(.66f,.86f,static_cast<float>(std::abs(local.y)));
            sound.wildlife=polarFade*(1.f-sound.snow)*(1.f-glm::smoothstep(14.f,240.f,clearance));
        }
        if(sound.air>0 || depth>0)return sound;
    }
    return {};
}

double StarSystem::SurfaceRadius(int planet, const glm::dvec3 &direction, double seconds, bool waves) const
{
    const auto &body = planets[planet];
    const auto local=glm::vec3(glm::normalize(glm::transpose(RotationDouble(planet,seconds))*direction));
    const double radius = body.radiusEarth * Astronomy::earthRadiusAu;
    if(const auto* giant=GiantProfile(planet))
        return giant->RadiusAu()/glm::length(GiantAtmosphere::EllipsoidCoordinates(*giant,glm::dvec3(local),{0,1,0}));
    if (body.gas || body.wormhole)
        return radius;
    if(solarSystem && planet==3)
        return radius+PlanetTerrain::MarsElevationMetres(glm::dvec3(local))/Astronomy::metresPerAu;
    if(body.earthMoon)
        return radius+PlanetTerrain::MoonElevationMetres(local)/Astronomy::metresPerAu;
    const auto* weather=waves?&SampleWeather(planet,seconds):nullptr;
    return radius * (1.0+PlanetTerrain::SurfaceElevation(
                        local, body.seed, static_cast<float>(std::remainder(seconds, glm::two_pi<double>())),
                        body.seaLevel, 0.003f, waves?static_cast<float>(2.0 / (body.radiusEarth * 6371000.0)):0.f,
                        false,weather,body.earthPoles,body.earthPoles?PlanetTerrain::ArcticWinter(seconds):0,!solarSystem));
}

double StarSystem::WaterDepth(int planet,const glm::vec3& localDirection,double seconds) const
{
    const auto& body=planets[planet];
    if(!body.HasSurfaceLiquid())return 0;
    return PlanetTerrain::WaterDepthMetres(localDirection,body.seed,body.seaLevel,
        body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu,
        body.earthPoles,body.earthPoles?PlanetTerrain::ArcticWinter(seconds):0,!solarSystem);
}

StarSystem::Immersion StarSystem::WaterAtCamera(double seconds) const
{
    if(!InDetailRange())return {};
    // Audio, overlays and both renderers query this several times per frame.
    // Free camera movement and wave settings can change even at frozen time.
    const int landingBody=LandingBody();
    const float wind=weatherEnabled?weatherWindScale:0,storm=weatherEnabled?weatherStormScale:0;
    if(waterSample.time==seconds && waterSample.camera==camera && waterSample.landing==landingBody &&
       waterSample.wind==wind && waterSample.storm==storm)return waterSample.immersion;
    const auto immersionAt=[&](int planet) -> Immersion {
        const auto& body=planets[planet];
        if(!body.HasSurfaceLiquid())return {};
        const auto offset=camera-Position(planet,seconds);
        const double distance=glm::length(offset);
        const double radius=body.radiusEarth*Astronomy::earthRadiusAu;
        // Mapped lakes may lie above mean sea level. For generated worlds,
        // only wave crests extend above the planet's sea-level radius.
        const double highWater=body.earthPoles?radius+9000.0/Astronomy::metresPerAu:
            radius*(1.0+.003*body.seaLevel)+25.0/Astronomy::metresPerAu;
        if(distance<=0 || distance>highWater)return {};
        const auto radial=offset/distance;
        const auto local=glm::vec3(glm::transpose(RotationDouble(planet,seconds))*radial);
        if(WaterDepth(planet,local,seconds)<=.4)return {};
        const double depth=(SurfaceRadius(planet,radial,seconds)-distance)*Astronomy::metresPerAu;
        return depth>0?Immersion{planet,depth}:Immersion{};
    };
    Immersion water;
    const int end=landingBody>=0?landingBody+1:static_cast<int>(planets.size());
    for(int planet=std::max(0,landingBody);planet<end;++planet){
        water=immersionAt(planet);
        if(water.planet>=0)break;
    }
    waterSample={seconds,camera,landingBody,wind,storm,water};
    return water;
}

double StarSystem::DepthBelowWater() const {
    return WaterAtCamera(lastTime).depthMetres;
}

glm::dvec3 StarSystem::WaterSurfaceNormal() const {
    const auto immersion=WaterAtCamera(lastTime);
    return immersion.planet>=0?glm::normalize(camera-Position(immersion.planet,lastTime)):glm::dvec3(0);
}

bool StarSystem::CanExcavate(int planet,glm::dvec3 direction) const{
    if(planet<0 || planet>=int(planets.size()))return false;
    const auto& body=planets[planet];
    if(body.gas || body.wormhole)return false;
    if(!solarSystem || planet!=2)return WaterDepth(planet,glm::vec3(direction),lastTime)<=.1;
    if(!PlanetTerrain::HasEarthMap())return false;
    const double datum=planets[2].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    if(UrbanArea(direction*datum,datum) || Racing::Nearby(direction,800))return false;
    const auto map=PlanetTerrain::EarthGeography(glm::vec3(direction));
    return std::max(map.y,map.z)<.25f;
}

PlanetAudio::Footing StarSystem::SoundUnderfoot()const{
    using PlanetAudio::Footing;
    if(LandingBody()<0)return Footing::Stone;
    const auto& body=planets[landedPlanet];
    const double radius=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    const auto& n=landing.direction;
    if(body.earthPoles){
        if(UrbanArea(n*radius,radius))return Footing::Stone;
        if(const auto* track=Racing::Nearby(n);track && track->Edge(n)<0)return Footing::Stone;
        if(n.y>.90 || n.y<-.84)return Footing::Ice;
    }
    if(landingWaterDepth>.01)return Footing::Water;
    if(body.palette==Planet::Palette::Ice)return Footing::Ice;
    if(body.palette==Planet::Palette::Basalt || body.palette==Planet::Palette::Lava)return Footing::Stone;
    if(body.HasMulticellularLife()){
        const auto habitat=PlanetVegetation::Sample({body.seed,radius,body.temperature,body.seaLevel,true,body.earthPoles},n);
        if(habitat.suitable)return Footing::Grass;
        if(habitat.moisture<.3f)return Footing::Sand;
        return Footing::Stone;
    }
    if(body.palette==Planet::Palette::DryRock && body.atmosphere)return Footing::Sand;
    return Footing::Gravel;
}

void StarSystem::PrepareFooting(){
    if(solarSystem && landedPlanet==3)
        marsRocks.PrepareContacts(landing.direction,planets[3].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu);
}

const MarsRocks* StarSystem::PrepareWheelRocks(int body,MarsRocks::Patch& patch,
                                              glm::dvec3 start,glm::dvec3 motion)const{
    if(!solarSystem || body!=3 || planets.size()<=3)return nullptr;
    marsRocks.PreparePatch(patch,start,motion,planets[3].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu);
    return &marsRocks;
}

std::optional<glm::dvec3> StarSystem::CompanionTarget(int body,glm::dvec3 from,bool hunt,double range)const{
    if(body!=wildlifePlanet || body<0 || body>=int(planets.size()) || !planets[body].HasMulticellularLife())
        return std::nullopt;
    return mammals.CompanionTarget(from,hunt,range);
}

bool StarSystem::CompanionFeed(int body,glm::dvec3 from,bool hunt){
    return body==wildlifePlanet && body>=0 && body<int(planets.size()) && planets[body].HasMulticellularLife() &&
        mammals.CompanionFeed(from,hunt);
}

void StarSystem::GatherSuitContacts(int planet,SurfaceCollision& contacts,bool swimming,bool includeAnimals,
                                    MarsRocks::Patch* wheelPatch){
    if(planet<0 || planet>=int(planets.size()))return;
    const auto& body=planets[planet];
    const double radius=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    const bool urban=body.earthPoles && UrbanArea(contacts.centre,radius);
    if(solarSystem && planet==3){
        if(wheelPatch)marsRocks.PreparePatch(*wheelPatch,contacts.centre,contacts.step,radius);
        else marsRocks.PrepareContacts(contacts.up,radius);
        marsRocks.SuitContacts(contacts,wheelPatch);
    }
    if(vegetationEnabled && body.HasMulticellularLife() && !swimming && !urban)
        vegetation.TrunkContacts(contacts,body.seed,radius,EarthExcavation::Local({SystemId(),planet}));
    if(solarSystem && body.earthPoles){
        newYork.PrepareContacts(contacts.up,radius);
        sanFrancisco.PrepareContacts(contacts.up,radius);
        earthWonders.PrepareContacts(contacts.up,radius);
        newYork.WallContacts(contacts,radius);
        sanFrancisco.WallContacts(contacts,radius);
        earthWonders.WallContacts(contacts,radius,swimming);
    }
    if(planet==wildlifePlanet){
        if(includeAnimals){
            mammals.SuitContacts(contacts);
            if(birdsEnabled)birds.SuitContacts(contacts);
            if(fishEnabled)fish.SuitContacts(contacts);
        }
        oceanPlants.SuitContacts(contacts);
    }
}

bool StarSystem::UrbanArea(glm::dvec3 location,double radius) const {
    if(cityReliefTexture && glm::length(location-NewYorkCity::Frame()[1]*radius)<14500)return true;
    if(!sfReliefTexture)return false;
    const auto local=glm::transpose(NewYorkCity::Frame(NewYorkCity::City::SanFrancisco))*location;
    return std::abs(local.y-radius)<14500 && local.x>-8400 && local.x<5700 && local.z>-6750 && local.z<7600;
}

bool StarSystem::ConstrainShip(int planet,BodyPhysics::Body& hull,const glm::dmat3& axes,glm::dvec3 start) const {
    const auto& body=planets[planet];
    const bool earth=solarSystem && body.earthPoles;
    const bool woods=vegetationEnabled && body.HasMulticellularLife();
    if(!earth && !woods)return false;
    const double radius=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    const double altitude=glm::length(start)-radius;
    if(altitude>std::max(10000.,radius*.003+100.))return false;
    const bool city=earth && UrbanArea(start,radius);
    const auto up=glm::normalize(start);
    const auto displacement=hull.position-start;
    const auto travel=displacement-up*glm::dot(displacement,up);
    if(glm::dot(travel,travel)<1e-12)return false;
    // A swept disc spans the Explorer's wings and nose. The flight integrator
    // handles the vertical terrain contact separately.
    constexpr double extent=6.6;
    SurfaceCollision contacts(start,travel,extent);
    if(woods && !city)vegetation.TrunkContacts(contacts,body.seed,radius,EarthExcavation::Local({SystemId(),planet}));
    if(earth){
        newYork.WallContacts(contacts,radius);
        sanFrancisco.WallContacts(contacts,radius);
        earthWonders.WallContacts(contacts,radius,false);
    }
    const auto corrected=contacts.SlideMetres();
    const auto push=corrected-travel;
    if(glm::dot(push,push)<1e-12)return false;
    hull.position+=push;
    const auto normal=glm::normalize(push);
    const auto local=glm::transpose(axes)*normal;
    const auto point=hull.position-axes*(local*glm::dvec3(extent,1.4,extent));
    BodyPhysics::Body obstacle;
    BodyPhysics::Resolve(hull,obstacle,point,normal,0.,.04,.28);
    return true;
}

float StarSystem::TerrainFloor(int planet,glm::dvec3 direction) const {
    const auto& body=planets[planet];
    const double radius=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
    if(solarSystem && planet==3)return marsRocks.ContactHeight(direction,radius);
    if(body.earthMoon)return PlanetTerrain::MoonElevationMetres(direction);
    float elevation=PlanetTerrain::SurfaceElevation(glm::vec3(direction),body.seed,0,body.seaLevel,.003f,0,
        false,nullptr,body.earthPoles,0,!solarSystem);
    return float(radius*elevation-WaterDepth(planet,glm::vec3(direction),lastTime));
}

void StarSystem::UpdateLandingRadius(double seconds,double descentMetres)
{
    const auto& body=planets[landedPlanet];
    const glm::vec3 direction(landing.direction);
    const float elevation=PlanetTerrain::SurfaceElevation(direction,body.seed,0,body.seaLevel,.003f,0,
        false,nullptr,body.earthPoles,0,!solarSystem);
    landingWaterDepth=WaterDepth(landedPlanet,direction,seconds);
    const double radius=body.radiusEarth*Astronomy::earthRadiusAu;
    const double ground=body.earthMoon?radius+PlanetTerrain::MoonElevationMetres(landing.direction)/Astronomy::metresPerAu
        :solarSystem && landedPlanet==3
        ?radius+PlanetTerrain::MarsElevationMetres(landing.direction)/Astronomy::metresPerAu
        :radius*(1.0+elevation);
    landing.SetSurfaceRadius(ground,landingWaterDepth,descentMetres);
}

void StarSystem::Update(double seconds, glm::vec3 &front, glm::vec3 &up)
{
    if (landed)
    {
        landing.CaptureLook(RotationDouble(landedPlanet,lastTime),front);
        if(planets[landedPlanet].earthPoles && landing.DepthBelowWater()>0 && seconds!=lastTime)
            UpdateLandingRadius(seconds);
        landing.Place(RotationDouble(landedPlanet,seconds),Position(landedPlanet,seconds),camera,front,up);
    }
    else if (following)
    {
        const auto position = Position(selected, seconds);
        if (followingRotation) {
            const auto rotation=RotationDouble(selected,seconds);
            CameraMotion::Carry(camera,front,up,lastFollowPosition,position,rotation*glm::transpose(lastFollowRotation));
            lastFollowRotation=rotation;
        } else camera += position - lastFollowPosition;
        lastFollowPosition = position;
    }
    lastTime = seconds;
}

void StarSystem::Move(GLFWwindow *window, float realSeconds, glm::vec3 &front, glm::vec3 &up, int lift,
                      const Keybinds* bindings)
{
    const auto read=[&](int key){return bindings?bindings->Get(window,key):glfwGetKey(window,key);};
    double distance = speedAu * realSeconds;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
        distance *= 5;
    const auto right = glm::normalize(glm::cross(front, up));
    glm::dvec3 movement(0);
    if (read(GLFW_KEY_W) == GLFW_PRESS)
        movement += glm::dvec3(front);
    if (read(GLFW_KEY_S) == GLFW_PRESS)
        movement -= glm::dvec3(front);
    if (read(GLFW_KEY_D) == GLFW_PRESS)
        movement += glm::dvec3(right);
    if (read(GLFW_KEY_A) == GLFW_PRESS)
        movement -= glm::dvec3(right);
    if(landed)
    {
        const bool modifiers=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_SHIFT)==GLFW_PRESS
            || glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS;
        const double down=!modifiers?
            ((read(GLFW_KEY_F)==GLFW_PRESS)-(read(GLFW_KEY_R)==GLFW_PRESS)):0;
        const glm::dvec3 radial(up);
        movement-=radial*glm::dot(radial,movement);
        const double inputLength=std::hypot(glm::length(movement),down);
        const double swimLimit=FlightUnits::swimSpeedAu*realSeconds;
        if(distance*inputLength>swimLimit && DepthBelowWater()>0)distance=swimLimit/inputLength;
        MoveOnSurface(distance*movement,distance*down*Astronomy::metresPerAu,front,up);
        return;
    }
    const bool shift=glfwGetKey(window,GLFW_KEY_LEFT_SHIFT)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_SHIFT)==GLFW_PRESS
        || glfwGetKey(window,GLFW_KEY_LEFT_CONTROL)==GLFW_PRESS || glfwGetKey(window,GLFW_KEY_RIGHT_CONTROL)==GLFW_PRESS;
    if(!shift)lift+=(read(GLFW_KEY_R)==GLFW_PRESS)-(read(GLFW_KEY_F)==GLFW_PRESS);
    movement+=glm::dvec3(up)*double(glm::clamp(lift,-1,1));
    auto displacement=distance*movement;
    const double freeDistance=glm::length(displacement);
    const double swimLimit=FlightUnits::swimSpeedAu*realSeconds;
    if(freeDistance>swimLimit && DepthBelowWater()>0)displacement*=swimLimit/freeDistance;
    if(displacement!=glm::dvec3(0)){
        for(int planet=0;planet<static_cast<int>(planets.size());++planet){
            if(const auto* giant=GiantProfile(planet))
                displacement=GiantAtmosphere::LimitFlight(*giant,camera-Position(planet,lastTime),displacement,
                    RotationDouble(planet,lastTime)[1],realSeconds);
        }
    }
    camera += displacement;
    const double hostRadius=star.radiusSolar*Astronomy::solarRadiusAu;
    if (!IsCore() && glm::length(camera)<hostRadius+Astronomy::observerClearanceAu)
        camera=(glm::length(camera)>0?glm::normalize(camera):glm::dvec3(0,0,1))
            *(hostRadius+Astronomy::observerClearanceAu);
    if(InDetailRange())
    {
        for (int planet = 0; planet < static_cast<int>(planets.size()); ++planet)
        {
            // Giant planets have permeable pressure reference levels.
            if(planets[planet].wormhole || planets[planet].gas)continue;
            const auto delta = camera - Position(planet, lastTime);
            const double radius = planets[planet].radiusEarth * Astronomy::earthRadiusAu;
            const double distanceToCentre = glm::length(delta);
            if (distanceToCentre < radius * 1.01)
            {
                const auto radial = distanceToCentre > 0 ? delta / distanceToCentre : glm::dvec3(0, 0, 1);
                const double surface = SurfaceRadius(planet,radial,lastTime);
                double ground=surface+Astronomy::observerClearanceAu;
                if(distanceToCentre>=ground)continue;
                const auto local=glm::vec3(glm::transpose(RotationDouble(planet,lastTime))*radial);
                const double waterDepth=WaterDepth(planet,local,lastTime);
                if(waterDepth>.4){
                    // The waves move the air–water interface, while the bed stays fixed.
                    ground=SurfaceRadius(planet,radial,lastTime,false)+(.35-waterDepth)/Astronomy::metresPerAu;
                }
                if(distanceToCentre<ground)camera=Position(planet,lastTime)+radial*ground;
            }
        }
    }
}

void StarSystem::MoveOnSurface(const glm::dvec3& displacementAu,double descentMetres,glm::vec3& front,glm::vec3& up)
{
    if(!landed || (displacementAu==glm::dvec3(0) && (descentMetres==0 || !CanDive())))return;
    const auto rotation=RotationDouble(landedPlanet,lastTime);
    landing.CaptureLook(rotation,front);
    if(displacementAu!=glm::dvec3(0))landing.Walk(rotation,displacementAu);
    UpdateLandingRadius(lastTime,descentMetres);
    landing.Place(rotation,Position(landedPlanet,lastTime),camera,front,up);
}

void StarSystem::GoToSelected(double seconds, glm::vec3 &front, glm::vec3 &up)
{
    if(!HasSelection())return;
    if(IsCore()){Overview(front,up);return;}
    landed = following = followingRotation = false;
    const auto target = Position(selected, seconds);
    const double radius = selected < 0 ? star.radiusSolar * Astronomy::solarRadiusAu
                                       : planets[selected].radiusEarth * Astronomy::earthRadiusAu;
    auto offset = camera - target;
    if (glm::length(offset) < radius)
        offset = glm::dvec3(0, 0, 1);
    const double framing=selected>=0 && planets[selected].wormhole?12.0:5.0;
    camera = target + glm::normalize(offset) * radius * framing;
    front = glm::normalize(glm::vec3(target - camera));
    up = glm::vec3(0, 1, 0);
    speedAu = radius * 0.5;
    lastTime = seconds;
}

void StarSystem::Overview(glm::vec3 &front, glm::vec3 &up)
{
    if(IsCore()){
        const auto core=GalacticCores::Get(coreId);
        const double height=core.hotFlow?1.2:core.quasar?1.0:.85;
        camera=core.diskFrame*glm::dvec3(0,2.5,height)*core.DiskOuterRadiusAu();
        front=glm::normalize(glm::vec3(-camera));up=glm::vec3(core.diskFrame[2]);
        if(core.hotFlow)CameraMotion::Roll(front,up,glm::radians(-24.f));
        if(core.quasar)CameraMotion::Roll(front,up,glm::radians(16.f));
        return;
    }
    landed = following = followingRotation = false;
    double outer = 0;
    for (const auto &body : planets)
        if (body.parent < 0){
            outer = std::max(outer, body.orbit.semiMajorAxis * (1 + body.orbit.eccentricity));
            // Frame the major planets in the Solar System overview.
            if(solarSystem && body.name=="Neptune")break;
        }
    camera = glm::dvec3(0, outer * 1.4, outer * 2.0);
    front = glm::normalize(glm::vec3(-camera));
    up = glm::vec3(0, 1, 0);
    speedAu = outer * 0.3;
}

void StarSystem::ToggleLanding(double seconds, glm::vec3 &front, glm::vec3 &up)
{
    if (landed)
    {
        camera+=glm::dvec3(up)*(1000.0+DepthBelowWater())/Astronomy::metresPerAu;
        landed = false;
        return;
    }
    if (selected < 0 || planets[selected].gas || planets[selected].wormhole)
        return;
    landedPlanet = selected;
    landed = true;
    following = followingRotation = false;
    const auto centre=Position(landedPlanet,seconds);
    const auto rotation=RotationDouble(landedPlanet,seconds);
    landing.Set(rotation,camera-centre,front);
    UpdateLandingRadius(seconds);
    up=glm::vec3(rotation*landing.direction);
    auto horizon = glm::vec3(-centre);
    horizon -= up * glm::dot(horizon, up);
    if (glm::length(horizon) < .000001f)
        horizon = glm::cross(up, std::abs(up.y) < .9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0));
    front = glm::normalize(horizon);
    landing.CaptureLook(rotation,front);
    landing.Place(rotation,centre,camera,front,up);
    speedAu = 2.0 / Astronomy::metresPerAu;
    lastTime = seconds;
}

void StarSystem::ToggleFollow(double seconds)
{
    if(!HasSelection())return;
    following = !following;
    followingRotation=false;
    landed = false;
    lastFollowPosition = Position(selected, seconds);
}

bool StarSystem::FollowArrival(int planet,double seconds){
    // An empty click or a different selection during flight cancels tracking.
    // Underwater destinations already use the surface anchor.
    if(landed || planet<0 || planet!=selected || planet>=int(planets.size()) ||
       planets[planet].gas || planets[planet].wormhole)return false;
    if(!following || !followingRotation)ToggleRotationFollow(seconds);
    return true;
}

void StarSystem::ToggleRotationFollow(double seconds) {
    if(!HasSelection())return;
    followingRotation=!(following && followingRotation);
    following=followingRotation;
    landed=false;
    lastFollowPosition=Position(selected,seconds);
    lastFollowRotation=RotationDouble(selected,seconds);
    lastTime=seconds;
}

bool StarSystem::Pick(const glm::vec3 &direction, double seconds, double tolerance)
{
    double best = 1;
    int picked=NoSelection;
    for (int body = -1; body < static_cast<int>(planets.size()); ++body)
    {
        const auto offset = Position(body, seconds) - camera;
        const double radius = body < 0 ? star.radiusSolar * Astronomy::solarRadiusAu
                                       : planets[body].radiusEarth * Astronomy::earthRadiusAu;
        const double distance = glm::length(offset);
        const double along = glm::dot(offset, glm::dvec3(direction));
        if (along <= 0 || distance == 0)
            continue;
        const double score =
            glm::length(offset - along * glm::dvec3(direction)) / distance / std::max(tolerance, radius / distance);
        if (score < best)
        {
            best = score;
            picked=body;
        }
    }
    if(picked==NoSelection)return false;
    if(selected!=picked){following=false;followingRotation=false;}
    selected=picked;
    return true;
}

double StarSystem::ObserverClockRate(double seconds) const {
    if(IsCore())return std::sqrt(std::max(0.0,1-GalacticCores::Get(coreId).RadiusAu()/std::max(glm::length(camera),1e-15)));
    if(!InDetailRange())return 1;
    const double c2=Astronomy::lightSpeedAu*Astronomy::lightSpeedAu;
    double potential=star.massSolar*Astronomy::solarGravityAu/std::max(glm::length(camera),star.radiusSolar*Astronomy::solarRadiusAu);
    for(int i=0;i<static_cast<int>(planets.size());++i){
        const auto& body=planets[i];
        const double distance=std::max(glm::length(camera-Position(i,seconds)),body.radiusEarth*Astronomy::earthRadiusAu);
        potential+=Astronomy::solarGravityAu*(body.massEarth/332946.0487)/distance;
    }
    glm::dvec3 velocity(0);
    const int carried=landed?landedPlanet:following?selected:-1;
    if(carried>=0){
        for(int body=carried;body>=0;body=planets[body].parent){
            const auto v=glm::dvec3(OrbitalMechanics::VelocityAtTime(planets[body].orbit,GravityFor(body),seconds));
            velocity+=glm::dvec3(v.x,v.z,-v.y);
        }
        if((landed || followingRotation) && !planets[carried].wormhole){
            const auto axis=RotationDouble(carried,seconds)*glm::dvec3(0,1,0);
            velocity+=glm::cross(axis,camera-Position(carried,seconds))*(glm::two_pi<double>()/planets[carried].daySeconds);
        }
    }
    return std::sqrt(std::max(0.0,1-2*potential/c2))*std::sqrt(std::max(0.0,1-glm::dot(velocity,velocity)/c2));
}

float StarSystem::AtmosphereMeteringWeight(double seconds) const
{
    constexpr int earth = 2;
    if (!solarSystem || planets.size() <= earth || !InDetailRange() || DepthBelowWater() > 0) return 0;
    const double radius = planets[earth].radiusEarth * Astronomy::earthRadiusAu;
    const double altitude = (glm::length(camera - Position(earth, seconds)) - radius) * Astronomy::metresPerAu;
    return static_cast<float>(1.0 - glm::smoothstep(85000.0, .025 * radius * Astronomy::metresPerAu, altitude));
}

std::string StarSystem::LocalCalendar(double seconds) const
{
    int planet = landed ? landedPlanet : selected;
    double nearest = std::numeric_limits<double>::infinity();
    if (!landed && InDetailRange()) {
        // In orbit, use the world under the camera before consulting the
        // catalogue selection. Distant selections use the prime meridian.
        for (int i = 0; i < static_cast<int>(planets.size()); ++i) {
            const auto& body = planets[i];
            if (body.wormhole) continue;
            const double radius = body.radiusEarth * Astronomy::earthRadiusAu;
            const double distance = glm::length(camera - Position(i, seconds));
            if (distance <= 3.0 * radius && distance - radius < nearest) {
                nearest = distance - radius;
                planet = i;
            }
        }
    }
    if (planet < 0 || !std::isfinite(seconds)) return {};
    const auto& body = planets[planet];
    if (body.gas || body.wormhole || !body.atmosphere || body.parent >= 0 ||
        body.palette != Planet::Palette::Climate || body.daySeconds <= 0) return {};

    const double day = Astronomy::secondsPerDay;
    const double solarRate = body.earthPoles ? 1.0 : day *
        (1.0 / body.daySeconds - OrbitalMechanics::MeanMotion(GravityFor(planet), body.orbit.semiMajorAxis) /
            glm::two_pi<double>());
    // Similar worlds have a regular day between 12 and 48 Earth hours.
    if (solarRate < .5 || solarRate > 2.0) return {};
    double longitude = 0;
    if (landed || std::isfinite(nearest)) {
        const auto radial = glm::transpose(RotationDouble(planet, seconds)) * (camera - Position(planet, seconds));
        if (std::hypot(radial.x, radial.z) > glm::length(radial) * 1e-8)
            longitude = std::atan2(-radial.z, radial.x);
    }

    using namespace std::chrono;
    // The simulation's J2000 epoch is Greenwich noon. Use longitude for a
    // mean solar offset and advance the same civil calendar in local days.
    constexpr auto epoch = sys_days{2000y / January / 1} + hours{12};
    const auto timestamp = epoch + std::chrono::seconds{
        static_cast<std::int64_t>(std::floor(seconds * solarRate + std::round(longitude * day / glm::two_pi<double>())))};
    const auto midnight = floor<days>(timestamp);
    const hh_mm_ss clock{timestamp - midnight};
    // Gregorian dates repeat every 400 years, beyond chrono::year's range.
    constexpr int daysPerCycle = 146097;
    const auto cycles = midnight.time_since_epoch().count() / daysPerCycle;
    const year_month_day date{midnight - days{cycles * daysPerCycle}};
    std::ostringstream label;
    label << std::setfill('0') << std::setw(4) << (int(date.year()) + cycles * 400)
        << '/' << std::setw(2) << unsigned(date.month()) << '/' << std::setw(2) << unsigned(date.day())
        << ' ' << std::setw(2) << clock.hours().count() << ':' << std::setw(2) << clock.minutes().count()
        << ':' << std::setw(2) << clock.seconds().count();
    return label.str();
}

std::string StarSystem::Information(double seconds) const
{
    if(IsCore())return GalacticCores::Information(coreId);
    std::ostringstream text;
    text<<std::setprecision(12)<<"Camera clock / distant clock: "<<ObserverClockRate(seconds)<<"\n";
    text << star.name << "\n"
         << star.classification << "\n\n"
         << std::fixed << std::setprecision(3) << "Age  " << star.ageGyr << " billion years\n"
         << "Mass  " << star.massSolar << " solar\nRadius  " << star.radiusSolar << " solar\n"
         << std::setprecision(0) << "Temperature  " << star.temperature << " K\n"
         << "Objects  " << planets.size() << "\n";
    if (selected >= 0)
    {
        const auto &body = planets[selected];
        if(body.wormhole){
            text<<"\n"<<body.name<<"\n"<<body.classification
                <<"\nParent  Saturn\nThroat radius  "<<WormholePhysics::ThroatRadiusKm<<" km"
                <<"\nSpin a/M  "<<WormholePhysics::Spin<<"\nDeformation  "<<WormholePhysics::Deformation
                <<"\nSaturn orbit  "<<WormholePhysics::OrbitRadiusKm<<" km"
                <<"\nPeriod  "<<glm::two_pi<double>()/OrbitalMechanics::MeanMotion(GravityFor(selected),body.orbit.semiMajorAxis)/86400<<" days"
                <<"\n\nFictional orbit; theoretical geometry\nConnected to Gargantua Wormhole\nFly through the throat to cross\nNo solid surface or event horizon\n";
            text<<(following?"\nFollowing orbit":"\nFree camera");
            return text.str();
        }
        text << "\n"
             << body.name << "\n"
             << body.classification << "\n"
             << std::setprecision(2) << "Radius  " << body.radiusEarth << " Earth\n"
             << "Mass  " << body.massEarth << " Earth\n"
             << std::setprecision(3) << "Orbit  " << body.orbit.semiMajorAxis << " AU\n"
             << std::setprecision(1) << "Period  "
             << glm::two_pi<double>() / OrbitalMechanics::MeanMotion(GravityFor(selected), body.orbit.semiMajorAxis) /
                    86400
             << " days\n"
             << "Temperature  " << body.temperature << " K\n";
        if(body.gas)text<<"Radius measured at the 1 bar level\n";
        else if(body.pressureBars>0)text<<std::setprecision(3)<<"Surface pressure  "<<body.pressureBars<<" bar\n";
        if(body.HasMulticellularLife())text<<"Multicellular life\nLocal vegetation: forests and grassland\n";
        else if(body.life==Planet::Life::Microbial)text<<"Microbial life\n";
    }
    text         << (landed      ? "\nStanding on surface"
             : following ? (followingRotation?"\nFollowing translation and rotation":"\nFollowing position")
                         : "\nFree camera");
    if(CanDive()){
        if(DepthBelowWater()>0)text<<"\nUnderwater  "<<DepthBelowWater()<<" m";
        text<<"\nF dive   R rise";
    }
    if(landed)text<<"\nHigh-detail surface: 100 m around camera\nCoarser terrain beyond 100 m\n";
    return text.str();
}

bool StarSystem::Initialize()
{
    const std::string marsMaps=R"(
uniform bool marsMapped,lunarMapped;
uniform sampler2D marsReliefMap,rockyPlanetPhotoMap;
float marsHeightMetres(vec3 n){
    ivec2 size=textureSize(marsReliefMap,0);
    vec2 coordinate=earthMapUv(n)*vec2(size)-.5;
    vec2 encoded=samplePackedRelief(marsReliefMap,ivec2(floor(coordinate)),fract(coordinate),size).rg;
    float sampleValue=dot(encoded,vec2(65280.0,255.0));
    return lunarMapped?sampleValue*.5-10000.:sampleValue-32768.;
}
)";
    // The displaced crest and its whitewater share the same signed distance
    // (positive inland), wavelength and phase, even on oblique coasts.
    const std::string surfWaves=R"(
uniform vec3 surfPhase;
uniform bool earthShoreDetail;
uniform vec4 cliffShape,cliffBasis;
uniform vec4 circuitPad,circuitBasis;
uniform float circuitHeight;
void gradeCircuit(vec2 tangent,inout vec4 map,inout float sampled){
    if(!patchDrawing || circuitPad.z==0.0)return;
    vec2 d=abs(circuitPad.xy+circuitBasis.xy*tangent.x+circuitBasis.zw*tangent.y)-circuitPad.zw;
    float nativeWeight=smoothstep(0.0,420.0,max(d.x,d.y));
    sampled=mix(circuitHeight,sampled,nativeWeight);
    map.ba*=nativeWeight;
}
bool surveyedCoast(){return cliffShape.z>0.0 && cliffShape.z<50.0 && cityMapped && cityExtent.x< -120.0;}
// Same local section as CoastalRelief::Sample, with the anchor projected
// in double precision before sending metre offsets to the GPU.
vec2 coastalProfile(vec2 tangent,inout vec4 map,inout float sampled){
    if(!patchDrawing || cliffShape.z==0.0)return vec2(0);
    vec2 p=cliffShape.xy+cliffBasis.xy*tangent.x+cliffBasis.zw*tangent.y;
    if(surveyedCoast())return vec2(0,1.0-smoothstep(620.0,1200.0,length(p)));
    float x=p.x*(.8+.002*cliffShape.z);
    float d=p.y+32.0*sin(.012*x)+11.0*sin((.022+.00013*cliffShape.z)*x)+3.0*sin(.119*x);
    float weight=(1.0-smoothstep(1400.0,2650.0,abs(p.x)))*(1.0-smoothstep(550.0,1450.0,d))
        *(1.0-smoothstep(600.0,1750.0,-d));
    if(weight<=0.0)return vec2(0);
    float crown=cliffShape.z*(1.0+.19*sin(.009*x)+.08*sin(.027*x)+.11*sin(.015*d));
    float cut=2.5*sin(.104*x+.18*d)+1.4*sin(.25*x-.34*d);
    float offset=d+23.0+6.0*sin(.032*x);
    float joint=sin(.111*x+.013*d);
    float reef=6.0+5.0*sin(.057*x)+2.0*sin(.217*x+.17*d)
        -sqrt(offset*offset+1.0)-10.0*joint*joint;
    float shore=max(d,reef);
    float level=max(crown*smoothstep(0.0,cliffShape.w+cut,d),1.35*reef)-clamp(-shore*.43,0.0,70.0);
    float sea=clamp(.5-shore/(shore<0.0?175.0:20.0),0.0,1.0);
    sampled=mix(sampled,level,weight);
    map.ba=mix(map.ba,vec2(sea,0),weight);
    return vec2(shore,weight);
}
float surfAngle(float inland,float wind,vec3 metres){
    vec3 p=metres*(6.2831853/4096.0);
    float bend=.51*sin(dot(p,vec3(69,-43,81))+surfPhase.z)
              +.24*sin(dot(p,vec3(-152,173,55))-surfPhase.y);
    return 6.2831853*inland/mix(9.0,16.0,wind)-surfPhase.x+bend;
}
float surfEnvelope(float inland){
    return smoothstep(0.0,3.0,-inland)*(1.0-smoothstep(15.0,38.0,-inland));
}
)";
    const std::string vertex = std::string("#version 330 core\n#define RENDER_EARTH_CITY\n"
#ifdef RENDER_ENGINE_DX12
        "#define WRITE_RAY_LIQUID_MASK\n"
#endif
    ) + PlanetTerrain::ShaderFunctions() + marsMaps + surfWaves + R"(
layout(location=0) in vec3 position;
uniform mat4 model;
uniform mat4 viewProjection;
uniform int bodyKind;
uniform float phase;
uniform float bodyRadiusKm;
uniform bool seabedRendering;
out vec3 localPosition;
out vec3 relativePosition;
out vec3 patchDeltaMetres;
out vec2 patchTangentMetres;
out vec3 patchSurfaceNormal;
flat out int cavityIndex;
out vec4 patchCoast;
#ifdef WRITE_RAY_LIQUID_MASK
uniform bool rayCaptureLiquid;
out float rayLiquid;
#endif
float mappedPatchLevel(vec2 tangent,vec3 radial,out vec4 geography){
    bool useLocalCoordinates=preciseEarthPatch();
    vec2 offset=useLocalCoordinates?earthPatchMapOffset(tangent):vec2(0);
    geography=useLocalCoordinates?earthPatchGeography(offset):earthGeography(radial);
    float geology;
    float sampled=earthTerrainSample(radial,offset,useLocalCoordinates,geography,geology);
    vec4 city=cityRelief(radial,offset,useLocalCoordinates);
    sampled=cityElevation(sampled,city);
    geography=cityWaterMask(geography,city);
    coastalProfile(tangent,geography,sampled);
    gradeCircuit(tangent,geography,sampled);
    float level=terrainRelief*mappedLandHeight(geography,sampled);
    return seabedRendering?level-mappedWaterDepth(geography,sampled)/patchRadiusMetres:level;
}
vec4 mappedPatchPoint(vec2 tangent){
    vec4 geography;
    float elevation=mappedPatchLevel(tangent,surfacePatchDirection(tangent),geography);
    return vec4(surfacePatchDelta(tangent,elevation),geography.b);
}
void main() {
#ifdef WRITE_RAY_LIQUID_MASK
    rayLiquid=0.0;
#endif
    patchDeltaMetres=vec3(0);
    patchTangentMetres=vec2(0);
    patchSurfaceNormal=vec3(0);
    cavityIndex=-1;
    patchCoast=vec4(0);
    if(bodyKind==1 && patchDrawing){
        if(drawingInterior && gl_InstanceID<cavityCount){
            cavityIndex=gl_InstanceID;
            patchDeltaMetres=cavityVertex(cavityIndex,position,patchTangentMetres);
            localPosition=surfacePatchDirection(patchTangentMetres);
            relativePosition=surfacePatchRelative(patchDeltaMetres);
            gl_Position=viewProjection*vec4(relativePosition,1);
            return;
        }
        vec2 tangent=position.xy+patchGrid.xy;
        patchTangentMetres=tangent;
        localPosition=surfacePatchDirection(tangent);
        float elevation;
        if(earthMapped){
            vec4 geography;
            elevation=mappedPatchLevel(tangent,localPosition,geography);
            float eyeDistance=length(tangent-patchGrid.zw);
            float water=temperateWater(localPosition,smoothstep(.35,.65,max(geography.b,geography.a)));
            patchSurfaceNormal=localPosition;
            // Sample a fixed physical neighborhood so the terrain's slope
            // is independent of screen pixels. Open water uses wave normals.
            if(seabedRendering || water<.98){
                float spacing=clamp(eyeDistance*.006,cliffShape.z>0.0?2.0:8.0,128.0);
                vec2 dx=vec2(spacing,0),dy=vec2(0,spacing);
                vec4 east=mappedPatchPoint(tangent+dx)-mappedPatchPoint(tangent-dx);
                vec4 north=mappedPatchPoint(tangent+dy)-mappedPatchPoint(tangent-dy);
                patchSurfaceNormal=normalize(cross(east.xyz,north.xyz));
                patchCoast.xy=vec2(east.w,north.w)/(2.0*spacing);
            }
            patchCoast.z=.5-geography.b;
            // The city atlas has a binary shoreline at ~8 m spacing. Use a
            // short transect to extend surf across the neighbouring wet cells.
            // Measure from the site, so moving the camera offshore cannot
            // leave the survey's 1200 m material footprint without distances.
            if(surveyedCoast() && length(cliffShape.xy+cliffBasis.xy*tangent.x+cliffBasis.zw*tangent.y)<1600.0){
                vec2 inland=vec2(cliffBasis.y,cliffBasis.w);
                float side=geography.b>.5?-1.0:1.0;
                float span=abs(patchCoast.z)*8.0;
                for(int i=1;i<=5;++i){
                    vec2 point=tangent-inland*(side*float(i)*8.0);
                    float mask=cityRelief(localPosition,earthPatchMapOffset(point),true).b;
                    span+=8.0*(side<0.0?mask:1.0-mask);
                }
                patchCoast.w=side*span;
            }
#ifdef WRITE_RAY_LIQUID_MASK
            rayLiquid=water;
#endif
            if(!seabedRendering)
                elevation+=water*smoothstep(.5,.96,water)*waterWaveHeight*oceanWave(localPosition,phase);
            if(earthShoreDetail && !seabedRendering && geography.a<.08 && geography.b>.5 && geography.b<.61){
                float distance=patchCoast.z/max(length(patchCoast.xy),1e-6);
                float wind=smoothstep(0.0,20.0,weatherParameters.x);
                float crest=surfAngle(distance,wind,patchTextureOrigin+surfacePatchDelta(tangent,0.0));
                float heightMetres=mix(.11,.37,wind)*smoothstep(-.45,1.0,cos(crest))*surfEnvelope(distance)
                    *(1.0-smoothstep(35.0,95.0,eyeDistance));
                elevation+=heightMetres/patchRadiusMetres;
            }
        }else if(marsMapped || lunarMapped){
            elevation=marsHeightMetres(localPosition)/patchRadiusMetres;
        }else{
            float height=terrainHeight(localPosition);
#ifdef WRITE_RAY_LIQUID_MASK
            if(rayCaptureLiquid)rayLiquid=temperateWater(localPosition,surfaceWaterCoverage(localPosition,height));
#endif
            elevation=seabedRendering?seabedElevation(localPosition,height,bodyRadiusKm*1000.0)
                :surfaceElevation(localPosition,height,phase,false);
        }
        patchDeltaMetres=surfacePatchDelta(tangent,elevation);
        relativePosition=surfacePatchRelative(patchDeltaMetres);
        gl_Position=viewProjection*vec4(relativePosition,1);return;
    }
    localPosition = position;
    vec3 displaced = position;
    if (bodyKind == 1){
        vec3 radial=normalize(position);
        float height=terrainHeight(radial);
#ifdef WRITE_RAY_LIQUID_MASK
        if(rayCaptureLiquid){
            if(earthMapped){
                vec4 geography=cityWaterMask(earthGeography(radial),cityRelief(radial,vec2(0),false));
                rayLiquid=temperateWater(radial,smoothstep(.35,.65,max(geography.b,geography.a)));
            }else rayLiquid=temperateWater(radial,surfaceWaterCoverage(radial,height));
        }
#endif
        displaced=(marsMapped || lunarMapped)?radial*(1.0+marsHeightMetres(radial)/(bodyRadiusKm*1000.0))
            :seabedRendering?radial*(1.0+seabedElevation(radial,height,bodyRadiusKm*1000.0))
            :planetSurface(radial,height,phase);
    }
    relativePosition=(model*vec4(displaced,1)).xyz;
    gl_Position = viewProjection * vec4(relativePosition,1);
}
)";
    const std::string fragment =
        std::string("#version 330 core\n#define RENDER_EARTH_CITY\n"
#ifdef RENDER_ENGINE_DX12
            "#define WRITE_RAY_WATER_NORMAL\n"
#endif
            "const float horizonRadius=0.0; const vec3 observerBeta=vec3(0);\n") +
#if defined(RENDER_SANDBOX) && defined(RENDER_ENGINE_DX12)
        (NativeDX12::UsingSoftwareRasterizer()?"#define ORBIT_PREVIEW\n":"")+
#endif
        PlanetVegetation::ShaderFunctions() +
        PlanetTerrain::ShaderFunctions() + marsMaps + PlanetTerrain::SurfaceDetailShaderFunctions() + OrbitalMechanics::RelativityShaderFunctions() + StellarActivity::ShaderFunctions() + SaturnRings::ShaderFunctions() + PlanetWeather::LightningShaderFunctions() +
        Atmosphere::SunlightShaderFunctions() + surfWaves + SurfaceMaterial::GLSL + R"(
in vec3 localPosition;
in vec3 relativePosition;
in vec3 patchDeltaMetres;
in vec2 patchTangentMetres;
in vec3 patchSurfaceNormal;
flat in int cavityIndex;
in vec4 patchCoast;
layout(location=0) out vec4 color;
#ifdef WRITE_RAY_WATER_NORMAL
layout(location=1) out vec4 rayWaterNormal;
#endif
uniform int bodyKind;
uniform mat4 model;
uniform vec3 starPosition;
uniform vec3 albedo;
uniform float temperature;
uniform float phase;
uniform bool patchEnabled;
uniform bool saturnSurface;
uniform bool saturnCloudMapLoaded;
uniform sampler2D saturnCloudMap;
uniform float saturnSunAngularRadius;
uniform int surfacePalette;
uniform int surfaceSunModel;
uniform float surfaceAirDensity;
uniform float groundRain;
uniform float bodyRadiusKm;
uniform bool lifeBearing;
uniform bool waterRefraction;
uniform bool seabedRendering;
uniform sampler2D earthColorMap;
uniform bool mercuryMapped;
uniform vec3 earthFromMoon;
uniform int giantCloudStyle;
uniform vec2 giantWeather;

// Return the moving waterline, foam coverage and cross-shore slope.
vec3 beachSurf(float inland,float sandiness,vec3 p,vec3 seaward,float footprint){
    float wind=smoothstep(0.0,20.0,weatherParameters.x);
    float angle=surfAngle(inland,wind,p);
    float surge=.5-.5*sin(surfAngle(0.0,wind,p));
    float runup=mix(-.75,mix(1.65,4.4,wind),surge)*mix(.26,1.0,sandiness);
    // Carry pockets of bubbles with the wash. All noise frequencies wrap
    // on the same 4096 m tile as the surface, including across patch moves.
    vec3 flow=p+seaward*(runup+.48*sin(angle));
    float eddy=groundLayer(flow,.75,footprint,vec3(11)).w;
    float froth=groundLayer(flow,3.0,footprint,vec3(eddy*1.7+sin(surfPhase.y)*.4)).w;
    float fleck=groundLayer(flow,13.0,footprint,vec3(froth*2.0)).w;
    float bubbles=groundLayer(flow,46.0,footprint,vec3(eddy)).w;
    float churn=.64*eddy+.76*froth+.55*fleck+.35*bubbles;
    runup+=.75*eddy+.24*froth+.09*fleck;
    float behind=runup-inland;
    float aa=min(1.0,footprint);
    float rim=1.0-smoothstep(.035,.17+.45*aa,abs(behind));
    float swash=exp(-abs(behind)/(.74+1.3*surge));
    // A compact leading lip sheds a wider, ragged wake on its seaward side.
    float phase=angle+1.25*eddy+.54*froth+.26*fleck;
    float lip=smoothstep(.80-.24*aa,.99,cos(phase));
    float wake=smoothstep(-.12,.96,cos(phase+.61));
    float bar=smoothstep(.6,3.5,behind)*(1.0-smoothstep(9.0,32.0,behind));
    float density=max(swash*(.66+.22*surge),bar*(.59*wake+.46*lip));
    float lace=1.0-smoothstep(.018,.085+.06*aa,abs(churn+.12));
    float foam=max(.94*rim,density*(.34+.37*lace)+.64*smoothstep(.43,.98,density+churn));
    float visible=1.0-smoothstep(.45,2.8,footprint);
    float slope=-sin(angle)*smoothstep(-.77,.82,cos(angle))*mix(.19,.37,wind);
    return vec3(runup,mix(.07*bar,min(foam,1.0),visible),slope*visible*surfEnvelope(inland));
}

vec3 refractedSeabed(vec3 waterColor,vec3 radial,vec3 normal,float depth){
    float radiusMetres=bodyRadiusKm*1000.0;
    if(depth>=45.0)return waterColor;
    vec3 localView=normalize(transpose(mat3(model))*(-relativePosition));
    vec3 downward=refract(-localView,normal,1.0/1.333);
    float travel=depth/max(.22,-dot(downward,radial));
    vec3 surface=radial*radiusMetres;
    if(patchDrawing){
        surface=patchTextureOrigin+patchDeltaMetres;
    }
    vec3 bottom=surface+downward*travel;
    float footprint=max(length(dFdx(bottom)),length(dFdy(bottom)));
    float detail=1.0-smoothstep(.7,5.0,footprint);
    float sediment=mix(.5,groundNoise(bottom*.65),detail);
    vec3 seabed=mix(vec3(.18,.24,.19),vec3(.51,.46,.29),sediment);
    vec3 transmission=exp(-travel*vec3(.16,.080,.058));
    return mix(waterColor,mix(waterColor,seabed,transmission),1.0-smoothstep(26.0,45.0,depth));
}

)"+R"(
vec3 shadeSaturn(vec3 radial){
    const float pi=3.14159265359;
    vec3 surfaceKm=radial*saturnRadiiKm.xyx;
    vec3 direction=normalize(surfaceKm);
    vec3 light=normalize(starPosition-relativePosition);
    mat3 rotation=mat3(normalize(model[0].xyz),normalize(model[1].xyz),normalize(model[2].xyz));
    vec3 normal=normalize(rotation*(radial*(saturnRadiiKm.x/saturnRadiiKm.xyx)));
    vec3 localLight=transpose(rotation)*light;
    float longitude=atan(-direction.z,direction.x);
    float latitude=asin(clamp(direction.y,-1.0,1.0));
    vec2 mapUv=vec2(longitude/(2.0*pi),latitude/pi+.5);
    // Reduce longitude derivatives across the wrapped map seam.
    vec2 spanX=dFdx(mapUv),spanY=dFdy(mapUv);
    spanX.x-=round(spanX.x);spanY.x-=round(spanY.x);
    vec3 clouds=albedo*(.88+.05*sin(18.0*latitude)+.04*sin(42.0*latitude));
    if(saturnCloudMapLoaded){
        // Decode the archive's display RGB explicitly on both renderer paths.
        vec3 rgb=textureGrad(saturnCloudMap,mapUv,spanX,spanY).rgb;
        clouds=mix(rgb/12.92,pow((rgb+.055)/1.055,vec3(2.4)),step(vec3(.04045),rgb));
    }

    // Cassini's global map omits the poles. Blend the high-latitude haze into
    // a rounded hexagonal jet around 78°N and a small central polar vortex.
    float polarDistance=length(direction.xz);
    float sector=mod(longitude+.5235988,1.0471976)-.5235988;
    float hexRadius=mix(.199,.207*.8660254/cos(sector),.78);
    float winter=clamp(-sign(direction.y)*localLight.y*2.2,0.0,1.0);
    vec3 polarTint=mix(vec3(.64,.58,.46),vec3(.49,.55,.58),.30+.55*winter);
    if(direction.y>0.0){
        float eddies=terrainNoise(vec3(direction.xz*85.0,2.0));
        float jetDistance=polarDistance-hexRadius+.009*(eddies-.5);
        float transition=1.0-smoothstep(-.028,.010,jetDistance);
        float jet=exp(-pow((jetDistance+.006)/.0055,2.0));
        float jetShadow=exp(-pow((jetDistance-.002)/.0035,2.0));
        float vortex=exp(-pow(polarDistance/.024,2.0));
        float spiral=sin(270.0*polarDistance+3.0*longitude+3.0*eddies);
        float cloudsInJet=terrainNoise(vec3(polarDistance*190.0,direction.xz*72.0+vec2(2,5)));
        float detail=1.0-smoothstep(.002,.012,fwidth(polarDistance));
        // Keep seasonal color strongest in the polar vortex. The hexagonal
        // jet emerges from its bright and dark bands and the surrounding haze.
        vec3 hexTint=mix(vec3(.59,.55,.45),vec3(.43,.54,.56),.34+.50*winter);
        polarTint=mix(polarTint,hexTint,transition);
        polarTint*=1.0+detail*(.12*jet-.065*jetShadow-.13*vortex+
            transition*(.16*(cloudsInJet-.5)+.055*spiral*exp(-polarDistance*10.0)));
    }
    clouds=mix(clouds,polarTint,smoothstep(1.27,1.38,abs(latitude)));
    clouds*=mix(vec3(1),vec3(.84,.96,1.12),winter*smoothstep(.65,1.34,abs(latitude))*.70);

    float signedSunElevation=localLight.y<0.0?min(-.0001,localLight.y):max(.0001,localLight.y);
    vec2 projected=surfaceKm.xz-localLight.xz*surfaceKm.y/signedSunElevation;
    float ringKm=length(projected);
    // Widen the shadow's radial sample by the Sun's apparent disc and the
    // projected pixel size. Rays only cross the ring plane on the winter side.
    float penumbra=abs(surfaceKm.y)*saturnSunAngularRadius/(signedSunElevation*signedSunElevation);
    float path=abs(signedSunElevation);
    float tau=saturnRingDepth(ringKm,max(penumbra,fwidth(ringKm)));
    float sunlight=surfaceKm.y*localLight.y<0.0?exp(-tau/path):1.0;
    float incidence=dot(normal,light);
    float mu=max(0.0,dot(normal,normalize(-relativePosition)));
    float illumination=pow(max(incidence,0.0),.70)*(.74+.26*sqrt(mu));
    float haze=pow(1.0-mu,3.0)*smoothstep(-.025,.28,incidence)*.095;
    float ringshine=.023*sqrt(abs(localLight.y))*smoothstep(.02,.56,abs(direction.y))
        * (1.0-smoothstep(-.20,.12,incidence));
    return clouds*(illumination*sunlight+ringshine)+vec3(.62,.72,.79)*haze*sunlight;
}
)"+R"(
void main() {
#ifdef WRITE_RAY_WATER_NORMAL
    rayWaterNormal=vec4(0);
#endif
    gl_FragDepth=log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12);
    if (bodyKind == 3) { color=vec4(albedo,0); return; }
    vec3 radial=normalize(localPosition);
    if (bodyKind == 0) {
        float mu=dot(normalize(mat3(model)*radial),normalize(-relativePosition));
        color=vec4(stellarSurface(radial,blackbody(temperature),mu,temperature),1);
        return;
    }
    if(saturnSurface){
        color=vec4(shadeSaturn(radial),0);
        return;
    }
    if (patchEnabled) {
        bool inside=dot(radial,patchCenter)>cos(0.020);
        if (inside != patchDrawing) discard;
        clipCavities(patchDeltaMetres,cavityIndex);
    }
    vec3 light=normalize(starPosition-relativePosition);
    vec3 sunlight=vec3(1);
    if(surfaceSunModel!=0){
        vec3 up=normalize(mat3(model)*radial);
        float height=length(relativePosition-model[3].xyz)*(149597870.7/bodyRadiusKm)-1.0;
        sunlight=surfaceSunlight(surfaceSunModel,bodyRadiusKm,height,dot(up,light));
        if(surfaceAirDensity!=1.0)sunlight=pow(sunlight,vec3(surfaceAirDensity));
    }
#ifdef ORBIT_PREVIEW
    // The software sandbox only views Earth from orbit. Sample its actual
    // colour map with seam-safe gradients and omit metre-scale terrain,
    // shoreline, vegetation and wave shading from the software shader.
    vec2 uv=earthMapUv(radial);
    vec2 dx=dFdx(uv),dy=dFdy(uv);
    dx.x-=round(dx.x);dy.x-=round(dy.x);
    vec3 pigment=earthMapped?pow(textureGrad(earthColorMap,uv,dx,dy).rgb,vec3(2.2)):albedo;
    vec3 outward=normalize(mat3(model)*radial);
    vec3 towardsEye=normalize(-relativePosition);
    vec3 diffuse=pbrDirect(pigment,.89,0.,.035,outward,towardsEye,light);
    color=vec4(.012*pbrAmbient(pigment,.89,0.,.035,outward,towardsEye)+diffuse*sunlight,0.);
#else
    vec3 normal=radial;
    // Use the flat reference surface for wave phase and filtering. Including
    // the displaced mesh here makes the shading change at triangle edges.
    vec3 waveDelta=patchDrawing?surfacePatchDelta(patchTangentMetres,0.0):radial*weatherParameters.w;
    vec3 wavePosition=patchDrawing?patchTextureOrigin+waveDelta:waveDelta;
    vec3 waveDx=dFdx(waveDelta);
    vec3 waveDy=dFdy(waveDelta);
    vec3 material=albedo;
    float water=0, shoreFoam=0, waveEnergy=1.0, shoreOptics=1.0;
    float coastalWater=0.0,shorePath=0.0;
    vec3 shoreGradient=vec3(0);
    float puddle=0.0,grassCover=0.0,damp=0.0;
    float frost=0.0;
    vec3 heatGlow=vec3(0);
#ifdef WRITE_RAY_WATER_NORMAL
    float rayBathymetry=0.0;
#endif
    if (bodyKind == 1 && (marsMapped || lunarMapped)) {
        vec2 uv=earthMapUv(radial);
        vec2 dx=dFdx(uv),dy=dFdy(uv);
        dx.x-=round(dx.x);dy.x-=round(dy.x);
        material=pow(textureGrad(rockyPlanetPhotoMap,uv,dx,dy).rgb,vec3(2.2));
        if(cavityIndex>=0){
            vec3 fieldPoint=surfacePatchDelta(patchTangentMetres,marsHeightMetres(radial)/patchRadiusMetres);
            color=cavityWall(cavityIndex,patchDeltaMetres,relativePosition,fieldPoint,radial,
                             mat3(model),light,sunlight,material);
            return;
        }
        // MOLA and LOLA slopes at their respective native horizontal spacings.
        vec3 basis=abs(radial.y)<.98?vec3(0,1,0):vec3(1,0,0);
        vec3 east=normalize(cross(basis,radial)),north=cross(radial,east);
        float stepM=lunarMapped?1895.:3300.;
        float spacing=stepM/(bodyRadiusKm*1000.0);
        float slopeEast=(marsHeightMetres(normalize(radial+east*spacing))-marsHeightMetres(normalize(radial-east*spacing)))/(2.*stepM);
        float slopeNorth=(marsHeightMetres(normalize(radial+north*spacing))-marsHeightMetres(normalize(radial-north*spacing)))/(2.*stepM);
        normal=normalize(radial-east*slopeEast-north*slopeNorth);
        groundDetail(material,normal,patchDeltaMetres,0.0,length(relativePosition)*149597870700.0,phase);
        if(lunarMapped){
            // A particulate surface brightens toward opposition. Use a
            // Lommel-Seeliger term with a small diffuse component.
            vec3 n=normalize(mat3(model)*normal),v=normalize(-relativePosition);
            float mu=max(0.,dot(n,v)),incidence=max(0.,dot(n,light));
            float phaseCos=clamp(dot(v,light),-1.,1.);
            float retro=.62+.23*max(0.,phaseCos)+.15*exp(-30.*length(v-light));
            float day=mix(incidence,2.*incidence/max(.015,mu+incidence),.80);
            day*=smoothstep(-.0047,.0047,dot(normalize(mat3(model)*radial),light));
            vec3 earth=earthFromMoon-(relativePosition-model[3].xyz);
            float earthAngle=4.25875e-5/length(earth);
            float sunAngle=.00465047/length(starPosition-relativePosition);
            float shadow=smoothstep(earthAngle-sunAngle,earthAngle+sunAngle,length(normalize(earth)-light));
            float earthshine=.001*max(0.,dot(n,normalize(earth)))*max(0.,-dot(normalize(earth),light));
            material=mix(vec3(dot(material,vec3(.213,.715,.072))),material,.17);
            color=vec4(material*(day*retro*shadow+earthshine)*explorerShadow(relativePosition,normalize(-model[3].xyz),light),0);
            return;
        }
    } else if (bodyKind == 1) {
        vec4 geography=vec4(0);
        float height,depth,sampled=0.0,terrainOcean,cityCoverage=0.0,fieldElevation;
        vec2 cliff=vec2(0);
        float geology=0.0;
        if(earthMapped){
            bool useLocalCoordinates=preciseEarthPatch();
            vec2 uvOffset=useLocalCoordinates?earthPatchMapOffset(patchTangentMetres):vec2(0);
            geography=useLocalCoordinates?earthPatchGeography(uvOffset):earthGeography(radial);
            sampled=earthTerrainSample(radial,uvOffset,useLocalCoordinates,geography,geology);
            vec4 city=cityRelief(radial,uvOffset,useLocalCoordinates);
            sampled=cityElevation(sampled,city);
            geography=cityWaterMask(geography,city);
            cliff=coastalProfile(patchTangentMetres,geography,sampled);
            gradeCircuit(patchTangentMetres,geography,sampled);
            if(surveyedCoast())cliff.x=patchCoast.w;
            cityCoverage=city.a;
            height=mappedLandHeight(geography,sampled);
            depth=mappedWaterDepth(geography,sampled);
#ifdef WRITE_RAY_WATER_NORMAL
            rayBathymetry=1.0+clamp(depth,0.0,110.0)/110.0;
#endif
            terrainOcean=smoothstep(.35,.65,max(geography.b,geography.a));
            water=temperateWater(radial,terrainOcean);
            fieldElevation=seabedRendering?terrainRelief*height-depth/(bodyRadiusKm*1000.0)
                :mappedSurfaceElevation(radial,height,phase,water);
        }else{
            height=terrainHeight(radial);
            terrainOcean=surfaceWaterCoverage(radial,height);
            water=temperateWater(radial,terrainOcean);
            depth=liquidDepthMetres(radial,height,bodyRadiusKm*1000.0);
            fieldElevation=seabedRendering?seabedElevation(radial,height,bodyRadiusKm*1000.0)
                :surfaceElevation(radial,height,phase,false);
        }
        waveEnergy=earthMapped?smoothstep(.5,.96,water):1.0;
        float cameraDistance=length(relativePosition)*149597870700.0;
        vec3 fieldPoint=patchDrawing?surfacePatchDelta(patchTangentMetres,fieldElevation)
            :radial*(1.0+fieldElevation)*bodyRadiusKm*1000.0;
)"+R"(
        if(cavityIndex>=0){
            vec3 mineral=earthMapped?mix(vec3(.122,.111,.101),vec3(.304,.144,.066),smoothstep(.0,.72,-geology)):albedo;
            color=cavityWall(cavityIndex,patchDeltaMetres,relativePosition,fieldPoint,radial,
                             mat3(model),light,sunlight,mineral);
            return;
        }
        if(patchDrawing && earthMapped)normal=normalize(patchSurfaceNormal);
        else normal=terrainNormal(fieldPoint,radial);
        if(patchDrawing && !earthMapped){
            float meshWeight=1.0-smoothstep(72.0,145.0,cameraDistance);
            if(!seabedRendering)meshWeight*=1.0-smoothstep(.05,.9,water);
            normal=normalize(mix(normal,terrainNormal(patchDeltaMetres,radial),meshWeight));
        }
        if(seabedRendering){
            vec3 metres=patchDrawing?patchTextureOrigin+patchDeltaMetres:radial*bodyRadiusKm*1000.0;
            float footprint=max(length(dFdx(metres)),length(dFdy(metres)));
            vec3 dry=earthMapped?pow(texture(earthColorMap,earthMapUv(radial)).rgb,vec3(2.2)):albedo;
            float submerged=smoothstep(0.0,1.4,depth);
            float deep=smoothstep(3.0,30.0,depth);
            vec3 sand=mix(vec3(.45,.36,.24),vec3(.28,.24,.18),deep);
            vec3 floorColor=mix(dry,mix(sand,vec3(.20,.21,.17),.25),submerged);
            if(patchDrawing && footprint<3.0){
                float banks=groundNoise(metres*.0625);
                float bedDetail=groundNoise(metres*.375+vec3(31,5,57));
                float gravel=smoothstep(.32,.77,.67*banks+.33*bedDetail+
                    .54*(1.0-clamp(dot(normal,radial),0.0,1.0)));
                vec3 sediment=mix(sand,vec3(.19,.21,.18),gravel);
                float grit=groundNoise(metres*4.0+vec3(18,31,9));
                sediment*=1.0+(grit-.5)*(.35+.37*gravel)*(1.0-smoothstep(.06,.22,footprint));

                // The two ripple phases wrap with the 4096-metre patch coordinates.
                const vec3 across=vec3(11.0,3.0,-7.0), secondary=vec3(-6.0,5.0,-11.0);
                float wave=dot(metres,across)*.981747704+3.3*(bedDetail-.5);
                float crossWave=dot(metres,secondary)*.981747704+2.9*(banks-.5);
                float ripple=submerged*(1.0-gravel)*(1.0-.76*deep)*(1.0-smoothstep(.075,.23,footprint));
                float ridge=sin(wave+.32*sin(crossWave));
                sediment*=1.0+ripple*(.15*ridge+.071*sin(crossWave));
                vec3 gradient=.014*cos(wave+.32*sin(crossWave))*
                    (across+.32*cos(crossWave)*secondary)+.006*cos(crossWave)*secondary;
                normal=normalize(normal-ripple*(gradient-normal*dot(gradient,normal)));
                floorColor=mix(floorColor,mix(dry,sediment,submerged),1.0-smoothstep(.7,3.0,footprint));
            }
            groundDetail(floorColor,normal,patchDeltaMetres,0.0,cameraDistance,phase);
            vec3 worldNormal=normalize(mat3(model)*normal);
            vec3 worldUp=normalize(mat3(model)*radial);
            float elevation=dot(worldUp,light);
            vec3 refractedLight=-refract(-light,worldUp,1.0/1.333);
            // Sediment under water has less index contrast than dry sand.
            vec3 bedView=normalize(-relativePosition);
            vec3 bed=pbrDirect(floorColor,.86,0.,.004,worldNormal,bedView,refractedLight);
            color=vec4(.07*pbrAmbient(floorColor,.86,0.,.004,worldNormal,bedView)
                +.62*bed*smoothstep(-.04,.18,elevation)*sunlight,0);return;
        }
)"+R"(
        if(mercuryMapped){
            vec2 uv=earthMapUv(radial);
            vec2 dx=dFdx(uv),dy=dFdy(uv);
            dx.x-=round(dx.x);dy.x-=round(dy.x);
            float reflectance=pow(textureGrad(rockyPlanetPhotoMap,uv,dx,dy).r,2.2);
            material=vec3(.75,.72,.69)*reflectance;
            water=0.0;
        }else if(surfacePalette==1){
            // Lunar albedo is independent of elevation: seeded dark maria and
            // bright highlands share a neutral regolith palette at every LOD.
            float maria=smoothstep(-.12,.18,terrainFbm(radial*3.1+vec3(17,53,29)));
            material=albedo*mix(.46,1.12,maria);
            material*=.90+.15*(.5+.5*terrainNoise(radial*120.0));
            water=0.0;
        }else if(surfacePalette>=2){
            float provinces=smoothstep(-.5,.55,terrainFbm(radial*6.0+terrainSeed*.013));
            float seams=terrainNoise(radial*62.0+vec3(terrainSeed*.021));
            material=albedo*mix(.65,1.24,provinces)*(.85+.19*seams);
            if(surfacePalette==2)material=mix(vec3(.083,.065,.052),vec3(.26,.18,.105),provinces)*(.89+.16*seams);
            if(surfacePalette==3){
                float ice=smoothstep(-.48,.42,terrainNoise(radial*13.0+terrainSeed*.017));
                frost=ice;
                material=mix(material*.54,vec3(.76,.84,.90),ice);
                material*=.85+.15*smoothstep(.015,.075,abs(seams));
            }
            if(surfacePalette==5){
                float flow=(1.0-smoothstep(.02,.13,abs(seams)))*smoothstep(.26,.79,provinces);
                heatGlow=vec3(1.7,.28,.025)*flow*smoothstep(1250.0,1850.0,temperature);
            }
            water=0.0;
        }else{
        float oceanCoverage=terrainOcean;
        if(!earthMapped && !earthPoles){
            float shoreWidth=max(.000015,fwidth(height));
            oceanCoverage=1.0-smoothstep(seaLevel-shoreWidth,seaLevel+shoreWidth,height);
            water=oceanCoverage;
        }
        // Match PlanetVegetation::Sample even when grass instances fade out.
        float moistureHere=vegetationMoisture(radial,terrainSeed);
        float altitude=max(0.0,(height-seaLevel)*.003*bodyRadiusKm*1000.0);
        float climate=temperature+8.0-28.0*radial.y*radial.y-altitude*.005;
        bool dryLand=earthMapped?max(geography.b,geography.a)<.15:height>seaLevel+.006;
        bool habitat=lifeBearing && dryLand && height<max(.18,seaLevel+.11)
            && altitude<2200.0 && climate>265.0 && climate<312.0 && moistureHere>.30;
        if(habitat)grassCover=smoothstep(.30,.42,moistureHere)*(1.0-smoothstep(.65,.82,moistureHere))*(1.0-cityCoverage);
        if(earthMapped){
            material=pow(texture(earthColorMap,earthMapUv(radial)).rgb,vec3(2.2));
            float localMeadow=1.0-smoothstep(240.0,1200.0,cameraDistance);
            material=mix(material,grasslandAlbedo(moistureHere),.83*grassCover*localMeadow);
            material=mix(material,mix(vec3(.076,.092,.057),material,.4),cityCoverage);
            if(cityCoverage>.001 && cityExtent.x< -120.0){
                vec2 degreesFromMarket=earthMapUv(radial)*vec2(360.0,180.0)-vec2(57.598,127.789);
                float downtown=1.0-smoothstep(1300.0,3100.0,length(degreesFromMarket*vec2(87900,111195)));
                material=mix(material,vec3(.144,.137,.123),cityCoverage*downtown*.86);
            }
            float coast=geography.b;
            vec3 dx=dFdx(relativePosition)*149597870700.0,dy=dFdy(relativePosition)*149597870700.0;
            float footprint=max(length(dx),length(dy));
            float strataHeight=patchAnchorElevation*patchRadiusMetres+dot(patchDeltaMetres,patchCenter)
                +dot(patchTangentMetres,patchTangentMetres)/max(2.0*patchRadiusMetres,1.0);
            // At distant LODs a triangle spans the foot of a cliff. Keep
            // whitewater off its vertical face even if the atlas is wet.
            float exposed=cliff.y*smoothstep(.42,1.35,strataHeight);
            float detail=(1.0-smoothstep(12.0,85.0,footprint))
                *max(cliff.y,1.0-smoothstep(.70,.88,abs(radial.y)))*(1.0-smoothstep(.08,.36,geography.a))
                *(1.0-smoothstep(8500.0,16000.0,length(relativePosition)*149597870700.0));
            vec3 ocean=mix(material,vec3(.004,.028,.076),.65);
            if(earthShoreDetail && patchDrawing){
                // Resolve the local land/sea boundary before the atlas's
                // much wider orbital filter would mix land back into water.
                float localSea=smoothstep(-.002,.002,-patchCoast.z);
                oceanCoverage=mix(oceanCoverage,localSea,detail);
                water=mix(water,localSea,detail);
                ocean=mix(ocean,vec3(.006,.057,.111),detail*.87);
            }
            if(earthShoreDetail && patchDrawing && (abs(coast-.5)<.11 || (cliff.y>.01 && abs(cliff.x)<65.0)) && detail>0.001){
                float gradient=max(length(patchCoast.xy),1e-6);
                vec3 seaward=(patchRight*patchCoast.x+patchUp*patchCoast.y)/gradient;
                float coastDistance=mix(patchCoast.z/gradient,cliff.x,cliff.y);
                detail*=max(cliff.y*(1.0-smoothstep(33.0,65.0,abs(cliff.x))),1.0-smoothstep(.075,.11,abs(coast-.5)));
                float elevation=sampled;
                float slope=1.0-clamp(dot(radial,normal),0.0,1.0);
                float sandiness=(1.0-smoothstep(.002,.023,slope))*(1.0-smoothstep(9.0,39.0,abs(elevation)));
                sandiness*=1.0-cliff.y;
                float grain=.5+groundLayer(wavePosition,.5,footprint,vec3(0)).w;
                float variation=groundNoise(wavePosition*.0625);
                float width=mix(17.0,38.0,variation)*mix(.6,1.0,sandiness);
                float edgeAA=max(.044,footprint*.72);
                vec3 surf=beachSurf(coastDistance,sandiness,wavePosition,seaward,footprint);
                if(cliff.y>.0){
                    float surge=.5+.5*cos(surfPhase.x+3.0*variation);
                    float impact=1.0-smoothstep(0.0,4.0+9.0*surge+7.0*(grain-.5),abs(coastDistance));
                    float spindrift=groundLayer(wavePosition,1.0,footprint,vec3(sin(surfPhase.y))).w;
                    float wash=clamp(impact*(.60+.58*grain)+(1.45*(grain-.49)+spindrift)*sqrt(impact),0.0,1.0);
                    surf.y=mix(surf.y,max(.12*surf.y,wash),cliff.y);
                }
                float wet=1.0-smoothstep(1.7,6.2,coastDistance-.42*surf.x-grain);
                vec3 drySand=mix(vec3(.52,.36,.185),vec3(.76,.61,.37),.34+.55*grain);
                vec3 sand=mix(drySand,drySand*vec3(.50,.59,.65),wet);
                vec3 rocky=mix(vec3(.15,.13,.11),vec3(.32,.29,.22),grain);
                float shore=1.0-smoothstep(width*.52,width,max(0.0,coastDistance));
                material=mix(material,mix(rocky,sand,sandiness),shore*detail*(1.0-smoothstep(25.0,50.0,-coastDistance)));
                float newCoverage=1.0-smoothstep(-edgeAA,edgeAA,coastDistance-surf.x);
                float coastBlend=detail*(1.0-smoothstep(75.0,130.0,abs(coastDistance)));
                shorePath=max(0.0,surf.x-coastDistance);
                float shoal=1.0-smoothstep(6.0,62.0,shorePath);
                vec3 lagoon=mix(vec3(.006,.057,.111),vec3(.016,.167,.186),shoal);
                lagoon=mix(lagoon,vec3(.008,.042,.063)+vec3(.006,.051,.05)*shoal,cliff.y);
                lagoon*=.84+.32*variation;
                vec3 bed=mix(rocky,sand,sandiness)*.74;
                ocean=mix(ocean,mix(lagoon,bed,exp(-shorePath*vec3(.44,.27,.19))),coastBlend);
                oceanCoverage=mix(oceanCoverage,newCoverage,coastBlend);
                water=mix(water,newCoverage,coastBlend);
                coastalWater=newCoverage*coastBlend;
                shoreFoam=coastalWater*surf.y;
                shoreOptics=mix(1.0,smoothstep(-.12,1.7,shorePath),coastBlend)*(1.0-.96*shoreFoam);
                waveEnergy=mix(waveEnergy,mix(.22,1.0,smoothstep(0.0,4.0,shorePath)),coastalWater);
                shoreGradient=-seaward*surf.z*coastalWater;
            }
            if(cliff.y>.001 && (cliff.x>0.0 || exposed>0.0)){
                oceanCoverage*=1.0-exposed;
                water*=1.0-exposed;
                shoreFoam*=1.0-exposed;
                vec3 point=patchTextureOrigin+patchDeltaMetres;
                float outcrop=groundLayer(point,.0625,footprint,vec3(7)).w;
                vec4 fracture=groundLayer(point,.375,footprint,vec3(31));
                vec4 cracks=groundLayer(point,1.25,footprint,vec3(outcrop*2.4));
                float seam=sin(strataHeight*.91+4.5*outcrop+1.3*fracture.w+.58*sin(strataHeight*1.48));
                float strata=(1.0-smoothstep(.08,.43,abs(seam)))*(1.0-smoothstep(.5,2.1,footprint));
                float turf=smoothstep(.60,.87,dot(normal,radial)+.31*outcrop+.17*fracture.w)
                    *smoothstep(.41,.75,strataHeight/cliffShape.z);
                vec3 stone=cliffShape.z>150.0?vec3(.064,.075,.081):
                    cliffShape.z<50.0?vec3(.24,.145,.081):vec3(.66,.60,.48);
                stone*=max(.18,.91+.78*outcrop+.91*fracture.w+.69*cracks.w-.24*strata);
                stone*=mix(.23,1.0,smoothstep(.3,10.0,strataHeight));
                vec3 sod=mix(vec3(.058,.082,.024),vec3(.22,.262,.062),.5+outcrop);
                sod*=.82+.37*fracture.w+.25*cracks.w;
                material=mix(material,mix(stone,sod,turf),cliff.y);
                vec3 jagged=1.36*fracture.xyz+.40*cracks.xyz+radial*.26*seam;
                normal=normalize(normal-cliff.y*(1.0-.85*turf)*(jagged-normal*dot(normal,jagged)));
                grassCover=mix(grassCover,turf,cliff.y);
            }
)"+R"(
            if(patchDrawing && abs(geology)>.001 && cityCoverage<.01 && cliff.y<.01){
                float steep=1.0-clamp(dot(normal,radial),0.0,1.0);
                float iron=1.0-smoothstep(-.55,.0,geology);
                float weathering=groundLayer(wavePosition,.0625,footprint,vec3(17,3,8)).w;
                vec4 grit=groundLayer(wavePosition,.5,footprint,vec3(31));
                float band=.5+.5*sin(strataHeight*.54+weathering*1.3+.72*sin(strataHeight*.21));
                float beds=mix(.5,band,1.0-smoothstep(2.0,8.0,footprint));
                vec3 sandstone=mix(vec3(.38,.084,.027),vec3(.69,.355,.153),beds*beds);
                vec3 granite=mix(vec3(.093,.095,.101),vec3(.20,.212,.215),beds);
                vec3 stone=mix(granite,sandstone,iron)*max(.38,.97+.63*weathering+.56*grit.w);
                float face=smoothstep(.036,.21,steep+.066*weathering);
                float snowLine=4100.0-2420.0*abs(radial.y)+240.0*weathering;
                float snow=smoothstep(snowLine-165.0,snowLine+85.0,strataHeight)
                    *(1.0-smoothstep(.12,.43,steep))*(1.0-iron);
                float bank=smoothstep(.04,.32,geography.a)*(1.0-smoothstep(.46,.62,geography.a));
                vec3 soil=mix(material,vec3(.27,.118,.049),.68*iron);
                vec3 slope=mix(soil,stone,face);
                slope=mix(slope,vec3(.73,.80,.87),snow);
                slope=mix(slope,vec3(.37,.31,.21)*(.91+.51*grit.w),bank);
                float blend=abs(geology)*(1.0-smoothstep(33000.0,85000.0,cameraDistance));
                material=mix(material,slope,blend);
                normal=normalize(normal-.81*blend*face*(grit.xyz-normal*dot(normal,grit.xyz)));
                grassCover*=1.0-blend*max(max(face,snow),max(bank,iron));
                frost=max(frost,blend*snow);
                if(geography.a>.0){
                    vec3 tarn=mix(vec3(.034,.246,.198),vec3(.005,.081,.113),smoothstep(.2,16.0,depth));
                    ocean=mix(ocean,tarn,blend*smoothstep(.36,.57,geography.a));
                }
            }
            material=mix(material,ocean,oceanCoverage);
        }else{
        float moisture=.5+.5*terrainNoise(radial*5.0+vec3(31));
        material=mix(albedo*vec3(1.3,.9,.5),albedo*vec3(.45,1.1,.55),moisture);
        material=mix(vec3(.55,.46,.31),material,smoothstep(seaLevel,seaLevel+.04,height));
        material=mix(material,vec3(.34,.32,.30),smoothstep(.15,.35,height));
        material=mix(material,vec3(.9),smoothstep(.25,.45,height+.15*pow(abs(radial.y),4.0)));
        if(habitat)material=grasslandAlbedo(moistureHere);
        material*=.80+.35*(.5+.5*terrainNoise(radial*400.0));
        vec3 ocean=mix(vec3(.02,.30,.36),vec3(.003,.015,.05),
            1.0-exp(-15.0*max(seaLevel-height,0.0)));
        material=mix(material,ocean,oceanCoverage);
        }
        if(earthPoles){
            float frozenSea=oceanCoverage-water;
            if(frozenSea>.001){
                frost=frozenSea;
                float plates=terrainNoise(radial*91.0)+.25*terrainNoise(radial*260.0);
                float seams=1.0-smoothstep(.028,.10,abs(plates));
                vec3 ice=mix(vec3(.49,.66,.76),vec3(.83,.91,.94),smoothstep(-.67,.58,plates));
                material=mix(material,ice*mix(1.0,.62,seams),frozenSea);
            }
            float snow=earthMapped?0.0:1.0-oceanCoverage;
            snow*=max(smoothstep(.844,.891,-radial.y),smoothstep(.89,.982,radial.y)*.92);
            if(snow>.001){
                float glacier=.5+.5*terrainNoise(radial*77.0);
                vec3 sheet=mix(vec3(.69,.81,.89),vec3(.94,.97,.99),glacier);
                material=mix(material,sheet,snow);
                frost=max(frost,.55*snow);
            }
        }
        }
        // Rain pools in local depressions. Never turn the solid floor into
        // ocean geometry or let the shallow film refract through the mesh.
        if(patchDrawing && groundRain>.012 && cameraDistance<90.0 && !seabedRendering
            && terrainOcean<.01 && water<.01 && surfacePalette==0){
            vec3 metres=patchTextureOrigin+patchDeltaMetres;
            damp=smoothstep(.012,.78,groundRain)*(1.0-smoothstep(50.0,90.0,cameraDistance));
            float level=smoothstep(.984,.999,dot(normal,radial));
            float basin=.62*groundNoise(metres*.25)+.28*groundNoise(metres*.8125)+.10*groundNoise(metres*3.0);
            float rim=.027+min(.07,fwidth(basin));
            float fill=mix(.18,.47,damp);
            puddle=damp*level*(1.0-smoothstep(.12,.72,grassCover))*(1.0-smoothstep(fill-rim,fill+rim,basin));
            material*=1.0-damp*mix(.24,.10,grassCover)-.27*puddle;
        }
        if(water>.08 && weatherParameters.w>0.0){
            // Form land and water normals separately, then blend through the
            // wet edge so a narrow pixel band cannot become a row of spikes.
            float wetness=smoothstep(.12,.96,water);
            vec3 waves=weatherFilteredWaveGradient(wavePosition,radial,waveDx,waveDy);
            if(patchDrawing && earthMapped && cameraDistance<1600.0){
                float pixel=max(length(waveDx),length(waveDy));
                vec3 drift=.38*sin(surfPhase)+.19*cos(surfPhase.zxy);
                vec3 chop=.30*groundLayer(wavePosition+3.0*drift,.25,pixel,vec3(13)).xyz
                         +.12*groundLayer(wavePosition-1.8*drift,.8125,pixel,vec3(5)).xyz
                         +.044*groundLayer(wavePosition+drift,2.0,pixel,vec3(3)).xyz
                         +.013*groundLayer(wavePosition-drift,7.0,pixel,vec3(17)).xyz
                         +.004*groundLayer(wavePosition+drift.yzx,21.0,pixel,vec3(29)).xyz;
                float chopWeight=(.57+.43*smoothstep(0.0,12.0,weatherParameters.x))
                    *(1.0-smoothstep(800.0,1600.0,cameraDistance));
                waves+=(chop-radial*dot(chop,radial))*chopWeight;
            }
            vec3 waterNormal=normalize(radial-waves*waveEnergy-shoreGradient);
            if(wetness<1.0)groundDetail(material,normal,patchDeltaMetres,0.0,cameraDistance,phase);
            normal=normalize(mix(normal,waterNormal,wetness));
        }else groundDetail(material,normal,patchDeltaMetres,water,cameraDistance,phase);
        if(puddle>.001){
            float splash;
            vec3 film=puddleNormal(patchTextureOrigin+patchDeltaMetres,radial,groundRain,cameraDistance,splash);
            normal=normalize(mix(normal,film,sqrt(puddle)));
            material=mix(material,vec3(.70,.79,.84),min(.68,puddle*splash));
        }
        if(waterRefraction && water>.5){
            // The relief atlas can be centimetres deep across an entire
            // tidal flat. Keep its actual depth for diving and ray hits.
            float bedWeight=earthMapped?mix(1.0,.16,smoothstep(.36,.56,geography.b)):1.0;
            bedWeight=mix(bedWeight,.42*exp(-.27*shorePath),coastalWater);
            material=mix(material,refractedSeabed(material,radial,normal,depth),bedWeight*smoothstep(.5,.97,water));
        }
    } else {
)" + R"(
        float latitude=asin(clamp(radial.y,-1.0,1.0));
        float longitude=atan(-radial.z,radial.x);
        // Let the belts bend around the storm before sampling the smaller
        // eddies. Use periodic coordinates so the longitude seam stays closed.
        float jetWaves=terrainNoise(vec3(radial.xz*10.0,latitude*24.0));
        float shear=.028*jetWaves+.014*cos(latitude)*sin(5.0*longitude+latitude*13.0+giantWeather.x);
        vec2 ellipse=vec2(0);
        float vortex=0.0;
        if(giantCloudStyle==1){
            float delta=longitude-giantWeather.y;
            ellipse=vec2(atan(sin(delta),cos(delta))/.125,(latitude+.39)/.058);
            vortex=length(ellipse);
            shear-=.045*ellipse.y*exp(-.76*vortex*vortex);
        }
        float lat=latitude+shear;
        float footprint=fwidth(latitude)+.25*fwidth(shear);
        float detail=1.0-smoothstep(.004,.024,footprint);
        float eddies=terrainNoise(vec3(radial.xz*32.0,lat*81.0));
        float flow=lat+.008*eddies*detail;
        float filaments=terrainNoise(vec3(radial.xz*59.0,flow*193.0))*detail;
        float zones=.5+.5*sin(flow*34.0+1.12*sin(flow*15.0)+.44*sin(flow*57.0));
        float bandMix=mix(.5,zones,1.0-smoothstep(.025,.12,footprint));
        if(giantCloudStyle==1){
            float tropicalBelts=exp(-pow(abs(abs(flow)-.25)*11.0,2.0));
            float equator=exp(-flow*flow*58.0);
            float belts=.51+.39*bandMix-.47*tropicalBelts+.19*equator-.27*smoothstep(.65,1.4,abs(flow));
            belts+=.13*jetWaves+.11*eddies*detail+.085*filaments;
            material=mix(vec3(.34,.147,.072),vec3(.94,.84,.70),smoothstep(-.25,1.13,belts));
            material*=1.0+.11*filaments;
            if(vortex<1.65){
                float turn=3.7*vortex+giantWeather.x;
                vec2 spiral=mat2(cos(turn),sin(turn),-sin(turn),cos(turn))*ellipse;
                float curl=terrainNoise(vec3(spiral*3.7,vortex*3.0));
                float rim=vortex+.076*curl+.045*filaments;
                vec3 spot=mix(vec3(.46,.105,.046),vec3(.91,.51,.28),.53+.34*curl+.13*filaments);
                material=mix(material,vec3(.98,.86,.69),.55*exp(-42.0*(rim-1.05)*(rim-1.05))*detail);
                material=mix(material,spot,(1.0-smoothstep(.70,1.0,rim))*detail);
            }
        }else if(giantCloudStyle==2 || giantCloudStyle==3){
            bool uranus=giantCloudStyle==2;
            vec3 base=uranus?vec3(.36,.61,.64):vec3(.25,.46,.63);
            material=base*(.94+(uranus?.055:.12)*bandMix+.026*filaments);
            vec3 localSun=normalize(transpose(mat3(model))*light);
            float summer=smoothstep(.15,.80,sign(latitude)*localSun.y);
            material=mix(material,vec3(.60,.77,.77),summer*smoothstep(.72,1.12,abs(latitude))*(uranus?.55:.17));
            if(!uranus){
                float groups=smoothstep(.29,.70,terrainNoise(vec3(radial.xz*8.0,flow*22.0)));
                float wisps=groups*smoothstep(.23,.77,filaments)*smoothstep(.48,.95,bandMix)*detail;
                material+=vec3(.29,.33,.35)*wisps;
            }
        }else{
            float contrast=giantCloudStyle==4?.46:.20;
            material=albedo*(1.0+contrast*(bandMix-.5+.24*jetWaves)+.09*filaments);
        }
        normal=normalize(mat3(transpose(inverse(model)))*radial);
        vec3 view=normalize(-relativePosition);
        float incidence=dot(normal,light),mu=clamp(dot(normal,view),0.0,1.0);
        float day=pow(max(incidence,0.0),.76)*(.55+.45*sqrt(mu));
        float limb=pow(1.0-mu,3.0)*smoothstep(-.025,.3,incidence)*.09;
        color=vec4(material*day+mix(material,vec3(.81,.88,.94),.5)*limb,0);
        return;
    }
    normal=normalize(mat3(transpose(inverse(model)))*normal);
    vec3 view=normalize(-relativePosition);
    // Rough soil carries only a broad dielectric lobe. The water film and
    // its reflection mask must have identical coverage, including at shores.
    float wet=clamp(water*shoreOptics,0.,1.);
    float soilRough=mix(marsMapped?.97:.89,.94,grassCover);
    soilRough=mix(soilRough,mix(.64,.81,grassCover),damp);
    soilRough=mix(soilRough,.44,clamp(frost,0.,1.));
    float soilF0=mix(marsMapped?.016:.035,.021,clamp(frost,0.,1.));
    float oceanRough=mix(.25,.40,smoothstep(.4,12.,weatherParameters.x)*waveEnergy);
    float specular=0.;
    if(wet>.0 || puddle>.0){
        float filmRough=puddle>.0?.255:oceanRough;
        float glint=pbrSpecular(filmRough,vec3(.0204),normal,view,light).x;
        specular=(wet+.65*puddle)*min(1.,glint);
    }
    if(earthMapped && water>.001 && patchDrawing){
        // Skylight scattered by the surface ripples, strongest at grazing angles.
        float grazing=1.0-clamp(dot(normal,view),0.0,1.0);
        float sheen=pow(grazing,4.0)*shoreOptics*water;
        material=mix(material,vec3(.30,.48,.66),.62*sheen);
    }
    float foam=max(shoreFoam,water*waveEnergy*weatherFilteredOceanFoam(wavePosition,radial,waveDx,waveDy));
    material=mix(material,mix(vec3(.72,.80,.82),vec3(.96,.985,1.0),shoreFoam),foam);
    specular*=1.0-.85*foam;
    // The lower water tag carries partial optical coverage at the beach.
    // Fully wet pixels retain the specular channel used by the sky reflection.
    float optics=smoothstep(.35,.97,water)*shoreOptics;
    float waterTag=optics<.002?0.0:optics<.998?.05+.048*optics:.1+.3*specular;
    if(puddle>.001)waterTag=-puddle; // Negative coverage distinguishes rain film from deep water.
    vec3 flash=lightningIllumination(relativePosition*149597870700.0,normal);
    vec3 ground=pbrDirect(material,soilRough,0.,soilF0,normal,view,light);
    vec3 ambient=pbrAmbient(material,soilRough,0.,soilF0,normal,view);
    float coverage=clamp(wet+puddle,0.,1.)*(1.-.85*foam);
    // The reflection pass adds reflected sky/geometry and attenuates the
    // transmitted colour. Keep solar glints separate for SSR replacement.
    vec3 direct=mix(ground,material*max(0.,dot(normal,light)),coverage)+vec3(specular);
    color=vec4(.012*ambient+direct*sunlight+material*flash+heatGlow,waterTag);
    color.rgb*=explorerShadow(relativePosition,normalize(-model[3].xyz),light);
#ifdef WRITE_RAY_WATER_NORMAL
    // Keep coverage and the normalized direction. The normal's magnitude
    // also carries the mapped depth when this is an Earth water pixel.
    if(optics>.002)rayWaterNormal=vec4(normal*(1.0+rayBathymetry),optics);
    else if(puddle>.001)rayWaterNormal=vec4(normal,puddle);
#endif
#endif
}
)";
    // Keep scene depth out of the terrain shader. It is a render target during
    // opaque draws and becomes a read-only texture after the optics pass.
    const std::string guideVertex = "#version 330 core\n#define ORBIT_PARENTS_PER_DRAW " +
        std::to_string(orbitParentsPerDraw) + R"(
layout(location=0) in vec3 position;
layout(location=1) in vec3 orbitPositionLow;
layout(location=2) in float orbitParentSlot;
uniform mat4 viewProjection;
uniform bool orbitPath,reticle;
uniform vec3 orbitOriginHigh[ORBIT_PARENTS_PER_DRAW],orbitOriginLow[ORBIT_PARENTS_PER_DRAW];
uniform int distortionModel;
uniform vec3 distortion;
uniform vec2 sensorScale;
out vec3 relativePosition;
void main(){
    relativePosition=position;
    if(orbitPath){
        int parent=int(orbitParentSlot);
        relativePosition=(position+orbitOriginHigh[parent])+(orbitPositionLow+orbitOriginLow[parent]);
    }
    vec4 clip=reticle?vec4(position.xy,0,1):viewProjection*vec4(relativePosition,1);
    if(clip.w>0.0 && distortionModel!=0){
        float r=length(clip.xy/clip.w*sensorScale);
        float factor=1.0-distortion.x+distortion.x*r*r;
        if(distortionModel==2)
            factor=((distortion.x*r+distortion.y)*r+distortion.z)*r+1.0-distortion.x-distortion.y-distortion.z;
        clip.xy*=factor;
    }
    gl_Position=clip;
}
)";
    const std::string guideFragment = std::string("#version 330 core\n")+LensCalibration::inverseDistortionGLSL+R"(
in vec3 relativePosition;
out vec4 color;
uniform sampler2D sceneDepth;
uniform vec2 inverseViewport;
uniform vec3 albedo;
uniform bool reticle;
void main(){
    if(!reticle){
        // The back buffer has no scene depth. Undo the lens mapping before
        // comparing to the same logarithmic AU depth used by opaque geometry.
        vec2 screen=gl_FragCoord.xy*inverseViewport*2.0-1.0;
        float radius=length(screen*sensorScale);
        if(radius>0.00001)screen*=undoDistortion(radius)/radius;
        if(any(greaterThan(abs(screen),vec2(1))))discard;
        float depth=textureLod(sceneDepth,screen*.5+.5,0.0).r;
        float guideDepth=log2(1.0+length(relativePosition)*1e12)/log2(1.0+20000.0*1e12);
        if(guideDepth>=depth)discard;
    }
    color=vec4(albedo,0);
}
)";
    program = compileShaderProgram(vertex.c_str(), fragment.c_str());
    guideProgram = compileShaderProgram(guideVertex.c_str(),guideFragment.c_str());
    int linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if(linked)glGetProgramiv(guideProgram, GL_LINK_STATUS, &linked);
    if (!linked)
    {
        Release();
        return false;
    }
    weatherUniforms.Resolve(program);
    patchUniforms.Resolve(program);
    suitShadowUniforms.Resolve(program);
    // Resolve locations once per link, including reflection and guide passes.
    {
        const auto loc=[&](const char* name){return glGetUniformLocation(program,name);};
        surfaceUniform.earthReliefMap=loc("earthReliefMap");
        surfaceUniform.earthColorMap=loc("earthColorMap");
        surfaceUniform.earthDetailMap=loc("earthDetailMap");
        surfaceUniform.cityReliefMap=loc("cityReliefMap");
        surfaceUniform.marsReliefMap=loc("marsReliefMap");
        surfaceUniform.rockyPlanetPhotoMap=loc("rockyPlanetPhotoMap");
        surfaceUniform.viewProjection=loc("viewProjection");
        surfaceUniform.starPosition=loc("starPosition");
        surfaceUniform.phase=loc("phase");
        surfaceUniform.surfPhase=loc("surfPhase");
        surfaceUniform.waterRefraction=loc("waterRefraction");
        surfaceUniform.earthShoreDetail=loc("earthShoreDetail");
        surfaceUniform.layeredTerrain=loc("layeredTerrain");
        surfaceUniform.model=loc("model");
        surfaceUniform.bodyKind=loc("bodyKind");
        surfaceUniform.seabedRendering=loc("seabedRendering");
        surfaceUniform.patchEnabled=loc("patchEnabled");
        surfaceUniform.patchDrawing=loc("patchDrawing");
        surfaceUniform.terrainSeed=loc("terrainSeed");
        surfaceUniform.temperature=loc("temperature");
        surfaceUniform.weatherLightning=loc("weatherLightning");
        surfaceUniform.saturnSurface=loc("saturnSurface");
        surfaceUniform.saturnSunAngularRadius=loc("saturnSunAngularRadius");
        surfaceUniform.marsMapped=loc("marsMapped");
        surfaceUniform.lunarMapped=loc("lunarMapped");
        surfaceUniform.earthFromMoon=loc("earthFromMoon");
        surfaceUniform.mercuryMapped=loc("mercuryMapped");
        surfaceUniform.giantCloudStyle=loc("giantCloudStyle");
        surfaceUniform.giantWeather=loc("giantWeather");
        surfaceUniform.groundRain=loc("groundRain");
        surfaceUniform.bodyRadiusKm=loc("bodyRadiusKm");
        surfaceUniform.surfaceSunModel=loc("surfaceSunModel");
        surfaceUniform.surfaceAirDensity=loc("surfaceAirDensity");
        surfaceUniform.surfacePalette=loc("surfacePalette");
        surfaceUniform.lifeBearing=loc("lifeBearing");
        surfaceUniform.seaLevel=loc("seaLevel");
        surfaceUniform.earthPoles=loc("earthPoles");
        surfaceUniform.earthMapped=loc("earthMapped");
        surfaceUniform.arcticWinter=loc("arcticWinter");
        surfaceUniform.terrainRelief=loc("terrainRelief");
        surfaceUniform.waterWaveHeight=loc("waterWaveHeight");
        surfaceUniform.albedo=loc("albedo");
        surfaceUniform.cityMapped=loc("cityMapped");
        surfaceUniform.cityExtent=loc("cityExtent");
        surfaceUniform.groundClearanceMetres=loc("groundClearanceMetres");
        surfaceUniform.earthDetailed=loc("earthDetailed");
        surfaceUniform.earthDetailOffset=loc("earthDetailOrigin");
        surfaceUniform.rayCaptureLiquid=loc("rayCaptureLiquid");
    }
    {
        const auto loc=[&](const char* name){return glGetUniformLocation(guideProgram,name);};
        guideUniform.sceneDepth=loc("sceneDepth");
        guideUniform.inverseViewport=loc("inverseViewport");
        guideUniform.reticle=loc("reticle");
        guideUniform.distortionModel=loc("distortionModel");
        guideUniform.distortion=loc("distortion");
        guideUniform.sensorScale=loc("sensorScale");
        guideUniform.viewProjection=loc("viewProjection");
        guideUniform.albedo=loc("albedo");
        guideUniform.orbitOriginHigh=loc("orbitOriginHigh");
        guideUniform.orbitOriginLow=loc("orbitOriginLow");
        guideUniform.orbitPath=loc("orbitPath");
    }
    sphereMesh.Upload(PlanetTerrain::SphereVertices(64,128));
    glGenVertexArrays(1,&lineVao);
    glGenBuffers(1,&lineBuffer);
    glBindVertexArray(lineVao);
    glBindBuffer(GL_ARRAY_BUFFER,lineBuffer);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(glm::vec3),nullptr);
    glEnableVertexAttribArray(0);
    const auto createGuide=[](unsigned& vao,unsigned& buffer){
    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(OrbitPathVertex),nullptr);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(OrbitPathVertex),reinterpret_cast<void*>(offsetof(OrbitPathVertex,low)));
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(OrbitPathVertex),reinterpret_cast<void*>(offsetof(OrbitPathVertex,parentSlot)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    };
    createGuide(orbitPathVao,orbitPathBuffer);
    createGuide(beltVao,beltBuffer);
    beltDirty=true;
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (!atmosphere.Initialize() || !stellarActivity.Initialize(program) || !saturnRings.Initialize() || !wormhole.Initialize()
        || !vegetation.Initialize() || !birds.Initialize() || !mammals.Initialize() || !fish.Initialize() || !oceanPlants.Initialize()
        || !marsRocks.Initialize()) {
        Release();
        return false;
    }
    return true;
}

void StarSystem::UpdatePatch(const glm::dvec3 &direction,double radiusMetres,bool cliffDetail)
{
    const bool reset=patchMesh.Empty() || radiusMetres!=patchRadiusMetres;
    patchGrid.Track(direction,radiusMetres,reset);
    if(reset || patchCliffDetail!=cliffDetail){
        patchMesh.Upload(PlanetTerrain::SurfaceLodVertices(radiusMetres,cliffDetail));
        patchCliffDetail=cliffDetail;
        patchRadiusMetres=radiusMetres;
    }
}

void StarSystem::BindEarthMaps() const {
    glUniform1i(surfaceUniform.earthReliefMap,4);
    glUniform1i(surfaceUniform.earthColorMap,5);
    glUniform1i(surfaceUniform.earthDetailMap,6);
    glUniform1i(surfaceUniform.cityReliefMap,7);
    glUniform1i(surfaceUniform.marsReliefMap,10);
    glUniform1i(surfaceUniform.rockyPlanetPhotoMap,11);
    glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,earthReliefTexture);
    glActiveTexture(GL_TEXTURE5);glBindTexture(GL_TEXTURE_2D,earthColorTexture);
    glActiveTexture(GL_TEXTURE6);glBindTexture(GL_TEXTURE_2D,earthDetailTexture);
    glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,cityReliefTexture);
    glActiveTexture(GL_TEXTURE0+10);glBindTexture(GL_TEXTURE_2D,marsReliefTexture);
    glActiveTexture(GL_TEXTURE0+11);glBindTexture(GL_TEXTURE_2D,marsColorTexture);
    glActiveTexture(GL_TEXTURE0);
}

void StarSystem::Render(float fieldOfView, float aspect, const glm::vec3 &front, const glm::vec3 &up, double seconds,
                        bool photonView, unsigned int wormholeSky,
                        unsigned reflectionSky, bool captureReflectionSky,const Astronaut* player,Wildlife::Scope sync)
{
    if(!captureReflectionSky){
        vegetation.ClearCounts();
        birds.ClearCounts();
        mammals.ClearContacts();
        fish.ClearCount();
        oceanPlants.ClearCount();
        marsRocks.Clear();
        earthWonders.ResetVisibility();
        newYork.ResetVisibility();
        sanFrancisco.ResetVisibility();
    }
    if (!program || planets.empty())
        return;
    if(!InDetailRange())return;
    const int saturnIndex=WormholePhysics::SaturnIndex;
    const bool hasSaturn=solarSystem && static_cast<int>(planets.size())>saturnIndex;
    int descentPlanet=-1;
    float giantVolume=0.f;
    for(int planet=0;planet<static_cast<int>(planets.size());++planet){
        const auto* giant=GiantProfile(planet);
        if(!giant)continue;
        const auto relative=camera-Position(planet,seconds);
        if(glm::length(relative)>giant->RadiusAu()+1200/GiantAtmosphere::kmPerAu)continue;
        const auto pole=RotationDouble(planet,seconds)[1];
        const auto weight=GiantAtmosphere::VolumeWeight(*giant,GiantAtmosphere::AltitudeKm(*giant,relative,pole));
        if(weight>0){descentPlanet=planet;giantVolume=weight;break;}
    }
    const auto immersion=captureReflectionSky?Immersion{}:WaterAtCamera(seconds);
    const float waterDepth=static_cast<float>(immersion.depthMetres);
    const int divePlanet=immersion.planet;
    glDisable(GL_BLEND); // Opaque reflected light writes RGB and zero flare eligibility.
    double clearance = glm::length(camera) - star.radiusSolar * Astronomy::solarRadiusAu;
    int closestSurface=-1;
#ifdef RENDER_ENGINE_DX12
    glm::vec4 raySky(0);
    bool localPackIce=false;
#endif
    for (int planet = 0; planet < static_cast<int>(planets.size()); ++planet)
    {
        const auto delta = camera - Position(planet, seconds);
        const double distance = glm::length(delta);
        if (distance <= 0 || planet==descentPlanet) continue;
        // A distant body cannot set a tighter near plane. Avoid loading maps
        // and evaluating terrain noise for every object on every cube face.
        const double bound=SurfaceBound(planets[planet].radiusEarth*Astronomy::earthRadiusAu);
        if(distance-bound>=std::min(clearance,.1))continue;
        const double altitude=distance-SurfaceRadius(planet,delta/distance,seconds);
        if (altitude >= clearance) continue;
        clearance=altitude;
        closestSurface=planet;
#ifdef RENDER_ENGINE_DX12
        const float height=static_cast<float>(altitude*Astronomy::metresPerAu);
        raySky=glm::vec4(glm::vec3(delta/distance),planets[planet].atmosphere?
            1.f-glm::smoothstep(10000.f,80000.f,height):0.f);
        localPackIce=planets[planet].earthPoles && height<surfaceRayRangeMetres &&
            FrozenRayArea(glm::transpose(RotationDouble(planet,seconds))*(delta/distance),
                planets[planet].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu,PlanetTerrain::ArcticWinter(seconds));
#endif
    }
#ifdef RENDER_ENGINE_DX12
    const bool closeRays=clearance*Astronomy::metresPerAu<180000;
#endif
    const double closestAltitude=clearance; // Before near-plane overrides for landing and giant descent.
    if(descentPlanet>=0)clearance=std::min(clearance,1000.0/Astronomy::metresPerAu);
    if (landed && !captureReflectionSky)
        clearance = 1.0 / Astronomy::metresPerAu;
    const auto projection = glm::perspective(glm::radians(fieldOfView), aspect,
                                             static_cast<float>(std::clamp(clearance * .01, 1e-13, 1e-3)), 20000.0f);
    const auto view = glm::lookAt(glm::vec3(0), front, up);
    const auto vp = projection * view;
    // Sphere test against the four side planes in camera coordinates.
    // Independent passes below still draw rings, atmosphere and orbit guides.
    const glm::dmat3 viewRotation(view);
    const glm::dvec2 scale(projection[0][0],projection[1][1]);
    const auto planeLength=glm::sqrt(scale*scale+1.0);
    const auto outsideView=[&](const glm::dvec3& relative,double bound,double distance){
        const auto eye=viewRotation*relative;
        const auto outside=glm::abs(glm::dvec2(eye))*scale+eye.z;
        return glm::any(glm::greaterThan(outside,planeLength*(bound+distance*2.e-6)));
    };
#ifdef RENDER_ENGINE_DX12
    if(divePlanet>=0)raySky=glm::vec4(glm::vec3(glm::normalize(camera-Position(divePlanet,seconds))),raySky.w);
    const bool rayScene=!captureReflectionSky && (closeRays || player) && NativeDX12::BeginRayScene(
        {vp,glm::vec3(0),glm::normalize(glm::vec3(-camera)),surfaceRayRangeMetres,true,waterDepth,
            oceanReflectionsEnabled,waterRefractionEnabled,raySky,false,localPackIce});
#endif
    int viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    const double pixelsPerRadian=viewport[3]/(2.0*std::tan(glm::radians(static_cast<double>(fieldOfView))*.5));
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    BindEarthMaps();
    glUniformMatrix4fv(surfaceUniform.viewProjection, 1, GL_FALSE, glm::value_ptr(vp));
    glUniform3fv(surfaceUniform.starPosition, 1, glm::value_ptr(glm::vec3(-camera)));
    const float phase=static_cast<float>(std::remainder(seconds,glm::two_pi<double>()));
    glUniform1f(surfaceUniform.phase,phase);
    const auto surfPhase=[&](double rate){return static_cast<float>(std::remainder(seconds*rate,glm::two_pi<double>()));};
    glUniform3f(surfaceUniform.surfPhase,surfPhase(.82),surfPhase(1.31),surfPhase(.46));
    glUniform1i(surfaceUniform.waterRefraction,waterRefractionEnabled);
    glUniform1i(surfaceUniform.earthShoreDetail,earthShoreDetail);
    glUniform1i(surfaceUniform.layeredTerrain,!solarSystem);
    const auto setModel = [&](const glm::mat4 &model) {
        glUniformMatrix4fv(surfaceUniform.model, 1, GL_FALSE, glm::value_ptr(model));
    };
    auto model = glm::translate(glm::mat4(1), glm::vec3(-camera));
    model*=Rotation(-1,seconds);
    model = glm::scale(model, glm::vec3(static_cast<float>(star.radiusSolar * Astronomy::solarRadiusAu)));
    setModel(model);
    glUniform1i(surfaceUniform.bodyKind, 0);
    glUniform1i(surfaceUniform.seabedRendering,false);
    glUniform1i(surfaceUniform.patchEnabled, false);
    glUniform1i(surfaceUniform.patchDrawing, false);
    glUniform1f(surfaceUniform.terrainSeed, static_cast<float>(star.id % 10000));
    glUniform1f(surfaceUniform.temperature, static_cast<float>(star.temperature));
    stellarActivity.RenderCorona(vp,model,static_cast<float>(star.temperature),star.id);
    stellarActivity.BindSurface(star.id,seconds);
    sphereMesh.Draw();
    stellarActivity.Render(vp,model,static_cast<float>(star.temperature),star.id,seconds);
    glm::vec4 earthFlash(0);
    const auto flashUniform=surfaceUniform.weatherLightning;
    glUniform1f(surfaceUniform.terrainRelief,.003f);
    bool sentGiantWeather=false;
    for (int planet = 0; planet < static_cast<int>(planets.size()); ++planet)
    {
        const auto &body = planets[planet];
        if(body.wormhole)continue; // The throat is rendered by null-ray transport, never terrain.
        const bool saturn=hasSaturn && planet==saturnIndex;
        if(planet==descentPlanet && giantVolume>=1.f)continue;
        const auto* giant=GiantProfile(planet);
        const auto center = Position(planet, seconds);
        const auto relative=center-camera;
        const double distance=glm::length(relative);
        const double radius = body.radiusEarth * Astronomy::earthRadiusAu;
        // Nearby surfaces live in the ray geometry. Keep their atmosphere in
        // the environment, with the distant bodies behind it.
        if(captureReflectionSky && distance-radius < surfaceRayRangeMetres/Astronomy::metresPerAu)continue;
        if(radius/glm::max(radius,distance)*pixelsPerRadian<.75)continue;
        // Keep all nearby geometry for secondary rays, including off-screen
        // terrain. At orbital distances allow for float transform round-off.
        const double bound=SurfaceBound(radius);
        const bool distant=distance-bound>surfaceRayRangeMetres/Astronomy::metresPerAu;
        if(distant && outsideView(relative,bound,distance))continue;
        const auto& weather=SampleWeather(planet,seconds);
        weatherUniforms.Upload(weather);
        const auto orientation=RotationDouble(planet,seconds);
        model=glm::translate(glm::mat4(1),glm::vec3(relative))*glm::mat4(glm::mat3(orientation));
        const glm::vec3 axes=giant?glm::vec3(giant->equatorialKm,giant->polarKm,
            giant->equatorialKm)*static_cast<float>(1.0/GiantAtmosphere::kmPerAu):
            glm::vec3(static_cast<float>(radius));
        model = glm::scale(model,axes);
        setModel(model);
        glUniform1i(surfaceUniform.saturnSurface,saturn);
        if(saturn){
            saturnRings.BindSurface(program);
            glUniform1f(surfaceUniform.saturnSunAngularRadius,
                static_cast<float>(Astronomy::solarRadiusAu/glm::length(center)));
        }
        const bool mars=solarSystem && planet==3;
        if(mars && !marsMapsLoaded){
            marsMapsLoaded=true;
            marsReliefTexture=PlanetTerrain::LoadMarsReliefTexture();
            marsColorTexture=AssetManager::LoadTexture(PlanetTerrain::MarsAssetPath("viking-color.jpg").string().c_str());
            if(marsColorTexture){
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            }
            BindEarthMaps();
        }
        glUniform1i(surfaceUniform.marsMapped,mars && marsReliefTexture && marsColorTexture);
        if(body.earthMoon && !lunarMapsLoaded){
            lunarMapsLoaded=true;
            lunarReliefTexture=PlanetTerrain::LoadMoonReliefTexture();
            lunarColorTexture=AssetManager::LoadTexture(PlanetTerrain::MoonAssetPath("lroc.jpg").string().c_str());
            if(lunarColorTexture){
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            }
            BindEarthMaps();
        }
        const bool lunar=body.earthMoon && lunarReliefTexture && lunarColorTexture;
        glUniform1i(surfaceUniform.lunarMapped,lunar);
        if(lunar){
            const glm::vec3 earthOffset(Position(body.parent,seconds)-center);
            glUniform3fv(surfaceUniform.earthFromMoon,1,glm::value_ptr(earthOffset));
        }
        const bool mercury=solarSystem && planet==0;
        if(mercury && !mercuryMapLoaded){
            mercuryMapLoaded=true;
            mercuryColorTexture=AssetManager::LoadTexture(PlanetTerrain::MercuryAssetPath("messenger-mosaic.jpg").string().c_str());
            if(mercuryColorTexture){
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            }
            BindEarthMaps();
        }
        glUniform1i(surfaceUniform.mercuryMapped,mercury && mercuryColorTexture);
        if(body.gas){
            const int style=solarSystem?(planet==4?1:planet==6?2:planet==7?3:0):(body.massEarth>55?4:5);
            glUniform1i(surfaceUniform.giantCloudStyle,style);
            if(!sentGiantWeather){
                glUniform2f(surfaceUniform.giantWeather,
                    static_cast<float>(std::remainder(seconds/140000,glm::two_pi<double>())),
                    -2.4f+static_cast<float>(std::remainder(seconds/300000000,glm::two_pi<double>())));
                sentGiantWeather=true;
            }
        }
        const bool seabed=planet==divePlanet;
        float groundRain=0;
        if(body.HasSurfaceLiquid() && body.atmosphere && weatherEnabled && earthCloudsEnabled
            && weather.parameters.w>0 && !seabed && !captureReflectionSky){
            const auto storm=PlanetWeather::ConditionsAtView(weather,-relative,radius,orientation,seconds);
            groundRain=storm.rain;
            if(body.earthPoles)earthFlash=glm::vec4(glm::vec3(orientation*glm::dvec3(storm.bolt)),storm.flash);
#ifdef RENDER_ENGINE_DX12
            if(body.earthPoles && rayScene && earthFlash.w>.008f){
                NativeDX12::SetRayWeatherLight({glm::vec4(glm::vec3(earthFlash),1341.6408f),glm::vec4(0,0,0,16000),
                    glm::vec4(glm::vec3(.69f,.80f,1.f)*earthFlash.w,16e6f*glm::pi<float>())});
                earthFlash=glm::vec4(0); // The ray pass handles occlusion and applies this flash once.
            }
#endif
        }
        glUniform1f(surfaceUniform.groundRain,groundRain);
        const glm::vec4 surfaceFlash=body.earthPoles?earthFlash:glm::vec4(0);
        glUniform4fv(flashUniform,1,glm::value_ptr(surfaceFlash));
        glUniform1i(surfaceUniform.seabedRendering,seabed);
        glUniform1f(surfaceUniform.bodyRadiusKm,static_cast<float>(radius*Astronomy::metresPerAu/1000));
        glUniform1i(surfaceUniform.bodyKind, body.gas ? 2 : 1);
        const auto scattering=solarSystem && planet==1?Atmosphere::Scattering::Venus:
            solarSystem && planet==3?Atmosphere::Scattering::Mars:Atmosphere::Scattering::Stellar;
        glUniform1i(surfaceUniform.surfaceSunModel,
            body.atmosphere && !body.gas?Atmosphere::SurfaceSunModel(scattering):0);
        glUniform1f(surfaceUniform.surfaceAirDensity,body.AtmosphericDensity(solarSystem));
        glUniform1i(surfaceUniform.surfacePalette,static_cast<int>(body.palette));
        glUniform1i(surfaceUniform.lifeBearing,body.HasMulticellularLife());
        glUniform1f(surfaceUniform.temperature,static_cast<float>(body.temperature));
        glUniform1f(surfaceUniform.terrainSeed, static_cast<float>(body.seed));
        glUniform1f(surfaceUniform.seaLevel, body.seaLevel);
        const float arcticWinter=body.earthPoles?PlanetTerrain::ArcticWinter(seconds):0;
        glUniform1i(surfaceUniform.earthPoles,body.earthPoles);
        if(body.earthPoles && !earthMapsLoaded){
            earthMapsLoaded=true;
            earthReliefTexture=PlanetTerrain::LoadEarthReliefTexture();
            cityReliefTexture=PlanetTerrain::LoadCityReliefTexture();
            const auto path=PlanetTerrain::EarthAssetPath("earth-color.jpg");
            earthColorTexture=AssetManager::LoadTexture(path.string().c_str());
            if(earthColorTexture){
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            }
            BindEarthMaps();
        }
        glUniform1i(surfaceUniform.earthMapped,body.earthPoles && earthReliefTexture!=0);
        glUniform1f(surfaceUniform.arcticWinter,arcticWinter);
        glUniform1f(surfaceUniform.waterWaveHeight,
                    static_cast<float>(2.0 / (body.radiusEarth * 6371000.0)));
        glUniform3fv(surfaceUniform.albedo, 1, glm::value_ptr(body.color));
        const auto cameraRadial=distance>0?-relative/distance:glm::dvec3(0,1,0);
        const auto localDirection=glm::transpose(orientation)*cameraRadial;
        // Both city atlases use unit 7. Only the nearest city needs the local terrain overlay.
        const bool sf=body.earthPoles && glm::distance(localDirection,NewYorkCity::Frame(NewYorkCity::City::SanFrancisco)[1])<.04;
        if(sf && !sfReliefTexture && NewYorkCity::HasCity(NewYorkCity::City::SanFrancisco))
            sfReliefTexture=PlanetTerrain::LoadCityReliefTexture(true);
        const auto cityTexture=sf?sfReliefTexture:cityReliefTexture;
        glUniform1i(surfaceUniform.cityMapped,body.earthPoles && cityTexture!=0);
        if(body.earthPoles && cityTexture){
            const auto b=sf?NewYorkCity::sfBounds:NewYorkCity::reliefBounds;
            glUniform4f(surfaceUniform.cityExtent,float(b.x),float(b.y),float(b.z-b.x),float(b.w-b.y));
            glActiveTexture(GL_TEXTURE7);glBindTexture(GL_TEXTURE_2D,cityTexture);glActiveTexture(GL_TEXTURE0);
        }
        // Exact terrain height only controls local patches, fine detail and
        // nearby ray geometry. Reuse the near-plane sample for the local body.
        double groundClearance=(planet==closestSurface?closestAltitude:
            distance-(distant?radius:SurfaceRadius(planet,cameraRadial,seconds)))*Astronomy::metresPerAu;
        const bool patch = !body.gas && groundClearance<20000.0;
        Astronaut::BindShadows(suitShadowUniforms,planet==landedPlanet?player:nullptr,atmosphere.shadowQuality);
        if(seabed)groundClearance=WaterDepth(planet,glm::vec3(localDirection),seconds)-waterDepth;
        glUniform1f(surfaceUniform.groundClearanceMetres,static_cast<float>(std::max(0.0,groundClearance)));
        const bool detail=patch && body.earthPoles && earthReliefTexture;
        glUniform1i(surfaceUniform.earthDetailed,detail);
        if(detail){
            PlanetTerrain::BindEarthReliefDetail(glm::vec3(localDirection),earthDetailTexture,earthDetailOrigin);
            glUniform2f(surfaceUniform.earthDetailOffset,float(earthDetailOrigin.x),float(earthDetailOrigin.y));
        }
        int cavityCount=0;
        glUniform1i(surfaceUniform.patchEnabled, patch);
        glUniform1i(surfaceUniform.patchDrawing, false);
        if (patch)
        {
            const double metres=radius*Astronomy::metresPerAu;
            UpdatePatch(localDirection,metres,body.earthPoles && CoastalRelief::Nearby(localDirection,patchCliffDetail?3700:3500));
            const auto patchDirection=patchGrid.anchor;
            float elevation=mars?static_cast<float>(PlanetTerrain::MarsElevationMetres(patchDirection)/metres)
                :lunar?static_cast<float>(PlanetTerrain::MoonElevationMetres(patchDirection)/metres)
                :PlanetTerrain::SurfaceElevation(glm::vec3(patchDirection),body.seed,
                phase,body.seaLevel,.003f,static_cast<float>(2/metres),
                false,seabed?nullptr:&weather,body.earthPoles,arcticWinter,!solarSystem);
            if(seabed)elevation-=static_cast<float>(WaterDepth(planet,glm::vec3(patchDirection),seconds)/metres);
            cavityCount=patchUniforms.Upload(patchGrid,orientation,relative,metres,elevation,
                EarthExcavation::Local({SystemId(),planet}),detail);
        }
        if(lunar){
            glActiveTexture(GL_TEXTURE0+10);glBindTexture(GL_TEXTURE_2D,lunarReliefTexture);
            glActiveTexture(GL_TEXTURE0+11);glBindTexture(GL_TEXTURE_2D,lunarColorTexture);
            glActiveTexture(GL_TEXTURE0);
        }else if(mercury && mercuryColorTexture){
            glActiveTexture(GL_TEXTURE0+11);
            glBindTexture(GL_TEXTURE_2D,mercuryColorTexture);
            glActiveTexture(GL_TEXTURE0);
        }
#ifdef RENDER_ENGINE_DX12
        const bool rayBody=rayScene && groundClearance<surfaceRayRangeMetres && !body.gas;
        const bool frozenRayArea=rayBody && body.earthPoles &&
            FrozenRayArea(localDirection,radius*Astronomy::metresPerAu,arcticWinter);
        const bool traceWater=!seabed && body.HasSurfaceLiquid() && !frozenRayArea;
        glUniform1i(surfaceUniform.rayCaptureLiquid,rayBody && traceWater);
        const float transport=frozenRayArea || body.palette==Planet::Palette::Ice?.19f:
            body.earthPoles?.035f:body.palette==Planet::Palette::Climate && !mars?.024f:.008f;
        const NativeDX12::RayMaterial raySurface{NativeDX12::RayKind::Surface,NativeDX12::RaySpace::RelativeAu,
            body.color,0.f,true,traceWater,transport,frozenRayArea?.44f:mars?.97f:.89f};
        if(rayBody && !patch)NativeDX12::SetRayMaterial(raySurface);
#endif
        sphereMesh.Draw();
#ifdef RENDER_ENGINE_DX12
        if(rayBody && !patch)NativeDX12::SetRayMaterial({});
#endif
        if (patch)
        {
            glUniform1i(surfaceUniform.patchDrawing, true);
#ifdef RENDER_ENGINE_DX12
            if(rayBody)NativeDX12::SetRayMaterial(raySurface);
#endif
            patchMesh.Draw();
#ifdef RENDER_ENGINE_DX12
            if(rayBody && traceWater && waterRefractionEnabled){
                glUniform1i(surfaceUniform.seabedRendering,true);
                NativeDX12::SetRayMaterial({NativeDX12::RayKind::Bottom,NativeDX12::RaySpace::RelativeAu,{.27f,.31f,.21f},0},true);
                patchMesh.Draw();
                glUniform1i(surfaceUniform.seabedRendering,false);
            }
            if(rayBody)NativeDX12::SetRayMaterial({});
#endif
            patchUniforms.DrawInteriors(caveMesh,cavityCount);
            glUniform1i(surfaceUniform.patchDrawing,false);
        }
        if(lunar || (mercury && mercuryColorTexture)){
            glActiveTexture(GL_TEXTURE0+10);glBindTexture(GL_TEXTURE_2D,marsReliefTexture);
            glActiveTexture(GL_TEXTURE0+11);
            glBindTexture(GL_TEXTURE_2D,marsColorTexture);
            glActiveTexture(GL_TEXTURE0);
        }
    }
    glUniform1i(surfaceUniform.patchEnabled, false);
    glUniform1i(surfaceUniform.bodyKind, 3);
    setModel(glm::mat4(1));
    const auto drawLines = [&](const std::vector<glm::vec3> &vertices, GLenum mode, const glm::vec3 &color,
                               float size) {
        glBindVertexArray(lineVao);
        glBindBuffer(GL_ARRAY_BUFFER, lineBuffer);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_DYNAMIC_DRAW);
        glUniform3fv(surfaceUniform.albedo, 1, glm::value_ptr(color));
        glPointSize(size);
        glDrawArrays(mode, 0, static_cast<int>(vertices.size()));
    };
    if(!captureReflectionSky)CacheAsteroids(seconds);
    if (photonView)
    {
        std::vector<glm::vec3> packets;
        packets.reserve(8*(planets.size()+1)+4*cachedAsteroids.size());
        for (int body = -1; body < static_cast<int>(planets.size()); ++body)
        {
            const auto source = Position(body, seconds);
            const double duration = std::max(.001, glm::length(source - photonDetector) / Astronomy::lightSpeedAu);
            for (int point = 0; point < 8; ++point)
            {
                const double fraction = std::fmod(seconds / duration + point / 8.0, 1.0);
                packets.push_back(glm::vec3(glm::mix(source, photonDetector, fraction) - camera));
            }
        }
        for (const auto& source:cachedAsteroids) {
            const double duration=std::max(.001,glm::length(source-photonDetector)/Astronomy::lightSpeedAu);
            for (int point=0;point<4;++point) {
                const double fraction=std::fmod(seconds/duration+point/4.0,1.0);
                packets.push_back(glm::vec3(glm::mix(source,photonDetector,fraction)-camera));
            }
        }
        drawLines(packets, GL_POINTS, glm::vec3(.3f, .7f, 1), 3);
    }
    glBindVertexArray(0);
    if(hasSaturn){
        const auto saturn=Position(saturnIndex,seconds);
        const auto relative=saturn-camera;
        // The rings can extend into view while Saturn itself is off-screen.
        // Keep a kilometre of clearance for the local ice-particle patch.
        constexpr double extent=(SaturnRings::outerRadiusKm+1.)*1000/Astronomy::metresPerAu;
        if(!outsideView(relative,extent,glm::length(relative)))
            saturnRings.Render(vp,relative,RotationDouble(saturnIndex,seconds),-saturn,
                Astronomy::solarGravityAu*planets[saturnIndex].massEarth/332946.0487,seconds);
    }
    if(solarSystem && !captureReflectionSky && planets.size()>3 && marsReliefTexture && marsColorTexture){
        const auto center=Position(3,seconds);
        const auto rotation=RotationDouble(3,seconds);
        marsRocks.Render(vp,rotation,glm::transpose(rotation)*(camera-center)*Astronomy::metresPerAu,
            planets[3].radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu,front,glm::vec3(glm::normalize(-center)),player);
    }
    int livingPlanet=divePlanet;double livingClearance=std::numeric_limits<double>::max();
    if(!captureReflectionSky && (vegetationEnabled || birdsEnabled || fishEnabled) && divePlanet<0)for(int planet=0;planet<static_cast<int>(planets.size());++planet){
        const auto& body=planets[planet];if(!body.HasMulticellularLife() || body.gas || body.wormhole)continue;
        const double clearance=std::abs(glm::length(Position(planet,seconds)-camera)-body.radiusEarth*Astronomy::earthRadiusAu);
        if(clearance<livingClearance){livingClearance=clearance;livingPlanet=planet;}
    }
    if(!captureReflectionSky && livingPlanet>=0 && planets[livingPlanet].HasMulticellularLife()){
        sync.body=livingPlanet;
        if(livingPlanet!=wildlifePlanet){birds.Reset();fish.Reset();mammals.Reset();wildlifePlanet=livingPlanet;}
        const auto& body=planets[livingPlanet];
        const auto centre=Position(livingPlanet,seconds);
        const auto light=glm::normalize(glm::vec3(-centre));
        const auto rotation=RotationDouble(livingPlanet,seconds);
        const auto& weather=SampleWeather(livingPlanet,seconds);
        const auto radiusMetres=body.radiusEarth*Astronomy::earthRadiusAu*Astronomy::metresPerAu;
        const auto localCamera=glm::transpose(rotation)*(camera-centre)*Astronomy::metresPerAu;
        const bool urban=body.earthPoles && UrbanArea(localCamera,radiusMetres);
        if(body.atmosphere && divePlanet<0 && !urban)
            mammals.Render(body.seed,radiusMetres,body.temperature,body.seaLevel,
                float(9.81*body.massEarth/(body.radiusEarth*body.radiusEarth)),body.earthPoles,!solarSystem,
                rotation,camera-centre,vp,light,seconds,
                PlanetWeather::SurfaceWind(weather,glm::vec3(glm::normalize(glm::transpose(rotation)*(camera-centre)))));
        else mammals.Drop();
        if(birdsEnabled && body.atmosphere && divePlanet<0)
            birds.Render({body.seed,radiusMetres,body.temperature,body.seaLevel,body.earthPoles,!solarSystem},
                rotation,camera-centre,vp,light,seconds,weather,sync);
        if(fishEnabled && body.HasSurfaceLiquid() && (divePlanet>=0 || livingClearance*Astronomy::metresPerAu<7300)){
            const auto delta=camera-centre;
            const auto radial=glm::normalize(delta);
            const auto local=glm::vec3(glm::transpose(rotation)*radial);
            double waterRadius=body.earthPoles?radiusMetres:radiusMetres*(1+body.seaLevel*.003);
            if(divePlanet>=0)waterRadius=glm::length(delta)*Astronomy::metresPerAu+waterDepth;
            else if(WaterDepth(livingPlanet,local,seconds)>0)
                waterRadius=SurfaceRadius(livingPlanet,radial,seconds)*Astronomy::metresPerAu;
            const bool earthOcean=body.earthPoles && PlanetTerrain::EarthGeography(local,false).y>.5f;
            // Use mean sea level for a shared cell, independent of the wave under each camera.
            if(sync.view && !body.earthPoles)waterRadius=radiusMetres*(1+body.seaLevel*.003);
            if(sync.view && earthOcean)waterRadius=radiusMetres;
            fish.Render(vp,rotation,delta,waterRadius,light,seconds,body.seed,divePlanet>=0,earthOcean,
                [&](const glm::vec3& direction){return WaterDepth(livingPlanet,direction,seconds);},sync);
        }
        // The opaque wildlife passes rebuild nearby bodies before frustum
        // culling. Use this frame's poses only, excluding rocks and plants.
        if(vegetationEnabled){
            mammals.PressPlants(grassPressure,livingPlanet);
            birds.PressPlants(grassPressure,livingPlanet);
            fish.PressPlants(grassPressure,livingPlanet);
        }
        grassPressure.Prepare(livingPlanet,localCamera);
        if(body.earthPoles && divePlanet>=0 && waterDepth<80.0f && earthReliefTexture)
            oceanPlants.Render(vp,rotation,camera-centre,light,front,radiusMetres,body.seed,seconds,weather,
                vegetationEnabled && waterDepth<44.0f,grassPressure);
        if(vegetationEnabled && divePlanet<0 && !urban){
            vegetation.SetSunlight(light);
            vegetation.Render({body.seed,radiusMetres,body.temperature,body.seaLevel,body.HasMulticellularLife(),body.earthPoles},
                rotation,centre-camera,vp,front,seconds,weather,body.earthPoles?earthFlash:glm::vec4(0),
                body.AtmosphericDensity(solarSystem),EarthExcavation::Local({SystemId(),livingPlanet}),grassPressure);
        }
    }
    if(solarSystem && !captureReflectionSky && planets.size()>2 && planets[2].earthPoles){
        constexpr int earth=2;
        const auto centre=Position(earth,seconds);
        const auto rotation=RotationDouble(earth,seconds);
        const auto offset=centre-camera;
        const auto radius=planets[earth].radiusEarth*Astronomy::earthRadiusAu;
        const glm::vec3 sunlight(glm::normalize(-centre));
        earthWonders.Render(vp,rotation,offset,radius,sunlight,divePlanet==earth,earthFlash);
        newYork.Render(vp,rotation,offset,radius,sunlight,earthFlash,atmosphere.reducedFlightDetail);
        sanFrancisco.Render(vp,rotation,offset,radius,sunlight,earthFlash,atmosphere.reducedFlightDetail);
    }
    ExplorerExhaust::View foregroundExhaust;
    if(player && !captureReflectionSky){
        // Keep nearby explorers inside the frustum even in deep space, where
        // the planetary near plane may be thousands of kilometres away.
        const auto suitProjection=glm::perspective(glm::radians(fieldOfView),aspect,
            float(.04/Astronomy::metresPerAu),20000.f);
        // Keep the signed distance above the surface too. An observer can
        // be dry while the lower part of a nearby canopy is underwater.
        glm::vec4 waterPlane(0);
        if(divePlanet>=0){
            waterPlane=glm::vec4(glm::vec3(glm::normalize(camera-Position(divePlanet,seconds))),waterDepth);
        }else if(closestSurface>=0 && closestAltitude*Astronomy::metresPerAu<180. &&
                 planets[closestSurface].HasSurfaceLiquid()){
            const auto radial=glm::normalize(camera-Position(closestSurface,seconds));
            const auto local=glm::vec3(glm::transpose(RotationDouble(closestSurface,seconds))*radial);
            if(WaterDepth(closestSurface,local,seconds)>.4)
                waterPlane=glm::vec4(glm::vec3(radial),float(-closestAltitude*Astronomy::metresPerAu));
        }
        player->Draw(suitProjection*view,glm::vec3(glm::normalize(-camera)),-1.,&foregroundExhaust,waterPlane);
    }
#ifdef RENDER_ENGINE_DX12
    if(rayScene)NativeDX12::ResolveRayScene(reflectionSky);
#endif
    for (int planet = 0; planet < static_cast<int>(planets.size()); ++planet)
    {
        if(planet==divePlanet)continue;
        const auto& body=planets[planet];
        const bool reflectOcean=!captureReflectionSky && oceanReflectionsEnabled && body.HasSurfaceLiquid();
        if(!body.atmosphere && !reflectOcean)continue;
        const auto relative = Position(planet, seconds) - camera;
        const auto* giant=GiantProfile(planet);
        const double radius=giant?giant->RadiusAu():body.radiusEarth*Astronomy::earthRadiusAu;
        const double distance=glm::length(relative);
        if(!body.atmosphere && distance>=radius*1.32f)continue;
        const auto coverage=Atmosphere::Project(vp,relative,distance,radius,viewport);
        if(!coverage.Visible())continue;
        const auto& weather=SampleWeather(planet,seconds);
        if(giant){
            if(weather.auroraAxis.w>0 || planet==descentPlanet){
                atmosphere.Render(vp,glm::dvec3(0),relative,radius,
                    true,glm::vec3(-camera),false,seconds,RotationDouble(planet,seconds),false,1,&weather,glm::vec2(0),
                    false,true,0,captureReflectionSky,Atmosphere::Scattering::Standard,9.80665f,giant,1,&coverage);
            }
            continue;
        }
        const auto scattering=body.earthPoles?Atmosphere::EarthScattering(distance):
            solarSystem && planet==1?Atmosphere::Scattering::Venus:
            solarSystem && planet==3?Atmosphere::Scattering::Mars:Atmosphere::Scattering::Stellar;
        const bool clouds=body.HasSurfaceLiquid() && weatherEnabled && earthCloudsEnabled && weather.parameters.w>0;
        atmosphere.Render(vp,glm::dvec3(0),relative,radius,true,
                          glm::vec3(-camera),clouds,seconds,RotationDouble(planet,seconds),
                          reflectOcean,1,&weather,glm::vec2(0),false,body.atmosphere,0,captureReflectionSky,scattering,
                          static_cast<float>(9.80665*body.massEarth/(body.radiusEarth*body.radiusEarth)),nullptr,body.AtmosphericDensity(solarSystem),&coverage);
    }
    if(!captureReflectionSky && wormholeSky)
        for(int body=0;body<static_cast<int>(planets.size());++body)
            if(planets[body].wormhole)wormhole.Render(vp,Position(body,seconds)-camera,
                planets[body].radiusEarth*Astronomy::earthRadiusAu,wormholeSky,wormholeSkyCache.Texture());
    if(player && !captureReflectionSky)player->DrawForegroundExhaust(foregroundExhaust);
    if(!captureReflectionSky && divePlanet>=0){
        const auto& body=planets[divePlanet];
        const auto center=Position(divePlanet,seconds);
        const auto rotation=RotationDouble(divePlanet,seconds);
        const auto& weather=SampleWeather(divePlanet,seconds);
        const bool clouds=body.atmosphere && weatherEnabled && earthCloudsEnabled;
        atmosphere.Render(vp,glm::dvec3(0),center-camera,body.radiusEarth*Astronomy::earthRadiusAu,true,
            glm::vec3(-camera),clouds,seconds,rotation,false,1,&weather,glm::vec2(0),false,true,waterDepth,false,
            body.atmosphere?Atmosphere::Scattering::Stellar:Atmosphere::Scattering::Standard);
    }
    glBindVertexArray(0);
}

#ifdef RENDER_ENGINE_DX12
bool StarSystem::HasLocalReflectionReceivers(double seconds) const {
    if(!oceanReflectionsEnabled || !InDetailRange() || DepthBelowWater()>0)return false;
    for(int planet=0;planet<static_cast<int>(planets.size());++planet){
        const auto& body=planets[planet];
        if(body.gas || body.wormhole)continue;
        const auto offset=camera-Position(planet,seconds);
        const double distance=glm::length(offset),radius=body.radiusEarth*Astronomy::earthRadiusAu;
        if(distance<=0 || distance-radius>=145000.0/Astronomy::metresPerAu)continue;
        if(body.earthPoles && FrozenRayArea(glm::transpose(RotationDouble(planet,seconds))*(offset/distance),
            radius*Astronomy::metresPerAu,PlanetTerrain::ArcticWinter(seconds)))continue;
        return true;
    }
    return false;
}
#endif

void StarSystem::CacheAsteroids(double seconds){
    if(asteroids.empty() || (cachedAsteroids.size()==asteroids.size() && std::isfinite(cachedAsteroidTime)
        && std::abs(seconds-cachedAsteroidTime)<300))return;
    cachedAsteroids.clear();cachedAsteroids.reserve(asteroids.size());
    beltDirty=true;
    for(const auto& orbit:asteroids) {
        const auto p=OrbitalMechanics::PositionAtTimeDouble(orbit,Astronomy::solarGravityAu*star.massSolar,seconds);
        cachedAsteroids.push_back({p.x,p.z,-p.y});
    }
    cachedAsteroidTime=seconds;
}

void StarSystem::PrepareOrbitPaths(){
    constexpr int segments=256;
    auto& vertices=pendingOrbitVertices;
    vertices.clear();
    orbitPathRanges.clear();
    vertices.reserve(planets.size()*segments*2);
    const auto append=[&](const glm::dvec3& point,float parentSlot){
        const glm::vec3 high(point);
        vertices.push_back({high,glm::vec3(point-glm::dvec3(high)),parentSlot});
    };
    for(int parent=-1;parent<static_cast<int>(planets.size());++parent){
        const int first=static_cast<int>(vertices.size());
        const float slot=static_cast<float>(orbitPathRanges.size()%orbitParentsPerDraw);
        for(int planet=0;planet<static_cast<int>(planets.size());++planet){
            const auto& body=planets[planet];
            if(body.parent!=parent)continue;
            const double period=glm::two_pi<double>()/OrbitalMechanics::MeanMotion(GravityFor(planet),body.orbit.semiMajorAxis);
            auto previous=RelativePosition(planet,0);
            for(int step=1;step<=segments;++step){
                const auto next=RelativePosition(planet,period*step/segments);
                append(previous,slot);append(next,slot);
                previous=next;
            }
        }
        const int count=static_cast<int>(vertices.size())-first;
        if(count)orbitPathRanges.push_back({parent,first,count});
    }
}

void StarSystem::BuildOrbitPaths(){
    if(pendingOrbitVertices.empty())PrepareOrbitPaths();
    glBindBuffer(GL_ARRAY_BUFFER,orbitPathBuffer);
    glBufferData(GL_ARRAY_BUFFER,pendingOrbitVertices.size()*sizeof(OrbitPathVertex),pendingOrbitVertices.data(),GL_STATIC_DRAW);
    pendingOrbitVertices.clear();
    ++orbitPathBuilds;
}

void StarSystem::RenderOverlays(float fieldOfView,float aspect,const glm::vec3& front,const glm::vec3& up,
                                double seconds,bool trajectories,bool showSelection,int lensProfile,unsigned sceneDepth){
    drawnAsteroidMarkers=0;
    if(!guideProgram || !sceneDepth || planets.empty() || !InDetailRange() || WaterAtCamera(seconds).planet>=0)return;
    // UI guides must not erase a subpixel stellar emitter, enter exposure
    // metering, or appear as opaque geometry in screen-space reflections.
    const bool depth=glIsEnabled(GL_DEPTH_TEST),blend=glIsEnabled(GL_BLEND);
    GLboolean depthMask;glGetBooleanv(GL_DEPTH_WRITEMASK,&depthMask);
    GLint src,dst,srcA,dstA;glGetIntegerv(GL_BLEND_SRC_RGB,&src);glGetIntegerv(GL_BLEND_DST_RGB,&dst);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcA);glGetIntegerv(GL_BLEND_DST_ALPHA,&dstA);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFuncSeparate(GL_ONE,GL_ONE,GL_ZERO,GL_ONE);glDepthMask(GL_FALSE);
    const auto vp=glm::perspective(glm::radians(fieldOfView),aspect,.001f,20000.f)*glm::lookAt(glm::vec3(0),front,up);
    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT,viewport);
    glUseProgram(guideProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,sceneDepth);
    glUniform1i(guideUniform.sceneDepth,0);
    glUniform2f(guideUniform.inverseViewport,1.f/viewport[2],1.f/viewport[3]);
    lensProfile=glm::clamp(lensProfile,0,LensCalibration::profileCount-1);const auto& lens=LensCalibration::profiles[lensProfile];
    const float zoom=std::tan(glm::radians(fieldOfView*.5f))/std::tan(glm::radians(LensCalibration::FieldOfView(lensProfile,aspect)*.5f));
    glUniform1i(guideUniform.reticle,false);
    glUniform1i(guideUniform.distortionModel,lens.distortionModel);
    glUniform3fv(guideUniform.distortion,1,glm::value_ptr(lens.distortion));
    glUniform2f(guideUniform.sensorScale,1.5f*zoom,1.5f/aspect*zoom);
    glUniformMatrix4fv(guideUniform.viewProjection,1,GL_FALSE,glm::value_ptr(vp));
    const auto drawLines=[&](const std::vector<glm::vec3>& vertices,GLenum mode,const glm::vec3& color,float size){
        glBindVertexArray(lineVao);glBindBuffer(GL_ARRAY_BUFFER,lineBuffer);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(glm::vec3),vertices.data(),GL_DYNAMIC_DRAW);
        glUniform3fv(guideUniform.albedo,1,glm::value_ptr(color));glPointSize(size);
        glDrawArrays(mode,0,static_cast<int>(vertices.size()));
    };
    guideVertices.clear();
    guideVertices.reserve(std::max<size_t>(planets.size(),8));
    for(int planet=0;planet<static_cast<int>(planets.size());++planet)
        if(!planets[planet].wormhole)guideVertices.push_back(glm::vec3(Position(planet,seconds)-camera));
    drawLines(guideVertices,GL_POINTS,glm::vec3(.15f,.45f,.65f),3);
    if(!cachedAsteroids.empty()){
        // The belt moves only on its orbital update. Reuse GPU positions
        // between updates and subtract a split-precision camera in the shader.
        glBindVertexArray(beltVao);
        if(beltDirty){
            std::vector<OrbitPathVertex> points;points.reserve(cachedAsteroids.size());
            for(const auto& p:cachedAsteroids){
                glm::vec3 high(p);
                points.push_back({high,glm::vec3(p-glm::dvec3(high)),0});
            }
            glBindBuffer(GL_ARRAY_BUFFER,beltBuffer);
            glBufferData(GL_ARRAY_BUFFER,points.size()*sizeof(OrbitPathVertex),points.data(),GL_STATIC_DRAW);
            beltDirty=false;
        }
        const glm::vec3 high(-camera),low(-camera-glm::dvec3(high));
        glUniform3fv(guideUniform.orbitOriginHigh,1,glm::value_ptr(high));
        glUniform3fv(guideUniform.orbitOriginLow,1,glm::value_ptr(low));
        glUniform1i(guideUniform.orbitPath,true);
        glUniform3f(guideUniform.albedo,.13f,.10f,.07f);
        glPointSize(1);
        glDrawArrays(GL_POINTS,0,static_cast<int>(cachedAsteroids.size()));
        glUniform1i(guideUniform.orbitPath,false);
        drawnAsteroidMarkers=cachedAsteroids.size();
    }
    if(trajectories){
        if(orbitPathRanges.empty() || !pendingOrbitVertices.empty())BuildOrbitPaths();
        glUniform1i(guideUniform.orbitPath,true);
        glUniform3f(guideUniform.albedo,.035f,.12f,.18f);
        const auto highLocation=guideUniform.orbitOriginHigh;
        const auto lowLocation=guideUniform.orbitOriginLow;
        glBindVertexArray(orbitPathVao);
        std::array<glm::vec3,orbitParentsPerDraw> high,low;
        for(size_t batch=0;batch<orbitPathRanges.size();batch+=orbitParentsPerDraw){
            const int parents=static_cast<int>(std::min(orbitPathRanges.size()-batch,size_t(orbitParentsPerDraw)));
            for(int i=0;i<parents;++i){
                const auto offset=Position(orbitPathRanges[batch+i].parent,seconds)-camera;
                high[i]=glm::vec3(offset);
                low[i]=glm::vec3(offset-glm::dvec3(high[i]));
            }
            glUniform3fv(highLocation,parents,glm::value_ptr(high[0]));
            glUniform3fv(lowLocation,parents,glm::value_ptr(low[0]));
            const int first=orbitPathRanges[batch].first;
            const auto& last=orbitPathRanges[batch+parents-1];
            glDrawArrays(GL_LINES,first,last.first+last.count-first);
        }
        glUniform1i(guideUniform.orbitPath,false);
    }
    const auto clip = vp * glm::vec4(glm::vec3(Position(selected, seconds) - camera), 1);
    if (showSelection && HasSelection() && clip.w > 0)
    {
        const auto position = glm::vec2(clip) / clip.w;
        if (std::abs(position.x) < 1 && std::abs(position.y) < 1)
        {
            glUniform1i(guideUniform.reticle,true);
            guideVertices.clear();
            for (int sign : {-1, 1})
            {
                guideVertices.push_back({position.x + sign * .006f, position.y, 0});
                guideVertices.push_back({position.x + sign * .020f, position.y, 0});
                guideVertices.push_back({position.x, position.y + sign * .006f * aspect, 0});
                guideVertices.push_back({position.x, position.y + sign * .020f * aspect, 0});
            }
            drawLines(guideVertices, GL_LINES, glm::vec3(.2f, 1, .75f), 1);
        }
    }
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D,0);
    glDepthMask(depthMask);if(depth)glEnable(GL_DEPTH_TEST);
    glBlendFuncSeparate(src,dst,srcA,dstA);if(!blend)glDisable(GL_BLEND);
}

void StarSystem::Release()
{
    for(auto texture:{earthReliefTexture,earthColorTexture,earthDetailTexture,cityReliefTexture,marsReliefTexture,marsColorTexture,mercuryColorTexture})if(texture)glDeleteTextures(1,&texture);
    if(lunarColorTexture)glDeleteTextures(1,&lunarColorTexture);
    if(lunarReliefTexture)glDeleteTextures(1,&lunarReliefTexture);
    lunarColorTexture=lunarReliefTexture=0;lunarMapsLoaded=false;
    mercuryColorTexture=0;mercuryMapLoaded=false;
    if(sfReliefTexture)glDeleteTextures(1,&sfReliefTexture);
    earthReliefTexture=earthColorTexture=earthDetailTexture=cityReliefTexture=sfReliefTexture=0;
    earthMapsLoaded=marsMapsLoaded=false;
    marsReliefTexture=marsColorTexture=0;
    wormholeSkyCache.Release();
    earthWonders.Release();
    newYork.Release();
    sanFrancisco.Release();
    vegetation.Release();
    birds.Release();
    mammals.Release();
    fish.Release();
    oceanPlants.Release();
    marsRocks.Release();
    wormhole.Release();
    saturnRings.Release();
    stellarActivity.Release();
    atmosphere.Release();
    if (program)
        glDeleteProgram(program);
    if (guideProgram)
        glDeleteProgram(guideProgram);
    guideProgram=0;
    sphereMesh.Release();
    patchMesh.Release();
    caveMesh.Release();
    for (auto vao : {lineVao, orbitPathVao, beltVao})
        if (vao)
            glDeleteVertexArrays(1, &vao);
    for (auto buffer : {lineBuffer, orbitPathBuffer, beltBuffer})
        if (buffer)
            glDeleteBuffers(1, &buffer);
    program = lineVao = lineBuffer = 0;
    orbitPathVao=orbitPathBuffer=beltVao=beltBuffer=0;orbitPathRanges.clear();
}

// Navigation needs the fixed orbital elements, not a rendered asteroid belt.
// A separate catalogue per thread keeps orbital samples local to each reader.
const StarSystem& StarSystem::SolarCatalogue(){
    static thread_local const auto model=[]{
        auto solar=std::make_unique<StarSystem>();
        solar->LoadSolarSystem(false);
        return solar;
    }();
    return *model;
}

glm::dvec3 StarSystem::SaturnWormholePosition(double seconds) {
    const auto& solar=SolarCatalogue();
    static const int mouth=[]{
        const auto& bodies=SolarCatalogue().Planets();
        for(int i=0;i<int(bodies.size());++i)if(bodies[i].wormhole)return i;
        return -1;
    }();
    if(mouth<0)return glm::dvec3(0);
    // Consecutive sweeps share an endpoint. Only Saturn and its satellite
    // contribute to the sum, even when the camera is in another system.
    static thread_local double time=std::numeric_limits<double>::quiet_NaN();
    static thread_local glm::dvec3 position;
    if(time!=seconds){
        position=solar.RelativePosition(mouth,seconds)+solar.RelativePosition(solar.planets[mouth].parent,seconds);
        time=seconds;
    }
    return position;
}

unsigned StarSystem::WormholeSky(double seconds,const WormholeBackground& background) {
    if(!program || !solarSystem)return 0;
    const auto previousCamera=camera;
    const auto mouth=SaturnWormholePosition(seconds);
    camera=mouth;
    const unsigned result=wormholeSkyCache.Capture(seconds,[&](const glm::vec3& direction,const glm::vec3& up){
        const auto vp=glm::perspective(glm::half_pi<float>(),1.f,1e-6f,20000.f)*glm::lookAt(glm::vec3(0),direction,up);
        if(background)background(vp,mouth);
        Render(90.f,1.f,direction,up,seconds,false,0,0,true);
    });
    camera=previousCamera;
    return result;
}
