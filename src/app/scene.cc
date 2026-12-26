#include "app/scene.h"

#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>

#include "render/render_config.h"
#include "render/render_transform.h"
#include "simulation/catalog.h"
#include "simulation/ephemeris.h"

namespace {

constexpr float kFieldOfViewDegrees = 45.0f;
constexpr int kOrbitSamples = 360;
constexpr float kOrbitOpacity = 0.55f;

// Opacity of the orbits around each body, indexed like the catalog. They fade
// out when the whole system shrinks to a smudge over its center, and when the
// camera is so close to one member that the lines only streak past it.
std::vector<float> OrbitOpacities(const std::vector<glm::dvec3>& positions_m,
                                  const glm::dvec3& eye) {
  const std::vector<CatalogBody>& catalog = Catalog();
  std::vector<double> size(catalog.size(), 0.0);
  std::vector<double> proximity(catalog.size(), 1.0);
  for (size_t i = 0; i < catalog.size(); ++i) {
    if (catalog[i].parent_index < 0) {
      continue;
    }
    const size_t parent = static_cast<size_t>(catalog[i].parent_index);
    const double radius = glm::distance(positions_m[i], positions_m[parent]);
    size[parent] = std::max(
        size[parent], radius / glm::distance(positions_m[parent], eye));
    proximity[parent] =
        std::min(proximity[parent], glm::distance(positions_m[i], eye) / radius);
  }
  std::vector<float> opacities(catalog.size());
  for (size_t i = 0; i < catalog.size(); ++i) {
    opacities[i] = kOrbitOpacity *
                   static_cast<float>(glm::smoothstep(0.02, 0.08, size[i]) *
                                      glm::smoothstep(0.003, 0.03, proximity[i]));
  }
  return opacities;
}

}  // namespace

Scene BuildScene(const std::vector<glm::dvec3>& positions_m,
                 double seconds_since_j2000,
                 const OrbitCamera& camera,
                 glm::vec2 viewport_pixels,
                 const DisplayOptions& display) {
  const RenderTransform transform;
  const std::vector<CatalogBody>& catalog = Catalog();
  const glm::dvec3 eye = camera.Position();

  Scene scene;
  scene.view.view = camera.View();
  scene.view.projection = glm::perspective(
      glm::radians(kFieldOfViewDegrees), viewport_pixels.x / viewport_pixels.y,
      render_config::kNearPlane, render_config::kFarPlane);
  scene.view.far_plane = render_config::kFarPlane;
  scene.view.sun_position =
      transform.PositionRelativeToCamera(positions_m[0], eye);

  const std::vector<float> orbit_opacities = OrbitOpacities(positions_m, eye);
  std::vector<Sphere> spheres;
  spheres.reserve(catalog.size());
  scene.planets.reserve(catalog.size());
  for (size_t i = 0; i < catalog.size(); ++i) {
    const CatalogBody& body = catalog[i];
    const int index = static_cast<int>(i);
    const glm::dvec3 relative_m = positions_m[i] - eye;
    const double distance_m = glm::length(relative_m);
    const float equatorial =
        transform.ApparentRadius(body.equatorial_radius_m, distance_m);
    const float polar =
        equatorial *
        static_cast<float>(body.polar_radius_m / body.equatorial_radius_m);
    scene.planets.push_back(
        {body.name, transform.PositionRelativeToCamera(positions_m[i], eye),
         glm::mat3(ephemeris::Orientation(index, seconds_since_j2000)),
         glm::vec3(equatorial, equatorial, polar), body.color,
         body.kind == BodyKind::kStar, index == camera.FocusedBody()});
    spheres.push_back({relative_m, body.equatorial_radius_m});

    if (!display.orbits || body.parent_index < 0) {
      continue;
    }
    const glm::dvec3 parent =
        positions_m[static_cast<size_t>(body.parent_index)];
    const float opacity =
        orbit_opacities[static_cast<size_t>(body.parent_index)];
    if (opacity <= 0.0f) {
      continue;
    }
    OrbitDrawItem orbit{{}, body.color, opacity};
    const std::vector<glm::dvec3> path =
        ephemeris::OrbitPath(index, seconds_since_j2000, kOrbitSamples);
    orbit.points.reserve(path.size());
    for (const glm::dvec3& point : path) {
      orbit.points.push_back(
          transform.PositionRelativeToCamera(parent + point, eye));
    }
    scene.orbits.push_back(std::move(orbit));
  }

  scene.screen_bodies = ProjectBodies(spheres, scene.view.view,
                                      scene.view.projection, viewport_pixels);
  HideCrowdedMoons(scene.screen_bodies, camera.FocusedBody());
  return scene;
}
