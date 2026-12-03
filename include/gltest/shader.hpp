#pragma once

#include <gltest/gl.hpp>

#include <string>
#include <unordered_map>

namespace gltest {

/// A vertex + fragment shader program with uniform helpers.
///
/// Building a program is transactional: if compilation or linking fails, the
/// previous program stays intact and the function returns false (useful for
/// live shader reloading).
class Program {
 public:
  Program() = default;
  ~Program();

  Program(Program&& other) noexcept;
  Program& operator=(Program&& other) noexcept;

  Program(const Program&) = delete;
  Program& operator=(const Program&) = delete;

  bool build(const std::string& vertex_source, const std::string& fragment_source,
             std::string* log = nullptr);
  bool build_from_files(const std::string& vertex_path, const std::string& fragment_path,
                        std::string* log = nullptr);

  void use() const;

  GLuint id() const { return id_; }
  explicit operator bool() const { return id_ != 0; }

  GLint uniform_location(const char* name);

  void set_uniform(const char* name, int value);
  void set_uniform(const char* name, float value);
  void set_uniform(const char* name, float x, float y);
  void set_uniform(const char* name, float x, float y, float z);
  void set_uniform(const char* name, float x, float y, float z, float w);
  void set_uniform_mat4(const char* name, const float* value);

 private:
  void release();

  GLuint id_ = 0;
  std::unordered_map<std::string, GLint> uniform_locations_;
};

}  // namespace gltest
