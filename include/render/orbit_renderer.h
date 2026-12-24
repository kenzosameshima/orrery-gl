#ifndef ORRERY_GL_INCLUDE_RENDER_ORBIT_RENDERER_H_
#define ORRERY_GL_INCLUDE_RENDER_ORBIT_RENDERER_H_

#include <span>
#include <vector>

#include <glm/glm.hpp>

#include "render/frame_view.h"
#include "render/gl_resources.h"
#include "render/shader_program.h"

struct OrbitDrawItem {
  // Closed loop: the last point connects back to the first.
  std::vector<glm::vec3> points;
  // sRGB.
  glm::vec3 color;
  float opacity;
};

// Draws orbits as antialiased lines of constant width in pixels. They are
// depth-tested but write no depth, so draw them after the planets.
class OrbitRenderer {
 public:
  OrbitRenderer();

  void Draw(const FrameView& frame, std::span<const OrbitDrawItem> items);

 private:
  Program program_;
  VAO vao_;
  VBO vbo_;
  std::vector<glm::vec3> points_;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_ORBIT_RENDERER_H_
