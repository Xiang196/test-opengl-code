#include <gltest/test.hpp>

#include <string>

GLTEST_TEST(context, reports_backend_and_gl_info) {
  const gltest::Context& ctx = gltest::test::context();
  GLTEST_CHECK_EQ(ctx.info().backend, "EGL");
  GLTEST_CHECK(!ctx.info().renderer.empty());
  GLTEST_CHECK(!ctx.info().version.empty());
  GLTEST_CHECK_EQ(ctx.width(), gltest::test::width());
  GLTEST_CHECK_EQ(ctx.height(), gltest::test::height());
}

GLTEST_TEST(context, provides_core_profile) {
  GLint major = 0;
  GLint minor = 0;
  glGetIntegerv(GL_MAJOR_VERSION, &major);
  glGetIntegerv(GL_MINOR_VERSION, &minor);
  GLTEST_CHECK(major > 3 || (major == 3 && minor >= 3));

  GLint profile = 0;
  glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
  GLTEST_CHECK((profile & GL_CONTEXT_CORE_PROFILE_BIT) != 0);
  GLTEST_CHECK_GL_NO_ERROR();
}

GLTEST_TEST(context, clear_color_readback) {
  gltest::Context& ctx = gltest::test::context();
  ctx.bind_default_framebuffer();
  glClearColor(0.25f, 0.5f, 0.75f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  GLTEST_CHECK_PIXEL(gltest::test::width() / 2, gltest::test::height() / 2, 64, 128, 191, 255,
                     2);
  GLTEST_CHECK_PIXEL(1, 1, 64, 128, 191, 255, 2);
  GLTEST_CHECK_GL_NO_ERROR();
}
