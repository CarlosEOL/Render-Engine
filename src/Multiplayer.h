#pragma once
#include "FleetVariants.h"
#include "Disco.h"
#include "AtmosphericFlight.h"
#include "SuitPhysics.h"
#include "Appearance.h"
#include "CrewWeather.h"
#include "RingDeck.h"
#include "PickupItems.h"
#include "Economy.h"
#include "LoungeGames.h"
#include "SharedProp.h"
#include "WheelRig.h"
#include "WeatherOverride.h"
#include "Wildlife.h"
#include <array>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace MineField {struct SurveyPose;struct Field;}
namespace Multiplayer {
constexpr unsigned short DefaultPort=27840;
constexpr unsigned MaxPlayers=8;
constexpr unsigned VehiclesPerPlayer=20;
constexpr unsigned MaxShips=MaxPlayers*VehiclesPerPlayer;
constexpr unsigned GroundShipLimit=10,SpaceShipLimit=3;
constexpr unsigned ShipLimit(bool grounded){return grounded?GroundShipLimit:SpaceShipLimit;}
static_assert(GroundShipLimit+SpaceShipLimit<=VehiclesPerPlayer);
// System-centred, non-rotating metre frame for ships and suits in deep space.
constexpr int StellarBody=126;
// Lounge fixtures are keyed by hull. Placed stations use separate ranges
// for a player's surface fleet and their single deck attachment.
constexpr unsigned surfaceGameBase=MaxShips,deckGameBase=2*MaxShips,gameLimit=deckGameBase+MaxPlayers;
constexpr unsigned MaxShipNameBytes=32;
// Reserved seat byte, separate from numbered cabin and salon chairs.
constexpr unsigned HelmSeat=255;
struct ModeratorCandidate {
    unsigned slot,ticket; // Host-local occupant generation, never the network credential.
    std::string name;
    bool moderator;
};
constexpr double FtlCostKg(int fromSystem,int toSystem){
    return fromSystem==toSystem?200.:800.;
}
constexpr unsigned StationLimit=13;
constexpr double HubRadius=360.,ModuleReach=40.;
constexpr unsigned HubPorts=12;
// Each personal slot holds a single spacecraft or surface vehicle.
constexpr unsigned ShipId(unsigned player,unsigned slot){
    return player<MaxPlayers && slot<VehiclesPerPlayer?slot*MaxPlayers+player:MaxShips;
}
constexpr unsigned ShipPlayer(unsigned id){return id<MaxShips?id%MaxPlayers:MaxPlayers;}
constexpr unsigned ShipSlot(unsigned id){return id<MaxShips?id/MaxPlayers:VehiclesPerPlayer;}
enum class DockPhase : std::uint8_t { Idle, Requested, Approved, Linked };
struct DockStatus {
    enum class Control : std::uint8_t { Local, Source, Target, AskSource, AskTarget };
    unsigned token=0,request=0;
    std::uint8_t source=MaxShips,target=MaxShips;
    // Keep the original wire footprint. The low nibble identifies the
    // requester during approach, then the pilot holding the shared helm.
    std::uint8_t pilot:4=MaxPlayers;
    Control control:4=Control::Local;
    DockPhase phase=DockPhase::Idle;
    unsigned Other(unsigned id)const{return id==source?target:id==target?source:MaxShips;}
    unsigned Controller()const{
        if(phase!=DockPhase::Linked)return MaxShips;
        return control==Control::Source?source:control==Control::Target?target:MaxShips;
    }
    unsigned Anchor()const{return Controller()==source?source:target;}
    unsigned Follower()const{return Other(Anchor());}
    unsigned Requester()const{
        if(phase==DockPhase::Requested)return source;
        if(phase!=DockPhase::Linked)return MaxShips;
        return control==Control::AskSource?source:control==Control::AskTarget?target:MaxShips;
    }
    unsigned Recipient()const{
        const auto id=Requester();
        // A borrowed helm must not allow either owner to grant themselves
        // flight control over the other player's hull.
        return phase==DockPhase::Linked && ShipPlayer(Other(id))==pilot?id:Other(id);
    }
    bool OfferedTo(unsigned owner)const{
        return token && owner<MaxPlayers && ShipPlayer(Recipient())==owner &&
               ShipPlayer(source)!=ShipPlayer(target);
    }
};
static_assert(sizeof(DockStatus)==12 && MaxPlayers<16);
struct Forward {
    unsigned short local,external;
    bool operator==(const Forward&)const=default;
};
// This base is the fixed-size prop in a player pose and the original fleet
// wire record. Wheel animation is an optional companion to a fleet update.
struct PropPose {
    int model=-1,system=0,body=-1;
    unsigned seed=0;
    glm::dvec3 position{};
    glm::mat3 axes{1};
    glm::vec3 velocity{};
    float health=1,wear=0;
    unsigned driver=MaxPlayers;
    // Preserve the passenger ID + 1 in the low byte of the old seat word.
    std::uint8_t childSeat=0,modMask=0;
    std::array<std::uint8_t,2> wornMods{}; // Chest and back, even with an empty hand.
    // In prop slots only, higher driver IDs encode a deck
    // attachment. The pose is hull-local in metres and seed pins the hull generation.
    unsigned DeckShip()const{
        const auto code=driver&255u;
        return code>MaxPlayers && code<=MaxPlayers+MaxShips?code-MaxPlayers-1:MaxShips;
    }
    unsigned DeckSerial()const{return driver>>8;}
    // An unoccupied world prop in free flight. It uses planet-frame
    // coordinates, never the compressed deck attachment coordinates.
    static constexpr unsigned freeFlight=MaxPlayers | 0x100u;
    bool Drifting()const{return driver==freeFlight;}
    void SetDeckShip(unsigned ship,unsigned generation,unsigned serial=1){
        driver=(serial<<8)|(MaxPlayers+1+ship);seed=generation;
    }
};
struct VehiclePose : PropPose {
    WheelRig::Poses wheels{};
};
using SurfaceFleet=std::array<VehiclePose,VehiclesPerPlayer>;
struct VehicleControl { std::uint8_t target=MaxPlayers,keys=0,slot=0; };
struct CompanionPose {
    // Feet in rotating planet metres, or hull-local metres when walking is ship ID + 1.
    glm::dvec3 position{};
    glm::mat3 axes{1};
    int system=-2,body=-1;
    unsigned walking=0,form=0; // Zero form removes the independently moving companion.
    float gait=0;
};
enum class Carry : std::uint8_t { None, Back, Shoulder };
constexpr double CarryReachMetres=2.5;
enum class SocialAction : std::uint8_t { None, HoldHands, Kiss, Procreate };
enum class SocialStatus : std::uint8_t { None, Pending, Active };
constexpr double SocialReachMetres=2.5,SocialRequestSeconds=12.,KissSeconds=3.,ProcreateSeconds=4.;
struct SocialState {
    SocialAction action=SocialAction::None;
    SocialStatus status=SocialStatus::None;
    unsigned initiator=MaxPlayers,partner=MaxPlayers,serial=0;
    double elapsed=0; // Real seconds since the request or the host's acceptance.
};
struct Pose {
    glm::dvec3 position{}; // AU in a system, or in the body's rotating frame
    glm::mat3 axes{1};
    SuitPhysics::Pose bones{};
    int system=-2,body=-1;
    enum : int {Hidden,Camera,Suit,Ship};
    int mode=Hidden;
    glm::vec3 radial{0,1,0};
    float throttle=0;
    float hatch=0,rampFoot=-2.25f;
    // Preserve the original 32-bit walking slot. Camera and suit poses use
    // the upper three bytes for light, ship poses for the local burn axis.
    std::uint8_t walking=0,adaptiveLamp=0;
    std::uint16_t candela=0;
    glm::vec3 crew{};
    PropPose prop{};
    VehicleControl controls{};
    // Voluntary ragdoll and dry surface eligibility. Only the host pairs suits.
    // Keep the flags together so an eight-player snapshot fits one datagram.
    std::uint8_t ragdoll=0,rescuable=0,fighter=0;
    std::uint8_t carrier:5=0;
    std::uint8_t style:3=0;
    std::uint8_t companion=0;
    // Hull variants fit one byte, leaving a byte for the equipped suit
    // without increasing the 1200-byte player snapshot.
    std::uint8_t variant=0,outfit=0;
    std::uint8_t propMotion=0,sleepSlot=0; // Former padding. Zero when awake, otherwise the berth position + 1.
    SuitInventory inventory{};
    // Placement stays fixed as the simulated prop moves. deckYaw is in
    // radians about the hull's up axis, measured from +Z toward +X.
    glm::vec3 deckSpawn{};
    float deckYaw=0;
    float ramp=0; // Ship animation fraction. WirePose reuses the suit-only sleep slot.
    std::uint8_t haircut=0; // Cosmetic choice per avatar, packed separately by WirePose.
    std::uint8_t visorRaised=0; // Cosmetic only, independent of the equipped helmet.
    Appearance::Look look{}; // Visual only. The host still owns purchased outfit bits.
    CrewWeather::Exposure weather{};
    std::uint8_t vitality=0; // Visual state only. Never confers interaction rights.
    void SetShipThrust(glm::vec3 direction);
    glm::vec3 ShipThrust()const;
    // Attached suits reuse the ship-only fields so seats need no extra
    // bytes in the datagram. These values drive visuals only.
    void SetPilotSticks(glm::vec4 sticks){radial=glm::vec3(sticks);throttle=sticks.w;}
    glm::vec4 PilotSticks()const{
        const glm::vec4 sticks(radial,throttle);
        return glm::all(glm::lessThanEqual(glm::abs(sticks),glm::vec4(1)))?sticks:glm::vec4(0);
    }
};
struct Visitor {
    unsigned id;
    Pose pose;
    float cargoRamp=0; // Resolved locally from the ship snapshot.
    // Local estimate only, in rotating planet or hull-local metres per second.
    glm::dvec3 suitVelocity{};
};
// Ships persist independently of the owner's avatar. Positions and velocities
// are metres and m/s in the rotating parent frame. Thrust is hull-local.
struct ShipState {
    unsigned owner=MaxShips,pilot=MaxPlayers; // flat ship ID, player ID
    int system=-2,body=-1;
    glm::dvec3 position{},velocity{},orbitNormal{},angularVelocity{};
    glm::mat3 axes{1};
    glm::vec3 thrust{};
    double fuel=16000,speedLimit=1100;
    float throttle=0,hatch=0,rampFoot=-2.25f;
    unsigned grounded=0;
    std::uint8_t powered=0,open=0,rampEnabled=0;
    // Host-only impact serial shares the remaining flag bits before ramp.
    std::uint8_t gearUp:1=0,manualGear:1=0,floorDock:1=0,impactSerial:5=0;
    float ramp=0;
    unsigned assist=0;
    std::uint8_t inertial=0,stabilizing=0,fighter=0,carrier=0;
    // Keep the 256-byte wire layout. Two independent cabinet switches
    // share the high bits of the landing-mode byte.
    std::uint8_t landingMode:6=0,fridges:2=0;
    // Zero is normal flight. 1..63 encode a sealed FTL cabin and its sky
    // blend, including a zero-opacity first and last frame.
    std::uint8_t gravity:1=0,shower:1=0,warp:6=0;
    RingDrive rotor;
    float health=1,wear=0;
    AtmosphericFlight::Coating coating{};
    // Preserve the 256-byte packet and both legacy endpoint values. The
    // high half of the old switch is the distance left to its target.
    std::uint16_t cargoOpen=0,cargoTravel=0;
    std::uint16_t variant=0;
    std::uint8_t stationParent=MaxShips,stationPort=0;
    bool Moored()const{return stationParent<MaxShips;}
    std::array<unsigned,3> minerals{}; // Iron, nickel and ice in kilograms.
    bool GateReady()const{return cargoOpen && !cargoTravel;}
    bool GateSealed()const{return !cargoOpen && !cargoTravel;}
    float GateOpening()const{return float(cargoOpen?65535-cargoTravel:cargoTravel)/65535.f;}
    void SetGateOpening(float phase){
        const int step=int(glm::clamp(phase,0.f,1.f)*65535.f+.5f);
        cargoTravel=std::uint16_t(cargoOpen?65535-step:step);
    }
    void TargetGate(bool openGate){
        if(bool(cargoOpen)==openGate)return;
        // Reversing in mid-swing keeps the hinge at the same angle.
        cargoTravel=std::uint16_t(65535-cargoTravel);
        cargoOpen=openGate;
    }
    void SetGravity(bool enabled){
        gravity=enabled;
        if(variant==EnduranceHull)rotor.off=!enabled;
    }
    bool HasFtl() const {return FtlEquipped(variant,fighter);}
    bool Warping() const {return warp!=0;}
    float WarpStrength() const {return warp?(warp-1)*(1.f/62.f):0.f;}
    // In the moving mouth frame the orbit vector stores passage direction and time.
    bool InPassage() const {return body==127 && orbitNormal!=glm::dvec3(0);}
    bool InTransit() const {return Warping() || InPassage();}
};
// For a detached EVA suit only, negative hatch encodes -(ship ID + 1)
// and crew holds the pelvis relative to the visible door's hull.
void TrackEvaAirlock(Pose& suit,const std::vector<ShipState>& ships);
struct Pulse {
    unsigned owner=MaxShips,target=MaxShips;
    int system=-2,body=-1;
    glm::dvec3 start{},end{};
    float age=0;
    glm::mat3 axes{1};
    bool turret=false;
    std::uint8_t battery=0;
};
// Surface actions are in the planet's rotating metre frame. Only the host
// resolves a client intent into a target and remaining game health.
struct GameAction {
    unsigned actor=MaxPlayers;
    int model=-1,system=-2,body=-1;
    glm::dvec3 origin{},direction{};
    double reach=0;
};
enum class HitKind : unsigned { None, Suit, Vehicle, Ship };
struct GameHit {
    HitKind kind=HitKind::None;
    unsigned id=0;
    double distance=0;
};
struct ActionEvent {
    unsigned actor=MaxPlayers;
    int model=-1,system=-2,body=-1;
    glm::dvec3 origin{};
    GameHit hit{};
    float health=1;
    unsigned seed=0; // Planet seed of a surface vehicle.
    int vehicleModel=-1;
    // Hull loss only. Reuse the four trailing padding bytes in ActionEvent.
    std::uint8_t pilot=MaxPlayers;
    std::array<std::int8_t,3> seatMotion{}; // Hull axes, half metres per second.
    glm::dvec3 SeatMotion()const{return glm::dvec3(seatMotion[0],seatMotion[1],seatMotion[2])*.5;}
};
struct TvState {
    std::string url;
    double seconds=0;
    bool playing=false;
    unsigned revision=0;
    unsigned controller=MaxPlayers;
};
class Session {
public:
    Session();
    ~Session();
    bool Start(int argc,char** argv);
    bool Host(unsigned short port=DefaultPort,bool dedicated=false,bool loopbackOnly=false);
    // An explicit port in the pasted IPv4:port takes precedence over fallbackPort.
    bool Join(const std::string& address,unsigned short fallbackPort=DefaultPort);
    bool DirectHost() const;
    std::vector<std::string> LocalAddresses() const;
    // Read existing local gateway mappings without blocking the simulation.
    std::future<std::vector<Forward>> FindForwards() const;
    bool UseForward(Forward rule);
    // Blocking HTTPS lookup. Call only on request, off the simulation thread.
    static std::string PublicAddress(unsigned short port);
    bool Steam(unsigned long long host=0);
    bool Invite();
    void Leave();
    bool Active() const;
    // A listening socket or a pending join alone doesn't restrict solo playback.
    bool Connected() const;
    unsigned short BoundPort() const;
    bool Client() const;
    std::string Status() const;
    // The host owns the simulation clock. Rendering and input stay local.
    void Tick(const Pose& local,double& seconds,int& rate,bool& playing);
    // Shared real seconds for station mechanisms, independent of time warp.
    double StationSeconds() const;
    bool commsEnabled=true;
    // Blocks only on a dedicated host. Call between simulation ticks.
    void WaitForActivity();
    std::vector<Visitor> Visitors(std::size_t extraCapacity=0) const;
    void SampleVisitors(std::vector<Visitor>& out,std::size_t extraCapacity=0)const;
    glm::vec4 PilotSticks(unsigned player,unsigned ship) const;
    unsigned Self() const;
    bool PlayerConnected(unsigned slot) const;
    // Host-measured gameplay round trip. The host has 0 ms, unavailable samples -1.
    int PingMs(unsigned slot) const;
    using LocationLookup=std::string (*)(int system,int body,const glm::dvec3& positionAu,double seconds);
    static void SetLocationLookup(LocationLookup lookup);
    std::string PlayerLocation(unsigned slot,double seconds) const;
    void RequestCarry(unsigned passenger,Carry style);
    void ReleaseCarry(); // Either participant can end the carry.
    unsigned CarrierOf(unsigned passenger) const;
    unsigned PassengerOf(unsigned carrier) const;
    Carry CarryStyle(unsigned passenger) const;
    SocialState SocialOf(unsigned player) const;
    bool RequestSocial(unsigned target,SocialAction action);
    bool AcceptSocial(unsigned serial=0);
    bool DeclineSocial(unsigned serial=0);
    bool CancelSocial(unsigned serial=0);
    bool ConsumeNewBaby(); // Only the initiator receives a completed family event.
    void PublishVehicles(const SurfaceFleet& fleet);
    // Settled scenery only. The actively held or moving item stays in Pose.
    void PublishPlacedProps(const std::vector<PropPose>& props);
    const std::vector<PropPose>& PlacedProps(unsigned owner)const;
    unsigned PlacedRevision(unsigned owner)const;
    const SurfaceFleet& Vehicles(unsigned player) const;
    // Replicated deck cargo outlives a hidden avatar. Valid until the next update.
    const PropPose* DeckProp(unsigned player) const;
    void PublishCompanion(const CompanionPose& companion);
    CompanionPose CompanionOf(unsigned player) const;
    std::vector<ShipState> Ships() const;
    // Ascending flat owner IDs. Reuses storage across render frames.
    void SampleShips(std::vector<ShipState>& out)const;
    std::optional<ShipState> ShipById(unsigned owner) const;
    bool TakeShipImpact(unsigned owner);
    // Playback advances in real seconds. Empty URLs stop playback. The
    // caller decides whether to open a received address on this device.
    TvState ShipTv(unsigned owner) const;
    bool SetShipTv(unsigned owner,const std::string& url,double seconds,bool playing);
    bool ClubCommand(unsigned owner,int command);
    Disco::Mix ClubMix(unsigned owner) const;
    unsigned ShipGeneration(unsigned owner) const;
    // An empty nickname keeps the catalogue model name.
    std::string ShipNickname(unsigned owner) const;
    bool RenameShip(unsigned owner,const std::string& name);
    // Only the owner may take an unladen ship into interstellar flight.
    bool CanStartFtl(const ShipState& ship) const;
    void PublishWarp(unsigned owner,float envelope);
    // Validate the body's type and radial distance for jumps and extraction.
    static void SetBodyCheck(bool (*check)(int system,int body,double distanceMetres,bool mining));
    // A host samples the water column in the rotating planet frame, even
    // when its own camera is in a different system or it runs headless.
    using ImmersionCheck=bool (*)(const ShipState&,double seconds);
    static void SetImmersionCheck(ImmersionCheck check);
    // Only the pilot (or owner of an empty ship) publishes motion. The host
    // arbitrates seat requests and the door target, including for its own ship.
    void PublishShip(const ShipState& ship,const MineField::SurveyPose* extraction=nullptr);
    // Capture the exact receiver frame used by the docking controller. Only
    // the presentation copy is adjusted, after local hull overrides.
    void SetDockApproach(const ShipState& follower,const ShipState& receiver);
    void AlignDockingView(std::vector<ShipState>& ships,const ShipState& local) const;
    void SyncSurvey(MineField::Field& field)const;
    void FirePulse(unsigned owner);
    void FireTurret(unsigned owner,glm::vec3 aim);
    std::vector<Pulse> Pulses() const;
    unsigned PulseSerial(unsigned owner,bool turret=false,unsigned battery=0) const;
    unsigned HubTarget(unsigned hub) const;
    bool HubProtected(unsigned hub,unsigned target) const;
    bool Designate(unsigned hub,unsigned generation,unsigned target,unsigned targetGeneration);
    bool SubmitAction(const GameAction& action);
    std::vector<ActionEvent> ConsumeHits();
    void DismissShip(unsigned owner);
    // A scan asks the hull owner to authorize a guest for this generation.
    // PendingCard returns MaxPlayers when no request needs attention.
    bool CanAccess(unsigned ship,unsigned player) const;
    bool CrewAccess(unsigned ship) const;
    void ScanCard(unsigned ship);
    unsigned PendingCard(unsigned ship) const;
    void DecideCard(unsigned ship,unsigned player,bool allow);
    void RevokeCards(unsigned ship);
    void RequestPilot(unsigned owner); // MaxShips releases flight control.
    // A HelmSeat claim reserves the chair without assigning flight control.
    // The host consumes the reservation when it grants the pilot request.
    void RequestSeat(unsigned ship,unsigned seat); // MaxShips stands up.
    int SeatOf(unsigned player) const;
    unsigned SeatedShip(unsigned player) const;
    void SetHatch(unsigned owner,bool open);
    void SetRamp(unsigned owner,bool enabled);
    void SetCargoGate(unsigned owner,bool open);
    // Docking also actuates the other locally owned ship in the same tick.
    void SetDockPort(unsigned owner,bool enabled);
    DockStatus Docking(unsigned ship)const;
    bool SetDockControl(unsigned ship,bool whole);
    void BurnDockJets(unsigned drivingShip,double kilograms);
    unsigned RequestDock(unsigned from,unsigned to,bool automatic=false);
    void CancelDock(unsigned from,unsigned to,unsigned request);
    DockStatus IncomingDock()const;
    bool AnswerDock(const DockStatus& offer,bool accept);
    void SetGravity(unsigned owner,bool enabled);
    void SetShower(unsigned owner,bool enabled);
    void SetFridge(unsigned owner,int index,bool open);
    void SetCentrifuge(unsigned owner,bool enabled);
    Wildlife::View* Animals();
    bool ChatReady() const;
    WeatherOverride Weather() const;
    std::vector<ModeratorCandidate> Moderators() const;
    bool SetModerator(unsigned slot,unsigned ticket,bool enabled);
    Economy::Wallet Balance() const;
    std::uint8_t StationOutfit() const;
    unsigned StationOwned() const;
    bool Buy(Economy::Order order);
    Lounge::View TableView() const;
    // The focused player sees their own hand. Other stations expose only public cards.
    Lounge::View TableScene(unsigned source,unsigned station,float& spinFrame) const;
    bool PlayTable(unsigned ship,unsigned station,Lounge::Move move,unsigned discard=0);
    bool SandboxMarket() const;
    bool Sell(Economy::Order order);
    bool TakeSale(Economy::Receipt& receipt);
    const Economy::Order* PendingSale() const;
    bool SalePending() const{return PendingSale()!=nullptr;}
    // A direct server assigns IDs as first + index in this session's catalog.
    // Client submissions are queued until the host validates the model.
    bool SubmitProp(SharedProp::Asset asset);
    const SharedProp::Catalog& Props() const;
    unsigned PropRevision() const;
    // Only local keyboard input can request a move. Zero means no target.
    bool SubmitChat(const std::string& text,unsigned& teleportPlayer);
    std::string PlayerName(unsigned slot) const;
    bool SendChat(const std::string& text);
    const std::vector<std::string>& ChatHistory() const;
    unsigned ChatRevision() const;
    static int Server(int argc,char** argv);
    static int Check();
private:
    struct State;
    ShipState SampleShip(unsigned owner,double now) const;
    // The local fleet survives leaving a session or joining a different host.
    struct LocalName {std::string text;unsigned revision=0;};
    std::array<LocalName,VehiclesPerPlayer> shipNames{};
    void SyncShipNames(double now);
    std::unique_ptr<State> state;
};
}
