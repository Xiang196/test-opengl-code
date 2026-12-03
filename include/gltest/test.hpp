#pragma once

#include <gltest/context.hpp>

#include <array>
#include <cmath>
#include <sstream>
#include <string>

namespace gltest::test {

using TestFn = void (*)();

/// Registers a test case. Called by the GLTEST_TEST macro before main().
void add_test(const char* suite, const char* name, TestFn fn);

struct Registrar {
  Registrar(const char* suite, const char* name, TestFn fn) { add_test(suite, name, fn); }
};

/// Creates a shared offscreen context, runs the registered tests and returns a
/// process exit code.
int run_all(int argc, char** argv);

/// The context shared by all tests. Created before the first test runs.
Context& context();
int width();
int height();

namespace detail {

void fail(const std::string& message, const char* file, int line);
[[noreturn]] void fail_abort(const std::string& message, const char* file, int line);
void check(bool condition, const char* expression, const char* file, int line);

template <typename A, typename B>
void check_eq(const A& actual, const B& expected, const char* actual_expression,
              const char* expected_expression, const char* file, int line) {
  if (actual == expected) return;
  std::ostringstream message;
  message << actual_expression << " == " << expected_expression << "\n"
          << "        actual: " << actual << "\n"
          << "      expected: " << expected;
  fail(message.str(), file, line);
}

template <typename A, typename B, typename E>
void check_near(const A& actual, const B& expected, const E& tolerance,
                const char* actual_expression, const char* expected_expression,
                const char* tolerance_expression, const char* file, int line) {
  const double a = static_cast<double>(actual);
  const double e = static_cast<double>(expected);
  const double t = std::fabs(static_cast<double>(tolerance));
  if (std::fabs(a - e) <= t) return;
  std::ostringstream message;
  message << actual_expression << " ~= " << expected_expression << " (+-" << tolerance_expression
          << ")\n"
          << "        actual: " << a << "\n"
          << "      expected: " << e << "\n"
          << "     tolerance: " << t;
  fail(message.str(), file, line);
}

}  // namespace detail

/// Fails the current test when the GL error queue is not empty.
void check_gl_errors(const char* file, int line);

/// Fails the current test when the pixel does not match within `tolerance`
/// (per channel, 0..255). Reads from the currently bound read framebuffer.
void check_pixel(int x, int y, int r, int g, int b, int a, int tolerance, const char* file,
                 int line);

}  // namespace gltest::test

#define GLTEST_TEST(suite, name)                                       \
  static void gltest_test_##suite##_##name();                          \
  static ::gltest::test::Registrar gltest_reg_##suite##_##name(        \
      #suite, #name, &gltest_test_##suite##_##name);                   \
  static void gltest_test_##suite##_##name()

#define GLTEST_CHECK(condition) \
  ::gltest::test::detail::check(static_cast<bool>(condition), #condition, __FILE__, __LINE__)

#define GLTEST_REQUIRE(condition)                                                  \
  do {                                                                             \
    if (!(condition)) {                                                            \
      ::gltest::test::detail::fail_abort("required: " #condition, __FILE__, __LINE__); \
    }                                                                              \
  } while (0)

#define GLTEST_CHECK_EQ(actual, expected)                                              \
  ::gltest::test::detail::check_eq((actual), (expected), #actual, #expected, __FILE__, \
                                   __LINE__)

#define GLTEST_CHECK_NEAR(actual, expected, tolerance)                                     \
  ::gltest::test::detail::check_near((actual), (expected), (tolerance), #actual, #expected, \
                                     #tolerance, __FILE__, __LINE__)

#define GLTEST_CHECK_GL_NO_ERROR() ::gltest::test::check_gl_errors(__FILE__, __LINE__)

#define GLTEST_CHECK_PIXEL(x, y, r, g, b, a, tolerance)                              \
  ::gltest::test::check_pixel((x), (y), (r), (g), (b), (a), (tolerance), __FILE__, \
                              __LINE__)
