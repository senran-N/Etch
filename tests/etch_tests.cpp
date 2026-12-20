#include "etch/etch.h"
#include "etch/etch_c.h"
#include "etch_testing.h"
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include "checks_desktop.h"
#include "checks_perceptual_color.h"
#include "checks_motion.h"
#include "checks_gpu_materials.h"
#include "checks_shader_surface.h"
#include "checks_workbench_materials.h"
#include "checks_desktop_precision.h"
#include "checks_visual_quality.h"
#include "checks_workbench.h"
#include "checks_closure.h"
#include "checks_editor.h"
#include "checks_a11y.h"
#include "checks_media_emoji.h"
#include "checks_media.h"
#include "checks_theme_wrap.h"
#include "checks_os_window_a11y.h"
#include "checks_svg_c_abi.h"
#include "checks_text_ime.h"
#include "checks_ime_preedit.h"
#include "checks_gpu_primitives.h"
#include "checks_layout_core.h"
#include "checks_craft_upgrades.h"
#include "checks_expressive_fx.h"
#include "checks_hybrid_text.h"
#include "checks_consumer_ui.h"
#include "checks_elastic_restraint.h"
#include "checks_mobile_core.h"
#include "checks_mobile_interactions.h"
#include "checks_i18n.h"
#include "checks_property_invariants.h"
#include "etch_quad_vs_msl.h"
namespace etch { bool verify_hidden_window_stress() noexcept; }
#include "etch_quad_ps_msl.h"
#include "etch_subpixel_vs_msl.h"
#include "etch_subpixel_ps_msl.h"
#include "etch_slug_vs_msl.h"
#include "etch_slug_ps_msl.h"
#include "etch_image_vs_msl.h"
#include "etch_image_ps_msl.h"
#include "etch_fx_vs_msl.h"
#include "etch_fx_ps_msl.h"
#include "etch_kawase_vs_msl.h"
#include "etch_kawase_ps_msl.h"
using namespace etch;
#if defined(ETCH_CMAKE_VERSION_MAJOR)
static_assert(ETCH_VERSION_MAJOR == ETCH_CMAKE_VERSION_MAJOR && ETCH_VERSION_MINOR == ETCH_CMAKE_VERSION_MINOR && ETCH_VERSION_PATCH == ETCH_CMAKE_VERSION_PATCH);
#define ETCH_EXPECTED_VERSION_STRING ETCH_VERSION_STR(ETCH_CMAKE_VERSION_MAJOR) "." ETCH_VERSION_STR(ETCH_CMAKE_VERSION_MINOR) "." ETCH_VERSION_STR(ETCH_CMAKE_VERSION_PATCH)
#else
#define ETCH_EXPECTED_VERSION_STRING ETCH_VERSION_STRING
#endif
static bool arena_suite() noexcept {
    static_assert(sizeof(EtchPrim) == sizeof(Prim) && sizeof(EtchGlobalsUniform) == sizeof(GlobalsUniform));
    Arena a=arena_create(128);if(!a.base)return false;
    auto* p=a.alloc<uint32_t>(8);const bool ok=p && (reinterpret_cast<uintptr_t>(p)%alignof(uint32_t)==0) && a.remaining()==96 && std::strcmp(ETCH_VERSION_STRING, ETCH_EXPECTED_VERSION_STRING) == 0 && etch_id("x") == id("x");
    a.reset();const bool reset=a.offset==0 && a.alloc<uint32_t>(8)==p;arena_destroy(&a);
    EtchArena ca = etch_arena_create(64);
    const bool ca_ok = ca.base && etch_arena_alloc_bytes(&ca, 16, 8) != nullptr &&
        etch_arena_alloc_bytes(&ca, 64, 8) == nullptr;
    etch_arena_destroy(&ca);
    Context* c=create_context({.frame_arena_bytes=64u*1024u,.max_prims_per_frame=64,.headless=true});if(!c)return false;
    begin_frame(c, {.viewport_w=800, .viewport_h=500});
    Arena* scratch = frame_arena(c);
    const Str first = scratch->push_str("first allocation", 16u);
    const size_t mark = scratch->mark();
    auto* grown = scratch->alloc<uint8_t>(128u * 1024u);
    const bool retained = grown && first.length == 16u && std::strcmp(first.chars, "first allocation") == 0;
    scratch->rewind(mark);
    const bool rewound = grown && scratch->alloc_uninit<uint8_t>(1u) == grown;
    begin_box({.axis=Axis::Col, .width=Sizing::fixed(800), .height=Sizing::fixed(500)});
    for (uint32_t r = 0u; r < 2u; ++r) {
        begin_box({.axis=Axis::Row});
        for (uint32_t i = 0u; i < 600u; ++i) {
            box({.width=Sizing::fixed(1), .height=Sizing::fixed(1), .background=Color::white()});
        }
        end_box();
    }
    end_box();
    end_frame(c);
    const bool elastic = frame_stats(c).prim_count == 1200u && frame_stats(c).arena_used_bytes > 64u * 1024u;
    destroy_context(c);
    return ok && reset && ca_ok && retained && rewound && elastic;
}
static bool unicode_suite() noexcept {
    const bool corpus_ok = verify_grapheme_conformance();
    const bool preedit_ok = verify_long_ime_preedit();
    Context* c=create_context({.headless=true});if(!c)return false;set_current_context(c);
    char data[64]="A\xCC\x81 \xD7\x90\xD7\x91 \xF0\x9F\x91\xA9";const uint32_t tid=id("unicode");
    begin_frame(c,{.viewport_w=400,.viewport_h=200});text_input({.id=tid,.buffer=data,.capacity=64});end_frame(c);
    const auto* n=find_a11y_node(tid,c);bool ok=n && n->value_text.length==std::strlen(data) && n->bounds.w>0;
    request_focus(tid);set_text_selection(tid,3,3);
    begin_frame(c,{.viewport_w=400,.viewport_h=200,.key_pressed_code=SDLK_LEFT});const auto moved=text_input({.id=tid,.buffer=data,.capacity=64});end_frame(c);
    ok &= moved.cursor_byte==0;
    begin_frame(c,{.viewport_w=400,.viewport_h=200,.key_pressed_code=SDLK_DELETE});text_input({.id=tid,.buffer=data,.capacity=64});end_frame(c);
    ok &= data[0]==' ' && static_cast<unsigned char>(data[1])==0xD7;
    TextBuffer b={};ok &= init_text_buffer(&b,str_cstr(data));ok &= text_buffer_line_count(&b)==1;free_text_buffer(&b);

    // GB11 double-ZWJ break, O(1) backward grapheme parity, CJK punctuation word stops,
    // CJK+Kinsoku text wrapping, CJK Ext B non-emoji routing, and undo cursor continuity.
    {
        const uint32_t g_id = id("e4_grapheme");
        char buf[64] = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xE2\x80\x8D\xF0\x9F\x91\xA8"; // Man + ZWJ + ZWJ + Man (14B)
        const auto ti_step = [&](uint32_t key = 0u, uint16_t mods = 0u, float dt = 0.05f, const char* insert = nullptr) noexcept -> TextInputResult {
            if (insert) {
                SDL_Event ev = {};
                ev.type = SDL_EVENT_TEXT_INPUT;
                ev.text.text = insert;
                process_event(c, ev);
            }
            begin_frame(c, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = dt, .key_mods = mods, .key_pressed_code = key});
            const TextInputResult r = text_input({.id = g_id, .buffer = buf, .capacity = sizeof(buf), .width = Sizing::fixed(300)});
            end_frame(c);
            return r;
        };
        const auto ucheck = [&](bool cond, int line) noexcept {
            if (!cond) {
                ok = false;
                std::fprintf(stderr, "unicode_suite failed at line %d\n", line);
            }
        };
        ti_step(); request_focus(g_id); set_text_selection(g_id, 0u, 0u); ti_step();
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 10u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 14u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 10u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 0u, __LINE__);

        // Valid single-ZWJ stays one grapheme.
        std::strcpy(buf, "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA8"); // 11B
        set_text_selection(g_id, 0u, 0u); ti_step();
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 11u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 0u, __LINE__);

        // GB9c from GraphemeBreakTest: KA VIRAMA TA is one cluster; KA TA is two.
        constexpr char conjunct[] = "\u0915\u094d\u0924";
        std::strcpy(buf, conjunct);
        set_text_selection(g_id, 0u, 0u); ti_step();
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 9u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 0u, __LINE__);
        ti_step(SDLK_DELETE);
        ucheck(buf[0] == '\0', __LINE__);
        ti_step(SDLK_Z, Mod_Ctrl);
        ucheck(std::strcmp(buf, conjunct) == 0, __LINE__);
        set_text_selection(g_id, 9u, 9u); ti_step(); ti_step(SDLK_BACKSPACE);
        ucheck(buf[0] == '\0', __LINE__);
        std::strcpy(buf, "\u0915\u0924");
        set_text_selection(g_id, 6u, 6u); ti_step(); ti_step(SDLK_BACKSPACE);
        ucheck(std::strcmp(buf, "\u0915") == 0, __LINE__);

        for (uint32_t inside : {3u, 6u}) {
            std::strcpy(buf, conjunct); ti_step();
            set_text_selection(g_id, inside, inside);
            ucheck(ti_step().cursor_byte == 0u, __LINE__);
            ti_step(SDLK_DELETE); ucheck(buf[0] == '\0', __LINE__);
            ti_step(SDLK_Z, Mod_Ctrl); ucheck(std::strcmp(buf, conjunct) == 0, __LINE__);
        }
        for (bool reverse : {false, true}) {
            set_text_selection(g_id, reverse ? 6u : 3u, reverse ? 3u : 6u);
            ti_step(SDLK_DELETE); ucheck(std::strcmp(buf, "\u0915\u0924") == 0, __LINE__);
            ti_step(SDLK_Z, Mod_Ctrl); ucheck(std::strcmp(buf, conjunct) == 0, __LINE__);
        }

        // Regional indicator pair parity forward & backward.
        std::strcpy(buf, "ab\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8z"); // 19B
        set_text_selection(g_id, 0u, 0u); ti_step();
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 1u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 2u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 10u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 18u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT).cursor_byte == 19u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 18u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 10u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 2u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 1u, __LINE__);
        ucheck(ti_step(SDLK_LEFT).cursor_byte == 0u, __LINE__);

        for (const char* text : {"\u2067\u05D0\u05D1\u2069 report", "\u2066ab\u2069 \u05E9\u05DC\u05D5\u05DD"}) {
            std::strcpy(buf, text);
            ti_step(SDLK_A, Mod_Primary);
            const auto left = ti_step(SDLK_LEFT);
            ti_step(SDLK_A, Mod_Primary);
            const auto right = ti_step(SDLK_RIGHT);
            ucheck(left.cursor_byte == left.selection_anchor_byte && right.cursor_byte == right.selection_anchor_byte &&
                   left.caret_rect.x < right.caret_rect.x, __LINE__);
        }

        std::strcpy(buf, "\u05D0\u05D1 12345 \u05D2\u05D3"); ti_step();
        set_text_selection(g_id, 6u, 9u);
        const auto digits_left = ti_step(SDLK_LEFT);
        ucheck(digits_left.cursor_byte == 6u && digits_left.selection_anchor_byte == 6u, __LINE__);
        const auto digit_start = ti_step(SDLK_LEFT);
        set_text_selection(g_id, 5u, 10u);
        const auto digit_end = ti_step(SDLK_RIGHT);
        ucheck(digit_start.cursor_byte == 5u && digit_end.cursor_byte == 10u &&
               digit_end.selection_anchor_byte == 10u && digit_start.caret_rect.x < digit_end.caret_rect.x, __LINE__);

        const Vec2 outside = {digit_start.caret_rect.x - 1.0f, digit_start.caret_rect.y + digit_start.caret_rect.h * 0.5f};
        begin_frame(c, {.viewport_w = 400, .viewport_h = 200, .pointer_pos = outside, .pointer_down = true});
        text_input({.id = g_id, .buffer = buf, .capacity = sizeof(buf), .width = Sizing::fixed(300)});
        end_frame(c);
        const auto clicked = ti_step();
        const auto inside = ti_step(SDLK_RIGHT);
        ucheck(clicked.cursor_byte == 10u && std::fabs(clicked.caret_rect.x - digit_start.caret_rect.x) < 0.5f &&
               inside.cursor_byte == 6u, __LINE__);

        set_text_selection(g_id, 11u, 11u);
        const auto space = ti_step(SDLK_RIGHT, Mod_Shift);
        const auto space_end = ti_step(SDLK_RIGHT);
        ucheck(space.selection_anchor_byte == 11u && space.cursor_byte == 10u && space_end.cursor_byte == 10u &&
               std::fabs(space_end.caret_rect.x - clicked.caret_rect.x) < 0.5f, __LINE__);

        // CJK punctuation stops Ctrl+Right word movement.
        std::strcpy(buf, "\xE4\xB8\xAD\xE6\x96\x87\xEF\xBC\x8C\xE6\xB5\x8B\xE8\xAF\x95"); // "中文，测试" (15B)
        set_text_selection(g_id, 0u, 0u); ti_step();
        ucheck(ti_step(SDLK_RIGHT, Mod_Ctrl).cursor_byte == 6u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT, Mod_Ctrl).cursor_byte == 9u, __LINE__);
        ucheck(ti_step(SDLK_RIGHT, Mod_Ctrl).cursor_byte == 15u, __LINE__);

        // Undo continuity: cursor jump breaks insert coalescing; Backspace and Delete never coalesce.
        const uint32_t u_id = id("e4_undo_cont");
        char ubuf[64] = "cd";
        const auto u_step = [&](uint32_t key = 0u, uint16_t mods = 0u, const char* insert = nullptr) noexcept -> TextInputResult {
            if (insert) {
                SDL_Event ev = {};
                ev.type = SDL_EVENT_TEXT_INPUT;
                ev.text.text = insert;
                process_event(c, ev);
            }
            begin_frame(c, {.viewport_w = 400, .viewport_h = 200, .dt_seconds = 0.05f, .key_mods = mods, .key_pressed_code = key});
            const TextInputResult r = text_input({.id = u_id, .buffer = ubuf, .capacity = sizeof(ubuf), .width = Sizing::fixed(300)});
            end_frame(c);
            return r;
        };
        u_step(); request_focus(u_id); set_text_selection(u_id, 2u, 2u); u_step();
        u_step(0u, 0u, "e");
        u_step(0u, 0u, "f");
        ucheck(std::strcmp(ubuf, "cdef") == 0, __LINE__);
        u_step(SDLK_HOME);
        u_step(0u, 0u, "a");
        ucheck(std::strcmp(ubuf, "acdef") == 0, __LINE__);
        u_step(SDLK_Z, Mod_Ctrl);
        ucheck(std::strcmp(ubuf, "cdef") == 0, __LINE__);
        u_step(SDLK_Z, Mod_Ctrl);
        ucheck(std::strcmp(ubuf, "cd") == 0, __LINE__);

        // Separate Backspace (group 2) and Delete (group 3).
        set_text_selection(u_id, 1u, 1u); u_step();
        u_step(SDLK_BACKSPACE); // "d", cursor 0
        ucheck(std::strcmp(ubuf, "d") == 0, __LINE__);
        u_step(SDLK_DELETE); // "", cursor 0
        ucheck(std::strcmp(ubuf, "") == 0, __LINE__);
        u_step(SDLK_Z, Mod_Ctrl);
        ucheck(std::strcmp(ubuf, "d") == 0, __LINE__);
        u_step(SDLK_Z, Mod_Ctrl);
        ucheck(std::strcmp(ubuf, "cd") == 0, __LINE__);

        // Clay CJK + Kinsoku line wrapping wraps unspaced Chinese paragraph into multiple lines.
        const uint32_t cjk_box = id("e4_cjk_wrap");
        begin_frame(c, {.viewport_w = 400, .viewport_h = 400});
        begin_box({.id = cjk_box, .axis = Axis::Col, .width = Sizing::fixed(110.0f), .height = Sizing::fit()});
        text(str_lit("\xE4\xB8\xAD\xE6\x96\x87\xE6\xAE\xB5\xE8\x90\xBD\xE8\x87\xAA\xE5\x8A\xA8\xE6\x8D\xA2\xE8\xA1\x8C\xEF\xBC\x8C\xE7\xA1\xAE\xE4\xBF\x9D\xE6\xA0\x87\xE7\x82\xB9\xE4\xB8\x8D\xE5\x9C\xA8\xE8\xA1\x8C\xE9\xA6\x96\xE3\x80\x82"),
             {.font_size_px = 16.0f, .wrap = true, .line_height_px = 22.0f});
        end_box();
        // CJK Extension B (U+20000) must not route to color emoji texture quads.
        text(str_lit("\xF0\xA0\x80\x80"), {.font_size_px = 16.0f});
        end_frame(c);
        const Rect cjk_bounds = element_bounds(cjk_box);
        ucheck(cjk_bounds.w <= 112.0f && cjk_bounds.h >= 44.0f, __LINE__);
        for (const Prim& p : frame_prims(c)) {
            ucheck((p.style.x & 0xFu) != static_cast<uint32_t>(PrimKind::Texture), __LINE__);
        }
    }
    destroy_context(c);set_current_context(nullptr);return ok && corpus_ok && preedit_ok;
}
static bool input_focus_ime_regression() noexcept {
    Context* c = create_context({.headless = true});
    if (!c) return false;
    bool ok = true;
    const auto inject_text_input = [&](const char* utf8) noexcept {
        SDL_Event ev = {};
        ev.type = SDL_EVENT_TEXT_INPUT;
        ev.text.text = utf8;
        process_event(c, ev);
    };
    const uint32_t ti_id = id("input_ime_ti");
    const uint32_t next_id = id("input_ime_next");
    const uint32_t scroll_id = id("input_ime_scroll");
    const uint32_t header_id = id("input_ime_header");
    const uint32_t far_id = id("input_ime_far");
    const uint32_t term_id = id("input_ime_term");
    char buf[64] = "line1\nline2";
    bool suppress = true;

    const auto step_ui = [&](uint32_t key = 0u, TextInputResult* out_res = nullptr,
                             bool* saw_key = nullptr, uint16_t mods = 0u) noexcept {
        begin_frame(c, {.viewport_w = 400, .viewport_h = 300, .key_mods = mods, .key_pressed_code = key});
        if (saw_key && key != 0u) *saw_key = key_pressed(key);
        const TextInputResult r = text_input({
            .id = ti_id, .buffer = buf, .capacity = sizeof(buf),
            .width = Sizing::fixed(200), .height = Sizing::fixed(80),
            .multiline = true, .suppress_popup_keys = suppress
        });
        if (out_res) *out_res = r;
        begin_box({.id = scroll_id, .axis = Axis::Col, .width = Sizing::fixed(200), .height = Sizing::fixed(100), .scroll_y = true});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(180), .flex_shrink = 0});
        box({.id = header_id, .width = Sizing::fixed(180), .height = Sizing::fixed(40), .background = Color::white(),
             .margin = {.bottom = 10}, .position_mode = PositionMode::Sticky, .insets = {.mask = InsetFlag_Top}});
        box({.id = next_id, .width = Sizing::fixed(100), .height = Sizing::fixed(30), .focusable = true});
        box({.width = Sizing::fixed(180), .height = Sizing::fixed(240)});
        box({.id = far_id, .width = Sizing::fixed(100), .height = Sizing::fixed(30), .focusable = true});
        end_box();
        end_box();
        box({.id = term_id, .width = Sizing::fixed(200), .height = Sizing::fixed(40), .focusable = true});
        end_frame(c);
    };

    ok &= scroll_delta().x == 0.0f && scroll_delta().y == 0.0f && typed_text().length == 0u;
    step_ui();
    ok &= std::fabs(scroll_max(scroll_id).y - 250.0f) < 0.5f && scroll_max(id("missing")).y == 0.0f;

    request_focus(ti_id);
    set_text_selection(ti_id, 3u, 3u);
    step_ui();

    bool saw = false;
    TextInputResult res = {};
    step_ui(SDLK_TAB, &res, &saw);
    ok &= focused(ti_id) && !focused(next_id) && saw;

    saw = false;
    step_ui(SDLK_DOWN, &res, &saw);
    ok &= saw && res.cursor_byte == 3u;

    set_text_selection(ti_id, 9u, 9u);
    step_ui();
    saw = false;
    step_ui(SDLK_UP, &res, &saw);
    ok &= saw && res.cursor_byte == 9u;

    set_text_selection(ti_id, 3u, 3u);
    step_ui();

    saw = false;
    step_ui(SDLK_RETURN, &res, &saw);
    ok &= saw && !res.changed && !res.submitted && std::strcmp(buf, "line1\nline2") == 0 && res.cursor_byte == 3u;

    inject_text_input("X");
    step_ui(0u, &res);
    ok &= res.changed && std::strcmp(buf, "linXe1\nline2") == 0 && res.cursor_byte == 4u;

    step_ui(SDLK_BACKSPACE, &res);
    ok &= res.changed && std::strcmp(buf, "line1\nline2") == 0 && res.cursor_byte == 3u;

    step_ui(SDLK_LEFT, &res);
    ok &= res.cursor_byte == 2u;

    suppress = false;
    step_ui();
    step_ui(SDLK_TAB);
    ok &= focused(next_id);
    ElementGeometry geo = {};
    step_ui(SDLK_TAB);
    ok &= focused(far_id) && element_geometry(far_id, &geo) && geo.visible_bounds.h == 30.0f;
    step_ui(SDLK_TAB, nullptr, nullptr, Mod_Shift);
    ok &= focused(next_id) && element_geometry(next_id, &geo) && geo.visible_bounds.h == 30.0f;
    const Rect header = element_bounds(header_id);
    ok &= header.y == element_bounds(scroll_id).y && geo.bounds.y >= header.y + header.h;
    for (const auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
        SDL_Event mouse{};
        mouse.button.type = type;
        mouse.button.button = SDL_BUTTON_LEFT;
        mouse.button.x = geo.bounds.x + geo.bounds.w * 0.5f;
        mouse.button.y = geo.bounds.y + geo.bounds.h * 0.5f;
        process_event(c, mouse);
    }
    step_ui();
    ok &= clicked(next_id);

    SDL_Event wheel = {};
    wheel.type = SDL_EVENT_MOUSE_WHEEL;
    wheel.wheel.x = 1.0f;
    wheel.wheel.y = -2.5f;
    process_event(c, wheel);
    inject_text_input("ab");
    begin_frame(c, {.viewport_w = 400, .viewport_h = 300});
    ok &= std::fabs(scroll_delta().x - 1.0f) < 1e-4f && std::fabs(scroll_delta().y + 2.5f) < 1e-4f;
    ok &= typed_text(term_id).length == 0u && typed_text().length == 2u && std::memcmp(typed_text().chars, "ab", 2) == 0;
    request_text_input(term_id, {10.0f, 20.0f, 2.0f, 16.0f});
    end_frame(c);
    ok &= scroll_delta().x == 0.0f && scroll_delta().y == 0.0f && typed_text().length == 0u;

    request_focus(term_id);
    inject_text_input("ls");
    inject_text_input("!");
    begin_frame(c, {.viewport_w = 400, .viewport_h = 300});
    request_text_input(term_id, {12.0f, 24.0f, 2.0f, 16.0f});
    const Str tt = typed_text(term_id);
    const Rect cr = ime_cursor_rect(c);
    ok &= tt.length == 3u && std::memcmp(tt.chars, "ls!", 3) == 0 && tt.chars[3] == '\0';
    ok &= std::fabs(cr.x - 12.0f) < 1e-4f && std::fabs(cr.y - 24.0f) < 1e-4f && cr.h == 16.0f;
    end_frame(c);

    const uint32_t popover = id("input_popover");
    for (bool dismiss_after_scope : {false, true}) {
        bool open = true;
        char notes[16] = "tail";
        const auto frame = [&](Vec2 point = {-1, -1}, bool down = false) noexcept {
            begin_frame(c, {.viewport_w = 400, .viewport_h = 300, .pointer_pos = point, .pointer_down = down});
            begin_box({.axis = Axis::Col, .width = Sizing::fixed(300)});
            button({.id = term_id, .label = str_lit("Choose")});
            text_input({.id = ti_id, .buffer = notes, .capacity = sizeof(notes)});
            if (open && !dismiss_after_scope && should_close_popover(popover, term_id)) {
                open = false;
                request_focus(term_id);
            }
            if (open) {
                begin_box({.id = popover, .background = Color::white()});
                begin_focus_scope(id("input_popover_scope"));
                button({.id = next_id, .label = str_lit("Option")});
                end_focus_scope();
                end_box();
                if (dismiss_after_scope && should_close_popover(popover, term_id)) open = false;
            }
            end_box();
            end_frame(c);
        };
        request_focus(term_id);
        frame();
        frame();
        ok &= focused(next_id);
        const Rect input = element_bounds(ti_id);
        const Vec2 start = {input.x + 2, input.y + input.h * 0.5f};
        frame(start, true);
        if (dismiss_after_scope) ok &= focused(next_id);
        frame(start);
        inject_text_input("X");
        frame();
        if (open || !focused(ti_id) || std::strcmp(notes, "Xtail") != 0) {
            std::fprintf(stderr, "Popover dismissal %s scope: open=%d trigger=%d input=%d notes='%s'\n",
                         dismiss_after_scope ? "after" : "before", open, focused(term_id), focused(ti_id), notes);
            ok = false;
        }
    }

    destroy_context(c);
    set_current_context(nullptr);
    return ok;
}

static bool geometry_lookup_regression() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    constexpr uint32_t first = 401000u;
    constexpr uint32_t rows = 128u;
    bool ok = true;
    for (uint32_t frame = 0u; frame < 2u; ++frame) {
        begin_frame(ctx, {.viewport_w = 120u, .viewport_h = 300u});
        begin_box({.axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::grow()});
        for (uint32_t i = 0u; i < rows; ++i) {
            box({.id = first + frame + i, .width = Sizing::fixed(50.0f), .height = Sizing::fixed(2.0f)});
        }
        end_box();
        end_frame(ctx);

        ElementGeometry missing = {};
        ok &= !element_geometry(first + rows + 1u, &missing);
        for (uint32_t i = 0u; i < rows; ++i) {
            ElementGeometry geo = {};
            Vec2 point = {};
            const uint32_t element = first + frame + i;
            ok &= element_geometry(element, &geo) && geo.bounds.y == static_cast<float>(i * 2u) &&
                  geo.bounds.h == 2.0f &&
                  screen_to_element_local(element, {8.0f, geo.bounds.y + 1.0f}, &point) &&
                  point.x == 8.0f && point.y == 1.0f;
        }
        if (frame) ok &= !element_geometry(first, &missing);
    }
    if (!ok) std::fprintf(stderr, "Geometry lookup returned stale or incorrect hitbox coordinates\n");
    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

static bool layout_bounds_publication_regression() noexcept {
    Context* ctx = create_context({.frame_arena_bytes = 2u * 1024u * 1024u, .headless = true});
    if (!ctx) return false;
    constexpr uint32_t first = 410000u;
    constexpr uint32_t row_counts[] = {4u, 384u, 2u, 128u};
    bool ok = true;
    uint32_t previous = 0u;
    for (const uint32_t rows : row_counts) {
        begin_frame(ctx, {.viewport_w = 100u, .viewport_h = 900u});
        begin_box({.axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::grow()});
        for (uint32_t i = 0u; i < rows; ++i) {
            box({.id = first + i, .width = Sizing::fixed(static_cast<float>(rows % 67u + 1u)),
                 .height = Sizing::fixed(2.0f)});
        }
        end_box();
        const Rect during = element_bounds(first);
        ok &= during.w == (previous ? static_cast<float>(previous % 67u + 1u) : 0.0f);
        end_frame(ctx);
        const Rect last = element_bounds(first + rows - 1u);
        ok &= last.w == static_cast<float>(rows % 67u + 1u) && last.y == static_cast<float>((rows - 1u) * 2u);
        ok &= element_bounds(first + rows).is_empty();
        previous = rows;
    }
    if (!ok) std::fprintf(stderr, "Layout bounds publication returned stale or incomplete geometry\n");
    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

static bool layout_suite() noexcept {
    if(!verify_snap_sheet() || !verify_caret_deadline() || !input_focus_ime_regression() ||
       !geometry_lookup_regression() || !layout_bounds_publication_regression())return false;
    Context* c=create_context({.headless=true});if(!c)return false;
    begin_frame(c,{.viewport_w=400,.viewport_h=200});begin_box({.id=id("grid"),.width=Sizing::fixed(400),.height=Sizing::fixed(200),.gap=10,.grid_columns=2});
    box({.id=id("left"),.width=Sizing::grow(),.height=Sizing::fixed(40)});box({.id=id("right"),.width=Sizing::grow(),.height=Sizing::fixed(40)});end_box();end_frame(c);
    const auto* l=find_a11y_node(id("left"),c);const auto* r=find_a11y_node(id("right"),c);
    const bool ok=l && r && l->bounds.w>0 && r->bounds.x>=l->bounds.x+l->bounds.w && l->parent_id==id("grid");destroy_context(c);set_current_context(nullptr);return ok;
}
static bool table_reveal_regression() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    const uint32_t table = id("spaced_rows");
    const TableColumnDesc columns[] = {{.title = str_lit("Name")}};
    const TableDesc desc = {.id = table, .columns = columns, .item_count = 200,
        .row_height_px = 20, .row_gap_px = 12, .height = Sizing::fixed(200),
        .padding = {.top = 8, .bottom = 16}, .horizontal_scroll = false};
    const auto draw = [&](bool reveal) {
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 240});
        if (begin_table(desc).opened) {
            if (reveal) table_reveal_cell(100, 0);
            while (table_next_row()) while (table_next_column()) text(str_lit("name"));
            end_table();
        }
        end_frame(ctx);
    };
    draw(false);
    draw(false);
    table_scroll_to_row(table, 100, desc.row_height_px, AlignY::Center);
    const double expected = virtual_list_scroll_offset(table);
    table_scroll_to_row(table, 0, desc.row_height_px);
    draw(true);
    const double actual = virtual_list_scroll_offset(table);
    const bool ok = expected > 0 && std::fabs(actual - expected) < 0.5;
    if (!ok) std::fprintf(stderr, "reveal row 100: expected %.1f, got %.1f\n", expected, actual);
    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}
static bool table_viewport_regression() noexcept {
    Context* c=create_context({.headless=true});if(!c)return false;
    const uint32_t table=id("bounded_table");
    const uint32_t dock=id("bounded_table_dock"), pane=id("bounded_table_pane");
    const uint32_t root=dock_reset_root(dock);
    dock_add_pane(dock,root,{.id=pane,.title=str_lit("Table")});
    const TableColumnDesc columns[]={{.title=str_lit("Name"),.sizing=TableColumnSizing::Stretch,.width=1}};
    bool ok=true;
    for(uint32_t f=0;f<90 && ok;++f) {
        const uint32_t height=f<30 ? 480u : f<60 ? 240u : 720u;
        begin_frame(c,{.viewport_w=800,.viewport_h=height});
        begin_box({.axis=Axis::Col,.width=Sizing::grow(),.height=Sizing::grow(),.clip_children=true});
        box({.height=Sizing::fixed(40)});
        begin_dock_space({.id=dock});
        if(next_dock_pane()!=pane) {ok=false;end_dock_space();end_box();end_frame(c);break;}
        begin_box({.axis=Axis::Col,.width=Sizing::grow(),.height=Sizing::grow(),.shrink_height=true});
        const auto result=begin_table({.id=table,.columns=columns,.item_count=1000000,.row_height_px=24,.horizontal_scroll=f<45});
        uint32_t rows=0;
        while(table_next_row()) {++rows;while(table_next_column())text(str_lit("cell"));}
        end_table();end_box();
        if(next_dock_pane()!=0) ok=false;
        end_dock_space();end_box();end_frame(c);
        const auto bounds=element_bounds(table);
        // Slice calculation uses the previous frame's measured viewport on resize.
        ok &= rows>0 && rows<720/24+10 && bounds.h>20 && bounds.y+bounds.h<=float(height)+.5f;
        if(!ok) std::fprintf(stderr,"table viewport regression: frame=%u rows=%u y=%.1f h=%.1f viewport=%u\n",f,rows,bounds.y,bounds.h,height);
        if(f==15 || f==45 || f==75) {
            table_scroll_to_row(table,900000+f,24,AlignY::Top);
        }
        if(f==20 || f==50 || f==80) ok &= result.slice.first_index>899990;
        if(f==29 || f==59 || f==89) ok &= !needs_redraw(c);
    }
    destroy_context(c);set_current_context(nullptr);return ok;
}
static float stream_height(uint32_t, void* value) noexcept { return value ? *static_cast<float*>(value) : 300; }
static bool list_jump_before_declaration_regression() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    struct Measure {
        float height;
        uint32_t calls;
    };
    const auto measure_height = [](uint32_t, void* user) noexcept {
        auto& m = *static_cast<Measure*>(user);
        ++m.calls;
        return m.height;
    };
    Measure old_data = {32.f, 0u}, new_data = {45.f, 0u};
    const uint32_t list = id("jump-before-declaration");
    const FrameDesc frame = {.viewport_w = 400, .viewport_h = 200};
    VirtualListDesc desc = {
        .id = list, .item_count = 3000u, .height = Sizing::fixed(200.f),
        .measure_height_fn = measure_height, .measure_user_data = &old_data, .variable_height = true,
    };
    begin_frame(ctx, frame);
    begin_virtual_list(desc);
    end_virtual_list();
    end_frame(ctx);
    const uint32_t old_calls = old_data.calls;

    begin_frame(ctx, frame);
    virtual_list_invalidate_heights(list);
    virtual_list_scroll_to_row(list, 2750u, 32.f, AlignY::Top);
    virtual_list_scroll_to_row(list, 400u, 45.f, AlignY::Top);
    bool ok = old_data.calls == old_calls && new_data.calls == 0u;
    desc.measure_user_data = &new_data;
    const auto slice = begin_virtual_list(desc);
    end_virtual_list();
    ok &= slice.first_index <= 400u && slice.end_index > 400u &&
          std::fabs(slice.scroll_y - 400.0 * new_data.height) < 0.5 &&
          old_data.calls == old_calls && new_data.calls > 400u && new_data.calls < 1024u;
    virtual_list_scroll_to_row(list, 350u, 45.f, AlignY::Top);
    ok &= std::fabs(virtual_list_scroll_offset(list) - 350.0 * new_data.height) < 0.5;
    end_frame(ctx);
    virtual_list_scroll_to_row(list, 300u, 45.f, AlignY::Top);
    ok &= std::fabs(virtual_list_scroll_offset(list) - 300.0 * new_data.height) < 0.5;
    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

static bool list_append_regression() noexcept {
    Context* c=create_context({.headless=true});if(!c)return false;
    const auto metrics=font_metrics(kFontSans,24);
    const auto c_metrics=etch_font_metrics(ETCH_FONT_SANS,24);
    const auto scaled=font_metrics(kFontSans,48);
    const uint32_t list=id("append_heights");bool ok=metrics.ascent>0 && metrics.descent>=0 && metrics.line_height>0 && metrics.ascent==c_metrics.ascent && scaled.ascent==metrics.ascent*2;double before=0;

    for(uint32_t f=0;f<8;++f) {
        begin_frame(c,{.viewport_w=400,.viewport_h=200});
        if(f==4)virtual_list_invalidate_heights(list);
        const auto slice=begin_virtual_list({.id=list,.item_count=f<4 ? 255u : 260u,.height=Sizing::fixed(200),.measure_height_fn=stream_height,.variable_height=true});
        end_virtual_list();end_frame(c);
        if(f==2)virtual_list_scroll_to_row(list,240,300,AlignY::Top);
        if(f==3)before=virtual_list_scroll_offset(list);
        if(f>=4)ok &= slice.first_index>=235 && std::fabs(virtual_list_scroll_offset(list)-before)<1;
    }
    float height=1;
    begin_frame(c,{.viewport_w=400,.viewport_h=200});
    begin_virtual_list({.id=id("invalidate_scroll"),.item_count=256,.height=Sizing::fixed(200),.measure_height_fn=stream_height,.measure_user_data=&height,.variable_height=true});end_virtual_list();end_frame(c);
    height=300;virtual_list_invalidate_heights(id("invalidate_scroll"));virtual_list_scroll_to_row(id("invalidate_scroll"),255,28,AlignY::Top);
    ok &= std::fabs(virtual_list_scroll_offset(id("invalidate_scroll"))-76500)<1;
    begin_frame(c,{.viewport_w=400,.viewport_h=200});
    begin_virtual_list({.id=id("explicit_heights"),.item_count=2,.height=Sizing::fixed(200),.measure_height_fn=stream_height,.variable_height=true});end_virtual_list();end_frame(c);
    virtual_list_invalidate_heights(id("explicit_heights"));virtual_list_set_item_height(id("explicit_heights"),0,420);
    set_virtual_list_scroll_offset(id("explicit_heights"),10000);
    ok &= std::fabs(virtual_list_scroll_offset(id("explicit_heights"))-520)<1;
    begin_frame(c,{.viewport_w=400,.viewport_h=200});begin_virtual_list({.id=id("explicit_heights"),.item_count=2,.height=Sizing::fixed(200),.measure_height_fn=stream_height,.variable_height=true});end_virtual_list();end_frame(c);
    virtual_list_scroll_to_row(id("explicit_heights"),1,28,AlignY::Top);
    ok &= std::fabs(virtual_list_scroll_offset(id("explicit_heights"))-420)<1;

    uint32_t var_scale = 1u;
    const auto var_measure = [](uint32_t row, void* ud) noexcept -> float {
        const uint32_t s = *static_cast<const uint32_t*>(ud);
        return static_cast<float>((20u + (row % 5u) * 10u) * s);
    };
    const uint32_t var_id = id("invalidate_scroll_400");
    begin_frame(c, {.viewport_w = 400, .viewport_h = 200});
    begin_virtual_list({.id = var_id, .item_count = 600, .item_height_px = 20, .height = Sizing::fixed(200),
        .measure_height_fn = var_measure, .measure_user_data = &var_scale, .variable_height = true});
    end_virtual_list();
    end_frame(c);
    var_scale = 2u;
    double expected_y400 = 0.0;
    for (uint32_t r = 0; r < 400u; ++r) expected_y400 += static_cast<double>(var_measure(r, &var_scale));
    virtual_list_invalidate_heights(var_id);
    virtual_list_scroll_to_row(var_id, 400u, 20.0f, AlignY::Top);
    ok &= std::fabs(virtual_list_scroll_offset(var_id) - expected_y400) < 0.5;
    begin_frame(c, {.viewport_w = 400, .viewport_h = 200});
    const auto slice400 = begin_virtual_list({.id = var_id, .item_count = 600, .item_height_px = 20, .height = Sizing::fixed(200),
        .measure_height_fn = var_measure, .measure_user_data = &var_scale, .variable_height = true});
    end_virtual_list();
    end_frame(c);
    ok &= std::fabs(slice400.scroll_y - expected_y400) < 0.5 && slice400.first_index <= 400u && slice400.end_index > 400u;

    const uint32_t grow_id = id("invalidate_grow_400");
    begin_frame(c, {.viewport_w = 400, .viewport_h = 200});
    begin_virtual_list({.id = grow_id, .item_count = 100, .item_height_px = 20, .height = Sizing::fixed(200),
        .measure_height_fn = var_measure, .measure_user_data = &var_scale, .variable_height = true});
    end_virtual_list();
    end_frame(c);
    virtual_list_invalidate_heights(grow_id);
    virtual_list_scroll_to_row(grow_id, 400u, 20.0f, AlignY::Top);
    begin_frame(c, {.viewport_w = 400, .viewport_h = 200});
    const auto grow_slice = begin_virtual_list({.id = grow_id, .item_count = 600, .item_height_px = 20, .height = Sizing::fixed(200),
        .measure_height_fn = var_measure, .measure_user_data = &var_scale, .variable_height = true});
    end_virtual_list();
    end_frame(c);
    ok &= std::fabs(grow_slice.scroll_y - expected_y400) < 0.5 && grow_slice.first_index <= 400u && grow_slice.end_index > 400u;

    destroy_context(c);set_current_context(nullptr);return ok;
}
static bool list_padded_jump_regression(Context* ctx) noexcept {
    const VirtualItemHeightFn measures[] = {
        nullptr, [](uint32_t row, void*) noexcept { return row % 2u ? 24.0f : 36.0f; },
    };
    bool ok = true;
    for (const auto measure : measures) {
        const VirtualListDesc desc = {
            .id = id(measure ? "padded_variable" : "padded_fixed"), .item_count = 1000000u,
            .item_height_px = 28, .row_gap_px = 4, .overscan_rows = 0,
            .width = Sizing::fixed(380), .height = Sizing::fixed(224),
            .padding = {.top = 40, .bottom = 16}, .measure_height_fn = measure,
        };
        const auto height = [&](uint32_t row) noexcept { return measure ? measure(row, nullptr) : desc.item_height_px; };
        const auto jump = [&](uint32_t target, AlignY align, float expected_y) noexcept {
            begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
            virtual_list_scroll_to_row(desc.id, target, desc.item_height_px, align);
            const auto slice = begin_virtual_list(desc);
            for (uint32_t row = slice.first_index; row < slice.end_index; ++row)
                box({.id = id_index(desc.id, row), .width = Sizing::grow(), .height = Sizing::fixed(height(row))});
            end_virtual_list();
            end_frame(ctx);
            const Rect item = element_bounds(id_index(desc.id, target));
            const float y = item.y - element_bounds(desc.id).y;
            ok &= slice.first_index <= target && target < slice.end_index &&
                  item.h == height(target) && std::fabs(y - expected_y) < 0.01f;
            return slice;
        };
        constexpr uint32_t target = 987648u; // First row of a distant, unmeasured chunk.
        const auto bottom = jump(target, AlignY::Bottom, 208 - height(target));
        ok &= bottom.end_index > target + 1u; // The next row starts at 212, inside the clip.
        jump(target, AlignY::Center, 124 - height(target) * 0.5f);
        jump(target, AlignY::Top, 40);
        virtual_list_scroll_to_row(desc.id, target, desc.item_height_px, AlignY::Bottom);
        ok &= virtual_list_scroll_offset(desc.id) == bottom.scroll_y;
        ok &= jump(0, AlignY::Bottom, 40).scroll_y == 0.0;
        const uint32_t last = desc.item_count - 1u;
        ok &= jump(last, AlignY::Top, 208 - height(last)).at_bottom;
    }
    // 1. Fresh padded variable list jumping AlignY::Top FIRST onto a distant unmeasured chunk boundary.
    {
        const auto measure = [](uint32_t row, void*) noexcept { return row % 2u ? 24.0f : 36.0f; };
        const VirtualListDesc desc = {
            .id = id("padded_top_first"), .item_count = 1000000u,
            .item_height_px = 28, .row_gap_px = 4, .overscan_rows = 0,
            .width = Sizing::fixed(380), .height = Sizing::fixed(224),
            .padding = {.top = 40, .bottom = 16}, .measure_height_fn = measure,
        };
        constexpr uint32_t target = 987648u;
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
        virtual_list_scroll_to_row(desc.id, target, desc.item_height_px, AlignY::Top);
        const auto slice = begin_virtual_list(desc);
        for (uint32_t row = slice.first_index; row < slice.end_index; ++row)
            box({.id = id_index(desc.id, row), .width = Sizing::grow(), .height = Sizing::fixed(measure(row, nullptr))});
        end_virtual_list();
        end_frame(ctx);
        const Rect item = element_bounds(id_index(desc.id, target));
        const float y = item.y - element_bounds(desc.id).y;
        ok &= slice.first_index <= target && target < slice.end_index && std::fabs(y - 40.0f) < 0.01f;
    }
    // 2. Shrinking chunks (actual 1px << estimated 100px) spanning >1 preceding chunk on Bottom jump.
    {
        const auto measure = [](uint32_t, void*) noexcept { return 1.0f; };
        const VirtualListDesc desc = {
            .id = id("padded_shrinking"), .item_count = 1000000u,
            .item_height_px = 100, .row_gap_px = 0, .overscan_rows = 0,
            .width = Sizing::fixed(380), .height = Sizing::fixed(320),
            .padding = {.top = 12, .bottom = 8}, .measure_height_fn = measure,
        };
        constexpr uint32_t target = 987648u;
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 360});
        virtual_list_scroll_to_row(desc.id, target, desc.item_height_px, AlignY::Bottom);
        const auto slice = begin_virtual_list(desc);
        for (uint32_t row = slice.first_index; row < slice.end_index; ++row)
            box({.id = id_index(desc.id, row), .width = Sizing::grow(), .height = Sizing::fixed(1.0f)});
        end_virtual_list();
        end_frame(ctx);
        const Rect item = element_bounds(id_index(desc.id, target));
        const float y = item.y - element_bounds(desc.id).y;
        ok &= slice.first_index <= target && target < slice.end_index && std::fabs(y - 311.0f) < 0.01f;
    }
    // 3. Oversized vertical padding (>= viewport height) falls back to outer viewport alignment.
    for (int mode = 0; mode < 2; ++mode) {
        const VirtualListDesc desc = {
            .id = id(mode == 0 ? "giant_pad_bot" : "giant_pad_top"), .item_count = 200u,
            .item_height_px = 28, .row_gap_px = 0, .overscan_rows = 0,
            .width = Sizing::fixed(380), .height = Sizing::fixed(200),
            .padding = mode == 0 ? Padding{.bottom = 250} : Padding{.top = 250},
        };
        constexpr uint32_t target = 50u;
        const AlignY align = mode == 0 ? AlignY::Bottom : AlignY::Top;
        const float expected_y = mode == 0 ? 172.0f : 0.0f;
        begin_frame(ctx, {.viewport_w = 400, .viewport_h = 260});
        virtual_list_scroll_to_row(desc.id, target, desc.item_height_px, align);
        const auto slice = begin_virtual_list(desc);
        for (uint32_t row = slice.first_index; row < slice.end_index; ++row)
            box({.id = id_index(desc.id, row), .width = Sizing::grow(), .height = Sizing::fixed(28.0f)});
        end_virtual_list();
        end_frame(ctx);
        const Rect item = element_bounds(id_index(desc.id, target));
        const float y = item.y - element_bounds(desc.id).y;
        ok &= slice.first_index <= target && target < slice.end_index && std::fabs(y - expected_y) < 0.01f;
    }
    return ok;
}

static bool list_suite() noexcept {
    Context* c=create_context({.headless=true});if(!c)return false;VirtualListSlice slice={};
    for(uint32_t i=0;i<3;++i){begin_frame(c,{.viewport_w=400,.viewport_h=200});slice=begin_virtual_list({.id=id("million"),.item_count=1000000,.item_height_px=20,.height=Sizing::fixed(200),.variable_height=true});end_virtual_list();end_frame(c);if(i==0)virtual_list_scroll_to_row(id("million"),999900,20,AlignY::Top);}
    const bool ok = slice.first_index > 999880 && slice.end_index - slice.first_index < 20 &&
                    frame_stats(c).arena_used_bytes < 1024 * 1024 && list_padded_jump_regression(c);
    destroy_context(c);
    set_current_context(nullptr);
    return ok && table_reveal_regression() && table_viewport_regression() && list_append_regression() && list_jump_before_declaration_regression();
}
static bool source_ok(const unsigned char* p,size_t size,const char* entry) noexcept {
    if(size<2 || p[size-1]!=0 || std::strlen(reinterpret_cast<const char*>(p))!=size-1)return false;
    const char* source=reinterpret_cast<const char*>(p);
    return std::strstr(source,entry) && !std::strstr(source,"SampleLevel") && !std::strstr(source,"StructuredBuffer<") && !std::strstr(source,"register(");
}
static bool stroke_icons_spans_regression() noexcept {
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    bool ok = true;
    const auto check = [&](bool condition, int line) noexcept {
        if (!condition) std::fprintf(stderr, "Etch %s regression at line %d\n", ETCH_VERSION_STRING, line);
        ok &= condition;
    };
    const Color red = Color::rgb_hex(0xE92134), green = Color::rgb_hex(0x16C25E);
    const Color blue = Color::rgb_hex(0x231DE6), hover = Color::rgb_hex(0x15DFE0);
    const Str poly = str_lit("M4 18 L4 5 H19");
    const uint16_t open = register_svg_stroke_icon(ctx, poly, {.cap = StrokeCap::Butt, .join = StrokeJoin::Miter});
    const uint16_t ring = register_svg_stroke_icon(ctx, str_lit("M5 5 H19 V19 H5 z"));
    const uint16_t lucide = register_svg_stroke_icon(ctx,
        str_lit("M20 20l-5-5 M17 10a7 7 0 1 1-14 0A7 7 0 1 1 17 10Z M6 11c1-4 2-3 4-2s3 0 4-1"));
    const uint16_t tight = register_svg_stroke_icon(ctx, str_lit("M11 11h2v2h-2Z"),
        {.stroke_width = 4, .join = StrokeJoin::Bevel});
    check(register_svg_stroke_icon(ctx, str_lit("m3 12 q3-8 6 0 t6 0 Q18 4 21 12"),
          {.cap = StrokeCap::Square, .join = StrokeJoin::Miter, .miter_limit = 1}) != kInvalidIcon, __LINE__);
    const uint16_t dot = register_svg_stroke_icon(ctx, str_lit("M12 16h.01"));
    const uint16_t square = register_svg_stroke_icon(ctx, str_lit("M12 16L12 16"), {.cap = StrokeCap::Square});
    check(open != kInvalidIcon && ring != kInvalidIcon && lucide != kInvalidIcon &&
          dot != kInvalidIcon && square != kInvalidIcon && tight != kInvalidIcon, __LINE__);
    check(register_svg_stroke_icon(nullptr, poly) == kInvalidIcon &&
          register_svg_stroke_icon(ctx, {}) == kInvalidIcon &&
          register_svg_stroke_icon(ctx, poly, {.stroke_width = 0}) == kInvalidIcon &&
          register_svg_stroke_icon(ctx, poly, {.stroke_width = NAN}) == kInvalidIcon &&
          register_svg_stroke_icon(ctx, str_lit("M12 16L12 16"), {.cap = StrokeCap::Butt}) == kInvalidIcon &&
          register_svg_stroke_icon(ctx, str_lit("M2 2 L6 6 L")) == kInvalidIcon, __LINE__);

    set_current_context(ctx);
    const bool italic = is_font_loaded(ctx, kFontItalic);
    check(italic == etch_is_font_loaded(reinterpret_cast<EtchContext*>(ctx), ETCH_FONT_ITALIC) &&
          font_metrics(kFontItalic, 16).line_height > 0, __LINE__);
    constexpr uint32_t span_id = id("inline chip"), rich_id = id("rich select");
    char input[] = "@file $skill /cmd \xE7\x95\x8C";
    const auto scene = [&](Vec2 pointer, bool highlights_enabled = true, bool down = false) noexcept {
        begin_frame(ctx, {.viewport_w = 360, .viewport_h = 230, .pointer_pos = pointer, .pointer_down = down});
        begin_box({.axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::grow(), .gap = 4,
                   .background = Color::white()});
        begin_box({.axis = Axis::Row, .height = Sizing::fixed(48), .gap = 4});
        for (uint16_t value : {open, ring, lucide, dot, square, tight})
            icon({.icon_id = value, .size_px = 48, .color = red});
        end_box();
        begin_box({.axis = Axis::Row, .height = Sizing::fixed(36), .gap = 4});
        const Padding widths[] = {{3,0,0,0}, {0,3,0,0}, {0,0,3,0}, {0,0,0,3}};
        for (Padding side : widths) {
            begin_box({.width = Sizing::fixed(48), .height = Sizing::fixed(36),
                       .border_color = blue, .radius = Corners::all(5), .clip_children = true,
                       .border_sides = side});
            box({.width = Sizing::grow(), .height = Sizing::grow(), .background = Color::white()});
            end_box();
        }
        box({.width = Sizing::fixed(64), .height = Sizing::fixed(36), .border_color = blue,
             .border_width = 3, .border_dash_px = 5, .border_gap_px = 4});
        box({.width = Sizing::fixed(64), .height = Sizing::fixed(36), .border_color = green,
             .border_width = 3, .radius = Corners::all(9), .border_dash_px = 8, .border_gap_px = 5});
        end_box();

        begin_box({.width = Sizing::fixed(94), .height = Sizing::fixed(56)});
        text_spans({{.background = blue, .padding_x = 2, .id = span_id, .icon_id = dot,
                     .icon_color = green, .icon_size_px = 20, .padding_y = 3, .hover_background = hover},
                    {.text = str_lit("queue.ts "), .font_id = kFontItalic, .icon_id = open, .icon_size_px = 16},
                    {.text = str_lit("next \xC3\xA9 token")}},
                   {.id = rich_id, .selectable = true});
        end_box();

        TextInputHighlight ranges[] = {
            {.byte_offset = 0, .byte_length = 5, .text_color = red, .background = green},
            {.byte_offset = 6, .byte_length = 6, .background = blue},
            {.byte_offset = 13, .byte_length = 4, .border_color = red},
            {.byte_offset = 19, .byte_length = UINT32_MAX, .background = green},
            {.byte_offset = 500, .byte_length = UINT32_MAX, .background = hover},
        };
        begin_box({.axis = Axis::Row, .height = Sizing::fixed(64), .gap = 4});
        const TextInputDesc field = {.buffer = input, .capacity = sizeof(input), .width = Sizing::fixed(238),
            .height = Sizing::fixed(32), .padding = Padding::xy(4, 4), .font_size_px = 15, .font_id = kFontMono,
            .text_color = Color::rgb_hex(0x111111), .background = Color::white(), .border_color = {},
            .border_width = 0, .radius = {}, .read_only = true,
            .highlights = highlights_enabled ? std::span<const TextInputHighlight>(ranges) : std::span<const TextInputHighlight>{}};
        auto single = text_input(field);
        TextInputDesc multi = field;
        multi.width = Sizing::fixed(66);
        multi.height = Sizing::fixed(64);
        multi.multiline = multi.word_wrap = true;
        auto wrapped = text_input(multi);
        for (auto& range : ranges) range = {}; // Rendering must use the frame-owned copy.
        end_box();
        end_box();
        end_frame(ctx);
        check(single.byte_length == sizeof(input) - 1 && wrapped.cursor_byte == single.cursor_byte, __LINE__);
    };
    scene({-1,-1}, false);
    Vec4 glyph_bounds[256]{};
    uint32_t glyph_count = 0;
    for (const Prim& p : frame_prims(ctx)) {
        const auto kind = static_cast<PrimKind>(p.style.x & 15);
        if ((kind == PrimKind::SlugGlyph || kind == PrimKind::Glyph) && glyph_count < 256)
            glyph_bounds[glyph_count++] = p.bounds;
    }
    scene({8,101});
    scene({8,101});
    check(hovered(span_id), __LINE__);
    set_text_selection(rich_id, 0, 22);
    const Str copy = selected_text(rich_id);
    check(copy.length == 22 && std::memcmp(copy.chars, "queue.ts next \xC3\xA9 token", 22) == 0, __LINE__);
    uint32_t glyph_index = 0, highlighted = 0, wrapped_pills = 0;
    bool hover_pill = false, corner_arc = false;
    float first_rich_y = -1.0f;
    bool wrapped_rich = false;
    for (const Prim& p : frame_prims(ctx)) {
        const auto kind = static_cast<PrimKind>(p.style.x & 15);
        if (kind == PrimKind::SlugGlyph || kind == PrimKind::Glyph) {
            check(glyph_index < glyph_count && std::memcmp(&p.bounds, &glyph_bounds[glyph_index], sizeof(Vec4)) == 0, __LINE__);
            ++glyph_index;
            if (p.bounds.y >= 92 && p.bounds.y < 148) {
                if (first_rich_y < 0) first_rich_y = p.bounds.y;
                wrapped_rich |= p.bounds.y > first_rich_y + 21.0f;
            }
            if (p.bounds.y > 150 && p.style.y == red.pack_rgba8()) ++highlighted;
        }
        if (kind == PrimKind::Rect && p.bounds.x >= 242 && p.bounds.y > 150 &&
            (p.style.y == green.pack_rgba8() || p.style.y == blue.pack_rgba8())) ++wrapped_pills;
        if (kind == PrimKind::Rect && p.style.y == hover.pack_rgba8()) {
            check(p.bounds.y < 140 && p.bounds.z >= 24 && p.bounds.z < 25 && p.bounds.w > 22, __LINE__);
            hover_pill = true;
        }
        corner_arc |= kind == PrimKind::RingArc;
    }
    check(glyph_index == glyph_count && highlighted >= 8 && wrapped_pills >= 3 && hover_pill &&
          corner_arc && wrapped_rich, __LINE__);

    {
        const char* file = "etch-stroke-spans-像素 🖌.png";
        const bool rendered = render_headless_png(ctx, 360, 230, file, Color::white());
        SDL_Surface* pixels = rendered ? SDL_LoadPNG(file) : nullptr;
        check(pixels && frame_stats(ctx).draw_call_count > 0u && frame_stats(ctx).draw_call_count <= 16u, __LINE__);
        if (pixels) {
            const auto pixel = [&](int x, int y, Color expected) noexcept {
                Uint8 r = 0, g = 0, b = 0, a = 0;
                const bool match = SDL_ReadSurfacePixel(pixels, x, y, &r, &g, &b, &a) &&
                    std::abs(int(r) - expected.r) < 12 && std::abs(int(g) - expected.g) < 12 &&
                    std::abs(int(b) - expected.b) < 12;
                if (!match) std::fprintf(stderr, "Etch %s pixel (%d,%d) = %u,%u,%u\n", ETCH_VERSION_STRING, x, y, r, g, b);
                return match;
            };
            check(pixel(8, 20, red) && pixel(8, 3, Color::white()), __LINE__);
            check(pixel(62, 24, red) && pixel(76, 24, Color::white()), __LINE__);
            check(pixel(134, 30, red) && pixel(180, 32, red) && pixel(232, 32, red) &&
                  pixel(284, 24, red), __LINE__);
            check(pixel(1, 70, blue) && pixel(98, 70, blue) && pixel(128, 53, blue) &&
                  pixel(180, 86, blue) && pixel(0, 52, Color::white()), __LINE__);
            check(pixel(210, 53, blue) && pixel(214, 53, Color::white()) && pixel(218, 53, blue), __LINE__);
            check(pixel(6, 103, hover) && pixel(22, 174, green), __LINE__);
            SDL_DestroySurface(pixels);
        }
        SDL_RemovePath(file);
    }
    clear_text_selection(rich_id);
    scene({29, 106});
    scene({29, 106}, true, true);
    scene({90, 139}, true, true);
    scene({90, 139});
    const Str dragged = selected_text(rich_id);
    check(dragged.length == 22 && std::memcmp(dragged.chars, "queue.ts next \xC3\xA9 token", 22) == 0, __LINE__);
    const uint32_t field_id = id("scrolled highlight");
    char long_input[] = "before before before @file";
    const TextInputHighlight trailing = {.byte_offset = 21, .byte_length = 5, .background = green};
    const auto scrolled_field = [&]() noexcept {
        begin_frame(ctx, {.viewport_w = 150, .viewport_h = 60});
        const auto result = text_input({.id = field_id, .buffer = long_input, .capacity = sizeof(long_input),
            .width = Sizing::fixed(80), .height = Sizing::fixed(30), .font_size_px = 15,
            .font_id = kFontMono, .highlights = {&trailing, 1u}});
        end_frame(ctx);
        return result;
    };
    (void)scrolled_field();
    request_focus(field_id);
    const auto scrolled = scrolled_field();
    bool trailing_visible = false;
    for (const Prim& p : frame_prims(ctx))
        trailing_visible |= p.style.y == green.pack_rgba8() && p.bounds.x < 80 && p.bounds.x + p.bounds.z > 30;
    check(scrolled.focused && scrolled.cursor_byte == sizeof(long_input) - 1u && trailing_visible, __LINE__);

    destroy_context(ctx);
    set_current_context(nullptr);
    return ok;
}

static bool g_test_owns_video = false;
static void ensure_test_video() noexcept {
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        g_test_owns_video = SDL_InitSubSystem(SDL_INIT_VIDEO);
    }
}
static int finish_tests(int rc) noexcept {
    if (g_test_owns_video) {
#if !defined(_WIN32)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
#endif
        g_test_owns_video = false;
    }
    return rc;
}

static bool os_drag_source_without_window() noexcept {
    const char* const valid_path[] = {"C:\\Etch\\note.txt"};
    const char* const empty_path[] = {""};
    const uint8_t malformed_png[] = {0, 1, 2, 3};
    const bool without_context = start_os_drag_text(str_lit("export")) == OsDragResult::Unavailable &&
           etch_start_os_drag_files(valid_path, 1) == ETCH_OS_DRAG_UNAVAILABLE &&
           etch_start_os_drag_text({"a\0b", 3, false}) == ETCH_OS_DRAG_FAILED &&
           etch_start_os_drag_files(nullptr, 1) == ETCH_OS_DRAG_FAILED &&
           etch_start_os_drag_files(empty_path, 1) == ETCH_OS_DRAG_FAILED &&
           etch_start_os_drag_image(nullptr, 8) == ETCH_OS_DRAG_FAILED &&
           start_os_drag_image(malformed_png) == OsDragResult::Failed;
    if (!without_context) return false;
    // A headless app can have an active context. Valid exports must still never
    // enter the platform drag loop, including when called through the C99 API.
    constexpr uint8_t pixel_png[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
        0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
        0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
        0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0,
        0x1f, 0x00, 0x05, 0x00, 0x01, 0xff, 0x89, 0x99, 0x3d, 0x1d, 0x00, 0x00,
        0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
    };
    Context* ctx = create_context({.headless = true, .enable_os_a11y = false});
    if (!ctx) return false;
    set_current_context(ctx);
    const bool headless = start_os_drag_text(str_lit("fixture")) == OsDragResult::Unavailable &&
        etch_start_os_drag_text({"fixture", 7, false}) == ETCH_OS_DRAG_UNAVAILABLE &&
        start_os_drag_files(valid_path) == OsDragResult::Unavailable &&
        etch_start_os_drag_files(valid_path, 1) == ETCH_OS_DRAG_UNAVAILABLE &&
        start_os_drag_image(pixel_png) == OsDragResult::Unavailable &&
        etch_start_os_drag_image(pixel_png, sizeof(pixel_png)) == ETCH_OS_DRAG_UNAVAILABLE;
    destroy_context(ctx);
    set_current_context(nullptr);
    return headless;
}

static bool gpu_suite() noexcept {
    ensure_test_video();
    const auto checked = [](bool ok, const char* name) noexcept {
        // Preserve the last completed stage in CTest logs if a driver aborts the process.
        std::fprintf(stderr, "GPU check %s: %s\n", name, ok ? "passed" : "failed");
        std::fflush(stderr);
        return ok;
    };
    const bool media_ok =
        checked(stroke_icons_spans_regression(), "stroke_icons_spans_regression") &&
        checked(verify_svg_c_abi_gpu(), "verify_svg_c_abi_gpu") &&
        checked(verify_text_ime_gpu(), "verify_text_ime_gpu") &&
        checked(verify_expressive_fx(), "verify_expressive_fx") &&
        checked(verify_hybrid_text(), "verify_hybrid_text") &&
        checked(verify_gpu_primitives(), "verify_gpu_primitives") &&
        checked(verify_cached_subtree_gpu(), "verify_cached_subtree_gpu") &&
        checked(verify_workbench_materials_gpu(), "verify_workbench_materials_gpu") &&
        checked(verify_shader_surface_gpu(), "verify_shader_surface_gpu") &&
        checked(verify_texture_regions_gpu(), "verify_texture_regions_gpu") &&
        checked(verify_mesh_gpu(), "verify_mesh_gpu") &&
        checked(verify_punch_gpu(), "verify_punch_gpu") &&
        checked(verify_beam_fade_gpu(), "verify_beam_fade_gpu") &&
        checked(verify_media_emoji_checks(), "verify_media_emoji_checks") &&
        checked(verify_sprite_recycling_gpu(), "verify_sprite_recycling_gpu") &&
        checked(verify_border_coverage(), "verify_border_coverage") &&
        checked(verify_visual_quality_gpu(), "verify_visual_quality_gpu") &&
        checked(verify_closure_gpu(), "verify_closure_gpu");
    const bool theme_wrap_ok=verify_theme_wrap_checks();
    static_assert(sizeof(Prim)==64);
    bool ok=source_ok(g_etch_quad_vs_msl,sizeof(g_etch_quad_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_quad_ps_msl,sizeof(g_etch_quad_ps_msl),"fragment ps_main_out ps_main(")
        && source_ok(g_etch_subpixel_vs_msl,sizeof(g_etch_subpixel_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_subpixel_ps_msl,sizeof(g_etch_subpixel_ps_msl),"fragment ps_main_out ps_main(")
        && source_ok(g_etch_slug_vs_msl,sizeof(g_etch_slug_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_slug_ps_msl,sizeof(g_etch_slug_ps_msl),"fragment ps_main_out ps_main(")
        && source_ok(g_etch_image_vs_msl,sizeof(g_etch_image_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_image_ps_msl,sizeof(g_etch_image_ps_msl),"fragment ps_main_out ps_main(")
        && source_ok(g_etch_fx_vs_msl,sizeof(g_etch_fx_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_fx_ps_msl,sizeof(g_etch_fx_ps_msl),"fragment ps_main_out ps_main(")
        && source_ok(g_etch_kawase_vs_msl,sizeof(g_etch_kawase_vs_msl),"vertex vs_main_out vs_main(")
        && source_ok(g_etch_kawase_ps_msl,sizeof(g_etch_kawase_ps_msl),"fragment ps_main_out ps_main(");
    const char* ui_vs[]={
        reinterpret_cast<const char*>(g_etch_quad_vs_msl),
        reinterpret_cast<const char*>(g_etch_subpixel_vs_msl),
        reinterpret_cast<const char*>(g_etch_slug_vs_msl),
        reinterpret_cast<const char*>(g_etch_image_vs_msl),
        reinterpret_cast<const char*>(g_etch_fx_vs_msl),
    };
    for(const char* vs:ui_vs) {
        ok &= std::strstr(vs,"GlobalsVS [[buffer(0)]]")!=nullptr
           && std::strstr(vs,"g_prims [[buffer(1)]]")!=nullptr
           && std::strstr(vs,"g_prim_depths [[buffer(2)]]")!=nullptr;
    }
    const char* qps=reinterpret_cast<const char*>(g_etch_quad_ps_msl);
    const char* tps=reinterpret_cast<const char*>(g_etch_subpixel_ps_msl);
    const char* sps=reinterpret_cast<const char*>(g_etch_slug_ps_msl);
    const char* ips=reinterpret_cast<const char*>(g_etch_image_ps_msl);
    const char* fps=reinterpret_cast<const char*>(g_etch_fx_ps_msl);
    const char* kps=reinterpret_cast<const char*>(g_etch_kawase_ps_msl);
    ok &= std::strstr(qps,"g_clip_shapes [[buffer(0)]]")!=nullptr
       && std::strstr(qps,"g_grad_stops [[buffer(1)]]")!=nullptr
       && std::strstr(qps,"g_mask_tex [[texture(0)]]")!=nullptr
       && std::strstr(qps,"g_mask_texSmplr [[sampler(0)]]")!=nullptr;
    ok &= std::strstr(tps,"g_clip_shapes [[buffer(0)]]")!=nullptr
       && std::strstr(tps,"g_subpixel_atlas [[texture(0)]]")!=nullptr
       && std::strstr(tps,"g_subpixel_atlasSmplr [[sampler(0)]]")!=nullptr
       && std::strstr(tps,"g_mask_tex [[texture(1)]]")!=nullptr
       && std::strstr(tps,"g_mask_texSmplr [[sampler(1)]]")!=nullptr;
    ok &= std::strstr(sps,"g_clip_shapes [[buffer(0)]]")!=nullptr
       && std::strstr(sps,"g_slug_curves [[buffer(1)]]")!=nullptr
       && std::strstr(sps,"g_slug_bands [[buffer(2)]]")!=nullptr
       && std::strstr(sps,"[[buffer(3)]]")==nullptr
       && std::strstr(sps,"g_mask_tex [[texture(0)]]")!=nullptr
       && std::strstr(sps,"g_mask_texSmplr [[sampler(0)]]")!=nullptr;
    ok &= std::strstr(ips,"g_clip_shapes [[buffer(0)]]")!=nullptr
       && std::strstr(ips,"g_mask_tex [[texture(9)]]")!=nullptr
       && std::strstr(ips,"g_mask_texSmplr [[sampler(9)]]")!=nullptr;
    for(uint32_t i=0;i<9;++i){
        char slot[80];
        std::snprintf(slot,sizeof(slot),"g_tex%u [[texture(%u)]]",i,i);
        ok &= std::strstr(ips,slot)!=nullptr;
        std::snprintf(slot,sizeof(slot),"g_tex%uSmplr [[sampler(%u)]]",i,i);
        ok &= std::strstr(ips,slot)!=nullptr;
    }
    ok &= std::strstr(fps,"g_clip_shapes [[buffer(0)]]")!=nullptr
       && std::strstr(fps,"g_mask_tex [[texture(0)]]")!=nullptr
       && std::strstr(fps,"g_mask_texSmplr [[sampler(0)]]")!=nullptr;
    ok &= std::strstr(kps,"KawaseFS [[buffer(0)]]")!=nullptr
       && std::strstr(kps,"g_src_tex [[texture(0)]]")!=nullptr
       && std::strstr(kps,"g_src_texSmplr [[sampler(0)]]")!=nullptr;
    checked(ok, "Metal shader bindings");
    Context* bad=create_context({.headless=true,.gpu_driver="nonexistent_driver_xyz"});
    if(!bad)return false;
    const char* forced_driver = SDL_GetHint(SDL_HINT_GPU_DRIVER);
    if (forced_driver && *forced_driver)
        ok &= checked(gpu_device(bad) && std::strcmp(gpu_driver_name(bad),forced_driver)==0, "SDL driver override");
    else {
        ok &= checked(gpu_device(bad)==nullptr && gpu_status(bad)==GpuStatus::Failed && !*gpu_driver_name(bad), "invalid GPU driver rejection");
        ok &= checked(!retry_gpu_initialization(bad), "retry invalid driver");
        begin_frame(bad,{.viewport_w=64,.viewport_h=64});
        ok &= checked(!retry_gpu_initialization(bad,""), "reject retry during frame");
        end_frame(bad);
        ok &= checked(retry_gpu_initialization(bad,"") && gpu_status(bad)==GpuStatus::Ready &&
                      *gpu_driver_name(bad) && !retry_gpu_initialization(bad), "recover failed device initialization");
    }
    destroy_context(bad);set_current_context(nullptr);
    Context* c=create_context({.headless=true});if(!c)return false;
    ok &= checked(gpu_device(c)!=nullptr && gpu_status(c)==GpuStatus::Ready && *gpu_driver_name(c), "default GPU device");
    for(uint32_t i=0;i<4;++i){begin_frame(c,{.viewport_w=320,.viewport_h=200});button({.id=id("gpu"),.label=str_lit("GPU")});end_frame(c);}
    ok &= checked(frame_stats(c).idle_sleeping, "idle redraw budget") &&
        checked(render_headless_png(c,320,200,"etch_ctest_gpu.png"), "headless PNG") &&
        checked(frame_stats(c).draw_call_count>0 && frame_stats(c).draw_call_count<=8, "draw-call budget");
    ok &= media_ok && theme_wrap_ok;
    std::remove("etch_ctest_gpu.png");destroy_context(c);set_current_context(nullptr);
    ok &= checked(verify_consumer_ui_gpu(), "consumer UI GPU");
    ok &= checked(verify_elastic_restraint_gpu(), "elastic restraint GPU");
    Context* vk=create_context({.headless=true,.gpu_driver="vulkan"});
    if(!vk)return false;
    if(SDL_GPUDevice* vdev=gpu_device(vk);vdev!=nullptr) {
        const char* hint=SDL_GetHint(SDL_HINT_GPU_DRIVER);
        ok &= checked(std::strcmp(SDL_GetGPUDeviceDriver(vdev),hint && *hint ? hint : "vulkan")==0, "explicit Vulkan driver");
    }
    destroy_context(vk);set_current_context(nullptr);
    return ok;
}
namespace etch { bool verify_ime_clauses() noexcept; }
int main(int argc,char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--suite=ime_clauses") == 0) {
        ensure_test_video();
        return finish_tests(etch::verify_ime_clauses() ? 0 : 1);
    }
    if (argc == 2 && std::strcmp(argv[1], "--suite=os_drag_source") == 0)
        return os_drag_source_without_window() ? 0 : 1;
    if (argc == 2 && std::strcmp(argv[1], "--suite=mobile_interactions") == 0)
        return finish_tests(verify_mobile_interactions() ? 0 : 1);
    if (argc == 2 && std::strcmp(argv[1], "--suite=mobile_core") == 0) {
        const bool headless = verify_mobile_headless();
        ensure_test_video();
        return finish_tests(headless && verify_mobile_window() && etch::verify_mobile_trim_and_slug_gpu() ? 0 : 1);
    }
    if(argc==2 && std::strcmp(argv[1],"--suite=hidden_window_stress")==0) { ensure_test_video(); return finish_tests(etch::verify_hidden_window_stress() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=command_chords")==0) { ensure_test_video(); return finish_tests(verify_command_chord_ownership() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=stroke_icons_spans")==0) return finish_tests(stroke_icons_spans_regression() ? 0 : 1);
    if(argc==2 && std::strcmp(argv[1],"--suite=svg_c_abi")==0) { ensure_test_video(); return finish_tests(verify_svg_c_abi_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=text_ime")==0) { ensure_test_video(); return finish_tests(verify_text_ime_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=mesh_grad")==0) { ensure_test_video(); return finish_tests(verify_mesh_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=punch_hole")==0) { ensure_test_video(); return finish_tests(verify_punch_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=workbench_materials")==0) { ensure_test_video(); return finish_tests(verify_workbench_materials_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=snap_sheet")==0) return finish_tests(verify_snap_sheet() ? 0 : 1);
    if(argc==2 && std::strcmp(argv[1],"--suite=shader_surface")==0) { ensure_test_video(); return finish_tests(verify_shader_surface_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=beam_fade")==0) { ensure_test_video(); return finish_tests(verify_beam_fade_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=texture_regions")==0) { ensure_test_video(); return finish_tests(verify_texture_regions_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=motion_layers_presence")==0) return finish_tests(verify_motion_checks() ? 0 : 1);
    if(argc==2 && std::strcmp(argv[1],"--suite=closure_gpu")==0) { ensure_test_video(); return finish_tests(verify_closure_gpu() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=gpu_primitives")==0) { ensure_test_video(); return finish_tests(verify_gpu_primitives() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=layout_core")==0) { ensure_test_video(); return finish_tests((verify_layout_core_cpu() && verify_cached_subtree_gpu()) ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=craft_upgrades")==0) { ensure_test_video(); return finish_tests(verify_craft_upgrades() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=expressive_fx")==0) { ensure_test_video(); return finish_tests(verify_expressive_fx() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=hybrid_text")==0) { ensure_test_video(); return finish_tests(verify_hybrid_text() ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=elastic_restraint")==0) { ensure_test_video(); return finish_tests((verify_elastic_restraint_cpu() && verify_elastic_restraint_gpu()) ? 0 : 1); }
    if(argc==2 && std::strcmp(argv[1],"--suite=i18n")==0) return finish_tests(verify_i18n_checks() ? 0 : 1);
    if(argc==2 && std::strcmp(argv[1],"--suite=property_invariants")==0) return finish_tests(verify_property_invariants() ? 0 : 1);
    if (argc==2 && std::strcmp(argv[1],"--suite=media")==0) { ensure_test_video(); return finish_tests(media_checks::run()?0:1); }
    const char* names[]={"arena_and_elasticity","unicode_bidi_grapheme","layout_clay_flex_grid","fenwick_virtual_list_1m","widgets_and_dockspace","text_buffer_and_code_editor","a11y_semantic_tree","headless_gpu_invariants"};
    const char* selected=argc==2 && std::strncmp(argv[1],"--suite=",8)==0?argv[1]+8:nullptr;
    if(argc>1 && !selected) { return 2; } bool found=false,ok=true;
    for(uint32_t i=0;i<8;++i)if(!selected || std::strcmp(selected,names[i])==0){found=true;bool pass=false;
        switch(i){case 0:pass=arena_suite();break;case 1:pass=unicode_suite();break;case 2:pass=perceptual_color_checks::verify() && layout_suite() && verify_layout_core_cpu() && verify_consumer_ui_cpu() && verify_desktop_precision() && verify_visual_quality_cpu() && verify_workbench_checks() && verify_closure_controls() && verify_elastic_restraint_cpu();break;case 3:pass=list_suite();break;case 4:ensure_test_video();pass=verify_desktop_checks(nullptr) && verify_craft_upgrades();break;case 5:pass=verify_editor_checks(nullptr);break;case 6:ensure_test_video();pass=verify_a11y_checks(nullptr) && verify_os_window_a11y_checks();break;case 7:pass=gpu_suite();break;}
        std::printf("%s: %s\n",names[i],pass?"PASS":"FAIL");ok &= pass;
    }return finish_tests(!found?2:ok?0:1);
}
