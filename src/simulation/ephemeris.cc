#include "simulation/ephemeris.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

#include <glm/gtc/constants.hpp>

#include "physics/physics_config.h"
#include "simulation/catalog.h"
#include "simulation/orbital_elements.h"

namespace ephemeris {
namespace {

constexpr double kKmPerAu = physics_config::kMetersPerAstronomicalUnit / 1000.0;
constexpr double kDaysPerCentury = 36525.0;
constexpr double kSecondsPerDay = 86400.0;
constexpr double kSecondsPerCentury = kDaysPerCentury * kSecondsPerDay;

// Obliquity of the ecliptic at J2000 used by Horizons, 84381.448 arcseconds.
constexpr double kObliquityDegrees = 84381.448 / 3600.0;

struct AngleRates {
  double node = 0.0;
  double periapsis = 0.0;
  double mean_longitude = 0.0;
};

// The plane the elements refer to, by its inclination and ascending node on
// the J2000 ecliptic. The default is the ecliptic itself.
struct ReferencePlane {
  double inclination = 0.0;
  double node = 0.0;
};

struct ShapeDrift {
  double semi_major_axis_km = 0.0;
  double eccentricity = 0.0;
  double inclination = 0.0;
};

// Adds amplitude * sin(phase + rate * T) to the mean longitude, and scales the
// orbit by 1 - distance_fraction * cos(phase + rate * T).
struct PeriodicTerm {
  double amplitude;
  double phase;
  double rate;
  double distance_fraction = 0.0;
};

// Mean elements at J2000 with rates per Julian century. All angles are in
// degrees; longitudes are measured from the node of the reference plane.
struct MeanOrbit {
  std::string_view name;
  double semi_major_axis_km;
  double eccentricity;
  double inclination;
  double node;
  double longitude_of_periapsis;
  double mean_longitude;
  AngleRates rates;
  ReferencePlane plane = {};
  ShapeDrift drift = {};
  std::vector<PeriodicTerm> terms = {};
};

std::vector<MeanOrbit> OrbitTable() {
  return {
      // Planets: JPL SSD, "Approximate Positions of the Planets", Table 1
      // (E. M. Standish), valid 1800-2050. Earth is the Earth-Moon barycenter.
      {"Mercury", 0.38709927 * kKmPerAu, 0.20563593, 7.00497902, 48.33076593, 77.45779628, 252.25032350,
       {-0.12534081, 0.16047689, 149472.67411175}, {}, {0.00000037 * kKmPerAu, 0.00001906, -0.00594749}},
      {"Venus", 0.72333566 * kKmPerAu, 0.00677672, 3.39467605, 76.67984255, 131.60246718, 181.97909950,
       {-0.27769418, 0.00268329, 58517.81538729}, {}, {0.00000390 * kKmPerAu, -0.00004107, -0.00078890}},
      {"Earth", 1.00000261 * kKmPerAu, 0.01671123, -0.00001531, 0.0, 102.93768193, 100.46457166,
       {0.0, 0.32327364, 35999.37244981}, {}, {0.00000562 * kKmPerAu, -0.00004392, -0.01294668}},
      {"Mars", 1.52371034 * kKmPerAu, 0.09339410, 1.84969142, 49.55953891, -23.94362959, -4.55343205,
       {-0.29257343, 0.44441088, 19140.30268499}, {}, {0.00001847 * kKmPerAu, 0.00007882, -0.00813131}},
      {"Jupiter", 5.20288700 * kKmPerAu, 0.04838624, 1.30439695, 100.47390909, 14.72847983, 34.39644051,
       {0.20469106, 0.21252668, 3034.74612775}, {}, {-0.00011607 * kKmPerAu, -0.00013253, -0.00183714}},
      // The table misses Saturn by up to 0.205 degrees in 1912. The longitude term
      // is fitted to Horizons (DE441, 1900-2050) and brings that to 0.12.
      {"Saturn", 9.53667594 * kKmPerAu, 0.05386179, 2.48599187, 113.66242448, 92.59887831, 49.95424423,
       {-0.28867794, -0.41897216, 1222.49362201}, {}, {-0.00125060 * kKmPerAu, -0.00050991, 0.00193609},
       {{0.1156, 113.3423, 631.5789}}},
      {"Uranus", 19.18916464 * kKmPerAu, 0.04725744, 0.77263783, 74.01692503, 170.95427630, 313.23810451,
       {0.04240589, 0.40805281, 428.48202785}, {}, {-0.00196176 * kKmPerAu, -0.00004397, -0.00242939}},
      {"Neptune", 30.06992276 * kKmPerAu, 0.00859048, 1.77004347, 131.78422574, 44.96476227, -55.12002969,
       {-0.00508664, -0.32241464, 218.45945325}, {}, {0.00026291 * kKmPerAu, 0.00005105, 0.00035372}},

      // Dwarf planets: least-squares fit to JPL Horizons heliocentric vectors
      // (geometric, ecliptic J2000, every 20 days, 1950-2050). Horizons
      // solutions: Ceres JPL#48, Pluto system barycenter DE441, Haumea JPL#132,
      // Makemake JPL#130, Eris JPL#103, Gonggong JPL#25.
      {"Ceres", 414000470.2, 0.077693, 10.59519, 80.55972, 153.14423, 160.7969,
       {-1.475, 1.575, 7819.4607}, {},
       {},
       {{0.1598, 245.9291, 1749.5386}}},
      {"Pluto", 5918755000.9, 0.250742, 17.13937, 110.30401, 224.20735, 238.92033,
       {0.0, 0.0, 144.6398}},
      {"Haumea", 6453690823.6, 0.193822, 28.20525, 121.95103, 1.8321, 192.32715,
       {0.0, 0.0, 127.03912}},
      {"Makemake", 6812981240.5, 0.159379, 29.00214, 79.44491, 15.77414, 155.61121,
       {0.0, 0.0, 117.12021}},
      {"Eris", 10154450987.8, 0.437484, 43.99253, 35.97617, 187.1799, 21.03715,
       {0.0, 0.0, 64.36462}},
      {"Gonggong", 10042738070.5, 0.502947, 30.79993, 336.83983, 183.94389, 277.4539,
       {0.0, 0.0, 65.44629}},

      // Moons: least-squares fit to JPL Horizons vectors about the planet's
      // center (geometric, ecliptic J2000, every 6577 minutes, 2000-2050). The
      // reference plane is the one the orbit precesses about: fitted where
      // 50 years constrain it; otherwise the IAU 2015 pole of the planet or
      // moon or, for Iapetus, the Laplace plane of the JPL SSD satellite
      // elements table.

      // DE441. Terms: evection, variation and annual equation. The first two
      // also change the distance, by up to 1.7 percent together.
      {"Moon", 384417.4, 0.054813, 5.14632, 125.05864, 83.37953, 218.32064,
       {-1935.5914, 4067.538, 481266.47494}, {},
       {},
       {{1.2522, 100.7095, 413335.5219, 0.010093},
        {0.5807, 235.6166, 890534.5871, 0.007366},
        {0.1846, 177.5818, 35998.5767}}},

      // MAR099.
      {"Phobos", 9374.8, 0.015123, 1.07459, 128.37357, 344.79521, 173.84464,
       {-15917.1998, 15895.1036, 41231061.01701}, {26.70985, 82.85621}},
      {"Deimos", 23457.5, 0.000268, 1.78798, 13.73369, 210.86488, 218.13072,
       {-663.2569, 643.6093, 10415536.85207}, {25.81945, 82.76735}},

      // JUP365.
      {"Io", 421765.7, 0.004128, 0.03586, 281.90472, 69.41113, 40.30855,
       {-4855.2237, -27010.5316, 7432434.20221}, {2.21514, 337.86979}},
      {"Europa", 671060.6, 0.009301, 0.46533, 204.66703, 249.31274, 234.72659,
       {-1194.234, -27010.7048, 3702711.81626}, {2.22149, 338.007}},
      {"Ganymede", 1070429.7, 0.001948, 0.1853, 78.9325, 306.8291, 241.85556,
       {-272.0986, 201.9834, 1837850.61964}, {2.15299, 338.15654}},
      {"Callisto", 1882744.2, 0.007265, 0.30328, 292.97262, 7.51457, 93.55735,
       {-46.5387, 64.8206, 787883.43646}, {1.87512, 345.64557}},

      // SAT441. The large Mimas and Tethys terms are their mutual 4:2
      // resonance; the first Hyperion term is its 4:3 resonance with Titan.
      {"Mimas", 185535.2, 0.019661, 1.57317, 133.11192, 105.59995, 119.392,
       {-36506.687, 36558.5353, 13952349.39178}, {28.0516, 169.52416},
       {},
       {{42.6875, 138.6002, 517.2324},
        {0.8254, 80.7739, 1459.409}}},
      {"Enceladus", 238034.0, 0.00473, 0.00825, 303.53664, 131.66099, 142.32178,
       {-15230.7584, 12343.9089, 9596282.50477}, {28.0512, 169.52351}},
      {"Tethys", 294673.3, 0.00014, 1.09125, 219.87431, 265.19803, 148.24542,
       {-7226.424, 7230.0759, 6965241.10083}, {28.05045, 169.52175},
       {},
       {{2.2974, 328.6186, 476.815}}},
      {"Dione", 377415.2, 0.002199, 0.02808, 250.89413, 174.36664, 136.95743,
       {-3077.0254, 3078.461, 4804313.33736}, {28.04595, 169.51767}},
      {"Rhea", 527067.4, 0.000964, 0.33385, 310.95489, 165.73023, 12.24299,
       {-1005.1169, 52.1125, 2910678.91684}, {28.02179, 169.49363}},
      {"Titan", 1221864.9, 0.028687, 0.36472, 178.76687, 164.32453, 327.90856,
       {35.7208, 51.8664, 824624.05161}, {28.05399, 169.17383}},
      {"Hyperion", 1481457.7, 0.102679, 0.49884, 226.95034, 194.67374, 249.58332,
       {-255.6086, -1867.2703, 618001.23279}, {27.51942, 169.07885},
       {},
       {{9.1231, 102.48, 20528.7516},
        {2.7717, 85.3505, 617948.1763},
        {0.3027, 327.7897, 1929.5441}}},
      {"Iapetus", 3560841.0, 0.028408, 7.58349, 288.18789, 204.898, 53.69116,
       {-11.4698, 9.9456, 165748.48312}, {13.38003, 164.52988}},

      // URA184.
      {"Miranda", 129847.7, 0.001366, 4.4262, 95.83893, 251.81627, 323.6413,
       {-2024.1042, 1999.4391, 9302576.31052}, {97.72452, 167.63515},
       {},
       {{1.4339, 318.8459, 2865.9035}}},
      {"Ariel", 190929.2, 0.000843, 0.08958, 168.21188, 25.04094, 198.05223,
       {-35.1995, 828.866, 5217072.11928}, {97.80753, 167.62862}},
      {"Umbriel", 265981.3, 0.003804, 0.10314, 207.14918, 339.7584, 246.21028,
       {13.5413, 313.2653, 3172885.59995}, {97.80659, 167.75552}},
      {"Titania", 436281.1, 0.001583, 0.04689, 290.54511, 220.52706, 276.50434,
       {-297.4625, 138.1929, 1510360.44982}, {97.80491, 167.66691}},
      {"Oberon", 583448.6, 0.001526, 0.11261, 357.83645, 168.13425, 347.50886,
       {-78.0575, 81.3987, 976659.62315}, {97.80659, 167.75552}},

      // NEP098. The Nereid term absorbs solar perturbations.
      {"Triton", 354759.1, 0.000127, 156.9126, 153.30701, 230.37347, 211.83639,
       {52.56, 145.8803, 2237526.57207}, {28.1147, 49.20666}},
      {"Nereid", 5514099.6, 0.748387, 5.0559, 319.9062, 256.40067, 112.57396,
       {-3.384, -0.7475, 36513.05944}, {},
       {},
       {{0.5109, 155.1755, 35888.0556}}},
      {"Proteus", 117647.0, 0.00049, 1.0271, 332.60616, 352.68002, 249.52313,
       {49.712, 2813.8469, 11715964.8037}, {28.05672, 49.31154}},
      {"Naiad", 48226.5, 0.000153, 4.7341, 14.49956, 87.802, 103.95748,
       {-62572.5104, 62012.7224, 44664903.60748}, {28.51757, 49.02576}},

      // PLU060, about Pluto's center rather than the system barycenter.
      {"Charon", 19595.8, 0.000161, 0.0021, 287.41206, 172.48531, 321.25052,
       {-279.8336, 0.0794, 2058641.43262}, {112.88969, 227.3941}},
  };
}

// Orbits indexed like Catalog(). The Sun's entry is unused.
std::vector<MeanOrbit> BuildOrbits() {
  const std::vector<MeanOrbit> table = OrbitTable();
  std::vector<MeanOrbit> orbits;
  for (const CatalogBody& body : Catalog()) {
    if (body.parent_index < 0) {
      orbits.push_back({});
      continue;
    }
    const auto found =
        std::find_if(table.begin(), table.end(), [&](const MeanOrbit& orbit) { return orbit.name == body.name; });
    if (found == table.end()) {
      throw std::logic_error("no orbit for " + std::string(body.name));
    }
    orbits.push_back(*found);
  }
  return orbits;
}

const MeanOrbit& OrbitOf(std::size_t body) {
  static const std::vector<MeanOrbit> orbits = BuildOrbits();
  return orbits.at(body);
}

double TermRadians(const PeriodicTerm& term, double centuries) {
  return orbital_elements::DegreesToRadians(term.phase + term.rate * centuries);
}

double TermDegrees(const PeriodicTerm& term, double centuries) {
  return term.amplitude * std::sin(TermRadians(term, centuries));
}

// The Keplerian ellipse a body is on at one instant.
struct Ellipse {
  double semi_major_axis_m;
  double eccentricity;
  double eccentric_anomaly;
  glm::dmat3 perifocal_to_ecliptic;

  glm::dvec3 PointAt(double anomaly) const {
    return orbital_elements::EclipticToSimulation(
        perifocal_to_ecliptic * orbital_elements::PerifocalPosition(semi_major_axis_m, eccentricity, anomaly));
  }
};

Ellipse EllipseAt(const MeanOrbit& orbit, double seconds_since_j2000) {
  const double centuries = seconds_since_j2000 / kSecondsPerCentury;
  // Shape drifts are only meaningful in the years they were fitted to
  // (1800-2050). Freezing them outside keeps every orbit a closed ellipse.
  const double drift_centuries = std::clamp(centuries, -2.0, 0.5);

  const double eccentricity = orbit.eccentricity + orbit.drift.eccentricity * drift_centuries;
  const double inclination = orbit.inclination + orbit.drift.inclination * drift_centuries;
  const double node = orbit.node + orbit.rates.node * centuries;
  const double periapsis = orbit.longitude_of_periapsis + orbit.rates.periapsis * centuries;
  double mean_longitude = orbit.mean_longitude + orbit.rates.mean_longitude * centuries;
  double scale = 1.0;
  for (const PeriodicTerm& term : orbit.terms) {
    mean_longitude += TermDegrees(term, centuries);
    scale -= term.distance_fraction * std::cos(TermRadians(term, centuries));
  }

  const double mean_anomaly =
      orbital_elements::NormalizeRadians(orbital_elements::DegreesToRadians(mean_longitude - periapsis));
  return {
      (orbit.semi_major_axis_km + orbit.drift.semi_major_axis_km * drift_centuries) * scale * 1000.0,
      eccentricity,
      orbital_elements::SolveEccentricAnomaly(mean_anomaly, eccentricity),
      orbital_elements::RotationFromNodeAngles(orbit.plane.node, orbit.plane.inclination, 0.0) *
          orbital_elements::RotationFromNodeAngles(node, inclination, periapsis - node),
  };
}

glm::dvec3 RelativePosition(std::size_t body, double seconds_since_j2000) {
  const Ellipse ellipse = EllipseAt(OrbitOf(body), seconds_since_j2000);
  return ellipse.PointAt(ellipse.eccentric_anomaly);
}

// Tidal locking follows changes in orbital longitude that are slow compared
// with the orbit. Without them Mimas, whose longitude swings by 43 degrees
// over 70 years, would visibly turn away from Saturn.
double SlowLibrationDegrees(const MeanOrbit& orbit, double seconds_since_j2000) {
  constexpr double kSlowOrbitCount = 1000.0;
  double degrees = 0.0;
  for (const PeriodicTerm& term : orbit.terms) {
    if (std::abs(term.rate) * kSlowOrbitCount < orbit.rates.mean_longitude) {
      degrees += TermDegrees(term, seconds_since_j2000 / kSecondsPerCentury);
    }
  }
  return degrees;
}

}  // namespace

std::vector<glm::dvec3> Positions(double seconds_since_j2000) {
  const std::vector<CatalogBody>& bodies = Catalog();
  std::vector<glm::dvec3> positions(bodies.size(), glm::dvec3(0.0));
  for (std::size_t i = 0; i < bodies.size(); ++i) {
    if (bodies[i].parent_index >= 0) {
      positions[i] =
          positions[static_cast<std::size_t>(bodies[i].parent_index)] + RelativePosition(i, seconds_since_j2000);
    }
  }
  return positions;
}

std::vector<glm::dvec3> OrbitPath(int body_index, double seconds_since_j2000, int samples) {
  const auto body = static_cast<std::size_t>(body_index);
  if (samples <= 0 || Catalog().at(body).parent_index < 0) {
    return {};
  }
  const Ellipse ellipse = EllipseAt(OrbitOf(body), seconds_since_j2000);
  std::vector<glm::dvec3> path;
  path.reserve(static_cast<std::size_t>(samples));
  for (int i = 0; i < samples; ++i) {
    // Starting at the body puts it exactly on the drawn line.
    path.push_back(ellipse.PointAt(ellipse.eccentric_anomaly + glm::two_pi<double>() * i / samples));
  }
  return path;
}

double OrbitalPeriodSeconds(int body_index) {
  const auto body = static_cast<std::size_t>(body_index);
  if (Catalog().at(body).parent_index < 0) {
    return 0.0;
  }
  return 360.0 / OrbitOf(body).rates.mean_longitude * kSecondsPerCentury;
}

glm::dmat3 Orientation(int body_index, double seconds_since_j2000) {
  const auto body = static_cast<std::size_t>(body_index);
  const RotationModel& rotation = Catalog().at(body).rotation;
  // Moons that spin backwards about their IAU north pole also orbit backwards
  // about it, so the libration takes the sign of the spin.
  const double libration = SlowLibrationDegrees(OrbitOf(body), seconds_since_j2000);
  const double prime_meridian = rotation.prime_meridian_degrees +
                                rotation.degrees_per_day * seconds_since_j2000 / kSecondsPerDay +
                                (rotation.degrees_per_day < 0.0 ? -libration : libration);
  const glm::dmat3 body_to_equatorial = orbital_elements::RotationFromNodeAngles(
      rotation.pole_right_ascension_degrees + 90.0, 90.0 - rotation.pole_declination_degrees, prime_meridian);
  const glm::dmat3 body_to_ecliptic =
      orbital_elements::RotationFromNodeAngles(0.0, -kObliquityDegrees, 0.0) * body_to_equatorial;
  return {
      orbital_elements::EclipticToSimulation(body_to_ecliptic[0]),
      orbital_elements::EclipticToSimulation(body_to_ecliptic[1]),
      orbital_elements::EclipticToSimulation(body_to_ecliptic[2]),
  };
}

}  // namespace ephemeris
