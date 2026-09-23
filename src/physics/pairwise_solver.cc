#include "physics/physics_engine.h"

#include <cmath>
#include <limits>

#include "physics/physics_config.h"

void PhysicsEngine::ComputePairwiseAccelerations(
    const std::vector<Body>& bodies,
    std::vector<glm::dvec3>& out_accelerations) {
  for (size_t i = 0; i < bodies.size(); ++i) {
    const Body& body_i = bodies[i];
    if (body_i.initializing) {
      continue;
    }

    for (size_t j = i + 1; j < bodies.size(); ++j) {
      const Body& body_j = bodies[j];
      if (body_j.initializing) {
        continue;
      }

      const glm::dvec3 direction = body_j.position - body_i.position;
      const double distance_squared = glm::dot(direction, direction);
      if (distance_squared <= std::numeric_limits<double>::epsilon()) {
        continue;
      }

      const double distance = std::sqrt(distance_squared);
      const glm::dvec3 direction_normalized = direction / distance;
      const double softened_distance_squared =
          distance * distance +
          physics_config::kGravitationalSoftening *
              physics_config::kGravitationalSoftening;
      const double force =
          (physics_config::kEffectiveGravitationalConstant * body_i.mass *
           body_j.mass) /
          softened_distance_squared;

      const glm::dvec3 acceleration_i =
          direction_normalized * (force / body_i.mass);
      const glm::dvec3 acceleration_j =
          -direction_normalized * (force / body_j.mass);

      out_accelerations[i] += acceleration_i;
      out_accelerations[j] += acceleration_j;
    }
  }
}
