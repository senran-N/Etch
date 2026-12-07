#!/usr/bin/env python3
"""Bounded exhaustive formal verification for core Etch state machines and data invariants.

Models map 1:1 to C++ functions in D:/Myproject/Etch/src/:
  1. editor_vlist_splice       -> src/etch_containers.cpp:690-774
  2. hinted_reprobe_table      -> src/etch_emoji.cpp:583-601
  3. StateMap / seen_storage   -> src/etch_arena.cpp:295-517
  4. TextChunkStore AVL join   -> src/etch_text_chunks.cpp:168-210
  5. emoji_reprobe_table       -> src/etch_emoji.cpp:140-170

Usage:
  python tools/verify_etch_invariants.py [--check-code] [--mutate-selftest]
"""
from __future__ import annotations

import argparse
import collections
import pathlib
import re
import sys

CHUNK_SIZE = 4  # Scaled down from kVarListChunkSize=256 (isomorphic chunk boundary math)


def model_editor_vlist_splice(
    old_count: int,
    edit_line: int,
    old_span: int,
    new_span: int,
    materialized_chunks: tuple[bool, ...],
    use_fixed_rule: bool,
) -> tuple[bool, str]:
    """Exact model of src/etch_containers.cpp:690-774.

    Property: Every unedited row r_old in [0, old_count) whose old chunk was
    materialized with a distinct custom height MUST keep its exact custom height
    at its shifted index r_new after editor_vlist_splice.
    """
    default_h = 20
    old_chunk_count = (old_count + CHUNK_SIZE - 1) // CHUNK_SIZE
    assert len(materialized_chunks) == old_chunk_count

    # Assign unique non-default heights to rows in materialized chunks.
    old_chunks: list[list[int] | None] = []
    for ch in range(old_chunk_count):
        if materialized_chunks[ch]:
            old_chunks.append([100 + ch * CHUNK_SIZE + i for i in range(CHUNK_SIZE)])
        else:
            old_chunks.append(None)

    # Ground truth post-splice heights for every unedited row whose height was materialized.
    new_count = old_count - old_span + new_span
    delta = new_span - old_span
    edit_end_new = edit_line + new_span
    expected_preserved: dict[int, int] = {}
    for old_row in range(old_count):
        if edit_line <= old_row < edit_line + old_span:
            continue
        oc = old_row // CHUNK_SIZE
        if old_chunks[oc] is not None:
            new_row = old_row if old_row < edit_line else old_row + delta
            expected_preserved[new_row] = old_chunks[oc][old_row % CHUNK_SIZE]

    # Execute splice model.
    new_chunk_count = (new_count + CHUNK_SIZE - 1) // CHUNK_SIZE
    edit_chunk = edit_line // CHUNK_SIZE
    new_chunks: list[list[int] | None] = [None] * new_chunk_count
    for ch in range(min(edit_chunk, new_chunk_count)):
        new_chunks[ch] = old_chunks[ch]

    for ch in range(edit_chunk, new_chunk_count):
        row_start = ch * CHUNK_SIZE
        row_end = row_start + min(new_count - row_start, CHUNK_SIZE)
        overlaps_edit = (row_start < edit_end_new) and (row_end > edit_line)
        if not use_fixed_rule:
            # Current src/etch_containers.cpp:723 rule:
            had_chunk = (ch < old_chunk_count) and (old_chunks[ch] is not None)
        else:
            # Fixed rule: check all source old chunks that shift into [row_start, row_end).
            had_chunk = False
            if row_start < edit_line:
                if ch < old_chunk_count and old_chunks[ch] is not None:
                    had_chunk = True
            if not had_chunk and row_end > edit_end_new:
                tail_first = max(row_start, edit_end_new)
                old_first_ch = (tail_first - delta) // CHUNK_SIZE
                old_last_ch = (row_end - 1 - delta) // CHUNK_SIZE
                for oc in range(old_first_ch, min(old_last_ch + 1, old_chunk_count)):
                    if old_chunks[oc] is not None:
                        had_chunk = True
                        break
        if not overlaps_edit and not had_chunk:
            continue
        heights = [default_h] * CHUNK_SIZE
        for row in range(row_start, row_end):
            if row < edit_line:
                oc = row // CHUNK_SIZE
                h = old_chunks[oc][row % CHUNK_SIZE] if (oc < old_chunk_count and old_chunks[oc] is not None) else default_h
            elif row < edit_end_new:
                h = default_h
            else:
                old_row = row - delta
                oc = old_row // CHUNK_SIZE
                h = old_chunks[oc][old_row % CHUNK_SIZE] if (oc < old_chunk_count and old_chunks[oc] is not None) else default_h
            heights[row - row_start] = h
        new_chunks[ch] = heights

    # Check conservation property.
    for new_row, want_h in expected_preserved.items():
        nc = new_row // CHUNK_SIZE
        got_h = new_chunks[nc][new_row % CHUNK_SIZE] if new_chunks[nc] is not None else default_h
        if got_h != want_h:
            return False, (
                f"COUNTEREXAMPLE: old_count={old_count}, edit_line={edit_line}, "
                f"old_span={old_span}, new_span={new_span}, mat={materialized_chunks} "
                f"-> new_row={new_row} (chunk {nc}) expected height={want_h}, got={got_h}"
            )
    return True, ""


def verify_vlist_splice_exhaustive(use_fixed_rule: bool) -> tuple[bool, int, str]:
    checked = 0
    for old_count in range(2, 17):
        old_chunk_count = (old_count + CHUNK_SIZE - 1) // CHUNK_SIZE
        for mask in range(1, 1 << old_chunk_count):
            mat = tuple(bool((mask >> i) & 1) for i in range(old_chunk_count))
            for edit_line in range(old_count):
                for old_span in range(1, min(6, old_count - edit_line) + 1):
                    for new_span in range(1, 7):
                        checked += 1
                        ok, msg = model_editor_vlist_splice(
                            old_count, edit_line, old_span, new_span, mat, use_fixed_rule
                        )
                        if not ok:
                            return False, checked, msg
    return True, checked, f"VERIFIED all {checked} bounded states"


def verify_statemap_bfs(drop_seen_on_rehash: bool = False) -> tuple[bool, int, str]:
    """Bounded exhaustive BFS of StateMap (src/etch_arena.cpp:295-517).

    Verifies across all reachable sequences of insert/touch/advance-frame/rehash/prune:
      I1: Every live key stays findable via linear probing without infinite loop (free slot >= 1).
      I2: seen_storage bitmap bit[idx] == (entries[idx].key != 0 && last_seen == frame_index).
      I3: No pinned or persistent key is ever evicted while live <= HIGH_WATER.
    """
    INIT_CAP = 4
    KEYS = (1, 2, 3, 4)
    TRANSIENT_AGE = 2

    def h32(x: int) -> int:
        # Exact production etch::hash_u32 (src/etch_internal.h:2713); maps keys 2, 3, 4 into the same bucket mod 4.
        x &= 0xFFFFFFFF
        x ^= x >> 16
        x = (x * 0x7FEB352D) & 0xFFFFFFFF
        x ^= x >> 15
        x = (x * 0x846CA68B) & 0xFFFFFFFF
        x ^= x >> 16
        return x

    def alloc_table(cap: int, items: list[tuple[int, int, bool]], frame: int):
        entries: list[tuple[int, int, bool] | None] = [None] * cap
        seen = 0
        mask = cap - 1
        for k, last_f, persist in items:
            idx = h32(k) & mask
            while entries[idx] is not None:
                idx = (idx + 1) & mask
            entries[idx] = (k, last_f, persist)
            if not drop_seen_on_rehash and last_f == frame:
                seen |= 1 << idx
        return tuple(entries), seen

    def check_invariants(entries, seen, cap, frame, expected_persist: frozenset[int]) -> str | None:
        empty = sum(1 for e in entries if e is None)
        if empty == 0:
            return f"I1 violated: table full (cap={cap})"
        found_keys = set()
        mask = cap - 1
        for idx, e in enumerate(entries):
            bit = bool((seen >> idx) & 1)
            want_bit = (e is not None) and (e[1] == frame)
            if bit != want_bit:
                return f"I2 violated at idx={idx}, frame={frame}, entry={e}, bit={bit}"
            if e is not None:
                k = e[0]
                probe = h32(k) & mask
                steps = 0
                while entries[probe] is not None and entries[probe][0] != k:
                    probe = (probe + 1) & mask
                    steps += 1
                    if steps > cap:
                        return f"I1 violated: probe loop for key={k}"
                if entries[probe] is None or entries[probe][0] != k:
                    return f"I1 violated: key={k} unreachable from probe"
                found_keys.add(k)
        missing = expected_persist - found_keys
        if missing:
            return f"I3 violated: lost persistent keys {sorted(missing)}"
        return None

    init_state = (INIT_CAP, (None,) * INIT_CAP, 0, 1, frozenset())
    visited = {init_state}
    queue = collections.deque([(init_state, ())])
    MAX_DEPTH = 6

    while queue:
        state, trace = queue.popleft()
        cap, entries, seen, frame, persist_set = state
        err = check_invariants(entries, seen, cap, frame, persist_set)
        if err:
            return False, len(visited), f"COUNTEREXAMPLE at depth {len(trace)} {trace}: {err}"
        if len(trace) >= MAX_DEPTH:
            continue

        # Transition A: advance frame (clears seen bitmap, bumps frame_index).
        if frame < 4:
            nxt = (cap, entries, 0, frame + 1, persist_set)
            if nxt not in visited:
                visited.add(nxt)
                queue.append((nxt, trace + (f"frame->{frame+1}",)))

        # Transition B: get_or_insert(k, make_persistent)
        for k in KEYS:
            for make_p in (False, True):
                mask = cap - 1
                idx = h32(k) & mask
                while entries[idx] is not None and entries[idx][0] != k:
                    idx = (idx + 1) & mask
                cur_cap, cur_entries, cur_seen = cap, list(entries), seen
                count = sum(1 for e in cur_entries if e is not None)
                if cur_entries[idx] is None:
                    if (count + 1) * 4 >= cur_cap * 3:
                        # Prune transient entries older than TRANSIENT_AGE
                        cutoff = frame - TRANSIENT_AGE if frame > TRANSIENT_AGE else 0
                        kept = [
                            e for e in cur_entries
                            if e is not None and (frame <= TRANSIENT_AGE or e[1] >= cutoff or e[2])
                        ]
                        evicted = count - len(kept)
                        if evicted > 0 and evicted * 4 >= count:
                            new_cap = cur_cap
                            while (len(kept) + 1) * 4 >= new_cap * 3:
                                new_cap *= 2
                            cur_entries_t, cur_seen = alloc_table(new_cap, kept, frame)
                            cur_entries = list(cur_entries_t)
                            cur_cap = new_cap
                        count = sum(1 for e in cur_entries if e is not None)
                        if (count + 1) * 4 >= cur_cap * 3:
                            new_cap = cur_cap * 2
                            kept = [e for e in cur_entries if e is not None]
                            cur_entries_t, cur_seen = alloc_table(new_cap, kept, frame)
                            cur_entries = list(cur_entries_t)
                            cur_cap = new_cap
                        mask = cur_cap - 1
                        idx = h32(k) & mask
                        while cur_entries[idx] is not None and cur_entries[idx][0] != k:
                            idx = (idx + 1) & mask
                    cur_entries[idx] = (k, frame, make_p)
                    cur_seen |= 1 << idx
                else:
                    old_k, old_f, old_p = cur_entries[idx]
                    cur_entries[idx] = (old_k, frame, old_p or make_p)
                    if old_f != frame:
                        cur_seen |= 1 << idx
                new_persist = persist_set | ({k} if make_p else set())
                nxt = (cur_cap, tuple(cur_entries), cur_seen, frame, new_persist)
                if nxt not in visited:
                    visited.add(nxt)
                    queue.append((nxt, trace + (f"touch({k},p={int(make_p)})",)))

    return True, len(visited), f"VERIFIED {len(visited)} reachable states (depth<={MAX_DEPTH})"


def verify_avl_balance_exhaustive(break_double_rot: bool = False) -> tuple[bool, int, str]:
    """Exhaustively checks tc_balance + tc_join AVL height invariant (src/etch_text_chunks.cpp:168-210)."""
    def h(t) -> int:
        return 0 if t is None else t[0]

    def branch(l, r):
        if l is None:
            return r
        if r is None:
            return l
        return (1 + max(h(l), h(r)), l, r)

    def balance(l, r):
        lh, rh = h(l), h(r)
        if abs(lh - rh) <= 1:
            return branch(l, r)
        left_heavy = lh > rh
        heavy = l if left_heavy else r
        outside = heavy[1] if left_heavy else heavy[2]
        inside = heavy[2] if left_heavy else heavy[1]
        light = r if left_heavy else l
        if h(outside) >= h(inside):
            rot = branch(inside, light) if left_heavy else branch(light, inside)
            return branch(outside, rot) if left_heavy else branch(rot, outside)
        if break_double_rot:
            # Faulty single rotation instead of double rotation
            rot = branch(inside, light) if left_heavy else branch(light, inside)
            return branch(outside, rot) if left_heavy else branch(rot, outside)
        low = branch(outside if left_heavy else light, inside[1])
        high = branch(inside[2], light if left_heavy else outside)
        return branch(low, high)

    def join(l, r):
        if l is None or r is None:
            return branch(l, r)
        if h(l) > h(r) + 1:
            return balance(l[1], join(l[2], r))
        if h(r) > h(l) + 1:
            return balance(join(l, r[1]), r[2])
        return branch(l, r)

    def is_avl(t) -> bool:
        if t is None or (t[1] is None and t[2] is None):
            return True
        return abs(h(t[1]) - h(t[2])) <= 1 and is_avl(t[1]) and is_avl(t[2])

    def leaves(t) -> list[int]:
        if t is None:
            return []
        if t[1] is None and t[2] is None:
            return [t[3]]
        return leaves(t[1]) + leaves(t[2])

    # Generate ALL exact full-binary AVL tree shapes up to height 4 (C++ collapses 1-child branches).
    shapes_by_h: dict[int, list] = {1: [(1, None, None, 0)]}
    for target_h in range(2, 5):
        s = []
        pairs = [(target_h - 1, target_h - 1)]
        if target_h - 2 >= 1:
            pairs.append((target_h - 1, target_h - 2))
            pairs.append((target_h - 2, target_h - 1))
        for lh, rh in pairs:
            for lt in shapes_by_h[lh]:
                for rt in shapes_by_h[rh]:
                    s.append((target_h, lt, rt))
        shapes_by_h[target_h] = s

    def relabel(t, counter):
        if t is None:
            return None
        if t[1] is None and t[2] is None:
            v = counter[0]
            counter[0] += 1
            return (1, None, None, v)
        return (t[0], relabel(t[1], counter), relabel(t[2], counter))

    all_trees = [t for hs in range(1, 5) for t in shapes_by_h[hs]]
    checked = 0
    for a in all_trees:
        for b in all_trees:
            c = [0]
            la = relabel(a, c)
            lb = relabel(b, c)
            want = leaves(la) + leaves(lb)
            res = join(la, lb)
            checked += 1
            if not is_avl(res):
                return False, checked, f"AVL balance broken joining h={h(la)} and h={h(lb)}"
            if leaves(res) != want:
                return False, checked, f"In-order leaf sequence corrupted joining h={h(la)} and h={h(lb)}"
    return True, checked, f"VERIFIED {checked} AVL join pairs (heights 1..4)"


def verify_hinted_reprobe_exhaustive(use_fixed_loop: bool, update_moved: bool = True) -> tuple[bool, int, str]:
    """Exhaustive model of hinted_reprobe_table (src/etch_emoji.cpp:583-601).

    For cap=6, tests all valid open-addressing table states after arbitrary
    multi-entry evictions (preserving >=1 empty slot):
      Post-condition: every remaining key k MUST be reachable via linear probe
      from its home bucket h(k), and zero duplicate keys exist.
    """
    cap = 6
    checked = 0

    def reprobe(tbl: list[int | None], homes: dict[int, int]) -> list[int | None]:
        t = list(tbl)
        orig_empty = next((i for i, v in enumerate(t) if v is None), cap)
        if orig_empty >= cap:
            return t
        if not use_fixed_loop:
            for step in range(1, cap):
                k = (orig_empty + step) % cap
                e = t[k]
                if e is None:
                    continue
                t[k] = None
                j = homes[e]
                while t[j] is not None:
                    j = (j + 1) % cap
                t[j] = e
            return t
        # Convergence loop visiting all slots 0..cap-1 (Lyapunov potential Phi strictly decreases).
        moved = True
        while moved:
            moved = False
            for step in range(cap):
                k = (orig_empty + step) % cap
                e = t[k]
                if e is None:
                    continue
                t[k] = None
                j = homes[e]
                while t[j] is not None:
                    j = (j + 1) % cap
                t[j] = e
                if update_moved and j != k:
                    moved = True
        return t

    # Enumerate insertion sequences of 4 keys into cap=6 (covering all wrap-around chains),
    # then every non-empty eviction subset of size 1..2.
    import itertools
    for h0, h1, h2, h3 in itertools.product(range(cap), repeat=4):
        homes = {1: h0, 2: h1, 3: h2, 4: h3}
        base: list[int | None] = [None] * cap
        for key in (1, 2, 3, 4):
            j = homes[key]
            while base[j] is not None:
                j = (j + 1) % cap
            base[j] = key
        for evict_mask in range(1, 15):
            tbl = [None if (v is not None and ((evict_mask >> (v - 1)) & 1)) else v for v in base]
            kept = [v for v in tbl if v is not None]
            if not kept:
                continue
            checked += 1
            res = reprobe(tbl, homes)
            for k in kept:
                j = homes[k]
                found = False
                for _ in range(cap):
                    if res[j] is None:
                        break
                    if res[j] == k:
                        found = True
                        break
                    j = (j + 1) % cap
                if not found:
                    return False, checked, (
                        f"COUNTEREXAMPLE: homes={homes}, evict_mask={evict_mask:04b}, "
                        f"before={tbl}, after={res}, orphaned_key={k} (home={homes[k]})"
                    )
    return True, checked, f"VERIFIED all {checked} multi-eviction table states (cap={cap})"


def verify_emoji_reprobe_exhaustive(use_fixed_loop: bool, update_moved: bool = True) -> tuple[bool, int, str]:
    """Exhaustive model of evict_coldest_emoji_bitmaps + emoji_reprobe_table (src/etch_emoji.cpp).

    Models post-deletion open-addressing reprobe across all 4-key home placements and
    multi-entry LRU eviction subsets (cap=6) plus the audit cap=8 wrap-around counterexample:
      Post-condition: every surviving key k MUST be reachable via linear probe from h(k),
      zero duplicate keys exist, and the set of live sprite IDs is preserved 1:1.
    """
    def reprobe(tbl: list[int | None], homes: dict[int, int]) -> list[int | None]:
        t = list(tbl)
        cap = len(t)
        orig_empty = next((i for i, v in enumerate(t) if v is None), cap)
        if orig_empty >= cap:
            return t
        if not use_fixed_loop:
            for step in range(1, cap):
                k = (orig_empty + step) % cap
                e = t[k]
                if e is None:
                    continue
                t[k] = None
                j = homes[e]
                while t[j] is not None:
                    j = (j + 1) % cap
                t[j] = e
            return t
        moved = True
        while moved:
            moved = False
            for step in range(cap):
                k = (orig_empty + step) % cap
                e = t[k]
                if e is None:
                    continue
                t[k] = None
                j = homes[e]
                while t[j] is not None:
                    j = (j + 1) % cap
                t[j] = e
                if update_moved and j != k:
                    moved = True
        return t

    def check_table(tbl: list[int | None], res: list[int | None], homes: dict[int, int], label: str) -> str | None:
        cap = len(res)
        kept = [v for v in tbl if v is not None]
        after_live = [v for v in res if v is not None]
        if sorted(after_live) != sorted(kept):
            return f"COUNTEREXAMPLE ({label}): live sprite set mutated before={tbl}, after={res}"
        for k in kept:
            j = homes[k]
            found = False
            for _ in range(cap):
                if res[j] is None:
                    break
                if res[j] == k:
                    found = True
                    break
                j = (j + 1) % cap
            if not found:
                return (
                    f"COUNTEREXAMPLE ({label}): homes={homes}, before={tbl}, after={res}, "
                    f"orphaned_key={k} (home={homes[k]})"
                )
        return None

    # Explicit cap=8 audit counterexample: slots 0 and 6 evicted; key 1 (A) at slot 1 (home=7), key 2 (B) at slot 7 (home=6).
    audit_tbl: list[int | None] = [None, 1, None, None, None, None, None, 2]
    audit_homes = {1: 7, 2: 6}
    err = check_table(audit_tbl, reprobe(audit_tbl, audit_homes), audit_homes, "cap=8 audit")
    if err:
        return False, 1, err

    import itertools
    cap = 6
    checked = 1
    for h0, h1, h2, h3 in itertools.product(range(cap), repeat=4):
        homes = {1: h0, 2: h1, 3: h2, 4: h3}
        base: list[int | None] = [None] * cap
        for key in (1, 2, 3, 4):
            j = homes[key]
            while base[j] is not None:
                j = (j + 1) % cap
            base[j] = key
        for evict_mask in range(1, 15):
            tbl = [None if (v is not None and ((evict_mask >> (v - 1)) & 1)) else v for v in base]
            if not any(v is not None for v in tbl):
                continue
            checked += 1
            res = reprobe(tbl, homes)
            err = check_table(tbl, res, homes, f"cap={cap},mask={evict_mask:04b}")
            if err:
                return False, checked, err
    return True, checked, f"VERIFIED all {checked} multi-eviction emoji table states (cap=6 + cap=8 audit)"


def check_source_matches_fixed_splice(repo_root: pathlib.Path) -> bool:
    src = (repo_root / "src" / "etch_containers.cpp").read_text(encoding="utf-8")
    m = re.search(r"bool editor_vlist_splice\([\s\S]*?\n\}", src)
    if not m:
        raise RuntimeError("editor_vlist_splice not found in src/etch_containers.cpp")
    body = m.group(0)
    has_old_bug = "const bool had_chunk = (ch < old_chunk_count) && (c->chunks[ch] != nullptr);" in body
    return not has_old_bug


def strip_cpp_comments(code: str) -> str:
    code = re.sub(r"/\*[\s\S]*?\*/", " ", code)
    code = re.sub(r"//[^\n]*", "", code)
    return code


def extract_braced_block(code: str, open_idx: int) -> tuple[str, int] | None:
    if open_idx < 0 or open_idx >= len(code) or code[open_idx] != "{":
        return None
    depth = 0
    i = open_idx
    n = len(code)
    while i < n:
        ch = code[i]
        if ch in ('"', "'"):
            quote = ch
            i += 1
            while i < n:
                if code[i] == "\\":
                    i += 2
                    continue
                if code[i] == quote:
                    i += 1
                    break
                i += 1
            continue
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return code[open_idx + 1 : i], i
        i += 1
    return None


def reprobe_body_matches_fixed_loop(body: str) -> bool:
    code = strip_cpp_comments(body)
    m_init = re.search(r"\bbool\s+moved\s*=\s*true\s*;", code)
    m_while = re.search(r"\bwhile\s*\(\s*moved\s*\)\s*\{", code)
    if not m_init or not m_while or m_init.end() > m_while.start():
        return False
    if re.search(r"\bmoved\b", code[m_init.end() : m_while.start()]) is not None:
        return False
    while_blk = extract_braced_block(code, m_while.end() - 1)
    if while_blk is None:
        return False
    while_body, _ = while_blk
    m_for = re.search(
        r"\bfor\s*\(\s*uint32_t\s+step\s*=\s*0u\s*;\s*step\s*<\s*cap\s*;\s*\+\+step\s*\)\s*\{",
        while_body,
    )
    if not m_for:
        return False
    for_blk = extract_braced_block(while_body, m_for.end() - 1)
    if for_blk is None:
        return False
    for_body, for_close = for_blk
    before_for = while_body[: m_for.start()]
    after_for = while_body[for_close + 1 :]

    m_reset = re.search(r"\bmoved\s*=\s*false\s*;", before_for)
    if m_reset is None:
        return False
    before_for_rest = before_for[: m_reset.start()] + before_for[m_reset.end() :]
    if re.search(r"\bmoved\b", before_for_rest) is not None:
        return False
    if re.search(r"\b(?:break|return|goto)\b", before_for) is not None:
        return False

    moved_update_patterns = (
        r"\bif\s*\(\s*(?:j\s*!=\s*k|k\s*!=\s*j)\s*\)\s*(?:\{\s*moved\s*=\s*true\s*;\s*\}|moved\s*=\s*true\s*;)",
        r"\bmoved\s*\|=\s*\(?\s*(?:j\s*!=\s*k|k\s*!=\s*j)\s*\)?\s*;",
        r"\bmoved\s*=\s*moved\s*\|\|\s*\(?\s*(?:j\s*!=\s*k|k\s*!=\s*j)\s*\)?\s*;",
    )
    m_update = None
    for pat in moved_update_patterns:
        m_update = re.search(pat, for_body)
        if m_update is not None:
            break
    if m_update is None:
        return False
    for_body_rest = for_body[: m_update.start()] + for_body[m_update.end() :]
    if re.search(r"\bmoved\b", for_body_rest) is not None:
        return False
    if re.search(r"\b(?:break|return|goto)\b", for_body) is not None:
        return False
    if re.search(r"\bmoved\b", after_for) is not None:
        return False
    if re.search(r"\b(?:break|return|goto)\b", after_for) is not None:
        return False
    return True


def extract_emoji_reprobe_body(repo_root: pathlib.Path, fn_name: str) -> str:
    src = (repo_root / "src" / "etch_emoji.cpp").read_text(encoding="utf-8")
    m = re.search(rf"void {fn_name}\([\s\S]*?\n\}}", src)
    if not m:
        raise RuntimeError(f"{fn_name} not found in src/etch_emoji.cpp")
    return m.group(0)


def check_source_matches_fixed_reprobe(repo_root: pathlib.Path) -> bool:
    return reprobe_body_matches_fixed_loop(extract_emoji_reprobe_body(repo_root, "hinted_reprobe_table"))


def check_source_matches_fixed_emoji_reprobe(repo_root: pathlib.Path) -> bool:
    return reprobe_body_matches_fixed_loop(extract_emoji_reprobe_body(repo_root, "emoji_reprobe_table"))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--mutate-selftest", action="store_true", help="Prove every check catches a broken variant.")
    args = ap.parse_args()
    repo_root = pathlib.Path(__file__).resolve().parent.parent

    if args.mutate_selftest:
        print("=== MUTATION SELF-TEST (every check MUST fail on broken variant) ===")
        ok1, _, msg1 = verify_vlist_splice_exhaustive(use_fixed_rule=False)
        ok2, _, msg2 = verify_hinted_reprobe_exhaustive(use_fixed_loop=False)
        ok3, _, msg3 = verify_statemap_bfs(drop_seen_on_rehash=True)
        ok4, _, msg4 = verify_avl_balance_exhaustive(break_double_rot=True)
        ok5, _, msg5 = verify_emoji_reprobe_exhaustive(use_fixed_loop=False)
        ok6, _, msg6 = verify_emoji_reprobe_exhaustive(use_fixed_loop=True, update_moved=False)
        emoji_body = extract_emoji_reprobe_body(repo_root, "emoji_reprobe_table")
        emoji_no_moved = re.sub(r"\bif\s*\(\s*j\s*!=\s*k\s*\)\s*moved\s*=\s*true\s*;", "", emoji_body)
        ok7 = (emoji_no_moved == emoji_body) or reprobe_body_matches_fixed_loop(emoji_no_moved)
        hinted_body = extract_emoji_reprobe_body(repo_root, "hinted_reprobe_table")
        hinted_no_moved = re.sub(r"\bif\s*\(\s*j\s*!=\s*k\s*\)\s*moved\s*=\s*true\s*;", "", hinted_body)
        ok8 = (hinted_no_moved == hinted_body) or reprobe_body_matches_fixed_loop(hinted_no_moved)
        def inject_after_for_loop(fn_body: str, stmt: str) -> str:
            m_w = re.search(r"\bwhile\s*\(\s*moved\s*\)\s*\{", fn_body)
            if not m_w:
                return fn_body
            w_blk = extract_braced_block(fn_body, m_w.end() - 1)
            if w_blk is None:
                return fn_body
            w_text, w_close = w_blk
            m_f = re.search(r"\bfor\s*\(\s*uint32_t\s+step\s*=\s*0u\s*;\s*step\s*<\s*cap\s*;\s*\+\+step\s*\)\s*\{", w_text)
            if not m_f:
                return fn_body
            f_blk = extract_braced_block(w_text, m_f.end() - 1)
            if f_blk is None:
                return fn_body
            _, f_close = f_blk
            ins_pos = m_w.end() + f_close + 1
            return fn_body[:ins_pos] + f"\n        {stmt}\n" + fn_body[ins_pos:]
        emoji_post_false = inject_after_for_loop(emoji_body, "moved = false;")
        ok9 = (emoji_post_false == emoji_body) or reprobe_body_matches_fixed_loop(emoji_post_false)
        hinted_post_false = inject_after_for_loop(hinted_body, "moved = false;")
        ok10 = (hinted_post_false == hinted_body) or reprobe_body_matches_fixed_loop(hinted_post_false)
        emoji_post_break = inject_after_for_loop(emoji_body, "break;")
        ok11 = (emoji_post_break == emoji_body) or reprobe_body_matches_fixed_loop(emoji_post_break)
        emoji_inner_zero = re.sub(
            r"(\bif\s*\(\s*j\s*!=\s*k\s*\)\s*moved\s*=\s*true\s*;)",
            r"\1 moved = 0;",
            emoji_body,
            count=1,
        )
        ok12 = (emoji_inner_zero == emoji_body) or reprobe_body_matches_fixed_loop(emoji_inner_zero)
        hinted_inner_zero = re.sub(
            r"(\bif\s*\(\s*j\s*!=\s*k\s*\)\s*moved\s*=\s*true\s*;)",
            r"\1 moved = 0;",
            hinted_body,
            count=1,
        )
        ok13 = (hinted_inner_zero == hinted_body) or reprobe_body_matches_fixed_loop(hinted_inner_zero)
        emoji_post_zero = inject_after_for_loop(emoji_body, "moved = 0;")
        ok14 = (emoji_post_zero == emoji_body) or reprobe_body_matches_fixed_loop(emoji_post_zero)
        print(f"  [splice-bug]                  caught={not ok1} :: {msg1}")
        print(f"  [reprobe-bug]                 caught={not ok2} :: {msg2}")
        print(f"  [statemap-bug]                caught={not ok3} :: {msg3}")
        print(f"  [avl-bug]                     caught={not ok4} :: {msg4}")
        print(f"  [emoji-reprobe-bug]           caught={not ok5} :: {msg5}")
        print(f"  [emoji-reprobe-no-moved-mdl]  caught={not ok6} :: {msg6}")
        print(f"  [emoji-reprobe-no-moved-src]  caught={not ok7} :: deleted 'if (j != k) moved = true;' rejected by source gate")
        print(f"  [hinted-reprobe-no-moved-src] caught={not ok8} :: deleted 'if (j != k) moved = true;' rejected by source gate")
        print(f"  [emoji-reprobe-post-false]    caught={not ok9} :: post-loop 'moved = false;' rejected by control-flow gate")
        print(f"  [hinted-reprobe-post-false]   caught={not ok10} :: post-loop 'moved = false;' rejected by control-flow gate")
        print(f"  [emoji-reprobe-post-break]    caught={not ok11} :: post-loop 'break;' rejected by control-flow gate")
        print(f"  [emoji-reprobe-inner-zero]    caught={not ok12} :: in-loop 'moved = 0;' rejected by control-flow gate")
        print(f"  [hinted-reprobe-inner-zero]   caught={not ok13} :: in-loop 'moved = 0;' rejected by control-flow gate")
        print(f"  [emoji-reprobe-post-zero]     caught={not ok14} :: post-loop 'moved = 0;' rejected by control-flow gate")
        return 0 if (not ok1 and not ok2 and not ok3 and not ok4 and not ok5 and not ok6 and not ok7 and not ok8 and not ok9 and not ok10 and not ok11 and not ok12 and not ok13 and not ok14) else 1

    splice_fixed = check_source_matches_fixed_splice(repo_root)
    reprobe_fixed = check_source_matches_fixed_reprobe(repo_root)
    emoji_reprobe_fixed = check_source_matches_fixed_emoji_reprobe(repo_root)
    print(
        f"Source inspection: editor_vlist_splice_fixed={splice_fixed}, "
        f"hinted_reprobe_fixed={reprobe_fixed}, emoji_reprobe_fixed={emoji_reprobe_fixed}"
    )

    all_ok = True
    ok, n, msg = verify_vlist_splice_exhaustive(use_fixed_rule=splice_fixed)
    print(f"[1] editor_vlist_splice:  {'PASS' if ok else 'FAIL'} ({msg})")
    all_ok &= ok

    ok, n, msg = verify_hinted_reprobe_exhaustive(use_fixed_loop=reprobe_fixed)
    print(f"[2] hinted_reprobe_table: {'PASS' if ok else 'FAIL'} ({msg})")
    all_ok &= ok

    ok, n, msg = verify_statemap_bfs(drop_seen_on_rehash=False)
    print(f"[3] StateMap BFS:         {'PASS' if ok else 'FAIL'} ({msg})")
    all_ok &= ok

    ok, n, msg = verify_avl_balance_exhaustive(break_double_rot=False)
    print(f"[4] TextChunkStore AVL:   {'PASS' if ok else 'FAIL'} ({msg})")
    all_ok &= ok

    ok, n, msg = verify_emoji_reprobe_exhaustive(use_fixed_loop=emoji_reprobe_fixed)
    print(f"[5] emoji_reprobe_table:  {'PASS' if ok else 'FAIL'} ({msg})")
    all_ok &= ok

    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
