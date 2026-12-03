#include <gltest/app.hpp>
#include <gltest/image.hpp>
#include <gltest/shader.hpp>
#include <gltest/test.hpp>

#include <filesystem>
#include <string>

GLTEST_TEST(assets, triangle_shaders_load_from_disk) {
  gltest::Program program;
  std::string log;
  GLTEST_REQUIRE(program.build_from_files(gltest::asset_path("shaders/triangle.vert"),
                                          gltest::asset_path("shaders/triangle.frag"), &log));
  GLTEST_CHECK(program.id() != 0);
  GLTEST_CHECK_GL_NO_ERROR();
}

GLTEST_TEST(image, capture_has_expected_size_and_color) {
  gltest::Context& ctx = gltest::test::context();
  ctx.bind_default_framebuffer();
  glClearColor(0.1f, 0.2f, 0.3f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  const gltest::Image image = gltest::read_framebuffer(ctx.width(), ctx.height());
  GLTEST_REQUIRE(!image.empty());
  GLTEST_CHECK_EQ(image.width, ctx.width());
  GLTEST_CHECK_EQ(image.height, ctx.height());

  const std::uint8_t* center = image.pixel(ctx.width() / 2, ctx.height() / 2);
  GLTEST_REQUIRE(center != nullptr);
  GLTEST_CHECK_NEAR(center[0], 26, 2);
  GLTEST_CHECK_NEAR(center[1], 51, 2);
  GLTEST_CHECK_NEAR(center[2], 77, 2);
  GLTEST_CHECK_NEAR(center[3], 255, 0);

  const std::filesystem::path output =
      std::filesystem::temp_directory_path() / "gltest_capture_test.png";
  GLTEST_REQUIRE(gltest::save_png(image, output.string()));
  std::error_code error;
  GLTEST_CHECK(std::filesystem::exists(output, error));
  GLTEST_CHECK_GL_NO_ERROR();
  std::filesystem::remove(output, error);
}

GLTEST_TEST(image, capture_is_top_down) {
  gltest::Context& ctx = gltest::test::context();
  ctx.bind_default_framebuffer();
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  glEnable(GL_SCISSOR_TEST);
  glScissor(0, 0, ctx.width(), 8);
  glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glDisable(GL_SCISSOR_TEST);

  const gltest::Image image = gltest::read_framebuffer(ctx.width(), ctx.height());
  GLTEST_REQUIRE(!image.empty());
  const std::uint8_t* top = image.pixel(0, 0);
  const std::uint8_t* bottom = image.pixel(0, image.height - 1);
  GLTEST_REQUIRE(top != nullptr);
  GLTEST_REQUIRE(bottom != nullptr);
  GLTEST_CHECK_NEAR(top[0], 0, 1);
  GLTEST_CHECK_NEAR(bottom[0], 255, 2);
  GLTEST_CHECK_GL_NO_ERROR();
}
