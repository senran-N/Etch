#pragma once
#include "etch/etch.h"
#include "etch/etch_c.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

inline constexpr const char* kConsumerBuiltinIcons[] = {
    "chevron-down", "chevron-up", "chevron-left", "chevron-right", "chevrons-up-down",
    "arrow-left", "arrow-right", "arrow-up", "arrow-down", "arrow-up-right",
    "external-link", "panel-left", "panel-right", "layout-grid", "sidebar", "home", "menu",
    "search", "plus", "minus", "x", "check", "copy", "clipboard", "edit", "trash",
    "refresh-cw", "download", "upload", "send", "paperclip", "sliders-horizontal", "filter",
    "more-horizontal", "more-vertical", "command", "sparkles", "play", "pause", "square",
    "crosshair", "undo",
    "info", "alert-circle", "alert-triangle", "check-circle", "circle-dot", "clock", "calendar",
    "sun", "moon", "eye", "eye-off", "lock", "unlock", "user", "users", "bell", "star", "heart",
    "folder", "file-text", "code", "terminal", "settings", "globe", "zap", "layers", "inbox", "tag"
};

inline bool verify_consumer_ui_cpu() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    set_current_context(ctx);
    bool ok = true;
    const auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            ok = false;
            std::fprintf(stderr, "checks_consumer_ui CPU failed at line %d\n", line);
        }
    };

    // 1. Built-in icon registry: zero-cost until requested, idempotent, aliases normalized, all 70 compile.
    {
        check(!is_icon_loaded(ctx, 0u), __LINE__);
        check(builtin_icon(ctx, str_lit("nonexistent-icon-xyz")) == kInvalidIcon, __LINE__);
        check(builtin_icon(ctx, str_lit("")) == kInvalidIcon, __LINE__);
        check(!is_icon_loaded(ctx, 0u), __LINE__);

        for (const char* name : kConsumerBuiltinIcons) {
            const uint16_t slot = builtin_icon(ctx, str_cstr(name));
            check(slot != kInvalidIcon && is_icon_loaded(ctx, slot), __LINE__);
            check(builtin_icon(ctx, str_cstr(name)) == slot, __LINE__);
        }
        // Alias & casing/separator normalization.
        check(builtin_icon(ctx, str_lit("close")) == builtin_icon(ctx, str_lit("x")), __LINE__);
        check(builtin_icon(ctx, str_lit("trash-2")) == builtin_icon(ctx, str_lit("trash")), __LINE__);
        check(builtin_icon(ctx, str_lit("refresh")) == builtin_icon(ctx, str_lit("refresh-cw")), __LINE__);
        check(builtin_icon(ctx, str_lit("cog")) == builtin_icon(ctx, str_lit("settings")), __LINE__);
        check(builtin_icon(ctx, str_lit("chevron_down")) == builtin_icon(ctx, str_lit("chevron-down")), __LINE__);
        check(builtin_icon(ctx, str_lit("Command")) == builtin_icon(ctx, str_lit("command")), __LINE__);
        check(builtin_icon(ctx, str_lit(" globe ")) == builtin_icon(ctx, str_lit("globe")), __LINE__);
    }

    // 2. PositionMode::Absolute + Insets: zero flow footprint, opposite-edge stretch, corner pin, z_index & hit-test.
    {
        const uint32_t card = id("abs_card");
        const uint32_t flow_a = id("abs_flow_a");
        const uint32_t flow_b = id("abs_flow_b");
        const uint32_t scrim = id("abs_scrim");
        const uint32_t badge = id("abs_badge");
        const uint32_t bar = id("abs_bar");
        const uint32_t over_lo = id("abs_over_lo");
        const uint32_t over_hi = id("abs_over_hi");

        const auto run_abs = [&](Vec2 ptr) noexcept {
            begin_frame(ctx, {.viewport_w = 600, .viewport_h = 400, .pointer_pos = ptr});
            begin_box({
                .id = card, .axis = Axis::Row,
                .width = Sizing::fit(), .height = Sizing::fit(),
                .padding = Padding::all(10.0f), .gap = 8.0f,
                .background = Color::rgb_hex(0x18181B),
                .clip_children = true,
            });
                // Background scrim (z_index = -1 -> behind flow, stretched across entire border-box via inset-0)
                box({
                    .id = scrim,
                    .background = Color::rgba8(0, 0, 0, 64),
                    .z_index = -1,
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::all(0.0f),
                });
                box({.id = flow_a, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(40.0f), .background = Color::rgb_hex(0x334155)});
                box({.id = flow_b, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(60.0f), .background = Color::rgb_hex(0x475569)});
                // Top-right corner pinned badge (does not affect card Fit size)
                box({
                    .id = badge,
                    .width = Sizing::fixed(24.0f), .height = Sizing::fixed(16.0f),
                    .background = Color::rgb_hex(0xEF4444),
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(6.0f, 8.0f, 0.0f, 0.0f, InsetFlag_Top | InsetFlag_Right),
                });
                // Bottom stretched bar (left=12, right=12, bottom=4, height=12)
                box({
                    .id = bar,
                    .height = Sizing::fixed(12.0f),
                    .background = Color::rgb_hex(0x3B82F6),
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(0.0f, 12.0f, 4.0f, 12.0f, InsetFlag_Left | InsetFlag_Right | InsetFlag_Bottom),
                });
                // Overlapping z-order test: over_hi (z=20) declared BEFORE over_lo (z=5) must win hits!
                box({
                    .id = over_hi,
                    .width = Sizing::fixed(30.0f), .height = Sizing::fixed(30.0f),
                    .background = Color::rgb_hex(0x22C55E),
                    .z_index = 20,
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(20.0f, 0.0f, 0.0f, 20.0f, InsetFlag_Top | InsetFlag_Left),
                });
                box({
                    .id = over_lo,
                    .width = Sizing::fixed(30.0f), .height = Sizing::fixed(30.0f),
                    .background = Color::rgb_hex(0xEAB308),
                    .z_index = 5,
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(20.0f, 0.0f, 0.0f, 20.0f, InsetFlag_Top | InsetFlag_Left),
                });
            end_box();
            end_frame(ctx);
        };

        run_abs({-100.0f, -100.0f});
        const Rect rc = element_bounds(card);
        const Rect ra = element_bounds(flow_a);
        const Rect rb = element_bounds(flow_b);
        const Rect rs = element_bounds(scrim);
        const Rect rbg = element_bounds(badge);
        const Rect rbr = element_bounds(bar);
        // Card Fit size = 10 + 100 + 8 + 80 + 10 = 208w, 10 + 60 + 10 = 80h (zero impact from absolute children!).
        check(std::fabs(rc.w - 208.0f) < 0.5f && std::fabs(rc.h - 80.0f) < 0.5f, __LINE__);
        check(std::fabs(ra.x - 10.0f) < 0.5f && std::fabs(rb.x - 118.0f) < 0.5f, __LINE__);
        // Scrim inset-0 stretches across full card border-box.
        check(std::fabs(rs.x - rc.x) < 0.5f && std::fabs(rs.y - rc.y) < 0.5f &&
              std::fabs(rs.w - rc.w) < 0.5f && std::fabs(rs.h - rc.h) < 0.5f, __LINE__);
        // Badge pinned to top=6, right=8.
        check(std::fabs(rbg.x - (rc.x + rc.w - 24.0f - 8.0f)) < 0.5f &&
              std::fabs(rbg.y - (rc.y + 6.0f)) < 0.5f, __LINE__);
        // Bottom bar stretches left=12..right=12, pinned bottom=4.
        check(std::fabs(rbr.x - (rc.x + 12.0f)) < 0.5f &&
              std::fabs(rbr.w - (rc.w - 24.0f)) < 0.5f &&
              std::fabs(rbr.y - (rc.y + rc.h - 12.0f - 4.0f)) < 0.5f, __LINE__);

        // Hitbox z-index occlusion & ancestor hover propagation:
        // Point (30, 30) hits over_hi (z=20), occludes over_lo (z=5) & flow_a, AND keeps card hovered!
        run_abs({30.0f, 30.0f});
        check(hovered(over_hi), __LINE__);
        check(!hovered(over_lo), __LINE__);
        check(!hovered(flow_a), __LINE__);
        check(hovered(card), __LINE__);
    }

    // 3. AlignY::Baseline & AlignSelf::Baseline: mixed font sizes, nested container forwarding, non-text fallback.
    {
        const uint32_t row_id = id("bl_row");
        const uint32_t big_wrap = id("bl_big");
        const uint32_t small_wrap = id("bl_small");
        const uint32_t pad_wrap = id("bl_pad");
        const uint32_t icon_leaf = id("bl_icon");
        const uint32_t top_row = id("bl_top_row");
        const uint32_t self_big = id("bl_self_big");
        const uint32_t self_small = id("bl_self_small");

        begin_frame(ctx, {.viewport_w = 600, .viewport_h = 300});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(500.0f), .height = Sizing::fit(), .gap = 12.0f});
            begin_box({.id = row_id, .axis = Axis::Row, .width = Sizing::fit(), .height = Sizing::fit(), .gap = 8.0f, .align_y = AlignY::Baseline});
                begin_box({.id = big_wrap, .width = Sizing::fit(), .height = Sizing::fit()});
                    text(str_lit("$48"), {.font_size_px = 32.0f, .wrap = false});
                end_box();
                begin_box({.id = small_wrap, .width = Sizing::fit(), .height = Sizing::fit()});
                    text(str_lit("/month"), {.font_size_px = 12.0f, .wrap = false});
                end_box();
                begin_box({.id = pad_wrap, .width = Sizing::fit(), .height = Sizing::fit(), .padding = Padding::xy(6.0f, 8.0f)});
                    text(str_lit("PRO"), {.font_size_px = 12.0f, .wrap = false});
                end_box();
                box({.id = icon_leaf, .width = Sizing::fixed(14.0f), .height = Sizing::fixed(14.0f), .background = Color::rgb_hex(0x6366F1)});
            end_box();

            begin_box({.id = top_row, .axis = Axis::Row, .width = Sizing::fit(), .height = Sizing::fit(), .gap = 8.0f, .align_y = AlignY::Top});
                begin_box({.id = self_big, .width = Sizing::fit(), .height = Sizing::fit(), .align_self = AlignSelf::Baseline});
                    text(str_lit("99"), {.font_size_px = 28.0f, .wrap = false});
                end_box();
                begin_box({.id = self_small, .width = Sizing::fit(), .height = Sizing::fit(), .align_self = AlignSelf::Baseline});
                    text(str_lit("%"), {.font_size_px = 12.0f, .wrap = false});
                end_box();
            end_box();
        end_box();
        end_frame(ctx);

        const Rect r_row = element_bounds(row_id);
        const Rect r_big = element_bounds(big_wrap);
        const Rect r_small = element_bounds(small_wrap);
        const Rect r_pad = element_bounds(pad_wrap);
        const Rect r_icon = element_bounds(icon_leaf);
        // Smaller text must sit strictly lower than larger text so their baselines match!
        check(r_small.y > r_big.y + 8.0f, __LINE__);
        // Padded 12px text wrapper has top padding 8px, so its box top is 8px above small_wrap's box top!
        check(std::fabs((r_pad.y + 8.0f) - r_small.y) < 0.75f, __LINE__);
        // Non-text leaf aligns its bottom edge with the row baseline (below small_wrap.y, above big_wrap bottom).
        check(r_icon.y + r_icon.h > r_small.y && r_icon.y + r_icon.h <= r_big.y + r_big.h + 0.5f, __LINE__);
        // Row height must fit the tallest baseline-aligned extent.
        check(r_row.h >= r_big.h - 0.5f, __LINE__);
        // AlignSelf::Baseline selectively aligns children in an AlignY::Top row.
        const Rect r_sb = element_bounds(self_big);
        const Rect r_ss = element_bounds(self_small);
        check(r_ss.y > r_sb.y + 6.0f, __LINE__);
    }

    // 4. Font weight slots & borderless TextInput / headless Modal hygiene.
    {
        check(is_font_loaded(ctx, kFontSans), __LINE__);
        check(is_font_loaded(ctx, kFontMedium), __LINE__);
        check(is_font_loaded(ctx, kFontSemiBold), __LINE__);
        check(is_font_loaded(ctx, kFontBold), __LINE__);
        check(is_font_loaded(ctx, kFontMono), __LINE__);

        // Borderless TextInput emits zero rect/shadow background prims even when focused.
        char buf[32] = "";
        const uint32_t bare_ti = id("bare_input");
        request_focus(bare_ti);
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 120});
        text_input({
            .id = bare_ti,
            .buffer = buf,
            .capacity = sizeof(buf),
            .width = Sizing::fixed(200.0f),
            .height = Sizing::fixed(32.0f),
            .background = Color::transparent(),
            .border_color = Color::transparent(),
            .focus_border_color = Color::transparent(),
            .border_width = 0.0f,
            .focus_border_width = 0.0f,
            .focus_glow_blur = 0.0f,
        });
        end_frame(ctx);
        uint32_t shadow_prims = 0u;
        uint32_t full_bg_rects = 0u;
        for (const Prim& p : frame_prims(ctx)) {
            const auto k = static_cast<PrimKind>(p.style.x & 0xFu);
            if (k == PrimKind::Shadow) ++shadow_prims;
            if (k == PrimKind::Rect && p.bounds.z >= 190.0f) ++full_bg_rects;
        }
        check(shadow_prims == 0u && full_bg_rects == 0u, __LINE__);

        // Headless Modal (empty title) omits forced titlebar padding.
        bool open = true;
        const uint32_t hm_id = id("headless_modal");
        const uint32_t hm_child = id("headless_modal_child");
        begin_frame(ctx, {.viewport_w = 500, .viewport_h = 300});
        if (begin_modal({.id = hm_id, .open = &open, .width_px = 300.0f})) {
            box({.id = hm_child, .width = Sizing::grow(), .height = Sizing::fixed(40.0f)});
            end_modal();
        }
        end_frame(ctx);
        const Rect rm = element_bounds(hm_id);
        const Rect rmc = element_bounds(hm_child);
        check(std::fabs(rmc.x - rm.x) < 0.5f && std::fabs(rmc.y - rm.y) < 0.5f &&
              std::fabs(rmc.w - rm.w) < 0.5f, __LINE__);
    }

    // 5. Gesture motion & FLIP: Windowed pointer velocity, spring impulse/handoff, Sheet flick, animate_children FLIP.
    {
        constexpr float kDt = 1.0f / 60.0f;

        // 5a. Windowed pointer velocity estimator: accurate active drag velocity + >90ms pause zeroing + press reset.
        for (int f = 0; f < 5; ++f) {
            begin_frame(ctx, {
                .viewport_w = 500, .viewport_h = 400, .dt_seconds = kDt,
                .pointer_pos = {100.0f + 20.0f * static_cast<float>(f), 200.0f - 10.0f * static_cast<float>(f)},
                .pointer_down = true,
            });
            end_frame(ctx);
        }
        const Vec2 v_active = pointer_velocity();
        check(std::fabs(v_active.x - 1200.0f) < 30.0f && std::fabs(v_active.y - (-600.0f)) < 30.0f, __LINE__);

        // Releasing at the exact same position 1 frame (16.7ms) after last move preserves flick velocity.
        begin_frame(ctx, {
            .viewport_w = 500, .viewport_h = 400, .dt_seconds = kDt,
            .pointer_pos = {180.0f, 160.0f},
            .pointer_down = false,
        });
        end_frame(ctx);
        const Vec2 v_release = pointer_velocity();
        check(std::fabs(v_release.x - 1200.0f) < 30.0f && std::fabs(v_release.y - (-600.0f)) < 30.0f, __LINE__);

        // Holding stationary for >90ms (6 more frames = 116.7ms total stationary) MUST return {0, 0}.
        for (int f = 0; f < 6; ++f) {
            begin_frame(ctx, {
                .viewport_w = 500, .viewport_h = 400, .dt_seconds = kDt,
                .pointer_pos = {180.0f, 160.0f},
                .pointer_down = false,
            });
            end_frame(ctx);
        }
        const Vec2 v_paused = pointer_velocity();
        check(v_paused.x == 0.0f && v_paused.y == 0.0f, __LINE__);

        // Fast hover swoop followed by a fresh press resets velocity to zero so clicks don't inherit hover swoop.
        for (int f = 0; f < 4; ++f) {
            begin_frame(ctx, {
                .viewport_w = 500, .viewport_h = 400, .dt_seconds = kDt,
                .pointer_pos = {200.0f + 25.0f * static_cast<float>(f), 160.0f},
                .pointer_down = false,
            });
            end_frame(ctx);
        }
        check(pointer_velocity().x > 1000.0f, __LINE__);
        begin_frame(ctx, {
            .viewport_w = 500, .viewport_h = 400, .dt_seconds = kDt,
            .pointer_pos = {275.0f, 160.0f},
            .pointer_down = true,
        });
        end_frame(ctx);
        check(pointer_velocity().x == 0.0f && pointer_velocity().y == 0.0f, __LINE__);

        // 5b. spring_handoff / spring_impulse / spring_vec2_handoff / spring_vec2_impulse: C1 continuity & overshoot.
        const uint32_t sp_fast = id("w2_sp_fast");
        const uint32_t sp_slow = id("w2_sp_slow");
        const uint32_t sp_v2 = id("w2_sp_v2");
        const SpringSpec underdamped = SpringSpec::bouncy();
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .dt_seconds = kDt});
        spring_handoff(sp_fast, 100.0f, 1800.0f);
        spring_handoff(sp_slow, 100.0f, 0.0f);
        spring_vec2_handoff(sp_v2, {10.0f, 20.0f}, {900.0f, -600.0f});
        const float p_fast0 = spring(sp_fast, 150.0f, underdamped);
        const float p_slow0 = spring(sp_slow, 150.0f, underdamped);
        const Vec2 v2_0 = spring_vec2(sp_v2, {50.0f, 0.0f}, underdamped);
        end_frame(ctx);
        // C1 continuity: fast handoff moves significantly ahead of slow handoff without teleporting to target.
        check(p_fast0 > 120.0f && p_fast0 < 150.0f && p_fast0 > p_slow0 + 15.0f, __LINE__);
        check(v2_0.x > 20.0f && v2_0.y < 14.0f, __LINE__);

        float peak_fast = p_fast0;
        float peak_slow = p_slow0;
        float cur_fast = p_fast0;
        for (int f = 0; f < 40; ++f) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .dt_seconds = kDt});
            cur_fast = spring(sp_fast, 150.0f, underdamped);
            const float cur_slow = spring(sp_slow, 150.0f, underdamped);
            (void)spring_vec2(sp_v2, {50.0f, 0.0f}, underdamped);
            end_frame(ctx);
            if (cur_fast > peak_fast) peak_fast = cur_fast;
            if (cur_slow > peak_slow) peak_slow = cur_slow;
        }
        // Underdamped fast flick must genuinely overshoot target and strictly exceed zero-velocity overshoot.
        check(peak_fast > 165.0f && peak_fast > peak_slow + 10.0f, __LINE__);

        // Mid-flight interruption & impulse continuity:
        const float before_interrupt = cur_fast;
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .dt_seconds = kDt});
        spring_impulse(sp_fast, -1200.0f);
        spring_vec2_impulse(sp_v2, {-500.0f, 500.0f});
        const float after_interrupt = spring(sp_fast, 50.0f, underdamped);
        const Vec2 v2_imp = spring_vec2(sp_v2, {50.0f, 0.0f}, underdamped);
        end_frame(ctx);
        check(after_interrupt < before_interrupt && std::fabs(after_interrupt - before_interrupt) < 40.0f, __LINE__);
        check(v2_imp.x < 50.0f && v2_imp.y > 0.0f, __LINE__);
        for (int f = 0; f < 90; ++f) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .dt_seconds = kDt});
            cur_fast = spring(sp_fast, 50.0f, underdamped);
            end_frame(ctx);
        }
        check(std::fabs(cur_fast - 50.0f) < 0.05f, __LINE__);

        // 5c. Container-level animate_children automatic keyed list reorder FLIP + layout_handoff_offset.
        const uint32_t list_id = id("w2_anim_list");
        const uint32_t row_a = id("w2_row_a");
        const uint32_t row_b = id("w2_row_b");
        const uint32_t col_a = Color::rgb_hex(0xE11D48).pack_rgba8();
        const uint32_t col_b = Color::rgb_hex(0x059669).pack_rgba8();
        const auto find_rect_y = [&](uint32_t packed_col, float* out_y) noexcept -> bool {
            for (const Prim& p : frame_prims(ctx)) {
                if (static_cast<PrimKind>(p.style.x & 0xFu) == PrimKind::Rect && p.style.y == packed_col) {
                    *out_y = p.bounds.y;
                    return true;
                }
            }
            return false;
        };
        const auto draw_list = [&](bool swapped, bool handoff_b) noexcept {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .dt_seconds = kDt});
            if (handoff_b) {
                layout_handoff_offset(row_b, {0.0f, 70.0f}, {0.0f, 600.0f});
            }
            begin_box({
                .id = list_id, .axis = Axis::Col,
                .width = Sizing::fixed(240.0f), .height = Sizing::fit(),
                .gap = 8.0f,
                .transition = SpringSpec::fluid(),
                .animate_children = true,
            });
                if (!swapped) {
                    box({.id = row_a, .width = Sizing::grow(), .height = Sizing::fixed(40.0f), .background = Color::rgb_hex(0xE11D48)});
                    box({.id = row_b, .width = Sizing::grow(), .height = Sizing::fixed(40.0f), .background = Color::rgb_hex(0x059669)});
                } else {
                    box({.id = row_b, .width = Sizing::grow(), .height = Sizing::fixed(40.0f), .background = Color::rgb_hex(0x059669)});
                    box({.id = row_a, .width = Sizing::grow(), .height = Sizing::fixed(40.0f), .background = Color::rgb_hex(0xE11D48)});
                }
            end_box();
            end_frame(ctx);
        };
        draw_list(false, false);
        float ya0 = -1.0f, yb0 = -1.0f;
        check(find_rect_y(col_a, &ya0) && find_rect_y(col_b, &yb0), __LINE__);
        check(std::fabs(ya0 - 0.0f) < 0.5f && std::fabs(yb0 - 48.0f) < 0.5f, __LINE__);

        // Swap order -> both children automatically FLIP without child animate_layout=true!
        draw_list(true, false);
        float ya1 = -1.0f, yb1 = -1.0f;
        check(find_rect_y(col_a, &ya1) && find_rect_y(col_b, &yb1), __LINE__);
        check(ya1 > 0.5f && ya1 < 47.0f && yb1 > 0.5f && yb1 < 47.0f, __LINE__);
        check(frame_stats(ctx).active_animations > 0u, __LINE__);

        for (int f = 0; f < 60; ++f) draw_list(true, false);
        float ya_end = -1.0f, yb_end = -1.0f;
        check(find_rect_y(col_a, &ya_end) && find_rect_y(col_b, &yb_end), __LINE__);
        check(std::fabs(ya_end - 48.0f) < 0.5f && std::fabs(yb_end - 0.0f) < 0.5f, __LINE__);

        // layout_handoff_offset injects release visual offset + momentum into row_b (currently at y=0).
        draw_list(true, true);
        float yb_ho0 = -1.0f;
        check(find_rect_y(col_b, &yb_ho0), __LINE__);
        // Started at target(0) + offset(70) with +600 px/s downward velocity -> stays > 60 on frame 1!
        check(yb_ho0 > 60.0f, __LINE__);
        for (int f = 0; f < 75; ++f) draw_list(true, false);
        float yb_ho_end = -1.0f;
        check(find_rect_y(col_b, &yb_ho_end) && std::fabs(yb_ho_end - 0.0f) < 0.5f, __LINE__);

        // 5d. Sheet flick-to-dismiss (>650 px/s) vs pause-then-release (no phantom flick).
        const uint32_t sh_id = id("w2_flick_sheet");
        bool sh_open = true;
        uint32_t sh_snap = 1u;
        const auto run_sheet = [&](Vec2 ptr, bool down) noexcept {
            begin_frame(ctx, {
                .viewport_w = 400, .viewport_h = 400, .dt_seconds = kDt,
                .pointer_pos = ptr, .pointer_down = down,
            });
            SheetDesc sd = {
                .id = sh_id,
                .open = &sh_open,
                .edge = SheetEdge::Bottom,
                .extent_px = 240.0f,
                .snap_points = {0.4f, 1.0f},
                .snap_count = 2u,
                .snap_index = &sh_snap,
                .motion = SpringSpec::fluid(),
                .show_handle = true,
            };
            if (begin_sheet(sd)) {
                box({.width = Sizing::grow(), .height = Sizing::fixed(40.0f)});
                end_sheet();
            }
            end_frame(ctx);
        };
        for (int f = 0; f < 60; ++f) run_sheet({-10.0f, -10.0f}, false);
        check(sh_open && std::fabs(element_bounds(sh_id).y - 160.0f) < 1.0f, __LINE__);

        // Drag handle down 40px, then pause >90ms (7 frames stationary) before release -> MUST stay open!
        run_sheet({200.0f, 170.0f}, true);
        run_sheet({200.0f, 190.0f}, true);
        run_sheet({200.0f, 210.0f}, true);
        for (int f = 0; f < 7; ++f) run_sheet({200.0f, 210.0f}, true);
        run_sheet({200.0f, 210.0f}, false);
        check(sh_open && sh_snap == 1u, __LINE__);
        for (int f = 0; f < 50; ++f) run_sheet({-10.0f, -10.0f}, false);

        // Fast downward flick (20px/frame = 1200 px/s > 650 px/s) for 3 frames -> MUST flick-dismiss even without 0.0 snap!
        run_sheet({200.0f, 170.0f}, true);
        run_sheet({200.0f, 190.0f}, true);
        run_sheet({200.0f, 210.0f}, true);
        run_sheet({200.0f, 230.0f}, false);
        check(!sh_open, __LINE__);
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

inline bool verify_consumer_ui_gpu() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    set_current_context(ctx);
    bool ok = true;
    const auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            ok = false;
            std::fprintf(stderr, "checks_consumer_ui GPU failed at line %d\n", line);
        }
    };

    constexpr uint32_t kIconCount = static_cast<uint32_t>(sizeof(kConsumerBuiltinIcons) / sizeof(kConsumerBuiltinIcons[0]));
    uint16_t icon_slots[kIconCount] = {};
    for (uint32_t i = 0u; i < kIconCount; ++i) {
        icon_slots[i] = builtin_icon(ctx, str_cstr(kConsumerBuiltinIcons[i]));
        check(icon_slots[i] != kInvalidIcon, __LINE__);
    }

    const Theme t = Theme::dark();
    constexpr uint32_t kW = 960u;
    constexpr uint32_t kH = 620u;
    const uint32_t w400_id = id("spec_w400");
    const uint32_t w500_id = id("spec_w500");
    const uint32_t w600_id = id("spec_w600");
    const uint32_t w700_id = id("spec_w700");
    uint32_t cell_ids[kIconCount] = {};
    for (uint32_t i = 0u; i < kIconCount; ++i) cell_ids[i] = id("spec_ic", i);

    begin_frame(ctx, {.viewport_w = kW, .viewport_h = kH});
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::fixed(static_cast<float>(kW)),
        .height = Sizing::fixed(static_cast<float>(kH)),
        .padding = Padding::all(20.0f),
        .gap = 14.0f,
        .background = t.bg_canvas,
    });
        // Row 1: Optical weight ladder (400 / 500 / 600 / 700) + Baseline pricing + Absolute card
        begin_box({.axis = Axis::Row, .width = Sizing::grow(), .height = Sizing::fit(), .gap = 14.0f});
            // Weight ladder card
            begin_box({
                .axis = Axis::Col,
                .width = Sizing::fixed(340.0f), .height = Sizing::fixed(124.0f),
                .padding = Padding::all(14.0f), .gap = 6.0f,
                .background = t.bg_surface,
                .border_color = t.border_subtle, .border_width = 1.0f,
                .radius = Corners::all(t.radius_panel_px),
                .continuous_corners = true,
            });
                begin_box({.id = w400_id, .width = Sizing::grow(), .height = Sizing::fit()});
                    text(str_lit("Regular 400 — Hamburgefonstiv"), {.color = t.text_primary, .font_size_px = 15.0f, .font_id = kFontSans, .wrap = false});
                end_box();
                begin_box({.id = w500_id, .width = Sizing::grow(), .height = Sizing::fit()});
                    text(str_lit("Medium 500 — Hamburgefonstiv"), {.color = t.text_primary, .font_size_px = 15.0f, .font_id = kFontMedium, .wrap = false});
                end_box();
                begin_box({.id = w600_id, .width = Sizing::grow(), .height = Sizing::fit()});
                    text(str_lit("SemiBold 600 — Hamburgefonstiv"), {.color = t.text_primary, .font_size_px = 15.0f, .font_id = kFontSemiBold, .wrap = false});
                end_box();
                begin_box({.id = w700_id, .width = Sizing::grow(), .height = Sizing::fit()});
                    text(str_lit("Bold 700 — Hamburgefonstiv"), {.color = t.text_primary, .font_size_px = 15.0f, .font_id = kFontBold, .wrap = false});
                end_box();
            end_box();

            // Baseline alignment card
            begin_box({
                .axis = Axis::Col,
                .width = Sizing::fixed(280.0f), .height = Sizing::fixed(124.0f),
                .padding = Padding::all(14.0f), .gap = 10.0f,
                .background = t.bg_surface,
                .border_color = t.border_subtle, .border_width = 1.0f,
                .radius = Corners::all(t.radius_panel_px),
                .continuous_corners = true,
            });
                text(str_lit("AlignY::Baseline"), {.color = t.text_muted, .font_size_px = 12.0f, .font_id = kFontMedium, .wrap = false});
                begin_box({.axis = Axis::Row, .width = Sizing::grow(), .height = Sizing::fit(), .gap = 6.0f, .align_y = AlignY::Baseline});
                    text(str_lit("$48"), {.color = t.text_primary, .font_size_px = 32.0f, .font_id = kFontSemiBold, .wrap = false});
                    text(str_lit("/month"), {.color = t.text_muted, .font_size_px = 13.0f, .font_id = kFontSans, .wrap = false});
                    begin_box({
                        .width = Sizing::fit(), .height = Sizing::fit(),
                        .padding = Padding::xy(6.0f, 2.0f),
                        .background = Color::rgba8(t.accent.r, t.accent.g, t.accent.b, 38u),
                        .radius = Corners::all(4.0f),
                    });
                        text(str_lit("PRO"), {.color = t.accent, .font_size_px = 11.0f, .font_id = kFontSemiBold, .wrap = false});
                    end_box();
                end_box();
            end_box();

            // PositionMode::Absolute card (inset-0 scrim + corner badge + bottom pill bar)
            begin_box({
                .axis = Axis::Col,
                .width = Sizing::grow(), .height = Sizing::fixed(124.0f),
                .padding = Padding::all(14.0f), .gap = 6.0f,
                .background = t.bg_surface,
                .border_color = t.border_subtle, .border_width = 1.0f,
                .radius = Corners::all(t.radius_panel_px),
                .clip_children = true,
                .continuous_corners = true,
            });
                box({
                    .background = Color::rgba8(99, 102, 241, 24),
                    .z_index = -1,
                    .gradient = {
                        .kind = GradientKind::Linear,
                        .oklab = false,
                        .dir = {0.0f, 1.0f},
                        .stop_count = 2u,
                        .stops = {{Color::rgba8(99, 102, 241, 24), 0.0f}, {Color::rgba8(16, 185, 129, 8), 1.0f}},
                    },
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::all(0.0f),
                });
                text(str_lit("PositionMode::Absolute"), {.color = t.text_primary, .font_size_px = 14.0f, .font_id = kFontSemiBold, .wrap = false});
                text(str_lit("inset-0 scrim + top-right badge"), {.color = t.text_muted, .font_size_px = 12.0f, .wrap = false});
                begin_box({
                    .width = Sizing::fit(), .height = Sizing::fit(),
                    .padding = Padding::xy(7.0f, 3.0f),
                    .background = t.accent,
                    .radius = Corners::all(99.0f),
                    .z_index = 10,
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(10.0f, 10.0f, 0.0f, 0.0f, InsetFlag_Top | InsetFlag_Right),
                });
                    text(str_lit("NEW"), {.color = Color::rgb_hex(0xFFFFFF), .font_size_px = 10.0f, .font_id = kFontBold, .wrap = false});
                end_box();
                begin_box({
                    .axis = Axis::Row,
                    .height = Sizing::fixed(24.0f),
                    .padding = Padding::xy(10.0f, 0.0f),
                    .align_y = AlignY::Center,
                    .background = Color::rgba8(255, 255, 255, 12),
                    .radius = Corners::all(6.0f),
                    .z_index = 5,
                    .position_mode = PositionMode::Absolute,
                    .insets = Insets::trbl(0.0f, 12.0f, 10.0f, 12.0f, InsetFlag_Left | InsetFlag_Right | InsetFlag_Bottom),
                });
                    text(str_lit("inset-x-12 bottom-10 stretched bar"), {.color = t.text_secondary, .font_size_px = 11.0f, .font_id = kFontMono, .wrap = false});
                end_box();
            end_box();
        end_box();

        // Row 2: Complete 70-icon built-in Lucide-style vector icon sheet (10 cols x 7 rows)
        begin_box({
            .axis = Axis::Col,
            .width = Sizing::grow(), .height = Sizing::grow(),
            .padding = Padding::all(12.0f), .gap = 6.0f,
            .background = t.bg_surface,
            .border_color = t.border_subtle, .border_width = 1.0f,
            .radius = Corners::all(t.radius_panel_px),
            .grid_columns = 10u,
            .continuous_corners = true,
        });
            for (uint32_t i = 0u; i < kIconCount; ++i) {
                begin_box({
                    .id = cell_ids[i],
                    .axis = Axis::Col,
                    .width = Sizing::grow(), .height = Sizing::fixed(54.0f),
                    .padding = Padding::xy(2.0f, 5.0f), .gap = 4.0f,
                    .align_x = AlignX::Center, .align_y = AlignY::Center,
                    .background = t.bg_elevated,
                    .radius = Corners::all(6.0f),
                });
                    icon({.icon_id = icon_slots[i], .size_px = 20.0f, .color = t.text_primary});
                    text(str_cstr(kConsumerBuiltinIcons[i]), {.color = t.text_muted, .font_size_px = 9.0f, .wrap = false, .ellipsis = true});
                end_box();
            }
        end_box();
    end_box();
    end_frame(ctx);

    const FrameStats st = frame_stats(ctx);
    check(st.prim_count > 0u && st.slug_curve_count > 0u, __LINE__);

    struct AuditState {
        Rect w_rects[4];
        Rect icon_rects[kIconCount];
        uint64_t w_ink[4];
        uint32_t icon_bright[kIconCount];
    } audit = {};
    audit.w_rects[0] = element_bounds(w400_id);
    audit.w_rects[1] = element_bounds(w500_id);
    audit.w_rects[2] = element_bounds(w600_id);
    audit.w_rects[3] = element_bounds(w700_id);
    for (uint32_t i = 0u; i < kIconCount; ++i) audit.icon_rects[i] = element_bounds(cell_ids[i]);

    const bool read_ok = render_headless_pixels(
        ctx,
        ReadPixelsDesc{
            .frame_width = kW,
            .frame_height = kH,
            .clear_color = t.bg_canvas,
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                auto* a = static_cast<AuditState*>(ud);
                const auto sum_ink = [&](Rect r, uint32_t* out_bright) noexcept -> uint64_t {
                    const uint32_t x0 = (r.x > 0.0f) ? static_cast<uint32_t>(r.x) : 0u;
                    const uint32_t y0 = (r.y > 0.0f) ? static_cast<uint32_t>(r.y) : 0u;
                    const uint32_t x1 = (r.x + r.w < static_cast<float>(w)) ? static_cast<uint32_t>(r.x + r.w) : w;
                    const uint32_t y1 = (r.y + r.h < static_cast<float>(h)) ? static_cast<uint32_t>(r.y + r.h) : h;
                    uint64_t acc = 0u;
                    uint32_t bright = 0u;
                    for (uint32_t y = y0; y < y1; ++y) {
                        const uint8_t* row = rgba + size_t(y) * pitch;
                        for (uint32_t x = x0; x < x1; ++x) {
                            const uint32_t lum = (uint32_t(row[x * 4u + 0u]) + uint32_t(row[x * 4u + 1u]) + uint32_t(row[x * 4u + 2u])) / 3u;
                            if (lum > 48u) acc += (lum - 48u);
                            if (lum > 110u) ++bright;
                        }
                    }
                    if (out_bright) *out_bright = bright;
                    return acc;
                };
                for (uint32_t k = 0u; k < 4u; ++k) {
                    a->w_ink[k] = sum_ink(a->w_rects[k], nullptr);
                }
                for (uint32_t i = 0u; i < kIconCount; ++i) {
                    Rect ic_box = a->icon_rects[i];
                    ic_box.h = 30.0f; // Upper icon region of each cell (excludes label text below).
                    (void)sum_ink(ic_box, &a->icon_bright[i]);
                }
                return true;
            },
            .user_data = &audit,
        });
    check(read_ok, __LINE__);
    // All 70 built-in icons must actually draw visible geometry in their cell!
    for (uint32_t i = 0u; i < kIconCount; ++i) {
        if (audit.icon_bright[i] < 8u) {
            std::fprintf(stderr, "checks_consumer_ui GPU: built-in icon '%s' rendered too few pixels (%u)\n",
                         kConsumerBuiltinIcons[i], audit.icon_bright[i]);
            ok = false;
        }
    }
    // Weight progression: Regular (400) < SemiBold (600) <= Bold (700), and all weights visible.
    check(audit.w_ink[0] > 5000u && audit.w_ink[1] > audit.w_ink[0] &&
          audit.w_ink[2] >= audit.w_ink[1] && audit.w_ink[3] > audit.w_ink[0], __LINE__);
    // Flat multi-color UI + 70 Slug icons must stay within the single-digit draw call budget (<= 8 DC).
    check(frame_stats(ctx).draw_call_count > 0u && frame_stats(ctx).draw_call_count <= 8u, __LINE__);

    if (const char* dump_path = std::getenv("ETCH_CONSUMER_SPECIMEN_PNG"); dump_path && dump_path[0]) {
        std::printf("Consumer specimen metrics: dc=%u prims=%u slug_curves=%u ink=[400:%llu 500:%llu 600:%llu 700:%llu]\n",
                    frame_stats(ctx).draw_call_count, frame_stats(ctx).prim_count, frame_stats(ctx).slug_curve_count,
                    static_cast<unsigned long long>(audit.w_ink[0]),
                    static_cast<unsigned long long>(audit.w_ink[1]),
                    static_cast<unsigned long long>(audit.w_ink[2]),
                    static_cast<unsigned long long>(audit.w_ink[3]));
        (void)render_headless_png(ctx, kW, kH, dump_path, t.bg_canvas);
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}
