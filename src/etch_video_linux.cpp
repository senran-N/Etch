#include "etch_internal.h"
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>

namespace etch {
namespace {
struct GstMedia {
    NativeVideoBridge bridge;
    GstElement* player;
    GstAppSink* sink;
    gchar* audio_uri; // owned; playbin clears its pending URI once playback starts
    GstElement* audio_player;
    GstElement* audio_convert;
    gint audio_linked, audio_discovered;
    GstAppSink* audio_sink;
    GstSample* audio_sample;
    GstMapInfo audio_map;
    int64_t audio_seek;
    bool audio_started;
    uint64_t next;
    bool positioned, exhausted;
    uint64_t duration;
};
void gst_audio_unpin(GstMedia& v) {
    if (v.audio_sample) {
        gst_buffer_unmap(gst_sample_get_buffer(v.audio_sample), &v.audio_map);
        gst_sample_unref(v.audio_sample);
        v.audio_sample = nullptr;
    }
}
// This is a decoder feeding an appsink, not a second playback device or clock.
// Reject compressed video at the demux boundary; only the existing video path decodes pictures.
gboolean gst_audio_autoplug(GstElement*, GstPad*, GstCaps* caps, gpointer) {
    if (!caps || gst_caps_is_empty(caps) || gst_caps_is_any(caps))
        return TRUE;
    const char* name = gst_structure_get_name(gst_caps_get_structure(caps, 0));
    if (!g_str_has_prefix(name, "video/") && !g_str_has_prefix(name, "image/"))
        return TRUE;
    // Container caps such as video/quicktime carry BOTH tracks; do not reject the demuxer itself.
    GList* demuxers = gst_element_factory_list_get_elements(GST_ELEMENT_FACTORY_TYPE_DEMUXER, GST_RANK_MARGINAL);
    GList* candidates = gst_element_factory_list_filter(demuxers, caps, GST_PAD_SINK, FALSE);
    const bool container = candidates != nullptr;
    gst_plugin_feature_list_free(candidates);
    gst_plugin_feature_list_free(demuxers);
    return container;
}
void gst_audio_pad(GstElement*, GstPad* pad, gpointer user) {
    auto& v = *static_cast<GstMedia*>(user);
    GstCaps* caps = gst_pad_get_current_caps(pad);
    if (!caps)
        caps = gst_pad_query_caps(pad, nullptr);
    if (caps && !gst_caps_is_empty(caps) && !gst_caps_is_any(caps) &&
        g_str_has_prefix(gst_structure_get_name(gst_caps_get_structure(caps, 0)), "audio/x-raw")) {
        GstPad* input = gst_element_get_static_pad(v.audio_convert, "sink");
        if (input && !gst_pad_is_linked(input) && gst_pad_link(pad, input) == GST_PAD_LINK_OK)
            g_atomic_int_set(&v.audio_linked, 1);
        if (input)
            gst_object_unref(input);
    }
    if (caps)
        gst_caps_unref(caps);
}
void gst_audio_pads_done(GstElement*, gpointer user) {
    g_atomic_int_set(&static_cast<GstMedia*>(user)->audio_discovered, 1);
}
bool gst_start_pcm(GstMedia& v) {
    auto* pipe = gst_pipeline_new(nullptr);
    auto* demux = gst_element_factory_make("uridecodebin", nullptr);
    auto* convert = gst_element_factory_make("audioconvert", nullptr);
    auto* sink = gst_element_factory_make("appsink", nullptr);
    if (!pipe || !demux || !convert || !sink || !v.audio_uri) {
        if (pipe)
            gst_object_unref(pipe);
        if (demux)
            gst_object_unref(demux);
        if (convert)
            gst_object_unref(convert);
        if (sink)
            gst_object_unref(sink);
        return false;
    }
    gst_bin_add_many(GST_BIN(pipe), demux, convert, sink, nullptr);
    v.audio_player = pipe;
    v.audio_convert = convert;
    v.audio_sink = GST_APP_SINK(sink); // borrowed children of pipe
    if (!gst_element_link(convert, sink))
        return false;
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
    auto* caps = gst_caps_from_string("audio/x-raw,format=F32LE,layout=interleaved");
#else
    auto* caps = gst_caps_from_string("audio/x-raw,format=F32BE,layout=interleaved");
#endif
    gst_app_sink_set_caps(v.audio_sink, caps);
    gst_caps_unref(caps);
    g_object_set(sink, "sync", FALSE, "max-buffers", 2u, "enable-last-sample", FALSE, "wait-on-eos", FALSE,
                 nullptr);
    g_object_set(demux, "uri", v.audio_uri, nullptr);
    g_signal_connect(demux, "autoplug-continue", G_CALLBACK(gst_audio_autoplug), &v);
    g_signal_connect(demux, "pad-added", G_CALLBACK(gst_audio_pad), &v);
    g_signal_connect(demux, "no-more-pads", G_CALLBACK(gst_audio_pads_done), &v);
    return gst_element_set_state(pipe, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE;
}
VideoPcmRead gst_audio_pcm(void* user, int64_t seek, VideoPcm* out) {
    auto& v = *static_cast<GstMedia*>(user);
    gst_audio_unpin(v);
    if (seek >= 0)
        v.audio_seek = seek;
    if (!v.audio_player && !gst_start_pcm(v))
        return VideoPcmRead::Error;
    if (g_atomic_int_get(&v.audio_discovered) && !g_atomic_int_get(&v.audio_linked))
        return VideoPcmRead::NoTrack;
    auto* bus = gst_element_get_bus(v.audio_player);
    auto* error = gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR);
    gst_object_unref(bus);
    if (error) {
        GError* why = nullptr;
        gst_message_parse_error(error, &why, nullptr);
        SDL_SetError("GStreamer audio: %s", why ? why->message : "unknown error");
        if (why)
            g_error_free(why);
        gst_message_unref(error);
        return VideoPcmRead::Error;
    }
    GstState state;
    const auto status = gst_element_get_state(v.audio_player, &state, nullptr, 0);
    if (status == GST_STATE_CHANGE_FAILURE)
        return VideoPcmRead::Error;
    if (status == GST_STATE_CHANGE_ASYNC && state < GST_STATE_PAUSED)
        return VideoPcmRead::Again;
    if (!g_atomic_int_get(&v.audio_linked))
        return VideoPcmRead::Again;
    if (v.audio_seek >= 0) {
        if (v.audio_seek > INT64_MAX / 1000)
            return VideoPcmRead::Error;
        if (v.audio_seek > 0 || v.audio_started) {
            if (!gst_element_seek_simple(v.audio_player, GST_FORMAT_TIME,
                                         GstSeekFlags(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
                                         v.audio_seek * 1000))
                return VideoPcmRead::Error;
        }
        v.audio_seek = -1;
        v.audio_started = true;
    }
    auto* sample = gst_app_sink_try_pull_sample(v.audio_sink, 0);
    if (!sample)
        return gst_app_sink_is_eos(v.audio_sink) ? VideoPcmRead::End : VideoPcmRead::Again;
    auto* buf = gst_sample_get_buffer(sample);
    auto* caps = gst_sample_get_caps(sample);
    int ch = 0, rate = 0;
    auto* st = caps ? gst_caps_get_structure(caps, 0) : nullptr;
    if (!st || !buf || !GST_BUFFER_PTS_IS_VALID(buf) || !gst_structure_get_int(st, "channels", &ch) || ch < 1 ||
        ch > 8 || !gst_structure_get_int(st, "rate", &rate) || rate < 8000 || rate > 192000 ||
        !gst_buffer_map(buf, &v.audio_map, GST_MAP_READ)) {
        gst_sample_unref(sample);
        return VideoPcmRead::Error;
    }
    v.audio_sample = sample;
    const size_t size = v.audio_map.size;
    if (!size || size % (sizeof(float) * ch) || size / (sizeof(float) * ch) > 65536)
        return VideoPcmRead::Error;
    *out = {reinterpret_cast<const float*>(v.audio_map.data), GST_BUFFER_PTS(buf) / 1000,
            uint32_t(size / (sizeof(float) * ch)), uint32_t(ch), uint32_t(rate)};
    return VideoPcmRead::Data;
}
void gst_media_close(void* user) {
    auto* v = static_cast<GstMedia*>(user);
    gst_audio_unpin(*v);
    g_free(v->audio_uri);
    if (v->audio_player) {
        gst_element_set_state(v->audio_player, GST_STATE_NULL);
        gst_object_unref(v->audio_player);
    }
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
    v->audio_uri = uri;
    VideoSurface* s = nullptr;
    if (v->player && v->sink && gst_element_set_state(v->player, GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE) {
        v->positioned = true;
        s = create_video_surface(
            ctx, {v, gst_media_frame, gst_media_reset, gst_media_close, gst_media_timing, gst_audio_pcm});
    }
    if (!s)
        gst_media_close(v);
    return s;
}
} // namespace etch
