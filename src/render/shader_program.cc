#include "render/shader_program.h"

#include <iostream>
#include <stdexcept>
#include <utility>

namespace {

constexpr char kDefaultVertexShaderSource[] = R"glsl(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec4 aColor;
layout(location=2) in mat4 instanceModel;
layout(location=6) in vec4 instanceColor;
layout(location=7) in float instanceGlow;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform bool use_instancing;
out vec4 vertexColor;
out vec3 worldNormal;
out vec3 worldPosition;
out float viewDepth;
flat out float glowFlag;
flat out float litFlag;
void main() {
  mat4 transform = use_instancing ? instanceModel : model;
  vec4 position = transform * vec4(aPos, 1.0);
  gl_Position = projection * view * position;
  vertexColor = use_instancing ? instanceColor : aColor;

  // aPos lies on the unit sphere mesh, so it doubles as its own normal. Grid
  // and trail geometry is not sphere-shaped and stays unlit.
  worldNormal = aPos;
  worldPosition = position.xyz;
  viewDepth = gl_Position.w;
  glowFlag = use_instancing ? instanceGlow : 0.0;
  litFlag = use_instancing ? 1.0 : 0.0;
}
)glsl";

constexpr char kDefaultFragmentShaderSource[] = R"glsl(#version 330 core
in vec4 vertexColor;
in vec3 worldNormal;
in vec3 worldPosition;
in float viewDepth;
flat in float glowFlag;
flat in float litFlag;
out vec4 FragColor;
uniform float glow_brightness_multiplier;
uniform float far_plane;
uniform vec3 light_position;
void main() {
  // Logarithmic depth: planets up close and orbits tens of AU away do not fit
  // in the precision of a standard depth buffer.
  gl_FragDepth = log2(1.0 + viewDepth) / log2(1.0 + far_plane);

  if (glowFlag > 0.5) {
    FragColor = vec4(vertexColor.rgb * glow_brightness_multiplier, vertexColor.a);
  } else if (litFlag > 0.5) {
    vec3 toLight = normalize(light_position - worldPosition);
    float diffuse = max(dot(normalize(worldNormal), toLight), 0.0);
    FragColor = vec4(vertexColor.rgb * (0.04 + 0.96 * diffuse), vertexColor.a);
  } else {
    FragColor = vertexColor;
  }
}
)glsl";

}  // namespace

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

Program CreateDefaultProgram() {
  return Program(kDefaultVertexShaderSource, kDefaultFragmentShaderSource);
}
