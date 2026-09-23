#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <glm/glm.hpp>

#include "physics/body.h"
#include "physics/physics_config.h"
#include "physics/physics_engine.h"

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
  if (error > relative_tolerance * scale) {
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
  } catch (const std::exception& error) {
    std::cerr << "[FAIL] " << error.what() << '\n';
    return 1;
  }

  return 0;
}
