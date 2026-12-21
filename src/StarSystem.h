#pragma once
#include "PlanetAudio.h"
#include "PlanetTerrain.h"
#include "BodyPhysics.h"
#include "Astronomy.h"
#include "Atmosphere.h"
#include "GiantAtmosphere.h"
#include "EarthWonders.h"
#include "NewYorkCity.h"
#include "StellarActivity.h"
#include "SaturnRings.h"
#include "KerrWormhole.h"
#include "PlanetVegetation.h"
#include "GrassPressure.h"
#include "PlanetBirds.h"
#include "PlanetMammals.h"
#include "OceanFish.h"
#include "OceanPlants.h"
#include "MarsRocks.h"
#include "CameraMotion.h"
#include "WormholeSky.h"
#include "OrbitalMechanics.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include <limits>
#include <optional>
#include <cstdint>
#include <cmath>
#include <functional>

struct GLFWwindow;
class Keybinds;

class Astronaut;
class StarSystem
{
  public:
    struct Star
    {
        int id = 0;
        std::string name;
        std::string classification;
        double massSolar = 1;
        double radiusSolar = 1;
        double temperature = 5772;
        double luminositySolar = 1;
        double ageGyr = 4.6;
        std::uint64_t systemSeed = 0;
        bool operator==(const Star&) const = default;
    };
    struct Planet
    {
        enum class Palette { Climate, Lunar, Basalt, Ice, DryRock, Lava };
        enum class Life { None, Microbial, Multicellular };
        std::string name;
        std::string classification;
        OrbitalMechanics::Orbit orbit;
        double radiusEarth;
        double massEarth;
        double temperature;
        double daySeconds;
        float tilt;
        unsigned int seed;
        float seaLevel;
        bool gas;
        bool atmosphere;
        glm::vec3 color;
        int parent = -1;
        Palette palette = Palette::Climate;
        bool earthMoon=false;
        bool wormhole = false;
        bool metalCore = true,magneticField = false;
        Life life = Life::None;
        bool earthPoles = false;
        double pressureBars = 0;
        GiantAtmosphere::Profile envelope{};
        bool HasMulticellularLife() const {return life==Life::Multicellular;}
        bool HasSurfaceLiquid() const {
            return !gas && !wormhole && palette==Palette::Climate && (earthPoles || seaLevel>-1);
        }
        float AtmosphericDensity(bool solar) const {
            if(solar || !atmosphere || gas)return 1;
            return glm::clamp(static_cast<float>(std::pow(pressureBars,.4)),.12f,2.7f);
        }
    };

    static Star DescribeStar(int id, const std::string &name);
    void Generate(int id, const std::string &name);
    void LoadSolarSystem(bool includeBelt=true);
    void LoadCore(int id);
    // CPU-only staging, followed by adoption into the live renderer.
    void PrepareArrival(double seconds);
    void AdoptArrival(StarSystem&& prepared);
    void ReleaseCamera();
    void SetHost(Star updated);
    bool IsCore() const {return coreId>=0;}
    bool Initialize();
    void SetStellarActivity(bool enabled) { stellarActivity.SetEnabled(enabled); }
    void SetStellarCorona(bool enabled) {stellarActivity.SetCoronaEnabled(enabled);}
    void SetEarthClouds(bool enabled){earthCloudsEnabled=enabled;}
    void SetOceanReflections(bool enabled){oceanReflectionsEnabled=enabled;}
    void SetWaterRefraction(bool enabled){waterRefractionEnabled=enabled;}
    void SetEarthShoreDetail(bool enabled){earthShoreDetail=enabled;}
    void SetWeather(float windScale,float stormScale){weatherWindScale=windScale;weatherStormScale=stormScale;}
    void SetWeatherEnabled(bool enabled){weatherEnabled=enabled;}
    void SetForecast(const Multiplayer::WeatherOverride& value){forecast=value;weatherSamples.clear();}
    bool SetEarthWeather(const std::optional<EarthObservation>& value,const glm::vec3& center){
        if(observation==value && (!value || observationCenter==center))return false;
        observation=value;
        observationCenter=center;
        weatherSamples.clear();
        return true;
    }
    Precipitation::Shelters& WeatherShelters(){return atmosphere.WeatherShelters();}
    void SetShadowQuality(ShadowQuality quality){atmosphere.shadowQuality=quality;wormholeSkyCache.Invalidate();}
    void SetReducedFlightDetail(bool reduced){atmosphere.reducedFlightDetail=reduced;}
    void SetAuroraMode(AuroraMode mode,float liveKp=-1.f){
        const AuroraSettings next{mode,liveKp};
        if(auroras==next)return;
        auroras=next;
        weatherSamples.clear();
        wormholeSkyCache.Invalidate();
    }
    void SetVegetationEnabled(bool enabled){vegetationEnabled=enabled;}
    GrassPressure& PlantContacts(){return grassPressure;}
    size_t VisibleTrees() const {return vegetation.LastTrees();}
    size_t VisibleGrassSprites() const {return vegetation.LastGrass();}
    std::size_t VisibleOceanPlants() const {return oceanPlants.Drawn();}
    unsigned VisibleOceanPlantKinds() const {return oceanPlants.DrawnKinds();}
    std::size_t VisibleSeabedRocks() const {return oceanPlants.DrawnRocks();}
    const MarsRocks& MartianSurface() const {return marsRocks;}
    const MarsRocks* PrepareWheelRocks(int body,MarsRocks::Patch& patch,glm::dvec3 start,glm::dvec3 motion)const;
    void PrepareFooting();
    PlanetAudio::Footing SoundUnderfoot()const;
    bool CanExcavate(int planet,glm::dvec3 direction) const;
    void GatherSuitContacts(int planet,SurfaceCollision& contacts,bool swimming,bool includeAnimals=true,
                            MarsRocks::Patch* wheelPatch=nullptr);
    std::string AnimalAction(int planet,glm::dvec3 origin,glm::dvec3 direction,float damage,float reach=3.f){
        return planet==wildlifePlanet?mammals.Action(origin,direction,damage,reach):std::string{};
    }
    unsigned AnimalSample(int body,glm::dvec3 origin,glm::dvec3 direction,float reach)const{
        if(body<0 || body>=int(planets.size()) || body!=wildlifePlanet ||
           !(reach>0 && std::isfinite(reach)))return 0;
        if(const auto land=mammals.Sample(origin,direction,std::min(reach,3.f)))return *land;
        double skyReach=std::min(180.,double(reach));
        const auto bird=birdsEnabled?birds.Scan(origin,direction,skyReach):0u;
        double waterReach=std::min(12.,skyReach);
        const auto sea=fishEnabled?fish.Scan(origin,direction,waterReach):0u;
        if(sea)return unsigned(Mammal::Count)+sea;
        if(waterReach<std::min(12.,skyReach))return 0; // Drifting prey.
        return bird?unsigned(Mammal::Count)+unsigned(Wildlife::KindCount)+bird:0u;
    }
    void AnimalObserver(int planet,glm::dvec3 p){if(planet==wildlifePlanet)mammals.Observer(p);}
    void AnimalGrip(int planet,glm::dvec3 p){
        if(planet<0 || planet!=wildlifePlanet)mammals.Drop();
        else mammals.Grip(p);
    }
    void AnimalImpact(int planet,glm::dvec3 centre,glm::dvec3 velocity,float radius){
        if(planet==wildlifePlanet)mammals.Impact(centre,velocity,radius);
    }
    bool HoldingAnimal()const{return mammals.Holding();}
    std::optional<glm::dvec3> CompanionTarget(int body,glm::dvec3 from,bool hunt,double range)const;
    bool CompanionFeed(int body,glm::dvec3 from,bool hunt);
    void SetWildlifeGore(int level){mammals.SetGore(level);}
    float ConsumeAnimalSplatter(){return mammals.ConsumeSplatter();}
    bool ConstrainShip(int planet,BodyPhysics::Body& hull,const glm::dmat3& axes,glm::dvec3 start) const;
    float TerrainFloor(int planet,glm::dvec3 direction) const;
    float LandingFloor(glm::dvec3 direction) const {return TerrainFloor(landedPlanet,direction);}
    double WaterDepth(int planet,const glm::vec3& localDirection,double seconds) const;
    std::size_t VisibleBirds() const {return birds.VisibleCount();}
    unsigned VisibleBirdSpecies() const {return birds.VisibleSpecies();}
    void SetBirdsEnabled(bool value){birdsEnabled=value;}
    PlanetWeather::State WeatherState(int planet,double seconds) const {return SampleWeather(planet,seconds);}
    PlanetAudio::Environment LocalAudio(double seconds,const glm::vec3& listenerRight,
        const glm::vec3& listenerVelocity={}) const;
    glm::dmat3 WeatherFrame(int planet,double seconds) const {return RotationDouble(planet,seconds);}
    double FlightSurface(int planet,glm::dvec3 direction,double seconds)const{
        return SurfaceRadius(planet,direction,seconds,false)*Astronomy::metresPerAu;
    }
    void SetWormholeEnabled(bool enabled){wormhole.SetEnabled(enabled);}
    void SetWormholeDiagnostic(bool enabled){wormhole.SetDiagnostic(enabled);}
    static const StarSystem& SolarCatalogue();
    static glm::dvec3 SaturnWormholePosition(double seconds);
    using WormholeBackground=std::function<void(const glm::mat4&,const glm::dvec3&)>;
    unsigned WormholeSky(double seconds=0,const WormholeBackground& background={});
    void InvalidateWormholeSky(){wormholeSkyCache.Invalidate();}
    void SetWarmStellarColor(bool enabled) { stellarActivity.SetWarmColor(enabled); }
    void TriggerStellarFlare(double seconds);
    void Release();
    void Update(double seconds, glm::vec3 &front, glm::vec3 &up);
    void Move(GLFWwindow *window, float realSeconds, glm::vec3 &front, glm::vec3 &up, int lift=0,
              const Keybinds* bindings=nullptr);
    void MoveOnSurface(const glm::dvec3& displacementAu,double descentMetres,glm::vec3& front,glm::vec3& up);
    double DepthBelowWater() const;
    glm::dvec3 WaterSurfaceNormal() const;
    int VisibleCircuit() const {return earthWonders.VisibleCircuit();}
    unsigned VisibleEarthWonders() const {return earthWonders.VisibleSites();}
    unsigned VisibleEarthLandmarks() const {return earthWonders.VisibleLandmarks();}
    unsigned VisibleGreatWallTiles() const {return earthWonders.VisibleWallTiles();}
    bool EarthWondersNeedFrame() const {return earthWonders.NeedsFrame();}
    size_t DrawnAsteroidMarkers() const {return drawnAsteroidMarkers;}
    unsigned VisibleCityTiles() const {return newYork.VisibleTiles()+sanFrancisco.VisibleTiles();}
    unsigned DetailedCityTiles() const {return newYork.DetailedTiles()+sanFrancisco.DetailedTiles();}
    bool CityNeedsFrame() const {return newYork.NeedsFrame() || sanFrancisco.NeedsFrame();}
    std::size_t CityBuildingFootprints() const {return newYork.BuildingFootprints();}
    std::size_t SanFranciscoFootprints() const {return sanFrancisco.BuildingFootprints();}
    std::size_t DistantSanFranciscoBuildings() const {return sanFrancisco.DistantBuildings();}
    unsigned SanFranciscoInstanceUploads() const {return sanFrancisco.InstanceUploads();}
    bool CanDive() const {return landed && landingWaterDepth>.40;}
    int LandingBody() const {return landed?landedPlanet:-1;}
    double LandingWaterDepth() const {return landed?landingWaterDepth:0;}
    double LandingWave(double seconds) const {
        if(!landed || landingWaterDepth<.4)return 0;
        const auto radial=RotationDouble(landedPlanet,seconds)*landing.direction;
        return (SurfaceRadius(landedPlanet,radial,seconds)-SurfaceRadius(landedPlanet,radial,seconds,false))*Astronomy::metresPerAu;
    }
    const CameraMotion::SurfaceAnchor& LandingAnchor() const {return landing;}
    size_t VisibleFish() const {return fish.LastDrawn();}
    size_t VisibleSeaTurtles() const {return fish.LastSeaTurtles();}
    size_t VisibleTropicalFish() const {return fish.LastTropicalFish();}
    auto NearestAnimal(OceanFish::Kind kind) const {return fish.NearestAnimal(kind);}
    size_t VisibleSharks() const {return fish.LastSharks();}
    size_t VisibleDolphins() const {return fish.LastDolphins();}
    unsigned FishCaught() const {return fish.FishCaught();}
    unsigned DriftingFish() const {return static_cast<unsigned>(fish.LastDrifting());}
    auto NearestDriftingFish() const {return fish.NearestDrifting();}
    void SetFishEnabled(bool value){fishEnabled=value;}
    void Render(float fieldOfView, float aspect, const glm::vec3 &front, const glm::vec3 &up, double seconds,
                bool photonView, unsigned int wormholeSky = 0,
                unsigned reflectionSky = 0, bool captureReflectionSky = false, const Astronaut* player=nullptr,
                Wildlife::Scope sync={});
#ifdef RENDER_ENGINE_DX12
    bool HasLocalReflectionReceivers(double seconds) const;
#endif
    void RenderOverlays(float fieldOfView,float aspect,const glm::vec3& front,const glm::vec3& up,
                        double seconds,bool trajectories,bool showSelection,int lensProfile,unsigned sceneDepth);
    void GoToSelected(double seconds, glm::vec3 &front, glm::vec3 &up);
    const GiantAtmosphere::Profile* GiantProfile(int planet) const;
    void ToggleLanding(double seconds, glm::vec3 &front, glm::vec3 &up);
    void Overview(glm::vec3 &front, glm::vec3 &up);
    bool Pick(const glm::vec3 &direction, double seconds, double tolerance = .012);
    void ToggleFollow(double seconds);
    void ToggleRotationFollow(double seconds);
    bool FollowArrival(int planet,double seconds);
    bool IsRotationFollowing() const { return followingRotation; }
    double DetailRadiusAu() const;
    bool InDetailRange() const { return glm::length(camera)<DetailRadiusAu(); }
    size_t PositionEvaluations() const { return positionEvaluations; }
    size_t OrbitPathBuilds() const { return orbitPathBuilds; }
    unsigned HostRevision() const { return hostRevision; }
    void SetPhotonDetector() { photonDetector=camera; }
    glm::dvec3 Position(int planet, double seconds) const;
    glm::dvec3 OrbitalVelocity(int planet,double seconds) const;
    const Star &Host() const
    {
        return star;
    }
    const std::vector<Planet> &Planets() const
    {
        return planets;
    }
    const std::vector<OrbitalMechanics::Orbit>& AsteroidOrbits() const {return asteroids;}
    size_t AsteroidCount() const
    {
        return asteroids.size();
    }
    int SystemId() const {return solarSystem?-2:star.id;}
    bool IsSolarSystem() const
    {
        return solarSystem;
    }
    int Selected() const
    {
        return selected;
    }
    // -1 is a real target (the host star). An empty click must not select it.
    static constexpr int NoSelection=-2;
    bool HasSelection() const { return selected!=NoSelection; }
    void ClearSelection(){
        selected=NoSelection;
        following=followingRotation=false;
    }
    void SelectPlanet(int planet)
    {
        selected = planet >= 0 && planet < static_cast<int>(planets.size()) ? planet : -1;
        following = false;
        followingRotation = false;
    }
    bool IsLanded() const
    {
        return landed;
    }
    bool IsFollowing() const
    {
        return following;
    }
    std::string Information(double seconds) const;
    std::string LocalCalendar(double seconds) const;
    float AtmosphereMeteringWeight(double seconds) const;
    double ObserverClockRate(double seconds) const;
    glm::dvec3 camera = glm::dvec3(0, 0, 3);
    double speedAu = 0.1;

  private:
    glm::mat4 Rotation(int planet, double seconds) const;
    glm::dmat3 RotationDouble(int planet, double seconds) const;
    double SurfaceRadius(int planet, const glm::dvec3 &direction, double seconds, bool waves=true) const;
    struct Immersion {
        int planet=-1;
        double depthMetres=0;
    };
    struct WaterSample {
        double time=std::numeric_limits<double>::quiet_NaN();
        glm::dvec3 camera{};
        int landing=-1;
        float wind=0,storm=0;
        Immersion immersion;
    };
    mutable WaterSample waterSample;
    Immersion WaterAtCamera(double seconds) const;
    void UpdateLandingRadius(double seconds,double descentMetres=0);
    void UpdatePatch(const glm::dvec3 &direction,double radiusMetres,bool cliffDetail);
    void BindEarthMaps() const;
    Star star;
    unsigned hostRevision=0;
    std::vector<Planet> planets;
    std::vector<OrbitalMechanics::Orbit> asteroids;
    bool solarSystem = false;
    bool earthCloudsEnabled=true;
    bool earthMapsLoaded=false;
    unsigned earthReliefTexture=0,earthColorTexture=0;
    unsigned marsReliefTexture=0,marsColorTexture=0;
    unsigned mercuryColorTexture=0;
    unsigned lunarColorTexture=0,lunarReliefTexture=0;
    bool lunarMapsLoaded=false;
    bool mercuryMapLoaded=false;
    bool marsMapsLoaded=false;
    unsigned earthDetailTexture=0,cityReliefTexture=0,sfReliefTexture=0;
    bool UrbanArea(glm::dvec3 location,double radius) const;
    glm::ivec2 earthDetailOrigin{0};
    bool weatherEnabled=true;
    Multiplayer::WeatherOverride forecast{};
    std::optional<EarthObservation> observation;
    glm::vec3 observationCenter{};
    bool oceanReflectionsEnabled=true;
    bool waterRefractionEnabled=true;
    bool earthShoreDetail=true;
    float weatherWindScale=1,weatherStormScale=1;
    AuroraSettings auroras{};
    bool vegetationEnabled=true;
    int coreId=-1;
    double GravityFor(int planet) const;
    glm::dvec3 RelativePosition(int planet, double seconds) const;
    void InvalidateCaches();
    void CacheAsteroids(double seconds);
    void PrepareOrbitPaths();
    void BuildOrbitPaths();
    mutable double detailRadius=0;
    mutable double cachedPositionTime = std::numeric_limits<double>::quiet_NaN();
    mutable size_t positionEvaluations=0;
    mutable std::vector<glm::dvec3> cachedPositions;
    // A surface, its reflection, local audio and its atmosphere all sample the
    // same simulation instant. Preference changes still apply while paused.
    struct WeatherSample {
        double time=std::numeric_limits<double>::quiet_NaN();
        float wind=0,storm=0;
        PlanetWeather::State state{};
    };
    mutable std::vector<WeatherSample> weatherSamples;
    std::vector<double> ejectionTimes;
    const PlanetWeather::State& SampleWeather(int planet,double seconds)const;
    static constexpr int orbitParentsPerDraw=32;
    struct OrbitPathVertex {glm::vec3 high, low;float parentSlot;};
    struct OrbitPathRange {int parent, first, count;};
    std::vector<OrbitPathVertex> pendingOrbitVertices;
    std::vector<OrbitPathRange> orbitPathRanges;
    size_t orbitPathBuilds=0;
    std::vector<glm::dvec3> cachedAsteroids;
    bool beltDirty=true;
    size_t drawnAsteroidMarkers=0;
    double cachedAsteroidTime = std::numeric_limits<double>::quiet_NaN();
    int selected = -1;
    int landedPlanet = -1;
    CameraMotion::SurfaceAnchor landing;
    double landingWaterDepth=0;
    bool fishEnabled=true;
    bool birdsEnabled=true;
    int wildlifePlanet=-1;
    bool landed = false;
    bool following = false;
    bool followingRotation = false;
    glm::dmat3 lastFollowRotation = glm::dmat3(1);
    double lastTime = 0;
    glm::dvec3 lastFollowPosition = glm::dvec3(0);
    glm::dvec3 photonDetector = glm::dvec3(0);
    unsigned int program = 0;
    unsigned int guideProgram = 0;
    PlanetWeather::Uniforms weatherUniforms{};
    SuitShadowUniforms suitShadowUniforms;
    PlanetTerrain::PatchUniforms patchUniforms{};
    struct SurfaceUniforms {
        int earthReliefMap,earthColorMap,earthDetailMap,cityReliefMap,marsReliefMap,rockyPlanetPhotoMap;
        int viewProjection,starPosition,phase,surfPhase,waterRefraction,earthShoreDetail,layeredTerrain;
        int model,bodyKind,seabedRendering,patchEnabled,patchDrawing,terrainSeed,temperature;
        int weatherLightning,saturnSurface,saturnSunAngularRadius,marsMapped,lunarMapped,earthFromMoon;
        int mercuryMapped,giantCloudStyle,giantWeather,groundRain,bodyRadiusKm,surfaceSunModel;
        int surfaceAirDensity,surfacePalette,lifeBearing,seaLevel,earthPoles,earthMapped,arcticWinter;
        int terrainRelief,waterWaveHeight,albedo,cityMapped,cityExtent,groundClearanceMetres;
        int earthDetailed,earthDetailOffset,rayCaptureLiquid;
    } surfaceUniform{};
    struct GuideUniforms {
        int sceneDepth,inverseViewport,reticle,distortionModel,distortion,sensorScale,viewProjection;
        int albedo,orbitOriginHigh,orbitOriginLow,orbitPath;
    } guideUniform{};
    PlanetTerrain::RenderMesh sphereMesh,patchMesh,caveMesh;
    std::vector<glm::vec3> guideVertices;
    unsigned int lineVao = 0, lineBuffer = 0;
    unsigned int orbitPathVao = 0, orbitPathBuffer = 0;
    unsigned int beltVao=0,beltBuffer=0;
    PlanetTerrain::SurfaceGrid patchGrid;
    double patchRadiusMetres = 0;
    bool patchCliffDetail = false;
    Atmosphere atmosphere;
    EarthWonders::Renderer earthWonders;
    NewYorkCity::Renderer newYork;
    NewYorkCity::Renderer sanFrancisco{NewYorkCity::City::SanFrancisco};
    StellarActivity stellarActivity;
    SaturnRings saturnRings;
    KerrWormhole wormhole;
    WormholeSkyCache wormholeSkyCache;
    PlanetVegetation vegetation;
    GrassPressure grassPressure;
    OceanFish fish;
    OceanPlants oceanPlants;
    MarsRocks marsRocks;
    PlanetBirds birds;
    PlanetMammals mammals;
};
