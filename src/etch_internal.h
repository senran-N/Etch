#pragma once
// Etch internal engine state, GPU/layout data structures, and cross-module declarations.

#include "etch/etch.h"
#include "etch_testing.h"
#include "etch_c_internal.h"

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>

#if defined(_MSC_VER)
#    pragma warning(push, 0)
#elif defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wall"
#    pragma clang diagnostic ignored "-Wextra"
#    pragma clang diagnostic ignored "-Wpedantic"
#elif defined(__GNUC__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wall"
#    pragma GCC diagnostic ignored "-Wextra"
#    pragma GCC diagnostic ignored "-Wpedantic"
#    pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#    pragma GCC diagnostic ignored "-Wunused-value"
#endif

#include "etch_shaders_extern.h"
#include "stb_truetype.h"
#include "stb_image_write.h"

#ifndef STBI_NO_STDIO
#    define STBI_NO_STDIO
#endif
#ifndef STBI_NO_FAILURE_STRINGS
#    define STBI_NO_FAILURE_STRINGS
#endif
#ifndef STBI_NO_HDR
#    define STBI_NO_HDR
#endif
#ifndef STBI_NO_LINEAR
#    define STBI_NO_LINEAR
#endif
#ifndef STBI_ONLY_JPEG
#    define STBI_ONLY_JPEG
#endif
#ifndef STBI_ONLY_GIF
#    define STBI_ONLY_GIF
#endif
#ifndef STBI_ONLY_TGA
#    define STBI_ONLY_TGA
#endif
#include "stb_image.h"

#ifndef SIMPLEWEBP_DISABLE_STDIO
#    define SIMPLEWEBP_DISABLE_STDIO
#endif
#include "simplewebp.h"
#include "etch_svg_bridge.h"

#if defined(_MSC_VER)
#    pragma warning(pop)
#elif defined(__clang__)
#    pragma clang diagnostic pop
#elif defined(__GNUC__)
#    pragma GCC diagnostic pop
#endif

#include <hb.h>
#include <hb-ot.h>

#if defined(_WIN32)
#    ifndef WIN32_LEAN_AND_MEAN
#        define WIN32_LEAN_AND_MEAN
#    endif
#    ifndef NOMINMAX
#        define NOMINMAX
#    endif
#    include <windows.h>
#    include <shellapi.h>
#    include <dwrite.h>
#    include <malloc.h>
#else
#    include <dlfcn.h>
#    include <fcntl.h>
#    include <sys/mman.h>
#    include <sys/stat.h>
#    include <unistd.h>
#    if defined(__APPLE__) && defined(__MACH__)
#        include <TargetConditionals.h>
#        include <objc/message.h>
#        include <objc/runtime.h>
#    endif
#endif

#if defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#    define ETCH_MOBILE_PLATFORM 1
#else
#    define ETCH_MOBILE_PLATFORM 0
#endif

extern "C" {
typedef struct EtchContext EtchContext;
typedef float (*EtchCVirtualItemHeightFn)(uint32_t index, void* user_data);
typedef void (*EtchCWindowRefreshFn)(EtchContext* ctx, struct SDL_Window* window, float dt_seconds, void* user_data);
typedef void (*EtchCGpuResetFn)(EtchContext* ctx, uint64_t device_generation, void* user_data);
}

namespace etch {

struct JsonWriter {
    char* buf = nullptr;
    uint32_t cap = 0u;
    uint32_t total = 0u;

    void append_raw(const char* src, uint32_t len) noexcept {
        if (buf && cap > 1u && total < cap - 1u) {
            const uint32_t avail = (cap - 1u) - total;
            const uint32_t copy_n = (len < avail) ? len : avail;
            if (copy_n > 0u) std::memcpy(buf + total, src, copy_n);
        }
        total += len;
    }

    void append_char(char ch) noexcept {
        append_raw(&ch, 1u);
    }

    void append_cstr(const char* src) noexcept {
        append_raw(src, static_cast<uint32_t>(std::strlen(src)));
    }

    void append_u32(uint32_t v) noexcept {
        char tmp[16];
        const int n = std::snprintf(tmp, sizeof(tmp), "%u", v);
        if (n > 0) append_raw(tmp, static_cast<uint32_t>(n));
    }

    void append_float(float v, const char* fmt) noexcept {
        const double d = std::isfinite(v) ? static_cast<double>(v) : 0.0;
        char tmp[32];
        const int n = std::snprintf(tmp, sizeof(tmp), fmt, d);
        if (n > 0) {
            const uint32_t clamped = static_cast<uint32_t>(
                static_cast<size_t>(n) < sizeof(tmp) ? static_cast<size_t>(n) : (sizeof(tmp) - 1u));
            append_raw(tmp, clamped);
        }
    }

    void append_escaped(Str s) noexcept {
        append_char('"');
        if (s.chars && s.length > 0u) {
            for (uint32_t i = 0u; i < s.length; ++i) {
                const unsigned char ch = static_cast<unsigned char>(s.chars[i]);
                switch (ch) {
                    case '"':  append_raw("\\\"", 2u); break;
                    case '\\': append_raw("\\\\", 2u); break;
                    case '\b': append_raw("\\b", 2u); break;
                    case '\f': append_raw("\\f", 2u); break;
                    case '\n': append_raw("\\n", 2u); break;
                    case '\r': append_raw("\\r", 2u); break;
                    case '\t': append_raw("\\t", 2u); break;
                    default:
                        if (ch < 0x20u) {
                            char esc[7];
                            std::snprintf(esc, sizeof(esc), "\\u%04X", static_cast<unsigned int>(ch));
                            append_raw(esc, 6u);
                        } else {
                            const char out_c = static_cast<char>(ch);
                            append_raw(&out_c, 1u);
                        }
                        break;
                }
            }
        }
        append_char('"');
    }

    void finish() noexcept {
        if (buf && cap > 0u) {
            const uint32_t term = (total < cap - 1u) ? total : (cap - 1u);
            buf[term] = '\0';
        }
    }
};

// ============================================================================
// Layout Engine, Hitbox Tree & Subtree Cache Data Structures
// ============================================================================

inline constexpr uint32_t kLayoutInvalidNode = UINT32_MAX;
inline constexpr float kLayoutMaxFloat = 1.0e20f;
inline constexpr float kLayoutEpsilon = 0.01f;
inline constexpr float kLayoutViewportInset = 6.0f;
inline constexpr float layout_viewport_inset_y(float height) noexcept {
    const float quarter_height = height * 0.25f;
    return quarter_height < kLayoutViewportInset ? quarter_height : kLayoutViewportInset;
}
inline constexpr uint32_t kLayoutTextCacheEntries = 16384u;
inline constexpr uint32_t kLayoutTextCacheWords = 131072u;
inline constexpr uint32_t kGeometryIndexMinHitboxes = 64u;
inline constexpr uint32_t kLayoutBoundsIndexMinScopes = 64u;
inline constexpr uint32_t kLayoutBoundsIndexScanBudget = 8192u;
inline constexpr uint32_t kLayoutInlineZBucket = 64u;

template <typename T>
struct PodBuf {
    T* data = nullptr;
    uint32_t count = 0;
    uint32_t cap = 0;

    void clear() noexcept { count = 0; }

    void destroy() noexcept {
        std::free(data);
        data = nullptr;
        count = 0;
        cap = 0;
    }

    bool reserve(uint32_t needed, uint32_t initial = 64u) noexcept {
        if (needed <= cap) return true;
        uint32_t next = cap ? cap : initial;
        while (next < needed) {
            if (next > UINT32_MAX / 2u) { next = needed; break; }
            next *= 2u;
        }
        auto* p = static_cast<T*>(std::realloc(data, size_t(next) * sizeof(T)));
        if (!p) return false;
        data = p;
        cap = next;
        return true;
    }

    T* push_uninit() noexcept {
        if (count >= cap && !reserve(count + 1u)) return nullptr;
        return &data[count++];
    }

    bool push(const T& v) noexcept {
        T* slot = push_uninit();
        if (!slot) return false;
        *slot = v;
        return true;
    }
};

struct LayoutGridTrack {
    SizingKind kind = SizingKind::Grow;
    float value = 1.0f;
    float min_px = 0.0f;
    float max_px = 0.0f;
};

struct LayoutTextConfig {
    Color text_color = {};
    float font_size_px = 16.0f;
    float letter_spacing = 0.0f;
    float line_height = 0.0f;
    uint16_t font_id = 0;
    uint16_t max_lines = 0;
    AlignX align_x = AlignX::Left;
    bool wrap = true;
    bool ellipsis = false;
    bool is_rich = false;
    uint32_t rich_hash = 0;
    uint32_t opentype_flags = 0u;
    const FontFeature* font_features = nullptr;
    uint32_t font_feature_count = 0u;
    float first_baseline_px = -1.0f;
    void* user_data = nullptr;
};

struct LayoutNodeConfig {
    void* user_data = nullptr;
    void* custom_data = nullptr;
    void* image_data = nullptr;
    const LayoutGridTrack* grid_col_tracks = nullptr;
    const LayoutGridTrack* grid_row_tracks = nullptr;
    Sizing width = Sizing::fit();
    Sizing height = Sizing::fit();
    Padding padding = {};
    Padding margin = {};
    Insets insets = {};
    Vec2 child_offset = {};
    Vec2 floating_offset = {};
    float child_gap = 0.0f;
    float cross_gap = 0.0f;
    float flex_grow = 0.0f;
    float flex_shrink = 1.0f;
    float aspect_ratio = 0.0f;
    float percent_min_first = 0.0f;
    float percent_min_second = 0.0f;
    float intrinsic_baseline_px = -1.0f;
    uint32_t attach_element_id = 0;
    uint32_t cached_subtree_id = 0;
    uint16_t grid_columns = 0;
    uint16_t grid_col_track_count = 0;
    uint16_t grid_row_track_count = 0;
    uint16_t grid_col_span = 1;
    uint16_t grid_row_span = 1;
    int16_t grid_col_start = 0;
    int16_t grid_row_start = 0;
    int16_t z_index = 0;
    Axis axis = Axis::Row;
    AlignX align_x = AlignX::Left;
    AlignY align_y = AlignY::Top;
    Justify justify = Justify::Start;
    AlignSelf align_self = AlignSelf::Auto;
    AttachTo attach_to = AttachTo::None;
    Anchor anchor_element = Anchor::TopLeft;
    Anchor anchor_parent = Anchor::BottomLeft;
    PositionMode position_mode = PositionMode::Flow;
    HitboxBehavior hitbox_behavior = HitboxBehavior::Normal;
    bool wrap : 1 = false;
    bool rtl : 1 = false;
    bool shrink_width : 1 = false;
    bool shrink_height : 1 = false;
    bool percent_after_fixed : 1 = false;
    bool clip_x : 1 = false;
    bool clip_y : 1 = false;
    bool scroll_x : 1 = false;
    bool scroll_y : 1 = false;
    bool clip_to_parent : 1 = false;
    bool grid_auto_dense : 1 = false;
    bool absolute_scrolls_with_parent : 1 = false;
    bool clamp_to_viewport : 1 = false;
    bool flip_on_overflow : 1 = false;
    bool emit_custom : 1 = false;
    bool emit_border : 1 = false;
    bool emit_image : 1 = false;
    bool cached_subtree_hit : 1 = false;
    bool nonrect_clip : 1 = false;
};

struct LayoutWrappedLine {
    Str line = {};
    float width = 0.0f;
    float height = 0.0f;
    float max_width = 0.0f;
    bool truncated = false;
};

struct LayoutTextData {
    Str text = {};
    Vec2 preferred = {};
    uint32_t word_start = 0;
    uint32_t word_count = 0;
    uint32_t wrapped_start = 0;
    uint32_t wrapped_count = 0;
    uint32_t explicit_a11y_id = 0;
    bool contains_newlines = false;
    bool uses_frame_words = false;
    LayoutTextConfig cfg = {};
};

inline bool layout_rects_overlap(Rect a, Rect b) noexcept {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

struct alignas(8) LayoutNodeHotCfg {
    void* user_data = nullptr;
    Sizing width = Sizing::fit();
    Sizing height = Sizing::fit();
    Padding padding = {};
    float child_gap = 0.0f;
    Axis axis = Axis::Row;
    AlignX align_x = AlignX::Left;
    AlignY align_y = AlignY::Top;
    Justify justify = Justify::Start;
};
static_assert(sizeof(LayoutNodeHotCfg) == 64u);

struct LayoutNodeCold {
    const LayoutGridTrack* grid_col_tracks = nullptr;
    const LayoutGridTrack* grid_row_tracks = nullptr;
    Padding margin = {};
    Insets insets = {};
    Vec2 child_offset = {};
    Vec2 floating_offset = {};
    Vec2 content_size = {};
    float cross_gap = 0.0f;
    float flex_grow = 0.0f;
    float flex_shrink = 1.0f;
    float aspect_ratio = 0.0f;
    float percent_min_first = 0.0f;
    float percent_min_second = 0.0f;
    float intrinsic_baseline_px = -1.0f;
    float first_baseline_px = -1.0f;
    uint32_t attach_element_id = 0;
    uint32_t cached_subtree_id = 0;
    uint32_t first_abs_child = kLayoutInvalidNode;
    uint32_t last_abs_child = kLayoutInvalidNode;
    uint32_t abs_child_count = 0;
    uint32_t sticky_child_count = 0;
    uint32_t grid_placed_rows = 0;
    int32_t cell_row = 0;
    int32_t cell_col = 0;
    int32_t cell_col_span = 1;
    int32_t cell_row_span = 1;
    float cell_x = 0.0f;
    float cell_y = 0.0f;
    float cell_w = 0.0f;
    float cell_h = 0.0f;
    uint16_t grid_columns = 0;
    uint16_t grid_col_track_count = 0;
    uint16_t grid_row_track_count = 0;
    uint16_t grid_col_span = 1;
    uint16_t grid_row_span = 1;
    int16_t grid_col_start = 0;
    int16_t grid_row_start = 0;
    int16_t z_index = 0;
    AlignSelf align_self = AlignSelf::Auto;
    AttachTo attach_to = AttachTo::None;
    Anchor anchor_element = Anchor::TopLeft;
    Anchor anchor_parent = Anchor::BottomLeft;
    PositionMode position_mode = PositionMode::Flow;
    HitboxBehavior hitbox_behavior = HitboxBehavior::Normal;
    bool percent_after_fixed : 1 = false;
    bool clip_to_parent : 1 = false;
    bool grid_auto_dense : 1 = false;
    bool absolute_scrolls_with_parent : 1 = false;
    bool clamp_to_viewport : 1 = false;
    bool flip_on_overflow : 1 = false;
    bool has_custom_cross_gap : 1 = false;
    bool has_content_size : 1 = false;
    bool needs_grid_occupancy : 1 = false;
    bool has_grid_z_order : 1 = false;
    bool has_grid_z : 1 = false;
    bool grid_placed : 1 = false;
};

enum class LayoutA11yKind : uint32_t {
    None = 0u,
    Box  = 1u,
    List = 2u,
    Text = 3u,
};

struct LayoutNode {
    LayoutNodeHotCfg cfg = {};
    uint32_t id = 0;
    uint32_t parent_idx = kLayoutInvalidNode;
    uint32_t first_child = kLayoutInvalidNode;
    uint32_t last_child = kLayoutInvalidNode;
    uint32_t next_sibling = kLayoutInvalidNode;
    uint32_t child_count = 0;
    uint32_t decl_order = 0;
    uint32_t auto_child_seq = 0;
    uint32_t text_idx = kLayoutInvalidNode;
    uint32_t cold_idx = kLayoutInvalidNode;
    float width = 0.0f;
    float height = 0.0f;
    float min_w = 0.0f;
    float min_h = 0.0f;
    float natural_w = 0.0f;
    float natural_h = 0.0f;
    Rect bounds = {};
    float subtree_overflow_px = 0.0f;
    LayoutA11yKind a11y_kind : 2 = LayoutA11yKind::None;
    uint32_t a11y_focusable : 1 = 0u;
    uint32_t is_text : 1 = 0u;
    uint32_t is_floating : 1 = 0u;
    uint32_t is_absolute : 1 = 0u;
    uint32_t positioned : 1 = 0u;
    uint32_t has_explicit_id : 1 = 0u;
    uint32_t has_layer : 1 = 0u;
    uint32_t has_overflow_visual : 1 = 0u;
    uint32_t subtree_uncullable : 1 = 0u;
    uint32_t subtree_has_flex_x : 1 = 0u;
    uint32_t subtree_has_flex_y : 1 = 0u;
    uint32_t subtree_child_has_explicit_id : 1 = 0u;
    uint32_t in_text_nodes : 1 = 0u;
    uint32_t has_abs_children : 1 = 0u;
    uint32_t has_sticky_children : 1 = 0u;
    uint32_t is_rows_node : 1 = 0u;
    uint32_t has_cached_subtree : 1 = 0u;
    uint32_t wrap : 1 = 0u;
    uint32_t rtl : 1 = 0u;
    uint32_t shrink_width : 1 = 0u;
    uint32_t shrink_height : 1 = 0u;
    uint32_t clip_x : 1 = 0u;
    uint32_t clip_y : 1 = 0u;
    uint32_t scroll_x : 1 = 0u;
    uint32_t scroll_y : 1 = 0u;
    uint32_t emit_custom : 1 = 0u;
    uint32_t emit_border : 1 = 0u;
    uint32_t emit_image : 1 = 0u;
    uint32_t cached_subtree_hit : 1 = 0u;
    uint32_t nonrect_clip : 1 = 0u;
};
static_assert(sizeof(LayoutNode) <= 152u);

inline Rect layout_wrapped_line_bounds(const LayoutNode& node, AlignX align_x, const LayoutWrappedLine& line,
                                      uint32_t line_index) noexcept {
    const float extra = std::max(0.0f, node.bounds.w - line.width);
    const float dx = align_x == AlignX::Center ? 0.5f * extra :
        (align_x == AlignX::Right ? extra : 0.0f);
    return {node.bounds.x + dx, node.bounds.y + float(line_index) * line.height, line.width, line.height};
}

struct LayoutRoot {
    uint32_t node_idx = 0;
    uint32_t parent_idx = kLayoutInvalidNode;
    uint32_t order = 0;
    int16_t z_index = 0;
    uint16_t popup_rank = 0;
};

enum class LayoutCmdKind : uint8_t {
    Custom = 0,
    Border,
    Text,
    Image,
    ScissorStart,
    ScissorEnd,
    SubtreeBegin,
    SubtreeEnd,
    SubtreeReplay,
};

struct LayoutCmd {
    LayoutCmdKind kind = LayoutCmdKind::Custom;
    uint32_t id = 0;
    uint32_t node_idx = 0;
    int16_t z_index = 0;
    Rect bounds = {};
    void* user_data = nullptr;
    void* custom_data = nullptr;
    Str text = {};
    LayoutTextConfig text_cfg = {};
    float text_max_width = 0.0f;
    bool text_truncated = false;
};

struct LayoutBoundsEntry {
    uint32_t id = 0;
    uint32_t node_idx = kLayoutInvalidNode;
    Rect bounds = {};
    Vec2 content_size = {};
    bool has_scroll : 1 = false;
    bool is_replayed : 1 = false;
    bool is_passive_container : 1 = false;
    uint16_t map_epoch = 0u;
};
static_assert(sizeof(LayoutBoundsEntry) == 36u);

struct CachedLayoutBounds {
    PodBuf<LayoutBoundsEntry> entries = {};
    PodBuf<uint32_t> slots = {};
    uint32_t refs = 1u;
};

struct LayoutBoundsReplay {
    CachedLayoutBounds* source = nullptr;
    uint32_t node_idx = kLayoutInvalidNode;
    Vec2 origin = {};
};

struct LayoutBoundsReplayKey {
    uint32_t id;
    uint32_t scope;
    uint32_t entry;
};

struct LayoutBoundsReplayIndex {
    PodBuf<LayoutBoundsReplayKey> slots = {};
    uint32_t remaining_scan = kLayoutBoundsIndexScanBudget;
};

struct LayoutScrollData {
    bool found = false;
    Vec2 viewport_dim = {};
    Vec2 content_dim = {};
};

struct LayoutMeasuredWord {
    uint32_t start = 0;
    uint32_t length = 0;
    float width = 0.0f;
};

struct LayoutTextCacheEntry {
    uint64_t hash = 0;
    uint32_t word_start = 0;
    uint32_t word_count = 0;
    Vec2 unwrapped = {};
    float min_width = 0.0f;
    bool contains_newlines = false;
    bool occupied = false;
    bool uses_frame_words = false;
};

using LayoutMeasureTextFn = Vec2 (*)(Str slice, const LayoutTextConfig& cfg, void* user_data) noexcept;
using LayoutFastAsciiMeasureFn = bool (*)(Str text, const LayoutTextConfig& cfg, void* user_data, Vec2* out_unwrapped, float* out_min_w) noexcept;

struct LayoutEngine {
    Vec2 viewport = {1280.0f, 720.0f};
    bool culling_enabled = true;
    LayoutMeasureTextFn measure_text_fn = nullptr;
    LayoutFastAsciiMeasureFn measure_ascii_fn = nullptr;
    void* measure_text_user = nullptr;

    PodBuf<LayoutNode> nodes = {};
    PodBuf<LayoutNodeCold> cold_nodes = {};
    PodBuf<LayoutTextData> text_data = {};
    PodBuf<uint32_t> open_stack = {};
    PodBuf<LayoutRoot> roots = {};
    PodBuf<LayoutRoot> root_scratch = {};
    PodBuf<LayoutWrappedLine> wrapped_lines = {};
    PodBuf<LayoutCmd> cmds = {};
    PodBuf<uint32_t> text_nodes = {};
    PodBuf<uint32_t> aspect_nodes = {};
    PodBuf<uint32_t> deferred_position_nodes = {};
    PodBuf<uint32_t> bfs_queue = {};
    PodBuf<uint32_t> scratch_children = {};
    PodBuf<float> scratch_f = {};
    PodBuf<uint8_t> scratch_u8 = {};
    PodBuf<float> scratch_col_w = {};
    PodBuf<float> scratch_tracks = {};
    PodBuf<uint8_t> scratch_track_flags = {};

    // Current-frame and last-completed-frame bounds/scroll hash tables (power-of-two)
    LayoutBoundsEntry* cur_map = nullptr;
    uint32_t cur_map_cap = 0;
    uint32_t cur_map_count = 0;

    LayoutBoundsEntry* prev_map = nullptr;
    uint32_t prev_map_cap = 0;
    uint16_t cur_map_epoch = 0u;
    uint16_t prev_map_epoch = 0u;
    PodBuf<LayoutBoundsReplay> cur_retained_bounds = {};
    PodBuf<LayoutBoundsReplay> prev_retained_bounds = {};
    mutable LayoutBoundsReplayIndex cur_retained_index = {};
    mutable LayoutBoundsReplayIndex prev_retained_index = {};
    bool reuse_retained_index = false;

    // Persistent text word measurement cache across frames (reset on font_revision change)
    LayoutTextCacheEntry* text_cache = nullptr;
    uint32_t text_cache_cap = 0;
    uint32_t text_cache_count = 0;
    PodBuf<LayoutMeasuredWord> cached_words = {};
    PodBuf<LayoutMeasuredWord> frame_words = {};
    bool text_cache_full = false;
    bool cached_words_reclaim_pending = false;
    bool has_baseline_usage = false;
    bool has_rows_container = false;
    bool has_active_subtree_capture = false;
};

inline const LayoutNodeCold* layout_cold(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? &le->cold_nodes.data[n.cold_idx] : nullptr;
}

inline LayoutNodeCold* layout_cold_mut(LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? &le->cold_nodes.data[n.cold_idx] : nullptr;
}

inline LayoutNodeCold* layout_ensure_cold(LayoutEngine* le, LayoutNode& n) noexcept {
    if (n.cold_idx != kLayoutInvalidNode) return &le->cold_nodes.data[n.cold_idx];
    const uint32_t ci = le->cold_nodes.count;
    LayoutNodeCold* c = le->cold_nodes.push_uninit();
    if (!c) return nullptr;
    *c = LayoutNodeCold{};
    n.cold_idx = ci;
    return c;
}

inline Padding layout_margin(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].margin : Padding{};
}

inline Vec2 layout_child_offset(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].child_offset : Vec2{};
}

inline Vec2 layout_content_size(const LayoutEngine* le, const LayoutNode& n) noexcept {
    if (n.cold_idx != kLayoutInvalidNode) {
        const LayoutNodeCold& c = le->cold_nodes.data[n.cold_idx];
        if (c.has_content_size) return c.content_size;
    }
    return {n.width, n.height};
}

inline float layout_cross_gap(const LayoutEngine* le, const LayoutNode& n) noexcept {
    if (n.cold_idx != kLayoutInvalidNode) {
        const LayoutNodeCold& c = le->cold_nodes.data[n.cold_idx];
        if (c.has_custom_cross_gap) return c.cross_gap;
    }
    return n.cfg.child_gap;
}

inline PositionMode layout_position_mode(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].position_mode : PositionMode::Flow;
}

inline HitboxBehavior layout_hitbox_behavior(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].hitbox_behavior : HitboxBehavior::Normal;
}

inline float layout_flex_grow(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].flex_grow : 0.0f;
}

inline float layout_flex_shrink(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].flex_shrink : 1.0f;
}

inline float layout_aspect_ratio(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].aspect_ratio : 0.0f;
}

inline int16_t layout_z_index(const LayoutEngine* le, const LayoutNode& n) noexcept {
    return n.cold_idx != kLayoutInvalidNode ? le->cold_nodes.data[n.cold_idx].z_index : int16_t(0);
}

inline bool layout_node_is_passive_container(const LayoutEngine* le, const LayoutNode& node) noexcept {
    if (node.child_count == 0u || node.is_floating || node.is_absolute) return false;
    if (node.cold_idx == kLayoutInvalidNode) return true;
    const LayoutNodeCold& c = le->cold_nodes.data[node.cold_idx];
    return c.z_index == 0 && c.hitbox_behavior != HitboxBehavior::BlockMouse;
}

// True Occlusion Hitbox Tree entry (built in paint order during end_frame).
struct HitboxEntry {
    uint32_t id = 0;
    uint32_t layout_elem_id = 0;
    uint32_t parent_idx = UINT32_MAX;
    float world_scale = 1.0f;
    Rect layout_rect = {};
    Rect visual_rect = {};
    Rect visible_rect = {};
    Rect clip_rect = {};
    Vec2 local_scale = {1.0f, 1.0f};
    float visual_opacity = 1.0f;
    float rotation_rad = 0.0f;
    float clip_radius = 0.0f;
    float affine_m[6] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    uint32_t paint_order = 0;
    int16_t z_index = 0;
    HitboxBehavior behavior = HitboxBehavior::Normal;
    bool has_affine = false;
    bool is_floating_root = false;
    bool is_absolute = false;
    bool is_opaque_surface = false;
    bool is_text_span = false;
    bool window_drag_passthrough = false;
};

struct CachedA11yRecord {
    A11yNode node = {};
    uint32_t parent_rel = UINT32_MAX;
    uint32_t label_off = 0;
    uint32_t value_off = 0;
};

inline constexpr size_t kCachedLayoutMaxBytes = 24u * 1024u * 1024u;
inline constexpr uint32_t kCachedLayoutInactiveFrames = 240u;
inline constexpr uint32_t kCachedPaintBlockItems = 64u;

struct CachedSubtreePaint {
    Rect bounds = {};
    uint32_t payload_index = 0;
    bool is_text = false;
};

struct CachedSubtreeBox {
    uint32_t id = 0;
    Color background = {}, border_color = {}, hover_background = {}, hover_border_color = {};
    SpringSpec transition = SpringSpec::snappy();
    Corners radius = {};
    float border_width = 0;
    BorderAlign border_align = BorderAlign::Inside;
    BlendMode blend_mode = BlendMode::Normal;
    bool continuous_corners = false;
};

struct CachedSubtreeText {
    LayoutTextConfig config = {};
    uint32_t id = 0, offset = 0, length = 0;
    float max_width = 0;
    bool truncated = false;
};

struct SubtreeMeta {
    uint32_t id = 0;
    uint64_t content_hash = 0;
    uint32_t a11y_start = 0;
    uint32_t a11y_end = 0;
    uint32_t focus_start = 0;
    uint32_t focus_end = 0;
    uint32_t anim_count_start = 0;
    uint32_t node_end = 0;
    void* a11y_before = nullptr;
    std::span<const CachedA11yRecord> a11y_records = {};
    const char* a11y_strings = nullptr;
    uint32_t a11y_string_bytes = 0u;
    uint64_t a11y_capture_serial = 0u;
    Vec2 a11y_delta = {};
    std::span<const LayoutBoundsEntry> replay_bounds = {};
    CachedLayoutBounds* retained_bounds = nullptr;
    uint32_t retained_bounds_slot = kLayoutInvalidNode;
    Rect replay_clip = {};
    bool tainted = false;
    bool has_interactive = false;
    bool retain_layout = false;
    bool replay_clipped_parent = false;
};

struct SubtreeCacheEntry {
    uint32_t id = 0;
    uint64_t content_hash = 0;
    uint32_t theme_epoch = 0;
    uint32_t font_revision = 0;
    uint32_t atlas_uv_epoch = 0;
    float dpi_scale = 1.0f;
    uint32_t viewport_w = 0;
    uint32_t viewport_h = 0;
    Rect logical_bounds = {};
    Rect last_replayed_bounds = {};
    Vec2 origin_px = {};
    PodBuf<LayoutBoundsEntry> layout_bounds = {};
    CachedLayoutBounds* retained_bounds = nullptr;
    PodBuf<CachedSubtreePaint> paint = {};
    PodBuf<Rect> paint_blocks = {};
    PodBuf<CachedSubtreeBox> box_paint = {};
    PodBuf<CachedSubtreeText> text_paint = {};
    PodBuf<char> paint_text = {};
    Prim* prims = nullptr;
    uint32_t prim_count = 0;
    uint32_t prim_cap = 0;
    PodBuf<SDL_GPUTexture*> prim_textures = {};
    HitboxEntry* hitboxes = nullptr;
    uint32_t hitbox_count = 0;
    uint32_t hitbox_cap = 0;
    PodBuf<Rect> hitbox_blocks = {};
    PodBuf<uint32_t> hitbox_ids = {};
    PodBuf<uint32_t> focus_ids = {};
    CachedA11yRecord* a11y_nodes = nullptr;
    uint32_t a11y_count = 0;
    uint32_t a11y_cap = 0;
    char* a11y_strings = nullptr;
    uint32_t a11y_str_len = 0;
    uint32_t a11y_str_cap = 0;
    uint64_t a11y_capture_serial = 0u;
    uint32_t last_used_frame = 0;
    uint32_t next_free = UINT32_MAX;
    size_t retained_bytes = 0;
    float text_scale = 1.0f;
    LayoutDirection layout_direction = LayoutDirection::Ltr;
    bool retain_layout = false;
    bool has_interactive = false;
    bool viewport_clip_only = false;
    bool copy_root_prims = false;
    bool pixel_snap = true;
    bool valid = false;

    // Auxiliary flags are stored immediately after the aligned primitive array.
    uint8_t* prim_flags() noexcept { return reinterpret_cast<uint8_t*>(prims + prim_cap); }
};

struct SubtreeCacheKey {
    uint32_t id;
    uint32_t entry;
};

struct SubtreeCache {
    PodBuf<SubtreeCacheEntry> entries = {};
    PodBuf<SubtreeCacheKey> keys = {};
    size_t retained_bytes = 0;
    uint32_t free_entry = UINT32_MAX;
};

struct CachedHitboxRange {
    std::span<const HitboxEntry> hitboxes = {};
    std::span<const uint32_t> ids = {};
    Vec2 shift = {};
    Rect clip = {};
    float clip_radius = 0.0f;
    uint32_t end_paint_order = 0u;
    int16_t z_index = 0;
};

inline HitboxEntry translated_cached_hitbox(HitboxEntry h, const CachedHitboxRange& range) noexcept {
    h.layout_rect.x += range.shift.x;
    h.layout_rect.y += range.shift.y;
    h.visual_rect.x += range.shift.x;
    h.visual_rect.y += range.shift.y;
    h.clip_rect = range.clip;
    h.clip_radius = range.clip_radius;
    h.z_index = range.z_index;
    return h;
}

struct SubtreeRenderCapture {
    Rect outer_clip = {};
    bool clipped = false;
    bool incomplete = false;
};

// ============================================================================
// Core Engine, Font Atlas, Window UI & Context Data Structures
// ============================================================================

struct EditorExtEntry;
struct MimeDragStorage;
struct FrameTraceRing;
struct CommandRegistry;
void free_editor_ext_entries(struct WindowUiState* ui) noexcept;
void free_mime_drag_storage(struct Context* ctx) noexcept;
void free_trace_ring(struct Context* ctx) noexcept;
void free_command_registry(struct Context* ctx) noexcept;


inline constexpr uint32_t kMinPrimCap = 64u;
inline constexpr uint32_t kMaxPrimHardCap = 1u << 22;
inline constexpr uint32_t kMaxCollapsibleDepth = 32u;
inline constexpr uint32_t kAtlasSize = 16u;
inline constexpr uint32_t kMaxSlugBands = 8u;
inline constexpr uint32_t kInitialSlugCurveCap = 1024u;
inline constexpr uint32_t kInitialSlugBandCap = 2048u;
inline constexpr uint32_t kDefaultStateCapacity = 256u;
inline constexpr size_t kFrameArenaReserveBytes = 32u * 1024u * 1024u;
inline constexpr uint32_t kMaxClipDepth = 64u;
inline constexpr uint32_t kMaxSplitDepth = 32u;
inline constexpr uint32_t kMaxCanvasDepth = 8u;
inline constexpr uint32_t kEditorLexBlockLines = 256u;
inline constexpr uint32_t kEditorLexInitialCheckpoints = 16u;
inline constexpr uint32_t kTextChunkBytes = 4096u;
inline constexpr uint32_t kTextChunkBranchCache = 64u;
inline constexpr uint32_t kTextChunkDocumentThreshold = 256u * 1024u;
inline constexpr uint32_t kTextChunkLineIndexMinLines = 4096u;
inline constexpr uint32_t kTextChunkLineIndexMaxLines = 1024u * 1024u;
inline constexpr uint32_t kTextChunkLineIndexTextBytesPerEntry = 8u * sizeof(uint32_t);
inline constexpr uint32_t kTextChunkLineIndexMinJump = 128u;
inline constexpr uint32_t kTextChunkLineIndexReads = 256u;
inline constexpr uint32_t kTextChunkLineIndexIdleEdits = 8u;

struct TextChunkStore;
struct TextChunkNode;
TextChunkStore* text_chunks_create() noexcept;
void text_chunks_destroy(TextChunkStore*) noexcept;
TextChunkNode* text_chunks_acquire(TextChunkStore*) noexcept;
void text_chunks_release(TextChunkStore*, TextChunkNode*) noexcept;
bool text_chunks_replace(TextChunkStore*, TextChunkNode*&, uint32_t first, uint32_t end, Str normalized) noexcept;
void text_chunks_commit(TextChunkStore*, TextChunkNode*) noexcept;
uint32_t text_chunks_size(const TextChunkStore*) noexcept;
uint32_t text_chunks_breaks(const TextChunkStore*) noexcept;
uint32_t text_chunks_line_start(const TextChunkStore*, uint32_t line) noexcept;
uint32_t text_chunks_line_at(const TextChunkStore*, uint32_t byte) noexcept;
Str text_chunks_span(const TextChunkStore*, uint32_t byte) noexcept;
void text_chunks_copy(const TextChunkStore*, uint32_t first, uint32_t end, char*) noexcept;
Str text_chunks_borrow(const TextChunkStore*, uint32_t first, uint32_t end) noexcept;
inline constexpr uint32_t kHudHistorySamples = 64u;
inline constexpr uint32_t kCursorCount = 10u;
inline constexpr uint32_t kMaxTextOpsPerFrame = 16384u;
inline constexpr uint32_t kMaxPendingTextBytes = 16u * 1024u * 1024u;
// The OS queries a local document around the complete selection; align the context edges to scalars.
inline constexpr uint32_t kImeContextMargin = 64u;
inline constexpr uint32_t kMaxKeyEventsPerFrame = 32u;
inline constexpr uint32_t kMaxChromeClientRects = 16384u;
inline constexpr uint32_t kMaxDragLabelBytes = 64u;

enum class CaretAffinity : uint8_t { Automatic, Upstream, Downstream };

struct WidgetCold {
    // Layout / hero / presence / tween animation state
    Rect     anim_rect = {};
    Vec2     anim_vel_pos = {}, anim_vel_size = {};
    Vec2     anim_handoff_offset = {}, anim_handoff_vel = {};
    uint32_t anim_seen_frame = 0;
    bool     anim_handoff_pending = false;
    bool     anim_handoff_active = false;
    float    presence_pos = 0.0f, presence_vel = 0.0f;
    uint32_t presence_frame = 0;
    uint32_t reveal_revision = 0;
    float    tween_start = 0.0f, tween_target = 0.0f, tween_elapsed = 0.0f;
    float    tween_duration = 0.0f, tween_delay = 0.0f, tween_value = 0.0f;
    float tween_origin = 0.f, tween_span = 0.f;
    uint32_t tween_frame = 0u;
    bool     presence_initialized = false;
    bool     tween_initialized = false;

    // Terminal & Sheet
    Vec2     terminal_cursor = {}, terminal_velocity = {};
    int32_t  term_sel_start_col = -1, term_sel_start_row = -1;
    int32_t  term_sel_end_col = -1, term_sel_end_row = -1;
    bool     term_sel_active = false, term_sel_dragging = false;
    int32_t  term_last_col = -1, term_last_row = -1;
    bool     term_mouse_down = false;
    uint8_t  term_mouse_btn = 0u;
    float    sheet_pos = 0.0f, sheet_velocity = 0.0f, sheet_last_pointer = 0.0f;
    uint32_t sheet_snap = 0;
    bool     terminal_initialized = false;
    bool     sheet_initialized = false, sheet_dragging = false;

    // Collapsible content height
    float    collapsible_content_h = 0.0f;

    // TextInput / CodeEditor / SelectableText
    const TextBuffer* edit_text_buffer = nullptr;
    const char* sel_text_ptr = nullptr;
    uint64_t sel_text_epoch = 0;
    uint64_t edit_wrap_version = 0u;
    uint32_t sel_text_len = 0;
    uint32_t sel_group_id = 0;
    uint32_t editor_scroll_line = 0u;
    uint32_t edit_cursor = 0;
    uint32_t edit_sel_anchor = 0;
    uint32_t edit_wrap_lines = 0u;
    uint32_t edit_wrap_tab_width = 0u;
    uint32_t edit_wrap_font_revision = 0;
    float    edit_max_scroll_y = 0.0f;
    float    edit_scroll_x = 0.0f;
    Vec2     scroll_overscroll = {};
    Vec2     scroll_overscroll_vel = {};
    float    edit_scroll_vel_y = 0.0f;
    float    edit_scroll_y = 0.0f;
    float    edit_preferred_x = -1.0f;
    float    edit_wrap_width = 0.0f;
    float    edit_wrap_font_size = 0.0f;
    uint16_t edit_wrap_font_id = kInvalidFont;
    uint8_t  editor_scroll_align = 0u;
    bool     edit_reveal_caret = true;
    bool     editor_reveal = false;
    bool     editor_scroll_pending = false;
    bool     editor_show_scrollbar = true;
    bool     edit_initialized = false;
    bool     edit_wrap_affinity = false;
    bool     sel_text_static = false;
    CaretAffinity edit_affinity = CaretAffinity::Automatic;

    // Table / Column / Split
    uint32_t table_focus_row = UINT32_MAX, table_anchor_row = UINT32_MAX;
    uint32_t table_sort_column = 0;
    float    column_width = 0.0f, column_grab = 0.0f;
    float    split_ratio = 0.5f, split_extent_px = 0.0f, split_grab_offset = 0.0f;
    bool     table_initialized = false;
    bool     table_sort_descending = false;
    bool     table_sort_changed = false;
    bool     column_override = false;
    bool     column_resizing = false;
    bool     split_initialized = false;
    bool     split_extent_initialized = false;

    // Virtual List state (double-precision scroll prevents float32 ULP degradation past 16.7M px)
    double   vscroll_pos_y = 0.0;
    double   vscroll_vel_y = 0.0;
    double   vscroll_max_y = 0.0;
    double   vscroll_total_h = 0.0;
    uint32_t vlist_built_frame = 0;
    uint32_t vlist_pending_scroll_row = 0;
    float    vlist_pending_scroll_item_h = 0.0f;
    float    vlist_stride = 28.0f;
    float    vlist_pad_top = 0.0f;
    float    vlist_pad_bottom = 0.0f;
    float    vscrollbar_right_edge_x = 0.0f;
    float    vscrollbar_left_edge_x = 0.0f;
    bool     has_vscrollbar_left_edge = false;
    AlignY   vlist_pending_scroll_align = AlignY::Top;
    bool     vlist_pending_scroll = false;
    bool     vlist_stick_initialized = false;
    bool     vlist_stuck_bottom = true;

    // Infinite 2D Canvas & Node Drag state
    Rect     canvas_marquee_world = {};
    Vec2     canvas_marquee_start_world = {};
    Vec2     canvas_pan = {};
    Vec2     drag_grab = {};
    uint32_t owner_canvas_id = 0;
    float    canvas_zoom = 1.0f;
    float    canvas_min_zoom = 0.15f;
    float    canvas_max_zoom = 8.0f;
    bool     canvas_initialized = false;
    bool     canvas_interactive = true;
    bool     canvas_marquee_enabled = false;
    bool     canvas_marquee_active = false;
    bool     canvas_marquee_finished = false;
};

struct WidgetState {
    WidgetCold* cold = nullptr;
    uint32_t key = 0; // 0 marks an empty hash slot
    uint32_t last_seen_frame = 0;
    uint32_t prev_seen_frame = 0;
    uint32_t focus_scope = 0;
    uint32_t popup_owner = 0;
    uint32_t last_layout_node_idx = kLayoutInvalidNode;
    float    hover_t = 0.0f, hover_vel = 0.0f, press_t = 0.0f, press_vel = 0.0f;
    float    spring_pos = 0.0f, spring_vel = 0.0f;
    Vec2     scroll_pos = {};
    Vec2     scroll_vel = {};
    Vec2     scroll_max = {};
    Vec2     viewport_dim = {};
    Vec2     content_dim = {};
    Rect     last_box_logical = {};
    bool     collapsible_open = false;
    bool     tree_open = false;
    bool     is_user_element : 1 = false;
    bool     is_focusable : 1 = false;
    bool     window_drag_passthrough : 1 = false;
    bool     slider_editing : 1 = false;
    bool     pressed_down : 1 = false;
    bool     pressed_this_frame : 1 = false;
    bool     clicked_this_frame : 1 = false;
    bool     right_clicked_this_frame : 1 = false;
    bool     double_clicked_this_frame : 1 = false;
    bool     is_text_input_writable : 1 = false;
    bool     is_multiline_input : 1 = false;
    bool     suppress_popup_keys : 1 = false;
    bool     accept_ghost_on_tab : 1 = false;
    bool     capture_tab_key : 1 = false;
    bool     spring_initialized : 1 = false;
    bool     show_scrollbar : 1 = true;
    bool     is_scroll_x : 1 = false;
    bool     is_scroll_y : 1 = false;
    bool     scroll_stuck_bottom : 1 = true;
    bool     scroll_stick_initialized : 1 = false;
    bool     is_selectable_text : 1 = false;
    bool     collapsible_initialized : 1 = false;
    bool     tree_initialized : 1 = false;
    bool     is_virtual_list : 1 = false;
    bool     is_canvas : 1 = false;
    bool     is_canvas_node : 1 = false;
    bool     is_text_span : 1 = false;
    bool     span_hovered : 1 = false;
    bool     feedback_sampled : 1 = false;
    bool     input_edges_pending : 1 = false;
    bool     editor_borrow_tracked : 1 = false;
};
static_assert(sizeof(WidgetState) <= 128);

inline WidgetCold* ensure_widget_cold(WidgetState* ws) noexcept {
    if (!ws) return nullptr;
    if (!ws->cold) {
        ws->cold = static_cast<WidgetCold*>(std::malloc(sizeof(WidgetCold)));
        if (ws->cold) *ws->cold = WidgetCold{};
    }
    return ws->cold;
}

struct StateMap {
    WidgetState* entries = nullptr;
    uint32_t     capacity = 0; // Power of two
    uint32_t     count = 0;

    static constexpr uint32_t seen_word_count(uint32_t capacity) noexcept {
        return capacity / 64u + (capacity % 64u != 0u);
    }

    static constexpr size_t seen_storage_offset(uint32_t capacity) noexcept {
        constexpr size_t mask = alignof(uint64_t) - 1u;
        return (size_t(capacity) * sizeof(WidgetState) + mask) & ~mask;
    }

    std::span<uint64_t> seen_words() noexcept {
        return entries ? std::span(seen_storage(entries, capacity), seen_word_count(capacity)) : std::span<uint64_t>{};
    }

    static uint64_t* seen_storage(WidgetState* entries, uint32_t capacity) noexcept {
        return reinterpret_cast<uint64_t*>(reinterpret_cast<uint8_t*>(entries) + seen_storage_offset(capacity));
    }
};

struct alignas(16) SlugCurveGpu {
    uint32_t p1_xy = 0; // f16x2 normalized [0,1] Y-UP
    uint32_t p2_xy = 0; // f16x2 normalized [0,1] Y-UP
    uint32_t p3_xy = 0; // f16x2 normalized [0,1] Y-UP
    uint32_t pad0 = 0;
};
static_assert(sizeof(SlugCurveGpu) == 16);
static_assert(sizeof(SlugCurveGpu) % 16 == 0);

struct alignas(16) SlugBandEntryGpu {
    uint32_t x = 0; // band header: count; curve item: curve_idx
    uint32_t y = 0; // band header: rel_offset; curve item: 0
    uint32_t pad0 = 0, pad1 = 0;
};
static_assert(sizeof(SlugBandEntryGpu) == 16);
static_assert(sizeof(SlugBandEntryGpu) % 16 == 0);

struct SlugGlyphEntry {
    uint64_t key = 0; // Packed (slot_idx + 1, generation, glyph_id); 0 = empty
    float    min_x_em = 0.0f;
    float    min_y_em = 0.0f;
    float    max_x_em = 0.0f;
    float    max_y_em = 0.0f;
    uint32_t band_offset = 0;
    uint32_t last_used_frame = 0;
    uint16_t num_hbands = 0;
    uint16_t num_vbands = 0;
    bool     has_outline = false;
};

struct ShapedGlyph {
    uint32_t glyph_id = 0;
    uint32_t cluster = 0;
    uint16_t font_slot = 0;
    uint8_t is_rtl : 1 = 0;
    uint8_t unsafe_to_break : 1 = 0;
    uint8_t bidi_level = 0;
    uint32_t cluster_end = 0;
    float    x_advance_1px = 0.0f;
    float    x_offset_em = 0.0f;
    float    y_offset_em = 0.0f;
};

static_assert(sizeof(ShapedGlyph) == 28);

enum class AsciiCharClass : uint8_t {
    Unsupported    = 0u,
    Simple         = 1u,
    LigatureMember = 2u,
};

struct AsciiFastFont {
    static constexpr uint32_t kFirst = 0x20u;
    static constexpr uint32_t kCount = 95u;
    static constexpr int16_t  kPairUnknown = -32768;
    static constexpr int16_t  kPairComplex = 32767;

    uint32_t       glyph_id[kCount];
    int32_t        adv_fu[kCount];
    float          adv_1px[kCount];
    AsciiCharClass char_class[kCount];
    uint8_t        has_kern_table;
    uint8_t        disabled;
    uint8_t        locale_unsafe;
    uint8_t        is_tnum;
    uint8_t        pad0;
    uint32_t       checked_locale_hash;
    int16_t        pair_kern_fu[kCount][kCount];
};

struct FontSlot {
    stbtt_fontinfo font_info = {};
    uint8_t*       font_file_data = nullptr;
    size_t         font_file_size = 0;
    bool           font_file_mapped = false;
    int32_t        font_ascent = 0;
    int32_t        font_descent = 0;
    int32_t        font_line_gap = 0;
    float          base_scale_1px = 0.0f;
    float          scale_adjust = 1.0f;
    float          scale_1px = 0.0f;
    float          ascent_em = 0.8f;
    float          descent_em = 0.2f;
    float          line_height_em = 1.2f;
    hb_blob_t* colr_blob = nullptr;
    hb_blob_t* cpal_blob = nullptr;
    const uint8_t* colr_data = nullptr;
    const uint8_t* cpal_data = nullptr;
    uint32_t colr_len = 0, cpal_len = 0;
    uint16_t colr_num_base = 0, colr_num_layers = 0, cpal_num_palette_entries = 0;
    uint32_t colr_base_off = 0, colr_layer_off = 0, cpal_color_records_off = 0;
    bool has_colr = false;
    uint32_t upem = 0, num_glyphs = 0;
    bool has_outlines = false, has_sbix = false, has_cbdt = false, has_color_emoji = false;
    hb_blob_t* sbix_blob = nullptr;
    hb_blob_t* cblc_blob = nullptr;
    hb_blob_t* cbdt_blob = nullptr;
    const uint8_t* sbix_data = nullptr;
    const uint8_t* cblc_data = nullptr;
    const uint8_t* cbdt_data = nullptr;
    uint32_t sbix_len = 0, cblc_len = 0, cbdt_len = 0;
    hb_blob_t*     hb_blob = nullptr;
    hb_face_t*     hb_face = nullptr;
    hb_font_t*     hb_font = nullptr;
    uint32_t       bullet_glyph_id = 0;
    float          bullet_advance_em = 0.0f;
    float          space_advance_em = 0.28f;
    uint64_t       source_hash = 0;
    uint32_t       metric_hash = 0;
    uint16_t       preferred_fallback = kInvalidFont;
    uint16_t       strong_fallback = kInvalidFont; // Self: no real heavier face. Invalid: not probed.
    bool           strong = false;
    uint8_t        generation = 0;
    bool           loaded = false;
    bool tabular_numbers = false;
    char           font_file_path[512] = {};
    int32_t        face_index = 0;
    void*          dwrite_face = nullptr;
    bool           dwrite_probed = false;
    uint16_t       parent_slot = kInvalidFont;
    FontAxisValue  axes[8] = {};
    uint8_t        axis_count = 0;
    FontFeature    default_features[8] = {};
    uint8_t        default_feature_count = 0;
    uint64_t       variation_hash = 0;
    bool           is_variation = false;
    AsciiFastFont* ascii_fast = nullptr;
    AsciiFastFont* ascii_fast_tnum = nullptr;
};

inline constexpr uint32_t kMaxVectorIconLayers = 8u;
inline constexpr uint32_t kMaxVectorIconColorSlots = 4u;

struct VectorIconLayer {
    uint32_t band_offset = 0;
    uint16_t num_hbands = 0;
    uint16_t num_vbands = 0;
    uint8_t  color_slot = 0; // 0 = primary, 1 = secondary, 2 = tertiary, 3 = quaternary
    bool     has_outline = false;
    float    opacity = 1.0f;
};

struct VectorIconEntry {
    VectorIconLayer layers[kMaxVectorIconLayers] = {};
    uint8_t  layer_count = 0;
    Vec2     view_size = {24.0f, 24.0f};
    bool     loaded = false;
};

struct SpriteSlot {
    uint32_t x = 0, y = 0, width = 0, height = 0, alloc_w = 0, alloc_h = 0;
    uint32_t next_free = 0;
    uint16_t generation = 1;
    bool live = false, srgb = true, premultiplied = false;
};
struct EmojiBitmapEntry {
    uint64_t key = 0;
    uint32_t sprite_id = kInvalidSprite, ppem = 0, width_px = 0, height_px = 0;
    uint32_t tile_x = 0, tile_y = 0;
    uint32_t last_used_frame = 0;
    float bearing_x = 0, bearing_y_top = 0;
    uint16_t shelf_idx = UINT16_MAX;
    bool has_bitmap = false;
};
struct HintedShelf {
    uint16_t x0 = 0, y = 0, max_x = 0, h = 0, cursor_x = 0, live_count = 0;
    uint32_t last_used_frame = 0;
};
inline constexpr float kGridFitEmPx = 20.f;

struct FontAtlas {
    Arena* scratch = nullptr;
    SlugGlyphEntry*   slug_glyphs = nullptr; // Open-addressed table (power-of-2 capacity)
    uint32_t          slug_glyph_cap = 0;
    uint32_t          slug_glyph_count = 0;
    SlugCurveGpu*     slug_curves = nullptr;
    uint32_t          slug_curve_count = 0;
    uint32_t          slug_curve_cap = 0;
    SlugBandEntryGpu* slug_bands = nullptr;
    uint32_t          slug_band_count = 0;
    uint32_t          slug_band_cap = 0;
    uint32_t          uploaded_slug_curves = 0;
    uint32_t          uploaded_slug_bands = 0;

    uint8_t*          pixels = nullptr; // kAtlasSize * kAtlasSize * 4 solid white fallback
    SDL_GPUTexture*   gpu_tex = nullptr;
    uint32_t width = kAtlasSize, height = kAtlasSize, gpu_w = 0, gpu_h = 0;
    uint32_t dirty_y0 = 0, dirty_y1 = kAtlasSize;
    bool dirty = true;
    uint32_t shelf_x = 0, shelf_y = 8, shelf_h = 0;
    SpriteSlot* sprites = nullptr;
    uint32_t sprite_cap = 0, sprite_used = 1, sprite_live = 0, sprite_free = 0;
    EmojiBitmapEntry* emoji_bitmaps = nullptr;
    uint32_t emoji_cap = 0, emoji_count = 0;
    EmojiBitmapEntry* hinted_glyphs = nullptr;
    uint32_t hinted_cap = 0, hinted_count = 0;
    // Dedicated linear hinted glyph atlas: R8_UNORM grayscale (default, 1-DC across all colors)
    // or R8G8B8A8_UNORM 3-channel ClearType RGB LCD (explicit opt-in via set_lcd_subpixel_text).
    uint8_t* subpixel_pixels = nullptr;
    SDL_GPUTexture* subpixel_gpu_tex = nullptr;
    uint32_t subpixel_w = 0, subpixel_h = 0, subpixel_gpu_w = 0, subpixel_gpu_h = 0;
    uint32_t subpixel_dirty_y0 = UINT32_MAX, subpixel_dirty_y1 = 0;
    uint32_t subpixel_shelf_x0 = 1, subpixel_shelf_x = 0, subpixel_shelf_y = 2, subpixel_shelf_h = 0;
    static constexpr uint32_t kMaxHintedShelves = 512u;
    HintedShelf hinted_shelves[kMaxHintedShelves] = {};
    uint32_t hinted_shelf_count = 0;
    uint32_t hinted_burst_frame = 0;
    uint32_t subpixel_clean_frames = 0;
    uint32_t current_frame = 0;
    bool subpixel_dirty = false;
    bool subpixel_is_r8 = true;
    bool subpixel_gpu_is_r8 = true;
    bool hinted_gc_pending = false;
    bool hinted_atlas_full = false;
    void* dwrite_factory = nullptr;
    void* dwrite_factory2 = nullptr;
    void* dwrite_module = nullptr;
    bool dwrite_probed = false;
    bool hinted_small_text = false;
    bool lcd_subpixel_text = false;

    FontSlot*         slots = nullptr;
    uint16_t          slot_cap = 0;
    uint16_t          fallback_order[kMaxFontSlots] = {};
    uint32_t          fallback_count = 0;
    uint32_t          font_revision = 1;
    uint32_t          uv_epoch = 1;
    bool              font_valid = false;
    bool              bold_probed = false;
    bool              mono_probed = false;
    uint8_t weighted_probed = 0;
    bool              fallbacks_probed = false;
    bool              emoji_fallback_probed = false;
    static constexpr uint32_t kFallbackMissCap = 256u;
    uint32_t          fallback_miss_cps[kFallbackMissCap] = {};
    uint32_t          fallback_miss_count = 0u;

    static constexpr uint32_t kMaxBuiltinIcons = 96u;
    VectorIconEntry*  icons = nullptr;
    uint16_t          icon_cap = 0;
    uint16_t          builtin_icon_slots[kMaxBuiltinIcons] = {};

    hb_buffer_t*      hb_buf = nullptr;
};

enum class GpuPipelineKind : uint8_t {
    QuadOpaque = 0,
    QuadAlpha = 1,
    GrayscaleText = 2,
    SubpixelText = 3,
    Slug = 4,
    Image = 5,
    ImagePunch = 6,
    Fx = 7,
    SlugFill = 8,
};

// Parallel 1-byte/prim metadata flags (keeps Prim strictly 64 bytes).
inline constexpr uint8_t kPrimAuxBlendMask    = 0x03u; // bits [0..1] = BlendMode
inline constexpr uint8_t kPrimAuxHollowBorder = 1u << 2; // bit 2 = hollow border (4-strip overlap)

struct DrawBatch {
    uint32_t        first_prim = 0;
    uint32_t        prim_count = 0;
    SDL_GPUTexture* ext_textures[8] = {}; // Slots 1..8; slot 0 is always FontAtlas::gpu_tex
    uint32_t        ext_count = 0;
    uint32_t        blend_rgba8 = 0; // Packed sRGB RGBA8 text color for SubpixelText CONSTANT_COLOR
    SDL_GPUTexture* mask_tex = nullptr; // Active Texture AlphaMask texture for this batch
    GpuPipelineKind pipeline = GpuPipelineKind::QuadAlpha;
    uint8_t         blend_mode = 0; // static_cast<uint8_t>(BlendMode)
    bool            is_punch_hole = false;
};

enum class TextEditOpKind : uint8_t {
    KeyPress = 0,
    InsertText = 1,
};

struct PendingTextOp {
    TextEditOpKind kind = TextEditOpKind::KeyPress;
    uint8_t        pad0 = 0;
    uint16_t       mod = 0;
    uint32_t       key = 0;
    uint32_t       text_offset = 0;
    uint32_t       text_len = 0;
};

// The line cache stores only complete, unwrapped paragraphs. Longer or mixed
// style lines use the full layout path. A miss never changes the bytes drawn.
struct InputLineEntry {
    static constexpr uint32_t max_bytes=192;
    uint64_t epoch, hash;
    uint32_t revision, locale, tabs;
    uint16_t font, style;
    float size, spacing, wrap, width;
    uint8_t length;
    bool rtl;
    char text[max_bytes];
};
struct InputLineCache {
    PodBuf<InputLineEntry> entries{};
    uint32_t requested=0, idle=0;
    void begin_frame() noexcept;
};
// Valid only while measuring or painting one input.
struct InputLineWidth {uint32_t start,length;float wrap,width;};
struct InputTypography {
    InputLineWidth* widths = nullptr;
    uint32_t width_count = 0;
    Str text{};
    std::span<const TextInputHighlight> runs{}, colors{};
    Str splice{};
    uint32_t line = 0, insertion = 0, preedit = 0;
    float scale = 1.f;
    bool gutter = false, failed = false;
};
inline const TextInputHighlight* input_run_at_or_after(std::span<const TextInputHighlight> runs,uint32_t offset) noexcept {
    size_t lo=0,hi=runs.size();
    while (lo<hi) {
        const size_t mid=lo+(hi-lo)/2;
        if (uint64_t(runs[mid].byte_offset)+runs[mid].byte_length<=offset) lo=mid+1;
        else hi=mid;
    }
    return lo<runs.size()?&runs[lo]:nullptr;
}
inline const TextInputHighlight* input_style_at_or_after(const InputTypography& t,uint32_t offset) noexcept {
    return input_run_at_or_after(t.runs,offset);
}
inline float input_style_scale(uint16_t style) noexcept {
    return style & InputTitle ? 1.55f : style & InputHeading ? 1.27f : 1.f;
}
struct TextInputExtra {
    InputTypography typography = {};
    TextInputDesc desc = {};
    Str           committed_text = {};
    uint32_t      cursor_byte = 0;
    uint32_t      sel_anchor_byte = 0;
    bool          is_focused = false;
    float         hover_t = 0.0f;
    float         leading_icon_pad_left = 0.0f;
};

enum class CustomCmdKind : uint8_t {
    Box = 0,
    TextInput = 1,
    CanvasGrid = 2,
    CanvasWire = 3,
    Icon = 4,
    CodeEditor = 5,
};

enum class DrawCmdKind : uint8_t {
    Rect = 0,
    Line = 1,
    Polyline = 2,
    Bezier = 3,
    Ring = 4,
    Icon = 5,
    Text = 6,
    Image = 7,
    Fill = 8,
    Callback = 9,
    Mesh = 10,
    Hole = 11,
    Beam = 12,
    Shadow = 13,
};

struct ShadowDrawCmd {
    Rect    rect = {};
    Corners radius = {};
    Color   color = {};
    float   blur = 0.0f;
    Vec2    offset = {};
    bool    continuous_corners = false;
};

struct BoxExtra;
struct VisualLayerNode {
    const VisualLayerNode* parent = nullptr;
    BoxExtra* source_box = nullptr;
    BoxExtra* pivot_box = nullptr;
    LayerDesc local = {};
    mutable float resolved_opacity = 1;
    mutable Vec2 resolved_scale = {1,1}, resolved_offset_px = {};
    mutable Vec2 inherited_scale = {1,1}, inherited_offset_px = {};
    mutable float resolved_rotation_rad = 0.0f;
    mutable float resolved_m[6] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    mutable float resolved_blur_px = 0.0f;
    mutable const VisualLayerNode* resolved_blur_root = nullptr;
    mutable BlendMode resolved_blend_mode = BlendMode::Normal;
    mutable bool resolved_has_alpha_mask = false;
    mutable bool resolved_animating = false;
    mutable uint32_t resolved_frame = 0;
    mutable uint32_t cached_mask_clip_frame = 0;
    mutable uint32_t cached_mask_clip_parent = UINT32_MAX;
    mutable uint32_t cached_mask_clip_idx = 0;
};
struct BoxBuildStack {
    BoxBuildStack* parent = nullptr;
    const VisualLayerNode* previous_layer = nullptr;
    uint32_t depth = 0;
    bool animate_direct_children = false;
    SpringSpec child_transition = SpringSpec::snappy();
};
struct DrawCmdPolyPayload {
    const Vec2* points = nullptr;
    uint32_t    count = 0;
    bool        closed = false;
    Color       color = {};
    float       thickness = 1.5f;
    Color       glow_color = {};
    float       glow_px = 0.0f;
};
struct DrawCmdTextPayload {
    TextDrawDesc    cmd = {};
    const uint32_t* terminal_columns = nullptr;
    float           terminal_cell_width = 0.0f;
};
struct DrawCmdCallbackPayload {
    LayoutDrawFn fn = nullptr;
    void*        data = nullptr;
    Theme*       theme = nullptr;
};
struct DrawCmdNode {
    const VisualLayerNode* layer = nullptr;
    DrawCmdNode*  next = nullptr;
    DrawCmdKind   kind = DrawCmdKind::Rect;
    float         world_scale = 1.0f;
    union {
        RectDrawDesc           rect;
        MeshRectDrawDesc       mesh;
        PunchHoleDesc          hole;
        BorderBeamDrawDesc     beam;
        LineDesc               line;
        DrawCmdPolyPayload     poly;
        BezierDesc             bezier;
        RingDesc               ring;
        IconDrawDesc           icon;
        DrawCmdTextPayload     text_payload;
        ImageDrawDesc          image_cmd;
        FilledPathDesc         fill_cmd;
        ShadowDrawCmd          shadow_cmd;
        DrawCmdCallbackPayload cb;
    };
};
static_assert(sizeof(DrawCmdNode) <= 224u, "DrawCmdNode payload must stay compact in a tagged union");

SDL_HitTestResult SDLCALL etch_sdl_hit_test(SDL_Window* win, const SDL_Point* area, void* data) noexcept;

struct CanvasGridExtra {
    uint32_t canvas_id = 0;
    Vec2     pan = {};
    float    zoom = 1.0f;
    float    grid_step_world = 24.0f;
    uint32_t major_subdiv = 4u;
    Color    minor_color = {};
    Color    major_color = {};
};

struct CanvasWireExtra {
    uint32_t canvas_id = 0;
    Vec2     from_world = {};
    Vec2     to_world = {};
    Color    color_start = {};
    Color    color_end = {};
    Color    glow_color = {};
    float    thickness_world = 2.2f;
    float    glow_world = 0.0f;
    float    tangent_bias = 0.45f;
    Axis     axis = Axis::Row;
};

struct CodeEditorExtra;
struct BoxExtraCold {
    BoxDesc          desc = {};
    IconDesc         icon_desc = {};
    DrawCmdNode*     draw_head = nullptr;
    DrawCmdNode*     draw_tail = nullptr;
    DrawCmdNode*     fg_draw_head = nullptr;
    DrawCmdNode*     fg_draw_tail = nullptr;
    Rect             layout_rect_logical = {};
    CodeEditorExtra* code_editor = nullptr;
    TextInputExtra*  text_input = nullptr;
    CanvasGridExtra* canvas_grid = nullptr;
    CanvasWireExtra* canvas_wire = nullptr;
    Color            hover_background = {};
    Color            hover_border_color = {};
    Color            focus_ring_color = {};
    float            focus_ring_radius_px = 0.0f;
    Color            scrollbar_track = {};
    Color            scrollbar_thumb = {};
    Color            scrollbar_thumb_hover = {};
    Color            scrollbar_thumb_drag = {};
    float            scroll_fade_px = 0.0f;
    Padding          edge_fade = {};
    bool             has_full_desc = false;
};
struct BoxExtra {
    const VisualLayerNode* layer = nullptr;
    BoxExtraCold*    cold = nullptr;
    Corners          radius = {};
    uint32_t         id = 0;
    Color            background = {};
    Color            border_color = {};
    float            border_width = 0.0f;
    float            world_scale = 1.0f;
    CustomCmdKind    kind = CustomCmdKind::Box;
    BorderAlign      border_align = BorderAlign::Inside;
    BlendMode        blend_mode = BlendMode::Normal;
    bool             continuous_corners : 1 = false;
    bool             clip_children : 1 = false;
    bool             scroll_x : 1 = false;
    bool             scroll_y : 1 = false;
    bool             shrink_width : 1 = false;
    bool             shrink_height : 1 = false;
    bool             show_scrollbar : 1 = true;
    bool             stick_to_bottom : 1 = false;
    bool             focusable : 1 = false;
    bool             window_drag_passthrough : 1 = false;
    bool             geometry_recorded : 1 = false;
    bool             retain_hover : 1 = false;
    bool             keyboard_focus_ring : 1 = false;
    bool             is_virtual_list : 1 = false;
    bool             is_canvas : 1 = false;
    bool             has_cold_visual : 1 = false;
    bool             has_anim_box : 1 = false;
};
static_assert(sizeof(BoxExtra) <= 64);
inline BoxExtraCold* ensure_box_extra_cold(Arena& arena, BoxExtra* extra) noexcept {
    if (!extra) return nullptr;
    if (!extra->cold) extra->cold = arena.alloc<BoxExtraCold>();
    return extra->cold;
}

struct SplitStackEntry {
    uint32_t    id = 0;
    Axis        axis = Axis::Row;
    SplitSizing sizing = SplitSizing::Ratio;
    float       ratio = 0.5f;
    float       extent_px = 0.0f;
    float       divider_size_px = 6.0f;
    float       divider_hit_px = 8.0f;
    float       min_first_px = 120.0f;
    float       min_second_px = 120.0f;
    Color       divider_color = {};
    Color       divider_hover_color = {};
    Color       divider_active_color = {};
    Color       grip_hover_color = {};
    Color       grip_idle_color = {};
    Color       grip_active_color = {};
    bool        show_grip = true;
    float       hover_highlight_px = 0.0f;
    float       hover_t = 0.0f;
    float       active_t = 0.0f;
    bool        in_second = false;
};

struct CanvasStackEntry {
    uint32_t    id = 0;
    CanvasDesc  desc = {};
    CanvasState state = {};
    bool        in_node = false;
};

struct ImageExtra {
    const VisualLayerNode* layer = nullptr;
    ImageDesc desc = {};
};

struct RichSpanInternal {
    uint32_t text_byte_start = 0;
    uint32_t byte_start = 0;
    uint32_t byte_end = 0;
    Color    color = Color::white();
    Color    background = {};
    Color    border_color = {};
    float    font_size_px = 14.0f;
    uint16_t font_id = kFontSans;
    bool     underline = false;
    bool     strikethrough = false;
    float    letter_spacing = 0.0f;
    float    padding_x = 0.0f;
    float    bg_radius = 4.0f;
    uint32_t id = 0;
    uint16_t icon_id = kInvalidIcon;
    Color icon_color = {};
    Color hover_background = {};
    float icon_size = 0.0f;
    float icon_advance = 0.0f;
    float padding_y = 0.0f;
    bool has_wipe = false;
    Color color_end = {};
    float wipe_x = 0.0f;
    float wipe_feather_px = 0.0f;
    uint32_t layout_text_start() const noexcept { return byte_start + (icon_id != kInvalidIcon ? 1u : 0u); }
};

struct SelectableTextExtra {
    const VisualLayerNode* layer = nullptr;
    const char* full_utf8 = nullptr;
    uint32_t total_bytes = 0;
    uint32_t selectable_id = 0;
    uint32_t elem_id = 0;
    Color selection_color = {};
};

struct RichTextExtra {
    const VisualLayerNode* layer = nullptr;
    uint32_t selectable_id = 0;
    Color selection_color = {};
    RichSpanInternal* spans = nullptr;
    uint32_t          span_count = 0;
    const char*       full_utf8 = nullptr;
    uint32_t          total_bytes = 0;
    const char*       plain_utf8 = nullptr;
    uint32_t          plain_bytes = 0;
    bool              has_icon_markers = false;
    float             line_height_px = 0.0f;
    float             max_ascent_px = 0.0f;
    float             max_descent_px = 0.0f;
    AlignX            align_x = AlignX::Left;
    uint32_t          config_hash = 0;
    uint32_t          elem_id = 0;
};

inline constexpr uint32_t kClipMaskRounded = 0u;
inline constexpr uint32_t kClipMaskLinear  = 1u;
inline constexpr uint32_t kClipMaskRadial  = 2u;
inline constexpr uint32_t kClipMaskTexture = 3u;

struct alignas(16) ClipShapeGpu {
    Vec4  bounds = {};
    Vec4  radii = {};
    // meta.x = parent_index;
    // meta.y = bit0:continuous_corners | bits[1..3]:mask_kind (0..3) | bit4:invert;
    // meta.z = fade_tb_f16x2 (mask_kind==0) OR pack_f16x2(alpha_start, alpha_end) (mask_kind!=0);
    // meta.w = fade_lr_f16x2 (mask_kind==0) OR pack_f16x2(start_t, end_t) (mask_kind!=0).
    Uint4 meta = {};
    // mask_kind==1 (Linear):  (dir_x, dir_y, origin_dot, inv_len)
    // mask_kind==2 (Radial):  (cx_px, cy_px, inv_rx_px, inv_ry_px)
    // mask_kind==3 (Texture): (u0, v0, u1, v1)
    Vec4  mask_params = {};
};
static_assert(sizeof(ClipShapeGpu) == 64 && sizeof(ClipShapeGpu) % 16 == 0);

struct alignas(16) GradientStopGpu {
    uint32_t rgba8 = 0; // Packed sRGB RGBA8
    float    pos = 0.0f; // Monotonic [0, 1]
    float    p0 = 0.0f; // Stop 0 carries conic start angle (rad)
    float    p1 = 0.0f; // Reserved
};
static_assert(sizeof(GradientStopGpu) == 16 && sizeof(GradientStopGpu) % 16 == 0);

struct ClipEntry {
    Rect  rect = {};

    float radius = 0.0f;
    uint32_t shape = 0;
    bool indexed = false;
};

// Shared internal entry points.
uint32_t utf8_clamp_boundary(const char*, uint32_t, uint32_t) noexcept;
uint32_t utf8_prev_grapheme(const char*, uint32_t, uint32_t) noexcept;
uint32_t utf8_next_grapheme(const char*, uint32_t, uint32_t) noexcept;
// Locate a collapsed caret without expanding explicit, nonempty programmatic ranges.
uint32_t utf8_grapheme_start_at(const char*, uint32_t, uint32_t) noexcept;
using GraphemeSpanAt = Str (*)(const TextBuffer*, uint32_t) noexcept;
uint32_t buffer_grapheme_start_at(const TextBuffer*, uint32_t length, uint32_t scalar_offset, GraphemeSpanAt) noexcept;
uint32_t utf8_word_left(const char*, uint32_t, uint32_t) noexcept;
uint32_t utf8_word_right(const char*, uint32_t, uint32_t) noexcept;
void utf8_word_bounds_at(const char*, uint32_t, uint32_t, uint32_t*, uint32_t*) noexcept;
using LineClusterVisitor = void (*)(void*, uint32_t, uint32_t, float, float, bool) noexcept;
void measure_line_segment_x(Context*, uint16_t, const char*, uint32_t, uint32_t, uint32_t,
    float, float, bool, bool, float*, float*, float*, uint32_t = 4u,
    CaretAffinity = CaretAffinity::Automatic, LineClusterVisitor = nullptr, void* = nullptr) noexcept;
void emit_utf8_glyph_run(Context*, uint16_t, const char*, uint32_t, float, float, float,
    float, Color, float, float, float, float, const ClipEntry&, float, bool, bool, float*, float*, uint32_t = 4u,
    std::span<const TextInputHighlight> = {}, uint32_t = 0u) noexcept;
void clear_ime_composition(Context*) noexcept;
void release_os_drag_pointer(Context*) noexcept;
enum class OsDragFormat : uint8_t { Text, Files, Png };
struct OsDragOffer {
    OsDragFormat format;
    Str text = {};
    std::span<const char* const> paths = {};
    std::span<const uint8_t> png = {};
};
#if defined(SDL_PLATFORM_MACOS)
OsDragResult start_cocoa_drag(Context*, const OsDragOffer&) noexcept;
#endif
struct ScrollbarGeom;
ScrollbarGeom compute_vscrollbar_geom(const WidgetState*, bool rtl = false) noexcept;
void emit_scrollbar_overlay(Context* ctx, uint32_t widget_id, const ScrollbarGeom& sb, bool horizontal, const ClipEntry& clip, Color track_col, Color thumb_col, Color hover_col, Color drag_col, float dpi) noexcept;
void emit_code_editor_command(Context*, const CodeEditorExtra*, Rect, const ClipEntry&, float) noexcept;
void optimize_render_batches(Context*) noexcept;
Vec4 color_to_oklab_internal(Color c) noexcept;
Color color_from_oklab_internal(Vec4 laba) noexcept;

struct ClipStack {
    ClipEntry entries[kMaxClipDepth] = {};
    uint32_t  depth = 0;
    uint32_t  overflow = 0;
};

// Unified lazy PSO cache entry keyed by (GpuShaderKind, GpuBlendMode, DepthMode, TargetFmt).
struct PsoEntry {
    uint32_t                 key = 0;
    SDL_GPUGraphicsPipeline* pipe = nullptr;
};

struct BlurSplit {
    uint32_t split_batch = 0; // First batch in this glass layer (prior batches render into scene before blur)
    uint32_t split_prim = 0;  // First logical prim in this glass layer
    float    blur_radius_px = 0.0f;
    Rect     union_bounds = {};
};

inline constexpr uint32_t kMaxFilterSlices = 64u;
inline constexpr uint32_t kMaxFilterLevels = 5u; // 0: 1x, 1: 1/2, 2: 1/4, 3: 1/8, 4: 1/16

struct FilterSliceTargets {
    SDL_GPUTexture* levels[kMaxFilterLevels] = {};
};

struct FilterBlurGroup {
    const VisualLayerNode* blur_root = nullptr; // null: isolated rounded paint list, no blur pyramid
    float opacity = 1.f;
    uint32_t first_batch = 0;
    uint32_t end_batch = 0;
    uint32_t slice = 0;
    uint32_t max_level = 3;
    float    blur_px = 0.0f;
    BlendMode blend_mode = BlendMode::Normal;
    Rect     raw_bounds = {};
    bool     has_bounds = false;
    Rect     padded_bounds = {};
    ClipEntry ancestor_clip = {};
    uint32_t ancestor_clip_index = 0;
    uint32_t ancestor_clip_shape = 0;
    uint32_t ancestor_clip_depth = 1;
};

struct KawaseBlurParams {
    float off_down1;
    float off_down2;
    float off_up;
    float margin_up;
    float margin_down2;
    float margin_down1;
};

inline KawaseBlurParams etch_kawase_blur_params(float radius_px) noexcept {
    const auto clamp_k = [](float v, float lo, float hi) noexcept -> float {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    };
    const float off_down1 = clamp_k(1.0f + radius_px * 0.04f, 0.5f, 3.0f);
    const float off_down2 = clamp_k(1.0f + radius_px * 0.06f, 0.5f, 4.0f);
    const float off_up    = clamp_k(0.6f + radius_px * 0.03f, 0.5f, 2.5f);
    // Shrink scissor margins monotonically so every LOADOP_DONT_CARE pass samples strictly inside prior pass's written pixels.
    const float margin_up    = std::ceil(radius_px * 0.5f + 8.0f);
    const float margin_down2 = margin_up + std::ceil((off_up + 2.0f) * 4.0f);
    const float margin_down1 = margin_down2 + std::ceil((off_down2 + 2.0f) * 2.0f);
    return {off_down1, off_down2, off_up, margin_up, margin_down2, margin_down1};
}

inline float etch_blur_down1_margin_px(float radius_px) noexcept {
    return etch_kawase_blur_params(radius_px).margin_down1 + 2.0f;
}

SDL_GPUTexture* filter_tex_sentinel(uint32_t slice, uint32_t level) noexcept;

struct KeyEventEntry {
    uint32_t key = 0;
    uint16_t mods = 0;
    bool     repeat : 1 = false;
    bool     consumed : 1 = false;
    bool     before_focus_loss : 1 = false;
};

struct CommandChordScope {
    uint64_t focus_path, command_path;
    uint32_t focused, modal, focus_scope, focused_scope;
    bool operator==(const CommandChordScope&) const = default;
};

struct PendingCommandChord {
    uint64_t started_ms;
    uint32_t binding_revision, prefix_key;
    uint16_t prefix_mods;
    CommandChordScope scope;
};

struct TextUndoRecord {
    uint32_t offset = 0;
    uint32_t length = 0;
    uint32_t cursor = 0;
    uint32_t anchor = 0;
    uint32_t hash = 0;
};

struct TextUndoSlot {
    uint32_t       widget_id = 0;
    uint32_t       last_used_frame = 0;
    TextUndoRecord* entries = nullptr; uint32_t entries_cap = 0;
    uint32_t       head = 0;
    uint32_t       count = 0;
    uint32_t       cur = 0;
    uint32_t       write_pos = 0;
    uint32_t       bytes_used = 0;
    float          last_coalesce_sec = -10.0f;
    uint8_t        last_op_group = 0; // 0 = none/discrete, 1 = char burst, 2 = delete burst
    char* bytes = nullptr; uint32_t bytes_cap = 0;
};

SDL_GPUTexture* blur_tex_sentinel() noexcept;

inline constexpr uint32_t kMaxTreeDepth = 32u;
struct DockNode {
    bool used = false; uint32_t parent = 0; uint32_t first = 0; uint32_t second = 0;
    uint32_t split_id = 0; Axis axis = Axis::Row;
    float min_first = 120.0f; float min_second = 120.0f;
    uint32_t active = 0;
};
struct DockTabSlot {
    uint32_t id = 0; uint32_t leaf = 0; char title_inline[48] = {}; char* title_heap = nullptr; uint32_t title_cap = 0;
    uint16_t icon_id = kInvalidIcon; bool closable = false; bool open = false;
    bool pinned = false; bool dirty = false; Color badge_color = {}; uint32_t right_clicked_frame = 0u;
};
struct DockSpaceSlot {
    uint32_t id = 0; uint32_t root = 0; uint32_t split_seq = 0; uint32_t focused_leaf = 0;
    DockNode* nodes = nullptr; uint32_t node_cap = 0; DockTabSlot* tabs = nullptr; uint32_t tab_cap = 0;
};
struct DockTraverseEntry { uint32_t node_idx = 0; uint8_t phase = 0; bool split_pushed = false; };
struct DockCursor {
    DockSpaceSlot* space = nullptr; DockSpaceDesc desc = {};
    DockTraverseEntry* stack = nullptr; uint32_t traverse_cap = 0; uint32_t depth = 0;
    bool pane_open = false; uint32_t move_pane = 0; uint32_t target = 0; DockZone zone = DockZone::None; bool reorder = false; bool insert_after = false;
    uint32_t source_dock_id = 0u; SDL_Window* source_window = nullptr;
};
struct TableColumnMetrics {
    uint32_t id;
    float width, min_width, max_width;
};
struct TableMetadata {
    uint32_t id = 0;
    uint32_t frozen_columns = 0;
    PodBuf<TableColumnMetrics> columns;
    PodBuf<uint32_t> order; // Empty means source order. May be set before the first layout.

    uint32_t source_column(uint32_t visual) const noexcept {
        return order.count ? order.data[visual] : visual;
    }
};
struct TableStackEntry {
    TableDesc desc = {};
    TableColumnDesc* columns = nullptr;
    GridTrack* tracks = nullptr;
    float* col_widths = nullptr;
    uint32_t* vis_order = nullptr;
    uint32_t table_index = 0;
    uint32_t count = 0;
    uint32_t cursor_row = 0; uint32_t end_row = 0; uint32_t col_cursor = 0;
    uint32_t pinned = 0, body_first = 0, body_end = 0, trailing = 0;
    float pin_left = 0.f, pin_right = 0.f;
    bool cell_layer = false;
    Color row_bg = {};
    bool row_open = false; bool cell_open = false;
    bool span_cell_open = false;
};
struct ModalFocusScope {
    uint32_t id = 0;
    uint32_t restore = 0;
    uint32_t seen = 0;
    uint32_t container = 0;
    uint32_t pending_dismiss_focus = 0;
    uint32_t order = 0;
    int16_t z_index = 0;
};

inline constexpr uint32_t kVarListChunkSize = 256u;
struct VarVirtualListCache {
    uint32_t list_id = 0, item_count = 0, chunk_count = 0;
    float default_height = 28, gap_px = 0;
    float** chunks = nullptr;
    double* fenwick = nullptr;
    double total_stride_sum = 0;
    uint32_t last_anchor_row = 0;
    float measured_width = 0.0f;
    bool dirty = false;
    bool uncapped_heights = false;
    VirtualItemHeightFn measure_fn = nullptr;
    EtchCVirtualItemHeightFn c_measure_fn = nullptr;
    void* measure_user_data = nullptr;
};
struct ActiveVarListRecord {
    uint32_t list_id, first_index, end_index;
    ActiveVarListRecord* next;
};
void free_vlist(VarVirtualListCache* c) noexcept;

struct DesktopPopup {
    uint32_t id = 0;
    Vec2     anchor = {};
    uint32_t opened_frame = 0;
    int      selection = -1;
    int16_t  z_index = 0;
    uint32_t first_option = 0, end_option = 0;
    uint32_t parent_id = 0;
    uint32_t trigger_id = 0;
    uint32_t highlighted_id = 0;
    bool     is_combo = false;
    bool     is_sub_menu = false;
    bool     kbd_active = false;
    bool     activate_highlighted = false;
    bool     open_highlighted_sub = false;
};
struct DropRecord { uint32_t offset, length; };
struct PendingA11yAction {
    uint32_t scope = 0;
    uint32_t id = 0;
    A11yAction action = {};
    bool consumed = false;
    uint8_t age = 0;
    float number = 0;
    uint32_t length = 0;
    char* heap_text = nullptr;
    char text[1024] = {};
    const char* text_ptr() const noexcept { return heap_text ? heap_text : text; }
};
inline constexpr uint32_t kA11yIndexInitialCapacity = 32u;
struct A11yBuild { A11yNode node = {}; A11yBuild* next = nullptr; A11yBuild* parent = nullptr; uint32_t index = 0, elem_id = 0, layout_node_idx = kLayoutInvalidNode; bool has_explicit_bounds = false; bool is_cached_range = false; };
struct A11yCachedRange { A11yBuild marker = {}; const SubtreeMeta* meta = nullptr; A11yBuild* edits = nullptr; };
struct A11yIdMask {
    uint64_t low = 0u;
    uint64_t high = 0u;
};
struct A11ySnapshotRange {
    uint64_t capture_serial = 0u;
    uint32_t first = 0u;
    uint32_t parent = UINT32_MAX;
    Vec2 delta = {};
    A11yIdMask members = {};
    bool has_interaction_state = false;
};

struct A11ySnapshotReuse {
    bool order = false;
    bool roles = false;
    bool properties = false;
};

// A view never extends its owner's lifetime: window readers stay on the UI thread;
// Android readers hold the enclosing snapshot reference until their JNI read returns.
struct A11ySnapshotView {
    std::span<const A11yNode> nodes;
    std::span<const uint32_t> id_slots;
    uint32_t find_index(uint32_t id) const noexcept;
};
uint32_t a11y_id_slot_count(uint32_t node_count) noexcept;
void a11y_build_id_slots(std::span<const A11yNode> nodes, std::span<uint32_t> slots) noexcept;
A11ySnapshotView frame_a11y_snapshot(const Context* ctx, SDL_Window* window) noexcept;
struct A11yPatch { A11yOverrideDesc desc = {}; A11yPatch* next = nullptr; };
struct A11yIndexEntry { uint32_t id = 0; A11yBuild* build = nullptr; A11yPatch* patches = nullptr; A11yPatch* tail = nullptr; };
struct SelectionGroupMember {
    uint32_t    group_id = 0;
    uint32_t    element_id = 0;
    const char* text_ptr = nullptr;
    uint32_t    text_len = 0;
};

struct FrameSelectableText {
    uint32_t id;
    uint32_t text_len;
    const char* text_ptr;
    bool is_static;
};

inline constexpr float kTouchScrollSlopPx = 8.0f;
inline constexpr float kTouchLongPressSeconds = 0.45f;
inline constexpr float kTouchRubberBandFactor = 0.55f;
inline constexpr float kKeyboardCaretMargin = 12.0f;
inline constexpr float kTouchHandleHitSize = 30.0f;
inline constexpr int16_t kTouchEditOverlayZ = 210;
inline constexpr uint32_t kTouchEditOverlayTag = 0x7E0100u;

struct TextInputProperties {
    TextInputKind kind = TextInputKind::Text;
    TextCapitalization capitalization = TextCapitalization::None;
    bool autocorrect = true;
    bool multiline = false;

    bool operator==(const TextInputProperties&) const noexcept = default;
};

struct ImeNativeRecord {
    uint64_t begin_ns, end_ns;
    uint32_t owner, text_offset, text_len, clause_offset, clause_count;
};
struct ImeNativeHistory {
    PodBuf<ImeNativeRecord> events = {};
    PodBuf<char> text = {};
    PodBuf<ImeClause> clauses = {};
    uint32_t first = 0;
    void clear() noexcept { events.clear(); text.clear(); clauses.clear(); first = 0; }
};
struct ImeNativeCapture {
    PodBuf<char> utf8 = {};
    PodBuf<ImeClause> clauses = {};
    uint32_t owner = 0;
    uint64_t begin_ns = 0, end_ns = 0;
};
struct ImeDocument {
    uint32_t owner = 0, origin = 0, length = 0, selection_start = 0, selection_end = 0;
    uint64_t editor_identity = 0, editor_revision = 0;
    char local[2u * kImeContextMargin + 8u] = {};
    PodBuf<char> overflow = {};
    char* bytes() noexcept { return length < sizeof(local) ? local : overflow.data; }
    const char* bytes() const noexcept { return length < sizeof(local) ? local : overflow.data; }
};

struct WindowUiState {
    SafeAreaInsets safe_area_insets = {};
    SafeAreaInsets keyboard_insets = {};
    bool has_safe_area_override = false;
    static constexpr uint32_t kMaxPendingA11yActions = 16u;
    static constexpr uint32_t kMaxTableDepth = 8u;
    const VisualLayerNode* current_layer = nullptr;
    BoxBuildStack* box_build_stack = nullptr;
    uint32_t box_build_depth = 0u;
    bool a11y_snapshot_dirty = false;
    bool a11y_ever_queried = false;
    bool has_any_layer = false;
    bool has_anim_handoffs = false;
    Arena a11y_arena = {}; A11yNode* a11y_nodes = nullptr; uint32_t a11y_node_count = 0;
    uint32_t* a11y_parent_indices = nullptr;
    std::span<const uint32_t> a11y_id_slots{}; // Same arena and node order as a11y_nodes.
    A11ySnapshotRange* a11y_snapshot_ranges = nullptr;
    uint32_t a11y_snapshot_range_capacity = 0u; // The first unused range has first == UINT32_MAX.
    A11ySnapshotReuse a11y_snapshot_reuse = {};
    uint64_t a11y_capture_serial = 0u;
    PendingA11yAction* a11y_actions = nullptr; uint32_t a11y_action_count = 0;
    PendingA11yAction* frame_a11y_actions = nullptr; uint32_t frame_a11y_action_count = 0;

    uint32_t scrub_id = 0; float scrub_value = 0;
    float slider_grab_offset_px = 0;
    uint32_t adjustment_keys = 0;
    uint32_t drag_edit_id = 0; uint32_t drag_edit_seen_frame = 0;
    char drag_edit_buf[64] = {}; uint32_t drag_edit_len = 0;
    uint32_t drag_edit_pending_id = 0;
    char drag_edit_pending_buf[64] = {};
    struct ExternalOverlay { uint32_t id = 0; int16_t z_index = 0; bool blocks_escape = true; };
    uint32_t modal_depth = 0;
    int16_t modal_z_stack[32] = {};
    uint32_t prev_top_modal_id = 0; uint32_t top_modal_id = 0;
    int16_t prev_top_modal_z = 0; int16_t top_modal_z = 0;
    PodBuf<ExternalOverlay> external_overlays = {};
    PodBuf<ExternalOverlay> prev_external_overlays = {};
    uint32_t id_stack[32] = {}; uint32_t id_stack_depth = 0; uint32_t id_stack_overflow = 0;
    uint8_t sheet_depth = 0; bool sheet_focus_scoped[16] = {};
    DesktopPopup popups[16] = {}; uint32_t popup_count = 0; uint32_t popup_depth = 0; uint32_t popup_build_ids[16] = {};
    PodBuf<uint32_t> popup_menu_items = {}; uint32_t popup_menu_item_starts[16] = {};
    TabBarDesc tab_bars[8] = {}; uint32_t tab_bar_depth = 0;
    PodBuf<uint32_t> tab_bar_items = {}; uint32_t tab_bar_item_starts[8] = {};
    uint32_t tab_bar_focus_starts[8] = {};
    uint32_t title_bar_depth = 0;
    uint32_t menu_bar_id = 0; uint32_t menu_owner = 0; uint32_t menu_open_id = 0;
    uint32_t tooltip_target = 0; float tooltip_start = 0;
    uint32_t tooltip_prev_winner = 0; uint32_t tooltip_frame_winner = 0; uint32_t tooltip_frame_rank = 0;
    uint32_t tooltip_dismissed_target = 0;
    uint64_t tooltip_start_tick = 0; uint64_t tooltip_wake_tick = 0;

    VarVirtualListCache* vlists = nullptr;
    uint32_t vlist_cap = 0, vlist_count = 0;
    ActiveVarListRecord* active_vlists = nullptr;
    uint32_t active_vlist_count = 0;
    ModalFocusScope modal_scopes[32] = {};
    uint32_t modal_count = 0;
    uint32_t scope_order = 0;
    LayoutEngine* layout = nullptr;
    PodBuf<HitboxEntry> hitboxes = {};
    PodBuf<CachedHitboxRange> cached_hitbox_ranges = {};
    PodBuf<uint32_t> geometry_index = {};
    uint32_t geometry_scan_budget = UINT32_MAX;
    PodBuf<uint32_t> pointer_over_ids = {};
    uint32_t topmost_hovered_id = 0;
    uint32_t hovered_span_id = 0;
    uint64_t span_hitbox_bloom = 0;
    bool has_lazy_selectable = false;
    PodBuf<FrameSelectableText> frame_selectables = {};
    float last_released_drag_dist_sq = 0.0f;
    SubtreeCache subtree_cache = {};
    SubtreeMeta* subtree_capture = nullptr;
    uint32_t subtree_depth = 0;
    uint32_t* active_node_to_hitbox = nullptr;
    uint32_t active_node_to_hitbox_count = 0;
    uint32_t cached_subtree_hits = 0;
    StateMap states = {};
    PodBuf<uint32_t> scroll_inertia_ids = {};
    bool scroll_inertia_rescan = false;
    SDL_GPUTexture* scene_tex = nullptr;
    SDL_GPUTexture* blur_ping_tex = nullptr;
    SDL_GPUTexture* blur_pong_tex = nullptr;
    uint32_t blur_rt_w = 0;
    uint32_t blur_rt_h = 0;
    SDL_GPUTextureFormat blur_rt_fmt = SDL_GPU_TEXTUREFORMAT_INVALID;
    uint32_t blur_idle_frames = 0;
    uint32_t depth_idle_frames = 0;
    FilterSliceTargets* filter_slices = nullptr;
    uint32_t filter_slice_cap = 0;
    uint32_t filter_rt_w = 0;
    uint32_t filter_rt_h = 0;
    uint32_t filter_idle_frames = 0;
    uint64_t transient_gpu_deadline = 0;
    bool keyboard_focus_active = false;
    uint32_t focus_scope = 0;
    uint32_t focus_scopes[32] = {};
    uint32_t focus_scope_depth = 0;
    PendingCommandChord command_chord = {};
    PodBuf<uint32_t> command_scopes = {};
    uint32_t command_scope_overflow = 0;
    uint32_t focus_restore_stack[16] = {};
    uint32_t focus_restore_depth = 0;
    uint32_t modal_scope = 0;
    uint32_t blocked_press_focus = 0;
    bool modal_needs_focus = false;
    bool os_dragging = false;
    bool has_os_drop_pos = false;
    Vec2 os_drop_pos = {};
    Vec2 delivered_drop_pos = {};
    bool has_delivered_drop_pos = false;
    DropRecord* pending_text_drop_records = nullptr; uint32_t pending_text_drop_cap = 0;
    uint32_t pending_text_drop_count = 0;
    Str* frame_text_drops = nullptr;
    uint32_t frame_text_drop_count = 0;
    // Per-frame & input tracking
    uint32_t   viewport_w = 1280u;
    uint32_t   viewport_h = 720u;
    float      dpi_scale = 1.0f;
    bool       pixel_snap = true;
    float      min_dpi_scale = 0.0f;
    float      applied_dpi_scale = 1.0f;
    float bloom_intensity = 0, bloom_threshold = .7f;
    float      elapsed_seconds = 0.0f;
    uint32_t   frame_index = 0;
    uint32_t   prev_a11y_focus_id = 0u;

    Vec2       event_pointer_pos = {-1.0f, -1.0f};
    bool       has_event_pointer = false;
    bool       event_pointer_down = false;
    bool       event_right_down = false;
    bool       event_middle_down = false;
    bool       event_left_pressed_edge = false;
    bool       event_left_released_edge = false;
    bool       event_middle_pressed_edge = false;
    bool       event_middle_released_edge = false;
    bool       event_right_pressed_edge = false;
    bool       event_right_released_edge = false;
    Vec2       event_left_press_pos = {-1.0f, -1.0f};
    bool       has_event_left_press_pos = false;
    float      event_left_max_drag_dist_sq = 0.0f;
    Vec2       event_left_release_pos = {-1.0f, -1.0f};
    bool       has_event_left_release_pos = false;
    Vec2       event_middle_press_pos = {-1.0f, -1.0f};
    bool       has_event_middle_press_pos = false;
    uint32_t   middle_press_left_owner = 0u;
    Vec2       event_right_press_pos = {-1.0f, -1.0f};
    bool       has_event_right_press_pos = false;
    Vec2       event_right_release_pos = {-1.0f, -1.0f};
    bool       has_event_right_release_pos = false;
    Vec2       event_scroll_delta = {};
    Vec2       frame_scroll_delta = {};
    bool       prev_pointer_down = false;
    bool       prev_right_down = false;
    bool       prev_pan_button_down = false;
    Vec2       prev_pointer_pos = {-1.0f, -1.0f};
    bool       has_pointer = false, had_pointer = false;
    Vec2       pointer_delta = {};
    bool       space_down = false;
    struct PointerVelSample {
        Vec2   pos = {};
        double time_sec = 0.0;
    };
    static constexpr uint32_t kPointerVelSamples = 8u;
    PointerVelSample pointer_vel_ring[kPointerVelSamples] = {};
    uint32_t         pointer_vel_head = 0u;
    uint32_t         pointer_vel_count = 0u;
    double           pointer_clock_sec = 0.0;
    double           pointer_now_sec = 0.0;
    bool             pointer_clock_is_sdl = false;

    uint32_t    active_id = 0;
    uint32_t    focus_id = 0;
    uint32_t    pan_canvas_id = 0;
    uint32_t    marquee_canvas_id = 0;
    uint32_t    marquee_finished_canvas_id = 0;
    bool        mouse_captured = false;
    Vec2        pointer_pos = {-1.0f, -1.0f};
    bool        left_pressed_this_frame = false;
    bool        left_released_this_frame = false;
    bool        middle_pressed_this_frame = false;
    bool        middle_released_this_frame = false;
    Vec2        left_press_pos = {-1.0f, -1.0f};
    bool        has_left_press_pos = false;
    Vec2        left_release_pos = {-1.0f, -1.0f};
    bool        has_left_release_pos = false;
    Vec2        middle_press_pos = {-1.0f, -1.0f};
    bool        has_middle_press_pos = false;
    uint32_t    middle_active_id = 0u;
    Vec2        right_press_pos = {-1.0f, -1.0f};
    bool        has_right_press_pos = false;
    Vec2        right_release_pos = {-1.0f, -1.0f};
    bool        has_right_release_pos = false;
    Vec2        left_press_origin = {-1.0f, -1.0f};
    float       left_max_drag_dist_sq = 0.0f;
    bool        right_pressed_this_frame = false;
    bool        right_released_this_frame = false;
    bool        right_clicked_any_this_frame = false;
    bool        right_drag_exceeded = false;
    uint32_t    right_active_id = 0;
    Vec2        right_press_origin = {-1.0f, -1.0f};
    float       scrollbar_drag_grab_offset = 0.0f;
    uint32_t* focus_order = nullptr;
    uint32_t focus_cap = 0;
    uint32_t    focus_count = 0;
    uint32_t* prev_focus_order = nullptr;
    uint32_t    prev_focus_count = 0;
    int32_t     pending_tab_delta = 0;
    Cursor      desired_cursor = Cursor::Arrow;
    uint32_t    trace_pending = 0, trace_reasons = 0, trace_old_focus = 0, trace_handler = 0, trace_source = 0;
    uint32_t    trace_state_slot = 0, trace_binding = 0, trace_callbacks = 0, trace_state_writes = 0;
    uint64_t    trace_revision = 0;
    uint32_t    redraw_budget = 2u;
    uint32_t    active_anim_count = 0u;
    float       sim_dt = 0.0f;

    DockSpaceSlot* dock_spaces = nullptr; uint32_t dock_space_cap = 0; uint32_t dock_space_count = 0;
    DockCursor dock_cursor = {};
    PodBuf<TableMetadata> tables;
    TableStackEntry* table_stack = nullptr;
    uint32_t table_depth = 0;
    uint32_t tree_depth = 0;
    uint32_t collapsible_depth = 0;
    uint32_t collapse_depth = 0;
    bool collapse_pushed_layer[kMaxCollapsibleDepth] = {};
    SplitStackEntry* split_stack = nullptr;
    uint32_t         split_depth = 0;
    CanvasStackEntry canvas_stack[kMaxCanvasDepth] = {};
    uint32_t         canvas_depth = 0;
    Rect             last_canvas_clip_px = {};
    float            last_canvas_clip_radius_px = 0.0f;

    bool        debug_hud_open = false;
    bool        debug_wireframe_open = false;
    float       layout_us_hist[kHudHistorySamples] = {};
    uint32_t    hud_hist_cursor = 0;
    uint32_t    hud_hist_count = 0;

    uint8_t       last_mouse_clicks = 1u;
    KeyEventEntry pending_keys[kMaxKeyEventsPerFrame] = {};
    uint32_t      pending_key_count = 0;
    KeyEventEntry frame_keys[kMaxKeyEventsPerFrame] = {};
    uint32_t      frame_key_count = 0;
    uint16_t      event_key_mods = 0;
    uint16_t      frame_key_mods = 0;
    bool          pending_escape_consumed_by_ime = false;
    bool          frame_escape_consumed_by_ime = false;

    DropRecord* pending_drop_records = nullptr; uint32_t pending_drop_cap = 0;
    uint32_t      pending_drop_count = 0;
    char*         pending_drop_buf = nullptr; uint32_t pending_drop_capacity = 0;
    uint32_t      pending_drop_bytes = 0;
    Str*          frame_drops = nullptr;
    uint32_t      frame_drop_count = 0;
    char*         frame_drop_buf = nullptr;

    TextUndoSlot* undo_pool = nullptr; uint32_t undo_cap = 0;

    PendingTextOp* pending_text_ops = nullptr;
    uint32_t       pending_text_op_capacity = 0;
    struct {
        uint32_t owner, count, bytes;
    } deferred_text = {};
    uint32_t      pending_text_op_count = 0;
    char*         pending_text_utf8 = nullptr;
    uint32_t      pending_text_utf8_capacity = 0;
    uint32_t      pending_text_utf8_len = 0;

    PendingTextOp* frame_text_ops = nullptr;
    uint32_t       frame_text_op_capacity = 0;
    uint32_t      frame_text_op_count = 0;
    char*         frame_text_utf8 = nullptr;
    uint32_t      frame_text_utf8_capacity = 0;
    Str           frame_typed_text = {};

    PodBuf<char>  ime_preedit = {}; // count is UTF-8 bytes, excluding the terminator.
    PodBuf<ImeClause> ime_runs = {};
    ImeNativeCapture ime_native = {};
    ImeNativeHistory ime_history = {};
#ifdef _WIN32
    PodBuf<uint32_t> ime_imm_scratch = {};
    uint32_t ime_reconvert_owner = 0, ime_reconvert_origin = 0;
#endif
    ImeDocument ime_document = {};
    uint32_t ime_owner = 0;
    void* ime_platform_client = nullptr;
    uint32_t      ime_comp_cursor_byte = 0;
    uint32_t      ime_comp_sel_len_byte = 0;
    bool          pending_ime_comp_edited = false;
    bool          frame_ime_comp_edited = false;
    uint32_t      ime_focused_id = 0;
    uint32_t      prev_ime_focused_id = 0;
    TextInputProperties ime_properties = {};
    TextInputProperties applied_ime_properties = {};
    bool          pending_back_pressed = false;
    bool          frame_back_pressed = false;
    bool          ime_input_started = false;
    Rect          ime_cursor_logical = {};
    int32_t       ime_cursor_offset_win = 0;
    SDL_Rect      applied_ime_rect = {-1, -1, 0, 0};
    int32_t       applied_ime_cursor = -1;

    bool          caret_blink_on = true;
    uint32_t      caret_blink_cycles = 0;
    uint64_t      caret_blink_tick = 0;

    uint32_t        applied_font_revision = 0;
    uint32_t        applied_locale_hash = 0;
    LayoutDirection applied_layout_direction = LayoutDirection::Ltr;

    // Frameless Custom Window Chrome (double-buffered for SDL_HitTest callback safety)
    WindowChromeDesc chrome_desc = {};
    Rect chrome_maximize_rect = {}, pending_chrome_maximize_rect = {};
    uint32_t pending_chrome_maximize_id = 0;
    PodBuf<Rect>     chrome_drag_rects = {};
    PodBuf<Rect>     chrome_client_rects = {};
    PodBuf<Rect>     pending_chrome_drag_rects = {};
    PodBuf<uint32_t> pending_chrome_drag_ids = {};
    PodBuf<Rect>     pending_chrome_client_rects = {};

    uint64_t         seen_drag_drop_epoch = 0u;
    bool             drag_forwarded_pointer = false;

    // Transient Early-Z depth target for main render pass.
    SDL_GPUTexture*      depth_tex = nullptr;
    uint32_t             depth_w = 0, depth_h = 0;
    SDL_GPUTextureFormat depth_fmt = SDL_GPU_TEXTUREFORMAT_INVALID;

    // A11y live region announcements
    char                 a11y_announce_buf[512] = {};
    uint32_t             a11y_announce_len = 0u;
    A11yLiveMode         a11y_announce_priority = A11yLiveMode::Off;
    uint64_t             a11y_announce_seq = 0u;
    bool                 a11y_announce_dirty = false;

    // Extended pointer, pen & multi-touch state
    PointerState         pointer_state = {};
    PointerGesturePhase  gesture_phase = PointerGesturePhase::None;
    uint64_t             active_touch_ids[16] = {};
    TouchPoint           active_touch_points[16] = {};
    uint32_t             active_touch_count = 0u;
    uint32_t             touch_scroll_candidate_id = 0u;
    uint32_t             touch_scroll_active_id = 0u;
    uint32_t             long_press_triggered_id = 0u;
    uint32_t             touch_hold_id = 0u;
    uint32_t             touch_edit_overlay_owner = 0u;
    uint32_t             touch_edit_overlay_frame = 0u;
    uint32_t             touch_handle_drag_id = 0u;
    Vec2                 touch_scroll_start_pos = {};
    Vec2                 touch_scroll_last_pos = {};
    Vec2                 touch_scroll_raw_over = {};
    Vec2                 touch_pinch_center = {};
    Vec2                 touch_press_motion = {};
    Vec2                 touch_handle_grab = {};
    uint64_t             touch_hold_tick = 0u;
    float                touch_hold_sec = 0.0f;
    float                touch_pinch_prev_dist = 0.0f;
    float                touch_pinch_synth_delta = 0.0f;
    uint8_t              touch_scroll_locked_axis = 0u;
    bool                 touch_scroll_active = false;
    bool                 touch_passed_slop = false;
    bool                 touch_long_press_fired = false;
    bool                 touch_used_multiple_fingers = false;
    bool                 touch_pinch_active = false;
    bool                 native_pinch_seen = false;
    bool                 native_pinch_active = false;
    bool                 touch_release_pending = false;
    bool                 touch_release_canceled = false;
    bool                 clear_touch_pointer_next_frame = false;

    // Dock tear-off pending event
    DockTearOffEvent     pending_dock_tear_off = {};
    char                 dock_tear_off_title[128] = {};
    bool                 has_dock_tear_off = false;

    EditorExtEntry*      editor_exts = nullptr;
    uint32_t             editor_ext_count = 0u;
    uint32_t             editor_ext_cap = 0u;

    // Cross-block text selection groups (begin_selection_group / end_selection_group)
    static constexpr uint32_t kMaxSelectionGroupDepth = 16u;
    uint32_t             sel_group_stack[kMaxSelectionGroupDepth] = {};
    uint32_t             sel_group_depth = 0u;
    uint32_t             sel_group_overflow = 0u;
    PodBuf<SelectionGroupMember> sel_group_members = {};
    uint32_t             sel_group_active = 0u;
    uint32_t             sel_group_anchor_id = 0u;
    uint32_t             sel_group_anchor_byte = 0u;

    PodBuf<uint32_t> input_edge_ids = {};
    PodBuf<uint32_t> editor_borrow_ids = {};
    uint32_t pressed_state_id = 0u;
    bool input_edges_scan = false;
    bool editor_borrows_scan = false;
};

inline const TableMetadata* table_metadata(const WindowUiState& ui, uint32_t id) noexcept {
    for (auto& m : std::span(ui.tables.data, ui.tables.count)) if (m.id == id) return &m;
    return nullptr;
}
inline TableMetadata* table_metadata(WindowUiState& ui, uint32_t id) noexcept {
    return const_cast<TableMetadata*>(table_metadata(static_cast<const WindowUiState&>(ui), id));
}

struct ClaimedWindowSlot {
    SDL_Window* window = nullptr;
    bool swapchain_claimed = false;
#if defined(__APPLE__) && TARGET_OS_IPHONE
    void* keyboard_observer = nullptr;
#endif
    bool hit_test_attached = false;
    bool macos_chrome_applied = false;
    void* macos_visual_effect_view = nullptr;
    bool chrome_subclass_attached = false;
    uintptr_t native_chrome_style = 0; bool native_frame_applied = false;
    Context* chrome_context = nullptr;
    bool native_max_press = false, native_max_hover = false;
    bool dwm_attrs_initialized = false;
    bool applied_dark = false;
    uint32_t applied_border_ref = 0xFFFFFFFFu;
    WindowBackdrop applied_backdrop = WindowBackdrop::Opaque;
    uint32_t applied_corners = 0xFFFFFFFFu;
    bool applied_margins_native = false;
    WindowBackdrop applied_margins_backdrop = WindowBackdrop::Opaque;
    uint64_t z_order_seq = 0u;
    void* os_a11y = nullptr;
    WindowUiState ui = {};
};

// CPU recovery data and generational liveness belong to this context's slot.
struct ShaderSurfaceBacking;
struct ShaderSurfaceEvalState {
    uint32_t width = 1, height = 1;
    uint64_t revision = 0;
    Vec4 params[4] = {};
    SDL_GPUTexture* textures[4] = {};
};
struct ShaderSurfaceSchedule {
    // The authoritative continuous and enabled flags, indexed by stable slot.
    uint64_t continuous = 0, enabled = 0;
    static constexpr uint64_t bit(uint32_t index) noexcept { return uint64_t{1} << index; }
    uint64_t candidates() const noexcept { return continuous & enabled; }
    void set_enabled(uint32_t index, bool on) noexcept {
        if (on) enabled |= bit(index); else enabled &= ~bit(index);
    }
};
struct ShaderSurfaceSlot {
    ShaderSurfaceBacking* backing = nullptr;
    SDL_GPUShader* shader = nullptr;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    SDL_GPUTexture* texture = nullptr;
    SDL_GPUTexture* retired_tex = nullptr;
    SDL_GPUTexture* prev_texture = nullptr;
    SDL_GPUTexture* retired_prev_tex = nullptr;
    SDL_Window* window = nullptr;
    ShaderSurfaceEvalState eval = {};
    uint64_t last_render_tick = 0;
    uint64_t output_epoch = 0;
    uint64_t pending_output_epoch = 0;
    uint64_t sampled_epochs[4] = {};
    uint64_t pending_sampled_epochs[4] = {};
    uint32_t generation = 1, seen_frame = 0, num_samplers = 0;
    float max_fps = 60;
    bool sampler_mirror_repeat = false, enable_feedback = false, owner_bound = false, initialized = false, dirty = true, recorded = false, swapped_this_frame = false;
};

struct DeferredA11yEmit {
    DeferredA11yEmit* next;
    uint32_t element_id;
    uint32_t parent_layout_idx;
    uint32_t after_layout_count;
    A11yRole role;
    Str label;
    Str value_text;
    uint32_t state_flags;
    uint32_t actions_mask;
    float value_num, min_value, max_value;
    bool has_range;
    Rect bounds;
};

struct NativeVideoBridge {
    Context* ctx;
    NativeVideoDesc desc;
    LoadedTexture upload;
};
VideoSurface* open_platform_video(Context*, const NativeVideoDesc&) noexcept;
SDL_GPUTexture* media_upload_rgba(NativeVideoBridge&, const void*, uint32_t, uint32_t, uint32_t) noexcept;
void media_reset_bridge(NativeVideoBridge&, SDL_GPUDevice*) noexcept;

void media_release_device(Context*) noexcept;
void media_destroy_all(Context*) noexcept;
struct Context {
    ShaderSurfaceSlot shader_surfaces[64] = {};
    ShaderSurfaceSchedule shader_schedule = {};
    const VisualLayerNode* active_render_layer = nullptr;
    float time_scale = 1;
    float ui_zoom = 1.0f;
    float default_font_size_px = 14.0f;
    bool reduced_motion = false;
    AnimatedImage* animated_images = nullptr;
    VideoSurface* video_surfaces = nullptr;
    bool respect_system_reduced_motion = true;
    AppLifecycleState app_lifecycle = AppLifecycleState::Foreground;
    InputDensity input_density_mode = InputDensity::Auto;
    AppLifecycleFn app_lifecycle_fn = nullptr;
    EtchAppLifecycleFn c_app_lifecycle_fn = nullptr;
    void* app_lifecycle_user_data = nullptr;
    LowMemoryFn low_memory_fn = nullptr;
    EtchLowMemoryFn c_low_memory_fn = nullptr;
    void* low_memory_user_data = nullptr;
    uint64_t watched_lifecycle_timestamps[SDL_EVENT_DID_ENTER_FOREGROUND - SDL_EVENT_TERMINATING + 1] = {};
    bool pending_memory_trim = false;
    bool pending_aggressive_trim = false;
    bool trim_hinted_atlas_on_frame = false;
    A11yIndexEntry* a11y_index = nullptr; uint32_t a11y_index_cap = 0, a11y_index_count = 0;
    A11yBuild* a11y_first = nullptr; A11yBuild* a11y_last = nullptr; A11yBuild* a11y_parent = nullptr;
    DeferredA11yEmit* a11y_deferred_first = nullptr;
    DeferredA11yEmit* a11y_deferred_last = nullptr;
    A11yPatch* a11y_deferred_patch_first = nullptr;
    A11yPatch* a11y_deferred_patch_last = nullptr;
    uint32_t a11y_count = 0;
    uint32_t a11y_deferred_count = 0;
    bool a11y_has_patches = false;
    bool a11y_defer_build = false;

    WindowUiState* headless_ui = nullptr;
    WindowUiState* active_ui = nullptr;
    SDL_Window* active_window = nullptr;
    SDL_Window* draw_list_window = nullptr;
    SDL_Window* mouse_capture_window = nullptr;
    SDL_Window* ime_active_window = nullptr;
    bool in_frame = false;
    ClipShapeGpu* clip_shapes = nullptr;
    SDL_GPUTexture** clip_mask_textures = nullptr; // Parallel to clip_shapes (same capacity)
    uint32_t clip_shape_count = 1, clip_shape_capacity = 0, render_clip_index = 0, render_clip_shape = 0, render_clip_depth = 1;
    SubtreeRenderCapture* subtree_render_capture = nullptr;
    bool clip_shape_sentinel_uploaded = false;
    SDL_GPUBuffer* clip_shape_gpu = nullptr; SDL_GPUTransferBuffer* clip_shape_transfer = nullptr;
    uint32_t clip_shape_gpu_capacity = 0, clip_shape_transfer_capacity = 0;
    GradientStopGpu* grad_stops = nullptr;
    uint32_t grad_stop_count = 1, grad_stop_capacity = 0;
    bool grad_stop_sentinel_uploaded = false;
    SDL_GPUBuffer* grad_stop_gpu = nullptr; SDL_GPUTransferBuffer* grad_stop_transfer = nullptr;
    uint32_t grad_stop_gpu_capacity = 0, grad_stop_transfer_capacity = 0;
    BoxExtra* layout_draw_target = nullptr;
    float layout_draw_scale = 1;
    uint32_t wake_event_type = 0;
    SDL_Cursor* system_cursors[kCursorCount] = {};
    Cursor applied_cursor = Cursor::Arrow;

    uint64_t arena_epoch = 1u;
    uint32_t theme_epoch = 1u;
    uint32_t svg_font_revision = 0u;
    Arena         frame_arena = {};
    Context*      frame_arena_next = nullptr;
    FontAtlas     atlas = {};

    struct ShapeCacheEntry {
        uint64_t hash = 0;
        uint32_t text_off = 0;
        uint32_t text_len = 0;
        uint32_t glyph_off = 0;
        uint32_t glyph_count = 0;
        uint32_t font_revision = 0;
        uint32_t locale_hash = 0;
        uint16_t font_slot = 0;
        uint8_t  is_rtl = 0;
        uint8_t  base_rtl = 0;
        uint8_t  used = 0;
    };
    struct ShapeCacheBank {
        ShapeCacheEntry* entries = nullptr;
        ShapedGlyph*     glyphs = nullptr;
        char*            text = nullptr;
        uint32_t         entry_cap = 0;
        uint32_t         glyph_cap = 0;
        uint32_t         text_cap = 0;
        uint32_t         entry_count = 0;
        uint32_t         glyph_used = 0;
        uint32_t         text_used = 0;
        uint32_t         overflow_entries = 0;
        uint32_t         overflow_glyphs = 0;
        uint32_t         overflow_text = 0;
    };
    struct ShapeCache {
        static constexpr uint32_t kEntryCap    = 1024u;
        static constexpr uint32_t kGlyphCap    = 8192u;
        static constexpr uint32_t kTextCap     = 32768u;
        static constexpr uint32_t kMaxEntryCap = 8192u;
        static constexpr uint32_t kMaxGlyphCap = 65536u;
        static constexpr uint32_t kMaxTextCap  = 262144u;
        ShapeCacheBank banks[2] = {};
        uint32_t       active_bank = 0;
        uint32_t       font_revision = 0;
        bool           initialized = false;
    };
    ShapeCache    shape_cache = {};
    InputTypography input_typography{};
    InputLineCache input_lines{};
    uint32_t      active_ot_flags = 0u;
    const FontFeature* active_ot_features = nullptr;
    uint32_t      active_ot_feature_count = 0u;

    Prim*         prims = nullptr;
    uint8_t*      prim_aux_flags = nullptr; // Parallel 1B/prim (bits[0..1]=BlendMode, bit2=is_hollow_border)
    uint32_t      prim_aux_cap = 0;
    uint32_t      max_prims = 0;
    uint32_t      prim_count = 0;
    DrawBatch* batches = nullptr;
    uint32_t batch_cap = 0;
    uint32_t      batch_count = 0;
    BlurSplit* blur_splits = nullptr;
    uint32_t blur_split_cap = 0;
    uint32_t      blur_split_count = 0;
    bool          blur_splits_need_load_preserve = false;
    Prim*         filter_prims = nullptr;
    uint8_t*      filter_prim_aux_flags = nullptr;
    uint32_t      filter_prim_aux_cap = 0;
    uint32_t      filter_prim_cap = 0;
    uint32_t      filter_prim_count = 0;
    DrawBatch*    filter_batches = nullptr;
    uint32_t      filter_batch_cap = 0;
    uint32_t      filter_batch_count = 0;
    FilterBlurGroup* filter_groups = nullptr;
    uint32_t      filter_group_cap = 0;
    uint32_t      filter_group_count = 0;
    FilterBlurGroup* active_filter_group = nullptr;
    uint64_t      blur_dirty_grid[4] = {};
    bool          blur_dirty_valid = false;

    // Optimized spatially-reordered GPU submission buffers (keeps ctx->prims in logical emission order).
    Prim*         gpu_prims = nullptr;
    uint32_t*     gpu_prim_depths = nullptr;
    uint32_t      gpu_prim_cap = 0;
    DrawBatch*    gpu_batches = nullptr;
    uint32_t      gpu_batch_cap = 0;
    uint32_t      gpu_batch_count = 0;
    BlurSplit*    gpu_blur_splits = nullptr;
    uint32_t      gpu_blur_split_cap = 0;
    uint32_t      gpu_blur_split_count = 0;
    Arena         opt_scratch = {};
    bool          gpu_use_early_z = false;
    bool          supports_d32_depth = true;

    // GPU objects
    char gpu_driver[32] = {};
    bool enable_gpu_debug = false;
    bool prefer_high_performance_gpu = false;
    bool gpu_init_failed = false;
    bool borrowed_device = false;
    SDL_GPUShaderFormat      gpu_shader_fmt = SDL_GPU_SHADERFORMAT_INVALID;
    SDL_GPUDevice*           device = nullptr;
    SDL_Window*              window = nullptr;
    ClaimedWindowSlot** claimed_windows = nullptr;
    uint32_t claimed_window_cap = 0;
    uint32_t                 claimed_window_count = 0;
    bool                     owns_video_init = false;
    bool                     headless = false;
    SDL_GPUShader*           quad_vs_shader = nullptr;
    SDL_GPUShader*           quad_ps_shader = nullptr;
    SDL_GPUShader*           subpixel_vs_shader = nullptr;
    SDL_GPUShader*           subpixel_ps_shader = nullptr;
    SDL_GPUShader*           slug_vs_shader = nullptr;
    SDL_GPUShader*           slug_ps_shader = nullptr;
    SDL_GPUShader*           image_vs_shader = nullptr;
    SDL_GPUShader*           image_ps_shader = nullptr;
    SDL_GPUShader*           fx_vs_shader = nullptr;
    SDL_GPUShader*           fx_ps_shader = nullptr;
    SDL_GPUShader*           kawase_vs_shader = nullptr;
    SDL_GPUShader*           kawase_ps_shader = nullptr;
    SDL_GPUSampler*          linear_sampler = nullptr;
    SDL_GPUSampler*          nearest_sampler = nullptr;
    SDL_GPUSampler*          mirror_linear_sampler = nullptr;
    SDL_GPUTexture*          surface_fallback_tex = nullptr;
    uint64_t                 shader_surface_epoch = 0;
    PsoEntry*                pso_table = nullptr;
    uint32_t                 pso_count = 0;
    uint32_t                 pso_cap = 0;
    uint32_t prim_gpu_cap = 0;
    uint32_t prim_tbuf_cap = 0;
    uint32_t prim_tbuf_cursor = 0;
    SDL_GPUBuffer*           prim_gpu_buf = nullptr;
    SDL_GPUTransferBuffer*   prim_transfer_buf = nullptr;
    SDL_GPUBuffer*           prim_depth_gpu_buf = nullptr;
    SDL_GPUTransferBuffer*   prim_depth_transfer_buf = nullptr;
    uint32_t                 prim_depth_gpu_cap = 0;
    uint32_t                 prim_depth_tbuf_cap = 0;
    uint32_t                 prim_depth_tbuf_cursor = 0;
    SDL_GPUTransferBuffer*   atlas_transfer_buf = nullptr;
    uint32_t                 atlas_clean_frames = 0;
    uint32_t                 slug_clean_frames = 0;
    uint32_t                 clip_clean_frames = 0;
    uint32_t                 grad_clean_frames = 0;
    SDL_GPUTransferBuffer*   subpixel_transfer_buf = nullptr;
    uint32_t                 subpixel_tbuf_size = 0;
    SDL_GPUCommandBuffer*    texture_upload_cmd = nullptr;
    SDL_GPUTransferBuffer*   texture_upload_buf = nullptr; uint32_t texture_upload_cap = 0;
    SDL_GPUTexture**         mipmapped_textures = nullptr;
    uint32_t                 mipmapped_texture_count = 0u, mipmapped_texture_cap = 0u;
    SDL_GPUTexture**         premultiplied_textures = nullptr;
    uint32_t                 premultiplied_texture_count = 0u, premultiplied_texture_cap = 0u;
    uint32_t atlas_tbuf_size = 0;
    SDL_GPUBuffer*           slug_curve_gpu_buf = nullptr;
    uint32_t                 slug_curve_gpu_cap = 0;
    SDL_GPUBuffer*           slug_band_gpu_buf = nullptr;
    uint32_t                 slug_band_gpu_cap = 0;
    SDL_GPUTransferBuffer*   slug_curve_tbuf = nullptr;
    uint32_t                 slug_curve_tbuf_cap = 0;
    SDL_GPUTransferBuffer*   slug_band_tbuf = nullptr;
    uint32_t                 slug_band_tbuf_cap = 0;

    // Reusable offscreen target & readback buffer for render_headless_png
    SDL_GPUTexture*          headless_tex = nullptr;
    uint32_t                 headless_w = 0;
    uint32_t                 headless_h = 0;
    SDL_GPUTransferBuffer*   headless_dl_buf = nullptr;
    uint32_t                 headless_dl_size = 0;

    char*         clipboard_fallback = nullptr;
    uint32_t      clipboard_fallback_cap = 0;
    FileDialogInbox* default_dialog_inbox = nullptr;
    FileDialogInbox* dialog_inboxes = nullptr; // non-owning list; disconnected at context shutdown
    uint32_t      desktop_notification_count = 0u;
    struct Win32NotifyTagEntry {
        uint32_t tag = 0u;
        uint32_t shell_id = 0u;
    };
    bool                 win32_notify_untagged_added = false;
    void*                win32_notify_hwnd = nullptr;
    Win32NotifyTagEntry* win32_notify_tags = nullptr;
    uint32_t             win32_notify_tag_count = 0u;
    uint32_t             win32_notify_tag_cap = 0u;
    uint32_t             win32_notify_next_id = 0x45544349u;
    void*         native_menu_handle = nullptr;
    void*         native_menu_hwnd = nullptr;
    void*         native_menu_target = nullptr;
    uint32_t*     native_menu_id_map = nullptr;
    uint32_t      native_menu_id_map_count = 0u;
    uint32_t      native_menu_id_map_cap = 0u;
    bool          native_menu_subclass_attached = false;
    uint32_t      native_menu_item_count = 0u;
    uint32_t      native_menu_ring[32] = {};
    uint32_t      native_menu_head = 0u;
    uint32_t      native_menu_count = 0u;
    uint64_t      next_window_z_order = 1u;

    struct DragPayloadState {
        bool             active = false;
        bool             drop_pending = false;
        bool             accepted_this_frame = false;
        bool             drop_owner_resolved = false;
        bool             drop_outside_windows = false;
        bool             has_drop_screen_pos = false;
        bool             has_drop_logical_pos = false;
        uint32_t         source_id = 0u;
        SDL_Window*      source_window = nullptr;
        WindowUiState*   hover_ui = nullptr;
        WindowUiState*   drop_owner_ui = nullptr;
        uint64_t         drop_epoch = 0u;
        Vec2             drop_screen_pos = {};
        Vec2             drop_logical_pos = {};
        uint32_t         kind_hash = 0u;
        uint64_t         u64 = 0u;
        uint32_t         u32 = 0u;
        uint32_t         size = 0u;
        uint8_t          inline_buf[64] = {};
        uint8_t*         heap_buf = nullptr;
        uint32_t         heap_cap = 0u;
        uint32_t         label_len = 0u;
        char             label[kMaxDragLabelBytes] = {};

        void clear_drop() noexcept {
            drop_pending = false;
            accepted_this_frame = false;
            drop_owner_ui = nullptr;
            drop_owner_resolved = false;
            drop_outside_windows = false;
            has_drop_screen_pos = false;
            has_drop_logical_pos = false;
        }
    };
    DragPayloadState drag = {};
    MimeDragStorage* mime_drag = nullptr;

    uint64_t   layout_start_ticks = 0;
    SlugCurveGpu* dyn_slug_curves = nullptr;
    uint32_t dyn_slug_curve_count = 0;
    uint32_t dyn_slug_curve_cap = 0;
    SlugBandEntryGpu* dyn_slug_bands = nullptr;
    uint32_t dyn_slug_band_count = 0;
    uint32_t dyn_slug_band_cap = 0;
    SDL_GPUBuffer* dyn_slug_curve_gpu_buf = nullptr;
    uint32_t dyn_slug_curve_gpu_cap = 0;
    SDL_GPUTransferBuffer* dyn_slug_curve_tbuf = nullptr;
    uint32_t dyn_slug_curve_tbuf_cap = 0;
    SDL_GPUBuffer* dyn_slug_band_gpu_buf = nullptr;
    uint32_t dyn_slug_band_gpu_cap = 0;
    SDL_GPUTransferBuffer* dyn_slug_band_tbuf = nullptr;
    uint32_t dyn_slug_band_tbuf_cap = 0;
    FrameStats stats = {};
    static constexpr uint32_t kMaxThemeStack = 16u;
    Theme base_theme = {};
    Theme theme_stack[kMaxThemeStack] = {};
    uint32_t theme_depth = 0u;
    uint32_t theme_overflow = 0u;
    WindowRefreshFn refresh_fn = nullptr;
    void* refresh_user_data = nullptr;
    EtchCWindowRefreshFn c_refresh_fn = nullptr;
    void* c_refresh_user_data = nullptr;
    uint64_t last_refresh_ns = 0u;
    bool event_watch_attached = false;
    bool in_refresh_callback = false;
    bool enable_os_a11y = true;

    struct UiStringsStorage {
        char cut[64] = {};
        char copy[64] = {};
        char paste[64] = {};
        char select_all[64] = {};
        char undo[64] = {};
        char redo[64] = {};
        char on[64] = {};
        char off[64] = {};
        char increase[64] = {};
        char decrease[64] = {};
    };

    // System appearance & i18n preferences override
    bool has_sys_prefs_override = false;
    SystemPreferences sys_prefs_override = {};
    bool auto_sys_theme = false;
    bool auto_sys_text_scale = false;
    bool auto_sys_rtl = false;
    float effective_text_scale = 1.0f;
    LayoutDirection effective_layout_direction = LayoutDirection::Ltr;
    bool has_layout_direction_override = false;
    LayoutDirection layout_direction_override = LayoutDirection::Ltr;
    bool has_locale_override = false;
    char locale_override[32] = {};
    char effective_locale[32] = {};
    hb_language_t active_hb_lang = HB_LANGUAGE_INVALID;
    uint32_t active_locale_hash = 0u;
    UiStringsStorage ui_strings = {};

    // GPU device recovery contract & async readback
    bool gpu_device_lost = false;
    uint64_t gpu_device_generation = 0u;
    GpuDeviceResetFn gpu_reset_fn = nullptr;
    void* gpu_reset_user_data = nullptr;
    EtchCGpuResetFn c_gpu_reset_fn = nullptr;
    void* c_gpu_reset_user_data = nullptr;
    bool readback_mapped = false;
    SDL_GPUFence* async_readback_fence = nullptr;
    SDL_GPUTransferBuffer* async_readback_buf = nullptr;
    uint32_t async_readback_w = 0u;
    uint32_t async_readback_h = 0u;
    uint32_t async_readback_pitch = 0u;
    uint32_t async_readback_size = 0u;

    // Structured frame timing & memory trace
    bool trace_enabled = false;
    FrameTraceRing* trace_ring = nullptr;
    TraceCauseSink trace_sink = nullptr;
    void* trace_sink_data = nullptr;
    double trace_text_shape_us = 0.0;
    double trace_prim_build_us = 0.0;
    double trace_gpu_upload_us = 0.0;
    uint64_t trace_update_start_ticks = 0u;
    uint64_t trace_update_end_ticks = 0u;
    uint32_t trace_atlas_evictions = 0u;
    uint32_t trace_shape_hits = 0u;
    uint32_t trace_shape_misses = 0u;
    uint32_t trace_filter_passes = 0u;
    uint32_t trace_ui_draw_calls = 0u;

    CommandRegistry* commands = nullptr;
};

void init_frame_arena(Context* ctx, size_t initial_bytes) noexcept;
void destroy_frame_arena(Context* ctx) noexcept;
inline bool reserve_arena_space(Arena& arena, size_t bytes) noexcept {
    return bytes <= arena.remaining() || detail::arena_try_grow(&arena, bytes);
}


// ============================================================================
// Inline Hashing, UTF-8 & Hit Helpers
// ============================================================================

constexpr uint32_t hash_u32(uint32_t x) noexcept {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

constexpr uint64_t hash_u64(uint64_t x) noexcept {
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return x;
}

inline uint32_t fnv1a_32_step(uint32_t h, const void* data, size_t len) noexcept {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

inline uint64_t fnv1a_64(const void* data, size_t len) noexcept {
    uint64_t h = 14695981039346656037ULL;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

inline uint32_t next_utf8_codepoint(const char*& p, const char* end) noexcept {
    if (p >= end) {
        return 0u;
    }
    const uint8_t b0 = static_cast<uint8_t>(*p++);
    if (b0 < 0x80u) {
        return b0;
    }
    if ((b0 & 0xE0u) == 0xC0u) {
        if (p < end) {
            const uint8_t b1 = static_cast<uint8_t>(*p);
            if ((b1 & 0xC0u) == 0x80u) {
                ++p;
                const uint32_t cp = (uint32_t(b0 & 0x1Fu) << 6) | uint32_t(b1 & 0x3Fu);
                return (cp >= 0x80u) ? cp : 0xFFFDu;
            }
        }
        return 0xFFFDu;
    }
    if ((b0 & 0xF0u) == 0xE0u) {
        if ((end - p) >= 2) {
            const uint8_t b1 = static_cast<uint8_t>(p[0]);
            const uint8_t b2 = static_cast<uint8_t>(p[1]);
            if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
                p += 2;
                const uint32_t cp =
                    (uint32_t(b0 & 0x0Fu) << 12) | (uint32_t(b1 & 0x3Fu) << 6) | uint32_t(b2 & 0x3Fu);
                return (cp >= 0x800u && (cp < 0xD800u || cp > 0xDFFFu)) ? cp : 0xFFFDu;
            }
        }
        return 0xFFFDu;
    }
    if ((b0 & 0xF8u) == 0xF0u) {
        if ((end - p) >= 3) {
            const uint8_t b1 = static_cast<uint8_t>(p[0]);
            const uint8_t b2 = static_cast<uint8_t>(p[1]);
            const uint8_t b3 = static_cast<uint8_t>(p[2]);
            if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
                p += 3;
                const uint32_t cp = (uint32_t(b0 & 0x07u) << 18) | (uint32_t(b1 & 0x3Fu) << 12) |
                                    (uint32_t(b2 & 0x3Fu) << 6) | uint32_t(b3 & 0x3Fu);
                return (cp >= 0x10000u && cp <= 0x10FFFFu) ? cp : 0xFFFDu;
            }
        }
        return 0xFFFDu;
    }
    return 0xFFFDu;
}

inline uint32_t count_utf8_cps(const char* beg, uint32_t len) noexcept {
    const char* p = beg;
    const char* end = beg + len;
    uint32_t n = 0u;
    while (p < end) {
        (void)next_utf8_codepoint(p, end);
        ++n;
    }
    return n;
}

inline bool pointer_over_id(const WindowUiState* ui, uint32_t id) noexcept {
    if (!ui || id == 0u) return false;
    for (uint32_t i = 0; i < ui->pointer_over_ids.count; ++i) {
        if (ui->pointer_over_ids.data[i] == id) return true;
    }
    return false;
}


// ============================================================================
// Shared Internal Types & Inline Math Helpers
// ============================================================================

enum class GpuBlendMode : uint8_t {
    Opaque = 0,
    PremulAlpha = 1,
    SubpixelRgb = 2,
    PunchHole = 3,
    Additive = 4,
    Multiply = 5,
    Screen = 6,
};
enum class DepthMode : uint8_t { None = 0, WriteLess = 1, TestLess = 2 };
enum class GpuShaderKind : uint8_t {
    Quad = 0,
    Subpixel = 1,
    Slug = 2,
    Image = 3,
    Fx = 4,
    Kawase = 5,
};

inline uint16_t to_u16_round(float v) noexcept {
    if (!std::isfinite(v) || v <= 0.0f) {
        return 0u;
    }
    if (v >= 65535.0f) {
        return 65535u;
    }
    return static_cast<uint16_t>(v + 0.5f);
}

inline Rect rotated_aabb(Rect r, float angle_rad) noexcept {
    const float ac = std::fabs(std::cos(angle_rad));
    const float as = std::fabs(std::sin(angle_rad));
    const float hx = 0.5f * r.w;
    const float hy = 0.5f * r.h;
    const float ex = ac * hx + as * hy;
    const float ey = as * hx + ac * hy;
    const float cx = r.x + hx;
    const float cy = r.y + hy;
    return { cx - ex, cy - ey, 2.0f * ex, 2.0f * ey };
}

inline Rect rect_intersect(Rect a, Rect b) noexcept {
    const float x0 = (a.x > b.x) ? a.x : b.x;
    const float y0 = (a.y > b.y) ? a.y : b.y;
    const float x1 = ((a.x + a.w) < (b.x + b.w)) ? (a.x + a.w) : (b.x + b.w);
    const float y1 = ((a.y + a.h) < (b.y + b.h)) ? (a.y + a.h) : (b.y + b.h);
    if (x1 <= x0 || y1 <= y0) {
        return Rect{x0, y0, 0.0f, 0.0f};
    }
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

inline float clamp_range(float v, float lo, float hi) noexcept {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline double clamp_double(double v, double lo, double hi) noexcept {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

constexpr float min4f(float a, float b, float c, float d) noexcept {
    const float ab = (a < b) ? a : b;
    const float cd = (c < d) ? c : d;
    return (ab < cd) ? ab : cd;
}

constexpr Padding scale_padding(const Padding& p, float scale) noexcept {
    return Padding{
        .left = p.left * scale,
        .right = p.right * scale,
        .top = p.top * scale,
        .bottom = p.bottom * scale,
    };
}

constexpr Corners scale_corners_uniform(const Corners& c, float scale) noexcept {
    return Corners{
        .tl = c.tl * scale,
        .tr = c.tr * scale,
        .br = c.br * scale,
        .bl = c.bl * scale,
    };
}

inline Corners scale_corners(Corners c, float dpi) noexcept {
    return Corners{ c.tl * dpi, c.tr * dpi, c.br * dpi, c.bl * dpi };
}

constexpr Sizing scale_sizing(const Sizing& s, float scale) noexcept {
    return Sizing{
        .kind = s.kind,
        .value = (s.kind == SizingKind::Fixed) ? (s.value * scale) : s.value,
        .min = s.min * scale,
        .max = s.max * scale,
    };
}

inline float current_world_scale(const Context* ctx) noexcept {
    if (ctx && ctx->active_ui->canvas_depth > 0u) {
        const CanvasStackEntry& ce = ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u];
        if (ce.in_node && ce.state.zoom > 1e-4f) {
            return ce.state.zoom;
        }
    }
    return 1.0f;
}

constexpr SDL_SystemCursor to_sdl_system_cursor(Cursor c) noexcept {
    switch (c) {
        case Cursor::Arrow:      return SDL_SYSTEM_CURSOR_DEFAULT;
        case Cursor::Hand:       return SDL_SYSTEM_CURSOR_POINTER;
        case Cursor::IBeam:      return SDL_SYSTEM_CURSOR_TEXT;
        case Cursor::ResizeEW:   return SDL_SYSTEM_CURSOR_EW_RESIZE;
        case Cursor::ResizeNS:   return SDL_SYSTEM_CURSOR_NS_RESIZE;
        case Cursor::ResizeNWSE: return SDL_SYSTEM_CURSOR_NWSE_RESIZE;
        case Cursor::ResizeNESW: return SDL_SYSTEM_CURSOR_NESW_RESIZE;
        case Cursor::Move:       return SDL_SYSTEM_CURSOR_MOVE;
        case Cursor::NotAllowed: return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
        case Cursor::Crosshair:  return SDL_SYSTEM_CURSOR_CROSSHAIR;
    }
    return SDL_SYSTEM_CURSOR_DEFAULT;
}

constexpr uint16_t sdl_mod_to_etch(uint16_t sdl_mod) noexcept {
    uint16_t out = Mod_None;
    if ((sdl_mod & SDL_KMOD_SHIFT) != 0u) out = static_cast<uint16_t>(out | Mod_Shift);
    if ((sdl_mod & SDL_KMOD_CTRL)  != 0u) out = static_cast<uint16_t>(out | Mod_Ctrl);
    if ((sdl_mod & SDL_KMOD_ALT)   != 0u) out = static_cast<uint16_t>(out | Mod_Alt);
    if ((sdl_mod & SDL_KMOD_GUI)   != 0u) out = static_cast<uint16_t>(out | Mod_Super);
    return out;
}

constexpr uint16_t etch_mod_to_sdl(uint16_t emod) noexcept {
    uint16_t out = 0u;
    if ((emod & Mod_Shift) != 0u) out = static_cast<uint16_t>(out | SDL_KMOD_SHIFT);
    if ((emod & Mod_Ctrl)  != 0u) out = static_cast<uint16_t>(out | SDL_KMOD_CTRL);
    if ((emod & Mod_Alt)   != 0u) out = static_cast<uint16_t>(out | SDL_KMOD_ALT);
    if ((emod & Mod_Super) != 0u) out = static_cast<uint16_t>(out | SDL_KMOD_GUI);
    return out;
}

inline double sdl_event_time_sec(uint64_t ts_ns) noexcept {
    return static_cast<double>(ts_ns ? ts_ns : SDL_GetTicksNS()) * 1e-9;
}

inline uint32_t find_parent_hitbox_for_node(const Context* ctx, uint32_t node_idx) noexcept {
    if (!ctx || !ctx->active_ui->layout || !ctx->active_ui->active_node_to_hitbox) return UINT32_MAX;
    const LayoutEngine* le = ctx->active_ui->layout;
    uint32_t p = node_idx < le->nodes.count ? le->nodes.data[node_idx].parent_idx : kLayoutInvalidNode;
    while (p < ctx->active_ui->active_node_to_hitbox_count) {
        const uint32_t hb = ctx->active_ui->active_node_to_hitbox[p];
        if (hb != UINT32_MAX) return hb;
        if (le->nodes.data[p].is_floating) break;
        p = le->nodes.data[p].parent_idx;
    }
    return UINT32_MAX;
}

inline constexpr uint32_t kScrollbarXTag   = 0x53435258u;
inline constexpr uint32_t kScrollbarYTag   = 0x53435259u;
inline constexpr uint32_t kSplitDividerTag = 0x53504C54u;
inline constexpr float    kSbMargin      = 4.0f;
inline constexpr float    kSbHitWidth    = 12.0f;
inline constexpr float    kSbThumbWidth  = 6.0f;
inline constexpr float    kSbMinThumbH   = 24.0f;

struct ScrollbarGeom {
    bool  visible = false;
    Rect  hit_track = {};
    Rect  track = {};
    Rect  thumb = {};
    float travel_h = 0.0f;
};

struct TextWipeParams {
    bool enabled = false;
    Color color_end = {};
    float x0_px = 0.0f;
    float x1_px = 0.0f;
};

struct SelectionLine {
    const char* base = nullptr;
    uint32_t start = 0, end = 0, id = 0, elem_id = 0;
    Color color = {};
    const RichTextExtra* rich = nullptr;
};

inline float unpack_f16_cpu(uint16_t h) noexcept {
    const uint32_t sign_bit = (static_cast<uint32_t>(h) & 0x8000u) << 16;
    const uint32_t exp_bits = (static_cast<uint32_t>(h) >> 10) & 0x1Fu;
    const uint32_t mant_bits = static_cast<uint32_t>(h) & 0x03FFu;
    uint32_t bits = 0u;
    if (exp_bits == 0u) {
        if (mant_bits == 0u) {
            bits = sign_bit;
        } else {
            const float val = static_cast<float>(mant_bits) * (1.0f / 16777216.0f);
            return (sign_bit != 0u) ? -val : val;
        }
    } else if (exp_bits == 31u) {
        bits = sign_bit | 0x7F800000u | (mant_bits << 13);
    } else {
        bits = sign_bit | ((exp_bits + 112u) << 23) | (mant_bits << 13);
    }
    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}

inline uint16_t ot_u16(const uint8_t* p) noexcept { return static_cast<uint16_t>((uint16_t(p[0]) << 8) | p[1]); }
inline uint32_t ot_u32(const uint8_t* p) noexcept { return (uint32_t(ot_u16(p)) << 16) | ot_u16(p+2); }

struct SlugColrLayers { uint32_t first = 0, count = 0; };

struct SlugRawCurve {
    float p1x, p1y;
    float p2x, p2y;
    float p3x, p3y;
    bool implicit_close = false;
};

struct CompiledSlugShape {
    uint32_t band_offset = 0;
    uint16_t num_hbands = 0;
    uint16_t num_vbands = 0;
    bool     has_outline = false;
};

struct TextInnerGeom {
    Rect  clip_logical = {};
    float origin_x = 0.0f;
    float origin_y = 0.0f;
    float font_px = 13.0f;
    float line_h = 13.0f;
    float line_adv = 13.0f;
};

struct TextVisualPos {
    float    x = 0.0f;
    float    y = 0.0f;
    uint32_t line_idx = 0u;
};

struct WrappedSubline {
    uint32_t start = 0u;
    uint32_t end = 0u;
    uint32_t sub_idx = 0u;
    float    width_px = 0.0f;
};

struct BidiVisualStep {
    uint32_t col_byte = 0u;
    bool     moved = false;
    bool     base_rtl = false;
    CaretAffinity affinity = CaretAffinity::Automatic;
};

// ============================================================================
// Cross-TU Internal Function Declarations
// ============================================================================

// Arena, StateMap & WindowUiState lifecycle (src/etch_arena.cpp)
WindowUiState* ensure_headless_ui(Context* ctx) noexcept;
bool ensure_a11y_actions(WindowUiState* ui) noexcept;
bool ensure_frame_a11y_actions(WindowUiState* ui) noexcept;
bool ensure_table_stack(WindowUiState* ui) noexcept;
bool ensure_split_stack(WindowUiState* ui) noexcept;
void free_window_ui_cold_arrays(WindowUiState* ui) noexcept;
SDL_GPUTexture* resolve_clip_mask_texture(const Context* ctx, uint32_t clip_index) noexcept;
WindowUiState* window_ui(Context* ctx, SDL_Window* window) noexcept;
const WindowUiState* window_ui(const Context* ctx, SDL_Window* window) noexcept;
bool ensure_batch_cap_array(DrawBatch** batches, uint32_t* cap, uint32_t count) noexcept;
bool ensure_batch_cap(Context* ctx) noexcept;
bool reserve_focus(WindowUiState* ui) noexcept;
ClaimedWindowSlot* ensure_window_slot(Context* ctx, SDL_Window* win) noexcept;
bool focus_scope_contains(const WindowUiState& ui, uint32_t scope) noexcept;
bool state_map_init(StateMap* map, uint32_t capacity) noexcept;
void state_map_destroy(StateMap* map) noexcept;
WidgetState* state_map_find(StateMap* map, uint32_t key) noexcept;
bool state_is_persistent(const WidgetState& ws) noexcept;
bool state_map_prune(WindowUiState& ui, bool allow_shrink) noexcept;
WidgetState* state_map_get_or_insert(WindowUiState& ui, uint32_t key) noexcept;
void track_widget_input_edges(WindowUiState& ui, WidgetState& ws) noexcept;
void clear_widget_input_edges(WindowUiState& ui) noexcept;
void clear_pressed_widget(WindowUiState& ui) noexcept;
void track_editor_borrow(WindowUiState& ui, WidgetState& ws) noexcept;
void release_hidden_editor_borrows(WindowUiState& ui) noexcept;

// Internal test support hooks (exported inside etch.lib for tests/etch_internal_checks.cpp)
void push_prim(Context* ctx, Prim prim, SDL_GPUTexture* ext_tex = nullptr, float cull_pad_px = 2.0f,
    SDL_GPUTexture* ext_tex2 = nullptr, BlendMode explicit_blend = BlendMode::Normal, bool hollow_border = false) noexcept;
SlugGlyphEntry slug_get_glyph(FontAtlas* atlas, uint16_t slot_idx, uint32_t glyph_id) noexcept;
bool hinted_rehash(FontAtlas* a) noexcept;
bool ensure_subpixel_atlas(Context* ctx, uint32_t w, uint32_t h, uint32_t* out_x, uint32_t* out_y, uint16_t* out_shelf = nullptr) noexcept;
void maybe_gc_hinted_atlas(Context* ctx) noexcept;
uint64_t prepare_hinted_glyph_key(const FontAtlas& atlas, uint16_t slot_idx, float phys_px) noexcept;
// Borrowed until the next hinted-glyph lookup or atlas mutation.
const EmojiBitmapEntry* get_or_cache_hinted_glyph(Context* ctx, uint64_t key_prefix, uint32_t glyph_id, uint8_t x_phase) noexcept;
void undo_push_snapshot(TextUndoSlot* slot, const char* buf, uint32_t len, uint32_t cursor, uint32_t anchor, float elapsed_sec, uint8_t op_group) noexcept;
bool undo_restore(TextUndoSlot* slot, uint32_t target_cur, char* buf, uint32_t cap, uint32_t* io_len, uint32_t* io_cursor, uint32_t* io_anchor) noexcept;


// BiDi itemization & ShapeCache (src/etch_slug.cpp, src/etch_bidi.cpp)
enum BidiClass : uint8_t {
    BiL, BiR, BiAL, BiEN, BiES, BiET, BiAN, BiCS, BiNSM, BiBN, BiB, BiS, BiWS, BiON,
    BiLRE, BiLRO, BiRLE, BiRLO, BiPDF, BiLRI, BiRLI, BiFSI, BiPDI
};
struct BidiRun { uint32_t first, end; hb_script_t script; uint8_t level; };
uint8_t bidi_class(uint32_t cp) noexcept;
bool bidi_resolve_visual_runs(Context* ctx, const char* utf8, uint32_t byte_len, BidiRun** out_runs, uint32_t* out_count, uint8_t* out_base) noexcept;
std::span<const ShapedGlyph> shape_directional_run(Context* ctx, uint16_t font_id, const char* utf8, uint32_t byte_len,
    bool* out_is_rtl, hb_direction_t direction, hb_script_t script, uint32_t item_start = 0, uint32_t item_end = 0) noexcept;
std::span<const ShapedGlyph> shape_utf8_run_uncached(Context* ctx, uint16_t font_id, const char* utf8, uint32_t byte_len, bool* out_is_rtl) noexcept;
std::span<const ShapedGlyph> shape_utf8_run(Context* ctx, uint16_t font_id, const char* utf8, uint32_t byte_len, bool* out_is_rtl = nullptr) noexcept;
void shape_cache_begin_frame(Context* ctx) noexcept;

// Input & frame lifecycle (src/etch_input.cpp, src/etch_layout.cpp)
void pointer_vel_reset(WindowUiState* ui, Vec2 pos, double t_sec, bool is_sdl) noexcept;
void pointer_vel_push(WindowUiState* ui, Vec2 pos, double t_sec, bool is_sdl) noexcept;
void process_window_event(Context* ctx, const SDL_Event& event) noexcept;
void begin_bound_frame(Context* ctx, const FrameDesc& desc) noexcept;

// Platform window bridge & OS accessibility backends (src/etch_a11y_*.cpp)
ClaimedWindowSlot* find_claimed_slot(Context* ctx, SDL_Window* win) noexcept;
const ClaimedWindowSlot* find_claimed_slot(const Context* ctx, SDL_Window* win) noexcept;
bool sync_window_metrics_from_os(WindowUiState* ui, SDL_Window* window) noexcept;
bool handle_app_lifecycle_event(Context* ctx, const SDL_Event& event, bool from_watch) noexcept;
void apply_pending_memory_trim(Context* ctx) noexcept;
#if defined(__ANDROID__)
void suspend_android_swapchains(Context* ctx) noexcept;
void mobile_trigger_haptic_android(HapticStyle style) noexcept;
float mobile_query_text_scale_android() noexcept;
bool mobile_query_reduced_motion_android() noexcept;
bool mobile_query_locale_android(char* out, size_t cap) noexcept;
void mobile_android_attach_window(Context* ctx, SDL_Window* window) noexcept;
void mobile_android_detach_window(SDL_Window* window) noexcept;
#elif defined(__APPLE__) && TARGET_OS_IPHONE
void mobile_trigger_haptic_ios(HapticStyle style) noexcept;
float mobile_query_text_scale_ios() noexcept;
bool mobile_query_reduced_motion_ios() noexcept;
void mobile_ios_attach_keyboard_observer(Context* ctx, SDL_Window* window) noexcept;
void mobile_ios_detach_keyboard_observer(ClaimedWindowSlot* slot) noexcept;
#endif
void sync_window_event_watch(Context* ctx) noexcept;
void detach_window_event_watch(Context* ctx) noexcept;
void apply_platform_window_chrome(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void os_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void os_a11y_detach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void os_a11y_notify_commit(Context* ctx) noexcept;
bool os_a11y_provider_active(const Context* ctx) noexcept;
#if defined(_WIN32)
bool win32_a11y_provider_active(const Context* ctx) noexcept;
IDWriteFactory* ensure_dwrite_factory(FontAtlas* a) noexcept;
IDWriteFontFace* ensure_dwrite_face(FontAtlas* a, FontSlot* slot) noexcept;
#endif
void init_context_locale(Context* ctx) noexcept;
inline Str resolve_ui_string(const char (&buf)[64], Str fallback) noexcept {
    if (buf[0] != '\0') {
        return Str{buf, static_cast<uint32_t>(std::strlen(buf)), false};
    }
    return fallback;
}
#if defined(_WIN32)
void win32_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void win32_a11y_detach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void win32_a11y_notify_commit(Context* ctx) noexcept;
#elif defined(__APPLE__) && defined(__MACH__)
void ios_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void ios_a11y_detach_window(ClaimedWindowSlot* slot) noexcept;
void ios_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void macos_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void macos_a11y_detach_window(ClaimedWindowSlot* slot) noexcept;
void macos_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept;
#elif defined(__ANDROID__)
bool android_a11y_provider_active() noexcept;
void android_a11y_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void android_a11y_detach_window(ClaimedWindowSlot* slot) noexcept;
void android_a11y_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept;
#elif defined(__linux__)
void linux_atspi_attach_window(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void linux_atspi_detach_window(ClaimedWindowSlot* slot) noexcept;
void linux_atspi_notify_commit(Context* ctx, ClaimedWindowSlot* slot) noexcept;
#endif
bool linux_atspi_pump_events(Context* ctx) noexcept;


// Cross-TU internals (etch_a11y.cpp)
A11yIndexEntry* a11y_index(Context* ctx, uint32_t id, bool insert = false) noexcept;
A11yBuild* a11y_emit(Context* ctx, uint32_t id, A11yRole role, Str label = {}, Str value = {}, uint32_t states = 0, uint32_t actions = 0) noexcept;
void a11y_materialize_from_layout(Context* ctx) noexcept;
bool a11y_reserve_cached_subtree(Context* ctx, const SubtreeCacheEntry& entry) noexcept;
void a11y_replay_cached_subtree(Context* ctx, SubtreeMeta* meta) noexcept;
void a11y_begin(Context* ctx) noexcept;
void a11y_finish_actions(Context* ctx, bool snapshot_updated) noexcept;
bool a11y_commit_snapshot(Context* ctx) noexcept;
enum class A11yTextUnit { Scalar, Utf16 };
struct NativeA11yText {
    Str value = {}, backing = {};
    WidgetCold* edit = nullptr;
    uint32_t anchor = 0, cursor = 0;
    bool masked = false;
};
// UI-thread only. The caller owns scratch for discontiguous editor text.
NativeA11yText native_a11y_text(Context& ctx, WindowUiState& ui, const A11yNode& node,
    A11yTextUnit unit, PodBuf<char>& scratch) noexcept;
uint32_t a11y_text_offset(Str text, uint32_t byte, A11yTextUnit unit) noexcept;
bool a11y_text_byte(Str text, uint32_t offset, A11yTextUnit unit, uint32_t& byte) noexcept;
bool native_a11y_select(Context& ctx, SDL_Window* window, WindowUiState& ui, const A11yNode& node,
    NativeA11yText text, A11yTextUnit unit, uint32_t anchor, uint32_t cursor) noexcept;
inline bool a11y_table_role(A11yRole role) noexcept { return role == A11yRole::Table || role == A11yRole::Grid; }
uint32_t a11y_child_at(std::span<const A11yNode> nodes, const A11yNode& parent, uint32_t ordinal) noexcept;
struct A11yTablePosition { int row = -1, column = -1; uint32_t table_id = 0; };
A11yTablePosition a11y_table_position(std::span<const A11yNode> nodes, const A11yNode& node) noexcept;
void a11y_table_size(std::span<const A11yNode> nodes, const A11yNode& table, int& rows, int& columns) noexcept;
bool a11y_take_any(uint32_t id, uint32_t mask, PendingA11yAction* out = nullptr) noexcept;
bool a11y_take(uint32_t id, A11yAction action, PendingA11yAction* out = nullptr) noexcept;
void a11y_toggle(uint32_t id, bool* open) noexcept;
void a11y_semantic(uint32_t id, A11yRole role, Str label = {}, uint32_t states = 0, uint32_t actions = 0, float value = 0, float lo = 0, float hi = 0, Str value_text = {}) noexcept;

// Cross-TU internals (etch_containers.cpp)
VarVirtualListCache* find_vlist(WindowUiState* ui, uint32_t id) noexcept;
float vlist_height(VarVirtualListCache* c, uint32_t row) noexcept;
void update_vlist_height(Context* ctx, VarVirtualListCache* c, uint32_t row, float h) noexcept;
VarVirtualListCache* editor_vlist_find(WindowUiState* ui, uint32_t id) noexcept;
VarVirtualListCache* editor_vlist_prepare(WindowUiState* ui, uint32_t id, uint32_t count, float h, VirtualItemHeightFn fn, void* ud) noexcept;
void editor_vlist_free(VarVirtualListCache* c) noexcept;
void editor_vlist_reset(VarVirtualListCache* c) noexcept;
float editor_vlist_height(VarVirtualListCache* c, uint32_t row) noexcept;
double editor_vlist_row_top(VarVirtualListCache* c, uint32_t row) noexcept;
double editor_vlist_current_row_top(const VarVirtualListCache* c, uint32_t row) noexcept;
float editor_vlist_current_height(const VarVirtualListCache* c, uint32_t row) noexcept;
uint32_t editor_vlist_find_first_at_y(VarVirtualListCache* c, double y) noexcept;
void vlist_set_row_height_direct(VarVirtualListCache* c, uint32_t row, float h) noexcept;
bool editor_vlist_splice(VarVirtualListCache* c, uint32_t edit_line, uint32_t old_span, uint32_t new_span) noexcept;
void update_selectable_text_pointer(Context* ctx, WidgetState* ws, std::span<const LayoutCmd> cmds) noexcept;
void handle_selection_group_keys(Context* ctx) noexcept;

// Cross-TU internals (etch_emoji.cpp)
void evict_font_slot_emoji_bitmaps(FontAtlas* a, uint16_t slot_idx) noexcept;
EmojiBitmapEntry get_or_cache_bitmap_emoji(Context* ctx, uint16_t slot_idx, uint32_t glyph, float phys_px) noexcept;
void reset_hinted_atlas_cache(FontAtlas* a) noexcept;
void trim_hinted_atlas_at_frame_boundary(Context* ctx) noexcept;
void evict_font_slot_hinted_glyphs(FontAtlas* a, uint16_t slot_idx) noexcept;
void release_platform_font_face(FontSlot* slot) noexcept;
void release_platform_font_factory(FontAtlas* a) noexcept;

// Cross-TU internals (etch_gpu.cpp)
SDL_GPUGraphicsPipeline* create_graphics_pipeline(SDL_GPUDevice* device, SDL_GPUShader* vs, SDL_GPUShader* ps, SDL_GPUTextureFormat target_fmt, GpuBlendMode blend_mode, DepthMode depth_mode = DepthMode::None) noexcept;
bool ensure_kawase_shaders(Context* ctx) noexcept;
bool ensure_gpu_device(Context* ctx) noexcept;
int32_t idle_gpu_timeout(Context* ctx, uint64_t now, int32_t timeout) noexcept;

// Cross-TU internals (etch_image.cpp)
bool looks_like_svg_bytes(const uint8_t* bytes, size_t size) noexcept;
bool decode_svg_memory(const void* data, size_t size, uint32_t target_w, uint32_t target_h, float scale, DecodedImage* out) noexcept;
bool decode_image_file(const char* path, DecodedImage* out) noexcept;
void release_atlas_sprite(FontAtlas* a, uint32_t id) noexcept;
bool compact_sprite_atlas(Context* ctx) noexcept;
bool resolve_sprite_uv_rect(const Context* ctx, uint32_t id, Vec2 lo, Vec2 hi, Vec2* uv0, Vec2* uv1) noexcept;

// Cross-TU internals (etch_layout.cpp)
void emit_vector_icon_quad(Context* ctx, uint16_t icon_id, Rect target_px, Color color, const ClipEntry& clip, float angle_rad = 0.0f, Color secondary_color = Color::theme_auto(), float opacity = 1.0f, bool allow_snap = true, Color tertiary_color = Color::theme_auto(), Color quaternary_color = Color::theme_auto()) noexcept;
DrawCmdNode* append_open_box_draw_cmd(Context* ctx, bool foreground) noexcept;
Vec2 measure_multiline_text_metrics( Context* ctx, Str text, uint16_t font_id, float size, float letter_spacing, uint32_t* out_line_count, float* out_line_h) noexcept;
void emit_draw_list_command( Context* ctx, const DrawCmdNode* head, Rect box_px, const ClipEntry& clip, float dpi) noexcept;
void draw_shadow_internal( Rect rect, Corners radius, Color color, float blur, Vec2 offset = {}, bool foreground = false, bool continuous_corners = false) noexcept;

// Cross-TU internals (etch_layout_engine.cpp)
void layout_engine_reset_text_cache(LayoutEngine* le) noexcept;
LayoutEngine* layout_engine_create(LayoutMeasureTextFn measure_fn, void* user_data) noexcept;
void layout_engine_destroy(LayoutEngine* le) noexcept;
void layout_engine_set_viewport(LayoutEngine* le, float w, float h) noexcept;
Rect layout_engine_bounds(const LayoutEngine* le, uint32_t id, bool* found_out = nullptr) noexcept;
LayoutScrollData layout_engine_scroll_data(const LayoutEngine* le, uint32_t id) noexcept;
LayoutNode* layout_engine_open_node(LayoutEngine* le) noexcept;
const LayoutNode* layout_engine_find_completed_node(const LayoutEngine* le, uint32_t id) noexcept;
bool layout_engine_is_passive_container(const LayoutEngine* le, uint32_t id) noexcept;
void layout_begin(LayoutEngine* le, float viewport_w, float viewport_h) noexcept;
uint32_t layout_open(LayoutEngine* le, uint32_t explicit_id) noexcept;
void layout_configure_open(LayoutEngine* le, const LayoutNodeConfig& cfg) noexcept;
void layout_attach_open(LayoutEngine* le, uint32_t idx) noexcept;
void layout_close(LayoutEngine* le) noexcept;
uint32_t layout_open_text(LayoutEngine* le, Str text, const LayoutTextConfig& cfg, uint32_t* out_node_idx = nullptr) noexcept;
std::span<const LayoutCmd> layout_end(LayoutEngine* le) noexcept;
void layout_flush_deferred_positions(LayoutEngine* le) noexcept;
bool hitbox_rounded_contains(Rect r, float radius, Vec2 pt) noexcept;
bool hitbox_contains_point(const HitboxEntry& h, Vec2 pointer_pos) noexcept;
void hitbox_run_hit_test( const HitboxEntry* hitboxes, uint32_t count, Vec2 pointer_pos, bool has_pointer, PodBuf<uint32_t>* out_over_ids, uint32_t* out_topmost_id, uint32_t* out_hovered_span_id) noexcept;
bool hitbox_point_reaches_id( const HitboxEntry* hitboxes, uint32_t count, uint32_t id, Vec2 pos) noexcept;
uint32_t hitbox_winning_span_id( const HitboxEntry* hitboxes, uint32_t count, Vec2 pos) noexcept;
bool find_span_hitbox_bounds(const WindowUiState& ui, uint32_t element_id, Rect* out_rect) noexcept;
uint32_t hitbox_count_chain_at_point( const HitboxEntry* hitboxes, uint32_t count, Vec2 pos, uint32_t* out_span_id) noexcept;
uint32_t hitbox_fill_chain_at_point( const HitboxEntry* hitboxes, uint32_t count, Vec2 pos, uint32_t* out_ids, uint32_t out_cap, uint32_t* out_span_id) noexcept;
SubtreeCacheEntry* subtree_cache_find(SubtreeCache& cache, uint32_t id) noexcept;
void subtree_cache_evict(SubtreeCache& cache, SubtreeCacheEntry& entry) noexcept;
void subtree_cache_unaccount(SubtreeCache& cache, SubtreeCacheEntry& entry) noexcept;
bool subtree_cache_publish_bounds(SubtreeCacheEntry& entry, bool retain_layout) noexcept;
SubtreeCacheEntry* subtree_cache_get_or_create(SubtreeCache& cache, uint32_t id) noexcept;
void subtree_cache_gc(SubtreeCache& cache, uint32_t current_frame) noexcept;
bool admit_cached_layout(SubtreeCache& cache, SubtreeCacheEntry& entry, uint32_t frame) noexcept;
void subtree_cache_destroy_all(SubtreeCache& cache) noexcept;

// Cross-TU internals (etch_motion.cpp)
SpringSpec valid_spring_spec(SpringSpec spec) noexcept;
InteractionFeedback sample_feedback(Context* ctx, WidgetState& ws, SpringSpec spec) noexcept;
bool advance_motion(Context* ctx, float* pos, float* vel, float target, SpringSpec spec) noexcept;
bool advance_feedback(Context* ctx, float& pos, float& vel, float target, SpringSpec spec) noexcept;
void elevation_layers(const Theme& theme, Elevation level, ShadowLayer (&layers)[2]) noexcept;
void resolve_layer_chain(Context* ctx, const VisualLayerNode* node, float dpi) noexcept;
Rect layer_rect(Context* ctx, Rect r) noexcept;

// Cross-TU internals (etch_render_cmd.cpp)
WidgetState* resolve_canvas_owner(Context* ctx, std::span<const uint32_t> over) noexcept;
bool step_scroll_axis(float* pos, float* vel, float max_val, float decay, float step_factor) noexcept;
bool step_scroll_axis_d(double* pos, double* vel, double max_val, double decay, double step_factor) noexcept;
ScrollbarGeom compute_hscrollbar_geom(const WidgetState* ws) noexcept;
bool ensure_window_ui_layout(Context* ctx, WindowUiState* ui, float logical_w, float logical_h) noexcept;
bool etch_measure_ascii_fast_layout(Str text, const LayoutTextConfig& cfg, void* user_data, Vec2* out_unwrapped, float* out_min_w) noexcept;
Rect snap_pixel_rect(Rect r) noexcept;
ClipEntry make_box_clip(Context* ctx,const ClipEntry& parent,Rect bounds,Corners radii,bool continuous,Vec4 fade = {}) noexcept;
Vec4 box_scroll_fade(Context* ctx,const BoxExtra* extra,float dpi) noexcept;
void apply_image_fit( const Context* ctx, ImageFit fit, Vec2 source_size, uint32_t sprite_id, Rect* io_rect, Vec2* io_uv_min, Vec2* io_uv_max) noexcept;
void begin_filter_group(Context* ctx, const VisualLayerNode* blur_root, const ClipEntry& ancestor_clip, uint32_t clip_depth) noexcept;
void finalize_filter_group(Context* ctx) noexcept;
void align_border_bounds(Rect* bounds,Corners* corners,float width,BorderAlign align) noexcept;
Prim continuous_prim(Prim prim, bool enabled) noexcept;
BorderBeamStyle valid_border_beam(BorderBeamStyle s) noexcept;
void emit_border_beam(Context* ctx,Rect bounds,const ClipEntry& clip,Corners radius, const BorderBeamStyle& beam,float rim,bool continuous,float scale) noexcept;
bool has_border_sides(const BoxDesc& d) noexcept;
bool has_segmented_border(const BoxDesc& d) noexcept;
void emit_segmented_border(Context* ctx, const BoxDesc& d, Rect box, const ClipEntry& parent, float dpi) noexcept;
Prim make_multistop_or_fallback_rect_prim( Context* ctx, Rect rect, const ClipEntry& clip, const GradientDesc& grad, Color fallback_col, Corners radius, Color border_col, float border_w, bool continuous_corners, float softness = 1.0f, float angle_rad = 0.0f) noexcept;
void emit_box_background_and_shadow( Context* ctx, const BoxExtra* extra, Rect box_px, const ClipEntry& clip, float dpi) noexcept;
void emit_slug_glyph_quad(Context* ctx, uint16_t slot_idx, uint32_t glyph_id, float phys_px, float pen_x_px, float baseline_y_px, float x_offset_em, float y_offset_em, const ClipEntry& clip_px, Color tint, const TextWipeParams* wipe = nullptr) noexcept;
float emit_elided_line(Context* ctx, const char* chars, uint32_t len, uint16_t font, float size, float spacing, float start, float baseline, float max_width, const ClipEntry& clip, Color color, float dpi, const TextWipeParams* wipe = nullptr) noexcept;
SelectionLine selection_line(const LayoutCmd* cmd) noexcept;
void selection_line_geometry(Context* ctx, const LayoutCmd* cmd, const SelectionLine& line, uint32_t a, uint32_t b, float pointer_x, float* xa, float* xb, uint32_t* hit, const ClipEntry* selection_clip = nullptr, float dpi = 1.0f) noexcept;
void emit_text_command( Context* ctx, const LayoutCmd* cmd, const ClipEntry& clip, float dpi) noexcept;
WidgetState* find_scrollbar_owner(Context* ctx, uint32_t thumb_active_id) noexcept;
void apply_scrollbar_drag(WidgetState* ws, float pointer_y, float grab_offset, bool horizontal = false) noexcept;
void emit_canvas_wire_command( Context* ctx, const CanvasWireExtra* cw, Rect fallback_box_logical, const ClipEntry& clip, float dpi) noexcept;
void emit_direct_text_px( Context* ctx, const char* s, float x_logical, float y_logical, float font_px, Color tint, const ClipEntry& clip, float dpi) noexcept;
Vec2 window_to_logical_pos_for(const Context* ctx, SDL_Window* win, float wx, float wy) noexcept;
float logical_to_window_scale(const Context* ctx) noexcept;
uint32_t utf8_prev_boundary(const char* s, uint32_t len, uint32_t pos) noexcept;
uint32_t utf8_next_boundary(const char* s, uint32_t len, uint32_t pos) noexcept;
uint32_t utf8_decode_at(const char* s, uint32_t len, uint32_t pos) noexcept;

// Cross-TU internals (etch_slug.cpp)
uint16_t resolve_font_slot_idx(FontAtlas* atlas, uint16_t font_id) noexcept;
AsciiFastFont* ensure_ascii_fast_font(Context* ctx, uint16_t slot_idx, bool force_tnum = false) noexcept;
AsciiFastFont* ascii_fast_font_for_run(Context* ctx, uint16_t slot_idx, const char* utf8, uint32_t byte_len, uint32_t ot_flags_override = UINT32_MAX) noexcept;
int16_t ascii_fast_pair_kern(Context* ctx, uint16_t slot_idx, AsciiFastFont* af, uint8_t a, uint8_t b) noexcept;
bool validate_ascii_run(Context* ctx, uint16_t slot, AsciiFastFont& af, const char* text, uint32_t len) noexcept;
inline float ascii_advance_1px(const AsciiFastFont& af, float scale, const char* text, uint32_t i, uint32_t end) noexcept {
    const auto a = text[i] - AsciiFastFont::kFirst;
    if (af.has_kern_table && i + 1u < end) {
        const auto k = af.pair_kern_fu[a][text[i + 1u] - AsciiFastFont::kFirst];
        if (k) return static_cast<float>(af.adv_fu[a] + k) * scale;
    }
    return af.adv_1px[a];
}
// A single style span splits the paragraph into at most three runs. Kerning
// stops at both style edges, even when the two faces resolve to the same slot.
struct AsciiWrapStyle {
    uint32_t start = 0, end = 0;
    AsciiFastFont* font = nullptr;
    float scale_1px = 0.f, size_scale = 1.f;

    float advance(const AsciiFastFont& base, float scale, const char* text, uint32_t i, uint32_t limit) const noexcept {
        if (i < start) limit = std::min(limit, start);
        else if (i < end) return ascii_advance_1px(*font, scale_1px, text, i, std::min(limit, end)) * size_scale;
        return ascii_advance_1px(base, scale, text, i, limit);
    }
};
bool prepare_ascii_wrap_style(Context* ctx, uint16_t slot, AsciiFastFont& base, Str text, AsciiWrapStyle& style) noexcept;
float scaled_font_span_px(Context* ctx, uint16_t font_id, float logical_font_px) noexcept;
SlugColrLayers slug_get_colr_layers(const FontSlot& s, uint32_t glyph) noexcept;
void ensure_system_fallbacks_loaded(FontAtlas* atlas) noexcept;
bool font_atlas_init(FontAtlas* atlas, const char* preferred_font_path) noexcept;
void font_atlas_destroy(FontAtlas* atlas) noexcept;
CompiledSlugShape compile_slug_contours( FontAtlas* atlas, const SlugRawCurve* raw, uint32_t raw_count, float norm_min_x, float norm_min_y, float norm_span_x, float norm_span_y, Context* dynamic = nullptr) noexcept;
void maybe_gc_slug_cache(Context* ctx) noexcept;
SlugRawCurve* decode_vector_path(Context* ctx, Str svg_path_d, std::span<const PathCmd> commands, Vec4 view_box, uint32_t* count, void (*stroke_subpath)(void*, std::span<const SlugRawCurve>, Vec2, bool) noexcept = nullptr, void* stroke_data = nullptr) noexcept;
const SlugRawCurve* normalize_evenodd_contours(SlugRawCurve* raw, uint32_t* io_count, Arena* arena) noexcept;
const SlugRawCurve* expand_vector_stroke( Context* ctx, Str svg_path_d, std::span<const PathCmd> commands, const SvgStrokeDesc& stroke, float dash_on, float dash_off, float tolerance, uint32_t* out_count) noexcept;

// Cross-TU internals (etch_surface.cpp)
int32_t shader_surface_timeout(const Context* ctx, SDL_Window* window, bool all_windows, int32_t timeout) noexcept;
bool surface_texture_premultiplied(const Context* ctx, SDL_GPUTexture* texture) noexcept;
bool is_texture_premultiplied(const Context* ctx, SDL_GPUTexture* texture) noexcept;
inline float resolve_default_font_px(const Context* ctx, float requested_px) noexcept {
    if (requested_px > 0.0f) return requested_px;
    return (ctx && ctx->default_font_size_px > 0.0f) ? ctx->default_font_size_px : 14.0f;
}
bool record_shader_surfaces(Context* ctx, SDL_GPUCommandBuffer* cmd) noexcept;
void complete_shader_surfaces(Context* ctx, SDL_Window* window, bool submitted) noexcept;
void detach_shader_surface_window(Context* ctx, SDL_Window* window) noexcept;
void release_shader_surface_gpu_resources(Context* ctx) noexcept;
void release_shader_surfaces(Context* ctx) noexcept;

// Cross-TU internals (etch_text_input.cpp)
uint32_t utf8_codepoint_to_byte_offset(const char* s, uint32_t len, int32_t cp_count) noexcept;
uint8_t utf8_char_class(uint32_t cp) noexcept;
void line_bounds_at(const char* s, uint32_t len, uint32_t pos, uint32_t* out_start, uint32_t* out_end) noexcept;
bool reserve_text_ops(PendingTextOp*& ops, uint32_t& capacity, uint32_t count) noexcept;
void push_pending_text_op(Context* ctx, PendingTextOp op, Str utf8) noexcept;
void cancel_ime_composition(Context* ctx) noexcept;
void attach_ime_client(SDL_Window* window, WindowUiState& ui) noexcept;
void detach_ime_client(WindowUiState& ui) noexcept;
ImeSurroundingText ime_document_view(const WindowUiState& ui) noexcept;
char* ime_document_storage(WindowUiState& ui, uint32_t owner, uint32_t origin, uint32_t end,
    uint32_t anchor, uint32_t cursor) noexcept;
uint32_t ime_byte_from_utf16(Str text, uint32_t units) noexcept;
uint32_t ime_utf16_from_byte(Str text, uint32_t byte) noexcept;
#ifdef _WIN32
bool map_imm_clauses(ImeNativeCapture&, const uint8_t*, const uint32_t*, uint32_t) noexcept;
#endif
void begin_ime_native_capture(WindowUiState& ui) noexcept;
void accept_ime_native(WindowUiState& ui, uint64_t timestamp) noexcept;
void refresh_ime_attributes(WindowUiState& ui) noexcept;
bool ime_reselect(WindowUiState& ui, uint32_t lo, uint32_t hi) noexcept;
struct WrappedInlineInset {
    uint32_t byte_offset = 0u;
    float    width_px = 0.0f;
};
inline float wrapped_inline_inset_max_w(float wrap_w, float font_size_px, float grapheme_adv_px) noexcept {
    if (wrap_w <= 0.0f) return 0.0f;
    const float base_px = (font_size_px > 0.0f) ? font_size_px : 14.0f;
    const float min_reserve = std::fmax(base_px * 2.0f, 16.0f);
    const float reserve = (grapheme_adv_px > min_reserve) ? grapheme_adv_px : min_reserve;
    return std::fmax(0.0f, wrap_w - reserve);
}
using WrappedSublineVisitor = bool (*)(void* user_data, const WrappedSubline& sub) noexcept;
void for_each_wrapped_subline_cb(Context* ctx, uint16_t font_id, const char* s, uint32_t len, float font_size_px, float letter_spacing, bool password, uint32_t tab_width, float wrap_w, WrappedSublineVisitor emit, void* user_data, std::span<const WrappedInlineInset> insets = {}) noexcept;
template <typename Fn>
inline void for_each_wrapped_subline(Context* ctx, uint16_t font_id, const char* s, uint32_t len, float font_size_px, float letter_spacing, bool password, uint32_t tab_width, float wrap_w, Fn&& emit, std::span<const WrappedInlineInset> insets = {}) noexcept {
    auto* fn = &emit;
    auto thunk = [](void* ud, const WrappedSubline& sub) noexcept -> bool {
        return (*static_cast<decltype(fn)>(ud))(sub);
    };
    for_each_wrapped_subline_cb(ctx, font_id, s, len, font_size_px, letter_spacing, password, tab_width, wrap_w, thunk, fn, insets);
}
uint32_t count_wrapped_sublines( Context* ctx, uint16_t font_id, const char* s, uint32_t len, float font_size_px, float letter_spacing, bool password, uint32_t tab_width, float wrap_w, std::span<const WrappedInlineInset> insets = {}) noexcept;
WrappedSubline locate_wrapped_offset( Context* ctx, uint16_t font_id, const char* s, uint32_t len, uint32_t rel_offset, bool wrap_affinity, float font_size_px, float letter_spacing, bool password, uint32_t tab_width, float wrap_w, float* out_x = nullptr, std::span<const WrappedInlineInset> insets = {}, CaretAffinity affinity = CaretAffinity::Automatic) noexcept;
uint32_t hit_line_segment_x( Context* ctx, uint16_t font_id, const char* seg, uint32_t seg_len, float font_size_px, float letter_spacing, bool password, uint32_t tab_width, float local_x, bool* out_past_end = nullptr, CaretAffinity* affinity = nullptr) noexcept;
void emit_selection_bands( Context* ctx, uint16_t font_id, const char* seg, uint32_t seg_len, uint32_t sel_a, uint32_t sel_b, float base_px, float letter_spacing, bool mask_bullets, bool spacing_between_glyphs_only, uint32_t tab_width, float origin_x, float y_px, float h_px, float scroll_x, float dpi, const Rect& clip_rect, Color color, float radius_px, float nl_extra_logical) noexcept;
void emit_text_input_command( Context* ctx, const TextInputExtra* ti, Rect bounds_logical, Rect box_px, const ClipEntry& outer_clip, float dpi) noexcept;
WidgetState* find_topmost_user_element( Context* ctx, std::span<const uint32_t> over, uint32_t hovered_span_id) noexcept;
bool is_single_nonbreak_utf8_codepoint(Str ins) noexcept;
bool line_is_base_rtl(const char* line, uint32_t line_len, LayoutDirection fallback_dir = LayoutDirection::Ltr) noexcept;
bool line_has_rtl_chars(const char* line, uint32_t line_len) noexcept;
struct CaretPosition {
    uint32_t byte;
    CaretAffinity affinity = CaretAffinity::Automatic;
};

template <typename CaretAt>
inline CaretPosition collapse_visual_selection(LayoutDirection dir, Str line, uint32_t start,
    uint32_t lo, uint32_t hi, bool right, CaretAt&& caret_at) noexcept {
    const uint32_t end = start + line.length;
    if (lo >= start && hi <= end && (lo != start || hi != end)) {
        if (dir != LayoutDirection::Rtl && !line_has_rtl_chars(line.chars, line.length)) return {right ? hi : lo};
        const TextVisualPos first = caret_at(lo - start, CaretAffinity::Downstream);
        const TextVisualPos last = caret_at(hi - start, CaretAffinity::Upstream);
        if (first.line_idx == last.line_idx && first.x != last.x) {
            return right == (last.x > first.x) ? CaretPosition{hi, CaretAffinity::Upstream}
                                              : CaretPosition{lo, CaretAffinity::Downstream};
        }
    }
    return {right != line_is_base_rtl(line.chars, line.length, dir) ? hi : lo};
}
BidiVisualStep bidi_visual_step_line( Context* ctx, const char* line, uint32_t line_len, uint32_t col_byte, bool move_right, bool word_mod, CaretAffinity affinity = CaretAffinity::Automatic) noexcept;
struct TextInputMenuResult {
    uint32_t key = 0u;
    bool enter_consumed = false;
};
TextInputMenuResult text_input_menu(const TextInputDesc& d, uint32_t length, bool selection, bool can_undo, bool can_redo) noexcept;

// Cross-TU internals (etch_theme.cpp)
const Theme& active_theme(const Context* ctx) noexcept;

// Cross-TU internals (etch_trace.cpp)
void trace_record_frame(Context* ctx) noexcept;

// Cross-TU internals (etch_widgets.cpp)
bool desktop_frame(uint32_t id) noexcept;

// Cross-TU internals (etch_window.cpp)
void sync_desktop_window(SDL_Window* window, Context* ctx = nullptr) noexcept;
void shutdown_dialog_queue(Context* ctx) noexcept;
void shutdown_native_os_integration(Context* ctx) noexcept;
#if defined(_WIN32)
bool win32_notify_resolve_slot(Context* ctx, uint32_t tag, uint32_t* out_shell_id, bool* out_already_added) noexcept;
void win32_notify_commit_slot(Context* ctx, uint32_t tag, uint32_t shell_id) noexcept;
using Win32NotifyIconFn = int (*)(uint32_t message, void* nid) noexcept;
bool win32_notify_deliver_with(Context* target, void* hwnd_ptr, const DesktopNotificationDesc& desc, Win32NotifyIconFn notify_fn) noexcept;
#endif
void clear_local_clipboard_mime_store() noexcept;

template <typename Fn>
inline void for_each_prim_list(Context* ctx, Fn&& fn) noexcept {
    fn(ctx->prims, ctx->prim_count);
    if (!ctx->in_frame && ctx->gpu_batch_count != 0u) {
        fn(ctx->gpu_prims, ctx->prim_count);
    }
    fn(ctx->filter_prims, ctx->filter_prim_count);
}

// Cross-TU internals (etch_window_chrome.cpp)
void apply_win32_chrome(Context* ctx, ClaimedWindowSlot* slot) noexcept;
void detach_win32_chrome(ClaimedWindowSlot* slot) noexcept;
void macos_apply_window_backdrop(ClaimedWindowSlot* slot, WindowBackdrop backdrop, bool dark) noexcept;
void detach_macos_chrome(ClaimedWindowSlot* slot) noexcept;
bool win32_find_system_font_path(Str family_name, FontWeight weight, char* out_path, size_t out_cap, int32_t* out_face_index = nullptr) noexcept;
#if defined(__linux__) && !defined(__ANDROID__)
bool linux_fontconfig_find_family(Str family_name, FontWeight weight, char* out_path, size_t out_cap, int32_t* out_face_index) noexcept;
#endif

} // namespace etch
