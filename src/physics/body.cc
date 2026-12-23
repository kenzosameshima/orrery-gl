#include "physics/body.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "physics/physics_config.h"

Body::Body(glm::dvec3 initial_position,
           glm::dvec3 initial_velocity,
           double initial_mass,
           double initial_density,
           double initial_physical_radius_m)
    : position(initial_position),
      velocity(initial_velocity),
      mass(initial_mass),
      density(initial_density),
      physical_radius_m(initial_physical_radius_m),
      minimum_render_radius(physics_config::kMinimumRenderRadius),
      radius_from_density(initial_physical_radius_m <= 0.0) {
  RecomputeRadius();
}

void Body::RecomputeRadius() {
  if (radius_from_density) {
    const double volume = (3.0 * mass / density) / (4.0 * glm::pi<double>());
    physical_radius_m = std::cbrt(volume);
  }
  const double true_scale_radius =
      physical_radius_m * physics_config::kRenderUnitsPerMeter;
  render_radius = std::max(
      minimum_render_radius,
      true_scale_radius * physics_config::kRadiusVisualScale *
          visual_radius_scale);
}
