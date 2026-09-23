#include "render/trail_renderer.h"

#include <algorithm>

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>

#include "render/render_config.h"

TrailRenderer::TrailRenderer() {
  vao_.Bind();

  position_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               render_config::kMaxTrailLength * 3 * sizeof(float), nullptr,
               GL_DYNAMIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
  glEnableVertexAttribArray(0);

  color_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               render_config::kMaxTrailLength * 4 * sizeof(float), nullptr,
               GL_DYNAMIC_DRAW);
  glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);

  vao_.Unbind();

  trail_positions_data_.reserve(render_config::kMaxTrailLength * 3);
  trail_colors_data_.reserve(render_config::kMaxTrailLength * 4);
}

void TrailRenderer::DrawTrails(
    const RenderContext& render_context,
    const std::vector<Body>& bodies,
    const std::vector<BodyVisualState>& body_visuals,
    bool trails_enabled,
    const glm::dvec3& camera_position_m,
    const RenderTransform& render_transform) {
  if (!trails_enabled) {
    return;
  }

  const size_t count = std::min(bodies.size(), body_visuals.size());
  for (size_t body_index = 0; body_index < count; ++body_index) {
    const BodyVisualState& visual = body_visuals[body_index];
    if (visual.trail_positions_m.size() < 2) {
      continue;
    }

    trail_positions_data_.clear();
    trail_colors_data_.clear();

    for (size_t i = 0; i < visual.trail_positions_m.size(); ++i) {
      const glm::vec3 pos = render_transform.PositionRelativeToCamera(
          visual.trail_positions_m[i], camera_position_m);
      trail_positions_data_.push_back(pos.x);
      trail_positions_data_.push_back(pos.y);
      trail_positions_data_.push_back(pos.z);

      const float age = visual.trail_ages[i];
      const float alpha = 0.1f + (0.8f * (1.0f - age));

      trail_colors_data_.push_back(visual.color.r);
      trail_colors_data_.push_back(visual.color.g);
      trail_colors_data_.push_back(visual.color.b);
      trail_colors_data_.push_back(alpha);
    }

    position_vbo_.Bind();
    glBufferSubData(
        GL_ARRAY_BUFFER, 0,
        static_cast<GLsizeiptr>(trail_positions_data_.size() * sizeof(float)),
        trail_positions_data_.data());

    color_vbo_.Bind();
    glBufferSubData(
        GL_ARRAY_BUFFER, 0,
        static_cast<GLsizeiptr>(trail_colors_data_.size() * sizeof(float)),
        trail_colors_data_.data());

    const glm::mat4 model = glm::mat4(1.0f);
    glUniformMatrix4fv(render_context.model_loc, 1, GL_FALSE,
                       glm::value_ptr(model));

    vao_.Bind();
    glLineWidth(2.0f);
    glDrawArrays(GL_LINE_STRIP, 0,
                 static_cast<GLsizei>(visual.trail_positions_m.size()));
  }
}
