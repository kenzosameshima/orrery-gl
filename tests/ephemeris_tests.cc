#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "check.h"
#include "simulation/catalog.h"
#include "simulation/ephemeris.h"

namespace {

constexpr double kSecondsPerDay = 86400.0;
constexpr double kJ2000JulianDate = 2451545.0;
constexpr double kJulianYearDays = 365.25;

double SecondsAt(double julian_date) {
  return (julian_date - kJ2000JulianDate) * kSecondsPerDay;
}

int IndexOf(std::string_view name) {
  const int index = FindCatalogBody(name);
  Require(index >= 0, std::string(name) + " is missing");
  return index;
}

// Positions relative to the parent body.
glm::dvec3 RelativePosition(int index, double seconds) {
  const std::vector<glm::dvec3> positions = ephemeris::Positions(seconds);
  Require(positions.size() == Catalog().size(), "one position per catalog body");
  const auto body = static_cast<std::size_t>(index);
  const int parent = Catalog()[body].parent_index;
  return parent < 0 ? positions[body] : positions[body] - positions[static_cast<std::size_t>(parent)];
}

glm::dvec3 RelativePosition(std::string_view name, double seconds) {
  return RelativePosition(IndexOf(name), seconds);
}

double AngleDegrees(const glm::dvec3& a, const glm::dvec3& b) {
  return glm::degrees(std::atan2(glm::length(glm::cross(a, b)), glm::dot(a, b)));
}

// Right-handed normal of the direction the body actually travels in.
glm::dvec3 OrbitNormal(std::string_view name, double seconds) {
  const double step = ephemeris::OrbitalPeriodSeconds(IndexOf(name)) * 0.01;
  return glm::normalize(glm::cross(RelativePosition(name, seconds), RelativePosition(name, seconds + step)));
}

glm::dvec3 NorthPole(std::string_view name, double seconds) {
  return ephemeris::Orientation(IndexOf(name), seconds)[2];
}

struct ReferencePosition {
  std::string_view name;
  double julian_date;
  // Ecliptic J2000, relative to the parent.
  double x_km;
  double y_km;
  double z_km;
  double angle_tolerance_degrees;
  double distance_tolerance_percent;
};

// JPL Horizons API, retrieved 2026-12-23: EPHEM_TYPE=VECTORS, VEC_TABLE=2,
// REF_PLANE=ECLIPTIC, geometric, TDB, at the Julian dates listed. Planets are
// system barycenters (COMMAND 1..8) and Pluto is 9, with CENTER=500@10. Moons
// use CENTER=500@ the planet itself (399, 499, ... 999). The angle tolerances
// are the worst errors that the README states, or less.
const std::vector<ReferencePosition> kHorizonsPositions = {
    {"Mercury", 2415385.5, -3.214052e+07, -6.126699e+07, -2.038591e+06, 0.12, 1.0},
    {"Mercury", 2460310.5, -4.108412e+07, 2.997376e+07, 6.217890e+06, 0.12, 1.0},
    {"Mercury", 2467980.75, -5.495840e+07, -3.415240e+07, 2.246148e+06, 0.12, 1.0},
    {"Venus", 2415385.5, -9.296440e+07, -5.489027e+07, 4.638474e+06, 0.12, 1.0},
    {"Venus", 2460310.5, -1.069987e+08, -1.145573e+07, 6.016588e+06, 0.12, 1.0},
    {"Venus", 2467980.75, -6.216013e+07, -8.874130e+07, 2.362042e+06, 0.12, 1.0},
    {"Earth", 2415385.5, -2.880101e+07, 1.442405e+08, 3.195905e+04, 0.12, 1.0},
    {"Earth", 2460310.5, -2.481546e+07, 1.449969e+08, -7.909285e+03, 0.12, 1.0},
    {"Earth", 2467980.75, -2.446589e+07, 1.450544e+08, -1.456387e+04, 0.12, 1.0},
    {"Mars", 2415385.5, -1.631216e+08, 1.852412e+08, 7.918062e+06, 0.12, 1.0},
    {"Mars", 2460310.5, -4.388577e+07, -2.170849e+08, -3.473007e+06, 0.12, 1.0},
    {"Mars", 2467980.75, 1.727463e+08, -1.136501e+08, -6.611339e+06, 0.12, 1.0},
    {"Jupiter", 2415385.5, -7.193100e+07, -7.857090e+08, 4.809502e+06, 0.12, 1.0},
    {"Jupiter", 2460310.5, 5.225708e+08, 5.318268e+08, -1.390074e+07, 0.12, 1.0},
    {"Jupiter", 2467980.75, 5.386164e+08, -5.340458e+08, -9.812408e+06, 0.12, 1.0},
    {"Saturn", 2415385.5, 2.322870e+08, -1.487928e+09, 1.698128e+07, 0.12, 1.0},
    {"Saturn", 2460310.5, 1.345793e+09, -5.559293e+08, -4.389273e+07, 0.12, 1.0},
    {"Saturn", 2467980.75, -6.704105e+08, -1.333266e+09, 4.980658e+07, 0.12, 1.0},
    {"Saturn", 2419274.670139, 9.654890e+08, 9.725374e+08, -5.544070e+07, 0.12, 1.0},
    {"Uranus", 2415385.5, -7.660159e+08, -2.746447e+09, -2.706763e+05, 0.12, 1.0},
    {"Uranus", 2460310.5, 1.835714e+09, 2.288891e+09, -1.529867e+07, 0.12, 1.0},
    {"Uranus", 2467980.75, -2.212982e+09, 1.628648e+09, 3.470546e+07, 0.12, 1.0},
    {"Neptune", 2415385.5, 5.476551e+07, 4.468251e+09, -9.328213e+07, 0.12, 1.0},
    {"Neptune", 2460310.5, 4.464446e+09, -2.679156e+08, -9.736553e+07, 0.12, 1.0},
    {"Neptune", 2467980.75, 3.252017e+09, 3.048317e+09, -1.377271e+08, 0.12, 1.0},
    {"Ceres", 2435000.5, -2.703189e+08, -2.967270e+08, 4.152782e+07, 0.38, 1.0},
    {"Ceres", 2460310.5, -1.639462e+08, -3.785476e+08, 1.822373e+07, 0.27, 1.0},
    {"Ceres", 2467980.75, 1.344644e+08, 3.848848e+08, -1.213889e+07, 0.27, 1.0},
    {"Pluto", 2435000.5, -4.262823e+09, 2.935050e+09, 9.186121e+08, 0.38, 1.0},
    {"Pluto", 2460310.5, 2.574575e+09, -4.538596e+09, -2.587031e+08, 0.27, 1.0},
    {"Pluto", 2467980.75, 5.181699e+09, -2.823119e+09, -1.196716e+09, 0.27, 1.0},
    {"Haumea", 2435000.5, -5.990664e+09, 4.071462e+09, 1.570552e+09, 0.38, 1.0},
    {"Haumea", 2460310.5, -5.686112e+09, -3.338212e+09, 3.535545e+09, 0.27, 1.0},
    {"Haumea", 2467980.75, -3.796437e+09, -5.104936e+09, 3.176289e+09, 0.27, 1.0},
    {"Makemake", 2435000.5, -2.970790e+09, 5.848425e+09, 2.212518e+09, 0.38, 1.0},
    {"Makemake", 2460310.5, -6.896130e+09, -1.119510e+09, 3.645040e+09, 0.27, 1.0},
    {"Makemake", 2467980.75, -6.349044e+09, -3.477228e+09, 3.107095e+09, 0.27, 1.0},
    {"Eris", 2435000.5, 1.312958e+10, 2.040700e+09, -5.852889e+09, 0.38, 1.0},
    {"Eris", 2460310.5, 1.279895e+10, 5.808944e+09, -2.720188e+09, 0.27, 1.0},
    {"Eris", 2467980.75, 1.215382e+10, 6.740785e+09, -1.625815e+09, 0.27, 1.0},
    {"Gonggong", 2435000.5, 6.386617e+09, -7.594562e+09, -2.665313e+09, 0.38, 1.0},
    {"Gonggong", 2460310.5, 1.208985e+10, -5.668361e+09, -2.727016e+08, 0.27, 1.0},
    {"Gonggong", 2467980.75, 1.315142e+10, -4.687672e+09, 5.145872e+08, 0.27, 1.0},
    {"Moon", 2460310.5, -3.679525e+05, 1.665318e+05, 2.517732e+04, 0.68, 3.0},
    {"Moon", 2467980.75, 2.093094e+05, 3.012784e+05, 3.248860e+04, 0.68, 3.0},
    // A close perigee, where solar perturbations change the distance the most.
    {"Moon", 2461398.5, -5.604604e+03, 3.558908e+05, 2.452844e+04, 0.5, 0.3},
    {"Phobos", 2460310.5, -8.401504e+03, -9.269748e+02, 4.091130e+03, 0.68, 3.0},
    {"Phobos", 2467980.75, 8.183073e+03, -1.637587e+03, -3.997300e+03, 0.68, 3.0},
    {"Deimos", 2460310.5, 1.485075e+04, 1.735720e+04, -5.314564e+03, 0.68, 3.0},
    {"Deimos", 2467980.75, 1.348453e+04, -1.780622e+04, -7.167495e+03, 0.68, 3.0},
    {"Io", 2460310.5, -7.073866e+04, -4.169357e+05, -1.569415e+04, 0.68, 3.0},
    {"Io", 2467980.75, -1.552291e+05, 3.902313e+05, 1.155373e+04, 0.68, 3.0},
    {"Europa", 2460310.5, 6.037023e+05, -2.973660e+05, 3.369323e+03, 0.68, 3.0},
    {"Europa", 2467980.75, 3.532830e+05, -5.629071e+05, -1.977811e+04, 0.68, 3.0},
    {"Ganymede", 2460310.5, 1.630292e+05, -1.056516e+06, -3.798895e+04, 0.68, 3.0},
    {"Ganymede", 2467980.75, 6.505569e+05, -8.497869e+05, -1.958389e+04, 0.68, 3.0},
    {"Callisto", 2460310.5, -1.789486e+06, 6.225017e+05, -4.384880e+03, 0.68, 3.0},
    {"Callisto", 2467980.75, 1.797541e+06, 5.116934e+05, 3.969354e+04, 0.68, 3.0},
    {"Mimas", 2460310.5, -3.168689e+04, -1.609667e+05, 9.313642e+04, 0.68, 3.0},
    {"Mimas", 2467980.75, -9.374670e+03, -1.646794e+05, 8.608778e+04, 0.68, 3.0},
    {"Enceladus", 2460310.5, 2.328054e+05, 2.568564e+04, -3.606396e+04, 0.68, 3.0},
    {"Enceladus", 2467980.75, 1.493508e+05, -1.708516e+05, 7.501245e+04, 0.68, 3.0},
    {"Tethys", 2460310.5, 2.115317e+05, 1.700542e+05, -1.146470e+05, 0.68, 3.0},
    {"Tethys", 2467980.75, 1.383054e+05, 2.266110e+05, -1.277851e+05, 0.68, 3.0},
    {"Dione", 2460310.5, -3.603104e+05, -8.380115e+04, 7.887254e+04, 0.68, 3.0},
    {"Dione", 2467980.75, 3.457207e+05, 1.175587e+05, -9.530464e+04, 0.68, 3.0},
    {"Rhea", 2460310.5, 3.086246e+05, -3.885568e+05, 1.765589e+05, 0.68, 3.0},
    {"Rhea", 2467980.75, -1.383282e+04, -4.675593e+05, 2.429685e+05, 0.68, 3.0},
    {"Titan", 2460310.5, 9.238437e+05, 6.388969e+05, -4.215355e+05, 0.68, 3.0},
    {"Titan", 2467980.75, 7.621425e+05, 7.907380e+05, -4.831480e+05, 0.68, 3.0},
    {"Hyperion", 2460310.5, 7.906422e+05, 1.179606e+06, -6.665230e+05, 0.68, 3.0},
    {"Hyperion", 2467980.75, -9.946788e+05, -7.881840e+05, 4.895911e+05, 0.68, 3.0},
    {"Iapetus", 2460310.5, 2.701612e+06, 1.936875e+06, -9.922426e+05, 0.68, 3.0},
    {"Iapetus", 2467980.75, 5.997008e+05, -3.454936e+06, 6.515316e+05, 0.68, 3.0},
    {"Miranda", 2460310.5, 1.297398e+04, 2.345758e+04, 1.270256e+05, 0.68, 3.0},
    {"Miranda", 2467980.75, -1.597002e+04, -1.241464e+04, -1.284456e+05, 0.68, 3.0},
    {"Ariel", 2460310.5, 1.540677e+05, -1.829472e+04, 1.112405e+05, 0.68, 3.0},
    {"Ariel", 2467980.75, 6.179019e+04, -3.806139e+04, -1.768028e+05, 0.68, 3.0},
    {"Umbriel", 2460310.5, -1.165959e+05, -7.801153e+03, -2.396527e+05, 0.68, 3.0},
    {"Umbriel", 2467980.75, 1.167964e+05, -5.791849e+04, -2.322947e+05, 0.68, 3.0},
    {"Titania", 2460310.5, 3.072491e+05, -1.077637e+05, -2.895196e+05, 0.68, 3.0},
    {"Titania", 2467980.75, 2.156933e+05, -9.818377e+04, -3.661333e+05, 0.68, 3.0},
    {"Oberon", 2460310.5, -5.544407e+05, 1.383058e+05, 1.235524e+05, 0.68, 3.0},
    {"Oberon", 2467980.75, -2.946882e+04, -7.586189e+04, -5.774209e+05, 0.68, 3.0},
    {"Triton", 2460310.5, 1.496559e+05, -1.670476e+05, -2.749226e+05, 0.68, 3.0},
    {"Triton", 2467980.75, -1.383648e+05, -3.017020e+05, -1.253480e+05, 0.68, 3.0},
    {"Nereid", 2460310.5, -2.716753e+06, 1.756846e+06, -3.828201e+04, 0.68, 3.0},
    {"Nereid", 2467980.75, 4.659188e+06, 6.198129e+06, 6.846137e+05, 0.68, 3.0},
    {"Proteus", 2460310.5, 1.088468e+05, 2.643523e+04, -3.579192e+04, 0.68, 3.0},
    {"Proteus", 2467980.75, -5.255773e+04, 8.990366e+04, 5.476924e+04, 0.68, 3.0},
    {"Naiad", 2460310.5, -2.007226e+04, 3.955434e+04, 1.894490e+04, 0.68, 3.0},
    {"Naiad", 2467980.75, 2.440630e+04, -3.341363e+04, -2.475873e+04, 0.68, 3.0},
    {"Charon", 2460310.5, -6.297270e+03, 4.395957e+03, 1.802788e+04, 0.68, 3.0},
    {"Charon", 2467980.75, -1.363741e+04, -7.337510e+03, 1.201068e+04, 0.68, 3.0},
};

void PositionsMatchHorizons() {
  std::string misses;
  for (const ReferencePosition& row : kHorizonsPositions) {
    const glm::dvec3 expected = glm::dvec3(row.x_km, row.z_km, -row.y_km) * 1000.0;
    const glm::dvec3 actual = RelativePosition(row.name, SecondsAt(row.julian_date));
    const double angle = AngleDegrees(actual, expected);
    const double distance = 100.0 * std::abs(glm::length(actual) / glm::length(expected) - 1.0);
    if (!(angle <= row.angle_tolerance_degrees && distance <= row.distance_tolerance_percent)) {
      misses += "\n  " + std::string(row.name) + " at JD " + std::to_string(row.julian_date) + ": " +
                std::to_string(angle) + " deg, " + std::to_string(distance) + " %";
    }
  }
  Require(misses.empty(), "off target:" + misses);
}

void SunStaysAtOrigin() {
  Require(ephemeris::Positions(SecondsAt(2460310.5)).at(0) == glm::dvec3(0.0), "the Sun is the origin");
  Require(ephemeris::OrbitPath(0, 0.0, 64).empty(), "the Sun has no orbit");
}

void PlanetsOrbitCounterclockwiseSeenFromNorth() {
  for (const char* name :
       {"Mercury", "Venus", "Earth", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune", "Ceres", "Pluto"}) {
    Require(OrbitNormal(name, 0.0).y > 0.9, std::string(name) + " must orbit prograde");
  }
  Require(OrbitNormal("Moon", 0.0).y > 0.99, "the Moon must orbit prograde");
}

void UranianMoonsOrbitOnTheirSide() {
  // Uranus's obliquity is 97.77 degrees (Horizons object page for 799).
  const glm::dvec3 uranus_orbit = OrbitNormal("Uranus", 0.0);
  for (const char* name : {"Ariel", "Umbriel", "Titania", "Oberon"}) {
    RequireNear(AngleDegrees(OrbitNormal(name, 0.0), uranus_orbit), 97.77, 0.5, std::string(name) + " tilt");
  }
  // Miranda's own orbit is inclined 4.4 degrees to the equator.
  RequireNear(AngleDegrees(OrbitNormal("Miranda", 0.0), uranus_orbit), 97.77, 5.0, "Miranda tilt");
}

void TritonOrbitsRetrograde() {
  // Inclination 157 degrees to Neptune's equator (Horizons object page, 801).
  RequireNear(AngleDegrees(OrbitNormal("Triton", 0.0), NorthPole("Neptune", 0.0)), 157.0, 1.0, "Triton inclination");
  Require(AngleDegrees(OrbitNormal("Proteus", 0.0), NorthPole("Neptune", 0.0)) < 2.0, "Proteus must orbit prograde");
}

void PeriodsMatchPublishedValues() {
  struct Expected {
    std::string_view name;
    double days;
    double tolerance_days;
  };
  // Horizons object pages for the planets; the JPL SSD "Planetary Satellite
  // Mean Elements" table for the moons, except Triton: its synchronous IAU
  // spin rate, 61.2572637 degrees per day.
  const std::vector<Expected> expected = {
      {"Earth", 365.256, 0.01},      {"Jupiter", 4332.59, 1.0},     {"Moon", 27.322, 1e-3},
      {"Titan", 15.945448, 1e-4},    {"Umbriel", 4.144177, 1e-4},   {"Iapetus", 79.331002, 1e-3},
      {"Nereid", 360.133, 0.05},     {"Triton", 5.87685, 1e-3},    {"Charon", 6.387222, 1e-4},
  };
  for (const Expected& row : expected) {
    RequireNear(ephemeris::OrbitalPeriodSeconds(IndexOf(row.name)) / kSecondsPerDay, row.days, row.tolerance_days,
                std::string(row.name) + " period");
  }
}

void OrbitPathIsClosedAndPassesThroughTheBody() {
  constexpr int kSamples = 720;
  for (const double year : {-5000.0, 0.0, 24.0, 5000.0}) {
    const double seconds = year * kJulianYearDays * kSecondsPerDay;
    for (std::size_t i = 1; i < Catalog().size(); ++i) {
      const std::string label(Catalog()[i].name);
      const std::vector<glm::dvec3> path = ephemeris::OrbitPath(static_cast<int>(i), seconds, kSamples);
      Require(path.size() == kSamples, label + " path size");
      const glm::dvec3 current = RelativePosition(static_cast<int>(i), seconds);
      double nearest = glm::length(path[0] - current);
      double longest = 0.0;
      double largest_step = 0.0;
      for (std::size_t k = 0; k < path.size(); ++k) {
        nearest = std::min(nearest, glm::length(path[k] - current));
        longest = std::max(longest, glm::length(path[k]));
        largest_step = std::max(largest_step, glm::length(path[(k + 1) % path.size()] - path[k]));
      }
      // Largest gap a loop of 720 points can leave is far below 2% of its size,
      // including the closing step from the last point to the first.
      Require(largest_step < 0.02 * longest, label + " path has a gap");
      Require(nearest < 1e-6 * longest, label + " is off its own path");
    }
  }
}

void OrbitPathHandlesDegenerateSampleCounts() {
  Require(ephemeris::OrbitPath(IndexOf("Earth"), 0.0, 0).empty(), "zero samples");
  Require(ephemeris::OrbitPath(IndexOf("Earth"), 0.0, -1).empty(), "negative samples");
}

void PositionsStayBoundedOutsideTheFittedYears() {
  for (const double year : {-100000.0, -8000.0, -1000.0, 1000.0, 8000.0, 100000.0}) {
    const double seconds = year * kJulianYearDays * kSecondsPerDay;
    for (std::size_t i = 1; i < Catalog().size(); ++i) {
      const std::string label(Catalog()[i].name);
      const double now = glm::length(RelativePosition(static_cast<int>(i), seconds));
      double largest = 0.0;
      double smallest = 1e300;
      for (const glm::dvec3& point : ephemeris::OrbitPath(static_cast<int>(i), 0.0, 360)) {
        largest = std::max(largest, glm::length(point));
        smallest = std::min(smallest, glm::length(point));
      }
      Require(std::isfinite(now) && now < 1.05 * largest && now > 0.95 * smallest, label + " left its orbit");
    }
  }
}

void OrientationIsARotation() {
  for (std::size_t i = 0; i < Catalog().size(); ++i) {
    const std::string label(Catalog()[i].name);
    const glm::dmat3 rotation = ephemeris::Orientation(static_cast<int>(i), SecondsAt(2460310.5));
    RequireNear(glm::determinant(rotation), 1.0, 1e-12, label + " determinant");
    RequireNear(glm::dot(rotation[0], rotation[2]), 0.0, 1e-12, label + " axes");
    RequireNear(glm::length(rotation[0]), 1.0, 1e-12, label + " axis length");
  }
}

void EarthPoleIsTilted() {
  const glm::dvec3 pole = NorthPole("Earth", 0.0);
  RequireNear(AngleDegrees(pole, glm::dvec3(0.0, 1.0, 0.0)), 23.44, 0.01, "Earth obliquity");
  // The north pole leans toward the Sun at the June solstice (2024-06-20).
  Require(glm::dot(pole, -RelativePosition("Earth", SecondsAt(2460482.37))) > 0.0, "June is northern summer");
}

// The point of a body under an observer at its parent, as east longitude and
// latitude in degrees.
glm::dvec2 SubParentPoint(std::string_view name, double seconds) {
  const glm::dvec3 to_parent = -RelativePosition(name, seconds);
  const glm::dvec3 fixed = glm::transpose(ephemeris::Orientation(IndexOf(name), seconds)) * glm::normalize(to_parent);
  return glm::degrees(glm::dvec2(std::atan2(fixed.y, fixed.x), std::asin(fixed.z)));
}

double LongitudeDifference(double a, double b) {
  return std::remainder(a - b, 360.0);
}

void GreenwichFacesTheSunAtEquinoxNoon() {
  // 2024-03-20 12:00 UTC is 12:01:09.184 TDB. The equation of time that day is
  // -7.4 minutes, which puts the subsolar point 1.9 degrees east.
  const glm::dvec2 subsolar = SubParentPoint("Earth", SecondsAt(2460390.0) + 69.184);
  RequireNear(subsolar.x, 1.9, 0.5, "subsolar longitude");
  RequireNear(subsolar.y, 0.15, 0.3, "subsolar latitude");
}

void OrientationMatchesHorizonsSubObserverPoints() {
  struct Expected {
    std::string_view name;
    double julian_date;
    double east_longitude;
    double latitude;
    double light_time_minutes;
    double tolerance_degrees;
  };
  // JPL Horizons API, retrieved 2026-12-23: EPHEM_TYPE=OBSERVER,
  // QUANTITIES='14,21', CENTER=500@ the parent, TIME_TYPE=TT. West longitudes
  // are converted to east. Horizons reports the body as seen, one light time
  // earlier.
  const std::vector<Expected> expected = {
      {"Moon", 2460390.0, 4.765372, -6.318996, 0.02236579, 2.0},
      {"Moon", 2462000.0, -6.864984, -2.563229, 0.02088061, 2.0},
      {"Earth", 2460390.0, 4.191957, 0.147177, 8.28317380, 0.5},
      {"Earth", 2462000.0, 3.442547, 13.560428, 8.42096044, 0.5},
      {"Mars", 2460390.0, -172.611845, -16.177655, 11.62968123, 0.5},
      {"Mars", 2467000.0, -219.616361, 25.404998, 13.80706300, 0.5},
      {"Jupiter", 2460390.0, -236.313715, 3.549022, 41.59663124, 0.6},
      {"Jupiter", 2467000.0, -55.106475, -3.534543, 44.83278091, 0.6},
      {"Phobos", 2460390.0, -1.339769, -0.009152, 0.00051416, 3.0},
      {"Io", 2467000.0, -0.524665, 0.005127, 0.02353567, 1.0},
      {"Titan", 2460390.0, 4.450927, -0.199974, 0.06656016, 1.0},
      {"Iapetus", 2460390.0, -1.346072, 0.026870, 0.19288227, 2.0},
      {"Triton", 2460390.0, 2.763481, -0.005356, 0.01971980, 3.0},
      {"Charon", 2460390.0, 1.515365, 0.052067, 0.00108935, 0.5},
  };
  std::string misses;
  for (const Expected& row : expected) {
    const glm::dvec2 actual = SubParentPoint(row.name, SecondsAt(row.julian_date) - 60.0 * row.light_time_minutes);
    const double longitude_error = LongitudeDifference(actual.x, row.east_longitude);
    const double latitude_error = actual.y - row.latitude;
    if (!(std::abs(longitude_error) <= row.tolerance_degrees && std::abs(latitude_error) <= row.tolerance_degrees)) {
      misses += "\n  " + std::string(row.name) + " at JD " + std::to_string(row.julian_date) + ": longitude off " +
                std::to_string(longitude_error) + ", latitude off " + std::to_string(latitude_error);
    }
  }
  Require(misses.empty(), "off target:" + misses);
}

void SynchronousMoonsKeepFacingTheirPlanet() {
  std::string misses;
  for (const CatalogBody& body : Catalog()) {
    // Hyperion tumbles and Nereid spins in 11.6 hours.
    if (body.kind != BodyKind::kMoon || body.name == "Hyperion" || body.name == "Nereid") {
      continue;
    }
    double worst = 0.0;
    for (int day = 0; day < 18262; day += 7) {
      worst = std::max(worst, std::abs(SubParentPoint(body.name, day * kSecondsPerDay).x));
    }
    // The Moon's optical libration in longitude reaches 8 degrees.
    if (!(worst < 10.0)) {
      misses += "\n  " + std::string(body.name) + " drifts " + std::to_string(worst) + " degrees";
    }
  }
  Require(misses.empty(), "not locked:" + misses);
}

void PlutoAndCharonFaceEachOther() {
  for (const double julian_date : {2451545.0, 2460310.5, 2469807.5}) {
    const double seconds = SecondsAt(julian_date);
    const glm::dvec3 charon = RelativePosition("Charon", seconds);
    // Separation from Horizons, COMMAND=901, CENTER=500@999.
    RequireNear(glm::length(charon) / 1000.0, 19596.0, 10.0, "Pluto-Charon distance");
    const glm::dvec3 fixed =
        glm::transpose(ephemeris::Orientation(IndexOf("Pluto"), seconds)) * glm::normalize(charon);
    Require(fixed.x > 0.99, "Charon must hang over Pluto's prime meridian");
  }
}

}  // namespace

int main() {
  int failures = 0;
  failures += RunTest("positions match Horizons", PositionsMatchHorizons);
  failures += RunTest("the Sun stays at the origin", SunStaysAtOrigin);
  failures += RunTest("planets orbit counterclockwise seen from north", PlanetsOrbitCounterclockwiseSeenFromNorth);
  failures += RunTest("Uranian moons orbit on their side", UranianMoonsOrbitOnTheirSide);
  failures += RunTest("Triton orbits retrograde", TritonOrbitsRetrograde);
  failures += RunTest("periods match published values", PeriodsMatchPublishedValues);
  failures += RunTest("orbit path is closed and passes through the body", OrbitPathIsClosedAndPassesThroughTheBody);
  failures += RunTest("orbit path handles degenerate sample counts", OrbitPathHandlesDegenerateSampleCounts);
  failures += RunTest("positions stay bounded outside the fitted years", PositionsStayBoundedOutsideTheFittedYears);
  failures += RunTest("orientation is a rotation", OrientationIsARotation);
  failures += RunTest("Earth's pole is tilted", EarthPoleIsTilted);
  failures += RunTest("Greenwich faces the Sun at equinox noon", GreenwichFacesTheSunAtEquinoxNoon);
  failures += RunTest("orientation matches Horizons sub-observer points", OrientationMatchesHorizonsSubObserverPoints);
  failures += RunTest("synchronous moons keep facing their planet", SynchronousMoonsKeepFacingTheirPlanet);
  failures += RunTest("Pluto and Charon face each other", PlutoAndCharonFaceEachOther);
  return failures;
}
