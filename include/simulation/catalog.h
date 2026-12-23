#ifndef ORRERY_GL_INCLUDE_SIMULATION_CATALOG_H_
#define ORRERY_GL_INCLUDE_SIMULATION_CATALOG_H_

#include <string_view>
#include <vector>

#include <glm/glm.hpp>

enum class BodyKind { kStar, kPlanet, kDwarfPlanet, kMoon };

// IAU rotation model: north pole direction in ICRF equatorial coordinates and
// prime meridian angle W = prime_meridian + rate * days since J2000.
struct RotationModel {
  double pole_right_ascension_degrees = 0.0;
  double pole_declination_degrees = 90.0;
  double prime_meridian_degrees = 0.0;
  double degrees_per_day = 0.0;
};

struct CatalogBody {
  std::string_view name;
  BodyKind kind;
  // Index of the body it orbits, or -1 for the Sun. Parents always precede
  // their children.
  int parent_index;
  double mass_kg;
  double equatorial_radius_m;
  double polar_radius_m;
  glm::vec3 color;
  RotationModel rotation;
};

// All bodies, Sun first. The order is stable, so an index identifies a body.
[[nodiscard]] const std::vector<CatalogBody>& Catalog();

// Returns -1 when no body has that name (case-sensitive English name).
[[nodiscard]] int FindCatalogBody(std::string_view name);

#endif  // ORRERY_GL_INCLUDE_SIMULATION_CATALOG_H_
