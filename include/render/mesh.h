#ifndef ORRERY_GL_INCLUDE_RENDER_MESH_H_
#define ORRERY_GL_INCLUDE_RENDER_MESH_H_

#include <vector>

#include <glm/glm.hpp>

[[nodiscard]] glm::vec3 SphericalToCartesian(float radius,
                                             float theta,
                                             float phi);
[[nodiscard]] std::vector<float> GenerateUnitSphereMesh(int stacks,
                                                        int sectors);

#endif  // ORRERY_GL_INCLUDE_RENDER_MESH_H_
