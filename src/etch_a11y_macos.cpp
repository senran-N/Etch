// macOS NSAccessibility backend.

#include "etch_internal.h"

#ifndef ETCH_ENABLE_OS_A11Y
#    define ETCH_ENABLE_OS_A11Y 1
#endif

#if !defined(ETCH_USE_ACCESSKIT) && defined(__APPLE__) && defined(__MACH__) && ETCH_ENABLE_OS_A11Y
#    include <TargetConditionals.h>
#    if TARGET_OS_OSX
#        include <CoreGraphics/CGGeometry.h>
#        include <dlfcn.h>
#        include <objc/message.h>
#        include <objc/runtime.h>
namespace etch {
namespace {

struct MacOsA11ySlot;

struct MacOsA11yItem {
    MacOsA11ySlot* slot;
    ::id ns_elem;
    uint32_t element_id;
    uint32_t seen_gen;
    uint64_t last_value_hash;
    bool has_value_hash;
};

struct MacOsA11ySlot {
    Context* ctx;
    ClaimedWindowSlot* claimed;
    SDL_Window* window;
    ::id ns_window;
    ::id content_view;
    MacOsA11yItem* items;
    uint32_t item_count;
    uint32_t item_cap;
    uint32_t* id_hash;
    uint32_t id_hash_cap;
    uint32_t rebuild_gen;
    uint64_t prev_struct_hash;
    uint32_t prev_focus_id;
    bool has_prev_snapshot;
};

struct MacOsA11yRuntime {
    bool init;
    bool ok;
    Class elem_cls;
    void (*post_notification)(::id, ::id);
    void (*post_notification_user_info)(::id, ::id, ::id);
    ::id notif_focus_changed;
    ::id notif_layout_changed;
    ::id notif_value_changed;
    ::id notif_announcement_requested;
    ::id key_announcement;
    ::id key_priority;
};

MacOsA11yRuntime g_macos_a11y = {};
const char kMacOsA11yAssocKey = 0;

::id macos_nsstring(const char* utf8, uint32_t len) noexcept {
    if (!utf8 || len == 0u) return nullptr;
    Class ns_str = objc_getClass("NSString");
    if (!ns_str) return nullptr;
    using AllocFn = ::id (*)(Class, SEL);
    using InitBytesFn = ::id (*)(::id, SEL, const void*, unsigned long, unsigned long);
    using AutoreleaseFn = ::id (*)(::id, SEL);
    ::id s = reinterpret_cast<AllocFn>(objc_msgSend)(ns_str, sel_registerName("alloc"));
    if (!s) return nullptr;
    constexpr unsigned long kNSUTF8StringEncoding = 4UL;
    s = reinterpret_cast<InitBytesFn>(objc_msgSend)(
        s, sel_registerName("initWithBytes:length:encoding:"), utf8, static_cast<unsigned long>(len), kNSUTF8StringEncoding);
    if (!s) return nullptr;
    return reinterpret_cast<AutoreleaseFn>(objc_msgSend)(s, sel_registerName("autorelease"));
}

::id macos_nsstring_cstr(const char* cstr) noexcept {
    return cstr ? macos_nsstring(cstr, static_cast<uint32_t>(std::strlen(cstr))) : nullptr;
}

CGRect macos_msg_rect(::id obj, SEL sel) noexcept {
    if (!obj) return CGRect{{0.0, 0.0}, {0.0, 0.0}};
#if defined(__aarch64__)
    using GetRectFn = CGRect (*)(::id, SEL);
    return reinterpret_cast<GetRectFn>(objc_msgSend)(obj, sel);
#else
    using GetRectStretFn = void (*)(CGRect*, ::id, SEL);
    CGRect out = {{0.0, 0.0}, {0.0, 0.0}};
    reinterpret_cast<GetRectStretFn>(objc_msgSend_stret)(&out, obj, sel);
    return out;
#endif
}

const char* etch_to_ns_a11y_role(A11yRole role) noexcept {
    switch (role) {
        case A11yRole::Window:      return "AXWindow";
        case A11yRole::Group:       return "AXGroup";
        case A11yRole::Region:      return "AXGroup";
        case A11yRole::Toolbar:     return "AXToolbar";
        case A11yRole::MenuBar:     return "AXMenuBar";
        case A11yRole::Menu:        return "AXMenu";
        case A11yRole::MenuItem:    return "AXMenuItem";
        case A11yRole::TabList:     return "AXTabGroup";
        case A11yRole::Tab:         return "AXRadioButton";
        case A11yRole::Dialog:      return "AXSheet";
        case A11yRole::ScrollArea:  return "AXScrollArea";
        case A11yRole::List:        return "AXList";
        case A11yRole::ListItem:    return "AXRow";
        case A11yRole::Table:       return "AXTable";
        case A11yRole::Tree:        return "AXOutline";
        case A11yRole::TreeItem:    return "AXRow";
        case A11yRole::StaticText:  return "AXStaticText";
        case A11yRole::Button:      return "AXButton";
        case A11yRole::Checkbox:    return "AXCheckBox";
        case A11yRole::Switch:      return "AXCheckBox";
        case A11yRole::Slider:      return "AXSlider";
        case A11yRole::SpinButton:  return "AXIncrementor";
        case A11yRole::ProgressBar: return "AXProgressIndicator";
        case A11yRole::ComboBox:    return "AXPopUpButton";
        case A11yRole::TextInput:   return "AXTextField";
        case A11yRole::CodeEditor:  return "AXTextArea";
        case A11yRole::Canvas:      return "AXImage";
        case A11yRole::Tooltip:     return "AXHelpTag";
        case A11yRole::Heading:     return "AXHeading";
        case A11yRole::Link:        return "AXLink";
        case A11yRole::Document:    return "AXGroup";
        case A11yRole::Math:        return "AXGroup";
        case A11yRole::Figure:      return "AXImage";
        case A11yRole::Alert:       return "AXGroup";
        case A11yRole::Status:      return "AXGroup";
        default:                    return "AXUnknown";
    }
}

MacOsA11yItem* macos_a11y_get_item(::id self) noexcept {
    return static_cast<MacOsA11yItem*>(objc_getAssociatedObject(self, &kMacOsA11yAssocKey));
}

const A11yNode* macos_a11y_live_node(MacOsA11yItem* item) noexcept {
    if (!item || !item->slot || !item->slot->ctx || !item->slot->window) return nullptr;
    return find_a11y_node(item->element_id, item->slot->ctx, item->slot->window);
}

signed char macos_a11y_is_elem(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    const A11yNode* an = macos_a11y_live_node(item);
    return (an != nullptr) ? static_cast<signed char>(1) : static_cast<signed char>(0);
}

signed char macos_a11y_is_enabled(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    return (an && (an->state_flags & A11yState_Disabled) == 0u) ? static_cast<signed char>(1) : static_cast<signed char>(0);
}

signed char macos_a11y_is_focused(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    return (an && (an->state_flags & A11yState_Focused) != 0u) ? static_cast<signed char>(1) : static_cast<signed char>(0);
}

::id macos_a11y_role(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    return macos_nsstring_cstr(an ? etch_to_ns_a11y_role(an->role) : "AXUnknown");
}

::id macos_a11y_label(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    if (!an) return nullptr;
    return macos_nsstring(an->label.chars, an->label.length);
}

::id macos_a11y_value(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    if (!an) return nullptr;
    if (an->value_text.chars && an->value_text.length > 0u) {
        return macos_nsstring(an->value_text.chars, an->value_text.length);
    }
    if (an->role == A11yRole::Checkbox || an->role == A11yRole::Switch) {
        Class ns_num = objc_getClass("NSNumber");
        using NumIntFn = ::id (*)(Class, SEL, int);
        const int v = ((an->state_flags & A11yState_Checked) != 0u) ? 1 : 0;
        return ns_num ? reinterpret_cast<NumIntFn>(objc_msgSend)(ns_num, sel_registerName("numberWithInt:"), v) : nullptr;
    }
    if (an->role == A11yRole::Slider || an->role == A11yRole::SpinButton || an->role == A11yRole::ProgressBar) {
        Class ns_num = objc_getClass("NSNumber");
        using NumDoubleFn = ::id (*)(Class, SEL, double);
        return ns_num ? reinterpret_cast<NumDoubleFn>(objc_msgSend)(ns_num, sel_registerName("numberWithDouble:"), static_cast<double>(an->value_num)) : nullptr;
    }
    return nullptr;
}

::id macos_a11y_identifier(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!item) return nullptr;
    char buf[24];
    const int n = std::snprintf(buf, sizeof(buf), "etch_%08X", item->element_id);
    return (n > 0) ? macos_nsstring(buf, static_cast<uint32_t>(n)) : nullptr;
}

uint32_t macos_find_item_index(const MacOsA11ySlot* mac, uint32_t elem_id) noexcept {
    if (!mac || elem_id == 0u || !mac->id_hash || mac->id_hash_cap == 0u) return UINT32_MAX;
    const uint32_t mask = mac->id_hash_cap - 1u;
    uint32_t slot = hash_u32(elem_id) & mask;
    for (uint32_t probe = 0u; probe < mac->id_hash_cap; ++probe) {
        const uint32_t entry = mac->id_hash[slot];
        if (entry == 0u) return UINT32_MAX;
        const uint32_t idx = entry - 1u;
        if (idx < mac->item_count && mac->items[idx].element_id == elem_id) return idx;
        slot = (slot + 1u) & mask;
    }
    return UINT32_MAX;
}

bool macos_rebuild_id_hash(MacOsA11ySlot* mac, uint32_t min_items) noexcept {
    uint32_t need = 64u;
    while (need < min_items * 2u) need <<= 1u;
    if (need > mac->id_hash_cap) {
        auto* fresh = static_cast<uint32_t*>(std::calloc(need, sizeof(uint32_t)));
        if (!fresh) return false;
        std::free(mac->id_hash);
        mac->id_hash = fresh;
        mac->id_hash_cap = need;
    } else if (mac->id_hash && mac->id_hash_cap > 0u) {
        std::memset(mac->id_hash, 0, size_t(mac->id_hash_cap) * sizeof(uint32_t));
    }
    const uint32_t mask = mac->id_hash_cap - 1u;
    for (uint32_t i = 0u; i < mac->item_count; ++i) {
        uint32_t slot = hash_u32(mac->items[i].element_id) & mask;
        while (mac->id_hash[slot] != 0u) slot = (slot + 1u) & mask;
        mac->id_hash[slot] = i + 1u;
    }
    return true;
}

void macos_insert_id_hash(MacOsA11ySlot* mac, uint32_t elem_id, uint32_t item_idx) noexcept {
    if (!mac || elem_id == 0u) return;
    if (!mac->id_hash || (mac->item_count * 2u) >= mac->id_hash_cap) {
        (void)macos_rebuild_id_hash(mac, mac->item_count + 16u);
        return;
    }
    const uint32_t mask = mac->id_hash_cap - 1u;
    uint32_t slot = hash_u32(elem_id) & mask;
    while (mac->id_hash[slot] != 0u) slot = (slot + 1u) & mask;
    mac->id_hash[slot] = item_idx + 1u;
}

::id macos_find_item_elem(const MacOsA11ySlot* mac, uint32_t elem_id) noexcept {
    if (!mac) return nullptr;
    const uint32_t idx = macos_find_item_index(mac, elem_id);
    return (idx < mac->item_count) ? mac->items[idx].ns_elem : nullptr;
}

::id macos_a11y_parent(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!item || !item->slot) return nullptr;
    const A11yNode* an = macos_a11y_live_node(item);
    if (an && an->parent_id != 0u) {
        if (::id parent_elem = macos_find_item_elem(item->slot, an->parent_id)) {
            return parent_elem;
        }
    }
    return item->slot->content_view;
}

::id macos_a11y_children(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    const A11yNode* an = macos_a11y_live_node(item);
    if (!an || !item || !item->slot || !item->slot->ctx || !item->slot->window) return nullptr;
    const auto span = frame_a11y_nodes(item->slot->ctx, item->slot->window);
    const uint32_t count = static_cast<uint32_t>(span.size());
    Class ns_marr = objc_getClass("NSMutableArray");
    if (!ns_marr) return nullptr;
    using ArrFn = ::id (*)(Class, SEL);
    using AddObjFn = void (*)(::id, SEL, ::id);
    ::id arr = reinterpret_cast<ArrFn>(objc_msgSend)(ns_marr, sel_registerName("array"));
    if (!arr) return nullptr;
    for (uint32_t ci = an->first_child_idx; ci < count; ci = span[ci].next_sibling_idx) {
        if (::id child = macos_find_item_elem(item->slot, span[ci].id)) {
            reinterpret_cast<AddObjFn>(objc_msgSend)(arr, sel_registerName("addObject:"), child);
        }
    }
    return arr;
}

::id macos_a11y_min_value(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    if (!an || (an->role != A11yRole::Slider && an->role != A11yRole::SpinButton && an->role != A11yRole::ProgressBar)) return nullptr;
    Class ns_num = objc_getClass("NSNumber");
    using NumDoubleFn = ::id (*)(Class, SEL, double);
    return ns_num ? reinterpret_cast<NumDoubleFn>(objc_msgSend)(ns_num, sel_registerName("numberWithDouble:"), static_cast<double>(an->min_value)) : nullptr;
}

::id macos_a11y_max_value(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    if (!an || (an->role != A11yRole::Slider && an->role != A11yRole::SpinButton && an->role != A11yRole::ProgressBar)) return nullptr;
    Class ns_num = objc_getClass("NSNumber");
    using NumDoubleFn = ::id (*)(Class, SEL, double);
    return ns_num ? reinterpret_cast<NumDoubleFn>(objc_msgSend)(ns_num, sel_registerName("numberWithDouble:"), static_cast<double>(an->max_value)) : nullptr;
}

signed char macos_a11y_is_selected(::id self, SEL) noexcept {
    const A11yNode* an = macos_a11y_live_node(macos_a11y_get_item(self));
    return (an && (an->state_flags & A11yState_Selected) != 0u) ? static_cast<signed char>(1) : static_cast<signed char>(0);
}

void macos_a11y_set_focused(::id self, SEL, signed char focused) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!focused || !item || !item->slot || !item->slot->ctx || !item->slot->window) return;
    (void)perform_a11y_action(item->element_id, A11yAction::Focus, 0.0f, {}, item->slot->ctx, item->slot->window);
}

void macos_a11y_set_value(::id self, SEL, ::id val) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!val || !item || !item->slot || !item->slot->ctx || !item->slot->window) return;
    using RespFn = signed char (*)(::id, SEL, SEL);
    const SEL sel_utf8 = sel_registerName("UTF8String");
    const SEL sel_dbl = sel_registerName("doubleValue");
    if (reinterpret_cast<RespFn>(objc_msgSend)(val, sel_registerName("respondsToSelector:"), sel_utf8)) {
        using Utf8Fn = const char* (*)(::id, SEL);
        const char* s = reinterpret_cast<Utf8Fn>(objc_msgSend)(val, sel_utf8);
        if (s) {
            (void)perform_a11y_action(item->element_id, A11yAction::SetValue, 0.0f, str_cstr(s), item->slot->ctx, item->slot->window);
        }
    } else if (reinterpret_cast<RespFn>(objc_msgSend)(val, sel_registerName("respondsToSelector:"), sel_dbl)) {
        using DblFn = double (*)(::id, SEL);
        const float num = static_cast<float>(reinterpret_cast<DblFn>(objc_msgSend)(val, sel_dbl));
        (void)perform_a11y_action(item->element_id, A11yAction::SetValue, num, {}, item->slot->ctx, item->slot->window);
    }
}

signed char macos_a11y_perform_inc(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!item || !item->slot || !item->slot->ctx || !item->slot->window) return 0;
    return perform_a11y_action(item->element_id, A11yAction::Increment, 0.0f, {}, item->slot->ctx, item->slot->window) ? 1 : 0;
}

signed char macos_a11y_perform_dec(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!item || !item->slot || !item->slot->ctx || !item->slot->window) return 0;
    return perform_a11y_action(item->element_id, A11yAction::Decrement, 0.0f, {}, item->slot->ctx, item->slot->window) ? 1 : 0;
}

CGRect macos_a11y_frame(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    const A11yNode* an = macos_a11y_live_node(item);
    if (!an || !item || !item->slot || !item->slot->ns_window || !item->slot->content_view) {
        return CGRect{{0.0, 0.0}, {0.0, 0.0}};
    }
    const WindowUiState* ui = (item->slot->ctx && item->slot->window) ? window_ui(item->slot->ctx, item->slot->window) : nullptr;
    float density = item->slot->window ? SDL_GetWindowPixelDensity(item->slot->window) : 1.0f;
    if (density <= 0.0f) density = 1.0f;
    const double scale = static_cast<double>((ui && ui->dpi_scale > 0.0f) ? (ui->dpi_scale / density) : 1.0f);
    const CGRect view_bounds = macos_msg_rect(item->slot->content_view, sel_registerName("bounds"));
    const double bx = static_cast<double>(an->bounds.x) * scale;
    const double by = static_cast<double>(an->bounds.y) * scale;
    const double bw = static_cast<double>(an->bounds.w) * scale;
    const double bh = static_cast<double>(an->bounds.h) * scale;
    const CGRect local = {
        {bx, view_bounds.size.height - (by + bh)},
        {bw, bh},
    };
#if defined(__aarch64__)
    using ConvertRectFn = CGRect (*)(::id, SEL, CGRect);
    return reinterpret_cast<ConvertRectFn>(objc_msgSend)(item->slot->ns_window, sel_registerName("convertRectToScreen:"), local);
#else
    using ConvertRectStretFn = void (*)(CGRect*, ::id, SEL, CGRect);
    CGRect screen = {{0.0, 0.0}, {0.0, 0.0}};
    reinterpret_cast<ConvertRectStretFn>(objc_msgSend_stret)(&screen, item->slot->ns_window, sel_registerName("convertRectToScreen:"), local);
    return screen;
#endif
}

signed char macos_a11y_perform_press(::id self, SEL) noexcept {
    MacOsA11yItem* item = macos_a11y_get_item(self);
    if (!item || !item->slot || !item->slot->ctx || !item->slot->window) return 0;
    return perform_a11y_action(item->element_id, A11yAction::Press, 0.0f, {}, item->slot->ctx, item->slot->window) ? 1 : 0;
}

bool ensure_macos_a11y_runtime() noexcept {
    if (g_macos_a11y.init) return g_macos_a11y.ok;
    g_macos_a11y.init = true;
    Class super_cls = objc_getClass("NSObject");
    if (!super_cls) return false;
    Class cls = objc_getClass("EtchNSAccessibilityElement");
    if (!cls) {
        cls = objc_allocateClassPair(super_cls, "EtchNSAccessibilityElement", 0u);
        if (!cls) return false;
        class_addMethod(cls, sel_registerName("isAccessibilityElement"), reinterpret_cast<IMP>(macos_a11y_is_elem), "c@:");
        class_addMethod(cls, sel_registerName("isAccessibilityEnabled"), reinterpret_cast<IMP>(macos_a11y_is_enabled), "c@:");
        class_addMethod(cls, sel_registerName("isAccessibilityFocused"), reinterpret_cast<IMP>(macos_a11y_is_focused), "c@:");
        class_addMethod(cls, sel_registerName("isAccessibilitySelected"), reinterpret_cast<IMP>(macos_a11y_is_selected), "c@:");
        class_addMethod(cls, sel_registerName("accessibilityRole"), reinterpret_cast<IMP>(macos_a11y_role), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityLabel"), reinterpret_cast<IMP>(macos_a11y_label), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityValue"), reinterpret_cast<IMP>(macos_a11y_value), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityMinValue"), reinterpret_cast<IMP>(macos_a11y_min_value), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityMaxValue"), reinterpret_cast<IMP>(macos_a11y_max_value), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityIdentifier"), reinterpret_cast<IMP>(macos_a11y_identifier), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityParent"), reinterpret_cast<IMP>(macos_a11y_parent), "@@:");
        class_addMethod(cls, sel_registerName("accessibilityChildren"), reinterpret_cast<IMP>(macos_a11y_children), "@@:");
        class_addMethod(cls, sel_registerName("setAccessibilityFocused:"), reinterpret_cast<IMP>(macos_a11y_set_focused), "v@:c");
        class_addMethod(cls, sel_registerName("setAccessibilityValue:"), reinterpret_cast<IMP>(macos_a11y_set_value), "v@:@");
        class_addMethod(cls, sel_registerName("accessibilityFrame"), reinterpret_cast<IMP>(macos_a11y_frame), "{CGRect={CGPoint=dd}{CGSize=dd}}@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformPress"), reinterpret_cast<IMP>(macos_a11y_perform_press), "c@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformIncrement"), reinterpret_cast<IMP>(macos_a11y_perform_inc), "c@:");
        class_addMethod(cls, sel_registerName("accessibilityPerformDecrement"), reinterpret_cast<IMP>(macos_a11y_perform_dec), "c@:");
        objc_registerClassPair(cls);
    }
    g_macos_a11y.elem_cls = cls;
    g_macos_a11y.post_notification = reinterpret_cast<void (*)(::id, ::id)>(dlsym(RTLD_DEFAULT, "NSAccessibilityPostNotification"));
    g_macos_a11y.post_notification_user_info = reinterpret_cast<void (*)(::id, ::id, ::id)>(
        dlsym(RTLD_DEFAULT, "NSAccessibilityPostNotificationWithUserInfo"));
    auto load_const_id = [](const char* sym) noexcept -> ::id {
        ::id* p = static_cast<::id*>(dlsym(RTLD_DEFAULT, sym));
        return p ? *p : nullptr;
    };
    g_macos_a11y.notif_focus_changed = load_const_id("NSAccessibilityFocusedUIElementChangedNotification");
    g_macos_a11y.notif_layout_changed = load_const_id("NSAccessibilityLayoutChangedNotification");
    g_macos_a11y.notif_value_changed = load_const_id("NSAccessibilityValueChangedNotification");
    g_macos_a11y.notif_announcement_requested = load_const_id("NSAccessibilityAnnouncementRequestedNotification");
    g_macos_a11y.key_announcement = load_const_id("NSAccessibilityAnnouncementKey");
    g_macos_a11y.key_priority = load_const_id("NSAccessibilityPriorityKey");
    g_macos_a11y.ok = (g_macos_a11y.elem_cls != nullptr);
    return g_macos_a11y.ok;
}

void macos_a11y_clear_items(MacOsA11ySlot* mac) noexcept {
    if (!mac) return;
    using ReleaseFn = void (*)(::id, SEL);
    const SEL sel_rel = sel_registerName("release");
    for (uint32_t i = 0u; i < mac->item_count; ++i) {
        if (mac->items[i].ns_elem) {
            objc_setAssociatedObject(mac->items[i].ns_elem, &kMacOsA11yAssocKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
            reinterpret_cast<ReleaseFn>(objc_msgSend)(mac->items[i].ns_elem, sel_rel);
            mac->items[i].ns_elem = nullptr;
        }
    }
    mac->item_count = 0u;
}

uint64_t macos_a11y_value_hash(const A11yNode& an) noexcept {
    uint64_t h = 14695981039346656037ULL;
    auto mix_u32 = [&](uint32_t v) noexcept {
        h ^= v;
        h *= 1099511628211ULL;
    };
    uint32_t num_bits = 0u;
    std::memcpy(&num_bits, &an.value_num, sizeof(num_bits));
    mix_u32(num_bits);
    mix_u32(an.state_flags & A11yState_Checked);
    mix_u32(an.value_text.length);
    if (an.value_text.chars && an.value_text.length > 0u) {
        h ^= fnv1a_64(an.value_text.chars, an.value_text.length);
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace

void macos_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->window || ctx->headless || !ctx->enable_os_a11y || slot->os_a11y != nullptr) return;
    if (!ensure_macos_a11y_runtime()) return;
    void* nswin = SDL_GetPointerProperty(SDL_GetWindowProperties(slot->window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    if (!nswin) return;
    using GetIdFn = ::id (*)(::id, SEL);
    ::id win_obj = reinterpret_cast<::id>(nswin);
    ::id view_obj = reinterpret_cast<GetIdFn>(objc_msgSend)(win_obj, sel_registerName("contentView"));
    if (!view_obj) return;
    auto* mac = static_cast<MacOsA11ySlot*>(std::calloc(1u, sizeof(MacOsA11ySlot)));
    if (!mac) return;
    mac->ctx = ctx;
    mac->claimed = slot;
    mac->window = slot->window;
    mac->ns_window = win_obj;
    mac->content_view = view_obj;
    slot->os_a11y = mac;
}

void macos_a11y_detach_window(ClaimedWindowSlot* slot) noexcept {
    if (!slot || !slot->os_a11y) return;
    auto* mac = static_cast<MacOsA11ySlot*>(slot->os_a11y);
    slot->os_a11y = nullptr;
    if (mac->content_view) {
        using SetIdFn = void (*)(::id, SEL, ::id);
        reinterpret_cast<SetIdFn>(objc_msgSend)(mac->content_view, sel_registerName("setAccessibilityChildren:"), nullptr);
    }
    macos_a11y_clear_items(mac);
    std::free(mac->items);
    std::free(mac->id_hash);
    std::free(mac);
}

void macos_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    if (!ctx || !slot || !slot->os_a11y) return;
    auto* mac = static_cast<MacOsA11ySlot*>(slot->os_a11y);
    const auto span = frame_a11y_nodes(ctx, slot->window);
    const uint32_t count = static_cast<uint32_t>(span.size());

    uint64_t sh = 14695981039346656037ULL ^ count;
    sh *= 1099511628211ULL;
    for (uint32_t i = 0u; i < count; ++i) {
        sh ^= span[i].id;
        sh *= 1099511628211ULL;
        sh ^= span[i].parent_id;
        sh *= 1099511628211ULL;
        sh ^= static_cast<uint8_t>(span[i].role);
        sh *= 1099511628211ULL;
    }

    if (!mac->has_prev_snapshot || sh != mac->prev_struct_hash) {
        if (++mac->rebuild_gen == 0u) {
            for (uint32_t i = 0u; i < mac->item_count; ++i) mac->items[i].seen_gen = 0u;
            mac->rebuild_gen = 1u;
        }
        const uint32_t gen = mac->rebuild_gen;
        using AllocClsFn = ::id (*)(Class, SEL);
        using InitIdFn = ::id (*)(::id, SEL);
        using ReleaseFn = void (*)(::id, SEL);
        using ArrCapFn = ::id (*)(Class, SEL, unsigned long);
        using AddObjFn = void (*)(::id, SEL, ::id);
        using SetIdFn = void (*)(::id, SEL, ::id);
        const SEL sel_alloc = sel_registerName("alloc");
        const SEL sel_init = sel_registerName("init");
        const SEL sel_rel = sel_registerName("release");

        // Pass 1: reuse existing wrappers for persistent element_ids, create only newly seen IDs.
        for (uint32_t i = 1u; i < count; ++i) {
            const A11yNode& an = span[i];
            if (an.id == 0u || (an.role == A11yRole::Group && an.first_child_idx == 0xFFFFFFFFu &&
                an.label.length == 0u && an.value_text.length == 0u && an.actions_mask == 0u))
            {
                continue;
            }
            const uint32_t existing = macos_find_item_index(mac, an.id);
            if (existing < mac->item_count) {
                mac->items[existing].seen_gen = gen;
                continue;
            }
            if (mac->item_count == mac->item_cap) {
                uint32_t next_cap = mac->item_cap ? (mac->item_cap * 2u) : 64u;
                while (next_cap < mac->item_count + 1u) next_cap *= 2u;
                auto* grown = static_cast<MacOsA11yItem*>(std::realloc(mac->items, size_t(next_cap) * sizeof(MacOsA11yItem)));
                if (!grown) break;
                mac->items = grown;
                mac->item_cap = next_cap;
                for (uint32_t k = 0u; k < mac->item_count; ++k) {
                    if (mac->items[k].ns_elem) {
                        objc_setAssociatedObject(mac->items[k].ns_elem, &kMacOsA11yAssocKey,
                            reinterpret_cast<::id>(&mac->items[k]), OBJC_ASSOCIATION_ASSIGN);
                    }
                }
            }
            ::id obj = reinterpret_cast<AllocClsFn>(objc_msgSend)(g_macos_a11y.elem_cls, sel_alloc);
            if (!obj) continue;
            obj = reinterpret_cast<InitIdFn>(objc_msgSend)(obj, sel_init);
            if (!obj) continue;
            const uint32_t new_idx = mac->item_count++;
            MacOsA11yItem& it = mac->items[new_idx];
            it.slot = mac;
            it.ns_elem = obj;
            it.element_id = an.id;
            it.seen_gen = gen;
            it.last_value_hash = 0u;
            it.has_value_hash = false;
            objc_setAssociatedObject(obj, &kMacOsA11yAssocKey, reinterpret_cast<::id>(&it), OBJC_ASSOCIATION_ASSIGN);
            macos_insert_id_hash(mac, an.id, new_idx);
        }

        // Pass 2: release removed wrappers and compact surviving entries in-place.
        uint32_t write = 0u;
        bool any_removed = false;
        for (uint32_t i = 0u; i < mac->item_count; ++i) {
            if (mac->items[i].seen_gen != gen) {
                any_removed = true;
                if (mac->items[i].ns_elem) {
                    objc_setAssociatedObject(mac->items[i].ns_elem, &kMacOsA11yAssocKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
                    reinterpret_cast<ReleaseFn>(objc_msgSend)(mac->items[i].ns_elem, sel_rel);
                    mac->items[i].ns_elem = nullptr;
                }
                continue;
            }
            if (write != i) {
                mac->items[write] = mac->items[i];
                if (mac->items[write].ns_elem) {
                    objc_setAssociatedObject(mac->items[write].ns_elem, &kMacOsA11yAssocKey,
                        reinterpret_cast<::id>(&mac->items[write]), OBJC_ASSOCIATION_ASSIGN);
                }
            }
            ++write;
        }
        mac->item_count = write;
        if (any_removed || !mac->id_hash) {
            (void)macos_rebuild_id_hash(mac, mac->item_count + 16u);
        }

        Class ns_marr = objc_getClass("NSMutableArray");
        ::id arr = ns_marr ? reinterpret_cast<ArrCapFn>(objc_msgSend)(ns_marr, sel_registerName("arrayWithCapacity:"), mac->item_count) : nullptr;
        const uint32_t root_id = (count > 0u) ? span[0].id : 0u;
        if (arr) {
            for (uint32_t i = 1u; i < count; ++i) {
                const A11yNode& an = span[i];
                if (an.id == 0u) continue;
                ::id elem = macos_find_item_elem(mac, an.id);
                if (!elem) continue;
                if (an.parent_id == 0u || an.parent_id == root_id ||
                    macos_find_item_elem(mac, an.parent_id) == nullptr)
                {
                    reinterpret_cast<AddObjFn>(objc_msgSend)(arr, sel_registerName("addObject:"), elem);
                }
            }
        }
        if (mac->content_view && arr) {
            reinterpret_cast<SetIdFn>(objc_msgSend)(mac->content_view, sel_registerName("setAccessibilityChildren:"), arr);
        }
        if (mac->has_prev_snapshot && g_macos_a11y.post_notification && g_macos_a11y.notif_layout_changed) {
            g_macos_a11y.post_notification(mac->content_view, g_macos_a11y.notif_layout_changed);
        }
        mac->prev_struct_hash = sh;
        mac->has_prev_snapshot = true;
    }

    if (g_macos_a11y.post_notification && g_macos_a11y.notif_value_changed) {
        for (uint32_t i = 1u; i < count; ++i) {
            const A11yNode& an = span[i];
            if (an.id == 0u) continue;
            const uint32_t idx = macos_find_item_index(mac, an.id);
            if (idx >= mac->item_count) continue;
            MacOsA11yItem& it = mac->items[idx];
            const uint64_t vh = macos_a11y_value_hash(an);
            if (it.has_value_hash && it.last_value_hash != vh && it.ns_elem) {
                g_macos_a11y.post_notification(it.ns_elem, g_macos_a11y.notif_value_changed);
            }
            it.last_value_hash = vh;
            it.has_value_hash = true;
        }
    }

    const uint32_t focus_id = slot->ui.focus_id;
    if (focus_id != mac->prev_focus_id) {
        mac->prev_focus_id = focus_id;
        if (focus_id != 0u && g_macos_a11y.post_notification && g_macos_a11y.notif_focus_changed) {
            if (::id focus_elem = macos_find_item_elem(mac, focus_id)) {
                g_macos_a11y.post_notification(focus_elem, g_macos_a11y.notif_focus_changed);
            }
        }
    }
    if (slot->ui.a11y_announce_dirty) {
        if (slot->ui.a11y_announce_len > 0u) {
            ::id target_elem = mac->ns_window ? mac->ns_window : mac->content_view;
            if (target_elem && g_macos_a11y.post_notification_user_info &&
                g_macos_a11y.notif_announcement_requested &&
                g_macos_a11y.key_announcement && g_macos_a11y.key_priority)
            {
                ::id msg_str = macos_nsstring(slot->ui.a11y_announce_buf, slot->ui.a11y_announce_len);
                Class ns_num = objc_getClass("NSNumber");
                Class ns_dict = objc_getClass("NSDictionary");
                using NumLongFn = ::id (*)(Class, SEL, long);
                using DictFn = ::id (*)(Class, SEL, const ::id*, const ::id*, unsigned long);
                // NSAccessibilityPriorityHigh = 90 (Assertive), NSAccessibilityPriorityMedium = 50 (Polite).
                const long prio = (slot->ui.a11y_announce_priority == A11yLiveMode::Assertive) ? 90L : 50L;
                ::id prio_num = ns_num ? reinterpret_cast<NumLongFn>(objc_msgSend)(ns_num, sel_registerName("numberWithLong:"), prio) : nullptr;
                if (msg_str && prio_num && ns_dict) {
                    const ::id keys[2] = { g_macos_a11y.key_announcement, g_macos_a11y.key_priority };
                    const ::id vals[2] = { msg_str, prio_num };
                    ::id info = reinterpret_cast<DictFn>(objc_msgSend)(
                        ns_dict, sel_registerName("dictionaryWithObjects:forKeys:count:"), vals, keys, 2UL);
                    if (info) {
                        g_macos_a11y.post_notification_user_info(target_elem, g_macos_a11y.notif_announcement_requested, info);
                    }
                }
            } else if (mac->content_view && g_macos_a11y.post_notification && g_macos_a11y.notif_layout_changed) {
                g_macos_a11y.post_notification(mac->content_view, g_macos_a11y.notif_layout_changed);
            }
        }
        slot->ui.a11y_announce_dirty = false;
    }
}

uint64_t macos_a11y_value_hash(const A11yNode& an) noexcept {
    uint64_t h = 14695981039346656037ULL;
    auto mix_u32 = [&](uint32_t v) noexcept {
        h ^= v;
        h *= 1099511628211ULL;
    };
    uint32_t num_bits = 0u;
    std::memcpy(&num_bits, &an.value_num, sizeof(num_bits));
    mix_u32(num_bits);
    mix_u32(an.state_flags & A11yState_Checked);
    mix_u32(an.value_text.length);
    if (an.value_text.chars && an.value_text.length > 0u) {
        h ^= fnv1a_64(an.value_text.chars, an.value_text.length);
        h *= 1099511628211ULL;
    }
    return h;
}

} // namespace etch
#    endif
#endif
