# gltest

[English](README.md) | [简体中文](README.zh-CN.md)

[![CI](https://github.com/Xiang196/test-opengl-code/actions/workflows/ci.yml/badge.svg)](https://github.com/Xiang196/test-opengl-code/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)

A self-contained C++ / OpenGL 3.3 experimentation and testing workspace built with **GNU Make**.

It is a good fit for:

- prototyping a small OpenGL demo with a window and hot-reloaded shaders;
- running offscreen OpenGL tests on a headless machine, a CI runner or WSL;
- writing pixel-level assertions for clears, draws, textures and FBOs;
- rendering a frame to PNG for screenshot comparisons.

<p align="center">
  <img src="docs/screenshots/triangle.png" alt="Rotating triangle example" width="48%">
  <img src="docs/screenshots/plasma.png" alt="Fullscreen plasma shader" width="48%">
</p>

```bash
make          # build examples and tests
make test     # run all tests without a window
make run      # build + run the newest modified example
make screenshots
```

## Highlights

- Uses only the system `libGL` / X11, with no GLFW, GLEW, GLM or EGL development
  package required.
- GLAD provides the OpenGL 3.3 core entry points (including KHR_debug and a few
  extensions) and is vendored in the repository.
- Window backend uses GLX; the offscreen backend uses EGL, preferring a pbuffer
  and falling back to a surfaceless context with a private FBO.
- A tiny but practical test framework: no external dependencies, automatic
  registration, per-test GL state reset, and detection of leaked GL errors.
- Examples support `--headless --frames N --screenshot out.png` for automation.
- `make run` builds and runs whichever example was modified most recently.
- Shaders are recompiled when the files change; a failed build keeps the previous
  program and prints the compiler log.
- `CONFIG=asan` builds with ASan/UBSan.
- Project sources are ASCII-only, enforced by `make check-ascii`.

## Dependencies

Ubuntu / Debian:

```bash
sudo apt install build-essential libgl1-mesa-dev libx11-dev
```

EGL is loaded **at runtime** through `dlopen("libEGL.so.1")` and normally comes
with Mesa (`libegl1` / `libegl-mesa0`), so `libegl-dev` is not needed. Tests run
without a display server.

Requirements:

- a compiler with C++17 support (GCC 9+ / Clang 10+);
- GNU Make;
- a driver with OpenGL 3.3 core support. Mesa's llvmpipe software renderer is
  fine.

## Quick start

```bash
make                  # build into build/debug
make test             # 12 tests, no DISPLAY required
make run              # build + run the newest modified example
make run EXAMPLE=plasma   # pin a specific example
```

`make run` picks the example whose `examples/*.cpp` file has the newest
modification time, so after editing `examples/foo.cpp` you can just run
`make run`. Set `EXAMPLE=<name>` to pin a specific example.

Headless screenshots (no window system needed):

```bash
./build/debug/bin/triangle --headless --frames 30 --screenshot triangle.png
./build/debug/bin/plasma   --headless --frames 60 --screenshot plasma.png
# or generate both at once
make screenshots      # writes to build/debug/screenshots/
```

`--frames N` advances animation time deterministically (1/60 second per frame in
headless mode), so the same arguments produce the same image.

Window controls:

| Key | Action |
| --- | --- |
| `R` | Reload the shaders |
| `S` | Save a screenshot (default `triangle.png` / `plasma.png`, or the `--screenshot` path) |
| `Space` | Pause / resume (plasma only) |
| `Esc` | Quit |

Edit `assets/shaders/*.vert` / `*.frag` and save; the running example reloads the
program within about half a second.

## Viewing images in Neovim (WSL, personal setup)

This is the setup I use to view images (PNG screenshots, Markdown previews, ...)
from Neovim running inside WSL. It uses
[3rd/image.nvim](https://github.com/3rd/image.nvim) with the Sixel backend.
Snacks.nvim ships its own image renderer, so its image module is disabled to
keep the two plugins from drawing over each other.

Requirements:

- a terminal with Sixel support. On Windows, Windows Terminal 1.22+ works;
  WezTerm, foot and other Sixel-capable terminals work too. The terminal that
  hosts WSL and Neovim must support Sixel; WSLg alone does not add Sixel to your
  terminal;
- Neovim and lazy.nvim inside WSL;
- ImageMagick and the libsixel utilities inside WSL.

### 1. Install the native dependencies

```bash
sudo apt update
sudo apt install imagemagick libsixel-bin
```

Check Sixel encoding in the terminal before touching Neovim:

```bash
magick -list format | grep -i sixel   # ImageMagick 7; use `convert` for ImageMagick 6
img2sixel --version
```

`img2sixel docs/screenshots/triangle.png` should draw the image directly in the
terminal. If it prints garbage or nothing at all, the problem is the terminal,
not Neovim.

### 2. Add the lazy.nvim plugin spec

Create `~/.config/nvim/lua/plugins/image.lua` (LazyVim imports every file under
`lua/plugins/`; if your configuration imports specs from a different directory,
put the file there):

```lua
return {
  { "folke/snacks.nvim", opts = { image = { enabled = false } } },
  {
    "3rd/image.nvim",
    build = false,
    opts = {
      backend = "sixel",
      processor = "magick_cli",
    },
  },
}
```

What each part does:

- `folke/snacks.nvim` with `image.enabled = false` turns off Snacks' image
  module only, leaving the rest of Snacks (picker, terminal, notifications, ...)
  untouched.
- `build = false` stops image.nvim from building the optional `magick` Lua rock;
  the `magick_cli` processor shells out to ImageMagick instead.
- `backend = "sixel"` selects the Sixel renderer used by Windows Terminal and
  other Sixel terminals.
- `processor = "magick_cli"` uses the `magick` / `convert` command-line tools for
  resizing and format conversion.

LazyVim imports `lua/plugins/`, not Neovim's runtime `plugin/` directory. A file
under `plugin/` is sourced at startup and its `return` value is ignored, so use
the lazy.nvim spec directory for this snippet.

### 3. Restart and test

Restart Neovim and let lazy.nvim install the plugin (`:Lazy sync`, or restart
and confirm the plugin is loaded in `:Lazy`). Then open one of the screenshots:

```bash
nvim docs/screenshots/triangle.png
```

The PNG should render inline. In a Markdown file, images written as
`![alt](path)` are rendered by the markdown integration (the tree-sitter
markdown parser must be installed; use your nvim-treesitter version's install
command, for example `:TSInstall markdown markdown_inline` on the classic
branch). `:ImageReport` lists the images image.nvim currently knows about.

Troubleshooting:

- **`img2sixel` works, but no image appears in Neovim.** Make sure Neovim runs in
  that same terminal, that `:Lazy` shows image.nvim as loaded, and that
  `:messages` has no `ImageMagick not found` or backend error.
- **Inside tmux.** Use tmux 3.3+ and `set -g allow-passthrough on`; also
  `set -g visual-activity off` and `set -o focus-events on` help.
- **Markdown images are missing.** Install the tree-sitter parsers through
  nvim-treesitter (classic branch: `:TSInstall markdown markdown_inline`).
- **Sixel images scroll away or only appear on the first screen.** That is a
  limitation of terminal-level Sixel graphics. Reducing the image size or using
  `only_render_image_at_cursor = true` with
  `only_render_image_at_cursor_mode = "popup"` makes scrolling less noisy.
- **Windows Terminal shows nothing.** Update Windows Terminal to 1.22 or newer
  ([release notes](https://github.com/microsoft/terminal/releases/tag/v1.22.10352.0)).
  Not every terminal supports Sixel (for example, some versions of the VS Code
  integrated terminal do not).
- **ImageMagick has no Sixel delegate.** `magick -list format | grep -i sixel`
  should list `SIXEL rw-`. If it does not, install the Ubuntu `imagemagick`
  package together with `libsixel-bin`, or rebuild ImageMagick with libsixel.

## Project layout

```text
.
├── .github/workflows/ci.yml   # build, ASCII check and headless tests on GitHub Actions
├── assets/shaders/            # GLSL used by the examples
├── docs/screenshots/          # README screenshots
├── examples/
│   ├── triangle.cpp           # vertex buffer + rotation + hot reload
│   └── plasma.cpp             # fullscreen fragment shader + pause + hot reload
├── include/gltest/
│   ├── app.hpp                # example command line / asset_path
│   ├── context.hpp            # window / offscreen GL context
│   ├── fullscreen.hpp         # fullscreen triangle VAO
│   ├── gl.hpp                 # GL error / KHR_debug helpers
│   ├── image.hpp              # framebuffer readback, PNG output
│   ├── shader.hpp             # program compilation / uniforms
│   └── test.hpp               # test registration and assertion macros
├── src/                       # library implementation + test runner
├── tests/                     # test sources, linked into one gltest_tests binary
├── third_party/               # vendored GLAD 2.0.8 / stb_image_write 1.19
├── LICENSE
├── README.md                  # English (default)
└── README.zh-CN.md            # Chinese
```

## Adding an example

Create a new `.cpp` file in `examples/`; the Makefile discovers it and produces
`build/<config>/bin/<name>` automatically:

```bash
cp examples/triangle.cpp examples/my_demo.cpp   # then edit it
make
make run              # picks my_demo.cpp because it was just modified
make run EXAMPLE=my_demo   # or pin it explicitly
```

A minimal window program:

```cpp
#include <gltest/context.hpp>
#include <cstdio>

int main() {
    gltest::ContextOptions options;
    options.width = 800;
    options.height = 600;
    auto context = gltest::Context::create(options);
    std::printf("%s\n", context->info().renderer.c_str());

    while (!context->should_close()) {
        context->poll_events();
        context->bind_default_framebuffer();
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        context->swap_buffers();
    }
}
```

GL resources (`Program`, VAOs, VBOs, ...) must be destroyed before the
`Context`. Declaring the `Context` before all GL objects is the usual way to
guarantee that.

## Adding a test

Create a new `.cpp` file in `tests/`; it is discovered automatically. All test
files are linked into `build/<config>/bin/gltest_tests` and share one offscreen
context:

```cpp
#include <gltest/test.hpp>

GLTEST_TEST(math, one_plus_one) {
    GLTEST_CHECK_EQ(1 + 1, 2);
    GLTEST_CHECK_NEAR(0.1 + 0.2, 0.3, 1e-9);
}
```

Run the suite:

```bash
make test
make test TESTOPTS="--filter=draw"       # only tests whose name contains "draw"
./build/debug/bin/gltest_tests --list
./build/debug/bin/gltest_tests --filter=draw --width=512 --height=512 -v
```

Before each test the runner:

- binds the default framebuffer and sets the viewport;
- unbinds VAOs, programs, buffers and textures;
- disables blend, depth, stencil, scissor and cull;
- clears color / depth / stencil and drains the GL error queue.

If a GL error is still pending after a test, the test fails automatically.

Common assertions:

| Macro | Purpose |
| --- | --- |
| `GLTEST_CHECK(expr)` | Report a failure and continue |
| `GLTEST_REQUIRE(expr)` | Report a failure and abort the current test |
| `GLTEST_CHECK_EQ(a, b)` | Equality, prints both values on failure |
| `GLTEST_CHECK_NEAR(a, b, eps)` | Floating-point comparison |
| `GLTEST_CHECK_PIXEL(x, y, r, g, b, a, tol)` | Read one pixel from the current read framebuffer (GL coordinates, origin bottom-left) |
| `GLTEST_CHECK_GL_NO_ERROR()` | Drain and check the GL error queue |

## Library API at a glance

### Context

```cpp
gltest::ContextOptions options;
options.width = 1280;
options.height = 720;
auto window = gltest::Context::create_window(options);
auto offscreen = gltest::Context::create_offscreen(options);
```

- `info()`: backend (GLX/EGL), GL version, renderer, GLSL version.
- `bind_default_framebuffer()`: binds the correct framebuffer (0 for a window,
  an internal FBO for surfaceless EGL), sets the read buffer and the viewport.
- `save_screenshot(path)`: saves the current default target as PNG.
- `poll_events()` / `should_close()` / `set_key_callback()`: window events.
- `is_offscreen()`, `width()`, `height()`.

### Program

```cpp
gltest::Program program;
std::string log;
if (!program.build_from_files("a.vert", "a.frag", &log)) { /* print log */ }
program.use();
program.set_uniform("u_time", 1.0f);
program.set_uniform("u_resolution", 800.0f, 600.0f);
```

`build()` / `build_from_files()` are transactional: on failure the previous
program is kept and the function returns `false`, which makes hot reloading
safe. All uniform setters are no-ops for uniforms that do not exist.

### Other helpers

- `gltest::FullscreenTriangle`: a VAO that draws a screen-covering triangle
  using `gl_VertexID`, with no VBO.
- `gltest::read_framebuffer(w, h)`: reads RGBA8 and flips rows to a top-left
  origin.
- `gltest::save_png(image, path)`: writes a PNG and creates parent directories.
- `gltest::asset_path("shaders/x.frag")`: resolves an asset path.
- `gltest::install_debug_callback()`: enables KHR_debug messages (examples:
  `--debug-gl`).
- `gltest::check_gl_error("where")`: drains and prints errors, returns whether
  any were found.

## Make targets

| Target | Description |
| --- | --- |
| `make` / `make all` | Build all examples and tests |
| `make run [EXAMPLE=...] [ARGS="..."]` | Build and run the newest modified example (or `EXAMPLE=...`) |
| `make test [TESTOPTS="..."]` | Build and run all tests |
| `make screenshots` | Render example screenshots headlessly |
| `make list` | List examples and tests |
| `make info` | Show the build configuration |
| `make check-ascii` | Fail if project sources contain non-ASCII characters |
| `make clean` | Remove the whole `build/` tree |
| `make clean-config` | Remove the current CONFIG output only |
| `make format` | Run clang-format over the sources (must be installed) |
| `make help` | Show help |

Variables:

| Variable | Default | Description |
| --- | --- | --- |
| `CONFIG` | `debug` | `debug` / `release` / `asan` |
| `BUILD_ROOT` | `build` | Output root; actual path is `$(BUILD_ROOT)/$(CONFIG)` |
| `EXAMPLE` | newest modified | Example used by `make run`; defaults to the most recently modified `examples/*.cpp` |
| `ARGS` | empty | Arguments passed to the example |
| `TESTOPTS` | empty | Arguments passed to the test runner |
| `WARNINGS_AS_ERRORS` | `0` | Set to `1` to add `-Werror` |

ASan build:

```bash
make CONFIG=asan
ASAN_OPTIONS=detect_leaks=0 make CONFIG=asan test
```

Mesa/llvmpipe leaves some driver-side allocations behind, so leak sanitizer
usually needs `detect_leaks=0`; ASan/UBSan itself still applies.

## Environment variables

| Variable | Effect |
| --- | --- |
| `GLTEST_ASSETS` | Overrides the assets root (takes precedence over the compiled-in path) |
| `GLTEST_EGL_SURFACELESS=1` | Forces the EGL surfaceless + FBO path (useful for testing the fallback) |

Asset path resolution order: `$GLTEST_ASSETS` → the absolute `assets/` path
recorded at build time → `assets/` relative to the current directory. Re-run
`make` after moving the repository, or set `GLTEST_ASSETS`.

## Backends and limitations

- Window: GLX + X11, creates a 3.3 core context with double buffering.
- Offscreen: EGL. It first tries a pbuffer; if configuration or creation fails,
  it uses `EGL_KHR_surfaceless_context` and renders into an internal RGBA8 +
  depth24/stencil8 FBO.
- Offscreen tests need no `DISPLAY`. If EGL is unavailable at runtime, startup
  fails loudly instead of silently.
- GLAD is pinned to OpenGL 3.3 core. To use a newer version or extra extensions,
  regenerate `third_party/glad` (see `third_party/README.md`).
- The window backend currently maps only Esc / Space / R / S. Add more keys in
  `translate_key()` in `src/context.cpp`.
- Tests share one context and are isolated by the runner's state reset. If a
  test deliberately leaves an FBO/VAO bound, the reset restores the defaults.
- GLAD keeps one process-wide function table. Avoid creating multiple
  `Context` objects in one process (for example a window plus an offscreen
  context); one context per run is the safe choice.

## Troubleshooting

**The window does not open / `cannot open X display`**

Window mode needs a working X server (`echo $DISPLAY`). On a headless machine,
add `--headless`. Under WSLg, if `DISPLAY=:0` but `/tmp/.X11-unix/X0` is
missing, check the WSLg socket (usually under `/mnt/wslg/.X11-unix/`).

**EGL initialization failed**

Make sure a loadable `libEGL.so.1` exists, for example `libegl1` /
`libegl-mesa0`. Check with `ldconfig -p | grep libEGL`. NVIDIA drivers usually
ship their own EGL implementation.

**OpenGL version is too old**

Confirm that the driver or software renderer supports 3.3 core. Mesa llvmpipe
supports up to 4.5, so it is fine; very old drivers may need a Mesa update or a
different machine.

**Shaders are not found after moving the repository**

Run `make` again (the absolute path is recorded in a macro) or set
`GLTEST_ASSETS` to the new `assets/` directory.

**Neovim image rendering problems**

See [Viewing images in Neovim](#viewing-images-in-neovim-wsl-personal-setup)
above.

## Third-party code

- [GLAD](https://github.com/Dav1dde/glad) 2.0.8 generated OpenGL 3.3 core loader.
- [stb_image_write](https://github.com/nothings/stb) v1.19, used for PNG output.

See `third_party/README.md` for details.

## License

This project is released under the [MIT License](LICENSE). The vendored
third-party code keeps its own licenses, described in `third_party/README.md`.
