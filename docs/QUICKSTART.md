# Etch quickstart

Run an example, build a C++20 desktop window, or draw a frame from C99.

---

## 1. Run the examples

On Windows, use the same `SDL3_DIR` for Etch, embedded consumers, and packaged applications.

Follow the [build instructions](../README.md), then run one of these examples:

```sh
# BlurGlass, Bezier curves, and a sheet with snap points
./build/etch_showcase

# Docking, a node graph, a 3D viewport, an HLSL editor, and a virtualized trace table
./build/etch_studio

# Widgets, text input, bidirectional text, and animation
./build/sandbox
```

Pass `--headless` to render offscreen. Press **F12** in an interactive window to inspect frame timings, draw calls, and arena usage.

### Text and controls

Use the display's pixel size and scale in `FrameDesc`. Leave pixel snapping on for UI. At rest, small horizontal text uses a phase-aware grayscale atlas. Windows requests DirectWrite grayscale coverage when available. Scaled, rotated, and moving runs use vector outlines. Keep the font and ID stable during hover. `set_font_fallback` takes priority over automatic sibling-weight selection.

- Use `type_metrics(TypeRole::Detail)` for a face, size, and line height.
- Use both colors from `tone_colors(theme(), Tone::Success)` together. `Color::contrast(foreground, opaque_background)` models linear-light compositing.
- Use `surface_style(theme(), Material::Floating)` for a fill, border, radius, rim, and elevation.
- Use `motion_recipe(MotionRole::Overlay)` with `presence`. Call `reveal_progress(slot_id, revision)` to animate replacement content in a stable slot.

C99 exposes `etch_type_metrics`, `etch_tone_colors`, `etch_color_contrast`, `etch_surface_style`, `etch_motion_recipe`, and `etch_reveal_progress`.

For a custom action, call `button_base(desc, box)` to get the label color and a themed `BoxDesc`. Apply layout overrides, then call `begin_box(box)`. Call `button_behavior(desc.id, desc.label, desc.disabled)` once for focus and activation. Draw the content and call `end_box()`. The C99 equivalents are `etch_button_base_init` and `etch_button_behavior`. Use `control_metrics(size, is_touch_density())` to size adjacent controls. Keep explicit sizes where needed.

### Tables

Set `TableColumnDesc::pin` to `-1` for the left edge, `1` for the right edge, or `0` for the scrolling body. Each band preserves source indices. After `begin_table`, call `table_reveal_cell(row, source_column)` when the current cell changes. C99 exposes `EtchTableColumnDesc.pin` and `etch_table_reveal_cell`. Rebuild clients after changes to column or trace layouts.

For wide tables, use `while (table_next_visible_column(&source))` throughout each row. Submit visible cells, frozen cells, and a small guard band. Index data by the returned source column. Keep the header and all track definitions. Stretch tracks and right-to-left tables use full iteration. Use the full iterator when you need every offscreen cell. The C99 function is `etch_table_next_visible_column`.

### Tracing and capture

Call `set_trace_enabled(ctx, true)` to include frame reasons, focus transitions, and state revisions in `trace_export_json`. Call `trace_cause` during an application callback, state write, or binding update. Each frame sample records counts and the latest identifiers. Etch combines pending reasons outside the frame as flags.

The C++ `set_trace_cause_sink` callback receives in-frame calls synchronously and in order. Avoid reentry. Detach the callback before freeing its user data. Pixel capture callbacks borrow mapped memory. Finish the callback before starting another capture, replacing the device, or destroying the context.

### Motion

When an interrupted `tween` returns to its previous target, it skips the entrance delay and shortens the duration to match the remaining distance. Use a spring to preserve velocity.

## 2. Create a C++20 desktop app

Create a folder next to the Etch checkout. Add `CMakeLists.txt` and `main.cpp` to it.

### `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.24)
project(hello_etch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# For an installed SDK, replace add_subdirectory with find_package(Etch 0.3.1 CONFIG REQUIRED).
add_subdirectory(../Etch etch_build)

add_executable(hello_etch main.cpp)
target_link_libraries(hello_etch PRIVATE Etch::etch)
if (MSVC)
    target_compile_options(hello_etch PRIVATE /utf-8)
endif ()
```

### `main.cpp`

The example opens a resizable notebook window. Click **Add** to increment the note count. The draggable title bar sits outside the padded content. On macOS, Etch keeps the native caption controls. Other desktops use `SDL_WINDOW_BORDERLESS` with `set_window_chrome`. Closing the window posts a window-close event.

Keep elevation, border width, padding, and ID constant during hover. Set `hover_background`, `hover_border_color`, `press_background`, and `press_border_color` on the box. Use `interaction_feedback(id)` to share hover and press progress with custom content. Call `set_tooltip` with nonempty text after the trigger each frame. Etch chooses the foreground against the tooltip background.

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

### Frame loop and lifetimes

1. Emit UI with `if` and `for` each frame. Etch runs two layout passes for Flexbox and Grid and caches unchanged subtrees. Use stable `etch::id(...)` values to preserve scroll, focus, selection, and spring state.
2. Use `etch::str_lit("...")` for static literals. Etch borrows the literal. Use `etch::str_cstr(buf)` for dynamic or stack buffers. Etch copies the text into the frame arena for deferred drawing.
3. Call `etch::wait_events(ctx, &ev)` before polling. It can return `false` when a tooltip or animation is due. Check `needs_redraw` even if no event arrived. This lets the loop sleep while idle.
4. Show the window before submitting its first frame. A hidden Vulkan window can have a layout without a drawable swapchain. Only `WindowRenderResult::Submitted` (C: `ETCH_WINDOW_RENDER_SUBMITTED`) means Etch queued a frame. The display may present it later.

---

## 3. Draw a frame from C99

Include `<etch/etch_c.h>`. Its only dependencies are `<stdbool.h>`, `<stddef.h>`, and `<stdint.h>`. Use the descriptor defaults to populate `struct_size`.

In ABI 3, `etch_box_desc_default()` is an inline helper. It calls `etch_box_desc_init(&d, (uint32_t)sizeof(d))`. Recompile clients that linked the old by-value export. For Rust, Zig, Go, or other FFI bindings, call `etch_box_desc_init` with a pointer and the size of your `EtchBoxDesc`.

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
    btn.label = etch_str_cstr("Hello from C99");
    btn.variant = ETCH_BUTTON_PRIMARY;
    (void)etch_button(&btn);
    etch_set_tooltip_text(btn.id, ETCH_STR_LIT("Run the action"));

    etch_end_box();
    etch_end_frame(ctx);

    /* Export the frame if a GPU driver is available. */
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

## 4. Reuse an unchanged layout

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

## 5. Edit numeric ranges

Use `SliderDesc.vertical` for a bottom-to-top track. Page Up and Page Down move by roughly one tenth of the interval. Supply `upper_value` alongside `value` for a two-thumb track, with distinct `lower_label` and `upper_label`. The endpoints cannot cross. Provide a pointer to a bool in `change_ended` to observe a one-frame commit after release or focus loss. The C99 descriptor exposes the same fields. Rebuild native consumers when updating the descriptor layout.

## 6. Examples and API references

- To use TypeScript and TSX, follow the [Inlay quickstart](../../Inlay/docs/QUICKSTART.md). Run `inlay-dev init my-app`, then `inlay-dev run my-app`.
- [etch_showcase.cpp](../examples/etch_showcase.cpp) uses a custom title bar, `BlurGlass`, `ShaderSurface`, Bezier plots, and a dismissible `Sheet`.
- [etch_studio.cpp](../examples/etch_studio.cpp) combines `DockSpace`, a node graph, `code_editor`, and a virtualized `Table`.
- See the [C++20 header](../include/etch/etch.h) and [C99 header](../include/etch/etch_c.h) for declarations.
