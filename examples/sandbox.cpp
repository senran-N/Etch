// Etch sandbox & "--headless" verification harness.
// Strictly follows Orthodox C++20 (zero exceptions, RTTI, virtual trees, or hot-path heap containers).

#include "etch/etch.h"
#include "etch_testing.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "checks_desktop.h"
#include "checks_editor.h"
#include "checks_a11y.h"
#include "checks_media_emoji.h"
#include "checks_theme_wrap.h"

namespace {

bool check_v15_window_ui() noexcept {
    etch::Context* previous = etch::current_context();
    etch::Context* ctx = etch::create_context({.headless = true});
    if (!ctx) return false;
    bool ok = true;
    const uint32_t target = etch::id("v15_target");
    const uint32_t plain = etch::id("v15_plain");
    const uint32_t background = etch::id("v15_background");
    const uint32_t first = etch::id("v15_modal_first");
    const uint32_t second = etch::id("v15_modal_second");
    bool blur = false;
    const uint32_t scroll_id = etch::id("v15_scroll");
    const uint32_t scope = etch::id("v15_modal");
    const auto build = [&](bool overlay, bool modal) noexcept {
        etch::begin_box({.axis = etch::Axis::Col, .width = etch::Sizing::grow(), .height = etch::Sizing::grow(), .background = etch::Color::rgb_hex(0x0E1014)});
        etch::box({.id = background, .width = etch::Sizing::fixed(120), .height = etch::Sizing::fixed(30), .focusable = true});
        etch::box({.id = target, .width = etch::Sizing::fixed(200), .height = etch::Sizing::fixed(100), .background = etch::Color::rgb_hex(0x1E293B), .backdrop_blur = blur ? 8.0f : 0.0f});
        etch::begin_box({.id = scroll_id, .width = etch::Sizing::fixed(200), .height = etch::Sizing::fixed(70), .scroll_y = true});
        etch::box({.width = etch::Sizing::fixed(180), .height = etch::Sizing::fixed(500)});
        etch::end_box();
        etch::box({.id = plain, .width = etch::Sizing::fixed(200), .height = etch::Sizing::fixed(30)});
        if (overlay) etch::box({.width = etch::Sizing::fixed(200), .height = etch::Sizing::fixed(240),
            .background = etch::Color::rgb_hex(0x334155), .attach_to = etch::AttachTo::Root, .anchor_parent = etch::Anchor::TopLeft, .z_index = 20});
        if (modal) {
            etch::begin_focus_scope(scope);
            etch::box({.id = first, .width = etch::Sizing::fixed(100), .height = etch::Sizing::fixed(30), .focusable = true});
            etch::box({.id = second, .width = etch::Sizing::fixed(100), .height = etch::Sizing::fixed(30), .focusable = true});
            etch::end_focus_scope();
        }
        etch::end_box();
    };
    const auto step = [&](bool overlay, bool modal, uint32_t key = 0, uint16_t mods = 0) noexcept {
        etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .key_mods = mods, .key_pressed_code = key});
        build(overlay, modal); etch::end_frame(ctx);
    };
    step(false, false);
    const etch::Vec2 plain_pos = {20, 210};
    etch::inject_drop_file(ctx, etch::str_lit("stale.svg"));
    etch::inject_drop_text(ctx, etch::str_lit("stale text"));
    etch::inject_os_drop_begin(ctx, plain_pos);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= etch::os_drag_hovering(plain) && etch::dropped_files().empty() && etch::dropped_texts().empty();
    build(false, false); etch::end_frame(ctx);
    const etch::Vec2 pos = {20, 60};
    etch::inject_os_drop_begin(ctx, pos);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= etch::is_os_dragging() && etch::os_drag_hovering(target);
    build(false, false); etch::end_frame(ctx);
    if (!ok) std::fprintf(stderr, "window/drop live hover failed\n");
    step(true, false);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= !etch::os_drag_hovering(target);
    etch::inject_os_drop_move(ctx, plain_pos);
    ok &= !etch::os_drag_hovering(plain);
    etch::inject_os_drop_move(ctx, pos);
    build(false, false); etch::end_frame(ctx);
    if (!ok) std::fprintf(stderr, "window/drop occlusion failed\n");
    // Complete arrives before building, exactly as in an SDL polling drain.
    char path[] = "C:/assets/input.svg";
    etch::inject_drop_file(ctx, etch::str_cstr(path));
    etch::inject_drop_text(ctx, etch::str_lit("External note"));
    path[0] = 'X';
    step(false, false);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= etch::os_drag_hovering(target) && etch::dropped_files().empty() && etch::dropped_texts().empty();
    build(false, false); etch::end_frame(ctx);
    etch::inject_os_drop_complete(ctx, pos);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    const auto files = etch::dropped_files_on(target);
    ok &= !etch::is_os_dragging() && files.size() == 1 && files[0].chars[0] == 'C' && etch::dropped_texts_on(target).size() == 1;
    build(false, false); etch::end_frame(ctx);
    if (!ok) std::fprintf(stderr, "window/drop delivery failed\n");
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= etch::dropped_files().empty() && etch::dropped_texts().empty();
    etch::request_focus(background);
    etch::begin_focus_scope(scope);
    etch::box({.id = first, .width = etch::Sizing::fixed(100), .height = etch::Sizing::fixed(30), .focusable = true});
    ok &= etch::focused(first); // synchronous Frame-0 reconciliation
    etch::end_focus_scope();
    etch::end_frame(ctx);
    if (!ok) std::fprintf(stderr, "window/drop frame0 focus failed\n");
    step(false, true);
    step(false, true, SDLK_TAB);
    ok &= etch::focused(second) && etch::keyboard_focus_visible(second);
    step(false, true, SDLK_TAB);
    ok &= etch::focused(first);
    step(false, true, SDLK_TAB, etch::Mod_Shift);
    ok &= etch::focused(second);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .key_mods = etch::Mod_Ctrl, .key_pressed_code = SDLK_K});
    ok &= !etch::shortcut(etch::Mod_Ctrl, SDLK_K, true);
    build(false, true); etch::end_frame(ctx);
    step(false, false);
    ok &= etch::focused(background);
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .pointer_pos = {10,10}, .pointer_down = true});
    ok &= !etch::keyboard_focus_visible();
    build(false, false); etch::end_frame(ctx);
    etch::inject_drop_file(ctx, etch::str_lit("direct.svg"));
    etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
    ok &= etch::dropped_files().size() == 1;
    build(false, false); etch::end_frame(ctx);
    const etch::SystemTheme theme = etch::system_theme();
    ok &= theme == etch::SystemTheme::Unknown ? etch::system_dark_mode(true) && !etch::system_dark_mode(false) :
        etch::system_dark_mode(true) == etch::system_dark_mode(false) && etch::system_dark_mode() == (theme == etch::SystemTheme::Dark);
    if (!ok) std::fprintf(stderr, "window/drop focus and theme failed\n");
    // A modal text input must keep its IME preedit when pointer focus is rejected.
    const uint32_t modal_input = etch::id("modal_ime_input");
    char modal_text[32] = {};
    const auto ime_step = [&](etch::Vec2 pointer, bool down) noexcept {
        etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300, .pointer_pos = pointer, .pointer_down = down});
        etch::begin_box({.axis = etch::Axis::Col, .width = etch::Sizing::grow(), .height = etch::Sizing::grow()});
        etch::box({.id = background, .width = etch::Sizing::fixed(120), .height = etch::Sizing::fixed(30), .focusable = true});
        etch::begin_focus_scope(scope, true);
        const etch::TextInputResult result = etch::text_input({.id = modal_input, .buffer = modal_text,
            .capacity = sizeof(modal_text), .width = etch::Sizing::fixed(200)});
        etch::end_focus_scope();
        etch::end_box();
        etch::end_frame(ctx);
        return etch::focused(modal_input) && result.composing;
    };
    ime_step({-1, -1}, false);
    SDL_Event editing = {};
    editing.type = SDL_EVENT_TEXT_EDITING;
    editing.edit.text = "ni";
    editing.edit.start = 2;
    etch::process_event(ctx, editing);
    bool modal_ime_ok = ime_step({-1, -1}, false);
    modal_ime_ok &= ime_step({300, 250}, true); // Non-focusable space.
    modal_ime_ok &= ime_step({300, 250}, false);
    modal_ime_ok &= ime_step({10, 10}, true); // Focusable background outside the modal.
    modal_ime_ok &= ime_step({10, 10}, false);
    ok &= modal_ime_ok;
    if (!modal_ime_ok) std::fprintf(stderr, "Headless assert [15] failed: rejected modal focus dropped IME preedit\n");
    SDL_Window* a = SDL_CreateWindow("Etch Window A", 400, 300, SDL_WINDOW_HIDDEN);
    SDL_Window* b = SDL_CreateWindow("Etch Window B", 500, 350, SDL_WINDOW_HIDDEN);
    ok &= a && b;
    if (a && b) {
        for (SDL_Window* win : {a,b}) {
            etch::begin_window_frame(ctx, win, 0.016f); build(false, false); etch::end_window_frame(ctx);
        }
        SDL_Event ev = {}; ev.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        ev.button.windowID = SDL_GetWindowID(a); ev.button.button = SDL_BUTTON_LEFT; ev.button.x = 10; ev.button.y = 10;
        etch::process_event(ctx, ev);
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        ok &= etch::active(background);
        ev.button.windowID = SDL_GetWindowID(b); etch::process_event(ctx, ev);
        etch::begin_window_frame(ctx, b, 0.016f); build(false, false); etch::end_window_frame(ctx);
        ev.type = SDL_EVENT_MOUSE_BUTTON_UP; etch::process_event(ctx, ev);
        etch::begin_window_frame(ctx, b, 0.016f);
        ok &= etch::clicked(background); build(false, false); etch::end_window_frame(ctx);
        etch::begin_window_frame(ctx, a, 0.016f);
        ok &= etch::active(background); build(false, false); etch::end_window_frame(ctx);
        if (!ok) std::fprintf(stderr, "window/drop dual input failed\n");
        ev.type = SDL_EVENT_MOUSE_MOTION; ev.motion.windowID = SDL_GetWindowID(a);
        ev.motion.x = 40; ev.motion.y = 15; etch::process_event(ctx, ev);
        etch::begin_window_frame(ctx, a, 0.016f);
        ok &= etch::dragging(background); build(false, false); etch::end_window_frame(ctx);
        ev = {}; ev.type = SDL_EVENT_MOUSE_BUTTON_UP; ev.button.button = SDL_BUTTON_LEFT;
        ev.button.x = 40; ev.button.y = 15; ev.button.windowID = SDL_GetWindowID(a); etch::process_event(ctx, ev);
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        // Momentum advances only when its owning window builds.
        SDL_Event wheel = {}; wheel.type = SDL_EVENT_MOUSE_WHEEL; wheel.wheel.windowID = SDL_GetWindowID(a);
        wheel.wheel.y = -3;
        const float input_scale = SDL_GetWindowDisplayScale(a) / SDL_GetWindowPixelDensity(a);
        wheel.wheel.mouse_x = 20 * input_scale; wheel.wheel.mouse_y = 160 * input_scale;
        etch::process_event(ctx, wheel);
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        const float scroll_a = etch::scroll_offset(scroll_id).y;
        etch::begin_window_frame(ctx, b, 0.016f); build(false, false); etch::end_window_frame(ctx);
        ok &= etch::scroll_offset(scroll_id).y == 0;
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        if (etch::scroll_offset(scroll_id).y == scroll_a) {
            const etch::Rect bounds = etch::element_bounds(scroll_id);
            std::fprintf(stderr, "window/drop scroll: before=%.2f after=%.2f rect=%.1f,%.1f,%.1f,%.1f pointer=%.1f,%.1f\n", scroll_a, etch::scroll_offset(scroll_id).y, bounds.x,bounds.y,bounds.w,bounds.h,etch::pointer_pos().x,etch::pointer_pos().y);
        }
        ok &= etch::scroll_offset(scroll_id).y != scroll_a;
        if (!ok) std::fprintf(stderr, "window/drop scroll inertia failed\n");
        // Alternate window layouts with independent blur state.
        blur = true;
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        etch::begin_window_frame(ctx, b, 0.016f); build(false, false); etch::end_window_frame(ctx);
        etch::begin_window_frame(ctx, a, 0.016f); build(false, false); etch::end_window_frame(ctx);
        ok &= etch::frame_stats(ctx).blur_pass_count > 0;
        if (!ok) std::fprintf(stderr, "window/drop blur failed\n");
        blur = false;
        etch::set_window_chrome({.enabled = true, .resizable = true}, a);
        etch::set_window_chrome({.enabled = false}, b);
        ok &= etch::evaluate_window_hit(ctx, {1,1}, a) == etch::WindowHit::ResizeTopLeft;
        ok &= etch::evaluate_window_hit(ctx, {1,1}, b) == etch::WindowHit::Normal;
        SDL_Event drop = {}; drop.type = SDL_EVENT_DROP_BEGIN; drop.drop.windowID = SDL_GetWindowID(b);
        drop.drop.x = pos.x; drop.drop.y = pos.y; etch::process_event(ctx, drop);
        drop.type = SDL_EVENT_DROP_POSITION; etch::process_event(ctx, drop);
        char external[] = "Window B";
        drop.type = SDL_EVENT_DROP_TEXT; drop.drop.data = external; etch::process_event(ctx, drop);
        external[0] = 'X';
        etch::begin_window_frame(ctx, b, 0.016f);
        ok &= etch::os_drag_hovering(target) && etch::dropped_texts().empty();
        build(false, false); etch::end_window_frame(ctx);
        drop.type = SDL_EVENT_DROP_COMPLETE; drop.drop.data = nullptr; etch::process_event(ctx, drop);
        etch::release_window(ctx, a);
        ok &= etch::claimed_window_count(ctx) == 1;
        etch::begin_window_frame(ctx, b, 0.016f);
        const auto delivered = etch::dropped_texts_on(target);
        ok &= delivered.size() == 1 && delivered[0].chars[0] == 'W';
        build(false, false); etch::end_window_frame(ctx);
        if (!ok) std::fprintf(stderr, "window/drop release failed\n");
        etch::release_window(ctx, b);
        ok &= etch::claimed_window_count(ctx) == 0;
    }
    if (!a || !b) std::fprintf(stderr, "window/drop hidden windows: %s\n", SDL_GetError());
    if (a && b) {
        // Keep A's layout open across window claim/release and destruction of B.
        etch::Context* other = etch::create_context({.window = b, .headless = true});
        ok &= other != nullptr;
        if (other) {
            const uint32_t probe = etch::id("cross_context_probe");
            etch::begin_frame(ctx, {.viewport_w = 400, .viewport_h = 300});
            etch::begin_box({.width = etch::Sizing::fixed(80), .height = etch::Sizing::fixed(60)});
            ok &= etch::render_window(other, {}, a) != etch::WindowRenderResult::Failed;
            ok &= etch::current_context() == ctx;
            etch::release_window(other, a);
            ok &= etch::claimed_window_count(other) == 1;
            ok &= etch::current_context() == ctx;
            etch::destroy_context(other); // B still owns b, so this also releases its window.
            const bool preserved = etch::current_context() == ctx;
            ok &= preserved;
            if (!preserved) etch::set_current_context(ctx); // Finish A safely on regression failure.
            etch::box({.id = probe, .width = etch::Sizing::fixed(30), .height = etch::Sizing::fixed(20),
                .background = etch::Color::rgb_hex(0x334155)});
            etch::end_box();
            etch::end_frame(ctx);
            const etch::Rect bounds = etch::element_bounds(probe);
            ok &= bounds.w == 30 && bounds.h == 20 && etch::frame_stats(ctx).prim_count > 0;
            if (!ok) std::fprintf(stderr, "window/drop cross-context layout lifetime failed\n");
        }
    }
    if (a) SDL_DestroyWindow(a);
    if (b) SDL_DestroyWindow(b);
    etch::destroy_context(ctx);
    etch::set_current_context(previous);
    if (!ok) std::fprintf(stderr, "Window/drop/focus/theme assertions failed\n");
    return ok;
}


inline constexpr uint32_t kOscWidth = 512u;
inline constexpr uint32_t kOscHeight = 256u;

struct AppState {
    etch::Context*        ctx = nullptr;
    SDL_Window*           window = nullptr;
    SDL_GPUTexture*       osc_tex = nullptr;
    uint16_t              ico_spark = etch::kInvalidIcon;
    uint16_t              ico_arc_bolt = etch::kInvalidIcon;
    uint16_t              ico_gear = etch::kInvalidIcon;
    uint32_t              click_count = 0u;
    uint32_t              rich_link_clicks = 0u;
    uint32_t              selected_preset = 0u;
    uint32_t              submit_count = 0u;
    bool                  toggle_on = false;
    bool                  popover_open = false;
    float                 last_toggle_t = 0.0f;
    char                  single_buf[256] = "Etch 纯血 GPU";
    char                  multi_buf[512] = "Line 1: 零拷贝 SDF 合批\nLine 2: Ctrl+C/V · 纯血 GPU 多行选区";
    etch::TextInputResult single_res = {};
    etch::TextInputResult multi_res = {};
    bool                  running = true;
    bool                  rendering = false;
};

void init_sandbox_icons(AppState* app) noexcept {
    if (!app || !app->ctx) {
        return;
    }
    app->ico_spark = etch::register_svg_icon(
        app->ctx,
        etch::str_lit("M13 2L4.5 13.5H11L9.5 22L19.5 10.5H13Z"),
        {0.0f, 0.0f, 24.0f, 24.0f});
    app->ico_arc_bolt = etch::register_svg_icon(
        app->ctx,
        etch::str_lit("M4 16A8 8 0 1 1 20 16H17A5 5 0 1 0 7 16Z M12 8L15 15L9 15Z"),
        {0.0f, 0.0f, 24.0f, 24.0f});
    app->ico_gear = etch::register_svg_icon(
        app->ctx,
        etch::str_lit("M12 2A10 10 0 1 1 2 12A10 10 0 0 1 12 2Z M12 6A6 6 0 1 0 18 12A6 6 0 0 0 12 6Z"),
        {0.0f, 0.0f, 24.0f, 24.0f});
}

constexpr float clamp_f(float x, float lo, float hi) noexcept {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

inline uint8_t clamp_u8(float x) noexcept {
    if (x <= 0.0f) return 0u;
    if (x >= 255.0f) return 255u;
    return static_cast<uint8_t>(x + 0.5f);
}

inline float smooth_line_cov(float dist_px, float half_thickness) noexcept {
    const float edge = half_thickness + 0.90f;
    if (dist_px >= edge) return 0.0f;
    if (dist_px <= half_thickness - 0.90f) return 1.0f;
    const float t = (edge - dist_px) / 1.80f;
    return t * t * (3.0f - 2.0f * t);
}

SDL_GPUTexture* create_oscilloscope_texture(etch::Context* ctx) noexcept {
    const uint32_t byte_size = kOscWidth * kOscHeight * 4u;
    uint8_t* dst = static_cast<uint8_t*>(std::malloc(byte_size));
    if (!dst) {
        return nullptr;
    }

    constexpr float kTwoPi = 6.2831853f;
    constexpr float kOmega = kTwoPi * 2.0f;
    for (uint32_t py = 0u; py < kOscHeight; ++py) {
        const float fy = static_cast<float>(py);
        const float v = (fy + 0.5f) / static_cast<float>(kOscHeight);
        for (uint32_t px = 0u; px < kOscWidth; ++px) {
            const float fx = static_cast<float>(px);
            const float u = (fx + 0.5f) / static_cast<float>(kOscWidth);

            // Matte carbon instrument backdrop with subtle radial depth
            const float cx = u - 0.5f;
            const float cy = v - 0.5f;
            const float falloff = 1.0f - std::sqrt(cx * cx + cy * cy) * 0.95f;
            const float bg_scale = (falloff > 0.0f) ? falloff : 0.0f;
            float r = 12.0f + 5.0f * bg_scale;
            float g = 12.0f + 5.0f * bg_scale;
            float b = 14.0f + 6.0f * bg_scale;

            // Fine neutral instrument reticle grid
            const bool major_x = (px % 64u) == 0u;
            const bool major_y = (py % 64u) == 0u;
            const bool minor_x = (px % 16u) == 0u;
            const bool minor_y = (py % 16u) == 0u;
            if (major_x || major_y) {
                r += 16.0f;
                g += 16.0f;
                b += 19.0f;
            } else if (minor_x || minor_y) {
                r += 6.0f;
                g += 6.0f;
                b += 8.0f;
            }

            if ((py == kOscHeight / 2u && (px % 4u) < 2u) || (px == kOscWidth / 2u && (py % 4u) < 2u)) {
                r += 18.0f;
                g += 18.0f;
                b += 22.0f;
            }

            // Dual Euclidean-distance anti-aliased harmonic traces (restrained cobalt + muted sand)
            const float phase = u * kOmega;
            const float env1 = std::exp(-cx * cx * 2.8f);
            const float wave1 = 0.28f * std::sin(phase) + 0.09f * std::sin(phase * 3.0f + 0.6f);
            const float dwave1 = (0.28f * kOmega * std::cos(phase) + 0.27f * kOmega * std::cos(phase * 3.0f + 0.6f)) * env1
                               - wave1 * env1 * (5.6f * cx);
            const float y1_px = (0.50f - wave1 * env1) * static_cast<float>(kOscHeight);
            const float slope1 = -dwave1 * (static_cast<float>(kOscHeight) / static_cast<float>(kOscWidth));
            const float dist1 = std::fabs(fy - y1_px) / std::sqrt(1.0f + slope1 * slope1);

            const float env2 = std::exp(-cx * cx * 2.2f);
            const float wave2 = 0.22f * std::cos(phase * 1.5f - 0.5f) - 0.08f * std::sin(phase * 4.0f);
            const float dwave2 = (-0.33f * kOmega * std::sin(phase * 1.5f - 0.5f) - 0.32f * kOmega * std::cos(phase * 4.0f)) * env2
                               - wave2 * env2 * (4.4f * cx);
            const float y2_px = (0.50f - wave2 * env2) * static_cast<float>(kOscHeight);
            const float slope2 = -dwave2 * (static_cast<float>(kOscHeight) / static_cast<float>(kOscWidth));
            const float dist2 = std::fabs(fy - y2_px) / std::sqrt(1.0f + slope2 * slope2);

            // Subtle calibrated phosphor sheen + razor-crisp trace core
            const float sheen2 = std::exp(-dist2 * 0.38f) * 0.14f;
            const float line2 = smooth_line_cov(dist2, 1.05f);
            r = r * (1.0f - line2) + 206.0f * line2 + 185.0f * sheen2;
            g = g * (1.0f - line2) + 162.0f * line2 + 145.0f * sheen2;
            b = b * (1.0f - line2) + 112.0f * line2 + 96.0f * sheen2;

            const float sheen1 = std::exp(-dist1 * 0.34f) * 0.18f;
            const float line1 = smooth_line_cov(dist1, 1.25f);
            r = r * (1.0f - line1) + 122.0f * line1 + 96.0f * sheen1;
            g = g * (1.0f - line1) + 162.0f * line1 + 138.0f * sheen1;
            b = b * (1.0f - line1) + 247.0f * line1 + 235.0f * sheen1;

            uint8_t* out = dst + (size_t(py) * kOscWidth + px) * 4u;
            out[0] = clamp_u8(r);
            out[1] = clamp_u8(g);
            out[2] = clamp_u8(b);
            out[3] = 255u;
        }
    }

    const etch::LoadedTexture loaded = etch::create_texture_rgba(ctx, etch::TextureDesc{
        .rgba_pixels = dst,
        .width = kOscWidth,
        .height = kOscHeight,
        .row_pitch_bytes = kOscWidth * 4u,
        .srgb = true,
        .debug_name = "oscilloscope_tex",
    });
    std::free(dst);
    return loaded.texture;
}

void build_sandbox_ui(AppState* app, const etch::FrameStats& prev_stats) noexcept {
    using namespace etch;
    if (!app) {
        return;
    }

    const Theme& th = theme(app->ctx);
    const Color panel_bg     = th.bg_surface;
    const Color panel_border = th.border_subtle;
    const Color sub_surface  = th.bg_input;
    const Color text_primary = th.text_primary;
    const Color text_muted   = th.text_muted;
    const Color status_ok    = Color::rgb_hex(0x4CB782);
    const Color status_amber = Color::rgb_hex(0xD4A054);

    const uint32_t single_id      = id("input_single");
    const uint32_t multi_id       = id("input_multi");
    const uint32_t btn_accent_id  = id("btn_accent");
    const uint32_t btn_toggle_id  = id("btn_toggle");
    const uint32_t btn_popover_id = id("btn_popover");
    const uint32_t scroll_id      = id("scroll_list");

    const bool accent_hov   = hovered(btn_accent_id);
    const bool accent_focus = focused(btn_accent_id);
    const bool toggle_hov   = hovered(btn_toggle_id);
    const bool toggle_focus = focused(btn_toggle_id);
    const bool pop_hov      = hovered(btn_popover_id);
    const bool pop_focus    = focused(btn_popover_id);

    if (accent_hov || toggle_hov || pop_hov) {
        set_cursor(Cursor::Hand);
    }

    if (clicked(btn_accent_id)) {
        ++app->click_count;
    }
    if (clicked(btn_toggle_id)) {
        app->toggle_on = !app->toggle_on;
    }
    if (clicked(btn_popover_id)) {
        app->popover_open = !app->popover_open;
    }
    if (app->popover_open && should_close_popover(id("popover_menu"), btn_popover_id)) {
        app->popover_open = false;
    }

    const SpringSpec preset_spec = (app->selected_preset == 1u)
        ? SpringSpec{ .response = 0.28f, .damping_ratio = 0.62f }
        : ((app->selected_preset == 2u)
            ? SpringSpec{ .response = 0.14f, .damping_ratio = 1.00f }
            : SpringSpec{ .response = 0.22f, .damping_ratio = 0.72f });

    const float accent_ring_t = spring(id("sp_accent_ring"), (accent_hov || accent_focus) ? 1.0f : 0.0f, { .response = 0.14f, .damping_ratio = 1.0f });
    const float toggle_t = spring(id("sp_toggle"), app->toggle_on ? 1.0f : 0.0f, preset_spec);
    app->last_toggle_t = toggle_t;

    const Vec2 cur_scroll = scroll_offset(scroll_id);

    // Root specimen canvas (pure neutral obsidian)
    ETCH_BOX({
        .id = id("root"),
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .padding = Padding::all(18.0f),
        .gap = 14.0f,
        .background = th.bg_canvas,
    }) {
        // 1. Clean Editorial Header Strip (zero rainbow pills)
        ETCH_BOX({
            .id = id("header"),
            .axis = Axis::Row,
            .width = Sizing::grow(),
            .height = Sizing::fixed(44.0f),
            .padding = Padding::xy(14.0f, 0.0f),
            .gap = 12.0f,
            .align_y = AlignY::Center,
            .background = panel_bg,
            .border_color = panel_border,
            .border_width = 1.0f,
            .radius = Corners::all(th.radius_panel_px),
            .elevation = Elevation::Sm,
        }) {
            ETCH_BOX({
                .width = Sizing::fixed(20.0f),
                .height = Sizing::fixed(20.0f),
                .align_x = AlignX::Center,
                .align_y = AlignY::Center,
                .background = th.bg_elevated,
                .border_color = th.border_control,
                .border_width = 1.0f,
                .radius = Corners::all(4.0f),
            }) {
                box({
                    .width = Sizing::fixed(6.0f),
                    .height = Sizing::fixed(6.0f),
                    .background = th.accent,
                    .radius = Corners::all(1.5f),
                });
            }

            text("Etch Specimen", {
                .color = text_primary,
                .font_size_px = 14.0f,
                .font_id = kFontBold,
                .wrap = false,
            });
            box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(14.0f), .background = panel_border});
            text("Controls, Typography & GPU Vectors", {
                .color = text_muted,
                .font_size_px = 12.0f,
                .wrap = false,
            });

            ETCH_BOX({ .width = Sizing::grow() }) {}

            char hdr_stat[96] = {};
            const char* sleep_tag = needs_redraw(app->ctx) ? "ACTIVE" : "IDLE 0%";
            std::snprintf(
                hdr_stat,
                sizeof(hdr_stat),
                "%u DC  ·  %s  ·  v" ETCH_VERSION_STRING,
                prev_stats.draw_call_count > 0u ? prev_stats.draw_call_count : 1u,
                sleep_tag);
            ETCH_BOX({
                .axis = Axis::Row,
                .gap = 7.0f,
                .align_y = AlignY::Center,
            }) {
                box({
                    .width = Sizing::fixed(6.0f),
                    .height = Sizing::fixed(6.0f),
                    .background = needs_redraw(app->ctx) ? th.accent : status_ok,
                    .radius = Corners::all(3.0f),
                });
                text(hdr_stat, {
                    .color = text_muted,
                    .font_size_px = 11.5f,
                    .font_id = kFontMono,
                    .wrap = false,
                    .opentype_flags = OpenTypeFlag_TabularNums,
                });
            }
        }

        // 2. Main 2-column Specimen Grid
        ETCH_BOX({
            .id = id("main_columns"),
            .axis = Axis::Row,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .gap = 14.0f,
        }) {
            // Left column: Input / Motion Card + Inertial Scroll Viewport
            ETCH_BOX({
                .id = id("left_col"),
                .axis = Axis::Col,
                .width = Sizing::grow(),
                .height = Sizing::grow(),
                .gap = 14.0f,
            }) {
                // Card 1: Text Core, IME, Springs & Floating Popover
                ETCH_BOX({
                    .id = id("card_controls"),
                    .axis = Axis::Col,
                    .width = Sizing::grow(),
                    .height = Sizing::fit(),
                    .padding = Padding::xy(16.0f, 14.0f),
                    .gap = 10.0f,
                    .background = panel_bg,
                    .border_color = panel_border,
                    .border_width = 1.0f,
                    .radius = Corners::all(th.radius_panel_px),
                    .top_rim_alpha = 0.10f,
                    .elevation = Elevation::Sm,
                }) {
                    ETCH_BOX({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center}) {
                        text("Text Input, IME & Analytic Springs", {
                            .color = text_primary,
                            .font_size_px = 13.0f,
                            .font_id = kFontBold,
                            .wrap = false,
                        });
                        ETCH_BOX({.width = Sizing::grow()}) {}
                        text("UTF-8  ·  Clipboard  ·  Focus Ring", {
                            .color = text_muted,
                            .font_size_px = 10.5f,
                            .font_id = kFontMono,
                            .wrap = false,
                        });
                    }

                    // Row 1: Single-line UTF-8 + IME input and status readout
                    ETCH_BOX({
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .height = Sizing::fit(),
                        .gap = 8.0f,
                        .align_y = AlignY::Center,
                    }) {
                        app->single_res = text_input({
                            .id = single_id,
                            .buffer = app->single_buf,
                            .capacity = static_cast<uint32_t>(sizeof(app->single_buf)),
                            .placeholder = "UTF-8 / CJK IME input  ·  Ctrl+A/C/X/V...",
                            .width = Sizing::grow(),
                            .height = Sizing::fixed(32.0f),
                            .padding = Padding::xy(10.0f, 6.0f),
                            .font_size_px = 13.0f,
                        });
                        if (app->single_res.submitted) {
                            ++app->submit_count;
                        }

                        char single_badge[48] = {};
                        if (app->single_res.composing) {
                            std::snprintf(single_badge, sizeof(single_badge), "IME Preedit");
                        } else {
                            std::snprintf(single_badge, sizeof(single_badge), "Submits %u", app->submit_count);
                        }
                        ETCH_BOX({
                            .axis = Axis::Row,
                            .height = Sizing::fixed(32.0f),
                            .padding = Padding::xy(10.0f, 0.0f),
                            .gap = 6.0f,
                            .align_x = AlignX::Center,
                            .align_y = AlignY::Center,
                            .background = sub_surface,
                            .border_color = app->single_res.composing ? status_amber : panel_border,
                            .border_width = 1.0f,
                            .radius = Corners::all(th.radius_control_px),
                        }) {
                            if (app->single_res.composing) {
                                box({
                                    .width = Sizing::fixed(5.0f),
                                    .height = Sizing::fixed(5.0f),
                                    .background = status_amber,
                                    .radius = Corners::all(2.5f),
                                });
                            }
                            text(single_badge, {
                                .color = app->single_res.composing ? status_amber : text_muted,
                                .font_size_px = 11.0f,
                                .font_id = kFontMono,
                                .wrap = false,
                                .opentype_flags = OpenTypeFlag_TabularNums,
                            });
                        }
                    }

                    // Row 2: Multiline UTF-8 text editor
                    app->multi_res = text_input({
                        .id = multi_id,
                        .buffer = app->multi_buf,
                        .capacity = static_cast<uint32_t>(sizeof(app->multi_buf)),
                        .placeholder = "Multiline UTF-8 editing  ·  Ctrl+C/V...",
                        .width = Sizing::grow(),
                        .height = Sizing::fixed(56.0f),
                        .padding = Padding::xy(10.0f, 7.0f),
                        .font_size_px = 12.5f,
                        .multiline = true,
                    });

                    // Analytic spring response bar (sleek 5px recessed track, single disciplined accent)
                    ETCH_BOX({
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .height = Sizing::fit(),
                        .gap = 10.0f,
                        .align_y = AlignY::Center,
                    }) {
                        const float bar_ratio = clamp_f(0.08f + toggle_t * 0.88f, 0.04f, 0.99f);
                        ETCH_BOX({
                            .width = Sizing::grow(),
                            .height = Sizing::fixed(5.0f),
                            .background = sub_surface,
                            .border_color = th.border_line,
                            .border_width = 1.0f,
                            .radius = Corners::all(2.5f),
                        }) {
                            box({
                                .width = Sizing::percent(bar_ratio),
                                .height = Sizing::grow(),
                                .background = th.accent,
                                .radius = Corners::all(2.5f),
                            });
                        }

                        char sp_txt[48] = {};
                        std::snprintf(sp_txt, sizeof(sp_txt), "spring t = %.2f", toggle_t);
                        text(sp_txt, {
                            .color = text_muted,
                            .font_size_px = 11.0f,
                            .font_id = kFontMono,
                            .wrap = false,
                            .opentype_flags = OpenTypeFlag_TabularNums,
                        });
                    }

                    // Row 3: Interactive controls + right-anchored frosted Popover
                    ETCH_BOX({
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .height = Sizing::fit(),
                        .gap = 10.0f,
                        .align_y = AlignY::Center,
                    }) {
                        // Crisp primary action button (preserves id("btn_accent") focus order)
                        char btn_label[64] = {};
                        std::snprintf(btn_label, sizeof(btn_label), "Trigger  ·  %u", app->click_count);
                        const Color accent_bg = accent_hov
                            ? Color::lerp(th.accent_primary, Color::white(), 0.08f)
                            : th.accent_primary;
                        const Color accent_border = accent_focus
                            ? th.focus_ring
                            : Color::lerp(Color::rgba8(255, 255, 255, 36), th.focus_ring, accent_ring_t);
                        ETCH_BOX({
                            .id = btn_accent_id,
                            .height = Sizing::fixed(30.0f),
                            .padding = Padding::xy(14.0f, 0.0f),
                            .align_x = AlignX::Center,
                            .align_y = AlignY::Center,
                            .background = accent_bg,
                            .border_color = accent_border,
                            .border_width = accent_focus ? 1.5f : 1.0f,
                            .radius = Corners::all(th.radius_control_px),
                            .focusable = true,
                        }) {
                            text(btn_label, {
                                .color = th.on_primary,
                                .font_size_px = 12.0f,
                                .font_id = kFontBold,
                                .wrap = false,
                                .opentype_flags = OpenTypeFlag_TabularNums,
                            });
                        }

                        // Compact native-proportioned spring toggle switch
                        const float knob_clamped = clamp_f(toggle_t, 0.0f, 1.0f);
                        const Color track_bg = Color::lerp(th.surface_control, th.accent_primary, knob_clamped);
                        ETCH_BOX({
                            .id = btn_toggle_id,
                            .axis = Axis::Row,
                            .width = Sizing::fixed(44.0f),
                            .height = Sizing::fixed(24.0f),
                            .padding = Padding{ .left = 3.0f + knob_clamped * 20.0f, .right = 3.0f, .top = 3.0f, .bottom = 3.0f },
                            .align_y = AlignY::Center,
                            .background = track_bg,
                            .border_color = toggle_focus ? th.focus_ring : th.border_control,
                            .border_width = toggle_focus ? 1.5f : 1.0f,
                            .radius = Corners::all(12.0f),
                            .focusable = true,
                        }) {
                            box({
                                .width = Sizing::fixed(18.0f),
                                .height = Sizing::fixed(18.0f),
                                .background = Color::rgb_hex(0xF5F5F7),
                                .radius = Corners::all(9.0f),
                                .shadows = {ShadowLayer{.blur_px = 4.0f, .color = Color::rgba8(0, 0, 0, 96)}},
                                .shadow_count = 1u,
                            });
                        }

                        // Restrained keyboard hint tag (replaces hot-pink asymmetric badge)
                        ETCH_BOX({
                            .height = Sizing::fixed(24.0f),
                            .padding = Padding::xy(8.0f, 0.0f),
                            .align_x = AlignX::Center,
                            .align_y = AlignY::Center,
                            .background = sub_surface,
                            .border_color = th.border_line,
                            .border_width = 1.0f,
                            .radius = Corners::all(th.radius_small_px),
                        }) {
                            text("Tab · IME Focus", {
                                .color = text_muted,
                                .font_size_px = 10.5f,
                                .font_id = kFontMono,
                                .wrap = false,
                            });
                        }

                        // Right-aligned Floating Popover trigger + anchored Z=50 frosted menu
                        ETCH_BOX({
                            .width = Sizing::grow(),
                            .align_x = AlignX::Right,
                        }) {
                            ETCH_BOX({
                                .id = btn_popover_id,
                                .height = Sizing::fixed(30.0f),
                                .padding = Padding::xy(12.0f, 0.0f),
                                .align_x = AlignX::Center,
                                .align_y = AlignY::Center,
                                .background = app->popover_open ? th.surface_hover : th.surface_control,
                                .border_color = (pop_focus || app->popover_open) ? th.accent : th.border_control,
                                .border_width = pop_focus ? 1.5f : 1.0f,
                                .radius = Corners::all(th.radius_control_px),
                                .focusable = true,
                            }) {
                                text(app->popover_open ? "Spring Preset  ▲" : "Spring Preset  ▼", {
                                    .color = text_primary,
                                    .font_size_px = 12.0f,
                                    .wrap = false,
                                });

                                if (app->popover_open) {
                                    ETCH_BOX({
                                        .id = id("popover_menu"),
                                        .axis = Axis::Col,
                                        .width = Sizing::fixed(236.0f),
                                        .height = Sizing::fit(),
                                        .padding = Padding::all(6.0f),
                                        .gap = 3.0f,
                                        .background = Color::rgba8(22, 22, 26, 224),
                                        .border_color = th.border_tooltip,
                                        .border_width = 1.0f,
                                        .radius = Corners::all(th.radius_panel_px),
                                        .attach_to = AttachTo::Parent,
                                        .anchor_element = Anchor::TopRight,
                                        .anchor_parent = Anchor::BottomRight,
                                        .floating_offset = {0.0f, 6.0f},
                                        .z_index = 50,
                                        .backdrop_blur = 16.0f,
                                        .clamp_to_viewport = true,
                                        .shadows = {ShadowLayer{.offset = {0.0f, 8.0f}, .blur_px = 22.0f, .color = Color::rgba8(0, 0, 0, 175)}},
                                        .shadow_count = 1u,
                                    }) {
                                        ETCH_BOX({.padding = Padding::xy(8.0f, 3.0f)}) {
                                            text("Spring Curve Presets", {
                                                .color = text_muted,
                                                .font_size_px = 10.5f,
                                                .wrap = false,
                                            });
                                        }
                                        const char* presets[3] = {
                                            "Balanced   0.22s / 0.72",
                                            "Bouncy     0.28s / 0.62",
                                            "Critical   0.14s / 1.00",
                                        };
                                        for (uint32_t pi = 0u; pi < 3u; ++pi) {
                                            const uint32_t item_id = id_index(id("popover_item"), pi);
                                            const bool item_hov = hovered(item_id);
                                            const bool is_sel = (app->selected_preset == pi);
                                            if (item_hov) {
                                                set_cursor(Cursor::Hand);
                                            }
                                            if (clicked(item_id)) {
                                                app->selected_preset = pi;
                                                app->popover_open = false;
                                            }
                                            ETCH_BOX({
                                                .id = item_id,
                                                .axis = Axis::Row,
                                                .width = Sizing::grow(),
                                                .padding = Padding::xy(8.0f, 6.0f),
                                                .gap = 8.0f,
                                                .align_y = AlignY::Center,
                                                .background = item_hov
                                                    ? th.surface_hover
                                                    : (is_sel ? th.surface_selected : Color::transparent()),
                                                .radius = Corners::all(th.radius_small_px),
                                            }) {
                                                box({
                                                    .width = Sizing::fixed(5.0f),
                                                    .height = Sizing::fixed(5.0f),
                                                    .background = is_sel ? th.accent : Color::transparent(),
                                                    .radius = Corners::all(2.5f),
                                                });
                                                text(presets[pi], {
                                                    .color = is_sel ? text_primary : th.text_secondary,
                                                    .font_size_px = 11.5f,
                                                    .font_id = kFontMono,
                                                    .wrap = false,
                                                    .opentype_flags = OpenTypeFlag_TabularNums,
                                                });
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Card 2: Inertial Scroll Viewport (32 rows, clean tabular list, hairline rules)
                ETCH_BOX({
                    .id = scroll_id,
                    .axis = Axis::Col,
                    .width = Sizing::grow(),
                    .height = Sizing::grow(),
                    .padding = Padding::all(0.0f),
                    .gap = 0.0f,
                    .background = panel_bg,
                    .border_color = panel_border,
                    .border_width = 1.0f,
                    .radius = Corners::all(th.radius_panel_px),
                    .scroll_y = true,
                    .show_scrollbar = true,
                    .elevation = Elevation::Sm,
                }) {
                    // Clean neutral header strip inside scroll viewport
                    ETCH_BOX({
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .height = Sizing::fixed(36.0f),
                        .padding = Padding::xy(16.0f, 0.0f),
                        .align_y = AlignY::Center,
                        .background = th.bg_elevated,
                    }) {
                        text("Inertial Scroll Viewport", {
                            .color = text_primary,
                            .font_size_px = 12.5f,
                            .font_id = kFontBold,
                            .wrap = false,
                        });
                        ETCH_BOX({.width = Sizing::grow()}) {}
                        text("32 rows  ·  Offscreen cull  ·  SDF clip", {
                            .color = text_muted,
                            .font_size_px = 10.5f,
                            .font_id = kFontMono,
                            .wrap = false,
                        });
                    }
                    box({.width = Sizing::grow(), .height = Sizing::fixed(1.0f), .background = th.border_line});

                    // Clean flush rows separated by subtle hairlines (no nested bordered boxes)
                    ETCH_BOX({
                        .axis = Axis::Col,
                        .width = Sizing::grow(),
                        .height = Sizing::fit(),
                        .padding = Padding{ .left = 6.0f, .right = 14.0f, .top = 6.0f, .bottom = 8.0f },
                        .gap = 2.0f,
                    }) {
                        for (uint32_t r = 0u; r < 32u; ++r) {
                            const uint32_t row_id = id_index(id("scroll_row"), r);
                            const bool row_hov = hovered(row_id);
                            if (row_hov) {
                                set_cursor(Cursor::Hand);
                            }

                            ETCH_BOX({
                                .id = row_id,
                                .axis = Axis::Row,
                                .width = Sizing::grow(),
                                .height = Sizing::fixed(36.0f),
                                .padding = Padding::xy(10.0f, 0.0f),
                                .gap = 12.0f,
                                .align_y = AlignY::Center,
                                .background = row_hov
                                    ? th.surface_hover
                                    : ((r & 1u) ? th.zebra_row : Color::transparent()),
                                .radius = Corners::all(th.radius_small_px),
                            }) {
                                char idx_buf[16] = {};
                                std::snprintf(idx_buf, sizeof(idx_buf), "%02u", r + 1u);
                                ETCH_BOX({.width = Sizing::fixed(26.0f)}) {
                                    text(idx_buf, {
                                        .color = text_muted,
                                        .font_size_px = 11.0f,
                                        .font_id = kFontMono,
                                        .wrap = false,
                                        .opentype_flags = OpenTypeFlag_TabularNums,
                                    });
                                }

                                char desc_buf[96] = {};
                                std::snprintf(
                                    desc_buf,
                                    sizeof(desc_buf),
                                    "虚拟列表行 %02u  ·  Offscreen Culled + SDF Rounded Clip",
                                    r + 1u);
                                ETCH_BOX({ .width = Sizing::grow() }) {
                                    text(desc_buf, {
                                        .color = th.text_body,
                                        .font_size_px = 12.5f,
                                        .wrap = false,
                                    });
                                }

                                text("Batch 0", {
                                    .color = text_muted,
                                    .font_size_px = 11.0f,
                                    .font_id = kFontMono,
                                    .wrap = false,
                                });
                            }
                        }
                    }
                }
            }

            // Right column: Reference GPU Texture + Selectable Text + Typography/Vector Specimen
            ETCH_BOX({
                .id = id("right_col"),
                .axis = Axis::Col,
                .width = Sizing::fixed(416.0f),
                .height = Sizing::grow(),
                .gap = 14.0f,
            }) {
                // Card 3: Zero-copy external GPU texture slot
                ETCH_BOX({
                    .id = id("card_texture"),
                    .axis = Axis::Col,
                    .width = Sizing::grow(),
                    .height = Sizing::fit(),
                    .padding = Padding::xy(16.0f, 14.0f),
                    .gap = 10.0f,
                    .background = panel_bg,
                    .border_color = panel_border,
                    .border_width = 1.0f,
                    .radius = Corners::all(th.radius_panel_px),
                    .top_rim_alpha = 0.10f,
                    .elevation = Elevation::Sm,
                }) {
                    ETCH_BOX({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center}) {
                        text("External SDL_GPUTexture*", {
                            .color = text_primary,
                            .font_size_px = 13.0f,
                            .font_id = kFontBold,
                            .wrap = false,
                        });
                        ETCH_BOX({.width = Sizing::grow()}) {}
                        text("Slot 1  ·  Zero-Copy", {
                            .color = text_muted,
                            .font_size_px = 10.5f,
                            .font_id = kFontMono,
                            .wrap = false,
                        });
                    }

                    image({
                        .id = id("osc_viewport"),
                        .texture = app->osc_tex,
                        .width = Sizing::grow(),
                        .height = Sizing::fixed(206.0f),
                        .radius = Corners::all(th.radius_table_px),
                        .border_color = panel_border,
                        .border_width = 1.0f,
                    });
                }

                ETCH_COLLAPSIBLE({
                    .id = id("demo_v20_collapsible"),
                    .title = str_lit("Selectable Text & Rich Spans"),
                    .header_height_px = 24,
                    .body_padding = Padding::xy(10, 6),
                    .body_gap = 3,
                }) {
                    text(str_lit("Etch " ETCH_VERSION_STRING " — Select and copy native text"), {
                        .color = th.text_secondary,
                        .font_size_px = 11.0f,
                        .id = id("demo_v20_text"),
                        .selectable = true,
                    });
                    text_spans({
                        {.text = str_lit("Rich text "), .color = text_muted},
                        {.text = str_lit("selection"), .color = th.accent},
                    }, {
                        .font_size_px = 11.0f,
                        .id = id("demo_v20_spans"),
                        .selectable = true,
                    });
                }

                // Card 4: Editorial Typography Specimen, Monochrome Telemetry & Vector Primitives
                ETCH_BOX({
                    .id = id("card_stats"),
                    .axis = Axis::Col,
                    .width = Sizing::grow(),
                    .height = Sizing::grow(),
                    .padding = Padding::xy(16.0f, 14.0f),
                    .gap = 9.0f,
                    .background = panel_bg,
                    .border_color = panel_border,
                    .border_width = 1.0f,
                    .radius = Corners::all(th.radius_panel_px),
                    .top_rim_alpha = 0.10f,
                    .elevation = Elevation::Sm,
                }) {
                    ETCH_BOX({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center}) {
                        text("Typography & Runtime Telemetry", {
                            .color = text_primary,
                            .font_size_px = 13.0f,
                            .font_id = kFontBold,
                            .wrap = false,
                        });
                        ETCH_BOX({.width = Sizing::grow()}) {}
                        text("Slug  ·  HarfBuzz", {
                            .color = text_muted,
                            .font_size_px = 10.5f,
                            .font_id = kFontMono,
                            .wrap = false,
                        });
                    }

                    // Clean editorial Slug GPU Bezier specimen
                    ETCH_BOX({
                        .id = id("slug_specimen"),
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .padding = Padding::xy(12.0f, 8.0f),
                        .gap = 14.0f,
                        .align_y = AlignY::Center,
                        .background = sub_surface,
                        .border_color = panel_border,
                        .border_width = 1.0f,
                        .radius = Corners::all(th.radius_table_px),
                    }) {
                        text("\xE6\xB0\xB8 Ag fi AV", {
                            .color = text_primary,
                            .font_size_px = 30.0f,
                            .wrap = false,
                        });
                        ETCH_BOX({
                            .axis = Axis::Col,
                            .width = Sizing::grow(),
                            .gap = 2.0f,
                        }) {
                            text("GPU Quadratic Bezier", {
                                .color = th.text_secondary,
                                .font_size_px = 11.5f,
                                .font_id = kFontBold,
                                .wrap = false,
                            });
                            text("CJK + Latin kern/liga", {
                                .color = text_muted,
                                .font_size_px = 10.5f,
                                .font_id = kFontMono,
                                .wrap = false,
                            });
                        }
                    }

                    // Monochrome aligned key-value telemetry table (replaces rainbow text lines)
                    const Rect tracked_ime = ime_cursor_rect(app->ctx);
                    char val_dc[64] = {};
                    char val_slug[64] = {};
                    char val_mem[64] = {};
                    char val_scroll[64] = {};
                    char val_ime[64] = {};
                    std::snprintf(val_dc, sizeof(val_dc), "%u DC  ·  %u prims", prev_stats.draw_call_count, prev_stats.prim_count);
                    std::snprintf(val_slug, sizeof(val_slug), "%u glyphs  ·  %u curves", prev_stats.slug_glyph_count, prev_stats.slug_curve_count);
                    std::snprintf(val_mem, sizeof(val_mem), "%zu B  ·  %.2f ms", prev_stats.arena_used_bytes, prev_stats.layout_ms);
                    std::snprintf(val_scroll, sizeof(val_scroll), "%.1f px  ·  0x%08X", cur_scroll.y, focused_id());
                    std::snprintf(val_ime, sizeof(val_ime), "(%.0f, %.0f)  ·  %u/%u B", tracked_ime.x, tracked_ime.y, app->single_res.byte_length, app->single_res.cursor_byte);

                    const GridTrack telem_tracks[] = {GridTrack::px(116.0f), GridTrack::fr(1.0f)};
                    const char* kTelemKeys[5] = {"Batches", "Slug Vectors", "Arena / Layout", "Scroll / Focus", "IME / Caret"};
                    const char* telem_vals[5] = {val_dc, val_slug, val_mem, val_scroll, val_ime};
                    ETCH_BOX({.width = Sizing::grow(), .gap = 8.0f, .row_gap = 4.0f, .grid_tracks = telem_tracks}) {
                        for (uint32_t ti = 0u; ti < 5u; ++ti) {
                            text(kTelemKeys[ti], {
                                .color = text_muted,
                                .font_size_px = 11.0f,
                                .wrap = false,
                            });
                            text(telem_vals[ti], {
                                .color = th.text_body,
                                .font_size_px = 11.0f,
                                .font_id = kFontMono,
                                .wrap = false,
                                .opentype_flags = OpenTypeFlag_TabularNums,
                            });
                        }
                    }

                    box({.width = Sizing::grow(), .height = Sizing::fixed(1.0f), .background = th.border_line});

                    const uint32_t kRichLinkId = id("sandbox_rich_link");
                    if (clicked(kRichLinkId)) {
                        ++app->rich_link_clicks;
                    }
                    const bool rich_hov = hovered(kRichLinkId);
                    if (rich_hov) {
                        set_cursor(Cursor::Hand);
                    }
                    char link_lbl[48] = {};
                    std::snprintf(link_lbl, sizeof(link_lbl), "Span Link (%u)", app->rich_link_clicks);
                    text_spans({
                        TextSpan{
                            .text = str_lit("Rich "),
                            .color = text_primary,
                            .font_id = kFontBold,
                        },
                        TextSpan{
                            .text = str_lit("Bold+Mono"),
                            .color = th.text_secondary,
                            .background = th.surface_control,
                            .border_color = panel_border,
                            .font_size_px = 10.5f,
                            .font_id = kFontMono,
                            .padding_x = 5.0f,
                            .bg_radius = 4.0f,
                        },
                        TextSpan{
                            .text = str_lit("  \xE4\xB8\xAD\xE6\x96\x87\xE2\x9C\x93  "),
                            .color = text_muted,
                        },
                        TextSpan{
                            .text = str_lit("Atlas"),
                            .color = th.text_disabled,
                            .font_size_px = 10.5f,
                            .strikethrough = true,
                        },
                        TextSpan{
                            .text = str_lit("  "),
                        },
                        TextSpan{
                            .text = str_cstr(link_lbl),
                            .color = rich_hov ? text_primary : th.accent,
                            .underline = true,
                            .id = kRichLinkId,
                        },
                    }, {
                        .font_size_px = 11.5f,
                        .wrap = false,
                    });

                    // Cohesive Monochrome + Single-Accent Vector Primitives Strip
                    ETCH_BOX({
                        .id = id("v12_showcase"),
                        .axis = Axis::Row,
                        .width = Sizing::grow(),
                        .height = Sizing::fixed(52.0f),
                        .padding = Padding::xy(10.0f, 4.0f),
                        .gap = 10.0f,
                        .align_y = AlignY::Center,
                        .background = sub_surface,
                        .border_color = panel_border,
                        .border_width = 1.0f,
                        .radius = Corners::all(th.radius_table_px),
                    }) {
                        ETCH_BOX({
                            .axis = Axis::Row,
                            .gap = 6.0f,
                            .align_y = AlignY::Center,
                        }) {
                            if (is_icon_loaded(app->ctx, app->ico_spark)) {
                                icon({ .icon_id = app->ico_spark, .size_px = 15.0f, .color = th.text_secondary });
                            }
                            if (is_icon_loaded(app->ctx, app->ico_arc_bolt)) {
                                icon({ .icon_id = app->ico_arc_bolt, .size_px = 15.0f, .color = th.accent });
                            }
                            if (is_icon_loaded(app->ctx, app->ico_gear)) {
                                icon({ .icon_id = app->ico_gear, .size_px = 15.0f, .color = text_muted });
                            }
                        }

                        box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(26.0f), .background = th.border_line});

                        ETCH_BOX({
                            .id = id("v12_ring_box"),
                            .width = Sizing::fixed(92.0f),
                            .height = Sizing::fixed(40.0f),
                        }) {
                            const float na = -0.65f;
                            draw_rect({
                                .rect = {20.0f + std::cos(na) * 7.5f - 4.0f, 20.0f + std::sin(na) * 7.5f - 0.9f, 8.0f, 1.8f},
                                .fill = text_primary,
                                .radius = Corners::all(0.9f),
                                .angle_rad = na,
                            });
                            draw_icon({
                                .icon_id = app->ico_spark,
                                .rect = {61.0f, 14.0f, 12.0f, 12.0f},
                                .color = text_muted,
                                .angle_rad = 0.45f,
                            });
                            draw_ring({
                                .center = { 20.0f, 20.0f },
                                .radius = 14.5f,
                                .thickness = 2.8f,
                                .start_angle_rad = -1.57079633f,
                                .sweep_angle_rad = 4.65f,
                                .color = th.accent,
                                .track_color = Color::rgba8(255, 255, 255, 26),
                                .round_caps = true,
                            });
                            draw_ring({
                                .center = { 67.0f, 20.0f },
                                .radius = 14.5f,
                                .thickness = 2.8f,
                                .start_angle_rad = -1.57079633f,
                                .sweep_angle_rad = 3.55f,
                                .color = status_ok,
                                .track_color = Color::rgba8(255, 255, 255, 26),
                                .round_caps = true,
                            });
                        }

                        ETCH_BOX({
                            .id = id("v16_fill_box"),
                            .width = Sizing::fixed(58.0f),
                            .height = Sizing::fixed(40.0f),
                        }) {
                            // Precision hexagon + geometric curve in restrained slate/silver tones
                            Vec2 hex[6] = {};
                            for (uint32_t i = 0; i < 6; ++i) {
                                const float a = float(i) * 1.04719755f - 1.57079633f;
                                hex[i] = {15.0f + std::cos(a) * 11.5f, 20.0f + std::sin(a) * 11.5f};
                            }
                            draw_filled_polygon({.points = hex, .fill = Color::rgb_hex(0x2A2A32), .stroke_color = th.text_muted, .stroke_width = 1.0f});
                            draw_filled_path({
                                .svg_path_d = str_lit("M 32 30 Q 43 8 54 20 Q 47 33 32 30 Z"),
                                .fill = Color::rgba8(107, 147, 255, 165),
                                .fill_end = Color::rgba8(107, 147, 255, 55),
                            });
                        }

                        ETCH_BOX({
                            .id = id("v12_plot_box"),
                            .width = Sizing::grow(),
                            .height = Sizing::fixed(40.0f),
                            .background = th.bg_canvas,
                            .border_color = th.border_line,
                            .border_width = 1.0f,
                            .radius = Corners::all(th.radius_small_px),
                            .clip_children = true,
                        }) {
                            const Rect pb = element_bounds(id("v12_plot_box"));
                            const float pw = (pb.w > 40.0f) ? pb.w : 140.0f;
                            const Vec2 spark_pts[5] = {
                                { 6.0f, 30.0f },
                                { 6.0f + (pw - 12.0f) * 0.25f, 18.0f },
                                { 6.0f + (pw - 12.0f) * 0.50f, 24.0f },
                                { 6.0f + (pw - 12.0f) * 0.75f, 12.0f },
                                { pw - 6.0f, 15.0f },
                            };
                            draw_area_series({.points = spark_pts, .baseline_y = 38.0f, .smooth = true});
                            draw_polyline({
                                .points = spark_pts,
                                .color = Color::rgba8(200, 204, 214, 120),
                                .thickness = 1.2f,
                            });
                            draw_bezier({
                                .p0 = { 6.0f, 31.0f },
                                .p1 = { 6.0f + (pw - 12.0f) * 0.36f, 6.0f },
                                .p2 = { 6.0f + (pw - 12.0f) * 0.72f, 34.0f },
                                .p3 = { pw - 6.0f, 11.0f },
                                .cubic = true,
                                .color_start = th.accent,
                                .color_end = th.accent,
                                .thickness = 1.5f,
                            });
                        }
                    }
                }
            }
        }
    }
}

void step_headless_frame(AppState* app, uint32_t w, uint32_t h, float dt_seconds) noexcept {
    const etch::FrameStats prev_stats = etch::frame_stats(app->ctx);
    etch::begin_frame(app->ctx, etch::FrameDesc{
        .viewport_w = w,
        .viewport_h = h,
        .dpi_scale = 1.0f,
        .dt_seconds = dt_seconds,
    });
    build_sandbox_ui(app, prev_stats);
    etch::end_frame(app->ctx);
}

void render_window_frame(AppState* app, float dt_seconds) noexcept {
    if (!app || !app->ctx || !app->window || app->rendering || etch::frame_in_progress(app->ctx)) {
        return;
    }

    app->rendering = true;
    int px_w = 1280;
    int px_h = 800;
    SDL_GetWindowSizeInPixels(app->window, &px_w, &px_h);
    if (px_w <= 0 || px_h <= 0) {
        app->rendering = false;
        return;
    }

    float dpi = SDL_GetWindowDisplayScale(app->window);
    if (dpi <= 0.0f) {
        dpi = 1.0f;
    }

    etch::Vec2 pointer = {-1.0f, -1.0f};
    bool left_down = false;
    const SDL_WindowFlags wflags = SDL_GetWindowFlags(app->window);
    if ((wflags & SDL_WINDOW_MOUSE_FOCUS) != 0u || etch::active_id() != 0u) {
        float mx = -1.0f;
        float my = -1.0f;
        const SDL_MouseButtonFlags mb = SDL_GetMouseState(&mx, &my);
        float density = SDL_GetWindowPixelDensity(app->window);
        if (density <= 0.0f) {
            density = 1.0f;
        }
        const float pscale = density / dpi;
        pointer = {mx * pscale, my * pscale};
        left_down = (mb & SDL_BUTTON_LMASK) != 0u;
    }

    const etch::FrameStats prev_stats = etch::frame_stats(app->ctx);
    etch::begin_frame(app->ctx, etch::FrameDesc{
        .viewport_w = static_cast<uint32_t>(px_w),
        .viewport_h = static_cast<uint32_t>(px_h),
        .dpi_scale = dpi,
        .dt_seconds = dt_seconds,
        .pointer_pos = pointer,
        .pointer_down = left_down,
    });
    build_sandbox_ui(app, prev_stats);
    etch::end_frame(app->ctx);

    etch::render_window(app->ctx, etch::theme(app->ctx).bg_canvas);
    app->rendering = false;
}

void sandbox_on_window_refresh(etch::Context* ctx, SDL_Window* win, float dt_seconds, void* userdata) noexcept {
    AppState* app = static_cast<AppState*>(userdata);
    if (!app || app->rendering || !app->window || win != app->window) {
        return;
    }
    (void)ctx;
    etch::request_window_redraw(app->ctx, app->window);
    render_window_frame(app, dt_seconds);
}

#include "checks_sandbox_headless.h"

int run_interactive() noexcept {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "Etch v" ETCH_VERSION_STRING " — Pure-GPU UI Engine",
        1280,
        800,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    etch::Context* ctx = etch::create_context(etch::ContextDesc{
        .window = window,
    });
    if (!ctx) {
        std::fprintf(stderr, "etch::create_context failed\n");
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_GPUTexture* osc_tex = create_oscilloscope_texture(ctx);
    AppState app = {
        .ctx = ctx,
        .window = window,
        .osc_tex = osc_tex,
        .running = true,
    };
    init_sandbox_icons(&app);

    etch::set_window_refresh_callback(ctx, sandbox_on_window_refresh, &app);
    render_window_frame(&app, 0.0f);

    Uint64 prev_ns = SDL_GetTicksNS();
    while (app.running) {
        SDL_Event ev;
        if (etch::wait_events(ctx, &ev)) {
            do {
                etch::process_event(ctx, ev);
                if (ev.type == SDL_EVENT_QUIT) {
                    app.running = false;
                } else if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE) {
                    if (app.popover_open) {
                        app.popover_open = false;
                        etch::request_redraw(ctx);
                    } else {
                        app.running = false;
                    }
                }
            } while (SDL_PollEvent(&ev));
        }

        if (!app.running) {
            break;
        }

        if (etch::needs_redraw(ctx)) {
            const Uint64 now_ns = SDL_GetTicksNS();
            float dt = static_cast<float>(now_ns - prev_ns) * 1e-9f;
            prev_ns = now_ns;
            if (dt <= 0.0f || dt > 0.05f) {
                dt = 1.0f / 60.0f;
            }
            render_window_frame(&app, dt);
        } else {
            prev_ns = SDL_GetTicksNS();
        }
    }

    etch::set_window_refresh_callback(ctx, nullptr, nullptr);

    SDL_GPUDevice* dev = etch::gpu_device(ctx);
    if (dev) {
        SDL_WaitForGPUIdle(dev);
    }
    etch::destroy_texture(ctx, osc_tex);
    osc_tex = nullptr;
    etch::destroy_context(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    bool headless = false;
    const char* out_png = "frame_check.png";
    const char* renderer = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            headless = true;
            if ((i + 1) < argc && argv[i + 1][0] != '-') {
                out_png = argv[i + 1];
                ++i;
            }
        } else if (std::strcmp(argv[i], "--renderer") == 0 && i + 1 < argc) {
            renderer = argv[++i];
            if (std::strcmp(renderer, "d3d12") == 0) renderer = "direct3d12";
        }
    }

    if (headless) {
        return run_headless(out_png, renderer);
    }
    return run_interactive();
}
