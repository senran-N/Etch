# CLAUDE.md — Etch Architecture Constitution

## 1. Identity & Ecosystem Split
- **Codename**: `Etch` (C++20 namespace `etch::`, C99 prefix `etch_` / `Etch`, macro `ETCH_`, target `Etch::etch`).
- **Mission**: A self-controlled, zero-Electron, C99-embeddable native GPU UI kernel for desktop applications and professional tools on Windows, macOS, and Linux.
- **Clean Split with `Inlay`**:
  - **`Etch`** owns GPU rendering, 2-pass layout, Unicode/HarfBuzz text, input/IME, accessibility, physical motion, and foundational native controls behind a versioned pure C99 ABI (`<etch/etch_c.h>`).
  - **`Inlay`** (sibling repository, strict public-API consumer) owns the declarative TSX/QuickJS-NG hot-reload UI layer (`inlay_ui`) and native rich-content engines (`inlay_doc`, `inlay_math`, `inlay_diagram`, `inlay_portal`).
- **Non-Goals**:
  - No embedded browser HTML/CSS engine or retained OOP DOM/widget inheritance hierarchy inside Etch.
  - Desktop-first focus (Windows, macOS, Linux); complex domain/composite authoring layers belong in `Inlay` or the host application.

---

## 2. Core Architectural Pillars

### 2.1 Lean Multi-Pipeline GPU Architecture
- **Compact `Prim` + Indexed Frame-Aux Buffers**: Common primitives emit fixed 64-byte, 16-byte-aligned `etch::Prim` records, while multi-stop Oklab gradients, nested rounded/continuous-corner clips, and multi-layer/inset shadows index into frame-arena auxiliary GPU buffers (`ClipShapeGpu`, `GradientStopGpu`).
- **Focused Micro-Shaders**: Rendering is partitioned across six small shaders (`etch_quad`, `etch_subpixel`, `etch_slug`, `etch_image`, `etch_fx`, `etch_kawase`) with lazy PSO creation, spatial batch coalescing, hardware blend modes, composable alpha masks, Kawase vibrancy `BlurGlass`, custom `ShaderSurface` passes, and `PunchHole` cutouts.
- **Power & VRAM Restraint**: Contexts prefer low-power integrated GPUs by default (with explicit opt-in for high-performance adapters), use non-blocking presentation on secondary windows, sub-allocate ring/slice transfer uploads, and release unused transient offscreen targets automatically. Concrete draw-call and memory budgets are enforced mechanically by `tests/` rather than duplicated as prose numbers.

### 2.2 Adaptive Hybrid Text & Vector Pipeline
- **Shaping & Internationalization**: HarfBuzz OpenType shaping (including variable-font axis instantiation) with a frame-boundary-grown `ShapeCache`, UAX #9 BiDi with visual caret navigation, UAX #29 grapheme clusters, CJK/Kinsoku line breaking, cross-block selection groups, IME composition, and LRU color emoji (`COLR`/`CBDT`/`sbix`).
- **Dual-Path Glyph Rendering**:
  - *Small unscaled UI/code text*: OS-hinted single-channel `R8_UNORM` subpixel-phased atlas with polarity-calibrated stem darkening (single draw call across text colors; optional LCD subpixel mode on low-DPI RGB panels). Bounded via LRU eviction and burst-shrink hysteresis.
  - *Large, scaled, or rotated text & vectors*: `Slug` GPU quadratic Bezier evaluation (automatically locked during scale/layer animations to prevent weight snaps), paired with C++ `EvenOdd` contour normalization, geometric stroke/dash expansion, multi-color SVG icons with slot recycling, on-demand built-in Lucide icons, and optical variable system fonts.

### 2.3 Two-Pass Layout, Motion & Desktop Craft
- **Owned Layout & Occlusion Engine (`src/etch_layout_engine.cpp`)**: Immediate-mode API backed by two-pass Flexbox (wrapping, proportional `flex_grow`, typographic baseline propagation), 2D Grid tracks, `Absolute` / `Fixed` / `Sticky` inset positioning, floating anchors, scroll-isolated `CachedSubtree` replay, and a single 2×3 inverse-affine `HitboxEntry` tree shared by pointer hit-testing, OS drag-and-drop, custom titlebars, and geometry queries.
- **Physical Motion**: Analytic damped springs, windowed pointer-velocity estimation with $C^1$ gesture-to-spring handoff (flick-to-dismiss `Sheet`, momentum drag release), FLIP `animate_layout` and container `animate_children`, `hero_id`, `presence`, and cubic-Bezier transitions honoring OS reduced-motion preferences.
- **Restrained Desktop Aesthetic**: Default dark and light themes rely on perceptual Oklch/Oklab surface luminance steps, hairline translucent borders, subtle elevation shadows, linear-space blending, and auto-hiding overlay scrollbars.
- **Cross-Platform Accessibility**: Zero-heap semantic tree bridged natively to Windows UI Automation, macOS `NSAccessibility`, and Linux AT-SPI2 / AccessKit.

---

## 3. Modularity, Verification & Release Governance
- **True Dual Build Modes**: Internal headers consolidate in `src/etch_internal.h` across responsibility-focused translation units so both `-DETCH_UNITY_BUILD=OFF` (independent multi-TU compilation) and `-DETCH_UNITY_BUILD=ON` (single-TU unity build) compile with zero warnings, while white-box checks stay isolated in `tests/etch_internal_checks.cpp`.
- **Verification**: Every rendering, layout, text, or memory change must pass CTest and headless visual/telemetry inspection across `direct3d12` and `vulkan` (see `AGENTS.md`).
- **Release Cadence**: Day-to-day changes accumulate under `## [Unreleased]` in `CHANGELOG.md`; version and ABI macros advance only when explicitly cutting a release.
