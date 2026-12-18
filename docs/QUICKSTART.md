# Etch in 5 Minutes

This guide gets a native GPU desktop window, a pure C99 host, or an offscreen PNG test running with **Etch** in a few minutes.

---

## 1. Run the Built-In Showcases

On Windows, use the same `SDL3_DIR` for Etch, embedded consumers and packaged applications. The [Windows build](../README.md#windows-vs-2022-x64-native-tools-command-prompt) shows how to build the shared SDK.

After configuring and building Etch (see [README.md](../README.md#build--verify)), launch any of the three reference binaries:

```sh
# Consumer materials, Kawase vibrancy glass, Bezier curves & snap sheet
./build/etch_showcase

# Docking IDE workbench, node graph, 3D GPU viewport, HLSL editor & 1M-row trace table
./build/etch_studio

# Interactive widget, IME, BiDi, animation & GPU invariant specimen
./build/sandbox
```

Use the display's actual pixel size and scale in `FrameDesc`. Leave pixel snapping on for UI. At rest, small horizontal text uses a phase-aware grayscale atlas. Windows requests DirectWrite grayscale coverage directly when available. Scaled, rotated and moving runs use vector outlines. Keep a stable font and ID during hover. For a host-specific fallback, `set_font_fallback` wins over automatic sibling-weight selection.

Resolve `type_metrics(TypeRole::Detail)` for a face, size and line height. Use both colors from `tone_colors(theme(), Tone::Success)` together, and choose a fill, border, radius, rim and elevation from `surface_style(theme(), Material::Floating)`. `Color::contrast(foreground, opaque_background)` models linear-light compositing. Use `motion_recipe(MotionRole::Overlay)` with `presence`; `reveal_progress(slot_id, revision)` animates replacement content in a stable slot. The C99 entry points are `etch_type_metrics`, `etch_tone_colors`, `etch_surface_style`, `etch_color_contrast`, `etch_motion_recipe` and `etch_reveal_progress`.

For custom actions, start from the native shell rather than rebuilding focus and keyboard behavior. Resolve `button_base(desc, box)` to get the label color and a themed BoxDesc, apply local layout overrides, call `begin_box(box)`, then `button_behavior(desc.id, desc.label, desc.disabled)` once, draw your content and `end_box()`. The C99 equivalents are `etch_button_base_init` and `etch_button_behavior`. Use `control_metrics(size, is_touch_density())` to size a row of fields and actions together, preserving explicit sizes where needed.

Pass `--headless` to any example to render offscreen and verify invariants without opening a desktop window. Press **`F12`** inside an interactive window to inspect live frame timings, draw calls, and arena usage.

---

Set `TableColumnDesc::pin` to -1 on the left, 1 on the right or 0 for the scrolling body. Column definitions retain their source indices within each band. After `begin_table`, call `table_reveal_cell(row, source_column)` when the current cell changes. The C99 equivalents are `EtchTableColumnDesc.pin` and `etch_table_reveal_cell`. Recompile clients after updating the column and trace structures.

Enable `set_trace_enabled(ctx,true)` to record per-frame reasons, focus transitions and state revision in `trace_export_json`. Call `trace_cause` while processing an application callback, state write or binding patch. The optional C++ `set_trace_cause_sink` observes ordered in-frame calls synchronously. Avoid reentry and detach the sink before freeing its user data. The frame sample summarizes counts and the most recent identifiers. Pending reasons outside the frame are aggregated as flags.

For wide tables use `while (table_next_visible_column(&source))` inside each row to submit only visible body content, frozen cells and a small guard band. Index your data by the returned source column. Use this iterator consistently throughout a row; keep the header and all track definitions. Stretch tracks and RTL use full iteration. C99 exposes `etch_table_next_visible_column`. The existing full iterator is available for applications that need every offscreen cell.

An interrupted `tween` returning to its previous target skips its entrance delay and shortens the duration to match remaining distance. Use a spring for continuous velocity. Pixel callbacks borrow mapped memory. Finish the callback before starting another capture, replacing the device or destroying the context.

## 2. Create a C++20 Desktop App

Create a new folder with `CMakeLists.txt` and `main.cpp`:

### `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.24)
project(hello_etch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Either point to a sibling checkout via add_subdirectory, or use find_package(Etch 0.3 CONFIG REQUIRED)
add_subdirectory(../Etch etch_build)

add_executable(hello_etch main.cpp)
target_link_libraries(hello_etch PRIVATE Etch::etch)
if (MSVC)
    target_compile_options(hello_etch PRIVATE /utf-8)
endif ()
```

### `main.cpp`

The desktop example uses a draggable, resizable title bar with platform caption controls. Keep it outside the padded content. On macOS Etch retains native traffic lights. Other desktops use `SDL_WINDOW_BORDERLESS` with `set_window_chrome`. The close action posts the usual window-close event.

For hover feedback leave elevation, border width, padding and ID constant. Set `hover_background`, `hover_border_color`, `press_background` and `press_border_color` on the box. Use `interaction_feedback(id)` for custom content: it shares the same hover and press progress, including when the pointer reverses direction. Call `set_tooltip` every frame after the trigger. Use nonempty text. Its foreground is selected against the tooltip surface, independently of the page.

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
        if (!etch::render_window(ctx, surface)) break;
        if (first) {
            if (!SDL_ShowWindow(win)) break;
            first = false;
            etch::request_redraw(ctx);
        }
    }
    etch::destroy_context(ctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
```

### Key Mental Model (3 Rules)
1. **Immediate ergonomics, retained layout & state**: You emit UI in plain `if`/`for` control flow each frame; Etch solves 2-pass Flexbox/Grid layout, caches clean subtrees, and persists scroll/focus/selection/spring state by `etch::id(...)`.
2. **Lifetime of strings**: Static string literals (`etch::str_lit("...")`) are borrowed zero-copy. Dynamic or stack-formatted buffers (`etch::str_cstr(buf)`) are automatically copied onto the frame arena for deferred GPU drawing.
3. **Event-driven idle loop**: A false result from `wait_events` may mean animation or tooltip work is due. Check `needs_redraw` independently of event delivery. Always drive desktop loops with `etch::wait_events(ctx, &ev)` rather than an unthrottled `SDL_PollEvent` spin loop. Etch automatically switches between blocking sleep at rest and smooth vsync ticks while springs, carets, or shader surfaces are active.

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
    etch_set_tooltip_text(btn.id, ETCH_STR_LIT("Run the action"));

    etch_end_box();
    etch_end_frame(ctx);

    /* Optional: export offscreen frame when a GPU driver is available */
    (void)etch_render_headless_png(ctx, 640, 360, "quickstart_c99.png", etch_theme_dark().bg_canvas);

    etch_destroy_context(ctx);
    return 0;
}
```

For a batch of independent headless views, initialize SDL video once. Create an
owner context and obtain its device with `etch_gpu_device(owner)`. Call
`etch_borrow_gpu_device(view, device)` on each new headless context before GPU
use. Each view keeps its own UI state, fonts, textures, samplers and trace.
Destroy all views before recreating or destroying the owner. A borrowed device
cannot be recreated by a view. This avoids a new device per view, but each view
still waits for submitted GPU work when it is destroyed.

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

### Editing numeric ranges

Use `SliderDesc.vertical` for a bottom-to-top track. Page Up and Page Down move by roughly one tenth of the interval. Supply `upper_value` alongside `value` for a two-thumb track, with distinct `lower_label` and `upper_label`. The endpoints cannot cross. Provide a pointer to a bool in `change_ended` to observe a one-frame commit after release or focus loss. The C99 descriptor exposes the same fields. Rebuild native consumers when updating the descriptor layout.

## 5. Where to Go Next

- **Want declarative TypeScript/TSX with `< 2 ms` hot reload?** Use `inlay-dev init my-app && inlay-dev my-app` from the sibling [**Inlay**](../../Inlay/docs/QUICKSTART.md) repository.
- **Browse real production patterns**:
  - [examples/etch_showcase.cpp](../examples/etch_showcase.cpp) — custom titlebar, Kawase `BlurGlass`, `ShaderSurface`, Bezier plots, and flick-to-dismiss `Sheet`.
  - [examples/etch_studio.cpp](../examples/etch_studio.cpp) — 5-zone `DockSpace`, interactive node graph, `code_editor`, and virtualized million-row `Table`.
- **Read the API headers**: [include/etch/etch.h](../include/etch/etch.h) and [include/etch/etch_c.h](../include/etch/etch_c.h).
