#import <AppKit/AppKit.h>
#include "etch_internal.h"

@interface EtchNativeDragSource : NSObject <NSDraggingSource>
@end
@implementation EtchNativeDragSource
- (NSDragOperation)draggingSession:(NSDraggingSession*)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    (void)session;
    (void)context;
    return NSDragOperationCopy;
}
@end

namespace etch {
OsDragResult start_cocoa_drag(Context* ctx, const OsDragOffer& offer) noexcept {
    @autoreleasepool {
        NSWindow* window = (__bridge NSWindow*)SDL_GetPointerProperty(
            SDL_GetWindowProperties(ctx->active_window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
        NSEvent* event = NSApp.currentEvent;
        if (!window || !(NSEvent.pressedMouseButtons & 1) || event.window != window ||
            (event.type != NSEventTypeLeftMouseDown && event.type != NSEventTypeLeftMouseDragged))
            return OsDragResult::Unavailable;
        NSView* view = window.contentView;
        NSPoint point = [view convertPoint:event.locationInWindow fromView:nil];
        NSMutableArray<NSDraggingItem*>* items = [NSMutableArray array];
        const size_t count = offer.format == OsDragFormat::Files ? offer.paths.size() : 1;
        for (size_t i = 0; i < count; ++i) {
            NSObject<NSPasteboardWriting>* writer;
            NSImage* preview;
            if (offer.format == OsDragFormat::Files) {
                NSString* path = [NSString stringWithUTF8String:offer.paths[i]];
                if (![path hasPrefix:@"/"]) return OsDragResult::Failed;
                writer = [NSURL fileURLWithPath:path];
                preview = [NSWorkspace.sharedWorkspace iconForFile:path];
            } else if (offer.format == OsDragFormat::Text) {
                NSString* text = [[NSString alloc] initWithBytes:offer.text.chars length:offer.text.length
                                                       encoding:NSUTF8StringEncoding];
                if (!text) return OsDragResult::Failed;
                writer = text;
                preview = [NSImage imageNamed:NSImageNameMultipleDocuments];
            } else {
                NSData* data = [NSData dataWithBytes:offer.png.data() length:offer.png.size()];
                preview = [[NSImage alloc] initWithData:data];
                if (!preview) return OsDragResult::Failed;
                NSPasteboardItem* item = [[NSPasteboardItem alloc] init];
                [item setData:data forType:NSPasteboardTypePNG];
                writer = item;
            }
            NSDraggingItem* item = [[NSDraggingItem alloc] initWithPasteboardWriter:writer];
            NSSize size = preview.size;
            CGFloat scale = 64.0 / MAX(MAX(size.width, size.height), 1.0);
            NSRect frame = NSMakeRect(point.x, point.y, size.width * scale, size.height * scale);
            [item setDraggingFrame:frame contents:preview];
            [items addObject:item];
        }
        static EtchNativeDragSource* source = [[EtchNativeDragSource alloc] init];
        NSDraggingSession* session = [view beginDraggingSessionWithItems:items event:event source:source];
        if (!session) return OsDragResult::Failed;
        release_os_drag_pointer(ctx);
        return OsDragResult::Started;
    }
}
}
