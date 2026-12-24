#ifndef ORRERY_GL_INCLUDE_RENDER_STAR_RENDERER_H_
#define ORRERY_GL_INCLUDE_RENDER_STAR_RENDERER_H_

#include <filesystem>
#include <optional>

#include "render/frame_view.h"
#include "render/gl_resources.h"
#include "render/shader_program.h"
#include "render/texture.h"

// Fills the background with the real sky. Draw it before anything else: it
// ignores the depth buffer and leaves it untouched.
class StarRenderer {
 public:
  explicit StarRenderer(const std::filesystem::path& texture_dir);

  void Draw(const FrameView& frame);

 private:
  Program program_;
  VAO empty_vao_;
  std::optional<Texture> sky_;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_STAR_RENDERER_H_
