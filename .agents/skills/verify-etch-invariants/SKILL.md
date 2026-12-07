---
name: verify-etch-invariants
description: Formal bounded model checking and property-based verification for Etch core state machines (editor_vlist_splice, hinted_reprobe_table, StateMap, TextChunkStore AVL, SubtreeCache, HitboxBehavior). Use whenever touching src/etch_containers.cpp, src/etch_emoji.cpp, src/etch_arena.cpp, src/etch_text_chunks.cpp, src/etch_layout.cpp, src/etch_layout_engine.cpp, src/etch_frame.cpp, or src/etch_image.cpp.
---

# Verify Etch Invariants

## Coverage & Sync
- Sync commit: `10a19bc` on `exp/prod-hardening` (verified via `tools/verify_etch_invariants.py` 5/5 PASS, `--mutate-selftest` 14/14 caught, and Unity + Modular `ctest` 15/15 PASS).
- Covered files & functions:
  - `src/etch_containers.cpp`: `editor_vlist_splice`, `vlist_find_first_at_y`, `apply_vlist_scroll_to_row`, `set_virtual_list_scroll_offset`, `prepare_vlist_raw`, `begin_virtual_list`
  - `src/etch_emoji.cpp`: `hinted_reprobe_table`, `evict_font_slot_hinted_glyphs`, `emoji_reprobe_table`, `evict_coldest_emoji_bitmaps`
  - `src/etch_arena.cpp`: `state_map_get_or_insert`, `state_map_prune`, `state_map_rehash`, `init_frame_arena`, `detail::arena_try_grow`
  - `src/etch_text_chunks.cpp`: `tc_balance`, `tc_join`, `text_chunks_replace`, `text_chunks_line_start`, `text_chunks_line_at`
  - `src/etch_image.cpp`: `update_sprite_rgba`
  - `src/etch_layout.cpp` & `src/etch_frame.cpp`: `begin_subtree_cache`, `SubtreeReplay`
  - `src/etch_layout_engine.cpp`: `layout_size_axis_tree`, positioned paint-order sort, hitbox occlusion

## What is verified (and bounds)
1. **Bounded exhaustive model checker** (`python tools/verify_etch_invariants.py`):
   - `editor_vlist_splice`: every `(old_count in 2..16, edit_line, old_span in 1..6, new_span in 1..6, materialized_chunk_mask)` with scaled `CHUNK_SIZE=4` (35,826 states). Proves no materialized unedited row loses its custom height across chunk shifts.
   - `hinted_reprobe_table`: every 4-key home placement and multi-eviction subset in `cap=6` (18,144 states). Proves zero orphaned keys after eviction+reprobe.
   - `StateMap`: exhaustive BFS up to depth 6 (`cap=4`, 4 keys, persistent/transient flags, 7,136 reachable states). Proves linear-probe reachability, `seen_storage` bitmap parity, and persistent retention.
   - `TextChunkStore` AVL join: all 400 AVL join pairs of AVL shapes up to height 4. Proves height balance (`|hL - hR| <= 1`) and in-order leaf preservation.
   - `emoji_reprobe_table`: all 4-key home placements and multi-eviction subsets in `cap=6` plus the `cap=8` wrap-around counterexample (18,145 states). Proves zero orphaned emoji entries and sprite-set conservation after LRU eviction.
   - Mutation self-test (`--mutate-selftest`): 14/14 broken variants caught across state-machine models and source control-flow gates.
2. **Executable C++20 property & differential suite** (`etch_tests --suite=property_invariants`):
   - Runs directly against compiled `etch.lib` covering all historical fix commits plus randomized differential oracles for Fenwick/splice, AVL-rope, StateMap 17K LRU, FrameArena virtual-commit growth, SubtreeCache replay parity, scrolled interactive hover, `pixel_snap` invalidation, `Fixed + flex_grow`, positioned z-index stability, Passive/Passthrough hitboxes, word-wrap cache growth, and TextBuffer UTF-8 undo/redo.
3. **Out of scope / assumptions**:
   - Models check single-threaded state machines up to the stated bounds; GPU shader pixel correctness and multi-window OS swapchain timing remain covered by `headless_gpu_invariants` and `a11y_semantic_tree`.

## Commands
```powershell
python tools/verify_etch_invariants.py
python tools/verify_etch_invariants.py --mutate-selftest
ctest --test-dir build -R property_invariants --output-on-failure
```

## Interpreting failures
- If `--mutate-selftest` fails, the verifier itself lost mutation sensitivity; fix `tools/verify_etch_invariants.py`.
- If `verify_etch_invariants.py` fails on current source, read the printed counterexample and check whether a code edit broke the invariant or changed the modeled algorithm intentionally. Only update the model after confirming the new behavior preserves the user-facing invariant.
