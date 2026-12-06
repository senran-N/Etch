#include "etch_internal.h"

#if !defined(ETCH_USE_ACCESSKIT) && defined(__APPLE__) && defined(__MACH__) && ETCH_ENABLE_OS_A11Y
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE

#include <CoreGraphics/CGGeometry.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>

namespace etch {
namespace {

struct IosA11yWindow {
    Context* ctx;
    SDL_Window* window;
    ::id view;
    ::id elements;
    uint64_t structure;
    uint32_t focused_id;
};

struct IosA11yElement {
    IosA11yWindow* window;
    uint32_t id;
};

template <typename Result, typename Receiver, typename... Args>
Result ios_a11y_send(Receiver receiver, const char* name, Args... args) noexcept {
    using Fn = Result (*)(Receiver, SEL, Args...);
    return reinterpret_cast<Fn>(objc_msgSend)(receiver, sel_registerName(name), args...);
}

template <typename T>
T ios_a11y_constant(const char* symbol) noexcept {
    const auto* value = static_cast<const T*>(dlsym(RTLD_DEFAULT, symbol));
    return value ? *value : T{};
}

void ios_a11y_post(const char* symbol, ::id argument) noexcept {
    using Post = void (*)(uint32_t, ::id);
    static const auto post = reinterpret_cast<Post>(dlsym(RTLD_DEFAULT, "UIAccessibilityPostNotification"));
    const uint32_t notification = ios_a11y_constant<uint32_t>(symbol);
    if (post && notification) post(notification, argument);
}

char* ios_a11y_element_storage(::id object) noexcept {
    static const ptrdiff_t offset = ivar_getOffset(class_getInstanceVariable(
        objc_getClass("EtchIosA11yElement"), "etchElement"));
    return reinterpret_cast<char*>(object) + offset;
}

IosA11yElement ios_a11y_element(::id object) noexcept {
    IosA11yElement item{};
    std::memcpy(&item, ios_a11y_element_storage(object), sizeof(item));
    return item;
}

const A11yNode* ios_a11y_live_node(IosA11yElement item) noexcept {
    return item.window ? find_a11y_node(item.id, item.window->ctx, item.window->window) : nullptr;
}

::id ios_a11y_string(Str text) noexcept {
    if (!text.length) return nullptr;
    auto str = ios_a11y_send<::id>(objc_getClass("NSString"), "alloc");
    str = ios_a11y_send<::id>(str, "initWithBytes:length:encoding:", text.chars,
        static_cast<uintptr_t>(text.length), uintptr_t{4}); // NSUTF8StringEncoding
    return ios_a11y_send<::id>(str, "autorelease");
}

::id ios_a11y_label(::id self, SEL) noexcept {
    const auto* node = ios_a11y_live_node(ios_a11y_element(self));
    return node ? ios_a11y_string(node->label) : nullptr;
}

::id ios_a11y_value(::id self, SEL) noexcept {
    const IosA11yElement item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node) return nullptr;
    if (node->value_text.length) return ios_a11y_string(node->value_text);
    if (node->role == A11yRole::Checkbox || node->role == A11yRole::Switch) {
        const Context* ctx = item.window ? item.window->ctx : nullptr;
        const Str on_lbl = ctx ? resolve_ui_string(ctx->ui_strings.on, str_lit("On")) : str_lit("On");
        const Str off_lbl = ctx ? resolve_ui_string(ctx->ui_strings.off, str_lit("Off")) : str_lit("Off");
        return ios_a11y_string(node->state_flags & A11yState_Checked ? on_lbl : off_lbl);
    }
    return nullptr;
}

uint64_t ios_a11y_traits(::id self, SEL) noexcept {
    const auto* node = ios_a11y_live_node(ios_a11y_element(self));
    if (!node) return 0u;
    uint64_t traits = 0u;
    auto add = [&](const char* name) { traits |= ios_a11y_constant<uint64_t>(name); };
    if (node->state_flags & A11yState_Disabled) add("UIAccessibilityTraitNotEnabled");
    if (node->state_flags & A11yState_Selected) add("UIAccessibilityTraitSelected");
    if (node->actions_mask & (a11y_action_bit(A11yAction::Increment) | a11y_action_bit(A11yAction::Decrement)))
        add("UIAccessibilityTraitAdjustable");
    if (node->role == A11yRole::Link) add("UIAccessibilityTraitLink");
    else if (node->role == A11yRole::Heading) add("UIAccessibilityTraitHeader");
    else if (node->role == A11yRole::Figure) add("UIAccessibilityTraitImage");
    else if (node->actions_mask & a11y_action_bit(A11yAction::Press)) add("UIAccessibilityTraitButton");
    else if (node->role == A11yRole::StaticText) add("UIAccessibilityTraitStaticText");
    return traits;
}

CGRect ios_a11y_frame(::id self, SEL) noexcept {
    const IosA11yElement item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node) return {};
    const float pixel_density = SDL_GetWindowPixelDensity(item.window->window);
    const auto* ui = window_ui(item.window->ctx, item.window->window);
    const float scale = pixel_density > 0.0f ? ui->dpi_scale / pixel_density : 1.0f;
    const Rect r = node->bounds;
    return CGRectMake(r.x * scale, r.y * scale, r.w * scale, r.h * scale);
}

BOOL ios_a11y_is_element(::id self, SEL) noexcept {
    const auto* node = ios_a11y_live_node(ios_a11y_element(self));
    return node && node->bounds.w > 0.0f && node->bounds.h > 0.0f &&
        (node->label.length || node->value_text.length || node->actions_mask);
}

bool ios_a11y_perform(IosA11yElement item, A11yAction action) noexcept {
    return item.window && perform_a11y_action(item.id, action, 0.0f, {}, item.window->ctx, item.window->window);
}

BOOL ios_a11y_activate(::id self, SEL) noexcept { return ios_a11y_perform(ios_a11y_element(self), A11yAction::Press); }
void ios_a11y_increment(::id self, SEL) noexcept { ios_a11y_perform(ios_a11y_element(self), A11yAction::Increment); }
void ios_a11y_decrement(::id self, SEL) noexcept { ios_a11y_perform(ios_a11y_element(self), A11yAction::Decrement); }

BOOL ios_a11y_scroll(::id self, SEL, intptr_t direction) noexcept {
    // UIKit scroll directions up, down, next and previous.
    if (direction < 3 || direction > 6) return false;
    IosA11yElement item = ios_a11y_element(self);
    const auto action = direction == 3 || direction == 6 ? A11yAction::ScrollUp : A11yAction::ScrollDown;
    while (item.id) {
        if (ios_a11y_perform(item, action)) return true;
        const auto* node = ios_a11y_live_node(item);
        item.id = node ? node->parent_id : 0u;
    }
    return false;
}

Class ios_a11y_element_class() noexcept {
    Class cls = objc_getClass("EtchIosA11yElement");
    if (cls) return cls;
    const Class base = objc_getClass("UIAccessibilityElement");
    if (!base) return nullptr;
    cls = objc_allocateClassPair(base, "EtchIosA11yElement", 0);
    if (!cls) return nullptr;
    const uint8_t alignment = alignof(IosA11yElement) == 8 ? 3 : 2;
    if (!class_addIvar(cls, "etchElement", sizeof(IosA11yElement), alignment, "[1C]")) {
        objc_disposeClassPair(cls);
        return nullptr;
    }
#ifdef OBJC_BOOL_IS_BOOL
#if OBJC_BOOL_IS_BOOL
    constexpr const char* bool_signature = "B@:";
    constexpr const char* scroll_signature = "B@:q";
#else
    constexpr const char* bool_signature = "c@:";
    constexpr const char* scroll_signature = "c@:q";
#endif
#else
    constexpr const char* bool_signature = "c@:";
    constexpr const char* scroll_signature = "c@:q";
#endif
    const struct { const char* selector; IMP implementation; const char* encoding; } methods[] = {
        {"accessibilityLabel", reinterpret_cast<IMP>(ios_a11y_label), "@@:"},
        {"accessibilityValue", reinterpret_cast<IMP>(ios_a11y_value), "@@:"},
        {"accessibilityTraits", reinterpret_cast<IMP>(ios_a11y_traits), "Q@:"},
        {"accessibilityFrameInContainerSpace", reinterpret_cast<IMP>(ios_a11y_frame), "{CGRect={CGPoint=dd}{CGSize=dd}}@:"},
        {"isAccessibilityElement", reinterpret_cast<IMP>(ios_a11y_is_element), bool_signature},
        {"accessibilityActivate", reinterpret_cast<IMP>(ios_a11y_activate), bool_signature},
        {"accessibilityIncrement", reinterpret_cast<IMP>(ios_a11y_increment), "v@:"},
        {"accessibilityDecrement", reinterpret_cast<IMP>(ios_a11y_decrement), "v@:"},
        {"accessibilityScroll:", reinterpret_cast<IMP>(ios_a11y_scroll), scroll_signature},
    };
    for (const auto& method : methods) {
        if (!class_addMethod(cls, sel_registerName(method.selector), method.implementation, method.encoding)) {
            objc_disposeClassPair(cls);
            return nullptr;
        }
    }
    objc_registerClassPair(cls);
    return cls;
}

void ios_a11y_clear(IosA11yWindow& window) noexcept {
    const auto count = ios_a11y_send<uintptr_t>(window.elements, "count");
    const IosA11yElement retired{};
    for (uintptr_t i = 0; i < count; ++i) {
        auto element = ios_a11y_send<::id>(window.elements, "objectAtIndex:", i);
        std::memcpy(ios_a11y_element_storage(element), &retired, sizeof(retired));
    }
    ios_a11y_send<void>(window.view, "setAccessibilityElements:", static_cast<::id>(nullptr));
    ios_a11y_send<void>(window.elements, "release");
    window.elements = nullptr;
}

} // namespace

void ios_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ios_a11y_element_class()) return;
    auto window = static_cast<::id>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr));
    auto controller = ios_a11y_send<::id>(window, "rootViewController");
    auto view = ios_a11y_send<::id>(controller, "view");
    if (!view) return;
    auto* a11y = static_cast<IosA11yWindow*>(std::malloc(sizeof(IosA11yWindow)));
    if (!a11y) return;
    *a11y = {ctx, slot->window, ios_a11y_send<::id>(view, "retain"), nullptr, 0u, 0u};
    slot->os_a11y = a11y;
}

void ios_a11y_detach_window(ClaimedWindowSlot* slot) noexcept {
    auto* window = static_cast<IosA11yWindow*>(slot->os_a11y);
    if (!window) return;
    ios_a11y_clear(*window);
    ios_a11y_send<void>(window->view, "release");
    slot->os_a11y = nullptr;
    std::free(window);
}

void ios_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    auto& window = *static_cast<IosA11yWindow*>(slot->os_a11y);
    const auto all = frame_a11y_nodes(ctx, slot->window);
    const auto nodes = all.empty() ? all : all.subspan(1);
    uint64_t signature = 14695981039346656037ULL;
    uint32_t focused_id = 0u;
    for (const A11yNode& node : nodes) {
        signature = (signature ^ node.id) * 1099511628211ULL;
        signature = (signature ^ node.parent_id) * 1099511628211ULL;
        signature = (signature ^ static_cast<uint8_t>(node.role)) * 1099511628211ULL;
        if (node.state_flags & A11yState_Focused) focused_id = node.id;
    }
    const bool rebuild = !window.elements || signature != window.structure;
    if (rebuild) {
        ios_a11y_clear(window);
        auto array = ios_a11y_send<::id>(objc_getClass("NSMutableArray"), "alloc");
        window.elements = ios_a11y_send<::id>(array, "initWithCapacity:", static_cast<uintptr_t>(nodes.size()));
        Class cls = ios_a11y_element_class();
        for (const A11yNode& node : nodes) {
            auto object = ios_a11y_send<::id>(ios_a11y_send<::id>(cls, "alloc"), "initWithAccessibilityContainer:", window.view);
            if (!object) continue;
            const IosA11yElement item{&window, node.id};
            std::memcpy(ios_a11y_element_storage(object), &item, sizeof(item));
            ios_a11y_send<void>(window.elements, "addObject:", object);
            ios_a11y_send<void>(object, "release");
        }
        ios_a11y_send<void>(window.view, "setAccessibilityElements:", window.elements);
        window.structure = signature;
    }
    if (rebuild || focused_id != window.focused_id) {
        ::id focused = nullptr;
        const auto count = ios_a11y_send<uintptr_t>(window.elements, "count");
        for (uintptr_t i = 0; focused_id && i < count; ++i) {
            const auto element = ios_a11y_send<::id>(window.elements, "objectAtIndex:", i);
            if (ios_a11y_element(element).id == focused_id) { focused = element; break; }
        }
        ios_a11y_post("UIAccessibilityLayoutChangedNotification", focused);
        window.focused_id = focused_id;
    }
    if (slot->ui.a11y_announce_dirty) {
        ios_a11y_post("UIAccessibilityAnnouncementNotification",
            ios_a11y_string({slot->ui.a11y_announce_buf, slot->ui.a11y_announce_len}));
        slot->ui.a11y_announce_dirty = false;
    }
}

} // namespace etch
#endif
#endif
