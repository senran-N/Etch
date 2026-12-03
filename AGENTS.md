# AGENTS.md — Etch Engineering Contract for Codex & Automated Agents

Read `CLAUDE.md` first. Every code change, architecture review, or optimization in this repository MUST obey the rules below.

## 1. Orthodox C++20 & GPU Architecture Constraints
- Allowed C++20 subset: designated initializers, `std::span`, `constexpr`, basic operator overloads on `Vec2`/`Vec4`, and simple POD/aggregate structs.
- Forbidden: exceptions (`try`/`catch`/`throw`), RTTI (`dynamic_cast`/`typeid`), virtual widget inheritance trees, heavy templates/metaprogramming, and per-frame heap containers (`std::vector`, `std::string`, `std::function`, `std::shared_ptr`).
- Every GPU buffer struct (`etch::Prim` = 64 B, `GlobalsUniform` = 32 B, auxiliary style/clip/gradient/shadow/transform structs) must remain `alignas(16)` with `static_assert(sizeof(T) % 16 == 0)`. Never use 12-byte `float3`/`Vec3`.
- **Lean Multi-Pipeline GPU + Indexed Aux Buffers**:
  - Keep `etch::Prim` 64 B for fast common primitives, paired with indexed frame-arena GPU auxiliary buffers (`ClipShapeGpu`, `GradientStopGpu`), multi-layer/inset `PrimKind::Shadow` primitives (`BoxDesc::shadows[4]` + `elevation`), and CPU-resolved 2D subtree affine transforms (`VisualLayerNode`).
  - Keep shaders split across six small, focused micro-shaders (`etch_quad.hlsl`, `etch_subpixel.hlsl`, `etch_slug.hlsl`, `etch_image.hlsl`, `etch_fx.hlsl`, `etch_kawase.hlsl`) to minimize GPU driver PSO compilation memory and VGPR pressure.
- **Adaptive Hybrid Text Architecture**:
  - Small axis-aligned UI/code text (`logical_px <= 24.5f && phys_px <= 48.5f`, unscaled/unrotated): single-channel `R8_UNORM` 4× X-phase hinted glyph atlas with polarity-calibrated stem darkening (1 draw call across all text colors, 1/4 VRAM, cross-platform consistent). When a `Layer` scales or animates (`scale != 1` or `animating`), lock to continuous `Slug` curves to prevent mid-animation weight snaps.
  - Low-DPI (`1.0x`) standard RGB LCD opt-in: optional 3-channel LCD subpixel path when explicitly requested; never regress standard multi-color UIs back to 40+ draw calls.
  - Large (`> 24.5 px` logical or `> 48.5 px` physical), scaled, rotated text, SVG icons, lazy built-in icons (`builtin_icon` / `etch_builtin_icon`), `EvenOdd`/stroked/dashed filled paths (normalized & expanded in C++ without `.hlsl` edits), and dynamic vectors: Slug GPU quadratic Beziers, paired with optical variable system fonts (`SegUIVar.ttf` / `SFNS.ttf`) for distinct 400/500/600/700 UI weights.
  - Enforce bounded atlas memory with frame-stamped LRU eviction and small stripe uploads: steady `2048×2048` / burst `4096×2048` `R8` atlas with `>= 120`-frame hysteresis before burst shrink-back (zero CJK thrashing), LRU color-emoji sprite slot reuse, elastic `ShapeCache` (`1,024 -> 8,192` entries / `65,536` glyphs grown only at frame boundaries), and `32 MiB` static Slug glyph GC.
- **Elastic Restraint != Hardcoded Deadlock (Memory, VRAM & Power Discipline)**:
  - Keep idle/small-window footprints tiny via **small-start geometric growth, frame-arena temporaries, and high-water LRU eviction** — NEVER impose arbitrary tiny fixed stack/struct caps that silently drop consumer data or break real apps.
  - Prefer low-power GPU by default (`SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN = true`), with opt-out via `ContextDesc`; keep secondary windows non-blocking (`MAILBOX`/`IMMEDIATE` + non-blocking swapchain acquire) so they never stall a high-refresh primary window.
  - Use small initial reserves with geometric growth (`max_prims = 2048`, `frame_arena = 512 KiB`, hot/cold `WidgetState` split, dynamic `Table` up to 512 cols, frame-arena `Grid`, dynamic titlebar client rects, font slots `32 -> 256` with 16-hop fallback, vector icons `32 -> 4096` with `unregister_icon` reuse & 8 layers/4 color slots, `1024 B` IME composition, dynamic Win32 UIA up to `8,192` nodes, dynamic `FilterBlurGroup` slices up to 64).
  - Use slice/ring GPU uploads (never `cycle = true` on full multi-megabyte buffers for tiny frames) and automatic idle release for all transient offscreen render targets (`depth_tex`, `scene_tex`, `blur_ping/pong`, `filter_slices`).
  - Retain persistent `WidgetState` (`scroll`, `open`/collapse, editor/text selection) across hidden tabs up to the `16,384`-entry LRU high-water mark while recycling purely transient hover/press entries after `600` unseen frames and clearing stale `hover_t`/`press_t` on return.
- **Owned 2-Pass Layout, Selection & Occlusion Hitbox Architecture**:
  - Maintain Etch's immediate-mode ergonomics backed by `src/etch_layout_engine.cpp` (Flexbox with `AlignY::Baseline`/`AlignSelf::Baseline` and explicit `flex_grow` proportional remaining-space distribution, 2D Grid with `col_span > 1` `Fit` distribution, `PositionMode::Absolute` + `absolute_scrolls_with_parent`, `PositionMode::Fixed`, `PositionMode::Sticky`, and Anchor floating), scroll-isolated dirty-subtree replay caching, cross-block text selection groups (`begin_selection_group` / `end_selection_group`), BiDi visual caret navigation, and a single unified 2×3 inverse-transformed occlusion hitbox tree (`HitboxEntry`, serving pointer hit-testing, OS drop targets, custom titlebar drag exclusion, `element_geometry()`, and `screen_to_element_local()`).

## 2. Anti-Over-Defensive Programming Mandate (Strict)
You are valued for C++ systems precision, NOT defensive boilerplate. Apply rigor selectively:
1. **Validate untrusted caller inputs ONCE at public `etch::` / `etch_` API boundaries** (`create_context`, `text`, `text_input`, `begin_frame`, etc.).
2. **Inside anonymous-namespace helpers** in `src/etch_*.cpp`, **trust established caller invariants** — do NOT add redundant `if (!ptr)` or repetitive clamping where the caller already guarantees validity.
3. **NEVER propose or insert**:
   - `uint64_t` overflow-checking ceremonies for GPU-bounded viewport/texture dimensions,
   - RAII wrapper classes, `std::optional`/`std::variant`/`std::expected`, or verbose helper layers,
   - Extra heap allocations or fallback copies inside hot paths.
4. **Focus strictly on real, high-signal defects**:
   - C++ undefined behavior (pointer formation past one-past-end, data races, strict aliasing, uninitialized reads),
   - Dangling pointers / lifetime hazards (stack strings outliving a frame, `StateMap` rehash pointer invalidation, `Arena` mark/reset misuse),
   - UTF-8 codepoint boundary splits and SDL3/IME state-machine desyncs,
   - `SDL_GPU` lifetime, transfer buffer cycling/sizing, pipeline/blend state, VRAM leaks, and synchronization contracts.

## 3. Verification Discipline (Functional + Memory + Visual Craft)
- All changes must compile with `/W4 /permissive- /GR- /EHs-c- /utf-8` (0 warnings) and pass `sandbox.exe --headless`, `etch_studio.exe --headless`, and `etch_showcase.exe --headless` on both `direct3d12` and `vulkan`.
- Run `ctest --test-dir build --output-on-failure`, including `c99_abi_smoke`, `repo_guardrails` and, when installation is enabled, `downstream_consumers`.
- **Inspect actual runtime metrics & pixels** on rendering/memory changes:
  - Verify single-window Peak Working Set / Private Commit stays within budget and standard UI Draw Calls remain in single digits (`≤ 8` DC).
  - Visually inspect rendered PNGs under ignored `.ci/` for real aesthetic quality (dark-on-light & light-on-dark text weight/contrast, crisp downscaled textures, shadow depth, vibrancy blur clarity, scrollbar refinement, alignment/spacing).
- Before committing, review all uncommitted diffs thoroughly and verify clean builds & tests. After committing, `git status --porcelain` must be empty; keep transient screenshots strictly under ignored `.ci/`.

## 4. Architecture, Packaging & Anti-Toy Guardrails
- No hard total or per-file line-count caps. Keep modules cohesive behind `src/etch_internal.h` and split by responsibility (`etch_input.cpp`, `etch_window_chrome.cpp`, `etch_a11y_win32/macos/linux.cpp`, etc.); support both true independent multi-TU compilation (`-DETCH_UNITY_BUILD=OFF`, never compiling `src/etch_unity.cpp` or nested `.cpp` includes) and optional single-TU unity builds (`-DETCH_UNITY_BUILD=ON`). Keep internal test helpers strictly outside production `etch.lib` (`tests/etch_internal_checks.cpp`).
- Keep zero `.h`/`.hpp` files in `examples/`; shared regression checks belong in `tests/` and engine internals in `src/`.
- Public headers expose only the public API: no `inject_` hooks, internal testing headers, HarfBuzz/stb/private headers, or forbidden STL headers. `include/etch/etch_c.h` must remain strict C99 and include only `<stdbool.h>`, `<stddef.h>`, and `<stdint.h>`, with `ETCH_API` export macros and versioned `struct_size` ABI fields on public descriptors. Keep private include paths private in both installed and `add_subdirectory` consumers.
- Follow SemVer 2.0.0. `project(etch VERSION ...)` and public `ETCH_VERSION_*` / `ETCH_ABI_VERSION` macros in both `include/etch/etch.h` and `include/etch/etch_c.h` are the matching Single Source of Truth, with a matching changelog heading (`v0.1.0`, `ETCH_ABI_VERSION = 1`). Compose runtime version labels from `ETCH_VERSION_STRING`; never hardcode version literals in source/tests.
- **Release Cadence & No Auto-Version-Bumping**: Never bump `project(etch VERSION ...)`, `ETCH_VERSION_*`, or `ETCH_ABI_VERSION` during normal feature, bugfix, or refactor tasks. Record unreleased work under `## [Unreleased]` in `CHANGELOG.md`; bump version numbers ONLY when the user explicitly requests cutting a release. Keep test headers semantically named (never add `tests/checks_v[0-9]*.h` or `tests/checks_phase[0-9]*.h`).
- Use out-of-source builds. Builds, installs, tests and reviews must preserve worktree cleanliness: no root PNGs, no source-tree `*.vectors.png`, no tracked build artifacts. Keep local CI caches in ignored `/.ci/`.
- Keep `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md`, `CHANGELOG.md`, `CLAUDE.md`, and `AGENTS.md` nonempty and accurate. Cover every `third_party/*` dependency in `THIRD_PARTY_NOTICES.md` (dotfiles and the local `dxc` tool directory are excluded).
- Verify positive and negative cases: valid repositories and both downstream consumption paths must pass, while deliberate rule violations in isolated temporary fixtures must fail with the offending file and rule. Never inject failures into tracked source files.

## 5. `/correct` Rule-to-Enforcement Mapping Table
Every recurring engineering rule in this repo maps to a concrete mechanical gate rather than memory alone:

| Rule / Failure Class | Architectural / Code Invariant | Mechanical Gate (Build / CI / Test) |
|---|---|---|
| Orthodox C++20 & pure C99 ABI purity | Zero exceptions/RTTI/forbidden STL headers; `<etch/etch_c.h>` includes only `<stdbool.h>`, `<stddef.h>`, `<stdint.h>` with `struct_size` versioning | Compiler flags `/W4 /permissive- /GR- /EHs-c- /utf-8`, `repo_guardrails`, `c99_abi_smoke`, `downstream_consumers` (`find_package` + `add_subdirectory`) |
| GPU struct alignment & shader parity | All GPU structs `alignas(16)` with `static_assert(sizeof(T) % 16 == 0)`; never edit `shaders/*.hlsl` without regenerating matching DXIL/SPIR-V/MSL headers | Compile-time `static_assert`, `etch_tests` (`headless_gpu_invariants`), dual-backend D3D12 + Vulkan runs |
| Elastic restraint vs hardcoded deadlocks | Replace small fixed stack/array caps (`Table` 16 cols, `Grid` 128 tracks, titlebar 128 rects, 8 filter slices, static font registration flags) with frame-arena buffers or small-start geometric pools | `etch_tests --suite=elastic_restraint` (`tests/checks_elastic_restraint.h`: 32-col Table, 150-col/200-row Grid, >128 titlebar widgets, >64 fonts, >1024 icons + reuse, 400B IME, 10 blurred layers) |
| Dynamic pool bounds vs `kMax*` over-read | Iterate dynamically grown tables (`slots`, `vector_icons`, `filter_slices`) up to live `*_cap`, never `kMax*` | `etch_tests` (`layout_clay_flex_grid`, `widgets_and_dockspace`, `--suite=elastic_restraint`) |
| Frame-boundary growth for borrowed spans | Never `realloc` storage backing `std::span` views mid-frame (`ShapeCacheBank::glyphs`); grow only at `*_begin_frame()` based on prior-frame demand | `etch_tests` (`widgets_and_dockspace` `atlas test4`) |
| Cache/state thrashing & premature eviction | Split transient vs persistent `StateMap` retention (`600f` vs `16,384` LRU), enforce `>= 120`-frame burst hysteresis on `R8` atlas, scope `SubtreeCache` scroll invalidation to hovered/active subtrees | `etch_tests` (`widgets_and_dockspace` `atlas test3`/`test4`, `--suite=elastic_restraint` 650-frame tab retention, 2,000-char CJK, SubtreeCache scroll isolation) |
| Geometric vector fill/stroke & transform correctness | Normalize `EvenOdd` contours & expand stroked/dashed paths in C++; route hit-testing, OS drop occlusion, titlebar drag exclusion, and `screen_to_element_local()` through the single 2×3 inverse affine hitbox tree | `etch_tests --suite=elastic_restraint` GPU pixel readback (EvenOdd donut, uniform semi-transparent miter join, dashed gaps), affine `screen_to_element_local`, and Fixed/Absolute occlusion tests on D3D12 + Vulkan |
| SemVer, anti-version-inflation, worktree cleanliness & true dual build modes | Sync `CMakeLists.txt`, `etch.h`, `etch_c.h`, `CHANGELOG.md` (`## [Unreleased]` + release heading); never auto-bump version/ABI on normal tasks; forbid `tests/checks_v*.h` & `tests/checks_phase*.h`; zero root PNGs or example headers; forbid nested `#include "*.cpp"` outside `etch_unity.cpp` and forbid `etch_unity.cpp` when `ETCH_UNITY_BUILD=OFF`; keep internal test code out of `etch.lib` | `repo_guardrails`, `git status --porcelain`, Unity (`-DETCH_UNITY_BUILD=ON`) + True Multi-TU (`-DETCH_UNITY_BUILD=OFF`) Release builds |
