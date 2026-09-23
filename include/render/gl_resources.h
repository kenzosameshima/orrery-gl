#ifndef GRAVITY_SIM_INCLUDE_RENDER_GL_RESOURCES_H_
#define GRAVITY_SIM_INCLUDE_RENDER_GL_RESOURCES_H_

#include <GL/glew.h>

class VAO {
 public:
  VAO();

  VAO(const VAO&) = delete;
  VAO& operator=(const VAO&) = delete;

  VAO(VAO&& other) noexcept;
  VAO& operator=(VAO&& other) noexcept;

  ~VAO();

  void Bind() const;
  void Unbind() const;

 private:
  GLuint id_ = 0;
};

class VBO {
 public:
  VBO();

  VBO(const VBO&) = delete;
  VBO& operator=(const VBO&) = delete;

  VBO(VBO&& other) noexcept;
  VBO& operator=(VBO&& other) noexcept;

  ~VBO();

  void Bind() const;
  void Unbind() const;

 private:
  GLuint id_ = 0;
};

#endif  // GRAVITY_SIM_INCLUDE_RENDER_GL_RESOURCES_H_
