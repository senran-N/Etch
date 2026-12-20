# Changelog

All notable changes to Etch are documented in this file.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

Ongoing feature, bugfix, and refactor work accumulates under `[Unreleased]`
without bumping `ETCH_VERSION_*` or `ETCH_ABI_VERSION`; version numbers advance
only when an explicit release is cut.

## [Unreleased]

## [0.3.1] - 2026-12-20

Developer preview (`ETCH_ABI_VERSION = 3`). Rebuild native clients with the matching headers and library.

- Rebuild C clients with the current header. The inline `etch_box_desc_default()` calls `etch_box_desc_init`. The old by-value export is gone. A zero `struct_size` now uses the current box layout, including explicit grid positions.
- Keep measured columns separate from preset order and frozen-column settings. Failed declarations preserve the last successful layout. Nested tables retain their source widths across metadata growth.
- Share column sizing between regular and merged tables. Center a revealed row using its content height and leave space for list padding.
- Preserve the selection for delegated clipboard commands and process later text events on the next frame. Password paste returns the replaced byte range and leaves the selection intact on overflow.
- Exclude editor view zones from the visible text range. On Windows, send plain text to the system text clipboard even when HTML comes first and report checked radios as selected in UI Automation.
- Stop PCM reads while video is hidden. Release audio resources on hide, pause, mute, zero volume or reduced motion. Synchronous readback traces now end at GPU submission, before waiting for pixels or encoding PNGs.

- Reuse HarfBuzz advances for successive visual rows in eligible long Han and Latin text. Preserve punctuation rules, font fallback and cluster boundaries. Context-dependent breaks still reshape the remaining text.
- Long ASCII paragraphs reuse validated glyph advances across wrapped lines. For a single styled span, Etch checks the advances against HarfBuzz and stops kerning at both style edges. Complex glyph pairs keep the full shaping path.
- Large wrapped inputs scan for line endings with `memchr` and compute cache indices eight bytes at a time. Cached widths still require the full text and typography to match.
- `TableDesc::spans` and `span_row_count` define merged cells. `table_begin_span_cell` takes an index into the validated spans. Check `TableResult::opened` before calling `end_table`. Header dividers support dragging, keyboard resizing, and double-click reset.
- `FrameTraceSample` reports elapsed time through `end_frame` in `update_cpu_us` and through submission in `frame_total_us`. Both fields appear in the C API and JSON traces.
- `SliderDesc` and `EtchSliderDesc` accept hover and active colors, thumb borders, focus ring colors, and corner radii. The default slider keeps its capsule track and round thumb.
- `render_window` and `etch_render_window` now distinguish failed, skipped and submitted frames. Rebuild clients and check for `Submitted` before acknowledging startup. Windows Vulkan defers the swapchain until the window is shown, including explicit renders while hidden.

## [0.3.0] - 2026-12-18

Developer preview (`ETCH_ABI_VERSION = 2`). Rebuild all native consumers because public descriptors, input results and trace records have changed layout.

- Reuse measured widths for unchanged paragraphs in large rich inputs. Bound storage per context, release it after inactivity and bypass reuse for mixed styles, passwords and IME preedit.

- Shape styled TextInput spans for wrapping, pointer hits, selection, carets and rendering. Add list and task markers, remote carets, delegated edit commands, UTF-8 replacement ranges and Windows HTML clipboard fragments. Report the actual composing caret separately from the IME range. Rebuild C and C++ consumers of TextInputHighlight, TextInputDesc and TextInputResult.

- Pin arbitrary table columns to either edge, reveal source cells and retain horizontal windowing between pinned bands. Add per-frame cause flags, source and handler IDs, state slot, write counts, revision, signal binding and focus transitions to native and C99 traces. Provide a synchronous C++ cause observer. Rebuild consumers of TableColumnDesc and FrameTraceSample.

- Guard mapped readback buffers against nested captures and device recreation. Cancel unsubmitted texture copies before teardown.
- Improve muted and code ink separation in both default palettes. Interrupted tweens returning to their origin skip the delay and scale duration by distance.
- Add C and C++ visible-column iteration for horizontally scrolling fixed-track tables, preserving source indices.

- Extend the C and C++ slider descriptors with a vertical track, an optional second endpoint, per-thumb names and a release notification. Add Page Up/Down. Recompile consumers together with Etch.
- Keep accessibility bounds aligned with transformed controls and text, including frozen table cells. Exclude paint overscan from the editor's visible line range and report excess view zones.

- Keep slider output in range across limit changes. Arrow up/down, left/right and accessibility steps reach adjacent values even at a partial final interval. Range normalization alone does not report an edit.
- Give tab bars one keyboard stop and expose Radio, RadioGroup and mixed checkbox semantics. Correct AT-SPI role and state wire values and report the last completed GPU test stage on failure.

## [0.2.7] - 2026-12-17

Patch release (`ETCH_ABI_VERSION = 1`).

- Match modal and popup keyboard ownership to visual stacking, prevent queued accessibility actions crossing modal boundaries, and restore focus on dismissal.
- Synchronize ComboBox selection with keyboard and accessibility focus, and release focus and actions when desktop controls become disabled.

## [0.2.6] - 2026-12-16

Patch release (`ETCH_ABI_VERSION = 1`).

- Route Escape by overlay stacking order, including large stacks, and prevent sheets from blocking their own backdrop. Expose `etch_overlay_accepts_keyboard` / `etch::overlay_accepts_keyboard` to hosts.
- Preserve Tab traversal through cached buttons and links. Restore focus order on replay and rebuild scopes that require live focus restoration.
- Honor table keyboard opt-out, clear disabled header focus, and remove actions from disabled menu items.
- Recover valid UTF-8 fuzzy subsequences when the preferred word boundary leads to a dead end.

## [0.2.5] - 2026-12-15

Patch release (`ETCH_ABI_VERSION = 1`).

- Add `etch_register_overlay` / `etch::register_overlay` so custom floating overlays participate in modal/sheet Escape and backdrop arbitration, and automatically lift `begin_popup` z-index above enclosing modals.
- Decode full UTF-8 codepoints in `etch_fuzzy_match` / `etch::fuzzy_match` so multi-byte queries never false-match across byte boundaries, and clamp `match_count` to the actual positions written into `out_positions`.
- Truncate `etch_text_input` insertions at full UAX #29 grapheme cluster boundaries when approaching buffer capacity, and ignore `Ctrl+X` in password fields to match the disabled Cut context-menu item.
- Resolve accessibility and `element_bounds` geometry from inline rich-text span hitboxes when a semantic node has no box layout entry.

## [0.2.4] - 2026-12-15

Patch release (`ETCH_ABI_VERSION = 1`).

- Keep padded `VirtualList` targets fully visible when `virtual_list_scroll_to_row` aligns to `Top`, `Center`, or `Bottom`, and include all rows intersecting the outer clip even with zero overscan.
- Add `TreeNodeDesc::disabled` and `etch_begin_tree_node_ex` so disabled tree rows clear focus, ignore pointer/keyboard/accessibility activation, and report `A11yState_Disabled`.
- Avoid redundant `hb_font_get_glyph_extents` queries during Slug glyph outline extraction, eliminating HarfBuzz's cold COLR table sanitization stall on first emoji render.
- Keep track sliders at their current value when you press the thumb, and preserve the grab position as you drag it to either end.
- Keep focus on the field clicked to dismiss a popover, so typing works immediately without a second click.
- Keep the focused control in view when Tab or Shift+Tab moves through a scrollable form, including nested scroll areas.
- Save headless PNG screenshots at the requested UTF-8 path on Windows. Non-ASCII filenames could previously be garbled, and existing directories with non-ASCII names could fail to open.
- Keep the caret on the clicked side of a writing-direction boundary. Arrow keys now move through embedded words and numbers without jumping backward or collapsing both ends of the selection to the same position.
- In text inputs and code editors, Left and Right now collapse a selection within a mixed-direction line to the corresponding visual endpoint. This fixes reversed cursor placement in Hebrew or Arabic passages inside English text, and in numbers inside right-to-left text.

## [0.2.3] - 2026-12-13

- Keep text outside bidirectional isolates in the paragraph’s reading order. Resolve mixed-direction brackets and neutral characters across embedding boundaries, including nested isolates. The C ABI remains at 1.

## [0.2.2] - 2026-12-13

Patch release (`ETCH_ABI_VERSION = 1`). Rebuild C++ consumers with the updated control descriptors.

- Negotiate linear SDR and presentation mode when the Windows SDK first claims a window. Reuse a matching live Vulkan swapchain and reconfigure secondary windows when promoted.
- Let a fresh headless context borrow a caller-owned SDL GPU device without sharing UI state or changing the C descriptor layout. Destroy borrowers before resetting or destroying the device.
- Reuse validated D3D12 graphics pipeline blobs across executable locations in the Windows SDK. Bound disk slots, validate adapter/driver and shader state, and release serialized root signatures after use.
- Size GPU streams from the first recorded frame, keep device-only access free of frame buffers and atlases, and reserve the white fallback upload for shader surfaces with unresolved inputs.
- Build Windows CI against the pinned SDL SDK. Match D3D12 probe and renderer power preferences, grow shader-visible heaps with demand, and release Vulkan loader and instance ownership on failed probes as well as normal shutdown.
- Shorten the shared critically damped overlay transition so dialogs and menus become readable sooner, with the same first-frame wake protection and reduced-motion behavior.

- Align plain text, rich ASCII runs and clip bounds after layer translation. Match real system weights for custom primary fonts and invalidate sibling lookups when a font slot is replaced.
- Rasterize Windows grayscale text directly to R8, keep single-channel coverage consistent with moving outlines and icons, and resolve strong fallback faces for supported system families. Restore clear control edges, remove the default focus glow, and keep color-only hover from changing text rasterizers.
- Integrate rounded edge coverage over the pixel footprint in linear light. Composite overlapping canvas fills before clipping, retain the original radii under scrolling, and share unblurred intermediates between disjoint lists. Regenerate native and WebGPU shader artifacts.

- Add type metrics, contrast-checked tone pairs, themed surfaces and role-based motion recipes for native and C99 callers. Derive ambient and contact shadows from the actual theme. Reveal changing content in stable slots; bound wake-up travel for layout and presence animations.

- Separate checkbox and switch target geometry from their painted indicators. Control metrics now include mark, track and minimum target dimensions. Share binary selection progress via `choice_progress` / `etch_choice_progress`, sampled once per ID and frame. Retain intrinsic control entry points.

- Interpolate hover and press fills in premultiplied Oklab, preserve velocity on reversal, and animate retained layout rows. A tooltip chooses its own foreground and skips blank labels. Add `press_background` and `press_border_color` to the versioned box descriptor and expose `interaction_feedback` for synchronized custom content.

- Split standard buttons into a composable shell and native behavior, shared by C++ and C99 consumers. Expose `Color::readable_on` / `etch_color_readable_on` for high-contrast foregrounds on opaque fills. Add coordinated control metrics for fields and actions, soften dark hairlines and distinguish enabled placeholders from disabled text.

## [0.2.1] - 2026-12-10

Patch release (`ETCH_ABI_VERSION = 1`, C99 ABI binary-compatible with `0.2.0`).

- Add opt-in reproducible headless/windowed benchmark harness (`benchmarks/etch_bench.cpp`, `-DETCH_BUILD_BENCHMARKS=ON`) covering resting idle, 100K/1M virtual lists, 600-cell live dashboard, 20K-word per-frame document resize, 1,000-row non-virtualized table, and cold-startup waterfall profiling (`--profile-startup`).
- Add monospace / non-ligature ASCII direct-table fast text shaping (`AsciiFastFont`, `OpenTypeFlag_TabularNums`), sort-free `PrimKind::Rect + GrayscaleText` GPU dual-batch emission, `O(N)` cached 2D grid placement/prefix-sum layout, and zero-redundant-copy `etch_begin_box` / `etch_text` C99 ABI bridges.
- Defer Slug CPU/GPU curve & band buffers and `mirror_linear_sampler` to first use, hoist non-overlapping opaque rects without allocating an Early-Z depth target or depth PSO, start primitive GPU buffers at `kMinPrimCap`, and reclaim idle GPU upload staging transfer buffers after 8 clean frames.

## [0.2.0] - 2026-12-10

Minor release (`ETCH_ABI_VERSION = 1`, C99 ABI binary-compatible with `0.1.x`).

### Added

- Play animated GIF and WebP images from memory or a file with frame deadlines, reduced-motion first-frame freeze, and hidden-surface suspension; draw video through a same-device texture producer (`VideoSurface`) or opt-in native decoders (`ETCH_ENABLE_NATIVE_VIDEO=ON`: Media Foundation, AVFoundation, GStreamer) with GPU import or `CpuUpload`, plus synchronized native PCM audio output (`video_surface_audio` / `etch_video_surface_audio` over SDL audio streams with mute, gain, seek, and playback rate).
- Complete native accessibility platform bridges across Windows UIA, macOS NSAccessibility, Linux AT-SPI2, Android `AccessibilityNodeProvider`, iOS `UIAccessibility` (data-table protocols and native UTF-16 text editing/selection), AccessKit C 0.24 node API migration, and an O(1) snapshot node-ID index.
- Text fields and code editors expose UTF-8 IME clauses, distinguish the active target during composition, and provide surrounding text for native desktop input methods.
- Add native OS drag sources for UTF-8 text, files, and encoded PNG images on Windows and macOS (`start_os_drag_*` / `etch_start_os_drag_*`).
- Add explicit grid row and column starts, overlapping cells ordered by z-index, dense auto-placement, `A11yRole::Grid`/`GridCell`, `emit_a11y_range_node`, and `take_a11y_action` to the C++ and C APIs while preserving `etch_box_desc_default` binary compatibility.
- Experimental wasm32 WebGPU rendering for the built-in Etch pipelines, with an installed-SDK first-frame check. The native showcase and Inlay Web packaging are not part of this change.
- Add opt-in file-dialog result inboxes (`FileDialogInbox` / `etch_create_file_dialog_inbox`) for independent clients of one context. Existing host dialog functions keep their default destination; retiring a private inbox discards pending and late native completions without affecting other owners.

### Changed

- Shader-surface wakeups now inspect only enabled continuous surfaces. Idle applications do not consult a global lock or clock for missing shader deadlines; each surface owns its shader source for GPU recovery.

### Fixed

- Keep two-step command shortcuts in the window and focus scope where they began. Losing focus cancels an unfinished shortcut, including a first key still waiting in the input queue.

- Incoming drags no longer highlight the top-left control before SDL supplies a position. File and text events update the highlighted target.

- Fixed-height controls now stay in their percentage and fractional Grid rows as the window resizes; pointer targets follow the displayed positions.

- A button that becomes disabled now releases keyboard focus without moving focus away from another control. Re-enabling it does not restore focus.

- Windows UI Automation content navigation now exposes a named button once, while its matching caption remains visible to raw and control-view clients.

- Installed SDKs now include the full files linked from the third-party notice index. CMake consumers can stage the same files using `Etch_NOTICE_DIR` and `Etch_NOTICE_FILES`.

- Text fields and the code editor preserve long IME preedit strings instead of cutting off the candidate area at 1023 UTF-8 bytes.

- Text fields and the code editor now move and delete whole Indic conjuncts using Unicode 17 grapheme boundaries (UAX #29, GB9c). A programmatically placed caret snaps to the start of its grapheme; nonempty byte selections remain exact.

## [0.1.3] - 2026-12-07

Patch release (`ETCH_ABI_VERSION = 1`, binary-compatible with `0.1.0`, `0.1.1`, and `0.1.2`).

### Added

- Add HarfBuzz `locl` script/language shaping, OS font fallback probing (DirectWrite, CoreText, Fontconfig), runtime locale/RTL overrides (`set_locale`, `set_layout_direction`, `reset_layout_direction`), full RTL layout and control mirroring, and localized UI strings (`set_ui_strings`).
- Add complete multi-cursor code editor support (atomic multi-edit/undo/redo, per-cursor multiline clipboard copy/paste, comment toggle, line move, indent/unindent, and vertical/word navigation), UTF-8 codepoint-safe regex search and capture replacement (`$0`..`$9`, `$&`, `$$`), and accessible keyboard navigation for tooltips (WCAG 1.4.13 focusable/hoverable/dismissible), tab bars, and cascading submenus (`begin_sub_menu`/`end_sub_menu`).
- Add single-contour self-intersecting and multi-contour intersecting `FillRule::EvenOdd` planar decomposition for filled vector paths.
- Add PNG clipboard image write (`set_clipboard_image` / `etch_set_clipboard_image`) with round-trip `get_clipboard_image` support across headless and windowed modes, and promote drag/MIME drag payloads to `Context` for cross-window drag-and-drop.
- Add macOS native vibrancy (`NSVisualEffectView` for `SystemMica`/`SystemAcrylic`) and native menu bar (`NSMenu`/`NSMenuItem`) integration, plus macOS VoiceOver announcement dispatch (`NSAccessibilityPostNotificationWithUserInfo`).

### Fixed

- Consume Enter when a focused text context-menu item activates, keep keyboard-highlighted items visible in clipped menus, and fit text context menus within very short viewports. Preserve the left capture owner at dock-tab middle-press time, track peak drag distance between frames, and use native pen press coordinates for hit testing.

- Fix `FontSlot` scalar snapshots across dynamic fallback font reallocation, BCP-47 singleton extension/private-use RTL detection (`en-x-arab` and leading `x-arab`), mid-frame locale/RTL layout text-cache invalidation, `Ctrl+X` clipboard failure guards (including embedded NUL preservation across single/multi-cursor editors and `text_input`), plain clipboard invalidation of stale multi-cursor paste metadata and headless MIME entries, merged redo cursor snapshots, iterative flat alternation repetition (`(a|b){128}`, `(é){16}`), shallow 2-curve EvenOdd lens flattening, disabled open submenu eviction, and WCAG 1.4.13 tooltip hover bridge corridors.
- Fix `emoji_reprobe_table` open-addressing probe-chain corruption on LRU eviction (verified with bounded model checking + mutation self-test in `tools/verify_etch_invariants.py`), transactional `maybe_gc_slug_cache` icon `band_offset` commit on OOM rollback, cross-window drag topmost target ownership and stale `event_pointer_pos` clearing, cross-window `DockSpace` transfer (`dock_transfer_pane`), true screen-space `DockTearOffEvent::screen_pos`, and `DockSpace` `pinned`/`dirty`/`badge_color` persistence across transfer and JSON save/load.
- Fix Win32 `set_native_menu_bar` 32-bit FNV-1a ID mapping via per-window Win32 subclassing, Win32 UIA `announce_a11y()` delivery via `UiaRaiseNotificationEvent`, macOS `NSVisualEffectView` backdrop opacity restoration and prior `NSApp.mainMenu` restoration, macOS modifierless menu shortcuts, and honest `false` return on unsupported Linux `set_native_menu_bar`.
- Wire previously ignored public APIs: `ContextDesc::font_size_px`, `TextureDesc::debug_name`, `TextureDesc::premultiplied_alpha`, `CodeInlayHint::col_byte` inline rendering/caret/selection/hit-testing, `FrameTraceSample::text_shape_us`/`shape_cache_hits`/`shape_cache_misses` (including JSON export), and cross-platform `DesktopNotificationDesc` (`tag`, `silent`, macOS `NSUserNotification`, no Windows/Linux double beep).
- Fix Table frozen columns z-order over scrolled cells, multiline `text_input` line-advance alignment, `code_editor` Up/Down/PageUp/PageDown fold skipping, `terminal_grid` `Tab`/`Ctrl+Tab` keyboard capture and press-time right/middle mouse reporting, LCD subpixel text inside blurred `LayerDesc` filter groups, desktop reduced-motion runtime sync (including Win32 UIA `respect_reduced_motion`), ComboBox A11y `value_text`, Linux AT-SPI2 root path/private per-window connections/`Object:Announcement` signature/HiDPI extents/dynamic `GetText` & `Name`, macOS NSAccessibility `ui_zoom` frames/`value_changed` notifications/snapshot child ordering, Android non-CJK script fallback + `AFontMatcher` probing, and UTF-8/UTF-16 boundary-safe truncation across tray, editor, and A11y paths.
- Fix concurrent SVG rasterization and font registration thread safety, POSIX `C.UTF-8` locale normalization, and `AsciiFastFont` neutral RTL bypass.
- Fix Linux `notify_desktop()` fork failure propagation and zombie process leaks via double-fork + `waitpid`, Linux AT-SPI2 idle pump deadline handling in `wait_events()`, and O(1) persistent `NSAccessibilityElement` wrapper reuse on macOS.
- Lift fixed capacity caps across clipboard/drag MIME bundles (`>16`), tray/native menu trees (`>64`/`>256`/`>32`/`>512`), growable `push_command_scope`/`pop_command_scope` shortcut scopes (`>32`), and `PendingA11yAction` `SetValue` text (`>1023` bytes).
- Fix `dock_transfer_pane` tab-array reallocation UAF, cross-window DockSpace pane ID collision isolation, hidden/stale DockSpace tear-off suppression, cross-window dock drag `hover_ui` preservation across source frames, Win32 per-HWND native-menu ownership transfer, macOS app-level native-menu ownership stack restoration, hint-aware wrapped inline inlay layout/height-invalidation/caret/hit-testing, same-frame middle-button edge latching in `terminal_grid`, external `SDL_EVENT_CLIPBOARD_UPDATE` invalidation of multicursor paste signatures, Linux `notify_desktop()` close-on-exec `execvp` failure propagation, Win32 tag-to-shell-ID notification mapping without `0x4348` collision, transactional `create_texture_rgba` premultiplied-alpha tracking rollback, A11y accepted-action preservation across retries, and over-depth (`>16`) menu tree rejection across C++ and C99 APIs.
- Cap wrapped inline inlay hint width so wide or stacked hints keep their attached character visible and hit-testable across layout, paint, caret, and selection; invalidate wrapped editor row heights on exact `wrap_w`/`font_size_px` changes (including `<= 0.5 px` incremental resizes); preserve the destination's original active tab on left/top `dock_transfer_pane` splits and rollbacks; enforce clipped/occluded hitbox eligibility across `accept_drag_payload`, DockSpace drops, and tear-off suppression; latch per-button press coordinates so same-frame outside-press/inside-release edges never fire bogus `terminal_grid` mouse events; store multicursor paste chunk boundaries on the clipboard item via private `application/x-etch-multicursor` MIME data (with CRLF canonicalization) so same-process `SDL_SetClipboardText` replacements never reuse stale boundaries; restrict Win32 `set_native_menu_bar` clears to matching explicit HWND owners; track host menu replacements in the macOS menu stack; use atomic `pipe2(O_CLOEXEC)` on Linux `notify_desktop()`; retry `NIM_ADD` when Win32 `Shell_NotifyIconW(NIM_MODIFY)` fails after Explorer restarts; and add compiled cap-8 `emoji_reprobe_table` property checks plus brace-balanced loop control-flow verification in `tools/verify_etch_invariants.py`.
- Unify wrapped inline inlay hint budgeting per grapheme cluster and subtract the measured grapheme or tab advance so combining-mark hints share one budget and wide tabs stay within the wrap width; preserve the destination's original active tab on same-DockSpace left/top splits and keep `dock_focused_leaf()` pointing at the surviving leaf across splits and collapses; inverse-transform pointer coordinates into leaf/tab-local space for translated DockSpace drop zones; latch mouse release coordinates on `SDL_EVENT_MOUSE_BUTTON_UP` for `accept_drag_payload`, dock drops, and tear-off checks; resolve press targets and `terminal_grid` cell coordinates from latched press positions across all mouse buttons; restore interactive text-span right-clicks by checking winning text span IDs at press/release coordinates; validate raw clipboard bytes before CRLF normalization on multicursor paste to preserve literal `\r`; guard clipboard fallback capacity growth against 32-bit doubling overflow; preserve context-wide `set_native_menu_bar(ctx, nullptr, {})` clearing for secondary Win32 windows while keeping explicit wrong-window clears scoped; exclude all live Etch menus from macOS host-menu replacement snapshots; accept `ECHILD` on Linux `notify_desktop()` when the `execvp` status pipe closes cleanly; and enforce strict allowlist mutation checks on `moved` in `tools/verify_etch_invariants.py`.
- Fix Android OS font fallback compilation (`#if defined(_WIN32) || !defined(__APPLE__)` guard around `fallback_miss_*` and `try_load_os_fallback_for_codepoint`), latch left-button release coordinates for widget and text-span `clicked()` detection across post-release motion, use latched `middle_press_pos` for DockSpace tab middle-click closing, reset `dock_focused_leaf()` on `dock_load_layout_json`, wire localized `UiStringsDesc::undo` and `UiStringsDesc::redo` menu items into `text_input` and `code_editor` context menus, remove the unused duplicate `macos_a11y_value_hash` definition, and sync `.agents/skills/verify-etch-invariants/SKILL.md` counts with `tools/verify_etch_invariants.py`.
- Fix macOS Apple Clang `reinterpret_cast` in `src/etch_a11y_macos.cpp`, tightly trim transparent padding and disable duplicate CoreGraphics font smoothing on grayscale CoreText hinted glyph bitmaps in `src/etch_emoji.cpp`, initialize desktop windows at logical size and call `SDL_SyncWindow` in `src/etch_window.cpp` for async X11/Wayland resize visibility, keep headless `reduced_motion` deterministic across `create_context` and `sync_system_preferences` unless overridden, guard empty window A11y spans in `tests/checks_a11y.h`, forward `VCPKG_INSTALLED_DIR` in `cmake/check_downstream_consumers.cmake`, and run Linux Lavapipe Vulkan CI under `xvfb-run` with auto-discovered `lvp_icd*.json`.

### Removed

- Remove incomplete frame input recorder scaffolding (`start_input_recording` / `stop_input_recording` / `replay_input_recording`), dead Win32 `in_win32_sizemove`/`in_win32_sizing` state, write-only `WindowUiState::gpu_us_hist`, duplicate Linux `libfontconfig.so.1` loader (consolidated with `.ttc` `face_index` support), and redundant flush/empty namespace blocks.

## [0.1.2] - 2026-12-06

Patch release (`ETCH_ABI_VERSION = 1`, binary-compatible with `0.1.0` and `0.1.1`).

### Added

- Add Android and iOS window creation, lifecycle and memory-pressure callbacks, safe-area and keyboard insets, touch density, system text preferences, and haptic feedback.
- Add touch pan scrolling, kinetic fling, elastic overscroll, two-finger Canvas zoom, and long-press recognition.
- Add soft-keyboard input properties, caret avoidance, touch selection handles and edit actions, and Android Back dispatch.
- Add native VoiceOver and TalkBack accessibility bridges and an optional Android SDK Java integration.
- Add `HitboxBehavior::Passive` (`ETCH_HITBOX_PASSIVE`) so layout and decorative containers keep bounds, hover observation, and sibling occlusion without capturing pointer presses/clicks from interactive ancestors or blocking custom window chrome dragging.

### Fixed

- Fit Slug glyph and path rendering within Vulkan 1.0 mobile fragment storage limits by binding their curve and band buffers per batch.

- Honor `HitboxBehavior::Passthrough` consistently in `begin_box` state updates (including under custom window chrome, popups, and modals) so passthrough boxes never register as pointer-capturing elements.
- Skip emitting opaque hitboxes for anonymous (`id == 0`) icons so decorative icons inside passthrough wrappers do not occlude siblings behind them.
- Fix `editor_vlist_splice` shifted chunk reads, `hinted_reprobe_table` convergence starting at `step=0`, sprite `uv_epoch` invalidation on RGBA updates, scrolled `SubtreeCache` bounds/pixel-snap/hover isolation, `Fixed + flex_grow` water-filling, and short virtual-list scroll clamping.

### Performance

- Index editor diagnostics, inlay hints, and inline highlights for O(log N + K) viewport queries while preserving same-line highlight paint order.
- Add an O(1) open-addressed hash table for cross-chunk borrows in `TextChunkStore`.
- Use O(N) `std::nth_element` quickselect for LRU cutoff selection in `state_map_prune`.

### Refactored

- Deduplicate layout cross-alignment, hitbox topmost search, shortcut matching, split pane resize handling, HarfBuzz default feature assembly, draw batch creation, headless GPU readback submission, glyph atlas blitting, sprite prim remapping, SVG C ABI conversion, and Win32 UIA provider boilerplate.
- Add `tests/checks_property_invariants.h`, bounded model verifier `tools/verify_etch_invariants.py`, and project skill `.agents/skills/verify-etch-invariants/SKILL.md`.

## [0.1.1] - 2026-12-06

Patch release (`ETCH_ABI_VERSION = 1`, binary-compatible with `0.1.0`).

### Fixed

- Use the upcoming virtual-list measurement data for row jumps issued inside a frame before the list is declared.
- Keep secondary Vulkan windows from waiting for an available swapchain image in the patched Windows SDL3 package.
- Deliver Windows UI Automation child invalidation events when the semantic tree changes.
- Preserve multiline syntax highlighting beyond the editor's viewport and across document changes.
- Keep large layouts, hit geometry, and accessibility trees complete on the first frame when frame memory grows.
- Update glyph and sprite atlas coordinates only in the draw lists that own them.
- Preserve layout bounds and floating anchors through cached subtree replay.
- Preserve accessibility reading order when cached and freshly declared subtrees share a parent.
- Preserve scroll reveal and sticky positioning for cached content.
- Preserve viewport-edge pixels and hit bounds when cached content moves on screen.
- Build white-box tests with system HarfBuzz on Linux and macOS.
- Start cached subtree capture at its first possible draw batch.
- Paint a lone negative-z floating root behind normal flow.
- Keep fixed-position descendants visible when their enclosing subtree uses caching.
- Preserve line wrapping when a frame grows or fills the layout text cache.
- Keep cached subtree geometry and interaction metadata intact when scopes are nested, including disabled scopes.
- Preserve pointer hover and OS drag-and-drop reachability through deep hitbox trees.
- Preserve focused widget state when the state map prunes under insertion pressure.
- Keep obsolete generated shader headers from overriding shipped fallbacks when compiler tools change.
- Prevent stack overflows in the unoptimized Windows media and emoji test.
- Fit the editor scroll fixture to its formatted input and measure table text growth across native fonts.
- Apply every Replace All match in one undoable edit when it fits the undo budget. Leave the buffer intact when the batch exceeds the budget.

### Performance

- Cancel secondary window render commands when acquisition returns no swapchain image.
- Skip redraw scheduling for hidden windows and GPU acquisition for hidden secondary windows.
- Store cached render primitives and auxiliary flags contiguously for bulk replay, allocating texture mappings only for subtrees that need them.
- Process per-frame widget bounds and transient input state without scanning hidden widgets.
- Recycle the layout bounds tables without clearing their retained capacity every frame.
- Preserve accessibility snapshot topology across text updates and changing cached subtree boundaries.
- Reuse font and atlas lookup parameters across small text runs, and read cached hinted glyphs in place.
- Build non-overlapping rectangle and grayscale glyph batches directly from the source draw list.
- Verify Windows UI Automation providers at their last snapshot positions before rebuilding a membership index.
- Append stationary cached primitives directly to compatible draw batches and shrink cached primitive records.
- Draw an opaque backdrop without allocating or clearing a depth target when it already comes first.
- Advance scroll inertia for moving widgets without scanning the full window state map each frame.
- Start Vulkan memory pools with smaller pages and grow them as demand increases in the opt-in Windows SDL3 build.
- Add an opt-in Windows SDL3 build that reuses the D3D12 adapter probe for the renderer when both select the same adapter.
- Cache line offsets after repeated distant lookups in a stable document, and reuse the current chunk when traversing nearby lines.
- Scan for literal matches in one pass across text chunks, with byte-parallel ASCII case folding.
- Use segmented storage for large opaque C text buffers so distant edits keep untouched text and line indexes in place.
- Reuse sparse syntax checkpoints when scrolling and editing large documents.
- Keep the editor text and line-index gaps stationary for same-length, single-span replacements without line breaks.
- Skip unchanged accessibility bounds and interaction states when replaying cached layout ranges.
- Skip the spatial grid when ordinary quads, images, and grayscale text can batch without changing paint order.
- Reuse the retained geometry index when cached scopes stay in the same order.
- Skip unchanged Windows UI Automation notification work and check provider lifetime against the published snapshot.
- Keep filtered and reordered layout scopes reusable by stable ID, with small captures sized to their contents.
- Reuse published accessibility links and strings while cached semantic ranges and their order stay the same.
- Resolve parent relationships directly when Windows UI Automation tracks a large semantic tree.
- Keep cached geometry in local coordinates and replay visible paint and hitboxes. Publish cached accessibility records in order with the current scroll offset.
- Reuse individual node-directory rows in Etch Studio after a neighboring row changes.
- Cache solved layout for revisioned flow boxes and text. Scrolling and hover reuse the full subtree while painting its visible contents.
- Resolve bottom-up layout directly in reverse declaration order and skip unrelated accessibility state lookups.
- Publish completed layout bounds by swapping buffers.
- Sort large absolute-position sibling groups without repeated full scans.
- Index completed hitboxes on demand for bulk geometry and screen-to-local queries.
- Scan contiguous spans of the editor's gap buffer during case-sensitive text search, including matches that cross the gap.
- Split hot and cold layout-node fields so flex, grid, wrap, and bounds passes read compact records while rare styling and transforms stay in cold storage.
- Measure, wrap, and render clean ASCII single-line and rich-text runs with per-font cached metric tables instead of HarfBuzz shaping and repeated atlas lookups.
- Defer accessibility node assembly, overrides, and text-span metadata into frame-arena queues and materialize the semantic tree only when automation or OS providers query it.
- Track un-interacted selectable text rows in lightweight per-frame records and allocate persistent widget state only on hover, focus, click, or programmatic selection.
- Clear only the active Windows UI Automation tracking table capacity when the semantic tree shrinks.
- Reuse frame-arena batching, hitbox bloom filtering, and transient GPU upload staging across low-activity and high-density frames.

### Refactored

- Share the JSON writer used for dock layouts and automation reports.

### Testing

- Run the Windows CI suite in Unity and Modular builds, and test Linux with SDL 3.4 on its offscreen video driver.

### Documentation

- Reduce the architecture brief to design boundaries and link to the engineering contract for verification.
- Streamline `README.md` with an inline C++20 example, Mermaid pipeline diagram, and documentation map, add the `docs/QUICKSTART.md` 5-minute guide, and remove brittle hardcoded capacity numbers from `AGENTS.md`, `CLAUDE.md`, and `docs/CONSUMER_UI_SPEC.md` in favor of source constants and automated tests.

## [0.1.0] - 2026-12-03

Initial public baseline release (`ETCH_ABI_VERSION = 1`).

### Added

- **Multi-Pipeline SDL3 GPU & Frame-Aux Buffers**:
  - 64-byte, `alignas(16)` `etch::Prim` (`EtchPrim`) records paired with indexed frame-arena
    GPU auxiliary buffers (`ClipShapeGpu`, `GradientStopGpu`) and six focused micro-shaders
    (`etch_quad.hlsl`, `etch_subpixel.hlsl`, `etch_slug.hlsl`, `etch_image.hlsl`,
    `etch_fx.hlsl`, `etch_kawase.hlsl`) with precompiled DXIL, SPIR-V, and MSL headers.
  - Early-Z opaque quads, rounded and superellipse continuous corners, disjoint-area hollow
    borders with inside/center/outside alignment and dashed strokes, multi-layer/inset
    analytic shadows (`BoxDesc::shadows[4]` + `elevation`), and 2-to-8 stop linear, radial,
    and conic gradients in Oklab or linear RGB with IGN dithering.
  - Hardware `BlendMode` (`Normal`, `Additive`, `Multiply`, `Screen`), composable
    `AlphaMaskDesc` (`Rounded`, `LinearGradient`, `RadialSpotlight`, `Texture` + invert),
    dual-Kawase optical vibrancy `BlurGlass` (saturation, brightness, micro-grain) and
    `LayerBlur` with dynamic filter slice pools (up to 64 layers), `PunchHole` alpha cutouts,
    hardware mipmapped textures (`ImageFit::Fill`/`Contain`/`Cover`), dynamic subregion
    uploads, `ShaderSurface` (RGBA16F, feedback ping-pong, up to 4 samplers), `CanvasGrid`,
    `BezierWire`, `RingArc`, `MeshGrad`, and animated `BorderBeam`.
  - Low-power integrated GPU preference by default, non-blocking secondary window
    presentation, ring-slice GPU transfers, automatic idle release for transient offscreen
    render targets, async non-blocking pixel readback, and in-place GPU device recovery.

- **Adaptive Hybrid Text, Internationalization & Vector Geometry**:
  - HarfBuzz OpenType shaping (`OpenTypeFlags`, `FontFeature`, deduplicated variable-font
    axis variations via `create_font_variation`) with an elastic 2-bank `ShapeCache`
    (`1,024 -> 8,192` entries / `65,536` glyphs grown at frame boundaries), UAX #9 BiDi with
    visual caret navigation, UAX #29 grapheme clusters, CJK + Kinsoku line breaking,
    `1,024 B` IME composition, and LRU-evicted `COLR`/`CBDT`/`sbix` color emoji.
  - Adaptive `R8_UNORM` 4x X-phase hinted glyph atlas (`logical_px <= 24.5 && phys_px <= 48.5`)
    with polarity-calibrated stem darkening for single-draw-call multi-color text, bounded
    `2048x2048` steady / `4096x2048` burst growth with `>= 120`-frame shrink hysteresis and
    cold-shelf LRU eviction, plus explicit opt-in 3-channel RGB LCD subpixel rendering.
  - Slug GPU quadratic Bezier evaluation (`src/etch_slug.cpp`, `32 MiB` static cache GC) for
    large, scaled, and rotated text (auto-locked during animated/scaled layers), `EvenOdd`
    contour normalization and geometric stroke/dash expansion in C++, optical variable system
    font probing (`SegUIVar.ttf` / `SFNS.ttf` / Linux sans/mono, `32 -> 256` font slots with
    16-hop fallback chains), dynamic vector icon pools (`32 -> 4,096` with `unregister_icon`
    recycling and up to 8 layers / 4 color slots), and 70 lazy on-demand built-in vector
    icons (`builtin_icon` / `etch_builtin_icon`).

- **Owned 2-Pass Layout Engine & Unified Occlusion Hitbox Tree**:
  - Immediate-mode ergonomic API backed by `src/etch_layout_engine.cpp`: Flexbox (`Row`/`Col`,
    wrapping, explicit `flex_grow` proportional space distribution, `flex_shrink`, `Justify`,
    `AlignY::Baseline`/`AlignSelf::Baseline` with recursive `first_baseline_px` propagation,
    `margin`, `aspect_ratio`), frame-arena 2D Grid (`col_tracks`/`row_tracks`, `col_span > 1`
    `Fit` distribution), CSS-grade `PositionMode::Absolute` (with optional
    `absolute_scrolls_with_parent`), `PositionMode::Fixed`, `PositionMode::Sticky`, and
    anchor/flip floating overlays.
  - Scroll-isolated dirty-subtree replay caching (`CachedSubtree`), full 2x3 inverse affine
    transforms across `LayerDesc` subtrees, and a single unified `HitboxEntry` occlusion tree
    powering pointer hit-testing, OS drag-and-drop targets, custom titlebar drag exclusion,
    `element_geometry()`, and `screen_to_element_local()`.

- **Consumer & Workbench Controls, Motion & Cross-Block Selection**:
  - Perceptual Oklch/Oklab themes (`Theme::dark`, `Theme::light`, `Theme::from_seed`),
    auto-hiding overlay scrollbars, foundational controls (buttons, inputs, sliders, switches,
    combos, virtual lists, 512-column dynamic tables with multi-selection/frozen/reordered
    columns, split panes, five-zone dockspace with JSON persistence & cross-window tear-off,
    trees, tabs, menus, modals, snap sheets, terminal grids, and virtualized code editor with
    diagnostics, folding, multi-cursor edits, and ghost-text completion).
  - Analytic damped springs, FLIP `animate_layout` and container `animate_children`, `hero_id`,
    `presence`, windowed pointer velocity estimation (`pointer_velocity`) with C1 gesture
    handoff/impulse and flick-to-dismiss `Sheet`, plus zero-heap cubic-Bezier easing,
    `tween`, and `stagger_delay`.
  - Cross-block text selection groups (`begin_selection_group` / `end_selection_group`) and
    hot/cold `StateMap` retention (`600`-frame transient recycling, `16,384`-entry LRU
    persistent retention).

- **OS Window Chrome, Tooling & Cross-Platform Accessibility**:
  - High-DPI desktop window creation and multi-monitor scale sync, borderless custom chrome
    with drag passthrough, maximize button snap-layout hit-testing, Mica/Acrylic backdrop
    support, multi-MIME clipboard and OS file/text drag-and-drop, scoped/chorded command
    registry, structured frame/memory JSON tracing, and pixel-free semantic automation replay.
  - Zero-heap accessibility semantic tree (`emit_a11y_node`, `announce_a11y`, scroll actions)
    paired with native platform bridges for Windows UI Automation (dynamic up to `8,192`
    nodes), macOS `NSAccessibility`, and Linux AT-SPI2 / optional AccessKit C.

- **Orthodox C++20 33-TU Modular Core & Pure C99 ABI**:
  - Exception-free, RTTI-free Orthodox C++20 implementation organized into 33 cohesive
    translation units behind `src/etch_internal.h`, supporting both single-TU unity builds
    (`-DETCH_UNITY_BUILD=ON`) and independent multi-TU modular builds
    (`-DETCH_UNITY_BUILD=OFF`), with internal test helpers isolated from production `etch.lib`.
  - Strict C99 public ABI header (`<etch/etch_c.h>`, including only `<stdbool.h>`,
    `<stddef.h>`, and `<stdint.h>`) with `ETCH_API`, `ETCH_ABI_VERSION = 1`,
    `etch_abi_version()`, and versioned `struct_size` descriptors, verified via CMake
    `find_package(Etch 0.1 CONFIG REQUIRED)` and `add_subdirectory` downstream smoke tests.
