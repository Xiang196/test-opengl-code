#pragma once

#include <gltest/gl.hpp>

namespace gltest {

/// A VAO that draws a screen-covering triangle with gl_VertexID, no VBO needed.
class FullscreenTriangle {
 public:
  FullscreenTriangle();
  ~FullscreenTriangle();

  FullscreenTriangle(FullscreenTriangle&& other) noexcept;
  FullscreenTriangle& operator=(FullscreenTriangle&& other) noexcept;

  FullscreenTriangle(const FullscreenTriangle&) = delete;
  FullscreenTriangle& operator=(const FullscreenTriangle&) = delete;

  void draw() const;
  GLuint vao() const { return vao_; }

 private:
  GLuint vao_ = 0;
};

}  // namespace gltest
