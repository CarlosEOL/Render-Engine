#pragma once
#include <glm/glm.hpp>

// Metres relative to the seated pilot. The helm faces -Z, the hatch faces +Z.
struct EnduranceCabin {
  static constexpr float halfWidth = 1.6f, floorY = -.99f;
  glm::vec2 feet{0, 1.63f};

  glm::vec3 Eye() const { return {feet.x, floorY + 1.66f, feet.y}; }
  static glm::vec3 HatchPad() { return {.29f, .43f, 1.99f}; }
  static glm::vec3 Controls() { return {0, -.28f, -1.42f}; }
  bool AtHatch() const {
    const auto pad = HatchPad();
    return feet.y >= 1.25f && glm::distance(feet, glm::vec2(pad.x, pad.z)) <= 1.1f;
  }
  bool AtControls() const { return feet.y < .62f && glm::abs(feet.x) <= 1.05f; }
  void LeaveSeat() { feet = {.82f, .25f}; }

  void Move(glm::vec2 deltaMetres) {
    // Sweep each axis up to the first obstacle. The expanded seat spans
    // the cushion and backrest, so even a long step cannot skip through it.
    constexpr float radius = .26f;
    constexpr float seatX = .325f + radius;
    constexpr float seatFront = .125f - radius, seatRear = 1.f + radius;
    constexpr float cabinetX = halfWidth - .245f - radius;
    constexpr float cabinetRear = .10f + radius;
    const float wall = feet.y < cabinetRear ? cabinetX : halfWidth - .05f - radius;
    const bool besideSeat = feet.y > seatFront && feet.y < seatRear;
    const float left = besideSeat && feet.x > 0 ? seatX : -wall;
    const float right = besideSeat && feet.x <= 0 ? -seatX : wall;
    feet.x = glm::clamp(feet.x + deltaMetres.x, left, right);
    float front = glm::abs(feet.x) > cabinetX ? cabinetRear : -1.02f + radius;
    float rear = HatchPad().z - radius;
    if (glm::abs(feet.x) < seatX) {
      if (feet.y >= seatRear)
        front = seatRear;
      else
        rear = seatFront;
    }
    feet.y = glm::clamp(feet.y + deltaMetres.y, front, rear);
  }
};

class VehicleInterior {
public:
  bool Initialize();
  void Render(const glm::mat4 &vp, const glm::mat3 &cabinFrame, bool ranger,
              float fuelFraction, const glm::vec3 &worldLightDirection,
              const glm::vec3 &eyeOffset = glm::vec3(0)) const;
  void Release();

private:
  unsigned int program = 0, vao[2] = {}, buffer[2] = {};
  int count[2] = {};
};
