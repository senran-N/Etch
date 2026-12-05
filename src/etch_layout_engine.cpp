// Owned Orthodox C++20 2-Pass Flexbox + 2D Grid + Anchor Layout Engine,
// Inverse-Transformed True Occlusion Hitbox Tree & Dirty Subtree Cache.

#include "etch_internal.h"

namespace etch {

// ============================================================================
// Internal hash & geometry helpers
// ============================================================================

inline uint32_t layout_auto_id(uint32_t parent_id, uint32_t child_index) noexcept {
    uint32_t h = 2166136261u;
    h = (h ^ parent_id) * 16777619u;
    h = (h ^ (child_index + 1u)) * 16777619u;
    h = hash_u32(h);
    return h ? h : 1u;
}

inline float layout_minf(float a, float b) noexcept { return a < b ? a : b; }
inline float layout_maxf(float a, float b) noexcept { return a > b ? a : b; }
inline float layout_clampf(float v, float lo, float hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

inline float layout_sizing_min(const Sizing& s) noexcept {
    if (s.kind == SizingKind::Fixed) return s.value > 0.0f ? s.value : 0.0f;
    return s.min > 0.0f ? s.min : 0.0f;
}

inline float layout_sizing_max(const Sizing& s) noexcept {
    if (s.kind == SizingKind::Fixed) return s.value > 0.0f ? s.value : 0.0f;
    return s.max > 0.0f ? s.max : kLayoutMaxFloat;
}

inline bool layout_bounds_map_reserve(LayoutBoundsEntry** map, uint32_t* cap, uint32_t needed, uint16_t epoch) noexcept {
    if (*cap > 0u && needed * 2u <= *cap) return true;
    uint32_t next = *cap ? (*cap * 2u) : 256u;
    while (needed * 2u > next) next *= 2u;
    auto* fresh = static_cast<LayoutBoundsEntry*>(std::calloc(next, sizeof(LayoutBoundsEntry)));
    if (!fresh) return false;
    const uint32_t mask = next - 1u;
    for (uint32_t i = 0; i < *cap; ++i) {
        if ((*map)[i].map_epoch != epoch) continue;
        uint32_t slot = hash_u32((*map)[i].id) & mask;
        while (fresh[slot].map_epoch == epoch) slot = (slot + 1u) & mask;
        fresh[slot] = (*map)[i];
    }
    std::free(*map);
    *map = fresh;
    *cap = next;
    return true;
}

inline void layout_bounds_map_put(
    LayoutBoundsEntry** map,
    uint32_t* cap,
    uint32_t* count,
    uint16_t epoch,
    const LayoutBoundsEntry& entry) noexcept
{
    if (entry.id == 0u) return;
    if (!layout_bounds_map_reserve(map, cap, *count + 1u, epoch)) return;
    const uint32_t mask = *cap - 1u;
    uint32_t slot = hash_u32(entry.id) & mask;
    while ((*map)[slot].map_epoch == epoch && (*map)[slot].id != entry.id) {
        slot = (slot + 1u) & mask;
    }
    if ((*map)[slot].map_epoch != epoch) ++(*count);
    (*map)[slot] = entry;
    (*map)[slot].map_epoch = epoch;
}

inline const LayoutBoundsEntry* layout_bounds_map_find(const LayoutBoundsEntry* map, uint32_t cap, uint16_t epoch, uint32_t id) noexcept {
    if (!map || cap == 0u || id == 0u) return nullptr;
    const uint32_t mask = cap - 1u;
    uint32_t slot = hash_u32(id) & mask;
    for (uint32_t probe = 0u; probe < cap; ++probe) {
        const LayoutBoundsEntry& e = map[slot];
        if (e.map_epoch != epoch) return nullptr;
        if (e.id == id) return &e;
        slot = (slot + 1u) & mask;
    }
    return nullptr;
}

inline LayoutBoundsEntry* layout_bounds_map_find_mut(LayoutBoundsEntry* map, uint32_t cap, uint16_t epoch, uint32_t id) noexcept {
    return const_cast<LayoutBoundsEntry*>(layout_bounds_map_find(map, cap, epoch, id));
}

static uint32_t retained_bounds_slot(const CachedLayoutBounds& table, uint32_t id) noexcept {
    const uint32_t mask = table.slots.count - 1u;
    uint32_t slot = hash_u32(id) & mask;
    while (table.slots.data[slot] && table.entries.data[table.slots.data[slot] - 1u].id != id) {
        slot = (slot + 1u) & mask;
    }
    return slot;
}

static void release_retained_bounds(CachedLayoutBounds* table) noexcept {
    if (table && --table->refs == 0u) {
        table->entries.destroy();
        table->slots.destroy();
        std::free(table);
    }
}

static void clear_retained_bounds(PodBuf<LayoutBoundsReplay>& scopes) noexcept {
    for (uint32_t i = 0u; i < scopes.count; ++i) release_retained_bounds(scopes.data[i].source);
    scopes.clear();
}

struct LayoutBoundsHit {
    const LayoutBoundsEntry* entry = nullptr;
    const LayoutBoundsReplay* replay = nullptr;

    uint32_t node_idx() const noexcept {
        return replay ? replay->node_idx : entry->node_idx;
    }

    Rect bounds() const noexcept {
        Rect bounds = entry->bounds;
        if (replay) {
            bounds.x += replay->origin.x;
            bounds.y += replay->origin.y;
        }
        return bounds;
    }
};

static LayoutBoundsReplayKey& layout_replay_index_slot(LayoutBoundsReplayIndex& index, uint32_t id) noexcept {
    const uint32_t mask = index.slots.count - 1u;
    uint32_t slot = hash_u32(id) & mask;
    while (index.slots.data[slot].id && index.slots.data[slot].id != id) slot = (slot + 1u) & mask;
    return index.slots.data[slot];
}

static void layout_build_replay_index(LayoutBoundsReplayIndex& index, const PodBuf<LayoutBoundsReplay>& scopes) noexcept {
    uint32_t entries = 0u;
    for (const auto& scope : std::span(scopes.data, scopes.count)) entries += scope.source->entries.count;
    uint32_t slots = 1u;
    while (slots < entries * 2u) slots *= 2u;
    if (!index.slots.reserve(slots)) return;
    index.slots.count = slots;
    std::fill_n(index.slots.data, slots, LayoutBoundsReplayKey{});
    for (uint32_t i = 0u; i < scopes.count; ++i) {
        const auto& source = scopes.data[i].source->entries;
        for (uint32_t j = 0u; j < source.count; ++j) {
            const uint32_t id = source.data[j].id;
            if (id) layout_replay_index_slot(index, id) = {id, i, j};
        }
    }
}

static bool layout_reuse_replay_index(const LayoutEngine& le) noexcept {
    const auto& current = le.cur_retained_bounds;
    const auto& previous = le.prev_retained_bounds;
    // The index stores positions in the ordered scopes and their immutable tables.
    // Both frames hold references, so a table cannot be freed and reused here.
    return le.prev_retained_index.slots.count && current.count == previous.count &&
        std::equal(current.data, current.data + current.count, previous.data,
            [](const LayoutBoundsReplay& a, const LayoutBoundsReplay& b) noexcept { return a.source == b.source; });
}

static LayoutBoundsHit layout_bounds_lookup(const LayoutEngine& le, uint32_t id, bool completed) noexcept {
    const auto* ordinary = layout_bounds_map_find(completed ? le.prev_map : le.cur_map,
        completed ? le.prev_map_cap : le.cur_map_cap, completed ? le.prev_map_epoch : le.cur_map_epoch, id);
    const auto& scopes = completed ? le.prev_retained_bounds : le.cur_retained_bounds;
    if (!scopes.count || (ordinary && ordinary->node_idx > scopes.data[scopes.count - 1u].node_idx)) {
        return {.entry = ordinary};
    }
    if (scopes.count >= kLayoutBoundsIndexMinScopes) {
        auto& index = completed || le.reuse_retained_index ? le.prev_retained_index : le.cur_retained_index;
        if (index.remaining_scan && !index.slots.count) {
            if (index.remaining_scan > scopes.count) index.remaining_scan -= scopes.count;
            else {
                index.remaining_scan = 0u;
                layout_build_replay_index(index, scopes);
            }
        }
        if (index.slots.count) {
            const auto& key = layout_replay_index_slot(index, id);
            if (key.id) {
                const auto& replay = scopes.data[key.scope];
                if (!ordinary || ordinary->node_idx <= replay.node_idx) {
                    return {&replay.source->entries.data[key.entry], &replay};
                }
            }
            return {.entry = ordinary};
        }
    }
    for (uint32_t i = scopes.count; i > 0u; --i) {
        const auto& replay = scopes.data[i - 1u];
        // The last declaration still wins when live and cached IDs overlap.
        if (ordinary && ordinary->node_idx > replay.node_idx) break;
        const uint32_t slot = retained_bounds_slot(*replay.source, id);
        if (const uint32_t found = replay.source->slots.data[slot]) {
            return {&replay.source->entries.data[found - 1u], &replay};
        }
    }
    return {.entry = ordinary};
}

// ============================================================================
// Lifecycle
// ============================================================================

void layout_engine_reset_text_cache(LayoutEngine* le) noexcept {
    if (!le) return;
    if (le->text_cache && le->text_cache_cap) {
        std::fill_n(le->text_cache, le->text_cache_cap, LayoutTextCacheEntry{});
    }
    le->text_cache_count = 0;
    le->text_cache_full = false;
    le->cached_words.clear();
}

LayoutEngine* layout_engine_create(LayoutMeasureTextFn measure_fn, void* user_data) noexcept {
    auto* le = static_cast<LayoutEngine*>(std::calloc(1u, sizeof(LayoutEngine)));
    if (!le) return nullptr;
    le->viewport = {1280.0f, 720.0f};
    le->culling_enabled = true;
    le->measure_text_fn = measure_fn;
    le->measure_text_user = user_data;
    le->nodes.reserve(256u);
    le->open_stack.reserve(64u);
    le->roots.reserve(32u);
    le->wrapped_lines.reserve(128u);
    le->cmds.reserve(256u);
    le->cached_words.reserve(512u);
    return le;
}

void layout_engine_destroy(LayoutEngine* le) noexcept {
    if (!le) return;
    le->nodes.destroy();
    le->open_stack.destroy();
    le->roots.destroy();
    le->root_scratch.destroy();
    le->wrapped_lines.destroy();
    le->cmds.destroy();
    le->text_nodes.destroy();
    le->aspect_nodes.destroy();
    le->bfs_queue.destroy();
    le->scratch_children.destroy();
    le->scratch_f.destroy();
    le->scratch_u8.destroy();
    le->scratch_col_w.destroy();
    le->scratch_tracks.destroy();
    le->scratch_track_flags.destroy();
    std::free(le->cur_map);
    std::free(le->prev_map);
    clear_retained_bounds(le->cur_retained_bounds);
    clear_retained_bounds(le->prev_retained_bounds);
    le->cur_retained_bounds.destroy();
    le->prev_retained_bounds.destroy();
    le->cur_retained_index.slots.destroy();
    le->prev_retained_index.slots.destroy();
    std::free(le->text_cache);
    le->cached_words.destroy();
    le->frame_words.destroy();
    std::free(le);
}

void layout_engine_set_viewport(LayoutEngine* le, float w, float h) noexcept {
    if (!le) return;
    le->viewport = {w > 0.0f ? w : 1.0f, h > 0.0f ? h : 1.0f};
}

Rect layout_engine_bounds(const LayoutEngine* le, uint32_t id, bool* found_out) noexcept {
    const LayoutBoundsHit hit = le && id ? layout_bounds_lookup(*le, id, true) : LayoutBoundsHit{};
    if (found_out) *found_out = hit.entry != nullptr;
    return hit.entry ? hit.bounds() : Rect{};
}

LayoutScrollData layout_engine_scroll_data(const LayoutEngine* le, uint32_t id) noexcept {
    LayoutScrollData out = {};
    if (!le || id == 0u) return out;
    const auto* entry = layout_bounds_lookup(*le, id, true).entry;
    if (entry && entry->has_scroll) {
        out.found = true;
        out.viewport_dim = {entry->bounds.w, entry->bounds.h};
        out.content_dim = entry->content_size;
    }
    return out;
}

LayoutNode* layout_engine_open_node(LayoutEngine* le) noexcept {
    if (!le || le->open_stack.count == 0u) return nullptr;
    const uint32_t idx = le->open_stack.data[le->open_stack.count - 1u];
    return idx < le->nodes.count ? &le->nodes.data[idx] : nullptr;
}

const LayoutNode* layout_engine_find_completed_node(const LayoutEngine* le, uint32_t id) noexcept {
    if (!le || id == 0u) return nullptr;
    const auto* entry = layout_bounds_lookup(*le, id, true).entry;
    return entry && !entry->is_replayed && entry->node_idx < le->nodes.count ? &le->nodes.data[entry->node_idx] : nullptr;
}

bool layout_engine_is_passive_container(const LayoutEngine* le, uint32_t id) noexcept {
    if (!le || !id) return false;
    const auto* entry = layout_bounds_lookup(*le, id, true).entry;
    return entry && entry->is_passive_container;
}

// ============================================================================
// Text Measurement & CJK + Kinsoku Tokenization Cache
// ============================================================================

inline uint64_t layout_hash_text_key(Str text, const LayoutTextConfig& cfg) noexcept {
    uint64_t h = 14695981039346656037ull;
    const auto mix = [&](const void* p, size_t n) noexcept {
        const auto* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    if (text.chars && text.length) mix(text.chars, text.length);
    mix(&cfg.font_id, sizeof(cfg.font_id));
    mix(&cfg.font_size_px, sizeof(cfg.font_size_px));
    mix(&cfg.letter_spacing, sizeof(cfg.letter_spacing));
    mix(&cfg.line_height, sizeof(cfg.line_height));
    const uint8_t flags = (cfg.wrap ? 1u : 0u) | (cfg.is_rich ? 2u : 0u);
    mix(&flags, 1u);
    if (cfg.is_rich) mix(&cfg.rich_hash, sizeof(cfg.rich_hash));
    if (cfg.opentype_flags != 0u) mix(&cfg.opentype_flags, sizeof(cfg.opentype_flags));
    if (cfg.font_features && cfg.font_feature_count > 0u) {
        mix(&cfg.font_feature_count, sizeof(cfg.font_feature_count));
        mix(cfg.font_features, size_t(cfg.font_feature_count) * sizeof(FontFeature));
    }
    return h ? h : 1ull;
}

inline bool layout_is_kinsoku_no_end(uint32_t cp) noexcept {
    return cp == 0xFF08u || cp == 0x300Au || cp == 0x300Cu || cp == 0x300Eu ||
           cp == 0x3010u || cp == 0x3008u || cp == 0x3014u || cp == 0x2018u || cp == 0x201Cu;
}

inline bool layout_is_kinsoku_no_start(uint32_t cp) noexcept {
    return cp == 0xFF0Cu || cp == 0x3002u || cp == 0x3001u || cp == 0xFF1Bu || cp == 0xFF1Au ||
           cp == 0xFF01u || cp == 0xFF1Fu || cp == 0xFF09u || cp == 0x300Bu || cp == 0x300Du ||
           cp == 0x300Fu || cp == 0x3011u || cp == 0x3009u || cp == 0x3015u || cp == 0x2019u || cp == 0x201Du;
}

inline bool layout_is_cjk_breakable(uint32_t cp) noexcept {
    return (cp >= 0x2E80u && cp <= 0x9FFFu) || (cp >= 0xAC00u && cp <= 0xD7AFu) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) || (cp >= 0xFF01u && cp <= 0xFF60u) ||
           (cp >= 0x20000u && cp <= 0x3FFFFu);
}

inline LayoutTextCacheEntry layout_measure_text_cached(LayoutEngine* le, Str text, const LayoutTextConfig& cfg) noexcept {
    if (!le->measure_text_fn) return {.unwrapped = {0.0f, cfg.font_size_px}};

    const uint64_t key = layout_hash_text_key(text, cfg);
    uint32_t slot = 0u;
    if (le->text_cache_cap != 0u) {
        const uint32_t mask = le->text_cache_cap - 1u;
        slot = static_cast<uint32_t>(key) & mask;
        while (le->text_cache[slot].occupied) {
            if (le->text_cache[slot].hash == key) return le->text_cache[slot];
            slot = (slot + 1u) & mask;
        }
    }

    const uint32_t word_limit = cfg.wrap ? text.length : 0u;
    bool cacheable = le->text_cache_count < kLayoutTextCacheEntries &&
                     word_limit <= kLayoutTextCacheWords - le->cached_words.count;
    le->text_cache_full |= !cacheable && word_limit <= kLayoutTextCacheWords;
    if (cacheable && (le->text_cache_count + 1u) * 2u > le->text_cache_cap) {
        const uint32_t next_cap = le->text_cache_cap ? (le->text_cache_cap * 2u) : 512u;
        auto* fresh = static_cast<LayoutTextCacheEntry*>(std::calloc(next_cap, sizeof(LayoutTextCacheEntry)));
        if (fresh) {
            const uint32_t mask = next_cap - 1u;
            for (uint32_t i = 0; i < le->text_cache_cap; ++i) {
                if (!le->text_cache[i].occupied) continue;
                uint32_t s = static_cast<uint32_t>(le->text_cache[i].hash) & mask;
                while (fresh[s].occupied) s = (s + 1u) & mask;
                fresh[s] = le->text_cache[i];
            }
            std::free(le->text_cache);
            le->text_cache = fresh;
            le->text_cache_cap = next_cap;
            slot = static_cast<uint32_t>(key) & mask;
            while (le->text_cache[slot].occupied) slot = (slot + 1u) & mask;
        } else {
            cacheable = false;
        }
    }

    PodBuf<LayoutMeasuredWord>& words = cacheable ? le->cached_words : le->frame_words;
    LayoutTextCacheEntry entry = {};
    entry.hash = key;
    entry.occupied = true;
    entry.uses_frame_words = !cacheable;
    entry.word_start = words.count;
    const auto publish = [&]() noexcept {
        if (cacheable) {
            le->text_cache[slot] = entry;
            ++le->text_cache_count;
        }
        return entry;
    };

    if (!cfg.wrap) {
        uint32_t len = 0;
        while (len < text.length && text.chars[len] != '\n') ++len;
        entry.unwrapped = le->measure_text_fn(Str{text.chars, len, text.is_static}, cfg, le->measure_text_user);
        entry.min_width = 0.0f;
        entry.contains_newlines = len < text.length;
        return publish();
    }

    const Vec2 space_dims = le->measure_text_fn(Str{" ", 1u, true}, cfg, le->measure_text_user);
    float max_line_w = 0.0f;
    float cur_line_w = 0.0f;
    float max_h = 0.0f;
    uint32_t start = 0;
    uint32_t end = 0;

    bool words_complete = true;
    const auto push_word = [&](uint32_t ws, uint32_t wl, float ww) noexcept {
        words_complete = words_complete && words.push(LayoutMeasuredWord{ws, wl, ww});
    };

    while (end < text.length) {
        const unsigned char ub = static_cast<unsigned char>(text.chars[end]);
        const char ch = text.chars[end];
        if (ch == ' ' || ch == '\n') {
            const uint32_t len = end - start;
            Vec2 dims = {};
            if (len > 0u) {
                dims = le->measure_text_fn(Str{text.chars + start, len, false}, cfg, le->measure_text_user);
                max_h = layout_maxf(max_h, dims.y);
            }
            entry.min_width = layout_maxf(entry.min_width, dims.x);
            if (ch == ' ') {
                float sw = space_dims.x;
                if (cfg.is_rich) {
                    const Vec2 sdims = le->measure_text_fn(Str{text.chars + end, 1u, false}, cfg, le->measure_text_user);
                    sw = sdims.x;
                    max_h = layout_maxf(max_h, sdims.y);
                } else {
                    max_h = layout_maxf(max_h, space_dims.y);
                }
                dims.x += sw;
                push_word(start, len + 1u, dims.x);
                cur_line_w += dims.x;
            } else {
                if (len > 0u) {
                    push_word(start, len, dims.x);
                    cur_line_w += dims.x;
                }
                push_word(end, 0u, 0.0f); // explicit newline sentinel
                max_line_w = layout_maxf(max_line_w, cur_line_w);
                cur_line_w = 0.0f;
                entry.contains_newlines = true;
            }
            start = end + 1u;
            ++end;
            continue;
        }
        if (ub >= 0xE0u) {
            uint32_t cp_len = 1u;
            uint32_t cp = ub;
            if ((ub & 0xF0u) == 0xE0u && end + 2u < text.length) {
                cp_len = 3u;
                cp = (uint32_t(ub & 0x0Fu) << 12) |
                     (uint32_t(static_cast<unsigned char>(text.chars[end + 1u]) & 0x3Fu) << 6) |
                     uint32_t(static_cast<unsigned char>(text.chars[end + 2u]) & 0x3Fu);
            } else if ((ub & 0xF8u) == 0xF0u && end + 3u < text.length) {
                cp_len = 4u;
                cp = (uint32_t(ub & 0x07u) << 18) |
                     (uint32_t(static_cast<unsigned char>(text.chars[end + 1u]) & 0x3Fu) << 12) |
                     (uint32_t(static_cast<unsigned char>(text.chars[end + 2u]) & 0x3Fu) << 6) |
                     uint32_t(static_cast<unsigned char>(text.chars[end + 3u]) & 0x3Fu);
            }
            if (layout_is_cjk_breakable(cp)) {
                const bool no_end = layout_is_kinsoku_no_end(cp);
                const bool no_start = layout_is_kinsoku_no_start(cp);
                if (end > start && !no_start) {
                    bool prev_opener = false;
                    if (end - start == 3u && (static_cast<unsigned char>(text.chars[start]) & 0xF0u) == 0xE0u) {
                        const uint32_t pcp = (uint32_t(static_cast<unsigned char>(text.chars[start]) & 0x0Fu) << 12) |
                            (uint32_t(static_cast<unsigned char>(text.chars[start + 1u]) & 0x3Fu) << 6) |
                            uint32_t(static_cast<unsigned char>(text.chars[start + 2u]) & 0x3Fu);
                        prev_opener = layout_is_kinsoku_no_end(pcp);
                    }
                    if (!prev_opener) {
                        const Vec2 dims = le->measure_text_fn(Str{text.chars + start, end - start, false}, cfg, le->measure_text_user);
                        max_h = layout_maxf(max_h, dims.y);
                        entry.min_width = layout_maxf(entry.min_width, dims.x);
                        push_word(start, end - start, dims.x);
                        cur_line_w += dims.x;
                        start = end;
                    }
                }
                end += cp_len;
                if (!no_end) {
                    bool next_no_start = false;
                    if (end < text.length) {
                        const unsigned char nb = static_cast<unsigned char>(text.chars[end]);
                        if (nb == ',' || nb == '.' || nb == '!' || nb == '?' || nb == ';' || nb == ':' || nb == ')' || nb == ']' || nb == '}') {
                            next_no_start = true;
                        } else if ((nb & 0xF0u) == 0xE0u && end + 2u < text.length) {
                            const uint32_t ncp = (uint32_t(nb & 0x0Fu) << 12) |
                                (uint32_t(static_cast<unsigned char>(text.chars[end + 1u]) & 0x3Fu) << 6) |
                                uint32_t(static_cast<unsigned char>(text.chars[end + 2u]) & 0x3Fu);
                            next_no_start = layout_is_kinsoku_no_start(ncp);
                        }
                    }
                    if (!next_no_start && end > start) {
                        const Vec2 dims = le->measure_text_fn(Str{text.chars + start, end - start, false}, cfg, le->measure_text_user);
                        max_h = layout_maxf(max_h, dims.y);
                        entry.min_width = layout_maxf(entry.min_width, dims.x);
                        push_word(start, end - start, dims.x);
                        cur_line_w += dims.x;
                        start = end;
                    }
                }
                continue;
            }
            end += cp_len;
            continue;
        }
        ++end;
    }

    if (end > start) {
        const Vec2 dims = le->measure_text_fn(Str{text.chars + start, end - start, false}, cfg, le->measure_text_user);
        max_h = layout_maxf(max_h, dims.y);
        entry.min_width = layout_maxf(entry.min_width, dims.x);
        push_word(start, end - start, dims.x);
        cur_line_w += dims.x;
    }
    max_line_w = layout_maxf(max_line_w, cur_line_w);
    if (max_h <= 0.0f) max_h = space_dims.y > 0.0f ? space_dims.y : cfg.font_size_px;
    entry.unwrapped = {max_line_w, max_h};
    if (!words_complete) {
        words.count = entry.word_start;
        return entry;
    }
    entry.word_count = words.count - entry.word_start;
    return publish();
}

// ============================================================================
// Frame Begin & Tree Construction (Pass 1 Intrinsic Bottom-Up on Close)
// ============================================================================

inline uint32_t layout_grid_col_count(const LayoutNode& n) noexcept {
    return n.cfg.grid_col_track_count ? n.cfg.grid_col_track_count : n.cfg.grid_columns;
}

inline bool layout_is_rows(const LayoutNode& n) noexcept {
    return layout_grid_col_count(n) > 0u || (n.cfg.wrap && n.cfg.axis == Axis::Row);
}

inline void layout_update_aspect_box(LayoutNode& n) noexcept {
    if (!n.is_text && n.cfg.aspect_ratio > 0.0f) {
        if (n.width == 0.0f && n.height != 0.0f) {
            n.width = n.height * n.cfg.aspect_ratio;
        } else if (n.width != 0.0f && n.height == 0.0f) {
            n.height = n.width / n.cfg.aspect_ratio;
        }
    }
}

inline uint32_t layout_place_grid_children(LayoutEngine* le, LayoutNode& p, uint32_t col_count) noexcept {
    bool any_row_span = false;
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        if (!le->nodes.data[ci].is_text && le->nodes.data[ci].cfg.grid_row_span > 1u) {
            any_row_span = true;
            break;
        }
    }
    if (!any_row_span) {
        uint32_t row = 0, col = 0;
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            LayoutNode& ch = le->nodes.data[ci];
            uint32_t span = ch.is_text ? 1u : (ch.cfg.grid_col_span ? ch.cfg.grid_col_span : 1u);
            if (span > col_count) span = col_count;
            if (col + span > col_count) { ++row; col = 0; }
            ch.cell_row = static_cast<int32_t>(row);
            ch.cell_col = static_cast<int32_t>(col);
            ch.cell_col_span = static_cast<int32_t>(span);
            ch.cell_row_span = 1;
            col += span;
        }
        return p.child_count > 0u ? (row + 1u) : 0u;
    }

    // 2D occupancy grid when any child spans multiple rows.
    le->scratch_u8.clear();
    uint32_t occ_rows = 0;
    const auto ensure_rows = [&](uint32_t needed_rows) noexcept -> bool {
        if (needed_rows <= occ_rows) return true;
        const uint32_t needed_cells = needed_rows * col_count;
        if (!le->scratch_u8.reserve(needed_cells)) return false;
        std::memset(le->scratch_u8.data + occ_rows * col_count, 0, size_t(needed_cells - occ_rows * col_count));
        le->scratch_u8.count = needed_cells;
        occ_rows = needed_rows;
        return true;
    };

    uint32_t cur_row = 0, cur_col = 0, max_row_end = 0;
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        LayoutNode& ch = le->nodes.data[ci];
        uint32_t cspan = ch.is_text ? 1u : (ch.cfg.grid_col_span ? ch.cfg.grid_col_span : 1u);
        uint32_t rspan = ch.is_text ? 1u : (ch.cfg.grid_row_span ? ch.cfg.grid_row_span : 1u);
        if (cspan > col_count) cspan = col_count;
        for (;;) {
            if (cur_col + cspan > col_count) { ++cur_row; cur_col = 0; }
            if (!ensure_rows(cur_row + rspan)) break;
            bool free_slot = true;
            for (uint32_t r = cur_row; r < cur_row + rspan && free_slot; ++r) {
                for (uint32_t c = cur_col; c < cur_col + cspan; ++c) {
                    if (le->scratch_u8.data[r * col_count + c]) { free_slot = false; break; }
                }
            }
            if (free_slot) break;
            ++cur_col;
        }
        ch.cell_row = static_cast<int32_t>(cur_row);
        ch.cell_col = static_cast<int32_t>(cur_col);
        ch.cell_col_span = static_cast<int32_t>(cspan);
        ch.cell_row_span = static_cast<int32_t>(rspan);
        for (uint32_t r = cur_row; r < cur_row + rspan && r < occ_rows; ++r) {
            for (uint32_t c = cur_col; c < cur_col + cspan; ++c) {
                le->scratch_u8.data[r * col_count + c] = 1u;
            }
        }
        if (cur_row + rspan > max_row_end) max_row_end = cur_row + rspan;
        cur_col += cspan;
    }
    return max_row_end;
}

inline void layout_solve_grid_tracks(
    LayoutEngine* le,
    uint32_t n,
    const LayoutGridTrack* tracks,
    uint32_t track_count,
    float avail,
    bool intrinsic,
    float* out_sizes) noexcept
{
    if (n == 0u) return;
    if (!le->scratch_tracks.reserve(n * 3u) || !le->scratch_track_flags.reserve(n)) return;
    float* weights = le->scratch_tracks.data;
    float* mins    = weights + n;
    float* maxs    = mins + n;
    uint8_t* active = le->scratch_track_flags.data;
    for (uint32_t i = 0; i < n; ++i) {
        LayoutGridTrack t = {};
        if (i < track_count && tracks) t = tracks[i];
        mins[i] = t.min_px > 0.0f ? t.min_px : 0.0f;
        maxs[i] = t.max_px > 0.0f ? t.max_px : kLayoutMaxFloat;
        active[i] = ((t.kind == SizingKind::Grow) && !intrinsic) ? 1u : 0u;
        weights[i] = t.value > 0.0f ? t.value : 1.0f;
        float base = out_sizes[i];
        if (t.kind == SizingKind::Fixed) base = t.value;
        else if (t.kind == SizingKind::Percent && !intrinsic) base = avail * t.value;
        out_sizes[i] = layout_minf(maxs[i], layout_maxf(mins[i], base));
    }
    if (intrinsic) return;
    for (uint32_t pass = 0; pass <= n; ++pass) {
        float remaining = avail;
        float weight = 0.0f;
        for (uint32_t i = 0; i < n; ++i) {
            if (active[i]) weight += weights[i];
            else remaining -= out_sizes[i];
        }
        if (weight <= 0.0f) break;
        bool froze = false;
        float bounded_sum = 0.0f;
        const float pos_rem = layout_maxf(0.0f, remaining);
        for (uint32_t i = 0; i < n; ++i) {
            if (!active[i]) continue;
            const float v = pos_rem * weights[i] / weight;
            out_sizes[i] = layout_minf(maxs[i], layout_maxf(mins[i], v));
            bounded_sum += out_sizes[i];
        }
        for (uint32_t i = 0; i < n; ++i) {
            if (!active[i]) continue;
            const float v = pos_rem * weights[i] / weight;
            if ((bounded_sum > remaining && v < mins[i]) || (bounded_sum < remaining && v > maxs[i])) {
                active[i] = 0u;
                froze = true;
            }
        }
        if (!froze) break;
    }
}

inline void layout_compute_grid_columns(LayoutEngine* le, LayoutNode& p, float* widths, bool intrinsic) noexcept {
    const uint32_t n = layout_grid_col_count(p);
    const float avail = layout_maxf(0.0f, p.width - p.cfg.padding.left - p.cfg.padding.right - float(n > 1u ? n - 1u : 0u) * p.cfg.child_gap);
    for (uint32_t c = 0; c < n; ++c) widths[c] = 0.0f;
    (void)layout_place_grid_children(le, p, n);
    const auto is_fit_col = [&](uint32_t c) noexcept -> bool {
        return (c >= p.cfg.grid_col_track_count) ||
               (p.cfg.grid_col_tracks[c].kind == SizingKind::Fit) ||
               (intrinsic && p.cfg.grid_col_tracks[c].kind == SizingKind::Grow);
    };
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        const LayoutNode& ch = le->nodes.data[ci];
        if (ch.cell_col_span == 1) {
            const uint32_t c = static_cast<uint32_t>(ch.cell_col);
            if (c < n && is_fit_col(c)) {
                const float outer_w = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
                if (outer_w > widths[c]) widths[c] = outer_w;
            }
        }
    }
    // Distribute spanning items (col_span > 1) across spanned Fit columns.
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        const LayoutNode& ch = le->nodes.data[ci];
        if (ch.cell_col_span <= 1) continue;
        const uint32_t c0 = static_cast<uint32_t>(ch.cell_col);
        const uint32_t c1 = c0 + static_cast<uint32_t>(ch.cell_col_span);
        float spanned = float(ch.cell_col_span - 1) * p.cfg.child_gap;
        uint32_t fit_cnt = 0u;
        for (uint32_t c = c0; c < c1 && c < n; ++c) {
            const bool is_fixed = (c < p.cfg.grid_col_track_count && p.cfg.grid_col_tracks[c].kind == SizingKind::Fixed);
            spanned += is_fixed ? p.cfg.grid_col_tracks[c].value : widths[c];
            if (is_fit_col(c)) ++fit_cnt;
        }
        const float need = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
        if (need > spanned && fit_cnt > 0u) {
            const float add = (need - spanned) / float(fit_cnt);
            for (uint32_t c = c0; c < c1 && c < n; ++c) {
                if (is_fit_col(c)) widths[c] += add;
            }
        }
    }
    layout_solve_grid_tracks(le, n, p.cfg.grid_col_tracks, p.cfg.grid_col_track_count, avail, intrinsic, widths);
}

void layout_begin(LayoutEngine* le, float viewport_w, float viewport_h) noexcept {
    if (!le) return;
    if (le->text_cache_full) layout_engine_reset_text_cache(le);
    layout_engine_set_viewport(le, viewport_w, viewport_h);
    le->nodes.clear();
    le->open_stack.clear();
    le->roots.clear();
    le->wrapped_lines.clear();
    le->cmds.clear();
    le->text_nodes.clear();
    le->aspect_nodes.clear();
    if (++le->cur_map_epoch == 0u) {
        std::fill_n(le->cur_map, le->cur_map_cap, LayoutBoundsEntry{});
        le->cur_map_epoch = 1u;
    }
    clear_retained_bounds(le->cur_retained_bounds);
    le->cur_map_count = 0;

    // Allocate synthetic Root node 0.
    LayoutNode* root = le->nodes.push_uninit();
    if (!root) return;
    *root = LayoutNode{};
    root->id = id("EtchRoot");
    root->cfg.width = Sizing::fixed(le->viewport.x);
    root->cfg.height = Sizing::fixed(le->viewport.y);
    root->width = le->viewport.x;
    root->height = le->viewport.y;
    root->min_w = le->viewport.x;
    root->min_h = le->viewport.y;
    le->open_stack.push(0u);
    le->roots.push(LayoutRoot{.node_idx = 0u, .parent_idx = kLayoutInvalidNode, .order = 0u, .z_index = 0});
    layout_bounds_map_put(&le->cur_map, &le->cur_map_cap, &le->cur_map_count, le->cur_map_epoch,
        LayoutBoundsEntry{.id = root->id, .node_idx = 0u});
}

uint32_t layout_open(LayoutEngine* le, uint32_t explicit_id) noexcept {
    if (!le || le->open_stack.count == 0u) return kLayoutInvalidNode;
    const uint32_t parent_idx = le->open_stack.data[le->open_stack.count - 1u];
    const uint32_t idx = le->nodes.count;
    LayoutNode* n = le->nodes.push_uninit();
    if (!n) return kLayoutInvalidNode;
    *n = LayoutNode{};
    const uint32_t parent_id = le->nodes.data[parent_idx].id;
    const uint32_t sib_ord = le->nodes.data[parent_idx].auto_child_seq++;
    n->id = explicit_id ? explicit_id : layout_auto_id(parent_id, sib_ord);
    n->parent_idx = parent_idx;
    le->open_stack.push(idx);
    layout_bounds_map_put(&le->cur_map, &le->cur_map_cap, &le->cur_map_count, le->cur_map_epoch,
        LayoutBoundsEntry{.id = n->id, .node_idx = idx});
    return idx;
}

void layout_configure_open(LayoutEngine* le, const LayoutNodeConfig& cfg) noexcept {
    LayoutNode* n = layout_engine_open_node(le);
    if (!n) return;
    const uint32_t idx = le->open_stack.data[le->open_stack.count - 1u];
    n->cfg = cfg;
    if (cfg.cached_subtree_hit) {
        auto* meta = static_cast<SubtreeMeta*>(cfg.user_data);
        if (auto* table = meta->retained_bounds) {
            if (le->cur_retained_bounds.push({.source = table, .node_idx = idx})) {
                ++table->refs;
                meta->retained_bounds_slot = le->cur_retained_bounds.count - 1u;
            } else {
                meta->replay_bounds = {table->entries.data, table->entries.count};
            }
        }
        for (auto entry : meta->replay_bounds) {
            entry.node_idx = idx;
            layout_bounds_map_put(&le->cur_map, &le->cur_map_cap, &le->cur_map_count, le->cur_map_epoch, entry);
        }
    }
    if (n->cfg.attach_to != AttachTo::None || n->cfg.position_mode == PositionMode::Fixed) {
        n->is_floating = true;
        le->roots.push(LayoutRoot{
            .node_idx = idx,
            .parent_idx = n->parent_idx,
            .order = le->roots.count,
            .z_index = n->cfg.z_index,
        });
    } else if (n->cfg.position_mode == PositionMode::Absolute && n->parent_idx != kLayoutInvalidNode) {
        n->is_absolute = true;
        LayoutNode& p = le->nodes.data[n->parent_idx];
        n->decl_order = p.child_count + p.abs_child_count;
        if (p.last_abs_child == kLayoutInvalidNode) p.first_abs_child = idx;
        else le->nodes.data[p.last_abs_child].next_sibling = idx;
        p.last_abs_child = idx;
        ++p.abs_child_count;
    } else if (n->parent_idx != kLayoutInvalidNode) {
        LayoutNode& p = le->nodes.data[n->parent_idx];
        n->decl_order = p.child_count + p.abs_child_count;
        if (p.last_child == kLayoutInvalidNode) p.first_child = idx;
        else le->nodes.data[p.last_child].next_sibling = idx;
        p.last_child = idx;
        ++p.child_count;
        if (n->cfg.position_mode == PositionMode::Sticky) ++p.sticky_child_count;
    }
    if (n->cfg.aspect_ratio > 0.0f) {
        le->aspect_nodes.push(idx);
    }
}

inline float layout_effective_baseline(const LayoutNode& ch) noexcept {
    return ch.first_baseline_px >= 0.0f ? ch.first_baseline_px : ch.height;
}

inline bool layout_child_is_baseline(const LayoutNode& parent, const LayoutNode& ch) noexcept {
    if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
        return ch.cfg.align_self == AlignSelf::Baseline;
    }
    return parent.cfg.align_y == AlignY::Baseline;
}

inline void layout_update_node_baseline(LayoutEngine* le, LayoutNode& n) noexcept {
    if (n.is_text) {
        n.first_baseline_px = n.text_cfg.first_baseline_px >= 0.0f
            ? n.text_cfg.first_baseline_px
            : (n.height * 0.8f);
        return;
    }
    if (n.cfg.intrinsic_baseline_px >= 0.0f) {
        n.first_baseline_px = n.cfg.intrinsic_baseline_px;
        return;
    }
    n.first_baseline_px = -1.0f;
    if (n.child_count == 0u) return;
    const LayoutNodeConfig& c = n.cfg;
    const float pad_y = c.padding.top + c.padding.bottom;
    const float inner_h = layout_maxf(0.0f, n.height - pad_y);
    if (layout_is_rows(n)) {
        bool any_bl = false;
        float max_asc = 0.0f;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.cell_row != 0) continue;
            if (layout_child_is_baseline(n, ch)) {
                any_bl = true;
                max_asc = layout_maxf(max_asc, ch.cfg.margin.top + layout_effective_baseline(ch));
            }
        }
        if (any_bl) {
            n.first_baseline_px = c.padding.top + max_asc;
            return;
        }
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.cell_row != 0 || ch.first_baseline_px < 0.0f) continue;
            const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
            const float row_h = ch.cell_h > 0.0f ? ch.cell_h : inner_h;
            const float dy = layout_maxf(0.0f, row_h - ch.height - my);
            float ay = c.align_y == AlignY::Center ? dy * 0.5f : (c.align_y == AlignY::Bottom ? dy : 0.0f);
            if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
                if (ch.cfg.align_self == AlignSelf::Start || ch.cfg.align_self == AlignSelf::Stretch) ay = 0.0f;
                else if (ch.cfg.align_self == AlignSelf::Center) ay = dy * 0.5f;
                else if (ch.cfg.align_self == AlignSelf::End) ay = dy;
            }
            n.first_baseline_px = c.padding.top + ch.cfg.margin.top + ay + ch.first_baseline_px;
            return;
        }
    } else if (c.axis == Axis::Row) {
        bool any_bl = false;
        float max_asc = 0.0f;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (layout_child_is_baseline(n, ch)) {
                any_bl = true;
                max_asc = layout_maxf(max_asc, ch.cfg.margin.top + layout_effective_baseline(ch));
            }
        }
        if (any_bl) {
            n.first_baseline_px = c.padding.top + max_asc;
            return;
        }
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.first_baseline_px < 0.0f) continue;
            const float oh = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
            const float cross_extra = layout_maxf(0.0f, inner_h - oh);
            float cy = c.align_y == AlignY::Center ? cross_extra * 0.5f : (c.align_y == AlignY::Bottom ? cross_extra : 0.0f);
            if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
                if (ch.cfg.align_self == AlignSelf::Start || ch.cfg.align_self == AlignSelf::Stretch) cy = 0.0f;
                else if (ch.cfg.align_self == AlignSelf::Center) cy = cross_extra * 0.5f;
                else if (ch.cfg.align_self == AlignSelf::End) cy = cross_extra;
            }
            n.first_baseline_px = c.padding.top + cy + ch.cfg.margin.top + ch.first_baseline_px;
            return;
        }
    } else {
        float content_h = float(n.child_count > 1u ? n.child_count - 1u : 0u) * c.child_gap;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            content_h += ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
        }
        const float main_extra = layout_maxf(0.0f, inner_h - content_h);
        float main_offset = 0.0f;
        float step_gap = c.child_gap;
        if (c.justify != Justify::Start) {
            if (c.justify == Justify::Center) main_offset = main_extra * 0.5f;
            else if (c.justify == Justify::End) main_offset = main_extra;
            else if (c.justify == Justify::SpaceBetween && n.child_count > 1u) step_gap += main_extra / float(n.child_count - 1u);
            else if (c.justify == Justify::SpaceAround && n.child_count > 0u) {
                const float s = main_extra / float(n.child_count);
                main_offset = s * 0.5f;
                step_gap += s;
            } else if (c.justify == Justify::SpaceEvenly && n.child_count > 0u) {
                const float s = main_extra / float(n.child_count + 1u);
                main_offset = s;
                step_gap += s;
            }
        } else {
            if (c.align_y == AlignY::Center) main_offset = main_extra * 0.5f;
            else if (c.align_y == AlignY::Bottom) main_offset = main_extra;
        }
        float cursor = main_offset;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.first_baseline_px >= 0.0f) {
                n.first_baseline_px = c.padding.top + cursor + ch.cfg.margin.top + ch.first_baseline_px;
                return;
            }
            cursor += ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom + step_gap;
        }
    }
}

void layout_close(LayoutEngine* le) noexcept {
    if (!le || le->open_stack.count == 0u) return;
    const uint32_t idx = le->open_stack.data[--le->open_stack.count];
    LayoutNode& n = le->nodes.data[idx];
    const LayoutNodeConfig& c = n.cfg;
    const float pad_x = c.padding.left + c.padding.right;
    const float pad_y = c.padding.top + c.padding.bottom;

    n.width = pad_x;
    n.height = pad_y;
    n.min_w = pad_x;
    n.min_h = pad_y;

    const uint32_t col_count = layout_grid_col_count(n);
    if (col_count > 0u) {
        float w = pad_x;
        if (le->scratch_col_w.reserve(col_count)) {
            float* widths = le->scratch_col_w.data;
            layout_compute_grid_columns(le, n, widths, true);
            for (uint32_t ci = 0; ci < col_count; ++ci) w += widths[ci] + (ci ? c.child_gap : 0.0f);
            n.width = w;
        }
        n.min_w = c.clip_x ? pad_x : w;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            const float ch_h = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
            const float ch_mh = ch.min_h + ch.cfg.margin.top + ch.cfg.margin.bottom;
            n.height = layout_maxf(n.height, ch_h + pad_y);
            if (!c.clip_y) n.min_h = layout_maxf(n.min_h, ch_mh + pad_y);
        }
    } else if (c.axis == Axis::Row) {
        bool any_bl = false;
        float max_asc = 0.0f;
        float max_desc = 0.0f;
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            const float mx = ch.cfg.margin.left + ch.cfg.margin.right;
            const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
            n.width += ch.width + mx;
            n.height = layout_maxf(n.height, ch.height + my + pad_y);
            if (layout_child_is_baseline(n, ch)) {
                any_bl = true;
                const float eff_b = layout_effective_baseline(ch);
                max_asc = layout_maxf(max_asc, ch.cfg.margin.top + eff_b);
                max_desc = layout_maxf(max_desc, ch.cfg.margin.bottom + layout_maxf(0.0f, ch.height - eff_b));
            }
            if (!c.clip_x) {
                n.min_w = c.wrap ? layout_maxf(n.min_w, pad_x + ch.min_w + mx) : (n.min_w + ch.min_w + mx);
            }
            if (!c.clip_y) {
                n.min_h = layout_maxf(n.min_h, ch.min_h + my + pad_y);
            }
        }
        if (any_bl) {
            const float bl_h = pad_y + max_asc + max_desc;
            n.height = layout_maxf(n.height, bl_h);
            if (!c.clip_y) n.min_h = layout_maxf(n.min_h, bl_h);
        }
        const float gaps = float(n.child_count > 1u ? n.child_count - 1u : 0u) * c.child_gap;
        n.width += gaps;
        if (!c.clip_x && !c.wrap) n.min_w += gaps;
    } else {
        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            const float mx = ch.cfg.margin.left + ch.cfg.margin.right;
            const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
            n.width = layout_maxf(n.width, ch.width + mx + pad_x);
            n.height += ch.height + my;
            if (!c.clip_x) n.min_w = layout_maxf(n.min_w, ch.min_w + mx + pad_x);
            if (!c.clip_y) n.min_h += ch.min_h + my;
        }
        const float gaps = float(n.child_count > 1u ? n.child_count - 1u : 0u) * c.child_gap;
        n.height += gaps;
        if (!c.clip_y) n.min_h += gaps;
    }

    if (c.shrink_width && (c.width.kind == SizingKind::Fit || c.width.kind == SizingKind::Grow)) {
        n.min_w = pad_x;
    }
    if (c.shrink_height && (c.height.kind == SizingKind::Fit || c.height.kind == SizingKind::Grow)) {
        n.min_h = pad_y;
    }

    if (c.width.kind == SizingKind::Fixed) {
        n.width = c.width.value > 0.0f ? c.width.value : 0.0f;
        n.min_w = n.width;
    } else if (c.width.kind != SizingKind::Percent) {
        const float lo = layout_sizing_min(c.width);
        const float hi = layout_sizing_max(c.width);
        n.width = layout_clampf(n.width, lo, hi);
        n.min_w = layout_clampf(n.min_w, lo, hi);
    } else {
        n.width = 0.0f;
        n.min_w = 0.0f;
    }

    if (c.height.kind == SizingKind::Fixed) {
        n.height = c.height.value > 0.0f ? c.height.value : 0.0f;
        n.min_h = n.height;
    } else if (c.height.kind != SizingKind::Percent) {
        const float lo = layout_sizing_min(c.height);
        const float hi = layout_sizing_max(c.height);
        n.height = layout_clampf(n.height, lo, hi);
        n.min_h = layout_clampf(n.min_h, lo, hi);
    } else {
        n.height = 0.0f;
        n.min_h = 0.0f;
    }

    layout_update_aspect_box(n);
    layout_update_node_baseline(le, n);
}

uint32_t layout_open_text(LayoutEngine* le, Str text, const LayoutTextConfig& cfg) noexcept {
    if (!le || le->open_stack.count == 0u) return 0u;
    const uint32_t parent_idx = le->open_stack.data[le->open_stack.count - 1u];
    const uint32_t idx = le->nodes.count;
    LayoutNode* n = le->nodes.push_uninit();
    if (!n) return 0u;
    *n = LayoutNode{};
    LayoutNode& parent = le->nodes.data[parent_idx];
    n->id = layout_auto_id(parent.id, parent.auto_child_seq++);
    n->parent_idx = parent_idx;
    n->is_text = true;
    n->text = text;
    n->text_cfg = cfg;
    n->cfg.width = Sizing::fit();
    n->cfg.height = Sizing::fit();

    n->decl_order = parent.child_count + parent.abs_child_count;
    if (parent.last_child == kLayoutInvalidNode) parent.first_child = idx;
    else le->nodes.data[parent.last_child].next_sibling = idx;
    parent.last_child = idx;
    ++parent.child_count;

    const LayoutTextCacheEntry measured = layout_measure_text_cached(le, text, cfg);
    n->text_word_start = measured.word_start;
    n->text_word_count = measured.word_count;
    n->text_contains_newlines = measured.contains_newlines;
    n->text_uses_frame_words = measured.uses_frame_words;
    const Vec2 unwrapped = measured.unwrapped;
    const float line_h = cfg.line_height > 0.0f ? cfg.line_height : unwrapped.y;
    n->text_preferred = unwrapped;
    n->width = unwrapped.x;
    n->height = line_h;
    n->min_w = (cfg.ellipsis || cfg.max_lines > 0u) ? 0.0f : measured.min_width;
    n->min_h = line_h;
    n->first_baseline_px = cfg.first_baseline_px >= 0.0f ? cfg.first_baseline_px : (line_h * 0.8f);

    le->text_nodes.push(idx);
    layout_bounds_map_put(&le->cur_map, &le->cur_map_cap, &le->cur_map_count, le->cur_map_epoch,
        LayoutBoundsEntry{.id = n->id, .node_idx = idx});
    return n->id;
}

// ============================================================================
// Pass 2 & Pass 5: Grid / Wrap / Flexbox Axis Solvers
// ============================================================================

inline void layout_size_rows_x(LayoutEngine* le, LayoutNode& p) noexcept {
    const LayoutNodeConfig& c = p.cfg;
    const float avail = layout_maxf(0.0f, p.width - c.padding.left - c.padding.right);
    const uint32_t col_count = layout_grid_col_count(p);
    if (col_count > 0u) {
        if (!le->scratch_col_w.reserve(col_count)) return;
        float* widths = le->scratch_col_w.data;
        layout_compute_grid_columns(le, p, widths, false);
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            LayoutNode& ch = le->nodes.data[ci];
            float x = 0.0f, w = 0.0f;
            for (int32_t k = 0; k < ch.cell_col; ++k) x += widths[k] + c.child_gap;
            for (int32_t k = 0; k < ch.cell_col_span; ++k) w += widths[ch.cell_col + k];
            w += float(ch.cell_col_span - 1) * c.child_gap;
            ch.cell_x = x;
            ch.cell_w = w;
            const float mx = ch.cfg.margin.left + ch.cfg.margin.right;
            const float inner_cell = layout_maxf(0.0f, w - mx);
            if (ch.is_text) {
                ch.width = inner_cell;
            } else if (ch.cfg.width.kind == SizingKind::Percent) {
                ch.width = inner_cell * ch.cfg.width.value;
            } else if (ch.cfg.width.kind == SizingKind::Fixed) {
                ch.width = ch.cfg.width.value;
            } else {
                ch.width = layout_clampf(inner_cell, layout_sizing_min(ch.cfg.width), layout_sizing_max(ch.cfg.width));
            }
            layout_update_aspect_box(ch);
        }
        return;
    }

    // Flex-wrap row partitioning.
    le->scratch_children.clear();
    int32_t row = 0;
    float used = 0.0f;
    bool first = true;
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        LayoutNode& ch = le->nodes.data[ci];
        le->scratch_children.push(ci);
        if (!ch.is_text && ch.cfg.width.kind == SizingKind::Percent) {
            ch.width = layout_maxf(ch.min_w, avail * ch.cfg.width.value);
            layout_update_aspect_box(ch);
        }
        const float outer_w = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
        const float next = used + (first ? 0.0f : c.child_gap) + outer_w;
        if (!first && next > avail + kLayoutEpsilon) {
            ++row;
            used = 0.0f;
            first = true;
        }
        ch.cell_row = row;
        used += (first ? 0.0f : c.child_gap) + outer_w;
        first = false;
    }

    const uint32_t n = le->scratch_children.count;
    for (uint32_t start = 0; start < n;) {
        uint32_t end = start + 1u;
        const int32_t r_id = le->nodes.data[le->scratch_children.data[start]].cell_row;
        while (end < n && le->nodes.data[le->scratch_children.data[end]].cell_row == r_id) ++end;
        const uint32_t live = end - start;
        for (uint32_t pass = 0; pass <= live; ++pass) {
            float sum = 0.0f;
            for (uint32_t i = start; i < end; ++i) {
                const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                sum += ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
            }
            const float extra = avail - sum - float(live > 1u ? live - 1u : 0u) * c.child_gap;
            if (extra < 0.0f && c.scroll_x) break;
            if (std::fabs(extra) < kLayoutEpsilon) break;
            float total_w = 0.0f;
            for (uint32_t i = start; i < end; ++i) {
                const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                if (extra > 0.0f) {
                    const bool can_grow = !ch.is_text && (ch.cfg.width.kind == SizingKind::Grow || ch.cfg.flex_grow > 0.0f);
                    const float hi = (ch.cfg.width.kind == SizingKind::Fixed && ch.cfg.flex_grow > 0.0f)
                        ? (ch.cfg.width.max > 0.0f ? ch.cfg.width.max : kLayoutMaxFloat)
                        : layout_sizing_max(ch.cfg.width);
                    if (can_grow && ch.width < hi - kLayoutEpsilon) {
                        total_w += ch.cfg.flex_grow > 0.0f ? ch.cfg.flex_grow : 1.0f;
                    }
                } else {
                    const bool can_shrink = ch.is_text || (ch.cfg.width.kind != SizingKind::Fixed && ch.cfg.width.kind != SizingKind::Percent && ch.cfg.flex_shrink > 0.0f);
                    if (can_shrink && ch.width > ch.min_w + kLayoutEpsilon) {
                        total_w += ch.is_text ? 1.0f : ch.cfg.flex_shrink;
                    }
                }
            }
            if (total_w <= 0.0f) break;
            for (uint32_t i = start; i < end; ++i) {
                LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                if (extra > 0.0f) {
                    const bool can_grow = !ch.is_text && (ch.cfg.width.kind == SizingKind::Grow || ch.cfg.flex_grow > 0.0f);
                    if (can_grow) {
                        const float wt = ch.cfg.flex_grow > 0.0f ? ch.cfg.flex_grow : 1.0f;
                        const float hi = (ch.cfg.width.kind == SizingKind::Fixed && ch.cfg.flex_grow > 0.0f)
                            ? (ch.cfg.width.max > 0.0f ? ch.cfg.width.max : kLayoutMaxFloat)
                            : layout_sizing_max(ch.cfg.width);
                        ch.width = layout_clampf(ch.width + extra * wt / total_w, ch.min_w, hi);
                        layout_update_aspect_box(ch);
                    }
                } else {
                    const bool can_shrink = ch.is_text || (ch.cfg.width.kind != SizingKind::Fixed && ch.cfg.width.kind != SizingKind::Percent && ch.cfg.flex_shrink > 0.0f);
                    if (can_shrink) {
                        const float wt = ch.is_text ? 1.0f : ch.cfg.flex_shrink;
                        const float hi = ch.is_text ? kLayoutMaxFloat : layout_sizing_max(ch.cfg.width);
                        ch.width = layout_clampf(ch.width + extra * wt / total_w, ch.min_w, hi);
                        layout_update_aspect_box(ch);
                    }
                }
            }
        }
        start = end;
    }
}

inline Vec2 layout_row_metrics(LayoutEngine* le, LayoutNode& p, bool stretch_y) noexcept {
    const LayoutNodeConfig& c = p.cfg;
    const uint32_t col_count = layout_grid_col_count(p);
    if (col_count > 0u) {
        uint32_t max_row_end = 0;
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            const uint32_t rend = static_cast<uint32_t>(ch.cell_row + ch.cell_row_span);
            if (rend > max_row_end) max_row_end = rend;
        }
        if (c.grid_row_track_count > max_row_end) max_row_end = c.grid_row_track_count;
        if (max_row_end == 0u) return {};

        le->scratch_f.clear();
        if (!le->scratch_f.reserve(max_row_end * 2u)) return {};
        float* row_h = le->scratch_f.data;
        float* row_y = le->scratch_f.data + max_row_end;
        for (uint32_t r = 0; r < max_row_end; ++r) row_h[r] = 0.0f;

        // Single-row items set base intrinsic row heights.
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.cell_row_span == 1) {
                const uint32_t r = static_cast<uint32_t>(ch.cell_row);
                const float outer_h = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
                const bool fit_row = (r >= c.grid_row_track_count) ||
                    (c.grid_row_tracks[r].kind == SizingKind::Fit) ||
                    (!stretch_y && c.grid_row_tracks[r].kind == SizingKind::Grow);
                if (fit_row && outer_h > row_h[r]) row_h[r] = outer_h;
            }
        }
        // Solve explicit row tracks if provided (supporting px/fr/percent/fit + min/max).
        if (c.grid_row_track_count > 0u) {
            const float avail_h = layout_maxf(0.0f, p.height - c.padding.top - c.padding.bottom - float(max_row_end > 1u ? max_row_end - 1u : 0u) * c.cross_gap);
            layout_solve_grid_tracks(le, max_row_end, c.grid_row_tracks, c.grid_row_track_count, avail_h, !stretch_y, row_h);
        }
        // Expand auto rows if a multi-row spanning item is taller than its spanned tracks.
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            const LayoutNode& ch = le->nodes.data[ci];
            if (ch.cell_row_span <= 1) continue;
            const uint32_t r0 = static_cast<uint32_t>(ch.cell_row);
            const uint32_t r1 = r0 + static_cast<uint32_t>(ch.cell_row_span);
            float spanned = float(ch.cell_row_span - 1) * c.cross_gap;
            for (uint32_t r = r0; r < r1 && r < max_row_end; ++r) spanned += row_h[r];
            const float need = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
            if (need > spanned) {
                const float add = (need - spanned) / float(ch.cell_row_span);
                for (uint32_t r = r0; r < r1 && r < max_row_end; ++r) row_h[r] += add;
            }
        }
        float y = 0.0f;
        for (uint32_t r = 0; r < max_row_end; ++r) {
            row_y[r] = y;
            y += row_h[r] + (r + 1u < max_row_end ? c.cross_gap : 0.0f);
        }
        float max_w = 0.0f;
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            LayoutNode& ch = le->nodes.data[ci];
            const uint32_t r0 = static_cast<uint32_t>(ch.cell_row);
            const uint32_t r1 = r0 + static_cast<uint32_t>(ch.cell_row_span);
            float cell_h = float(ch.cell_row_span - 1) * c.cross_gap;
            for (uint32_t r = r0; r < r1 && r < max_row_end; ++r) cell_h += row_h[r];
            ch.cell_y = r0 < max_row_end ? row_y[r0] : 0.0f;
            ch.cell_h = cell_h;
            if (stretch_y && !ch.is_text && (ch.cfg.height.kind == SizingKind::Grow || ch.cfg.align_self == AlignSelf::Stretch)) {
                const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
                ch.height = layout_clampf(layout_maxf(0.0f, cell_h - my), layout_sizing_min(ch.cfg.height), layout_sizing_max(ch.cfg.height));
            }
            max_w = layout_maxf(max_w, ch.cell_x + ch.cell_w);
        }
        return {max_w, y};
    }

    // Flex-wrap row metrics.
    le->scratch_children.clear();
    for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        le->scratch_children.push(ci);
    }
    const uint32_t n = le->scratch_children.count;
    float y = 0.0f;
    float max_w = 0.0f;
    for (uint32_t start = 0; start < n;) {
        uint32_t end = start + 1u;
        const int32_t r_id = le->nodes.data[le->scratch_children.data[start]].cell_row;
        while (end < n && le->nodes.data[le->scratch_children.data[end]].cell_row == r_id) ++end;
        float row_h = 0.0f, row_w = 0.0f;
        bool row_any_bl = false;
        float row_max_asc = 0.0f, row_max_desc = 0.0f;
        const uint32_t live = end - start;
        for (uint32_t i = start; i < end; ++i) {
            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
            row_h = layout_maxf(row_h, ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom);
            row_w += ch.width + ch.cfg.margin.left + ch.cfg.margin.right + (i > start ? c.child_gap : 0.0f);
            if (layout_child_is_baseline(p, ch)) {
                row_any_bl = true;
                const float eff_b = layout_effective_baseline(ch);
                row_max_asc = layout_maxf(row_max_asc, ch.cfg.margin.top + eff_b);
                row_max_desc = layout_maxf(row_max_desc, ch.cfg.margin.bottom + layout_maxf(0.0f, ch.height - eff_b));
            }
        }
        if (row_any_bl) {
            row_h = layout_maxf(row_h, row_max_asc + row_max_desc);
        }
        const float avail_w = layout_maxf(0.0f, p.width - c.padding.left - c.padding.right);
        const float extra = layout_maxf(0.0f, avail_w - row_w);
        float x = 0.0f;
        float gap = c.child_gap;
        if (c.justify != Justify::Start) {
            if (c.justify == Justify::Center) x = extra * 0.5f;
            else if (c.justify == Justify::End) x = extra;
            else if (c.justify == Justify::SpaceBetween && live > 1u) gap += extra / float(live - 1u);
            else if (c.justify == Justify::SpaceAround && live > 0u) { const float s = extra / float(live); x = s * 0.5f; gap += s; }
            else if (c.justify == Justify::SpaceEvenly && live > 0u) { const float s = extra / float(live + 1u); x = s; gap += s; }
        } else {
            x = c.align_x == AlignX::Left ? 0.0f : (c.align_x == AlignX::Center ? extra * 0.5f : extra);
        }
        const float row_span = layout_maxf(avail_w, row_w);
        for (uint32_t i = start; i < end; ++i) {
            LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
            if (stretch_y && !ch.is_text && (ch.cfg.height.kind == SizingKind::Grow || ch.cfg.align_self == AlignSelf::Stretch)) {
                const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
                ch.height = layout_clampf(layout_maxf(0.0f, row_h - my), layout_sizing_min(ch.cfg.height), layout_sizing_max(ch.cfg.height));
            }
            const float outer_w = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
            ch.cell_x = c.rtl ? (row_span - x - outer_w) : x;
            ch.cell_w = outer_w;
            ch.cell_y = y;
            ch.cell_h = row_h;
            x += outer_w + gap;
        }
        max_w = layout_maxf(max_w, row_w);
        y += row_h + (end < n ? c.cross_gap : 0.0f);
        start = end;
    }
    return {max_w, y};
}

inline void layout_size_abs_children(LayoutEngine* le, LayoutNode& p, bool x_axis) noexcept {
    for (uint32_t ci = p.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
        LayoutNode& ch = le->nodes.data[ci];
        const LayoutNodeConfig& cc = ch.cfg;
        if (x_axis) {
            const bool has_l = (cc.insets.mask & InsetFlag_Left) != 0u;
            const bool has_r = (cc.insets.mask & InsetFlag_Right) != 0u;
            const float mx = cc.margin.left + cc.margin.right;
            if (has_l && has_r && cc.width.kind != SizingKind::Fixed) {
                const float sw = layout_maxf(0.0f, p.width - cc.insets.left - cc.insets.right - mx);
                ch.width = layout_clampf(sw, layout_sizing_min(cc.width), layout_sizing_max(cc.width));
            } else if (cc.width.kind == SizingKind::Percent) {
                const float pw = layout_maxf(0.0f, p.width - mx) * cc.width.value;
                ch.width = layout_clampf(pw, layout_sizing_min(cc.width), layout_sizing_max(cc.width));
            } else if (cc.width.kind == SizingKind::Grow) {
                const float avail_w = layout_maxf(0.0f, p.width - (has_l ? cc.insets.left : 0.0f) - (has_r ? cc.insets.right : 0.0f) - mx);
                ch.width = layout_clampf(avail_w, layout_sizing_min(cc.width), layout_sizing_max(cc.width));
            }
            layout_update_aspect_box(ch);
        } else {
            const bool has_t = (cc.insets.mask & InsetFlag_Top) != 0u;
            const bool has_b = (cc.insets.mask & InsetFlag_Bottom) != 0u;
            const float my = cc.margin.top + cc.margin.bottom;
            if (has_t && has_b && cc.height.kind != SizingKind::Fixed) {
                const float sh = layout_maxf(0.0f, p.height - cc.insets.top - cc.insets.bottom - my);
                ch.height = layout_clampf(sh, layout_sizing_min(cc.height), layout_sizing_max(cc.height));
            } else if (cc.height.kind == SizingKind::Percent) {
                const float ph = layout_maxf(0.0f, p.height - my) * cc.height.value;
                ch.height = layout_clampf(ph, layout_sizing_min(cc.height), layout_sizing_max(cc.height));
            } else if (cc.height.kind == SizingKind::Grow) {
                const float avail_h = layout_maxf(0.0f, p.height - (has_t ? cc.insets.top : 0.0f) - (has_b ? cc.insets.bottom : 0.0f) - my);
                ch.height = layout_clampf(avail_h, layout_sizing_min(cc.height), layout_sizing_max(cc.height));
            }
        }
        le->bfs_queue.push(ci);
    }
}

inline void layout_size_axis_tree(LayoutEngine* le, uint32_t root_idx, bool x_axis) noexcept {
    le->bfs_queue.clear();
    le->bfs_queue.push(root_idx);
    uint32_t head = 0;
    while (head < le->bfs_queue.count) {
        const uint32_t p_idx = le->bfs_queue.data[head++];
        LayoutNode& p = le->nodes.data[p_idx];
        const LayoutNodeConfig& pc = p.cfg;
        if (p.is_text || (p.child_count == 0u && p.abs_child_count == 0u)) continue;

        if (p.child_count == 0u) {
            layout_size_abs_children(le, p, x_axis);
            continue;
        }

        const float parent_size = x_axis ? p.width : p.height;
        const float parent_pad = x_axis ? (pc.padding.left + pc.padding.right) : (pc.padding.top + pc.padding.bottom);
        const bool along_axis = (x_axis && pc.axis == Axis::Row) || (!x_axis && pc.axis == Axis::Col);
        const bool parent_scrolls = x_axis ? pc.scroll_x : pc.scroll_y;
        const float child_gaps = float(p.child_count > 1u ? p.child_count - 1u : 0u) * pc.child_gap;

        if (layout_is_rows(p)) {
            if (x_axis) {
                layout_size_rows_x(le, p);
            } else {
                const float inner_h = layout_maxf(0.0f, parent_size - parent_pad);
                for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    LayoutNode& ch = le->nodes.data[ci];
                    if (!ch.is_text && ch.cfg.height.kind == SizingKind::Percent) {
                        ch.height = layout_maxf(ch.min_h, inner_h * ch.cfg.height.value);
                        layout_update_aspect_box(ch);
                    }
                }
                (void)layout_row_metrics(le, p, true);
            }
            for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                le->bfs_queue.push(ci);
            }
            layout_size_abs_children(le, p, x_axis);
            continue;
        }

        // 1. Resolve Percent children and accumulate inner content size.
        float inner_content = 0.0f;
        float fixed_siblings_sum = 0.0f;
        if (along_axis && pc.percent_after_fixed) {
            for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                const LayoutNode& sib = le->nodes.data[ci];
                const Sizing& ss = x_axis ? sib.cfg.width : sib.cfg.height;
                if (!sib.is_text && ss.kind == SizingKind::Fixed) {
                    fixed_siblings_sum += x_axis ? sib.width : sib.height;
                }
            }
        }

        le->scratch_children.clear();
        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            LayoutNode& ch = le->nodes.data[ci];
            const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
            const float margin_ax = x_axis ? (ch.cfg.margin.left + ch.cfg.margin.right) : (ch.cfg.margin.top + ch.cfg.margin.bottom);
            float& ch_dim = x_axis ? ch.width : ch.height;

            if (!ch.is_text && cs.kind == SizingKind::Percent) {
                float pct_space = parent_size - parent_pad - (along_axis ? child_gaps : 0.0f);
                if (along_axis && pc.percent_after_fixed) pct_space -= fixed_siblings_sum;
                pct_space = layout_maxf(0.0f, pct_space);
                ch_dim = pct_space * cs.value;
                if (along_axis && pc.percent_after_fixed) {
                    float lo = layout_minf(pc.percent_min_first, pct_space);
                    float hi = layout_maxf(0.0f, pct_space - pc.percent_min_second);
                    if (lo > hi) lo = hi = (lo + hi) * 0.5f;
                    ch_dim = layout_clampf(ch_dim, lo, hi);
                }
                layout_update_aspect_box(ch);
            }

            if (along_axis) inner_content += ch_dim + margin_ax;
            else inner_content = layout_maxf(inner_content, ch_dim + margin_ax);

            const bool resizable = !ch.is_text
                ? (cs.kind != SizingKind::Percent && cs.kind != SizingKind::Fixed)
                : (x_axis && (ch.text_cfg.wrap || ch.text_cfg.ellipsis || ch.text_cfg.max_lines > 0u));
            if (resizable) le->scratch_children.push(ci);
        }

        if (along_axis) {
            inner_content += child_gaps;
            float size_to_distribute = parent_size - parent_pad - inner_content;
            if (size_to_distribute < -kLayoutEpsilon) {
                // Compress children when overflowing (a scrolling axis preserves natural child size unless opt-in shrink).
                if (parent_scrolls) {
                    uint32_t kept = 0;
                    for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                        const uint32_t ci = le->scratch_children.data[i];
                        const LayoutNode& ch = le->nodes.data[ci];
                        const bool opt_in = x_axis
                            ? ((ch.is_text && ch.text_cfg.ellipsis) || ch.cfg.shrink_width)
                            : ch.cfg.shrink_height;
                        if (opt_in) le->scratch_children.data[kept++] = ci;
                    }
                    le->scratch_children.count = kept;
                }
                // Filter out flex_shrink <= 0 non-text items.
                bool weighted_shrink = false;
                uint32_t kept_s = 0;
                for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                    const uint32_t ci = le->scratch_children.data[i];
                    const LayoutNode& ch = le->nodes.data[ci];
                    if (!ch.is_text && ch.cfg.flex_shrink <= 0.0f) continue;
                    if (!ch.is_text && std::fabs(ch.cfg.flex_shrink - 1.0f) > 1e-4f) weighted_shrink = true;
                    le->scratch_children.data[kept_s++] = ci;
                }
                le->scratch_children.count = kept_s;

                if (weighted_shrink) {
                    for (uint32_t pass = 0; pass <= le->scratch_children.count && size_to_distribute < -kLayoutEpsilon; ++pass) {
                        float total_w = 0.0f;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const float cur = x_axis ? ch.width : ch.height;
                            const float lo = x_axis ? ch.min_w : ch.min_h;
                            if (cur > lo + kLayoutEpsilon) total_w += ch.is_text ? 1.0f : ch.cfg.flex_shrink;
                        }
                        if (total_w <= 0.0f) break;
                        const float rem = -size_to_distribute;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            float& cur = x_axis ? ch.width : ch.height;
                            const float lo = x_axis ? ch.min_w : ch.min_h;
                            if (cur <= lo + kLayoutEpsilon) continue;
                            const float wt = ch.is_text ? 1.0f : ch.cfg.flex_shrink;
                            const float delta = layout_minf(cur - lo, rem * wt / total_w);
                            cur -= delta;
                            size_to_distribute += delta;
                        }
                    }
                } else {
                    while (size_to_distribute < -kLayoutEpsilon && le->scratch_children.count > 0u) {
                        float largest = 0.0f;
                        float second = 0.0f;
                        float width_to_add = size_to_distribute;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const float cur = x_axis ? ch.width : ch.height;
                            if (std::fabs(cur - largest) < kLayoutEpsilon) continue;
                            if (cur > largest) { second = largest; largest = cur; }
                            else if (cur > second) { second = cur; }
                        }
                        if (second > 0.0f) width_to_add = second - largest;
                        uint32_t match_cnt = 0;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const float cur = x_axis ? ch.width : ch.height;
                            if (std::fabs(cur - largest) < kLayoutEpsilon) ++match_cnt;
                        }
                        if (match_cnt == 0u) break;
                        const float per = layout_maxf(width_to_add, size_to_distribute / float(match_cnt));
                        uint32_t next_cnt = 0;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const uint32_t ci = le->scratch_children.data[i];
                            LayoutNode& ch = le->nodes.data[ci];
                            float& cur = x_axis ? ch.width : ch.height;
                            const float lo = x_axis ? ch.min_w : ch.min_h;
                            bool keep = true;
                            if (std::fabs(cur - largest) < kLayoutEpsilon) {
                                const float prev = cur;
                                cur += per;
                                if (cur <= lo + kLayoutEpsilon) { cur = lo; keep = false; }
                                size_to_distribute -= (cur - prev);
                            }
                            if (keep) le->scratch_children.data[next_cnt++] = ci;
                        }
                        if (next_cnt == le->scratch_children.count && std::fabs(per) < 1e-5f) break;
                        le->scratch_children.count = next_cnt;
                    }
                }
            } else if (size_to_distribute > kLayoutEpsilon) {
                uint32_t grow_cnt = 0;
                bool has_explicit_weights = false;
                for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                    const uint32_t ci = le->scratch_children.data[i];
                    const LayoutNode& ch = le->nodes.data[ci];
                    const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
                    if (!ch.is_text && (cs.kind == SizingKind::Grow || ch.cfg.flex_grow > 0.0f)) {
                        le->scratch_children.data[grow_cnt++] = ci;
                        if (ch.cfg.flex_grow > 0.0f) has_explicit_weights = true;
                    }
                }
                le->scratch_children.count = grow_cnt;

                if (has_explicit_weights) {
                    const auto grow_max = [](const Sizing& cs, float fg) noexcept -> float {
                        if (cs.kind == SizingKind::Fixed && fg > 0.0f) {
                            return cs.max > 0.0f ? cs.max : kLayoutMaxFloat;
                        }
                        return layout_sizing_max(cs);
                    };
                    for (uint32_t pass = 0; pass <= grow_cnt && size_to_distribute > kLayoutEpsilon; ++pass) {
                        float total_w = 0.0f;
                        for (uint32_t i = 0; i < grow_cnt; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
                            const float cur = x_axis ? ch.width : ch.height;
                            if (cur < grow_max(cs, ch.cfg.flex_grow) - kLayoutEpsilon) {
                                total_w += ch.cfg.flex_grow > 0.0f ? ch.cfg.flex_grow : 1.0f;
                            }
                        }
                        if (total_w <= 0.0f) break;
                        const float rem = size_to_distribute;
                        for (uint32_t i = 0; i < grow_cnt; ++i) {
                            LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
                            float& cur = x_axis ? ch.width : ch.height;
                            const float hi = grow_max(cs, ch.cfg.flex_grow);
                            if (cur >= hi - kLayoutEpsilon) continue;
                            const float wt = ch.cfg.flex_grow > 0.0f ? ch.cfg.flex_grow : 1.0f;
                            const float delta = layout_minf(hi - cur, rem * wt / total_w);
                            cur += delta;
                            size_to_distribute -= delta;
                        }
                    }
                } else {
                    while (size_to_distribute > kLayoutEpsilon && le->scratch_children.count > 0u) {
                        float smallest = kLayoutMaxFloat;
                        float second = kLayoutMaxFloat;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const float cur = x_axis ? ch.width : ch.height;
                            if (std::fabs(cur - smallest) < kLayoutEpsilon) continue;
                            if (cur < smallest) { second = smallest; smallest = cur; }
                            else if (cur < second) { second = cur; }
                        }
                        uint32_t match_cnt = 0;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const LayoutNode& ch = le->nodes.data[le->scratch_children.data[i]];
                            const float cur = x_axis ? ch.width : ch.height;
                            if (std::fabs(cur - smallest) < kLayoutEpsilon) ++match_cnt;
                        }
                        if (match_cnt == 0u) break;
                        const float cap_add = second < kLayoutMaxFloat * 0.5f ? (second - smallest) : size_to_distribute;
                        const float per = layout_minf(cap_add, size_to_distribute / float(match_cnt));
                        uint32_t next_cnt = 0;
                        for (uint32_t i = 0; i < le->scratch_children.count; ++i) {
                            const uint32_t ci = le->scratch_children.data[i];
                            LayoutNode& ch = le->nodes.data[ci];
                            const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
                            float& cur = x_axis ? ch.width : ch.height;
                            const float hi = layout_sizing_max(cs);
                            bool keep = true;
                            if (std::fabs(cur - smallest) < kLayoutEpsilon) {
                                const float prev = cur;
                                cur += per;
                                if (cur >= hi - kLayoutEpsilon) { cur = hi; keep = false; }
                                size_to_distribute -= (cur - prev);
                            }
                            if (keep) le->scratch_children.data[next_cnt++] = ci;
                        }
                        if (next_cnt == le->scratch_children.count && per < 1e-5f) break;
                        le->scratch_children.count = next_cnt;
                    }
                }
            }
        } else {
            // Cross-axis sizing.
            for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                LayoutNode& ch = le->nodes.data[ci];
                const Sizing& cs = x_axis ? ch.cfg.width : ch.cfg.height;
                if (!ch.is_text && (cs.kind == SizingKind::Fixed || cs.kind == SizingKind::Percent)) continue;
                const bool opt_in_shrink = x_axis
                    ? ((ch.is_text && ch.text_cfg.ellipsis) || ch.cfg.shrink_width)
                    : ch.cfg.shrink_height;
                const float margin_ax = x_axis ? (ch.cfg.margin.left + ch.cfg.margin.right) : (ch.cfg.margin.top + ch.cfg.margin.bottom);
                float max_sz = layout_maxf(0.0f, parent_size - parent_pad - margin_ax);
                if (parent_scrolls && !opt_in_shrink) {
                    max_sz = layout_maxf(max_sz, inner_content - margin_ax);
                }
                float& cur = x_axis ? ch.width : ch.height;
                const float lo = x_axis ? ch.min_w : ch.min_h;
                if (!ch.is_text && (cs.kind == SizingKind::Grow || ch.cfg.align_self == AlignSelf::Stretch)) {
                    cur = layout_clampf(max_sz, layout_sizing_min(cs), layout_sizing_max(cs));
                } else if (cur > max_sz && (ch.is_text || ch.cfg.flex_shrink > 0.0f)) {
                    const bool can_compress = !ch.is_text || (x_axis && (ch.text_cfg.wrap || ch.text_cfg.ellipsis || ch.text_cfg.max_lines > 0u));
                    if (can_compress) cur = layout_maxf(lo, max_sz);
                }
            }
        }

        for (uint32_t ci = p.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            le->bfs_queue.push(ci);
        }
        layout_size_abs_children(le, p, x_axis);
    }
}

// ============================================================================
// Pass 3: Text Wrapping
// ============================================================================

inline void layout_wrap_all_text(LayoutEngine* le) noexcept {
    const float default_space_fallback = 4.0f;
    for (uint32_t ti = 0; ti < le->text_nodes.count; ++ti) {
        LayoutNode& n = le->nodes.data[le->text_nodes.data[ti]];
        const LayoutTextConfig& tc = n.text_cfg;
        n.wrapped_start = le->wrapped_lines.count;
        n.wrapped_count = 0;
        const float line_h = tc.line_height > 0.0f ? tc.line_height : n.text_preferred.y;
        const bool single_line = !tc.wrap;
        const uint32_t line_limit = single_line ? 1u : tc.max_lines;

        if (single_line) {
            uint32_t len = 0;
            while (len < n.text.length && n.text.chars[len] != '\n') ++len;
            const float mw = n.text_preferred.x;
            const bool trunc = tc.ellipsis && (mw > n.width + kLayoutEpsilon || len < n.text.length);
            le->wrapped_lines.push(LayoutWrappedLine{
                .line = {n.text.chars, len, n.text.is_static},
                .width = layout_minf(mw, n.width),
                .height = line_h,
                .max_width = n.width,
                .truncated = trunc,
            });
            n.wrapped_count = 1u;
            n.height = line_h;
            continue;
        }

        if (n.text_word_count == 0u || (!n.text_contains_newlines && n.text_preferred.x <= n.width + kLayoutEpsilon)) {
            le->wrapped_lines.push(LayoutWrappedLine{
                .line = n.text,
                .width = n.width,
                .height = line_h,
                .max_width = n.width,
                .truncated = false,
            });
            n.wrapped_count = 1u;
            n.height = line_h;
            continue;
        }

        const float space_w = le->measure_text_fn
            ? le->measure_text_fn(Str{" ", 1u, true}, tc, le->measure_text_user).x
            : default_space_fallback;

        float line_w = 0.0f;
        uint32_t line_start = 0;
        uint32_t line_len = 0;
        const LayoutMeasuredWord* words = n.text_uses_frame_words ? le->frame_words.data : le->cached_words.data;
        const uint32_t w_end = n.text_word_start + n.text_word_count;

        for (uint32_t wi = n.text_word_start; wi < w_end;) {
            if (line_limit > 0u && n.wrapped_count >= line_limit) {
                LayoutWrappedLine& last = le->wrapped_lines.data[n.wrapped_start + line_limit - 1u];
                const LayoutMeasuredWord& rem = words[wi];
                const bool has_more = rem.length > 0u || (wi + 1u) < w_end;
                if (tc.ellipsis && has_more) last.truncated = true;
                line_len = 0;
                break;
            }
            const LayoutMeasuredWord& w = words[wi];
            if (line_len == 0u && w.length > 0u && line_w + w.width > n.width) {
                le->wrapped_lines.push(LayoutWrappedLine{
                    .line = {n.text.chars + w.start, w.length, false},
                    .width = w.width,
                    .height = line_h,
                    .max_width = n.width,
                    .truncated = false,
                });
                ++n.wrapped_count;
                line_start = w.start + w.length;
                line_w = 0.0f;
                ++wi;
            } else if (w.length == 0u || line_w + w.width > n.width) {
                const bool trailing_space = (line_len > 0u) && (n.text.chars[line_start + line_len - 1u] == ' ');
                float tsw = space_w;
                if (trailing_space && tc.is_rich && le->measure_text_fn) {
                    tsw = le->measure_text_fn(Str{n.text.chars + line_start + line_len - 1u, 1u, false}, tc, le->measure_text_user).x;
                }
                le->wrapped_lines.push(LayoutWrappedLine{
                    .line = {n.text.chars + line_start, line_len - (trailing_space ? 1u : 0u), false},
                    .width = layout_maxf(0.0f, line_w - (trailing_space ? tsw : 0.0f)),
                    .height = line_h,
                    .max_width = n.width,
                    .truncated = false,
                });
                ++n.wrapped_count;
                if (line_len == 0u || w.length == 0u) {
                    line_start = w.start + (w.length == 0u ? 1u : w.length);
                    ++wi;
                } else {
                    line_start = w.start;
                }
                line_len = 0;
                line_w = 0.0f;
            } else {
                if (line_len == 0u) line_start = w.start;
                line_w += w.width + tc.letter_spacing;
                line_len += w.length;
                ++wi;
            }
        }

        if (line_len > 0u) {
            le->wrapped_lines.push(LayoutWrappedLine{
                .line = {n.text.chars + line_start, line_len, false},
                .width = layout_maxf(0.0f, line_w - tc.letter_spacing),
                .height = line_h,
                .max_width = n.width,
                .truncated = false,
            });
            ++n.wrapped_count;
        }
        if (line_limit > 0u && n.wrapped_count > line_limit) {
            le->wrapped_lines.count -= (n.wrapped_count - line_limit);
            n.wrapped_count = line_limit;
            if (tc.ellipsis) le->wrapped_lines.data[n.wrapped_start + line_limit - 1u].truncated = true;
        }
        for (uint32_t li = 0; li < n.wrapped_count; ++li) {
            LayoutWrappedLine& wl = le->wrapped_lines.data[n.wrapped_start + li];
            wl.max_width = n.width;
            if (tc.ellipsis && wl.width > wl.max_width + kLayoutEpsilon) wl.truncated = true;
            if (wl.truncated) wl.width = wl.max_width;
        }
        n.height = line_h * float(n.wrapped_count > 0u ? n.wrapped_count : 1u);
        n.min_h = n.height;
    }
}

// ============================================================================
// Pass 4: Bottom-Up Y Height Propagation After Text Wrapping
// ============================================================================

inline void layout_propagate_y_up(LayoutEngine* le) noexcept {
    // Nodes are appended after their parents, including absolute and floating nodes.
    for (uint32_t i = le->nodes.count; i > 0u; --i) {
        LayoutNode& n = le->nodes.data[i - 1u];
        const LayoutNodeConfig& c = n.cfg;
        if (n.is_text || c.height.kind == SizingKind::Fixed || c.height.kind == SizingKind::Percent) {
            layout_update_node_baseline(le, n);
            continue;
        }
        const float pad_y = c.padding.top + c.padding.bottom;
        const float lo = layout_sizing_min(c.height);
        const float hi = layout_sizing_max(c.height);

        if (layout_is_rows(n)) {
            const Vec2 content = layout_row_metrics(le, n, false);
            n.height = layout_clampf(content.y + pad_y, lo, hi);
            if (!c.clip_y && !c.shrink_height) n.min_h = n.height;
        } else if (c.axis == Axis::Row) {
            float max_h = pad_y;
            float max_mh = pad_y;
            bool any_bl = false;
            float max_asc = 0.0f;
            float max_desc = 0.0f;
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                const LayoutNode& ch = le->nodes.data[ci];
                const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
                max_h = layout_maxf(max_h, ch.height + my + pad_y);
                max_mh = layout_maxf(max_mh, ch.min_h + my + pad_y);
                if (layout_child_is_baseline(n, ch)) {
                    any_bl = true;
                    const float eff_b = layout_effective_baseline(ch);
                    max_asc = layout_maxf(max_asc, ch.cfg.margin.top + eff_b);
                    max_desc = layout_maxf(max_desc, ch.cfg.margin.bottom + layout_maxf(0.0f, ch.height - eff_b));
                }
            }
            if (any_bl) {
                const float bl_h = pad_y + max_asc + max_desc;
                max_h = layout_maxf(max_h, bl_h);
                max_mh = layout_maxf(max_mh, bl_h);
            }
            n.height = layout_clampf(max_h, lo, hi);
            if (!c.clip_y && !c.shrink_height) n.min_h = layout_clampf(max_mh, lo, hi);
        } else {
            float sum_h = pad_y;
            float sum_mh = pad_y;
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                const LayoutNode& ch = le->nodes.data[ci];
                const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
                sum_h += ch.height + my;
                sum_mh += ch.min_h + my;
            }
            const float gaps = float(n.child_count > 1u ? n.child_count - 1u : 0u) * c.child_gap;
            sum_h += gaps;
            sum_mh += gaps;
            n.height = layout_clampf(sum_h, lo, hi);
            if (!c.clip_y && !c.shrink_height) n.min_h = layout_clampf(sum_mh, lo, hi);
        }
        if (c.aspect_ratio > 0.0f) {
            n.height = n.width / c.aspect_ratio;
        }
        layout_update_node_baseline(le, n);
    }
}

inline void layout_refresh_baselines_up(LayoutEngine* le) noexcept {
    for (uint32_t i = le->nodes.count; i > 0u; --i) {
        layout_update_node_baseline(le, le->nodes.data[i - 1u]);
    }
}

// ============================================================================
// Pass 6: 2-Phase Positioning (Zero 1-Frame Lag + Flip-On-Overflow)
// ============================================================================

inline Vec2 layout_anchor_point(Rect r, Anchor a) noexcept {
    float x = r.x;
    float y = r.y;
    switch (a) {
        case Anchor::TopLeft:      x = r.x;              y = r.y; break;
        case Anchor::TopCenter:    x = r.x + r.w * 0.5f; y = r.y; break;
        case Anchor::TopRight:     x = r.x + r.w;        y = r.y; break;
        case Anchor::CenterLeft:   x = r.x;              y = r.y + r.h * 0.5f; break;
        case Anchor::Center:       x = r.x + r.w * 0.5f; y = r.y + r.h * 0.5f; break;
        case Anchor::CenterRight:  x = r.x + r.w;        y = r.y + r.h * 0.5f; break;
        case Anchor::BottomLeft:   x = r.x;              y = r.y + r.h; break;
        case Anchor::BottomCenter: x = r.x + r.w * 0.5f; y = r.y + r.h; break;
        case Anchor::BottomRight:  x = r.x + r.w;        y = r.y + r.h; break;
    }
    return {x, y};
}

inline Anchor layout_flip_anchor_y(Anchor a) noexcept {
    switch (a) {
        case Anchor::TopLeft:      return Anchor::BottomLeft;
        case Anchor::TopCenter:    return Anchor::BottomCenter;
        case Anchor::TopRight:     return Anchor::BottomRight;
        case Anchor::BottomLeft:   return Anchor::TopLeft;
        case Anchor::BottomCenter: return Anchor::TopCenter;
        case Anchor::BottomRight:  return Anchor::TopRight;
        default: return a;
    }
}

inline Anchor layout_flip_anchor_x(Anchor a) noexcept {
    switch (a) {
        case Anchor::TopLeft:     return Anchor::TopRight;
        case Anchor::CenterLeft:  return Anchor::CenterRight;
        case Anchor::BottomLeft:  return Anchor::BottomRight;
        case Anchor::TopRight:    return Anchor::TopLeft;
        case Anchor::CenterRight: return Anchor::CenterLeft;
        case Anchor::BottomRight: return Anchor::BottomLeft;
        default: return a;
    }
}

inline void layout_position_subtree(LayoutEngine* le, uint32_t root_idx, Vec2 root_pos) noexcept {
    le->nodes.data[root_idx].bounds = {root_pos.x, root_pos.y, le->nodes.data[root_idx].width, le->nodes.data[root_idx].height};
    le->nodes.data[root_idx].positioned = true;
    le->bfs_queue.clear();
    le->bfs_queue.push(root_idx);
    uint32_t head = 0;

    while (head < le->bfs_queue.count) {
        const uint32_t idx = le->bfs_queue.data[head++];
        LayoutNode& n = le->nodes.data[idx];
        const LayoutNodeConfig& c = n.cfg;
        const bool has_scroll = c.clip_x || c.clip_y;

        if (c.position_mode == PositionMode::Sticky && n.parent_idx != kLayoutInvalidNode && c.insets.mask != 0u) {
            uint32_t sc_idx = n.parent_idx;
            while (sc_idx != kLayoutInvalidNode) {
                const LayoutNode& anc = le->nodes.data[sc_idx];
                if (anc.cfg.scroll_x || anc.cfg.scroll_y) break;
                if (anc.is_floating) { sc_idx = kLayoutInvalidNode; break; }
                sc_idx = anc.parent_idx;
            }
            if (sc_idx != kLayoutInvalidNode) {
                const LayoutNode& sc = le->nodes.data[sc_idx];
                const LayoutNode& par = le->nodes.data[n.parent_idx];
                float c_min_x = par.bounds.x + par.cfg.padding.left;
                float c_max_x = par.bounds.x + par.bounds.w - par.cfg.padding.right - n.bounds.w;
                float c_min_y = par.bounds.y + par.cfg.padding.top;
                float c_max_y = par.bounds.y + par.bounds.h - par.cfg.padding.bottom - n.bounds.h;
                if (n.parent_idx == sc_idx) {
                    const float cw = layout_maxf(par.bounds.w, par.content_size.x);
                    const float ch = layout_maxf(par.bounds.h, par.content_size.y);
                    c_min_x = par.bounds.x + par.cfg.child_offset.x + par.cfg.padding.left;
                    c_max_x = par.bounds.x + par.cfg.child_offset.x + cw - par.cfg.padding.right - n.bounds.w;
                    c_min_y = par.bounds.y + par.cfg.child_offset.y + par.cfg.padding.top;
                    c_max_y = par.bounds.y + par.cfg.child_offset.y + ch - par.cfg.padding.bottom - n.bounds.h;
                }
                if (c_max_x < c_min_x) c_max_x = c_min_x;
                if (c_max_y < c_min_y) c_max_y = c_min_y;
                if (sc.cfg.scroll_y) {
                    if ((c.insets.mask & InsetFlag_Top) != 0u) {
                        const float stick_y = sc.bounds.y + c.insets.top;
                        if (n.bounds.y < stick_y) n.bounds.y = layout_minf(stick_y, c_max_y);
                    }
                    if ((c.insets.mask & InsetFlag_Bottom) != 0u) {
                        const float stick_y = sc.bounds.y + sc.bounds.h - n.bounds.h - c.insets.bottom;
                        if (n.bounds.y > stick_y) n.bounds.y = layout_maxf(stick_y, c_min_y);
                    }
                }
                if (sc.cfg.scroll_x) {
                    if ((c.insets.mask & InsetFlag_Left) != 0u) {
                        const float stick_x = sc.bounds.x + c.insets.left;
                        if (n.bounds.x < stick_x) n.bounds.x = layout_minf(stick_x, c_max_x);
                    }
                    if ((c.insets.mask & InsetFlag_Right) != 0u) {
                        const float stick_x = sc.bounds.x + sc.bounds.w - n.bounds.w - c.insets.right;
                        if (n.bounds.x > stick_x) n.bounds.x = layout_maxf(stick_x, c_min_x);
                    }
                }
            }
        }

        if (!n.is_text && n.child_count > 0u) {
            if (layout_is_rows(n)) {
                const Vec2 content = layout_row_metrics(le, n, false);
                n.content_size = {content.x + c.padding.left + c.padding.right, content.y + c.padding.top + c.padding.bottom};
                uint32_t max_row_idx = 0u;
                bool any_row_bl = false;
                for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    const LayoutNode& ch = le->nodes.data[ci];
                    if (ch.cell_row >= 0 && static_cast<uint32_t>(ch.cell_row) >= max_row_idx) {
                        max_row_idx = static_cast<uint32_t>(ch.cell_row) + 1u;
                    }
                    if (layout_child_is_baseline(n, ch)) any_row_bl = true;
                }
                float* row_asc = nullptr;
                if (any_row_bl && max_row_idx > 0u) {
                    le->scratch_f.clear();
                    if (le->scratch_f.reserve(max_row_idx)) {
                        row_asc = le->scratch_f.data;
                        for (uint32_t r = 0u; r < max_row_idx; ++r) row_asc[r] = 0.0f;
                        for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                            const LayoutNode& ch = le->nodes.data[ci];
                            if (ch.cell_row >= 0 && layout_child_is_baseline(n, ch)) {
                                const uint32_t r = static_cast<uint32_t>(ch.cell_row);
                                const float asc = ch.cfg.margin.top + layout_effective_baseline(ch);
                                if (asc > row_asc[r]) row_asc[r] = asc;
                            }
                        }
                    }
                }
                for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    LayoutNode& ch = le->nodes.data[ci];
                    const float mx = ch.cfg.margin.left + ch.cfg.margin.right;
                    const float my = ch.cfg.margin.top + ch.cfg.margin.bottom;
                    const float dx = layout_maxf(0.0f, ch.cell_w - ch.width - mx);
                    const float dy = layout_maxf(0.0f, ch.cell_h - ch.height - my);
                    const float ax = c.align_x == AlignX::Left ? 0.0f : (c.align_x == AlignX::Center ? dx * 0.5f : dx);
                    float ch_y = 0.0f;
                    if (row_asc && ch.cell_row >= 0 && layout_child_is_baseline(n, ch)) {
                        const float eff_b = layout_effective_baseline(ch);
                        ch_y = n.bounds.y + c.padding.top + ch.cell_y + c.child_offset.y +
                               (row_asc[static_cast<uint32_t>(ch.cell_row)] - eff_b);
                    } else {
                        float ay = c.align_y == AlignY::Center ? dy * 0.5f : (c.align_y == AlignY::Bottom ? dy : 0.0f);
                        if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
                            if (ch.cfg.align_self == AlignSelf::Start || ch.cfg.align_self == AlignSelf::Stretch) ay = 0.0f;
                            else if (ch.cfg.align_self == AlignSelf::Center) ay = dy * 0.5f;
                            else if (ch.cfg.align_self == AlignSelf::End) ay = dy;
                        }
                        ch_y = n.bounds.y + c.padding.top + ch.cell_y + c.child_offset.y + ch.cfg.margin.top + ay;
                    }
                    ch.bounds = {
                        n.bounds.x + c.padding.left + ch.cell_x + c.child_offset.x + ch.cfg.margin.left + ax,
                        ch_y,
                        ch.width,
                        ch.height,
                    };
                    ch.positioned = true;
                    le->bfs_queue.push(ci);
                }
            } else {
                const bool is_row = (c.axis == Axis::Row);
                float content_w = 0.0f, content_h = 0.0f;
                float row_max_ascent = 0.0f;
                for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    const LayoutNode& ch = le->nodes.data[ci];
                    const float ow = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
                    const float oh = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
                    if (is_row) {
                        content_w += ow;
                        content_h = layout_maxf(content_h, oh);
                        if (layout_child_is_baseline(n, ch)) {
                            const float asc = ch.cfg.margin.top + layout_effective_baseline(ch);
                            if (asc > row_max_ascent) row_max_ascent = asc;
                        }
                    } else {
                        content_w = layout_maxf(content_w, ow);
                        content_h += oh;
                    }
                }
                const float total_gaps = float(n.child_count > 1u ? n.child_count - 1u : 0u) * c.child_gap;
                if (is_row) content_w += total_gaps;
                else content_h += total_gaps;
                n.content_size = {content_w + c.padding.left + c.padding.right, content_h + c.padding.top + c.padding.bottom};

                const float inner_w = layout_maxf(0.0f, n.width - c.padding.left - c.padding.right);
                const float inner_h = layout_maxf(0.0f, n.height - c.padding.top - c.padding.bottom);
                const float main_extra = layout_maxf(0.0f, (is_row ? inner_w : inner_h) - (is_row ? content_w : content_h));

                float main_offset = 0.0f;
                float step_gap = c.child_gap;
                if (c.justify != Justify::Start) {
                    if (c.justify == Justify::Center) main_offset = main_extra * 0.5f;
                    else if (c.justify == Justify::End) main_offset = main_extra;
                    else if (c.justify == Justify::SpaceBetween && n.child_count > 1u) step_gap += main_extra / float(n.child_count - 1u);
                    else if (c.justify == Justify::SpaceAround && n.child_count > 0u) {
                        const float s = main_extra / float(n.child_count);
                        main_offset = s * 0.5f;
                        step_gap += s;
                    } else if (c.justify == Justify::SpaceEvenly && n.child_count > 0u) {
                        const float s = main_extra / float(n.child_count + 1u);
                        main_offset = s;
                        step_gap += s;
                    }
                } else {
                    if (is_row) {
                        if (c.align_x == AlignX::Center) main_offset = main_extra * 0.5f;
                        else if (c.align_x == AlignX::Right) main_offset = main_extra;
                    } else {
                        if (c.align_y == AlignY::Center) main_offset = main_extra * 0.5f;
                        else if (c.align_y == AlignY::Bottom) main_offset = main_extra;
                    }
                }

                const float row_span = layout_maxf(inner_w, content_w);
                float cursor = main_offset;
                for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    LayoutNode& ch = le->nodes.data[ci];
                    const float ow = ch.width + ch.cfg.margin.left + ch.cfg.margin.right;
                    const float oh = ch.height + ch.cfg.margin.top + ch.cfg.margin.bottom;
                    if (is_row) {
                        float ch_y = 0.0f;
                        if (layout_child_is_baseline(n, ch)) {
                            const float eff_b = layout_effective_baseline(ch);
                            ch_y = n.bounds.y + c.padding.top + (row_max_ascent - eff_b) + c.child_offset.y;
                        } else {
                            const float cross_extra = layout_maxf(0.0f, inner_h - oh);
                            float cy = c.align_y == AlignY::Center ? cross_extra * 0.5f : (c.align_y == AlignY::Bottom ? cross_extra : 0.0f);
                            if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
                                if (ch.cfg.align_self == AlignSelf::Start || ch.cfg.align_self == AlignSelf::Stretch) cy = 0.0f;
                                else if (ch.cfg.align_self == AlignSelf::Center) cy = cross_extra * 0.5f;
                                else if (ch.cfg.align_self == AlignSelf::End) cy = cross_extra;
                            }
                            ch_y = n.bounds.y + c.padding.top + cy + c.child_offset.y + ch.cfg.margin.top;
                        }
                        const float cx = c.rtl ? (row_span - cursor - ow + ch.cfg.margin.right) : (cursor + ch.cfg.margin.left);
                        ch.bounds = {
                            n.bounds.x + c.padding.left + cx + c.child_offset.x,
                            ch_y,
                            ch.width,
                            ch.height,
                        };
                        cursor += ow + step_gap;
                    } else {
                        const float cross_extra = layout_maxf(0.0f, inner_w - ow);
                        float cx = c.align_x == AlignX::Left ? 0.0f : (c.align_x == AlignX::Center ? cross_extra * 0.5f : cross_extra);
                        if (!ch.is_text && ch.cfg.align_self != AlignSelf::Auto) {
                            if (ch.cfg.align_self == AlignSelf::Start || ch.cfg.align_self == AlignSelf::Stretch || ch.cfg.align_self == AlignSelf::Baseline) cx = 0.0f;
                            else if (ch.cfg.align_self == AlignSelf::Center) cx = cross_extra * 0.5f;
                            else if (ch.cfg.align_self == AlignSelf::End) cx = cross_extra;
                        }
                        ch.bounds = {
                            n.bounds.x + c.padding.left + cx + c.child_offset.x + ch.cfg.margin.left,
                            n.bounds.y + c.padding.top + cursor + c.child_offset.y + ch.cfg.margin.top,
                            ch.width,
                            ch.height,
                        };
                        cursor += oh + step_gap;
                    }
                    ch.positioned = true;
                    le->bfs_queue.push(ci);
                }
            }
        } else {
            n.content_size = {n.width, n.height};
        }

        // Position out-of-flow absolute children relative to parent border-box
        // (unshifted by scroll offset unless absolute_scrolls_with_parent is explicitly set).
        for (uint32_t ci = n.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
            LayoutNode& ch = le->nodes.data[ci];
            const LayoutNodeConfig& cc = ch.cfg;
            const bool has_l = (cc.insets.mask & InsetFlag_Left) != 0u;
            const bool has_r = (cc.insets.mask & InsetFlag_Right) != 0u;
            const bool has_t = (cc.insets.mask & InsetFlag_Top) != 0u;
            const bool has_b = (cc.insets.mask & InsetFlag_Bottom) != 0u;
            float ax = 0.0f;
            if (has_l) ax = n.bounds.x + cc.insets.left + cc.margin.left;
            else if (has_r) ax = n.bounds.x + n.bounds.w - ch.width - cc.insets.right - cc.margin.right;
            else ax = n.bounds.x + c.padding.left + cc.margin.left;

            float ay = 0.0f;
            if (has_t) ay = n.bounds.y + cc.insets.top + cc.margin.top;
            else if (has_b) ay = n.bounds.y + n.bounds.h - ch.height - cc.insets.bottom - cc.margin.bottom;
            else ay = n.bounds.y + c.padding.top + cc.margin.top;

            if (cc.absolute_scrolls_with_parent) {
                const float req_w = (ax - n.bounds.x) + ch.width + cc.margin.right + c.padding.right;
                const float req_h = (ay - n.bounds.y) + ch.height + cc.margin.bottom + c.padding.bottom;
                if (req_w > n.content_size.x) n.content_size.x = req_w;
                if (req_h > n.content_size.y) n.content_size.y = req_h;
                ax += c.child_offset.x;
                ay += c.child_offset.y;
            }
            ch.bounds = {ax, ay, ch.width, ch.height};
            ch.positioned = true;
            le->bfs_queue.push(ci);
        }

        if (auto* entry = layout_bounds_map_find_mut(le->cur_map, le->cur_map_cap, le->cur_map_epoch, n.id);
            entry && entry->node_idx == idx && !entry->is_replayed) {
            entry->bounds = n.bounds;
            entry->content_size = n.content_size;
            entry->has_scroll = has_scroll;
            entry->is_passive_container = layout_node_is_passive_container(n);
        }
        if (c.cached_subtree_hit) {
            const auto* meta = static_cast<const SubtreeMeta*>(c.user_data);
            if (meta->retained_bounds_slot != kLayoutInvalidNode) {
                le->cur_retained_bounds.data[meta->retained_bounds_slot].origin = {n.bounds.x, n.bounds.y};
            }
            for (const auto& saved : meta->replay_bounds) {
                if (auto* entry = layout_bounds_map_find_mut(le->cur_map, le->cur_map_cap, le->cur_map_epoch, saved.id);
                    entry && entry->node_idx == idx && entry->is_replayed) {
                    entry->bounds.x = saved.bounds.x + n.bounds.x;
                    entry->bounds.y = saved.bounds.y + n.bounds.y;
                }
            }
        }
    }
}

inline Rect layout_resolve_floating_target_rect(LayoutEngine* le, const LayoutRoot& r) noexcept {
    const LayoutNode& n = le->nodes.data[r.node_idx];
    if (n.cfg.attach_to == AttachTo::Root) {
        return {0.0f, 0.0f, le->viewport.x, le->viewport.y};
    }
    if (n.cfg.attach_to == AttachTo::Parent && r.parent_idx < le->nodes.count) {
        return le->nodes.data[r.parent_idx].bounds;
    }
    if (n.cfg.attach_to == AttachTo::Element && n.cfg.attach_element_id != 0u) {
        const LayoutBoundsHit current = layout_bounds_lookup(*le, n.cfg.attach_element_id, false);
        if (current.entry && current.node_idx() < le->nodes.count && le->nodes.data[current.node_idx()].positioned) {
            return current.entry->is_replayed ? current.bounds() : le->nodes.data[current.node_idx()].bounds;
        }
        const LayoutBoundsHit previous = layout_bounds_lookup(*le, n.cfg.attach_element_id, true);
        if (previous.entry) {
            return previous.bounds();
        }
    }
    return {0.0f, 0.0f, le->viewport.x, le->viewport.y};
}

inline Vec2 layout_resolve_floating_target_size(LayoutEngine* le, const LayoutRoot& r) noexcept {
    const LayoutNode& n = le->nodes.data[r.node_idx];
    if (n.cfg.attach_to == AttachTo::Root) return le->viewport;
    if (n.cfg.attach_to == AttachTo::Parent && r.parent_idx < le->nodes.count) {
        return {le->nodes.data[r.parent_idx].width, le->nodes.data[r.parent_idx].height};
    }
    if (n.cfg.attach_to == AttachTo::Element && n.cfg.attach_element_id != 0u) {
        const LayoutBoundsHit current = layout_bounds_lookup(*le, n.cfg.attach_element_id, false);
        if (current.entry && current.node_idx() < le->nodes.count) {
            if (current.entry->is_replayed) return {current.entry->bounds.w, current.entry->bounds.h};
            return {le->nodes.data[current.node_idx()].width, le->nodes.data[current.node_idx()].height};
        }
    }
    return le->viewport;
}

inline void layout_sort_roots(LayoutEngine* le) noexcept {
    const uint32_t n = le->roots.count;
    if (n < 2u) return;
    if (n == 2u) {
        auto* roots = le->roots.data;
        if (roots[0].z_index > roots[1].z_index) std::swap(roots[0], roots[1]);
        return;
    }
    if (!le->root_scratch.reserve(n)) return;
    LayoutRoot* src = le->roots.data;
    LayoutRoot* dst = le->root_scratch.data;
    bool swapped = false;
    for (uint32_t width = 1u; width < n; width *= 2u) {
        for (uint32_t left = 0u; left < n; left += 2u * width) {
            const uint32_t mid = std::min(left + width, n);
            const uint32_t right = std::min(left + 2u * width, n);
            uint32_t i = left, j = mid, k = left;
            while (i < mid && j < right) {
                if (src[i].z_index <= src[j].z_index) dst[k++] = src[i++];
                else dst[k++] = src[j++];
            }
            while (i < mid) dst[k++] = src[i++];
            while (j < right) dst[k++] = src[j++];
        }
        LayoutRoot* tmp = src;
        src = dst;
        dst = tmp;
        swapped = !swapped;
    }
    if (swapped) {
        std::memcpy(le->roots.data, le->root_scratch.data, size_t(n) * sizeof(LayoutRoot));
    }
}

// ============================================================================
// Pass 7: Command Emission with Per-Layer Clip Culling
// ============================================================================

inline Rect layout_rect_intersect(Rect a, Rect b) noexcept {
    const float x0 = layout_maxf(a.x, b.x);
    const float y0 = layout_maxf(a.y, b.y);
    const float x1 = layout_minf(a.x + a.w, b.x + b.w);
    const float y1 = layout_minf(a.y + a.h, b.y + b.h);
    return {x0, y0, x1 > x0 ? (x1 - x0) : 0.0f, y1 > y0 ? (y1 - y0) : 0.0f};
}

inline void layout_emit_subtree_cmds(
    LayoutEngine* le,
    uint32_t idx,
    int16_t z_index,
    Rect active_clip,
    bool clipped_parent) noexcept
{
    const LayoutNode& n = le->nodes.data[idx];
    const LayoutNodeConfig& c = n.cfg;

    // Cached subtree hit replays in one single command without walking descendants.
    if (c.cached_subtree_id != 0u && c.cached_subtree_hit) {
        auto* meta = static_cast<SubtreeMeta*>(c.user_data);
        meta->replay_clip = active_clip;
        meta->replay_clipped_parent = clipped_parent;
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::SubtreeReplay,
            .id = c.cached_subtree_id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
        return;
    }

    // Per-layer clip culling: skip leaf/clipped-subtree render commands completely outside active clip,
    // except named scroll/text-selection/cached-capture nodes whose metadata must still run.
    const bool cullable = le->culling_enabled && clipped_parent &&
        !c.clip_x && !c.clip_y && c.cached_subtree_id == 0u &&
        (n.is_text ? (n.text_cfg.user_data == nullptr) : (n.child_count == 0u && n.abs_child_count == 0u && !c.emit_custom && !c.emit_border));
    if (cullable && !layout_rects_overlap(n.bounds, active_clip)) {
        return;
    }

    if (c.cached_subtree_id != 0u) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::SubtreeBegin,
            .id = c.cached_subtree_id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
    }

    if (n.is_text) {
        for (uint32_t li = 0; li < n.wrapped_count; ++li) {
            const LayoutWrappedLine& wl = le->wrapped_lines.data[n.wrapped_start + li];
            const Rect line_box = layout_wrapped_line_bounds(n, wl, li);
            if (le->culling_enabled && clipped_parent && n.text_cfg.user_data == nullptr && !layout_rects_overlap(line_box, active_clip)) {
                continue;
            }
            le->cmds.push(LayoutCmd{
                .kind = LayoutCmdKind::Text,
                .id = layout_auto_id(n.id, li),
                .node_idx = idx,
                .z_index = z_index,
                .bounds = line_box,
                .user_data = n.text_cfg.user_data,
                .text = wl.line,
                .text_cfg = n.text_cfg,
                .text_max_width = wl.max_width,
                .text_truncated = wl.truncated,
            });
        }
        return;
    }

    if (c.emit_custom) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::Custom,
            .id = n.id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
            .custom_data = c.custom_data,
        });
    }
    if (c.emit_image) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::Image,
            .id = n.id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
            .custom_data = c.image_data,
        });
    }

    const bool has_scissor = c.clip_x || c.clip_y;
    Rect child_clip = active_clip;
    if (has_scissor) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::ScissorStart,
            .id = n.id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
        child_clip = layout_rect_intersect(active_clip, n.bounds);
    }

    if (n.abs_child_count == 0u) {
        if (n.sticky_child_count == 0u) {
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                layout_emit_subtree_cmds(le, ci, z_index, child_clip, clipped_parent || has_scissor);
            }
        } else {
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                if (le->nodes.data[ci].cfg.position_mode != PositionMode::Sticky) {
                    layout_emit_subtree_cmds(le, ci, z_index, child_clip, clipped_parent || has_scissor);
                }
            }
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                if (le->nodes.data[ci].cfg.position_mode == PositionMode::Sticky) {
                    layout_emit_subtree_cmds(le, ci, z_index, child_clip, clipped_parent || has_scissor);
                }
            }
        }
    } else {
        const auto emit_abs_one = [&](uint32_t ci) noexcept {
            const LayoutNode& ach = le->nodes.data[ci];
            const bool need_extra_clip = !has_scissor && ach.cfg.clip_to_parent;
            if (need_extra_clip) {
                le->cmds.push(LayoutCmd{
                    .kind = LayoutCmdKind::ScissorStart,
                    .id = n.id,
                    .node_idx = idx,
                    .z_index = z_index,
                    .bounds = n.bounds,
                    .user_data = c.user_data,
                });
                layout_emit_subtree_cmds(le, ci, z_index, layout_rect_intersect(child_clip, n.bounds), true);
                le->cmds.push(LayoutCmd{
                    .kind = LayoutCmdKind::ScissorEnd,
                    .id = n.id,
                    .node_idx = idx,
                    .z_index = z_index,
                    .bounds = n.bounds,
                    .user_data = c.user_data,
                });
            } else {
                layout_emit_subtree_cmds(le, ci, z_index, child_clip, clipped_parent || has_scissor);
            }
        };
        const auto emit_abs_bucket = [&](bool positive) noexcept {
            uint32_t bucket_nodes[kLayoutInlineZBucket];
            uint32_t cnt = 0u;
            bool overflow = false;
            for (uint32_t ci = n.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                const int16_t az = le->nodes.data[ci].cfg.z_index;
                if (positive ? (az <= 0) : (az >= 0)) continue;
                if (cnt < kLayoutInlineZBucket) bucket_nodes[cnt++] = ci;
                else { overflow = true; break; }
            }
            if (!overflow) {
                for (uint32_t i = 1u; i < cnt; ++i) {
                    const uint32_t key = bucket_nodes[i];
                    const int16_t kz = le->nodes.data[key].cfg.z_index;
                    uint32_t j = i;
                    while (j > 0u && le->nodes.data[bucket_nodes[j - 1u]].cfg.z_index > kz) {
                        bucket_nodes[j] = bucket_nodes[j - 1u];
                        --j;
                    }
                    bucket_nodes[j] = key;
                }
                for (uint32_t i = 0u; i < cnt; ++i) emit_abs_one(bucket_nodes[i]);
                return;
            }
            const uint32_t scratch_base = le->scratch_children.count;
            if (le->scratch_children.reserve(scratch_base + n.abs_child_count)) {
                for (uint32_t ci = n.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                    const int16_t az = le->nodes.data[ci].cfg.z_index;
                    if (positive ? az > 0 : az < 0) le->scratch_children.push(ci);
                }
                const uint32_t scratch_end = le->scratch_children.count;
                std::sort(le->scratch_children.data + scratch_base, le->scratch_children.data + scratch_end,
                          [le](uint32_t a, uint32_t b) noexcept {
                              const LayoutNode& na = le->nodes.data[a];
                              const LayoutNode& nb = le->nodes.data[b];
                              if (na.cfg.z_index != nb.cfg.z_index) return na.cfg.z_index < nb.cfg.z_index;
                              return na.decl_order < nb.decl_order;
                          });
                for (uint32_t i = scratch_base; i < scratch_end; ++i) emit_abs_one(le->scratch_children.data[i]);
                le->scratch_children.count = scratch_base;
            } else {
                int32_t min_allowed = positive ? 1 : -32768;
                const int32_t max_allowed = positive ? 32767 : -1;
                for (;;) {
                    int32_t next_z = max_allowed + 1;
                    for (uint32_t ci = n.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                        const int32_t az = le->nodes.data[ci].cfg.z_index;
                        if (az >= min_allowed && az <= max_allowed && az < next_z) next_z = az;
                    }
                    if (next_z > max_allowed) break;
                    for (uint32_t ci = n.first_abs_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                        if (le->nodes.data[ci].cfg.z_index == next_z) emit_abs_one(ci);
                    }
                    min_allowed = next_z + 1;
                }
            }
        };

        // 1. Negative z_index absolute children behind flow siblings.
        emit_abs_bucket(false);
        // 2. Flow children and z_index == 0 absolute children merged in declaration order
        //    (deferring sticky flow children to paint on top of non-sticky siblings).
        uint32_t fi = n.first_child;
        uint32_t ai = n.first_abs_child;
        while (ai != kLayoutInvalidNode && le->nodes.data[ai].cfg.z_index != 0) ai = le->nodes.data[ai].next_sibling;
        while (fi != kLayoutInvalidNode || ai != kLayoutInvalidNode) {
            if (ai == kLayoutInvalidNode || (fi != kLayoutInvalidNode && le->nodes.data[fi].decl_order <= le->nodes.data[ai].decl_order)) {
                if (n.sticky_child_count == 0u || le->nodes.data[fi].cfg.position_mode != PositionMode::Sticky) {
                    layout_emit_subtree_cmds(le, fi, z_index, child_clip, clipped_parent || has_scissor);
                }
                fi = le->nodes.data[fi].next_sibling;
            } else {
                emit_abs_one(ai);
                ai = le->nodes.data[ai].next_sibling;
                while (ai != kLayoutInvalidNode && le->nodes.data[ai].cfg.z_index != 0) ai = le->nodes.data[ai].next_sibling;
            }
        }
        if (n.sticky_child_count > 0u) {
            for (uint32_t ci = n.first_child; ci != kLayoutInvalidNode; ci = le->nodes.data[ci].next_sibling) {
                if (le->nodes.data[ci].cfg.position_mode == PositionMode::Sticky) {
                    layout_emit_subtree_cmds(le, ci, z_index, child_clip, clipped_parent || has_scissor);
                }
            }
        }
        // 3. Positive z_index absolute children (including default z_index = 10) above flow siblings.
        emit_abs_bucket(true);
    }

    if (has_scissor) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::ScissorEnd,
            .id = n.id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
    }

    if (c.emit_border) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::Border,
            .id = n.id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
    }

    if (c.cached_subtree_id != 0u) {
        le->cmds.push(LayoutCmd{
            .kind = LayoutCmdKind::SubtreeEnd,
            .id = c.cached_subtree_id,
            .node_idx = idx,
            .z_index = z_index,
            .bounds = n.bounds,
            .user_data = c.user_data,
        });
    }
}

std::span<const LayoutCmd> layout_end(LayoutEngine* le) noexcept {
    if (!le || le->nodes.count == 0u) return {};
    while (le->open_stack.count > 0u) layout_close(le);
    le->reuse_retained_index = layout_reuse_replay_index(*le);

    // Pass 2: Top-down X sizing (root 0 first, then floating roots so AttachTo::Element Percent resolves on Frame 0!).
    layout_size_axis_tree(le, 0u, true);
    for (uint32_t ri = 1u; ri < le->roots.count; ++ri) {
        const LayoutRoot& r = le->roots.data[ri];
        LayoutNode& rn = le->nodes.data[r.node_idx];
        const Vec2 target_sz = layout_resolve_floating_target_size(le, r);
        if (rn.cfg.position_mode == PositionMode::Fixed && rn.cfg.attach_to == AttachTo::None) {
            const bool has_l = (rn.cfg.insets.mask & InsetFlag_Left) != 0u;
            const bool has_r = (rn.cfg.insets.mask & InsetFlag_Right) != 0u;
            const float mx = rn.cfg.margin.left + rn.cfg.margin.right;
            if (has_l && has_r && rn.cfg.width.kind != SizingKind::Fixed) {
                const float sw = layout_maxf(0.0f, target_sz.x - rn.cfg.insets.left - rn.cfg.insets.right - mx);
                rn.width = layout_clampf(sw, layout_sizing_min(rn.cfg.width), layout_sizing_max(rn.cfg.width));
            } else if (rn.cfg.width.kind == SizingKind::Percent) {
                rn.width = layout_clampf(layout_maxf(0.0f, target_sz.x - mx) * rn.cfg.width.value,
                    layout_sizing_min(rn.cfg.width), layout_sizing_max(rn.cfg.width));
            } else if (rn.cfg.width.kind == SizingKind::Grow) {
                const float aw = layout_maxf(0.0f, target_sz.x - (has_l ? rn.cfg.insets.left : 0.0f) - (has_r ? rn.cfg.insets.right : 0.0f) - mx);
                rn.width = layout_clampf(aw, layout_sizing_min(rn.cfg.width), layout_sizing_max(rn.cfg.width));
            }
        } else if (rn.cfg.width.kind == SizingKind::Percent) {
            rn.width = target_sz.x * rn.cfg.width.value;
        } else if (rn.cfg.width.kind == SizingKind::Grow) {
            rn.width = layout_clampf(target_sz.x, layout_sizing_min(rn.cfg.width), layout_sizing_max(rn.cfg.width));
        }
        layout_size_axis_tree(le, r.node_idx, true);
    }

    // Pass 3: Wrap all text elements with their resolved widths.
    layout_wrap_all_text(le);
    le->frame_words.destroy();

    // Pass 4: Aspect ratio height + bottom-up Y propagation.
    for (uint32_t i = 0; i < le->aspect_nodes.count; ++i) {
        LayoutNode& an = le->nodes.data[le->aspect_nodes.data[i]];
        if (an.cfg.height.kind == SizingKind::Fixed) continue;
        an.height = an.width / an.cfg.aspect_ratio;
        an.cfg.height.max = an.height;
    }
    layout_propagate_y_up(le);

    // Pass 5: Top-down Y sizing.
    layout_size_axis_tree(le, 0u, false);
    for (uint32_t ri = 1u; ri < le->roots.count; ++ri) {
        const LayoutRoot& r = le->roots.data[ri];
        LayoutNode& rn = le->nodes.data[r.node_idx];
        const Vec2 target_sz = layout_resolve_floating_target_size(le, r);
        if (rn.cfg.position_mode == PositionMode::Fixed && rn.cfg.attach_to == AttachTo::None) {
            const bool has_t = (rn.cfg.insets.mask & InsetFlag_Top) != 0u;
            const bool has_b = (rn.cfg.insets.mask & InsetFlag_Bottom) != 0u;
            const float my = rn.cfg.margin.top + rn.cfg.margin.bottom;
            if (has_t && has_b && rn.cfg.height.kind != SizingKind::Fixed) {
                const float sh = layout_maxf(0.0f, target_sz.y - rn.cfg.insets.top - rn.cfg.insets.bottom - my);
                rn.height = layout_clampf(sh, layout_sizing_min(rn.cfg.height), layout_sizing_max(rn.cfg.height));
            } else if (rn.cfg.height.kind == SizingKind::Percent) {
                rn.height = layout_clampf(layout_maxf(0.0f, target_sz.y - my) * rn.cfg.height.value,
                    layout_sizing_min(rn.cfg.height), layout_sizing_max(rn.cfg.height));
            } else if (rn.cfg.height.kind == SizingKind::Grow) {
                const float ah = layout_maxf(0.0f, target_sz.y - (has_t ? rn.cfg.insets.top : 0.0f) - (has_b ? rn.cfg.insets.bottom : 0.0f) - my);
                rn.height = layout_clampf(ah, layout_sizing_min(rn.cfg.height), layout_sizing_max(rn.cfg.height));
            }
        } else if (rn.cfg.height.kind == SizingKind::Percent) {
            rn.height = target_sz.y * rn.cfg.height.value;
        } else if (rn.cfg.height.kind == SizingKind::Grow) {
            rn.height = layout_clampf(target_sz.y, layout_sizing_min(rn.cfg.height), layout_sizing_max(rn.cfg.height));
        }
        layout_size_axis_tree(le, r.node_idx, false);
    }
    for (uint32_t i = 0; i < le->aspect_nodes.count; ++i) {
        LayoutNode& an = le->nodes.data[le->aspect_nodes.data[i]];
        if (an.cfg.width.kind == SizingKind::Fit) {
            an.width = an.height * an.cfg.aspect_ratio;
        }
    }

    // Pass 5b: Refresh container baselines after final Pass 5 heights settle.
    layout_refresh_baselines_up(le);

    // Pass 6a: Position main tree (root 0) first -> ALL flow nodes have exact current-frame bounds!
    layout_position_subtree(le, 0u, {0.0f, 0.0f});

    // Pass 6b: Position floating roots in declaration order (resolving AttachTo::Parent/Element on Frame 0!).
    for (uint32_t ri = 1u; ri < le->roots.count; ++ri) {
        const LayoutRoot& r = le->roots.data[ri];
        LayoutNode& rn = le->nodes.data[r.node_idx];
        if (rn.cfg.position_mode == PositionMode::Fixed && rn.cfg.attach_to == AttachTo::None) {
            const LayoutNodeConfig& cc = rn.cfg;
            const bool has_l = (cc.insets.mask & InsetFlag_Left) != 0u;
            const bool has_r = (cc.insets.mask & InsetFlag_Right) != 0u;
            const bool has_t = (cc.insets.mask & InsetFlag_Top) != 0u;
            const bool has_b = (cc.insets.mask & InsetFlag_Bottom) != 0u;
            float fx = 0.0f;
            if (has_l) fx = cc.insets.left + cc.margin.left;
            else if (has_r) fx = le->viewport.x - rn.width - cc.insets.right - cc.margin.right;
            else fx = cc.margin.left;
            float fy = 0.0f;
            if (has_t) fy = cc.insets.top + cc.margin.top;
            else if (has_b) fy = le->viewport.y - rn.height - cc.insets.bottom - cc.margin.bottom;
            else fy = cc.margin.top;
            layout_position_subtree(le, r.node_idx, {fx, fy});
            continue;
        }
        const Rect target = layout_resolve_floating_target_rect(le, r);
        Anchor ap = rn.cfg.anchor_parent;
        Anchor ae = rn.cfg.anchor_element;
        const auto compute_pos = [&](Anchor p_anc, Anchor e_anc, Vec2 off) noexcept -> Vec2 {
            const Vec2 tp = layout_anchor_point(target, p_anc);
            const Vec2 ep = layout_anchor_point({0.0f, 0.0f, rn.width, rn.height}, e_anc);
            return {tp.x - ep.x + off.x, tp.y - ep.y + off.y};
        };
        Vec2 pos = compute_pos(ap, ae, rn.cfg.floating_offset);
        if (rn.cfg.flip_on_overflow && rn.cfg.attach_to != AttachTo::Root) {
            if ((pos.y + rn.height > le->viewport.y && (ap == Anchor::BottomLeft || ap == Anchor::BottomCenter || ap == Anchor::BottomRight)) ||
                (pos.y < 0.0f && (ap == Anchor::TopLeft || ap == Anchor::TopCenter || ap == Anchor::TopRight))) {
                const Anchor fap = layout_flip_anchor_y(ap);
                const Anchor fae = layout_flip_anchor_y(ae);
                const Vec2 fpos = compute_pos(fap, fae, {rn.cfg.floating_offset.x, -rn.cfg.floating_offset.y});
                if (fpos.y >= 0.0f && fpos.y + rn.height <= le->viewport.y) {
                    ap = fap;
                    ae = fae;
                    pos.y = fpos.y;
                }
            }
            if ((pos.x + rn.width > le->viewport.x && (ap == Anchor::TopRight || ap == Anchor::CenterRight || ap == Anchor::BottomRight)) ||
                (pos.x < 0.0f && (ap == Anchor::TopLeft || ap == Anchor::CenterLeft || ap == Anchor::BottomLeft))) {
                const Anchor fap = layout_flip_anchor_x(ap);
                const Anchor fae = layout_flip_anchor_x(ae);
                const Vec2 fpos = compute_pos(fap, fae, {-rn.cfg.floating_offset.x, rn.cfg.floating_offset.y});
                if (fpos.x >= 0.0f && fpos.x + rn.width <= le->viewport.x) {
                    pos.x = fpos.x;
                }
            }
        }
        if (rn.cfg.clamp_to_viewport) {
            constexpr float kMargin = 6.0f;
            const float max_x = layout_maxf(kMargin, le->viewport.x - rn.width - kMargin);
            const float max_y = layout_maxf(kMargin, le->viewport.y - rn.height - kMargin);
            pos.x = layout_clampf(pos.x, kMargin, max_x);
            pos.y = layout_clampf(pos.y, kMargin, max_y);
        }
        layout_position_subtree(le, r.node_idx, pos);
    }

    // Pass 7: O(F log F) stable sort by z_index + emit render commands.
    layout_sort_roots(le);
    le->scratch_children.clear();
    const Rect vp_rect = {0.0f, 0.0f, le->viewport.x, le->viewport.y};
    for (uint32_t ri = 0; ri < le->roots.count; ++ri) {
        const LayoutRoot& r = le->roots.data[ri];
        const LayoutNode& rn = le->nodes.data[r.node_idx];
        Rect root_clip = vp_rect;
        bool pushed_parent_clip = false;
        if (rn.is_floating && rn.cfg.clip_to_parent && r.parent_idx < le->nodes.count) {
            const Rect pbounds = le->nodes.data[r.parent_idx].bounds;
            le->cmds.push(LayoutCmd{
                .kind = LayoutCmdKind::ScissorStart,
                .id = le->nodes.data[r.parent_idx].id,
                .node_idx = r.parent_idx,
                .z_index = r.z_index,
                .bounds = pbounds,
                .user_data = le->nodes.data[r.parent_idx].cfg.user_data,
            });
            root_clip = layout_rect_intersect(vp_rect, pbounds);
            pushed_parent_clip = true;
        }
        layout_emit_subtree_cmds(le, r.node_idx, r.z_index, root_clip, pushed_parent_clip);
        if (pushed_parent_clip) {
            le->cmds.push(LayoutCmd{
                .kind = LayoutCmdKind::ScissorEnd,
                .id = le->nodes.data[r.parent_idx].id,
                .node_idx = r.parent_idx,
                .z_index = r.z_index,
                .bounds = le->nodes.data[r.parent_idx].bounds,
                .user_data = le->nodes.data[r.parent_idx].cfg.user_data,
            });
        }
    }

    std::swap(le->cur_map, le->prev_map);
    std::swap(le->cur_map_cap, le->prev_map_cap);
    std::swap(le->cur_map_epoch, le->prev_map_epoch);
    std::swap(le->cur_retained_bounds, le->prev_retained_bounds);
    if (!le->reuse_retained_index) std::swap(le->cur_retained_index, le->prev_retained_index);
    le->reuse_retained_index = false;
    clear_retained_bounds(le->cur_retained_bounds);
    le->cur_retained_index.slots.clear();
    le->cur_retained_index.remaining_scan = kLayoutBoundsIndexScanBudget;
    return {le->cmds.data, le->cmds.count};
}

// ============================================================================
// Inverse-Transformed True Occlusion Hitbox Tree
// ============================================================================

bool hitbox_rounded_contains(Rect r, float radius, Vec2 pt) noexcept {
    if (!r.contains(pt)) return false;
    if (radius <= 0.5f) return true;
    const float rad = layout_minf(radius, 0.5f * layout_minf(r.w, r.h));
    const float cx = r.x + r.w * 0.5f;
    const float cy = r.y + r.h * 0.5f;
    const float qx = std::fabs(pt.x - cx) - (r.w * 0.5f - rad);
    const float qy = std::fabs(pt.y - cy) - (r.h * 0.5f - rad);
    if (qx <= 0.0f || qy <= 0.0f) return true;
    return (qx * qx + qy * qy) <= (rad * rad + 0.5f);
}

bool hitbox_contains_point(const HitboxEntry& h, Vec2 pointer_pos) noexcept {
    if (h.has_affine) {
        const float* m = h.affine_m;
        const float det = m[0] * m[4] - m[1] * m[3];
        if (std::fabs(det) <= 1e-8f) return false;
        const float inv_det = 1.0f / det;
        const float rx = pointer_pos.x - m[2];
        const float ry = pointer_pos.y - m[5];
        const Vec2 local_pt = {
            ( m[4] * rx - m[1] * ry) * inv_det,
            (-m[3] * rx + m[0] * ry) * inv_det,
        };
        return h.layout_rect.contains(local_pt);
    }
    Vec2 local_pt = pointer_pos;
    if (std::fabs(h.rotation_rad) > 1e-4f) {
        const float cx = h.visual_rect.x + h.visual_rect.w * 0.5f;
        const float cy = h.visual_rect.y + h.visual_rect.h * 0.5f;
        const float px = pointer_pos.x - cx;
        const float py = pointer_pos.y - cy;
        const float c = std::cos(h.rotation_rad);
        const float s = std::sin(h.rotation_rad);
        local_pt = {cx + c * px + s * py, cy - s * px + c * py};
    }
    return h.visual_rect.contains(local_pt);
}

void hitbox_run_hit_test(
    const HitboxEntry* hitboxes,
    uint32_t count,
    Vec2 pointer_pos,
    bool has_pointer,
    PodBuf<uint32_t>* out_over_ids,
    uint32_t* out_topmost_id,
    uint32_t* out_hovered_span_id) noexcept
{
    out_over_ids->clear();
    *out_topmost_id = 0u;
    *out_hovered_span_id = 0u;
    if (!has_pointer || !hitboxes || count == 0u) return;

    // Walk hitboxes in reverse paint order (topmost visual element first).
    uint32_t winner_idx = UINT32_MAX;
    for (uint32_t i = count; i > 0u; --i) {
        const uint32_t idx = i - 1u;
        const HitboxEntry& h = hitboxes[idx];
        if (h.behavior == HitboxBehavior::Passthrough) continue;
        if (!hitbox_rounded_contains(h.clip_rect, h.clip_radius, pointer_pos)) continue;
        if (!hitbox_contains_point(h, pointer_pos)) continue;

        if (h.is_text_span) {
            if (*out_hovered_span_id == 0u) *out_hovered_span_id = h.id;
            if (*out_topmost_id == 0u && h.id != 0u) *out_topmost_id = h.id;
            winner_idx = idx;
            break;
        }
        // Any interactive ID, opaque surface, floating overlay, or explicit BlockMouse claims the topmost hit
        // and occludes overlapping non-ancestor siblings behind it.
        if (h.behavior == HitboxBehavior::BlockMouse || h.is_floating_root || h.id != 0u || h.is_opaque_surface) {
            winner_idx = idx;
            break;
        }
    }

    if (winner_idx == UINT32_MAX) return;

    // Collect winner + its true ancestor chain (within its floating layer) so ancestor buttons/scrollbars/canvases stay hovered
    // while overlapping non-ancestor siblings & lower overlays are strictly occluded!
    uint32_t cur = winner_idx;
    for (;;) {
        const HitboxEntry& h = hitboxes[cur];
        if (h.behavior != HitboxBehavior::Passthrough) {
            if (h.id != 0u && !h.is_text_span) {
                if (*out_topmost_id == 0u) *out_topmost_id = h.id;
                if (!out_over_ids->push(h.id)) break;
            }
            if (h.is_floating_root) break;
        }
        // A parent was emitted before its child, or is absent.
        if (h.parent_idx >= cur) break;
        cur = h.parent_idx;
    }

    // Keep ancestors first so reverse traversal handles the topmost child first.
    if (out_over_ids->count > 1u) {
        std::reverse(out_over_ids->data, out_over_ids->data + out_over_ids->count);
    }
}

bool hitbox_point_reaches_id(
    const HitboxEntry* hitboxes,
    uint32_t count,
    uint32_t id,
    Vec2 pos) noexcept
{
    if (!hitboxes || count == 0u || id == 0u) return false;
    uint32_t winner_idx = UINT32_MAX;
    for (uint32_t i = count; i > 0u; --i) {
        const uint32_t idx = i - 1u;
        const HitboxEntry& h = hitboxes[idx];
        if (h.behavior == HitboxBehavior::Passthrough) continue;
        if (!hitbox_rounded_contains(h.clip_rect, h.clip_radius, pos)) continue;
        if (!hitbox_contains_point(h, pos)) continue;
        if (h.is_text_span || h.behavior == HitboxBehavior::BlockMouse ||
            h.is_floating_root || h.id != 0u || h.is_opaque_surface)
        {
            winner_idx = idx;
            break;
        }
    }
    if (winner_idx == UINT32_MAX) return false;
    uint32_t cur = winner_idx;
    for (;;) {
        const HitboxEntry& h = hitboxes[cur];
        if (h.behavior != HitboxBehavior::Passthrough) {
            if (h.id == id && !h.is_text_span) return true;
            if (h.is_floating_root) break;
        }
        if (h.parent_idx >= cur) break;
        cur = h.parent_idx;
    }
    return false;
}

// ============================================================================
// Dirty Subtree Cache Helpers
// ============================================================================

static void subtree_cache_entry_destroy(SubtreeCacheEntry* e) noexcept {
    std::free(e->prims);
    e->prim_textures.destroy();
    std::free(e->hitboxes);
    std::free(e->a11y_nodes);
    std::free(e->a11y_strings);
    e->layout_bounds.destroy();
    release_retained_bounds(e->retained_bounds);
    e->paint.destroy();
    e->paint_blocks.destroy();
    e->hitbox_blocks.destroy();
    e->hitbox_ids.destroy();
    e->box_paint.destroy();
    e->text_paint.destroy();
    e->paint_text.destroy();
    *e = SubtreeCacheEntry{};
}

bool subtree_cache_publish_bounds(SubtreeCacheEntry& entry, bool retain_layout) noexcept {
    if (!retain_layout || entry.layout_bounds.count == 0u) {
        release_retained_bounds(entry.retained_bounds);
        entry.retained_bounds = nullptr;
        return true;
    }
    auto* table = static_cast<CachedLayoutBounds*>(std::malloc(sizeof(CachedLayoutBounds)));
    if (!table) return false;
    *table = {};
    uint32_t slot_count = 1u;
    while (slot_count < entry.layout_bounds.count * 2u) slot_count *= 2u;
    if (!table->slots.reserve(slot_count, slot_count)) {
        std::free(table);
        return false;
    }
    table->slots.count = slot_count;
    std::fill_n(table->slots.data, slot_count, 0u);
    table->entries = entry.layout_bounds;
    for (uint32_t i = 0u; i < table->entries.count; ++i) {
        const uint32_t id = table->entries.data[i].id;
        if (id) table->slots.data[retained_bounds_slot(*table, id)] = i + 1u;
    }
    entry.layout_bounds = {};
    release_retained_bounds(entry.retained_bounds);
    entry.retained_bounds = table;
    return true;
}

static size_t cached_layout_bytes(const SubtreeCacheEntry& e) noexcept {
    const auto* retained = e.retained_bounds;
    const size_t bounds_index_bytes = retained ? sizeof(*retained) +
        size_t(retained->entries.cap) * sizeof(LayoutBoundsEntry) + size_t(retained->slots.cap) * sizeof(uint32_t) : 0u;
    return sizeof(e) + sizeof(SubtreeCacheKey) + bounds_index_bytes +
           size_t(e.layout_bounds.cap) * sizeof(LayoutBoundsEntry) +
           size_t(e.paint.cap) * sizeof(CachedSubtreePaint) +
           size_t(e.paint_blocks.cap) * sizeof(Rect) +
           size_t(e.box_paint.cap) * sizeof(CachedSubtreeBox) +
           size_t(e.text_paint.cap) * sizeof(CachedSubtreeText) + e.paint_text.cap +
           size_t(e.hitbox_cap) * sizeof(HitboxEntry) +
           size_t(e.hitbox_blocks.cap) * sizeof(Rect) + size_t(e.hitbox_ids.cap) * sizeof(uint32_t) +
           size_t(e.a11y_cap) * sizeof(CachedA11yRecord) + e.a11y_str_cap;
}

static uint32_t subtree_cache_key(const SubtreeCache& cache, uint32_t id) noexcept {
    const auto* first = cache.keys.data;
    if (!cache.keys.count) return 0u;
    return static_cast<uint32_t>(std::lower_bound(first, first + cache.keys.count, id,
        [](const SubtreeCacheKey& key, uint32_t value) noexcept { return key.id < value; }) - first);
}

void subtree_cache_unaccount(SubtreeCache& cache, SubtreeCacheEntry& entry) noexcept {
    cache.retained_bytes -= entry.retained_bytes;
    entry.retained_bytes = 0u;
}

void subtree_cache_evict(SubtreeCache& cache, SubtreeCacheEntry& entry) noexcept {
    const uint32_t key = subtree_cache_key(cache, entry.id);
    auto* keys = cache.keys.data;
    --cache.keys.count;
    std::memmove(keys + key, keys + key + 1u, size_t(cache.keys.count - key) * sizeof(*keys));
    subtree_cache_unaccount(cache, entry);
    subtree_cache_entry_destroy(&entry);
    entry.next_free = cache.free_entry;
    cache.free_entry = static_cast<uint32_t>(&entry - cache.entries.data);
}

bool admit_cached_layout(SubtreeCache& cache, SubtreeCacheEntry& target, uint32_t frame) noexcept {
    const size_t bytes = cached_layout_bytes(target);
    if (bytes > kCachedLayoutMaxBytes) return false;
    while (cache.retained_bytes + bytes > kCachedLayoutMaxBytes) {
        SubtreeCacheEntry* oldest = nullptr;
        for (SubtreeCacheEntry& e : std::span(cache.entries.data, cache.entries.count)) {
            if (e.retained_bytes && e.last_used_frame != frame &&
                (!oldest || e.last_used_frame < oldest->last_used_frame)) {
                oldest = &e;
            }
        }
        if (!oldest) return false;
        subtree_cache_evict(cache, *oldest);
    }
    target.retained_bytes = bytes;
    cache.retained_bytes += bytes;
    return true;
}

SubtreeCacheEntry* subtree_cache_find(SubtreeCache& cache, uint32_t id) noexcept {
    const uint32_t key = subtree_cache_key(cache, id);
    return key < cache.keys.count && cache.keys.data[key].id == id
        ? &cache.entries.data[cache.keys.data[key].entry] : nullptr;
}

SubtreeCacheEntry* subtree_cache_get_or_create(SubtreeCache& cache, uint32_t id) noexcept {
    const uint32_t key = subtree_cache_key(cache, id);
    if (key < cache.keys.count && cache.keys.data[key].id == id) {
        return &cache.entries.data[cache.keys.data[key].entry];
    }
    if (!cache.keys.reserve(cache.keys.count + 1u)) return nullptr;
    uint32_t index = cache.free_entry;
    if (index != UINT32_MAX) {
        cache.free_entry = cache.entries.data[index].next_free;
    } else {
        index = cache.entries.count;
        if (!cache.entries.push_uninit()) return nullptr;
    }
    auto* keys = cache.keys.data;
    std::memmove(keys + key + 1u, keys + key, size_t(cache.keys.count - key) * sizeof(*keys));
    keys[key] = {id, index};
    ++cache.keys.count;
    auto& entry = cache.entries.data[index];
    entry = {.id = id};
    return &entry;
}

void subtree_cache_gc(SubtreeCache& cache, uint32_t current_frame) noexcept {
    for (SubtreeCacheEntry& entry : std::span(cache.entries.data, cache.entries.count)) {
        const uint32_t age = entry.valid && entry.retain_layout ? kCachedLayoutInactiveFrames : 2u;
        if (entry.id && current_frame - entry.last_used_frame > age) {
            subtree_cache_evict(cache, entry);
        }
    }
}

void subtree_cache_destroy_all(SubtreeCache& cache) noexcept {
    for (SubtreeCacheEntry& entry : std::span(cache.entries.data, cache.entries.count)) {
        if (entry.id) subtree_cache_entry_destroy(&entry);
    }
    cache.keys.destroy();
    cache.entries.destroy();
    cache = {};
}

} // namespace etch
