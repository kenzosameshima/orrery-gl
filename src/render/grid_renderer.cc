#include "render/grid_renderer.h"

#include <GL/glew.h>
#include <glm/gtc/type_ptr.hpp>

#include "render/mesh.h"
#include "render/render_config.h"

GridRenderer::GridRenderer() {
  vao_.Bind();
  vbo_.Bind();
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
  glEnableVertexAttribArray(0);
  vao_.Unbind();
  needs_update_ = true;
}

void GridRenderer::Update(const std::vector<Body>& bodies,
                          const glm::dvec3& camera_position_m,
                          const RenderTransform& render_transform) {
  bool should_update = needs_update_;
  if (!should_update && bodies.size() == last_body_positions_.size()) {
    for (size_t i = 0; i < bodies.size(); ++i) {
      const glm::dvec3 delta = bodies[i].position - last_body_positions_[i];
      if (glm::dot(delta, delta) >
          render_config::kGridUpdateThresholdMeters *
              render_config::kGridUpdateThresholdMeters) {
        should_update = true;
        break;
      }
    }
  } else {
    should_update = true;
  }
  if (!should_update) {
    const glm::dvec3 camera_delta = camera_position_m - last_camera_position_m_;
    should_update =
        glm::dot(camera_delta, camera_delta) >
        render_config::kGridUpdateThresholdMeters *
            render_config::kGridUpdateThresholdMeters;
  }

  if (should_update) {
    vertices_ = CreateGridVertices(10000.0f, 50, bodies, camera_position_m,
                                   render_transform);
    vbo_.Bind();
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices_.size() * sizeof(float)),
                 vertices_.data(), GL_DYNAMIC_DRAW);

    last_body_positions_.clear();
    last_body_positions_.reserve(bodies.size());
    for (const Body& body : bodies) {
      last_body_positions_.push_back(body.position);
    }
    last_camera_position_m_ = camera_position_m;
    needs_update_ = false;
  }
}

void GridRenderer::Draw(const RenderContext& render_context) const {
  const glm::mat4 model = glm::mat4(1.0f);
  glUniformMatrix4fv(render_context.model_loc, 1, GL_FALSE,
                     glm::value_ptr(model));

  glVertexAttrib4f(1, 1.0f, 1.0f, 1.0f, 0.25f);

  vao_.Bind();
  glPointSize(5.0f);
  glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(vertices_.size() / 3));
  vao_.Unbind();
}
