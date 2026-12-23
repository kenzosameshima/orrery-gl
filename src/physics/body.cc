#include "physics/body.h"

#include <cmath>

#include <glm/gtc/constants.hpp>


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
      radius_from_density(initial_physical_radius_m <= 0.0) {
  RecomputeRadius();
}

void Body::RecomputeRadius() {
  if (radius_from_density) {
    const double volume = (3.0 * mass / density) / (4.0 * glm::pi<double>());
    physical_radius_m = std::cbrt(volume);
  }
}
