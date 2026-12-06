// Native maximize hit testing is independent of the optional accessibility bridge.
#include "etch_internal.h"

#if defined(_WIN32)
#include <cwchar>
#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#elif defined(__APPLE__)
#include <CoreText/CoreText.h>
#include <TargetConditionals.h>
#if !TARGET_OS_IPHONE
#include <CoreGraphics/CGGeometry.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#endif

namespace etch {
namespace {
#if defined(_WIN32)
constexpr UINT_PTR kChromeSubclassId = 0x45544348u;
constexpr LONG_PTR kNativeFrameFixedStyle = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
constexpr LONG_PTR kNativeFrameStyle = kNativeFrameFixedStyle | WS_THICKFRAME | WS_MAXIMIZEBOX;
constexpr LONG_PTR kNativeFrameMask = kNativeFrameStyle | WS_POPUP;
void chrome_mouse_event(ClaimedWindowSlot* slot, UINT msg, POINT point) noexcept {
    SDL_Event event={};
    const Uint32 window_id=SDL_GetWindowID(slot->window);
    if (msg==WM_NCMOUSEMOVE || msg==WM_NCMOUSELEAVE) {
        event.type=SDL_EVENT_MOUSE_MOTION;event.motion.windowID=window_id;
        event.motion.x=static_cast<float>(point.x);event.motion.y=static_cast<float>(point.y);
    } else {
        const bool down=msg==WM_NCLBUTTONDOWN || msg==WM_NCLBUTTONDBLCLK;
        event.type=down?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID=window_id;event.button.button=SDL_BUTTON_LEFT;event.button.down=down;
        event.button.clicks=msg==WM_NCLBUTTONDBLCLK?2:1;
        event.button.x=static_cast<float>(point.x);event.button.y=static_cast<float>(point.y);
    }
    SDL_PushEvent(&event);
}
bool uses_system_backdrop(WindowBackdrop backdrop) noexcept {
    return backdrop == WindowBackdrop::SystemMica || backdrop == WindowBackdrop::SystemAcrylic;
}
float chrome_client_to_logical_scale(const ClaimedWindowSlot* slot) noexcept {
    const float density = SDL_GetWindowPixelDensity(slot->window);
    const float dpi = (slot->ui.dpi_scale > 0.0f) ? slot->ui.dpi_scale : 1.0f;
    return ((density > 0.0f) ? density : 1.0f) / dpi;
}
void apply_win32_dwm_margins(HWND hwnd, const ClaimedWindowSlot* slot) noexcept {
    if (uses_system_backdrop(slot->ui.chrome_desc.backdrop)) {
        const MARGINS sheet = {-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(hwnd, &sheet);
    } else if (slot->native_frame_applied) {
        const MARGINS thin = {1, 1, 1, 1};
        DwmExtendFrameIntoClientArea(hwnd, &thin);
    } else {
        const MARGINS none = {0, 0, 0, 0};
        DwmExtendFrameIntoClientArea(hwnd, &none);
    }
}
void apply_win32_dwm_corners(HWND hwnd, ClaimedWindowSlot* slot) noexcept {
    const bool maximized = IsZoomed(hwnd) != FALSE;
    const DWM_WINDOW_CORNER_PREFERENCE corners = slot->ui.chrome_desc.enabled
        ? (maximized ? DWMWCP_DONOTROUND : DWMWCP_ROUND)
        : DWMWCP_DEFAULT;
    const uint32_t corners_u32 = static_cast<uint32_t>(corners);
    if (!slot->dwm_attrs_initialized || slot->applied_corners != corners_u32) {
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
        slot->applied_corners = corners_u32;
    }
}
LRESULT CALLBACK chrome_subclass_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) noexcept {
    auto* slot = reinterpret_cast<ClaimedWindowSlot*>(dwRefData);
    if (!slot || !slot->window) {
        if (msg == WM_NCDESTROY) RemoveWindowSubclass(hwnd, chrome_subclass_proc, uIdSubclass);
        return DefSubclassProc(hwnd, msg, wparam, lparam);
    }
    if (slot->native_frame_applied && msg == WM_ERASEBKGND) {
        return 1;
    }
    if (msg == WM_ENTERSIZEMOVE) {
        slot->in_win32_sizemove = true;
        slot->in_win32_sizing = false;
    } else if (msg == WM_SIZING) {
        slot->in_win32_sizing = true;
    } else if (msg == WM_MOVING) {
        slot->in_win32_sizing = false;
    } else if (msg == WM_EXITSIZEMOVE) {
        slot->in_win32_sizemove = false;
        slot->in_win32_sizing = false;
    }
    if (slot->native_frame_applied && msg == WM_NCCALCSIZE && wparam && !IsIconic(hwnd)) {
        if (IsZoomed(hwnd)) {
            auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam);
            HMONITOR mon = MonitorFromRect(&params->rgrc[0], MONITOR_DEFAULTTONEAREST);
            MONITORINFO monitor = {};
            monitor.cbSize = sizeof(monitor);
            if (GetMonitorInfoW(mon, &monitor)) {
                RECT rc = monitor.rcWork;
                // Preserve 1px clearance on auto-hide taskbar edge so the taskbar can wake on hover.
                APPBARDATA abd = {};
                abd.cbSize = sizeof(abd);
                if ((SHAppBarMessage(ABM_GETSTATE, &abd) & ABS_AUTOHIDE) != 0 &&
                    SHAppBarMessage(ABM_GETTASKBARPOS, &abd) != 0 &&
                    MonitorFromRect(&abd.rc, MONITOR_DEFAULTTONEAREST) == mon)
                {
                    if (abd.uEdge == ABE_BOTTOM && rc.bottom == monitor.rcMonitor.bottom) rc.bottom -= 1;
                    else if (abd.uEdge == ABE_TOP && rc.top == monitor.rcMonitor.top) rc.top += 1;
                    else if (abd.uEdge == ABE_LEFT && rc.left == monitor.rcMonitor.left) rc.left += 1;
                    else if (abd.uEdge == ABE_RIGHT && rc.right == monitor.rcMonitor.right) rc.right -= 1;
                }
                params->rgrc[0] = rc;
            }
        }
        return 0;
    }
    if ((slot->native_frame_applied || uses_system_backdrop(slot->ui.chrome_desc.backdrop)) &&
        (msg == WM_ACTIVATE || msg == WM_DWMCOMPOSITIONCHANGED))
    {
        apply_win32_dwm_margins(hwnd, slot);
    }
    if (slot->dwm_attrs_initialized &&
        (msg == WM_ACTIVATE || msg == WM_DWMCOMPOSITIONCHANGED || (msg == WM_SIZE && wparam != SIZE_MINIMIZED)))
    {
        apply_win32_dwm_corners(hwnd, slot);
    }
    if (msg == WM_NCHITTEST) {
        POINT point = {static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
        ScreenToClient(hwnd, &point);
        const float scale = chrome_client_to_logical_scale(slot);
        if (evaluate_window_hit(slot->chrome_context, {point.x * scale, point.y * scale}, slot->window) == WindowHit::Maximize) return HTMAXBUTTON;
    }
    POINT max_point = {static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
    bool over_custom_max = false;
    if ((msg == WM_NCMOUSEMOVE || msg == WM_NCLBUTTONDOWN || msg == WM_NCLBUTTONDBLCLK || msg == WM_NCLBUTTONUP) &&
        wparam == HTMAXBUTTON && slot->ui.chrome_desc.enabled)
    {
        ScreenToClient(hwnd, &max_point);
        const float scale = chrome_client_to_logical_scale(slot);
        over_custom_max = evaluate_window_hit(slot->chrome_context, {max_point.x * scale, max_point.y * scale}, slot->window) == WindowHit::Maximize;
    }
    if (msg == WM_NCMOUSEMOVE && !slot->native_max_press && (over_custom_max || slot->native_max_hover)) {
        POINT point = {static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
        ScreenToClient(hwnd, &point);
        chrome_mouse_event(slot, msg, point);
        slot->native_max_hover = over_custom_max;
        if (over_custom_max) {
            TRACKMOUSEEVENT track = {sizeof(TRACKMOUSEEVENT), TME_LEAVE | TME_NONCLIENT, hwnd, 0};
            TrackMouseEvent(&track);
        }
        return DefSubclassProc(hwnd, msg, wparam, lparam);
    }
    if (msg == WM_NCMOUSELEAVE) {
        if (!slot->native_max_press && slot->native_max_hover) {
            slot->native_max_hover = false;
            POINT cur = {};
            RECT rc = {};
            bool inject_leave = true;
            if (GetCursorPos(&cur) && ScreenToClient(hwnd, &cur) && GetClientRect(hwnd, &rc)) {
                if (PtInRect(&rc, cur) != FALSE) {
                    const float scale = chrome_client_to_logical_scale(slot);
                    const bool still_over_max =
                        evaluate_window_hit(slot->chrome_context, {cur.x * scale, cur.y * scale}, slot->window) == WindowHit::Maximize;
                    // Only clear hover when the cursor left the client rect or remained over the maximize rect
                    // (e.g., Windows 11 Snap Layout flyout intercepted the pointer). Adjacent client UI receives WM_MOUSEMOVE.
                    inject_leave = still_over_max;
                }
            }
            if (inject_leave) {
                chrome_mouse_event(slot, msg, {-1, -1});
            }
        }
        return DefSubclassProc(hwnd, msg, wparam, lparam);
    }
    if ((msg == WM_NCLBUTTONDOWN || msg == WM_NCLBUTTONDBLCLK) && over_custom_max) {
        POINT point = {static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
        ScreenToClient(hwnd, &point);
        slot->native_max_hover = false;
        slot->native_max_press = true;
        if (GetActiveWindow() != hwnd) {
            SetActiveWindow(hwnd);
            if (GetActiveWindow() != hwnd && IsWindowVisible(hwnd)) {
                SetForegroundWindow(hwnd);
            }
        }
        SetCapture(hwnd);
        chrome_mouse_event(slot, msg, point);
        return 0;
    }
    if ((msg == WM_LBUTTONUP || msg == WM_NCLBUTTONUP) && slot->native_max_press) {
        POINT point = {static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
        if (msg == WM_NCLBUTTONUP) ScreenToClient(hwnd, &point);
        slot->native_max_press = false;
        if (GetCapture() == hwnd) {
            ReleaseCapture();
        }
        chrome_mouse_event(slot, msg, point);
        return 0;
    }
    if (msg == WM_NCLBUTTONUP && over_custom_max) {
        return 0;
    }
    if (msg == WM_CAPTURECHANGED && slot->native_max_press && reinterpret_cast<HWND>(lparam) != hwnd) {
        slot->native_max_press = false; slot->ui.event_pointer_down = false;
        slot->ui.prev_pointer_down = false; slot->ui.active_id = 0; slot->ui.redraw_budget = 2;
    }
    if (msg == WM_NCDESTROY) {
        slot->in_win32_sizemove = false;
        slot->in_win32_sizing = false;
        slot->chrome_subclass_attached = false;
        RemoveWindowSubclass(hwnd, chrome_subclass_proc, uIdSubclass);
    }
    return DefSubclassProc(hwnd, msg, wparam, lparam);
}

} // namespace

void apply_win32_chrome(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (!hwnd) return;
    slot->chrome_context = ctx;
    if (!slot->chrome_subclass_attached) {
        if (!SetWindowSubclass(hwnd, chrome_subclass_proc, kChromeSubclassId, reinterpret_cast<DWORD_PTR>(slot))) return;
        slot->chrome_subclass_attached = true;
    }
    const WindowBackdrop backdrop = slot->ui.chrome_desc.backdrop;
    if (!slot->dwm_attrs_initialized || slot->applied_backdrop != backdrop) {
        const DWM_SYSTEMBACKDROP_TYPE material = backdrop == WindowBackdrop::SystemMica ? DWMSBT_MAINWINDOW :
            backdrop == WindowBackdrop::SystemAcrylic ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
        DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof(material));
        slot->applied_backdrop = backdrop;
    }
    const SDL_WindowFlags flags = SDL_GetWindowFlags(slot->window);
    const bool native = slot->ui.chrome_desc.enabled && (flags & SDL_WINDOW_BORDERLESS) != 0 && (flags & SDL_WINDOW_FULLSCREEN) == 0;
    const bool native_changed = (native != slot->native_frame_applied);
    if (native_changed) {
        if (native) {
            slot->native_chrome_style = uintptr_t(GetWindowLongPtrW(hwnd, GWL_STYLE) & kNativeFrameMask);
            slot->native_frame_applied = true;
            const LONG_PTR desired = ((flags & SDL_WINDOW_RESIZABLE) != 0) ? kNativeFrameStyle : kNativeFrameFixedStyle;
            SetWindowLongPtrW(hwnd, GWL_STYLE, (GetWindowLongPtrW(hwnd, GWL_STYLE) & ~kNativeFrameMask) | desired);
        } else {
            slot->native_frame_applied = false;
            SetWindowLongPtrW(hwnd, GWL_STYLE, (GetWindowLongPtrW(hwnd, GWL_STYLE) & ~kNativeFrameMask) | LONG_PTR(slot->native_chrome_style));
        }
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    if (native && (!slot->dwm_attrs_initialized || native_changed)) {
        const DWMNCRENDERINGPOLICY policy = DWMNCRP_ENABLED;
        DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
    }
    if (!slot->dwm_attrs_initialized || native_changed ||
        slot->applied_margins_native != slot->native_frame_applied ||
        slot->applied_margins_backdrop != backdrop) {
        apply_win32_dwm_margins(hwnd, slot);
        slot->applied_margins_native = slot->native_frame_applied;
        slot->applied_margins_backdrop = backdrop;
    }
    apply_win32_dwm_corners(hwnd, slot);
    const Color bg = ctx->base_theme.bg_canvas;
    const bool dark_bool = (int(bg.r) + int(bg.g) + int(bg.b)) < 384;
    if (!slot->dwm_attrs_initialized || slot->applied_dark != dark_bool) {
        const BOOL dark = dark_bool ? TRUE : FALSE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        slot->applied_dark = dark_bool;
    }
    const Color border = Color::blend_over(bg, ctx->base_theme.border_subtle);
    const COLORREF border_ref = RGB(border.r, border.g, border.b);
    const uint32_t border_u32 = static_cast<uint32_t>(border_ref);
    if (!slot->dwm_attrs_initialized || slot->applied_border_ref != border_u32) {
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(34), &border_ref, sizeof(border_ref));
        slot->applied_border_ref = border_u32;
    }
    slot->dwm_attrs_initialized = true;
}

namespace {
#endif
} // namespace

void detach_win32_chrome(ClaimedWindowSlot* slot) noexcept {
#if defined(_WIN32)
    if (!slot->chrome_subclass_attached) return;
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd && IsWindow(hwnd)) {
        if (slot->native_frame_applied) {
            slot->native_frame_applied = false;
            SetWindowLongPtrW(hwnd, GWL_STYLE, (GetWindowLongPtrW(hwnd, GWL_STYLE) & ~kNativeFrameMask) | LONG_PTR(slot->native_chrome_style));
            const MARGINS margins = {}; DwmExtendFrameIntoClientArea(hwnd, &margins);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
        RemoveWindowSubclass(hwnd, chrome_subclass_proc, kChromeSubclassId);
    }
    slot->chrome_subclass_attached = false;
    slot->in_win32_sizemove = false;
    slot->in_win32_sizing = false;
    slot->dwm_attrs_initialized = false;
#else
    (void)slot;
#endif
}

#if defined(__APPLE__) && !TARGET_OS_IPHONE
namespace {
void macos_remove_visual_effect_view(ClaimedWindowSlot* slot) noexcept {
    if (!slot || !slot->macos_visual_effect_view) return;
    using VoidFn = void (*)(::id, SEL);
    using AllocFn = ::id (*)(Class, SEL);
    using SetBoolFn = void (*)(::id, SEL, signed char);
    using SetIdFn = void (*)(::id, SEL, ::id);
    ::id vev = reinterpret_cast<::id>(slot->macos_visual_effect_view);
    reinterpret_cast<VoidFn>(objc_msgSend)(vev, sel_registerName("removeFromSuperview"));
    reinterpret_cast<VoidFn>(objc_msgSend)(vev, sel_registerName("release"));
    slot->macos_visual_effect_view = nullptr;
    if (slot->window) {
        if (void* nswin = SDL_GetPointerProperty(
                SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr))
        {
            ::id win_obj = reinterpret_cast<::id>(nswin);
            reinterpret_cast<SetBoolFn>(objc_msgSend)(win_obj, sel_registerName("setOpaque:"), static_cast<signed char>(1));
            if (Class ns_color = objc_getClass("NSColor")) {
                if (::id bg_col = reinterpret_cast<AllocFn>(objc_msgSend)(ns_color, sel_registerName("windowBackgroundColor"))) {
                    reinterpret_cast<SetIdFn>(objc_msgSend)(win_obj, sel_registerName("setBackgroundColor:"), bg_col);
                }
            }
        }
    }
}
} // namespace
#endif

void macos_apply_window_backdrop(ClaimedWindowSlot* slot, WindowBackdrop backdrop, bool dark) noexcept {
#if defined(__APPLE__) && !TARGET_OS_IPHONE
    if (!slot || !slot->window) return;
    void* nswin = SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!nswin) return;
    ::id win_obj = reinterpret_cast<::id>(nswin);
    using GetIdFn = ::id (*)(::id, SEL);
    using AllocFn = ::id (*)(Class, SEL);
    using InitFrameFn = ::id (*)(::id, SEL, CGRect);
    using SetMaskFn = void (*)(::id, SEL, unsigned long);
    using SetBoolFn = void (*)(::id, SEL, signed char);
    using SetLongFn = void (*)(::id, SEL, long);
    using SetIdFn = void (*)(::id, SEL, ::id);
    using AddSubFn = void (*)(::id, SEL, ::id, long, ::id);
    using StrUtf8Fn = ::id (*)(Class, SEL, const char*);
    using AppNamedFn = ::id (*)(Class, SEL, ::id);

    const bool want_effect = (backdrop == WindowBackdrop::SystemMica || backdrop == WindowBackdrop::SystemAcrylic);
    if (!want_effect) {
        macos_remove_visual_effect_view(slot);
        slot->applied_backdrop = backdrop;
        slot->applied_dark = dark;
        return;
    }

    ::id content_view = reinterpret_cast<GetIdFn>(objc_msgSend)(win_obj, sel_registerName("contentView"));
    if (!content_view) return;

    ::id vev = reinterpret_cast<::id>(slot->macos_visual_effect_view);
    if (!vev) {
        Class vev_cls = objc_getClass("NSVisualEffectView");
        if (!vev_cls) return;
        CGRect bounds = {{0.0, 0.0}, {0.0, 0.0}};
#if defined(__aarch64__)
        using BoundsFn = CGRect (*)(::id, SEL);
        bounds = reinterpret_cast<BoundsFn>(objc_msgSend)(content_view, sel_registerName("bounds"));
#else
        using BoundsStretFn = void (*)(CGRect*, ::id, SEL);
        reinterpret_cast<BoundsStretFn>(objc_msgSend_stret)(&bounds, content_view, sel_registerName("bounds"));
#endif
        vev = reinterpret_cast<AllocFn>(objc_msgSend)(vev_cls, sel_registerName("alloc"));
        if (!vev) return;
        vev = reinterpret_cast<InitFrameFn>(objc_msgSend)(vev, sel_registerName("initWithFrame:"), bounds);
        if (!vev) return;
        // NSViewWidthSizable (2) | NSViewHeightSizable (16) = 18
        reinterpret_cast<SetMaskFn>(objc_msgSend)(vev, sel_registerName("setAutoresizingMask:"), 18UL);
        reinterpret_cast<SetBoolFn>(objc_msgSend)(vev, sel_registerName("setWantsLayer:"), static_cast<signed char>(1));
        // NSVisualEffectBlendingModeBehindWindow = 0, NSVisualEffectStateFollowsWindowActiveState = 0
        reinterpret_cast<SetLongFn>(objc_msgSend)(vev, sel_registerName("setBlendingMode:"), 0L);
        reinterpret_cast<SetLongFn>(objc_msgSend)(vev, sel_registerName("setState:"), 0L);
        // NSWindowBelow = -1
        reinterpret_cast<AddSubFn>(objc_msgSend)(content_view, sel_registerName("addSubview:positioned:relativeTo:"), vev, -1L, nullptr);
        reinterpret_cast<SetBoolFn>(objc_msgSend)(win_obj, sel_registerName("setOpaque:"), static_cast<signed char>(0));
        if (Class ns_color = objc_getClass("NSColor")) {
            ::id clear_col = reinterpret_cast<AllocFn>(objc_msgSend)(ns_color, sel_registerName("clearColor"));
            if (clear_col) {
                reinterpret_cast<SetIdFn>(objc_msgSend)(win_obj, sel_registerName("setBackgroundColor:"), clear_col);
            }
        }
        slot->macos_visual_effect_view = vev;
    }

    // NSVisualEffectMaterialUnderWindowBackground = 21 (Mica), NSVisualEffectMaterialHUDWindow = 13 (Acrylic)
    const long material = (backdrop == WindowBackdrop::SystemMica) ? 21L : 13L;
    reinterpret_cast<SetLongFn>(objc_msgSend)(vev, sel_registerName("setMaterial:"), material);
    Class ns_app_cls = objc_getClass("NSAppearance");
    Class ns_str = objc_getClass("NSString");
    if (ns_app_cls && ns_str) {
        const char* app_name = dark ? "NSAppearanceNameVibrantDark" : "NSAppearanceNameVibrantLight";
        ::id name_s = reinterpret_cast<StrUtf8Fn>(objc_msgSend)(ns_str, sel_registerName("stringWithUTF8String:"), app_name);
        if (name_s) {
            ::id appearance = reinterpret_cast<AppNamedFn>(objc_msgSend)(ns_app_cls, sel_registerName("appearanceNamed:"), name_s);
            if (appearance) {
                reinterpret_cast<SetIdFn>(objc_msgSend)(vev, sel_registerName("setAppearance:"), appearance);
            }
        }
    }
    slot->applied_backdrop = backdrop;
    slot->applied_dark = dark;
#else
    (void)slot;
    (void)backdrop;
    (void)dark;
#endif
}

void detach_macos_chrome(ClaimedWindowSlot* slot) noexcept {
#if defined(__APPLE__) && !TARGET_OS_IPHONE
    if (!slot) return;
    macos_remove_visual_effect_view(slot);
    slot->macos_chrome_applied = false;
#else
    (void)slot;
#endif
}

bool win32_is_zoomed(SDL_Window* window) noexcept {
#if defined(_WIN32)
    if (!window) return false;
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    return hwnd && IsWindow(hwnd) && IsZoomed(hwnd) != FALSE;
#else
    (void)window;
    return false;
#endif
}

void win32_maximize_window(SDL_Window* window) noexcept {
#if defined(_WIN32)
    if (!window) return;
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd && IsWindow(hwnd) && IsWindowVisible(hwnd) && !IsZoomed(hwnd)) {
        ShowWindow(hwnd, SW_MAXIMIZE);
    }
#else
    (void)window;
#endif
}

void win32_restore_window(SDL_Window* window) noexcept {
#if defined(_WIN32)
    if (!window) return;
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd && IsWindow(hwnd) && IsWindowVisible(hwnd) && IsZoomed(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }
#else
    (void)window;
#endif
}

namespace {

#if defined(_WIN32)
bool wstr_icontains(const wchar_t* hay, const wchar_t* needle) noexcept {
    if (!hay || !needle || !needle[0]) return false;
    return std::wcsstr(hay, needle) != nullptr;
}
void wstr_tolower(const wchar_t* src, wchar_t* dst, size_t cap) noexcept {
    size_t i = 0;
    for (; i + 1u < cap && src[i]; ++i) {
        const wchar_t c = src[i];
        dst[i] = (c >= L'A' && c <= L'Z') ? static_cast<wchar_t>(c + (L'a' - L'A')) : c;
    }
    dst[i] = L'\0';
}
bool wstr_ends_with_font_ext(const wchar_t* lower_s) noexcept {
    const size_t len = std::wcslen(lower_s);
    if (len < 4u) return false;
    const wchar_t* tail = lower_s + (len - 4u);
    return std::wcscmp(tail, L".ttf") == 0 || std::wcscmp(tail, L".ttc") == 0 || std::wcscmp(tail, L".otf") == 0;
}
#endif

} // namespace

bool win32_find_system_font_path(Str family_name, FontWeight weight, char* out_path, size_t out_cap) noexcept {
#if defined(_WIN32)
    if (!family_name.chars || family_name.length == 0u || !out_path || out_cap == 0u) return false;
    wchar_t fam_raw[128] = {};
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, family_name.chars, static_cast<int>(family_name.length), fam_raw, 127);
    if (wlen <= 0) return false;
    fam_raw[wlen] = L'\0';
    wchar_t fam_lower[128] = {};
    wstr_tolower(fam_raw, fam_lower, 128u);
    const size_t fam_len = std::wcslen(fam_lower);
    if (fam_len == 0u) return false;

    const HKEY roots[2] = {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER};
    int best_score = -100000;
    wchar_t best_data[512] = {};
    bool found = false;

    for (HKEY root : roots) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &key) != ERROR_SUCCESS) {
            continue;
        }
        for (DWORD idx = 0u; ; ++idx) {
            wchar_t val_name[256] = {};
            DWORD val_len = 256u;
            wchar_t data[512] = {};
            DWORD data_bytes = sizeof(data) - sizeof(wchar_t);
            DWORD type = 0u;
            const LONG rc = RegEnumValueW(key, idx, val_name, &val_len, nullptr, &type, reinterpret_cast<LPBYTE>(data), &data_bytes);
            if (rc == ERROR_NO_MORE_ITEMS) break;
            if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || data_bytes < 4u) continue;
            data[data_bytes / sizeof(wchar_t)] = L'\0';

            wchar_t val_lower[256] = {};
            wchar_t data_lower[512] = {};
            wstr_tolower(val_name, val_lower, 256u);
            wstr_tolower(data, data_lower, 512u);
            if (!wstr_ends_with_font_ext(data_lower)) continue;

            const wchar_t* hit = std::wcsstr(val_lower, fam_lower);
            if (!hit) continue;

            int score = 20;
            if (hit == val_lower) {
                score += 40;
                const wchar_t after = val_lower[fam_len];
                if (after == L'\0' || after == L' ' || after == L'(' || after == L'&') score += 30;
            }
            const bool has_bold = wstr_icontains(val_lower, L"bold");
            const bool has_semibold = wstr_icontains(val_lower, L"semibold") || wstr_icontains(val_lower, L"semi bold") || wstr_icontains(val_lower, L"demi");
            const bool has_medium = wstr_icontains(val_lower, L"medium");
            const bool has_italic = wstr_icontains(val_lower, L"italic") || wstr_icontains(val_lower, L"oblique");
            const bool has_light = wstr_icontains(val_lower, L"light") || wstr_icontains(val_lower, L"thin");
            const bool has_black = wstr_icontains(val_lower, L"black") || wstr_icontains(val_lower, L"heavy");
            const bool has_mono = wstr_icontains(val_lower, L"mono") || wstr_icontains(val_lower, L"code");

            switch (weight) {
                case FontWeight::Bold:
                    if (has_bold && !has_semibold) score += 45;
                    else if (has_semibold) score += 10;
                    if (has_italic) score -= 25;
                    if (has_light) score -= 20;
                    break;
                case FontWeight::SemiBold:
                    if (has_semibold) score += 45;
                    else if (has_bold) score += 15;
                    if (has_italic) score -= 25;
                    break;
                case FontWeight::Medium:
                    if (has_medium) score += 45;
                    else if (has_semibold) score += 15;
                    if (has_italic) score -= 25;
                    break;
                case FontWeight::Italic:
                    if (has_italic) score += 45;
                    if (has_bold) score -= 15;
                    break;
                case FontWeight::Mono:
                    if (has_mono) score += 30;
                    if (has_bold || has_italic) score -= 20;
                    break;
                case FontWeight::Regular:
                default:
                    if (!has_bold && !has_semibold && !has_medium && !has_italic && !has_light && !has_black) score += 35;
                    else score -= 25;
                    break;
            }
            if (!found || score > best_score) {
                best_score = score;
                std::wcsncpy(best_data, data, 511u);
                best_data[511] = L'\0';
                found = true;
            }
        }
        RegCloseKey(key);
    }
    if (!found) return false;
    wchar_t expanded[512] = {};
    const DWORD exp_n = ExpandEnvironmentStringsW(best_data, expanded, 512u);
    const wchar_t* final_w = (exp_n > 0u && exp_n <= 512u) ? expanded : best_data;
    const int n = WideCharToMultiByte(CP_UTF8, 0, final_w, -1, out_path, static_cast<int>(out_cap), nullptr, nullptr);
    return n > 0;
#elif defined(__APPLE__)
    if (!family_name.chars || family_name.length == 0u || !out_path || out_cap == 0u) return false;
    CFStringRef fam = CFStringCreateWithBytes(
        kCFAllocatorDefault,
        reinterpret_cast<const UInt8*>(family_name.chars),
        static_cast<CFIndex>(family_name.length),
        kCFStringEncodingUTF8,
        false);
    if (!fam) return false;
    double ct_weight = 0.0;
    uint32_t symbolic = 0u;
    switch (weight) {
        case FontWeight::Medium:   ct_weight = 0.23; break;
        case FontWeight::SemiBold: ct_weight = 0.30; break;
        case FontWeight::Bold:     ct_weight = 0.40; symbolic = kCTFontTraitBold; break;
        case FontWeight::Italic:   symbolic = kCTFontTraitItalic; break;
        case FontWeight::Mono:     symbolic = kCTFontTraitMonoSpace; break;
        case FontWeight::Regular:
        default: break;
    }
    CFMutableDictionaryRef traits = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef attrs = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    bool ok = false;
    if (traits && attrs) {
        CFNumberRef wnum = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &ct_weight);
        if (wnum) {
            CFDictionarySetValue(traits, kCTFontWeightTrait, wnum);
            CFRelease(wnum);
        }
        if (symbolic != 0u) {
            const int32_t sym_i32 = static_cast<int32_t>(symbolic);
            CFNumberRef snum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &sym_i32);
            if (snum) {
                CFDictionarySetValue(traits, kCTFontSymbolicTrait, snum);
                CFRelease(snum);
            }
        }
        CFDictionarySetValue(attrs, kCTFontFamilyNameAttribute, fam);
        CFDictionarySetValue(attrs, kCTFontTraitsAttribute, traits);
        CTFontDescriptorRef req = CTFontDescriptorCreateWithAttributes(attrs);
        if (req) {
            CTFontDescriptorRef matched = CTFontDescriptorCreateMatchingFontDescriptor(req, nullptr);
            CTFontDescriptorRef src_desc = matched ? matched : req;
            CFURLRef url = static_cast<CFURLRef>(CTFontDescriptorCopyAttribute(src_desc, kCTFontURLAttribute));
            if (url) {
                ok = CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(out_path), static_cast<CFIndex>(out_cap)) != 0;
                CFRelease(url);
            }
            if (matched) CFRelease(matched);
            CFRelease(req);
        }
    }
    if (attrs) CFRelease(attrs);
    if (traits) CFRelease(traits);
    CFRelease(fam);
    return ok && out_path[0] != '\0';
#elif defined(__linux__) && !defined(__ANDROID__)
    if (!family_name.chars || family_name.length == 0u || !out_path || out_cap == 0u) return false;
    struct FcConfig;
    struct FcPattern;
    enum FcMatchKind : int { FcMatchPattern = 0 };
    enum FcResult : int { FcResultMatch = 0 };
    struct FcApi {
        void* so;
        bool loaded;
        bool ok;
        int (*init)();
        FcPattern* (*pat_create)();
        void (*pat_destroy)(FcPattern*);
        int (*pat_add_string)(FcPattern*, const char*, const unsigned char*);
        int (*pat_add_int)(FcPattern*, const char*, int);
        int (*cfg_sub)(FcConfig*, FcPattern*, FcMatchKind);
        void (*def_sub)(FcPattern*);
        FcPattern* (*font_match)(FcConfig*, FcPattern*, FcResult*);
        FcResult (*pat_get_str)(const FcPattern*, const char*, int, unsigned char**);
    };
    static FcApi g_fc = {};
    if (!g_fc.loaded) {
        g_fc.loaded = true;
        g_fc.so = dlopen("libfontconfig.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (g_fc.so) {
            auto sym = [](void* h, const char* s) noexcept { return dlsym(h, s); };
            g_fc.init = reinterpret_cast<decltype(g_fc.init)>(sym(g_fc.so, "FcInit"));
            g_fc.pat_create = reinterpret_cast<decltype(g_fc.pat_create)>(sym(g_fc.so, "FcPatternCreate"));
            g_fc.pat_destroy = reinterpret_cast<decltype(g_fc.pat_destroy)>(sym(g_fc.so, "FcPatternDestroy"));
            g_fc.pat_add_string = reinterpret_cast<decltype(g_fc.pat_add_string)>(sym(g_fc.so, "FcPatternAddString"));
            g_fc.pat_add_int = reinterpret_cast<decltype(g_fc.pat_add_int)>(sym(g_fc.so, "FcPatternAddInteger"));
            g_fc.cfg_sub = reinterpret_cast<decltype(g_fc.cfg_sub)>(sym(g_fc.so, "FcConfigSubstitute"));
            g_fc.def_sub = reinterpret_cast<decltype(g_fc.def_sub)>(sym(g_fc.so, "FcDefaultSubstitute"));
            g_fc.font_match = reinterpret_cast<decltype(g_fc.font_match)>(sym(g_fc.so, "FcFontMatch"));
            g_fc.pat_get_str = reinterpret_cast<decltype(g_fc.pat_get_str)>(sym(g_fc.so, "FcPatternGetString"));
            g_fc.ok = (g_fc.init && g_fc.pat_create && g_fc.pat_destroy && g_fc.pat_add_string &&
                       g_fc.pat_add_int && g_fc.cfg_sub && g_fc.def_sub && g_fc.font_match && g_fc.pat_get_str);
            if (g_fc.ok) (void)g_fc.init();
        }
    }
    if (!g_fc.ok) return false;
    char fam_z[128] = {};
    const uint32_t flen = utf8_clamp_boundary(family_name.chars, family_name.length,
        family_name.length < 127u ? family_name.length : 127u);
    std::memcpy(fam_z, family_name.chars, flen);
    fam_z[flen] = '\0';
    FcPattern* pat = g_fc.pat_create();
    if (!pat) return false;
    g_fc.pat_add_string(pat, "family", reinterpret_cast<const unsigned char*>(fam_z));
    // Standard Fontconfig constants: FC_WEIGHT_REGULAR=80, MEDIUM=100, DEMIBOLD=180, BOLD=200; FC_SLANT_ITALIC=100; FC_MONO=100.
    int fc_weight = 80;
    int fc_slant = 0;
    if (weight == FontWeight::Medium) fc_weight = 100;
    else if (weight == FontWeight::SemiBold) fc_weight = 180;
    else if (weight == FontWeight::Bold) fc_weight = 200;
    else if (weight == FontWeight::Italic) fc_slant = 100;
    else if (weight == FontWeight::Mono) g_fc.pat_add_int(pat, "spacing", 100);
    g_fc.pat_add_int(pat, "weight", fc_weight);
    g_fc.pat_add_int(pat, "slant", fc_slant);
    g_fc.cfg_sub(nullptr, pat, FcMatchPattern);
    g_fc.def_sub(pat);
    FcResult res = FcResultMatch;
    FcPattern* match = g_fc.font_match(nullptr, pat, &res);
    bool ok = false;
    if (match) {
        unsigned char* file = nullptr;
        if (g_fc.pat_get_str(match, "file", 0, &file) == FcResultMatch && file && file[0] != '\0') {
            const size_t n = std::strlen(reinterpret_cast<const char*>(file));
            if (n > 0u && n < out_cap) {
                std::memcpy(out_path, file, n + 1u);
                ok = true;
            }
        }
        g_fc.pat_destroy(match);
    }
    g_fc.pat_destroy(pat);
    return ok;
#else
    (void)family_name; (void)weight; (void)out_path; (void)out_cap;
    return false;
#endif
}

SDL_HitTestResult SDLCALL etch_sdl_hit_test(SDL_Window* win, const SDL_Point* area, void* data) noexcept {
    const Context* ctx = static_cast<const Context*>(data);
    if (!ctx || !area) {
        return SDL_HITTEST_NORMAL;
    }
    const Vec2 logical_pos = window_to_logical_pos_for(
        ctx, win, static_cast<float>(area->x), static_cast<float>(area->y));
    switch (evaluate_window_hit(ctx, logical_pos, win)) {
        case WindowHit::Caption:           return SDL_HITTEST_DRAGGABLE;
        case WindowHit::ResizeTopLeft:     return SDL_HITTEST_RESIZE_TOPLEFT;
        case WindowHit::ResizeTop:         return SDL_HITTEST_RESIZE_TOP;
        case WindowHit::ResizeTopRight:    return SDL_HITTEST_RESIZE_TOPRIGHT;
        case WindowHit::ResizeRight:       return SDL_HITTEST_RESIZE_RIGHT;
        case WindowHit::ResizeBottomRight: return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        case WindowHit::ResizeBottom:      return SDL_HITTEST_RESIZE_BOTTOM;
        case WindowHit::ResizeBottomLeft:  return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        case WindowHit::ResizeLeft:        return SDL_HITTEST_RESIZE_LEFT;
        case WindowHit::Maximize:
        case WindowHit::Normal:
        case WindowHit::Client:
        default:                           return SDL_HITTEST_NORMAL;
    }
}

void set_window_chrome(const WindowChromeDesc& desc, SDL_Window* window) noexcept {
    Context* ctx = current_context();
    if (!ctx) {
        return;
    }
    WindowChromeDesc clean = desc;
    if (clean.border_thickness < 0.0f) {
        clean.border_thickness = 0.0f;
    }
    if (clean.corner_size < clean.border_thickness) {
        clean.corner_size = clean.border_thickness;
    }
    if (!std::isfinite(clean.traffic_light_inset_px) || clean.traffic_light_inset_px < 0.0f) {
        clean.traffic_light_inset_px = 0.0f;
    }
    WindowUiState* ui = window_ui(ctx, window ? window : ctx->active_window);
    if (!ui) return;
    ui->chrome_desc = clean;
    ui->redraw_budget = 2;
    if (!ctx->headless) {
        for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
            if (!ctx->claimed_windows[i]) continue;
            ClaimedWindowSlot& slot = *ctx->claimed_windows[i];
            if (!slot.window || &slot.ui != ui) {
                continue;
            }
            if (clean.enabled) {
                if (SDL_SetWindowHitTest(slot.window, etch_sdl_hit_test, ctx)) {
                    slot.hit_test_attached = true;
                }
            } else if (slot.hit_test_attached) {
                SDL_SetWindowHitTest(slot.window, nullptr, nullptr);
                slot.hit_test_attached = false;
            }
            apply_platform_window_chrome(ctx, &slot);
        }
    }
    request_redraw(ctx);
}

void window_drag_region(Rect rect_logical) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !std::isfinite(rect_logical.x) || !std::isfinite(rect_logical.y) ||
        !std::isfinite(rect_logical.w) || !std::isfinite(rect_logical.h) || rect_logical.w <= 0.0f || rect_logical.h <= 0.0f) {
        return;
    }
    ctx->active_ui->pending_chrome_drag_rects.push(rect_logical);
}

void window_client_region(Rect rect_logical) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || !std::isfinite(rect_logical.x) || !std::isfinite(rect_logical.y) ||
        !std::isfinite(rect_logical.w) || !std::isfinite(rect_logical.h) || rect_logical.w <= 0.0f || rect_logical.h <= 0.0f) {
        return;
    }
    auto* ui = ctx->active_ui;
    if (ui->pending_chrome_client_rects.count < kMaxChromeClientRects) {
        ui->pending_chrome_client_rects.push(rect_logical);
    }
}

void window_maximize_button_region(Rect rect_logical) noexcept {
    Context* ctx=current_context();
    if (!ctx || !ctx->in_frame || !std::isfinite(rect_logical.x) || !std::isfinite(rect_logical.y) ||
        !std::isfinite(rect_logical.w) || !std::isfinite(rect_logical.h) || rect_logical.w<0 || rect_logical.h<0) return;
    ctx->active_ui->pending_chrome_maximize_rect=rect_logical;ctx->active_ui->pending_chrome_maximize_id=0;
}
void window_maximize_button_region(uint32_t element_id) noexcept {
    Context* ctx=current_context();
    if (!ctx || !ctx->in_frame) return;
    ctx->active_ui->pending_chrome_maximize_id=element_id;ctx->active_ui->pending_chrome_maximize_rect={};
}

WindowHit evaluate_window_hit(const Context* ctx, Vec2 logical_pos, SDL_Window* window) noexcept {
    const WindowUiState* ui = ctx ? window_ui(ctx, window ? window : ctx->active_window) : nullptr;
    if (!ui || !ui->chrome_desc.enabled) {
        return WindowHit::Normal;
    }
    SDL_Window* target = window ? window : ctx->active_window;
    float w = 0.0f;
    float h = 0.0f;
    bool maximized = false;
    bool fullscreen = false;
    if (target && (!ctx->headless || window != nullptr)) {
        int iw = 0;
        int ih = 0;
        SDL_GetWindowSize(target, &iw, &ih);
        const float density = SDL_GetWindowPixelDensity(target);
        const float dpi = (ui->dpi_scale > 0.0f) ? ui->dpi_scale : 1.0f;
        const float scale = ((density > 0.0f) ? density : 1.0f) / dpi;
        const Vec2 win_sz = {static_cast<float>(iw) * scale, static_cast<float>(ih) * scale};
        w = win_sz.x;
        h = win_sz.y;
        const SDL_WindowFlags wflags = SDL_GetWindowFlags(target);
        maximized = ((wflags & SDL_WINDOW_MAXIMIZED) != 0u) || win32_is_zoomed(target);
        fullscreen = (wflags & SDL_WINDOW_FULLSCREEN) != 0u;
    } else {
        const float dpi = (ui->dpi_scale > 0.0f) ? ui->dpi_scale : 1.0f;
        w = static_cast<float>(ui->viewport_w) / dpi;
        h = static_cast<float>(ui->viewport_h) / dpi;
    }
    if (w <= 0.0f || h <= 0.0f ||
        logical_pos.x < 0.0f || logical_pos.y < 0.0f ||
        logical_pos.x >= w || logical_pos.y >= h)
    {
        return WindowHit::Normal;
    }
    if (fullscreen) {
        return WindowHit::Client;
    }

    if (ui->chrome_desc.resizable && !maximized) {
        const float b = ui->chrome_desc.border_thickness;
        const float c = ui->chrome_desc.corner_size;
        const bool left_edge = logical_pos.x < b;
        const bool right_edge = logical_pos.x >= (w - b);
        const bool top_edge = logical_pos.y < b;
        const bool bottom_edge = logical_pos.y >= (h - b);
        const bool left_corner = logical_pos.x < c;
        const bool right_corner = logical_pos.x >= (w - c);
        const bool top_corner = logical_pos.y < c;
        const bool bottom_corner = logical_pos.y >= (h - c);
        if (left_edge || right_edge || top_edge || bottom_edge) {
            if (top_corner && left_corner) return WindowHit::ResizeTopLeft;
            if (top_corner && right_corner) return WindowHit::ResizeTopRight;
            if (bottom_corner && left_corner) return WindowHit::ResizeBottomLeft;
            if (bottom_corner && right_corner) return WindowHit::ResizeBottomRight;
            if (top_edge) return WindowHit::ResizeTop;
            if (bottom_edge) return WindowHit::ResizeBottom;
            if (left_edge) return WindowHit::ResizeLeft;
            if (right_edge) return WindowHit::ResizeRight;
        }
    }

    if (ui->chrome_desc.resizable && ui->chrome_maximize_rect.contains(logical_pos)) return WindowHit::Maximize;
    for (uint32_t i = 0u; i < ui->chrome_client_rects.count; ++i) {
        if (ui->chrome_client_rects.data[i].contains(logical_pos)) {
            return WindowHit::Client;
        }
    }
    for (uint32_t i = 0u; i < ui->chrome_drag_rects.count; ++i) {
        if (ui->chrome_drag_rects.data[i].contains(logical_pos)) {
            return WindowHit::Caption;
        }
    }
    return WindowHit::Client;
}

void minimize_window(SDL_Window* window) noexcept {
    Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->active_window : nullptr);
    if (target && (!ctx || !ctx->headless)) {
        SDL_MinimizeWindow(target);
        if (ctx) {
            request_redraw(ctx);
        }
    }
}

void maximize_window(SDL_Window* window) noexcept {
    Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->active_window : nullptr);
    if (target && (!ctx || !ctx->headless)) {
        SDL_MaximizeWindow(target);
        win32_maximize_window(target);
        if (ctx) {
            request_redraw(ctx);
        }
    }
}

void restore_window(SDL_Window* window) noexcept {
    Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->active_window : nullptr);
    if (target && (!ctx || !ctx->headless)) {
        SDL_RestoreWindow(target);
        win32_restore_window(target);
        if (ctx) {
            request_redraw(ctx);
        }
    }
}

bool is_window_maximized(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->active_window : nullptr);
    if (!target || (ctx && ctx->headless)) {
        return false;
    }
    return ((SDL_GetWindowFlags(target) & SDL_WINDOW_MAXIMIZED) != 0u) || win32_is_zoomed(target);
}

bool is_window_minimized(const Context* ctx_arg, SDL_Window* window) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    SDL_Window* target = window ? window : (ctx ? (ctx->active_window ? ctx->active_window : ctx->window) : nullptr);
    if (!target || (ctx && ctx->headless)) {
        return false;
    }
    return (SDL_GetWindowFlags(target) & SDL_WINDOW_MINIMIZED) != 0u;
}

} // namespace etch
