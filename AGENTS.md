# AGENTS.md — Etch Engineering Contract

Read `CLAUDE.md` first. Every code change, review, or optimization in this repository MUST obey the invariants below. Concrete capacity numbers, cache sizes, and pixel thresholds belong in source constants (`src/etch_internal.h`) and regression suites (`tests/`), not hardcoded in prose where they rot.

## 1. Orthodox C++20 & GPU Architecture Invariants
- **Core and hot-path C++20 subset**: designated initializers, `std::span`, `constexpr`, basic operator overloads on `Vec2`/`Vec4`, and plain POD/aggregate structs.
- **Forbidden**: exceptions (`try`/`catch`/`throw`), RTTI (`dynamic_cast`/`typeid`), virtual widget inheritance trees, heavy template metaprogramming, and per-frame STL heap containers (`std::vector`, `std::string`, `std::function`, `std::shared_ptr`).
- **GPU Struct Alignment**: Every GPU uniform/storage struct (`etch::Prim`, `GlobalsUniform`, auxiliary clip/gradient/style records) MUST carry `alignas(16)` and `static_assert(sizeof(T) % 16 == 0)`. Never use 12-byte `float3`/`Vec3`.
- **Lean Multi-Pipeline GPU + Frame-Aux Buffers**:
  - Keep `etch::Prim` compact and fixed-size (`sizeof(etch::Prim) == 64`) for common primitives, paired with indexed frame-arena GPU auxiliary buffers (`ClipShapeGpu`, `GradientStopGpu`), multi-layer/inset analytic shadows, and CPU-resolved 2D subtree affine transforms.
  - Keep shaders split across focused micro-shaders (`etch_quad`, `etch_subpixel`, `etch_slug`, `etch_image`, `etch_fx`, `etch_kawase`) to bound PSO compilation cost and register pressure. Never edit `shaders/*.hlsl` without regenerating matching DXIL, SPIR-V, and MSL headers.
- **Adaptive Hybrid Text & Vector Geometry**:
  - Unscaled, unrotated small UI/code text uses the single-channel `R8_UNORM` subpixel-phased hinted glyph atlas with polarity-calibrated stem darkening so multi-color UI text batches into a single draw call (with explicit opt-in LCD subpixel mode for low-DPI RGB panels). Scaled or animated layers lock to continuous `Slug` curves so zoom animations never snap glyph weights.
  - Large, scaled, or rotated text, SVG icons, lazy built-in icons (`builtin_icon` / `etch_builtin_icon`), and `EvenOdd`/stroked/dashed filled paths (normalized and expanded in C++) evaluate via Slug GPU quadratic Beziers, paired with optical variable system font probing across Windows, macOS, and Linux.
  - Glyph atlases, color-emoji sprites, `ShapeCache`, and static curve caches MUST remain memory-bounded via LRU eviction and hysteresis (enforced in `tests/`), growing `std::span`-backing buffers strictly at frame boundaries (`*_begin_frame()`).
- **Elastic Restraint != Hardcoded Deadlock (Memory, VRAM & Power Discipline)**:
  - Keep idle footprints lean via **small-start geometric growth, frame-arena temporaries, and high-water LRU eviction** — NEVER impose tiny fixed stack/struct array caps that silently truncate tables, grids, fonts, icons, blur slices, IME text, or accessibility trees.
  - Prefer low-power integrated GPUs by default (`ContextDesc::prefer_high_performance_gpu = false`), keep secondary windows non-blocking on swapchain acquire/present, upload GPU data via ring/slice sub-allocations rather than cycling full-capacity buffers, and release idle transient offscreen render targets automatically.
  - Separate transient interaction state (hover/press GC) from persistent widget state (`scroll`, `open`/collapse, editor/text selections retained via LRU across hidden tabs).
- **2-Pass Layout, Selection, Media & Native Bridges**:
  - Maintain immediate-mode ergonomics backed by `src/etch_layout_engine.cpp` (Flexbox with baseline alignment and proportional `flex_grow`, 2D Grid with explicit `col_start`/`row_start`, dense placement, and `z_index`-ordered overlapping cells, `Absolute` / `Fixed` / `Sticky` positioning, and floating anchors), scroll-isolated subtree caching, cross-block selection groups, BiDi visual caret movement, UTF-8 IME clauses/surrounding text, Unicode 17 GB9c grapheme boundaries, and a **single** 2×3 inverse-affine occlusion hitbox tree serving pointer hit-testing, OS drop targets, custom titlebar drag exclusion, `element_geometry()`, and `screen_to_element_local()`.
  - Keep animated GIF/WebP playback and `VideoSurface` / opt-in native decoders (`ETCH_ENABLE_NATIVE_VIDEO=ON`) + synchronized native PCM audio (`video_surface_audio` / `etch_video_surface_audio`, zero audio devices/streams when muted or idle) free of idle polling on hidden or reduced-motion surfaces; keep cross-platform accessibility bridges (Windows UIA, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility`, AccessKit C 0.24) backed by the O(1) snapshot node-ID index; keep outbound OS drags (`start_os_drag_*`) and `FileDialogInbox` channels strictly scoped to their owners.

Standalone CLI, generator and packaging code may use scoped resources and standard containers outside the frame loop. Keep exceptions and RTTI off. Review cold-path size, startup cost and error cleanup separately. Resource budgets must reject oversized requests with actionable diagnostics or provide a complete fallback; never silently drop data.

## 2. Anti-Over-Defensive Programming Mandate
1. **Validate untrusted caller inputs ONCE at public `etch::` / `etch_` API boundaries**.
2. **Inside internal helpers (`src/etch_*.cpp`), trust established caller invariants** — do not litter hot paths with redundant null checks, `uint64_t` overflow ceremonies on GPU-bounded dimensions, RAII wrapper classes, `std::optional`/`std::variant`/`std::expected`, or defensive heap copies.
3. **Focus strictly on real systems defects**: C++ UB, dangling pointers across `StateMap` rehashes or `Arena` rewinds, UTF-8 codepoint splits, SDL3/IME state desyncs, and `SDL_GPU` synchronization/lifetime bugs.

## 3. Verification Discipline (Functional + Memory + Visual Craft)
- During development run the affected checks first. Rebuild the affected targets; for interaction and rendering changes exercise both GPU backends and inspect the changed views. Keep the first failure and any repeat results separately.
- Full CI and release gate: compile cleanly under `/W4 /permissive- /GR- /EHs-c- /utf-8` (0 warnings) in both Unity (`-DETCH_UNITY_BUILD=ON`) and true Modular (`-DETCH_UNITY_BUILD=OFF`) modes.
- Before release, run `ctest --test-dir build --output-on-failure` and headless examples (`sandbox`, `etch_studio`, `etch_showcase`) on both `direct3d12` and `vulkan`.
- Visually inspect rendered PNGs under ignored `.ci/` for typography contrast, alignment, shadows, vibrancy blur, and absence of clipping/aliasing defects, and verify draw-call/memory telemetry stays within test-enforced budgets.
- Leave `git status --porcelain` completely empty after commits; keep transient renders and scratch caches strictly inside ignored `.ci/`.

## 4. Packaging, Modularity & Release Discipline
- Keep modules cohesive behind `src/etch_internal.h`; forbid nested `#include "*.cpp"` outside `src/etch_unity.cpp`, forbid compiling `src/etch_unity.cpp` when `ETCH_UNITY_BUILD=OFF`, and keep internal white-box test helpers in `tests/etch_internal_checks.cpp` (out of production `etch.lib`).
- Keep zero `.h`/`.hpp` files in `examples/`. Public headers must expose no test/injection hooks or private dependencies; `<etch/etch_c.h>` must remain strict C99 (`<stdbool.h>`, `<stddef.h>`, `<stdint.h>` only) with `ETCH_API` and versioned `struct_size` descriptors.
- **Single Source of Truth & No Auto-Version-Bumping**: Sync `project(etch VERSION ...)` with `ETCH_VERSION_*` / `ETCH_ABI_VERSION` in `etch.h` and `etch_c.h` and `CHANGELOG.md`. Compose runtime version labels from `ETCH_VERSION_STRING`. Record routine features, fixes, and refactors under `## [Unreleased]` in `CHANGELOG.md` — **never bump version or ABI numbers unless the user explicitly asks to cut a release**. Keep test files semantically named (never `checks_v*.h` or `checks_phase*.h`).
- **Agent Execution Protocol (`pstack`)**: When `pstack` is installed, run non-trivial engineering tasks in `poteto-mode` by default — read `poteto-mode/SKILL.md` and the matching `playbooks/<name>.md` before coding, and re-read the active playbook after context compaction instead of relying on summary memory.
- **0.x Developer Preview Architecture Policy**: While major version is `0`, optimize for clean end-state architecture over backward compatibility: subtract non-core modules first, migrate callers and delete legacy APIs in the same wave, and keep demo-grade / "exists-in-name-only" features out of the core library.
- Keep `LICENSE`, `THIRD_PARTY_NOTICES.md` (covering every `third_party/*` library), `README.md`, `docs/QUICKSTART.md`, `CHANGELOG.md`, `CLAUDE.md`, and `AGENTS.md` accurate.

## 5. `/correct` Rule-to-Gate Mapping

| Rule / Failure Class | Architectural Invariant | Mechanical Gate |
|---|---|---|
| Orthodox C++20 & pure C99 ABI purity | Zero exceptions/RTTI/forbidden STL headers; `<etch/etch_c.h>` includes only `<stdbool.h>`, `<stddef.h>`, `<stdint.h>` with `struct_size` versioning | Compiler flags, `repo_guardrails`, `c99_abi_smoke`, `downstream_consumers` |
| GPU struct alignment & shader parity | All GPU structs `alignas(16)` (`sizeof(T) % 16 == 0`); precompiled DXIL/SPIR-V/MSL headers match `shaders/*.hlsl` | `static_assert`, `etch_tests` (`headless_gpu_invariants`), D3D12 + Vulkan runs |
| Elastic restraint vs hardcoded deadlocks | Dynamic pools and frame-arena buffers instead of small fixed arrays across tables, grids, titlebars, fonts, icons, IME, UIA, and blur slices | `etch_tests --suite=elastic_restraint` (`tests/checks_elastic_restraint.h`) |
| Dynamic pool bounds & span lifetimes | Iterate dynamic pools up to live `*_cap` (never `kMax*`); grow `std::span`-backing storage (`ShapeCache`) only at frame boundaries | `etch_tests` (`layout_clay_flex_grid`, `widgets_and_dockspace`, `elastic_restraint`) |
| Cache stability & state retention | Transient vs persistent `StateMap` retention, atlas burst hysteresis & LRU eviction, scroll-isolated `SubtreeCache` | `etch_tests` (`widgets_and_dockspace`, `elastic_restraint`) |
| Vector geometry & unified occlusion | C++ `EvenOdd` winding & stroke/dash expansion; single 2×3 inverse-affine hitbox tree for hit-test, drop, titlebar, and local coords | `etch_tests --suite=elastic_restraint` GPU pixel readback & occlusion checks |
| Media, explicit Grid, IME/GB9c, OS drag-out & 5-platform A11y | Animated GIF/WebP, `VideoSurface` & synchronized native PCM audio (`ETCH_ENABLE_NATIVE_VIDEO=ON`) idle/reduced-motion discipline; explicit Grid `col_start`/`row_start`/dense; UTF-8 IME clauses & GB9c; `start_os_drag_*`; O(1) A11y snapshot ID index & `FileDialogInbox` isolation | `etch_tests` (`layout_clay_flex_grid`, `input_and_clipboard`, `text_and_editor`, `accessibility`, `media_and_video`, `headless_gpu_invariants`), D3D12 + Vulkan runs |
| SemVer, `[Unreleased]` policy & true dual build modes | Version sync + `## [Unreleased]`, semantic test names, no nested `.cpp` includes, `etch.lib` free of test symbols, clean worktree | `repo_guardrails`, Unity + Modular Release builds, `git status --porcelain` |
