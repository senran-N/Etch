#include "etch_internal.h"

namespace etch {
struct AnimatedImage {
    Context* ctx;
    AnimatedImage* next;
    uint8_t* pixels;
    uint64_t* ends;
    uint32_t width, height, count, plays, uploaded;
    LoadedTexture texture;
};

struct VideoAudioQueue {
    SDL_AudioStream* stream;
    uint64_t written_us, deferred_us;
    uint32_t channels, sample_rate, output;
    bool active, ended, failed, audio_init, primed;
    float rate, gain;
};
struct VideoSurface {
    VideoAudioQueue audio;
    Context* ctx;
    VideoSurface* next;
    VideoBackendVTable backend;
    MediaFrame frame;
    uint64_t position;
    bool used_device, hidden, no_audio_track;
};

namespace {
void close_audio_queue(VideoAudioQueue& a) noexcept;

uint32_t media_le(const uint8_t* p, unsigned bytes) noexcept {
    uint32_t v = 0;
    for (unsigned i = 0; i < bytes; ++i)
        v |= uint32_t(p[i]) << (8 * i);
    return v;
}

bool media_alloc(AnimatedImage& a, uint32_t w, uint32_t h, uint32_t count, size_t budget) noexcept {
    if (!count || !w || !h || w > 8192 || h > 8192)
        return false;
    const size_t stride = size_t(w) * h * 4u;
    if (count > budget / (stride + sizeof(uint64_t)))
        return false;
    a.width = w;
    a.height = h;
    a.count = count;
    a.ends = static_cast<uint64_t*>(std::malloc(size_t(count) * sizeof(*a.ends)));
    return a.ends != nullptr;
}

bool media_gif(AnimatedImage& a, const uint8_t* bytes, size_t size, size_t budget) noexcept {
    if (size < 14 || (std::memcmp(bytes, "GIF87a", 6) && std::memcmp(bytes, "GIF89a", 6)))
        return false;
    const uint32_t w = media_le(bytes + 6, 2), h = media_le(bytes + 8, 2);
    size_t i = 13;
    if (bytes[10] & 128)
        i += size_t(6) << (bytes[10] & 7);
    uint32_t count = 0;
    a.plays = 1;
    while (i < size && bytes[i] != 0x3b) {
        const uint8_t block = bytes[i++];
        if (block == 0x21) {
            if (i >= size)
                return false;
            const uint8_t ext = bytes[i++];
            if (ext == 0xff && size - i >= 16 && bytes[i] == 11 &&
                (!std::memcmp(bytes + i + 1, "NETSCAPE2.0", 11) ||
                 !std::memcmp(bytes + i + 1, "ANIMEXTS1.0", 11)) &&
                bytes[i + 12] == 3 && bytes[i + 13] == 1) {
                const uint32_t repeats = media_le(bytes + i + 14, 2);
                a.plays = repeats ? repeats + 1u : 0u;
            }
        } else if (block == 0x2c) {
            if (size - i < 9)
                return false;
            const uint32_t fw = media_le(bytes + i + 4, 2), fh = media_le(bytes + i + 6, 2);
            if (!fw || !fh || media_le(bytes + i, 2) + fw > w || media_le(bytes + i + 2, 2) + fh > h)
                return false;
            const uint8_t flags = bytes[i + 8];
            i += 9;
            if (flags & 128)
                i += size_t(6) << (flags & 7);
            if (i >= size)
                return false;
            ++i; // LZW minimum code size.
            ++count;
        } else
            return false;
        uint8_t n;
        do {
            if (i >= size)
                return false;
            n = bytes[i++];
            if (n > size - i)
                return false;
            i += n;
        } while (n);
    }
    if (i >= size || !media_alloc(a, w, h, count, budget) || size_t(w) * h * 4u * uint64_t(count) > INT32_MAX)
        return false;
    int x = 0, y = 0, z = 0, components = 0;
    int* delays = nullptr;
    a.pixels = stbi_load_gif_from_memory(bytes, static_cast<int>(size), &delays, &x, &y, &z, &components, 4);
    const bool ok = a.pixels && delays && x == int(w) && y == int(h) && z == int(count);
    if (ok) {
        uint64_t end = 0;
        for (uint32_t j = 0; j < count; ++j)
            a.ends[j] = end += delays[j] ? uint32_t(delays[j]) : 10u;
    }
    stbi_image_free(delays);
    return ok;
}

void media_blend(uint8_t* dst, const uint8_t* src) noexcept {
    const uint32_t sa = src[3], da = dst[3];
    if (sa == 0)
        return;
    if (sa == 255 || da == 0) {
        std::memcpy(dst, src, 4);
        return;
    }
    const uint32_t sw = sa * 255u, dw = da * (255u - sa), alpha = sw + dw;
    for (unsigned c = 0; c < 3; ++c)
        dst[c] = uint8_t((src[c] * sw + dst[c] * dw + alpha / 2) / alpha);
    dst[3] = uint8_t((alpha + 127) / 255);
}

bool media_webp(AnimatedImage& a, const uint8_t* b, size_t size, size_t budget) noexcept {
    if (size < 30 || std::memcmp(b, "RIFF", 4) || std::memcmp(b + 8, "WEBPVP8X", 8) ||
        media_le(b + 4, 4) != size - 8 || media_le(b + 16, 4) != 10 || !(b[20] & 2u))
        return false;
    const uint32_t w = 1u + media_le(b + 24, 3), h = 1u + media_le(b + 27, 3);
    uint32_t count = 0;
    bool header = false;
    uint8_t bg[4]{};
    for (size_t i = 30; i < size;) {
        if (size - i < 8)
            return false;
        const uint8_t* chunk = b + i;
        const size_t len = media_le(chunk + 4, 4);
        if (len > size - i - 8)
            return false;
        const size_t padded = len + (len & 1u);
        if (padded > size - i - 8)
            return false;
        i += 8 + padded;
        if (!std::memcmp(chunk, "ANIM", 4)) {
            if (header || len != 6)
                return false;
            header = true;
            bg[0] = chunk[10];
            bg[1] = chunk[9];
            bg[2] = chunk[8];
            bg[3] = chunk[11];
            a.plays = media_le(chunk + 12, 2);
        } else if (!std::memcmp(chunk, "ANMF", 4)) {
            if (!header || len < 24)
                return false;
            const uint8_t* f = chunk + 8;
            const uint32_t x = media_le(f, 3) * 2u, y = media_le(f + 3, 3) * 2u;
            const uint32_t fw = 1u + media_le(f + 6, 3), fh = 1u + media_le(f + 9, 3);
            if (x + fw > w || y + fh > h || (f[15] & 0xfcu))
                return false;
            ++count;
        }
    }
    if (!media_alloc(a, w, h, count, budget))
        return false;
    const size_t stride = size_t(w) * h * 4u;
    a.pixels = static_cast<uint8_t*>(std::malloc(stride * count));
    if (!a.pixels)
        return false;
    uint32_t frame = 0, dx = 0, dy = 0, dw = w, dh = h;
    bool dispose = true;
    uint64_t end = 0;
    for (size_t i = 30; i < size;) {
        const uint8_t* chunk = b + i;
        const size_t len = media_le(chunk + 4, 4);
        i += 8 + len + (len & 1u);
        if (std::memcmp(chunk, "ANMF", 4))
            continue;
        const uint8_t* f = chunk + 8;
        uint8_t* canvas = a.pixels + stride * frame;
        if (frame)
            std::memcpy(canvas, canvas - stride, stride);
        if (dispose) {
            for (uint32_t row = dy; row < dy + dh; ++row)
                for (uint32_t col = dx; col < dx + dw; ++col)
                    std::memcpy(canvas + (size_t(row) * w + col) * 4, bg, 4);
        }
        dx = media_le(f, 3) * 2u;
        dy = media_le(f + 3, 3) * 2u;
        dw = 1u + media_le(f + 6, 3);
        dh = 1u + media_le(f + 9, 3);
        const uint32_t delay = media_le(f + 12, 3);
        a.ends[frame++] = end += delay ? delay : 10u;
        dispose = (f[15] & 1u) != 0;
        const size_t packet_size = 12 + len - 16;
        uint8_t* packet = static_cast<uint8_t*>(std::malloc(packet_size));
        if (!packet)
            return false;
        std::memcpy(packet, "RIFF", 4);
        const uint32_t riff = uint32_t(packet_size - 8);
        for (unsigned j = 0; j < 4; ++j)
            packet[4 + j] = uint8_t(riff >> (j * 8));
        std::memcpy(packet + 8, "WEBP", 4);
        std::memcpy(packet + 12, f + 16, len - 16);
        simplewebp* decoder = nullptr;
        const bool loaded =
            simplewebp_load_from_memory(packet, packet_size, nullptr, &decoder) == SIMPLEWEBP_NO_ERROR;
        size_t iw = 0, ih = 0;
        if (loaded)
            simplewebp_get_dimensions(decoder, &iw, &ih);
        uint8_t* pixels =
            loaded && iw == dw && ih == dh ? static_cast<uint8_t*>(std::malloc(size_t(dw) * dh * 4u)) : nullptr;
        const bool ok = pixels && simplewebp_decode(decoder, pixels, nullptr) == SIMPLEWEBP_NO_ERROR;
        if (ok) {
            for (uint32_t row = 0; row < dh; ++row) {
                uint8_t* dst = canvas + (size_t(dy + row) * w + dx) * 4u;
                const uint8_t* src = pixels + size_t(row) * dw * 4u;
                if (f[15] & 2u)
                    std::memcpy(dst, src, size_t(dw) * 4u);
                else
                    for (uint32_t j = 0; j < dw; ++j)
                        media_blend(dst + 4u * j, src + 4u * j);
            }
        }
        std::free(pixels);
        if (decoder)
            simplewebp_unload(decoder);
        std::free(packet);
        if (!ok)
            return false;
    }
    return true;
}
} // namespace

AnimatedImage* load_animated_image_memory(Context* ctx, const void* data, size_t size,
                                          const AnimatedImageDesc& desc) noexcept {
    if (!ctx || !data || size < 6 || size > INT32_MAX)
        return nullptr;
    auto* a = static_cast<AnimatedImage*>(std::calloc(1, sizeof(AnimatedImage)));
    if (!a)
        return nullptr;
    const auto* bytes = static_cast<const uint8_t*>(data);
    const bool ok = bytes[0] == 'G' ? media_gif(*a, bytes, size, desc.decoded_byte_budget)
                                    : media_webp(*a, bytes, size, desc.decoded_byte_budget);
    if (!ok) {
        std::free(a->pixels);
        std::free(a->ends);
        std::free(a);
        return nullptr;
    }
    a->ctx = ctx;
    a->uploaded = UINT32_MAX;
    a->next = ctx->animated_images;
    ctx->animated_images = a;
    return a;
}

AnimatedImage* load_animated_image_file(Context* ctx, const char* path, const AnimatedImageDesc& desc) noexcept {
    if (!ctx || !path)
        return nullptr;
    size_t size = 0;
    void* raw = SDL_LoadFile(path, &size);
    auto* image = load_animated_image_memory(ctx, raw, size, desc);
    SDL_free(raw);
    return image;
}

MediaFrame animated_image_frame(AnimatedImage* a, uint64_t pos, bool visible) noexcept {
    if (!a || !visible)
        return {};
    const uint64_t duration = a->ends[a->count - 1];
    const bool frozen = a->ctx->reduced_motion;
    if (frozen)
        pos = 0;
    const bool finished = a->plays && pos / duration >= a->plays;
    const uint64_t local = finished ? duration - 1 : pos % duration;
    const uint32_t index = uint32_t(std::upper_bound(a->ends, a->ends + a->count, local) - a->ends);
    if (index != a->uploaded) {
        const auto* pixels = a->pixels + size_t(index) * a->width * a->height * 4u;
        if (!a->texture.texture) {
            a->texture =
                create_texture_rgba(a->ctx, {.rgba_pixels = pixels, .width = a->width, .height = a->height});
            if (!a->texture.texture)
                return {};
        } else if (!update_texture_rgba(a->ctx, a->texture.texture, a->width, a->height, pixels))
            return {};
        a->uploaded = index;
    }
    const uint64_t start = finished ? (a->plays - 1u) * duration : pos - local;
    const uint64_t next = a->ends[index];
    const bool last = a->plays && pos / duration + 1 == a->plays && index == a->count - 1;
    return {a->texture.texture, a->width, a->height, start + (index ? a->ends[index - 1] : 0),
            frozen || finished || last || a->count == 1 || next > UINT64_MAX - start ? UINT64_MAX : start + next};
}

void destroy_animated_image(AnimatedImage* a) noexcept {
    if (!a)
        return;
    auto** p = &a->ctx->animated_images;
    while (*p != a)
        p = &(*p)->next;
    *p = a->next;
    destroy_texture(a->ctx, &a->texture);
    std::free(a->pixels);
    std::free(a->ends);
    std::free(a);
}
VideoSurface* create_video_surface(Context* ctx, const VideoBackendVTable& backend) noexcept {
    if (!ctx || !backend.acquire)
        return nullptr;
    auto* s = static_cast<VideoSurface*>(std::calloc(1, sizeof(VideoSurface)));
    if (!s)
        return nullptr;
    s->ctx = ctx;
    s->backend = backend;
    s->used_device = ctx->device != nullptr;
    s->next = ctx->video_surfaces;
    ctx->video_surfaces = s;
    return s;
}
MediaFrame video_surface_frame(VideoSurface* s, uint64_t pos, bool visible) noexcept {
    if (!s)
        return {};
    s->hidden = !visible;
    if (s->hidden || s->ctx->reduced_motion) {
        close_audio_queue(s->audio);
        if (s->hidden)
            return {};
        pos = 0;
    }
    s->position = pos;
    if (!s->frame.texture || pos < s->frame.starts_ms ||
        (s->frame.next_ms != UINT64_MAX && pos >= s->frame.next_ms)) {
        SDL_GPUDevice* device = gpu_device(s->ctx);
        if (!device)
            return {};
        MediaFrame next{};
        s->used_device = true;
        next.texture = s->backend.acquire(s->backend.user_data, device, gpu_device_generation(s->ctx), pos,
                                          &next.starts_ms, &next.next_ms, &next.width, &next.height);
        if (!next.texture && next.next_ms != UINT64_MAX && next.next_ms > pos) {
            s->frame = {};
            return next;
        }
        if (!next.texture || !next.width || !next.height || next.starts_ms > pos ||
            (next.next_ms != UINT64_MAX && next.next_ms <= pos)) {
            s->frame = {};
            return {};
        }
        s->frame = next;
    }
    auto result = s->frame;
    if (s->ctx->reduced_motion)
        result.next_ms = UINT64_MAX;
    else if (result.next_ms == UINT64_MAX && s->backend.timing) {
        bool exhausted = false;
        const auto duration = s->backend.timing(s->backend.user_data, &exhausted);
        if (pos < duration)
            result.next_ms = duration;
    }
    return result;
}
VideoSurfaceStatus video_surface_status(const VideoSurface* s) noexcept {
    if (!s)
        return {};
    bool exhausted = false;
    const uint64_t duration = s->backend.timing ? s->backend.timing(s->backend.user_data, &exhausted) : UINT64_MAX;
    if (s->hidden)
        return {duration, VideoFrameState::Hidden};
    if (duration == UINT64_MAX ? exhausted : (s->frame.texture || exhausted) && s->position >= duration)
        return {duration, VideoFrameState::Ended};
    return {duration, s->frame.texture ? VideoFrameState::Ready : VideoFrameState::Unknown};
}
namespace {
void close_audio_queue(VideoAudioQueue& a) noexcept {
    if (a.stream)
        SDL_DestroyAudioStream(a.stream);
    if (a.audio_init)
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    a = {};
}
bool open_audio_queue(VideoAudioQueue& a, const VideoPcm& p, const VideoAudioControl& c) noexcept {
    const SDL_AudioSpec format{SDL_AUDIO_F32, int(p.channels), int(p.sample_rate)};
    if (!a.audio_init && !(a.audio_init = SDL_InitSubSystem(SDL_INIT_AUDIO)))
        return false;
    if (c.output_device) {
        a.stream = SDL_CreateAudioStream(&format, &format);
        if (!a.stream || !SDL_BindAudioStream(c.output_device, a.stream))
            return false;
    } else {
        a.stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, nullptr, nullptr);
        if (!a.stream || !SDL_ResumeAudioStreamDevice(a.stream))
            return false;
    }
    a.channels = p.channels;
    a.sample_rate = p.sample_rate;
    a.output = c.output_device;
    a.rate = a.gain = -1.f;
    return true;
}
} // namespace
VideoAudioState video_surface_audio(VideoSurface* s, const VideoAudioControl& c) noexcept {
    if (!s || !(c.rate >= 0.0625f && c.rate <= 16.f && c.volume >= 0.f && c.volume <= 1.f) ||
        c.position_ms > uint64_t(INT64_MAX) / 1000)
        return VideoAudioState::Error;
    auto& a = s->audio;
    if (!c.playing || c.muted || !c.volume || s->hidden || s->ctx->reduced_motion) {
        close_audio_queue(a);
        return VideoAudioState::Paused;
    }
    if (!s->backend.pcm)
        return VideoAudioState::Unsupported;
    if (s->no_audio_track)
        return VideoAudioState::NoTrack;
    if (a.failed && !c.discontinuity)
        return VideoAudioState::Error;
    const uint64_t now = c.position_ms * 1000;
    bool reset = c.discontinuity || !a.active || a.failed;
    if (a.stream && a.output != c.output_device) {
        close_audio_queue(a);
        reset = true;
    }
    if (a.deferred_us && !reset) {
        if (now + uint64_t(90000 * c.rate) < a.deferred_us)
            return VideoAudioState::Active;
        reset = true;
    }
    if (a.active && a.stream && !a.ended && !reset) {
        const auto bytes = SDL_GetAudioStreamQueued(a.stream);
        const uint64_t buffered =
            bytes > 0 ? uint64_t(bytes) * 1000000 / (sizeof(float) * a.channels * a.sample_rate) : 0;
        const uint64_t cursor = a.written_us > buffered ? a.written_us - buffered : 0;
        const uint64_t tolerance = uint64_t(100000 * c.rate) + 30000;
        if (cursor > now + tolerance || now > cursor + tolerance)
            reset = true;
    }
    if (reset) {
        if (a.failed)
            close_audio_queue(a); // discard incomplete device bindings before an explicit retry
        if (a.stream)
            SDL_ClearAudioStream(a.stream);
        a.written_us = now;
        a.deferred_us = 0;
        a.ended = a.failed = a.primed = false;
    }
    a.active = true;
    auto fail = [&]() {
        if (a.stream)
            SDL_ClearAudioStream(a.stream);
        a.failed = true;
        return VideoAudioState::Error;
    };
    auto configure = [&]() {
        if (c.rate != a.rate && !SDL_SetAudioStreamFrequencyRatio(a.stream, c.rate))
            return false;
        if (c.volume != a.gain && !SDL_SetAudioStreamGain(a.stream, c.volume))
            return false;
        a.rate = c.rate;
        a.gain = c.volume;
        return true;
    };
    if (a.stream && !configure())
        return fail();
    // Bound both queue lookahead and per-call decoder work. The host never decodes on the device thread.
    for (unsigned n = 0; !a.ended && n < 16 && a.written_us < now + uint64_t(90000 * c.rate); ++n) {
        VideoPcm p{};
        const auto result = s->backend.pcm(s->backend.user_data, reset ? int64_t(now) : -1, &p);
        reset = false;
        if (result == VideoPcmRead::Again)
            break;
        if (result == VideoPcmRead::NoTrack) {
            s->no_audio_track = true;
            return VideoAudioState::NoTrack;
        }
        if (result == VideoPcmRead::End) {
            a.ended = true;
            if (a.stream)
                SDL_FlushAudioStream(a.stream);
            break;
        }
        if (result != VideoPcmRead::Data || !p.data || !p.frames || p.frames > 65536 || !p.channels ||
            p.channels > 8 || p.sample_rate < 8000 || p.sample_rate > 192000)
            return fail();
        if (!a.stream) {
            if (!open_audio_queue(a, p, c) || !configure())
                return fail();
        }
        if (a.channels != p.channels || a.sample_rate != p.sample_rate)
            return fail();
        // No preroll before a seek. Preserve authored timeline offsets as silence instead of playing early.
        const uint64_t target = std::max(now, a.written_us);
        const auto skip = target > p.start_us
                              ? std::min<uint64_t>(p.frames, (target - p.start_us) * p.sample_rate / 1000000)
                              : 0;
        if (skip == p.frames)
            continue;
        if (p.start_us > target + 2000) {
            const uint64_t gap = (p.start_us - target) * p.sample_rate / 1000000;
            if (gap > p.sample_rate / 4u) {
                if (a.stream)
                    SDL_ClearAudioStream(a.stream);
                a.deferred_us = p.start_us;
                return VideoAudioState::Active;
            }
            const float zeros[256]{};
            for (uint64_t left = gap * p.channels; left;) {
                const unsigned count = unsigned(std::min<uint64_t>(left, 256));
                if (!SDL_PutAudioStreamData(a.stream, zeros, int(sizeof(float) * count)))
                    return fail();
                left -= count;
            }
        }
        const uint32_t count = p.frames - uint32_t(skip);
        if (!SDL_PutAudioStreamData(a.stream, p.data + skip * p.channels, int(count * p.channels * sizeof(float))))
            return fail();
        a.primed = true;
        a.written_us = p.start_us + uint64_t(p.frames) * 1000000 / p.sample_rate;
    }
    if (!a.primed && !a.ended)
        return VideoAudioState::Buffering;
    return a.ended && (!a.stream || SDL_GetAudioStreamQueued(a.stream) == 0) ? VideoAudioState::Ended
                                                                             : VideoAudioState::Active;
}
void destroy_video_surface(VideoSurface* s) noexcept {
    if (!s)
        return;
    auto** p = &s->ctx->video_surfaces;
    while (*p != s)
        p = &(*p)->next;
    *p = s->next;
    if (s->used_device && s->backend.reset_device) {
        SDL_WaitForGPUIdle(s->ctx->device);
        s->backend.reset_device(s->backend.user_data, s->ctx->device);
    }
    close_audio_queue(s->audio);
    if (s->backend.close)
        s->backend.close(s->backend.user_data);
    std::free(s);
}
void media_release_device(Context* ctx) noexcept {
    for (auto* a = ctx->animated_images; a; a = a->next) {
        destroy_texture(ctx, &a->texture);
        a->uploaded = UINT32_MAX;
    }
    for (auto* s = ctx->video_surfaces; s; s = s->next) {
        if (s->used_device && s->backend.reset_device)
            s->backend.reset_device(s->backend.user_data, ctx->device);
        s->used_device = false;
        s->frame = {};
    }
}

SDL_GPUTexture* media_upload_rgba(NativeVideoBridge& bridge, const void* pixels, uint32_t w, uint32_t h,
                                  uint32_t pitch) noexcept {
    if (bridge.upload.texture && (bridge.upload.width != w || bridge.upload.height != h))
        destroy_texture(bridge.ctx, &bridge.upload);
    if (!bridge.upload.texture) {
        bridge.upload = create_texture_rgba(
            bridge.ctx, {.rgba_pixels = pixels, .width = w, .height = h, .row_pitch_bytes = pitch});
    } else if (!update_texture_rgba(bridge.ctx, bridge.upload.texture, w, h, pixels, pitch))
        return nullptr;
    return bridge.upload.texture;
}
void media_reset_bridge(NativeVideoBridge& bridge, SDL_GPUDevice* device) noexcept {
    destroy_texture(bridge.ctx, &bridge.upload);
    if (bridge.desc.reset_device)
        bridge.desc.reset_device(bridge.desc.user_data, device);
}
bool native_video_available() noexcept {
#if defined(ETCH_ENABLE_NATIVE_VIDEO)
    return true;
#else
    return false;
#endif
}
VideoSurface* open_native_video(Context* ctx, const NativeVideoDesc& desc) noexcept {
    if (!ctx || !desc.source || !*desc.source)
        return nullptr;
    if (desc.transfer == NativeVideoTransfer::GpuImport) {
        if (bool(desc.import) != bool(desc.reset_device))
            return nullptr;
#ifndef _WIN32
        if (!desc.import)
            return nullptr;
#endif
    } else if (desc.transfer != NativeVideoTransfer::CpuUpload || desc.import || desc.reset_device)
        return nullptr;
#if defined(ETCH_ENABLE_NATIVE_VIDEO)
    return open_platform_video(ctx, desc);
#else
    return nullptr;
#endif
}

void media_destroy_all(Context* ctx) noexcept {
    while (ctx->animated_images)
        destroy_animated_image(ctx->animated_images);
    while (ctx->video_surfaces)
        destroy_video_surface(ctx->video_surfaces);
}
} // namespace etch
