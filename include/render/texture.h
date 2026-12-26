#ifndef ORRERY_GL_INCLUDE_RENDER_TEXTURE_H_
#define ORRERY_GL_INCLUDE_RENDER_TEXTURE_H_

#include <filesystem>
#include <optional>

#include <GL/glew.h>

// How the shader sees 8-bit texel values.
enum class TextureEncoding { kSrgb, kLinear };

// Mipmapped 2D texture that repeats horizontally and clamps vertically, as
// equirectangular maps need. Row 0 (v = 0) is the top of the image.
class Texture {
 public:
  // Logs the reason and returns nullopt when the file is missing, broken or
  // too large for the driver.
  [[nodiscard]] static std::optional<Texture> Load(const std::filesystem::path& path, TextureEncoding encoding);

  // Uninitialized half-float RGBA map to render into. Its mipmaps must be
  // regenerated before it is sampled. Returns nullopt when it does not fit in
  // video memory.
  [[nodiscard]] static std::optional<Texture> CreateRenderTarget(int width, int height);

  Texture(const Texture&) = delete;
  Texture& operator=(const Texture&) = delete;

  Texture(Texture&& other) noexcept;
  Texture& operator=(Texture&& other) noexcept;

  ~Texture();

  void Bind(GLuint unit) const;
  [[nodiscard]] GLuint Id() const;

 private:
  Texture();

  GLuint id_ = 0;
};

#endif  // ORRERY_GL_INCLUDE_RENDER_TEXTURE_H_
