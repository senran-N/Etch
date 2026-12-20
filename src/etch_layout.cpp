// Layout element tree, immediate vector drawing, input handling, and widgets.

#include "etch_internal.h"
#include <bit>

namespace etch {

void emit_vector_icon_quad(
    Context* ctx,
    uint16_t icon_id,
    Rect target_px,
    Color color,
    const ClipEntry& clip,
    float angle_rad,
    Color secondary_color,
    float opacity,
    bool allow_snap,
    Color tertiary_color,
    Color quaternary_color) noexcept
{
    if (icon_id >= ctx->atlas.icon_cap || target_px.w <= 0.0f || target_px.h <= 0.0f ||
        !std::isfinite(opacity) || opacity <= 0.0f) {
        return;
    }
    const VectorIconEntry& ic = ctx->atlas.icons[icon_id];
    if (!ic.loaded || ic.layer_count == 0u || ic.view_size.x <= 0.0f || ic.view_size.y <= 0.0f) {
        return;
    }
    const float sx = target_px.w / ic.view_size.x;
    const float sy = target_px.h / ic.view_size.y;
    const float s = (sx < sy) ? sx : sy;
    const float w = ic.view_size.x * s;
    const float h = ic.view_size.y * s;

    float layer_scale_max = 1.0f;
    bool layer_blocks_snap = false;
    if (ctx->active_render_layer) {
        resolve_layer_chain(ctx, ctx->active_render_layer, ctx->active_ui->dpi_scale);
        const VisualLayerNode* ln = ctx->active_render_layer;
        layer_scale_max = std::fmax(std::fabs(ln->resolved_scale.x), std::fabs(ln->resolved_scale.y));
        layer_blocks_snap = ln->resolved_animating ||
            std::fabs(ln->resolved_scale.x - 1.0f) > 1e-4f ||
            std::fabs(ln->resolved_scale.y - 1.0f) > 1e-4f ||
            std::fabs(ln->resolved_offset_px.x) > 1e-4f ||
            std::fabs(ln->resolved_offset_px.y) > 1e-4f ||
            std::fabs(ln->resolved_rotation_rad) > 1e-4f;
    }
    const bool snap_icon = allow_snap && (angle_rad == 0.0f) && ctx->active_ui->pixel_snap && !layer_blocks_snap;
    const float qx = target_px.x + 0.5f * (target_px.w - w);
    const float qy = target_px.y + 0.5f * (target_px.h - h);
    const Rect quad = snap_icon
        ? Rect{ std::round(qx), std::round(qy), std::fmax(1.0f, std::round(w)), std::fmax(1.0f, std::round(h)) }
        : Rect{ qx, qy, w, h };

    const float physical_size = std::fmin(quad.w, quad.h) * layer_scale_max;
    const uint8_t stem_flag = (physical_size < 28.0f) ? PrimFlag_StemDarken : PrimFlag_None;
    const float eff_opacity = std::fmin(1.0f, std::fmax(0.0f, opacity));

    for (uint8_t li = 0u; li < ic.layer_count; ++li) {
        const VectorIconLayer& layer = ic.layers[li];
        if (!layer.has_outline || layer.opacity <= 0.0f) {
            continue;
        }
        Color layer_col = color;
        if (layer.color_slot == 1u && !secondary_color.is_theme_auto()) layer_col = secondary_color;
        else if (layer.color_slot == 2u && !tertiary_color.is_theme_auto()) layer_col = tertiary_color;
        else if (layer.color_slot == 3u && !quaternary_color.is_theme_auto()) layer_col = quaternary_color;
        const float total_alpha = eff_opacity * layer.opacity;
        if (total_alpha < 0.9999f) {
            const float scaled_a = static_cast<float>(layer_col.a) * total_alpha;
            layer_col.a = static_cast<uint8_t>(std::fmin(255.0f, std::fmax(0.0f, std::round(scaled_a))));
        }
        if (layer_col.a == 0u) {
            continue;
        }
        push_prim(
            ctx,
            Prim::make_slug_glyph(
                quad,
                clip.rect,
                layer_col,
                layer.band_offset,
                layer.num_hbands,
                layer.num_vbands,
                clip.radius,
                stem_flag,
                angle_rad));
    }
}

DrawCmdNode* append_open_box_draw_cmd(Context* ctx, bool foreground) noexcept {
    if (!ctx || !ctx->in_frame || !ctx->active_ui->layout) {
        return nullptr;
    }
    BoxExtra* extra = ctx->layout_draw_target;
    LayoutNode* open_elem = nullptr;
    if (!extra) {
        LayoutEngine* le = ctx->active_ui->layout;
        if (le->open_stack.count < 2u) {
            return nullptr;
        }
        open_elem = layout_engine_open_node(le);
        if (!open_elem || open_elem->is_text) {
            return nullptr;
        }
        extra = static_cast<BoxExtra*>(open_elem->cfg.user_data);
        if (!extra) {
            extra = ctx->frame_arena.alloc<BoxExtra>();
            if (!extra) {
                return nullptr;
            }
            extra->layer = ctx->active_ui->current_layer;
            extra->kind = CustomCmdKind::Box;
            open_elem->cfg.user_data = extra;
        }
    }
    if (!ctx->layout_draw_target && !foreground) {
        if (!open_elem) open_elem = layout_engine_open_node(ctx->active_ui->layout);
        if (open_elem) {
            open_elem->has_overflow_visual = true;
            if (!open_elem->emit_custom) {
                open_elem->emit_custom = true;
            }
        }
    } else if (!ctx->layout_draw_target) {
        if (!open_elem) open_elem = layout_engine_open_node(ctx->active_ui->layout);
        if (open_elem) {
            open_elem->has_overflow_visual = true;
            open_elem->emit_border = true;
        }
    }
    DrawCmdNode* node = ctx->frame_arena.alloc<DrawCmdNode>();
    if (!node) {
        return nullptr;
    }
    node->layer = ctx->layout_draw_target ? ctx->active_render_layer : ctx->active_ui->current_layer;
    node->world_scale = ctx->layout_draw_target ? ctx->layout_draw_scale : current_world_scale(ctx);
    BoxExtraCold* dcold = ensure_box_extra_cold(ctx->frame_arena, extra);
    if (!dcold) {
        return nullptr;
    }
    if (!foreground) {
        if (!dcold->draw_head) {
            dcold->draw_head = node;
            dcold->draw_tail = node;
        } else {
            dcold->draw_tail->next = node;
            dcold->draw_tail = node;
        }
    } else {
        if (!dcold->fg_draw_head) {
            dcold->fg_draw_head = node;
            dcold->fg_draw_tail = node;
        } else {
            dcold->fg_draw_tail->next = node;
            dcold->fg_draw_tail = node;
        }
    }
    return node;
}

Vec2 canvas_screen_to_world(const WidgetState* cws, Vec2 screen) noexcept {
    const WidgetCold* cc = cws ? cws->cold : nullptr;
    const float z = (cc && cc->canvas_zoom > 1e-4f) ? cc->canvas_zoom : 1.0f;
    const Vec2 pan = cc ? cc->canvas_pan : Vec2{};
    return Vec2{
        (screen.x - cws->last_box_logical.x - pan.x) / z,
        (screen.y - cws->last_box_logical.y - pan.y) / z,
    };
}

Vec2 measure_multiline_text_metrics(
    Context* ctx,
    Str text,
    uint16_t font_id,
    float size,
    float letter_spacing,
    uint32_t* out_line_count,
    float* out_line_h) noexcept
{
    float line_h = size * 1.25f;
    if (ctx && ctx->atlas.font_valid) {
        const uint16_t slot_idx = resolve_font_slot_idx(&ctx->atlas, font_id);
        if (slot_idx != kInvalidFont && ctx->atlas.slots[slot_idx].line_height_em > 0.0f) {
            line_h = ctx->atlas.slots[slot_idx].line_height_em * size;
        }
    }
    if (out_line_h) {
        *out_line_h = line_h;
    }
    if (!text.chars || text.length == 0u || size <= 0.0f) {
        if (out_line_count) {
            *out_line_count = 0u;
        }
        return Vec2{ 0.0f, 0.0f };
    }

    float max_w = 0.0f;
    uint32_t line_count = 0u;
    uint32_t pos = 0u;
    while (pos <= text.length) {
        uint32_t end = pos;
        while (end < text.length && text.chars[end] != '\n') {
            ++end;
        }
        uint32_t trim_end = end;
        if (trim_end > pos && text.chars[trim_end - 1u] == '\r') {
            --trim_end;
        }
        float line_w = 0.0f;
        measure_line_segment_x(
            ctx,
            font_id,
            text.chars + pos,
            trim_end - pos,
            0u,
            0u,
            size,
            letter_spacing,
            false,
            false,
            nullptr,
            nullptr,
            &line_w);
        if (line_w > max_w) {
            max_w = line_w;
        }
        ++line_count;
        if (end >= text.length) {
            break;
        }
        pos = end + 1u;
    }
    if (out_line_count) {
        *out_line_count = line_count;
    }
    return Vec2{ max_w, static_cast<float>(line_count) * line_h };
}

void emit_text_cmd_pass(
    Context* ctx,
    const TextDrawDesc& tc,
    Vec2 origin,
    float scale,
    const ClipEntry& clip,
    const uint32_t* terminal_columns,
    float terminal_cell_width,
    uint16_t primary_slot,
    float primary_ascent_em,
    float primary_space_adv_em,
    float start_y_logical,
    float line_h_logical,
    Vec2 pass_offset_logical,
    Color pass_color,
    bool use_wipe) noexcept
{
    const float phys_px = tc.size * scale;
    const float asc_px = primary_ascent_em * phys_px;
    const float ls_px = tc.letter_spacing * scale;

    uint32_t line_idx = 0u;
    uint32_t pos = 0u;
    while (pos <= tc.text.length) {
        uint32_t end = pos;
        while (end < tc.text.length && tc.text.chars[end] != '\n') {
            ++end;
        }
        uint32_t trim_end = end;
        if (trim_end > pos && tc.text.chars[trim_end - 1u] == '\r') {
            --trim_end;
        }
        const uint32_t seg_len = trim_end - pos;

        float line_w_logical = 0.0f;
        if ((tc.align_x != AlignX::Left || tc.max_width_px > 0) && seg_len > 0u) {
            measure_line_segment_x(
                ctx,
                tc.font_id,
                tc.text.chars + pos,
                seg_len,
                0u,
                0u,
                tc.size,
                tc.letter_spacing,
                false,
                false,
                nullptr,
                nullptr,
                &line_w_logical);
        }

        const bool elided = tc.max_width_px > 0 && line_w_logical > tc.max_width_px;
        if (elided && tc.ellipsis) line_w_logical = tc.max_width_px;
        float start_x_logical = tc.pos.x;
        if (tc.align_x == AlignX::Center) {
            start_x_logical -= line_w_logical * 0.5f;
        } else if (tc.align_x == AlignX::Right) {
            start_x_logical -= line_w_logical;
        }

        float pen_x = origin.x + (start_x_logical + pass_offset_logical.x) * scale;
        const float base_y = origin.y + (start_y_logical + pass_offset_logical.y + static_cast<float>(line_idx) * line_h_logical) * scale + asc_px;
        TextWipeParams wipe = {};
        if (use_wipe && std::isfinite(tc.wipe_x)) {
            const float feather = (std::isfinite(tc.wipe_feather_px) && tc.wipe_feather_px > 0.0f) ? tc.wipe_feather_px * scale : 0.0f;
            const float center_px = pen_x + tc.wipe_x * scale;
            wipe = {true, tc.color_end, center_px - 0.5f * feather, center_px + 0.5f * feather};
        }

        ClipEntry text_clip = clip;
        float clip_left = origin.x + tc.pos.x * scale;
        if (tc.align_x == AlignX::Right) clip_left -= tc.max_width_px * scale;
        else if (tc.align_x == AlignX::Center) clip_left -= tc.max_width_px * scale * 0.5f;
        if (wipe.enabled && tc.max_width_px > 0) {
            const auto* layer = ctx->active_render_layer;
            if (layer) resolve_layer_chain(ctx, layer, ctx->active_ui->dpi_scale);
            const float sx = layer ? layer->resolved_scale.x : 1.f;
            const float ox = layer ? layer->resolved_offset_px.x : 0.f;
            text_clip.rect = rect_intersect(clip.rect, {clip_left * sx + ox, clip.rect.y, tc.max_width_px * scale * sx, clip.rect.h});
        }
        const uint32_t first_text_prim = ctx->active_filter_group ? ctx->filter_prim_count : ctx->prim_count;
        if (elided && tc.ellipsis) {
            emit_elided_line(ctx, tc.text.chars + pos, seg_len, tc.font_id, tc.size, tc.letter_spacing,
                pen_x / scale, base_y / scale, tc.max_width_px, text_clip, pass_color, scale, wipe.enabled ? &wipe : nullptr);
        }
        uint32_t run_pos = elided && tc.ellipsis ? trim_end : pos;
        while (run_pos < trim_end) {
            if (tc.text.chars[run_pos] == '\t') {
                pen_x += 4.0f * primary_space_adv_em * phys_px + ls_px;
                ++run_pos;
                continue;
            }
            uint32_t run_end = run_pos;
            while (run_end < trim_end && tc.text.chars[run_end] != '\t') {
                ++run_end;
            }
            const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, primary_slot, tc.text.chars + run_pos, run_end - run_pos);
            uint32_t last_cluster = UINT32_MAX;
            for (const ShapedGlyph& g : glyphs) {
                if (terminal_columns && g.cluster != last_cluster) {
                    pen_x = origin.x + (start_x_logical + pass_offset_logical.x + float(terminal_columns[run_pos + g.cluster]) * terminal_cell_width) * scale;
                    last_cluster = g.cluster;
                }
                emit_slug_glyph_quad(
                    ctx,
                    g.font_slot,
                    g.glyph_id,
                    phys_px,
                    pen_x,
                    base_y,
                    g.x_offset_em,
                    g.y_offset_em,
                    text_clip,
                    pass_color,
                    wipe.enabled ? &wipe : nullptr);
                pen_x += g.x_advance_1px * phys_px + ls_px;
            }
            run_pos = run_end;
        }

        if (!wipe.enabled && tc.max_width_px > 0) {
            Prim* target_prims = ctx->active_filter_group ? ctx->filter_prims : ctx->prims;
            const uint32_t target_count = ctx->active_filter_group ? ctx->filter_prim_count : ctx->prim_count;
            for (uint32_t i = first_text_prim; i < target_count; ++i) {
                Prim& p = target_prims[i];
                p.style.x |= uint32_t(PrimFlag_TextClip) << 4;
                const auto* layer=ctx->active_render_layer;
                const float sx=layer ? layer->resolved_scale.x : 1.f;
                const float ox=layer ? layer->resolved_offset_px.x : 0.f;
                p.style.z = std::bit_cast<uint32_t>(clip_left*sx+ox);
                p.style.w = std::bit_cast<uint32_t>((clip_left + tc.max_width_px * scale)*sx+ox);
            }
        }
        ++line_idx;
        if (end >= tc.text.length) {
            break;
        }
        pos = end + 1u;
    }
}

void emit_draw_text_cmd(
    Context* ctx,
    const TextDrawDesc& tc,
    Vec2 origin,
    float scale,
    const ClipEntry& clip, const uint32_t* terminal_columns = nullptr, float terminal_cell_width = 0) noexcept
{
    const Color shadow_col = resolve_theme_color(tc.shadow_color, active_theme(ctx).shadow);
    const bool has_main = tc.color.a > 0u || (tc.has_wipe && tc.color_end.a > 0u);
    if (!ctx || !ctx->atlas.font_valid || !tc.text.chars || tc.text.length == 0u || tc.size <= 0.0f ||
        (!has_main && shadow_col.a == 0u)) {
        return;
    }
    const uint16_t primary_slot = resolve_font_slot_idx(&ctx->atlas, tc.font_id);
    if (primary_slot == kInvalidFont) {
        return;
    }
    const float primary_ascent_em = ctx->atlas.slots[primary_slot].ascent_em;
    const float primary_space_adv_em = ctx->atlas.slots[primary_slot].space_advance_em;

    uint32_t line_count = 0u;
    float line_h_logical = 0.0f;
    const Vec2 total_sz = measure_multiline_text_metrics(
        ctx,
        tc.text,
        tc.font_id,
        tc.size,
        tc.letter_spacing,
        &line_count,
        &line_h_logical);
    if (line_count == 0u) {
        return;
    }

    float start_y_logical = tc.pos.y;
    if (tc.align_y == AlignY::Center) {
        start_y_logical -= total_sz.y * 0.5f;
    } else if (tc.align_y == AlignY::Bottom) {
        start_y_logical -= total_sz.y;
    } else if (tc.align_y == AlignY::Baseline) {
        start_y_logical -= primary_ascent_em * tc.size;
    }

    if (shadow_col.a > 0u) {
        const Vec2 base_off = {
            std::isfinite(tc.shadow_offset.x) ? tc.shadow_offset.x : 0.0f,
            std::isfinite(tc.shadow_offset.y) ? tc.shadow_offset.y : 0.0f,
        };
        const float blur = (std::isfinite(tc.shadow_blur) && tc.shadow_blur > 0.0f) ? tc.shadow_blur : 0.0f;
        if (blur <= 0.5f) {
            emit_text_cmd_pass(ctx, tc, origin, scale, clip, terminal_columns, terminal_cell_width,
                primary_slot, primary_ascent_em, primary_space_adv_em, start_y_logical, line_h_logical, base_off, shadow_col, false);
        } else {
            static constexpr float kCos8[8] = {1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f};
            static constexpr float kSin8[8] = {0.0f, 0.70710678f, 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f};
            static constexpr float kCos4[4] = {0.70710678f, -0.70710678f, -0.70710678f, 0.70710678f};
            static constexpr float kSin4[4] = {0.70710678f, 0.70710678f, -0.70710678f, -0.70710678f};
            const float r = clamp_range(blur * 0.45f, 0.5f, 24.0f);
            const bool two_ring = blur >= 4.0f;
            const float w_inner = two_ring ? 0.10f : 0.125f;
            const uint8_t inner_a = static_cast<uint8_t>(clamp_range(std::round(float(shadow_col.a) * w_inner), 0.0f, 255.0f));
            if (inner_a > 0u) {
                const Color tap_col = {shadow_col.r, shadow_col.g, shadow_col.b, inner_a};
                for (uint32_t k = 0u; k < 8u; ++k) {
                    emit_text_cmd_pass(ctx, tc, origin, scale, clip, terminal_columns, terminal_cell_width,
                        primary_slot, primary_ascent_em, primary_space_adv_em, start_y_logical, line_h_logical,
                        {base_off.x + kCos8[k] * r, base_off.y + kSin8[k] * r}, tap_col, false);
                }
            }
            if (two_ring) {
                const float r_out = r * 1.65f;
                const uint8_t outer_a = static_cast<uint8_t>(clamp_range(std::round(float(shadow_col.a) * 0.08f), 0.0f, 255.0f));
                if (outer_a > 0u) {
                    const Color tap_col = {shadow_col.r, shadow_col.g, shadow_col.b, outer_a};
                    for (uint32_t k = 0u; k < 4u; ++k) {
                        emit_text_cmd_pass(ctx, tc, origin, scale, clip, terminal_columns, terminal_cell_width,
                            primary_slot, primary_ascent_em, primary_space_adv_em, start_y_logical, line_h_logical,
                            {base_off.x + kCos4[k] * r_out, base_off.y + kSin4[k] * r_out}, tap_col, false);
                    }
                }
            }
        }
    }

    if (has_main) {
        emit_text_cmd_pass(ctx, tc, origin, scale, clip, terminal_columns, terminal_cell_width,
            primary_slot, primary_ascent_em, primary_space_adv_em, start_y_logical, line_h_logical, {0.0f, 0.0f}, tc.color, tc.has_wipe);
    }
}

void emit_vector_fill(Context* ctx, const FilledPathDesc& desc, Vec2 origin, float scale,
    const ClipEntry& clip) noexcept {
    const size_t mark = ctx->frame_arena.mark();
    const float path_scale = scale * desc.scale;
    const Vec2 base = origin + desc.offset * scale;
    if (desc.fill.a > 0u || desc.fill_end.a > 0u) {
        uint32_t count = 0u;
        SlugRawCurve* raw_mut = decode_vector_path(ctx, desc.svg_path_d, desc.commands, {}, &count);
        const SlugRawCurve* raw = raw_mut;
        if (raw_mut && count > 0u && desc.fill_rule == FillRule::EvenOdd) {
            raw = normalize_evenodd_contours(raw_mut, &count, &ctx->frame_arena);
        }
        if (raw && count > 0u) {
            float min_x = raw[0].p1x, max_x = min_x, min_y = raw[0].p1y, max_y = min_y;
            for (uint32_t i = 0u; i < count; ++i) {
                const SlugRawCurve& r = raw[i];
                min_x = std::fmin(min_x, std::fmin(r.p1x, std::fmin(r.p2x, r.p3x)));
                max_x = std::fmax(max_x, std::fmax(r.p1x, std::fmax(r.p2x, r.p3x)));
                min_y = std::fmin(min_y, std::fmin(r.p1y, std::fmin(r.p2y, r.p3y)));
                max_y = std::fmax(max_y, std::fmax(r.p1y, std::fmax(r.p2y, r.p3y)));
            }
            const CompiledSlugShape shape = compile_slug_contours(&ctx->atlas, raw, count,
                min_x, min_y, max_x - min_x, max_y - min_y, ctx);
            if (shape.has_outline) {
                push_prim(ctx, Prim::make_slug_fill({base.x + min_x * path_scale, base.y - max_y * path_scale,
                    (max_x - min_x) * path_scale, (max_y - min_y) * path_scale}, clip.rect, desc.fill,
                    shape.band_offset, shape.num_hbands, shape.num_vbands, desc.fill_end,
                    desc.gradient_dir, desc.radial_gradient, clip.radius));
            }
        }
    }
    if (desc.stroke_width > 0.0f && desc.stroke_color.a > 0u) {
        const SvgStrokeDesc sd = {
            .stroke_width = desc.stroke_width,
            .cap = desc.stroke_cap,
            .join = desc.stroke_join,
            .miter_limit = 4.0f,
        };
        const float dash_on = (desc.dash_on_px > 0.0f && desc.dash_off_px > 0.0f) ? (desc.dash_on_px / desc.scale) : 0.0f;
        const float dash_off = (desc.dash_on_px > 0.0f && desc.dash_off_px > 0.0f) ? (desc.dash_off_px / desc.scale) : 0.0f;
        const float tol = std::fmax(0.05f, 0.25f / std::fmax(path_scale, 0.25f));
        uint32_t stroke_count = 0u;
        const SlugRawCurve* sraw = expand_vector_stroke(ctx, desc.svg_path_d, desc.commands, sd, dash_on, dash_off, tol, &stroke_count);
        if (sraw && stroke_count > 0u) {
            float min_x = sraw[0].p1x, max_x = min_x, min_y = sraw[0].p1y, max_y = min_y;
            for (uint32_t i = 0u; i < stroke_count; ++i) {
                const SlugRawCurve& r = sraw[i];
                min_x = std::fmin(min_x, std::fmin(r.p1x, std::fmin(r.p2x, r.p3x)));
                max_x = std::fmax(max_x, std::fmax(r.p1x, std::fmax(r.p2x, r.p3x)));
                min_y = std::fmin(min_y, std::fmin(r.p1y, std::fmin(r.p2y, r.p3y)));
                max_y = std::fmax(max_y, std::fmax(r.p1y, std::fmax(r.p2y, r.p3y)));
            }
            const CompiledSlugShape shape = compile_slug_contours(&ctx->atlas, sraw, stroke_count,
                min_x, min_y, max_x - min_x, max_y - min_y, ctx);
            if (shape.has_outline) {
                push_prim(ctx, Prim::make_slug_fill({base.x + min_x * path_scale, base.y - max_y * path_scale,
                    (max_x - min_x) * path_scale, (max_y - min_y) * path_scale}, clip.rect, desc.stroke_color,
                    shape.band_offset, shape.num_hbands, shape.num_vbands, {}, {}, false, clip.radius));
            }
        }
    }
    ctx->frame_arena.rewind(mark);
}

// Conservative local paint bounds. Control points bound a Bezier's convex hull;
// raw SVG is not decoded twice just to decide whether to isolate it.
static Rect area_paint_bounds(const DrawCmdNode& node, Rect box, float dpi) noexcept {
    const float scale = node.world_scale * dpi;
    Rect r;
    switch (node.kind) {
        case DrawCmdKind::Rect:
            r = node.rect.rect;
            if (node.rect.angle_rad != 0.f) r = rotated_aabb(r, node.rect.angle_rad);
            break;
        case DrawCmdKind::Image: r = node.image_cmd.rect; break;
        case DrawCmdKind::Mesh: r = node.mesh.rect; break;
        case DrawCmdKind::Fill: {
            const auto& path = node.fill_cmd;
            if (!path.fill.a && !path.fill_end.a) return {};
            if (path.commands.empty()) return box;
            float l = INFINITY, t = INFINITY, b = -INFINITY, right = -INFINITY;
            const auto include = [&](Vec2 p) {
                l = std::fmin(l, p.x); t = std::fmin(t, p.y);
                right = std::fmax(right, p.x); b = std::fmax(b, p.y);
            };
            for (const auto& c : path.commands) {
                if (c.verb == PathVerb::Close) continue;
                include(c.p1);
                if (c.verb >= PathVerb::QuadTo) include(c.p2);
                if (c.verb == PathVerb::CubicTo) include(c.p3);
            }
            const float pad = path.stroke_width;
            r = {path.offset.x + (l - pad) * path.scale, path.offset.y + (t - pad) * path.scale,
                 (right - l + pad * 2.f) * path.scale, (b - t + pad * 2.f) * path.scale};
            break;
        }
        default: return {};
    }
    return {box.x + r.x * scale, box.y + r.y * scale, r.w * scale, r.h * scale};
}

static unsigned touched_corners(const ClipShapeGpu& shape, Rect area) noexcept {
    const auto b = shape.bounds, r = shape.radii;
    const float l = area.x - b.x, top = area.y - b.y;
    const float right = b.x + b.z - area.x - area.w, bottom = b.y + b.w - area.y - area.h;
    return ((l < r.x && top < r.x) ? 1u : 0u) | ((right < r.y && top < r.y) ? 2u : 0u) |
           ((right < r.z && bottom < r.z) ? 4u : 0u) | ((l < r.w && bottom < r.w) ? 8u : 0u);
}

// Clipping each paint separately makes the effective coverage 1-(1-c)^n.
// Composite overlapping canvas paints first, then apply the rounded mask once.
// A list without an area fill, a single primitive or an interior chart never
// needs an intermediate. Punch-through operations depend on the destination.
static bool isolate_draw_list(Context* ctx, const DrawCmdNode* head, Rect box, const ClipEntry& clip) noexcept {
    if (!head || !head->next || !clip.shape || ctx->active_filter_group) return false;
    if (head->layer) {
        resolve_layer_chain(ctx, head->layer, ctx->active_ui->dpi_scale);
        if (head->layer->resolved_blend_mode != BlendMode::Normal || head->layer->resolved_has_alpha_mask) return false;
    }
    const Rect bounds = layer_rect(ctx, box);
    const Rect visible = rect_intersect(bounds, clip.rect);
    if (visible.w <= 0.f || visible.h <= 0.f) return false;
    // Reject interior charts without walking their paths. Different corners
    // may be painted independently without a second render target.
    bool overlap = false;
    for (uint32_t i = clip.shape; i && !overlap; i = ctx->clip_shapes[i].meta.x) {
        const auto& shape = ctx->clip_shapes[i];
        if (!touched_corners(shape, visible)) continue;
        unsigned covered = 0;
        for (auto* node = head; node; node = node->next) {
            if (node->kind == DrawCmdKind::Hole || node->layer != head->layer) return false;
            if (overlap) continue;
            const auto paint = area_paint_bounds(*node, box, ctx->active_ui->dpi_scale);
            if (paint.w <= 0.f || paint.h <= 0.f) continue;
            const auto clipped = rect_intersect(layer_rect(ctx, paint), clip.rect);
            if (clipped.w <= 0.f || clipped.h <= 0.f) continue;
            const unsigned corners = touched_corners(shape, clipped);
            overlap = (covered & corners) != 0;
            covered |= corners;
        }
    }
    if (!overlap) return false;
    begin_filter_group(ctx, nullptr, clip, ctx->render_clip_depth);
    if (!ctx->active_filter_group) return false;
    if (head->layer) ctx->active_filter_group->opacity = head->layer->resolved_opacity;
    return true;
}

void emit_draw_list_command(
    Context* ctx,
    const DrawCmdNode* head,
    Rect box_px,
    const ClipEntry& clip,
    float dpi) noexcept
{
    const bool isolated = isolate_draw_list(ctx, head, box_px, clip);
    const uint32_t previous_clip=ctx->render_clip_index;
    const uint32_t previous_shape=ctx->render_clip_shape;
    ctx->render_clip_index=clip.indexed ? clip.shape : 0;
    ctx->render_clip_shape=clip.shape;
    const Vec2 origin = { box_px.x, box_px.y };
    const auto* previous_layer=ctx->active_render_layer;
    for (const DrawCmdNode* node = head; node != nullptr; node = node->next) {
        ctx->active_render_layer = node->layer;
        if (ctx->active_render_layer) {
            resolve_layer_chain(ctx, ctx->active_render_layer, dpi);
        }
        const float scale = node->world_scale * dpi;
        switch (node->kind) {
            case DrawCmdKind::Callback: {
                BoxExtra target = {};
                ctx->layout_draw_target = &target;
                ctx->layout_draw_scale = node->world_scale;
                push_theme(*node->cb.theme);
                node->cb.fn({0,0,box_px.w / scale,box_px.h / scale},node->cb.data);
                pop_theme();
                ctx->layout_draw_target = nullptr;
                if (target.cold) {
                    emit_draw_list_command(ctx,target.cold->draw_head,box_px,clip,dpi);
                    emit_draw_list_command(ctx,target.cold->fg_draw_head,box_px,clip,dpi);
                }
                break;
            }
            case DrawCmdKind::Beam: {
                const auto& d=node->beam;
                const Rect r={origin.x+d.rect.x*scale,origin.y+d.rect.y*scale,d.rect.w*scale,d.rect.h*scale};
                emit_border_beam(ctx,r,clip,scale_corners(d.radius,scale),d.beam,d.top_rim_alpha,d.continuous_corners,scale);
                break;
            }
            case DrawCmdKind::Hole: {
                const auto& d=node->hole;
                const Rect r={origin.x+d.rect.x*scale,origin.y+d.rect.y*scale,d.rect.w*scale,d.rect.h*scale};
                push_prim(ctx,Prim::make_punch_hole(r,clip.rect,scale_corners(d.radius,scale),d.softness,d.continuous_corners,clip.radius));
                break;
            }
            case DrawCmdKind::Mesh: {
                const auto& d=node->mesh;
                const Rect r={origin.x+d.rect.x*scale,origin.y+d.rect.y*scale,d.rect.w*scale,d.rect.h*scale};
                push_prim(ctx,Prim::make_mesh_grad(r,clip.rect,d.color_tl,d.color_tr,d.color_br,d.color_bl,
                    scale_corners(d.radius,scale),d.oklab,d.grain_intensity,d.warp_phase,d.continuous_corners,clip.radius));
                break;
            }
            case DrawCmdKind::Fill: emit_vector_fill(ctx, node->fill_cmd, origin, scale, clip); break;
            case DrawCmdKind::Shadow: {
                const ShadowDrawCmd& sd = node->shadow_cmd;
                if (sd.color.a > 0u && sd.blur > 0.0f) {
                    const Rect r_px = {
                        .x = origin.x + sd.rect.x * scale,
                        .y = origin.y + sd.rect.y * scale,
                        .w = sd.rect.w * scale,
                        .h = sd.rect.h * scale,
                    };
                    const float blur_px = sd.blur * scale;
                    push_prim(
                        ctx,
                        continuous_prim(
                            Prim::make_shadow(r_px, clip.rect, sd.color, scale_corners(sd.radius, scale), blur_px, clip.radius, sd.offset * scale),
                            sd.continuous_corners));
                }
                break;
            }
            case DrawCmdKind::Rect: {
                const RectDrawDesc& rd = node->rect;
                Rect r_px = {
                    .x = origin.x + rd.rect.x * scale,
                    .y = origin.y + rd.rect.y * scale,
                    .w = rd.rect.w * scale,
                    .h = rd.rect.h * scale,
                };
                Corners rad_px = scale_corners(rd.radius, scale);
                const float bw_px = rd.border_width * scale;
                align_border_bounds(&r_px,&rad_px,bw_px,rd.border_align);
                const bool want_multi_grad = (rd.gradient.kind != GradientKind::None) && (rd.gradient.stop_count >= 2u);
                if (want_multi_grad) {
                    push_prim(
                        ctx,
                        make_multistop_or_fallback_rect_prim(
                            ctx, r_px, clip, rd.gradient, rd.fill, rad_px, rd.border_color, bw_px,
                            rd.continuous_corners, rd.softness, rd.angle_rad));
                } else if (std::fabs(rd.angle_rad) > 1e-5f) {
                    push_prim(ctx, continuous_prim(Prim::make_rotated_rect(r_px, clip.rect, rd.fill, rd.angle_rad,
                        rad_px, rd.border_color, bw_px, clip.radius), rd.continuous_corners));
                } else if (rd.fill.a > 0u || (bw_px > 0.0f && rd.border_color.a > 0u)) {
                    push_prim(
                        ctx,
                        continuous_prim(Prim::make_rect(
                            r_px,
                            clip.rect,
                            rd.fill,
                            rad_px,
                            rd.border_color,
                            bw_px,
                            rd.softness,
                            clip.radius), rd.continuous_corners));
                }
                break;
            }
            case DrawCmdKind::Line: {
                const LineDesc& ld = node->line;
                Vec2 a = origin + ld.from * scale;
                Vec2 b = origin + ld.to * scale;
                float thickness = std::fmax(ld.thickness * scale, 0.75f);
                if (ctx->active_ui->pixel_snap && ld.glow_px <= 0 && (a.x == b.x || a.y == b.y)) {
                    thickness = std::fmax(1.0f, std::round(thickness));
                    const float offset = std::fmod(thickness, 2.0f) * 0.5f;
                    if (a.x == b.x) a.x = b.x = std::round(a.x - offset) + offset;
                    else a.y = b.y = std::round(a.y - offset) + offset;
                }
                const Vec2 mid = (a + b) * 0.5f;
                const float hw = thickness * 0.5f;
                const Color c_end = (ld.color_end.a > 0u) ? ld.color_end : ld.color;
                push_prim(
                    ctx,
                    Prim::make_bezier_wire(
                        a, mid, b, clip.rect, ld.color, c_end, hw, ld.glow_color, ld.glow_px * scale, clip.radius));
                break;
            }
            case DrawCmdKind::Polyline: {
                const DrawCmdPolyPayload& pl = node->poly;
                if (!pl.points || pl.count < 2u || pl.color.a == 0u) {
                    break;
                }
                const float hw = 0.5f * ((pl.thickness * scale > 0.75f) ? (pl.thickness * scale) : 0.75f);
                const float glow = pl.glow_px * scale;
                const uint32_t segs = (pl.closed && pl.count >= 3u)
                    ? pl.count
                    : (pl.count - 1u);
                for (uint32_t i = 0u; i < segs; ++i) {
                    const Vec2 a = origin + pl.points[i] * scale;
                    const Vec2 b = origin + pl.points[(i + 1u) % pl.count] * scale;
                    const Vec2 mid = (a + b) * 0.5f;
                    push_prim(
                        ctx,
                        Prim::make_bezier_wire(
                            a, mid, b, clip.rect, pl.color, pl.color, hw, pl.glow_color, glow, clip.radius));
                }
                break;
            }
            case DrawCmdKind::Bezier: {
                const BezierDesc& bz = node->bezier;
                const float hw = 0.5f * ((bz.thickness * scale > 0.75f) ? (bz.thickness * scale) : 0.75f);
                const float glow = bz.glow_px * scale;
                const Color c_end = (bz.color_end.a > 0u) ? bz.color_end : bz.color_start;
                const Vec2 p0 = origin + bz.p0 * scale;
                const Vec2 p1 = origin + bz.p1 * scale;
                const Vec2 p2 = origin + bz.p2 * scale;
                if (!bz.cubic) {
                    push_prim(
                        ctx,
                        Prim::make_bezier_wire(
                            p0, p1, p2, clip.rect, bz.color_start, c_end, hw, bz.glow_color, glow, clip.radius));
                } else {
                    const Vec2 p3 = origin + bz.p3 * scale;
                    const auto eval_c = [&](float t) noexcept -> Vec2 {
                        const float u = 1.0f - t;
                        return p0 * (u * u * u) + p1 * (3.0f * u * u * t) + p2 * (3.0f * u * t * t) + p3 * (t * t * t);
                    };
                    const auto eval_d = [&](float t) noexcept -> Vec2 {
                        const float u = 1.0f - t;
                        return ((p1 - p0) * (u * u) + (p2 - p1) * (2.0f * u * t) + (p3 - p2) * (t * t)) * 3.0f;
                    };
                    constexpr float dt = 0.25f;
                    for (uint32_t i = 0u; i < 4u; ++i) {
                        const float t0 = static_cast<float>(i) * dt;
                        const float t1 = static_cast<float>(i + 1u) * dt;
                        const Vec2 a = eval_c(t0);
                        const Vec2 d = eval_c(t1);
                        const Vec2 b_ctrl = a + eval_d(t0) * (dt / 3.0f);
                        const Vec2 c_ctrl = d - eval_d(t1) * (dt / 3.0f);
                        const Vec2 q_ctrl = (b_ctrl + c_ctrl) * 0.75f - (a + d) * 0.25f;
                        const Color cs = Color::lerp(bz.color_start, c_end, t0);
                        const Color ce = Color::lerp(bz.color_start, c_end, t1);
                        push_prim(
                            ctx,
                            Prim::make_bezier_wire(
                                a, q_ctrl, d, clip.rect, cs, ce, hw, bz.glow_color, glow, clip.radius));
                    }
                }
                break;
            }
            case DrawCmdKind::Ring: {
                const RingDesc& rn = node->ring;
                const Vec2 center_px = origin + rn.center * scale;
                const float r_px = (rn.radius > 0.5f) ? (rn.radius * scale) : (0.5f * scale);
                const float half_t_px = 0.5f * ((rn.thickness > 0.75f) ? (rn.thickness * scale) : (0.75f * scale));
                if (rn.track_color.a > 0u) {
                    push_prim(
                        ctx,
                        Prim::make_ring_arc(
                            center_px,
                            r_px,
                            half_t_px,
                            0.0f,
                            6.28318531f,
                            clip.rect,
                            rn.track_color,
                            rn.track_color,
                            false,
                            Color{},
                            0.0f,
                            clip.radius));
                }
                const Color col_end = (rn.color_end.a > 0u) ? rn.color_end : rn.color;
                if (rn.color.a > 0u || col_end.a > 0u) {
                    push_prim(
                        ctx,
                        Prim::make_ring_arc(
                            center_px,
                            r_px,
                            half_t_px,
                            rn.start_angle_rad,
                            rn.sweep_angle_rad,
                            clip.rect,
                            rn.color,
                            col_end,
                            rn.round_caps,
                            rn.glow_color,
                            rn.glow_px * scale,
                            clip.radius));
                }
                break;
            }
            case DrawCmdKind::Icon: {
                const IconDrawDesc& ic = node->icon;
                const Rect target_px = {
                    .x = origin.x + ic.rect.x * scale,
                    .y = origin.y + ic.rect.y * scale,
                    .w = ic.rect.w * scale,
                    .h = ic.rect.h * scale,
                };
                emit_vector_icon_quad(ctx, ic.icon_id, target_px, ic.color, clip, ic.angle_rad);
                break;
            }
            case DrawCmdKind::Text: {
                emit_draw_text_cmd(ctx, node->text_payload.cmd, origin, scale, clip,
                    node->text_payload.terminal_columns, node->text_payload.terminal_cell_width);
                break;
            }
            case DrawCmdKind::Image: {
                const ImageDrawDesc& im = node->image_cmd;
                if ((!im.texture && im.sprite_id == kInvalidSprite) || im.tint.a == 0u || im.rect.w <= 0.0f || im.rect.h <= 0.0f) {
                    break;
                }
                Rect target_px = {
                    .x = origin.x + im.rect.x * scale,
                    .y = origin.y + im.rect.y * scale,
                    .w = im.rect.w * scale,
                    .h = im.rect.h * scale,
                };
                Vec2 uv_min = { im.uv_rect.x, im.uv_rect.y };
                Vec2 uv_max = { im.uv_rect.x + im.uv_rect.w, im.uv_rect.y + im.uv_rect.h };
                apply_image_fit(ctx, im.fit, im.source_size, im.sprite_id, &target_px, &uv_min, &uv_max);
                const bool layer_rot = ctx->active_render_layer && std::fabs(ctx->active_render_layer->resolved_rotation_rad) > 1e-4f;
                if (ctx->active_ui->pixel_snap && !layer_rot) target_px = snap_pixel_rect(target_px);
                if (im.sprite_id != kInvalidSprite && !resolve_sprite_uv_rect(ctx, im.sprite_id, uv_min, uv_max, &uv_min, &uv_max)) break;
                const uint8_t img_flags = static_cast<uint8_t>(
                    ((im.sprite_id != kInvalidSprite || surface_texture_premultiplied(ctx, im.texture) ||
                      is_texture_premultiplied(ctx, im.texture)) ? PrimFlag_Premultiplied : PrimFlag_None) |
                    (im.continuous_corners ? PrimFlag_LinearGrad : PrimFlag_None));
                push_prim(
                    ctx,
                    Prim::make_texture(
                        target_px,
                        clip.rect,
                        uv_min,
                        uv_max,
                        0u,
                        Corners::all(im.radius * scale),
                        im.tint,
                        Color{},
                        0.0f,
                        img_flags,
                        clip.radius),
                    im.sprite_id != kInvalidSprite ? nullptr : im.texture);
                break;
            }
        }
    }
    if (isolated) finalize_filter_group(ctx);
    ctx->render_clip_index=previous_clip;
    ctx->render_clip_shape=previous_shape;
    ctx->active_render_layer=previous_layer;
}

static void track_scroll_inertia(WindowUiState& ui, uint32_t id) noexcept {
    if (ui.scroll_inertia_rescan) return;
    for (uint32_t i = 0; i < ui.scroll_inertia_ids.count; ++i) {
        if (ui.scroll_inertia_ids.data[i] == id) return;
    }
    if (!ui.scroll_inertia_ids.push(id)) ui.scroll_inertia_rescan = true;
}

static bool has_scroll_velocity(const WidgetState& ws) noexcept {
    // Axes disabled by the layout keep their velocity until re-enabled or reset.
    return ws.scroll_vel.x != 0.0f || ws.scroll_vel.y != 0.0f ||
        (ws.cold && (ws.cold->vscroll_vel_y != 0.0 || ws.cold->edit_scroll_vel_y != 0.0f ||
            ws.cold->scroll_overscroll.x != 0.0f || ws.cold->scroll_overscroll.y != 0.0f ||
            ws.cold->scroll_overscroll_vel.x != 0.0f || ws.cold->scroll_overscroll_vel.y != 0.0f));
}

static void integrate_scroll_inertia(Context* ctx) noexcept {
    WindowUiState& ui = *ctx->active_ui;
    auto& ids = ui.scroll_inertia_ids;
    if (ui.sim_dt <= 0.0f || (ids.count == 0u && !ui.scroll_inertia_rescan)) {
        return;
    }

    constexpr float kScrollFriction = 10.5f;
    const float decay = std::exp(-kScrollFriction * ui.sim_dt);
    const float step_factor = (1.0f - decay) / kScrollFriction;
    const auto step = [&](WidgetState& ws) noexcept {
        if (ws.key == ui.touch_scroll_active_id) return;
        bool moving = false;
        if (ws.cold && has_scroll_velocity(ws)) {
            WidgetCold& c = *ws.cold;
            advance_motion(ctx, &c.scroll_overscroll.x, &c.scroll_overscroll_vel.x, 0.0f, SpringSpec::snappy());
            advance_motion(ctx, &c.scroll_overscroll.y, &c.scroll_overscroll_vel.y, 0.0f, SpringSpec::snappy());
            if (ws.is_multiline_input && c.edit_scroll_vel_y != 0.0f) {
                moving |= step_scroll_axis(&c.edit_scroll_y, &c.edit_scroll_vel_y,
                    c.edit_max_scroll_y, decay, step_factor);
                c.edit_reveal_caret = false;
            }
        }
        if (ws.is_scroll_x) {
            moving |= step_scroll_axis(&ws.scroll_pos.x, &ws.scroll_vel.x, ws.scroll_max.x, decay, step_factor);
        }
        if (ws.is_scroll_y) {
            const float vel_before = ws.scroll_vel.y;
            moving |= step_scroll_axis(&ws.scroll_pos.y, &ws.scroll_vel.y, ws.scroll_max.y, decay, step_factor);
            if (vel_before > 0.0f && ws.scroll_vel.y >= -1.0f && ws.scroll_pos.y >= ws.scroll_max.y - 2.0f) {
                ws.scroll_stuck_bottom = true;
            }
        }
        if (ws.is_virtual_list && ws.cold) {
            moving |= step_scroll_axis_d(
                &ws.cold->vscroll_pos_y,
                &ws.cold->vscroll_vel_y,
                ws.cold->vscroll_max_y,
                static_cast<double>(decay),
                static_cast<double>(step_factor));
        }
        if (moving) {
            ++ui.active_anim_count;
        }
    };

    if (ui.scroll_inertia_rescan) {
        ids.clear();
        ui.scroll_inertia_rescan = false;
        for (uint32_t i = 0u; i < ui.states.capacity; ++i) {
            WidgetState& ws = ui.states.entries[i];
            if (ws.key == 0u) {
                continue;
            }
            step(ws);
            if (!ui.scroll_inertia_rescan && has_scroll_velocity(ws) && !ids.push(ws.key)) {
                ui.scroll_inertia_rescan = true;
            }
        }
        return;
    }

    uint32_t active_count = 0u;
    for (uint32_t i = 0u; i < ids.count; ++i) {
        if (WidgetState* ws = state_map_find(&ui.states, ids.data[i])) {
            step(*ws);
            if (has_scroll_velocity(*ws)) {
                ids.data[active_count++] = ws->key;
            }
        }
    }
    ids.count = active_count;
}

static uint8_t touch_scroll_axes(const WidgetState& ws) noexcept {
    return static_cast<uint8_t>((ws.is_scroll_x ? 1u : 0u) |
        ((ws.is_scroll_y || ws.is_virtual_list || ws.is_multiline_input) ? 2u : 0u));
}

static double touch_scroll_y_max(const WidgetState& ws) noexcept {
    if (ws.is_virtual_list) return ws.cold->vscroll_max_y;
    if (ws.is_multiline_input) return ws.cold->edit_max_scroll_y;
    return ws.scroll_max.y;
}

static float rubber_band_scroll(double pos, double limit, float dim, float drag, float& raw_over, double& clamped) noexcept {
    const double wanted = pos + static_cast<double>(raw_over) - static_cast<double>(drag);
    clamped = clamp_double(wanted, 0.0, limit);
    raw_over = static_cast<float>(wanted - clamped);
    const float resisted = raw_over * kTouchRubberBandFactor;
    return dim > 0.0f ? resisted * dim / (dim + std::fabs(resisted)) : 0.0f;
}

static void cancel_touch_press(Context* ctx, WindowUiState& ui) noexcept {
    if (WidgetState* ws = state_map_find(&ui.states, ui.active_id)) ws->pressed_this_frame = false;
    clear_pressed_widget(ui);
    ui.active_id = 0u;
    ui.pan_canvas_id = 0u;
    if (WidgetState* ws = state_map_find(&ui.states, ui.marquee_canvas_id); ws && ws->cold) {
        ws->cold->canvas_marquee_active = false;
    }
    ui.marquee_canvas_id = 0u;
    if (ctx) ctx->drag.active = false;
    ui.left_pressed_this_frame = false;
}

static uint32_t touch_overlay_focus_owner(const WindowUiState& ui, uint32_t id) noexcept {
    if (!id || !ui.touch_edit_overlay_owner || ui.touch_edit_overlay_frame + 1u < ui.frame_index) return 0u;
    for (uint32_t slot = 0u; slot < 6u; ++slot) {
        if (id == id_index(ui.touch_edit_overlay_owner, kTouchEditOverlayTag + slot))
            return ui.touch_edit_overlay_owner;
    }
    return 0u;
}

static bool update_touch_scroll(Context* ctx, bool pressed_now) noexcept {
    WindowUiState& ui = *ctx->active_ui;
    if (!ui.touch_release_pending && (!ui.event_pointer_down || ui.pointer_state.kind != PointerKind::Touch))
        return false;

    if ((pressed_now || (ui.touch_passed_slop && !ui.touch_scroll_active && ui.touch_scroll_candidate_id != 0u)) &&
        !ui.touch_used_multiple_fingers && !ui.touch_long_press_fired) {
        uint32_t top = 0u, span = 0u;
        hitbox_run_hit_test(ui.hitboxes.data, ui.hitboxes.count, ui.touch_scroll_start_pos, true,
            &ui.pointer_over_ids, &top, &span);
        if (pressed_now) ui.touch_hold_id = touch_overlay_focus_owner(ui, top) ? 0u : top;
        ui.touch_scroll_candidate_id = 0u;
        const Vec2 motion = ui.touch_press_motion;
        const uint8_t dominant = std::fabs(motion.x) > std::fabs(motion.y) ? 1u : 2u;
        uint32_t fallback = 0u;
        const auto& over = ui.pointer_over_ids;
        for (uint32_t i = over.count; i > 0u; --i) {
            WidgetState* ws = state_map_find(&ui.states, over.data[i - 1u]);
            if (!ws || !ws->is_user_element) continue;
            const uint8_t axes = touch_scroll_axes(*ws);
            if (!axes || ((ws->is_virtual_list || ws->is_multiline_input) && !ws->cold)) continue;
            if (pressed_now && !ui.touch_passed_slop) {
                ui.touch_scroll_candidate_id = ws->key;
                break;
            }
            if ((axes & dominant) == 0u) continue;
            if (fallback == 0u) fallback = ws->key;
            if ((dominant == 1u ? ws->scroll_max.x : touch_scroll_y_max(*ws)) > 0.0) {
                ui.touch_scroll_candidate_id = ws->key;
                break;
            }
        }
        if (ui.touch_scroll_candidate_id == 0u) ui.touch_scroll_candidate_id = fallback;
        if (ui.touch_passed_slop && !ui.touch_release_canceled) {
            WidgetState* ws = state_map_find(&ui.states, ui.touch_scroll_candidate_id);
            if (ws) {
                if (WidgetCold* c = ensure_widget_cold(ws)) {
                    ui.touch_scroll_active = true;
                    ui.touch_scroll_active_id = ws->key;
                    ui.touch_scroll_locked_axis = touch_scroll_axes(*ws) == 3u ? 3u : dominant;
                    ui.touch_scroll_raw_over = {};
                    c->scroll_overscroll = c->scroll_overscroll_vel = {};
                }
            }
        }
    }

    const bool suppress = ui.touch_scroll_active || ui.touch_used_multiple_fingers ||
        ui.touch_long_press_fired || (ui.touch_release_pending && ui.touch_release_canceled);
    if (suppress) cancel_touch_press(ctx, ui);
    if (ui.touch_scroll_active) {
        WidgetState* ws = state_map_find(&ui.states, ui.touch_scroll_active_id);
        const bool finishing = ui.touch_release_pending || ui.touch_used_multiple_fingers || !ws;
        if (ws) {
            WidgetCold& c = *ws->cold;
            ws->scroll_vel = {};
            c.vscroll_vel_y = 0.0;
            c.edit_scroll_vel_y = 0.0f;
            if (!ui.touch_release_canceled && !ui.touch_used_multiple_fingers) {
                const Vec2 pos = ui.event_pointer_pos;
                const Vec2 delta = pos - ui.touch_scroll_last_pos;
                ui.touch_scroll_last_pos = pos;
                double next = 0.0;
                if ((ui.touch_scroll_locked_axis & 1u) != 0u) {
                    c.scroll_overscroll.x = rubber_band_scroll(ws->scroll_pos.x, ws->scroll_max.x,
                        ws->last_box_logical.w, delta.x, ui.touch_scroll_raw_over.x, next);
                    ws->scroll_pos.x = static_cast<float>(next);
                }
                if ((ui.touch_scroll_locked_axis & 2u) != 0u) {
                    const double current = ws->is_virtual_list ? c.vscroll_pos_y
                        : ws->is_multiline_input ? c.edit_scroll_y : ws->scroll_pos.y;
                    c.scroll_overscroll.y = rubber_band_scroll(current, touch_scroll_y_max(*ws),
                        ws->last_box_logical.h, delta.y, ui.touch_scroll_raw_over.y, next);
                    if (ws->is_virtual_list) c.vscroll_pos_y = next;
                    else if (ws->is_multiline_input) {
                        c.edit_scroll_y = static_cast<float>(next);
                        c.edit_reveal_caret = false;
                    } else {
                        ws->scroll_pos.y = static_cast<float>(next);
                        ws->scroll_stuck_bottom = next >= ws->scroll_max.y - 0.5;
                    }
                }
                if (finishing && !ctx->reduced_motion && c.scroll_overscroll.x == 0.0f && c.scroll_overscroll.y == 0.0f) {
                    const Vec2 vel = pointer_velocity();
                    if ((ui.touch_scroll_locked_axis & 1u) != 0u) ws->scroll_vel.x = -vel.x;
                    if ((ui.touch_scroll_locked_axis & 2u) != 0u) {
                        if (ws->is_virtual_list) c.vscroll_vel_y = -static_cast<double>(vel.y);
                        else if (ws->is_multiline_input) c.edit_scroll_vel_y = -vel.y;
                        else ws->scroll_vel.y = -vel.y;
                    }
                }
            }
            if (finishing) track_scroll_inertia(ui, ws->key);
        }
        if (finishing) {
            ui.touch_scroll_active = false;
            ui.touch_scroll_active_id = 0u;
            ui.touch_scroll_locked_axis = 0u;
        }
    }
    return suppress;
}

static Vec2 scroll_rect_into_view(WindowUiState& ui, uint32_t id, Rect view, Rect item,
                                  float margin, bool tab_focus) noexcept {
    const WidgetState* ws = state_map_find(&ui.states, id);
    if (!ws || view.is_empty() || item.is_empty()) return {};

    const auto delta = [=](float pos, float size, float origin, float extent) noexcept {
        float leading = pos - (origin + margin);
        float trailing = pos + size - (origin + extent - margin);
        if (tab_focus && size > extent) std::swap(leading, trailing);
        return leading < 0.0f ? leading : std::max(0.0f, trailing);
    };
    Vec2 move = {};
    if (ws->scroll_max.x > 0.5f && (!tab_focus || ws->is_scroll_x)) move.x = delta(item.x, item.w, view.x, view.w);
    if (ws->scroll_max.y > 0.5f && (!tab_focus || ws->is_scroll_y)) move.y = delta(item.y, item.h, view.y, view.h);
    if (move.x == 0.0f && move.y == 0.0f) return {};

    const Vec2 before = ws->scroll_pos;
    set_scroll_offset(id, before + move);
    return scroll_offset(id) - before;
}

static Rect tab_focus_view(const LayoutEngine* layout, const LayoutNode& scroll,
                           const LayoutNode* branch, Rect target) noexcept {
    const Rect view = scroll.bounds;
    float left = view.x, right = view.x + view.w;
    float top = view.y, bottom = view.y + view.h;
    const bool inside = target.x >= left && target.y >= top &&
                        target.x + target.w <= right && target.y + target.h <= bottom;
    while (branch != &scroll) {
        const LayoutNode* path_child = branch;
        branch = &layout->nodes.data[branch->parent_idx];
        if (!branch->has_sticky_children) continue;
        uint32_t remaining = layout_cold(layout, *branch)->sticky_child_count;
        for (uint32_t i = branch->first_child; remaining && i != kLayoutInvalidNode; i = layout->nodes.data[i].next_sibling) {
            const LayoutNode& child = layout->nodes.data[i];
            const LayoutNodeCold* cold = layout_cold(layout, child);
            if (!cold || cold->position_mode != PositionMode::Sticky) continue;
            --remaining;
            const Rect b = child.bounds;
            if (&child == path_child || (inside && !target.intersects(b))) continue;
            const Insets& inset = cold->insets;
            if (scroll.scroll_y && b.x < target.x + target.w && target.x < b.x + b.w) {
                const float y0 = view.y + inset.top;
                const float y1 = view.y + view.h - b.h - inset.bottom;
                if ((inset.mask & InsetFlag_Top) && b.y <= y0 && view.intersects({b.x, y0, b.w, b.h}))
                    top = std::max(top, y0 + b.h);
                if ((inset.mask & InsetFlag_Bottom) && b.y >= y1 && view.intersects({b.x, y1, b.w, b.h}))
                    bottom = std::min(bottom, y1);
            }
            if (scroll.scroll_x && b.y < target.y + target.h && target.y < b.y + b.h) {
                const float x0 = view.x + inset.left;
                const float x1 = view.x + view.w - b.w - inset.right;
                if ((inset.mask & InsetFlag_Left) && b.x <= x0 && view.intersects({x0, b.y, b.w, b.h}))
                    left = std::max(left, x0 + b.w);
                if ((inset.mask & InsetFlag_Right) && b.x >= x1 && view.intersects({x1, b.y, b.w, b.h}))
                    right = std::min(right, x1);
            }
        }
    }
    return {left, top, right - left, bottom - top};
}

static void reveal_tab_focus(WindowUiState& ui, uint32_t id) noexcept {
    const LayoutNode* node = layout_engine_find_completed_node(ui.layout, id);
    if (!node) return;
    const LayoutNode* branch = node;
    Rect target = node->bounds;
    while (!node->is_floating && node->parent_idx != kLayoutInvalidNode && !target.is_empty()) {
        const LayoutNode& parent = ui.layout->nodes.data[node->parent_idx];
        Rect view = parent.bounds;
        if (parent.scroll_x || parent.scroll_y) {
            if (!node->is_absolute || layout_cold(ui.layout, *node)->absolute_scrolls_with_parent) {
                view = tab_focus_view(ui.layout, parent, branch, target);
                const Vec2 moved = scroll_rect_into_view(ui, parent.id, view, target, 0.0f, true);
                target.x -= moved.x;
                target.y -= moved.y;
            }
            branch = &parent;
        }
        if (parent.clip_x || parent.clip_y) target = rect_intersect(target, view);
        node = &parent;
    }
}

static void avoid_soft_keyboard(Context* ctx, float logical_height) noexcept {
    WindowUiState& ui = *ctx->active_ui;
    if (ui.touch_scroll_active || ui.prev_ime_focused_id == 0u || ui.prev_ime_focused_id != ui.focus_id ||
        ui.ime_cursor_logical.h <= 0.0f) return;
    const float bottom = window_keyboard_insets(ctx).bottom;
    if (bottom <= 0.0f) return;
    const Rect caret = ui.ime_cursor_logical;
    float remaining = caret.y + caret.h + kKeyboardCaretMargin - (logical_height - bottom);
    if (remaining <= 0.0f) return;

    for (uint32_t i = ui.hitboxes.count; i > 0u; --i) {
        const HitboxEntry& hit = ui.hitboxes.data[i - 1u];
        if (hit.id != ui.prev_ime_focused_id) continue;
        uint32_t parent = hit.parent_idx;
        while (parent < i - 1u && remaining > 0.0f) {
            const HitboxEntry& ancestor = ui.hitboxes.data[parent];
            if (WidgetState* ws = state_map_find(&ui.states, ancestor.id)) {
                if (ws->is_virtual_list && ws->cold) {
                    WidgetCold& c = *ws->cold;
                    const double delta = std::fmin(static_cast<double>(remaining), c.vscroll_max_y - c.vscroll_pos_y);
                    c.vscroll_pos_y += delta;
                    c.vscroll_vel_y = 0.0;
                    remaining -= static_cast<float>(delta);
                } else if (ws->is_scroll_y) {
                    const float delta = std::fmin(remaining, ws->scroll_max.y - ws->scroll_pos.y);
                    ws->scroll_pos.y += delta;
                    ws->scroll_vel.y = 0.0f;
                    remaining -= delta;
                }
            }
            if (ancestor.is_floating_root || ancestor.parent_idx >= parent) break;
            parent = ancestor.parent_idx;
        }
        break;
    }
}

static void zoom_canvas_at(Context* ctx, WidgetState& ws, Vec2 pointer, float factor) noexcept {
    WidgetCold& c = *ws.cold;
    const float old_zoom = c.canvas_zoom > 1e-4f ? c.canvas_zoom : 1.0f;
    const float zoom = clamp_range(old_zoom * factor, c.canvas_min_zoom, c.canvas_max_zoom);
    const Rect box = ws.last_box_logical;
    const Vec2 local = {pointer.x - box.x, pointer.y - box.y};
    c.canvas_pan = local - (local - c.canvas_pan) * (zoom / old_zoom);
    c.canvas_zoom = zoom;
    request_redraw(ctx);
}

void begin_bound_frame(Context* ctx, const FrameDesc& desc) noexcept {
    if (!ctx || ctx->in_frame || !ctx->active_ui) {
        return;
    }
    ctx->trace_update_start_ticks = SDL_GetPerformanceCounter();
    ctx->trace_update_end_ticks = 0u;
    if (!ctx->active_ui->layout) {
        const float raw_dpi = (desc.dpi_scale > 0.0f) ? desc.dpi_scale : 1.0f;
        const float dpi = raw_dpi * (ctx->ui_zoom > 0.0f ? ctx->ui_zoom : 1.0f);
        const float init_w = desc.viewport_w ? (static_cast<float>(desc.viewport_w) / dpi) : 1280.0f;
        const float init_h = desc.viewport_h ? (static_cast<float>(desc.viewport_h) / dpi) : 720.0f;
        if (!ensure_window_ui_layout(ctx, ctx->active_ui, init_w, init_h)) {
            return;
        }
    }
    set_current_context(ctx);
    ctx->in_frame = true;
    ctx->theme_depth = 0u;
    ctx->theme_overflow = 0u;
    ctx->active_ui->bloom_intensity = std::isfinite(desc.bloom_intensity) ? clamp_range(desc.bloom_intensity,0,8) : 0;
    ctx->active_ui->bloom_threshold = std::isfinite(desc.bloom_threshold) ? clamp_range(desc.bloom_threshold,0,1) : .7f;
    ctx->draw_list_window = ctx->active_window;
    ctx->active_ui->current_layer=nullptr;
    ctx->active_ui->layout->culling_enabled = true;
    ctx->active_ui->subtree_capture = nullptr;
    ctx->active_ui->subtree_depth = 0u;
    ctx->active_ui->cached_subtree_hits = 0u;
    ctx->active_ui->last_released_drag_dist_sq = 0.0f;
    ctx->active_ui->box_build_stack = nullptr;
    ctx->active_ui->box_build_depth = 0u;
    ctx->active_ui->a11y_snapshot_dirty = false;
    ctx->active_ui->has_any_layer = false;
    ctx->active_render_layer=nullptr;
    ctx->active_ui->focus_scope_depth = 0;
    ctx->active_ui->popup_depth = 0;
    ctx->active_ui->tab_bar_depth = 0;
    ctx->active_ui->title_bar_depth = 0;
    ctx->active_ui->modal_depth = 0;
    ctx->active_ui->menu_bar_id = 0;
    ctx->active_ui->focus_scope = 0;
    ctx->layout_start_ticks = SDL_GetPerformanceCounter();
    if (ctx->trace_enabled) {
        auto& w = *ctx->active_ui;
        w.trace_reasons = w.trace_pending;
        w.trace_pending = 0;
        w.trace_old_focus = w.focus_id;
        w.trace_handler = 0u;
        w.trace_state_slot = w.trace_binding = w.trace_callbacks = w.trace_state_writes = 0u;
        w.trace_source = 0u;
        if (!w.frame_index) w.trace_reasons |= RedrawInitial;
        if (w.active_anim_count) w.trace_reasons |= RedrawMotion;
        if (w.redraw_budget) w.trace_reasons |= RedrawBudget;
        if (desc.key_pressed_code || w.pending_key_count) w.trace_reasons |= RedrawKey;
        if (desc.scroll_delta.x || desc.scroll_delta.y) w.trace_reasons |= RedrawWheel;
        if (std::isfinite(desc.pointer_pos.x) && (desc.pointer_pos.x != w.pointer_pos.x ||
            desc.pointer_pos.y != w.pointer_pos.y || desc.pointer_down != w.prev_pointer_down)) w.trace_reasons |= RedrawPointer;
    }
    ++ctx->active_ui->frame_index;
    const auto seen_states = ctx->active_ui->states.seen_words();
    if (!seen_states.empty()) std::memset(seen_states.data(), 0, seen_states.size_bytes());
    const float ts = std::isfinite(ctx->time_scale)
        ? ((ctx->time_scale > 0.0f) ? ctx->time_scale : 0.0f)
        : 1.0f;
    const float raw_dt = (std::isfinite(desc.dt_seconds) && desc.dt_seconds > 0.0f)
        ? desc.dt_seconds
        : 0.0f;
    ctx->active_ui->elapsed_seconds += raw_dt * ts;
    ctx->active_ui->pointer_clock_sec += static_cast<double>(raw_dt);

    if (ctx->active_ui->redraw_budget > 0u) {
        --ctx->active_ui->redraw_budget;
    }
    ctx->active_ui->sim_dt = (raw_dt > 0.1f) ? (1.0f / 60.0f) : raw_dt;
    ctx->active_ui->sim_dt *= ts;
    ctx->active_ui->active_anim_count = 0u;
    ctx->active_ui->desired_cursor = Cursor::Arrow;

    ctx->active_ui->prev_ime_focused_id = ctx->active_ui->ime_focused_id;
    ctx->active_ui->ime_focused_id = 0u;
    ctx->active_ui->ime_properties = {};
    auto& input_ui = *ctx->active_ui;
    input_ui.frame_back_pressed = input_ui.pending_back_pressed;
    input_ui.pending_back_pressed = false;
    if (input_ui.frame_back_pressed && (input_ui.prev_ime_focused_id != 0u || input_ui.ime_preedit.count != 0u)) {
        cancel_ime_composition(ctx);
        request_focus(0u);
        input_ui.frame_back_pressed = false;
    }
    input_ui.long_press_triggered_id = 0u;
    if (input_ui.pending_text_op_count) {
        std::swap(input_ui.frame_text_ops, input_ui.pending_text_ops);
        std::swap(input_ui.frame_text_op_capacity, input_ui.pending_text_op_capacity);
    }
    if (input_ui.pending_text_utf8_len) {
        std::swap(input_ui.frame_text_utf8, input_ui.pending_text_utf8);
        std::swap(input_ui.frame_text_utf8_capacity, input_ui.pending_text_utf8_capacity);
    }
    input_ui.frame_text_op_count = input_ui.pending_text_op_count;
    // Deferred operations replay in the editor. Raw input subscribers already saw those bytes.
    const uint32_t prefix = input_ui.deferred_text.bytes;
    input_ui.frame_typed_text = input_ui.pending_text_utf8_len > prefix
        ? Str{input_ui.frame_text_utf8 + prefix, input_ui.pending_text_utf8_len - prefix} : Str{};
    input_ui.pending_text_op_count = 0u;
    input_ui.pending_text_utf8_len = 0u;

    uint16_t kmods = static_cast<uint16_t>(desc.key_mods | ctx->active_ui->event_key_mods);
    ctx->active_ui->frame_key_mods = kmods;
    ctx->active_ui->frame_escape_consumed_by_ime = ctx->active_ui->pending_escape_consumed_by_ime;
    ctx->active_ui->pending_escape_consumed_by_ime = false;
    ctx->active_ui->frame_ime_comp_edited = ctx->active_ui->pending_ime_comp_edited;
    ctx->active_ui->pending_ime_comp_edited = false;

    ctx->active_ui->frame_key_count = ctx->active_ui->pending_key_count;
    if (ctx->active_ui->frame_key_count > 0u) {
        std::memcpy(ctx->active_ui->frame_keys, ctx->active_ui->pending_keys, size_t(ctx->active_ui->frame_key_count) * sizeof(KeyEventEntry));
    }
    ctx->active_ui->pending_key_count = 0u;

    if (desc.key_pressed_code == SDLK_TAB || desc.key_pressed_code == SDLK_LEFT || desc.key_pressed_code == SDLK_RIGHT ||
        desc.key_pressed_code == SDLK_UP || desc.key_pressed_code == SDLK_DOWN) ctx->active_ui->keyboard_focus_active = true;
    if (desc.key_pressed_code != 0u) {
        if (ctx->active_ui->frame_key_count < kMaxKeyEventsPerFrame) {
            ctx->active_ui->frame_keys[ctx->active_ui->frame_key_count++] = KeyEventEntry{
                .key = desc.key_pressed_code,
                .mods = ctx->active_ui->frame_key_mods,
                .repeat = false,
            };
        }
        if (ctx->active_ui->ime_preedit.count == 0u) {
            const WidgetState* tab_ws=state_map_find(&ctx->active_ui->states,ctx->active_ui->focus_id);
            const bool tab_shift = (ctx->active_ui->frame_key_mods & Mod_Shift) != 0u;
            const bool tab_other_mods = (ctx->active_ui->frame_key_mods & (Mod_Ctrl | Mod_Alt | Mod_Super)) != 0u;
            const bool tab_has_buf = tab_ws && tab_ws->cold && tab_ws->cold->edit_text_buffer != nullptr;
            if (desc.key_pressed_code == SDLK_TAB && !tab_other_mods &&
                !(tab_ws && (tab_has_buf || tab_ws->capture_tab_key || tab_ws->suppress_popup_keys || (tab_ws->accept_ghost_on_tab && !tab_shift)))) {
                ctx->active_ui->pending_tab_delta += tab_shift ? -1 : 1;
            } else if (reserve_text_ops(input_ui.frame_text_ops, input_ui.frame_text_op_capacity,
                                        input_ui.frame_text_op_count)) {
                ctx->active_ui->frame_text_ops[ctx->active_ui->frame_text_op_count++] = PendingTextOp{
                    .kind = TextEditOpKind::KeyPress,
                    .mod = etch_mod_to_sdl(ctx->active_ui->frame_key_mods),
                    .key = static_cast<SDL_Keycode>(desc.key_pressed_code),
                };
            }
        }
    }

    ctx->active_ui->prev_focus_count = ctx->active_ui->focus_count;
    if (ctx->active_ui->prev_focus_count > 0u) {
        std::memcpy(ctx->active_ui->prev_focus_order, ctx->active_ui->focus_order, size_t(ctx->active_ui->prev_focus_count) * sizeof(uint32_t));
    }
    ctx->active_ui->focus_count = 0u;

    if (ctx->active_ui->modal_scope) {
        uint32_t count = 0;
        for (uint32_t i = 0; i < ctx->active_ui->prev_focus_count; ++i) {
            const WidgetState* ws = state_map_find(&ctx->active_ui->states, ctx->active_ui->prev_focus_order[i]);
            if (ws && ws->focus_scope == ctx->active_ui->modal_scope)
                ctx->active_ui->prev_focus_order[count++] = ws->key;
        }
        ctx->active_ui->prev_focus_count = count;
        if (!count) ctx->active_ui->pending_tab_delta = 0;
    }
    if (ctx->active_ui->pending_tab_delta != 0 && ctx->active_ui->prev_focus_count > 0u) {
        int32_t cur_idx = -1;
        for (uint32_t i = 0u; i < ctx->active_ui->prev_focus_count; ++i) {
            if (ctx->active_ui->prev_focus_order[i] == ctx->active_ui->focus_id) {
                cur_idx = static_cast<int32_t>(i);
                break;
            }
        }
        const int32_t n = static_cast<int32_t>(ctx->active_ui->prev_focus_count);
        int32_t next_idx = (cur_idx < 0)
            ? ((ctx->active_ui->pending_tab_delta > 0) ? 0 : (n - 1))
            : ((cur_idx + ctx->active_ui->pending_tab_delta) % n);
        if (next_idx < 0) {
            next_idx += n;
        }
        const uint32_t next_focus = ctx->active_ui->prev_focus_order[next_idx];
        if (next_focus != ctx->active_ui->focus_id) {
            clear_ime_composition(ctx);
            reveal_tab_focus(input_ui, next_focus);
        }
        ctx->active_ui->focus_id = next_focus;
        ctx->active_ui->pending_tab_delta = 0;
        ctx->active_ui->keyboard_focus_active = true;
        ctx->active_ui->caret_blink_on = true;
        ctx->active_ui->caret_blink_cycles = 0u;
        ctx->active_ui->caret_blink_tick = SDL_GetTicks();
        request_redraw(ctx);
    }

    ctx->frame_arena.reset();
    ctx->active_ui->frame_drop_count = 0;
    ctx->active_ui->frame_text_drop_count = 0;
    if (!ctx->active_ui->os_dragging &&
        (ctx->active_ui->pending_drop_count > 0 || ctx->active_ui->pending_text_drop_count > 0)) {
        ctx->active_ui->frame_drop_count = ctx->active_ui->pending_drop_count;
        ctx->active_ui->frame_drops=ctx->frame_arena.alloc<Str>(ctx->active_ui->pending_drop_count);
        ctx->active_ui->frame_text_drops=ctx->frame_arena.alloc<Str>(ctx->active_ui->pending_text_drop_count);
        ctx->active_ui->frame_drop_buf=ctx->frame_arena.alloc<char>(ctx->active_ui->pending_drop_bytes);
        if(!ctx->active_ui->frame_drop_buf || (ctx->active_ui->pending_drop_count && !ctx->active_ui->frame_drops) ||
            (ctx->active_ui->pending_text_drop_count && !ctx->active_ui->frame_text_drops)) {
            ctx->active_ui->frame_drop_count=0;
            ctx->active_ui->pending_drop_count=ctx->active_ui->pending_text_drop_count=0;
            ctx->active_ui->pending_drop_bytes=0;
        }
        if (ctx->active_ui->pending_drop_bytes > 0u) {
            std::memcpy(ctx->active_ui->frame_drop_buf, ctx->active_ui->pending_drop_buf, ctx->active_ui->pending_drop_bytes);
            for (uint32_t i = 0u; i < ctx->active_ui->frame_drop_count; ++i) {
                ctx->active_ui->frame_drops[i] = Str{
                    ctx->active_ui->frame_drop_buf + ctx->active_ui->pending_drop_records[i].offset,
                    ctx->active_ui->pending_drop_records[i].length,
                };
            }
        }
        ctx->active_ui->frame_text_drop_count = ctx->active_ui->pending_text_drop_count;
        for (uint32_t i = 0; i < ctx->active_ui->frame_text_drop_count; ++i)
            ctx->active_ui->frame_text_drops[i] = Str{ctx->active_ui->frame_drop_buf + ctx->active_ui->pending_text_drop_records[i].offset, ctx->active_ui->pending_text_drop_records[i].length};
        ctx->active_ui->pending_text_drop_count = 0;
        ctx->active_ui->pending_drop_count = 0u;
        ctx->active_ui->pending_drop_bytes = 0u;
    }

    a11y_begin(ctx);
    ctx->active_ui->active_vlists = nullptr;
    ctx->active_ui->active_vlist_count = 0;
    ctx->active_ui->sel_group_depth = 0u;
    ctx->active_ui->sel_group_overflow = 0u;
    ctx->active_ui->sel_group_members.clear();
    ctx->active_ui->frame_selectables.clear();
    ++ctx->arena_epoch;
    shape_cache_begin_frame(ctx);
    ctx->input_lines.begin_frame();
    ctx->clip_shape_count = 1u;
    ctx->grad_stop_count = 1u;
    ctx->render_clip_index = 0u;
    ctx->render_clip_shape = 0u;
    ctx->dyn_slug_curve_count = 0;
    ctx->dyn_slug_band_count = 0;
    ctx->prim_count = 0u;
    ctx->batch_count = 0u;
    ctx->blur_split_count = 0u;
    ctx->blur_splits_need_load_preserve = false;
    ctx->filter_prim_count = 0u;
    ctx->filter_batch_count = 0u;
    ctx->filter_group_count = 0u;
    ctx->atlas.current_frame = ctx->active_ui->frame_index;
    trim_hinted_atlas_at_frame_boundary(ctx);
    maybe_gc_slug_cache(ctx);
    ctx->active_filter_group = nullptr;
    ctx->blur_dirty_valid = false;
    ctx->blur_dirty_grid[0] = ctx->blur_dirty_grid[1] = ctx->blur_dirty_grid[2] = ctx->blur_dirty_grid[3] = 0ULL;
    ctx->gpu_batch_count = 0u;
    ctx->gpu_blur_split_count = 0u;
    ctx->gpu_use_early_z = false;
    ctx->active_ui->split_depth = 0u;
    ctx->active_ui->canvas_depth = 0u;
    ctx->active_ui->last_canvas_clip_px = {};
    ctx->active_ui->last_canvas_clip_radius_px = 0.0f;
    ctx->active_ui->pending_chrome_drag_rects.clear();
    ctx->active_ui->pending_chrome_drag_ids.clear();
    ctx->active_ui->pending_chrome_client_rects.clear();
    if (ctx->active_ui->tooltip_frame_winner == 0u) {
        ctx->active_ui->tooltip_target = 0u;
        ctx->active_ui->tooltip_wake_tick = 0u;
    }
    ctx->active_ui->tooltip_prev_winner = ctx->active_ui->tooltip_frame_winner;
    ctx->active_ui->tooltip_frame_winner = 0u;
    ctx->active_ui->tooltip_frame_rank = 0u;
    ctx->active_ui->tab_bar_items.clear();
    ctx->active_ui->popup_menu_items.clear();
    ctx->active_ui->prev_top_modal_id = ctx->active_ui->top_modal_id;
    ctx->active_ui->top_modal_id = 0u;
    input_ui.prev_top_modal_z = input_ui.top_modal_z;
    std::swap(input_ui.prev_external_overlays, input_ui.external_overlays);
    input_ui.external_overlays.clear();
    ctx->active_ui->id_stack_depth = 0u;
    ctx->active_ui->id_stack_overflow = 0u;
    ctx->active_ui->sheet_depth = 0u;
    if (ctx->drag.drop_pending) {
        WindowUiState* const expiry_owner = ctx->drag.drop_owner_ui
            ? ctx->drag.drop_owner_ui
            : (ctx->drag.source_window ? window_ui(ctx, ctx->drag.source_window) : ctx->active_ui);
        if (ctx->drag.accepted_this_frame) {
            ctx->drag.clear_drop();
        } else if (!expiry_owner || ctx->active_ui == expiry_owner) {
            if (ctx->active_ui->seen_drag_drop_epoch == ctx->drag.drop_epoch) {
                ctx->drag.clear_drop();
            } else {
                ctx->active_ui->seen_drag_drop_epoch = ctx->drag.drop_epoch;
            }
        }
    } else {
        ctx->drag.accepted_this_frame = false;
    }
    if (ctx->active_ui->marquee_finished_canvas_id != 0u) {
        if (WidgetState* mws = state_map_find(&ctx->active_ui->states, ctx->active_ui->marquee_finished_canvas_id)) {
            if (mws->cold) {
                mws->cold->canvas_marquee_finished = false;
                mws->cold->canvas_marquee_world = {};
            }
        }
        ctx->active_ui->marquee_finished_canvas_id = 0u;
    }

    const float raw_dpi = (desc.dpi_scale > 0.0f) ? desc.dpi_scale : 1.0f;
    const float dpi = raw_dpi * (ctx->ui_zoom > 0.0f ? ctx->ui_zoom : 1.0f);
    ctx->active_ui->viewport_w = (desc.viewport_w > 0u) ? desc.viewport_w : 1u;
    ctx->active_ui->viewport_h = (desc.viewport_h > 0u) ? desc.viewport_h : 1u;
    ctx->active_ui->dpi_scale = dpi;
    ctx->active_ui->pixel_snap = desc.pixel_snap;
    if (std::fabs(dpi - ctx->active_ui->applied_dpi_scale) > 1e-4f) {
        ctx->active_ui->applied_dpi_scale = dpi;
        if (ctx->active_ui->frame_index > 1u && ctx->atlas.hinted_count > 0u) {
            reset_hinted_atlas_cache(&ctx->atlas);
        }
        ctx->active_ui->applied_ime_rect = {-1, -1, 0, 0};
        ctx->active_ui->applied_ime_cursor = -1;
        if (ctx->active_ui->redraw_budget < 1u) {
            ctx->active_ui->redraw_budget = 1u;
        }
    }

    const float logical_w = static_cast<float>(ctx->active_ui->viewport_w) / dpi;
    const float logical_h = static_cast<float>(ctx->active_ui->viewport_h) / dpi;
    layout_engine_set_viewport(ctx->active_ui->layout, logical_w, logical_h);

    ctx->active_ui->had_pointer = ctx->active_ui->has_pointer;
    ctx->active_ui->prev_pointer_pos = ctx->active_ui->pointer_pos;
    if (input_ui.clear_touch_pointer_next_frame && !input_ui.touch_release_pending) {
        input_ui.clear_touch_pointer_next_frame = false;
        input_ui.has_event_pointer = false;
        input_ui.event_pointer_pos = {-1.0f, -1.0f};
    }
    Vec2 pointer_pos = desc.pointer_pos;
    if ((!std::isfinite(pointer_pos.x) || !std::isfinite(pointer_pos.y)) && ctx->active_ui->has_event_pointer) {
        pointer_pos = ctx->active_ui->event_pointer_pos;
    }
    ctx->active_ui->has_pointer = std::isfinite(pointer_pos.x) && std::isfinite(pointer_pos.y);
    if (!input_ui.has_pointer && input_ui.pointer_state.kind == PointerKind::Touch) pointer_pos = {-1.0f, -1.0f};
    ctx->active_ui->pointer_pos = pointer_pos;
    if (ctx->active_ui->had_pointer && ctx->active_ui->has_pointer)
    {
        ctx->active_ui->pointer_delta = Vec2{ pointer_pos.x - ctx->active_ui->prev_pointer_pos.x, pointer_pos.y - ctx->active_ui->prev_pointer_pos.y };
    } else {
        ctx->active_ui->pointer_delta = Vec2{ 0.0f, 0.0f };
    }

    const bool had_left_press = ctx->active_ui->event_left_pressed_edge;
    const bool had_left_release = ctx->active_ui->event_left_released_edge;
    ctx->active_ui->event_left_pressed_edge = false;
    ctx->active_ui->event_left_released_edge = false;
    const bool pointer_down = desc.pointer_down || ctx->active_ui->event_pointer_down;
    bool pressed_this_frame = (pointer_down && !ctx->active_ui->prev_pointer_down) || (!ctx->active_ui->prev_pointer_down && had_left_press);
    const bool released_this_frame = (!pointer_down && ctx->active_ui->prev_pointer_down) || (had_left_press && had_left_release && !pointer_down);
    ctx->active_ui->prev_pointer_down = pointer_down;
    ctx->active_ui->left_pressed_this_frame = pressed_this_frame;
    ctx->active_ui->left_released_this_frame = released_this_frame;
    if (std::isfinite(desc.pointer_pos.x) && std::isfinite(desc.pointer_pos.y)) {
        if (pressed_this_frame) {
            pointer_vel_reset(ctx->active_ui, pointer_pos, ctx->active_ui->pointer_clock_sec, false);
        } else {
            pointer_vel_push(ctx->active_ui, pointer_pos, ctx->active_ui->pointer_clock_sec, false);
        }
    } else if (ctx->active_ui->has_pointer && ctx->active_ui->pointer_clock_is_sdl) {
        const double now_sdl = sdl_event_time_sec(0u);
        if (now_sdl > ctx->active_ui->pointer_now_sec) {
            ctx->active_ui->pointer_now_sec = now_sdl;
        }
    }
    if (pressed_this_frame) ctx->active_ui->keyboard_focus_active = false;
    if (pressed_this_frame) {
        if (desc.pointer_clicks > 0u) {
            ctx->active_ui->last_mouse_clicks = desc.pointer_clicks;
        } else if (!ctx->active_ui->event_pointer_down && !had_left_press) {
            ctx->active_ui->last_mouse_clicks = 1u;
        }
    }

    ctx->active_ui->left_press_pos = ctx->active_ui->has_event_left_press_pos
        ? ctx->active_ui->event_left_press_pos : pointer_pos;
    ctx->active_ui->has_left_press_pos = pressed_this_frame &&
        (ctx->active_ui->has_event_left_press_pos || ctx->active_ui->has_pointer);
    ctx->active_ui->has_event_left_press_pos = false;
    ctx->active_ui->left_release_pos = ctx->active_ui->has_event_left_release_pos
        ? ctx->active_ui->event_left_release_pos : pointer_pos;
    ctx->active_ui->has_left_release_pos = (released_this_frame || had_left_release) &&
        (ctx->active_ui->has_event_left_release_pos || ctx->active_ui->has_pointer);
    ctx->active_ui->has_event_left_release_pos = false;

    const bool had_middle_press = ctx->active_ui->event_middle_pressed_edge;
    const bool had_middle_release = ctx->active_ui->event_middle_released_edge;
    ctx->active_ui->event_middle_pressed_edge = false;
    ctx->active_ui->event_middle_released_edge = false;
    const bool middle_down = ctx->active_ui->event_middle_down;
    const bool middle_pressed_this_frame = (middle_down && !ctx->active_ui->prev_pan_button_down) || (!ctx->active_ui->prev_pan_button_down && had_middle_press);
    const bool middle_released_this_frame = (!middle_down && ctx->active_ui->prev_pan_button_down) || (had_middle_press && had_middle_release && !middle_down);
    ctx->active_ui->prev_pan_button_down = middle_down;
    ctx->active_ui->middle_pressed_this_frame = middle_pressed_this_frame;
    ctx->active_ui->middle_released_this_frame = middle_released_this_frame;
    ctx->active_ui->middle_press_pos = ctx->active_ui->has_event_middle_press_pos
        ? ctx->active_ui->event_middle_press_pos : pointer_pos;
    ctx->active_ui->has_middle_press_pos = middle_pressed_this_frame &&
        (ctx->active_ui->has_event_middle_press_pos || ctx->active_ui->has_pointer);
    ctx->active_ui->has_event_middle_press_pos = false;
    if (middle_pressed_this_frame) ctx->active_ui->middle_active_id = 0u;
    ctx->active_ui->command_scopes.clear();
    ctx->active_ui->command_scope_overflow = 0u;

    const bool had_right_press = ctx->active_ui->event_right_pressed_edge;
    const bool had_right_release = ctx->active_ui->event_right_released_edge;
    ctx->active_ui->event_right_pressed_edge = false;
    ctx->active_ui->event_right_released_edge = false;
    const bool right_down = desc.right_pointer_down || ctx->active_ui->event_right_down;
    const bool right_pressed_this_frame = (right_down && !ctx->active_ui->prev_right_down) || (!ctx->active_ui->prev_right_down && had_right_press);
    const bool right_released_this_frame = (!right_down && ctx->active_ui->prev_right_down) || (had_right_press && had_right_release && !right_down);
    ctx->active_ui->prev_right_down = right_down;
    ctx->active_ui->right_pressed_this_frame = right_pressed_this_frame;
    ctx->active_ui->right_released_this_frame = right_released_this_frame;
    ctx->active_ui->right_press_pos = ctx->active_ui->has_event_right_press_pos
        ? ctx->active_ui->event_right_press_pos : pointer_pos;
    ctx->active_ui->has_right_press_pos = right_pressed_this_frame &&
        (ctx->active_ui->has_event_right_press_pos || ctx->active_ui->has_pointer);
    ctx->active_ui->has_event_right_press_pos = false;
    ctx->active_ui->right_release_pos = ctx->active_ui->has_event_right_release_pos
        ? ctx->active_ui->event_right_release_pos : pointer_pos;
    ctx->active_ui->has_right_release_pos = (right_released_this_frame || had_right_release) &&
        (ctx->active_ui->has_event_right_release_pos || ctx->active_ui->has_pointer);
    ctx->active_ui->has_event_right_release_pos = false;
    if (right_pressed_this_frame || middle_pressed_this_frame) ctx->active_ui->keyboard_focus_active = false;
    ctx->active_ui->right_clicked_any_this_frame = false;

    const Vec2 scroll = (desc.scroll_delta.x != 0.0f || desc.scroll_delta.y != 0.0f)
        ? desc.scroll_delta
        : ctx->active_ui->event_scroll_delta;
    ctx->active_ui->frame_scroll_delta = scroll;
    ctx->active_ui->event_scroll_delta = {};

    input_ui.blocked_press_focus = 0;
    if (input_ui.modal_count && (pressed_this_frame || had_left_press || right_pressed_this_frame || middle_pressed_this_frame ||
                                 input_ui.frame_back_pressed || key_pressed(SDLK_ESCAPE))) {
        input_ui.modal_scopes[input_ui.modal_count - 1].pending_dismiss_focus = 0;
    }
    clear_widget_input_edges(input_ui);
    if (update_touch_scroll(ctx, pressed_this_frame)) pressed_this_frame = false;
    if (input_ui.event_pointer_down && input_ui.pointer_state.kind == PointerKind::Touch &&
        !input_ui.touch_passed_slop && !input_ui.touch_long_press_fired && !input_ui.touch_used_multiple_fingers) {
        const uint64_t now = SDL_GetTicks();
        if (!pressed_this_frame) input_ui.touch_hold_sec += input_ui.sim_dt;
        const float wall = static_cast<float>(now - input_ui.touch_hold_tick) * 0.001f;
        if (input_ui.touch_hold_id && std::fmax(input_ui.touch_hold_sec, wall) + 1e-6f >= kTouchLongPressSeconds) {
            input_ui.long_press_triggered_id = input_ui.active_id ? input_ui.active_id : input_ui.touch_hold_id;
            input_ui.touch_long_press_fired = true;
            if (input_ui.long_press_triggered_id) trigger_haptic(HapticStyle::Medium);
            cancel_touch_press(ctx, input_ui);
            pressed_this_frame = false;
        }
    }
    const float pinch = input_ui.pointer_state.pinch_delta;
    if (pinch != 0.0f) {
        uint32_t top = 0u, span = 0u;
        hitbox_run_hit_test(input_ui.hitboxes.data, input_ui.hitboxes.count, input_ui.touch_pinch_center, true,
            &input_ui.pointer_over_ids, &top, &span);
        if (WidgetState* canvas = resolve_canvas_owner(ctx,
                {input_ui.pointer_over_ids.data, input_ui.pointer_over_ids.count})) {
            zoom_canvas_at(ctx, *canvas, input_ui.touch_pinch_center, std::fmax(0.01f, 1.0f + pinch));
        }
    }
    avoid_soft_keyboard(ctx, logical_h);
    if (input_ui.touch_release_pending && input_ui.clear_touch_pointer_next_frame) request_redraw(ctx);
    input_ui.touch_release_pending = false;
    input_ui.touch_release_canceled = false;

    // Run inverse-transformed true occlusion hit testing against the previous frame's hitbox tree
    // BEFORE layout_begin() resets the current-frame tree.
    hitbox_run_hit_test(
        ctx->active_ui->hitboxes.data,
        ctx->active_ui->hitboxes.count,
        pointer_pos,
        ctx->active_ui->has_pointer,
        &ctx->active_ui->pointer_over_ids,
        &ctx->active_ui->topmost_hovered_id,
        &ctx->active_ui->hovered_span_id);

    const std::span<const uint32_t> over{
        ctx->active_ui->pointer_over_ids.data,
        ctx->active_ui->pointer_over_ids.count,
    };
    const uint32_t hovered_span_id = (ctx->active_ui->has_pointer && pointer_pos.x >= 0.0f && pointer_pos.y >= 0.0f)
        ? ctx->active_ui->hovered_span_id : 0u;
    auto ensure_span_widget = [&](uint32_t span_id) noexcept -> WidgetState* {
        if (span_id == 0u) return nullptr;
        WidgetState* sws = state_map_find(&ctx->active_ui->states, span_id);
        if (!sws && ctx->active_ui->has_lazy_selectable) {
            sws = state_map_get_or_insert(*ctx->active_ui, span_id);
            if (sws) {
                sws->is_user_element = true;
                sws->is_text_span = true;
                sws->is_selectable_text = true;
                sws->is_focusable = true;
            }
        }
        return sws;
    };
    auto hit_test_point = [&](Vec2 pt, uint32_t* out_span_id) noexcept -> std::span<const uint32_t> {
        if (ctx->active_ui->has_pointer && pt.x == pointer_pos.x && pt.y == pointer_pos.y) {
            *out_span_id = hovered_span_id;
            return over;
        }
        *out_span_id = 0u;
        const HitboxEntry* hbs = ctx->active_ui->hitboxes.data;
        const uint32_t hb_count = ctx->active_ui->hitboxes.count;
        if (!hbs || hb_count == 0u) return {};
        uint32_t span_hit = 0u;
        const uint32_t depth = hitbox_count_chain_at_point(hbs, hb_count, pt, &span_hit);
        if (pt.x >= 0.0f && pt.y >= 0.0f) {
            *out_span_id = span_hit;
        }
        if (depth == 0u) return {};
        uint32_t* ids = ctx->frame_arena.alloc_uninit<uint32_t>(depth);
        if (!ids) return {};
        const uint32_t written = hitbox_fill_chain_at_point(hbs, hb_count, pt, ids, depth, &span_hit);
        return { ids, written };
    };
    if (hovered_span_id != 0u) {
        if (WidgetState* sws = ensure_span_widget(hovered_span_id)) {
            sws->span_hovered = true;
            track_widget_input_edges(*ctx->active_ui, *sws);
        }
    }
    bool pan_started_this_frame = false;

    if (middle_pressed_this_frame && middle_down) {
        const Vec2 mid_pt = ctx->active_ui->has_middle_press_pos ? ctx->active_ui->middle_press_pos : pointer_pos;
        const size_t mid_mark = ctx->frame_arena.mark();
        uint32_t mid_span = 0u;
        const std::span<const uint32_t> mid_over = hit_test_point(mid_pt, &mid_span);
        if (WidgetState* cws = resolve_canvas_owner(ctx, mid_over)) {
            ctx->active_ui->pan_canvas_id = cws->key;
            pan_started_this_frame = true;
            request_redraw(ctx);
        }
        ctx->frame_arena.rewind(mid_mark);
    }

    if (right_pressed_this_frame) {
        const Vec2 right_pt = ctx->active_ui->has_right_press_pos
            ? ctx->active_ui->right_press_pos : pointer_pos;
        ctx->active_ui->right_press_origin = right_pt;
        ctx->active_ui->right_drag_exceeded = false;
        ctx->active_ui->right_active_id = 0u;
        const size_t rpress_mark = ctx->frame_arena.mark();
        uint32_t right_span_id = 0u;
        const std::span<const uint32_t> right_over = hit_test_point(right_pt, &right_span_id);
        if (right_span_id != 0u) {
            (void)ensure_span_widget(right_span_id);
        }
        if (WidgetState* rws = find_topmost_user_element(ctx, right_over, right_span_id)) {
            ctx->active_ui->right_active_id = rws->key;
        }
        ctx->frame_arena.rewind(rpress_mark);
    }
    if (right_down && !ctx->active_ui->right_drag_exceeded &&
        ctx->active_ui->has_pointer)
    {
        const float dx = pointer_pos.x - ctx->active_ui->right_press_origin.x;
        const float dy = pointer_pos.y - ctx->active_ui->right_press_origin.y;
        if (dx * dx + dy * dy > 16.0f) {
            ctx->active_ui->right_drag_exceeded = true;
            if (ctx->active_ui->pan_canvas_id == 0u) {
                if (WidgetState* cws = resolve_canvas_owner(ctx, over)) {
                    ctx->active_ui->pan_canvas_id = cws->key;
                    pan_started_this_frame = true;
                    request_redraw(ctx);
                }
            }
        }
    } else if (right_released_this_frame) {
        const bool use_rrel = ctx->active_ui->has_right_release_pos;
        const Vec2 rrel_pt = use_rrel ? ctx->active_ui->right_release_pos : pointer_pos;
        bool drag_exceeded = ctx->active_ui->right_drag_exceeded;
        if (!drag_exceeded && (use_rrel || ctx->active_ui->has_pointer)) {
            const float dx = rrel_pt.x - ctx->active_ui->right_press_origin.x;
            const float dy = rrel_pt.y - ctx->active_ui->right_press_origin.y;
            drag_exceeded = (dx * dx + dy * dy > 16.0f);
        }
        if (!drag_exceeded) {
            ctx->active_ui->right_clicked_any_this_frame = true;
            if (ctx->active_ui->right_active_id != 0u) {
                if (WidgetState* ws = state_map_find(&ctx->active_ui->states, ctx->active_ui->right_active_id)) {
                    const bool moved_after_release = use_rrel &&
                        (!ctx->active_ui->has_pointer || rrel_pt.x != pointer_pos.x || rrel_pt.y != pointer_pos.y);
                    const bool over_right = moved_after_release
                        ? (ws->is_text_span
                            ? (hitbox_winning_span_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, rrel_pt) == ws->key)
                            : hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, ws->key, rrel_pt))
                        : (ws->is_text_span
                            ? ws->span_hovered
                            : pointer_over_id(ctx->active_ui, ctx->active_ui->right_active_id));
                    if (ws->is_user_element && over_right) {
                        ws->right_clicked_this_frame = true;
                        track_widget_input_edges(*ctx->active_ui, *ws);
                    }
                }
            }
        }
        ctx->active_ui->right_active_id = 0u;
        ctx->active_ui->right_drag_exceeded = false;
    }

    if (pressed_this_frame) {
        const Vec2 left_pt = ctx->active_ui->has_left_press_pos
            ? ctx->active_ui->left_press_pos : pointer_pos;
        ctx->active_ui->left_press_origin = left_pt;
        ctx->active_ui->left_max_drag_dist_sq = 0.0f;
        clear_pressed_widget(*ctx->active_ui);
        const size_t press_mark = ctx->frame_arena.mark();
        uint32_t press_span_id = 0u;
        const std::span<const uint32_t> press_over = hit_test_point(left_pt, &press_span_id);
        WidgetState* space_pan_canvas = (ctx->active_ui->space_down && ctx->active_ui->focus_id == 0u) ? resolve_canvas_owner(ctx, press_over) : nullptr;
        if (space_pan_canvas) {
            ctx->active_ui->pan_canvas_id = space_pan_canvas->key;
            pan_started_this_frame = true;
            request_redraw(ctx);
        } else {
            bool handled_scrollbar = false;
            for (int32_t i = static_cast<int32_t>(press_over.size()) - 1; i >= 0; --i) {
                WidgetState* ws = state_map_find(&ctx->active_ui->states, press_over[static_cast<size_t>(i)]);
                if (!ws || !ws->is_user_element) continue;
                for(uint32_t axis=0;axis<2;++axis) {
                    const bool horizontal=axis==1;
                    const ScrollbarGeom sb = horizontal
                        ? compute_hscrollbar_geom(ws)
                        : compute_vscrollbar_geom(ws, ctx->effective_layout_direction == LayoutDirection::Rtl);
                    if(!sb.visible || !sb.hit_track.contains(left_pt)) continue;
                    ctx->active_ui->active_id=id_index(ws->key,horizontal ? kScrollbarXTag : kScrollbarYTag);
                    ws->scroll_vel={};if (ws->cold) ws->cold->vscroll_vel_y=0;
                    const float pointer=horizontal ? left_pt.x : left_pt.y;
                    const float start=horizontal ? sb.thumb.x : sb.thumb.y,length=horizontal ? sb.thumb.w : sb.thumb.h;
                    ctx->active_ui->scrollbar_drag_grab_offset=clamp_range(pointer-start,0,length);
                    if(pointer<start || pointer>start+length) {
                        ctx->active_ui->scrollbar_drag_grab_offset=length*.5f;
                        apply_scrollbar_drag(ws,pointer,length*.5f,horizontal);
                    }
                    request_redraw(ctx);handled_scrollbar=true;break;
                }
                if(handled_scrollbar) break;
            }
            if (!handled_scrollbar) {
                uint32_t top_hit = 0u;
                uint32_t top_focus = 0u;
                if (press_span_id != 0u) {
                    if (WidgetState* sws = ensure_span_widget(press_span_id)) {
                        if (sws->is_user_element) {
                            top_hit = press_span_id;
                            if (sws->is_focusable) top_focus = press_span_id;
                            sws->pressed_down = true;
                            sws->pressed_this_frame = true;
                            ctx->active_ui->pressed_state_id = sws->key;
                            track_widget_input_edges(*ctx->active_ui, *sws);
                            if (ctx->active_ui->last_mouse_clicks >= 2u) {
                                sws->double_clicked_this_frame = true;
                            }
                        }
                    }
                }
                for (int32_t i = static_cast<int32_t>(press_over.size()) - 1; i >= 0; --i) {
                    const uint32_t oid = press_over[static_cast<size_t>(i)];
                    WidgetState* ws = state_map_find(&ctx->active_ui->states, oid);
                    if (ws && ws->is_user_element) {
                        if (top_hit == 0u) {
                            top_hit = oid;
                            ws->pressed_down = true;
                            ws->pressed_this_frame = true;
                            ctx->active_ui->pressed_state_id = ws->key;
                            track_widget_input_edges(*ctx->active_ui, *ws);
                            if (ctx->active_ui->last_mouse_clicks >= 2u) {
                                ws->double_clicked_this_frame = true;
                            }
                            if (ws->is_canvas && ws->cold && ws->cold->canvas_interactive) {
                                WidgetCold* cc = ws->cold;
                                if (cc->canvas_marquee_enabled) {
                                    if (ctx->active_ui->marquee_canvas_id == 0u) {
                                        ctx->active_ui->marquee_canvas_id = oid;
                                        const Vec2 start_w = canvas_screen_to_world(ws, left_pt);
                                        cc->canvas_marquee_start_world = start_w;
                                        cc->canvas_marquee_world = Rect{ start_w.x, start_w.y, 0.0f, 0.0f };
                                        cc->canvas_marquee_active = true;
                                        cc->canvas_marquee_finished = false;
                                        request_redraw(ctx);
                                    }
                                } else if (ctx->active_ui->pan_canvas_id == 0u) {
                                    ctx->active_ui->pan_canvas_id = oid;
                                    pan_started_this_frame = true;
                                }
                            }
                        }
                        if (top_focus == 0u && ws->is_focusable) {
                            top_focus = oid;
                        }
                    }
                }
                if (const uint32_t owner = touch_overlay_focus_owner(input_ui, top_hit)) top_focus = owner;
                const WidgetState* target_focus = state_map_find(&ctx->active_ui->states, top_focus);
                const bool accept_focus = !ctx->active_ui->modal_scope ||
                    (target_focus && target_focus->focus_scope == ctx->active_ui->modal_scope);
                if (accept_focus && top_focus != ctx->active_ui->focus_id) {
                    clear_ime_composition(ctx);
                }
                ctx->active_ui->active_id = top_hit;
                if (accept_focus) {
                    ctx->active_ui->focus_id = top_focus;
                } else {
                    input_ui.blocked_press_focus = top_focus;
                }
            }
        }
        ctx->frame_arena.rewind(press_mark);
    }

    ctx->active_ui->left_max_drag_dist_sq = std::max(ctx->active_ui->left_max_drag_dist_sq,
                                                    ctx->active_ui->event_left_max_drag_dist_sq);
    ctx->active_ui->event_left_max_drag_dist_sq = 0.0f;
    if (pointer_down && ctx->active_ui->active_id != 0u) {
        if (ctx->active_ui->has_pointer) {
            const float dx = pointer_pos.x - ctx->active_ui->left_press_origin.x;
            const float dy = pointer_pos.y - ctx->active_ui->left_press_origin.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 > ctx->active_ui->left_max_drag_dist_sq) {
                ctx->active_ui->left_max_drag_dist_sq = d2;
            }
        }
        if (ctx->active_ui->marquee_canvas_id != 0u && ctx->active_ui->has_pointer) {
            if (WidgetState* mws = state_map_find(&ctx->active_ui->states, ctx->active_ui->marquee_canvas_id); mws && mws->cold) {
                WidgetCold* mc = mws->cold;
                const Vec2 p0 = mc->canvas_marquee_start_world;
                const Vec2 p1 = canvas_screen_to_world(mws, pointer_pos);
                const float x0 = (p0.x < p1.x) ? p0.x : p1.x;
                const float y0 = (p0.y < p1.y) ? p0.y : p1.y;
                const float x1 = (p0.x > p1.x) ? p0.x : p1.x;
                const float y1 = (p0.y > p1.y) ? p0.y : p1.y;
                mc->canvas_marquee_world = Rect{ x0, y0, x1 - x0, y1 - y0 };
                ctx->active_ui->desired_cursor = Cursor::Crosshair;
                request_redraw(ctx);
            } else {
                ctx->active_ui->marquee_canvas_id = 0u;
            }
        }
        if (!ctx->headless && ctx->active_window && !ctx->active_ui->mouse_captured) {
            if ((!ctx->mouse_capture_window || ctx->mouse_capture_window == ctx->active_window) && SDL_CaptureMouse(true)) {
                ctx->mouse_capture_window = ctx->active_window;
                ctx->active_ui->mouse_captured = true;
            }
        }
        if (WidgetState* sb_ws = find_scrollbar_owner(ctx, ctx->active_ui->active_id)) {
            const bool horizontal=ctx->active_ui->active_id==id_index(sb_ws->key,kScrollbarXTag);
            apply_scrollbar_drag(sb_ws,horizontal ? pointer_pos.x : pointer_pos.y,ctx->active_ui->scrollbar_drag_grab_offset,horizontal);
            ctx->active_ui->desired_cursor = Cursor::Hand;
        }
    } else if (released_this_frame) {
        if (ctx->active_ui->has_left_release_pos) {
            const float dx = ctx->active_ui->left_release_pos.x - ctx->active_ui->left_press_origin.x;
            const float dy = ctx->active_ui->left_release_pos.y - ctx->active_ui->left_press_origin.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 > ctx->active_ui->left_max_drag_dist_sq) {
                ctx->active_ui->left_max_drag_dist_sq = d2;
            }
        }
        if (ctx->active_ui->mouse_captured && ctx->active_ui->pan_canvas_id == 0u) {
            if (ctx->mouse_capture_window == ctx->active_window) { SDL_CaptureMouse(false); ctx->mouse_capture_window = nullptr; }
            ctx->active_ui->mouse_captured = false;
        }
        if (ctx->active_ui->marquee_canvas_id != 0u) {
            if (WidgetState* mws = state_map_find(&ctx->active_ui->states, ctx->active_ui->marquee_canvas_id); mws && mws->cold) {
                WidgetCold* mc = mws->cold;
                if (ctx->active_ui->has_left_release_pos) {
                    const Vec2 p0 = mc->canvas_marquee_start_world;
                    const Vec2 p1 = canvas_screen_to_world(mws, ctx->active_ui->left_release_pos);
                    const float x0 = (p0.x < p1.x) ? p0.x : p1.x;
                    const float y0 = (p0.y < p1.y) ? p0.y : p1.y;
                    const float x1 = (p0.x > p1.x) ? p0.x : p1.x;
                    const float y1 = (p0.y > p1.y) ? p0.y : p1.y;
                    mc->canvas_marquee_world = Rect{ x0, y0, x1 - x0, y1 - y0 };
                }
                mc->canvas_marquee_active = false;
                if (mc->canvas_marquee_world.w >= 3.0f ||
                    mc->canvas_marquee_world.h >= 3.0f ||
                    ctx->active_ui->left_max_drag_dist_sq >= 9.0f)
                {
                    mc->canvas_marquee_finished = true;
                    ctx->active_ui->marquee_finished_canvas_id = ctx->active_ui->marquee_canvas_id;
                }
            }
            ctx->active_ui->marquee_canvas_id = 0u;
        }
        if (ctx->drag.active) {
            ctx->drag.active = false;
            ctx->drag.drop_pending = true;
            ctx->drag.accepted_this_frame = false;
            if (!ctx->drag.drop_owner_resolved) {
                ctx->drag.drop_owner_ui = ctx->drag.hover_ui ? ctx->drag.hover_ui : ctx->active_ui;
                ctx->drag.drop_owner_resolved = true;
                ctx->drag.drop_outside_windows = false;
            }
            if (!ctx->drag.has_drop_logical_pos && !ctx->drag.drop_outside_windows) {
                const WindowUiState* owner = ctx->drag.drop_owner_ui ? ctx->drag.drop_owner_ui : ctx->active_ui;
                if (owner == ctx->active_ui) {
                    if (ctx->active_ui->has_left_release_pos) {
                        ctx->drag.drop_logical_pos = ctx->active_ui->left_release_pos;
                        ctx->drag.has_drop_logical_pos = true;
                    } else if (ctx->active_ui->has_pointer) {
                        ctx->drag.drop_logical_pos = pointer_pos;
                        ctx->drag.has_drop_logical_pos = true;
                    }
                } else if (owner) {
                    if (owner->has_event_left_release_pos) {
                        ctx->drag.drop_logical_pos = owner->event_left_release_pos;
                        ctx->drag.has_drop_logical_pos = true;
                    } else if (owner->has_event_pointer) {
                        ctx->drag.drop_logical_pos = owner->event_pointer_pos;
                        ctx->drag.has_drop_logical_pos = true;
                    } else if (owner->has_pointer) {
                        ctx->drag.drop_logical_pos = owner->pointer_pos;
                        ctx->drag.has_drop_logical_pos = true;
                    }
                }
            }
            ++ctx->drag.drop_epoch;
            if (ctx->drag.drop_owner_ui == ctx->active_ui ||
                (ctx->drag.drop_owner_ui == nullptr &&
                 (!ctx->drag.source_window || ctx->drag.source_window == ctx->active_window)))
            {
                ctx->active_ui->seen_drag_drop_epoch = ctx->drag.drop_epoch;
            }
            for (uint32_t wi = 0u; wi < ctx->claimed_window_cap; ++wi) {
                if (ClaimedWindowSlot* wslot = ctx->claimed_windows[wi]) {
                    if (wslot->ui.redraw_budget < 2u) wslot->ui.redraw_budget = 2u;
                }
            }
        }
        if (ctx->active_ui->active_id != 0u) {
            const bool suppress_click =
                (ctx->drag.drop_pending && ctx->active_ui->active_id == ctx->drag.source_id &&
                 ctx->drag.source_window == ctx->active_window) ||
                (ctx->active_ui->marquee_finished_canvas_id != 0u && ctx->active_ui->active_id == ctx->active_ui->marquee_finished_canvas_id);
            if (!suppress_click) {
                if (WidgetState* ws = state_map_find(&ctx->active_ui->states, ctx->active_ui->active_id)) {
                    const bool use_lrel = ctx->active_ui->has_left_release_pos;
                    const Vec2 lrel_pt = use_lrel ? ctx->active_ui->left_release_pos : pointer_pos;
                    const bool moved_after_release = use_lrel &&
                        (!ctx->active_ui->has_pointer || lrel_pt.x != pointer_pos.x || lrel_pt.y != pointer_pos.y);
                    const bool over_active = moved_after_release
                        ? (ws->is_text_span
                            ? (hitbox_winning_span_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, lrel_pt) == ws->key)
                            : hitbox_point_reaches_id(ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count, ws->key, lrel_pt))
                        : (ws->is_text_span
                            ? ws->span_hovered
                            : pointer_over_id(ctx->active_ui, ctx->active_ui->active_id));
                    if (ws->is_user_element && over_active) {
                        ws->clicked_this_frame = true;
                        track_widget_input_edges(*ctx->active_ui, *ws);
                    }
                }
            }
        }
        clear_pressed_widget(*ctx->active_ui);
        ctx->active_ui->last_released_drag_dist_sq = ctx->active_ui->left_max_drag_dist_sq;
        ctx->active_ui->active_id = 0u;
        ctx->active_ui->left_max_drag_dist_sq = 0.0f;
    } else if (ctx->drag.active && had_left_release && !pointer_down) {
        ctx->drag.active = false;
        ctx->drag.drop_pending = true;
        ctx->drag.accepted_this_frame = false;
        if (!ctx->drag.drop_owner_resolved) {
            ctx->drag.drop_owner_ui = ctx->active_ui;
            ctx->drag.drop_owner_resolved = true;
            ctx->drag.drop_outside_windows = false;
        }
        if (!ctx->drag.has_drop_logical_pos && !ctx->drag.drop_outside_windows) {
            if (ctx->active_ui->has_left_release_pos) {
                ctx->drag.drop_logical_pos = ctx->active_ui->left_release_pos;
                ctx->drag.has_drop_logical_pos = true;
            } else if (ctx->active_ui->has_pointer) {
                ctx->drag.drop_logical_pos = pointer_pos;
                ctx->drag.has_drop_logical_pos = true;
            }
        }
        ++ctx->drag.drop_epoch;
        if (ctx->drag.drop_owner_ui == ctx->active_ui) {
            ctx->active_ui->seen_drag_drop_epoch = ctx->drag.drop_epoch;
        }
        for (uint32_t wi = 0u; wi < ctx->claimed_window_cap; ++wi) {
            if (ClaimedWindowSlot* wslot = ctx->claimed_windows[wi]) {
                if (wslot->ui.redraw_budget < 2u) wslot->ui.redraw_budget = 2u;
            }
        }
    }

    const bool pan_held = pointer_down || middle_down || (right_down && ctx->active_ui->right_drag_exceeded);
    if (ctx->active_ui->pan_canvas_id != 0u && pan_held) {
        if (!ctx->headless && ctx->active_window && !ctx->active_ui->mouse_captured) {
            if ((!ctx->mouse_capture_window || ctx->mouse_capture_window == ctx->active_window) && SDL_CaptureMouse(true)) {
                ctx->mouse_capture_window = ctx->active_window;
                ctx->active_ui->mouse_captured = true;
            }
        }
        if (WidgetState* cws = state_map_find(&ctx->active_ui->states, ctx->active_ui->pan_canvas_id); cws && cws->cold) {
            if (!pan_started_this_frame && ctx->active_ui->had_pointer && ctx->active_ui->has_pointer) {
                cws->cold->canvas_pan.x += pointer_pos.x - ctx->active_ui->prev_pointer_pos.x;
                cws->cold->canvas_pan.y += pointer_pos.y - ctx->active_ui->prev_pointer_pos.y;
            }
            ctx->active_ui->desired_cursor = Cursor::Move;
            request_redraw(ctx);
        } else {
            ctx->active_ui->pan_canvas_id = 0u;
        }
    } else if (ctx->active_ui->pan_canvas_id != 0u) {
        ctx->active_ui->pan_canvas_id = 0u;
        if (ctx->active_ui->mouse_captured && ctx->active_ui->active_id == 0u) {
            if (ctx->mouse_capture_window == ctx->active_window) { SDL_CaptureMouse(false); ctx->mouse_capture_window = nullptr; }
            ctx->active_ui->mouse_captured = false;
        }
    }

    // Apply scroll wheel impulses to scrollable/virtual containers, or zoom hovered interactive canvas.
    if (scroll.x != 0.0f || scroll.y != 0.0f) {
        WidgetState* target_scroll = nullptr;
        WidgetState* fallback_scroll = nullptr;
        WidgetState* target_canvas = nullptr;
        for (int32_t i = static_cast<int32_t>(over.size()) - 1; i >= 0; --i) {
            WidgetState* ws = state_map_find(&ctx->active_ui->states, over[static_cast<size_t>(i)]);
            if (!ws || !ws->is_user_element) {
                continue;
            }
            WidgetCold* wc = ws->cold;
            if (ws->is_multiline_input && wc && wc->edit_max_scroll_y>0) {
                wc->edit_scroll_y=clamp_range(wc->edit_scroll_y-scroll.y*48,0,wc->edit_max_scroll_y);
                wc->edit_reveal_caret=false;request_redraw(ctx);break;
            }
            if (ws->is_virtual_list) {
                if (!fallback_scroll) {
                    fallback_scroll = ws;
                }
                const bool can_vy = wc && wc->vscroll_max_y > 0.5 &&
                    ((scroll.y < 0.0f && wc->vscroll_pos_y < wc->vscroll_max_y - 0.5) ||
                     (scroll.y > 0.0f && wc->vscroll_pos_y > 0.5));
                if (can_vy) {
                    target_scroll = ws;
                    break;
                }
            } else if (ws->is_scroll_x || ws->is_scroll_y) {
                if (!fallback_scroll) {
                    fallback_scroll = ws;
                }
                const bool can_y = ws->is_scroll_y && ws->scroll_max.y > 0.5f &&
                    ((scroll.y < 0.0f && ws->scroll_pos.y < ws->scroll_max.y - 0.5f) ||
                     (scroll.y > 0.0f && ws->scroll_pos.y > 0.5f));
                const bool can_x = ws->is_scroll_x && ws->scroll_max.x > 0.5f &&
                    ((scroll.x < 0.0f && ws->scroll_pos.x < ws->scroll_max.x - 0.5f) ||
                     (scroll.x > 0.0f && ws->scroll_pos.x > 0.5f));
                if (can_y || can_x) {
                    target_scroll = ws;
                    break;
                }
            }
            if (ws->is_canvas && wc && wc->canvas_interactive) {
                target_canvas = ws;
                if (scroll.y != 0.0f) {
                    break;
                }
            } else if (!target_canvas && wc && wc->owner_canvas_id != 0u) {
                WidgetState* cws = state_map_find(&ctx->active_ui->states, wc->owner_canvas_id);
                if (cws && cws->is_canvas && cws->cold && cws->cold->canvas_interactive) {
                    target_canvas = cws;
                }
            }
        }
        const auto apply_wheel_scroll = [&](WidgetState* ws) noexcept {
            if (ws->is_virtual_list) {
                if (WidgetCold* c = ensure_widget_cold(ws)) {
                    c->vlist_pending_scroll = false;
                    if (scroll.y > 0.0f) c->vlist_stuck_bottom = false;
                    if (ctx->active_ui->sim_dt <= 0.0f) {
                        c->vscroll_pos_y = clamp_double(
                            c->vscroll_pos_y - static_cast<double>(scroll.y) * 48.0,
                            0.0,
                            c->vscroll_max_y);
                    } else {
                        c->vscroll_vel_y += static_cast<double>(-scroll.y) * 560.0;
                    }
                }
            } else if (ctx->active_ui->sim_dt <= 0.0f) {
                if (ws->is_scroll_x) {
                    ws->scroll_pos.x = clamp_range(ws->scroll_pos.x - scroll.x * 48.0f, 0.0f, ws->scroll_max.x);
                }
                if (ws->is_scroll_y) {
                    if (scroll.y > 0.0f) ws->scroll_stuck_bottom = false;
                    ws->scroll_pos.y = clamp_range(ws->scroll_pos.y - scroll.y * 48.0f, 0.0f, ws->scroll_max.y);
                    if (scroll.y < 0.0f && ws->scroll_pos.y >= ws->scroll_max.y - 2.0f) {
                        ws->scroll_stuck_bottom = true;
                    }
                }
            } else {
                if (ws->is_scroll_x) ws->scroll_vel.x += (-scroll.x) * 560.0f;
                if (ws->is_scroll_y) {
                    if (scroll.y > 0.0f) ws->scroll_stuck_bottom = false;
                    ws->scroll_vel.y += (-scroll.y) * 560.0f;
                    if (scroll.y < 0.0f && ws->scroll_vel.y >= -1.0f &&
                        ws->scroll_pos.y >= ws->scroll_max.y - 2.0f)
                    {
                        ws->scroll_stuck_bottom = true;
                    }
                }
            }
            auto& ui = *ctx->active_ui;
            if (ui.sim_dt > 0.0f && !ui.scroll_inertia_rescan && has_scroll_velocity(*ws)) {
                auto& ids = ui.scroll_inertia_ids;
                const std::span<const uint32_t> active_ids{ids.data, ids.count};
                if (std::find(active_ids.begin(), active_ids.end(), ws->key) == active_ids.end() &&
                    !ids.push(ws->key)) {
                    ui.scroll_inertia_rescan = true;
                }
            }
            request_redraw(ctx);
        };
        if (target_scroll) {
            apply_wheel_scroll(target_scroll);
        } else if (target_canvas && target_canvas->cold && scroll.y != 0.0f) {
            WidgetCold* cc = target_canvas->cold;
            const float old_z = (cc->canvas_zoom > 1e-4f) ? cc->canvas_zoom : 1.0f;
            const float factor = std::pow(1.12f, scroll.y);
            const float new_z = clamp_range(old_z * factor, cc->canvas_min_zoom, cc->canvas_max_zoom);
            const Rect vp = target_canvas->last_box_logical;
            if (vp.w > 0.0f && vp.h > 0.0f && ctx->active_ui->has_pointer) {
                const Vec2 local_ptr = Vec2{ pointer_pos.x - vp.x, pointer_pos.y - vp.y };
                const Vec2 world_under_ptr = (local_ptr - cc->canvas_pan) * (1.0f / old_z);
                cc->canvas_zoom = new_z;
                cc->canvas_pan = local_ptr - world_under_ptr * new_z;
            } else {
                cc->canvas_zoom = new_z;
            }
            request_redraw(ctx);
        } else if (fallback_scroll) {
            apply_wheel_scroll(fallback_scroll);
        }
    }

    integrate_scroll_inertia(ctx);

    if (ctx->active_ui->applied_font_revision != ctx->atlas.font_revision ||
        ctx->active_ui->applied_locale_hash != ctx->active_locale_hash ||
        ctx->active_ui->applied_layout_direction != ctx->effective_layout_direction)
    {
        layout_engine_reset_text_cache(ctx->active_ui->layout);
        ctx->active_ui->applied_font_revision = ctx->atlas.font_revision;
        ctx->active_ui->applied_locale_hash = ctx->active_locale_hash;
        ctx->active_ui->applied_layout_direction = ctx->effective_layout_direction;
    }

    const auto deferred = input_ui.deferred_text;
    if (deferred.count && input_ui.focus_id != deferred.owner) {
        input_ui.frame_text_op_count -= deferred.count;
        std::memmove(input_ui.frame_text_ops, input_ui.frame_text_ops + deferred.count,
                     size_t(input_ui.frame_text_op_count) * sizeof(PendingTextOp));
    }
    input_ui.deferred_text = {};
    layout_begin(ctx->active_ui->layout, logical_w, logical_h);
}

static void resolve_gradient_theme_colors(GradientDesc* g, const Theme& thm) noexcept {
    if (g->kind == GradientKind::None) {
        return;
    }
    const uint8_t gc = g->stop_count < 8u ? g->stop_count : 8u;
    for (uint8_t gi = 0u; gi < gc; ++gi) {
        g->stops[gi].color = resolve_theme_color(
            g->stops[gi].color,
            gi == 0u ? thm.bg_surface : thm.bg_elevated);
    }
}

void begin_box(const BoxDesc& desc_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return;
    }

    auto& ui = *ctx->active_ui;
    const uint32_t prev_depth = ui.box_build_depth;
    const BoxBuildStack* parent_build = (ui.box_build_stack && ui.box_build_stack->depth == prev_depth) ? ui.box_build_stack : nullptr;
    const float wscale = current_world_scale(ctx);
    const bool scaled = (wscale != 1.0f);

    bool eff_animate_layout = desc_in.animate_layout;
    SpringSpec eff_transition = SpringSpec::snappy();
    const bool has_press = desc_in.press_background.a || desc_in.press_border_color.a;
    const bool has_feedback = desc_in.hover_background.a || desc_in.hover_border_color.a || has_press;
    const bool need_transition = desc_in.animate_children || desc_in.animate_layout || desc_in.hero_id != 0u ||
        (parent_build && parent_build->animate_direct_children && desc_in.id != 0u) ||
        has_feedback ||
        desc_in.hover_scale != 1.0f || desc_in.press_scale != 1.0f;
    if (need_transition) {
        eff_transition = valid_spring_spec(desc_in.transition);
        if (parent_build && parent_build->animate_direct_children && desc_in.id != 0u && !eff_animate_layout && desc_in.hero_id == 0u) {
            eff_animate_layout = true;
            const SpringSpec def_sp = SpringSpec::snappy();
            if (desc_in.transition.response == def_sp.response &&
                desc_in.transition.damping_ratio == def_sp.damping_ratio) {
                eff_transition = parent_build->child_transition;
            }
        }
    }

    const auto positive_px = [](float px) noexcept {
        return px > 0.0f && std::isfinite(px) ? (px < 65504.0f ? px : 65504.0f) : 0.0f;
    };
    const float eff_top_rim = (desc_in.top_rim_alpha != 0.0f && std::isfinite(desc_in.top_rim_alpha))
        ? clamp_range(desc_in.top_rim_alpha, 0.0f, 1.0f) : 0.0f;
    const bool has_beam = desc_in.border_beam.color.a != 0u || desc_in.border_beam.base_color.a != 0u || eff_top_rim > 0.0f;
    const float eff_opacity = (desc_in.opacity != 1.0f)
        ? (std::isfinite(desc_in.opacity) ? clamp_range(desc_in.opacity, 0.0f, 1.0f) : 1.0f) : 1.0f;
    const float eff_hover_scale = (desc_in.hover_scale != 1.0f)
        ? ((std::isfinite(desc_in.hover_scale) && desc_in.hover_scale > 0.0f) ? desc_in.hover_scale : 1.0f) : 1.0f;
    const float eff_press_scale = (desc_in.press_scale != 1.0f)
        ? ((std::isfinite(desc_in.press_scale) && desc_in.press_scale > 0.0f) ? desc_in.press_scale : 1.0f) : 1.0f;

    const bool has_seg_border =
        (desc_in.border_sides.left > 0.0f && std::isfinite(desc_in.border_sides.left)) ||
        (desc_in.border_sides.right > 0.0f && std::isfinite(desc_in.border_sides.right)) ||
        (desc_in.border_sides.top > 0.0f && std::isfinite(desc_in.border_sides.top)) ||
        (desc_in.border_sides.bottom > 0.0f && std::isfinite(desc_in.border_sides.bottom)) ||
        (desc_in.border_dash_px > 0.0f && std::isfinite(desc_in.border_dash_px));
    const float eff_scroll_fade_px = (desc_in.scroll_fade_px > 0.0f && std::isfinite(desc_in.scroll_fade_px))
        ? (scaled ? desc_in.scroll_fade_px * wscale : desc_in.scroll_fade_px) : 0.0f;
    const bool has_edge_fade_raw = desc_in.edge_fade.left > 0.0f || desc_in.edge_fade.right > 0.0f ||
        desc_in.edge_fade.top > 0.0f || desc_in.edge_fade.bottom > 0.0f;
    const Padding eff_edge_fade = has_edge_fade_raw ? Padding{
        positive_px(desc_in.edge_fade.left) * wscale,
        positive_px(desc_in.edge_fade.right) * wscale,
        positive_px(desc_in.edge_fade.top) * wscale,
        positive_px(desc_in.edge_fade.bottom) * wscale,
    } : Padding{};
    const bool has_fade = eff_scroll_fade_px > 0.0f ||
        (has_edge_fade_raw && (eff_edge_fade.left > 0.0f || eff_edge_fade.right > 0.0f || eff_edge_fade.top > 0.0f || eff_edge_fade.bottom > 0.0f));

    const HitboxBehavior eff_hitbox = desc_in.pointer_passthrough ? HitboxBehavior::Passthrough : desc_in.hitbox_behavior;
    const bool captures_pointer = (eff_hitbox != HitboxBehavior::Passthrough && eff_hitbox != HitboxBehavior::Passive);
    WidgetState* box_ws = nullptr;
    const bool need_box_state = (desc_in.id != 0u) && (
        desc_in.scroll_x || desc_in.scroll_y || desc_in.focusable ||
        desc_in.pointer_passthrough || desc_in.window_drag_passthrough ||
        has_feedback ||
        eff_hover_scale != 1.0f || eff_press_scale != 1.0f ||
        eff_animate_layout || desc_in.hero_id != 0u ||
        ui.popup_depth > 0u || ui.canvas_depth > 0u ||
        ui.modal_scope != 0u || ui.focus_scope != 0u ||
        (captures_pointer && ui.chrome_desc.enabled) || ui.has_anim_handoffs ||
        desc_in.id == ui.focus_id || desc_in.id == ui.active_id || desc_in.id == ui.right_active_id ||
        !ui.layout->culling_enabled);
    if (need_box_state) {
        box_ws = state_map_get_or_insert(ui, desc_in.id);
        if (box_ws) {
            box_ws->is_user_element = captures_pointer;
            box_ws->window_drag_passthrough = desc_in.window_drag_passthrough;
            box_ws->popup_owner = ui.popup_depth ? ui.popup_build_ids[ui.popup_depth - 1u] : 0u;
            box_ws->is_focusable = desc_in.focusable;
            box_ws->focus_scope = ui.modal_scope && focus_scope_contains(ui, ui.modal_scope) ? ui.modal_scope : ui.focus_scope;
            box_ws->show_scrollbar = desc_in.show_scrollbar;
            box_ws->is_scroll_x = desc_in.scroll_x;
            box_ws->is_scroll_y = desc_in.scroll_y;
            if (desc_in.scroll_y && desc_in.stick_to_bottom && !box_ws->scroll_stick_initialized) {
                box_ws->scroll_stuck_bottom = true;
                box_ws->scroll_stick_initialized = true;
            }
            box_ws->is_text_input_writable = false;
            if (ui.canvas_depth > 0u) {
                if (WidgetCold* bc = ensure_widget_cold(box_ws)) {
                    bc->owner_canvas_id = ui.canvas_stack[ui.canvas_depth - 1u].id;
                }
            } else if (box_ws->cold) {
                box_ws->cold->owner_canvas_id = 0u;
            }
        }
        if (desc_in.focusable && reserve_focus(&ui)) {
            ui.focus_order[ui.focus_count++] = desc_in.id;
            if (ui.modal_needs_focus && focus_scope_contains(ui, ui.modal_scope)) {
                ui.focus_id = desc_in.id;
                ui.modal_needs_focus = false;
                clear_ime_composition(ctx);
            }
        }
    } else if (!captures_pointer && desc_in.id != 0u && ui.states.count > 0u) {
        if (WidgetState* prev_ws = state_map_find(&ui.states, desc_in.id)) {
            prev_ws->is_user_element = false;
        }
    }
    const uint32_t node_idx = layout_open(ui.layout, desc_in.id);
    if (node_idx == kLayoutInvalidNode) {
        return;
    }
    if (box_ws) box_ws->last_layout_node_idx = node_idx;
    const uint32_t my_depth = ++ui.box_build_depth;

    const bool is_scroll = desc_in.scroll_x || desc_in.scroll_y;
    if (box_ws && is_scroll && ui.frame_a11y_action_count > 0u) {
        constexpr uint32_t kScrollActionMask =
            12u | a11y_action_bit(A11yAction::ScrollUp) | a11y_action_bit(A11yAction::ScrollDown);
        PendingA11yAction sc_cmd = {};
        float delta_x = 0.0f;
        float delta_y = 0.0f;
        const float page_y = std::fmax(40.0f, box_ws->viewport_dim.y * 0.85f);
        while (a11y_take_any(desc_in.id, kScrollActionMask, &sc_cmd)) {
            if (sc_cmd.action == A11yAction::ScrollUp || sc_cmd.action == A11yAction::ScrollDown) {
                const float step = (sc_cmd.number > 0.0f && std::isfinite(sc_cmd.number)) ? sc_cmd.number : page_y;
                delta_y += (sc_cmd.action == A11yAction::ScrollDown) ? step : -step;
            } else {
                const float d = (sc_cmd.action == A11yAction::Increment) ? 40.0f : -40.0f;
                if (desc_in.scroll_y) delta_y += d;
                else delta_x += d;
            }
        }
        if (delta_y != 0.0f && desc_in.scroll_y) {
            box_ws->scroll_pos.y = clamp_range(box_ws->scroll_pos.y + delta_y, 0.0f, box_ws->scroll_max.y);
            box_ws->scroll_vel.y = 0.0f;
            if (delta_y < 0.0f) {
                box_ws->scroll_stuck_bottom = false;
            } else if (box_ws->scroll_max.y <= 0.5f || box_ws->scroll_pos.y >= box_ws->scroll_max.y - 2.0f) {
                box_ws->scroll_stuck_bottom = true;
            }
            request_redraw(ctx);
        }
        if (delta_x != 0.0f && desc_in.scroll_x) {
            box_ws->scroll_pos.x = clamp_range(box_ws->scroll_pos.x + delta_x, 0.0f, box_ws->scroll_max.x);
            box_ws->scroll_vel.x = 0.0f;
            request_redraw(ctx);
        }
    }

    const bool bg_auto = desc_in.background.is_theme_auto();
    const bool border_auto = desc_in.border_color.is_theme_auto();
    const bool radius_auto =
        (desc_in.radius.tl < 0.0f || desc_in.radius.tr < 0.0f || desc_in.radius.br < 0.0f || desc_in.radius.bl < 0.0f);
    const bool focus_ring = desc_in.focusable && keyboard_focus_visible(desc_in.id);
    const bool has_scrollbar = is_scroll && desc_in.show_scrollbar;
    const bool has_multi_grad = (desc_in.gradient.kind != GradientKind::None) && (desc_in.gradient.stop_count >= 2u);
    const bool has_multi_shadow = (desc_in.shadow_count > 0u) || (desc_in.elevation != Elevation::None);
    const bool has_blur = desc_in.backdrop_blur > 0.0f;
    const bool has_cold_visual = has_multi_grad || has_multi_shadow || has_blur || has_beam || has_seg_border;
    const Theme* thm_ptr = (bg_auto || border_auto || radius_auto || focus_ring || has_scrollbar || has_cold_visual)
        ? &active_theme(ctx) : nullptr;
    if (box_ws && box_ws->cold && (box_ws->cold->anim_handoff_pending || box_ws->cold->anim_handoff_active)) {
        eff_animate_layout = true;
    }
    Color eff_bg = bg_auto ? thm_ptr->bg_surface : desc_in.background;
    Color eff_border = border_auto ? thm_ptr->border_subtle : desc_in.border_color;
    Corners eff_radius = scaled ? scale_corners_uniform(desc_in.radius, wscale) : desc_in.radius;
    if (radius_auto) eff_radius = resolve_theme_corners(eff_radius, Corners::all(thm_ptr->radius_panel_px));
    const float eff_border_w = scaled ? (desc_in.border_width * wscale) : desc_in.border_width;

    SubtreeMeta* subtree = ui.subtree_capture;
    const Color rest_bg = eff_bg, rest_border = eff_border;
    const bool retain_hover = subtree && subtree->retain_layout && desc_in.id && !desc_in.focusable && !has_cold_visual &&
        eff_hover_scale == 1.f && eff_press_scale == 1.f && !has_press &&
        (desc_in.hover_background.a || desc_in.hover_border_color.a);
    if (box_ws && (has_feedback || eff_hover_scale != 1.f || eff_press_scale != 1.f)) {
        const auto t = sample_feedback(ctx, *box_ws, eff_transition);
        if (desc_in.hover_background.a) eff_bg = Color::lerp_oklab(eff_bg, desc_in.hover_background, t.hover);
        if (desc_in.hover_border_color.a) eff_border = Color::lerp_oklab(eff_border, desc_in.hover_border_color, t.hover);
        if (desc_in.press_background.a) eff_bg = Color::lerp_oklab(eff_bg, desc_in.press_background, t.press);
        if (desc_in.press_border_color.a) eff_border = Color::lerp_oklab(eff_border, desc_in.press_border_color, t.press);
    }

    const bool any_clip = desc_in.clip_children || is_scroll || desc_in.shrink_width || desc_in.shrink_height;
    const bool is_floating_blocker =
        (desc_in.attach_to != AttachTo::None || desc_in.position_mode == PositionMode::Fixed) &&
        eff_hitbox != HitboxBehavior::Passthrough;
    const bool has_border = (eff_border.a > 0u && (eff_border_w > 0.0f || has_seg_border)) || has_beam;
    const bool has_visual =
        eff_bg.a > 0u || retain_hover || has_multi_grad || has_multi_shadow || has_blur || has_border || focus_ring;
    const bool has_anim_layer = eff_opacity < 1.0f || eff_animate_layout || desc_in.hero_id != 0u ||
        eff_hover_scale != 1.0f || eff_press_scale != 1.0f;
    BoxBuildStack* build = nullptr;
    if (desc_in.animate_children || has_anim_layer) {
        build = ctx->frame_arena.alloc_uninit<BoxBuildStack>();
        if (build) {
            *build = {ui.box_build_stack, ui.current_layer, my_depth, desc_in.animate_children, eff_transition};
            ui.box_build_stack = build;
        }
    }

    if (SubtreeMeta* sm = subtree) {
        if (desc_in.id != 0u) sm->has_interactive = true;
        if (desc_in.attach_to != AttachTo::None || desc_in.position_mode == PositionMode::Fixed ||
            desc_in.position_mode == PositionMode::Sticky ||
            has_blur || has_multi_grad ||
            eff_opacity < 1.0f || eff_animate_layout || desc_in.animate_children || desc_in.hero_id != 0u || is_scroll)
        {
            sm->tainted = true;
        }
        if (sm->retain_layout && (desc_in.focusable || has_press || eff_hover_scale != 1.0f || eff_press_scale != 1.0f)) {
            sm->tainted = true;
        }
    }

    BoxExtra* extra = nullptr;
    if (has_visual || any_clip || is_floating_blocker || eff_hitbox == HitboxBehavior::BlockMouse ||
        desc_in.id != 0u || ui.current_layer || has_anim_layer)
    {
        extra = ctx->frame_arena.alloc_uninit<BoxExtra>();
        if (extra) {
            *extra = BoxExtra{
                .radius = eff_radius,
                .id = desc_in.id,
                .background = eff_bg,
                .border_color = eff_border,
                .border_width = eff_border_w,
                .world_scale = wscale,
                .kind = CustomCmdKind::Box,
                .border_align = desc_in.border_align,
                .blend_mode = desc_in.blend_mode,
                .continuous_corners = desc_in.continuous_corners,
                .clip_children = desc_in.clip_children,
                .scroll_x = desc_in.scroll_x,
                .scroll_y = desc_in.scroll_y,
                .shrink_width = desc_in.shrink_width,
                .shrink_height = desc_in.shrink_height,
                .show_scrollbar = desc_in.show_scrollbar,
                .stick_to_bottom = desc_in.stick_to_bottom,
                .focusable = desc_in.focusable,
                .window_drag_passthrough = desc_in.window_drag_passthrough,
                .retain_hover = retain_hover,
                .keyboard_focus_ring = focus_ring,
                .has_cold_visual = has_cold_visual,
                .has_anim_box = eff_animate_layout || desc_in.hero_id != 0u || eff_hover_scale != 1.0f || eff_press_scale != 1.0f,
            };

            if (has_cold_visual || has_anim_layer || focus_ring || has_scrollbar || has_fade || retain_hover) {
                if (BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra)) {
                    const Theme& thm = thm_ptr ? *thm_ptr : active_theme(ctx);
                    if (retain_hover) {
                        c->desc.transition = eff_transition;
                        c->desc.background = rest_bg;
                        c->desc.border_color = rest_border;
                    }
                    c->hover_background = desc_in.hover_background;
                    c->hover_border_color = desc_in.hover_border_color;
                    c->scroll_fade_px = eff_scroll_fade_px;
                    c->edge_fade = eff_edge_fade;
                    if (focus_ring) {
                        c->focus_ring_color = thm.focus_ring;
                        c->focus_ring_radius_px = thm.radius_small_px * 0.8f;
                    }
                    if (has_scrollbar) {
                        c->scrollbar_track = thm.scrollbar_track;
                        c->scrollbar_thumb = thm.scrollbar_thumb;
                        c->scrollbar_thumb_hover = thm.scrollbar_thumb_hover;
                        c->scrollbar_thumb_drag = thm.scrollbar_thumb_drag;
                    }
                    if (has_cold_visual || has_anim_layer) {
                        c->has_full_desc = true;
                        BoxDesc& cd = c->desc;
                        cd = desc_in;
                        cd.transition = eff_transition;
                        cd.animate_layout = eff_animate_layout;
                        cd.background = eff_bg;
                        cd.border_color = eff_border;
                        cd.radius = eff_radius;
                        cd.border_width = eff_border_w;
                        cd.opacity = eff_opacity;
                        cd.hover_scale = eff_hover_scale;
                        cd.press_scale = eff_press_scale;
                        cd.backdrop_saturation = std::isfinite(cd.backdrop_saturation) ? clamp_range(cd.backdrop_saturation, 0.0f, 2.5f) : 1.0f;
                        cd.backdrop_brightness = std::isfinite(cd.backdrop_brightness) ? clamp_range(cd.backdrop_brightness, 0.0f, 2.0f) : 1.0f;
                        cd.backdrop_noise = std::isfinite(cd.backdrop_noise) ? clamp_range(cd.backdrop_noise, 0.0f, 0.1f) : 0.0f;
                        cd.top_rim_alpha = eff_top_rim;
                        if (has_beam) {
                            auto eff_beam = valid_border_beam(desc_in.border_beam);
                            if (eff_beam.color.a && eff_beam.beam_active && eff_beam.speed != 0.0f &&
                                !ctx->reduced_motion && ctx->time_scale > 0.0f) {
                                ++ui.active_anim_count;
                            }
                            if (scaled) {
                                eff_beam.width *= wscale;
                                eff_beam.glow_px *= wscale;
                            }
                            cd.border_beam = eff_beam;
                        }
                        cd.border_sides = {
                            positive_px(cd.border_sides.left) * wscale,
                            positive_px(cd.border_sides.right) * wscale,
                            positive_px(cd.border_sides.top) * wscale,
                            positive_px(cd.border_sides.bottom) * wscale,
                        };
                        cd.border_dash_px = positive_px(cd.border_dash_px) * wscale;
                        cd.border_gap_px = positive_px(cd.border_gap_px) * wscale;
                        cd.scroll_fade_px = eff_scroll_fade_px;
                        cd.edge_fade = eff_edge_fade;
                        if (cd.shadow_count > 4u) cd.shadow_count = 4u;
                        for (uint8_t si = 0u; si < cd.shadow_count; ++si) {
                            cd.shadows[si].color = resolve_theme_color(cd.shadows[si].color, thm.shadow);
                            if (scaled) {
                                cd.shadows[si].blur_px *= wscale;
                                cd.shadows[si].spread_px *= wscale;
                                cd.shadows[si].offset.x *= wscale;
                                cd.shadows[si].offset.y *= wscale;
                            }
                        }
                        if (has_multi_grad) resolve_gradient_theme_colors(&cd.gradient, thm);
                    }
                }
            }

            if (has_anim_layer) {
                push_layer({.opacity = eff_opacity});
                if (build && ui.current_layer != build->previous_layer) {
                    (void)ensure_box_extra_cold(ctx->frame_arena, extra);
                    const_cast<VisualLayerNode*>(ui.current_layer)->source_box = extra;
                }
            }
            if (const VisualLayerNode* parent_layer = build ? build->previous_layer : ui.current_layer;
                parent_layer && !parent_layer->source_box && !parent_layer->pivot_box) {
                (void)ensure_box_extra_cold(ctx->frame_arena, extra);
                const_cast<VisualLayerNode*>(parent_layer)->pivot_box = extra;
            }
            extra->layer = ui.current_layer;
        }
    }

    const auto pack_grid_tracks = [&](std::span<const GridTrack> src, const LayoutGridTrack** out_ptr, uint16_t* out_cnt) noexcept {
        const size_t n = src.size() > 65535u ? 65535u : src.size();
        if (!n) return;
        auto* tracks = ctx->frame_arena.alloc<LayoutGridTrack>(n);
        if (!tracks) return;
        for (size_t i = 0; i < n; ++i) {
            const GridTrack& t = src[i];
            const float lo = std::isfinite(t.min_px) && t.min_px > 0.0f ? t.min_px * wscale : 0.0f;
            const float hi = std::isfinite(t.max_px) && t.max_px > 0.0f ? ((lo > t.max_px * wscale) ? lo : t.max_px * wscale) : 0.0f;
            const float value = std::isfinite(t.value) && t.value >= 0.0f ? t.value : 0.0f;
            tracks[i] = LayoutGridTrack{
                .kind = t.kind,
                .value = t.kind == SizingKind::Fixed ? value * wscale : value,
                .min_px = lo,
                .max_px = hi,
            };
        }
        *out_ptr = tracks;
        *out_cnt = static_cast<uint16_t>(n);
    };

    LayoutNode& ln = ui.layout->nodes.data[node_idx];
    LayoutNodeHotCfg& decl = ln.cfg;
    decl.width = scaled ? scale_sizing(desc_in.width, wscale) : desc_in.width;
    decl.height = scaled ? scale_sizing(desc_in.height, wscale) : desc_in.height;
    decl.padding = scaled ? scale_padding(desc_in.padding, wscale) : desc_in.padding;
    const float raw_gap = scaled ? (desc_in.gap * wscale) : desc_in.gap;
    decl.child_gap = std::isfinite(raw_gap) && raw_gap > 0.0f ? raw_gap : 0.0f;
    decl.axis = desc_in.axis;
    decl.align_x = desc_in.align_x;
    decl.align_y = desc_in.align_y;
    decl.justify = desc_in.justify;
    decl.user_data = extra;

    ln.wrap = desc_in.wrap;
    ln.rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    ln.shrink_width = desc_in.shrink_width;
    ln.shrink_height = desc_in.shrink_height;
    ln.nonrect_clip = any_clip &&
        (eff_radius.tl > 0.0f || eff_radius.tr > 0.0f || eff_radius.br > 0.0f || eff_radius.bl > 0.0f || has_fade);

    if ((has_visual || is_floating_blocker || eff_hitbox == HitboxBehavior::BlockMouse || desc_in.id || (extra && extra->layer)) && extra) {
        ln.emit_custom = true;
    }
    if (any_clip) {
        ln.clip_x = desc_in.clip_children || desc_in.scroll_x || desc_in.shrink_width;
        ln.clip_y = desc_in.clip_children || desc_in.scroll_y || desc_in.shrink_height;
        ln.scroll_x = desc_in.scroll_x;
        ln.scroll_y = desc_in.scroll_y;
    }
    if ((has_border && (any_clip || has_seg_border)) || (any_clip && has_scrollbar) || has_beam) {
        ln.emit_border = true;
    }

    const bool has_margin = (desc_in.margin.left != 0.0f || desc_in.margin.right != 0.0f ||
                             desc_in.margin.top != 0.0f || desc_in.margin.bottom != 0.0f);
    const bool has_custom_row_gap = (std::isfinite(desc_in.row_gap) && desc_in.row_gap >= 0.0f);
    const bool has_pos = (desc_in.attach_to != AttachTo::None ||
                          desc_in.position_mode == PositionMode::Absolute ||
                          desc_in.position_mode == PositionMode::Fixed ||
                          desc_in.position_mode == PositionMode::Sticky);
    const bool has_scroll_off = (any_clip && is_scroll && box_ws != nullptr);
    bool has_grid_z = false;
    if (desc_in.z_index != 0 && ln.parent_idx != kLayoutInvalidNode) {
        const LayoutNodeCold* parent = layout_cold(ui.layout, ui.layout->nodes.data[ln.parent_idx]);
        has_grid_z = parent && (parent->grid_columns || parent->grid_col_track_count);
    }
    const bool need_cold = has_margin || has_custom_row_gap || has_pos || has_scroll_off ||
        desc_in.align_self != AlignSelf::Auto ||
        desc_in.flex_grow != 0.0f || desc_in.flex_shrink != 1.0f || desc_in.aspect_ratio != 0.0f ||
        desc_in.grid_columns != 0u || desc_in.grid_col_span > 1u || desc_in.grid_row_span > 1u ||
        desc_in.grid_col_start || desc_in.grid_row_start || desc_in.grid_auto_dense || has_grid_z ||
        !desc_in.grid_tracks.empty() || !desc_in.grid_row_tracks.empty() ||
        eff_hitbox != HitboxBehavior::Normal;

    if (need_cold) {
        if (LayoutNodeCold* cold = layout_ensure_cold(ui.layout, ln)) {
            if (has_margin) cold->margin = scaled ? scale_padding(desc_in.margin, wscale) : desc_in.margin;
            if (has_custom_row_gap) {
                cold->cross_gap = scaled ? (desc_in.row_gap * wscale) : desc_in.row_gap;
                cold->has_custom_cross_gap = true;
            }
            cold->align_self = desc_in.align_self;
            cold->flex_grow = std::isfinite(desc_in.flex_grow) && desc_in.flex_grow > 0.0f ? desc_in.flex_grow : 0.0f;
            cold->flex_shrink = std::isfinite(desc_in.flex_shrink) && desc_in.flex_shrink >= 0.0f ? desc_in.flex_shrink : 1.0f;
            cold->aspect_ratio = std::isfinite(desc_in.aspect_ratio) && desc_in.aspect_ratio > 0.0f ? desc_in.aspect_ratio : 0.0f;
            cold->grid_columns = desc_in.grid_columns;
            cold->grid_col_span = desc_in.grid_col_span > 0u ? desc_in.grid_col_span : 1u;
            cold->grid_row_span = desc_in.grid_row_span > 0u ? desc_in.grid_row_span : 1u;
            cold->grid_col_start = desc_in.grid_col_start;
            cold->grid_row_start = desc_in.grid_row_start;
            cold->grid_auto_dense = desc_in.grid_auto_dense;
            cold->has_grid_z = has_grid_z;
            if (has_grid_z) cold->z_index = desc_in.z_index;
            if (!desc_in.grid_tracks.empty()) pack_grid_tracks(desc_in.grid_tracks, &cold->grid_col_tracks, &cold->grid_col_track_count);
            if (!desc_in.grid_row_tracks.empty()) pack_grid_tracks(desc_in.grid_row_tracks, &cold->grid_row_tracks, &cold->grid_row_track_count);
            cold->hitbox_behavior = eff_hitbox;
            if (desc_in.attach_to != AttachTo::None) {
                cold->attach_to = desc_in.attach_to;
                cold->attach_element_id = desc_in.attach_element_id;
                cold->anchor_element = desc_in.anchor_element;
                cold->anchor_parent = desc_in.anchor_parent;
                cold->floating_offset = scaled ? Vec2{desc_in.floating_offset.x * wscale, desc_in.floating_offset.y * wscale} : desc_in.floating_offset;
                cold->z_index = desc_in.z_index;
                cold->clip_to_parent = desc_in.clip_to_parent;
                cold->clamp_to_viewport = desc_in.clamp_to_viewport;
                cold->flip_on_overflow = desc_in.flip_on_overflow;
            } else if (desc_in.position_mode == PositionMode::Absolute ||
                       desc_in.position_mode == PositionMode::Fixed ||
                       desc_in.position_mode == PositionMode::Sticky) {
                cold->position_mode = desc_in.position_mode;
                Insets ins = desc_in.insets;
                ins.mask &= InsetFlag_All;
                ins.left = std::isfinite(ins.left) ? ins.left * wscale : 0.0f;
                ins.top = std::isfinite(ins.top) ? ins.top * wscale : 0.0f;
                ins.right = std::isfinite(ins.right) ? ins.right * wscale : 0.0f;
                ins.bottom = std::isfinite(ins.bottom) ? ins.bottom * wscale : 0.0f;
                cold->insets = ins;
                cold->z_index = desc_in.z_index;
                cold->clip_to_parent = desc_in.clip_to_parent;
                cold->absolute_scrolls_with_parent = desc_in.absolute_scrolls_with_parent;
            }
            if (has_scroll_off) {
                if (desc_in.scroll_y && desc_in.stick_to_bottom && box_ws->scroll_stuck_bottom) {
                    box_ws->scroll_pos.y = box_ws->scroll_max.y;
                    box_ws->scroll_vel.y = 0.0f;
                }
                const Vec2 over = box_ws->cold ? box_ws->cold->scroll_overscroll : Vec2{};
                cold->child_offset = Vec2{ -box_ws->scroll_pos.x - over.x, -box_ws->scroll_pos.y - over.y };
            }
        }
    }

    layout_attach_open(ui.layout, node_idx);
    ln.has_layer = (extra && extra->layer != nullptr) || scaled;
    ln.has_overflow_visual = has_multi_shadow || has_blur || has_beam || has_seg_border || focus_ring ||
        (has_border && desc_in.border_align != BorderAlign::Inside);
    if (ctx->a11y_defer_build) {
        ln.a11y_kind = LayoutA11yKind::Box;
        ln.a11y_focusable = desc_in.focusable;
        ++ctx->a11y_deferred_count;
    } else {
        const uint32_t aid = ln.id;
        constexpr uint32_t kScrollBits =
            12u | a11y_action_bit(A11yAction::ScrollUp) | a11y_action_bit(A11yAction::ScrollDown);
        auto* semantic = a11y_emit(ctx, desc_in.id ? desc_in.id : aid, is_scroll ? A11yRole::ScrollArea : A11yRole::Group, {}, {}, 0, (is_scroll ? kScrollBits : 0u) | (desc_in.id ? 2u : 0u) | (desc_in.focusable ? 1u : 0u));
        if (semantic) { semantic->elem_id = aid; semantic->layout_node_idx = node_idx; ctx->a11y_parent = semantic; }
    }
}

void end_box() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return;
    }
    if (!ctx->a11y_defer_build && ctx->a11y_parent) ctx->a11y_parent = ctx->a11y_parent->parent;
    auto& ui = *ctx->active_ui;
    layout_close(ui.layout);
    if (ui.box_build_depth > 0u) {
        if (ui.box_build_stack && ui.box_build_stack->depth == ui.box_build_depth) {
            ui.current_layer = ui.box_build_stack->previous_layer;
            ui.box_build_stack = ui.box_build_stack->parent;
        }
        --ui.box_build_depth;
    }
}

void box(const BoxDesc& desc) noexcept {
    begin_box(desc);
    end_box();
}

static void register_selectable_text(Context* ctx, uint32_t element_id, const char* full_utf8, uint32_t total_bytes, bool is_static_backing) noexcept {
    auto& ui = *ctx->active_ui;
    const uint32_t active_gid = (ui.sel_group_depth > 0u) ? ui.sel_group_stack[ui.sel_group_depth - 1u] : 0u;
    const bool allowed = !ui.modal_scope || focus_scope_contains(ui,ui.modal_scope);
    if (allowed && reserve_focus(&ui)) ui.focus_order[ui.focus_count++] = element_id;
    WidgetState* ws = state_map_find(&ui.states, element_id);
    if (!ws && active_gid == 0u && !ui.left_pressed_this_frame && !ui.mouse_captured &&
        ui.focus_id != element_id && ui.active_id != element_id &&
        ui.topmost_hovered_id != element_id && ui.hovered_span_id != element_id &&
        ui.canvas_depth == 0u && ui.modal_scope == 0u && !os_a11y_provider_active(ctx))
    {
        ui.has_lazy_selectable = true;
        ui.frame_selectables.push(FrameSelectableText{
            .id = element_id,
            .text_len = total_bytes,
            .text_ptr = full_utf8,
            .is_static = is_static_backing,
        });
        return;
    }
    if (!ws) ws = state_map_get_or_insert(ui, element_id);
    WidgetCold* c = ensure_widget_cold(ws);
    if (!c) return;
    ws->is_user_element = true; ws->is_text_span = true; ws->is_selectable_text = true; ws->is_focusable = true;
    c->edit_text_buffer = nullptr;
    ws->is_text_input_writable = false; ws->is_scroll_x = false; ws->is_scroll_y = false;
    c->owner_canvas_id = ui.canvas_depth ? ui.canvas_stack[ui.canvas_depth-1u].id : 0u;
    ws->focus_scope = ui.modal_scope && focus_scope_contains(ui,ui.modal_scope) ? ui.modal_scope : ui.focus_scope;
    c->sel_text_ptr = full_utf8; c->sel_text_len = total_bytes;
    c->sel_group_id = active_gid;
    c->sel_text_epoch = ctx->arena_epoch; c->sel_text_static = is_static_backing;
    c->edit_sel_anchor = utf8_clamp_boundary(full_utf8,total_bytes,c->edit_sel_anchor);
    c->edit_cursor = utf8_clamp_boundary(full_utf8,total_bytes,c->edit_cursor);
    if (active_gid != 0u) {
        ui.sel_group_members.push(SelectionGroupMember{
            .group_id = active_gid,
            .element_id = element_id,
            .text_ptr = full_utf8,
            .text_len = total_bytes,
        });
    }
    if (ws->span_hovered || ui.active_id == element_id) set_cursor(Cursor::IBeam);
    if (ui.left_pressed_this_frame && ui.active_id != element_id) {
        bool same_group = false;
        if (active_gid != 0u && ui.active_id != 0u) {
            const WidgetState* act_ws = state_map_find(&ui.states, ui.active_id);
            if (act_ws && act_ws->cold && act_ws->cold->sel_group_id == active_gid) same_group = true;
        }
        if (!same_group) c->edit_sel_anchor = c->edit_cursor = 0u;
    }
    if (active_gid != 0u) return;
    if (ui.focus_id != element_id || !allowed) return;
    for (uint32_t i = 0; i < ui.frame_text_op_count; ++i) {
        const auto& op = ui.frame_text_ops[i];
        if (op.kind != TextEditOpKind::KeyPress) continue;
        const bool primary = (op.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0u;
        const bool alt = (op.mod & SDL_KMOD_ALT) != 0u;
        if (primary && !alt && op.key == SDLK_A) { c->edit_sel_anchor = 0; c->edit_cursor = total_bytes; request_redraw(ctx); }
        if (primary && !alt && op.key == SDLK_C) {
            const uint32_t a = c->edit_cursor < c->edit_sel_anchor ? c->edit_cursor : c->edit_sel_anchor;
            const uint32_t b = c->edit_cursor > c->edit_sel_anchor ? c->edit_cursor : c->edit_sel_anchor;
            if (b > a) { const Str slice = ctx->frame_arena.push_str(full_utf8+a,b-a); if (slice.chars) (void)set_clipboard_text(slice.chars); }
        }
        if (op.key == SDLK_ESCAPE) { c->edit_sel_anchor = c->edit_cursor; request_redraw(ctx); }
    }
}

void begin_selection_group(uint32_t group_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui) return;
    auto& ui = *ctx->active_ui;
    if (ui.sel_group_depth < WindowUiState::kMaxSelectionGroupDepth) {
        ui.sel_group_stack[ui.sel_group_depth++] = group_id;
    } else {
        ++ui.sel_group_overflow;
    }
}

void end_selection_group() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui) return;
    auto& ui = *ctx->active_ui;
    if (ui.sel_group_overflow > 0u) {
        --ui.sel_group_overflow;
    } else if (ui.sel_group_depth > 0u) {
        --ui.sel_group_depth;
    }
}

void text(Str content, const TextDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !content.chars || content.length == 0u || !std::isfinite(desc.line_height_px)) {
        return;
    }

    Str text_str = content;
    if (!content.is_static) {
        // Copy non-static transient strings into the frame arena so layout holds valid pointers until end_frame().
        const Str copied = ctx->frame_arena.push_str(content.chars, content.length);
        if (!copied.chars) {
            return;
        }
        text_str = copied;
    }

    const float wscale = current_world_scale(ctx);
    const float tscale = ctx->auto_sys_text_scale ? ctx->effective_text_scale : 1.0f;
    const float raw_px = resolve_default_font_px(ctx, desc.font_size_px);
    const float clamped_px = clamp_range(raw_px * wscale * tscale, 0.25f, 65535.0f);

    const Color eff_color = desc.color.is_theme_auto() ? active_theme(ctx).text_primary : desc.color;

    LayoutTextConfig cfg = {};
    cfg.text_color = eff_color;
    cfg.font_id = (desc.font_id < kMaxFontSlots) ? desc.font_id : kFontSans;
    cfg.font_size_px = clamped_px;
    cfg.letter_spacing = (desc.letter_spacing != 0.0f && std::isfinite(desc.letter_spacing)) ? desc.letter_spacing * wscale : 0.0f;
    cfg.line_height = desc.line_height_px > 0.0f ? (desc.line_height_px * wscale * tscale) : 0.0f;
    cfg.ellipsis = desc.ellipsis;
    cfg.max_lines = desc.max_lines;
    cfg.wrap = desc.wrap;
    cfg.align_x = desc.align_x;
    cfg.opentype_flags = desc.opentype_flags;
    {
        const uint16_t slot_idx = ctx->atlas.font_valid ? resolve_font_slot_idx(&ctx->atlas, cfg.font_id) : kInvalidFont;
        const float asc_em = (slot_idx != kInvalidFont) ? ctx->atlas.slots[slot_idx].ascent_em : 0.8f;
        cfg.first_baseline_px = asc_em * clamped_px;
    }
    if (!desc.font_features.empty()) {
        const uint32_t fc = desc.font_features.size() > 16u ? 16u : static_cast<uint32_t>(desc.font_features.size());
        if (FontFeature* copied_feats = ctx->frame_arena.alloc_uninit<FontFeature>(fc)) {
            std::memcpy(copied_feats, desc.font_features.data(), size_t(fc) * sizeof(FontFeature));
            cfg.font_features = copied_feats;
            cfg.font_feature_count = fc;
        }
    }

    const uint32_t active_sel_gid = (ctx->active_ui->sel_group_depth > 0u)
        ? ctx->active_ui->sel_group_stack[ctx->active_ui->sel_group_depth - 1u] : 0u;
    const uint32_t eff_sel_id = desc.selectable
        ? (desc.id ? desc.id : (active_sel_gid ? id_index(active_sel_gid, 0x5E100000u + ctx->active_ui->sel_group_members.count) : 0u))
        : 0u;
    SelectableTextExtra* extra = nullptr;
    if (eff_sel_id != 0u || ctx->active_ui->current_layer) {
        const Color eff_sel_color = resolve_theme_color(desc.selection_color, active_theme(ctx).selection);
        extra = ctx->frame_arena.alloc<SelectableTextExtra>();
        if (!extra) return;
        extra->layer = ctx->active_ui->current_layer;
        extra->full_utf8 = text_str.chars; extra->total_bytes = content.length;
        extra->selectable_id = eff_sel_id; extra->selection_color = eff_sel_color;
        cfg.user_data = extra;
        if (eff_sel_id != 0u) {
            register_selectable_text(ctx, eff_sel_id, text_str.chars, content.length, content.is_static);
            if (SubtreeMeta* sm = ctx->active_ui->subtree_capture) sm->has_interactive = true;
        }
    }
    uint32_t text_node_idx = kLayoutInvalidNode;
    const uint32_t cid = layout_open_text(ctx->active_ui->layout, text_str, cfg, &text_node_idx);
    if (cid != 0u) {
        if (ctx->a11y_defer_build) {
            LayoutNode& tln = ctx->active_ui->layout->nodes.data[text_node_idx];
            tln.a11y_kind = LayoutA11yKind::Text;
            ctx->active_ui->layout->text_data.data[tln.text_idx].explicit_a11y_id = desc.id;
            ++ctx->a11y_deferred_count;
        } else {
            auto* n = a11y_emit(ctx, eff_sel_id ? eff_sel_id : (desc.id ? desc.id : cid), A11yRole::StaticText, Str{text_str.chars, text_str.length, true});
            if (n) { n->elem_id = cid; n->layout_node_idx = text_node_idx; }
        }
        if (extra) extra->elem_id = cid;
    }
}

void text_spans(std::span<const TextSpan> spans, const RichTextDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || spans.empty()) {
        return;
    }

    uint32_t valid_count = 0u;
    uint32_t total_bytes = 0u;
    uint32_t icon_count = 0u;
    for (const TextSpan& sp : spans) {
        const bool has_text = sp.text.chars && sp.text.length > 0u;
        const bool has_icon = is_icon_loaded(ctx, sp.icon_id);
        if (!has_text && !has_icon) continue;
        const uint32_t marker = has_icon ? 1u : 0u;
        const uint32_t text_len = has_text ? sp.text.length : 0u;
        if (text_len > 0x3FFFFFFFu || text_len + marker > 0x3FFFFFFFu - total_bytes) {
            return;
        }
        total_bytes += text_len + marker;
        if (has_icon) ++icon_count;
        ++valid_count;
    }
    if (valid_count == 0u || total_bytes == 0u) {
        return;
    }

    char* full_utf8 = ctx->frame_arena.alloc_uninit<char>(total_bytes + 1u);
    RichSpanInternal* int_spans = ctx->frame_arena.alloc_uninit<RichSpanInternal>(valid_count);
    RichTextExtra* rich = ctx->frame_arena.alloc<RichTextExtra>();
    const uint32_t text_bytes = total_bytes - icon_count;
    char* plain_utf8 = icon_count ? ctx->frame_arena.alloc_uninit<char>(text_bytes + 1u) : full_utf8;
    if (!full_utf8 || !int_spans || !rich || !plain_utf8) {
        return;
    }

    rich->layer=ctx->active_ui->current_layer;
    const Theme& thm = active_theme(ctx);
    const Color base_color = resolve_theme_color(desc.color, thm.text_primary);
    const Color eff_sel_color = resolve_theme_color(desc.selection_color, thm.selection);

    const float wscale = current_world_scale(ctx);
    const float tscale = ctx->auto_sys_text_scale ? ctx->effective_text_scale : 1.0f;
    const float base_px = clamp_range(
        resolve_default_font_px(ctx, desc.font_size_px) * wscale * tscale,
        0.25f,
        4096.0f);

    uint32_t cursor = 0u;
    uint32_t text_cursor = 0u;
    uint32_t out_idx = 0u;
    float max_asc = 0.0f;
    float max_desc = 0.0f;
    float max_lh = 0.0f;
    uint32_t cfg_hash = 2166136261u;
    cfg_hash = fnv1a_32_step(cfg_hash, &ctx->atlas.font_revision, sizeof(ctx->atlas.font_revision));

    for (const TextSpan& sp : spans) {
        const bool has_text = sp.text.chars && sp.text.length > 0u;
        const bool has_icon = is_icon_loaded(ctx, sp.icon_id);
        if (!has_text && !has_icon) continue;
        const uint32_t b0 = cursor;
        const uint32_t text_start = text_cursor;
        // Layout wraps the marker with the start of the span. Copy and selection only see the text.
        if (has_icon) full_utf8[cursor++] = '\x01';
        if (has_text) {
            std::memcpy(full_utf8 + cursor, sp.text.chars, sp.text.length);
            if (icon_count) std::memcpy(plain_utf8 + text_cursor, sp.text.chars, sp.text.length);
            cursor += sp.text.length;
            text_cursor += sp.text.length;
        }
        const uint32_t b1 = cursor;

        const float raw_sz = (sp.font_size_px > 0.0f) ? (sp.font_size_px * wscale * tscale) : base_px;
        const float sp_px = clamp_range(raw_sz, 0.25f, 4096.0f);
        const uint16_t req_font = (sp.font_id != kInvalidFont) ? sp.font_id : desc.font_id;
        const uint16_t resolved_slot = ctx->atlas.font_valid
            ? resolve_font_slot_idx(&ctx->atlas, req_font)
            : kInvalidFont;
        const uint16_t final_font_id = (resolved_slot != kInvalidFont) ? resolved_slot : kFontSans;
        const float eff_ls = (desc.letter_spacing + sp.letter_spacing) * wscale;
        const float eff_pad = (sp.padding_x > 0.0f) ? (sp.padding_x * wscale) : 0.0f;
        const float eff_rad = (sp.bg_radius > 0.0f) ? (sp.bg_radius * wscale) : 0.0f;
        const float icon_size = has_icon ? (std::isfinite(sp.icon_size_px) && sp.icon_size_px > 0.0f
            ? std::fmin(sp.icon_size_px * wscale, 4096.0f) : 0.9f * sp_px) : 0.0f;
        const float icon_gap = has_icon && has_text && std::isfinite(sp.icon_gap_px) && sp.icon_gap_px > 0.0f
            ? sp.icon_gap_px * wscale : 0.0f;
        const float advance = icon_size + icon_gap;
        const float pad_y = std::isfinite(sp.padding_y) && sp.padding_y > 0.0f ? sp.padding_y * wscale : 0.0f;
        const Color tint = resolve_theme_color(sp.color, base_color);

        if (sp.id != 0u) {
            if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, sp.id)) {
                ws->is_user_element = true;
                ws->is_text_span = true;
                ws->focus_scope = (ctx->active_ui->modal_scope && focus_scope_contains(*ctx->active_ui, ctx->active_ui->modal_scope))
                    ? ctx->active_ui->modal_scope
                    : ctx->active_ui->focus_scope;
            }
        }

        float sp_asc = sp_px * 0.8f;
        float sp_desc = sp_px * 0.2f;
        float sp_lh = sp_px * 1.2f;
        uint32_t metric_h = 0u;
        if (resolved_slot != kInvalidFont) {
            const FontSlot& fs = ctx->atlas.slots[resolved_slot];
            sp_asc = fs.ascent_em * sp_px;
            sp_desc = std::abs(fs.descent_em) * sp_px;
            sp_lh = fs.line_height_em * sp_px;
            if (sp_lh < sp_px) {
                sp_lh = sp_px;
            }
            metric_h = fs.metric_hash;
        }
        if (sp_asc > max_asc) max_asc = sp_asc;
        if (sp_desc > max_desc) max_desc = sp_desc;
        max_lh = std::fmax(max_lh, std::fmax(sp_lh, icon_size) + pad_y * 2.0f);

        cfg_hash = fnv1a_32_step(cfg_hash, &b0, sizeof(b0));
        cfg_hash = fnv1a_32_step(cfg_hash, &b1, sizeof(b1));
        cfg_hash = fnv1a_32_step(cfg_hash, &sp_px, sizeof(sp_px));
        cfg_hash = fnv1a_32_step(cfg_hash, &metric_h, sizeof(metric_h));
        cfg_hash = fnv1a_32_step(cfg_hash, &eff_ls, sizeof(eff_ls));
        cfg_hash = fnv1a_32_step(cfg_hash, &eff_pad, sizeof(eff_pad));

        cfg_hash = fnv1a_32_step(cfg_hash, &advance, sizeof(advance));
        cfg_hash = fnv1a_32_step(cfg_hash, &has_text, sizeof(has_text));

        const bool sp_has_wipe = sp.has_wipe && std::isfinite(sp.wipe_x);
        const Color sp_color_end = sp_has_wipe ? resolve_theme_color(sp.color_end, tint) : Color{};
        const float sp_wipe_x = sp_has_wipe ? sp.wipe_x * wscale : 0.0f;
        const float sp_wipe_feather = (sp_has_wipe && std::isfinite(sp.wipe_feather_px) && sp.wipe_feather_px > 0.0f) ? sp.wipe_feather_px * wscale : 0.0f;

        int_spans[out_idx++] = RichSpanInternal{
            .text_byte_start = text_start,
            .byte_start = b0,
            .byte_end = b1,
            .color = tint,
            .background = sp.background,
            .border_color = sp.border_color,
            .font_size_px = sp_px,
            .font_id = final_font_id,
            .underline = sp.underline,
            .strikethrough = sp.strikethrough,
            .letter_spacing = eff_ls,
            .padding_x = eff_pad,
            .bg_radius = eff_rad,
            .id = sp.id,
            .icon_id = has_icon ? sp.icon_id : kInvalidIcon,
            .icon_color = sp.icon_color.a ? resolve_theme_color(sp.icon_color, tint) : tint,
            .hover_background = sp.hover_background,
            .icon_size = icon_size,
            .icon_advance = advance,
            .padding_y = pad_y,
            .has_wipe = sp_has_wipe,
            .color_end = sp_color_end,
            .wipe_x = sp_wipe_x,
            .wipe_feather_px = sp_wipe_feather,
        };
    }
    full_utf8[total_bytes] = '\0';
    plain_utf8[text_bytes] = '\0';

    const float final_lh = (desc.line_height_px > 0.0f) ? (desc.line_height_px * wscale * tscale) : max_lh;
    cfg_hash = fnv1a_32_step(cfg_hash, &final_lh, sizeof(final_lh));

    rich->spans = int_spans;
    rich->span_count = out_idx;
    rich->full_utf8 = full_utf8;
    rich->total_bytes = total_bytes;
    rich->plain_utf8 = plain_utf8;
    rich->plain_bytes = text_bytes;
    rich->has_icon_markers = icon_count != 0u;
    rich->line_height_px = final_lh;
    rich->max_ascent_px = max_asc;
    rich->max_descent_px = max_desc;
    rich->align_x = desc.align_x;
    rich->config_hash = cfg_hash;
    const uint32_t active_rich_gid = (ctx->active_ui->sel_group_depth > 0u)
        ? ctx->active_ui->sel_group_stack[ctx->active_ui->sel_group_depth - 1u] : 0u;
    const uint32_t eff_rich_sel_id = desc.selectable
        ? (desc.id ? desc.id : (active_rich_gid ? id_index(active_rich_gid, 0x5E100000u + ctx->active_ui->sel_group_members.count) : 0u))
        : 0u;
    if (eff_rich_sel_id != 0u) {
        rich->selectable_id = eff_rich_sel_id; rich->selection_color = eff_sel_color;
        register_selectable_text(ctx, eff_rich_sel_id, plain_utf8, text_bytes, false);
    }

    LayoutTextConfig cfg = {};
    cfg.text_color = base_color;
    cfg.font_size_px = base_px;
    cfg.font_id = (desc.font_id < kMaxFontSlots) ? desc.font_id : kFontSans;
    cfg.line_height = final_lh;
    cfg.ellipsis = desc.ellipsis;
    cfg.max_lines = desc.max_lines;
    cfg.wrap = desc.wrap;
    cfg.align_x = desc.align_x;
    cfg.is_rich = true;
    cfg.rich_hash = cfg_hash;
    {
        const float content_h = max_asc + max_desc;
        const float top_lead = (content_h > 0.0f) ? (0.5f * (final_lh - content_h)) : 0.0f;
        cfg.first_baseline_px = top_lead + max_asc;
    }
    cfg.user_data = rich;

    if (SubtreeMeta* sm = ctx->active_ui->subtree_capture) {
        bool any_interactive = (desc.selectable && desc.id != 0u);
        for (uint32_t i = 0; i < out_idx && !any_interactive; ++i) {
            if (int_spans[i].id != 0u) any_interactive = true;
        }
        if (any_interactive) sm->has_interactive = true;
    }

    uint32_t rich_node_idx = kLayoutInvalidNode;
    const uint32_t cid = layout_open_text(ctx->active_ui->layout, Str{full_utf8, total_bytes, false}, cfg, &rich_node_idx);
    if (cid != 0u) {
        rich->elem_id = cid;
        if (ctx->a11y_defer_build) {
            LayoutNode& rln = ctx->active_ui->layout->nodes.data[rich_node_idx];
            rln.a11y_kind = LayoutA11yKind::Text;
            ctx->active_ui->layout->text_data.data[rln.text_idx].explicit_a11y_id = desc.id;
            ++ctx->a11y_deferred_count;
        } else {
            auto* n = a11y_emit(ctx, desc.id ? desc.id : cid, A11yRole::StaticText, Str{plain_utf8, text_bytes, true});
            if (n) { n->elem_id = cid; n->layout_node_idx = rich_node_idx; }
        }
    }
}

void image(const ImageDesc& desc_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return;
    }

    const float wscale = current_world_scale(ctx);
    ImageDesc desc = desc_in;
    if (desc.sprite_id != kInvalidSprite && desc_in.aspect_ratio <= 0.0f &&
        desc_in.width.kind == SizingKind::Fit && desc_in.width.min == 0 && desc_in.width.max == 0 &&
        desc_in.height.kind == SizingKind::Fit && desc_in.height.min == 0 && desc_in.height.max == 0) {
        const Vec2 sz = sprite_size(ctx, desc.sprite_id);
        desc.width = Sizing::fixed(sz.x); desc.height = Sizing::fixed(sz.y);
    }
    if (wscale != 1.0f) {
        desc.width = scale_sizing(desc.width, wscale);
        desc.height = scale_sizing(desc.height, wscale);
        desc.radius = scale_corners_uniform(desc.radius, wscale);
        desc.border_width *= wscale;
    }

    if (desc.id != 0u && ctx->active_ui->canvas_depth > 0u) {
        if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, desc.id)) {
            ws->is_user_element = true;
            if (WidgetCold* c = ensure_widget_cold(ws)) {
                c->owner_canvas_id = ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id;
            }
        }
    }

    ImageExtra* extra = ctx->frame_arena.alloc<ImageExtra>();
    if (!extra) {
        return;
    }
    extra->layer=ctx->active_ui->current_layer;
    extra->desc = desc;

    const uint32_t img_node_idx = layout_open(ctx->active_ui->layout, desc.id);
    if (img_node_idx == kLayoutInvalidNode) {
        return;
    }

    LayoutNodeConfig decl = {};
    decl.width = desc.width;
    decl.height = desc.height;
    decl.aspect_ratio = std::isfinite(desc.aspect_ratio) && desc.aspect_ratio > 0.0f ? desc.aspect_ratio : 0.0f;
    decl.grid_col_span = desc.grid_col_span > 0u ? desc.grid_col_span : 1u;
    decl.emit_image = true;
    decl.image_data = extra;
    decl.user_data = extra;

    layout_configure_open(ctx->active_ui->layout, decl);
    if (extra->layer != nullptr) {
        ctx->active_ui->layout->nodes.data[img_node_idx].has_layer = true;
    }
    layout_close(ctx->active_ui->layout);
}

void icon(const IconDesc& desc_in) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return;
    }
    const float wscale = current_world_scale(ctx);
    IconDesc desc = desc_in;
    desc.color = resolve_theme_color(desc.color, active_theme(ctx).text_primary);
    desc.rotation_rad = std::isfinite(desc.rotation_rad) ? desc.rotation_rad : 0.0f;
    desc.scale = std::isfinite(desc.scale) ? std::fmax(0.0f, desc.scale) : 1.0f;
    desc.opacity = std::isfinite(desc.opacity) ? std::fmin(1.0f, std::fmax(0.0f, desc.opacity)) : 1.0f;
    const float layout_sz = ((desc.size_px > 0.0f) ? desc.size_px : 16.0f) * wscale;

    if (desc.id != 0u) {
        if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, desc.id)) {
            ws->is_user_element = true;
            ws->is_text_input_writable = false;
            if (ctx->active_ui->canvas_depth > 0u) {
                if (WidgetCold* c = ensure_widget_cold(ws)) {
                    c->owner_canvas_id = ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id;
                }
            } else if (ws->cold) {
                ws->cold->owner_canvas_id = 0u;
            }
        }
    }
    const uint32_t icon_node_idx = layout_open(ctx->active_ui->layout, desc.id);
    if (icon_node_idx == kLayoutInvalidNode) {
        return;
    }

    BoxExtra* extra = ctx->frame_arena.alloc<BoxExtra>();
    LayoutNodeConfig decl = {};
    decl.width = Sizing::fixed(layout_sz);
    decl.height = Sizing::fixed(layout_sz);
    if (extra) {
        extra->layer = ctx->active_ui->current_layer;
        extra->kind = CustomCmdKind::Icon;
        extra->id = desc.id;
        if (BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra)) {
            c->icon_desc = desc;
        }
        decl.emit_custom = true;
        decl.custom_data = extra;
        decl.user_data = extra;
    }
    layout_configure_open(ctx->active_ui->layout, decl);
    if (icon_node_idx < ctx->active_ui->layout->nodes.count) {
        ctx->active_ui->layout->nodes.data[icon_node_idx].has_overflow_visual = (desc.scale != 1.0f || desc.rotation_rad != 0.0f);
        ctx->active_ui->layout->nodes.data[icon_node_idx].has_layer = (extra && extra->layer != nullptr) || wscale != 1.0f;
    }
    layout_close(ctx->active_ui->layout);
}

void draw_rect(const RectDrawDesc& desc) noexcept {
    if (desc.rect.w <= 0.0f || desc.rect.h <= 0.0f || !std::isfinite(desc.angle_rad) || !std::isfinite(desc.softness) || desc.softness < 0.5f) {
        return;
    }
    Context* ctx = current_context();
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        const Theme& thm = active_theme(ctx);
        RectDrawDesc eff = desc;
        eff.fill = resolve_theme_color(eff.fill, thm.bg_surface);
        eff.border_color = resolve_theme_color(eff.border_color, thm.border_subtle);
        eff.radius = resolve_theme_corners(eff.radius, Corners::all(thm.radius_panel_px));
        resolve_gradient_theme_colors(&eff.gradient, thm);
        if (eff.gradient.kind != GradientKind::None && eff.gradient.stop_count >= 2u) {
            if (SubtreeMeta* sm = ctx->active_ui->subtree_capture) sm->tainted = true;
        }
        node->kind = DrawCmdKind::Rect;
        node->rect = eff;
    }
}

void draw_shadow_internal(
    Rect rect,
    Corners radius,
    Color color,
    float blur,
    Vec2 offset,
    bool foreground,
    bool continuous_corners) noexcept {
    if (rect.w <= 0.0f || rect.h <= 0.0f || color.a == 0u || !std::isfinite(blur) || blur <= 0.0f) {
        return;
    }
    Context* ctx = current_context();
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, foreground)) {
        node->kind = DrawCmdKind::Shadow;
        node->shadow_cmd = ShadowDrawCmd{
            .rect = rect,
            .radius = radius,
            .color = color,
            .blur = blur,
            .offset = offset,
            .continuous_corners = continuous_corners,
        };
    }
}

void draw_mesh_rect(const MeshRectDrawDesc& desc) noexcept {
    Context* ctx=current_context();
    if(!ctx || !ctx->in_frame || !std::isfinite(desc.rect.x) || !std::isfinite(desc.rect.y) ||
       !std::isfinite(desc.rect.w) || !std::isfinite(desc.rect.h) || desc.rect.w<=0 || desc.rect.h<=0 ||
       !std::isfinite(desc.grain_intensity) || desc.grain_intensity<0 || desc.grain_intensity>1 ||
       !std::isfinite(desc.warp_phase)) return;
    if(auto* node=append_open_box_draw_cmd(ctx,desc.foreground)) {
        node->kind=DrawCmdKind::Mesh;node->mesh=desc;
    }
}

void punch_hole(const PunchHoleDesc& desc) noexcept {
    Context* ctx=current_context();
    if(!ctx || !ctx->in_frame || !std::isfinite(desc.rect.x) || !std::isfinite(desc.rect.y) ||
       !std::isfinite(desc.rect.w) || !std::isfinite(desc.rect.h) || desc.rect.w<=0 || desc.rect.h<=0 ||
       !std::isfinite(desc.softness) || desc.softness<.5f) return;
    if(auto* node=append_open_box_draw_cmd(ctx,desc.foreground)) {node->kind=DrawCmdKind::Hole;node->hole=desc;}
}

void draw_border_beam(const BorderBeamDrawDesc& desc) noexcept {
    Context* ctx=current_context();
    if(!ctx || !ctx->in_frame || !std::isfinite(desc.rect.x) || !std::isfinite(desc.rect.y) ||
       !std::isfinite(desc.rect.w) || !std::isfinite(desc.rect.h) || desc.rect.w<=0 || desc.rect.h<=0) return;
    if(auto* node=append_open_box_draw_cmd(ctx,desc.foreground)) {
        node->kind=DrawCmdKind::Beam;node->beam=desc;
        node->beam.beam=valid_border_beam(desc.beam);
        node->beam.top_rim_alpha=std::isfinite(desc.top_rim_alpha) ? clamp_range(desc.top_rim_alpha,0,1) : 0;
        if(desc.beam.color.a && node->beam.beam.beam_active && node->beam.beam.speed!=0 && !ctx->reduced_motion && ctx->time_scale>0) ++ctx->active_ui->active_anim_count;
    }
}

void draw_line(const LineDesc& desc) noexcept {
    if (desc.color.a == 0u && desc.color_end.a == 0u && desc.glow_color.a == 0u) {
        return;
    }
    Context* ctx = current_context();
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Line;
        node->line = desc;
    }
}

void draw_filled_path(const FilledPathDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !std::isfinite(desc.offset.x) || !std::isfinite(desc.offset.y) || !std::isfinite(desc.scale) || desc.scale <= 0 ||
        (desc.commands.empty() && (!desc.svg_path_d.chars || desc.svg_path_d.length == 0))) return;
    for (const PathCmd& c : desc.commands) {
        if (uint8_t(c.verb) > uint8_t(PathVerb::Close) ||
            !std::isfinite(c.p1.x) || !std::isfinite(c.p1.y) || !std::isfinite(c.p2.x) ||
            !std::isfinite(c.p2.y) || !std::isfinite(c.p3.x) || !std::isfinite(c.p3.y)) return;
    }
    FilledPathDesc owned = desc;
    if (!std::isfinite(owned.stroke_width) || owned.stroke_width < 0.0f) owned.stroke_width = 0.0f;
    if (!std::isfinite(owned.dash_on_px) || owned.dash_on_px < 0.0f) owned.dash_on_px = 0.0f;
    if (!std::isfinite(owned.dash_off_px) || owned.dash_off_px < 0.0f) owned.dash_off_px = 0.0f;
    if (!desc.commands.empty()) {
        PathCmd* copy = ctx->frame_arena.alloc_uninit<PathCmd>(desc.commands.size());
        if (!copy) return;
        std::memcpy(copy, desc.commands.data(), desc.commands.size_bytes());
        owned.commands = {copy, desc.commands.size()};
    }
    if (desc.svg_path_d.length && !desc.svg_path_d.is_static) {
        owned.svg_path_d = ctx->frame_arena.push_str(desc.svg_path_d.chars, desc.svg_path_d.length);
        if (!owned.svg_path_d.chars) return;
    }
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Fill;
        node->fill_cmd = owned;
    }
}

void draw_filled_polygon(const FilledPolygonDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || desc.points.size() < 3) return;
    for (Vec2 p : desc.points) if (!std::isfinite(p.x) || !std::isfinite(p.y)) return;
    // Convert caller-owned vertices immediately to owned commands.
    PathCmd* commands = ctx->frame_arena.alloc<PathCmd>(desc.points.size()+1);
    if (!commands) return;
    for (size_t i = 0; i < desc.points.size(); ++i)
        commands[i] = {.verb = i == 0 ? PathVerb::MoveTo : PathVerb::LineTo, .p1 = desc.points[i]};
    commands[desc.points.size()] = {.verb = PathVerb::Close};
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Fill;
        node->fill_cmd = {.commands = {commands, desc.points.size()+1}, .fill = desc.fill,
            .fill_end = desc.fill_end, .gradient_dir = desc.gradient_dir, .radial_gradient = desc.radial_gradient,
            .stroke_color = desc.stroke_color, .stroke_width = desc.stroke_width, .foreground = desc.foreground};
    }
}

void draw_area_series(const AreaSeriesDesc& desc) noexcept {
    Context* ctx = current_context();
    const size_t n = desc.points.size();
    if (!ctx || !ctx->in_frame || n < 2 || !std::isfinite(desc.baseline_y)) return;
    for (Vec2 p : desc.points) if (!std::isfinite(p.x) || !std::isfinite(p.y)) return;
    PathCmd* cmds = ctx->frame_arena.alloc<PathCmd>(n+3);
    if (!cmds) return;
    cmds[0] = {.verb = PathVerb::MoveTo, .p1 = desc.points[0]};
    for (size_t i = 1; i < n; ++i) {
        const Vec2 a = desc.points[i-1], b = desc.points[i];
        const Vec2 prev = desc.points[i > 1 ? i-2 : 0], next = desc.points[i+1 < n ? i+1 : i];
        const Vec2 c1 = a + (b-prev)*(1.0f/6.0f), c2 = b - (next-a)*(1.0f/6.0f);
        cmds[i] = desc.smooth ? PathCmd{.verb = PathVerb::CubicTo, .p1 = c1, .p2 = c2, .p3 = b}
            : PathCmd{.verb = PathVerb::LineTo, .p1 = b};
    }
    cmds[n] = {.verb = PathVerb::LineTo, .p1 = {desc.points[n-1].x, desc.baseline_y}};
    cmds[n+1] = {.verb = PathVerb::LineTo, .p1 = {desc.points[0].x, desc.baseline_y}};
    cmds[n+2] = {.verb = PathVerb::Close};
    const Theme& thm = active_theme(ctx);
    const Color eff_fill_top = resolve_theme_color(desc.fill_top, thm.area_fill_top);
    const Color eff_fill_bottom = resolve_theme_color(desc.fill_bottom, thm.area_fill_bottom);
    const Color eff_line_color = resolve_theme_color(desc.line_color, thm.accent);
    if (eff_fill_top.a > 0u || eff_fill_bottom.a > 0u) {
        if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
            node->kind = DrawCmdKind::Fill;
            node->fill_cmd = {.commands = {cmds,n+3}, .fill = eff_fill_top, .fill_end = eff_fill_bottom};
        }
    }
    // Stroke only the data series, sharing the exact interpolation controls with the fill.
    if (desc.line_thickness > 0.0f && eff_line_color.a > 0u) {
        for (size_t i = 1; i < n; ++i) {
            if (desc.smooth) draw_bezier({.p0 = desc.points[i-1], .p1 = cmds[i].p1, .p2 = cmds[i].p2,
                .p3 = cmds[i].p3, .cubic = true, .color_start = eff_line_color,
                .thickness = desc.line_thickness, .foreground = desc.foreground});
            else draw_line({.from = desc.points[i-1], .to = desc.points[i], .color = eff_line_color,
                .thickness = desc.line_thickness, .foreground = desc.foreground});
        }
    }
}

void draw_polyline(const PolylineDesc& desc) noexcept {
    const size_t n = desc.points.size();
    if (n < 2u || n > UINT32_MAX || desc.color.a == 0u) {
        return;
    }
    Context* ctx = current_context();
    if (!ctx || n > SIZE_MAX / sizeof(Vec2) || !reserve_arena_space(ctx->frame_arena, n * sizeof(Vec2))) {
        return;
    }
    Vec2* copy = ctx->frame_arena.alloc_uninit<Vec2>(n);
    if (!copy) {
        return;
    }
    std::memcpy(copy, desc.points.data(), n * sizeof(Vec2));
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Polyline;
        node->poly = DrawCmdPolyPayload{
            .points = copy,
            .count = static_cast<uint32_t>(n),
            .closed = desc.closed,
            .color = desc.color,
            .thickness = desc.thickness,
            .glow_color = desc.glow_color,
            .glow_px = desc.glow_px,
        };
    }
}

void draw_bezier(const BezierDesc& desc) noexcept {
    if (desc.color_start.a == 0u && desc.color_end.a == 0u && desc.glow_color.a == 0u) {
        return;
    }
    Context* ctx = current_context();
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Bezier;
        node->bezier = desc;
    }
}

void draw_ring(const RingDesc& desc) noexcept {
    if (desc.radius <= 0.0f) {
        return;
    }
    Context* ctx = current_context();
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Ring;
        node->ring = desc;
    }
}

void draw_icon(const IconDrawDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !std::isfinite(desc.angle_rad) || desc.icon_id >= kMaxVectorIcons || desc.rect.w <= 0.0f || desc.rect.h <= 0.0f) {
        return;
    }
    IconDrawDesc eff = desc;
    eff.color = resolve_theme_color(eff.color, active_theme(ctx).text_primary);
    if (eff.color.a == 0u) {
        return;
    }
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, eff.foreground)) {
        node->kind = DrawCmdKind::Icon;
        node->icon = eff;
        if (std::fabs(node->icon.angle_rad) <= 1e-5f) node->icon.angle_rad = 0;
    }
}

FontMetrics font_metrics(uint16_t font_id, float size) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->atlas.font_valid || !std::isfinite(size) || size < 0.0f) return {};
    const float eff_size = resolve_default_font_px(ctx, size);
    const uint16_t slot = resolve_font_slot_idx(&ctx->atlas,font_id);
    if (slot == kInvalidFont) return {};
    const auto& font = ctx->atlas.slots[slot];
    return {font.ascent_em*eff_size,std::abs(font.descent_em)*eff_size,font.line_height_em*eff_size};
}

Vec2 measure_text(Str text, uint16_t font_id, float size, float letter_spacing) noexcept {
    Context* ctx = current_context();
    if (!ctx || !std::isfinite(size) || size < 0.0f) {
        return Vec2{};
    }
    const float eff_size = resolve_default_font_px(ctx, size);
    return measure_multiline_text_metrics(ctx, text, font_id, eff_size, letter_spacing, nullptr, nullptr);
}

void draw_after_layout(LayoutDrawFn callback, void* user_data, bool foreground) noexcept {
    Context* ctx=current_context();
    if (!ctx || !ctx->in_frame || !callback || ctx->layout_draw_target) return;
    Theme* cb_theme = ctx->frame_arena.alloc<Theme>();
    if (!cb_theme) return;
    *cb_theme = active_theme(ctx);
    if (DrawCmdNode* node=append_open_box_draw_cmd(ctx,foreground)) {
        node->kind = DrawCmdKind::Callback;
        node->cb = DrawCmdCallbackPayload{callback, user_data, cb_theme};
    }
}

void draw_text(const TextDrawDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || !desc.text.chars || desc.text.length == 0u || !std::isfinite(desc.size) || desc.size < 0.0f || !std::isfinite(desc.max_width_px) || desc.max_width_px < 0) {
        return;
    }
    TextDrawDesc copied = desc;
    copied.size = resolve_default_font_px(ctx, desc.size);
    copied.color = resolve_theme_color(desc.color, active_theme(ctx).text_primary);
    if (copied.has_wipe) {
        copied.color_end = resolve_theme_color(desc.color_end, active_theme(ctx).text_primary);
    }
    copied.shadow_color = resolve_theme_color(desc.shadow_color, active_theme(ctx).shadow);
    if (!std::isfinite(copied.shadow_offset.x)) copied.shadow_offset.x = 0.0f;
    if (!std::isfinite(copied.shadow_offset.y)) copied.shadow_offset.y = 0.0f;
    if (!std::isfinite(copied.shadow_blur) || copied.shadow_blur < 0.0f) copied.shadow_blur = 0.0f;
    if (copied.color.a == 0u && (!copied.has_wipe || copied.color_end.a == 0u) && copied.shadow_color.a == 0u) {
        return;
    }
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, copied.foreground)) {
        if (!desc.text.is_static) {
            copied.text = ctx->frame_arena.push_str(desc.text.chars, desc.text.length);
            if (!copied.text.chars) {
                copied.text = {};
            }
        }
        node->kind = DrawCmdKind::Text;
        node->text_payload = DrawCmdTextPayload{.cmd = copied};
    }
}

void draw_image(const ImageDrawDesc& desc) noexcept {
    Context* ctx = current_context();
    if (!ctx || (!desc.texture && desc.sprite_id == kInvalidSprite) || desc.tint.a == 0u || desc.rect.w <= 0.0f || desc.rect.h <= 0.0f) {
        return;
    }
    if (DrawCmdNode* node = append_open_box_draw_cmd(ctx, desc.foreground)) {
        node->kind = DrawCmdKind::Image;
        node->image_cmd = desc;
    }
}

namespace {
void build_geometry_index(WindowUiState& ui) noexcept {
    ui.geometry_scan_budget = UINT32_MAX;
    if (ui.hitboxes.count > (1u << 30u)) return;
    const uint32_t slots = std::bit_ceil(ui.hitboxes.count * 2u);
    auto& index = ui.geometry_index;
    if (!index.reserve(slots)) return;
    std::fill_n(index.data, slots, 0u);
    const uint32_t mask = slots - 1u;
    for (uint32_t i = 0u; i < ui.hitboxes.count; ++i) {
        const auto& h = ui.hitboxes.data[i];
        if (h.is_text_span || !h.id) continue;
        uint32_t slot = hash_u32(h.id) & mask;
        while (index.data[slot] && ui.hitboxes.data[index.data[slot] - 1u].id != h.id) {
            slot = (slot + 1u) & mask;
        }
        index.data[slot] = i + 1u;
    }
    index.count = slots;
}

const HitboxEntry* live_geometry_hitbox(WindowUiState& ui, uint32_t id) noexcept {
    if (!ui.geometry_scan_budget) build_geometry_index(ui);
    const auto& index = ui.geometry_index;
    if (index.count) {
        const uint32_t mask = index.count - 1u;
        uint32_t slot = hash_u32(id) & mask;
        while (const uint32_t entry = index.data[slot]) {
            const auto& h = ui.hitboxes.data[entry - 1u];
            if (h.id == id) return &h;
            slot = (slot + 1u) & mask;
        }
        return nullptr;
    }

    uint32_t visited = 0u;
    const HitboxEntry* found = nullptr;
    for (uint32_t i = ui.hitboxes.count; i > 0u; --i) {
        ++visited;
        const auto& h = ui.hitboxes.data[i - 1u];
        if (!h.is_text_span && h.id == id) {
            found = &h;
            break;
        }
    }
    if (ui.geometry_scan_budget != UINT32_MAX) {
        ui.geometry_scan_budget -= std::min(ui.geometry_scan_budget, visited);
    }
    return found;
}

const HitboxEntry* element_geometry_hitbox(WindowUiState& ui, uint32_t id, HitboxEntry& cached) noexcept {
    const HitboxEntry* live = live_geometry_hitbox(ui, id);
    for (uint32_t i = ui.cached_hitbox_ranges.count; i > 0u; --i) {
        const auto& range = ui.cached_hitbox_ranges.data[i - 1u];
        if (live && live->paint_order >= range.end_paint_order) break;
        const auto match = std::lower_bound(range.ids.begin(), range.ids.end(), id,
            [&](uint32_t index, uint32_t value) noexcept { return range.hitboxes[index].id < value; });
        if (match == range.ids.end() || range.hitboxes[*match].id != id) continue;
        cached = translated_cached_hitbox(range.hitboxes[*match], range);
        cached.visible_rect = rect_intersect(cached.visual_rect, range.clip);
        return &cached;
    }
    if (live) return live;
    if (ui.layout) {
        bool found = false;
        const Rect r = layout_engine_bounds(ui.layout, id, &found);
        if (found) {
            cached = HitboxEntry{
                .id = id,
                .layout_elem_id = id,
                .world_scale = 1.0f,
                .layout_rect = r,
                .visual_rect = r,
                .visible_rect = {},
                .local_scale = {1.0f, 1.0f},
                .visual_opacity = 1.0f,
                .behavior = HitboxBehavior::Passthrough,
            };
            return &cached;
        }
    }
    return nullptr;
}
}

bool element_geometry(uint32_t element_id, ElementGeometry* out_geometry) noexcept {
    Context* ctx = current_context();
    if (!ctx || !element_id || !out_geometry) return false;
    HitboxEntry cached;
    const auto* h = element_geometry_hitbox(*ctx->active_ui, element_id, cached);
    if (!h) return false;
    *out_geometry = {h->visual_rect, h->visible_rect, h->local_scale, h->visual_opacity};
    return true;
}
bool screen_to_element_local(uint32_t element_id, Vec2 screen_pos, Vec2* out_local) noexcept {
    Context* ctx = current_context();
    if (!ctx || !element_id || !out_local || !std::isfinite(screen_pos.x) || !std::isfinite(screen_pos.y)) return false;
    HitboxEntry cached;
    const auto* hitbox = element_geometry_hitbox(*ctx->active_ui, element_id, cached);
    if (!hitbox) return false;
    const auto& h = *hitbox;
    if (h.local_scale.x <= 0.0f || h.local_scale.y <= 0.0f || h.world_scale <= 0.0f) return false;
    if (h.has_affine) {
        const float* m = h.affine_m;
        const float det = m[0] * m[4] - m[1] * m[3];
        if (std::fabs(det) <= 1e-8f) return false;
        const float inv_det = 1.0f / det;
        const float rx = screen_pos.x - m[2];
        const float ry = screen_pos.y - m[5];
        const Vec2 layout_pt = {
            ( m[4] * rx - m[1] * ry) * inv_det,
            (-m[3] * rx + m[0] * ry) * inv_det,
        };
        *out_local = {
            (layout_pt.x - h.layout_rect.x) / h.world_scale,
            (layout_pt.y - h.layout_rect.y) / h.world_scale,
        };
        return true;
    }
    *out_local = {
        (screen_pos.x - h.visual_rect.x) / h.local_scale.x,
        (screen_pos.y - h.visual_rect.y) / h.local_scale.y,
    };
    return true;
}

bool find_span_hitbox_bounds(const WindowUiState& ui, uint32_t element_id, Rect* out_rect) noexcept {
    if (!out_rect || element_id == 0u || ui.hitboxes.count == 0u) return false;
    if ((ui.span_hitbox_bloom & (1ull << (hash_u32(element_id) & 63u))) == 0u) return false;
    bool found = false;
    float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
    for (uint32_t i = 0u; i < ui.hitboxes.count; ++i) {
        const HitboxEntry& h = ui.hitboxes.data[i];
        if (!h.is_text_span || h.id != element_id) continue;
        const Rect& r = h.layout_rect;
        if (!found) {
            min_x = r.x; min_y = r.y; max_x = r.x + r.w; max_y = r.y + r.h;
            found = true;
        } else {
            if (r.x < min_x) min_x = r.x;
            if (r.y < min_y) min_y = r.y;
            if (r.x + r.w > max_x) max_x = r.x + r.w;
            if (r.y + r.h > max_y) max_y = r.y + r.h;
        }
    }
    if (!found) return false;
    *out_rect = Rect{ min_x, min_y, max_x - min_x, max_y - min_y };
    return true;
}

Rect element_bounds(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui->layout || element_id == 0u) {
        return {};
    }
    if (const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id)) {
        if (ws->is_text_span) {
            Rect span_rect = {};
            return find_span_hitbox_bounds(*ctx->active_ui, element_id, &span_rect) ? span_rect : Rect{};
        }
    }
    bool found = false;
    const Rect b = layout_engine_bounds(ctx->active_ui->layout, element_id, &found);
    if (found) return b;
    Rect span_rect = {};
    if (find_span_hitbox_bounds(*ctx->active_ui, element_id, &span_rect)) return span_rect;
    return {};
}

static bool begin_subtree_cache(uint32_t subtree_id, uint64_t content_hash, bool retain_layout) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || !ctx->active_ui->layout) {
        return true;
    }
    auto& ui = *ctx->active_ui;
    if (subtree_id == 0u && ui.subtree_depth == 0u) return true;
    const bool cache_eligible =
        ctx->theme_depth == 0u &&
        ui.current_layer == nullptr &&
        ui.canvas_depth == 0u &&
        ui.subtree_depth == 0u &&
        (!retain_layout || (!ui.popup_depth && !ui.focus_scope && !ui.modal_scope));

    bool rectangular_ancestors = true;
    if (cache_eligible && !retain_layout) {
        for (const uint32_t idx : std::span(ui.layout->open_stack.data, ui.layout->open_stack.count)) {
            if (ui.layout->nodes.data[idx].nonrect_clip) {
                rectangular_ancestors = false;
                break;
            }
        }
    }

    if (cache_eligible && rectangular_ancestors) {
        SubtreeCacheEntry* entry = subtree_cache_find(ui.subtree_cache, subtree_id);
        if (entry && entry->valid &&
            entry->retain_layout == retain_layout &&
            entry->content_hash == content_hash &&
            entry->theme_epoch == ctx->theme_epoch &&
            entry->font_revision == ctx->atlas.font_revision &&
            (retain_layout ? (entry->text_scale == (ctx->auto_sys_text_scale ? ctx->effective_text_scale : 1.0f) &&
                              entry->layout_direction == ctx->effective_layout_direction)
                           : (entry->atlas_uv_epoch == ctx->atlas.uv_epoch &&
                              entry->pixel_snap == ui.pixel_snap)) &&
            entry->dpi_scale == ui.dpi_scale &&
            entry->viewport_w == ui.viewport_w &&
            entry->viewport_h == ui.viewport_h)
        {
            bool interactive_hot = entry->focus_ids.count && ui.modal_needs_focus;
            if (ui.focus_id && entry->focus_ids.count) {
                for (uint32_t stop : std::span(entry->focus_ids.data, entry->focus_ids.count)) {
                    if (stop == ui.focus_id) { interactive_hot = true; break; }
                }
            }
            if (entry->has_interactive && !retain_layout) {
                const Rect cur_bounds = entry->last_replayed_bounds;
                const Rect expanded = {
                    cur_bounds.x - 2.0f,
                    cur_bounds.y - 2.0f,
                    cur_bounds.w + 4.0f,
                    cur_bounds.h + 4.0f,
                };
                const bool has_wheel = (ui.frame_scroll_delta.x != 0.0f || ui.frame_scroll_delta.y != 0.0f);
                if ((ui.has_pointer && expanded.contains(ui.pointer_pos)) ||
                    (ui.had_pointer && expanded.contains(ui.prev_pointer_pos)) ||
                    (!ui.has_pointer && has_wheel))
                {
                    interactive_hot = true;
                } else {
                    for (uint32_t i = 0; i < entry->hitbox_count; ++i) {
                        const uint32_t hid = entry->hitboxes[i].id;
                        if (hid == 0u) continue;
                        if (hid == ui.active_id || hid == ui.focus_id || hid == ui.right_active_id ||
                            hid == ui.hovered_span_id || hovered(hid)) {
                            interactive_hot = true;
                            break;
                        }
                        if (const WidgetState* hws = state_map_find(&ui.states, hid)) {
                            if (hws->hover_t > 0.001f || hws->press_t > 0.001f ||
                                ((hws->is_scroll_x || hws->is_scroll_y) &&
                                 (std::fabs(hws->scroll_vel.x) > 0.01f || std::fabs(hws->scroll_vel.y) > 0.01f)))
                            {
                                interactive_hot = true;
                                break;
                            }
                        }
                    }
                }
            }
            if (!interactive_hot && a11y_reserve_cached_subtree(ctx, *entry)) {
                if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);
                if (auto* meta = ctx->frame_arena.alloc<SubtreeMeta>()) {
                    *meta = SubtreeMeta{
                        .id = subtree_id,
                        .content_hash = content_hash,
                        .a11y_start = ctx->a11y_count,
                        .a11y_end = ctx->a11y_count,
                        .a11y_before = ctx->a11y_last,
                        .a11y_records = {entry->a11y_nodes, entry->a11y_count},
                        .a11y_strings = entry->a11y_strings,
                        .a11y_string_bytes = entry->a11y_str_len,
                        .a11y_capture_serial = entry->a11y_capture_serial,
                        .replay_bounds = {entry->layout_bounds.data, entry->layout_bounds.count},
                        .retained_bounds = entry->retained_bounds,
                        .retain_layout = retain_layout,
                    };
                    const uint32_t node_idx = layout_open(ui.layout, id_index(subtree_id, 0xCA7Eu));
                    if (node_idx != kLayoutInvalidNode) {
                        entry->last_used_frame = ui.frame_index;
                        LayoutNodeConfig decl = {};
                        decl.width = Sizing::fixed(entry->logical_bounds.w);
                        decl.height = Sizing::fixed(entry->logical_bounds.h);
                        decl.cached_subtree_id = subtree_id;
                        decl.cached_subtree_hit = true;
                        decl.user_data = meta;
                        layout_configure_open(ui.layout, decl);
                        layout_close(ui.layout);
                        a11y_replay_cached_subtree(ctx, meta);
                        for (uint32_t stop : std::span(entry->focus_ids.data, entry->focus_ids.count)) {
                            if (reserve_focus(&ui)) ui.focus_order[ui.focus_count++] = stop;
                            if (WidgetState* ws = state_map_get_or_insert(ui, stop)) {
                                ws->is_focusable = true;
                                ws->focus_scope = ui.modal_scope && focus_scope_contains(ui, ui.modal_scope)
                                    ? ui.modal_scope : ui.focus_scope;
                            }
                        }
                        if (retain_layout) {
                            for (uint32_t i = 0u; i < entry->hitbox_count; ++i) {
                                const uint32_t id = entry->hitboxes[i].id;
                                if (id) state_map_get_or_insert(ui, id);
                            }
                        }
                        return false;
                    }
                }
            }
        }
    }

    // Track nested scopes so their ends cannot close the outer capture.
    ++ui.subtree_depth;
    if (!cache_eligible) return true;
    if (ctx->a11y_defer_build) a11y_materialize_from_layout(ctx);

    SubtreeMeta* meta = ctx->frame_arena.alloc<SubtreeMeta>();
    if (!meta) return true;
    *meta = SubtreeMeta{
        .id = subtree_id,
        .content_hash = content_hash,
        .a11y_start = ctx->a11y_count,
        .a11y_end = ctx->a11y_count,
        .focus_start = ui.focus_count,
        .anim_count_start = ui.active_anim_count,
        .a11y_before = ctx->a11y_last,
        .retain_layout = retain_layout,
    };
    const uint32_t node_idx = layout_open(ui.layout, id_index(subtree_id, 0xCA7Eu));
    if (node_idx == kLayoutInvalidNode) return true;
    LayoutNodeConfig decl = {};
    decl.width = Sizing::fit();
    decl.height = Sizing::fit();
    decl.axis = Axis::Col;
    decl.cached_subtree_id = subtree_id;
    decl.cached_subtree_hit = false;
    decl.user_data = meta;
    layout_configure_open(ui.layout, decl);
    ui.subtree_capture = meta;
    return true;
}

bool begin_cached_subtree(uint32_t id, uint64_t content_hash) noexcept {
    return begin_subtree_cache(id, content_hash, false);
}

bool begin_cached_layout(uint32_t id, uint64_t revision) noexcept {
    return begin_subtree_cache(id, revision, true);
}

void end_cached_subtree() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || ctx->active_ui->subtree_depth == 0u) {
        return;
    }
    auto& ui = *ctx->active_ui;
    if (--ui.subtree_depth != 0u || !ui.subtree_capture) return;
    SubtreeMeta* meta = ui.subtree_capture;
    ui.subtree_capture = nullptr;
    meta->a11y_end = ctx->a11y_count;
    meta->focus_end = ui.focus_count;
    meta->node_end = ui.layout->nodes.count;
    if (ui.active_anim_count > meta->anim_count_start) {
        meta->tainted = true;
    }
    layout_close(ui.layout);
}

void invalidate_cached_subtree(uint32_t subtree_id, Context* ctx_arg) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    const auto clear_ui = [subtree_id](WindowUiState& ui) noexcept {
        if (subtree_id) {
            if (auto* entry = subtree_cache_find(ui.subtree_cache, subtree_id)) entry->valid = false;
        } else {
            const auto& entries = ui.subtree_cache.entries;
            for (auto& entry : std::span(entries.data, entries.count)) entry.valid = false;
        }
    };
    if (ctx->active_ui) clear_ui(*ctx->active_ui);
    if (ctx->headless_ui) clear_ui(*ctx->headless_ui);
    for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
        if (ctx->claimed_windows[i]) clear_ui(ctx->claimed_windows[i]->ui);
    }
}

void push_id(uint32_t scope_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return;
    auto& ui = *ctx->active_ui;
    const uint32_t seed = ui.id_stack_depth > 0u ? ui.id_stack[ui.id_stack_depth - 1u] : 0x811C9DC5u;
    const uint32_t mixed = id_index(seed, scope_id);
    if (ui.id_stack_depth < 32u) {
        ui.id_stack[ui.id_stack_depth++] = mixed;
    } else {
        ++ui.id_stack_overflow;
    }
}

void push_id(Str label) noexcept {
    uint32_t h = 0x811C9DC5u;
    if (label.chars && label.length > 0u) {
        h = fnv1a_32_step(h, label.chars, label.length);
    }
    push_id(h ? h : 1u);
}

void pop_id() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return;
    auto& ui = *ctx->active_ui;
    if (ui.id_stack_overflow > 0u) {
        --ui.id_stack_overflow;
    } else if (ui.id_stack_depth > 0u) {
        --ui.id_stack_depth;
    }
}

uint32_t scoped_id(uint32_t local_id) noexcept {
    const Context* ctx = current_context();
    const uint32_t base = local_id ? local_id : 1u;
    if (!ctx || !ctx->active_ui || ctx->active_ui->id_stack_depth == 0u) {
        return base;
    }
    return id_index(ctx->active_ui->id_stack[ctx->active_ui->id_stack_depth - 1u], base);
}

uint32_t scoped_id(Str label) noexcept {
    uint32_t h = 0x811C9DC5u;
    if (label.chars && label.length > 0u) {
        h = fnv1a_32_step(h, label.chars, label.length);
    }
    return scoped_id(h ? h : 1u);
}

float dpi_scale(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return 1.0f;
    }
    const WindowUiState* ui = ctx->active_ui ? ctx->active_ui : ctx->headless_ui;
    return (ui && std::isfinite(ui->dpi_scale) && ui->dpi_scale > 0.0f) ? ui->dpi_scale : 1.0f;
}

float hairline_px(const Context* ctx_arg) noexcept {
    return 1.0f / dpi_scale(ctx_arg);
}

Vec2 scroll_delta() noexcept {
    const Context* ctx = current_context();
    return (ctx && ctx->in_frame) ? ctx->active_ui->frame_scroll_delta : Vec2{};
}

Vec2 scroll_max(uint32_t element_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return {};
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    if (!ws) {
        return {};
    }
    if (ws->is_virtual_list) {
        return Vec2{0.0f, ws->cold ? static_cast<float>(ws->cold->vscroll_max_y) : 0.0f};
    }
    return ws->scroll_max;
}

Vec2 scroll_overscroll(uint32_t id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return {};
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, id);
    return ws && ws->cold ? ws->cold->scroll_overscroll : Vec2{};
}

Vec2 scroll_offset(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return {};
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    return ws ? ws->scroll_pos : Vec2{};
}

void set_scroll_offset(uint32_t element_id, Vec2 offset, bool stop_momentum) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, element_id)) {
        ws->is_user_element = true;
        ws->scroll_pos = Vec2{
            (ws->scroll_max.x > 0.0f) ? clamp_range(offset.x, 0.0f, ws->scroll_max.x) : ((offset.x > 0.0f) ? offset.x : 0.0f),
            (ws->scroll_max.y > 0.0f) ? clamp_range(offset.y, 0.0f, ws->scroll_max.y) : ((offset.y > 0.0f) ? offset.y : 0.0f),
        };
        ws->scroll_stick_initialized = true;
        ws->scroll_stuck_bottom = (ws->scroll_max.y <= 0.5f) || (ws->scroll_pos.y >= ws->scroll_max.y - 2.0f);
        if (stop_momentum) {
            ws->scroll_vel = {};
        }
        request_redraw(ctx);
    }
}

void scroll_into_view(uint32_t scroll_container_id, uint32_t item_id, float margin_px) noexcept {
    Context* ctx = current_context();
    if (!ctx || scroll_container_id == 0u || item_id == 0u || !std::isfinite(margin_px)) {
        return;
    }
    scroll_rect_into_view(*ctx->active_ui, scroll_container_id, element_bounds(scroll_container_id),
                          element_bounds(item_id), std::max(0.0f, margin_px), false);
}

bool scroll_stuck_to_bottom(uint32_t element_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    if (!ws) {
        return false;
    }
    if (ws->is_virtual_list) {
        return ws->cold ? ws->cold->vlist_stuck_bottom : true;
    }
    return (ws->is_scroll_y || ws->scroll_stick_initialized) ? ws->scroll_stuck_bottom : false;
}

void set_scroll_stuck_to_bottom(uint32_t element_id, bool stuck) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return;
    }
    if (WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, element_id)) {
        ws->is_user_element = true;
        ws->scroll_stick_initialized = true;
        ws->scroll_stuck_bottom = stuck;
        if (stuck) {
            ws->scroll_pos.y = ws->scroll_max.y;
            ws->scroll_vel.y = 0.0f;
        }
        if (WidgetCold* vc = ensure_widget_cold(ws)) {
            vc->vlist_stick_initialized = true;
            vc->vlist_stuck_bottom = stuck;
            if (stuck) {
                vc->vscroll_pos_y = vc->vscroll_max_y;
                vc->vscroll_vel_y = 0.0;
                vc->vlist_pending_scroll = false;
            }
        }
        request_redraw(ctx);
    }
}

} // namespace etch
