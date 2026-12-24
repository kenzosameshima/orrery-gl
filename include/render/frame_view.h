#ifndef ORRERY_GL_INCLUDE_RENDER_FRAME_VIEW_H_
#define ORRERY_GL_INCLUDE_RENDER_FRAME_VIEW_H_

#include <glm/glm.hpp>

// Everything the renderers need to know about the camera for one frame. The
// camera sits at the origin, so positions are camera-relative render units.
struct FrameView {
  glm::mat4 view;
  glm::mat4 projection;
  float far_plane;
  glm::vec3 sun_position;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_FRAME_VIEW_H_
