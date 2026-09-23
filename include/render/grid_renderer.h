#ifndef GRAVITY_SIM_INCLUDE_RENDER_GRID_RENDERER_H_
#define GRAVITY_SIM_INCLUDE_RENDER_GRID_RENDERER_H_

#include <vector>

#include <glm/glm.hpp>

#include "physics/body.h"
#include "render/gl_resources.h"
#include "render/render_transform.h"
#include "render/render_types.h"

class GridRenderer {
 public:
  GridRenderer();

  void Update(const std::vector<Body>& bodies,
              const glm::dvec3& camera_position_m,
              const RenderTransform& render_transform);
  void Draw(const RenderContext& render_context) const;

 private:
  VAO vao_;
  VBO vbo_;
  std::vector<float> vertices_;
  std::vector<glm::dvec3> last_body_positions_;
  glm::dvec3 last_camera_position_m_ = glm::dvec3(0.0);
  bool needs_update_ = true;
};

#endif  // GRAVITY_SIM_INCLUDE_RENDER_GRID_RENDERER_H_
