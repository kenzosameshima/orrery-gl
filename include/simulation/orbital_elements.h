#ifndef GRAVITY_SIM_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_
#define GRAVITY_SIM_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_

#include <glm/glm.hpp>

namespace orbital_elements {

struct Elements {
  double semi_major_axis_m;
  double eccentricity;
  double inclination_degrees;
  double longitude_of_ascending_node_degrees;
  double argument_of_periapsis_degrees;
  double mean_anomaly_degrees;
};

struct State {
  glm::dvec3 position_m;
  glm::dvec3 velocity_mps;
};

[[nodiscard]] double DegreesToRadians(double degrees);
[[nodiscard]] double NormalizeRadians(double radians);

// Solves Kepler's equation (M = E - e*sin(E)) for the eccentric anomaly E
// via Newton-Raphson, given the mean anomaly and eccentricity.
[[nodiscard]] double SolveEccentricAnomaly(double mean_anomaly_radians,
                                           double eccentricity);

[[nodiscard]] glm::dvec3 RotatePerifocalToSimulation(
    const glm::dvec3& vector, const Elements& elements);

// Converts a set of classical orbital elements into a position/velocity
// state vector relative to the central body, via the vis-viva/perifocal
// construction.
[[nodiscard]] State StateFromElements(const Elements& elements,
                                      double orbiting_mass_kg,
                                      double central_mass_kg);

}  // namespace orbital_elements

#endif  // GRAVITY_SIM_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_
