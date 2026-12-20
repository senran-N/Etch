// Desktop UI controls sharing layout, StateMap input, and Prim batching.
#include "etch_internal.h"

namespace etch {

bool desktop_frame(uint32_t id) noexcept { Context* c = current_context(); return c && c->in_frame && id; }

namespace {
bool consume_menu_enter() noexcept {
    auto& ui = *current_context()->active_ui;
    bool consumed = false;
    for (KeyEventEntry& key : std::span(ui.frame_keys, ui.frame_key_count)) {
        if (!key.consumed && !key.repeat && (key.key == SDLK_RETURN || key.key == SDLK_KP_ENTER)) {
            key.consumed = true;
            consumed = true;
        }
    }
    return consumed;
}
bool desktop_activate(uint32_t id, bool disabled, bool consume_enter = false) noexcept {
    auto& ui = *current_context()->active_ui;
    if (disabled && focused(id)) request_focus(0);
    if (!disabled && hovered(id)) set_cursor(Cursor::Hand);
    return !disabled && (clicked(id) || (focused(id) && ui.ime_preedit.count == 0u && !ui.frame_escape_consumed_by_ime &&
        ((consume_enter ? consume_menu_enter() : (key_pressed(SDLK_RETURN) || key_pressed(SDLK_KP_ENTER))) ||
         key_pressed(SDLK_SPACE))));
}
Color desktop_bg(uint32_t id, Color bg, bool disabled) noexcept {
    const Theme& thm = active_theme(current_context());
    if (disabled) return bg.a > 0u ? thm.surface_disabled : Color{};
    if (hovered(id)) set_cursor(Cursor::Hand);
    const auto [hover, press] = interaction_feedback(id);
    Color overlay = thm.text_primary;
    overlay.a = uint8_t(std::fmin(51.f,std::fmax(0.f,26*hover+25*press)));
    return Color::blend_over(bg, overlay);
}
void desktop_label(Str label, float size, uint16_t font, Color color = Color::theme_auto()) noexcept {
    text(label, {.color=color, .font_size_px=size, .font_id=font, .wrap=false});
}
float desktop_snap(float value, float lo, float hi, float step) noexcept {
    if (step > 0) value = lo + std::round((value-lo)/step)*step;
    return clamp_range(value,lo,hi);
}
// A non-grid upper bound is a separate stop. For an off-grid starting
// value, take the adjacent tick in the requested direction.
float slider_nudge(float value, float lo, float hi, float step, float delta) noexcept {
    if (!(step > 0.f)) return clamp_range(value + delta, lo, hi);
    const double tick = std::round((double(value) - lo) / step);
    const float nearest = lo + float(tick) * step;
    const bool above = delta > 0.f;
    if (above ? nearest > value : nearest < value) {
        // Decimal input and the corresponding float grid point can differ by one ULP.
        if (std::nextafter(value, nearest) != nearest) return clamp_range(nearest, lo, hi);
    }
    const float next = lo + float(tick + (above ? 1.0 : -1.0)) * step;
    return clamp_range(next, lo, hi);
}
const char* desktop_format(const char* fmt) noexcept {
    if (!fmt || *fmt++ != '%') return "%.2f";
    if (*fmt == '.') { ++fmt; unsigned digits = 0; while (*fmt >= '0' && *fmt <= '9' && digits < 2) { ++fmt; ++digits; } }
    return ((*fmt == 'f' || *fmt == 'g' || *fmt == 'e') && fmt[1] == '\0') ? nullptr : "%.2f";
}
struct SliderTrackOpts {
    Color track_color = Color::theme_auto();
    Color thumb_color = Color::theme_auto();
    float track_height_px = 4.0f;
    float thumb_size_px = 14.0f;
    bool show_value = true;
    bool vertical = false;
    float* upper = nullptr;
    Str lower_label{}, upper_label{};
    float track_radius_px = -1.0f;
    float thumb_radius_px = -1.0f;
    Color hover_fill_color = Color::theme_auto();
    Color active_fill_color = Color::theme_auto();
    Color hover_thumb_color = Color::theme_auto();
    Color active_thumb_color = Color::theme_auto();
    Color thumb_border_color = Color::theme_auto();
    Color focus_ring_color = Color::theme_auto();
    float thumb_border_width_px = 1.0f;
};
uint32_t thumb_id(uint32_t id, bool upper) noexcept { return id_index(id, upper ? 0x5172u : 0x5171u); }
struct SliderRail { float start, travel; };
SliderRail slider_rail(float width, float thumb, bool rtl) noexcept {
    const float half = thumb * .5f;
    const float travel = std::fmax(0.f, width - thumb);
    return rtl ? SliderRail{width - half, -travel} : SliderRail{half, travel};
}
bool desktop_number(uint32_t id, Str label, float* value, float lo, float hi, float step, float speed,
    const char* format, Sizing width, float height, bool disabled, bool is_slider, Color bg, Color fill, Color fg,
    const SliderTrackOpts* track_opts = nullptr) noexcept {
    auto& ui = *current_context()->active_ui;
    if (disabled && focused(id)) request_focus(0);
    // Normalizing external state isn't an edit; only user input reports a change.
    if (is_slider) *value = clamp_range(*value, lo, hi);
    float* const lower = value;
    float* const upper = track_opts ? track_opts->upper : nullptr;
    const auto lower_id = upper ? thumb_id(id, false) : id;
    const auto upper_id = upper ? thumb_id(id, true) : 0u;
    if (upper) {
        *upper = clamp_range(*upper, *lower, hi);
        if (disabled && (focused(lower_id) || focused(upper_id))) request_focus(0);
        if (focused(upper_id)) value = upper;
    }
    const float before = *lower, before_upper = upper ? *upper : 0.f;
    const auto nudge = [&](float delta) noexcept {
        *value = is_slider ? slider_nudge(*value, lo, hi, step, delta)
                           : desktop_snap(*value + delta, lo, hi, step);
    };
    PendingA11yAction command={};
    if(!disabled) {
        const float delta=step>0?step:(hi-lo)*.05f;
        const auto adjust = [&](uint32_t target, float* scalar) {
          value = scalar;
          while (a11y_take_any(target,140u,&command)) {
            if(command.action==A11yAction::Increment) nudge(delta);
            else if(command.action==A11yAction::Decrement) nudge(-delta);
            else *value = is_slider && command.number >= hi ? hi : desktop_snap(command.number,lo,hi,step);
          }
        };
        adjust(lower_id, lower);
        if (upper) {
            *lower = std::fmin(*lower, *upper);
            adjust(upper_id, upper);
            *upper = std::fmax(*upper, *lower);
            value = focused(upper_id) ? upper : lower;
        }
    }
    if (ui.drag_edit_pending_id == id) {
        if (!disabled) {
            char* end = nullptr; const float parsed = std::strtof(ui.drag_edit_pending_buf,&end);
            if (end != ui.drag_edit_pending_buf && *end == '\0' && std::isfinite(parsed)) *value = desktop_snap(parsed,lo,hi,step);
        }
        ui.drag_edit_pending_id = 0;
    }
    bool started = false;
    if (!upper && !disabled && (!ui.drag_edit_id || !focused(ui.drag_edit_id)) && (double_clicked(id) ||
        (focused(id) && ui.ime_preedit.count == 0u && !ui.frame_escape_consumed_by_ime && (key_pressed(SDLK_RETURN) || key_pressed(SDLK_KP_ENTER))))) {
        if (ui.drag_edit_id != 0u && ui.drag_edit_id != id) {
            ui.drag_edit_pending_id = ui.drag_edit_id;
            std::memcpy(ui.drag_edit_pending_buf, ui.drag_edit_buf, sizeof(ui.drag_edit_buf));
        }
        started = true; ui.drag_edit_id = id;
        std::snprintf(ui.drag_edit_buf, sizeof(ui.drag_edit_buf), "%.9g", double(*value));
        ui.drag_edit_len = uint32_t(std::strlen(ui.drag_edit_buf));
        request_focus(id); set_text_selection(id,0,ui.drag_edit_len);
        // The activation Enter belongs to the control, not the new editor.
        for (uint32_t i=0;i<ui.frame_text_op_count;++i)
            if (ui.frame_text_ops[i].kind == TextEditOpKind::KeyPress &&
                (ui.frame_text_ops[i].key == SDLK_RETURN || ui.frame_text_ops[i].key == SDLK_KP_ENTER)) ui.frame_text_ops[i].key = 0;
    }
    if (ui.drag_edit_id == id) {
        const bool cancel = !ui.frame_escape_consumed_by_ime && key_pressed(SDLK_ESCAPE);
        const bool outside_or_blur = !started && !cancel && ((ui.left_pressed_this_frame && !element_bounds(id).contains(pointer_pos())) || !focused(id));
        if (cancel || outside_or_blur || disabled) {
            if (outside_or_blur && !disabled) {
                char* end = nullptr; const float parsed = std::strtof(ui.drag_edit_buf,&end);
                if (end != ui.drag_edit_buf && *end == '\0' && std::isfinite(parsed)) *value = desktop_snap(parsed,lo,hi,step);
            }
            ui.drag_edit_id = 0; if (focused(id) && (cancel || disabled)) request_focus(0);
        } else {
            ui.drag_edit_seen_frame = ui.frame_index;
            const auto r = text_input({.id=id,.buffer=ui.drag_edit_buf,.capacity=64,.width=width,.height=Sizing::fixed(height),.padding=Padding::xy(8,3)});
            ui.drag_edit_len = r.byte_length;
            if (started) set_text_selection(id,0,ui.drag_edit_len);
            else if (r.submitted && !disabled) {
                char* end = nullptr; const float parsed = std::strtof(ui.drag_edit_buf,&end);
                if (end != ui.drag_edit_buf && *end == '\0' && std::isfinite(parsed)) *value = desktop_snap(parsed,lo,hi,step);
                ui.drag_edit_id = 0; request_focus(0);
                return *value != before;
            }
            return false;
        }
    }
    Context* ctx = current_context();
    const bool rtl = (ctx && ctx->effective_layout_direction == LayoutDirection::Rtl);
    const bool vertical = track_opts && track_opts->vertical;
    const bool header = track_opts && ((label.chars && label.length) || track_opts->show_value);
    constexpr float header_px = 16.f; // 14px label + 2px gap, outside the rail
    const float thumb_sz = track_opts && std::isfinite(track_opts->thumb_size_px) && track_opts->thumb_size_px > 0.f
        ? track_opts->thumb_size_px : 14.f;
    const auto feedback = track_opts && !disabled ? interaction_feedback(id) : InteractionFeedback{};
    const float hover_scale = 1.f + .12f * feedback.hover;
    if (!disabled) {
        if (active(id) && (ui.prev_pointer_down || ui.left_pressed_this_frame)) {
            const bool begin_scrub = ui.left_pressed_this_frame || ui.scrub_id != id;
            if (begin_scrub) {
                ui.scrub_id = id;
                if (!is_slider) ui.scrub_value = *value;
            }
            if (track_opts) {
                const Rect r = element_bounds(id);
                const float top = header ? header_px : 0.f;
                const auto rail = slider_rail(vertical ? r.h - top : r.w, thumb_sz, vertical || rtl);
                const auto position = [&](Vec2 pos) { return vertical ? pos.y - r.y - top : pos.x - r.x; };
                bool seek = (vertical ? pointer_delta().y : pointer_delta().x) != 0.f;
                if (upper) {
                    if (begin_scrub) {
                        const float mid = (*lower - lo + (*upper - *lower) * .5f) / (hi - lo);
                        const bool high = (position(ui.left_press_origin) - rail.start - mid * rail.travel) * rail.travel > 0.f;
                        request_focus(high ? upper_id : lower_id);
                    }
                    value = focused(upper_id) ? upper : lower;
                }
                if (begin_scrub) {
                    const float fraction = clamp_range((*value - lo) / (hi - lo), 0.f, 1.f);
                    const float center = rail.start + fraction * rail.travel;
                    const float offset = position(ui.left_press_origin) - center;
                    const bool grabbed = std::fabs(offset) <= thumb_sz * hover_scale * .5f;
                    ui.slider_grab_offset_px = grabbed ? offset : 0.f;
                    seek = !grabbed || position(pointer_pos()) != position(ui.left_press_origin);
                }
                if (seek && rail.travel != 0.f) {
                    const float x = position(pointer_pos()) - ui.slider_grab_offset_px;
                    const float t = clamp_range((x - rail.start) / rail.travel, 0.f, 1.f);
                    *value = t >= 1.f ? hi : desktop_snap(lo + (hi - lo) * t, lo, hi, step);
                }
            } else if (is_slider) {
                const Rect r = element_bounds(id);
                if (r.w > 0) {
                    const float norm = clamp_range((pointer_pos().x - r.x) / r.w, 0.0f, 1.0f);
                    const float t = rtl ? (1.0f - norm) : norm;
                    *value = t >= 1.f ? hi : desktop_snap(lo + (hi - lo) * t, lo, hi, step);
                }
            } else if (dragging(id)) {
                float multiplier = (key_mods() & Mod_Shift) ? .1f : (key_mods() & Mod_Ctrl) ? 10.f : 1.f;
                ui.scrub_value = clamp_range(ui.scrub_value+pointer_delta().x*speed*multiplier,lo,hi);
                *value = desktop_snap(ui.scrub_value,lo,hi,step);
            }
        }
        if (focused(lower_id) || (upper && focused(upper_id))) {
            const float increment = step > 0 ? step : (is_slider ? (hi-lo)*.01f : speed);
            const float dir = (is_slider && rtl) ? -1.0f : 1.0f;
            if (key_pressed(SDLK_LEFT,true)) nudge(-increment * dir);
            if (key_pressed(SDLK_RIGHT,true)) nudge(increment * dir);
            if (is_slider && key_pressed(SDLK_UP,true)) nudge(increment);
            if (is_slider && key_pressed(SDLK_DOWN,true)) nudge(-increment);
            if (is_slider) {
                // One tenth of the range, rounded to a whole number of stops.
                const auto page = [&](int direction) noexcept {
                    const double span = double(hi) - lo;
                    const double distance = step > 0.f ? step * std::max(1., std::round(span / (10. * step))) : span * .1;
                    const double target = *value + direction * distance;
                    *value = target >= hi ? hi : target <= lo ? lo : desktop_snap(float(target), lo, hi, step);
                };
                if (key_pressed(SDLK_PAGEUP,true)) page(1);
                if (key_pressed(SDLK_PAGEDOWN,true)) page(-1);
            }
            if (key_pressed(SDLK_HOME)) *value = lo;
            if (key_pressed(SDLK_END)) *value = hi;
        }
    }
    if (upper && *lower > *upper) *value = value == upper ? *lower : *upper;
    const Theme& thm = active_theme(ctx);
    bg = resolve_theme_color(bg, thm.surface_control);
    fill = resolve_theme_color(fill, thm.accent);
    fg = resolve_theme_color(fg, disabled ? thm.text_disabled : thm.text_primary);
    char number[64]; const char* fallback = desktop_format(format);
    std::snprintf(number,sizeof(number),fallback ? fallback : format,double(*lower));

    if (is_slider && track_opts) {
        const float track_h = (std::isfinite(track_opts->track_height_px) && track_opts->track_height_px > 0.0f) ? track_opts->track_height_px : 4.0f;
        const Color track_col = resolve_theme_color(track_opts->track_color, thm.surface_control);
        const Color thumb_base = resolve_theme_color(track_opts->thumb_color, Color::white());
        const Color hover_thumb_base = resolve_theme_color(track_opts->hover_thumb_color, thumb_base);
        const Color active_thumb_base = resolve_theme_color(track_opts->active_thumb_color, hover_thumb_base);
        const Color fill_hover = resolve_theme_color(track_opts->hover_fill_color, fill);
        const Color fill_active = resolve_theme_color(track_opts->active_fill_color, fill_hover);
        const Color val_col = disabled ? thm.text_disabled : thm.text_muted;
        const bool has_label = (label.chars != nullptr && label.length > 0u);
        const bool has_header = header;
        const bool hov = ui.pointer_state.kind != PointerKind::Touch && !disabled && hovered(id);
        const bool prs = !disabled && (pressed(id) || active(id));
        const Color selected_col = disabled ? thm.surface_disabled : prs ? fill_active : hov ? fill_hover : fill;
        const Color thumb_col = disabled ? Color::lerp_oklab(thumb_base, thm.surface_disabled, 0.4f)
            : prs ? active_thumb_base : hov ? hover_thumb_base : thumb_base;
        const float thumb_border_w = std::isfinite(track_opts->thumb_border_width_px)
            ? std::fmax(0.0f, std::fmin(thumb_sz * .5f, track_opts->thumb_border_width_px)) : 1.0f;
        if (hov || prs) set_cursor(Cursor::Hand);

        const float thumb_scale = hover_scale - .16f * feedback.press;
        const float track_area_h = std::fmax(thumb_sz + 6.0f, 18.0f);
        const float total_h = has_header ? std::fmax(height, track_area_h + header_px) : std::fmax(height, track_area_h);

        begin_box({.id=id,.axis=Axis::Col,.width=width,.height=Sizing::fixed(total_h),.gap=2.0f,.focusable=!upper && !disabled});
        if (!upper) a11y_semantic(id,A11yRole::Slider,label,disabled?A11yState_Disabled:0u,disabled?0u:141u,*value,lo,hi);
        else a11y_semantic(id, A11yRole::Group, label, disabled ? A11yState_Disabled : 0u);
        if (has_header) {
            begin_box({.axis=Axis::Row,.width=Sizing::grow(),.height=Sizing::fixed(14.0f),.align_y=AlignY::Center});
            if (has_label) desktop_label(label,12,kFontSans,fg);
            begin_box({.width=Sizing::grow()}); end_box();
            if (track_opts->show_value) {
                desktop_label(str_cstr(number),11.5f,kFontMono,val_col);
                if (upper) {
                    char high[64];
                    std::snprintf(high,sizeof(high),fallback ? fallback : format,double(*upper));
                    desktop_label(str_lit(" – "),11.5f,kFontMono,val_col);
                    desktop_label(str_cstr(high),11.5f,kFontMono,val_col);
                }
            }
            end_box();
        }
        begin_box({.width=Sizing::grow(),.height=Sizing::grow()});
        const auto fraction = [&](float v) { return clamp_range((v-lo)/(hi-lo), 0.f, 1.f); };
        if (upper) {
            // Independent semantic stops share pointer capture on the rail.
            const auto r = element_bounds(id);
            const float h = total_h - (header ? header_px : 0.f);
            const float w = r.w > 0.f ? r.w : width.value;
            const auto rail = slider_rail(vertical ? h : w, thumb_sz, vertical || rtl);
            const auto thumb = [&](uint32_t key, Str name, float v, float min, float max) {
                const float pos = rail.start + fraction(v) * rail.travel;
                const float size = std::fmax(24.f, thumb_sz);
                const float x = (vertical ? w * .5f : pos) - size * .5f;
                const float y = (vertical ? pos : h * .5f) - size * .5f;
                begin_box({.id=key, .width=Sizing::fixed(size), .height=Sizing::fixed(size),
                    .focusable=!disabled, .pointer_passthrough=true, .position_mode=PositionMode::Absolute,
                    .insets=Insets::trbl(y,0,0,x,InsetFlag_Top | InsetFlag_Left)});
                a11y_semantic(key, A11yRole::Slider, name, disabled?A11yState_Disabled:0u, disabled?0u:141u, v, min, max);
                end_box();
            };
            thumb(lower_id, track_opts->lower_label.length ? track_opts->lower_label : str_lit("Minimum"), *lower, lo, *upper);
            thumb(upper_id, track_opts->upper_label.length ? track_opts->upper_label : str_lit("Maximum"), *upper, *lower, hi);
        }
        struct TrackPaint {
            float fraction, upper_fraction;
            float track_h;
            float thumb_sz;
            float thumb_scale;
            float track_radius;
            float thumb_radius;
            float thumb_border_w;
            Color track_col;
            Color fill_col;
            Color thumb_col;
            Color thumb_border;
            Color shadow_col;
            Color focus_col;
            bool show_focus, upper_focus;
            bool vertical;
            bool rtl;
        };
        if (auto* paint = ctx->frame_arena.alloc<TrackPaint>()) {
            Color sh = thm.shadow;
            sh.a = disabled ? static_cast<uint8_t>(sh.a / 3u) : static_cast<uint8_t>(std::min<uint32_t>(105u, sh.a));
            Color focus_default = thm.focus_ring;
            focus_default.a = 90u;
            const Color fc = resolve_theme_color(track_opts->focus_ring_color, focus_default);
            const Color border_col = resolve_theme_color(track_opts->thumb_border_color, thm.border_control);
            const float track_radius = (std::isfinite(track_opts->track_radius_px) && track_opts->track_radius_px >= 0.f)
                ? std::fmin(track_h * .5f, track_opts->track_radius_px) : track_h * .5f;
            const float thumb_radius = (std::isfinite(track_opts->thumb_radius_px) && track_opts->thumb_radius_px >= 0.f)
                ? track_opts->thumb_radius_px : -1.f;
            *paint = TrackPaint{
                .fraction = fraction(*lower), .upper_fraction = upper ? fraction(*upper) : -1.f,
                .track_h = track_h,
                .thumb_sz = thumb_sz,
                .thumb_scale = thumb_scale,
                .track_radius = track_radius,
                .thumb_radius = thumb_radius,
                .thumb_border_w = thumb_border_w,
                .track_col = track_col,
                .fill_col = selected_col,
                .thumb_col = thumb_col,
                .thumb_border = border_col,
                .shadow_col = sh,
                .focus_col = fc,
                .show_focus = !disabled && focused(lower_id), .upper_focus = upper && !disabled && focused(upper_id),
                .vertical = vertical,
                .rtl = rtl,
            };
            draw_after_layout([](Rect tr, void* data) noexcept {
                const auto& p = *static_cast<const TrackPaint*>(data);
                if (tr.w <= 0.0f || tr.h <= 0.0f) return;
                const float eff_thumb = p.thumb_sz * p.thumb_scale;
                const auto rail = slider_rail(p.vertical ? tr.h : tr.w, p.thumb_sz, p.vertical || p.rtl);
                const float pos = rail.start + p.fraction * rail.travel;
                const float cx = p.vertical ? tr.w * .5f : pos;
                const float cy = p.vertical ? pos : tr.h * .5f;
                const Corners tr_rad = Corners::all(p.track_radius);
                const Rect track = p.vertical ? Rect{cx - p.track_h * .5f, 0.f, p.track_h, tr.h}
                                              : Rect{0.f, cy - p.track_h * .5f, tr.w, p.track_h};
                draw_rect({.rect=track, .fill=p.track_col, .radius=tr_rad});
                const float other = rail.start + p.upper_fraction * rail.travel;
                if (p.upper_fraction >= 0.f) {
                    const float start = std::fmin(pos, other), length = std::fabs(pos - other);
                    const auto selected = p.vertical ? Rect{track.x, start, p.track_h, length}
                                                     : Rect{start, track.y, length, p.track_h};
                    if (length > 0.f) draw_rect({.rect=selected, .fill=p.fill_col, .radius=tr_rad});
                } else if (p.vertical) {
                    draw_rect({.rect={track.x, cy, p.track_h, tr.h - cy}, .fill=p.fill_col, .radius=tr_rad});
                } else if (p.rtl) {
                    const float fill_w = tr.w - cx;
                    if (fill_w > 0.5f) {
                        draw_rect({.rect={cx, cy - p.track_h * 0.5f, fill_w, p.track_h}, .fill=p.fill_col, .radius=tr_rad});
                    }
                } else if (cx > 0.5f) {
                    draw_rect({.rect={0.0f, cy - p.track_h * 0.5f, cx, p.track_h}, .fill=p.fill_col, .radius=tr_rad});
                }
                const auto draw_thumb = [&](float tx, float ty, bool focus) {
                    if (focus) {
                        const float ring_d = eff_thumb + 6.0f;
                        draw_rect({
                            .rect = {tx - ring_d * 0.5f, ty - ring_d * 0.5f, ring_d, ring_d},
                            .fill = p.focus_col,
                            .radius = Corners::all(p.thumb_radius >= 0.f ? std::fmin(ring_d * .5f, p.thumb_radius + 3.f) : ring_d * 0.5f),
                        });
                    }
                    const Rect thumb_rect = {tx - eff_thumb * 0.5f, ty - eff_thumb * 0.5f, eff_thumb, eff_thumb};
                    const Corners thumb_rad = Corners::all(p.thumb_radius >= 0.f ? std::fmin(eff_thumb * 0.5f, p.thumb_radius) : eff_thumb * 0.5f);
                    draw_shadow_internal(thumb_rect, thumb_rad, p.shadow_col, 6.0f, Vec2{0.0f, 1.5f});
                    draw_rect({
                        .rect = thumb_rect,
                        .fill = p.thumb_col,
                        .radius = thumb_rad,
                        .border_color = p.thumb_border,
                        .border_width = p.thumb_border_w,
                    });
                };
                if (!p.show_focus) draw_thumb(cx, cy, false);
                if (p.upper_fraction >= 0.f) draw_thumb(p.vertical ? cx : other, p.vertical ? other : cy, p.upper_focus);
                if (p.show_focus) draw_thumb(cx, cy, true);
            }, paint);
        }
        end_box();
        end_box();
        return *lower != before || (upper && *upper != before_upper);
    }

    begin_box({.id=id,.width=width,.height=Sizing::fixed(height),.padding=Padding::xy(8,0),.gap=8,.align_y=AlignY::Center,
        .background=desktop_bg(id,bg,disabled),.radius=Corners::all(thm.radius_small_px),.focusable=!disabled});
    if (is_slider) {
        struct Paint { float fraction; Color color; bool rtl; };
        auto* paint=ctx->frame_arena.alloc<Paint>();
        if(paint) { *paint={clamp_range((*value-lo)/(hi-lo),0,1),fill,rtl};
            draw_after_layout([](Rect r,void* data) noexcept {
                const auto& p=*static_cast<Paint*>(data);
                const float w = r.w * p.fraction;
                const float x = p.rtl ? (r.w - w) : 0.0f;
                draw_rect({.rect={x,r.h-4,w,4},.fill=p.color,.radius=Corners::all(2)});
            },paint);
        }
    }
    a11y_semantic(id,is_slider?A11yRole::Slider:A11yRole::SpinButton,label,disabled?A11yState_Disabled:0u,disabled?0u:141u,*value,lo,hi);
    desktop_label(label,12,kFontSans,fg);
    desktop_label(str_cstr(number),12,kFontMono,fg); end_box();
    return *value != before;
}
}
Color button_base(const ButtonDesc& d, BoxDesc& box, Color background) noexcept {
    const Theme& t = theme();
    const bool ghost = d.variant == ButtonVariant::Ghost;
    const bool primary = d.variant == ButtonVariant::Primary;
    const bool danger = d.variant == ButtonVariant::Danger;
    const bool raised = !ghost && !d.disabled;
    const Color ink = !d.disabled && background.a == 255u ? Color::readable_on(background)
                    : primary ? t.on_primary : danger ? t.on_error : t.text_primary;
    const Color fill = primary ? t.accent_primary : danger ? t.danger : ghost ? Color{} : t.surface_control;
    const Color bg = d.disabled ? (ghost ? Color{} : t.surface_disabled) : resolve_theme_color(background, fill);
    // A pale stroke and a second glossy rim washed out the primary silhouette.
    const Color edge = (primary || danger) ? Color::rgba8(0, 0, 0, 24) : t.border_control;
    // The shell describes stable endpoints; begin_box owns the motion clock.
    const bool feedback = !d.disabled && pointer_state().kind != PointerKind::Touch;
    const auto wash = [&](uint8_t alpha) noexcept {
        return feedback ? Color::blend_over(bg, Color::rgba8(ink.r, ink.g, ink.b, alpha)) : Color{};
    };
    box = {.id = d.id, .width = d.width, .height = d.height, .padding = d.padding,
           .gap = control_metrics().gap, .align_x = d.align_x, .align_y = AlignY::Center,
           .background = bg, .border_color = raised ? edge : Color{}, .border_width = raised ? 1.f : 0.f,
           .radius = resolve_theme_corners(d.radius, Corners::all(t.radius_control_px)),
           .focusable = !d.disabled, .continuous_corners = true,
           .hover_background = wash(16),
           .elevation = raised ? Elevation::Sm : Elevation::None, .press_background = wash(32)};
    return d.disabled ? t.text_disabled : ink;
}

bool button_behavior(uint32_t id, Str label, bool disabled) noexcept {
    if (!desktop_frame(id)) return false;
    a11y_semantic(id, A11yRole::Button, label, disabled ? A11yState_Disabled : 0u, disabled ? 0u : 3u);
    return desktop_activate(id, disabled);
}

bool button(const ButtonDesc& d) noexcept {
    if (!desktop_frame(d.id)) return false;
    BoxDesc box;
    const Color ink = button_base(d, box);
    begin_box(box);
    const bool activated = button_behavior(d.id, d.label, d.disabled);
    if (d.icon_id != kInvalidIcon) icon({.icon_id=d.icon_id, .size_px=d.font_size_px, .color=ink});
    desktop_label(d.label, d.font_size_px, d.font_id, ink);
    desktop_label(d.shortcut_hint, d.font_size_px, d.font_id, theme().text_muted);
    end_box();
    return activated;
}

namespace {
void begin_choice_row(uint32_t id, Str label, bool disabled, float visual_height, ControlRow row) noexcept {
    const bool labeled = label.chars && label.length;
    if (!std::isfinite(row.min_width) || !std::isfinite(row.min_height) || !std::isfinite(row.gap) ||
        row.min_width < 0.f || row.min_height < 0.f || row.gap < 0.f) row = {};
    begin_box({.id = id, .width = Sizing::fit(row.min_width),
               .height = Sizing::fit(std::fmax(visual_height, row.min_height)),
               .gap = labeled ? row.gap : 0.f, .align_x = labeled ? AlignX::Left : AlignX::Center,
               .align_y = AlignY::Center, .focusable = !disabled});
}
} // namespace

bool checkbox(const CheckboxDesc& d) noexcept {
    if (!desktop_frame(d.id) || !d.checked || !std::isfinite(d.box_size_px) || d.box_size_px <= 0) return false;
    const auto& thm = active_theme(current_context());
    const auto accent = resolve_theme_color(d.accent, thm.accent);
    const bool change = desktop_activate(d.id, d.disabled);
    if (change) *d.checked = d.indeterminate || !*d.checked;
    const float b = d.box_size_px;
    const float t = choice_progress(d.id, *d.checked || d.indeterminate);
    const auto feedback = d.disabled ? InteractionFeedback{} : interaction_feedback(d.id);
    const auto idle = d.disabled ? thm.surface_disabled : thm.surface_control;
    const auto selected = d.disabled ? thm.text_disabled : accent;
    const auto rest = Color::lerp_oklab(idle, thm.surface_hover, feedback.hover);
    const auto fill = Color::lerp_oklab(Color::lerp_oklab(rest, selected, t), thm.surface_active, feedback.press * .18f);
    // The outline is the entire affordance of an empty, unlabeled checkbox.
    const auto edge = d.disabled ? thm.border_control : Color::lerp_oklab(thm.text_muted, accent, feedback.hover);
    const auto border = Color::lerp_oklab(edge, selected, t);
    const float h = d.row.min_height > 0.f ? b : b + 8.f;
    begin_choice_row(d.id, d.label, d.disabled, h, d.row);
    a11y_semantic(d.id, A11yRole::Checkbox, d.label,
                  (d.disabled ? A11yState_Disabled : 0u) | (d.indeterminate ? A11yState_Mixed : *d.checked ? A11yState_Checked : 0u), d.disabled ? 0u : 3u);
    begin_box({.width = Sizing::fixed(b), .height = Sizing::fixed(b), .background = fill,
               .border_color = border, .border_width = 1.f, .radius = Corners::all(thm.radius_small_px * .75f),
               .continuous_corners = true});
    if (t > 0.f) {
        const auto ink = Color::readable_on(Color::blend_over(thm.bg_surface, selected));
        const auto mark = Color::lerp_oklab({}, ink, t);
        const float stroke = b * .115f;
        if (d.indeterminate) {
            draw_line({.from = {b*.25f,b*.5f}, .to = {b*.75f,b*.5f}, .color = mark, .thickness = stroke});
        } else {
            draw_line({.from = {b*.22f,b*.5f}, .to = {b*.43f,b*.72f}, .color = mark, .thickness = stroke});
            draw_line({.from = {b*.43f,b*.72f}, .to = {b*.8f,b*.28f}, .color = mark, .thickness = stroke});
        }
    }
    end_box();
    if (d.label.length) desktop_label(d.label, d.font_size_px, d.font_id, d.disabled ? thm.text_disabled : thm.text_primary);
    end_box();
    return change;
}
bool toggle_switch(const ToggleSwitchDesc& d) noexcept {
    if (!desktop_frame(d.id) || !d.value || !std::isfinite(d.track_width_px) || !std::isfinite(d.track_height_px) || d.track_height_px < 4 || d.track_width_px < d.track_height_px) return false;
    Context* ctx = current_context();
    const Theme& thm = active_theme(ctx);
    const Color on_c = resolve_theme_color(d.on_color, thm.accent);
    const Color off_c = resolve_theme_color(d.off_color, thm.surface_hover);
    const Color thumb_base = resolve_theme_color(d.thumb_color, Color::white());
    const Color thumb_c = d.disabled ? Color::lerp_oklab(thumb_base, thm.surface_disabled, 0.35f) : thumb_base;
    const Color off_border = resolve_theme_color(d.border_color, thm.border_control);
    const Corners pill = Corners::all(thm.radius_pill_px);
    const Corners track_rad = resolve_theme_corners(d.track_radius, pill);
    const Corners thumb_rad = resolve_theme_corners(d.thumb_radius, pill);
    const bool change = desktop_activate(d.id, d.disabled);
    if (change) *d.value = !*d.value;
    const float t = choice_progress(d.id, *d.value);
    const bool has_label = (d.label.chars != nullptr && d.label.length > 0u);
    const Color track_bg = desktop_bg(d.id, Color::lerp_oklab(off_c, on_c, t), d.disabled);
    const float press_t = d.disabled ? 0.f : interaction_feedback(d.id).press;
    Color track_border = off_border;
    track_border.a = static_cast<uint8_t>(std::round(static_cast<float>(off_border.a) * (1.0f - t)));
    const float bw_in = (std::isfinite(d.border_width) && d.border_width >= 0.0f) ? d.border_width : 1.0f;
    const float track_bw = (track_border.a > 0u) ? bw_in : 0.0f;

    const float pad_in = (std::isfinite(d.thumb_padding_px) && d.thumb_padding_px >= 0.0f) ? d.thumb_padding_px : 2.0f;
    const float pad = std::fmin(pad_in, d.track_height_px * 0.4f);
    const float thumb_d = std::fmax(2.0f, d.track_height_px - 2.0f * pad);
    const float max_stretch = std::fmin(2.5f, (d.track_width_px - d.track_height_px) * 0.25f);
    const float stretch = press_t * max_stretch;
    const bool rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    const float thumb_w = thumb_d + stretch;
    const float travel = std::fmax(0.0f, (d.track_width_px - 2.0f * pad) - thumb_w);
    const float thumb_x = rtl ? (pad + (1.0f - t) * travel) : (pad + t * travel);
    const Rect thumb_rect = { thumb_x, pad, thumb_w, thumb_d };
    Color sh_col = thm.shadow;
    sh_col.a = d.disabled ? static_cast<uint8_t>(sh_col.a / 3u) : static_cast<uint8_t>(std::min<uint32_t>(95u, sh_col.a));

    const float h = d.track_height_px + (has_label && d.row.min_height <= 0.f ? 8.f : 0.f);
    begin_choice_row(d.id, d.label, d.disabled, h, d.row);
    a11y_semantic(d.id,A11yRole::Switch,d.label,(d.disabled?A11yState_Disabled:0u)|(*d.value?A11yState_Checked:0u),d.disabled?0u:3u);
    begin_box({.width=Sizing::fixed(d.track_width_px),.height=Sizing::fixed(d.track_height_px),.background=track_bg,.border_color=track_border,.border_width=track_bw,.radius=track_rad});
    draw_shadow_internal(thumb_rect, thumb_rad, sh_col, 6.0f, Vec2{0.0f, 1.5f});
    draw_rect({.rect=thumb_rect,.fill=thumb_c,.radius=thumb_rad});
    end_box();
    if (has_label) desktop_label(d.label,d.font_size_px,d.font_id,d.disabled ? thm.text_disabled : thm.text_primary);
    end_box();
    return change;
}
void progress_bar(const ProgressBarDesc& d) noexcept {
    if (!current_context() || !current_context()->in_frame || !std::isfinite(d.fraction)) return;
    const Theme& thm = active_theme(current_context());
    const Color track_c = resolve_theme_color(d.track_color, thm.surface_control);
    const Color fill_c = resolve_theme_color(d.fill_color, thm.accent);
    const Color txt_c = resolve_theme_color(d.text_color, thm.text_primary);
    const Corners rad = resolve_theme_corners(d.radius, Corners::all(thm.radius_pill_px));
    begin_box({.id=d.id,.width=d.width,.height=d.height,.background=track_c,.radius=rad,.clip_children=true});
    a11y_semantic(d.id,A11yRole::ProgressBar,d.overlay_text,0u,0u,clamp_range(d.fraction,0,1),0,1);
    begin_box({.width=Sizing::percent(clamp_range(d.fraction,0,1)),.height=Sizing::grow(),.background=fill_c,.radius=rad});end_box();
    if(d.overlay_text.chars && d.overlay_text.length) {
        begin_box({.attach_to=AttachTo::Parent,.anchor_element=Anchor::Center,.anchor_parent=Anchor::Center,.pointer_passthrough=true,.clip_to_parent=true});
        desktop_label(d.overlay_text,d.font_size_px,kFontSans,txt_c);end_box();
    }
    end_box();
}
bool begin_tab_bar(const TabBarDesc& raw) noexcept {
    if (!desktop_frame(raw.id) || !raw.active_tab || current_context()->active_ui->tab_bar_depth == 8) return false;
    const Theme& thm = active_theme(current_context());
    TabBarDesc d = raw;
    d.background = resolve_theme_color(d.background, thm.bg_chrome);
    d.active_bg = resolve_theme_color(d.active_bg, thm.surface_active);
    d.hover_bg = resolve_theme_color(d.hover_bg, thm.bg_popup);
    d.accent = resolve_theme_color(d.accent, thm.accent);
    d.text_color = resolve_theme_color(d.text_color, thm.text_muted);
    d.active_text_color = resolve_theme_color(d.active_text_color, thm.text_primary);
    auto& ui=*current_context()->active_ui;
    ui.tab_bar_item_starts[ui.tab_bar_depth] = ui.tab_bar_items.count;
    ui.tab_bar_focus_starts[ui.tab_bar_depth] = ui.focus_count;
    ui.tab_bars[ui.tab_bar_depth++]=d;
    begin_box({.id=d.id,.width=d.width,.height=Sizing::fixed(d.height_px),.background=d.background});a11y_semantic(d.id,A11yRole::TabList);return true;
}
TabItemResult tab_item(const TabItemDesc& d) noexcept {
    if (!desktop_frame(d.id) || !current_context()->active_ui->tab_bar_depth) return {};
    auto& ui = *current_context()->active_ui;
    const auto bar=ui.tab_bars[ui.tab_bar_depth-1];
    if (!d.disabled) ui.tab_bar_items.push(d.id);
    const uint32_t close_id=id_index(d.id,0x2302);TabItemResult r={};
    r.closed=d.closable && !d.disabled && clicked(close_id); r.clicked=!r.closed && desktop_activate(d.id,d.disabled);
    if (r.clicked) *bar.active_tab=d.id;
    r.selected=*bar.active_tab==d.id;
    Color tab_bg=desktop_bg(d.id,r.selected ? bar.active_bg : Color{},d.disabled);
    if(!r.selected && !d.disabled) {
        const auto* ws=state_map_find(&ui.states,d.id);
        tab_bg=Color::lerp_oklab({},bar.hover_bg,ws ? ws->hover_t : 0.f);
    }
    begin_box({.id=d.id,.height=Sizing::grow(),.padding=Padding::xy(12,0),.gap=8,.align_y=AlignY::Center,.background=tab_bg,.focusable=!d.disabled});
    a11y_semantic(d.id,A11yRole::Tab,d.label,(d.disabled?A11yState_Disabled:0u)|(r.selected?A11yState_Selected:0u),d.disabled?0u:3u);
    if(d.icon_id!=kInvalidIcon) icon({.icon_id=d.icon_id,.size_px=14,.color=r.selected ? bar.active_text_color : bar.text_color});
    desktop_label(d.label,bar.font_size_px,kFontSans,r.selected ? bar.active_text_color : bar.text_color);
    if(d.closable) {
        begin_box({.id=close_id,.width=Sizing::fixed(20),.height=Sizing::fixed(20),.background=desktop_bg(close_id,{},d.disabled),.radius=Corners::all(4)});
        const Color color=d.disabled ? active_theme(current_context()).text_disabled : bar.text_color;
        draw_line({.from={6,6},.to={14,14},.color=color,.thickness=1.5f});
        draw_line({.from={14,6},.to={6,14},.color=color,.thickness=1.5f});end_box();
    }
    if(r.selected) {
        auto* color=current_context()->frame_arena.alloc<Color>();
        if(color) { *color=bar.accent;draw_after_layout([](Rect r,void* data) noexcept {
            draw_line({.from={0,r.h-2},.to={r.w,r.h-2},.color=*static_cast<Color*>(data),.thickness=2});
        },color); }
    }
    end_box();return r;
}
void end_tab_bar() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !ctx->active_ui->tab_bar_depth) return;
    auto& ui = *ctx->active_ui;
    const uint32_t depth = --ui.tab_bar_depth;
    const TabBarDesc bar = ui.tab_bars[depth];
    const uint32_t start = ui.tab_bar_item_starts[depth];
    const uint32_t count = ui.tab_bar_items.count - start;
    if (count > 0u && bar.active_tab && ui.focus_id != 0u && ui.ime_preedit.count == 0u && !ui.frame_escape_consumed_by_ime) {
        uint32_t focused_idx = count;
        for (uint32_t i = 0u; i < count; ++i) {
            if (ui.tab_bar_items.data[start + i] == ui.focus_id) {
                focused_idx = i;
                break;
            }
        }
        if (focused_idx < count) {
            const bool rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
            uint32_t next_idx = focused_idx;
            bool nav = false;
            if (consume_key_pressed(SDLK_LEFT, true)) {
                next_idx = rtl ? ((focused_idx + 1u) % count) : ((focused_idx + count - 1u) % count);
                nav = true;
            } else if (consume_key_pressed(SDLK_RIGHT, true)) {
                next_idx = rtl ? ((focused_idx + count - 1u) % count) : ((focused_idx + 1u) % count);
                nav = true;
            } else if (consume_key_pressed(SDLK_HOME, false)) {
                next_idx = 0u;
                nav = true;
            } else if (consume_key_pressed(SDLK_END, false)) {
                next_idx = count - 1u;
                nav = true;
            }
            if (nav) {
                const uint32_t target_id = ui.tab_bar_items.data[start + next_idx];
                *bar.active_tab = target_id;
                request_focus(target_id);
                ui.keyboard_focus_active = true;
            }
        }
    }
    // Tab crosses the whole bar in one step. Keep individual members
    // pointer- and accessibility-focusable, including inactive tabs.
    const uint32_t first_stop = ui.tab_bar_focus_starts[depth];
    if (count && ui.focus_count > first_stop) {
        uint32_t stop = ui.tab_bar_items.data[start];
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t member = ui.tab_bar_items.data[start + i];
            if (member == ui.focus_id) { stop = member; break; }
            if (member == *bar.active_tab) stop = member;
        }
        uint32_t write = first_stop, member = 0u;
        for (uint32_t i = first_stop; i < ui.focus_count; ++i) {
            const uint32_t current = ui.focus_order[i];
            if (member < count && current == ui.tab_bar_items.data[start + member]) {
                if (member++ == 0u) ui.focus_order[write++] = stop;
            } else {
                ui.focus_order[write++] = current;
            }
        }
        ui.focus_count = write;
    }
    ui.tab_bar_items.count = start;
    end_box();
}
static bool draw_slider(const SliderDesc& d) noexcept {
    if(!desktop_frame(d.id) || !d.value || !std::isfinite(*d.value) || !std::isfinite(d.min_value) || !std::isfinite(d.max_value) || d.max_value<=d.min_value || !std::isfinite(d.step) || d.step<0) return false;
    if (d.upper_value && (d.upper_value == d.value || !std::isfinite(*d.upper_value))) return false;
    if (d.style == SliderStyle::Track || d.vertical || d.upper_value) {
        const SliderTrackOpts opts = {
            .track_color = d.track_color,
            .thumb_color = d.thumb_color,
            .track_height_px = d.track_height_px,
            .thumb_size_px = d.thumb_size_px,
            .show_value = d.show_value,
            .vertical = d.vertical, .upper = d.upper_value, .lower_label = d.lower_label, .upper_label = d.upper_label,
            .track_radius_px = d.track_radius_px, .thumb_radius_px = d.thumb_radius_px,
            .hover_fill_color = d.hover_fill_color, .active_fill_color = d.active_fill_color,
            .hover_thumb_color = d.hover_thumb_color, .active_thumb_color = d.active_thumb_color,
            .thumb_border_color = d.thumb_border_color, .focus_ring_color = d.focus_ring_color,
            .thumb_border_width_px = d.thumb_border_width_px,
        };
        return desktop_number(d.id,d.label,d.value,d.min_value,d.max_value,d.step,0,d.format,d.width,d.height_px,d.disabled,true,d.background,d.fill_color,d.text_color,&opts);
    }
    return desktop_number(d.id,d.label,d.value,d.min_value,d.max_value,d.step,0,d.format,d.width,d.height_px,d.disabled,true,d.background,d.fill_color,d.text_color);
}
bool slider(const SliderDesc& d) noexcept {
    if (d.change_ended) *d.change_ended = false;
    const bool changed = draw_slider(d);
    if (!d.change_ended || !desktop_frame(d.id) || !d.value) return changed;
    auto& ui = *current_context()->active_ui;
    auto* ws = state_map_find(&ui.states, d.id);
    if (!ws) return changed;
    // A synthetic key press (or down/up in one frame) completes immediately.
    // Auto-repeat and dragging share a single commit, including a focus loss.
    if (d.disabled) ws->slider_editing = false;
    if (changed) ws->slider_editing = true;
    const bool has_focus = d.upper_value ? focused(thumb_id(d.id, false)) || focused(thumb_id(d.id, true)) : focused(d.id);
    if (ws->slider_editing && !(active(d.id) && ui.prev_pointer_down) && !(has_focus && ui.adjustment_keys)) {
        ws->slider_editing = false;
        *d.change_ended = true;
    }
    return changed;
}
bool drag_value(const DragValueDesc& d) noexcept {
    if(!desktop_frame(d.id) || !d.value || !std::isfinite(*d.value) || !std::isfinite(d.min_value) || !std::isfinite(d.max_value) || d.max_value<d.min_value || !std::isfinite(d.speed) || !std::isfinite(d.step) || d.step<0) return false;
    return desktop_number(d.id,d.label,d.value,d.min_value,d.max_value,d.step,d.speed,d.format,d.width,d.height_px,d.disabled,false,d.background,d.fill_color,d.text_color);
}
namespace {
DesktopPopup* find_popup(WindowUiState& ui, uint32_t id) noexcept {
    for (uint32_t i = 0u; i < ui.popup_count; ++i) {
        if (ui.popups[i].id == id) return &ui.popups[i];
    }
    return nullptr;
}
const DesktopPopup* top_popup(const WindowUiState& ui) noexcept {
    const DesktopPopup* top = nullptr;
    for (uint32_t i = 0; i < ui.popup_count; ++i) {
        if (!top || ui.popups[i].z_index >= top->z_index) top = &ui.popups[i];
    }
    return top;
}
void close_child_popups(WindowUiState& ui, uint32_t parent_id, uint32_t keep_id) noexcept {
    for (uint32_t i = 0u; i < ui.popup_count; ) {
        if (ui.popups[i].parent_id == parent_id && ui.popups[i].id != keep_id) {
            close_popup(ui.popups[i].id);
        } else {
            ++i;
        }
    }
}
void close_popup_chain_from(WindowUiState& ui, uint32_t pop_id) noexcept {
    uint32_t root = pop_id;
    for (uint32_t hop = 0u; hop < 16u; ++hop) {
        const DesktopPopup* p = find_popup(ui, root);
        if (!p || p->parent_id == 0u) break;
        root = p->parent_id;
    }
    close_popup(root);
}
bool begin_popup_internal(const PopupDesc& d, Anchor attach_parent_anchor, Anchor attach_elem_anchor,
                          Vec2 attach_offset) noexcept {
    if (!desktop_frame(d.id) || !is_popup_open(d.id) || current_context()->active_ui->popup_depth >= 16u) return false;
    if (a11y_take(d.id, A11yAction::Dismiss)) { close_popup(d.id); return false; }
    Context* ctx = current_context();
    auto& ui = *ctx->active_ui;
    DesktopPopup* pop = find_popup(ui, d.id);
    if (!pop) return false;
    const auto layer = ui.modal_depth ? int32_t(ui.modal_z_stack[ui.modal_depth - 1]) : -32768;
    int32_t z = ui.modal_depth && d.z_index <= layer ? layer + 20 : d.z_index;
    if (const auto* parent = find_popup(ui, pop->parent_id)) {
        if (z <= parent->z_index) z = int32_t(parent->z_index) + 1;
    }
    pop->z_index = static_cast<int16_t>(z > 32767 ? 32767 : z);
    const bool is_top_popup = top_popup(ui) == pop;
    if (is_top_popup && consume_back_button()) { close_popup(d.id); return false; }
    const bool ime_active = ui.ime_preedit.count != 0u || ui.frame_escape_consumed_by_ime;
    if (is_top_popup && pop->opened_frame != ui.frame_index && !ime_active && consume_key_pressed(SDLK_ESCAPE)) {
        if (pop->is_sub_menu && pop->parent_id != 0u && pop->trigger_id != 0u) {
            if (DesktopPopup* par = find_popup(ui, pop->parent_id)) {
                par->highlighted_id = pop->trigger_id;
                par->kbd_active = true;
            }
            request_focus(pop->trigger_id);
            ui.keyboard_focus_active = true;
        }
        close_popup(d.id);
        return false;
    }
    const bool rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    const uint32_t open_sub_key = rtl ? SDLK_LEFT : SDLK_RIGHT;
    const uint32_t close_sub_key = rtl ? SDLK_RIGHT : SDLK_LEFT;
    if (is_top_popup && pop->is_sub_menu && !pop->is_combo && pop->opened_frame != ui.frame_index &&
        !ime_active && consume_key_pressed(close_sub_key))
    {
        if (pop->parent_id != 0u && pop->trigger_id != 0u) {
            if (DesktopPopup* par = find_popup(ui, pop->parent_id)) {
                par->highlighted_id = pop->trigger_id;
                par->kbd_active = true;
            }
            request_focus(pop->trigger_id);
            ui.keyboard_focus_active = true;
        }
        close_popup(d.id);
        return false;
    }
    bool over_child = false;
    for (uint32_t i = 0u; i < ui.popup_count; ++i) {
        const auto& other = ui.popups[i];
        if ((other.z_index > pop->z_index || (other.z_index == pop->z_index && &other > pop)) &&
            element_bounds(other.id).contains(pointer_pos())) over_child = true;
    }
    const bool defer_esc_to_child = (!is_top_popup && !ime_active && key_pressed(SDLK_ESCAPE));
    if (pop->opened_frame != ui.frame_index && !over_child && !back_button_pressed() && !defer_esc_to_child &&
        should_close_popover(d.id, d.trigger_id))
    {
        close_popup(d.id);
        return false;
    }
    pop->activate_highlighted = false;
    pop->open_highlighted_sub = false;
    if (is_top_popup && !pop->is_combo && pop->opened_frame != ui.frame_index && !ime_active && pop->highlighted_id != 0u) {
        pop->activate_highlighted = consume_menu_enter() || consume_key_pressed(SDLK_SPACE);
        if (!pop->activate_highlighted && key_pressed(open_sub_key)) {
            pop->open_highlighted_sub = true;
        }
    }
    const Theme& thm = active_theme(ctx);
    const Color sh_col = resolve_theme_color(d.shadow_color, thm.shadow);
    const float sh_blur = (std::isfinite(d.shadow_blur) && d.shadow_blur > 0.0f) ? d.shadow_blur : 0.0f;
    const float b_blur = (std::isfinite(d.backdrop_blur) && d.backdrop_blur > 0.0f) ? d.backdrop_blur : 0.0f;
    const bool attached = d.attach_to_trigger && d.trigger_id != 0u;
    const bool use_elev = d.shadow_color.is_theme_auto() && sh_blur == 20.0f;
    BoxDesc pop_box = {
        .id = d.id, .axis = Axis::Col,
        .width = d.match_trigger_width && d.trigger_id ? Sizing::percent(1) : d.width,
        .height = d.height, .padding = d.padding, .gap = d.gap,
        .background = resolve_theme_color(d.background, thm.bg_popup),
        .border_color = resolve_theme_color(d.border_color, thm.border_control), .border_width = 1,
        .radius = resolve_theme_corners(d.radius, Corners::all(thm.radius_control_px)),
        .scroll_y = d.scroll_y && (d.height.kind == SizingKind::Fixed ||
                                  (d.height.kind == SizingKind::Fit && d.height.max > 0.0f)),
        .attach_to = attached ? AttachTo::Element : AttachTo::Root,
        .attach_element_id = d.trigger_id,
        .anchor_element = attached ? attach_elem_anchor : Anchor::TopLeft,
        .anchor_parent = attached ? attach_parent_anchor : Anchor::TopLeft,
        .floating_offset = attached ? attach_offset : pop->anchor,
        .z_index = pop->z_index,
        .backdrop_blur = b_blur, .clamp_to_viewport = true, .top_rim_alpha = 0.08f,
        .flip_on_overflow = d.flip_on_overflow,
        .elevation = use_elev ? Elevation::Lg : Elevation::None,
    };
    if (!use_elev && sh_blur > 0.0f && sh_col.a > 0u) {
        pop_box.shadows[0] = {.offset = {0.0f, 6.0f}, .blur_px = sh_blur, .color = sh_col};
        pop_box.shadow_count = 1u;
    }
    const auto root = ui.layout->roots.count;
    begin_box(pop_box);
    if (root < ui.layout->roots.count)
        ui.layout->roots.data[root].popup_rank = static_cast<uint16_t>(pop - ui.popups + 1);
    a11y_semantic(d.id, A11yRole::Menu, {}, 0, 64u);
    ui.popup_menu_item_starts[ui.popup_depth] = ui.popup_menu_items.count;
    ui.popup_build_ids[ui.popup_depth++] = d.id;
    return true;
}
}

void open_popup(uint32_t id, Vec2 anchor) noexcept {
    if(!current_context() || !id) return;
    auto& ui=*current_context()->active_ui;
    for(uint32_t i=0;i<ui.popup_count;++i) if(ui.popups[i].id==id) return;
    if(ui.popup_count==16) return;
    if(std::isnan(anchor.x) && std::isnan(anchor.y)) anchor=pointer_pos();
    if(!std::isfinite(anchor.x) || !std::isfinite(anchor.y)) return;
    uint32_t parent=0;
    if(ui.popup_depth) parent=ui.popup_build_ids[ui.popup_depth-1];
    DesktopPopup next = {};
    next.id = id;
    next.anchor = anchor;
    next.opened_frame = ui.frame_index;
    next.selection = -1;
    next.parent_id = parent;
    ui.popups[ui.popup_count++] = next;
    request_redraw(current_context());
}
void close_popup(uint32_t id) noexcept {
    if(!current_context()) { return; } auto& ui=*current_context()->active_ui;
    if(!id) ui.popup_count=0;
    else {
        uint32_t removed[16]={id},count=1,write=0;
        for(uint32_t i=0;i<ui.popup_count;++i) {
            bool erase=ui.popups[i].id==id;
            for(uint32_t j=0;j<count;++j) erase |= ui.popups[i].parent_id==removed[j];
            if(erase) { if(ui.popups[i].id!=id) removed[count++]=ui.popups[i].id; }
            else ui.popups[write++]=ui.popups[i];
        }
        ui.popup_count=write;
    }
    if(!ui.popup_count) {ui.menu_open_id=0;ui.menu_owner=0;} request_redraw(current_context());
}
bool is_popup_open(uint32_t id) noexcept {
    if(!current_context() || !id) { return false; } auto& ui=*current_context()->active_ui;
    for(uint32_t i=0;i<ui.popup_count;++i) { if(ui.popups[i].id==id) return true; } return false;
}
bool begin_popup(const PopupDesc& d) noexcept {
    return begin_popup_internal(d, Anchor::BottomLeft, Anchor::TopLeft, Vec2{});
}
void end_popup() noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || !ctx->active_ui->popup_depth) return;
    auto& ui = *ctx->active_ui;
    const uint32_t depth = --ui.popup_depth;
    const uint32_t pop_id = ui.popup_build_ids[depth];
    const uint32_t start = ui.popup_menu_item_starts[depth];
    const uint32_t count = ui.popup_menu_items.count - start;
    DesktopPopup* pop = find_popup(ui, pop_id);
    if (pop && !pop->is_combo && count > 0u) {
        const bool is_top = top_popup(ui) == pop;
        if (is_top && pop->kbd_active && pop->highlighted_id == 0u) {
            const uint32_t first_id = ui.popup_menu_items.data[start];
            pop->highlighted_id = first_id;
            pop->selection = 0;
            request_focus(first_id);
            ui.keyboard_focus_active = true;
            request_redraw(ctx);
        }
        if (is_top && ui.ime_preedit.count == 0u && !ui.frame_escape_consumed_by_ime) {
            int cur_idx = -1;
            for (uint32_t i = 0u; i < count; ++i) {
                if (ui.popup_menu_items.data[start + i] == pop->highlighted_id) {
                    cur_idx = static_cast<int>(i);
                    break;
                }
            }
            int next_idx = cur_idx;
            bool nav = false;
            if (consume_key_pressed(SDLK_DOWN, true)) {
                next_idx = (cur_idx < 0 || cur_idx + 1 >= static_cast<int>(count)) ? 0 : (cur_idx + 1);
                nav = true;
            } else if (consume_key_pressed(SDLK_UP, true)) {
                next_idx = (cur_idx <= 0) ? (static_cast<int>(count) - 1) : (cur_idx - 1);
                nav = true;
            } else if (consume_key_pressed(SDLK_HOME, false)) {
                next_idx = 0;
                nav = true;
            } else if (consume_key_pressed(SDLK_END, false)) {
                next_idx = static_cast<int>(count) - 1;
                nav = true;
            }
            if (nav) {
                const uint32_t target_id = ui.popup_menu_items.data[start + static_cast<uint32_t>(next_idx)];
                if (target_id != pop->highlighted_id) {
                    LayoutEngine* layout = ui.layout;
                    const LayoutNode& node = layout->nodes.data[layout->open_stack.data[layout->open_stack.count - 1u]];
                    if (LayoutNodeCold* cold = node.scroll_y ? layout_cold_mut(layout, node) : nullptr) {
                        const float before = scroll_offset(pop_id).y;
                        scroll_into_view(pop_id, target_id, 0.0f);
                        cold->child_offset.y += before - scroll_offset(pop_id).y;
                    }
                }
                pop->highlighted_id = target_id;
                pop->selection = next_idx;
                pop->kbd_active = true;
                request_focus(target_id);
                ui.keyboard_focus_active = true;
                request_redraw(ctx);
            }
        }
    }
    ui.popup_menu_items.count = start;
    end_box();
}
bool begin_context_menu(uint32_t id, uint32_t target) noexcept {
    if(!desktop_frame(id)) return false;
    if(target ? right_clicked(target) : right_clicked_anywhere()) {close_popup();open_popup(id);}
    return begin_popup({.id=id,.trigger_id=target});
}
void end_context_menu() noexcept {end_popup();}
bool begin_menu_bar(const MenuBarDesc& d) noexcept {
    if(!desktop_frame(d.id) || current_context()->active_ui->menu_bar_id) return false;
    const Theme& thm = active_theme(current_context());
    current_context()->active_ui->menu_bar_id=d.id;begin_box({.id=d.id,.width=d.width,.height=Sizing::fixed(d.height_px),.background=resolve_theme_color(d.background, thm.bg_chrome)});a11y_semantic(d.id,A11yRole::MenuBar);return true;
}
void end_menu_bar() noexcept {if(current_context() && current_context()->active_ui->menu_bar_id) {current_context()->active_ui->menu_bar_id=0;end_box();}}
bool begin_menu(const MenuDesc& d) noexcept {
    if(!desktop_frame(d.id)) return false;
    auto& ui=*current_context()->active_ui;const bool was=is_popup_open(d.id);
    const bool activate=button({.id=id_index(d.id,0x2303),.label=d.label,.variant=ButtonVariant::Ghost,.height=Sizing::fixed(28),.disabled=d.disabled});
    const uint32_t trigger=id_index(d.id,0x2303);
    if(activate || (!d.disabled && hovered(trigger) && ui.menu_owner==ui.menu_bar_id && ui.menu_open_id && ui.menu_open_id!=d.id)) {
        close_popup();if(!activate || !was) {const Rect r=element_bounds(trigger);open_popup(d.id,{r.x,r.y+r.h});ui.menu_owner=ui.menu_bar_id;ui.menu_open_id=d.id;}
    }
    return begin_popup({.id=d.id,.trigger_id=trigger,.attach_to_trigger=true});
}
void end_menu() noexcept {end_popup();}
bool menu_item(const MenuItemDesc& d) noexcept {
    if (!desktop_frame(d.id)) return false;
    Context* ctx = current_context();
    auto& ui = *ctx->active_ui;
    DesktopPopup* cur_pop = ui.popup_depth ? find_popup(ui, ui.popup_build_ids[ui.popup_depth - 1u]) : nullptr;
    const bool track_menu = (!d.disabled && cur_pop && !cur_pop->is_combo);
    if (track_menu) {
        ui.popup_menu_items.push(d.id);
        const bool ptr_moved = (ui.pointer_delta.x != 0.0f || ui.pointer_delta.y != 0.0f);
        if (hovered(d.id) && (ptr_moved || !cur_pop->kbd_active)) {
            cur_pop->highlighted_id = d.id;
            cur_pop->kbd_active = false;
            close_child_popups(ui, cur_pop->id, 0u);
        } else if (focused(d.id) && cur_pop->highlighted_id == 0u) {
            cur_pop->highlighted_id = d.id;
        }
    }
    const bool kbd_hit = track_menu && cur_pop->activate_highlighted && cur_pop->highlighted_id == d.id;
    const bool background = cur_pop && top_popup(ui) != cur_pop;
    const bool hit = kbd_hit || (background ? !d.disabled && clicked(d.id) : desktop_activate(d.id, d.disabled, track_menu));
    const bool is_hl = track_menu && cur_pop->highlighted_id == d.id;
    const Theme& thm = active_theme(ctx);
    const Color fg = d.disabled ? thm.text_disabled : thm.text_primary;
    const Color base_bg = is_hl ? thm.surface_active : Color{};
    begin_box({.id=d.id,.width=Sizing::grow(),.height=Sizing::fixed(26),.padding=Padding::xy(8,0),.gap=8,.align_y=AlignY::Center,
        .background=desktop_bg(d.id,base_bg,d.disabled),.radius=Corners::all(thm.radius_small_px * 0.6f),.focusable=!d.disabled});
    a11y_semantic(d.id, A11yRole::MenuItem, d.label,
                  (d.disabled ? A11yState_Disabled : 0u) | (d.checked ? A11yState_Checked : 0u),
                  d.disabled ? 0u : a11y_action_bit(A11yAction::Focus) | a11y_action_bit(A11yAction::Press));
    if(d.checked) {
        begin_box({.width=Sizing::fixed(12),.height=Sizing::fixed(12)});
        draw_line({.from={1,6},.to={5,10},.color=thm.accent,.thickness=1.5f});
        draw_line({.from={5,10},.to={11,2},.color=thm.accent,.thickness=1.5f});end_box();
    }
    if(d.icon_id!=kInvalidIcon) icon({.icon_id=d.icon_id,.size_px=14,.color=fg});
    desktop_label(d.label,13,kFontSans,fg);
    begin_box({.width=Sizing::grow()});end_box();
    desktop_label(d.shortcut_hint,12,kFontSans,thm.text_muted);end_box();
    if(d.separator_after) menu_separator();
    if(hit) {
        if(ui.menu_open_id) close_popup(ui.menu_open_id);
        else if(ui.popup_depth) close_popup_chain_from(ui, ui.popup_build_ids[ui.popup_depth-1u]);
        else close_popup();
    }
    return hit;
}
void menu_separator() noexcept {begin_box({.width=Sizing::grow(),.height=Sizing::fixed(1),.background=active_theme(current_context()).border_control});end_box();}
bool begin_sub_menu(const SubMenuDesc& d) noexcept {
    if (!desktop_frame(d.id)) return false;
    Context* ctx = current_context();
    auto& ui = *ctx->active_ui;
    const uint32_t item_id = id_index(d.id, 0x230Bu);
    const bool rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl);
    const uint32_t open_sub_key = rtl ? SDLK_LEFT : SDLK_RIGHT;
    if (d.disabled && focused(item_id)) request_focus(0);
    if (d.disabled && is_popup_open(d.id)) {
        close_popup(d.id);
    }
    DesktopPopup* parent_pop = ui.popup_depth ? find_popup(ui, ui.popup_build_ids[ui.popup_depth - 1u]) : nullptr;
    const bool track_menu = (!d.disabled && parent_pop && !parent_pop->is_combo);
    if (track_menu) {
        ui.popup_menu_items.push(item_id);
        const bool ptr_moved = (ui.pointer_delta.x != 0.0f || ui.pointer_delta.y != 0.0f);
        if (hovered(item_id) && (ptr_moved || !parent_pop->kbd_active)) {
            parent_pop->highlighted_id = item_id;
            parent_pop->kbd_active = false;
        } else if (focused(item_id) && parent_pop->highlighted_id == 0u) {
            parent_pop->highlighted_id = item_id;
        }
    }
    bool sub_open = !d.disabled && is_popup_open(d.id);
    const bool kbd_open = track_menu && parent_pop->highlighted_id == item_id &&
        (parent_pop->activate_highlighted || parent_pop->open_highlighted_sub);
    const bool hover_open = !d.disabled && hovered(item_id) && !sub_open;
    const bool click_open = !d.disabled && clicked(item_id);
    if (kbd_open || hover_open || click_open) {
        if (kbd_open && parent_pop->open_highlighted_sub) {
            (void)consume_key_pressed(open_sub_key, false);
        }
        if (parent_pop) close_child_popups(ui, parent_pop->id, d.id);
        if (!sub_open) {
            open_popup(d.id, {0.0f, 0.0f});
            if (DesktopPopup* sp = find_popup(ui, d.id)) {
                sp->is_sub_menu = true;
                sp->trigger_id = item_id;
                sp->kbd_active = kbd_open;
            }
            sub_open = is_popup_open(d.id);
        }
    }
    const bool is_hl = !d.disabled && (sub_open || (track_menu && parent_pop->highlighted_id == item_id));
    const Theme& thm = active_theme(ctx);
    const Color fg = d.disabled ? thm.text_disabled : thm.text_primary;
    const Color base_bg = is_hl ? thm.surface_active : Color{};
    begin_box({
        .id = item_id, .width = Sizing::grow(), .height = Sizing::fixed(26),
        .padding = Padding::xy(8, 0), .gap = 8, .align_y = AlignY::Center,
        .background = desktop_bg(item_id, base_bg, d.disabled),
        .radius = Corners::all(thm.radius_small_px * 0.6f), .focusable = !d.disabled,
    });
    a11y_semantic(item_id, A11yRole::MenuItem, d.label,
        (d.disabled ? A11yState_Disabled : 0u) | (sub_open ? A11yState_Expanded : 0u), d.disabled ? 0u : 51u);
    if (d.icon_id != kInvalidIcon) icon({.icon_id = d.icon_id, .size_px = 14, .color = fg});
    desktop_label(d.label, 13, kFontSans, fg);
    begin_box({.width = Sizing::grow()}); end_box();
    begin_box({.width = Sizing::fixed(10), .height = Sizing::fixed(10)});
    const Color chev_col = d.disabled ? thm.text_disabled : thm.text_muted;
    if (rtl) {
        draw_line({.from = {7.0f, 1.5f}, .to = {3.0f, 5.0f}, .color = chev_col, .thickness = 1.4f});
        draw_line({.from = {3.0f, 5.0f}, .to = {7.0f, 8.5f}, .color = chev_col, .thickness = 1.4f});
    } else {
        draw_line({.from = {3.0f, 1.5f}, .to = {7.0f, 5.0f}, .color = chev_col, .thickness = 1.4f});
        draw_line({.from = {7.0f, 5.0f}, .to = {3.0f, 8.5f}, .color = chev_col, .thickness = 1.4f});
    }
    end_box();
    end_box();
    if (!sub_open) return false;
    const int16_t sub_z = static_cast<int16_t>(200 + static_cast<int16_t>(ui.popup_depth * 2u));
    const Anchor par_anc = rtl ? Anchor::TopLeft : Anchor::TopRight;
    const Anchor elm_anc = rtl ? Anchor::TopRight : Anchor::TopLeft;
    const Vec2 off = rtl ? Vec2{-8.0f, -6.0f} : Vec2{8.0f, -6.0f};
    return begin_popup_internal(
        {.id = d.id, .trigger_id = item_id, .z_index = sub_z, .attach_to_trigger = true, .flip_on_overflow = true},
        par_anc, elm_anc, off);
}
void end_sub_menu() noexcept { end_popup(); }
bool combo_box(const ComboBoxDesc& d) noexcept {
    if(!desktop_frame(d.id) || !d.selected_index || d.items.empty() || d.items.size()>uint32_t(INT32_MAX) || !std::isfinite(d.max_popup_height_px) || d.max_popup_height_px<40 || d.max_popup_height_px>16384) return false;
    Context* ctx = current_context();
    const Theme& thm = active_theme(ctx);
    const Color bg = resolve_theme_color(d.background, thm.surface_control);
    const Color fg = resolve_theme_color(d.text_color, thm.text_primary);
    const Color border_c = resolve_theme_color(d.border_color, thm.border_control);
    const Color focus_border_c = resolve_theme_color(d.focus_border_color, thm.accent);
    const float bw = (std::isfinite(d.border_width) && d.border_width >= 0.0f) ? d.border_width : 1.0f;
    const uint32_t pop=id_index(d.id,0x2304);bool changed=false;
    const bool pop_open_now = !d.disabled && is_popup_open(pop);
    auto& ui = *ctx->active_ui;
    const auto* focus = state_map_find(&ui.states, ui.focus_id);
    const bool item_focused = focus && focus->popup_owner == pop;
    if (d.disabled && (focused(d.id) || item_focused)) request_focus(0);
    const float chev_t = clamp_range(spring(id_index(d.id, 0x230Au), pop_open_now ? 1.0f : 0.0f, SpringSpec::snappy()), 0.0f, 1.0f);
    Color trigger_bg = desktop_bg(d.id, bg, d.disabled);
    if (!d.disabled && !d.hover_bg.is_theme_auto()) {
        const WidgetState* ws_cb = state_map_find(&ctx->active_ui->states, d.id);
        const float ht = ws_cb ? clamp_range(ws_cb->hover_t, 0.0f, 1.0f) : 0.0f;
        const float pt = ws_cb ? clamp_range(ws_cb->press_t, 0.0f, 1.0f) : 0.0f;
        trigger_bg = Color::lerp_oklab(bg, d.hover_bg, ht);
        if (pt > 0.001f) {
            Color press_overlay = thm.text_primary;
            press_overlay.a = static_cast<uint8_t>(std::round(25.0f * pt));
            trigger_bg = Color::blend_over(trigger_bg, press_overlay);
        }
    }
    const bool active_border = !d.disabled && (focused(d.id) || pop_open_now);
    const Str selected_text = (*d.selected_index >= 0 && size_t(*d.selected_index) < d.items.size())
        ? d.items[size_t(*d.selected_index)] : Str{};
    Str label = selected_text.length > 0u ? selected_text : d.label;
    begin_box({.id=d.id,.width=d.width,.height=Sizing::fixed(d.height_px),.padding=Padding::xy(10,0),.gap=8,.align_y=AlignY::Center,
        .background=trigger_bg,.border_color=active_border ? focus_border_c : border_c,.border_width=bw,
        .radius=Corners::all(thm.radius_control_px),.focusable=!d.disabled});
    a11y_semantic(d.id,A11yRole::ComboBox,d.label,d.disabled?A11yState_Disabled:0u,d.disabled?0u:51u,0.0f,0.0f,0.0f,selected_text);
    begin_box({.width=Sizing::grow(),.height=Sizing::fit(),.clip_children=true,.shrink_width=true});
    text(label,{.color=d.disabled ? thm.text_disabled : fg,.font_size_px=13,.font_id=kFontSans,.wrap=false,.ellipsis=true});
    end_box();
    begin_box({.width=Sizing::fixed(12),.height=Sizing::fixed(12)});
    const Color arrow=d.disabled ? thm.text_disabled : thm.text_muted;
    const float chev_angle = chev_t * 3.14159265f;
    const float cs = std::cos(chev_angle), sn = std::sin(chev_angle);
    constexpr Vec2 chev_pts[3] = {{-3.5f, -1.75f}, {0.0f, 1.75f}, {3.5f, -1.75f}};
    Vec2 rot_pts[3] = {};
    for (uint32_t i = 0; i < 3; ++i) {
        rot_pts[i] = {6.0f + chev_pts[i].x * cs - chev_pts[i].y * sn,
                      6.0f + chev_pts[i].x * sn + chev_pts[i].y * cs};
    }
    draw_polyline({.points=rot_pts,.color=arrow,.thickness=1.5f});
    end_box();end_box();
    if(d.disabled) {if(is_popup_open(pop)) close_popup(pop);return false;}
    PendingA11yAction cb_act={};const bool got_cb=a11y_take_any(d.id,50u,&cb_act);
    bool expanded=is_popup_open(pop);
    if(got_cb && cb_act.action!=A11yAction::Press)expanded=(cb_act.action==A11yAction::Expand);
    if(expanded && !is_popup_open(pop)){
        const Rect r=element_bounds(d.id);open_popup(pop,{r.x,r.y+r.h});
        if (DesktopPopup* cp = find_popup(*ctx->active_ui, pop)) { cp->is_combo = true; cp->selection = *d.selected_index; }
        request_focus(d.id);
    }
    if(!expanded && is_popup_open(pop))close_popup(pop);
    int index = *d.selected_index;
    const bool combo_owns_focus = focused(d.id) || item_focused;
    bool reveal=false;
    const bool ime_active=ui.ime_preedit.count != 0u || ui.frame_escape_consumed_by_ime;
    if(is_popup_open(pop)) {
        for(uint32_t i=0;i<ui.popup_count;++i) if(ui.popups[i].id==pop) {
            auto& p=ui.popups[i];
            const bool just_opened=p.opened_frame==ui.frame_index;
            if(!just_opened && ui.focus_id != 0u && !combo_owns_focus) {close_popup(pop);break;}
            int& sel=p.selection;
            if (combo_owns_focus && !ime_active && top_popup(ui) == &p) {
                // Tab and accessibility Focus target an actual row, not the trigger.
                // Resolve it only within the previously materialized virtual window.
                if (item_focused) {
                    for (uint32_t row = p.first_option; row < p.end_option && row < d.items.size(); ++row) {
                        if (focused(id_index(pop, row + 1))) { sel = int(row); break; }
                    }
                }
                const int previous=sel;
                if(key_pressed(SDLK_DOWN,true) && sel<int(d.items.size())-1) ++sel;
                if(key_pressed(SDLK_UP,true) && sel>0) --sel;
                const int page=static_cast<int>(std::fmax(1,std::floor((d.max_popup_height_px-12)/28)));
                if(key_pressed(SDLK_PAGEUP,true)) sel=sel>page ? sel-page : 0;
                if(key_pressed(SDLK_PAGEDOWN,true)) sel=int(d.items.size())-1-sel>page ? sel+page : int(d.items.size())-1;
                if(key_pressed(SDLK_HOME)) sel=0;
                if(key_pressed(SDLK_END)) sel=int(d.items.size())-1;
                reveal=sel!=previous;
                if (reveal && item_focused) request_focus(d.id);
            }
            sel=sel<0 ? 0 : sel>=int(d.items.size()) ? int(d.items.size())-1 : sel;index=sel;
            if(!just_opened && combo_owns_focus && !ime_active && top_popup(ui) == &p && (consume_key_pressed(SDLK_RETURN) || consume_key_pressed(SDLK_KP_ENTER))) {
                *d.selected_index=sel;changed=true;close_popup(pop);
            }
            break;
        }
    }
    if(!changed && ((got_cb && cb_act.action==A11yAction::Press) || (!got_cb && desktop_activate(d.id,d.disabled)))) {
        if(is_popup_open(pop)) close_popup(pop);else {
            const Rect r=element_bounds(d.id);open_popup(pop,{r.x,r.y+r.h});
            request_focus(d.id);
            if (DesktopPopup* cp = find_popup(ui, pop)) { cp->is_combo = true; cp->selection = *d.selected_index; }
            index=*d.selected_index;
        }
    }
    if(is_popup_open(pop)) {
        const float height=std::fmin(float(d.items.size())*28+12,d.max_popup_height_px);
        const uint32_t list=id_index(pop,0xC011u);
        bool opened=false;
        for(uint32_t i=0;i<ui.popup_count;++i) if(ui.popups[i].id==pop) opened=ui.popups[i].opened_frame==ui.frame_index;
        if(begin_popup({.id=pop,.trigger_id=d.id,.height=Sizing::fixed(height),.attach_to_trigger=true,.match_trigger_width=true,.scroll_y=false})) {
            if((opened || reveal) && index>=0) {
                if(auto* ws=state_map_get_or_insert(ui, list)) {
                    ws->viewport_dim.y=height-12;
                    if (WidgetCold* c = ensure_widget_cold(ws)) {
                        c->vlist_stride=28;
                        const double top=double(index)*28,bottom=top+26;
                        if(opened || top<c->vscroll_pos_y || bottom>c->vscroll_pos_y+height-12)
                            virtual_list_scroll_to_row(list,uint32_t(index),28,top<c->vscroll_pos_y ? AlignY::Top : AlignY::Bottom);
                    }
                }
            }
            const VirtualListSlice slice=begin_virtual_list({.id=list,.item_count=uint32_t(d.items.size()),.item_height_px=26,.row_gap_px=2,
                .width=Sizing::grow(),.height=Sizing::fixed(height-12),.background=Color::transparent()});
            if (auto* cp = find_popup(ui, pop)) {
                cp->first_option = slice.first_index;
                cp->end_option = slice.end_index;
            }
            for(uint32_t i=slice.first_index;i<slice.end_index;++i)
                if(menu_item({.id=id_index(pop,i+1),.label=d.items[i],.checked=int(i)==index})) {*d.selected_index=int(i);changed=true;}
            end_virtual_list();end_popup();
        }
    }
    if (!is_popup_open(pop)) {
        const auto* current = state_map_find(&ui.states, ui.focus_id);
        if (current && current->popup_owner == pop) request_focus(d.id);
    }
    const Str final_selected_text = (*d.selected_index >= 0 && size_t(*d.selected_index) < d.items.size())
        ? d.items[size_t(*d.selected_index)] : Str{};
    a11y_semantic(d.id,A11yRole::ComboBox,d.label,is_popup_open(pop)?A11yState_Expanded:0u,51u,0.0f,0.0f,0.0f,final_selected_text);
    return changed;
}
static bool point_in_tooltip_bridge(Vec2 p, Rect target_b, Rect tip_b) noexcept {
    if (target_b.w <= 0.0f || target_b.h <= 0.0f || tip_b.w <= 0.0f || tip_b.h <= 0.0f) {
        return false;
    }
    const float tx0 = target_b.x, tx1 = target_b.x + target_b.w;
    const float ty0 = target_b.y, ty1 = target_b.y + target_b.h;
    const float px0 = tip_b.x, px1 = tip_b.x + tip_b.w;
    const float py0 = tip_b.y, py1 = tip_b.y + tip_b.h;
    if (py0 >= ty1 - 1.0f || ty0 >= py1 - 1.0f) {
        const bool tip_below = (py0 >= ty1 - 1.0f);
        const float y_from = tip_below ? ty1 : py1;
        const float y_to = tip_below ? py0 : ty0;
        const float gap = y_to - y_from;
        if (gap > -2.0f && gap <= 32.0f && p.y >= y_from - 1.0f && p.y <= y_to + 1.0f) {
            const float t = (gap > 1e-4f) ? clamp_range((p.y - y_from) / gap, 0.0f, 1.0f) : 0.5f;
            const float lo_x = tip_below ? (tx0 + t * (px0 - tx0)) : (px0 + t * (tx0 - px0));
            const float hi_x = tip_below ? (tx1 + t * (px1 - tx1)) : (px1 + t * (tx1 - px1));
            if (p.x >= lo_x - 1.0f && p.x <= hi_x + 1.0f) return true;
        }
    }
    if (px0 >= tx1 - 1.0f || tx0 >= px1 - 1.0f) {
        const bool tip_right = (px0 >= tx1 - 1.0f);
        const float x_from = tip_right ? tx1 : px1;
        const float x_to = tip_right ? px0 : tx0;
        const float gap = x_to - x_from;
        if (gap > -2.0f && gap <= 32.0f && p.x >= x_from - 1.0f && p.x <= x_to + 1.0f) {
            const float t = (gap > 1e-4f) ? clamp_range((p.x - x_from) / gap, 0.0f, 1.0f) : 0.5f;
            const float lo_y = tip_right ? (ty0 + t * (py0 - ty0)) : (py0 + t * (ty0 - py0));
            const float hi_y = tip_right ? (ty1 + t * (py1 - ty1)) : (py1 + t * (ty1 - py1));
            if (p.y >= lo_y - 1.0f && p.y <= hi_y + 1.0f) return true;
        }
    }
    return false;
}
void set_tooltip(uint32_t target, const TooltipDesc& d) noexcept {
    if (!desktop_frame(target) || !d.text.chars || !d.text.length) return;
    uint32_t first = 0;
    while (first < d.text.length && static_cast<unsigned char>(d.text.chars[first]) <= ' ') ++first;
    if (first == d.text.length) return;
    const TooltipDesc defaults{};
    const float max_width = std::isfinite(d.max_width_px) && d.max_width_px > 0.f ? d.max_width_px : defaults.max_width_px;
    const float font_size = std::isfinite(d.font_size_px) && d.font_size_px > 0.f ? d.font_size_px : defaults.font_size_px;
    Context* ctx = current_context();
    auto& ui = *ctx->active_ui;
    const uint32_t tip_id = id_index(target, 0x2305u);
    const bool by_hover = ui.pointer_state.kind != PointerKind::Touch && hovered(target);
    bool by_tip_hover = (ui.tooltip_target == target) && hovered(tip_id);
    if (!by_tip_hover && ui.tooltip_target == target && ui.has_pointer) {
        const Rect tip_b = element_bounds(tip_id);
        if (tip_b.w > 0.0f && tip_b.h > 0.0f) {
            by_tip_hover = point_in_tooltip_bridge(ui.pointer_pos, element_bounds(target), tip_b);
        }
    }
    const bool by_focus = keyboard_focus_visible(target);
    const bool active = by_hover || by_tip_hover || by_focus;
    if (!active) {
        if (ui.tooltip_target == target) { ui.tooltip_target = 0u; ui.tooltip_wake_tick = 0u; }
        if (ui.tooltip_dismissed_target == target) ui.tooltip_dismissed_target = 0u;
        return;
    }
    if (ui.tooltip_dismissed_target == target) return;
    uint32_t rank = 0u;
    if (by_focus) {
        rank = ui.pointer_over_ids.count + 2u;
    } else if (by_tip_hover) {
        rank = ui.pointer_over_ids.count + 1u;
    } else if (const WidgetState* ws = state_map_find(&ui.states, target); ws && ws->is_text_span && ws->span_hovered) {
        rank = ui.pointer_over_ids.count + 1u;
    } else {
        for (uint32_t i = ui.pointer_over_ids.count; i > 0u; --i) {
            if (ui.pointer_over_ids.data[i - 1u] == target) { rank = i; break; }
        }
    }
    if (rank > ui.tooltip_frame_rank) { ui.tooltip_frame_rank = rank; ui.tooltip_frame_winner = target; }
    if ((ui.tooltip_prev_winner != 0u && ui.tooltip_prev_winner != target) || ui.tooltip_frame_winner != target) return;
    if (ui.tooltip_target != target) {
        ui.tooltip_target = target;
        ui.tooltip_start = ui.elapsed_seconds;
        ui.tooltip_start_tick = SDL_GetTicks();
        ui.tooltip_wake_tick = 0u;
    }
    const float eff_delay = (by_focus || by_tip_hover) ? 0.f :
        std::isfinite(d.delay_seconds) ? std::fmax(0.f, d.delay_seconds) : defaults.delay_seconds;
    const float frame_elapsed = ui.elapsed_seconds - ui.tooltip_start;
    const float elapsed = ctx->headless
        ? frame_elapsed
        : std::fmax(frame_elapsed, static_cast<float>(SDL_GetTicks() - ui.tooltip_start_tick) * 0.001f);
    if (elapsed < eff_delay) {
        const uint64_t rem_ms = static_cast<uint64_t>(std::ceil((eff_delay - elapsed) * 1000.0f));
        ui.tooltip_wake_tick = SDL_GetTicks() + (rem_ms > 0u ? rem_ms : 1u);
        return;
    }
    ui.tooltip_wake_tick = 0u;
    if (!ui.frame_escape_consumed_by_ime && ui.popup_count == 0u && ui.modal_depth == 0u && consume_key_pressed(SDLK_ESCAPE)) {
        ui.tooltip_dismissed_target = target;
        ui.tooltip_target = 0u;
        ui.tooltip_wake_tick = 0u;
        ui.tooltip_frame_winner = 0u;
        ui.tooltip_frame_rank = 0u;
        request_redraw(ctx);
        return;
    }
    const Theme& thm = active_theme(ctx);
    begin_box({
        .id = tip_id,
        .width = Sizing::fit(0.0f, max_width),
        .padding = Padding::all(8.0f),
        .background = thm.bg_tooltip,
        .border_color = thm.border_tooltip,
        .border_width = 1.0f,
        .radius = Corners::all(thm.radius_small_px),
        .attach_to = AttachTo::Element,
        .attach_element_id = target,
        .anchor_element = Anchor::TopCenter,
        .anchor_parent = Anchor::BottomCenter,
        .floating_offset = {0.0f, 6.0f},
        .z_index = d.z_index,
        .clamp_to_viewport = true,
        .continuous_corners = true,
        .flip_on_overflow = true,
        .elevation = Elevation::Sm,
    });
    a11y_semantic(tip_id, A11yRole::Tooltip, d.text);
    const Color surface = Color::blend_over(thm.bg_canvas, thm.bg_tooltip);
    text(d.text, {.color = Color::readable_on(surface), .font_size_px = font_size});
    end_box();
}
void set_tooltip(uint32_t target, Str text_value) noexcept {set_tooltip(target,TooltipDesc{.text=text_value});}
void register_overlay(uint32_t element_id, int16_t z_index, bool blocks_escape) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui || element_id == 0u) return;
    auto& ui = *ctx->active_ui;
    auto& overlays = ui.external_overlays;
    for (uint32_t i = 0; i < overlays.count; ++i) {
        auto& entry = overlays.data[i];
        if (entry.id != element_id) continue;
        entry.z_index = std::max(entry.z_index, z_index);
        entry.blocks_escape |= blocks_escape;
        return;
    }
    if (overlays.push({element_id, z_index, blocks_escape}) || !blocks_escape) return;
    // If growth fails, retain the highest blocking layer rather than dropping it.
    uint32_t victim = 0;
    for (uint32_t i = 0; i < overlays.count; ++i) {
        if (!overlays.data[i].blocks_escape) { victim = i; break; }
        if (overlays.data[i].z_index < overlays.data[victim].z_index) victim = i;
    }
    if (overlays.count && (!overlays.data[victim].blocks_escape || overlays.data[victim].z_index <= z_index))
        overlays.data[victim] = {element_id, z_index, true};
}
bool begin_modal(const ModalDesc& d) noexcept {
    if(!desktop_frame(d.id) || !d.open || !*d.open || !std::isfinite(d.width_px) || d.width_px<=0 || current_context()->active_ui->modal_depth >= 32u) return false;
    const Theme& thm = active_theme(current_context());
    auto& ui=*current_context()->active_ui;const uint32_t backdrop=id_index(d.id,0x2306);
    const int32_t raw_z = int32_t(d.z_index) + int32_t(ui.modal_depth * 4u);
    const int16_t z = static_cast<int16_t>(raw_z > 32700 ? 32700 : (raw_z < -32700 ? -32700 : raw_z));
    const Vec2 press_pt = ui.left_pressed_this_frame ? ui.left_press_pos : pointer_pos();
    bool over_popup = false;
    bool has_blocking_overlay = (ui.popup_count > 0u);
    for (uint32_t i=0;i<ui.popup_count;++i) over_popup |= element_bounds(ui.popups[i].id).contains(press_pt);
    for (uint32_t i=0;i<ui.prev_external_overlays.count;++i) {
        const auto& ov = ui.prev_external_overlays.data[i];
        if (ov.z_index >= z) {
            if (ov.blocks_escape) has_blocking_overlay = true;
            if (element_bounds(ov.id).contains(press_pt)) over_popup = true;
        }
    }
    const bool is_top = (ui.prev_top_modal_id == 0u || ui.prev_top_modal_id == d.id);
    const bool esc_dismiss = is_top && !has_blocking_overlay && d.dismiss_on_escape && (consume_back_button() || (!ui.frame_escape_consumed_by_ime && consume_key_pressed(SDLK_ESCAPE)));
    const bool backdrop_hit = (ui.hitboxes.count > 0u)
        ? hitbox_point_reaches_id(ui.hitboxes.data, ui.hitboxes.count, backdrop, press_pt)
        : element_bounds(backdrop).contains(press_pt);
    const bool backdrop_dismiss = is_top && !over_popup && !has_blocking_overlay && d.dismiss_on_backdrop && ui.left_pressed_this_frame && backdrop_hit && !element_bounds(d.id).contains(press_pt);
    if(esc_dismiss || backdrop_dismiss) {
        if(backdrop_dismiss) ui.left_pressed_this_frame=false;
        *d.open=false;request_redraw(current_context());return false;
    }
    if(a11y_take(d.id,A11yAction::Dismiss)){*d.open=false;return false;}
    if (!ui.top_modal_id || z >= ui.top_modal_z) {
        ui.top_modal_id = d.id;
        ui.top_modal_z = z;
    }
    const float dpi = ui.dpi_scale > 0.0f ? ui.dpi_scale : 1.0f;
    begin_box({.id=backdrop,.width=Sizing::fixed(float(ui.viewport_w)/dpi),.height=Sizing::fixed(float(ui.viewport_h)/dpi),.background=resolve_theme_color(d.backdrop_color,thm.backdrop),.attach_to=AttachTo::Root,.anchor_parent=Anchor::TopLeft,.z_index=z});
    begin_focus_scope(d.id,true);
    const bool headless = (d.title.chars == nullptr || d.title.length == 0u);
    begin_box({.id=d.id,.axis=Axis::Col,.width=Sizing::fixed(d.width_px),.height=d.height,
        .padding=headless ? Padding::all(0.0f) : Padding::all(18.0f),.gap=headless ? 0.0f : 12.0f,
        .background=resolve_theme_color(d.background,thm.bg_popup),.border_color=resolve_theme_color(d.border_color,thm.border_control),.border_width=1,
        .radius=resolve_theme_corners(d.radius,Corners::all(thm.radius_panel_px)),.clip_children=headless,
        .attach_to=AttachTo::Parent,.anchor_element=Anchor::Center,.anchor_parent=Anchor::Center,.z_index=static_cast<int16_t>(int32_t(z) < 32766 ? int32_t(z) + 1 : 32766),.clamp_to_viewport=true,
        .continuous_corners=true,.top_rim_alpha=0.08f,.elevation=Elevation::Xl});
    a11y_semantic(d.id,A11yRole::Dialog,d.title,A11yState_Modal,64u);
    if (!headless) desktop_label(d.title,16,kFontSemiBold);
    ui.modal_z_stack[ui.modal_depth] = z;
    ++ui.modal_depth;return true;
}
void end_modal() noexcept {if(current_context() && current_context()->in_frame && current_context()->active_ui->modal_depth > 0u) {
    auto& ui=*current_context()->active_ui;--ui.modal_depth;end_box();end_focus_scope();end_box();
}}

bool begin_title_bar(const TitleBarDesc& d) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui) return false;
    auto& ui = *ctx->active_ui;
    const Theme& thm = active_theme(ctx);
    const uint32_t bar_id = d.id ? d.id : id("etch_title_bar");
    const float h = (std::isfinite(d.height_px) && d.height_px > 0.0f) ? d.height_px : 36.0f;
    const float gap = (std::isfinite(d.gap) && d.gap >= 0.0f) ? d.gap : 8.0f;
    Padding pad = d.padding;
    if (!std::isfinite(pad.left) || pad.left < 0.0f) pad.left = 0.0f;
    if (!std::isfinite(pad.right) || pad.right < 0.0f) pad.right = 0.0f;
    if (!std::isfinite(pad.top) || pad.top < 0.0f) pad.top = 0.0f;
    if (!std::isfinite(pad.bottom) || pad.bottom < 0.0f) pad.bottom = 0.0f;
#if defined(__APPLE__)
    if (d.macos_traffic_light_inset && ui.chrome_desc.enabled && ui.chrome_desc.macos_traffic_lights) {
        const float safe_left = window_safe_insets(ctx, d.window).left;
        const float inset = std::fmax(safe_left, ui.chrome_desc.traffic_light_inset_px);
        if (pad.left < inset) pad.left = inset;
    }
#endif
    ui.pending_chrome_drag_ids.push(bar_id);
    if (d.double_click_maximize && double_clicked(bar_id)) {
        SDL_Window* target_win = d.window ? d.window : ctx->active_window;
        if (is_window_maximized(ctx, target_win)) {
            restore_window(target_win);
        } else {
            maximize_window(target_win);
        }
    }
    const Color bg = resolve_theme_color(d.background, thm.bg_chrome);
    const Color border_col = d.show_bottom_border
        ? resolve_theme_color(d.border_bottom_color, thm.border_line)
        : Color::transparent();
    begin_box({
        .id = bar_id,
        .axis = Axis::Row,
        .width = Sizing::grow(),
        .height = Sizing::fixed(h),
        .padding = pad,
        .gap = gap,
        .align_y = AlignY::Center,
        .background = bg,
        .border_color = border_col,
        .window_drag_passthrough = true,
        .border_sides = d.show_bottom_border ? Padding{.bottom = 1.0f} : Padding{},
    });
    ++ui.title_bar_depth;
    return true;
}

void end_title_bar() noexcept {
    Context* ctx = current_context();
    if (ctx && ctx->in_frame && ctx->active_ui && ctx->active_ui->title_bar_depth > 0u) {
        --ctx->active_ui->title_bar_depth;
        end_box();
    }
}

WindowCaptionButtonsResult window_caption_buttons(const WindowCaptionButtonsDesc& d) noexcept {
    WindowCaptionButtonsResult res = {};
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !ctx->active_ui) return res;
    SDL_Window* target_win = d.window ? d.window : ctx->active_window;
    const bool maximized = is_window_maximized(ctx, target_win);
    res.maximized = maximized;
    if (!d.show_minimize && !d.show_maximize && !d.show_close) return res;

    const Theme& thm = active_theme(ctx);
    const uint32_t bg_luma = (77u * thm.bg_canvas.r + 150u * thm.bg_canvas.g + 29u * thm.bg_canvas.b) >> 8;
    const bool dark = bg_luma < 128u;
    const float bw = (std::isfinite(d.button_width_px) && d.button_width_px > 0.0f) ? d.button_width_px : 46.0f;
    const float bh = (std::isfinite(d.height_px) && d.height_px > 0.0f) ? d.height_px : 36.0f;
    const uint32_t base_id = d.id ? d.id : id("etch_window_caption_buttons");
    const uint32_t min_id = id_index(base_id, 0xC4B001u);
    const uint32_t max_id = id_index(base_id, 0xC4B002u);
    const uint32_t close_id = id_index(base_id, 0xC4B003u);

    const Color icon_idle = resolve_theme_color(d.icon_color, thm.text_secondary);
    const Color hover_neutral = resolve_theme_color(d.hover_bg, dark ? Color::rgba8(255, 255, 255, 18) : Color::rgba8(0, 0, 0, 14));
    const Color active_neutral = resolve_theme_color(d.active_bg, dark ? Color::rgba8(255, 255, 255, 30) : Color::rgba8(0, 0, 0, 26));
    const Color close_hov = resolve_theme_color(d.close_hover_bg, Color::rgb_hex(0xE81123));
    const Color close_act = resolve_theme_color(d.close_active_bg, Color::rgb_hex(0xC50F1F));
    const Color close_hov_fg = resolve_theme_color(d.close_hover_icon_color, Color::white());

    const auto scale_alpha = [](Color c, float t) noexcept -> Color {
        const float u = clamp_range(t, 0.0f, 1.0f);
        return Color::rgba8(c.r, c.g, c.b, static_cast<uint8_t>(static_cast<float>(c.a) * u + 0.5f));
    };

    const auto resolve_btn_colors = [&](uint32_t btn_id, bool is_close, Color* out_bg, Color* out_fg) noexcept {
        const auto [ht, pt] = interaction_feedback(btn_id);
        const float hi = std::fmax(ht, pt);
        if (is_close) {
            const Color base = Color::lerp(close_hov, close_act, pt);
            *out_bg = scale_alpha(base, hi);
            *out_fg = Color::lerp(icon_idle, close_hov_fg, hi);
        } else {
            const Color base = Color::lerp(hover_neutral, active_neutral, pt);
            *out_bg = scale_alpha(base, hi);
            *out_fg = Color::lerp(icon_idle, thm.text_primary, hi);
        }
    };

    const auto caption_activated = [&](uint32_t btn_id) noexcept -> bool {
        auto& ui = *ctx->active_ui;
        return clicked(btn_id) || (focused(btn_id) && ui.ime_preedit.count == 0u && !ui.frame_escape_consumed_by_ime &&
            (key_pressed(SDLK_RETURN) || key_pressed(SDLK_KP_ENTER) || key_pressed(SDLK_SPACE)));
    };

    const float cx = std::floor(bw * 0.5f);
    const float cy = std::floor(bh * 0.5f);
    const float x0 = cx - 5.0f;
    const float y0 = cy - 5.0f;

    begin_box({
        .axis = Axis::Row,
        .width = Sizing::fit(),
        .height = Sizing::fixed(bh),
        .gap = 0.0f,
    });

    if (d.show_minimize) {
        Color bg = {}, fg = {};
        resolve_btn_colors(min_id, false, &bg, &fg);
        begin_box({
            .id = min_id,
            .width = Sizing::fixed(bw),
            .height = Sizing::fixed(bh),
            .background = bg,
            .radius = Corners::all(0.0f),
            .focusable = true,
        });
        a11y_semantic(min_id, A11yRole::Button, str_lit("Minimize"), 0u, 3u);
        draw_rect({.rect = {x0, cy, 10.0f, 1.0f}, .fill = fg});
        end_box();
        if (caption_activated(min_id)) {
            res.minimize_clicked = true;
            minimize_window(target_win);
        }
    }

    if (d.show_maximize) {
        Color bg = {}, fg = {};
        resolve_btn_colors(max_id, false, &bg, &fg);
        begin_box({
            .id = max_id,
            .width = Sizing::fixed(bw),
            .height = Sizing::fixed(bh),
            .background = bg,
            .radius = Corners::all(0.0f),
            .focusable = true,
        });
        a11y_semantic(max_id, A11yRole::Button, maximized ? str_lit("Restore") : str_lit("Maximize"), 0u, 3u);
        if (maximized) {
            // Authentic overlapping dual-window restore glyph (10x10 pixel-snapped).
            draw_rect({.rect = {x0, y0 + 2.0f, 8.0f, 8.0f}, .fill = Color::transparent(), .border_color = fg, .border_width = 1.0f});
            draw_rect({.rect = {x0 + 2.0f, y0, 8.0f, 1.0f}, .fill = fg});
            draw_rect({.rect = {x0 + 2.0f, y0 + 1.0f, 1.0f, 1.0f}, .fill = fg});
            draw_rect({.rect = {x0 + 9.0f, y0 + 1.0f, 1.0f, 7.0f}, .fill = fg});
            draw_rect({.rect = {x0 + 8.0f, y0 + 7.0f, 1.0f, 1.0f}, .fill = fg});
        } else {
            // Crisp 10x10 1px square maximize glyph.
            draw_rect({.rect = {x0, y0, 10.0f, 10.0f}, .fill = Color::transparent(), .border_color = fg, .border_width = 1.0f});
        }
        end_box();
        window_maximize_button_region(max_id);
        if (caption_activated(max_id)) {
            res.maximize_clicked = true;
            if (maximized) {
                restore_window(target_win);
            } else {
                maximize_window(target_win);
            }
        }
    }

    if (d.show_close) {
        Color bg = {}, fg = {};
        resolve_btn_colors(close_id, true, &bg, &fg);
        begin_box({
            .id = close_id,
            .width = Sizing::fixed(bw),
            .height = Sizing::fixed(bh),
            .background = bg,
            .radius = Corners::all(0.0f),
            .focusable = true,
        });
        a11y_semantic(close_id, A11yRole::Button, str_lit("Close"), 0u, 3u);
        draw_line({.from = {x0 + 0.5f, y0 + 0.5f}, .to = {x0 + 9.5f, y0 + 9.5f}, .color = fg, .thickness = 1.15f});
        draw_line({.from = {x0 + 9.5f, y0 + 0.5f}, .to = {x0 + 0.5f, y0 + 9.5f}, .color = fg, .thickness = 1.15f});
        end_box();
        if (caption_activated(close_id)) {
            res.close_clicked = true;
            if (d.post_close_event && target_win && !ctx->headless) {
                SDL_Event ev = {};
                ev.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
                ev.window.windowID = SDL_GetWindowID(target_win);
                SDL_PushEvent(&ev);
            }
        }
    }

    end_box();
    return res;
}
} // namespace etch
