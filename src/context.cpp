#include <gltest/context.hpp>

#include <gltest/image.hpp>

// GLAD must come before the GLX headers: it deliberately replaces GL/gl.h.
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <GL/glx.h>

#include <dlfcn.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace gltest {
namespace detail {
namespace {

ContextInfo query_context_info(const char* backend) {
  auto gl_string = [](GLenum name) -> std::string {
    const auto* value = glGetString(name);
    return value ? std::string(reinterpret_cast<const char*>(value)) : std::string("unknown");
  };

  ContextInfo info;
  info.backend = backend;
  info.vendor = gl_string(GL_VENDOR);
  info.renderer = gl_string(GL_RENDERER);
  info.version = gl_string(GL_VERSION);
  info.glsl_version = gl_string(GL_SHADING_LANGUAGE_VERSION);
  return info;
}

void check_gl_version(int required_major, int required_minor, const char* backend) {
  GLint major = 0;
  GLint minor = 0;
  glGetIntegerv(GL_MAJOR_VERSION, &major);
  glGetIntegerv(GL_MINOR_VERSION, &minor);
  if (major < required_major || (major == required_major && minor < required_minor)) {
    throw std::runtime_error(std::string(backend) + " provided OpenGL " + std::to_string(major) +
                             "." + std::to_string(minor) + " but OpenGL " +
                             std::to_string(required_major) + "." +
                             std::to_string(required_minor) + " is required");
  }
}

void validate_options(const ContextOptions& options) {
  if (options.width <= 0 || options.height <= 0) {
    throw std::runtime_error("context width and height must be positive");
  }
  if (options.gl_major < 3 || (options.gl_major == 3 && options.gl_minor < 3)) {
    throw std::runtime_error("gltest requires an OpenGL 3.3 context or newer");
  }
}

std::optional<Key> translate_key(KeySym symbol) {
  switch (symbol) {
    case XK_Escape:
      return Key::Escape;
    case XK_space:
      return Key::Space;
    case XK_r:
    case XK_R:
      return Key::R;
    case XK_s:
    case XK_S:
      return Key::S;
    default:
      return std::nullopt;
  }
}

}  // namespace

class Backend {
 public:
  virtual ~Backend() = default;

  virtual void make_current() = 0;
  virtual void swap_buffers() = 0;
  virtual void poll_events() = 0;
  virtual void set_title(const std::string& title) = 0;

  virtual int width() const = 0;
  virtual int height() const = 0;
  virtual bool is_offscreen() const = 0;

  virtual GLuint default_framebuffer() const = 0;
  virtual void bind_default_framebuffer() = 0;

  virtual bool should_close() const = 0;
  virtual void request_close() = 0;
  virtual void set_key_callback(std::function<void(Key)> callback) = 0;

  virtual const ContextInfo& info() const = 0;
};

// ---------------------------------------------------------------------------
// GLX / X11 window backend
// ---------------------------------------------------------------------------

class GlxBackend final : public Backend {
 public:
  explicit GlxBackend(const ContextOptions& options);
  ~GlxBackend() override;

  void make_current() override;
  void swap_buffers() override;
  void poll_events() override;
  void set_title(const std::string& title) override;

  int width() const override { return width_; }
  int height() const override { return height_; }
  bool is_offscreen() const override { return false; }

  GLuint default_framebuffer() const override { return 0; }
  void bind_default_framebuffer() override;

  bool should_close() const override { return close_requested_; }
  void request_close() override { close_requested_ = true; }
  void set_key_callback(std::function<void(Key)> callback) override {
    key_callback_ = std::move(callback);
  }

  const ContextInfo& info() const override { return info_; }

 private:
  void initialize(const ContextOptions& options);
  void destroy();
  void handle_event(const XEvent& event);

  Display* display_ = nullptr;
  Window window_ = 0;
  Colormap colormap_ = 0;
  Atom wm_delete_ = 0;
  GLXContext context_ = nullptr;
  GLXFBConfig* fb_configs_ = nullptr;
  int fb_config_count_ = 0;
  GLXFBConfig fb_config_ = nullptr;

  int width_ = 0;
  int height_ = 0;
  GLint read_buffer_ = GL_BACK;
  std::string title_;

  std::function<void(Key)> key_callback_;
  bool close_requested_ = false;
  ContextInfo info_;
};

GlxBackend::GlxBackend(const ContextOptions& options)
    : width_(options.width), height_(options.height), title_(options.title) {
  try {
    initialize(options);
  } catch (...) {
    destroy();
    throw;
  }
}

GlxBackend::~GlxBackend() { destroy(); }

void GlxBackend::initialize(const ContextOptions& options) {
  validate_options(options);

  display_ = XOpenDisplay(nullptr);
  if (display_ == nullptr) {
    throw std::runtime_error(
        "cannot open X display (is DISPLAY set? use --headless for offscreen rendering)");
  }

  int glx_major = 0;
  int glx_minor = 0;
  if (!glXQueryVersion(display_, &glx_major, &glx_minor) ||
      (glx_major == 1 && glx_minor < 3)) {
    throw std::runtime_error("GLX 1.3 or newer is required");
  }

  const char* extensions = glXQueryExtensionsString(display_, DefaultScreen(display_));
  if (extensions == nullptr || std::strstr(extensions, "GLX_ARB_create_context") == nullptr ||
      std::strstr(extensions, "GLX_ARB_create_context_profile") == nullptr) {
    throw std::runtime_error(
        "GLX_ARB_create_context(_profile) is not supported by this X server");
  }

  static const int fb_attributes[] = {GLX_X_RENDERABLE,
                                      True,
                                      GLX_DRAWABLE_TYPE,
                                      GLX_WINDOW_BIT,
                                      GLX_RENDER_TYPE,
                                      GLX_RGBA_BIT,
                                      GLX_X_VISUAL_TYPE,
                                      GLX_TRUE_COLOR,
                                      GLX_RED_SIZE,
                                      8,
                                      GLX_GREEN_SIZE,
                                      8,
                                      GLX_BLUE_SIZE,
                                      8,
                                      GLX_ALPHA_SIZE,
                                      8,
                                      GLX_DEPTH_SIZE,
                                      24,
                                      GLX_DOUBLEBUFFER,
                                      True,
                                      None};

  fb_configs_ =
      glXChooseFBConfig(display_, DefaultScreen(display_), fb_attributes, &fb_config_count_);
  if (fb_configs_ == nullptr || fb_config_count_ == 0) {
    throw std::runtime_error("no suitable GLX framebuffer configuration found");
  }

  XVisualInfo* visual = nullptr;
  for (int i = 0; i < fb_config_count_; ++i) {
    visual = glXGetVisualFromFBConfig(display_, fb_configs_[i]);
    if (visual != nullptr) {
      fb_config_ = fb_configs_[i];
      break;
    }
  }
  if (visual == nullptr) {
    throw std::runtime_error("no GLX framebuffer configuration has a usable X visual");
  }

  colormap_ = XCreateColormap(display_, RootWindow(display_, visual->screen), visual->visual,
                              AllocNone);
  if (colormap_ == 0) {
    XFree(visual);
    throw std::runtime_error("XCreateColormap failed");
  }

  XSetWindowAttributes window_attributes{};
  window_attributes.colormap = colormap_;
  window_attributes.event_mask = ExposureMask | StructureNotifyMask | KeyPressMask;
  window_ = XCreateWindow(display_, RootWindow(display_, visual->screen), 0, 0, width_, height_,
                          0, visual->depth, InputOutput, visual->visual,
                          CWColormap | CWEventMask, &window_attributes);
  XFree(visual);
  if (window_ == 0) {
    throw std::runtime_error("XCreateWindow failed");
  }

  XStoreName(display_, window_, title_.c_str());
  wm_delete_ = XInternAtom(display_, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(display_, window_, &wm_delete_, 1);
  XMapWindow(display_, window_);

  const auto create_context = reinterpret_cast<PFNGLXCREATECONTEXTATTRIBSARBPROC>(
      glXGetProcAddressARB(reinterpret_cast<const GLubyte*>("glXCreateContextAttribsARB")));
  if (create_context == nullptr) {
    throw std::runtime_error("glXCreateContextAttribsARB is unavailable");
  }

  const int context_attributes[] = {GLX_CONTEXT_MAJOR_VERSION_ARB,
                                    options.gl_major,
                                    GLX_CONTEXT_MINOR_VERSION_ARB,
                                    options.gl_minor,
                                    GLX_CONTEXT_PROFILE_MASK_ARB,
                                    GLX_CONTEXT_CORE_PROFILE_BIT_ARB,
                                    None};
  context_ = create_context(display_, fb_config_, nullptr, True, context_attributes);
  if (context_ == nullptr) {
    throw std::runtime_error("glXCreateContextAttribsARB failed (is a core profile available?)");
  }

  if (!glXMakeCurrent(display_, window_, context_)) {
    throw std::runtime_error("glXMakeCurrent failed");
  }

  if (gladLoadGL(reinterpret_cast<GLADloadfunc>(glXGetProcAddressARB)) == 0) {
    throw std::runtime_error("failed to load OpenGL entry points through GLX");
  }
  check_gl_version(options.gl_major, options.gl_minor, "GLX");

  GLint double_buffered = 0;
  glGetIntegerv(GL_DOUBLEBUFFER, &double_buffered);
  read_buffer_ = double_buffered ? GL_BACK : GL_FRONT;

  info_ = query_context_info("GLX");
  glViewport(0, 0, width_, height_);
  XFlush(display_);
}

void GlxBackend::destroy() {
  if (display_ == nullptr) return;

  if (context_ != nullptr) {
    glXMakeCurrent(display_, None, nullptr);
    glXDestroyContext(display_, context_);
    context_ = nullptr;
  }
  if (window_ != 0) {
    XDestroyWindow(display_, window_);
    window_ = 0;
  }
  if (colormap_ != 0) {
    XFreeColormap(display_, colormap_);
    colormap_ = 0;
  }
  if (fb_configs_ != nullptr) {
    XFree(fb_configs_);
    fb_configs_ = nullptr;
  }
  XCloseDisplay(display_);
  display_ = nullptr;
}

void GlxBackend::make_current() {
  if (!glXMakeCurrent(display_, window_, context_)) {
    throw std::runtime_error("glXMakeCurrent failed");
  }
}

void GlxBackend::swap_buffers() { glXSwapBuffers(display_, window_); }

void GlxBackend::poll_events() {
  while (XPending(display_) > 0) {
    XEvent event;
    XNextEvent(display_, &event);
    handle_event(event);
  }
}

void GlxBackend::handle_event(const XEvent& event) {
  switch (event.type) {
    case ClientMessage:
      if (static_cast<Atom>(event.xclient.data.l[0]) == wm_delete_) {
        close_requested_ = true;
      }
      break;
    case ConfigureNotify:
      width_ = event.xconfigure.width;
      height_ = event.xconfigure.height;
      break;
    case KeyPress: {
      XKeyEvent key_event = event.xkey;
      const KeySym symbol = XLookupKeysym(&key_event, 0);
      if (symbol == XK_Escape) close_requested_ = true;
      const std::optional<Key> key = translate_key(symbol);
      if (key && key_callback_) key_callback_(*key);
      break;
    }
    default:
      break;
  }
}

void GlxBackend::set_title(const std::string& title) {
  title_ = title;
  XStoreName(display_, window_, title_.c_str());
  XFlush(display_);
}

void GlxBackend::bind_default_framebuffer() {
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glReadBuffer(read_buffer_);
  glViewport(0, 0, width_, height_);
}

// ---------------------------------------------------------------------------
// EGL offscreen backend
// ---------------------------------------------------------------------------

namespace {

// Minimal EGL 1.5 bindings. EGL is loaded with dlopen so that no EGL
// development package is needed to build this workspace.
using EGLBoolean = unsigned int;
using EGLenum = unsigned int;
using EGLint = int;
using EGLAttrib = std::intptr_t;
using EGLDisplay = void*;
using EGLConfig = void*;
using EGLSurface = void*;
using EGLContext = void*;
using EGLProc = void (*)(void);

constexpr EGLDisplay EGL_NO_DISPLAY = nullptr;
constexpr EGLSurface EGL_NO_SURFACE = nullptr;
constexpr EGLContext EGL_NO_CONTEXT = nullptr;

constexpr EGLint EGL_RED_SIZE = 0x3024;
constexpr EGLint EGL_GREEN_SIZE = 0x3023;
constexpr EGLint EGL_BLUE_SIZE = 0x3022;
constexpr EGLint EGL_ALPHA_SIZE = 0x3021;
constexpr EGLint EGL_DEPTH_SIZE = 0x3025;
constexpr EGLint EGL_SURFACE_TYPE = 0x3033;
constexpr EGLint EGL_NONE = 0x3038;
constexpr EGLint EGL_RENDERABLE_TYPE = 0x3040;
constexpr EGLint EGL_HEIGHT = 0x3056;
constexpr EGLint EGL_WIDTH = 0x3057;
constexpr EGLint EGL_OPENGL_API = 0x30A2;
constexpr EGLint EGL_CONTEXT_MAJOR_VERSION = 0x3098;
constexpr EGLint EGL_CONTEXT_MINOR_VERSION = 0x30FB;
constexpr EGLint EGL_CONTEXT_OPENGL_PROFILE_MASK = 0x30FD;

constexpr EGLint EGL_WINDOW_BIT = 0x0001;
constexpr EGLint EGL_PBUFFER_BIT = 0x0004;
constexpr EGLint EGL_OPENGL_BIT = 0x0008;
constexpr EGLint EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT = 0x0001;
constexpr EGLenum EGL_PLATFORM_SURFACELESS_MESA = 0x31DD;

using PFN_eglGetProcAddress = EGLProc (*)(const char*);
using PFN_eglGetPlatformDisplay = EGLDisplay (*)(EGLenum, void*, const EGLAttrib*);
using PFN_eglGetPlatformDisplayEXT = EGLDisplay (*)(EGLenum, void*, const EGLint*);
using PFN_eglGetDisplay = EGLDisplay (*)(void*);
using PFN_eglInitialize = EGLBoolean (*)(EGLDisplay, EGLint*, EGLint*);
using PFN_eglTerminate = EGLBoolean (*)(EGLDisplay);
using PFN_eglChooseConfig = EGLBoolean (*)(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*);
using PFN_eglGetConfigs = EGLBoolean (*)(EGLDisplay, EGLConfig*, EGLint, EGLint*);
using PFN_eglGetConfigAttrib = EGLBoolean (*)(EGLDisplay, EGLConfig, EGLint, EGLint*);
using PFN_eglBindAPI = EGLBoolean (*)(EGLenum);
using PFN_eglCreateContext = EGLContext (*)(EGLDisplay, EGLConfig, EGLContext, const EGLint*);
using PFN_eglDestroyContext = EGLBoolean (*)(EGLDisplay, EGLContext);
using PFN_eglCreatePbufferSurface = EGLSurface (*)(EGLDisplay, EGLConfig, const EGLint*);
using PFN_eglDestroySurface = EGLBoolean (*)(EGLDisplay, EGLSurface);
using PFN_eglMakeCurrent = EGLBoolean (*)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
using PFN_eglReleaseThread = EGLBoolean (*)(void);
using PFN_eglGetError = EGLint (*)(void);

template <typename Function>
bool load_egl_symbol(void* library, const char* name, Function* target, std::string* error) {
  *target = reinterpret_cast<Function>(dlsym(library, name));
  if (*target == nullptr) {
    *error = std::string("EGL: missing symbol ") + name;
    return false;
  }
  return true;
}

struct EglApi {
  void* library = nullptr;
  PFN_eglGetProcAddress get_proc_address = nullptr;
  PFN_eglGetPlatformDisplay get_platform_display = nullptr;
  PFN_eglGetPlatformDisplayEXT get_platform_display_ext = nullptr;
  PFN_eglGetDisplay get_display = nullptr;
  PFN_eglInitialize initialize = nullptr;
  PFN_eglTerminate terminate = nullptr;
  PFN_eglChooseConfig choose_config = nullptr;
  PFN_eglGetConfigs get_configs = nullptr;
  PFN_eglGetConfigAttrib get_config_attrib = nullptr;
  PFN_eglBindAPI bind_api = nullptr;
  PFN_eglCreateContext create_context = nullptr;
  PFN_eglDestroyContext destroy_context = nullptr;
  PFN_eglCreatePbufferSurface create_pbuffer_surface = nullptr;
  PFN_eglDestroySurface destroy_surface = nullptr;
  PFN_eglMakeCurrent make_current = nullptr;
  PFN_eglReleaseThread release_thread = nullptr;
  PFN_eglGetError get_error = nullptr;

  bool load(std::string* error) {
    library = dlopen("libEGL.so.1", RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
      library = dlopen("libEGL.so", RTLD_NOW | RTLD_LOCAL);
    }
    if (library == nullptr) {
      const char* message = dlerror();
      *error = std::string("cannot load libEGL: ") + (message ? message : "unknown error");
      return false;
    }

    const bool required_loaded =
        load_egl_symbol(library, "eglGetProcAddress", &get_proc_address, error) &&
        load_egl_symbol(library, "eglInitialize", &initialize, error) &&
        load_egl_symbol(library, "eglTerminate", &terminate, error) &&
        load_egl_symbol(library, "eglChooseConfig", &choose_config, error) &&
        load_egl_symbol(library, "eglGetConfigs", &get_configs, error) &&
        load_egl_symbol(library, "eglGetConfigAttrib", &get_config_attrib, error) &&
        load_egl_symbol(library, "eglBindAPI", &bind_api, error) &&
        load_egl_symbol(library, "eglCreateContext", &create_context, error) &&
        load_egl_symbol(library, "eglDestroyContext", &destroy_context, error) &&
        load_egl_symbol(library, "eglCreatePbufferSurface", &create_pbuffer_surface, error) &&
        load_egl_symbol(library, "eglDestroySurface", &destroy_surface, error) &&
        load_egl_symbol(library, "eglMakeCurrent", &make_current, error) &&
        load_egl_symbol(library, "eglGetError", &get_error, error);
    if (!required_loaded) return false;

    get_platform_display = reinterpret_cast<PFN_eglGetPlatformDisplay>(
        dlsym(library, "eglGetPlatformDisplay"));
    get_platform_display_ext = reinterpret_cast<PFN_eglGetPlatformDisplayEXT>(
        dlsym(library, "eglGetPlatformDisplayEXT"));
    get_display = reinterpret_cast<PFN_eglGetDisplay>(dlsym(library, "eglGetDisplay"));
    release_thread = reinterpret_cast<PFN_eglReleaseThread>(dlsym(library, "eglReleaseThread"));

    if (get_display == nullptr && get_platform_display == nullptr) {
      *error = "EGL: no display creation function found";
      return false;
    }
    return true;
  }
};

std::string egl_failure(const EglApi& api, const char* action) {
  char code[16];
  std::snprintf(code, sizeof(code), "0x%04x", api.get_error());
  return std::string(action) + " failed (EGL error " + code + ")";
}

}  // namespace

class EglBackend final : public Backend {
 public:
  explicit EglBackend(const ContextOptions& options);
  ~EglBackend() override;

  void make_current() override;
  void swap_buffers() override {}
  void poll_events() override {}
  void set_title(const std::string& title) override { (void)title; }

  int width() const override { return width_; }
  int height() const override { return height_; }
  bool is_offscreen() const override { return true; }

  GLuint default_framebuffer() const override { return framebuffer_; }
  void bind_default_framebuffer() override;

  bool should_close() const override { return close_requested_; }
  void request_close() override { close_requested_ = true; }
  void set_key_callback(std::function<void(Key)> callback) override { (void)callback; }

  const ContextInfo& info() const override { return info_; }

 private:
  void initialize(const ContextOptions& options);
  void destroy();

  EGLDisplay open_display(EGLint* major, EGLint* minor);
  bool choose_config(EGLConfig* config);
  bool choose_config_with_surface(EGLint surface_type, EGLConfig* config);
  bool find_config(EGLConfig* config);
  void create_offscreen_framebuffer();

  EglApi api_;
  EGLDisplay display_ = EGL_NO_DISPLAY;
  EGLSurface surface_ = EGL_NO_SURFACE;
  EGLContext context_ = EGL_NO_CONTEXT;
  EGLConfig config_ = nullptr;
  GLuint framebuffer_ = 0;
  GLuint color_renderbuffer_ = 0;
  GLuint depth_renderbuffer_ = 0;

  int width_ = 0;
  int height_ = 0;
  GLint read_buffer_ = GL_BACK;
  bool surfaceless_ = false;
  bool gl_loaded_ = false;
  bool close_requested_ = false;

  ContextInfo info_;
};

EglBackend::EglBackend(const ContextOptions& options) : width_(options.width), height_(options.height) {
  try {
    initialize(options);
  } catch (...) {
    destroy();
    throw;
  }
}

EglBackend::~EglBackend() { destroy(); }

EGLDisplay EglBackend::open_display(EGLint* major, EGLint* minor) {
  if (api_.get_platform_display != nullptr) {
    EGLDisplay display =
        api_.get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr);
    if (display != EGL_NO_DISPLAY && api_.initialize(display, major, minor)) return display;
  }
  if (api_.get_platform_display_ext != nullptr) {
    EGLDisplay display =
        api_.get_platform_display_ext(EGL_PLATFORM_SURFACELESS_MESA, nullptr, nullptr);
    if (display != EGL_NO_DISPLAY && api_.initialize(display, major, minor)) return display;
  }
  if (api_.get_display != nullptr) {
    EGLDisplay display = api_.get_display(nullptr);
    if (display != EGL_NO_DISPLAY && api_.initialize(display, major, minor)) return display;
  }
  return EGL_NO_DISPLAY;
}

void EglBackend::initialize(const ContextOptions& options) {
  validate_options(options);

  std::string error;
  if (!api_.load(&error)) {
    throw std::runtime_error(error);
  }

  EGLint egl_major = 0;
  EGLint egl_minor = 0;
  display_ = open_display(&egl_major, &egl_minor);
  if (display_ == EGL_NO_DISPLAY) {
    throw std::runtime_error(
        "EGL initialization failed (a working libEGL/Mesa installation is required for --headless)");
  }

  if (!api_.bind_api(EGL_OPENGL_API)) {
    throw std::runtime_error(egl_failure(api_, "eglBindAPI(EGL_OPENGL_API)"));
  }

  if (!choose_config(&config_)) {
    throw std::runtime_error("EGL: no RGBA8/OpenGL framebuffer configuration found");
  }

  const EGLint context_attributes[] = {EGL_CONTEXT_MAJOR_VERSION,
                                       options.gl_major,
                                       EGL_CONTEXT_MINOR_VERSION,
                                       options.gl_minor,
                                       EGL_CONTEXT_OPENGL_PROFILE_MASK,
                                       EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
                                       EGL_NONE};
  context_ = api_.create_context(display_, config_, EGL_NO_CONTEXT, context_attributes);
  if (context_ == EGL_NO_CONTEXT) {
    throw std::runtime_error(egl_failure(api_, "eglCreateContext"));
  }

  const bool force_surfaceless = std::getenv("GLTEST_EGL_SURFACELESS") != nullptr;
  const EGLint surface_attributes[] = {EGL_WIDTH, width_, EGL_HEIGHT, height_, EGL_NONE};
  if (!force_surfaceless) {
    surface_ = api_.create_pbuffer_surface(display_, config_, surface_attributes);
  }
  if (surface_ != EGL_NO_SURFACE &&
      api_.make_current(display_, surface_, surface_, context_)) {
    surfaceless_ = false;
  } else {
    if (surface_ != EGL_NO_SURFACE) {
      api_.destroy_surface(display_, surface_);
      surface_ = EGL_NO_SURFACE;
    }
    if (!api_.make_current(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, context_)) {
      throw std::runtime_error(egl_failure(api_, "eglMakeCurrent"));
    }
    surfaceless_ = true;
  }

  if (gladLoadGL(reinterpret_cast<GLADloadfunc>(api_.get_proc_address)) == 0) {
    throw std::runtime_error("failed to load OpenGL entry points through EGL");
  }
  gl_loaded_ = true;
  check_gl_version(options.gl_major, options.gl_minor, "EGL");

  if (surfaceless_) {
    create_offscreen_framebuffer();
  }

  GLint double_buffered = 0;
  glGetIntegerv(GL_DOUBLEBUFFER, &double_buffered);
  read_buffer_ = double_buffered ? GL_BACK : GL_FRONT;

  info_ = query_context_info("EGL");
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glViewport(0, 0, width_, height_);
}

bool EglBackend::choose_config_with_surface(EGLint surface_type, EGLConfig* config) {
  const EGLint attributes[] = {EGL_SURFACE_TYPE,
                               surface_type,
                               EGL_RENDERABLE_TYPE,
                               EGL_OPENGL_BIT,
                               EGL_RED_SIZE,
                               8,
                               EGL_GREEN_SIZE,
                               8,
                               EGL_BLUE_SIZE,
                               8,
                               EGL_ALPHA_SIZE,
                               8,
                               EGL_DEPTH_SIZE,
                               24,
                               EGL_NONE};
  EGLint count = 0;
  if (!api_.choose_config(display_, attributes, config, 1, &count)) return false;
  return count > 0;
}

bool EglBackend::find_config(EGLConfig* config) {
  EGLint count = 0;
  if (!api_.get_configs(display_, nullptr, 0, &count) || count <= 0) return false;

  std::vector<EGLConfig> configs(static_cast<std::size_t>(count));
  if (!api_.get_configs(display_, configs.data(), count, &count)) return false;

  for (EGLint i = 0; i < count; ++i) {
    EGLint renderable = 0;
    EGLint red = 0;
    EGLint green = 0;
    EGLint blue = 0;
    EGLint depth = 0;
    api_.get_config_attrib(display_, configs[static_cast<std::size_t>(i)], EGL_RENDERABLE_TYPE,
                           &renderable);
    api_.get_config_attrib(display_, configs[static_cast<std::size_t>(i)], EGL_RED_SIZE, &red);
    api_.get_config_attrib(display_, configs[static_cast<std::size_t>(i)], EGL_GREEN_SIZE,
                           &green);
    api_.get_config_attrib(display_, configs[static_cast<std::size_t>(i)], EGL_BLUE_SIZE, &blue);
    api_.get_config_attrib(display_, configs[static_cast<std::size_t>(i)], EGL_DEPTH_SIZE, &depth);
    if ((renderable & EGL_OPENGL_BIT) != 0 && red >= 8 && green >= 8 && blue >= 8 && depth >= 24) {
      *config = configs[static_cast<std::size_t>(i)];
      return true;
    }
  }
  return false;
}

bool EglBackend::choose_config(EGLConfig* config) {
  // Mesa's surfaceless platform only reports window configs even though
  // pbuffers can be created from them, so try both surface types.
  if (choose_config_with_surface(EGL_PBUFFER_BIT, config)) return true;
  if (choose_config_with_surface(EGL_WINDOW_BIT, config)) return true;
  return find_config(config);
}

void EglBackend::create_offscreen_framebuffer() {
  glGenRenderbuffers(1, &color_renderbuffer_);
  glBindRenderbuffer(GL_RENDERBUFFER, color_renderbuffer_);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width_, height_);

  glGenRenderbuffers(1, &depth_renderbuffer_);
  glBindRenderbuffer(GL_RENDERBUFFER, depth_renderbuffer_);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width_, height_);

  glGenFramebuffers(1, &framebuffer_);
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                            color_renderbuffer_);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                            depth_renderbuffer_);

  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
    throw std::runtime_error("EGL: offscreen framebuffer is incomplete");
  }
}

void EglBackend::destroy() {
  if (api_.library == nullptr) return;

  if (gl_loaded_ && display_ != EGL_NO_DISPLAY && context_ != EGL_NO_CONTEXT &&
      api_.make_current(display_, surface_, surface_, context_)) {
    if (framebuffer_ != 0) {
      glDeleteFramebuffers(1, &framebuffer_);
      framebuffer_ = 0;
    }
    if (color_renderbuffer_ != 0) {
      glDeleteRenderbuffers(1, &color_renderbuffer_);
      color_renderbuffer_ = 0;
    }
    if (depth_renderbuffer_ != 0) {
      glDeleteRenderbuffers(1, &depth_renderbuffer_);
      depth_renderbuffer_ = 0;
    }
  }

  if (display_ != EGL_NO_DISPLAY) {
    api_.make_current(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface_ != EGL_NO_SURFACE) {
      api_.destroy_surface(display_, surface_);
      surface_ = EGL_NO_SURFACE;
    }
    if (context_ != EGL_NO_CONTEXT) {
      api_.destroy_context(display_, context_);
      context_ = EGL_NO_CONTEXT;
    }
    api_.terminate(display_);
    if (api_.release_thread != nullptr) api_.release_thread();
    display_ = EGL_NO_DISPLAY;
  }

  dlclose(api_.library);
  api_.library = nullptr;
}

void EglBackend::make_current() {
  if (!api_.make_current(display_, surface_, surface_, context_)) {
    throw std::runtime_error(egl_failure(api_, "eglMakeCurrent"));
  }
}

void EglBackend::bind_default_framebuffer() {
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glReadBuffer(framebuffer_ != 0 ? GL_COLOR_ATTACHMENT0 : read_buffer_);
  glViewport(0, 0, width_, height_);
}

}  // namespace detail

Context::Context(std::unique_ptr<detail::Backend> backend) : backend_(std::move(backend)) {}

Context::~Context() = default;

std::unique_ptr<Context> Context::create(const ContextOptions& options) {
  try {
    detail::validate_options(options);
    std::unique_ptr<detail::Backend> backend;
    if (options.visible) {
      backend = std::make_unique<detail::GlxBackend>(options);
    } else {
      backend = std::make_unique<detail::EglBackend>(options);
    }
    return std::unique_ptr<Context>(new Context(std::move(backend)));
  } catch (const std::exception& error) {
    throw std::runtime_error(std::string("OpenGL context creation failed: ") + error.what());
  }
}

std::unique_ptr<Context> Context::create_window(const ContextOptions& options) {
  ContextOptions window_options = options;
  window_options.visible = true;
  return create(window_options);
}

std::unique_ptr<Context> Context::create_offscreen(const ContextOptions& options) {
  ContextOptions offscreen_options = options;
  offscreen_options.visible = false;
  return create(offscreen_options);
}

void Context::make_current() { backend_->make_current(); }

void Context::swap_buffers() { backend_->swap_buffers(); }

void Context::poll_events() { backend_->poll_events(); }

void Context::set_key_callback(std::function<void(Key)> callback) {
  backend_->set_key_callback(std::move(callback));
}

bool Context::should_close() const { return backend_->should_close(); }

void Context::request_close() { backend_->request_close(); }

void Context::set_title(const std::string& title) { backend_->set_title(title); }

int Context::width() const { return backend_->width(); }

int Context::height() const { return backend_->height(); }

bool Context::is_offscreen() const { return backend_->is_offscreen(); }

GLuint Context::default_framebuffer() const { return backend_->default_framebuffer(); }

void Context::bind_default_framebuffer() { backend_->bind_default_framebuffer(); }

bool Context::save_screenshot(const std::string& path) {
  make_current();
  backend_->bind_default_framebuffer();
  const Image image = read_framebuffer(backend_->width(), backend_->height());
  if (image.empty()) return false;
  return save_png(image, path);
}

const ContextInfo& Context::info() const { return backend_->info(); }

}  // namespace gltest
