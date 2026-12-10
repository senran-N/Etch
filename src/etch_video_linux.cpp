#include "etch_internal.h"
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>

namespace etch {
namespace {
struct GstMedia {
    NativeVideoBridge bridge;
    GstElement* player;
    GstAppSink* sink;
    uint64_t next;
    bool positioned, exhausted;
    uint64_t duration;
};
void gst_media_close(void* user) {
    auto* v = static_cast<GstMedia*>(user);
    if (v->player) {
        gst_element_set_state(v->player, GST_STATE_NULL);
        gst_object_unref(v->player);
    }
    if (v->sink)
        gst_object_unref(v->sink);
    std::free(v);
}
void gst_media_reset(void* user, SDL_GPUDevice* device) {
    auto* v = static_cast<GstMedia*>(user);
    media_reset_bridge(v->bridge, device);
    v->positioned = false;
    v->exhausted = false;
}
uint64_t gst_media_duration(GstMedia* v) {
    if (!v->duration) {
        gint64 ns = 0;
        if (gst_element_query_duration(v->player, GST_FORMAT_TIME, &ns) && ns > 0)
            v->duration = (uint64_t(ns) + GST_MSECOND - 1u) / GST_MSECOND;
    }
    return v->duration ? v->duration : UINT64_MAX;
}
uint64_t gst_media_timing(void* user, bool* exhausted) {
    auto* v = static_cast<GstMedia*>(user);
    *exhausted = v->exhausted;
    return gst_media_duration(v);
}
SDL_GPUTexture* gst_media_frame(void* user, SDL_GPUDevice* dev, uint64_t gen, uint64_t pos, uint64_t* start,
                                uint64_t* end, uint32_t* width, uint32_t* height) {
    auto* v = static_cast<GstMedia*>(user);
    if (pos > uint64_t(INT64_MAX) / GST_MSECOND)
        return nullptr;
    const uint64_t requested = pos;
    const auto duration = gst_media_duration(v);
    if (duration != UINT64_MAX && pos >= duration)
        pos = duration - 1u;
    if (!v->positioned || pos < v->next || pos - v->next > 300u) {
        if (!gst_element_seek_simple(v->player, GST_FORMAT_TIME,
                                     GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
                                     gint64(pos * GST_MSECOND)))
            return nullptr;
        v->positioned = true;
        v->exhausted = false;
        v->next = pos;
    }
    for (;;) {
        GstSample* sample = gst_app_sink_try_pull_sample(v->sink, 0);
        if (!sample) {
            auto* bus = gst_element_get_bus(v->player);
            auto* error = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR);
            gst_object_unref(bus);
            if (error)
                gst_message_unref(error);
            else if (!gst_app_sink_is_eos(v->sink) ||
                     gst_element_get_state(v->player, nullptr, nullptr, 0) == GST_STATE_CHANGE_ASYNC)
                *end = requested + 10u;
            else
                v->exhausted = true;
            return nullptr;
        }
        GstBuffer* buf = gst_sample_get_buffer(sample);
        v->exhausted = false;
        GstCaps* caps = gst_sample_get_caps(sample);
        GstStructure* layout = gst_caps_get_structure(caps, 0);
        int w = 0, h = 0, n = 0, d = 1;
        const bool valid = gst_structure_get_int(layout, "width", &w) &&
                           gst_structure_get_int(layout, "height", &h) && w > 0 && h > 0 && w <= 8192 && h <= 8192;
        gst_structure_get_fraction(layout, "framerate", &n, &d);
        uint64_t ms = GST_BUFFER_PTS_IS_VALID(buf) ? GST_BUFFER_PTS(buf) / GST_MSECOND : v->next;
        uint64_t dt = GST_BUFFER_DURATION_IS_VALID(buf)
                          ? (GST_BUFFER_DURATION(buf) + GST_MSECOND - 1u) / GST_MSECOND
                          : (n > 0 && d > 0 ? uint64_t(d) * 1000u / n : 33u);
        v->next = ms + std::max<uint64_t>(dt, 1u);
        if (v->next <= pos) {
            gst_sample_unref(sample);
            continue;
        }
        SDL_GPUTexture* texture = nullptr;
        if (valid && v->bridge.desc.transfer == NativeVideoTransfer::GpuImport) {
            const auto* features = gst_caps_get_features(caps, 0);
            if (features && !gst_caps_features_is_any(features) &&
                gst_caps_features_contains(features, "memory:DMABuf"))
                texture = v->bridge.desc.import(v->bridge.desc.user_data, dev, gen,
                                                uint32_t(NativeVideoSample::GstSample), sample, 0, w, h);
        } else if (valid) {
            GstVideoInfo info;
            GstVideoFrame frame;
            if (gst_video_info_from_caps(&info, caps) && GST_VIDEO_INFO_FORMAT(&info) == GST_VIDEO_FORMAT_RGBA &&
                gst_video_frame_map(&frame, &info, buf, GST_MAP_READ)) {
                const int stride = GST_VIDEO_FRAME_PLANE_STRIDE(&frame, 0);
                if (stride >= w * 4)
                    texture = media_upload_rgba(v->bridge, GST_VIDEO_FRAME_PLANE_DATA(&frame, 0), w, h,
                                                uint32_t(stride));
                gst_video_frame_unmap(&frame);
            }
        }
        gst_sample_unref(sample);
        if (!texture)
            return nullptr;
        *width = uint32_t(w);
        *height = uint32_t(h);
        *start = std::min(pos, ms);
        *end = v->duration && v->next >= v->duration ? UINT64_MAX : v->next;
        return texture;
    }
}
} // namespace
VideoSurface* open_platform_video(Context* ctx, const NativeVideoDesc& desc) noexcept {
    if (!gst_init_check(nullptr, nullptr, nullptr))
        return nullptr;
    gchar* uri = gst_uri_is_valid(desc.source) ? g_strdup(desc.source) : gst_filename_to_uri(desc.source, nullptr);
    if (!uri)
        return nullptr;
    auto* v = static_cast<GstMedia*>(std::calloc(1, sizeof(GstMedia)));
    if (!v) {
        g_free(uri);
        return nullptr;
    }
    v->bridge.ctx = ctx;
    v->bridge.desc = desc;
    v->player = gst_element_factory_make("playbin", nullptr);
    v->sink = GST_APP_SINK(gst_element_factory_make("appsink", nullptr));
    if (v->sink)
        gst_object_ref_sink(v->sink);
    if (v->player && v->sink) {
        GstCaps* caps =
            gst_caps_from_string(desc.transfer == NativeVideoTransfer::GpuImport ? "video/x-raw(memory:DMABuf)"
                                                                                 : "video/x-raw,format=RGBA");
        gst_app_sink_set_caps(v->sink, caps);
        gst_caps_unref(caps);
        g_object_set(v->sink, "sync", FALSE, "max-buffers", 1u, "enable-last-sample", FALSE, "wait-on-eos", FALSE,
                     nullptr);
        g_object_set(v->player, "uri", uri, "video-sink", v->sink, "flags", 1u, nullptr);
    }
    g_free(uri);
    VideoSurface* s = nullptr;
    if (v->player && v->sink && gst_element_set_state(v->player, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE) {
        v->positioned = true;
        s = create_video_surface(ctx, {v, gst_media_frame, gst_media_reset, gst_media_close, gst_media_timing});
    }
    if (!s)
        gst_media_close(v);
    return s;
}
} // namespace etch
