#include <gltest/gl.hpp>
#include <gltest/image.hpp>
#include <gltest/test.hpp>

#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace gltest::test {
namespace {

struct TestCase {
  std::string suite;
  std::string name;
  TestFn function;

  std::string label() const { return suite + "." + name; }
};

struct AbortTest {};

struct State {
  int failures = 0;
  Context* context = nullptr;
  int width = 256;
  int height = 256;
};

State& state() {
  static State instance;
  return instance;
}

std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

bool use_color() {
  static const bool enabled = isatty(fileno(stdout)) != 0;
  return enabled;
}

std::string styled(const char* color, const std::string& text) {
  if (!use_color()) return text;
  return std::string(color) + text + "\033[0m";
}

void reset_state() {
  Context& ctx = context();
  ctx.bind_default_framebuffer();

  glBindVertexArray(0);
  glUseProgram(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);

  glDisable(GL_BLEND);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_STENCIL_TEST);
  glDisable(GL_SCISSOR_TEST);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_TRUE);
  glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  gltest::clear_gl_errors();
}

struct RunnerOptions {
  std::string filter;
  int width = 256;
  int height = 256;
  bool list = false;
  bool verbose = false;
  bool help = false;
};

int parse_size(const std::string& text, const char* option) {
  try {
    std::size_t consumed = 0;
    const int value = std::stoi(text, &consumed);
    if (consumed != text.size() || value <= 0) throw std::invalid_argument("invalid");
    return value;
  } catch (const std::exception&) {
    throw std::runtime_error(std::string("invalid value for ") + option + ": " + text);
  }
}

RunnerOptions parse_runner_options(int argc, char** argv) {
  RunnerOptions options;
  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    auto next_value = [&](const char* name) -> std::string {
      if (i + 1 >= argc) {
        throw std::runtime_error(std::string("missing value for ") + name);
      }
      return argv[++i];
    };
    auto inline_value = [&](const char* name, std::string* value) -> bool {
      const std::string prefix = std::string(name) + "=";
      if (argument.rfind(prefix, 0) != 0) return false;
      *value = argument.substr(prefix.size());
      return true;
    };

    std::string value;
    if (argument == "-h" || argument == "--help") {
      options.help = true;
    } else if (argument == "--list") {
      options.list = true;
    } else if (argument == "-v" || argument == "--verbose") {
      options.verbose = true;
    } else if (inline_value("--filter", &value)) {
      options.filter = value;
    } else if (argument == "--filter") {
      options.filter = next_value("--filter");
    } else if (inline_value("--width", &value)) {
      options.width = parse_size(value, "--width");
    } else if (argument == "--width") {
      options.width = parse_size(next_value("--width"), "--width");
    } else if (inline_value("--height", &value)) {
      options.height = parse_size(value, "--height");
    } else if (argument == "--height") {
      options.height = parse_size(next_value("--height"), "--height");
    } else if (!argument.empty() && argument[0] == '-') {
      throw std::runtime_error("unknown option: " + argument);
    } else {
      options.filter = argument;
    }
  }
  return options;
}

void print_usage(const char* program) {
  std::printf(
      "Usage: %s [options] [filter]\n\n"
      "Options:\n"
      "  --list            list tests without running them\n"
      "  --filter TEXT     only run tests whose suite.name contains TEXT\n"
      "  --width N         offscreen width (default 256)\n"
      "  --height N        offscreen height (default 256)\n"
      "  -v, --verbose     enable the KHR_debug callback\n"
      "  -h, --help        show this help\n",
      program);
}

}  // namespace

void add_test(const char* suite, const char* name, TestFn fn) {
  registry().push_back(TestCase{suite, name, fn});
}

Context& context() { return *state().context; }

int width() { return state().width; }

int height() { return state().height; }

namespace detail {

void fail(const std::string& message, const char* file, int line) {
  ++state().failures;
  if (line > 0) {
    std::printf("    %s:%d: check failed\n", file, line);
  } else {
    std::printf("    %s\n", file);
  }
  std::printf("      %s\n", message.c_str());
  std::fflush(stdout);
}

void fail_abort(const std::string& message, const char* file, int line) {
  fail(message, file, line);
  throw AbortTest{};
}

void check(bool condition, const char* expression, const char* file, int line) {
  if (!condition) fail(std::string("expected: ") + expression, file, line);
}

}  // namespace detail

void check_gl_errors(const char* file, int line) {
  std::string error;
  if (gltest::check_gl_error(nullptr, &error)) {
    detail::fail("GL error after check: " + error, file, line);
  }
}

void check_pixel(int x, int y, int r, int g, int b, int a, int tolerance, const char* file,
                 int line) {
  const std::array<std::uint8_t, 4> pixel = read_pixel(x, y);
  const int expected[4] = {r, g, b, a};
  const int actual[4] = {pixel[0], pixel[1], pixel[2], pixel[3]};
  const int limit = tolerance < 0 ? 0 : tolerance;

  for (int channel = 0; channel < 4; ++channel) {
    if (std::abs(actual[channel] - expected[channel]) > limit) {
      std::ostringstream message;
      message << "pixel (" << x << ", " << y << ")\n"
              << "        actual: (" << actual[0] << ", " << actual[1] << ", " << actual[2]
              << ", " << actual[3] << ")\n"
              << "      expected: (" << expected[0] << ", " << expected[1] << ", "
              << expected[2] << ", " << expected[3] << ")\n"
              << "     tolerance: " << limit << " per channel";
      detail::fail(message.str(), file, line);
      return;
    }
  }
}

int run_all(int argc, char** argv) {
  RunnerOptions options;
  try {
    options = parse_runner_options(argc, argv);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n\n", error.what());
    print_usage(argv[0]);
    return 2;
  }

  if (options.help) {
    print_usage(argv[0]);
    return 0;
  }

  const std::vector<TestCase>& all_tests = registry();
  std::vector<TestCase> selected;
  for (const TestCase& test : all_tests) {
    const std::string label = test.label();
    if (options.filter.empty() || label.find(options.filter) != std::string::npos) {
      selected.push_back(test);
    }
  }

  if (options.list) {
    for (const TestCase& test : selected) std::printf("%s\n", test.label().c_str());
    return 0;
  }
  if (selected.empty()) {
    std::printf("no tests matched \"%s\"\n", options.filter.c_str());
    return 1;
  }

  ContextOptions context_options;
  context_options.width = options.width;
  context_options.height = options.height;
  context_options.visible = false;
  context_options.title = "gltest tests";

  std::unique_ptr<Context> ctx;
  try {
    ctx = Context::create(context_options);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }

  state().context = ctx.get();
  state().width = ctx->width();
  state().height = ctx->height();
  if (options.verbose) {
    if (!install_debug_callback()) {
      std::printf("KHR_debug is not available; debug messages are disabled\n");
    }
  }

  const ContextInfo& info = ctx->info();
  std::printf("%s (%s, %s)\n", info.backend.c_str(), info.version.c_str(),
              info.renderer.c_str());
  std::printf("running %zu test(s) at %dx%d\n\n", selected.size(), state().width,
              state().height);

  int failed_tests = 0;
  for (const TestCase& test : selected) {
    reset_state();
    const int failures_before = state().failures;
    std::printf("[ RUN    ] %s\n", test.label().c_str());
    std::fflush(stdout);

    const auto start = std::chrono::steady_clock::now();
    try {
      test.function();
    } catch (const AbortTest&) {
      // REQUIRE already reported the failure.
    } catch (const std::exception& error) {
      detail::fail(std::string("uncaught exception: ") + error.what(), "<harness>", 0);
    } catch (...) {
      detail::fail("uncaught non-standard exception", "<harness>", 0);
    }

    std::string gl_error;
    if (gltest::check_gl_error(nullptr, &gl_error)) {
      detail::fail("GL error at end of test: " + gl_error, "<harness>", 0);
    }

    const double elapsed_ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
            .count();
    const bool failed = state().failures != failures_before;
    if (failed) {
      ++failed_tests;
      std::printf("[ %s ] %s (%.2f ms)\n", styled("\033[31m", "FAILED").c_str(),
                  test.label().c_str(), elapsed_ms);
    } else {
      std::printf("[ %s ] %s (%.2f ms)\n", styled("\033[32m", "OK").c_str(),
                  test.label().c_str(), elapsed_ms);
    }
    std::fflush(stdout);
  }

  const int passed_tests = static_cast<int>(selected.size()) - failed_tests;
  std::printf("\n%d test(s) run: %s, %s\n", static_cast<int>(selected.size()),
              styled("\033[32m", std::to_string(passed_tests) + " passed").c_str(),
              styled(failed_tests == 0 ? "\033[32m" : "\033[31m",
                     std::to_string(failed_tests) + " failed")
                  .c_str());
  return failed_tests == 0 ? 0 : 1;
}

}  // namespace gltest::test

int main(int argc, char** argv) { return gltest::test::run_all(argc, argv); }
