# Etch engineering rules

Read `CLAUDE.md` first. Apply these rules to code changes, reviews, and optimizations. Keep capacities, cache sizes, and pixel thresholds in `src/etch_internal.h` and `tests/`.

## 1. C++20 and rendering

- Use designated initializers, `std::span`, `constexpr`, basic operators on `Vec2` and `Vec4`, and plain aggregates in the core and frame loop.
- Disable exceptions and RTTI. Do not use virtual widget hierarchies, heavy template metaprogramming, or per-frame heap storage such as `std::vector`, `std::string`, `std::function`, and `std::shared_ptr`.
- Apply `alignas(16)` and `static_assert(sizeof(T) % 16 == 0)` to every GPU uniform and storage record, including `etch::Prim`, `GlobalsUniform`, clips, gradients, and styles. Never use a 12-byte `float3` or `Vec3`.

### GPU buffers and shaders

- Keep `sizeof(etch::Prim) == 64`. Index auxiliary clip and gradient data in frame buffers through `ClipShapeGpu` and `GradientStopGpu`. Keep analytic layered and inset shadows. Resolve 2D subtree transforms on the CPU.
- Keep `etch_quad`, `etch_subpixel`, `etch_slug`, `etch_image`, `etch_fx`, and `etch_kawase` separate to limit pipeline compilation cost and register pressure. Regenerate the DXIL, SPIR-V, and MSL headers whenever you edit `shaders/*.hlsl`.

### Text and vector graphics

- For small, unscaled, unrotated UI and code text, batch colors with the hinted `R8_UNORM` glyph atlas. Preserve subpixel phases and adjust stem darkening for text polarity. Keep LCD subpixel rendering opt-in for low-DPI RGB panels.
- Use Slug quadratic Beziers for large, scaled, rotated, or animated text, SVG icons, and lazy `builtin_icon` and `etch_builtin_icon` lookups. Keep variable system font detection on Windows, macOS, and Linux. Normalize `EvenOdd` paths and expand strokes and dashes in C++ before GPU rendering.
- Bound glyph atlases, emoji sprites, `ShapeCache`, and static curve caches with LRU eviction and hysteresis. Grow storage behind `std::span` only at frame boundaries in `*_begin_frame()`.

### Memory and power

- Start pools small, grow geometrically, and evict least recently used entries at the high-water mark. Use the frame arena for temporary data. Never truncate tables, grids, fonts, icons, blur slices, IME text, or accessibility trees to fit a fixed array.
- Prefer integrated GPUs by default with `ContextDesc::prefer_high_performance_gpu = false`. Keep swapchain acquisition and presentation nonblocking for secondary windows. Upload slices through ring buffers and release idle transient render targets.
- Recycle stale hover and press state separately. Retain scroll positions, expansion state, and editor and text selections across hidden tabs under the LRU budget.

### Layout, input, and platform integration

- Keep immediate-mode declarations and two-pass layout in `src/etch_layout_engine.cpp`. Preserve Flexbox baselines and proportional `flex_grow`. Grid supports `col_start`, `row_start`, dense placement, and `z_index` ordering for overlapping cells. Preserve `Absolute`, `Fixed`, `Sticky`, floating anchors, and scroll-isolated subtree caching.
- Preserve cross-block selection, bidirectional visual caret movement, UTF-8 IME clauses and surrounding text, and Unicode 17 GB9c grapheme boundaries.
- Use one hitbox tree with 2×3 inverse affine transforms for pointer hits, OS drops, title bar drag exclusions, `element_geometry()`, and `screen_to_element_local()`.
- Suspend GIF, WebP, and `VideoSurface` polling on hidden or reduced-motion views. Keep native decoders opt-in with `ETCH_ENABLE_NATIVE_VIDEO=ON`. Synchronize PCM audio through `video_surface_audio` and `etch_video_surface_audio`. Keep devices and streams closed when muted or idle.
- Use the snapshot node-ID index for constant-time accessibility lookup on Windows UIA, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility`, and AccessKit C 0.24.
- Scope `start_os_drag_*` and `FileDialogInbox` to their owners.

Outside the frame loop, standalone CLI tools, generators, and packagers may use scoped resources and standard containers. Keep exceptions and RTTI off. Review binary size, startup cost, and error cleanup. If a request exceeds a resource budget, provide a complete fallback or reject it with a diagnostic that explains the remedy.

## 2. Input validation and lifetimes

1. Validate untrusted inputs once at public `etch::` and `etch_` entry points.
2. Trust those checks in `src/etch_*.cpp` helpers. Keep redundant null checks, overflow checks on GPU-bounded dimensions, RAII wrappers, `std::optional`, `std::variant`, `std::expected`, and defensive heap copies out of hot paths.
3. Check for undefined behavior, pointers invalidated by `StateMap` rehashes or `Arena` rewinds, split UTF-8 code points, SDL3 and IME state mismatches, and `SDL_GPU` synchronization and lifetime errors.

## 3. Verification

- Rebuild affected targets and run focused checks first. For interaction and rendering changes, exercise both GPU backends and inspect the changed views. Record the first failure separately from reruns.
- For CI and release, compile without warnings under `/W4 /permissive- /GR- /EHs-c- /utf-8` with both `-DETCH_UNITY_BUILD=ON` and `-DETCH_UNITY_BUILD=OFF`.
- Before release, run `ctest --test-dir build --output-on-failure` and headless examples (`sandbox`, `etch_studio`, `etch_showcase`) on both `direct3d12` and `vulkan`.
- Inspect PNGs in `.ci/` for text contrast, alignment, shadows, blur, clipping, and aliasing. Compare draw calls and memory use with the budgets in the tests.
- Keep temporary renders and caches in the ignored `.ci/` directory. After commits, `git status --porcelain` must be empty.

## 4. Packaging and releases

- Share internal declarations through `src/etch_internal.h`. Only `src/etch_unity.cpp` may include `.cpp` files. Exclude it when `ETCH_UNITY_BUILD=OFF`. Keep internal test helpers in `tests/etch_internal_checks.cpp` and out of `etch.lib`.
- Keep `.h` and `.hpp` files out of `examples/`. Exclude test hooks and private dependencies from public headers. Keep `<etch/etch_c.h>` C99-compatible with only `<stdbool.h>`, `<stddef.h>`, and `<stdint.h>`. Use `ETCH_API` and version descriptors with `struct_size`.
- Keep `project(etch VERSION ...)`, `ETCH_VERSION_*`, and `CHANGELOG.md` in sync. Match `ETCH_ABI_VERSION` across `etch.h` and `etch_c.h`. Build runtime labels from `ETCH_VERSION_STRING`. Record routine changes under `## [Unreleased]`. Never bump the version or ABI unless the user explicitly requests a release.
- Name tests by behavior. Do not use `checks_v*.h` or `checks_phase*.h`.
- When `pstack` is installed, use `poteto-mode` by default for nontrivial engineering tasks. Read `poteto-mode/SKILL.md` and the matching `playbooks/<name>.md` before coding. Reread the active playbook after context compaction.
- During 0.x, prioritize the target architecture over backward compatibility. Remove non-core modules first. Migrate callers and delete obsolete APIs in the same change. Keep demos and incomplete implementations out of the core library.
- Maintain `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md`, `docs/QUICKSTART.md`, `CHANGELOG.md`, `CLAUDE.md`, and `AGENTS.md`. Cover every library in `third_party/` in the notices.

## 5. Checks by rule (`/correct`)

| Rule | Requirement | Checks |
|---|---|---|
| C++20 and C99 | Disable exceptions and RTTI. Enforce header and descriptor rules. | Compiler flags, `repo_guardrails`, `c99_abi_smoke`, `downstream_consumers` |
| GPU layout and shaders | Check 16-byte alignment and regenerate shader headers. | `static_assert`, `headless_gpu_invariants`, D3D12 and Vulkan runs |
| Pool growth | Exercise large tables, grids, title bars, font and icon sets, IME data, UIA trees, and blur groups. | `etch_tests --suite=elastic_restraint` in `tests/checks_elastic_restraint.h` |
| Pool bounds and span lifetimes | Iterate to the live `*_cap`, never `kMax*`. Grow `ShapeCache` storage at frame boundaries. | `layout_clay_flex_grid`, `widgets_and_dockspace`, `arena_and_elasticity` |
| Cache and state retention | Check `StateMap` retention, atlas hysteresis, LRU eviction, and scroll isolation in `SubtreeCache`. | `widgets_and_dockspace`, `etch_tests --suite=elastic_restraint` |
| Vector geometry and hit testing | Check `EvenOdd` winding, stroke expansion, and transformed hitboxes. | `headless_gpu_invariants`, `etch_tests --suite=elastic_restraint` |
| Grid, input, and accessibility | Check explicit placement, IME, GB9c, OS drags, and semantic nodes. | `layout_clay_flex_grid`, `ime_clauses`, `unicode_bidi_grapheme`, `text_buffer_and_code_editor`, `os_drag_source`, `a11y_semantic_tree` |
| Media | Check animation deadlines and video playback. Enable `ETCH_ENABLE_NATIVE_VIDEO` for native decoding and PCM audio. | `media`, `headless_gpu_invariants`, D3D12 and Vulkan runs |
| Releases | Check version sync, `## [Unreleased]`, test names, `.cpp` includes, test symbols, and the worktree. | `repo_guardrails`, unity and modular Release builds, `git status --porcelain` |
