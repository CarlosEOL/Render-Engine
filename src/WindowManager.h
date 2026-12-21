#pragma once
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "SessionConsole.h"
#endif
#include "VehicleInterior.h"
#include "ShipCatalogue.h"
#include "PracticeFlight.h"
#include "HybridCompanion.h"
#include <optional>
#include "EnduranceEva.h"
#include "ModelPhysics.h"
#include "Astronaut.h"
#include "AppearanceEditor.h"
#include "CrewMetabolism.h"
#include "CrewHealth.h"
#include "CrewRemains.h"
#include "SurfaceCollision.h"
#include "ExplorerFlight.h"
#include "ShrikeSlalom.h"
#include "WormholePassageRenderer.h"
#include "WormholeSightline.h"
#include "ExplorerCabin.h"
#include "ShipDocking.h"
#include "ShipCollision.h"
#include "ExplorerDrop.h"
#include "VehiclePhysics.h"
#include "WheelTerrain.h"
#include "SpawnCatalog.h"
#include "SharedProp.h"
#include <deque>
#include <map>
#include "VehicleSlots.h"
#include "CargoFlight.h"
#include "MineField.h"
#include "ExplorerInteraction.h"
#include "HelmAim.h"
#include "ObjectEditor.h"
#include "ControlsPanel.h"
#include "NavigationPanel.h"
#include "KerrSpacetime.h"

#include <vector>
#include <array>
#include <cstdint>
#include <future>
#include "BlackHole.h"
#include "CameraOptics.h"
#include "CameraMotion.h"
#include "StarSystem.h"
#include "EarthExcavation.h"
#include "SystemFlight.h"
#include "ScenePanel.h"
#include "AppMenu.h"
#include "EngineMenu.h"
#include "PerformanceGraph.h"
#include "AuroraLive.h"
#include "AuroraMode.h"
#include "SpaTelevision.h"
#include "QuantumSimulation.h"
#include "BlackHoleJourney.h"
#include "TesseractScene.h"

//CONTEXT: MANAGES GLFW WINDOWS
// I intentionally left out glad so the header won't be included in memoryTiles.Cpp, also then it won't need to compile it again in Tile.h

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include "GLFW/glfw3.h"

const unsigned int WIDTH = 1980, HEIGHT = 1080; //Window Size

using namespace std;

struct PanelVertex {glm::vec2 xy,uv;glm::vec4 color;};
class WindowManager
{
public:
    void InitializeGLFW();
    void MakeNewWindow(bool visible,bool catalogueStudio=false);
    void Update(float&);
    void UpdateInteractive();
    bool isClosed();
    void ReleaseGraphics();
    void StartEnvironmentalAudio() { environmentAudio.Start(); }
    bool ConfigureMultiplayer(int argc,char** argv);
    double GetSimulationTime() const { return simulationTime; }
    int GetFrameLimit() const { return !isFocused || mainMenu.Visible() || idleFrame ? 30 : frameLimit; }
    bool RunSolarPerformanceCheck();
    bool RunLocationPerformanceCheck(bool isolate,bool flightViews,bool sweep,bool loopback);
    bool RunAstronautPerformanceCheck();
    enum class RenderCheck {
        Disabled, All, UI, Galaxy, Lensing, Wormhole, Weather, Aurora, RayTracing, Wonders, Circuits, Precipitation,
        Shoreline, City, EarthAtmosphere, Exposure, Planet, EdmundAtmosphere, SolarPerformance, LocationPerformance, AstronautPerformance, Explorer, Catalogue
    };
    bool RunRenderChecks(const std::string& directory, RenderCheck check=RenderCheck::All);

    static void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
    static void MouseCallback(GLFWwindow* window, double xPos, double yPos);
    static void WindowFocusCallback(GLFWwindow* window, int focused);
    static void DropCallback(GLFWwindow* window, int count, const char** paths);

    static bool isFocused;
    static double mouseX, mouseY;
    static unsigned int shaderProgram, flatShader, phongShader;
    static unsigned int VAO, VBO, EBO;
    static float verticeDistance;

    static glm::dvec3 cameraPos;
    static glm::vec3 cameraFront;
    static glm::vec3 cameraUp;

    static vector<float> currentModelVertices;
    
    //Public Constructor to Call when new window is created
    WindowManager()
    {
        InitializeGLFW();
    }

    static void ProcessCamera(GLFWwindow*, const float&);

private:
    void RenderFrame(float dT);
    void UpdateConsole(HANDLE output);
    double lastFrameTime=-1,nextConsoleTime=0;
    EngineMenu engineMenu;
    EngineMenu::Page *playerMenu=nullptr,*serverMenu=nullptr,*marketMenu=nullptr;
    Economy::Wallet offlineWallet;
    Economy::Wallet CurrentWallet()const{return session.Active()?session.Balance():offlineWallet;}
    struct MarketOffer {
        Economy::Order order;
        Economy::Money price;
        int model;
    };
    std::vector<MarketOffer> marketOffers;
    std::array<EngineMenu::Page,Multiplayer::VehiclesPerPlayer> marketPages;
    void FillMarket(EngineMenu::Page& page);
    void MarketCommand(int id);
    void RequestSale(Economy::Order order);
    void ApplySales();
    void ApplySale(const Economy::Receipt& receipt);
    bool MarketLocked() const;
    bool MarketLocked(unsigned slot) const;
    Multiplayer::ShipState MarketShip(unsigned slot) const;
    const char* SaleBlock(const Multiplayer::ShipState& ship,bool hull) const;
#ifdef _WIN32
    static constexpr int ModeratorCommand=1470;
    std::vector<Multiplayer::ModeratorCandidate> moderatorRoster;
    void FillModerators(EngineMenu::Page& page);
    Multiplayer::SessionConsole console;
    unsigned short consolePort=0;
    std::string consoleLan,consoleInternet;
    void SetInternetAddress(const std::string& value);
#endif
    static void ScrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    CameraMotion::VerticalKeys cameraLift;
    bool FreeSpaceCamera() const;
    bool InPlayerMode() const;
    bool AtFlightControls() const;
    int SuitLift(bool swimming=false) const;
    void SelectAtScreen(double x, double y);
    bool HasSelection() const;
    void ClearSelection();
    void SetMouseCaptured(bool captured);
    void UpdateTitle();
    void ResetView();
    void ToggleLanding();
    void MoveOnPlanetSurface(const glm::dvec3& displacementAu,double descentMetres);
    void ToggleAstronaut(double contactRadius=0);
    void BeginEnduranceEva(bool atHatch);
    void InteractEndurance();
    void WalkEndurance(glm::vec2 input,float dt,bool run);
    void UpdatePlaybackControls();
    bool WorldClockLocked() const;
    void ResetWorldClock();
    void LeaveAstronaut(bool boarding=false,bool destroyShip=false);
    void MoveAstronaut(glm::vec3 input,bool running,float dt,double entryRadius=0);
    struct ParkedVehicle;
    double SuitCameraFraction(int body,glm::dvec3 start,glm::dvec3 motion,bool includeAnimals=true,
                              const ParkedVehicle* ignore=nullptr,bool terrainOnly=false);
    glm::mat3 LandingFrame() const;
    double LandingWater() const;
    EarthExcavation::Body LandingSite() const;
    double LandingDatum() const;
    float LandingElevation(glm::dvec3 direction) const;
    void PrepareExcavations(EarthExcavation::Body site,glm::dvec3 up,double datum,double height);
    Astronaut astronaut;
    int HandViewModel() const;
    struct ParkedVehicle : VehiclePhysics::State {
        VehicleSlots::Stamp spawnOrder=0;
        int model=-1,system=0,body=-1;
        GearMods::Set modMask=0;
        float propMotion=0;
        unsigned seed=0,driver=Multiplayer::MaxPlayers,passenger=Multiplayer::MaxPlayers;
        bool held=false,cabinProp=false,drifting=false;
        double orbitRadius=0,orbitMu=0,orbitDensity=0;
        unsigned deckSerial=0;
        glm::vec3 deckSpawn{};
        float deckYaw=0;
        Multiplayer::VehiclePose Snapshot() const;
    };
    // Cargo has its own slot and does not consume the vehicle allowance.
    static constexpr unsigned cargoSlot=Multiplayer::VehiclesPerPlayer;
    unsigned cabinSpawnSerial=0;
    static constexpr unsigned surfaceStride=cargoSlot+1;
    std::array<ParkedVehicle,surfaceStride> surfaceVehicles;
    // One interactive cargo slot feeds the suit and input protocol. Other
    // placements keep their own transforms without occupying fleet slots.
    std::vector<ParkedVehicle> placedProps;
    struct PlacedPage {
        unsigned revision=0;
        std::vector<ParkedVehicle> objects;
    };
    std::array<PlacedPage,Multiplayer::MaxPlayers> peerProps;
    bool placedDirty=true;
    double nextPropSync=0;
    void StoreProp();
    ParkedVehicle& NewPropSlot();
    bool SurfacePlacementAllowed(int id)const;
    double PropFloorRadius(int body,glm::dvec3 direction)const;
    void SelectPlacedProp();
    double nextTableCheck=0;
    void SelectPlacedTable();
    void SyncPlacedProps(double now);
    template<class Test> bool AnyPlaced(Test test)const{
        if(std::any_of(placedProps.begin(),placedProps.end(),test))return true;
        for(const auto& page:peerProps)if(std::any_of(page.objects.begin(),page.objects.end(),test))return true;
        return false;
    }
    template<class Visit> void VisitPlaced(Visit visit)const{
        for(const auto& item:placedProps)visit(item);
        for(const auto& page:peerProps)for(const auto& item:page.objects)visit(item);
    }
    std::array<WheelTerrain,surfaceStride> wheelTerrain;
    std::vector<ParkedVehicle> remoteVehicles=std::vector<ParkedVehicle>(surfaceStride*Multiplayer::MaxPlayers);
    SpawnCatalog spawnMenu;
    struct ImportResult {std::shared_ptr<SharedProp::Model> model;std::string error;};
    struct PropImport {
        std::deque<std::string> files;
        std::future<ImportResult> loading;
        std::shared_ptr<SharedProp::Model> model;
        unsigned texture=0;
        int width=0,height=0,hover=-1,pressed=-1;
        bool dirty=true,restoreMouse=false,restoreHome=false,online=false;
    } propImport;
    SharedProp::Catalog offlineProps;
    bool propsOnline=false;
    void PollPropImport();
    void PropAction(int action);
    void PropMouse(int button,int action);
    void DrawPropImport();
    void ViewProp(const SharedProp::Model& model);
    void SyncProps();
    void RefreshSpawnProps();
    struct SpawnHud {
        unsigned texture=0;
        int width=0,height=0,columns=0,rows=0,hover=-1,pressed=-1,groundShips=-1,spaceShips=-1,stationParts=-1;
        bool held=false,restoreMouse=false,dirty=true;
        double wheel=0;
    } spawnHud;
    struct SpawnPlacement {
        int id=SpawnCatalog::None,body=-1,system=-1;
        unsigned hull=Multiplayer::MaxShips,generation=0;
        unsigned stationAnchor=Multiplayer::MaxShips,stationPort=0;
        bool valid=false,restoreMouse=false,orbital=false,fromHand=false;
        glm::dvec3 origin{},radial{},gaze{},position{},velocity{},angularVelocity{};
        glm::dmat3 axes{1};
        float rampFoot=0;
        bool Active()const{return id!=SpawnCatalog::None;}
    } placement;
    void BeginPlacement(int id,bool immediate=false);
    void CancelPlacement();
    void UpdatePlacement(glm::dvec3 eye,glm::vec3 seatOffset);
    void ConfirmPlacement();
    bool PlacementContext()const;
    unsigned PropDeck()const{return concourse.Inside()?concourse.hub:ShipOwner();}
    glm::dvec2 MoveAmongHubProps(glm::dvec2 start,double previousHeight,glm::dvec2 step);
    const char* CabinPropBlock(int id)const;
    bool ClearCabinProp(const SpawnPlacement& target)const;
    bool FitCabinProp(SpawnPlacement& target,bool aimed,glm::vec3 seatOffset={})const;
    ParkedVehicle& PrepareProp(const SpawnPlacement& target,glm::dvec3 position,glm::dmat3 axes);
    void SpawnCabinProp(const SpawnPlacement& target);
    bool FitEvaProp(SpawnPlacement& target)const;
    void SpawnEvaProp(const SpawnPlacement& target);
    void AdvanceEvaProp(ParkedVehicle& item,double dt);
    bool FitSpawn(SpawnPlacement& target,bool aimed);
    bool FitOrbitalShip(SpawnPlacement& target)const;
    bool SnapStation(SpawnPlacement& target,const std::vector<Multiplayer::ShipState>& ships)const;
    void ParkShip(const SpawnPlacement& target);
    void SpawnSurfaceAt(const SpawnPlacement& target,unsigned slot,bool dropping,bool aimed);
    void OpenSpawnMenu(bool held);
    void CloseSpawnMenu();
    void SpawnSelected(bool close);
    void SpawnKey(int key,int action,int mods);
    void SpawnMouse(int button,int action,double x,double y);
    void ScrollSpawn(double delta);
    void DrawSpawnMenu();
    bool inventoryOpen=false;
    ShipCatalogue::Reader catalogue;
    struct CatalogueView {
        struct Sheet {int spread=-1;unsigned texture[2]{};};
        Sheet cache[2];
        ShipCatalogue::Index index;
        unsigned white=0,legend=0,plate=0;
        int plateSpread=-1,platePhoto=-1,legendState=-1;
        ShipCatalogue::Reader::View plateView=ShipCatalogue::Reader::Book;
        bool priorFirst=false,priorThird=false,restoreMouse=false;
    } book;
    struct PanelBatch {unsigned program=0,vao=0,vbo=0;} panels;
    bool BindPanelBatch();
    void ReadCatalogue(bool open);
    void CatalogueKey(int key,int action,int mods);
    void CatalogueMouse(double x,double y,bool click);
    void DrawCatalogue(int width,int height);
    SuitBackpack backpack;
    struct InventoryHud {
        std::array<int,SuitBackpack::end> items{};
        Economy::Wallet wallet{};
        int width=0,height=0,hover=-1,drag=-1,pressed=-1;
        bool restoreMouse=false;
        unsigned texture=0;
    } inventoryHud;
    Appearance::Editor appearance;
    Appearance::Look baseLook;
    CrewMetabolism::State metabolism;
    CrewHealth::State condition;
    struct FallenCrew {
        Multiplayer::Pose pose;
        CrewRemains::Age age;
        unsigned generation=0;
        bool endurance=false;
    };
    std::vector<FallenCrew> remains;
    std::array<std::optional<FallenCrew>,Multiplayer::MaxPlayers> fallenGuests{};
    std::optional<FallenCrew> lastBody;
    CrewRemains::Age postmortem;
    bool collapsed=false;
    bool Incapacitated()const{
        return condition.Dead() || condition.Unconscious() || condition.Stunned();
    }
    bool OutsidePressure()const;
    void UpdateCollapse();
    void ArchiveCrew();
    void AdvanceRemains(double seconds);
    void ShowRemains(glm::dvec3 eye,glm::vec3 seatOffset);
    struct VitalHud {
        bool open=false,back=false;
        int selected=0,hot=-1;
        double refresh=0;
    } vitalHud;
    struct BodyActivity {
        float impactDelay=0;
        float saveTime=0,workout=0,ambientAge=0,temperature=20,wind=0;
        bool low=false,dirty=false,wet=false;
    } activity;
    void UpdateCondition(float dt);
    void RecordImpact(double speed,bool landing,bool alreadyDown=false);
    void Consume(double calories,bool alcohol=false);
    bool CheckMouthAccess();
    bool Serve(float dt,bool allowed,glm::vec2 input);
    void FitAppearance();
    void SaveCondition();
    float AthleticScale()const;
    void AppearanceAction(int hit,float x);
    void ApplyAppearance();
    GearMods::Bag gearBag;
    struct ModPanel {
        unsigned texture=0;
        int model=-1,selected=0,pressed=-1,w=0,h=0,hover=-1,lastSelection=-1;
        double scroll=0;
        GearMods::Set mask=0;
        GearMods::Bag bag;
        bool Open()const{return model>=0;}
    } modPanel;
    void AcquireMod(int part);
    void OpenMods();
    void ScrollMods(double delta);
    void ModMouse(int button,int action);
    void ModAction(int hit);
    void DrawMods();
    void ToggleMod(int part);
    void SwitchMod(int part);
    void CycleMods(int option);
    void UseInventory(int slot);
    void EquipPickup(int model,GearMods::Set mods={});
    void SetInventoryOpen(bool open);
    void InventoryMouse(int button,int action);
    void InventoryRelease(int hit);
    void DrawInventory();
    bool driving=false,drivingRemote=false;
    glm::vec3 riderMotion{1,1,0};
    glm::vec3 riderOrigin{};
    struct RemoteDriver {
        Appearance::Look look{};
        glm::vec3 motion{1,1,0};
        glm::vec3 origin{};
        AstronautMesh::Style style=AstronautMesh::Style::Man;
        std::uint8_t haircut=0,outfit=0,visorRaised=0;
        SuitInventory inventory{};
        std::array<GearMods::Set,2> wornMods{};
    };
    std::array<RemoteDriver,Multiplayer::MaxPlayers> remoteDrivers{};
    std::array<double,Multiplayer::MaxPlayers> pushedAt{};
    Multiplayer::VehicleControl vehicleControls;
    int nextSurfaceModel=0;
    double vehicleActionUntil=0;
    double nextVehicleStatus=0;
    void CycleVehicle(bool pack,int requested=-1);
    void DeploySurfaceModel(int index,bool placing);
    void DismissVehicle(unsigned slot);
    void PublishSurfaceFleet();
    struct VehicleTarget {
        unsigned owner=Multiplayer::MaxPlayers,slot=0;
        int model=-1;
        bool aimed=false;
        bool operator==(const VehicleTarget&) const=default;
    } vehicleFocus;
    VehicleTarget FindVehicle(bool childSeat=false,bool* occupiedAim=nullptr);
    int podChoice=-1;
    unsigned podHaircut=0;
    bool saveAppearance=false;
    bool ApplyHaircut(unsigned body,unsigned cut);
    const ParkedVehicle* InsideChangingPod() const;
    bool PodKey(int key);
    bool InteractVehicle(bool childSeat=false);
    void UseVehicle(VehicleTarget target,bool childSeat=false);
    void FinishVehicleFocus(bool activate);
    void UpdateVehicles(float dt);
    void UpdateCargoTransforms(float dt=0);
    void CollectVehicles(SurfaceCollision& contacts,int body,const ParkedVehicle* ignore=nullptr) const;
    double VehicleImpact(int body,glm::dvec3 start,glm::dvec3 travel,double dt,bool deck) const;
    bool VehicleHere(const ParkedVehicle& object,int body) const;
    void ExitVehicle();
    bool VehiclePresent(int body) const;
    void ShowParkedVehicle(glm::dvec3 eye,glm::vec3 seatOffset);
    glm::mat4 EquipmentGrip(Multiplayer::Pose* crew=nullptr);
    void UpdateEquipmentGrip();
    ExplorerFlight pilot;
    WormholePassageRenderer passageRenderer;
    ExplorerDrop fallingSuit;
    struct Concourse {
        unsigned hub=Multiplayer::MaxShips,generation=0;
        int liftCar=-1;
        double deckY=0,liftSeconds=0;
        std::optional<double> playbackSeconds;
        bool GroundFloor()const{return liftCar<0 && deckY==0;}
        int kiosk=-1,selection=0,route=-1;
        unsigned track=Multiplayer::MaxShips,trackGeneration=0;
        double armUntil=0;
        enum Mirror { Off, CloseUp, BaseLayer, Hair } fitting=Off,previousMirror=Off;
        unsigned haircut=0;
        bool Unhelmeted()const{return fitting==BaseLayer || fitting==Hair;}
        float turn=0;
        std::uint16_t occupied=0;
        double noticeUntil=0;
        std::string notice;
        bool Inside()const{return hub<Multiplayer::MaxShips;}
        int transitPort=-1;
        int fixture=-1;
        glm::dvec3 standPoint{};
        float restSeconds=0;
        std::uint8_t bedSlot=0;
        CrewCuddle::Partner bedPartner{};
        unsigned berth=Multiplayer::MaxShips,berthGeneration=0;
        glm::dmat3 endAxes{1};
        glm::dvec3 endCentre{};
        double progress=0,duration=0;
        float shutter=0;
        bool towardShip=false,departed=false,guided=false;
        float approachTime=0;
        double shipDoor=0,shipFloor=0;
        bool InTransit()const{return transitPort>=0;}
    } concourse;
    struct HubBattery {
        unsigned target=Multiplayer::MaxShips;
        Multiplayer::Pulse shot{};
        double firedAt=-1;
    };
    std::array<HubBattery,Multiplayer::VehiclesPerPlayer> hubBatteries{};
    unsigned HubTarget(unsigned hub)const;
    void UpdateHubBatteries();
    void CommandKey(int key);
    void DrawHubCommand(int width,int height);
    struct SuitKit {
        unsigned owned=0;
        std::uint8_t outfit=0;
        double meal=0,drink=0,service=0;
        bool paidMeal=false,paidDrink=false;
    } soloKit,onlineKit;
    SuitKit& Kit(){return session.Active()?onlineKit:soloKit;}
    std::uint8_t StationOutfit()const;
    float StrideScale();
    bool StationKey(int key,int mods);
    bool UseHubFixture();
    const char* HubFixtureLabel(bool* enabled=nullptr)const;
    bool AtStationAirlock()const;
    bool UseStationAirlock(bool walking=false);
    void StartStationPassage(const Multiplayer::ShipState& hub,const Multiplayer::ShipState& ship,int port,bool fromShip,bool guided);
    void WalkStationPassage(const Multiplayer::ShipState& hub,float dt,glm::vec2 input,bool run);
    void EnterHub(const Multiplayer::ShipState& hub,int dockPort=-1);
    void WalkHub(const Multiplayer::ShipState& hub,float dt,glm::vec2 input,bool run);
    void TransferHub(const Multiplayer::ShipState& hub,int port,bool toSpace);
    void StationOrder(unsigned item);
    void ServeStationOrder(unsigned kiosk);
    void StationReceipt(const Economy::Receipt& receipt);
    void DrawConcourse(int width,int height);
    void HubNotice(std::string text);
    std::vector<Multiplayer::ShipState> evaShips,previousEvaShips;
    glm::vec3 DeckAcceleration()const;
    void RefreshGravitySource();
    struct GravitySource {
        int system=-1,parent=-1,nearest=-1;
        double time=0,next=0;
        glm::dvec3 sampledAt{};
        ExplorerFlight::Field field;
    } gravitySource;
    bool CabinEva()const;
    bool CabinFloating()const;
    bool StationEva()const;
    bool CabinBootsAllowed()const;
    bool EvaBootsAllowed()const;
    void SyncSuitEquipment();
    void SetFlightPack(bool enabled,bool automatic=false);
    bool suitFlight=false;
    bool orbitAutoPack=false;
    SuitPack::Attitude evaTurn;
    bool evaDoorPress=false;
    void RotateEva(float dt);
    float packThrust=0;
    double packAcceleration=0;
    SuitPack::GasMeter packGas;
    bool EvaOutside()const;
    bool MeteringPack()const;
    glm::vec3 packDrive{};
    glm::vec3 PackInput(glm::vec2 motion,bool fast);
    void PlayFootfall(int side,bool running,float distance,float dt);
    VehiclePhysics::Condition hullCondition;
    AtmosphericFlight::Coating hullCoating;
    VehicleSlots fleetSlots;
    std::array<Multiplayer::ShipState,Multiplayer::VehiclesPerPlayer> unattended{};
    std::array<Disco::Mix,Multiplayer::MaxShips> offlineMusic{};
    Disco::Mix ClubPlayback(unsigned id)const{
        return session.Active()?session.ClubMix(id):id<offlineMusic.size()?offlineMusic[id]:Disco::Mix{};
    }
    std::array<ShipCollision::Previous,Multiplayer::VehiclesPerPlayer> fleetStarts{};
    unsigned activeShipSlot=0,riding=Multiplayer::MaxShips,boardedGeneration=0;
    unsigned LocalShipId(unsigned slot) const;
    ShipDocking dock;
    std::array<double,Multiplayer::MaxShips> mooringPending{};
    bool ChangeMooring(Multiplayer::ShipState& child,const std::vector<Multiplayer::ShipState>& ships);
    void AdjustStation();
    ShipDocking::Lift portLift;
    bool PortLiftAvailable()const;
    bool CallPortLift();
    void RidePortLift(float dt);
    void ChangeDeck(const Multiplayer::ShipState& from,const Multiplayer::ShipState& to,glm::vec2 feet);
    bool AttachRanger(Multiplayer::ShipState& ring,ShipDocking& link);
    bool visorOnly=false;
    // A local follower stays attached while its pilot visits a remote deck.
    std::array<ShipDocking,Multiplayer::VehiclesPerPlayer> visitingDocks{};
    bool DockEngaged()const;
    bool DockControlAvailable()const;
    bool DockControlWhole()const;
    bool DockControlBusy()const;
    bool DockControlPending()const;
    void ToggleDockControl();
    void SyncDockedMate();
    bool ShowDockStatus();
    void ToggleDock(bool automatic=false);
    void ReleaseDock();
    void ToggleCentrifuge();
    void TransferRing();
    bool LiftAvailable(float car);
    void WalkRing(float dt,glm::vec2 input,bool run);
    void UseRingBunk(bool upper=false);
    unsigned BunkOccupant(int slot)const;
    bool FollowDock(float dt,glm::dvec3& front,glm::dvec3& viewUp);
    bool CrossDock();
    bool HasUnattended()const;
    std::vector<Multiplayer::ShipState> renderShips;
    struct GearMotion {double sampled=-1;float retraction=0;unsigned generation=0;glm::vec2 shutters{};};
    std::array<GearMotion,Multiplayer::MaxShips> landingGear{};
    float GearPosition(unsigned id)const{
        if(id>=landingGear.size())return -1;
        const auto& motion=landingGear[id];
        return motion.sampled>=0 && motion.generation==session.ShipGeneration(id)?motion.retraction:-1.f;
    }
    std::vector<Multiplayer::Visitor> renderVisitors;
    void SampleWorldShips(std::vector<Multiplayer::ShipState>& ships)const;
    std::vector<Multiplayer::ShipState> WorldShips() const;
    void UndoSpawn();
    bool OtherCrewAboard(unsigned id)const;
    void ForgetShip(unsigned slot);
    void StoreShip();
    void DeployShip(bool fighter,bool carrier=false,unsigned variant=0);
    unsigned DeployedShips(bool grounded)const;
    unsigned DeployedStations()const;
    bool ShipQuotaAvailable(bool grounded,bool silent=false,bool station=false);
    void AdvanceOneShip(Multiplayer::ShipState& s,unsigned slot,float dt,
                        const std::vector<Multiplayer::ShipState>& ships);
    bool pilotPending=false,replica=false;
    double seatDeadline=0;
    unsigned ShipOwner()const;
    bool CanRenameShip()const;
    bool ValidShipBody(int body)const;
    bool OrbitalBody(int body)const;
    bool OrbitAtCamera(ExplorerDrop& orbit,int* localBody=nullptr)const;
    double PrimaryRadius()const;
    double PrimaryMass()const;
    glm::dvec3 ShipCenter(int body,double time)const;
    glm::dmat3 ShipFrame(int body,double time)const;
    void SelectShipSystem(int system);
    bool SpawnAtMouth();
    void TransitShip(glm::dvec3 before,double previousTime,float realSeconds);
    bool EnterWormhole(glm::dvec3 before,double previousTime,double& seconds);
    Multiplayer::ShipState ShipSnapshot()const;
    ExplorerFlight ShipMotion(const Multiplayer::ShipState& s)const;
    double ParkedGravity(const Multiplayer::ShipState& s)const;
    void RestoreShip(const Multiplayer::ShipState& s);
    std::vector<Multiplayer::Visitor> WorldVisitors()const{return WorldVisitors(WorldShips());}
    std::vector<Multiplayer::Visitor> WorldVisitors(std::vector<Multiplayer::ShipState> ships)const;
    void ResolvePassengers(std::vector<Multiplayer::ShipState>& ships,std::vector<Multiplayer::Visitor>& visitors,
                           bool renderOnly)const;
    std::vector<WormholeSightline> wormholeSightlines;
    void ShowTransmittedShips(const std::vector<Multiplayer::ShipState>& ships,glm::dvec3 eye,double focal);
    void SyncShip();
    void AdvanceUnattended(float seconds);
    bool BoardNearby(bool interact);
    void EnterCabin(const Multiplayer::ShipState& ship,glm::vec2 feet,bool thirdPerson,
                    std::optional<glm::vec3> climb=std::nullopt);
    void SetAirlock(bool doors,bool ramp);
    void TakeFlightControl();
    void ReleaseHull(bool destroy);
    void LeaveHull(bool destroy=false);
    void LeaveWreck(glm::dvec3 seatMotion);
    void AdvanceDrop(float dt,const std::vector<Multiplayer::ShipState>& previous={});
    void UpdateDropView();
    float DropEyeOffset()const{
        return concourse.fixture>=0?.78f:fallingSuit.boots.suit.EyeOffset(fallingSuit.boots.Weight());
    }
    bool BoardFromSpace(bool interact);
    using PriorHulls=std::array<const Multiplayer::ShipState*,Multiplayer::VehiclesPerPlayer>;
    bool BoardFromSpace(bool interact,const std::vector<Multiplayer::ShipState>& ships,
                        glm::dvec3 before={},double dt=0,const PriorHulls& previous={});
    // Retain the outside camera while the suit crosses the pressure door.
    float boardingBlend=0,boardingFov=68,deckAlignTime=0;
    // Camera displacement in the player's view basis, relative to the
    // pelvis. Never interpolate astronomical positions or delay mouse input.
    struct SuitChase {
        int body=-1,system=0;
        glm::vec3 offset{},lastRay{},look{};
        float fov=0;
    } suitChase;
    void LandSuit(int body,glm::dvec3 position,bool firstPerson);
    void PublishShip();
    ExplorerCabin cabin;
    glm::dmat3 heading{1};
    void InteractShip();
    void WalkShip(float dt,glm::vec2 input,bool run);
    glm::mat3 shipAxes{1};
    glm::dmat3 shipFrame{1};
    double nextFlightStatus=0;
    double shipPower=1;
    float chaseRange=21;
    bool cockpitView=false;
    glm::vec2 pilotLook{}; // Camera-only yaw and pitch, in radians.
    unsigned pilotLooking=0; // Held Alt keys, left and right may overlap.
    bool pilotLookGrabbed=false;
    bool VehicleLookAvailable() const;
    void EndPilotLook();
    glm::vec3 PilotView(glm::vec3 front,glm::vec3 up) const;
    using ShipAction=ExplorerInteraction::Action;
    struct GamePanel {
        std::map<unsigned,Lounge::Table> practice;
        void ResetSource(unsigned source){
            for(unsigned station=0;station<4;++station)practice.erase(Lounge::TableKey(source,station));
        }
        Lounge::View display;
        std::array<std::uint64_t,13> painted{};
        std::mt19937 random{std::random_device{}()};
        unsigned discard=0,seenRound=0,seenRevision=0;
        unsigned hinted=Multiplayer::gameLimit;
        double start=0,nextHint=0;
        int button=-1;
    } gamePanel;
    int NearbyGame(unsigned* source=nullptr)const;
    void QueueGame(unsigned source,unsigned station,unsigned generation,const glm::mat4& transform);
    void PlayGame();
    ShipAction GameControls(int index,unsigned ship,glm::vec2 viewport,bool draw);
    bool UseAmenity(ShipAction action);
    void ResolveBedSpot(float dt);
    bool AmenityStatus();
    struct ShipPrompt {
        unsigned texture=0;
        int width=0,height=0,dpi=0;
        std::string label;
    };
    std::array<ShipPrompt,ExplorerInteraction::maxTargets+1> shipPrompts{};
    ShipPrompt companionPrompt{},cardPrompt{};
    ShipPrompt propulsionPrompt{};
    double nextPropulsionLabel=0;
    struct DockNotice {
        ShipPrompt panel;
        Multiplayer::DockStatus displayed{},door{};
        ExplorerInteraction::DockControl scope=ExplorerInteraction::DockControl::None;
        glm::vec2 origin{},size{};
        int Hit(glm::vec2 cursor)const;
    } dockNotice;
    bool DockNoticeVisible()const;
    void DrawDockNotice(const Multiplayer::DockStatus& offer);
    void ReplyToDock(Multiplayer::DockStatus offer,bool accept);
    struct ReaderState {
        unsigned focus=Multiplayer::MaxShips,request=Multiplayer::MaxShips;
        unsigned ownerShip=Multiplayer::MaxShips,guest=Multiplayer::MaxPlayers;
        unsigned generation=0;
        double started=0,noticeUntil=0;
        bool acknowledged=false;
        std::string notice;
    } reader;
    bool ShipAllowed(unsigned id) const;
    struct SurfacePad {
        unsigned ship=Multiplayer::MaxShips,generation=0;
        bool focused=false,open=false,rampEnabled=false;
        ExplorerInteraction::ExteriorPad aim;
        bool blastDoor=false,cargoOpen=false;
    } surfacePad;
    void FindSurfacePad(const std::vector<Multiplayer::ShipState>& ships,glm::dvec3 eye);
    void PressSurfacePad(ShipAction action);
    bool OpenNearbyDoor();
    bool HasCrewCard() const;
    unsigned NearbyReader() const;
    bool ReaderKey(int key,int mods);
    void ScanReader(unsigned id);
    void UpdateReaders();
    std::string ReaderMessage() const;
    void DrawReaderMessage(const std::string& text,float width,float height);
    struct CompanionPanel {
        bool open=false;
        int selected=0;
        double wheel=0;
        glm::vec2 origin{},size{};
        void Scroll(double delta);
        int Hit(glm::vec2 mouse) const;
    } companionPanel;
    void DrawCompanionPanel(glm::vec2 viewport);
    void DrawHybridFeedback(glm::vec2 viewport,float seconds);
    void DrawInteractionPointer(glm::vec2 viewport,bool hot);
    ShipPrompt socialPrompt{};
    struct SocialPanel {
        bool open=false;
        int selected=0,count=0;
        double wheel=0;
        glm::vec2 origin{},size{};
        unsigned target=Multiplayer::MaxPlayers;
        std::string name,title;
        std::array<std::string,3> labels;
        Multiplayer::SocialState state{};
        void Scroll(double delta);
        int Hit(glm::vec2 mouse)const;
    } socialPanel;
    void DrawSocialPanel(glm::vec2 viewport);
    bool BeginSocialFocus(bool nearby=false);
    void UseSocial();
    void SyncSocial(float seconds);
    bool SocialPeer(unsigned id,Multiplayer::Pose& peer,glm::dvec3& delta,glm::dvec3* velocity=nullptr);
    glm::vec2 SocialWalk(glm::vec2 input,bool& run);
    void ApplySocialPose(SuitPhysics::Pose* deckBones=nullptr);
    unsigned socialSerial=0;
    Multiplayer::SocialStatus socialStatus{};
    glm::vec2 socialMotion{};
    glm::dvec3 socialTravel{};
    double socialSide=0;
    struct FlightNavigation {
        struct Target {
            int system,body;
            std::string name,host;
            glm::vec3 color;
        };
        std::vector<Target> targets;
        static constexpr int perPage=6,previous=perPage,next=previous+1,burn=next+1;
        int page=0,selected=-1,hot=-1;
        glm::vec2 origin{},size{};
        glm::vec2 Center(int control)const;
    } flightNav;
    struct HelmMap {
        bool system=false,dragging=false,visible=false;
        glm::vec2 last{},angles{};
        double refresh=0;
        int body=-1,host=-1,hot=-1;
    } helmMap,suitMap;
    ShipAction OrbitPanel(const ExplorerInteraction::Glass& glass,bool draw,bool suit=false);
    bool SuitMapAvailable()const;
    bool CanUseFlightNav()const;
    void PrepareFlightNav();
    bool FlightNavPanel(glm::vec2 viewport,bool draw);
    void ClickFlightNav();
    static constexpr int ShipMarkersCommand=1395;
    static constexpr int ShipGearCommand=1462;
    static constexpr int VisorCommand=1498;
    static constexpr int CommsCommand=1496;
    static constexpr int PartyChatCommand=1495;
    void SetVisorRaised(bool raised);
    static constexpr int LeaveAstronautCommand=1453;
    static constexpr int AstronautCommand=1499;
    static constexpr int AppearanceCommand=1497;
    bool showShipMarkers=true;
    void ToggleShipMarkers();
    struct ShipContact {
        unsigned slot;
        const char* name;
        glm::dvec3 fromEye; // World axes, metres
        float radius;
    };
    struct ShipTag : ShipPrompt {
        double nextUpdate=0;
        const char* model=nullptr;
    };
    std::vector<ShipContact> shipContacts;
    std::array<glm::dvec3,3> missionOffsets{}; // Endurance and detached Rangers, AU
    static constexpr unsigned saturnTag=Multiplayer::MaxShips+3;
    std::array<ShipTag,saturnTag+1> shipTags{};
    unsigned markerDiamond=0,markerStem=0;
    bool InChaseView() const;
    void DrawShipMarkers(int width,int height);
    glm::vec4 flightSticks{};
    bool holographicSticks=true;
    bool shipFocus=false,shipPowered=false;
    bool interactionClicked=false;
    bool itemFocus=false;
    glm::vec2 pickupUV{-1.f};
    glm::dvec3 SuitInteractionPoint() const;
    bool AnimalInteraction(float damage);
    bool CanHoldAnimal() const;
    float AnimalReach(double reach=3.);
    void CompanionAction(bool release);
    void AdvanceCompanion(double now);
    Hybrid::Companion companion;
    double hatchFeedbackAt=-10.;
    std::array<unsigned,5> hybridLayers{};
    unsigned medicalTextures[4]{};
    std::wstring medicalCaption;
    unsigned hybridLabel=0;
    enum class CompanionOrder { Carry,Follow,Stay,Food,Hunt };
    struct CompanionMotion {
        bool loose=false;
        CompanionOrder order=CompanionOrder::Carry;
        Multiplayer::CompanionPose pose{};
        unsigned generation=0;
        std::optional<glm::dvec3> target;
        double repath=0,stalled=0,stride=0;
    } companionMotion;
    unsigned CarriedCompanion()const{return companionMotion.loose?0:companion.Riding();}
    void AdoptBaby(unsigned form);
    bool CompanionInReach();
    bool BeginCompanionFocus(bool prefer);
    void UseCompanion(int row);
    bool MoveCompanion(glm::dvec3 from,glm::dvec3 step);
    void StepCompanion(float seconds);
    void ShowGroundCompanions(glm::dvec3 eye,glm::vec3 seatOffset);
    std::array<std::uint8_t,Multiplayer::MaxPlayers> driverCompanions{};
    void VehicleAnimalImpact(float dt);
    void UpdateSuitFinish(float elapsed);
    float pendingMudStep=0;
    glm::dvec3 animalAimOrigin{},animalAimDirection{};
    int propActionModel=-1;
    double propActionStart=0;
    bool miningHeld=false,miningBeam=false;
    float miningCooldown=0;
    bool CanMineGround() const;
    glm::vec3 miningFrom{},miningTo{};
    void MineGround(glm::dvec3 eye,glm::dvec3 muzzle);
    double nextAnimalStrike=0;
    float animalStrikeDuration=0;
    bool CanHandleEquipment()const;
    double ItemReachScore(const ParkedVehicle& item,bool aimed);
    bool CanReachItem();
    bool BeginItemFocus(bool nearby=false);
    void UseItemControl(ShipAction action);
    double shipFocusStart=0,leaveSeatStart=-1;
    glm::vec2 shipCursor{},gripStart{},gripInput{};
    HelmAim helmAim{};
    ExplorerInteraction::Choice interactionChoice;
    glm::vec3 interactionOffset{};
    ShipAction heldGrip=ShipAction::None;
    unsigned shipPointer=0;
    bool InteractionView()const{return shipFocus || contextSearch.held;}
    int passengerPanelDeck=0;
    bool PassengerPanelActive()const;
    void EnforceCrewAccess();
    void BeginInteractionView();
    void BeginShipFocus();
    void ClearInteractionTarget();
    void EndShipFocus();
    struct ContextSearch {
        bool held=false,preferCompanion=false;
        double started=0,next=0;
    } contextSearch;
    void ScanInteractions(double now);
    ExplorerInteraction::DockControl DockControlScope()const;
    void UseShipControl(ShipAction action);
    ShipAction ShipControls(bool draw,bool quick=false);
    struct Rescue {
        unsigned target=Multiplayer::MaxPlayers, hinted=Multiplayer::MaxPlayers;
        unsigned passenger=Multiplayer::MaxPlayers, carrier=Multiplayer::MaxPlayers;
        Multiplayer::Carry style=Multiplayer::Carry::None;
        glm::dvec3 position{};
        glm::vec3 velocity{},outward{};
        SuitPhysics::Pose deckPose{};
    } rescue;
    SuitRagdoll deckRagdoll;
    void ToggleDeckRagdoll(const glm::vec3* incoming=nullptr);
    void FollowRescuer(const Multiplayer::Pose& carrier);
    void StepDeckRagdoll(float seconds);
    bool RescueSurface() const;
    bool RescueDeck() const;
    bool RescueBusy() const;
    unsigned RescueTarget(bool nearby=false);
    bool RescueInput(int key,int mods);
    void RescueMenu(ExplorerInteraction& view,glm::vec2 size) const;
    void UseRescueControl(ShipAction action);
    void SyncRescue(float seconds);
    void MoveRescueAnchor(glm::dvec3 delta);
    void PlacePassenger();
    void ResetRescue();
    bool RescuePartner(unsigned id) const;
    void ToggleShip(bool fighter=false,bool carrier=false,unsigned variant=0);
    unsigned shipVariant=0;
    ShrikeSlalom slalom;
    bool SlalomAvailable()const;
    void ToggleSlalom();
    std::array<unsigned,3> minerals{};
    MineField::Field deposits;
    int miningAim=-1;
    double miningDepth=MineField::range;
    bool mining=false;
    void SurveyRocks();
    void Mine(float dt);
    void ShowRocks(glm::dvec3 eye);
    bool carrierHull=false,cargoOpen=false;
    float cargoRamp=0;
    CargoFlight::Bindings freight;
    bool TaxiShip(float dt,glm::dvec3& front,glm::dvec3& viewUp,float right,float ahead,int vertical,bool controls);
    bool CarryShip(Multiplayer::ShipState& s,float dt=0);
    void FollowCargo();
    void ToggleCargoRamp();
    void OperateCargoGate(const Multiplayer::ShipState& ship,glm::dvec3 pelvis,bool helm);
    int NearbyChair()const;
    void UpdatePassenger();
    void MoveToChair(int seat,bool voluntary=false);
    bool UseChair();
    bool fighterHull=false;
    bool HasPulseBank()const{return Multiplayer::PulseEquipped(shipVariant,fighterHull) || GunnerSeat();}
    bool GunnerSeat()const;
    bool GunnerView()const;
    glm::vec3 GunnerAim()const;
    bool remoteSight=false;
    glm::vec2 turretAngles{};
    struct FighterView {
        Multiplayer::ShipState practice;
        PracticeFlight drill;
        Multiplayer::Pulse shot,reply;
        double firedAt=-1,nextFire=0,confirmedUntil=0,replyAt=-1,incomingUntil=0;
        struct Track {
            unsigned id=Multiplayer::MaxShips,generation=0;
            int model=SpawnCatalog::Ship;
            bool pinned=false,onTarget=false;
            glm::dvec3 sight{},lead{};
            double distance=0,closing=0,seconds=0;
            float hull=0;
        } track;
        bool queued=false,visible=false;
        float targetHealth=-1;
        glm::vec2 aim{};
        unsigned reticle[3]{};
    } fighterView;
    struct ShipBurst {
        int system,body;
        unsigned id,generation;
        glm::dvec3 position;
        double started;
        float radius;
        int effect=-1;
    };
    std::vector<ShipBurst> shipBursts;
    std::array<unsigned,Multiplayer::MaxShips> heardPulse{},heardTurret{},heardStarboard{};
    void LocalEffect(PlanetAudio::Effect effect,int system,int body,glm::dvec3 position);
    void ShipDestroyed(const Multiplayer::ShipState& ship,unsigned generation=0);
    void ItemAction(int model);
    void ArcadeBurst(const Multiplayer::GameAction& action);
    void ApplyGameHit(const Multiplayer::ActionEvent& event);
    bool CanFire()const;
    void PracticeShip();
    void UpdateFighter(double dt);
    void TrackFighter(glm::dvec3 eye,const std::vector<Multiplayer::ShipState>& targets);
    void ShowPulses(glm::dvec3 eye);
    void DrawFighterSight(int width,int height);
    struct GlassView {
        std::vector<PanelVertex> mesh;
        unsigned atlas=0;
        int power=-1;
    } glass;
    bool DrawFlightGlass(int width,int height);
    void FlyShip(float dt);
    bool ResolvePlayerContacts(int body,BodyPhysics::Body& actor,const glm::dmat3& axes,
                               bool ship,glm::dvec3 start,double* impactSpeed=nullptr) const;
    double FlightSurface(int body,glm::dvec3 up)const;
    ExplorerFlight::Water ShipWater(int body,glm::dvec3 localUp)const;
    double HullFloor(int body,glm::dvec3 localUp,unsigned variant)const;
    ExplorerFlight::Water SurveyWater(const ExplorerFlight& hull,unsigned variant)const;
    double FlightPressure(int body)const;
    Multiplayer::Session session;
    SpaTelevision spaTv;
    void SessionChanged();
#ifdef _WIN32
    HWND addressDialog=nullptr;
    std::future<std::string> publicLookup;
    std::future<std::vector<Multiplayer::Forward>> routerLookup;
    std::vector<Multiplayer::Forward> forwardedPorts;
    unsigned short invitePort=0;
    ULONGLONG routerDeadline=0;
    void ShowAddressDialog(bool joining);
    static INT_PTR CALLBACK AddressProcedure(HWND dialog,UINT message,WPARAM w,LPARAM l);
#endif
    bool typingChat=false,partyDraft=false;
    struct ShipNameEditor {
        unsigned ship=Multiplayer::MaxShips,generation=0;
        bool walking=false;
        std::string draft;
        bool Open()const{return ship<Multiplayer::MaxShips;}
    } shipNameEditor;
    bool ShipNameEditorValid()const;
    void DrawShipNameEditor(glm::vec2 viewport);
    bool EditingText()const{return typingChat || shipNameEditor.Open() || spawnMenu.open || inventoryOpen || catalogue.open || propImport.model || concourse.kiosk>=0 || (InPlayerMode() && Incapacitated());}
    std::string chatDraft;
    unsigned chatRevision=0;
    struct ChatHud {
        // Cache the composed panel between messages, including its viewport constraints.
        std::string draft,name;
        unsigned texture=0,revision=0;
        int width=0,height=0,viewportW=0,viewportH=0,dpi=0;
        bool typing=false,party=false;
    } chatHud;
    double chatUntil=0;
    void AppendChat(unsigned codepoint);
    bool DrawChat(int availableW,int availableH);
    Multiplayer::Pose localPlayer{};
    std::vector<CameraOptics::Flashlight> flashlights;
    unsigned lastVisitor=0;
    void ShareView(const glm::dvec3& eye,bool showCrew,glm::vec3 seatOffset,int height);
    struct VisitorFrame;
    bool ResolveVisitor(Multiplayer::Pose& pose,VisitorFrame& frame) const;
    void MeetPlayer(unsigned playerNumber=0);
    int priorLens=0;
    float priorField=0;
    double DepthBelowWater() const;
    glm::dmat3 FollowRotation(int target)const;
    bool FollowArrival(int body);
    void UpdateObserver(double previousTime, float realSeconds);
    void UpdateBlackHoleJourney(const glm::dvec3& previousCamera,float realSeconds);
    bool InTesseractRoom() const;
    double TesseractSpeed(bool boost=false) const;
    void AdjustTesseractSpeed(double factor);
    void MoveThroughInterior(const glm::dvec3& input,float realSeconds,bool boost);
    void MoveInterior(const glm::dvec3& displacement,float realSeconds);
    void UpdateWormholeTransit(const glm::dvec3& previousCamera,double previousTime,float realSeconds);
    void InitializeOverlay();
    void ReleaseOverlay();
    void ShowSpeedToast(double speed, bool starSystem);
    void ShowStatusToast(const std::string& text,bool compact=true);
    void ShowZoomToast(bool force=false);
    void SetMagnitudeLimit(float value);
    void SetGalaxyMagnitudeLimit(float value);
    double CameraMagnification() const;
    float EffectiveMagnitudeLimit() const;
    float EffectiveGalaxyMagnitudeLimit() const;
    void SyncCameraMagnitude();
    void RenderSpeedToast();
    void ApplyVisionProfile(int profile);
    void LookAtPlanet();
    void SetVehicleView(int vehicle);
    void HandleInterfaceCommand(int id, int notification);
    void OpenMainMenu();
    void StartSolarSystem();
    void StartGargantua();
    void StartQuantum(int index);
    void RefreshSystemCatalogue();
    void ToggleGeneratedObjects();
    void SelectCatalogue(int id);
    void EnterSelectedSystem(bool overview,bool continuousFlight=false);
    bool BeginSystemFlight(const NavigationEntry* destination=nullptr,bool piloted=false,bool engage=false);
    bool SaturnApproachSelected()const;
    void PlanDeparture(double standOff);
    void EngageFTL();
    const char* FlightBlockReason(int destination)const;
    bool FtlPathClear(glm::dvec3 from,glm::dvec3 to)const;
    void AdvanceSystemFlight(double seconds);
    void CancelSystemFlight();
    void RefreshPanel();
    void RefreshObjectEditor();
    void ResizeInterface();
#ifdef _WIN32
    void ToggleFullscreen();
    void RefreshServerMenu();
    void UpdatePerformanceMenu();
    bool fullscreen = false;
    WINDOWPLACEMENT windowedPlacement{};
    LONG_PTR windowedStyle = 0;
#endif
    void SyncCameraAngles();
    void PrepareCurrentBrowser();
    void UpdateNearbySystem();
    void OpenNavigation(NavigationPanel::Mode mode);
    NavigationEntry CurrentNavigationObject();
    void ActivateNavigation(NavigationPanel::Action action,const NavigationEntry& entry);
    void GoToNavigation(const NavigationEntry& entry);
    void UpdateNavigationAnchor();
    bool showWireframe = true;
    int frameLimit = 120; // Zero disables pacing during active rendering.
    static constexpr int PresetCommand=1355,ResolutionCommand=1359,GraphCommand=1363;
    int performancePreset=1,renderPercent=0;
    float renderedSceneScale=1.f;
    PerformanceGraph performanceGraph;
    void ApplyPerformancePreset(int level);
    float blackHoleResolution = .5f;
    bool adaptiveBlackHoleQuality=true;
    double lastBlackHoleCameraChange=-1e30;
    float renderedBlackHoleScale=0;
    float lensFlareStrength = .45f;
    bool sceneCacheValid = false;
#ifdef RENDER_ENGINE_DX12
    unsigned PrepareReflectionSky(bool catalogue);
    SkyCubeCapture<384> reflectedEnvironment, pendingReflectionEnvironment;
    glm::dvec3 reflectionSkyOrigin{0};
    glm::dvec3 pendingReflectionCamera{0};
    double reflectionSkyTime=0, reflectionSkyUpdated=0;
    double pendingReflectionTime=0;
    int pendingReflectionFace=-1;
    int reflectionSkySystem=0;
    bool reflectionSkyCatalogue=false;
    unsigned reflectionSkyTexture=0;
#endif
    bool idleFrame = false;
    std::array<double,25> lastSceneSignature = {};
    NavigationEntry navigationScope,navigationSelection;
    bool navigationSelectionValid=false;
    std::string navigationAnchorName;
    glm::dvec3 navigationAnchorAu=glm::dvec3(0),navigationLocalAu=glm::dvec3(0);
    ControlsPanel controlsPanel;
    AppMenu mainMenu;
    ScenePanel scenePanel;
    StarSystem starSystem;
    StarSystem previewSystem;
    SystemFlight flight;
    struct FlightView {
        bool fixed=false,surface=false,saturnApproach=false;
        double ignitionDeadline=0;
        // Keep the helm reserved for the flight computer until the server
        // confirms the arrival body, even if its owner is walking on deck.
        unsigned awaitingArrival=Multiplayer::MaxShips;
        int craft=0;
        NavigationEntry site;
        glm::dvec3 eye{};
        glm::dmat3 axes{1};
        float startFov=0,endFov=0;
    } flightView;
    // The pilot simulates the route. Crew keep their deck coordinates in the
    // departure frame until the authoritative ship arrives in its new frame.
    struct PassengerWarp {
        unsigned owner=Multiplayer::MaxShips;
        float strength=0,elapsed=0;
    } passengerWarp;
    bool PassengerWarping()const{
        return pilot.Active() && replica && riding<Multiplayer::MaxShips && passengerWarp.owner==riding;
    }
    SystemLoader systemLoader;
    std::unique_ptr<StarSystem> arrivingSystem;
    float wormholeCooldown=0;
    unsigned gargantuaPortalSky=0,solarPortalSky=0;
    QuantumSimulation quantum;
    bool starSystemReady = false;
    bool quantumReady = false;
    bool inStarSystem = false;
    bool quantumMode = false;
    bool trajectories = true;
    int pendingSystemTarget = 0;
    int activeSystemTarget = -2;
    glm::dvec3 systemOriginAu = glm::dvec3(0);
    double cameraClockRate=1;
    VehicleInterior vehicleInterior;
    EnduranceEva eva;
    EnduranceCabin stationCabin;
    CabinMotion::Gesture stationGesture;
    enum class StationMode { Off, Walking, Helm, Chase };
    bool AtStationHelm() const {return stationMode==StationMode::Helm || stationMode==StationMode::Chase;}
    StationMode stationMode=StationMode::Off;
    bool AtStationConsole() const {
        return AtStationHelm() ||
               (stationMode==StationMode::Walking && stationCabin.AtControls());
    }
    glm::mat3 evaFrame{1};
    ModelPhysics modelPhysics;
    unsigned floorVao=0,floorVbo=0;
    ObjectEditor objectEditor;
    int interiorVehicle=0;
    glm::dmat3 lastCabinRotation=glm::dmat3(1);
    int quantumRateIndex = 2;
    bool quantumPlaying = false;
    static constexpr int UnlimitedFpsCommand = 1304;
    static constexpr int ShadowCommand = 1305;
    ShadowQuality shadowQuality=ShadowQuality::Medium;
    void SetShadowQuality(ShadowQuality quality);
    struct RasterQuality {
        ShadowQuality shadows;
        float resolution;
        int rayBudget;
    };
    std::optional<RasterQuality> rasterQuality;
    static constexpr int WeatherModeCommand=1364,WeatherInternetCommand=1366;
    static constexpr int AuroraCommand=1373,AuroraInternetCommand=1378;
    bool weatherInternetAllowed=false;
    bool liveWeather=false,awaitingWeather=false,hasWeatherReading=false;
    EarthWeatherLive earthWeatherLive;
    void SetWeatherEnabled(bool enabled);
    void SetLiveWeather(bool live);
    void UpdateLiveWeather(bool settingsChanged);
    bool SubmitWeatherCommand(const std::string& draft);
    AuroraMode auroraMode=AuroraMode::Randomized;
    AuroraLive auroraLive;
    float liveAuroraKp=-1.f;
    bool awaitingAurora=false;
    void SetAuroraMode(AuroraMode mode);
    void UpdateAurora(bool settingsChanged);
    static constexpr int WeatherMenuCommand = 1380;
    static constexpr int RayTracingMenuCommand = 1381;
    static constexpr int EnvironmentalAudioMenuCommand = 1382;
    static constexpr int FlashlightMenuCommand = 1383;
    static constexpr int FlashlightBrightnessCommand = 1384;
    static constexpr int FlashlightReachCommand = 1388;
    static constexpr int FlashlightAdaptiveCommand = 1392;
    static constexpr int FlashlightStaticCommand = 1393;
    static constexpr int HideGeneratedCommand = 1394;
    static constexpr int WildlifeGoreCommand = 1396;
    int wildlifeGore=1;
    bool flashlightEnabled=false, flashlightAdaptive=true;
    int flashlightBrightness=1, flashlightReach=2;
    enum class WindSource { World,ShipExterior,Cabin,Freefall };
    WindSource windSource=WindSource::World;
    void UpdateWindListener(float elapsed,const glm::dvec3& movementAu);
    void UpdateEnvironmentalAudio(float elapsed,double previousTime,const glm::dvec3& movementAu={});
    PlanetAudio::Player environmentAudio;
    bool environmentAudioEnabled=true;
    float lastPackThrust=0;
    float audioSampleElapsed=.08f;
    glm::vec3 audioVelocity{0};
    double lastAudioTime=0;
    bool weatherEnabled = true;
    Multiplayer::WeatherOverride localForecast{};
    CameraOptics optics;
    CameraOptics::PostProcessing postProcessing;
    static constexpr int PostCommand=2800;
    static constexpr int SkinScatteringCommand=2810;
    bool opticsReady = false;
    int visionProfile = LensCalibration::defaultProfile;
    float lensAspect = static_cast<float>(WIDTH) / HEIGHT;
    float exposureEv = 0.0f;
    float limitingMagnitude=7;
    float galaxyLimitingMagnitude=14;
    float appliedMagnitudeLimit=-100;
    bool hdrMode = true;
    bool landed = false;
    CameraMotion::SurfaceAnchor planetLanding;
    bool observerGravity = false;
    bool horizonReached = false;
    int landedPlanet = 0;
    int selectedTarget = -1;
    bool photonView = false;
    OrbitalMechanics::ParticleState observer = {};
    KerrSpacetime::Observer kerrObserver = {};
    bool kerrObserverValid=false;
    double observerSpin=.8,observerCharge=0,pendingObserverProper=0;
    int observerSourceId=0;
    BlackHoleJourney blackHoleJourney;
    TesseractScene tesseractScene;
    bool interiorLanding=false,interiorGrounded=false,interiorDrift=false;
    double tesseractSpeedMetres=TesseractSpace::defaultFlightSpeed;
    double interiorVerticalSpeed=0;
    glm::dvec3 interiorVelocityAu{0};

    GLFWwindow* window;
    BlackHole blackHole;
    // The search future must be destroyed before either catalogue.
    NavigationCatalog navigationCatalog;
    NavigationPanel navigationPanel;
    bool blackHoleReady = false;
    bool showBlackHole = false;
    bool followPlanet = false;
    bool followSpacecraft = false;
    bool followSelected = false;
    bool followSelectedRotation = false;
    glm::dmat3 lastSelectedRotation = glm::dmat3(1);
    int followingTarget = -1;
    glm::dvec3 lastSelectedPosition = glm::dvec3(0);
    glm::dvec3 lastPlanetPosition = glm::dvec3(0.0);
    glm::dvec3 lastSpacecraftPosition = glm::dvec3(0.0);
    bool mouseCaptured = false;
    bool zoomDragging = false;
    double cameraSpeed = 1.0;
    float fieldOfView = LensCalibration::NavigationFieldOfView(LensCalibration::defaultProfile,float(WIDTH)/HEIGHT);
    double simulationTime = 0.0;
    double localTime = 0.0;
    bool simulationPlaying = false;
    int timeRateIndex = 0;
    float titleUpdateElapsed = 0.0f;
    bool showingDefaultCube = true;
    unsigned int overlayProgram = 0;
    struct OverlayUniforms {
        int bounds,opacity,overlay;
    } overlayUniform{};
    unsigned int overlayVao = 0;
    unsigned int overlayVbo = 0;
    unsigned int overlayTexture = 0;
    unsigned int rockTexture=0;
    int rockWidth=0,rockHeight=0,rockKind=-1,rockDpi=0;
    int overlayWidth = 0;
    int overlayHeight = 0;
    double speedToastUntil = 0.0;
    double toastEntered = 0.0;
    double nextZoomToast=0;
};
