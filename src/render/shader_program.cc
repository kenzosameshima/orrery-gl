#include "render/shader_program.h"

#include <iostream>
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
out float lightIntensity;
out float glowFlag;
void main() {
  mat4 transform = use_instancing ? instanceModel : model;
  gl_Position = projection * view * transform * vec4(aPos, 1.0);
  vertexColor = use_instancing ? instanceColor : aColor;

  // aPos is a point on the unit sphere mesh, so it doubles as its own
  // local-space normal; only meaningful for the instanced sphere pass
  // (grid/trail geometry isn't sphere-shaped, so they stay unlit).
  vec3 normal = normalize(aPos);
  vec3 worldPos = (transform * vec4(aPos, 1.0)).xyz;
  vec3 dirToCenter = normalize(-worldPos);
  lightIntensity = use_instancing ? max(dot(normal, dirToCenter), 0.15) : 1.0;
  glowFlag = use_instancing ? instanceGlow : 0.0;
}
)glsl";

constexpr char kDefaultFragmentShaderSource[] = R"glsl(#version 330 core
in vec4 vertexColor;
in float lightIntensity;
in float glowFlag;
out vec4 FragColor;
uniform float glow_brightness_multiplier;
void main() {
  if (glowFlag > 0.5) {
    FragColor = vec4(vertexColor.rgb * glow_brightness_multiplier, vertexColor.a);
  } else {
    float fade = smoothstep(0.0, 10.0, lightIntensity * 10.0);
    FragColor = vec4(vertexColor.rgb * fade, vertexColor.a);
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
    return;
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
    id_ = 0;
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

bool Program::IsValid() const {
  return id_ != 0;
}

Program CreateDefaultProgram() {
  return Program(kDefaultVertexShaderSource, kDefaultFragmentShaderSource);
}
