# Etch in 5 Minutes

This guide gets a native GPU desktop window, a pure C99 host, or an offscreen PNG test running with **Etch** in a few minutes.

---

## 1. Run the Built-In Showcases

After configuring and building Etch (see [README.md](../README.md#build--verify)), launch any of the three reference binaries:

```sh
# Consumer materials, Kawase vibrancy glass, Bezier curves & snap sheet
./build/etch_showcase

# Docking IDE workbench, node graph, 3D GPU viewport, HLSL editor & 1M-row trace table
./build/etch_studio

# Interactive widget, IME, BiDi, animation & GPU invariant specimen
./build/sandbox
```

Pass `--headless` to any example to render offscreen and verify invariants without opening a desktop window. Press **`F12`** inside an interactive window to inspect live frame timings, draw calls, and arena usage.

---

## 2. Create a C++20 Desktop App

Create a new folder with `CMakeLists.txt` and `main.cpp`:

### `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.24)
project(hello_etch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Either point to a sibling checkout via add_subdirectory, or use find_package(Etch 0.1 CONFIG REQUIRED)
add_subdirectory(../Etch etch_build)

add_executable(hello_etch main.cpp)
target_link_libraries(hello_etch PRIVATE Etch::etch)
if (MSVC)
    target_compile_options(hello_etch PRIVATE /utf-8)
endif ()
```

### `main.cpp`

```cpp
#include <etch/etch.h>
#include <SDL3/SDL.h>
#include <cstdio>

int main() {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;

    SDL_Window* window = etch::create_desktop_window(
        "Etch Quickstart", 760, 480, SDL_WINDOW_RESIZABLE);
    etch::Context* ctx = etch::create_context({.window = window});
    if (!ctx) return 1;

    bool dark_mode = true;
    int clicks = 0;
    char note[256] = "Try editing UTF-8 / 中文 text...";
    uint64_t prev_ns = SDL_GetTicksNS();

    for (bool running = true; running;) {
        SDL_Event ev;
        // Blocks at 0% CPU when idle; wakes automatically while springs/caret animate
        if (!etch::wait_events(ctx, &ev)) break;
        do {
            etch::process_event(ctx, ev);
            if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            }
        } while (SDL_PollEvent(&ev));
        if (!running) break;

        const uint64_t now_ns = SDL_GetTicksNS();
        const float dt = float(double(now_ns - prev_ns) / 1e9);
        prev_ns = now_ns;

        etch::begin_window_frame(ctx, window, dt);
        const etch::Theme& th = etch::theme(ctx);

        ETCH_BOX({
            .axis = etch::Axis::Col,
            .width = etch::Sizing::grow(),
            .height = etch::Sizing::grow(),
            .padding = etch::Padding::all(28),
            .gap = 16,
            .background = th.bg_canvas,
        }) {
            // Header row with title and theme toggle
            ETCH_BOX({
                .axis = etch::Axis::Row,
                .width = etch::Sizing::grow(),
                .align_y = etch::AlignY::Center,
                .justify = etch::Justify::SpaceBetween,
            }) {
                etch::text(etch::str_lit("Etch Desktop Quickstart"), {
                    .font_size_px = 22,
                    .font_id = etch::kFontSemiBold,
                });
                if (etch::button({
                    .id = etch::id("toggle-theme"),
                    .label = dark_mode ? etch::str_lit("Light Theme") : etch::str_lit("Dark Theme"),
                    .icon_id = etch::builtin_icon(ctx, etch::str_cstr(dark_mode ? "sun" : "moon")),
                    .variant = etch::ButtonVariant::Ghost,
                })) {
                    dark_mode = !dark_mode;
                    etch::set_theme(dark_mode ? etch::Theme::dark() : etch::Theme::light(), ctx);
                }
            }

            // Elevated surface card
            ETCH_BOX({
                .axis = etch::Axis::Col,
                .width = etch::Sizing::grow(),
                .padding = etch::Padding::all(20),
                .gap = 12,
                .background = th.bg_surface,
                .border_color = th.border_subtle,
                .border_width = 1.0f,
                .radius = etch::Corners::all(12),
                .continuous_corners = true,
                .elevation = etch::Elevation::Md,
            }) {
                etch::text_input({
                    .id = etch::id("note-input"),
                    .buffer = note,
                    .capacity = sizeof(note),
                    .placeholder = etch::str_lit("Type a note..."),
                });

                ETCH_BOX({.axis = etch::Axis::Row, .gap = 12, .align_y = etch::AlignY::Center}) {
                    if (etch::button({
                        .id = etch::id("click-btn"),
                        .label = etch::str_lit("Trigger Spring"),
                        .icon_id = etch::builtin_icon(ctx, etch::str_lit("zap")),
                        .variant = etch::ButtonVariant::Primary,
                    })) {
                        ++clicks;
                    }

                    char status[64];
                    std::snprintf(status, sizeof(status), "Clicks: %d", clicks);
                    // str_cstr marks transient stack text so Etch copies it onto the frame arena
                    etch::text(etch::str_cstr(status), {
                        .color = th.text_secondary,
                        .font_size_px = 13,
                    });
                }
            }
        }

        etch::end_window_frame(ctx);
        etch::render_window(ctx);
    }

    etch::destroy_context(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
```

### Key Mental Model (3 Rules)
1. **Immediate ergonomics, retained layout & state**: You emit UI in plain `if`/`for` control flow each frame; Etch solves 2-pass Flexbox/Grid layout, caches clean subtrees, and persists scroll/focus/selection/spring state by `etch::id(...)`.
2. **Lifetime of strings**: Static string literals (`etch::str_lit("...")`) are borrowed zero-copy. Dynamic or stack-formatted buffers (`etch::str_cstr(buf)`) are automatically copied onto the frame arena for deferred GPU drawing.
3. **Zero-CPU idle loop**: Always drive desktop loops with `etch::wait_events(ctx, &ev)` rather than an unthrottled `SDL_PollEvent` spin loop. Etch automatically switches between blocking sleep at rest and smooth vsync ticks while springs, carets, or shader surfaces are active.

---

## 3. Embed from Pure C99 (or Rust / Zig / Go FFI)

`<etch/etch_c.h>` exposes the complete engine using only `<stdbool.h>`, `<stddef.h>`, and `<stdint.h>`. Always initialize descriptors via their `*_default()` constructor so `struct_size` is populated for ABI compatibility:

```c
#include <etch/etch_c.h>

int main(void) {
    EtchContextDesc ctx_desc = etch_context_desc_default();
    ctx_desc.headless = true;
    EtchContext* ctx = etch_create_context(&ctx_desc);
    if (!ctx) return 1;

    EtchFrameDesc frame = etch_frame_desc_default();
    frame.viewport_w = 640;
    frame.viewport_h = 360;
    etch_begin_frame(ctx, &frame);

    EtchBoxDesc root = etch_box_desc_default();
    root.width = etch_sizing_grow(0.0f, 0.0f);
    root.height = etch_sizing_grow(0.0f, 0.0f);
    root.padding = etch_padding_all(24.0f);
    etch_begin_box(&root);

    EtchButtonDesc btn = etch_button_desc_default();
    btn.id = etch_id("hello-c99");
    btn.label = etch_str_cstr("Hello from Pure C99");
    btn.variant = ETCH_BUTTON_PRIMARY;
    (void)etch_button(&btn);

    etch_end_box();
    etch_end_frame(ctx);

    /* Optional: export offscreen frame when a GPU driver is available */
    (void)etch_render_headless_png(ctx, 640, 360, "quickstart_c99.png", etch_theme_dark().bg_canvas);

    etch_destroy_context(ctx);
    return 0;
}
```

---

## 4. Reuse an Unchanged Layout

Use `begin_cached_layout` inside a scroll box for a section
whose content changes infrequently. Etch keeps geometry, hitboxes, and
accessibility for the entire section and paints the visible boxes and text.
Use regular frame code around the scope for event handling and editable controls.

```cpp
if (etch::begin_cached_layout(etch::id("order-rows"), orders_revision)) {
    for (const Order& order : orders) {
        etch::begin_box({
            .id = order.id,
            .width = etch::Sizing::fixed(480),
            .height = etch::Sizing::fixed(28),
            .hover_background = hover_fill,
        });
        etch::text(etch::str_cstr(order.label));
        etch::end_box();
    }
    etch::end_cached_subtree();
}
```

Advance the revision when the declarations or their sizing constraints change.
Give independently changing groups separate scope IDs and revisions. Etch
Studio uses this pattern for each node's labels while the surrounding row
handles activation and selection.
For a filterable list, use each item's stable ID as its scope key and its
content revision as the cache revision. Iterate the selected IDs in display
order so items can move or temporarily disappear while the cache retains
their layout.
Hover colors update during painting. Editable controls and effects inside
a scope use ordinary layout. C99 callers can use `etch_begin_cached_layout`
and `etch_end_cached_subtree`.

## 5. Where to Go Next

- **Want declarative TypeScript/TSX with `< 2 ms` hot reload?** Use `inlay-dev init my-app && inlay-dev my-app` from the sibling [**Inlay**](../../Inlay/docs/QUICKSTART.md) repository.
- **Browse real production patterns**:
  - [examples/etch_showcase.cpp](../examples/etch_showcase.cpp) — custom titlebar, Kawase `BlurGlass`, `ShaderSurface`, Bezier plots, and flick-to-dismiss `Sheet`.
  - [examples/etch_studio.cpp](../examples/etch_studio.cpp) — 5-zone `DockSpace`, interactive node graph, `code_editor`, and virtualized million-row `Table`.
- **Read the API headers**: [include/etch/etch.h](../include/etch/etch.h) and [include/etch/etch_c.h](../include/etch/etch_c.h).
