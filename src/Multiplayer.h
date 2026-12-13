#pragma once
#include "SuitPhysics.h"
#include "PickupItems.h"
#include "Wildlife.h"
#include <array>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace Multiplayer {
constexpr unsigned short DefaultPort=27840;
constexpr unsigned MaxPlayers=8;
constexpr unsigned VehiclesPerPlayer=20;
constexpr unsigned MaxShips=MaxPlayers*VehiclesPerPlayer;
// Variant 0 retains the Explorer, fighter and carrier flags. The two
// passenger yachts are 1/2, Prospector and Borealis are 3/4.
constexpr unsigned MineralCapacity(unsigned variant){
    return variant==3?2000u:variant==4?12000u:0u;
}
// Each personal slot holds a single spacecraft or surface vehicle.
constexpr unsigned ShipId(unsigned player,unsigned slot){
    return player<MaxPlayers && slot<VehiclesPerPlayer?slot*MaxPlayers+player:MaxShips;
}
constexpr unsigned ShipPlayer(unsigned id){return id<MaxShips?id%MaxPlayers:MaxPlayers;}
constexpr unsigned ShipSlot(unsigned id){return id<MaxShips?id/MaxPlayers:VehiclesPerPlayer;}
struct Forward {
    unsigned short local,external;
    bool operator==(const Forward&)const=default;
};
struct VehiclePose {
    int model=-1,system=0,body=-1;
    unsigned seed=0;
    glm::dvec3 position{};
    glm::mat3 axes{1};
    glm::vec3 velocity{};
    float health=1,wear=0;
    unsigned driver=MaxPlayers;
};
using SurfaceFleet=std::array<VehiclePose,VehiclesPerPlayer>;
struct VehicleControl { std::uint8_t target=MaxPlayers,keys=0,slot=0; };
enum class Carry : std::uint8_t { None, Back, Shoulder };
constexpr double CarryReachMetres=2.5;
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
    VehiclePose prop{};
    VehicleControl controls{};
    // Voluntary ragdoll and dry surface eligibility. Only the host pairs suits.
    // Keep the flags together so an eight-player snapshot fits one datagram.
    std::uint8_t ragdoll=0,rescuable=0,fighter=0,carrier=0;
    unsigned variant=0;
    SuitInventory inventory{};
    void SetShipThrust(glm::vec3 direction);
    glm::vec3 ShipThrust()const;
};
struct Visitor {
    unsigned id;
    Pose pose;
    float cargoRamp=0; // Resolved locally from the ship snapshot.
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
    unsigned grounded=0,powered=0,open=0,assist=0,inertial=0,stabilizing=0,landingMode=0;
    unsigned gravity=1;
    float health=1,wear=0;
    unsigned fighter=0,carrier=0,cargoOpen=0,variant=0;
    std::array<unsigned,3> minerals{}; // Iron, nickel and ice in kilograms.
    bool HasFtl() const {return !fighter && variant<=2;}
    // In the moving mouth frame the orbit vector stores passage direction and time.
    bool InPassage() const {return body==127 && orbitNormal!=glm::dvec3(0);}
};
struct Pulse {
    unsigned owner=MaxShips,target=MaxShips;
    int system=-2,body=-1;
    glm::dvec3 start{},end{};
    float age=0;
    glm::mat3 axes{1};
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
    // Blocks only on a dedicated host. Call between simulation ticks.
    void WaitForActivity();
    std::vector<Visitor> Visitors() const;
    unsigned Self() const;
    bool PlayerConnected(unsigned slot) const;
    // Host-measured gameplay round trip. The host has 0 ms, unavailable samples -1.
    int PingMs(unsigned slot) const;
    void RequestCarry(unsigned passenger,Carry style);
    void ReleaseCarry(); // Either participant can end the carry.
    unsigned CarrierOf(unsigned passenger) const;
    unsigned PassengerOf(unsigned carrier) const;
    Carry CarryStyle(unsigned passenger) const;
    void PublishVehicles(const SurfaceFleet& fleet);
    const SurfaceFleet& Vehicles(unsigned player) const;
    std::vector<ShipState> Ships() const;
    unsigned ShipGeneration(unsigned owner) const;
    // Only the owner may take an unladen ship into interstellar flight.
    bool CanStartFtl(const ShipState& ship) const;
    // Install the generated-planet validator once, before starting any host.
    static void SetFtlBodyCheck(bool (*check)(int system,int body));
    // Only the pilot (or owner of an empty ship) publishes motion. The host
    // arbitrates seat requests and the door target, including for its own ship.
    void PublishShip(const ShipState& ship);
    void FirePulse(unsigned owner);
    std::vector<Pulse> Pulses() const;
    void DismissShip(unsigned owner);
    void RequestPilot(unsigned owner); // MaxShips releases the seat.
    // Passenger seats are distinct from the helm and granted only by the host.
    void RequestSeat(unsigned ship,unsigned seat); // MaxShips stands up.
    int SeatOf(unsigned player) const;
    unsigned SeatedShip(unsigned player) const;
    void SetHatch(unsigned owner,bool open);
    void SetGravity(unsigned owner,bool enabled);
    Wildlife::View* Animals();
    bool ChatReady() const;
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
    std::unique_ptr<State> state;
};
}
