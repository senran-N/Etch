#pragma once
#include "etch/etch.h"
#include "etch/etch_c.h"
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>

inline bool verify_visual_quality_cpu() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless=true});
    if (!ctx) return false;
    bool ok = true;
    const auto check = [&](bool pass, int line) noexcept {
        if (!pass) { ok=false; std::fprintf(stderr,"visual quality line %d failed\n",line); }
    };
    // Subpixel layout must not resample a stationary UI glyph, even while the
    // parent is tweening color. Geometric motion uses vectors until it rests.
    for (float dpi : {1.f, 1.25f, 1.5f, 2.f}) {
        for (int phase = 0; phase < 4; ++phase) {
            begin_frame(ctx, {.viewport_w=520, .viewport_h=120, .dpi_scale=dpi, .dt_seconds=1.f/60.f,
                              .pointer_pos=phase ? Vec2{22,12} : Vec2{-1,-1}});
            const bool moving = phase == 2;
            if (moving) push_layer({.translate={.25f,.4f}, .animating=true});
            begin_box({.id=id("quality.ink"), .width=Sizing::fixed(220), .height=Sizing::fixed(32),
                       .padding=Padding::xy(8.f,0.f), .align_y=AlignY::Center,
                       .background=Color::white(), .border_color=Color::black(), .border_width=1.f,
                       .radius=Corners::all(6), .hover_background=Color::rgb_hex(0xE5EBFA), .animate_layout=true});
            text(str_lit("Library 018"), {.font_size_px=14, .wrap=false});
            end_box();
            if (moving) pop_layer();
            end_frame(ctx);
            unsigned bitmaps = 0, outlines = 0;
            for (const auto& p : frame_prims(ctx)) {
                const auto kind = static_cast<PrimKind>(p.style.x & 15u);
                if (kind == PrimKind::Glyph) {
                    ++bitmaps;
                    check(p.bounds.x == std::round(p.bounds.x) && p.bounds.y == std::round(p.bounds.y), __LINE__);
                }
                if (kind == PrimKind::SlugGlyph) ++outlines;
            }
            check(moving ? outlines > 0 && !bitmaps : bitmaps > 0 && !outlines, __LINE__);
        }
    }
    // A static fractional translation and its equivalent in layout space
    // must produce the same glyph quads and clip edges. Include rich ASCII:
    // its fast path must follow the same raster policy as a shaped run.
    for (float dpi : {1.f, 1.25f, 1.5f, 2.f}) {
        Vec4 quads[24]{};
        unsigned before = 0;
        for (bool layer : {false, true}) {
            begin_frame(ctx, {.viewport_w=540,.viewport_h=128,.dpi_scale=dpi});
            constexpr float left = 7.375f;
            box({.width=Sizing::fixed(layer ? 0.f : left),.height=Sizing::fixed(1)});
            if (layer) push_layer({.translate={left,0}});
            begin_box({.width=Sizing::fixed(240),.height=Sizing::fixed(44),.clip_children=true});
            text(str_lit("Read"), {.font_size_px=14,.wrap=false});
            text_spans({{.text=str_lit("Inbox"),.font_size_px=14}});
            end_box();
            if (layer) pop_layer();
            end_frame(ctx);
            unsigned count = 0;
            for (const auto& p : frame_prims(ctx)) {
                const auto kind = static_cast<PrimKind>(p.style.x & 15u);
                if (kind == PrimKind::SlugGlyph) check(false, __LINE__);
                if (kind != PrimKind::Glyph) continue;
                if (count >= 24u) { check(false, __LINE__); break; }
                if (!layer) quads[count] = p.bounds;
                check(p.bounds.x == std::round(p.bounds.x) && p.bounds.y == std::round(p.bounds.y), __LINE__);
                check(p.clip.x == std::round(left*dpi), __LINE__);
                check(p.bounds.x == quads[count].x && p.bounds.y == quads[count].y, __LINE__);
                ++count;
            }
            if (!layer) before = count;
            check(count == 9u && count == before, __LINE__);
        }
    }
    check(!set_font_tabular_numbers(nullptr,kFontSans,true),__LINE__);
    check(!set_font_tabular_numbers(ctx,kMaxFontSlots,true),__LINE__);
    // The bundled metric-only font is deliberately proportional with tnum off.
    // Do not use a system font here: equal widths alone also pass on monospace,
    // missing glyphs, font fallback, or a no-op feature toggle.
    const uint16_t digits=load_font_file(ctx,ETCH_TEST_TNUM_FONT);
    if (digits==kInvalidFont) {
        std::fprintf(stderr,"could not load tnum test font: %s\n",ETCH_TEST_TNUM_FONT);
        destroy_context(ctx);set_current_context(nullptr);return false;
    }
    float widths[3][10]{};
    for (int pass=0;pass<3;++pass) {
        check(set_font_tabular_numbers(ctx,digits,pass==1),__LINE__);
        begin_frame(ctx,{.viewport_w=400,.viewport_h=200});
        for (int i=0;i<10;++i) {
            const char digit=static_cast<char>('0'+i);
            const float w=measure_text({&digit,1,false},digits,20).x;
            widths[pass][i]=w;
            check(std::isfinite(w) && w>0.f,__LINE__);
        }
        check(!set_font_tabular_numbers(ctx,digits,pass!=1),__LINE__);
        end_frame(ctx);
    }
    for (int i=0;i<10;++i) {
        if (i) check(widths[0][i]>widths[0][i-1]+.1f,__LINE__);
        check(std::fabs(widths[1][i]-widths[1][0])<.02f,__LINE__);
        check(widths[1][i]>widths[0][i]+.5f,__LINE__);
        check(std::fabs(widths[2][i]-widths[0][i])<.02f,__LINE__);
    }
    std::printf("tnum digits 0/9 widths (20 px): off %.2f/%.2f, on %.2f/%.2f, restored %.2f/%.2f\n",
                widths[0][0],widths[0][9],widths[1][0],widths[1][9],widths[2][0],widths[2][9]);
#if defined(_WIN32)
    check(is_font_loaded(ctx,kFontSemiBold),__LINE__);
#endif
#if defined(_WIN32)
    TextBuffer buffer={};
    check(init_text_buffer(&buffer,str_lit("iiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiii")),__LINE__);
    double scroll_max[2]={};
    for (int pass=0;pass<2;++pass) {
        check(load_font_file(ctx,pass==0?"C:/Windows/Fonts/arial.ttf":"C:/Windows/Fonts/consola.ttf",3)==3,__LINE__);
        for (int frame=0;frame<3;++frame) {
            begin_frame(ctx,{.viewport_w=400,.viewport_h=200});
            code_editor({.id=id("quality.wrap"),.buffer=&buffer,.width=Sizing::fixed(120),.height=Sizing::fixed(40),
                .font_size_px=16,.font_id=3,.show_line_numbers=false,.word_wrap=true,.tokenizer=nullptr});
            end_frame(ctx);
        }
        set_virtual_list_scroll_offset(id("quality.wrap"),1e9);
        scroll_max[pass]=virtual_list_scroll_offset(id("quality.wrap"));
    }
    check(scroll_max[1]>scroll_max[0]+20,__LINE__);
    free_text_buffer(&buffer);
#endif
    // Fonts supplied by an application also occupy the named weight slots.
    check(kFontMedium==ETCH_FONT_MEDIUM && kFontSemiBold==ETCH_FONT_SEMIBOLD,__LINE__);
    for (float dpi : {1.0f,1.5f,2.0f}) {
        begin_frame(ctx,{.viewport_w=400,.viewport_h=250,.dpi_scale=dpi});
        begin_box({.width=Sizing::fixed(100),.height=Sizing::fixed(100),
            .background=Color::rgb_hex(0x102030),.border_color=Color::white(),.border_width=1,
            .radius=Corners::all(24),.clip_children=true,.continuous_corners=true,
            .shadows={ShadowLayer{.offset={0,12},.blur_px=12,.spread_px=-6,.color=Color::rgb_hex(0x203040)}},
            .shadow_count=1u});
        draw_rect({.rect={0,0,100,100},.fill=Color::rgb_hex(0x304050)});
        draw_text({.text=str_lit("600"),.font_id=kFontSemiBold});
        end_box();end_frame(ctx);
        bool shadow=false,child=false,border=false;
        for (const auto& p:frame_prims(ctx)) {
            if ((p.style.x&15u)==uint32_t(PrimKind::Shadow)) {
                shadow=true;check(p.bounds.x==6*dpi && p.bounds.y==18*dpi && p.bounds.z==88*dpi,__LINE__);
                check((p.style.x&(uint32_t(PrimFlag_Continuous)<<4))!=0,__LINE__);
            }
            if (p.style.y==Color::rgb_hex(0x304050).pack_rgba8()) {
                child=true;check((p.style.x&(1u<<19))!=0 && (p.style.x>>20)==uint32_t(24*dpi*4),__LINE__);
            }
            if (p.style.z==Color::white().pack_rgba8()) {
                border=true;check((p.style.x&(uint32_t(PrimFlag_Continuous)<<4))!=0,__LINE__);
            }
        }
        check(shadow && child && border,__LINE__);
    }
    const TableColumnDesc column={.title=str_lit("Header"),.sortable=false};
    uint32_t lines[2]={};float height[2]={};
    for (int pass=0;pass<2;++pass) {
        begin_frame(ctx,{.viewport_w=400,.viewport_h=200});
        begin_table({.id=id("quality.table"),.columns={&column,1},.width=Sizing::fixed(200),
            .height=Sizing::fixed(100),.show_column_lines=pass==0,.header_font_size_px=pass==0?12.0f:18.0f});
        end_table();end_frame(ctx);
        for (const auto& p:frame_prims(ctx)) {
            if ((p.style.x&15u)==uint32_t(PrimKind::BezierWire)) ++lines[pass];
            if ((p.style.x&15u)==uint32_t(PrimKind::SlugGlyph) || (p.style.x&15u)==uint32_t(PrimKind::Glyph)) height[pass]=std::fmax(height[pass],p.bounds.w);
        }
    }
    check(lines[0]==lines[1]+1 && height[0]>0 && height[1]>height[0],__LINE__);
    check(etch_table_desc_default().show_column_lines && etch_table_desc_default().header_font_size_px==12,__LINE__);
    check(!etch_box_desc_default().continuous_corners && etch_box_desc_default().shadow_count==0u,__LINE__);
    destroy_context(ctx);set_current_context(nullptr);return ok;
}

inline bool verify_visual_quality_gpu() noexcept {
    using namespace etch;
    Context* ctx=create_context({.headless=true});
    if (!ctx) return false;
    // Compare identical Slug runs with and without the public primitive darkening flag.
    set_hinted_small_text(ctx,false);
    begin_frame(ctx,{.viewport_w=460,.viewport_h=240});
    begin_box({.width=Sizing::fixed(460),.height=Sizing::fixed(240),.padding=Padding::all(10),.gap=20});
    for (bool continuous : {false,true}) {
        begin_box({.width=Sizing::fixed(80),.height=Sizing::fixed(80),.radius=Corners::all(32),
            .clip_children=true,.continuous_corners=continuous});
        draw_rect({.rect={0,0,80,80},.fill=Color::rgb_hex(0x163A2B)});
        end_box();
    }
    box({.width=Sizing::fixed(80),.height=Sizing::fixed(80),.background=Color::white(),
        .radius=Corners::all(24),.continuous_corners=true,
        .shadows={ShadowLayer{.offset={0,12},.blur_px=12,.spread_px=-6,.color=Color::rgba8(0,0,0,100)}},
        .shadow_count=1u});
    box({.width=Sizing::fixed(80),.height=Sizing::fixed(80),.background=Color::rgb_hex(0x163A2B),
        .radius=Corners::all(32),.backdrop_blur=8,.continuous_corners=true});
    draw_text({.text=str_lit("Small dark text 0123456789"),.pos={10,115},.size=13,.color=Color::rgba8(0,0,0,255)});
    draw_text({.text=str_lit("Small dark text 0123456789"),.pos={10,145},.size=13,.color=Color::rgba8(0,0,0,255)});
    end_box();end_frame(ctx);
    for (const auto& p:frame_prims(ctx)) if ((p.style.x&15u)==uint32_t(PrimKind::SlugGlyph) && p.bounds.y>140)
        const_cast<Prim&>(p).style.x &= ~(uint32_t(PrimFlag_StemDarken)<<4);
    rebuild_gpu_batches_for_test(ctx);
    const char* output="quality-surfaces.png";
    bool ok=render_headless_png(ctx,460,240,output,Color::white());
    SDL_Surface* surface=ok?SDL_LoadPNG(output):nullptr;
    if (surface) {
        Uint8 r=0,g=0,b=0,a=0;
        ok &= SDL_ReadSurfacePixel(surface,18,18,&r,&g,&b,&a) && r>240;
        ok &= SDL_ReadSurfacePixel(surface,118,18,&r,&g,&b,&a) && r<60;
        ok &= SDL_ReadSurfacePixel(surface,318,18,&r,&g,&b,&a) && r<60;
        Uint8 top=0,bottom=0;
        ok &= SDL_ReadSurfacePixel(surface,250,5,&top,&g,&b,&a);
        ok &= SDL_ReadSurfacePixel(surface,250,96,&bottom,&g,&b,&a) && bottom+8<top;
        uint32_t dark_ink=0,plain_ink=0;
        for (int y=112;y<138;++y) for (int x=10;x<220;++x) {
            SDL_ReadSurfacePixel(surface,x,y,&r,&g,&b,&a);dark_ink+=255-r;
            SDL_ReadSurfacePixel(surface,x,y+30,&r,&g,&b,&a);plain_ink+=255-r;
        }
        ok &= dark_ink>plain_ink;
        SDL_DestroySurface(surface);
    } else ok=false;
    std::remove(output);
    if (!ok) std::fprintf(stderr,"visual quality GPU checks failed\n");
    destroy_context(ctx);set_current_context(nullptr);return ok;
}
