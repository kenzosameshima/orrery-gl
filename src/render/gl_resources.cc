#include "render/gl_resources.h"

#include <utility>

VAO::VAO() {
  glGenVertexArrays(1, &id_);
}

VAO::VAO(VAO&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

VAO& VAO::operator=(VAO&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteVertexArrays(1, &id_);
    }
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

VAO::~VAO() {
  if (id_ != 0) {
    glDeleteVertexArrays(1, &id_);
  }
}

void VAO::Bind() const {
  glBindVertexArray(id_);
}

void VAO::Unbind() const {
  glBindVertexArray(0);
}

VBO::VBO() {
  glGenBuffers(1, &id_);
}

VBO::VBO(VBO&& other) noexcept : id_(std::exchange(other.id_, 0)) {}

VBO& VBO::operator=(VBO&& other) noexcept {
  if (this != &other) {
    if (id_ != 0) {
      glDeleteBuffers(1, &id_);
    }
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

VBO::~VBO() {
  if (id_ != 0) {
    glDeleteBuffers(1, &id_);
  }
}

void VBO::Bind() const {
  glBindBuffer(GL_ARRAY_BUFFER, id_);
}

void VBO::Unbind() const {
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}
