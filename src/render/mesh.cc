#include "render/mesh.h"

#include <cmath>

#include <glm/gtc/constants.hpp>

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
