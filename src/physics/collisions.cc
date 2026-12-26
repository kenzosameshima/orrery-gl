#include "physics/physics_engine.h"

#include <algorithm>

#include <glm/gtc/constants.hpp>

bool PhysicsEngine::BodiesOverlap(const Body& first, const Body& second) {
  const double collision_distance =
      first.physical_radius_m + second.physical_radius_m;
  if (collision_distance <= 0.0) {
    return false;
  }

  const glm::dvec3 delta = second.position - first.position;
  return glm::dot(delta, delta) <= collision_distance * collision_distance;
}

Body PhysicsEngine::MergeBodies(const Body& first, const Body& second) {
  const double combined_mass = first.mass + second.mass;
  if (combined_mass <= 0.0) {
    return first;
  }

  const auto volume = [](const Body& body) {
    return 4.0 / 3.0 * glm::pi<double>() * body.physical_radius_m *
           body.physical_radius_m * body.physical_radius_m;
  };
  Body merged(
      (first.position * first.mass + second.position * second.mass) /
          combined_mass,
      (first.velocity * first.mass + second.velocity * second.mass) /
          combined_mass,
      combined_mass,
      combined_mass / (volume(first) + volume(second)));
  merged.acceleration =
      (first.acceleration * first.mass + second.acceleration * second.mass) /
      combined_mass;
  merged.initializing = first.initializing && second.initializing;
  return merged;
}

void PhysicsEngine::HandleCollisions(std::vector<Body>& bodies) {
  for (size_t i = 0; i < bodies.size(); ++i) {
    if (bodies[i].initializing) {
      continue;
    }

    for (size_t j = i + 1; j < bodies.size();) {
      if (bodies[j].initializing || !BodiesOverlap(bodies[i], bodies[j])) {
        ++j;
        continue;
      }

      bodies[i] = MergeBodies(bodies[i], bodies[j]);
      bodies.erase(bodies.begin() + static_cast<std::ptrdiff_t>(j));
      accelerations_initialized_ = false;
      cached_body_count_ = bodies.size();
    }
  }
}
