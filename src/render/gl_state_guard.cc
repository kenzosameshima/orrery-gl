#include "render/gl_state_guard.h"

namespace {

void SetEnabled(GLenum capability, GLboolean enabled) {
  if (enabled == GL_TRUE) {
    glEnable(capability);
  } else {
    glDisable(capability);
  }
}

}  // namespace

GlStateGuard::GlStateGuard()
    : blend_(glIsEnabled(GL_BLEND)), depth_test_(glIsEnabled(GL_DEPTH_TEST)), cull_face_(glIsEnabled(GL_CULL_FACE)) {
  glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask_);
  glGetBooleanv(GL_COLOR_WRITEMASK, color_mask_.data());
  glGetIntegerv(GL_BLEND_SRC_RGB, &blend_source_rgb_);
  glGetIntegerv(GL_BLEND_DST_RGB, &blend_destination_rgb_);
  glGetIntegerv(GL_BLEND_SRC_ALPHA, &blend_source_alpha_);
  glGetIntegerv(GL_BLEND_DST_ALPHA, &blend_destination_alpha_);
  glGetIntegerv(GL_BLEND_EQUATION_RGB, &blend_equation_rgb_);
  glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &blend_equation_alpha_);
  glGetIntegerv(GL_DEPTH_FUNC, &depth_function_);
  glGetIntegerv(GL_CULL_FACE_MODE, &cull_mode_);
  glGetIntegerv(GL_FRONT_FACE, &front_face_);
  glGetIntegerv(GL_CURRENT_PROGRAM, &program_);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertex_array_);
  glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &array_buffer_);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &active_texture_);
  for (GLuint unit = 0; unit < kTextureUnits; ++unit) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &textures_[unit]);
  }
}

GlStateGuard::~GlStateGuard() {
  for (GLuint unit = 0; unit < kTextureUnits; ++unit) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textures_[unit]));
  }
  glActiveTexture(static_cast<GLenum>(active_texture_));
  glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(array_buffer_));
  glBindVertexArray(static_cast<GLuint>(vertex_array_));
  glUseProgram(static_cast<GLuint>(program_));
  glFrontFace(static_cast<GLenum>(front_face_));
  glCullFace(static_cast<GLenum>(cull_mode_));
  glDepthFunc(static_cast<GLenum>(depth_function_));
  glBlendEquationSeparate(static_cast<GLenum>(blend_equation_rgb_), static_cast<GLenum>(blend_equation_alpha_));
  glBlendFuncSeparate(static_cast<GLenum>(blend_source_rgb_), static_cast<GLenum>(blend_destination_rgb_),
                      static_cast<GLenum>(blend_source_alpha_), static_cast<GLenum>(blend_destination_alpha_));
  glColorMask(color_mask_[0], color_mask_[1], color_mask_[2], color_mask_[3]);
  glDepthMask(depth_mask_);
  SetEnabled(GL_CULL_FACE, cull_face_);
  SetEnabled(GL_DEPTH_TEST, depth_test_);
  SetEnabled(GL_BLEND, blend_);
}
