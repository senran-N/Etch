#include "etch_internal.h"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE
#include <CoreGraphics/CGGeometry.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>

namespace etch {
namespace {

template <typename Result, typename Receiver, typename... Args>
Result ios_message(Receiver receiver, const char* selector, Args... args) noexcept {
    using Fn = Result (*)(Receiver, SEL, Args...);
    return reinterpret_cast<Fn>(objc_msgSend)(receiver, sel_registerName(selector), args...);
}

template <typename... Args>
CGRect ios_rect_message(::id receiver, const char* selector, Args... args) noexcept {
#if defined(__x86_64__) || defined(__arm__)
    using Fn = CGRect (*)(::id, SEL, Args...);
    return reinterpret_cast<Fn>(objc_msgSend_stret)(receiver, sel_registerName(selector), args...);
#else
    return ios_message<CGRect>(receiver, selector, args...);
#endif
}

::id ios_uikit_constant(const char* symbol) noexcept {
    const auto* value = static_cast<const ::id*>(dlsym(RTLD_DEFAULT, symbol));
    return value ? *value : nullptr;
}

::id ios_notification_center() noexcept {
    return ios_message<::id>(objc_getClass("NSNotificationCenter"), "defaultCenter");
}

struct IosKeyboardObserverData {
    Context* ctx;
    SDL_Window* window;
};

ptrdiff_t ios_keyboard_data_offset(Class cls) noexcept {
    return ivar_getOffset(class_getInstanceVariable(cls, "etchKeyboardData"));
}

void ios_keyboard_notification(::id observer, SEL, ::id notification) noexcept {
    IosKeyboardObserverData data = {};
    std::memcpy(&data, reinterpret_cast<const char*>(observer) + ios_keyboard_data_offset(object_getClass(observer)), sizeof(data));

    const ::id name = ios_message<::id>(notification, "name");
    if (ios_message<BOOL>(name, "isEqual:", ios_uikit_constant("UIKeyboardWillHideNotification"))) {
        set_window_keyboard_insets(data.ctx, {}, data.window);
        return;
    }

    const auto props = SDL_GetWindowProperties(data.window);
    const auto ui_window = static_cast<::id>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr));
    const auto info = ios_message<::id>(notification, "userInfo");
    const auto key = ios_uikit_constant("UIKeyboardFrameEndUserInfoKey");
    if (!ui_window || !key || !ios_message<BOOL>(ui_window, "isKeyWindow")) return;
    const auto value = ios_message<::id>(info, "objectForKey:", key);
    if (!value) return;

    const auto screen = ios_message<::id>(ui_window, "screen");
    const auto coordinates = ios_message<::id>(screen, "coordinateSpace");
    const CGRect keyboard = ios_rect_message(value, "CGRectValue");
    const CGRect local = ios_rect_message(ui_window, "convertRect:fromCoordinateSpace:", keyboard, coordinates);
    const CGRect bounds = ios_rect_message(ui_window, "bounds");
    const CGRect intersection = CGRectIntersection(bounds, local);
    SafeAreaInsets insets = {};
    if (!CGRectIsEmpty(intersection)) {
        WindowUiState* ui = window_ui(data.ctx, data.window);
        if (!ui || ui->dpi_scale <= 0.0f) return;
        const float scale = SDL_GetWindowPixelDensity(data.window) / ui->dpi_scale;
        if (CGRectGetWidth(intersection) >= CGRectGetWidth(bounds)) {
            if (CGRectGetMaxY(intersection) >= CGRectGetMaxY(bounds))
                insets.bottom = static_cast<float>(CGRectGetHeight(intersection)) * scale;
            else if (CGRectGetMinY(intersection) <= CGRectGetMinY(bounds))
                insets.top = static_cast<float>(CGRectGetHeight(intersection)) * scale;
        } else if (CGRectGetHeight(intersection) >= CGRectGetHeight(bounds)) {
            if (CGRectGetMaxX(intersection) >= CGRectGetMaxX(bounds))
                insets.right = static_cast<float>(CGRectGetWidth(intersection)) * scale;
            else if (CGRectGetMinX(intersection) <= CGRectGetMinX(bounds))
                insets.left = static_cast<float>(CGRectGetWidth(intersection)) * scale;
        }
    }
    set_window_keyboard_insets(data.ctx, insets, data.window);
}

Class ios_keyboard_observer_class() noexcept {
    Class cls = objc_getClass("EtchKeyboardObserver");
    if (cls) return cls;
    cls = objc_allocateClassPair(objc_getClass("NSObject"), "EtchKeyboardObserver", 0);
    if (!cls) return nullptr;
    const uint8_t alignment = alignof(IosKeyboardObserverData) == 8 ? 3 : 2;
    if (!class_addIvar(cls, "etchKeyboardData", sizeof(IosKeyboardObserverData), alignment, "{EtchKeyboardData=^v^v}") ||
        !class_addMethod(cls, sel_registerName("etchKeyboardNotification:"),
            reinterpret_cast<IMP>(ios_keyboard_notification), "v@:@")) {
        objc_disposeClassPair(cls);
        return nullptr;
    }
    objc_registerClassPair(cls);
    return cls;
}

void SDLCALL ios_haptic_on_main(void* userdata) {
    const auto style = *static_cast<const HapticStyle*>(userdata);
    const char* class_name = style <= HapticStyle::Heavy ? "UIImpactFeedbackGenerator"
        : style == HapticStyle::Selection ? "UISelectionFeedbackGenerator" : "UINotificationFeedbackGenerator";
    Class cls = objc_getClass(class_name);
    if (!cls) return;
    ::id instance = ios_message<::id>(cls, "alloc");
    if (style <= HapticStyle::Heavy) {
        instance = ios_message<::id>(instance, "initWithStyle:", static_cast<intptr_t>(style));
        ios_message<void>(instance, "impactOccurred");
    } else {
        instance = ios_message<::id>(instance, "init");
        if (style == HapticStyle::Selection) {
            ios_message<void>(instance, "selectionChanged");
        } else {
            ios_message<void>(instance, "notificationOccurred:", static_cast<intptr_t>(style) - static_cast<intptr_t>(HapticStyle::Success));
        }
    }
    ios_message<void>(instance, "release");
}

} // namespace

void mobile_trigger_haptic_ios(HapticStyle style) noexcept {
    SDL_RunOnMainThread(ios_haptic_on_main, &style, true);
}

float mobile_query_text_scale_ios() noexcept {
    if (!SDL_IsMainThread()) return 1.0f;
    const auto app = ios_message<::id>(objc_getClass("UIApplication"), "sharedApplication");
    const auto category = ios_message<::id>(app, "preferredContentSizeCategory");
    constexpr struct { const char* symbol; float scale; } scales[] = {
        {"UIContentSizeCategoryExtraSmall", 0.82f},
        {"UIContentSizeCategorySmall", 0.88f},
        {"UIContentSizeCategoryMedium", 0.94f},
        {"UIContentSizeCategoryExtraLarge", 1.12f},
        {"UIContentSizeCategoryExtraExtraLarge", 1.24f},
        {"UIContentSizeCategoryExtraExtraExtraLarge", 1.35f},
        {"UIContentSizeCategoryAccessibilityMedium", 1.50f},
        {"UIContentSizeCategoryAccessibilityLarge", 1.62f},
        {"UIContentSizeCategoryAccessibilityExtraLarge", 1.75f},
        {"UIContentSizeCategoryAccessibilityExtraExtraLarge", 1.88f},
        {"UIContentSizeCategoryAccessibilityExtraExtraExtraLarge", 2.0f},
    };
    for (const auto& entry : scales) {
        if (ios_message<BOOL>(category, "isEqual:", ios_uikit_constant(entry.symbol))) return entry.scale;
    }
    return 1.0f;
}

bool mobile_query_reduced_motion_ios() noexcept {
    using Fn = BOOL (*)();
    const auto reduce_motion = reinterpret_cast<Fn>(dlsym(RTLD_DEFAULT, "UIAccessibilityIsReduceMotionEnabled"));
    return reduce_motion && reduce_motion();
}

void mobile_ios_attach_keyboard_observer(Context* ctx, SDL_Window* window) noexcept {
    Class cls = ios_keyboard_observer_class();
    if (!cls) return;
    const auto observer = ios_message<::id>(ios_message<::id>(cls, "alloc"), "init");
    if (!observer) return;
    const IosKeyboardObserverData data = {ctx, window};
    std::memcpy(reinterpret_cast<char*>(observer) + ios_keyboard_data_offset(cls), &data, sizeof(data));
    const auto center = ios_notification_center();
    const auto selector = sel_registerName("etchKeyboardNotification:");
    for (const char* symbol : {"UIKeyboardWillChangeFrameNotification", "UIKeyboardWillHideNotification"}) {
        if (const auto name = ios_uikit_constant(symbol))
            ios_message<void>(center, "addObserver:selector:name:object:", observer, selector, name, static_cast<::id>(nullptr));
    }
    find_claimed_slot(ctx, window)->keyboard_observer = observer;
}

void mobile_ios_detach_keyboard_observer(ClaimedWindowSlot* slot) noexcept {
    const auto observer = static_cast<::id>(slot->keyboard_observer);
    if (!observer) return;
    ios_message<void>(ios_notification_center(), "removeObserver:", observer);
    ios_message<void>(observer, "release");
    slot->keyboard_observer = nullptr;
}

} // namespace etch
#endif
