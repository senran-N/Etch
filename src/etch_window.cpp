// Desktop logical-size windows. SDL properties follow the window lifetime.
#include "etch_internal.h"

#if defined(_WIN32)
#include <commctrl.h>
#include <imm.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <cerrno>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#elif defined(__APPLE__) && defined(__MACH__)
#include <TargetConditionals.h>
#if !TARGET_OS_IPHONE
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#endif

namespace etch {
namespace {
constexpr const char* kDesktopScale = "etch.desktop.coordinate_scale";
constexpr const char* kDesktopMinW = "etch.desktop.minimum_width";
constexpr const char* kDesktopMinH = "etch.desktop.minimum_height";
float desktop_coordinate_scale(SDL_Window* window) noexcept {
    if (!window) return 1.0f;
    const float display_scale = SDL_GetWindowDisplayScale(window);
    const float safe_display = (std::isfinite(display_scale) && display_scale > 0.05f) ? display_scale : 1.0f;
    if ((SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0u) {
        return safe_display;
    }
    const float density = SDL_GetWindowPixelDensity(window);
    if (!std::isfinite(density) || density <= 0.25f) {
        return safe_display;
    }
    const float ratio = safe_display / density;
    return (std::isfinite(ratio) && ratio >= 0.25f && ratio <= 8.0f) ? ratio : safe_display;
}
} // namespace

void sync_desktop_window(SDL_Window* window, Context* ctx) noexcept {
    if (!window) return;
    const SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    // Never recompute coordinate scale or minimum size while minimized:
    // Win32 iconic windows report tiny/zero client rects that corrupt pixel density.
    if ((flags & SDL_WINDOW_MINIMIZED) != 0u) return;
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    const float old_scale = SDL_GetFloatProperty(props, kDesktopScale, 0);
    if (old_scale == 0) return;
    const float scale = desktop_coordinate_scale(window);
    if (std::fabs(scale - old_scale) < 0.0001f) return;
    SDL_SetFloatProperty(props, kDesktopScale, scale);
    if (Context* target = ctx ? ctx : current_context()) {
        target->atlas.hinted_gc_pending = true;
    }
    int w = 0, h = 0, min_w = 0, min_h = 0;
    SDL_GetWindowSize(window, &w, &h);
    SDL_GetWindowMinimumSize(window, &min_w, &min_h);
    const float logical_min_w=SDL_GetFloatProperty(props,kDesktopMinW,-1);
    const float logical_min_h=SDL_GetFloatProperty(props,kDesktopMinH,-1);
    SDL_SetWindowMinimumSize(window,static_cast<int>(logical_min_w>=0 ? std::ceil(logical_min_w*scale) : std::round(min_w*scale/old_scale)),
        static_cast<int>(logical_min_h>=0 ? std::ceil(logical_min_h*scale) : std::round(min_h*scale/old_scale)));
    if ((flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)) != 0) return;
#if defined(SDL_PLATFORM_WINDOWS)
    // SDL 3.4+ accepts the OS-suggested DPI-scaled rectangle for resizable windows.
    // Applying our ratio again would double-scale the client area.
    if ((flags & SDL_WINDOW_RESIZABLE) != 0 && SDL_GetVersion() >= SDL_VERSIONNUM(3, 4, 0)) return;
#endif
    SDL_SetWindowSize(window, static_cast<int>(std::round(w * scale / old_scale)),
        static_cast<int>(std::round(h * scale / old_scale)));
}

SDL_Window* create_desktop_window_on_display(const char* title, float logical_w, float logical_h, uint32_t display_id, uint64_t flags) noexcept {
    if (!title || !std::isfinite(logical_w) || !std::isfinite(logical_h) || logical_w < 1 || logical_h < 1 || logical_w > 32768 || logical_h > 32768) return nullptr;
    const SDL_DisplayID display = display_id ? display_id : SDL_GetPrimaryDisplay();
    if (!display) return nullptr;
    SDL_Rect usable = {};
    if (!SDL_GetDisplayUsableBounds(display, &usable)) return nullptr;
    // Probe window-coordinate density before applying logical dimensions (Retina uses points).
    const int init_w = static_cast<int>(std::fmax(1.0f, std::round(usable.w > 0 ? std::fmin(logical_w, static_cast<float>(usable.w)) : logical_w)));
    const int init_h = static_cast<int>(std::fmax(1.0f, std::round(usable.h > 0 ? std::fmin(logical_h, static_cast<float>(usable.h)) : logical_h)));
    SDL_Window* window = SDL_CreateWindow(title, init_w, init_h, flags | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (!window) return nullptr;
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    const float scale = desktop_coordinate_scale(window);
    if ((flags & SDL_WINDOW_BORDERLESS) == 0) {
        int top=0, left=0, bottom=0, right=0;
        SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
        usable.w -= left + right; usable.h -= top + bottom;
    }
    const float ratio = std::fmin(1.0f, std::fmin(usable.w / (logical_w * scale), usable.h / (logical_h * scale)));
    const int w = static_cast<int>(std::fmax(1.0f, std::round(logical_w * scale * ratio)));
    const int h = static_cast<int>(std::fmax(1.0f, std::round(logical_h * scale * ratio)));
    if (!SDL_SetWindowSize(window, w, h) || !SDL_SetFloatProperty(SDL_GetWindowProperties(window), kDesktopScale, scale)) {
        SDL_DestroyWindow(window); return nullptr;
    }
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(display), SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    SDL_SyncWindow(window);
    if ((flags & SDL_WINDOW_HIDDEN) == 0) SDL_ShowWindow(window);
    return window;
}
SDL_Window* create_desktop_window(const char* title, float w, float h, uint64_t flags) noexcept {
    return create_desktop_window_on_display(title,w,h,0,flags);
}
bool is_mobile_platform() noexcept {
    return ETCH_MOBILE_PLATFORM != 0;
}

SDL_Window* create_mobile_window(const char* title, uint64_t flags) noexcept {
    if (!SDL_GetHint(SDL_HINT_TOUCH_MOUSE_EVENTS)) SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    if (!title || !SDL_WasInit(SDL_INIT_VIDEO)) return nullptr;
    flags |= SDL_WINDOW_RESIZABLE;
#if ETCH_MOBILE_PLATFORM
    SDL_Rect bounds = {};
    if (!SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &bounds)) return nullptr;
    return SDL_CreateWindow(title, bounds.w, bounds.h, flags | SDL_WINDOW_HIGH_PIXEL_DENSITY);
#else
    return create_desktop_window(title, 430.0f, 860.0f, flags);
#endif
}

SDL_Window* create_desktop_window_at_pointer(const char* title, float w, float h, uint64_t flags) noexcept {
    float x=0,y=0; SDL_GetGlobalMouseState(&x,&y);
    const SDL_Point point={static_cast<int>(std::floor(x)),static_cast<int>(std::floor(y))};
    return create_desktop_window_on_display(title,w,h,SDL_GetDisplayForPoint(&point),flags);
}
bool set_desktop_window_min_size(SDL_Window* window, float w, float h) noexcept {
    if(!window || !std::isfinite(w) || !std::isfinite(h) || w<0 || h<0 || w>32768 || h>32768) return false;
    const float scale=desktop_coordinate_scale(window);
    const SDL_PropertiesID props=SDL_GetWindowProperties(window);
    return SDL_SetFloatProperty(props,kDesktopScale,scale) && SDL_SetFloatProperty(props,kDesktopMinW,w) && SDL_SetFloatProperty(props,kDesktopMinH,h) &&
        SDL_SetWindowMinimumSize(window,static_cast<int>(std::ceil(w*scale)),static_cast<int>(std::ceil(h*scale)));
}

// ============================================================================
// Asynchronous Cross-Platform OS Folder & File Dialogs (Refcounted Thread-Safe Queue)
// ============================================================================

struct PendingDialogEvent {
    PendingDialogEvent* next = nullptr;
    uint32_t request_tag = 0;
    int32_t selected_filter = -1;
    bool cancelled = false;
    bool error = false;
    char** utf8_paths = nullptr;
    uint32_t path_count = 0;
};

struct FileDialogInbox {
    FileDialogInbox* next = nullptr; // context thread only
    SDL_AtomicInt refs = {};
    SDL_Mutex* mutex = nullptr;
    Context* live_ctx = nullptr;
    uint32_t wake_event_type = 0;
    PendingDialogEvent* head = nullptr;
    PendingDialogEvent* tail = nullptr;
};

namespace {

void free_pending_dialog_event(PendingDialogEvent* ev) noexcept {
    if (!ev) return;
    if (ev->utf8_paths) {
        for (uint32_t i = 0; i < ev->path_count; ++i) {
            SDL_free(ev->utf8_paths[i]);
        }
        SDL_free(ev->utf8_paths);
    }
    SDL_free(ev);
}

void retain_dialog_queue(FileDialogInbox* q) noexcept {
    if (q) SDL_AtomicIncRef(&q->refs);
}

void release_dialog_queue(FileDialogInbox* q) noexcept {
    if (!q) return;
    if (SDL_AtomicDecRef(&q->refs)) {
        if (q->mutex) SDL_DestroyMutex(q->mutex);
        SDL_free(q);
    }
}

} // namespace

FileDialogInbox* create_file_dialog_inbox(Context* ctx) noexcept {
    if (!ctx) return nullptr;
    auto* q = static_cast<FileDialogInbox*>(SDL_calloc(1u, sizeof(FileDialogInbox)));
    if (!q) return nullptr;
    q->mutex = SDL_CreateMutex();
    if (!q->mutex) {
        SDL_free(q);
        return nullptr;
    }
    SDL_SetAtomicInt(&q->refs, 1);
    q->live_ctx = ctx;
    q->wake_event_type = ctx->wake_event_type;
    q->next = ctx->dialog_inboxes;
    ctx->dialog_inboxes = q;
    return q;
}

namespace {

FileDialogInbox* default_dialog_inbox(Context* ctx) noexcept {
    if (ctx && !ctx->default_dialog_inbox) ctx->default_dialog_inbox = create_file_dialog_inbox(ctx);
    return ctx ? ctx->default_dialog_inbox : nullptr;
}

// Only the context thread manipulates the inbox list. A native callback holds a
// reference to its exact destination; it can never be retargeted to a new owner.
void disconnect_inbox(FileDialogInbox* q) noexcept {
    if (!q || !q->live_ctx) return;
    auto** link = &q->live_ctx->dialog_inboxes;
    while (*link != q) link = &(*link)->next;
    *link = q->next;
    q->next = nullptr;
    SDL_LockMutex(q->mutex);
    q->live_ctx = nullptr;
    auto* cur = q->head;
    q->head = q->tail = nullptr;
    SDL_UnlockMutex(q->mutex);
    while (cur) {
        auto* next = cur->next;
        free_pending_dialog_event(cur);
        cur = next;
    }
}

struct DialogRequestCookie {
    FileDialogInbox* queue = nullptr;
    uint32_t request_tag = 0;
    SDL_DialogFileFilter* filters = nullptr;
    uint32_t filter_count = 0;
};

char* dup_cstr_sdl(const char* s) noexcept {
    if (!s) s = "";
    const size_t n = std::strlen(s);
    char* copy = static_cast<char*>(SDL_malloc(n + 1u));
    if (copy) std::memcpy(copy, s, n + 1u);
    return copy;
}

void free_dialog_cookie(DialogRequestCookie* c) noexcept {
    if (!c) return;
    if (c->filters) {
        for (uint32_t i = 0; i < c->filter_count; ++i) {
            SDL_free(const_cast<char*>(c->filters[i].name));
            SDL_free(const_cast<char*>(c->filters[i].pattern));
        }
        SDL_free(c->filters);
    }
    release_dialog_queue(c->queue);
    SDL_free(c);
}

DialogRequestCookie* make_dialog_cookie(FileDialogInbox* q, uint32_t request_tag, std::span<const FileDialogFilter> filters) noexcept {
    if (!q) return nullptr;
    auto* c = static_cast<DialogRequestCookie*>(SDL_calloc(1u, sizeof(DialogRequestCookie)));
    if (!c) return nullptr;
    c->queue = q;
    retain_dialog_queue(q);
    c->request_tag = request_tag;
    if (!filters.empty()) {
        const uint32_t n = static_cast<uint32_t>(filters.size());
        c->filters = static_cast<SDL_DialogFileFilter*>(SDL_calloc(n, sizeof(SDL_DialogFileFilter)));
        if (!c->filters) {
            free_dialog_cookie(c);
            return nullptr;
        }
        c->filter_count = n;
        for (uint32_t i = 0; i < n; ++i) {
            char* nm = dup_cstr_sdl(filters[i].name ? filters[i].name : "Files");
            char* pt = dup_cstr_sdl(filters[i].pattern ? filters[i].pattern : "*");
            c->filters[i].name = nm;
            c->filters[i].pattern = pt;
            if (!nm || !pt) {
                free_dialog_cookie(c);
                return nullptr;
            }
        }
    }
    return c;
}

void enqueue_dialog_event(FileDialogInbox* q, PendingDialogEvent* ev) noexcept {
    if (!q || !ev) return;
    SDL_LockMutex(q->mutex);
    if (!q->live_ctx) {
        SDL_UnlockMutex(q->mutex);
        free_pending_dialog_event(ev);
        return;
    }
    const uint32_t wake_ev = q->wake_event_type;
    if (q->tail) q->tail->next = ev;
    else q->head = ev;
    q->tail = ev;
    SDL_UnlockMutex(q->mutex);
    if (wake_ev != 0u) {
        SDL_Event push_ev = {};
        push_ev.type = wake_ev;
        SDL_PushEvent(&push_ev);
    }
}

void SDLCALL sdl_dialog_callback(void* userdata, const char* const* filelist, int filter) {
    auto* cookie = static_cast<DialogRequestCookie*>(userdata);
    if (!cookie) return;
    auto* ev = static_cast<PendingDialogEvent*>(SDL_calloc(1u, sizeof(PendingDialogEvent)));
    if (ev) {
        ev->request_tag = cookie->request_tag;
        ev->selected_filter = static_cast<int32_t>(filter);
        if (filelist == nullptr) {
            ev->error = true;
        } else if (filelist[0] == nullptr) {
            ev->cancelled = true;
        } else {
            uint32_t count = 0;
            while (filelist[count] != nullptr && count < 4096u) ++count;
            ev->utf8_paths = static_cast<char**>(SDL_calloc(count, sizeof(char*)));
            if (ev->utf8_paths) {
                for (uint32_t i = 0; i < count; ++i) {
                    char* copy = dup_cstr_sdl(filelist[i]);
                    if (copy) ev->utf8_paths[ev->path_count++] = copy;
                }
            } else {
                ev->error = true;
            }
        }
        enqueue_dialog_event(cookie->queue, ev);
    }
    free_dialog_cookie(cookie);
}

} // namespace

void destroy_file_dialog_inbox(FileDialogInbox* inbox) noexcept {
    disconnect_inbox(inbox);
    release_dialog_queue(inbox);
}

void shutdown_dialog_queue(Context* ctx) noexcept {
    if (!ctx) return;
    while (ctx->dialog_inboxes) disconnect_inbox(ctx->dialog_inboxes);
    release_dialog_queue(ctx->default_dialog_inbox);
    ctx->default_dialog_inbox = nullptr;
}

bool start_file_dialog(FileDialogInbox* inbox, FileDialogKind kind, SDL_Window* parent_window,
                       std::span<const FileDialogFilter> filters, const char* default_location,
                       uint32_t request_tag, bool allow_many) noexcept {
    Context* c = inbox ? inbox->live_ctx : nullptr;
    if (!c || c->headless || kind > FileDialogKind::SaveFile) return false;
    SDL_Window* win = parent_window ? parent_window : (c->active_window ? c->active_window : c->window);
    DialogRequestCookie* cookie = make_dialog_cookie(inbox, request_tag, filters);
    if (!cookie) return false;
    switch (kind) {
    case FileDialogKind::OpenFolder:
        SDL_ShowOpenFolderDialog(sdl_dialog_callback, cookie, win, default_location, allow_many);
        break;
    case FileDialogKind::OpenFile:
        SDL_ShowOpenFileDialog(sdl_dialog_callback, cookie, win, cookie->filters, static_cast<int>(cookie->filter_count), default_location, allow_many);
        break;
    case FileDialogKind::SaveFile:
        SDL_ShowSaveFileDialog(sdl_dialog_callback, cookie, win, cookie->filters, static_cast<int>(cookie->filter_count), default_location);
        break;
    }
    return true;
}

bool open_folder_dialog(Context* ctx, SDL_Window* win, const char* location, uint32_t tag, bool many) noexcept {
    return start_file_dialog(default_dialog_inbox(ctx ? ctx : current_context()), FileDialogKind::OpenFolder, win, {}, location, tag, many);
}

bool open_file_dialog(Context* ctx, SDL_Window* win, std::span<const FileDialogFilter> filters, const char* location, uint32_t tag, bool many) noexcept {
    return start_file_dialog(default_dialog_inbox(ctx ? ctx : current_context()), FileDialogKind::OpenFile, win, filters, location, tag, many);
}

bool open_save_file_dialog(Context* ctx, SDL_Window* win, std::span<const FileDialogFilter> filters, const char* location, uint32_t tag) noexcept {
    return start_file_dialog(default_dialog_inbox(ctx ? ctx : current_context()), FileDialogKind::SaveFile, win, filters, location, tag, false);
}

FileDialogResult poll_file_dialog(Context* ctx, Arena* arena) noexcept {
    Context* c = ctx ? ctx : current_context();
    return poll_file_dialog_inbox(c ? c->default_dialog_inbox : nullptr, arena);
}

FileDialogResult poll_file_dialog_inbox(FileDialogInbox* q, Arena* arena) noexcept {
    if (!q || !q->live_ctx) return {};
    Arena* dst_arena = arena ? arena : &q->live_ctx->frame_arena;
    SDL_LockMutex(q->mutex);
    auto* ev = q->head;
    if (ev) {
        q->head = ev->next;
        if (!q->head) q->tail = nullptr;
    }
    SDL_UnlockMutex(q->mutex);
    if (!ev) return {};

    FileDialogResult out{};
    out.ready = true;
    out.cancelled = ev->cancelled;
    out.error = ev->error;
    out.request_tag = ev->request_tag;
    out.selected_filter = ev->selected_filter;
    if (ev->path_count > 0 && dst_arena) {
        Str* slice = dst_arena->alloc<Str>(ev->path_count);
        if (slice) {
            uint32_t copied = 0;
            for (uint32_t i = 0; i < ev->path_count; ++i) {
                const uint32_t len = static_cast<uint32_t>(std::strlen(ev->utf8_paths[i]));
                Str s = dst_arena->push_str(ev->utf8_paths[i], len);
                if (s.chars || len == 0u) slice[copied++] = s;
            }
            out.paths = std::span<const Str>(slice, copied);
        } else {
            out.error = true;
        }
    }
    free_pending_dialog_event(ev);
    return out;
}

void inject_file_dialog_result(Context* ctx, uint32_t request_tag, std::span<const Str> paths, bool cancelled, int32_t selected_filter) noexcept {
    inject_file_dialog_result(default_dialog_inbox(ctx), request_tag, paths, cancelled, selected_filter);
}

TestDialogCancellation prepare_dialog_cancellation(FileDialogInbox* inbox, uint32_t tag) noexcept {
    return {make_dialog_cookie(inbox, tag, {}), [](void* token) noexcept {
        const char* const no_selection[] = {nullptr};
        sdl_dialog_callback(token, no_selection, -1);
    }};
}

void inject_file_dialog_result(FileDialogInbox* q, uint32_t request_tag, std::span<const Str> paths,
                               bool cancelled, int32_t selected_filter) noexcept {
    if (!q) return;
    auto* ev = static_cast<PendingDialogEvent*>(SDL_calloc(1u, sizeof(PendingDialogEvent)));
    if (!ev) return;
    ev->request_tag = request_tag;
    ev->selected_filter = selected_filter;
    ev->cancelled = cancelled;
    if (!cancelled && !paths.empty()) {
        const uint32_t n = static_cast<uint32_t>(paths.size());
        ev->utf8_paths = static_cast<char**>(SDL_calloc(n, sizeof(char*)));
        if (ev->utf8_paths) {
            for (uint32_t i = 0; i < n; ++i) {
                char* copy = static_cast<char*>(SDL_malloc(paths[i].length + 1u));
                if (copy) {
                    if (paths[i].chars && paths[i].length > 0u) std::memcpy(copy, paths[i].chars, paths[i].length);
                    copy[paths[i].length] = '\0';
                    ev->utf8_paths[ev->path_count++] = copy;
                }
            }
        }
    }
    enqueue_dialog_event(q, ev);
}

// ============================================================================
// Multi-MIME Clipboard (Deterministic Local Store + Live SDL3 OS Clipboard)
// ============================================================================

namespace {

struct OwnedMimeEntry {
    char* mime = nullptr;
    uint32_t mime_len = 0u;
    uint8_t* bytes = nullptr;
    uint32_t size = 0u;
};

struct OwnedMimeBundle {
    OwnedMimeEntry* entries = nullptr;
    const char** mime_ptrs = nullptr;
    uint32_t count = 0u;
    bool* sync_cleaned = nullptr;
};

SDL_SpinLock g_clipboard_mime_lock = 0;
OwnedMimeBundle g_clipboard_mime_store = {};
bool g_clipboard_mime_atexit_registered = false;

void free_mime_bundle_contents(OwnedMimeBundle* b) noexcept {
    if (b->entries) {
        for (uint32_t i = 0u; i < b->count; ++i) {
            SDL_free(b->entries[i].mime);
            SDL_free(b->entries[i].bytes);
        }
        SDL_free(b->entries);
        b->entries = nullptr;
    }
    if (b->mime_ptrs) {
        SDL_free(b->mime_ptrs);
        b->mime_ptrs = nullptr;
    }
    b->count = 0u;
}

void cleanup_global_clipboard_mime_store() noexcept {
    OwnedMimeBundle old = {};
    SDL_LockSpinlock(&g_clipboard_mime_lock);
    old = g_clipboard_mime_store;
    g_clipboard_mime_store = {};
    SDL_UnlockSpinlock(&g_clipboard_mime_lock);
    free_mime_bundle_contents(&old);
}

bool clone_mime_bundle(std::span<const MimeDragEntry> src, OwnedMimeBundle* dst) noexcept {
    if (src.empty() || src.size() > 65536u) {
        return false;
    }
    const uint32_t n = static_cast<uint32_t>(src.size());
    dst->entries = static_cast<OwnedMimeEntry*>(SDL_calloc(n, sizeof(OwnedMimeEntry)));
    dst->mime_ptrs = static_cast<const char**>(SDL_calloc(n, sizeof(const char*)));
    if (!dst->entries || !dst->mime_ptrs) {
        free_mime_bundle_contents(dst);
        return false;
    }
    for (uint32_t i = 0u; i < n; ++i) {
        const MimeDragEntry& e = src[i];
        if (!e.mime_type.chars || e.mime_type.length == 0u || (e.size > 0u && !e.bytes)) {
            free_mime_bundle_contents(dst);
            return false;
        }
        char* mime_copy = static_cast<char*>(SDL_malloc(static_cast<size_t>(e.mime_type.length) + 1u));
        if (!mime_copy) {
            free_mime_bundle_contents(dst);
            return false;
        }
        std::memcpy(mime_copy, e.mime_type.chars, e.mime_type.length);
        mime_copy[e.mime_type.length] = '\0';

        uint8_t* bytes_copy = nullptr;
        if (e.size > 0u) {
            bytes_copy = static_cast<uint8_t*>(SDL_malloc(e.size));
            if (!bytes_copy) {
                SDL_free(mime_copy);
                free_mime_bundle_contents(dst);
                return false;
            }
            std::memcpy(bytes_copy, e.bytes, e.size);
        }
        dst->entries[dst->count] = OwnedMimeEntry{
            .mime = mime_copy,
            .mime_len = e.mime_type.length,
            .bytes = bytes_copy,
            .size = e.size,
        };
        dst->mime_ptrs[dst->count] = mime_copy;
        ++dst->count;
    }
    return true;
}

const OwnedMimeEntry* find_local_mime_entry(Str mime_type) noexcept {
    for (uint32_t i = 0u; i < g_clipboard_mime_store.count; ++i) {
        const OwnedMimeEntry& e = g_clipboard_mime_store.entries[i];
        if (e.mime_len == mime_type.length &&
            std::memcmp(e.mime, mime_type.chars, mime_type.length) == 0)
        {
            return &e;
        }
    }
    return nullptr;
}

const void* SDLCALL sdl_clipboard_mime_data_cb(void* userdata, const char* mime_type, size_t* size) {
    if (size) *size = 0u;
    const auto* bundle = static_cast<const OwnedMimeBundle*>(userdata);
    if (!bundle || !mime_type) return nullptr;
    static const uint8_t kEmptyMimePayload = 0u;
    for (uint32_t i = 0u; i < bundle->count; ++i) {
        if (bundle->entries[i].mime && std::strcmp(bundle->entries[i].mime, mime_type) == 0) {
            if (size) *size = static_cast<size_t>(bundle->entries[i].size);
            return bundle->entries[i].bytes ? static_cast<const void*>(bundle->entries[i].bytes)
                                            : static_cast<const void*>(&kEmptyMimePayload);
        }
    }
    return nullptr;
}

void SDLCALL sdl_clipboard_mime_cleanup_cb(void* userdata) {
    auto* bundle = static_cast<OwnedMimeBundle*>(userdata);
    if (!bundle) return;
    if (bundle->sync_cleaned) {
        *bundle->sync_cleaned = true;
    }
    free_mime_bundle_contents(bundle);
    SDL_free(bundle);
}

bool copy_mime_to_cstr(Str mime_type, char* out_buf, size_t out_cap) noexcept {
    if (!mime_type.chars || mime_type.length == 0u || static_cast<size_t>(mime_type.length) >= out_cap) {
        return false;
    }
    std::memcpy(out_buf, mime_type.chars, mime_type.length);
    out_buf[mime_type.length] = '\0';
    return true;
}

ClipboardMimeData copy_bytes_to_arena(const void* raw, size_t sz, Arena* dst_arena) noexcept {
    if (sz == 0u) {
        return ClipboardMimeData{};
    }
    if (!raw || !dst_arena || sz > static_cast<size_t>(UINT32_MAX) || !reserve_arena_space(*dst_arena, sz)) {
        return ClipboardMimeData{};
    }
    uint8_t* copy = dst_arena->alloc_uninit<uint8_t>(sz);
    if (!copy) {
        return ClipboardMimeData{};
    }
    std::memcpy(copy, raw, sz);
    return ClipboardMimeData{ .bytes = copy, .size_bytes = static_cast<uint32_t>(sz) };
}

} // namespace

#if defined(_WIN32)
// SDL's WIN_SetClipboardData publishes only the first text/* entry as
// CF_UNICODETEXT. Publish the HTML fragment as CF_HTML alongside it. Offsets
// are UTF-8 bytes from the start of the header, excluding the final NUL.
static bool is_html_mime(Str s) noexcept {
    return s.length==9 && s.chars && !std::memcmp(s.chars,"text/html",9);
}
static bool publish_clipboard_html(const MimeDragEntry& html) noexcept {
    constexpr char prefix[]="<html><body><!--StartFragment-->";
    constexpr char suffix[]="<!--EndFragment--></body></html>";
    constexpr char fmt[]="Version:1.0\r\nStartHTML:%010u\r\nEndHTML:%010u\r\nStartFragment:%010u\r\nEndFragment:%010u\r\n";
    if (html.size>UINT32_MAX-256u || !html.bytes) return false;
    char header[160];
    const auto start=uint32_t(std::snprintf(header,sizeof(header),fmt,0u,0u,0u,0u));
    const uint32_t frag=start+uint32_t(sizeof(prefix)-1u), end=frag+html.size;
    const uint32_t full=end+uint32_t(sizeof(suffix)-1u);
    std::snprintf(header,sizeof(header),fmt,start,full,frag,end);
    const UINT format=RegisterClipboardFormatW(L"HTML Format");
    HGLOBAL handle=GlobalAlloc(GMEM_MOVEABLE,size_t(full)+1u);
    if (!handle) return false;
    auto* dst=static_cast<char*>(GlobalLock(handle));
    if(!dst){GlobalFree(handle);return false;}
    std::memcpy(dst,header,start);
    std::memcpy(dst+start,prefix,sizeof(prefix)-1u);
    std::memcpy(dst+frag,html.bytes,html.size);
    std::memcpy(dst+end,suffix,sizeof(suffix));
    GlobalUnlock(handle);
    bool ok=false;
    if (format && OpenClipboard(nullptr)) {
        DWORD pid=0;
        const HWND owner=GetClipboardOwner();
        if (owner && GetWindowThreadProcessId(owner,&pid) && pid==GetCurrentProcessId())
            ok=SetClipboardData(format,handle)!=nullptr;
        CloseClipboard();
    }
    if(!ok)GlobalFree(handle);
    return ok;
}
static ClipboardMimeData read_clipboard_html(Arena* arena) noexcept {
    const UINT format=RegisterClipboardFormatW(L"HTML Format");
    if (!format || !IsClipboardFormatAvailable(format) || !OpenClipboard(nullptr)) return {};
    ClipboardMimeData result{};
    const auto handle=GetClipboardData(format);
    const size_t size=handle?GlobalSize(handle):0;
    const auto* p=size?static_cast<const char*>(GlobalLock(handle)):nullptr;
    if(p){
        const auto offset=[&](const char* label) noexcept {
            const auto n=std::strlen(label);
            for(size_t i=0;i+n<size && p[i] && p[i]!='<';++i) {
                if(std::memcmp(p+i,label,n))continue;
                size_t k=i+n, value=0;
                while(k<size && p[k]==' ')++k;
                const size_t first=k;
                while(k<size && p[k]>='0' && p[k]<='9') {
                    if(value>(SIZE_MAX-9u)/10u)return SIZE_MAX;
                    value=value*10u+size_t(p[k++]-'0');
                }
                return k==first?SIZE_MAX:value;
            }
            return SIZE_MAX;
        };
        const auto start=offset("StartFragment:"), end=offset("EndFragment:");
        if(start<end && end<=size)result=copy_bytes_to_arena(p+start,end-start,arena);
        GlobalUnlock(handle);
    }
    CloseClipboard();
    return result;
}
#endif
void clear_local_clipboard_mime_store() noexcept {
    cleanup_global_clipboard_mime_store();
}

bool set_clipboard_mime(std::span<const MimeDragEntry> entries) noexcept {
    Context* ctx = current_context();
    if (entries.empty()) {
        cleanup_global_clipboard_mime_store();
        if (ctx && ctx->clipboard_fallback && ctx->clipboard_fallback_cap > 0u) {
            ctx->clipboard_fallback[0] = '\0';
        }
        if ((!ctx || !ctx->headless) && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
            return SDL_ClearClipboardData();
        }
        return true;
    }

    OwnedMimeBundle next_local = {};
    if (!clone_mime_bundle(entries, &next_local)) {
        return false;
    }
    OwnedMimeBundle old = {};
    bool register_atexit = false;
    SDL_LockSpinlock(&g_clipboard_mime_lock);
    if (!g_clipboard_mime_atexit_registered) {
        g_clipboard_mime_atexit_registered = true;
        register_atexit = true;
    }
    old = g_clipboard_mime_store;
    g_clipboard_mime_store = next_local;
    SDL_UnlockSpinlock(&g_clipboard_mime_lock);
    if (register_atexit) {
        std::atexit(cleanup_global_clipboard_mime_store);
    }
    free_mime_bundle_contents(&old);
    const MimeDragEntry* plain_entry = nullptr;
    for (const auto& entry : entries) {
        const Str mime = entry.mime_type;
        if (mime.length == 24u && std::memcmp(mime.chars, "text/plain;charset=utf-8", 24u) == 0) {
            plain_entry = &entry;
            break;
        }
        if (!plain_entry && mime.length == 10u && std::memcmp(mime.chars, "text/plain", 10u) == 0)
            plain_entry = &entry;
    }
    if (ctx) {
        if (plain_entry && plain_entry->bytes && plain_entry->size > 0u) {
            const void* nul = std::memchr(plain_entry->bytes, '\0', plain_entry->size);
            const size_t text_len = nul ? static_cast<size_t>(static_cast<const uint8_t*>(nul) - plain_entry->bytes) : size_t(plain_entry->size);
            if (text_len < static_cast<size_t>(UINT32_MAX)) {
                const uint32_t need = static_cast<uint32_t>(text_len) + 1u;
                if (need > ctx->clipboard_fallback_cap) {
                    uint32_t new_cap = (ctx->clipboard_fallback_cap > 0u) ? ctx->clipboard_fallback_cap : 128u;
                    while (new_cap < need) {
                        if (new_cap > (UINT32_MAX / 2u)) {
                            new_cap = need;
                            break;
                        }
                        new_cap *= 2u;
                    }
                    if (char* new_buf = static_cast<char*>(std::realloc(ctx->clipboard_fallback, size_t(new_cap)))) {
                        ctx->clipboard_fallback = new_buf;
                        ctx->clipboard_fallback_cap = new_cap;
                    }
                }
                if (ctx->clipboard_fallback && ctx->clipboard_fallback_cap >= need) {
                    if (text_len > 0u) std::memcpy(ctx->clipboard_fallback, plain_entry->bytes, text_len);
                    ctx->clipboard_fallback[text_len] = '\0';
                } else if (ctx->clipboard_fallback && ctx->clipboard_fallback_cap > 0u) {
                    ctx->clipboard_fallback[0] = '\0';
                }
            } else if (ctx->clipboard_fallback && ctx->clipboard_fallback_cap > 0u) {
                ctx->clipboard_fallback[0] = '\0';
            }
        } else if (ctx->clipboard_fallback && ctx->clipboard_fallback_cap > 0u) {
            ctx->clipboard_fallback[0] = '\0';
        }
    }

    if ((!ctx || !ctx->headless) && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        auto* sdl_bundle = static_cast<OwnedMimeBundle*>(SDL_calloc(1u, sizeof(OwnedMimeBundle)));
        if (!sdl_bundle) {
            return false;
        }
        if (!clone_mime_bundle(entries, sdl_bundle)) {
            SDL_free(sdl_bundle);
            return false;
        }
#if defined(_WIN32)
        // SDL publishes the first text MIME entry as CF_UNICODETEXT.
        if (plain_entry) std::swap(sdl_bundle->mime_ptrs[0], sdl_bundle->mime_ptrs[plain_entry - entries.data()]);
#endif
        bool cleaned_in_call = false;
        sdl_bundle->sync_cleaned = &cleaned_in_call;
        const bool sdl_ok = SDL_SetClipboardData(
            sdl_clipboard_mime_data_cb,
            sdl_clipboard_mime_cleanup_cb,
            sdl_bundle,
            sdl_bundle->mime_ptrs,
            static_cast<size_t>(sdl_bundle->count));
        if (sdl_ok) {
            if (!cleaned_in_call) {
                sdl_bundle->sync_cleaned = nullptr;
            }
        } else if (!cleaned_in_call) {
            free_mime_bundle_contents(sdl_bundle);
            SDL_free(sdl_bundle);
        }
#if defined(_WIN32)
        if (sdl_ok) for (const auto& e:entries) if (is_html_mime(e.mime_type))return publish_clipboard_html(e);
#endif
        return sdl_ok;
    }
    return true;
}

bool has_clipboard_mime(Str mime_type) noexcept {
    if (!mime_type.chars || mime_type.length == 0u) {
        return false;
    }
    const Context* ctx = current_context();
    if ((!ctx || !ctx->headless) && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        char mime_cstr[256] = {};
        if (!copy_mime_to_cstr(mime_type, mime_cstr, sizeof(mime_cstr))) {
            return false;
        }
#if defined(_WIN32)
        if(is_html_mime(mime_type)) return IsClipboardFormatAvailable(RegisterClipboardFormatW(L"HTML Format"))!=FALSE;
#endif
        return SDL_HasClipboardData(mime_cstr);
    }
    SDL_LockSpinlock(&g_clipboard_mime_lock);
    const bool found = (find_local_mime_entry(mime_type) != nullptr);
    SDL_UnlockSpinlock(&g_clipboard_mime_lock);
    return found;
}

ClipboardMimeData get_clipboard_mime(Str mime_type, Arena* arena) noexcept {
    if (!mime_type.chars || mime_type.length == 0u) {
        return ClipboardMimeData{};
    }
    Context* ctx = current_context();
    Arena* dst_arena = arena ? arena : (ctx ? &ctx->frame_arena : nullptr);
    if (!dst_arena) {
        return ClipboardMimeData{};
    }
    if ((!ctx || !ctx->headless) && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        char mime_cstr[256] = {};
        if (!copy_mime_to_cstr(mime_type, mime_cstr, sizeof(mime_cstr))) {
            return ClipboardMimeData{};
        }
        size_t sz = 0u;
#if defined(_WIN32)
        if(is_html_mime(mime_type))return read_clipboard_html(dst_arena);
#endif
        void* raw = SDL_GetClipboardData(mime_cstr, &sz);
        if (!raw) {
            return ClipboardMimeData{};
        }
        const ClipboardMimeData out = copy_bytes_to_arena(raw, sz, dst_arena);
        SDL_free(raw);
        return out;
    }
    SDL_LockSpinlock(&g_clipboard_mime_lock);
    const OwnedMimeEntry* e = find_local_mime_entry(mime_type);
    const ClipboardMimeData out = e
        ? copy_bytes_to_arena(e->bytes, static_cast<size_t>(e->size), dst_arena)
        : ClipboardMimeData{};
    SDL_UnlockSpinlock(&g_clipboard_mime_lock);
    return out;
}

bool set_clipboard_image(const uint8_t* rgba_pixels, uint32_t width, uint32_t height, uint32_t row_pitch_bytes) noexcept {
    if (!rgba_pixels || width == 0u || height == 0u || width > 8192u || height > 8192u) {
        return false;
    }
    const uint32_t min_pitch = width * 4u;
    const uint32_t stride = (row_pitch_bytes == 0u) ? min_pitch : row_pitch_bytes;
    if (stride < min_pitch || stride > static_cast<uint32_t>(INT_MAX)) {
        return false;
    }
    struct PngMemWriter {
        PodBuf<uint8_t> bytes = {};
        bool oom = false;
    };
    PngMemWriter writer = {};
    const auto write_cb = [](void* ud, void* data, int size) noexcept {
        auto* w = static_cast<PngMemWriter*>(ud);
        if (!w || w->oom || !data || size <= 0) return;
        const uint32_t n = static_cast<uint32_t>(size);
        if (!w->bytes.reserve(w->bytes.count + n)) {
            w->oom = true;
            return;
        }
        std::memcpy(w->bytes.data + w->bytes.count, data, n);
        w->bytes.count += n;
    };
    const int encoded = stbi_write_png_to_func(
        write_cb, &writer,
        static_cast<int>(width), static_cast<int>(height), 4,
        rgba_pixels, static_cast<int>(stride));
    bool ok = false;
    if (encoded != 0 && !writer.oom && writer.bytes.count > 0u) {
        const MimeDragEntry entry = {
            .mime_type = str_lit("image/png"),
            .bytes = writer.bytes.data,
            .size = writer.bytes.count,
        };
        ok = set_clipboard_mime(std::span<const MimeDragEntry>(&entry, 1u));
    }
    writer.bytes.destroy();
    return ok;
}

// ============================================================================
// Desktop OS Integration: External URLs, Window Attention/Progress,
// Notifications & System Tray
// ============================================================================

namespace {
bool has_safe_url_scheme(Str url) noexcept {
    if (!url.chars || url.length < 6u || url.length > 4096u) return false;
    for (uint32_t i = 0u; i < url.length; ++i) {
        const unsigned char c = static_cast<unsigned char>(url.chars[i]);
        if (c < 0x20u || c == 0x7Fu) return false;
    }
    auto starts_ci = [&](const char* prefix) noexcept -> bool {
        const size_t n = std::strlen(prefix);
        if (url.length < n) return false;
        for (size_t i = 0u; i < n; ++i) {
            char a = url.chars[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
            if (a != prefix[i]) return false;
        }
        return true;
    };
    return starts_ci("https://") || starts_ci("http://") || starts_ci("mailto:") || starts_ci("file://");
}
} // namespace

bool open_url(Str url) noexcept {
    if (!has_safe_url_scheme(url)) return false;
    const Context* ctx = current_context();
    if ((ctx && ctx->headless) || SDL_WasInit(SDL_INIT_VIDEO) == 0u) {
        return true;
    }
    char buf[4097];
    std::memcpy(buf, url.chars, url.length);
    buf[url.length] = '\0';
    return SDL_OpenURL(buf);
}

bool flash_window(SDL_Window* window, WindowFlashKind kind) noexcept {
    const Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->window : nullptr);
    if (!target) return false;
    if ((ctx && ctx->headless) || SDL_WasInit(SDL_INIT_VIDEO) == 0u) return true;
    SDL_FlashOperation op = SDL_FLASH_BRIEFLY;
    if (kind == WindowFlashKind::Cancel) op = SDL_FLASH_CANCEL;
    else if (kind == WindowFlashKind::UntilFocused) op = SDL_FLASH_UNTIL_FOCUSED;
    return SDL_FlashWindow(target, op);
}

bool set_window_progress(SDL_Window* window, WindowProgressState state, float value_0_to_1) noexcept {
    const Context* ctx = current_context();
    SDL_Window* target = window ? window : (ctx ? ctx->window : nullptr);
    if (!target) return false;
    if ((ctx && ctx->headless) || SDL_WasInit(SDL_INIT_VIDEO) == 0u) return true;
    SDL_ProgressState ps = SDL_PROGRESS_STATE_NONE;
    switch (state) {
        case WindowProgressState::Indeterminate: ps = SDL_PROGRESS_STATE_INDETERMINATE; break;
        case WindowProgressState::Normal:        ps = SDL_PROGRESS_STATE_NORMAL; break;
        case WindowProgressState::Paused:        ps = SDL_PROGRESS_STATE_PAUSED; break;
        case WindowProgressState::Error:         ps = SDL_PROGRESS_STATE_ERROR; break;
        case WindowProgressState::None:
        default:                                 ps = SDL_PROGRESS_STATE_NONE; break;
    }
    bool ok = SDL_SetWindowProgressState(target, ps);
    if (state == WindowProgressState::Normal || state == WindowProgressState::Paused || state == WindowProgressState::Error) {
        const float clamped = std::isfinite(value_0_to_1) ? (value_0_to_1 < 0.0f ? 0.0f : (value_0_to_1 > 1.0f ? 1.0f : value_0_to_1)) : 0.0f;
        ok = SDL_SetWindowProgressValue(target, clamped) && ok;
    }
    return ok;
}

bool system_beep() noexcept {
    const Context* ctx = current_context();
    if ((ctx && ctx->headless) || SDL_WasInit(SDL_INIT_VIDEO) == 0u) return true;
#if defined(_WIN32)
    return MessageBeep(MB_OK) != 0;
#elif ETCH_MOBILE_PLATFORM
    return true;
#elif defined(__APPLE__) && defined(__MACH__)
    using NsBeepFn = void (*)();
    if (auto* fn = reinterpret_cast<NsBeepFn>(dlsym(RTLD_DEFAULT, "NSBeep"))) {
        fn();
        return true;
    }
    return true;
#else
    if (isatty(STDERR_FILENO)) {
        const char bel = '\a';
        const ssize_t ignored = write(STDERR_FILENO, &bel, 1);
        (void)ignored;
    }
    return true;
#endif
}

#if defined(_WIN32)
namespace {
constexpr UINT_PTR kWin32NativeMenuSubclassId = 0x45544D4Eu;

void utf8_to_wide_trunc(Str src, wchar_t* dst, size_t dst_cap) noexcept {
    if (!dst || dst_cap == 0u) return;
    dst[0] = L'\0';
    if (!src.chars || src.length == 0u || dst_cap <= 1u) return;
    const int max_w = static_cast<int>(dst_cap - 1u);
    int n = MultiByteToWideChar(CP_UTF8, 0, src.chars, static_cast<int>(src.length), dst, max_w);
    if (n > 0) {
        if (n > max_w) n = max_w;
        while (n > 0 && dst[n - 1] >= 0xD800u && dst[n - 1] <= 0xDBFFu) --n;
        dst[n] = L'\0';
        return;
    }
    if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
        uint32_t lo = 0u, hi = src.length;
        uint32_t best = 0u;
        while (lo <= hi) {
            const uint32_t mid = lo + (hi - lo) / 2u;
            const uint32_t clamped = utf8_clamp_boundary(src.chars, src.length, mid);
            if (clamped == 0u) {
                lo = mid + 1u;
                continue;
            }
            const int need = MultiByteToWideChar(CP_UTF8, 0, src.chars, static_cast<int>(clamped), nullptr, 0);
            if (need > 0 && need <= max_w) {
                best = clamped;
                lo = mid + 1u;
            } else {
                if (mid == 0u) break;
                hi = mid - 1u;
            }
        }
        if (best > 0u) {
            n = MultiByteToWideChar(CP_UTF8, 0, src.chars, static_cast<int>(best), dst, max_w);
            if (n > 0) {
                while (n > 0 && dst[n - 1] >= 0xD800u && dst[n - 1] <= 0xDBFFu) --n;
                dst[n] = L'\0';
                return;
            }
        }
    }
    dst[0] = L'\0';
}
struct Win32MenuOwnerEntry {
    HWND hwnd = nullptr;
    Context* owner = nullptr;
};
SRWLOCK g_win32_menu_owner_lock = SRWLOCK_INIT;
Win32MenuOwnerEntry* g_win32_menu_owners = nullptr;
uint32_t g_win32_menu_owner_count = 0u;
uint32_t g_win32_menu_owner_cap = 0u;

bool win32_menu_owner_set(HWND hwnd, Context* owner, Context** out_prev) noexcept {
    if (out_prev) *out_prev = nullptr;
    if (!hwnd || !owner) return false;
    AcquireSRWLockExclusive(&g_win32_menu_owner_lock);
    for (uint32_t i = 0u; i < g_win32_menu_owner_count; ++i) {
        if (g_win32_menu_owners[i].hwnd == hwnd) {
            if (out_prev) *out_prev = g_win32_menu_owners[i].owner;
            g_win32_menu_owners[i].owner = owner;
            ReleaseSRWLockExclusive(&g_win32_menu_owner_lock);
            return true;
        }
    }
    if (g_win32_menu_owner_count == g_win32_menu_owner_cap) {
        const uint32_t next_cap = g_win32_menu_owner_cap ? (g_win32_menu_owner_cap * 2u) : 8u;
        void* p = std::realloc(g_win32_menu_owners, size_t(next_cap) * sizeof(Win32MenuOwnerEntry));
        if (!p) {
            ReleaseSRWLockExclusive(&g_win32_menu_owner_lock);
            return false;
        }
        g_win32_menu_owners = static_cast<Win32MenuOwnerEntry*>(p);
        g_win32_menu_owner_cap = next_cap;
    }
    g_win32_menu_owners[g_win32_menu_owner_count++] = { hwnd, owner };
    ReleaseSRWLockExclusive(&g_win32_menu_owner_lock);
    return true;
}

Context* win32_menu_owner_get(HWND hwnd) noexcept {
    if (!hwnd) return nullptr;
    Context* owner = nullptr;
    AcquireSRWLockShared(&g_win32_menu_owner_lock);
    for (uint32_t i = 0u; i < g_win32_menu_owner_count; ++i) {
        if (g_win32_menu_owners[i].hwnd == hwnd) {
            owner = g_win32_menu_owners[i].owner;
            break;
        }
    }
    ReleaseSRWLockShared(&g_win32_menu_owner_lock);
    return owner;
}

bool win32_menu_owner_clear_if(HWND hwnd, Context* expected_owner) noexcept {
    if (!hwnd) return false;
    AcquireSRWLockExclusive(&g_win32_menu_owner_lock);
    bool removed = false;
    for (uint32_t i = 0u; i < g_win32_menu_owner_count; ++i) {
        if (g_win32_menu_owners[i].hwnd == hwnd &&
            (!expected_owner || g_win32_menu_owners[i].owner == expected_owner))
        {
            g_win32_menu_owners[i] = g_win32_menu_owners[--g_win32_menu_owner_count];
            removed = true;
            if (g_win32_menu_owner_count == 0u) {
                std::free(g_win32_menu_owners);
                g_win32_menu_owners = nullptr;
                g_win32_menu_owner_cap = 0u;
            }
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_win32_menu_owner_lock);
    return removed;
}

LRESULT CALLBACK win32_native_menu_subclass_proc(
    HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) noexcept
{
    auto* ctx = reinterpret_cast<Context*>(dwRefData);
    if (msg == WM_COMMAND && HIWORD(wparam) == 0 && lparam == 0 && ctx) {
        const uint32_t slot_id = static_cast<uint32_t>(LOWORD(wparam));
        if (slot_id >= 1u && slot_id <= ctx->native_menu_id_map_count && ctx->native_menu_id_map) {
            const uint32_t cmd_id = ctx->native_menu_id_map[slot_id - 1u];
            if (cmd_id != 0u) {
                if (ctx->native_menu_count < 32u) {
                    ctx->native_menu_ring[(ctx->native_menu_head + ctx->native_menu_count) % 32u] = cmd_id;
                    ++ctx->native_menu_count;
                } else {
                    ctx->native_menu_ring[ctx->native_menu_head] = cmd_id;
                    ctx->native_menu_head = (ctx->native_menu_head + 1u) % 32u;
                }
                wake_up(ctx);
            }
        }
    } else if (msg == WM_NCDESTROY) {
        win32_menu_owner_clear_if(hwnd, nullptr);
        if (ctx && ctx->native_menu_hwnd == hwnd) {
            ctx->native_menu_subclass_attached = false;
            ctx->native_menu_hwnd = nullptr;
        }
        RemoveWindowSubclass(hwnd, win32_native_menu_subclass_proc, uIdSubclass);
    }
    return DefSubclassProc(hwnd, msg, wparam, lparam);
}
void win32_detach_native_menu(Context* ctx, bool redraw_bar) noexcept {
    if (!ctx) return;
    HWND hwnd = static_cast<HWND>(ctx->native_menu_hwnd);
    const bool owns_hwnd = hwnd && win32_menu_owner_clear_if(hwnd, ctx);
    if (owns_hwnd) {
        if (ctx->native_menu_subclass_attached && IsWindow(hwnd)) {
            RemoveWindowSubclass(hwnd, win32_native_menu_subclass_proc, kWin32NativeMenuSubclassId);
        }
        if (ctx->native_menu_handle && IsWindow(hwnd) && GetMenu(hwnd) == static_cast<HMENU>(ctx->native_menu_handle)) {
            SetMenu(hwnd, nullptr);
            if (redraw_bar) DrawMenuBar(hwnd);
        }
    }
    ctx->native_menu_subclass_attached = false;
    if (ctx->native_menu_handle) {
        DestroyMenu(static_cast<HMENU>(ctx->native_menu_handle));
        ctx->native_menu_handle = nullptr;
    }
    ctx->native_menu_hwnd = nullptr;
    ctx->native_menu_id_map_count = 0u;
}
struct Win32MenuIdMap {
    uint32_t* ids = nullptr;
    uint32_t count = 0u;
    uint32_t cap = 0u;
};
uint16_t win32_register_menu_slot(Win32MenuIdMap* map, uint32_t etch_id) noexcept {
    if (!map || etch_id == 0u || map->count >= 0xFFFEu) return 0u;
    if (map->count >= map->cap) {
        const uint32_t next_cap = map->cap ? (map->cap * 2u) : 32u;
        auto* grown = static_cast<uint32_t*>(std::realloc(map->ids, size_t(next_cap) * sizeof(uint32_t)));
        if (!grown) return 0u;
        map->ids = grown;
        map->cap = next_cap;
    }
    map->ids[map->count++] = etch_id;
    return static_cast<uint16_t>(map->count);
}
HMENU build_win32_menu_recursive(
    Win32MenuIdMap* map, std::span<const MenuBarItemDesc> items, bool top_level, uint32_t depth, bool* out_ok) noexcept
{
    if (depth > 16u) {
        if (out_ok) *out_ok = false;
        return nullptr;
    }
    HMENU menu = top_level ? CreateMenu() : CreatePopupMenu();
    if (!menu) {
        if (out_ok) *out_ok = false;
        return nullptr;
    }
    for (const MenuBarItemDesc& it : items) {
        if (it.separator) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            continue;
        }
        wchar_t label_w[256] = {};
        utf8_to_wide_trunc(it.label, label_w, 200u);
        if (!top_level && it.shortcut.chars && it.shortcut.length > 0u) {
            const size_t cur = wcslen(label_w);
            if (cur + 2u < 255u) {
                label_w[cur] = L'\t';
                utf8_to_wide_trunc(it.shortcut, label_w + cur + 1u, 255u - cur - 1u);
            }
        }
        UINT flags = MF_STRING;
        if (it.disabled) flags |= MF_GRAYED;
        if (it.checked) flags |= MF_CHECKED;
        if (!it.children.empty()) {
            HMENU sub = build_win32_menu_recursive(map, it.children, false, depth + 1u, out_ok);
            if (!sub) {
                if (out_ok) *out_ok = false;
                DestroyMenu(menu);
                return nullptr;
            }
            AppendMenuW(menu, flags | MF_POPUP, reinterpret_cast<UINT_PTR>(sub), label_w);
        } else {
            const uint16_t slot_id = (it.id != 0u) ? win32_register_menu_slot(map, it.id) : 0u;
            if (it.id != 0u && slot_id == 0u) {
                if (out_ok) *out_ok = false;
                DestroyMenu(menu);
                return nullptr;
            }
            AppendMenuW(menu, flags, static_cast<UINT_PTR>(slot_id), label_w);
        }
    }
    return menu;
}
constexpr uint32_t kWin32NotifyUntaggedId = 0x45544348u;
constexpr uint32_t kWin32NotifyFirstTaggedId = 0x45544349u;
}

bool win32_notify_resolve_slot(Context* ctx, uint32_t tag, uint32_t* out_shell_id, bool* out_already_added) noexcept {
    if (!ctx || !out_shell_id || !out_already_added) return false;
    if (tag == 0u) {
        *out_shell_id = kWin32NotifyUntaggedId;
        *out_already_added = ctx->win32_notify_untagged_added;
        return true;
    }
    for (uint32_t i = 0u; i < ctx->win32_notify_tag_count; ++i) {
        if (ctx->win32_notify_tags[i].tag == tag) {
            *out_shell_id = ctx->win32_notify_tags[i].shell_id;
            *out_already_added = true;
            return true;
        }
    }
    if (ctx->win32_notify_tag_count == ctx->win32_notify_tag_cap) {
        const uint32_t next_cap = ctx->win32_notify_tag_cap ? (ctx->win32_notify_tag_cap * 2u) : 8u;
        void* p = std::realloc(ctx->win32_notify_tags, size_t(next_cap) * sizeof(Context::Win32NotifyTagEntry));
        if (!p) return false;
        ctx->win32_notify_tags = static_cast<Context::Win32NotifyTagEntry*>(p);
        ctx->win32_notify_tag_cap = next_cap;
    }
    uint32_t candidate = ctx->win32_notify_next_id;
    for (;;) {
        if (candidate == 0u || candidate == kWin32NotifyUntaggedId) {
            candidate = kWin32NotifyFirstTaggedId;
        }
        bool used = false;
        for (uint32_t i = 0u; i < ctx->win32_notify_tag_count; ++i) {
            if (ctx->win32_notify_tags[i].shell_id == candidate) {
                used = true;
                break;
            }
        }
        if (!used) break;
        ++candidate;
    }
    ctx->win32_notify_next_id = (candidate == UINT32_MAX) ? kWin32NotifyFirstTaggedId : (candidate + 1u);
    *out_shell_id = candidate;
    *out_already_added = false;
    return true;
}

void win32_notify_commit_slot(Context* ctx, uint32_t tag, uint32_t shell_id) noexcept {
    if (!ctx) return;
    if (tag == 0u) {
        ctx->win32_notify_untagged_added = true;
        return;
    }
    for (uint32_t i = 0u; i < ctx->win32_notify_tag_count; ++i) {
        if (ctx->win32_notify_tags[i].tag == tag) {
            ctx->win32_notify_tags[i].shell_id = shell_id;
            return;
        }
    }
    if (ctx->win32_notify_tags && ctx->win32_notify_tag_count < ctx->win32_notify_tag_cap) {
        ctx->win32_notify_tags[ctx->win32_notify_tag_count++] = { tag, shell_id };
    }
}

namespace {
int win32_shell_notify_icon_thunk(uint32_t message, void* nid) noexcept {
    return Shell_NotifyIconW(static_cast<DWORD>(message), static_cast<PNOTIFYICONDATAW>(nid)) != FALSE ? 1 : 0;
}
}

bool win32_notify_deliver_with(
    Context* target, void* hwnd_ptr, const DesktopNotificationDesc& desc, Win32NotifyIconFn notify_fn) noexcept
{
    HWND hwnd = static_cast<HWND>(hwnd_ptr);
    if (!target || !hwnd || !notify_fn) return false;
    if (target->win32_notify_hwnd && target->win32_notify_hwnd != hwnd) {
        if (target->win32_notify_untagged_added) {
            NOTIFYICONDATAW del_nid = {};
            del_nid.cbSize = sizeof(del_nid);
            del_nid.hWnd = static_cast<HWND>(target->win32_notify_hwnd);
            del_nid.uID = kWin32NotifyUntaggedId;
            (void)notify_fn(NIM_DELETE, &del_nid);
        }
        for (uint32_t i = 0u; i < target->win32_notify_tag_count; ++i) {
            NOTIFYICONDATAW del_nid = {};
            del_nid.cbSize = sizeof(del_nid);
            del_nid.hWnd = static_cast<HWND>(target->win32_notify_hwnd);
            del_nid.uID = target->win32_notify_tags[i].shell_id;
            (void)notify_fn(NIM_DELETE, &del_nid);
        }
        target->win32_notify_untagged_added = false;
        target->win32_notify_tag_count = 0u;
        target->win32_notify_hwnd = nullptr;
    }
    uint32_t nid_uid = 0u;
    bool already_added = false;
    if (!win32_notify_resolve_slot(target, desc.tag, &nid_uid, &already_added)) return false;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = nid_uid;
    nid.uFlags = NIF_INFO | NIF_ICON | NIF_TIP;
    nid.hIcon = LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_INFORMATION));
    nid.dwInfoFlags = NIIF_INFO | (desc.silent ? NIIF_NOSOUND : 0u);
    utf8_to_wide_trunc(desc.title.length ? desc.title : str_lit("Notification"), nid.szInfoTitle, 64u);
    utf8_to_wide_trunc(desc.body.length ? desc.body : desc.title, nid.szInfo, 256u);
    utf8_to_wide_trunc(desc.title.length ? desc.title : str_lit("Etch"), nid.szTip, 128u);
    if (!already_added) {
        if (notify_fn(NIM_ADD, &nid) != 0) {
            target->win32_notify_hwnd = hwnd;
            win32_notify_commit_slot(target, desc.tag, nid_uid);
            return true;
        }
    } else if (notify_fn(NIM_MODIFY, &nid) != 0) {
        target->win32_notify_hwnd = hwnd;
        return true;
    } else if (notify_fn(NIM_ADD, &nid) != 0) {
        target->win32_notify_hwnd = hwnd;
        win32_notify_commit_slot(target, desc.tag, nid_uid);
        return true;
    }
    return false;
}
#elif defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE
namespace {
const char kMacOsNativeMenuCtxKey = 0;

void macos_native_menu_action(::id self, SEL, ::id sender) noexcept {
    Context* ctx = reinterpret_cast<Context*>(objc_getAssociatedObject(self, &kMacOsNativeMenuCtxKey));
    if (!ctx || !sender) return;
    using GetTagFn = long (*)(::id, SEL);
    const long tag = reinterpret_cast<GetTagFn>(objc_msgSend)(sender, sel_registerName("tag"));
    if (tag <= 0L) return;
    const uint32_t cmd_id = static_cast<uint32_t>(tag);
    if (ctx->native_menu_count < 32u) {
        ctx->native_menu_ring[(ctx->native_menu_head + ctx->native_menu_count) % 32u] = cmd_id;
        ++ctx->native_menu_count;
    } else {
        ctx->native_menu_ring[ctx->native_menu_head] = cmd_id;
        ctx->native_menu_head = (ctx->native_menu_head + 1u) % 32u;
    }
    wake_up(ctx);
}

Class ensure_macos_menu_target_class() noexcept {
    Class cls = objc_getClass("EtchNativeMenuTarget");
    if (!cls) {
        Class super_cls = objc_getClass("NSObject");
        if (!super_cls) return nullptr;
        cls = objc_allocateClassPair(super_cls, "EtchNativeMenuTarget", 0u);
        if (!cls) return nullptr;
        class_addMethod(cls, sel_registerName("etchMenuAction:"), reinterpret_cast<IMP>(macos_native_menu_action), "v@:@");
        objc_registerClassPair(cls);
    }
    return cls;
}

::id macos_menu_nsstring(Str s) noexcept {
    Class ns_str = objc_getClass("NSString");
    if (!ns_str) return nullptr;
    if (!s.chars || s.length == 0u) {
        using EmptyFn = ::id (*)(Class, SEL);
        return reinterpret_cast<EmptyFn>(objc_msgSend)(ns_str, sel_registerName("string"));
    }
    using AllocFn = ::id (*)(Class, SEL);
    using InitBytesFn = ::id (*)(::id, SEL, const void*, unsigned long, unsigned long);
    using AutoreleaseFn = ::id (*)(::id, SEL);
    ::id obj = reinterpret_cast<AllocFn>(objc_msgSend)(ns_str, sel_registerName("alloc"));
    if (!obj) return nullptr;
    constexpr unsigned long kNSUTF8StringEncoding = 4UL;
    obj = reinterpret_cast<InitBytesFn>(objc_msgSend)(
        obj, sel_registerName("initWithBytes:length:encoding:"), s.chars, static_cast<unsigned long>(s.length), kNSUTF8StringEncoding);
    return obj ? reinterpret_cast<AutoreleaseFn>(objc_msgSend)(obj, sel_registerName("autorelease")) : nullptr;
}

void parse_macos_menu_shortcut(Str shortcut, char (&out_key)[8], unsigned long* out_mods) noexcept {
    constexpr unsigned long kNSEventModifierFlagShift = 1UL << 17;
    constexpr unsigned long kNSEventModifierFlagControl = 1UL << 18;
    constexpr unsigned long kNSEventModifierFlagOption = 1UL << 19;
    constexpr unsigned long kNSEventModifierFlagCommand = 1UL << 20;
    out_key[0] = '\0';
    *out_mods = 0UL;
    if (!shortcut.chars || shortcut.length == 0u) return;
    auto tok_ieq = [](const char* p, uint32_t n, const char* lit) noexcept -> bool {
        uint32_t i = 0u;
        for (; i < n && lit[i] != '\0'; ++i) {
            char c = p[i];
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
            if (c != lit[i]) return false;
        }
        return i == n && lit[i] == '\0';
    };
    uint32_t pos = 0u;
    const char* key_ptr = nullptr;
    uint32_t key_len = 0u;
    while (pos < shortcut.length) {
        uint32_t end = pos;
        while (end < shortcut.length && shortcut.chars[end] != '+') ++end;
        if (end == pos && pos + 1u == shortcut.length && shortcut.chars[pos] == '+') {
            key_ptr = shortcut.chars + pos;
            key_len = 1u;
            break;
        }
        const char* tok = shortcut.chars + pos;
        const uint32_t tlen = end - pos;
        if (end < shortcut.length) {
            if (tok_ieq(tok, tlen, "cmd") || tok_ieq(tok, tlen, "command") ||
                tok_ieq(tok, tlen, "super") || tok_ieq(tok, tlen, "meta") || tok_ieq(tok, tlen, "primary"))
            {
                *out_mods |= kNSEventModifierFlagCommand;
            } else if (tok_ieq(tok, tlen, "ctrl") || tok_ieq(tok, tlen, "control")) {
                *out_mods |= kNSEventModifierFlagControl;
            } else if (tok_ieq(tok, tlen, "alt") || tok_ieq(tok, tlen, "opt") || tok_ieq(tok, tlen, "option")) {
                *out_mods |= kNSEventModifierFlagOption;
            } else if (tok_ieq(tok, tlen, "shift")) {
                *out_mods |= kNSEventModifierFlagShift;
            }
            pos = end + 1u;
        } else {
            key_ptr = tok;
            key_len = tlen;
            break;
        }
    }
    if (!key_ptr || key_len == 0u) return;
    if (key_len == 1u) {
        char c = key_ptr[0];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        out_key[0] = c;
        out_key[1] = '\0';
    } else if (tok_ieq(key_ptr, key_len, "esc") || tok_ieq(key_ptr, key_len, "escape")) {
        out_key[0] = '\x1B'; out_key[1] = '\0';
    } else if (tok_ieq(key_ptr, key_len, "tab")) {
        out_key[0] = '\t'; out_key[1] = '\0';
    } else if (tok_ieq(key_ptr, key_len, "enter") || tok_ieq(key_ptr, key_len, "return")) {
        out_key[0] = '\r'; out_key[1] = '\0';
    } else if (tok_ieq(key_ptr, key_len, "backspace")) {
        out_key[0] = '\x08'; out_key[1] = '\0';
    } else if (tok_ieq(key_ptr, key_len, "space")) {
        out_key[0] = ' '; out_key[1] = '\0';
    }
}

::id build_macos_menu_recursive(
    std::span<const MenuBarItemDesc> items, Str title, ::id target_obj, uint32_t depth) noexcept
{
    if (depth > 16u) return nullptr;
    Class menu_cls = objc_getClass("NSMenu");
    Class item_cls = objc_getClass("NSMenuItem");
    if (!menu_cls || !item_cls) return nullptr;
    using AllocFn = ::id (*)(Class, SEL);
    using InitTitleFn = ::id (*)(::id, SEL, ::id);
    using InitItemFn = ::id (*)(::id, SEL, ::id, SEL, ::id);
    using SetBoolFn = void (*)(::id, SEL, signed char);
    using SetIdFn = void (*)(::id, SEL, ::id);
    using SetLongFn = void (*)(::id, SEL, long);
    using SetULongFn = void (*)(::id, SEL, unsigned long);
    using VoidFn = void (*)(::id, SEL);

    ::id menu = reinterpret_cast<AllocFn>(objc_msgSend)(menu_cls, sel_registerName("alloc"));
    if (!menu) return nullptr;
    menu = reinterpret_cast<InitTitleFn>(objc_msgSend)(menu, sel_registerName("initWithTitle:"), macos_menu_nsstring(title));
    if (!menu) return nullptr;
    reinterpret_cast<SetBoolFn>(objc_msgSend)(menu, sel_registerName("setAutoenablesItems:"), static_cast<signed char>(0));

    const SEL sel_add_item = sel_registerName("addItem:");
    const SEL sel_rel = sel_registerName("release");
    const SEL sel_action = sel_registerName("etchMenuAction:");
    const SEL sel_set_enabled = sel_registerName("setEnabled:");
    const SEL sel_set_state = sel_registerName("setState:");
    const SEL sel_set_tag = sel_registerName("setTag:");
    const SEL sel_set_target = sel_registerName("setTarget:");
    const SEL sel_set_submenu = sel_registerName("setSubmenu:");
    const SEL sel_set_mod = sel_registerName("setKeyEquivalentModifierMask:");

    for (const MenuBarItemDesc& it : items) {
        if (it.separator) {
            if (::id sep = reinterpret_cast<AllocFn>(objc_msgSend)(item_cls, sel_registerName("separatorItem"))) {
                reinterpret_cast<SetIdFn>(objc_msgSend)(menu, sel_add_item, sep);
            }
            continue;
        }
        char key_eq[8] = {};
        unsigned long mod_mask = 0UL;
        if (it.children.empty()) {
            parse_macos_menu_shortcut(it.shortcut, key_eq, &mod_mask);
        }
        ::id item = reinterpret_cast<AllocFn>(objc_msgSend)(item_cls, sel_registerName("alloc"));
        if (!item) continue;
        ::id ns_lbl = macos_menu_nsstring(it.label);
        ::id ns_key = macos_menu_nsstring(str_cstr(key_eq));
        item = reinterpret_cast<InitItemFn>(objc_msgSend)(
            item, sel_registerName("initWithTitle:action:keyEquivalent:"),
            ns_lbl, it.children.empty() ? sel_action : nullptr, ns_key);
        if (!item) continue;
        reinterpret_cast<SetBoolFn>(objc_msgSend)(item, sel_set_enabled, it.disabled ? static_cast<signed char>(0) : static_cast<signed char>(1));
        if (!it.children.empty()) {
            ::id sub = build_macos_menu_recursive(it.children, it.label, target_obj, depth + 1u);
            if (!sub) {
                reinterpret_cast<VoidFn>(objc_msgSend)(item, sel_rel);
                reinterpret_cast<VoidFn>(objc_msgSend)(menu, sel_rel);
                return nullptr;
            }
            reinterpret_cast<SetIdFn>(objc_msgSend)(item, sel_set_submenu, sub);
            reinterpret_cast<VoidFn>(objc_msgSend)(sub, sel_rel);
        } else {
            reinterpret_cast<SetIdFn>(objc_msgSend)(item, sel_set_target, target_obj);
            reinterpret_cast<SetLongFn>(objc_msgSend)(item, sel_set_tag, static_cast<long>(it.id));
            reinterpret_cast<SetLongFn>(objc_msgSend)(item, sel_set_state, it.checked ? 1L : 0L);
            if (key_eq[0] != '\0') {
                reinterpret_cast<SetULongFn>(objc_msgSend)(item, sel_set_mod, mod_mask);
            }
        }
        reinterpret_cast<SetIdFn>(objc_msgSend)(menu, sel_add_item, item);
        reinterpret_cast<VoidFn>(objc_msgSend)(item, sel_rel);
    }
    return menu;
}

struct MacOsMenuOwnerEntry {
    Context* ctx = nullptr;
    ::id     menu = nullptr;
    ::id     target = nullptr;
    ::id     restore_host_menu = nullptr;
    bool     has_restore_host = false;
};
struct MacOsMenuOwnershipStack {
    ::id                   original_non_etch_menu = nullptr;
    bool                   has_original = false;
    MacOsMenuOwnerEntry*   entries = nullptr;
    uint32_t               count = 0u;
    uint32_t               cap = 0u;
};
MacOsMenuOwnershipStack g_macos_menu_stack = {};

bool macos_install_native_menu(Context* ctx, ::id app, ::id main_menu, ::id tgt) noexcept {
    if (!ctx || !app || !main_menu || !tgt) return false;
    using GetIdFn = ::id (*)(::id, SEL);
    using RetainFn = ::id (*)(::id, SEL);
    using SetIdFn = void (*)(::id, SEL, ::id);
    using VoidFn = void (*)(::id, SEL);

    ::id cur_live = reinterpret_cast<GetIdFn>(objc_msgSend)(app, sel_registerName("mainMenu"));
    uint32_t existing_idx = UINT32_MAX;
    bool cur_is_live_etch_menu = false;
    for (uint32_t i = 0u; i < g_macos_menu_stack.count; ++i) {
        if (g_macos_menu_stack.entries[i].ctx == ctx) {
            existing_idx = i;
        }
        if (cur_live != nullptr && g_macos_menu_stack.entries[i].menu == cur_live) {
            cur_is_live_etch_menu = true;
        }
    }
    if (existing_idx == UINT32_MAX) {
        if (g_macos_menu_stack.count == g_macos_menu_stack.cap) {
            const uint32_t next_cap = g_macos_menu_stack.cap ? (g_macos_menu_stack.cap * 2u) : 4u;
            void* p = std::realloc(g_macos_menu_stack.entries, size_t(next_cap) * sizeof(MacOsMenuOwnerEntry));
            if (!p) return false;
            g_macos_menu_stack.entries = static_cast<MacOsMenuOwnerEntry*>(p);
            g_macos_menu_stack.cap = next_cap;
        }
        bool has_restore_host = false;
        ::id restore_host_menu = nullptr;
        if (g_macos_menu_stack.count == 0u) {
            if (!g_macos_menu_stack.has_original) {
                g_macos_menu_stack.original_non_etch_menu = cur_live
                    ? reinterpret_cast<RetainFn>(objc_msgSend)(cur_live, sel_registerName("retain"))
                    : nullptr;
                g_macos_menu_stack.has_original = true;
            }
        } else if (!cur_is_live_etch_menu) {
            has_restore_host = true;
            restore_host_menu = cur_live
                ? reinterpret_cast<RetainFn>(objc_msgSend)(cur_live, sel_registerName("retain"))
                : nullptr;
        }
        g_macos_menu_stack.entries[g_macos_menu_stack.count++] = {
            ctx, main_menu, tgt, restore_host_menu, has_restore_host
        };
        reinterpret_cast<SetIdFn>(objc_msgSend)(app, sel_registerName("setMainMenu:"), main_menu);
        ctx->native_menu_handle = main_menu;
        ctx->native_menu_target = tgt;
        return true;
    }

    const MacOsMenuOwnerEntry prev_entry = g_macos_menu_stack.entries[existing_idx];
    const bool host_replaced = !cur_is_live_etch_menu;
    bool new_has_restore_host = false;
    ::id new_restore_host_menu = nullptr;
    ::id release_old_host_menu = nullptr;
    if (existing_idx + 1u == g_macos_menu_stack.count) {
        if (host_replaced) {
            new_has_restore_host = true;
            new_restore_host_menu = cur_live
                ? reinterpret_cast<RetainFn>(objc_msgSend)(cur_live, sel_registerName("retain"))
                : nullptr;
            release_old_host_menu = prev_entry.restore_host_menu;
        } else {
            new_has_restore_host = prev_entry.has_restore_host;
            new_restore_host_menu = prev_entry.restore_host_menu;
        }
    } else {
        if (prev_entry.has_restore_host) {
            if (!g_macos_menu_stack.entries[existing_idx + 1u].has_restore_host) {
                g_macos_menu_stack.entries[existing_idx + 1u].has_restore_host = true;
                g_macos_menu_stack.entries[existing_idx + 1u].restore_host_menu = prev_entry.restore_host_menu;
            } else {
                release_old_host_menu = prev_entry.restore_host_menu;
            }
        }
        std::memmove(
            g_macos_menu_stack.entries + existing_idx,
            g_macos_menu_stack.entries + existing_idx + 1u,
            size_t(g_macos_menu_stack.count - existing_idx - 1u) * sizeof(MacOsMenuOwnerEntry));
        if (host_replaced) {
            new_has_restore_host = true;
            new_restore_host_menu = cur_live
                ? reinterpret_cast<RetainFn>(objc_msgSend)(cur_live, sel_registerName("retain"))
                : nullptr;
        }
    }
    g_macos_menu_stack.entries[g_macos_menu_stack.count - 1u] = {
        ctx, main_menu, tgt, new_restore_host_menu, new_has_restore_host
    };
    reinterpret_cast<SetIdFn>(objc_msgSend)(app, sel_registerName("setMainMenu:"), main_menu);
    ctx->native_menu_handle = main_menu;
    ctx->native_menu_target = tgt;
    if (release_old_host_menu) {
        reinterpret_cast<VoidFn>(objc_msgSend)(release_old_host_menu, sel_registerName("release"));
    }
    if (prev_entry.target) {
        objc_setAssociatedObject(prev_entry.target, &kMacOsNativeMenuCtxKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
        reinterpret_cast<VoidFn>(objc_msgSend)(prev_entry.target, sel_registerName("release"));
    }
    if (prev_entry.menu) {
        reinterpret_cast<VoidFn>(objc_msgSend)(prev_entry.menu, sel_registerName("release"));
    }
    return true;
}

void macos_cleanup_native_menu(Context* ctx) noexcept {
    if (!ctx) return;
    using GetClsFn = ::id (*)(Class, SEL);
    using GetIdFn = ::id (*)(::id, SEL);
    using SetIdFn = void (*)(::id, SEL, ::id);
    using VoidFn = void (*)(::id, SEL);

    ::id removed_menu = reinterpret_cast<::id>(ctx->native_menu_handle);
    ::id removed_target = reinterpret_cast<::id>(ctx->native_menu_target);
    ::id removed_restore_host_menu = nullptr;
    bool removed_has_restore_host = false;
    bool release_removed_host = false;
    bool was_stacked = false;
    for (uint32_t i = 0u; i < g_macos_menu_stack.count; ++i) {
        if (g_macos_menu_stack.entries[i].ctx == ctx) {
            removed_menu = g_macos_menu_stack.entries[i].menu;
            removed_target = g_macos_menu_stack.entries[i].target;
            removed_restore_host_menu = g_macos_menu_stack.entries[i].restore_host_menu;
            removed_has_restore_host = g_macos_menu_stack.entries[i].has_restore_host;
            release_removed_host = removed_has_restore_host && (removed_restore_host_menu != nullptr);
            if (i + 1u < g_macos_menu_stack.count) {
                if (removed_has_restore_host && !g_macos_menu_stack.entries[i + 1u].has_restore_host) {
                    g_macos_menu_stack.entries[i + 1u].has_restore_host = true;
                    g_macos_menu_stack.entries[i + 1u].restore_host_menu = removed_restore_host_menu;
                    release_removed_host = false;
                }
                std::memmove(
                    g_macos_menu_stack.entries + i,
                    g_macos_menu_stack.entries + i + 1u,
                    size_t(g_macos_menu_stack.count - i - 1u) * sizeof(MacOsMenuOwnerEntry));
            }
            --g_macos_menu_stack.count;
            was_stacked = true;
            break;
        }
    }
    if (was_stacked && removed_menu) {
        if (Class app_cls = objc_getClass("NSApplication")) {
            if (::id app = reinterpret_cast<GetClsFn>(objc_msgSend)(app_cls, sel_registerName("sharedApplication"))) {
                ::id cur = reinterpret_cast<GetIdFn>(objc_msgSend)(app, sel_registerName("mainMenu"));
                if (cur == removed_menu) {
                    ::id restore = removed_has_restore_host
                        ? removed_restore_host_menu
                        : ((g_macos_menu_stack.count > 0u)
                            ? g_macos_menu_stack.entries[g_macos_menu_stack.count - 1u].menu
                            : g_macos_menu_stack.original_non_etch_menu);
                    reinterpret_cast<SetIdFn>(objc_msgSend)(app, sel_registerName("setMainMenu:"), restore);
                }
            }
        }
    }
    if (release_removed_host) {
        reinterpret_cast<VoidFn>(objc_msgSend)(removed_restore_host_menu, sel_registerName("release"));
    }
    if (g_macos_menu_stack.count == 0u) {
        if (g_macos_menu_stack.original_non_etch_menu) {
            reinterpret_cast<VoidFn>(objc_msgSend)(g_macos_menu_stack.original_non_etch_menu, sel_registerName("release"));
            g_macos_menu_stack.original_non_etch_menu = nullptr;
        }
        g_macos_menu_stack.has_original = false;
        std::free(g_macos_menu_stack.entries);
        g_macos_menu_stack.entries = nullptr;
        g_macos_menu_stack.cap = 0u;
    }
    if (removed_target) {
        objc_setAssociatedObject(removed_target, &kMacOsNativeMenuCtxKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
        reinterpret_cast<VoidFn>(objc_msgSend)(removed_target, sel_registerName("release"));
    }
    if (removed_menu) {
        reinterpret_cast<VoidFn>(objc_msgSend)(removed_menu, sel_registerName("release"));
    }
    ctx->native_menu_handle = nullptr;
    ctx->native_menu_target = nullptr;
}
} // namespace
#endif

bool notify_desktop(Context* ctx, const DesktopNotificationDesc& desc) noexcept {
    Context* target = ctx ? ctx : current_context();
    if (!target) return false;
    if ((!desc.title.chars || desc.title.length == 0u) && (!desc.body.chars || desc.body.length == 0u)) {
        return false;
    }
    ++target->desktop_notification_count;
    if (!target->headless && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        bool native_delivered = false;
#if defined(_WIN32)
        HWND hwnd = target->window
            ? static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(target->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr))
            : nullptr;
        if (hwnd) {
            native_delivered = win32_notify_deliver_with(target, hwnd, desc, &win32_shell_notify_icon_thunk);
        }
#elif defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE
        if (Class notif_cls = objc_getClass("NSUserNotification")) {
            if (Class center_cls = objc_getClass("NSUserNotificationCenter")) {
                using GetClsFn = ::id (*)(Class, SEL);
                using AllocFn = ::id (*)(Class, SEL);
                using InitFn = ::id (*)(::id, SEL);
                using SetIdFn = void (*)(::id, SEL, ::id);
                using VoidFn = void (*)(::id, SEL);
                ::id center = reinterpret_cast<GetClsFn>(objc_msgSend)(center_cls, sel_registerName("defaultUserNotificationCenter"));
                ::id notif = reinterpret_cast<AllocFn>(objc_msgSend)(notif_cls, sel_registerName("alloc"));
                if (notif) notif = reinterpret_cast<InitFn>(objc_msgSend)(notif, sel_registerName("init"));
                if (center && notif) {
                    const Str title_s = desc.title.length ? desc.title : str_lit("Notification");
                    const Str body_s = desc.body.length ? desc.body : desc.title;
                    reinterpret_cast<SetIdFn>(objc_msgSend)(notif, sel_registerName("setTitle:"), macos_menu_nsstring(title_s));
                    reinterpret_cast<SetIdFn>(objc_msgSend)(notif, sel_registerName("setInformativeText:"), macos_menu_nsstring(body_s));
                    if (desc.tag != 0u) {
                        char tag_id[32] = {};
                        const int n = std::snprintf(tag_id, sizeof(tag_id), "etch.notif.%u", desc.tag);
                        if (n > 0) {
                            reinterpret_cast<SetIdFn>(objc_msgSend)(
                                notif, sel_registerName("setIdentifier:"),
                                macos_menu_nsstring(Str{tag_id, static_cast<uint32_t>(n), false}));
                        }
                    }
                    if (!desc.silent) {
                        reinterpret_cast<SetIdFn>(objc_msgSend)(
                            notif, sel_registerName("setSoundName:"), macos_menu_nsstring(str_lit("NSUserNotificationDefaultSoundName")));
                    }
                    reinterpret_cast<SetIdFn>(objc_msgSend)(center, sel_registerName("deliverNotification:"), notif);
                    native_delivered = true;
                }
                if (notif) {
                    reinterpret_cast<VoidFn>(objc_msgSend)(notif, sel_registerName("release"));
                }
            }
        }
#elif defined(__linux__) && !defined(__ANDROID__)
        // Linux: double-fork + waitpid(pid1) avoids zombie processes without touching SIGCHLD.
        char title_z[256] = {};
        char body_z[512] = {};
        char tag_hint[192] = {};
        const uint32_t raw_tn = (desc.title.chars && desc.title.length > 0u) ? (desc.title.length < 255u ? desc.title.length : 255u) : 0u;
        const uint32_t raw_bn = (desc.body.chars && desc.body.length > 0u) ? (desc.body.length < 511u ? desc.body.length : 511u) : 0u;
        const uint32_t tn = raw_tn > 0u ? utf8_clamp_boundary(desc.title.chars, desc.title.length, raw_tn) : 0u;
        const uint32_t bn = raw_bn > 0u ? utf8_clamp_boundary(desc.body.chars, desc.body.length, raw_bn) : 0u;
        if (tn > 0u) std::memcpy(title_z, desc.title.chars, tn);
        if (bn > 0u) std::memcpy(body_z, desc.body.chars, bn);
        bool has_tag = false;
        if (desc.tag != 0u) {
            std::snprintf(tag_hint, sizeof(tag_hint), "string:x-canonical-private-synchronous:etch-%u", desc.tag);
            has_tag = true;
        }
        bool spawn_ok = false;
        int exec_pipe[2] = { -1, -1 };
        if (pipe2(exec_pipe, O_CLOEXEC) == 0) {
            const pid_t pid1 = fork();
            if (pid1 == 0) {
                close(exec_pipe[0]);
                const pid_t pid2 = fork();
                if (pid2 == 0) {
                    char* argv[10] = {};
                    int argc = 0;
                    argv[argc++] = const_cast<char*>("notify-send");
                    if (desc.silent) {
                        argv[argc++] = const_cast<char*>("-h");
                        argv[argc++] = const_cast<char*>("boolean:suppress-sound:true");
                    }
                    if (has_tag) {
                        argv[argc++] = const_cast<char*>("-h");
                        argv[argc++] = tag_hint;
                    }
                    argv[argc++] = const_cast<char*>("--");
                    argv[argc++] = tn > 0u ? title_z : const_cast<char*>("Notification");
                    argv[argc++] = bn > 0u ? body_z : const_cast<char*>("");
                    argv[argc] = nullptr;
                    execvp("notify-send", argv);
                    const int err = errno ? errno : ENOENT;
                    const ssize_t wr = write(exec_pipe[1], &err, sizeof(err));
                    (void)wr;
                    close(exec_pipe[1]);
                    _exit(127);
                }
                if (pid2 < 0) {
                    const int err = errno ? errno : EAGAIN;
                    const ssize_t wr = write(exec_pipe[1], &err, sizeof(err));
                    (void)wr;
                }
                close(exec_pipe[1]);
                _exit(pid2 < 0 ? 127 : 0);
            } else if (pid1 > 0) {
                close(exec_pipe[1]);
                int status = 0;
                pid_t waited = -1;
                do {
                    waited = waitpid(pid1, &status, 0);
                } while (waited < 0 && errno == EINTR);
                const int wait_errno = (waited < 0) ? errno : 0;
                int exec_err = 0;
                ssize_t nread = -1;
                do {
                    nread = read(exec_pipe[0], &exec_err, sizeof(exec_err));
                } while (nread < 0 && errno == EINTR);
                close(exec_pipe[0]);
                const bool child_ok = (waited == pid1 && WIFEXITED(status) && WEXITSTATUS(status) == 0) ||
                                      (waited < 0 && wait_errno == ECHILD);
                spawn_ok = child_ok && (nread == 0);
            } else {
                close(exec_pipe[0]);
                close(exec_pipe[1]);
            }
        }
        if (!spawn_ok) {
            if (!desc.silent) {
                (void)system_beep();
            }
            --target->desktop_notification_count;
            return false;
        }
        native_delivered = true;
#endif
        if (target->window && !desc.silent) {
            (void)SDL_FlashWindow(target->window, SDL_FLASH_BRIEFLY);
        }
        if (!desc.silent && !native_delivered) {
            (void)system_beep();
        }
    }
    return true;
}

uint32_t desktop_notification_count(const Context* ctx) noexcept {
    const Context* target = ctx ? ctx : current_context();
    return target ? target->desktop_notification_count : 0u;
}

void shutdown_native_os_integration(Context* ctx) noexcept {
    if (!ctx) return;
#if defined(_WIN32)
    if (ctx->win32_notify_hwnd) {
        if (ctx->win32_notify_untagged_added) {
            NOTIFYICONDATAW nid = {};
            nid.cbSize = sizeof(nid);
            nid.hWnd = static_cast<HWND>(ctx->win32_notify_hwnd);
            nid.uID = kWin32NotifyUntaggedId;
            (void)Shell_NotifyIconW(NIM_DELETE, &nid);
        }
        for (uint32_t i = 0u; i < ctx->win32_notify_tag_count; ++i) {
            NOTIFYICONDATAW nid = {};
            nid.cbSize = sizeof(nid);
            nid.hWnd = static_cast<HWND>(ctx->win32_notify_hwnd);
            nid.uID = ctx->win32_notify_tags[i].shell_id;
            (void)Shell_NotifyIconW(NIM_DELETE, &nid);
        }
        ctx->win32_notify_untagged_added = false;
        ctx->win32_notify_hwnd = nullptr;
    }
    std::free(ctx->win32_notify_tags);
    ctx->win32_notify_tags = nullptr;
    ctx->win32_notify_tag_count = 0u;
    ctx->win32_notify_tag_cap = 0u;
    win32_detach_native_menu(ctx, false);
    std::free(ctx->native_menu_id_map);
    ctx->native_menu_id_map = nullptr;
    ctx->native_menu_id_map_count = 0u;
    ctx->native_menu_id_map_cap = 0u;
#elif defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE
    macos_cleanup_native_menu(ctx);
#endif
    ctx->native_menu_item_count = 0u;
    ctx->native_menu_head = 0u;
    ctx->native_menu_count = 0u;
}

struct Tray {
    Context* ctx = nullptr;
    SDL_Tray* sdl_tray = nullptr;
    SDL_TrayMenu* sdl_menu = nullptr;
    SDL_Mutex* mutex = nullptr;
    struct EntryCookie { Tray* owner; uint32_t item_id; };
    EntryCookie* cookies = nullptr;
    uint32_t cookie_count = 0u;
    uint32_t clicked_ring[32] = {};
    uint32_t ring_head = 0u;
    uint32_t ring_count = 0u;
    uint32_t icon_w = 0u;
    uint32_t icon_h = 0u;
};

namespace {
void SDLCALL tray_entry_cb(void* userdata, SDL_TrayEntry* entry) {
    (void)entry;
    auto* cookie = static_cast<Tray::EntryCookie*>(userdata);
    if (!cookie || !cookie->owner) return;
    Tray* t = cookie->owner;
    if (t->mutex) SDL_LockMutex(t->mutex);
    if (t->ring_count < 32u) {
        t->clicked_ring[(t->ring_head + t->ring_count) % 32u] = cookie->item_id;
        ++t->ring_count;
    } else {
        t->clicked_ring[t->ring_head] = cookie->item_id;
        t->ring_head = (t->ring_head + 1u) % 32u;
    }
    if (t->mutex) SDL_UnlockMutex(t->mutex);
    if (t->ctx) wake_up(t->ctx);
}
constexpr uint32_t kMaxMenuTreeDepth = 16u;
constexpr uint32_t kMaxMenuTreeItems = 65534u;
uint32_t count_tray_tree_items(std::span<const TrayItemDesc> items, uint32_t depth) noexcept {
    if (depth > kMaxMenuTreeDepth) return kMaxMenuTreeItems + 1u;
    if (items.size() > kMaxMenuTreeItems) return kMaxMenuTreeItems + 1u;
    uint32_t n = static_cast<uint32_t>(items.size());
    for (const TrayItemDesc& it : items) {
        if (!it.submenu.empty()) {
            const uint32_t sub = count_tray_tree_items(it.submenu, depth + 1u);
            if (sub > kMaxMenuTreeItems - n) return kMaxMenuTreeItems + 1u;
            n += sub;
        }
    }
    return n;
}
void populate_tray_menu_recursive(
    Tray* tray, SDL_TrayMenu* menu, std::span<const TrayItemDesc> items,
    uint32_t* cookie_cursor, uint32_t depth) noexcept
{
    if (!tray || depth > 16u) return;
    for (const TrayItemDesc& it : items) {
        if (*cookie_cursor >= tray->cookie_count) break;
        const uint32_t ci = (*cookie_cursor)++;
        tray->cookies[ci] = { tray, it.id };
        if (!menu) {
            if (!it.submenu.empty()) {
                populate_tray_menu_recursive(tray, nullptr, it.submenu, cookie_cursor, depth + 1u);
            }
            continue;
        }
        if (it.separator) {
            SDL_InsertTrayEntryAt(menu, -1, nullptr, SDL_TRAYENTRY_BUTTON);
            continue;
        }
        char lbl[256] = {};
        const uint32_t raw_n = (it.label.chars && it.label.length > 0u) ? (it.label.length < 255u ? it.label.length : 255u) : 0u;
        const uint32_t n = raw_n > 0u ? utf8_clamp_boundary(it.label.chars, it.label.length, raw_n) : 0u;
        if (n > 0u) std::memcpy(lbl, it.label.chars, n);
        lbl[n] = '\0';
        if (!it.submenu.empty()) {
            SDL_TrayEntryFlags flags = SDL_TRAYENTRY_SUBMENU;
            if (it.disabled) flags |= SDL_TRAYENTRY_DISABLED;
            SDL_TrayEntry* entry = SDL_InsertTrayEntryAt(menu, -1, lbl, flags);
            SDL_TrayMenu* sub = entry ? SDL_CreateTraySubmenu(entry) : nullptr;
            populate_tray_menu_recursive(tray, sub, it.submenu, cookie_cursor, depth + 1u);
        } else {
            SDL_TrayEntryFlags flags = it.checkbox ? SDL_TRAYENTRY_CHECKBOX : SDL_TRAYENTRY_BUTTON;
            if (it.disabled) flags |= SDL_TRAYENTRY_DISABLED;
            if (it.checkbox && it.checked) flags |= SDL_TRAYENTRY_CHECKED;
            SDL_TrayEntry* entry = SDL_InsertTrayEntryAt(menu, -1, lbl, flags);
            if (entry && !it.disabled && it.id != 0u) {
                SDL_SetTrayEntryCallback(entry, tray_entry_cb, &tray->cookies[ci]);
            }
        }
    }
}
uint32_t count_menu_bar_items(std::span<const MenuBarItemDesc> items, uint32_t depth) noexcept {
    if (depth > kMaxMenuTreeDepth) return kMaxMenuTreeItems + 1u;
    if (items.size() > kMaxMenuTreeItems) return kMaxMenuTreeItems + 1u;
    uint32_t total = static_cast<uint32_t>(items.size());
    for (const MenuBarItemDesc& it : items) {
        if (!it.children.empty()) {
            const uint32_t sub = count_menu_bar_items(it.children, depth + 1u);
            if (sub > kMaxMenuTreeItems - total) return kMaxMenuTreeItems + 1u;
            total += sub;
        }
    }
    return total;
}
} // namespace

Tray* create_tray(Context* ctx, Str tooltip) noexcept {
    Context* target = ctx ? ctx : current_context();
    auto* t = static_cast<Tray*>(SDL_calloc(1u, sizeof(Tray)));
    if (!t) return nullptr;
    t->ctx = target;
    t->mutex = SDL_CreateMutex();
    if (!t->mutex) {
        SDL_free(t);
        return nullptr;
    }
    if ((!target || !target->headless) && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        char tip[256] = {};
        const uint32_t raw_n = (tooltip.chars && tooltip.length > 0u) ? (tooltip.length < 255u ? tooltip.length : 255u) : 0u;
        const uint32_t n = raw_n > 0u ? utf8_clamp_boundary(tooltip.chars, tooltip.length, raw_n) : 0u;
        if (n > 0u) std::memcpy(tip, tooltip.chars, n);
        tip[n] = '\0';
        t->sdl_tray = SDL_CreateTray(nullptr, n > 0u ? tip : nullptr);
        if (t->sdl_tray) {
            t->sdl_menu = SDL_CreateTrayMenu(t->sdl_tray);
        }
    }
    return t;
}

void destroy_tray(Tray* tray) noexcept {
    if (!tray) return;
    if (tray->sdl_tray) {
        SDL_DestroyTray(tray->sdl_tray);
        tray->sdl_tray = nullptr;
        tray->sdl_menu = nullptr;
    }
    SDL_free(tray->cookies);
    tray->cookies = nullptr;
    tray->cookie_count = 0u;
    if (tray->mutex) {
        SDL_DestroyMutex(tray->mutex);
        tray->mutex = nullptr;
    }
    SDL_free(tray);
}

bool tray_set_tooltip(Tray* tray, Str tooltip) noexcept {
    if (!tray) return false;
    if (tray->sdl_tray) {
        char tip[256] = {};
        const uint32_t raw_n = (tooltip.chars && tooltip.length > 0u) ? (tooltip.length < 255u ? tooltip.length : 255u) : 0u;
        const uint32_t n = raw_n > 0u ? utf8_clamp_boundary(tooltip.chars, tooltip.length, raw_n) : 0u;
        if (n > 0u) std::memcpy(tip, tooltip.chars, n);
        tip[n] = '\0';
        SDL_SetTrayTooltip(tray->sdl_tray, n > 0u ? tip : nullptr);
    }
    return true;
}

bool tray_set_icon_rgba(Tray* tray, const uint8_t* rgba_pixels, uint32_t width, uint32_t height) noexcept {
    if (!tray || !rgba_pixels || width == 0u || height == 0u || width > 512u || height > 512u) return false;
    tray->icon_w = width;
    tray->icon_h = height;
    if (tray->sdl_tray) {
        SDL_Surface* surf = SDL_CreateSurfaceFrom(
            static_cast<int>(width), static_cast<int>(height), SDL_PIXELFORMAT_RGBA32,
            const_cast<uint8_t*>(rgba_pixels), static_cast<int>(width * 4u));
        if (!surf) return false;
        SDL_SetTrayIcon(tray->sdl_tray, surf);
        SDL_DestroySurface(surf);
    }
    return true;
}

bool tray_set_menu(Tray* tray, std::span<const TrayItemDesc> items) noexcept {
    if (!tray) return false;
    const uint32_t total = count_tray_tree_items(items, 0u);
    if (total > kMaxMenuTreeItems) return false;
    if (tray->sdl_menu) {
        int existing_count = 0;
        const SDL_TrayEntry** existing = SDL_GetTrayEntries(tray->sdl_menu, &existing_count);
        if (existing && existing_count > 0) {
            for (int i = existing_count - 1; i >= 0; --i) {
                SDL_RemoveTrayEntry(const_cast<SDL_TrayEntry*>(existing[i]));
            }
        }
    }
    SDL_free(tray->cookies);
    tray->cookies = nullptr;
    tray->cookie_count = 0u;
    if (total == 0u) return true;
    tray->cookies = static_cast<Tray::EntryCookie*>(SDL_calloc(total, sizeof(Tray::EntryCookie)));
    if (!tray->cookies) return false;
    tray->cookie_count = total;
    uint32_t cursor = 0u;
    populate_tray_menu_recursive(tray, tray->sdl_menu, items, &cursor, 0u);
    return true;
}

uint32_t tray_poll_clicked_item(Tray* tray) noexcept {
    if (!tray) return 0u;
    uint32_t out = 0u;
    if (tray->mutex) SDL_LockMutex(tray->mutex);
    if (tray->ring_count > 0u) {
        out = tray->clicked_ring[tray->ring_head];
        tray->ring_head = (tray->ring_head + 1u) % 32u;
        --tray->ring_count;
    }
    if (tray->mutex) SDL_UnlockMutex(tray->mutex);
    return out;
}

bool set_native_menu_bar(Context* ctx, SDL_Window* window, std::span<const MenuBarItemDesc> menus) noexcept {
    Context* target = ctx ? ctx : current_context();
    if (!target) return false;
    const uint32_t total = count_menu_bar_items(menus, 0u);
    if (total > kMaxMenuTreeItems) return false;
#if defined(_WIN32)
    SDL_Window* target_win = window ? window : target->window;
    HWND hwnd = (!target->headless && target_win && SDL_WasInit(SDL_INIT_VIDEO) != 0u)
        ? static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(target_win), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr))
        : nullptr;
    if (menus.empty()) {
        if (window != nullptr && !target->headless) {
            if (hwnd != nullptr &&
                win32_menu_owner_get(hwnd) == target &&
                target->native_menu_hwnd == hwnd)
            {
                win32_detach_native_menu(target, true);
                target->native_menu_item_count = 0u;
                target->native_menu_head = 0u;
                target->native_menu_count = 0u;
            }
        } else {
            win32_detach_native_menu(target, true);
            target->native_menu_item_count = 0u;
            target->native_menu_head = 0u;
            target->native_menu_count = 0u;
        }
        return true;
    }
    if (hwnd) {
            Win32MenuIdMap next_map = {};
            bool build_ok = true;
            HMENU hmenu = build_win32_menu_recursive(&next_map, menus, true, 0u, &build_ok);
            if (!hmenu || !build_ok) {
                if (hmenu) DestroyMenu(hmenu);
                std::free(next_map.ids);
                return false;
            }
            Context* prev_owner = nullptr;
            if (!win32_menu_owner_set(hwnd, target, &prev_owner)) {
                DestroyMenu(hmenu);
                std::free(next_map.ids);
                return false;
            }
            if (!SetMenu(hwnd, hmenu)) {
                if (prev_owner) {
                    (void)win32_menu_owner_set(hwnd, prev_owner, nullptr);
                } else {
                    (void)win32_menu_owner_clear_if(hwnd, target);
                }
                DestroyMenu(hmenu);
                std::free(next_map.ids);
                return false;
            }
            if (!SetWindowSubclass(hwnd, win32_native_menu_subclass_proc, kWin32NativeMenuSubclassId, reinterpret_cast<DWORD_PTR>(target))) {
                SetMenu(hwnd, prev_owner ? static_cast<HMENU>(prev_owner->native_menu_handle) : nullptr);
                if (prev_owner) {
                    (void)win32_menu_owner_set(hwnd, prev_owner, nullptr);
                } else {
                    (void)win32_menu_owner_clear_if(hwnd, target);
                }
                DestroyMenu(hmenu);
                std::free(next_map.ids);
                return false;
            }
            if (target->native_menu_hwnd && target->native_menu_hwnd != hwnd) {
                win32_detach_native_menu(target, true);
            } else if (target->native_menu_handle) {
                DestroyMenu(static_cast<HMENU>(target->native_menu_handle));
                target->native_menu_handle = nullptr;
            }
            if (prev_owner && prev_owner != target) {
                prev_owner->native_menu_subclass_attached = false;
                prev_owner->native_menu_hwnd = nullptr;
                prev_owner->native_menu_id_map_count = 0u;
                prev_owner->native_menu_item_count = 0u;
                if (prev_owner->native_menu_handle) {
                    DestroyMenu(static_cast<HMENU>(prev_owner->native_menu_handle));
                    prev_owner->native_menu_handle = nullptr;
                }
            }
            std::free(target->native_menu_id_map);
            target->native_menu_id_map = next_map.ids;
            target->native_menu_id_map_count = next_map.count;
            target->native_menu_id_map_cap = next_map.cap;
            target->native_menu_handle = hmenu;
            target->native_menu_hwnd = hwnd;
            target->native_menu_subclass_attached = true;
            target->native_menu_item_count = total;
            target->native_menu_head = 0u;
            target->native_menu_count = 0u;
            DrawMenuBar(hwnd);
            return true;
    }
    if (window == nullptr || target->headless) {
        win32_detach_native_menu(target, true);
        target->native_menu_item_count = total;
        target->native_menu_head = 0u;
        target->native_menu_count = 0u;
    }
#elif defined(__APPLE__) && defined(__MACH__) && !TARGET_OS_IPHONE
    (void)window;
    if (menus.empty()) {
        macos_cleanup_native_menu(target);
        target->native_menu_item_count = 0u;
        target->native_menu_head = 0u;
        target->native_menu_count = 0u;
        return true;
    }
    if (!target->headless && SDL_WasInit(SDL_INIT_VIDEO) != 0u) {
        Class app_cls = objc_getClass("NSApplication");
        Class tgt_cls = ensure_macos_menu_target_class();
        if (app_cls && tgt_cls) {
            using GetClsFn = ::id (*)(Class, SEL);
            using AllocFn = ::id (*)(Class, SEL);
            using InitFn = ::id (*)(::id, SEL);
            using VoidFn = void (*)(::id, SEL);
            ::id app = reinterpret_cast<GetClsFn>(objc_msgSend)(app_cls, sel_registerName("sharedApplication"));
            ::id tgt = reinterpret_cast<AllocFn>(objc_msgSend)(tgt_cls, sel_registerName("alloc"));
            if (tgt) tgt = reinterpret_cast<InitFn>(objc_msgSend)(tgt, sel_registerName("init"));
            if (app && tgt) {
                objc_setAssociatedObject(tgt, &kMacOsNativeMenuCtxKey, reinterpret_cast<::id>(target), OBJC_ASSOCIATION_ASSIGN);
                if (::id main_menu = build_macos_menu_recursive(menus, str_lit("MainMenu"), tgt, 0u)) {
                    if (!macos_install_native_menu(target, app, main_menu, tgt)) {
                        objc_setAssociatedObject(tgt, &kMacOsNativeMenuCtxKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
                        reinterpret_cast<VoidFn>(objc_msgSend)(tgt, sel_registerName("release"));
                        reinterpret_cast<VoidFn>(objc_msgSend)(main_menu, sel_registerName("release"));
                        return false;
                    }
                } else {
                    objc_setAssociatedObject(tgt, &kMacOsNativeMenuCtxKey, nullptr, OBJC_ASSOCIATION_ASSIGN);
                    reinterpret_cast<VoidFn>(objc_msgSend)(tgt, sel_registerName("release"));
                    return false;
                }
            } else if (tgt) {
                reinterpret_cast<VoidFn>(objc_msgSend)(tgt, sel_registerName("release"));
            }
        }
    }
    target->native_menu_item_count = total;
    target->native_menu_head = 0u;
    target->native_menu_count = 0u;
#else
    (void)window;
    target->native_menu_item_count = 0u;
    return false;
#endif
    return true;
}

uint32_t poll_native_menu_item(Context* ctx) noexcept {
    Context* target = ctx ? ctx : current_context();
    if (!target || target->native_menu_count == 0u) return 0u;
    const uint32_t out = target->native_menu_ring[target->native_menu_head];
    target->native_menu_head = (target->native_menu_head + 1u) % 32u;
    --target->native_menu_count;
    return out;
}

namespace {
void c_bridge_window_refresh_trampoline(Context* ctx, SDL_Window* win, float dt_seconds, void* user_data) noexcept {
    (void)user_data;
    if (ctx && ctx->c_refresh_fn) {
        ctx->c_refresh_fn(reinterpret_cast<EtchContext*>(ctx), win, dt_seconds, ctx->c_refresh_user_data);
    }
}
} // namespace

void c_bridge_set_window_refresh(Context* ctx, EtchWindowRefreshFn fn, void* user_data) noexcept {
    if (!ctx) return;
    if (fn) {
        set_window_refresh_callback(ctx, c_bridge_window_refresh_trampoline, ctx);
        ctx->c_refresh_fn = fn;
        ctx->c_refresh_user_data = user_data;
    } else {
        set_window_refresh_callback(ctx, nullptr, nullptr);
    }
}
} // namespace etch

namespace etch {
#if defined(_WIN32)
bool map_imm_clauses(ImeNativeCapture& n, const uint8_t* attrs, const uint32_t* boundaries, uint32_t boundary_words) noexcept {
    n.clauses.clear();
    uint32_t u = 0, boundary = 1;
    for (uint32_t byte = 0; byte < n.utf8.count;) {
        const uint32_t next = utf8_next_boundary(n.utf8.data, n.utf8.count, byte);
        const uint8_t attr = attrs ? attrs[u] : ATTR_INPUT;
        const ImeClauseStyle style = attr == ATTR_TARGET_CONVERTED || attr == ATTR_TARGET_NOTCONVERTED
            ? ImeClauseStyle::Target : attr == ATTR_CONVERTED || attr == ATTR_FIXEDCONVERTED
            ? ImeClauseStyle::Converted : ImeClauseStyle::Input;
        bool split = false;
        while (boundaries && boundary + 1 < boundary_words && boundaries[boundary] <= u) {
            split |= boundaries[boundary++] == u;
        }
        if (!n.clauses.count || split || n.clauses.data[n.clauses.count - 1].style != style) {
            if (!n.clauses.push({byte, next, style})) return false;
        } else n.clauses.data[n.clauses.count - 1].byte_end = next;
        u += next - byte == 4 ? 2u : 1u;
        byte = next;
    }
    return true;
}
namespace {
constexpr UINT_PTR kImeSubclass = 0x4554494du;

void capture_imm_clauses(WindowUiState& ui, HIMC imc) noexcept {
    auto& n = ui.ime_native;
    n.owner = 0;
    n.clauses.clear();
    const LONG text_bytes = ImmGetCompositionStringW(imc, GCS_COMPSTR, nullptr, 0);
    if (text_bytes <= 0 || (text_bytes & 1)) return;
    const LONG attr_bytes = std::max<LONG>(0, ImmGetCompositionStringW(imc, GCS_COMPATTR, nullptr, 0));
    const LONG boundary_bytes = std::max<LONG>(0, ImmGetCompositionStringW(imc, GCS_COMPCLAUSE, nullptr, 0));
    if (!attr_bytes && !boundary_bytes) return;
    const uint32_t text_words = (uint32_t(text_bytes) + 3) / 4, boundary_words = uint32_t(boundary_bytes) / 4;
    auto& scratch = ui.ime_imm_scratch;
    if (!scratch.reserve(text_words + boundary_words + (uint32_t(attr_bytes) + 3) / 4)) return;
    auto* wide = reinterpret_cast<wchar_t*>(scratch.data);
    auto* boundaries = scratch.data + text_words;
    auto* attrs = reinterpret_cast<uint8_t*>(boundaries + boundary_words);
    if (ImmGetCompositionStringW(imc, GCS_COMPSTR, wide, DWORD(text_bytes)) != text_bytes) return;
    const LONG units = text_bytes / 2;
    const bool have_attrs = attr_bytes >= units &&
        ImmGetCompositionStringW(imc, GCS_COMPATTR, attrs, DWORD(attr_bytes)) == attr_bytes;
    const bool have_boundaries = boundary_words >= 2 && !(boundary_bytes & 3) &&
        ImmGetCompositionStringW(imc, GCS_COMPCLAUSE, boundaries, DWORD(boundary_bytes)) == boundary_bytes &&
        boundaries[0] == 0 && boundaries[boundary_words - 1] == uint32_t(units);
    if (!have_attrs && !have_boundaries) return;
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, units, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0 || !n.utf8.reserve(uint32_t(bytes))) return;
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, units, n.utf8.data, bytes, nullptr, nullptr);
    n.utf8.count = uint32_t(bytes);
    if (!map_imm_clauses(n, have_attrs ? attrs : nullptr, have_boundaries ? boundaries : nullptr, boundary_words)) return;
    n.owner = ui.focus_id;
}

LRESULT imm_document_request(WindowUiState& ui, WPARAM request, RECONVERTSTRING* out) noexcept {
    const auto doc = ime_document_view(ui);
    if (!doc.text.chars) return 0;
    if (request == IMR_CONFIRMRECONVERTSTRING) {
        if (!out || ui.ime_reconvert_owner != ui.focus_id || ui.ime_reconvert_origin != doc.document_byte_start ||
            doc.text.length > INT_MAX || out->dwVersion || out->dwSize < sizeof(*out) ||
            out->dwStrOffset < sizeof(*out) || out->dwStrOffset > out->dwSize || (out->dwStrOffset & 1) ||
            out->dwStrLen > (out->dwSize - out->dwStrOffset) / sizeof(wchar_t)) return 0;
        const auto* w = reinterpret_cast<const wchar_t*>(reinterpret_cast<const uint8_t*>(out) + out->dwStrOffset);
        // Confirm only against the same document. Edits between the two requests invalidate the proposal.
        const int wanted = doc.text.length ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, doc.text.chars,
            int(doc.text.length), nullptr, 0) : 0;
        if (wanted < 0 || uint32_t(wanted) != out->dwStrLen ||
            (out->dwCompStrOffset & 1) || out->dwCompStrOffset / 2 > out->dwStrLen ||
            out->dwCompStrLen > out->dwStrLen - out->dwCompStrOffset / 2) return 0;
        auto& scratch = ui.ime_imm_scratch;
        if (!scratch.reserve((uint32_t(wanted) + 1u) / 2u)) return 0;
        if (wanted && (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, doc.text.chars, int(doc.text.length),
            reinterpret_cast<wchar_t*>(scratch.data), wanted) != wanted ||
            std::memcmp(w, scratch.data, size_t(wanted) * sizeof(wchar_t)))) return 0;
        const uint32_t first = out->dwCompStrOffset / 2, last = first + out->dwCompStrLen;
        const uint32_t lo = ime_byte_from_utf16(doc.text, first), hi = ime_byte_from_utf16(doc.text, last);
        return ime_utf16_from_byte(doc.text, lo) == first && ime_utf16_from_byte(doc.text, hi) == last &&
            ime_reselect(ui, lo, hi);
    }
    const bool marked = request == IMR_DOCUMENTFEED && ui.ime_preedit.count && ui.ime_owner == ui.focus_id;
    const Str prefix = {doc.text.chars, doc.selection_start};
    const Str selected = marked ? Str{ui.ime_preedit.data, ui.ime_preedit.count}
        : Str{doc.text.chars + doc.selection_start, doc.selection_end - doc.selection_start};
    const Str suffix = {doc.text.chars + doc.selection_end, doc.text.length - doc.selection_end};
    const uint32_t before = ime_utf16_from_byte(prefix, prefix.length);
    const uint32_t comp = ime_utf16_from_byte(selected, selected.length);
    const uint64_t total = uint64_t(before) + comp + ime_utf16_from_byte(suffix, suffix.length);
    const uint64_t needed = sizeof(RECONVERTSTRING) + (total + 1u) * sizeof(wchar_t);
    if (needed > UINT32_MAX) return 0;
    if (!out) return LRESULT(needed);
    if (out->dwSize < needed || out->dwVersion) return 0;
    *out = {};
    out->dwSize = DWORD(needed); out->dwStrLen = DWORD(total); out->dwStrOffset = sizeof(*out);
    out->dwCompStrOffset = before * sizeof(wchar_t); out->dwCompStrLen = comp;
    out->dwTargetStrOffset = out->dwCompStrOffset; out->dwTargetStrLen = comp;
    if (marked) {
        for (const auto& run : std::span<const ImeClause>(ui.ime_runs.data, ui.ime_runs.count)) {
            if (run.style != ImeClauseStyle::Target) continue;
            const auto start = ime_utf16_from_byte(selected, run.byte_start);
            out->dwTargetStrOffset = (before + start) * sizeof(wchar_t);
            out->dwTargetStrLen = ime_utf16_from_byte(selected, run.byte_end) - start;
            break;
        }
    }
    auto* p = reinterpret_cast<wchar_t*>(out + 1);
    for (Str part : {prefix, selected, suffix}) {
        if (!part.length) continue;
        if (part.length > INT_MAX) return 0;
        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, part.chars, int(part.length),
            p, int(std::min<uint64_t>(total, INT_MAX)));
        if (!count) return 0;
        p += count;
    }
    *p = 0;
    if (request == IMR_RECONVERTSTRING) {
        ui.ime_reconvert_owner = ui.focus_id;
        ui.ime_reconvert_origin = doc.document_byte_start;
    }
    return LRESULT(needed);
}

LRESULT CALLBACK ime_window_proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    auto& ui = *reinterpret_cast<WindowUiState*>(ref);
    if (msg == WM_IME_REQUEST && (w == IMR_DOCUMENTFEED || w == IMR_RECONVERTSTRING || w == IMR_CONFIRMRECONVERTSTRING))
        return imm_document_request(ui, w, reinterpret_cast<RECONVERTSTRING*>(l));
    if (msg == WM_IME_COMPOSITION && (l & (GCS_COMPSTR | GCS_COMPATTR | GCS_COMPCLAUSE))) {
        auto& n = ui.ime_native;
        begin_ime_native_capture(ui);
        if (HIMC imc = ImmGetContext(hwnd)) {
            capture_imm_clauses(ui, imc);
            ImmReleaseContext(hwnd, imc);
        }
        if (!(l & GCS_COMPSTR)) refresh_ime_attributes(ui);
        n.begin_ns = SDL_GetTicksNS(); n.end_ns = UINT64_MAX;
        const LRESULT result = DefSubclassProc(hwnd, msg, w, l);
        n.end_ns = SDL_GetTicksNS();
        return result;
    }
    if (msg == WM_KILLFOCUS || msg == WM_NCDESTROY) {
        ui.ime_document.owner = ui.ime_native.owner = ui.ime_reconvert_owner = 0;
        ui.ime_history.clear();
        if (msg == WM_NCDESTROY) { RemoveWindowSubclass(hwnd, ime_window_proc, id); ui.ime_platform_client = nullptr; }
    }
    return DefSubclassProc(hwnd, msg, w, l);
}
}
void attach_ime_client(SDL_Window* window, WindowUiState& ui) noexcept {
    auto hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (hwnd && SetWindowSubclass(hwnd, ime_window_proc, kImeSubclass, reinterpret_cast<DWORD_PTR>(&ui)))
        ui.ime_platform_client = hwnd;
}
void detach_ime_client(WindowUiState& ui) noexcept {
    if (ui.ime_platform_client) RemoveWindowSubclass(static_cast<HWND>(ui.ime_platform_client), ime_window_proc, kImeSubclass);
    ui.ime_platform_client = nullptr;
    ui.ime_reconvert_owner = 0;
    ui.ime_native.owner = 0;
    ui.ime_history.clear();
}
#elif !defined(SDL_PLATFORM_MACOS)
void attach_ime_client(SDL_Window*, WindowUiState&) noexcept {}
void detach_ime_client(WindowUiState&) noexcept {}
#endif
}
