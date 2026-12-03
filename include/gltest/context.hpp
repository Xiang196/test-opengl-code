#pragma once

#include <gltest/gl.hpp>

#include <functional>
#include <memory>
#include <string>

namespace gltest {

namespace detail {
class Backend;
}

/// Keys currently forwarded by the GLX window backend.
enum class Key {
  Escape,
  Space,
  R,
  S,
};

struct ContextOptions {
  int width = 960;
  int height = 540;
  int gl_major = 3;
  int gl_minor = 3;
  bool visible = true;
  std::string title = "gltest";
};

struct ContextInfo {
  std::string backend;  // "GLX" (window) or "EGL" (offscreen)
  std::string vendor;
  std::string renderer;
  std::string version;
  std::string glsl_version;
};

/// Owns an OpenGL 3.3+ core context and loads the GL entry points for it.
///
/// Visible contexts use GLX/X11; offscreen contexts use EGL (pbuffer or
/// surfaceless + FBO) and work without any display server.
class Context {
 public:
  /// Creates a window context when `options.visible` is true, otherwise an
  /// offscreen context.
  static std::unique_ptr<Context> create(const ContextOptions& options = {});

  static std::unique_ptr<Context> create_window(const ContextOptions& options = {});
  static std::unique_ptr<Context> create_offscreen(const ContextOptions& options = {});

  ~Context();

  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;
  Context(Context&&) = delete;
  Context& operator=(Context&&) = delete;

  void make_current();
  void swap_buffers();
  void poll_events();

  void set_key_callback(std::function<void(Key)> callback);

  bool should_close() const;
  void request_close();
  void set_title(const std::string& title);

  int width() const;
  int height() const;
  bool is_offscreen() const;

  /// Framebuffer tests/examples should render and read from. This is 0 for a
  /// window/pbuffer and a private FBO when EGL is surfaceless.
  GLuint default_framebuffer() const;

  /// Binds `default_framebuffer()`, selects the readable buffer and resets the
  /// viewport to the current window/framebuffer size.
  void bind_default_framebuffer();

  /// Captures the default framebuffer and writes it as a PNG. Requires the
  /// context to be current (it is made current automatically).
  bool save_screenshot(const std::string& path);

  const ContextInfo& info() const;

 private:
  explicit Context(std::unique_ptr<detail::Backend> backend);

  std::unique_ptr<detail::Backend> backend_;
};

}  // namespace gltest
