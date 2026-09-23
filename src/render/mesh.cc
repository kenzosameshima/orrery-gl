#include "render/mesh.h"

#include <cmath>

#include <glm/gtc/constants.hpp>

#include "physics/physics_config.h"
#include "render/render_config.h"

glm::vec3 SphericalToCartesian(float radius, float theta, float phi) {
  const float x = radius * std::sin(theta) * std::cos(phi);
  const float y = radius * std::cos(theta);
  const float z = radius * std::sin(theta) * std::sin(phi);
  return glm::vec3(x, y, z);
}

std::vector<float> GenerateUnitSphereMesh(int stacks, int sectors) {
  std::vector<float> vertices;
  if (stacks <= 0 || sectors <= 0) {
    return vertices;
  }

  const size_t vertices_per_quad = 6;
  vertices.reserve((static_cast<size_t>(stacks) + 1U) *
                   static_cast<size_t>(sectors) * vertices_per_quad * 3);
  const size_t stacks_count = static_cast<size_t>(stacks);
  const size_t sectors_count = static_cast<size_t>(sectors);
  const float stacks_f = static_cast<float>(stacks);
  const float sectors_f = static_cast<float>(sectors);

  for (size_t i = 0; i <= stacks_count; ++i) {
    const float theta1 = (static_cast<float>(i) / stacks_f) * glm::pi<float>();
    const float theta2 =
        ((static_cast<float>(i) + 1.0f) / stacks_f) * glm::pi<float>();

    for (size_t j = 0; j < sectors_count; ++j) {
      const float phi1 =
          (static_cast<float>(j) / sectors_f) * 2.0f * glm::pi<float>();
      const float phi2 = ((static_cast<float>(j) + 1.0f) / sectors_f) *
                         2.0f * glm::pi<float>();

      const glm::vec3 v1 = SphericalToCartesian(1.0f, theta1, phi1);
      const glm::vec3 v2 = SphericalToCartesian(1.0f, theta1, phi2);
      const glm::vec3 v3 = SphericalToCartesian(1.0f, theta2, phi1);
      const glm::vec3 v4 = SphericalToCartesian(1.0f, theta2, phi2);

      vertices.insert(vertices.end(), {v1.x, v1.y, v1.z});
      vertices.insert(vertices.end(), {v2.x, v2.y, v2.z});
      vertices.insert(vertices.end(), {v3.x, v3.y, v3.z});

      vertices.insert(vertices.end(), {v2.x, v2.y, v2.z});
      vertices.insert(vertices.end(), {v4.x, v4.y, v4.z});
      vertices.insert(vertices.end(), {v3.x, v3.y, v3.z});
    }
  }

  return vertices;
}

std::vector<float> CreateGridVertices(
    float size,
    int divisions,
    const std::vector<Body>& bodies,
    const glm::dvec3& camera_position_m,
    const RenderTransform& render_transform) {
  std::vector<float> vertices;
  if (divisions <= 0) {
    return vertices;
  }

  const float step = size / static_cast<float>(divisions);
  const float half_size = size / 2.0f;
  const size_t divisions_count = static_cast<size_t>(divisions);

  const size_t axis_segment_count =
      (divisions_count + 1U) * divisions_count * 2;
  vertices.reserve(axis_segment_count * 2 * 3);

  // The grid is drawn as a single flat plane (constant Y), then bulged
  // per-vertex below based on nearby mass. Anchor that plane to the
  // mass-weighted center of the simulated bodies (in camera-relative render
  // space) rather than a fixed offset, so it tracks the system instead of
  // drifting away from it as bodies move.
  double total_mass = 0.0;
  glm::dvec3 weighted_position_m(0.0);
  for (const Body& body : bodies) {
    if (body.initializing) {
      continue;
    }
    total_mass += body.mass;
    weighted_position_m += body.position * body.mass;
  }
  const glm::dvec3 center_of_mass_m =
      total_mass > 0.0 ? weighted_position_m / total_mass : glm::dvec3(0.0);
  const float center_of_mass_render_y =
      render_transform.PositionRelativeToCamera(center_of_mass_m,
                                                 camera_position_m)
          .y;
  const float y = center_of_mass_render_y;

  for (size_t z_step = 0; z_step <= divisions_count; ++z_step) {
    const float z = -half_size + static_cast<float>(z_step) * step;
    for (size_t x_step = 0; x_step < divisions_count; ++x_step) {
      const float x_start = -half_size + static_cast<float>(x_step) * step;
      const float x_end = x_start + step;

      vertices.push_back(x_start);
      vertices.push_back(y);
      vertices.push_back(z);
      vertices.push_back(x_end);
      vertices.push_back(y);
      vertices.push_back(z);
    }
  }

  for (size_t x_step = 0; x_step <= divisions_count; ++x_step) {
    const float x = -half_size + static_cast<float>(x_step) * step;
    for (size_t z_step = 0; z_step < divisions_count; ++z_step) {
      const float z_start = -half_size + static_cast<float>(z_step) * step;
      const float z_end = z_start + step;

      vertices.push_back(x);
      vertices.push_back(y);
      vertices.push_back(z_start);
      vertices.push_back(x);
      vertices.push_back(y);
      vertices.push_back(z_end);
    }
  }

  // Schwarzschild radius only depends on body mass, not on the vertex being
  // evaluated -- precompute it once per body instead of once per
  // (vertex, body) pair, and filter out initializing bodies up front so the
  // hot loop below doesn't re-check that flag for every vertex either.
  struct GravityWell {
    glm::dvec3 position_m;
    double schwarzschild_radius_m;
  };
  std::vector<GravityWell> wells;
  wells.reserve(bodies.size());
  for (const Body& body : bodies) {
    if (body.initializing) {
      continue;
    }
    wells.push_back(
        {body.position, (2.0 * physics_config::kGravitationalConstant *
                         body.mass) /
                            (physics_config::kSpeedOfLightMps *
                             physics_config::kSpeedOfLightMps)});
  }

  for (size_t i = 0; i < vertices.size(); i += 3) {
    const glm::vec3 render_vertex(vertices[i], vertices[i + 1],
                                  vertices[i + 2]);
    const glm::dvec3 vertex_position_m =
        camera_position_m +
        render_transform.RenderToPhysicsOffset(render_vertex);
    double total_displacement_m = 0.0;

    for (const GravityWell& well : wells) {
      const glm::dvec3 to_object = well.position_m - vertex_position_m;
      const double distance = glm::length(to_object);
      if (distance <= well.schwarzschild_radius_m) {
        continue;
      }

      // Flamm's paraboloid embedding: grows with distance, so it reads as a
      // deep dip near the body (bulge -> 0 as distance -> schwarzschild
      // radius) that flattens out further away.
      const double z =
          2.0 * std::sqrt(well.schwarzschild_radius_m *
                          (distance - well.schwarzschild_radius_m));
      total_displacement_m += z;
    }

    const float displacement_render_units =
        render_transform.Length(total_displacement_m) *
        render_config::kGridDisplacementScale;
    vertices[i + 1] = displacement_render_units - std::abs(y);
  }

  return vertices;
}
