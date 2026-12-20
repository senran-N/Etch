#pragma once
#include "etch/etch.h"
#include "etch/etch_c.h"
#include "etch_testing.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

inline bool verify_state_map_pressure() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;

    constexpr uint32_t near_capacity = (32768u * 3u) / 4u - 1u;
    const uint32_t visited_id = id("state_pressure_visited");
    const uint32_t focused_id = id("state_pressure_focused");
    const uint32_t unseen_id = id("state_pressure_unseen");
    const uint32_t bulk_id = id("state_pressure_bulk");
    const uint32_t inserted_id = id("state_pressure_inserted");
    begin_frame(ctx, {});
    set_collapsible_open(visited_id, true);
    set_collapsible_open(focused_id, true);
    set_collapsible_open(unseen_id, true);
    request_focus(focused_id);
    end_frame(ctx);

    begin_frame(ctx, {});
    for (uint32_t i = 0u; i < near_capacity - 3u; ++i) set_collapsible_open(id_index(bulk_id, i), true);
    end_frame(ctx);

    begin_frame(ctx, {});
    box({.id = visited_id, .width = Sizing::fixed(20.0f), .height = Sizing::fixed(20.0f)});
    const bool visited_kept = is_collapsible_open(visited_id);
    const bool unseen_still_present = is_collapsible_open(unseen_id);
    set_collapsible_open(inserted_id, true);
    const bool focus_kept = focused(focused_id) && is_collapsible_open(focused_id);
    const bool oldest_evicted = !is_collapsible_open(unseen_id);
    const bool inserted = is_collapsible_open(inserted_id);
    end_frame(ctx);
    destroy_context(ctx);
    set_current_context(nullptr);
    if (!visited_kept || !unseen_still_present || !focus_kept || !oldest_evicted || !inserted) {
        std::fprintf(stderr, "StateMap pressure: visited=%d unseen-before-insert=%d focus=%d evicted=%d inserted=%d\n",
                     visited_kept, unseen_still_present, focus_kept, oldest_evicted, inserted);
        return false;
    }
    return true;
}

inline bool verify_elastic_restraint_cpu() noexcept {
    using namespace etch;
    if (!verify_state_map_pressure() || !verify_sparse_frame_widget_state()) return false;
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    set_current_context(ctx);
    bool ok = true;
    const auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            std::fprintf(stderr, "elastic_restraint_cpu check failed at line %d\n", line);
            ok = false;
        }
    };

    // Wheel momentum survives a disabled axis and StateMap growth while another widget scrolls.
    {
        const uint32_t scroll_id = id("inertia_scroll");
        const uint32_t list_id = id("inertia_list");
        const uint32_t filler_id = id("inertia_filler");
        const auto frame = [&](bool scroll_enabled, Vec2 pointer = {-100.0f, -100.0f},
                               Vec2 wheel = {}, bool grow_states = false) noexcept {
            begin_frame(ctx, {.viewport_w = 360, .viewport_h = 200, .dt_seconds = 1.0f / 60.0f,
                              .pointer_pos = pointer, .scroll_delta = wheel});
            begin_box({.axis = Axis::Row, .gap = 12.0f});
            begin_box({.id = scroll_id, .axis = Axis::Col, .width = Sizing::fixed(112.0f),
                       .height = Sizing::fixed(80.0f), .scroll_y = scroll_enabled});
            for (int row = 0; row < 8; ++row) {
                box({.width = Sizing::grow(), .height = Sizing::fixed(28.0f)});
            }
            end_box();
            begin_virtual_list({.id = list_id, .item_count = 64u, .item_height_px = 24.0f,
                                .width = Sizing::fixed(112.0f), .height = Sizing::fixed(80.0f)});
            end_virtual_list();
            end_box();
            if (grow_states) {
                for (uint32_t i = 0u; i < 384u; ++i) set_collapsible_open(id_index(filler_id, i), true);
            }
            end_frame(ctx);
        };
        frame(true);
        const Rect scroll_box = element_bounds(scroll_id);
        const Rect list_box = element_bounds(list_id);
        frame(false, {scroll_box.x + 12.0f, scroll_box.y + 12.0f}, {0.0f, -1.0f});
        const float paused = scroll_offset(scroll_id).y;
        check(paused > 0.0f, __LINE__);
        frame(false, {list_box.x + 12.0f, list_box.y + 12.0f}, {0.0f, -1.0f}, true);
        const double list_offset = virtual_list_scroll_offset(list_id);
        check(list_offset > 0.0 && scroll_offset(scroll_id).y == paused, __LINE__);
        frame(true);
        check(virtual_list_scroll_offset(list_id) > list_offset && scroll_offset(scroll_id).y == paused, __LINE__);
        frame(true);
        check(scroll_offset(scroll_id).y > paused, __LINE__);
        set_scroll_offset(scroll_id, {0.0f, 64.0f});
        set_virtual_list_scroll_offset(list_id, 64.0);
        frame(true);
        check(scroll_offset(scroll_id).y == 64.0f && virtual_list_scroll_offset(list_id) == 64.0, __LINE__);
    }

    // Nested tables keep their source widths and visual order across metadata and state growth.
    {
        const uint32_t outer = id("er_table_outer"), inner = id("er_table_inner");
        const TableColumnDesc cols[] = {
            {.width = 80, .max_width = 100},
            {.id = id("er_table_named"), .width = 90, .min_width = 70},
            {.sizing = TableColumnSizing::Stretch, .width = 1},
        };
        TableDesc table = {.id = outer, .columns = cols, .item_count = 1, .row_height_px = 100,
                           .width = Sizing::fixed(480), .height = Sizing::fixed(160), .show_scrollbar = false};
        const uint32_t order[] = {2, 0, 1};
        check(table_set_column_order(outer, order), __LINE__);
        begin_frame(ctx, {.viewport_w = 600, .viewport_h = 240});
        const TableSpan span[] = {{.id = id("er_nested_cell"), .col_span = 2}};
        const TableColumnDesc nested_cols[] = {{.width = 60}, {.width = 75}};
        TableDesc nested = {.id = inner, .columns = nested_cols, .item_count = 1,
                            .width = Sizing::fixed(160), .height = Sizing::fixed(80), .spans = span};
        const bool opened = begin_table(table).opened;
        check(opened, __LINE__);
        if (opened) {
            uint32_t source = UINT32_MAX;
            check(table_next_row() && table_next_visible_column(&source) && source == 2u, __LINE__);
            nested.columns = {nested_cols, 1};
            check(!begin_table(nested).opened, __LINE__);
            table_set_frozen_columns(inner, 1);
            set_table_sort(inner, 1, true);
            nested.columns = nested_cols;
            const bool nested_open = begin_table(nested).opened;
            check(nested_open, __LINE__);
            if (nested_open) {
                check(table_span_cell_count() == 1 && table_begin_span_cell({}).id == span[0].id, __LINE__);
                table_end_span_cell();
                end_table();
            }
            for (uint32_t i = 0; i < 40; ++i) table_set_frozen_columns(id_index(id("er_more_tables"), i), 1);
            for (uint32_t i = 0; i < 1024; ++i) set_collapsible_open(id_index(id("er_more_states"), i), true);
            check(table_next_visible_column(&source) && source == 0u, __LINE__);
            check(table_next_visible_column(&source) && source == 1u, __LINE__);
            check(!table_next_visible_column(&source), __LINE__);
            end_table();
        }
        end_frame(ctx);
        check(std::fabs(table_column_width(outer, 2) - 310.0f) < 1.0f, __LINE__);
        check(table_column_width(inner, 1) == 75.0f, __LINE__);

        set_table_column_width(outer, 0, 150);
        set_table_column_width(outer, 1, 10);
        check(table_set_column_order(outer, {}), __LINE__);
        begin_frame(ctx, {.viewport_w = 600, .viewport_h = 300});
        const bool reordered = begin_table(table).opened;
        check(reordered, __LINE__);
        if (reordered) {
            uint32_t source = UINT32_MAX;
            check(table_next_row() && table_next_visible_column(&source) && source == 0u, __LINE__);
            end_table();
        }
        nested.spans = {};
        const auto sorted = begin_table(nested);
        check(sorted.opened && sorted.sort_column == 1 && sorted.sort_descending && sorted.sort_changed, __LINE__);
        if (sorted.opened) end_table();
        end_frame(ctx);
        check(table_column_width(outer, 0) == 100 && table_column_width(outer, 1) == 70, __LINE__);

        check(table_set_column_order(outer, order), __LINE__);
        table.columns = {cols, 2};
        begin_frame(ctx, {.viewport_w = 600, .viewport_h = 240});
        const bool shrunk = begin_table(table).opened;
        check(shrunk, __LINE__);
        if (shrunk) end_table();
        end_frame(ctx);
        uint32_t reset[2] = {};
        check(table_get_column_order(outer, reset, 2) == 2 && reset[0] == 0 && reset[1] == 1, __LINE__);
        check(!table_set_column_order(outer, order), __LINE__);
        check(table_column_width(outer, 0) == 80 && table_column_width(outer, 1) == 70, __LINE__);
        check(table_column_width(outer, 2) == 0, __LINE__);

        TableColumnDesc wider[12] = {};
        wider[1] = cols[1];
        table.columns = wider;
        table_set_frozen_columns(outer, 1);
        begin_frame(ctx, {.viewport_w = 600, .viewport_h = 240});
        const bool grown = begin_table(table).opened;
        check(grown, __LINE__);
        if (grown) end_table();
        end_frame(ctx);
        check(table_frozen_columns(outer) == 1 && table_column_width(outer, 1) == 70, __LINE__);
        check(table_get_column_order(outer, reset, 2) == 12 && reset[0] == 0 && reset[1] == 1, __LINE__);
    }

    // 1. StateMap persistence across >600 unseen frames + stale hover reset + LRU cap.
    {
        const uint32_t sc_id = id("er_tab_scroll");
        const uint32_t col_id = id("er_tab_collapse");
        const uint32_t tr_id = id("er_tab_tree");
        const uint32_t ti_id = id("er_tab_input");
        const uint32_t hov_id = id("er_tab_hover");
        char input_buf[64] = "Persistent text";

        const auto render_tab = [&](bool visible, Vec2 ptr = {-100.0f, -100.0f}, Vec2 wheel = {}) noexcept {
            begin_frame(ctx, {.viewport_w = 500, .viewport_h = 400, .dt_seconds = 1.0f / 60.0f,
                              .pointer_pos = ptr, .scroll_delta = wheel});
            if (visible) {
                begin_box({.axis = Axis::Col, .width = Sizing::fixed(480), .height = Sizing::fixed(380), .gap = 6});
                begin_box({.id = sc_id, .axis = Axis::Col, .width = Sizing::fixed(240), .height = Sizing::fixed(100), .scroll_y = true});
                for (int i = 0; i < 12; ++i) box({.width = Sizing::grow(), .height = Sizing::fixed(30)});
                end_box();
                if (begin_collapsible({.id = col_id, .title = str_lit("Section"), .default_open = false}).visible) {
                    text(str_lit("Inside"));
                    end_collapsible();
                }
                if (begin_tree_node({.id = tr_id, .label = str_lit("Node"), .default_open = false}).open) {
                    text(str_lit("Leaf"));
                    end_tree_node();
                }
                text_input({.id = ti_id, .buffer = input_buf, .capacity = sizeof(input_buf), .width = Sizing::fixed(200)});
                begin_box({.id = hov_id, .axis = Axis::Col, .width = Sizing::fixed(100), .height = Sizing::fixed(32),
                           .background = Color::rgb_hex(0x334155), .scroll_y = true,
                           .hover_background = Color::rgb_hex(0x64748B)});
                box({.width = Sizing::grow(), .height = Sizing::fixed(100)});
                end_box();
                end_box();
            }
            end_frame(ctx);
        };

        render_tab(true);
        set_scroll_offset(sc_id, {0.0f, 120.0f});
        set_scroll_offset(hov_id, {0.0f, 24.0f});
        set_collapsible_open(col_id, true);
        set_tree_open(tr_id, true);
        set_text_selection(ti_id, 2u, 10u);
        for (int f = 0; f < 40; ++f) render_tab(true);
        const Rect hov_r = element_bounds(hov_id);
        for (int f = 0; f < 3; ++f) render_tab(true, {hov_r.x + 10.0f, hov_r.y + 10.0f});
        check(needs_redraw(ctx), __LINE__);

        // Switch away from tab for 650 unseen frames (> 600 frame transient GC window).
        for (int f = 0; f < 650; ++f) render_tab(false);

        // Return to tab with pointer away: persistent state must survive, stale hover_t must reset to 0.
        render_tab(true);
        check(std::fabs(scroll_offset(sc_id).y - 120.0f) < 0.5f, __LINE__);
        check(std::fabs(scroll_offset(hov_id).y - 24.0f) < 0.5f, __LINE__);
        check(is_collapsible_open(col_id), __LINE__);
        check(is_tree_open(tr_id), __LINE__);
        check(has_text_selection(ti_id), __LINE__);
        check(!needs_redraw(ctx), __LINE__);

        // LRU high-water bound: create >17,000 unseen persistent entries and verify oldest are evicted cleanly.
        const uint32_t oldest_id = id("er_lru_oldest");
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
        box({.id = oldest_id, .width = Sizing::fixed(10), .height = Sizing::fixed(10)});
        end_frame(ctx);
        set_collapsible_open(oldest_id, true);
        for (uint32_t batch = 0u; batch < 18u; ++batch) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
            for (uint32_t k = 0u; k < 1000u; ++k) {
                const uint32_t eid = id_index(id("er_lru_bulk"), batch * 1000u + k);
                set_collapsible_open(eid, true);
            }
            end_frame(ctx);
        }
        // Advance frames so StateMap prune runs its LRU pass.
        for (int f = 0; f < 130; ++f) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
            end_frame(ctx);
        }
        check(!is_collapsible_open(oldest_id), __LINE__);
    }

    // 2. 32-column Table + 150-col / 200-row Grid + col_span > 1 Fit distribution.
    {
        TableColumnDesc cols32[32] = {};
        uint32_t custom_order[32] = {};
        for (uint32_t c = 0u; c < 32u; ++c) {
            cols32[c] = {
                .id = id_index(id("er_tcol"), c),
                .title = str_lit("Col"),
                .sizing = TableColumnSizing::Fixed,
                .width = 60.0f + float(c),
                .min_width = 40.0f,
                .max_width = 300.0f,
            };
            custom_order[c] = 31u - c;
        }
        const uint32_t t32_id = id("er_table_32");
        begin_frame(ctx, {.viewport_w = 800, .viewport_h = 300});
        const TableResult tr = begin_table({
            .id = t32_id,
            .columns = {cols32, 32u},
            .item_count = 4u,
            .width = Sizing::fixed(760.0f),
            .height = Sizing::fixed(240.0f),
            .horizontal_scroll = true,
        });
        (void)tr;
        uint32_t row_idx = 0u;
        uint32_t cells_visited = 0u;
        while (table_next_row(&row_idx)) {
            while (table_next_column()) {
                ++cells_visited;
            }
        }
        end_table();
        end_frame(ctx);
        check(cells_visited == 4u * 32u, __LINE__);
        check(std::fabs(table_column_width(t32_id, 31u) - 91.0f) < 1.0f, __LINE__);
        check(table_set_column_order(t32_id, {custom_order, 32u}), __LINE__);
        uint32_t got_order[32] = {};
        check(table_get_column_order(t32_id, got_order, 32u) == 32u && got_order[0] == 31u && got_order[31] == 0u, __LINE__);
        uint32_t prefix[2] = {};
        check(table_get_column_order(t32_id, prefix, 1u) == 32u && prefix[0] == 31u && prefix[1] == 0u, __LINE__);

        // 150-column Grid + 200-row Grid
        const uint32_t last_col_id = id("er_grid_c149");
        const uint32_t last_row_id = id("er_grid_r199");
        begin_frame(ctx, {.viewport_w = 2000, .viewport_h = 2400});
        begin_box({.axis = Axis::Col, .width = Sizing::fit(), .height = Sizing::fit()});
        begin_box({.width = Sizing::fit(), .height = Sizing::fit(), .grid_columns = 150u});
        for (uint32_t i = 0u; i < 150u; ++i) {
            box({.id = (i == 149u) ? last_col_id : 0u, .width = Sizing::fixed(10.0f), .height = Sizing::fixed(10.0f)});
        }
        end_box();
        begin_box({.width = Sizing::fit(), .height = Sizing::fit(), .grid_columns = 1u});
        for (uint32_t i = 0u; i < 200u; ++i) {
            box({.id = (i == 199u) ? last_row_id : 0u, .width = Sizing::fixed(10.0f), .height = Sizing::fixed(10.0f)});
        }
        end_box();
        end_box();
        end_frame(ctx);
        check(std::fabs(element_bounds(last_col_id).x - 1490.0f) < 1.0f, __LINE__);
        check(std::fabs(element_bounds(last_row_id).y - (10.0f + 1990.0f)) < 1.0f, __LINE__);

        // col_span > 1 Fit column width distribution
        const GridTrack fit2[2] = {GridTrack::auto_fit(), GridTrack::auto_fit()};
        const uint32_t g_a = id("er_gspan_a");
        const uint32_t g_b = id("er_gspan_b");
        const uint32_t g_span = id("er_gspan_2");
        begin_frame(ctx, {.viewport_w = 500, .viewport_h = 300});
        begin_box({.width = Sizing::fit(), .height = Sizing::fit(), .gap = 10.0f, .grid_tracks = {fit2, 2u}});
        box({.id = g_a, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(20.0f)});
        box({.id = g_b, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(20.0f)});
        box({.id = g_span, .width = Sizing::fixed(160.0f), .height = Sizing::fixed(20.0f), .grid_col_span = 2u});
        end_box();
        end_frame(ctx);
        // Columns must widen evenly from 40 -> 75 each (75 + 10 gap + 75 = 160), so g_b.x == 85.
        check(std::fabs(element_bounds(g_b).x - 85.0f) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(g_span).w - 160.0f) < 0.5f, __LINE__);
    }

    // 3. Custom titlebar >128 interactive widgets must never swallow titlebar button clicks.
    {
        set_window_chrome({.enabled = true, .resizable = true, .border_thickness = 6.0f});
        const uint32_t close_btn = id("er_tb_close");
        begin_frame(ctx, {.viewport_w = 800, .viewport_h = 500});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(800), .height = Sizing::fixed(500)});
        // 300 interactive elements mounted inside/intersecting the titlebar drag zone BEFORE close_btn.
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(800), .height = Sizing::fixed(36), .window_drag_passthrough = true});
        window_drag_region({0.0f, 0.0f, 800.0f, 36.0f});
        for (uint32_t i = 0u; i < 300u; ++i) {
            box({.id = id_index(id("er_tb_item"), i), .width = Sizing::fixed(2.0f), .height = Sizing::fixed(20.0f)});
        }
        box({.width = Sizing::grow()});
        box({.id = close_btn, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(36.0f), .background = Color::rgb_hex(0xEF4444)});
        end_box();
        end_box();
        end_frame(ctx);
        const Rect cb = element_bounds(close_btn);
        check(cb.w >= 39.0f, __LINE__);
        check(evaluate_window_hit(ctx, {cb.x + cb.w * 0.5f, cb.y + cb.h * 0.5f}) == WindowHit::Client, __LINE__);
        check(evaluate_window_hit(ctx, {680.0f, 18.0f}) == WindowHit::Caption, __LINE__);
        set_window_chrome({.enabled = false});
    }

    // 4. Dynamic font slots (>64), 12-hop fallback chain, unregister_icon slot reuse & >1024 icons, 1024B IME.
    {
#if defined(_WIN32)
        const uint16_t slot80 = load_font_file(ctx, "C:/Windows/Fonts/segoeui.ttf", 80u);
        check(slot80 == 80u && is_font_loaded(ctx, 80u), __LINE__);
        uint16_t chain_slots[12] = {};
        bool chain_ok = true;
        for (uint32_t i = 0u; i < 12u; ++i) {
            chain_slots[i] = load_font_file(ctx, "C:/Windows/Fonts/segoeui.ttf", static_cast<uint16_t>(90u + i));
            chain_ok &= (chain_slots[i] == static_cast<uint16_t>(90u + i));
        }
        for (uint32_t i = 0u; i + 1u < 12u; ++i) {
            chain_ok &= set_font_fallback(ctx, chain_slots[i], chain_slots[i + 1u]);
        }
        check(chain_ok, __LINE__);
#endif
        const Str tri = str_lit("M0 0 L10 0 L5 10 Z");
        const uint16_t hi_icon = register_svg_icon(ctx, tri, {0, 0, 10, 10}, 1500u);
        check(hi_icon == 1500u && is_icon_loaded(ctx, 1500u), __LINE__);
        unregister_icon(ctx, 1500u);
        check(!is_icon_loaded(ctx, 1500u), __LINE__);

        const uint16_t auto_a = register_svg_icon(ctx, tri, {0, 0, 10, 10});
        check(auto_a != kInvalidIcon && is_icon_loaded(ctx, auto_a), __LINE__);
        unregister_icon(ctx, auto_a);
        check(!is_icon_loaded(ctx, auto_a), __LINE__);
        const uint16_t auto_b = register_svg_icon(ctx, tri, {0, 0, 10, 10});
        check(auto_b == auto_a, __LINE__);
        unregister_icon(ctx, auto_b);

        // 400B (>256B old limit) IME composition survival: verify rendered composition width exceeds 255-'a' cap.
        const uint32_t ime_id = id("er_ime_long");
        char ime_buf[64] = "";
        begin_frame(ctx, {.viewport_w = 4000, .viewport_h = 200});
        text_input({.id = ime_id, .buffer = ime_buf, .capacity = sizeof(ime_buf), .width = Sizing::fixed(3800)});
        end_frame(ctx);
        request_focus(ime_id);
        begin_frame(ctx, {.viewport_w = 4000, .viewport_h = 200});
        text_input({.id = ime_id, .buffer = ime_buf, .capacity = sizeof(ime_buf), .width = Sizing::fixed(3800)});
        end_frame(ctx);
        char long_comp[401];
        std::memset(long_comp, 'M', 400);
        long_comp[400] = '\0';
        const float w_255 = measure_text(Str{long_comp, 255u, false}, kFontSans, 14.0f).x;
        SDL_Event ed = {};
        ed.type = SDL_EVENT_TEXT_EDITING;
        ed.edit.text = long_comp;
        ed.edit.start = 0;
        ed.edit.length = 400;
        process_event(ctx, ed);
        begin_frame(ctx, {.viewport_w = 4000, .viewport_h = 200});
        const TextInputResult ime_res = text_input({.id = ime_id, .buffer = ime_buf, .capacity = sizeof(ime_buf), .width = Sizing::fixed(3800), .font_size_px = 14.0f});
        end_frame(ctx);
        check(ime_res.composing && ime_res.ime_cursor_rect.w > w_255 * 1.25f, __LINE__);
        ed.edit.text = "";
        ed.edit.length = 0;
        process_event(ctx, ed);
    }

    // 5. Fixed, Sticky, absolute_scrolls_with_parent, explicit flex_grow, and SubtreeCache scroll isolation.
    {
        const uint32_t sc = id("er_pos_scroll");
        const uint32_t fixed_id = id("er_pos_fixed");
        const uint32_t sticky_id = id("er_pos_sticky");
        const uint32_t sec_sticky_id = id("er_pos_sec_sticky");
        const uint32_t abs_pin_id = id("er_pos_abs_pin");
        const uint32_t abs_scr_id = id("er_pos_abs_scr");

        const auto run_pos = [&]() noexcept {
            begin_frame(ctx, {.viewport_w = 600, .viewport_h = 400});
            begin_box({.id = sc, .axis = Axis::Col, .width = Sizing::fixed(300), .height = Sizing::fixed(200), .scroll_y = true});
            box({.id = sticky_id, .width = Sizing::grow(), .height = Sizing::fixed(32),
                 .background = Color::rgb_hex(0x1E293B),
                 .position_mode = PositionMode::Sticky, .insets = Insets::trbl(8.0f, 0.0f, 0.0f, 0.0f, InsetFlag_Top)});
            box({.width = Sizing::grow(), .height = Sizing::fixed(100)});
            begin_box({.axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::fixed(150)});
            box({.id = sec_sticky_id, .width = Sizing::grow(), .height = Sizing::fixed(30),
                 .position_mode = PositionMode::Sticky, .insets = Insets::trbl(0.0f, 0.0f, 0.0f, 0.0f, InsetFlag_Top)});
            box({.width = Sizing::grow(), .height = Sizing::fixed(120)});
            end_box();
            box({.width = Sizing::grow(), .height = Sizing::fixed(400)});
            box({.id = fixed_id, .width = Sizing::fixed(80), .height = Sizing::fixed(40),
                 .background = Color::rgb_hex(0x2563EB),
                 .position_mode = PositionMode::Fixed, .insets = Insets::trbl(0.0f, 16.0f, 20.0f, 0.0f, InsetFlag_Right | InsetFlag_Bottom)});
            box({.id = abs_pin_id, .width = Sizing::fixed(40), .height = Sizing::fixed(20),
                 .position_mode = PositionMode::Absolute, .insets = Insets::trbl(10.0f, 0.0f, 0.0f, 10.0f, InsetFlag_Top | InsetFlag_Left)});
            box({.id = abs_scr_id, .width = Sizing::fixed(40), .height = Sizing::fixed(20),
                 .position_mode = PositionMode::Absolute, .insets = Insets::trbl(10.0f, 0.0f, 0.0f, 10.0f, InsetFlag_Top | InsetFlag_Left),
                 .absolute_scrolls_with_parent = true});
            end_box();
            end_frame(ctx);
        };
        run_pos();
        set_scroll_offset(sc, {0.0f, 160.0f});
        run_pos();
        const Rect fr = element_bounds(fixed_id);
        check(std::fabs(fr.x - (600.0f - 80.0f - 16.0f)) < 0.5f && std::fabs(fr.y - (400.0f - 40.0f - 20.0f)) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(sticky_id).y - 8.0f) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(sec_sticky_id).y - 0.0f) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(abs_pin_id).y - 10.0f) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(abs_scr_id).y - (10.0f - 160.0f)) < 0.5f, __LINE__);

        // Scroll further past the section bottom (section y = 132..282; at scroll=270, section bottom is 12 -> sticky pushes up to -18).
        set_scroll_offset(sc, {0.0f, 270.0f});
        run_pos();
        check(std::fabs(element_bounds(sec_sticky_id).y - (282.0f - 270.0f - 30.0f)) < 0.5f, __LINE__);

        // Explicit flex_grow proportional distribution vs legacy Sizing::grow() water-filling.
        const uint32_t fg_a = id("er_fg_a"), fg_b = id("er_fg_b");
        const uint32_t wf_a = id("er_wf_a"), wf_b = id("er_wf_b");
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(320), .height = Sizing::fixed(100)});
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(320), .height = Sizing::fixed(40)});
        box({.id = fg_a, .width = Sizing::fit(100.0f), .height = Sizing::fixed(20), .flex_grow = 1.0f});
        box({.id = fg_b, .width = Sizing::fit(20.0f), .height = Sizing::fixed(20), .flex_grow = 1.0f});
        end_box();
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(320), .height = Sizing::fixed(40)});
        box({.id = wf_a, .width = Sizing::grow(100.0f), .height = Sizing::fixed(20)});
        box({.id = wf_b, .width = Sizing::grow(20.0f), .height = Sizing::fixed(20)});
        end_box();
        end_box();
        end_frame(ctx);
        check(std::fabs(element_bounds(fg_a).w - 200.0f) < 0.5f && std::fabs(element_bounds(fg_b).w - 120.0f) < 0.5f, __LINE__);
        check(std::fabs(element_bounds(wf_a).w - 160.0f) < 0.5f && std::fabs(element_bounds(wf_b).w - 160.0f) < 0.5f, __LINE__);

        // SubtreeCache must NOT invalidate when wheel scrolling an unrelated area of the window.
        const uint32_t sub_id = id("er_cached_pane");
        const auto run_sub = [&](Vec2 ptr, Vec2 wheel) noexcept {
            begin_frame(ctx, {.viewport_w = 500, .viewport_h = 300, .pointer_pos = ptr, .scroll_delta = wheel});
            begin_box({.axis = Axis::Row, .width = Sizing::fixed(500), .height = Sizing::fixed(200)});
            if (begin_cached_subtree(sub_id, 0x12345678ULL)) {
                begin_box({.width = Sizing::fixed(160), .height = Sizing::fixed(120), .background = Color::rgb_hex(0x1E293B)});
                button({.id = id("er_cached_btn"), .label = str_lit("Cached")});
                end_box();
                end_cached_subtree();
            }
            box({.width = Sizing::grow(), .height = Sizing::fixed(200)});
            end_box();
            end_frame(ctx);
        };
        run_sub({350.0f, 80.0f}, {});
        run_sub({350.0f, 80.0f}, {0.0f, -3.0f});
        check(frame_stats(ctx).cached_subtree_hits >= 1u, __LINE__);
    }

    // 6. Full 2x3 inverse affine hitbox (non-uniform scale {2.0, 0.5} + 45deg rotation).
    {
        const uint32_t aff_id = id("er_affine_box");
        constexpr float kAngle = 0.78539816339f; // 45 deg
        const float cs = std::cos(kAngle);
        const float sn = std::sin(kAngle);
        const auto run_aff = [&](Vec2 ptr) noexcept {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 400, .pointer_pos = ptr});
            begin_box({.width = Sizing::fixed(400), .height = Sizing::fixed(400)});
            push_layer({.scale = {2.0f, 0.5f}, .pivot_px = {150.0f, 150.0f}, .rotation_rad = kAngle});
            box({.id = aff_id, .width = Sizing::fixed(100), .height = Sizing::fixed(100),
                 .background = Color::rgb_hex(0x38BDF8),
                 .position_mode = PositionMode::Absolute, .insets = Insets::trbl(100.0f, 0.0f, 0.0f, 100.0f, InsetFlag_Top | InsetFlag_Left)});
            pop_layer();
            end_box();
            end_frame(ctx);
        };
        // Prime hitboxes
        run_aff({0.0f, 0.0f});
        // Point along elongated 2x major axis: local (35, 0) -> screen (150 + 70*cos45, 150 + 70*sin45) = inside!
        run_aff({150.0f + 70.0f * cs, 150.0f + 70.0f * sn});
        check(hovered(aff_id), __LINE__);
        // Point along squished 0.5x minor axis: half-height is 25px, so 35px perpendicular is OUTSIDE!
        run_aff({150.0f - 35.0f * sn, 150.0f + 35.0f * cs});
        check(!hovered(aff_id), __LINE__);
        // screen_to_element_local must apply the full 2x3 inverse affine transform under rotation + non-uniform scale.
        Vec2 local_pt = {};
        check(screen_to_element_local(aff_id, {150.0f, 150.0f}, &local_pt) &&
              std::fabs(local_pt.x - 50.0f) < 0.05f && std::fabs(local_pt.y - 50.0f) < 0.05f, __LINE__);
        const Vec2 rotated_screen = {150.0f + 70.0f * cs - 5.0f * sn, 150.0f + 70.0f * sn + 5.0f * cs};
        check(screen_to_element_local(aff_id, rotated_screen, &local_pt) &&
              std::fabs(local_pt.x - 85.0f) < 0.05f && std::fabs(local_pt.y - 60.0f) < 0.05f, __LINE__);
    }

    // 7. Cross-block text selection group + BiDi visual left/right caret in text_input & code_editor.
    {
        const uint32_t grp = id("er_sel_group");
        const uint32_t p1 = id("er_sel_p1");
        const uint32_t p2 = id("er_sel_p2");
        const uint32_t p3 = id("er_sel_p3");
        const auto run_grp = [&](Vec2 ptr, bool down, uint32_t key = 0u, uint16_t mods = 0u) noexcept {
            begin_frame(ctx, {.viewport_w = 500, .viewport_h = 300, .pointer_pos = ptr, .pointer_down = down,
                              .key_mods = mods, .key_pressed_code = key});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(240), .gap = 8.0f});
            begin_selection_group(grp);
            text(str_lit("Alpha one"), {.font_size_px = 16.0f, .id = p1, .selectable = true});
            text(str_lit("Beta two"), {.font_size_px = 16.0f, .id = p2, .selectable = true});
            text(str_lit("Gamma three"), {.font_size_px = 16.0f, .id = p3, .selectable = true});
            end_selection_group();
            end_box();
            end_frame(ctx);
        };
        run_grp({0.0f, 0.0f}, false);
        const Rect r1 = element_bounds(p1);
        const Rect r3 = element_bounds(p3);
        // Drag from start of Para 1 to end of Para 3.
        run_grp({r1.x + 1.0f, r1.y + r1.h * 0.5f}, true);
        run_grp({r3.x + r3.w - 1.0f, r3.y + r3.h * 0.5f}, true);
        run_grp({r3.x + r3.w - 1.0f, r3.y + r3.h * 0.5f}, false);
        (void)set_clipboard_text("");
        run_grp({r3.x + r3.w - 1.0f, r3.y + r3.h * 0.5f}, false, SDLK_C, Mod_Primary);
        const Str copied = get_clipboard_text(frame_arena(ctx));
        check(copied.chars && copied.length > 0u &&
              std::strstr(copied.chars, "Alpha one\nBeta two\nGamma three") != nullptr, __LINE__);

        // BiDi visual left/right in text_input (Arabic "مرحبا" = 10B, 5 letters)
        char ar_buf[64] = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
        const uint32_t ar_ti = id("er_ar_ti");
        const auto ar_step = [&](uint32_t key = 0u) noexcept -> TextInputResult {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .key_pressed_code = key});
            const TextInputResult r = text_input({.id = ar_ti, .buffer = ar_buf, .capacity = sizeof(ar_buf), .width = Sizing::fixed(240)});
            end_frame(ctx);
            return r;
        };
        ar_step();
        request_focus(ar_ti);
        set_text_selection(ar_ti, 0u, 0u);
        ar_step();
        check(ar_step(SDLK_LEFT).cursor_byte == 2u, __LINE__);
        check(ar_step(SDLK_LEFT).cursor_byte == 4u, __LINE__);
        check(ar_step(SDLK_RIGHT).cursor_byte == 2u, __LINE__);
        check(ar_step(SDLK_RIGHT).cursor_byte == 0u, __LINE__);

        // BiDi visual left/right in code_editor (Hebrew "שלום" = 8B, 4 letters)
        TextBuffer tb = {};
        check(init_text_buffer(&tb, str_lit("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D")), __LINE__);
        const uint32_t he_ed = id("er_he_ed");
        const auto ed_step = [&](uint32_t key = 0u) noexcept -> CodeEditorResult {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .key_pressed_code = key});
            const CodeEditorResult r = code_editor({.id = he_ed, .buffer = &tb, .width = Sizing::fixed(300), .height = Sizing::fixed(120)});
            end_frame(ctx);
            return r;
        };
        ed_step();
        request_focus(he_ed);
        code_editor_set_cursor(he_ed, 0u, 0u);
        ed_step();
        check(ed_step(SDLK_LEFT).cursor_byte == 2u, __LINE__);
        check(ed_step(SDLK_LEFT).cursor_byte == 4u, __LINE__);
        check(ed_step(SDLK_RIGHT).cursor_byte == 2u, __LINE__);
        check(ed_step(SDLK_BACKSPACE).cursor_byte == 0u && text_buffer_byte_length(&tb) == 6u, __LINE__);
        free_text_buffer(&tb);
    }

    // 8. PositionMode::Fixed and Absolute overlays occlude OS drag/drop targets and custom titlebar drag rects.
    {
        const uint32_t bar_id = id("v33_chrome_bar");
        const uint32_t drop_id = id("v33_drop_zone");
        const uint32_t ov_id = id("v33_overlay");
        set_window_chrome({.enabled = true, .resizable = true, .border_thickness = 4.0f});
        const auto render_occ = [&](int overlay_kind) noexcept {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(260)});
            begin_box({.id = bar_id, .width = Sizing::fixed(400), .height = Sizing::fixed(40),
                       .background = Color::rgb_hex(0x1E293B), .window_drag_passthrough = true});
            window_drag_region({0.0f, 0.0f, 400.0f, 40.0f});
            end_box();
            box({.id = drop_id, .width = Sizing::fixed(400), .height = Sizing::fixed(220), .background = Color::rgb_hex(0x0F172A)});
            if (overlay_kind != 0) {
                box({
                    .id = ov_id,
                    .width = Sizing::fixed(120),
                    .height = Sizing::fixed(140),
                    .background = Color::rgb_hex(0x334155),
                    .z_index = 10,
                    .position_mode = (overlay_kind == 1) ? PositionMode::Fixed : PositionMode::Absolute,
                    .insets = Insets::trbl(0.0f, 0.0f, 0.0f, 60.0f, InsetFlag_Top | InsetFlag_Left),
                });
            }
            end_box();
            end_frame(ctx);
        };

        // Baseline: unoccluded titlebar is Caption and drop zone receives hover & file drop.
        render_occ(0);
        check(evaluate_window_hit(ctx, {100.0f, 18.0f}) == WindowHit::Caption, __LINE__);
        inject_os_drop_begin(ctx, {100.0f, 100.0f});
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
        check(os_drag_hovering(drop_id), __LINE__);
        end_frame(ctx);
        render_occ(0);
        inject_os_drop_begin(ctx, {100.0f, 100.0f});
        inject_drop_file(ctx, str_lit("C:/v33_drop.txt"));
        inject_os_drop_complete(ctx, {100.0f, 100.0f});
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
        check(dropped_files_on(drop_id).size() == 1u, __LINE__);
        end_frame(ctx);

        // Both PositionMode::Fixed (1) and PositionMode::Absolute (2) overlays must block titlebar drag & OS drop under them.
        for (int kind : {1, 2}) {
            render_occ(kind);
            check(evaluate_window_hit(ctx, {100.0f, 18.0f}) == WindowHit::Client, __LINE__);
            check(evaluate_window_hit(ctx, {260.0f, 18.0f}) == WindowHit::Caption, __LINE__);
            inject_os_drop_begin(ctx, {100.0f, 100.0f});
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
            check(!os_drag_hovering(drop_id), __LINE__);
            end_frame(ctx);
            render_occ(kind);
            inject_os_drop_begin(ctx, {260.0f, 100.0f});
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
            check(os_drag_hovering(drop_id), __LINE__);
            end_frame(ctx);
            render_occ(kind);
            inject_os_drop_begin(ctx, {100.0f, 100.0f});
            inject_drop_file(ctx, str_lit("C:/v33_blocked.txt"));
            inject_os_drop_complete(ctx, {100.0f, 100.0f});
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
            check(dropped_files_on(drop_id).empty(), __LINE__);
            end_frame(ctx);
        }
        set_window_chrome({.enabled = false});
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

inline bool verify_elastic_restraint_gpu() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    set_current_context(ctx);
    bool ok = true;
    const auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            std::fprintf(stderr, "elastic_restraint_gpu check failed at line %d\n", line);
            ok = false;
        }
    };

    // 1. EvenOdd punched donut + uniform semi-transparent stroke join + dashed stroke gaps.
    {
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 220, .dpi_scale = 1.0f});
        begin_box({.width = Sizing::fixed(320), .height = Sizing::fixed(220)});
        // EvenOdd donut: both outer and inner contours wound CW -> EvenOdd must punch center hole!
        draw_filled_path({
            .svg_path_d = str_lit("M10 10 H110 V110 H10 Z M35 35 H85 V85 H35 Z"),
            .fill = Color::rgba8(220, 30, 30, 255),
            .fill_rule = FillRule::EvenOdd,
        });
        // Semi-transparent L-stroke with Miter join: corner must have uniform alpha (no double-blend dark spot!).
        draw_filled_path({
            .svg_path_d = str_lit("M150 20 V90 H240"),
            .stroke_color = Color::rgba8(0, 180, 0, 128),
            .stroke_width = 16.0f,
            .stroke_cap = StrokeCap::Butt,
            .stroke_join = StrokeJoin::Miter,
        });
        // Dashed horizontal stroke: 20px on / 20px off.
        draw_filled_path({
            .svg_path_d = str_lit("M20 155 H260"),
            .stroke_color = Color::rgba8(20, 60, 230, 255),
            .stroke_width = 10.0f,
            .stroke_cap = StrokeCap::Butt,
            .stroke_join = StrokeJoin::Bevel,
            .dash_on_px = 20.0f,
            .dash_off_px = 20.0f,
        });
        end_box();
        end_frame(ctx);
        if (const char* dump = std::getenv("ETCH_ELASTIC_DUMP_PNG"); dump && dump[0]) {
            (void)render_headless_png(ctx, 320, 220, dump, Color::white());
        }
        struct PathCheck {
            bool ring_red = false;
            bool hole_white = false;
            bool join_uniform = false;
            bool dash_on1 = false;
            bool dash_off = false;
            bool dash_on2 = false;
        } pc = {};
        const bool rb_ok = render_headless_pixels(ctx, {
            .frame_width = 320,
            .frame_height = 220,
            .clear_color = Color::white(),
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                if (!rgba || w < 320u || h < 220u) return false;
                auto* out = static_cast<PathCheck*>(ud);
                const auto at = [&](uint32_t x, uint32_t y) noexcept -> const uint8_t* {
                    return rgba + size_t(y) * pitch + size_t(x) * 4u;
                };
                const uint8_t* ring = at(20u, 60u);
                const uint8_t* hole = at(60u, 60u);
                const uint8_t* corner = at(150u, 90u);
                const uint8_t* leg = at(150u, 50u);
                const uint8_t* d1 = at(30u, 155u);
                const uint8_t* dgap = at(50u, 155u);
                const uint8_t* d2 = at(70u, 155u);
                out->ring_red = (ring[0] > 200u && ring[1] < 60u && ring[2] < 60u);
                out->hole_white = (hole[0] > 240u && hole[1] > 240u && hole[2] > 240u);
                out->join_uniform = (corner[1] > corner[0] + 20u &&
                                     std::abs(int(corner[0]) - int(leg[0])) <= 4 &&
                                     std::abs(int(corner[1]) - int(leg[1])) <= 4);
                out->dash_on1 = (d1[2] > 200u && d1[0] < 60u);
                out->dash_off = (dgap[0] > 240u && dgap[1] > 240u && dgap[2] > 240u);
                out->dash_on2 = (d2[2] > 200u && d2[0] < 60u);
                return true;
            },
            .user_data = &pc,
        });
        check(rb_ok, __LINE__);
        check(pc.ring_red, __LINE__);
        check(pc.hole_white, __LINE__);
        check(pc.join_uniform, __LINE__);
        check(pc.dash_on1 && pc.dash_off && pc.dash_on2, __LINE__);
    }

    // A fully covered underpaint must not leak through a rounded cutout.
    // Compare against a single paint on the same target, including near-black
    // pixels where a single incorrect alpha sample is visible as a bright fleck.
    struct EdgeCase { float radius; bool continuous, faded; };
    for (EdgeCase sample : {EdgeCase{15.f,false,false}, EdgeCase{3.f,true,false}, EdgeCase{15.f,false,true}}) {
        begin_frame(ctx, {.viewport_w = 192, .viewport_h = 64, .dpi_scale = 1.f});
        if (sample.faded) push_layer({.opacity = .5f});
        begin_box({.width = Sizing::fixed(192), .height = Sizing::fixed(64)});
        for (int i = 0; i < 3; ++i) {
            begin_box({.width = Sizing::fixed(64), .height = Sizing::fixed(64),
                       .radius = Corners::all(sample.radius), .clip_children = true, .continuous_corners = sample.continuous});
            if (i > 0) draw_rect({.rect = {-5,-5,74,74}, .fill = Color::rgba8(255,0,0)});
            draw_rect({.rect = {0,0,64,64}, .fill = i == 2 ? Color::white() : Color::rgb_hex(0x243653)});
            end_box();
        }
        end_box();
        if (sample.faded) pop_layer();
        end_frame(ctx);
        const bool ok_edges = render_headless_pixels(ctx, {
            .frame_width = 192, .frame_height = 64, .clear_color = Color::black(),
            .receive = [](const uint8_t* rgba, uint32_t, uint32_t, uint32_t pitch, void* data) noexcept -> bool {
                const auto& ref = *static_cast<EdgeCase*>(data);
                const bool half = ref.faded;
                unsigned mixed = 0;
                for (unsigned y = 0; y < 64; ++y) for (unsigned x = 0; x < 64; ++x) {
                    const auto* p = rgba + y * pitch + x * 4;
                    for (unsigned c = 0; c < 3; ++c)
                        if (std::abs(int(p[c]) - int(p[64 * 4 + c])) > 2) return false;
                    const auto* q = p + 128 * 4;
                    if (q[0] != q[1] || q[1] != q[2]) return false;
                    if (q[0] > 0 && q[0] < (half ? 186 : 255)) ++mixed;
                    if (!half && float(x) < ref.radius && float(y) < ref.radius) {
                        unsigned inside = 0;
                        for (int a = 0; a < 32; ++a) for (int b = 0; b < 32; ++b) {
                            const float dx = (float(x) + (float(a) + .5f) / 32.f) / ref.radius - 1.f;
                            const float dy = (float(y) + (float(b) + .5f) / 32.f) / ref.radius - 1.f;
                            const float x2 = dx * dx, y2 = dy * dy;
                            inside += (ref.continuous ? x2*x2 + y2*y2 : x2 + y2) < 1.f;
                        }
                        const float linear = std::pow((q[0]/255.f + .055f)/1.055f, 2.4f);
                        if (std::fabs(linear - float(inside) / 1024.f) > .015f) return false;
                    }
                    if (x == 32 && y == 32 && (std::abs(int(q[0]) - (half ? 188 : 255)) > 1 || p[2] < 55)) return false;
                }
                return mixed >= 4;
            },
            .user_data = &sample,
        });
        check(ok_edges && frame_stats(ctx).blur_pass_count == 0, __LINE__);
    }
    // 2. >8 FilterBlurGroup layers (10 blurred cards) with pixel readback verifying zero slice collision.
    {
        begin_frame(ctx, {.viewport_w = 360, .viewport_h = 100, .dpi_scale = 1.0f});
        begin_box({.width = Sizing::fixed(360), .height = Sizing::fixed(100), .background = Color::rgb_hex(0x0F172A)});
        for (int i = 0; i < 10; ++i) {
            Color bg = Color::rgba8(110, 110, 120, 255);
            float x = 56.0f + float((i - 1) * 26);
            float w = 22.0f;
            if (i == 0) { bg = Color::rgba8(240, 20, 20, 255); x = 10.0f; w = 40.0f; }
            else if (i == 8) { bg = Color::rgba8(20, 235, 20, 255); x = 248.0f; w = 40.0f; }
            else if (i == 9) { bg = Color::rgba8(20, 60, 240, 255); x = 300.0f; w = 40.0f; }
            push_layer({.blur_px = 4.0f});
            box({.width = Sizing::fixed(w), .height = Sizing::fixed(44),
                 .background = bg,
                 .position_mode = PositionMode::Absolute,
                 .insets = Insets::trbl(24.0f, 0.0f, 0.0f, x, InsetFlag_Top | InsetFlag_Left)});
            pop_layer();
        }
        end_box();
        end_frame(ctx);
        struct BlurCheck { bool c0_red = false, c8_green = false, c9_blue = false; } bc = {};
        const bool rb_ok = render_headless_pixels(ctx, {
            .frame_width = 360,
            .frame_height = 100,
            .clear_color = Color::rgb_hex(0x0F172A),
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                if (!rgba || w < 360u || h < 100u) return false;
                auto* out = static_cast<BlurCheck*>(ud);
                const auto at = [&](uint32_t x, uint32_t y) noexcept -> const uint8_t* {
                    return rgba + size_t(y) * pitch + size_t(x) * 4u;
                };
                const uint8_t* p0 = at(30u, 46u);
                const uint8_t* p8 = at(268u, 46u);
                const uint8_t* p9 = at(320u, 46u);
                out->c0_red = (p0[0] > 180u && p0[1] < 80u && p0[2] < 80u);
                out->c8_green = (p8[1] > 180u && p8[0] < 80u && p8[2] < 80u);
                out->c9_blue = (p9[2] > 180u && p9[0] < 80u);
                return true;
            },
            .user_data = &bc,
        });
        check(rb_ok && bc.c0_red && bc.c8_green && bc.c9_blue, __LINE__);
    }

    // 3. 2,000-char CJK atlas stability (zero mid-frame Slug degradation) + HiDPI 2.0x 14px R8 + scale-locked Slug.
    {
        static char cjk2000[2000 * 3 + 1] = {};
        uint32_t pos = 0u;
        for (uint32_t i = 0u; i < 2000u; ++i) {
            const uint32_t cp = 0x4E00u + i;
            cjk2000[pos++] = static_cast<char>(0xE0u | ((cp >> 12) & 0x0Fu));
            cjk2000[pos++] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
            cjk2000[pos++] = static_cast<char>(0x80u | (cp & 0x3Fu));
        }
        cjk2000[pos] = '\0';
        uint32_t cjk_slug_count = 999u;
        for (int f = 0; f < 3; ++f) {
            begin_frame(ctx, {.viewport_w = 1200, .viewport_h = 900, .dpi_scale = 1.0f});
            begin_box({.width = Sizing::fixed(1160), .height = Sizing::fixed(860), .background = Color::white()});
            text(Str{cjk2000, pos, false}, {.color = Color::black(), .font_size_px = 14.0f, .wrap = true});
            end_box();
            end_frame(ctx);
            cjk_slug_count = frame_stats(ctx).slug_glyph_count;
        }
        bool got_cjk_pixels = false;
        const bool cjk_ok = render_headless_pixels(ctx, {
            .frame_width = 1200,
            .frame_height = 900,
            .clear_color = Color::white(),
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                if (!rgba || w < 1200u || h < 900u) return false;
                uint32_t dark = 0u;
                for (uint32_t y = 0u; y < 300u; y += 2u) {
                    const uint8_t* row = rgba + size_t(y) * pitch;
                    for (uint32_t x = 0u; x < 1100u; x += 2u) {
                        if (row[x * 4u] < 200u) ++dark;
                    }
                }
                *static_cast<bool*>(ud) = (dark > 500u);
                return true;
            },
            .user_data = &got_cjk_pixels,
        });
        check(cjk_ok && got_cjk_pixels, __LINE__);
        check(cjk_slug_count == 0u, __LINE__);
        check(frame_stats(ctx).draw_call_count > 0u && frame_stats(ctx).draw_call_count <= 8u, __LINE__);

        // HiDPI 2.0x 14px (28 phys px) stays on hinted R8 when unscaled, and switches to Slug when scaled (0.95x).
        const Str cjk120 = Str{cjk2000, 120u * 3u, false};
        begin_frame(ctx, {.viewport_w = 800, .viewport_h = 300, .dpi_scale = 2.0f});
        begin_box({.width = Sizing::fixed(400), .height = Sizing::fixed(150), .background = Color::white()});
        text(cjk120, {.color = Color::black(), .font_size_px = 14.0f, .wrap = true});
        end_box();
        end_frame(ctx);
        check(frame_stats(ctx).slug_glyph_count == 0u, __LINE__);

        begin_frame(ctx, {.viewport_w = 800, .viewport_h = 300, .dpi_scale = 2.0f});
        begin_box({.width = Sizing::fixed(400), .height = Sizing::fixed(150), .background = Color::white()});
        push_layer({.scale = {0.95f, 0.95f}, .animating = true});
        text(str_lit("Scaled Popup 14px"), {.color = Color::black(), .font_size_px = 14.0f});
        pop_layer();
        end_box();
        end_frame(ctx);
        check(frame_stats(ctx).slug_glyph_count > 0u, __LINE__);
    }

    // 4. Tier 2A: Single-contour 5-point star EvenOdd + intersecting circles EvenOdd GPU pixel readback.
    {
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .dpi_scale = 1.0f});
        begin_box({.width = Sizing::fixed(400), .height = Sizing::fixed(200)});
        // Single-contour self-intersecting 5-point pentagram: center pentagon is even-parity (MUST be white/unfilled),
        // all 5 outer tips are odd-parity (MUST be red/filled)!
        draw_filled_path({
            .svg_path_d = str_lit("M100 20 L147 165 L24 75 L176 75 L53 165 Z"),
            .fill = Color::rgba8(220, 30, 30, 255),
            .fill_rule = FillRule::EvenOdd,
        });
        // Two overlapping circles with EvenOdd: overlap lens MUST be white/unfilled, both outer crescents blue/filled!
        draw_filled_path({
            .svg_path_d = str_lit("M230 100 A45 45 0 1 0 320 100 A45 45 0 1 0 230 100 Z "
                                  "M270 100 A45 45 0 1 0 360 100 A45 45 0 1 0 270 100 Z"),
            .fill = Color::rgba8(25, 90, 230, 255),
            .fill_rule = FillRule::EvenOdd,
        });
        end_box();
        end_frame(ctx);
        struct StarCheck {
            bool center_white = false;
            bool tips_red = false;
            bool lens_white = false;
            bool crescents_blue = false;
        } sc = {};
        const bool star_ok = render_headless_pixels(ctx, {
            .frame_width = 400,
            .frame_height = 200,
            .clear_color = Color::white(),
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                if (!rgba || w < 400u || h < 200u) return false;
                auto* out = static_cast<StarCheck*>(ud);
                const auto at = [&](uint32_t x, uint32_t y) noexcept -> const uint8_t* {
                    return rgba + size_t(y) * pitch + size_t(x) * 4u;
                };
                const auto is_white = [](const uint8_t* p) noexcept {
                    return p[0] > 240u && p[1] > 240u && p[2] > 240u;
                };
                const auto is_red = [](const uint8_t* p) noexcept {
                    return p[0] > 190u && p[1] < 70u && p[2] < 70u;
                };
                const auto is_blue = [](const uint8_t* p) noexcept {
                    return p[2] > 190u && p[0] < 70u;
                };
                out->center_white = is_white(at(100u, 100u));
                out->tips_red = is_red(at(100u, 42u)) && is_red(at(154u, 82u)) &&
                                is_red(at(46u, 82u)) && is_red(at(136u, 148u)) && is_red(at(64u, 148u));
                out->lens_white = is_white(at(295u, 100u));
                out->crescents_blue = is_blue(at(245u, 100u)) && is_blue(at(345u, 100u));
                return true;
            },
            .user_data = &sc,
        });
        check(star_ok && sc.center_white && sc.tips_red && sc.lens_white && sc.crescents_blue, __LINE__);

        // Shallow 2-curve quadratic lens whose control deviation (8px) is below overall tol (span 20000 -> tol=10px):
        // must NOT flatten into a zero-area two-segment chord, both standalone AND intersecting a vertical bar!
        begin_frame(ctx, {.viewport_w = 340, .viewport_h = 160, .dpi_scale = 1.0f});
        begin_box({.width = Sizing::fixed(340), .height = Sizing::fixed(160)});
        // Top: standalone shallow 2-curve lens (y=36..44, midpoint y=40) + distant contour to set tol=10px.
        draw_filled_path({
            .svg_path_d = str_lit("M20 40 Q170 32 320 40 Q170 48 20 40 Z M20000 40 H20020 V50 H20000 Z"),
            .fill = Color::rgba8(220, 30, 30, 255),
            .fill_rule = FillRule::EvenOdd,
        });
        // Bottom: shallow 2-curve lens (y=116..124) intersecting vertical bar (x=150..190, y=95..145) + distant contour.
        draw_filled_path({
            .svg_path_d = str_lit("M20 120 Q170 112 320 120 Q170 128 20 120 Z "
                                  "M150 95 H190 V145 H150 Z M20000 120 H20020 V130 H20000 Z"),
            .fill = Color::rgba8(25, 90, 230, 255),
            .fill_rule = FillRule::EvenOdd,
        });
        end_box();
        end_frame(ctx);
        struct LensCheck {
            bool top_center_red = false;
            bool bot_wing_blue = false;
            bool bot_overlap_white = false;
            bool bot_bar_blue = false;
        } lc = {};
        const bool lens_ok = render_headless_pixels(ctx, {
            .frame_width = 340,
            .frame_height = 160,
            .clear_color = Color::white(),
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) noexcept -> bool {
                if (!rgba || w < 340u || h < 160u) return false;
                auto* out = static_cast<LensCheck*>(ud);
                const auto at = [&](uint32_t x, uint32_t y) noexcept -> const uint8_t* {
                    return rgba + size_t(y) * pitch + size_t(x) * 4u;
                };
                const auto is_white = [](const uint8_t* p) noexcept {
                    return p[0] > 240u && p[1] > 240u && p[2] > 240u;
                };
                const auto is_red = [](const uint8_t* p) noexcept {
                    return p[0] > 190u && p[1] < 70u && p[2] < 70u;
                };
                const auto is_blue = [](const uint8_t* p) noexcept {
                    return p[2] > 190u && p[0] < 70u;
                };
                out->top_center_red = is_red(at(170u, 40u));
                out->bot_wing_blue = is_blue(at(100u, 120u)) && is_blue(at(240u, 120u));
                out->bot_overlap_white = is_white(at(170u, 120u));
                out->bot_bar_blue = is_blue(at(170u, 102u)) && is_blue(at(170u, 138u));
                return true;
            },
            .user_data = &lc,
        });
        check(lens_ok && lc.top_center_red && lc.bot_wing_blue && lc.bot_overlap_white && lc.bot_bar_blue, __LINE__);
    }

    // 5. Tier 2A: Concurrent SVG rasterization + font registration thread-safety stress test.
    {
        struct SvgWorkerArg {
            const char* svg;
            size_t svg_len;
            int ok_count;
        };
        static const char kStressSvg[] =
            "<svg xmlns='http://www.w3.org/2000/svg' width='64' height='64' viewBox='0 0 64 64'>"
            "<rect x='4' y='4' width='56' height='56' rx='8' fill='#3B82F6'/>"
            "<text x='32' y='38' font-size='16' text-anchor='middle' fill='#FFFFFF'>OK</text>"
            "</svg>";
        SvgWorkerArg args[4] = {};
        SDL_Thread* threads[4] = {};
        for (int ti = 0; ti < 4; ++ti) {
            args[ti] = {kStressSvg, sizeof(kStressSvg) - 1u, 0};
            threads[ti] = SDL_CreateThread([](void* ud) noexcept -> int {
                auto* a = static_cast<SvgWorkerArg*>(ud);
                for (int iter = 0; iter < 50; ++iter) {
                    DecodedImage img = {};
                    if (rasterize_svg_memory(a->svg, a->svg_len, {.width_px = 64u, .height_px = 64u}, &img)) {
                        if (img.rgba && img.width == 64u && img.height == 64u) ++a->ok_count;
                        free_decoded_image(&img);
                    }
                }
                return 0;
            }, "svg_stress", &args[ti]);
        }
        // Concurrently exercise register_svg_font_file / register_svg_font_memory on main thread.
        for (int iter = 0; iter < 40; ++iter) {
#if defined(_WIN32)
            (void)register_svg_font_file("sans-serif", false, false, "C:\\Windows\\Fonts\\segoeui.ttf");
#else
            (void)register_svg_font_file("sans-serif", false, false, "/nonexistent_svg_font_probe.ttf");
#endif
        }
        int total_ok = 0;
        for (int ti = 0; ti < 4; ++ti) {
            if (threads[ti]) SDL_WaitThread(threads[ti], nullptr);
            total_ok += args[ti].ok_count;
        }
        check(total_ok == 200, __LINE__);
    }

    // 6. Wave 4A P2 elastic-restraint cap lifts:
    //    (a) >16 MIME clipboard entries & >16 MIME drag entries
    //    (b) >32 nested push_command_scope/pop_command_scope balanced overflow tracking
    //    (c) >1023-byte PendingA11yAction SetValue text without truncation
    //    (d) >64/>256 tray menu items & >32/>512 native menu bar items
    {
        // (a) 24 MIME entries in clipboard AND MIME drag payload (previously capped at 16).
        char mime_names[24][32] = {};
        uint8_t mime_payloads[24][4] = {};
        MimeDragEntry mime_entries[24] = {};
        for (uint32_t i = 0u; i < 24u; ++i) {
            const int n = std::snprintf(mime_names[i], sizeof(mime_names[i]), "application/x-etch-m%02u", i);
            mime_payloads[i][0] = static_cast<uint8_t>('A' + (i % 26u));
            mime_payloads[i][1] = static_cast<uint8_t>('0' + (i / 10u));
            mime_payloads[i][2] = static_cast<uint8_t>('0' + (i % 10u));
            mime_payloads[i][3] = '!';
            mime_entries[i] = {
                .mime_type = Str{mime_names[i], static_cast<uint32_t>(n), false},
                .bytes = mime_payloads[i],
                .size = 4u,
            };
        }
        check(set_clipboard_mime(mime_entries), __LINE__);
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 160, .dt_seconds = 1.f/60.f,
                          .pointer_pos = {10.0f, 10.0f}, .pointer_down = true});
        const ClipboardMimeData got0 = get_clipboard_mime(str_lit("application/x-etch-m00"));
        const ClipboardMimeData got23 = get_clipboard_mime(str_lit("application/x-etch-m23"));
        check(got0.size_bytes == 4u && got0.bytes && std::memcmp(got0.bytes, mime_payloads[0], 4u) == 0 &&
              got23.size_bytes == 4u && got23.bytes && std::memcmp(got23.bytes, mime_payloads[23], 4u) == 0, __LINE__);
        check(begin_mime_drag_payload(id("w4a_mime_drag_src"), str_lit("24 Mimes"), mime_entries), __LINE__);
        MimeDragEntry peek23 = {};
        check(mime_drag_format_count() == 24u &&
              peek_mime_drag_entry(str_lit("application/x-etch-m23"), &peek23) &&
              peek23.size == 4u && peek23.bytes && std::memcmp(peek23.bytes, mime_payloads[23], 4u) == 0, __LINE__);
        end_frame(ctx);
        (void)set_clipboard_mime({});

        // (b) >32 nested push_command_scope/pop_command_scope preserves outer scope balance.
        const uint32_t outer_sc = id("w4a_cmd_scope_outer");
        const uint32_t cmd_id = id("w4a_cmd_scope_cmd");
        check(register_command(ctx, {.id = cmd_id, .name = str_lit("w4a.scope"), .title = str_lit("W4A Scope"),
                                     .shortcut_mods = Mod_Ctrl, .shortcut_keycode = SDLK_F9, .scope_id = outer_sc}), __LINE__);
        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 160, .dt_seconds = 1.f/60.f,
                          .key_mods = Mod_Ctrl, .key_pressed_code = SDLK_F9});
        push_command_scope(outer_sc);
        for (uint32_t k = 0u; k < 36u; ++k) push_command_scope(id_index(id("w4a_filler_sc"), k));
        for (uint32_t k = 0u; k < 36u; ++k) pop_command_scope();
        check(poll_triggered_command(ctx) == cmd_id, __LINE__);
        pop_command_scope();
        end_frame(ctx);
        unregister_command(ctx, cmd_id);

        // Audit regression (Finding 13): command scopes at depth 33+ stay ACTIVE for shortcut lookup!
        {
            const uint32_t sc_outer = id("w4b_deep_outer_sc");
            const uint32_t sc_deep  = id("w4b_deep_inner_sc");
            const uint32_t cmd_outer = id("w4b_deep_outer_cmd");
            const uint32_t cmd_deep  = id("w4b_deep_inner_cmd");
            check(register_command(ctx, {.id = cmd_outer, .name = str_lit("w4b.outer"), .title = str_lit("Outer"),
                                         .shortcut_mods = Mod_Ctrl, .shortcut_keycode = SDLK_F10, .scope_id = sc_outer}), __LINE__);
            check(register_command(ctx, {.id = cmd_deep, .name = str_lit("w4b.deep"), .title = str_lit("Deep"),
                                         .shortcut_mods = Mod_Ctrl, .shortcut_keycode = SDLK_F10, .scope_id = sc_deep}), __LINE__);
            // Push depth 35 (> 32): sc_deep MUST override sc_outer!
            begin_frame(ctx, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f,
                              .key_mods = Mod_Ctrl, .key_pressed_code = SDLK_F10});
            push_command_scope(sc_outer);
            for (uint32_t k = 0u; k < 33u; ++k) push_command_scope(id_index(id("w4b_pad_sc"), k));
            push_command_scope(sc_deep);
            check(poll_triggered_command(ctx) == cmd_deep, __LINE__);
            pop_command_scope();
            for (uint32_t k = 0u; k < 33u; ++k) pop_command_scope();
            pop_command_scope();
            end_frame(ctx);
            // Pop sc_deep before polling: outer scope wins cleanly.
            begin_frame(ctx, {.viewport_w = 200, .viewport_h = 100, .dt_seconds = 1.f/60.f,
                              .key_mods = Mod_Ctrl, .key_pressed_code = SDLK_F10});
            push_command_scope(sc_outer);
            for (uint32_t k = 0u; k < 33u; ++k) push_command_scope(id_index(id("w4b_pad_sc"), k));
            push_command_scope(sc_deep);
            pop_command_scope();
            check(poll_triggered_command(ctx) == cmd_outer, __LINE__);
            for (uint32_t k = 0u; k < 33u; ++k) pop_command_scope();
            pop_command_scope();
            end_frame(ctx);
            unregister_command(ctx, cmd_deep);
            unregister_command(ctx, cmd_outer);
        }

        // (c) >1023-byte A11y SetValue text delivered losslessly (no 1023B truncation).
        {
            TextBuffer ab = {};
            check(init_text_buffer(&ab, str_lit("init")), __LINE__);
            const uint32_t aed_id = id("w4a_a11y_big_ed");
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = 1.f/60.f});
            (void)code_editor({.id = aed_id, .buffer = &ab, .width = Sizing::fixed(360.0f), .height = Sizing::fixed(160.0f)});
            end_frame(ctx);
            char big_val[2501] = {};
            for (uint32_t i = 0u; i < 2500u; ++i) big_val[i] = static_cast<char>('a' + (i % 26u));
            big_val[2500] = '\0';
            check(perform_a11y_action(aed_id, A11yAction::SetValue, 0.0f, Str{big_val, 2500u, false}, ctx), __LINE__);
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = 1.f/60.f});
            (void)code_editor({.id = aed_id, .buffer = &ab, .width = Sizing::fixed(360.0f), .height = Sizing::fixed(160.0f)});
            end_frame(ctx);
            char out_val[2501] = {};
            const uint32_t copied = text_buffer_copy_range(&ab, 0u, UINT32_MAX, out_val, 2500u);
            check(copied == 2500u && std::memcmp(out_val, big_val, 2500u) == 0, __LINE__);
            free_text_buffer(&ab);
        }

        // (d) >64 top-level / >256 total tray items AND >32 top-level / >512 total native menu items.
        {
            Tray* big_tray = create_tray(ctx, str_lit("BigTray"));
            TrayItemDesc sub5[5] = {};
            for (uint32_t j = 0u; j < 5u; ++j) sub5[j] = {.id = 1000u + j, .label = str_lit("Sub")};
            TrayItemDesc top70[70] = {};
            for (uint32_t i = 0u; i < 70u; ++i) top70[i] = {.id = 1u + i, .label = str_lit("Top"), .submenu = sub5};
            check(big_tray != nullptr && tray_set_menu(big_tray, top70), __LINE__);
            destroy_tray(big_tray);

            MenuBarItemDesc ch16[16] = {};
            for (uint32_t j = 0u; j < 16u; ++j) ch16[j] = {.id = 2000u + j, .label = str_lit("Action")};
            MenuBarItemDesc roots35[35] = {};
            for (uint32_t i = 0u; i < 35u; ++i) roots35[i] = {.id = 100u + i, .label = str_lit("Menu"), .children = ch16};
#if defined(_WIN32) || (defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE)
            check(set_native_menu_bar(ctx, nullptr, roots35) && set_native_menu_bar(ctx, nullptr, {}), __LINE__);
#else
            check(!set_native_menu_bar(ctx, nullptr, roots35), __LINE__);
#endif

            // Audit regression (Finding 15): depth-16 menu trees succeed, depth-17 (over-depth) trees are rejected!
            {
                MenuBarItemDesc ok_chain[17] = {};
                for (int d = 16; d >= 0; --d) {
                    ok_chain[d] = {.id = 5000u + static_cast<uint32_t>(d), .label = str_lit("Lvl")};
                    if (d < 16) ok_chain[d].children = std::span<const MenuBarItemDesc>(&ok_chain[d + 1], 1u);
                }
                MenuBarItemDesc bad_chain[18] = {};
                for (int d = 17; d >= 0; --d) {
                    bad_chain[d] = {.id = 6000u + static_cast<uint32_t>(d), .label = str_lit("Deep")};
                    if (d < 17) bad_chain[d].children = std::span<const MenuBarItemDesc>(&bad_chain[d + 1], 1u);
                }
                TrayItemDesc ok_tray[17] = {};
                for (int d = 16; d >= 0; --d) {
                    ok_tray[d] = {.id = 7000u + static_cast<uint32_t>(d), .label = str_lit("TLvl")};
                    if (d < 16) ok_tray[d].submenu = std::span<const TrayItemDesc>(&ok_tray[d + 1], 1u);
                }
                TrayItemDesc bad_tray[18] = {};
                for (int d = 17; d >= 0; --d) {
                    bad_tray[d] = {.id = 8000u + static_cast<uint32_t>(d), .label = str_lit("TDeep")};
                    if (d < 17) bad_tray[d].submenu = std::span<const TrayItemDesc>(&bad_tray[d + 1], 1u);
                }
                Tray* depth_tray = create_tray(ctx, str_lit("DepthTray"));
                check(depth_tray != nullptr &&
                      tray_set_menu(depth_tray, std::span<const TrayItemDesc>(&ok_tray[0], 1u)) &&
                      !tray_set_menu(depth_tray, std::span<const TrayItemDesc>(&bad_tray[0], 1u)), __LINE__);
                destroy_tray(depth_tray);
#if defined(_WIN32) || (defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE)
                check(set_native_menu_bar(ctx, nullptr, std::span<const MenuBarItemDesc>(&ok_chain[0], 1u)) &&
                      !set_native_menu_bar(ctx, nullptr, std::span<const MenuBarItemDesc>(&bad_chain[0], 1u)) &&
                      set_native_menu_bar(ctx, nullptr, {}), __LINE__);
#else
                check(!set_native_menu_bar(ctx, nullptr, std::span<const MenuBarItemDesc>(&bad_chain[0], 1u)), __LINE__);
#endif
            }
        }
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}
