// Splits, popovers, docking, tables, trees, menus, and selection.

#include "etch_internal.h"

namespace etch {

SplitResult begin_split(const SplitDesc& desc) noexcept {
    Context* ctx = current_context();
    const float fallback_ratio = clamp_range(desc.default_ratio, 0.02f, 0.98f);
    if (!ctx || !ctx->in_frame || desc.id == 0u || ctx->active_ui->split_depth >= kMaxSplitDepth ||
        !std::isfinite(desc.default_ratio) || !std::isfinite(desc.divider_size_px) || desc.divider_size_px < 0.0f ||
        !std::isfinite(desc.divider_hit_px) || desc.divider_hit_px < 0.0f ||
        !std::isfinite(desc.keyboard_step_px) || desc.keyboard_step_px < 0.0f ||
        !std::isfinite(desc.min_first_px) || !std::isfinite(desc.min_second_px) ||
        desc.min_first_px < 0.0f || desc.min_second_px < 0.0f ||
        !std::isfinite(desc.default_extent_px) || desc.default_extent_px < 0.0f ||
        !std::isfinite(desc.hover_highlight_px) || desc.hover_highlight_px < 0.0f ||
        desc.sizing > SplitSizing::SecondFixedPx) {
        return SplitResult{ .ratio = fallback_ratio, .dragging = false };
    }

    const uint32_t div_id = id_index(desc.id, kSplitDividerTag);
    state_map_get_or_insert(*ctx->active_ui, desc.id);
    WidgetState* ws_div = state_map_get_or_insert(*ctx->active_ui, div_id);
    WidgetState* ws_split = state_map_find(&ctx->active_ui->states, desc.id);
    WidgetCold* sc = ensure_widget_cold(ws_split);
    if (!ws_split || !ws_div || !sc || !ensure_split_stack(ctx->active_ui)) {
        return SplitResult{ .ratio = fallback_ratio, .dragging = false };
    }

    ws_split->is_user_element = true;
    sc->owner_canvas_id = (ctx->active_ui->canvas_depth > 0u)
        ? ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id
        : 0u;
    if (!sc->split_initialized) {
        sc->split_ratio = fallback_ratio;
        sc->split_initialized = true;
    }

    const float div_sz = std::fmax(0.0f, desc.divider_size_px);
    const float total_span = (desc.axis == Axis::Row) ? ws_split->last_box_logical.w : ws_split->last_box_logical.h;
    const float avail = total_span - div_sz;
    const bool dragging_div = (ctx->active_ui->active_id == div_id);
    const bool hovered_div = (ctx->active_ui->active_id == 0u) && pointer_over_id(ctx->active_ui, div_id);
    const bool is_fixed_mode = (desc.sizing != SplitSizing::Ratio);
    const bool is_first = (desc.sizing == SplitSizing::FirstFixedPx);
    const float origin = (desc.axis == Axis::Row) ? ws_split->last_box_logical.x : ws_split->last_box_logical.y;
    const float ptr_axis = (desc.axis == Axis::Row) ? ctx->active_ui->pointer_pos.x : ctx->active_ui->pointer_pos.y;

    float eff_extent = 0.0f;
    float fallback_ext = 0.0f, min_ext = 0.0f, max_ext = 1e6f;
    bool extent_mutated = false;
    if (is_fixed_mode) {
        fallback_ext = (desc.default_extent_px > 0.0f)
            ? desc.default_extent_px
            : ((avail > 1.0f)
                ? (is_first ? (avail * fallback_ratio) : (avail * (1.0f - fallback_ratio)))
                : std::fmax(is_first ? desc.min_first_px : desc.min_second_px, 240.0f));
        if (desc.extent_px) {
            if (!sc->split_extent_initialized) {
                sc->split_extent_px = (std::isfinite(*desc.extent_px) && *desc.extent_px > 0.0f)
                    ? *desc.extent_px : fallback_ext;
                sc->split_extent_initialized = true;
            } else if (std::isfinite(*desc.extent_px)) {
                sc->split_extent_px = *desc.extent_px;
            }
        } else if (!sc->split_extent_initialized) {
            sc->split_extent_px = fallback_ext;
            sc->split_extent_initialized = true;
        }
        min_ext = is_first ? desc.min_first_px : desc.min_second_px;
        if (avail > 1.0f) {
            max_ext = std::fmax(0.0f, avail - (is_first ? desc.min_second_px : desc.min_first_px));
            if (min_ext > max_ext) {
                const float mid = clamp_range(0.5f * (min_ext + max_ext), 0.0f, avail);
                min_ext = max_ext = mid;
            }
        }
    }

    const auto apply_step = [&](float dir, float step_px) noexcept {
        const float delta_px = dir * step_px;
        if (is_fixed_mode) {
            sc->split_extent_px = clamp_range(sc->split_extent_px + (is_first ? delta_px : -delta_px), min_ext, max_ext);
            extent_mutated = true;
        } else {
            sc->split_ratio += (avail > 1.0f) ? (delta_px / avail) : (dir * 0.01f);
        }
        request_redraw(ctx);
    };

    if (ws_div->pressed_this_frame) {
        if (ctx->active_ui->last_mouse_clicks >= 2u) {
            if (is_fixed_mode) {
                sc->split_extent_px = clamp_range(fallback_ext, min_ext, max_ext);
                extent_mutated = true;
            } else {
                sc->split_ratio = fallback_ratio;
            }
            sc->split_grab_offset = 0.0f;
            request_redraw(ctx);
        } else if (avail > 1.0f) {
            const float first_px = is_fixed_mode
                ? (is_first ? clamp_range(sc->split_extent_px, min_ext, max_ext)
                            : (avail - clamp_range(sc->split_extent_px, min_ext, max_ext)))
                : (avail * sc->split_ratio);
            sc->split_grab_offset = ptr_axis - (origin + first_px);
        }
    } else if (dragging_div && ctx->active_ui->prev_pointer_down && avail > 1.0f) {
        const float new_first = (ptr_axis - sc->split_grab_offset) - origin;
        if (is_fixed_mode) {
            sc->split_extent_px = clamp_range(is_first ? new_first : (avail - new_first), min_ext, max_ext);
            extent_mutated = true;
        } else {
            sc->split_ratio = clamp_range(new_first / avail, 0.0f, 1.0f);
        }
        request_redraw(ctx);
    }

    PendingA11yAction action = {};
    while (a11y_take_any(div_id, 140u, &action)) {
        if (action.action == A11yAction::SetValue) {
            if (is_fixed_mode) {
                if (avail > 1.0f) {
                    const float r = clamp_range(action.number, 0.0f, 1.0f);
                    sc->split_extent_px = clamp_range(is_first ? (r * avail) : ((1.0f - r) * avail), min_ext, max_ext);
                }
                extent_mutated = true;
            } else {
                sc->split_ratio = action.number;
            }
            request_redraw(ctx);
        } else {
            apply_step(action.action == A11yAction::Increment ? 1.0f : -1.0f, desc.keyboard_step_px);
        }
    }

    if (focused(div_id) && (is_fixed_mode || avail > 1.0f)) {
        float dir = 0.0f;
        if (key_pressed(desc.axis == Axis::Row ? SDLK_LEFT : SDLK_UP, true)) dir = -1.0f;
        if (key_pressed(desc.axis == Axis::Row ? SDLK_RIGHT : SDLK_DOWN, true)) dir = 1.0f;
        if (dir != 0.0f && desc.keyboard_step_px != 0.0f) apply_step(dir, desc.keyboard_step_px);
        if (key_pressed(SDLK_HOME)) {
            if (is_fixed_mode) { sc->split_extent_px = is_first ? min_ext : max_ext; extent_mutated = true; request_redraw(ctx); }
            else sc->split_ratio = 0.0f;
        }
        if (key_pressed(SDLK_END)) {
            if (is_fixed_mode) { sc->split_extent_px = is_first ? max_ext : min_ext; extent_mutated = true; request_redraw(ctx); }
            else sc->split_ratio = 1.0f;
        }
    }

    if (is_fixed_mode) {
        eff_extent = clamp_range(sc->split_extent_px, min_ext, max_ext);
        if (desc.extent_px && (extent_mutated || !std::isfinite(*desc.extent_px) || *desc.extent_px <= 0.0f)) {
            *desc.extent_px = sc->split_extent_px;
        }
        if (avail > 1.0f) {
            sc->split_ratio = clamp_range(is_first ? (eff_extent / avail) : ((avail - eff_extent) / avail), 0.0f, 1.0f);
        }
    } else if (avail > 1.0f) {
        float min_r = desc.min_first_px / avail;
        float max_r = 1.0f - (desc.min_second_px / avail);
        if (min_r > max_r) {
            min_r = max_r = 0.5f * (min_r + max_r);
        }
        sc->split_ratio = clamp_range(sc->split_ratio, clamp_range(min_r, 0.0f, 1.0f), clamp_range(max_r, 0.0f, 1.0f));
    } else {
        sc->split_ratio = clamp_range(sc->split_ratio, 0.02f, 0.98f);
    }

    if (dragging_div || hovered_div) {
        ctx->active_ui->desired_cursor = (desc.axis == Axis::Row) ? Cursor::ResizeEW : Cursor::ResizeNS;
    }

    advance_feedback(ctx, ws_div->hover_t, ws_div->hover_vel, (hovered_div || dragging_div) ? 1.0f : 0.0f, SpringSpec::snappy());
    advance_feedback(ctx, ws_div->press_t, ws_div->press_vel, dragging_div ? 1.0f : 0.0f, SpringSpec::snappy());

    const Theme& thm = active_theme(ctx);
    const float ratio = sc->split_ratio;
    const Color grip_idle = resolve_theme_color(desc.grip_color, thm.scrollbar_thumb);
    const Color grip_hover = desc.grip_color.is_theme_auto()
        ? thm.divider_thumb_hover
        : Color::lerp_oklab(grip_idle, thm.text_primary, 0.35f);
    const Color grip_active = desc.grip_color.is_theme_auto()
        ? thm.text_primary
        : thm.accent;
    ctx->active_ui->split_stack[ctx->active_ui->split_depth++] = SplitStackEntry{
        .id = desc.id,
        .axis = desc.axis,
        .sizing = desc.sizing,
        .ratio = ratio,
        .extent_px = eff_extent,
        .divider_size_px = div_sz,
        .divider_hit_px = std::fmax(div_sz, desc.divider_hit_px),
        .min_first_px = desc.min_first_px,
        .min_second_px = desc.min_second_px,
        .divider_color = resolve_theme_color(desc.divider_color, thm.border_subtle),
        .divider_hover_color = resolve_theme_color(desc.divider_hover_color, thm.divider_hover),
        .divider_active_color = resolve_theme_color(desc.divider_active_color, thm.accent),
        .grip_hover_color = grip_hover,
        .grip_idle_color = grip_idle,
        .grip_active_color = grip_active,
        .show_grip = desc.show_grip,
        .hover_highlight_px = desc.hover_highlight_px,
        .hover_t = clamp_range(ws_div->hover_t, 0.0f, 1.0f),
        .active_t = clamp_range(ws_div->press_t, 0.0f, 1.0f),
        .in_second = false,
    };

    begin_box(BoxDesc{
        .id = desc.id,
        .axis = desc.axis,
        .width = desc.width,
        .height = desc.height,
    });

    if (desc.sizing == SplitSizing::Ratio) {
        if (LayoutNode* open_n = layout_engine_open_node(ctx->active_ui->layout)) {
            if (LayoutNodeCold* oc = layout_ensure_cold(ctx->active_ui->layout, *open_n)) {
                oc->percent_after_fixed = true;
                oc->percent_min_first = desc.min_first_px;
                oc->percent_min_second = desc.min_second_px;
            }
        }
    }
    const Sizing first_primary = (desc.sizing == SplitSizing::Ratio)
        ? Sizing::percent(ratio)
        : ((desc.sizing == SplitSizing::FirstFixedPx) ? Sizing::fixed(eff_extent) : Sizing::grow());
    begin_box(BoxDesc{
        .axis = Axis::Col,
        .width = (desc.axis == Axis::Row) ? first_primary : Sizing::grow(),
        .height = (desc.axis == Axis::Col) ? first_primary : Sizing::grow(),
        .clip_children = true,
    });
    begin_box(BoxDesc{
        .axis = Axis::Col,
        .width = Sizing::percent(1.0f),
        .height = Sizing::percent(1.0f),
    });

    return SplitResult{ .ratio = ratio, .dragging = dragging_div };
}

void split_second() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->split_depth == 0u) {
        return;
    }
    SplitStackEntry& se = ctx->active_ui->split_stack[ctx->active_ui->split_depth - 1u];
    if (se.in_second) {
        return;
    }
    end_box();
    end_box();

    const uint32_t div_id = id_index(se.id, kSplitDividerTag);
    const Color hover_div_col = (se.hover_t > 0.001f)
        ? Color::lerp_oklab(se.divider_color, se.divider_hover_color, se.hover_t)
        : se.divider_color;
    const Color div_col = (se.active_t > 0.001f)
        ? Color::lerp_oklab(hover_div_col, se.divider_active_color, se.active_t)
        : hover_div_col;
    const Color hover_grip_col = (se.hover_t > 0.001f)
        ? Color::lerp_oklab(se.grip_idle_color, se.grip_hover_color, se.hover_t)
        : se.grip_idle_color;
    const Color grip_col = (se.active_t > 0.001f)
        ? Color::lerp_oklab(hover_grip_col, se.grip_active_color, se.active_t)
        : hover_grip_col;

    begin_box(BoxDesc{
        .axis = se.axis,
        .width = (se.axis == Axis::Row) ? Sizing::fixed(se.divider_size_px) : Sizing::grow(),
        .height = (se.axis == Axis::Col) ? Sizing::fixed(se.divider_size_px) : Sizing::grow(),
        .align_x = AlignX::Center,
        .align_y = AlignY::Center,
        .background = (se.divider_size_px > 0.0f) ? div_col : Color{},
    });
    begin_box({.id=div_id,.width=se.axis==Axis::Row ? Sizing::fixed(se.divider_hit_px) : Sizing::grow(),
        .height=se.axis==Axis::Col ? Sizing::fixed(se.divider_hit_px) : Sizing::grow(),.focusable=true,
        .attach_to=AttachTo::Parent,.anchor_element=Anchor::Center,.anchor_parent=Anchor::Center,.z_index=2,.clip_to_parent=false});
    if (se.hover_highlight_px > 0.0f && (se.hover_t > 0.001f || se.active_t > 0.001f)) {
        struct SplitHighlightData {
            Axis axis;
            float thickness;
            Color color;
        };
        if (auto* hd = ctx->frame_arena.alloc<SplitHighlightData>()) {
            const float alpha_t = clamp_range(std::fmax(se.hover_t, se.active_t), 0.0f, 1.0f);
            Color hc = (se.active_t > 0.001f)
                ? Color::lerp_oklab(se.divider_hover_color, se.divider_active_color, se.active_t)
                : se.divider_hover_color;
            hc.a = static_cast<uint8_t>(std::round(static_cast<float>(hc.a) * alpha_t));
            *hd = SplitHighlightData{ se.axis, se.hover_highlight_px, hc };
            draw_after_layout([](Rect local, void* ud) noexcept {
                const auto& h = *static_cast<const SplitHighlightData*>(ud);
                const Rect bar = (h.axis == Axis::Row)
                    ? Rect{ 0.5f * (local.w - h.thickness), 0.0f, h.thickness, local.h }
                    : Rect{ 0.0f, 0.5f * (local.h - h.thickness), local.w, h.thickness };
                draw_rect({ .rect = bar, .fill = h.color });
            }, hd);
        }
    }
    end_box();
    a11y_semantic(div_id,A11yRole::Slider,str_lit("Pane divider"),0,141u,se.ratio,0,1);
    if (se.show_grip && se.divider_size_px >= 2.0f) {
        box(BoxDesc{
            .width = Sizing::fixed((se.axis == Axis::Row) ? std::fmin(2.0f,se.divider_size_px) : 28.0f),
            .height = Sizing::fixed((se.axis == Axis::Col) ? std::fmin(2.0f,se.divider_size_px) : 28.0f),
            .background = grip_col,
            .radius = Corners::all(1.0f),
        });
    }
    end_box();

    const Sizing second_primary = (se.sizing == SplitSizing::SecondFixedPx)
        ? Sizing::fixed(se.extent_px)
        : Sizing::grow();
    begin_box(BoxDesc{
        .axis = Axis::Col,
        .width = (se.axis == Axis::Row) ? second_primary : Sizing::grow(),
        .height = (se.axis == Axis::Col) ? second_primary : Sizing::grow(),
        .clip_children = true,
    });
    begin_box(BoxDesc{
        .axis = Axis::Col,
        .width = Sizing::percent(1.0f),
        .height = Sizing::percent(1.0f),
    });
    se.in_second = true;
}

void end_split() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->split_depth == 0u) {
        return;
    }
    --ctx->active_ui->split_depth;
    end_box();
    end_box();
    end_box();
}

float split_ratio(uint32_t split_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || split_id == 0u) {
        return 0.5f;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, split_id);
    return (ws && ws->cold && ws->cold->split_initialized) ? ws->cold->split_ratio : 0.5f;
}

void set_split_ratio(uint32_t split_id, float ratio) noexcept {
    Context* ctx = current_context();
    if (!ctx || split_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, split_id)) {
        ws->is_user_element = true;
        if (WidgetCold* sc = ensure_widget_cold(ws)) {
            sc->split_initialized = true;
            sc->split_ratio = clamp_range(ratio, 0.02f, 0.98f);
        }
        request_redraw(ctx);
    }
}

VarVirtualListCache* find_vlist(WindowUiState* ui, uint32_t id) noexcept {
    for (uint32_t i = 0; i < ui->vlist_count; ++i) if (ui->vlists[i].list_id == id) return &ui->vlists[i];
    return nullptr;
}

namespace {
void fenwick_add(VarVirtualListCache* c, uint32_t chunk, double delta) noexcept {
    for (uint32_t i = chunk + 1; i <= c->chunk_count; i += i & (0u-i)) c->fenwick[i] += delta;
    c->total_stride_sum += delta;
}
double fenwick_prefix(const VarVirtualListCache* c, uint32_t count) noexcept {
    double v = 0; for (uint32_t i = count; i; i -= i & (0u-i)) v += c->fenwick[i]; return v;
}
void reset_vlist_heights(VarVirtualListCache* c) noexcept {
    for (uint32_t i = 0; i < c->chunk_count; ++i) { std::free(c->chunks[i]); c->chunks[i] = nullptr; }
    std::memset(c->fenwick, 0, (size_t(c->chunk_count)+1)*sizeof(double)); c->total_stride_sum = 0;
    for (uint32_t i = 0; i < c->chunk_count; ++i) {
        uint32_t count = c->item_count - i*kVarListChunkSize; if (count > kVarListChunkSize) count = kVarListChunkSize;
        fenwick_add(c,i,double(count)*(double(c->default_height)+c->gap_px));
    }
}
void remeasure_vlist_dirty_chunks(VarVirtualListCache* c) noexcept {
    if (!c || !c->dirty) {
        return;
    }
    if (c->measure_fn || c->c_measure_fn) {
        for (uint32_t chunk = 0; chunk < c->chunk_count; ++chunk) {
            if (!c->chunks[chunk]) continue;
            const uint32_t first = chunk * kVarListChunkSize;
            const uint32_t end = first + std::min(c->item_count - first, kVarListChunkSize);
            double delta = 0.0;
            for (uint32_t row = first; row < end; ++row) {
                float measured = c->measure_fn
                    ? c->measure_fn(row, c->measure_user_data)
                    : c->c_measure_fn(row, c->measure_user_data);
                measured = std::isfinite(measured)
                    ? (c->uncapped_heights ? std::fmax(measured, 1.0f) : clamp_range(measured, 1.0f, 16384.0f))
                    : c->default_height;
                const float old = c->chunks[chunk][row % kVarListChunkSize];
                c->chunks[chunk][row % kVarListChunkSize] = measured;
                delta += double(measured) - double(old);
            }
            fenwick_add(c, chunk, delta);
        }
    } else {
        reset_vlist_heights(c);
    }
    c->dirty = false;
}
VarVirtualListCache* prepare_vlist_raw(
    WindowUiState* ui,
    uint32_t list_id,
    uint32_t item_count,
    float h,
    float gap,
    VirtualItemHeightFn measure_fn,
    void* user_data,
    bool uncapped = false,
    EtchCVirtualItemHeightFn c_measure_fn = nullptr) noexcept
{
    auto* c = find_vlist(ui, list_id);
    if (!c) {
        for (uint32_t i = 0; i < ui->vlist_count; ++i) if (ui->vlists[i].list_id == 0) { c = &ui->vlists[i]; break; }
    }
    if (!c) {
        if (ui->vlist_count == ui->vlist_cap) {
            uint32_t cap = ui->vlist_cap ? ui->vlist_cap * 2 : 4;
            void* mem = std::realloc(ui->vlists, size_t(cap) * sizeof(VarVirtualListCache)); if (!mem) return nullptr;
            ui->vlists = static_cast<VarVirtualListCache*>(mem); ui->vlist_cap = cap;
        }
        c = &ui->vlists[ui->vlist_count++]; *c = {};
    }
    if (!uncapped && c->list_id != 0 && c->item_count != item_count && c->default_height == h && c->gap_px == gap && c->measure_fn == measure_fn && c->c_measure_fn == c_measure_fn && c->measure_user_data == user_data && c->uncapped_heights == uncapped) {
        const uint32_t count = item_count / 256 + (item_count % 256 != 0);
        auto** chunks = c->chunks;
        auto* tree = c->fenwick;
        if (count != c->chunk_count) {
            chunks = static_cast<float**>(std::calloc(count ? count : 1, sizeof(float*)));
            tree = static_cast<double*>(std::calloc(size_t(count) + 1, sizeof(double)));
            if (!chunks || !tree) { std::free(chunks); std::free(tree); return nullptr; }
            for (uint32_t i = 0; i < c->chunk_count; ++i) {
                if (i < count) chunks[i] = c->chunks[i]; else std::free(c->chunks[i]);
            }
            std::free(c->chunks); std::free(c->fenwick);
        } else std::memset(tree, 0, (size_t(count) + 1) * sizeof(double));
        const uint32_t old_count = c->item_count;
        c->chunks = chunks; c->fenwick = tree; c->chunk_count = count; c->item_count = item_count; c->total_stride_sum = 0;
        for (uint32_t chunk = 0; chunk < count; ++chunk) {
            const uint32_t first = chunk * kVarListChunkSize;
            const uint32_t end = first + std::min(item_count - first, kVarListChunkSize);
            double sum = chunks[chunk] ? 0 : double(end - first) * (double(h) + gap);
            for (uint32_t row = first; chunks[chunk] && row < end; ++row) {
                float height = h;
                if (row >= old_count) {
                    height = measure_fn ? measure_fn(row, user_data) : (c_measure_fn ? c_measure_fn(row, user_data) : h);
                    height = std::isfinite(height) ? clamp_range(height, 1.0f, 16384.0f) : h;
                    chunks[chunk][row % 256] = height;
                } else height = chunks[chunk][row % 256];
                sum += double(height) + gap;
            }
            fenwick_add(c, chunk, sum);
        }
    }
    if (c->list_id == 0 || c->item_count != item_count || c->default_height != h || c->gap_px != gap || c->measure_fn != measure_fn || c->c_measure_fn != c_measure_fn || c->measure_user_data != user_data || c->uncapped_heights != uncapped) {
        free_vlist(c); c->list_id = list_id; c->item_count = item_count; c->chunk_count = item_count / 256 + (item_count % 256 != 0);
        c->default_height = h; c->gap_px = gap; c->measure_fn = measure_fn; c->c_measure_fn = c_measure_fn; c->measure_user_data = user_data; c->uncapped_heights = uncapped;
        c->chunks = static_cast<float**>(std::calloc(c->chunk_count ? c->chunk_count : 1, sizeof(float*)));
        c->fenwick = static_cast<double*>(std::calloc(size_t(c->chunk_count) + 1, sizeof(double)));
        if (!c->chunks || !c->fenwick) { std::free(c->chunks); std::free(c->fenwick); *c = {}; return nullptr; }
        reset_vlist_heights(c);
    }
    remeasure_vlist_dirty_chunks(c);
    return c;
}
VarVirtualListCache* prepare_vlist(
    WindowUiState* ui,
    const VirtualListDesc& d,
    float h,
    float gap,
    EtchCVirtualItemHeightFn c_measure_fn = nullptr) noexcept
{
    return prepare_vlist_raw(ui, d.id, d.item_count, h, gap, d.measure_height_fn, d.measure_user_data, false, c_measure_fn);
}
bool vlist_ensure_chunk(VarVirtualListCache* c, uint32_t chunk) noexcept {
    if (c->chunks[chunk]) return true;
    auto* heights = static_cast<float*>(std::malloc(256*sizeof(float))); if (!heights) return false;
    uint32_t count = c->item_count - chunk*256; if (count > 256) count = 256;
    double delta = 0;
    for (uint32_t i = 0; i < count; ++i) {
        float h = c->measure_fn
            ? c->measure_fn(chunk*256+i,c->measure_user_data)
            : (c->c_measure_fn ? c->c_measure_fn(chunk*256+i,c->measure_user_data) : c->default_height);
        h = std::isfinite(h) ? (c->uncapped_heights ? std::fmax(h, 1.0f) : clamp_range(h, 1.0f, 16384.0f)) : c->default_height;
        heights[i] = h; delta += double(h)-c->default_height;
    }
    c->chunks[chunk] = heights; fenwick_add(c,chunk,delta); return true;
}
} // namespace

float vlist_height(VarVirtualListCache* c, uint32_t row) noexcept {
    return vlist_ensure_chunk(c,row/256) ? c->chunks[row/256][row%256] : c->default_height;
}

namespace {
// Read the current estimates without materializing any sparse chunks.
double vlist_current_row_top(const VarVirtualListCache* c, uint32_t row) noexcept {
    if (row >= c->item_count) return c->total_stride_sum;
    const uint32_t chunk = row / 256;
    double y = fenwick_prefix(c, chunk);
    for (uint32_t i = chunk * 256; i < row; ++i)
        y += double(c->chunks[chunk] ? c->chunks[chunk][i % 256] : c->default_height) + c->gap_px;
    return y;
}
double vlist_row_top(VarVirtualListCache* c, uint32_t row) noexcept {
    if (row == c->item_count) return c->total_stride_sum;
    vlist_height(c,row);
    double y = fenwick_prefix(c,row/256);
    for (uint32_t i = row/256*256; i < row; ++i) y += double(vlist_height(c,i))+c->gap_px;
    return y;
}
uint32_t vlist_find_first_at_y(VarVirtualListCache* c, double y) noexcept {
    if (!c || c->item_count == 0u || c->chunk_count == 0u) return 0u;
    uint32_t chunk = 0;
    double prefix = 0;
    for (;;) {
        chunk = 0; prefix = 0; uint32_t bit = 1;
        while (bit <= c->chunk_count/2) bit *= 2;
        for (; bit; bit >>= 1) { uint32_t next = chunk+bit; if (next <= c->chunk_count && prefix+c->fenwick[next] <= y) { chunk = next; prefix += c->fenwick[next]; } }
        if (chunk == c->chunk_count) return c->item_count-1;
        if (c->chunks[chunk] || !vlist_ensure_chunk(c,chunk)) break;
    }
    uint32_t row = chunk * kVarListChunkSize;
    const uint32_t end = row + std::min(c->item_count - row, kVarListChunkSize);
    vlist_height(c,row);
    while (row+1 < end && prefix+double(vlist_height(c,row))+c->gap_px <= y) { prefix += double(vlist_height(c,row))+c->gap_px; ++row; }
    return row;
}
} // namespace

void update_vlist_height(Context* ctx, VarVirtualListCache* c, uint32_t row, float h) noexcept {
    auto* ws = state_map_find(&ctx->active_ui->states,c->list_id);
    const double anchor_before = (ws && c->last_anchor_row < c->item_count) ? vlist_current_row_top(c, c->last_anchor_row) : 0.0;
    const double previous_total = c->total_stride_sum;
    float old = vlist_height(c,row); if (!c->chunks[row/256]) return;
    const double measured_delta = c->total_stride_sum-previous_total;
    double delta = double(h)-old; c->chunks[row/256][row%256] = h; fenwick_add(c,row/256,delta);
    if (WidgetCold* vc = ensure_widget_cold(ws)) {
        vc->vscroll_total_h += measured_delta+delta; vc->vscroll_max_y = vc->vscroll_total_h > ws->viewport_dim.y ? vc->vscroll_total_h-ws->viewport_dim.y : 0;
        if (vc->vlist_stick_initialized && vc->vlist_stuck_bottom)
            vc->vscroll_pos_y = vc->vscroll_max_y;
        else if (row < c->last_anchor_row && vc->vscroll_pos_y > 0.0 && c->last_anchor_row < c->item_count)
            vc->vscroll_pos_y = clamp_double(vc->vscroll_pos_y + (vlist_current_row_top(c, c->last_anchor_row) - anchor_before), 0.0, vc->vscroll_max_y);
    }
}

namespace {
void sync_vlist_scroll_bounds(Context* ctx, VarVirtualListCache* c, double previous_total) noexcept {
    if (auto* ws = state_map_find(&ctx->active_ui->states, c->list_id)) {
        if (WidgetCold* vc = ensure_widget_cold(ws)) {
            vc->vscroll_total_h += c->total_stride_sum - previous_total;
            vc->vscroll_max_y = std::fmax(vc->vscroll_total_h - ws->viewport_dim.y, 0.0);
            vc->vscroll_pos_y = (vc->vlist_stick_initialized && vc->vlist_stuck_bottom)
                ? vc->vscroll_max_y
                : clamp_double(vc->vscroll_pos_y, 0.0, vc->vscroll_max_y);
        }
    }
}
void apply_vlist_scroll_to_row(
    Context* ctx,
    WidgetState* ws,
    VarVirtualListCache* cache,
    uint32_t row_index,
    float item_height_px,
    AlignY align,
    double known_view_h) noexcept
{
    WidgetCold* vc = ensure_widget_cold(ws);
    if (!vc) return;
    const double previous_total = cache ? cache->total_stride_sum : 0.0;
    if (cache && cache->dirty) {
        remeasure_vlist_dirty_chunks(cache);
    }
    if (cache && cache->item_count == 0u) {
        return;
    }
    if (cache && row_index >= cache->item_count) {
        row_index = cache->item_count - 1u;
    }
    const uint32_t target_chunk = row_index / kVarListChunkSize;
    if (cache && (cache->measure_fn || cache->c_measure_fn)) {
        if (target_chunk <= 64u) {
            for (uint32_t ch = 0u; ch <= target_chunk; ++ch) {
                vlist_ensure_chunk(cache, ch);
            }
        } else {
            vlist_ensure_chunk(cache, target_chunk);
        }
    }
    const float item_h = cache
        ? vlist_height(cache, row_index)
        : (std::isfinite(item_height_px) && item_height_px > 1.0f ? item_height_px : 1.0f);
    const double stride = (vc->vlist_stride >= item_h)
        ? static_cast<double>(vc->vlist_stride)
        : static_cast<double>(item_h);
    const double view_h = (known_view_h > 1.0)
        ? known_view_h
        : ((ws->viewport_dim.y > 1.0f)
            ? static_cast<double>(ws->viewport_dim.y)
            : (static_cast<double>(ctx->active_ui->viewport_h) / static_cast<double>(ctx->active_ui->dpi_scale)));
    const double pad_top = static_cast<double>(vc->vlist_pad_top);
    const double pad_v = pad_top + static_cast<double>(vc->vlist_pad_bottom);
    const bool fits_padded = view_h > pad_v;
    const double inner_h = fits_padded ? (view_h - pad_v) : view_h;
    const auto compute_target = [&]() noexcept -> double {
        double y = cache ? vlist_row_top(cache, row_index) : static_cast<double>(row_index) * stride;
        if (!fits_padded) y += pad_top;
        if (align == AlignY::Center) {
            y -= 0.5 * (inner_h - static_cast<double>(item_h));
        } else if (align == AlignY::Bottom) {
            y -= (inner_h - static_cast<double>(item_h));
        }
        return y;
    };
    double target_y = compute_target();
    if (cache && (cache->measure_fn || cache->c_measure_fn) && target_chunk > 64u &&
        (align != AlignY::Top || pad_top > 0.0 || !fits_padded)) {
        const uint32_t min_chunk = target_chunk - 64u;
        double vis_top = (target_y > pad_top) ? (target_y - pad_top) : 0.0;
        uint32_t ch = target_chunk;
        while (ch > min_chunk && fenwick_prefix(cache, ch) > vis_top) {
            --ch;
            if (!cache->chunks[ch]) {
                vlist_ensure_chunk(cache, ch);
                target_y = compute_target();
                vis_top = (target_y > pad_top) ? (target_y - pad_top) : 0.0;
            }
        }
    }
    if (cache) {
        vc->vscroll_total_h += cache->total_stride_sum - previous_total;
        vc->vscroll_max_y = (vc->vscroll_total_h > view_h) ? (vc->vscroll_total_h - view_h) : 0.0;
    }
    if (target_y < 0.0) {
        target_y = 0.0;
    }
    if ((cache || vc->vscroll_total_h > 0.0) && target_y > vc->vscroll_max_y) {
        target_y = vc->vscroll_max_y;
    }
    vc->vscroll_pos_y = target_y;
    vc->vscroll_vel_y = 0.0;
}
} // namespace

// Shared sparse Fenwick list helpers used by both virtual lists and wrapped code editors.
VarVirtualListCache* editor_vlist_find(WindowUiState* ui, uint32_t id) noexcept { return find_vlist(ui, id); }
VarVirtualListCache* editor_vlist_prepare(WindowUiState* ui, uint32_t id, uint32_t count, float h, VirtualItemHeightFn fn, void* ud) noexcept {
    if (auto* existing = find_vlist(ui, id)) {
        existing->measure_user_data = ud;
    }
    return prepare_vlist_raw(ui, id, count, h, 0.0f, fn, ud, true);
}
void editor_vlist_free(VarVirtualListCache* c) noexcept { free_vlist(c); }
void editor_vlist_reset(VarVirtualListCache* c) noexcept { if (c) reset_vlist_heights(c); }
float editor_vlist_height(VarVirtualListCache* c, uint32_t row) noexcept { return vlist_height(c, row); }
double editor_vlist_row_top(VarVirtualListCache* c, uint32_t row) noexcept { return vlist_row_top(c, row); }
double editor_vlist_current_row_top(const VarVirtualListCache* c, uint32_t row) noexcept { return vlist_current_row_top(c, row); }
float editor_vlist_current_height(const VarVirtualListCache* c, uint32_t row) noexcept {
    if (!c || row >= c->item_count) return c ? c->default_height : 20.0f;
    const uint32_t chunk = row / kVarListChunkSize;
    return (c->chunks && c->chunks[chunk]) ? c->chunks[chunk][row % kVarListChunkSize] : c->default_height;
}
uint32_t editor_vlist_find_first_at_y(VarVirtualListCache* c, double y) noexcept { return vlist_find_first_at_y(c, y); }
void vlist_set_row_height_direct(VarVirtualListCache* c, uint32_t row, float h) noexcept {
    if (!c || row >= c->item_count || !c->chunks) return;
    const float clamped = std::isfinite(h) ? (c->uncapped_heights ? std::fmax(h, 1.0f) : clamp_range(h, 1.0f, 16384.0f)) : c->default_height;
    if (!c->chunks[row / kVarListChunkSize] && !vlist_ensure_chunk(c, row / kVarListChunkSize)) return;
    const float old = c->chunks[row / kVarListChunkSize][row % kVarListChunkSize];
    if (std::fabs(clamped - old) <= 0.01f) return;
    c->chunks[row / kVarListChunkSize][row % kVarListChunkSize] = clamped;
    fenwick_add(c, row / kVarListChunkSize, double(clamped) - double(old));
}
bool editor_vlist_splice(VarVirtualListCache* c, uint32_t edit_line, uint32_t old_span, uint32_t new_span) noexcept {
    if (!c || !c->chunks || !c->fenwick || old_span == 0u || new_span == 0u || edit_line + old_span > c->item_count) {
        return false;
    }
    const uint32_t old_count = c->item_count;
    const uint32_t new_count = old_count - old_span + new_span;
    if (new_count == 0u) return false;
    const uint32_t old_chunk_count = c->chunk_count;
    const uint32_t new_chunk_count = new_count / kVarListChunkSize + (new_count % kVarListChunkSize != 0u ? 1u : 0u);
    const uint32_t edit_chunk = edit_line / kVarListChunkSize;
    const int64_t delta = static_cast<int64_t>(new_span) - static_cast<int64_t>(old_span);

    auto** new_chunks = static_cast<float**>(std::calloc(new_chunk_count ? new_chunk_count : 1u, sizeof(float*)));
    auto* new_fenwick = static_cast<double*>(std::calloc(size_t(new_chunk_count) + 1u, sizeof(double)));
    if (!new_chunks || !new_fenwick) {
        std::free(new_chunks);
        std::free(new_fenwick);
        return false;
    }
    const auto measure_one = [&](uint32_t row) noexcept -> float {
        float h = c->measure_fn
            ? c->measure_fn(row, c->measure_user_data)
            : (c->c_measure_fn ? c->c_measure_fn(row, c->measure_user_data) : c->default_height);
        return std::isfinite(h) ? (c->uncapped_heights ? std::fmax(h, 1.0f) : clamp_range(h, 1.0f, 16384.0f)) : c->default_height;
    };
    for (uint32_t ch = 0u; ch < edit_chunk && ch < new_chunk_count; ++ch) {
        new_chunks[ch] = c->chunks[ch];
    }
    const uint32_t edit_end_new = edit_line + new_span;
    for (uint32_t ch = edit_chunk; ch < new_chunk_count; ++ch) {
        const uint32_t row_start = ch * kVarListChunkSize;
        const uint32_t row_end = row_start + std::min(new_count - row_start, kVarListChunkSize);
        const bool overlaps_edit = (row_start < edit_end_new) && (row_end > edit_line);
        bool had_chunk = (row_start < edit_line) && (ch < old_chunk_count) && (c->chunks[ch] != nullptr);
        if (!had_chunk && row_end > edit_end_new) {
            const uint32_t tail_first = std::max(row_start, edit_end_new);
            const uint32_t old_first_ch = static_cast<uint32_t>(static_cast<int64_t>(tail_first) - delta) / kVarListChunkSize;
            const uint32_t old_last_ch = static_cast<uint32_t>(static_cast<int64_t>(row_end - 1u) - delta) / kVarListChunkSize;
            for (uint32_t oc = old_first_ch; oc <= old_last_ch && oc < old_chunk_count; ++oc) {
                if (c->chunks[oc] != nullptr) {
                    had_chunk = true;
                    break;
                }
            }
        }
        if (!overlaps_edit && !had_chunk) {
            continue;
        }
        auto* heights = static_cast<float*>(std::malloc(kVarListChunkSize * sizeof(float)));
        if (!heights) {
            for (uint32_t j = edit_chunk; j < ch; ++j) std::free(new_chunks[j]);
            std::free(new_chunks);
            std::free(new_fenwick);
            return false;
        }
        for (uint32_t row = row_start; row < row_end; ++row) {
            float h = c->default_height;
            if (row < edit_line) {
                const uint32_t oc = row / kVarListChunkSize;
                h = (oc < old_chunk_count && c->chunks[oc]) ? c->chunks[oc][row % kVarListChunkSize] : measure_one(row);
            } else if (row < edit_end_new) {
                h = measure_one(row);
            } else {
                const uint32_t old_row = static_cast<uint32_t>(static_cast<int64_t>(row) - delta);
                const uint32_t oc = old_row / kVarListChunkSize;
                h = (oc < old_chunk_count && c->chunks[oc]) ? c->chunks[oc][old_row % kVarListChunkSize] : measure_one(row);
            }
            heights[row - row_start] = h;
        }
        new_chunks[ch] = heights;
    }
    for (uint32_t ch = edit_chunk; ch < old_chunk_count; ++ch) {
        std::free(c->chunks[ch]);
    }
    std::free(c->chunks);
    std::free(c->fenwick);
    c->chunks = new_chunks;
    c->fenwick = new_fenwick;
    c->item_count = new_count;
    c->chunk_count = new_chunk_count;
    c->total_stride_sum = 0.0;
    for (uint32_t ch = 0u; ch < new_chunk_count; ++ch) {
        const uint32_t row_start = ch * kVarListChunkSize;
        const uint32_t row_end = row_start + std::min(new_count - row_start, kVarListChunkSize);
        double sum = 0.0;
        if (new_chunks[ch]) {
            for (uint32_t i = 0u; i < row_end - row_start; ++i) {
                sum += double(new_chunks[ch][i]) + c->gap_px;
            }
        } else {
            sum = double(row_end - row_start) * (double(c->default_height) + c->gap_px);
        }
        fenwick_add(c, ch, sum);
    }
    return true;
}

void virtual_list_set_item_height(uint32_t id, uint32_t row, float height) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !std::isfinite(height) || height < 1) return;
    auto* c = find_vlist(ctx->active_ui,id); if (!c || row >= c->item_count) return;
    if (c->dirty) {
        const double previous_total = c->total_stride_sum;
        remeasure_vlist_dirty_chunks(c);
        sync_vlist_scroll_bounds(ctx, c, previous_total);
    }
    update_vlist_height(ctx,c,row,clamp_range(height,1,16384)); request_redraw(ctx);
}
void virtual_list_invalidate_heights(uint32_t id) noexcept {
    Context* ctx = current_context(); if (!ctx || !id) return;
    auto* c = find_vlist(ctx->active_ui,id); if (!c) return;
    if (!c->measure_fn && !c->c_measure_fn) {
        const double previous_total = c->total_stride_sum;
        reset_vlist_heights(c);
        if (auto* ws = state_map_find(&ctx->active_ui->states,id)) {
            if (WidgetCold* vc = ensure_widget_cold(ws)) {
                vc->vscroll_total_h += c->total_stride_sum-previous_total;
                vc->vscroll_max_y = std::fmax(vc->vscroll_total_h-ws->viewport_dim.y,0.0);
                if (vc->vlist_stick_initialized && vc->vlist_stuck_bottom) {
                    vc->vscroll_pos_y = vc->vscroll_max_y;
                }
            }
        }
        request_redraw(ctx); return;
    }
    c->dirty = true; request_redraw(ctx);
}

VirtualListSlice begin_virtual_list_with_c_measure(const VirtualListDesc& desc, EtchCVirtualItemHeightFn c_measure_fn) noexcept;

VirtualListSlice begin_virtual_list(const VirtualListDesc& desc) noexcept {
    return begin_virtual_list_with_c_measure(desc, nullptr);
}

VirtualListSlice begin_virtual_list_with_c_measure(const VirtualListDesc& desc, EtchCVirtualItemHeightFn c_measure_fn) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || desc.id == 0u) {
        return VirtualListSlice{};
    }
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
    WidgetCold* vc = ensure_widget_cold(ws);
    if (!vc) {
        return VirtualListSlice{};
    }

    const float item_h = std::isfinite(desc.item_height_px) ? clamp_range(desc.item_height_px,1,16384) : 28;
    const uint16_t gap_u16 = to_u16_round((std::isfinite(desc.row_gap_px) && desc.row_gap_px > 0.0f) ? desc.row_gap_px : 0.0f);
    const float gap_px = static_cast<float>(gap_u16);
    const double stride = static_cast<double>(item_h) + static_cast<double>(gap_px);

    auto* cache = (desc.variable_height || desc.measure_height_fn || c_measure_fn) ? prepare_vlist(ctx->active_ui,desc,item_h,gap_px,c_measure_fn) : nullptr;
    if (!desc.variable_height && !desc.measure_height_fn && !c_measure_fn) { auto* stale = find_vlist(ctx->active_ui,desc.id); if (stale) free_vlist(stale); }
    if (cache && ws->last_box_logical.w > 1.0f) {
        if (cache->measured_width > 1.0f && std::fabs(cache->measured_width - ws->last_box_logical.w) > 0.5f) {
            if (!cache->measure_fn && !cache->c_measure_fn) reset_vlist_heights(cache);
            else { cache->dirty = true; remeasure_vlist_dirty_chunks(cache); }
        }
        cache->measured_width = ws->last_box_logical.w;
    }

    ws->is_user_element = true;
    ws->is_scroll_x = false;
    ws->is_scroll_y = false;
    ws->is_virtual_list = true;
    vc->vlist_built_frame = ctx->active_ui->frame_index;
    ws->show_scrollbar = desc.show_scrollbar;
    const float pad_top_f = (std::isfinite(desc.padding.top) && desc.padding.top > 0.0f) ? desc.padding.top : 0.0f;
    const float pad_bottom_f = (std::isfinite(desc.padding.bottom) && desc.padding.bottom > 0.0f) ? desc.padding.bottom : 0.0f;
    vc->vlist_stride = static_cast<float>(stride);
    vc->vlist_pad_top = pad_top_f;
    vc->vlist_pad_bottom = pad_bottom_f;
    vc->owner_canvas_id = (ctx->active_ui->canvas_depth > 0u)
        ? ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id
        : 0u;

    const double pad_top = static_cast<double>(pad_top_f);
    const double pad_v = pad_top + static_cast<double>(pad_bottom_f);
    const double items_h = cache ? cache->total_stride_sum - (desc.item_count ? gap_px : 0) : (desc.item_count > 0u)
        ? (static_cast<double>(desc.item_count) * static_cast<double>(item_h) +
           static_cast<double>(desc.item_count - 1u) * static_cast<double>(gap_px))
        : 0.0;
    const double total_h = items_h + pad_v;

    double view_h = static_cast<double>(ws->last_box_logical.h);
    if (view_h <= 0.5) {
        if (desc.height.kind == SizingKind::Fixed && desc.height.value > 0.0f) {
            view_h = static_cast<double>(desc.height.value);
        } else {
            view_h = static_cast<double>(ctx->active_ui->viewport_h) / static_cast<double>(ctx->active_ui->dpi_scale);
        }
    }
    const double max_scroll = (total_h > view_h) ? (total_h - view_h) : 0.0;
    const double prev_max_scroll = vc->vscroll_max_y;
    if (desc.stick_to_bottom) {
        if (!vc->vlist_stick_initialized) {
            vc->vlist_stick_initialized = true;
            vc->vlist_stuck_bottom = true;
        } else if (!vc->vlist_stuck_bottom && !vc->vlist_pending_scroll && vc->vscroll_vel_y >= 0.0 &&
                   (prev_max_scroll <= 0.5 || vc->vscroll_pos_y >= prev_max_scroll - 2.0)) {
            vc->vlist_stuck_bottom = true;
        }
    }
    vc->vscroll_total_h = total_h;
    vc->vscroll_max_y = max_scroll;
    if (vc->vlist_pending_scroll) {
        vc->vlist_pending_scroll = false;
        if (desc.item_count > 0u) {
            const uint32_t pending_row = (vc->vlist_pending_scroll_row >= desc.item_count)
                ? (desc.item_count - 1u)
                : vc->vlist_pending_scroll_row;
            apply_vlist_scroll_to_row(
                ctx, ws, cache, pending_row,
                vc->vlist_pending_scroll_item_h, vc->vlist_pending_scroll_align, view_h);
        }
        vc->vlist_stuck_bottom = (vc->vscroll_max_y <= 0.5) || (vc->vscroll_pos_y >= vc->vscroll_max_y - 2.0);
    }
    PendingA11yAction lv_cmd = {};
    while(a11y_take_any(desc.id,12u,&lv_cmd)) {
        vc->vscroll_pos_y += (lv_cmd.action==A11yAction::Increment) ? 40.0 : -40.0;
        if (lv_cmd.action == A11yAction::Decrement) vc->vlist_stuck_bottom = false;
        request_redraw(ctx);
    }
    if (desc.stick_to_bottom && vc->vlist_stuck_bottom) {
        vc->vscroll_pos_y = vc->vscroll_max_y;
        vc->vscroll_vel_y = 0.0;
    } else {
        vc->vscroll_pos_y = clamp_double(vc->vscroll_pos_y, 0.0, vc->vscroll_max_y);
    }
    ws->viewport_dim.y = static_cast<float>(view_h);

    const double vis_top = (vc->vscroll_pos_y > pad_top) ? (vc->vscroll_pos_y - pad_top) : 0.0;
    const double vis_bottom = vc->vscroll_pos_y - pad_top + view_h;

    uint32_t first_idx = 0u;
    uint32_t end_idx = 0u;
    if (desc.item_count > 0u && stride > 0.0 && vis_bottom > 0.0) {
        const double raw_first = std::floor(vis_top / stride);
        const double raw_last = std::ceil(vis_bottom / stride);
        const int64_t os = static_cast<int64_t>(desc.overscan_rows);
        int64_t fi = static_cast<int64_t>(raw_first) - os;
        int64_t ei = static_cast<int64_t>(raw_last) + os;
        if (fi < 0) fi = 0;
        if (ei > static_cast<int64_t>(desc.item_count)) ei = static_cast<int64_t>(desc.item_count);
        if (fi > ei) fi = ei;
        first_idx = static_cast<uint32_t>(fi);
        end_idx = static_cast<uint32_t>(ei);
    }

    double first_row_top = static_cast<double>(first_idx) * stride;
    if (cache && desc.item_count) {
        double adj_vis_top = vis_top;
        double adj_vis_bottom = vis_bottom;
        for (uint32_t pass = 0; pass < 2; ++pass) {
            uint32_t anchor = vlist_find_first_at_y(cache, adj_vis_top);
            cache->last_anchor_row = anchor;
            const double anchor_top_before = vlist_current_row_top(cache, anchor);
            first_idx = anchor > desc.overscan_rows ? anchor - desc.overscan_rows : 0;
            for (uint32_t chunk = first_idx / 256; chunk <= anchor / 256; ++chunk)
                vlist_ensure_chunk(cache, chunk);
            const double shift = (adj_vis_top > 0.0) ? (vlist_current_row_top(cache, anchor) - anchor_top_before) : 0.0;
            if (shift != 0.0) {
                vc->vscroll_pos_y = (vc->vscroll_pos_y + shift > 0.0) ? (vc->vscroll_pos_y + shift) : 0.0;
                adj_vis_top = (vc->vscroll_pos_y > pad_top) ? (vc->vscroll_pos_y - pad_top) : 0.0;
                adj_vis_bottom = vc->vscroll_pos_y - pad_top + view_h;
            }
            first_row_top = vlist_row_top(cache, first_idx);
            double y = first_row_top;
            end_idx = first_idx;
            while (end_idx < desc.item_count && y < adj_vis_bottom) {
                y += double(vlist_height(cache, end_idx)) + gap_px;
                ++end_idx;
            }
            uint32_t extra = desc.item_count - end_idx;
            if (extra > desc.overscan_rows) extra = desc.overscan_rows;
            end_idx += extra;
            vc->vscroll_total_h = cache->total_stride_sum - (desc.item_count ? gap_px : 0) + pad_v;
            vc->vscroll_max_y = vc->vscroll_total_h > view_h ? vc->vscroll_total_h - view_h : 0;
            const double before_clamp = vc->vscroll_pos_y;
            if (desc.stick_to_bottom && vc->vlist_stuck_bottom) {
                vc->vscroll_pos_y = vc->vscroll_max_y;
            } else {
                vc->vscroll_pos_y = clamp_double(vc->vscroll_pos_y, 0.0, vc->vscroll_max_y);
            }
            // Shrinking or growing estimates near the bottom can shift the visible slice.
            if (vc->vscroll_pos_y == before_clamp ||
                (!(desc.stick_to_bottom && vc->vlist_stuck_bottom) && vc->vscroll_pos_y - pad_top >= first_row_top)) break;
            adj_vis_top = vc->vscroll_pos_y > pad_top ? vc->vscroll_pos_y - pad_top : 0.0;
            adj_vis_bottom = vc->vscroll_pos_y - pad_top + view_h;
        }
        auto* rec = ctx->frame_arena.alloc<ActiveVarListRecord>();
        if (rec) { *rec = {desc.id,first_idx,end_idx,ctx->active_ui->active_vlists}; ctx->active_ui->active_vlists = rec; ++ctx->active_ui->active_vlist_count; }
        cache->dirty = false;
    }
    const float child_offset_y = static_cast<float>(first_row_top - vc->vscroll_pos_y) - vc->scroll_overscroll.y;

    const Theme& thm = active_theme(ctx);
    const Color eff_bg = resolve_theme_color(desc.background, thm.bg_surface);
    const Color eff_border = resolve_theme_color(desc.border_color, thm.border_subtle);
    const Corners eff_radius = resolve_theme_corners(desc.radius, Corners::all(thm.radius_panel_px));

    BoxExtra* extra = ctx->frame_arena.alloc<BoxExtra>();
    if (extra) {
        extra->layer = ctx->active_ui->current_layer;
        extra->kind = CustomCmdKind::Box;
        extra->is_virtual_list = true;
        extra->world_scale = 1.0f;
        extra->id = desc.id;
        extra->background = eff_bg;
        extra->border_color = eff_border;
        extra->border_width = desc.border_width;
        extra->radius = eff_radius;
        extra->clip_children = true;
        extra->show_scrollbar = desc.show_scrollbar;
        const float eff_fade = std::isfinite(desc.scroll_fade_px) && desc.scroll_fade_px > 0.0f
            ? desc.scroll_fade_px * current_world_scale(ctx) : 0.0f;
        if (desc.show_scrollbar || eff_fade > 0.0f) {
            if (BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra)) {
                c->scrollbar_track = thm.scrollbar_track;
                c->scrollbar_thumb = thm.scrollbar_thumb;
                c->scrollbar_thumb_hover = thm.scrollbar_thumb_hover;
                c->scrollbar_thumb_drag = thm.scrollbar_thumb_drag;
                c->scroll_fade_px = eff_fade;
            }
        }
    }

    const uint32_t vl_node_idx = layout_open(ctx->active_ui->layout, desc.id);

    const bool has_border = (desc.border_width > 0.0f && eff_border.a > 0u);

    LayoutNodeConfig decl = {};
    decl.width = desc.width;
    decl.height = desc.height;
    decl.padding = desc.padding;
    decl.child_gap = float(gap_u16);
    decl.axis = Axis::Col;
    decl.user_data = extra;
    if (extra) {
        decl.emit_custom = true;
        decl.custom_data = extra;
    }
    decl.clip_x = true;
    decl.clip_y = true;
    decl.scroll_y = true;
    decl.nonrect_clip = eff_radius.tl > 0.0f || eff_radius.tr > 0.0f ||
                        eff_radius.br > 0.0f || eff_radius.bl > 0.0f ||
                        (std::isfinite(desc.scroll_fade_px) && desc.scroll_fade_px > 0.0f);
    decl.child_offset = { 0.0f, child_offset_y };
    if (has_border || desc.show_scrollbar) {
        decl.emit_border = true;
    }

    layout_configure_open(ctx->active_ui->layout, decl);
    if (vl_node_idx < ctx->active_ui->layout->nodes.count) {
        ctx->active_ui->layout->nodes.data[vl_node_idx].has_overflow_visual = true;
    }

    if (ctx->a11y_defer_build) {
        if (vl_node_idx < ctx->active_ui->layout->nodes.count) {
            ctx->active_ui->layout->nodes.data[vl_node_idx].a11y_kind = LayoutA11yKind::List;
        }
        ++ctx->a11y_deferred_count;
    } else {
        auto* vl_sem = a11y_emit(ctx, desc.id, A11yRole::List, {}, {}, 0, 12u);
        if (vl_sem) vl_sem->layout_node_idx = vl_node_idx;
        ctx->a11y_parent = vl_sem;
    }
    const bool at_bottom = (vc->vscroll_max_y <= 0.5) || (vc->vscroll_pos_y >= vc->vscroll_max_y - 2.0);
    return VirtualListSlice{
        .first_index = first_idx,
        .end_index = end_idx,
        .total_count = desc.item_count,
        .scroll_y = vc->vscroll_pos_y,
        .max_scroll_y = vc->vscroll_max_y,
        .viewport_height = static_cast<float>(view_h),
        .at_bottom = at_bottom,
    };
}

void end_virtual_list() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return;
    }
    if (!ctx->a11y_defer_build && ctx->a11y_parent) ctx->a11y_parent = ctx->a11y_parent->parent;
    layout_close(ctx->active_ui->layout);
}

double virtual_list_scroll_offset(uint32_t list_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || list_id == 0u) {
        return 0.0;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, list_id);
    return (ws && ws->cold) ? ws->cold->vscroll_pos_y : 0.0;
}

void set_virtual_list_scroll_offset(uint32_t list_id, double offset_y, bool stop_momentum) noexcept {
    Context* ctx = current_context();
    if (!ctx || list_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, list_id)) {
        ws->is_user_element = true;
        ws->is_virtual_list = true;
        if (WidgetCold* vc = ensure_widget_cold(ws)) {
            vc->vlist_pending_scroll = false;
            double clamped = (std::isfinite(offset_y) && offset_y > 0.0) ? offset_y : 0.0;
            if (vc->vscroll_total_h > 0.0 || ws->last_box_logical.h > 0.0f) {
                clamped = clamp_double(clamped, 0.0, vc->vscroll_max_y);
            }
            vc->vscroll_pos_y = clamped;
            vc->vlist_stuck_bottom = (vc->vscroll_max_y <= 0.5) || (vc->vscroll_pos_y >= vc->vscroll_max_y - 2.0);
            if (stop_momentum) {
                vc->vscroll_vel_y = 0.0;
            }
        }
        request_redraw(ctx);
    }
}

bool virtual_list_is_at_bottom(uint32_t list_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || list_id == 0u) {
        return true;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, list_id);
    if (!ws || !ws->cold) {
        return true;
    }
    return (ws->cold->vscroll_max_y <= 0.5) || (ws->cold->vscroll_pos_y >= ws->cold->vscroll_max_y - 2.0);
}

void virtual_list_scroll_to_bottom(uint32_t list_id, bool stop_momentum) noexcept {
    Context* ctx = current_context();
    if (!ctx || list_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, list_id)) {
        ws->is_user_element = true;
        ws->is_virtual_list = true;
        if (WidgetCold* vc = ensure_widget_cold(ws)) {
            vc->vlist_pending_scroll = false;
            vc->vlist_stick_initialized = true;
            vc->vlist_stuck_bottom = true;
            vc->vscroll_pos_y = vc->vscroll_max_y;
            if (stop_momentum) {
                vc->vscroll_vel_y = 0.0;
            }
        }
        request_redraw(ctx);
    }
}

void virtual_list_scroll_to_row(
    uint32_t list_id,
    uint32_t row_index,
    float item_height_px,
    AlignY align) noexcept
{
    Context* ctx = current_context();
    if (!ctx || list_id == 0u) {
        return;
    }
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, list_id);
    WidgetCold* vc = ensure_widget_cold(ws);
    if (!vc) {
        return;
    }
    ws->is_user_element = true;
    ws->is_virtual_list = true;
    request_redraw(ctx);
    if (!ctx->in_frame || vc->vlist_built_frame != ctx->active_ui->frame_index) {
        vc->vlist_pending_scroll = true;
        vc->vlist_pending_scroll_row = row_index;
        vc->vlist_pending_scroll_item_h = item_height_px;
        vc->vlist_pending_scroll_align = align;
        // The current frame's declaration may replace the measurement callback or its data.
        if (ctx->in_frame) {
            return;
        }
    }
    auto* cache = find_vlist(ctx->active_ui, list_id);
    if (cache && cache->item_count == 0u) {
        return;
    }
    apply_vlist_scroll_to_row(ctx, ws, cache, row_index, item_height_px, align, 0.0);
    vc->vlist_stuck_bottom = (vc->vscroll_max_y <= 0.5) || (vc->vscroll_pos_y >= vc->vscroll_max_y - 2.0);
}

CanvasState begin_canvas(const CanvasDesc& desc_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || desc_in.id == 0u || ctx->active_ui->canvas_depth >= kMaxCanvasDepth) {
        return CanvasState{};
    }
    const Theme& thm = active_theme(ctx);
    CanvasDesc desc = desc_in;
    desc.background = resolve_theme_color(desc.background, thm.bg_node_canvas);
    desc.minor_grid_color = resolve_theme_color(desc.minor_grid_color, thm.grid_minor);
    desc.major_grid_color = resolve_theme_color(desc.major_grid_color, thm.grid_major);
    desc.border_color = resolve_theme_color(desc.border_color, thm.canvas_border);
    desc.radius = resolve_theme_corners(desc.radius, Corners::all(thm.radius_panel_px));
    desc.marquee_fill = resolve_theme_color(desc.marquee_fill, thm.marquee_fill);
    desc.marquee_border = resolve_theme_color(desc.marquee_border, thm.marquee_border);

    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
    WidgetCold* cc = ensure_widget_cold(ws);
    if (!cc) {
        return CanvasState{};
    }

    const float min_z = (desc.min_zoom > 0.02f) ? desc.min_zoom : 0.02f;
    const float max_z = (desc.max_zoom > min_z) ? desc.max_zoom : min_z;
    if (!cc->canvas_initialized) {
        const float def_z = (desc.default_zoom > 1e-4f) ? desc.default_zoom : 1.0f;
        cc->canvas_pan = desc.default_pan;
        cc->canvas_zoom = clamp_range(def_z, min_z, max_z);
        cc->canvas_initialized = true;
    }
    ws->is_user_element = true;
    ws->is_canvas = true;
    cc->canvas_interactive = desc.interactive;
    cc->canvas_marquee_enabled = desc.marquee_select;
    if (!desc.marquee_select) {
        cc->canvas_marquee_active = false;
        cc->canvas_marquee_finished = false;
    }
    cc->canvas_min_zoom = min_z;
    cc->canvas_max_zoom = max_z;
    cc->canvas_zoom = clamp_range(cc->canvas_zoom, min_z, max_z);
    cc->owner_canvas_id = (ctx->active_ui->canvas_depth > 0u)
        ? ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id
        : 0u;

    const bool panning = (ctx->active_ui->pan_canvas_id == desc.id);
    if (panning) {
        ctx->active_ui->desired_cursor = Cursor::Move;
    }

    const CanvasState cs = {
        .pan = cc->canvas_pan,
        .zoom = cc->canvas_zoom,
        .viewport = ws->last_box_logical,
        .panning = panning,
        .marquee_active = cc->canvas_marquee_active,
        .marquee_finished = cc->canvas_marquee_finished,
        .marquee_world = cc->canvas_marquee_world,
    };

    ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth++] = CanvasStackEntry{
        .id = desc.id,
        .desc = desc,
        .state = cs,
        .in_node = false,
    };

    BoxExtra* extra = ctx->frame_arena.alloc<BoxExtra>();
    if (extra) {
        extra->layer = ctx->active_ui->current_layer;
        extra->kind = CustomCmdKind::Box;
        extra->is_canvas = true;
        extra->world_scale = 1.0f;
        extra->id = desc.id;
        extra->background = desc.background;
        extra->radius = desc.radius;
        extra->clip_children = true;
        if (desc.show_grid) {
            CanvasGridExtra* cg = ctx->frame_arena.alloc<CanvasGridExtra>();
            BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra);
            if (cg && c) {
                cg->pan = cc->canvas_pan;
                cg->zoom = cc->canvas_zoom;
                cg->grid_step_world = desc.grid_step_world;
                cg->major_subdiv = desc.major_grid_subdiv;
                cg->minor_color = desc.minor_grid_color;
                cg->major_color = desc.major_grid_color;
                c->canvas_grid = cg;
            }
        }
    }

    const uint32_t cv_node_idx = layout_open(ctx->active_ui->layout, desc.id);

    LayoutNodeConfig decl = {};
    decl.width = desc.width;
    decl.height = desc.height;
    decl.axis = Axis::Col;
    decl.user_data = extra;
    if (extra) {
        decl.emit_custom = true;
        decl.custom_data = extra;
    }
    decl.clip_x = true;
    decl.clip_y = true;

    layout_configure_open(ctx->active_ui->layout, decl);
    if (cv_node_idx < ctx->active_ui->layout->nodes.count) {
        ctx->active_ui->layout->nodes.data[cv_node_idx].has_overflow_visual = true;
    }
    auto* cv_sem = a11y_emit(ctx, desc.id, A11yRole::Canvas);
    if (cv_sem) cv_sem->layout_node_idx = cv_node_idx;
    ctx->a11y_parent = cv_sem;
    return cs;
}

void end_canvas() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->canvas_depth == 0u) {
        return;
    }
    const CanvasStackEntry ce = ctx->active_ui->canvas_stack[--ctx->active_ui->canvas_depth];
    if (ce.state.marquee_active && ce.state.marquee_world.w > 0.0f && ce.state.marquee_world.h > 0.0f) {
        const Vec2 tl_local = ce.state.world_to_local(Vec2{ ce.state.marquee_world.x, ce.state.marquee_world.y });
        box(BoxDesc{
            .width = Sizing::fixed(ce.state.marquee_world.w * ce.state.zoom),
            .height = Sizing::fixed(ce.state.marquee_world.h * ce.state.zoom),
            .background = ce.desc.marquee_fill,
            .border_color = ce.desc.marquee_border,
            .border_width = 1.0f,
            .radius = Corners::all(2.0f),
            .attach_to = AttachTo::Parent,
            .anchor_element = Anchor::TopLeft,
            .anchor_parent = Anchor::TopLeft,
            .floating_offset = tl_local,
            .z_index = 7,
            .pointer_passthrough = true,
            .clip_to_parent = true,
        });
    }
    if (ce.desc.border_width > 0.0f && ce.desc.border_color.a > 0u) {
        box(BoxDesc{
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .border_color = ce.desc.border_color,
            .border_width = ce.desc.border_width,
            .radius = ce.desc.radius,
            .attach_to = AttachTo::Parent,
            .anchor_element = Anchor::TopLeft,
            .anchor_parent = Anchor::TopLeft,
            .z_index = 8,
            .pointer_passthrough = true,
            .clip_to_parent = false,
        });
    }
    if(ctx->a11y_parent)ctx->a11y_parent=ctx->a11y_parent->parent;
    layout_close(ctx->active_ui->layout);
}

void canvas_wire(const CanvasWireDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->canvas_depth == 0u) {
        return;
    }
    const CanvasStackEntry& ce = ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u];
    BoxExtra* extra = ctx->frame_arena.alloc<BoxExtra>();
    CanvasWireExtra* cw = ctx->frame_arena.alloc<CanvasWireExtra>();
    if (!extra || !cw) {
        return;
    }
    const Theme& thm = active_theme(ctx);
    cw->canvas_id = ce.id;
    cw->from_world = desc.from_world;
    cw->to_world = desc.to_world;
    cw->color_start = resolve_theme_color(desc.color_start, thm.accent);
    cw->color_end = resolve_theme_color(desc.color_end, thm.accent_secondary);
    cw->glow_color = desc.glow_color;
    cw->thickness_world = desc.thickness_world;
    cw->glow_world = desc.glow_world;
    cw->tangent_bias = desc.tangent_bias;
    cw->axis = (desc.axis == Axis::Col) ? Axis::Col : Axis::Row;
    extra->layer = ctx->active_ui->current_layer;
    extra->kind = CustomCmdKind::CanvasWire;
    if (BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra)) {
        c->canvas_wire = cw;
    }

    const uint32_t cw_node_idx = layout_open(ctx->active_ui->layout, 0u);
    LayoutNodeConfig decl = {};
    decl.width = Sizing::percent(1.0f);
    decl.height = Sizing::percent(1.0f);
    decl.emit_custom = true;
    decl.custom_data = extra;
    decl.user_data = extra;
    decl.attach_to = AttachTo::Parent;
    decl.anchor_element = Anchor::TopLeft;
    decl.anchor_parent = Anchor::TopLeft;
    decl.z_index = desc.z_index;
    decl.hitbox_behavior = HitboxBehavior::Passthrough;
    decl.clip_to_parent = true;
    layout_configure_open(ctx->active_ui->layout, decl);
    if (cw_node_idx < ctx->active_ui->layout->nodes.count) {
        ctx->active_ui->layout->nodes.data[cw_node_idx].has_overflow_visual = true;
    }
    layout_close(ctx->active_ui->layout);
}

CanvasNodeResult begin_canvas_node(const CanvasNodeDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->canvas_depth == 0u || desc.id == 0u) {
        return CanvasNodeResult{};
    }
    CanvasStackEntry& ce = ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u];
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
    WidgetCold* nc = ensure_widget_cold(ws);
    if (!nc) {
        return CanvasNodeResult{};
    }

    ws->is_user_element = true;
    ws->is_canvas_node = true;
    nc->owner_canvas_id = ce.id;

    Vec2 node_pos = desc.world_pos ? *desc.world_pos : desc.pos_value;
    const bool hovered_node = pointer_over_id(ctx->active_ui, desc.id);
    const bool can_drag = desc.draggable && ce.desc.interactive;
    const bool dragging = can_drag && (ctx->active_ui->active_id == desc.id) && ctx->active_ui->prev_pointer_down;

    Vec2 drag_delta_world = {};
    if (can_drag && ws->pressed_this_frame) {
        const Vec2 ptr_world = ce.state.screen_to_world(ctx->active_ui->pointer_pos);
        nc->drag_grab = node_pos - ptr_world;
        ctx->active_ui->desired_cursor = Cursor::Move;
    } else if (dragging) {
        const float inv_z = (ce.state.zoom > 1e-4f) ? (1.0f / ce.state.zoom) : 1.0f;
        drag_delta_world = ctx->active_ui->pointer_delta * inv_z;
        const Vec2 ptr_world = ce.state.screen_to_world(ctx->active_ui->pointer_pos);
        node_pos = ptr_world + nc->drag_grab;
        if (desc.world_pos) {
            *desc.world_pos = node_pos;
        }
        ctx->active_ui->desired_cursor = Cursor::Move;
    }

    const float z = ce.state.zoom;
    const Vec2 local_offset = ce.state.world_to_local(node_pos);
    const bool pressed_now = ws->pressed_down;
    const bool clicked_now = ws->clicked_this_frame;
    ce.in_node = false;

    const Theme& thm = active_theme(ctx);
    const Color eff_bg = resolve_theme_color(desc.background, thm.bg_elevated);
    const Color eff_bg_end = resolve_theme_color(desc.background_end, thm.bg_surface);
    const Color eff_border = resolve_theme_color(desc.border_color, thm.border_node);
    const Corners eff_radius = resolve_theme_corners(desc.radius_world, Corners::all(thm.radius_panel_px));
    const Color eff_shadow = resolve_theme_color(desc.shadow_color, thm.shadow);

    BoxDesc box_desc = {
        .id = desc.id,
        .axis = desc.axis,
        .width = scale_sizing(desc.width_world, z),
        .height = scale_sizing(desc.height_world, z),
        .padding = scale_padding(desc.padding_world, z),
        .gap = desc.gap_world * z,
        .background = eff_bg,
        .border_color = eff_border,
        .border_width = desc.border_width_world * z,
        .radius = scale_corners_uniform(eff_radius, z),
        .attach_to = AttachTo::Parent,
        .anchor_element = Anchor::TopLeft,
        .anchor_parent = Anchor::TopLeft,
        .floating_offset = local_offset,
        .z_index = desc.z_index,
        .pointer_passthrough = false,
        .clip_to_parent = true,
    };
    if (eff_bg_end.a > 0u) {
        box_desc.gradient = {
            .kind = GradientKind::Linear,
            .oklab = false,
            .dir = desc.gradient_dir,
            .stop_count = 2u,
            .stops = {{eff_bg, 0.0f}, {eff_bg_end, 1.0f}},
        };
    }
    if (eff_shadow.a > 0u && desc.shadow_blur_world > 0.0f) {
        box_desc.shadows[0] = {
            .offset = Vec2{ desc.shadow_offset_world.x * z, desc.shadow_offset_world.y * z },
            .blur_px = desc.shadow_blur_world * z,
            .color = eff_shadow,
        };
        box_desc.shadow_count = 1u;
    }
    begin_box(box_desc);
    if (LayoutNode* open_n = layout_engine_open_node(ctx->active_ui->layout)) {
        if (auto* extra = static_cast<BoxExtra*>(open_n->cfg.user_data)) extra->world_scale = z;
    }
    ce.in_node = true;

    return CanvasNodeResult{
        .hovered = hovered_node,
        .pressed = pressed_now,
        .dragging = dragging,
        .clicked = clicked_now,
        .drag_delta_world = drag_delta_world,
    };
}

void end_canvas_node() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->canvas_depth == 0u) {
        return;
    }
    ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].in_node = false;
    end_box();
}

CanvasState canvas_state(uint32_t canvas_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || canvas_id == 0u) {
        return CanvasState{};
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, canvas_id);
    if (!ws || !ws->cold || !ws->cold->canvas_initialized) {
        return CanvasState{};
    }
    const WidgetCold* cc = ws->cold;
    return CanvasState{
        .pan = cc->canvas_pan,
        .zoom = cc->canvas_zoom,
        .viewport = ws->last_box_logical,
        .panning = (ctx->active_ui->pan_canvas_id == canvas_id),
        .marquee_active = cc->canvas_marquee_active,
        .marquee_finished = cc->canvas_marquee_finished,
        .marquee_world = cc->canvas_marquee_world,
    };
}

void set_canvas_view(uint32_t canvas_id, Vec2 pan, float zoom) noexcept {
    Context* ctx = current_context();
    if (!ctx || canvas_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, canvas_id)) {
        if (WidgetCold* cc = ensure_widget_cold(ws)) {
            const float min_z = (cc->canvas_min_zoom > 0.02f) ? cc->canvas_min_zoom : 0.02f;
            const float max_z = (cc->canvas_max_zoom > min_z) ? cc->canvas_max_zoom : 16.0f;
            cc->canvas_pan = pan;
            cc->canvas_zoom = clamp_range(zoom, min_z, max_z);
            cc->canvas_initialized = true;
        }
        request_redraw(ctx);
    }
}

void set_debug_hud_open(Context* ctx_arg, bool open) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (ctx && ctx->active_ui->debug_hud_open != open) {
        ctx->active_ui->debug_hud_open = open;
        request_redraw(ctx);
    }
}

bool debug_hud_open(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx != nullptr && ctx->active_ui->debug_hud_open;
}

void set_debug_wireframe(Context* ctx_arg, bool enabled) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (ctx && ctx->active_ui->debug_wireframe_open != enabled) {
        ctx->active_ui->debug_wireframe_open = enabled;
        request_redraw(ctx);
    }
}

bool debug_wireframe(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx != nullptr && ctx->active_ui->debug_wireframe_open;
}

namespace {
constexpr uint32_t kDockSplitTagBase = 0xD100u;
constexpr uint32_t kInternalDockDragKind = 0xD0C4u;
constexpr uint32_t kTableOuterTag = 0x7400u;
constexpr uint32_t kTableHeaderTag = 0x7401u;
constexpr uint32_t kTableColTagBase = 0x7500u;
constexpr uint32_t kTreeChevronTag = 0x7EE0u;
Str dock_tab_title(const DockTabSlot& tab) noexcept { return Str{tab.title_heap ? tab.title_heap : tab.title_inline}; }
bool grow_dock_nodes(DockSpaceSlot* s) noexcept {
    const uint32_t cap = s->node_cap ? s->node_cap * 2u : 32u;
    void* p = std::realloc(s->nodes, size_t(cap) * sizeof(DockNode));
    if (!p) return false;
    s->nodes = static_cast<DockNode*>(p);
    for (uint32_t i = s->node_cap; i < cap; ++i) s->nodes[i] = {};
    s->node_cap = cap; return true;
}
DockSpaceSlot* dock_slot_in(WindowUiState* ui, uint32_t id) noexcept {
    if (!ui) return nullptr;
    for (auto& s : std::span(ui->dock_spaces, ui->dock_space_count)) if (s.id == id) return &s;
    return nullptr;
}
DockSpaceSlot* dock_slot(Context* ctx, uint32_t id) noexcept {
    return dock_slot_in(ctx->active_ui, id);
}
WindowUiState* resolve_dock_ui(Context* ctx, SDL_Window* win) noexcept {
    if (!ctx) return nullptr;
    return win ? window_ui(ctx, win) : (ctx->active_ui ? ctx->active_ui : window_ui(ctx, nullptr));
}
DockTabSlot* dock_tab(DockSpaceSlot* s, uint32_t id) noexcept {
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.id == id) return &t;
    return nullptr;
}
uint32_t dock_visible(DockSpaceSlot* s, uint32_t leaf) noexcept {
    const uint32_t active = s->nodes[leaf - 1u].active;
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.leaf == leaf && t.open && t.id == active) return active;
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.leaf == leaf && t.open) return t.id;
    return 0;
}
void dock_reparent(DockSpaceSlot* s, uint32_t from, uint32_t to) noexcept {
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.leaf == from) t.leaf = to;
    auto& n = s->nodes[to - 1u];
    if (n.first) { s->nodes[n.first - 1u].parent = to; s->nodes[n.second - 1u].parent = to; }
}
void dock_collapse(DockSpaceSlot* s, uint32_t leaf) noexcept {
    auto& n = s->nodes[leaf - 1u];
    if (n.first || dock_visible(s, leaf) || !n.parent) return;
    const uint32_t parent = n.parent;
    auto& p = s->nodes[parent - 1u];
    const uint32_t sibling = p.first == leaf ? p.second : p.first;
    const uint32_t grand = p.parent;
    // Closed tabs remain addressable and reopen in the promoted sibling subtree.
    uint32_t destination = sibling;
    while (s->nodes[destination - 1u].first) destination = s->nodes[destination - 1u].first;
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.leaf == leaf) t.leaf = destination;
    p = s->nodes[sibling - 1u]; p.parent = grand;
    dock_reparent(s, sibling, parent);
    if (s->focused_leaf == sibling) {
        s->focused_leaf = parent;
    } else if (s->focused_leaf == leaf) {
        s->focused_leaf = (destination == sibling) ? parent : destination;
    }
    s->nodes[sibling - 1u] = {}; n = {};
}
bool dock_detach_from_slot(DockSpaceSlot* s, uint32_t pane_id) noexcept {
    auto* t = s ? dock_tab(s, pane_id) : nullptr;
    if (!t) return false;
    const uint32_t leaf = t->leaf;
    std::free(t->title_heap);
    *t = {};
    if (leaf > 0u && leaf <= s->node_cap && s->nodes[leaf - 1u].used) {
        s->nodes[leaf - 1u].active = dock_visible(s, leaf);
        dock_collapse(s, leaf);
    }
    return true;
}
}
bool dock_space_initialized(uint32_t id) noexcept {
    Context* ctx = current_context(); return ctx && id && dock_slot(ctx, id);
}
uint32_t dock_reset_root(uint32_t id) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || ctx->active_ui->dock_cursor.space) return 0;
    DockSpaceSlot* s = dock_slot(ctx, id);
    auto& ui = *ctx->active_ui;
    if (!s) {
        if (ui.dock_space_count == ui.dock_space_cap) {
            const uint32_t cap = ui.dock_space_cap ? ui.dock_space_cap * 2u : 4u;
            void* p = std::realloc(ui.dock_spaces, size_t(cap) * sizeof(DockSpaceSlot));
            if (!p) return 0;
            ui.dock_spaces = static_cast<DockSpaceSlot*>(p); ui.dock_space_cap = cap;
        }
        s = &ui.dock_spaces[ui.dock_space_count];
        *s = {};
        if (!grow_dock_nodes(s)) return 0;
        ++ui.dock_space_count;
    }
    for (auto& tab : std::span(s->tabs, s->tab_cap)) { std::free(tab.title_heap); tab = {}; }
    for (auto& n : std::span(s->nodes, s->node_cap)) n = {};
    s->id = id; s->root = 1; s->split_seq = 0; s->focused_leaf = 0u; s->nodes[0].used = true; return 1;
}
bool dock_split_node(uint32_t id, uint32_t node, Axis axis, float ratio,
    uint32_t* out_a, uint32_t* out_b, uint32_t split_id, float min_a, float min_b) noexcept {
    Context* ctx = current_context();
    if (!ctx || !id || !node || ctx->active_ui->dock_cursor.space || !std::isfinite(ratio)) return false;
    auto* s = dock_slot(ctx, id); if (!s || node > s->node_cap || !s->nodes[node - 1u].used || s->nodes[node - 1u].first) return false;
    uint32_t free_nodes[2] = {}; uint32_t count = 0;
    for (uint32_t i = 0; i < s->node_cap && count < 2; ++i) if (!s->nodes[i].used) free_nodes[count++] = i + 1;
    if (count != 2) {
        const uint32_t old = s->node_cap;
        if (!grow_dock_nodes(s)) return false;
        for (uint32_t i = old; count < 2; ++i) free_nodes[count++] = i + 1u;
    }
    auto& n = s->nodes[node - 1u]; const uint32_t a = free_nodes[0], b = free_nodes[1];
    s->nodes[a - 1u] = n; s->nodes[a - 1u].parent = node;
    s->nodes[b - 1u] = {}; s->nodes[b - 1u].used = true; s->nodes[b - 1u].parent = node;
    dock_reparent(s, node, a);
    if (s->focused_leaf == node) s->focused_leaf = a;
    n.first = a; n.second = b; n.axis = axis; n.active = 0;
    n.split_id = split_id ? split_id : id_index(id, kDockSplitTagBase + s->split_seq++);
    n.min_first = min_a; n.min_second = min_b;
    set_split_ratio(n.split_id, ratio);
    if (out_a) { *out_a = a; } if (out_b) { *out_b = b; } return true;
}
bool dock_add_pane(uint32_t id, uint32_t leaf, const DockPaneDesc& pane) noexcept {
    Context* ctx = current_context();
    if (!ctx || !id || !pane.id || !leaf || (pane.title.length && !pane.title.chars) || ctx->active_ui->dock_cursor.space) return false;
    auto* s = dock_slot(ctx, id); if (!s || leaf > s->node_cap || !s->nodes[leaf - 1u].used || s->nodes[leaf - 1u].first || dock_tab(s, pane.id)) return false;
    DockTabSlot* target = nullptr;
    for (auto& t : std::span(s->tabs, s->tab_cap)) if (!t.id) { target = &t; break; }
    if (!target) {
        const uint32_t cap = s->tab_cap ? s->tab_cap * 2u : 32u;
        void* p = std::realloc(s->tabs, size_t(cap) * sizeof(DockTabSlot));
        if (!p) return false;
        s->tabs = static_cast<DockTabSlot*>(p);
        for (uint32_t i = s->tab_cap; i < cap; ++i) s->tabs[i] = {};
        target = &s->tabs[s->tab_cap]; s->tab_cap = cap;
    }
    auto& t = *target;
    const uint32_t len = pane.title.length;
    if (len >= sizeof(t.title_inline)) {
        uint32_t cap = 64; while (cap <= len) cap *= 2u;
        t.title_heap = static_cast<char*>(std::calloc(cap, 1));
        if (!t.title_heap) return false;
        t.title_cap = cap;
    }
    char* title = t.title_heap ? t.title_heap : t.title_inline;
    if (len) { std::memcpy(title, pane.title.chars, len); } title[len] = 0;
    t.id = pane.id; t.leaf = leaf; t.icon_id = pane.icon_id; t.closable = pane.closable; t.open = pane.default_open;
    t.pinned = pane.pinned; t.dirty = pane.dirty; t.badge_color = pane.badge_color; t.right_clicked_frame = 0u;
    s->nodes[leaf - 1u].active = dock_visible(s, leaf); return true;
}

void dock_set_pane_pinned(uint32_t id, uint32_t pane, bool pinned) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    if (t && t->pinned != pinned) { t->pinned = pinned; request_redraw(ctx); }
}
bool dock_is_pane_pinned(uint32_t id, uint32_t pane) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return false;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr; return t && t->pinned;
}
void dock_set_pane_dirty(uint32_t id, uint32_t pane, bool dirty) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    if (t && t->dirty != dirty) { t->dirty = dirty; request_redraw(ctx); }
}
void dock_set_pane_badge(uint32_t id, uint32_t pane, Color badge_color) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    if (t && t->badge_color.pack_rgba8() != badge_color.pack_rgba8()) { t->badge_color = badge_color; request_redraw(ctx); }
}
bool dock_pane_right_clicked(uint32_t id, uint32_t pane) noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->active_ui || !id || !pane) return false;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    return t && t->right_clicked_frame != 0u && t->right_clicked_frame == ctx->active_ui->frame_index;
}
uint32_t dock_focused_leaf(uint32_t id) noexcept {
    Context* ctx = current_context(); if (!ctx || !id) return 0u;
    auto* s = dock_slot(ctx, id); return s ? s->focused_leaf : 0u;
}

uint32_t dock_find_pane_leaf(uint32_t id, uint32_t pane) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return 0;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr; return t ? t->leaf : 0;
}
uint32_t dock_active_pane(uint32_t id, uint32_t leaf) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !leaf) return 0;
    auto* s = dock_slot(ctx, id); return s && leaf <= s->node_cap && s->nodes[leaf - 1u].used ? dock_visible(s, leaf) : 0;
}
bool dock_is_pane_open(uint32_t id, uint32_t pane) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return false;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr; return t && t->open;
}
void dock_activate_pane(uint32_t id, uint32_t pane) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane) return;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    if (t && t->open) { s->nodes[t->leaf - 1u].active = pane; request_redraw(ctx); }
}
void dock_set_pane_open(uint32_t id, uint32_t pane, bool open) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || !pane || ctx->active_ui->dock_cursor.space) return;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr;
    if (t) { t->open = open; if (open) s->nodes[t->leaf - 1u].active = pane; else dock_collapse(s, t->leaf); request_redraw(ctx); }
}
bool dock_dock_pane(uint32_t id, uint32_t pane, uint32_t target, DockZone zone, float ratio) noexcept {
    Context* ctx = current_context();
    if (!ctx || !id || !pane || !target || pane == target || zone < DockZone::Center || zone > DockZone::Bottom || !std::isfinite(ratio) || ctx->active_ui->dock_cursor.space) return false;
    auto* s = dock_slot(ctx, id); auto* t = s ? dock_tab(s, pane) : nullptr; auto* dst = s ? dock_tab(s, target) : nullptr;
    if (!t || !dst || !dst->open) return false;
    const uint32_t source = t->leaf;
    if (zone == DockZone::Center) { t->leaf = dst->leaf; t->open = true; s->nodes[t->leaf - 1u].active = pane; }
    else {
        const uint32_t dst_leaf = dst->leaf;
        const uint32_t orig_active = s->nodes[dst_leaf - 1u].active;
        uint32_t a = 0, b = 0;
        const bool before = zone == DockZone::Left || zone == DockZone::Top;
        if (!dock_split_node(id, dst_leaf, (zone == DockZone::Left || zone == DockZone::Right) ? Axis::Row : Axis::Col,
            ratio, &a, &b)) return false;
        // Existing tabs were moved into first; swap leaf contents for a leading insertion.
        if (before) {
            for (auto& tab : std::span(s->tabs, s->tab_cap)) if (tab.leaf == a) tab.leaf = b;
            s->nodes[b - 1u].active = orig_active;
            s->nodes[a - 1u].active = 0u;
            if (s->focused_leaf == a) s->focused_leaf = b;
        }
        t->leaf = before ? a : b; t->open = true; s->nodes[t->leaf - 1u].active = pane;
        const uint32_t existing_leaf = before ? b : a;
        s->nodes[existing_leaf - 1u].active = dock_visible(s, existing_leaf);
    }
    // The source may have become an internal split if docking within its own leaf.
    dock_collapse(s, source); request_redraw(ctx); return true;
}
bool dock_reorder_pane(uint32_t id, uint32_t pane, uint32_t target, bool after) noexcept {
    Context* ctx = current_context();
    if (!ctx || !id || !pane || !target || pane == target || ctx->active_ui->dock_cursor.space) return false;
    auto* s = dock_slot(ctx,id); auto* src = s ? dock_tab(s,pane) : nullptr; auto* dst = s ? dock_tab(s,target) : nullptr;
    if (!src || !dst || !src->open || !dst->open) return false;
    const uint32_t old_leaf = src->leaf, new_leaf = dst->leaf;
    uint32_t from = uint32_t(src-s->tabs), to = uint32_t(dst-s->tabs);
    if (from < to) { if (!after) --to; } else if (after) ++to;
    DockTabSlot moving = *src; moving.leaf = new_leaf;
    if (from < to) std::memmove(s->tabs+from,s->tabs+from+1,size_t(to-from)*sizeof(DockTabSlot));
    else if (from > to) std::memmove(s->tabs+to+1,s->tabs+to,size_t(from-to)*sizeof(DockTabSlot));
    s->tabs[to] = moving; s->nodes[new_leaf-1].active = pane;
    dock_collapse(s,old_leaf); request_redraw(ctx); return true;
}
bool dock_detach_pane(uint32_t dock_id, uint32_t pane_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !dock_id || !pane_id || ctx->active_ui->dock_cursor.space) return false;
    auto* s = dock_slot_in(ctx->active_ui, dock_id);
    if (!dock_detach_from_slot(s, pane_id)) return false;
    request_redraw(ctx);
    return true;
}
bool dock_poll_tear_off(DockTearOffEvent* out_event) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !ctx->active_ui->has_dock_tear_off) return false;
    auto& ui = *ctx->active_ui;
    if (out_event) {
        *out_event = ui.pending_dock_tear_off;
        const uint32_t len = static_cast<uint32_t>(std::strlen(ui.dock_tear_off_title));
        out_event->title = len > 0u ? Str{ui.dock_tear_off_title, len, false} : Str{};
    }
    ui.has_dock_tear_off = false;
    return true;
}
bool dock_transfer_pane(
    uint32_t src_dock_id,
    uint32_t dst_dock_id,
    uint32_t pane_id,
    uint32_t target_pane_id,
    DockZone zone,
    float split_ratio,
    SDL_Window* src_window,
    SDL_Window* dst_window) noexcept
{
    Context* ctx = current_context();
    if (!ctx || !src_dock_id || !dst_dock_id || !pane_id || !std::isfinite(split_ratio)) return false;
    if (zone < DockZone::None || zone > DockZone::Bottom) return false;
    WindowUiState* src_ui = resolve_dock_ui(ctx, src_window);
    WindowUiState* dst_ui = resolve_dock_ui(ctx, dst_window);
    if (!src_ui || !dst_ui || src_ui->dock_cursor.space || dst_ui->dock_cursor.space) return false;

    if (src_ui == dst_ui && src_dock_id == dst_dock_id) {
        if (!target_pane_id || target_pane_id == pane_id) return false;
        WindowUiState* saved_ui = ctx->active_ui;
        ctx->active_ui = src_ui;
        const bool moved = dock_dock_pane(src_dock_id, pane_id, target_pane_id,
            zone == DockZone::None ? DockZone::Center : zone, split_ratio);
        ctx->active_ui = saved_ui;
        return moved;
    }

    DockSpaceSlot* src_slot = dock_slot_in(src_ui, src_dock_id);
    DockTabSlot* src_tab = src_slot ? dock_tab(src_slot, pane_id) : nullptr;
    if (!src_tab) return false;

    const Str src_title = dock_tab_title(*src_tab);
    char title_stack[128] = {};
    char* title_heap_copy = nullptr;
    const char* title_ptr = title_stack;
    if (src_title.length > 0u) {
        if (src_title.length < sizeof(title_stack)) {
            std::memcpy(title_stack, src_title.chars, src_title.length);
            title_stack[src_title.length] = '\0';
        } else {
            title_heap_copy = static_cast<char*>(std::malloc(size_t(src_title.length) + 1u));
            if (!title_heap_copy) return false;
            std::memcpy(title_heap_copy, src_title.chars, src_title.length);
            title_heap_copy[src_title.length] = '\0';
            title_ptr = title_heap_copy;
        }
    }
    const bool src_pinned = src_tab->pinned;
    const bool src_dirty = src_tab->dirty;
    const Color src_badge_color = src_tab->badge_color;
    const DockPaneDesc pane_desc = {
        .id = src_tab->id,
        .title = Str{title_ptr, src_title.length, false},
        .icon_id = src_tab->icon_id,
        .closable = src_tab->closable,
        .default_open = true,
    };

    WindowUiState* saved_ui = ctx->active_ui;
    ctx->active_ui = dst_ui;
    bool added = false;
    if (!dock_slot_in(dst_ui, dst_dock_id)) {
        (void)dock_reset_root(dst_dock_id);
    }
    if (DockSpaceSlot* dst_slot = dock_slot_in(dst_ui, dst_dock_id)) {
        if (!dock_tab(dst_slot, pane_id)) {
            DockTabSlot* dst_target = target_pane_id ? dock_tab(dst_slot, target_pane_id) : nullptr;
            if (target_pane_id == 0u) {
                uint32_t leaf = dst_slot->root;
                while (leaf > 0u && leaf <= dst_slot->node_cap && dst_slot->nodes[leaf - 1u].first) {
                    leaf = dst_slot->nodes[leaf - 1u].first;
                }
                if (leaf > 0u && dock_add_pane(dst_dock_id, leaf, pane_desc)) {
                    dst_slot->nodes[leaf - 1u].active = pane_id;
                    added = true;
                }
            } else if (dst_target && dst_target->open) {
                const uint32_t dst_leaf = dst_target->leaf;
                if (zone == DockZone::Center || zone == DockZone::None) {
                    if (dock_add_pane(dst_dock_id, dst_leaf, pane_desc)) {
                        dst_slot->nodes[dst_leaf - 1u].active = pane_id;
                        added = true;
                    }
                } else {
                    uint32_t a = 0u, b = 0u;
                    const bool before = (zone == DockZone::Left || zone == DockZone::Top);
                    const Axis split_axis = (zone == DockZone::Left || zone == DockZone::Right) ? Axis::Row : Axis::Col;
                    const uint32_t orig_active = dst_slot->nodes[dst_leaf - 1u].active;
                    if (dock_split_node(dst_dock_id, dst_leaf, split_axis, split_ratio, &a, &b)) {
                        if (before) {
                            for (auto& tab : std::span(dst_slot->tabs, dst_slot->tab_cap)) {
                                if (tab.leaf == a) tab.leaf = b;
                            }
                            dst_slot->nodes[b - 1u].active = orig_active;
                            dst_slot->nodes[a - 1u].active = 0u;
                            if (dst_slot->focused_leaf == a) dst_slot->focused_leaf = b;
                        }
                        const uint32_t new_leaf = before ? a : b;
                        if (dock_add_pane(dst_dock_id, new_leaf, pane_desc)) {
                            dst_slot->nodes[new_leaf - 1u].active = pane_id;
                            added = true;
                        } else {
                            dst_slot->nodes[(before ? b : a) - 1u].active = orig_active;
                            dock_collapse(dst_slot, new_leaf);
                        }
                    }
                }
            }
        }
        if (added) {
            if (DockTabSlot* dst_tab = dock_tab(dst_slot, pane_id)) {
                dst_tab->pinned = src_pinned;
                dst_tab->dirty = src_dirty;
                dst_tab->badge_color = src_badge_color;
            }
        }
    }
    ctx->active_ui = saved_ui;
    std::free(title_heap_copy);
    if (!added) return false;

    // Re-lookup src_slot in case dst_ui == src_ui reallocated dock_spaces.
    src_slot = dock_slot_in(src_ui, src_dock_id);
    (void)dock_detach_from_slot(src_slot, pane_id);
    src_ui->redraw_budget = 2u;
    dst_ui->redraw_budget = 2u;
    request_redraw(ctx);
    return true;
}

namespace {

struct ParsedDockNode {
    bool is_split = false;
    uint32_t axis = 0u;
    float ratio = 0.5f;
    float min_first = 120.0f;
    float min_second = 120.0f;
    uint32_t first_child = 0u;
    uint32_t second_child = 0u;
    bool has_first = false;
    bool has_second = false;
    uint32_t active_tab = 0u;
};

struct ParsedDockTab {
    uint32_t id = 0u;
    uint32_t leaf_zero = 0u;
    char* title = nullptr;
    uint32_t title_len = 0u;
    uint16_t icon_id = kInvalidIcon;
    bool closable = true;
    bool open = true;
    bool pinned = false;
    bool dirty = false;
    Color badge_color = {};
};

struct DockJsonParser {
    const char* data = nullptr;
    uint32_t len = 0u;
    uint32_t pos = 0u;

    void skip_ws() noexcept {
        while (pos < len) {
            const char ch = data[pos];
            if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') ++pos;
            else break;
        }
    }

    bool consume(char expected) noexcept {
        skip_ws();
        if (pos < len && data[pos] == expected) {
            ++pos;
            return true;
        }
        return false;
    }

    bool peek(char expected) noexcept {
        skip_ws();
        return pos < len && data[pos] == expected;
    }

    bool parse_hex4(uint32_t* out_val) noexcept {
        if (pos + 4u > len) return false;
        uint32_t v = 0u;
        for (uint32_t i = 0u; i < 4u; ++i) {
            const char ch = data[pos + i];
            uint32_t d = 0u;
            if (ch >= '0' && ch <= '9') d = static_cast<uint32_t>(ch - '0');
            else if (ch >= 'a' && ch <= 'f') d = 10u + static_cast<uint32_t>(ch - 'a');
            else if (ch >= 'A' && ch <= 'F') d = 10u + static_cast<uint32_t>(ch - 'A');
            else return false;
            v = (v << 4u) | d;
        }
        pos += 4u;
        *out_val = v;
        return true;
    }

    static bool append_utf8(char** buf, uint32_t* out_len, uint32_t* out_cap, uint32_t cp) noexcept {
        char tmp[4];
        uint32_t n = 0u;
        if (cp <= 0x7Fu) {
            tmp[0] = static_cast<char>(cp);
            n = 1u;
        } else if (cp <= 0x7FFu) {
            tmp[0] = static_cast<char>(0xC0u | (cp >> 6u));
            tmp[1] = static_cast<char>(0x80u | (cp & 0x3Fu));
            n = 2u;
        } else if (cp <= 0xFFFFu) {
            tmp[0] = static_cast<char>(0xE0u | (cp >> 12u));
            tmp[1] = static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu));
            tmp[2] = static_cast<char>(0x80u | (cp & 0x3Fu));
            n = 3u;
        } else if (cp <= 0x10FFFFu) {
            tmp[0] = static_cast<char>(0xF0u | (cp >> 18u));
            tmp[1] = static_cast<char>(0x80u | ((cp >> 12u) & 0x3Fu));
            tmp[2] = static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu));
            tmp[3] = static_cast<char>(0x80u | (cp & 0x3Fu));
            n = 4u;
        } else {
            return false;
        }
        if (*out_len + n + 1u > *out_cap) {
            uint32_t next_cap = *out_cap ? (*out_cap * 2u) : 64u;
            while (next_cap < *out_len + n + 1u) next_cap *= 2u;
            void* p = std::realloc(*buf, next_cap);
            if (!p) return false;
            *buf = static_cast<char*>(p);
            *out_cap = next_cap;
        }
        std::memcpy(*buf + *out_len, tmp, n);
        *out_len += n;
        (*buf)[*out_len] = '\0';
        return true;
    }

    bool parse_string(char** out_str, uint32_t* out_len) noexcept {
        skip_ws();
        if (pos >= len || data[pos] != '"') return false;
        ++pos;
        char* buf = nullptr;
        uint32_t blen = 0u;
        uint32_t bcap = 0u;
        auto push_byte = [&](char ch) noexcept -> bool {
            if (!out_str) return true;
            if (blen + 2u > bcap) {
                const uint32_t next_cap = bcap ? (bcap * 2u) : 64u;
                void* p = std::realloc(buf, next_cap);
                if (!p) return false;
                buf = static_cast<char*>(p);
                bcap = next_cap;
            }
            buf[blen++] = ch;
            buf[blen] = '\0';
            return true;
        };
        while (pos < len) {
            const unsigned char uch = static_cast<unsigned char>(data[pos++]);
            if (uch == '"') {
                if (out_str) {
                    *out_str = buf;
                    if (out_len) *out_len = blen;
                } else {
                    std::free(buf);
                }
                return true;
            }
            if (uch < 0x20u) {
                std::free(buf);
                return false;
            }
            if (uch != '\\') {
                if (!push_byte(static_cast<char>(uch))) {
                    std::free(buf);
                    return false;
                }
                continue;
            }
            if (pos >= len) {
                std::free(buf);
                return false;
            }
            const char esc = data[pos++];
            switch (esc) {
                case '"':  if (!push_byte('"'))  { std::free(buf); return false; } break;
                case '\\': if (!push_byte('\\')) { std::free(buf); return false; } break;
                case '/':  if (!push_byte('/'))  { std::free(buf); return false; } break;
                case 'b':  if (!push_byte('\b')) { std::free(buf); return false; } break;
                case 'f':  if (!push_byte('\f')) { std::free(buf); return false; } break;
                case 'n':  if (!push_byte('\n')) { std::free(buf); return false; } break;
                case 'r':  if (!push_byte('\r')) { std::free(buf); return false; } break;
                case 't':  if (!push_byte('\t')) { std::free(buf); return false; } break;
                case 'u': {
                    uint32_t u1 = 0u;
                    if (!parse_hex4(&u1)) { std::free(buf); return false; }
                    uint32_t cp = u1;
                    if (u1 >= 0xD800u && u1 <= 0xDBFFu) {
                        if (pos + 2u > len || data[pos] != '\\' || data[pos + 1u] != 'u') {
                            std::free(buf);
                            return false;
                        }
                        pos += 2u;
                        uint32_t u2 = 0u;
                        if (!parse_hex4(&u2) || u2 < 0xDC00u || u2 > 0xDFFFu) {
                            std::free(buf);
                            return false;
                        }
                        cp = 0x10000u + (((u1 - 0xD800u) << 10u) | (u2 - 0xDC00u));
                    } else if (u1 >= 0xDC00u && u1 <= 0xDFFFu) {
                        std::free(buf);
                        return false;
                    }
                    if (out_str && !append_utf8(&buf, &blen, &bcap, cp)) {
                        std::free(buf);
                        return false;
                    }
                    break;
                }
                default:
                    std::free(buf);
                    return false;
            }
        }
        std::free(buf);
        return false;
    }

    bool parse_bool(bool* out_val) noexcept {
        skip_ws();
        if (pos + 4u <= len && std::memcmp(data + pos, "true", 4u) == 0) {
            pos += 4u;
            *out_val = true;
            return true;
        }
        if (pos + 5u <= len && std::memcmp(data + pos, "false", 5u) == 0) {
            pos += 5u;
            *out_val = false;
            return true;
        }
        return false;
    }

    bool parse_u32(uint32_t* out_val) noexcept {
        skip_ws();
        if (pos >= len || data[pos] < '0' || data[pos] > '9') return false;
        if (data[pos] == '0' && pos + 1u < len && data[pos + 1u] >= '0' && data[pos + 1u] <= '9') return false;
        uint64_t acc = 0u;
        while (pos < len && data[pos] >= '0' && data[pos] <= '9') {
            acc = acc * 10u + static_cast<uint64_t>(data[pos] - '0');
            if (acc > UINT32_MAX) return false;
            ++pos;
        }
        *out_val = static_cast<uint32_t>(acc);
        return true;
    }

    bool parse_float(float* out_val) noexcept {
        skip_ws();
        if (pos >= len) return false;
        bool neg = false;
        if (data[pos] == '-') {
            neg = true;
            ++pos;
        }
        if (pos >= len || data[pos] < '0' || data[pos] > '9') return false;
        if (data[pos] == '0' && pos + 1u < len && data[pos + 1u] >= '0' && data[pos + 1u] <= '9') return false;
        double acc = 0.0;
        while (pos < len && data[pos] >= '0' && data[pos] <= '9') {
            acc = acc * 10.0 + static_cast<double>(data[pos] - '0');
            ++pos;
        }
        if (pos < len && data[pos] == '.') {
            ++pos;
            if (pos >= len || data[pos] < '0' || data[pos] > '9') return false;
            double scale = 0.1;
            while (pos < len && data[pos] >= '0' && data[pos] <= '9') {
                acc += static_cast<double>(data[pos] - '0') * scale;
                scale *= 0.1;
                ++pos;
            }
        }
        if (pos < len && (data[pos] == 'e' || data[pos] == 'E')) {
            ++pos;
            bool exp_neg = false;
            if (pos < len && (data[pos] == '+' || data[pos] == '-')) {
                exp_neg = (data[pos] == '-');
                ++pos;
            }
            if (pos >= len || data[pos] < '0' || data[pos] > '9') return false;
            int exp_val = 0;
            while (pos < len && data[pos] >= '0' && data[pos] <= '9') {
                if (exp_val < 1000) exp_val = exp_val * 10 + (data[pos] - '0');
                ++pos;
            }
            const double factor = std::pow(10.0, exp_neg ? -exp_val : exp_val);
            acc *= factor;
        }
        if (neg) acc = -acc;
        const float f = static_cast<float>(acc);
        if (!std::isfinite(f)) return false;
        *out_val = f;
        return true;
    }

    bool skip_value(uint32_t depth) noexcept {
        if (depth >= 32u) return false;
        skip_ws();
        if (pos >= len) return false;
        const char ch = data[pos];
        if (ch == '"') {
            return parse_string(nullptr, nullptr);
        }
        if (ch == '{') {
            ++pos;
            if (consume('}')) return true;
            for (;;) {
                if (!parse_string(nullptr, nullptr)) return false;
                if (!consume(':')) return false;
                if (!skip_value(depth + 1u)) return false;
                if (consume('}')) return true;
                if (!consume(',')) return false;
            }
        }
        if (ch == '[') {
            ++pos;
            if (consume(']')) return true;
            for (;;) {
                if (!skip_value(depth + 1u)) return false;
                if (consume(']')) return true;
                if (!consume(',')) return false;
            }
        }
        if (ch == 't' || ch == 'f') {
            bool b = false;
            return parse_bool(&b);
        }
        if (ch == 'n') {
            if (pos + 4u <= len && std::memcmp(data + pos, "null", 4u) == 0) {
                pos += 4u;
                return true;
            }
            return false;
        }
        if (ch == '-' || (ch >= '0' && ch <= '9')) {
            float f = 0.0f;
            return parse_float(&f);
        }
        return false;
    }
};

void free_parsed_dock_tabs(ParsedDockTab* tabs, uint32_t count) noexcept {
    if (!tabs) return;
    for (uint32_t i = 0u; i < count; ++i) std::free(tabs[i].title);
    std::free(tabs);
}

void free_dock_tab_array(DockTabSlot* tabs, uint32_t cap) noexcept {
    if (!tabs) return;
    for (uint32_t i = 0u; i < cap; ++i) std::free(tabs[i].title_heap);
    std::free(tabs);
}

} // namespace

uint32_t dock_save_layout_json(uint32_t dock_id, char* out_buf, uint32_t cap) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || dock_id == 0u) {
        if (out_buf && cap > 0u) out_buf[0] = '\0';
        return 0u;
    }
    DockSpaceSlot* slot = dock_slot(ctx, dock_id);
    if (!slot || slot->root == 0u || slot->root > slot->node_cap || !slot->nodes[slot->root - 1u].used) {
        if (out_buf && cap > 0u) out_buf[0] = '\0';
        return 0u;
    }

    uint32_t stack_map[129];
    uint32_t stack_order[128];
    uint32_t* node_map = stack_map;
    uint32_t* order = stack_order;
    bool heap_alloc = false;
    if (slot->node_cap > 128u) {
        node_map = static_cast<uint32_t*>(std::malloc(size_t(slot->node_cap + 1u) * sizeof(uint32_t)));
        order = static_cast<uint32_t*>(std::malloc(size_t(slot->node_cap) * sizeof(uint32_t)));
        if (!node_map || !order) {
            std::free(node_map);
            std::free(order);
            if (out_buf && cap > 0u) out_buf[0] = '\0';
            return 0u;
        }
        heap_alloc = true;
    }
    for (uint32_t i = 0u; i <= slot->node_cap; ++i) node_map[i] = UINT32_MAX;

    uint32_t order_count = 0u;
    node_map[slot->root] = 0u;
    order[order_count++] = slot->root;
    for (uint32_t cursor = 0u; cursor < order_count; ++cursor) {
        const DockNode& dn = slot->nodes[order[cursor] - 1u];
        if (dn.first != 0u) {
            const uint32_t children[2] = {dn.first, dn.second};
            for (uint32_t ci = 0u; ci < 2u; ++ci) {
                const uint32_t child = children[ci];
                if (child > 0u && child <= slot->node_cap && slot->nodes[child - 1u].used &&
                    node_map[child] == UINT32_MAX && order_count < slot->node_cap) {
                    node_map[child] = order_count;
                    order[order_count++] = child;
                }
            }
        }
    }

    JsonWriter w{out_buf, cap, 0u};
    w.append_cstr("{\"root\":0,\"nodes\":[");
    for (uint32_t k = 0u; k < order_count; ++k) {
        if (k > 0u) w.append_char(',');
        const uint32_t node_idx = order[k];
        const DockNode& dn = slot->nodes[node_idx - 1u];
        const bool valid_split = dn.first != 0u && dn.second != 0u &&
                                 dn.first <= slot->node_cap && dn.second <= slot->node_cap &&
                                 node_map[dn.first] != UINT32_MAX && node_map[dn.second] != UINT32_MAX;
        if (valid_split) {
            w.append_cstr("{\"is_split\":true,\"axis\":");
            w.append_u32(static_cast<uint32_t>(dn.axis));
            w.append_cstr(",\"ratio\":");
            w.append_float(split_ratio(dn.split_id), "%.4f");
            w.append_cstr(",\"min_first\":");
            w.append_float(dn.min_first, "%.2f");
            w.append_cstr(",\"min_second\":");
            w.append_float(dn.min_second, "%.2f");
            w.append_cstr(",\"first_child\":");
            w.append_u32(node_map[dn.first]);
            w.append_cstr(",\"second_child\":");
            w.append_u32(node_map[dn.second]);
            w.append_char('}');
        } else {
            w.append_cstr("{\"is_split\":false,\"active_tab\":");
            w.append_u32(dn.active);
            w.append_cstr(",\"tabs\":[");
            bool first_tab = true;
            for (const auto& tab : std::span(slot->tabs, slot->tab_cap)) {
                if (tab.id == 0u || tab.leaf != node_idx) continue;
                if (!first_tab) w.append_char(',');
                first_tab = false;
                w.append_cstr("{\"id\":");
                w.append_u32(tab.id);
                w.append_cstr(",\"title\":");
                w.append_escaped(dock_tab_title(tab));
                w.append_cstr(",\"open\":");
                w.append_cstr(tab.open ? "true" : "false");
                w.append_cstr(",\"closable\":");
                w.append_cstr(tab.closable ? "true" : "false");
                w.append_cstr(",\"icon_id\":");
                w.append_u32(static_cast<uint32_t>(tab.icon_id));
                w.append_cstr(",\"pinned\":");
                w.append_cstr(tab.pinned ? "true" : "false");
                w.append_cstr(",\"dirty\":");
                w.append_cstr(tab.dirty ? "true" : "false");
                w.append_cstr(",\"badge_color\":");
                w.append_u32(tab.badge_color.pack_rgba8());
                w.append_char('}');
            }
            w.append_cstr("]}");
        }
    }
    w.append_cstr("]}");
    w.finish();

    if (heap_alloc) {
        std::free(node_map);
        std::free(order);
    }
    return w.total;
}

bool dock_load_layout_json(uint32_t dock_id, Str json) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || dock_id == 0u || ctx->active_ui->dock_cursor.space) return false;
    if (!json.chars || json.length == 0u) return false;

    DockJsonParser parser{json.chars, json.length, 0u};
    ParsedDockNode* parsed_nodes = nullptr;
    uint32_t node_count = 0u;
    uint32_t node_cap = 0u;
    ParsedDockTab* parsed_tabs = nullptr;
    uint32_t tab_count = 0u;
    uint32_t tab_cap = 0u;
    uint32_t root_idx = 0u;
    bool has_nodes = false;

    auto cleanup_parsed = [&]() noexcept {
        std::free(parsed_nodes);
        free_parsed_dock_tabs(parsed_tabs, tab_count);
    };

    if (!parser.consume('{')) return false;
    if (!parser.peek('}')) {
        for (;;) {
            char* key = nullptr;
            uint32_t key_len = 0u;
            if (!parser.parse_string(&key, &key_len) || !parser.consume(':')) {
                std::free(key);
                cleanup_parsed();
                return false;
            }
            const bool is_root = (key_len == 4u && key && std::memcmp(key, "root", 4u) == 0);
            const bool is_nodes = (key_len == 5u && key && std::memcmp(key, "nodes", 5u) == 0);
            std::free(key);

            if (is_root) {
                if (!parser.parse_u32(&root_idx)) {
                    cleanup_parsed();
                    return false;
                }
            } else if (is_nodes) {
                if (has_nodes || !parser.consume('[')) {
                    cleanup_parsed();
                    return false;
                }
                has_nodes = true;
                if (!parser.peek(']')) {
                    for (;;) {
                        if (!parser.consume('{')) {
                            cleanup_parsed();
                            return false;
                        }
                        if (node_count == node_cap) {
                            const uint32_t next_cap = node_cap ? (node_cap * 2u) : 16u;
                            void* p = std::realloc(parsed_nodes, size_t(next_cap) * sizeof(ParsedDockNode));
                            if (!p) {
                                cleanup_parsed();
                                return false;
                            }
                            parsed_nodes = static_cast<ParsedDockNode*>(p);
                            node_cap = next_cap;
                        }
                        const uint32_t cur_node_idx = node_count++;
                        parsed_nodes[cur_node_idx] = {};
                        ParsedDockNode& cur = parsed_nodes[cur_node_idx];

                        if (!parser.peek('}')) {
                            for (;;) {
                                char* nkey = nullptr;
                                uint32_t nkey_len = 0u;
                                if (!parser.parse_string(&nkey, &nkey_len) || !parser.consume(':')) {
                                    std::free(nkey);
                                    cleanup_parsed();
                                    return false;
                                }
                                auto key_eq = [&](const char* lit, uint32_t llen) noexcept -> bool {
                                    return nkey_len == llen && nkey && std::memcmp(nkey, lit, llen) == 0;
                                };
                                bool field_ok = true;
                                if (key_eq("is_split", 8u)) {
                                    field_ok = parser.parse_bool(&cur.is_split);
                                } else if (key_eq("axis", 4u)) {
                                    field_ok = parser.parse_u32(&cur.axis) && cur.axis <= 1u;
                                } else if (key_eq("ratio", 5u)) {
                                    field_ok = parser.parse_float(&cur.ratio);
                                } else if (key_eq("min_first", 9u)) {
                                    field_ok = parser.parse_float(&cur.min_first) && cur.min_first >= 0.0f;
                                } else if (key_eq("min_second", 10u)) {
                                    field_ok = parser.parse_float(&cur.min_second) && cur.min_second >= 0.0f;
                                } else if (key_eq("first_child", 11u)) {
                                    field_ok = parser.parse_u32(&cur.first_child);
                                    cur.has_first = field_ok;
                                } else if (key_eq("second_child", 12u)) {
                                    field_ok = parser.parse_u32(&cur.second_child);
                                    cur.has_second = field_ok;
                                } else if (key_eq("active_tab", 10u)) {
                                    field_ok = parser.parse_u32(&cur.active_tab);
                                } else if (key_eq("tabs", 4u)) {
                                    if (!parser.consume('[')) {
                                        field_ok = false;
                                    } else if (!parser.peek(']')) {
                                        for (;;) {
                                            if (!parser.consume('{')) {
                                                field_ok = false;
                                                break;
                                            }
                                            if (tab_count == tab_cap) {
                                                const uint32_t next_cap = tab_cap ? (tab_cap * 2u) : 16u;
                                                void* p = std::realloc(parsed_tabs, size_t(next_cap) * sizeof(ParsedDockTab));
                                                if (!p) {
                                                    field_ok = false;
                                                    break;
                                                }
                                                parsed_tabs = static_cast<ParsedDockTab*>(p);
                                                tab_cap = next_cap;
                                            }
                                            ParsedDockTab& t = parsed_tabs[tab_count++];
                                            t = {};
                                            t.leaf_zero = cur_node_idx;
                                            if (!parser.peek('}')) {
                                                for (;;) {
                                                    char* tkey = nullptr;
                                                    uint32_t tkey_len = 0u;
                                                    if (!parser.parse_string(&tkey, &tkey_len) || !parser.consume(':')) {
                                                        std::free(tkey);
                                                        field_ok = false;
                                                        break;
                                                    }
                                                    auto tkey_eq = [&](const char* lit, uint32_t llen) noexcept -> bool {
                                                        return tkey_len == llen && tkey && std::memcmp(tkey, lit, llen) == 0;
                                                    };
                                                    bool tok = true;
                                                    if (tkey_eq("id", 2u)) {
                                                        tok = parser.parse_u32(&t.id);
                                                    } else if (tkey_eq("title", 5u)) {
                                                        std::free(t.title);
                                                        t.title = nullptr;
                                                        t.title_len = 0u;
                                                        tok = parser.parse_string(&t.title, &t.title_len);
                                                    } else if (tkey_eq("open", 4u)) {
                                                        tok = parser.parse_bool(&t.open);
                                                    } else if (tkey_eq("closable", 8u)) {
                                                        tok = parser.parse_bool(&t.closable);
                                                    } else if (tkey_eq("icon_id", 7u)) {
                                                        uint32_t icon_u32 = 0u;
                                                        tok = parser.parse_u32(&icon_u32) && icon_u32 <= 0xFFFFu;
                                                        if (tok) t.icon_id = static_cast<uint16_t>(icon_u32);
                                                    } else if (tkey_eq("pinned", 6u)) {
                                                        tok = parser.parse_bool(&t.pinned);
                                                    } else if (tkey_eq("dirty", 5u)) {
                                                        tok = parser.parse_bool(&t.dirty);
                                                    } else if (tkey_eq("badge_color", 11u)) {
                                                        uint32_t packed = 0u;
                                                        tok = parser.parse_u32(&packed);
                                                        if (tok) {
                                                            t.badge_color = Color::rgba8(
                                                                static_cast<uint8_t>(packed & 0xFFu),
                                                                static_cast<uint8_t>((packed >> 8) & 0xFFu),
                                                                static_cast<uint8_t>((packed >> 16) & 0xFFu),
                                                                static_cast<uint8_t>((packed >> 24) & 0xFFu));
                                                        }
                                                    } else {
                                                        tok = parser.skip_value(0u);
                                                    }
                                                    std::free(tkey);
                                                    if (!tok) { field_ok = false; break; }
                                                    if (parser.consume('}')) break;
                                                    if (!parser.consume(',')) { field_ok = false; break; }
                                                }
                                            } else {
                                                (void)parser.consume('}');
                                            }
                                            if (!field_ok) break;
                                            if (parser.consume(']')) break;
                                            if (!parser.consume(',')) { field_ok = false; break; }
                                        }
                                    } else {
                                        (void)parser.consume(']');
                                    }
                                } else {
                                    field_ok = parser.skip_value(0u);
                                }
                                std::free(nkey);
                                if (!field_ok) {
                                    cleanup_parsed();
                                    return false;
                                }
                                if (parser.consume('}')) break;
                                if (!parser.consume(',')) {
                                    cleanup_parsed();
                                    return false;
                                }
                            }
                        } else {
                            (void)parser.consume('}');
                        }
                        if (parser.consume(']')) break;
                        if (!parser.consume(',')) {
                            cleanup_parsed();
                            return false;
                        }
                    }
                } else {
                    (void)parser.consume(']');
                }
            } else {
                if (!parser.skip_value(0u)) {
                    cleanup_parsed();
                    return false;
                }
            }

            if (parser.consume('}')) break;
            if (!parser.consume(',')) {
                cleanup_parsed();
                return false;
            }
        }
    } else {
        (void)parser.consume('}');
    }

    parser.skip_ws();
    if (parser.pos != parser.len || !has_nodes || node_count == 0u || root_idx >= node_count) {
        cleanup_parsed();
        return false;
    }

    // Validate binary tree structure (acyclic, reachable, valid children) and unique non-zero tab IDs.
    uint8_t* visited = static_cast<uint8_t*>(std::calloc(node_count, 1u));
    uint32_t* parents = static_cast<uint32_t*>(std::calloc(node_count, sizeof(uint32_t)));
    uint32_t* stack = static_cast<uint32_t*>(std::malloc(size_t(node_count) * sizeof(uint32_t)));
    if (!visited || !parents || !stack) {
        std::free(visited);
        std::free(parents);
        std::free(stack);
        cleanup_parsed();
        return false;
    }

    bool valid = true;
    uint32_t sp = 0u;
    uint32_t visited_count = 0u;
    visited[root_idx] = 1u;
    parents[root_idx] = 0u;
    stack[sp++] = root_idx;
    while (sp > 0u && valid) {
        const uint32_t idx = stack[--sp];
        ++visited_count;
        const ParsedDockNode& pn = parsed_nodes[idx];
        if (pn.is_split) {
            if (!pn.has_first || !pn.has_second || pn.first_child >= node_count ||
                pn.second_child >= node_count || pn.first_child == pn.second_child ||
                visited[pn.first_child] || visited[pn.second_child]) {
                valid = false;
                break;
            }
            visited[pn.first_child] = 1u;
            visited[pn.second_child] = 1u;
            parents[pn.first_child] = idx + 1u;
            parents[pn.second_child] = idx + 1u;
            stack[sp++] = pn.first_child;
            stack[sp++] = pn.second_child;
        }
    }
    if (visited_count != node_count) valid = false;

    for (uint32_t i = 0u; i < tab_count && valid; ++i) {
        const ParsedDockTab& t = parsed_tabs[i];
        if (t.id == 0u || t.leaf_zero >= node_count || parsed_nodes[t.leaf_zero].is_split) {
            valid = false;
            break;
        }
        for (uint32_t j = 0u; j < i; ++j) {
            if (parsed_tabs[j].id == t.id) {
                valid = false;
                break;
            }
        }
    }

    std::free(visited);
    std::free(stack);
    if (!valid) {
        std::free(parents);
        cleanup_parsed();
        return false;
    }

    // Build complete replacement arrays BEFORE mutating existing dock state.
    uint32_t new_node_cap = 32u;
    while (new_node_cap < node_count) new_node_cap *= 2u;
    uint32_t new_tab_cap = 32u;
    while (new_tab_cap < tab_count) new_tab_cap *= 2u;

    DockNode* new_nodes = static_cast<DockNode*>(std::malloc(size_t(new_node_cap) * sizeof(DockNode)));
    DockTabSlot* new_tabs = static_cast<DockTabSlot*>(std::malloc(size_t(new_tab_cap) * sizeof(DockTabSlot)));
    if (!new_nodes || !new_tabs) {
        std::free(new_nodes);
        std::free(new_tabs);
        std::free(parents);
        cleanup_parsed();
        return false;
    }
    for (uint32_t i = 0u; i < new_node_cap; ++i) new_nodes[i] = {};
    for (uint32_t i = 0u; i < new_tab_cap; ++i) new_tabs[i] = {};

    uint32_t split_seq = 0u;
    for (uint32_t i = 0u; i < node_count; ++i) {
        const ParsedDockNode& pn = parsed_nodes[i];
        DockNode& dn = new_nodes[i];
        dn.used = true;
        dn.parent = parents[i];
        if (pn.is_split) {
            dn.first = pn.first_child + 1u;
            dn.second = pn.second_child + 1u;
            dn.axis = pn.axis == 1u ? Axis::Col : Axis::Row;
            dn.min_first = pn.min_first;
            dn.min_second = pn.min_second;
            dn.split_id = id_index(dock_id, kDockSplitTagBase + split_seq++);
            dn.active = 0u;
        } else {
            dn.active = pn.active_tab;
        }
    }

    bool tabs_alloc_ok = true;
    for (uint32_t i = 0u; i < tab_count; ++i) {
        const ParsedDockTab& pt = parsed_tabs[i];
        DockTabSlot& dt = new_tabs[i];
        dt.id = pt.id;
        dt.leaf = pt.leaf_zero + 1u;
        dt.icon_id = pt.icon_id;
        dt.closable = pt.closable;
        dt.open = pt.open;
        dt.pinned = pt.pinned;
        dt.dirty = pt.dirty;
        dt.badge_color = pt.badge_color;
        if (pt.title_len >= sizeof(dt.title_inline)) {
            uint32_t tcap = 64u;
            while (tcap <= pt.title_len) tcap *= 2u;
            dt.title_heap = static_cast<char*>(std::calloc(tcap, 1u));
            if (!dt.title_heap) {
                tabs_alloc_ok = false;
                break;
            }
            dt.title_cap = tcap;
        }
        char* dst_title = dt.title_heap ? dt.title_heap : dt.title_inline;
        if (pt.title_len > 0u && pt.title) std::memcpy(dst_title, pt.title, pt.title_len);
        dst_title[pt.title_len] = '\0';
    }
    std::free(parents);

    if (!tabs_alloc_ok) {
        std::free(new_nodes);
        free_dock_tab_array(new_tabs, new_tab_cap);
        cleanup_parsed();
        return false;
    }

    // Ensure destination slot exists before freeing any old buffers.
    auto& ui = *ctx->active_ui;
    DockSpaceSlot* slot = dock_slot(ctx, dock_id);
    if (!slot) {
        if (ui.dock_space_count == ui.dock_space_cap) {
            const uint32_t next_cap = ui.dock_space_cap ? (ui.dock_space_cap * 2u) : 4u;
            void* p = std::realloc(ui.dock_spaces, size_t(next_cap) * sizeof(DockSpaceSlot));
            if (!p) {
                std::free(new_nodes);
                free_dock_tab_array(new_tabs, new_tab_cap);
                cleanup_parsed();
                return false;
            }
            ui.dock_spaces = static_cast<DockSpaceSlot*>(p);
            ui.dock_space_cap = next_cap;
        }
        slot = &ui.dock_spaces[ui.dock_space_count++];
        *slot = {};
    }

    // Atomic commit.
    free_dock_tab_array(slot->tabs, slot->tab_cap);
    std::free(slot->nodes);
    slot->id = dock_id;
    slot->root = root_idx + 1u;
    slot->split_seq = split_seq;
    slot->focused_leaf = 0u;
    slot->nodes = new_nodes;
    slot->node_cap = new_node_cap;
    slot->tabs = new_tabs;
    slot->tab_cap = new_tab_cap;

    for (uint32_t i = 0u; i < node_count; ++i) {
        if (parsed_nodes[i].is_split) {
            set_split_ratio(slot->nodes[i].split_id, parsed_nodes[i].ratio);
        } else {
            slot->nodes[i].active = dock_visible(slot, i + 1u);
        }
    }

    cleanup_parsed();
    request_redraw(ctx);
    return true;
}

uint32_t dock_redock_window_panes(
    SDL_Window* closing_window,
    uint32_t src_dock_id,
    uint32_t dst_dock_id,
    uint32_t target_pane_id,
    DockZone zone,
    SDL_Window* dst_window) noexcept
{
    Context* ctx = current_context();
    if (!ctx || !src_dock_id || !dst_dock_id) return 0u;
    if (zone < DockZone::None || zone > DockZone::Bottom) return 0u;
    WindowUiState* src_ui = resolve_dock_ui(ctx, closing_window);
    WindowUiState* dst_ui = resolve_dock_ui(ctx, dst_window);
    if (!src_ui || !dst_ui || src_ui->dock_cursor.space || dst_ui->dock_cursor.space) return 0u;
    if (src_ui == dst_ui && src_dock_id == dst_dock_id) return 0u;

    DockSpaceSlot* src_slot = dock_slot_in(src_ui, src_dock_id);
    if (!src_slot || !src_slot->tabs || src_slot->tab_cap == 0u) return 0u;

    uint32_t open_count = 0u;
    for (const auto& tab : std::span(src_slot->tabs, src_slot->tab_cap)) {
        if (tab.id != 0u && tab.open) ++open_count;
    }
    if (open_count == 0u) return 0u;

    uint32_t stack_ids[64];
    uint32_t* pane_ids = stack_ids;
    bool heap_ids = false;
    if (open_count > 64u) {
        pane_ids = static_cast<uint32_t*>(std::malloc(size_t(open_count) * sizeof(uint32_t)));
        if (!pane_ids) return 0u;
        heap_ids = true;
    }
    uint32_t idx = 0u;
    for (const auto& tab : std::span(src_slot->tabs, src_slot->tab_cap)) {
        if (tab.id != 0u && tab.open) pane_ids[idx++] = tab.id;
    }

    uint32_t moved = 0u;
    uint32_t first_moved_pane = 0u;
    for (uint32_t i = 0u; i < open_count; ++i) {
        const uint32_t pid = pane_ids[i];
        const bool group_into_first = (moved > 0u && first_moved_pane != 0u &&
                                       zone != DockZone::Center && zone != DockZone::None);
        const uint32_t cur_target = group_into_first ? first_moved_pane : target_pane_id;
        const DockZone cur_zone = group_into_first ? DockZone::Center : zone;
        if (dock_transfer_pane(src_dock_id, dst_dock_id, pid, cur_target, cur_zone, 0.5f,
                               closing_window, dst_window)) {
            if (moved == 0u) first_moved_pane = pid;
            ++moved;
        }
    }

    if (heap_ids) std::free(pane_ids);
    return moved;
}
void begin_dock_space(const DockSpaceDesc& desc_in) noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !desc_in.id || ctx->active_ui->dock_cursor.space) return;
    const Theme& thm = active_theme(ctx);
    DockSpaceDesc desc = desc_in;
    desc.background = resolve_theme_color(desc.background, thm.bg_canvas);
    desc.pane_background = resolve_theme_color(desc.pane_background, thm.bg_surface);
    desc.pane_border_color = resolve_theme_color(desc.pane_border_color, thm.border_subtle);
    desc.pane_radius = resolve_theme_corners(desc.pane_radius, Corners::all(thm.radius_panel_px));
    desc.tab_bar_bg = resolve_theme_color(desc.tab_bar_bg, thm.bg_chrome);
    desc.tab_active_bg = resolve_theme_color(desc.tab_active_bg, thm.surface_active);
    desc.tab_hover_bg = resolve_theme_color(desc.tab_hover_bg, thm.bg_popup);
    desc.tab_accent = resolve_theme_color(desc.tab_accent, thm.accent);
    if (!dock_space_initialized(desc.id)) dock_reset_root(desc.id);
    auto* s = dock_slot(ctx, desc.id); if (!s) return;
    auto& c = ctx->active_ui->dock_cursor;
    if (c.traverse_cap < s->node_cap) {
        void* p = std::realloc(c.stack, size_t(s->node_cap) * sizeof(DockTraverseEntry));
        if (!p) return;
        c.stack = static_cast<DockTraverseEntry*>(p); c.traverse_cap = s->node_cap;
    }
    c.space = s; c.desc = desc; c.depth = 1; c.stack[0] = {s->root, 0};
    begin_box({ .id = desc.id, .axis = Axis::Col, .width = desc.width, .height = desc.height, .background = desc.background });
    a11y_semantic(desc.id,A11yRole::Region);
}
uint32_t next_dock_pane() noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->dock_cursor.space) return 0;
    auto& c = ctx->active_ui->dock_cursor; auto* s = c.space; const auto& d = c.desc;
    if (c.pane_open) { end_box(); end_box(); c.pane_open = false; }
    while (c.depth) {
        auto& e = c.stack[c.depth - 1]; auto& n = s->nodes[e.node_idx - 1];
        if (n.first) {
            if (e.phase == 0) {
                const uint32_t prev_splits = ctx->active_ui->split_depth;
                begin_split({ .id = n.split_id, .axis = n.axis, .default_ratio = split_ratio(n.split_id),
                    .min_first_px = n.min_first, .min_second_px = n.min_second, .divider_size_px = d.divider_size_px });
                e.split_pushed = (ctx->active_ui->split_depth > prev_splits);
                if (!e.split_pushed) {
                    begin_box({ .axis = n.axis, .width = Sizing::grow(), .height = Sizing::grow() });
                }
                e.phase = 1; c.stack[c.depth++] = {n.first, 0, false};
            } else if (e.phase == 1) {
                if (e.split_pushed) split_second();
                e.phase = 2; c.stack[c.depth++] = {n.second, 0, false};
            } else {
                if (e.split_pushed) end_split(); else end_box();
                --c.depth;
            }
            continue;
        }
        const uint32_t leaf = e.node_idx; --c.depth; n.active = dock_visible(s, leaf); if (!n.active) continue;
        const uint32_t leaf_id = id_index(d.id, 0xD200u + leaf);
        if (s->focused_leaf == 0u || s->focused_leaf > s->node_cap || !s->nodes[s->focused_leaf - 1u].used || s->nodes[s->focused_leaf - 1u].first) {
            s->focused_leaf = leaf;
        }
        if (ctx->active_ui->left_pressed_this_frame &&
            (ctx->active_ui->has_left_press_pos
                ? hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, leaf_id, ctx->active_ui->left_press_pos)
                : pointer_over_id(ctx->active_ui, leaf_id))) {
            s->focused_leaf = leaf;
        }
        const bool leaf_focused = (s->focused_leaf == leaf);
        begin_box({ .id = leaf_id, .axis = Axis::Col, .width = Sizing::percent(1), .height = Sizing::percent(1),
            .background = d.pane_background, .border_color = d.pane_border_color, .border_width = d.pane_border_width,
            .radius = d.pane_radius, .clip_children = true });
        begin_box({ .width = Sizing::grow(), .height = Sizing::fixed(d.tab_bar_height_px), .background = d.tab_bar_bg });
        for (auto& t : std::span(s->tabs, s->tab_cap)) if (t.leaf == leaf && t.open) {
            const uint32_t tab_id = id_index(t.id, 0xD300u), close_id = id_index(t.id, 0xD301u);
            if (clicked(tab_id) && !clicked(close_id)) { n.active = t.id; s->focused_leaf = leaf; }
            if (right_clicked(tab_id)) { t.right_clicked_frame = ctx->active_ui->frame_index; s->focused_leaf = leaf; }
            const uint32_t middle_press_left_owner = ctx->active_ui->middle_press_left_owner;
            if (t.closable && !t.pinned && ctx->active_ui->middle_pressed_this_frame &&
                (middle_press_left_owner == 0u || middle_press_left_owner == tab_id) &&
                (ctx->active_ui->has_middle_press_pos
                    ? hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, tab_id, ctx->active_ui->middle_press_pos)
                    : hovered(tab_id)))
            {
                t.open = false; c.move_pane = t.id; c.target = 0;
            }
            if (dragging(tab_id, 4.0f) &&
                !(ctx->drag.active && ctx->drag.kind_hash == kInternalDockDragKind &&
                  ctx->drag.source_id == tab_id && ctx->drag.source_window == ctx->active_window))
            {
                begin_drag_payload(tab_id, kInternalDockDragKind, dock_tab_title(t), nullptr, 0, uint64_t(d.id), t.id);
            }
            begin_box({ .id = tab_id, .height = Sizing::grow(), .padding = Padding::xy(10, 0), .gap = 6,
                .align_y = AlignY::Center, .background = n.active == t.id ? d.tab_active_bg : (hovered(tab_id) ? d.tab_hover_bg : Color{}), .focusable = true });
            if (n.active == t.id) {
                auto* color=ctx->frame_arena.alloc<Color>();
                if(color) {
                    *color = leaf_focused ? d.tab_accent : Color::rgba8(d.tab_accent.r, d.tab_accent.g, d.tab_accent.b, 96u);
                    draw_after_layout([](Rect r,void* data) noexcept {
                        draw_line({.from={2,r.h-1.5f},.to={r.w-2,r.h-1.5f},.color=*static_cast<Color*>(data),.thickness=2});
                    },color);
                }
            }
            if (t.badge_color.a > 0u) {
                box({ .width = Sizing::fixed(7.0f), .height = Sizing::fixed(7.0f), .background = t.badge_color, .radius = Corners::all(3.5f) });
            }
            if (t.icon_id != kInvalidIcon) icon({ .icon_id = t.icon_id, .size_px = 14 });
            text(dock_tab_title(t), { .font_size_px = 12.5f, .wrap = false });
            if (t.dirty) {
                box({ .width = Sizing::fixed(6.0f), .height = Sizing::fixed(6.0f),
                      .background = d.tab_accent, .radius = Corners::all(3.0f) });
            }
            if (t.pinned) {
                box({ .width = Sizing::fixed(5.0f), .height = Sizing::fixed(5.0f),
                      .background = active_theme(ctx).text_muted, .radius = Corners::all(1.0f) });
            } else if (t.closable) {
                begin_box({ .id = close_id, .width = Sizing::fixed(14), .height = Sizing::fixed(20), .align_y = AlignY::Center });
                if(hovered(close_id))set_cursor(Cursor::Hand);
                const Color color=hovered(close_id)?active_theme(ctx).text_primary:active_theme(ctx).text_muted;
                draw_line({.from={3,6},.to={11,14},.color=color,.thickness=1.5f});
                draw_line({.from={11,6},.to={3,14},.color=color,.thickness=1.5f});end_box();
                if (clicked(close_id)) { t.open = false; c.move_pane = t.id; c.target = 0; }
            }
            DragPayloadView tab_payload = {};
            const bool tab_drop_here = ctx->drag.drop_pending && !ctx->drag.accepted_this_frame &&
                !ctx->drag.drop_outside_windows &&
                (ctx->drag.drop_owner_ui == nullptr || ctx->drag.drop_owner_ui == ctx->active_ui);
            const bool use_tab_drop_pos = tab_drop_here && ctx->drag.has_drop_logical_pos;
            const Vec2 tab_pt = use_tab_drop_pos ? ctx->drag.drop_logical_pos : ctx->active_ui->pointer_pos;
            const bool over_tab = use_tab_drop_pos
                ? hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, tab_id, tab_pt)
                : hovered(tab_id);
            if (peek_drag_payload(&tab_payload,kInternalDockDragKind) && over_tab) {
                const uint32_t src_dk = static_cast<uint32_t>(tab_payload.u64);
                const bool local_drag = (ctx->drag.source_window == ctx->active_window) && (src_dk == 0u || src_dk == d.id);
                const bool allowed = local_drag ? (tab_payload.u32 != t.id) : (dock_tab(s, tab_payload.u32) == nullptr);
                if (allowed) {
                    const Rect tr = element_bounds(tab_id);
                    Vec2 tab_local = { tab_pt.x - tr.x, tab_pt.y - tr.y };
                    (void)screen_to_element_local(tab_id, tab_pt, &tab_local);
                    const bool after = tab_local.x > tr.w * .5f;
                    const float ix = after ? tr.w-1 : 1;
                    draw_line({.from={ix,2},.to={ix,d.tab_bar_height_px-2},.color=d.tab_accent,.thickness=2,.foreground=true});
                    if (accept_drag_payload(tab_id,kInternalDockDragKind,&tab_payload)) {
                        c.move_pane=tab_payload.u32; c.target=t.id; c.reorder=true; c.insert_after=after;
                        c.source_dock_id = src_dk;
                        c.source_window = ctx->drag.source_window;
                    }
                }
            }
            end_box();
        }
        end_box(); n.active = dock_visible(s, leaf);
        DragPayloadView payload = {};
        const Rect r = element_bounds(leaf_id);
        const bool leaf_drop_here = ctx->drag.drop_pending && !ctx->drag.accepted_this_frame &&
            !ctx->drag.drop_outside_windows &&
            (ctx->drag.drop_owner_ui == nullptr || ctx->drag.drop_owner_ui == ctx->active_ui);
        const bool use_leaf_drop_pos = leaf_drop_here && ctx->drag.has_drop_logical_pos;
        const Vec2 p = use_leaf_drop_pos ? ctx->drag.drop_logical_pos : ctx->active_ui->pointer_pos;
        const bool over_leaf = use_leaf_drop_pos
            ? hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, leaf_id, p)
            : pointer_over_id(ctx->active_ui, leaf_id);
        Vec2 local_p = {};
        if (!c.reorder && r.w > 0.0f && r.h > 0.0f && peek_drag_payload(&payload, kInternalDockDragKind) &&
            over_leaf && screen_to_element_local(leaf_id, p, &local_p) &&
            local_p.x >= 0.0f && local_p.y >= 0.0f && local_p.x < r.w && local_p.y < r.h) {
            const uint32_t src_dk = static_cast<uint32_t>(payload.u64);
            const bool local_drag = (ctx->drag.source_window == ctx->active_window) && (src_dk == 0u || src_dk == d.id);
            const bool collision = !local_drag && (dock_tab(s, payload.u32) != nullptr);
            if (!collision) {
                const float x = local_p.x / r.w, y = local_p.y / r.h;
                DockZone z = DockZone::Center;
                if (x < .28f || x > .72f || y < .28f || y > .72f) {
                    const float dx = x < .5f ? x : 1-x, dy = y < .5f ? y : 1-y;
                    z = dx < dy ? (x < .5f ? DockZone::Left : DockZone::Right) : (y < .5f ? DockZone::Top : DockZone::Bottom);
                }
                uint32_t target = n.active;
                if (local_drag && target == payload.u32) {
                    target = 0;
                    for (const auto& tab : std::span(s->tabs,s->tab_cap))
                        if (tab.open && tab.leaf == leaf && tab.id != payload.u32) { target=tab.id; break; }
                }
                if (!target) z=DockZone::Center;
                const float cx=r.w*.5f, cy=r.h*.5f;
                const Vec2 centers[]={{cx,cy},{cx-32,cy},{cx+32,cy},{cx,cy-32},{cx,cy+32}};
                const DockZone zones[]={DockZone::Center,DockZone::Left,DockZone::Right,DockZone::Top,DockZone::Bottom};
                for (uint32_t j=0;j<5;++j) {
                    if (j && !target) continue;
                    const Rect hit={centers[j].x-13,centers[j].y-13,26,26};
                    if (hit.contains(local_p)) z=zones[j];
                }
                Rect hi = {0,0,r.w,r.h};
                if (z == DockZone::Left || z == DockZone::Right) { hi.w *= .5f; if (z == DockZone::Right) hi.x = hi.w; }
                if (z == DockZone::Top || z == DockZone::Bottom) { hi.h *= .5f; if (z == DockZone::Bottom) hi.y = hi.h; }
                const Theme& thm = active_theme(ctx);
                const Color drop_tint = Color::rgba8(d.tab_accent.r, d.tab_accent.g, d.tab_accent.b, 65u);
                const Color drop_active = Color::rgba8(d.tab_accent.r, d.tab_accent.g, d.tab_accent.b, 220u);
                draw_rect({ .rect = hi, .fill = drop_tint, .foreground = true });
                for (uint32_t j=0;j<5;++j) {
                    if (j && !target) continue;
                    draw_rect({.rect={centers[j].x-13,centers[j].y-13,26,26},
                        .fill=zones[j]==z ? drop_active : thm.bg_tooltip,
                        .radius=Corners::all(3),.border_color=d.tab_accent,.border_width=1,.foreground=true});
                    draw_line({.from={centers[j].x-5,centers[j].y},.to={centers[j].x+5,centers[j].y},.color=Color::white(),.foreground=true});
                    if (j==0 || j>=3) draw_line({.from={centers[j].x,centers[j].y-5},.to={centers[j].x,centers[j].y+5},.foreground=true});
                }
                if (target && accept_drag_payload(leaf_id, kInternalDockDragKind, &payload)) {
                    c.move_pane = payload.u32; c.target = target; c.zone = z;
                    c.source_dock_id = src_dk;
                    c.source_window = ctx->drag.source_window;
                }
            }
        }
        begin_box({ .axis = Axis::Col, .width = Sizing::percent(1), .height = Sizing::grow(), .shrink_height = true }); c.pane_open = true;
        if (n.active) return n.active;
        end_box(); end_box(); c.pane_open = false;
    }
    return 0;
}
void end_dock_space() noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->dock_cursor.space) return;
    auto& ui = *ctx->active_ui;
    auto& c = ui.dock_cursor;
    if (c.pane_open) { end_box(); end_box(); }
    while (c.depth) { auto& e = c.stack[--c.depth]; if (e.phase) { if (e.split_pushed) end_split(); else end_box(); } }
    end_box();
    const uint32_t id = c.desc.id, pane = c.move_pane, target = c.target; const DockZone zone = c.zone;
    const uint32_t src_dock_id = c.source_dock_id;
    SDL_Window* const src_window = c.source_window;
    auto* s = c.space; c.space = nullptr; c.pane_open = false; c.move_pane = 0; c.target = 0;
    c.source_dock_id = 0u; c.source_window = nullptr;
    const bool reorder=c.reorder, after=c.insert_after; c.reorder=false; c.insert_after=false;
    if (pane && target) {
        const bool external_pane = (src_window != ctx->active_window) || (src_dock_id != 0u && src_dock_id != id);
        if (external_pane) {
            if (src_dock_id != 0u && dock_tab(s, pane) == nullptr &&
                dock_transfer_pane(src_dock_id, id, pane, target, reorder ? DockZone::Center : zone, 0.5f,
                                   src_window, ctx->active_window) && reorder)
            {
                dock_reorder_pane(id, pane, target, after);
            }
        } else if (reorder) {
            dock_reorder_pane(id, pane, target, after);
        } else {
            dock_dock_pane(id, pane, target, zone);
        }
    } else if (pane) {
        auto* t = dock_tab(s, pane);
        if (t) dock_collapse(s, t->leaf);
        request_redraw(ctx);
    } else if (ctx->drag.drop_pending && !ctx->drag.accepted_this_frame &&
               ctx->drag.kind_hash == kInternalDockDragKind && ctx->drag.u32 != 0u) {
        const bool drop_in_this_window = !ctx->drag.drop_outside_windows &&
            (ctx->drag.drop_owner_ui == nullptr || ctx->drag.drop_owner_ui == ctx->active_ui);
        const bool inside_dock = drop_in_this_window && (ctx->drag.has_drop_logical_pos
            ? hitbox_point_reaches_id(ui.hitboxes.data, ui.hitboxes.count, id, ctx->drag.drop_logical_pos)
            : (hovered(id) || (ui.has_pointer && pointer_over_id(&ui, id))));
        if (inside_dock && dock_tab(s, ctx->drag.u32) == nullptr) {
            DragPayloadView empty_payload = {};
            if (accept_drag_payload(id, kInternalDockDragKind, &empty_payload)) {
                const uint32_t src_dk = static_cast<uint32_t>(empty_payload.u64);
                if (src_dk != 0u) {
                    (void)dock_transfer_pane(src_dk, id, empty_payload.u32, 0u, DockZone::Center, 0.5f,
                                             ctx->drag.source_window, ctx->active_window);
                }
            }
        } else if (!inside_dock && ctx->drag.source_window == ctx->active_window &&
                   (ctx->drag.u64 == 0u || static_cast<uint32_t>(ctx->drag.u64) == id)) {
            bool targets_other_dock = false;
            if (ctx->drag.drop_owner_ui != nullptr && ctx->drag.drop_owner_ui != ctx->active_ui) {
                const WindowUiState* dst_ui = ctx->drag.drop_owner_ui;
                const bool dst_has_ptr = ctx->drag.has_drop_logical_pos || dst_ui->has_event_pointer || dst_ui->has_pointer;
                const Vec2 dst_ptr = ctx->drag.has_drop_logical_pos
                    ? ctx->drag.drop_logical_pos
                    : (dst_ui->has_event_pointer ? dst_ui->event_pointer_pos : dst_ui->pointer_pos);
                if (dst_has_ptr) {
                    for (const auto& ds : std::span(dst_ui->dock_spaces, dst_ui->dock_space_count)) {
                        if (ds.id == 0u) continue;
                        if (hitbox_point_reaches_id(dst_ui->hitboxes.data, dst_ui->hitboxes.count, ds.id, dst_ptr)) {
                            targets_other_dock = true;
                            break;
                        }
                    }
                }
            } else if (!ctx->drag.drop_outside_windows && (ctx->drag.has_drop_logical_pos || ui.has_pointer)) {
                for (const auto& ds : std::span(ui.dock_spaces, ui.dock_space_count)) {
                    if (ds.id == 0u || ds.id == id) continue;
                    const bool over_other = ctx->drag.has_drop_logical_pos
                        ? hitbox_point_reaches_id(ui.hitboxes.data, ui.hitboxes.count, ds.id, ctx->drag.drop_logical_pos)
                        : pointer_over_id(&ui, ds.id);
                    if (over_other) {
                        targets_other_dock = true;
                        break;
                    }
                }
            }
            if (!targets_other_dock) {
                if (DockTabSlot* t = dock_tab(s, ctx->drag.u32)) {
                    const Str title = dock_tab_title(*t);
                    const uint32_t raw_cap = (title.length < static_cast<uint32_t>(sizeof(ui.dock_tear_off_title) - 1u))
                        ? title.length
                        : static_cast<uint32_t>(sizeof(ui.dock_tear_off_title) - 1u);
                    const uint32_t copy_len = raw_cap > 0u ? utf8_clamp_boundary(title.chars, title.length, raw_cap) : 0u;
                    if (copy_len > 0u) std::memcpy(ui.dock_tear_off_title, title.chars, copy_len);
                    ui.dock_tear_off_title[copy_len] = '\0';
                    const Vec2 tear_logical = ctx->drag.has_drop_logical_pos
                        ? ctx->drag.drop_logical_pos
                        : (ui.has_left_release_pos ? ui.left_release_pos : ui.pointer_pos);
                    Vec2 screen_pos = tear_logical;
                    if (ctx->drag.has_drop_screen_pos) {
                        screen_pos = ctx->drag.drop_screen_pos;
                    } else if (ctx->active_window) {
                        int wx = 0, wy = 0;
                        if (SDL_GetWindowPosition(ctx->active_window, &wx, &wy)) {
                            const float scale = logical_to_window_scale(ctx);
                            screen_pos = Vec2{
                                static_cast<float>(wx) + tear_logical.x * scale,
                                static_cast<float>(wy) + tear_logical.y * scale,
                            };
                        }
                    }
                    ui.pending_dock_tear_off = DockTearOffEvent{
                        .dock_id = id,
                        .pane_id = ctx->drag.u32,
                        .screen_pos = screen_pos,
                        .title = copy_len > 0u ? Str{ui.dock_tear_off_title, copy_len, false} : Str{},
                    };
                    ui.has_dock_tear_off = true;
                    ctx->drag.clear_drop();
                    ctx->drag.accepted_this_frame = true;
                    dock_detach_from_slot(s, ctx->drag.u32);
                    request_redraw(ctx);
                }
            }
        }
    }
}
namespace {
TableMetadata* table_metadata(Context* ctx, uint32_t id) noexcept {
    for (auto& m : std::span(ctx->active_ui->tables, ctx->active_ui->table_count)) if (m.id == id) return &m;
    return nullptr;
}
TableMetadata* table_metadata_get_or_create(Context* ctx, uint32_t id) noexcept {
    if (TableMetadata* existing = table_metadata(ctx, id)) return existing;
    auto& ui = *ctx->active_ui;
    if (ui.table_count == ui.table_cap) {
        const uint32_t cap = ui.table_cap ? ui.table_cap * 2u : 16u;
        void* p = std::realloc(ui.tables, size_t(cap) * sizeof(TableMetadata));
        if (!p) return nullptr;
        ui.tables = static_cast<TableMetadata*>(p);
        ui.table_cap = cap;
    }
    TableMetadata* created = &ui.tables[ui.table_count++];
    *created = {};
    created->id = id;
    return created;
}
bool table_metadata_ensure_cap(TableMetadata* m, uint32_t needed) noexcept {
    if (!m || needed > kMaxTableColumns) return false;
    if (needed <= m->cap) return true;
    uint32_t next = m->cap ? m->cap : 8u;
    while (next < needed) next *= 2u;
    if (next > kMaxTableColumns) next = kMaxTableColumns;
    auto* cids = static_cast<uint32_t*>(std::calloc(next, sizeof(uint32_t)));
    auto* w    = static_cast<float*>(std::calloc(next, sizeof(float)));
    auto* minw = static_cast<float*>(std::calloc(next, sizeof(float)));
    auto* maxw = static_cast<float*>(std::calloc(next, sizeof(float)));
    auto* ord  = static_cast<uint32_t*>(std::calloc(next, sizeof(uint32_t)));
    if (!cids || !w || !minw || !maxw || !ord) {
        std::free(cids); std::free(w); std::free(minw); std::free(maxw); std::free(ord);
        return false;
    }
    if (m->cap > 0u) {
        std::memcpy(cids, m->column_ids, size_t(m->cap) * sizeof(uint32_t));
        std::memcpy(w,    m->widths,     size_t(m->cap) * sizeof(float));
        std::memcpy(minw, m->min_widths, size_t(m->cap) * sizeof(float));
        std::memcpy(maxw, m->max_widths, size_t(m->cap) * sizeof(float));
        std::memcpy(ord,  m->column_order, size_t(m->cap) * sizeof(uint32_t));
    }
    for (uint32_t i = m->cap; i < next; ++i) ord[i] = i;
    std::free(m->column_ids); std::free(m->widths); std::free(m->min_widths);
    std::free(m->max_widths); std::free(m->column_order);
    m->column_ids = cids; m->widths = w; m->min_widths = minw; m->max_widths = maxw; m->column_order = ord;
    m->cap = next;
    return true;
}

void table_build_visual_order(const TableMetadata* meta, uint32_t count, uint32_t* out_order) noexcept {
    if (meta && meta->has_custom_order && count > 0u && count <= meta->cap && count <= kMaxTableColumns) {
        uint64_t seen[(kMaxTableColumns + 63u) / 64u] = {};
        bool valid = true;
        for (uint32_t i = 0u; i < count; ++i) {
            const uint32_t orig = meta->column_order[i];
            if (orig >= count || (seen[orig >> 6] & (1ULL << (orig & 63u))) != 0ULL) {
                valid = false;
                break;
            }
            seen[orig >> 6] |= (1ULL << (orig & 63u));
            out_order[i] = orig;
        }
        if (valid) return;
    }
    for (uint32_t i = 0u; i < count; ++i) out_order[i] = i;
}
float table_hscroll_x(Context* ctx, const TableDesc& d) noexcept {
    if (!d.horizontal_scroll) return 0.0f;
    const WidgetState* outer_ws = state_map_find(&ctx->active_ui->states, id_index(d.id, kTableOuterTag));
    return (outer_ws && outer_ws->scroll_pos.x > 0.0f) ? outer_ws->scroll_pos.x : 0.0f;
}
uint32_t table_effective_frozen(Context* ctx, const TableStackEntry& t) noexcept {
    if (!t.desc.horizontal_scroll) return 0u;
    const TableMetadata* meta = table_metadata(ctx, t.desc.id);
    if (!meta || meta->frozen_columns == 0u) return 0u;
    return meta->frozen_columns < t.count ? meta->frozen_columns : t.count;
}
uint32_t table_col_id(const TableDesc& d, uint32_t c) noexcept {
    return d.columns[c].id ? d.columns[c].id : id_index(d.id, kTableColTagBase + c);
}
void table_close_cell(Context* ctx, TableStackEntry& t) noexcept {
    if (!t.cell_open) return;
    end_box();
    t.cell_open = false;
    (void)ctx;
    if (t.cell_layer) { pop_layer(); t.cell_layer = false; }
}
void table_close_row(Context* ctx, TableStackEntry& t) noexcept {
    table_close_cell(ctx, t);
    if (t.row_open) { end_box(); t.row_open = false; }
}
}
struct TableHeaderPaint {
    uint32_t table_id, column;
    bool lines, sorted, descending;
    Color border, accent;
};
void paint_table_header(Rect bounds, void* data) noexcept {
    const auto& p=*static_cast<const TableHeaderPaint*>(data);
    Context* ctx=current_context();
    auto* meta=table_metadata(ctx,p.table_id);
    if (!meta || p.column >= meta->cap) return;
    meta->widths[p.column]=bounds.w;
    if (WidgetState* cws = state_map_find(&ctx->active_ui->states, meta->column_ids[p.column])) {
        if (WidgetCold* cwc = ensure_widget_cold(cws)) cwc->column_width = bounds.w;
    }
    if (p.lines) draw_line({.from={bounds.w-1,0},.to={bounds.w-1,bounds.h},.color=p.border});
    if (p.sorted) {
        const float x=bounds.w-14,y=bounds.h*.5f,dir=p.descending?3.0f:-3.0f;
        draw_line({.from={x-3,y-dir},.to={x,y+dir},.color=p.accent});
        draw_line({.from={x,y+dir},.to={x+3,y-dir},.color=p.accent});
    }
}
bool table_row_selected(const TableSelection& s,uint32_t row) noexcept {
    if(s.selected_words && row/64<s.word_count) return (s.selected_words[row/64] & (uint64_t(1)<<(row%64)))!=0;
    return s.focused_row && *s.focused_row==row;
}
namespace {
void table_select_row(const TableDesc& d,uint32_t row,bool extend,bool toggle) noexcept {
    auto* ws=state_map_find(&current_context()->active_ui->states,d.id);
    WidgetCold* tc = ensure_widget_cold(ws);
    if (!tc) return;
    const TableSelection& s=d.selection;
    uint32_t& focus=s.focused_row ? *s.focused_row : tc->table_focus_row;
    uint32_t& anchor=s.anchor_row ? *s.anchor_row : tc->table_anchor_row;
    if(anchor>=d.item_count || !extend) anchor=row;
    focus=row;
    if(s.selected_words) {
        if(!extend && !toggle) std::memset(s.selected_words,0,size_t(s.word_count)*sizeof(uint64_t));
        if(extend) {
            if(!toggle) std::memset(s.selected_words,0,size_t(s.word_count)*sizeof(uint64_t));
            const uint32_t first=std::min(row,anchor),last=std::max(row,anchor);
            for(uint32_t i=first;i<=last;++i) s.selected_words[i/64]|=uint64_t(1)<<(i%64);
        } else if(toggle) s.selected_words[row/64]^=uint64_t(1)<<(row%64);
        else s.selected_words[row/64]|=uint64_t(1)<<(row%64);
    }
    request_redraw(current_context());
}
}
namespace {
struct TableSpanSlotPaint {
    uint32_t table_id, column, cid;
};
void paint_table_span_slot(Rect bounds, void* data) noexcept {
    const auto& p = *static_cast<const TableSpanSlotPaint*>(data);
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return;
    if (TableMetadata* meta = table_metadata(ctx, p.table_id)) {
        if (p.column < meta->cap) meta->widths[p.column] = bounds.w;
    }
    if (WidgetState* cws = state_map_find(&ctx->active_ui->states, p.cid)) {
        if (WidgetCold* cwc = ensure_widget_cold(cws)) cwc->column_width = bounds.w;
    }
}
struct TableSpanGripPaint { Color color; };
void paint_table_span_grip(Rect bounds, void* data) noexcept {
    const auto& p = *static_cast<const TableSpanGripPaint*>(data);
    const float x = bounds.w * 0.5f;
    draw_line({ .from = {x, 3.0f}, .to = {x, bounds.h - 3.0f}, .color = p.color, .thickness = 2.0f });
}
}

static TableResult begin_table_span(const TableDesc& desc_in) noexcept {
    Context* ctx = current_context();
    const uint32_t col_count = static_cast<uint32_t>(desc_in.columns.size());
    const uint32_t row_count = desc_in.span_row_count ? desc_in.span_row_count : desc_in.item_count;
    if (!row_count || row_count > UINT16_MAX || desc_in.spans.size() > uint64_t(row_count) * col_count) return {};
    const uint32_t span_count = static_cast<uint32_t>(desc_in.spans.size());
    if (!std::isfinite(desc_in.header_height_px) || desc_in.header_height_px < 0.0f) return {};
    if (uint64_t(row_count) * uint64_t(col_count) > 4u * 1024u * 1024u) return {};
    const Theme& thm = active_theme(ctx);
    TableDesc desc = desc_in;
    desc.background = resolve_theme_color(desc.background, thm.bg_table);
    desc.border_color = resolve_theme_color(desc.border_color, thm.border_line);
    desc.radius = resolve_theme_corners(desc.radius, Corners::all(0.0f));
    auto* metadata = table_metadata_get_or_create(ctx, desc.id);
    if (!metadata || !table_metadata_ensure_cap(metadata, col_count) || !ensure_table_stack(ctx->active_ui)) return {};
    auto* arena_cols = ctx->frame_arena.alloc_uninit<TableColumnDesc>(col_count);
    auto* arena_tracks = ctx->frame_arena.alloc_uninit<GridTrack>(col_count);
    auto* arena_widths = ctx->frame_arena.alloc_uninit<float>(col_count);
    auto* arena_spans = ctx->frame_arena.alloc_uninit<TableSpan>(span_count);
    auto* occupancy = ctx->frame_arena.alloc_uninit<uint8_t>(size_t(row_count) * col_count);
    if (!arena_cols || !arena_tracks || !arena_widths || !arena_spans || !occupancy) return {};
    std::memset(occupancy, 0, size_t(row_count) * col_count);
    for (uint32_t i = 0; i < span_count; ++i) {
        const TableSpan& sp = desc_in.spans[i];
        if (!sp.id || sp.row >= INT16_MAX || sp.row_span == 0 || sp.col_span == 0 || sp.column >= col_count || sp.row >= row_count ||
            uint32_t(sp.column) + sp.col_span > col_count || uint32_t(sp.row) + sp.row_span > row_count) return {};
        for (uint32_t r = sp.row; r < uint32_t(sp.row) + sp.row_span; ++r)
            for (uint32_t c = sp.column; c < uint32_t(sp.column) + sp.col_span; ++c) {
                uint8_t& cell = occupancy[size_t(r) * col_count + c];
                if (cell) return {};
                cell = 1;
            }
        arena_spans[i] = sp;
    }
    auto* ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
    if (!ws) return {};
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth++];
    t = TableStackEntry{};
    t.desc = desc;
    t.columns = arena_cols; t.tracks = arena_tracks; t.col_widths = arena_widths;
    t.count = col_count;
    t.desc.spans = {arena_spans, span_count};
    for (uint32_t c = 0; c < col_count; ++c) t.columns[c] = desc_in.columns[c];
    t.desc.columns = {t.columns, t.count};
    for (uint32_t c = 0; c < col_count; ++c) {
        const auto& col = t.columns[c];
        const uint32_t cid = table_col_id(t.desc, c), rid = id_index(cid, 0x7600u);
        state_map_get_or_insert(*ctx->active_ui, rid);
        auto* cw = state_map_get_or_insert(*ctx->active_ui, cid);
        WidgetCold* cwc = cw ? ensure_widget_cold(cw) : nullptr;
        if (!cwc) { --ctx->active_ui->table_depth; return {}; }
        if (metadata->count != 0u && metadata->count != t.count && col.id == 0u) cwc->column_override = false;
        const bool active = ctx->active_ui->active_id == rid;
        cwc->column_resizing = active;
        if (col.resizable) {
            const WidgetState* resize_state = state_map_find(&ctx->active_ui->states, rid);
            if (double_clicked(rid)) { cwc->column_override = false; request_redraw(ctx); }
            else if (resize_state && resize_state->pressed_this_frame) { cwc->column_grab = ctx->active_ui->pointer_pos.x - (cwc->column_width > 0 ? cwc->column_width : col.width); }
            else if (active && ctx->active_ui->prev_pointer_down) {
                cwc->column_width = clamp_range(ctx->active_ui->pointer_pos.x - cwc->column_grab, col.min_width, col.max_width);
                cwc->column_override = true; request_redraw(ctx);
            }
            if (active || hovered(rid)) ctx->active_ui->desired_cursor = Cursor::ResizeEW;
            if (focused(rid)) {
                float delta = 0.0f;
                if (key_pressed(SDLK_LEFT, true)) delta = -12.0f;
                else if (key_pressed(SDLK_RIGHT, true)) delta = 12.0f;
                if (delta != 0.0f) {
                    const float base = cwc->column_width > 0 ? cwc->column_width : col.width;
                    cwc->column_width = clamp_range(base + delta, col.min_width, col.max_width);
                    cwc->column_override = true;
                    request_redraw(ctx);
                }
            }
        }
        if (cwc->column_override || col.sizing == TableColumnSizing::Fixed) {
            t.col_widths[c] = clamp_range(cwc->column_override ? cwc->column_width : col.width, col.min_width, col.max_width);
            t.tracks[c] = GridTrack::px(t.col_widths[c]);
        } else {
            t.tracks[c] = GridTrack::fr(col.width > 0 ? col.width : 1, col.min_width, col.max_width);
            t.col_widths[c] = cwc->column_width > 0 ? cwc->column_width : col.min_width;
        }
    }
    metadata->count = t.count;
    for (uint32_t c = 0; c < col_count; ++c) {
        metadata->widths[c] = t.col_widths[c];
        metadata->column_ids[c] = table_col_id(t.desc, c);
        metadata->min_widths[c] = t.columns[c].min_width;
        metadata->max_widths[c] = t.columns[c].max_width;
    }
    begin_box({ .id = desc.id, .axis = Axis::Col, .width = desc.width, .height = desc.height,
        .padding = desc.padding, .background = desc.background, .border_color = desc.border_color,
        .border_width = desc.border_width, .radius = desc.radius });
    begin_box({ .id = id_index(desc.id, 0x7404u), .axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::fit(),
        .grid_tracks = {t.tracks, t.count} });
    a11y_semantic(desc.id, A11yRole::Table, {}, 0, 0u);
    return { .opened = true };
}

TableResult begin_table(const TableDesc& desc_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !desc_in.id || desc_in.columns.empty() || desc_in.columns.size() > kMaxTableColumns || ctx->active_ui->table_depth == 8 ||
        !std::isfinite(desc_in.header_font_size_px) || desc_in.header_font_size_px <= 0 || !std::isfinite(desc_in.row_height_px) || desc_in.row_height_px <= 0) return {};
    if(desc_in.selection.selected_words && desc_in.selection.word_count < (uint64_t(desc_in.item_count)+63)/64) return {};
    for (const auto& col : desc_in.columns) if (!std::isfinite(col.width) || !std::isfinite(col.min_width) || !std::isfinite(col.max_width) || col.min_width < 0 || col.max_width < col.min_width) return {};
    if (!desc_in.spans.empty()) return begin_table_span(desc_in);
    const Theme& thm = active_theme(ctx);
    TableDesc desc = desc_in;
    desc.row_height_px=clamp_range(desc.row_height_px,1,16384);
    desc.row_gap_px=std::isfinite(desc.row_gap_px) && desc.row_gap_px>0 ? float(to_u16_round(desc.row_gap_px)) : 0;
    desc.background = resolve_theme_color(desc.background, thm.bg_table);
    desc.header_background = resolve_theme_color(desc.header_background, thm.bg_elevated);
    desc.zebra_color = resolve_theme_color(desc.zebra_color, thm.zebra_row);
    desc.selected_row_color = resolve_theme_color(desc.selected_row_color, thm.surface_selected);
    desc.hover_row_color = resolve_theme_color(desc.hover_row_color, thm.selection_hover);
    desc.border_color = resolve_theme_color(desc.border_color, thm.border_line);
    desc.radius = resolve_theme_corners(desc.radius, Corners::all(thm.radius_table_px));
    auto* metadata = table_metadata_get_or_create(ctx, desc.id);
    const uint32_t col_count = static_cast<uint32_t>(desc.columns.size());
    if (!metadata || !table_metadata_ensure_cap(metadata, col_count) || !ensure_table_stack(ctx->active_ui)) return {};
    auto* arena_cols   = ctx->frame_arena.alloc_uninit<TableColumnDesc>(col_count);
    auto* arena_tracks = ctx->frame_arena.alloc_uninit<GridTrack>(col_count);
    auto* arena_widths = ctx->frame_arena.alloc_uninit<float>(col_count);
    auto* arena_order  = ctx->frame_arena.alloc_uninit<uint32_t>(col_count);
    if (!arena_cols || !arena_tracks || !arena_widths || !arena_order) return {};
    auto* ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
    WidgetCold* tc = ensure_widget_cold(ws);
    if (!tc) return {};
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth++];
    t = TableStackEntry{};
    t.desc = desc;
    t.columns = arena_cols;
    t.tracks = arena_tracks;
    t.col_widths = arena_widths;
    t.vis_order = arena_order;
    t.count = col_count;
    if (metadata->count != 0u && metadata->count != t.count && metadata->column_ids && metadata->column_ids[0] != 0u) {
        metadata->has_custom_order = false;
    }
    table_build_visual_order(metadata, t.count, t.vis_order);
    t.pinned = table_effective_frozen(ctx, t);
    if (desc.horizontal_scroll) {
        uint32_t left = 0, right = 0;
        for (const auto& col : desc_in.columns) { left += col.pin < 0; right += col.pin > 0; }
        if (left || right) {
            auto* grouped = ctx->frame_arena.alloc_uninit<uint32_t>(t.count);
            if (!grouped) { --ctx->active_ui->table_depth; return {}; }
            uint32_t l = 0, mid = left, r = t.count - right;
            for (uint32_t i = 0; i < t.count; ++i) {
                const uint32_t src = t.vis_order[i];
                const auto pin = desc_in.columns[src].pin;
                grouped[pin < 0 ? l++ : pin > 0 ? r++ : mid++] = src;
            }
            t.vis_order = grouped; t.pinned = left; t.trailing = right;
        }
    }
    const uint32_t* vis_order = t.vis_order;
    for (uint32_t vis = 0u; vis < t.count; ++vis) t.columns[vis] = desc_in.columns[vis_order[vis]];
    t.desc.columns = {t.columns, t.count};
    if (!tc->table_initialized || tc->table_sort_column >= t.count) {
        tc->table_initialized = true; tc->table_sort_column = desc.default_sort_column < t.count ? desc.default_sort_column : 0;
        tc->table_sort_descending = desc.default_sort_descending;
    }
    TableResult result = { .sort_column = tc->table_sort_column, .sort_descending = tc->table_sort_descending, .sort_changed = tc->table_sort_changed };
    tc->table_sort_changed = false;
    if(desc.keyboard_navigation && focused(desc.id) && desc.item_count) {
        const uint32_t current=desc.selection.focused_row ? *desc.selection.focused_row : tc->table_focus_row;
        uint32_t next=current<desc.item_count ? current : 0;
        const uint32_t page=uint32_t(std::fmax(1,std::floor(ws->viewport_dim.y/(desc.row_height_px+desc.row_gap_px))));
        bool moved=false;
        if(key_pressed(SDLK_DOWN,true)) {if(current<desc.item_count && next+1<desc.item_count) ++next;moved=true;}
        if(key_pressed(SDLK_UP,true)) {if(next>0) --next;moved=true;}
        if(key_pressed(SDLK_PAGEDOWN,true)) {next+=std::min(page,desc.item_count-1-next);moved=true;}
        if(key_pressed(SDLK_PAGEUP,true)) {next-=std::min(page,next);moved=true;}
        if(key_pressed(SDLK_HOME)) {next=0;moved=true;}
        if(key_pressed(SDLK_END)) {next=desc.item_count-1;moved=true;}
        if(moved) {
            table_select_row(desc,next,(key_mods()&Mod_Shift)!=0,(key_mods()&Mod_Primary)!=0);
            const double top=double(next)*(desc.row_height_px+desc.row_gap_px);
            if(top<tc->vscroll_pos_y || top+desc.row_height_px>tc->vscroll_pos_y+ws->viewport_dim.y)
                table_scroll_to_row(desc.id,next,desc.row_height_px,top<tc->vscroll_pos_y ? AlignY::Top : AlignY::Bottom);
        }
        if((key_mods()&Mod_Primary) && key_pressed(SDLK_A) && desc.selection.selected_words) {
            const uint32_t words=desc.item_count/64u+(desc.item_count%64u!=0);
            std::memset(desc.selection.selected_words,0xFF,size_t(words)*sizeof(uint64_t));
            if(desc.item_count%64) desc.selection.selected_words[words-1]&=(uint64_t(1)<<(desc.item_count%64))-1;
            request_redraw(ctx);
        }
    }
    const uint32_t outer_id = id_index(desc.id, kTableOuterTag);
    const bool table_rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    const float gutter = desc.show_scrollbar ? (table_rtl ? (kSbHitWidth + kSbMargin) : 10.0f) : 0.0f;
    bool resizing = false;
    for (uint32_t vis = 0u; vis < t.count; ++vis) {
        const uint32_t orig = vis_order[vis];
        const auto& col = t.columns[vis]; const uint32_t cid = table_col_id(desc_in, orig), rid = id_index(cid, 0x7600u);
        state_map_get_or_insert(*ctx->active_ui, rid);
        auto* cw = state_map_get_or_insert(*ctx->active_ui, cid);
        WidgetCold* cwc = ensure_widget_cold(cw);
        if (!cwc) continue;
        if (metadata->count != 0 && metadata->count != t.count && col.id == 0) cwc->column_override = false;
        const bool active = ctx->active_ui->active_id == rid;
        const bool ended = cwc->column_resizing && !active;
        cwc->column_resizing = active;
        if (col.resizable) {
            const WidgetState* resize_state = state_map_find(&ctx->active_ui->states, rid);
            if (double_clicked(rid)) { cwc->column_override = false; request_redraw(ctx); }
            else if (resize_state && resize_state->pressed_this_frame) { cwc->column_grab = ctx->active_ui->pointer_pos.x - (cwc->column_width > 0 ? cwc->column_width : col.width); }
            else if (active && ctx->active_ui->prev_pointer_down) {
                cwc->column_width = clamp_range(ctx->active_ui->pointer_pos.x - cwc->column_grab, col.min_width, col.max_width);
                cwc->column_override = true; request_redraw(ctx);
            }
            if (active || hovered(rid)) ctx->active_ui->desired_cursor = Cursor::ResizeEW;
        }
        resizing = resizing || active || ended;
        if (cwc->column_override || col.sizing == TableColumnSizing::Fixed) {
            t.col_widths[vis] = clamp_range(cwc->column_override ? cwc->column_width : col.width, col.min_width, col.max_width);
            t.tracks[vis] = GridTrack::px(t.col_widths[vis]);
        } else {
            t.tracks[vis] = GridTrack::fr(col.width > 0 ? col.width : 1,col.min_width,col.max_width);
            t.col_widths[vis] = cwc->column_width > 0 ? cwc->column_width : col.min_width;
        }
    }
    float content_min=desc.padding.left+desc.padding.right+gutter;
    for(uint32_t vis=0u;vis<t.count;++vis) content_min+=t.tracks[vis].kind==SizingKind::Fixed ? t.col_widths[vis] : t.columns[vis].min_width;
    if(!desc.horizontal_scroll) content_min=0;
    begin_box({ .id = id_index(desc.id,0x7402u), .axis = Axis::Col, .width = desc.width.kind == SizingKind::Grow ? Sizing::percent(1) : desc.width, .height = desc.height, .shrink_height = true });
    begin_box({ .id = outer_id, .axis = Axis::Col, .width = desc.width, .height = desc.height,
        .padding={0,0,0,desc.horizontal_scroll ? 12.0f : 0.0f},
        .background = desc.background, .border_color = desc.border_color, .border_width = desc.border_width, .radius = desc.radius,
        .clip_children = true, .scroll_x=desc.horizontal_scroll,.show_scrollbar=desc.show_scrollbar, .shrink_height = true });
    const float hscroll_x = table_hscroll_x(ctx, desc);
    const uint32_t frozen_count = t.pinned;
    const auto* scroll = state_map_find(&ctx->active_ui->states, outer_id);
    const float maximum = scroll && scroll->last_box_logical.w > 0.f ? scroll->scroll_max.x :
        (desc.width.kind == SizingKind::Fixed ? std::fmax(0.f, content_min - desc.width.value) : 0.f);
    t.pin_left = hscroll_x;
    t.pin_right = std::fmin(0.f, hscroll_x - maximum);
    const auto header_track = GridTrack::px(desc.header_height_px);
    begin_box({ .id = id_index(desc.id, kTableHeaderTag), .width = Sizing::grow(content_min), .height = Sizing::fixed(desc.header_height_px),
        .padding = {desc.padding.left + (table_rtl ? gutter : 0.0f), desc.padding.right + (table_rtl ? 0.0f : gutter), 0, 0},
        .background = desc.header_background, .grid_tracks = {t.tracks,t.count}, .shrink_width = true,
        .grid_row_tracks = {&header_track,1} });
    for (uint32_t vis = 0u; vis < t.count; ++vis) {
        const uint32_t orig = vis_order[vis];
        const auto& col = t.columns[vis]; const uint32_t cid = table_col_id(desc_in, orig), hid = id_index(cid, 0x7601u), rid = id_index(cid, 0x7600u);
        auto* cw = state_map_find(&ctx->active_ui->states, cid);
        if (WidgetCold* cwc = ensure_widget_cold(cw)) cwc->column_width = t.col_widths[vis];
        const bool focusable_header = desc.keyboard_navigation && col.sortable;
        if (!focusable_header && focused(hid)) request_focus(0u);
        const bool header_kbd = focusable_header && focused(hid) && ctx->active_ui->ime_preedit.count == 0u &&
            (consume_key_pressed(SDLK_RETURN) || consume_key_pressed(SDLK_KP_ENTER) || consume_key_pressed(SDLK_SPACE));
        if (col.sortable && (clicked(hid) || header_kbd) && !resizing) {
            result.sort_descending = result.sort_column == orig ? !result.sort_descending : true;
            result.sort_column = orig; result.sort_changed = true;
        }
        const float shift = vis < frozen_count ? t.pin_left : vis >= t.count - t.trailing ? t.pin_right : 0.f;
        const bool pin_frozen = shift != 0.f;
        Color hdr_frozen_bg = {};
        if (pin_frozen) {
            const Color base_bg = desc.background.a == 255u
                ? desc.background
                : Color::blend_over(thm.bg_canvas, desc.background);
            hdr_frozen_bg = desc.header_background.a == 255u
                ? desc.header_background
                : Color::blend_over(base_bg, desc.header_background);
            push_layer({ .translate = { shift, 0.0f } });
        }
        begin_box({ .id = hid, .width = Sizing::grow(), .height = Sizing::grow(),
            .padding = {desc.cell_padding_x, desc.cell_padding_x + (col.sortable && result.sort_column == orig ? 18.0f : 0.0f), 0, 0},
            .align_x = col.align_x, .align_y = AlignY::Center,
            .background = pin_frozen ? hdr_frozen_bg : Color{},
            .clip_children = true, .focusable = focusable_header,
            .position_mode = pin_frozen ? PositionMode::Sticky : PositionMode::Flow });
        text(col.title, { .font_size_px = desc.header_font_size_px, .wrap = false, .ellipsis = true });
        auto* paint=ctx->frame_arena.alloc<TableHeaderPaint>();
        if (paint) {
            *paint={desc.id,orig,desc.show_column_lines || (vis + 1u == frozen_count && frozen_count < t.count),col.sortable && result.sort_column==orig,result.sort_descending,desc.border_color,thm.accent};
            draw_after_layout(paint_table_header,paint);
        }
        if (col.resizable) box({ .id = rid, .width = Sizing::fixed(6), .height = Sizing::fixed(desc.header_height_px),
            .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopRight, .anchor_parent = Anchor::TopRight, .floating_offset = {0,0} });
        end_box();
        if (pin_frozen) pop_layer();
    }
    end_box();
    ws = state_map_find(&ctx->active_ui->states, desc.id);
    if (WidgetCold* tcold = ensure_widget_cold(ws)) {
        tcold->table_sort_column = result.sort_column; tcold->table_sort_descending = result.sort_descending;
    }
    metadata->count = t.count;
    for (uint32_t vis = 0u; vis < t.count; ++vis) {
        const uint32_t orig = vis_order[vis];
        metadata->widths[orig] = t.col_widths[vis];
        metadata->column_ids[orig] = table_col_id(desc_in, orig);
        metadata->min_widths[orig] = t.columns[vis].min_width;
        metadata->max_widths[orig] = t.columns[vis].max_width;
    }
    begin_box({ .axis = Axis::Col, .width = Sizing::grow(content_min), .height = Sizing::grow(), .shrink_width = true, .shrink_height=true });
    result.slice = begin_virtual_list({ .id = desc.id, .item_count = desc.item_count, .item_height_px = desc.row_height_px,
        .row_gap_px = desc.row_gap_px, .overscan_rows = desc.overscan_rows, .width = Sizing::grow(), .height = Sizing::grow(),
        .padding = desc.padding, .background = Color::transparent(), .border_width = 0, .show_scrollbar = desc.show_scrollbar, .scroll_fade_px=desc.scroll_fade_px });
    if (LayoutNode* open_n = layout_engine_open_node(ctx->active_ui->layout)) {
        open_n->shrink_width = true;
        // The list viewport must shrink inside the clipped table body. Its rows
        // describe scrollable content, not a minimum height for the table.
        open_n->shrink_height = true;
    }
    // Rows own the horizontal insets, including the scrollbar gutter. Keep the list's vertical padding.
    ws=state_map_find(&ctx->active_ui->states,desc.id);
    const WidgetState* outer_ws = desc.horizontal_scroll ? state_map_find(&ctx->active_ui->states, outer_id) : nullptr;
    if (WidgetCold* tcold = ensure_widget_cold(ws)) {
        const bool has_outer = (outer_ws && outer_ws->last_box_logical.w > 1.0f);
        tcold->vscrollbar_right_edge_x = has_outer
            ? (outer_ws->last_box_logical.x + outer_ws->last_box_logical.w)
            : 0.0f;
        tcold->vscrollbar_left_edge_x = has_outer
            ? outer_ws->last_box_logical.x
            : 0.0f;
        tcold->has_vscrollbar_left_edge = has_outer;
    }
    ws->is_focusable=desc.keyboard_navigation;
    if(desc.keyboard_navigation && reserve_focus(ctx->active_ui)) ctx->active_ui->focus_order[ctx->active_ui->focus_count++]=desc.id;
    a11y_semantic(desc.id,A11yRole::Table,{},0,desc.keyboard_navigation ? 1u : 0u);
    if (LayoutNode* open_n = layout_engine_open_node(ctx->active_ui->layout)) {
        open_n->cfg.padding.left = 0.0f;
        open_n->cfg.padding.right = 0.0f;
    }
    // Compute once per table, not once per row. Keep full grid tracks for the
    // scroll extent and skip only body content. Fractional widths are resolved
    // by layout later; use the complete row when positions are uncertain.
    t.body_first = frozen_count;
    t.body_end = t.count;
    if (desc.horizontal_scroll && !table_rtl && t.count <= 32767u) {
        const float view = desc.width.kind == SizingKind::Fixed ? desc.width.value : float(ctx->active_ui->viewport_w);
        float x = desc.padding.left;
        uint32_t first = t.count, end = t.count;
        bool fixed = true;
        for (uint32_t col = 0; col < t.count; ++col) {
            if (t.tracks[col].kind != SizingKind::Fixed) { fixed = false; break; }
            if (x > hscroll_x + view && end == t.count) end = col;
            x += t.col_widths[col];
            if (x >= hscroll_x && first == t.count) first = col;
        }
        if (fixed && view > 0.f) {
            t.body_first = first > frozen_count ? first - 1u : frozen_count;
            t.body_end = std::max(frozen_count, end < t.count ? end + 1u : end);
        }
    }
    t.cursor_row = result.slice.first_index; t.end_row = result.slice.end_index;
    result.opened = true;
    return result;
}
bool table_next_row(uint32_t* out, Color bg, Color border) noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->table_depth) return false;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1]; if (!t.desc.spans.empty()) return false; table_close_row(ctx, t);
    if (t.cursor_row >= t.end_row) return false;
    const auto& d = t.desc; const uint32_t row = t.cursor_row++, rid = id_index(d.id, 0x100000u + row);
    if (out) *out = row;
    if(clicked(rid)) {
        table_select_row(d,row,(key_mods()&Mod_Shift)!=0,(key_mods()&Mod_Primary)!=0);
        if(d.keyboard_navigation) request_focus(d.id);
    }
    Color row_color = bg.a ? bg : ((row & 1u) ? d.zebra_color : Color{});
    const bool selected=table_row_selected(d.selection,row);
    if(selected) row_color=d.selected_row_color;
    if (hovered(rid)) {
        const Color under = row_color.a ? row_color : d.background;
        row_color = Color::blend_over(under,d.hover_row_color);
    }
    const bool row_rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    const float row_gutter = d.show_scrollbar ? (row_rtl ? (kSbHitWidth + kSbMargin) : 10.0f) : 0.0f;
    const auto row_track = GridTrack::px(d.row_height_px);
    begin_box({ .id = rid, .width = Sizing::grow(), .height = Sizing::fixed(d.row_height_px),
        .padding = {d.padding.left + (row_rtl ? row_gutter : 0.0f), d.padding.right + (row_rtl ? 0.0f : row_gutter), 0, 0},
        .background = row_color,
        .border_color = border, .border_width = border.a ? 1.0f : 0.0f, .grid_tracks = {t.tracks,t.count}, .shrink_width = true,
        .grid_row_tracks = {&row_track,1} });
    t.row_bg = bg;
    t.col_cursor = 0; t.row_open = true; return true;
}
TableRowResult table_row_result(uint32_t table_id, uint32_t row_index) noexcept {
    if (!table_id || row_index > UINT32_MAX - 0x100000u) return {};
    const uint32_t rid = id_index(table_id, 0x100000u + row_index);
    return {rid, hovered(rid), pressed(rid), clicked(rid), double_clicked(rid), right_clicked(rid)};
}
static bool table_advance_column(uint32_t* source) noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->table_depth) return false;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1]; if (!t.desc.spans.empty() || !t.row_open) return false;
    table_close_cell(ctx, t);
    if (source && t.col_cursor == t.pinned) t.col_cursor = std::min(t.body_first, t.count - t.trailing);
    if (source && t.col_cursor >= t.body_end && t.col_cursor < t.count - t.trailing) t.col_cursor = t.count - t.trailing;
    if (t.col_cursor >= t.count) return false;
    const uint32_t vis = t.col_cursor++;
    const uint32_t orig = t.vis_order[vis];
    if (source) *source = orig;
    const uint32_t row = t.cursor_row - 1u;
    const uint32_t rid = id_index(t.desc.id, 0x100000u + row);
    const float shift = vis < t.pinned ? t.pin_left : vis >= t.count - t.trailing ? t.pin_right : 0.f;
    const bool pin_frozen = shift != 0.f;
    Color cell_bg = {};
    if (pin_frozen) {
        const auto& d = t.desc;
        Color row_color = t.row_bg.a ? t.row_bg : ((row & 1u) ? d.zebra_color : Color{});
        const bool selected = table_row_selected(d.selection, row);
        if (selected) row_color = d.selected_row_color;
        if (hovered(rid)) {
            const Color under = row_color.a ? row_color : d.background;
            row_color = Color::blend_over(under, d.hover_row_color);
        }
        const Color opaque_base = d.background.a == 255u
            ? d.background
            : Color::blend_over(active_theme(ctx).bg_canvas, d.background);
        cell_bg = row_color.a == 255u ? row_color : Color::blend_over(opaque_base, row_color);
        push_layer({ .translate = { shift, 0.0f } });
        t.cell_layer = true;
    }
    begin_box({ .id = id_index(rid, orig), .width = Sizing::grow(), .height = Sizing::grow(),
        .padding = Padding::xy(t.desc.cell_padding_x, 0), .align_x = t.columns[vis].align_x, .align_y = AlignY::Center,
        .background = cell_bg, .clip_children = true, .pointer_passthrough = true,
        .position_mode = pin_frozen ? PositionMode::Sticky : PositionMode::Flow,
        .grid_col_start = static_cast<int16_t>(source && (t.body_first > t.pinned || t.trailing) ? vis + 1u : 0u) });
    t.cell_open = true; return true;
}
bool table_next_column() noexcept { return table_advance_column(nullptr); }
bool table_next_visible_column(uint32_t* source_index) noexcept {
    return source_index && table_advance_column(source_index);
}
void table_reveal_cell(uint32_t row, uint32_t source_column) noexcept {
    auto* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->table_depth) return;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    if (!t.desc.spans.empty() || row >= t.desc.item_count || source_column >= t.count) return;
    const float stride = t.desc.row_height_px + t.desc.row_gap_px;
    if (const auto* body = state_map_find(&ctx->active_ui->states, t.desc.id)) {
        if (const auto* cold = body->cold) {
            const double y = double(row) * stride;
            if (y < cold->vscroll_pos_y || y + stride > cold->vscroll_pos_y + body->viewport_dim.y)
                table_scroll_to_row(t.desc.id, row, stride, AlignY::Center);
        }
    }
    const auto outer = id_index(t.desc.id, kTableOuterTag);
    const auto* scroll = state_map_find(&ctx->active_ui->states, outer);
    if (!scroll || !t.desc.horizontal_scroll) return;
    float x = 0.f, left = 0.f, right = 0.f, start = 0.f, width = 0.f;
    for (uint32_t vis = 0; vis < t.count; ++vis) {
        if (vis < t.pinned) left += t.col_widths[vis];
        else if (vis >= t.count - t.trailing) right += t.col_widths[vis];
        else if (t.vis_order[vis] == source_column) { start = x; width = t.col_widths[vis]; }
        x += t.col_widths[vis];
    }
    if (width <= 0.f) return;
    const float pos = scroll->scroll_pos.x;
    const float edge = scroll->viewport_dim.x - right - t.desc.padding.right - (t.desc.show_scrollbar ? 10.f : 0.f);
    const float dest = start < pos + left ? start - left : start + width > pos + edge ? start + width - edge : pos;
    if (dest != pos) set_scroll_offset(outer, {dest, 0.f});
}
void end_table() noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->table_depth) return;
    auto& stack_top = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    if (!stack_top.desc.spans.empty()) {
        if (stack_top.span_cell_open) { end_box(); stack_top.span_cell_open = false; }
        auto& t = ctx->active_ui->table_stack[--ctx->active_ui->table_depth];
        end_box(); // grid container
        const Theme& thm = active_theme(ctx);
        begin_box({ .id = id_index(t.desc.id, 0x7405u), .axis = Axis::Row, .width = Sizing::grow(), .height = Sizing::fixed(t.desc.header_height_px),
            .z_index = 4, .pointer_passthrough = true, .grid_tracks = {t.tracks, t.count},
            .position_mode = PositionMode::Absolute,
            .insets = {0.0f, 0.0f, 0.0f, 0.0f, static_cast<uint8_t>(InsetFlag_Left | InsetFlag_Top | InsetFlag_Right)} });
        for (uint32_t c = 0; c < t.count; ++c) {
            const auto& col = t.columns[c];
            const uint32_t cid = table_col_id(t.desc, c), rid = id_index(cid, 0x7600u);
            begin_box({ .id = id_index(t.desc.id, 0x7410u + c), .width = Sizing::grow(), .height = Sizing::grow(),
                .z_index = 4, .pointer_passthrough = true, .grid_col_start = static_cast<int16_t>(c + 1u) });
            if (auto* sp = ctx->frame_arena.alloc<TableSpanSlotPaint>()) {
                *sp = { t.desc.id, c, cid };
                draw_after_layout(paint_table_span_slot, sp);
            }
            if (col.resizable) {
                const bool hot = ctx->active_ui->active_id == rid || hovered(rid);
                begin_box({ .id = rid, .width = Sizing::fixed(10.0f), .height = Sizing::fixed(t.desc.header_height_px),
                    .focusable = true, .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopRight, .anchor_parent = Anchor::TopRight,
                    .floating_offset = {0.0f, 0.0f}, .z_index = 6 });
                if (hot) {
                    if (auto* gp = ctx->frame_arena.alloc<TableSpanGripPaint>()) {
                        *gp = { thm.accent };
                        draw_after_layout(paint_table_span_grip, gp);
                    }
                }
                end_box();
            }
            end_box(); // slot
        }
        end_box(); // overlay
        end_box(); // wrapper
        return;
    }
    auto& t = ctx->active_ui->table_stack[--ctx->active_ui->table_depth]; table_close_row(ctx, t); end_virtual_list(); end_box(); end_box(); end_box();
}
uint32_t table_span_cell_count() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || !ctx->active_ui->table_depth) return 0u;
    const auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    return static_cast<uint32_t>(t.desc.spans.size());
}
bool table_span_cell_info(uint32_t index, TableSpanCellInfo* out) noexcept {
    Context* ctx = current_context();
    if (!out || !ctx || !ctx->in_frame || !ctx->active_ui || !ctx->active_ui->table_depth) return false;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    if (index >= t.desc.spans.size()) return false;
    const auto& sp = t.desc.spans[index];
    *out = TableSpanCellInfo{};
    out->id = sp.id; out->row = sp.row; out->column = sp.column; out->row_span = sp.row_span; out->col_span = sp.col_span;
    out->hovered = hovered(sp.id); out->pressed = pressed(sp.id); out->clicked = clicked(sp.id);
    out->double_clicked = double_clicked(sp.id); out->right_clicked = right_clicked(sp.id);
    return true;
}
TableSpanCellInfo table_begin_span_cell(const TableSpanCellDesc& d_in) noexcept {
    Context* ctx = current_context();
    TableSpanCellInfo out{};
    if (!ctx || !ctx->in_frame || !ctx->active_ui || !ctx->active_ui->table_depth) return out;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    if (t.span_cell_open || !table_span_cell_info(d_in.index, &out)) return out;
    BoxDesc b = {};
    b.id = out.id;
    b.axis = Axis::Col;
    b.width = Sizing::grow();
    b.height = Sizing::fit(d_in.min_height);
    b.align_self = AlignSelf::Stretch;
    b.align_x = AlignX::Left;
    b.align_y = AlignY::Top;
    b.padding = d_in.padding;
    b.background = d_in.background;
    b.border_color = d_in.border_color;
    b.border_width = d_in.border_width;
    b.hover_background = d_in.hover_background;
    b.grid_col_start = static_cast<int16_t>(out.column + 1u);
    b.grid_row_start = static_cast<int16_t>(out.row + 1u);
    b.grid_col_span = out.col_span;
    b.grid_row_span = out.row_span;
    if (d_in.clickable) b.focusable = true;
    else b.pointer_passthrough = true;
    begin_box(b);
    t.span_cell_open = true;
    return out;
}
void table_end_span_cell() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || !ctx->active_ui->table_depth) return;
    auto& t = ctx->active_ui->table_stack[ctx->active_ui->table_depth - 1u];
    if (t.desc.spans.empty() || !t.span_cell_open) return;
    end_box();
    t.span_cell_open = false;
}
float table_column_width(uint32_t id, uint32_t col) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || col >= kMaxTableColumns) return 0;
    const auto* metadata = table_metadata(ctx,id); return metadata && col < metadata->count && col < metadata->cap ? metadata->widths[col] : 0;
}
void set_table_column_width(uint32_t id, uint32_t col, float width) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || col >= kMaxTableColumns || !std::isfinite(width) || width <= 0) return;
    auto* metadata = table_metadata(ctx,id); if (!metadata || col >= metadata->count || col >= metadata->cap) return;
    width = clamp_range(width,metadata->min_widths[col],metadata->max_widths[col]); metadata->widths[col] = width;
    const uint32_t cid = metadata->column_ids[col]; auto* cw = state_map_get_or_insert(*ctx->active_ui, cid);
    if (WidgetCold* cwc = ensure_widget_cold(cw)) { cwc->column_width = width; cwc->column_override = true; }
    request_redraw(ctx);
}
void set_table_sort(uint32_t id, uint32_t col, bool descending) noexcept {
    Context* ctx = current_context(); if (!ctx || !id || col >= kMaxTableColumns) return;
    auto* ws = state_map_get_or_insert(*ctx->active_ui, id);
    const auto* metadata = table_metadata(ctx,id);
    if (metadata && col >= metadata->count) return;
    if (WidgetCold* tc = ensure_widget_cold(ws)) {
        tc->table_sort_changed = !tc->table_initialized || tc->table_sort_column != col || tc->table_sort_descending != descending;
        tc->table_initialized = true; tc->table_sort_column = col; tc->table_sort_descending = descending;
    }
    request_redraw(ctx);
}
void table_scroll_to_row(uint32_t id, uint32_t row, float height, AlignY align) noexcept { virtual_list_scroll_to_row(id,row,height,align); }
void table_set_frozen_columns(uint32_t table_id, uint32_t frozen_count) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || table_id == 0u) return;
    for (uint32_t i = 0u; i < ctx->active_ui->table_depth; ++i) {
        if (ctx->active_ui->table_stack[i].desc.id == table_id) return;
    }
    TableMetadata* meta = table_metadata_get_or_create(ctx, table_id);
    if (!meta) return;
    const uint32_t clamped = frozen_count > kMaxTableColumns ? kMaxTableColumns : frozen_count;
    if (meta->frozen_columns != clamped) {
        meta->frozen_columns = clamped;
        request_redraw(ctx);
    }
}
uint32_t table_frozen_columns(uint32_t table_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || table_id == 0u) return 0u;
    const TableMetadata* meta = table_metadata(ctx, table_id);
    return meta ? meta->frozen_columns : 0u;
}
bool table_set_column_order(uint32_t table_id, std::span<const uint32_t> order) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || table_id == 0u) return false;
    if (order.empty()) {
        if (TableMetadata* meta = table_metadata(ctx, table_id)) {
            meta->has_custom_order = false;
            request_redraw(ctx);
        }
        return true;
    }
    if (order.size() > kMaxTableColumns) return false;
    const uint32_t n = static_cast<uint32_t>(order.size());
    uint64_t seen[(kMaxTableColumns + 63u) / 64u] = {};
    for (uint32_t i = 0u; i < n; ++i) {
        if (order[i] >= n) return false;
        const uint64_t bit = 1ULL << (order[i] & 63u);
        if ((seen[order[i] >> 6] & bit) != 0ULL) return false;
        seen[order[i] >> 6] |= bit;
    }
    TableMetadata* existing = table_metadata(ctx, table_id);
    if (existing && existing->count > 0u && existing->column_ids && existing->column_ids[0] != 0u && existing->count != n) {
        return false;
    }
    TableMetadata* meta = existing ? existing : table_metadata_get_or_create(ctx, table_id);
    if (!meta || !table_metadata_ensure_cap(meta, n)) return false;
    for (uint32_t i = 0u; i < n; ++i) meta->column_order[i] = order[i];
    for (uint32_t i = n; i < meta->cap; ++i) meta->column_order[i] = i;
    meta->has_custom_order = true;
    if (meta->count == 0u || !meta->column_ids || meta->column_ids[0] == 0u) meta->count = n;
    request_redraw(ctx);
    return true;
}
uint32_t table_get_column_order(uint32_t table_id, uint32_t* out_order, uint32_t cap) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || table_id == 0u) return 0u;
    const TableMetadata* meta = table_metadata(ctx, table_id);
    if (!meta || meta->count == 0u) return 0u;
    const uint32_t n = meta->count <= kMaxTableColumns ? meta->count : kMaxTableColumns;
    if (out_order && cap > 0u) {
        uint32_t stack_vis[32] = {};
        uint32_t* vis = (n <= 32u) ? stack_vis : static_cast<uint32_t*>(std::malloc(size_t(n) * sizeof(uint32_t)));
        if (vis) {
            table_build_visual_order(meta, n, vis);
            const uint32_t copy_n = n < cap ? n : cap;
            for (uint32_t i = 0u; i < copy_n; ++i) out_order[i] = vis[i];
            if (vis != stack_vis) std::free(vis);
        }
    }
    return n;
}
bool is_tree_open(uint32_t id) noexcept {
    Context* ctx = current_context(); if (!ctx || !id) return false;
    const auto* ws = state_map_find(&ctx->active_ui->states,id); return ws && ws->tree_open;
}
void set_tree_open(uint32_t id, bool open) noexcept {
    Context* ctx = current_context(); if (!ctx || !id) return;
    auto* ws = state_map_get_or_insert(*ctx->active_ui, id); ws->tree_initialized = true; ws->tree_open = open; request_redraw(ctx);
}
TreeNodeResult begin_tree_node(const TreeNodeDesc& d_in) noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !d_in.id || ctx->active_ui->tree_depth >= kMaxTreeDepth) return {};
    const Theme& thm = active_theme(ctx);
    TreeNodeDesc d = d_in;
    if (d.disabled && focused(d.id)) request_focus(0);
    d.icon_color = d.disabled ? thm.text_disabled : resolve_theme_color(d.icon_color, thm.accent);
    d.text_color = d.disabled ? thm.text_disabled : resolve_theme_color(d.text_color, thm.text_secondary);
    d.selected_bg = resolve_theme_color(d.selected_bg, thm.surface_selected);
    d.selected_accent = resolve_theme_color(d.selected_accent, thm.accent);
    d.hover_bg = resolve_theme_color(d.hover_bg, thm.surface_active);
    const uint32_t chev = id_index(d.id,kTreeChevronTag);
    auto* ws = state_map_get_or_insert(*ctx->active_ui, d.id);
    if (!ws->tree_initialized) { ws->tree_initialized = true; ws->tree_open = d.default_open; }
    PendingA11yAction tree_act = {};
    const bool got_act = a11y_take_any(d.id, d.leaf ? 2u : 50u, &tree_act) && !d.disabled;
    const bool semantic_press = got_act && tree_act.action == A11yAction::Press;
    TreeNodeResult r = { .clicked = semantic_press || (!d.disabled && ws->clicked_this_frame),
                         .double_clicked = !d.disabled && double_clicked(d.id), .hovered = !d.disabled && hovered(d.id) };
    bool open = ws->tree_open;
    if (got_act && !d.leaf) {
        const bool next = (tree_act.action == A11yAction::Press) ? !open : (tree_act.action == A11yAction::Expand);
        if (next != open) { open = next; r.toggled = true; }
    }
    const bool rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    if (!d.leaf && !d.disabled) {
        if (clicked(chev) || r.double_clicked) { open = !open; r.toggled = true; }
        if (focused(d.id)) {
            const uint32_t expand_key = rtl ? SDLK_LEFT : SDLK_RIGHT;
            const uint32_t collapse_key = rtl ? SDLK_RIGHT : SDLK_LEFT;
            if (key_pressed(expand_key) && !open) { open = true; r.toggled = true; }
            if (key_pressed(collapse_key) && open) { open = false; r.toggled = true; }
        }
    }
    ws->tree_open = open;
    const float indent = static_cast<float>(ctx->active_ui->tree_depth) * d.indent_px;
    const Padding row_pad = rtl ? Padding{0.0f, indent, 0.0f, 0.0f} : Padding{indent, 0.0f, 0.0f, 0.0f};
    begin_box({ .id = d.id, .width = Sizing::grow(), .height = Sizing::fixed(d.row_height_px),
        .padding = row_pad, .gap = 4,
        .align_y = AlignY::Center, .background = d.selected ? d.selected_bg : (r.hovered ? d.hover_bg : Color{}), .focusable = !d.disabled });
    const uint32_t state = (!d.leaf && open ? A11yState_Expanded : 0u) | (d.selected ? A11yState_Selected : 0u) |
                           (d.disabled ? A11yState_Disabled : 0u);
    a11y_semantic(d.id, A11yRole::TreeItem, d.label, state, d.disabled ? 0u : (d.leaf ? 3u : 51u));
    if (d.selected) {
        if (rtl) {
            struct Accent { float h; Color color; };
            if (auto* acc = ctx->frame_arena.alloc<Accent>()) {
                *acc = {d.row_height_px, d.selected_accent};
                draw_after_layout([](Rect rr, void* data) noexcept {
                    const auto& a = *static_cast<const Accent*>(data);
                    draw_line({ .from = {rr.w - 1.0f, 2.0f}, .to = {rr.w - 1.0f, a.h - 2.0f}, .color = a.color, .thickness = 2.0f });
                }, acc);
            }
        } else {
            draw_line({ .from = {1,2}, .to = {1,d.row_height_px-2}, .color = d.selected_accent, .thickness = 2 });
        }
    }
    begin_box({ .id = chev, .width = Sizing::fixed(16), .height = Sizing::fixed(d.row_height_px) });
    if (!d.leaf) {
        const float y = d.row_height_px*.5f;
        if (open) {
            draw_line({ .from = {4,y-2}, .to = {8,y+2}, .color = d.text_color });
            draw_line({ .from = {8,y+2}, .to = {12,y-2}, .color = d.text_color });
        } else if (rtl) {
            draw_line({ .from = {10,y-4}, .to = {6,y}, .color = d.text_color });
            draw_line({ .from = {6,y}, .to = {10,y+4}, .color = d.text_color });
        } else {
            draw_line({ .from = {6,y-4}, .to = {10,y}, .color = d.text_color });
            draw_line({ .from = {10,y}, .to = {6,y+4}, .color = d.text_color });
        }
    }
    end_box();
    if (d.icon_id != kInvalidIcon) icon({ .icon_id = d.icon_id, .size_px = 14, .color = d.icon_color });
    text(d.label,{ .color = d.text_color, .font_size_px = d.font_size_px, .font_id = d.font_id, .wrap = false }); end_box();
    r.open = !d.leaf && open;
    if (r.open) {
        if(auto* entry=a11y_index(ctx,d.id))ctx->a11y_parent=entry->build;
        begin_box({ .id = id_index(d.id,0x7EE1u), .axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::fit() });
        if (d.show_indent_guide) {
            const float x = static_cast<float>(ctx->active_ui->tree_depth)*d.indent_px+8;
            struct Guide {float x; Color color; bool rtl;};
            auto* guide=ctx->frame_arena.alloc<Guide>();
            if(guide){*guide={x,thm.grid_minor,rtl};draw_after_layout([](Rect rr,void* data) noexcept {
                const auto& g=*static_cast<Guide*>(data);
                const float gx = g.rtl ? (rr.w - g.x) : g.x;
                draw_line({.from={gx,0},.to={gx,rr.h},.color=g.color});
            },guide);}
        }
        ++ctx->active_ui->tree_depth;
    }
    return r;
}
void end_tree_node() noexcept {
    Context* ctx = current_context(); if (!ctx || !ctx->in_frame || !ctx->active_ui->tree_depth) return;
    --ctx->active_ui->tree_depth; end_box();
    if(ctx->a11y_parent)ctx->a11y_parent=ctx->a11y_parent->parent;
}

bool is_collapsible_open(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !element_id) return false;
    auto* ws = state_map_find(&ctx->active_ui->states,element_id);
    return ws && ws->collapsible_open;
}
void set_collapsible_open(uint32_t element_id, bool open) noexcept {
    Context* ctx = current_context();
    if (!ctx || !element_id) return;
    if (auto* ws = state_map_get_or_insert(*ctx->active_ui, element_id)) {
        ws->collapsible_initialized = true; ws->collapsible_open = open; request_redraw(ctx);
    }
}
CollapsibleResult begin_collapsible(const CollapsibleDesc& d_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !d_in.id || ctx->active_ui->collapsible_depth >= kMaxCollapsibleDepth) return {};
    const Theme& thm = active_theme(ctx);
    CollapsibleDesc d = d_in;
    d.radius = resolve_theme_corners(d.radius, Corners::all(thm.radius_control_px));
    d.header_bg = resolve_theme_color(d.header_bg, thm.surface_subtle);
    d.header_hover_bg = resolve_theme_color(d.header_hover_bg, thm.surface_subtle_hover);
    d.body_bg = resolve_theme_color(d.body_bg, thm.surface_subtle_body);
    d.border_color = resolve_theme_color(d.border_color, thm.border_subtle);
    d.text_color = resolve_theme_color(d.text_color, thm.text_secondary);
    d.icon_color = resolve_theme_color(d.icon_color, thm.accent);
    auto* ws = state_map_get_or_insert(*ctx->active_ui, d.id);
    if (!ws) return {};
    if (!ws->collapsible_initialized) { ws->collapsible_initialized = true; ws->collapsible_open = d.default_open; }
    a11y_toggle(d.id,&ws->collapsible_open);
    const uint32_t hdr_id = id_index(d.id,0xC011u);
    const bool toggle = clicked(hdr_id) || (focused(hdr_id) && (key_pressed(SDLK_RETURN) || key_pressed(SDLK_KP_ENTER) || key_pressed(SDLK_SPACE)));
    if (toggle) { ws->collapsible_open = !ws->collapsible_open; request_redraw(ctx); }
    const bool open = ws->collapsible_open;
    WidgetCold* cc = ensure_widget_cold(ws);
    float content_h = cc ? cc->collapsible_content_h : 0.0f;
    const uint32_t clip_id = id_index(d.id,0xC013u), content_id = id_index(d.id,0xC014u);
    const LayoutScrollData sc = layout_engine_scroll_data(ctx->active_ui->layout, clip_id);
    if (sc.found && sc.content_dim.y > 0.5f) content_h = sc.content_dim.y;
    else if (element_bounds(content_id).h > 0.5f) content_h = element_bounds(content_id).h;
    if (cc) cc->collapsible_content_h = content_h;
    // spring/begin_box may rehash StateMap: retain only values across those calls.
    const float t = clamp_range(spring(id_index(d.id,0xC012u),open ? 1.0f : 0.0f,d.spring_spec),0,1);
    const bool visible = open || t > 0.001f;
    const bool hov = hovered(hdr_id);
    if (hov) set_cursor(Cursor::Hand);
    begin_box({.id=d.id,.axis=Axis::Col,.width=Sizing::grow(),.height=Sizing::fit(),
        .background=visible ? d.body_bg : Color{},.border_color=d.border_color,.border_width=d.border_width,.radius=d.radius,.clip_children=true});
    a11y_semantic(d.id,A11yRole::Region,d.title,open?A11yState_Expanded:0u,51u);
    begin_box({.id=hdr_id,.axis=Axis::Row,.width=Sizing::grow(),.height=Sizing::fixed(d.header_height_px),
        .padding=d.header_padding,.gap=6,.align_y=AlignY::Center,.background=hov ? d.header_hover_bg : d.header_bg,.focusable=true});
    begin_box({.width=Sizing::fixed(14),.height=Sizing::fixed(d.header_height_px)});
    const float angle = t*1.57079633f, c=std::cos(angle), sn=std::sin(angle);
    Vec2 pts[3] = {};
    constexpr Vec2 chevron[3] = {{-2,-4},{2,0},{-2,4}};
    for (uint32_t i=0;i<3;++i) pts[i]={7+chevron[i].x*c-chevron[i].y*sn,d.header_height_px*.5f+chevron[i].x*sn+chevron[i].y*c};
    draw_polyline({.points=pts,.color=d.icon_color,.thickness=1.5f});
    end_box();
    if (d.icon_id != kInvalidIcon) icon({.icon_id=d.icon_id,.size_px=14,.color=d.icon_color});
    text(d.title,{.color=d.text_color,.font_size_px=d.font_size_px,.font_id=d.font_id,.wrap=false});
    end_box();
    CollapsibleResult result = {.open=open,.visible=visible,.toggled=toggle,.header_hovered=hov,.anim_t=t};
    if (!visible) { end_box(); return result; }
    Sizing clip_sizing = Sizing::fit();
    if (!(open && t >= .999f)) {
        clip_sizing = Sizing::fixed(content_h > .5f ? content_h*t : 0);
        if (content_h <= .5f) request_redraw(ctx);
    }
    begin_box({.id=clip_id,.axis=Axis::Col,.width=Sizing::grow(),.height=clip_sizing,.clip_children=true});
    begin_box({.id=content_id,.axis=Axis::Col,.width=Sizing::grow(),.height=Sizing::fit(),.padding=d.body_padding,.gap=d.body_gap});
    ++ctx->active_ui->collapsible_depth;
    return result;
}
void end_collapsible() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->collapsible_depth) return;
    --ctx->active_ui->collapsible_depth;
    end_box(); end_box(); end_box();
}

bool begin_collapse(const CollapseDesc& d) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !d.id || ctx->active_ui->collapse_depth >= kMaxCollapsibleDepth) {
        return false;
    }
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, d.id);
    if (!ws) {
        return false;
    }
    const bool open = d.open;
    WidgetCold* cc = ensure_widget_cold(ws);
    float content_h = cc ? cc->collapsible_content_h : 0.0f;
    const uint32_t content_id = id_index(d.id, 0xC014u);
    const LayoutScrollData sc = layout_engine_scroll_data(ctx->active_ui->layout, d.id);
    if (sc.found && sc.content_dim.y > 0.5f) {
        content_h = sc.content_dim.y;
    } else if (element_bounds(content_id).h > 0.5f) {
        content_h = element_bounds(content_id).h;
    }
    if (cc) cc->collapsible_content_h = content_h;

    // spring/begin_box may rehash StateMap: keep only local values afterwards.
    const float t = clamp_range(spring(id_index(d.id, 0xC012u), open ? 1.0f : 0.0f, d.spring), 0.0f, 1.0f);
    const bool visible = open || t > 0.001f;
    if (!visible) {
        return false;
    }

    Sizing clip_sizing = Sizing::fit();
    if (!(open && t >= 0.999f)) {
        clip_sizing = Sizing::fixed(content_h > 0.5f ? content_h * t : 0.0f);
        if (content_h <= 0.5f) {
            request_redraw(ctx);
        }
    }
    begin_box({
        .id = d.id,
        .axis = Axis::Col,
        .width = d.width,
        .height = clip_sizing,
        .clip_children = true,
    });
    const bool push_fade = d.fade_content && t < 0.999f;
    if (push_fade) {
        push_layer({ .opacity = t, .animating = true });
    }
    begin_box({
        .id = content_id,
        .axis = Axis::Col,
        .width = (d.width.kind == SizingKind::Fit) ? Sizing::fit() : Sizing::grow(),
        .height = Sizing::fit(),
    });
    const uint32_t depth = ctx->active_ui->collapse_depth++;
    ctx->active_ui->collapse_pushed_layer[depth] = push_fade;
    return true;
}

void end_collapse() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->collapse_depth) {
        return;
    }
    const uint32_t depth = --ctx->active_ui->collapse_depth;
    end_box();
    if (ctx->active_ui->collapse_pushed_layer[depth]) {
        pop_layer();
        ctx->active_ui->collapse_pushed_layer[depth] = false;
    }
    end_box();
}

void update_selectable_text_pointer(Context* ctx, WidgetState* ws, std::span<const LayoutCmd> cmds) noexcept {
    WidgetCold* c = ws ? ws->cold : nullptr;
    if (!c) return;
    auto& ui = *ctx->active_ui;
    const Vec2 p = ui.pointer_pos;
    const uint32_t gid = c->sel_group_id;

    if (gid == 0u) {
        const LayoutCmd* best = nullptr;
        float best_y = 1.0e30f, best_x = 1.0e30f;
        for (size_t i = 0; i < cmds.size(); ++i) {
            const LayoutCmd* cmd = &cmds[i];
            if (cmd->kind != LayoutCmdKind::Text || !cmd->user_data || selection_line(cmd).id != ws->key) continue;
            const Rect& bb = cmd->bounds;
            const float dy = p.y < bb.y ? bb.y - p.y : (p.y > bb.y + bb.h ? p.y - bb.y - bb.h : 0.0f);
            const float dx = p.x < bb.x ? bb.x - p.x : (p.x > bb.x + bb.w ? p.x - bb.x - bb.w : 0.0f);
            if (dy < best_y || (dy == best_y && dx < best_x)) { best = cmd; best_y = dy; best_x = dx; }
        }
        if (!best) return;
        float xa, xb; uint32_t hit;
        const size_t mark = ctx->frame_arena.mark();
        selection_line_geometry(ctx, best, selection_line(best), 0, 0, p.x, &xa, &xb, &hit);
        ctx->frame_arena.rewind(mark);
        hit = utf8_clamp_boundary(c->sel_text_ptr, c->sel_text_len, hit);
        if (ws->pressed_this_frame) {
            if (ui.last_mouse_clicks >= 3u) {
                if (std::memchr(c->sel_text_ptr, '\n', c->sel_text_len)) line_bounds_at(c->sel_text_ptr, c->sel_text_len, hit, &c->edit_sel_anchor, &c->edit_cursor);
                else { c->edit_sel_anchor = 0; c->edit_cursor = c->sel_text_len; }
            } else if (ui.last_mouse_clicks == 2u) utf8_word_bounds_at(c->sel_text_ptr, c->sel_text_len, hit, &c->edit_sel_anchor, &c->edit_cursor);
            else { if (!(ui.frame_key_mods & Mod_Shift)) c->edit_sel_anchor = hit; c->edit_cursor = hit; }
        } else c->edit_cursor = hit;
        request_redraw(ctx);
        return;
    }

    auto find_member_ord = [&](uint32_t elem_id) noexcept -> uint32_t {
        uint32_t ord = 0u;
        for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
            const auto& m = ui.sel_group_members.data[i];
            if (m.group_id != gid) continue;
            if (m.element_id == elem_id) return ord;
            ++ord;
        }
        return UINT32_MAX;
    };

    const LayoutCmd* best = nullptr;
    uint32_t best_id = 0u;
    float best_y = 1.0e30f, best_x = 1.0e30f;
    for (size_t i = 0; i < cmds.size(); ++i) {
        const LayoutCmd* cmd = &cmds[i];
        if (cmd->kind != LayoutCmdKind::Text || !cmd->user_data) continue;
        const uint32_t lid = selection_line(cmd).id;
        if (lid == 0u || find_member_ord(lid) == UINT32_MAX) continue;
        const Rect& bb = cmd->bounds;
        const float dy = p.y < bb.y ? bb.y - p.y : (p.y > bb.y + bb.h ? p.y - bb.y - bb.h : 0.0f);
        const float dx = p.x < bb.x ? bb.x - p.x : (p.x > bb.x + bb.w ? p.x - bb.x - bb.w : 0.0f);
        if (dy < best_y || (dy == best_y && dx < best_x)) { best = cmd; best_id = lid; best_y = dy; best_x = dx; }
    }
    if (!best || best_id == 0u) return;

    const SelectionGroupMember* focus_m = nullptr;
    for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
        const auto& m = ui.sel_group_members.data[i];
        if (m.group_id == gid && m.element_id == best_id) { focus_m = &m; break; }
    }
    if (!focus_m) return;

    float xa, xb; uint32_t hit;
    const size_t mark = ctx->frame_arena.mark();
    selection_line_geometry(ctx, best, selection_line(best), 0, 0, p.x, &xa, &xb, &hit);
    ctx->frame_arena.rewind(mark);
    hit = utf8_clamp_boundary(focus_m->text_ptr, focus_m->text_len, hit);

    if (ws->pressed_this_frame) {
        if (ui.last_mouse_clicks >= 2u) {
            uint32_t a0 = 0u, a1 = focus_m->text_len;
            if (ui.last_mouse_clicks >= 3u) {
                if (std::memchr(focus_m->text_ptr, '\n', focus_m->text_len)) {
                    line_bounds_at(focus_m->text_ptr, focus_m->text_len, hit, &a0, &a1);
                }
            } else {
                utf8_word_bounds_at(focus_m->text_ptr, focus_m->text_len, hit, &a0, &a1);
            }
            ui.sel_group_active = gid;
            ui.sel_group_anchor_id = best_id;
            ui.sel_group_anchor_byte = a0;
            for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
                const auto& m = ui.sel_group_members.data[i];
                if (m.group_id != gid) continue;
                WidgetState* mws = state_map_find(&ui.states, m.element_id);
                WidgetCold* mc = ensure_widget_cold(mws);
                if (!mc) continue;
                if (m.element_id == best_id) { mc->edit_sel_anchor = a0; mc->edit_cursor = a1; }
                else { mc->edit_sel_anchor = 0u; mc->edit_cursor = 0u; }
            }
            request_redraw(ctx);
            return;
        }
        if (!(ui.frame_key_mods & Mod_Shift) || ui.sel_group_active != gid ||
            find_member_ord(ui.sel_group_anchor_id) == UINT32_MAX)
        {
            ui.sel_group_active = gid;
            ui.sel_group_anchor_id = best_id;
            ui.sel_group_anchor_byte = hit;
        }
    }

    uint32_t anchor_ord = find_member_ord(ui.sel_group_anchor_id);
    const uint32_t focus_ord = find_member_ord(best_id);
    uint32_t anchor_byte = ui.sel_group_anchor_byte;
    if (anchor_ord == UINT32_MAX) {
        anchor_ord = focus_ord;
        anchor_byte = hit;
        ui.sel_group_active = gid;
        ui.sel_group_anchor_id = best_id;
        ui.sel_group_anchor_byte = hit;
    }

    uint32_t ord = 0u;
    for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
        const auto& m = ui.sel_group_members.data[i];
        if (m.group_id != gid) continue;
        WidgetState* mws = state_map_find(&ui.states, m.element_id);
        WidgetCold* mc = ensure_widget_cold(mws);
        if (mc) {
            if (anchor_ord == focus_ord) {
                if (ord == anchor_ord) {
                    mc->edit_sel_anchor = utf8_clamp_boundary(m.text_ptr, m.text_len, anchor_byte);
                    mc->edit_cursor = hit;
                } else {
                    mc->edit_sel_anchor = 0u;
                    mc->edit_cursor = 0u;
                }
            } else if (anchor_ord < focus_ord) {
                if (ord < anchor_ord || ord > focus_ord) { mc->edit_sel_anchor = 0u; mc->edit_cursor = 0u; }
                else if (ord == anchor_ord) { mc->edit_sel_anchor = utf8_clamp_boundary(m.text_ptr, m.text_len, anchor_byte); mc->edit_cursor = m.text_len; }
                else if (ord < focus_ord) { mc->edit_sel_anchor = 0u; mc->edit_cursor = m.text_len; }
                else { mc->edit_sel_anchor = 0u; mc->edit_cursor = hit; }
            } else {
                if (ord < focus_ord || ord > anchor_ord) { mc->edit_sel_anchor = 0u; mc->edit_cursor = 0u; }
                else if (ord == focus_ord) { mc->edit_sel_anchor = m.text_len; mc->edit_cursor = hit; }
                else if (ord < anchor_ord) { mc->edit_sel_anchor = 0u; mc->edit_cursor = m.text_len; }
                else { mc->edit_sel_anchor = utf8_clamp_boundary(m.text_ptr, m.text_len, anchor_byte); mc->edit_cursor = 0u; }
            }
        }
        ++ord;
    }
    request_redraw(ctx);
}

void handle_selection_group_keys(Context* ctx) noexcept {
    auto& ui = *ctx->active_ui;
    if (ui.sel_group_members.count == 0u || ui.frame_text_op_count == 0u || ui.focus_id == 0u) return;
    const WidgetState* fws = state_map_find(&ui.states, ui.focus_id);
    if (!fws || !fws->is_selectable_text || !fws->cold || fws->cold->sel_group_id == 0u) return;
    if (ui.modal_scope && !focus_scope_contains(ui, fws->focus_scope)) return;
    const uint32_t gid = fws->cold->sel_group_id;

    for (uint32_t oi = 0u; oi < ui.frame_text_op_count; ++oi) {
        const auto& op = ui.frame_text_ops[oi];
        if (op.kind != TextEditOpKind::KeyPress) continue;
        const bool primary = (op.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0u;
        const bool alt = (op.mod & SDL_KMOD_ALT) != 0u;
        if (primary && !alt && op.key == SDLK_A) {
            for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
                const auto& m = ui.sel_group_members.data[i];
                if (m.group_id != gid) continue;
                WidgetState* mws = state_map_find(&ui.states, m.element_id);
                if (WidgetCold* mc = ensure_widget_cold(mws)) {
                    mc->edit_sel_anchor = 0u;
                    mc->edit_cursor = m.text_len;
                }
            }
            request_redraw(ctx);
        } else if (primary && !alt && op.key == SDLK_C) {
            size_t total = 0u;
            uint32_t pieces = 0u;
            for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
                const auto& m = ui.sel_group_members.data[i];
                if (m.group_id != gid || !m.text_ptr || m.text_len == 0u) continue;
                const WidgetState* mws = state_map_find(&ui.states, m.element_id);
                if (!mws || !mws->cold) continue;
                const uint32_t a = std::min(mws->cold->edit_cursor, mws->cold->edit_sel_anchor);
                const uint32_t b = std::min(m.text_len, std::max(mws->cold->edit_cursor, mws->cold->edit_sel_anchor));
                if (b > a) {
                    if (pieces > 0u) ++total;
                    total += size_t(b - a);
                    ++pieces;
                }
            }
            if (total > 0u) {
                const size_t mark = ctx->frame_arena.mark();
                char* out = ctx->frame_arena.alloc_uninit<char>(total + 1u);
                bool heap = false;
                if (!out) {
                    out = static_cast<char*>(std::malloc(total + 1u));
                    heap = true;
                }
                if (out) {
                    size_t pos = 0u;
                    uint32_t emitted = 0u;
                    for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
                        const auto& m = ui.sel_group_members.data[i];
                        if (m.group_id != gid || !m.text_ptr || m.text_len == 0u) continue;
                        const WidgetState* mws = state_map_find(&ui.states, m.element_id);
                        if (!mws || !mws->cold) continue;
                        const uint32_t a = std::min(mws->cold->edit_cursor, mws->cold->edit_sel_anchor);
                        const uint32_t b = std::min(m.text_len, std::max(mws->cold->edit_cursor, mws->cold->edit_sel_anchor));
                        if (b > a) {
                            if (emitted > 0u) out[pos++] = '\n';
                            std::memcpy(out + pos, m.text_ptr + a, size_t(b - a));
                            pos += size_t(b - a);
                            ++emitted;
                        }
                    }
                    out[pos] = '\0';
                    (void)set_clipboard_text(out);
                    if (heap) std::free(out);
                    else ctx->frame_arena.rewind(mark);
                }
            }
        } else if (op.key == SDLK_ESCAPE) {
            for (uint32_t i = 0u; i < ui.sel_group_members.count; ++i) {
                const auto& m = ui.sel_group_members.data[i];
                if (m.group_id != gid) continue;
                WidgetState* mws = state_map_find(&ui.states, m.element_id);
                if (mws && mws->cold) {
                    mws->cold->edit_sel_anchor = 0u;
                    mws->cold->edit_cursor = 0u;
                }
            }
            request_redraw(ctx);
        }
    }
}

struct MimeDragEntryOwned {
    char* mime = nullptr;
    uint32_t mime_len = 0u;
    uint8_t* bytes = nullptr;
    uint32_t size = 0u;
};

struct MimeDragStorage {
    MimeDragEntryOwned* entries = nullptr;
    uint32_t count = 0u;
    uint32_t cap = 0u;
};

namespace {

constexpr uint32_t kInternalMimeDragKind = 0x4D494D45u;

void clear_mime_drag_entries(MimeDragStorage* st) noexcept {
    if (st->entries) {
        for (uint32_t i = 0u; i < st->count; ++i) {
            std::free(st->entries[i].mime);
            std::free(st->entries[i].bytes);
            st->entries[i] = {};
        }
    }
    st->count = 0u;
}

bool mime_types_equal(Str a, const char* b, uint32_t b_len) noexcept {
    if (!a.chars || !b || a.length != b_len) return false;
    for (uint32_t i = 0u; i < b_len; ++i) {
        char ca = a.chars[i];
        char cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

} // namespace

void free_mime_drag_storage(Context* ctx) noexcept {
    if (!ctx || !ctx->mime_drag) return;
    clear_mime_drag_entries(ctx->mime_drag);
    std::free(ctx->mime_drag->entries);
    std::free(ctx->mime_drag);
    ctx->mime_drag = nullptr;
}

bool begin_mime_drag_payload(uint32_t source_id, Str label, std::span<const MimeDragEntry> entries) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || entries.empty() || entries.size() > 65536u) return false;
    uint32_t valid_count = 0u;
    for (const MimeDragEntry& e : entries) {
        if (e.size > (1u << 20) || (e.size > 0u && !e.bytes)) return false;
        if (e.mime_type.chars && e.mime_type.length > 0u) {
            ++valid_count;
        }
    }
    if (valid_count == 0u) return false;
    if (!begin_drag_payload(source_id, kInternalMimeDragKind, label, nullptr, 0u, 0u, 0u)) return false;

    if (!ctx->mime_drag) {
        ctx->mime_drag = static_cast<MimeDragStorage*>(std::calloc(1u, sizeof(MimeDragStorage)));
        if (!ctx->mime_drag) {
            ctx->drag.active = false;
            return false;
        }
    }
    MimeDragStorage* st = ctx->mime_drag;
    clear_mime_drag_entries(st);
    if (valid_count > st->cap) {
        uint32_t next_cap = st->cap ? st->cap : 16u;
        while (next_cap < valid_count) next_cap *= 2u;
        auto* grown = static_cast<MimeDragEntryOwned*>(std::realloc(st->entries, size_t(next_cap) * sizeof(MimeDragEntryOwned)));
        if (!grown) {
            ctx->drag.active = false;
            return false;
        }
        st->entries = grown;
        st->cap = next_cap;
    }

    for (const MimeDragEntry& e : entries) {
        if (!e.mime_type.chars || e.mime_type.length == 0u) continue;
        char* mime_copy = static_cast<char*>(std::malloc(size_t(e.mime_type.length) + 1u));
        if (!mime_copy) {
            clear_mime_drag_entries(st);
            ctx->drag.active = false;
            return false;
        }
        std::memcpy(mime_copy, e.mime_type.chars, e.mime_type.length);
        mime_copy[e.mime_type.length] = '\0';

        uint8_t* bytes_copy = nullptr;
        if (e.size > 0u) {
            bytes_copy = static_cast<uint8_t*>(std::malloc(e.size));
            if (!bytes_copy) {
                std::free(mime_copy);
                clear_mime_drag_entries(st);
                ctx->drag.active = false;
                return false;
            }
            std::memcpy(bytes_copy, e.bytes, e.size);
        }
        st->entries[st->count++] = MimeDragEntryOwned{
            .mime = mime_copy,
            .mime_len = e.mime_type.length,
            .bytes = bytes_copy,
            .size = e.size,
        };
    }
    return true;
}

uint32_t mime_drag_format_count() noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->mime_drag) return 0u;
    const bool live = ctx->drag.active || (ctx->drag.drop_pending && !ctx->drag.accepted_this_frame);
    if (!live || ctx->drag.kind_hash != kInternalMimeDragKind) return 0u;
    return ctx->mime_drag->count;
}

bool peek_mime_drag_entry(Str mime_type, MimeDragEntry* out_entry) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->mime_drag || !mime_type.chars || mime_type.length == 0u) {
        return false;
    }
    if (!peek_drag_payload(nullptr, kInternalMimeDragKind)) return false;
    const MimeDragStorage* st = ctx->mime_drag;
    for (uint32_t i = 0u; i < st->count; ++i) {
        const auto& e = st->entries[i];
        if (mime_types_equal(mime_type, e.mime, e.mime_len)) {
            if (out_entry) {
                *out_entry = MimeDragEntry{
                    .mime_type = Str{e.mime, e.mime_len, false},
                    .bytes = e.bytes,
                    .size = e.size,
                };
            }
            return true;
        }
    }
    return false;
}

bool accept_mime_drag_payload(uint32_t target_id, Str mime_type, MimeDragEntry* out_entry) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->mime_drag || !mime_type.chars || mime_type.length == 0u) {
        return false;
    }
    const MimeDragStorage* st = ctx->mime_drag;
    const MimeDragEntryOwned* matched = nullptr;
    for (uint32_t i = 0u; i < st->count; ++i) {
        if (mime_types_equal(mime_type, st->entries[i].mime, st->entries[i].mime_len)) {
            matched = &st->entries[i];
            break;
        }
    }
    if (!matched) return false;
    if (!accept_drag_payload(target_id, kInternalMimeDragKind, nullptr)) return false;
    if (out_entry) {
        *out_entry = MimeDragEntry{
            .mime_type = Str{matched->mime, matched->mime_len, false},
            .bytes = matched->bytes,
            .size = matched->size,
        };
    }
    return true;
}

} // namespace etch
