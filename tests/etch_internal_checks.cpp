// Internal engine invariant checks compiled ONLY into etch_tests (zero test code in production etch.lib).

#include "etch_internal.h"

namespace etch {

bool verify_mobile_trim_and_slug_gpu() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    bool ok = true;
    const auto check = [&](bool pass, const char* message) {
        if (!pass) std::fprintf(stderr, "mobile_core: %s\n", message);
        ok &= pass;
    };

    constexpr FrameDesc frame = {.viewport_w = 192u, .viewport_h = 80u};
    const auto draw = [&]() {
        begin_frame(ctx, frame);
        begin_box({.width = Sizing::fixed(192), .height = Sizing::fixed(80)});
        draw_text({.text = str_lit("W"), .pos = {5, 6}, .size = 56, .color = Color::rgb_hex(0xFF0000)});
        draw_filled_path({.svg_path_d = str_lit("M63 11 H125 V68 H63 Z M78 26 H110 V51 H78 Z"),
            .fill = Color::rgb_hex(0x00FF00), .fill_rule = FillRule::EvenOdd});
        draw_text({.text = str_lit("W"), .pos = {132, 6}, .size = 56, .color = Color::rgb_hex(0x0000FF)});
        end_box();
    };
    SDL_Event low_memory = {};
    low_memory.type = SDL_EVENT_LOW_MEMORY;
    draw();
    process_event(ctx, low_memory);
    check(ctx->pending_memory_trim && ctx->pending_aggressive_trim, "defer trim during a frame");
    end_frame(ctx);
    check(!ctx->pending_memory_trim, "apply deferred trim at end of frame");

    bool glyph = false;
    bool fill = false;
    for (uint32_t i = 0; i < ctx->gpu_batch_count; ++i) {
        glyph |= ctx->gpu_batches[i].pipeline == GpuPipelineKind::Slug;
        fill |= ctx->gpu_batches[i].pipeline == GpuPipelineKind::SlugFill;
    }
    check(glyph && fill, "glyph and path use separate bindings");
    const ReadPixelsDesc read = {
        .frame_width = 192u,
        .frame_height = 80u,
        .clear_color = Color::white(),
        .receive = [](const uint8_t* rgba, uint32_t width, uint32_t height, uint32_t pitch, void*) noexcept {
            uint32_t red = 0, blue = 0;
            for (uint32_t y = 0; y < height; ++y) {
                for (uint32_t x = 0; x < width; ++x) {
                    const uint8_t* p = rgba + size_t(y) * pitch + size_t(x) * 4u;
                    red += x < 63u && p[0] > 220u && p[1] < 40u && p[2] < 40u;
                    blue += x > 125u && p[0] < 40u && p[1] < 40u && p[2] > 220u;
                }
            }
            const uint8_t* fill_pixel = rgba + 30u * pitch + 71u * 4u;
            const uint8_t* hole = rgba + 35u * pitch + 93u * 4u;
            return red > 100u && red == blue &&
                fill_pixel[0] < 40u && fill_pixel[1] > 220u && fill_pixel[2] < 40u &&
                hole[0] > 220u && hole[1] > 220u && hole[2] > 220u;
        },
    };
    check(render_headless_pixels(ctx, read), "mixed glyph and path pixels");
    check(ctx->prim_transfer_buf != nullptr, "render allocated an upload buffer");
    process_event(ctx, low_memory);
    check(ctx->prim_transfer_buf == nullptr && ctx->prim_tbuf_cap == 0u, "trim releases idle upload buffer");
    draw();
    end_frame(ctx);
    check(render_headless_pixels(ctx, read), "render after trimming");
    destroy_context(ctx);
    return ok;
}

bool verify_sparse_frame_widget_state() noexcept {
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    TextBuffer buffer = {};
    if (!init_text_buffer(&buffer, str_lit("editor state"))) {
        destroy_context(ctx);
        set_current_context(restore);
        return false;
    }

    constexpr uint32_t button_id = id("sparse_frame_button");
    constexpr uint32_t editor_id = id("sparse_frame_editor");
    FrameDesc frame = {.viewport_w = 480u, .viewport_h = 240u};
    begin_frame(ctx, frame);
    begin_box({.axis = Axis::Col});
    box({.id = button_id, .width = Sizing::fixed(120.0f), .height = Sizing::fixed(24.0f), .focusable = true});
    code_editor({.id = editor_id, .buffer = &buffer, .height = Sizing::fixed(100.0f)});
    end_box();
    end_frame(ctx);
    auto& ui = *ctx->active_ui;
    const auto editor = [&]() noexcept { return state_map_find(&ui.states, editor_id); };
    const auto button = [&]() noexcept { return state_map_find(&ui.states, button_id); };
    bool ok = editor() && editor()->cold && editor()->cold->edit_text_buffer == &buffer && button();
    if (ok) {
        const Rect hit = element_bounds(button_id);
        const uint32_t previous_capacity = ui.states.capacity;
        frame.pointer_pos = {hit.x + hit.w * 0.5f, hit.y + hit.h * 0.5f};
        frame.pointer_down = true;
        begin_frame(ctx, frame);
        ok &= button()->pressed_down && button()->pressed_this_frame;
        box({.id = button_id, .width = Sizing::fixed(180.0f), .height = Sizing::fixed(30.0f), .focusable = true});
        for (uint32_t i = 0u; i < previous_capacity; ++i) {
            set_collapsible_open(id_index(id("sparse_frame_growth"), i), true);
        }
        end_frame(ctx);
        ok &= ui.states.capacity > previous_capacity && button()->last_box_logical.w == 180.0f &&
            editor() && editor()->cold && !editor()->cold->edit_text_buffer;

        begin_frame(ctx, frame);
        ok &= !button()->pressed_this_frame && button()->pressed_down;
        end_frame(ctx);
        ui.layout->cur_map_epoch = UINT16_MAX;
        frame.pointer_down = false;
        begin_frame(ctx, frame);
        ok &= ui.layout->cur_map_epoch == 1u && !button()->pressed_down && !button()->clicked_this_frame;
        end_frame(ctx);
        bool stale_bounds = false;
        (void)layout_engine_bounds(ui.layout, button_id, &stale_bounds);
        ok &= !stale_bounds;
    }
    if (!ok) std::fprintf(stderr, "Sparse widget state lost input, bounds, or an editor borrow after rehash\n");
    free_text_buffer(&buffer);
    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

bool verify_caret_deadline() noexcept {
    Context* ctx=create_context({.headless=true});
    if(!ctx)return false;
    WindowUiState* ui_ptr=ensure_headless_ui(ctx);
    if(!ui_ptr){destroy_context(ctx);set_current_context(nullptr);return false;}
    auto& ui=*ui_ptr;
    ui.ime_focused_id=1;
    ui.caret_blink_on=true;
    ui.caret_blink_tick=SDL_GetTicks()-501;
    SDL_Event event={};
    wait_events(ctx,&event,0); // A short shader/event deadline must not starve blinking.
    const bool hidden=!ui.caret_blink_on && ui.caret_blink_cycles==1;
    ui.caret_blink_tick=SDL_GetTicks()-501;
    wait_events(ctx,&event,0);
    const bool shown=ui.caret_blink_on && ui.caret_blink_cycles==2;
    destroy_context(ctx);
    set_current_context(nullptr);
    return hidden && shown;
}


// Internal regression exercises wrap, coalescing, redo truncation, and corruption rejection.
bool verify_text_undo_ring() noexcept {
    TextUndoSlot slot={};slot.entries_cap=512;slot.bytes_cap=262144;
    slot.entries=static_cast<TextUndoRecord*>(std::calloc(slot.entries_cap,sizeof(TextUndoRecord)));
    slot.bytes=static_cast<char*>(std::malloc(slot.bytes_cap));
    char* source=static_cast<char*>(std::malloc(60001));char* restored=static_cast<char*>(std::malloc(60001));
    if(!slot.entries || !slot.bytes || !source || !restored) {std::free(slot.entries);std::free(slot.bytes);std::free(source);std::free(restored);return false;}
    bool ok=true;uint32_t random=1234567;
    for(uint32_t step=0;step<400 && ok;++step) {
        random=random*1664525u+1013904223u;const uint32_t length=1+random%60000;
        std::memset(source,'A'+int(step%26),length);
        if(slot.count>2 && step%7==0)slot.cur=slot.count/2;
        undo_push_snapshot(&slot,source,length,length,0,float(step)*.1f,uint8_t(step%3==0?0:1));
        const uint32_t current=slot.cur;const uint8_t group=slot.last_op_group;
        for(uint32_t i=0;i<slot.count;++i) {uint32_t n=0,c=0,a=0;ok &= undo_restore(&slot,i,restored,60001,&n,&c,&a);}
        slot.cur=current;slot.last_op_group=group;
    }
    if(ok && slot.count) {
        const auto& rec=slot.entries[slot.head];slot.bytes[rec.offset]^=1;
        uint32_t n=0,c=0,a=0;restored[0]='!';const uint32_t current=slot.cur;
        ok=!undo_restore(&slot,0,restored,60001,&n,&c,&a) && restored[0]=='!' && slot.cur==current;
    }
    std::free(slot.entries);std::free(slot.bytes);std::free(source);std::free(restored);return ok;
}


void rebuild_gpu_batches_for_test(Context* ctx) noexcept {
    if (!ctx) return;
    optimize_render_batches(ctx);
    ctx->stats.draw_call_count = ctx->gpu_batch_count;
}

bool verify_opaque_backdrop_depth() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    bool ok = true;
    for (uint32_t frame = 0u; frame < 3u; ++frame) {
        const bool needs_depth = frame == 1u;
        begin_frame(ctx, {.viewport_w=96u, .viewport_h=64u});
        begin_box({.width=Sizing::fixed(96), .height=Sizing::fixed(64)});
        if (needs_depth) {
            draw_rect({.rect={0, 0, 96, 64}, .fill=Color::rgba8(0, 255, 0, 180)});
        }
        draw_rect({.rect={0, 0, 96, 64}, .fill=Color::rgb_hex(0xE02020)});
        draw_rect({.rect={32, 16, 32, 32}, .fill=Color::rgba8(0, 0, 255, 180)});
        end_box();
        end_frame(ctx);
        bool frame_ok = render_headless_pixels(ctx, {.frame_width=96u,.frame_height=64u,.width=96u,.height=64u,
            .receive=[](const uint8_t* pixels, uint32_t, uint32_t, uint32_t pitch, void*) noexcept {
                const auto* base = pixels + 8u * pitch + 8u * 4u;
                const auto* blend = pixels + 32u * pitch + 48u * 4u;
                const bool valid = base[0] > 210u && base[1] < 40u && base[2] < 40u && blend[0] > 60u && blend[2] > 140u;
                if (!valid) std::fprintf(stderr, "backdrop pixels %u %u %u / %u %u %u\n",
                                         base[0], base[1], base[2], blend[0], blend[1], blend[2]);
                return valid;
            }});
        frame_ok &= ctx->gpu_use_early_z == (needs_depth && ctx->supports_d32_depth);
        if (needs_depth && ctx->supports_d32_depth) {
            frame_ok &= ctx->headless_ui->depth_tex && ctx->prim_depth_transfer_buf;
        } else if (frame == 0u) {
            frame_ok &= !ctx->headless_ui->depth_tex && !ctx->prim_depth_transfer_buf;
        }
        if (!frame_ok) std::fprintf(stderr, "backdrop depth expected=%d used=%d supported=%d target=%d upload=%d frame=%u\n",
                                    needs_depth, ctx->gpu_use_early_z, ctx->supports_d32_depth,
                                    ctx->headless_ui->depth_tex != nullptr, ctx->prim_depth_transfer_buf != nullptr, frame);
        ok &= frame_ok;
    }
    destroy_context(ctx);
    return ok;
}

bool verify_arena_exhausted_glyph_pipeline_and_caches() noexcept {
    {
        Context* ctx = create_context({.headless = true});
        if (!ctx) return false;
        const Prim glyph = Prim::make_glyph({1.0f, 1.0f, 12.0f, 12.0f}, {0.0f, 0.0f, 64.0f, 64.0f},
                                           Color::white(), {}, {1.0f, 1.0f});
        begin_frame(ctx, {.viewport_w = 64u, .viewport_h = 64u});
        push_prim(ctx, glyph);
        end_frame(ctx);
        bool valid = ctx->gpu_batch_count != 0u;
        if (valid) {
            const uint32_t previous_uv = ctx->gpu_prims[0].payload.y;
            begin_frame(ctx, {.viewport_w = 64u, .viewport_h = 64u});
            push_prim(ctx, glyph);
            uint32_t x = 0u, y = 0u;
            valid = ensure_subpixel_atlas(ctx, 400u, 400u, &x, &y) &&
                    ensure_subpixel_atlas(ctx, 400u, 400u, &x, &y) &&
                    ctx->atlas.subpixel_h == 1024u &&
                    ctx->prims[0].payload.y == pack_unorm16x2(1.0f, 0.5f) &&
                    ctx->gpu_prims[0].payload.y == previous_uv;
            end_frame(ctx);
            valid &= ctx->gpu_batch_count != 0u && ctx->gpu_prims[0].payload.y == pack_unorm16x2(1.0f, 0.5f);
        }
        destroy_context(ctx);
        set_current_context(nullptr);
        if (!valid) {
            std::fprintf(stderr, "atlas growth did not preserve frame ownership\n");
            return false;
        }
    }
    // 1. Exhausted frame_arena during optimize_render_batches must still classify PrimKind::Glyph
    //    into GpuPipelineKind::SubpixelText (never Uber with tex_slot == 0).
    {
        Context* ctx = create_context({.frame_arena_bytes = kFrameArenaReserveBytes, .headless = true});
        if (!ctx) return false;
        Context* prev_ctx = current_context();
        set_current_context(ctx);
        set_hinted_small_text(ctx, true);

        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200, .dpi_scale = 1.0f});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(400), .height = Sizing::fixed(200),
                   .background = Color::rgb_hex(0x16181D)});
        text(str_lit("Hello World 12345 small text"), {.color = Color::rgb_hex(0xE8ECF4), .font_size_px = 14.0f});
        end_box();
        end_frame(ctx);

        // Ensure at least one hinted PrimKind::Glyph (tex_slot == 0) exists on all platforms.
        bool has_hinted_glyph = false;
        for (uint32_t i = 0u; i < ctx->prim_count; ++i) {
            const Prim& p = ctx->prims[i];
            if (static_cast<PrimKind>(p.style.x & 0xFu) == PrimKind::Glyph &&
                ((p.style.x >> 10) & 0xFu) == 0u)
            {
                has_hinted_glyph = true;
                break;
            }
        }
        if (!has_hinted_glyph) {
            const Prim synthetic = Prim::make_glyph(
                Rect{10.0f, 10.0f, 8.0f, 12.0f},
                Rect{0.0f, 0.0f, 400.0f, 200.0f},
                Color::rgb_hex(0xE8ECF4),
                Vec2{0.01f, 0.01f},
                Vec2{0.03f, 0.04f},
                0u,
                0.0f,
                PrimFlag_StemDarken);
            push_prim(ctx, synthetic, nullptr);
        }

        // Exhaust frame_arena completely before running optimize_render_batches.
        const size_t saved_offset = ctx->frame_arena.offset;
        ctx->frame_arena.offset = ctx->frame_arena.capacity;
        optimize_render_batches(ctx);
        ctx->frame_arena.offset = saved_offset;

        uint32_t gray_glyphs = 0u;
        uint32_t misrouted_glyphs = 0u;
        uint32_t total_gpu_prims = 0u;
        for (uint32_t b = 0u; b < ctx->gpu_batch_count; ++b) {
            const DrawBatch& gb = ctx->gpu_batches[b];
            total_gpu_prims += gb.prim_count;
            for (uint32_t k = 0u; k < gb.prim_count; ++k) {
                const Prim& gp = ctx->gpu_prims[gb.first_prim + k];
                const PrimKind kind = static_cast<PrimKind>(gp.style.x & 0xFu);
                const uint32_t tex_slot = (gp.style.x >> 10) & 0xFu;
                if (kind == PrimKind::Glyph && tex_slot == 0u) {
                    if (gb.pipeline == GpuPipelineKind::GrayscaleText) {
                        ++gray_glyphs;
                    } else {
                        ++misrouted_glyphs;
                    }
                }
            }
        }
        // Also verify opt-in LCD mode routes PrimKind::Glyph to SubpixelText.
        ctx->atlas.lcd_subpixel_text = true;
        ctx->atlas.subpixel_is_r8 = false;
        ctx->frame_arena.offset = ctx->frame_arena.capacity;
        optimize_render_batches(ctx);
        ctx->frame_arena.offset = saved_offset;
        uint32_t lcd_glyphs = 0u;
        for (uint32_t b = 0u; b < ctx->gpu_batch_count; ++b) {
            const DrawBatch& gb = ctx->gpu_batches[b];
            for (uint32_t k = 0u; k < gb.prim_count; ++k) {
                const Prim& gp = ctx->gpu_prims[gb.first_prim + k];
                const PrimKind kind = static_cast<PrimKind>(gp.style.x & 0xFu);
                const uint32_t tex_slot = (gp.style.x >> 10) & 0xFu;
                if (kind == PrimKind::Glyph && tex_slot == 0u) {
                    if (gb.pipeline == GpuPipelineKind::SubpixelText) ++lcd_glyphs;
                    else ++misrouted_glyphs;
                }
            }
        }
        destroy_context(ctx);
        set_current_context(prev_ctx);
        if (gray_glyphs == 0u || lcd_glyphs == 0u || misrouted_glyphs != 0u || total_gpu_prims == 0u) {
            return false;
        }
    }

    // 2. Exhausted frame_arena during get_or_cache_hinted_glyph & slug_get_glyph must still produce
    //    valid glyphs and never poison caches on transient failure.
    {
        Context* ctx = create_context({.frame_arena_bytes = kFrameArenaReserveBytes, .headless = true});
        if (!ctx) return false;
        Context* prev_ctx = current_context();
        set_current_context(ctx);

        const FontSlot& fs = ctx->atlas.slots[kFontSans];
        if (!fs.loaded || !fs.has_outlines) {
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }
        const int gid_w = stbtt_FindGlyphIndex(&fs.font_info, 'W');
        const int gid_m = stbtt_FindGlyphIndex(&fs.font_info, 'M');
        const int gid_g = stbtt_FindGlyphIndex(&fs.font_info, 'g');
        const int gid_sp = stbtt_FindGlyphIndex(&fs.font_info, ' ');
        if (gid_w <= 0 || gid_m <= 0 || gid_g <= 0 || gid_sp <= 0) {
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }

        const size_t saved_offset = ctx->frame_arena.offset;
        ctx->frame_arena.offset = ctx->frame_arena.capacity;

        // Slug glyph compilation with 100% exhausted frame_arena must succeed via stack buffer.
        const SlugGlyphEntry ge = slug_get_glyph(&ctx->atlas, kFontSans, static_cast<uint32_t>(gid_w));
        if (!ge.has_outline || ge.num_hbands == 0u || ge.num_vbands == 0u) {
            ctx->frame_arena.offset = saved_offset;
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }

#if defined(_WIN32)
        // Hinted DirectWrite glyph with 100% exhausted frame_arena must succeed via stack buffer.
        const auto lookup = prepare_hinted_glyph_key(ctx->atlas, kFontSans, 14.0f);
        const auto* he_m = get_or_cache_hinted_glyph(ctx, lookup, static_cast<uint32_t>(gid_m), 0u);
        if (!he_m || !he_m->has_bitmap || !he_m->width_px || !he_m->height_px) {
            ctx->frame_arena.offset = saved_offset;
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }
        // Space glyph genuinely reports empty bounds and may cache negative safely.
        const auto* he_sp = get_or_cache_hinted_glyph(ctx, lookup, static_cast<uint32_t>(gid_sp), 0u);
        if (!he_sp || he_sp->has_bitmap || !he_sp->key) {
            ctx->frame_arena.offset = saved_offset;
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }
        // Transient atlas failure must NOT poison a.hinted_glyphs so a subsequent lookup succeeds.
        auto& a = ctx->atlas;
        const uint32_t sv_w = a.subpixel_w, sv_h = a.subpixel_h;
        const uint32_t sv_x0 = a.subpixel_shelf_x0, sv_x = a.subpixel_shelf_x, sv_y = a.subpixel_shelf_y, sv_sh = a.subpixel_shelf_h;
        const uint32_t sv_sc = a.hinted_shelf_count;
        a.subpixel_w = 4096u;
        a.subpixel_h = 4096u;
        a.subpixel_shelf_x0 = 4096u;
        a.subpixel_shelf_x = 4096u;
        a.subpixel_shelf_y = 4096u;
        a.subpixel_shelf_h = 0u;
        a.hinted_shelf_count = 0u;
        const auto* he_fail = get_or_cache_hinted_glyph(ctx, lookup, static_cast<uint32_t>(gid_g), 0u);
        a.subpixel_w = sv_w;
        a.subpixel_h = sv_h;
        a.subpixel_shelf_x0 = sv_x0;
        a.subpixel_shelf_x = sv_x;
        a.subpixel_shelf_y = sv_y;
        a.subpixel_shelf_h = sv_sh;
        a.hinted_shelf_count = sv_sc;
        a.hinted_gc_pending = false;
        if (he_fail) {
            ctx->frame_arena.offset = saved_offset;
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }
        const auto* he_retry = get_or_cache_hinted_glyph(ctx, lookup, static_cast<uint32_t>(gid_g), 0u);
        if (!he_retry || !he_retry->has_bitmap || !he_retry->width_px || !he_retry->height_px) {
            ctx->frame_arena.offset = saved_offset;
            destroy_context(ctx);
            set_current_context(prev_ctx);
            return false;
        }
#endif

        ctx->frame_arena.offset = saved_offset;
        destroy_context(ctx);
        set_current_context(prev_ctx);
    }

    // 3. ensure_subpixel_atlas crossing 512x512 -> 512x1024 -> 1024x1024 -> 1024x2048 -> 2048x2048 must never
    //    drop boundary-triggering glyphs or overlap any allocated tile, and LRU GC must reclaim cleanly.
    {
        Context* ctx = create_context({.headless = true});
        if (!ctx) return false;
        auto& a = ctx->atlas;
        constexpr uint32_t kTileW = 20u;
        constexpr uint32_t kTileH = 20u;
        bool saw_512x512 = false;
        bool saw_512x1024 = false;
        bool saw_1024x1024 = false;
        bool saw_1024x2048 = false;
        bool saw_2048x2048 = false;
        bool ok = true;
        for (uint32_t n = 0u; n < 12000u; ++n) {
            uint32_t tx = 0u, ty = 0u;
            if (!ensure_subpixel_atlas(ctx, kTileW, kTileH, &tx, &ty)) {
                ok = false;
                break;
            }
            if (tx + kTileW > a.subpixel_w || ty + kTileH > a.subpixel_h) {
                ok = false;
                break;
            }
            // Verify zero overlap with any prior tile, then mark sentinel byte (R8_UNORM default).
            for (uint32_t row = 0u; row < kTileH && ok; ++row) {
                uint8_t* dst = a.subpixel_pixels + size_t(ty + row) * a.subpixel_w + tx;
                for (uint32_t col = 0u; col < kTileW; ++col) {
                    if (dst[col] != 0u) {
                        ok = false;
                        break;
                    }
                    dst[col] = 0xA5u;
                }
            }
            if (!ok) break;
            if (a.subpixel_w == 512u && a.subpixel_h == 512u) saw_512x512 = true;
            else if (a.subpixel_w == 512u && a.subpixel_h == 1024u) saw_512x1024 = true;
            else if (a.subpixel_w == 1024u && a.subpixel_h == 1024u) saw_1024x1024 = true;
            else if (a.subpixel_w == 1024u && a.subpixel_h == 2048u) saw_1024x2048 = true;
            else if (a.subpixel_w == 2048u && a.subpixel_h == 2048u) {
                saw_2048x2048 = true;
                break;
            }
        }
        const bool gc_flagged = a.hinted_gc_pending;
        const uint32_t prev_epoch = a.uv_epoch;
        // Verify real multi-frame begin_frame triggers GC automatically even when previous frame had prims.
        ctx->prim_count = 32u;
        Context* prev_ctx3 = current_context();
        begin_frame(ctx, {.viewport_w = 200, .viewport_h = 100});
        const bool gc_reclaimed = gc_flagged && !a.hinted_gc_pending && a.subpixel_pixels == nullptr &&
                                  a.subpixel_w == 0u && a.subpixel_h == 0u && a.uv_epoch == prev_epoch + 1u;
        end_frame(ctx);
        // Verify mid-frame set_lcd_subpixel_text defers format switch until next begin_frame without corrupting in-frame prims.
        begin_frame(ctx, {.viewport_w = 200, .viewport_h = 100});
        text(str_lit("Deferred LCD toggle"), {.color = Color::white(), .font_size_px = 14.0f});
        set_lcd_subpixel_text(ctx, true);
        const bool deferred_mid = a.lcd_subpixel_text && a.subpixel_is_r8 && a.hinted_gc_pending;
        end_frame(ctx);
        const bool deferred_ok = deferred_mid && a.subpixel_is_r8 && a.subpixel_pixels != nullptr && a.hinted_gc_pending;
        begin_frame(ctx, {.viewport_w = 200, .viewport_h = 100});
        const bool switched_next_frame = a.lcd_subpixel_text && !a.subpixel_is_r8 && !a.hinted_gc_pending && a.subpixel_pixels == nullptr;
        end_frame(ctx);
        destroy_context(ctx);
        set_current_context(prev_ctx3);
        if (!ok || !saw_512x512 || !saw_512x1024 || !saw_1024x1024 || !saw_1024x2048 || !saw_2048x2048 ||
            !gc_reclaimed || !deferred_ok || !switched_next_frame)
        {
            std::fprintf(stderr, "atlas test3 failed: ok=%d 512=%d 512x1024=%d 1024=%d 1024x2048=%d 2048=%d gc=%d def=%d sw=%d\n",
                         int(ok), int(saw_512x512), int(saw_512x1024), int(saw_1024x1024), int(saw_1024x2048), int(saw_2048x2048),
                         int(gc_reclaimed), int(deferred_ok), int(switched_next_frame));
            return false;
        }
    }

    // 4. True LRU hinted atlas shelf reclamation, burst hot-glyph compaction, and 1024-entry ShapeCache.
    {
        Context* ctx = create_context({.headless = true});
        if (!ctx) return false;
        Context* prev_ctx4 = current_context();
        // Initialize headless active_ui once so frame_index tracking matches real frames.
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200});
        end_frame(ctx);
        auto& a = ctx->atlas;
        auto insert_synthetic = [&](uint64_t key, uint32_t frame, uint8_t sentinel) noexcept -> bool {
            ctx->active_ui->frame_index = frame;
            if (!a.hinted_cap || (a.hinted_count + 1u) * 4u > a.hinted_cap * 3u) {
                if (!hinted_rehash(&a)) return false;
            }
            uint32_t tx = 0u, ty = 0u;
            uint16_t si = UINT16_MAX;
            if (!ensure_subpixel_atlas(ctx, 24u, 24u, &tx, &ty, &si)) return false;
            for (uint32_t r = 0u; r < 24u; ++r) {
                std::memset(a.subpixel_pixels + size_t(ty + r) * a.subpixel_w + tx, sentinel, 24u);
            }
            uint32_t idx = uint32_t(hash_u64(key)) & (a.hinted_cap - 1u);
            while (a.hinted_glyphs[idx].key) idx = (idx + 1u) & (a.hinted_cap - 1u);
            EmojiBitmapEntry e{};
            e.key = key;
            e.tile_x = tx;
            e.tile_y = ty;
            e.width_px = 24u;
            e.height_px = 24u;
            e.last_used_frame = frame;
            e.shelf_idx = si;
            e.has_bitmap = true;
            a.hinted_glyphs[idx] = e;
            ++a.hinted_count;
            return true;
        };
        auto find_synthetic = [&](uint64_t key) noexcept -> const EmojiBitmapEntry* {
            if (!a.hinted_glyphs || !a.hinted_cap) return nullptr;
            uint32_t idx = uint32_t(hash_u64(key)) & (a.hinted_cap - 1u);
            while (a.hinted_glyphs[idx].key) {
                if (a.hinted_glyphs[idx].key == key) return &a.hinted_glyphs[idx];
                idx = (idx + 1u) & (a.hinted_cap - 1u);
            }
            return nullptr;
        };

        bool ok = true;
        // Fill steady-state 2048x2048 R8 atlas with cold glyphs (frames 1..5), then hot glyphs (frame 200).
        for (uint32_t i = 0u; i < 7000u; ++i) {
            if (!insert_synthetic(0x0100000000000000ULL | uint64_t(i + 1u), 1u + (i / 1000u), 0x33u)) {
                ok = false;
                break;
            }
            if (a.subpixel_w == 2048u && a.subpixel_h == 2048u && a.subpixel_shelf_y >= 1800u) break;
        }
        constexpr uint32_t kHotCount = 16u;
        uint32_t hot_x[kHotCount] = {};
        uint32_t hot_y[kHotCount] = {};
        for (uint32_t i = 0u; i < kHotCount && ok; ++i) {
            const uint64_t hk = 0x0200000000000000ULL | uint64_t(i + 1u);
            ok &= insert_synthetic(hk, 200u, 0x7Au);
            if (const auto* e = find_synthetic(hk)) {
                hot_x[i] = e->tile_x;
                hot_y[i] = e->tile_y;
            } else {
                ok = false;
            }
        }
        const uint32_t before_gc_count = a.hinted_count;
        a.hinted_gc_pending = true;
        ctx->active_ui->frame_index = 200u;
        maybe_gc_hinted_atlas(ctx);
        // Steady-state LRU must keep 2048x2048 alive, evict cold shelves (>= 120 frames old), and keep hot glyphs untouched in place.
        const bool steady_dim_ok = (a.subpixel_pixels != nullptr && a.subpixel_w == 2048u && a.subpixel_h == 2048u);
        const bool steady_cnt_ok = (a.hinted_count < before_gc_count && a.hinted_count >= kHotCount);
        bool steady_hot_ok = true;
        for (uint32_t i = 0u; i < kHotCount; ++i) {
            const auto* e = find_synthetic(0x0200000000000000ULL | uint64_t(i + 1u));
            steady_hot_ok &= (e != nullptr && e->tile_x == hot_x[i] && e->tile_y == hot_y[i] &&
                              a.subpixel_pixels && a.subpixel_pixels[size_t(e->tile_y) * a.subpixel_w + e->tile_x] == 0x7Au);
        }
        // New allocations reuse reclaimed shelves without bursting to 4096x2048.
        bool reuse_ok = true;
        for (uint32_t i = 0u; i < 64u && reuse_ok; ++i) {
            reuse_ok &= insert_synthetic(0x0300000000000000ULL | uint64_t(i + 1u), 201u, 0x55u);
        }
        reuse_ok &= (a.subpixel_w == 2048u && a.subpixel_h == 2048u);

        // Now force burst to 4096x2048, verify next-frame GC does NOT thrash-shrink while hot, then verify shrink-back after 120 cold frames.
        for (uint32_t i = 0u; i < 8000u && ok && a.subpixel_w < 4096u; ++i) {
            ok &= insert_synthetic(0x0400000000000000ULL | uint64_t(i + 1u), 205u, 0x44u);
        }
        const bool burst_reached = (a.subpixel_w == 4096u && a.subpixel_h == 2048u && a.hinted_gc_pending);
        ctx->active_ui->frame_index = 206u;
        maybe_gc_hinted_atlas(ctx);
        const bool no_next_frame_thrash = (a.subpixel_w == 4096u && a.subpixel_h == 2048u);
        for (uint32_t i = 0u; i < kHotCount && ok; ++i) {
            ok &= insert_synthetic(0x0500000000000000ULL | uint64_t(i + 1u), 400u, 0xC3u);
        }
        const uint32_t burst_count = a.hinted_count;
        ctx->active_ui->frame_index = 400u;
        maybe_gc_hinted_atlas(ctx);
        const bool compact_dim_ok = no_next_frame_thrash && (a.subpixel_pixels != nullptr && a.subpixel_w == 2048u && a.subpixel_h == 2048u && !a.hinted_gc_pending);
        const bool compact_cnt_ok = (a.hinted_count < burst_count && a.hinted_count >= kHotCount);
        bool compact_hot_ok = true;
        for (uint32_t i = 0u; i < kHotCount; ++i) {
            const auto* e = find_synthetic(0x0500000000000000ULL | uint64_t(i + 1u));
            compact_hot_ok &= (e != nullptr && e->tile_x + 24u <= 2048u && e->tile_y + 24u <= 2048u &&
                               a.subpixel_pixels && a.subpixel_pixels[size_t(e->tile_y) * a.subpixel_w + e->tile_x] == 0xC3u);
        }

        static_assert(Context::ShapeCache::kEntryCap >= 1024u, "ShapeCache bank must support high-density frames");
        constexpr char kNonAsciiShapeCacheSampleFmt[] = "cell_%04u_\xC3\xA9";
        bool shape_ok = true;
        for (int pass = 0; pass < 2 && shape_ok; ++pass) {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 200});
            for (uint32_t i = 0u; i < 1500u && shape_ok; ++i) {
                char buf[32];
                const int len = std::snprintf(buf, sizeof(buf), kNonAsciiShapeCacheSampleFmt, i);
                const Vec2 sz = measure_text(Str{buf, static_cast<uint32_t>(len)}, kFontSans, 13.0f);
                shape_ok &= (sz.x > 0.0f);
            }
            end_frame(ctx);
        }
        const uint32_t sc_entries = ctx->shape_cache.initialized ? ctx->shape_cache.banks[ctx->shape_cache.active_bank].entry_count : 0u;
        const uint32_t sc_cap = ctx->shape_cache.initialized ? ctx->shape_cache.banks[ctx->shape_cache.active_bank].entry_cap : 0u;
        shape_ok &= (sc_cap >= 2048u && sc_entries >= 1450u);
        ok &= steady_dim_ok && steady_cnt_ok && steady_hot_ok && reuse_ok &&
              burst_reached && compact_dim_ok && compact_cnt_ok && compact_hot_ok && shape_ok;
        if (!ok) {
            std::fprintf(stderr, "atlas test4 failed: sdim=%d scnt=%d shot=%d reuse=%d brea=%d cdim=%d ccnt=%d chot=%d shape=%d(n=%u)\n",
                         int(steady_dim_ok), int(steady_cnt_ok), int(steady_hot_ok), int(reuse_ok),
                         int(burst_reached), int(compact_dim_ok), int(compact_cnt_ok), int(compact_hot_ok),
                         int(shape_ok), sc_entries);
        }
        destroy_context(ctx);
        set_current_context(prev_ctx4);
        if (!ok) return false;
    }

    return true;
}


bool verify_mobile_text_properties(const Context* ctx, TextInputKind kind, TextCapitalization capitalization,
    bool autocorrect, bool multiline) noexcept {
    const auto& ui = *ctx->active_ui;
    return ui.ime_focused_id != 0u && ui.ime_properties == TextInputProperties{kind, capitalization, autocorrect, multiline};
}

} // namespace etch
