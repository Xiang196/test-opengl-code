#include <gltest/app.hpp>
#include <gltest/context.hpp>
#include <gltest/gl.hpp>
#include <gltest/shader.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>

namespace {

using Clock = std::chrono::steady_clock;

struct Vertex {
  float px, py, pz;
  float r, g, b;
};

constexpr Vertex kVertices[] = {
    {0.0f, 0.62f, 0.0f, 1.0f, 0.30f, 0.20f},
    {-0.58f, -0.42f, 0.0f, 0.20f, 0.85f, 0.35f},
    {0.58f, -0.42f, 0.0f, 0.25f, 0.45f, 1.0f},
};

std::filesystem::file_time_type modification_time(const std::string& path) {
  std::error_code error;
  const auto time = std::filesystem::last_write_time(path, error);
  return error ? std::filesystem::file_time_type{} : time;
}

bool reload_program(gltest::Program& program, const std::string& vertex_path,
                    const std::string& fragment_path, bool announce) {
  std::string log;
  if (!program.build_from_files(vertex_path, fragment_path, &log)) {
    std::fprintf(stderr, "shader build failed:\n%s\n", log.c_str());
    return false;
  }
  if (!log.empty()) std::fputs(log.c_str(), stderr);
  if (announce) std::printf("shaders reloaded\n");
  return true;
}

void take_screenshot(gltest::Context& context, const std::string& path) {
  if (context.save_screenshot(path)) {
    std::printf("screenshot written to %s\n", path.c_str());
  } else {
    std::fprintf(stderr, "failed to write screenshot %s\n", path.c_str());
  }
}

}  // namespace

int main(int argc, char** argv) {
  gltest::AppOptions options;
  try {
    options = gltest::parse_app_options(argc, argv);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n\n", error.what());
    gltest::print_app_help(argv[0]);
    return 2;
  }
  if (options.help) {
    gltest::print_app_help(
        argv[0],
        "Rotating RGB triangle from assets/shaders. R reloads the shaders, S saves a screenshot, "
        "Esc quits. Use --headless for offscreen rendering.");
    return 0;
  }

  gltest::ContextOptions context_options;
  context_options.width = options.width;
  context_options.height = options.height;
  context_options.visible = !options.headless;
  context_options.title = options.title.empty() ? "gltest triangle" : options.title;

  std::unique_ptr<gltest::Context> context;
  try {
    context = gltest::Context::create(context_options);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
  }

  if (options.debug_gl && !gltest::install_debug_callback()) {
    std::fprintf(stderr, "KHR_debug is unavailable; continuing without debug messages\n");
  }

  const gltest::ContextInfo& info = context->info();
  std::printf("%s | %s | %s\n", info.backend.c_str(), info.version.c_str(),
              info.renderer.c_str());
  if (!options.headless) {
    std::printf("R: reload shaders | S: screenshot | Esc: quit\n");
  }

  const std::string vertex_path = gltest::asset_path("shaders/triangle.vert");
  const std::string fragment_path = gltest::asset_path("shaders/triangle.frag");

  gltest::Program program;
  if (!reload_program(program, vertex_path, fragment_path, false)) return 1;
  std::filesystem::file_time_type last_modified =
      std::max(modification_time(vertex_path), modification_time(fragment_path));

  GLuint vao = 0;
  GLuint vbo = 0;
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kVertices), kVertices, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                        reinterpret_cast<void*>(offsetof(Vertex, px)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                        reinterpret_cast<void*>(offsetof(Vertex, r)));
  glBindVertexArray(0);

  bool reload_requested = false;
  bool screenshot_requested = false;
  context->set_key_callback([&](gltest::Key key) {
    if (key == gltest::Key::R) {
      reload_requested = true;
    } else if (key == gltest::Key::S) {
      screenshot_requested = true;
    }
  });

  const int max_frames = options.frames > 0 ? options.frames : (options.headless ? 1 : 0);
  const auto start = Clock::now();

  for (int frame = 0;; ++frame) {
    context->poll_events();

    if (!options.headless && (reload_requested || frame % 30 == 0)) {
      const auto current =
          std::max(modification_time(vertex_path), modification_time(fragment_path));
      if (reload_requested || current != last_modified) {
        last_modified = current;
        reload_program(program, vertex_path, fragment_path, true);
      }
      reload_requested = false;
    }

    const float time = options.headless
                           ? static_cast<float>(frame) / 60.0f
                           : std::chrono::duration<float>(Clock::now() - start).count();

    context->bind_default_framebuffer();
    glClearColor(0.055f, 0.06f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    program.use();
    program.set_uniform("u_time", time);
    program.set_uniform("u_resolution", static_cast<float>(context->width()),
                        static_cast<float>(context->height()));
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    gltest::check_gl_error("triangle");

    const bool last_frame =
        (max_frames > 0 && frame + 1 >= max_frames) || context->should_close();
    if (screenshot_requested || (!options.screenshot.empty() && last_frame)) {
      take_screenshot(*context,
                      options.screenshot.empty() ? "triangle.png" : options.screenshot);
      screenshot_requested = false;
    }

    context->swap_buffers();
    if (last_frame) break;

    if (!options.headless) {
      std::this_thread::sleep_until(start + std::chrono::milliseconds(16) * (frame + 1));
    }
  }

  glDeleteBuffers(1, &vbo);
  glDeleteVertexArrays(1, &vao);
  return 0;
}
