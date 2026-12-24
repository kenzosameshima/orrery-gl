#ifndef ORRERY_GL_INCLUDE_RENDER_GL_STATE_GUARD_H_
#define ORRERY_GL_INCLUDE_RENDER_GL_STATE_GUARD_H_

#include <array>

#include <GL/glew.h>

// Restores the GL state that renderers change when it goes out of scope, so
// each pass can set what it needs without affecting the others.
class GlStateGuard {
 public:
  GlStateGuard();

  GlStateGuard(const GlStateGuard&) = delete;
  GlStateGuard& operator=(const GlStateGuard&) = delete;

  ~GlStateGuard();

 private:
  // Texture units the renderers bind.
  static constexpr GLuint kTextureUnits = 4;

  GLboolean blend_ = GL_FALSE;
  GLboolean depth_test_ = GL_FALSE;
  GLboolean cull_face_ = GL_FALSE;
  GLboolean depth_mask_ = GL_TRUE;
  std::array<GLboolean, 4> color_mask_{};
  GLint blend_source_rgb_ = 0;
  GLint blend_destination_rgb_ = 0;
  GLint blend_source_alpha_ = 0;
  GLint blend_destination_alpha_ = 0;
  GLint blend_equation_rgb_ = 0;
  GLint blend_equation_alpha_ = 0;
  GLint depth_function_ = 0;
  GLint cull_mode_ = 0;
  GLint front_face_ = 0;
  GLint program_ = 0;
  GLint vertex_array_ = 0;
  GLint array_buffer_ = 0;
  GLint active_texture_ = 0;
  std::array<GLint, kTextureUnits> textures_{};
};

#endif  // ORRERY_GL_INCLUDE_RENDER_GL_STATE_GUARD_H_
