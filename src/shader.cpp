#include <gltest/shader.hpp>

#include <cstdio>
#include <fstream>
#include <sstream>
#include <utility>

namespace gltest {
namespace {

std::string shader_info_log(GLuint shader) {
  GLint length = 0;
  glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
  if (length <= 1) return {};
  std::string log(static_cast<std::size_t>(length), '\0');
  GLsizei written = 0;
  glGetShaderInfoLog(shader, length, &written, log.data());
  log.resize(static_cast<std::size_t>(written));
  return log;
}

std::string program_info_log(GLuint program) {
  GLint length = 0;
  glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
  if (length <= 1) return {};
  std::string log(static_cast<std::size_t>(length), '\0');
  GLsizei written = 0;
  glGetProgramInfoLog(program, length, &written, log.data());
  log.resize(static_cast<std::size_t>(written));
  return log;
}

bool compile_shader(GLenum type, const std::string& source, const char* label, GLuint* shader,
                    std::string* log) {
  *shader = glCreateShader(type);
  const char* source_pointer = source.c_str();
  glShaderSource(*shader, 1, &source_pointer, nullptr);
  glCompileShader(*shader);

  GLint compiled = GL_FALSE;
  glGetShaderiv(*shader, GL_COMPILE_STATUS, &compiled);
  const std::string info = shader_info_log(*shader);
  if (compiled != GL_TRUE) {
    *log += std::string(label) + " compilation failed:\n" + info + "\n";
    glDeleteShader(*shader);
    *shader = 0;
    return false;
  }
  if (!info.empty()) {
    *log += std::string(label) + " warnings:\n" + info + "\n";
  }
  return true;
}

bool build_program(const std::string& vertex_source, const std::string& fragment_source,
                   GLuint* program, std::string* log) {
  GLuint vertex_shader = 0;
  GLuint fragment_shader = 0;
  std::string local_log;

  if (!compile_shader(GL_VERTEX_SHADER, vertex_source, "vertex shader", &vertex_shader,
                      &local_log)) {
    if (vertex_shader != 0) glDeleteShader(vertex_shader);
    *log = std::move(local_log);
    return false;
  }
  if (!compile_shader(GL_FRAGMENT_SHADER, fragment_source, "fragment shader", &fragment_shader,
                      &local_log)) {
    glDeleteShader(vertex_shader);
    *log = std::move(local_log);
    return false;
  }

  const GLuint linked_program = glCreateProgram();
  glAttachShader(linked_program, vertex_shader);
  glAttachShader(linked_program, fragment_shader);
  glLinkProgram(linked_program);

  GLint linked = GL_FALSE;
  glGetProgramiv(linked_program, GL_LINK_STATUS, &linked);
  const std::string info = program_info_log(linked_program);

  glDetachShader(linked_program, vertex_shader);
  glDetachShader(linked_program, fragment_shader);
  glDeleteShader(vertex_shader);
  glDeleteShader(fragment_shader);

  if (linked != GL_TRUE) {
    local_log += "link failed:\n" + info + "\n";
    glDeleteProgram(linked_program);
    *log = std::move(local_log);
    return false;
  }
  if (!info.empty()) {
    local_log += "link warnings:\n" + info + "\n";
  }

  *program = linked_program;
  *log = std::move(local_log);
  return true;
}

bool read_text_file(const std::string& path, std::string* contents, std::string* error) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    *error = "cannot open " + path;
    return false;
  }
  std::ostringstream buffer;
  buffer << file.rdbuf();
  if (file.bad()) {
    *error = "cannot read " + path;
    return false;
  }
  *contents = buffer.str();
  return true;
}

}  // namespace

Program::~Program() { release(); }

Program::Program(Program&& other) noexcept
    : id_(other.id_), uniform_locations_(std::move(other.uniform_locations_)) {
  other.id_ = 0;
}

Program& Program::operator=(Program&& other) noexcept {
  if (this != &other) {
    release();
    id_ = other.id_;
    uniform_locations_ = std::move(other.uniform_locations_);
    other.id_ = 0;
  }
  return *this;
}

void Program::release() {
  if (id_ != 0) {
    glDeleteProgram(id_);
    id_ = 0;
  }
  uniform_locations_.clear();
}

bool Program::build(const std::string& vertex_source, const std::string& fragment_source,
                    std::string* log) {
  GLuint program = 0;
  std::string local_log;
  if (!build_program(vertex_source, fragment_source, &program, &local_log)) {
    if (log != nullptr) {
      *log = std::move(local_log);
    } else {
      std::fprintf(stderr, "%s", local_log.c_str());
    }
    return false;
  }

  release();
  id_ = program;
  uniform_locations_.clear();
  if (log != nullptr) *log = std::move(local_log);
  return true;
}

bool Program::build_from_files(const std::string& vertex_path, const std::string& fragment_path,
                               std::string* log) {
  std::string vertex_source;
  std::string fragment_source;
  std::string error;
  if (!read_text_file(vertex_path, &vertex_source, &error) ||
      !read_text_file(fragment_path, &fragment_source, &error)) {
    if (log != nullptr) {
      *log = error;
    } else {
      std::fprintf(stderr, "%s\n", error.c_str());
    }
    return false;
  }
  return build(vertex_source, fragment_source, log);
}

void Program::use() const { glUseProgram(id_); }

GLint Program::uniform_location(const char* name) {
  if (id_ == 0) return -1;
  const auto it = uniform_locations_.find(name);
  if (it != uniform_locations_.end()) return it->second;
  const GLint location = glGetUniformLocation(id_, name);
  uniform_locations_.emplace(name, location);
  return location;
}

void Program::set_uniform(const char* name, int value) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniform1i(location, value);
}

void Program::set_uniform(const char* name, float value) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniform1f(location, value);
}

void Program::set_uniform(const char* name, float x, float y) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniform2f(location, x, y);
}

void Program::set_uniform(const char* name, float x, float y, float z) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniform3f(location, x, y, z);
}

void Program::set_uniform(const char* name, float x, float y, float z, float w) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniform4f(location, x, y, z, w);
}

void Program::set_uniform_mat4(const char* name, const float* value) {
  const GLint location = uniform_location(name);
  if (location >= 0) glUniformMatrix4fv(location, 1, GL_FALSE, value);
}

}  // namespace gltest
