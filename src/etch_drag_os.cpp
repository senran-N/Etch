#include "etch_internal.h"

#ifdef _WIN32
#include <shlobj.h>
#endif

namespace etch {
namespace {
#ifdef _WIN32
bool drive_letter(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

HGLOBAL windows_drag_medium(const OsDragOffer& offer, CLIPFORMAT& format) noexcept {
    size_t bytes = 0;
    if (offer.format == OsDragFormat::Files) {
        format = CF_HDROP;
        bytes = sizeof(DROPFILES) + sizeof(wchar_t);
        for (const char* path : offer.paths) {
            const bool absolute = (drive_letter(path[0]) && path[1] == ':' &&
                                   (path[2] == '\\' || path[2] == '/')) ||
                                  (path[0] == '\\' && path[1] == '\\' && path[2]);
            if (!absolute) return nullptr;
            const int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, nullptr, 0);
            if (units <= 1 || units > 32767 || size_t(units) > (SIZE_MAX - bytes) / sizeof(wchar_t))
                return nullptr;
            bytes += size_t(units) * sizeof(wchar_t);
        }
    } else if (offer.format == OsDragFormat::Text) {
        format = CF_UNICODETEXT;
        if (offer.text.length > INT_MAX) return nullptr;
        const int units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, offer.text.chars,
                                              int(offer.text.length), nullptr, 0);
        if (!units) return nullptr;
        bytes = (size_t(units) + 1) * sizeof(wchar_t);
    } else {
        format = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"PNG"));
        if (!format) return nullptr;
        bytes = offer.png.size();
    }
    HGLOBAL handle = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!handle) return nullptr;
    void* data = GlobalLock(handle);
    if (!data) { GlobalFree(handle); return nullptr; }
    if (offer.format == OsDragFormat::Files) {
        auto* drop = static_cast<DROPFILES*>(data);
        drop->pFiles = sizeof(DROPFILES);
        drop->fWide = TRUE;
        auto* out = reinterpret_cast<wchar_t*>(drop + 1);
        size_t remaining = (bytes - sizeof(DROPFILES)) / sizeof(wchar_t);
        for (const char* path : offer.paths) {
            const int capacity = remaining > INT_MAX ? INT_MAX : int(remaining);
            const int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, out, capacity);
            out += written;
            remaining -= size_t(written);
        }
    } else if (offer.format == OsDragFormat::Text) {
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, offer.text.chars, int(offer.text.length),
                            static_cast<wchar_t*>(data), int(bytes / sizeof(wchar_t) - 1));
    } else {
        std::memcpy(data, offer.png.data(), bytes);
    }
    GlobalUnlock(handle);
    return handle;
}

OsDragResult start_shell_drag(Context* ctx, const OsDragOffer& offer) noexcept {
    HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(ctx->active_window),
                                                         SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (!hwnd || !(GetKeyState(VK_LBUTTON) & 0x8000)) return OsDragResult::Unavailable;
    if (FAILED(OleInitialize(nullptr))) return OsDragResult::Failed;
    IDataObject* object = nullptr;
    OsDragResult result = OsDragResult::Failed;
    if (SUCCEEDED(SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(&object)))) {
        CLIPFORMAT format = 0;
        STGMEDIUM medium = {};
        medium.tymed = TYMED_HGLOBAL;
        medium.hGlobal = windows_drag_medium(offer, format);
        FORMATETC native = {format, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        if (medium.hGlobal) {
            if (SUCCEEDED(object->SetData(&native, &medium, TRUE))) {
                release_os_drag_pointer(ctx);
                DWORD effect = DROPEFFECT_NONE;
                const HRESULT hr = SHDoDragDrop(hwnd, object, nullptr, DROPEFFECT_COPY, &effect);
                if (hr == DRAGDROP_S_DROP) result = effect == DROPEFFECT_NONE ? OsDragResult::Cancelled : OsDragResult::Dropped;
                else if (hr == DRAGDROP_S_CANCEL) result = OsDragResult::Cancelled;
            } else {
                ReleaseStgMedium(&medium);
            }
        }
        object->Release();
    }
    OleUninitialize();
    return result;
}
#endif

OsDragResult start_native_drag(const OsDragOffer& offer) noexcept {
#if defined(_WIN32) || defined(SDL_PLATFORM_MACOS)
    Context* ctx = current_context();
    if (!ctx || ctx->headless || !ctx->active_window) return OsDragResult::Unavailable;
#ifdef _WIN32
    return start_shell_drag(ctx, offer);
#else
    return start_cocoa_drag(ctx, offer);
#endif
#else
    (void)offer;
    return OsDragResult::Unavailable;
#endif
}
}

OsDragResult start_os_drag_files(std::span<const char* const> paths) noexcept {
    if (paths.empty()) return OsDragResult::Failed;
    for (const char* path : paths)
        if (!path || !*path) return OsDragResult::Failed;
    return start_native_drag({.format=OsDragFormat::Files, .paths=paths});
}

OsDragResult start_os_drag_text(Str text) noexcept {
    if (!text.chars || !text.length || std::memchr(text.chars, 0, text.length)) return OsDragResult::Failed;
    return start_native_drag({.format=OsDragFormat::Text, .text=text});
}

OsDragResult start_os_drag_image(std::span<const uint8_t> png) noexcept {
    constexpr uint8_t signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (png.size() <= sizeof(signature) || std::memcmp(png.data(), signature, sizeof(signature)))
        return OsDragResult::Failed;
    return start_native_drag({.format=OsDragFormat::Png, .png=png});
}
}
