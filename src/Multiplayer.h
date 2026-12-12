#pragma once
#include "SuitPhysics.h"
#include "Wildlife.h"
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace Multiplayer {
constexpr unsigned short DefaultPort=27840;
constexpr unsigned MaxPlayers=8;
struct Forward {
    unsigned short local,external;
    bool operator==(const Forward&)const=default;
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
    // Keep the original 32-bit walking slot and packet layout. Ships use
    // only its low byte, cameras and suits use the other three for light.
    std::uint8_t walking=0,adaptiveLamp=0;
    std::uint16_t candela=0;
    glm::vec3 crew{};
};
struct Visitor {
    unsigned id;
    Pose pose;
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
