# Etch Consumer-Grade UI Kernel Specification

> **Status**: Implemented since Etch `v0.1.0` (`ETCH_ABI_VERSION = 1`) — Normative Architecture & ABI Contract  
> **Scope**: `Etch` (`include/etch/etch.h`, `include/etch/etch_c.h`, `src/etch_internal.h`, `src/etch_arena.cpp`, `src/etch_bidi.cpp`, `src/etch_containers.cpp`, `src/etch_editor.cpp`, `src/etch_emoji.cpp`, `src/etch_frame.cpp`, `src/etch_gpu.cpp`, `src/etch_input.cpp`, `src/etch_layout_engine.cpp`, `src/etch_layout.cpp`, `src/etch_motion.cpp`, `src/etch_render_cmd.cpp`, `src/etch_slug.cpp`, `src/etch_theme.cpp`, `src/etch_text_input.cpp`, `src/etch_widgets.cpp`, `src/etch_window_chrome.cpp`, `src/etch_workbench.cpp`, `src/etch_a11y_*.cpp`, `src/etch_c.cpp`)  
> **Companion Spec**: `../Inlay/docs/CONSUMER_UI_AUTHORING_SPEC.md`

---

## 1. Purpose & Non-Goals

`Etch` already provides consumer-ceiling GPU rendering primitives (64-byte `Prim`, Oklab multi-stop gradients, 4-layer ambient/key/inset shadows, Kawase vibrancy `BlurGlass`, superellipse continuous corners, Slug quadratic Bezier curves, and spring/Bezier motion). However, consumer-grade desktop applications (Linear, Zed, Raycast, Arc, macOS/shadcn craft) require foundational **layout, typographic baseline, optical font weight, vector iconography, and surface-luminance** capabilities in the kernel so higher-level declarative layers (`Inlay`) and native C/C++ hosts never hit structural walls.

### Non-Negotiable Constraints
1. **Orthodox C++20 & Pure C99 ABI Parity**: Zero exceptions, zero RTTI, zero OOP virtual widget trees, zero per-frame heap allocations (`etch::Arena` $O(1)$ reset only). Every C++20 feature in `<etch/etch.h>` MUST have a 1:1 pure C99 counterpart in `<etch/etch_c.h>` (`<stdbool.h>`, `<stddef.h>`, `<stdint.h>` only), honoring `struct_size` ABI versioning and SemVer synchronization (`CMakeLists.txt`, `etch.h`, `etch_c.h`, `CHANGELOG.md`).
2. **GPU & Memory Discipline**: `sizeof(etch::Prim) == 64` (`alignas(16)`), CPU-only `< 15 MB` Peak Working Set, standard multi-color flat UI `<= 8` draw calls, zero idle CPU/GPU wakeups.
3. **No HTML/DOM Bloat**: Add surgical, orthogonal layout and typography primitives — never a retained DOM or CSS selector engine inside `Etch`.

---

## 2. Out-of-Flow Parent-Relative Inset Positioning (`PositionMode::Absolute`)

### 2.1 Motivation
Anchor-based floating (`AttachTo` + 9-point `Anchor` + `floating_offset`) solves tooltips and popovers, but cannot cleanly express standard consumer card/overlay composition:
- Stretching a decorative gradient or scrim across a parent (`inset: 0`),
- Pinning a badge, close button, or unread indicator to `top: 8px, right: 8px`,
- Pinning a bottom toolbar or fade mask to `left: 0, right: 0, bottom: 0` with automatic width stretch.

### 2.2 Public C++20 & C99 ABI Surface
Append to `BoxDesc` / `EtchBoxDesc` (preserving backward-compatible `struct_size` defaults):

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

Helper factories in `<etch/etch_c.h>` / `<etch/etch.h>`:
- `etch_insets_all(float px)` (`mask = ETCH_INSET_ALL`)
- `etch_insets_trbl(float top, float right, float bottom, float left, uint8_t mask)`

### 2.3 Layout & Hitbox Semantics (`src/etch_layout_engine.cpp`)
1. **Zero Flow Footprint**: An `ETCH_POSITION_ABSOLUTE` child is skipped during parent Flex/Grid main-axis summation, line wrapping, `gap` counting, and `SizingKind::Fit` intrinsic content accumulation.
2. **Opposite-Edge Stretch**:
   - Horizontal:
     - If `(mask & ETCH_INSET_LEFT)` and `(mask & ETCH_INSET_RIGHT)` are both set and `width.kind != ETCH_SIZING_FIXED`, resolved width = `max(0.0f, parent_rect.w - insets.left - insets.right)` (clamped to `[width.min, width.max]`).
     - If only `ETCH_INSET_LEFT` is set: `x = parent_rect.x + insets.left`.
     - If only `ETCH_INSET_RIGHT` is set: `x = parent_rect.x + parent_rect.w - resolved_w - insets.right`.
     - If neither is set: `x = parent_rect.x + parent_padding.left`.
   - Vertical: symmetrical rules using `ETCH_INSET_TOP`, `ETCH_INSET_BOTTOM`, `parent_rect.h`, and `height`.
3. **Clipping, Scroll, `Fixed`, `Sticky` & Occlusion**:
   - By default (`absolute_scrolls_with_parent == false`), absolute children inside a parent box respect the parent's `clip_children` scissor/rounded clip and full 2×3 inverse-transformed `LayerDesc` hitbox matrix without scrolling with `scroll_offset`. When `BoxDesc::absolute_scrolls_with_parent` / `EtchBoxDesc::absolute_scrolls_with_parent == true`, absolute children translate with the parent's `scroll_offset` and extend scrollable content bounds.
   - `ETCH_POSITION_FIXED` detaches into a viewport-relative floating root using the viewport border-box for opposite-edge stretch/pinning, immune to ancestor scroll offsets and scroll clipping.
   - `ETCH_POSITION_STICKY` participates normally in parent flow and clamps its border-box against its nearest scrolling ancestor's inset edges while staying inside its containing parent block, painting above non-sticky siblings.
   - `z_index` orders paint and reverse-paint-order occlusion hit-testing identically to flow/floating boxes.
   - When any sibling in a Flex container sets explicit `flex_grow > 0.0f`, remaining free space distributes proportionally by `flex_grow` weight; containers where all siblings leave `flex_grow == 0.0f` preserve legacy `Sizing::grow()` water-filling semantics.

---

## 3. Typographic Baseline Alignment (`AlignY::Baseline` & `AlignSelf::Baseline`)

### 3.1 Motivation
Consumer interfaces routinely mix font sizes on a single horizontal row (`$48` in `28px SemiBold` + `/month` in `13px Regular`, section titles with inline metadata/timestamps, or inputs alongside labels). Centering bounding boxes misaligns glyph baselines.

### 3.2 Public C++20 & C99 ABI Surface
Extend `AlignY` / `EtchAlignY` and `AlignSelf` / `EtchAlignSelf`:
- `AlignY::Baseline = 3` (`ETCH_ALIGN_Y_BASELINE = 3`)
- `AlignSelf::Baseline = 5` (`ETCH_ALIGN_SELF_BASELINE = 5`)

### 3.3 Baseline Propagation & Flex Row Solver
1. **Intrinsic `first_baseline_px` Metric**:
   - Every layout node stores `float first_baseline_px` (distance from the node's border-box top to its first typographic baseline; `< 0.0f` sentinel when none exists).
   - **Leaf Text / RichText / TextInput / Button**: `first_baseline_px = padding.top + line_top_offset + font_ascent_px` (computed from shaped HarfBuzz/Slug font metrics for the first line).
   - **Row Container**: first in-flow child with a valid `first_baseline_px` (`padding.top + child_y_rel + child.first_baseline_px`), or the max baseline of baseline-aligned children on line 0.
   - **Col Container**: first in-flow child with a valid `first_baseline_px` (`padding.top + child_y_rel + child.first_baseline_px`).
   - **Fallback (non-text leaf such as `Icon` / `Box`)**: when aligned by baseline with no internal text baseline, synthesized baseline defaults to `resolved_height - margin.bottom` (CSS inline-block bottom-edge fallback).
2. **Row Cross-Axis Solver**:
   - For any Flex `Row` line containing items whose effective cross-alignment is `Baseline` (`parent.align_y == Baseline && child.align_self == Auto`, or `child.align_self == Baseline`):
     - Compute `max_ascent = max_i(margin.top + item_i.first_baseline_px)` and `max_descent = max_i(margin.bottom + (item_i.h - item_i.first_baseline_px))`.
     - Line cross-size `line_h = max(line_h, max_ascent + max_descent)`.
     - Position each baseline-participating item at `item_i.y = line_y + (max_ascent - item_i.first_baseline_px)`.

---

## 4. Optical System Typography & Distinct Weight Hierarchy (`src/etch_slug.cpp`)

### 4.1 Problem Being Solved
Consumer UI hierarchy relies heavily on subtle 400 (`Regular`) vs 500 (`Medium`) vs 600 (`SemiBold`) vs 700 (`Bold`) contrast. Previously on stock Windows, `kFontMedium` and `kFontSemiBold` both resolved to `seguisb.ttf` (collapsing 500 and 600 into identical glyphs), and macOS probed `Helvetica.ttc` instead of the optical UI font family.

### 4.2 Normative Font Resolution Rules
1. **Windows**:
   - Probe `SegUIVar.ttf` (**Segoe UI Variable**, standard on Windows 11) first when no custom font path overrides `Sans`:
     - Instantiate variable weight axes from `kFontSans` via `FontAxisValue` (`opsz` clamped to `12.0f` when present):
       - `kFontSans`: default Regular (`400`)
       - `kFontMedium`: `wght = 500.0f`
       - `kFontSemiBold`: `wght = 600.0f`
       - `kFontBold`: `wght = 700.0f`
   - Graceful Windows 10 fallback when `SegUIVar.ttf` is absent: `segoeui.ttf` (400), `seguisb.ttf` (600), `segoeuib.ttf` (700), plus `CascadiaMono.ttf` / `CascadiaCode.ttf` before `consola.ttf` for `kFontMono`.
2. **macOS**:
   - Probe `/System/Library/Fonts/SFNS.ttf` and `/System/Library/Fonts/SFNSMono.ttf` (with `CGFontCreateCopyWithVariations` in CoreText/CoreGraphics hinted rasterization) before `HelveticaNeue.ttc` / `Menlo.ttc`, plus `PingFang.ttc` CJK fallback.
3. **Linux**:
   - Prefer `Inter-Regular/Medium/SemiBold/Bold`, `NotoSans-*`, `Cantarell-*`, `DejaVuSans*`, and `JetBrainsMono` / `NotoSansMono` / `DejaVuSansMono`.

---

## 5. On-Demand Built-In Crisp Vector Icon Registry

### 5.1 Design & Zero-Overhead Guarantee
- Expose a clean C99 + C++20 lookup API:
  ```c
  ETCH_API uint16_t etch_builtin_icon(EtchContext* ctx, EtchStr name);
  ```
  (Returns `ETCH_INVALID_ICON` / `0xFFFFu` if `name` is unknown; lazily compiles and caches the named `24x24` `2.0f` round-cap/round-join stroke vector icon into the context's Slug icon table on first request, costing **0 bytes of RAM/VRAM** for unrequested icons.)
- **Canonical Built-In Icon Set (70 Lucide-Compatible Kebab-Case Names)**:
  - Navigation & Layout (17): `chevron-down`, `chevron-up`, `chevron-left`, `chevron-right`, `chevrons-up-down`, `arrow-left`, `arrow-right`, `arrow-up`, `arrow-down`, `arrow-up-right`, `external-link`, `panel-left`, `panel-right`, `layout-grid`, `sidebar`, `home`, `menu`
  - Actions & Editing (25): `search`, `plus`, `minus`, `x`, `check`, `copy`, `clipboard`, `edit`, `trash`, `refresh-cw`, `download`, `upload`, `send`, `paperclip`, `sliders-horizontal`, `filter`, `more-horizontal`, `more-vertical`, `command`, `sparkles`, `play`, `pause`, `square`, `crosshair`, `undo`
  - Status, Theme & Objects (28): `info`, `alert-circle`, `alert-triangle`, `check-circle`, `circle-dot`, `clock`, `calendar`, `sun`, `moon`, `eye`, `eye-off`, `lock`, `unlock`, `user`, `users`, `bell`, `star`, `heart`, `folder`, `file-text`, `code`, `terminal`, `settings`, `globe`, `zap`, `layers`, `inbox`, `tag`
- Name normalization trims leading/trailing ASCII whitespace, lowercases ASCII letters, maps `_`/spaces to `-`, and resolves common aliases (`close` -> `x`, `trash-2` -> `trash`, `refresh` -> `refresh-cw`, `cog` -> `settings`, `sliders` -> `sliders-horizontal`, `chevron_down` -> `chevron-down`, `Command` -> `command`).

---

## 6. Consumer-Craft Theme & Surface Hierarchy (`src/etch_theme.cpp`)

1. **Surface Luminance over Wireframe Borders**:
   - Calibrate `Theme::dark()` and `Theme::light()` (`bg_chrome = 0xF1F1F4` in light mode) so elevated cards, sidebars, inputs, and subtle pills separate cleanly via perceptual luminance steps and ultra-subtle hairline borders calibrated against the composited surface, rather than high-contrast opaque outlines.
   - Calibrate default radii and corners for modern desktop ergonomics (`radius_control_px = 6.0f`, `radius_table_px = 8.0f`, `radius_panel_px = 10.0f`, `continuous_corners = true` on `button()` and `begin_modal()`).
   - Use `control_metrics(size, touch)` to choose visual geometry and row targets independently. For a checkbox or switch, set `row = {m.min_target, m.height, m.gap}` with `box_size_px = m.indicator` or the two switch dimensions. C callers use `etch_checkbox_in_row` / `etch_toggle_switch_in_row`. The intrinsic entry points fit compact content.
   - When drawing a custom radio or segment, sample `choice_progress(id, selected)` for binary state and `interaction_feedback(id)` for hover/press. Multiple reads in one frame share a sample. The first visible value is immediate; a hidden control does not animate stale state on return.
2. **Ghost / Minimal Control Support**:
   - `ButtonVariant::Ghost` preserves a transparent idle/disabled background unless the app supplies an enabled fill; borderless `TextInputDesc` (`background.a == 0`, `border_width == 0`, `focus_border_width == 0`, `focus_glow_blur == 0`) emits zero background/shadow quads even when focused; `ModalDesc` with empty `title` enters headless mode (`padding = 0`, `gap = 0`, `clip_children = true`, no forced title bar) so `Inlay` can compose arbitrary custom chrome.

---

## 7. Interruptible Gesture Velocity Handoff & Container FLIP Continuity (`src/etch_motion.cpp`, `src/etch_widgets.cpp`)

### 7.1 Motivation
Native macOS / iOS / Flutter tactile polish depends on two physical motion invariants:
1. **C1 Velocity Continuity on Gesture Release (Velocity Handoff)**: When a user drags a bottom/side `Sheet`, swipeable card, drawer, or draggable item and releases the pointer, the spring solver MUST inherit the pointer's real release velocity (`px/sec`) rather than starting from `v0 = 0`, enabling natural flick-to-dismiss, velocity-projected snap-point selection, and subtle under-damped overshoot.
2. **Automatic Keyed List Reorder / Insert FLIP (`animate_children`)**: Reordering, filtering, or inserting keyed children inside a Flex/Grid container should smoothly glide every sibling from its previous layout rect to its new layout rect without requiring boilerplate `animate_layout = true` on every leaf item.

### 7.2 Public C++20 & C99 ABI Surface
1. **Windowed Pointer Velocity Estimator**:
   ```c
   ETCH_API EtchVec2 etch_pointer_velocity(void);
   ```
   - Tracked in `Context` via a fixed 8-sample ring buffer `(Vec2 pos, double time_sec)` updated on pointer motion.
   - Computes horizon-filtered velocity (`px/sec`) over the recent `[8 ms .. 90 ms]` window; if the pointer has been stationary for `> 90 ms` before release, returns `{0.0f, 0.0f}` so pause-then-release never produces phantom flicks.
2. **Spring Impulse & Seamless Gesture-to-Spring Handoff**:
   ```c
   ETCH_API void etch_spring_impulse(uint32_t anim_id, float velocity);
   ETCH_API void etch_spring_vec2_impulse(uint32_t anim_id, EtchVec2 velocity);
   ETCH_API void etch_spring_handoff(uint32_t anim_id, float current_value, float velocity);
   ETCH_API void etch_spring_vec2_handoff(uint32_t anim_id, EtchVec2 current_value, EtchVec2 velocity);
   ETCH_API void etch_layout_handoff_offset(uint32_t element_id, EtchVec2 visual_offset, EtchVec2 velocity);
   ```
   - `spring_handoff` / `spring_vec2_handoff`: seeds `StateMap` spring state at `pos = current_value`, `vel = velocity` on the exact frame a drag ends, so subsequent `etch_spring` / `etch_spring_vec2` calls continue with exact C1 position + velocity continuity.
   - `layout_handoff_offset`: offsets `WidgetCold::anim_rect` by `visual_offset` and seeds `anim_vel_pos = velocity`, allowing a dragged item dropped into a reordered list slot to fly smoothly from the pointer release point into its new layout slot.
3. **Container-Level Automatic Sibling FLIP (`BoxDesc::animate_children`)**:
   - Append `bool animate_children` to `BoxDesc` / `EtchBoxDesc` (preserving `struct_size` compatibility).
   - When a parent box has `animate_children == true`, every direct keyed child box (`id != 0`) automatically enables FLIP layout animation (`animate_layout = true`) inheriting the parent's `transition` spring unless overridden by the child.
4. **Built-In `Sheet` Flick & Snap Velocity Handoff (`src/etch_workbench.cpp`, `etch_begin_sheet`)**:
   - Upgrade `Sheet` handle/gesture drag release to read `pointer_velocity()`, project stopping distance (`pos + vel * 0.12f`) to choose the target snap point or flick-dismiss (`vel > 650 px/s` along dismiss direction), and call `spring_handoff` so the sheet glides and settles with true physical momentum.

---

## 8. Elastic Kernel Hardening, Vector Geometry & Cross-Block Interaction

### 8.1 Pre-Agreed C99 / C++20 ABI Additions
1. **Path `EvenOdd` Fill & Geometric Stroke Expansion (`EtchFilledPathDesc` / `FilledPathDesc`)**:
   - Adds `EtchFillRule` (`ETCH_FILL_NONZERO = 0`, `ETCH_FILL_EVENODD = 1`), `fill_rule`, `stroke_cap` (`EtchStrokeCap`), `stroke_join` (`EtchStrokeJoin`), `dash_on_px`, and `dash_off_px`.
   - `ETCH_FILL_EVENODD` normalizes nested contour winding in C++ (`src/etch_slug.cpp`) via exact quadratic Bezier signed area and horizontal ray parity so GPU Slug renders punched holes cleanly across D3D12, Vulkan, and Metal without touching `shaders/*.hlsl`.
   - When `stroke_width > 0`, paths split by dash phase and expand into unified closed stroke outlines with `Round`/`Butt`/`Square` caps and `Round`/`Miter`/`Bevel` joins, eliminating alpha double-blending at vertices.
2. **Dynamic Icon Lifecycle**:
   - `ETCH_API void etch_unregister_icon(EtchContext* ctx, uint16_t icon_id);` (`etch::unregister_icon`) frees and recycles vector icon slots. Vector icon tables grow geometrically up to `4,096` icons with up to `8` layers and `4` color slots per icon.
3. **Cross-Block Text Selection Groups**:
   - `ETCH_API void etch_begin_selection_group(uint32_t group_id);` / `ETCH_API void etch_end_selection_group(void);` (`etch::begin_selection_group` / `end_selection_group`) link selectable `text` and `text_spans` blocks in paint order for continuous multi-paragraph mouse drag selection, double/triple-click, `Ctrl+A`, and `Ctrl+C` (`'\n'`-joined UTF-8 copy).

### 8.2 Kernel State, Atlas & Elastic Pool Invariants
Concrete initial capacities, high-water marks, and hysteresis frame counts live in `src/etch_internal.h` and are verified mechanically in `tests/checks_elastic_restraint.h`:
1. **Persistent `StateMap` Retention**: Transient hover/press entries recycle after idle unseen frames, while persistent user state (`scroll`, `open`/collapse, editor/text selections) survives hidden tabs under an LRU high-water mark and resets stale `hover_t`/`press_t` on return.
2. **CJK & HiDPI Atlas Stability**: Small unscaled axis-aligned text uses the hinted `R8_UNORM` atlas while scaled or animated layers lock to continuous Slug curves. The `R8` atlas supports burst expansion with shrink hysteresis and cold-shelf LRU eviction; color-emoji sprite slots recycle by LRU; `ShapeCache` grows strictly at frame boundaries; static Slug curve caches enforce cold-page GC.
3. **De-Deadlocked Elastic Pools**: `Table` columns and `Grid` tracks allocate from the frame arena (supporting `col_span > 1` `Fit` distribution); titlebar client rects, font slots (with multi-hop fallback and per-context SVG font revisions), vector icons, Win32 UIA nodes, and `FilterBlurGroup` slices grow geometrically on demand; `text_input` and `code_editor` provide BiDi visual left/right caret movement.

### 8.3 `v0.1.0` (`ETCH_ABI_VERSION = 1`) Unified Public ABI & Modular Architecture
1. **Single-Track Public ABI**: Unified descriptor surfaces across C++20 and pure C99 — multi-stop linear/radial/conic gradients via `GradientDesc`, layered/inset shadows via `shadows[4]` + `elevation`, hardware blending via `BlendMode` (`Normal`/`Additive`/`Multiply`/`Screen`), multi-row table selection via `TableSelection`, sheet visibility via `bool* open`, and `terminal_grid` returning `TerminalGridResult` directly.
2. **Unified Occlusion Hitbox Tree**: Removed legacy `span_hits`/`drop_hits`; OS drop target occlusion, custom titlebar drag exclusion, `element_geometry()`, `screen_to_element_local()`, and text-span `element_bounds()` all query `HitboxEntry` with full 2×3 inverse affine transforms.
3. **True Multi-TU Modular Build**: Extracted `src/etch_internal.h`, split layout/input/chrome/platform-a11y monoliths into 33 independent translation units compiled natively when `-DETCH_UNITY_BUILD=OFF`, and moved embedded internal test functions out of production `etch.lib` into `tests/etch_internal_checks.cpp`.

### 8.4 Unreleased Kernel Additions (`[Unreleased]`)
1. **Explicit 2D Grid Placement & Grid Accessibility**: `BoxDesc` / `EtchBoxDesc` support explicit `col_start` / `row_start`, `z_index`-ordered overlapping cells, and dense auto-placement while preserving `etch_box_desc_default` binary compatibility; accessibility adds `A11yRole::Grid`/`GridCell`, `emit_a11y_range_node`, and `take_a11y_action`.
2. **Native Animated Images, Video & Synchronized PCM Audio**: Animated GIF and WebP images decode from memory or file with native frame deadlines, reduced-motion first-frame freeze, and hidden-surface suspension; video renders through same-device `VideoSurface` textures or opt-in native decoders (`ETCH_ENABLE_NATIVE_VIDEO=ON`: Media Foundation, AVFoundation, GStreamer) via GPU import or `CpuUpload`, paired with synchronized native PCM audio output (`video_surface_audio` / `etch_video_surface_audio` over SDL audio streams supporting mute, linear gain, seeking, and playback rate without spawning audio devices when muted or idle).
3. **Native OS Drag-Out Sources & Isolated File-Dialog Inboxes**: `start_os_drag_text`, `start_os_drag_files`, and `start_os_drag_image_png` (and `etch_start_os_drag_*`) initiate outbound OS drags on Windows and macOS; `FileDialogInbox` (`etch_create_file_dialog_inbox`) isolates per-client file-dialog completions so retiring a private inbox discards pending/late native completions cleanly.
4. **Full IME Clauses, GB9c Graphemes & 5-Platform Accessibility**: Text inputs and code editors expose UTF-8 IME composition clauses, active target disambiguation, surrounding text, and Unicode 17 GB9c Indic conjunct grapheme navigation; platform accessibility bridges cover Windows UIA, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility` (data tables + native UTF-16 text editing), AccessKit C 0.24, and an O(1) snapshot node-ID index.

---

## 9. Verification Requirements
1. Zero warnings under `/W4 /permissive- /GR- /EHs-c- /utf-8` (and `/WX` consumers) across both unity (`ETCH_UNITY_BUILD=ON`) and modular (`ETCH_UNITY_BUILD=OFF`) builds.
2. Full `ctest --test-dir build --output-on-failure` passing (`etch_tests`, `c99_abi_smoke`, `repo_guardrails`, `downstream_consumers`), including `tests/checks_elastic_restraint.h` (`--suite=elastic_restraint`) covering:
   - `ETCH_POSITION_ABSOLUTE`, `ETCH_POSITION_FIXED`, `ETCH_POSITION_STICKY`, `absolute_scrolls_with_parent`, explicit `flex_grow`, and scroll-isolated `SubtreeCache`,
   - `ETCH_ALIGN_Y_BASELINE` & `ETCH_ALIGN_SELF_BASELINE`, `etch_builtin_icon` & `etch_unregister_icon`, optical variable fonts, gesture velocity handoff & `animate_children` FLIP,
   - `StateMap` >600-frame tab retention & LRU cap, 32-col `Table`, 150-col/200-row `Grid` + `col_span > 1` `Fit`, >128 titlebar widgets, >64 font slots / 12-hop fallback, 400 B IME composition, full 2×3 inverse affine hitbox,
   - Cross-block text selection group drag + `Ctrl+C` copy, Arabic/Hebrew BiDi visual caret navigation,
   - GPU pixel readbacks for `EvenOdd` punched paths, uniform semi-transparent miter joins, dashed strokes, 10 overlapping `FilterBlurGroup` layers, 2,000-character CJK atlas stability, HiDPI 2.0x 14px R8 text, and scale-locked Slug text.
3. Headless dual-backend verification (`direct3d12` and `vulkan`) for `sandbox.exe`, `etch_studio.exe`, and `etch_showcase.exe`, preserving draw-call (`<= 8` DC on flat UI) and memory budgets.
