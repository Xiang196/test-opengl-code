#include <gltest/image.hpp>

#include <gltest/gl.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <utility>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace gltest {

const std::uint8_t* Image::pixel(int x, int y) const {
  if (empty() || x < 0 || y < 0 || x >= width || y >= height) return nullptr;
  const std::size_t index = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                             static_cast<std::size_t>(x)) *
                            4;
  return rgba.data() + index;
}

Image read_framebuffer(int width, int height) {
  Image image;
  if (width <= 0 || height <= 0) return image;

  image.width = width;
  image.height = height;
  image.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);

  GLint previous_alignment = 4;
  glGetIntegerv(GL_PACK_ALIGNMENT, &previous_alignment);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
  glPixelStorei(GL_PACK_ALIGNMENT, previous_alignment);

  // GL returns rows bottom-up; flip them so row 0 is the top of the image.
  const std::size_t row_bytes = static_cast<std::size_t>(width) * 4;
  std::vector<std::uint8_t> temporary(row_bytes);
  for (int y = 0; y < height / 2; ++y) {
    std::uint8_t* top = image.rgba.data() + static_cast<std::size_t>(y) * row_bytes;
    std::uint8_t* bottom =
        image.rgba.data() + static_cast<std::size_t>(height - 1 - y) * row_bytes;
    std::memcpy(temporary.data(), top, row_bytes);
    std::memcpy(top, bottom, row_bytes);
    std::memcpy(bottom, temporary.data(), row_bytes);
  }
  return image;
}

std::array<std::uint8_t, 4> read_pixel(int x, int y) {
  std::array<std::uint8_t, 4> pixel{};
  GLint previous_alignment = 4;
  glGetIntegerv(GL_PACK_ALIGNMENT, &previous_alignment);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
  glPixelStorei(GL_PACK_ALIGNMENT, previous_alignment);
  return pixel;
}

bool save_png(const Image& image, const std::string& path) {
  if (image.empty()) return false;

  const std::filesystem::path output(path);
  if (output.has_parent_path()) {
    std::error_code error;
    std::filesystem::create_directories(output.parent_path(), error);
  }
  return stbi_write_png(path.c_str(), image.width, image.height, 4, image.rgba.data(),
                        image.width * 4) != 0;
}

}  // namespace gltest
