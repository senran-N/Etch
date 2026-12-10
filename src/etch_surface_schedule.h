#pragma once
#include "etch_internal.h"
#include <bit>

namespace etch {
struct SurfaceClock { uint64_t now; double frequency; };
inline bool surface_window_suspended(SDL_Window* window) noexcept {
    return window && (SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
}

// Visit/clock policies also allow deterministic operation-count checks without
// production counters. No scheduling metadata is allocated or updated by polling.
template<class Visit, class ReadClock>
inline int32_t surface_deadline_query(const Context* ctx, SDL_Window* window, bool all_windows,
                                      int32_t timeout, Visit visit, ReadClock read_clock) noexcept {
    if (!timeout || ctx->time_scale == 0 || ctx->reduced_motion) return timeout;
    uint64_t candidates = ctx->shader_schedule.candidates();
    SurfaceClock clock{};
    while (candidates) {
        const auto i = static_cast<uint32_t>(std::countr_zero(candidates));
        candidates &= candidates-1;
        visit(i);
        const auto& s = ctx->shader_surfaces[i];
        if ((!all_windows && s.window != window) ||
            surface_window_suspended(s.window)) continue;
        const WindowUiState* ui = s.window ? window_ui(ctx, s.window) : ctx->headless_ui;
        if (!ui || s.seen_frame != ui->frame_index) continue;
        if (!s.initialized) return 0;
        if (!clock.frequency) clock = read_clock();
        const double remaining = (double(s.last_render_tick)-double(clock.now))/clock.frequency + 1.0/s.max_fps;
        if (remaining <= 0) return 0;
        const auto ms = static_cast<int32_t>(std::ceil(remaining*1000));
        if (timeout < 0 || ms < timeout) timeout = ms;
    }
    return timeout;
}
} // namespace etch
