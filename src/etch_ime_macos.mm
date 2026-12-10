#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include "etch_internal.h"

// SDL sends marked text to its field editor and then queues the plain UTF-8 SDL event.
// A subclass on that one responder preserves attributes before SDL strips them.
@interface EtchImeSession : NSObject {
@public
    etch::WindowUiState* ui;
    NSString* marked;
    NSRange selection;
}
@end
@implementation EtchImeSession
@end

namespace {
char session_key;
Class responder_base;
Class responder_bridge;
EtchImeSession* session_for(id self) { return objc_getAssociatedObject(self, &session_key); }

NSRange committed_selection(const etch::ImeSurroundingText& doc) {
    const NSUInteger start = etch::ime_utf16_from_byte(doc.text, doc.selection_start);
    const NSUInteger end = etch::ime_utf16_from_byte(doc.text, doc.selection_end);
    return NSMakeRange(start, end - start);
}
NSString* utf8_string(etch::Str s) {
    return [[NSString alloc] initWithBytes:s.chars length:s.length encoding:NSUTF8StringEncoding];
}
void apply_replacement(EtchImeSession* state, NSRange range) {
    if (range.location == NSNotFound || range.length > NSUIntegerMax - range.location) return;
    const auto doc = etch::ime_document_view(*state->ui);
    if (!doc.text.chars) return;
    const NSRange selection = committed_selection(doc);
    auto offset = [&](NSUInteger p, bool end) -> NSUInteger {
        if (!state->marked || p <= selection.location) return p;
        const NSUInteger marked_end = selection.location + state->marked.length;
        if (p >= marked_end) return p - marked_end + NSMaxRange(selection);
        return end ? NSMaxRange(selection) : selection.location;
    };
    const NSUInteger first = offset(range.location, false), last = offset(NSMaxRange(range), true);
    if (last > etch::ime_utf16_from_byte(doc.text, doc.text.length)) return;
    const uint32_t lo = etch::ime_byte_from_utf16(doc.text, uint32_t(first));
    const uint32_t hi = etch::ime_byte_from_utf16(doc.text, uint32_t(last));
    etch::ime_reselect(*state->ui, lo, hi);
}
void store_marked(id self, SEL cmd, id value, NSRange selection, NSRange replacement) {
    EtchImeSession* state = session_for(self);
    if (state) {
        apply_replacement(state, replacement);
        NSAttributedString* styled = [value isKindOfClass:[NSAttributedString class]] ? value : nil;
        NSString* plain = styled ? styled.string : value;
        state->marked = [plain copy];
        state->selection = selection;
        auto& n = state->ui->ime_native;
        etch::begin_ime_native_capture(*state->ui);
        const NSUInteger byte_count = [plain lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
        const char* utf8 = plain.UTF8String;
        if (utf8 && byte_count && byte_count <= UINT32_MAX && n.utf8.reserve(uint32_t(byte_count))) {
            std::memcpy(n.utf8.data, utf8, byte_count);
            n.utf8.count = uint32_t(byte_count);
            const NSUInteger units = plain.length;
            const NSUInteger sel_start = MIN(selection.location, units);
            const NSUInteger sel_end = sel_start + MIN(selection.length, units - sel_start);
            NSUInteger pos = 0;
            uint32_t byte = 0;
            while (pos < units) {
                NSRange run = NSMakeRange(pos, units - pos);
                NSDictionary* attrs = styled ? [styled attributesAtIndex:pos effectiveRange:&run] : nil;
                NSUInteger end = NSMaxRange(run);
                if (pos < sel_start) end = MIN(end, sel_start);
                if (pos < sel_end) end = MIN(end, sel_end);
                const NSInteger underline = [attrs[NSUnderlineStyleAttributeName] integerValue] & 0xff;
                const bool selected = (pos >= sel_start && pos < sel_end) ||
                    underline == NSUnderlineStyleThick || underline == NSUnderlineStyleDouble;
                auto style = selected ? etch::ImeClauseStyle::Target :
                    attrs[NSMarkedClauseSegmentAttributeName] ? etch::ImeClauseStyle::Converted : etch::ImeClauseStyle::Input;
                const etch::Str rest{n.utf8.data + byte, n.utf8.count - byte};
                uint32_t used = etch::ime_byte_from_utf16(rest, uint32_t(end - pos));
                if (etch::ime_utf16_from_byte(rest, used) < end - pos) {
                    used = etch::utf8_next_boundary(rest.chars, rest.length, used);
                    ++end;
                }
                if (!n.clauses.push({byte, byte + used, style})) break;
                pos = end; byte += used;
            }
            if (byte == n.utf8.count) n.owner = state->ui->focus_id;
        }
        n.begin_ns = SDL_GetTicksNS(); n.end_ns = UINT64_MAX;
    }
    auto original = reinterpret_cast<void (*)(id, SEL, id, NSRange, NSRange)>(
        class_getMethodImplementation(responder_base, cmd));
    original(self, cmd, value, selection, replacement);
    if (state) state->ui->ime_native.end_ns = SDL_GetTicksNS();
}
void unmark(id self, SEL cmd) {
    if (auto* state = session_for(self)) state->marked = nil;
    reinterpret_cast<void (*)(id, SEL)>(class_getMethodImplementation(responder_base, cmd))(self, cmd);
}
void insert(id self, SEL cmd, id text, NSRange replacement) {
    if (auto* state = session_for(self)) {
        apply_replacement(state, replacement);
        state->marked = nil;
    }
    reinterpret_cast<void (*)(id, SEL, id, NSRange)>(class_getMethodImplementation(responder_base, cmd))(self, cmd, text, replacement);
}
NSRange selected_range(id self, SEL cmd) {
    if (auto* state = session_for(self)) {
        const auto doc = etch::ime_document_view(*state->ui);
        if (!doc.text.chars) return NSMakeRange(NSNotFound, 0);
        NSRange selection = committed_selection(doc);
        if (state->marked) {
            const NSUInteger offset = MIN(state->selection.location, state->marked.length);
            selection.location += offset;
            selection.length = MIN(state->selection.length, state->marked.length - offset);
        }
        return selection;
    }
    return reinterpret_cast<NSRange (*)(id, SEL)>(class_getMethodImplementation(responder_base, cmd))(self, cmd);
}
NSRange marked_range(id self, SEL cmd) {
    if (auto* state = session_for(self)) {
        const auto doc = etch::ime_document_view(*state->ui);
        return state->marked && doc.text.chars ? NSMakeRange(committed_selection(doc).location, state->marked.length)
                                              : NSMakeRange(NSNotFound, 0);
    }
    return reinterpret_cast<NSRange (*)(id, SEL)>(class_getMethodImplementation(responder_base, cmd))(self, cmd);
}
NSAttributedString* substring(id self, SEL cmd, NSRange requested, NSRangePointer actual) {
    auto* state = session_for(self);
    if (!state) return reinterpret_cast<NSAttributedString* (*)(id, SEL, NSRange, NSRangePointer)>(
        class_getMethodImplementation(responder_base, cmd))(self, cmd, requested, actual);
    if (actual) *actual = NSMakeRange(NSNotFound, 0);
    const auto doc = etch::ime_document_view(*state->ui);
    if (!doc.text.chars) return nil;
    NSString* text = utf8_string(doc.text);
    if (state->marked) text = [text stringByReplacingCharactersInRange:committed_selection(doc) withString:state->marked];
    if (requested.location > text.length) return nil;
    requested.length = MIN(requested.length, text.length - requested.location);
    if (requested.length) requested = [text rangeOfComposedCharacterSequencesForRange:requested];
    if (actual) *actual = requested;
    return [[NSAttributedString alloc] initWithString:[text substringWithRange:requested]];
}
NSArray* valid_attrs(id self, SEL cmd) {
    if (!session_for(self)) return reinterpret_cast<NSArray* (*)(id, SEL)>(
        class_getMethodImplementation(responder_base, cmd))(self, cmd);
    return @[NSMarkedClauseSegmentAttributeName, NSUnderlineStyleAttributeName];
}
}

namespace etch {
void attach_ime_client(SDL_Window* window, WindowUiState& ui) noexcept {
    NSWindow* native = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window),
        SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    NSResponder* client = native.firstResponder;
    Class base = NSClassFromString(@"SDL3TranslatorResponder");
    if (!base || object_getClass(client) != base) return;
    if (!responder_bridge) {
        Class bridge = objc_allocateClassPair(base, "EtchSDLMarkedTextResponder", 0);
        if (!bridge) return;
        struct Override { SEL sel; IMP imp; };
        const Override methods[] = {
            {@selector(setMarkedText:selectedRange:replacementRange:), reinterpret_cast<IMP>(store_marked)},
            {@selector(unmarkText), reinterpret_cast<IMP>(unmark)},
            {@selector(insertText:replacementRange:), reinterpret_cast<IMP>(insert)},
            {@selector(selectedRange), reinterpret_cast<IMP>(selected_range)},
            {@selector(markedRange), reinterpret_cast<IMP>(marked_range)},
            {@selector(attributedSubstringForProposedRange:actualRange:), reinterpret_cast<IMP>(substring)},
            {@selector(validAttributesForMarkedText), reinterpret_cast<IMP>(valid_attrs)}
        };
        for (auto m : methods) {
            Method old = class_getInstanceMethod(base, m.sel);
            if (!old || !class_addMethod(bridge, m.sel, m.imp, method_getTypeEncoding(old))) {
                objc_disposeClassPair(bridge);
                return;
            }
        }
        objc_registerClassPair(bridge);
        responder_base = base;
        responder_bridge = bridge;
    }
    EtchImeSession* state = [[EtchImeSession alloc] init];
    state->ui = &ui;
    objc_setAssociatedObject(client, &session_key, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    object_setClass(client, responder_bridge);
    ui.ime_platform_client = (__bridge_retained void*)client;
}
void detach_ime_client(WindowUiState& ui) noexcept {
    NSResponder* client = (__bridge_transfer NSResponder*)ui.ime_platform_client;
    if (client) {
        if (object_getClass(client) == responder_bridge) object_setClass(client, responder_base);
        objc_setAssociatedObject(client, &session_key, nil, OBJC_ASSOCIATION_ASSIGN);
    }
    ui.ime_platform_client = nullptr;
    ui.ime_native.owner = 0;
    ui.ime_history.clear();
}
}
