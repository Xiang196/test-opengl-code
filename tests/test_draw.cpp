#include <gltest/fullscreen.hpp>
#include <gltest/image.hpp>
#include <gltest/shader.hpp>
#include <gltest/test.hpp>

namespace {

constexpr const char* kFullscreenVertex = R"(#version 330 core
void main() {
    vec2 position = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr const char* kSolidFragment = R"(#version 330 core
out vec4 frag_color;
void main() {
    frag_color = vec4(0.9, 0.4, 0.1, 1.0);
}
)";

constexpr const char* kTexturedVertex = R"(#version 330 core
layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
    v_uv = a_uv;
    gl_Position = vec4(a_position, 0.0, 1.0);
}
)";

constexpr const char* kTexturedFragment = R"(#version 330 core
uniform sampler2D u_texture;
in vec2 v_uv;
out vec4 frag_color;
void main() {
    frag_color = texture(u_texture, v_uv);
}
)";

constexpr const char* kScreenUvVertex = R"(#version 330 core
out vec2 v_uv;
void main() {
    vec2 position = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    v_uv = position * 0.5;
    gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
)";

}  // namespace

GLTEST_TEST(draw, fullscreen_triangle_fills_the_viewport) {
  gltest::Context& ctx = gltest::test::context();
  gltest::Program program;
  GLTEST_REQUIRE(program.build(kFullscreenVertex, kSolidFragment));

  gltest::FullscreenTriangle triangle;
  ctx.bind_default_framebuffer();
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  program.use();
  triangle.draw();

  GLTEST_CHECK_PIXEL(gltest::test::width() / 2, gltest::test::height() / 2, 230, 102, 26, 255, 2);
  GLTEST_CHECK_PIXEL(1, 1, 230, 102, 26, 255, 2);
  GLTEST_CHECK_GL_NO_ERROR();
}

GLTEST_TEST(draw, textured_quad_samples_texture) {
  gltest::Context& ctx = gltest::test::context();
  gltest::Program program;
  GLTEST_REQUIRE(program.build(kTexturedVertex, kTexturedFragment));

  const float vertices[] = {
      -1.0f, -1.0f, 0.0f, 0.0f,  // position, uv
      1.0f,  -1.0f, 1.0f, 0.0f,
      -1.0f, 1.0f,  0.0f, 1.0f,
      1.0f,  1.0f,  1.0f, 1.0f,
  };
  const unsigned char texels[] = {
      255, 0, 0, 255, 0, 0, 255, 255,  // left column red, right column blue
      255, 0, 0, 255, 0, 0, 255, 255,
  };

  GLuint vao = 0;
  GLuint vbo = 0;
  GLuint texture = 0;
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glGenTextures(1, &texture);

  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<void*>(2 * sizeof(float)));

  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2, 2, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels);

  ctx.bind_default_framebuffer();
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  program.use();
  program.set_uniform("u_texture", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

  const int quarter = gltest::test::width() / 4;
  const int three_quarters = gltest::test::width() * 3 / 4;
  const int middle = gltest::test::height() / 2;
  GLTEST_CHECK_PIXEL(quarter, middle, 255, 0, 0, 255, 2);
  GLTEST_CHECK_PIXEL(three_quarters, middle, 0, 0, 255, 255, 2);
  GLTEST_CHECK_GL_NO_ERROR();

  glDeleteTextures(1, &texture);
  glDeleteBuffers(1, &vbo);
  glDeleteVertexArrays(1, &vao);
}

GLTEST_TEST(draw, renders_into_a_texture) {
  gltest::Context& ctx = gltest::test::context();
  gltest::Program program;
  GLTEST_REQUIRE(program.build(kScreenUvVertex, kTexturedFragment));

  constexpr int kSize = 64;
  GLuint texture = 0;
  GLuint framebuffer = 0;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSize, kSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

  glGenFramebuffers(1, &framebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  GLTEST_CHECK_EQ(static_cast<GLenum>(glCheckFramebufferStatus(GL_FRAMEBUFFER)),
                 static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE));

  glViewport(0, 0, kSize, kSize);
  glClearColor(0.2f, 0.6f, 0.3f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glReadBuffer(GL_COLOR_ATTACHMENT0);

  const gltest::Image image = gltest::read_framebuffer(kSize, kSize);
  GLTEST_REQUIRE(!image.empty());
  GLTEST_CHECK_EQ(image.width, kSize);
  const std::uint8_t* center = image.pixel(kSize / 2, kSize / 2);
  GLTEST_REQUIRE(center != nullptr);
  GLTEST_CHECK_NEAR(center[0], 51, 2);
  GLTEST_CHECK_NEAR(center[1], 153, 2);
  GLTEST_CHECK_NEAR(center[2], 76, 2);
  GLTEST_CHECK_NEAR(center[3], 255, 0);

  ctx.bind_default_framebuffer();
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  gltest::FullscreenTriangle triangle;
  program.use();
  program.set_uniform("u_texture", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);
  triangle.draw();

  GLTEST_CHECK_PIXEL(gltest::test::width() / 2, gltest::test::height() / 2, 51, 153, 76, 255, 2);
  GLTEST_CHECK_GL_NO_ERROR();

  glBindTexture(GL_TEXTURE_2D, 0);
  glDeleteFramebuffers(1, &framebuffer);
  glDeleteTextures(1, &texture);
}
