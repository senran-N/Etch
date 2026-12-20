# Etch

Etch is an immediate-mode GPU UI engine for Windows, macOS, Linux, Android, and iOS. Build interfaces in C++20 or C99. For declarative TSX, hot reload and rich documents, use [Inlay](https://github.com/senran-N/Inlay).

Start with the [quickstart](docs/QUICKSTART.md). The examples include a control gallery in `sandbox`, a dockable editor in `etch_studio`, and a material preview in `etch_showcase`. The [WebGPU renderer](docs/WEB_RENDERER.md) is experimental.

## Hello Etch (C++20)

```cpp
#include <etch/etch.h>
#include <SDL3/SDL.h>
#include <cstdio>

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN;
#if !defined(__APPLE__)
    flags |= SDL_WINDOW_BORDERLESS;
#endif
    auto* win = etch::create_desktop_window("Notebook", 720, 460, flags);
    if (!win) return 1;
    auto* ctx = etch::create_context({.window = win});
    if (!ctx) return 1;
    etch::set_window_chrome({.enabled = true}, win);
    etch::set_desktop_window_min_size(win, 320, 200);
    bool first = true;
    unsigned count = 0;
    uint64_t prev = SDL_GetTicksNS();
    for (bool running = true; running;) {
        SDL_Event ev;
        // A tooltip deadline or an animation can wake us without a new event.
        if (!first && etch::wait_events(ctx, &ev)) {
            do {
                etch::process_event(ctx, ev);
                if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                    running = false;
            } while (SDL_PollEvent(&ev));
        }
        if (!running || (!first && !etch::needs_redraw(ctx))) continue;
        const uint64_t now = SDL_GetTicksNS();
        etch::begin_window_frame(ctx, win, float(double(now - prev) / 1e9));
        prev = now;
        const auto surface = etch::theme().bg_surface;
        ETCH_BOX({.axis = etch::Axis::Col, .width = etch::Sizing::grow(),
                  .height = etch::Sizing::grow(), .background = surface}) {
            if (etch::begin_title_bar({.background = surface, .show_bottom_border = false})) {
                etch::text("Notebook", {.font_size_px = 13, .font_id = etch::kFontMedium});
                etch::box({.width = etch::Sizing::grow()});
#if !defined(__APPLE__)
                etch::window_caption_buttons();
#endif
                etch::end_title_bar();
            }
            ETCH_BOX({.width = etch::Sizing::grow(), .padding = etch::Padding::all(24),
                      .gap = 12, .align_y = etch::AlignY::Center}) {
                const auto action = etch::id("add");
                if (etch::button({.id = action, .label = "Add", .variant = etch::ButtonVariant::Primary}))
                    ++count;
                etch::set_tooltip(action, etch::str_lit("Add another note"));
                char status[64];
                std::snprintf(status, sizeof(status), "Notes: %u", count);
                etch::text(etch::str_cstr(status));
            }
        }
        etch::end_window_frame(ctx);
        if (first && !SDL_ShowWindow(win)) break;
        first = false;
        const auto result = etch::render_window(ctx, surface);
        if (result == etch::WindowRenderResult::Failed) break;
        if (result == etch::WindowRenderResult::Skipped) etch::request_redraw(ctx);
    }
    etch::destroy_context(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
```

See [**docs/QUICKSTART.md**](docs/QUICKSTART.md) for pure C99 embedding (`<etch/etch_c.h>`), headless PNG rendering, and full `CMakeLists.txt` setup.

---

## Architecture Overview

A context owns GPU resources and shared caches. Each window has its own focus, input queue and widget state indexed by element ID. Frame allocations expire at the frame boundary. Keep application data in the host and use stable IDs for controls whose state should survive a redraw.

```mermaid
flowchart LR
    Host["Host App<br/>(C++20 / C99 / Inlay TSX)"] --> UI["Immediate UI & Controls<br/>(StateMap + Dirty-Subtree Cache)"]
    UI --> Layout["2-Pass Layout Engine<br/>(Flexbox / 2D Grid / Fixed & Sticky)"]
    UI --> Text["Text & Vector Shaping<br/>(HarfBuzz / BiDi / Emoji / Icons)"]
    Layout --> Hitbox["Inverse-Affine Hitbox Tree<br/>(Pointer / Drop / Titlebar / A11y)"]
    Layout --> Prims["Compact GPU Prim Stream<br/>+ Frame-Arena Aux Buffers"]
    Text --> Prims
    Prims --> Shaders["Focused GPU Micro-Shaders<br/>(Quad / Subpixel / Slug / Image / FX / Kawase)"]
    Shaders --> GPU["SDL3 GPU Backend<br/>(Direct3D 12 / Vulkan / Metal)"]
    Hitbox --> OS["Native Platform Bridges<br/>(UIA / NSAccessibility / AT-SPI2 / Android / iOS / AccessKit)"]
```

### Rendering and interaction

- Flex and grid layout share a hit-test tree with drag targets and custom window chrome. Tables use the same column sizing and resize logic for virtual rows and merged cells.
- HarfBuzz shapes text. Small axis-aligned glyphs use the hinted atlas. Scaled and rotated text, icons and paths use GPU curves. The editor handles bidirectional carets, grapheme boundaries and IME composition.
- A host can supply a video backend through `VideoBackendVTable`. Enable `ETCH_ENABLE_NATIVE_VIDEO` for Media Foundation, AVFoundation or GStreamer. Hiding a surface stops PCM reads and releases its audio queue.
- The accessibility tree feeds Windows UI Automation, macOS NSAccessibility, Linux AT-SPI2, Android, iOS and AccessKit.

## Build & Verify

Requires **CMake 3.24+**, a **C++20** compiler, **Ninja**, **SDL3 (3.4.0+)**, and **HarfBuzz**. Precompiled DXIL, SPIR-V, and Metal shader headers are checked in, so shader compilers are not required for normal builds.

### Windows (VS 2022 x64 Native Tools Command Prompt)

The Windows release workflow uses Etch's SDL SDK. Build it once and pass the
same `SDL3_DIR` to Etch and Inlay. Git applies the GPU changes to the verified
SDL source archive. For offline builds, pass `-DETCH_SDL_SOURCE=C:/path/to/SDL.tar.gz`
to the first CMake command. The archive must match the pinned SHA-256.

```bat
vcpkg install harfbuzz:x64-windows
cmake -S tools/windows-sdl3 -B .ci/windows-sdl3 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .ci/windows-sdl3 --parallel
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  -DSDL3_DIR="%CD%/.ci/windows-sdl3/install/cmake" ^
  -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake" ^
  -DVCPKG_TARGET_TRIPLET=x64-windows -DETCH_BUILD_EXAMPLES=ON -DETCH_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
build\etch_showcase.exe
```

The SDK reuses a compatible D3D12 probe device and grows the descriptor pool
with command-buffer demand. Vulkan balances loader references, grows memory
pages on demand and skips busy secondary-window images. Etch requests a linear
SDR swapchain and the window's preferred presentation mode at first claim. The
SDK selects supported settings before allocating render-target views. The
ordinary SDL configuration path also handles existing claims and promotion of
a secondary window to the main window.

To use an external SDL SDK, point `SDL3_DIR` to its CMake package instead. CMake caches this path;
reconfigure each build directory when switching SDKs.

On supported Windows D3D12 devices, the Etch SDK stores driver-produced graphics
pipeline blobs in `%LOCALAPPDATA%\Etch.D3D12`. An empty store still compiles
pipelines. Later processes can reuse matching entries after moving an application
or updating its executable. The cache key covers the adapter and driver, compiled
shaders, serialized root signature and rendering state. A miss, rejected blob,
unsupported layout or unwritable directory falls back to native creation. Debug
and custom Agility SDK sessions bypass the store. Set `ETCH_D3D12_CACHE_DIR` to an
existing absolute local directory to use a private store there, or `0` to disable
it. Cache files are local to the machine and are not part of an app bundle.

For offscreen batches, [borrow a device](docs/QUICKSTART.md) across fresh headless contexts with `etch_borrow_gpu_device`. The caller retains ownership.

### Linux (Debian / Ubuntu)

```sh
sudo apt-get install cmake ninja-build pkg-config libsdl3-dev libharfbuzz-dev fonts-dejavu-core
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DETCH_BUILD_EXAMPLES=ON -DETCH_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/etch_showcase
```

### macOS

```sh
brew install sdl3 harfbuzz ninja
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DETCH_BUILD_EXAMPLES=ON -DETCH_BUILD_TESTS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/etch_showcase
```

### Android and iOS

Cross-compile with the Android NDK toolchain or an iOS toolchain configured with
`CMAKE_SYSTEM_NAME=iOS`. Supply target builds of SDL3 and HarfBuzz through
`CMAKE_PREFIX_PATH`. Examples and tests default to off for cross-builds.
Android builds target API 24 or later. Android API 29 and later can also
enumerate system fonts through the NDK font iterator.

Create the window after SDL video initialization with `create_mobile_window`.
Use `window_safe_area_insets` and `window_keyboard_insets` for logical-pixel
insets. Etch tracks UIKit keyboard notifications and publishes its accessibility
tree to VoiceOver when OS accessibility is enabled.

Include `android/src/main/java/org/etch/EtchBridge.java` in the Android app and
call `EtchBridge.attachKeyboardInsets(activity)` on the UI thread after loading
the native library. Call `EtchBridge.registerMemoryCallbacks(application)` once
and `EtchBridge.installAccessibilityDelegate(surfaceView)` on the SDL surface
when OS accessibility is enabled. Applications with their own listeners can
forward insets in window pixels through `nativeSetKeyboardInsets` in top, right,
bottom, left order and memory warnings through `nativeNotifyLowMemory`.

---

## Consume with CMake

### Option A: `add_subdirectory`

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_app LANGUAGES C CXX)

add_subdirectory(external/Etch)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Etch::etch)
```

### Option B: Installed Package (`find_package`)

```sh
cmake --install build --prefix "$PWD/install"
```

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_app LANGUAGES C CXX)

find_package(Etch 0.3.1 CONFIG REQUIRED)
add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Etch::etch)
```

> [!NOTE]
> MSVC consumers on non-UTF-8 system locales should add `target_compile_options(my_app PRIVATE /utf-8)` when including `<etch/etch.h>`. Pure C99 targets link the same `Etch::etch` target and `#include <etch/etch_c.h>`.

---

## Documentation Map

| Document | Audience & Purpose |
|---|---|
| [docs/QUICKSTART.md](docs/QUICKSTART.md) | **5-Minute Quickstart**: C++20 window app, pure C99 FFI example, headless PNG export |
| [docs/MOBILE.md](docs/MOBILE.md) | **Mobile Guide (Android & Apple iOS/iPadOS)**: Vulkan 1.0/Metal setup, SDL3 callbacks, `EtchBridge.java`, VoiceOver/TalkBack |
| [include/etch/etch.h](include/etch/etch.h) / [etch_c.h](include/etch/etch_c.h) | Public C++20 and pure C99 API descriptors and functions |
| [docs/CONSUMER_UI_SPEC.md](docs/CONSUMER_UI_SPEC.md) | Layout, typography, iconography, and gesture physics specification |
| [CLAUDE.md](CLAUDE.md) & [AGENTS.md](AGENTS.md) | Architecture constitution, engineering invariants, and automated CI gates |
| [CHANGELOG.md](CHANGELOG.md) | Release history and `[Unreleased]` changes |

## License & Attribution

Etch is released under the [MIT License](LICENSE). Bundled third-party notices are documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and installed alongside CMake packages. After `find_package(Etch CONFIG)`, `Etch_NOTICE_FILES` lists the SDK notice files relative to `Etch_NOTICE_DIR`. Preserve those paths when copying the notices.

Slug curve evaluation is licensed under MIT or Apache-2.0 with public-domain patent dedication: **Slug shader code Copyright 2017 by Eric Lengyel.**
