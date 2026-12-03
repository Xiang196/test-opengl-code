#include <gltest/app.hpp>

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef GLTEST_ASSET_DIR
#define GLTEST_ASSET_DIR "assets"
#endif

namespace gltest {
namespace {

int parse_integer(const std::string& text, const char* option) {
  try {
    std::size_t consumed = 0;
    const long long value = std::stoll(text, &consumed);
    if (consumed != text.size() || value < INT_MIN || value > INT_MAX) {
      throw std::invalid_argument("out of range");
    }
    return static_cast<int>(value);
  } catch (const std::exception&) {
    throw std::runtime_error(std::string("invalid value for ") + option + ": " + text);
  }
}

int parse_positive_integer(const std::string& text, const char* option) {
  const int value = parse_integer(text, option);
  if (value <= 0) {
    throw std::runtime_error(std::string(option) + " must be positive");
  }
  return value;
}

int parse_non_negative_integer(const std::string& text, const char* option) {
  const int value = parse_integer(text, option);
  if (value < 0) {
    throw std::runtime_error(std::string(option) + " must not be negative");
  }
  return value;
}

bool path_exists(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::exists(path, error);
}

}  // namespace

AppOptions parse_app_options(int argc, char** argv) {
  AppOptions options;

  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    auto next_value = [&](const char* name) -> std::string {
      if (i + 1 >= argc) {
        throw std::runtime_error(std::string("missing value for ") + name);
      }
      return argv[++i];
    };
    auto inline_value = [&](const char* name, std::string* value) -> bool {
      const std::string prefix = std::string(name) + "=";
      if (argument.rfind(prefix, 0) != 0) return false;
      *value = argument.substr(prefix.size());
      return true;
    };

    std::string value;
    if (argument == "-h" || argument == "--help") {
      options.help = true;
    } else if (argument == "--headless") {
      options.headless = true;
    } else if (argument == "--debug-gl") {
      options.debug_gl = true;
    } else if (inline_value("--width", &value)) {
      options.width = parse_positive_integer(value, "--width");
    } else if (argument == "--width") {
      options.width = parse_positive_integer(next_value("--width"), "--width");
    } else if (inline_value("--height", &value)) {
      options.height = parse_positive_integer(value, "--height");
    } else if (argument == "--height") {
      options.height = parse_positive_integer(next_value("--height"), "--height");
    } else if (inline_value("--frames", &value)) {
      options.frames = parse_non_negative_integer(value, "--frames");
    } else if (argument == "--frames") {
      options.frames = parse_non_negative_integer(next_value("--frames"), "--frames");
    } else if (inline_value("--screenshot", &value)) {
      options.screenshot = value;
    } else if (argument == "--screenshot") {
      options.screenshot = next_value("--screenshot");
    } else if (inline_value("--title", &value)) {
      options.title = value;
    } else if (argument == "--title") {
      options.title = next_value("--title");
    } else {
      throw std::runtime_error("unknown argument: " + argument);
    }
  }

  return options;
}

void print_app_help(const char* program, const char* description) {
  std::printf("Usage: %s [options]\n\n", program);
  if (description != nullptr) std::printf("%s\n\n", description);
  std::printf(
      "Options:\n"
      "  --width N          framebuffer width (default 960)\n"
      "  --height N         framebuffer height (default 540)\n"
      "  --headless         render offscreen with EGL, no window needed\n"
      "  --frames N         stop after N frames (headless default: 1)\n"
      "  --screenshot PATH  write the last rendered frame to PATH\n"
      "  --title TEXT       window title\n"
      "  --debug-gl         enable the KHR_debug message callback\n"
      "  -h, --help         show this help\n");
}

std::string asset_path(const std::string& relative) {
  std::vector<std::filesystem::path> roots;
  if (const char* environment = std::getenv("GLTEST_ASSETS");
      environment != nullptr && *environment != '\0') {
    roots.emplace_back(environment);
  }
  roots.emplace_back(GLTEST_ASSET_DIR);
  roots.emplace_back("assets");

  for (const std::filesystem::path& root : roots) {
    const std::filesystem::path candidate = root / relative;
    if (path_exists(candidate)) return candidate.string();
  }
  return (std::filesystem::path("assets") / relative).string();
}

}  // namespace gltest
