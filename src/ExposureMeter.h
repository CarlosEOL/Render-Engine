#pragma once
#include <glm/vec3.hpp>

// A bounded GPU meter and temporal exposure history; no runtime pixel readback.
class ExposureMeter {
public:
  bool Initialize();
  void Update(unsigned int scene, const glm::vec3 &stellarHint,
              float realSeconds,const glm::vec3& blackHoleHint=glm::vec3(-1,-1,0),
              bool reuseScene=false,bool cameraMetering=true,float atmosphereMetering=0,float marineMetering=0,
              bool galacticCore=false) const;
  void Reset() const { valid = false; }
  // RGBA = adapted camera EV, target camera EV, independent disk EV, mean light.
  unsigned int Texture() const { return textures[current]; }
  void Release();

private:
  unsigned int program = 0, vao = 0, framebuffer = 0, textures[2] = {};
    struct MeterUniforms {
        int blackHoleHint,scene,stellarHint,history,initialize,cachedTarget,cameraMetering,atmosphereMetering;
        int marineMetering,galacticCore,realSeconds;
    } meterUniform{};
  mutable int current = 0;
  mutable bool valid = false;
  mutable bool lastCameraMetering = true;
  mutable bool lastGalacticCore = false;
  mutable float lastAtmosphereMetering = 0, lastMarineMetering = 0;
  mutable float settlingSeconds = 0;
};
