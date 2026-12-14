#pragma once

namespace etch {
bool verify_mobile_text_properties(const Context* ctx, TextInputKind kind, TextCapitalization capitalization,
    bool autocorrect, bool multiline) noexcept;
}

inline bool verify_mobile_interactions() noexcept {
    using namespace etch;
    Context* ctx = create_context({.headless = true, .respect_reduced_motion = false});
    if (!ctx) return false;
    bool ok = true;
    const auto check = [&](bool pass, const char* message) {
        if (!pass) std::fprintf(stderr, "mobile_interactions: %s\n", message);
        ok &= pass;
    };
    constexpr uint32_t width = 400, height = 300;
    constexpr uint32_t scroller = 0x9181u, tap = 0x9182u, canvas = 0x9183u, field = 0x9184u, popup = 0x9185u;
    char buffer[64] = "alpha beta gamma";
    const auto begin = [&](float dt = 0.016f) {
        begin_frame(ctx, {.viewport_w = width, .viewport_h = height, .dt_seconds = dt});
    };
    const uint64_t touch_epoch = SDL_GetTicksNS() + 1000000000u;
    const auto touch = [&](Uint32 type, SDL_FingerID finger, float x, float y, uint64_t before_ms = 0u) {
        SDL_Event event = {};
        event.type = type;
        event.tfinger.timestamp = touch_epoch - before_ms * 1000000u;
        event.tfinger.touchID = 1u;
        event.tfinger.fingerID = finger;
        event.tfinger.x = x / static_cast<float>(width);
        event.tfinger.y = y / static_cast<float>(height);
        event.tfinger.pressure = 1.0f;
        process_event(ctx, event);
    };
    const auto back = [&](bool repeat = false, bool scancode = false) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.repeat = repeat;
        if (scancode) event.key.scancode = SDL_SCANCODE_AC_BACK;
        else event.key.key = SDLK_AC_BACK;
        process_event(ctx, event);
    };
    const auto scroll_content = [&] {
        begin_box({.id = scroller, .axis = Axis::Col, .width = Sizing::fixed(245), .height = Sizing::fixed(180),
            .scroll_y = true, .show_scrollbar = false});
        button({.id = tap, .label = str_lit("Tap"), .width = Sizing::fixed(180), .height = Sizing::fixed(48)});
        begin_box({.height = Sizing::fixed(500)});
        end_box();
        end_box();
    };
    const auto scroll_frame = [&] {
        begin();
        scroll_content();
        end_frame(ctx);
    };
    scroll_frame();
    const Rect tap_bounds = element_bounds(tap);
    const float x = tap_bounds.x + 30.0f, y = tap_bounds.y + 24.0f;
    touch(SDL_EVENT_FINGER_DOWN, 1, x, y);
    begin();
    check(hovered(tap) && pressed(tap), "touch press is geometrically over the button");
    scroll_content();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 1, x, y);
    begin();
    check(clicked(tap) && hovered(tap), "tap release keeps the hit position");
    scroll_content();
    end_frame(ctx);
    begin();
    check(!hovered(tap) && !clicked(tap) && pointer_pos().x == -1.0f, "release position clears on next frame");
    scroll_content();
    end_frame(ctx);

    touch(SDL_EVENT_FINGER_DOWN, 1, x, y, 35);
    scroll_frame();
    touch(SDL_EVENT_FINGER_MOTION, 1, x, y - 6, 25);
    begin();
    check(pressed(tap) && scroll_offset(scroller).y == 0.0f, "sub-slop motion preserves capture");
    scroll_content();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_MOTION, 1, x, y - 18, 12);
    begin();
    check(!pressed(tap) && std::fabs(scroll_offset(scroller).y - 18.0f) < 0.1f, "pan cancels child press and scrolls 1:1");
    scroll_content();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 1, x, y - 23);
    begin();
    const float release_scroll = scroll_offset(scroller).y;
    check(!clicked(tap) && release_scroll > 23.0f, "touch release starts inertia without a click");
    set_scroll_offset(scroller, {});
    scroll_content();
    end_frame(ctx);

    touch(SDL_EVENT_FINGER_DOWN, 1, x, y);
    scroll_frame();
    touch(SDL_EVENT_FINGER_MOTION, 1, x, y + 32);
    begin();
    const float over = scroll_overscroll(scroller).y;
    check(scroll_offset(scroller).y == 0.0f && std::fabs(over - (-32.0f * 180.0f * 0.55f / (180.0f + 32.0f * 0.55f))) < 0.1f,
        "overscroll clamps the offset and rubber-bands the visual geometry");
    scroll_content();
    end_frame(ctx);
    check(element_bounds(tap).y > tap_bounds.y + 10.0f, "overscroll moves children");
    touch(SDL_EVENT_FINGER_CANCELED, 1, x, y + 32);
    scroll_frame();
    for (int i = 0; i < 80; ++i) scroll_frame();
    check(scroll_overscroll(scroller).y == 0.0f && scroll_offset(scroller).y == 0.0f, "cancel settles overscroll without fling");

    touch(SDL_EVENT_FINGER_DOWN, 1, x, y);
    scroll_frame();
    begin(0.08f);
    check(!long_press_triggered(tap), "short hold does not fire long press");
    scroll_content();
    end_frame(ctx);
    for (int i = 0; i < 3; ++i) {
        begin(0.09f);
        check(!long_press_triggered(tap), "long press waits for the hold threshold");
        scroll_content();
        end_frame(ctx);
    }
    begin(0.10f);
    check(long_press_triggered(tap), "450 ms hold fires once");
    scroll_content();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 1, x, y);
    begin();
    check(!long_press_triggered(tap) && !clicked(tap), "long press consumes the release");
    scroll_content();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_DOWN, 1, x, y);
    scroll_frame();
    touch(SDL_EVENT_FINGER_MOTION, 1, x, y + 14);
    for (int i = 0; i < 6; ++i) {
        begin(0.09f);
        check(!long_press_triggered(tap), "drag cancels long press");
        scroll_content();
        end_frame(ctx);
    }
    touch(SDL_EVENT_FINGER_CANCELED, 1, x, y + 14);

    const auto draw_canvas = [&] {
        begin_canvas({.id = canvas, .width = Sizing::fixed(300), .height = Sizing::fixed(260)});
        end_canvas();
    };
    begin();
    draw_canvas();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_DOWN, 1, 60, 75);
    touch(SDL_EVENT_FINGER_DOWN, 2, 140, 75);
    begin();
    check(pointer_gesture_phase(ctx) == PointerGesturePhase::Begin && pointer_state(ctx).active_touches == 2u,
        "two fingers begin a synthetic pinch");
    draw_canvas();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_MOTION, 2, 180, 75);
    begin();
    const CanvasState zoom = canvas_state(canvas);
    check(pointer_gesture_phase(ctx) == PointerGesturePhase::Update &&
        std::fabs(pointer_state(ctx).pinch_delta - 0.5f) < 0.01f &&
        std::fabs(zoom.zoom - 1.5f) < 0.01f && std::fabs(zoom.pan.x + 60.0f) < 0.1f,
        "pinch zoom is anchored at the midpoint");
    draw_canvas();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 2, 180, 75);
    begin();
    check(pointer_gesture_phase(ctx) == PointerGesturePhase::End, "pinch ends when one finger lifts");
    draw_canvas();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 1, 60, 75);

    const auto draw_field = [&](TextInputKind kind = TextInputKind::Email) {
        begin_box({.id = scroller, .axis = Axis::Col, .width = Sizing::fixed(300), .height = Sizing::fixed(270),
            .scroll_y = true, .show_scrollbar = false});
        begin_box({.height = Sizing::fixed(190)});
        end_box();
        const auto result = text_input({.id = field, .buffer = buffer, .capacity = sizeof(buffer),
            .width = Sizing::fixed(245), .height = Sizing::fixed(40), .input_kind = kind,
            .capitalization = TextCapitalization::Words, .disable_autocorrect = true});
        begin_box({.height = Sizing::fixed(260)});
        end_box();
        end_box();
        return result;
    };
    begin();
    request_focus(field);
    draw_field();
    end_frame(ctx);
    begin();
    const auto before_keyboard = draw_field();
    check(verify_mobile_text_properties(ctx, TextInputKind::Email, TextCapitalization::Words, false, false),
        "focused input retains keyboard properties");
    end_frame(ctx);
    set_window_keyboard_insets(ctx, {0, 0, 150, 0});
    begin();
    check(scroll_offset(scroller).y > 30.0f, "soft keyboard scrolls enclosing container");
    draw_field();
    end_frame(ctx);
    begin();
    const auto after_keyboard = draw_field();
    check(after_keyboard.caret_rect.y < before_keyboard.caret_rect.y &&
        after_keyboard.caret_rect.y + after_keyboard.caret_rect.h <= 150.0f, "caret is visible above the keyboard");
    end_frame(ctx);

    set_window_keyboard_insets(ctx, {});
    const Rect field_bounds = element_bounds(field);
    touch(SDL_EVENT_FINGER_DOWN, 1, field_bounds.x + 22.0f, field_bounds.y + 18.0f);
    begin();
    draw_field();
    end_frame(ctx);
    TextInputResult word{};
    for (int i = 0; i < 5; ++i) {
        begin(0.09f);
        word = draw_field();
        end_frame(ctx);
    }
    check(word.selection_anchor_byte == 0u && word.cursor_byte == 5u, "touch long press selects a word");
    touch(SDL_EVENT_FINGER_UP, 1, field_bounds.x + 22.0f, field_bounds.y + 18.0f);
    begin();
    draw_field();
    end_frame(ctx);
    const uint32_t cursor_handle = id_index(field, 0x7E0101u);
    const Rect handle = element_bounds(cursor_handle);
    check(handle.w > 0.0f, "selected text renders a cursor handle");
    touch(SDL_EVENT_FINGER_DOWN, 1, handle.x + handle.w * 0.5f, handle.y + 15.0f);
    begin();
    draw_field();
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_MOTION, 1, handle.x + handle.w * 0.5f + 56.0f, handle.y + 15.0f);
    begin();
    const auto dragged = draw_field();
    check(dragged.focused && dragged.cursor_byte > word.cursor_byte &&
        dragged.selection_anchor_byte == word.selection_anchor_byte, "dragging one handle updates its byte offset");
    end_frame(ctx);
    touch(SDL_EVENT_FINGER_UP, 1, handle.x + handle.w * 0.5f + 56.0f, handle.y + 15.0f);
    begin();
    draw_field(TextInputKind::Password);
    check(verify_mobile_text_properties(ctx, TextInputKind::Password, TextCapitalization::Words, false, false),
        "input kind can switch to password");
    open_popup(popup, {312, 2});
    if (begin_popup({.id = popup})) end_popup();
    end_frame(ctx);

    back();
    begin();
    check(!draw_field().focused && !back_button_pressed(ctx) && is_popup_open(popup), "first Back dismisses IME before popup");
    if (begin_popup({.id = popup})) end_popup();
    end_frame(ctx);
    back(false, true);
    begin();
    if (begin_popup({.id = popup})) end_popup();
    check(!is_popup_open(popup) && !back_button_pressed(ctx), "second Back dismisses popup");
    draw_field();
    end_frame(ctx);
    bool modal = true;
    const ModalDesc dialog{.id = 0x9186u, .open = &modal, .title = str_lit("Dialog")};
    begin();
    if (begin_modal(dialog)) end_modal();
    end_frame(ctx);
    back();
    begin();
    check(!begin_modal(dialog) && !modal && !back_button_pressed(ctx), "Back dismisses the active modal");
    end_frame(ctx);

    back();
    begin();
    check(back_button_pressed(ctx) && consume_back_button(ctx) && !consume_back_button(ctx), "Back is consumed once");
    end_frame(ctx);
    back(true);
    begin();
    check(!back_button_pressed(ctx), "repeated Back is ignored");
    end_frame(ctx);
    constexpr uint32_t list = 0x9187u;
    const auto list_frame = [&] {
        begin();
        const auto rows = begin_virtual_list({.id = list, .item_count = 100u,
            .width = Sizing::fixed(270), .height = Sizing::fixed(180), .show_scrollbar = false});
        for (uint32_t row = rows.first_index; row < rows.end_index; ++row) {
            begin_box({.id = id_index(list, row + 1u), .height = Sizing::fixed(28)});
            end_box();
        }
        end_virtual_list();
        end_frame(ctx);
    };
    list_frame();
    touch(SDL_EVENT_FINGER_DOWN, 1, 100, 100);
    list_frame();
    touch(SDL_EVENT_FINGER_MOTION, 1, 100, 72);
    list_frame();
    check(std::fabs(virtual_list_scroll_offset(list) - 28.0) < 0.1, "touch pans a virtual list");
    touch(SDL_EVENT_FINGER_CANCELED, 1, 100, 72);
    list_frame();

    char lines[] = "one\ntwo\nthree\nfour\nfive\nsix\nseven\neight";
    constexpr uint32_t multiline = 0x9188u;
    const auto multiline_frame = [&] {
        begin();
        text_input({.id = multiline, .buffer = lines, .capacity = sizeof(lines), .width = Sizing::fixed(250),
            .height = Sizing::fixed(75), .multiline = true});
        end_frame(ctx);
    };
    multiline_frame();
    touch(SDL_EVENT_FINGER_DOWN, 1, 30, 25);
    multiline_frame();
    touch(SDL_EVENT_FINGER_MOTION, 1, 30, 55);
    multiline_frame();
    check(scroll_overscroll(multiline).y < 0.0f, "a multiline input rubber-bands its text");
    touch(SDL_EVENT_FINGER_CANCELED, 1, 30, 55);
    multiline_frame();

    // A 14px thumb on a 254px track travels 240px. The first 5px must count in either frame order.
    for (bool batched : {false, true}) {
        float value = 50;
        const auto slider_frame = [&] {
            begin();
            const bool changed = slider({.id = 0x9189u, .value = &value, .max_value = 100, .step = 1,
                .width = Sizing::fixed(254), .height_px = 40, .thumb_size_px = 14, .show_value = false});
            end_frame(ctx);
            return changed;
        };
        slider_frame();
        touch(SDL_EVENT_FINGER_DOWN, 1, 127, 20);
        if (!batched) check(!slider_frame() && value == 50, "touching the thumb keeps its value");
        touch(SDL_EVENT_FINGER_MOTION, 1, 132, 20);
        check(slider_frame() && value == 52, "slider counts motion since finger down");
        touch(SDL_EVENT_FINGER_MOTION, 1, 139, 20);
        check(slider_frame() && value == 55, "slider keeps the original grab point");
        touch(SDL_EVENT_FINGER_UP, 1, 139, 20);
        check(!slider_frame() && value == 55, "finger release keeps the dragged value");
    }
    destroy_context(ctx);
    return ok;
}
