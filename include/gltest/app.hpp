#pragma once

#include <string>

namespace gltest {

/// Command line options shared by the example programs.
struct AppOptions {
  int width = 960;
  int height = 540;
  int frames = 0;  // 0 = run until the window is closed (1 in headless mode)
  bool headless = false;
  bool debug_gl = false;
  std::string screenshot;
  std::string title;
  bool help = false;
};

/// Parses --width/--height/--frames/--headless/--screenshot/--title/--debug-gl.
/// Throws std::runtime_error for malformed or unknown arguments.
AppOptions parse_app_options(int argc, char** argv);

/// Prints the help text for the shared example options.
void print_app_help(const char* program, const char* description = nullptr);

/// Resolves a path below the assets directory. Looks at the GLTEST_ASSETS
/// environment variable first, then at the assets directory recorded at build
/// time, then at ./assets. Returns the recorded path when nothing exists.
std::string asset_path(const std::string& relative);

}  // namespace gltest
