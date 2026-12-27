#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "physics/body.h"
#include "physics/physics_config.h"
#include "physics/physics_engine.h"
#include "render/mesh.h"
#include "render/render_transform.h"
#include "simulation/orbital_elements.h"

namespace {

constexpr double kSunMass = 1.98847e30;
constexpr double kEarthMass = 5.97219e24;
constexpr double kEarthOrbitMeters = 1.495978707e11;

struct TestFailure : public std::exception {
  explicit TestFailure(std::string message) : message_(std::move(message)) {}

  [[nodiscard]] const char* what() const noexcept override {
    return message_.c_str();
  }

  std::string message_;
};

void Require(bool condition, const std::string& message) {
  if (!condition) {
    throw TestFailure(message);
  }
}

void RequireNearRelative(double actual,
                         double expected,
                         double relative_tolerance,
                         const std::string& label) {
  const double scale = std::max(1.0, std::abs(expected));
  const double error = std::abs(actual - expected);
  // Written so that NaN fails too.
  if (!(error <= relative_tolerance * scale)) {
    std::ostringstream stream;
    stream << label << ": expected " << expected << ", got " << actual
           << ", relative error " << (error / scale);
    throw TestFailure(stream.str());
  }
}

void ConvertToBarycentricFrame(std::vector<Body>& bodies) {
  double total_mass = 0.0;
  glm::dvec3 center_of_mass(0.0);
  glm::dvec3 total_momentum(0.0);

  for (const Body& body : bodies) {
    total_mass += body.mass;
    center_of_mass += body.position * body.mass;
    total_momentum += body.velocity * body.mass;
  }

  center_of_mass /= total_mass;
  const glm::dvec3 barycentric_velocity = total_momentum / total_mass;

  for (Body& body : bodies) {
    body.position -= center_of_mass;
    body.velocity -= barycentric_velocity;
  }
}

std::vector<Body> MakeTwoBodyOrbit() {
  const double mu =
      physics_config::kEffectiveGravitationalConstant * (kSunMass + kEarthMass);
  const double relative_speed_mps = std::sqrt(mu / kEarthOrbitMeters);
  const double sun_speed_mps = relative_speed_mps * (kEarthMass / kSunMass);

  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(0.0, 0.0, 0.0),
                      glm::dvec3(0.0, 0.0, -sun_speed_mps),
                      kSunMass,
                      1408.0);
  bodies.emplace_back(glm::dvec3(kEarthOrbitMeters, 0.0, 0.0),
                      glm::dvec3(0.0, 0.0, relative_speed_mps),
                      kEarthMass,
                      5515.0);
  ConvertToBarycentricFrame(bodies);
  return bodies;
}

void TestTwoBodyConservation() {
  PhysicsEngine engine;
  std::vector<Body> bodies = MakeTwoBodyOrbit();

  const ConservationMetrics initial =
      engine.ComputeConservationMetrics(bodies);
  const glm::dvec3 initial_momentum = initial.total_momentum;

  for (int step = 0; step < 200; ++step) {
    static_cast<void>(
        engine.Step(bodies, false, 0.001));
  }

  const ConservationMetrics final = engine.ComputeConservationMetrics(bodies);
  const double energy_relative_error =
      std::abs(final.total_energy - initial.total_energy) /
      std::max(1.0, std::abs(initial.total_energy));
  const double momentum_delta =
      glm::length(final.total_momentum - initial_momentum);
  const double momentum_scale =
      kEarthMass *
      std::sqrt(physics_config::kEffectiveGravitationalConstant * kSunMass /
                kEarthOrbitMeters);

  Require(energy_relative_error < 1e-8,
          "two-body total energy drift exceeded tolerance");
  Require(momentum_delta / momentum_scale < 1e-10,
          "two-body total momentum drift exceeded tolerance");
}

void TestTwoBodyOrbitRemainsBound() {
  PhysicsEngine engine;
  std::vector<Body> bodies = MakeTwoBodyOrbit();

  constexpr int kSimulatedDays = 3;
  for (int day = 0; day < kSimulatedDays; ++day) {
    static_cast<void>(engine.Step(bodies, false, 1.0));
  }

  const double separation = glm::length(bodies[1].position - bodies[0].position);
  Require(separation > 0.95 * kEarthOrbitMeters &&
              separation < 1.05 * kEarthOrbitMeters,
          "two-body orbit separation left expected stable range");
}

void TestCollisionMergesBodiesAndConservesMomentum() {
  PhysicsEngine engine;
  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(-1.0, 0.0, 0.0),
                      glm::dvec3(3.0, 0.0, 0.0),
                      4.0,
                      1000.0,
                      10.0);
  bodies.emplace_back(glm::dvec3(1.0, 0.0, 0.0),
                      glm::dvec3(-5.0, 0.0, 0.0),
                      2.0,
                      1000.0,
                      10.0);

  const glm::dvec3 initial_momentum =
      bodies[0].velocity * bodies[0].mass + bodies[1].velocity * bodies[1].mass;
  const double initial_mass = bodies[0].mass + bodies[1].mass;

  static_cast<void>(engine.Step(
      bodies,
      false,
      physics_config::kFixedPhysicsStepSeconds /
          physics_config::kPhysicsTimeScale));

  Require(bodies.size() == 1, "overlapping bodies should merge into one body");
  RequireNearRelative(bodies[0].mass, initial_mass, 1e-14,
                      "merged body mass");
  const glm::dvec3 final_momentum = bodies[0].velocity * bodies[0].mass;
  Require(glm::length(final_momentum - initial_momentum) < 1e-8,
          "merged body should conserve linear momentum");
}

void TestFixedTimestepQuantizesFrameDelta() {
  PhysicsEngine engine;
  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(0.0), glm::dvec3(0.0), kEarthMass, 5515.0);

  constexpr double kSixtyFpsDelta = 1.0 / 60.0;
  const double simulated_delta =
      engine.Step(bodies, false, kSixtyFpsDelta);

  const int expected_steps = std::min(
      static_cast<int>((kSixtyFpsDelta * physics_config::kPhysicsTimeScale) /
                       physics_config::kFixedPhysicsStepSeconds),
      physics_config::kMaxFixedPhysicsStepsPerFrame);
  RequireNearRelative(
      simulated_delta,
      static_cast<double>(expected_steps) *
          physics_config::kFixedPhysicsStepSeconds,
      1e-14,
      "fixed timestep should advance by whole physics quanta at 60 FPS");
}

void TestMasslessBodyFallsLikeAnyOther() {
  PhysicsEngine engine;
  std::vector<Body> bodies = MakeTwoBodyOrbit();
  bodies[1].mass = 0.0;
  bodies[1].RecomputeRadius();
  static_cast<void>(engine.Step(bodies, false, 0.01));

  const double expected = physics_config::kEffectiveGravitationalConstant *
                          kSunMass / (kEarthOrbitMeters * kEarthOrbitMeters);
  RequireNearRelative(glm::length(bodies[1].acceleration) / expected, 1.0, 1e-4,
                      "acceleration of a massless body");
  Require(glm::length(bodies[0].acceleration) == 0.0,
          "a massless body should not pull");
}

void TestStepsBeyondTheFrameLimitAreDropped() {
  PhysicsEngine engine;
  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(0.0), glm::dvec3(0.0), kEarthMass, 5515.0);

  constexpr double kLongestFrame =
      physics_config::kMaxFixedPhysicsStepsPerFrame *
      physics_config::kFixedPhysicsStepSeconds;
  // The second one overflows an int count of steps.
  for (const double stall_seconds : {100.0, 1.0e9}) {
    RequireNearRelative(engine.Step(bodies, false, stall_seconds),
                        kLongestFrame, 1e-14, "simulated time after a stall");
    Require(engine.Step(bodies, false, 0.0) == 0.0,
            "a stall should not leave steps for later frames");
  }
}

void TestMergePreservesVolume() {
  PhysicsEngine engine;
  // Both radii that follow from the density and radii set by hand.
  for (const double radius : {0.0, 10.0}) {
    std::vector<Body> bodies;
    bodies.emplace_back(glm::dvec3(0.0), glm::dvec3(0.0), 4.0e6, 1000.0,
                        radius);
    bodies.emplace_back(glm::dvec3(1.0, 0.0, 0.0), glm::dvec3(0.0), 8.0e6,
                        8000.0, 0.5 * radius);
    const auto cube = [](double value) { return value * value * value; };
    const double expected =
        cube(bodies[0].physical_radius_m) + cube(bodies[1].physical_radius_m);

    static_cast<void>(engine.Step(bodies, false, 0.01));
    Require(bodies.size() == 1, "overlapping bodies should merge");
    RequireNearRelative(cube(bodies[0].physical_radius_m), expected, 1e-12,
                        "cubed radius of the merged body");
  }
}

void TestDegreesToRadiansConversion() {
  RequireNearRelative(orbital_elements::DegreesToRadians(180.0),
                      glm::pi<double>(), 1e-14,
                      "180 degrees should be pi radians");
  RequireNearRelative(orbital_elements::DegreesToRadians(360.0),
                      2.0 * glm::pi<double>(), 1e-14,
                      "360 degrees should be 2*pi radians");
}

void TestNormalizeRadiansWrapsToPositiveRange() {
  const double normalized =
      orbital_elements::NormalizeRadians(-glm::pi<double>() / 2.0);
  Require(normalized >= 0.0 && normalized < 2.0 * glm::pi<double>(),
          "normalized angle should land in [0, 2*pi)");
  RequireNearRelative(normalized, 1.5 * glm::pi<double>(), 1e-12,
                      "-pi/2 should normalize to 3*pi/2");
}

void TestSolveEccentricAnomalySatisfiesKeplersEquation() {
  const double mean_anomalies[] = {0.0, 0.3, 1.5, 3.0, 5.5};
  const double eccentricities[] = {0.0, 0.2, 0.5, 0.9};

  for (double mean_anomaly : mean_anomalies) {
    for (double eccentricity : eccentricities) {
      const double eccentric_anomaly =
          orbital_elements::SolveEccentricAnomaly(mean_anomaly, eccentricity);
      const double residual =
          eccentric_anomaly - eccentricity * std::sin(eccentric_anomaly) -
          mean_anomaly;
      Require(std::abs(residual) < 1e-10,
              "solved eccentric anomaly should satisfy Kepler's equation");
    }
  }
}

void TestProgradeOrbitIsCounterclockwiseFromNorth() {
  // Prograde orbits turn counterclockwise seen from ecliptic north, which is
  // +Y here, so their angular momentum must point along +Y.
  const orbital_elements::Elements elements{
      kEarthOrbitMeters, 0.0167, 0.0, 0.0, 102.9, 40.0};
  const orbital_elements::State state = orbital_elements::StateFromElements(
      elements, kEarthMass, kSunMass);
  const glm::dvec3 normal =
      glm::normalize(glm::cross(state.position_m, state.velocity_mps));
  RequireNearRelative(normal.y, 1.0, 1e-12, "orbit normal y");
}

void TestStateFromElementsCircularOrbitMatchesVisViva() {
  constexpr double kSemiMajorAxisMeters = kEarthOrbitMeters;
  const orbital_elements::Elements elements{
      kSemiMajorAxisMeters, 0.0, 0.0, 0.0, 0.0, 0.7};

  const orbital_elements::State state = orbital_elements::StateFromElements(
      elements, 0.0, kSunMass);

  const double mu = physics_config::kEffectiveGravitationalConstant * kSunMass;
  const double expected_speed = std::sqrt(mu / kSemiMajorAxisMeters);

  RequireNearRelative(glm::length(state.position_m), kSemiMajorAxisMeters,
                      1e-9, "circular orbit radius should equal semi-major axis");
  RequireNearRelative(glm::length(state.velocity_mps), expected_speed, 1e-9,
                      "circular orbit speed should match vis-viva");
  Require(std::abs(glm::dot(state.position_m, state.velocity_mps)) <
              1e-6 * kSemiMajorAxisMeters * expected_speed,
          "circular orbit velocity should be perpendicular to position");
}

void TestStateFromElementsPeriapsisDistance() {
  constexpr double kSemiMajorAxisMeters = kEarthOrbitMeters;
  constexpr double kEccentricity = 0.3;
  const orbital_elements::Elements elements{
      kSemiMajorAxisMeters, kEccentricity, 0.0, 0.0, 0.0, 0.0};

  const orbital_elements::State state = orbital_elements::StateFromElements(
      elements, 0.0, kSunMass);

  const double expected_periapsis =
      kSemiMajorAxisMeters * (1.0 - kEccentricity);
  RequireNearRelative(glm::length(state.position_m), expected_periapsis,
                      1e-9,
                      "zero mean anomaly should place the body at periapsis");
}

void TestGenerateUnitSphereMeshInvalidInputReturnsEmpty() {
  Require(GenerateUnitSphereMesh(0, 8).empty(),
          "zero stacks should produce no vertices");
  Require(GenerateUnitSphereMesh(8, 0).empty(),
          "zero sectors should produce no vertices");
}

void TestGenerateUnitSphereMeshVerticesLieOnUnitSphere() {
  const std::vector<float> vertices = GenerateUnitSphereMesh(6, 8);
  Require(!vertices.empty(), "sphere mesh should be non-empty");
  Require(vertices.size() % 3 == 0,
          "sphere vertex data should be a whole number of (x, y, z) triples");

  for (size_t i = 0; i < vertices.size(); i += 3) {
    const double length = std::sqrt(
        static_cast<double>(vertices[i]) * vertices[i] +
        static_cast<double>(vertices[i + 1]) * vertices[i + 1] +
        static_cast<double>(vertices[i + 2]) * vertices[i + 2]);
    RequireNearRelative(length, 1.0, 1e-5,
                        "every sphere mesh vertex should lie on the unit sphere");
  }
}

void TestCreateGridVerticesInvalidDivisionsReturnsEmpty() {
  const std::vector<Body> bodies;
  const RenderTransform render_transform;
  Require(CreateGridVertices(100.0f, 0, bodies, glm::dvec3(0.0),
                             render_transform)
              .empty(),
          "zero divisions should produce no grid vertices");
}

void TestCreateGridVerticesVertexCountMatchesDivisions() {
  const std::vector<Body> bodies;
  const RenderTransform render_transform;
  constexpr int kDivisions = 4;
  const std::vector<float> vertices = CreateGridVertices(
      100.0f, kDivisions, bodies, glm::dvec3(0.0), render_transform);

  const size_t expected_floats =
      12U * (static_cast<size_t>(kDivisions) + 1U) *
      static_cast<size_t>(kDivisions);
  Require(vertices.size() == expected_floats,
          "grid vertex count should match the two axis-aligned line grids");
}

void TestCreateGridVerticesFlatWithoutBodies() {
  const std::vector<Body> bodies;
  const RenderTransform render_transform;
  const std::vector<float> vertices =
      CreateGridVertices(100.0f, 4, bodies, glm::dvec3(0.0), render_transform);

  Require(!vertices.empty(), "grid should have vertices to check");
  for (size_t i = 1; i < vertices.size(); i += 3) {
    RequireNearRelative(vertices[i], 0.0, 1e-6,
                        "grid should be perfectly flat with no bodies nearby");
  }
}

void TestCreateGridVerticesStaysOnPlaneFromBelow() {
  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(0.0), glm::dvec3(0.0), 1.0, 1408.0);
  const RenderTransform render_transform;
  const double depth_m = 10.0 / render_transform.render_units_per_meter;
  const std::vector<float> vertices = CreateGridVertices(
      100.0f, 4, bodies, glm::dvec3(0.0, -depth_m, 0.0), render_transform);
  RequireNearRelative(vertices[1], 10.0, 1e-3, "grid height above camera");
}

void TestCreateGridVerticesWarpsWithMassiveBody() {
  std::vector<Body> bodies;
  bodies.emplace_back(glm::dvec3(0.0), glm::dvec3(0.0), kSunMass, 1408.0);
  const RenderTransform render_transform;
  const std::vector<float> flat_vertices = CreateGridVertices(
      100.0f, 4, {}, glm::dvec3(0.0), render_transform);
  const std::vector<float> warped_vertices = CreateGridVertices(
      100.0f, 4, bodies, glm::dvec3(0.0), render_transform);

  Require(flat_vertices.size() == warped_vertices.size(),
          "adding a body should not change the grid vertex count");

  bool found_difference = false;
  for (size_t i = 1; i < warped_vertices.size(); i += 3) {
    if (std::abs(warped_vertices[i] - flat_vertices[i]) > 1e-6) {
      found_difference = true;
      break;
    }
  }
  Require(found_difference,
          "a massive nearby body should visibly displace the grid");

  for (float value : warped_vertices) {
    Require(std::isfinite(value),
            "grid distortion should never produce NaN/Inf, even near the "
            "Schwarzschild radius");
  }
}

void TestApparentRadiusIsTrueScaleUpCloseAndNeverVanishes() {
  const RenderTransform transform;
  // Mars seen from Phobos distance is drawn at its real size, well inside
  // Phobos's 9378 km orbit.
  RequireNearRelative(transform.ApparentRadius(3.3895e6, 2.0e7),
                      transform.Length(3.3895e6), 1e-6, "close radius");
  Require(transform.ApparentRadius(3.3895e6, 4.5e12) >
              transform.Length(3.3895e6),
          "a body tens of AU away should be enlarged to stay visible");
}

void RunTest(const char* name, void (*test)()) {
  test();
  std::cout << "[PASS] " << name << '\n';
}

}  // namespace

int main() {
  try {
    RunTest("two-body conservation", TestTwoBodyConservation);
    RunTest("two-body bounded stability", TestTwoBodyOrbitRemainsBound);
    RunTest("collision merge conserves momentum",
            TestCollisionMergesBodiesAndConservesMomentum);
    RunTest("fixed timestep quantization", TestFixedTimestepQuantizesFrameDelta);
    RunTest("massless body falls like any other",
            TestMasslessBodyFallsLikeAnyOther);
    RunTest("steps beyond the frame limit are dropped",
            TestStepsBeyondTheFrameLimitAreDropped);
    RunTest("merge preserves volume", TestMergePreservesVolume);
    RunTest("degrees to radians conversion", TestDegreesToRadiansConversion);
    RunTest("normalize radians wraps to positive range",
            TestNormalizeRadiansWrapsToPositiveRange);
    RunTest("eccentric anomaly satisfies Kepler's equation",
            TestSolveEccentricAnomalySatisfiesKeplersEquation);
    RunTest("prograde orbit is counterclockwise from north",
            TestProgradeOrbitIsCounterclockwiseFromNorth);
    RunTest("grid stays on its plane when seen from below",
            TestCreateGridVerticesStaysOnPlaneFromBelow);
    RunTest("circular orbit state matches vis-viva",
            TestStateFromElementsCircularOrbitMatchesVisViva);
    RunTest("eccentric orbit state matches periapsis distance",
            TestStateFromElementsPeriapsisDistance);
    RunTest("unit sphere mesh rejects invalid input",
            TestGenerateUnitSphereMeshInvalidInputReturnsEmpty);
    RunTest("unit sphere mesh vertices lie on unit sphere",
            TestGenerateUnitSphereMeshVerticesLieOnUnitSphere);
    RunTest("grid vertices reject invalid divisions",
            TestCreateGridVerticesInvalidDivisionsReturnsEmpty);
    RunTest("grid vertex count matches divisions",
            TestCreateGridVerticesVertexCountMatchesDivisions);
    RunTest("grid is flat without bodies",
            TestCreateGridVerticesFlatWithoutBodies);
    RunTest("grid warps near a massive body",
            TestCreateGridVerticesWarpsWithMassiveBody);
    RunTest("apparent radius is true scale up close",
            TestApparentRadiusIsTrueScaleUpCloseAndNeverVanishes);
  } catch (const std::exception& error) {
    std::cerr << "[FAIL] " << error.what() << '\n';
    return 1;
  }

  return 0;
}
