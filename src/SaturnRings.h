#pragma once
#include <glm/glm.hpp>

class SaturnRings {
public:
  static constexpr double equatorialRadiusKm = 60268;
  static constexpr double polarRadiusKm = 54364;
  static constexpr double outerRadiusKm = 140500;
  static glm::dmat3 Orientation(double seconds);
  bool Initialize();
  void BindSurface(unsigned int surfaceProgram) const;
  void Render(const glm::mat4 &vp, const glm::dvec3 &centerRelativeAu,
              const glm::dmat3 &orientation,
              const glm::dvec3 &sunlightDirection, double massGravityAu, double seconds) const;
  void Release();
  static const char *ShaderFunctions();

private:
  unsigned int program = 0, vao = 0, buffer = 0, rockVao = 0, rockBuffer = 0;
  unsigned int ringProfile = 0, cloudMap = 0;
  int count = 0, rockCount = 0;
};
