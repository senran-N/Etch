// SDL event loop, pointer velocity estimator, touch/pen tracking, clipboard, drag bus & input queries.

#include "etch_internal.h"

namespace etch {
static uint32_t adjustment_bit(SDL_Keycode key) noexcept {
    switch (key) {
        case SDLK_LEFT: return 1u;
        case SDLK_RIGHT: return 2u;
        case SDLK_UP: return 4u;
        case SDLK_DOWN: return 8u;
        case SDLK_HOME: return 16u;
        case SDLK_END: return 32u;
        case SDLK_PAGEUP: return 64u;
        case SDLK_PAGEDOWN: return 128u;
        default: return 0u;
    }
}


bool needs_redraw(const Context* ctx) noexcept {
    if (!ctx || ctx->app_lifecycle != AppLifecycleState::Foreground) return false;
    if ((ctx->headless || ctx->claimed_window_count == 0u) && ctx->headless_ui &&
        (ctx->headless_ui->redraw_budget || ctx->headless_ui->active_anim_count))
    {
        return true;
    }
    for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
        if (!ctx->claimed_windows[i]) continue;
        const ClaimedWindowSlot& slot = *ctx->claimed_windows[i];
        if (!slot.window) continue;
        if (SDL_GetWindowFlags(slot.window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) continue;
        if (slot.ui.redraw_budget || slot.ui.active_anim_count) return true;
    }
    return shader_surface_timeout(ctx, nullptr, true, -1) == 0;
}

void request_redraw(Context* ctx_arg) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (ctx && ctx->active_ui) {
        if (ctx->trace_enabled) trace_cause(ctx, RedrawRequest);
        ctx->active_ui->redraw_budget = 2u;
    }
}

void wake_up(Context* ctx_arg) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return;
    }
    if (ctx->wake_event_type != 0u) {
        SDL_Event ev = {};
        ev.type = ctx->wake_event_type;
        SDL_PushEvent(&ev);
    } else if (ctx->headless && ctx->active_ui) {
        ctx->active_ui->redraw_budget = 2u;
    }
}

bool wait_events(Context* ctx, SDL_Event* first_event_out, int32_t timeout_ms) noexcept {
    constexpr int kLinuxAtSpiPollSliceMs = 50;
    if (!first_event_out) {
        return false;
    }
    const bool has_caller_deadline = (timeout_ms >= 0);
    const uint64_t caller_deadline = has_caller_deadline
        ? (SDL_GetTicks() + static_cast<uint64_t>(timeout_ms))
        : 0u;

    for (;;) {
        const uint64_t now = SDL_GetTicks();
        const bool has_linux_atspi = ctx && linux_atspi_pump_events(ctx);
        int32_t eff_timeout = -1;
        if (has_caller_deadline) {
            if (now >= caller_deadline) {
                eff_timeout = 0;
            } else {
                const uint64_t rem = caller_deadline - now;
                eff_timeout = (rem > static_cast<uint64_t>(INT32_MAX))
                    ? INT32_MAX
                    : static_cast<int32_t>(rem);
            }
        }
        if (ctx) eff_timeout = idle_gpu_timeout(ctx, now, eff_timeout);
        WindowUiState* caret_ui = ctx ? window_ui(ctx, ctx->ime_active_window) : nullptr;
        if (caret_ui && caret_ui->ime_focused_id != 0u && caret_ui->caret_blink_cycles < 20u) {
            if (!caret_ui->caret_blink_tick) caret_ui->caret_blink_tick = now;
            const uint64_t elapsed = now - caret_ui->caret_blink_tick;
            if (elapsed >= 500) {
                caret_ui->caret_blink_on = !caret_ui->caret_blink_on;
                ++caret_ui->caret_blink_cycles;
                if (caret_ui->caret_blink_cycles == 20u) caret_ui->caret_blink_on = true;
                caret_ui->caret_blink_tick = now;
                caret_ui->redraw_budget = 2;
            }
            const int32_t remaining = elapsed >= 500 ? 500 : int32_t(500 - elapsed);
            if (eff_timeout < 0 || remaining < eff_timeout) eff_timeout = remaining;
        }
        const auto check_window_deadlines = [&](uint64_t tick, int32_t& io_timeout) noexcept {
            if (!ctx) return;
            auto check_ui = [&](WindowUiState& wui) noexcept {
                if (wui.event_pointer_down && wui.pointer_state.kind == PointerKind::Touch &&
                    !wui.touch_passed_slop && !wui.touch_long_press_fired && !wui.touch_used_multiple_fingers &&
                    (wui.event_left_pressed_edge || wui.touch_hold_id != 0u)) {
                    const uint64_t deadline = wui.touch_hold_tick + static_cast<uint64_t>(kTouchLongPressSeconds * 1000.0f);
                    const int32_t remaining = tick < deadline ? static_cast<int32_t>(deadline - tick) : 0;
                    if (remaining == 0 && wui.redraw_budget < 1u) wui.redraw_budget = 1u;
                    if (io_timeout < 0 || remaining < io_timeout) io_timeout = remaining;
                }
                if (wui.tooltip_wake_tick == 0u) return;
                if (tick >= wui.tooltip_wake_tick) {
                    wui.tooltip_wake_tick = 0u;
                    if (wui.redraw_budget < 2u) wui.redraw_budget = 2u;
                } else {
                    const uint64_t diff = wui.tooltip_wake_tick - tick;
                    const int32_t rem = diff > 60000u ? 60000 : static_cast<int32_t>(diff);
                    if (io_timeout < 0 || rem < io_timeout) io_timeout = rem;
                }
            };
            if ((ctx->headless || ctx->claimed_window_count == 0u) && ctx->headless_ui) {
                check_ui(*ctx->headless_ui);
            }
            for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
                ClaimedWindowSlot* slot = ctx->claimed_windows[i];
                if (!slot || !slot->window) continue;
                if (SDL_GetWindowFlags(slot->window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) continue;
                check_ui(slot->ui);
            }
        };
        check_window_deadlines(now, eff_timeout);
        if (needs_redraw(ctx)) return SDL_PollEvent(first_event_out);
        if (ctx) eff_timeout = shader_surface_timeout(ctx, nullptr, true, eff_timeout);

        if (!has_linux_atspi) {
            if (eff_timeout < 0) {
                return SDL_WaitEvent(first_event_out);
            }
            const bool received = SDL_WaitEventTimeout(first_event_out, eff_timeout);
            if (ctx) {
                const uint64_t after = SDL_GetTicks();
                idle_gpu_timeout(ctx, after, 0);
                int32_t dummy_timeout = 0;
                if (!received) check_window_deadlines(after, dummy_timeout);
            }
            return received;
        }

        const int32_t slice_ms = (eff_timeout < 0 || eff_timeout > kLinuxAtSpiPollSliceMs)
            ? kLinuxAtSpiPollSliceMs : eff_timeout;
        const bool received = (slice_ms == 0)
            ? SDL_PollEvent(first_event_out)
            : SDL_WaitEventTimeout(first_event_out, slice_ms);
        (void)linux_atspi_pump_events(ctx);
        const uint64_t after = SDL_GetTicks();
        idle_gpu_timeout(ctx, after, 0);
        int32_t dummy_timeout = 0;
        if (!received) check_window_deadlines(after, dummy_timeout);
        if (received) return true;
        if (needs_redraw(ctx)) return SDL_PollEvent(first_event_out);
        if (has_caller_deadline && after >= caller_deadline) return false;
    }
}

static void touch_track_upsert(WindowUiState* ui, uint64_t finger_id, Vec2 pos, float pressure) noexcept {
    const TouchPoint tp = { .finger_id = finger_id, .pos = pos, .pressure = pressure };
    for (uint32_t i = 0u; i < ui->active_touch_count; ++i) {
        if (ui->active_touch_ids[i] == finger_id) {
            ui->active_touch_points[i] = tp;
            return;
        }
    }
    if (ui->active_touch_count < ETCH_COUNTOF(ui->active_touch_ids)) {
        const uint32_t idx = ui->active_touch_count++;
        ui->active_touch_ids[idx] = finger_id;
        ui->active_touch_points[idx] = tp;
    }
}

static void touch_track_remove(WindowUiState* ui, uint64_t finger_id) noexcept {
    for (uint32_t i = 0u; i < ui->active_touch_count; ++i) {
        if (ui->active_touch_ids[i] == finger_id) {
            for (uint32_t j = i + 1u; j < ui->active_touch_count; ++j) {
                ui->active_touch_ids[j - 1u] = ui->active_touch_ids[j];
                ui->active_touch_points[j - 1u] = ui->active_touch_points[j];
            }
            --ui->active_touch_count;
            ui->active_touch_ids[ui->active_touch_count] = 0u;
            ui->active_touch_points[ui->active_touch_count] = {};
            return;
        }
    }
}

static void update_touch_pinch(WindowUiState& ui, bool motion, bool canceled) noexcept {
    if (ui.native_pinch_seen) return;
    if (ui.active_touch_count != 2u) {
        if (ui.touch_pinch_active) {
            ui.touch_pinch_active = false;
            ui.gesture_phase = canceled ? PointerGesturePhase::Cancel : PointerGesturePhase::End;
        }
        return;
    }
    const Vec2 a = ui.active_touch_points[0].pos, b = ui.active_touch_points[1].pos;
    const float span = std::hypot(b.x - a.x, b.y - a.y);
    ui.touch_pinch_center = (a + b) * 0.5f;
    if (!ui.touch_pinch_active) {
        ui.touch_pinch_active = true;
        ui.gesture_phase = PointerGesturePhase::Begin;
    } else if (motion) {
        const float delta = (span - ui.touch_pinch_prev_dist) / std::fmax(ui.touch_pinch_prev_dist, 1.0f);
        ui.touch_pinch_synth_delta += delta;
        ui.pointer_state.pinch_delta += delta;
        ui.gesture_phase = PointerGesturePhase::Update;
    }
    ui.touch_pinch_prev_dist = span;
}

static void use_native_pinch(WindowUiState& ui) noexcept {
    ui.pointer_state.pinch_delta -= ui.touch_pinch_synth_delta;
    ui.touch_pinch_synth_delta = 0.0f;
    ui.native_pinch_seen = true;
    ui.touch_pinch_active = false;
    ui.touch_used_multiple_fingers = ui.active_touch_count != 0u;
    ui.touch_pinch_center = ui.active_touch_count == 2u
        ? (ui.active_touch_points[0].pos + ui.active_touch_points[1].pos) * 0.5f : ui.event_pointer_pos;
}

void pointer_vel_reset(WindowUiState* ui, Vec2 pos, double t_sec, bool is_sdl) noexcept {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(t_sec)) return;
    ui->pointer_clock_is_sdl = is_sdl;
    ui->pointer_now_sec = t_sec;
    ui->pointer_vel_ring[0] = WindowUiState::PointerVelSample{ pos, t_sec };
    ui->pointer_vel_head = 1u;
    ui->pointer_vel_count = 1u;
}

void pointer_vel_push(WindowUiState* ui, Vec2 pos, double t_sec, bool is_sdl) noexcept {
    if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(t_sec)) return;
    if (ui->pointer_vel_count == 0u || ui->pointer_clock_is_sdl != is_sdl) {
        pointer_vel_reset(ui, pos, t_sec, is_sdl);
        return;
    }
    if (t_sec > ui->pointer_now_sec) ui->pointer_now_sec = t_sec;
    const uint32_t last_idx = (ui->pointer_vel_head + WindowUiState::kPointerVelSamples - 1u) % WindowUiState::kPointerVelSamples;
    const auto& last = ui->pointer_vel_ring[last_idx];
    if (t_sec < last.time_sec) {
        pointer_vel_reset(ui, pos, t_sec, is_sdl);
        return;
    }
    const float dx = pos.x - last.pos.x;
    const float dy = pos.y - last.pos.y;
    if (dx * dx + dy * dy <= 1e-6f) {
        return;
    }
    // Coalesce sub-4ms high-rate mouse bursts so the 8-sample ring always spans the gesture horizon.
    if (ui->pointer_vel_count >= 2u) {
        const uint32_t prev_idx = (ui->pointer_vel_head + WindowUiState::kPointerVelSamples - 2u) % WindowUiState::kPointerVelSamples;
        if ((t_sec - ui->pointer_vel_ring[prev_idx].time_sec) < 0.004) {
            ui->pointer_vel_ring[last_idx] = WindowUiState::PointerVelSample{ pos, t_sec };
            return;
        }
    }
    ui->pointer_vel_ring[ui->pointer_vel_head] = WindowUiState::PointerVelSample{ pos, t_sec };
    ui->pointer_vel_head = (ui->pointer_vel_head + 1u) % WindowUiState::kPointerVelSamples;
    if (ui->pointer_vel_count < WindowUiState::kPointerVelSamples) ++ui->pointer_vel_count;
}

void process_window_event(Context* ctx, const SDL_Event& event) noexcept {
    if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        if (SDL_Window* window = SDL_GetWindowFromID(event.window.windowID)) sync_desktop_window(window, ctx);
    }
    if (ctx->wake_event_type != 0u && event.type == ctx->wake_event_type) {
        request_redraw(ctx);
        return;
    }

    const auto track_left_motion = [](WindowUiState& ui) noexcept {
        if (!ui.event_pointer_down) return;
        const Vec2 origin = ui.has_event_left_press_pos ? ui.event_left_press_pos : ui.left_press_origin;
        const Vec2 delta = ui.event_pointer_pos - origin;
        ui.event_left_max_drag_dist_sq = std::max(ui.event_left_max_drag_dist_sq,
                                                 delta.x * delta.x + delta.y * delta.y);
    };

    const auto clear_forwarded_drag_pointers = [&](const WindowUiState* keep_ui) noexcept {
        for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
            ClaimedWindowSlot* slot = ctx->claimed_windows[i];
            if (!slot || &slot->ui == keep_ui) continue;
            if (slot->ui.drag_forwarded_pointer || slot->ui.has_event_pointer) {
                slot->ui.has_event_pointer = false;
                slot->ui.event_pointer_pos = {-1.0f, -1.0f};
                slot->ui.drag_forwarded_pointer = false;
                if (slot->ui.redraw_budget < 2u) slot->ui.redraw_budget = 2u;
            }
        }
    };

    const auto forward_drag_pointer_to_other_windows = [&](SDL_Window* src_win, float local_x, float local_y, bool is_release) noexcept {
        if (!ctx->drag.active || !src_win) return;
        if (!is_release && ctx->drag.drop_owner_resolved) return;
        int sx = 0, sy = 0;
        const bool have_src_pos = SDL_GetWindowPosition(src_win, &sx, &sy);
        if (is_release && have_src_pos) {
            ctx->drag.drop_screen_pos = { static_cast<float>(sx) + local_x, static_cast<float>(sy) + local_y };
            ctx->drag.has_drop_screen_pos = true;
        }

        const bool src_visible = (SDL_GetWindowFlags(src_win) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) == 0u;
        if (!src_visible) {
            if (!is_release) {
                if (ctx->drag.hover_ui && ctx->drag.hover_ui != ctx->active_ui) {
                    ctx->drag.hover_ui->has_event_pointer = false;
                    ctx->drag.hover_ui->event_pointer_pos = {-1.0f, -1.0f};
                    ctx->drag.hover_ui->drag_forwarded_pointer = false;
                    if (ctx->drag.hover_ui->redraw_budget < 2u) ctx->drag.hover_ui->redraw_budget = 2u;
                }
                ctx->drag.hover_ui = ctx->active_ui;
            } else {
                if (src_win == ctx->drag.source_window && ctx->drag.hover_ui != nullptr) {
                    ctx->drag.drop_owner_ui = ctx->drag.hover_ui;
                } else {
                    ctx->drag.hover_ui = ctx->active_ui;
                    ctx->drag.drop_owner_ui = ctx->active_ui;
                }
                if (ctx->drag.drop_owner_ui == ctx->active_ui) {
                    ctx->drag.drop_logical_pos = ctx->active_ui->event_left_release_pos;
                    ctx->drag.has_drop_logical_pos = ctx->active_ui->has_event_left_release_pos;
                } else if (ctx->drag.drop_owner_ui->has_event_left_release_pos) {
                    ctx->drag.drop_logical_pos = ctx->drag.drop_owner_ui->event_left_release_pos;
                    ctx->drag.has_drop_logical_pos = true;
                } else if (ctx->drag.drop_owner_ui->has_event_pointer) {
                    ctx->drag.drop_logical_pos = ctx->drag.drop_owner_ui->event_pointer_pos;
                    ctx->drag.has_drop_logical_pos = true;
                } else if (ctx->drag.drop_owner_ui->has_pointer) {
                    ctx->drag.drop_logical_pos = ctx->drag.drop_owner_ui->pointer_pos;
                    ctx->drag.has_drop_logical_pos = true;
                } else {
                    ctx->drag.has_drop_logical_pos = false;
                }
                ctx->drag.drop_owner_resolved = true;
                ctx->drag.drop_outside_windows = false;
            }
            return;
        }

        if (!have_src_pos) return;
        const float screen_x = static_cast<float>(sx) + local_x;
        const float screen_y = static_cast<float>(sy) + local_y;

        ClaimedWindowSlot* winner = nullptr;
        float winner_lx = 0.0f, winner_ly = 0.0f;

#if defined(_WIN32)
        HWND os_top_hwnd = nullptr;
        bool os_top_resolved = false;
        if (!ctx->headless) {
            HWND src_hwnd = static_cast<HWND>(SDL_GetPointerProperty(
                SDL_GetWindowProperties(src_win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
            POINT pt = { static_cast<LONG>(std::lround(local_x)), static_cast<LONG>(std::lround(local_y)) };
            if (src_hwnd && ClientToScreen(src_hwnd, &pt)) {
                HWND hit = WindowFromPoint(pt);
                os_top_hwnd = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
                os_top_resolved = true;
            }
        }
#endif

        bool winner_always_top = false;
        uint64_t winner_z = 0u;
        for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
            ClaimedWindowSlot* slot = ctx->claimed_windows[i];
            if (!slot || !slot->window) continue;
            const SDL_WindowFlags flags = SDL_GetWindowFlags(slot->window);
            if ((flags & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)) != 0u) continue;
            int wx = 0, wy = 0, ww = 0, wh = 0;
            if (!SDL_GetWindowPosition(slot->window, &wx, &wy) || !SDL_GetWindowSize(slot->window, &ww, &wh)) continue;
            const float lx = screen_x - static_cast<float>(wx);
            const float ly = screen_y - static_cast<float>(wy);
            if (lx < 0.0f || ly < 0.0f || lx >= static_cast<float>(ww) || ly >= static_cast<float>(wh)) continue;
#if defined(_WIN32)
            if (os_top_resolved) {
                HWND slot_hwnd = static_cast<HWND>(SDL_GetPointerProperty(
                    SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
                if (slot_hwnd && slot_hwnd == os_top_hwnd) {
                    winner = slot;
                    winner_lx = lx;
                    winner_ly = ly;
                    break;
                }
                continue;
            }
#endif
            const bool aot = (flags & SDL_WINDOW_ALWAYS_ON_TOP) != 0u;
            if (!winner || (aot && !winner_always_top) ||
                (aot == winner_always_top && slot->z_order_seq >= winner_z))
            {
                winner = slot;
                winner_lx = lx;
                winner_ly = ly;
                winner_always_top = aot;
                winner_z = slot->z_order_seq;
            }
        }

        const Vec2 winner_logical = winner
            ? window_to_logical_pos_for(ctx, winner->window, winner_lx, winner_ly)
            : Vec2{-1.0f, -1.0f};

        for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
            ClaimedWindowSlot* slot = ctx->claimed_windows[i];
            if (!slot || !slot->window || slot->window == src_win) continue;
            if (slot == winner) {
                slot->ui.event_pointer_pos = winner_logical;
                slot->ui.has_event_pointer = true;
                slot->ui.drag_forwarded_pointer = true;
                if (is_release) {
                    slot->ui.event_pointer_down = false;
                    slot->ui.event_left_released_edge = true;
                    slot->ui.event_left_release_pos = winner_logical;
                    slot->ui.has_event_left_release_pos = true;
                }
                if (slot->ui.redraw_budget < 2u) slot->ui.redraw_budget = 2u;
            } else if (slot->ui.drag_forwarded_pointer || slot->ui.has_event_pointer) {
                slot->ui.has_event_pointer = false;
                slot->ui.event_pointer_pos = {-1.0f, -1.0f};
                slot->ui.drag_forwarded_pointer = false;
                if (slot->ui.redraw_budget < 2u) slot->ui.redraw_budget = 2u;
            }
        }

        ctx->drag.hover_ui = winner ? &winner->ui : nullptr;
        if (is_release) {
            ctx->drag.drop_owner_ui = winner ? &winner->ui : nullptr;
            ctx->drag.drop_owner_resolved = true;
            ctx->drag.drop_outside_windows = (winner == nullptr);
            ctx->drag.drop_logical_pos = winner_logical;
            ctx->drag.has_drop_logical_pos = (winner != nullptr);
        }
    };

    switch (event.type) {
        case SDL_EVENT_MOUSE_MOTION:
            ctx->active_ui->clear_touch_pointer_next_frame = false;
            ctx->active_ui->event_pointer_pos = window_to_logical_pos_for(
                ctx, SDL_GetWindowFromID(event.motion.windowID), event.motion.x, event.motion.y);
            ctx->active_ui->has_event_pointer = true;
            track_left_motion(*ctx->active_ui);
            pointer_vel_push(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                             sdl_event_time_sec(event.common.timestamp), true);
            if (event.motion.which != SDL_PEN_MOUSEID && event.motion.which != SDL_TOUCH_MOUSEID) {
                PointerState& ps = ctx->active_ui->pointer_state;
                ps.kind = PointerKind::Mouse;
                ps.pointer_id = static_cast<uint32_t>(event.motion.which);
                ps.pressure = (event.motion.state != 0u) ? 1.0f : 0.0f;
                ps.tilt_x = 0.0f;
                ps.tilt_y = 0.0f;
                ps.pen_eraser = false;
            }
            forward_drag_pointer_to_other_windows(SDL_GetWindowFromID(event.motion.windowID), event.motion.x, event.motion.y, false);
            request_redraw(ctx);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            ctx->active_ui->clear_touch_pointer_next_frame = false;
            if (event.button.which != SDL_PEN_MOUSEID && event.button.which != SDL_TOUCH_MOUSEID) {
                PointerState& ps = ctx->active_ui->pointer_state;
                ps.kind = PointerKind::Mouse;
                ps.pointer_id = static_cast<uint32_t>(event.button.which);
                ps.pressure = (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) ? 1.0f : 0.0f;
                ps.tilt_x = 0.0f;
                ps.tilt_y = 0.0f;
                ps.pen_eraser = false;
            }
            if (event.button.button == SDL_BUTTON_LEFT) {
                SDL_Window* btn_win = SDL_GetWindowFromID(event.button.windowID);
                const Vec2 pos = window_to_logical_pos_for(ctx, btn_win, event.button.x, event.button.y);
                ctx->active_ui->event_pointer_pos = pos;
                const bool down = (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
                ctx->active_ui->event_pointer_down = down;
                if (down) {
                    ctx->active_ui->event_left_pressed_edge = true;
                    ctx->active_ui->event_left_press_pos = pos;
                    ctx->active_ui->has_event_left_press_pos = true;
                    ctx->active_ui->event_left_max_drag_dist_sq = 0.0f;
                } else {
                    ctx->active_ui->event_left_released_edge = true;
                    ctx->active_ui->event_left_release_pos = pos;
                    ctx->active_ui->has_event_left_release_pos = true;
                }
                ctx->active_ui->has_event_pointer = true;
                if (down) {
                    pointer_vel_reset(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                                      sdl_event_time_sec(event.common.timestamp), true);
                    ctx->active_ui->last_mouse_clicks = (event.button.clicks > 0u) ? event.button.clicks : 1u;
                    ctx->active_ui->caret_blink_on = true;
                    ctx->active_ui->caret_blink_cycles = 0u;
                    ctx->active_ui->caret_blink_tick = SDL_GetTicks();
                } else {
                    pointer_vel_push(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                                     sdl_event_time_sec(event.common.timestamp), true);
                    forward_drag_pointer_to_other_windows(btn_win, event.button.x, event.button.y, true);
                }
                request_redraw(ctx);
            } else if (event.button.button == SDL_BUTTON_MIDDLE) {
                const Vec2 pos = window_to_logical_pos_for(
                    ctx, SDL_GetWindowFromID(event.button.windowID), event.button.x, event.button.y);
                ctx->active_ui->event_pointer_pos = pos;
                ctx->active_ui->has_event_pointer = true;
                const bool mdown = (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
                ctx->active_ui->event_middle_down = mdown;
                if (mdown) {
                    ctx->active_ui->event_middle_pressed_edge = true;
                    ctx->active_ui->event_middle_press_pos = pos;
                    ctx->active_ui->has_event_middle_press_pos = true;
                    ctx->active_ui->middle_press_left_owner =
                        ctx->active_ui->event_left_released_edge && !ctx->active_ui->event_pointer_down
                        ? 0u : ctx->active_ui->active_id;
                } else {
                    ctx->active_ui->event_middle_released_edge = true;
                }
                request_redraw(ctx);
            } else if (event.button.button == SDL_BUTTON_RIGHT) {
                const Vec2 pos = window_to_logical_pos_for(
                    ctx, SDL_GetWindowFromID(event.button.windowID), event.button.x, event.button.y);
                ctx->active_ui->event_pointer_pos = pos;
                ctx->active_ui->has_event_pointer = true;
                const bool rdown = (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
                ctx->active_ui->event_right_down = rdown;
                if (rdown) {
                    ctx->active_ui->event_right_pressed_edge = true;
                    ctx->active_ui->event_right_press_pos = pos;
                    ctx->active_ui->has_event_right_press_pos = true;
                } else {
                    ctx->active_ui->event_right_released_edge = true;
                    ctx->active_ui->event_right_release_pos = pos;
                    ctx->active_ui->has_event_right_release_pos = true;
                }
                request_redraw(ctx);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            ctx->active_ui->clear_touch_pointer_next_frame = false;
            float wx = event.wheel.x;
            float wy = event.wheel.y;
            if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                wx = -wx;
                wy = -wy;
            }
            ctx->active_ui->event_scroll_delta.x += wx;
            ctx->active_ui->event_scroll_delta.y += wy;
            if (std::fabs(wx - std::round(wx)) > 0.01f || std::fabs(wy - std::round(wy)) > 0.01f) {
                ctx->active_ui->pointer_state.precise_scroll = true;
            }
            if (event.wheel.mouse_x >= 0.0f && event.wheel.mouse_y >= 0.0f) {
                ctx->active_ui->event_pointer_pos = window_to_logical_pos_for(
                    ctx, SDL_GetWindowFromID(event.wheel.windowID), event.wheel.mouse_x, event.wheel.mouse_y);
                ctx->active_ui->has_event_pointer = true;
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_PEN_PROXIMITY_IN:
        case SDL_EVENT_PEN_PROXIMITY_OUT: {
            PointerState& ps = ctx->active_ui->pointer_state;
            ps.kind = PointerKind::Pen;
            ps.pointer_id = static_cast<uint32_t>(event.pproximity.which);
            if (event.type == SDL_EVENT_PEN_PROXIMITY_OUT) {
                ps.pressure = 0.0f;
                ps.tilt_x = 0.0f;
                ps.tilt_y = 0.0f;
                ps.pen_eraser = false;
            } else {
                ps.pen_eraser = (event.pproximity.pen_state & SDL_PEN_INPUT_ERASER_TIP) != 0u;
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP: {
            const bool down = (event.type == SDL_EVENT_PEN_DOWN);
            PointerState& ps = ctx->active_ui->pointer_state;
            ps.kind = PointerKind::Pen;
            ps.pointer_id = static_cast<uint32_t>(event.ptouch.which);
            ps.pen_eraser = event.ptouch.eraser || ((event.ptouch.pen_state & SDL_PEN_INPUT_ERASER_TIP) != 0u);
            if (!down) {
                ps.pressure = 0.0f;
            } else if (ps.pressure <= 0.0f) {
                ps.pressure = 1.0f;
            }
            ctx->active_ui->event_pointer_pos = window_to_logical_pos_for(
                ctx, SDL_GetWindowFromID(event.ptouch.windowID), event.ptouch.x, event.ptouch.y);
            ctx->active_ui->has_event_pointer = true;
            ctx->active_ui->event_pointer_down = down;
            if (down) {
                pointer_vel_reset(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                                  sdl_event_time_sec(event.common.timestamp), true);
                ctx->active_ui->event_left_pressed_edge = true;
                ctx->active_ui->event_left_press_pos = ctx->active_ui->event_pointer_pos;
                ctx->active_ui->has_event_left_press_pos = true;
                ctx->active_ui->event_left_max_drag_dist_sq = 0.0f;
                ctx->active_ui->last_mouse_clicks = 1u;
                ctx->active_ui->caret_blink_on = true;
                ctx->active_ui->caret_blink_cycles = 0u;
                ctx->active_ui->caret_blink_tick = SDL_GetTicks();
            } else {
                pointer_vel_push(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                                 sdl_event_time_sec(event.common.timestamp), true);
                ctx->active_ui->event_left_released_edge = true;
                ctx->active_ui->event_left_release_pos = ctx->active_ui->event_pointer_pos;
                ctx->active_ui->has_event_left_release_pos = true;
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_PEN_MOTION: {
            PointerState& ps = ctx->active_ui->pointer_state;
            ps.kind = PointerKind::Pen;
            ps.pointer_id = static_cast<uint32_t>(event.pmotion.which);
            ps.pen_eraser = (event.pmotion.pen_state & SDL_PEN_INPUT_ERASER_TIP) != 0u;
            ctx->active_ui->event_pointer_pos = window_to_logical_pos_for(
                ctx, SDL_GetWindowFromID(event.pmotion.windowID), event.pmotion.x, event.pmotion.y);
            ctx->active_ui->has_event_pointer = true;
            track_left_motion(*ctx->active_ui);
            pointer_vel_push(ctx->active_ui, ctx->active_ui->event_pointer_pos,
                             sdl_event_time_sec(event.common.timestamp), true);
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_PEN_AXIS: {
            PointerState& ps = ctx->active_ui->pointer_state;
            ps.kind = PointerKind::Pen;
            ps.pointer_id = static_cast<uint32_t>(event.paxis.which);
            ps.pen_eraser = (event.paxis.pen_state & SDL_PEN_INPUT_ERASER_TIP) != 0u;
            if (std::isfinite(event.paxis.value)) {
                switch (event.paxis.axis) {
                    case SDL_PEN_AXIS_PRESSURE:
                        ps.pressure = clamp_range(event.paxis.value, 0.0f, 1.0f);
                        break;
                    case SDL_PEN_AXIS_XTILT:
                        ps.tilt_x = clamp_range(event.paxis.value, -90.0f, 90.0f);
                        break;
                    case SDL_PEN_AXIS_YTILT:
                        ps.tilt_y = clamp_range(event.paxis.value, -90.0f, 90.0f);
                        break;
                    default:
                        break;
                }
            }
            if (std::isfinite(event.paxis.x) && std::isfinite(event.paxis.y) &&
                (event.paxis.x != 0.0f || event.paxis.y != 0.0f))
            {
                ctx->active_ui->event_pointer_pos = window_to_logical_pos_for(
                    ctx, SDL_GetWindowFromID(event.paxis.windowID), event.paxis.x, event.paxis.y);
                ctx->active_ui->has_event_pointer = true;
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED: {
            WindowUiState& ui = *ctx->active_ui;
            const uint64_t fid = static_cast<uint64_t>(event.tfinger.fingerID);
            const bool is_down = event.type == SDL_EVENT_FINGER_DOWN;
            const bool canceled = event.type == SDL_EVENT_FINGER_CANCELED;
            const bool is_up = event.type == SDL_EVENT_FINGER_UP || canceled;
            const bool first = is_down && ui.active_touch_count == 0u;
            const bool primary = first || (ui.event_pointer_down && ui.active_touch_count != 0u &&
                ui.active_touch_ids[0] == fid && ui.pointer_state.kind == PointerKind::Touch);
            const bool valid_xy = std::isfinite(event.tfinger.x) && std::isfinite(event.tfinger.y);
            const Vec2 pos = valid_xy
                ? Vec2{event.tfinger.x * static_cast<float>(ui.viewport_w) / ui.dpi_scale,
                       event.tfinger.y * static_cast<float>(ui.viewport_h) / ui.dpi_scale}
                : ui.event_pointer_pos;
            const float pressure = (!is_up && std::isfinite(event.tfinger.pressure))
                ? clamp_range(event.tfinger.pressure, 0.0f, 1.0f) : 0.0f;
            if (is_up) touch_track_remove(&ui, fid);
            else if (valid_xy) touch_track_upsert(&ui, fid, pos, pressure);
            PointerState& ps = ui.pointer_state;
            ps.kind = PointerKind::Touch;
            ps.pointer_id = static_cast<uint32_t>(fid);
            ps.active_touches = ui.active_touch_count;
            ps.pressure = pressure;
            ps.tilt_x = ps.tilt_y = 0.0f;
            ps.pen_eraser = false;
            if (primary && (valid_xy || is_up)) {
                if (valid_xy) {
                    ui.event_pointer_pos = pos;
                    ui.has_event_pointer = true;
                }
                const double time = sdl_event_time_sec(event.common.timestamp);
                if (first) {
                    pointer_vel_reset(&ui, pos, time, true);
                    ui.event_pointer_down = true;
                    ui.event_left_pressed_edge = true;
                    ui.event_left_press_pos = pos;
                    ui.has_event_left_press_pos = true;
                    ui.clear_touch_pointer_next_frame = false;
                    ui.touch_scroll_start_pos = ui.touch_scroll_last_pos = pos;
                    ui.touch_press_motion = {};
                    ui.touch_passed_slop = false;
                    ui.touch_long_press_fired = false;
                    ui.touch_used_multiple_fingers = false;
                    ui.touch_hold_id = 0u;
                    ui.touch_handle_drag_id = 0u;
                    ui.touch_hold_tick = SDL_GetTicks();
                    ui.touch_hold_sec = 0.0f;
                    ui.last_mouse_clicks = 1u;
                    ui.caret_blink_on = true;
                    ui.caret_blink_cycles = 0u;
                    ui.caret_blink_tick = ui.touch_hold_tick;
                } else {
                    pointer_vel_push(&ui, pos, time, true);
                    const Vec2 motion = pos - ui.touch_scroll_start_pos;
                    if (!ui.touch_passed_slop && motion.x * motion.x + motion.y * motion.y >
                            kTouchScrollSlopPx * kTouchScrollSlopPx) {
                        ui.touch_passed_slop = true;
                        ui.touch_press_motion = motion;
                    }
                    if (is_up) {
                        ui.event_pointer_down = false;
                        ui.event_left_released_edge = true;
                        ui.touch_release_pending = true;
                        ui.touch_release_canceled = canceled;
                        ui.clear_touch_pointer_next_frame = true;
                    } else {
                        ui.clear_touch_pointer_next_frame = false;
                    }
                }
            }
            if (ui.active_touch_count > 1u) ui.touch_used_multiple_fingers = true;
            update_touch_pinch(ui, event.type == SDL_EVENT_FINGER_MOTION, canceled);
            if (canceled) ui.gesture_phase = PointerGesturePhase::Cancel;
            if (ui.active_touch_count == 0u && !ui.native_pinch_active)
                ui.native_pinch_seen = false;
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_PINCH_BEGIN:
            use_native_pinch(*ctx->active_ui);
            ctx->active_ui->native_pinch_active = true;
            ctx->active_ui->gesture_phase = PointerGesturePhase::Begin;
            request_redraw(ctx);
            break;
        case SDL_EVENT_PINCH_UPDATE:
            use_native_pinch(*ctx->active_ui);
            ctx->active_ui->native_pinch_active = true;
            ctx->active_ui->gesture_phase = PointerGesturePhase::Update;
            if (std::isfinite(event.pinch.scale)) {
                ctx->active_ui->pointer_state.pinch_delta += (event.pinch.scale - 1.0f);
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_PINCH_END:
            use_native_pinch(*ctx->active_ui);
            ctx->active_ui->native_pinch_active = false;
            ctx->active_ui->native_pinch_seen = ctx->active_ui->active_touch_count != 0u;
            ctx->active_ui->gesture_phase = PointerGesturePhase::End;
            request_redraw(ctx);
            break;
        case SDL_EVENT_TEXT_EDITING: {
            const char* src = event.edit.text ? event.edit.text : "";
            auto& ui = *ctx->active_ui;
            const size_t bytes = std::strlen(src);
            if (!bytes || bytes > kMaxPendingTextBytes || ui.ime_properties.kind == TextInputKind::Password ||
                !ui.ime_preedit.reserve(static_cast<uint32_t>(bytes) + 1u)) {
                clear_ime_composition(ctx);
            } else {
                std::memcpy(ui.ime_preedit.data, src, bytes + 1u);
                ui.ime_preedit.count = static_cast<uint32_t>(bytes);
                ui.ime_owner = ui.focus_id;
                ui.ime_comp_cursor_byte = event.edit.start < 0 ? ui.ime_preedit.count :
                    utf8_codepoint_to_byte_offset(src, ui.ime_preedit.count, event.edit.start);
                ui.ime_comp_sel_len_byte = event.edit.length <= 0 ? 0u :
                    utf8_codepoint_to_byte_offset(src + ui.ime_comp_cursor_byte,
                                                  ui.ime_preedit.count - ui.ime_comp_cursor_byte, event.edit.length);
                accept_ime_native(ui, event.edit.timestamp);
            }
            ctx->active_ui->caret_blink_on = true;
            ctx->active_ui->caret_blink_cycles = 0u;
            ctx->active_ui->caret_blink_tick = SDL_GetTicks();
            ctx->active_ui->pending_ime_comp_edited = true;
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_TEXT_INPUT: {
            clear_ime_composition(ctx);
            if (event.text.text && event.text.text[0] != '\0') {
                push_pending_text_op(
                    ctx,
                    PendingTextOp{ .kind = TextEditOpKind::InsertText },
                    str_cstr(event.text.text));
            }
            ctx->active_ui->caret_blink_on = true;
            ctx->active_ui->caret_blink_cycles = 0u;
            ctx->active_ui->caret_blink_tick = SDL_GetTicks();
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_KEY_DOWN:
            ctx->active_ui->adjustment_keys |= adjustment_bit(event.key.key);
            ctx->active_ui->event_key_mods = sdl_mod_to_etch(event.key.mod);
            if (event.key.key == SDLK_AC_BACK || event.key.scancode == SDL_SCANCODE_AC_BACK) {
                if (!event.key.repeat) {
                    ctx->active_ui->pending_back_pressed = true;
                    request_redraw(ctx);
                }
                break;
            }
            if (event.key.key == SDLK_F12 && !event.key.repeat) {
                ctx->active_ui->debug_hud_open = !ctx->active_ui->debug_hud_open;
                request_redraw(ctx);
                break;
            }
            if (event.key.key == SDLK_F11 && !event.key.repeat && ctx->active_ui->debug_hud_open) {
                ctx->active_ui->debug_wireframe_open = !ctx->active_ui->debug_wireframe_open;
                request_redraw(ctx);
                break;
            }
            if (event.key.key == SDLK_F10 && !event.key.repeat && ctx->active_ui->debug_hud_open) {
                set_time_scale(ctx, ctx->time_scale == 1.f ? .2f : 1.f);
                break;
            }
            if (event.key.key == SDLK_SPACE) {
                ctx->active_ui->space_down = true;
            }
            if (event.key.key == SDLK_ESCAPE && !event.key.repeat) {
                if (ctx->drag.active || ctx->drag.drop_pending) {
                    clear_forwarded_drag_pointers(ctx->active_ui);
                    ctx->drag.active = false;
                    ctx->drag.clear_drop();
                    ctx->drag.hover_ui = nullptr;
                }
                if (ctx->active_ui->marquee_canvas_id != 0u) {
                    if (WidgetState* mws = state_map_find(&ctx->active_ui->states, ctx->active_ui->marquee_canvas_id)) {
                        if (mws->cold) mws->cold->canvas_marquee_active = false;
                    }
                    ctx->active_ui->marquee_canvas_id = 0u;
                }
            }
            if (ctx->active_ui->pending_key_count < kMaxKeyEventsPerFrame) {
                ctx->active_ui->pending_keys[ctx->active_ui->pending_key_count++] = KeyEventEntry{
                    .key = static_cast<uint32_t>(event.key.key),
                    .mods = ctx->active_ui->event_key_mods,
                    .repeat = event.key.repeat,
                    .consumed = event.key.key == SDLK_ESCAPE && ctx->active_ui->ime_preedit.count != 0u,
                };
            }
            ctx->active_ui->caret_blink_on = true;
            ctx->active_ui->caret_blink_cycles = 0u;
            ctx->active_ui->caret_blink_tick = SDL_GetTicks();
            if (ctx->active_ui->ime_preedit.count > 0u) {
                if (event.key.key == SDLK_ESCAPE) {
                    clear_ime_composition(ctx);
                    ctx->active_ui->pending_escape_consumed_by_ime = true;
                    if (!ctx->headless && ctx->active_window) {
                        SDL_ClearComposition(ctx->active_window);
                    }
                }
            } else {
                const WidgetState* tab_ws=state_map_find(&ctx->active_ui->states,ctx->active_ui->focus_id);
                const bool tab_shift = (event.key.mod & SDL_KMOD_SHIFT) != 0u;
                const bool tab_other_mods = (event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0u;
                const bool tab_has_buf = tab_ws && tab_ws->cold && tab_ws->cold->edit_text_buffer != nullptr;
                if (event.key.key == SDLK_TAB && !tab_other_mods &&
                    !(tab_ws && (tab_has_buf || tab_ws->capture_tab_key || tab_ws->suppress_popup_keys || (tab_ws->accept_ghost_on_tab && !tab_shift)))) {
                    ctx->active_ui->pending_tab_delta += tab_shift ? -1 : 1;
                } else {
                    push_pending_text_op(
                        ctx,
                        PendingTextOp{
                            .kind = TextEditOpKind::KeyPress,
                            .mod = event.key.mod,
                            .key = event.key.key,
                        },
                        {});
                }
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_KEY_UP:
            ctx->active_ui->adjustment_keys &= ~adjustment_bit(event.key.key);
            ctx->active_ui->event_key_mods = sdl_mod_to_etch(event.key.mod);
            if (event.key.key == SDLK_SPACE) {
                ctx->active_ui->space_down = false;
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_DROP_BEGIN: {
            WindowUiState& ui = *ctx->active_ui;
            ui.pending_drop_count = 0;
            ui.pending_text_drop_count = 0;
            ui.pending_drop_bytes = 0;
            ui.has_delivered_drop_pos = false;
            ui.os_dragging = true;
            // SDL supplies no coordinates on BEGIN; (0,0) is a real drop location.
            ui.has_os_drop_pos = false;
            ui.os_drop_pos = {};
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_DROP_POSITION:
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_TEXT:
        case SDL_EVENT_DROP_COMPLETE: {
            WindowUiState& ui = *ctx->active_ui;
            ui.os_drop_pos = window_to_logical_pos_for(ctx, ctx->active_window, event.drop.x, event.drop.y);
            ui.has_os_drop_pos = true;
            if (event.type == SDL_EVENT_DROP_COMPLETE) {
                ui.os_dragging = false;
                ui.delivered_drop_pos = ui.os_drop_pos;
                ui.has_delivered_drop_pos = true;
            } else if (event.type == SDL_EVENT_DROP_POSITION) {
                ui.os_dragging = true;
            } else if (event.drop.data) {
                const Str value = str_cstr(event.drop.data);
                if (event.type == SDL_EVENT_DROP_FILE) inject_drop_file(ctx, value, ctx->active_window);
                else inject_drop_text(ctx, value, ctx->active_window);
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            if (!ctx->active_ui->mouse_captured) {
                ctx->active_ui->event_pointer_pos = Vec2{-1.0f, -1.0f};
                ctx->active_ui->has_event_pointer = false;
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            ctx->active_ui->adjustment_keys = 0;
            ctx->active_ui->command_chord = {};
            // Keys already queued before this blur may still go to ordinary
            // input consumers, but cannot arm a new chord after focus is gone.
            for (uint32_t i=0; i<ctx->active_ui->pending_key_count; ++i) ctx->active_ui->pending_keys[i].before_focus_loss=true;
            for (uint32_t i=0; i<ctx->active_ui->frame_key_count; ++i) ctx->active_ui->frame_keys[i].before_focus_loss=true;
            ctx->active_ui->event_pointer_down = false;
            ctx->active_ui->event_middle_down = false;
            ctx->active_ui->event_right_down = false;
            ctx->active_ui->has_event_left_press_pos = false;
            ctx->active_ui->event_left_max_drag_dist_sq = 0.0f;
            ctx->active_ui->has_event_middle_press_pos = false;
            ctx->active_ui->middle_press_left_owner = 0u;
            ctx->active_ui->has_event_right_press_pos = false;
            ctx->active_ui->middle_active_id = 0u;
            ctx->active_ui->event_key_mods = 0u;
            ctx->active_ui->right_active_id = 0u;
            ctx->active_ui->right_drag_exceeded = false;
            ctx->active_ui->pan_canvas_id = 0u;
            if (ctx->active_ui->marquee_canvas_id != 0u) {
                if (WidgetState* mws = state_map_find(&ctx->active_ui->states, ctx->active_ui->marquee_canvas_id)) {
                    if (mws->cold) mws->cold->canvas_marquee_active = false;
                }
                ctx->active_ui->marquee_canvas_id = 0u;
            }
            {
                SDL_Window* kbd_focus = (!ctx->headless && SDL_WasInit(SDL_INIT_VIDEO) != 0u) ? SDL_GetKeyboardFocus() : nullptr;
                const bool focus_in_ctx = (kbd_focus != nullptr && kbd_focus != ctx->active_window &&
                                           find_claimed_slot(ctx, kbd_focus) != nullptr);
                if (!focus_in_ctx) {
                    ctx->drag.active = false;
                    ctx->drag.clear_drop();
                }
            }
            ctx->active_ui->space_down = false;
            ctx->active_ui->active_id = 0u;
            if (ctx->active_ui->active_touch_count > 0u ||
                ctx->active_ui->gesture_phase == PointerGesturePhase::Begin ||
                ctx->active_ui->gesture_phase == PointerGesturePhase::Update)
            {
                ctx->active_ui->gesture_phase = PointerGesturePhase::Cancel;
            }
            if (ctx->active_ui->active_touch_count || ctx->active_ui->touch_scroll_active) {
                ctx->active_ui->touch_release_pending = true;
                ctx->active_ui->touch_release_canceled = true;
                ctx->active_ui->clear_touch_pointer_next_frame = true;
            }
            ctx->active_ui->touch_pinch_active = false;
            ctx->active_ui->native_pinch_active = false;
            ctx->active_ui->native_pinch_seen = false;
            ctx->active_ui->active_touch_count = 0u;
            ctx->active_ui->pointer_state.active_touches = 0u;
            ctx->active_ui->pointer_state.pressure = 0.0f;
            clear_ime_composition(ctx);
            if (ctx->active_ui->mouse_captured) {
                if (ctx->mouse_capture_window == ctx->active_window) { SDL_CaptureMouse(false); ctx->mouse_capture_window = nullptr; }
                ctx->active_ui->mouse_captured = false;
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED:
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
        case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        case SDL_EVENT_WINDOW_MAXIMIZED:
        case SDL_EVENT_WINDOW_RESTORED: {
            if (ctx->active_window && !ctx->headless) {
                sync_window_metrics_from_os(ctx->active_ui, ctx->active_window);
            } else if ((event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                        event.type == SDL_EVENT_WINDOW_METAL_VIEW_RESIZED) &&
                       event.window.data1 > 0 && event.window.data2 > 0)
            {
                ctx->active_ui->viewport_w = static_cast<uint32_t>(event.window.data1);
                ctx->active_ui->viewport_h = static_cast<uint32_t>(event.window.data2);
            }
            if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
                event.type == SDL_EVENT_WINDOW_DISPLAY_CHANGED ||
                event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                event.type == SDL_EVENT_WINDOW_METAL_VIEW_RESIZED)
            {
                if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
                    ctx->atlas.hinted_gc_pending = true;
                }
                ctx->active_ui->applied_ime_rect = {-1, -1, 0, 0};
                ctx->active_ui->applied_ime_cursor = -1;
            }
            if (ctx->active_ui->redraw_budget < 2u) {
                ctx->active_ui->redraw_budget = 2u;
            }
            request_redraw(ctx);
            break;
        }
        case SDL_EVENT_WINDOW_SHOWN:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            if (SDL_Window* zw = SDL_GetWindowFromID(event.window.windowID)) {
                for (uint32_t zi = 0u; zi < ctx->claimed_window_cap; ++zi) {
                    if (ctx->claimed_windows[zi] && ctx->claimed_windows[zi]->window == zw) {
                        ctx->claimed_windows[zi]->z_order_seq = ++ctx->next_window_z_order;
                        break;
                    }
                }
            }
            request_redraw(ctx);
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
            request_redraw(ctx);
            break;
        default:
            break;
    }
}

void release_os_drag_pointer(Context* ctx) noexcept {
    auto& ui = *ctx->active_ui;
    if (ctx->mouse_capture_window == ctx->active_window) {
        SDL_CaptureMouse(false);
        ctx->mouse_capture_window = nullptr;
    }
    ui.mouse_captured = false;
    ui.adjustment_keys = 0;
    ui.event_pointer_down = ui.prev_pointer_down = false;
    ui.event_left_pressed_edge = ui.event_left_released_edge = false;
    ui.left_pressed_this_frame = ui.left_released_this_frame = false;
    ui.has_event_left_press_pos = ui.has_event_left_release_pos = false;
    ui.has_left_press_pos = ui.has_left_release_pos = false;
    ui.has_event_pointer = ui.has_pointer = false;
    if (WidgetState* source = state_map_find(&ui.states, ui.active_id)) {
        source->pressed_down = false;
        source->pressed_this_frame = false;
        source->clicked_this_frame = false;
    }
    ui.active_id = ui.topmost_hovered_id = 0;
    ui.pointer_state.pressure = 0.0f;
    ctx->drag.active = false;
    ctx->drag.clear_drop();
    request_redraw(ctx);
}

bool begin_drag_payload(
    uint32_t source_id,
    uint32_t kind_hash,
    Str label,
    const void* data,
    uint32_t size,
    uint64_t u64,
    uint32_t u32) noexcept
{
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui->prev_pointer_down || kind_hash == 0u ||
        size > (1u << 20) || (size > 0u && !data))
    {
        return false;
    }

    auto& drag = ctx->drag;
    if (size > 64u && size > drag.heap_cap) {
        uint32_t cap = drag.heap_cap ? drag.heap_cap : 128u; while (cap < size) cap *= 2u;
        void* p = std::realloc(drag.heap_buf, cap); if (!p) return false;
        drag.heap_buf = static_cast<uint8_t*>(p); drag.heap_cap = cap;
    }
    const bool same_active_drag = drag.active && !drag.drop_pending &&
        drag.source_id == source_id &&
        drag.source_window == ctx->active_window &&
        drag.kind_hash == kind_hash;
    drag.source_id = source_id;
    drag.source_window = ctx->active_window;
    if (!same_active_drag) {
        drag.hover_ui = ctx->active_ui;
    }
    drag.clear_drop();
    drag.drop_screen_pos = {};
    drag.drop_logical_pos = {};
    drag.kind_hash = kind_hash;
    drag.u64 = u64;
    drag.u32 = u32;
    drag.size = size;
    if (size > 0u) {
        std::memcpy((drag.size > 64u ? drag.heap_buf : drag.inline_buf), data, size);
    }

    uint32_t copy_len = 0u;
    if (label.chars && label.length > 0u) {
        const uint32_t raw_cap = (label.length < (kMaxDragLabelBytes - 1u))
            ? label.length
            : (kMaxDragLabelBytes - 1u);
        copy_len = utf8_clamp_boundary(label.chars, label.length, raw_cap);
        if (copy_len > 0u) {
            std::memcpy(drag.label, label.chars, copy_len);
        }
    }
    drag.label[copy_len] = '\0';
    drag.label_len = copy_len;

    drag.active = true;
    drag.drop_pending = false;
    drag.accepted_this_frame = false;
    request_redraw(ctx);
    return true;
}

bool is_dragging_payload(uint32_t kind_hash) noexcept {
    const Context* ctx = current_context();
    return ctx != nullptr && ctx->drag.active && (kind_hash == 0u || ctx->drag.kind_hash == kind_hash);
}

bool peek_drag_payload(DragPayloadView* out_view, uint32_t kind_hash) noexcept {
    const Context* ctx = current_context();
    if (!ctx || (!ctx->drag.active && !(ctx->drag.drop_pending && !ctx->drag.accepted_this_frame))) {
        return false;
    }
    if (kind_hash != 0u && ctx->drag.kind_hash != kind_hash) {
        return false;
    }
    if (out_view) {
        *out_view = DragPayloadView{
            .kind_hash = ctx->drag.kind_hash,
            .label = (ctx->drag.label_len > 0u) ? Str{ ctx->drag.label, ctx->drag.label_len, false } : Str{},
            .u64 = ctx->drag.u64,
            .u32 = ctx->drag.u32,
            .data = (ctx->drag.size > 0u) ? (ctx->drag.size > 64u ? ctx->drag.heap_buf : ctx->drag.inline_buf) : nullptr,
            .size = ctx->drag.size,
        };
    }
    return true;
}

bool accept_drag_payload(uint32_t target_id, uint32_t kind_hash, DragPayloadView* out_view) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !ctx->drag.drop_pending || ctx->drag.accepted_this_frame || kind_hash == 0u) {
        return false;
    }
    if (ctx->drag.drop_outside_windows ||
        (ctx->drag.drop_owner_ui != nullptr && ctx->drag.drop_owner_ui != ctx->active_ui))
    {
        return false;
    }
    if (ctx->drag.kind_hash != kind_hash) {
        return false;
    }
    if (target_id != 0u) {
        const bool over_target = ctx->drag.has_drop_logical_pos
            ? hitbox_point_reaches_id(
                  ctx->active_ui->hitboxes.data, ctx->active_ui->hitboxes.count,
                  target_id, ctx->drag.drop_logical_pos)
            : (hovered(target_id) ||
               (ctx->active_ui->has_pointer && pointer_over_id(ctx->active_ui, target_id)));
        if (!over_target) {
            return false;
        }
    }
    if (out_view) {
        *out_view = DragPayloadView{
            .kind_hash = ctx->drag.kind_hash,
            .label = (ctx->drag.label_len > 0u) ? Str{ ctx->drag.label, ctx->drag.label_len, false } : Str{},
            .u64 = ctx->drag.u64,
            .u32 = ctx->drag.u32,
            .data = (ctx->drag.size > 0u) ? (ctx->drag.size > 64u ? ctx->drag.heap_buf : ctx->drag.inline_buf) : nullptr,
            .size = ctx->drag.size,
        };
    }
    ctx->drag.clear_drop();
    ctx->drag.accepted_this_frame = true;
    return true;
}

bool set_clipboard_text(const char* utf8_text) noexcept {
    const char* src = utf8_text ? utf8_text : "";
    Context* ctx = current_context();
    clear_local_clipboard_mime_store();
    bool fallback_ok = true;
    if (ctx) {
        const size_t len = std::strlen(src);
        if (len >= static_cast<size_t>(UINT32_MAX)) {
            fallback_ok = false;
        } else {
            const uint32_t need = static_cast<uint32_t>(len) + 1u;
            if (need > ctx->clipboard_fallback_cap) {
                uint32_t new_cap = (ctx->clipboard_fallback_cap > 0u) ? ctx->clipboard_fallback_cap : 128u;
                while (new_cap < need) {
                    if (new_cap > (UINT32_MAX / 2u)) {
                        new_cap = need;
                        break;
                    }
                    new_cap *= 2u;
                }
                char* new_buf = static_cast<char*>(std::realloc(ctx->clipboard_fallback, size_t(new_cap)));
                if (new_buf) {
                    ctx->clipboard_fallback = new_buf;
                    ctx->clipboard_fallback_cap = new_cap;
                } else {
                    fallback_ok = false;
                }
            }
            if (ctx->clipboard_fallback && ctx->clipboard_fallback_cap >= need) {
                if (len > 0u) {
                    std::memcpy(ctx->clipboard_fallback, src, len);
                }
                ctx->clipboard_fallback[len] = '\0';
            }
        }
    }
    if (!ctx || !ctx->headless) {
        return SDL_SetClipboardText(src) && fallback_ok;
    }
    return fallback_ok;
}

Str get_clipboard_text(Arena* arena) noexcept {
    Context* ctx = current_context();
    Arena* dst_arena = arena ? arena : (ctx ? &ctx->frame_arena : nullptr);
    if (!dst_arena) {
        return Str{};
    }
    if (ctx && ctx->headless) {
        if (!ctx->clipboard_fallback || ctx->clipboard_fallback[0] == '\0') {
            return Str{};
        }
        return dst_arena->push_str(ctx->clipboard_fallback, std::strlen(ctx->clipboard_fallback));
    }
    char* sdl_clip = SDL_GetClipboardText();
    if (sdl_clip) {
        const size_t len = std::strlen(sdl_clip);
        const Str out = (len > 0u) ? dst_arena->push_str(sdl_clip, len) : Str{};
        SDL_free(sdl_clip);
        return out;
    }
    if (ctx && ctx->clipboard_fallback && ctx->clipboard_fallback[0] != '\0') {
        return dst_arena->push_str(ctx->clipboard_fallback, std::strlen(ctx->clipboard_fallback));
    }
    return Str{};
}

ClipboardImageData get_clipboard_image(Arena* arena) noexcept {
    Context* ctx = current_context();
    Arena* dst_arena = arena ? arena : (ctx ? &ctx->frame_arena : nullptr);
    if (!dst_arena) {
        return ClipboardImageData{};
    }
    static constexpr const char* kMimes[] = { "image/png", "image/jpeg", "image/webp", "image/bmp" };
    for (const char* mime : kMimes) {
        const Str mime_str = str_cstr(mime);
        if (!has_clipboard_mime(mime_str)) {
            continue;
        }
        const ClipboardMimeData data = get_clipboard_mime(mime_str, dst_arena);
        if (data.bytes && data.size_bytes > 0u) {
            return ClipboardImageData{
                .bytes = data.bytes,
                .size_bytes = data.size_bytes,
                .mime_type = mime_str,
            };
        }
    }
    return ClipboardImageData{};
}

bool hovered(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (element_id == 0u || !ctx || !ctx->active_ui->layout) {
        return false;
    }
    WindowUiState* ui = ctx->active_ui;
    if (ui->pointer_state.kind != PointerKind::Touch && ui->active_id != 0u && ui->active_id != element_id) {
        return false;
    }
    if (element_id == ui->hovered_span_id) {
        return true;
    }
    if (!pointer_over_id(ui, element_id)) {
        return false;
    }
    if (const WidgetState* ws = state_map_find(&ui->states, element_id)) {
        if (ws->is_text_span) {
            return ws->span_hovered;
        }
    }
    return true;
}

uint32_t topmost_hovered_id() noexcept {
    const Context* ctx = current_context();
    return (ctx && ctx->active_ui) ? ctx->active_ui->topmost_hovered_id : 0u;
}

bool clicked_without_drag(uint32_t element_id, float max_drag_px) noexcept {
    if (!clicked(element_id)) return false;
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return false;
    const float th = (std::isfinite(max_drag_px) && max_drag_px > 0.0f) ? max_drag_px : 0.0f;
    return ctx->active_ui->last_released_drag_dist_sq <= (th * th);
}

bool pressed(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    return ws != nullptr && ws->pressed_down;
}

bool clicked(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    return (ctx->in_frame && a11y_take(element_id,A11yAction::Press)) || (ws != nullptr && ws->clicked_this_frame);
}

bool active(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    return ctx != nullptr && element_id != 0u && ctx->active_ui->active_id == element_id;
}

uint32_t active_id() noexcept {
    Context* ctx = current_context();
    return ctx ? ctx->active_ui->active_id : 0u;
}

void set_active(uint32_t element_id) noexcept {
    if (Context* ctx = current_context()) {
        ctx->active_ui->active_id = element_id;
        request_redraw(ctx);
    }
}

bool focused(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    return ctx != nullptr && element_id != 0u && ctx->active_ui->focus_id == element_id;
}

uint32_t focused_id() noexcept {
    Context* ctx = current_context();
    return ctx ? ctx->active_ui->focus_id : 0u;
}

void request_focus(uint32_t element_id) noexcept {
    if (Context* ctx = current_context()) {
        if (element_id != ctx->active_ui->focus_id) {
            ctx->active_ui->command_chord = {};
            clear_ime_composition(ctx);
        }
        ctx->active_ui->focus_id = element_id;
        ctx->active_ui->caret_blink_on = true;
        ctx->active_ui->caret_blink_cycles = 0u;
        ctx->active_ui->caret_blink_tick = SDL_GetTicks();
        request_redraw(ctx);
    }
}

void set_cursor(Cursor cursor) noexcept {
    if (Context* ctx = current_context()) {
        ctx->active_ui->desired_cursor = cursor;
    }
}

uint16_t key_mods() noexcept {
    const Context* ctx = current_context();
    return ctx ? ctx->active_ui->frame_key_mods : uint16_t(Mod_None);
}

bool key_pressed(uint32_t keycode, bool include_repeat) noexcept {
    const Context* ctx = current_context();
    if (!ctx || keycode == 0u) {
        return false;
    }
    for (uint32_t i = 0u; i < ctx->active_ui->frame_key_count; ++i) {
        const KeyEventEntry& ev = ctx->active_ui->frame_keys[i];
        if (!ev.consumed && ev.key == keycode && (include_repeat || !ev.repeat)) {
            return true;
        }
    }
    return false;
}

bool consume_key_pressed(uint32_t keycode, bool include_repeat) noexcept {
    Context* ctx = current_context();
    if (!ctx || keycode == 0u) {
        return false;
    }
    for (uint32_t i = 0u; i < ctx->active_ui->frame_key_count; ++i) {
        KeyEventEntry& ev = ctx->active_ui->frame_keys[i];
        if (!ev.consumed && ev.key == keycode && (include_repeat || !ev.repeat)) {
            ev.consumed = true;
            return true;
        }
    }
    return false;
}

uint32_t frame_key_count() noexcept {
    const Context* ctx = current_context();
    return (ctx && ctx->active_ui) ? ctx->active_ui->frame_key_count : 0u;
}

bool frame_key_at(uint32_t index, FrameKeyEvent* out_event) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !out_event || index >= ctx->active_ui->frame_key_count) {
        return false;
    }
    const KeyEventEntry& ev = ctx->active_ui->frame_keys[index];
    *out_event = { ev.key, ev.mods, ev.repeat, ev.consumed };
    return true;
}

bool consume_frame_key_at(uint32_t index) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || index >= ctx->active_ui->frame_key_count) {
        return false;
    }
    KeyEventEntry& ev = ctx->active_ui->frame_keys[index];
    if (ev.consumed) return false;
    ev.consumed = true;
    return true;
}

static bool match_shortcut(uint16_t required_mods, uint32_t keycode, bool allow_when_typing, bool consume) noexcept {
    Context* ctx = current_context();
    if (!ctx || keycode == 0u) {
        return false;
    }
    if (ctx->active_ui->modal_scope && !focus_scope_contains(*ctx->active_ui, ctx->active_ui->modal_scope)) return false;
    if (!allow_when_typing) {
        if (ctx->active_ui->ime_preedit.count > 0u) {
            return false;
        }
        if (ctx->active_ui->focus_id != 0u) {
            const WidgetState* fws = state_map_find(&ctx->active_ui->states, ctx->active_ui->focus_id);
            if (fws && fws->is_text_input_writable && (fws->last_seen_frame + 1u >= ctx->active_ui->frame_index)) {
                return false;
            }
        }
    }
    constexpr uint16_t kModMask = static_cast<uint16_t>(Mod_Shift | Mod_Ctrl | Mod_Alt | Mod_Super);
    for (uint32_t i = 0u; i < ctx->active_ui->frame_key_count; ++i) {
        KeyEventEntry& ev = ctx->active_ui->frame_keys[i];
        if (!ev.consumed && !ev.repeat && ev.key == keycode && (ev.mods & kModMask) == required_mods) {
            if (consume) ev.consumed = true;
            return true;
        }
    }
    return false;
}

bool shortcut(uint16_t required_mods, uint32_t keycode, bool allow_when_typing) noexcept {
    return match_shortcut(required_mods, keycode, allow_when_typing, false);
}

bool consume_shortcut(uint16_t required_mods, uint32_t keycode, bool allow_when_typing) noexcept {
    return match_shortcut(required_mods, keycode, allow_when_typing, true);
}

Vec2 pointer_pos() noexcept {
    const Context* ctx = current_context();
    return ctx ? ctx->active_ui->pointer_pos : Vec2{-1.0f, -1.0f};
}

Vec2 pointer_delta() noexcept {
    const Context* ctx = current_context();
    return ctx ? ctx->active_ui->pointer_delta : Vec2{0.0f, 0.0f};
}

Vec2 pointer_velocity() noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui) return {};
    const WindowUiState& ui = *ctx->active_ui;
    if (ui.pointer_vel_count < 2u) return {};
    constexpr double kMinWindowSec = 0.008;
    constexpr double kMaxWindowSec = 0.090;
    const uint32_t newest_idx = (ui.pointer_vel_head + WindowUiState::kPointerVelSamples - 1u) % WindowUiState::kPointerVelSamples;
    const auto& newest = ui.pointer_vel_ring[newest_idx];
    const double now = (ui.pointer_now_sec > newest.time_sec) ? ui.pointer_now_sec : newest.time_sec;
    // Stationary guard: zero velocity if the pointer paused for > 90 ms before query/release.
    if ((now - newest.time_sec) > kMaxWindowSec) return {};
    int32_t anchor_i = -1;
    for (uint32_t back = 1u; back < ui.pointer_vel_count; ++back) {
        const uint32_t idx = (ui.pointer_vel_head + WindowUiState::kPointerVelSamples - 1u - back) % WindowUiState::kPointerVelSamples;
        const auto& s = ui.pointer_vel_ring[idx];
        const double age_from_now = now - s.time_sec;
        const double span = newest.time_sec - s.time_sec;
        if (age_from_now > kMaxWindowSec || span > kMaxWindowSec) break;
        if (span >= kMinWindowSec) anchor_i = static_cast<int32_t>(idx);
    }
    if (anchor_i < 0) return {};
    const auto& anchor = ui.pointer_vel_ring[anchor_i];
    const double dt = newest.time_sec - anchor.time_sec;
    if (dt < kMinWindowSec) return {};
    const float vx = static_cast<float>((newest.pos.x - anchor.pos.x) / dt);
    const float vy = static_cast<float>((newest.pos.y - anchor.pos.y) / dt);
    return (std::isfinite(vx) && std::isfinite(vy)) ? Vec2{vx, vy} : Vec2{};
}

bool long_press_triggered(uint32_t id) noexcept {
    const Context* ctx = current_context();
    return id != 0u && ctx && ctx->in_frame && ctx->active_ui->long_press_triggered_id == id;
}

bool back_button_pressed(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx && ctx->active_ui && ctx->active_ui->frame_back_pressed;
}

bool consume_back_button(Context* ctx_arg) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!back_button_pressed(ctx)) return false;
    ctx->active_ui->frame_back_pressed = false;
    return true;
}

PointerState pointer_state(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return {};
    }
    const WindowUiState* ui = ctx->active_ui
        ? ctx->active_ui
        : (ctx->headless ? ctx->headless_ui : window_ui(ctx, nullptr));
    return ui ? ui->pointer_state : PointerState{};
}

PointerGesturePhase pointer_gesture_phase(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return PointerGesturePhase::None;
    }
    const WindowUiState* ui = ctx->active_ui
        ? ctx->active_ui
        : (ctx->headless ? ctx->headless_ui : window_ui(ctx, nullptr));
    return ui ? ui->gesture_phase : PointerGesturePhase::None;
}

uint32_t active_touch_points(TouchPoint* out_points, uint32_t max_points, const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return 0u;
    }
    const WindowUiState* ui = ctx->active_ui
        ? ctx->active_ui
        : (ctx->headless ? ctx->headless_ui : window_ui(ctx, nullptr));
    if (!ui) {
        return 0u;
    }
    const uint32_t total = ui->active_touch_count;
    if (!out_points || max_points == 0u) {
        return total;
    }
    const uint32_t copy_n = (total < max_points) ? total : max_points;
    if (copy_n > 0u) {
        std::memcpy(out_points, ui->active_touch_points, static_cast<size_t>(copy_n) * sizeof(TouchPoint));
    }
    return copy_n;
}

bool right_clicked(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    return ws != nullptr && ws->right_clicked_this_frame;
}

bool right_clicked_anywhere() noexcept {
    const Context* ctx = current_context();
    return ctx != nullptr && ctx->active_ui->right_clicked_any_this_frame;
}

bool double_clicked(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    return ws != nullptr && ws->double_clicked_this_frame;
}

bool dragging(uint32_t element_id, float threshold_px) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u || ctx->active_ui->active_id != element_id) {
        return false;
    }
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, element_id);
    if (!ws || !ws->pressed_down) {
        return false;
    }
    const float th = (threshold_px > 0.0f) ? threshold_px : 0.0f;
    return ctx->active_ui->left_max_drag_dist_sq >= (th * th);
}

// Resolve keyboard ownership from the complete stack painted on the previous frame.
// Unregistered callers (including native popups) retain their own scope policy.
bool overlay_accepts_keyboard(uint32_t id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !id) return false;
    const auto& ui = *ctx->active_ui;
    const auto& layers = ui.prev_external_overlays;
    const WindowUiState::ExternalOverlay* top = nullptr;
    bool registered = false;
    for (const auto& layer : std::span(layers.data, layers.count)) {
        if (layer.id == id) registered = true;
        if (layer.blocks_escape && (!top || layer.z_index >= top->z_index)) top = &layer;
    }
    return !registered || (!ui.popup_count && top && top->id == id &&
                           (!ui.prev_top_modal_id || ui.prev_top_modal_z <= top->z_index));
}

bool should_close_popover(uint32_t popover_id, uint32_t trigger_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui->layout || popover_id == 0u || ctx->active_ui->frame_index <= 1u) {
        return false;
    }
    const WidgetState* pop_ws = state_map_find(&ctx->active_ui->states, popover_id);
    if (!pop_ws) {
        return false;
    }
    const bool seen_prev_frame =
        (pop_ws->last_seen_frame == (ctx->active_ui->frame_index - 1u)) ||
        (pop_ws->last_seen_frame == ctx->active_ui->frame_index && pop_ws->prev_seen_frame == (ctx->active_ui->frame_index - 1u));
    if (!seen_prev_frame) {
        return false;
    }
    auto drop_overlay = [&]() noexcept {
        auto& u = *ctx->active_ui;
        auto& overlays = u.external_overlays;
        for (uint32_t i = 0u; i < overlays.count; ++i) {
            if (overlays.data[i].id == popover_id) {
                --overlays.count;
                if (i < overlays.count) std::memmove(overlays.data + i, overlays.data + i + 1,
                                                    (overlays.count - i) * sizeof(*overlays.data));
                break;
            }
        }
    };
    auto& ui = *ctx->active_ui;
    if ((back_button_pressed(ctx) || key_pressed(SDLK_ESCAPE, false)) && !overlay_accepts_keyboard(popover_id)) return false;
    if (consume_back_button(ctx) ||
        (!ui.frame_escape_consumed_by_ime && consume_key_pressed(SDLK_ESCAPE, false))) {
        drop_overlay();
        return true;
    }
    if (!ctx->active_ui->left_pressed_this_frame && !ctx->active_ui->right_pressed_this_frame) {
        return false;
    }
    const Vec2 point = ui.left_pressed_this_frame ? ui.left_press_pos : ui.pointer_pos;
    const bool moved = point.x != ui.pointer_pos.x || point.y != ui.pointer_pos.y;
    const auto is_over_elem = [&](uint32_t id, const WidgetState* ws) noexcept -> bool {
        if (moved ? hitbox_point_reaches_id(ui.hitboxes.data, ui.hitboxes.count, id, point) : pointer_over_id(&ui, id)) {
            return true;
        }
        return ws && ws->last_seen_frame + 1u >= ui.frame_index &&
            ws->last_box_logical.w > 0.0f && ws->last_box_logical.h > 0.0f && ws->last_box_logical.contains(point);
    };
    if (is_over_elem(popover_id, pop_ws) || (trigger_id && is_over_elem(trigger_id, state_map_find(&ui.states, trigger_id)))) {
        return false;
    }
    if (ui.left_pressed_this_frame && ui.blocked_press_focus && ui.modal_count) {
        auto& scope = ui.modal_scopes[ui.modal_count - 1];
        if (scope.id == popover_id || scope.container == popover_id) scope.pending_dismiss_focus = ui.blocked_press_focus;
    }
    drop_overlay();
    return true;
}

std::span<const Str> dropped_files() noexcept {
    const Context* ctx = current_context();
    if (!ctx || ctx->active_ui->frame_drop_count == 0u) {
        return {};
    }
    return std::span<const Str>(ctx->active_ui->frame_drops, ctx->active_ui->frame_drop_count);
}

} // namespace etch
