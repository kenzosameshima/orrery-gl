#include "render/orbit_renderer.h"

#include <cstddef>
#include <string>

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>

#include "render/gl_state_guard.h"
#include "render/glsl_common.h"

namespace {

// Each instance is one segment, expanded to a screen-space quad because core
// profile contexts only guarantee one-pixel-wide aliased lines.
constexpr char kVertexSource[] = R"glsl(#version 330 core
layout(location=0) in vec3 segmentStart;
layout(location=1) in vec3 segmentEnd;
uniform mat4 view_projection;
uniform vec2 viewport_size;
uniform float half_width;
out float viewDepth;
noperspective out float edgeDistance;

// Narrows the visible range `t` of the segment to one side of a clip plane,
// given the signed distances of its ends.
void ClipRange(float start_distance, float end_distance, inout vec2 t) {
  float change = end_distance - start_distance;
  if (change == 0.0) {
    if (start_distance < 0.0) {
      t = vec2(1.0, 0.0);
    }
    return;
  }
  float crossing = -start_distance / change;
  if (change > 0.0) {
    t.x = max(t.x, crossing);
  } else {
    t.y = min(t.y, crossing);
  }
}

void main() {
  vec4 start = view_projection * vec4(segmentStart, 1.0);
  vec4 end = view_projection * vec4(segmentEnd, 1.0);

  // Orbits can pass right by the camera with ends astronomical units away.
  // Clipping slightly outside the view keeps the quads small enough for the
  // rasterizer to stay precise.
  const float kMargin = 1.1;
  const float kMinimumDepth = 2e-5;
  vec2 t = vec2(0.0, 1.0);
  ClipRange(start.w - kMinimumDepth, end.w - kMinimumDepth, t);
  ClipRange(kMargin * start.w - start.x, kMargin * end.w - end.x, t);
  ClipRange(kMargin * start.w + start.x, kMargin * end.w + end.x, t);
  ClipRange(kMargin * start.w - start.y, kMargin * end.w - end.y, t);
  ClipRange(kMargin * start.w + start.y, kMargin * end.w + end.y, t);
  if (t.x >= t.y) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    viewDepth = 0.0;
    edgeDistance = 0.0;
    return;
  }
  vec4 clipped_start = mix(start, end, t.x);
  vec4 clipped_end = mix(start, end, t.y);

  vec2 start_pixels = clipped_start.xy / clipped_start.w * viewport_size * 0.5;
  vec2 end_pixels = clipped_end.xy / clipped_end.w * viewport_size * 0.5;
  vec2 along = end_pixels - start_pixels;
  float pixel_length = length(along);
  along = pixel_length > 1e-6 ? along / pixel_length : vec2(1.0, 0.0);

  vec4 position = gl_VertexID < 2 ? clipped_start : clipped_end;
  float side = (gl_VertexID & 1) == 0 ? -1.0 : 1.0;
  vec2 offset = vec2(-along.y, along.x) * side * half_width;
  gl_Position = position + vec4(offset / (viewport_size * 0.5) * position.w, 0.0, 0.0);
  viewDepth = position.w;
  edgeDistance = side * half_width;
}
)glsl";

constexpr char kFragmentSource[] = R"glsl(
in float viewDepth;
noperspective in float edgeDistance;
out vec4 FragColor;
uniform vec4 color;
uniform float half_width;
void main() {
  gl_FragDepth = LogDepth(viewDepth);
  FragColor = vec4(color.rgb, color.a * clamp(half_width - abs(edgeDistance), 0.0, 1.0));
}
)glsl";

}  // namespace

OrbitRenderer::OrbitRenderer() : program_(kVertexSource, (std::string(kGlslFragmentCommon) + kFragmentSource).c_str()) {
  const GlStateGuard state_guard;
  vao_.Bind();
  for (GLuint attribute = 0; attribute < 2; ++attribute) {
    glEnableVertexAttribArray(attribute);
    glVertexAttribDivisor(attribute, 1);
  }
}

void OrbitRenderer::Draw(const FrameView& frame, std::span<const OrbitDrawItem> items) {
  points_.clear();
  for (const OrbitDrawItem& item : items) {
    if (item.points.size() >= 2) {
      points_.insert(points_.end(), item.points.begin(), item.points.end());
      points_.push_back(item.points.front());
    }
  }
  if (points_.empty() || !program_.IsValid()) {
    return;
  }

  const GlStateGuard state_guard;
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendEquation(GL_FUNC_ADD);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  GLint viewport[4] = {};
  glGetIntegerv(GL_VIEWPORT, viewport);
  const glm::mat4 view_projection = frame.projection * frame.view;
  program_.Use();
  glUniformMatrix4fv(program_.Uniform("view_projection"), 1, GL_FALSE, glm::value_ptr(view_projection));
  glUniform2f(program_.Uniform("viewport_size"), static_cast<GLfloat>(viewport[2]), static_cast<GLfloat>(viewport[3]));
  // Includes the half pixel on each side that fades out for antialiasing.
  glUniform1f(program_.Uniform("half_width"), 1.2f);
  glUniform1f(program_.Uniform("far_plane"), frame.far_plane);
  const GLint color_location = program_.Uniform("color");

  vao_.Bind();
  vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(points_.size() * sizeof(glm::vec3)), points_.data(),
               GL_STREAM_DRAW);

  size_t first_point = 0;
  for (const OrbitDrawItem& item : items) {
    if (item.points.size() < 2) {
      continue;
    }
    for (GLuint attribute = 0; attribute < 2; ++attribute) {
      const size_t offset = (first_point + attribute) * sizeof(glm::vec3);
      glVertexAttribPointer(attribute, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), reinterpret_cast<void*>(offset));
    }
    glUniform4f(color_location, item.color.r, item.color.g, item.color.b, item.opacity);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(item.points.size()));
    first_point += item.points.size() + 1;
  }
}
