# gltest

[English](README.md) | [简体中文](README.zh-CN.md)

[![CI](https://github.com/Xiang196/test-opengl-code/actions/workflows/ci.yml/badge.svg)](https://github.com/Xiang196/test-opengl-code/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)

一个自包含的 C++ / OpenGL 3.3 实验与测试工作区，使用 **GNU Make** 构建。

它适合用来：

- 快速写一个 OpenGL 小示例，窗口显示 + 热重载着色器；
- 在无显示器 / CI / WSL 里跑离屏 OpenGL 测试；
- 写像素级断言，验证清屏、绘制、纹理、FBO 是否符合预期；
- 把某一帧渲染成 PNG，做截图比对。

<p align="center">
  <img src="docs/screenshots/triangle.png" alt="Rotating triangle 示例" width="48%">
  <img src="docs/screenshots/plasma.png" alt="全屏 plasma 着色器" width="48%">
</p>

```bash
make          # 构建示例和测试
make test     # 无窗口运行全部测试
make run      # 构建并运行最近修改的示例
make screenshots
```

## 特性

- 只用系统自带的 `libGL` / X11，不依赖 GLFW、GLEW、GLM 或 EGL 开发包。
- GLAD 提供 OpenGL 3.3 core 入口（含 KHR_debug 等少量扩展），已随仓库提供。
- 窗口后端使用 GLX；离屏后端使用 EGL，优先 pbuffer，失败时自动退化为
  surfaceless context + 自建 FBO。
- 测试框架极简但够用：无外部依赖、自动注册、按用例重置 GL 状态、捕获遗留的
  GL error。
- 示例支持 `--headless --frames N --screenshot out.png`，方便自动化。
- `make run` 会自动构建并运行最近修改的示例。
- 编辑着色器文件后自动重新编译；编译失败时保留旧 program 并打印错误。
- 提供 `CONFIG=asan` 的 ASan/UBSan 构建。
- 项目源码只使用 ASCII 字符，可用 `make check-ascii` 检查。

## 依赖

Ubuntu / Debian：

```bash
sudo apt install build-essential libgl1-mesa-dev libx11-dev
```

EGL 只在**运行时**通过 `dlopen("libEGL.so.1")` 加载，通常随 Mesa 一起安装
（`libegl1` / `libegl-mesa0`），不需要 `libegl-dev`。没有显示器也可以跑测试。

要求：

- 支持 C++17 的编译器（GCC 9+ / Clang 10+）；
- GNU Make；
- 驱动支持 OpenGL 3.3 core。Mesa 的 llvmpipe 软件渲染同样可以。

## 快速开始

```bash
make                  # 构建到 build/debug
make test             # 12 个测试，不需要 DISPLAY
make run              # 构建并运行最近修改的示例
make run EXAMPLE=plasma   # 固定运行某个示例
```

`make run` 会根据 `examples/*.cpp` 的文件修改时间（mtime）自动选择最新的
示例，因此编辑完 `examples/foo.cpp` 后直接 `make run` 即可。要固定运行某个
示例，用 `EXAMPLE=<name>`。

无头渲染截图（不需要窗口系统）：

```bash
./build/debug/bin/triangle --headless --frames 30 --screenshot triangle.png
./build/debug/bin/plasma   --headless --frames 60 --screenshot plasma.png
# 或一次生成两张
make screenshots      # 输出到 build/debug/screenshots/
```

`--frames N` 会固定推进动画时间（无头模式下每帧 1/60 秒），因此同样的
参数会得到确定性的画面。

窗口模式快捷键：

| 键 | 功能 |
| --- | --- |
| `R` | 重新加载着色器 |
| `S` | 保存当前帧截图（默认 `triangle.png` / `plasma.png`，或用 `--screenshot` 指定） |
| `Space` | 暂停/继续（仅 plasma） |
| `Esc` | 退出 |

编辑 `assets/shaders/*.vert` / `*.frag` 并保存，示例会在约半秒内自动重载。

## 在 Neovim 里看图（WSL 个人方案）

这是我在 WSL 里用 Neovim 看图片（PNG 截图、Markdown 内嵌图片等）的方案：
使用 [3rd/image.nvim](https://github.com/3rd/image.nvim) 的 Sixel 后端。
Snacks.nvim 自带图片渲染，会和 image.nvim 抢同一块终端区域，所以把它的
image 模块关掉。

前提：

- 终端支持 Sixel。Windows 上 Windows Terminal 1.22+ 可用，WezTerm、foot
  等支持 Sixel 的终端也可以。必须是承载 WSL / Neovim 的那个终端支持
  Sixel；WSLg 本身不会给终端增加 Sixel 能力。
- WSL 里装有 Neovim 和 lazy.nvim。
- WSL 里装有 ImageMagick 和 libsixel 工具。

### 1. 安装系统依赖

```bash
sudo apt update
sudo apt install imagemagick libsixel-bin
```

先在终端里确认 ImageMagick 能输出 Sixel，再去改 Neovim：

```bash
magick -list format | grep -i sixel   # ImageMagick 7；ImageMagick 6 用 `convert`
img2sixel --version
```

`img2sixel docs/screenshots/triangle.png` 应该直接在终端里画出图片。如果输出
乱码或什么也没有，问题在终端，不在 Neovim。

### 2. 添加 lazy.nvim 插件配置

新建 `~/.config/nvim/lua/plugins/image.lua`（LazyVim 会自动加载
`lua/plugins/` 下的每个文件；如果你的配置从别的目录 import 插件 spec，
把文件放到对应目录即可）：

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

各项含义：

- `folke/snacks.nvim` 的 `image.enabled = false` 只关闭 Snacks 的图片模块，
  picker、terminal、通知等其他功能不受影响。
- `build = false` 阻止 image.nvim 去编译可选的 `magick` Lua rock；这里用
  `magick_cli`，直接调用 ImageMagick 命令行。
- `backend = "sixel"` 选择 Sixel 渲染后端，适配 Windows Terminal 等终端。
- `processor = "magick_cli"` 使用 `magick` / `convert` 命令行做缩放和格式转换。

LazyVim `import` 的是 `lua/plugins/`，不是 Neovim 运行时的 `plugin/` 目录。
`plugin/` 下的文件会在启动时被 source，但 `return` 的值会被忽略，不能用来
安装或配置插件。

### 3. 重启并测试

重启 Neovim，让 lazy.nvim 安装插件（`:Lazy sync`，或重启后在 `:Lazy` 里确认
插件已加载）。然后打开一张截图：

```bash
nvim docs/screenshots/triangle.png
```

PNG 应该会内联显示。Markdown 文件里的 `![alt](path)` 图片由 markdown 集成
渲染（需要安装 tree-sitter 的 markdown parser；用你所用的 nvim-treesitter
版本对应的安装命令，例如经典分支的
`:TSInstall markdown markdown_inline`）。`:ImageReport` 可以列出 image.nvim
当前管理的图片。

排查：

- **`img2sixel` 正常，但 Neovim 里没有图。** 确认 Neovim 运行在同一个终端里，
  `:Lazy` 中 image.nvim 已加载，`:messages` 里没有 `ImageMagick not found`
  或后端错误。
- **在 tmux 里。** 需要 tmux 3.3+，并设置 `set -g allow-passthrough on`；
  `set -g visual-activity off` 和 `set -o focus-events on` 也会有帮助。
- **Markdown 图片不显示。** 用 nvim-treesitter 安装 parser
  （经典分支：`:TSInstall markdown markdown_inline`）。
- **Sixel 图片滚动后消失，或只在第一屏显示。** 这是终端级 Sixel 的固有限制。
  减小图片尺寸，或使用 `only_render_image_at_cursor = true` 和
  `only_render_image_at_cursor_mode = "popup"`，可以减少干扰。
- **Windows Terminal 不显示。** 升级到 Windows Terminal 1.22 或更新版本
  （[release notes](https://github.com/microsoft/terminal/releases/tag/v1.22.10352.0)）。
  不是所有终端都支持 Sixel（例如部分版本的 VS Code 内置终端）。
- **ImageMagick 没有 Sixel delegate。** `magick -list format | grep -i sixel`
  应能看到 `SIXEL rw-`。如果没有，安装 Ubuntu 的 `imagemagick` 和
  `libsixel-bin`，或使用带 libsixel 的 ImageMagick 重新编译。

## 目录结构

```text
.
├── .github/workflows/ci.yml   # GitHub Actions：构建、ASCII 检查、无头测试
├── assets/shaders/            # 示例用的 GLSL
├── docs/screenshots/          # README 截图
├── examples/
│   ├── triangle.cpp           # 顶点缓冲 + rotate + 热重载
│   └── plasma.cpp             # 全屏 fragment shader + 暂停 + 热重载
├── include/gltest/
│   ├── app.hpp                # 示例命令行参数 / asset_path
│   ├── context.hpp            # 窗口 / 离屏 GL context
│   ├── fullscreen.hpp         # 全屏三角形 VAO
│   ├── gl.hpp                 # GL error / KHR_debug 辅助
│   ├── image.hpp              # framebuffer 读回、PNG 输出
│   ├── shader.hpp             # Program 编译 / uniform
│   └── test.hpp               # 测试注册与断言宏
├── src/                       # 库实现 + 测试 runner
├── tests/                     # 测试源码，链接成单个 gltest_tests
├── third_party/               # vendored GLAD 2.0.8 / stb_image_write 1.19
├── LICENSE
├── README.md                  # 英文（默认）
└── README.zh-CN.md            # 中文
```

## 添加示例

在 `examples/` 里新建 `.cpp`，Makefile 会自动发现并生成
`build/<config>/bin/<name>`：

```bash
cp examples/triangle.cpp examples/my_demo.cpp   # 然后改代码
make
make run              # 自动选中刚修改的 my_demo.cpp
make run EXAMPLE=my_demo   # 或显式指定
```

一个最小窗口程序：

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

注意：GL 资源（`Program`、VAO/VBO 等）必须比 `Context` 先销毁。通常把
`Context` 声明在所有 GL 对象之前即可。

## 添加测试

在 `tests/` 里新建 `.cpp`，同样会被自动发现。所有测试文件会链接成
`build/<config>/bin/gltest_tests` 并共享一个离屏 context：

```cpp
#include <gltest/test.hpp>

GLTEST_TEST(math, one_plus_one) {
    GLTEST_CHECK_EQ(1 + 1, 2);
    GLTEST_CHECK_NEAR(0.1 + 0.2, 0.3, 1e-9);
}
```

运行：

```bash
make test
make test TESTOPTS="--filter=draw"       # 只跑名字包含 draw 的用例
./build/debug/bin/gltest_tests --list
./build/debug/bin/gltest_tests --filter=draw --width=512 --height=512 -v
```

测试 runner 在每个用例前会：

- 绑定默认 framebuffer 并设置 viewport；
- 解绑 VAO / program / buffer / texture；
- 关闭 blend、depth、stencil、scissor、cull；
- 清空颜色/深度/模板并清空 GL error 队列。

用例结束后若仍有 GL error，会自动判失败。

常用断言：

| 宏 | 说明 |
| --- | --- |
| `GLTEST_CHECK(expr)` | 失败后继续执行 |
| `GLTEST_REQUIRE(expr)` | 失败后中止当前用例 |
| `GLTEST_CHECK_EQ(a, b)` | 相等，失败时打印两侧的值 |
| `GLTEST_CHECK_NEAR(a, b, eps)` | 浮点近似 |
| `GLTEST_CHECK_PIXEL(x, y, r, g, b, a, tol)` | 读取当前 read framebuffer 的一个像素（GL 坐标，原点左下） |
| `GLTEST_CHECK_GL_NO_ERROR()` | 清空并检查 GL error 队列 |

## 库 API 速览

### Context

```cpp
gltest::ContextOptions options;
options.width = 1280;
options.height = 720;
auto window = gltest::Context::create_window(options);
auto offscreen = gltest::Context::create_offscreen(options);
```

- `info()`：backend（GLX/EGL）、GL version、renderer、GLSL version。
- `bind_default_framebuffer()`：绑定正确的 framebuffer（窗口为 0，surfaceless
  EGL 为内部 FBO），设置 read buffer 与 viewport。
- `save_screenshot(path)`：保存当前默认目标为 PNG。
- `poll_events()` / `should_close()` / `set_key_callback()`：窗口事件。
- `is_offscreen()`、`width()`、`height()`。

### Program

```cpp
gltest::Program program;
std::string log;
if (!program.build_from_files("a.vert", "a.frag", &log)) { /* 打印 log */ }
program.use();
program.set_uniform("u_time", 1.0f);
program.set_uniform("u_resolution", 800.0f, 600.0f);
```

`build()` / `build_from_files()` 是事务性的：失败时保留旧 program，并返回
`false`，非常适合热重载。所有 uniform setter 对不存在的 uniform 都是 no-op。

### 其他

- `gltest::FullscreenTriangle`：无需 VBO 的全屏三角形，配合 `gl_VertexID`。
- `gltest::read_framebuffer(w, h)`：读回 RGBA8，自动翻转为左上原点。
- `gltest::save_png(image, path)`：写 PNG，自动创建父目录。
- `gltest::asset_path("shaders/x.frag")`：解析资源路径。
- `gltest::install_debug_callback()`：启用 KHR_debug 消息（示例传 `--debug-gl`）。
- `gltest::check_gl_error("where")`：排空并打印错误，返回是否出错。

## Makefile 目标

| 目标 | 说明 |
| --- | --- |
| `make` / `make all` | 构建所有示例与测试 |
| `make run [EXAMPLE=...] [ARGS="..."]` | 构建并运行最近修改的示例（或 `EXAMPLE=...`） |
| `make test [TESTOPTS="..."]` | 构建并运行所有测试 |
| `make screenshots` | 无头生成示例截图 |
| `make list` | 列出示例与测试 |
| `make info` | 显示构建配置 |
| `make check-ascii` | 源码含非 ASCII 字符时失败 |
| `make clean` | 删除整个 `build/` |
| `make clean-config` | 只删除当前 CONFIG 的产物 |
| `make format` | 用 clang-format 格式化源码（需要安装） |
| `make help` | 帮助 |

变量：

| 变量 | 默认 | 说明 |
| --- | --- | --- |
| `CONFIG` | `debug` | `debug` / `release` / `asan` |
| `BUILD_ROOT` | `build` | 产物根目录，实际路径为 `$(BUILD_ROOT)/$(CONFIG)` |
| `EXAMPLE` | 最近修改 | `make run` 使用的示例，默认取 `examples/*.cpp` 中最近修改的文件 |
| `ARGS` | 空 | 传给示例的参数 |
| `TESTOPTS` | 空 | 传给测试 runner 的参数 |
| `WARNINGS_AS_ERRORS` | `0` | 设为 `1` 时加 `-Werror` |

ASan 构建：

```bash
make CONFIG=asan
ASAN_OPTIONS=detect_leaks=0 make CONFIG=asan test
```

Mesa/llvmpipe 会留下一些驱动侧的分配，跑 leak sanitizer 时通常需要
`detect_leaks=0`；ASan/UBSan 本身仍然生效。

## 环境变量

| 变量 | 作用 |
| --- | --- |
| `GLTEST_ASSETS` | 覆盖 assets 根目录（优先于编译时路径） |
| `GLTEST_EGL_SURFACELESS=1` | 强制 EGL 使用 surfaceless + FBO 路径（便于测试退化分支） |

资源路径解析顺序：`$GLTEST_ASSETS` → 构建时记录的绝对 `assets/` →
当前目录下的 `assets/`。所以移动仓库后建议重新 `make`，或设置
`GLTEST_ASSETS`。

## 后端与限制

- 窗口：GLX + X11，创建 3.3 core context，双缓冲。
- 离屏：EGL。先尝试 pbuffer；配置/创建失败时用
  `EGL_KHR_surfaceless_context` 创建无 surface context，并渲染到内部
  RGBA8 + depth24/stencil8 FBO。
- 离屏测试不需要 `DISPLAY`。没有 EGL 运行时会直接报错，不会静默失败。
- GLAD 固定为 OpenGL 3.3 core；需要更高版本/额外扩展时，重新生成
  `third_party/glad`（见 `third_party/README.md`）。
- 窗口事件的键位映射目前只有 Esc / Space / R / S，需要更多按键时改
  `src/context.cpp` 里的 `translate_key()`。
- 测试用例共享同一个 context，测试之间通过 runner 的状态重置隔离；
  如果用例故意留下 FBO/VAO 等绑定，重置会帮你恢复。
- GLAD 只有一份进程级的函数表，不建议同一进程里同时创建多个
  `Context`（例如窗口 + 离屏）；一次运行一个 context 最稳妥。

## 常见问题

**打不开窗口 / `cannot open X display`**

窗口模式需要可用的 X server（`echo $DISPLAY`）。没有显示器时加
`--headless`。在 WSLg 下如果 `DISPLAY=:0` 但 `/tmp/.X11-unix/X0` 不存在，
可以检查 WSLg 的 socket（通常在 `/mnt/wslg/.X11-unix/`）。

**EGL initialization failed**

需要系统里有可加载的 `libEGL.so.1`，例如 `libegl1` / `libegl-mesa0`。
可用 `ldconfig -p | grep libEGL` 确认。英伟达驱动一般也自带 EGL。

**OpenGL 版本不够**

确认驱动/软件渲染支持 3.3 core。Mesa llvmpipe 支持到 4.5，没问题；非常
老的驱动会失败，需要更新 Mesa 或换机器。

**修改仓库位置后找不到着色器**

重新 `make`（宏里记录了绝对路径），或者设置 `GLTEST_ASSETS` 指向新的
`assets/` 目录。

**Neovim 里图片显示异常**

见上文的[在 Neovim 里看图](#在-neovim-里看图wsl-个人方案)一节。

## 第三方代码

- [GLAD](https://github.com/Dav1dde/glad) 2.0.8 生成的 OpenGL 3.3 core loader。
- [stb_image_write](https://github.com/nothings/stb) v1.19，用于 PNG 输出。

详见 `third_party/README.md`。

## 许可证

本项目使用 [MIT License](LICENSE)。`third_party/` 中的第三方代码保留各自
许可证，详见 `third_party/README.md`。
