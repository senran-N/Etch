#include <algorithm>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <d3d12.h>
#include <dxgi1_4.h>
#endif
namespace media_checks {
constexpr uint8_t gif[] = {
    0x47, 0x49, 0x46, 0x38, 0x39, 0x61, 0x0c, 0x00, 0x08, 0x00, 0x81, 0x00, 0x00, 0xe7, 0xd9, 0xc6, 0x00, 0x00,
    0x00, 0xd5, 0x2c, 0x26, 0x00, 0x00, 0x00, 0x21, 0xff, 0x0b, 0x4e, 0x45, 0x54, 0x53, 0x43, 0x41, 0x50, 0x45,
    0x32, 0x2e, 0x30, 0x03, 0x01, 0x00, 0x00, 0x00, 0x21, 0xf9, 0x04, 0x05, 0x05, 0x00, 0x01, 0x00, 0x2c, 0x00,
    0x00, 0x00, 0x00, 0x0c, 0x00, 0x08, 0x00, 0x00, 0x08, 0x27, 0x00, 0x03, 0x08, 0x1c, 0x48, 0x70, 0x20, 0x80,
    0x83, 0x08, 0x13, 0x0a, 0x14, 0xc0, 0x30, 0x21, 0xc2, 0x85, 0x0d, 0x1d, 0x02, 0x80, 0x28, 0x40, 0xe2, 0xc4,
    0x00, 0x0c, 0x2b, 0x4a, 0x14, 0x68, 0xf1, 0x61, 0xc1, 0x8f, 0x01, 0x02, 0x02, 0x00, 0x21, 0xf9, 0x04, 0x09,
    0x0a, 0x00, 0x01, 0x00, 0x2c, 0x01, 0x00, 0x02, 0x00, 0x06, 0x00, 0x04, 0x00, 0x81, 0xe7, 0xd9, 0xc6, 0x00,
    0x00, 0x00, 0x15, 0x93, 0x4c, 0x00, 0x00, 0x00, 0x08, 0x10, 0x00, 0x01, 0x08, 0x14, 0x40, 0x50, 0x20, 0x00,
    0x82, 0x02, 0x0c, 0x22, 0x54, 0x48, 0x30, 0x20, 0x00, 0x21, 0xf9, 0x04, 0x05, 0x0f, 0x00, 0x01, 0x00, 0x2c,
    0x00, 0x00, 0x00, 0x00, 0x0c, 0x00, 0x08, 0x00, 0x81, 0xe7, 0xd9, 0xc6, 0x00, 0x00, 0x00, 0x36, 0x4b, 0xd1,
    0x00, 0x00, 0x00, 0x08, 0x28, 0x00, 0x03, 0x08, 0x1c, 0x48, 0x70, 0x20, 0x80, 0x83, 0x08, 0x13, 0x0a, 0x4c,
    0x78, 0x50, 0x80, 0x43, 0x00, 0x0b, 0x19, 0x3a, 0x14, 0x00, 0x31, 0x00, 0x43, 0x00, 0x13, 0x2b, 0x5e, 0xcc,
    0x18, 0xf1, 0xe2, 0xc1, 0x82, 0x20, 0x05, 0x06, 0x04, 0x00, 0x3b,
};
constexpr uint8_t webp[] = {
    0x52, 0x49, 0x46, 0x46, 0xd4, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50, 0x56, 0x50, 0x38, 0x58, 0x0a,
    0x00, 0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x00, 0x07, 0x00, 0x00, 0x41, 0x4e, 0x49, 0x4d,
    0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41, 0x4e, 0x4d, 0x46, 0x38, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x06, 0x00, 0x00, 0x32, 0x00, 0x00, 0x02,
    0x56, 0x50, 0x38, 0x4c, 0x20, 0x00, 0x00, 0x00, 0x2f, 0x0a, 0x80, 0x01, 0x10, 0x0a, 0x03, 0x0d, 0xc8,
    0x14, 0xd2, 0xbf, 0x8b, 0x42, 0xfc, 0x4f, 0xe0, 0xf6, 0xea, 0xf3, 0x9b, 0x18, 0xf7, 0x7f, 0x02, 0x22,
    0x73, 0x31, 0xa0, 0x3d, 0xf4, 0x22, 0x41, 0x4e, 0x4d, 0x46, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x06, 0x00, 0x00, 0x03, 0x00, 0x00, 0x64, 0x00, 0x00, 0x00, 0x56, 0x50, 0x38, 0x4c,
    0x1a, 0x00, 0x00, 0x00, 0x2f, 0x06, 0xc0, 0x00, 0x10, 0x06, 0xc2, 0x6c, 0x23, 0xff, 0xf7, 0xe8, 0xce,
    0xe8, 0x10, 0xb6, 0x57, 0x9c, 0x9f, 0xc9, 0xb8, 0xff, 0xe1, 0x56, 0xa8, 0x13, 0x41, 0x4e, 0x4d, 0x46,
    0x2e, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x01, 0x00, 0x00, 0x05, 0x00, 0x00, 0x03, 0x00, 0x00, 0x96,
    0x00, 0x00, 0x00, 0x56, 0x50, 0x38, 0x4c, 0x16, 0x00, 0x00, 0x00, 0x2f, 0x05, 0xc0, 0x00, 0x00, 0x0f,
    0x70, 0xb9, 0xec, 0x3f, 0x9d, 0x7f, 0xc1, 0x78, 0xfe, 0xe3, 0x01, 0xc5, 0x89, 0xe8, 0x7f, 0x00,
};
struct Pixel {
    uint8_t r, g, b;
};
inline Pixel paint(etch::Context* ctx, const etch::MediaFrame& f, uint32_t x, uint32_t y, const char* label) {
    using namespace etch;
    Pixel px{};
    if (!f.texture)
        return px;
    begin_frame(ctx, {.viewport_w = f.width, .viewport_h = f.height});
    begin_box({.width = Sizing::fixed(float(f.width)), .height = Sizing::fixed(float(f.height))});
    draw_image({.texture = f.texture, .rect = {0, 0, float(f.width), float(f.height)}});
    end_box();
    end_frame(ctx);
    ReadPixelsDesc rd{};
    rd.frame_width = f.width;
    rd.frame_height = f.height;
    rd.x = x;
    rd.y = y;
    rd.width = 1;
    rd.height = 1;
    rd.clear_color = Color::white();
    rd.user_data = &px;
    rd.receive = [](const uint8_t* rgba, uint32_t, uint32_t, uint32_t, void* out) noexcept {
        *static_cast<Pixel*>(out) = {rgba[0], rgba[1], rgba[2]};
        return true;
    };
    if (!render_headless_pixels(ctx, rd))
        return {};
    if (const char* dir = std::getenv("ETCH_MEDIA_CAPTURE_DIR")) {
        char name[1024];
        SDL_snprintf(name, sizeof(name), "%s/%s-%s.png", dir, SDL_GetGPUDeviceDriver(gpu_device(ctx)), label);
        if (!render_headless_png(ctx, f.width, f.height, name, Color::white()))
            return {};
    }
    return px;
}
inline bool close_color(Pixel v, Pixel target, int delta = 3) {
    return std::abs(int(v.r) - target.r) <= delta && std::abs(int(v.g) - target.g) <= delta &&
           std::abs(int(v.b) - target.b) <= delta;
}
inline bool animation(etch::Context* ctx, const uint8_t* bytes, size_t size, const char* fmt) {
    using namespace etch;
    AnimatedImage* a = load_animated_image_memory(ctx, bytes, size);
    if (!a)
        return false;
    bool ok = true;
    auto f0 = animated_image_frame(a, 0);
    char name[64];
    SDL_snprintf(name, sizeof(name), "%s-0", fmt);
    ok &= f0.width == 12 && f0.height == 8 && f0.next_ms == 50 &&
          close_color(paint(ctx, f0, 2, 3, name), {213, 44, 38});
    ok &= animated_image_frame(a, 49).texture == f0.texture;
    auto f1 = animated_image_frame(a, 50);
    ok &= f1.texture == f0.texture && f1.starts_ms == 50 && f1.next_ms == 150 &&
          close_color(paint(ctx, f1, 2, 3, "disposed"), {231, 217, 198});
    ok &= !animated_image_frame(a, 150, false).texture;
    auto f2 = animated_image_frame(a, 150);
    SDL_snprintf(name, sizeof(name), "%s-2", fmt);
    ok &= f2.texture == f0.texture && f2.next_ms == 300 && close_color(paint(ctx, f2, 8, 3, name), {54, 75, 209});
    ok &= animated_image_frame(a, 300).next_ms == 350;
    SystemPreferences prefs{};
    prefs.reduced_motion = true;
    set_system_preferences_override(ctx, &prefs);
    apply_system_preferences(ctx);
    auto reduced = animated_image_frame(a, 150);
    ok &= reduced.next_ms == UINT64_MAX && close_color(paint(ctx, reduced, 2, 3, "reduced"), {213, 44, 38});
    prefs.reduced_motion = false;
    set_system_preferences_override(ctx, &prefs);
    apply_system_preferences(ctx);
    ok &= recreate_gpu_device(ctx, nullptr);
    ok &= close_color(paint(ctx, animated_image_frame(a, 150), 8, 3, "restored"), {54, 75, 209});
    destroy_animated_image(a);
    if (!ok)
        std::printf("animation %s failed\n", fmt);
    return ok && !load_animated_image_memory(ctx, bytes, size / 2) &&
           !load_animated_image_memory(ctx, bytes, size, {.decoded_byte_budget = 16});
}
struct GpuProducer {
    unsigned calls, resets, closes;
    SDL_GPUTexture* tex;
};
inline SDL_GPUTexture* acquire(void* ud, SDL_GPUDevice* d, uint64_t, uint64_t t, uint64_t* start, uint64_t* end,
                               uint32_t* w, uint32_t* h) {
    auto& p = *static_cast<GpuProducer*>(ud);
    ++p.calls;
    if (!p.tex) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        info.width = info.height = 8;
        info.layer_count_or_depth = info.num_levels = 1;
        p.tex = SDL_CreateGPUTexture(d, &info);
    }
    auto* cmd = SDL_AcquireGPUCommandBuffer(d);
    if (!cmd || !p.tex)
        return nullptr;
    SDL_GPUColorTargetInfo target{};
    target.texture = p.tex;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    target.clear_color = t < 100 ? SDL_FColor{1, 0, 0, 1} : SDL_FColor{0, 0, 1, 1};
    auto* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
    SDL_EndGPURenderPass(pass);
    if (!SDL_SubmitGPUCommandBuffer(cmd))
        return nullptr;
    *w = *h = 8;
    *start = t < 100 ? 0u : 100u;
    *end = t < 100 ? 100u : UINT64_MAX;
    return p.tex;
}
inline etch::MediaFrame await_frame(etch::VideoSurface* movie, uint64_t position) {
    const uint64_t deadline = SDL_GetTicks() + 5000;
    for (;;) {
        auto frame = etch::video_surface_frame(movie, position);
        if (frame.texture || frame.next_ms == UINT64_MAX || SDL_GetTicks() >= deadline)
            return frame;
        SDL_Delay(static_cast<uint32_t>(std::min<uint64_t>(50, frame.next_ms - position)));
    }
}
#ifdef _WIN32
inline uint64_t resident_video_bytes(SDL_GPUDevice* device) {
    auto* native = static_cast<ID3D12Device*>(
        SDL_GetPointerProperty(SDL_GetGPUDeviceProperties(device), "Etch.video.d3d12.device", nullptr));
    if (!native)
        return 0;
    auto* dll = SDL_LoadObject("dxgi.dll");
    if (!dll)
        return 0;
    using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
    auto create_factory = reinterpret_cast<CreateFactory>(SDL_LoadFunction(dll, "CreateDXGIFactory1"));
    IDXGIFactory4* factory = nullptr;
    IDXGIAdapter3* adapter = nullptr;
    DXGI_QUERY_VIDEO_MEMORY_INFO local{}, nonlocal{};
    if (create_factory && SUCCEEDED(create_factory(IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->EnumAdapterByLuid(native->GetAdapterLuid(), IID_PPV_ARGS(&adapter)))) {
        adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &local);
        adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &nonlocal);
    }
    if (adapter)
        adapter->Release();
    if (factory)
        factory->Release();
    SDL_UnloadObject(dll);
    return local.CurrentUsage + nonlocal.CurrentUsage;
}
#endif
inline bool benchmark(etch::Context* ctx, const etch::NativeVideoDesc& desc) {
    using namespace etch;
    SDL_GPUTextureCreateInfo info{};
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    info.width = 1920;
    info.height = 1080;
    info.layer_count_or_depth = info.num_levels = 1;
    auto* dev = gpu_device(ctx);
    auto* dst = SDL_CreateGPUTexture(dev, &info);
    if (!dst)
        return false;
    RenderTargetDesc target{};
    target.texture = dst;
    target.width = 1920;
    target.height = 1080;
    target.sdl_texture_format = info.format;
    double samples[120], acquire_ms[120];
    auto* pixels = static_cast<uint8_t*>(std::calloc(1920u * 1080u, 4u));
    auto still = pixels ? create_texture_rgba(ctx, {.rgba_pixels = pixels, .width = 1920, .height = 1080})
                        : LoadedTexture{};
    std::free(pixels);
    bool ok = still.texture != nullptr;
    set_trace_enabled(ctx, true);
    VideoSurface* movie = nullptr;
#ifdef _WIN32
    uint64_t static_resident = 0;
#endif
    for (unsigned arm = 0; ok && arm < 2; ++arm) {
        if (arm)
            movie = open_native_video(ctx, desc);
        uint64_t peak = 0;
        trace_clear(ctx);
        unsigned n = 0;
        const uint64_t start = SDL_GetTicksNS();
        for (unsigned i = 0; i < 130; ++i) {
            const uint64_t due = start + uint64_t(i) * 1000000000u / 30u;
            const uint64_t now = SDL_GetTicksNS();
            if (due > now)
                SDL_DelayNS(due - now);
            const uint64_t t = SDL_GetTicksNS();
            const auto f =
                arm ? await_frame(movie, ((i % 60u) * 1000u + 29u) / 30u) : MediaFrame{still.texture, 1920, 1080};
            const double decode_ms = double(SDL_GetTicksNS() - t) / 1e6;
            if (!f.texture) {
                ok = false;
                break;
            }
            begin_frame(ctx, {.viewport_w = 1920, .viewport_h = 1080});
            begin_box({.width = Sizing::fixed(1920), .height = Sizing::fixed(1080)});
            draw_image({.texture = f.texture, .rect = {0, 0, 1920, 1080}});
            end_box();
            end_frame(ctx);
            FrameTraceSample trace{};
            if (!render_to_texture(ctx, target) || !trace_get_sample(ctx, trace_sample_count(ctx) - 1u, &trace) ||
                trace.prim_count == 0) {
                ok = false;
                break;
            }
            if (i >= 10) {
                samples[n] = (trace.gpu_upload_us + trace.gpu_submit_us) / 1000.;
                acquire_ms[n++] = decode_ms;
                peak = std::max(peak, trace.estimated_vram_bytes);
            }
        }
        if (n != 120) {
            ok = false;
            break;
        }
        std::sort(samples, samples + n);
        std::sort(acquire_ms, acquire_ms + n);
        if (arm && samples[113] > 2.0)
            ok = false;
        std::printf(
            "1080p %s: 120 frames; upload+submit p95 %.4f ms, source acquire p95 %.4f ms, Etch-tracked VRAM "
            "%llu bytes\n",
            arm ? "video" : "static", samples[113], acquire_ms[113], static_cast<unsigned long long>(peak));
#ifdef _WIN32
        SDL_WaitForGPUIdle(dev);
        const auto resident = resident_video_bytes(dev);
        if (!arm)
            static_resident = resident;
        else if (resident && static_resident) {
            const uint64_t extra = resident - std::min(resident, static_resident);
            std::printf("DXGI process residency: static %llu bytes, video %llu bytes, delta %llu bytes\n",
                        static_cast<unsigned long long>(static_resident),
                        static_cast<unsigned long long>(resident), static_cast<unsigned long long>(extra));
            if (extra > 3u * 1920u * 1080u * 4u)
                ok = false;
        }
#endif
    }
    SDL_WaitForGPUIdle(dev);
    destroy_video_surface(movie);
    destroy_texture(ctx, &still);
    SDL_ReleaseGPUTexture(dev, dst);
    return ok;
}

inline bool audio_lifecycle(etch::Context* ctx) {
    using namespace etch;
    if (SDL_WasInit(SDL_INIT_AUDIO) || !SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE))
        return false;
    struct PcmSource {
        unsigned reads;
        int64_t seek_us;
    } source{};
    VideoBackendVTable backend{};
    backend.user_data = &source;
    backend.acquire = [](void*, SDL_GPUDevice*, uint64_t, uint64_t, uint64_t*, uint64_t*, uint32_t*,
                         uint32_t*) -> SDL_GPUTexture* { return nullptr; };
    backend.pcm = [](void* user, int64_t seek_us, VideoPcm* packet) {
        auto& pcm = *static_cast<PcmSource*>(user);
        ++pcm.reads;
        if (seek_us < 0)
            return VideoPcmRead::Again;
        pcm.seek_us = seek_us;
        static constexpr float silence[800]{};
        *packet = {silence, uint64_t(seek_us), 800, 1, 8000};
        return VideoPcmRead::Data;
    };
    auto* video = create_video_surface(ctx, backend);
    VideoAudioControl control{0, 1.f, 1.f, true, false, false, 0};
    bool ok = video_surface_audio(video, control) == VideoAudioState::Active && SDL_WasInit(SDL_INIT_AUDIO);
    const unsigned reads = source.reads;
    video_surface_frame(video, 10, false);
    ok &= !SDL_WasInit(SDL_INIT_AUDIO);
    control.position_ms = 500;
    ok &= video_surface_audio(video, control) == VideoAudioState::Paused && source.reads == reads &&
          !SDL_WasInit(SDL_INIT_AUDIO);
    video_surface_frame(video, 510);
    control.position_ms = 510;
    ok &= video_surface_audio(video, control) == VideoAudioState::Active && source.seek_us == 510000;
    control.muted = true;
    ok &= video_surface_audio(video, control) == VideoAudioState::Paused && !SDL_WasInit(SDL_INIT_AUDIO);
    control.muted = false;
    control.position_ms = 520;
    ok &= video_surface_audio(video, control) == VideoAudioState::Active && source.seek_us == 520000;
    control.playing = false;
    ok &= video_surface_audio(video, control) == VideoAudioState::Paused && !SDL_WasInit(SDL_INIT_AUDIO);
    control.playing = true;
    ok &= video_surface_audio(video, control) == VideoAudioState::Active;
    SystemPreferences prefs{};
    prefs.reduced_motion = true;
    set_system_preferences_override(ctx, &prefs);
    apply_system_preferences(ctx);
    video_surface_frame(video, 520);
    ok &= !SDL_WasInit(SDL_INIT_AUDIO) && video_surface_audio(video, control) == VideoAudioState::Paused;
    prefs.reduced_motion = false;
    set_system_preferences_override(ctx, &prefs);
    apply_system_preferences(ctx);
    destroy_video_surface(video);
    SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);

    backend.pcm = [](void* user, int64_t, VideoPcm*) {
        ++static_cast<PcmSource*>(user)->reads;
        return VideoPcmRead::NoTrack;
    };
    video = create_video_surface(ctx, backend);
    ok &= video_surface_audio(video, control) == VideoAudioState::NoTrack;
    const unsigned probes = source.reads;
    video_surface_frame(video, 520, false);
    video_surface_frame(video, 520);
    ok &= video_surface_audio(video, control) == VideoAudioState::NoTrack && source.reads == probes;
    destroy_video_surface(video);
    if (!ok)
        std::printf("video audio lifecycle failed\n");
    return ok;
}

inline bool run() {
    using namespace etch;
    auto* ctx = create_context({.headless = true});
    if (!ctx)
        return false;
    SystemPreferences prefs{};
    set_system_preferences_override(ctx, &prefs);
    apply_system_preferences(ctx);
    bool ok = animation(ctx, gif, sizeof(gif), "gif");
    ok &= animation(ctx, webp, sizeof(webp), "webp");
    ok &= audio_lifecycle(ctx);
    auto* cc = reinterpret_cast<EtchContext*>(ctx);
    auto ad = etch_animated_image_desc_default();
    auto* ca = etch_load_animated_image_memory(cc, gif, sizeof(gif), &ad);
    ok &= ca && etch_animated_image_frame(ca, 150, true).next_ms == 300;
    etch_destroy_animated_image(ca);
    GpuProducer prod{};
    EtchVideoBackendVTable vt{sizeof(vt), &prod, acquire,
                              [](void* u, SDL_GPUDevice* d) {
                                  auto& p = *static_cast<GpuProducer*>(u);
                                  ++p.resets;
                                  if (p.tex)
                                      SDL_ReleaseGPUTexture(d, p.tex);
                                  p.tex = nullptr;
                              },
                              [](void* u) { ++static_cast<GpuProducer*>(u)->closes; }, nullptr};
    vt.struct_size = offsetof(EtchVideoBackendVTable, timing);
    vt.timing = [](void*, bool* exhausted) -> uint64_t {
        *exhausted = true;
        return 10;
    };
    auto* cv = etch_create_video_surface(cc, &vt);
    auto* v = reinterpret_cast<VideoSurface*>(cv);
    ok &= etch_video_surface_status(cv).duration_ms == UINT64_MAX &&
          etch_video_surface_status(cv).state == ETCH_VIDEO_FRAME_UNKNOWN;
    ok &= cv && !etch_video_surface_frame(cv, 0, false).texture && !prod.calls;
    ok &= etch_video_surface_status(cv).state == ETCH_VIDEO_FRAME_HIDDEN;
    auto first = video_surface_frame(v, 0);
    ok &= first.texture == prod.tex && close_color(paint(ctx, first, 4, 4, "producer-red"), {255, 0, 0});
    for (int i = 0; i < 120; ++i)
        ok &= etch_video_surface_frame(cv, 1, true).texture == first.texture;
    ok &= prod.calls == 1;
    auto last = video_surface_frame(v, 100);
    ok &= etch_video_surface_status(cv).state == ETCH_VIDEO_FRAME_READY;
    ok &= last.texture == prod.tex && close_color(paint(ctx, last, 4, 4, "producer-blue"), {0, 0, 255});
    ok &= recreate_gpu_device(ctx, nullptr) && prod.resets == 1 &&
          close_color(paint(ctx, video_surface_frame(v, 100), 4, 4, "producer-reset"), {0, 0, 255});
    etch_destroy_video_surface(cv);
    ok &= prod.resets == 2 && prod.closes == 1;
    bool exhausted = false;
    EtchVideoBackendVTable live{};
    live.struct_size = sizeof(live);
    live.user_data = &exhausted;
    live.acquire = [](void* user, SDL_GPUDevice*, uint64_t, uint64_t pos, uint64_t*, uint64_t*, uint32_t*,
                      uint32_t*) -> SDL_GPUTexture* {
        *static_cast<bool*>(user) = pos >= 100;
        return nullptr;
    };
    live.timing = [](void* user, bool* eos) -> uint64_t {
        *eos = *static_cast<bool*>(user);
        return UINT64_MAX;
    };
    auto* stream = etch_create_video_surface(cc, &live);
    EtchVideoAudioControl audio{sizeof(EtchVideoAudioControl), 0, 1.f, 1.f, true, false, false, 0};
    ok &= etch_video_surface_audio(stream, &audio) == ETCH_VIDEO_AUDIO_UNSUPPORTED;
    audio.muted = true;
    ok &= etch_video_surface_audio(stream, &audio) == ETCH_VIDEO_AUDIO_PAUSED;
    audio.volume = 1.2f;
    ok &= etch_video_surface_audio(stream, &audio) == ETCH_VIDEO_AUDIO_ERROR;
    audio.struct_size = 0;
    ok &= etch_video_surface_audio(stream, &audio) == ETCH_VIDEO_AUDIO_ERROR;
    etch_video_surface_frame(stream, 100, true);
    ok &= etch_video_surface_status(stream).duration_ms == UINT64_MAX &&
          etch_video_surface_status(stream).state == ETCH_VIDEO_FRAME_ENDED;
    etch_video_surface_frame(stream, 0, true);
    ok &= etch_video_surface_status(stream).state == ETCH_VIDEO_FRAME_UNKNOWN;
    etch_destroy_video_surface(stream);
    if (const char* file = std::getenv("ETCH_MEDIA_TEST_VIDEO")) {
        auto desc = etch_native_video_desc_default();
        desc.source = file;
        desc.transfer = std::getenv("ETCH_MEDIA_TEST_GPU_IMPORT") ? ETCH_VIDEO_GPU_IMPORT : ETCH_VIDEO_CPU_UPLOAD;
        if (std::getenv("ETCH_MEDIA_BENCH"))
            ok &= benchmark(ctx,
                            {.source = file,
                             .transfer = desc.transfer == ETCH_VIDEO_GPU_IMPORT ? NativeVideoTransfer::GpuImport
                                                                                : NativeVideoTransfer::CpuUpload});
        auto* movie = etch_open_native_video(cc, &desc);
        bool decoded = movie != nullptr;
        if (movie) {
            auto* movie_surface = reinterpret_cast<VideoSurface*>(movie);
            const auto a = await_frame(movie_surface, 0);
            const auto red = paint(ctx, a, a.width / 2, a.height / 2, "video-0s");
            const auto b = await_frame(movie_surface, 1000);
            const auto blue = paint(ctx, b, b.width / 2, b.height / 2, "video-1s");
            std::printf("Native video %ux%u, 0s=(%u,%u,%u) 1s=(%u,%u,%u)\n", a.width, a.height, red.r, red.g,
                        red.b, blue.r, blue.g, blue.b);
            decoded =
                a.width == 1920 && a.height == 1080 && red.r > 220 && red.b < 30 && blue.r < 30 && blue.b > 220;
            const auto timing = etch_video_surface_status(movie);
            const auto final_frame = await_frame(movie_surface, 1967);
            const auto last_status = video_surface_status(movie_surface);
            const auto at_end = await_frame(movie_surface, 2000);
            const auto ended = etch_video_surface_status(movie);
            etch_video_surface_frame(movie, 2000, false);
            const auto hidden = etch_video_surface_status(movie);
            const auto rewind = await_frame(movie_surface, 0);
            const auto rewound = etch_video_surface_status(movie);
            const auto rewound_color = paint(ctx, rewind, rewind.width / 2, rewind.height / 2, "video-rewind");
            std::printf(
                "Native timeline: duration %llu ms, last wake %llu, status %d/%d/%d (end/hidden/rewound)\n",
                static_cast<unsigned long long>(timing.duration_ms),
                static_cast<unsigned long long>(final_frame.next_ms), int(ended.state), int(hidden.state),
                int(rewound.state));
            decoded &= timing.duration_ms == 2000 && timing.state == ETCH_VIDEO_FRAME_READY &&
                       final_frame.texture && final_frame.next_ms == 2000 &&
                       last_status.state == VideoFrameState::Ready && at_end.texture &&
                       at_end.next_ms == UINT64_MAX && ended.state == ETCH_VIDEO_FRAME_ENDED &&
                       hidden.state == ETCH_VIDEO_FRAME_HIDDEN && hidden.duration_ms == 2000 &&
                       rewound.state == ETCH_VIDEO_FRAME_READY && rewound_color.r > 220 && rewound_color.b < 30;
            decoded = decoded && recreate_gpu_device(ctx, nullptr);
            if (decoded) {
                auto reset_frame = await_frame(movie_surface, 1000);
                auto reset_color =
                    paint(ctx, reset_frame, reset_frame.width / 2, reset_frame.height / 2, "video-reset");
                decoded = reset_color.b > 220 && reset_color.r < 30;
            }
            etch_destroy_video_surface(movie);
        }
        ok &= decoded;
    }
    std::printf("media %s: %s\n", SDL_GetGPUDeviceDriver(gpu_device(ctx)), ok ? "PASS" : "FAIL");
    if (!ok)
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
    destroy_context(ctx);
    return ok;
}

} // namespace media_checks
