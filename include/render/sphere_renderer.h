#ifndef GRAVITY_SIM_INCLUDE_RENDER_SPHERE_RENDERER_H_
#define GRAVITY_SIM_INCLUDE_RENDER_SPHERE_RENDERER_H_

#include <vector>

#include <glm/glm.hpp>

#include "physics/body.h"
#include "render/gl_resources.h"
#include "render/render_transform.h"
#include "render/render_types.h"

class SphereRenderer {
 public:
  SphereRenderer();

  void DrawBodiesInstanced(const RenderContext& render_context,
                           const std::vector<Body>& bodies,
                           const std::vector<BodyVisualState>& body_visuals,
                           const glm::dvec3& camera_position_m,
                           const RenderTransform& render_transform);

 private:
  VAO vao_;
  VBO vertex_vbo_;
  VBO instance_vbo_;
  VBO instance_color_vbo_;
  VBO instance_glow_vbo_;
  size_t vertex_float_count_ = 0;
  std::vector<float> vertices_;
  std::vector<glm::mat4> instance_models_;
  std::vector<glm::vec4> instance_colors_;
  std::vector<float> instance_glows_;
};

#endif  // GRAVITY_SIM_INCLUDE_RENDER_SPHERE_RENDERER_H_
