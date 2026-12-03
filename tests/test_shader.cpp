#include <gltest/shader.hpp>
#include <gltest/test.hpp>

#include <string>

namespace {

constexpr const char* kVertexShader = R"(#version 330 core
layout(location = 0) in vec2 a_position;
void main() {
    gl_Position = vec4(a_position, 0.0, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(#version 330 core
uniform vec4 u_color;
out vec4 frag_color;
void main() {
    frag_color = u_color;
}
)";

}  // namespace

GLTEST_TEST(shader, compiles_and_sets_uniforms) {
  gltest::Program program;
  std::string log;

  GLTEST_REQUIRE(program.build(kVertexShader, kFragmentShader, &log));
  GLTEST_CHECK(program.id() != 0);
  GLTEST_CHECK(glIsProgram(program.id()) == GL_TRUE);
  (void)log;

  program.use();
  program.set_uniform("u_color", 1.0f, 0.0f, 0.0f, 1.0f);
  GLTEST_CHECK(program.uniform_location("u_color") >= 0);
  GLTEST_CHECK_EQ(program.uniform_location("u_missing"), -1);

  // Missing uniforms are a no-op, not an error.
  program.set_uniform("u_missing", 42);
  GLTEST_CHECK_GL_NO_ERROR();
}

GLTEST_TEST(shader, failed_rebuild_keeps_previous_program) {
  gltest::Program program;
  GLTEST_REQUIRE(program.build(kVertexShader, kFragmentShader));
  const GLuint original_id = program.id();

  std::string log;
  const bool rebuilt = program.build(
      "#version 330 core\nvoid main() { this is not valid GLSL; }\n", kFragmentShader, &log);

  GLTEST_CHECK(!rebuilt);
  GLTEST_CHECK_EQ(program.id(), original_id);
  GLTEST_CHECK(!log.empty());
  GLTEST_CHECK(glIsProgram(program.id()) == GL_TRUE);
  GLTEST_CHECK_GL_NO_ERROR();
}

GLTEST_TEST(shader, missing_files_report_an_error) {
  gltest::Program program;
  std::string log;
  GLTEST_CHECK(
      !program.build_from_files("/definitely/missing.vert", "/definitely/missing.frag", &log));
  GLTEST_CHECK(!log.empty());
  GLTEST_CHECK_GL_NO_ERROR();
}
