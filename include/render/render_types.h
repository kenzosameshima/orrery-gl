#ifndef ORRERY_GL_INCLUDE_RENDER_RENDER_TYPES_H_
#define ORRERY_GL_INCLUDE_RENDER_RENDER_TYPES_H_

#include <deque>

#include <GL/glew.h>
#include <glm/glm.hpp>

struct BodyVisualState {
  glm::vec4 color = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
  std::deque<glm::dvec3> trail_positions_m;
  std::deque<float> trail_ages;
  double trail_time_since_last_sample = 0.0;
  size_t max_trail_length = 0;
  bool trail_enabled = true;
  bool glow = false;
};

struct RenderContext {
  GLint model_loc = -1;
  GLint view_loc = -1;
  GLint projection_loc = -1;
  GLint use_instancing_loc = -1;
  GLint light_position_loc = -1;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_RENDER_TYPES_H_
