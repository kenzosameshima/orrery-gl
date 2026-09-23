#ifndef GRAVITY_SIM_INCLUDE_RENDER_MESH_H_
#define GRAVITY_SIM_INCLUDE_RENDER_MESH_H_

#include <vector>

#include <glm/glm.hpp>

#include "physics/body.h"
#include "render/render_transform.h"

[[nodiscard]] glm::vec3 SphericalToCartesian(float radius,
                                             float theta,
                                             float phi);
[[nodiscard]] std::vector<float> GenerateUnitSphereMesh(int stacks,
                                                        int sectors);
[[nodiscard]] std::vector<float> CreateGridVertices(
    float size,
    int divisions,
    const std::vector<Body>& bodies,
    const glm::dvec3& camera_position_m,
    const RenderTransform& render_transform);

#endif  // GRAVITY_SIM_INCLUDE_RENDER_MESH_H_
