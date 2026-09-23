#ifndef GRAVITY_SIM_INCLUDE_RENDER_TRAIL_RENDERER_H_
#define GRAVITY_SIM_INCLUDE_RENDER_TRAIL_RENDERER_H_

#include <vector>

#include <GL/glew.h>
#include <glm/glm.hpp>

#include "physics/body.h"
#include "render/gl_resources.h"
#include "render/render_transform.h"
#include "render/render_types.h"

class TrailRenderer {
 public:
  TrailRenderer();

  void DrawTrails(const RenderContext& render_context,
                  const std::vector<Body>& bodies,
                  const std::vector<BodyVisualState>& body_visuals,
                  bool trails_enabled,
                  const glm::dvec3& camera_position_m,
                  const RenderTransform& render_transform);

 private:
  VAO vao_;
  VBO position_vbo_;
  VBO color_vbo_;
  std::vector<float> trail_positions_data_;
  std::vector<float> trail_colors_data_;
  std::vector<GLint> draw_firsts_;
  std::vector<GLsizei> draw_counts_;
};

#endif  // GRAVITY_SIM_INCLUDE_RENDER_TRAIL_RENDERER_H_
