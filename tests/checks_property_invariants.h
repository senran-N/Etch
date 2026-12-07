#pragma once

#include "etch/etch.h"
#include "etch_testing.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Property-based and differential invariant tests mined from Etch's git fix history
// plus formal-verification counterexamples:
//   - 51d8346: on-demand frame arena growth & rewind
//   - 5675a32: virtual list queued jumps using current measurements + vscroll_max_y==0 clamp
//   - 31fc792: HitboxBehavior::Passive / Passthrough / Normal occlusion & capture
//   - 4f5803b, d687ade, 1010346, dd711a4, 87770fa: SubtreeCache replay vs uncached equivalence,
//     scrolled interactive_hot bounds, and pixel_snap cache invalidation
//   - 4563651: stable paint order when sorting positioned elements
//   - 6a1e127: text word ranges stable through cache growth + TextBuffer undo/redo roundtrip
//   - ad6be78, 558f31e, 1db66ca, 7bc2db1: Fenwick/splice, TextChunkStore AVL rope, StateMap lifecycle
//   - 482923b + formal audit: hinted_reprobe_table reachability, update_sprite_rgba uv_epoch, Fixed+flex_grow
inline bool verify_property_invariants() noexcept {
    using namespace etch;
    bool ok = true;
    const auto fail = [&](const char* name, uint32_t detail = 0u) noexcept {
        std::fprintf(stderr, "property_invariants FAILED in %s (detail=%u)\n", name, detail);
        ok = false;
    };

    struct Rng {
        uint64_t s;
        uint64_t next() noexcept {
            uint64_t x = s;
            x ^= x >> 12u;
            x ^= x << 25u;
            x ^= x >> 27u;
            s = x;
            return x * 0x2545F4914F6CDD1DULL;
        }
        uint32_t u32(uint32_t n) noexcept { return n ? static_cast<uint32_t>(next() % n) : 0u; }
    };

    // White-box internal differential/property checks (etch_internal_checks.cpp).
    if (!verify_vlist_splice_and_fenwick_property()) fail("verify_vlist_splice_and_fenwick_property");
    if (!verify_text_chunks_avl_rope_property()) fail("verify_text_chunks_avl_rope_property");
    if (!verify_statemap_lifecycle_property()) fail("verify_statemap_lifecycle_property");
    if (!verify_hinted_reprobe_table_property()) fail("verify_hinted_reprobe_table_property");
    if (!verify_emoji_reprobe_table_property()) fail("verify_emoji_reprobe_table_property");
    if (!verify_sprite_update_uv_epoch_property()) fail("verify_sprite_update_uv_epoch_property");

    Context* ctx = create_context({.frame_arena_bytes = 64u * 1024u, .headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    set_current_context(ctx);

    // 1. FrameArena on-demand growth, alignment, non-overlap, and mark/rewind (51d8346).
    {
        Rng rng{0xA0761D6478BD642FULL};
        begin_frame(ctx, {.viewport_w = 640u, .viewport_h = 480u});
        Arena* arena = frame_arena(ctx);
        struct AllocRec { uint8_t* ptr; uint32_t len; uint8_t tag; };
        constexpr uint32_t kAllocs = 180u;
        AllocRec recs[kAllocs] = {};
        const size_t initial_cap = arena ? arena->capacity : 0u;
        bool arena_ok = arena != nullptr;
        static constexpr size_t kAligns[] = {1u, 2u, 4u, 8u, 16u, 32u, 64u};
        for (uint32_t i = 0u; i < kAllocs && arena_ok; ++i) {
            const size_t align = kAligns[rng.u32(7u)];
            const uint32_t sz = 1u + rng.u32(4096u);
            auto* p = static_cast<uint8_t*>(arena->alloc_bytes(sz, align));
            if (!p || (reinterpret_cast<uintptr_t>(p) % align) != 0u) {
                arena_ok = false;
                break;
            }
            const uint8_t tag = static_cast<uint8_t>((i * 37u + 11u) & 0xFFu);
            std::memset(p, tag, sz);
            recs[i] = {p, sz, tag};
        }
        for (uint32_t i = 0u; i < kAllocs && arena_ok; ++i) {
            for (uint32_t k = 0u; k < recs[i].len; ++k) {
                if (recs[i].ptr[k] != recs[i].tag) {
                    arena_ok = false;
                    break;
                }
            }
        }
        arena_ok &= (arena && arena->capacity > initial_cap);
        const size_t mark = arena ? arena->mark() : 0u;
        void* p1 = arena ? arena->alloc_bytes(8192u, 16u) : nullptr;
        if (arena) arena->rewind(mark);
        void* p2 = arena ? arena->alloc_bytes(8192u, 16u) : nullptr;
        arena_ok &= (p1 != nullptr && p1 == p2);
        end_frame(ctx);
        if (!arena_ok) fail("frame_arena_growth_property");
    }

    // 2. Virtual list queued jumps after measurement updates (5675a32) + vscroll_max_y==0 clamp.
    {
        struct MeasureData { uint32_t scale; };
        const auto measure_fn = [](uint32_t row, void* ud) noexcept -> float {
            const auto* md = static_cast<const MeasureData*>(ud);
            return 16.0f + static_cast<float>((row * 7u + md->scale * 13u) % 60u);
        };
        Rng rng{0xE7037ED1A0B428DBULL};
        MeasureData md{1u};
        const uint32_t vl_id = id("prop_vlist_jump");
        constexpr uint32_t kCount = 400u;
        bool vl_ok = true;
        for (uint32_t trial = 0u; trial < 20u && vl_ok; ++trial) {
            md.scale = trial + 1u;
            const uint32_t target = rng.u32(kCount);
            const AlignY align = (trial % 3u == 0u) ? AlignY::Top : ((trial % 3u == 1u) ? AlignY::Center : AlignY::Bottom);
            begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
            if (trial > 0u) virtual_list_invalidate_heights(vl_id);
            virtual_list_scroll_to_row(vl_id, target, 24.0f, align);
            const VirtualListSlice sl = begin_virtual_list({
                .id = vl_id,
                .item_count = kCount,
                .item_height_px = 24.0f,
                .row_gap_px = 2.0f,
                .width = Sizing::fixed(360.0f),
                .height = Sizing::fixed(180.0f),
                .measure_height_fn = measure_fn,
                .measure_user_data = &md,
                .variable_height = true,
            });
            for (uint32_t r = sl.first_index; r < sl.end_index; ++r) {
                box({.width = Sizing::grow(), .height = Sizing::fixed(measure_fn(r, &md))});
            }
            end_virtual_list();
            end_frame(ctx);
            if (!(target >= sl.first_index && target < sl.end_index)) {
                vl_ok = false;
                fail("vlist_queued_jump_visibility", target);
            }
        }

        // Short list (total_h < viewport -> vscroll_max_y == 0) must clamp scroll_to_row to 0.0.
        const uint32_t short_id = id("prop_vlist_short_clamp");
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 300u});
        (void)begin_virtual_list({
            .id = short_id, .item_count = 5u, .item_height_px = 20.0f,
            .width = Sizing::fixed(300.0f), .height = Sizing::fixed(200.0f),
        });
        end_virtual_list();
        end_frame(ctx);
        virtual_list_scroll_to_row(short_id, 3u, 20.0f, AlignY::Top);
        if (virtual_list_scroll_offset(short_id) > 0.01) {
            fail("vlist_short_list_scroll_to_row_clamp");
        }
        set_virtual_list_scroll_offset(short_id, 500.0, true);
        if (virtual_list_scroll_offset(short_id) > 0.01) {
            fail("vlist_short_list_set_scroll_clamp");
        }
    }

    // 3. SubtreeCache replay vs uncached equivalence (4f5803b, d687ade, 1010346, dd711a4, 87770fa).
    {
        Rng rng{0x8EBC6AF09C88C6E3ULL};
        Context* ref_ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
        Context* cached_ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
        bool cache_ok = (ref_ctx != nullptr && cached_ctx != nullptr);

        uint32_t cached_replays = 0u;
        const auto run_scene = [&](Context* c, bool use_cache, float pad_top, float scroll_y, uint32_t seed) noexcept {
            set_current_context(c);
            const uint32_t scroll_id = id("prop_sc_scroll");
            if (scroll_y > 0.0f) set_scroll_offset(scroll_id, {0.0f, scroll_y});
            begin_frame(c, {.viewport_w = 260u, .viewport_h = 180u});
            begin_box({.id = scroll_id, .axis = Axis::Col, .width = Sizing::fixed(220.0f), .height = Sizing::fixed(140.0f),
                       .padding = {.top = pad_top}, .scroll_y = true});
            for (uint32_t i = 0u; i < 8u; ++i) {
                const uint32_t scope = id_index(id("prop_sc_scope"), i);
                const uint32_t item = id_index(id("prop_sc_item"), i);
                const uint32_t fixed_id = id_index(id("prop_sc_fixed"), i);
                const bool declare = !use_cache || begin_cached_layout(scope, seed);
                if (use_cache && !declare) ++cached_replays;
                if (declare) {
                    begin_box({.id = item, .axis = Axis::Row, .width = Sizing::fixed(200.0f), .height = Sizing::fixed(28.0f),
                               .background = Color::rgb_hex(0x334455),
                               .elevation = (i == 0u || i == 7u) ? Elevation::Md : Elevation::None});
                    text(str_lit("RowLabel"), {.font_size_px = 13.0f});
                    if (i == 2u) {
                        box({.id = fixed_id, .width = Sizing::fixed(30.0f), .height = Sizing::fixed(16.0f),
                             .position_mode = PositionMode::Fixed,
                             .insets = Insets::trbl(12.0f, 0.0f, 0.0f, 14.0f, InsetFlag_Top | InsetFlag_Left)});
                    }
                    end_box();
                    if (use_cache) end_cached_subtree();
                }
            }
            end_box();
            end_frame(c);
        };

        for (uint32_t step = 0u; step < 16u && cache_ok; ++step) {
            const float pad = static_cast<float>(rng.u32(24u));
            const float scroll = static_cast<float>(rng.u32(90u));
            const uint32_t ver = (step < 8u) ? 1u : 2u;
            run_scene(ref_ctx, false, pad, scroll, ver);
            run_scene(cached_ctx, true, pad, scroll, ver);

            for (uint32_t i = 0u; i < 8u && cache_ok; ++i) {
                const uint32_t item = id_index(id("prop_sc_item"), i);
                set_current_context(ref_ctx);
                const Rect rb = element_bounds(item);
                set_current_context(cached_ctx);
                const Rect cb = element_bounds(item);
                if (std::fabs(rb.x - cb.x) > 0.25f || std::fabs(rb.y - cb.y) > 0.25f ||
                    std::fabs(rb.w - cb.w) > 0.25f || std::fabs(rb.h - cb.h) > 0.25f) {
                    cache_ok = false;
                    fail("subtree_cache_bounds_parity", step * 16u + i);
                }
            }
            set_current_context(cached_ctx);
            const Rect fb = element_bounds(id_index(id("prop_sc_fixed"), 2u));
            if (std::fabs(fb.x - 14.0f) > 0.25f || std::fabs(fb.y - 12.0f) > 0.25f) {
                cache_ok = false;
                fail("subtree_cache_fixed_descendant_anchor", step);
            }
            const auto ra = frame_a11y_nodes(ref_ctx);
            const auto ca = frame_a11y_nodes(cached_ctx);
            if (ra.size() != ca.size()) {
                cache_ok = false;
                fail("subtree_cache_a11y_count_parity", step);
            } else {
                for (size_t k = 0u; k < ra.size(); ++k) {
                    if (ra[k].id != ca[k].id ||
                        std::fabs(ra[k].bounds.y - ca[k].bounds.y) > 0.25f) {
                        cache_ok = false;
                        fail("subtree_cache_a11y_order_parity", static_cast<uint32_t>(k));
                        break;
                    }
                }
            }
        }
        if (cached_replays < 50u) {
            fail("subtree_cache_never_replayed", cached_replays);
        }
        destroy_context(ref_ctx);
        destroy_context(cached_ctx);
        set_current_context(ctx);
    }

    // 4. Scrolled interactive SubtreeCache must stay responsive to hover at replayed coordinates.
    {
        const uint32_t sc_scroll = id("prop_sc_inter_scroll");
        const uint32_t sc_scope = id("prop_sc_inter_scope");
        const uint32_t sc_btn = id("prop_sc_inter_btn");
        uint32_t decls = 0u;
        const auto run_scrolled = [&](float scroll_y, Vec2 ptr) noexcept {
            set_scroll_offset(sc_scroll, {0.0f, scroll_y});
            begin_frame(ctx, {.viewport_w = 240u, .viewport_h = 200u, .pointer_pos = ptr});
            begin_box({.id = sc_scroll, .axis = Axis::Col, .width = Sizing::fixed(220.0f), .height = Sizing::fixed(160.0f),
                       .scroll_y = true});
            box({.width = Sizing::fixed(100.0f), .height = Sizing::fixed(120.0f)});
            if (begin_cached_subtree(sc_scope, 1u)) {
                ++decls;
                box({.id = sc_btn, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(40.0f),
                     .background = Color::rgb_hex(0x223344),
                     .hover_background = Color::rgb_hex(0xEE5522)});
                end_cached_subtree();
            }
            box({.width = Sizing::fixed(100.0f), .height = Sizing::fixed(200.0f)});
            end_box();
            end_frame(ctx);
        };
        // Frame 1: capture at y=120..160 with pointer away.
        run_scrolled(0.0f, {230.0f, 190.0f});
        // Frame 2: scroll by 100px so sc_btn replays at y=20..60 (MUST be a true cache hit!).
        run_scrolled(100.0f, {230.0f, 190.0f});
        const uint32_t decls_before_hover = decls;
        // Frame 3: move pointer onto replayed sc_btn at (40, 40) -> MUST mark interactive_hot & redeclare!
        run_scrolled(100.0f, {40.0f, 40.0f});
        if (decls_before_hover != 1u || decls == decls_before_hover || !hovered(sc_btn)) {
            fail("scrolled_cached_subtree_interactive_hot", decls * 10u + decls_before_hover);
        }
    }

    // 5. SubtreeCache must invalidate when FrameDesc::pixel_snap toggles.
    {
        const uint32_t ps_scope = id("prop_sc_pixelsnap");
        uint32_t ps_decls = 0u;
        const auto run_ps = [&](bool snap) noexcept {
            begin_frame(ctx, {.viewport_w = 200u, .viewport_h = 100u, .pixel_snap = snap});
            begin_box({.width = Sizing::fixed(200.0f), .height = Sizing::fixed(100.0f), .padding = {.left = 0.4f}});
            if (begin_cached_subtree(ps_scope, 1u)) {
                ++ps_decls;
                box({.width = Sizing::fixed(50.0f), .height = Sizing::fixed(20.0f), .background = Color::white()});
                end_cached_subtree();
            }
            end_box();
            end_frame(ctx);
        };
        run_ps(true);
        run_ps(true);
        const uint32_t after_hit = ps_decls;
        run_ps(false);
        if (after_hit != 1u || ps_decls == after_hit) {
            fail("subtree_cache_pixel_snap_invalidation", ps_decls * 10u + after_hit);
        }
    }

    // 6. Flexbox Fixed + flex_grow > 0 consistency between non-wrapped and wrapped Row.
    {
        const uint32_t nw_a = id("prop_flex_nw_a");
        const uint32_t nw_b = id("prop_flex_nw_b");
        const uint32_t w_a = id("prop_flex_w_a");
        const uint32_t w_b = id("prop_flex_w_b");
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(300.0f), .height = Sizing::fixed(160.0f)});
        constexpr Sizing flex_basis_50 = {SizingKind::Fixed, 50.0f, 50.0f, 0.0f};
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300.0f), .height = Sizing::fixed(40.0f), .wrap = false});
        box({.id = nw_a, .width = flex_basis_50, .height = Sizing::fixed(20.0f), .flex_grow = 1.0f});
        box({.id = nw_b, .width = flex_basis_50, .height = Sizing::fixed(20.0f), .flex_grow = 1.0f});
        end_box();
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300.0f), .height = Sizing::fixed(40.0f), .wrap = true});
        box({.id = w_a, .width = flex_basis_50, .height = Sizing::fixed(20.0f), .flex_grow = 1.0f});
        box({.id = w_b, .width = flex_basis_50, .height = Sizing::fixed(20.0f), .flex_grow = 1.0f});
        end_box();
        end_box();
        end_frame(ctx);
        const Rect ra = element_bounds(nw_a);
        const Rect rb = element_bounds(nw_b);
        const Rect wa = element_bounds(w_a);
        if (std::fabs(ra.w - 150.0f) > 0.5f || std::fabs(rb.w - 150.0f) > 0.5f || std::fabs(ra.w - wa.w) > 0.5f) {
            std::fprintf(stderr, "flex_fixed_grow CEX caught: nowrap=(%.1f, %.1f) wrap=%.1f\n",
                         static_cast<double>(ra.w), static_cast<double>(rb.w), static_cast<double>(wa.w));
            fail("flex_fixed_grow_consistency");
        }
        // Capped Fixed child with flex_grow > 0 MUST NOT distort water-fill of uncapped Grow siblings!
        const uint32_t cap_fix = id("prop_flex_cap_fix");
        const uint32_t cap_g1 = id("prop_flex_cap_g1");
        const uint32_t cap_g2 = id("prop_flex_cap_g2");
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 100u});
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(300.0f), .height = Sizing::fixed(40.0f)});
        box({.id = cap_fix, .width = Sizing::fixed(50.0f), .height = Sizing::fixed(20.0f), .flex_grow = 1.0f});
        box({.id = cap_g1, .width = Sizing::grow(50.0f), .height = Sizing::fixed(20.0f)});
        box({.id = cap_g2, .width = Sizing::grow(100.0f), .height = Sizing::fixed(20.0f)});
        end_box();
        end_frame(ctx);
        const float cw0 = element_bounds(cap_fix).w;
        const float cw1 = element_bounds(cap_g1).w;
        const float cw2 = element_bounds(cap_g2).w;
        if (std::fabs(cw0 - 50.0f) > 0.5f || std::fabs(cw1 - 125.0f) > 0.5f || std::fabs(cw2 - 125.0f) > 0.5f) {
            fail("flex_capped_fixed_distorted_grow_siblings", static_cast<uint32_t>(cw1));
        }
    }

    // 7. Positioned paint-order stability across randomized z_index ties (4563651).
    {
        Rng rng{0x589965CC75374CC3ULL};
        bool order_ok = true;
        for (uint32_t trial = 0u; trial < 30u && order_ok; ++trial) {
            constexpr uint32_t kN = 12u;
            int16_t zs[kN] = {};
            uint32_t colors[kN] = {};
            for (uint32_t i = 0u; i < kN; ++i) {
                zs[i] = static_cast<int16_t>(static_cast<int32_t>(rng.u32(5u)) - 2);
                colors[i] = Color::rgba8(static_cast<uint8_t>(20u + i * 18u), static_cast<uint8_t>(50u + trial), 180u, 255u).pack_rgba8();
            }
            begin_frame(ctx, {.viewport_w = 200u, .viewport_h = 200u});
            begin_box({.width = Sizing::fixed(200.0f), .height = Sizing::fixed(200.0f)});
            for (uint32_t i = 0u; i < kN; ++i) {
                const Color col = Color::rgba8(static_cast<uint8_t>(20u + i * 18u), static_cast<uint8_t>(50u + trial), 180u, 255u);
                box({.width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f),
                     .background = col,
                     .z_index = zs[i],
                     .position_mode = PositionMode::Absolute,
                     .insets = Insets::trbl(10.0f, 0.0f, 0.0f, 10.0f, InsetFlag_Top | InsetFlag_Left)});
            }
            end_box();
            end_frame(ctx);
            uint32_t emitted[kN] = {};
            uint32_t ec = 0u;
            for (const Prim& p : frame_prims(ctx)) {
                for (uint32_t i = 0u; i < kN; ++i) {
                    if (p.style.y == colors[i] && ec < kN) {
                        emitted[ec++] = i;
                        break;
                    }
                }
            }
            if (ec != kN) {
                order_ok = false;
                fail("positioned_paint_order_count", trial);
                break;
            }
            for (uint32_t k = 1u; k < kN; ++k) {
                const uint32_t prev = emitted[k - 1u];
                const uint32_t cur = emitted[k];
                if (zs[prev] > zs[cur] || (zs[prev] == zs[cur] && prev > cur)) {
                    order_ok = false;
                    fail("positioned_paint_order_stability", trial);
                    break;
                }
            }
        }
    }

    // 8. HitboxBehavior::Passive / Passthrough / Normal occlusion and click capture (31fc792).
    {
        Rng rng{0x1D8E4E27C47D124FULL};
        bool hit_ok = true;
        for (uint32_t trial = 0u; trial < 20u && hit_ok; ++trial) {
            const uint32_t under_btn = id_index(id("prop_hb_under"), trial);
            const uint32_t passive_wrap = id_index(id("prop_hb_passive"), trial);
            const uint32_t passthrough_wrap = id_index(id("prop_hb_pass"), trial);
            const uint32_t inner_btn = id_index(id("prop_hb_inner"), trial);
            const float px = 20.0f + static_cast<float>(rng.u32(40u));
            const float py = 20.0f + static_cast<float>(rng.u32(40u));

            auto draw_passthrough = [&](bool down) noexcept {
                begin_frame(ctx, {.viewport_w = 200u, .viewport_h = 200u, .pointer_pos = {px, py}, .pointer_down = down});
                begin_box({.width = Sizing::fixed(200.0f), .height = Sizing::fixed(200.0f)});
                box({.id = under_btn, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(100.0f),
                     .background = Color::rgb_hex(0x223344)});
                box({.id = passthrough_wrap, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(100.0f),
                     .hitbox_behavior = HitboxBehavior::Passthrough,
                     .position_mode = PositionMode::Absolute,
                     .insets = Insets::trbl(0.0f, 0.0f, 0.0f, 0.0f, InsetFlag_Top | InsetFlag_Left)});
                end_box();
                end_frame(ctx);
            };
            draw_passthrough(false);
            draw_passthrough(true);
            draw_passthrough(false);
            if (!clicked(under_btn) || clicked(passthrough_wrap)) {
                hit_ok = false;
                fail("hitbox_passthrough_click", trial);
                break;
            }

            auto draw_passive = [&](bool down) noexcept {
                begin_frame(ctx, {.viewport_w = 200u, .viewport_h = 200u, .pointer_pos = {px, py}, .pointer_down = down});
                begin_box({.id = passive_wrap, .width = Sizing::fixed(120.0f), .height = Sizing::fixed(120.0f),
                           .hitbox_behavior = HitboxBehavior::Passive});
                box({.id = inner_btn, .width = Sizing::fixed(100.0f), .height = Sizing::fixed(100.0f),
                     .background = Color::rgb_hex(0x445566)});
                end_box();
                end_frame(ctx);
            };
            draw_passive(false);
            draw_passive(true);
            draw_passive(false);
            if (!clicked(inner_btn) || clicked(passive_wrap)) {
                hit_ok = false;
                fail("hitbox_passive_child_click", trial);
                break;
            }
        }
    }

    // 9. Text word-wrap cache stability + TextBuffer randomized UTF-8 edit/undo/redo roundtrip (6a1e127, ad6be78).
    {
        Rng rng{0xF1357AEA2E62A9C5ULL};
        bool text_ok = true;
        float first_heights[24] = {};
        for (uint32_t pass = 0u; pass < 2u && text_ok; ++pass) {
            begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 2000u});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(160.0f), .height = Sizing::fit()});
            for (uint32_t i = 0u; i < 140u; ++i) {
                char line[128];
                const int n = std::snprintf(line, sizeof(line),
                    "word_%03u alpha beta \xE4\xB8\xAD\xE6\x96\x87\xE6\xB5\x8B\xE8\xAF\x95 gamma_%u delta", i, i * 17u);
                const uint32_t bid = id_index(id("prop_wrap_box"), i);
                begin_box({.id = bid, .width = Sizing::fixed(100.0f + static_cast<float>((i % 5u) * 12u)), .height = Sizing::fit()});
                text(Str{line, static_cast<uint32_t>(n)}, {.font_size_px = 14.0f, .wrap = true, .line_height_px = 18.0f});
                end_box();
            }
            end_box();
            end_frame(ctx);
            for (uint32_t i = 0u; i < 24u; ++i) {
                const Rect b = element_bounds(id_index(id("prop_wrap_box"), i));
                if (!std::isfinite(b.h) || b.h <= 0.0f) {
                    text_ok = false;
                    fail("text_wrap_invalid_height", i);
                    break;
                }
                if (pass == 0u) first_heights[i] = b.h;
                else if (std::fabs(b.h - first_heights[i]) > 0.25f) {
                    text_ok = false;
                    fail("text_wrap_cache_growth_drift", i);
                    break;
                }
            }
        }

        TextBuffer tb = {};
        if (!init_text_buffer(&tb, str_lit("initial \xE4\xB8\xAD\xE6\x96\x87 line\nsecond line\n"))) {
            text_ok = false;
            fail("text_buffer_init");
        } else {
            static constexpr const char* kSnippets[] = {
                "hello ", "\xE4\xB8\x96\xE7\x95\x8C", "\n", "\xF0\x9F\x9A\x80", "foo_bar\nbaz", ""
            };
            constexpr uint32_t kEdits = 40u;
            uint32_t applied = 0u;
            for (uint32_t e = 0u; e < kEdits; ++e) {
                const uint32_t len = text_buffer_byte_length(&tb);
                const uint32_t lines = text_buffer_line_count(&tb);
                const uint32_t l0 = rng.u32(lines);
                const uint32_t l1 = rng.u32(lines);
                const uint32_t p0 = text_buffer_line_start(&tb, l0 < l1 ? l0 : l1);
                const uint32_t p1 = (e % 3u == 0u) ? p0 : text_buffer_line_start(&tb, l0 < l1 ? l1 : l0);
                const char* snip = kSnippets[rng.u32(6u)];
                if (p0 <= p1 && p1 <= len &&
                    text_buffer_replace(&tb, p0, p1, str_cstr(snip), true, p0, p0, p0, p0,
                                        static_cast<uint8_t>(e + 1u), static_cast<double>(e) * 10.0)) {
                    ++applied;
                }
            }
            const uint32_t final_len = text_buffer_byte_length(&tb);
            char* final_copy = static_cast<char*>(std::malloc(final_len + 1u));
            if (final_copy) {
                text_buffer_copy_range(&tb, 0u, final_len, final_copy, final_len);
                uint32_t undos = 0u;
                while (text_buffer_undo(&tb)) ++undos;
                char init_check[128] = {};
                const uint32_t got_init_len = text_buffer_byte_length(&tb);
                if (got_init_len < sizeof(init_check)) {
                    text_buffer_copy_range(&tb, 0u, got_init_len, init_check, got_init_len);
                }
                const Str want_init = str_lit("initial \xE4\xB8\xAD\xE6\x96\x87 line\nsecond line\n");
                if (undos != applied || got_init_len != want_init.length ||
                    std::memcmp(init_check, want_init.chars, want_init.length) != 0) {
                    text_ok = false;
                    fail("text_buffer_undo_roundtrip", undos);
                }
                uint32_t redos = 0u;
                while (text_buffer_redo(&tb)) ++redos;
                char* redo_copy = static_cast<char*>(std::malloc(final_len + 1u));
                if (redo_copy) {
                    const uint32_t got_redo_len = text_buffer_byte_length(&tb);
                    if (got_redo_len == final_len) {
                        text_buffer_copy_range(&tb, 0u, got_redo_len, redo_copy, final_len);
                    }
                    if (redos != applied || got_redo_len != final_len ||
                        (final_len && std::memcmp(redo_copy, final_copy, final_len) != 0)) {
                        text_ok = false;
                        fail("text_buffer_redo_roundtrip", redos);
                    }
                    std::free(redo_copy);
                }
                std::free(final_copy);
            }
            free_text_buffer(&tb);
        }
    }

    destroy_context(ctx);
    set_current_context(nullptr);
    if (!verify_i18n_checks()) fail("verify_i18n_checks");
    return ok;
}
