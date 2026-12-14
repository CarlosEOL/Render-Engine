#pragma once
#include <glm/glm.hpp>
#include <limits>
#include <string>

// Procedural visual plasma, evaluated on the GPU from the simulation clock.
// This does not solve magnetohydrodynamics or model space-weather forces.
class StellarActivity {
public:
  bool Initialize(unsigned int surfaceProgram);
  void Release();
  void SetEnabled(bool value) { enabled = value; }
  void SetCoronaEnabled(bool value) { coronaEnabled=value; }
  void SetWarmColor(bool value) { warmColor = value; }
  void Trigger(double seconds) { eruptionStart = seconds; }
  void BindSurface(int seed, double seconds) const;
  // Draw behind the opaque photosphere, before drawing prominences.
  void RenderCorona(const glm::mat4 &vp, const glm::mat4 &model,
                    float temperature, int seed) const;
  void Render(const glm::mat4 &vp, const glm::mat4 &model, float temperature,
              int seed, double seconds) const;
  void BindCorona(int unit) const;
  static std::string ShaderFunctions();

private:
  bool enabled = true;
  bool coronaEnabled = true;
  bool warmColor = true;
  double eruptionStart = -std::numeric_limits<double>::infinity();
  unsigned int program = 0, vao = 0, buffer = 0;
  unsigned int coronaProgram = 0, coronaVao = 0, coronaTexture = 0;
  bool Resolved(const glm::mat4 &vp, const glm::mat4 &model) const;
  int vertices = 0;
  struct TimeLocations {int enabled,warm,seed,time,pulse;};
  TimeLocations surfaceTime{},plasmaTime{};
  struct {int vp,model,temperature;} plasma{};
  struct {int vp,center,radius,temperature,warm,seed,sampler;} corona{};
  int surfaceCorona=-1;
  void BindTime(const TimeLocations& loc, int seed, double seconds) const;
};
