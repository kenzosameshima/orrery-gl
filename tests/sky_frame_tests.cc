#include "render/sky_frame.h"

#include <cmath>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "check.h"

namespace {

// Simulation-frame direction of a star from its J2000 equatorial coordinates.
glm::dvec3 StarDirection(double right_ascension_degrees, double declination_degrees) {
  const double right_ascension = glm::radians(right_ascension_degrees);
  const double declination = glm::radians(declination_degrees);
  const glm::dvec3 equatorial(std::cos(declination) * std::cos(right_ascension),
                              std::cos(declination) * std::sin(right_ascension), std::sin(declination));
  const double obliquity = glm::radians(23.4392911);
  const glm::dvec3 ecliptic(equatorial.x, equatorial.y * std::cos(obliquity) + equatorial.z * std::sin(obliquity),
                            -equatorial.y * std::sin(obliquity) + equatorial.z * std::cos(obliquity));
  return {ecliptic.x, ecliptic.z, -ecliptic.y};
}

// Pixel of the 8192x4096 map that the shader samples for a direction.
glm::dvec2 MapPixel(const glm::dvec3& simulation_direction) {
  const glm::dvec3 direction = SimulationToSkyMap() * simulation_direction;
  return {(0.5 + std::atan2(direction.y, direction.x) / glm::two_pi<double>()) * 8192.0,
          (0.5 - std::asin(direction.z) / glm::pi<double>()) * 4096.0};
}

void RequireStarAt(const char* name,
                   double right_ascension_degrees,
                   double declination_degrees,
                   const glm::dvec2& measured_pixel) {
  const glm::dvec2 pixel = MapPixel(StarDirection(right_ascension_degrees, declination_degrees));
  RequireNear(pixel.x, measured_pixel.x, 4.0, std::string(name) + " x");
  RequireNear(pixel.y, measured_pixel.y, 4.0, std::string(name) + " y");
}

// The pixels were measured in assets/textures/8k_stars_milky_way.jpg.
void TestBrightStarsLandOnTheirPixels() {
  RequireStarAt("Sirius", 101.2872, -16.7161, {7117.0, 1847.0});
  RequireStarAt("Vega", 279.2347, 38.7837, {2561.0, 2487.0});
  RequireStarAt("Arcturus", 213.9153, 19.1824, {3756.0, 3619.0});
  RequireStarAt("Rigel", 78.6345, -8.2016, {7527.0, 1474.0});
}

void TestGalacticCenterIsAtImageCenter() {
  const glm::dvec2 pixel = MapPixel(StarDirection(266.4050, -28.9362));
  RequireNear(pixel.x, 4096.0, 1.0, "galactic center x");
  RequireNear(pixel.y, 2048.0, 1.0, "galactic center y");
}

void TestFrameIsAProperRotation() {
  const glm::dmat3 rotation = SimulationToSkyMap();
  RequireNear(glm::determinant(rotation), 1.0, 1.0e-8, "determinant");
  const glm::dmat3 product = rotation * glm::transpose(rotation);
  for (int column = 0; column < 3; ++column) {
    for (int row = 0; row < 3; ++row) {
      RequireNear(product[column][row], column == row ? 1.0 : 0.0, 1.0e-8, "orthogonality");
    }
  }
}

}  // namespace

int main() {
  int failures = 0;
  failures += RunTest("bright stars land on their pixels", TestBrightStarsLandOnTheirPixels);
  failures += RunTest("galactic center is at image center", TestGalacticCenterIsAtImageCenter);
  failures += RunTest("frame is a proper rotation", TestFrameIsAProperRotation);
  return failures == 0 ? 0 : 1;
}
