#ifndef ORRERY_GL_INCLUDE_SIMULATION_EPHEMERIS_H_
#define ORRERY_GL_INCLUDE_SIMULATION_EPHEMERIS_H_

#include <vector>

#include <glm/glm.hpp>

// Positions of the catalog bodies as pure functions of time.
//
// Times are TDB seconds past J2000 (see SimClock::SecondsSinceJ2000).
// Vectors are in meters in the simulation frame: +X is the J2000 equinox, +Y
// is J2000 ecliptic north, and Z completes a right-handed frame, so ecliptic
// (x, y, z) maps to simulation (x, z, -y).
namespace ephemeris {

// Heliocentric position of every catalog body, indexed like Catalog().
[[nodiscard]] std::vector<glm::dvec3> Positions(double seconds_since_j2000);

// Osculating orbit around the parent as a closed loop of `samples` points
// relative to the parent (the first point is not repeated at the end). Empty
// for the Sun.
[[nodiscard]] std::vector<glm::dvec3> OrbitPath(int body_index,
                                                double seconds_since_j2000,
                                                int samples);

[[nodiscard]] double OrbitalPeriodSeconds(int body_index);

// Rotation from the body-fixed frame (+Z north pole, +X prime meridian) to
// the simulation frame.
[[nodiscard]] glm::dmat3 Orientation(int body_index,
                                     double seconds_since_j2000);

}  // namespace ephemeris

#endif  // ORRERY_GL_INCLUDE_SIMULATION_EPHEMERIS_H_
