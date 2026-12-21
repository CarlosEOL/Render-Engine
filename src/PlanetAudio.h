#pragma once

#include <glm/glm.hpp>
#include <memory>

namespace PlanetWeather { struct State; }

namespace PlanetAudio {
enum class Terrain { Temperate, ThinAir, Desert, Ice, DenseAir, GasGiant, IceGiant, Ocean };
enum class Footing { Padded, Metal, Stone, Gravel, Sand, Ice, Grass, Water };
enum class Effect {
    Pulse, Impact, Explosion, Walk, Run, Arc, Heritage, Nightfall, Ridge, Vector, Stunner,
    Prism, Nova, Echo, Shock, Cling, Flash
};
Effect PickupEffect(int model);

struct Environment {
    float air=0,wind=0,windTone=.5f,windPan=0,flight=0;
    float surf=0,waveSize=0,waterDepth=0;
    float rain=0,snow=0,wildlife=0,daylight=1;
    float thunderRange=0,thunderPan=0;
    double thunderTime=-1;
    bool stormsAudible=false;
    float packThrust=0; // Local suit feedback, 0 to 1, independent of air density.
    bool helmet=false;
    float clubGain=0,clubSeconds=0;
    int clubTrack=0;
};

Environment Sample(Terrain terrain,const PlanetWeather::State& weather,const glm::dmat3& rotation,
    const glm::dvec3& radial,float altitudeMetres,float altitudeAboveGround,float waterDepth,
    float nearWater,float daylight,const glm::vec3& listenerRight,double simulationTime,
    const glm::vec3& listenerVelocity={});

class Player {
public:
    Player();
    ~Player();
    void Start();
    void Stop();
    bool Running() const { return static_cast<bool>(output); }
    void Set(const Environment& environment,bool thunder=false);
    // One-shot game cues. Pan runs from -1 (left) to +1 (right).
    void Play(Effect effect,float gain=1.f,float pan=0.f,Footing footing=Footing::Padded);
    void MuteEffects(bool muted);
    bool CheckOutput();
private:
    struct Output;
    std::unique_ptr<Output> output;
};

bool RunChecks();
}
