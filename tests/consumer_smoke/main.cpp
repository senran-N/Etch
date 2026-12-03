#include <etch/etch.h>

#if __has_include("etch_testing.h") || __has_include("clay.h") || \
    __has_include("stb_truetype.h") || __has_include("etch_uber_vs_spv.h")
#error "Etch exposes private headers to consumers"
#endif

int main() {
    if (etch::font_metrics().ascent != 0) return 1;

    if (ETCH_ABI_VERSION != 1u || ETCH_VERSION_STRING[0] == '\0') return 1;
    const auto seed=etch::Color::oklch(.6f,.15f,240.f);
    const auto seeded=etch::Theme::from_seed(seed);
    if (seeded.on_primary.a!=255 || etch::Color::lerp_oklab(seed,seed,.5f).pack_rgba8()!=seed.pack_rgba8() || etch::SpringSpec::fluid().response<=0) return 1;
    etch::Arena arena = etch::arena_create(256);
    const bool allocated = arena.alloc<uint32_t>(4) != nullptr;
    etch::arena_destroy(&arena);
    if (!allocated) return 1;

    etch::Context* ctx = etch::create_context({.headless = true});
    if (!ctx) return 1;
    const auto icon = etch::register_svg_stroke_icon(ctx, etch::str_lit("M4 12h16"));
    if (!etch::is_icon_loaded(ctx, icon)) return 1;
    etch::begin_frame(ctx, {.viewport_w = 64, .viewport_h = 64});
    etch::set_time_scale(ctx,.2f);
    const auto pr=etch::presence(etch::id("presence"),true);
    if(!pr.visible) return 1;
    etch::push_layer({.opacity=.5f});
    etch::pop_layer();
    etch::box({.id = etch::id("smoke"),
        .width = etch::Sizing::fixed(32), .height = etch::Sizing::fixed(32)});
    etch::begin_box({.width=etch::Sizing::fixed(32),.height=etch::Sizing::fixed(32),.border_beam={.color=etch::Color::white()},.top_rim_alpha=.2f,.scroll_fade_px=12});
    etch::draw_mesh_rect({.rect={0,0,16,16},.color_tl=seed,.color_tr=seed,.color_br=seed,.color_bl=seed});
    etch::draw_border_beam({.rect={0,0,16,16},.beam={.color=seed}});
    etch::punch_hole({.rect={4,4,8,8}});
    etch::end_box();
    if(etch::update_texture_region_rgba(nullptr,nullptr,0,0,1,1,nullptr)) return 1;
    const etch::TerminalCell cells[2]={};
    etch::terminal_grid({.id=etch::id("terminal"),.cells=cells,.columns=2,.rows=1});
    etch::request_text_input(etch::id("terminal"), {0, 0, 2, 16});
    if (etch::typed_text(etch::id("terminal")).length != 0u) return 1;
    if (etch::scroll_delta().y != 0.0f || etch::scroll_max(etch::id("smoke")).y != 0.0f) return 1;
    bool sheet_open = false;
    if(etch::begin_sheet({.id=etch::id("sheet"),.open=&sheet_open}))etch::end_sheet();
    if(etch::eval_shader_surface(ctx,0,{})!=nullptr)return 1;
    etch::box({.border_color = seed, .border_sides = {.bottom = 1}, .border_dash_px = 3});
    etch::text_spans({{.text = etch::str_lit("file"), .font_id = etch::kFontItalic, .icon_id = icon, .padding_y = 2}});
    char input[] = "@file";
    const etch::TextInputHighlight highlights[] = {{.byte_length = 5, .background = seed}};
    if (etch::text_input({.buffer = input, .capacity = sizeof(input), .suppress_popup_keys = true, .highlights = highlights}).byte_length != 5) return 1;
    if (etch::is_window_minimized(ctx)) return 1;
    if (etch::load_system_font(ctx, etch::str_lit("Segoe UI"), etch::FontWeight::Regular) == etch::kInvalidFont) return 1;
    etch::box({.width = etch::Sizing::fixed(32), .height = etch::Sizing::fixed(32), .clip_children = true, .edge_fade = {.top = 4.0f, .bottom = 4.0f}});
    etch::begin_box({.width = etch::Sizing::fixed(32), .height = etch::Sizing::fixed(32)});
    etch::draw_text({.text = etch::str_lit("S"), .shadow_color = seed, .shadow_offset = {1.0f, 1.0f}, .shadow_blur = 2.0f});
    etch::end_box();
    etch::end_frame(ctx);
    etch::destroy_shader_surface(ctx,0);
    etch::ElementGeometry geometry;
    if (!etch::element_geometry(etch::id("smoke"), &geometry) || etch::element_geometry(0, nullptr)) return 1;
    const bool found = etch::find_a11y_node(etch::id("smoke"), ctx) != nullptr;
    etch::destroy_context(ctx);
    etch::set_current_context(nullptr);
    return found ? 0 : 1;
}
