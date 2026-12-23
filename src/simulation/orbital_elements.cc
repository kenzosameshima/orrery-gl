#include "simulation/orbital_elements.h"

#include <cmath>

#include <glm/gtc/constants.hpp>

#include "physics/physics_config.h"

namespace orbital_elements {

double DegreesToRadians(double degrees) {
  return degrees * glm::pi<double>() / 180.0;
}

double NormalizeRadians(double radians) {
  const double two_pi = 2.0 * glm::pi<double>();
  double normalized = std::fmod(radians, two_pi);
  if (normalized < 0.0) {
    normalized += two_pi;
  }
  return normalized;
}

double SolveEccentricAnomaly(double mean_anomaly_radians,
                             double eccentricity) {
  double eccentric_anomaly =
      eccentricity < 0.8 ? mean_anomaly_radians : glm::pi<double>();

  for (int iteration = 0; iteration < 10; ++iteration) {
    const double function =
        eccentric_anomaly - eccentricity * std::sin(eccentric_anomaly) -
        mean_anomaly_radians;
    const double derivative =
        1.0 - eccentricity * std::cos(eccentric_anomaly);
    eccentric_anomaly -= function / derivative;
  }

  return eccentric_anomaly;
}

glm::dvec3 RotatePerifocalToSimulation(const glm::dvec3& vector,
                                       const Elements& elements) {
  const double inclination = DegreesToRadians(elements.inclination_degrees);
  const double ascending_node =
      DegreesToRadians(elements.longitude_of_ascending_node_degrees);
  const double argument_of_periapsis =
      DegreesToRadians(elements.argument_of_periapsis_degrees);

  const double cos_node = std::cos(ascending_node);
  const double sin_node = std::sin(ascending_node);
  const double cos_arg = std::cos(argument_of_periapsis);
  const double sin_arg = std::sin(argument_of_periapsis);
  const double cos_inc = std::cos(inclination);
  const double sin_inc = std::sin(inclination);

  const double standard_x =
      (cos_node * cos_arg - sin_node * sin_arg * cos_inc) * vector.x +
      (-cos_node * sin_arg - sin_node * cos_arg * cos_inc) * vector.y;
  const double standard_y =
      (sin_node * cos_arg + cos_node * sin_arg * cos_inc) * vector.x +
      (-sin_node * sin_arg + cos_node * cos_arg * cos_inc) * vector.y;
  const double standard_z =
      (sin_arg * sin_inc) * vector.x + (cos_arg * sin_inc) * vector.y;

  // Ecliptic north is +Y here; Z is negated to keep the frame right-handed.
  return glm::dvec3(standard_x, standard_z, -standard_y);
}

State StateFromElements(const Elements& elements,
                        double orbiting_mass_kg,
                        double central_mass_kg) {
  const double mu = physics_config::kEffectiveGravitationalConstant *
                    (central_mass_kg + orbiting_mass_kg);
  const double eccentric_anomaly = SolveEccentricAnomaly(
      NormalizeRadians(DegreesToRadians(elements.mean_anomaly_degrees)),
      elements.eccentricity);
  const double cos_e = std::cos(eccentric_anomaly);
  const double sin_e = std::sin(eccentric_anomaly);
  const double one_minus_e_cos_e = 1.0 - elements.eccentricity * cos_e;
  const double radius_m = elements.semi_major_axis_m * one_minus_e_cos_e;
  const double eccentricity_factor =
      std::sqrt(1.0 - elements.eccentricity * elements.eccentricity);

  const glm::dvec3 position_perifocal(
      elements.semi_major_axis_m * (cos_e - elements.eccentricity),
      elements.semi_major_axis_m * eccentricity_factor * sin_e, 0.0);
  const double velocity_scale =
      std::sqrt(mu * elements.semi_major_axis_m) / radius_m;
  const glm::dvec3 velocity_perifocal(
      -velocity_scale * sin_e,
      velocity_scale * eccentricity_factor * cos_e, 0.0);

  return {
      RotatePerifocalToSimulation(position_perifocal, elements),
      RotatePerifocalToSimulation(velocity_perifocal, elements),
  };
}

}  // namespace orbital_elements
