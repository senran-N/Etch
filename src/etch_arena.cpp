// Arena memory pool, cross-frame StateMap, and WindowUiState helpers.

#include "etch_internal.h"
#include <algorithm>

namespace etch {

SDL_GPUTexture* filter_tex_sentinel(uint32_t slice, uint32_t level) noexcept {
    static uint8_t s_filter_tex_tags[kMaxFilterSlices][kMaxFilterLevels] = {};
    return reinterpret_cast<SDL_GPUTexture*>(&s_filter_tex_tags[slice][level]);
}

SDL_GPUTexture* blur_tex_sentinel() noexcept {
    static uint8_t s_blur_tex_tag = 0;
    return reinterpret_cast<SDL_GPUTexture*>(&s_blur_tex_tag);
}

void free_vlist(VarVirtualListCache* c) noexcept {
    for (uint32_t i = 0; i < c->chunk_count; ++i) std::free(c->chunks[i]);
    std::free(c->chunks); std::free(c->fenwick);
    *c = {};
}

static thread_local Context* g_current_context = nullptr;

namespace {

SDL_SpinLock frame_arena_lock = 0;
Context* frame_arena_contexts = nullptr;

size_t frame_storage_page_size() noexcept {
#if defined(_WIN32)
    SYSTEM_INFO info = {};
    GetSystemInfo(&info);
    return info.dwPageSize;
#else
    const long page = sysconf(_SC_PAGESIZE);
    return page > 0 ? static_cast<size_t>(page) : 0u;
#endif
}

uint8_t* reserve_frame_storage() noexcept {
#if defined(_WIN32)
    return static_cast<uint8_t*>(VirtualAlloc(nullptr, kFrameArenaReserveBytes, MEM_RESERVE, PAGE_NOACCESS));
#else
    void* memory = mmap(nullptr, kFrameArenaReserveBytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return memory != MAP_FAILED ? static_cast<uint8_t*>(memory) : nullptr;
#endif
}

bool commit_frame_storage(uint8_t* base, size_t bytes) noexcept {
#if defined(_WIN32)
    return VirtualAlloc(base, bytes, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#else
    return mprotect(base, bytes, PROT_READ | PROT_WRITE) == 0;
#endif
}

void release_frame_storage(uint8_t* base) noexcept {
#if defined(_WIN32)
    VirtualFree(base, 0u, MEM_RELEASE);
#else
    munmap(base, kFrameArenaReserveBytes);
#endif
}

} // namespace

void init_frame_arena(Context* ctx, size_t initial_bytes) noexcept {
    if (initial_bytes < kFrameArenaReserveBytes) {
        const size_t page = frame_storage_page_size();
        if (page != 0u && kFrameArenaReserveBytes % page == 0u) {
            const size_t capacity = ((initial_bytes + page - 1u) / page) * page;
            if (uint8_t* base = reserve_frame_storage()) {
                if (commit_frame_storage(base, capacity)) {
                    ctx->frame_arena = {.base = base, .capacity = capacity};
                    SDL_LockSpinlock(&frame_arena_lock);
                    ctx->frame_arena_next = frame_arena_contexts;
                    frame_arena_contexts = ctx;
                    SDL_UnlockSpinlock(&frame_arena_lock);
                    return;
                }
                release_frame_storage(base);
            }
        }
    }
    ctx->frame_arena = arena_create(initial_bytes);
}

void destroy_frame_arena(Context* ctx) noexcept {
    SDL_LockSpinlock(&frame_arena_lock);
    Context** owner = &frame_arena_contexts;
    while (*owner && *owner != ctx) owner = &(*owner)->frame_arena_next;
    const bool reserved = *owner != nullptr;
    if (reserved) *owner = ctx->frame_arena_next;
    SDL_UnlockSpinlock(&frame_arena_lock);

    if (reserved) {
        release_frame_storage(ctx->frame_arena.base);
        ctx->frame_arena = {};
    } else {
        arena_destroy(&ctx->frame_arena);
    }
}

bool detail::arena_try_grow(Arena* arena, size_t additional) noexcept {
    if (arena->capacity >= kFrameArenaReserveBytes || additional > kFrameArenaReserveBytes - arena->offset) {
        return false;
    }
    // The Arena layout is shared with C. Ownership is checked only on overflow.
    SDL_LockSpinlock(&frame_arena_lock);
    const Context* owner = frame_arena_contexts;
    while (owner && &owner->frame_arena != arena) owner = owner->frame_arena_next;
    SDL_UnlockSpinlock(&frame_arena_lock);
    if (!owner) return false;

    const size_t needed = arena->offset + additional;
    size_t capacity = arena->capacity;
    while (capacity < needed) capacity = std::min(capacity * 2u, kFrameArenaReserveBytes);
    if (!commit_frame_storage(arena->base + arena->capacity, capacity - arena->capacity)) return false;
    arena->capacity = capacity;
    return true;
}

WindowUiState* ensure_headless_ui(Context* ctx) noexcept {
    if (!ctx) return nullptr;
    if (!ctx->headless_ui) {
        auto* p = static_cast<WindowUiState*>(std::malloc(sizeof(WindowUiState)));
        if (!p) return nullptr;
        *p = WindowUiState{};
        ctx->headless_ui = p;
    }
    return ctx->headless_ui;
}

bool ensure_a11y_actions(WindowUiState* ui) noexcept {
    if (!ui) return false;
    if (!ui->a11y_actions) {
        ui->a11y_actions = static_cast<PendingA11yAction*>(
            std::calloc(WindowUiState::kMaxPendingA11yActions, sizeof(PendingA11yAction)));
        if (!ui->a11y_actions) return false;
    }
    return true;
}

bool ensure_frame_a11y_actions(WindowUiState* ui) noexcept {
    if (!ui) return false;
    if (!ui->frame_a11y_actions) {
        ui->frame_a11y_actions = static_cast<PendingA11yAction*>(
            std::calloc(WindowUiState::kMaxPendingA11yActions, sizeof(PendingA11yAction)));
        if (!ui->frame_a11y_actions) return false;
    }
    return true;
}

bool ensure_table_stack(WindowUiState* ui) noexcept {
    if (!ui) return false;
    if (!ui->table_stack) {
        ui->table_stack = static_cast<TableStackEntry*>(
            std::calloc(WindowUiState::kMaxTableDepth, sizeof(TableStackEntry)));
        if (!ui->table_stack) return false;
    }
    return true;
}

bool ensure_split_stack(WindowUiState* ui) noexcept {
    if (!ui) return false;
    if (!ui->split_stack) {
        ui->split_stack = static_cast<SplitStackEntry*>(
            std::calloc(kMaxSplitDepth, sizeof(SplitStackEntry)));
        if (!ui->split_stack) return false;
    }
    return true;
}

void free_table_metadata(TableMetadata* m) noexcept {
    if (!m) return;
    std::free(m->column_ids);
    std::free(m->widths);
    std::free(m->min_widths);
    std::free(m->max_widths);
    std::free(m->column_order);
    *m = {};
}

void free_window_ui_cold_arrays(WindowUiState* ui) noexcept {
    if (!ui) return;
    if (ui->a11y_actions) {
        for (uint32_t i = 0u; i < ui->a11y_action_count; ++i) std::free(ui->a11y_actions[i].heap_text);
        std::free(ui->a11y_actions); ui->a11y_actions = nullptr; ui->a11y_action_count = 0;
    }
    if (ui->frame_a11y_actions) {
        for (uint32_t i = 0u; i < ui->frame_a11y_action_count; ++i) std::free(ui->frame_a11y_actions[i].heap_text);
        std::free(ui->frame_a11y_actions); ui->frame_a11y_actions = nullptr; ui->frame_a11y_action_count = 0;
    }
    std::free(ui->table_stack); ui->table_stack = nullptr; ui->table_depth = 0;
    std::free(ui->split_stack); ui->split_stack = nullptr; ui->split_depth = 0;
    ui->external_overlays.destroy();
    ui->prev_external_overlays.destroy();
    ui->chrome_drag_rects.destroy();
    ui->chrome_client_rects.destroy();
    ui->pending_chrome_drag_rects.destroy();
    ui->pending_chrome_drag_ids.destroy();
    ui->pending_chrome_client_rects.destroy();
    std::free(ui->filter_slices); ui->filter_slices = nullptr; ui->filter_slice_cap = 0;
    ui->sel_group_members.destroy();
    ui->frame_selectables.destroy();
    for (uint32_t i = 0u; i < ui->table_count; ++i) free_table_metadata(&ui->tables[i]);
    free_editor_ext_entries(ui);
}

SDL_GPUTexture* resolve_clip_mask_texture(const Context* ctx, uint32_t clip_index) noexcept {
    if (!ctx || !ctx->clip_shapes || !ctx->clip_mask_textures || clip_index == 0u) return nullptr;
    uint32_t cur = clip_index;
    for (uint32_t guard = 0u; guard < 16u && cur > 0u && cur < ctx->clip_shape_count; ++guard) {
        if (ctx->clip_mask_textures[cur]) return ctx->clip_mask_textures[cur];
        cur = ctx->clip_shapes[cur].meta.x;
    }
    return nullptr;
}

WindowUiState* window_ui(Context* ctx, SDL_Window* window) noexcept {
    SDL_Window* target = window ? window : ctx->window;
    for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i)
        if (target && ctx->claimed_windows[i] && ctx->claimed_windows[i]->window == target) return &ctx->claimed_windows[i]->ui;
    return window ? nullptr : ensure_headless_ui(ctx);
}
const WindowUiState* window_ui(const Context* ctx, SDL_Window* window) noexcept {
    SDL_Window* target = window ? window : ctx->window;
    for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i)
        if (target && ctx->claimed_windows[i] && ctx->claimed_windows[i]->window == target) return &ctx->claimed_windows[i]->ui;
    return window ? nullptr : ctx->headless_ui;
}
bool ensure_batch_cap_array(DrawBatch** batches, uint32_t* cap, uint32_t count) noexcept {
    if (count < *cap) return true;
    if (*cap == 65536u) return false;
    const uint32_t next = *cap ? *cap * 2u : 256u;
    void* p = std::realloc(*batches, size_t(next) * sizeof(DrawBatch));
    if (!p) return false;
    *batches = static_cast<DrawBatch*>(p); *cap = next; return true;
}
bool ensure_batch_cap(Context* ctx) noexcept {
    return ensure_batch_cap_array(&ctx->batches, &ctx->batch_cap, ctx->batch_count);
}
bool reserve_focus(WindowUiState* ui) noexcept {
    if (ui->focus_count < ui->focus_cap) return true;
    const uint32_t cap = ui->focus_cap ? ui->focus_cap * 2u : 256u;
    // Keep both allocations valid even when the second reserve fails.
    void* p = std::realloc(ui->focus_order, size_t(cap) * sizeof(uint32_t));
    if (!p) return false;
    ui->focus_order = static_cast<uint32_t*>(p);
    p = std::realloc(ui->prev_focus_order, size_t(cap) * sizeof(uint32_t));
    if (!p) return false;
    ui->prev_focus_order = static_cast<uint32_t*>(p); ui->focus_cap = cap; return true;
}
bool claim_window_swapchain(Context* ctx, SDL_Window* win) noexcept;

bool focus_scope_contains(const WindowUiState& ui, uint32_t scope) noexcept {
    if (ui.focus_scope == scope) return true;
    for (uint32_t i = 0; i < ui.focus_scope_depth; ++i)
        if (ui.focus_scopes[i] == scope) return true;
    return false;
}

static WidgetState* allocate_state_map_entries(uint32_t capacity) noexcept {
    // Keep the frame-local bitmap in the same allocation as its hash slots.
    const size_t seen_bytes = size_t(StateMap::seen_word_count(capacity)) * sizeof(uint64_t);
    if (capacity > (SIZE_MAX - seen_bytes - (alignof(uint64_t) - 1u)) / sizeof(WidgetState)) return nullptr;
    const size_t bytes = StateMap::seen_storage_offset(capacity) + seen_bytes;
    return static_cast<WidgetState*>(std::calloc(1u, bytes));
}

bool state_map_init(StateMap* map, uint32_t capacity) noexcept {
    if (!map || capacity == 0 || (capacity & (capacity - 1u)) != 0u) {
        return false;
    }
    map->entries = allocate_state_map_entries(capacity);
    if (!map->entries) {
        return false;
    }
    map->capacity = capacity;
    map->count = 0;
    return true;
}

void state_map_destroy(StateMap* map) noexcept {
    if (!map) {
        return;
    }
    if (map->entries) {
        for (uint32_t i = 0u; i < map->capacity; ++i) {
            if (map->entries[i].cold) {
                std::free(map->entries[i].cold);
            }
        }
        std::free(map->entries);
    }
    map->entries = nullptr;
    map->capacity = 0;
    map->count = 0;
}

static void relocate_state(WindowUiState& ui, WidgetState* next, uint32_t mask, const WidgetState& ws) noexcept {
    uint32_t idx = hash_u32(ws.key) & mask;
    while (next[idx].key != 0u) idx = (idx + 1u) & mask;
    next[idx] = ws;
    if (ws.last_seen_frame == ui.frame_index) {
        StateMap::seen_storage(next, mask + 1u)[idx / 64u] |= uint64_t{1} << (idx % 64u);
    }
}

static bool state_map_rehash(WindowUiState& ui, uint32_t new_cap) noexcept {
    auto& map = ui.states;
    WidgetState* next = allocate_state_map_entries(new_cap);
    if (!next) {
        return false;
    }
    const uint32_t mask = new_cap - 1u;
    for (uint32_t i = 0; i < map.capacity; ++i) {
        if (map.entries[i].key != 0u) relocate_state(ui, next, mask, map.entries[i]);
    }
    std::free(map.entries);
    map.entries = next;
    map.capacity = new_cap;
    return true;
}

static WidgetState* state_map_slot(StateMap& map, uint32_t key) noexcept {
    const uint32_t mask = map.capacity - 1u;
    uint32_t idx = hash_u32(key) & mask;
    while (map.entries[idx].key != key && map.entries[idx].key != 0u) {
        idx = (idx + 1u) & mask;
    }
    return &map.entries[idx];
}

WidgetState* state_map_find(StateMap* map, uint32_t key) noexcept {
    if (!map || !map->entries || key == 0u || map->capacity == 0u) {
        return nullptr;
    }
    WidgetState* slot = state_map_slot(*map, key);
    return slot->key == key ? slot : nullptr;
}

inline constexpr uint32_t kStateTransientUnseenFrames = 600u;
inline constexpr uint32_t kStatePersistentHighWater   = 16384u;
inline constexpr uint32_t kStatePersistentEvictTarget = 12288u;

bool state_is_persistent(const WidgetState& ws) noexcept {
    if (ws.scroll_pos.x != 0.0f || ws.scroll_pos.y != 0.0f ||
        (ws.scroll_stick_initialized && !ws.scroll_stuck_bottom) ||
        ws.tree_initialized || ws.collapsible_initialized || ws.spring_initialized)
    {
        return true;
    }
    if (const WidgetCold* c = ws.cold) {
        return c->split_initialized || c->edit_initialized || c->table_initialized ||
               c->column_override || c->canvas_initialized || c->sheet_initialized ||
               c->presence_initialized || c->terminal_initialized || c->tween_initialized ||
               c->edit_cursor != 0u || c->edit_sel_anchor != 0u ||
               c->edit_scroll_x != 0.0f || c->edit_scroll_y != 0.0f ||
               c->vscroll_pos_y != 0.0 || c->vlist_pending_scroll ||
               (c->vlist_stick_initialized && !c->vlist_stuck_bottom) ||
               c->term_sel_active;
    }
    return false;
}

bool state_map_prune(WindowUiState& ui, bool allow_shrink) noexcept {
    StateMap* map = &ui.states;
    if (!map->entries || map->capacity == 0u) {
        return false;
    }
    const uint32_t frame_index = ui.frame_index;
    const bool check_transient = frame_index > kStateTransientUnseenFrames;
    const uint32_t cutoff = check_transient ? (frame_index - kStateTransientUnseenFrames) : 0u;
    const auto is_pinned = [&](const WidgetState& ws) noexcept -> bool {
        return ws.pressed_down || ws.key == ui.focus_id || ws.key == ui.active_id ||
            ws.key == ui.right_active_id || ws.key == ui.ime_focused_id;
    };
    const auto keep_after_transient = [&](const WidgetState& ws) noexcept -> bool {
        if (!check_transient || ws.last_seen_frame >= cutoff) return true;
        return state_is_persistent(ws) || is_pinned(ws);
    };

    uint32_t live = 0u;
    uint32_t evictable = 0u;
    for (uint32_t i = 0u; i < map->capacity; ++i) {
        const WidgetState& ws = map->entries[i];
        if (ws.key == 0u) continue;
        if (keep_after_transient(ws)) ++live; else ++evictable;
    }

    // Enforce bounded persistent memory only above kStatePersistentHighWater by evicting oldest unseen entries (LRU).
    bool do_lru = false;
    uint32_t lru_cutoff = 0u;
    uint32_t lru_tie_budget = 0u;
    if (live > kStatePersistentHighWater) {
        uint32_t min_f = UINT32_MAX;
        uint32_t max_f = 0u;
        uint32_t cand_total = 0u;
        for (uint32_t i = 0u; i < map->capacity; ++i) {
            const WidgetState& ws = map->entries[i];
            if (ws.key == 0u || !keep_after_transient(ws)) continue;
            if (ws.last_seen_frame < frame_index && !is_pinned(ws)) {
                if (ws.last_seen_frame < min_f) min_f = ws.last_seen_frame;
                if (ws.last_seen_frame > max_f) max_f = ws.last_seen_frame;
                ++cand_total;
            }
        }
        const uint32_t excess = live - kStatePersistentEvictTarget;
        if (cand_total > 0u && excess > 0u) {
            do_lru = true;
            if (cand_total <= excess) {
                lru_cutoff = max_f + 1u;
                lru_tie_budget = 0u;
                evictable += cand_total;
                live -= cand_total;
            } else {
                uint32_t strictly_older = 0u;
                auto* cands = static_cast<uint32_t*>(std::malloc(size_t(cand_total) * sizeof(uint32_t)));
                if (cands) {
                    uint32_t c = 0u;
                    for (uint32_t i = 0u; i < map->capacity; ++i) {
                        const WidgetState& ws = map->entries[i];
                        if (ws.key == 0u || !keep_after_transient(ws)) continue;
                        if (ws.last_seen_frame < frame_index && !is_pinned(ws)) {
                            cands[c++] = ws.last_seen_frame;
                        }
                    }
                    std::nth_element(cands, cands + (excess - 1u), cands + c);
                    lru_cutoff = cands[excess - 1u];
                    for (uint32_t k = 0u; k < excess; ++k) {
                        if (cands[k] < lru_cutoff) ++strictly_older;
                    }
                    std::free(cands);
                } else {
                    uint32_t lo = min_f, hi = max_f;
                    while (lo < hi) {
                        const uint32_t mid = lo + (hi - lo) / 2u;
                        uint32_t cnt = 0u;
                        for (uint32_t i = 0u; i < map->capacity; ++i) {
                            const WidgetState& ws = map->entries[i];
                            if (ws.key == 0u || !keep_after_transient(ws)) continue;
                            if (ws.last_seen_frame < frame_index && !is_pinned(ws) && ws.last_seen_frame <= mid) {
                                ++cnt;
                            }
                        }
                        if (cnt >= excess) hi = mid; else lo = mid + 1u;
                    }
                    lru_cutoff = lo;
                    for (uint32_t i = 0u; i < map->capacity; ++i) {
                        const WidgetState& ws = map->entries[i];
                        if (ws.key == 0u || !keep_after_transient(ws)) continue;
                        if (ws.last_seen_frame < frame_index && !is_pinned(ws) && ws.last_seen_frame < lru_cutoff) {
                            ++strictly_older;
                        }
                    }
                }
                lru_tie_budget = (excess > strictly_older) ? (excess - strictly_older) : 0u;
                evictable += excess;
                live -= excess;
            }
        }
    }

    if (evictable == 0u || (!do_lru && evictable * 4u < map->count && !allow_shrink)) {
        return false;
    }
    uint32_t new_cap = map->capacity;
    if (allow_shrink) {
        while (new_cap > kDefaultStateCapacity && live * 8u < new_cap) {
            new_cap >>= 1u;
        }
    }
    while ((live + 1u) * 4u >= new_cap * 3u) {
        new_cap <<= 1u;
    }
    WidgetState* next = allocate_state_map_entries(new_cap);
    if (!next) {
        return false;
    }
    const uint32_t mask = new_cap - 1u;
    uint32_t written = 0u;
    for (uint32_t i = 0u; i < map->capacity; ++i) {
        const WidgetState& ws = map->entries[i];
        if (ws.key == 0u) continue;
        bool keep = keep_after_transient(ws);
        if (keep && do_lru && ws.last_seen_frame < frame_index && !is_pinned(ws)) {
            if (ws.last_seen_frame < lru_cutoff) {
                keep = false;
            } else if (ws.last_seen_frame == lru_cutoff && lru_tie_budget > 0u) {
                --lru_tie_budget;
                keep = false;
            }
        }
        if (!keep) {
            if (ws.cold) std::free(ws.cold);
            continue;
        }
        relocate_state(ui, next, mask, ws);
        ++written;
    }
    std::free(map->entries);
    map->entries = next;
    map->capacity = new_cap;
    map->count = written;
    return true;
}

WidgetState* state_map_get_or_insert(WindowUiState& ui, uint32_t key) noexcept {
    StateMap& map = ui.states;
    if (key == 0u || (!map.entries && !state_map_init(&map, kDefaultStateCapacity))) {
        return nullptr;
    }
    WidgetState* slot = state_map_slot(map, key);
    const uint32_t frame_index = ui.frame_index;
    const bool first_seen = slot->key == 0u || slot->last_seen_frame != frame_index;
    if (slot->key == 0u) {
        if ((map.count + 1u) * 4u >= map.capacity * 3u) {
            state_map_prune(ui, false);
            if ((map.count + 1u) * 4u >= map.capacity * 3u && !state_map_rehash(ui, map.capacity * 2u)) return nullptr;
            slot = state_map_slot(map, key);
        }
        *slot = WidgetState{.key = key, .last_seen_frame = frame_index};
        ++map.count;
    } else if (slot->last_seen_frame != frame_index) {
        if (slot->last_seen_frame != 0u && slot->last_seen_frame + 1u < frame_index) {
            slot->hover_t = 0.0f;
            slot->hover_vel = 0.0f;
            slot->press_t = 0.0f;
            slot->press_vel = 0.0f;
            slot->pressed_down = false;
        }
        slot->prev_seen_frame = slot->last_seen_frame;
        slot->last_seen_frame = frame_index;
    }
    if (first_seen) {
        slot->feedback_sampled = false;
        const uint32_t index = static_cast<uint32_t>(slot - map.entries);
        StateMap::seen_storage(map.entries, map.capacity)[index / 64u] |= uint64_t{1} << (index % 64u);
    }
    return slot;
}

void track_widget_input_edges(WindowUiState& ui, WidgetState& ws) noexcept {
    if (!ws.input_edges_pending) {
        ws.input_edges_pending = true;
        if (!ui.input_edges_scan) ui.input_edges_scan = !ui.input_edge_ids.push(ws.key);
    }
}

void clear_widget_input_edges(WindowUiState& ui) noexcept {
    const auto clear = [](WidgetState& ws) noexcept {
        ws.pressed_this_frame = false;
        ws.clicked_this_frame = false;
        ws.right_clicked_this_frame = false;
        ws.double_clicked_this_frame = false;
        ws.span_hovered = false;
        ws.suppress_popup_keys = false;
        ws.accept_ghost_on_tab = false;
        ws.input_edges_pending = false;
    };
    if (ui.input_edges_scan) {
        for (auto& ws : std::span(ui.states.entries, ui.states.capacity)) {
            if (ws.input_edges_pending) clear(ws);
        }
        ui.input_edges_scan = false;
    } else {
        for (uint32_t id : std::span(ui.input_edge_ids.data, ui.input_edge_ids.count)) {
            if (auto* ws = state_map_find(&ui.states, id)) clear(*ws);
        }
    }
    ui.input_edge_ids.clear();
}

void clear_pressed_widget(WindowUiState& ui) noexcept {
    if (auto* ws = state_map_find(&ui.states, ui.pressed_state_id)) ws->pressed_down = false;
    ui.pressed_state_id = 0u;
}

void track_editor_borrow(WindowUiState& ui, WidgetState& ws) noexcept {
    if (!ws.editor_borrow_tracked) {
        ws.editor_borrow_tracked = true;
        if (!ui.editor_borrows_scan) ui.editor_borrows_scan = !ui.editor_borrow_ids.push(ws.key);
    }
}

void release_hidden_editor_borrows(WindowUiState& ui) noexcept {
    const auto keep = [&](WidgetState& ws) noexcept {
        if (ws.last_seen_frame != ui.frame_index) ws.cold->edit_text_buffer = nullptr;
        return ws.cold->edit_text_buffer != nullptr;
    };
    if (ui.editor_borrows_scan) {
        ui.editor_borrow_ids.clear();
        ui.editor_borrows_scan = false;
        for (auto& ws : std::span(ui.states.entries, ui.states.capacity)) {
            if (!ws.editor_borrow_tracked) continue;
            ws.editor_borrow_tracked = keep(ws);
            if (ws.editor_borrow_tracked && !ui.editor_borrows_scan) {
                ui.editor_borrows_scan = !ui.editor_borrow_ids.push(ws.key);
            }
        }
        return;
    }
    uint32_t live = 0u;
    for (uint32_t id : std::span(ui.editor_borrow_ids.data, ui.editor_borrow_ids.count)) {
        auto* ws = state_map_find(&ui.states, id);
        if (!ws || !ws->editor_borrow_tracked) continue;
        ws->editor_borrow_tracked = false;
        if (keep(*ws)) ui.editor_borrow_ids.data[live++] = id;
    }
    ui.editor_borrow_ids.count = live;
    // A pruned and reinserted ID may be listed twice. Mark the compacted list after the walk.
    for (uint32_t id : std::span(ui.editor_borrow_ids.data, live)) {
        state_map_find(&ui.states, id)->editor_borrow_tracked = true;
    }
}

Arena arena_create(size_t capacity_bytes) noexcept {
    if (capacity_bytes == 0 || capacity_bytes > (SIZE_MAX - 63u)) {
        return {};
    }
    const size_t aligned_cap = (capacity_bytes + 63u) & ~size_t(63u);
#if defined(_WIN32)
    void* mem = _aligned_malloc(aligned_cap, 64u);
#else
    void* mem = nullptr;
    if (posix_memalign(&mem, 64u, aligned_cap) != 0) return {};
#endif
    if (!mem) {
        return {};
    }
    return Arena{
        .base = static_cast<uint8_t*>(mem),
        .capacity = aligned_cap,
        .offset = 0,
        .peak_offset = 0,
    };
}

void arena_destroy(Arena* arena) noexcept {
    if (!arena) {
        return;
    }
    if (arena->base) {
#if defined(_WIN32)
        _aligned_free(arena->base);
#else
        std::free(arena->base);
#endif
    }
    *arena = {};
}

Context* current_context() noexcept {
    return g_current_context;
}

void set_current_context(Context* ctx) noexcept {
    g_current_context = ctx;
}

Arena* frame_arena(Context* ctx) noexcept {
    return ctx ? &ctx->frame_arena : nullptr;
}

std::span<const Prim> frame_prims(const Context* ctx) noexcept {
    if (!ctx || !ctx->prims || ctx->prim_count == 0u) {
        return {};
    }
    return std::span<const Prim>(ctx->prims, ctx->prim_count);
}

FrameStats frame_stats(const Context* ctx) noexcept {
    return ctx ? ctx->stats : FrameStats{};
}

} // namespace etch

