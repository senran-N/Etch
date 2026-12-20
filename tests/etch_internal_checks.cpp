// Internal engine invariant checks compiled ONLY into etch_tests (zero test code in production etch.lib).

#include "etch_internal.h"
#include "etch_surface_schedule.h"
#include <etch/etch_c.h>
#if defined(_WIN32)
#include <shellapi.h>
#include <imm.h>
#endif

namespace etch {
// Exercise the real publication, trim and release paths. The query's visit/clock
// policies count work without adding instrumentation to the production kernel.
bool verify_shader_surface_schedule(const ShaderSurfaceCreateDesc& code) noexcept {
    auto* ctx=create_context({.headless=true,.respect_reduced_motion=false});
    if (!ctx) return false;
    bool ok=true;
    const auto expect=[&](bool passed,const char* what) {
        if (!passed) { ok=false; std::fprintf(stderr,"surface scheduling: %s\n",what); }
    };
    uint64_t now=1000;
    const auto poll=[&](int input,int output,uint32_t visits,uint32_t clocks,const char* what,
                        SDL_Window* w=nullptr,bool all=true) {
        uint32_t v=0,c=0;
        const int d=surface_deadline_query(ctx,w,all,input,[&](uint32_t) {++v;},
            [&]() {++c;return SurfaceClock{now,1000.0};});
        if(d!=output||v!=visits||c!=clocks) std::fprintf(stderr,"  %s: timeout %d, visits %u, clocks %u\n",what,d,v,c);
        expect(d==output&&v==visits&&c==clocks,what);
    };
    poll(77,77,0,0,"empty context bypass");
    // Check the high bit and all 64 candidates using real slot layout with a
    // controlled clock. The independent integration section below uses public APIs.
    begin_frame(ctx,{.viewport_w=16,.viewport_h=16});end_frame(ctx);
    auto* ui=ctx->headless_ui;
    for(uint32_t i=0;i<64;++i) {
        auto& slot=ctx->shader_surfaces[i];slot.seen_frame=ui->frame_index;
        slot.initialized=true;slot.max_fps=2.f;slot.last_render_tick=1000;
    }
    ctx->shader_schedule={UINT64_MAX,0};
    poll(-1,-1,0,0,"64 disabled continuous surfaces bypass");
    ctx->shader_schedule={0,UINT64_MAX};
    poll(70,70,0,0,"64 enabled static surfaces bypass");
    ctx->shader_schedule={UINT64_MAX,UINT64_MAX};
    poll(-1,500,64,1,"64 eligible slots share one clock sample");
    ctx->shader_schedule.enabled=ShaderSurfaceSchedule::bit(63);
    poll(-1,500,1,1,"high slot visited on its own");
    --ctx->shader_surfaces[63].seen_frame;poll(42,42,1,0,"stale owner frame never reads the clock");
    ++ctx->shader_surfaces[63].seen_frame;ctx->shader_surfaces[63].initialized=false;
    poll(42,0,1,0,"uninitialized eligible surface is due immediately");
    ctx->shader_surfaces[63].initialized=true;ctx->shader_surfaces[63].max_fps=3.f;
    poll(-1,334,1,1,"fractional deadline rounds up");
    now=1501;poll(55,0,1,1,"overdue");
    ctx->reduced_motion=true;poll(55,55,0,0,"reduced motion");ctx->reduced_motion=false;
    set_time_scale(ctx,0);poll(55,55,0,0,"paused");set_time_scale(ctx,1);
    for(auto& slot:ctx->shader_surfaces) slot={};
    ctx->shader_schedule={};

    auto tick=code;tick.continuous_time=true;tick.max_fps=2.f;
    // The caller can release its shader bytes/entrypoint at registration return.
    // A later GPU trim must recover using only this slot's owned backing.
    void* caller_data[3]={};ShaderSurfaceCode* variants[]={&tick.spirv,&tick.dxil,&tick.msl};
    char caller_entry[]="ps_main";
    for(uint32_t i=0;i<3;++i) {
        auto& v=*variants[i];
        if(!v.data || !v.size)continue;
        caller_data[i]=std::malloc(v.size);
        if(caller_data[i]) {std::memcpy(caller_data[i],v.data,v.size); v.data=caller_data[i];v.entrypoint=caller_entry;}
        else expect(false,"allocate caller test data");
    }
    const auto id=create_shader_surface(ctx,tick),stat=create_shader_surface(ctx,code);
    caller_entry[0]='x';
    for(uint32_t i=0;i<3;++i) if(caller_data[i]) {
        std::memset(caller_data[i],0,variants[i]->size);std::free(caller_data[i]);
    }
    expect(id&&stat,"create continuous and static");
    if (!id || !stat) { destroy_context(ctx);set_current_context(nullptr);return false; }
    poll(60,60,0,0,"unevaluated slots are not scheduled");
    const auto draw=[&](bool enabled) {
        begin_frame(ctx,{.viewport_w=16,.viewport_h=16});
        const auto* tex=eval_shader_surface(ctx,id,{.width=8,.height=8,.enabled=enabled});
        expect((tex!=nullptr)==enabled,"publish enabled policy");
        const auto* same=eval_shader_surface(ctx,id,{.width=8,.height=8,.enabled=!enabled});
        expect(same==tex,"same-frame evaluation cannot override publication");
        expect(eval_shader_surface(ctx,stat,{.width=8,.height=8})!=nullptr,"static surface");
        end_frame(ctx);
    };
    draw(false);poll(40,40,0,0,"disabled plus static");
    draw(true);poll(40,0,1,0,"enable schedules first draw");
    draw(false);poll(40,40,0,0,"disable removes last deadline");
    draw(true);release_shader_surface_gpu_resources(ctx);poll(40,40,0,0,"GPU trim invalidates publication");
    expect(ctx->shader_surfaces[(id&0xffffu)-1u].backing!=nullptr,"trim retains slot-owned CPU source");
    draw(true);poll(40,0,1,0,"restore after resource trim");
    detach_shader_surface_window(ctx,nullptr);poll(40,40,0,0,"owner detach removes deadline");
    SDL_Window* hidden=SDL_CreateWindow("Etch surface clock",64,64,SDL_WINDOW_HIDDEN);
    expect(hidden!=nullptr,"private hidden window");
    if (hidden) {
        begin_window_frame(ctx,hidden,1.f/60.f);
        expect(frame_in_progress(ctx) && eval_shader_surface(ctx,id,{.width=8,.height=8}),"bind to private window");
        end_window_frame(ctx);
#if defined(_WIN32)
        if (std::strcmp(gpu_driver_name(ctx), "vulkan") == 0) {
            const auto* slot = find_claimed_slot(ctx, hidden);
            expect(slot && !slot->swapchain_claimed, "hidden layout should not allocate a Vulkan swapchain");
        }
#endif
        poll(40,40,1,0,"hidden owner cannot schedule global wakeups");
        poll(40,40,1,0,"other window cannot schedule this surface",nullptr,false);
        begin_frame(ctx,{.viewport_w=16,.viewport_h=16});
        expect(!eval_shader_surface(ctx,id,{}),"other window cannot claim the bound surface");
        end_frame(ctx);
        release_window(ctx,hidden);SDL_DestroyWindow(hidden);
        poll(40,40,0,0,"release_window removes scheduling membership");
    }
    draw(true);poll(40,0,1,0,"reattach restores deadline");
    destroy_shader_surface(ctx,id);poll(40,40,0,0,"destroy last clock source");
    const auto replacement=create_shader_surface(ctx,code);
    expect(replacement&&replacement!=id,"slot reuse advances generation");
    destroy_shader_surface(ctx,id);
    begin_frame(ctx,{.viewport_w=16,.viewport_h=16});
    expect(!eval_shader_surface(ctx,id,{}) && eval_shader_surface(ctx,replacement,{}),"stale handle cannot claim replacement");
    end_frame(ctx);poll(40,40,0,0,"static reuse does not inherit continuous bit");
    destroy_shader_surface(ctx,replacement);destroy_shader_surface(ctx,stat);
    destroy_context(ctx);set_current_context(nullptr);return ok;
}


bool verify_grapheme_conformance() noexcept {
    struct Case { Str text; const char* boundaries; };
    static constexpr Case cases[] = {
#include "data/grapheme_break_17.inc"
    };
    for (uint32_t i = 0; i < ETCH_COUNTOF(cases); ++i) {
        const auto [text, boundaries] = cases[i];
        uint32_t last = 0u;
        for (uint32_t next = 1u; next <= text.length; ++next) {
            if (boundaries[next] != '|') continue;
            const uint32_t forward = utf8_next_grapheme(text.chars, text.length, last);
            if (forward != next) {
                std::fprintf(stderr, "GraphemeBreakTest case %u: next from %u should be %u, got %u\n",
                             i + 1u, last, next, forward);
                return false;
            }
            // A programmatically positioned caret can be on a scalar inside the cluster.
            for (uint32_t pos = last; pos < next;) {
                if (utf8_next_grapheme(text.chars, text.length, pos) != next) {
                    std::fprintf(stderr, "GraphemeBreakTest case %u: incorrect next from interior byte %u\n", i + 1u, pos);
                    return false;
                }
                pos = utf8_next_boundary(text.chars, text.length, pos);
                const uint32_t snap = utf8_grapheme_start_at(text.chars, text.length, pos);
                if (snap != (pos == next ? next : last)) {
                    std::fprintf(stderr, "GraphemeBreakTest case %u: invalid caret from byte %u: %u\n", i + 1u, pos, snap);
                    return false;
                }
                const uint32_t backward = utf8_prev_grapheme(text.chars, text.length, pos);
                if (backward != last) {
                    std::fprintf(stderr, "GraphemeBreakTest case %u: prev from %u should be %u, got %u\n",
                                 i + 1u, pos, last, backward);
                    return false;
                }
            }
            last = next;
        }
    }
    return true;
}

bool verify_mobile_trim_and_slug_gpu() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    bool ok = true;
    const auto check = [&](bool pass, const char* message) {
        if (!pass) std::fprintf(stderr, "mobile_core: %s\n", message);
        ok &= pass;
    };

    const auto device_only = [&]() {
        return gpu_status(ctx) == GpuStatus::Ready && !ctx->prim_gpu_buf && !ctx->prim_transfer_buf &&
               !ctx->prim_depth_gpu_buf && !ctx->atlas.gpu_tex && !ctx->surface_fallback_tex;
    };
    check(gpu_device(ctx) && device_only(), "device access skips frame allocations");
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
    check(ctx->prim_transfer_buf && ctx->prim_gpu_buf && ctx->atlas.gpu_tex, "draw allocated frame resources");
    check(!ctx->surface_fallback_tex, "ordinary draws do not upload a shader surface fallback");
    process_event(ctx, low_memory);
    check(ctx->prim_transfer_buf == nullptr && ctx->prim_tbuf_cap == 0u, "trim releases idle upload buffer");
    draw();
    end_frame(ctx);
    check(render_headless_pixels(ctx, read), "render after trimming");
    check(recreate_gpu_device(ctx) && device_only(), "reset releases frame resources");
    draw();
    end_frame(ctx);
    check(render_headless_pixels(ctx, read), "render after device reset");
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

namespace {
struct PropRng {
    uint64_t state;
    uint64_t next() noexcept {
        uint64_t x = state;
        x ^= x >> 12u;
        x ^= x << 25u;
        x ^= x >> 27u;
        state = x;
        return x * 0x2545F4914F6CDD1DULL;
    }
    uint32_t u32(uint32_t bound) noexcept {
        return bound ? static_cast<uint32_t>(next() % bound) : 0u;
    }
};
} // namespace

bool verify_vlist_splice_and_fenwick_property() noexcept {
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    WindowUiState* ui = ensure_headless_ui(ctx);
    if (!ui) {
        destroy_context(ctx);
        set_current_context(restore);
        return false;
    }

    bool ok = true;
    const auto fail = [&](const char* msg, uint32_t a = 0u, uint32_t b = 0u) noexcept {
        std::fprintf(stderr, "vlist_splice_property FAILED: %s (a=%u b=%u)\n", msg, a, b);
        ok = false;
    };

    // 1. Minimal formal counterexample: chunk 0 materialized (row 1 = 101px), chunk 1 unmaterialized,
    //    splice line 0 (old_span=1 -> new_span=256) shifts old row 1 into new chunk 1 (row 256).
    {
        constexpr uint32_t kListId = id("prop_vlist_minimal_cex");
        constexpr float kDefH = 20.0f;
        VarVirtualListCache* vc = editor_vlist_prepare(ui, kListId, 300u, kDefH, nullptr, nullptr);
        if (!vc) {
            fail("prepare minimal cex failed");
        } else {
            vlist_set_row_height_direct(vc, 1u, 101.0f);
            if (!editor_vlist_splice(vc, 0u, 1u, 256u)) {
                fail("minimal splice returned false");
            } else {
                const float got = editor_vlist_current_height(vc, 256u);
                if (std::fabs(got - 101.0f) > 0.01f) {
                    std::fprintf(stderr, "vlist_splice_property minimal CEX caught: row 256 expected 101.0 got %.2f\n",
                                 static_cast<double>(got));
                    ok = false;
                }
            }
        }
    }

    // 2. Randomized differential test against flat reference array across sparse chunks and splices.
    if (ok) {
        constexpr uint32_t kListId = id("prop_vlist_diff");
        constexpr float kDefH = 18.0f;
        constexpr uint32_t kMaxRows = 4096u;
        auto* ref = static_cast<float*>(std::malloc(kMaxRows * sizeof(float)));
        auto* tmp = static_cast<float*>(std::malloc(kMaxRows * sizeof(float)));
        if (!ref || !tmp) {
            std::free(ref);
            std::free(tmp);
            destroy_context(ctx);
            set_current_context(restore);
            return false;
        }
        uint32_t ref_count = 600u;
        for (uint32_t i = 0u; i < ref_count; ++i) ref[i] = kDefH;
        VarVirtualListCache* vc = editor_vlist_prepare(ui, kListId, ref_count, kDefH, nullptr, nullptr);
        if (!vc) fail("random splice prepare failed", 0u, ref_count);
        PropRng rng{0x9E3779B97F4A7C15ULL};
        for (uint32_t step = 0u; step < 80u && ok && vc; ++step) {
            const uint32_t op = rng.u32(10u);
            if (op < 6u) {
                // Direct height update on sparse chunks (leaves some chunks intentionally unmaterialized).
                const uint32_t row = rng.u32(ref_count);
                const float h = 12.0f + static_cast<float>(rng.u32(180u));
                vlist_set_row_height_direct(vc, row, h);
                ref[row] = h;
            } else {
                const uint32_t edit_line = rng.u32(ref_count);
                const uint32_t max_old = std::min<uint32_t>(ref_count - edit_line, 320u);
                const uint32_t old_span = 1u + rng.u32(max_old);
                uint32_t new_span = 1u + rng.u32(320u);
                if (ref_count - old_span + new_span > kMaxRows) {
                    new_span = 1u;
                }
                if (!editor_vlist_splice(vc, edit_line, old_span, new_span)) {
                    fail("random splice failed", step, edit_line);
                    break;
                }
                const uint32_t new_count = ref_count - old_span + new_span;
                for (uint32_t i = 0u; i < edit_line; ++i) tmp[i] = ref[i];
                for (uint32_t i = 0u; i < new_span; ++i) tmp[edit_line + i] = kDefH;
                for (uint32_t i = edit_line + old_span; i < ref_count; ++i) {
                    tmp[i - old_span + new_span] = ref[i];
                }
                std::memcpy(ref, tmp, size_t(new_count) * sizeof(float));
                ref_count = new_count;
            }

            if (vc->item_count != ref_count) {
                fail("item_count mismatch", vc->item_count, ref_count);
                break;
            }
            double prefix = 0.0;
            for (uint32_t r = 0u; r < ref_count && ok; ++r) {
                const float got_h = editor_vlist_current_height(vc, r);
                if (std::fabs(got_h - ref[r]) > 0.02f) {
                    std::fprintf(stderr, "vlist_splice_property height mismatch step=%u row=%u got=%.2f want=%.2f\n",
                                 step, r, static_cast<double>(got_h), static_cast<double>(ref[r]));
                    ok = false;
                    break;
                }
                if ((r % 37u) == 0u || r + 1u == ref_count) {
                    const double got_top = editor_vlist_current_row_top(vc, r);
                    if (std::fabs(got_top - prefix) > 0.25) {
                        std::fprintf(stderr, "vlist_splice_property top mismatch step=%u row=%u got=%.2f want=%.2f\n",
                                     step, r, got_top, prefix);
                        ok = false;
                        break;
                    }
                    const uint32_t found = editor_vlist_find_first_at_y(vc, prefix + 0.5);
                    if (found != r) {
                        std::fprintf(stderr, "vlist_splice_property find_first mismatch step=%u row=%u got=%u\n",
                                     step, r, found);
                        ok = false;
                        break;
                    }
                }
                prefix += static_cast<double>(ref[r]);
            }
            if (ok && std::fabs(vc->total_stride_sum - prefix) > 0.5) {
                fail("total_stride_sum drift", step, ref_count);
            }
        }
        std::free(ref);
        std::free(tmp);
    }

    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

bool verify_text_chunks_avl_rope_property() noexcept {
    TextChunkStore* store = text_chunks_create();
    if (!store) return false;
    constexpr uint32_t kRefCap = 256u * 1024u;
    auto* ref = static_cast<char*>(std::malloc(kRefCap));
    auto* copy_buf = static_cast<char*>(std::malloc(kRefCap));
    auto* ins_buf = static_cast<char*>(std::malloc(16u * 1024u));
    if (!ref || !copy_buf || !ins_buf) {
        std::free(ref);
        std::free(copy_buf);
        std::free(ins_buf);
        text_chunks_destroy(store);
        return false;
    }

    uint32_t ref_len = 0u;
    PropRng rng{0xD1B54A32D192ED03ULL};
    bool ok = true;
    TextChunkNode* saved_snap = nullptr;
    uint32_t saved_snap_len = 0u;
    uint64_t saved_snap_hash = 0u;

    const auto hash_bytes = [](const char* p, uint32_t n) noexcept -> uint64_t {
        uint64_t h = 14695981039346656037ULL;
        for (uint32_t i = 0u; i < n; ++i) {
            h ^= static_cast<uint8_t>(p[i]);
            h *= 1099511628211ULL;
        }
        return h;
    };

    // Seed multi-chunk initial content (>12KB with mixed ASCII, UTF-8, and newlines).
    {
        uint32_t pos = 0u;
        for (uint32_t i = 0u; i < 420u; ++i) {
            const int n = std::snprintf(ref + pos, kRefCap - pos, "line_%04u_\xE4\xB8\xAD\xE6\x96\x87_abc\n", i);
            if (n > 0) pos += static_cast<uint32_t>(n);
        }
        ref_len = pos;
        TextChunkNode* owned = text_chunks_acquire(store);
        ok &= text_chunks_replace(store, owned, 0u, 0u, Str{ref, ref_len});
        text_chunks_commit(store, owned);
    }

    for (uint32_t step = 0u; step < 300u && ok; ++step) {
        const uint32_t a = ref_len ? rng.u32(ref_len + 1u) : 0u;
        const uint32_t b = ref_len ? rng.u32(ref_len + 1u) : 0u;
        const uint32_t first = a < b ? a : b;
        uint32_t end = a < b ? b : a;
        if (end - first > 4096u) end = first + rng.u32(4096u);

        uint32_t ins_len = 0u;
        const uint32_t mode = rng.u32(6u);
        if (mode == 0u) {
            ins_len = 0u; // pure delete
        } else if (mode == 1u) {
            ins_len = end - first; // equal-length replace
        } else if (mode == 2u) {
            ins_len = 5000u + rng.u32(4500u); // multi-chunk insert (> kTextChunkBytes)
        } else {
            ins_len = 1u + rng.u32(128u);
        }
        if (ref_len - (end - first) + ins_len >= kRefCap) ins_len = 0u;

        static constexpr char kAlphabet[] = "abcdef012345\n\nXYZ ";
        for (uint32_t i = 0u; i < ins_len; ++i) {
            ins_buf[i] = kAlphabet[rng.u32(sizeof(kAlphabet) - 1u)];
        }

        if (step == 50u) {
            saved_snap = text_chunks_acquire(store);
            saved_snap_len = ref_len;
            saved_snap_hash = hash_bytes(ref, ref_len);
        }

        TextChunkNode* owned = text_chunks_acquire(store);
        if (!text_chunks_replace(store, owned, first, end, Str{ins_buf, ins_len})) {
            text_chunks_release(store, owned);
            std::fprintf(stderr, "text_chunks_avl_rope_property replace failed step=%u\n", step);
            ok = false;
            break;
        }
        text_chunks_commit(store, owned);

        const uint32_t tail_len = ref_len - end;
        std::memmove(ref + first + ins_len, ref + end, tail_len);
        if (ins_len) std::memcpy(ref + first, ins_buf, ins_len);
        ref_len = first + ins_len + tail_len;

        if (text_chunks_size(store) != ref_len) {
            std::fprintf(stderr, "text_chunks size mismatch step=%u got=%u want=%u\n",
                         step, text_chunks_size(store), ref_len);
            ok = false;
            break;
        }

        uint32_t want_breaks = 0u;
        for (uint32_t i = 0u; i < ref_len; ++i) want_breaks += (ref[i] == '\n');
        if (text_chunks_breaks(store) != want_breaks) {
            std::fprintf(stderr, "text_chunks breaks mismatch step=%u got=%u want=%u\n",
                         step, text_chunks_breaks(store), want_breaks);
            ok = false;
            break;
        }

        if ((step % 10u) == 0u || step + 1u == 300u) {
            if (ref_len) text_chunks_copy(store, 0u, ref_len, copy_buf);
            if (ref_len && std::memcmp(copy_buf, ref, ref_len) != 0) {
                std::fprintf(stderr, "text_chunks byte divergence at step=%u\n", step);
                ok = false;
                break;
            }
            // Exercise line_start across distant jumps to trigger lazy flat line index build too.
            uint32_t line_idx = 0u;
            uint32_t expected_start = 0u;
            for (uint32_t pos = 0u; pos <= ref_len && ok; ++pos) {
                if (pos == 0u || ref[pos - 1u] == '\n') {
                    expected_start = pos;
                    if (line_idx <= want_breaks && ((line_idx % 17u) == 0u || line_idx == want_breaks)) {
                        const uint32_t got_start = text_chunks_line_start(store, line_idx);
                        if (got_start != expected_start) {
                            std::fprintf(stderr, "text_chunks line_start mismatch step=%u line=%u got=%u want=%u\n",
                                         step, line_idx, got_start, expected_start);
                            ok = false;
                            break;
                        }
                        const uint32_t got_line = text_chunks_line_at(store, expected_start);
                        if (got_line != line_idx) {
                            std::fprintf(stderr, "text_chunks line_at mismatch step=%u pos=%u got=%u want=%u\n",
                                         step, expected_start, got_line, line_idx);
                            ok = false;
                            break;
                        }
                    }
                    ++line_idx;
                }
            }
        }
    }

    // Verify retained snapshot was never mutated by subsequent edits (persistent rope immutability).
    if (saved_snap) {
        if (ok) {
            text_chunks_commit(store, saved_snap);
            saved_snap = nullptr;
            if (text_chunks_size(store) != saved_snap_len) {
                std::fprintf(stderr, "text_chunks snapshot length mutated\n");
                ok = false;
            } else {
                if (saved_snap_len) text_chunks_copy(store, 0u, saved_snap_len, copy_buf);
                if (hash_bytes(copy_buf, saved_snap_len) != saved_snap_hash) {
                    std::fprintf(stderr, "text_chunks snapshot bytes mutated\n");
                    ok = false;
                }
            }
        }
        if (saved_snap) text_chunks_release(store, saved_snap);
    }

    std::free(ref);
    std::free(copy_buf);
    std::free(ins_buf);
    text_chunks_destroy(store);
    return ok;
}

bool verify_statemap_lifecycle_property() noexcept {
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    WindowUiState* ui = ensure_headless_ui(ctx);
    if (!ui) {
        destroy_context(ctx);
        set_current_context(restore);
        return false;
    }

    bool ok = true;
    const auto verify_invariants = [&](const char* tag) noexcept {
        const StateMap& m = ui->states;
        if (!m.entries || m.capacity == 0u || (m.capacity & (m.capacity - 1u)) != 0u) {
            std::fprintf(stderr, "statemap invariant (%s): invalid table cap=%u\n", tag, m.capacity);
            ok = false;
            return;
        }
        const uint64_t* seen = StateMap::seen_storage(m.entries, m.capacity);
        uint32_t live = 0u;
        for (uint32_t i = 0u; i < m.capacity; ++i) {
            const WidgetState& ws = m.entries[i];
            const bool bit = (seen[i / 64u] & (uint64_t{1} << (i % 64u))) != 0u;
            const bool want = (ws.key != 0u && ws.last_seen_frame == ui->frame_index);
            if (bit != want) {
                std::fprintf(stderr, "statemap invariant (%s): seen_storage mismatch idx=%u key=%u last=%u frame=%u bit=%d\n",
                             tag, i, ws.key, ws.last_seen_frame, ui->frame_index, int(bit));
                ok = false;
                return;
            }
            if (ws.key != 0u) {
                ++live;
                if (state_map_find(&ui->states, ws.key) != &ws) {
                    std::fprintf(stderr, "statemap invariant (%s): key=%u unreachable via linear probe\n", tag, ws.key);
                    ok = false;
                    return;
                }
            }
        }
        if (live != m.count || live >= m.capacity) {
            std::fprintf(stderr, "statemap invariant (%s): count mismatch live=%u count=%u cap=%u\n",
                         tag, live, m.count, m.capacity);
            ok = false;
        }
    };

    // Frame 1: insert 200 persistent widgets + 500 transient widgets, check seen bitmap + rehash survival.
    ui->frame_index = 1u;
    constexpr uint32_t kPersistCount = 200u;
    constexpr uint32_t kTransientCount = 500u;
    for (uint32_t i = 0u; i < kPersistCount; ++i) {
        WidgetState* ws = state_map_get_or_insert(*ui, id_index(id("sm_persist"), i));
        if (!ws) { ok = false; break; }
        ws->scroll_pos.y = static_cast<float>(i + 1u);
    }
    for (uint32_t i = 0u; i < kTransientCount && ok; ++i) {
        if (!state_map_get_or_insert(*ui, id_index(id("sm_transient"), i))) ok = false;
    }
    verify_invariants("after_frame1_rehash");

    // Advance past kStateTransientUnseenFrames (600) and prune: all 200 persistent survive, transients evicted.
    ui->frame_index = 700u;
    std::memset(StateMap::seen_storage(ui->states.entries, ui->states.capacity), 0,
                size_t(StateMap::seen_word_count(ui->states.capacity)) * sizeof(uint64_t));
    // Touch 10 persistent widgets on frame 700 before pruning.
    for (uint32_t i = 0u; i < 10u && ok; ++i) {
        state_map_get_or_insert(*ui, id_index(id("sm_persist"), i));
    }
    state_map_prune(*ui, true);
    verify_invariants("after_transient_prune");
    for (uint32_t i = 0u; i < kPersistCount && ok; ++i) {
        const WidgetState* ws = state_map_find(&ui->states, id_index(id("sm_persist"), i));
        if (!ws || ws->scroll_pos.y != static_cast<float>(i + 1u)) {
            std::fprintf(stderr, "statemap persistent widget %u lost after prune\n", i);
            ok = false;
            break;
        }
    }
    for (uint32_t i = 0u; i < kTransientCount && ok; ++i) {
        if (state_map_find(&ui->states, id_index(id("sm_transient"), i)) != nullptr) {
            std::fprintf(stderr, "statemap transient widget %u leaked past prune\n", i);
            ok = false;
            break;
        }
    }

    // Burst past kStatePersistentHighWater (16384) and verify LRU keeps pinned + newest entries and bounds total.
    if (ok) {
        const uint32_t pinned_id = id("sm_pinned_focus");
        ui->frame_index = 701u;
        std::memset(StateMap::seen_storage(ui->states.entries, ui->states.capacity), 0,
                    size_t(StateMap::seen_word_count(ui->states.capacity)) * sizeof(uint64_t));
        WidgetState* pws = state_map_get_or_insert(*ui, pinned_id);
        if (pws) pws->scroll_pos.y = 42.0f;
        ui->focus_id = pinned_id;

        for (uint32_t i = 0u; i < 17000u && ok; ++i) {
            ui->frame_index = 702u + (i / 1000u);
            if ((i % 1000u) == 0u) {
                std::memset(StateMap::seen_storage(ui->states.entries, ui->states.capacity), 0,
                            size_t(StateMap::seen_word_count(ui->states.capacity)) * sizeof(uint64_t));
            }
            WidgetState* ws = state_map_get_or_insert(*ui, id_index(id("sm_lru"), i));
            if (!ws) { ok = false; break; }
            ws->scroll_pos.y = static_cast<float>(i + 1u);
        }
        ui->frame_index = 900u;
        std::memset(StateMap::seen_storage(ui->states.entries, ui->states.capacity), 0,
                    size_t(StateMap::seen_word_count(ui->states.capacity)) * sizeof(uint64_t));
        state_map_prune(*ui, true);
        verify_invariants("after_lru_eviction");
        if (ok && ui->states.count > 12500u) {
            std::fprintf(stderr, "statemap LRU failed to evict to target: count=%u\n", ui->states.count);
            ok = false;
        }
        if (ok && state_map_find(&ui->states, pinned_id) == nullptr) {
            std::fprintf(stderr, "statemap LRU evicted pinned focus_id\n");
            ok = false;
        }
    }

    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

bool verify_hinted_reprobe_table_property() noexcept {
    FontAtlas atlas = {};
    constexpr uint32_t kCap = 8u;
    constexpr uint32_t kMask = kCap - 1u;
    atlas.hinted_glyphs = static_cast<EmojiBitmapEntry*>(std::calloc(kCap, sizeof(EmojiBitmapEntry)));
    if (!atlas.hinted_glyphs) return false;
    atlas.hinted_cap = kCap;

    auto find_key_for_bucket = [](uint16_t slot_idx, uint32_t want_bucket, uint32_t nth) noexcept -> uint64_t {
        const uint64_t base = uint64_t(slot_idx + 1u) << 36u;
        uint32_t seen = 0u;
        for (uint64_t lo = 1u; lo < 100000u; ++lo) {
            const uint64_t k = base | lo;
            if ((uint32_t(hash_u64(k)) & kMask) == want_bucket) {
                if (seen == nth) return k;
                ++seen;
            }
        }
        return 0u;
    };
    auto insert_key = [&](uint64_t k) noexcept {
        uint32_t idx = uint32_t(hash_u64(k)) & kMask;
        while (atlas.hinted_glyphs[idx].key) idx = (idx + 1u) & kMask;
        atlas.hinted_glyphs[idx].key = k;
        ++atlas.hinted_count;
    };
    auto probe_find = [&](uint64_t k) noexcept -> bool {
        uint32_t idx = uint32_t(hash_u64(k)) & kMask;
        for (uint32_t step = 0u; step < kCap; ++step) {
            const uint64_t cur = atlas.hinted_glyphs[idx].key;
            if (!cur) return false;
            if (cur == k) return true;
            idx = (idx + 1u) & kMask;
        }
        return false;
    };

    bool ok = true;
    // 1. Minimal 8-slot wrap-around reprobe counterexample:
    //    E(h=0, slot 0 -> evict), D(h=6, slot 0 -> evict), C(h=6, slot 1 -> keep), A(h=7, slot 1 -> keep).
    {
        const uint64_t key_e = find_key_for_bucket(0u, 0u, 0u);
        const uint64_t key_d = find_key_for_bucket(0u, 6u, 0u);
        const uint64_t key_c = find_key_for_bucket(1u, 6u, 0u);
        const uint64_t key_a = find_key_for_bucket(1u, 7u, 0u);
        insert_key(key_e);
        insert_key(key_d);
        insert_key(key_c);
        insert_key(key_a);
        evict_font_slot_hinted_glyphs(&atlas, 0u);
        if (!probe_find(key_c) || !probe_find(key_a) || atlas.hinted_count != 2u) {
            std::fprintf(stderr, "hinted_reprobe_table minimal CEX caught: find(C)=%d find(A)=%d count=%u\n",
                         int(probe_find(key_c)), int(probe_find(key_a)), atlas.hinted_count);
            ok = false;
        }
    }

    // 2. Randomized eviction + reprobe property test (200 trials).
    PropRng rng{0x6C62272E07BB0142ULL};
    for (uint32_t trial = 0u; trial < 200u && ok; ++trial) {
        for (uint32_t i = 0; i < kCap; ++i) atlas.hinted_glyphs[i] = EmojiBitmapEntry{};
        atlas.hinted_count = 0u;
        uint64_t kept[kCap] = {};
        uint32_t kept_count = 0u;
        const uint32_t n = 2u + rng.u32(kCap - 2u);
        for (uint32_t i = 0u; i < n; ++i) {
            const uint16_t slot_idx = static_cast<uint16_t>(rng.u32(2u));
            const uint64_t k = (uint64_t(slot_idx + 1u) << 36u) | (uint64_t(trial) * 64u + i + 1u);
            insert_key(k);
            if (slot_idx == 1u) kept[kept_count++] = k;
        }
        evict_font_slot_hinted_glyphs(&atlas, 0u);
        if (atlas.hinted_count != kept_count) {
            std::fprintf(stderr, "hinted_reprobe_table count mismatch trial=%u got=%u want=%u\n",
                         trial, atlas.hinted_count, kept_count);
            ok = false;
            break;
        }
        for (uint32_t i = 0u; i < kept_count; ++i) {
            if (!probe_find(kept[i])) {
                std::fprintf(stderr, "hinted_reprobe_table orphaned key at trial=%u item=%u\n", trial, i);
                ok = false;
                break;
            }
        }
    }

    std::free(atlas.hinted_glyphs);
    return ok;
}

bool verify_emoji_reprobe_table_property() noexcept {
    FontAtlas atlas = {};
    constexpr uint32_t kCap = 8u;
    constexpr uint32_t kMask = kCap - 1u;
    atlas.emoji_bitmaps = static_cast<EmojiBitmapEntry*>(std::calloc(kCap, sizeof(EmojiBitmapEntry)));
    if (!atlas.emoji_bitmaps) return false;
    atlas.emoji_cap = kCap;

    auto find_key_for_bucket = [](uint16_t slot_idx, uint32_t want_bucket, uint32_t nth) noexcept -> uint64_t {
        const uint64_t base = uint64_t(slot_idx + 1u) << 44u;
        uint32_t seen = 0u;
        for (uint64_t lo = 1u; lo < 100000u; ++lo) {
            const uint64_t k = base | lo;
            if ((uint32_t(hash_u64(k)) & kMask) == want_bucket) {
                if (seen == nth) return k;
                ++seen;
            }
        }
        return 0u;
    };
    auto insert_key = [&](uint64_t k) noexcept {
        uint32_t idx = uint32_t(hash_u64(k)) & kMask;
        while (atlas.emoji_bitmaps[idx].key) idx = (idx + 1u) & kMask;
        atlas.emoji_bitmaps[idx] = EmojiBitmapEntry{ .key = k, .sprite_id = kInvalidSprite };
        ++atlas.emoji_count;
    };
    auto probe_find = [&](uint64_t k) noexcept -> bool {
        uint32_t idx = uint32_t(hash_u64(k)) & kMask;
        for (uint32_t step = 0u; step < kCap; ++step) {
            const uint64_t cur = atlas.emoji_bitmaps[idx].key;
            if (!cur) return false;
            if (cur == k) return true;
            idx = (idx + 1u) & kMask;
        }
        return false;
    };

    bool ok = true;
    // 1. Direct compiled cap-8 two-pass wrap-around counterexample:
    //    E0(h=0, slot 0 -> evict), E6(h=6, slot 0 -> evict), B(h=6, slot 1 -> keep at 7), A(h=7, slot 1 -> keep at 1).
    //    A single pass leaves A at slot 0 with slot 7 empty (orphaning A); two passes place B at 6 and A at 7.
    {
        const uint64_t key_e0 = find_key_for_bucket(0u, 0u, 0u);
        const uint64_t key_e6 = find_key_for_bucket(0u, 6u, 0u);
        const uint64_t key_b  = find_key_for_bucket(1u, 6u, 0u);
        const uint64_t key_a  = find_key_for_bucket(1u, 7u, 0u);
        insert_key(key_e0);
        insert_key(key_e6);
        insert_key(key_b);
        insert_key(key_a);
        if (atlas.emoji_bitmaps[0].key != key_e0 || atlas.emoji_bitmaps[6].key != key_e6 ||
            atlas.emoji_bitmaps[7].key != key_b  || atlas.emoji_bitmaps[1].key != key_a)
        {
            std::fprintf(stderr, "emoji_reprobe_table cap-8 setup mismatch\n");
            ok = false;
        }
        evict_font_slot_emoji_bitmaps(&atlas, 0u);
        if (!probe_find(key_b) || !probe_find(key_a) || probe_find(key_e0) || probe_find(key_e6) ||
            atlas.emoji_count != 2u || atlas.emoji_bitmaps[6].key != key_b || atlas.emoji_bitmaps[7].key != key_a)
        {
            std::fprintf(stderr, "emoji_reprobe_table minimal cap-8 CEX failed: find(B)=%d find(A)=%d count=%u\n",
                         int(probe_find(key_b)), int(probe_find(key_a)), atlas.emoji_count);
            ok = false;
        }
    }

    // 2. Randomized eviction + reprobe property test (200 trials against compiled emoji_reprobe_table).
    PropRng rng{0x9E3779B97F4A7C15ULL};
    for (uint32_t trial = 0u; trial < 200u && ok; ++trial) {
        for (uint32_t i = 0; i < kCap; ++i) atlas.emoji_bitmaps[i] = EmojiBitmapEntry{};
        atlas.emoji_count = 0u;
        uint64_t kept[kCap] = {};
        uint32_t kept_count = 0u;
        const uint32_t n = 2u + rng.u32(kCap - 2u);
        for (uint32_t i = 0u; i < n; ++i) {
            const uint16_t slot_idx = static_cast<uint16_t>(rng.u32(2u));
            const uint64_t k = (uint64_t(slot_idx + 1u) << 44u) | (uint64_t(trial) * 64u + i + 1u);
            insert_key(k);
            if (slot_idx == 1u) kept[kept_count++] = k;
        }
        evict_font_slot_emoji_bitmaps(&atlas, 0u);
        if (atlas.emoji_count != kept_count) {
            std::fprintf(stderr, "emoji_reprobe_table count mismatch trial=%u got=%u want=%u\n",
                         trial, atlas.emoji_count, kept_count);
            ok = false;
            break;
        }
        for (uint32_t i = 0u; i < kept_count; ++i) {
            if (!probe_find(kept[i])) {
                std::fprintf(stderr, "emoji_reprobe_table orphaned key at trial=%u item=%u\n", trial, i);
                ok = false;
                break;
            }
        }
    }

    std::free(atlas.emoji_bitmaps);
    return ok;
}

bool verify_sprite_update_uv_epoch_property() noexcept {
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    uint8_t px16[16u * 16u * 4u];
    uint8_t px32[32u * 32u * 4u];
    std::memset(px16, 0xCC, sizeof(px16));
    std::memset(px32, 0xEE, sizeof(px32));
    const uint32_t sp = create_sprite_rgba(ctx, {.rgba_pixels = px16, .width = 16u, .height = 16u, .row_pitch_bytes = 16u * 4u});
    bool ok = (sp != kInvalidSprite);
    if (ok) {
        // Call update_sprite_rgba when ctx->prim_count == 0 (between frames / during declaration)
        // with resized dimensions that relocate the sprite in the atlas.
        const uint32_t before_epoch = ctx->atlas.uv_epoch;
        ok = update_sprite_rgba(ctx, sp, 32u, 32u, px32, 32u * 4u);
        if (ok && ctx->atlas.uv_epoch == before_epoch) {
            std::fprintf(stderr, "sprite_update_uv_epoch CEX caught: uv_epoch stayed %u after relocation with prim_count==0\n",
                         before_epoch);
            ok = false;
        }
    }
    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

bool verify_i18n_shaping_and_fallback_internal() noexcept {
    Context* restore = current_context();
    Context* ctx = create_context({.headless = true, .gpu_driver = "nonexistent_driver_xyz"});
    if (!ctx) return false;
    set_current_context(ctx);

    bool ok = true;
    const auto fail = [&](const char* what, uint32_t detail = 0u) noexcept {
        std::fprintf(stderr, "verify_i18n_shaping_and_fallback_internal FAILED: %s (%u)\n", what, detail);
        ok = false;
    };

    // 1. active_locale / set_locale + HarfBuzz language tag + ShapeCache key separation (zh-Hans vs ja).
    {
        const Str os_loc = active_locale(ctx);
        if (!os_loc.chars || os_loc.length == 0u) {
            fail("initial_active_locale_empty");
        }
        char saved_os_loc[32] = {};
        const uint32_t os_len = os_loc.length < 31u ? os_loc.length : 31u;
        std::memcpy(saved_os_loc, os_loc.chars, os_len);
        saved_os_loc[os_len] = '\0';

        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        set_locale(ctx, str_lit("zh-Hans"));
        const Str loc_zh = active_locale(ctx);
        const uint32_t hash_zh = ctx->active_locale_hash;
        const hb_language_t hb_zh = ctx->active_hb_lang;
        if (loc_zh.length != 7u || std::memcmp(loc_zh.chars, "zh-Hans", 7u) != 0 ||
            hb_zh == HB_LANGUAGE_INVALID || hash_zh == 0u) {
            fail("set_locale_zh_hans");
        }
        const char han_sample[] = "\xE7\x9B\xB4\xE9\xAA\xA8"; // "直骨"
        const uint32_t sample_len = static_cast<uint32_t>(sizeof(han_sample) - 1u);
        const std::span<const ShapedGlyph> g_zh_first = shape_utf8_run(ctx, kFontSans, han_sample, sample_len);
        // Second call primes ShapeCache in case fallback font loaded on first call and bumped font_revision.
        const std::span<const ShapedGlyph> g_zh = shape_utf8_run(ctx, kFontSans, han_sample, sample_len);
        const uint32_t entries_after_zh = ctx->shape_cache.banks[ctx->shape_cache.active_bank].entry_count;

        set_locale(ctx, str_lit("ja"));
        const Str loc_ja = active_locale(ctx);
        const uint32_t hash_ja = ctx->active_locale_hash;
        const hb_language_t hb_ja = ctx->active_hb_lang;
        if (loc_ja.length != 2u || std::memcmp(loc_ja.chars, "ja", 2u) != 0 ||
            hb_ja == HB_LANGUAGE_INVALID || hb_ja == hb_zh || hash_ja == hash_zh) {
            fail("set_locale_ja");
        }
        const std::span<const ShapedGlyph> g_ja = shape_utf8_run(ctx, kFontSans, han_sample, sample_len);
        const uint32_t entries_after_ja = ctx->shape_cache.banks[ctx->shape_cache.active_bank].entry_count;

        if (g_zh_first.empty() || g_zh.empty() || g_ja.empty()) {
            fail("shape_han_empty");
        }
        // Switching zh-Hans -> ja MUST miss the zh-Hans ShapeCache entry and create a distinct entry.
        if (entries_after_ja <= entries_after_zh) {
            fail("shape_cache_locale_collision", entries_after_ja);
        }
        // Verify both distinct locale_hash entries exist in the active ShapeCache bank.
        bool saw_zh_entry = false, saw_ja_entry = false;
        const auto& bank = ctx->shape_cache.banks[ctx->shape_cache.active_bank];
        for (uint32_t i = 0u; i < bank.entry_cap; ++i) {
            const auto& e = bank.entries[i];
            if (!e.used || e.text_len != sample_len) continue;
            if (std::memcmp(bank.text + e.text_off, han_sample, sample_len) != 0) continue;
            if (e.locale_hash == hash_zh) saw_zh_entry = true;
            if (e.locale_hash == hash_ja) saw_ja_entry = true;
        }
        if (!saw_zh_entry || !saw_ja_entry) {
            fail("shape_cache_missing_distinct_locale_entries");
        }

#if defined(_WIN32)
        // A Chinese title and caption may have the same primary-font miss.
        // Honor the actual sibling face without changing subsequent body text.
        if (!g_zh.empty()) {
            const uint16_t body = g_zh.front().font_slot;
            const auto* path = ctx->atlas.slots[body].font_file_path;
            SDL_PathInfo info{};
            if (SDL_strcasestr(path, "msyh.ttc") && SDL_GetPathInfo("C:/Windows/Fonts/msyhbd.ttc", &info)) {
                const auto title = shape_utf8_run(ctx, kFontSemiBold, han_sample, sample_len);
                if (title.empty() || title.front().font_slot == body ||
                    !SDL_strcasestr(ctx->atlas.slots[title.front().font_slot].font_file_path, "msyhbd.ttc"))
                    fail("weighted_han_fallback");
                const auto normal = shape_utf8_run(ctx, kFontSans, han_sample, sample_len);
                if (normal.empty() || normal.front().font_slot != body) fail("weighted_fallback_leaked_to_body");
                if (!set_font_fallback(ctx, kFontSemiBold, body)) fail("prefer_body_for_title");
                const auto preferred = shape_utf8_run(ctx, kFontSemiBold, han_sample, sample_len);
                if (preferred.empty() || preferred.front().font_slot != body) fail("explicit_weight_precedence");
                set_font_fallback(ctx, kFontSemiBold, kInvalidFont);
                const uint16_t custom = load_font_file(ctx, "C:/Windows/Fonts/segoeuib.ttf");
                if (custom != kInvalidFont && !title.empty() && title.front().font_slot != body) {
                    const uint16_t companion = title.front().font_slot;
                    const auto strong = shape_utf8_run(ctx, custom, han_sample, sample_len);
                    if (strong.empty() || strong.front().font_slot != companion) fail("custom_weight_ignored");
                    // Reusing a previously automatic slot must not leave a stale
                    // companion link or permanently lose the matching weight.
                    if (load_font_file(ctx, "C:/Windows/Fonts/arial.ttf", companion) != companion)
                        fail("replace_weighted_slot");
                    const auto fresh = shape_utf8_run(ctx, kFontBold, han_sample, sample_len);
                    if (fresh.empty() || fresh.front().font_slot == companion ||
                        !SDL_strcasestr(ctx->atlas.slots[fresh.front().font_slot].font_file_path, "msyhbd.ttc"))
                        fail("stale_weighted_slot");
                }
            }
        }
#endif

        // Empty string reverts to OS locale.
        set_locale(ctx, {});
        const Str reverted = active_locale(ctx);
        if (reverted.length != os_len || std::memcmp(reverted.chars, saved_os_loc, os_len) != 0) {
            fail("set_locale_revert_os");
        }
        end_frame(ctx);
    }

    // 2. OS font fallback shaping for Korean Hangul, Devanagari, Thai, Arabic (zero .notdef tofu on Windows).
    {
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        struct ScriptSample {
            const char* name;
            const char* utf8;
        };
        const ScriptSample samples[] = {
            {"hangul",     "\xEC\x95\x88\xEB\x85\x95\xED\x95\x98\xEC\x84\xB8\xEC\x9A\x94"}, // 안녕하세요
            {"devanagari", "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87"}, // नमस्ते
            {"thai",       "\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA\xE0\xB8\x94\xE0\xB8\xB5"}, // สวัสดี
            {"arabic",     "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7"}, // مرحبا
        };
        for (const ScriptSample& sample : samples) {
            const uint32_t len = static_cast<uint32_t>(std::strlen(sample.utf8));
            const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, kFontSans, sample.utf8, len);
            if (glyphs.empty()) {
                fail(sample.name, 0u);
                continue;
            }
#if defined(_WIN32)
            for (size_t gi = 0u; gi < glyphs.size(); ++gi) {
                if (glyphs[gi].glyph_id == 0u) {
                    fail(sample.name, static_cast<uint32_t>(gi + 1u));
                    break;
                }
            }
#endif
        }
#if defined(_WIN32)
        // Exercise DirectWrite dynamic MapCharacters on scripts not in baseline list (Ethiopic / Cherokee / Georgian)
        // plus negative-miss cache on unassigned non-character U+10FFFD.
        const char ethiopic[] = "\xE1\x88\xB0\xE1\x88\x8B\xE1\x88\x9D"; // ሰላም (Ebrima on Windows)
        const std::span<const ShapedGlyph> g_eth = shape_utf8_run(ctx, kFontSans, ethiopic, static_cast<uint32_t>(sizeof(ethiopic) - 1u));
        if (g_eth.empty()) {
            fail("dwrite_dynamic_ethiopic_empty");
        } else {
            for (size_t gi = 0u; gi < g_eth.size(); ++gi) {
                if (g_eth[gi].glyph_id == 0u) {
                    fail("dwrite_dynamic_ethiopic_tofu", static_cast<uint32_t>(gi + 1u));
                    break;
                }
            }
        }
        const char unmapped[] = "\xF4\x8F\xBF\xBD"; // U+10FFFD
        const uint32_t miss_before = ctx->atlas.fallback_miss_count;
        (void)shape_utf8_run(ctx, kFontSans, unmapped, static_cast<uint32_t>(sizeof(unmapped) - 1u));
        const uint32_t miss_after1 = ctx->atlas.fallback_miss_count;
        (void)shape_utf8_run(ctx, kFontSans, unmapped, static_cast<uint32_t>(sizeof(unmapped) - 1u));
        const uint32_t miss_after2 = ctx->atlas.fallback_miss_count;
        if (miss_after1 <= miss_before || miss_after2 != miss_after1) {
            fail("dwrite_negative_miss_cache", miss_after1);
        }
#endif
        end_frame(ctx);
    }

    // 3. Neutral-only BiDi fallback paragraph direction ("123 - 456" in LTR vs RTL) + ShapeCache separation.
    {
        const char neutral[] = "123 - 456";
        const uint32_t nlen = static_cast<uint32_t>(sizeof(neutral) - 1u);
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        set_layout_direction(ctx, LayoutDirection::Ltr);
        const std::span<const ShapedGlyph> g_ltr = shape_utf8_run(ctx, kFontSans, neutral, nlen);
        set_layout_direction(ctx, LayoutDirection::Rtl);
        const std::span<const ShapedGlyph> g_rtl = shape_utf8_run(ctx, kFontSans, neutral, nlen);
        if (g_ltr.size() < 9u || g_rtl.size() < 9u ||
            g_ltr[0].cluster != 0u || g_rtl[0].cluster != 6u)
        {
            fail("bidi_neutral_fallback_direction", g_rtl.empty() ? 999u : g_rtl[0].cluster);
        }

        const char isolated[] = "\u2067\u05D0\u05D1\u2069 report";
        const auto report = shape_utf8_run(ctx, kFontSans, isolated, sizeof(isolated) - 1u);
        if (report.empty() || report.back().cluster < sizeof(isolated) - sizeof("report")) {
            fail("bidi_leading_isolate_reordered_report", report.empty() ? 999u : report.back().cluster);
        }
        reset_layout_direction(ctx);
        end_frame(ctx);
    }

    // 4. Word boundaries: "café", "naïve", NFD "cafe\u0301", Japanese Hiragana/Han/Katakana, Arabic punctuation.
    {
        const char cafe[] = "caf\xC3\xA9"; // 5 bytes
        uint32_t ws = 0u, we = 0u;
        utf8_word_bounds_at(cafe, 5u, 1u, &ws, &we);
        if (utf8_word_right(cafe, 5u, 0u) != 5u || utf8_word_left(cafe, 5u, 5u) != 0u || ws != 0u || we != 5u) {
            fail("word_bounds_cafe", we);
        }
        const char naive[] = "na\xC3\xAFve"; // 6 bytes
        utf8_word_bounds_at(naive, 6u, 2u, &ws, &we);
        if (utf8_word_right(naive, 6u, 0u) != 6u || utf8_word_left(naive, 6u, 6u) != 0u || ws != 0u || we != 6u) {
            fail("word_bounds_naive", we);
        }
        const char cafe_nfd[] = "cafe\xCC\x81"; // 6 bytes
        if (utf8_word_right(cafe_nfd, 6u, 0u) != 6u || utf8_word_left(cafe_nfd, 6u, 6u) != 0u) {
            fail("word_bounds_cafe_nfd");
        }
        // "こんにちは世界カタカナ": Hiragana (15B) + Han (6B) + Katakana (12B) = 33B
        const char jp[] = "\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF"
                          "\xE4\xB8\x96\xE7\x95\x8C"
                          "\xE3\x82\xAB\xE3\x82\xBF\xE3\x82\xAB\xE3\x83\x8A";
        const uint32_t jp_len = static_cast<uint32_t>(sizeof(jp) - 1u);
        const uint32_t s1 = utf8_word_right(jp, jp_len, 0u);
        const uint32_t s2 = utf8_word_right(jp, jp_len, s1);
        const uint32_t s3 = utf8_word_right(jp, jp_len, s2);
        if (s1 != 15u || s2 != 21u || s3 != jp_len) {
            fail("word_bounds_japanese_scripts", s1);
        }
        // "مرحبا، العالم": Arabic word (10B) + Arabic comma (2B) + space (1B) + Arabic word (12B)
        const char ar[] = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7\xD8\x8C \xD8\xA7\xD9\x84\xD8\xB9\xD8\xA7\xD9\x84\xD9\x85";
        const uint32_t ar_len = static_cast<uint32_t>(sizeof(ar) - 1u);
        if (utf8_word_right(ar, ar_len, 0u) != 10u || utf8_word_right(ar, ar_len, 10u) != 12u) {
            fail("word_bounds_arabic_punct");
        }
    }

    // 5. Long >320-byte Arabic string wrapping without 256B mid-word break.
    {
        // Build a 360+ byte Arabic sentence of space-separated words so byte 256 lands mid-word.
        char ar_long[512] = {};
        const char word[] = "\xD8\xA7\xD9\x84\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\xA9 "; // "العربية " (15 bytes)
        uint32_t pos = 0u;
        for (uint32_t i = 0u; i < 25u; ++i) { // 375 bytes total
            std::memcpy(ar_long + pos, word, sizeof(word) - 1u);
            pos += static_cast<uint32_t>(sizeof(word) - 1u);
        }
        ar_long[pos] = '\0';

        begin_frame(ctx, {.viewport_w = 800u, .viewport_h = 400u});
        // Wide wrap width: must stay ONE intact subline (>320 bytes, never sliced at 256B).
        uint32_t wide_count = 0u;
        for_each_wrapped_subline(ctx, kFontSans, ar_long, pos, 14.0f, 0.0f, false, 4u, 10000.0f,
            [&](const WrappedSubline& sub) noexcept {
                ++wide_count;
                if (sub.start != 0u || sub.end != pos) {
                    fail("arabic_wide_wrap_split", sub.end);
                }
                return true;
            });
        if (wide_count != 1u) {
            fail("arabic_wide_wrap_count", wide_count);
        }

        // Narrower wrap width: every line break must fall on whitespace (' ') or end, never mid-word.
        uint32_t narrow_count = 0u;
        uint32_t prev_end = 0u;
        for_each_wrapped_subline(ctx, kFontSans, ar_long, pos, 14.0f, 0.0f, false, 4u, 240.0f,
            [&](const WrappedSubline& sub) noexcept {
                ++narrow_count;
                if (sub.start != prev_end || sub.end <= sub.start) {
                    fail("arabic_narrow_wrap_continuity", sub.start);
                }
                if (sub.end < pos && ar_long[sub.end - 1u] != ' ') {
                    fail("arabic_narrow_wrap_mid_word", sub.end);
                }
                prev_end = sub.end;
                return true;
            });
        if (narrow_count < 2u || prev_end != pos) {
            fail("arabic_narrow_wrap_total", narrow_count);
        }
        end_frame(ctx);
    }

    // Compare each line against full cluster layout. An inset beyond the last
    // character leaves every advance and shaping boundary unchanged.
    {
        begin_frame(ctx, {.viewport_w = 800u, .viewport_h = 400u});
        constexpr uint32_t length = 10001u;
        char text[length];
        const WrappedInlineInset outside[] = {{length, 10.0f}};
        auto* expected = ctx->frame_arena.alloc_uninit<WrappedSubline>(length);
        if (!expected) fail("wrap_reference_storage");
        auto compare = [&](float wrap, float spacing) noexcept {
            if (!expected) return;
            uint32_t count = 0u;
            for_each_wrapped_subline(ctx, kFontSans, text, length, 16.f, spacing, false, 4u, wrap,
                [&](const WrappedSubline& sub) noexcept {
                    expected[count++] = sub;
                    return true;
                }, outside);
            if (count < 4u || expected[count - 1u].end != length) fail("wrap_reference_coverage", count);
            for (const uint32_t stop : {3u, count}) {
                uint32_t seen = 0u;
                for_each_wrapped_subline(ctx, kFontSans, text, length, 16.f, spacing, false, 4u, wrap,
                    [&](const WrappedSubline& sub) noexcept {
                        if (seen >= count || sub.sub_idx != seen || sub.start != expected[seen].start ||
                            sub.end != expected[seen].end || sub.width_px != expected[seen].width_px) {
                            fail("wrap_line_metrics", seen);
                        }
                        return ++seen != stop;
                    });
                if (seen != stop) fail("wrap_visitor_stop", seen);
            }
        };
        std::memset(text, 'x', length);
        text[0] = 'a';
        compare(640.f, 0.f);
        const TextInputHighlight bold{.byte_offset = length / 2u, .byte_length = 1u, .style = InputBold};
        ctx->input_typography = {.text = {text, length}, .runs = {&bold, 1u}};
        compare(640.f, 0.f);
        ctx->input_typography = {};
        constexpr char words[] = "AV To  xx/yy-zz ";
        for (uint32_t i = 0; i < length; ++i) text[i] = words[i % (sizeof(words) - 1u)];
        compare(253.f, 0.125f);
        const TextInputHighlight first_v{.byte_offset = 1u, .byte_length = 1u, .style = InputBold};
        ctx->input_typography = {.text = {text, length}, .runs = {&first_v, 1u}};
        compare(253.f, 0.125f);
        ctx->input_typography = {};
        text[0] = '\t';
        std::memcpy(text + 512, "ffi e\xCC\x81", 7u);
        compare(480.f, -0.1f);
        constexpr char paragraph[] = "清晨，河水从石桥下流过。";
        uint32_t used = 0;
        while (length - used >= sizeof(paragraph) - 1u) {
            std::memcpy(text + used, paragraph, sizeof(paragraph) - 1u);
            used += sizeof(paragraph) - 1u;
        }
        std::memset(text + used, 'x', length - used);
        compare(537.f, 0.125f);
        const TextInputHighlight spans[] = {{.byte_offset = 300, .byte_length = 30, .style = InputBold},
            {.byte_offset = 4200, .byte_length = 63, .style = InputItalic}};
        ctx->input_typography = {.text = {text, length}, .runs = spans};
        compare(419.25f, -0.075f);
        ctx->input_typography = {};
        end_frame(ctx);
    }

    // 6. Tier 1A audit regressions: POSIX C.UTF-8 normalization, BCP-47 script RTL,
    //    fallback_miss_cps + LayoutEngine text_cache invalidation, AsciiFastFont RTL guard,
    //    neutral line_is_base_rtl fallback, and extended Arabic punctuation.
    {
        // C.UTF-8 / POSIX.UTF-8 normalize to "en-US".
        set_locale(ctx, str_lit("C.UTF-8"));
        const Str loc_c = active_locale(ctx);
        set_locale(ctx, str_lit("POSIX.UTF-8"));
        const Str loc_p = active_locale(ctx);
        if (loc_c.length != 5u || std::memcmp(loc_c.chars, "en-US", 5u) != 0 ||
            loc_p.length != 5u || std::memcmp(loc_p.chars, "en-US", 5u) != 0)
        {
            fail("posix_c_utf8_normalization");
        }

        // BCP-47 script subtags override language defaults (az-Arab -> RTL, ar-Latn -> LTR, ku/ug/dv -> RTL),
        // while 1-char extension/private-use singletons (x, u, t) stop script scanning (en-x-arab -> LTR).
        reset_layout_direction(ctx);
        apply_system_preferences(ctx, false, false, true);
        set_locale(ctx, str_lit("az-Arab"));
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("locale_az_arab_rtl");
        set_locale(ctx, str_lit("ar-Latn"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_ar_latn_ltr");
        set_locale(ctx, str_lit("az-Latn"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_az_latn_ltr");
        set_locale(ctx, str_lit("en-x-arab"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_en_x_arab_ltr");
        set_locale(ctx, str_lit("x-arab"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_x_arab_ltr");
        set_locale(ctx, str_lit("X-Hebr"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_x_hebr_ltr");
        set_locale(ctx, str_lit("en-u-arab"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_en_u_arab_ltr");
        set_locale(ctx, str_lit("ar-x-latn"));
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("locale_ar_x_latn_rtl");
        set_locale(ctx, str_lit("sr-Latn-RS-x-arab"));
        if (active_layout_direction(ctx) != LayoutDirection::Ltr) fail("locale_sr_latn_x_arab_ltr");
        set_locale(ctx, str_lit("ug-CN"));
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("locale_ug_rtl");
        set_locale(ctx, str_lit("ku-IQ"));
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("locale_ku_rtl");
        set_locale(ctx, str_lit("dv-MV"));
        if (active_layout_direction(ctx) != LayoutDirection::Rtl) fail("locale_dv_rtl");
        apply_system_preferences(ctx, false, false, false);
        reset_layout_direction(ctx);

        // Locale switch clears fallback_miss_count and triggers LayoutEngine text_cache reset
        // both across frames AND immediately mid-frame (without clobbering earlier wrapped words).
        ctx->atlas.fallback_miss_cps[0] = 0x10FFFDu;
        ctx->atlas.fallback_miss_count = 1u;
        set_locale(ctx, str_lit("zh-Hans"));
        if (ctx->atlas.fallback_miss_count != 0u || ctx->atlas.fallback_miss_cps[0] != 0u) {
            fail("locale_switch_clears_fallback_misses");
        }
        const uint32_t mid_wrap_a = id("mid_frame_wrap_a");
        const uint32_t mid_wrap_b = id("mid_frame_wrap_b");
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(160.0f), .height = Sizing::fixed(160.0f)});
        begin_box({.id = mid_wrap_a, .width = Sizing::grow()});
        text(str_lit("\xE7\x9B\xB4\xE9\xAA\xA8 alpha beta gamma delta"), {.wrap = true});
        end_box();
        if (!ctx->active_ui->layout || ctx->active_ui->layout->text_cache_count == 0u) {
            fail("mid_frame_cache_primed");
        }
        const uint32_t loc_hash_before = ctx->active_ui->applied_locale_hash;
        set_locale(ctx, str_lit("ja-JP"));
        if (ctx->active_ui->layout->text_cache_count != 0u ||
            ctx->active_ui->layout->text_cache_full ||
            !ctx->active_ui->layout->cached_words_reclaim_pending ||
            ctx->active_ui->applied_locale_hash == loc_hash_before ||
            ctx->active_ui->applied_locale_hash != ctx->active_locale_hash)
        {
            fail("mid_frame_locale_immediate_cache_reset");
        }
        set_layout_direction(ctx, LayoutDirection::Rtl);
        if (ctx->active_ui->applied_layout_direction != LayoutDirection::Rtl) {
            fail("mid_frame_rtl_immediate_sync");
        }
        begin_box({.id = mid_wrap_b, .width = Sizing::grow()});
        text(str_lit("\xE7\x9B\xB4\xE9\xAA\xA8 alpha beta gamma delta"), {.wrap = true});
        end_box();
        end_box();
        end_frame(ctx);
        const Rect mwa = element_bounds(mid_wrap_a);
        const Rect mwb = element_bounds(mid_wrap_b);
        if (mwa.w <= 0.0f || mwa.h <= 0.0f || mwb.w <= 0.0f || mwb.h <= 0.0f) {
            fail("mid_frame_wrapped_text_preserved");
        }
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        if (ctx->active_ui->layout->cached_words_reclaim_pending || ctx->active_ui->layout->cached_words.count != 0u) {
            fail("mid_frame_next_begin_reclaims");
        }
        end_frame(ctx);
        reset_layout_direction(ctx);

        // AsciiFastFont must NOT accept neutral-only ASCII in RTL mode.
        set_locale(ctx, str_lit("en-US"));
        set_layout_direction(ctx, LayoutDirection::Rtl);
        begin_frame(ctx, {.viewport_w = 400u, .viewport_h = 200u});
        if (ascii_fast_font_for_run(ctx, kFontSans, "123 - 456", 9u) != nullptr) {
            fail("ascii_fast_rtl_neutral_bypass");
        }
        if (ctx->active_ui->applied_layout_direction != LayoutDirection::Rtl) {
            fail("layout_text_cache_dir_invalidation");
        }
        end_frame(ctx);

        // line_is_base_rtl neutral fallback matches effective_layout_direction.
        if (!line_is_base_rtl("123 - 456", 9u, LayoutDirection::Rtl) ||
            line_is_base_rtl("123 - 456", 9u, LayoutDirection::Ltr) ||
            line_is_base_rtl("abc", 3u, LayoutDirection::Rtl))
        {
            fail("line_is_base_rtl_fallback");
        }
        reset_layout_direction(ctx);
        set_locale(ctx, {});

        // Extended Arabic punctuation (0x060D, 0x061E, 0x066A..0x066D, 0x06D4) classified as punctuation (3u).
        const uint32_t ar_punct_cps[] = {0x060Cu, 0x060Du, 0x061Bu, 0x061Eu, 0x061Fu, 0x066Au, 0x066Bu, 0x066Cu, 0x066Du, 0x06D4u};
        for (uint32_t cp : ar_punct_cps) {
            if (utf8_char_class(cp) != 3u) {
                fail("arabic_punct_char_class", cp);
                break;
            }
        }
        // "مرحبا۔" = Arabic word (10B) + Arabic full stop U+06D4 (2B)
        const char ar_stop[] = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7\xDB\x94";
        if (utf8_word_right(ar_stop, 12u, 0u) != 10u) {
            fail("word_bounds_arabic_full_stop");
        }

        // emoji_reprobe_table: cap=8 wrap-around eviction (slots 0 & 6 evicted, A at slot 1 home=7, B at slot 7 home=6)
        // must keep A reachable via linear probe after eviction + reprobe.
        {
            FontAtlas& a = ctx->atlas;
            EmojiBitmapEntry* saved_tbl = a.emoji_bitmaps;
            const uint32_t saved_cap = a.emoji_cap;
            const uint32_t saved_count = a.emoji_count;
            auto* tbl = static_cast<EmojiBitmapEntry*>(std::calloc(8u, sizeof(EmojiBitmapEntry)));
            if (tbl) {
                uint64_t key_a = 0u, key_b = 0u, key_e0 = 0u, key_e6 = 0u;
                for (uint32_t g = 1u; g < 10000u && (!key_a || !key_b || !key_e0 || !key_e6); ++g) {
                    const uint64_t keep_k = (uint64_t(2u) << 44) | uint64_t(g);
                    const uint64_t drop_k = (uint64_t(1u) << 44) | uint64_t(g);
                    const uint32_t hb_keep = uint32_t(hash_u64(keep_k)) & 7u;
                    const uint32_t hb_drop = uint32_t(hash_u64(drop_k)) & 7u;
                    if (!key_a && hb_keep == 7u) key_a = keep_k;
                    if (!key_b && hb_keep == 6u) key_b = keep_k;
                    if (!key_e0 && hb_drop == 0u) key_e0 = drop_k;
                    if (!key_e6 && hb_drop == 6u) key_e6 = drop_k;
                }
                if (key_a && key_b && key_e0 && key_e6) {
                    tbl[0] = EmojiBitmapEntry{ .key = key_e0, .sprite_id = kInvalidSprite };
                    tbl[6] = EmojiBitmapEntry{ .key = key_e6, .sprite_id = kInvalidSprite };
                    tbl[7] = EmojiBitmapEntry{ .key = key_b,  .sprite_id = kInvalidSprite };
                    tbl[1] = EmojiBitmapEntry{ .key = key_a,  .sprite_id = kInvalidSprite };
                    a.emoji_bitmaps = tbl;
                    a.emoji_cap = 8u;
                    a.emoji_count = 4u;
                    evict_font_slot_emoji_bitmaps(&a, 0u); // removes tag==1 (slots 0 and 6) and reprobes
                    auto probe_find = [&](uint64_t k) noexcept -> bool {
                        uint32_t idx = uint32_t(hash_u64(k)) & 7u;
                        for (uint32_t st = 0u; st < 8u; ++st) {
                            if (a.emoji_bitmaps[idx].key == 0u) return false;
                            if (a.emoji_bitmaps[idx].key == k) return true;
                            idx = (idx + 1u) & 7u;
                        }
                        return false;
                    };
                    if (a.emoji_count != 2u || !probe_find(key_a) || !probe_find(key_b) ||
                        probe_find(key_e0) || probe_find(key_e6))
                    {
                        fail("emoji_reprobe_wraparound_eviction");
                    }
                } else {
                    fail("emoji_reprobe_key_setup");
                }
                std::free(tbl);
            }
            a.emoji_bitmaps = saved_tbl;
            a.emoji_cap = saved_cap;
            a.emoji_count = saved_count;
        }

#if defined(_WIN32)
        // Win32 set_native_menu_bar: full 32-bit FNV-1a IDs (including low-16-bit == 0) round-trip via per-window subclass!
        {
            const bool video_ready = (SDL_WasInit(SDL_INIT_VIDEO) != 0u) || SDL_InitSubSystem(SDL_INIT_VIDEO);
            SDL_Window* menu_win = video_ready ? SDL_CreateWindow("Etch Menu32", 320, 200, SDL_WINDOW_HIDDEN) : nullptr;
            if (menu_win) {
                Context* live_ctx = create_context({.window = menu_win, .headless = false});
                if (live_ctx) {
                    const uint32_t kIdLowZero = 0x12340000u;
                    const uint32_t kIdHigh32  = id("w4a_win32_menu_full_32bit_fnv1a");
                    const MenuBarItemDesc sub_items[2] = {
                        {.id = kIdLowZero, .label = str_lit("ZeroLow16")},
                        {.id = kIdHigh32,  .label = str_lit("Full32Bit")},
                    };
                    const MenuBarItemDesc top_items[1] = {
                        {.id = id("w4a_win32_menu_file"), .label = str_lit("File"), .children = sub_items},
                    };
                    if (!set_native_menu_bar(live_ctx, menu_win, top_items)) {
                        fail("win32_native_menu_set");
                    } else {
                        HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(
                            SDL_GetWindowProperties(menu_win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
                        HMENU hbar = hwnd ? GetMenu(hwnd) : nullptr;
                        HMENU hsub = hbar ? GetSubMenu(hbar, 0) : nullptr;
                        const UINT slot0 = hsub ? GetMenuItemID(hsub, 0) : 0u;
                        const UINT slot1 = hsub ? GetMenuItemID(hsub, 1) : 0u;
                        if (!hwnd || !hsub || slot0 == 0u || slot0 >= 0xFFFFu ||
                            slot1 == 0u || slot1 >= 0xFFFFu || slot0 == slot1)
                        {
                            fail("win32_native_menu_slots");
                        } else {
                            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(slot0, 0), 0);
                            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(slot1, 0), 0);
                            const uint32_t p0 = poll_native_menu_item(live_ctx);
                            const uint32_t p1 = poll_native_menu_item(live_ctx);
                            const uint32_t p2 = poll_native_menu_item(live_ctx);
                            if (p0 != kIdLowZero || p1 != kIdHigh32 || p2 != 0u) {
                                fail("win32_native_menu_32bit_roundtrip", p0);
                            }
                        }
                        if (!set_native_menu_bar(live_ctx, menu_win, {})) {
                            fail("win32_native_menu_clear");
                        }
                    }

                    // Audit regression (Finding 5): two contexts sharing the same explicit HWND transfer
                    // ownership cleanly; clearing/destroying context A MUST NOT remove context B's menu/subclass!
                    SDL_Window* menu_win_b = SDL_CreateWindow("Etch Menu32 B", 240, 160, SDL_WINDOW_HIDDEN);
                    Context* ctx_b = menu_win_b ? create_context({.window = menu_win_b, .headless = false}) : nullptr;
                    if (!ctx_b) {
                        fail("win32_native_menu_ctx_b");
                    } else {
                        const uint32_t kCmdA = id("w4b_menu_owner_a");
                        const uint32_t kCmdB = id("w4b_menu_owner_b");
                        const MenuBarItemDesc sub_a[1] = {{.id = kCmdA, .label = str_lit("ActA")}};
                        const MenuBarItemDesc top_a[1] = {{.id = id("w4b_top_a"), .label = str_lit("FileA"), .children = sub_a}};
                        const MenuBarItemDesc sub_b[1] = {{.id = kCmdB, .label = str_lit("ActB")}};
                        const MenuBarItemDesc top_b[1] = {{.id = id("w4b_top_b"), .label = str_lit("FileB"), .children = sub_b}};
                        HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(
                            SDL_GetWindowProperties(menu_win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
                        if (!set_native_menu_bar(live_ctx, menu_win, top_a) ||
                            !set_native_menu_bar(ctx_b, menu_win, top_b))
                        {
                            fail("win32_native_menu_transfer_install");
                        } else {
                            // Over-depth menu on live_ctx must fail without touching ctx_b's installed menu!
                            MenuBarItemDesc bad_chain[18] = {};
                            for (int d = 17; d >= 0; --d) {
                                bad_chain[d] = {.id = 9000u + static_cast<uint32_t>(d), .label = str_lit("Over")};
                                if (d < 17) bad_chain[d].children = std::span<const MenuBarItemDesc>(&bad_chain[d + 1], 1u);
                            }
                            if (set_native_menu_bar(live_ctx, menu_win, std::span<const MenuBarItemDesc>(&bad_chain[0], 1u))) {
                                fail("win32_native_menu_overdepth_reject");
                            }
                            // Clear live_ctx: MUST NOT disturb ctx_b's menu or subclass on menu_win!
                            if (!set_native_menu_bar(live_ctx, menu_win, {})) {
                                fail("win32_native_menu_clear_old_owner");
                            }
                            HMENU hbar_b = hwnd ? GetMenu(hwnd) : nullptr;
                            HMENU hsub_b = hbar_b ? GetSubMenu(hbar_b, 0) : nullptr;
                            const UINT slot_b = hsub_b ? GetMenuItemID(hsub_b, 0) : 0u;
                            if (!hbar_b || !hsub_b || slot_b == 0u || slot_b >= 0xFFFFu) {
                                fail("win32_native_menu_owner_b_clobbered");
                            } else {
                                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(slot_b, 0), 0);
                                if (poll_native_menu_item(ctx_b) != kCmdB || poll_native_menu_item(live_ctx) != 0u) {
                                    fail("win32_native_menu_owner_b_dispatch");
                                }
                            }
                            // Clearing ctx_b removes its menu cleanly.
                            if (!set_native_menu_bar(ctx_b, menu_win, {}) || (hwnd && GetMenu(hwnd) != nullptr)) {
                                fail("win32_native_menu_owner_b_cleanup");
                            }
                        }

                        // Wave 5A Finding 7: clearing an explicit non-owned HWND (menu_win_b) MUST NOT detach
                        // live_ctx's menu on menu_win!
                        if (!set_native_menu_bar(live_ctx, menu_win, top_a)) {
                            fail("win32_native_menu_reinstall_for_w5a");
                        } else {
                            HMENU orig_hbar = hwnd ? GetMenu(hwnd) : nullptr;
                            if (!orig_hbar || !set_native_menu_bar(live_ctx, menu_win_b, {})) {
                                fail("win32_native_menu_clear_other_hwnd_call");
                            } else {
                                HMENU still_hbar = hwnd ? GetMenu(hwnd) : nullptr;
                                if (still_hbar != orig_hbar || live_ctx->native_menu_hwnd != hwnd ||
                                    live_ctx->native_menu_item_count == 0u)
                                {
                                    fail("win32_native_menu_other_hwnd_detached_wrong_menu");
                                }
                            }
                            if (!set_native_menu_bar(live_ctx, menu_win, {}) || (hwnd && GetMenu(hwnd) != nullptr)) {
                                fail("win32_native_menu_owned_hwnd_clear");
                            }
                        }

                        // Wave 6A Finding 10: after installing a Win32 menu on secondary window menu_win_b,
                        // explicit wrong-window clear (menu_win) must leave it intact, while context-wide
                        // null-window clear (set_native_menu_bar(live_ctx, nullptr, {})) must clear menu_win_b!
                        if (!set_native_menu_bar(live_ctx, menu_win_b, top_a)) {
                            fail("win32_native_menu_install_secondary_w6a");
                        } else {
                            HWND hwnd_b = static_cast<HWND>(SDL_GetPointerProperty(
                                SDL_GetWindowProperties(menu_win_b), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
                            HMENU sec_hbar = hwnd_b ? GetMenu(hwnd_b) : nullptr;
                            if (!sec_hbar || live_ctx->native_menu_hwnd != hwnd_b) {
                                fail("win32_native_menu_secondary_attached_w6a");
                            } else {
                                // Explicit wrong-window clear on primary menu_win MUST NOT detach menu_win_b.
                                if (!set_native_menu_bar(live_ctx, menu_win, {}) ||
                                    GetMenu(hwnd_b) != sec_hbar ||
                                    live_ctx->native_menu_hwnd != hwnd_b)
                                {
                                    fail("win32_native_menu_explicit_wrong_win_detached_sec");
                                }
                                // Context-wide null-window clear MUST detach menu_win_b cleanly.
                                if (!set_native_menu_bar(live_ctx, nullptr, {}) ||
                                    GetMenu(hwnd_b) != nullptr ||
                                    live_ctx->native_menu_hwnd != nullptr ||
                                    live_ctx->native_menu_item_count != 0u)
                                {
                                    fail("win32_native_menu_null_win_did_not_clear_sec");
                                }
                            }
                        }
                        destroy_context(ctx_b);
                    }

                    // Wave 5A Finding 10: after Explorer restarts (shell icon table wiped), repeat tagged
                    // and untagged notifications fail NIM_MODIFY and retry NIM_ADD with the SAME shell uID!
                    {
                        struct FakeTray {
                            uint32_t ids[8] = {};
                            uint32_t count = 0u;
                            uint32_t add_calls = 0u;
                            uint32_t modify_calls = 0u;
                            uint32_t modify_fails = 0u;
                            uint32_t last_uid = 0u;
                            void wipe() noexcept { count = 0u; }
                        };
                        static FakeTray s_tray;
                        s_tray = {};
                        auto fake_notify = [](uint32_t msg, void* raw_nid) noexcept -> int {
                            auto* nid = static_cast<PNOTIFYICONDATAW>(raw_nid);
                            if (!nid) return 0;
                            s_tray.last_uid = nid->uID;
                            if (msg == NIM_ADD) {
                                ++s_tray.add_calls;
                                for (uint32_t i = 0u; i < s_tray.count; ++i) {
                                    if (s_tray.ids[i] == nid->uID) return 0;
                                }
                                if (s_tray.count < 8u) s_tray.ids[s_tray.count++] = nid->uID;
                                return 1;
                            }
                            if (msg == NIM_MODIFY) {
                                ++s_tray.modify_calls;
                                for (uint32_t i = 0u; i < s_tray.count; ++i) {
                                    if (s_tray.ids[i] == nid->uID) return 1;
                                }
                                ++s_tray.modify_fails;
                                return 0;
                            }
                            if (msg == NIM_DELETE) {
                                for (uint32_t i = 0u; i < s_tray.count; ++i) {
                                    if (s_tray.ids[i] == nid->uID) {
                                        s_tray.ids[i] = s_tray.ids[--s_tray.count];
                                        return 1;
                                    }
                                }
                                return 0;
                            }
                            return 0;
                        };
                        HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(
                            SDL_GetWindowProperties(menu_win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
                        if (hwnd) {
                            const DesktopNotificationDesc d_tag = {.title = str_lit("Etch"), .body = str_lit("One"), .tag = 9001u, .silent = true};
                            const DesktopNotificationDesc d_untag = {.title = str_lit("Etch"), .body = str_lit("U1"), .tag = 0u, .silent = true};
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_tag, fake_notify) ||
                                s_tray.add_calls != 1u || s_tray.modify_calls != 0u)
                            {
                                fail("win32_notify_explorer_initial_add");
                            }
                            const uint32_t tag_uid = s_tray.last_uid;
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_tag, fake_notify) ||
                                s_tray.add_calls != 1u || s_tray.modify_calls != 1u || s_tray.last_uid != tag_uid)
                            {
                                fail("win32_notify_explorer_steady_modify");
                            }
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_untag, fake_notify) ||
                                s_tray.add_calls != 2u)
                            {
                                fail("win32_notify_explorer_untagged_add");
                            }
                            const uint32_t untag_uid = s_tray.last_uid;
                            // Simulate explorer.exe restart wiping all shell notification icons.
                            s_tray.wipe();
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_tag, fake_notify) ||
                                s_tray.modify_fails != 1u || s_tray.add_calls != 3u || s_tray.last_uid != tag_uid)
                            {
                                fail("win32_notify_explorer_tagged_retry_add");
                            }
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_untag, fake_notify) ||
                                s_tray.modify_fails != 2u || s_tray.add_calls != 4u || s_tray.last_uid != untag_uid)
                            {
                                fail("win32_notify_explorer_untagged_retry_add");
                            }
                            // Subsequent updates succeed via NIM_MODIFY again with the same shell IDs.
                            if (!win32_notify_deliver_with(live_ctx, hwnd, d_tag, fake_notify) ||
                                s_tray.add_calls != 4u || s_tray.last_uid != tag_uid)
                            {
                                fail("win32_notify_explorer_post_recovery_modify");
                            }
                            // Clear fake-tracked notify state before destroy_context calls real Shell_NotifyIconW.
                            live_ctx->win32_notify_hwnd = nullptr;
                            live_ctx->win32_notify_untagged_added = false;
                            live_ctx->win32_notify_tag_count = 0u;
                        }
                    }

                    // Wave 5A Finding 6: same-process SDL_SetClipboardText with IDENTICAL text (owner==true)
                    // MUST invalidate multicursor chunk boundaries via private MIME payload absence!
                    {
                        set_current_context(live_ctx);
                        TextBuffer lcb = {};
                        if (!init_text_buffer(&lcb, str_lit("a\nb\n---\nc\nd\n===\nX\nY"))) {
                            fail("live_multiclip_init");
                        } else {
                            const uint32_t lced = id("w5a_live_multiclip_ed");
                            auto lc_step = [&](uint32_t key = 0u, uint16_t mods = 0u) noexcept {
                                begin_frame(live_ctx, {.viewport_w = 320, .viewport_h = 200, .dt_seconds = 1.f/60.f,
                                                       .key_mods = mods, .key_pressed_code = key});
                                (void)code_editor({.id = lced, .buffer = &lcb, .width = Sizing::fixed(300.0f),
                                                   .height = Sizing::fixed(160.0f)});
                                end_frame(live_ctx);
                            };
                            lc_step();
                            request_focus(lced);
                            lc_step();
                            code_editor_set_cursor(lced, 0u, 0u, false);
                            (void)code_editor_add_cursor(lced, 8u);
                            for (int k = 0; k < 3; ++k) lc_step(SDLK_RIGHT, Mod_Shift);
                            lc_step(SDLK_C, Mod_Primary);
                            char* plain = SDL_GetClipboardText();
                            if (!plain || (std::strcmp(plain, "a\nb\nc\nd") != 0 && std::strcmp(plain, "a\r\nb\r\nc\r\nd") != 0)) {
                                fail("live_multiclip_plain_text");
                            }
                            SDL_free(plain);
                            // Untouched clipboard: 2-cursor paste preserves {3, 3} chunks.
                            code_editor_clear_extra_cursors(lced);
                            code_editor_set_cursor(lced, 16u, 16u, false);
                            (void)code_editor_add_cursor(lced, 18u);
                            lc_step(SDLK_RIGHT, Mod_Shift);
                            lc_step(SDLK_V, Mod_Primary);
                            char out1[96] = {};
                            const uint32_t n1 = text_buffer_copy_range(&lcb, 0u, UINT32_MAX, out1, sizeof(out1) - 1u);
                            out1[n1] = '\0';
                            if (std::strcmp(out1, "a\nb\n---\nc\nd\n===\na\nb\nc\nd") != 0) {
                                fail("live_multiclip_preserved_paste");
                            }
                            // Reset, re-copy {3, 3}, then overwrite directly via SDL_SetClipboardText("a\nb\nc\nd")!
                            (void)text_buffer_set(&lcb, str_lit("a\nb\n---\nc\nd\n===\nX\nY"));
                            code_editor_clear_extra_cursors(lced);
                            code_editor_set_cursor(lced, 0u, 0u, false);
                            (void)code_editor_add_cursor(lced, 8u);
                            for (int k = 0; k < 3; ++k) lc_step(SDLK_RIGHT, Mod_Shift);
                            lc_step(SDLK_C, Mod_Primary);
                            if (!SDL_SetClipboardText("a\nb\nc\nd")) {
                                fail("live_multiclip_sdl_overwrite");
                            }
                            SDL_Event own_ev = {};
                            own_ev.type = SDL_EVENT_CLIPBOARD_UPDATE;
                            own_ev.clipboard.owner = true;
                            process_event(live_ctx, own_ev);
                            code_editor_clear_extra_cursors(lced);
                            code_editor_set_cursor(lced, 16u, 16u, false);
                            (void)code_editor_add_cursor(lced, 18u);
                            lc_step(SDLK_RIGHT, Mod_Shift);
                            lc_step(SDLK_V, Mod_Primary);
                            char out2[96] = {};
                            const uint32_t n2 = text_buffer_copy_range(&lcb, 0u, UINT32_MAX, out2, sizeof(out2) - 1u);
                            out2[n2] = '\0';
                            if (std::strcmp(out2, "a\nb\n---\nc\nd\n===\na\nb\nc\nd\na\nb\nc\nd") != 0) {
                                fail("live_multiclip_same_process_invalidate");
                            }
                            free_text_buffer(&lcb);
                        }
                        set_current_context(ctx);
                    }
                    if (menu_win_b) SDL_DestroyWindow(menu_win_b);
                    destroy_context(live_ctx);
                    set_current_context(ctx);
                }
                SDL_DestroyWindow(menu_win);
            }
        }

        // Audit regression (Finding 11): Win32 notification shell ID allocator separates untagged from tag 0x4348
        // (which previously collided with 'ETCH' = 0x45544348) and tag 0x45540000 (which XORed to 0)!
        {
            uint32_t id_untagged = 0u, id_4348 = 0u, id_zero_xor = 0u, id_4349 = 0u;
            bool ex0 = true, ex1 = true, ex2 = true, ex3 = true;
            if (!win32_notify_resolve_slot(ctx, 0u, &id_untagged, &ex0) || ex0 || id_untagged == 0u) {
                fail("win32_notify_untagged_alloc");
            } else {
                win32_notify_commit_slot(ctx, 0u, id_untagged);
            }
            if (!win32_notify_resolve_slot(ctx, 0x4348u, &id_4348, &ex1) || ex1 || id_4348 == 0u || id_4348 == id_untagged) {
                fail("win32_notify_tag_4348_collision", id_4348);
            } else {
                win32_notify_commit_slot(ctx, 0x4348u, id_4348);
            }
            if (!win32_notify_resolve_slot(ctx, 0x45540000u, &id_zero_xor, &ex2) || ex2 ||
                id_zero_xor == 0u || id_zero_xor == id_untagged || id_zero_xor == id_4348)
            {
                fail("win32_notify_tag_zero_xor_collision", id_zero_xor);
            } else {
                win32_notify_commit_slot(ctx, 0x45540000u, id_zero_xor);
            }
            if (!win32_notify_resolve_slot(ctx, 0x4349u, &id_4349, &ex3) || ex3 ||
                id_4349 == 0u || id_4349 == id_untagged || id_4349 == id_4348 || id_4349 == id_zero_xor)
            {
                fail("win32_notify_tag_4349_collision", id_4349);
            } else {
                win32_notify_commit_slot(ctx, 0x4349u, id_4349);
            }
            uint32_t re0 = 0u, re1 = 0u;
            bool rex0 = false, rex1 = false;
            if (!win32_notify_resolve_slot(ctx, 0u, &re0, &rex0) || !rex0 || re0 != id_untagged ||
                !win32_notify_resolve_slot(ctx, 0x4348u, &re1, &rex1) || !rex1 || re1 != id_4348)
            {
                fail("win32_notify_repeat_lookup");
            }
        }
#endif

        // Audit regression (Finding 7): wrapped inline hint keeps committed text & caret inside viewport on subline 1+!
        {
            TextBuffer icb = {};
            if (!init_text_buffer(&icb, str_lit("alpha beta"))) {
                fail("wrap_inlay_caret_init");
            } else {
                const uint32_t iced = id("w4b_internal_wrap_inlay_caret");
                const float kStride = 20.0f;
                auto ic_step = [&]() noexcept {
                    begin_frame(ctx, {.viewport_w = 320, .viewport_h = 200, .dt_seconds = 1.f/60.f});
                    (void)code_editor({.id = iced, .buffer = &icb, .width = Sizing::fixed(160.0f),
                                       .height = Sizing::fixed(120.0f), .line_height_px = kStride,
                                       .show_line_numbers = false, .show_scrollbar = false, .word_wrap = true});
                    end_frame(ctx);
                };
                ic_step();
                request_focus(iced);
                code_editor_set_cursor(iced, 10u, 10u, false);
                ic_step();
                const Rect ed_r = element_bounds(iced);
                const Rect caret_no_hint = ctx->active_ui->ime_cursor_logical;
                const CodeInlayHint wh[1] = {{
                    .line_index = 0u, .col_byte = 5u,
                    .text = str_lit(": VeryLongWrappedTypeAnnotation"),
                    .background = Color::rgba8(50, 60, 80, 180),
                }};
                code_editor_set_inlay_hints(iced, wh);
                ic_step();
                const Rect caret_with_hint = ctx->active_ui->ime_cursor_logical;
                if (caret_with_hint.y < caret_no_hint.y + kStride - 1.0f ||
                    caret_with_hint.x >= ed_r.x + ed_r.w)
                {
                    fail("wrap_inlay_caret_viewport", static_cast<uint32_t>(caret_with_hint.y));
                }
                // Wave 5A Finding 1: an ultra-wide inline hint (and stacked hints at the same col_byte)
                // must NEVER push the attached character ('b' at col 6) outside the wrapped viewport!
                const CodeInlayHint uw_hints[2] = {
                    {
                        .line_index = 0u, .col_byte = 6u,
                        .text = str_lit(": UltraWideInlineHintExceedingTheEntireEditorViewportWidthByManyPixels"),
                        .background = Color::rgba8(50, 60, 80, 180),
                    },
                    {
                        .line_index = 0u, .col_byte = 6u,
                        .text = str_lit(" /* second_stacked_hint_at_same_offset */"),
                        .background = Color::rgba8(50, 60, 80, 180),
                    },
                };
                code_editor_set_inlay_hints(iced, uw_hints);
                code_editor_set_cursor(iced, 6u, 6u, false);
                ic_step();
                const Rect caret_attached = ctx->active_ui->ime_cursor_logical;
                code_editor_set_cursor(iced, 7u, 7u, false);
                ic_step();
                const Rect caret_after_attached = ctx->active_ui->ime_cursor_logical;
                if (caret_attached.x >= ed_r.x + ed_r.w - 8.0f ||
                    caret_after_attached.x >= ed_r.x + ed_r.w ||
                    caret_after_attached.x <= caret_attached.x)
                {
                    fail("wrap_inlay_attached_char_visible", static_cast<uint32_t>(caret_attached.x));
                }

                // Wave 6A Finding 1:
                // (a) Two ultra-wide hints on different code points of one grapheme ('e' at col 6 and
                //     combining acute U+0301 at col 7) must share ONE grapheme-level budget!
                if (!text_buffer_set(&icb, str_lit("alpha e\xCC\x81x"))) {
                    fail("wrap_inlay_comb_set");
                } else {
                    const CodeInlayHint comb_uw[2] = {
                        {
                            .line_index = 0u, .col_byte = 6u,
                            .text = str_lit(": UltraWideGraphemeBaseHintExceedingEditorWidthByManyPixels"),
                            .background = Color::rgba8(50, 60, 80, 180),
                        },
                        {
                            .line_index = 0u, .col_byte = 7u,
                            .text = str_lit(" /* second_ultra_wide_hint_on_combining_mark */"),
                            .background = Color::rgba8(50, 60, 80, 180),
                        },
                    };
                    code_editor_set_inlay_hints(iced, comb_uw);
                    code_editor_set_cursor(iced, 6u, 6u, false);
                    ic_step();
                    const Rect caret_comb_before = ctx->active_ui->ime_cursor_logical;
                    code_editor_set_cursor(iced, 9u, 9u, false); // right after "e\xCC\x81", before 'x'
                    ic_step();
                    const Rect caret_comb_after = ctx->active_ui->ime_cursor_logical;
                    if (caret_comb_before.x >= ed_r.x + ed_r.w - 8.0f ||
                        caret_comb_after.x >= ed_r.x + ed_r.w ||
                        caret_comb_after.x <= caret_comb_before.x)
                    {
                        fail("wrap_inlay_combining_grapheme_budget", static_cast<uint32_t>(caret_comb_after.x));
                    }
                }

                // (b) A wide tab (tab_width = 12, wider than the fixed 2*font_size reserve) with an
                //     ultra-wide inline hint must subtract the measured tab advance so the caret after
                //     the tab stays strictly within the wrapped viewport!
                if (!text_buffer_set(&icb, str_lit("alpha \t"))) {
                    fail("wrap_inlay_tab_set");
                } else {
                    const CodeInlayHint tab_uw[1] = {{
                        .line_index = 0u, .col_byte = 6u,
                        .text = str_lit(": UltraWideTabInlineHintExceedingViewportWidth"),
                        .background = Color::rgba8(50, 60, 80, 180),
                    }};
                    code_editor_set_inlay_hints(iced, tab_uw);
                    auto tab_step = [&]() noexcept {
                        begin_frame(ctx, {.viewport_w = 320, .viewport_h = 200, .dt_seconds = 1.f/60.f});
                        (void)code_editor({.id = iced, .buffer = &icb, .width = Sizing::fixed(160.0f),
                                           .height = Sizing::fixed(120.0f), .line_height_px = kStride,
                                           .show_line_numbers = false, .tab_width = 12u,
                                           .show_scrollbar = false, .word_wrap = true});
                        end_frame(ctx);
                    };
                    code_editor_set_cursor(iced, 6u, 6u, false);
                    tab_step();
                    const Rect caret_tab_before = ctx->active_ui->ime_cursor_logical;
                    code_editor_set_cursor(iced, 7u, 7u, false);
                    tab_step();
                    const Rect caret_tab_after = ctx->active_ui->ime_cursor_logical;
                    if (caret_tab_before.x >= ed_r.x + ed_r.w ||
                        caret_tab_after.x >= ed_r.x + ed_r.w ||
                        caret_tab_after.x <= caret_tab_before.x)
                    {
                        fail("wrap_inlay_wide_tab_caret_visible", static_cast<uint32_t>(caret_tab_after.x));
                    }
                }
                code_editor_clear_inlay_hints(iced);
                free_text_buffer(&icb);
            }
        }

        // Wave 4A P1 internal checks:
        // 1. TextureDesc::premultiplied_alpha & debug_name -> PrimFlag_Premultiplied emitted on draw_image.
        {
            Context* gpu_ctx = create_context({.headless = true});
            if (!gpu_ctx) {
                fail("texture_premultiplied_gpu_ctx");
            } else {
                set_current_context(gpu_ctx);
                const uint8_t px[16] = {128, 64, 32, 128, 128, 64, 32, 128, 128, 64, 32, 128, 128, 64, 32, 128};
                const LoadedTexture lt_premul = create_texture_rgba(gpu_ctx, {.rgba_pixels = px, .width = 2u, .height = 2u, .debug_name = "w4a_premul", .premultiplied_alpha = true});
                const LoadedTexture lt_straight = create_texture_rgba(gpu_ctx, {.rgba_pixels = px, .width = 2u, .height = 2u, .debug_name = "w4a_straight", .premultiplied_alpha = false});
                if (!lt_premul.texture || !lt_straight.texture ||
                    !is_texture_premultiplied(gpu_ctx, lt_premul.texture) || is_texture_premultiplied(gpu_ctx, lt_straight.texture))
                {
                    fail("texture_premultiplied_tracking");
                } else {
                    begin_frame(gpu_ctx, {.viewport_w = 200, .viewport_h = 120, .dt_seconds = 1.f/60.f});
                    begin_box({.width = Sizing::fixed(200.0f), .height = Sizing::fixed(120.0f)});
                    draw_image({.texture = lt_premul.texture, .rect = {0.0f, 0.0f, 32.0f, 32.0f}});
                    draw_image({.texture = lt_straight.texture, .rect = {60.0f, 0.0f, 32.0f, 32.0f}});
                    end_box();
                    end_frame(gpu_ctx);
                    bool saw_premul = false, saw_straight = false;
                    for (uint32_t pi = 0u; pi < gpu_ctx->prim_count; ++pi) {
                        const Prim& pr = gpu_ctx->prims[pi];
                        const PrimKind pk = static_cast<PrimKind>(pr.style.x & 0xFu);
                        if (pk != PrimKind::Texture) continue;
                        const uint32_t fl = (pr.style.x >> 4u) & 0x3Fu;
                        if (pr.bounds.x < 30.0f) {
                            saw_premul = (fl & PrimFlag_Premultiplied) != 0u;
                        } else if (pr.bounds.x > 40.0f) {
                            saw_straight = (fl & PrimFlag_Premultiplied) == 0u;
                        }
                    }
                    if (!saw_premul || !saw_straight) fail("texture_premultiplied_prim_flag");
                }
                if (lt_premul.texture) destroy_texture(gpu_ctx, lt_premul.texture);
                if (lt_straight.texture) destroy_texture(gpu_ctx, lt_straight.texture);
                if (is_texture_premultiplied(gpu_ctx, lt_premul.texture)) fail("texture_premultiplied_untrack");
                destroy_context(gpu_ctx);
                set_current_context(ctx);
            }
        }

        // 2. LCD subpixel text inside blurred LayerDesc filter group falls back to grayscale SlugGlyph (not RGBA8 Glyph).
        {
            set_lcd_subpixel_text(ctx, true);
            begin_frame(ctx, {.viewport_w = 240, .viewport_h = 120, .dt_seconds = 1.f/60.f});
            text(str_lit("Prime LCD switch"), {.color = Color::white(), .font_size_px = 14.0f});
            end_frame(ctx);
            begin_frame(ctx, {.viewport_w = 240, .viewport_h = 120, .dt_seconds = 1.f/60.f});
            push_layer({.blur_px = 4.0f});
            text(str_lit("Blurred LCD Text"), {.color = Color::white(), .font_size_px = 14.0f});
            pop_layer();
            end_frame(ctx);
            bool saw_filter_slug = false;
            bool saw_filter_rgba_glyph = false;
            for (uint32_t pi = 0u; pi < ctx->filter_prim_count; ++pi) {
                const PrimKind pk = static_cast<PrimKind>(ctx->filter_prims[pi].style.x & 0xFu);
                if (pk == PrimKind::SlugGlyph) saw_filter_slug = true;
                if (pk == PrimKind::Glyph && !ctx->atlas.subpixel_is_r8) saw_filter_rgba_glyph = true;
            }
            if (ctx->atlas.subpixel_is_r8 || !saw_filter_slug || saw_filter_rgba_glyph) {
                fail("lcd_filter_group_slug_fallback", ctx->filter_prim_count);
            }
            set_lcd_subpixel_text(ctx, false);
            begin_frame(ctx, {.viewport_w = 240, .viewport_h = 120, .dt_seconds = 1.f/60.f});
            end_frame(ctx);
        }

        // 3. Table frozen column paints AFTER scrolled non-frozen columns (higher prim index) with opaque background.
        {
            const TableColumnDesc cols[3] = {
                {.id = id("w4a_fc0"), .title = str_lit("Frozen"), .width = 80.0f},
                {.id = id("w4a_fc1"), .title = str_lit("ScrollA"), .width = 160.0f},
                {.id = id("w4a_fc2"), .title = str_lit("ScrollB"), .width = 160.0f},
            };
            const uint32_t tbl_id = id("w4a_frozen_z_tbl");
            const Color c_frozen = Color::rgba8(0x11, 0x22, 0x33, 0xFF);
            const Color c_scroll = Color::rgba8(0x44, 0x55, 0x66, 0xFF);
            auto run_tbl = [&]() noexcept {
                begin_frame(ctx, {.viewport_w = 260, .viewport_h = 160, .dt_seconds = 1.f/60.f});
                table_set_frozen_columns(tbl_id, 1u);
                (void)begin_table({.id = tbl_id, .columns = cols, .item_count = 1u,
                                   .width = Sizing::fixed(240.0f), .height = Sizing::fixed(140.0f)});
                uint32_t row_idx = 0u;
                while (table_next_row(&row_idx)) {
                    table_next_column();
                    box({.width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f), .background = c_frozen});
                    table_next_column();
                    box({.width = Sizing::fixed(20.0f), .height = Sizing::fixed(10.0f), .background = c_scroll});
                    table_next_column();
                    text(str_lit("Tail"));
                }
                end_table();
                end_frame(ctx);
            };
            run_tbl();
            if (WidgetState* tws = state_map_find(&ctx->active_ui->states, id_index(tbl_id, 0x7400u))) {
                tws->scroll_pos.x = 60.0f;
            }
            run_tbl();
            int32_t idx_frozen = -1, idx_scroll = -1;
            const uint32_t pf = c_frozen.pack_rgba8();
            const uint32_t ps = c_scroll.pack_rgba8();
            for (uint32_t pi = 0u; pi < ctx->prim_count; ++pi) {
                if (ctx->prims[pi].style.y == pf) idx_frozen = static_cast<int32_t>(pi);
                if (ctx->prims[pi].style.y == ps) idx_scroll = static_cast<int32_t>(pi);
            }
            if (idx_frozen < 0 || idx_scroll < 0 || idx_frozen <= idx_scroll) {
                fail("table_frozen_column_z_order", static_cast<uint32_t>(idx_frozen < 0 ? 0 : idx_frozen));
            }
        }
    }

    destroy_context(ctx);
    set_current_context(restore);
    return ok;
}

bool verify_ime_clauses() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    set_current_context(ctx);
    auto& ui = *ctx->active_ui;
    const uint32_t field = id("ime-clause-input");
    constexpr Color mark = Color::rgba8(220, 54, 130);
    char input[256] = "A😀甲乙B";
    bool password = false, editor = false, wrap = false;
    TextBuffer buffer = {};
    init_text_buffer(&buffer, str_lit("A😀甲乙B"));
    auto frame = [&]() {
        begin_frame(ctx, {.viewport_w = 496, .viewport_h = 220});
        if (editor) {
            CodeEditorDesc d = {};
            d.id = field; d.buffer = &buffer; d.width = Sizing::fixed(wrap ? 93.f : 470.f);
            d.height = Sizing::fixed(180); d.word_wrap = wrap; d.show_line_numbers = false;
            d.composition_color = mark;
            code_editor(d);
        } else {
            TextInputDesc d = {};
            d.id = field; d.buffer = input; d.capacity = sizeof(input); d.password = password;
            d.width = Sizing::fixed(wrap ? 93.f : 470.f); d.height = Sizing::fixed(180);
            d.multiline = wrap; d.word_wrap = wrap; d.composition_color = mark;
            text_input(d);
        }
        end_frame(ctx);
    };
    bool ok = true;
    auto check = [&](bool result, const char* name) {
        if (!result) std::fprintf(stderr, "ime_clauses: %s failed\n", name);
        ok &= result;
    };
    frame(); request_focus(field); frame(); frame();
    set_text_selection(field, 1, 5); frame();
    auto doc = ime_surrounding_text(ctx);
    check(doc.text.length == 12 && doc.selection_start == 1 && doc.selection_end == 5, "UTF-8 document selection");
    check(ime_byte_from_utf16(doc.text, 2) == 1 && ime_byte_from_utf16(doc.text, 3) == 5 &&
          ime_utf16_from_byte(doc.text, 5) == 3, "UTF-16 surrogate boundaries");
    check(!ime_reselect(ui, 2, 5), "reject split surrogate UTF-8 selection");
    check(ime_reselect(ui, 1, 5), "confirm complete selection");

#ifdef _WIN32
    SDL_Window* w = SDL_CreateWindow("Etch IME document test", 180, 100, SDL_WINDOW_HIDDEN);
    check(w != nullptr, "native window");
    if (w) {
        attach_ime_client(w, ui);
        auto hwnd = static_cast<HWND>(ui.ime_platform_client);
        const auto needed = SendMessageW(hwnd, WM_IME_REQUEST, IMR_RECONVERTSTRING, 0);
        alignas(RECONVERTSTRING) uint8_t bytes[192] = {};
        auto* result = reinterpret_cast<RECONVERTSTRING*>(bytes);
        result->dwSize = sizeof(bytes);
        check(needed == sizeof(RECONVERTSTRING) + 14 &&
              SendMessageW(hwnd, WM_IME_REQUEST, IMR_RECONVERTSTRING, LPARAM(result)) == needed &&
              result->dwStrLen == 6 && result->dwCompStrOffset == 2 && result->dwCompStrLen == 2 &&
              !std::wcscmp(reinterpret_cast<wchar_t*>(bytes + result->dwStrOffset), L"A😀甲乙B"),
              "native IMR_RECONVERTSTRING sizes and content");
        result->dwCompStrOffset = 4; result->dwCompStrLen = 1;
        check(!SendMessageW(hwnd, WM_IME_REQUEST, IMR_CONFIRMRECONVERTSTRING, LPARAM(result)), "native split rejected");
        result->dwCompStrOffset = 6; result->dwCompStrLen = 2;
        check(SendMessageW(hwnd, WM_IME_REQUEST, IMR_CONFIRMRECONVERTSTRING, LPARAM(result)) == TRUE,
              "native reconversion selection accepted");
        doc = ime_surrounding_text(ctx);
        check(doc.selection_start == 5 && doc.selection_end == 11, "reconversion selection applied");
        detach_ime_client(ui);
        check(!SendMessageW(hwnd, WM_IME_REQUEST, IMR_DOCUMENTFEED, 0), "native provider detached");
        SDL_DestroyWindow(w);
    }
#endif

    const char* mixed = "A😀漢Z";
    auto compose = [&](const char* value, uint64_t stamp, int start, int len) {
        SDL_Event ev = {}; ev.type = SDL_EVENT_TEXT_EDITING; ev.edit.text = value;
        ev.edit.timestamp = stamp; ev.edit.start = start; ev.edit.length = len;
        process_event(ctx, ev);
    };
    auto& native = ui.ime_native;
    native.utf8.reserve(32);
    std::memcpy(native.utf8.data, mixed, 9);
    native.utf8.count = 9;
    native.owner = field; native.begin_ns = 77; native.end_ns = 79;
#ifdef _WIN32
    const uint8_t attributes[] = {ATTR_INPUT, ATTR_TARGET_CONVERTED, ATTR_CONVERTED, ATTR_CONVERTED, ATTR_CONVERTED};
    const uint32_t boundaries[] = {0, 1, 3, 4, 5};
    check(map_imm_clauses(native, attributes, boundaries, 4u + 1u), "Imm32 UTF-16 attributes");
#else
    native.clauses.push({0,1,ImeClauseStyle::Input});
    native.clauses.push({1,5,ImeClauseStyle::Target});
    native.clauses.push({5,8,ImeClauseStyle::Converted});
    native.clauses.push({8,9,ImeClauseStyle::Converted});
#endif
    compose(mixed, 78, 0, 0);
    auto runs = ime_clauses(ctx);
    check(runs.size() == 4 && runs[0].byte_end == 1u && runs[1].byte_start == 1u &&
          runs[1].byte_end == 5u && runs[1].style == ImeClauseStyle::Target &&
          runs[2].byte_end == 8u && runs[3].byte_end == 9u, "mixed native clause boundaries");
    const auto* c = reinterpret_cast<const EtchContext*>(ctx);
    EtchImeClause out = {};
    check(etch_ime_clause_count(c) == 4 && etch_ime_clause_at(c, 1, &out) && out.style == ETCH_IME_CLAUSE_TARGET &&
          !etch_ime_clause_at(c, 4, &out), "C99 clause parity");
    native.owner = field; native.begin_ns = 87; native.end_ns = 90;
    compose(mixed, 80, 0, 0);
    check(ime_clauses(ctx).size() == 1 && ime_clauses(ctx)[0].style == ImeClauseStyle::Input, "older identical SDL preedit");
    compose("", 91, 0, 0);
    check(ime_clauses(ctx).empty(), "cancel clears clauses");
    char long_preedit[4097]; std::memset(long_preedit,'x',sizeof(long_preedit)-1); long_preedit[4096] = 0;
    compose(long_preedit, 100, 4095, 1);
    check(ui.ime_preedit.count == 4096 && ime_clauses(ctx).back().byte_start == 4095, "long preedit retained");

    const char* marked = "abWWWWWWWWWWWWWWWWyz";
    for (int which = 0; which < 4; ++which) {
        editor = which >= 2; wrap = (which & 1) != 0;
        compose("", 102, 0, 0); frame(); frame();
        set_text_selection(field, 0, 0);
        compose(marked, 103, 2, 16); frame();
        uint32_t thick = 0, thin = 0;
        const auto color = Prim::make_rect({}, {}, mark).style.y;
        for (auto& p : frame_prims(ctx)) if (p.style.y == color && p.bounds.z > 1.0f) {
            if (std::fabs(p.bounds.w - 3.0f) < .01f) ++thick;
            if (std::fabs(p.bounds.w - 1.0f) < .01f) ++thin;
        }
        if (!(thick >= (wrap ? 2u : 1u) && thin >= 1u)) {
            std::fprintf(stderr, "ime_clauses[which=%d editor=%d wrap=%d]: thick=%u thin=%u\n",
                which, int(editor), int(wrap), thick, thin);
        }
        check(thick >= (wrap ? 2u : 1u) && thin >= 1u, "target and input underlines across visual rows");
    }
    compose("", 105, 0, 0);
    editor = false; wrap = false; password = true; frame();
    check(!ime_surrounding_text(ctx).text.chars, "password hides context");
    password = false; frame(); request_focus(0); frame();
    check(!ime_surrounding_text(ctx).text.chars, "blur clears context");
    free_text_buffer(&buffer);
    destroy_context(ctx); set_current_context(nullptr);
    return ok;
}

// Exercise both sides of the hidden-to-visible transition after device recreation.
bool verify_hidden_window_stress() noexcept {
#if defined(_WIN32)
    if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_InitSubSystem(SDL_INIT_VIDEO)) return false;
    const char* env = std::getenv("SDL_GPU_DRIVER");
    const bool vulkan = env && std::strstr(env, "vulkan");
    const char* driver = vulkan ? "vulkan" : "direct3d12";
    bool ok = true;
    constexpr uint32_t kIterations = 32u;
    for (uint32_t i = 0; i < kIterations && ok; ++i) {
        SDL_Window* a = SDL_CreateWindow("Etch stress A", 160, 120, SDL_WINDOW_HIDDEN);
        SDL_Window* b = SDL_CreateWindow("Etch stress B", 160, 120,
            SDL_WINDOW_HIDDEN | SDL_WINDOW_NOT_FOCUSABLE | SDL_WINDOW_UTILITY);
        Context* ctx = (a && b) ? create_context({.window = a, .gpu_driver = driver}) : nullptr;
        const auto physical = [&](SDL_Window* w) {
            const auto* slot = ctx ? find_claimed_slot(ctx, w) : nullptr;
            return slot && slot->swapchain_claimed;
        };
        if (!ctx) {
            if (a) SDL_DestroyWindow(a);
            if (b) SDL_DestroyWindow(b);
            return false;
        }
        const bool expect_hidden = !vulkan;
        ok = physical(a) == expect_hidden && claimed_window_count(ctx) == 1u;
        begin_window_frame(ctx, b, 1.0f / 60.0f); end_window_frame(ctx);
        ok = ok && physical(b) == expect_hidden && claimed_window_count(ctx) == 2u;
        release_window(ctx, a);
        ok = ok && physical(b) == expect_hidden && claimed_window_count(ctx) == 1u;
        ok = ok && recreate_gpu_device(ctx, driver) && physical(b) == expect_hidden;
        const auto clear = Color::rgb_hex(0x101820);
        const auto hidden = render_window(ctx, clear, b);
        ok = ok && hidden != WindowRenderResult::Failed && physical(b) == expect_hidden;
        if (vulkan) ok = ok && hidden == WindowRenderResult::Skipped;
        // Keep the test off the desktop, but acquire and submit a real swapchain image.
        ok = ok && SDL_SetWindowPosition(b, -32000, -32000) && SDL_ShowWindow(b);
        begin_window_frame(ctx, b, 1.0f / 60.0f); end_window_frame(ctx);
        ok = ok && render_window(ctx, clear, b) == WindowRenderResult::Submitted && physical(b);
        ok = ok && SDL_HideWindow(b) && physical(b);
        if (vulkan) ok = ok && render_window(ctx, clear, b) == WindowRenderResult::Skipped;
        destroy_context(ctx);
        SDL_DestroyWindow(a); SDL_DestroyWindow(b);
        if (!ok) std::fprintf(stderr, "hidden_window_stress failed at iteration %u driver=%s\n", i, driver);
    }
    set_current_context(nullptr);
    return ok;
#else
    return true;
#endif
}

} // namespace etch
