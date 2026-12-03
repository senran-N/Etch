# CLAUDE.md — Etch Architecture Constitution

## 1. Project Identity & Strategic Positioning
- **Codename**: `Etch` (Namespace `etch::`, C ABI prefix `etch_` / `Etch`, Macro prefix `ETCH_`, Library `etch` / `libetch`).
- **North-Star Positioning**:
  - **Self-controlled, zero-Electron, C99-embeddable, high-aesthetic native GPU UI kernel** for desktop applications and professional tools (Windows / macOS / Linux).
  - **Clean Ecosystem Split with `Inlay`**:
    - **`Etch`** owns the ultra-light, high-visual-ceiling GPU rendering, layout, text, input/IME, A11y, motion, and foundational native controls with a versioned pure C99 ABI (`<etch/etch_c.h>`).
    - **`Inlay`** (separate sibling repo, strict public-API consumer) owns the high-velocity declarative HMR authoring layer (`inlay_ui` + design-token shorthands) and zero-browser native rich content (`inlay_doc`, `inlay_math`, `inlay_diagram`, `inlay_portal`).
- **Permanent Architectural Invariants**:
  1. **Orthodox C++20 Core + Versioned Pure C99 ABI**: Zero exceptions, zero RTTI, zero OOP virtual widget trees, zero per-frame STL heap containers. Every public feature maintains strict C++20 / C99 parity (`ETCH_API`, `ETCH_ABI_VERSION`, versioned `uint32_t struct_size` descriptors).
  2. **True "Zero-Electron" Elastic Restraint (Memory, VRAM & Power Discipline)** (Non-Negotiable):
     - **Elastic Restraint != Hardcoded Deadlock**: Steady-state zero per-frame heap allocation (`etch::Arena` $O(1)$ reset) paired with **small-start geometric growth, frame-arena temporaries, and high-water LRU eviction** — NEVER mask heap churn with multi-megabyte upfront reserves, and NEVER impose arbitrary tiny fixed caps (`Table` 16 cols, `Grid` 128 tracks, `FilterBlurGroup` 8 slices, titlebar 128 rects) that break real consumer workloads.
     - Default GPU device creation MUST prefer low-power / integrated GPUs (`SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN = true`) so desktop UIs do not needlessly wake discrete GPUs or pay 70+ MB discrete-driver tax; expose an explicit opt-in (`prefer_high_performance_gpu`) for heavy compute/3D hosts. Secondary windows use non-blocking presentation (`MAILBOX`/`IMMEDIATE` + non-blocking swapchain acquire) so they never stall high-refresh primary windows.
     - Initial reserves stay lean (`max_prims_per_frame = 2048` growing geometrically, `frame_arena_bytes = 512 KiB` default with bounded growth, elastic `ShapeCache` growing `1,024 -> 8,192` entries / `65,536` glyphs at frame boundaries, hot/cold split for `WidgetState` with persistent retention up to `16,384` LRU entries and `600`-frame transient GC, font slots `32 -> 256` with 16-hop fallback, vector icons `32 -> 4,096` with `unregister_icon` slot recycling).
     - GPU uploads use **slice-sized / ring sub-allocation** — NEVER call `cycle = true` on a full-capacity multi-megabyte buffer when only a few kilobytes of primitives are submitted.
     - All transient offscreen render targets (`depth_tex`, `scene_tex`, `blur_ping/pong`, dynamic `filter_slices` up to 64) MUST release automatically after idle frames (e.g., 120 unused frames).
     - All glyph and sprite atlases MUST enforce hard memory caps with frame-stamped LRU eviction and small stripe staging buffers (`2048×2048` steady / `4096×2048` burst `R8` atlas with `>= 120`-frame shrink hysteresis, LRU color-emoji sprite slots, `32 MiB` static Slug curve cache GC; never retain full-atlas persistent staging copies).
     - **Verification Budgets**:
       - CPU-only core: `< 15 MB` Peak Working Set.
       - Standard flat multi-color UIs target **`≤ 8` draw calls** and **`< 20 MB`** of estimated Etch GPU allocations. Batch small hinted text colors in one `R8_UNORM` draw and coalesce non-overlapping quads spatially.
       - Rich workbenches combining `ShaderSurface`, `BlurGlass`, Slug curves, `CanvasGrid`, and `BezierWire` should budget roughly **15–30 lightweight draw and effect passes** and **15 MB** of estimated Etch GPU allocations. Resolution, active materials, and backend affect these estimates.
       - On Windows, the D3D12 or Vulkan driver can add roughly **70–125 MB** to process working set. Record working set and private commit alongside draw calls and estimated GPU allocations. Desktop targets remain `0%` CPU/GPU at idle and `< 0.5 ms` layout.
  3. **True Multi-TU Modular Build & Unity Release Support**: Share internal declarations through `src/etch_internal.h` across responsibility-focused modules (`etch_input.cpp`, `etch_text_input.cpp`, `etch_motion.cpp`, `etch_window_chrome.cpp`, `etch_a11y_win32/macos/linux.cpp`, etc.), supporting both true independent multi-TU compilation (`-DETCH_UNITY_BUILD=OFF`, zero `etch_unity.cpp` fallback) and single-TU unity LTO builds (`-DETCH_UNITY_BUILD=ON`), with internal test helpers isolated in `tests/etch_internal_checks.cpp`.
  4. **Cross-Platform Desktop Accessibility**: Production Windows UIA (`ITextProvider`/`IScrollProvider`/`IGridProvider`) + macOS NSAccessibility + Linux AT-SPI2 / AccessKit bridge.
- **Non-Goals**:
  1. No embedded browser HTML/CSS engine or retained DOM/Entity object hierarchy inside Etch.
  2. No mobile targets during v0.x–v1.0; focus exclusively on Desktop (Windows / macOS / Linux).
  3. No kitchen-sink business widget bloat inside Etch — keep Etch's widget set crisp, foundational, and theme-driven; complex composite/rapid-iteration UI patterns belong in `Inlay` or the host.

---

## 2. Rendering, Visual Expressiveness & Text Architecture

### 2.1 High-Aesthetic GPU Pipeline (64 B Fast-Path `Prim` + Frame-Aux Style Buffers)
- Keep `etch::Prim` strictly **64 bytes, `alignas(16)`** (`static_assert(sizeof(T) % 16 == 0)`, never 12-byte `float3`/`Vec3`) so common rects, glyphs, borders, and images stay maximally compact.
- **DO NOT** cripple visual expressiveness to cram advanced styling into 64 bytes. Combine compact 64 B `Prim` records with indexed frame-arena GPU storage buffers (`ClipShapeGpu`, `GradientStopGpu`) and CPU-resolved subtree transforms (`VisualLayerNode`):
  1. **Multi-Layer & Inset Shadows (`BoxDesc::shadows[4]` + `elevation`)**: Support up to 4 stacked ambient/key/inset `ShadowDesc` layers emitted as analytic `PrimKind::Shadow` records per surface.
  2. **Multi-Stop Gradients (`GradientStopGpu` via `GradientDesc`)**: Support 2–8 color stops for linear, radial, and conic gradients in linear or perceptual Oklab space with IGN dithering as the single gradient path for boxes and immediate rects.
  3. **Optical Vibrancy Backdrop Blur (`etch_kawase.hlsl` + blur composite)**: True macOS/Fluent-grade translucency combining Kawase blur with configurable **saturation boost, luminance/contrast lift, subtle micro-grain, and hairline specular rim** (never flat muddy gray blur).
  4. **Full 2D Subtree Affine Transforms & Alpha Masks**: `LayerDesc` supports `translate`, `scale`, `rotation_rad`, `pivot`, `opacity`, `blur_px`, blend modes, and arbitrary rounded/gradient/texture alpha masks, with exact inverse-transformed occlusion hitboxes.
  5. **Mipmapped Textures & `ImageFit`**: Support GPU mipmap generation (`num_levels > 1`) for crisp downscaled avatars/thumbnails/illustrations and native `Cover`/`Contain`/`Fill` fitting.
  6. **Custom Real-Time Materials**: `ShaderSurface` (RGBA16F, optional feedback ping-pong, up to 4 samplers) + zero-copy external `SDL_GPUTexture*` slots + `PunchHole` alpha cutouts for native underlay portals.
- **Focused Lean Shaders (Minimize PSO Bloat)**:
  - Keep GPU shaders split across six focused micro-shaders (`etch_quad`, `etch_subpixel`, `etch_slug`, `etch_image`, `etch_fx`, `etch_kawase`) to limit PSO compilation cost.
  - Use Early-Z depth rejection (when beneficial and memory-budgeted) and spatial non-overlapping batch coalescing to keep typical UI draw calls in single digits.

### 2.2 Adaptive Hybrid Text Pipeline (Quality + Single-Draw-Call Batching)
- **Shaping & Internationalization**: HarfBuzz OpenType shaping (`kern`/`liga`/`calt`/`tnum` + configurable feature tags) with elastic 2-bank `ShapeCache` (`1,024 -> 8,192` entries / `65,536` glyphs grown strictly at frame boundaries), cluster-safe single-pass editor coloring, UAX #9 BiDi with visual left/right caret navigation in `text_input` and `code_editor`, UAX #29 grapheme clusters, UTF-8 CJK + Kinsoku line breaking, cross-block text selection groups (`begin_selection_group` / `end_selection_group`), `1,024 B` IME composition, and LRU-evicted COLR/CBDT/sbix color emoji.
- **Small Axis-Aligned UI/Code Text (`logical_px <= 24.5` and `phys_px <= 48.5`, unscaled/unrotated)**:
  - **Default & HiDPI Path**: OS-hinted **single-channel `R8_UNORM` grayscale glyph atlas with 4× horizontal subpixel phase** and **polarity-calibrated stem darkening** (balanced dark-on-light and light-on-dark contrast). Renders **all text colors in a single draw call** with 4× smaller VRAM footprint and zero color fringing on Retina/OLED/rotated displays across Windows (DirectWrite), macOS (CoreText), and Linux (FreeType/hinted rasterizer). When a `Layer` scales or animates, small text locks to continuous `Slug` curves so zoom animations never snap glyph weights.
  - **Optional Low-DPI (`1.0x`) Standard RGB LCD Path**: Opt-in 3-channel LCD subpixel pipeline (`CONSTANT_COLOR` + `ONE_MINUS_SRC_COLOR`) only when explicitly requested on 100% non-HiDPI RGB LCD displays, never as the unbatched global default.
  - **Mandatory Bounded Atlas**: `2048×2048` steady / `4096×2048` burst `R8` cap with `>= 120`-frame shrink hysteresis and cold-shelf LRU eviction (zero 2,000-character CJK thrashing); never keep full-atlas persistent transfer buffers.
- **Large (`> 24.5 px` logical or `> 48.5 px` physical), Scaled, Rotated Text & Vector Icons**: MIT/Apache-2.0 `Slug` GPU quadratic Bezier evaluation (`src/etch_slug.cpp`, bounded by `32 MiB` static curve GC) + C++ `EvenOdd` contour winding normalization and geometric stroke expansion (round/butt/square caps, round/miter/bevel joins, dash splitting, zero `.hlsl` changes) + multi-layer SVG icons (up to 4,096 icons with `unregister_icon` recycling, 8 layers / 4 color slots) + lazy on-demand 70-icon `builtin_icon` (`etch_builtin_icon`) Lucide-style registry + optical variable system font stack (`SegUIVar.ttf` / `CascadiaMono.ttf` on Windows, `SFNS.ttf` / `SFNSMono.ttf` on macOS, `Inter` / `NotoSans` / `JetBrainsMono` on Linux) up to 256 dynamic font slots with 16-hop fallback chains.

### 2.3 Layout, Motion & Visual Craft Standards
- **Owned 2-Pass Layout Engine (`src/etch_layout_engine.cpp`)**: Orthodox C++20 Flexbox (`Row`/`Col`, wrap, explicit `flex_grow` proportional remaining-space distribution alongside legacy `Sizing::grow()` water-filling, `flex_shrink`, `Justify`, `AlignY::Baseline`/`AlignSelf::Baseline` with recursive `first_baseline_px` propagation, `margin`, `aspect_ratio`) + frame-arena 2D Grid (`col_tracks`/`row_tracks`, `col_span > 1` `Fit` distribution, no 128-track cap) + CSS-grade out-of-flow `PositionMode::Absolute` (with optional `absolute_scrolls_with_parent`), viewport-pinned `PositionMode::Fixed`, scroll-clamped `PositionMode::Sticky`, and floating Anchor/Flip positioning + scroll-isolated dirty-subtree replay cache (`CachedSubtree`) + full 2×3 inverse-transformed true-occlusion hitbox tree.
- **Motion System**: Analytic damped springs (`SpringSpec`, FLIP `animate_layout`, container-level `animate_children`, `hero_id`, `presence`), windowed pointer gesture velocity estimation (`pointer_velocity`) with C1 velocity handoff/impulse (`spring_handoff`, `spring_vec2_handoff`, `spring_impulse`, `spring_vec2_impulse`, `layout_handoff_offset`, flick-to-dismiss `Sheet`), PLUS zero-heap **Cubic-Bezier easing curves, timed transitions, and stagger helpers**, honoring `time_scale` and OS reduced-motion preferences.
- **Modern Desktop Visual Craft Baseline** (Enforced on Default Themes & Built-in Controls):
  - Default `Theme::dark()` and `Theme::light()` follow restrained modern desktop craft (Linear / macOS / shadcn aesthetic): neutral balanced grays, Elevation 0/1/2/3 surface & multi-shadow tokens, subtle 1px translucent borders/top-edge specular rims, clear typographic scale and line-height rhythm.
  - Default scrollbars are **auto-hiding overlay slim thumbs** (subtle on idle, gently widening on hover/drag), never heavy permanent gray bars.
  - Decode sRGB `RGBA8` colors to linear space before blending, gradients, and stem darkening.

---

## 3. Core Rules & Redlines (Non-Negotiable)
1. **Orthodox C++20 Feature Blacklist**:
   - **FORBIDDEN**: Exceptions (`try`/`catch`/`throw`), RTTI (`dynamic_cast`/`typeid`), OOP virtual widget inheritance hierarchies, heavy template metaprogramming.
   - **FORBIDDEN in per-frame hot paths**: `std::vector`, `std::shared_ptr`, `std::function`, `std::string`, or general-purpose heap allocation. Allocate frame temporaries strictly from `etch::Arena`.
2. **Zero API Hallucination**:
   - Never guess `SDL_GPU` or OS SDK signatures/enums from memory; read local headers (`third_party/SDL3/include/SDL3/SDL_gpu.h`, Windows/macOS SDK headers) first.
3. **Strict 16-Byte GPU Alignment**:
   - Every GPU uniform/storage struct MUST carry `alignas(16)` and `static_assert(sizeof(T) % 16 == 0)`. Never use 12-byte `float3`/`Vec3`.
4. **Visual, Memory & Dual-Backend Verification Loop**:
   - Every rendering, memory, shader, text, or layout change MUST pass Release build (`0` warnings), full CTest on both `direct3d12` and `vulkan`, **memory/draw-call budget verification**, and **human-quality visual inspection** of headless PNGs saved under ignored `.ci/` (verify contrast, light/dark text crispness, alignment, shadows, blur vibrancy, and absence of clipping/aliasing defects — never stop at "pixels non-zero").

---

## 4. Git, Documentation & SemVer Discipline
- Keep `CLAUDE.md`, `AGENTS.md`, `README.md`, and `CHANGELOG.md` synchronized with actual code; never leave obsolete architecture claims (e.g., removed dependencies or old version numbers) in docs.
- Follow SemVer 2.0.0 (`CMakeLists.txt`, `include/etch/etch.h`, `include/etch/etch_c.h`, and `CHANGELOG.md` are the matching Single Source of Truth, starting at `0.1.0` with `ETCH_ABI_VERSION = 1`).
- **Release Cadence & No Auto-Version-Bumping**: Never bump `project(etch VERSION ...)`, `ETCH_VERSION_*`, or `ETCH_ABI_VERSION` during normal feature, bugfix, or refactor tasks. Record unreleased work under `## [Unreleased]` in `CHANGELOG.md`; bump version numbers ONLY when the user explicitly requests cutting a release.
- Commit atomically after verified milestones; never commit compiled binaries, SDK blobs, or root PNG screenshots (`git status --porcelain` must be empty).
