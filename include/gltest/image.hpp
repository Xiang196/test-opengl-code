#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gltest {

/// RGBA8 image with top-left origin (GL's bottom-up rows are flipped).
struct Image {
  int width = 0;
  int height = 0;
  std::vector<std::uint8_t> rgba;

  bool empty() const { return width <= 0 || height <= 0 || rgba.empty(); }

  /// Pixel at `x` (column) and `y` (row from the top).
  const std::uint8_t* pixel(int x, int y) const;
};

/// Reads the currently bound read framebuffer. GL rows are flipped so the
/// result has a conventional top-left origin.
Image read_framebuffer(int width, int height);

/// Reads a single pixel from the current read framebuffer (GL coordinates:
/// origin bottom-left).
std::array<std::uint8_t, 4> read_pixel(int x, int y);

/// Writes an RGBA8 image as PNG, creating parent directories when needed.
bool save_png(const Image& image, const std::string& path);

}  // namespace gltest
