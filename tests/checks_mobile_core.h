#pragma once

namespace etch {
bool verify_mobile_trim_and_slug_gpu() noexcept;
}

inline bool verify_mobile_headless() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true});
    if (!ctx) return false;
    bool ok = create_mobile_window("no video") == nullptr &&
        app_lifecycle_state(ctx) == AppLifecycleState::Foreground &&
        gpu_status(ctx) == GpuStatus::Uninitialized &&
        input_density(ctx) == InputDensity::Auto && is_touch_density(ctx) == is_mobile_platform();
    const auto zero = [](SafeAreaInsets p) { return p.top == 0 && p.right == 0 && p.bottom == 0 && p.left == 0; };
    ok &= zero(window_safe_area_insets(ctx)) && zero(window_keyboard_insets(ctx));
    const SafeAreaInsets safe = {24, 5, 12, 7};
    set_window_safe_area_override(ctx, &safe);
    const SafeAreaInsets actual = window_safe_area_insets(ctx);
    ok &= actual.top == 24 && actual.right == 5 && actual.bottom == 12 && actual.left == 7;
    set_window_safe_area_override(ctx, nullptr);
    ok &= zero(window_safe_area_insets(ctx));
    set_window_keyboard_insets(ctx, {-1, 0, 170, 3});
    const SafeAreaInsets keyboard = window_keyboard_insets(ctx);
    ok &= keyboard.top == 0 && keyboard.right == 0 && keyboard.bottom == 170 && keyboard.left == 3;
    set_window_keyboard_insets(ctx, {});
    ok &= zero(window_keyboard_insets(ctx));
    set_input_density(ctx, InputDensity::Desktop);
    ok &= input_density(ctx) == InputDensity::Desktop && !is_touch_density(ctx);
    set_input_density(ctx, InputDensity::Touch);
    ok &= input_density(ctx) == InputDensity::Touch && is_touch_density(ctx);
    set_input_density(ctx, InputDensity::Auto);
    ok &= input_density(ctx) == InputDensity::Auto && is_touch_density(ctx) == is_mobile_platform();
    trigger_haptic(HapticStyle::Light);

    const auto event = [ctx](uint32_t type) {
        SDL_Event value = {};
        value.type = type;
        process_event(ctx, value);
    };
    event(SDL_EVENT_TERMINATING);
    event(SDL_EVENT_WILL_ENTER_FOREGROUND);
    ok &= app_lifecycle_state(ctx) == AppLifecycleState::Terminating;
    ok &= render_window(ctx, Color::black()) == WindowRenderResult::Skipped && gpu_status(ctx) == GpuStatus::Uninitialized;
    destroy_context(ctx);
    if (!ok) std::fprintf(stderr, "mobile_core headless checks failed\n");
    return ok;
}

inline bool verify_mobile_window() noexcept {
    using namespace etch;
    SDL_Window* window = create_mobile_window("Etch mobile core", SDL_WINDOW_HIDDEN);
    if (!window) {
        std::fprintf(stderr, "mobile_core window creation failed: %s\n", SDL_GetError());
        return false;
    }
    Context* ctx = create_context({.window = window, .enable_os_a11y = false});
    if (!ctx) {
        std::fprintf(stderr, "mobile_core context creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        return false;
    }
    struct Callbacks {
        AppLifecycleState state = AppLifecycleState::Foreground;
        unsigned transitions = 0;
        unsigned memory_warnings = 0;
    } callbacks;
    set_app_lifecycle_callback(ctx, [](Context*, AppLifecycleState state, void* data) {
        auto& calls = *static_cast<Callbacks*>(data);
        calls.state = state;
        ++calls.transitions;
    }, &callbacks);
    set_low_memory_callback(ctx, [](Context*, void* data) {
        ++static_cast<Callbacks*>(data)->memory_warnings;
    }, &callbacks);

    bool ok = (SDL_GetWindowFlags(window) & SDL_WINDOW_HIGH_PIXEL_DENSITY) != 0;
    const SafeAreaInsets original = window_safe_area_insets(ctx, window);
    const auto push = [&](uint32_t type) {
        SDL_Event event = {};
        event.type = type;
        ok &= SDL_PushEvent(&event);
        const AppLifecycleState watched = app_lifecycle_state(ctx);
        if (type == SDL_EVENT_WILL_ENTER_BACKGROUND) ok &= watched == AppLifecycleState::Background;
        if (type == SDL_EVENT_WILL_ENTER_FOREGROUND) ok &= watched == AppLifecycleState::Foreground;
        if (type == SDL_EVENT_LOW_MEMORY) ok &= callbacks.memory_warnings == 1;
        // Replay the exact event as an application does when it drains SDL's queue.
        process_event(ctx, event);
    };
    const SafeAreaInsets override_value = {11, 12, 13, 14};
    set_window_safe_area_override(ctx, &override_value, window);
    push(SDL_EVENT_WILL_ENTER_BACKGROUND);
    push(SDL_EVENT_DID_ENTER_BACKGROUND);
    ok &= callbacks.transitions == 1 && callbacks.state == AppLifecycleState::Background;
    const FrameStats before = frame_stats(ctx);
    ok &= render_window(ctx, Color::black(), window) == WindowRenderResult::Skipped && frame_stats(ctx).gpu_submit_ms == before.gpu_submit_ms;
    push(SDL_EVENT_LOW_MEMORY);
    push(SDL_EVENT_WILL_ENTER_FOREGROUND);
    push(SDL_EVENT_DID_ENTER_FOREGROUND);
    ok &= callbacks.transitions == 2 && callbacks.state == AppLifecycleState::Foreground &&
        callbacks.memory_warnings == 1 && needs_window_redraw(ctx, window);
    ok &= window_safe_area_insets(ctx, window).bottom == override_value.bottom;
    set_window_safe_area_override(ctx, nullptr, window);
    ok &= window_safe_area_insets(ctx, window).bottom == original.bottom;
    begin_window_frame(ctx, window, 0.016f);
    end_window_frame(ctx);
    ok &= render_window(ctx, Color::black(), window) != WindowRenderResult::Failed;
    destroy_context(ctx);
    SDL_DestroyWindow(window);
    if (!ok) std::fprintf(stderr, "mobile_core window checks failed\n");
    return ok;
}
