// Platform window chrome, live-resize event watch, AccessKit adapter, and OS accessibility dispatch.

#include "etch_internal.h"

#ifndef ETCH_ENABLE_OS_A11Y
#    define ETCH_ENABLE_OS_A11Y 1
#endif

#if defined(__APPLE__) && defined(__MACH__)
#    include <TargetConditionals.h>
#    if TARGET_OS_OSX
#        include <CoreGraphics/CGGeometry.h>
#        include <dlfcn.h>
#        include <objc/message.h>
#        include <objc/runtime.h>
#    endif
#elif defined(__linux__) && !defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
#    include <dlfcn.h>
#endif

#if !defined(_WIN32) && !ETCH_MOBILE_PLATFORM && defined(ETCH_USE_ACCESSKIT) && ETCH_ENABLE_OS_A11Y
#    if defined(__GNUC__)
// The AccessKit C ABI declares anonymous structs inside a tagged union.
#        pragma GCC diagnostic push
#        pragma GCC diagnostic ignored "-Wpedantic"
#    endif
#    include <accesskit.h>
#    if defined(__GNUC__)
#        pragma GCC diagnostic pop
#    endif
#    define ETCH_HAS_ACCESSKIT 1
#else
#    define ETCH_HAS_ACCESSKIT 0
#endif

namespace etch {

uint32_t a11y_text_offset(Str text, uint32_t byte, A11yTextUnit unit) noexcept {
    uint32_t offset = 0;
    for (uint32_t i = 0; i < byte && i < text.length; ++i) {
        const auto lead = static_cast<uint8_t>(text.chars[i]);
        if ((lead & 0xc0u) != 0x80u) offset += unit == A11yTextUnit::Utf16 && lead >= 0xf0u ? 2u : 1u;
    }
    return offset;
}

bool a11y_text_byte(Str text, uint32_t offset, A11yTextUnit unit, uint32_t& byte) noexcept {
    byte = 0;
    if (!offset) return true;
    while (byte < text.length) {
        const auto lead = static_cast<uint8_t>(text.chars[byte++]);
        const unsigned width = unit == A11yTextUnit::Utf16 && lead >= 0xf0u ? 2u : 1u;
        if (offset < width) return false;
        while (byte < text.length && (text.chars[byte] & 0xc0) == 0x80) ++byte;
        offset -= width;
        if (!offset) return true;
    }
    return false;
}

NativeA11yText native_a11y_text(Context& ctx, WindowUiState& ui, const A11yNode& node,
    A11yTextUnit unit, PodBuf<char>& scratch) noexcept {
    NativeA11yText text{};
    text.value = node.role == A11yRole::StaticText ? node.label : node.value_text;
    if (node.role != A11yRole::TextInput && node.role != A11yRole::CodeEditor) return text;
    auto* ws = state_map_find(&ui.states, node.id);
    auto* cold = ws ? ws->cold : nullptr;
    if (node.role == A11yRole::CodeEditor) text.value = {};
    if (!cold || cold->sel_text_epoch != ctx.arena_epoch) return text;
    if (node.role == A11yRole::CodeEditor) {
        if (!cold->edit_text_buffer) return text;
        const uint32_t length = text_buffer_byte_length(cold->edit_text_buffer);
        if (length && !scratch.reserve(length)) return text;
        if (length) text_buffer_copy_range(cold->edit_text_buffer, 0, length, scratch.data, length);
        text.backing = text.value = {scratch.data, length};
    } else {
        text.backing = {cold->sel_text_ptr, cold->sel_text_len};
        text.masked = (node.state_flags & A11yState_Password) != 0;
        if (!text.masked) text.value = text.backing;
    }
    text.edit = cold;
    if (text.masked) unit = A11yTextUnit::Scalar; // One BMP bullet per source scalar.
    text.anchor = a11y_text_offset(text.backing, cold->edit_sel_anchor, unit);
    text.cursor = a11y_text_offset(text.backing, cold->edit_cursor, unit);
    return text;
}

bool native_a11y_select(Context& ctx, SDL_Window* window, WindowUiState& ui, const A11yNode& node,
    NativeA11yText text, A11yTextUnit unit, uint32_t anchor, uint32_t cursor) noexcept {
    if (!text.edit || (node.state_flags & A11yState_Disabled)) return false;
    const auto* ws = state_map_find(&ui.states, node.id);
    if (ui.modal_scope && node.id != ui.modal_scope && ws->focus_scope != ui.modal_scope) return false;
    if (text.masked) unit = A11yTextUnit::Scalar;
    uint32_t a, c;
    if (!a11y_text_byte(text.backing, anchor, unit, a) || !a11y_text_byte(text.backing, cursor, unit, c)) return false;
    text.edit->edit_initialized = true;
    text.edit->edit_sel_anchor = a;
    text.edit->edit_cursor = c;
    text.edit->edit_preferred_x = -1.0f;
    text.edit->edit_wrap_affinity = false;
    text.edit->edit_affinity = CaretAffinity::Automatic;
    if (node.role == A11yRole::CodeEditor) text.edit->editor_reveal = true;
    else text.edit->edit_reveal_caret = true;
    ui.redraw_budget = 2;
    request_window_redraw(&ctx, window);
    wake_up(&ctx);
    return true;
}

uint32_t a11y_child_at(std::span<const A11yNode> nodes, const A11yNode& parent, uint32_t ordinal) noexcept {
    uint32_t i = parent.first_child_idx;
    while (i < nodes.size() && ordinal--) i = nodes[i].next_sibling_idx;
    return i;
}

A11yTablePosition a11y_table_position(std::span<const A11yNode> nodes, const A11yNode& node) noexcept {
    A11yTablePosition pos{};
    auto child = &node;
    int index = -1;
    for (int depth = 0; depth < 2 && child->parent_id; ++depth) {
        const A11yNode* parent = nullptr;
        for (const auto& n : nodes) if (n.id == child->parent_id) { parent = &n; break; }
        if (!parent) break;
        int ordinal = 0;
        for (auto i = parent->first_child_idx; i < nodes.size() && nodes[i].id != child->id; i = nodes[i].next_sibling_idx) ++ordinal;
        if (a11y_table_role(parent->role)) return {ordinal, index, parent->id};
        index = ordinal;
        child = parent;
    }
    return pos;
}

void a11y_table_size(std::span<const A11yNode> nodes, const A11yNode& table, int& rows, int& columns) noexcept {
    rows = columns = 0;
    for (auto r = table.first_child_idx; r < nodes.size(); r = nodes[r].next_sibling_idx) {
        ++rows;
        int width = 0;
        for (auto c = nodes[r].first_child_idx; c < nodes.size(); c = nodes[c].next_sibling_idx) ++width;
        if (width > columns) columns = width;
    }
}

ClaimedWindowSlot* find_claimed_slot(Context* ctx, SDL_Window* win) noexcept {
    if (!ctx || !win) {
        return nullptr;
    }
    for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
        if (ctx->claimed_windows[i] && ctx->claimed_windows[i]->window == win) {
            return ctx->claimed_windows[i];
        }
    }
    return nullptr;
}

const ClaimedWindowSlot* find_claimed_slot(const Context* ctx, SDL_Window* win) noexcept {
    return find_claimed_slot(const_cast<Context*>(ctx), win);
}

namespace {

SafeAreaInsets query_window_safe_area(SDL_Window* window, float dpi) noexcept {
    int width = 0, height = 0;
    SDL_Rect safe = {};
    if (!SDL_GetWindowSize(window, &width, &height) || !SDL_GetWindowSafeArea(window, &safe)) return {};
    const float density = SDL_GetWindowPixelDensity(window);
    const float scale = (density > 0.0f && dpi > 0.0f) ? density / dpi : 1.0f;
    return {
        .top = std::fmax(0.0f, static_cast<float>(safe.y)) * scale,
        .right = std::fmax(0.0f, static_cast<float>(width - safe.x - safe.w)) * scale,
        .bottom = std::fmax(0.0f, static_cast<float>(height - safe.y - safe.h)) * scale,
        .left = std::fmax(0.0f, static_cast<float>(safe.x)) * scale,
    };
}

bool same_insets(SafeAreaInsets a, SafeAreaInsets b) noexcept {
    return a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.left == b.left;
}

SafeAreaInsets sanitize_insets(SafeAreaInsets insets) noexcept {
    const auto sanitize = [](float edge) noexcept { return std::isfinite(edge) && edge > 0.0f ? edge : 0.0f; };
    return {sanitize(insets.top), sanitize(insets.right), sanitize(insets.bottom), sanitize(insets.left)};
}

SDL_Window* inset_window(const Context* ctx, SDL_Window* window) noexcept {
    if (window || !ctx) return window;
    return ctx->active_window ? ctx->active_window : ctx->window;
}

} // namespace

bool sync_window_metrics_from_os(WindowUiState* ui, SDL_Window* window) noexcept {
    if (!ui || !window) {
        return false;
    }
    bool changed = false;
    int pw = 0;
    int ph = 0;
    if (SDL_GetWindowSizeInPixels(window, &pw, &ph) && pw > 0 && ph > 0) {
        const uint32_t next_w = static_cast<uint32_t>(pw);
        const uint32_t next_h = static_cast<uint32_t>(ph);
        if (ui->viewport_w != next_w || ui->viewport_h != next_h) {
            ui->viewport_w = next_w;
            ui->viewport_h = next_h;
            changed = true;
        }
    }
    float dpi = SDL_GetWindowDisplayScale(window);
    if (dpi <= 0.0f) {
        dpi = 1.0f;
    }
    if (ui->min_dpi_scale > 0.0f && dpi < ui->min_dpi_scale) {
        dpi = ui->min_dpi_scale;
    }
    if (std::fabs(ui->dpi_scale - dpi) > 1e-4f) {
        ui->dpi_scale = dpi;
        ui->applied_dpi_scale = dpi;
        changed = true;
    }
    if (!ui->has_safe_area_override) {
        const SafeAreaInsets next = query_window_safe_area(window, ui->dpi_scale);
        changed |= !same_insets(ui->safe_area_insets, next);
        ui->safe_area_insets = next;
    }
    if (changed) {
        ui->applied_ime_rect = {-1, -1, 0, 0};
        ui->applied_ime_cursor = -1;
        if (ui->redraw_budget < 2u) {
            ui->redraw_budget = 2u;
        }
    }
    return changed;
}

bool SDLCALL etch_sdl_event_watch(void* userdata, SDL_Event* event) noexcept {
    Context* ctx = static_cast<Context*>(userdata);
    if (!ctx || !event || !SDL_IsMainThread()) {
        return true;
    }
    if (handle_app_lifecycle_event(ctx, *event, true)) return true;
    if (event->type == SDL_EVENT_WINDOW_DESTROYED && !ctx->in_frame && !ctx->in_refresh_callback) {
        if (SDL_Window* win = SDL_GetWindowFromID(event->window.windowID)) {
            if (find_claimed_slot(ctx, win)) {
                release_window(ctx, win);
            }
        }
        return true;
    }
    if ((!ctx->refresh_fn && !is_mobile_platform()) ||
        ctx->app_lifecycle != AppLifecycleState::Foreground || ctx->in_frame || ctx->in_refresh_callback) {
        return true;
    }
    SDL_WindowID win_id = 0u;
    bool live_trigger = false;
    switch (event->type) {
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_METAL_VIEW_RESIZED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
            win_id = event->window.windowID;
            live_trigger = true;
            break;
        case SDL_EVENT_WINDOW_EXPOSED:
            win_id = event->window.windowID;
            live_trigger = (event->window.data1 == 1);
            break;
        default:
            break;
    }
    if (!live_trigger || win_id == 0u) {
        return true;
    }
    SDL_Window* win = SDL_GetWindowFromID(win_id);
    ClaimedWindowSlot* slot = find_claimed_slot(ctx, win);
    if (!slot || (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) != 0u) {
        return true;
    }
    if (event->type == SDL_EVENT_WINDOW_EXPOSED) {
        int pw = 0;
        int ph = 0;
        bool size_changed = false;
        if (SDL_GetWindowSizeInPixels(win, &pw, &ph) && pw > 0 && ph > 0) {
            size_changed = (static_cast<uint32_t>(pw) != slot->ui.viewport_w) ||
                           (static_cast<uint32_t>(ph) != slot->ui.viewport_h);
        }
        float scale = SDL_GetWindowDisplayScale(win);
        if (scale <= 0.0f) {
            scale = 1.0f;
        }
        if (slot->ui.min_dpi_scale > 0.0f && scale < slot->ui.min_dpi_scale) {
            scale = slot->ui.min_dpi_scale;
        }
        const bool scale_changed = std::fabs(scale - slot->ui.dpi_scale) > 1e-4f;
        if (!size_changed && !scale_changed) {
            // Unchanged EXPOSED event: compositor presents the existing swapchain surface without sync redraw stalls.
            return true;
        }
    }
    sync_window_metrics_from_os(&slot->ui, win);
    if (slot->ui.redraw_budget < 2u) {
        slot->ui.redraw_budget = 2u;
    }
    if (!ctx->refresh_fn) return true;
    const uint64_t now_ns = SDL_GetTicksNS();
    float dt = 0.0f;
    if (ctx->last_refresh_ns != 0u && now_ns > ctx->last_refresh_ns) {
        dt = static_cast<float>(now_ns - ctx->last_refresh_ns) * 1e-9f;
        if (dt > (1.0f / 30.0f)) {
            dt = 1.0f / 30.0f;
        }
    }
    const WindowRefreshFn fn = ctx->refresh_fn;
    void* const ud = ctx->refresh_user_data;
    ctx->last_refresh_ns = now_ns;
    ctx->in_refresh_callback = true;
    fn(ctx, win, dt, ud);
    ctx->in_refresh_callback = false;
    return true;
}

void sync_window_event_watch(Context* ctx) noexcept {
    if (!ctx) {
        return;
    }
    const bool want = !ctx->headless && (is_mobile_platform() || ctx->refresh_fn != nullptr || ctx->claimed_window_count > 0u);
    if (want && !ctx->event_watch_attached) {
        if (SDL_WasInit(SDL_INIT_EVENTS) || SDL_WasInit(SDL_INIT_VIDEO)) {
            if (SDL_AddEventWatch(etch_sdl_event_watch, ctx)) {
                ctx->event_watch_attached = true;
            }
        }
    } else if (!want && ctx->event_watch_attached) {
        SDL_RemoveEventWatch(etch_sdl_event_watch, ctx);
        ctx->event_watch_attached = false;
    }
}

void detach_window_event_watch(Context* ctx) noexcept {
    if (ctx && ctx->event_watch_attached) {
        SDL_RemoveEventWatch(etch_sdl_event_watch, ctx);
        ctx->event_watch_attached = false;
    }
}

void apply_platform_window_chrome(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->window || ctx->headless) {
        return;
    }
#if defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
    void* nswin = SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!nswin) {
        return;
    }
    const ::id ns_obj = reinterpret_cast<::id>(nswin);
    constexpr unsigned long kFullSizeContentView = 1UL << 15;
    using GetMaskFn = unsigned long (*)(::id, SEL);
    using SetMaskFn = void (*)(::id, SEL, unsigned long);
    using SetBoolFn = void (*)(::id, SEL, signed char);
    using SetLongFn = void (*)(::id, SEL, long);
    using StdBtnFn = ::id (*)(::id, SEL, unsigned long);

    const SEL sel_mask = sel_registerName("styleMask");
    const SEL sel_set_mask = sel_registerName("setStyleMask:");
    const SEL sel_set_trans = sel_registerName("setTitlebarAppearsTransparent:");
    const SEL sel_set_vis = sel_registerName("setTitleVisibility:");
    const SEL sel_std_btn = sel_registerName("standardWindowButton:");
    const SEL sel_set_hidden = sel_registerName("setHidden:");

    const unsigned long mask = reinterpret_cast<GetMaskFn>(objc_msgSend)(ns_obj, sel_mask);
    if (slot->ui.chrome_desc.enabled && slot->ui.chrome_desc.macos_traffic_lights) {
        reinterpret_cast<SetMaskFn>(objc_msgSend)(ns_obj, sel_set_mask, mask | kFullSizeContentView);
        reinterpret_cast<SetBoolFn>(objc_msgSend)(ns_obj, sel_set_trans, static_cast<signed char>(1));
        reinterpret_cast<SetLongFn>(objc_msgSend)(ns_obj, sel_set_vis, 1L);
        for (unsigned long b = 0UL; b <= 2UL; ++b) {
            if (const ::id btn = reinterpret_cast<StdBtnFn>(objc_msgSend)(ns_obj, sel_std_btn, b)) {
                reinterpret_cast<SetBoolFn>(objc_msgSend)(btn, sel_set_hidden, static_cast<signed char>(0));
            }
        }
        slot->macos_chrome_applied = true;
    } else if (slot->macos_chrome_applied) {
        reinterpret_cast<SetMaskFn>(objc_msgSend)(ns_obj, sel_set_mask, mask & ~kFullSizeContentView);
        reinterpret_cast<SetBoolFn>(objc_msgSend)(ns_obj, sel_set_trans, static_cast<signed char>(0));
        reinterpret_cast<SetLongFn>(objc_msgSend)(ns_obj, sel_set_vis, 0L);
        slot->macos_chrome_applied = false;
    }
    const Color bg = ctx->base_theme.bg_canvas;
    const bool dark_bool = (int(bg.r) + int(bg.g) + int(bg.b)) < 384;
    macos_apply_window_backdrop(slot, slot->ui.chrome_desc.backdrop, dark_bool);
#elif defined(_WIN32)
    apply_win32_chrome(ctx,slot);
#else
    (void)slot;
#endif
}

#if ETCH_HAS_ACCESSKIT
namespace {

struct AccessKitSlot {
    Context* ctx;
    SDL_Window* window;
    void* adapter;
    uint32_t root_id;
    SDL_AtomicInt active;
    SDL_Mutex* queue_mutex;
    PodBuf<accesskit_action_request*> requests;
};

accesskit_role etch_to_accesskit_role(A11yRole role) noexcept {
    switch (role) {
        case A11yRole::Window:      return ACCESSKIT_ROLE_WINDOW;
        case A11yRole::Group:       return ACCESSKIT_ROLE_GENERIC_CONTAINER;
        case A11yRole::Region:      return ACCESSKIT_ROLE_REGION;
        case A11yRole::Toolbar:     return ACCESSKIT_ROLE_TOOLBAR;
        case A11yRole::MenuBar:     return ACCESSKIT_ROLE_MENU_BAR;
        case A11yRole::Menu:        return ACCESSKIT_ROLE_MENU;
        case A11yRole::MenuItem:    return ACCESSKIT_ROLE_MENU_ITEM;
        case A11yRole::TabList:     return ACCESSKIT_ROLE_TAB_LIST;
        case A11yRole::Tab:         return ACCESSKIT_ROLE_TAB;
        case A11yRole::Dialog:      return ACCESSKIT_ROLE_DIALOG;
        case A11yRole::ScrollArea:  return ACCESSKIT_ROLE_SCROLL_VIEW;
        case A11yRole::List:        return ACCESSKIT_ROLE_LIST;
        case A11yRole::ListItem:    return ACCESSKIT_ROLE_LIST_ITEM;
        case A11yRole::Table:       return ACCESSKIT_ROLE_TABLE;
        case A11yRole::Grid:        return ACCESSKIT_ROLE_GRID;
        case A11yRole::GridCell:    return ACCESSKIT_ROLE_GRID_CELL;
        case A11yRole::Tree:        return ACCESSKIT_ROLE_TREE;
        case A11yRole::TreeItem:    return ACCESSKIT_ROLE_TREE_ITEM;
        case A11yRole::StaticText:  return ACCESSKIT_ROLE_LABEL;
        case A11yRole::Button:      return ACCESSKIT_ROLE_BUTTON;
        case A11yRole::Radio:       return ACCESSKIT_ROLE_RADIO_BUTTON;
        case A11yRole::RadioGroup:  return ACCESSKIT_ROLE_RADIO_GROUP;
        case A11yRole::Checkbox:    return ACCESSKIT_ROLE_CHECK_BOX;
        case A11yRole::Switch:      return ACCESSKIT_ROLE_SWITCH;
        case A11yRole::Slider:      return ACCESSKIT_ROLE_SLIDER;
        case A11yRole::SpinButton:  return ACCESSKIT_ROLE_SPIN_BUTTON;
        case A11yRole::ProgressBar: return ACCESSKIT_ROLE_PROGRESS_INDICATOR;
        case A11yRole::ComboBox:    return ACCESSKIT_ROLE_COMBO_BOX;
        case A11yRole::TextInput:   return ACCESSKIT_ROLE_TEXT_INPUT;
        case A11yRole::CodeEditor:  return ACCESSKIT_ROLE_MULTILINE_TEXT_INPUT;
        case A11yRole::Canvas:      return ACCESSKIT_ROLE_CANVAS;
        case A11yRole::Tooltip:     return ACCESSKIT_ROLE_TOOLTIP;
        case A11yRole::Heading:     return ACCESSKIT_ROLE_HEADING;
        case A11yRole::Link:        return ACCESSKIT_ROLE_LINK;
        case A11yRole::Document:    return ACCESSKIT_ROLE_DOCUMENT;
        case A11yRole::Math:        return ACCESSKIT_ROLE_MATH;
        case A11yRole::Figure:      return ACCESSKIT_ROLE_FIGURE;
        case A11yRole::Alert:       return ACCESSKIT_ROLE_ALERT;
        case A11yRole::Status:      return ACCESSKIT_ROLE_STATUS;
        default:                    return ACCESSKIT_ROLE_UNKNOWN;
    }
}

// Called synchronously by update_if_active from the frame owner after snapshot commit.
accesskit_tree_update* etch_accesskit_build_update(void* userdata) noexcept {
    auto* ak = static_cast<AccessKitSlot*>(userdata);
    const WindowUiState* ui = window_ui(ak->ctx, ak->window);
    const auto* span = ui->a11y_nodes;
    const uint32_t count = ui->a11y_node_count;
    const accesskit_node_id root_id = static_cast<accesskit_node_id>(span[0].id);
    accesskit_node_id focus_id = root_id;
    if (ui->focus_id != 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            if (span[i].id == ui->focus_id) {
                focus_id = static_cast<accesskit_node_id>(ui->focus_id);
                break;
            }
        }
    }
    accesskit_tree_update* update = accesskit_tree_update_with_capacity_and_focus(count, focus_id);
    if (!update) return nullptr;
    accesskit_tree_update_set_tree_info(update, accesskit_tree_info_new(root_id));

    accesskit_node_id stack_children[128];
    for (uint32_t i = 0u; i < count; ++i) {
        const A11yNode& an = span[i];
        accesskit_node* b = accesskit_node_new(etch_to_accesskit_role(an.role));
        if (!b) continue;

        const accesskit_rect rect = {
            static_cast<double>(an.bounds.x),
            static_cast<double>(an.bounds.y),
            static_cast<double>(an.bounds.x + an.bounds.w),
            static_cast<double>(an.bounds.y + an.bounds.h),
        };
        accesskit_node_set_bounds(b, rect);

        if (an.label.chars && an.label.length > 0u) {
            accesskit_node_set_label_with_length(b, an.label.chars, an.label.length);
        }
        if (an.value_text.chars && an.value_text.length > 0u) {
            accesskit_node_set_value_with_length(b, an.value_text.chars, an.value_text.length);
        }
        if (an.role == A11yRole::Slider || an.role == A11yRole::SpinButton || an.role == A11yRole::ProgressBar) {
            accesskit_node_set_numeric_value(b, static_cast<double>(an.value_num));
            accesskit_node_set_min_numeric_value(b, static_cast<double>(an.min_value));
            accesskit_node_set_max_numeric_value(b, static_cast<double>(an.max_value));
        }
        if (an.role == A11yRole::Checkbox || an.role == A11yRole::Switch || an.role == A11yRole::Radio) {
            const accesskit_toggled t = (an.state_flags & A11yState_Mixed) ? ACCESSKIT_TOGGLED_MIXED
                : ((an.state_flags & A11yState_Checked) != 0u)
                ? ACCESSKIT_TOGGLED_TRUE : ACCESSKIT_TOGGLED_FALSE;
            accesskit_node_set_toggled(b, t);
        }
        if ((an.actions_mask & ((1u << static_cast<uint32_t>(A11yAction::Expand)) |
                                (1u << static_cast<uint32_t>(A11yAction::Collapse)))) != 0u)
        {
            accesskit_node_set_expanded(b, (an.state_flags & A11yState_Expanded) != 0u);
        }
        if ((an.state_flags & A11yState_Selected) != 0u) {
            accesskit_node_set_selected(b, true);
        }
        if ((an.state_flags & A11yState_Disabled) != 0u) {
            accesskit_node_set_disabled(b);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Press))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_CLICK);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Focus))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_FOCUS);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Increment))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_INCREMENT);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Decrement))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_DECREMENT);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::SetValue))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_SET_VALUE);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Expand))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_EXPAND);
        }
        if ((an.actions_mask & (1u << static_cast<uint32_t>(A11yAction::Collapse))) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_COLLAPSE);
        }
        if ((an.actions_mask & a11y_action_bit(A11yAction::ScrollUp)) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_SCROLL_UP);
        }
        if ((an.actions_mask & a11y_action_bit(A11yAction::ScrollDown)) != 0u) {
            accesskit_node_add_action(b, ACCESSKIT_ACTION_SCROLL_DOWN);
        }

        uint32_t child_count = 0u;
        for (uint32_t c = an.first_child_idx; c != 0xFFFFFFFFu && c < count; c = span[c].next_sibling_idx) {
            ++child_count;
            if (child_count > count) break;
        }
        if (child_count > 0u) {
            accesskit_node_id* child_ids = (child_count <= 128u)
                ? stack_children
                : static_cast<accesskit_node_id*>(std::malloc(static_cast<size_t>(child_count) * sizeof(accesskit_node_id)));
            if (child_ids) {
                uint32_t ci = 0u;
                for (uint32_t c = an.first_child_idx; c != 0xFFFFFFFFu && c < count && ci < child_count; c = span[c].next_sibling_idx) {
                    child_ids[ci++] = static_cast<accesskit_node_id>(span[c].id);
                }
                accesskit_node_set_children(b, ci, child_ids);
                if (child_ids != stack_children) {
                    std::free(child_ids);
                }
            }
        }
        accesskit_tree_update_push_node(update, static_cast<accesskit_node_id>(an.id), b);
    }
    return update;
}

accesskit_tree_update* etch_accesskit_initial_tree_cb(void* userdata) noexcept {
    auto* ak = static_cast<AccessKitSlot*>(userdata);
    // On Unix this callback is off-thread; publish only an immutable root.
    accesskit_tree_update* update = accesskit_tree_update_with_focus(ak->root_id);
    accesskit_tree_update_set_tree_info(update, accesskit_tree_info_new(ak->root_id));
    accesskit_tree_update_push_node(update, ak->root_id, accesskit_node_new(ACCESSKIT_ROLE_WINDOW));
    SDL_SetAtomicInt(&ak->active, 1);
    wake_up(ak->ctx);
    return update;
}

void etch_accesskit_action_cb(accesskit_action_request* req, void* userdata) noexcept {
    auto* ak = static_cast<AccessKitSlot*>(userdata);
    SDL_LockMutex(ak->queue_mutex);
    const bool queued = ak->requests.push(req);
    SDL_UnlockMutex(ak->queue_mutex);
    if (queued) wake_up(ak->ctx);
    else accesskit_action_request_free(req);
}

void etch_accesskit_dispatch(AccessKitSlot* ak, accesskit_action_request* req) noexcept {
    if (req->target_node <= UINT32_MAX) {
        const uint32_t elem_id = static_cast<uint32_t>(req->target_node);
        switch (req->action) {
            case ACCESSKIT_ACTION_CLICK:
                perform_a11y_action(elem_id, A11yAction::Press, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_FOCUS:
                perform_a11y_action(elem_id, A11yAction::Focus, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_INCREMENT:
            case ACCESSKIT_ACTION_SCROLL_LEFT:
                perform_a11y_action(elem_id, A11yAction::Increment, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_DECREMENT:
            case ACCESSKIT_ACTION_SCROLL_RIGHT:
                perform_a11y_action(elem_id, A11yAction::Decrement, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_SCROLL_UP:
                if (!perform_a11y_action(elem_id, A11yAction::ScrollUp, 0.0f, {}, ak->ctx, ak->window)) {
                    perform_a11y_action(elem_id, A11yAction::Decrement, 0.0f, {}, ak->ctx, ak->window);
                }
                break;
            case ACCESSKIT_ACTION_SCROLL_DOWN:
                if (!perform_a11y_action(elem_id, A11yAction::ScrollDown, 0.0f, {}, ak->ctx, ak->window)) {
                    perform_a11y_action(elem_id, A11yAction::Increment, 0.0f, {}, ak->ctx, ak->window);
                }
                break;
            case ACCESSKIT_ACTION_EXPAND:
                perform_a11y_action(elem_id, A11yAction::Expand, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_COLLAPSE:
                perform_a11y_action(elem_id, A11yAction::Collapse, 0.0f, {}, ak->ctx, ak->window);
                break;
            case ACCESSKIT_ACTION_SET_VALUE:
                if (req->data.has_value && req->data.value.tag == ACCESSKIT_ACTION_DATA_VALUE && req->data.value.value) {
                    const char* s = req->data.value.value;
                    perform_a11y_action(elem_id, A11yAction::SetValue, 0.0f, Str{s, static_cast<uint32_t>(std::strlen(s))}, ak->ctx, ak->window);
                } else if (req->data.has_value && req->data.value.tag == ACCESSKIT_ACTION_DATA_NUMERIC_VALUE) {
                    perform_a11y_action(elem_id, A11yAction::SetValue, static_cast<float>(req->data.value.numeric_value), {}, ak->ctx, ak->window);
                }
                break;
            default:
                break;
        }
    }
    accesskit_action_request_free(req);
}

void etch_accesskit_deactivate_cb(void* userdata) noexcept {
    auto* ak = static_cast<AccessKitSlot*>(userdata);
    SDL_SetAtomicInt(&ak->active, 0);
}

void accesskit_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->window || ctx->headless || !ctx->enable_os_a11y || slot->os_a11y != nullptr) return;
    auto* ak = static_cast<AccessKitSlot*>(std::calloc(1u, sizeof(AccessKitSlot)));
    if (!ak) return;
    ak->ctx = ctx;
    ak->root_id = id_index(id("etch_a11y_window"), SDL_GetWindowID(slot->window));
    ak->queue_mutex = SDL_CreateMutex();
    if (!ak->queue_mutex) { std::free(ak); return; }
    ak->window = slot->window;
#if defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
    void* nswin = SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (nswin) {
        ak->adapter = accesskit_macos_subclassing_adapter_for_window(
            nswin, etch_accesskit_initial_tree_cb, ak, etch_accesskit_action_cb, ak);
    }
#elif defined(__linux__) && !defined(__ANDROID__)
    ak->adapter = accesskit_unix_adapter_new(
        etch_accesskit_initial_tree_cb, ak, etch_accesskit_action_cb, ak, etch_accesskit_deactivate_cb, ak);
#endif
    if (!ak->adapter) {
        SDL_DestroyMutex(ak->queue_mutex);
        std::free(ak);
        return;
    }
    slot->os_a11y = ak;
}

void accesskit_detach_window(ClaimedWindowSlot* slot) noexcept {
    if (!slot || !slot->os_a11y) return;
    auto* ak = static_cast<AccessKitSlot*>(slot->os_a11y);
    slot->os_a11y = nullptr;
    if (ak->adapter) {
#if defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
        accesskit_macos_subclassing_adapter_free(static_cast<accesskit_macos_subclassing_adapter*>(ak->adapter));
#elif defined(__linux__) && !defined(__ANDROID__)
        accesskit_unix_adapter_free(static_cast<accesskit_unix_adapter*>(ak->adapter));
#endif
    }
    for (uint32_t i = 0; i < ak->requests.count; ++i) accesskit_action_request_free(ak->requests.data[i]);
    ak->requests.destroy();
    SDL_DestroyMutex(ak->queue_mutex);
    std::free(ak);
}

void accesskit_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->os_a11y) return;
    auto* ak = static_cast<AccessKitSlot*>(slot->os_a11y);
    SDL_LockMutex(ak->queue_mutex);
    auto pending = ak->requests;
    ak->requests = {};
    SDL_UnlockMutex(ak->queue_mutex);
    for (uint32_t i = 0; i < pending.count; ++i) etch_accesskit_dispatch(ak, pending.data[i]);
    pending.destroy();
    if (!SDL_GetAtomicInt(&ak->active) || !slot->ui.a11y_node_count) return;
#if defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
    accesskit_macos_queued_events* events = accesskit_macos_subclassing_adapter_update_if_active(
        static_cast<accesskit_macos_subclassing_adapter*>(ak->adapter), etch_accesskit_build_update, ak);
    if (events) {
        accesskit_macos_queued_events_raise(events);
    }
#elif defined(__linux__) && !defined(__ANDROID__)
    accesskit_unix_adapter_update_if_active(
        static_cast<accesskit_unix_adapter*>(ak->adapter), etch_accesskit_build_update, ak);
#endif
    slot->ui.a11y_announce_dirty = false;
}

} // namespace
#endif

void os_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
#if defined(_WIN32) && ETCH_ENABLE_OS_A11Y
    win32_a11y_attach_window(ctx, slot);
#elif ETCH_HAS_ACCESSKIT
    accesskit_attach_window(ctx, slot);
#elif defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX && ETCH_ENABLE_OS_A11Y
    macos_a11y_attach_window(ctx, slot);
#elif !defined(ETCH_USE_ACCESSKIT) && defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE && ETCH_ENABLE_OS_A11Y
    ios_a11y_attach_window(ctx, slot);
#elif !defined(ETCH_USE_ACCESSKIT) && defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
    android_a11y_attach_window(ctx, slot);
#elif defined(__linux__) && !defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
    linux_atspi_attach_window(ctx, slot);
#else
    (void)ctx;
    (void)slot;
#endif
}

void os_a11y_detach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
#if defined(_WIN32) && ETCH_ENABLE_OS_A11Y
    win32_a11y_detach_window(ctx, slot);
#elif ETCH_HAS_ACCESSKIT
    (void)ctx;
    accesskit_detach_window(slot);
#elif defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX && ETCH_ENABLE_OS_A11Y
    (void)ctx;
    macos_a11y_detach_window(slot);
#elif !defined(ETCH_USE_ACCESSKIT) && defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE && ETCH_ENABLE_OS_A11Y
    (void)ctx;
    ios_a11y_detach_window(slot);
#elif !defined(ETCH_USE_ACCESSKIT) && defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
    (void)ctx;
    android_a11y_detach_window(slot);
#elif defined(__linux__) && !defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
    (void)ctx;
    linux_atspi_detach_window(slot);
#else
    (void)ctx;
    (void)slot;
#endif
}

bool os_a11y_provider_active(const Context* ctx) noexcept {
#if defined(_WIN32) && ETCH_ENABLE_OS_A11Y
    return win32_a11y_provider_active(ctx);
#elif ETCH_HAS_ACCESSKIT
    if (!ctx || !ctx->enable_os_a11y || ctx->headless || !ctx->active_window) return false;
    const ClaimedWindowSlot* slot = find_claimed_slot(ctx, ctx->active_window);
    auto* ak = slot ? static_cast<AccessKitSlot*>(slot->os_a11y) : nullptr;
    return ak && SDL_GetAtomicInt(&ak->active);
#elif !defined(ETCH_USE_ACCESSKIT) && defined(__ANDROID__) && ETCH_ENABLE_OS_A11Y
    return ctx->enable_os_a11y && !ctx->headless && android_a11y_provider_active();
#elif !defined(ETCH_USE_ACCESSKIT) && ETCH_ENABLE_OS_A11Y && \
    ((defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE))
    return ctx->active_ui && ctx->active_ui->a11y_ever_queried;
#elif (ETCH_HAS_ACCESSKIT || (defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX) || \
    (!defined(ETCH_USE_ACCESSKIT) && ((defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE) || defined(__ANDROID__))) || \
    (defined(__linux__) && !defined(__ANDROID__))) && ETCH_ENABLE_OS_A11Y
    if (!ctx || !ctx->enable_os_a11y || ctx->headless || !ctx->active_window) return false;
    const ClaimedWindowSlot* slot = find_claimed_slot(ctx, ctx->active_window);
    return slot && slot->os_a11y != nullptr;
#else
    (void)ctx;
    return false;
#endif
}

void os_a11y_notify_commit(Context* ctx) noexcept {
#if defined(_WIN32) && ETCH_ENABLE_OS_A11Y
    win32_a11y_notify_commit(ctx);
#elif (ETCH_HAS_ACCESSKIT || (defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX) || \
    (!defined(ETCH_USE_ACCESSKIT) && ((defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE) || defined(__ANDROID__))) || \
    (defined(__linux__) && !defined(__ANDROID__))) && ETCH_ENABLE_OS_A11Y
    if (!ctx) {
        return;
    }
    if (!ctx->enable_os_a11y || ctx->headless || !ctx->active_window) {
        if (ctx->active_ui) {
            ctx->active_ui->a11y_announce_dirty = false;
        }
        return;
    }
    ClaimedWindowSlot* slot = find_claimed_slot(ctx, ctx->active_window);
    if (!slot || !slot->os_a11y) {
        if (ctx->active_ui) {
            ctx->active_ui->a11y_announce_dirty = false;
        }
        return;
    }
#    if ETCH_HAS_ACCESSKIT
    accesskit_notify_commit(ctx, slot);
#    elif defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
    macos_a11y_notify_commit(ctx, slot);
#    elif !defined(ETCH_USE_ACCESSKIT) && defined(__APPLE__) && defined(__MACH__) && TARGET_OS_IPHONE
    ios_a11y_notify_commit(ctx, slot);
#    elif !defined(ETCH_USE_ACCESSKIT) && defined(__ANDROID__)
    android_a11y_notify_commit(ctx, slot);
#    elif defined(__linux__) && !defined(__ANDROID__)
    linux_atspi_notify_commit(ctx, slot);
#    endif
#else
    if (ctx && ctx->active_ui) {
        ctx->active_ui->a11y_announce_dirty = false;
    }
#endif
}

void set_os_a11y_enabled(Context* ctx_arg, bool enabled) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return;
    }
    ctx->enable_os_a11y = enabled;
    if (ctx->headless) {
        return;
    }
    for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
        ClaimedWindowSlot* slot = ctx->claimed_windows[i];
        if (!slot || !slot->window) {
            continue;
        }
        if (enabled) {
            os_a11y_attach_window(ctx, slot);
        } else {
            os_a11y_detach_window(ctx, slot);
        }
    }
}

bool os_a11y_enabled(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx && ctx->enable_os_a11y;
}

bool os_a11y_active(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx || !ctx->enable_os_a11y || ctx->headless) {
        return false;
    }
    SDL_Window* target = window ? window : (ctx->active_window ? ctx->active_window : ctx->window);
    const ClaimedWindowSlot* slot = find_claimed_slot(ctx, target);
    return slot && slot->os_a11y != nullptr;
}

void set_window_refresh_callback(Context* ctx_arg, WindowRefreshFn fn, void* user_data) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) {
        return;
    }
    ctx->c_refresh_fn = nullptr;
    ctx->c_refresh_user_data = nullptr;
    ctx->refresh_fn = fn;
    ctx->refresh_user_data = fn ? user_data : nullptr;
    sync_window_event_watch(ctx);
}

bool set_window_fullscreen(bool fullscreen, SDL_Window* window) noexcept {
    Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? (ctx->active_window ? ctx->active_window : ctx->window) : nullptr);
    if (!target || (ctx && ctx->headless && !window)) {
        return false;
    }
    const bool ok = SDL_SetWindowFullscreen(target, fullscreen);
    if (ok) {
        SDL_SyncWindow(target);
    }
    if (ok && ctx) {
        WindowUiState* ui = window_ui(ctx, target);
        if (ui) {
            sync_window_metrics_from_os(ui, target);
            ui->redraw_budget = 2u;
        }
        request_window_redraw(ctx, target);
    }
    return ok;
}

bool is_window_fullscreen(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    SDL_Window* target = window ? window : (ctx ? (ctx->active_window ? ctx->active_window : ctx->window) : nullptr);
    if (!target || (ctx && ctx->headless && !window)) {
        return false;
    }
    return (SDL_GetWindowFlags(target) & SDL_WINDOW_FULLSCREEN) != 0u;
}

SafeAreaInsets window_safe_area_insets(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    SDL_Window* target = inset_window(ctx, window);
    const WindowUiState* ui = ctx ? window_ui(ctx, target) : nullptr;
    if (ui) return ui->safe_area_insets;
    return target ? query_window_safe_area(target, SDL_GetWindowDisplayScale(target)) : SafeAreaInsets{};
}

void set_window_safe_area_override(Context* ctx_arg, const SafeAreaInsets* insets, SDL_Window* window) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx) return;
    SDL_Window* target = inset_window(ctx, window);
    WindowUiState* ui = window_ui(ctx, target);
    if (!ui) return;
    ui->has_safe_area_override = insets != nullptr;
    ui->safe_area_insets = insets ? sanitize_insets(*insets) : SafeAreaInsets{};
    if (!insets && target) sync_window_metrics_from_os(ui, target);
    ui->redraw_budget = 2u;
}

SafeAreaInsets window_keyboard_insets(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    const WindowUiState* ui = ctx ? window_ui(ctx, inset_window(ctx, window)) : nullptr;
    return ui ? ui->keyboard_insets : SafeAreaInsets{};
}

void set_window_keyboard_insets(Context* ctx_arg, SafeAreaInsets insets, SDL_Window* window) noexcept {
    Context* ctx = ctx_arg ? ctx_arg : current_context();
    WindowUiState* ui = ctx ? window_ui(ctx, inset_window(ctx, window)) : nullptr;
    if (!ui) return;
    const SafeAreaInsets next = sanitize_insets(insets);
    if (!same_insets(ui->keyboard_insets, next)) {
        ui->keyboard_insets = next;
        ui->redraw_budget = 2u;
    }
}

Padding window_safe_insets(const Context* ctx_arg, SDL_Window* window) noexcept {
    const SafeAreaInsets safe = window_safe_area_insets(ctx_arg, window);
    Padding insets = {.left = safe.left, .right = safe.right, .top = safe.top, .bottom = safe.bottom};
#if defined(__APPLE__) && defined(__MACH__) && TARGET_OS_OSX
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    SDL_Window* target = inset_window(ctx, window);
    const WindowUiState* ui = ctx ? window_ui(ctx, target) : nullptr;
    if (target && ui) {
        const SDL_WindowFlags wflags = SDL_GetWindowFlags(target);
        if (ui->chrome_desc.enabled && ui->chrome_desc.macos_traffic_lights &&
            (wflags & SDL_WINDOW_FULLSCREEN) == 0u &&
            insets.left < ui->chrome_desc.traffic_light_inset_px)
        {
            insets.left = ui->chrome_desc.traffic_light_inset_px;
        }
    }
#endif
    return insets;
}

} // namespace etch
