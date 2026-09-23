#include "physics/physics_engine.h"

#include <cmath>
#include <limits>

#include "physics/physics_config.h"

ConservationMetrics PhysicsEngine::ComputeConservationMetrics(
    const std::vector<Body>& bodies) const {
  ConservationMetrics metrics;

  for (const Body& body : bodies) {
    if (body.initializing) {
      continue;
    }
    const double velocity_squared = glm::dot(body.velocity, body.velocity);
    metrics.kinetic_energy += 0.5 * body.mass * velocity_squared;
    metrics.total_momentum += body.velocity * body.mass;
  }

  for (size_t i = 0; i < bodies.size(); ++i) {
    if (bodies[i].initializing) {
      continue;
    }

    for (size_t j = i + 1; j < bodies.size(); ++j) {
      if (bodies[j].initializing) {
        continue;
      }

      const glm::dvec3 delta = bodies[j].position - bodies[i].position;
      const double distance = glm::length(delta);

      if (distance > std::numeric_limits<double>::epsilon()) {
        const double softened_distance_squared =
            distance * distance +
            physics_config::kGravitationalSoftening *
                physics_config::kGravitationalSoftening;
        const double softened_distance = std::sqrt(softened_distance_squared);

        metrics.potential_energy -=
            (physics_config::kEffectiveGravitationalConstant * bodies[i].mass *
             bodies[j].mass) /
            softened_distance;
      }
    }
  }

  metrics.total_energy = metrics.kinetic_energy + metrics.potential_energy;
  return metrics;
}
