#include "physics/physics_engine.h"

#include <algorithm>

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

  Body merged(
      (first.position * first.mass + second.position * second.mass) /
          combined_mass,
      (first.velocity * first.mass + second.velocity * second.mass) /
          combined_mass,
      combined_mass,
      (first.density * first.mass + second.density * second.mass) /
          combined_mass);
  merged.acceleration =
      (first.acceleration * first.mass + second.acceleration * second.mass) /
      combined_mass;
  merged.initializing = first.initializing && second.initializing;
  merged.launched = first.launched || second.launched;
  merged.target = first.target || second.target;
  merged.visual_radius_scale =
      std::max(first.visual_radius_scale, second.visual_radius_scale);
  merged.minimum_render_radius =
      std::max(first.minimum_render_radius, second.minimum_render_radius);
  merged.radius_from_density = true;
  merged.RecomputeRadius();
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
