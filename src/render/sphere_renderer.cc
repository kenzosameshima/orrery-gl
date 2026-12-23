#include "render/sphere_renderer.h"

#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>

#include "render/mesh.h"
#include "render/render_config.h"

SphereRenderer::SphereRenderer() {
  vertices_ = GenerateUnitSphereMesh(render_config::kSphereStacks,
                                     render_config::kSphereSectors);
  vertex_float_count_ = vertices_.size();
  vao_.Bind();

  vertex_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(vertex_float_count_ * sizeof(float)),
               vertices_.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
  glEnableVertexAttribArray(0);

  // Instance attribute format/divisor state lives on the VAO and never
  // changes frame to frame -- only the buffer contents do. Configure it
  // once here instead of re-issuing these calls on every draw.
  instance_vbo_.Bind();
  for (int i = 0; i < 4; ++i) {
    const GLuint attrib_index = static_cast<GLuint>(2 + i);
    glEnableVertexAttribArray(attrib_index);
    glVertexAttribPointer(
        attrib_index, 4, GL_FLOAT, GL_FALSE, sizeof(glm::mat4),
        reinterpret_cast<void*>(static_cast<size_t>(i) * sizeof(glm::vec4)));
    glVertexAttribDivisor(attrib_index, 1);
  }

  instance_color_vbo_.Bind();
  glEnableVertexAttribArray(6);
  glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), nullptr);
  glVertexAttribDivisor(6, 1);

  instance_glow_vbo_.Bind();
  glEnableVertexAttribArray(7);
  glVertexAttribPointer(7, 1, GL_FLOAT, GL_FALSE, sizeof(float), nullptr);
  glVertexAttribDivisor(7, 1);

  vao_.Unbind();
}

void SphereRenderer::DrawBodiesInstanced(
    const RenderContext& render_context,
    const std::vector<Body>& bodies,
    const std::vector<BodyVisualState>& body_visuals,
    const glm::dvec3& camera_position_m,
    const RenderTransform& render_transform) {
  if (bodies.empty()) {
    return;
  }

  instance_models_.clear();
  instance_colors_.clear();
  instance_glows_.clear();
  instance_models_.reserve(bodies.size());
  instance_colors_.reserve(bodies.size());
  instance_glows_.reserve(bodies.size());

  for (size_t body_index = 0; body_index < bodies.size(); ++body_index) {
    const Body& body = bodies[body_index];
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(
        model,
        render_transform.PositionRelativeToCamera(body.position,
                                                  camera_position_m));
    model = glm::scale(model,
                       glm::vec3(render_transform.ApparentRadius(
                           body.physical_radius_m,
                           glm::length(body.position - camera_position_m))));

    instance_models_.push_back(model);
    if (body_index < body_visuals.size()) {
      instance_colors_.push_back(body_visuals[body_index].color);
      instance_glows_.push_back(body_visuals[body_index].glow ? 1.0f : 0.0f);
    } else {
      instance_colors_.push_back(glm::vec4(1.0f, 0.0f, 0.0f, 1.0f));
      instance_glows_.push_back(0.0f);
    }
  }

  glUniform1i(render_context.use_instancing_loc, 1);

  vao_.Bind();

  instance_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(instance_models_.size() *
                                       sizeof(glm::mat4)),
               instance_models_.data(), GL_DYNAMIC_DRAW);

  instance_color_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(instance_colors_.size() *
                                       sizeof(glm::vec4)),
               instance_colors_.data(), GL_DYNAMIC_DRAW);

  instance_glow_vbo_.Bind();
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(instance_glows_.size() *
                                       sizeof(float)),
               instance_glows_.data(), GL_DYNAMIC_DRAW);

  glDrawArraysInstanced(GL_TRIANGLES, 0,
                        static_cast<GLsizei>(vertex_float_count_ / 3),
                        static_cast<GLsizei>(bodies.size()));

  glUniform1i(render_context.use_instancing_loc, 0);
}
