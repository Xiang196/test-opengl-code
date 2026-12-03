#include <gltest/gl.hpp>

#include <cstdio>
#include <cstring>
#include <sstream>

namespace gltest {
namespace {

const char* severity_name(GLenum severity) {
  switch (severity) {
    case GL_DEBUG_SEVERITY_HIGH:
      return "high";
    case GL_DEBUG_SEVERITY_MEDIUM:
      return "medium";
    case GL_DEBUG_SEVERITY_LOW:
      return "low";
    case GL_DEBUG_SEVERITY_NOTIFICATION:
      return "notification";
    default:
      return "unknown";
  }
}

void GLAPIENTRY debug_message_callback(GLenum source, GLenum type, GLuint id, GLenum severity,
                                     GLsizei length, const GLchar* message,
                                     const void* user_param) {
  (void)source;
  (void)type;
  (void)user_param;
  const char* text = message ? message : "(no message)";
  const int text_length = length > 0 ? length : static_cast<int>(std::strlen(text));
  std::fprintf(stderr, "[gl debug] %s (id %u): %.*s\n", severity_name(severity), id, text_length,
               text);
}

bool has_extension(const char* name) {
  GLint count = 0;
  glGetIntegerv(GL_NUM_EXTENSIONS, &count);
  for (GLint i = 0; i < count; ++i) {
    const auto* extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, i));
    if (extension && std::strcmp(extension, name) == 0) return true;
  }
  return false;
}

}  // namespace

const char* gl_error_name(GLenum error) {
  switch (error) {
    case GL_NO_ERROR:
      return "GL_NO_ERROR";
    case GL_INVALID_ENUM:
      return "GL_INVALID_ENUM";
    case GL_INVALID_VALUE:
      return "GL_INVALID_VALUE";
    case GL_INVALID_OPERATION:
      return "GL_INVALID_OPERATION";
    case GL_INVALID_FRAMEBUFFER_OPERATION:
      return "GL_INVALID_FRAMEBUFFER_OPERATION";
    case GL_OUT_OF_MEMORY:
      return "GL_OUT_OF_MEMORY";
    default:
      return "unknown GL error";
  }
}

bool check_gl_error(const char* where, std::string* message) {
  std::ostringstream errors;
  bool found = false;
  for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError()) {
    if (found) errors << "; ";
    char code[16];
    std::snprintf(code, sizeof(code), "0x%04x", error);
    errors << gl_error_name(error) << " (" << code << ")";
    found = true;
  }
  if (!found) return false;

  std::string text = errors.str();
  if (where && *where) text = std::string(where) + ": " + text;
  if (message) {
    *message = text;
  } else {
    std::fprintf(stderr, "[gl] %s\n", text.c_str());
  }
  return true;
}

void clear_gl_errors() {
  while (glGetError() != GL_NO_ERROR) {
  }
}

bool install_debug_callback() {
  if (!has_extension("GL_KHR_debug") || glDebugMessageCallback == nullptr ||
      glDebugMessageControl == nullptr) {
    return false;
  }

  glEnable(GL_DEBUG_OUTPUT);
  glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
  glDebugMessageCallback(debug_message_callback, nullptr);
  glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr,
                        GL_FALSE);
  return true;
}

}  // namespace gltest
