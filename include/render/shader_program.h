#ifndef ORRERY_GL_INCLUDE_RENDER_SHADER_PROGRAM_H_
#define ORRERY_GL_INCLUDE_RENDER_SHADER_PROGRAM_H_

#include <GL/glew.h>

class Shader {
 public:
  Shader() = default;
  explicit Shader(GLenum type, const char* source);

  Shader(const Shader&) = delete;
  Shader& operator=(const Shader&) = delete;

  Shader(Shader&& other) noexcept;
  Shader& operator=(Shader&& other) noexcept;

  ~Shader();

  [[nodiscard]] GLuint Id() const;
  [[nodiscard]] bool IsValid() const;

 private:
  GLuint id_ = 0;
};

class Program {
 public:
  Program() = default;
  // Throws std::runtime_error when the driver rejects the source.
  Program(const char* vertex_source, const char* fragment_source);

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  Program(Program&& other) noexcept;
  Program& operator=(Program&& other) noexcept;

  ~Program();

  void Use() const;

  [[nodiscard]] GLint Uniform(const char* name) const;

 private:
  GLuint id_ = 0;
};

[[nodiscard]] Program CreateDefaultProgram();

#endif  // ORRERY_GL_INCLUDE_RENDER_SHADER_PROGRAM_H_
