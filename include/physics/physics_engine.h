#ifndef GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_ENGINE_H_
#define GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_ENGINE_H_

#include <vector>

#include <glm/glm.hpp>

#include "physics/body.h"
#include "physics/physics_config.h"

struct ConservationMetrics {
  double kinetic_energy = 0.0;
  double potential_energy = 0.0;
  double total_energy = 0.0;
  glm::dvec3 total_momentum = glm::dvec3(0.0);
};

class PhysicsEngine {
 public:
  PhysicsEngine() = default;

  void SetTimeScale(double time_scale);
  [[nodiscard]] double GetTimeScale() const;

  [[nodiscard]] ConservationMetrics ComputeConservationMetrics(
      const std::vector<Body>& bodies) const;

  double Step(std::vector<Body>& bodies, bool paused, double delta_time);

 private:
  void ComputeAccelerations(
      const std::vector<Body>& bodies,
      std::vector<glm::dvec3>& out_accelerations) const;

  double AdvanceFixedStep(std::vector<Body>& bodies, double delta_time);
  void InitializeAccelerations(std::vector<Body>& bodies);
  void IntegrateFixedStep(std::vector<Body>& bodies, double step_seconds);
  void HandleCollisions(std::vector<Body>& bodies);

  static void ComputePairwiseAccelerations(
      const std::vector<Body>& bodies,
      std::vector<glm::dvec3>& out_accelerations);

  static bool BodiesOverlap(const Body& first, const Body& second);
  static Body MergeBodies(const Body& first, const Body& second);

  bool accelerations_initialized_ = false;
  size_t cached_body_count_ = 0;
  double accumulated_time_seconds_ = 0.0;
  double time_scale_ = physics_config::kPhysicsTimeScale;
};

#endif  // GRAVITY_SIM_INCLUDE_PHYSICS_PHYSICS_ENGINE_H_
