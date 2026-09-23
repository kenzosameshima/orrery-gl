#include "simulation/presets.h"

#include <cmath>
#include <cstddef>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "app/app.h"
#include "physics/body.h"
#include "physics/physics_config.h"
#include "render/render_config.h"

namespace {

enum class BodyKind { kStar, kPlanet, kMoon };

struct CelestialBodyPreset {
  const char* name;
  double mass_kg;
  double radius_m;
  glm::vec4 color;
};

struct OrbitalElements {
  double semi_major_axis_m;
  double eccentricity;
  double inclination_degrees;
  double longitude_of_ascending_node_degrees;
  double argument_of_periapsis_degrees;
  double mean_anomaly_degrees;
};

struct OrbitPreset {
  const char* parent_name;
  OrbitalElements elements;
};

struct CatalogEntry {
  CelestialBodyPreset body;
  BodyKind kind;
  OrbitPreset orbit;
};

struct OrbitalState {
  glm::dvec3 position_m;
  glm::dvec3 velocity_mps;
};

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

double SolveEccentricAnomaly(double mean_anomaly_radians, double eccentricity) {
  double eccentric_anomaly =
      eccentricity < 0.8 ? mean_anomaly_radians : 3.14159265358979323846;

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
                                       const OrbitalElements& elements) {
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

  return glm::dvec3(standard_x, standard_z, standard_y);
}

OrbitalState StateFromOrbitalElements(const OrbitalElements& elements,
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

int FindBodyIndexByName(const std::vector<BodyMetadata>& metadata,
                        const char* name) {
  for (size_t i = 0; i < metadata.size(); ++i) {
    if (metadata[i].name == name) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

double VisualScaleForKind(BodyKind kind) {
  switch (kind) {
    case BodyKind::kStar:
      return 0.08;
    case BodyKind::kPlanet:
      return 0.40;
    case BodyKind::kMoon:
      return 0.80;
  }
  return 1.0;
}

double MinimumRadiusForKind(BodyKind kind) {
  switch (kind) {
    case BodyKind::kStar:
      return 10.0;
    case BodyKind::kPlanet:
      return 0.45;
    case BodyKind::kMoon:
      return 0.25;
  }
  return physics_config::kMinimumRenderRadius;
}

size_t TrailLengthForKind(BodyKind kind) {
  switch (kind) {
    case BodyKind::kStar:
      return 0;
    case BodyKind::kPlanet:
      return render_config::kMaxTrailLength;
    case BodyKind::kMoon:
      return 6000;
  }
  return 0;
}

BodyMetadata MetadataFor(const CatalogEntry& entry, int parent_index) {
  return {
      entry.body.name,
      parent_index,
      entry.kind == BodyKind::kStar,
      entry.kind == BodyKind::kPlanet,
      entry.kind == BodyKind::kMoon,
  };
}

Body MakeBodyFromCatalog(const CatalogEntry& entry,
                         const std::vector<Body>& bodies,
                         int parent_index) {
  glm::dvec3 position(0.0);
  glm::dvec3 velocity(0.0);

  if (parent_index >= 0) {
    const Body& parent = bodies[static_cast<size_t>(parent_index)];
    const OrbitalState relative_state = StateFromOrbitalElements(
        entry.orbit.elements, entry.body.mass_kg, parent.mass);
    position = parent.position + relative_state.position_m;
    velocity = parent.velocity + relative_state.velocity_mps;
  }

  Body body(position, velocity, entry.body.mass_kg, 1.0, entry.body.radius_m);
  body.visual_radius_scale = VisualScaleForKind(entry.kind);
  body.minimum_render_radius = MinimumRadiusForKind(entry.kind);
  body.RecomputeRadius();
  return body;
}

CatalogEntry Star(const char* name,
                  double mass_kg,
                  double radius_m,
                  glm::vec4 color) {
  return {{name, mass_kg, radius_m, color},
          BodyKind::kStar,
          {"", {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}}};
}

CatalogEntry OrbitingBody(const char* name,
                          BodyKind kind,
                          double mass_kg,
                          double radius_m,
                          glm::vec4 color,
                          const char* parent_name,
                          OrbitalElements elements) {
  return {{name, mass_kg, radius_m, color},
          kind,
          {parent_name, elements}};
}

}  // namespace

void LoadInnerSolarSystemPreset(AppState& state) {
  constexpr double kAu = physics_config::kMetersPerAstronomicalUnit;
  constexpr double kKm = 1000.0;

  const std::vector<CatalogEntry> catalog = {
      Star("Sun", 1.98847e30, 695700000.0,
           glm::vec4(1.0f, 0.82f, 0.24f, 1.0f)),

      OrbitingBody("Mercury", BodyKind::kPlanet, 3.3011e23, 2439700.0,
                   glm::vec4(0.62f, 0.58f, 0.52f, 1.0f), "Sun",
                   {0.38709927 * kAu, 0.20563593, 7.00497902, 48.33076593,
                    77.45779628 - 48.33076593,
                    252.25032350 - 77.45779628}),
      OrbitingBody("Venus", BodyKind::kPlanet, 4.8675e24, 6051800.0,
                   glm::vec4(0.95f, 0.74f, 0.42f, 1.0f), "Sun",
                   {0.72333566 * kAu, 0.00677672, 3.39467605, 76.67984255,
                    131.60246718 - 76.67984255,
                    181.97909950 - 131.60246718}),
      OrbitingBody("Earth", BodyKind::kPlanet, 5.97219e24, 6371000.0,
                   glm::vec4(0.0f, 0.42f, 1.0f, 1.0f), "Sun",
                   {1.00000261 * kAu, 0.01671123, -0.00001531, 0.0,
                    102.93768193, 100.46457166 - 102.93768193}),
      OrbitingBody("Moon", BodyKind::kMoon, 7.34767309e22, 1737400.0,
                   glm::vec4(0.78f, 0.78f, 0.74f, 1.0f), "Earth",
                   {384400.0 * kKm, 0.0549, 5.145, 125.08, 318.15, 135.27}),
      OrbitingBody("Mars", BodyKind::kPlanet, 6.4171e23, 3389500.0,
                   glm::vec4(0.9f, 0.3f, 0.18f, 1.0f), "Sun",
                   {1.52371034 * kAu, 0.09339410, 1.84969142, 49.55953891,
                    -23.94362959 - 49.55953891,
                    -4.55343205 - (-23.94362959)}),
      OrbitingBody("Phobos", BodyKind::kMoon, 1.06e16, 11266.7,
                   glm::vec4(0.48f, 0.42f, 0.38f, 1.0f), "Mars",
                   {9378.0 * kKm, 0.0151, 1.08, 35.0, 150.0, 45.0}),
      OrbitingBody("Deimos", BodyKind::kMoon, 2.4e15, 6200.0,
                   glm::vec4(0.52f, 0.47f, 0.43f, 1.0f), "Mars",
                   {23459.0 * kKm, 0.0005, 1.79, 70.0, 210.0, 160.0}),

      OrbitingBody("Jupiter", BodyKind::kPlanet, 1.89813e27, 69911000.0,
                   glm::vec4(0.86f, 0.68f, 0.48f, 1.0f), "Sun",
                   {5.20336301 * kAu, 0.04839266, 1.30530, 100.55615,
                    14.75385 - 100.55615, 34.40438 - 14.75385}),
      OrbitingBody("Io", BodyKind::kMoon, 8.9319e22, 1821600.0,
                   glm::vec4(0.95f, 0.82f, 0.32f, 1.0f), "Jupiter",
                   {421800.0 * kKm, 0.0041, 0.05, 43.0, 84.0, 25.0}),
      OrbitingBody("Europa", BodyKind::kMoon, 4.7998e22, 1560800.0,
                   glm::vec4(0.84f, 0.78f, 0.64f, 1.0f), "Jupiter",
                   {671100.0 * kKm, 0.0094, 0.47, 219.0, 88.0, 60.0}),
      OrbitingBody("Ganymede", BodyKind::kMoon, 1.4819e23, 2631200.0,
                   glm::vec4(0.62f, 0.56f, 0.50f, 1.0f), "Jupiter",
                   {1070400.0 * kKm, 0.0013, 0.20, 63.0, 192.0, 120.0}),
      OrbitingBody("Callisto", BodyKind::kMoon, 1.0759e23, 2410300.0,
                   glm::vec4(0.42f, 0.38f, 0.34f, 1.0f), "Jupiter",
                   {1882700.0 * kKm, 0.0074, 0.28, 298.0, 52.0, 210.0}),

      OrbitingBody("Saturn", BodyKind::kPlanet, 5.6834e26, 58232000.0,
                   glm::vec4(0.88f, 0.76f, 0.52f, 1.0f), "Sun",
                   {9.53707032 * kAu, 0.05415060, 2.48446, 113.71504,
                    92.43194 - 113.71504, 49.94432 - 92.43194}),
      OrbitingBody("Mimas", BodyKind::kMoon, 3.7493e19, 198200.0,
                   glm::vec4(0.67f, 0.66f, 0.62f, 1.0f), "Saturn",
                   {185539.0 * kKm, 0.0196, 1.57, 10.0, 120.0, 20.0}),
      OrbitingBody("Enceladus", BodyKind::kMoon, 1.0802e20, 252100.0,
                   glm::vec4(0.88f, 0.90f, 0.86f, 1.0f), "Saturn",
                   {238042.0 * kKm, 0.0047, 0.02, 40.0, 140.0, 80.0}),
      OrbitingBody("Tethys", BodyKind::kMoon, 6.1745e20, 531100.0,
                   glm::vec4(0.78f, 0.76f, 0.70f, 1.0f), "Saturn",
                   {294672.0 * kKm, 0.0001, 1.09, 70.0, 160.0, 130.0}),
      OrbitingBody("Dione", BodyKind::kMoon, 1.0955e21, 561400.0,
                   glm::vec4(0.70f, 0.69f, 0.65f, 1.0f), "Saturn",
                   {377415.0 * kKm, 0.0022, 0.02, 100.0, 180.0, 170.0}),
      OrbitingBody("Rhea", BodyKind::kMoon, 2.3065e21, 763800.0,
                   glm::vec4(0.62f, 0.61f, 0.58f, 1.0f), "Saturn",
                   {527108.0 * kKm, 0.0010, 0.35, 130.0, 200.0, 220.0}),
      OrbitingBody("Titan", BodyKind::kMoon, 1.3452e23, 2574730.0,
                   glm::vec4(0.95f, 0.58f, 0.24f, 1.0f), "Saturn",
                   {1221870.0 * kKm, 0.0288, 0.33, 160.0, 220.0, 260.0}),
      OrbitingBody("Hyperion", BodyKind::kMoon, 5.62e18, 135000.0,
                   glm::vec4(0.54f, 0.50f, 0.45f, 1.0f), "Saturn",
                   {1481100.0 * kKm, 0.1042, 0.43, 190.0, 240.0, 310.0}),
      OrbitingBody("Iapetus", BodyKind::kMoon, 1.8056e21, 734500.0,
                   glm::vec4(0.50f, 0.48f, 0.44f, 1.0f), "Saturn",
                   {3560820.0 * kKm, 0.0283, 15.47, 220.0, 260.0, 15.0}),

      OrbitingBody("Uranus", BodyKind::kPlanet, 8.6810e25, 25362000.0,
                   glm::vec4(0.56f, 0.86f, 0.90f, 1.0f), "Sun",
                   {19.19126393 * kAu, 0.04716771, 0.76986, 74.22988,
                    170.96424 - 74.22988, 313.23218 - 170.96424}),
      OrbitingBody("Miranda", BodyKind::kMoon, 6.59e19, 235800.0,
                   glm::vec4(0.62f, 0.64f, 0.66f, 1.0f), "Uranus",
                   {129900.0 * kKm, 0.0013, 4.34, 15.0, 90.0, 40.0}),
      OrbitingBody("Ariel", BodyKind::kMoon, 1.353e21, 578900.0,
                   glm::vec4(0.70f, 0.72f, 0.75f, 1.0f), "Uranus",
                   {191020.0 * kKm, 0.0012, 0.04, 45.0, 120.0, 90.0}),
      OrbitingBody("Umbriel", BodyKind::kMoon, 1.172e21, 584700.0,
                   glm::vec4(0.42f, 0.42f, 0.45f, 1.0f), "Uranus",
                   {266300.0 * kKm, 0.0039, 0.13, 75.0, 150.0, 150.0}),
      OrbitingBody("Titania", BodyKind::kMoon, 3.527e21, 788900.0,
                   glm::vec4(0.58f, 0.60f, 0.62f, 1.0f), "Uranus",
                   {435910.0 * kKm, 0.0011, 0.08, 105.0, 180.0, 210.0}),
      OrbitingBody("Oberon", BodyKind::kMoon, 3.014e21, 761400.0,
                   glm::vec4(0.50f, 0.49f, 0.48f, 1.0f), "Uranus",
                   {583520.0 * kKm, 0.0014, 0.07, 135.0, 210.0, 270.0}),

      OrbitingBody("Neptune", BodyKind::kPlanet, 1.02413e26, 24622000.0,
                   glm::vec4(0.22f, 0.38f, 0.95f, 1.0f), "Sun",
                   {30.06896348 * kAu, 0.00858587, 1.76917, 131.72169,
                    44.97135 - 131.72169, 304.88003 - 44.97135}),
      OrbitingBody("Triton", BodyKind::kMoon, 2.139e22, 1353400.0,
                   glm::vec4(0.76f, 0.78f, 0.82f, 1.0f), "Neptune",
                   {354759.0 * kKm, 0.000016, 156.865, 190.0, 80.0, 45.0}),
      OrbitingBody("Nereid", BodyKind::kMoon, 3.1e19, 178500.0,
                   glm::vec4(0.45f, 0.47f, 0.50f, 1.0f), "Neptune",
                   {5513400.0 * kKm, 0.7507, 7.23, 220.0, 120.0, 180.0}),
  };

  state.simulation.bodies.clear();
  state.simulation.body_metadata.clear();
  state.simulation.body_visuals.clear();
  state.simulation.bodies.reserve(catalog.size());
  state.simulation.body_metadata.reserve(catalog.size());

  for (const CatalogEntry& entry : catalog) {
    const int parent_index =
        entry.kind == BodyKind::kStar
            ? -1
            : FindBodyIndexByName(state.simulation.body_metadata,
                                  entry.orbit.parent_name);
    state.simulation.bodies.push_back(
        MakeBodyFromCatalog(entry, state.simulation.bodies, parent_index));
    state.simulation.body_metadata.push_back(MetadataFor(entry, parent_index));
  }

  ConvertToBarycentricFrame(state.simulation.bodies);

  EnsureBodyVisuals(state.simulation);
  for (size_t i = 0; i < catalog.size(); ++i) {
    BodyVisualState& visual = state.simulation.body_visuals[i];
    visual.color = catalog[i].body.color;
    visual.max_trail_length = TrailLengthForKind(catalog[i].kind);
    visual.trail_enabled = visual.max_trail_length > 0;
    visual.glow = catalog[i].kind == BodyKind::kStar;
  }

  state.camera.orbit_target_m = glm::dvec3(0.0);
  state.camera.orbit_distance_m = 36.0 * kAu;
  state.camera.yaw = -90.0f;
  state.camera.pitch = -35.0f;
  state.camera.front = glm::normalize(glm::vec3(0.0f, -0.57f, -0.82f));
  state.camera.up = glm::normalize(glm::vec3(0.0f, 0.82f, -0.57f));
  state.camera.mouse_initialized = false;
  state.camera.focused_body_index = -1;
  state.physics_engine.SetTimeScale(physics_config::kPhysicsTimeScale);
}
