#pragma once

// Values are also used by the terrain and atmosphere shaders.
enum class ShadowQuality { Low = 0, Medium = 1, High = 2 };

// Owned by the surface shader that receives the astronaut's shadow.
struct SuitShadowUniforms {
    int level=-1,bootA=-1,bootB=-1,segments=-1;
    void Resolve(unsigned shader);
};
