#include "etch_internal.h"
#include <windows.h>
#include <d3d11.h>
#include <d3d10.h>
#include <d3d12.h>
#include <d3d11on12.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

namespace etch {
namespace {
struct WinVideo {
    NativeVideoBridge bridge;
    IMFSourceReader* reader;
    IMFSourceReader* audio_reader;
    IMFMediaBuffer* audio_buf;
    UINT32 audio_rate, audio_channels;
    IMFDXGIDeviceManager* manager;
    ID3D11Device* decoder_device;
    WCHAR* path;
    ID3D11On12Device2* on12;
    ID3D12CommandQueue* queue;
    ID3D12Fence* fence;
    uint64_t fence_value;
    IMFSample* borrowed_sample;
    ID3D11Texture2D* borrowed_texture;
    SDL_GPUTexture* imported;
    uint8_t* rgba;
    size_t rgba_capacity;
    uint64_t next, duration;
    uint32_t w, h, default_ms;
    LONG stride;
    bool read, mf, com, exhausted;
};
uint64_t win_media_timing(void* user, bool* exhausted) {
    const auto* v = static_cast<WinVideo*>(user);
    *exhausted = v->exhausted;
    return v->duration ? v->duration : UINT64_MAX;
}
template <class T> void win_media_release(T*& ptr) noexcept {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}
// Separate per-track demux cursor; never seeks or reconfigures the live video stream.
// Both cursors follow the caller's one media timeline; no platform player or independent clock.
void win_audio_unpin(WinVideo& v) {
    if (v.audio_buf) {
        v.audio_buf->Unlock();
        win_media_release(v.audio_buf);
    }
}
VideoPcmRead win_audio_pcm(void* user, int64_t seek, VideoPcm* out) {
    auto& v = *static_cast<WinVideo*>(user);
    win_audio_unpin(v);
    constexpr DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    if (!v.audio_reader) {
        if (FAILED(MFCreateSourceReaderFromURL(v.path, nullptr, &v.audio_reader)))
            return VideoPcmRead::Error;
        IMFMediaType* source = nullptr;
        const auto track = v.audio_reader->GetNativeMediaType(stream, 0, &source);
        win_media_release(source);
        if (track == MF_E_INVALIDSTREAMNUMBER || track == MF_E_NO_MORE_TYPES)
            return VideoPcmRead::NoTrack;
        IMFMediaType* requested = nullptr;
        bool ok = SUCCEEDED(track) &&
                  SUCCEEDED(v.audio_reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS),
                                                               FALSE)) &&
                  SUCCEEDED(v.audio_reader->SetStreamSelection(stream, TRUE)) &&
                  SUCCEEDED(MFCreateMediaType(&requested)) &&
                  SUCCEEDED(requested->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) &&
                  SUCCEEDED(requested->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float)) &&
                  SUCCEEDED(v.audio_reader->SetCurrentMediaType(stream, nullptr, requested));
        win_media_release(requested);
        if (!ok)
            return VideoPcmRead::Error;
    }
    if (seek >= 0) {
        if (uint64_t(seek) > uint64_t(INT64_MAX) / 10)
            return VideoPcmRead::Error;
        PROPVARIANT pos{};
        pos.vt = VT_I8;
        pos.hVal.QuadPart = seek * 10;
        if (FAILED(v.audio_reader->SetCurrentPosition(GUID_NULL, pos)))
            return VideoPcmRead::Error;
    }
    DWORD flags = 0;
    LONGLONG pts = 0;
    IMFSample* sample = nullptr;
    HRESULT hr = v.audio_reader->ReadSample(stream, 0, nullptr, &flags, &pts, &sample);
    if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR)) {
        win_media_release(sample);
        return VideoPcmRead::Error;
    }
    if (!sample)
        return (flags & MF_SOURCE_READERF_ENDOFSTREAM) ? VideoPcmRead::End : VideoPcmRead::Again;
    if (!v.audio_channels || (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) {
        IMFMediaType* type = nullptr;
        GUID fmt{};
        bool ok = SUCCEEDED(v.audio_reader->GetCurrentMediaType(stream, &type)) &&
                  SUCCEEDED(type->GetGUID(MF_MT_SUBTYPE, &fmt)) && fmt == MFAudioFormat_Float &&
                  SUCCEEDED(type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &v.audio_rate)) &&
                  SUCCEEDED(type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &v.audio_channels)) &&
                  v.audio_channels >= 1 && v.audio_channels <= 8;
        win_media_release(type);
        if (!ok) {
            win_media_release(sample);
            return VideoPcmRead::Error;
        }
    }
    IMFMediaBuffer* buf = nullptr;
    hr = sample->ConvertToContiguousBuffer(&buf);
    win_media_release(sample);
    BYTE* data = nullptr;
    DWORD size = 0;
    if (FAILED(hr) || FAILED(buf->Lock(&data, nullptr, &size))) {
        win_media_release(buf);
        return VideoPcmRead::Error;
    }
    v.audio_buf = buf;
    const uint32_t stride = uint32_t(sizeof(float)) * v.audio_channels;
    if (!size || size % stride)
        return VideoPcmRead::Error;
    *out = {reinterpret_cast<const float*>(data), uint64_t(std::max<LONGLONG>(0, pts)) / 10, size / stride,
            v.audio_channels, v.audio_rate};
    return VideoPcmRead::Data;
}
void win_media_release_reader(WinVideo* v) {
    win_media_release(v->reader);
    win_media_release(v->manager);
    win_media_release(v->decoder_device);
    win_media_release(v->on12);
    win_media_release(v->fence);
    win_media_release(v->queue);
    v->read = false;
    v->exhausted = false;
    v->next = 0;
}
void win_media_close(void* user) {
    auto* v = static_cast<WinVideo*>(user);
    win_audio_unpin(*v);
    win_media_release(v->audio_reader);
    win_media_release_reader(v);
    std::free(v->path);
    std::free(v->rgba);
    if (v->mf)
        MFShutdown();
    if (v->com)
        CoUninitialize();
    std::free(v);
}
void win_media_retire(WinVideo& v, SDL_GPUDevice* device) {
    if (!v.borrowed_texture)
        return;
    SDL_ReleaseGPUTexture(device, v.imported);
    v.imported = nullptr;
    ++v.fence_value;
    if (SUCCEEDED(v.queue->Signal(v.fence, v.fence_value)))
        v.on12->ReturnUnderlyingResource(v.borrowed_texture, 1, &v.fence_value, &v.fence);
    else
        v.on12->ReturnUnderlyingResource(v.borrowed_texture, 0, nullptr, nullptr);
    win_media_release(v.borrowed_texture);
    win_media_release(v.borrowed_sample);
}
void win_media_reset(void* user, SDL_GPUDevice* device) {
    auto* v = static_cast<WinVideo*>(user);
    win_media_retire(*v, device);
    media_reset_bridge(v->bridge, device);
    win_media_release_reader(v);
}
bool win_media_open_reader(WinVideo*, SDL_GPUDevice*);
SDL_GPUTexture* win_media_import(WinVideo& v, SDL_GPUDevice* device, IMFSample* sample, ID3D11Texture2D* texture) {
    ID3D12Resource* native = nullptr;
    if (FAILED(v.on12->UnwrapUnderlyingResource(texture, v.queue, IID_PPV_ARGS(&native))))
        return nullptr;
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
    info.width = v.w;
    info.height = v.h;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.props = SDL_CreateProperties();
    if (info.props && SDL_SetPointerProperty(info.props, "Etch.video.d3d12.import", native))
        v.imported = SDL_CreateGPUTexture(device, &info);
    SDL_DestroyProperties(info.props);
    native->Release();
    if (!v.imported) {
        v.on12->ReturnUnderlyingResource(texture, 0, nullptr, nullptr);
        return nullptr;
    }
    sample->AddRef();
    v.borrowed_sample = sample;
    texture->AddRef();
    v.borrowed_texture = texture;
    return v.imported;
}
bool win_media_format(WinVideo& v) {
    IMFMediaType* type = nullptr;
    if (FAILED(v.reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &type)))
        return false;
    UINT32 w = 0, h = 0, stride = 0, n = 0, d = 0;
    const bool ok =
        SUCCEEDED(MFGetAttributeSize(type, MF_MT_FRAME_SIZE, &w, &h)) && w && h && w <= 8192 && h <= 8192;
    v.w = w;
    v.h = h;
    if (FAILED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride))) {
        LONG calculated = 0;
        if (SUCCEEDED(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, w, &calculated)))
            stride = static_cast<UINT32>(calculated);
    }
    v.stride = static_cast<LONG>(stride);
    if (FAILED(MFGetAttributeRatio(type, MF_MT_FRAME_RATE, &n, &d)) || !n || !d)
        v.default_ms = 33u;
    else
        v.default_ms = static_cast<uint32_t>(std::max<uint64_t>(1u, uint64_t(d) * 1000u / n));
    type->Release();
    return ok;
}
SDL_GPUTexture* win_media_pixels(WinVideo& v, IMFSample* sample) {
    IMFMediaBuffer* buf = nullptr;
    if (FAILED(sample->ConvertToContiguousBuffer(&buf)))
        return nullptr;
    IMF2DBuffer* plane = nullptr;
    BYTE* data = nullptr;
    LONG stride = v.stride;
    DWORD size = 0;
    bool locked = SUCCEEDED(buf->QueryInterface(IID_PPV_ARGS(&plane))) && SUCCEEDED(plane->Lock2D(&data, &stride));
    if (!locked) {
        win_media_release(plane);
        locked = SUCCEEDED(buf->Lock(&data, nullptr, &size));
        if (locked && stride < 0 && uint64_t(-int64_t(stride)) * (v.h - 1u) < size)
            data += size_t(-int64_t(stride)) * (v.h - 1u);
    }
    SDL_GPUTexture* result = nullptr;
    const uint64_t pitch = stride < 0 ? uint64_t(-int64_t(stride)) : uint64_t(stride);
    if (locked && pitch >= size_t(v.w) * 4u && (plane || pitch * (v.h - 1u) + size_t(v.w) * 4u <= size)) {
        const size_t need = size_t(v.w) * v.h * 4u;
        if (need > v.rgba_capacity) {
            auto* new_bytes = static_cast<uint8_t*>(std::realloc(v.rgba, need));
            if (new_bytes) {
                v.rgba = new_bytes;
                v.rgba_capacity = need;
            }
        }
        if (need <= v.rgba_capacity) {
            for (uint32_t y = 0; y < v.h; ++y) {
                const auto* src = data + intptr_t(y) * stride;
                auto* dst = v.rgba + size_t(y) * v.w * 4u;
                for (uint32_t x = 0; x < v.w; ++x, src += 4, dst += 4) {
                    dst[0] = src[2];
                    dst[1] = src[1];
                    dst[2] = src[0];
                    dst[3] = 255;
                }
            }
            result = media_upload_rgba(v.bridge, v.rgba, v.w, v.h, v.w * 4u);
        }
    }
    if (locked) {
        if (plane)
            plane->Unlock2D();
        else
            buf->Unlock();
    }
    win_media_release(plane);
    buf->Release();
    return result;
}
SDL_GPUTexture* win_media_acquire(void* user, SDL_GPUDevice* device, uint64_t gen, uint64_t pos, uint64_t* start,
                                  uint64_t* end, uint32_t* w, uint32_t* h) {
    auto& v = *static_cast<WinVideo*>(user);
    if (!v.reader && !win_media_open_reader(&v, device)) {
        win_media_release_reader(&v);
        return nullptr;
    }
    win_media_retire(v, device);
    const uint64_t wanted = v.duration && pos >= v.duration ? v.duration - 1u : pos;
    if (wanted > uint64_t(INT64_MAX) / 10000u)
        return nullptr;
    if ((!v.read && wanted) || (v.read && (wanted < v.next || wanted - v.next > 300u))) {
        PROPVARIANT seek{};
        seek.vt = VT_I8;
        seek.hVal.QuadPart = static_cast<LONGLONG>(wanted * 10000u);
        if (FAILED(v.reader->SetCurrentPosition(GUID_NULL, seek)))
            return nullptr;
        v.exhausted = false;
    }
    for (;;) {
        DWORD flags = 0;
        LONGLONG stamp = 0, sample_duration = 0;
        IMFSample* sample = nullptr;
        const HRESULT hr = v.reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0,
                                                nullptr, &flags, &stamp, &sample);
        if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR) ||
            ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) && !win_media_format(v))) {
            win_media_release(sample);
            return nullptr;
        }
        if (!sample) {
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
                v.exhausted = true;
                return nullptr;
            }
            continue;
        }
        sample->GetSampleDuration(&sample_duration);
        const uint64_t ms = stamp > 0 ? uint64_t(stamp) / 10000u : 0;
        const uint64_t until =
            sample_duration > 0
                ? (uint64_t(std::max<LONGLONG>(0, stamp)) + uint64_t(sample_duration) + 9999u) / 10000u
                : ms + v.default_ms;
        v.read = true;
        v.exhausted = false;
        v.next = until;
        if (until <= wanted && (!v.duration || until < v.duration)) {
            sample->Release();
            continue;
        }
        SDL_GPUTexture* result = nullptr;
        if (v.bridge.desc.transfer == NativeVideoTransfer::CpuUpload)
            result = win_media_pixels(v, sample);
        else {
            IMFMediaBuffer* buffer = nullptr;
            IMFDXGIBuffer* dxgi = nullptr;
            ID3D11Texture2D* texture = nullptr;
            UINT subresource = 0;
            if (SUCCEEDED(sample->GetBufferByIndex(0, &buffer)) &&
                SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
                SUCCEEDED(dxgi->GetResource(IID_PPV_ARGS(&texture))) &&
                SUCCEEDED(dxgi->GetSubresourceIndex(&subresource))) {
                result = v.on12 ? win_media_import(v, device, sample, texture)
                                : v.bridge.desc.import(v.bridge.desc.user_data, device, gen,
                                                       uint32_t(NativeVideoSample::D3D11Texture), texture,
                                                       subresource, v.w, v.h);
            }
            win_media_release(texture);
            win_media_release(dxgi);
            win_media_release(buffer);
        }
        sample->Release();
        if (!result)
            return nullptr;
        *w = v.w;
        *h = v.h;
        *start = std::min(ms, wanted);
        *end = v.duration && until >= v.duration ? UINT64_MAX : until;
        return result;
    }
}
bool win_media_open_reader(WinVideo* v, SDL_GPUDevice* dev) {
    const auto& desc = v->bridge.desc;
    const bool builtin = desc.transfer == NativeVideoTransfer::GpuImport && !desc.import;
    IMFAttributes* attrs = nullptr;
    bool ok = v->mf && SUCCEEDED(MFCreateAttributes(&attrs, 4));
    if (ok)
        ok = SUCCEEDED(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE));
    if (ok && desc.transfer == NativeVideoTransfer::GpuImport) {
        UINT token = 0;
        if (builtin) {
            const SDL_PropertiesID props = SDL_GetGPUDeviceProperties(dev);
            auto* d12 =
                static_cast<ID3D12Device*>(SDL_GetPointerProperty(props, "Etch.video.d3d12.device", nullptr));
            auto* queue =
                static_cast<ID3D12CommandQueue*>(SDL_GetPointerProperty(props, "Etch.video.d3d12.queue", nullptr));
            if (!d12 || !queue) {
                SDL_SetError("Native D3D12 video needs SDL built with ETCH_SDL_VIDEO_IMPORT");
                ok = false;
            } else {
                IUnknown* queues[] = {queue};
                D3D12_FEATURE_DATA_D3D12_OPTIONS3 options{};
                ok =
                    SUCCEEDED(d12->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS3, &options, sizeof(options))) &&
                    options.CastingFullyTypedFormatSupported &&
                    SUCCEEDED(D3D11On12CreateDevice(
                        d12, D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                        queues, 1, 0, &v->decoder_device, nullptr, nullptr)) &&
                    SUCCEEDED(v->decoder_device->QueryInterface(IID_PPV_ARGS(&v->on12))) &&
                    SUCCEEDED(d12->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&v->fence)));
                if (ok) {
                    queue->AddRef();
                    v->queue = queue;
                }
            }
        } else {
            ok = SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                             D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                             nullptr, 0, D3D11_SDK_VERSION, &v->decoder_device, nullptr, nullptr));
        }
        ok = ok && SUCCEEDED(MFCreateDXGIDeviceManager(&token, &v->manager)) &&
             SUCCEEDED(v->manager->ResetDevice(v->decoder_device, token)) &&
             SUCCEEDED(attrs->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, v->manager)) &&
             SUCCEEDED(attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE));
        ID3D10Multithread* mt = nullptr;
        if (ok && SUCCEEDED(v->decoder_device->QueryInterface(IID_PPV_ARGS(&mt)))) {
            mt->SetMultithreadProtected(TRUE);
            mt->Release();
        }
    }
    if (ok)
        ok = SUCCEEDED(MFCreateSourceReaderFromURL(v->path, attrs, &v->reader));
    win_media_release(attrs);
    IMFMediaType* type = nullptr;
    if (ok)
        ok = SUCCEEDED(v->reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE)) &&
             SUCCEEDED(
                 v->reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), TRUE)) &&
             SUCCEEDED(MFCreateMediaType(&type)) &&
             SUCCEEDED(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video)) &&
             SUCCEEDED(type->SetGUID(MF_MT_SUBTYPE, builtin       ? MFVideoFormat_ARGB32
                                                    : desc.import ? MFVideoFormat_NV12
                                                                  : MFVideoFormat_RGB32)) &&
             SUCCEEDED(v->reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM),
                                                      nullptr, type)) &&
             win_media_format(*v);
    win_media_release(type);
    if (ok) {
        PROPVARIANT duration{};
        if (SUCCEEDED(v->reader->GetPresentationAttribute(static_cast<DWORD>(MF_SOURCE_READER_MEDIASOURCE),
                                                          MF_PD_DURATION, &duration)) &&
            duration.vt == VT_UI8)
            v->duration = (duration.uhVal.QuadPart + 9999u) / 10000u;
        PropVariantClear(&duration);
    }
    return ok;
}
} // namespace
VideoSurface* open_platform_video(Context* ctx, const NativeVideoDesc& desc) noexcept {
    auto* v = static_cast<WinVideo*>(std::calloc(1, sizeof(WinVideo)));
    if (!v)
        return nullptr;
    v->bridge.ctx = ctx;
    v->bridge.desc = desc;
    const int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, desc.source, -1, nullptr, 0);
    v->path = len ? static_cast<WCHAR*>(std::malloc(size_t(len) * sizeof(WCHAR))) : nullptr;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    v->com = SUCCEEDED(co);
    v->mf = (v->com || co == RPC_E_CHANGED_MODE) && SUCCEEDED(MFStartup(MF_VERSION));
    const bool ok = v->mf && v->path &&
                    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, desc.source, -1, v->path, len) &&
                    win_media_open_reader(v, gpu_device(ctx));
    VideoSurface* surface = ok ? create_video_surface(ctx, {v, win_media_acquire, win_media_reset, win_media_close,
                                                            win_media_timing, win_audio_pcm})
                               : nullptr;
    if (!surface)
        win_media_close(v);
    return surface;
}
} // namespace etch
