#pragma once
#include <glm/vec3.hpp>
#include <cstdint>

namespace Multiplayer {
// The centre stays fixed in the planet's rotating metre frame. The host
// captures it once, so the storm stays behind when its creator moves.
struct WeatherOverride {
    enum Mode : std::uint8_t {Auto,Rain,Snow,Thunderstorm,Blizzard,Clear};
    Mode mode=Auto;
    int system=-2,body=-1;
    glm::dvec3 center{};
    static constexpr double radius=20000.;
};
}
