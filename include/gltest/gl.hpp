#pragma once

#include <glad/gl.h>

#include <string>

namespace gltest {

/// Human readable name for a GL error code.
const char* gl_error_name(GLenum error);

/// Drains the GL error queue.
/// Returns true when at least one error was pending. If `message` is non-null
/// the errors are described there, otherwise they are printed to stderr.
bool check_gl_error(const char* where, std::string* message = nullptr);

/// Drains and discards the GL error queue.
void clear_gl_errors();

/// Installs a KHR_debug callback that prints driver messages to stderr.
/// Returns false when the extension or the entry points are unavailable.
bool install_debug_callback();

}  // namespace gltest
