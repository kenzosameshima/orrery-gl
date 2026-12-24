#ifndef ORRERY_GL_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_
#define ORRERY_GL_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_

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

// Position on an ellipse, with +X toward periapsis and +Z along the orbit
// normal.
[[nodiscard]] glm::dvec3 PerifocalPosition(double semi_major_axis_m,
                                           double eccentricity,
                                           double eccentric_anomaly);

// Rotation out of a plane given by its ascending node and inclination, after
// turning by `argument` within that plane. Serves orbits (argument of
// periapsis) and spinning bodies (prime meridian angle) alike.
[[nodiscard]] glm::dmat3 RotationFromNodeAngles(double node_degrees,
                                                double inclination_degrees,
                                                double argument_degrees);

// Ecliptic (x, y, z) to simulation (x, z, -y): ecliptic north is +Y, and Z is
// negated to keep the frame right-handed.
[[nodiscard]] glm::dvec3 EclipticToSimulation(const glm::dvec3& ecliptic);

[[nodiscard]] glm::dvec3 RotatePerifocalToSimulation(
    const glm::dvec3& vector, const Elements& elements);

// Converts a set of classical orbital elements into a position/velocity
// state vector relative to the central body, via the vis-viva/perifocal
// construction.
[[nodiscard]] State StateFromElements(const Elements& elements,
                                      double orbiting_mass_kg,
                                      double central_mass_kg);

}  // namespace orbital_elements

#endif  // ORRERY_GL_INCLUDE_SIMULATION_ORBITAL_ELEMENTS_H_
