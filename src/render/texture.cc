#include "render/texture.h"

#include <algorithm>
#include <bit>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "stb_image.h"

namespace {

// Applies to the texture bound to GL_TEXTURE_2D.
void SetSamplingParameters() {
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  if (GLEW_EXT_texture_filter_anisotropic) {
    // Keeps surfaces sharp near the limb.
    GLfloat max_anisotropy = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &max_anisotropy);
    glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(max_anisotropy, 8.0f));
  }
}

}  // namespace

std::optional<Texture> Texture::Load(const std::filesystem::path& path, TextureEncoding encoding) {
  // Read through a stream because stb cannot open non-ASCII paths on Windows.
  // Messages leave the folder out, as printing such a path can throw there.
  std::ifstream file(path, std::ios::binary);
  const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  if (bytes.empty()) {
    std::cerr << "Texture not found, using procedural look: " << path.filename() << std::endl;
    return std::nullopt;
  }

  int width = 0;
  int height = 0;
  int channels = 0;
  stbi_set_flip_vertically_on_load(0);
  const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
      stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()), static_cast<int>(bytes.size()), &width,
                            &height, &channels, STBI_rgb_alpha),
      &stbi_image_free);
  if (pixels == nullptr) {
    std::cerr << "Texture is unreadable (" << stbi_failure_reason() << "), using procedural look: " << path.filename()
              << std::endl;
    return std::nullopt;
  }
  GLint max_size = 0;
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_size);
  if (std::max(width, height) > max_size) {
    std::cerr << "Texture exceeds the driver limit of " << max_size << ", using procedural look: " << path.filename()
              << std::endl;
    return std::nullopt;
  }

  GLint previous_texture = 0;
  GLint previous_alignment = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
  glGetIntegerv(GL_UNPACK_ALIGNMENT, &previous_alignment);

  Texture texture;
  glBindTexture(GL_TEXTURE_2D, texture.id_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  const GLint internal_format = encoding == TextureEncoding::kSrgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
  glTexImage2D(GL_TEXTURE_2D, 0, internal_format, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.get());
  glGenerateMipmap(GL_TEXTURE_2D);
  SetSamplingParameters();

  glPixelStorei(GL_UNPACK_ALIGNMENT, previous_alignment);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous_texture));
  return texture;
}

std::optional<Texture> Texture::CreateRenderTarget(int width, int height) {
  GLint previous_texture = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous_texture);
  Texture texture;
  glBindTexture(GL_TEXTURE_2D, texture.id_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
  SetSamplingParameters();
  // Allocates the smaller levels now, so that a lack of memory shows up here.
  glGenerateMipmap(GL_TEXTURE_2D);
  // The cast is for GCC 11, where bit_width does not return an int yet.
  const int last_level = static_cast<int>(std::bit_width(static_cast<unsigned>(std::max(width, height)))) - 1;
  GLint last_width = 0;
  glGetTexLevelParameteriv(GL_TEXTURE_2D, last_level, GL_TEXTURE_WIDTH, &last_width);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous_texture));
  if (last_width == 0) {
    glGetError();  // Handled here, so not an error of the frame.
    std::cerr << "No video memory for a " << width << 'x' << height << " surface map" << std::endl;
    return std::nullopt;
  }
  return texture;
}

Texture::Texture() {
  glGenTextures(1, &id_);
}

Texture::Texture(Texture&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

Texture& Texture::operator=(Texture&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteTextures(1, &id_);
    }
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

Texture::~Texture() {
  if (id_ != 0) {
    glDeleteTextures(1, &id_);
  }
}

void Texture::Bind(GLuint unit) const {
  glActiveTexture(GL_TEXTURE0 + unit);
  glBindTexture(GL_TEXTURE_2D, id_);
}

GLuint Texture::Id() const {
  return id_;
}
