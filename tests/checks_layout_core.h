#pragma once

#include "etch/etch.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstring>

inline bool verify_grid_overlap(etch::Context* ctx, bool read_pixels) noexcept {
    using namespace etch;
    const GridTrack overlay_columns[] = {GridTrack::px(40), GridTrack::px(40)};
    const uint32_t upper = id("grid_overlay_upper"), lower = id("grid_overlay_lower");
    for (int frame = 0; frame < 2; ++frame) {
        begin_frame(ctx, {.viewport_w = 96, .viewport_h = 64, .pointer_pos = {55, 10}});
        begin_box({.width = Sizing::fixed(80), .height = Sizing::fixed(40), .grid_tracks = overlay_columns});
        box({.id = upper, .width = Sizing::fixed(40), .height = Sizing::fixed(40), .background = Color::rgb_hex(0xe00010),
            .z_index = 20, .grid_col_start = 2, .grid_row_start = 1});
        box({.id = lower, .width = Sizing::fixed(40), .height = Sizing::fixed(40), .background = Color::rgb_hex(0x0000dc),
            .grid_col_start = 2, .grid_row_start = 1});
        end_box();
        end_frame(ctx);
    }
    const Rect top = element_bounds(upper), bottom = element_bounds(lower);
    if (top.x != 40 || top.y != 0 || top.w != 40 || top.h != 40 ||
        bottom.x != top.x || bottom.y != top.y || bottom.w != top.w || bottom.h != top.h ||
        topmost_hovered_id() != upper) return false;
    if (!read_pixels) return true;
    uint8_t pixel[4] = {};
    return render_headless_pixels(ctx, {.frame_width=96, .frame_height=64, .x=55, .y=10, .width=1, .height=1,
        .receive=[](const uint8_t* rgba, uint32_t, uint32_t, uint32_t, void* out) noexcept {
            std::memcpy(out, rgba, 4); return true;
        }, .user_data=pixel}) && pixel[0] > 200 && pixel[2] < 40;
}

inline bool verify_layout_core_cpu() noexcept {
    using namespace etch;
    bool ok = true;
    const auto check = [&](bool pass, int line) noexcept {
        if (!pass) {
            ok = false;
            std::fprintf(stderr, "layout_core_cpu check line %d failed\n", line);
        }
    };
    const auto near_f = [](float a, float b, float eps = 0.25f) noexcept {
        return std::fabs(a - b) <= eps;
    };

    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;

    // 1. Flexbox Justify (SpaceBetween / SpaceAround / SpaceEvenly), weighted flex_grow,
    //    flex_shrink, AlignSelf, margin, and sub-pixel float padding/gap.
    {
        begin_frame(ctx, {.viewport_w = 500, .viewport_h = 400});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(500), .height = Sizing::fixed(400)});

        // SpaceBetween: 300px wide, 3x 40px children -> x = 0, 130, 260
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300), .height = Sizing::fixed(30), .justify = Justify::SpaceBetween});
        box({.id = id("p2_sb0"), .width = Sizing::fixed(40), .height = Sizing::fixed(20)});
        box({.id = id("p2_sb1"), .width = Sizing::fixed(40), .height = Sizing::fixed(20)});
        box({.id = id("p2_sb2"), .width = Sizing::fixed(40), .height = Sizing::fixed(20)});
        end_box();

        // SpaceAround: 300px wide, 2x 50px children -> leftover=200, slot=100 -> x = 50, 200
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300), .height = Sizing::fixed(30), .justify = Justify::SpaceAround});
        box({.id = id("p2_sa0"), .width = Sizing::fixed(50), .height = Sizing::fixed(20)});
        box({.id = id("p2_sa1"), .width = Sizing::fixed(50), .height = Sizing::fixed(20)});
        end_box();

        // SpaceEvenly: 300px wide, 2x 60px children -> leftover=180, step=60 -> x = 60, 180
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300), .height = Sizing::fixed(30), .justify = Justify::SpaceEvenly});
        box({.id = id("p2_se0"), .width = Sizing::fixed(60), .height = Sizing::fixed(20)});
        box({.id = id("p2_se1"), .width = Sizing::fixed(60), .height = Sizing::fixed(20)});
        end_box();

        // Weighted flex_grow (1:3 across 400px -> 100px and 300px) + AlignSelf + Margin
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(400), .height = Sizing::fixed(60)});
        box({.id = id("p2_fg1"), .width = Sizing::grow(), .height = Sizing::fixed(20), .align_self = AlignSelf::Center, .flex_grow = 1.0f});
        box({.id = id("p2_fg3"), .width = Sizing::grow(), .height = Sizing::fixed(20), .align_self = AlignSelf::End, .flex_grow = 3.0f});
        end_box();

        // flex_shrink: 200px container, two 150px Fit children (min_w = 0 via shrink_width).
        // First has flex_shrink=0 (stays 150), second has flex_shrink=1 (shrinks to 50).
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(200), .height = Sizing::fixed(30)});
        begin_box({.id = id("p2_fs0"), .width = Sizing::fit(), .height = Sizing::fixed(20), .shrink_width = true, .flex_shrink = 0.0f});
        box({.width = Sizing::fixed(150), .height = Sizing::fixed(20)});
        end_box();
        begin_box({.id = id("p2_fs1"), .width = Sizing::fit(), .height = Sizing::fixed(20), .shrink_width = true, .flex_shrink = 1.0f});
        box({.width = Sizing::fixed(150), .height = Sizing::fixed(20)});
        end_box();
        end_box();

        // Float sub-pixel padding + gap + margin
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(200), .height = Sizing::fixed(40), .padding = {12.5f, 12.5f, 4.5f, 4.5f}, .gap = 3.5f});
        box({.id = id("p2_fp0"), .width = Sizing::fixed(20), .height = Sizing::fixed(10), .margin = {2.5f, 1.5f, 0.0f, 0.0f}});
        box({.id = id("p2_fp1"), .width = Sizing::fixed(20), .height = Sizing::fixed(10)});
        end_box();

        end_box();
        end_frame(ctx);

        const Rect sb0 = element_bounds(id("p2_sb0"));
        const Rect sb1 = element_bounds(id("p2_sb1"));
        const Rect sb2 = element_bounds(id("p2_sb2"));
        check(near_f(sb0.x, 0.0f) && near_f(sb1.x, 130.0f) && near_f(sb2.x, 260.0f), __LINE__);

        const Rect sa0 = element_bounds(id("p2_sa0"));
        const Rect sa1 = element_bounds(id("p2_sa1"));
        check(near_f(sa0.x, 50.0f) && near_f(sa1.x, 200.0f), __LINE__);

        const Rect se0 = element_bounds(id("p2_se0"));
        const Rect se1 = element_bounds(id("p2_se1"));
        check(near_f(se0.x, 60.0f) && near_f(se1.x, 180.0f), __LINE__);

        const Rect fg1 = element_bounds(id("p2_fg1"));
        const Rect fg3 = element_bounds(id("p2_fg3"));
        check(near_f(fg1.w, 100.0f) && near_f(fg3.w, 300.0f), __LINE__);
        check(near_f(fg1.y - 90.0f, 20.0f) && near_f(fg3.y - 90.0f, 40.0f), __LINE__);

        const Rect fs0 = element_bounds(id("p2_fs0"));
        const Rect fs1 = element_bounds(id("p2_fs1"));
        check(near_f(fs0.w, 150.0f) && near_f(fs1.w, 50.0f), __LINE__);

        const Rect fp0 = element_bounds(id("p2_fp0"));
        const Rect fp1 = element_bounds(id("p2_fp1"));
        // fp0.x = 12.5 + 2.5 = 15.0; fp1.x = 15.0 + 20.0 + 1.5 + 3.5 = 40.0
        check(near_f(fp0.x, 15.0f, 0.05f) && near_f(fp1.x, 40.0f, 0.05f), __LINE__);
    }

    // 2. Full 2D Grid with explicit grid_row_tracks + grid_row_span=2 + grid_col_span=2
    {
        const GridTrack col_tracks[3] = {GridTrack::px(80.0f), GridTrack::fr(1.0f), GridTrack::fr(2.0f)};
        const GridTrack row_tracks[2] = {GridTrack::px(40.0f), GridTrack::px(60.0f)};
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200});
        // Total inner width = 380 - 2*10 = 360 -> col0=80, remaining=280 -> col1=93.33, col2=186.67
        // Total height = 40 + 10 + 60 = 110
        begin_box({.width = Sizing::fixed(380), .height = Sizing::fixed(110), .gap = 10.0f, .row_gap = 10.0f,
            .grid_tracks = col_tracks, .grid_row_tracks = row_tracks});
        // Cell (0,0) spanning 2 rows -> x=0, y=0, w=80, h=110
        box({.id = id("p2_g_span"), .width = Sizing::grow(), .height = Sizing::grow(), .grid_row_span = 2});
        // Cell (0,1..2) spanning 2 cols -> x=90, y=0, w=290, h=40
        box({.id = id("p2_g_top"), .width = Sizing::grow(), .height = Sizing::grow(), .grid_col_span = 2});
        // Cell (1,1) auto-flows past occupied (1,0) -> x=90, y=50, w=93.33, h=60
        box({.id = id("p2_g_b1"), .width = Sizing::grow(), .height = Sizing::grow()});
        // Cell (1,2) -> x=193.33, y=50, w=186.67, h=60
        box({.id = id("p2_g_b2"), .width = Sizing::grow(), .height = Sizing::grow()});
        end_box();
        end_frame(ctx);

        const Rect gs = element_bounds(id("p2_g_span"));
        const Rect gt = element_bounds(id("p2_g_top"));
        const Rect b1 = element_bounds(id("p2_g_b1"));
        const Rect b2 = element_bounds(id("p2_g_b2"));
        check(near_f(gs.x, 0.0f) && near_f(gs.y, 0.0f) && near_f(gs.w, 80.0f) && near_f(gs.h, 110.0f), __LINE__);
        check(near_f(gt.x, 90.0f) && near_f(gt.y, 0.0f) && near_f(gt.w, 290.0f) && near_f(gt.h, 40.0f), __LINE__);
        check(near_f(b1.x, 90.0f) && near_f(b1.y, 50.0f) && near_f(b1.w, 93.33f, 0.5f) && near_f(b1.h, 60.0f), __LINE__);
        check(near_f(b2.x, 193.33f, 0.5f) && near_f(b2.y, 50.0f) && near_f(b2.w, 186.67f, 0.5f) && near_f(b2.h, 60.0f), __LINE__);
    }

    // Resizing an inspector must move its fixed-size controls with their tracks,
    // not collapse percentage/fractional rows to the controls' own heights.
    {
        const uint32_t body = id("grid_inspector_body"), apply = id("grid_inspector_apply");
        const GridTrack rows[] = {GridTrack::percent(.25f), GridTrack::fr(), GridTrack::px(40)};
        for (uint32_t h : {220u, 420u}) {
            for (int frame = 0; frame < 2; ++frame) {
                begin_frame(ctx, {.viewport_w = 240, .viewport_h = h, .pointer_pos = {12, float(h - 32)}});
                begin_box({.width = Sizing::fixed(240), .height = Sizing::fixed(float(h)), .row_gap = 10,
                    .grid_columns = 1, .grid_row_tracks = rows});
                box({.width = Sizing::grow(), .height = Sizing::fixed(24)});
                box({.id = body, .width = Sizing::grow(), .height = Sizing::fixed(32)});
                button({.id = apply, .label = str_lit("Apply"), .width = Sizing::fixed(80), .height = Sizing::fixed(26)});
                end_box();
                end_frame(ctx);
            }
            check(near_f(element_bounds(body).y, float(h - 20) * .25f + 10), __LINE__);
            check(near_f(element_bounds(apply).y, float(h - 40)) && hovered(apply), __LINE__);
        }

        // Rows not explicitly sized remain content-sized, even with spare grid height.
        const GridTrack header[] = {GridTrack::px(30)};
        begin_frame(ctx, {.viewport_w = 240, .viewport_h = 400});
        begin_box({.width = Sizing::fixed(240), .height = Sizing::fixed(400), .row_gap = 5,
            .grid_columns = 1, .grid_row_tracks = header});
        box({.height = Sizing::fixed(10)});
        box({.id = body, .height = Sizing::fixed(17)});
        box({.id = apply, .height = Sizing::fixed(26)});
        end_box();
        end_frame(ctx);
        check(near_f(element_bounds(body).y, 35) && near_f(element_bounds(apply).y, 57), __LINE__);
    }

    check(verify_grid_overlap(ctx, false), __LINE__);

    // Definite axes reserve space before auto items, independent of declaration order.
    for (bool dense : {false, true}) {
        const GridTrack columns[] = {GridTrack::px(20), GridTrack::px(20), GridTrack::px(20), GridTrack::px(20)};
        const GridTrack rows[] = {GridTrack::px(12), GridTrack::px(12), GridTrack::px(12)};
        begin_frame(ctx, {.viewport_w = 100, .viewport_h = 100});
        begin_box({.width = Sizing::fixed(80), .row_gap = 2, .grid_tracks = columns, .grid_row_tracks = rows,
            .grid_auto_dense = dense});
        box({.id = id("grid_wide"), .width = Sizing::grow(), .height = Sizing::fixed(12), .grid_col_span = 3});
        box({.id = id("grid_hole"), .width = Sizing::grow(), .height = Sizing::fixed(12)});
        box({.id = id("grid_last_col"), .width = Sizing::grow(), .height = Sizing::fixed(12), .grid_col_start = -1, .grid_row_start = 1});
        box({.id = id("grid_reserve"), .width = Sizing::grow(), .height = Sizing::fixed(12), .grid_col_start = 2, .grid_row_start = 1});
        box({.id = id("grid_row"), .width = Sizing::grow(), .height = Sizing::fixed(12), .grid_row_start = -1});
        box({.id = id("grid_tail"), .width = Sizing::grow(), .height = Sizing::fixed(8),
            .grid_col_span = 2, .grid_col_start = -2, .grid_row_start = 6});
        box({.id = id("grid_pinned_col"), .width = Sizing::grow(), .height = Sizing::fixed(12), .grid_col_start = 2});
        end_box();
        end_frame(ctx);
        const Rect wide = element_bounds(id("grid_wide"));
        const Rect hole = element_bounds(id("grid_hole"));
        const Rect row = element_bounds(id("grid_row"));
        const Rect tail = element_bounds(id("grid_tail"));
        const Rect pinned = element_bounds(id("grid_pinned_col"));
        check(near_f(wide.x, 0) && near_f(wide.y, 14) && near_f(wide.w, 60), __LINE__);
        check(near_f(hole.x, dense ? 0.f : 60.f) && near_f(hole.y, dense ? 0.f : 14.f), __LINE__);
        check(near_f(element_bounds(id("grid_last_col")).x, 60) && near_f(element_bounds(id("grid_reserve")).x, 20), __LINE__);
        check(near_f(row.x, 0) && near_f(row.y, 28), __LINE__);
        check(near_f(tail.x, 40) && near_f(tail.w, 40) && near_f(tail.y, 46), __LINE__);
        check(near_f(pinned.x, 20) && near_f(pinned.y, 28), __LINE__);
    }

    // Exercise the same 30,000 cells with automatic and explicit placement.
    for (bool explicit_cells : {false, true}) {
        constexpr int rows = 200, columns = 150;
        const uint32_t last_id = id("grid_benchmark_last");
        begin_frame(ctx, {.viewport_w=800, .viewport_h=600});
        begin_box({.width=Sizing::fixed(750), .height=Sizing::fixed(400), .grid_columns=columns});
        BoxDesc cell{.width=Sizing::fixed(5), .height=Sizing::fixed(2)};
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                cell.id = (r == rows - 1 && c == columns - 1) ? last_id : 0u;
                if (explicit_cells) {
                    cell.grid_row_start = static_cast<int16_t>(r + 1);
                    cell.grid_col_start = static_cast<int16_t>(c + 1);
                }
                box(cell);
            }
        }
        end_box();
        end_frame(ctx);
        const Rect last = element_bounds(last_id);
        check(last.x == 745 && last.y == 398 && last.w == 5 && last.h == 2, __LINE__);
        const FrameStats stats = frame_stats(ctx);
        std::printf("grid_150x200 %s layout_us=%.1f arena_peak_bytes=%zu\n",
            explicit_cells ? "explicit" : "auto", stats.layout_ms * 1000.0, stats.arena_peak_bytes);
    }

    // 3. > 16,384 elements in a single frame (proves zero Clay fixed element cap)
    {
        constexpr uint32_t kStressCount = 20000u;
        begin_frame(ctx, {.viewport_w = 300, .viewport_h = 200});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(200), .height = Sizing::fit()});
        for (uint32_t i = 0; i < kStressCount; ++i) {
            box({.id = (i == kStressCount - 1u) ? id("p2_last_20k") : 0u,
                 .width = Sizing::fixed(100), .height = Sizing::fixed(2)});
        }
        end_box();
        end_frame(ctx);
        const Rect last = element_bounds(id("p2_last_20k"));
        check(near_f(last.y, float(kStressCount - 1u) * 2.0f, 0.5f) && near_f(last.h, 2.0f), __LINE__);
    }

    // 4. Zero 1-frame lag on AttachTo::Element + flip_on_overflow on Frame 0 of fresh context
    {
        Context* fresh = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
        check(fresh != nullptr, __LINE__);
        if (fresh) {
            begin_frame(fresh, {.viewport_w = 400, .viewport_h = 200});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(200)});
            box({.width = Sizing::fixed(10), .height = Sizing::fixed(160)});
            box({.id = id("p2_trig"), .width = Sizing::fixed(140), .height = Sizing::fixed(28)});
            // Popover attached below trigger (y=188..248 -> overflows 200px viewport!), flip_on_overflow flips above (y=100..160).
            box({.id = id("p2_pop"), .width = Sizing::percent(1.0f), .height = Sizing::fixed(60),
                 .attach_to = AttachTo::Element, .attach_element_id = id("p2_trig"),
                 .anchor_element = Anchor::TopLeft, .anchor_parent = Anchor::BottomLeft,
                 .flip_on_overflow = true});
            end_box();
            end_frame(fresh);

            const Rect trig = element_bounds(id("p2_trig"));
            const Rect pop = element_bounds(id("p2_pop"));
            check(near_f(trig.y, 160.0f) && near_f(pop.w, 140.0f) && near_f(pop.y, 100.0f), __LINE__);
            destroy_context(fresh);
            set_current_context(ctx);
        }
    }

    // 5. Inverse-Transformed True Occlusion Hitbox Tree + topmost_hovered_id + clicked_without_drag
    {
        const uint32_t back_id = id("p2_back");
        const uint32_t front_id = id("p2_front");
        const uint32_t xform_id = id("p2_xform");
        const auto run_occ_frame = [&](Vec2 ptr, bool down, HitboxBehavior front_behavior) noexcept {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .pointer_pos = ptr, .pointer_down = down});
            begin_box({.width = Sizing::fixed(400), .height = Sizing::fixed(300)});
            box({.id = back_id, .width = Sizing::fixed(120), .height = Sizing::fixed(120),
                 .background = Color::rgb_hex(0x1E293B)});
            box({.id = front_id, .width = Sizing::fixed(100), .height = Sizing::fixed(100),
                 .background = front_behavior == HitboxBehavior::BlockMouse ? Color::transparent() : Color::rgb_hex(0x3B82F6),
                 .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopLeft, .anchor_parent = Anchor::TopLeft,
                 .floating_offset = {40.0f, 40.0f}, .z_index = 5, .hitbox_behavior = front_behavior});
            push_layer({.translate = {180.0f, 60.0f}, .scale = {1.5f, 1.5f}});
            box({.id = xform_id, .width = Sizing::fixed(60), .height = Sizing::fixed(40),
                 .background = Color::rgb_hex(0x10B981)});
            pop_layer();
            end_box();
            end_frame(ctx);
        };

        // Prime hitboxes
        run_occ_frame({-1, -1}, false, HitboxBehavior::Normal);
        // Overlap at (60, 60): front strictly occludes back (zero hover bleed-through!)
        run_occ_frame({60, 60}, false, HitboxBehavior::Normal);
        check(hovered(front_id) && !hovered(back_id) && topmost_hovered_id() == front_id, __LINE__);

        // Explicit BlockMouse even with transparent background blocks back
        run_occ_frame({60, 60}, false, HitboxBehavior::BlockMouse);
        run_occ_frame({60, 60}, false, HitboxBehavior::BlockMouse);
        check(hovered(front_id) && !hovered(back_id), __LINE__);

        // Passthrough lets pointer hit back directly underneath
        run_occ_frame({60, 60}, false, HitboxBehavior::Passthrough);
        run_occ_frame({60, 60}, false, HitboxBehavior::Passthrough);
        check(!hovered(front_id) && hovered(back_id) && topmost_hovered_id() == back_id, __LINE__);

        // Transformed layer hitbox: xform raw layout rect is (120,0,60,40) (sibling of back in Row!),
        // translated by (+180,+60) & scaled 1.5x around pivot (150,20):
        // visual center = (150+180, 20+60) = (330, 80), size = (90, 60) -> [285..375, 50..110]!
        run_occ_frame({140, 20}, false, HitboxBehavior::Normal); // raw un-transformed pos misses!
        check(!hovered(xform_id), __LINE__);
        run_occ_frame({330, 80}, false, HitboxBehavior::Normal); // transformed visual center hits!
        check(hovered(xform_id) && topmost_hovered_id() == xform_id, __LINE__);

        // clicked_without_drag: small click (<4px) succeeds; large drag-and-release inside button fails clicked_without_drag
        run_occ_frame({10, 10}, false, HitboxBehavior::Normal);
        run_occ_frame({10, 10}, true, HitboxBehavior::Normal);
        run_occ_frame({11, 11}, true, HitboxBehavior::Normal);
        run_occ_frame({11, 11}, false, HitboxBehavior::Normal);
        check(clicked(back_id) && clicked_without_drag(back_id, 4.0f), __LINE__);

        run_occ_frame({10, 10}, true, HitboxBehavior::Normal);
        run_occ_frame({35, 10}, true, HitboxBehavior::Normal);
        run_occ_frame({35, 10}, false, HitboxBehavior::Normal);
        check(clicked(back_id) && !clicked_without_drag(back_id, 4.0f), __LINE__);
    }

    // HitboxBehavior::Passive observes hover/bounds and occludes siblings without stealing
    // pointer clicks/presses/chrome dragging from interactive ancestors; HitboxBehavior::Passthrough
    // and anonymous id=0 icons never claim pointer capture under custom window chrome.
    {
        const uint32_t parent_btn = id("passive_parent_btn");
        const uint32_t passive_child = id("passive_inner_deco");
        const uint32_t chrome_deco = id("passive_chrome_deco");
        const uint32_t occluded_sib = id("passive_occluded_sib");
        const uint32_t opaque_sib = id("passive_opaque_sib");
        const uint32_t pass_over_sib = id("passthrough_over_sib");
        const uint32_t icon_pass_wrap = id("icon_passthrough_wrap");
        const uint16_t star_icon = builtin_icon(ctx, str_lit("star"));

        for (bool chrome_on : {false, true}) {
            set_window_chrome({.enabled = chrome_on, .resizable = true, .border_thickness = 4.0f});
            const auto run_passive_frame = [&](Vec2 ptr, bool left_down, bool right_down = false) noexcept {
                begin_frame(ctx, {
                    .viewport_w = 400, .viewport_h = 260,
                    .pointer_pos = ptr, .pointer_down = left_down, .right_pointer_down = right_down,
                });
                if (chrome_on) window_drag_region({0.0f, 0.0f, 400.0f, 40.0f});
                begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(260),
                           .window_drag_passthrough = true});
                // Row 1 (y: 0..40): titlebar drag band with passive deco + clickable button wrapping passive child.
                begin_box({.axis = Axis::Row, .width = Sizing::fixed(400), .height = Sizing::fixed(40),
                           .window_drag_passthrough = true});
                box({.id = chrome_deco, .width = Sizing::fixed(100), .height = Sizing::fixed(32),
                     .background = Color::rgb_hex(0x334155), .hitbox_behavior = HitboxBehavior::Passive});
                begin_box({.id = parent_btn, .width = Sizing::fixed(120), .height = Sizing::fixed(36),
                           .background = Color::rgb_hex(0x16A34A), .focusable = true});
                begin_box({.id = passive_child, .width = Sizing::fixed(100), .height = Sizing::fixed(28),
                           .background = Color::rgb_hex(0x22C55E), .hitbox_behavior = HitboxBehavior::Passive});
                if (star_icon != kInvalidIcon) icon({.icon_id = star_icon, .size_px = 16.0f});
                end_box();
                end_box();
                end_box();
                // Row 2 (y: 40..160): sibling occlusion & passthrough checks.
                begin_box({.axis = Axis::Row, .width = Sizing::fixed(400), .height = Sizing::fixed(120)});
                box({.id = occluded_sib, .width = Sizing::fixed(160), .height = Sizing::fixed(80),
                     .background = Color::rgb_hex(0x1E293B)});
                // Opaque Passive sibling covering left half [0..60] of occluded_sib: must still occlude!
                box({.id = opaque_sib, .width = Sizing::fixed(60), .height = Sizing::fixed(80),
                     .background = Color::rgb_hex(0x475569),
                     .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopLeft, .anchor_parent = Anchor::TopLeft,
                     .floating_offset = {0.0f, 0.0f}, .z_index = 4, .hitbox_behavior = HitboxBehavior::Passive});
                // HitboxBehavior::Passthrough (without pointer_passthrough=true) covering [60..110]: must pass through!
                box({.id = pass_over_sib, .width = Sizing::fixed(50), .height = Sizing::fixed(80),
                     .background = Color::rgba8(255, 255, 255, 80),
                     .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopLeft, .anchor_parent = Anchor::TopLeft,
                     .floating_offset = {60.0f, 0.0f}, .z_index = 5, .hitbox_behavior = HitboxBehavior::Passthrough});
                // Passthrough wrapper with anonymous id=0 icon covering [110..150]: must pass through!
                begin_box({.id = icon_pass_wrap, .width = Sizing::fixed(40), .height = Sizing::fixed(80),
                           .attach_to = AttachTo::Parent, .anchor_element = Anchor::TopLeft, .anchor_parent = Anchor::TopLeft,
                           .floating_offset = {110.0f, 0.0f}, .z_index = 6, .pointer_passthrough = true});
                if (star_icon != kInvalidIcon) icon({.icon_id = star_icon, .size_px = 24.0f});
                end_box();
                end_box();
                end_box();
                end_frame(ctx);
            };

            run_passive_frame({-1, -1}, false);
            if (chrome_on) {
                check(evaluate_window_hit(ctx, {40.0f, 16.0f}) == WindowHit::Caption, __LINE__);
                check(evaluate_window_hit(ctx, {140.0f, 16.0f}) == WindowHit::Client, __LINE__);
            }
            // Hover & click over passive_child (center at x=140, y=16): both hovered, parent gets press & click!
            run_passive_frame({140.0f, 16.0f}, false);
            check(hovered(passive_child) && hovered(parent_btn), __LINE__);
            run_passive_frame({140.0f, 16.0f}, true);
            check(pressed(parent_btn) && !pressed(passive_child) && hovered(parent_btn), __LINE__);
            run_passive_frame({140.0f, 16.0f}, false);
            check(clicked(parent_btn) && !clicked(passive_child), __LINE__);

            // Right-click over passive_child also resolves to parent_btn!
            run_passive_frame({140.0f, 16.0f}, false, true);
            run_passive_frame({140.0f, 16.0f}, false, false);
            check(right_clicked(parent_btn) && !right_clicked(passive_child), __LINE__);

            // Opaque Passive sibling at (30, 80) still occludes occluded_sib behind it!
            run_passive_frame({30.0f, 80.0f}, false);
            check(hovered(opaque_sib) && !hovered(occluded_sib), __LINE__);
            run_passive_frame({30.0f, 80.0f}, true);
            run_passive_frame({30.0f, 80.0f}, false);
            check(!clicked(occluded_sib) && !clicked(opaque_sib), __LINE__);

            // HitboxBehavior::Passthrough (without pointer_passthrough=true) at (85, 80) passes through to occluded_sib!
            run_passive_frame({85.0f, 80.0f}, true);
            run_passive_frame({85.0f, 80.0f}, false);
            check(clicked(occluded_sib) && !clicked(pass_over_sib), __LINE__);

            // Passthrough wrapper with anonymous id=0 icon at (122, 52) passes through to occluded_sib!
            run_passive_frame({122.0f, 52.0f}, true);
            run_passive_frame({122.0f, 52.0f}, false);
            check(clicked(occluded_sib), __LINE__);
        }
        set_window_chrome({.enabled = false});

        // Wave 6A Finding 7: right-clicking an interactive text span must succeed both stationary
        // and with same-frame movement, while pressing outside and moving onto the span must not fire!
        {
            const uint32_t span_host = id("w6a_rclick_span_host");
            const uint32_t span_target = id("w6a_rclick_span_target");
            auto run_span_frame = [&]() noexcept {
                begin_frame(ctx, {.viewport_w = 320, .viewport_h = 120, .dt_seconds = 1.f/60.f});
                begin_box({.id = span_host, .width = Sizing::fixed(240.0f), .height = Sizing::fixed(60.0f),
                           .padding = Padding::all(10.0f)});
                text_spans({
                    {.text = str_lit("prefix ")},
                    {.text = str_lit("clickable_link"), .padding_x = 4.0f, .id = span_target, .padding_y = 2.0f},
                    {.text = str_lit(" suffix")},
                });
                end_box();
                end_frame(ctx);
            };
            auto send_rbtn = [&](uint32_t ev_type, float x, float y) noexcept {
                SDL_Event ev = {};
                ev.type = ev_type;
                if (ev_type == SDL_EVENT_MOUSE_MOTION) {
                    ev.motion.x = x;
                    ev.motion.y = y;
                } else {
                    ev.button.button = SDL_BUTTON_RIGHT;
                    ev.button.x = x;
                    ev.button.y = y;
                    ev.button.clicks = 1u;
                }
                process_event(ctx, ev);
            };
            run_span_frame();
            const Rect sr = element_bounds(span_target);
            check(sr.w > 12.0f && sr.h > 8.0f, __LINE__);
            const float sx = sr.x + sr.w * 0.5f;
            const float sy = sr.y + sr.h * 0.5f;

            // (a) Stationary multi-frame right-click on span.
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, sx, sy);
            run_span_frame();
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_UP, sx, sy);
            run_span_frame();
            check(right_clicked(span_target) && !right_clicked(span_host), __LINE__);

            // (b) Same-frame right-down on span + small motion (2px, still on span) + right-up on span.
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, sx, sy);
            send_rbtn(SDL_EVENT_MOUSE_MOTION, sx + 2.0f, sy);
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_UP, sx + 2.0f, sy);
            run_span_frame();
            check(right_clicked(span_target) && !right_clicked(span_host), __LINE__);

            // (c) Same-frame right-down on span + right-up on span + post-release motion off span.
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, sx, sy);
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_UP, sx, sy);
            send_rbtn(SDL_EVENT_MOUSE_MOTION, sr.x + sr.w + 40.0f, sy + 20.0f);
            run_span_frame();
            check(right_clicked(span_target) && !right_clicked(span_host), __LINE__);

            // (d) Right-down OUTSIDE span + motion onto span + right-up on span MUST NOT right-click span.
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, sr.x - 2.0f, sy);
            send_rbtn(SDL_EVENT_MOUSE_MOTION, sx, sy);
            send_rbtn(SDL_EVENT_MOUSE_BUTTON_UP, sx, sy);
            run_span_frame();
            check(!right_clicked(span_target), __LINE__);

            // Final convergence: left-click release position latching for widgets and interactive text spans.
            const uint32_t lclick_btn = id("final_lclick_rel_btn");
            auto run_lclick_frame = [&]() noexcept {
                begin_frame(ctx, {.viewport_w = 320, .viewport_h = 160, .dt_seconds = 1.f/60.f});
                begin_box({.axis = Axis::Col, .width = Sizing::fixed(260.0f), .height = Sizing::fixed(140.0f),
                           .padding = Padding::all(10.0f), .gap = 12.0f});
                box({.id = lclick_btn, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(32.0f),
                     .background = Color::rgb_hex(0x334155)});
                begin_box({.id = span_host, .width = Sizing::fixed(240.0f), .height = Sizing::fixed(60.0f),
                           .padding = Padding::all(10.0f)});
                text_spans({
                    {.text = str_lit("prefix ")},
                    {.text = str_lit("clickable_link"), .padding_x = 4.0f, .id = span_target, .padding_y = 2.0f},
                    {.text = str_lit(" suffix")},
                });
                end_box();
                end_box();
                end_frame(ctx);
            };
            auto send_lbtn = [&](uint32_t ev_type, float x, float y) noexcept {
                SDL_Event ev = {};
                ev.type = ev_type;
                if (ev_type == SDL_EVENT_MOUSE_MOTION) {
                    ev.motion.x = x;
                    ev.motion.y = y;
                } else {
                    ev.button.button = SDL_BUTTON_LEFT;
                    ev.button.x = x;
                    ev.button.y = y;
                    ev.button.clicks = 1u;
                }
                process_event(ctx, ev);
            };
            run_lclick_frame();
            const Rect br = element_bounds(lclick_btn);
            const Rect lsr = element_bounds(span_target);
            check(br.w == 100.0f && br.h == 32.0f && lsr.w > 12.0f && lsr.h > 8.0f, __LINE__);
            const float bx = br.x + br.w * 0.5f;
            const float by = br.y + br.h * 0.5f;
            const float lsx = lsr.x + lsr.w * 0.5f;
            const float lsy = lsr.y + lsr.h * 0.5f;
            const float out_x = 290.0f;
            const float out_y = 140.0f;

            // (e) Widget: same-frame press inside + release inside + motion outside MUST fire clicked().
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, bx, by);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            run_lclick_frame();
            check(clicked(lclick_btn), __LINE__);

            // Count a drag that reaches its furthest point on release, before the next frame.
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by);
            run_lclick_frame();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx + 24.0f, by);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, bx + 24.0f, by);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx, by);
            run_lclick_frame();
            check(clicked(lclick_btn) && !clicked_without_drag(lclick_btn, 4.0f), __LINE__);

            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx + 24.0f, by);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx, by);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, bx, by);
            run_lclick_frame();
            check(clicked(lclick_btn) && !clicked_without_drag(lclick_btn, 4.0f), __LINE__);

            // Native pen release should reach the button even if the pen moves away before the frame.
            SDL_Event pen = {};
            pen.type = SDL_EVENT_PEN_DOWN;
            pen.ptouch.x = bx;
            pen.ptouch.y = by;
            process_event(ctx, pen);
            SDL_Event pen_motion = {};
            pen_motion.type = SDL_EVENT_PEN_MOTION;
            pen_motion.pmotion.x = out_x;
            pen_motion.pmotion.y = out_y;
            process_event(ctx, pen_motion);
            run_lclick_frame();
            check(active_id() == lclick_btn, __LINE__);
            pen.type = SDL_EVENT_PEN_UP;
            process_event(ctx, pen);
            process_event(ctx, pen_motion);
            run_lclick_frame();
            check(clicked(lclick_btn), __LINE__);

            const uint32_t canvas_id = id("marquee_release_canvas");
            const auto run_marquee = [&]() noexcept {
                begin_frame(ctx, {.viewport_w = 320, .viewport_h = 160});
                const CanvasState state = begin_canvas({.id = canvas_id, .width = Sizing::fixed(180.0f),
                    .height = Sizing::fixed(100.0f), .marquee_select = true});
                end_canvas();
                end_frame(ctx);
                return state;
            };
            (void)run_marquee();
            const Rect canvas = element_bounds(canvas_id);
            const Vec2 start = {canvas.x + 20.0f, canvas.y + 20.0f};
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, start.x, start.y);
            check(run_marquee().marquee_active, __LINE__);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, start.x, start.y);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, start.x + 30.0f, start.y + 20.0f);
            check(!run_marquee().marquee_finished && clicked(canvas_id), __LINE__);

            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, start.x, start.y);
            (void)run_marquee();
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, start.x + 30.0f, start.y + 20.0f);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, start.x, start.y);
            const CanvasState marquee = run_marquee();
            check(marquee.marquee_finished && std::fabs(marquee.marquee_world.w - 30.0f) < 0.01f &&
                std::fabs(marquee.marquee_world.h - 20.0f) < 0.01f && !clicked(canvas_id), __LINE__);

            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, start.x, start.y);
            check(run_marquee().marquee_active, __LINE__);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, start.x + 30.0f, start.y + 20.0f);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, start.x, start.y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, start.x, start.y);
            check(run_marquee().marquee_finished && !clicked(canvas_id), __LINE__);

            run_lclick_frame();
            // (f) Widget: press inside -> drag outside + release outside + motion back inside MUST NOT fire clicked().
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by);
            run_lclick_frame();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx, by);
            run_lclick_frame();
            check(!clicked(lclick_btn), __LINE__);

            // (g) Widget: same-frame press inside + motion outside + release outside + motion back inside MUST NOT fire clicked().
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, bx, by);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, bx, by);
            run_lclick_frame();
            check(!clicked(lclick_btn), __LINE__);

            // (h) Text span: same-frame press inside + release inside + motion outside MUST fire clicked(span).
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, lsx, lsy);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, lsx, lsy);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            run_lclick_frame();
            check(clicked(span_target) && !clicked(span_host), __LINE__);

            // (i) Text span: press inside -> release outside + motion back inside MUST NOT fire clicked(span).
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, lsx, lsy);
            run_lclick_frame();
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, lsx, lsy);
            run_lclick_frame();
            check(!clicked(span_target), __LINE__);

            // (j) Text span: same-frame press inside + release outside + motion back inside MUST NOT fire clicked(span).
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_DOWN, lsx, lsy);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_BUTTON_UP, out_x, out_y);
            send_lbtn(SDL_EVENT_MOUSE_MOTION, lsx, lsy);
            run_lclick_frame();
            check(!clicked(span_target), __LINE__);
        }
    }

    // Pointer and OS drag hover follow the same ancestry through a deep layout.
    {
        const uint32_t base_id = id("deep_hitbox_ancestor");
        constexpr uint32_t depth = 320u;
        const uint32_t outer_id = id_index(base_id, 0u);
        const uint32_t middle_id = id_index(base_id, depth / 2u);
        const uint32_t leaf_id = id_index(base_id, depth);
        const auto run_deep_frame = [&](Vec2 ptr) noexcept {
            begin_frame(ctx, {.viewport_w = 200, .viewport_h = 120, .pointer_pos = ptr});
            for (uint32_t i = 0u; i < depth; ++i) {
                begin_box({.id = id_index(base_id, i), .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f)});
            }
            box({.id = leaf_id, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f),
                 .background = Color::rgb_hex(0x334155)});
            for (uint32_t i = 0u; i < depth; ++i) end_box();
            end_frame(ctx);
        };
        run_deep_frame({-1.0f, -1.0f});
        run_deep_frame({10.0f, 10.0f});
        check(hovered(outer_id) && hovered(middle_id) && topmost_hovered_id() == leaf_id, __LINE__);

        SDL_Event drop = {};
        drop.type = SDL_EVENT_DROP_BEGIN;
        process_event(ctx, drop);
        check(is_os_dragging() && !os_drag_hovering(outer_id) && !os_drag_hovering(leaf_id), __LINE__);
        drop.type = SDL_EVENT_DROP_POSITION;
        drop.drop.x = 10.0f;
        drop.drop.y = 10.0f;
        process_event(ctx, drop);
        check(os_drag_hovering(outer_id) && os_drag_hovering(middle_id) && os_drag_hovering(leaf_id), __LINE__);
        drop.type = SDL_EVENT_DROP_POSITION;
        drop.drop.x = 50.0f;
        process_event(ctx, drop);
        check(!os_drag_hovering(outer_id) && !os_drag_hovering(leaf_id), __LINE__);
        drop.type = SDL_EVENT_DROP_TEXT;
        drop.drop.x = 10.0f;
        drop.drop.data = "note";
        process_event(ctx, drop);
        check(os_drag_hovering(leaf_id), __LINE__);
        drop.type = SDL_EVENT_DROP_COMPLETE;
        drop.drop.data = nullptr;
        process_event(ctx, drop);
        check(!is_os_dragging() && !os_drag_hovering(leaf_id), __LINE__);
    }

    {
        const uint32_t flow_id = id("negative_z_flow");
        const uint32_t behind_id = id("negative_z_fixed");
        for (uint32_t frame = 0u; frame < 2u; ++frame) {
            begin_frame(ctx, {.viewport_w = 200, .viewport_h = 120, .pointer_pos = {15.0f, 15.0f}});
            box({.id = flow_id, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f),
                 .background = Color::rgb_hex(0x334155)});
            box({.id = behind_id, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f),
                 .background = Color::rgb_hex(0x556677), .z_index = -1, .position_mode = PositionMode::Fixed});
            end_frame(ctx);
        }
        check(topmost_hovered_id() == flow_id && !hovered(behind_id), __LINE__);
    }

    {
        const uint32_t nested_winner = id("absolute_nested_winner");
        const uint32_t later_winner = id("absolute_later_winner");
        constexpr int16_t sibling_count = 128;
        const auto draw_siblings = [=](uint32_t group, uint32_t last_id) noexcept {
            for (int16_t i = 0; i < sibling_count; ++i) {
                box({.id = i == sibling_count - 1 ? last_id : id_index(group, static_cast<uint32_t>(i)),
                     .width = Sizing::fixed(20.0f), .height = Sizing::fixed(20.0f),
                     .z_index = static_cast<int16_t>(i % 7 + 1), .position_mode = PositionMode::Absolute});
            }
        };
        const auto run_frame = [&](Vec2 pointer) noexcept {
            begin_frame(ctx, {.viewport_w = 200, .viewport_h = 120, .pointer_pos = pointer});
            begin_box({.width = Sizing::fixed(100.0f), .height = Sizing::fixed(100.0f)});
            draw_siblings(id("absolute_outer_siblings"), id("absolute_outer_last"));
            begin_box({.width = Sizing::fixed(60.0f), .height = Sizing::fixed(20.0f),
                       .z_index = 100, .position_mode = PositionMode::Absolute});
            draw_siblings(id("absolute_inner_siblings"), id("absolute_inner_last"));
            box({.id = nested_winner, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(20.0f),
                 .z_index = 7, .position_mode = PositionMode::Absolute});
            end_box();
            box({.id = later_winner, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(20.0f),
                 .z_index = 100, .position_mode = PositionMode::Absolute,
                 .insets = Insets::trbl(0.0f, 0.0f, 0.0f, 40.0f, InsetFlag_Left)});
            end_box();
            end_frame(ctx);
        };
        run_frame({10.0f, 10.0f});
        run_frame({10.0f, 10.0f});
        check(topmost_hovered_id() == nested_winner, __LINE__);
        run_frame({45.0f, 10.0f});
        check(topmost_hovered_id() == later_winner, __LINE__);
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

inline bool verify_cached_subtree_gpu() noexcept {
    using namespace etch;
    bool ok = true;
    const auto check = [&](bool pass, int line) noexcept {
        if (!pass) {
            ok = false;
            std::fprintf(stderr, "cached_subtree_gpu check line %d failed\n", line);
        }
    };

    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;

    check(verify_grid_overlap(ctx, true), __LINE__);

    const uint32_t sub_id = id("p2_cached_card");
    const uint32_t inner_lbl_id = id("p2_cached_lbl");
    const uint32_t inner_card_id = id("p2_cached_card_body");
    const uint32_t anchor_id = id("p2_cached_external_anchor");
    uint32_t body_runs = 0u;
    const auto run_card_frame = [&](float pad_x, float pad_y, uint64_t hash) noexcept {
        begin_frame(ctx, {.viewport_w = 240, .viewport_h = 160});
        begin_box({.width = Sizing::fixed(240), .height = Sizing::fixed(160),
                   .padding = {pad_x, 0.0f, pad_y, 0.0f}, .background = Color::rgb_hex(0x0F172A)});
        if (begin_cached_subtree(sub_id, hash)) {
            ++body_runs;
            begin_box({.id = inner_card_id, .width = Sizing::fixed(120), .height = Sizing::fixed(60),
                       .padding = Padding::all(10.0f),
                       .background = Color::rgb_hex(0x1E293B),
                       .border_color = Color::rgb_hex(0x38BDF8), .border_width = 2.0f,
                       .radius = Corners::all(8.0f)});
            text(str_lit("Cached OK"), {.color = Color::rgb_hex(0xF8FAFC), .font_size_px = 14.0f, .id = inner_lbl_id});
            end_box();
            end_cached_subtree();
        }
        end_box();
        box({.id = anchor_id, .width = Sizing::percent(0.5f), .height = Sizing::fixed(5),
             .attach_to = AttachTo::Element, .attach_element_id = inner_card_id});
        end_frame(ctx);
        const Rect card = element_bounds(inner_card_id);
        const Rect anchor = element_bounds(anchor_id);
        check(card.x == pad_x && card.y == pad_y && card.w == 120.0f && card.h == 60.0f, __LINE__);
        check(anchor.x == pad_x && anchor.y == pad_y + 60.0f && anchor.w == 60.0f, __LINE__);
    };

    // Frame 1: Cache MISS -> builds subtree and snapshots prims + hitboxes + A11y
    run_card_frame(16.0f, 16.0f, 0x1111ull);
    check(body_runs == 1u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
    const char* file_miss = "p2_cache_miss.png";
    const char* file_hit = "p2_cache_hit.png";
    const char* file_shift = "p2_cache_shift.png";
    check(render_headless_png(ctx, 240, 160, file_miss), __LINE__);

    // Frame 2: Cache HIT (same position, same hash) -> body skipped, pixel-identical PNG, A11y intact!
    run_card_frame(16.0f, 16.0f, 0x1111ull);
    check(body_runs == 1u && frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
    check(render_headless_png(ctx, 240, 160, file_hit), __LINE__);
    {
        SDL_Surface* s0 = SDL_LoadPNG(file_miss);
        SDL_Surface* s1 = SDL_LoadPNG(file_hit);
        check(s0 != nullptr && s1 != nullptr && s0->w == s1->w && s0->h == s1->h, __LINE__);
        if (s0 && s1) {
            bool exact = true;
            for (int y = 0; y < s0->h && exact; ++y) {
                for (int x = 0; x < s0->w; ++x) {
                    Uint8 r0 = 0, g0 = 0, b0 = 0, a0 = 0;
                    Uint8 r1 = 0, g1 = 0, b1 = 0, a1 = 0;
                    SDL_ReadSurfacePixel(s0, x, y, &r0, &g0, &b0, &a0);
                    SDL_ReadSurfacePixel(s1, x, y, &r1, &g1, &b1, &a1);
                    if (r0 != r1 || g0 != g1 || b0 != b1 || a0 != a1) {
                        exact = false;
                        break;
                    }
                }
            }
            check(exact, __LINE__);
        }
        if (s0) SDL_DestroySurface(s0);
        if (s1) SDL_DestroySurface(s1);
    }
    bool found_a11y_hit = false;
    Rect hit_a11y_bounds = {};
    for (const A11yNode& n : frame_a11y_nodes(ctx)) {
        if (n.id == inner_lbl_id) { found_a11y_hit = true; hit_a11y_bounds = n.bounds; break; }
    }
    check(found_a11y_hit && std::fabs(hit_a11y_bounds.x - 26.0f) < 1.0f && std::fabs(hit_a11y_bounds.y - 26.0f) < 1.0f, __LINE__);

    // Frame 3: Cache HIT with translated container (+40, +25) -> body skipped, shifted pixels + shifted A11y!
    run_card_frame(56.0f, 41.0f, 0x1111ull);
    check(body_runs == 1u && frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
    check(render_headless_png(ctx, 240, 160, file_shift), __LINE__);
    {
        SDL_Surface* s = SDL_LoadPNG(file_shift);
        check(s != nullptr, __LINE__);
        if (s) {
            Uint8 r = 0, g = 0, b = 0, a = 0;
            // Old location (20, 20) should now be canvas bg (0x0F172A), new location (62, 47) should be card bg (0x1E293B)!
            SDL_ReadSurfacePixel(s, 20, 20, &r, &g, &b, &a);
            check(std::abs(int(r) - 0x0F) < 4 && std::abs(int(g) - 0x17) < 4 && std::abs(int(b) - 0x2A) < 4, __LINE__);
            SDL_ReadSurfacePixel(s, 62, 47, &r, &g, &b, &a);
            check(std::abs(int(r) - 0x1E) < 4 && std::abs(int(g) - 0x29) < 4 && std::abs(int(b) - 0x3B) < 4, __LINE__);
            SDL_DestroySurface(s);
        }
    }
    bool found_a11y_shift = false;
    Rect shift_a11y_bounds = {};
    for (const A11yNode& n : frame_a11y_nodes(ctx)) {
        if (n.id == inner_lbl_id) { found_a11y_shift = true; shift_a11y_bounds = n.bounds; break; }
    }
    check(found_a11y_shift && std::fabs(shift_a11y_bounds.x - 66.0f) < 1.0f && std::fabs(shift_a11y_bounds.y - 51.0f) < 1.0f, __LINE__);

    {
        const uint8_t blue[] = {40u, 70u, 220u, 255u};
        const uint8_t green[] = {30u, 200u, 100u, 255u};
        auto cached_texture = create_texture_rgba(ctx, {.rgba_pixels=blue, .width=1u, .height=1u});
        auto preceding_texture = create_texture_rgba(ctx, {.rgba_pixels=green, .width=1u, .height=1u});
        check(cached_texture.texture && preceding_texture.texture, __LINE__);
        const auto run = [&](bool cached, bool preceding, bool textured) noexcept {
            begin_frame(ctx, {.viewport_w=96u, .viewport_h=72u});
            begin_box({.width=Sizing::fixed(96),.height=Sizing::fixed(72),.background=Color::rgb_hex(0x301818)});
            if (preceding) draw_image({.texture=preceding_texture.texture,.rect={12, 12, 20, 20}});
            if (!cached || begin_cached_subtree(id("render_cache_texture_and_blend"), textured ? 1u : 2u)) {
                begin_box({.width=Sizing::fixed(56),.height=Sizing::fixed(48),.background=Color::rgb_hex(0x201008),
                           .blend_mode=textured ? BlendMode::Additive : BlendMode::Normal});
                if (textured) {
                    draw_image({.texture=cached_texture.texture,.rect={26, 22, 24, 24}});
                } else {
                    draw_rect({.rect={26, 22, 24, 24},.fill=Color::rgb_hex(0xc03c10)});
                    draw_rect({.rect={30, 26, 16, 16},.fill=Color::rgb_hex(0x315070)});
                }
                end_box();
                if (cached) end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
            check(frame_stats(ctx).prim_count >= (preceding ? 4u : 3u), __LINE__);
            uint64_t hash = 14695981039346656037ull;
            check(render_headless_pixels(ctx, {.frame_width=96u,.frame_height=72u,.width=96u,.height=72u,
                .receive=[](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* data) noexcept {
                    auto& hash = *static_cast<uint64_t*>(data);
                    for (uint32_t y = 0u; y < h; ++y) {
                        for (uint32_t x = 0u; x < w * 4u; ++x) hash = (hash ^ rgba[y * pitch + x]) * 1099511628211ull;
                    }
                    return true;
                },.user_data=&hash}), __LINE__);
            return hash;
        };
        run(true, false, true);
        const uint64_t replayed = run(true, true, true);
        check(frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        check(replayed == run(false, true, true), __LINE__);
        const uint64_t recaptured = run(true, false, false);
        check(frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
        check(recaptured == run(true, false, false), __LINE__);
        check(frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        check(recaptured == run(false, false, false), __LINE__);
        run(true, false, true);
        check(frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
        check(replayed == run(true, true, true), __LINE__);
        check(frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        destroy_texture(ctx, &cached_texture);
        destroy_texture(ctx, &preceding_texture);
    }

    {
        const uint32_t parent = id("render_cache_semantic_parent");
        const uint32_t cache = id("render_cache_semantic_scope");
        const uint32_t first = id("render_cache_semantic_row");
        const uint32_t second = id_index(first, 1u);
        const uint32_t tail = id_index(first, 2u);
        uint32_t declarations = 0u;
        const auto run = [&](uint64_t revision, float top, bool override_first, bool invalidate_first = false) noexcept {
            begin_frame(ctx, {.viewport_w=240u, .viewport_h=180u});
            begin_box({.id=parent, .axis=Axis::Col, .padding={.top=top}});
            for (uint32_t i = 0u; i < 2u; ++i) {
                if (!begin_cached_subtree(id_index(cache, i), i == 0u ? 1u : revision)) continue;
                ++declarations;
                const uint32_t row = i == 0u ? first : second;
                begin_box({.id=row, .width=Sizing::fixed(100.0f), .height=Sizing::fixed(20.0f)});
                text(i == 0u ? "First row" : revision == 1u ? "Initial row" : "Updated row",
                     {.id=id_index(row, 0x52u)});
                end_box();
                end_cached_subtree();
            }
            box({.id=tail, .width=Sizing::fixed(100.0f), .height=Sizing::fixed(20.0f)});
            end_box();
            if (override_first) set_a11y_override({.element_id=first,.label=str_lit("First override"),.has_label=true});
            if (invalidate_first) invalidate_cached_subtree(id_index(cache, 0u), ctx);
            end_frame(ctx);

            const auto nodes = frame_a11y_nodes(ctx);
            const auto* group = find_a11y_node(parent, ctx);
            const auto* row = find_a11y_node(first, ctx);
            const auto* updated = find_a11y_node(second, ctx);
            const auto* footer = find_a11y_node(tail, ctx);
            const auto node_at = [&](uint32_t index) noexcept {
                return index < nodes.size() ? &nodes[index] : nullptr;
            };
            check(group && row && updated && footer && node_at(group->first_child_idx) == row &&
                  node_at(row->next_sibling_idx) == updated && node_at(updated->next_sibling_idx) == footer &&
                  node_at(row->first_child_idx) == find_a11y_node(id_index(first, 0x52u), ctx) &&
                  row->bounds.y == top && updated->bounds.y == top + 20.0f &&
                  row->label.length == (override_first ? 14u : 0u), __LINE__);
        };
        run(1u, 0.0f, false);
        check(declarations == 2u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
        run(2u, 11.0f, true);
        check(declarations == 3u && frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        run(2u, 15.0f, false, true);
        check(declarations == 3u && frame_stats(ctx).cached_subtree_hits == 2u, __LINE__);
        run(2u, 19.0f, false);
        check(declarations == 4u && frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
    }

    {
        const uint32_t cache = id("cached_viewport_scope");
        const uint32_t card = id("cached_viewport_box");
        const Color orange = Color::rgba8(255u, 32u, 0u);
        uint32_t builds = 0u;
        enum class EdgeCase { Fill, Scissor, Shadow, Dashes };
        const auto run_viewport = [&](float offset, uint64_t hash, EdgeCase mode = EdgeCase::Fill) noexcept {
            begin_frame(ctx, {.viewport_w = 120u, .viewport_h = 110u});
            begin_box({.width = Sizing::fixed(160.0f), .height = Sizing::fixed(110.0f),
                       .padding = {.left = offset}, .background = Color::black()});
            if (begin_cached_subtree(cache, hash)) {
                ++builds;
                if (mode == EdgeCase::Scissor) {
                    begin_box({.width = Sizing::fixed(30.0f), .height = Sizing::fixed(60.0f),
                               .clip_children = true});
                }
                box({.id = card, .width = Sizing::fixed(60.0f), .height = Sizing::fixed(60.0f),
                     .background = orange, .border_color = Color::white(),
                     .border_width = mode == EdgeCase::Dashes ? 2.0f : 0.0f,
                     .border_dash_px = mode == EdgeCase::Dashes ? 4.0f : 0.0f,
                     .shadows = {{{}, 16.0f, 0.0f, Color::rgba8(0u, 255u, 0u)}}, .shadow_count = uint8_t(mode == EdgeCase::Shadow)});
                if (mode == EdgeCase::Scissor) end_box();
                end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
        };
        const char* viewport_png = "p2_cache_viewport_reveal.png";
        const auto viewport_pixel = [&](int x, int y) noexcept {
            uint32_t rgba = 0u;
            check(render_headless_png(ctx, 120u, 110u, viewport_png), __LINE__);
            if (SDL_Surface* pixels = SDL_LoadPNG(viewport_png)) {
                Uint8 r = 0, g = 0, b = 0, a = 0;
                check(SDL_ReadSurfacePixel(pixels, x, y, &r, &g, &b, &a), __LINE__);
                rgba = Color::rgba8(r, g, b, a).pack_rgba8();
                SDL_DestroySurface(pixels);
            } else {
                check(false, __LINE__);
            }
            return rgba;
        };
        ElementGeometry geometry = {};
        run_viewport(96.0f, 1u);
        check(element_geometry(card, &geometry) && geometry.bounds.x == 96.0f &&
              geometry.visible_bounds.w == 24.0f && builds == 1u, __LINE__);
        run_viewport(24.0f, 1u);
        check(element_geometry(card, &geometry) && geometry.bounds.x == 24.0f &&
              geometry.visible_bounds.w == 60.0f && builds == 1u &&
              frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        const uint32_t revealed = viewport_pixel(70, 30);
        check((revealed & 255u) >= 250u && ((revealed >> 8u) & 255u) <= 35u &&
              ((revealed >> 16u) & 255u) <= 3u && (revealed >> 24u) == 255u, __LINE__);

        run_viewport(130.0f, 2u);
        run_viewport(24.0f, 2u);
        check(element_geometry(card, &geometry) && geometry.visible_bounds.w == 60.0f &&
              builds == 3u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);

        run_viewport(96.0f, 3u, EdgeCase::Scissor);
        run_viewport(24.0f, 3u, EdgeCase::Scissor);
        check(element_geometry(card, &geometry) && geometry.visible_bounds.w == 30.0f &&
              builds == 5u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
        run_viewport(36.0f, 3u, EdgeCase::Scissor);
        check(element_geometry(card, &geometry) && geometry.visible_bounds.x == 36.0f &&
              geometry.visible_bounds.w == 30.0f && builds == 5u &&
              frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);

        run_viewport(24.0f, 4u, EdgeCase::Shadow);
        run_viewport(127.0f, 4u, EdgeCase::Shadow);
        check(frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        const uint32_t replayed_shadow = viewport_pixel(117, 30);
        run_viewport(127.0f, 5u, EdgeCase::Shadow);
        const uint32_t fresh_shadow = viewport_pixel(117, 30);
        check(replayed_shadow == fresh_shadow && ((fresh_shadow >> 8u) & 255u) > 20u, __LINE__);

        run_viewport(96.0f, 6u, EdgeCase::Dashes);
        run_viewport(24.0f, 6u, EdgeCase::Dashes);
        check(frame_stats(ctx).cached_subtree_hits == 0u && viewport_pixel(57, 0) == 0xffffffffu, __LINE__);
        run_viewport(32.0f, 6u, EdgeCase::Dashes);
        check(frame_stats(ctx).cached_subtree_hits == 1u && viewport_pixel(65, 0) == 0xffffffffu, __LINE__);
        std::remove(viewport_png);
    }

    {
        const uint32_t scroll = id("cached_outer_scroll");
        const uint32_t cache = id("cached_scrolled_scope");
        const uint32_t card = id("cached_scrolled_box");
        const Color orange = Color::rgba8(255u, 32u, 0u);
        const auto run_scroll = [&](float offset, float radius) noexcept {
            set_scroll_offset(scroll, {0.0f, offset});
            begin_frame(ctx, {.viewport_w = 120u, .viewport_h = 110u});
            begin_box({.id = scroll, .axis = Axis::Col, .width = Sizing::fixed(100.0f),
                       .height = Sizing::fixed(80.0f), .background = Color::black(),
                       .radius = Corners::all(radius), .scroll_y = true, .show_scrollbar = false});
            box({.height = Sizing::fixed(24.0f)});
            if (begin_cached_subtree(cache, 1u)) {
                box({.id = card, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(70.0f),
                     .background = orange, .margin = {.left = 8.0f}});
                end_cached_subtree();
            }
            box({.height = Sizing::fixed(90.0f)});
            end_box();
            end_frame(ctx);
        };
        run_scroll(0.0f, 0.0f);
        run_scroll(20.0f, 0.0f);
        ElementGeometry geometry = {};
        check(element_geometry(card, &geometry) && geometry.bounds.y == 4.0f &&
              geometry.visible_bounds.h == 70.0f && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);

        run_scroll(18.0f, 0.0f);
        check(element_geometry(card, &geometry) && geometry.bounds.y == 6.0f &&
              geometry.visible_bounds.h == 70.0f && frame_stats(ctx).cached_subtree_hits == 1u, __LINE__);
        const char* scroll_png = "p2_cache_scroll_reveal.png";
        check(render_headless_png(ctx, 120u, 110u, scroll_png), __LINE__);
        if (SDL_Surface* pixels = SDL_LoadPNG(scroll_png)) {
            Uint8 r = 0, g = 0, b = 0, a = 0;
            check(SDL_ReadSurfacePixel(pixels, 20, 72, &r, &g, &b, &a) &&
                  r >= 250u && g <= 35u && b <= 3u && a == 255u, __LINE__);
            SDL_DestroySurface(pixels);
        } else {
            check(false, __LINE__);
        }

        run_scroll(18.0f, 20.0f);
        check(frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
        std::remove(scroll_png);

        const uint32_t sticky = id("cached_sticky_box");
        for (const float offset : {0.0f, 30.0f}) {
            set_scroll_offset(scroll, {0.0f, offset});
            begin_frame(ctx, {.viewport_w = 120u, .viewport_h = 110u});
            begin_box({.id = scroll, .axis = Axis::Col, .width = Sizing::fixed(100.0f),
                       .height = Sizing::fixed(80.0f), .scroll_y = true, .show_scrollbar = false});
            if (begin_cached_subtree(cache, 2u)) {
                box({.height = Sizing::fixed(20.0f)});
                box({.id = sticky, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(10.0f),
                     .background = orange, .margin = {.left = 8.0f}, .position_mode = PositionMode::Sticky,
                     .insets = Insets::trbl(6.0f, 0.0f, 0.0f, 0.0f, InsetFlag_Top)});
                box({.height = Sizing::fixed(170.0f)});
                end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
            check(element_bounds(sticky).y == (offset == 0.0f ? 20.0f : 6.0f), __LINE__);
        }
    }

    // Frame 4: Hash change -> cache MISS, body re-runs
    run_card_frame(56.0f, 41.0f, 0x2222ull);
    check(body_runs == 2u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);

    // Frame 5: Explicit invalidation -> cache MISS, body re-runs
    invalidate_cached_subtree(sub_id, ctx);
    run_card_frame(56.0f, 41.0f, 0x2222ull);
    check(body_runs == 3u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);

    {
        const uint32_t scroll = id("layout_cache_scroll");
        const uint32_t cache = id("layout_cache_rows");
        const uint32_t first = id("layout_cache_row");
        const uint32_t sibling = id("layout_cache_sibling");
        const Color normal = Color::rgb_hex(0x1B2231);
        const Color highlight = Color::rgb_hex(0x3157FA);
        constexpr uint32_t row_count = 48u;
        const uint32_t target = id_index(first, row_count - 1u);
        uint32_t declarations = 0u;
        const auto run = [&](float offset, bool down, uint64_t revision, bool cached,
                             bool unsupported = false, bool override_label = false) noexcept {
            set_scroll_offset(scroll, {0.0f, offset});
            begin_frame(ctx, {.viewport_w=140u, .viewport_h=120u, .dt_seconds=1.f/60.f,
                              .pointer_pos={4.0f, 62.0f}, .pointer_down=down});
            begin_box({.id=scroll, .axis=Axis::Col, .width=Sizing::fixed(120.0f), .height=Sizing::fixed(80.0f),
                .background=Color::black(), .radius=Corners::all(8.0f), .scroll_y=true, .show_scrollbar=false});
            if (!cached || begin_cached_layout(cache, revision)) {
                if (cached) ++declarations;
                for (uint32_t i = 0u; i < row_count; ++i) {
                    const uint32_t row = id_index(first, i);
                    begin_box({.id=row, .width=Sizing::fixed(120.0f), .height=Sizing::fixed(20.0f),
                        .padding={.left=16.0f},
                        .background=normal, .hover_background=highlight,
                        .position_mode=unsupported && i == 0u ? PositionMode::Sticky : PositionMode::Flow});
                    text(i == row_count - 1u ? "Last visible order" : "Order", {.color=Color::white()});
                    end_box();
                }
                if (cached) end_cached_subtree();
            }
            end_box();
            box({.id=sibling,.width=Sizing::fixed(15.0f),.height=Sizing::fixed(12.0f)});
            if (override_label) set_a11y_override({.element_id=target,.label=str_lit("Selected order"),.has_label=true});
            end_frame(ctx);
        };
        const auto pixels = [&]() noexcept {
            uint64_t hash = 14695981039346656037ull;
            check(render_headless_pixels(ctx, {.frame_width=140u,.frame_height=120u,.width=140u,.height=120u,
                .receive=[](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* data) noexcept {
                    auto& hash = *static_cast<uint64_t*>(data);
                    for (uint32_t y = 0u; y < h; ++y) {
                        for (uint32_t x = 0u; x < w * 4u; ++x) hash = (hash ^ rgba[y * pitch + x]) * 1099511628211ull;
                    }
                    return true;
                },.user_data=&hash}), __LINE__);
            return hash;
        };
        const float bottom = static_cast<float>(row_count) * 20.0f - 80.0f;
        run(0.0f, false, 1u, true);
        run(bottom, false, 1u, true);
        run(bottom, true, 1u, true);
        run(bottom, false, 1u, true, false, true);
        const uint64_t mid_hover = pixels();
        check(declarations == 1u && clicked(target) && hovered(target), __LINE__);
        ElementGeometry g = {};
        check(element_geometry(target, &g) && g.bounds.y == 60.0f && g.visible_bounds.h == 20.0f, __LINE__);
        const uint32_t first_row = id_index(first, 0u);
        Vec2 local = {};
        check(element_geometry(first_row, &g) && g.bounds.y == -bottom && g.visible_bounds.is_empty() &&
              screen_to_element_local(first_row, {2.0f, 4.0f - bottom}, &local) &&
              local.x == 2.0f && local.y == 4.0f, __LINE__);
        const auto nodes = frame_a11y_nodes(ctx);
        const auto* row = find_a11y_node(target, ctx);
        const auto* tail = find_a11y_node(sibling, ctx);
        check(row && tail && row < tail && row->bounds.y == 60.0f &&
              (row->state_flags & A11yState_Hovered) && row->first_child_idx < nodes.size() &&
              row->label.length == 14u && nodes[row->first_child_idx].label.length == 18u, __LINE__);
        // A cache hit must animate rather than snapping directly to the final color.
        for (unsigned i = 0; i < 24; ++i) run(bottom, false, 1u, true);
        const uint64_t cached_pixels = pixels();
        check(declarations == 1u && (system_preferences(ctx).reduced_motion || mid_hover != cached_pixels), __LINE__);
        run(bottom, false, 1u, false);
        check(cached_pixels == pixels(), __LINE__);
        run(bottom, false, 1u, true);
        const auto* restored = find_a11y_node(target, ctx);
        check(restored && restored->label.length == 0u && (restored->state_flags & A11yState_Hovered), __LINE__);
        run(0.0f, false, 1u, true);
        run(0.0f, false, 1u, true);
        const auto* away = find_a11y_node(target, ctx);
        const auto refreshed = frame_a11y_nodes(ctx);
        check(away && !(away->state_flags & (A11yState_Hovered | A11yState_Pressed)) &&
              away->bounds.y == bottom + 60.0f && away->label.length == 0u &&
              away->first_child_idx < refreshed.size() && refreshed[away->first_child_idx].label.length == 18u, __LINE__);
        run(0.0f, false, 2u, true, true);
        run(0.0f, false, 2u, true, true);
        check(declarations == 3u && frame_stats(ctx).cached_subtree_hits == 0u, __LINE__);
    }

    {
        const uint32_t shared = id("retained_semantic_duplicate");
        const uint32_t other = id("retained_semantic_other");
        const uint32_t cache = id("retained_semantic_duplicate_scope");
        constexpr uint32_t interaction = A11yState_Hovered | A11yState_Pressed | A11yState_Focused;
        struct Step { Vec2 pointer; uint32_t focus, active, expected; };
        const Step steps[] = {
            {{5, 5}, 0u, 0u, 0u},
            {{5, 5}, shared, 0u, A11yState_Focused | A11yState_Hovered},
            {{5, 5}, 0u, other, 0u},
            {{195, 115}, shared, shared, A11yState_Focused | A11yState_Pressed},
            {{195, 115}, 0u, 0u, 0u},
        };
        for (const Step& step : steps) {
            begin_frame(ctx, {.viewport_w=200u, .viewport_h=120u, .pointer_pos=step.pointer});
            request_focus(step.focus);
            set_active(step.active);
            begin_box({.axis=Axis::Col});
            for (uint32_t i = 0u; i < 2u; ++i) {
                if (!begin_cached_layout(id_index(cache, i), 1u)) continue;
                begin_box({.id=shared, .width=Sizing::fixed(120), .height=Sizing::fixed(40),
                           .background=Color::black(), .hover_background=Color::white()});
                text("Shared semantic identifier");
                end_box();
                end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
            uint32_t copies = 0u;
            for (const auto& node : frame_a11y_nodes(ctx)) {
                if (node.id != shared) continue;
                ++copies;
                check((node.state_flags & interaction) == step.expected, __LINE__);
            }
            check(copies == 2u, __LINE__);
            if (&step != steps) check(frame_stats(ctx).cached_subtree_hits == 2u, __LINE__);
        }
    }

    {
        const uint32_t first = id("retained_bounds_first");
        const uint32_t second = id("retained_bounds_second");
        const uint32_t shared = id("retained_bounds_shared");
        const uint32_t floating = id("retained_bounds_anchor");
        const FrameDesc frame{.viewport_w=240u, .viewport_h=180u};
        const auto cached = [&](uint32_t scope, float width, bool rebuild) noexcept {
            const bool declare = begin_cached_layout(scope, 1u);
            check(declare == rebuild, __LINE__);
            if (declare) {
                box({.id=shared,.width=Sizing::fixed(width),.height=Sizing::fixed(20.0f),.background=Color::white()});
                end_cached_subtree();
            }
        };
        const auto live = [&]() noexcept {
            box({.id=shared,.width=Sizing::fixed(40.0f),.height=Sizing::fixed(20.0f)});
        };
        const auto run = [&](float offset, bool live_last, uint32_t expected_builds, bool invalidate = false) noexcept {
            begin_frame(ctx, frame);
            begin_box({.axis=Axis::Col,.width=Sizing::fixed(200.0f),.height=Sizing::fixed(140.0f),.padding={.top=offset}});
            if (!live_last) live();
            cached(first, 60.0f, expected_builds == 2u);
            cached(second, 80.0f, expected_builds != 0u);
            if (invalidate) invalidate_cached_subtree(second, ctx);
            if (live_last) live();
            end_box();
            box({.id=floating,.width=Sizing::percent(0.5f),.height=Sizing::fixed(4.0f),
                .attach_to=AttachTo::Element,.attach_element_id=shared});
            end_frame(ctx);

            const Rect bounds = element_bounds(shared);
            const Rect anchor = element_bounds(floating);
            check(bounds.y == offset + 40.0f && bounds.w == (live_last ? 40.0f : 80.0f), __LINE__);
            check(anchor.y == bounds.y + 20.0f && anchor.w == 0.5f * bounds.w, __LINE__);
            check(frame_stats(ctx).cached_subtree_hits == 2u - expected_builds, __LINE__);
        };
        run(10.0f, false, 2u);
        run(15.0f, false, 0u, true);
        run(20.0f, false, 1u);
        run(25.0f, true, 0u);
        for (uint32_t i = 0u; i < 4u; ++i) {
            begin_frame(ctx, frame);
            end_frame(ctx);
            check(element_bounds(shared).is_empty(), __LINE__);
        }
        run(8.0f, false, 0u);
        constexpr uint32_t inactive_frames = 256u;
        for (uint32_t i = 0u; i < inactive_frames; ++i) {
            begin_frame(ctx, frame);
            end_frame(ctx);
        }
        run(8.0f, false, 2u);
    }

    {
        constexpr uint32_t rows = 132u;
        const uint32_t base = id("retained_rows");
        const uint32_t shared = id("retained_rows_shared");
        const uint32_t anchor = id("retained_rows_anchor");
        const auto row_id = [&](uint32_t row) noexcept { return id_index(base, row); };
        const auto run = [&](bool filter, bool reverse, uint32_t expected_builds, float top = 0.0f) noexcept {
            begin_frame(ctx, {.viewport_w=240u, .viewport_h=180u});
            begin_box({.axis=Axis::Col,.width=Sizing::fixed(200.0f),.height=Sizing::fixed(140.0f),
                       .padding={.top=top},.scroll_y=true});
            uint32_t builds = 0u;
            for (uint32_t i = 0u; i < rows; ++i) {
                const uint32_t row = reverse ? rows - 1u - i : i;
                if (filter && (row % 3u) == 0u) continue;
                if (begin_cached_layout(id_index(row_id(row), 23u), 1u)) {
                    ++builds;
                    box({.id=row_id(row),.width=Sizing::fixed(180.0f),.height=Sizing::fixed(12.0f),
                         .background=Color::white()});
                    if (row == 1u || row == 2u) {
                        box({.id=shared,.width=Sizing::fixed(static_cast<float>(row)),.height=Sizing::fixed(0.0f)});
                    }
                    end_cached_subtree();
                }
            }
            end_box();
            const uint32_t front = reverse ? rows - 1u : (filter ? 1u : 0u);
            box({.id=anchor,.width=Sizing::percent(0.5f),.height=Sizing::fixed(4.0f),
                 .attach_to=AttachTo::Element,.attach_element_id=row_id(front)});
            end_frame(ctx);
            const uint32_t present = filter ? rows * 2u / 3u : rows;
            check(builds == expected_builds && frame_stats(ctx).cached_subtree_hits == present - builds, __LINE__);
            const auto* front_semantics = find_a11y_node(row_id(front), ctx);
            check(element_bounds(row_id(front)).y == top && front_semantics && front_semantics->bounds.y == top, __LINE__);
            const Rect anchored = element_bounds(anchor);
            check(anchored.y == top + 12.0f && anchored.w == 90.0f, __LINE__);
            check((find_a11y_node(row_id(0u), ctx) == nullptr) == filter, __LINE__);
            check(element_bounds(shared).w == (reverse ? 1.0f : 2.0f), __LINE__);
        };
        run(false, false, rows);
        for (uint32_t i = 0u; i < 6u; ++i) run(true, false, 0u);
        run(true, false, 0u, 32.0f);
        run(false, true, 0u);
        run(false, true, 0u, 16.0f);
    }

    const uint32_t first_id = id("cache_scope_first");
    const uint32_t second_id = id("cache_scope_second");
    const uint32_t sibling_id = id("cache_scope_sibling");
    const auto check_geometry = [&](uint32_t id, float x, float y) noexcept {
        ElementGeometry g = {};
        check(element_geometry(id, &g) && g.bounds.x == x && g.bounds.y == y &&
              g.bounds.w == 20.0f && g.bounds.h == 10.0f, __LINE__);
    };
    const auto check_nested_scope = [&](uint32_t outer_id, uint32_t nested_id, uint32_t depth) noexcept {
        uint32_t builds = 0u;
        for (uint32_t frame = 0; frame < 2; ++frame) {
            begin_frame(ctx, {.viewport_w = 240, .viewport_h = 160, .pointer_pos = {-100.0f, -100.0f}});
            begin_box({.axis = Axis::Row, .width = Sizing::fixed(240.0f), .height = Sizing::fixed(160.0f)});
            check(begin_cached_subtree(0u, 0u), __LINE__);
            if (begin_cached_subtree(outer_id, 0x1234ull)) {
                ++builds;
                uint32_t opened = 0u;
                for (; opened < depth; ++opened) {
                    if (!begin_cached_subtree(nested_id, 0x1234ull)) break;
                }
                check(opened == depth, __LINE__);
                box({.id = first_id, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f),
                     .background = Color::rgb_hex(0x334155)});
                for (; opened > 0u; --opened) end_cached_subtree();
                box({.id = second_id, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f),
                     .background = Color::rgb_hex(0x64748B)});
                end_cached_subtree();
            }
            end_cached_subtree();
            box({.id = sibling_id, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f),
                 .background = Color::rgb_hex(0x0F172A)});
            end_box();
            end_frame(ctx);
            check(builds == 1u && frame_stats(ctx).cached_subtree_hits == frame, __LINE__);
            check_geometry(first_id, 0.0f, 0.0f);
            check_geometry(second_id, 0.0f, 10.0f);
            check_geometry(sibling_id, 20.0f, 0.0f);
        }
    };
    check_nested_scope(id("cache_with_disabled_scope"), 0u, 1u);
    check_nested_scope(id("cache_with_deep_scopes"), id("cache_nested_scope"), 32u);

    const uint32_t fixed_cache_id = id("cache_with_fixed_child");
    const uint32_t fixed_id = id("cache_fixed_child");
    for (uint32_t frame = 0u; frame < 2u; ++frame) {
        begin_frame(ctx, {.viewport_w = 240, .viewport_h = 160, .pointer_pos = {-100.0f, -100.0f}});
        if (begin_cached_subtree(fixed_cache_id, 0x1234ull)) {
            box({.width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f)});
            box({.id = fixed_id, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f),
                 .background = Color::rgb_hex(0xFF0000), .position_mode = PositionMode::Fixed,
                 .insets = Insets::trbl(40.0f, 0.0f, 0.0f, 60.0f, InsetFlag_Top | InsetFlag_Left)});
            end_cached_subtree();
        }
        end_frame(ctx);
        check_geometry(fixed_id, 60.0f, 40.0f);
        check(render_headless_pixels(ctx, {
            .frame_width = 240, .frame_height = 160, .x = 70, .y = 45, .width = 1, .height = 1,
            .clear_color = Color::white(),
            .receive = [](const uint8_t* rgba, uint32_t, uint32_t, uint32_t, void*) noexcept {
                return rgba[0] > 240u && rgba[1] < 16u && rgba[2] < 16u;
            },
        }), __LINE__);
    }

    std::remove(file_miss);
    std::remove(file_hit);
    std::remove(file_shift);
    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}
