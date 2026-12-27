#include "render/shader_program.h"

#include <iostream>
#include <stdexcept>
#include <utility>

Shader::Shader(GLenum type, const char* source) {
  id_ = glCreateShader(type);
  glShaderSource(id_, 1, &source, nullptr);
  glCompileShader(id_);

  GLint success = GL_FALSE;
  glGetShaderiv(id_, GL_COMPILE_STATUS, &success);
  if (!success) {
    char info_log[512] = {};
    glGetShaderInfoLog(id_, sizeof(info_log), nullptr, info_log);
    std::cerr << "Shader compilation failed: " << info_log << std::endl;
    glDeleteShader(id_);
    id_ = 0;
  }
}

Shader::Shader(Shader&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

Shader& Shader::operator=(Shader&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteShader(id_);
    }
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

Shader::~Shader() {
  if (id_ != 0) {
    glDeleteShader(id_);
  }
}

GLuint Shader::Id() const {
  return id_;
}

bool Shader::IsValid() const {
  return id_ != 0;
}

Program::Program(const char* vertex_source, const char* fragment_source) {
  Shader vertex_shader(GL_VERTEX_SHADER, vertex_source);
  Shader fragment_shader(GL_FRAGMENT_SHADER, fragment_source);
  if (!vertex_shader.IsValid() || !fragment_shader.IsValid()) {
    throw std::runtime_error("Cannot draw without a working shader.");
  }

  id_ = glCreateProgram();
  glAttachShader(id_, vertex_shader.Id());
  glAttachShader(id_, fragment_shader.Id());
  glLinkProgram(id_);

  GLint success = GL_FALSE;
  glGetProgramiv(id_, GL_LINK_STATUS, &success);
  if (!success) {
    char info_log[512] = {};
    glGetProgramInfoLog(id_, sizeof(info_log), nullptr, info_log);
    std::cerr << "Shader program linking failed: " << info_log << std::endl;
    glDeleteProgram(id_);
    throw std::runtime_error("Cannot draw without a working shader.");
  }
}

Program::Program(Program&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

Program& Program::operator=(Program&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteProgram(id_);
    }
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

Program::~Program() {
  if (id_ != 0) {
    glDeleteProgram(id_);
  }
}

void Program::Use() const {
  if (id_ != 0) {
    glUseProgram(id_);
  }
}

GLint Program::Uniform(const char* name) const {
  return glGetUniformLocation(id_, name);
}
