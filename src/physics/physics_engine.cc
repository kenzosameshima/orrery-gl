#include "physics/physics_engine.h"

#include <algorithm>

#include "physics/physics_config.h"

void PhysicsEngine::SetTimeScale(double time_scale) {
  time_scale_ = std::max(1.0, time_scale);
}

double PhysicsEngine::GetTimeScale() const {
  return time_scale_;
}

double PhysicsEngine::Step(std::vector<Body>& bodies,
                           bool paused,
                           double delta_time) {
  if (bodies.empty() || paused) {
    return 0.0;
  }

  return AdvanceFixedStep(bodies, delta_time);
}

void PhysicsEngine::ComputeAccelerations(
    const std::vector<Body>& bodies,
    std::vector<glm::dvec3>& out_accelerations) const {
  out_accelerations.assign(bodies.size(), glm::dvec3(0.0));
  ComputePairwiseAccelerations(bodies, out_accelerations);
}
