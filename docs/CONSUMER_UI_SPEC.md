# Etch UI kernel specification

The public headers are [etch.h](../include/etch/etch.h) and [etch_c.h](../include/etch/etch_c.h). Both define `ETCH_ABI_VERSION` as `2`.
See the [Inlay authoring specification](../../Inlay/docs/CONSUMER_UI_AUTHORING_SPEC.md) for TSX bindings.

---

## 1. Scope and constraints

Etch provides layout, text, icons, theme colors, and motion for native hosts and Inlay. Its GPU renderer supports Oklab gradients, layered and inset shadows, Kawase `BlurGlass`, continuous corners, and Slug quadratic Beziers.

- Keep exceptions, RTTI, and virtual widget trees out of the C++20 core. Use `etch::Arena` for frame temporaries. Keep shared C++20 and C99 APIs in sync. The C header uses only `<stdbool.h>`, `<stddef.h>`, and `<stdint.h>`. Use `struct_size` for versioned descriptors. Follow the [release rules](../AGENTS.md) for version changes.
- Keep `etch::Prim` at 64 bytes with `alignas(16)`. Use the memory and draw-call budgets in the regression tests. Let idle hosts wait for events or scheduled work.
- Keep layout immediate-mode. Leave retained document trees and CSS selector matching to higher layers.

---

## 2. Absolute positioning relative to a parent

### 2.1 When to use insets

Use `AttachTo`, `Anchor`, and `floating_offset` for tooltips and popovers anchored to an element. Use `PositionMode::Absolute` for these cases:
- Stretch a gradient or scrim across the parent with zero insets on all sides.
- Pin a badge or close button to the top right with equal top and right insets.
- Set the left, right, and bottom insets to zero for a full-width bottom toolbar or fade mask.

### 2.2 C++20 and C99 descriptors

`BoxDesc` and `EtchBoxDesc` expose `position_mode` and `insets`. In C, `etch_box_desc_default()` is an inline helper that calls `etch_box_desc_init(&d, (uint32_t)sizeof(d))`. FFI callers pass the descriptor pointer and size to `etch_box_desc_init`. Rebuild clients that reference the removed by-value `etch_box_desc_default` export.

```c
typedef enum EtchPositionMode {
    ETCH_POSITION_FLOW     = 0, /* Default normal Flex/Grid participation */
    ETCH_POSITION_ABSOLUTE = 1, /* Out-of-flow, positioned against parent border-box */
    ETCH_POSITION_FIXED    = 2, /* Viewport-relative fixed positioning, unaffected by ancestor scroll */
    ETCH_POSITION_STICKY   = 3  /* In-flow, clamped within nearest scroll container & parent bounds */
} EtchPositionMode;

typedef enum EtchInsetFlags {
    ETCH_INSET_NONE   = 0u,
    ETCH_INSET_LEFT   = 1u << 0,
    ETCH_INSET_TOP    = 1u << 1,
    ETCH_INSET_RIGHT  = 1u << 2,
    ETCH_INSET_BOTTOM = 1u << 3,
    ETCH_INSET_ALL    = 0x0Fu
} EtchInsetFlags;

typedef struct EtchInsets {
    float left;
    float top;
    float right;
    float bottom;
    uint8_t mask; /* Bitmask of EtchInsetFlags */
} EtchInsets;
```

Use these C helpers in `<etch/etch_c.h>`:
- `etch_insets_all(float px)` (`mask = ETCH_INSET_ALL`)
- `etch_insets_trbl(float top, float right, float bottom, float left, uint8_t mask)`

### 2.3 Layout and hit testing in `src/etch_layout_engine.cpp`

1. Exclude `ETCH_POSITION_ABSOLUTE` children from Flex and Grid sizing, line wrapping, gap counts, and `SizingKind::Fit` measurements.
2. Stretch a nonfixed dimension when both opposing insets are set.
   - Horizontal:
     - If the left and right flags are set and `width.kind != ETCH_SIZING_FIXED`, use `max(0.0f, parent_rect.w - insets.left - insets.right)`. Clamp the result to the width limits.
     - With only `ETCH_INSET_LEFT`, use `x = parent_rect.x + insets.left`.
     - With only `ETCH_INSET_RIGHT`, use `x = parent_rect.x + parent_rect.w - resolved_w - insets.right`.
     - With neither flag, use `x = parent_rect.x + parent_padding.left`.
   - For the vertical axis, apply the same rules to `ETCH_INSET_TOP`, `ETCH_INSET_BOTTOM`, `parent_rect.h`, and `height`.
3. Apply clipping, scrolling, and stacking rules.
   - Absolute children respect the parent's `clip_children` and the inverse 2×3 transform for hit testing. By default, the parent's `scroll_offset` does not move them. Set `absolute_scrolls_with_parent` to move them with the scroll offset and include them in scroll bounds.
   - `ETCH_POSITION_FIXED` positions a floating root against the viewport. Ancestor scroll offsets and scroll clips do not apply.
   - `ETCH_POSITION_STICKY` stays in flow. It clamps to the nearest scrolling ancestor's insets within its parent and paints above non-sticky siblings.
   - Use `z_index` for paint order. Hit-test in reverse paint order.
4. If any Flex sibling sets `flex_grow > 0`, distribute free space in proportion to the weights. If all weights are zero, use the `Sizing::grow()` distribution.

---

## 3. Baseline alignment

### 3.1 Mixed text sizes

Centering boxes can misalign text on a row. Align the first baselines to pair a large price with a smaller billing period or a label with an input.

### 3.2 C++20 and C99 values

Set `align_y` on the row or `align_self` on an individual child:
- `AlignY::Baseline = 3` (`ETCH_ALIGN_Y_BASELINE = 3`)
- `AlignSelf::Baseline = 5` (`ETCH_ALIGN_SELF_BASELINE = 5`)

### 3.3 Baseline calculation

1. Measure `first_baseline_px` from the top of the border box. A negative value means no baseline is available.
   - Use the first line's font metrics for text. If the text has no supplied baseline, use `0.8f * height`.
   - A control can supply `intrinsic_baseline_px` to account for padding and text position.
   - A row uses its top padding plus the largest ascent among baseline-aligned children on the first line. Otherwise it takes the first available baseline on that line.
   - A column propagates the first available child baseline with the child's vertical offset.
   - For a non-text item without a baseline, use the bottom edge of the box.
2. Align each Flex row line independently.
   - Include children with `align_self == Baseline` and those with `align_self == Auto` when the parent uses `align_y == Baseline`.
   - Compute `max_ascent = max_i(margin.top + item_i.first_baseline_px)` and `max_descent = max_i(margin.bottom + item_i.h - item_i.first_baseline_px)` using the effective baselines.
   - Set `line_h = max(line_h, max_ascent + max_descent)`.
   - Position each participating item at `item_i.y = line_y + max_ascent - item_i.first_baseline_px`.

---

## 4. System fonts and weights

### 4.1 Font roles

`src/etch_slug.cpp` resolves regular, medium, semibold, and bold faces. A variable font can distinguish weights 500 and 600 even when the system lacks separate files for those weights.

### 4.2 Font lookup

1. Windows
   - Without a custom sans path, probe `SegUIVar.ttf` first.
     - Set the variable axes on `kFontSans` when available. Clamp the target optical size of `12.0f` to the supported range. Use these weights:
       - `kFontSans`: default Regular (`400`)
       - `kFontMedium`: `wght = 500.0f`
       - `kFontSemiBold`: `wght = 600.0f`
       - `kFontBold`: `wght = 700.0f`
   - Static fallbacks include `segoeui.ttf`, `seguisb.ttf`, and `segoeuib.ttf`. For `kFontMono`, try `CascadiaMono.ttf` and `CascadiaCode.ttf` before `consola.ttf`.
2. macOS
   - Try `SFNS.ttf` and `SFNSMono.ttf` before `HelveticaNeue.ttc` and `Menlo.ttc`. Use `PingFang.ttc` for CJK fallback. Preserve font variations during hinted rasterization with `CGFontCreateCopyWithVariations`.
3. Linux
   - Prefer `Inter-Regular/Medium/SemiBold/Bold`, `NotoSans-*`, `Cantarell-*`, `DejaVuSans*`, and `JetBrainsMono` / `NotoSansMono` / `DejaVuSansMono`.

---

## 5. Built-in vector icons

### 5.1 Lookup and caching

- Use `etch::builtin_icon` in C++ or this C function:
  ```c
  ETCH_API uint16_t etch_builtin_icon(EtchContext* ctx, EtchStr name);
  ```
  Etch compiles and caches the requested 24×24 icon in the context's Slug table on first use. The stroke has round caps and joins. Unknown names return `ETCH_INVALID_ICON`.
- Built-in names include the following groups:
  - Navigation and Layout: `chevron-down`, `chevron-up`, `chevron-left`, `chevron-right`, `chevrons-up-down`, `arrow-left`, `arrow-right`, `arrow-up`, `arrow-down`, `arrow-up-right`, `external-link`, `panel-left`, `panel-right`, `layout-grid`, `sidebar`, `home`, `menu`
  - Actions and Editing: `search`, `plus`, `minus`, `x`, `check`, `copy`, `clipboard`, `edit`, `trash`, `refresh-cw`, `download`, `upload`, `send`, `paperclip`, `sliders-horizontal`, `filter`, `more-horizontal`, `more-vertical`, `command`, `sparkles`, `play`, `pause`, `square`, `crosshair`, `undo`
  - Status, Theme and Objects: `info`, `alert-circle`, `alert-triangle`, `check-circle`, `circle-dot`, `clock`, `calendar`, `sun`, `moon`, `eye`, `eye-off`, `lock`, `unlock`, `user`, `users`, `bell`, `star`, `heart`, `folder`, `file-text`, `code`, `terminal`, `settings`, `globe`, `zap`, `layers`, `inbox`, `tag`
- Etch trims ASCII whitespace, lowercases ASCII letters, and maps underscores and spaces to hyphens. Aliases include `close` for `x`, `trash-2` for `trash`, `refresh` for `refresh-cw`, `cog` for `settings`, and `sliders` for `sliders-horizontal`.

---

## 6. Themes and control styling

1. Use the theme defaults in `src/etch_theme.cpp`.
   - In `Theme::dark()` and `Theme::light()`, distinguish cards, sidebars, inputs, and pills with luminance steps. Check thin borders against the composited background.
   - Use `radius_control_px`, `radius_table_px`, and `radius_panel_px` for the corresponding elements. Preserve continuous corners on buttons and modals.
   - Use `control_metrics(size, touch)` to choose visual geometry and row targets independently. For a checkbox or switch, set `row = {m.min_target, m.height, m.gap}` with `box_size_px = m.indicator` or the two switch dimensions. C callers use `etch_checkbox_in_row` / `etch_toggle_switch_in_row`. The intrinsic entry points fit compact content.
   - When drawing a custom radio or segment, sample `choice_progress(id, selected)` for binary state and `interaction_feedback(id)` for hover/press. Multiple reads in one frame share a sample. The first visible value is immediate; a hidden control does not animate stale state on return.
2. Use these options for custom controls:
   - `ButtonVariant::Ghost` has a transparent idle and disabled background. An app can supply a fill for the enabled state.
   - For a borderless `TextInputDesc`, set `background.a`, `border_width`, `focus_border_width`, and `focus_glow_blur` to zero. This suppresses the background and shadow even on focus.
   - Leave `ModalDesc::title` empty to omit the title bar. The modal sets padding and gap to zero and clips its children.

---

## 7. Gesture release and layout animation

### 7.1 Motion rules

1. Start the release spring at the current position and pointer velocity. Use projected motion to select a snap point or dismiss a sheet.
2. Set `animate_children` on a Flex or Grid container to animate keyed children between their previous and current layout rectangles when the list changes.

### 7.2 Motion APIs

1. Read pointer velocity in pixels per second.
   ```c
   ETCH_API EtchVec2 etch_pointer_velocity(void);
   ```
   - `src/etch_input.cpp` stores timestamped pointer positions in a ring buffer.
   - The estimator returns zero when the pointer has been stationary beyond the sampling window.
2. Apply an impulse or pass the release state to a spring.
   ```c
   ETCH_API void etch_spring_impulse(uint32_t anim_id, float velocity);
   ETCH_API void etch_spring_vec2_impulse(uint32_t anim_id, EtchVec2 velocity);
   ETCH_API void etch_spring_handoff(uint32_t anim_id, float current_value, float velocity);
   ETCH_API void etch_spring_vec2_handoff(uint32_t anim_id, EtchVec2 current_value, EtchVec2 velocity);
   ETCH_API void etch_layout_handoff_offset(uint32_t element_id, EtchVec2 visual_offset, EtchVec2 velocity);
   ```
   - On release, call `spring_handoff` or `spring_vec2_handoff` to set the `StateMap` position and velocity. Subsequent `etch_spring` or `etch_spring_vec2` calls continue from that state.
   - For an item dropped into a new list position, `layout_handoff_offset` shifts `WidgetCold::anim_rect` by `visual_offset` and sets `anim_vel_pos` to the release velocity.
3. Enable layout animation for keyed children.
   - Set `animate_children` on `BoxDesc` or `EtchBoxDesc`. Direct child boxes with `id != 0` inherit layout animation and the parent's transition spring unless they override it.
4. Use `etch_begin_sheet` for a sheet with snap points.
   - In `src/etch_workbench.cpp`, a fast flick in the dismissal direction closes the sheet. Otherwise, Etch projects the release position to choose a snap point. It passes the normalized velocity to `spring_handoff`.

---

## 8. Paths, selection, and state

### 8.1 Paths and selection groups

1. Set fill and stroke options on `EtchFilledPathDesc` or `FilledPathDesc`.
   - Choose `ETCH_FILL_NONZERO` or `ETCH_FILL_EVENODD` for `fill_rule`. Set `stroke_cap`, `stroke_join`, `dash_on_px`, and `dash_off_px` for strokes.
   - For `ETCH_FILL_EVENODD`, `src/etch_slug.cpp` uses quadratic Bezier area and ray parity to normalize contour winding before GPU rendering.
   - With `stroke_width > 0`, Etch splits paths by dash phase and expands them into closed outlines. Caps support `Round`, `Butt`, and `Square`. Joins support `Round`, `Miter`, and `Bevel`. A single outline avoids blending the same join twice.
2. Release dynamic icons when the owner discards them.
   - Call `etch_unregister_icon(EtchContext* ctx, uint16_t icon_id)` or `etch::unregister_icon` to recycle a slot. The table grows up to `kMaxVectorIcons`. See `kMaxVectorIconLayers` and `kMaxVectorIconColorSlots` for the per-icon limits.
3. Group selectable text across blocks.
   - Wrap `text` and `text_spans` in `etch_begin_selection_group(group_id)` and `etch_end_selection_group()` or the corresponding C++ functions. Selection follows paint order. Users can drag across paragraphs, double-click, triple-click, or use `Ctrl+A`. `Ctrl+C` joins UTF-8 blocks with newlines.

### 8.2 State and cache lifetimes

See `src/etch_internal.h` for capacities and eviction thresholds. `tests/checks_elastic_restraint.h` exercises these cases:
1. Recycle stale hover and press entries in `StateMap`. Keep scroll positions, expansion state, and selections across hidden tabs within an LRU budget. Reset stale `hover_t` and `press_t` on return.
2. Use the hinted `R8_UNORM` atlas for small axis-aligned text at its original scale. Use Slug curves for scaled or animated layers. The atlas grows during bursts and delays shrinking. Evict cold shelves and color emoji by LRU. Grow `ShapeCache` only between frames and reclaim unused static curve pages.
3. Allocate table columns and Grid tracks in the frame arena. Distribute `Fit` across spanned columns. Grow title bar rectangles, font slots, icons, Win32 UIA nodes, and `FilterBlurGroup` slices on demand. Preserve font fallback chains and per-context SVG font revisions.
4. Use visual left and right caret movement in bidirectional `text_input` and `code_editor` content.

### 8.3 Public descriptors and build modes

1. `GradientDesc` supports linear, radial, and conic gradients. Combine `shadows` and `elevation` for layered or inset shadows. `BlendMode` includes `Normal`, `Additive`, `Multiply`, and `Screen`. Use `TableSelection` for multi-row selection and `bool* open` for sheet visibility. `terminal_grid` returns `TerminalGridResult`.
2. OS drop targets, title bar drag exclusions, `element_geometry()`, `screen_to_element_local()`, and text-span `element_bounds()` query the same `HitboxEntry` tree with 2×3 inverse affine transforms.
3. With `-DETCH_UNITY_BUILD=OFF`, compile implementation files separately. Share internal declarations through `src/etch_internal.h`. Keep helpers in `tests/etch_internal_checks.cpp` out of `etch.lib`.

### 8.4 Grid, media, and platform APIs

1. Set `col_start` and `row_start` on `BoxDesc` or `EtchBoxDesc` for explicit placement. Use `z_index` for overlapping cells and dense placement to fill gaps. Grid accessibility uses `A11yRole::Grid`, `A11yRole::GridCell`, `emit_a11y_range_node`, and `take_a11y_action`.
2. Animated GIF and WebP images load from memory or files. Etch schedules frame deadlines, shows the first frame under reduced motion, and suspends hidden images.
3. `VideoSurface` accepts same-device textures. Enable `ETCH_ENABLE_NATIVE_VIDEO=ON` for Media Foundation, AVFoundation, or GStreamer decoding through GPU import or `CpuUpload`. Use `video_surface_audio` or `etch_video_surface_audio` for synchronized SDL PCM playback, mute, gain, seeking, and rate control. Keep audio devices closed when muted or idle.
4. On Windows and macOS, use `start_os_drag_text`, `start_os_drag_files`, or `start_os_drag_image_png` and their `etch_start_os_drag_*` equivalents for outbound drags. Create a private `FileDialogInbox` with `etch_create_file_dialog_inbox`. Retiring the inbox discards pending and late completions.
5. Inputs and editors support UTF-8 IME clauses, active targets, surrounding text, and Unicode 17 GB9c Indic conjunct navigation. The snapshot node-ID index supports Windows UIA, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility`, and AccessKit C 0.24. The iOS bridge includes data tables and native UTF-16 editing.

---

## 9. Verification

1. Build without warnings under `/W4 /permissive- /GR- /EHs-c- /utf-8` and `/WX` for consumers. Check both `ETCH_UNITY_BUILD=ON` and `ETCH_UNITY_BUILD=OFF`.
2. Run `ctest --test-dir build --output-on-failure`. Check `c99_abi_smoke`, `repo_guardrails`, and `downstream_consumers` where enabled. `layout_clay_flex_grid` and `headless_gpu_invariants` run the CPU and GPU checks in `tests/checks_consumer_ui.h` and `tests/checks_elastic_restraint.h`. To run just the latter file's checks, use `etch_tests --suite=elastic_restraint`.
   - Check absolute, fixed, and sticky positions, `absolute_scrolls_with_parent`, `flex_grow`, and scroll isolation in `SubtreeCache`.
   - Check baseline alignment, built-in icon lookup and reuse, variable fonts, gesture release, and `animate_children`.
   - Exercise state retention and eviction, wide tables, large grids, spanning cells, title bar controls, font fallback chains, long IME compositions, and inverse affine hit testing.
   - Check selection and copy across blocks and visual caret movement in Arabic and Hebrew.
   - Inspect pixel readbacks for `EvenOdd` holes, translucent miter joins, dashed strokes, overlapping blur layers, CJK atlas use, HiDPI text, and scaled Slug text.
3. Run `sandbox`, `etch_studio`, and `etch_showcase` with `--headless` on `direct3d12` and `vulkan`. Check memory and draw calls against the test budgets.
