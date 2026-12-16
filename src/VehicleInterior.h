#pragma once
#include <glm/glm.hpp>
#include "MagneticBoots.h"

// Metres relative to the seated pilot. The helm faces -Z, the hatch faces +Z.
struct EnduranceCabin {
  static constexpr float halfWidth = 1.6f, floorY = -.99f;
  glm::vec2 feet{0, 1.63f};

  static constexpr float headroom = 1.175f - .15f - (floorY + 1.66f);
  bool gravity = false, downed = false;
  float lift = 0;
  float stepDistance = 0,stanceDrop=0;
  int nextBoot = 0;
  glm::vec3 velocity{};

  glm::vec3 Eye() const { return {feet.x, floorY + 1.66f + lift - stanceDrop, feet.y}; }
  static glm::vec3 HatchPad() { return {.29f, .43f, 1.99f}; }
  static glm::vec3 Controls() { return {0, -.28f, -1.42f}; }
  bool AtHatch() const {
    const auto pad = HatchPad();
    return feet.y >= 1.25f && glm::distance(feet, glm::vec2(pad.x, pad.z)) <= 1.1f;
  }
  bool AtControls() const { return feet.y < .62f && glm::abs(feet.x) <= 1.05f; }
  void Place(glm::vec2 point) {
    feet = point;
    downed = false;
    lift = 0;
    stepDistance = 0;
    stanceDrop = 0;
    velocity = {};
  }

  void Advance(glm::vec2 motion, float vertical, float seconds, bool run, bool magnetic=false) {
    const float dt = glm::clamp(seconds, 0.f, .1f);
    if (dt <= 0) return;
    const float limit = run ? 2.4f : 1.35f;
    if (gravity || magnetic) {
      const auto before = feet;
      Move(motion * (limit * dt / glm::max(1.f, glm::length(motion))));
      velocity.x = (feet.x - before.x) / dt;
      velocity.z = (feet.y - before.y) / dt;
    } else {
      const glm::vec3 thrust(motion.x, vertical, motion.y);
      const float maxSpeed = glm::max(limit, glm::length(velocity));
      velocity += thrust * (dt * (run ? 5.f : 2.5f) / glm::max(1.f, glm::length(thrust)));
      velocity *= maxSpeed / glm::max(maxSpeed, glm::length(velocity));
      const auto before = feet;
      const glm::vec2 step = glm::vec2(velocity.x, velocity.z) * dt;
      Move(step);
      if (glm::abs(feet.x - before.x - step.x) > 1e-6f) velocity.x = 0;
      if (glm::abs(feet.y - before.y - step.y) > 1e-6f) velocity.z = 0;
    }
    // Roof underside is 1.175 m above the seated eye. Allow helmet clearance.
    const float acceleration = gravity ? -9.81f : magnetic ? -MagneticBoots::Settle(velocity.y) : 0.f;
    lift += dt * (velocity.y + .5f * acceleration * dt);
    velocity.y += acceleration * dt;
    if (lift <= 0 || lift >= headroom) velocity.y = 0;
    lift = glm::clamp(lift, 0.f, headroom);
  }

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
