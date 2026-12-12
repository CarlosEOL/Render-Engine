#pragma once

#include <glm/glm.hpp>
#include <memory>

namespace PlanetWeather { struct State; }

namespace PlanetAudio {
enum class Terrain { Temperate, ThinAir, Desert, Ice, DenseAir, GasGiant, IceGiant, Ocean };

struct Environment {
    float air=0,wind=0,windTone=.5f,windPan=0,flight=0;
    float surf=0,waveSize=0,waterDepth=0;
    float rain=0,snow=0,wildlife=0,daylight=1;
    float thunderRange=0,thunderPan=0;
    double thunderTime=-1;
    bool stormsAudible=false;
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
    bool CheckOutput();
private:
    struct Output;
    std::unique_ptr<Output> output;
};

bool RunChecks();
}
