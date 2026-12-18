// Per-window immutable snapshots; transient builders and overrides use frame storage.
#include "etch_internal.h"

namespace etch {

namespace {

A11yIndexEntry& a11y_index_slot(A11yIndexEntry* entries, uint32_t cap, uint32_t id) noexcept {
    const uint32_t mask = cap - 1u;
    uint32_t slot = hash_u32(id) & mask;
    while (entries[slot].id && entries[slot].id != id) slot = (slot + 1u) & mask;
    return entries[slot];
}

bool a11y_index_reserve(Context* ctx, uint32_t needed) noexcept {
    if (needed * 2u < ctx->a11y_index_cap) return true;
    uint32_t cap = ctx->a11y_index_cap ? ctx->a11y_index_cap * 2u : kA11yIndexInitialCapacity;
    while (needed * 2u >= cap) cap *= 2u;
    auto* entries = ctx->frame_arena.alloc<A11yIndexEntry>(cap);
    if (!entries) return false;
    for (uint32_t i = 0u; i < ctx->a11y_index_cap; ++i) {
        const auto& entry = ctx->a11y_index[i];
        if (entry.id) a11y_index_slot(entries, cap, entry.id) = entry;
    }
    ctx->a11y_index = entries;
    ctx->a11y_index_cap = cap;
    return true;
}

A11yIndexEntry* a11y_index_record(Context* ctx, uint32_t id) noexcept {
    auto* entry = &a11y_index_slot(ctx->a11y_index, ctx->a11y_index_cap, id);
    if (!entry->id) {
        const uint32_t needed = ctx->a11y_index_count + 1u;
        if (needed * 2u >= ctx->a11y_index_cap) {
            if (!a11y_index_reserve(ctx, needed)) return nullptr;
            entry = &a11y_index_slot(ctx->a11y_index, ctx->a11y_index_cap, id);
        }
        entry->id = id;
        ctx->a11y_index_count = needed;
    }
    return entry;
}

void a11y_patch(A11yNode& n,const A11yOverrideDesc& d) noexcept {
    if(d.has_role)n.role=d.role;
    if(d.has_label)n.label=d.label;
    if(d.has_value_text && !(n.state_flags&A11yState_Password))n.value_text=d.value_text;
    if(d.has_actions_mask)n.actions_mask=d.actions_mask;
    n.state_flags=(n.state_flags|d.add_states)&~(d.clear_states&~A11yState_Password);
}
constexpr uint32_t kA11yScrollActionBits =
    a11y_action_bit(A11yAction::ScrollUp) | a11y_action_bit(A11yAction::ScrollDown);

void a11y_index_build(Context* ctx, A11yBuild* build) noexcept {
    if (build->node.id) {
        if (auto* entry = a11y_index_record(ctx, build->node.id)) {
            entry->build = build;
            for (auto* p = entry->patches; p; p = p->next) a11y_patch(build->node, p->desc);
        }
    }
}

A11yNode a11y_cached_node(const char* strings, const CachedA11yRecord& record) noexcept {
    A11yNode node = record.node;
    node.label = node.label.length ? Str{strings + record.label_off, node.label.length} : Str{};
    node.value_text = node.value_text.length ? Str{strings + record.value_off, node.value_text.length} : Str{};
    return node;
}

void a11y_index_range(Context* ctx, A11yCachedRange& range) noexcept {
    const auto& meta = *range.meta;
    range.edits = ctx->frame_arena.alloc_uninit<A11yBuild>(meta.a11y_records.size());
    if (!range.edits) return;
    for (uint32_t i = 0u; i < meta.a11y_records.size(); ++i) {
        const auto& record = meta.a11y_records[i];
        auto& build = range.edits[i];
        build = {
            .node = a11y_cached_node(meta.a11y_strings, record),
            .parent = record.parent_rel == UINT32_MAX ? range.marker.parent : &range.edits[record.parent_rel],
            .index = range.marker.index + i,
            .elem_id = record.node.id,
        };
        a11y_index_build(ctx, &build);
    }
}

Rect a11y_viewport_bounds(const WindowUiState& ui) noexcept {
    const float dpi = ui.dpi_scale > 0.0f ? ui.dpi_scale : 1.0f;
    return {0.0f, 0.0f, static_cast<float>(ui.viewport_w) / dpi, static_cast<float>(ui.viewport_h) / dpi};
}

// Layout bounds precede visual layers. Publish screen-space logical bounds
// for transformed controls and text, including translated frozen columns.
Rect a11y_positioned_bounds(const WindowUiState& ui, const LayoutNode& ln) noexcept {
    if (!ui.has_any_layer) return ln.bounds;
    const VisualLayerNode* layer = nullptr;
    if (ln.is_text && ln.text_idx < ui.layout->text_data.count) {
        const auto& cfg = ui.layout->text_data.data[ln.text_idx].cfg;
        if (cfg.user_data) layer = cfg.is_rich ? static_cast<const RichTextExtra*>(cfg.user_data)->layer
                                               : static_cast<const SelectableTextExtra*>(cfg.user_data)->layer;
    } else if (ln.has_layer && ln.emit_custom && ln.cfg.user_data && !ln.cached_subtree_hit) {
        layer = static_cast<const BoxExtra*>(ln.cfg.user_data)->layer;
    }
    if (!layer || layer->resolved_frame != ui.frame_index) return ln.bounds;
    const auto& r = ln.bounds;
    const auto* m = layer->resolved_m;
    const float x = r.x + .5f * r.w, y = r.y + .5f * r.h;
    const float w = std::fabs(m[0]) * r.w + std::fabs(m[1]) * r.h;
    const float h = std::fabs(m[3]) * r.w + std::fabs(m[4]) * r.h;
    return {m[0] * x + m[1] * y + m[2] / ui.dpi_scale - .5f * w,
            m[3] * x + m[4] * y + m[5] / ui.dpi_scale - .5f * h, w, h};
}
Rect a11y_live_bounds(WindowUiState& ui, const A11yBuild& build) noexcept {
    if (!build.has_explicit_bounds) {
        if (ui.layout && build.layout_node_idx < ui.layout->nodes.count) {
            const LayoutNode& ln = ui.layout->nodes.data[build.layout_node_idx];
            if (ln.positioned) return a11y_positioned_bounds(ui, ln);
        }
        bool found = false;
        const Rect box = layout_engine_bounds(ui.layout, build.elem_id, &found);
        if (found) return box;
        if (const auto* ws = state_map_find(&ui.states, build.node.id)) {
            if (!ws->is_text_span && (ws->last_box_logical.w > 0.0f || ws->last_box_logical.h > 0.0f)) {
                return ws->last_box_logical;
            }
        }
        Rect span_rect = {};
        if (find_span_hitbox_bounds(ui, build.node.id, &span_rect)) return span_rect;
    }
    return build.node.bounds;
}

inline uint64_t a11y_bloom_bit(uint32_t id) noexcept {
    return uint64_t{1} << ((id * 2654435761u) >> 26u);
}

inline uint64_t a11y_build_interaction_bloom(const WindowUiState& ui) noexcept {
    uint64_t bloom = 0u;
    if (ui.focus_id) bloom |= a11y_bloom_bit(ui.focus_id);
    if (ui.active_id) bloom |= a11y_bloom_bit(ui.active_id);
    if (ui.hovered_span_id) bloom |= a11y_bloom_bit(ui.hovered_span_id);
    for (uint32_t i = 0u; i < ui.pointer_over_ids.count; ++i) {
        const uint32_t id = ui.pointer_over_ids.data[i];
        if (id) bloom |= a11y_bloom_bit(id);
    }
    return bloom;
}

uint32_t a11y_interaction_states(const WindowUiState& ui, uint32_t id) noexcept {
    if (!id) return ui.focus_id == 0u ? A11yState_Focused : 0u;
    uint32_t flags = ui.focus_id == id ? A11yState_Focused : 0u;
    if (ui.active_id == id) flags |= A11yState_Pressed;
    if ((id == ui.hovered_span_id || (ui.pointer_over_ids.count > 0u && pointer_over_id(&ui, id))) && hovered(id)) flags |= A11yState_Hovered;
    return flags;
}

bool a11y_same_text(Str a, Str b) noexcept {
    return a.length == b.length && (!a.length || std::memcmp(a.chars, b.chars, a.length) == 0);
}

const A11ySnapshotRange* a11y_retained_range(const WindowUiState& ui, uint32_t& cursor,
                                           const A11yBuild& marker, const SubtreeMeta& meta, uint32_t parent) noexcept {
    while (cursor < ui.a11y_snapshot_range_capacity) {
        const auto& saved = ui.a11y_snapshot_ranges[cursor];
        if (saved.first > marker.index) break;
        ++cursor;
        if (saved.first == marker.index && saved.parent == parent &&
            saved.capture_serial == meta.a11y_capture_serial) return &saved;
    }
    return nullptr;
}

struct A11yRefreshPlan {
    uint32_t range_count = 0u;
    bool same_ranges = true;
};

bool a11y_plan_refresh(const Context& ctx, const WindowUiState& ui, A11yRefreshPlan& plan) noexcept {
    if (!ui.a11y_node_count || ui.a11y_node_count != ctx.a11y_count || ctx.a11y_has_patches) return false;
    uint32_t cursor = 0u;
    size_t string_bytes = 0u;
    const auto match = [&](uint32_t index, const A11yNode& node, uint32_t parent) noexcept {
        const auto& old = ui.a11y_nodes[index];
        if (old.id != node.id || ui.a11y_parent_indices[index] != parent) return false;
        if (node.label.length > old.label.length) string_bytes += size_t(node.label.length) + 1u;
        if (node.value_text.length > old.value_text.length) string_bytes += size_t(node.value_text.length) + 1u;
        return true;
    };
    for (auto* b = ctx.a11y_first; b; b = b->next) {
        const uint32_t parent = b->parent ? b->parent->index : UINT32_MAX;
        if (b->is_cached_range) {
            const auto& range = *reinterpret_cast<const A11yCachedRange*>(b);
            if (range.edits || parent == UINT32_MAX) return false;
            const auto& meta = *range.meta;
            const auto* saved = a11y_retained_range(ui, cursor, *b, meta, parent);
            ++plan.range_count;
            if (saved) {
                plan.same_ranges &= cursor == plan.range_count;
                continue;
            }
            plan.same_ranges = false;
            for (uint32_t i = 0u; i < meta.a11y_records.size(); ++i) {
                const auto& record = meta.a11y_records[i];
                const uint32_t p = record.parent_rel == UINT32_MAX ? parent : b->index + record.parent_rel;
                if (!match(b->index + i, record.node, p)) return false;
            }
        } else if (!match(b->index, b->node, parent)) {
            return false;
        }
    }
    const uint32_t range_capacity = ui.a11y_snapshot_range_capacity;
    plan.same_ranges &= plan.range_count == range_capacity ||
        (plan.range_count < range_capacity && ui.a11y_snapshot_ranges[plan.range_count].first == UINT32_MAX);
    const size_t range_bytes = plan.range_count > range_capacity ?
        size_t(plan.range_count) * sizeof(A11ySnapshotRange) + alignof(A11ySnapshotRange) : 0u;
    // Let the full publication compact the arena when longer strings no longer fit.
    return string_bytes + range_bytes <= ui.a11y_arena.remaining();
}

A11yIdMask a11y_id_mask(uint32_t id) noexcept {
    const uint32_t hash = hash_u32(id);
    return {uint64_t{1} << (hash & 63u), uint64_t{1} << ((hash >> 16u) & 63u)};
}

bool a11y_refresh_snapshot(Context& ctx, WindowUiState& ui, A11yRefreshPlan plan) noexcept {
    A11ySnapshotReuse reuse{.order = true, .roles = true, .properties = true};
    constexpr uint32_t pointer_states = A11yState_Hovered | A11yState_Pressed;
    const size_t mark = ctx.frame_arena.mark();
    auto* ranges = plan.same_ranges ? ui.a11y_snapshot_ranges :
        ctx.frame_arena.alloc_uninit<A11ySnapshotRange>(plan.range_count);
    if (plan.range_count && !ranges) return false;
    auto* stored_ranges = ui.a11y_snapshot_ranges;
    uint32_t stored_capacity = ui.a11y_snapshot_range_capacity;
    if (plan.range_count > stored_capacity) {
        stored_ranges = ui.a11y_arena.alloc_uninit<A11ySnapshotRange>(plan.range_count);
        stored_capacity = plan.range_count;
    }
    const auto& under_pointer = ui.pointer_over_ids;
    auto* masks = ctx.frame_arena.alloc_uninit<A11yIdMask>(3u + under_pointer.count);
    size_t mask_count = 0u;
    if (masks) {
        masks[mask_count++] = a11y_id_mask(ui.focus_id);
        if (ui.active_id) {
            if (ui.active_id != ui.focus_id) masks[mask_count++] = a11y_id_mask(ui.active_id);
        } else {
            if (ui.hovered_span_id && ui.hovered_span_id != ui.focus_id) {
                masks[mask_count++] = a11y_id_mask(ui.hovered_span_id);
            }
            for (const uint32_t id : std::span(under_pointer.data, under_pointer.count)) {
                if (id != ui.focus_id && id != ui.hovered_span_id) masks[mask_count++] = a11y_id_mask(id);
            }
        }
    }
    const auto update_text = [&](Str& previous, Str text) noexcept {
        if (a11y_same_text(previous, text)) return false;
        if (!text.length || text.length > previous.length) {
            previous = ui.a11y_arena.push_str(text.chars, text.length);
        } else {
            auto* dst = const_cast<char*>(previous.chars);
            std::memcpy(dst, text.chars, text.length);
            dst[text.length] = '\0';
            previous.length = text.length;
        }
        return true;
    };
    const uint64_t interaction_bloom = a11y_build_interaction_bloom(ui);
    const auto update_node = [&](A11yNode& n, const A11yNode& src, Rect bounds) noexcept {
        const uint32_t interact = (interaction_bloom && (interaction_bloom & a11y_bloom_bit(n.id)))
            ? a11y_interaction_states(ui, n.id)
            : (n.id == 0u && ui.focus_id == 0u ? A11yState_Focused : 0u);
        const uint32_t states = src.state_flags | interact;
        const bool label_changed = update_text(n.label, src.label);
        const bool value_changed = update_text(n.value_text, src.value_text);
        reuse.roles &= n.role == src.role;
        reuse.properties &= !label_changed && !value_changed &&
            ((n.state_flags ^ states) & ~pointer_states) == 0u &&
            n.actions_mask == src.actions_mask && n.value_num == src.value_num &&
            n.min_value == src.min_value && n.max_value == src.max_value;
        n.bounds = bounds;
        n.state_flags = states;
        n.role = src.role;
        n.actions_mask = src.actions_mask;
        n.value_num = src.value_num;
        n.min_value = src.min_value;
        n.max_value = src.max_value;
    };
    uint32_t cursor = 0u;
    uint32_t range_index = 0u;
    for (auto* b = ctx.a11y_first; b; b = b->next) {
        if (b->is_cached_range) {
            const auto& meta = *reinterpret_cast<const A11yCachedRange*>(b)->meta;
            const uint32_t parent = b->parent->index;
            const auto* saved = a11y_retained_range(ui, cursor, *b, meta, parent);
            auto& previous = ranges[range_index++];
            if (!saved) {
                previous = {.capture_serial = meta.a11y_capture_serial, .first = b->index,
                            .parent = parent, .delta = meta.a11y_delta};
                for (uint32_t i = 0u; i < meta.a11y_records.size(); ++i) {
                    A11yNode src = a11y_cached_node(meta.a11y_strings, meta.a11y_records[i]);
                    src.bounds.x += meta.a11y_delta.x;
                    src.bounds.y += meta.a11y_delta.y;
                    auto& node = ui.a11y_nodes[b->index + i];
                    update_node(node, src, src.bounds);
                    const auto mask = a11y_id_mask(src.id);
                    previous.members.low |= mask.low;
                    previous.members.high |= mask.high;
                    previous.has_interaction_state |= node.state_flags != src.state_flags;
                }
                continue;
            }
            previous = *saved;
            const bool geometry_dirty = previous.delta.x != meta.a11y_delta.x || previous.delta.y != meta.a11y_delta.y;
            // Every matching ID contributes both bits, including IDs shared by multiple ranges.
            bool state_dirty = previous.has_interaction_state || !masks;
            for (size_t i = 0u; !state_dirty && i < mask_count; ++i) {
                state_dirty = (previous.members.low & masks[i].low) && (previous.members.high & masks[i].high);
            }
            if (!geometry_dirty && !state_dirty) continue;
            previous.delta = meta.a11y_delta;
            previous.has_interaction_state = false;
            for (uint32_t i = 0u; i < meta.a11y_records.size(); ++i) {
                A11yNode& n = ui.a11y_nodes[b->index + i];
                const A11yNode& cached = meta.a11y_records[i].node;
                if (geometry_dirty) {
                    n.bounds.x = cached.bounds.x + meta.a11y_delta.x;
                    n.bounds.y = cached.bounds.y + meta.a11y_delta.y;
                }
                if (state_dirty) {
                    n.state_flags = cached.state_flags | a11y_interaction_states(ui, n.id);
                    previous.has_interaction_state |= n.state_flags != cached.state_flags;
                }
            }
        } else {
            update_node(ui.a11y_nodes[b->index], b->node,
                        b->parent ? a11y_live_bounds(ui, *b) : a11y_viewport_bounds(ui));
        }
    }
    // For retained ranges, capture identity guarantees equal text and properties.
    // Window focus is checked by the bridge because it also affects tracking priority.
    if (!plan.same_ranges && plan.range_count) {
        std::memcpy(stored_ranges, ranges, size_t(plan.range_count) * sizeof(A11ySnapshotRange));
    }
    ctx.frame_arena.rewind(mark);
    ui.a11y_snapshot_ranges = stored_ranges;
    if (plan.range_count < stored_capacity) stored_ranges[plan.range_count].first = UINT32_MAX;
    ui.a11y_snapshot_range_capacity = stored_capacity;
    ui.a11y_snapshot_reuse = reuse;
    return true;
}

} // namespace

static void a11y_apply_emit_node(
    Context* ctx,
    uint32_t element_id,
    A11yRole role,
    Str label,
    Str value_text,
    uint32_t state_flags,
    uint32_t actions_mask,
    float value_num, float min_value, float max_value, bool has_range,
    Rect bounds) noexcept
{
    A11yIndexEntry* existing = a11y_index(ctx, element_id, false);
    A11yBuild* b = (existing && existing->build) ? existing->build : nullptr;
    if (!b) {
        b = a11y_emit(ctx, element_id, role, label, value_text, state_flags, actions_mask);
        if (!b) return;
    } else {
        b->node.role = role;
        b->node.label = (label.is_static || label.length == 0u) ? label : ctx->frame_arena.push_str(label.chars, label.length);
        b->node.value_text = (value_text.is_static || value_text.length == 0u) ? value_text : ctx->frame_arena.push_str(value_text.chars, value_text.length);
        b->node.state_flags = state_flags;
        b->node.actions_mask = actions_mask;
        for (auto* p = existing->patches; p; p = p->next) {
            a11y_patch(b->node, p->desc);
        }
    }
    b->node.value_num = std::isfinite(value_num) ? value_num : 0.0f;
    if (has_range) {
        b->node.min_value = min_value;
        b->node.max_value = max_value;
    }
    if (std::isfinite(bounds.x) && std::isfinite(bounds.y) &&
        std::isfinite(bounds.w) && std::isfinite(bounds.h) &&
        bounds.w > 0.0f && bounds.h > 0.0f)
    {
        b->node.bounds = bounds;
        b->has_explicit_bounds = true;
    }
}

void a11y_materialize_from_layout(Context* ctx) noexcept {
    if (!ctx || !ctx->a11y_defer_build) return;
    ctx->a11y_defer_build = false;
    DeferredA11yEmit* def = ctx->a11y_deferred_first;
    ctx->a11y_deferred_first = nullptr;
    ctx->a11y_deferred_last = nullptr;
    A11yPatch* def_patches = ctx->a11y_deferred_patch_first;
    ctx->a11y_deferred_patch_first = nullptr;
    ctx->a11y_deferred_patch_last = nullptr;
    auto replay_deferred_patches = [&]() noexcept {
        while (def_patches) {
            A11yPatch* p = def_patches;
            def_patches = def_patches->next;
            p->next = nullptr;
            if (auto* entry = a11y_index(ctx, p->desc.element_id, true)) {
                ctx->a11y_has_patches = true;
                if (entry->tail) entry->tail->next = p; else entry->patches = p;
                entry->tail = p;
                if (entry->build) a11y_patch(entry->build->node, p->desc);
            }
        }
    };
    auto& ui = *ctx->active_ui;
    LayoutEngine* le = ui.layout;
    if (!le || le->nodes.count <= 1u) {
        while (def) {
            ctx->a11y_parent = ctx->a11y_first;
            a11y_apply_emit_node(ctx, def->element_id, def->role, def->label, def->value_text,
                                 def->state_flags, def->actions_mask, def->value_num, def->min_value, def->max_value, def->has_range, def->bounds);
            def = def->next;
        }
        replay_deferred_patches();
        return;
    }
    const uint32_t count = le->nodes.count;
    A11yBuild* stack_map[256];
    A11yBuild** node_map = (count <= 256u)
        ? stack_map
        : static_cast<A11yBuild**>(std::malloc(size_t(count) * sizeof(A11yBuild*)));
    if (!node_map) return;
    node_map[0] = ctx->a11y_first;
    constexpr uint32_t kScrollBits =
        12u | a11y_action_bit(A11yAction::ScrollUp) | a11y_action_bit(A11yAction::ScrollDown);
    auto replay_deferred = [&](uint32_t limit) noexcept {
        while (def && def->after_layout_count <= limit) {
            ctx->a11y_parent = (def->parent_layout_idx < limit && def->parent_layout_idx < count)
                ? node_map[def->parent_layout_idx] : ctx->a11y_first;
            a11y_apply_emit_node(ctx, def->element_id, def->role, def->label, def->value_text,
                                 def->state_flags, def->actions_mask, def->value_num, def->min_value, def->max_value, def->has_range, def->bounds);
            def = def->next;
        }
    };
    for (uint32_t i = 1u; i < count; ++i) {
        replay_deferred(i);
        const LayoutNode& ln = le->nodes.data[i];
        A11yBuild* pbuild = (ln.parent_idx < i) ? node_map[ln.parent_idx] : ctx->a11y_first;
        ctx->a11y_parent = pbuild;
        node_map[i] = pbuild;
        if (ln.a11y_kind == LayoutA11yKind::Box) {
            const bool is_scroll = (ln.scroll_x || ln.scroll_y);
            const uint32_t acts = (is_scroll ? kScrollBits : 0u) | (ln.has_explicit_id ? 2u : 0u) | (ln.a11y_focusable ? 1u : 0u);
            if (A11yBuild* b = a11y_emit(ctx, ln.id, is_scroll ? A11yRole::ScrollArea : A11yRole::Group, {}, {}, 0u, acts)) {
                b->elem_id = ln.id;
                b->layout_node_idx = i;
                node_map[i] = b;
            }
        } else if (ln.a11y_kind == LayoutA11yKind::List) {
            if (A11yBuild* b = a11y_emit(ctx, ln.id, A11yRole::List, {}, {}, 0u, 12u)) {
                b->elem_id = ln.id;
                b->layout_node_idx = i;
                node_map[i] = b;
            }
        } else if (ln.a11y_kind == LayoutA11yKind::Text) {
            const LayoutTextData& td = le->text_data.data[ln.text_idx];
            if (td.cfg.is_rich) {
                const RichTextExtra* rich = static_cast<const RichTextExtra*>(td.cfg.user_data);
                const uint32_t sem_id = td.explicit_a11y_id ? td.explicit_a11y_id : ln.id;
                const Str plain_lbl = rich
                    ? Str{rich->plain_utf8 ? rich->plain_utf8 : rich->full_utf8,
                          rich->plain_utf8 ? rich->plain_bytes : rich->total_bytes, true}
                    : Str{};
                if (A11yBuild* b = a11y_emit(ctx, sem_id, A11yRole::StaticText, plain_lbl)) {
                    b->elem_id = ln.id;
                    b->layout_node_idx = i;
                    node_map[i] = b;
                }
            } else {
                const SelectableTextExtra* sex = static_cast<const SelectableTextExtra*>(td.cfg.user_data);
                const uint32_t sem_id = (sex && sex->selectable_id) ? sex->selectable_id
                    : (td.explicit_a11y_id ? td.explicit_a11y_id : ln.id);
                if (A11yBuild* b = a11y_emit(ctx, sem_id, A11yRole::StaticText, Str{td.text.chars, td.text.length, true})) {
                    b->elem_id = ln.id;
                    b->layout_node_idx = i;
                    node_map[i] = b;
                }
            }
        }
    }
    replay_deferred(UINT32_MAX);
    replay_deferred_patches();
    if (le->open_stack.count > 0u) {
        const uint32_t top = le->open_stack.data[le->open_stack.count - 1u];
        ctx->a11y_parent = (top < count) ? node_map[top] : ctx->a11y_first;
    } else {
        ctx->a11y_parent = ctx->a11y_first;
    }
    if (node_map != stack_map) std::free(node_map);
}

A11yIndexEntry* a11y_index(Context* ctx, uint32_t id, bool insert) noexcept {
    if (!id) return nullptr;
    if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);
    // Sequential snapshot builds need the ID index only after the first keyed lookup.
    if (!ctx->a11y_index_cap) {
        if (!a11y_index_reserve(ctx, ctx->a11y_count + 1u)) return nullptr;
        for (auto* b = ctx->a11y_first; b; b = b->next) {
            if (b->is_cached_range) a11y_index_range(ctx, *reinterpret_cast<A11yCachedRange*>(b));
            else a11y_index_build(ctx, b);
        }
    }
    if (insert) return a11y_index_record(ctx, id);
    auto& entry = a11y_index_slot(ctx->a11y_index, ctx->a11y_index_cap, id);
    return entry.id ? &entry : nullptr;
}

bool a11y_reserve_cached_subtree(Context* ctx, const SubtreeCacheEntry& entry) noexcept {
    if (!entry.a11y_count) return true;
    if (ctx->a11y_index_cap && !a11y_index_reserve(ctx, ctx->a11y_index_count + entry.a11y_count)) {
        return false;
    }
    const size_t bytes = sizeof(A11yCachedRange) + alignof(A11yCachedRange) +
        sizeof(SubtreeMeta) + alignof(SubtreeMeta) +
        (ctx->a11y_index_cap ? size_t(entry.a11y_count) * sizeof(A11yBuild) + alignof(A11yBuild) : 0u);
    return reserve_arena_space(ctx->frame_arena, bytes);
}

void a11y_replay_cached_subtree(Context* ctx, SubtreeMeta* meta) noexcept {
    if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);
    if (meta->a11y_records.empty()) return;
    auto* range = ctx->frame_arena.alloc_uninit<A11yCachedRange>();
    if (!range) return;
    *range = {
        .marker = {.parent = ctx->a11y_parent, .index = ctx->a11y_count, .is_cached_range = true},
        .meta = meta,
    };
    if (ctx->a11y_last) ctx->a11y_last->next = &range->marker;
    else ctx->a11y_first = &range->marker;
    ctx->a11y_last = &range->marker;
    ctx->a11y_count += static_cast<uint32_t>(meta->a11y_records.size());
    if (ctx->a11y_index_cap) a11y_index_range(ctx, *range);
}

A11yBuild* a11y_emit(Context* ctx,uint32_t id,A11yRole role,Str label,Str value,uint32_t states,uint32_t actions) noexcept {
    if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);
    if ((role == A11yRole::ScrollArea || role == A11yRole::List || role == A11yRole::Table) &&
        (actions & 12u) == 12u)
    {
        actions |= kA11yScrollActionBits;
    }
    auto* b = ctx->frame_arena.alloc_uninit<A11yBuild>();
    if (!b) return nullptr;
    b->node.id = id;
    b->node.parent_id = 0u;
    b->node.first_child_idx = UINT32_MAX;
    b->node.next_sibling_idx = UINT32_MAX;
    b->node.role = role;
    b->node.state_flags = states;
    b->node.actions_mask = actions;
    b->node.bounds = {};
    b->node.value_num = 0.0f;
    b->node.min_value = 0.0f;
    b->node.max_value = 0.0f;
    b->node.label = (label.is_static || label.length == 0u) ? label : ctx->frame_arena.push_str(label.chars, label.length);
    b->node.value_text = (value.is_static || value.length == 0u) ? value : ctx->frame_arena.push_str(value.chars, value.length);
    b->next = nullptr;
    b->parent = ctx->a11y_parent;
    b->index = ctx->a11y_count++;
    b->elem_id = id;
    b->layout_node_idx = kLayoutInvalidNode;
    b->has_explicit_bounds = false;
    b->is_cached_range = false;
    if(ctx->a11y_last)ctx->a11y_last->next=b;else ctx->a11y_first=b;ctx->a11y_last=b;
    if (ctx->a11y_index_cap) a11y_index_build(ctx, b);
    return b;
}

void a11y_begin(Context* ctx) noexcept {
    auto& ui=*ctx->active_ui;
    if (ui.frame_a11y_actions && ui.frame_a11y_action_count > 0u) {
        for (uint32_t i = 0u; i < ui.frame_a11y_action_count; ++i) {
            std::free(ui.frame_a11y_actions[i].heap_text);
            ui.frame_a11y_actions[i].heap_text = nullptr;
        }
    }
    if(ui.a11y_action_count>0u && ui.a11y_actions && ensure_frame_a11y_actions(&ui)) {
        ui.frame_a11y_action_count=ui.a11y_action_count;
        std::memcpy(ui.frame_a11y_actions,ui.a11y_actions,size_t(ui.a11y_action_count)*sizeof(PendingA11yAction));
        for (uint32_t i = 0u; i < ui.a11y_action_count; ++i) ui.a11y_actions[i].heap_text = nullptr;
    } else {
        if (ui.a11y_actions) {
            for (uint32_t i = 0u; i < ui.a11y_action_count; ++i) {
                std::free(ui.a11y_actions[i].heap_text);
                ui.a11y_actions[i].heap_text = nullptr;
            }
        }
        ui.frame_a11y_action_count=0u;
    }
    ui.a11y_action_count=0;
    for(uint32_t i=0;i<ui.frame_a11y_action_count;++i) {
        auto& act=ui.frame_a11y_actions[i];if(act.consumed || !act.id)continue;
        if (act.scope != ui.modal_scope) { act.consumed = true; continue; }
        if(act.action==A11yAction::Focus) {
            const auto* ws=state_map_find(&ui.states,act.id);
            const uint32_t target=(ws && ws->collapsible_initialized)?id_index(act.id,0xC011u):act.id;
            const auto* tws=(target==act.id)?ws:state_map_find(&ui.states,target);
            if(!ui.modal_scope || target==ui.modal_scope || (tws && tws->focus_scope==ui.modal_scope)){request_focus(target);act.consumed=true;}
        } else if(act.action==A11yAction::ScrollUp || act.action==A11yAction::ScrollDown) {
            WidgetState* ws=state_map_find(&ui.states,act.id);
            if(ws && ws->is_virtual_list && ws->cold &&
               (!ui.modal_scope || act.id==ui.modal_scope || ws->focus_scope==ui.modal_scope))
            {
                const double step=(act.number>0.0f && std::isfinite(act.number))
                    ? static_cast<double>(act.number)
                    : std::fmax(40.0, static_cast<double>(ws->viewport_dim.y) * 0.85);
                const double delta=(act.action==A11yAction::ScrollDown) ? step : -step;
                ws->cold->vscroll_pos_y=clamp_double(ws->cold->vscroll_pos_y + delta, 0.0, ws->cold->vscroll_max_y);
                ws->cold->vscroll_vel_y=0.0;
                if(delta<0.0) {
                    ws->cold->vlist_stuck_bottom=false;
                } else if(ws->cold->vscroll_max_y<=0.5 || ws->cold->vscroll_pos_y>=ws->cold->vscroll_max_y-2.0) {
                    ws->cold->vlist_stuck_bottom=true;
                }
                act.consumed=true;
                request_redraw(ctx);
            }
        }
    }
    ctx->a11y_index=nullptr;ctx->a11y_index_cap=ctx->a11y_index_count=0;
    ctx->a11y_first=ctx->a11y_last=ctx->a11y_parent=nullptr;ctx->a11y_has_patches=false;ctx->a11y_count=0;
    ctx->a11y_deferred_first=ctx->a11y_deferred_last=nullptr;
    ctx->a11y_deferred_patch_first=ctx->a11y_deferred_patch_last=nullptr;
    ctx->a11y_defer_build=false;ctx->a11y_deferred_count=0u;
    const uint32_t root=id_index(id("etch_a11y_window"),ctx->active_window?SDL_GetWindowID(ctx->active_window):0u);
    const char* title=ctx->active_window?SDL_GetWindowTitle(ctx->active_window):nullptr;
    ctx->a11y_parent=a11y_emit(ctx,root,A11yRole::Window,str_cstr(title));
    ctx->a11y_defer_build = !ui.a11y_ever_queried &&
                            ui.frame_a11y_action_count == 0u &&
                            !ui.a11y_announce_dirty &&
                            ctx->claimed_window_count <= 1u &&
                            !os_a11y_provider_active(ctx);
    ctx->a11y_deferred_count = ctx->a11y_count;
}

void a11y_finish_actions(Context* ctx,bool snapshot_updated) noexcept {
    auto& ui=*ctx->active_ui;
    if(ui.frame_a11y_action_count==0u || !ui.frame_a11y_actions){ui.frame_a11y_action_count=0;return;}
    PendingA11yAction kept[WindowUiState::kMaxPendingA11yActions]={};uint32_t keep_count=0;
    for(uint32_t i=0;i<ui.frame_a11y_action_count;++i) {
        auto act=ui.frame_a11y_actions[i];
        bool keep=false;
        if(!act.consumed && act.id && act.scope == ui.modal_scope) {
            bool progress=false;
            for(uint32_t j=0;j<ui.frame_a11y_action_count;++j)
                if(ui.frame_a11y_actions[j].consumed && ui.frame_a11y_actions[j].id==act.id){progress=true;break;}
            bool alive=true;
            if(snapshot_updated) {
                alive=false;
                for(uint32_t k=0;k<ui.a11y_node_count;++k) {
                    const auto& n=ui.a11y_nodes[k];
                    if(n.id==act.id){alive=!(n.state_flags&A11yState_Disabled) && (n.actions_mask&a11y_action_bit(act.action))!=0u;break;}
                }
            }
            if(alive && (progress || act.age==0u) && keep_count<ETCH_COUNTOF(kept)) {
                act.age=static_cast<uint8_t>(progress?0u:1u);
                kept[keep_count++]=act;
                ui.frame_a11y_actions[i].heap_text=nullptr;
                keep=true;
            }
        }
        if(!keep) {
            std::free(ui.frame_a11y_actions[i].heap_text);
            ui.frame_a11y_actions[i].heap_text=nullptr;
        }
    }
    if(keep_count>0u) {
        if(ensure_a11y_actions(&ui)) {
            const uint32_t room=WindowUiState::kMaxPendingA11yActions-keep_count;
            const uint32_t tail=(ui.a11y_action_count<room)?ui.a11y_action_count:room;
            for(uint32_t d=tail;d<ui.a11y_action_count;++d) {
                std::free(ui.a11y_actions[d].heap_text);
                ui.a11y_actions[d].heap_text=nullptr;
            }
            if(tail>0u)std::memmove(ui.a11y_actions+keep_count,ui.a11y_actions,size_t(tail)*sizeof(PendingA11yAction));
            std::memcpy(ui.a11y_actions,kept,size_t(keep_count)*sizeof(PendingA11yAction));
            ui.a11y_action_count=keep_count+tail;
            if(ui.redraw_budget<2u)ui.redraw_budget=2u;
            request_redraw(ctx);
        } else {
            for(uint32_t k=0u;k<keep_count;++k) std::free(kept[k].heap_text);
        }
    }
    ui.frame_a11y_action_count=0;
}

uint32_t a11y_id_slot_count(uint32_t count) noexcept {
    // Small trees fit a bounded scan; larger trees keep only a node offset per slot.
    if (count <= 8u || count > (1u << 30)) return 0u;
    const uint32_t minimum = count + (count + 2u) / 3u; // At most 75% full; always has an empty slot.
    uint32_t capacity = 16u;
    while (capacity < minimum) capacity *= 2u;
    return capacity;
}

static uint32_t a11y_probe_id(A11ySnapshotView view, uint32_t id) noexcept {
    const uint32_t mask = static_cast<uint32_t>(view.id_slots.size() - 1u);
    uint32_t slot = hash_u32(id) & mask;
    while (const uint32_t entry = view.id_slots[slot]) {
        if (view.nodes[entry - 1u].id == id) break;
        slot = (slot + 1u) & mask;
    }
    return slot;
}

void a11y_build_id_slots(std::span<const A11yNode> nodes, std::span<uint32_t> slots) noexcept {
    if (slots.empty()) return;
    std::fill(slots.begin(), slots.end(), 0u);
    const A11ySnapshotView view{nodes, slots};
    for (uint32_t i = 0u; i < nodes.size(); ++i) {
        auto& entry = slots[a11y_probe_id(view, nodes[i].id)];
        if (!entry) entry = i + 1u; // Match the first published node, including ID zero.
    }
}

uint32_t A11ySnapshotView::find_index(uint32_t id) const noexcept {
    if (!id_slots.empty()) return id_slots[a11y_probe_id(*this, id)] - 1u;
    for (uint32_t i = 0u; i < nodes.size(); ++i) {
        if (nodes[i].id == id) return i;
    }
    return UINT32_MAX;
}

bool a11y_commit_snapshot(Context* ctx) noexcept {
    auto& ui=*ctx->active_ui;
    if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);
    layout_flush_deferred_positions(ui.layout);
    ui.a11y_snapshot_dirty = false;
    A11yRefreshPlan plan;
    if (a11y_plan_refresh(*ctx, ui, plan) && a11y_refresh_snapshot(*ctx, ui, plan)) {
        ctx->stats.a11y_node_count = ui.a11y_node_count;
        return true;
    }
    auto* tails=ctx->frame_arena.alloc_uninit<uint32_t>(ctx->a11y_count);if(!tails){return false;}
    const uint32_t slot_count = a11y_id_slot_count(ctx->a11y_count);
    const uint64_t fixed = uint64_t(ctx->a11y_count) * (sizeof(A11yNode) + sizeof(uint32_t)) +
                           uint64_t(slot_count) * sizeof(uint32_t);
    if (fixed > SIZE_MAX) return false;
    size_t bytes = static_cast<size_t>(fixed);
    const auto add_bytes = [&](uint64_t extra) noexcept {
        if (extra > SIZE_MAX - bytes) return false;
        bytes += static_cast<size_t>(extra);
        return true;
    };
    uint32_t range_count = 0u;
    const auto string_bytes = [](const A11yNode& n) noexcept {
        return uint64_t(n.label.length) + n.value_text.length + 2u;
    };
    for (auto* b = ctx->a11y_first; b; b = b->next) {
        if (b->is_cached_range) {
            const auto& range = *reinterpret_cast<const A11yCachedRange*>(b);
            ++range_count;
            if (range.edits) {
                for (uint32_t i = 0u; i < range.meta->a11y_records.size(); ++i) {
                    if (!add_bytes(string_bytes(range.edits[i].node))) return false;
                }
            } else {
                if (!add_bytes(range.meta->a11y_string_bytes)) return false;
            }
        } else {
            if (!add_bytes(string_bytes(b->node))) return false;
        }
    }
    if (range_count && !add_bytes(uint64_t(range_count) * sizeof(A11ySnapshotRange) + alignof(A11ySnapshotRange))) return false;
    if(bytes>ui.a11y_arena.capacity) {
        size_t capacity = ui.a11y_arena.capacity ? ui.a11y_arena.capacity : 8192u;
        while (capacity < bytes) capacity = capacity > SIZE_MAX / 2u ? bytes : capacity * 2u;
        Arena next=arena_create(capacity);if(!next.base){return false;}arena_destroy(&ui.a11y_arena);ui.a11y_arena=next;
    }
    ui.a11y_arena.reset();ui.a11y_nodes=ui.a11y_arena.alloc_uninit<A11yNode>(ctx->a11y_count);ui.a11y_node_count=ctx->a11y_count;
    ui.a11y_parent_indices = ui.a11y_arena.alloc_uninit<uint32_t>(ctx->a11y_count);
    auto slots = std::span(ui.a11y_arena.alloc_uninit<uint32_t>(slot_count), slot_count);
    ui.a11y_snapshot_ranges = ui.a11y_arena.alloc_uninit<A11ySnapshotRange>(range_count);
    ui.a11y_snapshot_range_capacity = range_count;
    ui.a11y_snapshot_reuse = {};
    const uint64_t interaction_bloom = a11y_build_interaction_bloom(ui);
    for(uint32_t i=0;i<ctx->a11y_count;++i)tails[i]=0xFFFFFFFFu;
    const auto publish = [&](uint32_t index, A11yNode node, uint32_t parent) noexcept {
        auto& n = ui.a11y_nodes[index];
        n = node;
        ui.a11y_parent_indices[index] = parent;
        if (parent != UINT32_MAX) {
            n.parent_id = ui.a11y_nodes[parent].id;
            if (tails[parent] == UINT32_MAX) ui.a11y_nodes[parent].first_child_idx = index;
            else ui.a11y_nodes[tails[parent]].next_sibling_idx = index;
            tails[parent] = index;
        } else {
            n.bounds = a11y_viewport_bounds(ui);
        }
        if (interaction_bloom && (interaction_bloom & a11y_bloom_bit(n.id))) {
            n.state_flags |= a11y_interaction_states(ui, n.id);
        } else if (n.id == 0u && ui.focus_id == 0u) {
            n.state_flags |= A11yState_Focused;
        }
        if (ctx->a11y_has_patches) {
            if (const auto* entry = a11y_index(ctx, n.id)) {
                for (auto* p = entry->patches; p; p = p->next) {
                    n.state_flags = (n.state_flags | p->desc.add_states) & ~(p->desc.clear_states & ~A11yState_Password);
                }
            }
        }
    };
    const auto copy_text = [&](A11yNode& node) noexcept {
        node.label = ui.a11y_arena.push_str(node.label.chars, node.label.length);
        node.value_text = ui.a11y_arena.push_str(node.value_text.chars, node.value_text.length);
    };
    uint32_t range_index = 0u;
    for (auto* b = ctx->a11y_first; b; b = b->next) {
        const uint32_t parent = b->parent ? b->parent->index : UINT32_MAX;
        if (b->is_cached_range) {
            const auto& range = *reinterpret_cast<const A11yCachedRange*>(b);
            const SubtreeMeta& meta = *range.meta;
            auto& saved = ui.a11y_snapshot_ranges[range_index++];
            saved = {
                .capture_serial = range.edits ? 0u : meta.a11y_capture_serial,
                .first = b->index,
                .parent = parent,
                .delta = meta.a11y_delta,
            };
            const char* strings = nullptr;
            if (!range.edits) {
                void* copied = ui.a11y_arena.alloc_bytes(meta.a11y_string_bytes, alignof(char));
                std::memcpy(copied, meta.a11y_strings, meta.a11y_string_bytes);
                strings = static_cast<const char*>(copied);
            }
            for (uint32_t i = 0u; i < meta.a11y_records.size(); ++i) {
                const auto& record = meta.a11y_records[i];
                A11yNode node = range.edits ? range.edits[i].node : a11y_cached_node(strings, record);
                if (range.edits) copy_text(node);
                if (!range.edits || !range.edits[i].has_explicit_bounds) {
                    node.bounds.x += meta.a11y_delta.x;
                    node.bounds.y += meta.a11y_delta.y;
                }
                publish(b->index + i, node, record.parent_rel == UINT32_MAX ? parent : b->index + record.parent_rel);
                const A11yIdMask mask = a11y_id_mask(node.id);
                saved.members.low |= mask.low;
                saved.members.high |= mask.high;
                saved.has_interaction_state |= ui.a11y_nodes[b->index + i].state_flags != node.state_flags;
            }
        } else {
            A11yNode node = b->node;
            if (b->parent) node.bounds = a11y_live_bounds(ui, *b);
            copy_text(node);
            publish(b->index, node, parent);
        }
    }
    a11y_build_id_slots({ui.a11y_nodes, ui.a11y_node_count}, slots);
    ui.a11y_id_slots = slots;
    ctx->stats.a11y_node_count=ui.a11y_node_count;
    return true;
}

static bool action_in_scope(WindowUiState& ui, uint32_t id) noexcept {
    if (!ui.modal_scope || ui.modal_scope == id) return true;
    const auto* ws = state_map_find(&ui.states, id);
    if (ws && ws->collapsible_initialized) ws = state_map_find(&ui.states, id_index(id, 0xC011u));
    return ws && ws->focus_scope == ui.modal_scope;
}

static PendingA11yAction* consume_frame_action(uint32_t id, uint32_t mask) noexcept {
    if(!id || !mask)return nullptr;
    auto& ui=*current_context()->active_ui;
    if(ui.frame_a11y_action_count==0u || !ui.frame_a11y_actions)return nullptr;
    if (!action_in_scope(ui, id)) return nullptr;
    for(uint32_t i=0;i<ui.frame_a11y_action_count;++i) {
        auto& act=ui.frame_a11y_actions[i];
        if(!act.consumed && act.scope==ui.modal_scope && act.id==id && (a11y_action_bit(act.action)&mask)!=0u) {
            act.consumed = true;
            return &act;
        }
    }
    return nullptr;
}

bool a11y_take_any(uint32_t id, uint32_t mask, PendingA11yAction* out) noexcept {
    const auto* action = consume_frame_action(id, mask);
    if (action && out) *out = *action;
    return action != nullptr;
}

bool take_a11y_action(uint32_t id, A11yAction kind, float* numeric_value, Str* text_value) noexcept {
    if (!frame_in_progress(current_context()) || kind > A11yAction::ScrollDown) return false;
    const auto* action = consume_frame_action(id, a11y_action_bit(kind));
    if (!action) return false;
    if (numeric_value) *numeric_value = action->number;
    if (text_value) *text_value = {action->heap_text ? action->heap_text : action->text, action->length, false};
    return true;
}

bool a11y_take(uint32_t id,A11yAction action,PendingA11yAction* out) noexcept {
    return a11y_take_any(id,a11y_action_bit(action),out);
}

void a11y_toggle(uint32_t id,bool* open) noexcept {
    PendingA11yAction c={};
    if(a11y_take_any(id,50u,&c))*open=(c.action==A11yAction::Press)?!*open:(c.action==A11yAction::Expand);
}

void a11y_semantic(uint32_t id,A11yRole role,Str label,uint32_t states,uint32_t actions,float value,float lo,float hi,Str value_text) noexcept {
    auto* ctx=current_context();
    auto* entry=a11y_index(ctx,id);
    if(auto* b=entry ? entry->build : nullptr) {
        if (role == A11yRole::Table) actions |= (b->node.actions_mask & (12u | kA11yScrollActionBits));
        b->node.role=role;b->node.label=ctx->frame_arena.push_str(label.chars,label.length);
        if (value_text.chars && value_text.length > 0u) {
            b->node.value_text = ctx->frame_arena.push_str(value_text.chars, value_text.length);
        }
        b->node.state_flags|=states;b->node.actions_mask=actions;b->node.value_num=value;b->node.min_value=lo;b->node.max_value=hi;
        for(auto* p=entry->patches;p;p=p->next)a11y_patch(b->node,p->desc);
        return;
    }
    const bool has_vt = (value_text.chars != nullptr && value_text.length > 0u);
    set_a11y_override({.element_id=id,.role=role,.label=label,.value_text=value_text,.add_states=states,.actions_mask=actions,.has_role=true,.has_label=true,.has_value_text=has_vt,.has_actions_mask=true});
}

void set_a11y_override(const A11yOverrideDesc& desc) noexcept {
    auto* ctx=current_context();if(!ctx || !ctx->in_frame || !desc.element_id || (desc.label.length && !desc.label.chars) || (desc.value_text.length && !desc.value_text.chars))return;
    auto* p=ctx->frame_arena.alloc<A11yPatch>();if(!p)return;p->desc=desc;p->next=nullptr;
    p->desc.label=(desc.label.is_static || !desc.label.length) ? desc.label : ctx->frame_arena.push_str(desc.label.chars,desc.label.length);
    p->desc.value_text=(desc.value_text.is_static || !desc.value_text.length) ? desc.value_text : ctx->frame_arena.push_str(desc.value_text.chars,desc.value_text.length);
    if (ctx->a11y_defer_build) {
        if (ctx->a11y_deferred_patch_last) ctx->a11y_deferred_patch_last->next = p;
        else ctx->a11y_deferred_patch_first = p;
        ctx->a11y_deferred_patch_last = p;
        return;
    }
    auto* entry=a11y_index(ctx,desc.element_id,true);if(!entry)return;
    ctx->a11y_has_patches = true;
    if(entry->tail)entry->tail->next=p;else entry->patches=p;entry->tail=p;
    if(entry->build)a11y_patch(entry->build->node,p->desc);
}
A11ySnapshotView frame_a11y_snapshot(const Context* ctx, SDL_Window* window) noexcept {
    if(!ctx) { ctx=current_context(); }
    if(!ctx) { return {}; }
    auto* ui=const_cast<WindowUiState*>((!window && ctx->headless)?ctx->headless_ui:window_ui(ctx,window));
    if(!ui) { return {}; }
    ui->a11y_ever_queried = true;
    if(ui->a11y_snapshot_dirty && ctx->active_ui == ui && !ctx->in_frame) {
        a11y_commit_snapshot(const_cast<Context*>(ctx));
    }
    return {{ui->a11y_nodes, ui->a11y_node_count}, ui->a11y_id_slots};
}
std::span<const A11yNode> frame_a11y_nodes(const Context* ctx, SDL_Window* window) noexcept {
    return frame_a11y_snapshot(ctx, window).nodes;
}
const A11yNode* find_a11y_node(uint32_t id, const Context* ctx, SDL_Window* window) noexcept {
    const auto snapshot = frame_a11y_snapshot(ctx, window);
    const uint32_t i = snapshot.find_index(id);
    return i == UINT32_MAX ? nullptr : &snapshot.nodes[i];
}
bool perform_a11y_action(uint32_t id,A11yAction action,float number,Str text,Context* ctx,SDL_Window* window) noexcept {
    if(!ctx) { ctx=current_context(); } if(!ctx || !id || static_cast<uint8_t>(action)>static_cast<uint8_t>(A11yAction::ScrollDown) || !std::isfinite(number) || (text.length && !text.chars)) { return false; }
    auto* ui=(!window && ctx->headless)?ctx->headless_ui:window_ui(ctx,window);const auto* n=find_a11y_node(id,ctx,window);
    uint32_t retry_bound = 0u;
    if (ui && ui->frame_a11y_actions) {
        for (uint32_t i = 0u; i < ui->frame_a11y_action_count; ++i) {
            if (!ui->frame_a11y_actions[i].consumed && ui->frame_a11y_actions[i].id != 0u) {
                ++retry_bound;
            }
        }
    }
    if(!ui || !n || !action_in_scope(*ui, id) || (n->state_flags&A11yState_Disabled) || !(n->actions_mask&a11y_action_bit(action)) ||
       (ui->a11y_action_count + retry_bound) >= WindowUiState::kMaxPendingA11yActions ||
       !ensure_a11y_actions(ui) || !ensure_frame_a11y_actions(ui)) return false;
    char* heap_copy = nullptr;
    if (text.length >= sizeof(PendingA11yAction::text)) {
        heap_copy = static_cast<char*>(std::malloc(size_t(text.length) + 1u));
        if (!heap_copy) return false;
        std::memcpy(heap_copy, text.chars, text.length);
        heap_copy[text.length] = '\0';
    }
    auto& c=ui->a11y_actions[ui->a11y_action_count++];c={};c.scope=ui->modal_scope;c.id=id;c.action=action;c.number=number;
    c.length=text.length;
    if (heap_copy) {
        c.heap_text = heap_copy;
    } else if (text.length > 0u) {
        std::memcpy(c.text, text.chars, text.length);
        c.text[text.length] = '\0';
    }
    ui->redraw_budget=2;request_redraw(ctx);wake_up(ctx);
    return true;
}
static void emit_custom_a11y_node(
    uint32_t element_id,
    A11yRole role,
    Str label,
    Str value_text,
    uint32_t state_flags,
    uint32_t actions_mask,
    float value_num, float min_value, float max_value, bool has_range,
    Rect bounds) noexcept
{
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || element_id == 0u ||
        (label.length && !label.chars) || (value_text.length && !value_text.chars))
    {
        return;
    }
    // Rich spans have hitboxes but no focusable layout box. Only opt in when
    // their logical link advertises Focus, once per link rather than per run.
    if (role == A11yRole::Link && (actions_mask & a11y_action_bit(A11yAction::Focus)) &&
        !(state_flags & A11yState_Disabled)) {
        auto& ui = *ctx->active_ui;
        auto* ws = state_map_find(&ui.states, element_id);
        if (ws && ws->is_text_span && !ws->is_selectable_text && reserve_focus(&ui)) {
            ws->is_focusable = true;
            ui.focus_order[ui.focus_count++] = element_id;
            if (ui.modal_needs_focus && focus_scope_contains(ui, ui.modal_scope)) {
                request_focus(element_id);
                ui.modal_needs_focus = false;
            }
        }
    }
    if (ctx->a11y_defer_build) {
        auto* d = ctx->frame_arena.alloc_uninit<DeferredA11yEmit>();
        if (!d) return;
        const LayoutEngine* le = ctx->active_ui ? ctx->active_ui->layout : nullptr;
        d->next = nullptr;
        d->element_id = element_id;
        d->parent_layout_idx = (le && le->open_stack.count > 0u) ? le->open_stack.data[le->open_stack.count - 1u] : 0u;
        d->after_layout_count = le ? le->nodes.count : 1u;
        d->role = role;
        d->label = (label.is_static || label.length == 0u) ? label : ctx->frame_arena.push_str(label.chars, label.length);
        d->value_text = (value_text.is_static || value_text.length == 0u) ? value_text : ctx->frame_arena.push_str(value_text.chars, value_text.length);
        d->state_flags = state_flags;
        d->actions_mask = actions_mask;
        d->value_num = value_num;
        d->min_value = min_value;
        d->max_value = max_value;
        d->has_range = has_range;
        d->bounds = bounds;
        if (ctx->a11y_deferred_last) ctx->a11y_deferred_last->next = d;
        else ctx->a11y_deferred_first = d;
        ctx->a11y_deferred_last = d;
        return;
    }
    a11y_apply_emit_node(ctx, element_id, role, label, value_text, state_flags, actions_mask, value_num, min_value, max_value, has_range, bounds);
}

void emit_a11y_node(uint32_t id, A11yRole role, Str label, Str value_text, uint32_t state_flags,
    uint32_t actions_mask, float value_num, Rect bounds) noexcept {
    emit_custom_a11y_node(id, role, label, value_text, state_flags, actions_mask, value_num, 0, 0, false, bounds);
}

void emit_a11y_range_node(uint32_t id, A11yRole role, Str label, Str value_text, uint32_t state_flags,
    uint32_t actions_mask, float value_num, float min_value, float max_value, Rect bounds) noexcept {
    if (!std::isfinite(min_value) || !std::isfinite(max_value) || !std::isfinite(value_num) ||
        !(min_value <= value_num && value_num <= max_value)) return;
    emit_custom_a11y_node(id, role, label, value_text, state_flags, actions_mask, value_num, min_value, max_value, true, bounds);
}

void announce_a11y(Str message, A11yLiveMode priority, Context* ctx, SDL_Window* window) noexcept {
    if (!ctx) { ctx = current_context(); }
    if (!ctx || !message.chars || message.length == 0u || priority == A11yLiveMode::Off) {
        return;
    }
    if (static_cast<uint8_t>(priority) > static_cast<uint8_t>(A11yLiveMode::Assertive)) {
        priority = A11yLiveMode::Polite;
    }
    WindowUiState* ui = (!window && ctx->headless) ? ensure_headless_ui(ctx) : window_ui(ctx, window);
    if (!ui) {
        return;
    }
    if (ui->a11y_announce_dirty &&
        ui->a11y_announce_priority == A11yLiveMode::Assertive &&
        priority == A11yLiveMode::Polite)
    {
        return;
    }
    const uint32_t max_len = static_cast<uint32_t>(sizeof(ui->a11y_announce_buf) - 1u);
    const uint32_t raw_len = (message.length < max_len) ? message.length : max_len;
    const uint32_t clamped = utf8_clamp_boundary(message.chars, message.length, raw_len);
    if (clamped == 0u) {
        return;
    }
    std::memcpy(ui->a11y_announce_buf, message.chars, clamped);
    ui->a11y_announce_buf[clamped] = '\0';
    ui->a11y_announce_len = clamped;
    ui->a11y_announce_priority = priority;
    ++ui->a11y_announce_seq;
    ui->a11y_announce_dirty = true;
    if (ui->redraw_budget < 2u) {
        ui->redraw_budget = 2u;
    }
    request_redraw(ctx);
}
Str last_a11y_announcement(A11yLiveMode* out_priority, uint64_t* out_seq, const Context* ctx, SDL_Window* window) noexcept {
    if (out_priority) *out_priority = A11yLiveMode::Off;
    if (out_seq) *out_seq = 0u;
    if (!ctx) { ctx = current_context(); }
    if (!ctx) { return {}; }
    const WindowUiState* ui = (!window && ctx->headless) ? ctx->headless_ui : window_ui(ctx, window);
    if (!ui) { return {}; }
    if (out_priority) *out_priority = ui->a11y_announce_priority;
    if (out_seq) *out_seq = ui->a11y_announce_seq;
    return (ui->a11y_announce_len > 0u) ? Str{ui->a11y_announce_buf, ui->a11y_announce_len, false} : Str{};
}
const char* a11y_role_name(A11yRole role) noexcept {
    static constexpr const char* names[]={"None","Window","Group","Region","Toolbar","MenuBar","Menu","MenuItem","TabList","Tab","Dialog","ScrollArea","List","ListItem","Table","Tree","TreeItem","StaticText","Button","Checkbox","Switch","Slider","SpinButton","ProgressBar","ComboBox","TextInput","CodeEditor","Canvas","Tooltip","heading","link","document","math","figure","alert","status","grid","gridcell","Radio","RadioGroup"};
    static_assert(ETCH_COUNTOF(names) == uint32_t(A11yRole::RadioGroup) + 1u);
    const uint32_t i=static_cast<uint32_t>(role);return i<ETCH_COUNTOF(names)?names[i]:"None";
}
} // namespace etch
