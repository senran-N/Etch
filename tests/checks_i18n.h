#pragma once

#include "etch/etch.h"
#include "etch_testing.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstring>

// Production i18n, locale/HarfBuzz locl, OS font fallback, RTL layout/control mirroring,
// and localized UiStrings regression suite.
inline bool verify_i18n_checks() noexcept {
    using namespace etch;
    bool ok = true;
    const auto fail = [&](const char* name, uint32_t detail = 0u) noexcept {
        std::fprintf(stderr, "i18n_checks FAILED in %s (detail=%u)\n", name, detail);
        ok = false;
    };

    if (!verify_i18n_shaping_and_fallback_internal()) {
        fail("verify_i18n_shaping_and_fallback_internal");
    }

    Context* restore = current_context();
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    set_current_context(ctx);

    // 1. Runtime set_layout_direction(Rtl) / reset_layout_direction + Row X mirroring.
    {
        const uint32_t row_a = id("i18n_row_a");
        const uint32_t row_b = id("i18n_row_b");
        const auto build_row = [&]() noexcept {
            begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 120u});
            begin_box({.axis = Axis::Row, .width = Sizing::fixed(400.0f), .height = Sizing::fixed(60.0f), .gap = 10.0f});
            box({.id = row_a, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(40.0f)});
            box({.id = row_b, .width = Sizing::fixed(80.0f), .height = Sizing::fixed(40.0f)});
            end_box();
            end_frame(ctx);
        };

        set_layout_direction(ctx, LayoutDirection::Ltr);
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("dir_ltr_active");
        build_row();
        const Rect ltr_a = element_bounds(row_a);
        const Rect ltr_b = element_bounds(row_b);
        if (!(ltr_a.x < ltr_b.x)) fail("row_ltr_order");

        set_layout_direction(ctx, LayoutDirection::Rtl);
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("dir_rtl_active");
        build_row();
        const Rect rtl_a = element_bounds(row_a);
        const Rect rtl_b = element_bounds(row_b);
        if (!(rtl_a.x > rtl_b.x && rtl_a.x > 300.0f)) fail("row_rtl_order");

        reset_layout_direction(ctx);
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("dir_reset_ltr");
    }

    // 2. Slider RTL mirroring: pointer X -> inverted value, keyboard Left/Right inversion,
    //    and fill rect anchored to the right edge in both Track and Compact styles.
    {
        const uint32_t sl_track = id("i18n_slider_track");
        const uint32_t sl_bar = id("i18n_slider_bar");
        const Color kFillCol = Color::rgb_hex(0x2288EEu);
        float val_track = 0.25f;
        float val_bar = 0.25f;

        const auto run_sliders = [&](Vec2 ptr, bool down, uint32_t key = 0u) noexcept {
            begin_frame(ctx, {
                .viewport_w = 400u,
                .viewport_h = 200u,
                .dt_seconds = 1.0f / 60.0f,
                .pointer_pos = ptr,
                .pointer_down = down,
                .key_pressed_code = key,
            });
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(200.0f), .height = Sizing::fixed(120.0f), .gap = 12.0f});
            slider({
                .id = sl_track,
                .label = {},
                .value = &val_track,
                .min_value = 0.0f,
                .max_value = 1.0f,
                .width = Sizing::fixed(200.0f),
                .height_px = 28.0f,
                .fill_color = kFillCol,
                .style = SliderStyle::Track,
                .show_value = false,
            });
            slider({
                .id = sl_bar,
                .label = {},
                .value = &val_bar,
                .min_value = 0.0f,
                .max_value = 1.0f,
                .width = Sizing::fixed(200.0f),
                .height_px = 28.0f,
                .fill_color = kFillCol,
                .style = SliderStyle::CompactBar,
            });
            end_box();
            end_frame(ctx);
        };

        // Prime bounds in LTR
        set_layout_direction(ctx, LayoutDirection::Ltr);
        run_sliders({-10.0f, -10.0f}, false);
        const Rect tb = element_bounds(sl_track);
        const Rect bb = element_bounds(sl_bar);

        // Verify LTR fill prims start at x ~= 0
        bool found_ltr_track_fill = false, found_ltr_bar_fill = false;
        for (const Prim& p : frame_prims(ctx)) {
            if ((p.style.x & 15u) != uint32_t(PrimKind::Rect) || p.style.y != kFillCol.pack_rgba8()) continue;
            if (p.bounds.y >= tb.y && p.bounds.y <= tb.y + tb.h && p.bounds.x <= tb.x + 1.0f && p.bounds.z > 20.0f) {
                found_ltr_track_fill = true;
            }
            if (p.bounds.y >= bb.y && p.bounds.y <= bb.y + bb.h && p.bounds.x <= bb.x + 1.0f && p.bounds.z > 20.0f) {
                found_ltr_bar_fill = true;
            }
        }
        if (!found_ltr_track_fill || !found_ltr_bar_fill) fail("slider_ltr_fill_rect");

        // Switch to RTL: fill prims must anchor on the right edge (x > 100, x + w ~= 200).
        set_layout_direction(ctx, LayoutDirection::Rtl);
        run_sliders({-10.0f, -10.0f}, false);
        bool found_rtl_track_fill = false, found_rtl_bar_fill = false;
        for (const Prim& p : frame_prims(ctx)) {
            if ((p.style.x & 15u) != uint32_t(PrimKind::Rect) || p.style.y != kFillCol.pack_rgba8()) continue;
            const float right = p.bounds.x + p.bounds.z;
            if (p.bounds.y >= tb.y && p.bounds.y <= tb.y + tb.h &&
                p.bounds.x > tb.x + 100.0f && std::fabs(right - (tb.x + tb.w)) < 2.0f)
            {
                found_rtl_track_fill = true;
            }
            if (p.bounds.y >= bb.y && p.bounds.y <= bb.y + bb.h &&
                p.bounds.x > bb.x + 100.0f && std::fabs(right - (bb.x + bb.w)) < 2.0f)
            {
                found_rtl_bar_fill = true;
            }
        }
        if (!found_rtl_track_fill || !found_rtl_bar_fill) fail("slider_rtl_fill_rect");

        // Pointer click at 20% from left edge (x = 40 of 200) in RTL => value ~= 0.80.
        run_sliders({tb.x + 40.0f, tb.y + tb.h * 0.5f}, true);
        if (std::fabs(val_track - 0.80f) > 0.03f) fail("slider_rtl_drag_value", static_cast<uint32_t>(val_track * 100.0f));
        run_sliders({tb.x + 40.0f, tb.y + tb.h * 0.5f}, false);

        // Keyboard Left increases and Right decreases in RTL.
        request_focus(sl_track);
        const float before_k = val_track;
        run_sliders({-10.0f, -10.0f}, false, SDLK_LEFT);
        if (!(val_track > before_k)) fail("slider_rtl_key_left");
        const float after_left = val_track;
        run_sliders({-10.0f, -10.0f}, false, SDLK_RIGHT);
        if (!(val_track < after_left)) fail("slider_rtl_key_right");

        reset_layout_direction(ctx);
    }

    // 3. Toggle switch RTL knob mirroring (off on right, on on left in RTL).
    {
        const uint32_t tg_id = id("i18n_toggle");
        const Color kThumbCol = Color::rgb_hex(0xF5E142u);
        bool on = false;

        auto find_thumb_x = [&](LayoutDirection dir, bool state) noexcept -> float {
            on = state;
            set_layout_direction(ctx, dir);
            // Step spring cleanly to settled position.
            for (uint32_t f = 0u; f < 30u; ++f) {
                begin_frame(ctx, {.viewport_w = 200u, .viewport_h = 80u, .dt_seconds = 1.0f / 30.0f});
                toggle_switch({
                    .id = tg_id,
                    .label = {},
                    .value = &on,
                    .track_width_px = 44.0f,
                    .track_height_px = 24.0f,
                    .thumb_color = kThumbCol,
                });
                end_frame(ctx);
            }
            const Rect r = element_bounds(tg_id);
            for (const Prim& p : frame_prims(ctx)) {
                if ((p.style.x & 15u) == uint32_t(PrimKind::Rect) && p.style.y == kThumbCol.pack_rgba8()) {
                    return p.bounds.x - r.x;
                }
            }
            return -1.0f;
        };

        const float ltr_off_x = find_thumb_x(LayoutDirection::Ltr, false);
        const float ltr_on_x  = find_thumb_x(LayoutDirection::Ltr, true);
        const float rtl_off_x = find_thumb_x(LayoutDirection::Rtl, false);
        const float rtl_on_x  = find_thumb_x(LayoutDirection::Rtl, true);
        if (!(ltr_off_x >= 0.0f && ltr_off_x < 10.0f && ltr_on_x > 18.0f)) fail("toggle_ltr_knob");
        if (!(rtl_off_x > 18.0f && rtl_on_x >= 0.0f && rtl_on_x < 10.0f)) fail("toggle_rtl_knob");
        reset_layout_direction(ctx);
    }

    // 4. Vertical scrollbar placement on left edge in RTL (scroll box + virtual list).
    {
        const uint32_t sb_box = id("i18n_scroll_box");
        const uint32_t sb_vl  = id("i18n_scroll_vlist");

        const auto run_scroll_box = [&](Vec2 ptr, bool down) noexcept {
            begin_frame(ctx, {.viewport_w = 300u, .viewport_h = 200u, .dt_seconds = 1.0f / 60.0f,
                              .pointer_pos = ptr, .pointer_down = down});
            begin_box({
                .id = sb_box,
                .axis = Axis::Col,
                .width = Sizing::fixed(200.0f),
                .height = Sizing::fixed(100.0f),
                .scroll_y = true,
                .show_scrollbar = true,
            });
            for (uint32_t i = 0u; i < 20u; ++i) {
                box({.width = Sizing::fixed(180.0f), .height = Sizing::fixed(30.0f)});
            }
            end_box();
            end_frame(ctx);
        };

        // In RTL, clicking/dragging near the LEFT edge (x = 4, y = 70) must jump scroll_y > 0,
        // while clicking near the RIGHT edge (x = 196, y = 70) must NOT drag the scrollbar.
        set_layout_direction(ctx, LayoutDirection::Rtl);
        set_scroll_offset(sb_box, {0.0f, 0.0f});
        run_scroll_box({-10.0f, -10.0f}, false);
        run_scroll_box({-10.0f, -10.0f}, false);
        const Rect sbr = element_bounds(sb_box);
        // Right edge click should not scroll in RTL.
        run_scroll_box({sbr.x + sbr.w - 4.0f, sbr.y + 75.0f}, true);
        run_scroll_box({sbr.x + sbr.w - 4.0f, sbr.y + 75.0f}, false);
        if (scroll_offset(sb_box).y > 1.0f) fail("scrollbar_rtl_hit_right_unexpected");

        // Left edge click MUST grab/jump vertical scrollbar in RTL.
        run_scroll_box({sbr.x + 4.0f, sbr.y + 75.0f}, true);
        run_scroll_box({sbr.x + 4.0f, sbr.y + 75.0f}, false);
        if (scroll_offset(sb_box).y <= 10.0f) fail("scrollbar_rtl_left_drag_failed");

        // Virtual list vertical scrollbar on left edge in RTL.
        const auto run_vlist = [&](Vec2 ptr, bool down) noexcept {
            begin_frame(ctx, {.viewport_w = 300u, .viewport_h = 200u, .dt_seconds = 1.0f / 60.0f,
                              .pointer_pos = ptr, .pointer_down = down});
            const VirtualListSlice sl = begin_virtual_list({
                .id = sb_vl,
                .item_count = 100u,
                .item_height_px = 24.0f,
                .width = Sizing::fixed(200.0f),
                .height = Sizing::fixed(100.0f),
                .show_scrollbar = true,
            });
            for (uint32_t i = sl.first_index; i < sl.end_index; ++i) {
                box({.width = Sizing::grow(), .height = Sizing::fixed(24.0f)});
            }
            end_virtual_list();
            end_frame(ctx);
        };
        set_virtual_list_scroll_offset(sb_vl, 0.0);
        run_vlist({-10.0f, -10.0f}, false);
        run_vlist({-10.0f, -10.0f}, false);
        const Rect vlr = element_bounds(sb_vl);
        run_vlist({vlr.x + 4.0f, vlr.y + 75.0f}, true);
        run_vlist({vlr.x + 4.0f, vlr.y + 75.0f}, false);
        if (virtual_list_scroll_offset(sb_vl) <= 10.0) fail("vlist_scrollbar_rtl_left_drag_failed");

        // Tree node indent mirroring to right side in RTL.
        const uint32_t tn_root = id("i18n_tree_root");
        const uint32_t tn_child = id("i18n_tree_child");
        const uint32_t root_chev = id_index(tn_root, 0x7EE0u);
        const uint32_t child_chev = id_index(tn_child, 0x7EE0u);
        begin_frame(ctx, {.viewport_w = 300u, .viewport_h = 200u});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(260.0f), .height = Sizing::fixed(120.0f)});
        if (begin_tree_node({.id = tn_root, .label = str_lit("Root"), .indent_px = 20.0f, .default_open = true}).open) {
            begin_tree_node({.id = tn_child, .label = str_lit("Child"), .indent_px = 20.0f, .leaf = true});
            end_tree_node();
        }
        end_box();
        end_frame(ctx);
        const Rect rc = element_bounds(root_chev);
        const Rect cc = element_bounds(child_chev);
        if (!(cc.x < rc.x - 15.0f)) fail("tree_node_rtl_indent_mirror");

        // RTL Table: column 0 header + cells + frozen column clear the left vertical scrollbar gutter (thumb + hit track).
        {
            const uint32_t tbl_id = id("i18n_rtl_table");
            const uint32_t col0_id = id("i18n_rtl_col0");
            const uint32_t col1_id = id("i18n_rtl_col1");
            const uint32_t hdr0_id = id_index(col0_id, 0x7601u);
            const TableColumnDesc cols[] = {
                {.id = col0_id, .title = str_lit("Name"), .sizing = TableColumnSizing::Fixed, .width = 160.0f, .min_width = 120.0f, .sortable = true},
                {.id = col1_id, .title = str_lit("Value"), .sizing = TableColumnSizing::Fixed, .width = 240.0f, .min_width = 120.0f},
            };
            table_set_frozen_columns(tbl_id, 1u);
            TableResult tres = {};
            const auto run_rtl_table = [&](Vec2 ptr, bool down, Vec2 scroll = {}) noexcept {
                begin_frame(ctx, {
                    .viewport_w = 400u,
                    .viewport_h = 220u,
                    .dt_seconds = 1.0f / 60.0f,
                    .pointer_pos = ptr,
                    .pointer_down = down,
                    .scroll_delta = scroll,
                });
                tres = begin_table({
                    .id = tbl_id,
                    .columns = cols,
                    .item_count = 60u,
                    .header_height_px = 28.0f,
                    .row_height_px = 24.0f,
                    .width = Sizing::fixed(260.0f),
                    .height = Sizing::fixed(160.0f),
                    .show_scrollbar = true,
                    .horizontal_scroll = true,
                });
                while (table_next_row()) {
                    if (table_next_column()) text(str_lit("Col0"));
                    if (table_next_column()) text(str_lit("Col1"));
                }
                end_table();
                end_frame(ctx);
            };
            run_rtl_table({-10.0f, -10.0f}, false);
            run_rtl_table({-10.0f, -10.0f}, false);
            const Rect outer_r = element_bounds(id_index(tbl_id, 0x7400u));
            const Rect hdr0_r = element_bounds(hdr0_id);
            const uint32_t row0_id = table_row_result(tbl_id, 0u).id;
            const Rect cell0_r = element_bounds(id_index(row0_id, 0u));
            if (hdr0_r.x < outer_r.x + 15.5f || cell0_r.x < outer_r.x + 15.5f) {
                fail("rtl_table_col0_gutter_clearance", static_cast<uint32_t>(hdr0_r.x - outer_r.x));
            }
            // Clicking column 0 header near its left edge must sort column 0, not get stolen by scrollbar hit_track.
            const bool prev_desc = tres.sort_descending;
            run_rtl_table({hdr0_r.x + 4.0f, hdr0_r.y + 14.0f}, true);
            run_rtl_table({hdr0_r.x + 4.0f, hdr0_r.y + 14.0f}, false);
            run_rtl_table({-10.0f, -10.0f}, false);
            if (tres.sort_column != 0u || tres.sort_descending == prev_desc) {
                fail("rtl_table_col0_header_click_stolen");
            }
            // Clicking inside the left scrollbar gutter [outer.x + 4] must scroll vertically.
            set_virtual_list_scroll_offset(tbl_id, 0.0);
            run_rtl_table({-10.0f, -10.0f}, false);
            run_rtl_table({outer_r.x + 4.0f, outer_r.y + 110.0f}, true);
            run_rtl_table({outer_r.x + 4.0f, outer_r.y + 110.0f}, false);
            if (virtual_list_scroll_offset(tbl_id) <= 10.0) {
                fail("rtl_table_left_scrollbar_click");
            }
        }

        reset_layout_direction(ctx);
    }

    // 5. set_ui_strings deep-copy & localized text_input / code_editor context menu labels + Undo/Redo execution.
    {
        char cut_tmp[32] = "Couper";
        char copy_tmp[32] = "Copier";
        char paste_tmp[32] = "Coller";
        char sel_tmp[32] = "Tout s\xC3\xA9lectionner";
        char undo_tmp[32] = "Annuler";
        char redo_tmp[32] = "R\xC3\xA9tablir";
        set_ui_strings(ctx, {
            .cut = str_cstr(cut_tmp),
            .copy = str_cstr(copy_tmp),
            .paste = str_cstr(paste_tmp),
            .select_all = str_cstr(sel_tmp),
            .undo = str_cstr(undo_tmp),
            .redo = str_cstr(redo_tmp),
        });
        // Clobber caller stack buffers to prove deep copy into Context.
        std::memset(cut_tmp, 'X', sizeof(cut_tmp) - 1u);
        std::memset(copy_tmp, 'Y', sizeof(copy_tmp) - 1u);
        std::memset(paste_tmp, 'Z', sizeof(paste_tmp) - 1u);
        std::memset(sel_tmp, 'W', sizeof(sel_tmp) - 1u);
        std::memset(undo_tmp, 'U', sizeof(undo_tmp) - 1u);
        std::memset(redo_tmp, 'R', sizeof(redo_tmp) - 1u);

        const uint32_t ti = id("i18n_ti_menu");
        char buf[64] = "Hello";
        uint32_t menu_viewport_h = 320u;
        const auto run_ti = [&](Vec2 ptr, bool ldown = false, bool rdown = false,
                                uint32_t key = 0u, float wheel_y = 0.0f) noexcept -> TextInputResult {
            begin_frame(ctx, {
                .viewport_w = 400u,
                .viewport_h = menu_viewport_h,
                .pointer_pos = ptr,
                .pointer_down = ldown,
                .scroll_delta = {0.0f, wheel_y},
                .right_pointer_down = rdown,
                .key_pressed_code = key,
            });
            const TextInputResult res = text_input({.id = ti, .buffer = buf, .capacity = sizeof(buf), .width = Sizing::fixed(200.0f)});
            end_frame(ctx);
            return res;
        };
        (void)run_ti({-10.0f, -10.0f});
        const Rect tir = element_bounds(ti);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, true);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);

        if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .required_states = A11yState_Disabled}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .required_states = A11yState_Disabled}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Couper")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Copier")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Coller")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Tout s\xC3\xA9lectionner")}))
        {
            fail("ui_strings_localized_context_menu");
        }
        close_popup();

        // Type text to push an undo snapshot, then execute localized Undo and Redo via the context menu.
        request_focus(ti);
        SDL_Event txt_ev = {};
        txt_ev.type = SDL_EVENT_TEXT_INPUT;
        txt_ev.text.text = " World";
        process_event(ctx, txt_ev);
        (void)run_ti({-10.0f, -10.0f});
        if (std::strcmp(buf, "Hello World") != 0) {
            fail("ui_strings_ti_type_before_undo");
        }
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, true);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .forbidden_states = A11yState_Disabled}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .required_states = A11yState_Disabled}))
        {
            fail("ui_strings_ti_undo_enabled_state");
        }
        (void)run_ti({-10.0f, -10.0f}, false, false, SDLK_TAB);
        const TextInputResult after_undo = run_ti({-10.0f, -10.0f}, false, false, SDLK_RETURN);
        if (!after_undo.changed || after_undo.submitted || std::strcmp(buf, "Hello") != 0) {
            fail("ui_strings_ti_menu_undo_exec");
        }
        (void)run_ti({-10.0f, -10.0f});

        // Re-open menu and activate Redo with keypad Enter.
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, true);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .required_states = A11yState_Disabled}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .forbidden_states = A11yState_Disabled}))
        {
            fail("ui_strings_ti_redo_enabled_state");
        }
        (void)run_ti({-10.0f, -10.0f}, false, false, SDLK_HOME);
        const TextInputResult after_redo = run_ti({-10.0f, -10.0f}, false, false, SDLK_KP_ENTER);
        if (!after_redo.changed || after_redo.submitted || std::strcmp(buf, "Hello World") != 0) {
            fail("ui_strings_ti_menu_redo_exec");
        }
        if (!run_ti({-10.0f, -10.0f}, false, false, SDLK_RETURN).submitted) {
            fail("ui_strings_ti_enter_submits_after_menu");
        }

        menu_viewport_h = 140u;
        const Vec2 menu_anchor = {tir.x + 20.0f, tir.y + 10.0f};
        (void)run_ti(menu_anchor, false, true);
        (void)run_ti(menu_anchor);
        A11yNode menu_node = {}, select_all_node = {};
        if (!automation_assert_node(ctx, {.role = A11yRole::Menu}, &menu_node) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Tout s\xC3\xA9lectionner")}, &select_all_node))
        {
            fail("ui_strings_ti_short_menu_nodes");
        } else {
            const Rect menu_r = element_bounds(menu_node.id);
            (void)run_ti(menu_anchor, false, false, SDLK_END);
            const Rect end_r = element_bounds(select_all_node.id);
            if (!focused(select_all_node.id) || end_r.y < menu_r.y || end_r.y + end_r.h > menu_r.y + menu_r.h) {
                fail("ui_strings_ti_short_menu_keyboard_scroll");
            }
            (void)run_ti(menu_anchor, false, false, SDLK_HOME);
            (void)run_ti({menu_r.x + menu_r.w * 0.5f, menu_r.y + 40.0f}, false, false, 0u, -4.0f);
            const Rect select_r = element_bounds(select_all_node.id);
            const Vec2 select_pos = {select_r.x + select_r.w * 0.5f, select_r.y + select_r.h * 0.5f};
            (void)run_ti(select_pos, true);
            const TextInputResult selected = run_ti(select_pos);
            if (menu_r.y < 0.0f || menu_r.y + menu_r.h > static_cast<float>(menu_viewport_h) ||
                select_r.y < menu_r.y || select_r.y + select_r.h > menu_r.y + menu_r.h ||
                selected.selection_anchor_byte != 0u || selected.cursor_byte != selected.byte_length)
            {
                fail("ui_strings_ti_short_menu_scroll_select_all");
            }
        }
        close_popup();

        menu_viewport_h = 4u;
        open_popup(menu_node.id, {20.0f, 20.0f});
        (void)run_ti({-10.0f, -10.0f});
        const Rect tiny_menu = element_bounds(menu_node.id);
        if (tiny_menu.h <= 0.0f || tiny_menu.y < 0.0f || tiny_menu.y + tiny_menu.h > float(menu_viewport_h)) {
            fail("ui_strings_ti_tiny_menu_fits");
        }
        close_popup();
        menu_viewport_h = 320u;

        // Password fields must keep Undo and Redo disabled even after typing.
        const uint32_t pwd_ti = id("i18n_pwd_menu");
        char pwd_buf[32] = "sec";
        const auto run_pwd = [&](Vec2 ptr, bool rdown = false) noexcept {
            begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 320u, .pointer_pos = ptr, .right_pointer_down = rdown});
            text_input({.id = pwd_ti, .buffer = pwd_buf, .capacity = sizeof(pwd_buf), .width = Sizing::fixed(200.0f), .password = true});
            end_frame(ctx);
        };
        run_pwd({-10.0f, -10.0f});
        const Rect pwdr = element_bounds(pwd_ti);
        request_focus(pwd_ti);
        txt_ev.text.text = "ret";
        process_event(ctx, txt_ev);
        run_pwd({-10.0f, -10.0f});
        run_pwd({pwdr.x + 20.0f, pwdr.y + 10.0f}, true);
        run_pwd({pwdr.x + 20.0f, pwdr.y + 10.0f}, false);
        run_pwd({pwdr.x + 20.0f, pwdr.y + 10.0f}, false);
        if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .required_states = A11yState_Disabled}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .required_states = A11yState_Disabled}))
        {
            fail("ui_strings_password_undo_redo_disabled");
        }
        close_popup();

        // code_editor context menu also surfaces localized Undo / Redo and executes them on TextBuffer.
        const uint32_t ce_menu_id = id("i18n_ce_menu");
        TextBuffer ce_menu_tb = {};
        if (!init_text_buffer(&ce_menu_tb, str_lit("alpha")) ||
            !text_buffer_replace(&ce_menu_tb, 5u, 5u, str_lit("\nbeta")))
        {
            fail("ui_strings_ce_tb_init");
        } else {
            const auto run_ce = [&](Vec2 ptr, bool ldown = false, bool rdown = false,
                                    uint32_t key = 0u) noexcept -> CodeEditorResult {
                begin_frame(ctx, {
                    .viewport_w = 400u,
                    .viewport_h = 320u,
                    .pointer_pos = ptr,
                    .pointer_down = ldown,
                    .right_pointer_down = rdown,
                    .key_pressed_code = key,
                });
                const CodeEditorResult cr = code_editor({.id = ce_menu_id, .buffer = &ce_menu_tb,
                                                         .width = Sizing::fixed(240.0f), .height = Sizing::fixed(60.0f)});
                end_frame(ctx);
                return cr;
            };
            (void)run_ce({-10.0f, -10.0f});
            const Rect cer = element_bounds(ce_menu_id);
            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, true);
            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, false);
            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, false);
            A11yNode undo_node = {};
            if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .forbidden_states = A11yState_Disabled}, &undo_node) ||
                !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .required_states = A11yState_Disabled}))
            {
                fail("ui_strings_ce_undo_enabled_state");
            }
            request_focus(undo_node.id);
            const CodeEditorResult ce_after_undo = run_ce({-10.0f, -10.0f}, false, false, SDLK_RETURN);
            if (!ce_after_undo.changed || text_buffer_byte_length(&ce_menu_tb) != 5u) {
                fail("ui_strings_ce_menu_undo_exec");
            }
            (void)run_ce({-10.0f, -10.0f});

            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, true);
            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, false);
            (void)run_ce({cer.x + 40.0f, cer.y + 16.0f}, false, false);
            if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Annuler"), .required_states = A11yState_Disabled}) ||
                !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("R\xC3\xA9tablir"), .forbidden_states = A11yState_Disabled}))
            {
                fail("ui_strings_ce_redo_enabled_state");
            }
            (void)run_ce({-10.0f, -10.0f}, false, false, SDLK_HOME);
            const CodeEditorResult ce_after_redo = run_ce({-10.0f, -10.0f}, false, false, SDLK_KP_ENTER);
            if (!ce_after_redo.changed || text_buffer_byte_length(&ce_menu_tb) != 10u) {
                fail("ui_strings_ce_menu_redo_exec");
            }
            if (!run_ce({-10.0f, -10.0f}, false, false, SDLK_RETURN).changed ||
                text_buffer_byte_length(&ce_menu_tb) != 11u)
            {
                fail("ui_strings_ce_enter_inserts_after_menu");
            }
            free_text_buffer(&ce_menu_tb);
        }

        // Empty UiStringsDesc reverts to default English labels.
        set_ui_strings(ctx, {});
        (void)run_ti({-10.0f, -10.0f});
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, true);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        (void)run_ti({tir.x + 20.0f, tir.y + 10.0f}, false, false);
        if (!automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Undo")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Redo")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Cut")}) ||
            !automation_assert_node(ctx, {.role = A11yRole::MenuItem, .label_contains = str_lit("Select all")}))
        {
            fail("ui_strings_revert_default_english");
        }
        close_popup();
    }

    // 6. FontSlot snapshot safety across dynamic fallback font growth + '\t' in text_input, code_editor, and draw_text.
    {
        Context* fresh = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
        if (!fresh) {
            fail("font_slot_snapshot_ctx_create");
        } else {
            set_current_context(fresh);
            char ti_buf[64] = "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\tA";
            const uint32_t ti_id = id("t2a_slot_snap_ti");
            const uint32_t ce_id = id("t2a_slot_snap_ce");
            TextBuffer ce_tb = {};
            if (!init_text_buffer(&ce_tb, str_lit("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\tA"))) {
                fail("font_slot_snapshot_tb_init");
            } else {
                const auto run_snap = [&](Vec2 ptr, bool down) noexcept -> TextInputResult {
                    begin_frame(fresh, {.viewport_w = 500u, .viewport_h = 260u, .pointer_pos = ptr, .pointer_down = down});
                    begin_box({.axis = Axis::Col, .width = Sizing::fixed(460.0f), .height = Sizing::fixed(240.0f), .gap = 8.0f});
                    const TextInputResult r = text_input({.id = ti_id, .buffer = ti_buf, .capacity = sizeof(ti_buf), .width = Sizing::fixed(320.0f)});
                    (void)code_editor({.id = ce_id, .buffer = &ce_tb, .width = Sizing::fixed(320.0f), .height = Sizing::fixed(80.0f)});
                    begin_box({.width = Sizing::fixed(320.0f), .height = Sizing::fixed(32.0f)});
                    draw_text({.text = str_lit("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\tA"), .pos = {4.0f, 4.0f}, .size = 14.0f,
                               .shadow_color = Color::rgba8(0, 0, 0, 128), .shadow_offset = {1.0f, 1.0f}});
                    end_box();
                    end_box();
                    end_frame(fresh);
                    return r;
                };
                (void)run_snap({-10.0f, -10.0f}, false);
                const Rect tir = element_bounds(ti_id);
                const TextInputResult clicked_end = run_snap({tir.x + tir.w - 8.0f, tir.y + tir.h * 0.5f}, true);
                (void)run_snap({tir.x + tir.w - 8.0f, tir.y + tir.h * 0.5f}, false);
                if (clicked_end.cursor_byte != static_cast<uint32_t>(std::strlen(ti_buf))) {
                    fail("font_slot_snapshot_hit_test_past_tab", clicked_end.cursor_byte);
                }
                free_text_buffer(&ce_tb);
            }
            destroy_context(fresh);
            set_current_context(ctx);
        }
    }

    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}
