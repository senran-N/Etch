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
    uint32_t scrolled_id;
    ::id text_view, seed, root_elements;
    uint32_t text_id, pending_id, pending_size, pending_anchor, pending_cursor;
    uint64_t pending_hash;
    bool inline_editor, syncing;
    const TextBuffer* last_document;
    uint64_t last_revision;
    uint32_t last_anchor, last_cursor, last_flags;
};

struct IosA11yElement {
    IosA11yWindow* window;
    uint32_t id, container_id, row, column, width, label_id, snapshot_index;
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
    if (!item.window) return nullptr;
    const auto nodes = frame_a11y_nodes(item.window->ctx, item.window->window);
    return item.snapshot_index < nodes.size() && nodes[item.snapshot_index].id == item.id ? &nodes[item.snapshot_index] : nullptr;
}

::id ios_a11y_string(Str text) noexcept {
    if (!text.length) return nullptr;
    auto str = ios_a11y_send<::id>(objc_getClass("NSString"), "alloc");
    str = ios_a11y_send<::id>(str, "initWithBytes:length:encoding:", text.chars,
        static_cast<uintptr_t>(text.length), uintptr_t{4}); // NSUTF8StringEncoding
    return ios_a11y_send<::id>(str, "autorelease");
}

::id ios_a11y_label(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = item.label_id && item.window ? find_a11y_node(item.label_id, item.window->ctx, item.window->window) :
                                                    ios_a11y_live_node(item);
    return node ? ios_a11y_string(node->label) : nullptr;
}

::id ios_a11y_value(::id self, SEL) noexcept {
    const IosA11yElement item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node) return nullptr;
    if (node->role == A11yRole::CodeEditor) {
        auto* ui = window_ui(item.window->ctx, item.window->window);
        PodBuf<char> scratch{};
        const auto text = native_a11y_text(*item.window->ctx, *ui, *node, A11yTextUnit::Utf16, scratch);
        const auto value = ios_a11y_string(text.value);
        scratch.destroy();
        return value;
    }
    if (node->value_text.length) return ios_a11y_string(node->value_text);
    if (node->state_flags & A11yState_Mixed) return ios_a11y_string(str_lit("Mixed"));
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

CGRect ios_root_frame(IosA11yElement item, const A11yNode& node) noexcept {
    const float density = SDL_GetWindowPixelDensity(item.window->window);
    const auto* ui = window_ui(item.window->ctx, item.window->window);
    const float scale = density > 0 ? ui->dpi_scale / density : 1.0f;
    const auto r = node.bounds;
    return CGRectMake(r.x * scale, r.y * scale, r.w * scale, r.h * scale);
}

CGRect ios_a11y_frame(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node) return {};
    auto frame = ios_root_frame(item, *node);
    if (item.container_id) {
        if (auto* parent = find_a11y_node(item.container_id, item.window->ctx, item.window->window)) {
            auto bounds = ios_root_frame(item, *parent);
            frame.origin.x -= bounds.origin.x; frame.origin.y -= bounds.origin.y;
        }
    }
    return frame;
}

BOOL ios_a11y_is_element(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    return node && node->bounds.w > 0.0f && node->bounds.h > 0.0f &&
        (item.column != UINT32_MAX || node->label.length || node->value_text.length || node->actions_mask);
}

bool ios_a11y_perform(IosA11yElement item, A11yAction action) noexcept {
    return item.window && perform_a11y_action(item.id, action, 0.0f, {}, item.window->ctx, item.window->window);
}

struct IosRange { uintptr_t location, length; }; // NSRange on 64-bit UIKit.
static char text_owner_key;


// The text view is a projection for UIKit's UITextInput and selection UI, not a
// second document. Even native edits go through Etch; the delegate rejects local mutation.
bool ios_read_text(IosA11yElement item, const A11yNode& node, PodBuf<char>& scratch, NativeA11yText& text) noexcept {
    auto& w = *item.window;
    auto* ui = window_ui(w.ctx, w.window);
    if (node.state_flags & A11yState_Disabled) return false;
    if (ui->modal_scope && node.id != ui->modal_scope) {
        const auto* state = state_map_find(&ui->states, node.id);
        if (!state || state->focus_scope != ui->modal_scope) return false;
    }
    text = native_a11y_text(*w.ctx, *ui, node, A11yTextUnit::Utf16, scratch);
    return text.edit != nullptr;
}

::id ios_text_value(const NativeA11yText& text) noexcept {
    // Password text.value is the semantic bullet string. Never copy text.backing to UIKit.
    return text.value.length ? ios_a11y_string(text.value) : ios_a11y_send<::id>(objc_getClass("NSString"), "string");
}

::id ios_current_object(IosA11yWindow& w, uint32_t id) noexcept {
    const auto count = ios_a11y_send<uintptr_t>(w.elements, "count");
    for (uintptr_t i = 0; i < count; ++i) {
        auto e = ios_a11y_send<::id>(w.elements, "objectAtIndex:", i);
        if (ios_a11y_element(e).id == id) return e;
    }
    return nullptr;
}

void ios_replace_accessible(::id owner, ::id before, ::id after) noexcept {
    auto elements = ios_a11y_send<::id>(owner, "accessibilityElements");
    if (!elements) return;
    const uintptr_t index = ios_a11y_send<uintptr_t>(elements, "indexOfObjectIdenticalTo:", before);
    if (index >= ios_a11y_send<uintptr_t>(elements, "count")) return;
    auto list = ios_a11y_send<::id>(elements, "mutableCopy");
    ios_a11y_send<void>(list, "replaceObjectAtIndex:withObject:", index, after);
    ios_a11y_send<void>(owner, "setAccessibilityElements:", list);
    ios_a11y_send<void>(list, "release");
}

void ios_unbind_text(IosA11yWindow& w) noexcept {
    auto view = w.text_view;
    if (!view) return;
    w.text_view = nullptr;
    auto owner = objc_getAssociatedObject(view, &text_owner_key);
    if (w.inline_editor && owner) ios_replace_accessible(ios_a11y_send<::id>(owner, "accessibilityContainer"), view, owner);
    w.inline_editor = false;
    ios_a11y_send<void>(view, "setDelegate:", static_cast<::id>(nullptr));
    objc_setAssociatedObject(view, &text_owner_key, nullptr, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    ios_a11y_send<BOOL>(view, "resignFirstResponder");
    ios_a11y_send<void>(view, "removeFromSuperview");
    ios_a11y_send<void>(view, "setText:", static_cast<::id>(nullptr));
    ios_a11y_send<void>(view, "release");
    w.text_id = 0; w.last_document = nullptr;
}

void ios_finish_editing(::id self, SEL, ::id) noexcept {
    const auto item = ios_a11y_element(self);
    if (item.window && item.window->text_id == item.id) {
        ios_unbind_text(*item.window);
        ios_a11y_post("UIAccessibilityLayoutChangedNotification", self);
    }
}
void ios_did_end_editing(::id self, SEL, ::id view) noexcept {
    const auto item = ios_a11y_element(self);
    if (item.window && item.window->inline_editor && item.window->text_view == view) ios_unbind_text(*item.window);
}

bool ios_valid_range(Str text, IosRange range) noexcept;
bool ios_queued_value(const PendingA11yAction*, uint32_t count, uint32_t id, Str& value) noexcept;

void ios_text_selection(::id self, SEL, ::id view) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node || item.window->syncing || item.window->text_view != view) return;
    if (item.window->pending_id == item.id) {
        const auto range = ios_a11y_send<IosRange>(view, "selectedRange");
        const auto* ui = window_ui(item.window->ctx, item.window->window);
        Str queued{};
        if (ios_queued_value(ui->a11y_actions, ui->a11y_action_count, item.id, queued) && ios_valid_range(queued, range)) {
            item.window->pending_anchor = static_cast<uint32_t>(range.location);
            item.window->pending_cursor = static_cast<uint32_t>(range.location + range.length);
        }
        return;
    }
    PodBuf<char> scratch{}; NativeA11yText text{};
    if (ios_read_text(item, *node, scratch, text) &&
        ios_a11y_send<BOOL>(ios_a11y_send<::id>(view, "text"), "isEqualToString:", ios_text_value(text))) {
        const auto range = ios_a11y_send<IosRange>(view, "selectedRange");
        if (range.location <= UINT32_MAX && range.length <= UINT32_MAX - range.location &&
            (range.location != std::min(text.cursor, text.anchor) || range.length != std::max(text.cursor, text.anchor) - std::min(text.cursor, text.anchor)))
            native_a11y_select(*item.window->ctx, item.window->window, *window_ui(item.window->ctx, item.window->window),
                *node, text, A11yTextUnit::Utf16, static_cast<uint32_t>(range.location), static_cast<uint32_t>(range.location + range.length));
    }
    scratch.destroy();
}

uint64_t ios_text_hash(Str value) noexcept {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (uint32_t i = 0; i < value.length; ++i) hash = (hash ^ static_cast<uint8_t>(value.chars[i])) * UINT64_C(1099511628211);
    return hash;
}

bool ios_valid_range(Str text, IosRange range) noexcept {
    if (range.location > UINT32_MAX || range.length > UINT32_MAX - range.location) return false;
    uint32_t byte;
    return a11y_text_byte(text, static_cast<uint32_t>(range.location), A11yTextUnit::Utf16, byte) &&
           a11y_text_byte(text, static_cast<uint32_t>(range.location + range.length), A11yTextUnit::Utf16, byte);
}

// Fast consecutive edits project the last value already accepted by the kernel queue.
// No editable document, speculative history, or selection queue lives in the adapter.
bool ios_queued_value(const PendingA11yAction* pending, uint32_t count, uint32_t id, Str& value) noexcept {
    while (count) {
        const auto& a = pending[--count];
        if (a.id == id && !a.consumed && a.action == A11yAction::SetValue) {
            value = {a.text_ptr(), a.length}; return true;
        }
    }
    return false;
}

BOOL ios_text_replace(::id self, SEL, ::id view, IosRange range, ::id replacement) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node || item.window->syncing || item.window->text_view != view || (item.window->pending_id && item.window->pending_id != item.id) ||
        (node->state_flags & (A11yState_ReadOnly | A11yState_Password)) ||
        !(node->actions_mask & a11y_action_bit(A11yAction::SetValue))) return false;
    PodBuf<char> scratch{}; NativeA11yText text{};
    if (ios_read_text(item, *node, scratch, text)) {
        auto& w = *item.window;
        auto* ui = window_ui(w.ctx, w.window);
        Str source = text.value;
        if (w.pending_id && !ios_queued_value(ui->a11y_actions, ui->a11y_action_count, item.id, source)) {
            scratch.destroy();
            return false;
        }
        auto value = source.length ? ios_a11y_string(source) : ios_a11y_send<::id>(objc_getClass("NSString"), "string");
        if (ios_valid_range(source, range) && ios_a11y_send<BOOL>(ios_a11y_send<::id>(view, "text"), "isEqualToString:", value)) {
            auto proposed = ios_a11y_send<::id>(value, "stringByReplacingCharactersInRange:withString:", range, replacement);
            const auto bytes = ios_a11y_send<uintptr_t>(proposed, "lengthOfBytesUsingEncoding:", uintptr_t{4});
            const auto length = ios_a11y_send<uintptr_t>(replacement, "length");
            if (bytes <= UINT32_MAX && length <= UINT32_MAX - range.location) {
                Str val{ios_a11y_send<const char*>(proposed, "UTF8String"), static_cast<uint32_t>(bytes)};
                if (perform_a11y_action(item.id, A11yAction::SetValue, 0, val, w.ctx, w.window)) {
                    w.pending_id = item.id; w.pending_size = val.length; w.pending_hash = ios_text_hash(val);
                    w.pending_anchor = w.pending_cursor = static_cast<uint32_t>(range.location + length);
                    w.syncing = true;
                    ios_a11y_send<void>(view, "setText:", proposed);
                    ios_a11y_send<void>(view, "setSelectedRange:", IosRange{w.pending_cursor, 0});
                    w.syncing = false;
                }
            }
        }
    }
    scratch.destroy();
    return false;
}

bool ios_sync_text(::id self) noexcept {
    const auto item = ios_a11y_element(self);
    auto& w = *item.window;
    const auto* node = ios_a11y_live_node(item);
    auto* ui = window_ui(w.ctx, w.window);
    auto state = node && node->role == A11yRole::CodeEditor ? state_map_find(&ui->states, item.id) : nullptr;
    auto cold = state ? state->cold : nullptr;
    auto doc = cold ? cold->edit_text_buffer : nullptr;
    if (doc && !w.pending_id && w.text_view && w.text_id == item.id && !ui->modal_scope &&
        w.last_document == doc && w.last_revision == text_buffer_revision(doc) && w.last_anchor == cold->edit_sel_anchor &&
        w.last_cursor == cold->edit_cursor && w.last_flags == node->state_flags) {
        ios_a11y_send<void>(w.text_view, "setAccessibilityLabel:", ios_a11y_string(node->label));
        return true;
    }
    PodBuf<char> scratch{}; NativeA11yText text{};
    bool ok = node && ios_read_text(item, *node, scratch, text);
    if (ok) {
        w.syncing = true;
        if (w.pending_id == item.id) {
            if (text.value.length == w.pending_size && ios_text_hash(text.value) == w.pending_hash &&
                native_a11y_select(*w.ctx, w.window, *window_ui(w.ctx, w.window), *node, text, A11yTextUnit::Utf16,
                                   w.pending_anchor, w.pending_cursor)) {
                text.anchor = w.pending_anchor; text.cursor = w.pending_cursor;
            }
            w.pending_id = 0;
        }
        auto v = w.text_id == item.id ? w.text_view : nullptr;
        if (v) {
            w.last_document = doc;
            if (doc) {
                w.last_revision = text_buffer_revision(doc); w.last_anchor = cold->edit_sel_anchor;
                w.last_cursor = cold->edit_cursor; w.last_flags = node->state_flags;
            }
            auto value = ios_text_value(text);
            if (!ios_a11y_send<BOOL>(ios_a11y_send<::id>(v, "text"), "isEqualToString:", value))
                ios_a11y_send<void>(v, "setText:", value);
            const auto r = ios_a11y_send<IosRange>(v, "selectedRange");
            const IosRange selection{std::min(text.anchor, text.cursor), std::max(text.anchor, text.cursor) - std::min(text.anchor, text.cursor)};
            if (r.location != selection.location || r.length != selection.length) ios_a11y_send<void>(v, "setSelectedRange:", selection);
            ios_a11y_send<void>(v, "setEditable:", static_cast<BOOL>(!text.masked && !(node->state_flags & A11yState_ReadOnly) && (node->actions_mask & a11y_action_bit(A11yAction::SetValue))));
            ios_a11y_send<void>(v, "setAccessibilityLabel:", ios_a11y_string(node->label));
        }
        w.syncing = false;
    }
    scratch.destroy();
    return ok;
}

BOOL ios_native_escape(::id view, SEL) noexcept {
    auto owner = objc_getAssociatedObject(view, &text_owner_key);
    if (!owner) return false;
    ios_finish_editing(owner, nullptr, nullptr);
    return true;
}

void ios_set_selected_text_range(::id view, SEL sel, ::id range) noexcept {
    struct objc_super parent{view, objc_getClass("UITextView")};
    using Super = void (*)(struct objc_super*, SEL, ::id);
    reinterpret_cast<Super>(objc_msgSendSuper)(&parent, sel, range);
    if (auto owner = objc_getAssociatedObject(view, &text_owner_key)) ios_text_selection(owner, nullptr, view);
}

void ios_replace_text_range(::id view, SEL, ::id range, ::id replacement) noexcept {
    auto owner = objc_getAssociatedObject(view, &text_owner_key);
    const auto it = owner ? ios_a11y_element(owner) : IosA11yElement{};
    if (!owner || (it.window && it.window->syncing)) {
        struct objc_super parent{view, objc_getClass("UITextView")};
        using Super = void (*)(struct objc_super*, SEL, ::id, ::id);
        reinterpret_cast<Super>(objc_msgSendSuper)(&parent, sel_registerName("replaceRange:withText:"), range, replacement);
        return;
    }
    if (!range || !replacement) return;
    auto begin = ios_a11y_send<::id>(view, "beginningOfDocument");
    const auto a = ios_a11y_send<intptr_t>(view, "offsetFromPosition:toPosition:", begin, ios_a11y_send<::id>(range, "start"));
    const auto b = ios_a11y_send<intptr_t>(view, "offsetFromPosition:toPosition:", begin, ios_a11y_send<::id>(range, "end"));
    if (a >= 0 && b >= a) ios_text_replace(owner, nullptr, view,
        {static_cast<uintptr_t>(a), static_cast<uintptr_t>(b - a)}, replacement);
}

Class ios_native_text_class() noexcept {
    Class cls = objc_getClass("EtchIosTextResponder");
    if (cls) return cls;
    cls = objc_allocateClassPair(objc_getClass("UITextView"), "EtchIosTextResponder", 0);
    if (!cls) return nullptr;
    if (!class_addMethod(cls, sel_registerName("setSelectedTextRange:"), reinterpret_cast<IMP>(ios_set_selected_text_range), "v@:@") ||
        !class_addMethod(cls, sel_registerName("replaceRange:withText:"), reinterpret_cast<IMP>(ios_replace_text_range), "v@:@@") ||
        !class_addMethod(cls, sel_registerName("accessibilityPerformEscape"), reinterpret_cast<IMP>(ios_native_escape),
                         std::is_same_v<BOOL, bool> ? "B@:" : "c@:")) { objc_disposeClassPair(cls); return nullptr; }
    objc_registerClassPair(cls);
    return cls;
}

::id ios_text_responder(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node || (node->role != A11yRole::TextInput && node->role != A11yRole::CodeEditor)) return nullptr;
    auto& w = *item.window;
    if (w.text_view && w.text_id != item.id) {
        if (w.inline_editor) return nullptr; // Querying a sibling must never close active typing.
        ios_unbind_text(w);
    }
    if (!w.text_view) {
        w.text_view = ios_a11y_send<::id>(ios_a11y_send<::id>(ios_native_text_class(), "alloc"), "init");
        if (!w.text_view) return nullptr;
        w.text_id = item.id;
        objc_setAssociatedObject(w.text_view, &text_owner_key, self, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        ios_a11y_send<void>(w.text_view, "setDelegate:", self);
        auto style = ios_a11y_constant<::id>("UIFontTextStyleBody");
        if (style) ios_a11y_send<void>(w.text_view, "setFont:", ios_a11y_send<::id>(objc_getClass("UIFont"), "preferredFontForTextStyle:", style));
        ios_a11y_send<void>(w.text_view, "setAdjustsFontForContentSizeCategory:", static_cast<BOOL>(true));
        ios_a11y_send<void>(w.text_view, "setSelectable:", static_cast<BOOL>(true));
        ios_a11y_send<void>(w.text_view, "setAutocorrectionType:", intptr_t{1}); // UITextAutocorrectionTypeNo
        ios_a11y_send<void>(w.text_view, "setSpellCheckingType:", intptr_t{1});
    }
    if (!w.pending_id && !ios_sync_text(self)) { ios_unbind_text(w); return nullptr; }
    return w.text_view;
}

bool ios_activate_text(::id self, const A11yNode& node) noexcept {
    const auto item = ios_a11y_element(self);
    if (node.state_flags & A11yState_Password) return ios_a11y_perform(item, A11yAction::Focus);
    auto view = ios_text_responder(self, nullptr);
    if (!view) return false;
    auto& w = *item.window;
    if (!w.inline_editor) {
        ios_a11y_send<void>(view, "setFrame:", ios_root_frame(item, node));
        auto bar = ios_a11y_send<::id>(ios_a11y_send<::id>(objc_getClass("UIToolbar"), "alloc"), "init");
        auto done = ios_a11y_send<::id>(ios_a11y_send<::id>(objc_getClass("UIBarButtonItem"), "alloc"),
                      "initWithBarButtonSystemItem:target:action:", intptr_t{0}, self, sel_registerName("etchEndEditing:"));
        ios_a11y_send<void>(bar, "setItems:", ios_a11y_send<::id>(objc_getClass("NSArray"), "arrayWithObject:", done));
        ios_a11y_send<void>(bar, "sizeToFit"); ios_a11y_send<void>(view, "setInputAccessoryView:", bar);
        ios_a11y_send<void>(done, "release"); ios_a11y_send<void>(bar, "release");
        ios_a11y_send<void>(w.view, "addSubview:", view);
        ios_replace_accessible(ios_a11y_send<::id>(self, "accessibilityContainer"), self, view);
        w.inline_editor = true;
    }
    if (!ios_a11y_send<BOOL>(view, "becomeFirstResponder")) { ios_unbind_text(w); return false; }
    ios_a11y_post("UIAccessibilityLayoutChangedNotification", view);
    return true;
}

BOOL ios_a11y_activate(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    const auto* node = ios_a11y_live_node(item);
    if (!node) return false;
    if (node->role == A11yRole::TextInput || node->role == A11yRole::CodeEditor) {
        return ios_activate_text(self, *node);
    }
    return ios_a11y_perform(item, A11yAction::Press);
}
void ios_a11y_increment(::id self, SEL) noexcept { ios_a11y_perform(ios_a11y_element(self), A11yAction::Increment); }
void ios_a11y_decrement(::id self, SEL) noexcept { ios_a11y_perform(ios_a11y_element(self), A11yAction::Decrement); }

BOOL ios_a11y_scroll(::id self, SEL, intptr_t direction) noexcept {
    // UIKit scroll directions up, down, next and previous.
    if (direction < 3 || direction > 6) return false;
    IosA11yElement item = ios_a11y_element(self);
    const auto action = direction == 3 || direction == 6 ? A11yAction::ScrollUp : A11yAction::ScrollDown;
    while (item.id) {
        if (ios_a11y_perform(item, action)) {
            item.window->scrolled_id = item.id;
            return true;
        }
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

Class ios_text_element_class(Class base, const char* name) noexcept {
    Class cls = objc_getClass(name);
    if (cls) return cls;
    cls = objc_allocateClassPair(base, name, 0);
    if (!cls) return nullptr;
    bool ok = class_addProtocol(cls, objc_getProtocol("UITextViewDelegate"));
    const auto add = [&](const char* name, IMP imp, const char* enc) {
        ok &= class_addMethod(cls, sel_registerName(name), imp, enc);
    };
    add("accessibilityTextInputResponder", reinterpret_cast<IMP>(ios_text_responder), "@@:");
    add("textViewDidChangeSelection:", reinterpret_cast<IMP>(ios_text_selection), "v@:@");
    add("textView:shouldChangeTextInRange:replacementText:", reinterpret_cast<IMP>(ios_text_replace),
        std::is_same_v<BOOL, bool> ? "B@:@{_NSRange=QQ}@" : "c@:@{_NSRange=QQ}@");
    add("textViewDidEndEditing:", reinterpret_cast<IMP>(ios_did_end_editing), "v@:@");
    add("etchEndEditing:", reinterpret_cast<IMP>(ios_finish_editing), "v@:@");
    if (!ok) { objc_disposeClassPair(cls); return nullptr; }
    objc_registerClassPair(cls);
    return cls;
}

struct IosGridPlace {
    uint32_t table = 0, row = UINT32_MAX, column = UINT32_MAX;
    bool is_row = false, folded_label = false;
};

// The semantic root is index 0; parents precede children. Non-row controls inside
// a grid remain navigable without inflating its row count.
void ios_project_grid(std::span<const A11yNode> nodes, IosGridPlace* places) noexcept {
    for (uint32_t i = 0; i < nodes.size(); ++i) places[i] = {};
    for (uint32_t i = 1; i < nodes.size(); ++i) {
        const auto p = places[i];
        uint32_t row = 0, col = 0;
        for (uint32_t j = nodes[i].first_child_idx; j < nodes.size(); j = nodes[j].next_sibling_idx) {
            auto& child = places[j];
            child.table = a11y_table_role(nodes[i].role) ? i : p.table;
            if (p.column != UINT32_MAX && !nodes[i].label.length && nodes[i].first_child_idx == j &&
                nodes[j].next_sibling_idx >= nodes.size() && nodes[j].role == A11yRole::StaticText && !nodes[j].actions_mask)
                child.folded_label = true;
            if (a11y_table_role(nodes[i].role) && nodes[j].first_child_idx < nodes.size() &&
                (nodes[j].role == A11yRole::Group || nodes[j].role == A11yRole::ListItem)) {
                child.is_row = true; child.row = row++;
            } else if (p.is_row) {
                child.row = p.row; child.column = col++;
            }
        }
    }
}

static char grid_rows_key, grid_children_key;
IosRange ios_cell_row(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    return item.window ? IosRange{item.row, 1} : IosRange{static_cast<uintptr_t>(INTPTR_MAX), 0};
}
IosRange ios_cell_column(::id self, SEL) noexcept {
    const auto item = ios_a11y_element(self);
    return item.window ? IosRange{item.column, 1} : IosRange{static_cast<uintptr_t>(INTPTR_MAX), 0};
}
uintptr_t ios_table_rows(::id self, SEL) noexcept {
    return ios_a11y_send<uintptr_t>(objc_getAssociatedObject(self, &grid_rows_key), "count");
}
uintptr_t ios_table_columns(::id self, SEL) noexcept {
    return ios_a11y_element(self).width;
}
::id ios_table_cell(::id self, SEL, uintptr_t r, uintptr_t c) noexcept {
    auto rows = objc_getAssociatedObject(self, &grid_rows_key);
    if (r >= ios_a11y_send<uintptr_t>(rows, "count")) return nullptr;
    auto row = ios_a11y_send<::id>(rows, "objectAtIndex:", r);
    return c < ios_a11y_send<uintptr_t>(row, "count") ? ios_a11y_send<::id>(row, "objectAtIndex:", c) : nullptr;
}
intptr_t ios_table_type(::id, SEL) noexcept { return 1; } // UIAccessibilityContainerTypeDataTable
BOOL ios_table_is_element(::id, SEL) noexcept { return false; }

Class ios_table_class(Class base, bool cell) noexcept {
    const char* name = cell ? "EtchIosA11yCell" : "EtchIosA11yTable";
    if (auto cls = objc_getClass(name)) return cls;
    auto protocol = objc_getProtocol(cell ? "UIAccessibilityContainerDataTableCell" : "UIAccessibilityContainerDataTable");
    if (!protocol) return nullptr;
    Class cls = objc_allocateClassPair(base, name, 0);
    if (!cls) return nullptr;
    bool ok = class_addProtocol(cls, protocol);
    const auto add = [&](const char* sel, IMP imp, const char* enc) { ok &= class_addMethod(cls, sel_registerName(sel), imp, enc); };
    if (cell) {
        add("accessibilityRowRange", reinterpret_cast<IMP>(ios_cell_row), "{_NSRange=QQ}@:");
        add("accessibilityColumnRange", reinterpret_cast<IMP>(ios_cell_column), "{_NSRange=QQ}@:");
    } else {
        add("accessibilityRowCount", reinterpret_cast<IMP>(ios_table_rows), "Q@:");
        add("accessibilityColumnCount", reinterpret_cast<IMP>(ios_table_columns), "Q@:");
        add("accessibilityDataTableCellElementForRow:column:", reinterpret_cast<IMP>(ios_table_cell), "@@:QQ");
        add("accessibilityContainerType", reinterpret_cast<IMP>(ios_table_type), "q@:");
        add("isAccessibilityElement", reinterpret_cast<IMP>(ios_table_is_element), sizeof(BOOL) == 1 && std::is_same_v<BOOL, bool> ? "B@:" : "c@:");
    }
    if (!ok) { objc_disposeClassPair(cls); return nullptr; }
    objc_registerClassPair(cls);
    return cls;
}

::id ios_array() noexcept { return ios_a11y_send<::id>(objc_getClass("NSMutableArray"), "array"); }
::id ios_elt(const IosA11yWindow& w, uintptr_t i) noexcept {
    return ios_a11y_send<::id>(w.elements, "objectAtIndex:", i - 1);
}

void ios_retire(::id element) noexcept {
    const IosA11yElement retired{};
    if (objc_getAssociatedObject(element, &grid_rows_key)) {
        ios_a11y_send<void>(element, "setAccessibilityElements:", static_cast<::id>(nullptr));
        objc_setAssociatedObject(element, &grid_rows_key, nullptr, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    std::memcpy(ios_a11y_element_storage(element), &retired, sizeof(retired));
}

bool ios_publish(IosA11yWindow& w, std::span<const A11yNode> nodes) noexcept {
    const Class base = ios_a11y_element_class();
    const Class table = ios_table_class(base, false), cell = ios_table_class(base, true);
    if (!base || !table || !cell) return false;
    const Class text_class = ios_text_element_class(base, "EtchIosA11yText");
    const Class text_cell = ios_text_element_class(cell, "EtchIosA11yTextCell");
    if (!text_class || !text_cell) return false;
    PodBuf<IosGridPlace> places{};
    if (nodes.size() && !places.reserve(static_cast<uint32_t>(nodes.size()))) return false;
    ios_project_grid(nodes, places.data);
    auto previous = w.elements;
    auto old = ios_a11y_send<::id>(objc_getClass("NSMutableDictionary"), "dictionary");
    const auto key = [](uint32_t id) { return ios_a11y_send<::id>(objc_getClass("NSNumber"), "numberWithUnsignedInt:", id); };
    for (uintptr_t i = 0, n = ios_a11y_send<uintptr_t>(previous, "count"); i < n; ++i) {
        auto e = ios_a11y_send<::id>(previous, "objectAtIndex:", i);
        ios_a11y_send<void>(old, "setObject:forKey:", e, key(ios_a11y_element(e).id));
    }
    auto root = ios_array();
    w.elements = ios_a11y_send<::id>(ios_array(), "retain");
    bool ok = root && w.elements;
    for (uint32_t i = 1; ok && i < nodes.size(); ++i) {
        const auto& n = nodes[i]; const auto p = places.data[i];
        const bool is_table = a11y_table_role(n.role), is_cell = p.column != UINT32_MAX;
        auto parent = p.table ? ios_elt(w, p.table) : w.view;
        const bool is_text = n.role == A11yRole::CodeEditor || n.role == A11yRole::TextInput;
        auto cls = is_table ? table : is_text ? (is_cell ? text_cell : text_class) : is_cell ? cell : base;
        auto k = key(n.id);
        auto obj = ios_a11y_send<::id>(old, "objectForKey:", k);
        if (obj && ios_a11y_send<Class>(obj, "class") == cls) {
            ios_a11y_send<::id>(obj, "retain");
            ios_a11y_send<void>(old, "removeObjectForKey:", k);
            ios_a11y_send<void>(obj, "setAccessibilityContainer:", parent);
        } else {
            obj = ios_a11y_send<::id>(ios_a11y_send<::id>(cls, "alloc"), "initWithAccessibilityContainer:", parent);
        }
        if (!obj) { ok = false; break; }
        IosA11yElement item{&w, n.id, p.table ? nodes[p.table].id : 0u, p.row, p.column, 0u,
                            n.first_child_idx < nodes.size() && places.data[n.first_child_idx].folded_label ?
                                nodes[n.first_child_idx].id : 0u, i};
        std::memcpy(ios_a11y_element_storage(obj), &item, sizeof(item));
        ios_a11y_send<void>(w.elements, "addObject:", obj);
        if (is_table) {
            objc_setAssociatedObject(obj, &grid_rows_key, ios_array(), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            // UIKit copies accessibilityElements; build its list separately until complete.
            objc_setAssociatedObject(obj, &grid_children_key, ios_array(), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        if (p.is_row) {
            ios_a11y_send<void>(objc_getAssociatedObject(parent, &grid_rows_key), "addObject:", ios_array());
        } else if (!p.folded_label) {
            auto list = p.table ? objc_getAssociatedObject(parent, &grid_children_key) : root;
            ios_a11y_send<void>(list, "addObject:", obj);
        }
        if (is_cell) {
            auto rows = objc_getAssociatedObject(parent, &grid_rows_key);
            auto row = ios_a11y_send<::id>(rows, "objectAtIndex:", static_cast<uintptr_t>(p.row));
            ios_a11y_send<void>(row, "addObject:", obj);
            auto t = ios_a11y_element(parent); t.width = std::max(t.width, p.column + 1);
            std::memcpy(ios_a11y_element_storage(parent), &t, sizeof(t));
        }
        ios_a11y_send<void>(obj, "release");
    }
    for (uint32_t i = 1; ok && i < nodes.size(); ++i) if (a11y_table_role(nodes[i].role)) {
        auto obj = ios_elt(w, i);
        ios_a11y_send<void>(obj, "setAccessibilityElements:", objc_getAssociatedObject(obj, &grid_children_key));
        objc_setAssociatedObject(obj, &grid_children_key, nullptr, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (ok) {
        ios_a11y_send<void>(w.root_elements, "release");
        w.root_elements = ios_a11y_send<::id>(root, "retain");
        ios_a11y_send<void>(w.view, "setAccessibilityElements:", root);
    }
    auto removed = ios_a11y_send<::id>(old, "allValues");
    for (uintptr_t i = 0, count = ios_a11y_send<uintptr_t>(removed, "count"); i < count; ++i)
        ios_retire(ios_a11y_send<::id>(removed, "objectAtIndex:", i));
    ios_a11y_send<void>(previous, "release");
    places.destroy();
    return ok;
}

void ios_a11y_clear(IosA11yWindow& window) noexcept {
    const auto count = ios_a11y_send<uintptr_t>(window.elements, "count");
    for (uintptr_t i = 0; i < count; ++i) ios_retire(ios_a11y_send<::id>(window.elements, "objectAtIndex:", i));
    ios_a11y_send<void>(window.root_elements, "release");
    window.root_elements = nullptr;
    ios_a11y_send<void>(window.view, "setAccessibilityElements:", static_cast<::id>(nullptr));
    ios_a11y_send<void>(window.elements, "release");
    window.elements = nullptr;
}

static char seed_key;
::id ios_seed_children(::id self, SEL) noexcept {
    auto ref = objc_getAssociatedObject(self, &seed_key);
    auto* w = static_cast<IosA11yWindow*>(ios_a11y_send<void*>(ref, "pointerValue"));
    if (!w) return nullptr;
    auto* ui = window_ui(w->ctx, w->window);
    if (!ui) return nullptr;
    if (!ui->a11y_ever_queried) {
        ui->a11y_ever_queried = true;
        request_window_redraw(w->ctx, w->window);
        wake_up(w->ctx);
    }
    return w->root_elements;
}

intptr_t ios_seed_count(::id self, SEL) noexcept {
    return ios_a11y_send<intptr_t>(ios_seed_children(self, nullptr), "count");
}
::id ios_seed_at(::id self, SEL, intptr_t i) noexcept {
    auto children = ios_seed_children(self, nullptr);
    return i >= 0 && i < ios_a11y_send<intptr_t>(children, "count") ? ios_a11y_send<::id>(children, "objectAtIndex:", i) : nullptr;
}
intptr_t ios_seed_index(::id self, SEL, ::id item) noexcept {
    auto children = ios_seed_children(self, nullptr);
    return children ? ios_a11y_send<intptr_t>(children, "indexOfObjectIdenticalTo:", item) : INTPTR_MAX;
}

::id ios_seed(IosA11yWindow& w) noexcept {
    Class cls = objc_getClass("EtchIosA11yRoot");
    if (!cls) {
        cls = objc_allocateClassPair(objc_getClass("UIAccessibilityElement"), "EtchIosA11yRoot", 0);
        if (!cls) return nullptr;
        if (!class_addMethod(cls, sel_registerName("accessibilityElementCount"), reinterpret_cast<IMP>(ios_seed_count), "q@:") ||
            !class_addMethod(cls, sel_registerName("accessibilityElementAtIndex:"), reinterpret_cast<IMP>(ios_seed_at), "@@:q") ||
            !class_addMethod(cls, sel_registerName("indexOfAccessibilityElement:"), reinterpret_cast<IMP>(ios_seed_index), "q@:@") ||
            !class_addMethod(cls, sel_registerName("accessibilityElements"), reinterpret_cast<IMP>(ios_seed_children), "@@:")) {
            objc_disposeClassPair(cls); return nullptr;
        }
        objc_registerClassPair(cls);
    }
    auto seed = ios_a11y_send<::id>(ios_a11y_send<::id>(cls, "alloc"), "initWithAccessibilityContainer:", w.view);
    if (seed) {
        objc_setAssociatedObject(seed, &seed_key, ios_a11y_send<::id>(objc_getClass("NSValue"), "valueWithPointer:", static_cast<void*>(&w)),
                                 OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        ios_a11y_send<void>(seed, "setIsAccessibilityElement:", static_cast<BOOL>(false));
        ios_a11y_send<void>(w.view, "setAccessibilityElements:", ios_a11y_send<::id>(objc_getClass("NSArray"), "arrayWithObject:", seed));
    }
    return seed;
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
    *a11y = {};
    a11y->ctx = ctx; a11y->window = slot->window; a11y->view = ios_a11y_send<::id>(view, "retain");
    a11y->seed = ios_seed(*a11y);
    if (!a11y->seed) { ios_a11y_send<void>(a11y->view, "release"); std::free(a11y); return; }
    slot->os_a11y = a11y;
}

void ios_a11y_detach_window(ClaimedWindowSlot* slot) noexcept {
    auto* window = static_cast<IosA11yWindow*>(slot->os_a11y);
    if (!window) return;
    objc_setAssociatedObject(window->seed, &seed_key, nullptr, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    ios_unbind_text(*window);
    ios_a11y_clear(*window);
    ios_a11y_send<void>(window->seed, "release");
    ios_a11y_send<void>(window->view, "release");
    slot->os_a11y = nullptr;
    std::free(window);
}

void ios_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept {
    auto& window = *static_cast<IosA11yWindow*>(slot->os_a11y);
    (void)ctx;
    const std::span<const A11yNode> all(slot->ui.a11y_nodes, slot->ui.a11y_node_count);
    const auto nodes = all.empty() ? all : all.subspan(1);
    uint64_t signature = 14695981039346656037ULL;
    uint32_t focused_id = 0u;
    for (const A11yNode& node : nodes) {
        signature = (signature ^ node.id) * 1099511628211ULL;
        signature = (signature ^ node.parent_id) * 1099511628211ULL;
        signature = (signature ^ static_cast<uint8_t>(node.role)) * 1099511628211ULL;
        signature = (signature ^ static_cast<uint32_t>(node.label.length != 0)) * 1099511628211ULL;
        signature = (signature ^ static_cast<uint32_t>(node.actions_mask != 0)) * 1099511628211ULL;
        if (node.state_flags & A11yState_Focused) focused_id = node.id;
    }
    const bool rebuild = !window.elements || signature != window.structure;
    if (rebuild) {
        window.last_document = nullptr;
        if (!ios_publish(window, all)) {
            ios_unbind_text(window); ios_a11y_clear(window); window.structure = 0; return;
        }
        window.structure = signature;
    }
    if (window.pending_id && window.pending_id != window.text_id) {
        if (auto e = ios_current_object(window, window.pending_id)) ios_sync_text(e);
        window.pending_id = 0;
    }
    if (window.text_view) {
        auto e = rebuild ? ios_current_object(window, window.text_id) : objc_getAssociatedObject(window.text_view, &text_owner_key);
        if (!e || !ios_sync_text(e)) {
            ios_unbind_text(window);
        } else if (window.inline_editor || rebuild) {
            if (rebuild) {
                ios_a11y_send<void>(window.text_view, "setDelegate:", e);
                objc_setAssociatedObject(window.text_view, &text_owner_key, e, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
                if (window.inline_editor) {
                    auto bar = ios_a11y_send<::id>(window.text_view, "inputAccessoryView");
                    auto done = ios_a11y_send<::id>(ios_a11y_send<::id>(bar, "items"), "firstObject");
                    ios_a11y_send<void>(done, "setTarget:", e);
                    ios_replace_accessible(ios_a11y_send<::id>(e, "accessibilityContainer"), e, window.text_view);
                }
            }
            if (window.inline_editor) {
                auto it = ios_a11y_element(e);
                if (auto* n = ios_a11y_live_node(it)) ios_a11y_send<void>(window.text_view, "setFrame:", ios_root_frame(it, *n));
            }
        }
    }
    if (!window.inline_editor && (rebuild || focused_id != window.focused_id)) {
        ::id focused = nullptr;
        const auto count = ios_a11y_send<uintptr_t>(window.elements, "count");
        for (uintptr_t i = 0; focused_id && i < count; ++i) {
            const auto element = ios_a11y_send<::id>(window.elements, "objectAtIndex:", i);
            if (ios_a11y_element(element).id == focused_id) { focused = element; break; }
        }
        ios_a11y_post("UIAccessibilityLayoutChangedNotification", focused);
        window.focused_id = focused_id;
    }
    if (window.scrolled_id) {
        const auto* state = state_map_find(&slot->ui.states, window.scrolled_id);
        window.scrolled_id = 0;
        if (state) {
            double offset = state->scroll_pos.y, limit = state->scroll_max.y;
            if (state->cold && state->cold->vscroll_max_y > 0) {
                offset = state->cold->vscroll_pos_y;
                limit = state->cold->vscroll_max_y;
            }
            char position[16];
            const int length = std::snprintf(position, sizeof(position), "%.0f%%", limit > 0 ? 100 * offset / limit : 0);
            ios_a11y_post("UIAccessibilityPageScrolledNotification", ios_a11y_string({position, static_cast<uint32_t>(length)}));
        }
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
