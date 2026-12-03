#include <gltest/fullscreen.hpp>

#include <utility>

namespace gltest {

FullscreenTriangle::FullscreenTriangle() { glGenVertexArrays(1, &vao_); }

FullscreenTriangle::~FullscreenTriangle() {
  if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
}

FullscreenTriangle::FullscreenTriangle(FullscreenTriangle&& other) noexcept : vao_(other.vao_) {
  other.vao_ = 0;
}

FullscreenTriangle& FullscreenTriangle::operator=(FullscreenTriangle&& other) noexcept {
  if (this != &other) {
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
    vao_ = other.vao_;
    other.vao_ = 0;
  }
  return *this;
}

void FullscreenTriangle::draw() const {
  glBindVertexArray(vao_);
  glDrawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace gltest
