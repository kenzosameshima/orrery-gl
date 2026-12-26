#include "physics/physics_engine.h"

#include <algorithm>

#include "physics/physics_config.h"

double PhysicsEngine::AdvanceFixedStep(std::vector<Body>& bodies,
                                       double delta_time) {
  InitializeAccelerations(bodies);

  accumulated_time_seconds_ += delta_time * time_scale_;
  // Time past the limit is dropped. Kept, it would grow with every slow frame.
  constexpr double kLongestFrameSeconds =
      physics_config::kMaxFixedPhysicsStepsPerFrame *
      physics_config::kFixedPhysicsStepSeconds;
  accumulated_time_seconds_ =
      std::min(accumulated_time_seconds_, kLongestFrameSeconds);
  const int steps = static_cast<int>(accumulated_time_seconds_ /
                                     physics_config::kFixedPhysicsStepSeconds);
  if (steps <= 0) {
    return 0.0;
  }

  const double step_seconds = physics_config::kFixedPhysicsStepSeconds;
  const double simulated_time = static_cast<double>(steps) * step_seconds;
  accumulated_time_seconds_ -= simulated_time;

  for (int substep = 0; substep < steps; ++substep) {
    IntegrateFixedStep(bodies, step_seconds);
  }

  return simulated_time;
}

void PhysicsEngine::InitializeAccelerations(std::vector<Body>& bodies) {
  if (accelerations_initialized_ && cached_body_count_ == bodies.size()) {
    return;
  }

  std::vector<glm::dvec3> initial_accelerations;
  ComputeAccelerations(bodies, initial_accelerations);
  for (size_t i = 0; i < bodies.size(); ++i) {
    if (!bodies[i].initializing) {
      bodies[i].acceleration = initial_accelerations[i];
    }
  }
  accelerations_initialized_ = true;
  cached_body_count_ = bodies.size();
}

void PhysicsEngine::IntegrateFixedStep(std::vector<Body>& bodies,
                                       double step_seconds) {
  HandleCollisions(bodies);

  for (Body& body : bodies) {
    if (body.initializing) {
      continue;
    }

    body.velocity += 0.5 * body.acceleration * step_seconds;
    body.position += body.velocity * step_seconds;
  }

  HandleCollisions(bodies);

  std::vector<glm::dvec3> new_accelerations;
  ComputeAccelerations(bodies, new_accelerations);

  for (size_t i = 0; i < bodies.size(); ++i) {
    Body& body = bodies[i];
    if (body.initializing) {
      continue;
    }
    body.velocity += 0.5 * new_accelerations[i] * step_seconds;
    body.acceleration = new_accelerations[i];
  }
}
