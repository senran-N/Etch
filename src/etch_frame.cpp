// Frame composition, F12 HUD, focus scopes, and OS drop injection.

#include "etch_internal.h"

#if defined(__APPLE__) && defined(__MACH__)
#include <CoreFoundation/CoreFoundation.h>
#include <TargetConditionals.h>
#if !TARGET_OS_IPHONE
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#endif

namespace etch {

namespace {
bool capture_subtree_layout(SubtreeCacheEntry& entry, const LayoutEngine* le, std::span<const LayoutNode> nodes,
    const LayoutTextData* text_data, const LayoutWrappedLine* lines, Rect origin, size_t metadata_bytes) noexcept
{
    uint32_t boxes = 0u, texts = 0u;
    size_t text_bytes = 0u;
    for (const LayoutNode& node : nodes) {
        if (node.is_floating || node.is_absolute || layout_position_mode(le, node) != PositionMode::Flow ||
            node.clip_x || node.clip_y || node.has_cached_subtree || node.emit_border || node.emit_image) {
            return false;
        }
        if (node.is_text) {
            const LayoutTextData& td = text_data[node.text_idx];
            if (td.cfg.user_data || td.cfg.is_rich || td.cfg.font_feature_count) return false;
            if (td.wrapped_count == 0u) {
                if (td.text.length > 0u) {
                    ++texts;
                    text_bytes += td.text.length;
                }
            } else {
                texts += td.wrapped_count;
                for (uint32_t i = 0u; i < td.wrapped_count; ++i) {
                    text_bytes += lines[td.wrapped_start + i].line.length;
                }
            }
        } else if (node.emit_custom) {
            const auto* extra = static_cast<const BoxExtra*>(node.cfg.user_data);
            if (extra->kind != CustomCmdKind::Box || extra->layer || extra->has_cold_visual ||
                extra->is_canvas || extra->is_virtual_list ||
                extra->keyboard_focus_ring || extra->focusable ||
                (extra->cold && (extra->cold->draw_head || extra->cold->fg_draw_head ||
                                 extra->cold->code_editor || extra->cold->text_input))) {
                return false;
            }
            ++boxes;
        }
    }
    const size_t bytes = metadata_bytes + text_bytes + size_t(boxes) * sizeof(CachedSubtreeBox) +
        size_t(texts) * sizeof(CachedSubtreeText) + (size_t(boxes) + texts) * sizeof(CachedSubtreePaint);
    const uint32_t blocks = (boxes + texts + kCachedPaintBlockItems - 1u) / kCachedPaintBlockItems;
    if (bytes > kCachedLayoutMaxBytes ||
        !entry.paint.reserve(boxes + texts, boxes + texts) || !entry.box_paint.reserve(boxes, boxes) ||
        !entry.text_paint.reserve(texts, texts) ||
        !entry.paint_text.reserve(static_cast<uint32_t>(text_bytes), static_cast<uint32_t>(text_bytes)) ||
        !entry.paint_blocks.reserve(blocks, blocks)) {
        return false;
    }
    entry.paint.clear();
    entry.paint_blocks.clear();
    entry.box_paint.clear();
    entry.text_paint.clear();
    entry.paint_text.clear();
    // Flow nodes are appended in paint order. Capture the solved lines before viewport text culling.
    for (const LayoutNode& node : nodes) {
        const Rect local{node.bounds.x - origin.x, node.bounds.y - origin.y, node.bounds.w, node.bounds.h};
        if (node.is_text) {
            const LayoutTextData& td = text_data[node.text_idx];
            LayoutTextConfig text_config = td.cfg;
            text_config.font_features = nullptr;
            const auto push_line = [&](const LayoutWrappedLine& line, uint32_t li) noexcept {
                if (!line.line.length) return;
                Rect bounds = layout_wrapped_line_bounds(node, td.cfg.align_x, line, li);
                bounds.x -= origin.x;
                bounds.y -= origin.y;
                entry.paint.data[entry.paint.count++] = {
                    .bounds = bounds,
                    .payload_index = entry.text_paint.count,
                    .is_text = true,
                };
                entry.text_paint.data[entry.text_paint.count++] = {
                    .config = text_config,
                    .id = node.id,
                    .offset = entry.paint_text.count,
                    .length = line.line.length,
                    .max_width = line.max_width,
                    .truncated = line.truncated,
                };
                std::memcpy(entry.paint_text.data + entry.paint_text.count, line.line.chars, line.line.length);
                entry.paint_text.count += line.line.length;
            };
            if (td.wrapped_count == 0u) {
                if (td.text.length > 0u) {
                    const LayoutWrappedLine single{
                        .line = td.text,
                        .width = td.cfg.wrap ? node.width : std::min(td.preferred.x, node.width),
                        .height = node.height,
                        .max_width = node.width,
                        .truncated = false,
                    };
                    push_line(single, 0u);
                }
            } else {
                for (uint32_t i = 0u; i < td.wrapped_count; ++i) {
                    push_line(lines[td.wrapped_start + i], i);
                }
            }
        } else if (node.emit_custom) {
            const auto& extra = *static_cast<const BoxExtra*>(node.cfg.user_data);
            entry.paint.data[entry.paint.count++] = {.bounds = local, .payload_index = entry.box_paint.count};
            entry.box_paint.data[entry.box_paint.count++] = {
                .id = extra.id,
                // Capture resting endpoints, not this frame's transient wash.
                .background = extra.retain_hover && extra.cold ? extra.cold->desc.background : extra.background,
                .border_color = extra.retain_hover && extra.cold ? extra.cold->desc.border_color : extra.border_color,
                .hover_background = (extra.retain_hover && extra.cold) ? extra.cold->hover_background : Color{},
                .hover_border_color = (extra.retain_hover && extra.cold) ? extra.cold->hover_border_color : Color{},
                .transition = extra.retain_hover && extra.cold ? extra.cold->desc.transition : SpringSpec::snappy(),
                .radius = extra.radius,
                .border_width = extra.border_width,
                .border_align = extra.border_align,
                .blend_mode = extra.blend_mode,
                .continuous_corners = extra.continuous_corners,
            };
        }
    }
    for (uint32_t base = 0u; base < entry.paint.count; base += kCachedPaintBlockItems) {
        const uint32_t end = std::min(base + kCachedPaintBlockItems, entry.paint.count);
        Rect bounds = entry.paint.data[base].bounds;
        for (uint32_t i = base; i < end; ++i) {
            const auto& paint = entry.paint.data[i];
            Rect rect = paint.bounds;
            if (!paint.is_text) {
                const auto& box = entry.box_paint.data[paint.payload_index];
                const float pad = 3.0f / entry.dpi_scale +
                    (box.border_align == BorderAlign::Inside ? 0.0f : box.border_width);
                rect = {rect.x - pad, rect.y - pad, rect.w + 2.0f * pad, rect.h + 2.0f * pad};
            }
            const float right = std::max(bounds.x + bounds.w, rect.x + rect.w);
            const float bottom = std::max(bounds.y + bounds.h, rect.y + rect.h);
            bounds.x = std::min(bounds.x, rect.x);
            bounds.y = std::min(bounds.y, rect.y);
            bounds.w = right - bounds.x;
            bounds.h = bottom - bounds.y;
        }
        entry.paint_blocks.data[entry.paint_blocks.count++] = bounds;
    }
    return true;
}

void replay_subtree_layout(Context* ctx, const SubtreeCacheEntry& entry, Rect origin,
    const ClipEntry& clip, float dpi, const SubtreeMeta& meta) noexcept
{
    if (clip.rect.is_empty()) return;
    const auto emit = [&](const CachedSubtreePaint& paint) noexcept {
        const Rect bounds{paint.bounds.x + origin.x, paint.bounds.y + origin.y, paint.bounds.w, paint.bounds.h};
        if (paint.is_text) {
            if (meta.replay_clipped_parent && !layout_rects_overlap(bounds, meta.replay_clip)) {
                return;
            }
            const auto& typed = entry.text_paint.data[paint.payload_index];
            const LayoutCmd text_cmd{
                .kind = LayoutCmdKind::Text,
                .id = typed.id,
                .bounds = bounds,
                .text = {entry.paint_text.data + typed.offset, typed.length, false},
                .text_cfg = typed.config,
                .text_max_width = typed.max_width,
                .text_truncated = typed.truncated,
            };
            emit_text_command(ctx, &text_cmd, clip, dpi);
        } else {
            const auto& typed = entry.box_paint.data[paint.payload_index];
            Rect box{bounds.x * dpi, bounds.y * dpi, bounds.w * dpi, bounds.h * dpi};
            if (ctx->active_ui->pixel_snap) box = snap_pixel_rect(box);
            const float pad = 2.0f + (typed.border_align == BorderAlign::Inside ? 0.0f :
                std::max(0.0f, typed.border_width * dpi));
            const Rect extent{box.x - pad, box.y - pad, box.w + 2.0f * pad, box.h + 2.0f * pad};
            if (!extent.intersects(clip.rect)) return;
            BoxExtra extra = {};
            extra.id = typed.id;
            extra.background = typed.background;
            extra.border_color = typed.border_color;
            extra.radius = typed.radius;
            extra.border_width = typed.border_width;
            extra.border_align = typed.border_align;
            extra.blend_mode = typed.blend_mode;
            extra.continuous_corners = typed.continuous_corners;
            if (typed.hover_background.a || typed.hover_border_color.a) {
                auto& ui = *ctx->active_ui;
                if (auto* ws = state_map_get_or_insert(ui, typed.id)) {
                    const auto t = sample_feedback(ctx, *ws, typed.transition);
                    if (typed.hover_background.a)
                        extra.background = Color::lerp_oklab(typed.background, typed.hover_background, t.hover);
                    if (typed.hover_border_color.a)
                        extra.border_color = Color::lerp_oklab(typed.border_color, typed.hover_border_color, t.hover);
                }
            }
            emit_box_background_and_shadow(ctx, &extra, box, clip, dpi);
        }
    };
    const Rect logical_clip{clip.rect.x / dpi, clip.rect.y / dpi, clip.rect.w / dpi, clip.rect.h / dpi};
    for (uint32_t i = 0u; i < entry.paint_blocks.count; ++i) {
        Rect block = entry.paint_blocks.data[i];
        block.x += origin.x;
        block.y += origin.y;
        if (meta.replay_clipped_parent &&
            !layout_rects_overlap(block, meta.replay_clip) &&
            !layout_rects_overlap(block, logical_clip)) {
            continue;
        }
        const uint32_t first = i * kCachedPaintBlockItems;
        const uint32_t end = std::min(first + kCachedPaintBlockItems, entry.paint.count);
        for (uint32_t j = first; j < end; ++j) emit(entry.paint.data[j]);
    }
}

bool index_cached_hitboxes(SubtreeCacheEntry& entry) noexcept {
    auto& blocks = entry.hitbox_blocks;
    auto& ids = entry.hitbox_ids;
    blocks.clear();
    ids.clear();
    const uint32_t block_count = (entry.hitbox_count + kCachedPaintBlockItems - 1u) / kCachedPaintBlockItems;
    if (!blocks.reserve(block_count, block_count) ||
        !ids.reserve(entry.hitbox_count, entry.hitbox_count)) return false;
    for (uint32_t base = 0u; base < entry.hitbox_count; base += kCachedPaintBlockItems) {
        const uint32_t end = std::min(base + kCachedPaintBlockItems, entry.hitbox_count);
        Rect bounds = entry.hitboxes[base].visual_rect;
        for (uint32_t i = base; i < end; ++i) {
            const auto& hitbox = entry.hitboxes[i];
            const Rect r = hitbox.visual_rect;
            const float right = std::max(bounds.x + bounds.w, r.x + r.w);
            const float bottom = std::max(bounds.y + bounds.h, r.y + r.h);
            bounds.x = std::min(bounds.x, r.x);
            bounds.y = std::min(bounds.y, r.y);
            bounds.w = right - bounds.x;
            bounds.h = bottom - bounds.y;
            if (hitbox.id) ids.data[ids.count++] = i;
        }
        blocks.data[blocks.count++] = bounds;
    }
    if (ids.count > 1u) {
        std::sort(ids.data, ids.data + ids.count, [&](uint32_t a, uint32_t b) noexcept {
            const uint32_t aid = entry.hitboxes[a].id, bid = entry.hitboxes[b].id;
            return aid == bid ? a > b : aid < bid;
        });
    }
    return true;
}

bool replay_cached_hitboxes(Context* ctx, const SubtreeCacheEntry& entry,
    CachedHitboxRange range, uint32_t outer_parent) noexcept
{
    if (!entry.hitbox_count) return true;
    auto& ui = *ctx->active_ui;
    if (!ui.cached_hitbox_ranges.reserve(ui.cached_hitbox_ranges.count + 1u)) return false;
    const size_t mark = ctx->frame_arena.mark();
    auto* indices = ctx->frame_arena.alloc_uninit<uint32_t>(entry.hitbox_count);
    if (!indices) return false;
    std::fill_n(indices, entry.hitbox_count, UINT32_MAX);
    const uint32_t first_hitbox = ui.hitboxes.count;
    for (uint32_t block = 0u; block < entry.hitbox_blocks.count; ++block) {
        Rect bounds = entry.hitbox_blocks.data[block];
        bounds.x += range.shift.x;
        bounds.y += range.shift.y;
        if (!bounds.intersects(range.clip)) continue;
        const uint32_t first = block * kCachedPaintBlockItems;
        const uint32_t end = std::min(first + kCachedPaintBlockItems, entry.hitbox_count);
        for (uint32_t i = first; i < end; ++i) {
            if (indices[i] != UINT32_MAX) continue;
            Rect visible = entry.hitboxes[i].visual_rect;
            visible.x += range.shift.x;
            visible.y += range.shift.y;
            if (!visible.intersects(range.clip)) continue;
            uint32_t head = UINT32_MAX;
            uint32_t cursor = i;
            while (cursor != UINT32_MAX && indices[cursor] == UINT32_MAX) {
                indices[cursor] = head;
                head = cursor;
                cursor = entry.hitboxes[cursor].parent_idx;
            }
            uint32_t parent = cursor == UINT32_MAX ? outer_parent : indices[cursor];
            while (head != UINT32_MAX) {
                HitboxEntry h = translated_cached_hitbox(entry.hitboxes[head], range);
                h.parent_idx = parent;
                h.paint_order = ui.hitboxes.count;
                h.visible_rect = rect_intersect(h.visual_rect, range.clip);
                if (!ui.hitboxes.push(h)) {
                    ui.hitboxes.count = first_hitbox;
                    ctx->frame_arena.rewind(mark);
                    return false;
                }
                if (h.is_text_span && h.id != 0u) {
                    ui.span_hitbox_bloom |= (1ull << (hash_u32(h.id) & 63u));
                }
                parent = h.paint_order;
                const uint32_t next = indices[head];
                indices[head] = parent;
                head = next;
            }
        }
    }
    range.end_paint_order = ui.hitboxes.count;
    ui.cached_hitbox_ranges.data[ui.cached_hitbox_ranges.count++] = range;
    ctx->frame_arena.rewind(mark);
    return true;
}

bool locale_is_rtl(const char* locale) noexcept {
    if (!locale || locale[0] == '\0') return false;
    auto to_lower = [](char c) noexcept -> char {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
    };
    auto eq4 = [](const char* s, const char* lit) noexcept -> bool {
        return s[0] == lit[0] && s[1] == lit[1] && s[2] == lit[2] && s[3] == lit[3];
    };
    char lang[8] = {};
    uint32_t lang_len = 0u;
    uint32_t pos = 0u;
    while (locale[pos] != '\0' && locale[pos] != '-' && locale[pos] != '_' &&
           locale[pos] != '.' && locale[pos] != '@')
    {
        if (lang_len < 7u) lang[lang_len++] = to_lower(locale[pos]);
        ++pos;
    }
    lang[lang_len] = '\0';
    // Leading 1-char BCP-47 singleton/private-use tag (e.g. "x-arab") carries no language or script subtags.
    if (pos <= 1u) return false;

    while (locale[pos] == '-' || locale[pos] == '_') {
        ++pos;
        const uint32_t start = pos;
        char sub[8] = {};
        uint32_t sub_len = 0u;
        bool all_alpha = true;
        while (locale[pos] != '\0' && locale[pos] != '-' && locale[pos] != '_' &&
               locale[pos] != '.' && locale[pos] != '@')
        {
            const char lc = to_lower(locale[pos]);
            if (lc < 'a' || lc > 'z') all_alpha = false;
            if (sub_len < 7u) sub[sub_len++] = lc;
            ++pos;
        }
        const uint32_t raw_len = pos - start;
        if (raw_len <= 1u) {
            // BCP-47 extension or private-use singleton (e.g. 'x', 'u', 't'): no script subtags follow.
            break;
        }
        if (raw_len == 4u && all_alpha) {
            if (eq4(sub, "arab") || eq4(sub, "hebr") || eq4(sub, "syrc") || eq4(sub, "thaa") ||
                eq4(sub, "nkoo") || eq4(sub, "adlm") || eq4(sub, "mend") || eq4(sub, "rohg"))
            {
                return true;
            }
            if (eq4(sub, "latn") || eq4(sub, "cyrl") || eq4(sub, "grek") || eq4(sub, "deva") ||
                eq4(sub, "hans") || eq4(sub, "hant") || eq4(sub, "kana") || eq4(sub, "hang") ||
                eq4(sub, "armn") || eq4(sub, "geor"))
            {
                return false;
            }
            break;
        }
    }

    if (lang_len != 2u) return false;
    return (lang[0] == 'a' && lang[1] == 'r') ||
           (lang[0] == 'h' && lang[1] == 'e') ||
           (lang[0] == 'i' && lang[1] == 'w') ||
           (lang[0] == 'f' && lang[1] == 'a') ||
           (lang[0] == 'u' && lang[1] == 'r') ||
           (lang[0] == 'y' && lang[1] == 'i') ||
           (lang[0] == 'p' && lang[1] == 's') ||
           (lang[0] == 's' && lang[1] == 'd') ||
           (lang[0] == 'u' && lang[1] == 'g') ||
           (lang[0] == 'd' && lang[1] == 'v') ||
           (lang[0] == 'k' && lang[1] == 'u');
}

#if defined(_WIN32)
float query_win32_text_scale() noexcept {
    using RegGetValueWFn = LONG(WINAPI*)(HKEY, LPCWSTR, LPCWSTR, DWORD, LPDWORD, PVOID, LPDWORD);
    static RegGetValueWFn fn = nullptr;
    static bool resolved = false;
    if (!resolved) {
        resolved = true;
        HMODULE mod = GetModuleHandleW(L"advapi32.dll");
        if (!mod) mod = LoadLibraryW(L"advapi32.dll");
        if (mod) {
            fn = reinterpret_cast<RegGetValueWFn>(reinterpret_cast<void*>(GetProcAddress(mod, "RegGetValueW")));
        }
    }
    if (!fn) return 1.0f;
    static constexpr DWORD kRrfRtRegDword = 0x00000010u;
    DWORD val = 100u;
    DWORD size = static_cast<DWORD>(sizeof(val));
    const LONG st = fn(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Accessibility",
        L"TextScaleFactor",
        kRrfRtRegDword,
        nullptr,
        &val,
        &size);
    if (st == ERROR_SUCCESS && val >= 100u && val <= 225u) {
        return static_cast<float>(val) / 100.0f;
    }
    return 1.0f;
}
#endif
} // namespace

void end_frame(Context* ctx_arg) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->layout) {
        return;
    }
    ctx->theme_depth = 0u;
    ctx->theme_overflow = 0u;
    ctx->active_ui->id_stack_depth = 0u;
    ctx->active_ui->id_stack_overflow = 0u;
    ctx->active_ui->sel_group_depth = 0u;
    ctx->active_ui->sel_group_overflow = 0u;

    while (ctx->active_ui->subtree_depth) end_cached_subtree();
    while (ctx->active_ui->collapsible_depth) end_collapsible();
    while (ctx->active_ui->collapse_depth) end_collapse();
    while (ctx->active_ui->tree_depth) end_tree_node();
    const float dpi = ctx->active_ui->dpi_scale;
    const Rect root_clip = {
        0.0f,
        0.0f,
        static_cast<float>(ctx->active_ui->viewport_w),
        static_cast<float>(ctx->active_ui->viewport_h),
    };

    ClipStack clip_stack = {};
    clip_stack.entries[0] = ClipEntry{ .rect = root_clip, .radius = 0.0f };
    clip_stack.depth = 1u;

    LayoutEngine* le = ctx->active_ui->layout;
    const std::span<const LayoutCmd> cmds = layout_end(le);

    // Resolve bounds before walking commands: floating descendants can render before ancestors.
    if (ctx->active_ui->has_any_layer) {
        for (size_t i = 0; i < cmds.size(); ++i) {
            const LayoutCmd& cmd = cmds[i];
            if (cmd.kind == LayoutCmdKind::Custom) {
                auto* extra = static_cast<BoxExtra*>(cmd.custom_data);
                if (extra && extra->cold) extra->cold->layout_rect_logical = cmd.bounds;
            }
        }
    }
    bool corrected_heights = false;
    for (auto* rec = ctx->active_ui->active_vlists; rec; rec = rec->next) {
        // Lock variable row heights while actively dragging this list's vertical scrollbar thumb to prevent thumb jitter.
        if (ctx->active_ui->active_id == id_index(rec->list_id, kScrollbarYTag)) continue;
        auto* cache = find_vlist(ctx->active_ui, rec->list_id);
        const LayoutNode* list = layout_engine_find_completed_node(le, rec->list_id);
        if (!cache || !list) continue;
        uint32_t count = rec->end_index - rec->first_index;
        if (count > list->child_count) count = list->child_count;
        uint32_t ci = list->first_child;
        for (uint32_t i = 0; i < count && ci != kLayoutInvalidNode; ++i, ci = le->nodes.data[ci].next_sibling) {
            const float h = le->nodes.data[ci].height;
            if (std::isfinite(h) && h >= 1 && std::fabs(h - vlist_height(cache, rec->first_index + i)) > .25f) {
                update_vlist_height(ctx, cache, rec->first_index + i, clamp_range(h, 1, 16384));
                corrected_heights = true;
            }
        }
    }
    if (corrected_heights) request_redraw(ctx);

    if (ctx->active_ui->active_id) {
        auto* ws = state_map_find(&ctx->active_ui->states, ctx->active_ui->active_id);
        if (ws && ws->is_selectable_text && (ws->pressed_this_frame || ws->pressed_down)) update_selectable_text_pointer(ctx, ws, cmds);
    }
    handle_selection_group_keys(ctx);

    ctx->active_ui->hitboxes.clear();
    ctx->active_ui->span_hitbox_bloom = 0u;
    ctx->active_ui->cached_hitbox_ranges.clear();
    ctx->active_ui->geometry_index.clear();
    ctx->active_ui->geometry_scan_budget = UINT32_MAX;
    const uint32_t node_count = le->nodes.count;
    ctx->active_ui->active_node_to_hitbox = node_count ? ctx->frame_arena.alloc_uninit<uint32_t>(node_count) : nullptr;
    ctx->active_ui->active_node_to_hitbox_count = ctx->active_ui->active_node_to_hitbox ? node_count : 0u;
    if (ctx->active_ui->active_node_to_hitbox) {
        std::memset(ctx->active_ui->active_node_to_hitbox, 0xFF, size_t(node_count) * sizeof(uint32_t));
    }

    struct ActiveSubtreeCap {
        uint32_t id = 0;
        SubtreeMeta* meta = nullptr;
        uint32_t prim_start = 0;
        uint32_t batch_start = 0;
        uint32_t hitbox_start = 0;
        uint32_t blur_start = 0;
        uint32_t clip_shape_start = 0;
        uint32_t grad_stop_start = 0;
        uint32_t filter_group_start = 0;
        bool had_layer = false;
        bool viewport_clip_only = false;
        SubtreeRenderCapture render_capture = {};
    };
    ActiveSubtreeCap cap_stack[16] = {};
    uint32_t cap_depth = 0u;
    auto& subtree_cache = ctx->active_ui->subtree_cache;

    for (size_t i = 0; i < cmds.size(); ++i) {
        const LayoutCmd* cmd = &cmds[i];
        const ClipEntry& cur_clip = clip_stack.entries[clip_stack.depth - 1u];
        ctx->render_clip_index = cur_clip.indexed ? cur_clip.shape : 0;
        ctx->render_clip_shape = cur_clip.shape;
        ctx->render_clip_depth = clip_stack.depth + clip_stack.overflow;
        const Rect raw_box_px = {
            .x = cmd->bounds.x * dpi,
            .y = cmd->bounds.y * dpi,
            .w = cmd->bounds.w * dpi,
            .h = cmd->bounds.h * dpi,
        };

        ctx->active_render_layer = nullptr;
        switch (cmd->kind) {
            case LayoutCmdKind::Custom:
            case LayoutCmdKind::Border:
            case LayoutCmdKind::ScissorStart: {
                const auto* extra = static_cast<const BoxExtra*>(cmd->user_data);
                if (extra) ctx->active_render_layer = extra->layer;
                break;
            }
            case LayoutCmdKind::Text:
                if (cmd->user_data) {
                    ctx->active_render_layer = cmd->text_cfg.is_rich
                        ? static_cast<const RichTextExtra*>(cmd->user_data)->layer
                        : static_cast<const SelectableTextExtra*>(cmd->user_data)->layer;
                }
                break;
            case LayoutCmdKind::Image: {
                const auto* extra = static_cast<const ImageExtra*>(cmd->custom_data);
                if (extra) ctx->active_render_layer = extra->layer;
                break;
            }
            default: break;
        }
        if (ctx->active_render_layer) {
            resolve_layer_chain(ctx, ctx->active_render_layer, dpi);
            for (uint32_t ci = 0u; ci < cap_depth; ++ci) {
                cap_stack[ci].had_layer = true;
            }
        }
        if (cmd->kind == LayoutCmdKind::ScissorEnd) {
            if (ctx->active_filter_group && clip_stack.overflow == 0u && clip_stack.depth <= ctx->active_filter_group->ancestor_clip_depth) {
                finalize_filter_group(ctx);
            }
        } else if (cmd->kind != LayoutCmdKind::ScissorStart &&
                   cmd->kind != LayoutCmdKind::SubtreeBegin &&
                   cmd->kind != LayoutCmdKind::SubtreeEnd &&
                   cmd->kind != LayoutCmdKind::SubtreeReplay)
        {
            const VisualLayerNode* cmd_blur_root = ctx->active_render_layer ? ctx->active_render_layer->resolved_blur_root : nullptr;
            if (ctx->active_filter_group && ctx->active_filter_group->blur_root != cmd_blur_root) {
                finalize_filter_group(ctx);
            }
            if (cmd_blur_root && !ctx->active_filter_group) {
                begin_filter_group(ctx, cmd_blur_root, cur_clip, clip_stack.depth + clip_stack.overflow);
            }
        }
        const Rect box_px = ctx->active_ui->pixel_snap && !ctx->active_render_layer && cmd->kind != LayoutCmdKind::Text ? snap_pixel_rect(raw_box_px) : raw_box_px;
        switch (cmd->kind) {
            case LayoutCmdKind::SubtreeBegin: {
                if (cap_depth < 16u) {
                    cap_stack[cap_depth++] = ActiveSubtreeCap{
                        .id = cmd->id,
                        .meta = static_cast<SubtreeMeta*>(cmd->user_data),
                        .prim_start = ctx->prim_count,
                        .batch_start = ctx->batch_count ? ctx->batch_count - 1u : 0u,
                        .hitbox_start = ctx->active_ui->hitboxes.count,
                        .blur_start = ctx->blur_split_count,
                        .clip_shape_start = ctx->clip_shape_count,
                        .grad_stop_start = ctx->grad_stop_count,
                        .filter_group_start = ctx->filter_group_count,
                        .viewport_clip_only = clip_stack.depth == 1u,
                        .render_capture = {.outer_clip = cur_clip.rect},
                    };
                    if (!cap_stack[cap_depth - 1u].meta->retain_layout) {
                        ctx->subtree_render_capture = &cap_stack[cap_depth - 1u].render_capture;
                    }
                }
                break;
            }
            case LayoutCmdKind::SubtreeEnd: {
                if (cap_depth == 0u) break;
                ActiveSubtreeCap cap = cap_stack[--cap_depth];
                ctx->subtree_render_capture = cap_depth && !cap_stack[cap_depth - 1u].meta->retain_layout
                    ? &cap_stack[cap_depth - 1u].render_capture : nullptr;
                SubtreeMeta* meta = cap.meta;
                const bool retain_layout = meta && meta->retain_layout;
                bool tainted = !meta || meta->tainted ||
                    ctx->blur_split_count != cap.blur_start ||
                    ctx->clip_shape_count != cap.clip_shape_start ||
                    ctx->grad_stop_count != cap.grad_stop_start ||
                    ctx->filter_group_count != cap.filter_group_start ||
                    ctx->active_filter_group != nullptr ||
                    cap.had_layer || cap.render_capture.incomplete ||
                    (!retain_layout && cur_clip.shape != 0u);
                const Rect outer_clip = cap.render_capture.outer_clip;
                const uint32_t p_end = ctx->prim_count;
                bool has_prim_textures = false;
                uint8_t prim_aux_union = 0u;
                if (!tainted && !retain_layout && p_end > cap.prim_start) {
                    for (uint32_t bi = cap.batch_start; bi < ctx->batch_count; ++bi) {
                        const DrawBatch& batch = ctx->batches[bi];
                        if (batch.first_prim >= p_end) break;
                        if (batch.prim_count && batch.first_prim + batch.prim_count > cap.prim_start && (batch.is_punch_hole || batch.mask_tex)) {
                            tainted = true;
                            break;
                        }
                    }
                    for (uint32_t pi = cap.prim_start; !tainted && pi < p_end; ++pi) {
                        const Prim& p = ctx->prims[pi];
                        const PrimKind pk = static_cast<PrimKind>(p.style.x & 0xFu);
                        cap.viewport_clip_only = cap.viewport_clip_only &&
                            p.clip.x == outer_clip.x && p.clip.y == outer_clip.y &&
                            p.clip.z == outer_clip.x + outer_clip.w && p.clip.w == outer_clip.y + outer_clip.h &&
                            ((pk != PrimKind::Glyph && pk != PrimKind::SlugGlyph && pk != PrimKind::Texture) ||
                             (p.style.x & (uint32_t(PrimFlag_TextClip) << 4)) == 0u);
                        if (pk == PrimKind::BlurGlass || pk == PrimKind::LayerBlur ||
                            pk == PrimKind::PunchHole || pk == PrimKind::SlugFill ||
                            pk == PrimKind::BezierWire || pk == PrimKind::CanvasGrid ||
                            (p.style.x & (1u << 18)) != 0u)
                        {
                            tainted = true;
                            break;
                        }
                        has_prim_textures |= ((p.style.x >> 10u) & 0xFu) != 0u;
                        prim_aux_union |= ctx->prim_aux_flags[pi];
                    }
                }
                if (!tainted && !retain_layout && !cap.viewport_clip_only) {
                    tainted = cap.render_capture.clipped;
                    for (uint32_t k = cmd->node_idx + 1u; !tainted && k < meta->node_end; ++k) {
                        const Rect box = le->nodes.data[k].bounds;
                        tainted = !box.is_empty() && (box.x * dpi < outer_clip.x || box.y * dpi < outer_clip.y ||
                            (box.x + box.w) * dpi > outer_clip.x + outer_clip.w ||
                            (box.y + box.h) * dpi > outer_clip.y + outer_clip.h);
                    }
                }
                if (tainted) {
                    if (SubtreeCacheEntry* existing = subtree_cache_find(subtree_cache, cap.id)) {
                        existing->valid = false;
                    }
                    break;
                }
                SubtreeCacheEntry* entry = subtree_cache_get_or_create(subtree_cache, cap.id);
                if (!entry) break;
                // A subtree selected during declaration borrows the cache entry's storage for this frame.
                if (entry->last_used_frame == ctx->active_ui->frame_index) break;
                entry->valid = false;
                subtree_cache_unaccount(subtree_cache, *entry);
                const uint32_t first_node = cmd->node_idx + 1u;
                const uint32_t hb_end = ctx->active_ui->hitboxes.count;
                const uint32_t hb_cnt = hb_end - cap.hitbox_start;
                const uint32_t a_start = meta->a11y_start;
                const uint32_t a_end = meta->a11y_end;
                const uint32_t a_cnt = a_end - a_start;
                auto* before = static_cast<A11yBuild*>(meta->a11y_before);
                const A11yBuild* a_first = before ? before->next : ctx->a11y_first;
                size_t total_str = 0u;
                bool unsupported_semantics = false;
                for (auto* b = a_first; b && b->index < a_end; b = b->next) {
                    if (b->index < a_start) continue;
                    total_str += size_t(b->node.label.length) + size_t(b->node.value_text.length) + 2u;
                    unsupported_semantics |= b->has_explicit_bounds ||
                        (b->node.role != A11yRole::Group && b->node.role != A11yRole::StaticText);
                    if (retain_layout && ctx->a11y_has_patches) {
                        const auto* indexed = a11y_index(ctx, b->node.id);
                        unsupported_semantics |= indexed && indexed->patches;
                    }
                }
                if (retain_layout) {
                    entry->retain_layout = true;
                    entry->last_used_frame = ctx->active_ui->frame_index;
                    entry->dpi_scale = dpi;
                    const auto& wrapper = le->nodes.data[cmd->node_idx];
                    const size_t metadata_bytes = size_t(meta->node_end - first_node) * sizeof(LayoutBoundsEntry) +
                        size_t(hb_cnt) * sizeof(HitboxEntry) + size_t(a_cnt) * sizeof(CachedA11yRecord) + total_str;
                    if (wrapper.emit_custom || wrapper.emit_border || wrapper.emit_image || wrapper.clip_x || wrapper.clip_y ||
                        unsupported_semantics || ctx->frame_arena.peak_offset == ctx->frame_arena.capacity ||
                        !capture_subtree_layout(*entry, le,
                        {le->nodes.data + first_node, meta->node_end - first_node},
                        le->text_data.data, le->wrapped_lines.data, cmd->bounds, metadata_bytes)) {
                        subtree_cache_evict(subtree_cache, *entry);
                        break;
                    }
                    std::free(entry->prims);
                    entry->prims = nullptr;
                    entry->prim_cap = 0u;
                } else if (entry->retain_layout) {
                    entry->paint.destroy();
                    entry->paint_blocks.destroy();
                    entry->box_paint.destroy();
                    entry->text_paint.destroy();
                    entry->paint_text.destroy();
                    entry->hitbox_blocks.destroy();
                    entry->hitbox_ids.destroy();
                    entry->retain_layout = false;
                }
                // Capture declaration order, not paint order: text links may own many hitboxes.
                auto& stops = entry->focus_ids;
                const uint32_t stop_count = meta->focus_end - meta->focus_start;
                if (!stops.reserve(stop_count, 4u)) {
                    subtree_cache_evict(subtree_cache, *entry);
                    break;
                }
                stops.count = stop_count;
                if (stop_count) std::memcpy(stops.data, ctx->active_ui->focus_order + meta->focus_start,
                                            size_t(stop_count) * sizeof(uint32_t));
                auto& bounds = entry->layout_bounds;
                bounds.clear();
                const uint32_t bounds_count = meta->node_end - first_node;
                if (!bounds.reserve(bounds_count, bounds_count)) {
                    subtree_cache_evict(subtree_cache, *entry);
                    break;
                }
                for (uint32_t k = first_node; k < meta->node_end; ++k) {
                    const LayoutNode& child = le->nodes.data[k];
                    bounds.data[bounds.count++] = LayoutBoundsEntry{
                        .id = child.id,
                        .bounds = {child.bounds.x - cmd->bounds.x, child.bounds.y - cmd->bounds.y,
                                   child.bounds.w, child.bounds.h},
                        .content_size = layout_content_size(le, child),
                        .has_scroll = (child.clip_x || child.clip_y),
                        .is_replayed = true,
                        .is_passive_container = layout_node_is_passive_container(le, child),
                    };
                }
                if (!subtree_cache_publish_bounds(*entry, retain_layout)) {
                    subtree_cache_evict(subtree_cache, *entry);
                    break;
                }
                const uint32_t p_cnt = retain_layout ? 0u : p_end - cap.prim_start;
                if (p_cnt > entry->prim_cap) {
                    auto* fresh = static_cast<Prim*>(std::realloc(entry->prims, size_t(p_cnt) * (sizeof(Prim) + sizeof(uint8_t))));
                    if (!fresh) { subtree_cache_evict(subtree_cache, *entry); break; }
                    entry->prims = fresh;
                    entry->prim_cap = p_cnt;
                }
                if (p_cnt) {
                    std::memcpy(entry->prims, ctx->prims + cap.prim_start, size_t(p_cnt) * sizeof(Prim));
                    std::memcpy(entry->prim_flags(), ctx->prim_aux_flags + cap.prim_start, p_cnt);
                }
                if (has_prim_textures) {
                    auto& textures = entry->prim_textures;
                    if (!textures.reserve(p_cnt, p_cnt)) {
                        subtree_cache_evict(subtree_cache, *entry);
                        break;
                    }
                    textures.count = p_cnt;
                    uint32_t bi = cap.batch_start;
                    for (uint32_t k = 0u; k < p_cnt; ++k) {
                        const uint32_t pi = cap.prim_start + k;
                        while (bi < ctx->batch_count && pi >= ctx->batches[bi].first_prim + ctx->batches[bi].prim_count) ++bi;
                        const uint32_t tex_slot = (entry->prims[k].style.x >> 10u) & 0xFu;
                        textures.data[k] = (tex_slot && bi < ctx->batch_count && tex_slot <= ctx->batches[bi].ext_count)
                            ? ctx->batches[bi].ext_textures[tex_slot - 1u] : nullptr;
                    }
                } else {
                    entry->prim_textures.destroy();
                }
                entry->prim_count = p_cnt;
                entry->copy_root_prims = cap.viewport_clip_only && !has_prim_textures && !(prim_aux_union & kPrimAuxBlendMask);
                entry->pixel_snap = ctx->active_ui->pixel_snap;

                if (hb_cnt > entry->hitbox_cap) {
                    auto* fresh = static_cast<HitboxEntry*>(std::realloc(entry->hitboxes, size_t(hb_cnt) * sizeof(HitboxEntry)));
                    if (!fresh) {
                        subtree_cache_evict(subtree_cache, *entry);
                        break;
                    }
                    entry->hitboxes = fresh;
                    entry->hitbox_cap = hb_cnt;
                }
                for (uint32_t k = 0; k < hb_cnt; ++k) {
                    HitboxEntry h = ctx->active_ui->hitboxes.data[cap.hitbox_start + k];
                    h.parent_idx = (h.parent_idx >= cap.hitbox_start && h.parent_idx < hb_end)
                        ? (h.parent_idx - cap.hitbox_start)
                        : UINT32_MAX;
                    entry->hitboxes[k] = h;
                }
                entry->hitbox_count = hb_cnt;
                if (retain_layout && !index_cached_hitboxes(*entry)) {
                    subtree_cache_evict(subtree_cache, *entry);
                    break;
                }

                if (a_cnt > entry->a11y_cap) {
                    auto* fresh = static_cast<CachedA11yRecord*>(std::realloc(entry->a11y_nodes, size_t(a_cnt) * sizeof(CachedA11yRecord)));
                    if (!fresh) {
                        subtree_cache_evict(subtree_cache, *entry);
                        break;
                    }
                    entry->a11y_nodes = fresh;
                    entry->a11y_cap = a_cnt;
                }
                uint32_t out_a = 0u;
                if (a_cnt > 0u) {
                    if (total_str > entry->a11y_str_cap) {
                        auto* fresh = static_cast<char*>(std::realloc(entry->a11y_strings, total_str));
                        if (!fresh) {
                            subtree_cache_evict(subtree_cache, *entry);
                            break;
                        }
                        entry->a11y_strings = fresh;
                        entry->a11y_str_cap = static_cast<uint32_t>(total_str);
                    }
                    uint32_t str_off = 0u;
                    for (auto* b = a_first; b && b->index < a_end; b = b->next) {
                        if (b->index < a_start) continue;
                        CachedA11yRecord rec = {};
                        rec.node = b->node;
                        if (b->layout_node_idx < le->nodes.count && le->nodes.data[b->layout_node_idx].positioned) {
                            rec.node.bounds = le->nodes.data[b->layout_node_idx].bounds;
                        } else {
                            bool found = false;
                            const Rect bb = layout_engine_bounds(le, b->elem_id, &found);
                            if (found) {
                                rec.node.bounds = bb;
                            } else {
                                Rect sb = {};
                                if (find_span_hitbox_bounds(*ctx->active_ui, rec.node.id, &sb)) {
                                    rec.node.bounds = sb;
                                }
                            }
                        }
                        rec.parent_rel = (b->parent && b->parent->index >= a_start && b->parent->index < a_end)
                            ? (b->parent->index - a_start)
                            : UINT32_MAX;
                        rec.label_off = str_off;
                        if (b->node.label.chars && b->node.label.length > 0u) {
                            std::memcpy(entry->a11y_strings + str_off, b->node.label.chars, b->node.label.length);
                            str_off += b->node.label.length;
                        }
                        entry->a11y_strings[str_off++] = '\0';
                        rec.value_off = str_off;
                        if (b->node.value_text.chars && b->node.value_text.length > 0u) {
                            std::memcpy(entry->a11y_strings + str_off, b->node.value_text.chars, b->node.value_text.length);
                            str_off += b->node.value_text.length;
                        }
                        entry->a11y_strings[str_off++] = '\0';
                        rec.node.label.chars = nullptr;
                        rec.node.value_text.chars = nullptr;
                        entry->a11y_nodes[out_a++] = rec;
                    }
                    entry->a11y_str_len = str_off;
                }
                entry->a11y_count = out_a;

                entry->content_hash = meta->content_hash;
                entry->theme_epoch = ctx->theme_epoch;
                entry->font_revision = ctx->atlas.font_revision;
                entry->atlas_uv_epoch = ctx->atlas.uv_epoch;
                entry->dpi_scale = dpi;
                entry->viewport_w = ctx->active_ui->viewport_w;
                entry->viewport_h = ctx->active_ui->viewport_h;
                entry->logical_bounds = cmd->bounds;
                entry->last_replayed_bounds = cmd->bounds;
                entry->origin_px = {cmd->bounds.x * dpi, cmd->bounds.y * dpi};
                entry->has_interactive = meta->has_interactive;
                entry->viewport_clip_only = retain_layout || cap.viewport_clip_only;
                entry->text_scale = ctx->auto_sys_text_scale ? ctx->effective_text_scale : 1.0f;
                entry->layout_direction = ctx->effective_layout_direction;
                entry->last_used_frame = ctx->active_ui->frame_index;
                if (retain_layout && !admit_cached_layout(subtree_cache, *entry, ctx->active_ui->frame_index)) {
                    subtree_cache_evict(subtree_cache, *entry);
                    break;
                }
                if (out_a) entry->a11y_capture_serial = ++ctx->active_ui->a11y_capture_serial;
                entry->valid = true;
                break;
            }
            case LayoutCmdKind::SubtreeReplay: {
                SubtreeCacheEntry* entry = subtree_cache_find(subtree_cache, cmd->id);
                auto* meta = static_cast<SubtreeMeta*>(cmd->user_data);
                if (!entry || (!entry->valid && (entry->last_used_frame != ctx->active_ui->frame_index ||
                    entry->content_hash != meta->content_hash))) {
                    break;
                }
                const float dx_logical = cmd->bounds.x - entry->logical_bounds.x;
                const float dy_logical = cmd->bounds.y - entry->logical_bounds.y;
                entry->last_replayed_bounds = cmd->bounds;
                const float dx_px = cmd->bounds.x * dpi - entry->origin_px.x;
                const float dy_px = cmd->bounds.y * dpi - entry->origin_px.y;
                const float c_x0 = cur_clip.rect.x;
                const float c_y0 = cur_clip.rect.y;
                const float c_x1 = cur_clip.rect.x + cur_clip.rect.w;
                const float c_y1 = cur_clip.rect.y + cur_clip.rect.h;
                if (entry->retain_layout) {
                    replay_subtree_layout(ctx, *entry, cmd->bounds, cur_clip, dpi, *meta);
                }
                const uint32_t prim_end = ctx->prim_count + entry->prim_count;
                DrawBatch* batch = ctx->batch_count ? &ctx->batches[ctx->batch_count - 1u] : nullptr;
                // The unchanged viewport and origin leave the captured positions and clip intact.
                const bool append_direct = entry->prim_count && entry->copy_root_prims &&
                    dx_px == 0.0f && dy_px == 0.0f && ctx->render_clip_depth == 1u &&
                    entry->pixel_snap == ctx->active_ui->pixel_snap &&
                    !ctx->subtree_render_capture && !ctx->active_filter_group && !ctx->blur_split_count &&
                    prim_end <= ctx->max_prims && prim_end <= ctx->prim_aux_cap &&
                    prim_end + ctx->filter_prim_count <= kMaxPrimHardCap &&
                    batch && !batch->is_punch_hole && !batch->blend_mode && !batch->mask_tex;
                if (append_direct) {
                    std::memcpy(ctx->prims + ctx->prim_count, entry->prims, size_t(entry->prim_count) * sizeof(Prim));
                    std::memcpy(ctx->prim_aux_flags + ctx->prim_count, entry->prim_flags(), entry->prim_count);
                    batch->prim_count += entry->prim_count;
                    ctx->prim_count = prim_end;
                } else {
                    for (uint32_t k = 0; k < entry->prim_count; ++k) {
                        Prim p = entry->prims[k];
                        p.bounds.x += dx_px;
                        p.bounds.y += dy_px;
                        p.clip = entry->viewport_clip_only ? Vec4{c_x0, c_y0, c_x1, c_y1} : Vec4{
                            std::fmax(p.clip.x + dx_px, c_x0), std::fmax(p.clip.y + dy_px, c_y0),
                            std::fmin(p.clip.z + dx_px, c_x1), std::fmin(p.clip.w + dy_px, c_y1)};
                        const PrimKind pk = static_cast<PrimKind>(p.style.x & 0xFu);
                        if ((pk == PrimKind::Glyph || pk == PrimKind::SlugGlyph || pk == PrimKind::Texture) &&
                            (p.style.x & (uint32_t(PrimFlag_TextClip) << 4)) != 0u)
                        {
                            p.style.z = std::bit_cast<uint32_t>(std::bit_cast<float>(p.style.z) + dx_px);
                            p.style.w = std::bit_cast<uint32_t>(std::bit_cast<float>(p.style.w) + dx_px);
                        }
                        const uint8_t aux_flags = entry->prim_flags()[k];
                        push_prim(ctx, p, entry->prim_textures.count ? entry->prim_textures.data[k] : nullptr, 2.0f, nullptr,
                                  static_cast<BlendMode>(aux_flags & kPrimAuxBlendMask),
                                  (aux_flags & kPrimAuxHollowBorder) != 0u);
                    }
                }
                const uint32_t outer_parent_hb = find_parent_hitbox_for_node(ctx, cmd->node_idx);
                const uint32_t hb_base = ctx->active_ui->hitboxes.count;
                const Rect cur_clip_logical = {c_x0 / dpi, c_y0 / dpi, cur_clip.rect.w / dpi, cur_clip.rect.h / dpi};
                const bool sparse_hitboxes = entry->retain_layout && replay_cached_hitboxes(ctx, *entry, {
                    .hitboxes = {entry->hitboxes, entry->hitbox_count},
                    .ids = {entry->hitbox_ids.data, entry->hitbox_ids.count},
                    .shift = {dx_logical, dy_logical},
                    .clip = cur_clip_logical,
                    .clip_radius = std::fabs(cur_clip.radius) / dpi,
                    .z_index = cmd->z_index,
                }, outer_parent_hb);
                for (uint32_t k = 0; !sparse_hitboxes && k < entry->hitbox_count; ++k) {
                    HitboxEntry h = entry->hitboxes[k];
                    h.layout_rect.x += dx_logical;
                    h.layout_rect.y += dy_logical;
                    h.visual_rect.x += dx_logical;
                    h.visual_rect.y += dy_logical;
                    h.clip_rect = entry->viewport_clip_only ? cur_clip_logical : rect_intersect({
                        h.clip_rect.x + dx_logical, h.clip_rect.y + dy_logical, h.clip_rect.w, h.clip_rect.h}, cur_clip_logical);
                    h.visible_rect = rect_intersect(h.visual_rect, h.clip_rect);
                    if (h.has_affine) {
                        const float* m = h.affine_m;
                        h.affine_m[2] += dx_logical - (m[0] * dx_logical + m[1] * dy_logical);
                        h.affine_m[5] += dy_logical - (m[3] * dx_logical + m[4] * dy_logical);
                    }
                    h.parent_idx = (h.parent_idx == UINT32_MAX) ? outer_parent_hb : (hb_base + h.parent_idx);
                    h.paint_order = ctx->active_ui->hitboxes.count;
                    if (entry->retain_layout) {
                        h.z_index = cmd->z_index;
                        h.clip_radius = std::fabs(cur_clip.radius) / dpi;
                    }
                    if (ctx->active_ui->hitboxes.push(h) && h.is_text_span && h.id != 0u) {
                        ctx->active_ui->span_hitbox_bloom |= (1ull << (hash_u32(h.id) & 63u));
                    }
                }
                meta->a11y_delta = {dx_logical, dy_logical};
                ++ctx->active_ui->cached_subtree_hits;
                break;
            }
            case LayoutCmdKind::Custom: {
                BoxExtra* extra = static_cast<BoxExtra*>(cmd->custom_data);
                if (extra) {
                    const BoxExtraCold* cold = extra->cold;
                    const Rect visual = layer_rect(ctx, raw_box_px);
                    const Rect visible = rect_intersect(visual, cur_clip.rect);
                    const auto* layer = ctx->active_render_layer;
                    if ((extra->kind != CustomCmdKind::CanvasWire && extra->kind != CustomCmdKind::Icon) || extra->id != 0u) {
                        const LayoutNode& node = le->nodes.data[cmd->node_idx];
                        const bool is_wire = (extra->kind == CustomCmdKind::CanvasWire);
                        const bool has_cold_opaque = cold && (
                            cold->code_editor != nullptr || cold->text_input != nullptr ||
                            (cold->has_full_desc && (
                                (cold->desc.gradient.kind != GradientKind::None && cold->desc.gradient.stop_count >= 2u) ||
                                cold->desc.backdrop_blur > 0.0f)));
                        const bool opaque_surface = !is_wire && (
                            extra->background.a > 0u ||
                            has_cold_opaque ||
                            extra->kind == CustomCmdKind::Icon);
                        const uint32_t hb_idx = ctx->active_ui->hitboxes.count;
                        HitboxEntry hb_entry = {
                            .id = extra->id,
                            .layout_elem_id = node.id,
                            .parent_idx = find_parent_hitbox_for_node(ctx, cmd->node_idx),
                            .world_scale = extra->world_scale,
                            .layout_rect = cmd->bounds,
                            .visual_rect = {visual.x / dpi, visual.y / dpi, visual.w / dpi, visual.h / dpi},
                            .visible_rect = {visible.x / dpi, visible.y / dpi, visible.w / dpi, visible.h / dpi},
                            .clip_rect = {cur_clip.rect.x / dpi, cur_clip.rect.y / dpi, cur_clip.rect.w / dpi, cur_clip.rect.h / dpi},
                            .local_scale = {extra->world_scale * (layer ? layer->resolved_scale.x : 1.0f), extra->world_scale * (layer ? layer->resolved_scale.y : 1.0f)},
                            .visual_opacity = layer ? layer->resolved_opacity : 1.0f,
                            .rotation_rad = layer ? layer->resolved_rotation_rad : 0.0f,
                            .clip_radius = std::fabs(cur_clip.radius) / dpi,
                            .paint_order = hb_idx,
                            .z_index = cmd->z_index,
                            .behavior = is_wire ? HitboxBehavior::Passthrough : layout_hitbox_behavior(ctx->active_ui->layout, node),
                            .has_affine = (layer != nullptr),
                            .is_floating_root = !is_wire && node.is_floating,
                            .is_absolute = !is_wire && node.is_absolute,
                            .is_opaque_surface = opaque_surface,
                            .is_text_span = false,
                            .window_drag_passthrough = extra->window_drag_passthrough,
                        };
                        if (layer) {
                            hb_entry.affine_m[0] = layer->resolved_m[0];
                            hb_entry.affine_m[1] = layer->resolved_m[1];
                            hb_entry.affine_m[2] = layer->resolved_m[2] / dpi;
                            hb_entry.affine_m[3] = layer->resolved_m[3];
                            hb_entry.affine_m[4] = layer->resolved_m[4];
                            hb_entry.affine_m[5] = layer->resolved_m[5] / dpi;
                        }
                        ctx->active_ui->hitboxes.push(hb_entry);
                        if (extra->id != 0u && !is_wire &&
                            hb_entry.behavior != HitboxBehavior::Passthrough &&
                            hb_entry.behavior != HitboxBehavior::Passive) {
                            if (WidgetState* hws = state_map_get_or_insert(*ctx->active_ui, extra->id)) {
                                hws->is_user_element = true;
                                hws->last_box_logical = cmd->bounds;
                                hws->last_layout_node_idx = cmd->node_idx;
                                if (extra->kind == CustomCmdKind::Box && !extra->is_virtual_list && !extra->is_canvas &&
                                    !(cold && (cold->code_editor || cold->text_input)))
                                {
                                    hws->is_scroll_x = extra->scroll_x;
                                    hws->is_scroll_y = extra->scroll_y;
                                    hws->show_scrollbar = extra->show_scrollbar;
                                    hws->is_focusable = extra->focusable;
                                }
                            }
                        }
                        extra->geometry_recorded = true;
                        if (!is_wire && ctx->active_ui->active_node_to_hitbox && cmd->node_idx < ctx->active_ui->active_node_to_hitbox_count) {
                            ctx->active_ui->active_node_to_hitbox[cmd->node_idx] = hb_idx;
                        }
                    }
                    if (cold && cold->code_editor) {
                        emit_code_editor_command(ctx, cold->code_editor, cmd->bounds, cur_clip, dpi);
                    } else if (cold && cold->text_input) {
                        emit_text_input_command(ctx, cold->text_input, cmd->bounds, box_px, cur_clip, dpi);
                    } else if (extra->kind == CustomCmdKind::CanvasWire && cold && cold->canvas_wire) {
                        emit_canvas_wire_command(ctx, cold->canvas_wire, cmd->bounds, cur_clip, dpi);
                    } else if (extra->kind == CustomCmdKind::Icon && cold) {
                        const IconDesc& idesc = cold->icon_desc;
                        const float sc = std::isfinite(idesc.scale) ? idesc.scale : 1.0f;
                        if (sc > 1e-4f) {
                            Rect icon_px = raw_box_px;
                            const bool scaled = std::fabs(sc - 1.0f) > 1e-4f;
                            if (scaled) {
                                const float nw = icon_px.w * sc;
                                const float nh = icon_px.h * sc;
                                icon_px.x += 0.5f * (icon_px.w - nw);
                                icon_px.y += 0.5f * (icon_px.h - nh);
                                icon_px.w = nw;
                                icon_px.h = nh;
                            }
                            const float rot = std::isfinite(idesc.rotation_rad) ? idesc.rotation_rad : 0.0f;
                            const float op = std::isfinite(idesc.opacity) ? idesc.opacity : 1.0f;
                            emit_vector_icon_quad(ctx, idesc.icon_id, icon_px, idesc.color, cur_clip, rot,
                                idesc.secondary_color, op, !scaled, idesc.tertiary_color, idesc.quaternary_color);
                        }
                    } else {
                        emit_box_background_and_shadow(ctx, extra, box_px, cur_clip, dpi);
                        if (extra->keyboard_focus_ring && cold) {
                            push_prim(
                                ctx,
                                Prim::make_rect(box_px, cur_clip.rect, {}, scale_corners_uniform(Corners::all(cold->focus_ring_radius_px), dpi),
                                    cold->focus_ring_color, 2 * dpi, 1, cur_clip.radius),
                                nullptr,
                                2.0f,
                                nullptr,
                                BlendMode::Normal,
                                true);
                        }
                        if (cold && cold->draw_head) {
                            ClipEntry draw_clip = cur_clip;
                            const bool box_clips =
                                extra->clip_children || extra->scroll_x || extra->scroll_y || extra->shrink_width || extra->shrink_height || extra->is_canvas;
                            const uint32_t saved_clip_depth = ctx->render_clip_depth;
                            if (box_clips) {
                                const ClipEntry& draw_base = (ctx->active_filter_group && clip_stack.overflow == 0u &&
                                    clip_stack.depth == ctx->active_filter_group->ancestor_clip_depth)
                                    ? clip_stack.entries[0] : cur_clip;
                                draw_clip=make_box_clip(ctx,draw_base,box_px,scale_corners(extra->radius,dpi),extra->continuous_corners,box_scroll_fade(ctx,extra,dpi));
                                ++ctx->render_clip_depth;
                            }
                            emit_draw_list_command(ctx, cold->draw_head, raw_box_px, draw_clip, dpi);
                            ctx->render_clip_depth = saved_clip_depth;
                        }
                    }
                }
                break;
            }
            case LayoutCmdKind::ScissorStart: {
                if (cap_depth) cap_stack[cap_depth - 1u].viewport_clip_only = false;
                const BoxExtra* extra = static_cast<const BoxExtra*>(cmd->user_data);
                if (extra && extra->id != 0u) {
                    if (extra->is_virtual_list) {
                        if (WidgetState* ws = state_map_find(&ctx->active_ui->states, extra->id)) {
                            const double view_h = static_cast<double>(cmd->bounds.h);
                            if (std::fabs(ws->viewport_dim.x - cmd->bounds.w) > .5f || std::fabs(ws->viewport_dim.y - cmd->bounds.h) > .5f) request_redraw(ctx);
                            ws->viewport_dim = Vec2{ cmd->bounds.w, cmd->bounds.h };
                            ws->last_box_logical = cmd->bounds;
                            if (WidgetCold* c = ensure_widget_cold(ws)) {
                                c->vscroll_max_y = (c->vscroll_total_h > view_h)
                                    ? (c->vscroll_total_h - view_h)
                                    : 0.0;
                                c->vscroll_pos_y = clamp_double(c->vscroll_pos_y, 0.0, c->vscroll_max_y);
                            }
                        }
                    } else if (extra->scroll_x || extra->scroll_y) {
                        if (WidgetState* ws = state_map_find(&ctx->active_ui->states, extra->id)) {
                            const LayoutScrollData sc = layout_engine_scroll_data(le, extra->id);
                            if (sc.found) {
                                ws->viewport_dim = sc.viewport_dim;
                                ws->content_dim = sc.content_dim;
                                ws->scroll_max = Vec2{
                                    (sc.content_dim.x > sc.viewport_dim.x) ? (sc.content_dim.x - sc.viewport_dim.x) : 0.0f,
                                    (sc.content_dim.y > sc.viewport_dim.y) ? (sc.content_dim.y - sc.viewport_dim.y) : 0.0f,
                                };
                                ws->scroll_pos.x = clamp_range(ws->scroll_pos.x, 0.0f, ws->scroll_max.x);
                                if (extra->scroll_y && extra->stick_to_bottom && ws->scroll_stuck_bottom) {
                                    const float prev_y = ws->scroll_pos.y;
                                    ws->scroll_pos.y = ws->scroll_max.y;
                                    if (std::fabs(ws->scroll_pos.y - prev_y) > 0.5f) {
                                        ws->scroll_vel.y = 0.0f;
                                        request_redraw(ctx);
                                    }
                                } else {
                                    ws->scroll_pos.y = clamp_range(ws->scroll_pos.y, 0.0f, ws->scroll_max.y);
                                }
                            } else {
                                ws->viewport_dim = Vec2{ cmd->bounds.w, cmd->bounds.h };
                                ws->content_dim = ws->viewport_dim;
                                ws->scroll_max = {};
                            }
                            ws->last_box_logical = cmd->bounds;
                        }
                    }
                }
                if (clip_stack.depth < kMaxClipDepth) {
                    const ClipEntry& clip_base = (ctx->active_filter_group && clip_stack.overflow == 0u &&
                        clip_stack.depth == ctx->active_filter_group->ancestor_clip_depth)
                        ? clip_stack.entries[0] : cur_clip;
                    const Vec4 fade=extra ? box_scroll_fade(ctx,extra,dpi) : Vec4{};
                    clip_stack.entries[clip_stack.depth]=extra ? make_box_clip(ctx,clip_base,box_px,scale_corners(extra->radius,dpi),extra->continuous_corners,fade)
                        : ClipEntry{rect_intersect(clip_base.rect,box_px),clip_base.radius,clip_base.shape,clip_base.indexed};
                    if(extra && extra->is_canvas) {
                        ctx->active_ui->last_canvas_clip_px=clip_stack.entries[clip_stack.depth].rect;
                        ctx->active_ui->last_canvas_clip_radius_px=clip_stack.entries[clip_stack.depth].radius;
                    }
                    ++clip_stack.depth;
                } else {
                    ++clip_stack.overflow;
                }
                break;
            }
            case LayoutCmdKind::ScissorEnd: {
                if (clip_stack.overflow > 0u) {
                    --clip_stack.overflow;
                } else if (clip_stack.depth > 1u) {
                    --clip_stack.depth;
                }
                break;
            }
            case LayoutCmdKind::Border: {
                const BoxExtra* extra = static_cast<const BoxExtra*>(cmd->user_data);
                if (!extra) {
                    break;
                }
                const BoxExtraCold* cold = extra->cold;
                if (cold && cold->fg_draw_head) {
                    emit_draw_list_command(ctx, cold->fg_draw_head, raw_box_px, cur_clip, dpi);
                }
                const Color border_color = extra->border_color;
                const bool is_scroll = extra->scroll_x || extra->scroll_y || extra->is_virtual_list;
                const bool any_clip = extra->clip_children || is_scroll || extra->shrink_width || extra->shrink_height;

                if (is_scroll && extra->show_scrollbar && extra->id != 0u && cold) {
                    const ClipEntry scrollbar_clip = make_box_clip(ctx, cur_clip, box_px, scale_corners(extra->radius, dpi), extra->continuous_corners);
                    ctx->render_clip_index=scrollbar_clip.indexed ? scrollbar_clip.shape : 0;
                    ctx->render_clip_shape=scrollbar_clip.shape;
                    if (const WidgetState* ws = state_map_find(&ctx->active_ui->states, extra->id)) {
                        for (uint32_t axis = 0u; axis < 2u; ++axis) {
                            const bool horizontal = (axis != 0u);
                            const ScrollbarGeom sb = horizontal
                                ? compute_hscrollbar_geom(ws)
                                : compute_vscrollbar_geom(ws, ctx->effective_layout_direction == LayoutDirection::Rtl);
                            emit_scrollbar_overlay(
                                ctx, extra->id, sb, horizontal, scrollbar_clip,
                                cold->scrollbar_track, cold->scrollbar_thumb,
                                cold->scrollbar_thumb_hover, cold->scrollbar_thumb_drag, dpi);
                        }
                    }
                    ctx->render_clip_index = cur_clip.indexed ? cur_clip.shape : 0;
                    ctx->render_clip_shape = cur_clip.shape;
                }

                const bool has_full = cold && cold->has_full_desc;
                if (has_full && (cold->desc.border_beam.color.a > 0 || cold->desc.border_beam.base_color.a > 0 || cold->desc.top_rim_alpha > 0)) {
                    ctx->render_clip_index=cur_clip.indexed ? cur_clip.shape : 0;
                    ctx->render_clip_shape=cur_clip.shape;
                    emit_border_beam(ctx,box_px,cur_clip,scale_corners(extra->radius,dpi),cold->desc.border_beam,cold->desc.top_rim_alpha,extra->continuous_corners,dpi);
                }
                if (has_full && has_segmented_border(cold->desc) && border_color.a > 0u &&
                    (extra->border_width > 0.0f || has_border_sides(cold->desc))) {
                    ctx->render_clip_index = cur_clip.indexed ? cur_clip.shape : 0;
                    ctx->render_clip_shape = cur_clip.shape;
                    BoxDesc painted = cold->desc;
                    painted.border_color = border_color;
                    emit_segmented_border(ctx, painted, box_px, cur_clip, dpi);
                } else if (any_clip && extra->border_width > 0.0f && border_color.a > 0u) {
                    ctx->render_clip_index=cur_clip.indexed ? cur_clip.shape : 0;
                    ctx->render_clip_shape=cur_clip.shape;
                    Rect border_bounds=box_px;Corners border_corners=scale_corners(extra->radius,dpi);
                    align_border_bounds(&border_bounds,&border_corners,extra->border_width*dpi,extra->border_align);
                    push_prim(
                        ctx,
                        continuous_prim(Prim::make_rect(
                            border_bounds,
                            cur_clip.rect,
                            Color::transparent(),
                            border_corners,
                            border_color,
                            extra->border_width * dpi,
                            1.0f,
                            cur_clip.radius), extra->continuous_corners),
                        nullptr,
                        2.0f,
                        nullptr,
                        extra->blend_mode,
                        true);
                }
                break;
            }
            case LayoutCmdKind::Text: {
                if (cap_depth && cmd->text_truncated) cap_stack[cap_depth - 1u].viewport_clip_only = false;
                emit_text_command(ctx, cmd, cur_clip, dpi);
                break;
            }
            case LayoutCmdKind::Image: {
                const ImageExtra* extra = static_cast<const ImageExtra*>(cmd->custom_data);
                if (extra) {
                    const ImageDesc& idesc = extra->desc;
                    const auto* layer = ctx->active_render_layer;
                    if (idesc.id != 0u) {
                        const Rect visual = layer_rect(ctx, raw_box_px);
                        const Rect visible = rect_intersect(visual, cur_clip.rect);
                        const uint32_t hb_idx = ctx->active_ui->hitboxes.count;
                        HitboxEntry img_hb = {
                            .id = idesc.id,
                            .layout_elem_id = le->nodes.data[cmd->node_idx].id,
                            .parent_idx = find_parent_hitbox_for_node(ctx, cmd->node_idx),
                            .layout_rect = cmd->bounds,
                            .visual_rect = {visual.x / dpi, visual.y / dpi, visual.w / dpi, visual.h / dpi},
                            .visible_rect = {visible.x / dpi, visible.y / dpi, visible.w / dpi, visible.h / dpi},
                            .clip_rect = {cur_clip.rect.x / dpi, cur_clip.rect.y / dpi, cur_clip.rect.w / dpi, cur_clip.rect.h / dpi},
                            .local_scale = {layer ? layer->resolved_scale.x : 1.0f, layer ? layer->resolved_scale.y : 1.0f},
                            .visual_opacity = layer ? layer->resolved_opacity : 1.0f,
                            .rotation_rad = layer ? layer->resolved_rotation_rad : 0.0f,
                            .clip_radius = std::fabs(cur_clip.radius) / dpi,
                            .paint_order = hb_idx,
                            .z_index = cmd->z_index,
                            .behavior = HitboxBehavior::Normal,
                            .has_affine = (layer != nullptr),
                            .is_opaque_surface = true,
                        };
                        if (layer) {
                            img_hb.affine_m[0] = layer->resolved_m[0];
                            img_hb.affine_m[1] = layer->resolved_m[1];
                            img_hb.affine_m[2] = layer->resolved_m[2] / dpi;
                            img_hb.affine_m[3] = layer->resolved_m[3];
                            img_hb.affine_m[4] = layer->resolved_m[4];
                            img_hb.affine_m[5] = layer->resolved_m[5] / dpi;
                        }
                        ctx->active_ui->hitboxes.push(img_hb);
                        if (ctx->active_ui->active_node_to_hitbox && cmd->node_idx < ctx->active_ui->active_node_to_hitbox_count) {
                            ctx->active_ui->active_node_to_hitbox[cmd->node_idx] = hb_idx;
                        }
                    }
                    if (idesc.sprite_id != kInvalidSprite || idesc.texture != nullptr) {
                        Rect img_px = box_px;
                        Vec2 uv0 = idesc.uv_min, uv1 = idesc.uv_max;
                        apply_image_fit(ctx, idesc.fit, idesc.source_size, idesc.sprite_id, &img_px, &uv0, &uv1);
                        if (ctx->active_ui->pixel_snap && !layer && idesc.fit == ImageFit::Contain) {
                            img_px = snap_pixel_rect(img_px);
                        }
                        if (idesc.sprite_id != kInvalidSprite && !resolve_sprite_uv_rect(ctx, idesc.sprite_id, uv0, uv1, &uv0, &uv1)) break;
                        const uint8_t img_flags = static_cast<uint8_t>(
                            ((idesc.sprite_id != kInvalidSprite || surface_texture_premultiplied(ctx, idesc.texture) ||
                              is_texture_premultiplied(ctx, idesc.texture)) ? PrimFlag_Premultiplied : PrimFlag_None) |
                            (idesc.continuous_corners ? PrimFlag_LinearGrad : PrimFlag_None));
                        push_prim(
                            ctx,
                            Prim::make_texture(
                                img_px,
                                cur_clip.rect,
                                uv0,
                                uv1,
                                0u,
                                scale_corners(idesc.radius, dpi),
                                idesc.tint,
                                idesc.border_color,
                                idesc.border_width * dpi,
                                img_flags,
                                cur_clip.radius),
                            idesc.sprite_id != kInvalidSprite ? nullptr : idesc.texture,
                            2.0f,
                            nullptr,
                            idesc.blend_mode);
                    }
                }
                break;
            }
            default:
                break;
        }
    }
    ctx->subtree_render_capture = nullptr;
    finalize_filter_group(ctx);
    ctx->active_render_layer = nullptr;
    ctx->active_ui->active_node_to_hitbox = nullptr;
    ctx->active_ui->active_node_to_hitbox_count = 0u;
    if (ctx->active_ui->hitboxes.count >= kGeometryIndexMinHitboxes) {
        ctx->active_ui->geometry_scan_budget = ctx->active_ui->hitboxes.count;
    }
    subtree_cache_gc(subtree_cache, ctx->active_ui->frame_index);
    ctx->active_ui->frame_text_op_count = 0u;
    ctx->active_ui->frame_typed_text = {};
    ctx->active_ui->frame_key_count = 0u;
    ctx->active_ui->frame_scroll_delta = {};
    ctx->active_ui->frame_back_pressed = false;
    ctx->active_ui->last_mouse_clicks = 1u;

    if (ctx->active_ui->ime_focused_id == 0u && ctx->active_ui->ime_preedit.count > 0u) {
        clear_ime_composition(ctx);
    }

    if (!ctx->headless && ctx->active_window && SDL_GetKeyboardFocus() == ctx->active_window) {
        if (ctx->active_ui->ime_focused_id != 0u) {
            if (ctx->ime_active_window != ctx->active_window) {
                if (ctx->ime_active_window) {
                    if (auto* old_ui = window_ui(ctx, ctx->ime_active_window)) {
                        detach_ime_client(*old_ui);
                        old_ui->ime_input_started = false;
                    }
                    SDL_StopTextInput(ctx->ime_active_window);
                }
                ctx->ime_active_window = ctx->active_window;
                ctx->active_ui->ime_input_started = false;
            }
            WindowUiState& ui = *ctx->active_ui;
            if (!ui.ime_input_started || ui.ime_properties != ui.applied_ime_properties) {
                if (ui.ime_input_started) {
                    detach_ime_client(ui);
                    SDL_ClearComposition(ctx->active_window);
                    SDL_StopTextInput(ctx->active_window);
                    ui.ime_input_started = false;
                }
                const SDL_PropertiesID props = SDL_CreateProperties();
                if (props != 0u) {
                    const TextInputProperties& settings = ui.ime_properties;
                    SDL_TextInputType type = SDL_TEXTINPUT_TYPE_TEXT;
                    switch (settings.kind) {
                        case TextInputKind::Email: type = SDL_TEXTINPUT_TYPE_TEXT_EMAIL; break;
                        case TextInputKind::Number:
                        case TextInputKind::Phone: type = SDL_TEXTINPUT_TYPE_NUMBER; break;
                        case TextInputKind::Url: type = SDL_TEXTINPUT_TYPE_TEXT_USERNAME; break;
                        case TextInputKind::Password: type = SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN; break;
                        case TextInputKind::Text:
                        case TextInputKind::Search: break;
                    }
                    SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER, type);
                    SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_CAPITALIZATION_NUMBER,
                        static_cast<Sint64>(settings.capitalization));
                    SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, settings.autocorrect);
                    SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, settings.multiline);
#if defined(__ANDROID__)
                    constexpr Sint64 kAndroidPhoneInputType = 0x00000003;
                    if (settings.kind == TextInputKind::Phone) {
                        SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_ANDROID_INPUTTYPE_NUMBER, kAndroidPhoneInputType);
                    }
#endif
                    ui.ime_input_started = SDL_StartTextInputWithProperties(ctx->active_window, props);
                    SDL_DestroyProperties(props);
                    if (ui.ime_input_started) {
                        if (settings.kind != TextInputKind::Password) attach_ime_client(ctx->active_window, ui);
                        ui.applied_ime_properties = settings;
                        ui.applied_ime_rect = {-1, -1, 0, 0};
                        ui.applied_ime_cursor = -1;
                    }
                }
            } else if (ctx->active_ui->prev_ime_focused_id != 0u && ctx->active_ui->prev_ime_focused_id != ctx->active_ui->ime_focused_id) {
                clear_ime_composition(ctx);
                SDL_ClearComposition(ctx->active_window);
            }

            const float wscale = logical_to_window_scale(ctx);
            int win_w = static_cast<int>(std::floor(
                static_cast<float>(ctx->active_ui->viewport_w) / ctx->active_ui->dpi_scale * wscale + 0.5f));
            int win_h = static_cast<int>(std::floor(
                static_cast<float>(ctx->active_ui->viewport_h) / ctx->active_ui->dpi_scale * wscale + 0.5f));
            if (win_w < 1) win_w = 1;
            if (win_h < 1) win_h = 1;
            int ix = static_cast<int>(std::floor(ctx->active_ui->ime_cursor_logical.x * wscale + 0.5f));
            int iy = static_cast<int>(std::floor(ctx->active_ui->ime_cursor_logical.y * wscale + 0.5f));
            int iw = static_cast<int>(std::floor(ctx->active_ui->ime_cursor_logical.w * wscale + 0.5f));
            int ih = static_cast<int>(std::floor(ctx->active_ui->ime_cursor_logical.h * wscale + 0.5f));
            if (iw > win_w) iw = win_w;
            if (ih > win_h) ih = win_h;
            if (ix < 0) ix = 0; else if (ix + iw > win_w) ix = (win_w > iw) ? (win_w - iw) : 0;
            if (iy < 0) iy = 0; else if (iy + ih > win_h) iy = (win_h > ih) ? (win_h - ih) : 0;
            const SDL_Rect ime_rect = { ix, iy, iw, ih };
            int ime_cursor = static_cast<int>(ctx->active_ui->ime_cursor_offset_win);
            if (ime_cursor < 0) ime_cursor = 0;
            else if (iw > 0 && ime_cursor > iw) ime_cursor = iw;
            if (ime_rect.w > 0 && ime_rect.h > 0 &&
                (ime_rect.x != ctx->active_ui->applied_ime_rect.x ||
                 ime_rect.y != ctx->active_ui->applied_ime_rect.y ||
                 ime_rect.w != ctx->active_ui->applied_ime_rect.w ||
                 ime_rect.h != ctx->active_ui->applied_ime_rect.h ||
                 ime_cursor != ctx->active_ui->applied_ime_cursor))
            {
                SDL_SetTextInputArea(ctx->active_window, &ime_rect, ime_cursor);
                ctx->active_ui->applied_ime_rect = ime_rect;
                ctx->active_ui->applied_ime_cursor = ime_cursor;
            }
        } else if (ctx->active_ui->ime_input_started && ctx->ime_active_window == ctx->active_window) {
            ctx->ime_active_window = nullptr;
            detach_ime_client(*ctx->active_ui);
            SDL_ClearComposition(ctx->active_window);
            SDL_StopTextInput(ctx->active_window);
            ctx->active_ui->ime_input_started = false;

            ctx->active_ui->applied_ime_rect = SDL_Rect{-1, -1, 0, 0};
            ctx->active_ui->applied_ime_cursor = -1;
        }
    }

    if (!ctx->headless && ctx->active_window &&
        (SDL_GetMouseFocus() == ctx->active_window || ctx->mouse_capture_window == ctx->active_window) &&
        ctx->active_ui->desired_cursor != ctx->applied_cursor) {
        const uint32_t cidx = static_cast<uint32_t>(ctx->active_ui->desired_cursor);
        if (cidx < kCursorCount) {
            if (!ctx->system_cursors[cidx]) {
                ctx->system_cursors[cidx] = SDL_CreateSystemCursor(to_sdl_system_cursor(ctx->active_ui->desired_cursor));
            }
            if (ctx->system_cursors[cidx]) {
                SDL_SetCursor(ctx->system_cursors[cidx]);
                ctx->applied_cursor = ctx->active_ui->desired_cursor;
            }
        }
    }

    if (ctx->active_ui->active_anim_count > 0u) {
        ctx->active_ui->redraw_budget = 2u;
    }

    auto& active_ui = *ctx->active_ui;
    release_hidden_editor_borrows(active_ui);
    const auto visit_frame_states = [&](auto visit) noexcept {
        const auto seen = active_ui.states.seen_words();
        for (size_t block = 0u; block < seen.size(); ++block) {
            uint64_t bits = seen[block];
            while (bits) {
                visit(active_ui.states.entries[block * 64u + static_cast<size_t>(std::countr_zero(bits))]);
                bits &= bits - 1u;
            }
        }
    };
    visit_frame_states([&](WidgetState& ws) noexcept {
        const bool split_init = ws.cold && ws.cold->split_initialized;
        if (!(ws.is_user_element || split_init || ws.is_canvas || ws.is_canvas_node || ws.is_virtual_list)) return;
        Rect bb = {};
        bool found = false;
        if (ws.last_layout_node_idx < le->nodes.count) {
            const LayoutNode& ln = le->nodes.data[ws.last_layout_node_idx];
            if (ln.id == ws.key && ln.positioned) {
                bb = ln.bounds;
                found = true;
            }
        }
        if (!found) bb = layout_engine_bounds(le, ws.key, &found);
        if (!found) return;
        ws.last_box_logical = bb;
        if (ws.cold && ws.cold->edit_text_buffer) {
            ws.viewport_dim = {bb.w, bb.h};
            ws.cold->vscroll_max_y = std::fmax(0.0, ws.cold->vscroll_total_h - bb.h);
        }
    });

    active_ui.chrome_drag_rects.clear();
    for (uint32_t i = 0u; i < active_ui.pending_chrome_drag_rects.count; ++i) {
        active_ui.chrome_drag_rects.push(active_ui.pending_chrome_drag_rects.data[i]);
    }
    for (uint32_t i = 0u; i < active_ui.pending_chrome_drag_ids.count; ++i) {
        const Rect dr = element_bounds(active_ui.pending_chrome_drag_ids.data[i]);
        if (dr.w > 0.0f && dr.h > 0.0f) {
            active_ui.chrome_drag_rects.push(dr);
        }
    }
    active_ui.pending_chrome_drag_rects.clear();
    active_ui.pending_chrome_drag_ids.clear();

    active_ui.chrome_client_rects.clear();
    const auto push_client_rect = [&](Rect r) noexcept {
        if (active_ui.chrome_client_rects.count < kMaxChromeClientRects) {
            active_ui.chrome_client_rects.push(r);
        }
    };
    for (uint32_t i = 0u; i < active_ui.pending_chrome_client_rects.count; ++i) {
        push_client_rect(active_ui.pending_chrome_client_rects.data[i]);
    }
    active_ui.pending_chrome_client_rects.clear();

    if (active_ui.chrome_desc.enabled && active_ui.chrome_drag_rects.count > 0u) {
        for (uint32_t i = 0u; i < active_ui.hitboxes.count; ++i) {
            const HitboxEntry& h = active_ui.hitboxes.data[i];
            if (h.behavior == HitboxBehavior::Passthrough || h.is_text_span || h.window_drag_passthrough) continue;
            const bool is_overlay = h.is_floating_root || h.behavior == HitboxBehavior::BlockMouse ||
                (h.is_absolute && h.z_index >= 0 &&
                 (h.is_opaque_surface || (h.id != 0u && h.behavior != HitboxBehavior::Passive)));
            if (!is_overlay || h.visible_rect.w <= 0.0f || h.visible_rect.h <= 0.0f) continue;
            for (uint32_t d = 0u; d < active_ui.chrome_drag_rects.count; ++d) {
                if (active_ui.chrome_drag_rects.data[d].intersects(h.visible_rect)) {
                    push_client_rect(h.visible_rect);
                    break;
                }
            }
        }
        visit_frame_states([&](const WidgetState& ws) noexcept {
                if (!ws.is_user_element || ws.window_drag_passthrough) return;
                const Rect r = ws.last_box_logical;
                if (r.w <= 0.0f || r.h <= 0.0f) {
                    return;
                }
                const bool passive_container = !ws.is_focusable &&
                    layout_engine_is_passive_container(active_ui.layout, ws.key);
                bool hits_drag = false;
                for (uint32_t d = 0u; d < active_ui.chrome_drag_rects.count; ++d) {
                    const Rect& dr = active_ui.chrome_drag_rects.data[d];
                    if (!dr.intersects(r)) {
                        continue;
                    }
                    if (passive_container &&
                        r.x <= dr.x + 0.5f && r.y <= dr.y + 0.5f &&
                        (r.x + r.w) >= (dr.x + dr.w) - 0.5f &&
                        (r.y + r.h) >= (dr.y + dr.h) - 0.5f) {
                        continue;
                    }
                    hits_drag = true;
                    break;
                }
                if (hits_drag) {
                    push_client_rect(r);
                }
        });
    }
    active_ui.chrome_maximize_rect = active_ui.pending_chrome_maximize_id
        ? element_bounds(active_ui.pending_chrome_maximize_id) : active_ui.pending_chrome_maximize_rect;
    active_ui.pending_chrome_maximize_id=0;active_ui.pending_chrome_maximize_rect={};

    const uint64_t end_ticks = SDL_GetPerformanceCounter();
    const uint64_t freq = SDL_GetPerformanceFrequency();
    const double layout_ms = (freq > 0u)
        ? (static_cast<double>(end_ticks - ctx->layout_start_ticks) * 1000.0 / static_cast<double>(freq))
        : 0.0;

    ctx->active_ui->layout_us_hist[ctx->active_ui->hud_hist_cursor] = static_cast<float>(layout_ms * 1000.0);
    ctx->active_ui->hud_hist_cursor = (ctx->active_ui->hud_hist_cursor + 1u) % kHudHistorySamples;
    if (ctx->active_ui->hud_hist_count < kHudHistorySamples) {
        ++ctx->active_ui->hud_hist_count;
    }

    const uint32_t app_prim_count = ctx->prim_count;
    const uint32_t app_batch_count = ctx->batch_count;
    const uint32_t app_blur_count = ctx->blur_split_count;

    if (ctx->active_ui->debug_wireframe_open && app_prim_count > 0u) {
        const uint32_t step = (app_prim_count > 320u) ? ((app_prim_count + 319u) / 320u) : 1u;
        for (uint32_t pi = 0u; pi < app_prim_count; pi += step) {
            const Prim src = ctx->prims[pi];
            const uint32_t kind = src.style.x & 0xFu;
            if (kind == static_cast<uint32_t>(PrimKind::Shadow)) {
                continue;
            }
            if (src.bounds.z < 1.0f || src.bounds.w < 1.0f) {
                continue;
            }
            Color wc = Color::rgba8(56, 189, 248, 165);
            if (kind == static_cast<uint32_t>(PrimKind::Glyph) || kind == static_cast<uint32_t>(PrimKind::SlugGlyph)) {
                wc = Color::rgba8(251, 191, 36, 145);
            } else if (kind == static_cast<uint32_t>(PrimKind::Texture) || kind == static_cast<uint32_t>(PrimKind::BlurGlass)) {
                wc = Color::rgba8(244, 114, 182, 180);
            } else if (kind == static_cast<uint32_t>(PrimKind::BezierWire) ||
                       kind == static_cast<uint32_t>(PrimKind::RingArc)) {
                wc = Color::rgba8(52, 211, 153, 185);
            } else if (kind == static_cast<uint32_t>(PrimKind::CanvasGrid)) {
                wc = Color::rgba8(148, 163, 184, 110);
            }
            push_prim(
                ctx,
                Prim::make_rect(
                    Rect{ src.bounds.x, src.bounds.y, src.bounds.z, src.bounds.w },
                    root_clip,
                    Color::transparent(),
                    {},
                    wc,
                    1.0f * dpi,
                    1.0f,
                    0.0f),
                nullptr,
                0.0f);
        }
    }

    if (ctx->drag.active && ctx->active_ui->has_pointer &&
        (!ctx->drag.hover_ui || ctx->drag.hover_ui == ctx->active_ui)) {
        const float vp_w = static_cast<float>(ctx->active_ui->viewport_w) / dpi;
        const float vp_h = static_cast<float>(ctx->active_ui->viewport_h) / dpi;
        const Str lbl = (ctx->drag.label_len > 0u)
            ? Str{ ctx->drag.label, ctx->drag.label_len, false }
            : str_lit("Item");
        const Vec2 tsz = measure_multiline_text_metrics(ctx, lbl, kFontSans, 12.0f, 0.0f, nullptr, nullptr);
        const float pill_w = clamp_range(tsz.x + 26.0f, 76.0f, 240.0f);
        const float pill_h = 26.0f;
        const float max_x = (vp_w - pill_w - 4.0f > 4.0f) ? (vp_w - pill_w - 4.0f) : 4.0f;
        const float max_y = (vp_h - pill_h - 4.0f > 4.0f) ? (vp_h - pill_h - 4.0f) : 4.0f;
        const float gx = clamp_range(ctx->active_ui->pointer_pos.x + 14.0f, 4.0f, max_x);
        const float gy = clamp_range(ctx->active_ui->pointer_pos.y + 14.0f, 4.0f, max_y);
        const ClipEntry pill_clip = { .rect = root_clip, .radius = 0.0f };

        push_prim(
            ctx,
            Prim::make_shadow(
                Rect{ gx * dpi, (gy + 3.0f) * dpi, pill_w * dpi, pill_h * dpi },
                root_clip,
                Color::rgba8(0, 0, 0, 145),
                Corners::all(8.0f * dpi),
                10.0f * dpi,
                0.0f));
        push_prim(
            ctx,
            Prim::make_rect(
                Rect{ gx * dpi, gy * dpi, pill_w * dpi, pill_h * dpi },
                root_clip,
                Color::rgba8(15, 23, 42, 236),
                Corners::all(8.0f * dpi),
                Color::rgba8(56, 189, 248, 195),
                1.0f * dpi,
                1.0f,
                0.0f));
        push_prim(
            ctx,
            Prim::make_rect(
                Rect{ (gx + 6.0f) * dpi, (gy + 6.0f) * dpi, 3.0f * dpi, (pill_h - 12.0f) * dpi },
                root_clip,
                Color::rgb_hex(0x38BDF8),
                Corners::all(1.5f * dpi)));
        emit_direct_text_px(
            ctx,
            lbl.chars,
            gx + 14.0f,
            gy + 6.0f,
            12.0f,
            Color::rgb_hex(0xF8FAFC),
            pill_clip,
            dpi);
    }

    const bool idle_now = !needs_redraw(ctx);
    if (ctx->active_ui->debug_hud_open) {
        const float vp_w = static_cast<float>(ctx->active_ui->viewport_w) / dpi;
        const float hud_w = (vp_w > 340.0f) ? 292.0f : ((vp_w > 180.0f) ? (vp_w - 20.0f) : 160.0f);
        const float hud_h = 154.0f;
        const float hud_x = (vp_w - hud_w - 14.0f > 4.0f) ? (vp_w - hud_w - 14.0f) : 4.0f;
        const float vp_h = static_cast<float>(ctx->active_ui->viewport_h) / dpi;
        float hud_y = 14.0f;
        if (ctx->active_ui->chrome_desc.enabled) {
            hud_y = 52.0f;
            for (uint32_t i = 0u; i < ctx->active_ui->chrome_drag_rects.count; ++i) {
                const Rect r = ctx->active_ui->chrome_drag_rects.data[i];
                if (r.y + r.h + 8.0f > hud_y) hud_y = r.y + r.h + 8.0f;
            }
        }
        if (hud_y + hud_h > vp_h - 4.0f)
            hud_y = (vp_h > hud_h + 4.0f) ? (vp_h - hud_h - 4.0f) : 4.0f;
        const ClipEntry hud_clip = { .rect = root_clip, .radius = 0.0f };

        push_prim(
            ctx,
            Prim::make_shadow(
                Rect{ hud_x * dpi, (hud_y + 4.0f) * dpi, hud_w * dpi, hud_h * dpi },
                root_clip,
                Color::rgba8(0, 0, 0, 150),
                Corners::all(10.0f * dpi),
                14.0f * dpi,
                0.0f));
        push_prim(
            ctx,
            Prim::make_rect(
                Rect{ hud_x * dpi, hud_y * dpi, hud_w * dpi, hud_h * dpi },
                root_clip,
                Color::rgba8(9, 13, 22, 248),
                Corners::all(10.0f * dpi),
                Color::rgba8(56, 189, 248, 95),
                1.0f * dpi,
                1.0f,
                0.0f));
        const GradientDesc hud_bar_grad = {
            .kind = GradientKind::Linear,
            .oklab = false,
            .dir = Vec2{ 1.0f, 0.0f },
            .stop_count = 2u,
            .stops = { { Color::rgb_hex(0x38BDF8), 0.0f }, { Color::rgb_hex(0x818CF8), 1.0f } },
        };
        push_prim(
            ctx,
            make_multistop_or_fallback_rect_prim(
                ctx,
                Rect{ (hud_x + 10.0f) * dpi, (hud_y + 1.0f) * dpi, (hud_w - 20.0f) * dpi, 2.5f * dpi },
                hud_clip,
                hud_bar_grad,
                Color::rgb_hex(0x38BDF8),
                Corners::all(1.25f * dpi),
                Color{},
                0.0f,
                false));

        emit_direct_text_px(
            ctx,
            "ETCH " ETCH_VERSION_STRING " INSPECTOR [F12]",
            hud_x + 12.0f,
            hud_y + 10.0f,
            12.0f,
            Color::rgb_hex(0xF8FAFC),
            hud_clip,
            dpi);
        if (ctx->active_ui->debug_wireframe_open) {
            emit_direct_text_px(
                ctx,
                "[F11 WIRE]",
                hud_x + hud_w - 72.0f,
                hud_y + 10.5f,
                11.0f,
                Color::rgb_hex(0xFBBF24),
                hud_clip,
                dpi);
        }

        char line[96] = {};
        std::snprintf(
            line,
            sizeof(line),
            "Layout: %.0f us   GPU: %.0f us",
            layout_ms * 1000.0,
            ctx->stats.gpu_submit_ms * 1000.0);
        emit_direct_text_px(ctx, line, hud_x + 12.0f, hud_y + 30.0f, 11.0f, Color::rgb_hex(0x38BDF8), hud_clip, dpi);

        std::snprintf(
            line,
            sizeof(line),
            "Batches: %u DC   Blur: %u pass",
            app_batch_count,
            app_blur_count);
        emit_direct_text_px(ctx, line, hud_x + 12.0f, hud_y + 47.0f, 11.0f, Color::rgb_hex(0xE2E8F0), hud_clip, dpi);

        std::snprintf(
            line,
            sizeof(line),
            "Prims: %u Glyphs: %u Curves: %u | F10 %.1fx",
            app_prim_count,
            ctx->atlas.slug_glyph_count,
            ctx->atlas.slug_curve_count, double(ctx->time_scale));
        emit_direct_text_px(ctx, line, hud_x + 12.0f, hud_y + 64.0f, 10.5f, Color::rgb_hex(0xCBD5E1), hud_clip, dpi);

        const uint32_t arena_kb = static_cast<uint32_t>((ctx->frame_arena.used() + 512u) / 1024u);
        const uint32_t arena_cap_kb = static_cast<uint32_t>(ctx->frame_arena.capacity / 1024u);
        std::snprintf(
            line,
            sizeof(line),
            "Arena: %u / %u KB   State: %s",
            arena_kb,
            arena_cap_kb,
            idle_now ? "SLEEP 0%" : "ACTIVE");
        emit_direct_text_px(
            ctx,
            line,
            hud_x + 12.0f,
            hud_y + 81.0f,
            10.5f,
            idle_now ? Color::rgb_hex(0x34D399) : Color::rgb_hex(0x94A3B8),
            hud_clip,
            dpi);

        const float chart_x = hud_x + 12.0f;
        const float chart_y = hud_y + 104.0f;
        const float chart_w = hud_w - 24.0f;
        const float chart_h = 38.0f;
        push_prim(
            ctx,
            Prim::make_rect(
                Rect{ chart_x * dpi, chart_y * dpi, chart_w * dpi, chart_h * dpi },
                root_clip,
                Color::rgba8(15, 23, 42, 215),
                Corners::all(5.0f * dpi),
                Color::rgba8(148, 163, 184, 34),
                1.0f * dpi));

        float peak_us = 250.0f;
        for (uint32_t hi = 0u; hi < ctx->active_ui->hud_hist_count; ++hi) {
            if (ctx->active_ui->layout_us_hist[hi] > peak_us) {
                peak_us = ctx->active_ui->layout_us_hist[hi];
            }
        }
        const uint32_t bar_slots = kHudHistorySamples;
        const float inner_w = chart_w - 8.0f;
        const float pitch = inner_w / static_cast<float>(bar_slots);
        const float bar_w = (pitch > 1.5f) ? (pitch - 0.8f) : pitch;
        const uint32_t n = ctx->active_ui->hud_hist_count;
        const uint32_t start = (n == kHudHistorySamples) ? ctx->active_ui->hud_hist_cursor : 0u;
        for (uint32_t bi = 0u; bi < n; ++bi) {
            const uint32_t idx = (start + bi) % kHudHistorySamples;
            const float us = ctx->active_ui->layout_us_hist[idx];
            const float norm = clamp_range(us / peak_us, 0.06f, 1.0f);
            const float bh = norm * (chart_h - 8.0f);
            const float bx = chart_x + 4.0f + static_cast<float>(bar_slots - n + bi) * pitch;
            const float by = chart_y + chart_h - 4.0f - bh;
            const Color bc = (us > 200.0f)
                ? Color::rgba8(251, 191, 36, 225)
                : Color::rgba8(56, 189, 248, 210);
            push_prim(
                ctx,
                Prim::make_rect(
                    Rect{ bx * dpi, by * dpi, bar_w * dpi, bh * dpi },
                    root_clip,
                    bc,
                    Corners::all(1.0f * dpi)));
        }
    }

    const auto live_focus = [&](uint32_t id) noexcept {
        const auto* ws = state_map_find(&active_ui.states, id);
        return ws && ws->is_focusable && ws->last_seen_frame == active_ui.frame_index ? ws : nullptr;
    };
    // Reconcile live siblings after layout, including changes in z or declaration order.
    // A dismissed intermediate layer must not remain in the restore chain.
    if (active_ui.modal_count) {
        auto* scopes = active_ui.modal_scopes;
        const auto last = scopes[active_ui.modal_count - 1];
        const uint32_t outside = scopes[0].restore;
        uint32_t count = 0;
        uint32_t restore = last.restore;
        for (uint32_t i = active_ui.modal_count; i-- > 0;) {
            if (scopes[i].seen == active_ui.frame_index) break;
            restore = scopes[i].restore;
        }
        for (uint32_t i = 0; i < active_ui.modal_count; ++i) {
            auto entry = scopes[i];
            if (entry.seen != active_ui.frame_index) {
                if (i + 1 < active_ui.modal_count) scopes[i + 1].restore = entry.restore;
                continue;
            }
            uint32_t at = count++;
            while (at && (scopes[at-1].z_index > entry.z_index ||
                   (scopes[at-1].z_index == entry.z_index && scopes[at-1].order > entry.order))) {
                scopes[at] = scopes[at-1];
                --at;
            }
            scopes[at] = entry;
        }
        if (count) scopes[0].restore = outside;
        active_ui.modal_count = count;
        active_ui.scope_order = 0;
        active_ui.modal_scope = count ? scopes[count-1].id : 0;
        const auto eligible = [&](uint32_t id) noexcept {
            const auto* ws = live_focus(id);
            return ws && (!active_ui.modal_scope || ws->focus_scope == active_ui.modal_scope);
        };
        if (last.id != active_ui.modal_scope) {
            active_ui.modal_needs_focus = false;
            const uint32_t target = last.pending_dismiss_focus;
            request_focus(target && eligible(target) ? target : eligible(restore) ? restore : 0u);
        }
        // Roving-focus widgets may focus a grid cell before it becomes next
        // frame's Tab stop. Only a change of owner needs a focusable fallback.
        const auto* current = state_map_find(&active_ui.states, active_ui.focus_id);
        const bool in_scope = current && current->last_seen_frame == active_ui.frame_index &&
                              current->focus_scope == active_ui.modal_scope;
        if (count && !in_scope && (last.id != active_ui.modal_scope || active_ui.focus_id)) {
            uint32_t next = 0;
            for (uint32_t i = 0; i < active_ui.focus_count && !next; ++i) {
                if (eligible(active_ui.focus_order[i])) next = active_ui.focus_order[i];
            }
            if (next != active_ui.focus_id) request_focus(next);
        }
    }
    if (ctx->active_ui->drag_edit_id != 0u && ctx->active_ui->drag_edit_seen_frame != ctx->active_ui->frame_index) {
        ctx->active_ui->drag_edit_id = 0u;
        ctx->active_ui->drag_edit_len = 0u;
    }
    ctx->active_ui->drag_edit_pending_id = 0u;
    ctx->active_ui->frame_drop_count = 0;
    ctx->active_ui->frame_text_drop_count = 0;
    ctx->active_ui->has_delivered_drop_pos = false;
    ctx->active_ui->pointer_state.pinch_delta = 0.0f;
    ctx->active_ui->touch_pinch_synth_delta = 0.0f;
    ctx->active_ui->pointer_state.precise_scroll = false;
    if (ctx->active_ui->gesture_phase == PointerGesturePhase::End ||
        ctx->active_ui->gesture_phase == PointerGesturePhase::Cancel)
    {
        ctx->active_ui->gesture_phase = PointerGesturePhase::None;
    }
    if (ctx->active_ui->states.count > 128u &&
        (ctx->active_ui->states.count * 4u >= ctx->active_ui->states.capacity * 3u ||
         (ctx->active_ui->frame_index & 127u) == 0u))
    {
        state_map_prune(*ctx->active_ui, true);
    }
    if (ctx->active_ui->tooltip_frame_winner != ctx->active_ui->tooltip_prev_winner &&
        ctx->active_ui->tooltip_frame_winner != 0u &&
        ctx->active_ui->redraw_budget == 0u)
    {
        ctx->active_ui->redraw_budget = 1u;
    }
    // A window-only context consumes global invalidations through its primary pass.
    if (!ctx->headless && ctx->active_window == ctx->window && ctx->headless_ui) ctx->headless_ui->redraw_budget = 0;
    const bool need_a11y_commit =
        ctx->active_ui->a11y_ever_queried ||
        ctx->active_ui->frame_a11y_action_count > 0u ||
        ctx->active_ui->a11y_announce_dirty ||
        ctx->claimed_window_count > 1u ||
        os_a11y_provider_active(ctx);
    bool a11y_ok = false;
    if (need_a11y_commit) {
        a11y_ok = a11y_commit_snapshot(ctx);
    } else {
        ctx->active_ui->a11y_snapshot_dirty = true;
        ctx->stats.a11y_node_count = ctx->a11y_defer_build ? ctx->a11y_deferred_count : ctx->a11y_count;
    }
    ctx->active_render_layer=nullptr;
    ctx->active_ui->current_layer=nullptr;
    ctx->active_ui->box_build_stack=nullptr;
    ctx->active_ui->box_build_depth=0u;
    optimize_render_batches(ctx);
    ctx->in_frame = false;
#if defined(__ANDROID__)
    if (ctx->app_lifecycle == AppLifecycleState::Background && ctx->device) suspend_android_swapchains(ctx);
#endif
    apply_pending_memory_trim(ctx);
    ctx->stats.sprite_count = ctx->atlas.sprite_live;
    ctx->stats.sprite_atlas_size = ctx->atlas.width;
    ctx->stats.prim_count = ctx->prim_count;
    ctx->stats.prim_capacity = ctx->max_prims;
    ctx->stats.draw_call_count = ctx->gpu_batch_count;
    ctx->stats.blur_pass_count = app_blur_count;
    ctx->stats.slug_glyph_count = ctx->atlas.slug_glyph_count;
    ctx->stats.slug_curve_count = ctx->atlas.slug_curve_count;
    ctx->stats.dynamic_slug_curve_count = ctx->dyn_slug_curve_count;
    ctx->stats.arena_used_bytes = ctx->frame_arena.used();
    ctx->stats.arena_peak_bytes = ctx->frame_arena.peak_offset;
    ctx->stats.layout_ms = layout_ms;
    ctx->stats.active_animations = ctx->active_ui->active_anim_count;
    ctx->stats.cached_subtree_hits = ctx->active_ui->cached_subtree_hits;
    ctx->stats.idle_sleeping = idle_now;
    ctx->stats.ime_cursor_offset_win = ctx->active_ui->ime_cursor_offset_win;
    if (a11y_ok) os_a11y_notify_commit(ctx);
    a11y_finish_actions(ctx, a11y_ok);
    ctx->trace_update_end_ticks = SDL_GetPerformanceCounter();
}

bool frame_in_progress(const Context* ctx) noexcept { return ctx && ctx->in_frame; }
SystemTheme system_theme() noexcept { return static_cast<SystemTheme>(SDL_GetSystemTheme()); }
bool system_dark_mode(bool fallback) noexcept {
    const SystemTheme theme = system_theme();
    return theme == SystemTheme::Unknown ? fallback : theme == SystemTheme::Dark;
}
SystemPreferences system_preferences(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    if (c && c->has_sys_prefs_override) {
        return c->sys_prefs_override;
    }
    SystemPreferences prefs = {};
    prefs.theme = system_theme();
    prefs.text_scale = 1.0f;
#if defined(__ANDROID__)
    if (!c || !c->headless) {
        prefs.text_scale = mobile_query_text_scale_android();
        prefs.reduced_motion = mobile_query_reduced_motion_android();
        mobile_query_locale_android(prefs.locale, sizeof(prefs.locale));
    }
#elif defined(__APPLE__)
#if TARGET_OS_IPHONE
    if (!c || !c->headless) {
        prefs.text_scale = mobile_query_text_scale_ios();
        prefs.reduced_motion = mobile_query_reduced_motion_ios();
    }
#else
    if (Class ws_cls = objc_getClass("NSWorkspace")) {
        using SharedFn = ::id (*)(Class, SEL);
        using RespFn = signed char (*)(::id, SEL, SEL);
        using BoolFn = signed char (*)(::id, SEL);
        if (::id ws = reinterpret_cast<SharedFn>(objc_msgSend)(ws_cls, sel_registerName("sharedWorkspace"))) {
            const SEL sel_resp = sel_registerName("respondsToSelector:");
            const SEL sel_rm = sel_registerName("accessibilityDisplayShouldReduceMotion");
            if (reinterpret_cast<RespFn>(objc_msgSend)(ws, sel_resp, sel_rm)) {
                prefs.reduced_motion = reinterpret_cast<BoolFn>(objc_msgSend)(ws, sel_rm) != 0;
            }
            const SEL sel_hc = sel_registerName("accessibilityDisplayShouldIncreaseContrast");
            if (reinterpret_cast<RespFn>(objc_msgSend)(ws, sel_resp, sel_hc)) {
                prefs.high_contrast = reinterpret_cast<BoolFn>(objc_msgSend)(ws, sel_hc) != 0;
            }
        }
    }
#endif
    if (CFArrayRef langs = CFLocaleCopyPreferredLanguages()) {
        if (CFArrayGetCount(langs) > 0) {
            const auto first = static_cast<CFStringRef>(CFArrayGetValueAtIndex(langs, 0));
            if (first) {
                char buf[64] = {};
                if (CFStringGetCString(first, buf, static_cast<CFIndex>(sizeof(buf)), kCFStringEncodingUTF8) && buf[0] != '\0') {
                    uint32_t j = 0u;
                    while (buf[j] != '\0' && buf[j] != '.' && buf[j] != '@' &&
                           j < static_cast<uint32_t>(sizeof(prefs.locale) - 1u)) {
                        prefs.locale[j] = (buf[j] == '_') ? '-' : buf[j];
                        ++j;
                    }
                    prefs.locale[j] = '\0';
                }
            }
        }
        CFRelease(langs);
    }
#elif defined(_WIN32)
    HIGHCONTRASTW hc = {};
    hc.cbSize = static_cast<UINT>(sizeof(hc));
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, static_cast<UINT>(sizeof(hc)), &hc, 0u)) {
        prefs.high_contrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0u;
    }
    BOOL anim = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0u, &anim, 0u)) {
        prefs.reduced_motion = (anim == FALSE);
    }
    prefs.text_scale = query_win32_text_scale();
    wchar_t wloc[LOCALE_NAME_MAX_LENGTH] = {};
    if (GetUserDefaultLocaleName(wloc, LOCALE_NAME_MAX_LENGTH) > 0) {
        const int written = WideCharToMultiByte(
            CP_UTF8, 0u, wloc, -1, prefs.locale, static_cast<int>(sizeof(prefs.locale)), nullptr, nullptr);
        if (written <= 0) {
            prefs.locale[0] = '\0';
        } else {
            prefs.locale[sizeof(prefs.locale) - 1u] = '\0';
        }
    }
#else
    {
        const char* gtk_anim = SDL_getenv("GTK_ENABLE_ANIMATIONS");
        const char* etch_rm = SDL_getenv("ETCH_REDUCED_MOTION");
        if ((gtk_anim && gtk_anim[0] == '0' && gtk_anim[1] == '\0') ||
            (etch_rm && (etch_rm[0] == '1' || etch_rm[0] == 't' || etch_rm[0] == 'T')))
        {
            prefs.reduced_motion = true;
        }
        const char* etch_hc = SDL_getenv("ETCH_HIGH_CONTRAST");
        const char* gtk_theme = SDL_getenv("GTK_THEME");
        if ((etch_hc && (etch_hc[0] == '1' || etch_hc[0] == 't' || etch_hc[0] == 'T')) ||
            (gtk_theme && (std::strstr(gtk_theme, "HighContrast") != nullptr || std::strstr(gtk_theme, "high-contrast") != nullptr)))
        {
            prefs.high_contrast = true;
        }
        if (const char* etch_ts = SDL_getenv("ETCH_TEXT_SCALE")) {
            char* end_p = nullptr;
            const float parsed = std::strtof(etch_ts, &end_p);
            if (end_p != etch_ts && std::isfinite(parsed) && parsed >= 0.5f && parsed <= 4.0f) {
                prefs.text_scale = parsed;
            }
        }
    }
    const char* env_loc = SDL_getenv("LC_ALL");
    if (!env_loc || env_loc[0] == '\0') env_loc = SDL_getenv("LC_MESSAGES");
    if (!env_loc || env_loc[0] == '\0') env_loc = SDL_getenv("LANG");
    if (env_loc && env_loc[0] != '\0') {
        uint32_t j = 0u;
        while (env_loc[j] != '\0' && env_loc[j] != '.' && env_loc[j] != '@' &&
               j < static_cast<uint32_t>(sizeof(prefs.locale) - 1u))
        {
            prefs.locale[j] = (env_loc[j] == '_') ? '-' : env_loc[j];
            ++j;
        }
        prefs.locale[j] = '\0';
        if (std::strcmp(prefs.locale, "C") == 0 || std::strcmp(prefs.locale, "POSIX") == 0) {
            prefs.locale[0] = '\0';
        }
    }
#endif
    if (prefs.locale[0] == '\0') {
        std::memcpy(prefs.locale, "en-US", 6u);
    }
    prefs.layout_direction = locale_is_rtl(prefs.locale) ? LayoutDirection::Rtl : LayoutDirection::Ltr;
    return prefs;
}
namespace {
bool copy_ui_string_slot(char (&dst)[64], Str src) noexcept {
    char next[64] = {};
    if (src.chars && src.length > 0u) {
        const uint32_t raw_cap = (src.length < 63u) ? src.length : 63u;
        const uint32_t copy_len = utf8_clamp_boundary(src.chars, src.length, raw_cap);
        if (copy_len > 0u) {
            std::memcpy(next, src.chars, copy_len);
        }
        next[copy_len] = '\0';
    }
    if (std::strcmp(dst, next) == 0) {
        return false;
    }
    std::memcpy(dst, next, sizeof(dst));
    return true;
}

bool update_effective_locale(Context* c, const char* next_locale) noexcept {
    const char* resolved = (next_locale && next_locale[0] != '\0') ? next_locale : "en-US";
    char normalized[32] = {};
    uint32_t len = 0u;
    while (resolved[len] != '\0' && resolved[len] != '.' && resolved[len] != '@' && len < 31u) {
        normalized[len] = (resolved[len] == '_') ? '-' : resolved[len];
        ++len;
    }
    normalized[len] = '\0';
    if (len == 0u || std::strcmp(normalized, "C") == 0 || std::strcmp(normalized, "POSIX") == 0) {
        std::memcpy(normalized, "en-US", 6u);
        len = 5u;
    }
    const bool changed = (std::strcmp(c->effective_locale, normalized) != 0);
    if (changed || c->active_locale_hash == 0u) {
        std::memcpy(c->effective_locale, normalized, len + 1u);
        c->active_hb_lang = hb_language_from_string(c->effective_locale, static_cast<int>(len));
        uint32_t h = static_cast<uint32_t>(fnv1a_64(c->effective_locale, len));
        if (h == 0u) h = 1u;
        c->active_locale_hash = h;
        if (changed) {
            c->atlas.fallback_miss_count = 0u;
            std::memset(c->atlas.fallback_miss_cps, 0, sizeof(c->atlas.fallback_miss_cps));
        }
    }
    return changed;
}

void sync_system_preferences(Context* c) noexcept {
    const SystemPreferences prefs = system_preferences(c);
    if (c->respect_system_reduced_motion) {
        c->reduced_motion = (!c->headless || c->has_sys_prefs_override) ? prefs.reduced_motion : false;
    }
    const char* target_locale = (c->has_locale_override && c->locale_override[0] != '\0')
        ? c->locale_override
        : prefs.locale;
    const bool locale_changed = update_effective_locale(c, target_locale);

    const float raw_scale = std::isfinite(prefs.text_scale) ? prefs.text_scale : 1.0f;
    const float next_scale = c->auto_sys_text_scale ? clamp_range(raw_scale, 0.75f, 2.5f) : 1.0f;
    const LayoutDirection next_dir = c->has_layout_direction_override
        ? c->layout_direction_override
        : (c->auto_sys_rtl
            ? (c->has_locale_override
                ? (locale_is_rtl(c->effective_locale) ? LayoutDirection::Rtl : LayoutDirection::Ltr)
                : prefs.layout_direction)
            : LayoutDirection::Ltr);
    const bool layout_changed =
        locale_changed ||
        (std::fabs(c->effective_text_scale - next_scale) > 1e-4f) ||
        (c->effective_layout_direction != next_dir);
    c->effective_text_scale = next_scale;
    c->effective_layout_direction = next_dir;
    if (layout_changed) {
        auto reset_ui_text_cache = [&](WindowUiState* ui) noexcept {
            if (!ui) return;
            if (ui->layout) layout_engine_reset_text_cache(ui->layout);
            ui->applied_locale_hash = c->active_locale_hash;
            ui->applied_layout_direction = c->effective_layout_direction;
        };
        reset_ui_text_cache(c->headless_ui);
        for (uint32_t i = 0u; i < c->claimed_window_cap; ++i) {
            if (ClaimedWindowSlot* slot = c->claimed_windows[i]) {
                reset_ui_text_cache(&slot->ui);
            }
        }
        invalidate_cached_subtree(0u, c);
        request_redraw(c);
    }
    if (c->auto_sys_theme) {
        if (prefs.high_contrast) {
            set_theme(Theme::high_contrast(), c);
        } else if (prefs.theme == SystemTheme::Dark) {
            set_theme(Theme::dark(), c);
        } else if (prefs.theme == SystemTheme::Light) {
            set_theme(Theme::light(), c);
        }
    }
}
} // namespace

void init_context_locale(Context* ctx) noexcept {
    if (!ctx) return;
    ctx->effective_text_scale = 1.0f;
    ctx->effective_layout_direction = LayoutDirection::Ltr;
    ctx->active_hb_lang = HB_LANGUAGE_INVALID;
    ctx->active_locale_hash = 0u;
    const SystemPreferences prefs = system_preferences(ctx);
    (void)update_effective_locale(ctx, prefs.locale);
}

void apply_system_preferences(Context* ctx, bool auto_theme, bool auto_text_scale, bool auto_rtl) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    c->auto_sys_theme = auto_theme;
    c->auto_sys_text_scale = auto_text_scale;
    c->auto_sys_rtl = auto_rtl;
    sync_system_preferences(c);
}

float active_text_scale(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    return c ? c->effective_text_scale : 1.0f;
}

void set_ui_zoom(Context* ctx, float zoom) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c || !std::isfinite(zoom)) return;
    const float next = clamp_range(zoom, 0.5f, 3.0f);
    if (std::fabs(c->ui_zoom - next) > 1e-4f) {
        c->ui_zoom = next;
        invalidate_cached_subtree(0u, c);
        request_redraw(c);
    }
}

float ui_zoom(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    return (c && c->ui_zoom > 0.0f) ? c->ui_zoom : 1.0f;
}

LayoutDirection active_layout_direction(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    return c ? c->effective_layout_direction : LayoutDirection::Ltr;
}

void set_layout_direction(Context* ctx, LayoutDirection dir) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    c->has_layout_direction_override = true;
    c->layout_direction_override = (dir == LayoutDirection::Rtl) ? LayoutDirection::Rtl : LayoutDirection::Ltr;
    sync_system_preferences(c);
}

void reset_layout_direction(Context* ctx) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    c->has_layout_direction_override = false;
    c->layout_direction_override = LayoutDirection::Ltr;
    sync_system_preferences(c);
}

void set_locale(Context* ctx, Str bcp47_locale) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    if (!bcp47_locale.chars || bcp47_locale.length == 0u) {
        c->has_locale_override = false;
        c->locale_override[0] = '\0';
    } else {
        uint32_t j = 0u;
        const uint32_t max_len = (bcp47_locale.length < 31u) ? bcp47_locale.length : 31u;
        while (j < max_len) {
            const char ch = bcp47_locale.chars[j];
            if (ch == '\0' || ch == '.' || ch == '@') break;
            c->locale_override[j] = (ch == '_') ? '-' : ch;
            ++j;
        }
        c->locale_override[j] = '\0';
        c->has_locale_override = (j > 0u);
    }
    sync_system_preferences(c);
}

Str active_locale(const Context* ctx) noexcept {
    const Context* c = ctx ? ctx : current_context();
    if (!c || c->effective_locale[0] == '\0') {
        return str_lit("en-US");
    }
    return Str{c->effective_locale, static_cast<uint32_t>(std::strlen(c->effective_locale)), false};
}

void set_ui_strings(Context* ctx, const UiStringsDesc& desc) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    bool changed = false;
    changed |= copy_ui_string_slot(c->ui_strings.cut, desc.cut);
    changed |= copy_ui_string_slot(c->ui_strings.copy, desc.copy);
    changed |= copy_ui_string_slot(c->ui_strings.paste, desc.paste);
    changed |= copy_ui_string_slot(c->ui_strings.select_all, desc.select_all);
    changed |= copy_ui_string_slot(c->ui_strings.undo, desc.undo);
    changed |= copy_ui_string_slot(c->ui_strings.redo, desc.redo);
    changed |= copy_ui_string_slot(c->ui_strings.on, desc.on);
    changed |= copy_ui_string_slot(c->ui_strings.off, desc.off);
    changed |= copy_ui_string_slot(c->ui_strings.increase, desc.increase);
    changed |= copy_ui_string_slot(c->ui_strings.decrease, desc.decrease);
    if (changed) {
        invalidate_cached_subtree(0u, c);
        request_redraw(c);
    }
}

void set_system_preferences_override(Context* ctx, const SystemPreferences* override_prefs) noexcept {
    Context* c = ctx ? ctx : current_context();
    if (!c) return;
    if (!override_prefs) {
        c->has_sys_prefs_override = false;
        c->sys_prefs_override = {};
    } else {
        SystemPreferences p = *override_prefs;
        p.locale[sizeof(p.locale) - 1u] = '\0';
        if (!std::isfinite(p.text_scale) || p.text_scale <= 0.0f) {
            p.text_scale = 1.0f;
        }
        if (p.layout_direction == LayoutDirection::Ltr && locale_is_rtl(p.locale)) {
            p.layout_direction = LayoutDirection::Rtl;
        }
        c->sys_prefs_override = p;
        c->has_sys_prefs_override = true;
    }
    sync_system_preferences(c);
    request_redraw(c);
}
AppLifecycleState app_lifecycle_state(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx ? ctx->app_lifecycle : AppLifecycleState::Foreground;
}

void set_app_lifecycle_callback(Context* ctx_arg, AppLifecycleFn fn, void* user_data) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    ctx->c_app_lifecycle_fn = nullptr;
    ctx->app_lifecycle_fn = fn;
    ctx->app_lifecycle_user_data = fn ? user_data : nullptr;
}

void set_low_memory_callback(Context* ctx_arg, LowMemoryFn fn, void* user_data) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    ctx->c_low_memory_fn = nullptr;
    ctx->low_memory_fn = fn;
    ctx->low_memory_user_data = fn ? user_data : nullptr;
}

void c_bridge_set_app_lifecycle(Context* ctx_arg, EtchAppLifecycleFn fn, void* user_data) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    ctx->app_lifecycle_fn = nullptr;
    ctx->c_app_lifecycle_fn = fn;
    ctx->app_lifecycle_user_data = fn ? user_data : nullptr;
}

void c_bridge_set_low_memory(Context* ctx_arg, EtchLowMemoryFn fn, void* user_data) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    ctx->low_memory_fn = nullptr;
    ctx->c_low_memory_fn = fn;
    ctx->low_memory_user_data = fn ? user_data : nullptr;
}

bool handle_app_lifecycle_event(Context* ctx, const SDL_Event& event, bool from_watch) noexcept {
    if (event.type < SDL_EVENT_TERMINATING || event.type > SDL_EVENT_DID_ENTER_FOREGROUND) return false;
    // SDL sends native lifecycle notifications directly to the watch with a zero timestamp.
    // SDL_PushEvent also reaches the watch and can later be forwarded by the application.
    if (event.common.timestamp != 0u) {
        uint64_t& watched = ctx->watched_lifecycle_timestamps[event.type - SDL_EVENT_TERMINATING];
        if (!from_watch && event.common.timestamp <= watched) return true;
        if (from_watch && watched < event.common.timestamp) watched = event.common.timestamp;
    }

    const AppLifecycleState previous = ctx->app_lifecycle;
    switch (event.type) {
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_DID_ENTER_BACKGROUND:
            if (previous == AppLifecycleState::Terminating) break;
            ctx->app_lifecycle = AppLifecycleState::Background;
            if (previous != AppLifecycleState::Background && ctx->device) {
                SDL_WaitForGPUIdle(ctx->device);
#if defined(__ANDROID__)
                if (!ctx->in_frame) suspend_android_swapchains(ctx);
#endif
            }
            if (event.type == SDL_EVENT_DID_ENTER_BACKGROUND) trim_memory(ctx, true);
            break;
        case SDL_EVENT_WILL_ENTER_FOREGROUND:
        case SDL_EVENT_DID_ENTER_FOREGROUND:
            if (previous == AppLifecycleState::Terminating) break;
            ctx->app_lifecycle = AppLifecycleState::Foreground;
            if (is_mobile_platform()) sync_system_preferences(ctx);
            if (ctx->headless_ui) ctx->headless_ui->redraw_budget = 2u;
            for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
                if (ClaimedWindowSlot* slot = ctx->claimed_windows[i]) {
                    sync_window_metrics_from_os(&slot->ui, slot->window);
                    slot->ui.redraw_budget = 2u;
                }
            }
            break;
        case SDL_EVENT_TERMINATING:
            ctx->app_lifecycle = AppLifecycleState::Terminating;
            break;
        case SDL_EVENT_LOW_MEMORY:
            trim_memory(ctx, true);
            if (ctx->low_memory_fn) ctx->low_memory_fn(ctx, ctx->low_memory_user_data);
            else if (ctx->c_low_memory_fn)
                ctx->c_low_memory_fn(reinterpret_cast<EtchContext*>(ctx), ctx->low_memory_user_data);
            return true;
        default:
            return false;
    }
    if (previous != ctx->app_lifecycle) {
        if (ctx->app_lifecycle_fn)
            ctx->app_lifecycle_fn(ctx, ctx->app_lifecycle, ctx->app_lifecycle_user_data);
        else if (ctx->c_app_lifecycle_fn)
            ctx->c_app_lifecycle_fn(reinterpret_cast<EtchContext*>(ctx),
                static_cast<EtchAppLifecycleState>(ctx->app_lifecycle), ctx->app_lifecycle_user_data);
    }
    return true;
}

void set_input_density(Context* ctx_arg, InputDensity density) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (ctx && density <= InputDensity::Touch && ctx->input_density_mode != density) {
        ctx->input_density_mode = density;
        if (ctx->headless_ui) ctx->headless_ui->redraw_budget = 2u;
        for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
            if (ctx->claimed_windows[i]) ctx->claimed_windows[i]->ui.redraw_budget = 2u;
        }
    }
}

InputDensity input_density(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx ? ctx->input_density_mode : InputDensity::Auto;
}

bool is_touch_density(const Context* ctx) noexcept {
    const InputDensity density = input_density(ctx);
    return density == InputDensity::Touch || (density == InputDensity::Auto && is_mobile_platform());
}

void trigger_haptic(HapticStyle style) noexcept {
    if (style > HapticStyle::Error) return;
#if ETCH_MOBILE_PLATFORM
    const Context* ctx = current_context();
    if ((ctx && (ctx->headless || ctx->app_lifecycle != AppLifecycleState::Foreground)) ||
        !SDL_WasInit(SDL_INIT_VIDEO)) return;
#    if defined(__ANDROID__)
    mobile_trigger_haptic_android(style);
#    else
    mobile_trigger_haptic_ios(style);
#    endif
#endif
}

bool needs_window_redraw(const Context* ctx, SDL_Window* window) noexcept {
    if (!ctx || ctx->app_lifecycle != AppLifecycleState::Foreground) return false;
    const WindowUiState* ui = window_ui(ctx, window);
    return ui && (ui->redraw_budget || ui->active_anim_count || shader_surface_timeout(ctx, window, false, -1) == 0);
}
void request_window_redraw(Context* ctx, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (ui) {
        ui->redraw_budget = 2;
        if (ctx->trace_enabled) ui->trace_pending |= RedrawRequest;
    }
}
void process_event(Context* ctx, const SDL_Event& event) noexcept {
    if (!ctx || handle_app_lifecycle_event(ctx, event, false)) return;
    if (event.type == SDL_EVENT_CLIPBOARD_UPDATE) {
        if (!event.clipboard.owner) {
            clear_local_clipboard_mime_store();
        }
        return;
    }
    if (event.type == SDL_EVENT_SYSTEM_THEME_CHANGED ||
        event.type == SDL_EVENT_LOCALE_CHANGED ||
        event.type == ctx->wake_event_type)
    {
        if ((event.type == SDL_EVENT_SYSTEM_THEME_CHANGED || event.type == SDL_EVENT_LOCALE_CHANGED) &&
            (is_mobile_platform() || ctx->auto_sys_theme || ctx->auto_sys_text_scale || ctx->auto_sys_rtl))
        {
            sync_system_preferences(ctx);
        }
        if (ctx->headless || ctx->claimed_window_count == 0u) {
            if (WindowUiState* hui = ensure_headless_ui(ctx)) hui->redraw_budget = 2;
        }
        for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i)
            if (ctx->claimed_windows[i]) ctx->claimed_windows[i]->ui.redraw_budget = 2;
        return;
    }
    SDL_WindowID id = 0;
    switch (event.type) {
        case SDL_EVENT_MOUSE_MOTION: id = event.motion.windowID; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: id = event.button.windowID; break;
        case SDL_EVENT_MOUSE_WHEEL: id = event.wheel.windowID; break;
        case SDL_EVENT_PEN_PROXIMITY_IN: case SDL_EVENT_PEN_PROXIMITY_OUT: id = event.pproximity.windowID; break;
        case SDL_EVENT_PEN_DOWN: case SDL_EVENT_PEN_UP: id = event.ptouch.windowID; break;
        case SDL_EVENT_PEN_MOTION: id = event.pmotion.windowID; break;
        case SDL_EVENT_PEN_BUTTON_DOWN: case SDL_EVENT_PEN_BUTTON_UP: id = event.pbutton.windowID; break;
        case SDL_EVENT_PEN_AXIS: id = event.paxis.windowID; break;
        case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_CANCELED: id = event.tfinger.windowID; break;
        case SDL_EVENT_PINCH_BEGIN: case SDL_EVENT_PINCH_UPDATE: case SDL_EVENT_PINCH_END: id = event.pinch.windowID; break;
        case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: id = event.key.windowID; break;
        case SDL_EVENT_TEXT_EDITING: id = event.edit.windowID; break;
        case SDL_EVENT_TEXT_INPUT: id = event.text.windowID; break;
        case SDL_EVENT_DROP_BEGIN: case SDL_EVENT_DROP_POSITION: case SDL_EVENT_DROP_COMPLETE:
        case SDL_EVENT_DROP_FILE: case SDL_EVENT_DROP_TEXT: id = event.drop.windowID; break;
        default:
            if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST) id = event.window.windowID;
            break;
    }
    SDL_Window* window = id ? SDL_GetWindowFromID(id) : ctx->window;
    if (id && !window) return;
    if (event.type == SDL_EVENT_WINDOW_DESTROYED && !ctx->in_frame) {
        if (window) release_window(ctx, window);
        return;
    }
    WindowUiState* ui = window_ui(ctx, window);
    if (!ui) return;
    WindowUiState* saved = ctx->active_ui;
    SDL_Window* saved_window = ctx->active_window;
    ctx->active_ui = ui; ctx->active_window = window;
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_PEN_DOWN ||
        event.type == SDL_EVENT_FINGER_DOWN)
    {
        ui->keyboard_focus_active = false;
    }
    if (event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_TAB || event.key.key == SDLK_LEFT ||
        event.key.key == SDLK_RIGHT || event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) ui->keyboard_focus_active = true;
    if (ctx->trace_enabled) {
        const auto type = event.type;
        ui->trace_pending |= type == SDL_EVENT_MOUSE_WHEEL ? RedrawWheel :
            type == SDL_EVENT_KEY_DOWN || type == SDL_EVENT_KEY_UP ? RedrawKey :
            type == SDL_EVENT_TEXT_INPUT || type == SDL_EVENT_TEXT_EDITING ? RedrawText :
            type >= SDL_EVENT_WINDOW_FIRST && type <= SDL_EVENT_WINDOW_LAST ? RedrawWindow : RedrawPointer;
    }
    process_window_event(ctx, event);
    ctx->active_ui = saved; ctx->active_window = saved_window;
}
void begin_frame(Context* ctx, const FrameDesc& desc) noexcept {
    if (!ctx || ctx->in_frame) return;
    ctx->active_window = ctx->headless ? nullptr : ctx->window;
    ctx->active_ui = ctx->headless ? ensure_headless_ui(ctx) : window_ui(ctx, nullptr);
    if (!ctx->active_ui) return;
    begin_bound_frame(ctx, desc);
}
void begin_window_frame(Context* ctx, SDL_Window* window, float dt) noexcept {
    begin_window_frame(ctx, window, WindowFrameDesc{.dt = dt});
}
void begin_window_frame(Context* ctx, SDL_Window* window, const WindowFrameDesc& desc) noexcept {
    if (!ctx || ctx->in_frame) return;
    ClaimedWindowSlot* slot = ensure_window_slot(ctx, window);
    if (!slot) return;
    ctx->active_window = window; ctx->active_ui = &slot->ui;
    ctx->active_ui->min_dpi_scale = (desc.min_scale > 0.0f && std::isfinite(desc.min_scale)) ? desc.min_scale : 0.0f;
    sync_desktop_window(window, ctx);
    sync_window_metrics_from_os(ctx->active_ui, window);
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(window, &w, &h);
    float scale = SDL_GetWindowDisplayScale(window);
    if (scale <= 0) scale = 1;
    if (scale < ctx->active_ui->min_dpi_scale) scale = ctx->active_ui->min_dpi_scale;
    begin_bound_frame(ctx, FrameDesc{.viewport_w = static_cast<uint32_t>(w > 0 ? w : 1),
        .viewport_h = static_cast<uint32_t>(h > 0 ? h : 1), .dpi_scale = scale, .dt_seconds = desc.dt, .pixel_snap = desc.pixel_snap,.bloom_intensity=desc.bloom_intensity,.bloom_threshold=desc.bloom_threshold});
}
void end_window_frame(Context* ctx) noexcept { end_frame(ctx); }
void begin_focus_scope(uint32_t scope_id, bool trap_tab) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !scope_id || ctx->active_ui->focus_scope_depth == 32) return;
    WindowUiState& ui = *ctx->active_ui;
    // Focus scopes have their own restore stack and must run on every frame.
    if (ui.subtree_capture) ui.subtree_capture->tainted = true;
    ui.focus_scopes[ui.focus_scope_depth++] = ui.focus_scope;
    ui.focus_scope = scope_id;
    if (trap_tab) {
        const auto* container = layout_engine_open_node(ui.layout);
        // Wrappers inside a floating card inherit the layer that actually paints it.
        int16_t z = 0;
        for (uint32_t i = ui.layout->open_stack.count; i; --i) {
            const auto& node = ui.layout->nodes.data[ui.layout->open_stack.data[i - 1]];
            if (node.is_floating) { z = layout_z_index(ui.layout, node); break; }
        }
        uint32_t index = 0;
        while (index < ui.modal_count && ui.modal_scopes[index].id != scope_id) ++index;
        if (index == ui.modal_count) {
            if (index == ETCH_COUNTOF(ui.modal_scopes)) return;
            // A lower sibling declared later must not steal focus or its restore target.
            while (index && ui.modal_scopes[index - 1].z_index > z) {
                ui.modal_scopes[index] = ui.modal_scopes[index - 1];
                --index;
            }
            const bool top = index == ui.modal_count;
            ++ui.modal_count;
            const uint32_t restore = top ? ui.focus_id : ui.modal_scopes[index + 1].restore;
            ui.modal_scopes[index] = ModalFocusScope{scope_id, restore, ui.frame_index};
            if (top) {
                ui.focus_id = 0;
                ui.modal_needs_focus = true;
            }
        }
        auto& scope = ui.modal_scopes[index];
        scope.z_index = z;
        scope.order = ++ui.scope_order;
        scope.container = container ? container->id : 0;
        scope.seen = ui.frame_index;
        scope.pending_dismiss_focus = 0;
        ui.modal_scope = ui.modal_scopes[ui.modal_count - 1].id;
        ui.pending_tab_delta = 0;
    }
}
void end_focus_scope() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->focus_scope_depth) return;
    WindowUiState& ui = *ctx->active_ui;
    ui.focus_scope = ui.focus_scopes[--ui.focus_scope_depth];
}
bool keyboard_focus_visible(uint32_t id) noexcept {
    Context* ctx = current_context();
    return ctx && ctx->active_ui->keyboard_focus_active && ctx->active_ui->focus_id &&
        (!id || ctx->active_ui->focus_id == id);
}
namespace {
void store_os_drop(WindowUiState& ui, Str value, bool text) noexcept {
    uint32_t& count = text ? ui.pending_text_drop_count : ui.pending_drop_count;
    uint32_t& capacity=text ? ui.pending_text_drop_cap : ui.pending_drop_cap;
    DropRecord*& records=text ? ui.pending_text_drop_records : ui.pending_drop_records;
    if(count==capacity) {
        const uint32_t next=capacity ? capacity*2 : 32;
        void* p=std::realloc(records,size_t(next)*sizeof(DropRecord));
        if(!p) {SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"Etch drop metadata allocation failed");return;}
        records=static_cast<DropRecord*>(p);capacity=next;
    }
    const uint32_t needed=ui.pending_drop_bytes+value.length+1;
    if(needed>ui.pending_drop_capacity) {
        uint32_t next=ui.pending_drop_capacity ? ui.pending_drop_capacity : 4096;
        while(next<needed) next*=2;
        void* p=std::realloc(ui.pending_drop_buf,next);
        if(!p) {SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"Etch drop payload allocation failed");return;}
        ui.pending_drop_buf=static_cast<char*>(p);ui.pending_drop_capacity=next;
    }
    const uint32_t offset=ui.pending_drop_bytes;
    std::memcpy(ui.pending_drop_buf+offset,value.chars,value.length);
    ui.pending_drop_buf[offset+value.length]='\0';
    records[count++]={offset,value.length};
    ui.pending_drop_bytes += value.length + 1;
    ui.redraw_budget = 2;
}
bool os_target(Context* ctx, uint32_t id, Vec2 pos) noexcept {
    const WindowUiState& ui = *ctx->active_ui;
    return hitbox_point_reaches_id(ui.hitboxes.data, ui.hitboxes.count, id, pos);
}
}
void inject_drop_file(Context* ctx, Str value, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (ui && value.chars && value.length) store_os_drop(*ui, value, false);
}
void inject_drop_text(Context* ctx, Str value, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (ui && value.chars && value.length) store_os_drop(*ui, value, true);
}
void inject_os_drop_move(Context* ctx, Vec2 pos, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (!ui) return;
    ui->os_drop_pos = pos; ui->has_os_drop_pos = true; ui->os_dragging = true; ui->redraw_budget = 2;
}
void inject_os_drop_begin(Context* ctx, Vec2 pos, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (!ui) return;
    ui->pending_drop_count = 0;
    ui->pending_text_drop_count = 0;
    ui->pending_drop_bytes = 0;
    ui->has_delivered_drop_pos = false;
    inject_os_drop_move(ctx, pos, window);
}
void inject_os_drop_complete(Context* ctx, Vec2 pos, SDL_Window* window) noexcept {
    WindowUiState* ui = ctx ? window_ui(ctx, window) : nullptr;
    if (!ui) return;
    ui->os_dragging = false; ui->os_drop_pos = pos; ui->has_os_drop_pos = true;
    ui->delivered_drop_pos = pos; ui->has_delivered_drop_pos = true; ui->redraw_budget = 2;
}
bool is_os_dragging() noexcept { Context* ctx = current_context(); return ctx && ctx->active_ui->os_dragging; }
Vec2 os_drop_pos() noexcept { Context* ctx = current_context(); return ctx ? ctx->active_ui->os_drop_pos : Vec2{}; }
bool os_drag_hovering(uint32_t id) noexcept {
    Context* ctx = current_context();
    return ctx && id && ctx->active_ui->os_dragging && ctx->active_ui->has_os_drop_pos && os_target(ctx, id, ctx->active_ui->os_drop_pos);
}
std::span<const Str> dropped_files_on(uint32_t id) noexcept {
    Context* ctx = current_context();
    return ctx && id && ctx->active_ui->has_delivered_drop_pos && os_target(ctx, id, ctx->active_ui->delivered_drop_pos) ? dropped_files() : std::span<const Str>{};
}
std::span<const Str> dropped_texts() noexcept {
    Context* ctx = current_context();
    return ctx ? std::span<const Str>{ctx->active_ui->frame_text_drops, ctx->active_ui->frame_text_drop_count} : std::span<const Str>{};
}
std::span<const Str> dropped_texts_on(uint32_t id) noexcept {
    Context* ctx = current_context();
    return ctx && id && ctx->active_ui->has_delivered_drop_pos && os_target(ctx, id, ctx->active_ui->delivered_drop_pos) ? dropped_texts() : std::span<const Str>{};
}

bool c_bridge_can_draw_after_layout(const Context* ctx) noexcept {
    return ctx && ctx->in_frame && !ctx->layout_draw_target;
}
} // namespace etch
