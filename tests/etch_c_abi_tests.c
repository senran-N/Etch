#include "etch/etch_c.h"
#include <SDL3/SDL_events.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(ETCH_CMAKE_VERSION_MAJOR)
#define ETCH_EXPECTED_VERSION_STRING \
    ETCH_VERSION_STR(ETCH_CMAKE_VERSION_MAJOR) "." \
    ETCH_VERSION_STR(ETCH_CMAKE_VERSION_MINOR) "." \
    ETCH_VERSION_STR(ETCH_CMAKE_VERSION_PATCH)
#else
#define ETCH_EXPECTED_VERSION_STRING ETCH_VERSION_STRING
#endif

typedef char c_chk_v4[(sizeof(EtchVec4) == 16u) ? 1 : -1];
typedef char c_chk_u4[(sizeof(EtchUint4) == 16u) ? 1 : -1];
typedef char c_chk_pr[(sizeof(EtchPrim) == 64u) ? 1 : -1];
typedef char c_chk_gl[(sizeof(EtchGlobalsUniform) == 32u) ? 1 : -1];

static void c_after_layout(EtchRect bounds,void* user_data) {
    uint32_t* calls=(uint32_t*)user_data;
    if(bounds.w>0 && bounds.h>0)++*calls;
}

typedef struct CustomTokState {
    uint32_t calls;
    uint32_t last_line;
} CustomTokState;

static uint32_t c_custom_tokenizer(
    uint32_t line_index,
    EtchStr line,
    EtchSyntaxToken* out_tokens,
    uint32_t max_tokens,
    void* user_data)
{
    CustomTokState* st = (CustomTokState*)user_data;
    if (st) {
        st->calls += 1u;
        st->last_line = line_index;
    }
    if (out_tokens && max_tokens > 0u && line.length > 0u) {
        EtchSyntaxToken tok;
        tok.byte_start = 0u;
        tok.byte_end = line.length;
        tok.color = etch_rgb_hex(0x38BDF8u, 255u);
        tok.font_id = ETCH_FONT_MONO;
        out_tokens[0] = tok;
        return 1u;
    }
    return 0u;
}

typedef struct CustomMeasureState {
    uint32_t calls;
} CustomMeasureState;

static float c_custom_row_height(uint32_t index, void* user_data) {
    CustomMeasureState* st = (CustomMeasureState*)user_data;
    if (st) {
        st->calls += 1u;
    }
    return 20.0f + (float)(index % 3u) * 4.0f;
}

static bool c_line_decorator(uint32_t line_index, EtchCodeLineDecoration* out_dec, void* user_data) {
    uint32_t* calls = (uint32_t*)user_data;
    if (calls) ++(*calls);
    if (line_index == 0u && out_dec) {
        out_dec->row_bg = (EtchColor){ 60u, 180u, 80u, 24u };
        out_dec->gutter_bar_color = (EtchColor){ 63u, 185u, 80u, 255u };
        out_dec->gutter_tag = ETCH_STR_LIT("a91f");
        return true;
    }
    return false;
}

#if defined(ETCH_CMAKE_VERSION_MAJOR)
#if ETCH_VERSION_MAJOR != ETCH_CMAKE_VERSION_MAJOR || \
    ETCH_VERSION_MINOR != ETCH_CMAKE_VERSION_MINOR || \
    ETCH_VERSION_PATCH != ETCH_CMAKE_VERSION_PATCH
#error "etch_c.h version macros disagree with CMake project VERSION"
#endif
#endif

static bool test_abi_and_arena(void) {
    const char* ver = ETCH_VERSION_STRING;
    if (strcmp(ver, ETCH_EXPECTED_VERSION_STRING) != 0) {
        return false;
    }

    EtchArena a = etch_arena_create(256u);
    if (!a.base || a.capacity < 256u) {
        etch_arena_destroy(&a);
        return false;
    }
    if (etch_arena_alloc_bytes(&a, 16u, 3u) != NULL) {
        etch_arena_destroy(&a);
        return false;
    }
    void* p0 = etch_arena_alloc_bytes(&a, 32u, 16u);
    const size_t mark = etch_arena_mark(&a);
    EtchStr s = etch_arena_push_str(&a, "hello", 5u);
    bool ok = (p0 != NULL) && s.chars != NULL && s.length == 5u && strncmp(s.chars, "hello", 5u) == 0;
    ok = ok && etch_arena_push_str(&a, NULL, 1u).chars == NULL;
    etch_arena_rewind(&a, mark);
    ok = ok && (etch_arena_mark(&a) == mark);
    etch_arena_reset(&a);
    ok = ok && (etch_arena_mark(&a) == 0u);
    etch_arena_destroy(&a);

    uint8_t stack_buf[64];
    EtchArena b = etch_arena_from_buffer(stack_buf, sizeof(stack_buf));
    ok = ok && (etch_arena_alloc_bytes(&b, 16u, 8u) != NULL);
    return ok;
}

static bool test_layout_widgets_and_a11y(EtchContext* ctx) {
    const EtchColor seed=etch_color_oklch(.62795536f,.25768331f,29.233885f,1.f);
    if(seed.r!=255 || seed.g>1 || seed.b>1 || etch_theme_from_seed(seed,true,1.f).on_primary.a!=255 ||
       etch_color_lerp_oklab(seed,seed,.5f).r!=255 || etch_spring_spec_snappy().response<=0 ||
       etch_spring_spec_fluid().response<=0 || etch_spring_spec_bouncy().damping_ratio>=1 || etch_spring_spec_gentle().response<=0) return false;
    const EtchTheme dark = etch_theme_dark();
    const EtchTheme light = etch_theme_light();
    const EtchTheme hc = etch_theme_high_contrast();
    const EtchTheme ind = etch_theme_industrial();
    if (dark.id != ETCH_THEME_DARK || light.id != ETCH_THEME_LIGHT ||
        hc.id != ETCH_THEME_HIGH_CONTRAST || ind.id != ETCH_THEME_INDUSTRIAL) {
        return false;
    }
    etch_set_theme(&light, ctx);
    bool ok = (etch_get_theme(ctx).id == ETCH_THEME_LIGHT);
    etch_push_theme(&ind);
    etch_pop_theme();
    etch_set_theme(&dark, ctx);

    bool checked = false;
    bool toggled = true;
    float slider_val = 0.5f;
    int combo_idx = 0;
    const EtchStr combo_items[2] = { ETCH_STR_LIT("Alpha"), ETCH_STR_LIT("Beta") };
    char input_buf[128] = "Soft wrap test text inside a narrow C99 container";

    const EtchToneColors warning = etch_tone_colors(&dark, ETCH_TONE_WARNING);
    if (etch_color_contrast(warning.ink, warning.surface) < 4.5f ||
        etch_type_metrics(ETCH_TYPE_DISPLAY).size <= etch_type_metrics(ETCH_TYPE_TITLE).size ||
        etch_surface_style(&dark, ETCH_MATERIAL_PANEL).elevation != ETCH_ELEVATION_NONE ||
        etch_motion_recipe(ETCH_MOTION_VIEW).scale != 1.f) return false;
    const EtchControlMetrics regular = etch_control_metrics(ETCH_CONTROL_REGULAR, false);
    EtchButtonDesc b = etch_button_desc_default();
    EtchBoxDesc shell;
    if (regular.height != b.height.value || regular.height != etch_text_input_desc_default().height.value ||
        etch_control_metrics(ETCH_CONTROL_SMALL, true).height < regular.height) return false;
    b.variant = ETCH_BUTTON_GHOST;
    const EtchColor ink = etch_button_base_init(&shell, sizeof(shell), &b, dark.accent);
    if (shell.struct_size != sizeof(shell) || !shell.focusable || shell.border_width != 0.f ||
        etch_color_pack_rgba8(shell.background) != etch_color_pack_rgba8(dark.accent) ||
        etch_color_pack_rgba8(ink) != etch_color_pack_rgba8(etch_color_readable_on(dark.accent)) ||
        etch_color_readable_on(etch_rgba8(255,255,255,255)).r != 0 ||
        etch_color_readable_on(etch_rgba8(0,0,0,255)).r != 255) return false;
    b.disabled = true;
    (void)etch_button_base_init(&shell, sizeof(shell), &b, dark.accent);
    if (shell.background.a || shell.hover_background.a || shell.press_background.a || shell.focusable) return false;
    b.disabled = false;
    shell.press_background = etch_rgba8(1,2,3,4);
    const uint32_t prev_size = (uint32_t)offsetof(EtchBoxDesc, press_background);
    (void)etch_button_base_init(&shell, prev_size, &b, dark.accent);
    if (shell.struct_size != prev_size || shell.press_background.a != 4) return false;

    const uint32_t btn_id = etch_id("c_btn");
    const uint32_t chk_id = etch_id("c_chk");

    EtchFrameDesc fd = etch_frame_desc_default();
    fd.viewport_w = 640u;
    fd.viewport_h = 480u;
    etch_begin_frame(ctx, &fd);
    etch_set_time_scale(ctx,1.f);
    const EtchLayerDesc motion_layer=etch_layer_desc_default();
    etch_push_layer(&motion_layer);etch_pop_layer();
    if(!etch_presence(etch_id("c_presence"),true,etch_spring_spec_fluid()).visible) return false;


    EtchBoxDesc root_d = etch_box_desc_default();
    root_d.id = etch_id("c_root");
    root_d.width = etch_sizing_fixed(640.0f);
    root_d.height = etch_sizing_fixed(480.0f);
    root_d.axis = ETCH_AXIS_COL;
    root_d.gap = 8.0f;
    etch_begin_box(&root_d);

    EtchGridTrack tracks[2] = {
        etch_grid_px(180.0f),
        etch_grid_fr(1.0f, 0.0f, 0.0f)
    };
    EtchBoxDesc grid_d = etch_box_desc_default();
    grid_d.id = etch_id("c_grid");
    grid_d.width = etch_sizing_grow(0.0f, 0.0f);
    grid_d.height = etch_sizing_fixed(80.0f);
    grid_d.grid_columns = 2u;
    grid_d.grid_tracks = tracks;
    grid_d.grid_track_count = 2u;
    etch_begin_box(&grid_d);

    EtchTextDesc td = etch_text_desc_default();
    etch_text(ETCH_STR_LIT("Header"), &td);

    EtchTextSpan spans[2];
    spans[0] = etch_text_span_default();
    spans[0].text = ETCH_STR_LIT("PartA ");
    spans[1] = etch_text_span_default();
    spans[1].text = ETCH_STR_LIT("PartB");
    spans[1].color = etch_rgb_hex(0x38BDF8u, 255u);
    EtchRichTextDesc rtd = etch_rich_text_desc_default();
    etch_text_spans(spans, 2u, &rtd);
    etch_end_box();

    EtchCollapsibleDesc col_d = etch_collapsible_desc_default();
    col_d.id = etch_id("c_col");
    col_d.title = ETCH_STR_LIT("Details");
    EtchCollapsibleResult col_r = etch_begin_collapsible(&col_d);
    if (col_r.visible) {
        EtchButtonDesc bd = etch_button_desc_default();
        bd.id = btn_id;
        bd.label = ETCH_STR_LIT("PressMe");
        (void)etch_button(&bd);

        EtchCheckboxDesc cd = etch_checkbox_desc_default();
        cd.id = chk_id;
        cd.label = ETCH_STR_LIT("Check");
        cd.checked = &checked;
        (void)etch_checkbox(&cd);
        etch_end_collapsible();
    }

    EtchToggleSwitchDesc tsd = etch_toggle_switch_desc_default();
    tsd.id = etch_id("c_toggle");
    tsd.label = ETCH_STR_LIT("Switch");
    tsd.value = &toggled;
    (void)etch_toggle_switch(&tsd);

    EtchSliderDesc sld = etch_slider_desc_default();
    sld.id = etch_id("c_slider");
    sld.label = ETCH_STR_LIT("Gain");
    sld.value = &slider_val;
    (void)etch_slider(&sld);

    EtchComboBoxDesc cbd = etch_combo_box_desc_default();
    cbd.id = etch_id("c_combo");
    cbd.label = ETCH_STR_LIT("Mode");
    cbd.selected_index = &combo_idx;
    cbd.items = combo_items;
    cbd.item_count = 2u;
    (void)etch_combo_box(&cbd);

    EtchTextInputDesc tid = etch_text_input_desc_default();
    tid.id = etch_id("c_input");
    tid.buffer = input_buf;
    tid.capacity = sizeof(input_buf);
    tid.width = etch_sizing_fixed(180.0f);
    tid.height = etch_sizing_fixed(64.0f);
    tid.multiline = true;
    tid.word_wrap = true;
    (void)etch_text_input(&tid);

    EtchBoxDesc draw_box = etch_box_desc_default();
    draw_box.id = etch_id("c_draw");
    draw_box.width = etch_sizing_fixed(120.0f);
    draw_box.height = etch_sizing_fixed(60.0f);
    etch_begin_box(&draw_box);
    uint32_t layout_calls=0;
    etch_draw_after_layout(c_after_layout,&layout_calls,false);
    EtchRectDrawDesc rdd = etch_rect_draw_desc_default();
    rdd.rect = etch_rect(4.0f, 4.0f, 24.0f, 24.0f);
    rdd.fill = etch_rgb_hex(0x22D3EEu, 255u);
    etch_draw_rect(&rdd);
    EtchLineDesc ldd = etch_line_draw_desc_default();
    ldd.from = etch_vec2(0.0f, 0.0f);
    ldd.to = etch_vec2(40.0f, 20.0f);
    etch_draw_line(&ldd);
    const EtchVec2 poly_pts[3] = { etch_vec2(0.0f, 0.0f), etch_vec2(20.0f, 0.0f), etch_vec2(10.0f, 20.0f) };
    EtchPolylineDesc pld = etch_polyline_desc_default();
    pld.points = poly_pts;
    pld.point_count = 3u;
    pld.closed = true;
    etch_draw_polyline(&pld);
    EtchFilledPolygonDesc fpg = etch_filled_polygon_desc_default();
    fpg.points = poly_pts;
    fpg.point_count = 3u;
    fpg.fill = etch_color_white(200u);
    etch_draw_filled_polygon(&fpg);
    EtchFilledPathDesc fpd = etch_filled_path_desc_default();
    fpd.svg_path_d = ETCH_STR_LIT("M 0 0 L 16 0 L 16 16 Z");
    fpd.fill = etch_rgb_hex(0xF59E0Bu, 255u);
    etch_draw_filled_path(&fpd);
    EtchRingDesc rgd = etch_ring_desc_default();
    rgd.center = etch_vec2(80.0f, 30.0f);
    rgd.radius = 12.0f;
    rgd.thickness = 3.0f;
    rgd.start_angle_rad = 0.0f;
    rgd.sweep_angle_rad = 3.14f;
    etch_draw_ring(&rgd);
    etch_end_box();

    etch_end_box();
    etch_end_frame(ctx);
    if(layout_calls!=1)return 1;

    const uint32_t prim_count = etch_frame_prim_count(ctx);
    EtchPrim prim0;
    ok = ok && (prim_count > 0u) && etch_get_frame_prim(ctx, 0u, &prim0);
    const EtchFrameStats stats = etch_frame_stats(ctx);
    ok = ok && (stats.prim_capacity >= 64u);

    const uint32_t a11y_count = etch_a11y_node_count(ctx, NULL);
    EtchA11yNode btn_node;
    memset(&btn_node, 0, sizeof(btn_node));
    ok = ok && (a11y_count > 0u) && etch_find_a11y_node(btn_id, &btn_node, ctx, NULL);
    ok = ok && (btn_node.role == ETCH_A11Y_BUTTON) && (strcmp(etch_a11y_role_name(btn_node.role), "Button") == 0);
    ok = ok && etch_perform_a11y_action(chk_id, ETCH_A11Y_ACT_PRESS, 0.0f, etch_str_n(NULL, 0u, false), ctx, NULL);

    etch_begin_frame(ctx, &fd);
    etch_begin_box(&root_d);
    EtchCheckboxDesc cd2 = etch_checkbox_desc_default();
    cd2.id = chk_id;
    cd2.label = ETCH_STR_LIT("Check");
    cd2.checked = &checked;
    const bool chk_toggled = etch_checkbox(&cd2);
    etch_end_box();
    etch_end_frame(ctx);

    etch_push_id(10u);
    const uint32_t sid_a = etch_scoped_id_str(ETCH_STR_LIT("item"));
    etch_pop_id();
    etch_push_id(20u);
    const uint32_t sid_b = etch_scoped_id_str(ETCH_STR_LIT("item"));
    etch_pop_id();
    ok = ok && (sid_a != 0u) && (sid_b != 0u) && (sid_a != sid_b);
    ok = ok && !etch_consume_key_pressed(0u, false) && !etch_consume_shortcut(0u, 0u, false);

    return ok && chk_toggled && checked;
}

static bool test_text_buffer_and_code_editor(EtchContext* ctx) {
    EtchTextBuffer* tb = etch_create_text_buffer(ETCH_STR_LIT("int a = 1;\nreturn a;"), 0u);
    if (!tb) {
        return false;
    }
    bool ok = (etch_text_buffer_line_count(tb) == 2u);
    const uint64_t revision = etch_text_buffer_revision(tb);
    {
        const EtchTextEdit patch[] = {{0u, 0u, ETCH_STR_LIT("头")}, {1u, 1u, ETCH_STR_LIT("尾")}};
        ok = ok && etch_text_buffer_apply_edits(tb, revision, patch, 2u) &&
             !etch_text_buffer_apply_edits(tb, revision, patch, 2u) &&
             etch_text_buffer_undo(tb, NULL, NULL);
    }
    {
        const EtchTextDiagnostic diagnostic = {0u, 2u, ETCH_TEXT_DIAGNOSTIC_WARNING, ETCH_STR_LIT("warning")};
        ok = ok && etch_text_buffer_set_diagnostics(tb, etch_text_buffer_revision(tb), &diagnostic, 1u);
        etch_text_buffer_clear_diagnostics(tb);
    }
    const EtchTextUtf16Position start = etch_text_buffer_utf16_position(tb, 11u);
    ok = ok && start.line == 1u && start.character == 0u && etch_text_buffer_byte_from_utf16(tb, start) == 11u;
    const uint32_t len0 = etch_text_buffer_byte_length(tb);
    ok = ok && etch_text_buffer_replace(tb, len0, len0, ETCH_STR_LIT("\nint b = 2;"), true, len0, len0, len0 + 11u, len0 + 11u, 1u, 0.5);
    ok = ok && (etch_text_buffer_line_count(tb) == 3u) && etch_text_buffer_revision(tb) != revision;
    uint32_t cu = 0u;
    uint32_t an = 0u;
    ok = ok && etch_text_buffer_undo(tb, &cu, &an) && (etch_text_buffer_line_count(tb) == 2u);
    ok = ok && etch_text_buffer_redo(tb, &cu, &an) && (etch_text_buffer_line_count(tb) == 3u);

    CustomTokState custom_tok = { 0u, 0u };
    EtchFrameDesc fd = etch_frame_desc_default();
    fd.viewport_w = 640u;
    fd.viewport_h = 480u;
    etch_begin_frame(ctx, &fd);

    EtchBoxDesc col = etch_box_desc_default();
    col.id = etch_id("c_ed_box");
    col.width = etch_sizing_fixed(640.0f);
    col.height = etch_sizing_fixed(480.0f);
    col.axis = ETCH_AXIS_COL;
    etch_begin_box(&col);

    EtchCodeEditorDesc ed1 = etch_code_editor_desc_default();
    ed1.id = etch_id("c_ed_default");
    ed1.buffer = tb;
    ed1.width = etch_sizing_fixed(600.0f);
    ed1.height = etch_sizing_fixed(180.0f);
    const EtchCodeEditorResult r1 = etch_code_editor(&ed1);

    EtchCodeEditorDesc ed2 = etch_code_editor_desc_default();
    uint32_t c_dec_calls = 0u;
    ed2.id = etch_id("c_ed_custom");
    ed2.buffer = tb;
    ed2.width = etch_sizing_fixed(600.0f);
    ed2.height = etch_sizing_fixed(180.0f);
    ed2.tokenizer = c_custom_tokenizer;
    ed2.tokenizer_user_data = &custom_tok;
    ed2.line_decorator = c_line_decorator;
    ed2.line_decorator_user_data = &c_dec_calls;
    ed2.gutter_tag_width_px = 36.0f;
    const EtchCodeEditorResult r2 = etch_code_editor(&ed2);

    etch_end_box();
    etch_end_frame(ctx);

    const EtchClipboardImageData cimg = etch_get_clipboard_image(NULL);
    ok = ok && (r1.total_lines == 3u) && (r2.total_lines == 3u) && (custom_tok.calls > 0u) && (c_dec_calls > 0u) &&
         (cimg.bytes == NULL) && (cimg.size_bytes == 0u);
    etch_destroy_text_buffer(tb);
    return ok;
}

static bool c_text_range_is(EtchTextBuffer* tb, uint32_t start, EtchStr expected) {
    char bytes[16];
    return expected.length <= sizeof(bytes) &&
           etch_text_buffer_copy_range(tb, start, start + expected.length, bytes, sizeof(bytes)) == expected.length &&
           memcmp(bytes, expected.chars, expected.length) == 0;
}

static bool exercise_large_text_buffer(
    EtchContext* ctx, EtchTextBuffer* tb, uint32_t body, uint32_t near_word, uint32_t query_length, uint32_t editor_id)
{
    const uint32_t tail = 2u * (body + 1u);
    const uint32_t last = tail + 10u;
    const uint32_t end = last + 5u;
    const EtchStr word = ETCH_STR_LIT("markerword");
    const uint32_t right = body + 1u;
    EtchTextSearchMatch match;
    const EtchTextUtf16Position utf16 = etch_text_buffer_utf16_position(tb, tail + 6u);
    if (etch_text_buffer_byte_length(tb) != end || etch_text_buffer_line_count(tb) != 5u ||
        etch_text_buffer_line_start(tb, 1u) != right || etch_text_buffer_line_end(tb, 1u) != tail - 1u ||
        etch_text_buffer_line_start(tb, 3u) != last ||
        !c_text_range_is(tb, tail, ETCH_STR_LIT("A😀中z\nlast\n")) ||
        utf16.line != 2u || utf16.character != 3u ||
        etch_text_buffer_byte_from_utf16(tb, (EtchTextUtf16Position){2u, 2u}) != tail + 1u ||
        !etch_text_buffer_find(tb, word, 0u, true, true, &match) ||
        match.byte_start != near_word || match.byte_end != near_word + word.length ||
        etch_text_buffer_find(tb, word, match.byte_end, false, true, NULL)) {
        fprintf(stderr, "large text buffer initial coordinates or search failed\n");
        return false;
    }

    etch_set_current_context(NULL);
    const EtchStr borrowed = etch_text_buffer_line(tb, 0u, NULL);
    const EtchStr second = etch_text_buffer_line(tb, 1u, NULL);
    etch_set_current_context(ctx);
    const uint32_t dest = right + 3u;
    if (!borrowed.chars || borrowed.length != body || !second.chars || second.length != body ||
        second.chars[0] != 'y' || second.chars[body - 1u] != 'y' ||
        memcmp(borrowed.chars + near_word, word.chars, word.length) != 0 ||
        !etch_text_buffer_find(tb, etch_str_n(borrowed.chars + near_word, query_length, false),
            0u, true, true, &match) || match.byte_start != near_word || match.byte_end != near_word + query_length ||
        !etch_text_buffer_replace(tb, dest, dest + word.length,
            etch_str_n(borrowed.chars + near_word, word.length, false),
            true, 0u, 0u, dest + word.length, dest, 0u, 0.0) ||
        !c_text_range_is(tb, dest, word) ||
        !etch_text_buffer_undo(tb, NULL, NULL) || !c_text_range_is(tb, dest, ETCH_STR_LIT("yyyyyyyyyy")) ||
        !etch_text_buffer_redo(tb, NULL, NULL) || !c_text_range_is(tb, dest, word) ||
        !etch_text_buffer_undo(tb, NULL, NULL)) {
        fprintf(stderr, "large text buffer borrowed line or overwrite history failed\n");
        return false;
    }

    const EtchTextEdit patch[] = {
        {0u, 0u, ETCH_STR_LIT("X")},
        {0u, 0u, ETCH_STR_LIT("Y")},
        {last, last + 4u, ETCH_STR_LIT("done")},
    };
    const uint64_t revision = etch_text_buffer_revision(tb);
    uint32_t cursor = 0u, anchor = 0u;
    if (!etch_text_buffer_apply_edits(tb, revision, patch, 3u) ||
        etch_text_buffer_revision(tb) != revision + 1u ||
        etch_text_buffer_apply_edits(tb, revision, patch, 3u) ||
        !c_text_range_is(tb, 0u, ETCH_STR_LIT("XY")) ||
        !c_text_range_is(tb, last + 2u, ETCH_STR_LIT("done\n")) ||
        etch_text_buffer_line_start(tb, 2u) != tail + 2u ||
        !etch_text_buffer_undo(tb, &cursor, &anchor) || cursor != 0u || anchor != 0u ||
        !c_text_range_is(tb, last, ETCH_STR_LIT("last\n")) ||
        etch_text_buffer_byte_length(tb) != end ||
        !etch_text_buffer_redo(tb, &cursor, &anchor) || cursor != last + 6u || anchor != cursor ||
        !c_text_range_is(tb, 0u, ETCH_STR_LIT("XY")) ||
        !etch_text_buffer_undo(tb, NULL, NULL)) {
        fprintf(stderr, "large text buffer batch order, revision or history failed\n");
        return false;
    }

    if (!etch_text_buffer_replace(tb, end, end, ETCH_STR_LIT("Q"), true, end, end, end + 1u, end + 1u, 1u, 1.0) ||
        etch_text_buffer_redo(tb, NULL, NULL) ||
        !etch_text_buffer_replace(tb, end + 1u, end + 1u, ETCH_STR_LIT("R"), true,
            end + 1u, end + 1u, end + 2u, end + 2u, 1u, 1.1) ||
        !etch_text_buffer_undo(tb, &cursor, &anchor) || cursor != end || anchor != end ||
        etch_text_buffer_byte_length(tb) != end ||
        !etch_text_buffer_redo(tb, &cursor, &anchor) || cursor != end + 2u || anchor != cursor ||
        !c_text_range_is(tb, end, ETCH_STR_LIT("QR")) ||
        !etch_text_buffer_undo(tb, NULL, NULL)) {
        fprintf(stderr, "large text buffer grouped undo or history branch failed\n");
        return false;
    }

    const EtchTextEdit invalid[] = {{0u, 0u, ETCH_STR_LIT("X")}, {end, end, ETCH_STR_LIT("\xff")}};
    const uint64_t before_invalid = etch_text_buffer_revision(tb);
    if (etch_text_buffer_apply_edits(tb, before_invalid, invalid, 2u) ||
        etch_text_buffer_revision(tb) != before_invalid || !c_text_range_is(tb, 0u, ETCH_STR_LIT("x")) ||
        !etch_text_buffer_replace(tb, end, end, invalid[1].text, true, end, end, end + 1u, end + 1u, 0u, 0.0) ||
        !c_text_range_is(tb, end, invalid[1].text) || !etch_text_buffer_undo(tb, NULL, NULL) ||
        !etch_text_buffer_replace(tb, 0u, 0u, ETCH_STR_LIT("\r\n"), true, 0u, 0u, 1u, 1u, 0u, 0.0) ||
        etch_text_buffer_line_count(tb) != 6u || !c_text_range_is(tb, 0u, ETCH_STR_LIT("\nx")) ||
        !etch_text_buffer_undo(tb, NULL, NULL)) {
        fprintf(stderr, "large text buffer malformed input or CRLF edit failed\n");
        return false;
    }

    EtchFrameDesc frame = etch_frame_desc_default();
    frame.viewport_w = 640u;
    frame.viewport_h = 120u;
    etch_begin_frame(ctx, &frame);
    etch_code_editor_set_cursor(editor_id, tail + 5u, tail + 5u, true);
    etch_code_editor_scroll_to_line(editor_id, 2u, ETCH_ALIGN_Y_TOP);
    EtchCodeEditorDesc editor = etch_code_editor_desc_default();
    editor.id = editor_id;
    editor.buffer = tb;
    editor.width = etch_sizing_fixed(600.0f);
    editor.height = etch_sizing_fixed(44.0f);
    editor.language = ETCH_STR_LIT("cpp");
    const EtchCodeEditorResult result = etch_code_editor(&editor);
    etch_end_frame(ctx);
    return result.total_lines == 5u && result.first_visible_line == 2u &&
           result.cursor_line == 2u && result.cursor_col_byte == 5u;
}

static bool test_large_text_buffer(EtchContext* ctx) {
    const uint32_t body = 192u * 1024u;
    const uint32_t near_word = 64u * 1024u - 3u;
    const uint32_t query_length = 32u * 1024u;
    const EtchStr tail = ETCH_STR_LIT("A😀中z\r\nlast\r\n");
    const uint32_t size = 2u * (body + 2u) + tail.length;
    EtchArena fixture = etch_arena_create(size);
    char* bytes = (char*)etch_arena_alloc_bytes(&fixture, size, 1u);
    if (!bytes) {
        etch_arena_destroy(&fixture);
        return false;
    }
    memset(bytes, 'x', body);
    memcpy(bytes + 120u, "markerword", 10u);
    memcpy(bytes + near_word - 1u, " markerword ", 12u);
    bytes[near_word + query_length] = ' ';
    memcpy(bytes + body, "\r\n", 2u);
    memset(bytes + body + 2u, 'y', body);
    memcpy(bytes + 2u * body + 2u, "\r\n", 2u);
    memcpy(bytes + 2u * (body + 2u), tail.chars, tail.length);
    const EtchStr input = etch_str_n(bytes, size, false);
    EtchTextBuffer* tb = etch_create_text_buffer(input, 0u);
    const bool created = tb &&
        exercise_large_text_buffer(ctx, tb, body, near_word, query_length, etch_id("c_ed_large_create"));
    etch_destroy_text_buffer(tb);
    tb = etch_create_text_buffer(ETCH_STR_LIT("small"), 0u);
    const bool loaded = tb && etch_text_buffer_set(tb, input) &&
        exercise_large_text_buffer(ctx, tb, body, near_word, query_length, etch_id("c_ed_large_set"));
    etch_destroy_text_buffer(tb);
    etch_arena_destroy(&fixture);
    return created && loaded;
}

static bool c_text_line_offsets_match(
    EtchTextBuffer* tb, uint32_t rows, uint32_t width, uint32_t prefix_rows, uint32_t suffix_rows)
{
    const uint32_t newlines = rows + prefix_rows + suffix_rows;
    if (etch_text_buffer_line_count(tb) != newlines + 1u) return false;
    uint32_t random = 0x827ac55eu;
    for (uint32_t i = 0u; i < 8192u; ++i) {
        random = 1664525u * random + 1013904223u;
        const uint32_t line = random % (newlines + 1u);
        const uint32_t end_of_body = prefix_rows + rows;
        const uint32_t start = line < prefix_rows ? 2u * line :
            2u * prefix_rows + (line <= end_of_body ? (line - prefix_rows) * width :
                rows * width + (line - end_of_body) * 2u);
        const uint32_t line_width = line == newlines ? 0u : (line < prefix_rows || line >= end_of_body ? 1u : width - 1u);
        const EtchTextLineCol position = etch_text_buffer_line_col(tb, start);
        if (etch_text_buffer_line_start(tb, line) != start ||
            etch_text_buffer_line_end(tb, line) != start + line_width ||
            position.line != line || position.col_byte != 0u) return false;
    }
    return true;
}

static bool test_large_text_line_queries(void) {
    const EtchStr row = ETCH_STR_LIT("A中😀z 0123456789012345678901234567890123456789\n");
    const uint32_t rows = 32768u;
    const uint32_t size = rows * row.length;
    EtchArena fixture = etch_arena_create(size);
    char* bytes = (char*)etch_arena_alloc_bytes(&fixture, size, 1u);
    if (!bytes) {
        etch_arena_destroy(&fixture);
        return false;
    }
    for (uint32_t i = 0u; i < rows; ++i) memcpy(bytes + i * row.length, row.chars, row.length);
    EtchTextBuffer* tb = etch_create_text_buffer(etch_str_n(bytes, size, false), 0u);
    const EtchTextEdit patch[] = {
        {0u, 0u, ETCH_STR_LIT("h\n")},
        {0u, 0u, ETCH_STR_LIT("i\n")},
        {size, size, ETCH_STR_LIT("t\n")},
    };
    const bool ok = tb && c_text_line_offsets_match(tb, rows, row.length, 0u, 0u) &&
        etch_text_buffer_apply_edits(tb, etch_text_buffer_revision(tb), patch, 3u) &&
        c_text_line_offsets_match(tb, rows, row.length, 2u, 1u) &&
        etch_text_buffer_undo(tb, NULL, NULL) && c_text_line_offsets_match(tb, rows, row.length, 0u, 0u) &&
        etch_text_buffer_redo(tb, NULL, NULL) && c_text_line_offsets_match(tb, rows, row.length, 2u, 1u) &&
        etch_text_buffer_set(tb, etch_str_n(bytes, 2u * row.length, false)) &&
        c_text_line_offsets_match(tb, 2u, row.length, 0u, 0u);
    etch_destroy_text_buffer(tb);
    etch_arena_destroy(&fixture);
    return ok;
}

static bool test_containers_and_canvas(EtchContext* ctx) {
    const uint32_t vlist_id = etch_id("c_vlist");
    CustomMeasureState mstate = { 0u };
    EtchFrameDesc fd = etch_frame_desc_default();
    fd.viewport_w = 800u;
    fd.viewport_h = 600u;

    EtchVirtualListSlice slice;
    memset(&slice, 0, sizeof(slice));
    for (uint32_t pass = 0u; pass < 2u; ++pass) {
        etch_begin_frame(ctx, &fd);
        EtchBoxDesc root = etch_box_desc_default();
        root.id = etch_id("c_cont_root");
        root.width = etch_sizing_fixed(800.0f);
        root.height = etch_sizing_fixed(600.0f);
        root.axis = ETCH_AXIS_COL;
        etch_begin_box(&root);

        EtchVirtualListDesc vld = etch_virtual_list_desc_default();
        vld.id = vlist_id;
        vld.item_count = 1000000u;
        vld.item_height_px = 20.0f;
        vld.height = etch_sizing_fixed(160.0f);
        vld.variable_height = true;
        vld.measure_height_fn = c_custom_row_height;
        vld.measure_user_data = &mstate;
        vld.stick_to_bottom = false;
        slice = etch_begin_virtual_list(&vld);
        etch_end_virtual_list();
        etch_virtual_list_scroll_to_bottom(vlist_id, true);
        (void)etch_virtual_list_is_at_bottom(vlist_id);

        EtchTableColumnDesc cols[2];
        cols[0] = etch_table_column_desc_default();
        cols[0].id = etch_id("col_a");
        cols[0].title = ETCH_STR_LIT("ColA");
        cols[1] = etch_table_column_desc_default();
        cols[1].id = etch_id("col_b");
        cols[1].title = ETCH_STR_LIT("ColB");
        EtchTableDesc tbd = etch_table_desc_default();
        tbd.id = etch_id("c_table");
        tbd.columns = cols;
        tbd.column_count = 2u;
        tbd.item_count = 50u;
        tbd.show_column_lines = false;
        tbd.header_font_size_px = 14;
        tbd.height = etch_sizing_fixed(120.0f);
        const EtchTableResult tr = etch_begin_table(&tbd);
        uint32_t row_idx = 0u;
        if (etch_table_next_row(&row_idx, etch_color_theme_auto(), etch_color_theme_auto())) {
            if (etch_table_next_column()) {
                EtchTextDesc td = etch_text_desc_default();
                etch_text(ETCH_STR_LIT("Cell0"), &td);
            }
        }
        etch_end_table();

        EtchTableSpan spans[] = {
            {etch_id("span_right"), 0, 1, 2, 1},
            {etch_id("span_left"), 0, 0, 1, 1},
        };
        tbd.id = etch_id("c_span_table");
        tbd.spans = spans;
        tbd.span_count = 2u;
        tbd.span_row_count = 2u;
        if (!etch_begin_table(&tbd).opened) return false;
        etch_table_reveal_cell(0u, 0u);
        EtchTableDesc invalid = tbd;
        invalid.span_row_count = 1u;
        if (etch_begin_table(&invalid).opened) return false;
        EtchTableSpanCellInfo info = {0};
        bool spans_ok = etch_table_span_cell_count() == 2u &&
            etch_table_span_cell_info(0u, &info) && info.id == spans[0].id && info.row_span == 2u &&
            !etch_table_span_cell_info(0u, NULL) && !etch_table_span_cell_info(2u, &info);
        EtchTableSpanCellDesc cell = etch_table_span_cell_desc_default();
        cell.index = 1u;
        if (etch_table_begin_span_cell(&cell).id == spans[1].id) etch_table_end_span_cell();
        else spans_ok = false;
        etch_end_table();
        spans[1].column = 1u;
        if (etch_begin_table(&tbd).opened) { spans_ok = false; etch_end_table(); }
        spans[1].column = 0u;
        spans[1].row = 32767u;
        tbd.span_row_count = 32768u;
        if (etch_begin_table(&tbd).opened) { spans_ok = false; etch_end_table(); }
        if (!spans_ok) {
            fprintf(stderr, "invalid span table accepted or valid cell rejected\n");
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchTreeNodeDesc tnd = etch_tree_node_desc_default();
        tnd.id = etch_id("c_tree_root");
        tnd.label = ETCH_STR_LIT("Root");
        const EtchTreeNodeResult tnr = etch_begin_tree_node(&tnd);
        if (tnr.open) {
            etch_end_tree_node();
        }

        tnd.id = etch_id("c_tree_locked");
        tnd.default_open = true;
        const EtchTreeNodeResult locked = etch_begin_tree_node_ex(&tnd, true);
        if (!locked.open || locked.clicked || locked.toggled) {
            if (locked.open) etch_end_tree_node();
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }
        etch_end_tree_node();

        const uint32_t dock_id = etch_id("c_dock");
        if (!etch_dock_space_initialized(dock_id)) {
            const uint32_t root_leaf = etch_dock_reset_root(dock_id);
            EtchDockPaneDesc p0 = etch_dock_pane_desc_default();
            p0.id = etch_id("c_pane0");
            p0.title = ETCH_STR_LIT("Pane0");
            etch_dock_add_pane(dock_id, root_leaf, &p0);
        }
        EtchDockSpaceDesc dsd = etch_dock_space_desc_default();
        dsd.id = dock_id;
        dsd.height = etch_sizing_fixed(120.0f);
        etch_begin_dock_space(&dsd);
        while (etch_next_dock_pane() != 0u) {
            EtchTextDesc td = etch_text_desc_default();
            etch_text(ETCH_STR_LIT("PaneBody"), &td);
        }
        etch_end_dock_space();

        EtchCanvasDesc cvd = etch_canvas_desc_default();
        cvd.id = etch_id("c_canvas");
        cvd.width = etch_sizing_fixed(400.0f);
        cvd.height = etch_sizing_fixed(140.0f);
        const EtchCanvasState cs = etch_begin_canvas(&cvd);
        EtchVec2 node_pos = etch_vec2(40.0f, 30.0f);
        EtchCanvasNodeDesc cnd = etch_canvas_node_desc_default();
        cnd.id = etch_id("c_node1");
        cnd.world_pos = &node_pos;
        cnd.width_world = etch_sizing_fixed(100.0f);
        cnd.height_world = etch_sizing_fixed(40.0f);
        (void)etch_begin_canvas_node(&cnd);
        etch_end_canvas_node();
        EtchCanvasWireDesc cwd = etch_canvas_wire_desc_default();
        if (cwd.axis != ETCH_AXIS_ROW) {
            etch_end_canvas();
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }
        cwd.from_world = node_pos;
        cwd.to_world = etch_vec2(200.0f, 80.0f);
        etch_canvas_wire(&cwd);
        EtchCanvasWireDesc cwd_col = etch_canvas_wire_desc_default();
        cwd_col.from_world = etch_vec2(60.0f, 20.0f);
        cwd_col.to_world = etch_vec2(60.0f, 120.0f);
        cwd_col.axis = ETCH_AXIS_COL;
        etch_canvas_wire(&cwd_col);
        etch_end_canvas();

        if (pass == 0u && (tr.slice.total_count != 50u || cs.zoom <= 0.0f)) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        etch_end_box();
        etch_end_frame(ctx);
        if (pass == 0u) {
            etch_virtual_list_scroll_to_row(vlist_id, 999900u, 22.0f, ETCH_ALIGN_Y_TOP);
        }
    }

    if (!(mstate.calls > 0u && slice.first_index > 999880u &&
           etch_virtual_list_scroll_offset(vlist_id) > 0.0)) {
        return false;
    }

    const uint32_t inv_id = etch_id("c_vlist_inv_400");
    EtchVirtualListDesc ivd = etch_virtual_list_desc_default();
    ivd.id = inv_id;
    ivd.item_count = 600u;
    ivd.item_height_px = 20.0f;
    ivd.height = etch_sizing_fixed(160.0f);
    ivd.variable_height = true;
    ivd.measure_height_fn = c_custom_row_height;
    ivd.measure_user_data = &mstate;
    etch_begin_frame(ctx, &fd);
    etch_begin_virtual_list(&ivd);
    etch_end_virtual_list();
    etch_end_frame(ctx);
    etch_virtual_list_invalidate_heights(inv_id);
    etch_virtual_list_scroll_to_row(inv_id, 400u, 20.0f, ETCH_ALIGN_Y_TOP);
    double expected_c_y = 0.0;
    for (uint32_t r = 0u; r < 400u; ++r) {
        expected_c_y += (double)c_custom_row_height(r, NULL);
    }
    const double c_off = etch_virtual_list_scroll_offset(inv_id);
    etch_begin_frame(ctx, &fd);
    const EtchVirtualListSlice islice = etch_begin_virtual_list(&ivd);
    etch_end_virtual_list();
    etch_end_frame(ctx);
    return (c_off - expected_c_y) > -0.5 && (c_off - expected_c_y) < 0.5 &&
           islice.first_index <= 400u && islice.end_index > 400u;
}

static void c_gpu_reset_cb(EtchContext* ctx, uint64_t device_generation, void* user_data) {
    (void)ctx;
    (void)device_generation;
    if (user_data) {
        ++(*(uint32_t*)user_data);
    }
}

static bool test_kernel_audit_c_abi(EtchContext* ctx) {
    bool ok = true;

    /* System preferences override & pointer state */
    {
        EtchSystemPreferences ov;
        memset(&ov, 0, sizeof(ov));
        ov.theme = ETCH_SYSTEM_THEME_DARK;
        ov.high_contrast = true;
        ov.reduced_motion = true;
        ov.text_scale = 1.25f;
        ov.layout_direction = ETCH_LAYOUT_RTL;
        memcpy(ov.locale, "fr-FR", 6u);
        etch_set_system_preferences_override(ctx, &ov);
        const EtchSystemPreferences got = etch_system_preferences(ctx);
        ok = ok && got.theme == ETCH_SYSTEM_THEME_DARK && got.high_contrast && got.reduced_motion &&
             got.layout_direction == ETCH_LAYOUT_RTL && got.text_scale > 1.2f &&
             strcmp(got.locale, "fr-FR") == 0;
        etch_set_system_preferences_override(ctx, NULL);

        const EtchPointerState ps = etch_pointer_state(ctx);
        ok = ok && (ps.kind == ETCH_POINTER_MOUSE || ps.kind == ETCH_POINTER_PEN || ps.kind == ETCH_POINTER_TOUCH);
    }

    /* GPU device generation, reset callback & frame trace */
    {
        uint32_t reset_calls = 0u;
        (void)etch_gpu_device_generation(ctx);
        etch_set_gpu_device_reset_callback(ctx, c_gpu_reset_cb, &reset_calls);
        etch_set_gpu_device_reset_callback(ctx, NULL, NULL);

        etch_set_trace_enabled(ctx, true);
        ok = ok && etch_trace_enabled(ctx);
        EtchFrameDesc tfd = etch_frame_desc_default();
        tfd.viewport_w = 320u;
        tfd.viewport_h = 180u;
        etch_begin_frame(ctx, &tfd);
        etch_emit_a11y_node(etch_id("c_custom_a11y"), ETCH_A11Y_STATUS, ETCH_STR_LIT("Ready"),
            ETCH_STR_LIT("OK"), ETCH_A11Y_STATE_LIVE_POLITE, 0u, 1.0f, etch_rect(0.0f, 0.0f, 80.0f, 20.0f));
        etch_a11y_announce(ETCH_STR_LIT("Build complete"), ETCH_A11Y_LIVE_ASSERTIVE, ctx, NULL);
        etch_end_frame(ctx);

        EtchA11yLiveMode live_mode = ETCH_A11Y_LIVE_OFF;
        uint64_t live_seq = 0u;
        const EtchStr ann = etch_last_a11y_announcement(&live_mode, &live_seq, ctx, NULL);
        ok = ok && live_mode == ETCH_A11Y_LIVE_ASSERTIVE && live_seq > 0u &&
             ann.length == 14u && memcmp(ann.chars, "Build complete", 14u) == 0;

        const uint32_t sc = etch_trace_sample_count(ctx);
        if (sc > 0u) {
            EtchFrameTraceSample smp;
            memset(&smp, 0, sizeof(smp));
            ok = ok && etch_trace_get_sample(ctx, 0u, &smp);
        }
        char json_buf[2048];
        const uint32_t jlen = etch_trace_export_json(ctx, json_buf, (uint32_t)sizeof(json_buf));
        ok = ok && jlen < (uint32_t)sizeof(json_buf);
        etch_trace_clear(ctx);
        ok = ok && etch_trace_sample_count(ctx) == 0u;
        etch_set_trace_enabled(ctx, false);
        ok = ok && !etch_trace_enabled(ctx);
    }

    /* Editor find/find_all, ghost completion, search highlights, folding & multi-cursor */
    {
        EtchTextBuffer* tb = etch_create_text_buffer(ETCH_STR_LIT("alpha beta ALPHA\nline1\nline2\nline3"), 0u);
        if (!tb) return false;
        EtchTextSearchMatch m;
        memset(&m, 0, sizeof(m));
        ok = ok && etch_text_buffer_find(tb, ETCH_STR_LIT("alpha"), 0u, true, true, &m) &&
             m.byte_start == 0u && m.byte_end == 5u;
        EtchTextSearchMatch all[4];
        ok = ok && etch_text_buffer_find_all(tb, ETCH_STR_LIT("alpha"), false, true, all, 4u) == 2u;

        const uint32_t ced = etch_id("c_audit_ed");
        etch_code_editor_set_inline_completion(ced, ETCH_STR_LIT("_suffix"));
        ok = ok && !etch_code_editor_completion_accepted(ced) && !etch_code_editor_completion_dismissed(ced);
        etch_code_editor_set_search_highlights(ced, ETCH_STR_LIT("line"), false);
        ok = ok && etch_code_editor_set_fold(ced, 1u, 2u, true) && etch_code_editor_is_line_folded(ced, 2u) &&
             !etch_code_editor_is_line_folded(ced, 1u);
        ok = ok && etch_code_editor_set_fold(ced, 1u, 2u, false) && !etch_code_editor_is_line_folded(ced, 2u);
        ok = ok && etch_code_editor_add_cursor(ced, 6u) && etch_code_editor_cursor_count(ced) == 2u;
        etch_code_editor_clear_extra_cursors(ced);
        ok = ok && etch_code_editor_cursor_count(ced) == 1u;
        etch_code_editor_set_inline_completion(ced, etch_str_n(NULL, 0u, false));
        etch_code_editor_set_search_highlights(ced, etch_str_n(NULL, 0u, false), false);
        etch_destroy_text_buffer(tb);
    }

    /* Commands */
    {
        EtchCommandDesc cd = etch_command_desc_default();
        cd.id = 901u;
        cd.name = ETCH_STR_LIT("c.cmd");
        cd.title = ETCH_STR_LIT("C Command");
        cd.category = ETCH_STR_LIT("Test");
        cd.shortcut_mods = ETCH_MOD_CTRL;
        cd.shortcut_keycode = (uint32_t)'k';
        cd.allow_when_typing = true;
        ok = ok && etch_register_command(ctx, &cd) && etch_command_count(ctx) == 1u;
        EtchCommandDesc out_cd;
        memset(&out_cd, 0, sizeof(out_cd));
        ok = ok && etch_get_command(ctx, 0u, &out_cd) && out_cd.id == 901u;
        ok = ok && etch_find_command_shortcut_conflict(ctx, ETCH_MOD_CTRL, (uint32_t)'k', 0u) == 901u;
        ok = ok && etch_set_command_enabled(ctx, 901u, false) && !etch_is_command_enabled(ctx, 901u) &&
             !etch_dispatch_command(ctx, 901u);
        ok = ok && etch_set_command_enabled(ctx, 901u, true) && etch_dispatch_command(ctx, 901u) &&
             etch_recent_command_count(ctx) >= 1u && etch_recent_command_at(ctx, 0u) == 901u;
        (void)etch_poll_triggered_command(ctx);
        ok = ok && etch_unregister_command(ctx, 901u) && etch_command_count(ctx) == 0u;
    }

    /* Automation & deterministic clock */
    {
        EtchAutomationQuery q;
        memset(&q, 0, sizeof(q));
        q.role = ETCH_A11Y_STATUS;
        q.label_contains = ETCH_STR_LIT("ready");
        uint32_t ids[4] = {0u};
        EtchA11yNode node;
        memset(&node, 0, sizeof(node));
        ok = ok && etch_automation_find_nodes(ctx, &q, ids, 4u, NULL) >= 1u &&
             etch_automation_assert_node(ctx, &q, &node, NULL) && node.role == ETCH_A11Y_STATUS;

        etch_set_time_scale(ctx, 2.0f);
        ok = ok && etch_time_scale(ctx) == 2.0f;
        etch_set_time_scale(ctx, 1.0f);
    }

    {
        EtchFrameDesc frame = etch_frame_desc_default();
        const uint32_t grid = etch_id("accessible_grid");
        const uint32_t cell = etch_id("accessible_day");
        char input[1201];
        memset(input, 'a', sizeof(input) - 1u);
        input[sizeof(input) - 1u] = 0;
        const EtchStr sent = {input, (uint32_t)sizeof(input) - 1u, false};
        const uint32_t actions = etch_a11y_action_bit(ETCH_A11Y_ACT_PRESS) |
                                 etch_a11y_action_bit(ETCH_A11Y_ACT_SET_VALUE);
        frame.viewport_w = 200u;
        frame.viewport_h = 100u;
        etch_begin_frame(ctx, &frame);
        etch_emit_a11y_node(grid, ETCH_A11Y_GRID, ETCH_STR_LIT("Calendar"), ETCH_STR_LIT(""),
                            0u, 0u, 0.0f, etch_rect(0,0,100,60));
        etch_emit_a11y_node(cell, ETCH_A11Y_GRID_CELL, ETCH_STR_LIT("Day"), ETCH_STR_LIT(""),
                            0u, actions, 0.0f, etch_rect(0,0,20,20));
        etch_end_frame(ctx);
        EtchA11yNode node;
        ok = ok && strcmp(etch_a11y_role_name(ETCH_A11Y_GRID), "grid") == 0 &&
             strcmp(etch_a11y_role_name(ETCH_A11Y_GRID_CELL), "gridcell") == 0 &&
             etch_find_a11y_node(cell, &node, ctx, NULL) && node.role == ETCH_A11Y_GRID_CELL;
        ok = ok && etch_perform_a11y_action(cell, ETCH_A11Y_ACT_SET_VALUE, 42.0f, sent, ctx, NULL) &&
             etch_perform_a11y_action(cell, ETCH_A11Y_ACT_PRESS, 0.0f, ETCH_STR_LIT(""), ctx, NULL);
        ok = ok && !etch_take_a11y_action(cell, ETCH_A11Y_ACT_PRESS, NULL, NULL);
        etch_begin_frame(ctx, &frame);
        float number = 0;
        EtchStr received = {0};
        ok = ok && !etch_take_a11y_action(grid, ETCH_A11Y_ACT_PRESS, NULL, NULL) &&
             etch_take_a11y_action(cell, ETCH_A11Y_ACT_SET_VALUE, &number, &received) &&
             number == 42.0f && received.length == sent.length &&
             etch_take_a11y_action(cell, ETCH_A11Y_ACT_PRESS, NULL, NULL) &&
             !etch_take_a11y_action(cell, ETCH_A11Y_ACT_PRESS, NULL, NULL) &&
             memcmp(received.chars, input, sent.length) == 0;
        etch_end_frame(ctx);
    }

    /* Dock detach/transfer/tear-off & Multi-MIME drag */
    {
        const uint32_t da = etch_id("c_dock_tr_a");
        const uint32_t db = etch_id("c_dock_tr_b");
        const uint32_t pa = etch_id("c_dock_pa");
        const uint32_t pb = etch_id("c_dock_pb");
        const uint32_t ra = etch_dock_reset_root(da);
        const uint32_t rb = etch_dock_reset_root(db);
        EtchDockPaneDesc dpa = etch_dock_pane_desc_default();
        dpa.id = pa;
        dpa.title = ETCH_STR_LIT("PA");
        EtchDockPaneDesc dpb = etch_dock_pane_desc_default();
        dpb.id = pb;
        dpb.title = ETCH_STR_LIT("PB");
        ok = ok && etch_dock_add_pane(da, ra, &dpa) && etch_dock_add_pane(db, rb, &dpb);
        ok = ok && etch_dock_transfer_pane(da, db, pa, pb, ETCH_DOCK_RIGHT, 0.5f, NULL, NULL);
        ok = ok && etch_dock_detach_pane(db, pa);
        EtchDockTearOffEvent tear;
        memset(&tear, 0, sizeof(tear));
        ok = ok && !etch_dock_poll_tear_off(&tear);

        static const uint8_t kPayload[3] = { 'a', 'b', 'c' };
        EtchMimeDragEntry entries[1];
        entries[0].mime_type = ETCH_STR_LIT("text/plain");
        entries[0].bytes = kPayload;
        entries[0].size = 3u;
        EtchFrameDesc mfd = etch_frame_desc_default();
        mfd.viewport_w = 200u;
        mfd.viewport_h = 100u;
        mfd.pointer_pos = etch_vec2(10.0f, 10.0f);
        mfd.pointer_down = true;
        etch_begin_frame(ctx, &mfd);
        ok = ok && etch_begin_mime_drag_payload(etch_id("c_msrc"), ETCH_STR_LIT("Mime"), entries, 1u);
        EtchMimeDragEntry peeked;
        memset(&peeked, 0, sizeof(peeked));
        ok = ok && etch_mime_drag_format_count() == 1u &&
             etch_peek_mime_drag_entry(ETCH_STR_LIT("text/plain"), &peeked) && peeked.size == 3u;
        etch_end_frame(ctx);
        mfd.pointer_down = false;
        etch_begin_frame(ctx, &mfd);
        EtchMimeDragEntry accepted;
        memset(&accepted, 0, sizeof(accepted));
        ok = ok && etch_accept_mime_drag_payload(0u, ETCH_STR_LIT("text/plain"), &accepted) && accepted.size == 3u;
        etch_end_frame(ctx);
    }

    return ok;
}

static bool test_release_api(EtchContext* ctx) {
    EtchSvgStrokeDesc stroke = etch_svg_stroke_desc_default();
    const EtchStr path = ETCH_STR_LIT("M19 19l-4-4M17 10a7 7 0 1 1-14 0a7 7 0 1 1 14 0z");
    const uint16_t id = etch_register_svg_stroke_icon(ctx, path, NULL);
    if (stroke.stroke_width != 2 || stroke.join != ETCH_STROKE_JOIN_ROUND ||
        !etch_is_icon_loaded(ctx, id) || etch_register_svg_stroke_icon(NULL, path, &stroke) != ETCH_INVALID_ICON)
        return false;
    stroke.stroke_width = -1;
    if (etch_register_svg_stroke_icon(ctx, path, &stroke) != ETCH_INVALID_ICON) return false;
    EtchBoxDesc box = etch_box_desc_default();
    EtchTextSpan span = etch_text_span_default();
    EtchTextInputHighlight ranges[3];
    for (unsigned i = 0; i < 3; ++i) ranges[i] = etch_text_input_highlight_default();
    EtchTextInputDesc input = etch_text_input_desc_default();
    if (box.border_sides.left != 0 || box.border_dash_px != 0 || box.border_gap_px != 0 ||
        span.icon_id != ETCH_INVALID_ICON || span.icon_gap_px != 4 || span.padding_y != 0 ||
        input.highlights != NULL || input.highlight_count != 0 || input.suppress_popup_keys || ranges[0].radius_px != 4) return false;

    EtchFrameDesc frame = etch_frame_desc_default();
    frame.viewport_w = 192;
    frame.viewport_h = 120;
    frame.scroll_delta = etch_vec2(0.0f, -1.5f);
    etch_begin_frame(ctx, &frame);
    const EtchVec2 sd = etch_scroll_delta();
    if (sd.y > -1.4f || sd.y < -1.6f) return false;
    box.id = etch_id("c_scroll_box");
    box.width = etch_sizing_fixed(100.0f);
    box.height = etch_sizing_fixed(50.0f);
    box.scroll_y = true;
    box.clip_children = true;
    box.border_sides.bottom = 2;
    box.border_color = (EtchColor){255, 0, 0, 255};
    box.border_dash_px = 4;
    etch_begin_box(&box);
    EtchBoxDesc child = etch_box_desc_default();
    child.width = etch_sizing_fixed(80.0f);
    child.height = etch_sizing_fixed(170.0f);
    etch_box(&child);
    span.icon_id = id;
    span.text = ETCH_STR_LIT("file");
    span.font_id = ETCH_FONT_ITALIC;
    span.padding_y = 2;
    etch_text_spans(&span, 1, NULL);
    char text[] = "@f \xC3\xA9";
    ranges[0].byte_length = 2;
    ranges[0].background = box.border_color;
    ranges[1].byte_offset = 4;
    ranges[1].byte_length = UINT32_MAX;
    ranges[1].text_color = box.border_color;
    ranges[2].byte_offset = UINT32_MAX;
    ranges[2].byte_length = 1;
    ranges[2].border_color = box.border_color;
    input.id = etch_id("c_ti_popup");
    input.buffer = text;
    input.capacity = sizeof(text);
    input.multiline = true;
    input.suppress_popup_keys = true;
    input.highlights = ranges;
    input.highlight_count = 3;
    const EtchTextInputResult result = etch_text_input(&input);
    input.highlights = NULL; /* A null list remains valid with a nonzero count. */
    (void)etch_text_input(&input);
    const uint32_t term_id = etch_id("c_term_ime");
    EtchBoxDesc term_box = etch_box_desc_default();
    term_box.id = term_id;
    term_box.focusable = true;
    etch_box(&term_box);
    etch_request_focus(term_id);
    etch_request_text_input(term_id, (EtchRect){4.0f, 8.0f, 2.0f, 14.0f});
    const EtchStr typed = etch_typed_text(term_id);
    if (typed.length != 0u) return false;
    etch_end_box();
    etch_end_frame(ctx);
    const EtchVec2 smax = etch_scroll_max(etch_id("c_scroll_box"));
    if (smax.y < 119.0f || smax.y > 121.0f || etch_scroll_delta().y != 0.0f) return false;
    return result.byte_length == sizeof(text) - 1 && etch_font_metrics(ETCH_FONT_ITALIC, 16).line_height > 0;
}

static bool test_versioned_c_abi(EtchContext* ctx) {
    {
        EtchFrameDesc frame = etch_frame_desc_default();
        frame.viewport_w = 100; frame.viewport_h = 80;
        etch_begin_frame(ctx, &frame);
        const EtchGridTrack tracks[] = {etch_grid_px(30), etch_grid_px(30)};
        EtchBoxDesc grid = etch_box_desc_default();
        grid.width = etch_sizing_fixed(60);
        grid.grid_tracks = tracks;
        grid.grid_track_count = 2;
        grid.grid_auto_dense = true;
        etch_begin_box(&grid);
        EtchBoxDesc cell = etch_box_desc_default();
        cell.width = etch_sizing_fixed(30);
        cell.height = etch_sizing_fixed(12);
        cell.id = etch_id("explicit_c_grid_cell");
        cell.struct_size = 0u;
        cell.grid_col_start = -1;
        cell.grid_row_start = 2;
        etch_box(&cell);
        cell.id = etch_id("legacy_c_grid_cell");
        cell.struct_size = (uint32_t)offsetof(EtchBoxDesc, grid_col_start);
        etch_box(&cell);
        etch_end_box();
        etch_end_frame(ctx);
        const EtchRect placed = etch_element_bounds(etch_id("explicit_c_grid_cell"));
        const EtchRect legacy = etch_element_bounds(etch_id("legacy_c_grid_cell"));
        if (placed.x != 30 || placed.y != 12 || legacy.x != 0 || legacy.y != 0 || legacy.h != 12) return false;
    }
    if (etch_abi_version() != ETCH_ABI_VERSION || ETCH_ABI_VERSION != 2u) {
        return false;
    }
    if (etch_context_desc_default().struct_size != (uint32_t)sizeof(EtchContextDesc) ||
        etch_frame_desc_default().struct_size != (uint32_t)sizeof(EtchFrameDesc) ||
        etch_window_frame_desc_default().struct_size != (uint32_t)sizeof(EtchWindowFrameDesc) ||
        etch_box_desc_default().struct_size != (uint32_t)sizeof(EtchBoxDesc) ||
        etch_text_desc_default().struct_size != (uint32_t)sizeof(EtchTextDesc) ||
        etch_rich_text_desc_default().struct_size != (uint32_t)sizeof(EtchRichTextDesc) ||
        etch_text_input_desc_default().struct_size != (uint32_t)sizeof(EtchTextInputDesc) ||
        etch_code_editor_desc_default().struct_size != (uint32_t)sizeof(EtchCodeEditorDesc) ||
        etch_table_desc_default().struct_size != (uint32_t)sizeof(EtchTableDesc) ||
        etch_virtual_list_desc_default().struct_size != (uint32_t)sizeof(EtchVirtualListDesc) ||
        etch_split_desc_default().struct_size != (uint32_t)sizeof(EtchSplitDesc) ||
        etch_canvas_desc_default().struct_size != (uint32_t)sizeof(EtchCanvasDesc) ||
        etch_window_chrome_desc_default().struct_size != (uint32_t)sizeof(EtchWindowChromeDesc) ||
        etch_shader_surface_create_desc_default().struct_size != (uint32_t)sizeof(EtchShaderSurfaceCreateDesc) ||
        etch_shader_surface_eval_desc_default().struct_size != (uint32_t)sizeof(EtchShaderSurfaceEvalDesc) ||
        etch_sheet_desc_default().struct_size != (uint32_t)sizeof(EtchSheetDesc) ||
        etch_layer_desc_default().struct_size != (uint32_t)sizeof(EtchLayerDesc)) {
        return false;
    }

    /* Corrupt tiny struct_size (1..3 bytes) must be rejected cleanly at public boundaries. */
    {
        EtchContextDesc bad_cd = etch_context_desc_default();
        bad_cd.headless = true;
        bad_cd.struct_size = 2u;
        if (etch_create_context(&bad_cd) != NULL) return false;

        EtchFrameDesc bad_fd = etch_frame_desc_default();
        bad_fd.struct_size = 1u;
        etch_begin_frame(ctx, &bad_fd);
        if (etch_frame_in_progress(ctx)) return false;

        EtchShaderSurfaceCreateDesc bad_sc = etch_shader_surface_create_desc_default();
        bad_sc.struct_size = 3u;
        if (etch_create_shader_surface(ctx, &bad_sc) != 0u) return false;

        EtchShaderSurfaceEvalDesc bad_se = etch_shader_surface_eval_desc_default();
        bad_se.struct_size = 2u;
        if (etch_eval_shader_surface(ctx, 1u, &bad_se) != NULL) return false;
    }

    /* Zero-initialized descriptors (struct_size == 0) must be accepted cleanly. */
    {
        const uint32_t zero_box_id = etch_id("abi_zero_box");
        const uint32_t bad_box_id = etch_id("abi_bad_box");
        const uint32_t future_box_id = etch_id("abi_future_box");
        EtchFrameDesc zero_fd;
        memset(&zero_fd, 0, sizeof(zero_fd));
        zero_fd.viewport_w = 400u;
        zero_fd.viewport_h = 300u;
        etch_begin_frame(ctx, &zero_fd);
        if (!etch_frame_in_progress(ctx)) return false;

        EtchBoxDesc root = etch_box_desc_default();
        root.id = etch_id("abi_zero_root");
        root.width = etch_sizing_fixed(400.0f);
        root.height = etch_sizing_fixed(300.0f);
        root.axis = ETCH_AXIS_COL;
        etch_begin_box(&root);

        EtchBoxDesc zero_box;
        memset(&zero_box, 0, sizeof(zero_box));
        zero_box.id = zero_box_id;
        zero_box.width = etch_sizing_fixed(72.0f);
        zero_box.height = etch_sizing_fixed(28.0f);
        zero_box.opacity = 1.0f;
        etch_box(&zero_box);

        EtchTextDesc zero_td;
        memset(&zero_td, 0, sizeof(zero_td));
        zero_td.font_size_px = 14.0f;
        zero_td.color = etch_color_white(255u);
        etch_text(ETCH_STR_LIT("ZeroInit"), &zero_td);

        EtchLayerDesc zero_layer;
        memset(&zero_layer, 0, sizeof(zero_layer));
        zero_layer.opacity = 1.0f;
        zero_layer.scale = etch_vec2(1.0f, 1.0f);
        etch_push_layer(&zero_layer);
        etch_pop_layer();

        /* Larger struct_size (caller compiled against newer minor ABI fields) must read prefix safely. */
        EtchBoxDesc future_box = etch_box_desc_default();
        future_box.struct_size = (uint32_t)sizeof(EtchBoxDesc) + 64u;
        future_box.id = future_box_id;
        future_box.width = etch_sizing_fixed(84.0f);
        future_box.height = etch_sizing_fixed(36.0f);
        etch_box(&future_box);

        /* Corrupt tiny struct_size rejection inside active frame. */
        EtchBoxDesc bad_box = etch_box_desc_default();
        bad_box.struct_size = 3u;
        bad_box.id = bad_box_id;
        bad_box.width = etch_sizing_fixed(50.0f);
        bad_box.height = etch_sizing_fixed(30.0f);
        etch_box(&bad_box);

        char ti_buf[16] = "abc";
        EtchTextInputDesc bad_ti = etch_text_input_desc_default();
        bad_ti.struct_size = 2u;
        bad_ti.id = etch_id("abi_bad_ti");
        bad_ti.buffer = ti_buf;
        bad_ti.capacity = sizeof(ti_buf);
        if (etch_text_input(&bad_ti).byte_length != 0u) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchCodeEditorDesc bad_ce = etch_code_editor_desc_default();
        bad_ce.struct_size = 1u;
        bad_ce.id = etch_id("abi_bad_ce");
        if (etch_code_editor(&bad_ce).total_lines != 0u) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchTableDesc bad_tb = etch_table_desc_default();
        bad_tb.struct_size = 3u;
        bad_tb.id = etch_id("abi_bad_tb");
        bad_tb.item_count = 10u;
        if (etch_begin_table(&bad_tb).slice.total_count != 0u) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchVirtualListDesc bad_vl = etch_virtual_list_desc_default();
        bad_vl.struct_size = 2u;
        bad_vl.id = etch_id("abi_bad_vl");
        bad_vl.item_count = 10u;
        if (etch_begin_virtual_list(&bad_vl).total_count != 0u) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchSplitDesc bad_sp = etch_split_desc_default();
        bad_sp.struct_size = 1u;
        bad_sp.id = etch_id("abi_bad_sp");
        if (etch_begin_split(&bad_sp).ratio != 0.0f) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchCanvasDesc bad_cv = etch_canvas_desc_default();
        bad_cv.struct_size = 2u;
        bad_cv.id = etch_id("abi_bad_cv");
        if (etch_begin_canvas(&bad_cv).zoom != 0.0f) {
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        bool bad_sh_open = true;
        EtchSheetDesc bad_sh = etch_sheet_desc_default();
        bad_sh.struct_size = 3u;
        bad_sh.id = etch_id("abi_bad_sh");
        bad_sh.open = &bad_sh_open;
        if (etch_begin_sheet(&bad_sh)) {
            etch_end_sheet();
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        EtchCollapseDesc bad_col = etch_collapse_desc_default();
        bad_col.struct_size = 2u;
        bad_col.id = etch_id("abi_bad_col");
        bad_col.open = true;
        if (etch_begin_collapse(&bad_col)) {
            etch_end_collapse();
            etch_end_box();
            etch_end_frame(ctx);
            return false;
        }

        etch_end_box();
        etch_end_frame(ctx);

        const EtchRect zb = etch_element_bounds(zero_box_id);
        const EtchRect fb = etch_element_bounds(future_box_id);
        const EtchRect bb = etch_element_bounds(bad_box_id);
        if (zb.w != 72.0f || zb.h != 28.0f || fb.w != 84.0f || fb.h != 36.0f || bb.w != 0.0f || bb.h != 0.0f) {
            return false;
        }
    }

    /* Partial older ABI struct_size: read only caller's prefix and preserve defaults for newer fields. */
    {
        typedef struct OldFramePrefix {
            uint32_t struct_size;
            uint32_t viewport_w;
            uint32_t viewport_h;
        } OldFramePrefix;
        typedef struct OldBoxPrefix {
            uint32_t struct_size;
            uint32_t id;
            EtchAxis axis;
            EtchSizing width;
            EtchSizing height;
        } OldBoxPrefix;

        const uint32_t old_box_id = etch_id("abi_old_prefix_box");
        OldFramePrefix old_fd = { (uint32_t)sizeof(OldFramePrefix), 400u, 300u };
        OldBoxPrefix old_box = {
            (uint32_t)sizeof(OldBoxPrefix),
            old_box_id,
            ETCH_AXIS_ROW,
            etch_sizing_fixed(96.0f),
            etch_sizing_fixed(44.0f)
        };
        etch_begin_frame(ctx, (const EtchFrameDesc*)&old_fd);
        if (!etch_frame_in_progress(ctx)) return false;
        etch_box((const EtchBoxDesc*)&old_box);
        etch_end_frame(ctx);

        EtchElementGeometry geom;
        memset(&geom, 0, sizeof(geom));
        if (!etch_element_geometry(old_box_id, &geom) ||
            geom.bounds.w != 96.0f || geom.bounds.h != 44.0f || geom.opacity != 1.0f) {
            return false;
        }
    }

    /* New C99 ABI coverage: layered/duotone icons, collapse, widget craft, split fixed sizing, DPI/motion/theme utilities. */
    {
        EtchSvgStrokeDesc sd = etch_svg_stroke_desc_default();
        const uint16_t duo_id = etch_register_svg_duotone_icon(
            ctx, ETCH_STR_LIT("M4 4 H20 V20 H4 Z"), ETCH_STR_LIT("M4 4 H20 V20 H4 Z"), &sd, 0.25f);
        if (duo_id == ETCH_INVALID_ICON || !etch_is_icon_loaded(ctx, duo_id)) return false;

        EtchSvgIconLayer layers[2];
        layers[0] = etch_svg_icon_layer_default();
        layers[0].path_d = ETCH_STR_LIT("M2 2 H22 V22 H2 Z");
        layers[0].color_slot = 1u;
        layers[0].opacity = 0.30f;
        layers[1] = etch_svg_icon_layer_default();
        layers[1].path_d = ETCH_STR_LIT("M12 12 Z");
        layers[1].stroked = true;
        layers[1].stroke = sd;
        layers[1].color_slot = 0u;
        layers[1].opacity = 1.0f;
        const uint16_t lay_id = etch_register_svg_layered_icon(ctx, layers, 2u, (EtchVec4){0.0f, 0.0f, 24.0f, 24.0f}, ETCH_INVALID_ICON);
        if (lay_id == ETCH_INVALID_ICON || !etch_is_icon_loaded(ctx, lay_id)) return false;

        const EtchTheme td = etch_theme_dark();
        const EtchTheme tl = etch_theme_light();
        const EtchTheme tm = etch_theme_lerp_oklab(&td, &tl, 0.5f);
        if (!(tm.bg_canvas.r > td.bg_canvas.r && tm.bg_canvas.r < tl.bg_canvas.r)) return false;

        EtchFrameDesc f = etch_frame_desc_default();
        f.viewport_w = 500u;
        f.viewport_h = 300u;
        f.dpi_scale = 2.0f;
        f.dt_seconds = 1.0f / 60.0f;
        etch_begin_frame(ctx, &f);
        if (etch_dpi_scale(ctx) != 2.0f || etch_hairline_px(ctx) != 0.5f) {
            etch_end_frame(ctx);
            return false;
        }
        const EtchColor sc = etch_spring_color(etch_id("c_sp_col"), etch_rgba8(100u, 150u, 200u, 255u), etch_spring_spec_snappy());
        const float sa = etch_spring_angle(etch_id("c_sp_ang"), 1.5f, etch_spring_spec_snappy());
        if (sc.r != 100u || sc.g != 150u || sc.b != 200u || sa < 1.49f || sa > 1.51f) {
            etch_end_frame(ctx);
            return false;
        }

        EtchIconDesc ic = etch_icon_desc_default();
        if (ic.rotation_rad != 0.0f || ic.scale != 1.0f || ic.opacity != 1.0f) {
            etch_end_frame(ctx);
            return false;
        }
        ic.icon_id = duo_id;
        ic.size_px = 18.0f;
        ic.rotation_rad = 0.5f;
        ic.scale = 1.2f;
        ic.opacity = 0.8f;
        ic.secondary_color = etch_rgba8(40u, 160u, 240u, 255u);
        etch_icon(&ic);

        EtchCollapseDesc col = etch_collapse_desc_default();
        if (col.struct_size != (uint32_t)sizeof(EtchCollapseDesc) || !col.fade_content) {
            etch_end_frame(ctx);
            return false;
        }
        col.id = etch_id("c_collapse");
        col.open = true;
        if (!etch_begin_collapse(&col)) {
            etch_end_frame(ctx);
            return false;
        }
        EtchBoxDesc col_body = etch_box_desc_default();
        col_body.height = etch_sizing_fixed(40.0f);
        etch_box(&col_body);
        etch_end_collapse();

        float sval = 0.4f;
        EtchSliderDesc sld = etch_slider_desc_default();
        if (sld.style != ETCH_SLIDER_TRACK || sld.track_height_px != 4.0f || sld.thumb_size_px != 14.0f || !sld.show_value ||
            sld.vertical || sld.change_ended || sld.upper_value || sld.lower_label.length || sld.upper_label.length ||
            !etch_color_is_theme_auto(sld.hover_fill_color) || !etch_color_is_theme_auto(sld.active_fill_color) ||
            !etch_color_is_theme_auto(sld.hover_thumb_color) || !etch_color_is_theme_auto(sld.active_thumb_color) ||
            !etch_color_is_theme_auto(sld.thumb_border_color) || !etch_color_is_theme_auto(sld.focus_ring_color) ||
            sld.thumb_border_width_px != 1.0f || sld.track_radius_px != -1.0f || sld.thumb_radius_px != -1.0f) {
            etch_end_frame(ctx);
            return false;
        }
        sld.id = etch_id("c_slider");
        sld.value = &sval;
        etch_slider(&sld);

        bool tval = true;
        EtchToggleSwitchDesc tog = etch_toggle_switch_desc_default();
        if (!etch_corners_is_theme_auto(tog.track_radius) || !etch_corners_is_theme_auto(tog.thumb_radius) ||
            tog.thumb_padding_px != 2.0f || tog.border_width != 1.0f) {
            etch_end_frame(ctx);
            return false;
        }
        tog.id = etch_id("c_toggle");
        tog.value = &tval;
        tog.track_width_px = 24.0f;
        tog.track_height_px = 16.0f;
        tog.track_radius = etch_corners_all(4.0f);
        tog.thumb_radius = etch_corners_all(2.0f);
        tog.thumb_padding_px = 2.0f;
        tog.border_width = 0.5f;
        etch_toggle_switch(&tog);

        EtchComboBoxDesc cbd = etch_combo_box_desc_default();
        EtchPopupDesc ppd = etch_popup_desc_default();
        if (cbd.border_width != 1.0f || ppd.shadow_blur != 20.0f || !ppd.flip_on_overflow) {
            etch_end_frame(ctx);
            return false;
        }

        float pane_px = 180.0f;
        EtchSplitDesc spd = etch_split_desc_default();
        if (spd.sizing != ETCH_SPLIT_RATIO || !spd.show_grip || spd.hover_highlight_px != 0.0f) {
            etch_end_frame(ctx);
            return false;
        }
        spd.id = etch_id("c_split_fixed");
        spd.width = etch_sizing_fixed(480.0f);
        spd.height = etch_sizing_fixed(100.0f);
        spd.divider_size_px = 0.0f;
        spd.sizing = ETCH_SPLIT_SECOND_FIXED_PX;
        spd.extent_px = &pane_px;
        spd.default_extent_px = 180.0f;
        spd.show_grip = false;
        spd.hover_highlight_px = 2.0f;
        etch_begin_split(&spd);
        EtchBoxDesc p1 = etch_box_desc_default();
        p1.id = etch_id("c_sp_1");
        p1.width = etch_sizing_grow(0.0f, 0.0f);
        p1.height = etch_sizing_grow(0.0f, 0.0f);
        etch_box(&p1);
        etch_split_second();
        EtchBoxDesc p2 = etch_box_desc_default();
        p2.id = etch_id("c_sp_2");
        p2.width = etch_sizing_grow(0.0f, 0.0f);
        p2.height = etch_sizing_grow(0.0f, 0.0f);
        etch_box(&p2);
        etch_end_split();

        /* Backward-compatible older partial struct_size prefix for EtchSplitDesc & EtchTextInputDesc. */
        EtchSplitDesc old_sp = etch_split_desc_default();
        old_sp.struct_size = (uint32_t)offsetof(EtchSplitDesc, sizing);
        old_sp.id = etch_id("c_split_old_prefix");
        old_sp.width = etch_sizing_fixed(300.0f);
        old_sp.height = etch_sizing_fixed(60.0f);
        old_sp.default_ratio = 0.5f;
        etch_begin_split(&old_sp);
        etch_split_second();
        etch_end_split();

        char old_ti_buf[16] = "pref";
        EtchTextInputDesc old_ti = etch_text_input_desc_default();
        old_ti.struct_size = (uint32_t)offsetof(EtchTextInputDesc, hover_border_color);
        old_ti.id = etch_id("c_ti_old_prefix");
        old_ti.buffer = old_ti_buf;
        old_ti.capacity = sizeof(old_ti_buf);
        if (etch_text_input(&old_ti).byte_length != 4u) {
            etch_end_frame(ctx);
            return false;
        }

        char c_ti_buf[32] = "hello";
        EtchTextInputDesc tid = etch_text_input_desc_default();
        if (tid.focus_glow_blur != 0.0f || !tid.continuous_corners || tid.disabled || tid.leading_icon_id != ETCH_INVALID_ICON) {
            etch_end_frame(ctx);
            return false;
        }
        tid.id = etch_id("c_ti_craft");
        tid.buffer = c_ti_buf;
        tid.capacity = sizeof(c_ti_buf);
        tid.focus_glow_blur = 10.0f;
        tid.leading_icon_id = duo_id;
        tid.disabled = true;
        etch_text_input(&tid);

        etch_end_frame(ctx);

        const EtchRect sp2_r = etch_element_bounds(etch_id("c_sp_2"));
        if (sp2_r.w < 179.5f || sp2_r.w > 180.5f) return false;
    }

    return true;
}

static bool test_expressive_fx_c_abi(EtchContext* ctx) {
    const EtchShadowLayer sl = etch_shadow_layer_default();
    if (sl.offset.x != 0.0f || sl.offset.y != 0.0f || sl.blur_px != 0.0f ||
        sl.spread_px != 0.0f || sl.color.a != 0u || sl.inset) {
        return false;
    }

    const EtchGradientDesc gd = etch_gradient_desc_default();
    if (gd.kind != ETCH_GRADIENT_NONE || !gd.oklab ||
        gd.dir.x != 0.0f || gd.dir.y != 1.0f ||
        gd.center.x != 0.5f || gd.center.y != 0.5f ||
        gd.angle_rad != 0.0f || gd.stop_count != 0u) {
        return false;
    }

    const EtchEasingSpec el = etch_easing_linear();
    const EtchEasingSpec ei = etch_easing_in();
    const EtchEasingSpec eo = etch_easing_out();
    const EtchEasingSpec eio = etch_easing_in_out();
    const EtchEasingSpec ecb = etch_easing_cubic_bezier(0.22f, 1.0f, 0.36f, 1.0f);
    if (el.kind != ETCH_EASING_LINEAR || ei.kind != ETCH_EASING_IN ||
        eo.kind != ETCH_EASING_OUT || eio.kind != ETCH_EASING_IN_OUT ||
        ecb.kind != ETCH_EASING_CUBIC_BEZIER) {
        return false;
    }
    if (etch_eval_easing(el, 0.0f) != 0.0f || etch_eval_easing(el, 1.0f) != 1.0f ||
        etch_eval_easing(ei, 0.5f) >= 0.5f || etch_eval_easing(eo, 0.5f) <= 0.5f ||
        etch_eval_easing(eio, 0.25f) >= 0.25f || etch_eval_easing(eio, 0.75f) <= 0.75f ||
        etch_eval_easing(ecb, 0.5f) <= 0.7f) {
        return false;
    }

    const float sd0 = etch_stagger_delay(0u, 0.05f, 0.12f);
    const float sd3 = etch_stagger_delay(3u, 0.05f, 0.12f);
    if (sd0 != 0.0f || sd3 < 0.119f || sd3 > 0.121f) {
        return false;
    }

    const EtchLayerDesc ld = etch_layer_desc_default();
    const EtchTextureDesc td = etch_texture_desc_default();
    const EtchImageDesc imd = etch_image_desc_default();
    const EtchImageDrawDesc imdd = etch_image_draw_desc_default();
    const EtchRectDrawDesc rdd = etch_rect_draw_desc_default();
    const EtchBoxDesc bd = etch_box_desc_default();
    if (ld.rotation_rad != 0.0f || td.generate_mipmaps ||
        imd.fit != ETCH_IMAGE_FIT_FILL || imd.source_size.x != 0.0f || imd.source_size.y != 0.0f ||
        imdd.fit != ETCH_IMAGE_FIT_FILL || imdd.source_size.x != 0.0f || imdd.source_size.y != 0.0f ||
        rdd.gradient.kind != ETCH_GRADIENT_NONE || rdd.gradient.stop_count != 0u ||
        bd.backdrop_saturation != 1.0f || bd.backdrop_brightness != 1.0f || bd.backdrop_noise != 0.0f ||
        bd.shadow_count != 0u || bd.elevation != ETCH_ELEVATION_NONE ||
        bd.gradient.kind != ETCH_GRADIENT_NONE) {
        return false;
    }

    /* Exercise etch_tween across frames until settled. */
    {
        const uint32_t tw_id = etch_id("c_fx_tween");
        EtchFrameDesc tf = etch_frame_desc_default();
        tf.viewport_w = 240u;
        tf.viewport_h = 120u;
        tf.dt_seconds = 0.0f;
        etch_begin_frame(ctx, &tf);
        const float v0 = etch_tween(tw_id, 0.0f, 0.2f, eio, 0.05f);
        etch_end_frame(ctx);
        if (v0 < -1e-4f || v0 > 1e-4f) {
            return false;
        }
        tf.dt_seconds = 0.02f;
        float v_last = 0.0f;
        for (int step = 0; step < 20; ++step) {
            etch_begin_frame(ctx, &tf);
            v_last = etch_tween(tw_id, 100.0f, 0.2f, eio, 0.05f);
            etch_end_frame(ctx);
            if (v_last < -1e-4f || v_last > 100.001f) {
                return false;
            }
        }
        if (v_last < 99.99f || v_last > 100.01f || etch_frame_stats(ctx).active_animations != 0u) {
            return false;
        }
    }

    /* Partial struct_size EtchBoxDesc with 0xFF trailing bytes from shadows onward safely defaults tail fields. */
    {
        const uint32_t legacy_id = etch_id("c_partial_box");
        EtchBoxDesc legacy_box = etch_box_desc_default();
        legacy_box.struct_size = (uint32_t)offsetof(EtchBoxDesc, shadows);
        legacy_box.id = legacy_id;
        legacy_box.width = etch_sizing_fixed(120.0f);
        legacy_box.height = etch_sizing_fixed(48.0f);
        legacy_box.background = etch_rgb_hex(0x3B82F6u, 255u);
        memset(((unsigned char*)&legacy_box) + offsetof(EtchBoxDesc, shadows),
               0xFF, sizeof(legacy_box) - offsetof(EtchBoxDesc, shadows));

        EtchFrameDesc lf = etch_frame_desc_default();
        lf.viewport_w = 320u;
        lf.viewport_h = 160u;
        etch_begin_frame(ctx, &lf);
        etch_box(&legacy_box);
        etch_end_frame(ctx);

        const EtchRect lb = etch_element_bounds(legacy_id);
        EtchPrim prim0;
        memset(&prim0, 0, sizeof(prim0));
        if (lb.w != 120.0f || lb.h != 48.0f ||
            etch_frame_prim_count(ctx) != 1u ||
            !etch_get_frame_prim(ctx, 0u, &prim0)) {
            return false;
        }
        const uint32_t kind = prim0.style.x & 0xFu;
        const uint32_t flags = (prim0.style.x >> 4) & 0x3Fu;
        if (kind != (uint32_t)ETCH_PRIM_RECT ||
            (flags & (uint32_t)(ETCH_PRIM_FLAG_LINEAR_GRAD | ETCH_PRIM_FLAG_RADIAL_GRAD)) != 0u) {
            return false;
        }
    }

    /* Exercise live C99 elevation, multi-stop gradient, and rotated layer descriptors. */
    {
        EtchFrameDesc vf = etch_frame_desc_default();
        vf.viewport_w = 320u;
        vf.viewport_h = 160u;
        etch_begin_frame(ctx, &vf);

        EtchLayerDesc rot_layer = etch_layer_desc_default();
        rot_layer.rotation_rad = 0.25f;
        etch_push_layer(&rot_layer);

        EtchBoxDesc card = etch_box_desc_default();
        card.id = etch_id("c_fx_card");
        card.width = etch_sizing_fixed(140.0f);
        card.height = etch_sizing_fixed(64.0f);
        card.elevation = ETCH_ELEVATION_MD;
        card.gradient = etch_gradient_desc_default();
        card.gradient.kind = ETCH_GRADIENT_LINEAR;
        card.gradient.dir = etch_vec2(1.0f, 0.0f);
        card.gradient.stop_count = 3u;
        card.gradient.stops[0].color = etch_rgb_hex(0xEF4444u, 255u);
        card.gradient.stops[0].position = 0.0f;
        card.gradient.stops[1].color = etch_rgb_hex(0x10B981u, 255u);
        card.gradient.stops[1].position = 0.5f;
        card.gradient.stops[2].color = etch_rgb_hex(0x3B82F6u, 255u);
        card.gradient.stops[2].position = 1.0f;
        etch_begin_box(&card);

        EtchRectDrawDesc gr = etch_rect_draw_desc_default();
        gr.rect = etch_rect(8.0f, 8.0f, 40.0f, 40.0f);
        gr.gradient = card.gradient;
        gr.gradient.kind = ETCH_GRADIENT_RADIAL;
        etch_draw_rect(&gr);

        etch_end_box();
        etch_pop_layer();
        etch_end_frame(ctx);

        if (etch_frame_prim_count(ctx) < 2u) {
            return false;
        }
    }

    return true;
}

typedef char c_chk_abi_version[(ETCH_ABI_VERSION == 2u) ? 1 : -1];
typedef char c_chk_position_mode[(ETCH_POSITION_FLOW == 0 && ETCH_POSITION_ABSOLUTE == 1) ? 1 : -1];
typedef char c_chk_insets[(ETCH_INSET_NONE == 0u && ETCH_INSET_LEFT == 1u &&
                           ETCH_INSET_TOP == 2u && ETCH_INSET_RIGHT == 4u &&
                           ETCH_INSET_BOTTOM == 8u && ETCH_INSET_ALL == 15u) ? 1 : -1];
typedef char c_chk_baseline[(ETCH_ALIGN_Y_BASELINE == 3 && ETCH_ALIGN_SELF_BASELINE == 5) ? 1 : -1];
typedef char c_chk_a11y_scroll[(ETCH_A11Y_ACT_SCROLL_UP == 8 && ETCH_A11Y_ACT_SCROLL_DOWN == 9) ? 1 : -1];
typedef char c_chk_gesture[(ETCH_GESTURE_NONE == 0 && ETCH_GESTURE_BEGIN == 1 &&
                            ETCH_GESTURE_UPDATE == 2 && ETCH_GESTURE_END == 3 &&
                            ETCH_GESTURE_CANCEL == 4) ? 1 : -1];
typedef char c_chk_blend[(ETCH_BLEND_NORMAL == 0 && ETCH_BLEND_ADDITIVE == 1 &&
                          ETCH_BLEND_MULTIPLY == 2 && ETCH_BLEND_SCREEN == 3) ? 1 : -1];
typedef char c_chk_alpha_mask[(ETCH_ALPHA_MASK_NONE == 0 && ETCH_ALPHA_MASK_ROUNDED == 1 &&
                               ETCH_ALPHA_MASK_LINEAR_GRADIENT == 2 &&
                               ETCH_ALPHA_MASK_RADIAL_SPOTLIGHT == 3 &&
                               ETCH_ALPHA_MASK_TEXTURE == 4) ? 1 : -1];
typedef char c_chk_font_axes[(ETCH_OT_TAG('w', 'g', 'h', 't') == ETCH_AXIS_WGHT &&
                              ETCH_OT_TAG('w', 'd', 't', 'h') == ETCH_AXIS_WDTH &&
                              ETCH_OT_TAG('o', 'p', 's', 'z') == ETCH_AXIS_OPSZ &&
                              ETCH_OT_TAG('s', 'l', 'n', 't') == ETCH_AXIS_SLNT &&
                              ETCH_OT_TAG('i', 't', 'a', 'l') == ETCH_AXIS_ITAL) ? 1 : -1];
typedef char c_chk_opentype_flags[(ETCH_OT_NONE == 0u && ETCH_OT_NO_LIGA == (1u << 0) &&
                                   ETCH_OT_TABULAR_NUMS == (1u << 1) && ETCH_OT_SLASHED_ZERO == (1u << 2) &&
                                   ETCH_OT_SMALL_CAPS == (1u << 3) && ETCH_OT_OLDSTYLE_NUMS == (1u << 4) &&
                                   ETCH_OT_FRACTIONS == (1u << 5) && ETCH_OT_STYLISTIC_SET01 == (1u << 6) &&
                                   ETCH_OT_STYLISTIC_SET02 == (1u << 7)) ? 1 : -1];

static bool test_hybrid_text_c_abi(EtchContext* ctx) {
    const EtchAlphaMaskDesc mask_def = etch_alpha_mask_desc_default();
    if (mask_def.kind != ETCH_ALPHA_MASK_NONE || mask_def.invert ||
        mask_def.angle_deg != 90.0f || mask_def.start_t != 0.0f || mask_def.end_t != 1.0f ||
        mask_def.alpha_start != 1.0f || mask_def.alpha_end != 0.0f ||
        mask_def.center_norm.x != 0.5f || mask_def.center_norm.y != 0.5f ||
        mask_def.radius_norm.x != 0.5f || mask_def.radius_norm.y != 0.5f ||
        mask_def.texture != NULL || mask_def.uv.w != 1.0f || mask_def.uv.h != 1.0f ||
        mask_def.continuous_corners) {
        return false;
    }

    const EtchBoxDesc bd = etch_box_desc_default();
    const EtchImageDesc imd = etch_image_desc_default();
    const EtchLayerDesc ld = etch_layer_desc_default();
    const EtchTextDesc td = etch_text_desc_default();
    if (bd.blend_mode != ETCH_BLEND_NORMAL || imd.blend_mode != ETCH_BLEND_NORMAL ||
        ld.blend_mode != ETCH_BLEND_NORMAL || ld.alpha_mask.kind != ETCH_ALPHA_MASK_NONE ||
        td.opentype_flags != ETCH_OT_NONE || td.font_features != NULL || td.font_feature_count != 0u) {
        return false;
    }

    /* etch_create_font_variation validation & deduplication */
    {
        if (etch_create_font_variation(NULL, ETCH_FONT_SANS, NULL, 0u, NULL, 0u) != ETCH_INVALID_FONT ||
            etch_create_font_variation(ctx, 60u, NULL, 0u, NULL, 0u) != ETCH_INVALID_FONT ||
            etch_create_font_variation(ctx, ETCH_FONT_SANS, NULL, 0u, NULL, 0u) != ETCH_FONT_SANS) {
            return false;
        }
        const EtchFontAxisValue axes1[2] = {
            { ETCH_AXIS_WGHT, 650.0f },
            { ETCH_AXIS_WDTH, 95.0f }
        };
        const EtchFontAxisValue axes2[2] = {
            { ETCH_AXIS_WDTH, 95.0f },
            { ETCH_AXIS_WGHT, 650.0f }
        };
        const EtchFontFeature feats[2] = {
            { ETCH_OT_TAG('t', 'n', 'u', 'm'), 1u },
            { ETCH_OT_TAG('z', 'e', 'r', 'o'), 1u }
        };
        const uint16_t v1 = etch_create_font_variation(ctx, ETCH_FONT_SANS, axes1, 2u, feats, 2u);
        const uint16_t v2 = etch_create_font_variation(ctx, ETCH_FONT_SANS, axes2, 2u, feats, 2u);
        if (v1 == ETCH_INVALID_FONT || v1 == ETCH_FONT_SANS || !etch_is_font_loaded(ctx, v1) || v2 != v1) {
            return false;
        }

        /* Live frame exercising BlendMode, AlphaMaskDesc, OpenType flags/features, and variation font */
        EtchFrameDesc fd = etch_frame_desc_default();
        fd.viewport_w = 320u;
        fd.viewport_h = 160u;
        etch_begin_frame(ctx, &fd);

        EtchLayerDesc layer = etch_layer_desc_default();
        layer.blend_mode = ETCH_BLEND_SCREEN;
        layer.alpha_mask = etch_alpha_mask_desc_default();
        layer.alpha_mask.kind = ETCH_ALPHA_MASK_LINEAR_GRADIENT;
        layer.alpha_mask.angle_deg = 0.0f;
        layer.alpha_mask.alpha_start = 1.0f;
        layer.alpha_mask.alpha_end = 0.2f;
        etch_push_layer(&layer);

        EtchBoxDesc card = etch_box_desc_default();
        card.id = etch_id("c_ht_blend_box");
        card.width = etch_sizing_fixed(180.0f);
        card.height = etch_sizing_fixed(64.0f);
        card.background = etch_rgb_hex(0x38BDF8u, 255u);
        card.blend_mode = ETCH_BLEND_MULTIPLY;
        etch_begin_box(&card);

        EtchTextDesc ot = etch_text_desc_default();
        ot.font_id = v1;
        ot.font_size_px = 16.0f;
        ot.opentype_flags = ETCH_OT_TABULAR_NUMS | ETCH_OT_SLASHED_ZERO;
        ot.font_features = feats;
        ot.font_feature_count = 2u;
        etch_text(ETCH_STR_LIT("0123.45 ms"), &ot);

        etch_end_box();
        etch_pop_layer();
        etch_end_frame(ctx);

        if (etch_frame_prim_count(ctx) < 2u) {
            return false;
        }
    }

    return true;
}

static bool verify_borrow_pixels(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* data) {
    (void)data;
    if (w != 9 || h != 4 || pitch < w * 4u) return false;
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const uint8_t* px = rgba + y * pitch + x * 4u;
            if (px[0] || px[1] != 255u || px[2] || px[3] != 255u) return false;
        }
    }
    return true;
}

static bool test_borrowed_device(EtchContext* owner) {
    struct SDL_GPUDevice* gpu = etch_gpu_device(owner);
    EtchContextDesc desc = etch_context_desc_default();
    desc.headless = true;
    EtchContext* view = etch_create_context(&desc);
    if (!view) return false;
    EtchFrameDesc frame = etch_frame_desc_default();
    frame.viewport_w = 9u;
    frame.viewport_h = 4u;
    etch_begin_frame(view, &frame);
    bool ok = !etch_borrow_gpu_device(view, gpu);
    etch_end_frame(view);
    ok = ok && !etch_borrow_gpu_device(view, NULL) && etch_borrow_gpu_device(view, gpu) &&
         !etch_borrow_gpu_device(view, gpu) && etch_gpu_device(view) == gpu &&
         etch_gpu_device_generation(view) == 1u && etch_gpu_status(view) == ETCH_GPU_READY;
    EtchReadPixelsDesc pixels = etch_read_pixels_desc_default();
    pixels.frame_width = frame.viewport_w;
    pixels.frame_height = frame.viewport_h;
    pixels.clear_color = etch_rgba8(0u, 255u, 0u, 255u);
    pixels.receive = verify_borrow_pixels;
    ok = ok && etch_render_headless_pixels(view, &pixels);
    etch_mark_gpu_device_lost(view);
    ok = ok && !etch_recreate_gpu_device(view, NULL) && etch_gpu_status(view) == ETCH_GPU_LOST;
    etch_destroy_context(view);
    etch_set_current_context(owner);
    etch_begin_frame(owner, &frame);
    etch_end_frame(owner);
    return ok && etch_gpu_status(owner) == ETCH_GPU_READY && etch_gpu_device(owner) == gpu &&
           etch_render_headless_pixels(owner, &pixels);
}

static bool test_desktop_tooling_c_abi(EtchContext* ctx) {
    /* System preferences application, active text scale & layout direction */
    {
        EtchSystemPreferences ov;
        memset(&ov, 0, sizeof(ov));
        ov.theme = ETCH_SYSTEM_THEME_DARK;
        ov.text_scale = 1.25f;
        ov.layout_direction = ETCH_LAYOUT_RTL;
        etch_set_system_preferences_override(ctx, &ov);
        etch_apply_system_preferences(ctx, false, true, true);
        const float ts = etch_active_text_scale(ctx);
        const EtchLayoutDirection dir = etch_active_layout_direction(ctx);
        if (ts < 1.2f || ts > 1.3f || dir != ETCH_LAYOUT_RTL) {
            return false;
        }
        /* Restore neutral LTR / 1.0 text scale before clearing override */
        ov.text_scale = 1.0f;
        ov.layout_direction = ETCH_LAYOUT_LTR;
        etch_set_system_preferences_override(ctx, &ov);
        etch_apply_system_preferences(ctx, false, true, true);
        if (etch_active_text_scale(ctx) < 0.99f || etch_active_text_scale(ctx) > 1.01f ||
            etch_active_layout_direction(ctx) != ETCH_LAYOUT_LTR) {
            return false;
        }
        etch_set_system_preferences_override(ctx, NULL);
        etch_apply_system_preferences(ctx, false, false, false);
    }

    /* Pointer gesture phase & active touch points */
    {
        EtchTouchPoint touches[4];
        memset(touches, 0, sizeof(touches));
        if (etch_pointer_gesture_phase(ctx) != ETCH_GESTURE_NONE ||
            etch_active_touch_points(touches, 4u, ctx) != 0u) {
            return false;
        }
    }

    /* Multi-MIME clipboard API */
    {
        EtchArena clip_arena = etch_arena_create(512u);
        if (!clip_arena.base) return false;
        if (etch_set_clipboard_mime(NULL, 1u) ||
            etch_has_clipboard_mime(etch_str_n(NULL, 0u, false))) {
            etch_arena_destroy(&clip_arena);
            return false;
        }
        static const uint8_t kClipPayload[4] = { 'o', 'k', '4', '2' };
        EtchMimeDragEntry entry;
        entry.mime_type = ETCH_STR_LIT("application/x-etch-c99-test");
        entry.bytes = kClipPayload;
        entry.size = 4u;
        if (etch_set_clipboard_mime(&entry, 1u)) {
            const bool has_it = etch_has_clipboard_mime(ETCH_STR_LIT("application/x-etch-c99-test"));
            const EtchClipboardMimeData got = etch_get_clipboard_mime(
                ETCH_STR_LIT("application/x-etch-c99-test"), &clip_arena);
            if (!has_it || got.size_bytes != 4u || !got.bytes ||
                memcmp(got.bytes, kClipPayload, 4u) != 0) {
                etch_arena_destroy(&clip_arena);
                return false;
            }
        }
        etch_arena_destroy(&clip_arena);
    }

    /* CPU-side image decode, SVG rasterization & free */
    {
        EtchDecodedImage img;
        memset(&img, 0, sizeof(img));
        static const uint8_t kBadBytes[4] = { 0xDEu, 0xADu, 0xBEu, 0xEFu };
        if (etch_decode_image_memory(kBadBytes, sizeof(kBadBytes), &img) ||
            etch_decode_image_memory(NULL, 0u, &img)) {
            return false;
        }
        static const uint8_t kTga1x1[22] = {
            0u, 0u, 2u,
            0u, 0u, 0u, 0u, 0u,
            0u, 0u, 0u, 0u,
            1u, 0u,
            1u, 0u,
            32u, 0x28u,
            0x10u, 0x80u, 0xF0u, 0xFFu
        };
        if (!etch_decode_image_memory(kTga1x1, sizeof(kTga1x1), &img) ||
            img.rgba == NULL || img.width != 1u || img.height != 1u) {
            etch_free_decoded_image(&img);
            return false;
        }
        etch_free_decoded_image(&img);
        if (img.rgba != NULL || img.width != 0u || img.height != 0u) {
            return false;
        }

        static const char kSvg16[] =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\">"
            "<rect width=\"16\" height=\"16\" fill=\"#38BDF8\"/></svg>";
        EtchSvgRasterDesc rdesc = etch_svg_raster_desc_default();
        EtchDecodedImage svg_img;
        memset(&svg_img, 0, sizeof(svg_img));
        if (!etch_rasterize_svg_memory(kSvg16, sizeof(kSvg16) - 1u, &rdesc, &svg_img) ||
            svg_img.rgba == NULL || svg_img.width == 0u || svg_img.height == 0u) {
            etch_free_decoded_image(&svg_img);
            return false;
        }
        etch_free_decoded_image(&svg_img);
        if (svg_img.rgba != NULL) {
            return false;
        }
    }

    /* GPU device-lost state transition on isolated headless context + async readback contract */
    {
        if (etch_begin_async_readback(ctx, 0u, 0u, etch_rgba8(0u, 0u, 0u, 255u)) ||
            etch_poll_async_readback(ctx, NULL, NULL) > 0) {
            return false;
        }
        EtchContextDesc lcd = etch_context_desc_default();
        lcd.headless = true;
        EtchContext* lost_ctx = etch_create_context(&lcd);
        if (!lost_ctx) return false;
        const bool has_gpu = (etch_gpu_device(lost_ctx) != NULL);
        bool lost_ok = true;
        if (has_gpu) {
            if (!test_borrowed_device(lost_ctx)) { etch_destroy_context(lost_ctx); return false; }
            etch_mark_gpu_device_lost(lost_ctx);
            lost_ok = (etch_gpu_status(lost_ctx) == ETCH_GPU_LOST);
            lost_ok = lost_ok && etch_recreate_gpu_device(lost_ctx, NULL) &&
                      (etch_gpu_status(lost_ctx) == ETCH_GPU_READY);
            EtchFrameDesc afd = etch_frame_desc_default();
            afd.viewport_w = 32u; afd.viewport_h = 32u;
            etch_begin_frame(lost_ctx, &afd);
            etch_end_frame(lost_ctx);
            lost_ok = lost_ok && etch_begin_async_readback(lost_ctx, 32u, 32u, etch_rgba8(12u, 24u, 36u, 255u));
            int32_t pr = 0;
            const clock_t start_clk = clock();
            while (pr == 0 && (clock() - start_clk) < (clock_t)(2 * CLOCKS_PER_SEC)) {
                pr = etch_poll_async_readback(lost_ctx, NULL, NULL);
            }
            lost_ok = lost_ok && (pr == 1);
        }
        etch_destroy_context(lost_ctx);
        etch_set_current_context(ctx);
        if (!lost_ok) return false;
    }

    /* Trace percentile summary */
    {
        EtchTracePercentiles pct;
        memset(&pct, 0, sizeof(pct));
        if (etch_trace_compute_percentiles(ctx, NULL)) {
            return false;
        }
        etch_trace_clear(ctx);
        etch_set_trace_enabled(ctx, true);
        for (int pass = 0; pass < 2; ++pass) {
            EtchFrameDesc fd = etch_frame_desc_default();
            fd.viewport_w = 240u;
            fd.viewport_h = 120u;
            etch_begin_frame(ctx, &fd);
            EtchBoxDesc b = etch_box_desc_default();
            b.width = etch_sizing_fixed(60.0f);
            b.height = etch_sizing_fixed(24.0f);
            etch_box(&b);
            etch_end_frame(ctx);
        }
        const uint32_t sc = etch_trace_sample_count(ctx);
        const bool got_pct = etch_trace_compute_percentiles(ctx, &pct);
        etch_trace_clear(ctx);
        etch_set_trace_enabled(ctx, false);
        if (sc > 0u) {
            if (!got_pct || pct.sample_count != sc) return false;
        } else if (got_pct) {
            return false;
        }
    }

    /* Dock JSON save/load & window pane re-dock */
    {
        const uint32_t dk1 = etch_id("c_dt_dk1");
        const uint32_t dk2 = etch_id("c_dt_dk2");
        const uint32_t dk3 = etch_id("c_dt_dk3");
        const uint32_t p1 = etch_id("c_dt_p1");
        const uint32_t p2 = etch_id("c_dt_p2");
        const uint32_t p3 = etch_id("c_dt_p3");
        const uint32_t r1 = etch_dock_reset_root(dk1);
        uint32_t la = 0u, lb = 0u;
        if (!r1 || !etch_dock_split_node(dk1, r1, ETCH_AXIS_ROW, 0.4f, &la, &lb, 0u, 80.0f, 80.0f)) {
            return false;
        }
        EtchDockPaneDesc dp1 = etch_dock_pane_desc_default();
        dp1.id = p1; dp1.title = ETCH_STR_LIT("Pane1");
        EtchDockPaneDesc dp2 = etch_dock_pane_desc_default();
        dp2.id = p2; dp2.title = ETCH_STR_LIT("Pane2");
        if (!etch_dock_add_pane(dk1, la, &dp1) || !etch_dock_add_pane(dk1, lb, &dp2)) {
            return false;
        }
        char json_buf[2048];
        const uint32_t req = etch_dock_save_layout_json(dk1, json_buf, (uint32_t)sizeof(json_buf));
        if (req == 0u || req >= (uint32_t)sizeof(json_buf) ||
            !etch_dock_load_layout_json(dk2, etch_str_n(json_buf, req, false)) ||
            etch_dock_find_pane_leaf(dk2, p1) == 0u ||
            etch_dock_find_pane_leaf(dk2, p2) == 0u) {
            return false;
        }
        if (etch_dock_load_layout_json(dk2, ETCH_STR_LIT("{invalid")) ||
            etch_dock_find_pane_leaf(dk2, p1) == 0u) {
            return false;
        }
        const uint32_t r3 = etch_dock_reset_root(dk3);
        EtchDockPaneDesc dp3 = etch_dock_pane_desc_default();
        dp3.id = p3; dp3.title = ETCH_STR_LIT("Host");
        if (!r3 || !etch_dock_add_pane(dk3, r3, &dp3) ||
            etch_dock_redock_window_panes(NULL, dk2, dk3, p3, ETCH_DOCK_RIGHT, NULL) != 2u ||
            etch_dock_find_pane_leaf(dk3, p1) == 0u ||
            etch_dock_find_pane_leaf(dk3, p2) == 0u) {
            return false;
        }
    }

    /* Table frozen columns & column order */
    {
        const uint32_t tid = etch_id("c_dt_tbl");
        etch_table_set_frozen_columns(tid, 1u);
        if (etch_table_frozen_columns(tid) != 1u) return false;
        const uint32_t bad_ord[3] = { 0u, 0u, 1u };
        const uint32_t good_ord[3] = { 2u, 0u, 1u };
        uint32_t out_ord[3] = { 0u, 0u, 0u };
        if (etch_table_set_column_order(tid, bad_ord, 3u) ||
            !etch_table_set_column_order(tid, good_ord, 3u) ||
            etch_table_get_column_order(tid, out_ord, 3u) != 3u ||
            out_ord[0] != 2u || out_ord[1] != 0u || out_ord[2] != 1u) {
            return false;
        }
    }

    /* Command shortcut rebinding & chord/scope descriptor fields */
    {
        EtchCommandDesc cd = etch_command_desc_default();
        cd.id = 9101u;
        cd.name = ETCH_STR_LIT("c.dt.cmd");
        cd.title = ETCH_STR_LIT("Desktop Cmd");
        cd.shortcut_mods = (uint16_t)ETCH_MOD_CTRL;
        cd.shortcut_keycode = (uint32_t)'k';
        cd.scope_id = etch_id("c_dt_scope");
        cd.chord_mods = (uint16_t)ETCH_MOD_CTRL;
        cd.chord_keycode = (uint32_t)'c';
        if (!etch_register_command(ctx, &cd) ||
            !etch_rebind_command_shortcut(ctx, 9101u, (uint16_t)(ETCH_MOD_CTRL | ETCH_MOD_SHIFT), (uint32_t)'m', (uint16_t)ETCH_MOD_ALT, (uint32_t)'n')) {
            return false;
        }
        EtchCommandDesc got;
        memset(&got, 0, sizeof(got));
        if (!etch_get_command(ctx, etch_command_count(ctx) - 1u, &got) ||
            got.id != 9101u || got.scope_id != cd.scope_id ||
            got.shortcut_keycode != (uint32_t)'m' ||
            got.chord_mods != ETCH_MOD_ALT || got.chord_keycode != (uint32_t)'n') {
            (void)etch_unregister_command(ctx, 9101u);
            return false;
        }
        if (!etch_unregister_command(ctx, 9101u)) return false;
    }

    /* A11y scroll actions */
    {
        const uint32_t scroll_id = etch_id("c_dt_a11y_scroll");
        EtchFrameDesc fd = etch_frame_desc_default();
        fd.viewport_w = 240u;
        fd.viewport_h = 120u;
        fd.dt_seconds = 1.0f / 60.0f;
        fd.pointer_pos = etch_vec2(16.0f, 16.0f);
        etch_begin_frame(ctx, &fd);
        etch_emit_a11y_node(scroll_id, ETCH_A11Y_SCROLL_AREA, ETCH_STR_LIT("A11yScroll"),
            etch_str_n(NULL, 0u, false), 0u,
            (1u << ETCH_A11Y_ACT_SCROLL_UP) | (1u << ETCH_A11Y_ACT_SCROLL_DOWN),
            0.0f, etch_rect(0.0f, 0.0f, 120.0f, 80.0f));
        etch_end_frame(ctx);

        if (!etch_perform_a11y_action(scroll_id, ETCH_A11Y_ACT_SCROLL_DOWN, 0.0f, etch_str_n(NULL, 0u, false), ctx, NULL) ||
            !etch_perform_a11y_action(scroll_id, ETCH_A11Y_ACT_SCROLL_UP, 0.0f, etch_str_n(NULL, 0u, false), ctx, NULL)) {
            return false;
        }
    }

    return true;
}

typedef struct CMobileEvents {
    EtchContext* ctx;
    EtchAppLifecycleState state;
    unsigned transitions;
    unsigned warnings;
} CMobileEvents;

static void c_mobile_lifecycle(EtchContext* ctx, EtchAppLifecycleState state, void* data) {
    CMobileEvents* events = (CMobileEvents*)data;
    if (ctx == events->ctx) {
        events->state = state;
        ++events->transitions;
    }
}

static void c_mobile_low_memory(EtchContext* ctx, void* data) {
    CMobileEvents* events = (CMobileEvents*)data;
    if (ctx == events->ctx) ++events->warnings;
}

static bool test_mobile_abi(EtchContext* ctx) {
    CMobileEvents events = {ctx, ETCH_APP_LIFECYCLE_FOREGROUND, 0u, 0u};
    SDL_Event event = {0};
    const EtchSafeAreaInsets safe = {12.0f, 4.0f, 8.0f, 2.0f};
    const EtchSafeAreaInsets keyboard = {0.0f, 0.0f, 150.0f, 0.0f};
    bool ok = etch_window_safe_area_insets(ctx, NULL).top == 0.0f &&
        etch_window_keyboard_insets(ctx, NULL).bottom == 0.0f &&
        etch_app_lifecycle_state(ctx) == ETCH_APP_LIFECYCLE_FOREGROUND &&
        etch_create_mobile_window(NULL, 0u) == NULL &&
        etch_input_density(ctx) == ETCH_INPUT_DENSITY_AUTO &&
        etch_is_touch_density(ctx) == etch_is_mobile_platform();
    EtchTextInputDesc input = etch_text_input_desc_default();
    EtchTextInputKind kind = ETCH_TEXT_INPUT_KIND_EMAIL;
    EtchTextCapitalization capitalization = ETCH_TEXT_CAPITALIZATION_WORDS;
    ok = ok && input.input_kind == ETCH_TEXT_INPUT_KIND_TEXT && input.capitalization == ETCH_TEXT_CAPITALIZATION_NONE &&
        !input.disable_autocorrect && !input.hide_touch_handles && ETCH_TEXT_INPUT_KIND_PASSWORD == 6 &&
        ETCH_TEXT_CAPITALIZATION_LETTERS == 3;
    input.input_kind = kind;
    input.capitalization = capitalization;
    input.disable_autocorrect = true;
    input.hide_touch_handles = true;
    const EtchFrameDesc frame = etch_frame_desc_default();
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_AC_BACK;
    etch_process_event(ctx, &event);
    etch_begin_frame(ctx, &frame);
    ok = ok && etch_back_button_pressed(ctx) && etch_consume_back_button(ctx) && !etch_back_button_pressed(ctx) &&
        !etch_consume_back_button(ctx) && !etch_long_press_triggered(1u) &&
        etch_scroll_overscroll(1u).x == 0.0f && etch_scroll_overscroll(1u).y == 0.0f;
    const EtchTextInputResult input_result = etch_text_input(&input);
    ok = ok && input_result.byte_length == 0u;
    etch_end_frame(ctx);
    etch_set_window_safe_area_override(ctx, &safe, NULL);
    const EtchSafeAreaInsets actual = etch_window_safe_area_insets(ctx, NULL);
    ok = ok && actual.top == 12.0f && actual.right == 4.0f && actual.bottom == 8.0f && actual.left == 2.0f;
    etch_set_window_safe_area_override(ctx, NULL, NULL);
    ok = ok && etch_window_safe_area_insets(ctx, NULL).top == 0.0f;
    etch_set_window_keyboard_insets(ctx, keyboard, NULL);
    ok = ok && etch_window_keyboard_insets(ctx, NULL).bottom == 150.0f;
    etch_set_window_keyboard_insets(ctx, (EtchSafeAreaInsets){0}, NULL);
    etch_set_input_density(ctx, ETCH_INPUT_DENSITY_TOUCH);
    ok = ok && etch_input_density(ctx) == ETCH_INPUT_DENSITY_TOUCH && etch_is_touch_density(ctx);
    etch_set_input_density(ctx, ETCH_INPUT_DENSITY_DESKTOP);
    ok = ok && !etch_is_touch_density(ctx);
    etch_set_input_density(ctx, ETCH_INPUT_DENSITY_AUTO);
    etch_trigger_haptic(ETCH_HAPTIC_SELECTION);
    etch_set_app_lifecycle_callback(ctx, c_mobile_lifecycle, &events);
    etch_set_low_memory_callback(ctx, c_mobile_low_memory, &events);
    event.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
    etch_process_event(ctx, &event);
    event.type = SDL_EVENT_DID_ENTER_BACKGROUND;
    etch_process_event(ctx, &event);
    ok = ok && events.state == ETCH_APP_LIFECYCLE_BACKGROUND && events.transitions == 1u &&
        etch_render_window(ctx, etch_rgb_hex(0u, 255u), NULL) == ETCH_WINDOW_RENDER_SKIPPED && etch_gpu_status(ctx) == ETCH_GPU_UNINITIALIZED;
    event.type = SDL_EVENT_LOW_MEMORY;
    etch_process_event(ctx, &event);
    event.type = SDL_EVENT_WILL_ENTER_FOREGROUND;
    etch_process_event(ctx, &event);
    event.type = SDL_EVENT_DID_ENTER_FOREGROUND;
    etch_process_event(ctx, &event);
    ok = ok && events.state == ETCH_APP_LIFECYCLE_FOREGROUND && events.transitions == 2u && events.warnings == 1u;
    etch_set_app_lifecycle_callback(ctx, NULL, NULL);
    etch_set_low_memory_callback(ctx, NULL, NULL);
    etch_trim_memory(ctx, true);
    return ok;
}

int main(void) {
    if (!test_abi_and_arena()) {
        fprintf(stderr, "c99_abi_smoke: test_abi_and_arena failed\n");
        return 1;
    }

    EtchContextDesc cd = etch_context_desc_default();
    cd.headless = true;
    cd.max_prims_per_frame = 64u;
    EtchContext* ctx = etch_create_context(&cd);
    if (!ctx) {
        fprintf(stderr, "c99_abi_smoke: etch_create_context failed\n");
        return 1;
    }
    /* Opaque handle, empty results and headless refusal use the public C ABI. */
    {
        EtchFileDialogInbox* inbox = etch_create_file_dialog_inbox(ctx);
        if (!inbox || etch_poll_file_dialog_inbox(inbox, NULL).ready ||
            etch_start_file_dialog(inbox, ETCH_DIALOG_OPEN_FILE, NULL, NULL, 0u, NULL, 1u, false)) {
            fprintf(stderr, "c99_abi_smoke: dialog inbox contract failed\n");
            etch_destroy_file_dialog_inbox(inbox);
            etch_destroy_context(ctx);
            return 1;
        }
        etch_destroy_file_dialog_inbox(inbox);
    }

    if (!test_mobile_abi(ctx)) {
        fprintf(stderr, "c99_abi_smoke: test_mobile_abi failed\n");
        etch_destroy_context(ctx);
        return 1;
    }
    if (etch_gpu_status(ctx) != ETCH_GPU_UNINITIALIZED || etch_gpu_driver_name(ctx)[0] != '\0') return 1;
    const EtchReadPixelsDesc capture = etch_read_pixels_desc_default();
    if (capture.struct_size != sizeof(capture) || etch_render_headless_pixels(ctx, &capture) ||
        etch_render_headless_pixels(ctx, NULL) || etch_render_to_texture(ctx, NULL) ||
        etch_gpu_status(ctx) != ETCH_GPU_UNINITIALIZED) return 1;
    const EtchRenderTargetDesc output = etch_render_target_desc_default();
    if (output.struct_size != sizeof(output) || etch_render_to_texture(ctx, &output)) {
        fprintf(stderr, "c99_abi_smoke: invalid texture target accepted\n");
        etch_destroy_context(ctx);
        return 1;
    }

    uint32_t selected_focus=70u, selected_anchor=70u;
    uint64_t selected_bits[2]={0u,64u};
    EtchTableSelection selection={&selected_focus,&selected_anchor,selected_bits,2u};
    const bool ok_closure=etch_table_row_selected(&selection,70u) &&
        !etch_table_row_selected(&selection,69u) && !etch_table_row_selected(&selection,128u) &&
        etch_table_desc_default().horizontal_scroll && etch_table_desc_default().keyboard_navigation &&
        etch_split_desc_default().divider_hit_px==8.0f &&
        !etch_box_desc_default().shrink_height && etch_rect_draw_desc_default().border_align==ETCH_BORDER_INSIDE;
    const bool ok_numerals = etch_set_font_tabular_numbers(ctx, ETCH_FONT_SANS, true) &&
        etch_set_font_tabular_numbers(ctx, ETCH_FONT_SANS, false);
    const EtchFontMetrics fm_base = etch_font_metrics(ETCH_FONT_SANS, 16.0f);
    const bool ok_scale_set = etch_font_scale_adjust(ctx, ETCH_FONT_SANS) == 1.0f &&
        etch_set_font_scale_adjust(ctx, ETCH_FONT_SANS, 1.25f) &&
        etch_font_scale_adjust(ctx, ETCH_FONT_SANS) == 1.25f;
    const EtchFontMetrics fm_scaled = etch_font_metrics(ETCH_FONT_SANS, 16.0f);
    const bool ok_scale_clamp = etch_set_font_scale_adjust(ctx, ETCH_FONT_SANS, 0.1f) &&
        etch_font_scale_adjust(ctx, ETCH_FONT_SANS) == 0.5f &&
        etch_set_font_scale_adjust(ctx, ETCH_FONT_SANS, 1.0f) &&
        etch_font_scale_adjust(ctx, ETCH_FONT_SANS) == 1.0f &&
        fm_base.line_height > 0.0f &&
        fm_scaled.line_height > fm_base.line_height * 1.24f &&
        fm_scaled.line_height < fm_base.line_height * 1.26f;
    const EtchShaderSurfaceCreateDesc surface=etch_shader_surface_create_desc_default();
    const EtchShaderSurfaceEvalDesc eval=etch_shader_surface_eval_desc_default();
    const EtchTerminalCell cell=etch_terminal_cell_default();
    const EtchSheetDesc sheet=etch_sheet_desc_default();
    const EtchLayerDesc fx_layer=etch_layer_desc_default();
    const EtchTextSpan fx_span=etch_text_span_default();
    const EtchTextDrawDesc fx_text_draw=etch_text_draw_desc_default();
    const EtchImageDesc fx_img=etch_image_desc_default();
    const EtchImageDrawDesc fx_img_draw=etch_image_draw_desc_default();
    EtchBoxDesc box_def_chk = etch_box_desc_default();
    box_def_chk.edge_fade = (EtchPadding){8.0f, 8.0f, 12.0f, 12.0f};
    const uint16_t sys_font = etch_load_system_font(ctx, ETCH_STR_LIT("Segoe UI"), ETCH_FONT_WEIGHT_BOLD, ETCH_INVALID_FONT);
    const bool ok_font_fallback = !etch_set_font_fallback(ctx, ETCH_FONT_SANS, ETCH_FONT_SANS) &&
        !etch_set_font_fallback(ctx, ETCH_FONT_SANS, 50u) &&
        etch_set_font_fallback(ctx, ETCH_FONT_SANS, sys_font) &&
        etch_set_font_fallback(ctx, ETCH_FONT_SANS, ETCH_INVALID_FONT);
    const bool ok_text_layer_c99 = ok_scale_set && ok_scale_clamp && ok_font_fallback && !surface.enable_feedback &&
        fx_text_draw.shadow_color.a == 0u && fx_text_draw.shadow_offset.x == 0.0f &&
        fx_text_draw.shadow_offset.y == 0.0f && fx_text_draw.shadow_blur == 0.0f &&
        etch_box_desc_default().edge_fade.left == 0.0f && etch_box_desc_default().edge_fade.top == 0.0f &&
        sys_font != ETCH_INVALID_FONT && etch_is_font_loaded(ctx, sys_font) &&
        !etch_is_window_minimized(ctx, NULL);
    const EtchFileDialogResult empty_dlg = etch_poll_file_dialog(ctx, NULL);
    const bool ok_layout_dialog_c99 = !empty_dlg.ready && !etch_open_folder_dialog(ctx, NULL, NULL, 7u, false) &&
        sheet.show_handle && !sheet.dismiss_on_backdrop && !sheet.dismiss_on_escape && sheet.corner_radius_px == 16.0f &&
        box_def_chk.justify == ETCH_JUSTIFY_START && box_def_chk.align_self == ETCH_ALIGN_SELF_AUTO &&
        box_def_chk.flex_grow == 0.0f && box_def_chk.flex_shrink == 1.0f && box_def_chk.grid_row_span == 1u &&
        !box_def_chk.flip_on_overflow && box_def_chk.hitbox_behavior == ETCH_HITBOX_NORMAL &&
        !box_def_chk.stick_to_bottom &&
        etch_topmost_hovered_id() == 0u && !etch_clicked_without_drag(etch_id("none"), 4.0f);
    {
        /* BoxDesc::stick_to_bottom C99 ABI parity + backward-compatible partial struct_size prefix */
        EtchFrameDesc sf = etch_frame_desc_default();
        sf.viewport_w = 480; sf.viewport_h = 160;
        const uint32_t s_id = etch_id("c_stick_box");
        const uint32_t legacy_id = etch_id("c_stick_legacy");
        for (int pass = 0; pass < 2; ++pass) {
            etch_begin_frame(ctx, &sf);
            EtchBoxDesc sb = etch_box_desc_default();
            sb.id = s_id;
            sb.axis = ETCH_AXIS_COL;
            sb.width = etch_sizing_fixed(200.0f);
            sb.height = etch_sizing_fixed(80.0f);
            sb.scroll_y = true;
            sb.stick_to_bottom = true;
            etch_begin_box(&sb);
            for (int r = 0; r < 5; ++r) {
                EtchBoxDesc row = etch_box_desc_default();
                row.width = etch_sizing_grow(0.0f, 0.0f);
                row.height = etch_sizing_fixed(40.0f);
                etch_box(&row);
            }
            etch_end_box();

            EtchBoxDesc old_box = etch_box_desc_default();
            old_box.struct_size = (uint32_t)offsetof(EtchBoxDesc, stick_to_bottom);
            old_box.id = legacy_id;
            old_box.axis = ETCH_AXIS_COL;
            old_box.width = etch_sizing_fixed(200.0f);
            old_box.height = etch_sizing_fixed(80.0f);
            old_box.scroll_y = true;
            old_box.stick_to_bottom = true; /* Beyond prefix -> must default to false */
            etch_begin_box(&old_box);
            for (int r = 0; r < 5; ++r) {
                EtchBoxDesc row = etch_box_desc_default();
                row.width = etch_sizing_grow(0.0f, 0.0f);
                row.height = etch_sizing_fixed(40.0f);
                etch_box(&row);
            }
            etch_end_box();
            etch_end_frame(ctx);
        }
        const float off_y = etch_scroll_offset(s_id).y;
        const float legacy_y = etch_scroll_offset(legacy_id).y;
        const bool stuck_ok = etch_scroll_stuck_to_bottom(s_id) && off_y > 119.0f && off_y < 121.0f && legacy_y < 0.5f;
        etch_set_scroll_stuck_to_bottom(s_id, false);
        const bool unstick_ok = !etch_scroll_stuck_to_bottom(s_id);
        etch_set_scroll_offset(s_id, (EtchVec2){0.0f, 10.0f}, true);
        etch_set_scroll_stuck_to_bottom(s_id, true);
        const bool restick_ok = etch_scroll_stuck_to_bottom(s_id) && etch_scroll_offset(s_id).y > 119.0f;
        if (!stuck_ok || !unstick_ok || !restick_ok) {
            fprintf(stderr, "c99_abi_smoke: stick_to_bottom failed (stuck=%d unstick=%d restick=%d off=%.1f legacy=%.1f)\n",
                (int)stuck_ok, (int)unstick_ok, (int)restick_ok, off_y, legacy_y);
            etch_destroy_context(ctx);
            return 1;
        }
    }
    {
        EtchFrameDesc p2f = etch_frame_desc_default();
        p2f.viewport_w = 160; p2f.viewport_h = 80;
        const uint32_t sub = etch_id("c_p2_sub");
        for (int retain_layout = 0; retain_layout < 2; ++retain_layout) {
            int builds = 0;
            for (int pass = 0; pass < 2; ++pass) {
                etch_begin_frame(ctx, &p2f);
                if (retain_layout ? etch_begin_cached_layout(sub, 0xCAFEu) : etch_begin_cached_subtree(sub, 0xCAFEu)) {
                    ++builds;
                    EtchBoxDesc cb = etch_box_desc_default();
                    cb.width = etch_sizing_fixed(64.0f); cb.height = etch_sizing_fixed(32.0f);
                    cb.background = (EtchColor){40, 80, 120, 255};
                    etch_box(&cb);
                    etch_end_cached_subtree();
                }
                etch_end_frame(ctx);
            }
            etch_invalidate_cached_subtree(sub, ctx);
            if (builds != 1 || etch_frame_stats(ctx).cached_subtree_hits != 1u) {
                fprintf(stderr, "c99_abi_smoke: cache failed (retain_layout=%d builds=%d hits=%u)\n",
                    retain_layout, builds, etch_frame_stats(ctx).cached_subtree_hits);
                etch_destroy_context(ctx);
                return 1;
            }
        }
    }
    const EtchContextDesc def_ctx = etch_context_desc_default();
    /* Verify partial-sized EtchContextDesc with dirty trailing bytes safely defaults tail fields. */
    bool ok_partial_ctx_compat = false;
    {
        EtchContextDesc legacy_ctx = etch_context_desc_default();
        legacy_ctx.headless = true;
        legacy_ctx.struct_size = (uint32_t)offsetof(EtchContextDesc, prefer_high_performance_gpu);
        memset(((unsigned char*)&legacy_ctx) + offsetof(EtchContextDesc, prefer_high_performance_gpu),
               0xFF, sizeof(legacy_ctx) - offsetof(EtchContextDesc, prefer_high_performance_gpu));
        EtchContext* lctx = etch_create_context(&legacy_ctx);
        if (lctx) {
            ok_partial_ctx_compat = !etch_lcd_subpixel_text(lctx);
            etch_destroy_context(lctx);
            etch_set_current_context(ctx);
        }
    }
    const bool ok_ctx_defaults = ok_partial_ctx_compat && def_ctx.max_prims_per_frame == 2048u &&
        def_ctx.frame_arena_bytes == (512u * 1024u) &&
        !def_ctx.prefer_high_performance_gpu &&
        !def_ctx.lcd_subpixel_text &&
        !etch_lcd_subpixel_text(ctx);
    etch_set_lcd_subpixel_text(ctx, true);
    const bool ok_lcd_on = etch_lcd_subpixel_text(ctx);
    etch_set_lcd_subpixel_text(ctx, false);
    const bool ok_lcd_toggle = ok_ctx_defaults && ok_lcd_on && !etch_lcd_subpixel_text(ctx);
    const bool ok_material_defaults=ok_text_layer_c99 && ok_layout_dialog_c99 && ok_lcd_toggle && surface.max_fps==60 && surface.spirv.entrypoint!=NULL &&
        surface.num_samplers==0u && !surface.sampler_mirror_repeat &&
        eval.width==1 && eval.enabled && eval.textures[0]==NULL && cell.width==1 && sheet.snap_count==3 &&
        fx_layer.blur_px==0.0f && fx_layer.blend_mode==ETCH_BLEND_NORMAL &&
        !fx_span.has_wipe && fx_span.wipe_x==0.0f && fx_span.wipe_feather_px==0.0f &&
        !fx_text_draw.has_wipe && fx_text_draw.wipe_x==0.0f && fx_text_draw.wipe_feather_px==0.0f &&
        !fx_img.continuous_corners && !fx_img_draw.continuous_corners &&
        etch_window_chrome_desc_default().backdrop==ETCH_BACKDROP_OPAQUE;
    const bool ok_abi = test_versioned_c_abi(ctx);
    if (!ok_abi) fprintf(stderr, "c99_abi_smoke: test_versioned_c_abi failed\n");
    const bool ok_expressive_fx = ok_abi && test_expressive_fx_c_abi(ctx);
    if (!ok_expressive_fx) fprintf(stderr, "c99_abi_smoke: test_expressive_fx_c_abi failed\n");
    const bool ok_hybrid_text = ok_expressive_fx && test_hybrid_text_c_abi(ctx);
    if (!ok_hybrid_text) fprintf(stderr, "c99_abi_smoke: test_hybrid_text_c_abi failed\n");
    const bool ok_desktop_tooling = ok_hybrid_text && test_desktop_tooling_c_abi(ctx);
    if (!ok_desktop_tooling) fprintf(stderr, "c99_abi_smoke: test_desktop_tooling_c_abi failed\n");
    const bool ok_release = ok_desktop_tooling && test_release_api(ctx);
    if (!ok_release) fprintf(stderr, "c99_abi_smoke: Etch %s public API failed\n", ETCH_VERSION_STRING);
    const bool ok_layout = ok_release && ok_material_defaults && ok_closure && ok_numerals && test_layout_widgets_and_a11y(ctx);
    const bool ok_editor = test_text_buffer_and_code_editor(ctx) && test_large_text_buffer(ctx) &&
        test_large_text_line_queries();
    const bool ok_containers = test_containers_and_canvas(ctx);
    const bool ok_audit = test_kernel_audit_c_abi(ctx);
    bool ok_ade_c99 = false;
    {
        EtchTerminalCell tcells[8];
        for (uint32_t i = 0u; i < 8u; ++i) {
            tcells[i] = etch_terminal_cell_default();
            tcells[i].codepoint = 'a' + i;
        }
        tcells[0].italic = true;
        tcells[0].dim = true;
        tcells[0].strikethrough = true;
        tcells[0].underline_style = ETCH_TERMINAL_UNDERLINE_CURLY;
        tcells[0].hyperlink_id = 42u;
        EtchTerminalGridDesc tgd = etch_terminal_grid_desc_default();
        tgd.id = etch_id("c_ade_term");
        tgd.cells = tcells;
        tgd.cell_count = 8u;
        tgd.columns = 4u;
        tgd.rows = 2u;
        tgd.cursor_shape = ETCH_TERMINAL_CURSOR_BLOCK;
        tgd.auto_fit_container = true;
        tgd.focusable = true;

        EtchTextBuffer* tb = etch_create_text_buffer(ETCH_STR_LIT("alpha\nbeta\ngamma\ndelta"), 64u);
        const uint32_t ced = etch_id("c_ade_ed");
        EtchCodeViewZone vz = etch_code_view_zone_default();
        vz.zone_id = 501u;
        vz.after_line = 0u;
        vz.height_px = 40.0f;
        EtchCodeInlayHint ih = etch_code_inlay_hint_default();
        ih.line_index = 0u;
        ih.text = ETCH_STR_LIT(": str");
        EtchCodeInlineHighlight cih = etch_code_inline_highlight_default();
        cih.line_index = 0u;
        cih.start_col_byte = 0u;
        cih.end_col_byte = 5u;
        cih.background = etch_rgba8(239u, 68u, 68u, 80u);
        EtchCodeOverviewMarker cmk = etch_code_overview_marker_default();
        cmk.line_index = 1u;
        cmk.color = etch_rgb_hex(0x22C55Eu, 255u);
        cmk.lane = 1u;
        const bool ok_vz_set = etch_code_editor_set_view_zones(ced, &vz, 1u) &&
            etch_code_editor_set_inlay_hints(ced, &ih, 1u) &&
            etch_code_editor_set_inline_highlights(ced, &cih, 1u) &&
            etch_code_editor_set_overview_markers(ced, &cmk, 1u);

        EtchTerminalSearchMatch tsm = {0u, 0u, 2u, true};
        tgd.search_matches = &tsm;
        tgd.search_match_count = 1u;
        tgd.interactive_selection = true;

        char ag_buf[64] = "one\ntwo\nthree";
        EtchTextInputHighlight ath = etch_text_input_highlight_default();
        ath.byte_offset = 0u;
        ath.byte_length = 3u;
        ath.background = etch_rgba8(56u, 189u, 248u, 40u);
        ath.atomic = true;
        EtchTextInputDesc tid = etch_text_input_desc_default();
        tid.id = etch_id("c_ade_input");
        tid.buffer = ag_buf;
        tid.capacity = sizeof(ag_buf);
        tid.multiline = true;
        tid.auto_grow = true;
        tid.min_height_px = 36.0f;
        tid.max_height_px = 140.0f;
        tid.highlights = &ath;
        tid.highlight_count = 1u;

        etch_set_ui_zoom(ctx, 1.25f);
        const bool ok_zoom = (etch_ui_zoom(ctx) > 1.24f && etch_ui_zoom(ctx) < 1.26f);
        etch_set_ui_zoom(ctx, 1.0f);

        EtchFrameDesc fd = etch_frame_desc_default();
        fd.viewport_w = 500;
        fd.viewport_h = 300;
        etch_begin_frame(ctx, &fd);
        etch_push_command_scope(etch_id("c_scope_outer"));
        const EtchTerminalGridResult tr = etch_terminal_grid(&tgd);
        EtchCodeEditorDesc ced_d = etch_code_editor_desc_default();
        ced_d.id = ced;
        ced_d.buffer = tb;
        ced_d.width = etch_sizing_fixed(300.0f);
        ced_d.height = etch_sizing_fixed(120.0f);
        ced_d.show_overview_ruler = true;
        ced_d.show_sticky_header = true;
        ced_d.sticky_header_text = ETCH_STR_LIT("alpha");
        (void)etch_code_editor(&ced_d);
        const EtchTextInputResult tir = etch_text_input(&tid);
        etch_pop_command_scope();
        etch_end_frame(ctx);

        EtchRect zrect = {0}, zclip = {0};
        const bool ok_vz_bounds = etch_code_editor_get_view_zone_bounds(ced, 501u, &zrect, &zclip) && zrect.h == 40.0f;
        etch_code_editor_set_scroll_offset(ced, (EtchVec2){0.0f, 12.0f}, true);
        const EtchVec2 sc = etch_code_editor_scroll_offset(ced);
        etch_code_editor_clear_view_zones(ced);
        etch_code_editor_clear_inlay_hints(ced);
        etch_code_editor_clear_inline_highlights(ced);
        etch_code_editor_clear_overview_markers(ced);
        etch_destroy_text_buffer(tb);

        etch_request_focus(tid.id);
        const bool ok_focus_rp = etch_push_focus_restore_point(ctx);
        etch_request_focus(tgd.id);
        const uint32_t restored = etch_pop_focus_restore_point(ctx);

        uint32_t fpos[4] = {0};
        const EtchFuzzyMatchResult fmr = etch_fuzzy_match(ETCH_STR_LIT("op"), ETCH_STR_LIT("open_panel"), fpos, 4u);
        uint32_t fpos_wb[4] = {0};
        const EtchFuzzyMatchResult fmr_wb = etch_fuzzy_match(ETCH_STR_LIT("os"), ETCH_STR_LIT("open_settings"), fpos_wb, 4u);
        uint32_t fpos_cl[1] = {0};
        const EtchFuzzyMatchResult fmr_cl = etch_fuzzy_match(ETCH_STR_LIT("abc"), ETCH_STR_LIT("a1b2c3"), fpos_cl, 1u);
        const EtchFuzzyMatchResult fmr_cjk = etch_fuzzy_match(ETCH_STR_LIT("\xE5\x8C\x97"), ETCH_STR_LIT("\xE5\xA4\xA7\xE5\x8C\x85\xE4\xB8\x97"), NULL, 0u);
        etch_register_overlay(etch_id("c_r3_ov"), 240, true);
        if (!(fmr_cl.matched && fmr_cl.match_count == 1u && !fmr_cjk.matched)) ok_ade_c99 = false;

        const uint32_t dkid = etch_id("c_ade_dock");
        const uint32_t dl = etch_dock_reset_root(dkid);
        EtchDockPaneDesc dp = etch_dock_pane_desc_default();
        dp.id = etch_id("c_ade_pane");
        dp.title = ETCH_STR_LIT("Pin");
        dp.pinned = true;
        dp.dirty = true;
        dp.badge_color = etch_rgb_hex(0x10B981u, 255u);
        const bool ok_dock_add = etch_dock_add_pane(dkid, dl, &dp) && etch_dock_is_pane_pinned(dkid, dp.id);
        etch_dock_set_pane_pinned(dkid, dp.id, false);
        etch_dock_set_pane_dirty(dkid, dp.id, false);
        etch_dock_set_pane_badge(dkid, dp.id, etch_rgb_hex(0x3B82F6u, 255u));

        ok_ade_c99 = ok_vz_set && ok_vz_bounds && ok_zoom && tr.visible_columns > 0u &&
            tir.byte_length == 13u && !tir.pasted_image && sc.y >= 0.0f &&
            ok_focus_rp && restored == tid.id &&
            fmr.matched && fmr.match_count == 2u && fpos[0] == 0u && fpos[1] == 1u &&
            fmr_wb.matched && fmr_wb.match_count == 2u && fpos_wb[0] == 0u && fpos_wb[1] == 5u &&
            ok_dock_add && !etch_dock_is_pane_pinned(dkid, dp.id) && !etch_dock_pane_right_clicked(dkid, dp.id);

        /* Round 3 C99 ABI coverage: tokenize_language, terminal VT encoders/graphemes/palette, frame keys, desktop OS APIs */
        EtchSyntaxToken r3_toks[16];
        const uint32_t r3_tn = etch_tokenize_language(ETCH_STR_LIT("ts"), 0u, ETCH_STR_LIT("const x = 42; // hi"), r3_toks, 16u);
        char r3_vt[24];
        const uint32_t r3_klen = etch_terminal_encode_key((uint32_t)'c', ETCH_MOD_CTRL, false, r3_vt, (uint32_t)sizeof(r3_vt));
        const uint32_t r3_mlen = etch_terminal_encode_mouse_sgr(1u, 0, 0, 0u, true, false, r3_vt, (uint32_t)sizeof(r3_vt));
        EtchDesktopNotificationDesc r3_nd = etch_desktop_notification_desc_default();
        r3_nd.title = ETCH_STR_LIT("C99");
        r3_nd.body = ETCH_STR_LIT("OK");
        r3_nd.silent = true;
        const uint32_t r3_n0 = etch_desktop_notification_count(ctx);
        const bool r3_notified = etch_notify_desktop(ctx, &r3_nd) && etch_desktop_notification_count(ctx) == r3_n0 + 1u;
        EtchTray* r3_tray = etch_tray_create(ctx, ETCH_STR_LIT("C99 Tray"));
        const bool r3_tray_ok = (r3_tray != NULL) && etch_tray_set_tooltip(r3_tray, ETCH_STR_LIT("Updated")) &&
            etch_tray_poll_clicked_item(r3_tray) == 0u;
        etch_tray_destroy(r3_tray);
        EtchFrameDesc r3_fd = etch_frame_desc_default();
        r3_fd.viewport_w = 160u; r3_fd.viewport_h = 80u; r3_fd.key_pressed_code = (uint32_t)'a';
        etch_begin_frame(ctx, &r3_fd);
        EtchFrameKeyEvent r3_fke;
        memset(&r3_fke, 0, sizeof(r3_fke));
        const bool r3_fk_ok = etch_frame_key_count() == 1u && etch_frame_key_at(0u, &r3_fke) &&
            r3_fke.keycode == (uint32_t)'a' && !r3_fke.consumed && etch_consume_frame_key_at(0u);
        etch_end_frame(ctx);
        ok_ade_c99 = ok_ade_c99 && r3_tn >= 3u && r3_klen == 1u && r3_mlen > 0u &&
            !etch_open_url(ETCH_STR_LIT("javascript:void(0)")) && r3_notified && r3_tray_ok && r3_fk_ok;

        /* Round 4 C99 ABI coverage: stateful tokenizer, regex search/replace, minimap desc, tray icon/submenu, native menu bar */
        uint8_t r4_st = 0u;
        EtchSyntaxToken r4_toks[16];
        const uint32_t r4_t0 = etch_tokenize_language_stateful(ETCH_STR_LIT("ts"), ETCH_STR_LIT("/* start"), 0u, &r4_st, r4_toks, 16u);
        const bool r4_st1 = (r4_t0 == 1u && r4_st == 1u);
        const uint32_t r4_t1 = etch_tokenize_language_stateful(ETCH_STR_LIT("ts"), ETCH_STR_LIT("end */ const z = 1;"), r4_st, &r4_st, r4_toks, 16u);
        const bool r4_st2 = (r4_t1 >= 2u && r4_st == 0u);
        EtchTextBuffer* r4_tb = etch_create_text_buffer(ETCH_STR_LIT("k1=10 k2=20"), 256u);
        EtchTextSearchOptions r4_opt = etch_text_search_options_default();
        r4_opt.regex = true;
        EtchTextSearchMatch r4_m[4];
        const uint32_t r4_fc = etch_text_buffer_find_all_ex(r4_tb, ETCH_STR_LIT("k\\d+"), &r4_opt, r4_m, 4u);
        const uint32_t r4_rc = etch_text_buffer_replace_all(r4_tb, ETCH_STR_LIT("k\\d+"), ETCH_STR_LIT("v"), &r4_opt);
        etch_destroy_text_buffer(r4_tb);
        uint8_t r4_px[16] = {255};
        EtchTray* r4_tray = etch_tray_create(ctx, ETCH_STR_LIT("R4"));
        EtchTrayItemDesc r4_sub[1] = {{ 2u, ETCH_STR_LIT("Child"), false, false, false, false, NULL, 0u }};
        EtchTrayItemDesc r4_top[1] = {{ 1u, ETCH_STR_LIT("Parent"), false, false, false, false, r4_sub, 1u }};
        const bool r4_tray_ok = r4_tray != NULL && etch_tray_set_icon_rgba(r4_tray, r4_px, 2u, 2u) && etch_tray_set_menu(r4_tray, r4_top, 1u);
        etch_tray_destroy(r4_tray);
        EtchMenuBarItemDesc r4_mch[1] = {{ 50u, ETCH_STR_LIT("About"), ETCH_STR_LIT("F1"), false, false, false, NULL, 0u }};
        EtchMenuBarItemDesc r4_mroot[1] = {{ 49u, ETCH_STR_LIT("Help"), ETCH_STR_LIT(""), false, false, false, r4_mch, 1u }};
#if defined(_WIN32) || defined(__APPLE__)
        const bool r4_menu_ok = etch_set_native_menu_bar(ctx, NULL, r4_mroot, 1u) && etch_poll_native_menu_item(ctx) == 0u &&
            etch_set_native_menu_bar(ctx, NULL, NULL, 0u);
#else
        const bool r4_menu_ok = !etch_set_native_menu_bar(ctx, NULL, r4_mroot, 1u) && etch_poll_native_menu_item(ctx) == 0u;
#endif
        ok_ade_c99 = ok_ade_c99 && r4_st1 && r4_st2 && r4_fc == 2u && r4_rc == 2u && r4_tray_ok && r4_menu_ok;
    }
    bool ok_svg_webp = false;
    {
        static const char kCSvg[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\"><rect width=\"24\" height=\"24\" fill=\"#E59A38\"/></svg>";
        EtchSvgRasterDesc sdesc = etch_svg_raster_desc_default();
        EtchLoadedTexture null_svg = etch_load_svg_memory(NULL, kCSvg, sizeof(kCSvg) - 1u, &sdesc);
        EtchLoadedTexture null_file = etch_load_svg_file(NULL, "missing.svg", &sdesc);
        const bool font_null_f = !etch_register_svg_font_file("", false, false, NULL);
        const bool font_null_m = !etch_register_svg_font_memory("", false, false, NULL, 0u);
        ok_svg_webp = (sdesc.struct_size == sizeof(EtchSvgRasterDesc) &&
                       sdesc.scale == 2.0f && sdesc.srgb && sdesc.generate_mipmaps &&
                       null_svg.texture == NULL && null_file.texture == NULL &&
                       font_null_f && font_null_m &&
                       !etch_register_svg_font_memory("preview", false, false, kCSvg, sizeof(kCSvg)));
    }
    bool ok_craft_c99 = false;
    {
        const EtchCorners c_in = etch_corners_concentric((EtchCorners){10.0f, 6.0f, 3.0f, 0.0f}, 4.0f);
        const bool c_ok = (c_in.tl == 6.0f && c_in.tr == 2.0f && c_in.br == 0.0f && c_in.bl == 0.0f);
        const EtchTitleBarDesc tb_def = etch_title_bar_desc_default();
        const EtchWindowCaptionButtonsDesc cap_def = etch_window_caption_buttons_desc_default();
        const bool defs_ok =
            tb_def.struct_size == sizeof(EtchTitleBarDesc) && tb_def.height_px == 36.0f &&
            tb_def.show_bottom_border && tb_def.double_click_maximize &&
            cap_def.struct_size == sizeof(EtchWindowCaptionButtonsDesc) &&
            cap_def.button_width_px == 46.0f && cap_def.height_px == 36.0f &&
            cap_def.show_minimize && cap_def.show_maximize && cap_def.show_close && cap_def.post_close_event &&
            etch_text_desc_default().font_size_px == 14.0f &&
            etch_text_input_desc_default().font_size_px == 13.0f &&
            etch_code_editor_desc_default().font_size_px == 13.0f &&
            etch_button_desc_default().font_size_px == 13.0f;

        EtchWindowChromeDesc chr = etch_window_chrome_desc_default();
        chr.enabled = true;
        etch_set_window_chrome(&chr, NULL);
        EtchFrameDesc cf = etch_frame_desc_default();
        cf.viewport_w = 640;
        cf.viewport_h = 200;
        const uint32_t c_tb_id = etch_id("c99_craft_tb");
        const uint32_t c_cap_id = etch_id("c99_craft_cap");
        EtchWindowCaptionButtonsResult cap_r = {false, false, false, false};
        etch_begin_frame(ctx, &cf);
        EtchBoxDesc root = etch_box_desc_default();
        root.axis = ETCH_AXIS_COL;
        root.width = etch_sizing_fixed(640.0f);
        root.height = etch_sizing_fixed(200.0f);
        root.window_drag_passthrough = true;
        etch_begin_box(&root);
        EtchTitleBarDesc tb = tb_def;
        tb.id = c_tb_id;
        if (etch_begin_title_bar(&tb)) {
            EtchBoxDesc sp = etch_box_desc_default();
            sp.width = etch_sizing_grow(0.0f, 0.0f);
            etch_box(&sp);
            EtchWindowCaptionButtonsDesc cap_d = cap_def;
            cap_d.id = c_cap_id;
            cap_d.post_close_event = false;
            cap_r = etch_window_caption_buttons(&cap_d);
            etch_end_title_bar();
        }
        etch_end_box();
        etch_end_frame(ctx);
        const EtchRect max_r = etch_element_bounds(etch_id_index(c_cap_id, 0xC4B002u));
        const EtchRect cls_r = etch_element_bounds(etch_id_index(c_cap_id, 0xC4B003u));
        const bool hit_ok =
            max_r.w == 46.0f && cls_r.w == 46.0f &&
            etch_evaluate_window_hit(ctx, etch_vec2(100.0f, 18.0f), NULL) == ETCH_WIN_HIT_CAPTION &&
            etch_evaluate_window_hit(ctx, etch_vec2(max_r.x + 23.0f, max_r.y + 18.0f), NULL) == ETCH_WIN_HIT_MAXIMIZE &&
            !cap_r.close_clicked;
        chr.enabled = false;
        etch_set_window_chrome(&chr, NULL);
        ok_craft_c99 = c_ok && defs_ok && hit_ok;
    }

    bool ok_consumer_c99 = false;
    {
        const EtchInsets ia = etch_insets_all(6.0f);
        const EtchInsets it = etch_insets_trbl(4.0f, 8.0f, 0.0f, 0.0f, ETCH_INSET_TOP | ETCH_INSET_RIGHT);
        const bool ins_ok = (ia.mask == ETCH_INSET_ALL && ia.left == 6.0f && ia.bottom == 6.0f &&
                             it.mask == (ETCH_INSET_TOP | ETCH_INSET_RIGHT) && it.top == 4.0f && it.right == 8.0f);
        const uint16_t ic_search = etch_builtin_icon(ctx, ETCH_STR_LIT("search"));
        const uint16_t ic_alias = etch_builtin_icon(ctx, ETCH_STR_LIT("magnifying-glass"));
        const uint16_t ic_bad = etch_builtin_icon(ctx, ETCH_STR_LIT("does-not-exist"));
        const bool icon_ok = (ic_search != ETCH_INVALID_ICON && ic_search == ic_alias &&
                              etch_is_icon_loaded(ctx, ic_search) && ic_bad == ETCH_INVALID_ICON);

        const uint32_t c_card = etch_id("c99_abs_card");
        const uint32_t c_ov = etch_id("c99_abs_ov");
        const uint32_t c_bl_big = etch_id("c99_bl_big");
        const uint32_t c_bl_sm = etch_id("c99_bl_sm");
        EtchFrameDesc cf = etch_frame_desc_default();
        cf.viewport_w = 400u;
        cf.viewport_h = 240u;
        etch_begin_frame(ctx, &cf);
        EtchBoxDesc card = etch_box_desc_default();
        card.id = c_card;
        card.axis = ETCH_AXIS_ROW;
        card.width = etch_sizing_fixed(220.0f);
        card.height = etch_sizing_fixed(90.0f);
        card.align_y = ETCH_ALIGN_Y_BASELINE;
        etch_begin_box(&card);

        EtchBoxDesc big = etch_box_desc_default();
        big.id = c_bl_big;
        etch_begin_box(&big);
        EtchTextDesc tb = etch_text_desc_default();
        tb.font_size_px = 28.0f;
        tb.wrap = false;
        etch_text(ETCH_STR_LIT("$48"), &tb);
        etch_end_box();

        EtchBoxDesc sm = etch_box_desc_default();
        sm.id = c_bl_sm;
        sm.align_self = ETCH_ALIGN_SELF_BASELINE;
        etch_begin_box(&sm);
        EtchTextDesc ts = etch_text_desc_default();
        ts.font_size_px = 12.0f;
        ts.wrap = false;
        etch_text(ETCH_STR_LIT("/mo"), &ts);
        etch_end_box();

        EtchBoxDesc ov = etch_box_desc_default();
        ov.id = c_ov;
        ov.position_mode = ETCH_POSITION_ABSOLUTE;
        ov.insets = etch_insets_all(0.0f);
        etch_box(&ov);

        etch_end_box();
        etch_end_frame(ctx);

        const EtchRect rc = etch_element_bounds(c_card);
        const EtchRect rov = etch_element_bounds(c_ov);
        const EtchRect rb = etch_element_bounds(c_bl_big);
        const EtchRect rs = etch_element_bounds(c_bl_sm);
        const bool lay_ok = (rov.x == rc.x && rov.y == rc.y && rov.w == rc.w && rov.h == rc.h &&
                             rs.y > rb.y + 6.0f);
        ok_consumer_c99 = ins_ok && icon_ok && lay_ok;
    }

    bool ok_gesture_motion_c99 = false;
    {
        const EtchBoxDesc def_box = etch_box_desc_default();
        const bool def_ok = (!def_box.animate_children);
        const float dt = 1.0f / 60.0f;

        /* Active drag velocity + >90ms pause zeroing */
        for (int f = 0; f < 4; ++f) {
            EtchFrameDesc fd = etch_frame_desc_default();
            fd.viewport_w = 400u;
            fd.viewport_h = 300u;
            fd.dt_seconds = dt;
            fd.pointer_pos = etch_vec2(50.0f + 20.0f * (float)f, 100.0f);
            fd.pointer_down = true;
            etch_begin_frame(ctx, &fd);
            etch_end_frame(ctx);
        }
        const EtchVec2 v_drag = etch_pointer_velocity();
        const bool vel_drag_ok = (v_drag.x > 1100.0f && v_drag.x < 1300.0f && v_drag.y > -5.0f && v_drag.y < 5.0f);

        for (int f = 0; f < 7; ++f) {
            EtchFrameDesc fd = etch_frame_desc_default();
            fd.viewport_w = 400u;
            fd.viewport_h = 300u;
            fd.dt_seconds = dt;
            fd.pointer_pos = etch_vec2(110.0f, 100.0f);
            fd.pointer_down = false;
            etch_begin_frame(ctx, &fd);
            etch_end_frame(ctx);
        }
        const EtchVec2 v_zero = etch_pointer_velocity();
        const bool vel_zero_ok = (v_zero.x == 0.0f && v_zero.y == 0.0f);

        /* Spring handoff & impulse + layout_handoff_offset + animate_children */
        const uint32_t c_sp = etch_id("c99_w2_sp");
        const uint32_t c_sp2 = etch_id("c99_w2_sp2");
        const uint32_t c_list = etch_id("c99_w2_list");
        const uint32_t c_ra = etch_id("c99_w2_ra");
        const uint32_t c_rb = etch_id("c99_w2_rb");
        const EtchSpringSpec bouncy = { 0.28f, 0.62f };

        EtchFrameDesc f1 = etch_frame_desc_default();
        f1.viewport_w = 400u; f1.viewport_h = 300u; f1.dt_seconds = dt;
        etch_begin_frame(ctx, &f1);
        etch_spring_handoff(c_sp, 10.0f, 1500.0f);
        etch_spring_impulse(c_sp, 100.0f);
        etch_spring_vec2_handoff(c_sp2, etch_vec2(0.0f, 0.0f), etch_vec2(600.0f, -600.0f));
        etch_spring_vec2_impulse(c_sp2, etch_vec2(100.0f, 0.0f));
        const float sp1 = etch_spring(c_sp, 50.0f, bouncy);
        const EtchVec2 sp2_1 = etch_spring_vec2(c_sp2, etch_vec2(20.0f, -20.0f), bouncy);

        EtchBoxDesc lb = etch_box_desc_default();
        lb.id = c_list;
        lb.axis = ETCH_AXIS_COL;
        lb.width = etch_sizing_fixed(200.0f);
        lb.gap = 8.0f;
        lb.animate_children = true;
        etch_begin_box(&lb);
        EtchBoxDesc ba = etch_box_desc_default();
        ba.id = c_ra; ba.width = etch_sizing_grow(0.0f, 0.0f); ba.height = etch_sizing_fixed(32.0f);
        ba.background = etch_rgb_hex(0xEF4444u, 255u);
        etch_box(&ba);
        EtchBoxDesc bb = etch_box_desc_default();
        bb.id = c_rb; bb.width = etch_sizing_grow(0.0f, 0.0f); bb.height = etch_sizing_fixed(32.0f);
        bb.background = etch_rgb_hex(0x10B981u, 255u);
        etch_box(&bb);
        etch_end_box();
        etch_end_frame(ctx);

        /* Swap order + handoff offset on frame 2 */
        etch_begin_frame(ctx, &f1);
        etch_layout_handoff_offset(c_rb, etch_vec2(0.0f, 40.0f), etch_vec2(0.0f, 300.0f));
        etch_begin_box(&lb);
        etch_box(&bb);
        etch_box(&ba);
        etch_end_box();
        etch_end_frame(ctx);

        const bool sp_ok = (sp1 > 28.0f && sp1 < 50.0f && sp2_1.x > 8.0f && sp2_1.y < -8.0f &&
                            etch_frame_stats(ctx).active_animations > 0u);
        ok_gesture_motion_c99 = def_ok && vel_drag_ok && vel_zero_ok && sp_ok;
    }

    /* Elastic kernel C99 ABI contract: Fixed/Sticky, absolute_scrolls_with_parent, EvenOdd/stroke/dash,
       unregister_icon, begin_selection_group / end_selection_group. */
    bool ok_elastic_kernel_c99 = false;
    {
        const EtchFilledPathDesc fpd_def = etch_filled_path_desc_default();
        const EtchBoxDesc box_def = etch_box_desc_default();
        const bool abi_def_ok = (fpd_def.fill_rule == ETCH_FILL_NONZERO &&
                                 fpd_def.stroke_cap == ETCH_STROKE_CAP_ROUND &&
                                 fpd_def.stroke_join == ETCH_STROKE_JOIN_ROUND &&
                                 fpd_def.dash_on_px == 0.0f && fpd_def.dash_off_px == 0.0f &&
                                 !box_def.absolute_scrolls_with_parent &&
                                 ETCH_MAX_FONT_SLOTS == 256u &&
                                 ETCH_MAX_VECTOR_ICONS == 4096u &&
                                 ETCH_MAX_TABLE_COLUMNS == 512u);

        const EtchVec4 vb10 = { 0.0f, 0.0f, 10.0f, 10.0f };
        const uint16_t ic = etch_register_svg_icon(ctx, ETCH_STR_LIT("M0 0 H10 V10 H0 Z"), vb10, ETCH_INVALID_ICON);
        const bool ic_loaded = (ic != ETCH_INVALID_ICON && etch_is_icon_loaded(ctx, ic));
        etch_unregister_icon(ctx, ic);
        const bool ic_unloaded = !etch_is_icon_loaded(ctx, ic);

        const uint32_t c_fix = etch_id("c99_ek_fix");
        const uint32_t c_stk = etch_id("c99_ek_stk");
        const uint32_t c_grp = etch_id("c99_ek_grp");
        EtchFrameDesc fv = etch_frame_desc_default();
        fv.viewport_w = 400u; fv.viewport_h = 300u;
        etch_begin_frame(ctx, &fv);

        EtchBoxDesc fb = etch_box_desc_default();
        fb.id = c_fix;
        fb.width = etch_sizing_fixed(60.0f);
        fb.height = etch_sizing_fixed(30.0f);
        fb.position_mode = ETCH_POSITION_FIXED;
        fb.insets = etch_insets_trbl(0.0f, 10.0f, 12.0f, 0.0f, ETCH_INSET_RIGHT | ETCH_INSET_BOTTOM);
        etch_box(&fb);

        EtchBoxDesc scb = etch_box_desc_default();
        scb.id = etch_id("c99_ek_sc");
        scb.axis = ETCH_AXIS_COL;
        scb.width = etch_sizing_fixed(200.0f);
        scb.height = etch_sizing_fixed(100.0f);
        scb.scroll_y = true;
        etch_begin_box(&scb);

        EtchBoxDesc stb = etch_box_desc_default();
        stb.id = c_stk;
        stb.width = etch_sizing_grow(0.0f, 0.0f);
        stb.height = etch_sizing_fixed(24.0f);
        stb.position_mode = ETCH_POSITION_STICKY;
        stb.insets = etch_insets_trbl(0.0f, 0.0f, 0.0f, 0.0f, ETCH_INSET_TOP);
        etch_box(&stb);

        EtchFilledPathDesc ep = etch_filled_path_desc_default();
        ep.svg_path_d = ETCH_STR_LIT("M0 0 H40 V40 H0 Z M10 10 H30 V30 H10 Z");
        ep.fill = etch_rgb_hex(0xEF4444u, 255u);
        ep.fill_rule = ETCH_FILL_EVENODD;
        ep.stroke_color = etch_rgb_hex(0x22C55Eu, 180u);
        ep.stroke_width = 2.0f;
        ep.stroke_cap = ETCH_STROKE_CAP_SQUARE;
        ep.stroke_join = ETCH_STROKE_JOIN_BEVEL;
        ep.dash_on_px = 6.0f;
        ep.dash_off_px = 4.0f;
        etch_draw_filled_path(&ep);

        etch_begin_selection_group(c_grp);
        EtchTextDesc td1 = etch_text_desc_default();
        td1.selectable = true;
        etch_text(ETCH_STR_LIT("C99 Group A"), &td1);
        etch_text(ETCH_STR_LIT("C99 Group B"), &td1);
        etch_end_selection_group();

        etch_end_box();
        etch_end_frame(ctx);

        const EtchRect fr = etch_element_bounds(c_fix);
        const bool fix_ok = (fr.x > 329.0f && fr.x < 331.0f && fr.y > 257.0f && fr.y < 259.0f);
        ok_elastic_kernel_c99 = abi_def_ok && ic_loaded && ic_unloaded && fix_ok;
    }

    bool ok_i18n_c99 = true;
    {
        const EtchStr orig_loc = etch_active_locale(ctx);
        ok_i18n_c99 = ok_i18n_c99 && orig_loc.chars != NULL && orig_loc.length > 0u;
        etch_set_locale(ctx, ETCH_STR_LIT("ja-JP"));
        const EtchStr ja_loc = etch_active_locale(ctx);
        ok_i18n_c99 = ok_i18n_c99 && ja_loc.length == 5u && memcmp(ja_loc.chars, "ja-JP", 5u) == 0;
        etch_set_locale(ctx, etch_str_n(NULL, 0u, false));
        const EtchStr rest_loc = etch_active_locale(ctx);
        ok_i18n_c99 = ok_i18n_c99 && rest_loc.length == orig_loc.length &&
                      memcmp(rest_loc.chars, orig_loc.chars, orig_loc.length) == 0;

        etch_set_layout_direction(ctx, ETCH_LAYOUT_RTL);
        ok_i18n_c99 = ok_i18n_c99 && etch_active_layout_direction(ctx) == ETCH_LAYOUT_RTL;
        etch_reset_layout_direction(ctx);
        ok_i18n_c99 = ok_i18n_c99 && etch_active_layout_direction(ctx) == ETCH_LAYOUT_LTR;

        EtchUiStringsDesc ui_str = etch_ui_strings_desc_default();
        ok_i18n_c99 = ok_i18n_c99 && ui_str.struct_size == (uint32_t)sizeof(EtchUiStringsDesc);
        ui_str.cut = ETCH_STR_LIT("Ausschneiden");
        ui_str.copy = ETCH_STR_LIT("Kopieren");
        ui_str.paste = ETCH_STR_LIT("Einfuegen");
        ui_str.select_all = ETCH_STR_LIT("Alles auswaehlen");
        etch_set_ui_strings(ctx, &ui_str);

        const uint32_t c_ti = etch_id("c_i18n_ti_menu");
        char c_buf[64] = "Hallo";
        EtchFrameDesc fd = etch_frame_desc_default();
        fd.viewport_w = 400u;
        fd.viewport_h = 200u;
        EtchTextInputDesc tid = etch_text_input_desc_default();
        tid.id = c_ti;
        tid.buffer = c_buf;
        tid.capacity = (uint32_t)sizeof(c_buf);
        tid.width = etch_sizing_fixed(200.0f);

        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);
        const EtchRect tr = etch_element_bounds(c_ti);

        fd.pointer_pos = etch_vec2(tr.x + 20.0f, tr.y + 10.0f);
        fd.right_pointer_down = true;
        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);
        fd.right_pointer_down = false;
        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);
        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);

        EtchAutomationQuery mq;
        memset(&mq, 0, sizeof(mq));
        mq.role = ETCH_A11Y_MENU_ITEM;
        mq.label_contains = ETCH_STR_LIT("Ausschneiden");
        ok_i18n_c99 = ok_i18n_c99 && etch_automation_assert_node(ctx, &mq, NULL, NULL);

        /* Invalid struct_size (0 < sz < sizeof(uint32_t)) must be ignored WITHOUT clearing existing overrides. */
        EtchUiStringsDesc bad_ui_str = etch_ui_strings_desc_default();
        bad_ui_str.struct_size = 2u;
        etch_set_ui_strings(ctx, &bad_ui_str);
        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);
        ok_i18n_c99 = ok_i18n_c99 && etch_automation_assert_node(ctx, &mq, NULL, NULL);

        /* Explicit NULL resets overrides back to English defaults. */
        etch_set_ui_strings(ctx, NULL);
        etch_begin_frame(ctx, &fd);
        (void)etch_text_input(&tid);
        etch_end_frame(ctx);
        mq.label_contains = ETCH_STR_LIT("Cut");
        ok_i18n_c99 = ok_i18n_c99 && etch_automation_assert_node(ctx, &mq, NULL, NULL);
        etch_close_popup(0u);

        /* Tier 2A C99 ABI: cascading submenu (etch_sub_menu_desc_default / etch_begin_sub_menu / etch_end_sub_menu). */
        EtchSubMenuDesc smd = etch_sub_menu_desc_default();
        ok_i18n_c99 = ok_i18n_c99 && smd.struct_size == (uint32_t)sizeof(EtchSubMenuDesc);
        const uint32_t c_pop = etch_id("c_t2a_pop");
        const uint32_t c_sub = etch_id("c_t2a_sub");
        const uint32_t c_leaf = etch_id("c_t2a_leaf");
        smd.id = c_sub;
        smd.label = ETCH_STR_LIT("More");
        EtchPopupDesc pd = etch_popup_desc_default();
        pd.id = c_pop;
        EtchMenuItemDesc leaf_d = etch_menu_item_desc_default();
        leaf_d.id = c_leaf;
        leaf_d.label = ETCH_STR_LIT("Deep Action");
        EtchSubMenuDesc bad_smd = smd;
        bad_smd.struct_size = 2u;

        etch_open_popup(c_pop, etch_vec2(20.0f, 20.0f));
        bool leaf_hit = false;
        EtchFrameDesc mfd = etch_frame_desc_default();
        mfd.viewport_w = 500u;
        mfd.viewport_h = 300u;
        for (int step_i = 0; step_i < 5; ++step_i) {
            mfd.key_pressed_code = (step_i == 1) ? SDLK_DOWN : ((step_i == 2) ? SDLK_RIGHT : ((step_i == 4) ? SDLK_RETURN : 0u));
            etch_begin_frame(ctx, &mfd);
            if (etch_begin_popup(&pd)) {
                ok_i18n_c99 = ok_i18n_c99 && !etch_begin_sub_menu(&bad_smd);
                if (etch_begin_sub_menu(&smd)) {
                    leaf_hit = leaf_hit || etch_menu_item(&leaf_d);
                    etch_end_sub_menu();
                }
                etch_end_popup();
            }
            etch_end_frame(ctx);
        }
        ok_i18n_c99 = ok_i18n_c99 && leaf_hit && !etch_is_popup_open(c_pop) && !etch_is_popup_open(c_sub);

        /* Tier 3A C99 ABI: etch_set_clipboard_image PNG round-trip + invalid rejection. */
        const uint8_t c_px[16] = {
            255u, 0u, 0u, 255u,   0u, 255u, 0u, 255u,
            0u, 0u, 255u, 255u,  255u, 255u, 255u, 128u
        };
        ok_i18n_c99 = ok_i18n_c99 &&
            !etch_set_clipboard_image(NULL, 2u, 2u, 0u) &&
            !etch_set_clipboard_image(c_px, 0u, 2u, 0u) &&
            !etch_set_clipboard_image(c_px, 2u, 2u, 4u) &&
            etch_set_clipboard_image(c_px, 2u, 2u, 0u) &&
            etch_has_clipboard_mime(ETCH_STR_LIT("image/png"));
        etch_begin_frame(ctx, &mfd);
        const EtchClipboardImageData c_img = etch_get_clipboard_image(NULL);
        ok_i18n_c99 = ok_i18n_c99 &&
            c_img.bytes != NULL && c_img.size_bytes > 8u &&
            c_img.mime_type.length == 9u && memcmp(c_img.mime_type.chars, "image/png", 9u) == 0 &&
            c_img.bytes[0] == 0x89u && c_img.bytes[1] == 'P' && c_img.bytes[2] == 'N' && c_img.bytes[3] == 'G';
        etch_end_frame(ctx);

        /* Audit regression (Finding 15): C99 ABI rejects over-depth (>16) and null-child menu/tray trees. */
        {
            EtchMenuBarItemDesc c_ok_m[17];
            EtchMenuBarItemDesc c_bad_m[18];
            EtchTrayItemDesc c_ok_t[17];
            EtchTrayItemDesc c_bad_t[18];
            memset(c_ok_m, 0, sizeof(c_ok_m));
            memset(c_bad_m, 0, sizeof(c_bad_m));
            memset(c_ok_t, 0, sizeof(c_ok_t));
            memset(c_bad_t, 0, sizeof(c_bad_t));
            for (int d = 16; d >= 0; --d) {
                c_ok_m[d].id = 100u + (uint32_t)d;
                c_ok_m[d].label = ETCH_STR_LIT("M");
                if (d < 16) { c_ok_m[d].children = &c_ok_m[d + 1]; c_ok_m[d].child_count = 1u; }
                c_ok_t[d].id = 200u + (uint32_t)d;
                c_ok_t[d].label = ETCH_STR_LIT("T");
                if (d < 16) { c_ok_t[d].submenu_items = &c_ok_t[d + 1]; c_ok_t[d].submenu_count = 1u; }
            }
            for (int d = 17; d >= 0; --d) {
                c_bad_m[d].id = 300u + (uint32_t)d;
                c_bad_m[d].label = ETCH_STR_LIT("BM");
                if (d < 17) { c_bad_m[d].children = &c_bad_m[d + 1]; c_bad_m[d].child_count = 1u; }
                c_bad_t[d].id = 400u + (uint32_t)d;
                c_bad_t[d].label = ETCH_STR_LIT("BT");
                if (d < 17) { c_bad_t[d].submenu_items = &c_bad_t[d + 1]; c_bad_t[d].submenu_count = 1u; }
            }
            EtchMenuBarItemDesc c_null_child = { 0 };
            c_null_child.id = 500u;
            c_null_child.label = ETCH_STR_LIT("NullChild");
            c_null_child.children = NULL;
            c_null_child.child_count = 1u;
            EtchTrayItemDesc c_null_sub = { 0 };
            c_null_sub.id = 501u;
            c_null_sub.label = ETCH_STR_LIT("NullSub");
            c_null_sub.submenu_items = NULL;
            c_null_sub.submenu_count = 1u;
            EtchTray* c_tray = etch_tray_create(ctx, ETCH_STR_LIT("CDepth"));
            ok_i18n_c99 = ok_i18n_c99 &&
                c_tray != NULL &&
                etch_tray_set_menu(c_tray, &c_ok_t[0], 1u) &&
                !etch_tray_set_menu(c_tray, &c_bad_t[0], 1u) &&
                !etch_tray_set_menu(c_tray, &c_null_sub, 1u);
            etch_tray_destroy(c_tray);
            ok_i18n_c99 = ok_i18n_c99 &&
                !etch_set_native_menu_bar(ctx, NULL, &c_bad_m[0], 1u) &&
                !etch_set_native_menu_bar(ctx, NULL, &c_null_child, 1u);
#if defined(_WIN32) || (defined(__APPLE__) && defined(__MACH__))
            ok_i18n_c99 = ok_i18n_c99 &&
                etch_set_native_menu_bar(ctx, NULL, &c_ok_m[0], 1u) &&
                etch_set_native_menu_bar(ctx, NULL, NULL, 0u);
#endif
        }
    }

    etch_destroy_context(ctx);
    etch_set_current_context(NULL);

    if (!ok_layout || !ok_editor || !ok_containers || !ok_audit || !ok_ade_c99 || !ok_svg_webp || !ok_craft_c99 || !ok_consumer_c99 || !ok_gesture_motion_c99 || !ok_elastic_kernel_c99 || !ok_i18n_c99) {
        fprintf(stderr, "c99_abi_smoke: failed (layout=%d editor=%d containers=%d audit=%d ade_c99=%d svg_webp=%d craft=%d consumer=%d gesture_motion=%d elastic_kernel=%d i18n=%d)\n",
            (int)ok_layout, (int)ok_editor, (int)ok_containers, (int)ok_audit, (int)ok_ade_c99, (int)ok_svg_webp, (int)ok_craft_c99, (int)ok_consumer_c99, (int)ok_gesture_motion_c99, (int)ok_elastic_kernel_c99, (int)ok_i18n_c99);
        return 1;
    }
    printf("c99_abi_smoke: PASS\n");
    return 0;
}
