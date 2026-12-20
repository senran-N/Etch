// Etch — Pure-GPU UI Engine
#ifndef ETCH_H
#define ETCH_H

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <span>
#include <type_traits>

#ifndef ETCH_VERSION_MAJOR
#define ETCH_VERSION_MAJOR 0
#define ETCH_VERSION_MINOR 3
#define ETCH_VERSION_PATCH 0
#define ETCH_VERSION_STR_DETAIL(x) #x
#define ETCH_VERSION_STR(x) ETCH_VERSION_STR_DETAIL(x)
#define ETCH_VERSION_STRING ETCH_VERSION_STR(ETCH_VERSION_MAJOR) "." ETCH_VERSION_STR(ETCH_VERSION_MINOR) "." ETCH_VERSION_STR(ETCH_VERSION_PATCH)
#endif

#ifndef ETCH_ABI_VERSION
#define ETCH_ABI_VERSION 2u
#endif

#ifndef ETCH_ASSERT
#    if defined(NDEBUG)
#        define ETCH_ASSERT(cond) do { (void)sizeof(cond); } while (0)
#    elif defined(_MSC_VER)
#        define ETCH_ASSERT(cond) do { if (!(cond)) { __debugbreak(); } } while (0)
#    elif defined(__clang__) || defined(__GNUC__)
#        define ETCH_ASSERT(cond) do { if (!(cond)) { __builtin_trap(); } } while (0)
#    else
#        define ETCH_ASSERT(cond) do { if (!(cond)) { *(volatile int*)0 = 0; } } while (0)
#    endif
#endif

#define ETCH_COUNTOF(arr) (sizeof(arr) / sizeof((arr)[0]))

// Opaque SDL3 forward declarations (avoid pulling SDL3 headers into public user code).
struct SDL_Window;
struct SDL_GPUDevice;
struct SDL_GPUTexture;
union SDL_Event;

namespace etch {

// ============================================================================
// Math, Color, Packing & String Slice PODs (Orthodox C++20 Aggregates)
// ============================================================================

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

constexpr Vec2 operator+(Vec2 a, Vec2 b) noexcept { return {a.x + b.x, a.y + b.y}; }
constexpr Vec2 operator-(Vec2 a, Vec2 b) noexcept { return {a.x - b.x, a.y - b.y}; }
constexpr Vec2 operator-(Vec2 v) noexcept { return {-v.x, -v.y}; }
constexpr Vec2 operator*(Vec2 a, float s) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2 operator*(float s, Vec2 a) noexcept { return {a.x * s, a.y * s}; }
constexpr Vec2 operator*(Vec2 a, Vec2 b) noexcept { return {a.x * b.x, a.y * b.y}; }
constexpr Vec2 operator/(Vec2 a, float s) noexcept { return {a.x / s, a.y / s}; }

#ifdef _MSC_VER
#    pragma warning(push)
#    pragma warning(disable : 4324) // Structure padded due to alignas() for GPU buffer contracts
#endif

struct alignas(16) Vec4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};
static_assert(sizeof(Vec4) == 16 && alignof(Vec4) == 16);

struct alignas(16) Uint4 {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t z = 0;
    uint32_t w = 0;
};
static_assert(sizeof(Uint4) == 16 && alignof(Uint4) == 16);

#ifdef _MSC_VER
#    pragma warning(pop)
#endif

struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr bool is_empty() const noexcept {
        return w <= 0.0f || h <= 0.0f;
    }

    constexpr bool contains(Vec2 p) const noexcept {
        return p.x >= x && p.y >= y && p.x < (x + w) && p.y < (y + h);
    }

    constexpr bool intersects(Rect o) const noexcept {
        return w > 0.0f && h > 0.0f && o.w > 0.0f && o.h > 0.0f &&
               x < (o.x + o.w) && (x + w) > o.x &&
               y < (o.y + o.h) && (y + h) > o.y;
    }
};

// Colors are authored in sRGB [0..255]. Shaders decode sRGB -> linear before alpha blending
// and stem darkening so anti-aliased edges and soft shadows remain physically accurate.
struct Color {
    static Color oklch(float L, float C, float hue_deg, float alpha = 1.0f) noexcept;
    static Color lerp_oklab(Color a, Color b, float t) noexcept;
    // Pick black or white by contrast on the given opaque sRGB background.
    static Color readable_on(Color background) noexcept;
    static float contrast(Color foreground, Color opaque_background) noexcept;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;

    static constexpr Color rgba8(uint8_t r8, uint8_t g8, uint8_t b8, uint8_t a8 = 255) noexcept {
        return {r8, g8, b8, a8};
    }

    static constexpr Color rgba(float fr, float fg, float fb, float fa = 1.0f) noexcept {
        const auto to_u8 = [](float v) constexpr noexcept -> uint8_t {
            const float clamped = (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
            return static_cast<uint8_t>(clamped * 255.0f + 0.5f);
        };
        return {to_u8(fr), to_u8(fg), to_u8(fb), to_u8(fa)};
    }

    // Format: 0xRRGGBBAA
    static constexpr Color hex(uint32_t rgba_hex) noexcept {
        return {
            static_cast<uint8_t>((rgba_hex >> 24) & 0xFFu),
            static_cast<uint8_t>((rgba_hex >> 16) & 0xFFu),
            static_cast<uint8_t>((rgba_hex >> 8) & 0xFFu),
            static_cast<uint8_t>(rgba_hex & 0xFFu),
        };
    }

    // Format: 0xRRGGBB with explicit alpha
    static constexpr Color rgb_hex(uint32_t rgb, uint8_t alpha = 255) noexcept {
        return {
            static_cast<uint8_t>((rgb >> 16) & 0xFFu),
            static_cast<uint8_t>((rgb >> 8) & 0xFFu),
            static_cast<uint8_t>(rgb & 0xFFu),
            alpha,
        };
    }

    static constexpr Color transparent() noexcept { return {0, 0, 0, 0}; }
    static constexpr Color theme_auto() noexcept { return {0xFEu, 0x00u, 0xFEu, 0x00u}; }
    static constexpr Color white(uint8_t alpha = 255) noexcept { return {255, 255, 255, alpha}; }
    static constexpr Color black(uint8_t alpha = 255) noexcept { return {0, 0, 0, alpha}; }
    constexpr bool is_theme_auto() const noexcept { return r == 0xFEu && g == 0x00u && b == 0xFEu && a == 0x00u; }

    // Little-endian R8G8B8A8 word: R in bits [0..7], G [8..15], B [16..23], A [24..31].
    constexpr uint32_t pack_rgba8() const noexcept {
        return static_cast<uint32_t>(r) |
               (static_cast<uint32_t>(g) << 8) |
               (static_cast<uint32_t>(b) << 16) |
               (static_cast<uint32_t>(a) << 24);
    }

    // Source-over compositing of straight RGBA colors; preserves RGB over transparency.
    static constexpr Color blend_over(Color under, Color over) noexcept {
        const float a = over.a / 255.0f;
        const float out = a + under.a / 255.0f * (1.0f - a);
        if (out == 0) return transparent();
        Color c = lerp(under, over, a / out);
        c.a = static_cast<uint8_t>(out * 255.0f + 0.5f);
        return c;
    }

    static constexpr Color lerp(Color a, Color b, float t) noexcept {
        const float u = (t < 0.0f) ? 0.0f : ((t > 1.0f) ? 1.0f : t);
        const auto mix_u8 = [u](uint8_t ca, uint8_t cb) constexpr noexcept -> uint8_t {
            const float fa = static_cast<float>(ca);
            const float fb = static_cast<float>(cb);
            return static_cast<uint8_t>(fa + (fb - fa) * u + 0.5f);
        };
        return {
            mix_u8(a.r, b.r),
            mix_u8(a.g, b.g),
            mix_u8(a.b, b.b),
            mix_u8(a.a, b.a),
        };
    }
};

struct Corners {
    float tl = 0.0f;
    float tr = 0.0f;
    float br = 0.0f;
    float bl = 0.0f;

    static constexpr Corners all(float r) noexcept {
        return {r, r, r, r};
    }

    static constexpr Corners concentric(Corners outer, float inset_px) noexcept {
        const auto sub = [inset_px](float r) constexpr noexcept -> float {
            const float v = r - inset_px;
            return (v > 0.0f) ? v : 0.0f;
        };
        return {sub(outer.tl), sub(outer.tr), sub(outer.br), sub(outer.bl)};
    }

    static constexpr Corners theme_auto() noexcept {
        return {-1.0f, -1.0f, -1.0f, -1.0f};
    }

    constexpr bool is_theme_auto() const noexcept {
        return tl < 0.0f && tr < 0.0f && br < 0.0f && bl < 0.0f;
    }
};

constexpr Color resolve_theme_color(Color explicit_col, Color token_col) noexcept {
    return explicit_col.is_theme_auto() ? token_col : explicit_col;
}

constexpr Corners resolve_theme_corners(Corners explicit_rad, Corners token_rad) noexcept {
    return explicit_rad.is_theme_auto() ? token_rad : explicit_rad;
}

struct Padding {
    float left = 0.0f;
    float right = 0.0f;
    float top = 0.0f;
    float bottom = 0.0f;

    static constexpr Padding all(float p) noexcept {
        return {p, p, p, p};
    }

    static constexpr Padding xy(float horizontal, float vertical) noexcept {
        return {horizontal, horizontal, vertical, vertical};
    }
};

constexpr uint32_t cstr_len(const char* s) noexcept {
    uint32_t n = 0u;
    if (s) {
        while (s[n] != '\0') {
            ++n;
        }
    }
    return n;
}

struct Str {
    const char* chars = nullptr;
    uint32_t length = 0;
    bool is_static = false;

    constexpr Str() noexcept = default;
    constexpr Str(const char* s, uint32_t len, bool stat = false) noexcept
        : chars(s), length(len), is_static(stat) {}
    constexpr Str(const char* s) noexcept
        : chars(s), length(cstr_len(s)), is_static(false) {}
};

template <size_t N>
constexpr Str str_lit(const char (&literal)[N]) noexcept {
    static_assert(N > 0);
    return Str{literal, static_cast<uint32_t>(N - 1), true};
}

constexpr Str str_cstr(const char* s) noexcept {
    return Str{s};
}

// IEEE-754 float32 -> binary16 (round-to-nearest-even), matching HLSL f16tof32().
constexpr uint16_t pack_f16(float value) noexcept {
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint32_t sign = (bits >> 16) & 0x8000u;
    const uint32_t abs_bits = bits & 0x7FFFFFFFu;

    if (abs_bits >= 0x7F800000u) {
        // Inf or quiet NaN
        return static_cast<uint16_t>(sign | ((abs_bits > 0x7F800000u) ? 0x7E00u : 0x7C00u));
    }
    if (abs_bits >= 0x47800000u) {
        // Overflow to +/-Inf
        return static_cast<uint16_t>(sign | 0x7C00u);
    }
    if (abs_bits < 0x38800000u) {
        // Subnormal or underflow to signed zero
        if (abs_bits < 0x33000000u) {
            return static_cast<uint16_t>(sign);
        }
        const uint32_t exp = abs_bits >> 23;
        const uint32_t mant = (abs_bits & 0x007FFFFFu) | 0x00800000u;
        const uint32_t total_shift = 126u - exp; // [14..24]
        const uint32_t half = 1u << (total_shift - 1u);
        const uint32_t rem = mant & ((1u << total_shift) - 1u);
        uint32_t q = mant >> total_shift;
        if (rem > half || (rem == half && (q & 1u) != 0u)) {
            ++q;
        }
        return static_cast<uint16_t>(sign | q);
    }

    const uint32_t rounding_bias = ((abs_bits >> 13) & 1u) + 0x0FFFu;
    const uint32_t biased = abs_bits + rounding_bias;
    if (biased >= 0x47800000u) {
        return static_cast<uint16_t>(sign | 0x7C00u);
    }
    return static_cast<uint16_t>(sign | ((biased - 0x38000000u) >> 13));
}

constexpr uint32_t pack_f16x2(float lo, float hi) noexcept {
    return static_cast<uint32_t>(pack_f16(lo)) |
           (static_cast<uint32_t>(pack_f16(hi)) << 16);
}

constexpr uint32_t pack_unorm16x2(float u, float v) noexcept {
    const auto to_u16 = [](float x) constexpr noexcept -> uint32_t {
        const float clamped = (x < 0.0f) ? 0.0f : ((x > 1.0f) ? 1.0f : x);
        return static_cast<uint32_t>(clamped * 65535.0f + 0.5f);
    };
    return to_u16(u) | (to_u16(v) << 16);
}

// Compile-time FNV-1a 32-bit semantic ID for cross-frame state lookup.
constexpr uint32_t id(const char* label, uint32_t seed = 0x811C9DC5u) noexcept {
    if (!label) {
        return seed ? seed : 1u;
    }
    uint32_t hash = seed;
    for (size_t i = 0; label[i] != '\0'; ++i) {
        hash ^= static_cast<uint8_t>(label[i]);
        hash *= 0x01000193u;
    }
    return hash ? hash : 1u;
}

constexpr uint32_t id_index(uint32_t base_id, uint32_t index) noexcept {
    uint32_t hash = base_id;
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        hash ^= (index >> shift) & 0xFFu;
        hash *= 0x01000193u;
    }
    return hash ? hash : 1u;
}

void push_id(uint32_t scope_id) noexcept;
void push_id(Str label) noexcept;
void pop_id() noexcept;
uint32_t scoped_id(uint32_t local_id) noexcept;
uint32_t scoped_id(Str label) noexcept;

// ============================================================================
// Frame Linear Allocator (O(1) Reset, Zero Heap Churn on Hot Path)
// ============================================================================

struct Arena;
namespace detail {
bool arena_try_grow(Arena* arena, size_t additional) noexcept;
}

struct Arena {
    uint8_t* base = nullptr;
    size_t capacity = 0;
    size_t offset = 0;
    size_t peak_offset = 0;

    void reset() noexcept {
        offset = 0;
    }

    size_t used() const noexcept {
        return offset;
    }

    size_t remaining() const noexcept {
        return (offset <= capacity) ? (capacity - offset) : 0;
    }

    size_t mark() const noexcept {
        return offset;
    }

    void rewind(size_t saved_mark) noexcept {
        ETCH_ASSERT(saved_mark <= offset);
        if (saved_mark <= offset) {
            offset = saved_mark;
        }
    }

    // Aligns the actual returned address (base + offset) to a power-of-two boundary.
    void* alloc_bytes(size_t size, size_t align = 16) noexcept {
        ETCH_ASSERT(align != 0 && (align & (align - 1)) == 0);
        if (!base || size == 0 || offset > capacity) {
            return nullptr;
        }
        const uintptr_t cur_addr = reinterpret_cast<uintptr_t>(base) + offset;
        const uintptr_t mask = static_cast<uintptr_t>(align - 1);
        const uintptr_t aligned_addr = (cur_addr + mask) & ~mask;
        const size_t pad = static_cast<size_t>(aligned_addr - cur_addr);
        const size_t available = capacity - offset;
        if (pad > available || size > available - pad) {
            if (size > SIZE_MAX - pad || !detail::arena_try_grow(this, pad + size)) {
                peak_offset = capacity;
                return nullptr;
            }
        }
        offset += pad + size;
        if (offset > peak_offset) {
            peak_offset = offset;
        }
        return reinterpret_cast<void*>(aligned_addr);
    }

    template <typename T>
    T* alloc(size_t count = 1) noexcept {
        static_assert(std::is_trivially_destructible_v<T>, "Arena::alloc requires trivially destructible T");
        if (count == 0 || count > (SIZE_MAX / sizeof(T))) {
            return nullptr;
        }
        const size_t total = count * sizeof(T);
        void* ptr = alloc_bytes(total, alignof(T));
        if (ptr) {
            std::memset(ptr, 0, total);
        }
        return static_cast<T*>(ptr);
    }

    template <typename T>
    T* alloc_uninit(size_t count = 1) noexcept {
        static_assert(std::is_trivially_copyable_v<T>, "Arena::alloc_uninit requires trivially copyable T");
        if (count == 0 || count > (SIZE_MAX / sizeof(T))) {
            return nullptr;
        }
        return static_cast<T*>(alloc_bytes(count * sizeof(T), alignof(T)));
    }

    template <typename T>
    std::span<T> alloc_span(size_t count) noexcept {
        if (count == 0) {
            return {};
        }
        T* ptr = alloc<T>(count);
        return ptr ? std::span<T>(ptr, count) : std::span<T>{};
    }

    Str push_str(const char* s, size_t len) noexcept {
        if (!s || len == 0 || len > 0xFFFFFFFFu) {
            return {};
        }
        char* dst = static_cast<char*>(alloc_bytes(len + 1, 1));
        if (!dst) {
            return {};
        }
        std::memcpy(dst, s, len);
        dst[len] = '\0';
        return Str{dst, static_cast<uint32_t>(len), false};
    }
};

inline Arena arena_from_buffer(void* buffer, size_t capacity_bytes) noexcept {
    return Arena{
        .base = static_cast<uint8_t*>(buffer),
        .capacity = buffer ? capacity_bytes : 0,
        .offset = 0,
        .peak_offset = 0,
    };
}

Arena arena_create(size_t capacity_bytes) noexcept;
void arena_destroy(Arena* arena) noexcept;

// ============================================================================
// GPU Batch Primitive & Uniform Contracts (Strict 16B Alignment, 64B Prim)
// ============================================================================
// Coordinate contract: all bounds, clip rects, radii, border widths, and blur
// radii stored in Prim are expressed in physical framebuffer pixels.
// Color contract: RGBA8 words store sRGB values; shaders decode sRGB -> linear.

enum class PrimKind : uint8_t {
    Rect = 0,
    Shadow = 1,
    Glyph = 2,
    Texture = 3,
    SlugGlyph = 4,
    BlurGlass = 5,
    CanvasGrid = 6,
    BezierWire = 7,
    RingArc = 8,
    SlugFill = 9,
    RotatedRect = 10,
    MeshGrad = 11,
    BorderBeam = 12,
    PunchHole = 13,
    LayerBlur = 14,
};

enum PrimFlags : uint8_t {
    PrimFlag_None = 0,
    PrimFlag_LinearGrad = 1 << 0,
    PrimFlag_RadialGrad = 1 << 1,
    PrimFlag_RoundedClip = 1 << 2,
    PrimFlag_Premultiplied = 1 << 3,
    PrimFlag_StemDarken = 1 << 4,
    PrimFlag_RoundCap = 1 << 5,
    PrimFlag_Continuous = 1 << 5, // Rect/Shadow/BlurGlass superellipse corners.
    PrimFlag_TextClip = 1 << 5, // Glyph/emoji style.zw hold a secondary horizontal clip.
};

#ifdef _MSC_VER
#    pragma warning(push)
#    pragma warning(disable : 4324) // Structure padded due to alignas() for GPU buffer contracts
#endif

// Matches HLSL StructuredBuffer<Prim> layout in shaders/etch_common.hlsli (strictly 64 bytes = 4 x 16B).
//
//   struct Prim {
//       float4 bounds;   // xy = top-left px, zw = width, height px
//       float4 clip;     // xy = clip min px, zw = clip max px
//       uint4  payload;  // xy = uv0/uv1 (UNORM16x2) OR (color1 RGBA8, f16x2 grad_dir); zw = f16x2 radii
//       uint4  style;    // x = header [kind:4 | flags:6 | tex_slot:4 | clip_index_hi:4 | indexed_clip:1 | continuous_clip:1 | clip_r_q2_or_index_lo:12];
//                        // y = color0 sRGB RGBA8; z = border sRGB RGBA8; w = f16x2(border_width, softness)
//   };
struct alignas(16) Prim {
    Vec4 bounds = {};
    Vec4 clip = {};
    Uint4 payload = {};
    Uint4 style = {};

    static constexpr uint32_t pack_header(
        PrimKind kind,
        uint8_t flags = PrimFlag_None,
        uint16_t tex_slot = 0,
        float clip_radius_px = 0.0f) noexcept
    {
        // Negative radius selects continuous clipping; bit 19 is independent of the texture slot.
        const float magnitude = clip_radius_px < 0 ? -clip_radius_px : clip_radius_px;
        const float clamped_r = magnitude > 1023.75f ? 1023.75f : magnitude;
        const uint32_t clip_r_q2 = static_cast<uint32_t>(clamped_r * 4.0f + 0.5f) & 0xFFFu;
        return (static_cast<uint32_t>(kind) & 0xFu) |
               ((static_cast<uint32_t>(flags) & 0x3Fu) << 4) |
               ((static_cast<uint32_t>(tex_slot) & 0xFu) << 10) |
               (clip_radius_px < 0 ? (1u << 19) : 0u) |
               (clip_r_q2 << 20);
    }

    static constexpr Prim make_rect(
        Rect rect,
        Rect clip_rect,
        Color fill,
        Corners radius = {},
        Color border_color = {},
        float border_width = 0.0f,
        float softness = 1.0f,
        float clip_radius = 0.0f) noexcept
    {
        const uint8_t flags = (clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None;
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {0u, 0u, pack_f16x2(radius.tl, radius.tr), pack_f16x2(radius.br, radius.bl)},
            .style = {
                pack_header(PrimKind::Rect, flags, 0, clip_radius),
                fill.pack_rgba8(),
                border_color.pack_rgba8(),
                pack_f16x2(border_width, softness),
            },
        };
    }

    static constexpr Prim make_multistop_gradient_rect(
        Rect rect,
        Rect clip_rect,
        uint32_t stop_offset,
        uint8_t stop_count,
        uint8_t grad_kind,
        bool oklab,
        Vec2 param_xy,
        Color fallback_color = {},
        Corners radius = {},
        Color border_color = {},
        float border_width = 0.0f,
        float clip_radius = 0.0f,
        float softness = 1.0f) noexcept
    {
        const uint8_t clip_flag = (clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None;
        const uint32_t meta = (stop_offset & 0xFFFFu) |
                              ((static_cast<uint32_t>(stop_count) & 0xFu) << 16) |
                              ((static_cast<uint32_t>(grad_kind) & 0x3u) << 20) |
                              (oklab ? (1u << 22) : 0u);
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                meta,
                pack_f16x2(param_xy.x, param_xy.y),
                pack_f16x2(radius.tl, radius.tr),
                pack_f16x2(radius.br, radius.bl),
            },
            .style = {
                pack_header(PrimKind::Rect, static_cast<uint8_t>(PrimFlag_LinearGrad | PrimFlag_RadialGrad | clip_flag), 0, clip_radius),
                fallback_color.pack_rgba8(),
                border_color.pack_rgba8(),
                pack_f16x2(border_width, softness),
            },
        };
    }

    static constexpr Prim make_mesh_grad(Rect rect, Rect clip_rect,
        Color tl, Color tr, Color br, Color bl, Corners radius = {},
        bool oklab = true, float grain = 0, float phase = 0, bool continuous = false, float clip_radius = 0) noexcept {
        return {.bounds={rect.x,rect.y,rect.w,rect.h},
            .clip={clip_rect.x,clip_rect.y,clip_rect.x+clip_rect.w,clip_rect.y+clip_rect.h},
            .payload={br.pack_rgba8(),bl.pack_rgba8(),pack_f16x2(radius.tl,radius.tr),pack_f16x2(radius.br,radius.bl)},
            .style={pack_header(PrimKind::MeshGrad,uint8_t((oklab ? 1u : 0u)|(continuous ? uint8_t(PrimFlag_Continuous) : 0u)|(clip_radius!=0 ? uint8_t(PrimFlag_RoundedClip) : 0u)),0,clip_radius),
                tl.pack_rgba8(),tr.pack_rgba8(),pack_f16x2(grain,phase)}};
    }

    static constexpr Prim make_punch_hole(Rect rect, Rect clip_rect, Corners radius = {},
        float softness = 1, bool continuous = false, float clip_radius = 0) noexcept {
        return {.bounds={rect.x,rect.y,rect.w,rect.h},
            .clip={clip_rect.x,clip_rect.y,clip_rect.x+clip_rect.w,clip_rect.y+clip_rect.h},
            .payload={0,0,pack_f16x2(radius.tl,radius.tr),pack_f16x2(radius.br,radius.bl)},
            .style={pack_header(PrimKind::PunchHole,uint8_t((continuous ? uint8_t(PrimFlag_Continuous) : 0u)|(clip_radius!=0 ? uint8_t(PrimFlag_RoundedClip) : 0u)),0,clip_radius),
                Color::white().pack_rgba8(),0,pack_f16x2(0,softness)}};
    }

    static constexpr Prim make_border_beam(Rect rect, Rect clip_rect, Color color, Color base_color,
        Corners radius = {}, float width = 1.5f, float angle_rad = 0, float sweep_fraction = .25f,
        float glow_px = 0, float top_rim_alpha = 0, float softness = 1, bool symmetric_dual = false,
        bool continuous = false, float clip_radius = 0) noexcept {
        return {.bounds={rect.x,rect.y,rect.w,rect.h},
            .clip={clip_rect.x,clip_rect.y,clip_rect.x+clip_rect.w,clip_rect.y+clip_rect.h},
            .payload={pack_f16x2(angle_rad,sweep_fraction),pack_f16x2(width,glow_px),pack_f16x2(radius.tl,radius.tr),pack_f16x2(radius.br,radius.bl)},
            .style={pack_header(PrimKind::BorderBeam,uint8_t((symmetric_dual ? 1u : 0u)|(top_rim_alpha>0 ? 2u : 0u)|(continuous ? uint8_t(PrimFlag_Continuous) : 0u)|(clip_radius!=0 ? uint8_t(PrimFlag_RoundedClip) : 0u)),0,clip_radius),
                color.pack_rgba8(),base_color.pack_rgba8(),pack_f16x2(top_rim_alpha,softness)}};
    }

    static constexpr Prim make_shadow(
        Rect rect,
        Rect clip_rect,
        Color shadow_color,
        Corners radius = {},
        float blur_radius = 12.0f,
        float clip_radius = 0.0f, Vec2 offset = {}, float spread = 0.0f, bool inset = false) noexcept
    {
        if (inset) {
            const uint8_t flags = static_cast<uint8_t>(PrimFlag_LinearGrad | ((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None));
            return Prim{
                .bounds = {rect.x, rect.y, rect.w, rect.h},
                .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
                .payload = {
                    pack_f16x2(offset.x, offset.y),
                    pack_f16x2(spread, 0.0f),
                    pack_f16x2(radius.tl, radius.tr),
                    pack_f16x2(radius.br, radius.bl),
                },
                .style = {
                    pack_header(PrimKind::Shadow, flags, 0, clip_radius),
                    shadow_color.pack_rgba8(),
                    0u,
                    pack_f16x2(0.0f, blur_radius),
                },
            };
        }
        radius = {radius.tl + spread > 0 ? radius.tl + spread : 0, radius.tr + spread > 0 ? radius.tr + spread : 0,
            radius.br + spread > 0 ? radius.br + spread : 0, radius.bl + spread > 0 ? radius.bl + spread : 0};
        const uint8_t flags = (clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None;
        return Prim{
            .bounds = {rect.x + offset.x - spread, rect.y + offset.y - spread, rect.w + 2 * spread, rect.h + 2 * spread},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                pack_f16x2(offset.x, offset.y),
                pack_f16x2(spread, 0.0f),
                pack_f16x2(radius.tl, radius.tr),
                pack_f16x2(radius.br, radius.bl),
            },
            .style = {
                pack_header(PrimKind::Shadow, flags, 0, clip_radius),
                shadow_color.pack_rgba8(),
                0u,
                pack_f16x2(0.0f, blur_radius),
            },
        };
    }

    static constexpr Prim make_glyph(
        Rect rect,
        Rect clip_rect,
        Color tint,
        Vec2 uv_min,
        Vec2 uv_max,
        uint16_t atlas_tex_slot = 0,
        float clip_radius = 0.0f,
        uint8_t flags = PrimFlag_StemDarken) noexcept
    {
        const uint8_t all_flags = static_cast<uint8_t>(flags | ((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None));
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                pack_unorm16x2(uv_min.x, uv_min.y),
                pack_unorm16x2(uv_max.x, uv_max.y),
                0u,
                0u,
            },
            .style = {
                pack_header(PrimKind::Glyph, all_flags, atlas_tex_slot, clip_radius),
                tint.pack_rgba8(),
                0u,
                0u,
            },
        };
    }

    static Prim make_slug_glyph(
        Rect rect,
        Rect clip_rect,
        Color tint,
        uint32_t band_offset,
        uint16_t num_hbands,
        uint16_t num_vbands,
        float clip_radius = 0.0f,
        uint8_t flags = PrimFlag_StemDarken,
        float angle_rad = 0.0f) noexcept
    {
        const uint8_t all_flags = static_cast<uint8_t>(flags | ((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None));
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                band_offset,
                static_cast<uint32_t>(num_hbands) | (static_cast<uint32_t>(num_vbands) << 16),
                angle_rad == 0.0f ? 0u : std::bit_cast<uint32_t>(std::atan2(std::sin(angle_rad), std::cos(angle_rad))),
                0u,
            },
            .style = {
                pack_header(PrimKind::SlugGlyph, all_flags, 0u, clip_radius),
                tint.pack_rgba8(),
                0u,
                0u,
            },
        };
    }

    static constexpr Prim make_slug_fill(Rect rect, Rect clip_rect, Color fill,
        uint32_t band_offset, uint16_t hbands, uint16_t vbands, Color fill_end = {},
        Vec2 gradient_dir = {0, 1}, bool radial = false, float clip_radius = 0) noexcept
    {
        const uint8_t flags = static_cast<uint8_t>((clip_radius != 0 ? PrimFlag_RoundedClip : 0) |
            ((fill_end.pack_rgba8() != 0 || radial) ? (radial ? PrimFlag_RadialGrad : PrimFlag_LinearGrad) : 0));
        return Prim{.bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {band_offset, uint32_t(hbands) | (uint32_t(vbands) << 16), fill_end.pack_rgba8(), pack_f16x2(gradient_dir.x, gradient_dir.y)},
            .style = {pack_header(PrimKind::SlugFill, flags, 0, clip_radius), fill.pack_rgba8(), 0, 0}};
    }

    static Prim make_rotated_rect(Rect rect, Rect clip_rect, Color fill, float angle_rad,
        Corners radii = {}, Color border = {}, float border_width = 0, float clip_radius = 0) noexcept
    {
        Prim p = make_rect(rect, clip_rect, fill, radii, border, border_width, 1, clip_radius);
        p.style.x = (p.style.x & ~0xFu) | uint32_t(PrimKind::RotatedRect);
        p.style.w = pack_f16x2(border_width, std::atan2(std::sin(angle_rad), std::cos(angle_rad)));
        return p;
    }

    static constexpr Prim make_texture(
        Rect rect,
        Rect clip_rect,
        Vec2 uv_min,
        Vec2 uv_max,
        uint16_t tex_slot,
        Corners radius = {},
        Color tint = {255, 255, 255, 255},
        Color border_color = {},
        float border_width = 0.0f,
        uint8_t flags = PrimFlag_None,
        float clip_radius = 0.0f) noexcept
    {
        const uint8_t all_flags = static_cast<uint8_t>(flags | ((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None));
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                pack_unorm16x2(uv_min.x, uv_min.y),
                pack_unorm16x2(uv_max.x, uv_max.y),
                pack_f16x2(radius.tl, radius.tr),
                pack_f16x2(radius.br, radius.bl),
            },
            .style = {
                pack_header(PrimKind::Texture, all_flags, tex_slot, clip_radius),
                tint.pack_rgba8(),
                border_color.pack_rgba8(),
                pack_f16x2(border_width, 1.0f),
            },
        };
    }

    static constexpr Prim make_blur_glass(
        Rect rect,
        Rect clip_rect,
        Color tint,
        Corners radius = {},
        Color border_color = {},
        float border_width = 0.0f,
        uint16_t tex_slot = 0,
        float clip_radius = 0.0f,
        float vibrancy_saturation = 1.0f,
        float vibrancy_brightness = 1.0f,
        float vibrancy_noise = 0.0f) noexcept
    {
        const uint8_t all_flags = static_cast<uint8_t>((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None);
        uint32_t vib_packed = 0u;
        if (vibrancy_saturation != 1.0f || vibrancy_brightness != 1.0f || vibrancy_noise > 0.0f) {
            const auto to_u8 = [](float x) constexpr noexcept -> uint32_t {
                const float c = !(x > 0.0f) ? 0.0f : ((x > 1.0f) ? 1.0f : x);
                return static_cast<uint32_t>(c * 255.0f + 0.5f);
            };
            vib_packed = to_u8(vibrancy_saturation * (1.0f / 2.5f)) |
                         (to_u8(vibrancy_brightness * 0.5f) << 8) |
                         (to_u8(vibrancy_noise * 10.0f) << 16) |
                         (1u << 24);
        }
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                0u,
                vib_packed,
                pack_f16x2(radius.tl, radius.tr),
                pack_f16x2(radius.br, radius.bl),
            },
            .style = {
                pack_header(PrimKind::BlurGlass, all_flags, tex_slot, clip_radius),
                tint.pack_rgba8(),
                border_color.pack_rgba8(),
                pack_f16x2(border_width, 1.0f),
            },
        };
    }

    static constexpr Prim make_layer_blur(
        Rect rect,
        Rect clip_rect,
        float blend_t,
        uint32_t slot_hi = 0u,
        float clip_radius = 0.0f) noexcept
    {
        const uint8_t all_flags = static_cast<uint8_t>((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None);
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {std::bit_cast<uint32_t>(blend_t), slot_hi, 0u, 0u},
            .style = {
                pack_header(PrimKind::LayerBlur, all_flags, 0u, clip_radius),
                Color::white().pack_rgba8(),
                0u,
                0u,
            },
        };
    }

    static constexpr Prim make_canvas_grid(
        Rect rect,
        Rect clip_rect,
        Vec2 phase_px,
        float minor_step_px,
        float major_step_px,
        Vec2 origin_rel_px,
        Color minor_color,
        Color major_color,
        float dot_radius_px = 1.35f,
        float minor_alpha_scale = 1.0f,
        float clip_radius = 0.0f) noexcept
    {
        const auto clamp_origin = [](float v) constexpr noexcept -> float {
            return (v < -32000.0f) ? -32000.0f : ((v > 32000.0f) ? 32000.0f : v);
        };
        const uint8_t flags = (clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None;
        return Prim{
            .bounds = {rect.x, rect.y, rect.w, rect.h},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                std::bit_cast<uint32_t>(phase_px.x),
                std::bit_cast<uint32_t>(phase_px.y),
                pack_f16x2(minor_step_px, major_step_px),
                pack_f16x2(clamp_origin(origin_rel_px.x), clamp_origin(origin_rel_px.y)),
            },
            .style = {
                pack_header(PrimKind::CanvasGrid, flags, 0u, clip_radius),
                minor_color.pack_rgba8(),
                major_color.pack_rgba8(),
                pack_f16x2(dot_radius_px, minor_alpha_scale),
            },
        };
    }

    static constexpr Prim make_bezier_wire(
        Vec2 q0_px,
        Vec2 q1_px,
        Vec2 q2_px,
        Rect clip_rect,
        Color color_start,
        Color color_end,
        float half_width_px = 1.5f,
        Color glow_color = {},
        float glow_px = 0.0f,
        float clip_radius = 0.0f) noexcept
    {
        const auto min3f = [](float a, float b, float c) constexpr noexcept -> float {
            const float ab = (a < b) ? a : b;
            return (ab < c) ? ab : c;
        };
        const auto max3f = [](float a, float b, float c) constexpr noexcept -> float {
            const float ab = (a > b) ? a : b;
            return (ab > c) ? ab : c;
        };
        const float hw = (half_width_px > 0.5f) ? half_width_px : 0.5f;
        const float gw = (glow_px > 0.0f) ? glow_px : 0.0f;
        const float margin = hw + gw + 2.0f;
        const float bx = min3f(q0_px.x, q1_px.x, q2_px.x) - margin;
        const float by = min3f(q0_px.y, q1_px.y, q2_px.y) - margin;
        const float raw_w = (max3f(q0_px.x, q1_px.x, q2_px.x) + margin) - bx;
        const float raw_h = (max3f(q0_px.y, q1_px.y, q2_px.y) + margin) - by;
        const float bw = (raw_w > 1.0f) ? raw_w : 1.0f;
        const float bh = (raw_h > 1.0f) ? raw_h : 1.0f;
        const uint8_t flags = (clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None;
        return Prim{
            .bounds = {bx, by, bw, bh},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                pack_unorm16x2((q0_px.x - bx) / bw, (q0_px.y - by) / bh),
                pack_unorm16x2((q1_px.x - bx) / bw, (q1_px.y - by) / bh),
                pack_unorm16x2((q2_px.x - bx) / bw, (q2_px.y - by) / bh),
                color_end.pack_rgba8(),
            },
            .style = {
                pack_header(PrimKind::BezierWire, flags, 0u, clip_radius),
                color_start.pack_rgba8(),
                glow_color.pack_rgba8(),
                pack_f16x2(hw, gw),
            },
        };
    }

    static constexpr Prim make_ring_arc(
        Vec2 center_px,
        float radius_px,
        float half_thickness_px,
        float start_angle_rad,
        float sweep_angle_rad,
        Rect clip_rect,
        Color color_start,
        Color color_end,
        bool round_caps = true,
        Color glow_color = {},
        float glow_px = 0.0f,
        float clip_radius = 0.0f) noexcept
    {
        const float r = (radius_px > 0.5f) ? radius_px : 0.5f;
        const float ht = (half_thickness_px > 0.5f) ? half_thickness_px : 0.5f;
        const float gw = (glow_px > 0.0f) ? glow_px : 0.0f;
        const float ext = r + ht + gw + 2.0f;
        const uint8_t flags = static_cast<uint8_t>(
            (round_caps ? PrimFlag_RoundCap : PrimFlag_None) |
            ((clip_radius != 0.0f) ? PrimFlag_RoundedClip : PrimFlag_None));
        return Prim{
            .bounds = {center_px.x - ext, center_px.y - ext, 2.0f * ext, 2.0f * ext},
            .clip = {clip_rect.x, clip_rect.y, clip_rect.x + clip_rect.w, clip_rect.y + clip_rect.h},
            .payload = {
                std::bit_cast<uint32_t>(start_angle_rad),
                std::bit_cast<uint32_t>(sweep_angle_rad),
                pack_f16x2(r, ht),
                color_end.pack_rgba8(),
            },
            .style = {
                pack_header(PrimKind::RingArc, flags, 0u, clip_radius),
                color_start.pack_rgba8(),
                glow_color.pack_rgba8(),
                pack_f16x2(ht, gw),
            },
        };
    }
};

static_assert(sizeof(Prim) == 64);
static_assert(sizeof(Prim) % 16 == 0);
static_assert(alignof(Prim) == 16);
static_assert(std::is_standard_layout_v<Prim>);
static_assert(std::is_trivially_copyable_v<Prim>);
static_assert(std::is_aggregate_v<Prim>);

struct alignas(16) GlobalsUniform {
    Vec2 viewport_size = {};
    Vec2 inv_viewport_size = {};
    float dpi_scale = 1.0f;
    float time_seconds = 0.0f;
    uint32_t frame_index = 0;
    uint32_t flags = 0;
};

static_assert(sizeof(GlobalsUniform) == 32);
static_assert(sizeof(GlobalsUniform) % 16 == 0);
static_assert(alignof(GlobalsUniform) == 16);
static_assert(std::is_standard_layout_v<GlobalsUniform>);
static_assert(std::is_trivially_copyable_v<GlobalsUniform>);

#ifdef _MSC_VER
#    pragma warning(pop)
#endif

// ============================================================================
// Declarative UI & Context Lifecycle API
// ============================================================================

enum class A11yRole : uint8_t { None, Window, Group, Region, Toolbar, MenuBar, Menu, MenuItem, TabList, Tab, Dialog, ScrollArea, List, ListItem, Table, Tree, TreeItem, StaticText, Button, Checkbox, Switch, Slider, SpinButton, ProgressBar, ComboBox, TextInput, CodeEditor, Canvas, Tooltip, Heading, Link, Document, Math, Figure, Alert, Status, Grid, GridCell, Radio, RadioGroup };
enum A11yStateFlags : uint32_t { A11yState_None = 0u, A11yState_Focused = 1u << 0, A11yState_Hovered = 1u << 1, A11yState_Pressed = 1u << 2, A11yState_Checked = 1u << 3, A11yState_Selected = 1u << 4, A11yState_Expanded = 1u << 5, A11yState_Disabled = 1u << 6, A11yState_ReadOnly = 1u << 7, A11yState_Modal = 1u << 8, A11yState_Multiline = 1u << 9, A11yState_Password = 1u << 10, A11yState_LivePolite = 1u << 11, A11yState_LiveAssertive = 1u << 12, A11yState_Busy = 1u << 13, A11yState_Invalid = 1u << 14, A11yState_Mixed = 1u << 15 };
enum class A11yLiveMode : uint8_t { Off = 0, Polite = 1, Assertive = 2 };
enum class A11yAction : uint8_t { Focus, Press, Increment, Decrement, Expand, Collapse, Dismiss, SetValue, ScrollUp, ScrollDown };
constexpr uint32_t a11y_action_bit(A11yAction a) noexcept { return 1u << static_cast<uint8_t>(a); }
struct A11yNode {
 uint32_t id = 0, parent_id = 0, first_child_idx = 0xFFFFFFFFu, next_sibling_idx = 0xFFFFFFFFu;
 A11yRole role = A11yRole::None;
 uint32_t state_flags = A11yState_None, actions_mask = 0u;
 Rect bounds = {}; Str label = {}, value_text = {};
 float value_num = 0, min_value = 0, max_value = 0;
};
struct A11yOverrideDesc {
 uint32_t element_id = 0; A11yRole role = A11yRole::None; Str label = {}, value_text = {};
 uint32_t add_states = 0, clear_states = 0, actions_mask = 0;
 bool has_role = false, has_label = false, has_value_text = false, has_actions_mask = false;
};
struct Context;
using WindowRefreshFn = void (*)(Context* ctx, SDL_Window* window, float dt_seconds, void* user_data) noexcept;

struct ContextDesc {
    SDL_Window* window = nullptr;
    size_t frame_arena_bytes = 512u * 1024u;
    // Initial reserve, clamped [64..4194304]; doubles on demand up to 4194304 prims.
    uint32_t max_prims_per_frame = 2048u;
    const char* font_path = nullptr;
    float font_size_px = 14.0f;
    bool enable_gpu_debug = false;
    bool headless = false;
    // Optional SDL GPU backend name (vulkan, direct3d12, metal).
    const char* gpu_driver = nullptr;
    WindowRefreshFn on_window_refresh = nullptr;
    void* refresh_user_data = nullptr;
    bool enable_os_a11y = true;
    bool respect_reduced_motion = true;
    // Default false: prefer low-power integrated GPU to minimize driver commit and battery draw.
    bool prefer_high_performance_gpu = false;
    // Default false: single-channel R8_UNORM 4x X-phase grayscale hinted text (1 draw call across all colors).
    // Set true to opt into 3-channel ClearType RGB LCD subpixel blending on 1.0x standard RGB LCD displays.
    bool lcd_subpixel_text = false;
};

enum KeyMod : uint16_t {
    Mod_None    = 0u,
    Mod_Shift   = 1u << 0,
    Mod_Ctrl    = 1u << 1,
    Mod_Alt     = 1u << 2,
    Mod_Super   = 1u << 3,
#if defined(__APPLE__)
    Mod_Primary = Mod_Super,
#else
    Mod_Primary = Mod_Ctrl,
#endif
};

struct WindowFrameDesc {
    float dt = 0.0f;
    float min_scale = 0.0f;
    bool pixel_snap = true;
    float bloom_intensity = 0, bloom_threshold = .7f;
};

enum class SystemTheme : uint8_t { Unknown = 0, Light = 1, Dark = 2 };
enum class LayoutDirection : uint8_t { Ltr = 0, Rtl = 1 };
struct SystemPreferences {
    SystemTheme theme = SystemTheme::Unknown;
    bool high_contrast = false;
    bool reduced_motion = false;
    float text_scale = 1.0f;
    LayoutDirection layout_direction = LayoutDirection::Ltr;
    char locale[32] = {};
};
struct UiStringsDesc {
    Str cut = {};
    Str copy = {};
    Str paste = {};
    Str select_all = {};
    Str undo = {};
    Str redo = {};
    Str on = {};
    Str off = {};
    Str increase = {};
    Str decrease = {};
};
SystemTheme system_theme() noexcept;
bool system_dark_mode(bool default_when_unknown = true) noexcept;
SystemPreferences system_preferences(const Context* ctx = nullptr) noexcept;
void set_system_preferences_override(Context* ctx, const SystemPreferences* override_prefs) noexcept;
void apply_system_preferences(Context* ctx, bool auto_theme = true, bool auto_text_scale = true, bool auto_rtl = true) noexcept;
float active_text_scale(const Context* ctx = nullptr) noexcept;
LayoutDirection active_layout_direction(const Context* ctx = nullptr) noexcept;
void set_layout_direction(Context* ctx, LayoutDirection dir) noexcept;
void reset_layout_direction(Context* ctx) noexcept;
void set_locale(Context* ctx, Str bcp47_locale) noexcept;
Str active_locale(const Context* ctx = nullptr) noexcept;
void set_ui_strings(Context* ctx, const UiStringsDesc& desc) noexcept;
enum class PointerKind : uint8_t { Mouse = 0, Pen = 1, Touch = 2 };
enum class PointerGesturePhase : uint8_t { None = 0, Begin = 1, Update = 2, End = 3, Cancel = 4 };
struct TouchPoint {
    uint64_t finger_id = 0u;
    Vec2 pos = {};
    float pressure = 0.0f;
};
struct PointerState {
    PointerKind kind = PointerKind::Mouse;
    uint32_t pointer_id = 0u;
    uint32_t active_touches = 0u;
    float pressure = 0.0f;
    float tilt_x = 0.0f;
    float tilt_y = 0.0f;
    float pinch_delta = 0.0f;
    bool precise_scroll = false;
    bool pen_eraser = false;
};
bool long_press_triggered(uint32_t id) noexcept;
bool back_button_pressed(const Context* ctx = nullptr) noexcept;
bool consume_back_button(Context* ctx = nullptr) noexcept;
PointerState pointer_state(const Context* ctx = nullptr) noexcept;
PointerGesturePhase pointer_gesture_phase(const Context* ctx = nullptr) noexcept;
uint32_t active_touch_points(TouchPoint* out_points, uint32_t max_points, const Context* ctx = nullptr) noexcept;
bool frame_in_progress(const Context* ctx) noexcept;

enum class ThemeId : uint8_t {
    Dark = 0,
    Light = 1,
    HighContrast = 2,
    Industrial = 3,
    Custom = 4,
};

struct Theme {
    ThemeId id = ThemeId::Dark;
    Color bg_canvas = Color::rgb_hex(0x0B0B0C);
    Color bg_surface = Color::rgb_hex(0x111113);
    Color bg_elevated = Color::rgb_hex(0x191A20);
    Color bg_chrome = Color::rgb_hex(0x09090A);
    Color bg_popup = Color::rgb_hex(0x161619);
    Color bg_tooltip = Color::rgb_hex(0x1C1C20);
    Color bg_input = Color::rgb_hex(0x0E0E10);
    Color bg_table = Color::rgb_hex(0x0F0F11);
    Color bg_node_canvas = Color::rgb_hex(0x0A0A0B);
    Color surface_control = Color::rgb_hex(0x1E1E22);
    Color surface_hover = Color::rgb_hex(0x27272C);
    Color surface_active = Color::rgb_hex(0x19191D);
    Color surface_disabled = Color::rgb_hex(0x151518);
    Color surface_subtle = Color::rgba8(32, 32, 36, 200);
    Color surface_subtle_hover = Color::rgba8(44, 44, 50, 224);
    Color surface_subtle_body = Color::rgba8(16, 16, 19, 190);
    Color surface_selected = Color::rgb_hex(0x202D47);
    Color text_primary = Color::rgb_hex(0xEDEDEF);
    Color text_secondary = Color::rgb_hex(0xC4C4CC);
    Color text_body = Color::rgb_hex(0xDCDCE0);
    Color text_code = Color::rgb_hex(0xD4D4DC);
    Color text_muted = Color::rgb_hex(0xA0A4B0);
    Color text_disabled = Color::rgb_hex(0x55555E);
    Color accent = Color::rgb_hex(0x6B93FF);
    Color accent_secondary = Color::rgb_hex(0x7E8CE0);
    Color accent_primary = Color::rgb_hex(0x3B6AE8);
    Color focus_ring = Color::rgb_hex(0x6B93FF);
    Color danger = Color::rgb_hex(0xDC4C46);
    Color warning = Color::rgb_hex(0xD99B38);
    Color border_subtle = Color::rgba8(255, 255, 255, 7);
    Color border_line = Color::rgba8(255, 255, 255, 14);
    Color border_input = Color::rgba8(255, 255, 255, 18);
    Color border_node = Color::rgba8(255, 255, 255, 26);
    Color border_control = Color::rgba8(255, 255, 255, 14);
    Color border_tooltip = Color::rgba8(255, 255, 255, 32);
    Color selection = Color::rgba8(82, 130, 255, 68);
    Color selection_hover = Color::rgba8(82, 130, 255, 22);
    Color zebra_row = Color::rgba8(255, 255, 255, 5);
    Color active_line = Color::rgba8(255, 255, 255, 10);
    Color area_fill_top = Color::rgba8(107, 147, 255, 56);
    Color area_fill_bottom = Color::rgba8(107, 147, 255, 0);
    Color divider_hover = Color::rgba8(107, 147, 255, 145);
    Color divider_thumb_hover = Color::rgba8(237, 237, 239, 195);
    Color grid_minor = Color::rgba8(255, 255, 255, 10);
    Color grid_major = Color::rgba8(255, 255, 255, 22);
    Color canvas_border = Color::rgba8(255, 255, 255, 20);
    Color marquee_fill = Color::rgba(0.42f, 0.58f, 1.00f, 0.12f);
    Color marquee_border = Color::rgba(0.42f, 0.58f, 1.00f, 0.72f);
    Color backdrop = Color::rgba8(0, 0, 0, 150);
    Color shadow = Color::rgba8(0, 0, 0, 155);
    Color scrollbar_track = Color::rgba8(0, 0, 0, 0);
    Color scrollbar_thumb = Color::rgba8(255, 255, 255, 44);
    Color scrollbar_thumb_hover = Color::rgba8(255, 255, 255, 96);
    Color scrollbar_thumb_drag = Color::rgba8(255, 255, 255, 155);
    Color syntax_comment = Color::rgb_hex(0x959EAF);
    Color syntax_string = Color::rgb_hex(0x8DB88A);
    Color syntax_number = Color::rgb_hex(0xD4A876);
    Color syntax_keyword = Color::rgb_hex(0x7AA2F7);
    float radius_small_px = 4.0f;
    float radius_control_px = 6.0f;
    float radius_table_px = 8.0f;
    float radius_input_px = 6.0f;
    float radius_panel_px = 10.0f;
    float radius_pill_px = 999.0f;

    static constexpr Theme dark() noexcept { return Theme{}; }
    static Theme light() noexcept;
    static Theme high_contrast() noexcept;
    static Theme industrial() noexcept;
    static Theme from_seed(Color seed, bool dark_mode = true, float chroma_scale = 1.0f) noexcept;
    static Theme lerp_oklab(const Theme& a, const Theme& b, float t) noexcept;
    Color on_primary = Color::white();
    Color on_error = Color::white();
};

void set_theme(const Theme& t, Context* ctx = nullptr) noexcept;
const Theme& theme(const Context* ctx = nullptr) noexcept;
void push_theme(const Theme& t) noexcept;
void pop_theme() noexcept;

struct FrameDesc {
    uint32_t viewport_w = 1280;
    uint32_t viewport_h = 720;
    float dpi_scale = 1.0f;
    float dt_seconds = 0.0f;
    Vec2 pointer_pos = {NAN, NAN}; // Unspecified; finite negative coordinates are valid.
    bool pointer_down = false;
    Vec2 scroll_delta = {};
    bool right_pointer_down = false;
    uint8_t pointer_clicks = 0;      // 0 = use event clicks (1); 2 = double-click
    uint16_t key_mods = Mod_None;
    uint32_t key_pressed_code = 0;   // Optional single-frame SDL_Keycode injection
    bool pixel_snap = true; // Align axis-aligned rectangle edges to physical pixels.
    float bloom_intensity = 0; // Opt-in whole-frame emissive bloom.
    float bloom_threshold = .7f; // Linear luminance threshold in [0,1].
};

struct FrameStats {
    uint32_t a11y_node_count = 0u;
    uint32_t prim_count = 0;
    uint32_t prim_capacity = 0;
    uint32_t draw_call_count = 0;
    uint32_t blur_pass_count = 0;
    uint32_t slug_glyph_count = 0;
    uint32_t slug_curve_count = 0;
    uint32_t dynamic_slug_curve_count = 0;
    size_t arena_used_bytes = 0;
    size_t arena_peak_bytes = 0;
    double layout_ms = 0.0;
    double gpu_submit_ms = 0.0;
    uint32_t active_animations = 0;
    bool idle_sleeping = false;
    int32_t ime_cursor_offset_win = 0; // Cursor within the IME area, in window pixels.
    uint32_t sprite_count = 0;
    uint32_t sprite_atlas_size = 0;
    uint32_t cached_subtree_hits = 0;
};

enum class SizingKind : uint8_t {
    Fit = 0,
    Grow = 1,
    Fixed = 2,
    Percent = 3,
};

struct Sizing {
    SizingKind kind = SizingKind::Fit;
    float value = 0.0f;
    float min = 0.0f;
    float max = 0.0f;

    static constexpr Sizing fit(float min_px = 0.0f, float max_px = 0.0f) noexcept {
        return {SizingKind::Fit, 0.0f, min_px, max_px};
    }

    static constexpr Sizing grow(float min_px = 0.0f, float max_px = 0.0f) noexcept {
        return {SizingKind::Grow, 0.0f, min_px, max_px};
    }

    static constexpr Sizing fixed(float px) noexcept {
        return {SizingKind::Fixed, px, px, px};
    }

    static constexpr Sizing percent(float ratio_0_to_1) noexcept {
        return {SizingKind::Percent, ratio_0_to_1, 0.0f, 0.0f};
    }
};

enum class Axis : uint8_t {
    Row = 0,
    Col = 1,
};

enum class AlignX : uint8_t {
    Left = 0,
    Center = 1,
    Right = 2,
};

enum class AlignY : uint8_t {
    Top = 0,
    Center = 1,
    Bottom = 2,
    Baseline = 3,
};

enum class Justify : uint8_t {
    Start = 0,
    Center = 1,
    End = 2,
    SpaceBetween = 3,
    SpaceAround = 4,
    SpaceEvenly = 5,
};

enum class AlignSelf : uint8_t {
    Auto = 0,
    Start = 1,
    Center = 2,
    End = 3,
    Stretch = 4,
    Baseline = 5,
};

enum class HitboxBehavior : uint8_t {
    Normal = 0,
    BlockMouse = 1,
    Passthrough = 2,
    Passive = 3, // Occludes/observes hover & bounds without capturing pointer press/click or blocking chrome drag.
};

enum class Cursor : uint8_t {
    Arrow = 0,
    Hand,
    IBeam,
    ResizeEW,
    ResizeNS,
    ResizeNWSE,
    ResizeNESW,
    Move,
    NotAllowed,
    Crosshair,
};

enum class Anchor : uint8_t {
    TopLeft = 0,
    TopCenter,
    TopRight,
    CenterLeft,
    Center,
    CenterRight,
    BottomLeft,
    BottomCenter,
    BottomRight,
};

enum class AttachTo : uint8_t {
    None = 0,
    Parent,
    Element,
    Root,
};

enum class PositionMode : uint8_t {
    Flow = 0,     // Default normal Flex/Grid participation
    Absolute = 1, // Out-of-flow, positioned against parent border-box
    Fixed = 2,    // Out-of-flow, positioned against viewport border-box
    Sticky = 3,   // In-flow, clamped inside nearest scroll container by insets
};

enum InsetFlags : uint8_t {
    InsetFlag_None   = 0u,
    InsetFlag_Left   = 1u << 0,
    InsetFlag_Top    = 1u << 1,
    InsetFlag_Right  = 1u << 2,
    InsetFlag_Bottom = 1u << 3,
    InsetFlag_All    = 0x0Fu,
};

struct Insets {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
    uint8_t mask = InsetFlag_None;

    static constexpr Insets all(float px) noexcept {
        return {px, px, px, px, InsetFlag_All};
    }

    static constexpr Insets trbl(float top_px, float right_px, float bottom_px, float left_px, uint8_t flags) noexcept {
        return {left_px, top_px, right_px, bottom_px, static_cast<uint8_t>(flags & InsetFlag_All)};
    }
};

struct SpringSpec {
    float response = 0.20f;
    float damping_ratio = 1.0f;
    static constexpr SpringSpec snappy() noexcept { return {0.18f, 1.0f}; }
    static constexpr SpringSpec fluid() noexcept { return {0.32f, 1.0f}; }
    static constexpr SpringSpec bouncy() noexcept { return {0.36f, 0.65f}; }
    static constexpr SpringSpec gentle() noexcept { return {0.50f, 1.0f}; }
};

enum class EasingKind : uint8_t {
    Linear = 0,
    EaseIn = 1,
    EaseOut = 2,
    EaseInOut = 3,
    CubicBezier = 4,
};

struct EasingSpec {
    EasingKind kind = EasingKind::EaseOut;
    float x1 = 0.25f, y1 = 0.1f, x2 = 0.25f, y2 = 1.0f;
    static constexpr EasingSpec linear() noexcept { return {EasingKind::Linear, 0.0f, 0.0f, 1.0f, 1.0f}; }
    static constexpr EasingSpec ease_in() noexcept { return {EasingKind::EaseIn, 0.42f, 0.0f, 1.0f, 1.0f}; }
    static constexpr EasingSpec ease_out() noexcept { return {EasingKind::EaseOut, 0.0f, 0.0f, 0.58f, 1.0f}; }
    static constexpr EasingSpec ease_in_out() noexcept { return {EasingKind::EaseInOut, 0.42f, 0.0f, 0.58f, 1.0f}; }
    static constexpr EasingSpec cubic_bezier(float cx1, float cy1, float cx2, float cy2) noexcept {
        return {EasingKind::CubicBezier, cx1, cy1, cx2, cy2};
    }
};

float eval_easing(EasingSpec spec, float t) noexcept;
float tween(uint32_t id, float target, float duration_sec = 0.22f, EasingSpec spec = EasingSpec::ease_out(), float delay_sec = 0.0f) noexcept;
float stagger_delay(uint32_t index, float step_sec = 0.04f, float max_delay_sec = 0.40f) noexcept;

// Zero pauses animation time; reduced-motion preference settles springs immediately.
void set_time_scale(Context* ctx, float scale) noexcept;

// Global UI zoom multiplier [0.5 .. 3.0] applied atop display DPI (e.g. Ctrl+ / Ctrl-).
void set_ui_zoom(Context* ctx, float zoom) noexcept;
float ui_zoom(const Context* ctx = nullptr) noexcept;

using TextureHandle = SDL_GPUTexture*;

enum class BlendMode : uint8_t {
    Normal = 0,
    Additive = 1,
    Multiply = 2,
    Screen = 3,
};

enum class AlphaMaskKind : uint8_t {
    None = 0,
    Rounded = 1,
    LinearGradient = 2,
    RadialSpotlight = 3,
    Texture = 4,
};

struct AlphaMaskDesc {
    AlphaMaskKind kind = AlphaMaskKind::None;
    bool invert = false;
    float angle_deg = 90.0f;          // LinearGradient: 0 = left->right, 90 = top->bottom
    float start_t = 0.0f;             // Normalized [0..1] along gradient or inner radius for RadialSpotlight
    float end_t = 1.0f;               // Normalized [0..1] along gradient or outer radius for RadialSpotlight
    float alpha_start = 1.0f;
    float alpha_end = 0.0f;
    Vec2 center_norm = {0.5f, 0.5f};  // RadialSpotlight normalized center
    Vec2 radius_norm = {0.5f, 0.5f};  // RadialSpotlight normalized radii
    TextureHandle texture = {};       // Texture alpha mask (samples .a)
    Rect uv = {0.0f, 0.0f, 1.0f, 1.0f};
    Corners radius = {};              // Rounded mask corner radii (logical px)
    bool continuous_corners = false;
};

struct LayerDesc {
    float opacity = 1.0f;
    Vec2 translate = {};
    Vec2 scale = {1,1};
    Vec2 pivot_norm = {.5f,.5f};
    Vec2 pivot_px = {NAN,NAN};
    bool animating = false;
    float blur_px = 0.0f;
    float rotation_rad = 0.0f;
    BlendMode blend_mode = BlendMode::Normal;
    AlphaMaskDesc alpha_mask = {};
};
void push_layer(const LayerDesc& desc) noexcept;
void pop_layer() noexcept;
struct PresenceResult {
    bool visible = false;
    float opacity = 0.0f;
    bool exiting = false;
};
PresenceResult presence(uint32_t id, bool mounted, SpringSpec spec = SpringSpec::fluid()) noexcept;
struct GridTrack {
    SizingKind kind = SizingKind::Grow;
    float value = 1.0f;
    float min_px = 0.0f;
    float max_px = 0.0f;
    static constexpr GridTrack px(float v) noexcept { return {SizingKind::Fixed, v, v, v}; }
    static constexpr GridTrack fr(float v = 1, float lo = 0, float hi = 0) noexcept { return {SizingKind::Grow, v, lo, hi}; }
    static constexpr GridTrack auto_fit(float lo = 0, float hi = 0) noexcept { return {SizingKind::Fit, 0, lo, hi}; }
    static constexpr GridTrack percent(float v, float lo = 0, float hi = 0) noexcept { return {SizingKind::Percent, v, lo, hi}; }
};

enum class BorderAlign : uint8_t { Inside=0, Center=1, Outside=2 };

struct BorderBeamStyle {
    Color color = {}, base_color = {};
    float width = 1.5f, angle_rad = 0, sweep_fraction = .25f, glow_px = 0, speed = 1, softness = 1;
    bool beam_active = false, symmetric_dual = false;
};

struct ShadowLayer {
    Vec2  offset = {};
    float blur_px = 0.0f;
    float spread_px = 0.0f;
    Color color = {};
    bool  inset = false;
};

enum class Elevation : uint8_t {
    None = 0,
    Sm = 1,
    Md = 2,
    Lg = 3,
    Xl = 4,
};

// A tone always supplies its own foreground. The pair is opaque, so a badge
// stays readable on a selected row, a tinted panel or a custom theme.
enum class Tone : uint8_t { Neutral, Accent, Success, Warning, Danger };
struct ToneColors { Color surface, ink; };
ToneColors tone_colors(const Theme& theme, Tone tone) noexcept;

enum class Material : uint8_t { Inset, Panel, Raised, Floating, Dialog };
struct SurfaceStyle {
    Color fill, border;
    float radius, rim;
    Elevation elevation;
};
SurfaceStyle surface_style(const Theme& theme, Material material) noexcept;

enum class MotionRole : uint8_t { Feedback, Layout, View, Overlay, Notice };
struct MotionRecipe { SpringSpec spring; float scale, offset_y; };
constexpr MotionRecipe motion_recipe(MotionRole role) noexcept {
    switch (role) {
        case MotionRole::Layout:  return {{.25f, 1.f}, 1.f, 0.f};
        case MotionRole::View:    return {{.28f, 1.f}, 1.f, 7.f};
        // Overlays intercept input immediately. Reach readable opacity within
        // 100 ms without overshoot or skipping the first frame after idle.
        case MotionRole::Overlay: return {{.13f, 1.f}, .975f, 6.f};
        case MotionRole::Notice:  return {{.24f, 1.f}, 1.f, 10.f};
        default: return {SpringSpec::snappy(), .98f, 4.f};
    }
}
// Reveal replacement content in a stable slot, without replaying the first
// frame of a window or retaining an ever-growing history of keys.
float reveal_progress(uint32_t slot_id, uint32_t revision, MotionRole role = MotionRole::View) noexcept;

enum class GradientKind : uint8_t {
    None = 0,
    Linear = 1,
    Radial = 2,
    Conic = 3,
};

struct GradientStop {
    Color color = {};
    float position = 0.0f;
};

struct GradientDesc {
    GradientKind kind = GradientKind::None;
    bool         oklab = true;
    Vec2         dir = {0.0f, 1.0f};
    Vec2         center = {0.5f, 0.5f};
    float        angle_rad = 0.0f;
    uint8_t      stop_count = 0;
    GradientStop stops[8] = {};
};

struct BoxDesc {
    uint32_t id = 0;
    Axis axis = Axis::Row;
    Sizing width = Sizing::fit();
    Sizing height = Sizing::fit();
    Padding padding = {};
    float gap = 0.0f;
    AlignX align_x = AlignX::Left;
    AlignY align_y = AlignY::Top;
    Color background = {};
    Color border_color = {};
    float border_width = 0.0f;
    Corners radius = {};
    bool clip_children = false;
    bool scroll_x = false;
    bool scroll_y = false;
    bool show_scrollbar = true;
    bool focusable = false;
    AttachTo attach_to = AttachTo::None;
    uint32_t attach_element_id = 0;
    Anchor anchor_element = Anchor::TopLeft;
    Anchor anchor_parent = Anchor::BottomLeft;
    Vec2 floating_offset = {};
    int16_t z_index = 10;
    bool pointer_passthrough = false; // Layout ID only; descendants remain interactive. Floating boxes also pass through capture.
    bool clip_to_parent = false;
    float backdrop_blur = 0.0f;
    bool clamp_to_viewport = false;
    bool wrap = false;
    float row_gap = -1.0f;
    float aspect_ratio = 0.0f;
    uint16_t grid_columns = 0; // Explicit tracks take precedence.
    std::span<const GridTrack> grid_tracks = {}; // Copied into frame storage by begin_box.
    uint16_t grid_col_span = 1;
    bool shrink_width = false; // Fit/Grow may shrink below content width; clips overflow.
    bool shrink_height = false; // Symmetric content-independent vertical minimum and clipping.
    bool continuous_corners = false; // Exponent-4 superellipse corners.
    bool window_drag_passthrough = false; // Allow caption dragging through this pointer target.
    BorderAlign border_align = BorderAlign::Inside;
    float opacity = 1;
    Color hover_background = {}, hover_border_color = {};
    float hover_scale = 1, press_scale = 1;
    bool animate_layout = false;
    uint32_t hero_id = 0;
    SpringSpec transition = SpringSpec::snappy();
    BorderBeamStyle border_beam = {};
    float top_rim_alpha = 0;
    float scroll_fade_px = 0; // Content edge masks; no leading fade at scroll zero.
    Padding border_sides = {}; // Positive sides replace the uniform width.
    float border_dash_px = 0.0f;
    float border_gap_px = 0.0f; // Zero uses the dash length.
    Padding edge_fade = {}; // Logical px fade on {left, right, top, bottom} for clipped containers.
    Justify justify = Justify::Start;
    AlignSelf align_self = AlignSelf::Auto;
    float flex_grow = 0.0f;
    float flex_shrink = 1.0f;
    Padding margin = {};
    std::span<const GridTrack> grid_row_tracks = {};
    uint16_t grid_row_span = 1;
    bool flip_on_overflow = false;
    HitboxBehavior hitbox_behavior = HitboxBehavior::Normal;
    bool stick_to_bottom = false;
    ShadowLayer shadows[4] = {};
    uint8_t shadow_count = 0;
    Elevation elevation = Elevation::None;
    GradientDesc gradient = {};
    float backdrop_saturation = 1.0f;
    float backdrop_brightness = 1.0f;
    float backdrop_noise = 0.0f;
    BlendMode blend_mode = BlendMode::Normal;
    PositionMode position_mode = PositionMode::Flow;
    Insets insets = {};
    bool animate_children = false;
    bool absolute_scrolls_with_parent = false;
    int16_t grid_col_start = 0; // 0 auto, positive from first track, negative from last track.
    int16_t grid_row_start = 0; // Negative starts count back from the last explicit row.
    bool grid_auto_dense = false; // Fill earlier gaps when placing this grid's children.
    Color press_background = {}, press_border_color = {}; // Optional endpoints over the hover wash.
};

inline constexpr uint16_t kFontSans       = 0u;
inline constexpr uint16_t kFontBold       = 1u;
inline constexpr uint16_t kFontMono       = 2u;
inline constexpr uint16_t kFontMedium = 14u, kFontSemiBold = 15u; // Lazy optical variable/system faces (500/600); missing faces fall back to Sans.
inline constexpr uint16_t kFontItalic = 16u;

enum class TypeRole : uint8_t { Display, Title, Heading, Body, Label, Caption, Detail, Code, Metric };
struct TypeMetrics { float size, line_height; uint16_t face; };
constexpr TypeMetrics type_metrics(TypeRole role) noexcept {
    switch (role) {
        case TypeRole::Display: return {32, 40, kFontSemiBold};
        case TypeRole::Title:   return {24, 31, kFontSemiBold};
        case TypeRole::Heading: return {18, 24, kFontSemiBold};
        case TypeRole::Label:   return {13, 18, kFontMedium};
        case TypeRole::Caption: return {12, 17, kFontSans};
        case TypeRole::Detail:  return {14, 21, kFontSans};
        case TypeRole::Code:    return {12, 18, kFontMono};
        case TypeRole::Metric:  return {26, 32, kFontSemiBold};
        default: return {15, 22, kFontSans};
    }
}

inline constexpr uint16_t kMaxFontSlots   = 256u;
inline constexpr uint16_t kInvalidFont    = 0xFFFFu;
inline constexpr uint16_t kMaxVectorIcons = 4096u;
inline constexpr uint32_t kInvalidSprite = 0u;
inline constexpr uint16_t kInvalidIcon    = 0xFFFFu;

constexpr uint32_t make_opentype_tag(char a, char b, char c, char d) noexcept {
    return (static_cast<uint32_t>(static_cast<uint8_t>(a)) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(d));
}

inline constexpr uint32_t kAxisWeight  = make_opentype_tag('w', 'g', 'h', 't');
inline constexpr uint32_t kAxisWidth   = make_opentype_tag('w', 'd', 't', 'h');
inline constexpr uint32_t kAxisOptical = make_opentype_tag('o', 'p', 's', 'z');
inline constexpr uint32_t kAxisSlant   = make_opentype_tag('s', 'l', 'n', 't');
inline constexpr uint32_t kAxisItalic  = make_opentype_tag('i', 't', 'a', 'l');

struct FontFeature {
    uint32_t tag = 0;
    uint32_t value = 1;
};

struct FontAxisValue {
    uint32_t tag = 0;
    float value = 0.0f;
};

enum OpenTypeFlags : uint32_t {
    OpenTypeFlag_None           = 0u,
    OpenTypeFlag_NoLiga         = 1u << 0,
    OpenTypeFlag_TabularNums    = 1u << 1,
    OpenTypeFlag_SlashedZero    = 1u << 2,
    OpenTypeFlag_SmallCaps      = 1u << 3,
    OpenTypeFlag_OldstyleNums   = 1u << 4,
    OpenTypeFlag_Fractions      = 1u << 5,
    OpenTypeFlag_StylisticSet01 = 1u << 6,
    OpenTypeFlag_StylisticSet02 = 1u << 7,
};

struct TextDesc {
    Color color = Color::theme_auto();
    float font_size_px = 0.0f; // 0.0f = ContextDesc::font_size_px (default 14.0f)
    uint16_t font_id = kFontSans;
    float letter_spacing = 0.0f;
    bool wrap = true;
    uint32_t id = 0;
    bool selectable = false;
    Color selection_color = Color::theme_auto();
    float line_height_px = 0.0f;
    AlignX align_x = AlignX::Left;
    bool ellipsis = false;
    uint16_t max_lines = 0;
    uint32_t opentype_flags = OpenTypeFlag_None;
    std::span<const FontFeature> font_features = {};
};

struct TextSpan {
    Str      text = {};
    Color    color = Color::theme_auto();
    Color    background = {};        // Optional inline pill background
    Color    border_color = {};      // Optional 1px border on inline pill
    float    font_size_px = 0.0f;    // 0.0f = inherit RichTextDesc::font_size_px
    uint16_t font_id = kInvalidFont; // kInvalidFont = inherit RichTextDesc::font_id
    bool     underline = false;
    bool     strikethrough = false;
    float    letter_spacing = 0.0f;  // Extra tracking in logical px
    float    padding_x = 0.0f;       // Horizontal pill padding at span start/end in logical px
    float    bg_radius = 4.0f;       // Pill corner radius in logical px
    uint32_t id = 0;                 // Optional semantic ID for hovered(id) / pressed(id) / clicked(id)
    uint16_t icon_id = kInvalidIcon;
    Color icon_color = Color::theme_auto();
    float icon_size_px = 0.0f; // Zero uses 90% of the effective font size.
    float icon_gap_px = 4.0f;
    float padding_y = 0.0f;
    Color hover_background = {};
    bool has_wipe = false;
    Color color_end = {};
    float wipe_x = 0.0f;
    float wipe_feather_px = 0.0f;
};

struct RichTextDesc {
    Color    color = Color::theme_auto();
    float    font_size_px = 0.0f; // 0.0f = ContextDesc::font_size_px (default 14.0f)
    uint16_t font_id = kFontSans;
    float    line_height_px = 0.0f;  // 0.0f = auto from max span metrics
    float    letter_spacing = 0.0f;
    AlignX   align_x = AlignX::Left;
    bool     wrap = true;
    uint32_t id = 0;
    bool selectable = false;
    Color selection_color = Color::theme_auto();
    bool ellipsis = false;
    uint16_t max_lines = 0;
};

struct CollapsibleDesc {
    uint32_t id = 0;
    Str title = {};
    uint16_t icon_id = kInvalidIcon;
    bool default_open = true;
    float header_height_px = 28.0f;
    float font_size_px = 12.5f;
    uint16_t font_id = kFontSans;
    Padding header_padding = Padding::xy(10.0f, 0.0f);
    Padding body_padding = Padding::xy(10.0f, 8.0f);
    float body_gap = 6.0f;
    Corners radius = Corners::theme_auto();
    Color header_bg = Color::theme_auto();
    Color header_hover_bg = Color::theme_auto();
    Color body_bg = Color::theme_auto();
    Color border_color = Color::theme_auto();
    float border_width = 1.0f;
    Color text_color = Color::theme_auto();
    Color icon_color = Color::theme_auto();
    SpringSpec spring_spec = { .response = 0.20f, .damping_ratio = 0.92f };
};
struct CollapsibleResult {
    bool open = false;
    bool visible = false;
    bool toggled = false;
    bool header_hovered = false;
    float anim_t = 0.0f;
};
CollapsibleResult begin_collapsible(const CollapsibleDesc& desc) noexcept;
void end_collapsible() noexcept;
bool is_collapsible_open(uint32_t element_id) noexcept;
void set_collapsible_open(uint32_t element_id, bool open) noexcept;

struct CollapseDesc {
    uint32_t id = 0;
    bool open = false;
    SpringSpec spring = {};
    bool fade_content = true;
    Sizing width = Sizing::grow();
};
bool begin_collapse(const CollapseDesc& desc) noexcept;
void end_collapse() noexcept;

enum class ImageFit : uint8_t {
    Fill = 0,
    Contain = 1,
    Cover = 2,
};

struct ImageDesc {
    uint32_t id = 0;
    SDL_GPUTexture* texture = nullptr; // Zero-copy external GPU texture slot
    uint32_t sprite_id = kInvalidSprite;
    Sizing width = Sizing::fit();
    Sizing height = Sizing::fit();
    Vec2 uv_min = {0.0f, 0.0f};
    Vec2 uv_max = {1.0f, 1.0f};
    Corners radius = {};
    Color tint = Color::white();
    Color border_color = {};
    float border_width = 0.0f;
    float aspect_ratio = 0.0f;
    uint16_t grid_col_span = 1;
    bool continuous_corners = false;
    ImageFit fit = ImageFit::Fill;
    Vec2 source_size = {};
    BlendMode blend_mode = BlendMode::Normal;
};

struct IconDesc {
    uint32_t id = 0;
    uint16_t icon_id = kInvalidIcon;
    float size_px = 16.0f;
    Color color = Color::theme_auto();
    float rotation_rad = 0.0f;
    float scale = 1.0f;
    float opacity = 1.0f;
    Color secondary_color = Color::theme_auto();
    Color tertiary_color = Color::theme_auto();
    Color quaternary_color = Color::theme_auto();
};

struct RectDrawDesc {
    Rect    rect = {};
    Color   fill = {};
    Corners radius = {};
    Color   border_color = {};
    float   border_width = 0.0f;
    bool    foreground = false;
    float   angle_rad = 0.0f;
    float   softness = 1.0f; // Physical-pixel AA width, minimum 0.5.
    bool continuous_corners = false; // Exponent-4 superellipse corners.
    BorderAlign border_align = BorderAlign::Inside;
    GradientDesc gradient = {};
};

struct MeshRectDrawDesc {
    Rect rect = {};
    Color color_tl = {}, color_tr = {}, color_br = {}, color_bl = {};
    Corners radius = {};
    bool oklab = true;
    float grain_intensity = 0, warp_phase = 0;
    bool continuous_corners = false, foreground = false;
};
void draw_mesh_rect(const MeshRectDrawDesc& desc) noexcept;

struct PunchHoleDesc {
    Rect rect = {};
    Corners radius = {};
    float softness = 1;
    bool continuous_corners = false, foreground = false;
};
void punch_hole(const PunchHoleDesc& desc) noexcept;

struct BorderBeamDrawDesc {
    Rect rect = {};
    Corners radius = {};
    BorderBeamStyle beam = {};
    float top_rim_alpha = 0;
    bool continuous_corners = false, foreground = false;
};
void draw_border_beam(const BorderBeamDrawDesc& desc) noexcept;

struct LineDesc {
    Vec2  from = {};
    Vec2  to = {};
    Color color = Color::white();
    Color color_end = {};        // 0 alpha = solid `color`
    float thickness = 1.5f;
    Color glow_color = {};
    float glow_px = 0.0f;
    bool  foreground = false;
};

struct PolylineDesc {
    std::span<const Vec2> points = {};
    Color color = Color::white();
    float thickness = 1.5f;
    Color glow_color = {};
    float glow_px = 0.0f;
    bool  closed = false;
    bool  foreground = false;
};

struct FilledPolygonDesc {
    std::span<const Vec2> points = {};
    Color fill = {};
    Color fill_end = {};
    Vec2 gradient_dir = {0, 1};
    bool radial_gradient = false;
    Color stroke_color = {};
    float stroke_width = 0;
    bool foreground = false;
};
enum class PathVerb : uint8_t { MoveTo = 0, LineTo = 1, QuadTo = 2, CubicTo = 3, Close = 4 };
enum class FillRule : uint8_t { NonZero = 0, EvenOdd = 1 };
enum class StrokeCap : uint8_t { Butt = 0, Round = 1, Square = 2 };
enum class StrokeJoin : uint8_t { Miter = 0, Round = 1, Bevel = 2 };
struct PathCmd {
    PathVerb verb = PathVerb::MoveTo;
    Vec2 p1 = {}, p2 = {}, p3 = {};
};
struct FilledPathDesc {
    std::span<const PathCmd> commands = {};
    Str svg_path_d = {};
    Vec2 offset = {};
    float scale = 1;
    Color fill = {};
    Color fill_end = {};
    Vec2 gradient_dir = {0, 1};
    bool radial_gradient = false;
    Color stroke_color = {};
    float stroke_width = 0;
    bool foreground = false;
    FillRule fill_rule = FillRule::NonZero;
    StrokeCap stroke_cap = StrokeCap::Round;
    StrokeJoin stroke_join = StrokeJoin::Round;
    float dash_on_px = 0.0f;
    float dash_off_px = 0.0f;
};
struct AreaSeriesDesc {
    std::span<const Vec2> points = {};
    float baseline_y = 0;
    Color fill_top = Color::theme_auto();
    Color fill_bottom = Color::theme_auto();
    Color line_color = Color::theme_auto();
    float line_thickness = 1.75f;
    bool smooth = false;
    bool foreground = false;
};

struct BezierDesc {
    Vec2  p0 = {};
    Vec2  p1 = {};               // Quadratic control point (or first cubic control point)
    Vec2  p2 = {};               // Quadratic end point (or second cubic control point)
    Vec2  p3 = {};               // Cubic end point when `cubic == true`
    bool  cubic = false;
    Color color_start = Color::white();
    Color color_end = {};        // 0 alpha = solid `color_start`
    float thickness = 1.75f;
    Color glow_color = {};
    float glow_px = 0.0f;
    bool  foreground = false;
};

struct RingDesc {
    Vec2  center = {};
    float radius = 16.0f;
    float thickness = 3.0f;
    float start_angle_rad = -1.57079633f; // Default -PI/2 (12 o'clock)
    float sweep_angle_rad = 6.28318531f;  // Positive clockwise in Y-down coordinates
    Color color = Color::white();
    Color color_end = {};                 // 0 alpha = solid `color`
    Color track_color = {};               // Optional full-circle background ring if a > 0
    Color glow_color = {};
    float glow_px = 0.0f;
    bool  round_caps = true;
    bool  foreground = false;
};

struct IconDrawDesc {
    uint16_t icon_id = kInvalidIcon;
    Rect     rect = {};
    Color    color = Color::white();
    bool     foreground = false;
    float    angle_rad = 0.0f;
};

struct TextDrawDesc {
    Str      text = {};
    Vec2     pos = {}; // Local to current open box top-left (logical px)
    uint16_t font_id = kFontSans;
    float    size = 0.0f; // 0.0f = ContextDesc::font_size_px (default 14.0f)
    Color    color = Color::theme_auto();
    float    letter_spacing = 0.0f;
    AlignX   align_x = AlignX::Left;
    AlignY   align_y = AlignY::Top;
    bool     foreground = false;
    float    max_width_px = 0.0f; // Logical px, like size; 0 = unlimited.
    bool     ellipsis = false;
    bool     has_wipe = false;
    Color    color_end = {};
    float    wipe_x = 0.0f;
    float    wipe_feather_px = 0.0f;
    Color    shadow_color = {};
    Vec2     shadow_offset = {};
    float    shadow_blur = 0.0f;
};

struct ImageDrawDesc {
    SDL_GPUTexture* texture = nullptr;
    uint32_t sprite_id = kInvalidSprite;
    Rect            rect = {}; // Local to current open box (logical px)
    Rect            uv_rect = {0.0f, 0.0f, 1.0f, 1.0f};
    Color           tint = Color::white();
    float           radius = 0.0f;
    bool            foreground = false;
    bool            continuous_corners = false;
    ImageFit        fit = ImageFit::Fill;
    Vec2            source_size = {};
};

struct TextureDesc {
    const void* rgba_pixels = nullptr;
    uint32_t    width = 0;
    uint32_t    height = 0;
    uint32_t    row_pitch_bytes = 0; // 0 = width * 4
    bool        srgb = true;
    const char* debug_name = nullptr;
    bool premultiplied_alpha = false;
    bool generate_mipmaps = false;
};

struct LoadedTexture {
    SDL_GPUTexture* texture = nullptr;
    uint32_t        width = 0;
    uint32_t        height = 0;

    constexpr explicit operator bool() const noexcept { return texture != nullptr; }
};

enum class WindowHit : uint8_t {
    Normal = 0,
    Client = 1,
    Caption = 2,
    ResizeTopLeft = 3,
    ResizeTop = 4,
    ResizeTopRight = 5,
    ResizeRight = 6,
    ResizeBottomRight = 7,
    ResizeBottom = 8,
    ResizeBottomLeft = 9,
    ResizeLeft = 10,
    Maximize = 11,
};

enum class WindowBackdrop : uint8_t { Opaque, Transparent, SystemMica, SystemAcrylic };
struct WindowChromeDesc {
    bool  enabled = false;
    bool  resizable = true;
    float border_thickness = 6.0f;
    float corner_size = 12.0f;
    bool  macos_traffic_lights = true;
    float traffic_light_inset_px = 76.0f;
    WindowBackdrop backdrop = WindowBackdrop::Opaque; // Alpha composition requires SDL_WINDOW_TRANSPARENT at creation.
};

struct TitleBarDesc {
    uint32_t    id = 0;
    float       height_px = 36.0f;
    Padding     padding = { .left = 10.0f, .right = 0.0f, .top = 0.0f, .bottom = 0.0f };
    float       gap = 8.0f;
    Color       background = Color::theme_auto();
    Color       border_bottom_color = Color::theme_auto();
    bool        show_bottom_border = true;
    bool        macos_traffic_light_inset = true;
    bool        double_click_maximize = true;
    SDL_Window* window = nullptr;
};

struct WindowCaptionButtonsDesc {
    uint32_t    id = 0;
    float       button_width_px = 46.0f;
    float       height_px = 36.0f;
    bool        show_minimize = true;
    bool        show_maximize = true;
    bool        show_close = true;
    bool        post_close_event = true;
    Color       icon_color = Color::theme_auto();
    Color       hover_bg = Color::theme_auto();
    Color       active_bg = Color::theme_auto();
    Color       close_hover_bg = Color::rgb_hex(0xE81123);
    Color       close_active_bg = Color::rgb_hex(0xC50F1F);
    Color       close_hover_icon_color = Color::white();
    SDL_Window* window = nullptr;
};

struct WindowCaptionButtonsResult {
    bool minimize_clicked = false;
    bool maximize_clicked = false;
    bool close_clicked = false;
    bool maximized = false;
};

struct DragPayloadView {
    uint32_t    kind_hash = 0;
    Str         label = {};
    uint64_t    u64 = 0;
    uint32_t    u32 = 0;
    const void* data = nullptr;
    uint32_t    size = 0;
};

struct TextLineCol { uint32_t line = 0; uint32_t col_byte = 0; };
struct TextUtf16Position { uint32_t line = 0; uint32_t character = 0; };
struct TextBufferEdit;
struct TextDiagnostic;
// Caller owns this POD. Initialize once, free explicitly; do not shallow-copy ownership.
struct TextBuffer {
    char* data = nullptr; uint32_t cap = 0, gap_start = 0, gap_end = 0;
    // Prefix entries are byte offsets <= gap_start. Suffix entries encode
    // byte_length - logical_start, so local typing never shifts suffix entries.
    uint32_t* line_data = nullptr; uint32_t line_cap = 0, line_gap_start = 0, line_gap_end = 0;
    TextBufferEdit* undo_ops = nullptr; uint32_t undo_cap = 0, undo_count = 0, undo_cursor = 0;
    char* undo_blob = nullptr; uint32_t undo_blob_cap = 0, undo_blob_used = 0;
    TextDiagnostic* diagnostics = nullptr; uint32_t diagnostic_count = 0, diagnostic_capacity = 0;
    uint64_t diagnostics_revision = 0;
    uint64_t version = 1;
};
bool init_text_buffer(TextBuffer*, Str initial_utf8 = {}, uint32_t initial_cap = 4096) noexcept;
void free_text_buffer(TextBuffer*) noexcept;
bool text_buffer_set(TextBuffer*, Str) noexcept;
bool text_buffer_replace(TextBuffer*, uint32_t byte_start, uint32_t byte_end, Str,
    bool record_undo = true, uint32_t before_cursor = 0, uint32_t before_anchor = 0,
    uint32_t after_cursor = 0, uint32_t after_anchor = 0, uint8_t op_group = 0, double timestamp_s = 0.0) noexcept;
uint32_t text_buffer_byte_length(const TextBuffer*) noexcept;
uint32_t text_buffer_line_count(const TextBuffer*) noexcept;
uint32_t text_buffer_line_start(const TextBuffer*, uint32_t) noexcept;
uint32_t text_buffer_line_end(const TextBuffer*, uint32_t) noexcept;
Str text_buffer_line(const TextBuffer*, uint32_t, Arena* scratch = nullptr) noexcept;
uint32_t text_buffer_copy_range(const TextBuffer*, uint32_t, uint32_t, char*, uint32_t) noexcept;
TextLineCol text_buffer_line_col(const TextBuffer*, uint32_t) noexcept;
uint32_t text_buffer_byte_offset(const TextBuffer*, uint32_t, uint32_t) noexcept;
// Zero-based positions for language services. Out-of-range positions clamp to
// the line or document end. An offset inside a scalar rounds to its start.
TextUtf16Position text_buffer_utf16_position(const TextBuffer*, uint32_t byte_offset) noexcept;
uint32_t text_buffer_byte_from_utf16(const TextBuffer*, TextUtf16Position) noexcept;
uint64_t text_buffer_revision(const TextBuffer*) noexcept;
struct TextEdit { uint32_t byte_start, byte_end; Str text; };
// Apply sorted, non-overlapping UTF-8 ranges from the expected revision as one undo step.
// Insertions at the same byte keep input order. A stale revision, invalid range or patch
// exceeding the undo budget fails without changing text, revision or undo history.
bool text_buffer_apply_edits(TextBuffer*, uint64_t expected_revision, std::span<const TextEdit> edits) noexcept;
enum class TextDiagnosticSeverity : uint8_t { Error, Warning, Information, Hint };
struct TextDiagnostic {
    uint32_t byte_start = 0, byte_end = 0;
    TextDiagnosticSeverity severity = TextDiagnosticSeverity::Error;
    Str message = {};
};
// Diagnostics are borrowed only for this call and are hidden automatically
// after the buffer revision changes.
bool text_buffer_set_diagnostics(TextBuffer*, uint64_t expected_revision,
                                 std::span<const TextDiagnostic> diagnostics) noexcept;
void text_buffer_clear_diagnostics(TextBuffer*) noexcept;
struct TextSearchMatch { uint32_t byte_start = 0u, byte_end = 0u; };
struct TextSearchOptions {
    bool case_sensitive = false;
    bool whole_word = false;
    bool regex = false;
};
bool text_buffer_find(const TextBuffer* buf, Str needle, uint32_t start_byte, bool case_sensitive, bool whole_word, TextSearchMatch* out_match) noexcept;
uint32_t text_buffer_find_all(const TextBuffer* buf, Str needle, bool case_sensitive, bool whole_word, TextSearchMatch* out_matches, uint32_t max_matches) noexcept;
bool text_buffer_find_ex(const TextBuffer* buf, Str pattern, uint32_t start_byte, const TextSearchOptions& opts, TextSearchMatch* out_match) noexcept;
uint32_t text_buffer_find_all_ex(const TextBuffer* buf, Str pattern, const TextSearchOptions& opts, TextSearchMatch* out_matches, uint32_t max_matches) noexcept;
uint32_t text_buffer_replace_all(TextBuffer* buf, Str pattern, Str replacement, const TextSearchOptions& opts) noexcept;
bool text_buffer_undo(TextBuffer*, uint32_t* out_cursor = nullptr, uint32_t* out_anchor = nullptr) noexcept;
bool text_buffer_redo(TextBuffer*, uint32_t* out_cursor = nullptr, uint32_t* out_anchor = nullptr) noexcept;
void text_buffer_clear_undo(TextBuffer*) noexcept;
struct SyntaxToken {
    uint32_t byte_start = 0, byte_end = 0; Color color = Color::theme_auto(); uint16_t font_id = kFontMono;
};
using SyntaxTokenizeFn = uint32_t (*)(uint32_t, Str, SyntaxToken*, uint32_t, void*) noexcept;
uint32_t tokenize_cpp_hlsl(uint32_t, Str, SyntaxToken*, uint32_t, void*) noexcept;
uint32_t tokenize_language(Str language, uint32_t line_index, Str line, SyntaxToken* out_tokens, uint32_t max_tokens) noexcept;
uint32_t tokenize_language_stateful(Str language, Str line, uint8_t in_state, uint8_t* out_state, SyntaxToken* out_tokens, uint32_t max_tokens) noexcept;
struct CodeLineDecoration {
    Color row_bg = {};
    Color gutter_bar_color = {};
    Str gutter_tag = {};
    Color gutter_tag_color = Color::theme_auto();
    bool has_display_line_number = false;
    uint32_t display_line_number = 0u;
    bool hide_line_number = false;
};
using CodeLineDecorateFn = bool (*)(uint32_t line_index, CodeLineDecoration* out_dec, void* user_data) noexcept;
struct CodeEditorDesc {
    uint32_t id = 0; TextBuffer* buffer = nullptr;
    Sizing width = Sizing::grow(); Sizing height = Sizing::grow();
    Padding padding = Padding::xy(10, 8);
    float font_size_px = 13; uint16_t font_id = kFontMono; float line_height_px = 0;
    bool show_line_numbers = true; float gutter_width_px = 0; uint32_t tab_width = 4;
    bool read_only = false; bool show_scrollbar = true; bool word_wrap = false;
    SyntaxTokenizeFn tokenizer = tokenize_cpp_hlsl; void* tokenizer_user_data = nullptr;
    Color background = Color::theme_auto(), gutter_background = Color::theme_auto();
    Color active_line_color = Color::theme_auto(), selection_color = Color::theme_auto();
    Color text_color = Color::theme_auto(), gutter_text_color = Color::theme_auto();
    Color gutter_active_text_color = Color::theme_auto(), caret_color = Color::theme_auto();
    Color composition_color = Color::theme_auto(), border_color = Color::theme_auto();
    Color focus_border_color = Color::theme_auto();
    float border_width = 1, focus_border_width = 1.5f; Corners radius = Corners::theme_auto();
    float scroll_fade_px = 0;
    CodeLineDecorateFn line_decorator = nullptr;
    void* line_decorator_user_data = nullptr;
    float gutter_tag_width_px = 0;
    bool auto_height = false;          // Expand height to full document + view zones and bubble wheel scroll
    bool show_overview_ruler = false;  // Render overview markers & diagnostics along scrollbar track
    bool show_sticky_header = false;   // Pin sticky_header_text at top while scrolled
    Str sticky_header_text = {};
    Str language = {};                 // Built-in multi-language syntax tokenizer when tokenizer is default/null
    bool highlight_matching_brackets = true;
    bool show_indent_guides = true;
    bool show_diagnostic_tooltips = true;
    bool show_minimap = false;         // Render right-hand miniature code overview with draggable viewport thumb
};
struct CodeEditorResult {
    bool changed = false, focused = false, composing = false;
    uint32_t cursor_byte = 0, selection_anchor_byte = 0, cursor_line = 0, cursor_col_byte = 0;
    uint32_t first_visible_line = 0, end_visible_line = 0, total_lines = 0;
    Rect ime_cursor_rect = {};
    int32_t hovered_line = -1, clicked_gutter_line = -1;
    int32_t gutter_drag_start_line = -1, gutter_drag_end_line = -1;
    bool gutter_dragging = false;
};
struct CodeViewZone {
    uint32_t zone_id = 0u;
    uint32_t after_line = 0u;
    float height_px = 0.0f;
    bool above_line = false;
    Color fill_color = {};
};
struct CodeInlayHint {
    uint32_t line_index = 0u;
    uint32_t col_byte = UINT32_MAX; // UINT32_MAX = append after line end
    Str text = {};
    Color color = Color::theme_auto();
    Color background = {};
    Color border_color = {};
    float radius_px = 4.0f;
};
struct CodeInlineHighlight {
    uint32_t line_index = 0u;
    uint32_t start_col_byte = 0u;
    uint32_t end_col_byte = 0u;
    Color background = {};
    Color border_color = {};
    float radius_px = 3.0f;
};
struct CodeOverviewMarker {
    uint32_t line_index = 0u;
    Color color = {};
    uint8_t lane = 0u; // 0 = full track, 1 = left half, 2 = right half
};
CodeEditorResult code_editor(const CodeEditorDesc&) noexcept;
// A collapsed byte offset denotes a caret and snaps to the start of its grapheme.
// Nonempty ranges keep their UTF-8 scalar-aligned byte endpoints.
void code_editor_set_cursor(uint32_t, uint32_t anchor_byte, uint32_t cursor_byte, bool scroll_into_view = true) noexcept;
void code_editor_scroll_to_line(uint32_t, uint32_t, AlignY align = AlignY::Center) noexcept;
Vec2 code_editor_scroll_offset(uint32_t editor_id) noexcept;
void code_editor_set_scroll_offset(uint32_t editor_id, Vec2 offset, bool stop_momentum = true) noexcept;
void code_editor_set_inline_completion(uint32_t editor_id, Str ghost_text) noexcept;
bool code_editor_completion_accepted(uint32_t editor_id) noexcept;
bool code_editor_completion_dismissed(uint32_t editor_id) noexcept;
void code_editor_set_search_highlights(uint32_t editor_id, Str query, bool case_sensitive = false) noexcept;
bool code_editor_set_fold(uint32_t editor_id, uint32_t start_line, uint32_t end_line, bool collapsed) noexcept;
bool code_editor_is_line_folded(uint32_t editor_id, uint32_t line) noexcept;
bool code_editor_add_cursor(uint32_t editor_id, uint32_t byte_offset) noexcept;
void code_editor_clear_extra_cursors(uint32_t editor_id) noexcept;
uint32_t code_editor_cursor_count(uint32_t editor_id) noexcept;
bool code_editor_set_view_zones(uint32_t editor_id, std::span<const CodeViewZone> zones) noexcept;
void code_editor_clear_view_zones(uint32_t editor_id) noexcept;
bool code_editor_get_view_zone_bounds(uint32_t editor_id, uint32_t zone_id, Rect* out_bounds, Rect* out_viewport_clip = nullptr) noexcept;
bool code_editor_begin_view_zone(uint32_t editor_id, uint32_t zone_id) noexcept;
void code_editor_end_view_zone() noexcept;
bool code_editor_set_inlay_hints(uint32_t editor_id, std::span<const CodeInlayHint> hints) noexcept;
void code_editor_clear_inlay_hints(uint32_t editor_id) noexcept;
bool code_editor_set_inline_highlights(uint32_t editor_id, std::span<const CodeInlineHighlight> highlights) noexcept;
void code_editor_clear_inline_highlights(uint32_t editor_id) noexcept;
bool code_editor_set_overview_markers(uint32_t editor_id, std::span<const CodeOverviewMarker> markers) noexcept;
void code_editor_clear_overview_markers(uint32_t editor_id) noexcept;

// Applied to UTF-8 ranges in logical order. Typography ranges must not overlap;
// selection/background and remote caret overlays may cross them.
enum InputStyle : uint16_t {
    InputBold=1u, InputItalic=2u, InputUnderline=4u, InputStrike=8u, InputCode=16u,
    InputHeading=32u, InputTitle=64u, InputRemoteCaret=128u, InputObject=256u
};
enum class InputCommand : uint8_t { None, Copy, Cut, Paste, PastePlain, Undo, Redo, ToggleTask };
struct TextInputHighlight {
    uint32_t byte_offset = 0;
    uint32_t byte_length = 0;
    Color text_color = {};
    Color background = {};
    Color border_color = {};
    float radius_px = 4.0f;
    bool atomic = false; // Treat range as an indivisible mention/chip for navigation and Backspace/Delete
    uint16_t style = 0;
    int32_t marker = 0; // First line only: positive ordinal, -1 bullet, -2 quote, -3/-4 unchecked/checked.
};

enum class TextInputKind : uint8_t { Text, Email, Number, Phone, Url, Search, Password };
enum class TextCapitalization : uint8_t { None, Sentences, Words, Letters };

// One row rhythm for labels, fields and actions. Explicit descriptor values win.
enum class ControlSize : uint8_t { Regular, Small, Large };
struct ControlMetrics {
    float height, font, inset_x, inset_y, gap;
    // Painted geometry is independent of the minimum pointer target.
    float indicator, switch_width, switch_height, min_target;
};
constexpr ControlMetrics control_metrics(ControlSize size = ControlSize::Regular, bool touch = false) noexcept {
    if (touch) {
        if (size == ControlSize::Small) return {44, 14, 12, 8, 6, 18, 38, 20, 44};
        if (size == ControlSize::Large) return {52, 17, 20, 12, 10, 24, 52, 28, 44};
        return {46, 15, 16, 10, 8, 20, 46, 24, 44};
    }
    if (size == ControlSize::Small) return {26, 12, 10, 4, 6, 16, 30, 16, 0};
    if (size == ControlSize::Large) return {40, 15, 16, 8, 10, 20, 46, 24, 0};
    return {32, 13, 12, 6, 8, 18, 38, 20, 0};
}

// Optional row bounds for a mark or track. Zero keeps the intrinsic footprint.
struct ControlRow {
    float min_width = 0.f, min_height = 0.f, gap = control_metrics().gap;
};

struct TextInputDesc {
    uint32_t id = 0;
    char* buffer = nullptr;            // Writable NUL-terminated UTF-8; read_only permits bounded, unterminated memory.
    uint32_t capacity = 0;             // Total byte capacity of `buffer` (including trailing '\0')
    Str placeholder = {};              // Displayed when buffer & IME preedit are both empty
    Sizing width = Sizing::grow();
    Sizing height = Sizing::fixed(control_metrics().height);
    Padding padding = Padding::xy(control_metrics().inset_x, control_metrics().inset_y);
    float font_size_px = control_metrics().font;
    uint16_t font_id = 0;
    float letter_spacing = 0.0f;
    Color text_color = Color::theme_auto();
    Color placeholder_color = Color::theme_auto();
    Color selection_color = Color::theme_auto();
    Color caret_color = Color::theme_auto();
    Color composition_color = Color::theme_auto();
    Color background = Color::theme_auto();
    Color border_color = Color::theme_auto();
    Color focus_border_color = Color::theme_auto();
    float border_width = 1.0f;
    float focus_border_width = 1.5f;
    Corners radius = Corners::theme_auto();
    bool multiline = false;
    bool word_wrap = false;
    bool read_only = false;
    bool password = false;
    bool context_menu = true;
    bool clear_button = false;
    bool escape_blurs = true;
    bool suppress_popup_keys = false;
    std::span<const TextInputHighlight> highlights = {};
    Str ghost_text = {};
    Color ghost_color = Color::theme_auto();
    bool accept_ghost_on_tab = false;
    bool submit_on_enter = false; // When multiline: bare Enter submits; Shift/Alt+Enter inserts newline.
    Color hover_border_color = Color::theme_auto();
    float focus_glow_blur = 0.0f; // The accent border provides focus; glow is opt-in.
    uint16_t leading_icon_id = kInvalidIcon;
    Color leading_icon_color = Color::theme_auto();
    bool continuous_corners = true;
    bool disabled = false;
    bool auto_grow = false;
    float min_height_px = 36.0f;
    float max_height_px = 200.0f;
    TextInputKind input_kind = TextInputKind::Text;
    TextCapitalization capitalization = TextCapitalization::None;
    bool disable_autocorrect = false;
    bool hide_touch_handles = false;
    bool delegate_edits = false; // Host handles command with the returned selection; leave native text intact.
    bool can_undo = false, can_redo = false;
};

struct TextInputResult {
    bool changed = false;
    bool submitted = false;
    bool focused = false;
    bool composing = false;
    uint32_t byte_length = 0;
    uint32_t cursor_byte = 0;
    uint32_t selection_anchor_byte = 0;
    Rect ime_cursor_rect = {};
    bool ghost_accepted = false;
    Rect caret_rect = {};
    bool pasted_image = false;
    InputCommand command = InputCommand::None;
    bool input_rejected = false;
    bool selection_changed = false;
    // With delegate_edits && changed: replace old [start,end) with new [start,insert_end).
    uint32_t edit_start = 0, edit_end = 0, insert_end = 0;
};

// Standard desktop controls. Mutable values remain caller-owned.
enum class ButtonVariant : uint8_t { Default = 0, Primary = 1, Ghost = 2, Danger = 3 };
struct ButtonDesc {
    uint32_t id = 0; Str label = {}; uint16_t icon_id = kInvalidIcon;
    ButtonVariant variant = ButtonVariant::Default;
    Sizing width = Sizing::fit(); Sizing height = Sizing::fixed(control_metrics().height);
    Padding padding = Padding::xy(control_metrics().inset_x, 0);
    float font_size_px = control_metrics().font; uint16_t font_id = kFontSans;
    Corners radius = Corners::theme_auto(); bool disabled = false; Str shortcut_hint = {};
    AlignX align_x = AlignX::Center;
};
struct CheckboxDesc {
    uint32_t id = 0; Str label = {}; bool* checked = nullptr; bool indeterminate = false;
    bool disabled = false; float box_size_px = control_metrics().indicator; float font_size_px = control_metrics().font;
    uint16_t font_id = kFontSans; Color accent = Color::theme_auto();
    ControlRow row = {};
};
struct ToggleSwitchDesc {
    uint32_t id = 0; Str label = {}; bool* value = nullptr; bool disabled = false;
    float track_width_px = control_metrics().switch_width, track_height_px = control_metrics().switch_height;
    float font_size_px = control_metrics().font;
    uint16_t font_id = kFontSans; Color on_color = Color::theme_auto();
    Color off_color = Color::theme_auto();
    Color thumb_color = Color::theme_auto();
    Color border_color = Color::theme_auto();
    Corners track_radius = Corners::theme_auto();
    Corners thumb_radius = Corners::theme_auto();
    float thumb_padding_px = 2.0f;
    float border_width = 1.0f;
    ControlRow row = {};
};
struct ProgressBarDesc {
    uint32_t id = 0; float fraction = 0; Str overlay_text = {};
    Sizing width = Sizing::grow(); Sizing height = Sizing::fixed(10); Corners radius = Corners::theme_auto();
    Color track_color = Color::theme_auto(); Color fill_color = Color::theme_auto();
    Color text_color = Color::theme_auto(); float font_size_px = 11;
};
struct TabBarDesc {
    uint32_t id = 0; uint32_t* active_tab = nullptr; Sizing width = Sizing::grow();
    float height_px = 32; float font_size_px = 12.5f;
    Color background = Color::theme_auto(); Color active_bg = Color::theme_auto();
    Color hover_bg = Color::theme_auto(); Color accent = Color::theme_auto();
    Color text_color = Color::theme_auto(); Color active_text_color = Color::theme_auto();
};
struct TabItemDesc { uint32_t id = 0; Str label = {}; uint16_t icon_id = kInvalidIcon; bool closable = false; bool disabled = false; };
struct TabItemResult { bool selected = false; bool clicked = false; bool closed = false; };
enum class SliderStyle : uint8_t { Track = 0, CompactBar = 1 };
struct SliderDesc {
    uint32_t id = 0; Str label = {}; float* value = nullptr; float min_value = 0; float max_value = 1;
    float step = 0; const char* format = "%.2f"; Sizing width = Sizing::grow(); float height_px = 26; bool disabled = false;
    Color background = Color::theme_auto(); Color fill_color = Color::theme_auto(); Color text_color = Color::theme_auto();
    SliderStyle style = SliderStyle::Track;
    Color track_color = Color::theme_auto();
    Color thumb_color = Color::theme_auto();
    float track_height_px = 4.0f;
    float thumb_size_px = 14.0f;
    bool show_value = true;
    bool vertical = false; // bottom to top; always uses the track style
    bool* change_ended = nullptr; // optional single-frame pulse on commit
    float* upper_value = nullptr; // two independent stops on one rail; value is the lower endpoint
    Str lower_label = {}, upper_label = {};
    float track_radius_px = -1.0f; // negative keeps the capsule rail
    float thumb_radius_px = -1.0f; // negative keeps the circular thumb
    Color hover_fill_color = Color::theme_auto();
    Color active_fill_color = Color::theme_auto();
    Color hover_thumb_color = Color::theme_auto();
    Color active_thumb_color = Color::theme_auto();
    Color thumb_border_color = Color::theme_auto();
    Color focus_ring_color = Color::theme_auto();
    float thumb_border_width_px = 1.0f;};
struct DragValueDesc {
    uint32_t id = 0; Str label = {}; float* value = nullptr; float min_value = -1e9f; float max_value = 1e9f;
    float speed = .1f; float step = 0; const char* format = "%.2f"; Sizing width = Sizing::fixed(110); float height_px = 26; bool disabled = false;
    Color background = Color::theme_auto(); Color fill_color = Color::theme_auto(); Color text_color = Color::theme_auto();
};
struct TooltipDesc { Str text = {}; float delay_seconds = .35f; float max_width_px = 280; float font_size_px = 12; int16_t z_index = 220; };
struct ModalDesc {
    uint32_t id = 0; bool* open = nullptr; Str title = {}; float width_px = 420; Sizing height = Sizing::fit();
    bool dismiss_on_backdrop = true; bool dismiss_on_escape = true;
    Color backdrop_color = Color::theme_auto(); Color background = Color::theme_auto();
    Color border_color = Color::theme_auto(); Corners radius = Corners::theme_auto(); int16_t z_index = 180;
};
struct ComboBoxDesc {
    uint32_t id = 0; Str label = {}; int* selected_index = nullptr; std::span<const Str> items = {};
    Sizing width = Sizing::grow(); float height_px = 28; float max_popup_height_px = 220; bool disabled = false;
    Color background = Color::theme_auto(); Color hover_bg = Color::theme_auto(); Color text_color = Color::theme_auto();
    Color border_color = Color::theme_auto(); Color focus_border_color = Color::theme_auto(); float border_width = 1.0f;
};
struct PopupDesc {
    uint32_t id = 0; uint32_t trigger_id = 0; Sizing width = Sizing::fixed(220); Sizing height = Sizing::fit();
    Padding padding = Padding::all(6); float gap = 2;
    Color background = Color::theme_auto(); Color border_color = Color::theme_auto();
    Corners radius = Corners::theme_auto(); int16_t z_index = 200;
    bool attach_to_trigger = false; bool match_trigger_width = false; bool scroll_y = true;
    float backdrop_blur = 0.0f; float shadow_blur = 20.0f; Color shadow_color = Color::theme_auto();
    bool flip_on_overflow = true;
};
struct MenuBarDesc { uint32_t id = 0; Sizing width = Sizing::grow(); float height_px = 28; Color background = Color::theme_auto(); };
struct MenuDesc { uint32_t id = 0; Str label = {}; bool disabled = false; };
struct MenuItemDesc {
    uint32_t id = 0; Str label = {}; Str shortcut_hint = {}; uint16_t icon_id = kInvalidIcon;
    bool checked = false; bool disabled = false; bool separator_after = false;
};
struct SubMenuDesc {
    uint32_t id = 0; Str label = {}; uint16_t icon_id = kInvalidIcon; bool disabled = false;
};
// Resolve the shell without drawing. Override box properties, begin_box, call
// button_behavior once inside it, then draw arbitrary contents and end_box.
Color button_base(const ButtonDesc& desc, BoxDesc& box, Color background = Color::theme_auto()) noexcept;
bool button_behavior(uint32_t id, Str label, bool disabled = false) noexcept;
bool button(const ButtonDesc& desc) noexcept;
bool checkbox(const CheckboxDesc& desc) noexcept;
bool toggle_switch(const ToggleSwitchDesc& desc) noexcept;
void progress_bar(const ProgressBarDesc& desc) noexcept;
bool begin_tab_bar(const TabBarDesc& desc) noexcept;
TabItemResult tab_item(const TabItemDesc& desc) noexcept;
void end_tab_bar() noexcept;
// Clamps *value to the current range. Returns true only for user edits.
bool slider(const SliderDesc& desc) noexcept;
bool drag_value(const DragValueDesc& desc) noexcept;
void set_tooltip(uint32_t target_id, const TooltipDesc& desc) noexcept;
void set_tooltip(uint32_t target_id, Str text) noexcept;
bool begin_modal(const ModalDesc& desc) noexcept;
void end_modal() noexcept;
void register_overlay(uint32_t element_id, int16_t z_index, bool blocks_escape = true) noexcept;
bool combo_box(const ComboBoxDesc& desc) noexcept;
void open_popup(uint32_t popup_id, Vec2 anchor_pos = {NAN,NAN}) noexcept;
void close_popup(uint32_t popup_id = 0) noexcept;
bool is_popup_open(uint32_t popup_id) noexcept;
bool begin_popup(const PopupDesc& desc) noexcept;
void end_popup() noexcept;
bool begin_context_menu(uint32_t popup_id, uint32_t target_id = 0) noexcept;
void end_context_menu() noexcept;
bool begin_menu_bar(const MenuBarDesc& desc) noexcept;
void end_menu_bar() noexcept;
bool begin_menu(const MenuDesc& desc) noexcept;
void end_menu() noexcept;
bool menu_item(const MenuItemDesc& desc) noexcept;
void menu_separator() noexcept;
bool begin_sub_menu(const SubMenuDesc& desc) noexcept;
void end_sub_menu() noexcept;

enum class SplitSizing : uint8_t { Ratio = 0, FirstFixedPx = 1, SecondFixedPx = 2 };

struct SplitDesc {
    uint32_t id = 0;
    Axis axis = Axis::Row; // Row = Left|Right (ResizeEW), Col = Top/Bottom (ResizeNS)
    Sizing width = Sizing::grow();
    Sizing height = Sizing::grow();
    float default_ratio = 0.5f;
    float min_first_px = 120.0f;
    float min_second_px = 120.0f;
    float divider_size_px = 6.0f;
    Color divider_color = Color::theme_auto();
    Color divider_hover_color = Color::theme_auto();
    Color divider_active_color = Color::theme_auto();
    float divider_hit_px = 8.0f; // Hit target is independent of divider_size_px.
    float keyboard_step_px = 8.0f;
    SplitSizing sizing = SplitSizing::Ratio;
    float* extent_px = nullptr;
    float default_extent_px = 0.0f;
    bool show_grip = true;
    Color grip_color = Color::theme_auto();
    float hover_highlight_px = 0.0f;
};

struct SplitResult {
    float ratio = 0.5f;
    bool dragging = false;
};

using VirtualItemHeightFn = float (*)(uint32_t index, void* user_data) noexcept;

struct VirtualListDesc {
    uint32_t id = 0;
    uint32_t item_count = 0;
    float item_height_px = 28.0f;
    float row_gap_px = 0.0f;
    uint32_t overscan_rows = 2u;
    Sizing width = Sizing::grow();
    Sizing height = Sizing::grow();
    Padding padding = {};
    Color background = {};
    Color border_color = {};
    float border_width = 0.0f;
    Corners radius = {};
    bool show_scrollbar = true;
    VirtualItemHeightFn measure_height_fn = nullptr;
    void* measure_user_data = nullptr;
    bool variable_height = false;
    float scroll_fade_px = 0;
    bool stick_to_bottom = false;
};

struct VirtualListSlice {
    uint32_t first_index = 0;
    uint32_t end_index = 0;
    uint32_t total_count = 0;
    double scroll_y = 0.0;
    double max_scroll_y = 0.0;
    float viewport_height = 0.0f;
    bool at_bottom = false;
};


enum class DockZone : uint8_t { None = 0, Center = 1, Left = 2, Right = 3, Top = 4, Bottom = 5 };
struct DockPaneDesc {
    uint32_t id = 0; Str title = {}; uint16_t icon_id = kInvalidIcon;
    bool closable = false; bool default_open = true;
    bool pinned = false; bool dirty = false; Color badge_color = {};
};
struct DockSpaceDesc {
    uint32_t id = 0;
    Sizing width = Sizing::grow(); Sizing height = Sizing::grow();
    float tab_bar_height_px = 30.0f; float divider_size_px = 6.0f;
    Color background = {}; Color pane_background = Color::theme_auto();
    Color pane_border_color = Color::theme_auto();
    float pane_border_width = 1.0f; Corners pane_radius = Corners::theme_auto();
    Color tab_bar_bg = Color::theme_auto(); Color tab_active_bg = Color::theme_auto();
    Color tab_hover_bg = Color::theme_auto(); Color tab_accent = Color::theme_auto();
};
bool dock_space_initialized(uint32_t dock_id) noexcept;
uint32_t dock_reset_root(uint32_t dock_id) noexcept;
bool dock_split_node(uint32_t dock_id, uint32_t node_idx, Axis axis, float default_ratio,
    uint32_t* out_first_node, uint32_t* out_second_node, uint32_t split_widget_id = 0,
    float min_first_px = 120.0f, float min_second_px = 120.0f) noexcept;
bool dock_add_pane(uint32_t dock_id, uint32_t leaf_node_idx, const DockPaneDesc& pane) noexcept;
bool dock_dock_pane(uint32_t dock_id, uint32_t pane_id, uint32_t target_pane_id, DockZone zone, float split_ratio = 0.5f) noexcept;
bool dock_reorder_pane(uint32_t dock_id, uint32_t pane_id, uint32_t target_pane_id, bool insert_after = false) noexcept;
void dock_activate_pane(uint32_t dock_id, uint32_t pane_id) noexcept;
uint32_t dock_active_pane(uint32_t dock_id, uint32_t leaf_node_idx) noexcept;
uint32_t dock_find_pane_leaf(uint32_t dock_id, uint32_t pane_id) noexcept;
bool dock_is_pane_open(uint32_t dock_id, uint32_t pane_id) noexcept;
void dock_set_pane_open(uint32_t dock_id, uint32_t pane_id, bool open) noexcept;
void begin_dock_space(const DockSpaceDesc& desc) noexcept;
uint32_t next_dock_pane() noexcept;
void end_dock_space() noexcept;
struct DockTearOffEvent {
    uint32_t dock_id = 0u;
    uint32_t pane_id = 0u;
    Vec2 screen_pos = {};
    Str title = {};
};
bool dock_detach_pane(uint32_t dock_id, uint32_t pane_id) noexcept;
bool dock_poll_tear_off(DockTearOffEvent* out_event) noexcept;
bool dock_transfer_pane(uint32_t src_dock_id, uint32_t dst_dock_id, uint32_t pane_id,
    uint32_t target_pane_id, DockZone zone, float split_ratio = 0.5f,
    SDL_Window* src_window = nullptr, SDL_Window* dst_window = nullptr) noexcept;
uint32_t dock_save_layout_json(uint32_t dock_id, char* out_buf, uint32_t cap) noexcept;
bool dock_load_layout_json(uint32_t dock_id, Str json) noexcept;
uint32_t dock_redock_window_panes(SDL_Window* closing_window, uint32_t src_dock_id, uint32_t dst_dock_id,
    uint32_t target_pane_id, DockZone zone, SDL_Window* dst_window = nullptr) noexcept;
void dock_set_pane_pinned(uint32_t dock_id, uint32_t pane_id, bool pinned) noexcept;
bool dock_is_pane_pinned(uint32_t dock_id, uint32_t pane_id) noexcept;
void dock_set_pane_dirty(uint32_t dock_id, uint32_t pane_id, bool dirty) noexcept;
void dock_set_pane_badge(uint32_t dock_id, uint32_t pane_id, Color badge_color) noexcept;
bool dock_pane_right_clicked(uint32_t dock_id, uint32_t pane_id) noexcept;
uint32_t dock_focused_leaf(uint32_t dock_id) noexcept;

inline constexpr uint32_t kMaxTableColumns = 512u;
enum class TableColumnSizing : uint8_t { Fixed = 0, Stretch = 1 };
struct TableColumnDesc {
    uint32_t id = 0; Str title = {}; TableColumnSizing sizing = TableColumnSizing::Fixed;
    float width = 120.0f; float min_width = 48.0f; float max_width = 800.0f;
    AlignX align_x = AlignX::Left; bool resizable = true; bool sortable = true;
    int8_t pin = 0; // -1 leading, 0 scrolling, +1 trailing; stable within each group.
};
// Optional caller-owned multi-selection bitmap; one bit per row. Storage remains valid through end_table.
struct TableSelection {
    uint32_t* focused_row = nullptr;
    uint32_t* anchor_row = nullptr;
    uint64_t* selected_words = nullptr;
    uint32_t word_count = 0;
};
bool table_row_selected(const TableSelection& selection, uint32_t row) noexcept;
struct TableSpan {
    uint32_t id = 0;
    uint16_t row = 0, column = 0, row_span = 1, col_span = 1;
};
struct TableSpanCellDesc {
    uint32_t index = 0; // Index into TableDesc::spans.
    Padding padding = {};
    float min_height = 0.0f;
    Color background = {};
    Color border_color = {};
    float border_width = 0.0f;
    Color hover_background = {};
    bool clickable = false;
};
struct TableSpanCellInfo {
    uint32_t id = 0;
    uint16_t row = 0, column = 0, row_span = 1, col_span = 1;
    bool hovered = false, pressed = false, clicked = false, double_clicked = false, right_clicked = false;
};
struct TableDesc {
    uint32_t id = 0; std::span<const TableColumnDesc> columns = {};
    uint32_t item_count = 0; float header_height_px = 30.0f; float row_height_px = 26.0f;
    float row_gap_px = 0.0f; uint32_t overscan_rows = 2u;
    uint32_t default_sort_column = 0; bool default_sort_descending = false;
    float cell_padding_x = 10.0f; Sizing width = Sizing::grow(); Sizing height = Sizing::grow();
    Padding padding = {}; Color background = Color::theme_auto();
    Color header_background = Color::theme_auto();
    Color zebra_color = Color::theme_auto(); Color hover_row_color = Color::theme_auto();
    Color border_color = Color::theme_auto(); float border_width = 1.0f;
    Corners radius = Corners::theme_auto(); bool show_scrollbar = true;
    bool show_column_lines = true; float header_font_size_px = 12;
    Color selected_row_color = Color::theme_auto();
    bool horizontal_scroll = true; bool keyboard_navigation = true;
    TableSelection selection = {};
    float scroll_fade_px = 0;
    // Non-empty spans select the span-grid path: header cells and body cells are
    // laid out together with colSpan/rowSpan support and internal header resize
    // handles. Columns still supply track widths and resize constraints.
    std::span<const TableSpan> spans = {};
    uint32_t span_row_count = 0;
};
struct TableResult {
    VirtualListSlice slice = {}; uint32_t sort_column = 0;
    bool sort_descending = false; bool sort_changed = false;
    bool opened = false; // Only pair a successful begin_table with end_table.
};
TableResult begin_table(const TableDesc& desc) noexcept;
bool table_next_row(uint32_t* out_row_index = nullptr, Color row_bg_override = {}, Color row_border_override = {}) noexcept;
bool table_next_column() noexcept;
// Use instead of table_next_column throughout a row. Returns source indices,
// including pinned columns and a guard band around the horizontal viewport.
bool table_next_visible_column(uint32_t* source_index) noexcept;
void table_reveal_cell(uint32_t row, uint32_t source_column) noexcept;
struct TableRowResult {
    uint32_t id = 0;
    bool hovered = false, pressed = false, clicked = false, double_clicked = false, right_clicked = false;
};
TableRowResult table_row_result(uint32_t table_id, uint32_t row_index) noexcept;
void end_table() noexcept;
float table_column_width(uint32_t table_id, uint32_t col_index) noexcept;
void set_table_column_width(uint32_t table_id, uint32_t col_index, float width_px) noexcept;
void set_table_sort(uint32_t table_id, uint32_t col_index, bool descending) noexcept;
void table_scroll_to_row(uint32_t table_id, uint32_t row_index, float row_height_px, AlignY align = AlignY::Top) noexcept;
void table_set_frozen_columns(uint32_t table_id, uint32_t frozen_count) noexcept;
uint32_t table_frozen_columns(uint32_t table_id) noexcept;
bool table_set_column_order(uint32_t table_id, std::span<const uint32_t> order) noexcept;
uint32_t table_get_column_order(uint32_t table_id, uint32_t* out_order, uint32_t cap) noexcept;

uint32_t table_span_cell_count() noexcept;
bool table_span_cell_info(uint32_t index, TableSpanCellInfo* out) noexcept;
TableSpanCellInfo table_begin_span_cell(const TableSpanCellDesc& desc) noexcept;
void table_end_span_cell() noexcept;


struct TreeNodeDesc {
    uint32_t id = 0; Str label = {}; uint16_t icon_id = kInvalidIcon;
    Color icon_color = Color::theme_auto(); Color text_color = Color::theme_auto();
    Color selected_bg = Color::theme_auto(); Color selected_accent = Color::theme_auto();
    Color hover_bg = Color::theme_auto();
    float row_height_px = 26.0f; float font_size_px = 13.0f; float indent_px = 16.0f;
    uint16_t font_id = kFontSans; bool default_open = false; bool selected = false;
    bool leaf = false; bool show_indent_guide = true; bool disabled = false;
};
struct TreeNodeResult {
    bool open = false; bool clicked = false; bool double_clicked = false;
    bool toggled = false; bool hovered = false;
};
TreeNodeResult begin_tree_node(const TreeNodeDesc& desc) noexcept;
void end_tree_node() noexcept;
bool is_tree_open(uint32_t node_id) noexcept;
void set_tree_open(uint32_t node_id, bool open) noexcept;

struct CanvasDesc {
    uint32_t id = 0;
    Sizing width = Sizing::grow();
    Sizing height = Sizing::grow();
    Vec2 default_pan = {};
    float default_zoom = 1.0f;
    float min_zoom = 0.15f;
    float max_zoom = 8.0f;
    float grid_step_world = 24.0f;
    uint32_t major_grid_subdiv = 4u;
    Color background = Color::theme_auto();
    Color minor_grid_color = Color::theme_auto();
    Color major_grid_color = Color::theme_auto();
    Color border_color = Color::theme_auto();
    float border_width = 1.0f;
    Corners radius = Corners::theme_auto();
    bool show_grid = true;
    bool interactive = true;
    bool marquee_select = false;
    Color marquee_fill = Color::theme_auto();
    Color marquee_border = Color::theme_auto();
};

struct CanvasState {
    Vec2 pan = {};
    float zoom = 1.0f;
    Rect viewport = {};
    bool panning = false;
    bool marquee_active = false;
    bool marquee_finished = false;
    Rect marquee_world = {};

    constexpr Vec2 world_to_local(Vec2 world) const noexcept { return pan + world * zoom; }
    constexpr Vec2 world_to_screen(Vec2 world) const noexcept { return Vec2{viewport.x, viewport.y} + pan + world * zoom; }
    constexpr Vec2 screen_to_world(Vec2 screen) const noexcept {
        const float inv_z = (zoom > 1e-4f) ? (1.0f / zoom) : 1.0f;
        return (screen - Vec2{viewport.x, viewport.y} - pan) * inv_z;
    }
};

struct CanvasWireDesc {
    Vec2 from_world = {};
    Vec2 to_world = {};
    Color color_start = Color::theme_auto();
    Color color_end = Color::theme_auto();
    Color glow_color = {};
    float thickness_world = 2.2f;
    float glow_world = 0.0f;
    float tangent_bias = 0.45f;
    int16_t z_index = 0;
    Axis axis = Axis::Row;
};

struct CanvasNodeDesc {
    uint32_t id = 0;
    Vec2* world_pos = nullptr;
    Vec2 pos_value = {};
    Sizing width_world = Sizing::fixed(200.0f);
    Sizing height_world = Sizing::fit();
    Padding padding_world = {};
    float gap_world = 0.0f;
    Axis axis = Axis::Col;
    Color background = Color::theme_auto();
    Color background_end = {};
    Vec2 gradient_dir = {0.0f, 1.0f};
    Color border_color = Color::theme_auto();
    float border_width_world = 1.0f;
    Corners radius_world = Corners::theme_auto();
    Color shadow_color = Color::theme_auto();
    float shadow_blur_world = 14.0f;
    Vec2 shadow_offset_world = {0.0f, 6.0f};
    int16_t z_index = 2;
    bool draggable = true;
};

struct CanvasNodeResult {
    bool hovered = false;
    bool pressed = false;
    bool dragging = false;
    bool clicked = false;
    Vec2 drag_delta_world = {};
};

Context* create_context(const ContextDesc& desc) noexcept;
void destroy_context(Context* ctx) noexcept;

Context* current_context() noexcept;
void set_current_context(Context* ctx) noexcept;

Arena* frame_arena(Context* ctx) noexcept;
SDL_GPUDevice* gpu_device(Context* ctx) noexcept;
// Headless only, before first GPU use. Destroy borrowers before resetting or
// destroying the caller-owned device. Resources remain local to each context.
bool borrow_gpu_device(Context* ctx, SDL_GPUDevice* device) noexcept;
enum class GpuStatus : uint8_t { Uninitialized = 0, Ready = 1, Failed = 2, Lost = 3 };
GpuStatus gpu_status(const Context* ctx) noexcept;
const char* gpu_driver_name(const Context* ctx) noexcept;
// Retry a failed lazy initialization between frames. nullptr keeps the original
// driver selection and "" uses the default. A ready device cannot be replaced.
bool retry_gpu_initialization(Context* ctx, const char* driver = nullptr) noexcept;
using GpuDeviceResetFn = void (*)(Context* ctx, uint64_t device_generation, void* user_data) noexcept;
// Tear down and rebuild the GPU device, pipelines, atlases, and transient targets
// in place while keeping layout, widget state, fonts, and text buffers intact.
bool recreate_gpu_device(Context* ctx, const char* driver = nullptr) noexcept;
void mark_gpu_device_lost(Context* ctx) noexcept;
uint64_t gpu_device_generation(const Context* ctx) noexcept;
void set_gpu_device_reset_callback(Context* ctx, GpuDeviceResetFn fn, void* user_data = nullptr) noexcept;
bool begin_async_readback(Context* ctx, uint32_t width, uint32_t height, Color clear_color = Color::theme_auto()) noexcept;
// Returns 1 when completed & delivered, 0 when still pending, -1 on error or no active request.
// Receive borrows mapped rows. Do not reenter or destroy the context from this callback.
int32_t poll_async_readback(Context* ctx, bool (*receive)(const uint8_t*, uint32_t, uint32_t, uint32_t, void*), void* user_data = nullptr) noexcept;

// Structured frame timing, draw-call, cache, and OS/VRAM memory trace.
enum RedrawReason : uint32_t {
    RedrawInitial=1u, RedrawBudget=2u, RedrawRequest=4u, RedrawPointer=8u, RedrawWheel=16u,
    RedrawKey=32u, RedrawText=64u, RedrawWindow=128u, RedrawMotion=256u, RedrawFocus=512u,
    RedrawCallback=1024u, RedrawState=2048u, RedrawRefill=4096u, RedrawTimer=8192u,
    RedrawLayout=16384u, RedrawMedia=32768u, RedrawHost=65536u, RedrawSignal=131072u
};
// Optional synchronous diagnostic observer. Do not re-enter the context from the sink.
using TraceCauseSink = void (*)(uint32_t reasons, uint32_t source, uint32_t handler, void* user);
void set_trace_cause_sink(Context* ctx, TraceCauseSink sink, void* user) noexcept;
void trace_cause(Context* ctx, uint32_t reasons, uint32_t source = 0, uint32_t handler = 0) noexcept;
struct FrameTraceSample {
    uint64_t frame_index = 0u;
    double layout_us = 0.0;
    double text_shape_us = 0.0;
    double prim_build_us = 0.0;
    double gpu_upload_us = 0.0;
    double gpu_submit_us = 0.0;
    uint32_t ui_draw_calls = 0u;
    uint32_t total_draw_calls = 0u;
    uint32_t blur_passes = 0u;
    uint32_t filter_passes = 0u;
    uint32_t prim_count = 0u;
    uint32_t atlas_evictions = 0u;
    uint32_t shape_cache_hits = 0u;
    uint32_t shape_cache_misses = 0u;
    uint64_t working_set_bytes = 0u;
    uint64_t private_commit_bytes = 0u;
    uint64_t estimated_vram_bytes = 0u;
    uint32_t reasons = 0, source = 0, handler = 0, focus_before = 0, focus_after = 0, pointer_target = 0;
    uint32_t state_slot = 0, binding = 0, callbacks = 0, state_writes = 0;
    uint64_t state_revision = 0;
    double update_cpu_us = 0.0;
    double frame_total_us = 0.0;
};
void set_trace_enabled(Context* ctx, bool enabled) noexcept;
bool trace_enabled(const Context* ctx) noexcept;
uint32_t trace_sample_count(const Context* ctx) noexcept;
bool trace_get_sample(const Context* ctx, uint32_t index, FrameTraceSample* out_sample) noexcept;
void trace_clear(Context* ctx) noexcept;
uint32_t trace_export_json(const Context* ctx, char* out_buf, uint32_t cap) noexcept;
struct TracePercentiles {
    uint32_t sample_count = 0u;
    double layout_p50_us = 0.0, layout_p95_us = 0.0, layout_p99_us = 0.0;
    double gpu_p50_us = 0.0, gpu_p95_us = 0.0, gpu_p99_us = 0.0;
    uint64_t peak_working_set_bytes = 0u, peak_vram_bytes = 0u;
};
bool trace_compute_percentiles(const Context* ctx, TracePercentiles* out_summary) noexcept;

// Multi-font registry & automatic cluster-safe fallback chain
enum class FontWeight : uint8_t {
    Regular = 0,
    Medium = 1,
    SemiBold = 2,
    Bold = 3,
    Italic = 4,
    Mono = 5,
};
uint16_t load_system_font(
    Context* ctx,
    Str family_name,
    FontWeight weight = FontWeight::Regular,
    uint16_t slot_hint = kInvalidFont) noexcept;
uint16_t load_font_file(
    Context* ctx,
    const char* path,
    uint16_t slot_hint = kInvalidFont,
    int32_t face_index = 0) noexcept;
uint16_t load_font_memory(
    Context* ctx,
    const void* data,
    size_t size_bytes,
    uint16_t slot_hint = kInvalidFont,
    int32_t face_index = 0) noexcept;
uint16_t create_font_variation(
    Context* ctx,
    uint16_t base_font_id,
    std::span<const FontAxisValue> axes,
    std::span<const FontFeature> default_features = {}) noexcept;
bool is_font_loaded(const Context* ctx, uint16_t font_id) noexcept;
// Configure a loaded font outside a frame; applies to measurement and all text APIs.
bool set_font_tabular_numbers(Context* ctx, uint16_t font_id, bool enabled) noexcept;
// Set per-slot preferred fallback font (checked before global fallback order; kInvalidFont clears).
bool set_font_fallback(Context* ctx, uint16_t primary_font_id, uint16_t fallback_font_id) noexcept;
// Optical font size multiplier (like CSS @font-face size-adjust), clamped to [0.5, 2.0]. Default 1.0.
bool set_font_scale_adjust(Context* ctx, uint16_t font_id, float scale_factor) noexcept;
float font_scale_adjust(const Context* ctx, uint16_t font_id) noexcept;
// Platform-native hinted bitmap cache for small, axis-aligned UI text at rest.
// Larger sizes, rotated runs, and zoomed canvas layers remain pure-GPU Slug vector outlines.
void set_hinted_small_text(Context* ctx, bool enabled) noexcept;
bool hinted_small_text(const Context* ctx) noexcept;
// Opt-in 3-channel RGB LCD subpixel text (default false: single-channel R8_UNORM grayscale for 1-DC batching & 1/4 VRAM).
void set_lcd_subpixel_text(Context* ctx, bool enabled) noexcept;
bool lcd_subpixel_text(const Context* ctx) noexcept;

// Zero-atlas SVG path -> Slug vector icon compiler
struct SvgStrokeDesc {
    Vec4 view_box = {0.0f, 0.0f, 24.0f, 24.0f};
    float stroke_width = 2.0f;
    StrokeCap cap = StrokeCap::Round;
    StrokeJoin join = StrokeJoin::Round;
    float miter_limit = 4.0f;
    uint16_t slot_hint = kInvalidIcon;
};

struct SvgIconLayer {
    Str path_d = {};
    bool stroked = false;
    SvgStrokeDesc stroke = {};
    uint8_t color_slot = 0; // 0 = primary, 1 = secondary, 2 = tertiary, 3 = quaternary
    float opacity = 1.0f;
};

uint16_t register_svg_stroke_icon(Context* ctx, Str svg_path_d, const SvgStrokeDesc& desc = {}) noexcept;
uint16_t register_svg_icon(
    Context* ctx,
    Str svg_path_d,
    Vec4 view_box = {0.0f, 0.0f, 24.0f, 24.0f},
    uint16_t slot_hint = kInvalidIcon) noexcept;
uint16_t register_svg_layered_icon(
    Context* ctx,
    std::span<const SvgIconLayer> layers,
    Vec4 view_box = {0.0f, 0.0f, 24.0f, 24.0f},
    uint16_t slot_hint = kInvalidIcon) noexcept;
inline uint16_t register_svg_layered_icon(
    Context* ctx,
    std::initializer_list<SvgIconLayer> layers,
    Vec4 view_box = {0.0f, 0.0f, 24.0f, 24.0f},
    uint16_t slot_hint = kInvalidIcon) noexcept {
    return register_svg_layered_icon(
        ctx,
        std::span<const SvgIconLayer>(layers.begin(), layers.size()),
        view_box,
        slot_hint);
}
uint16_t register_svg_duotone_icon(
    Context* ctx,
    Str fill_path_d,
    Str stroke_path_d,
    const SvgStrokeDesc& stroke_desc = {},
    float fill_opacity = 0.22f) noexcept;
uint16_t builtin_icon(Context* ctx, Str name) noexcept;
void unregister_icon(Context* ctx, uint16_t icon_id) noexcept;
bool is_icon_loaded(const Context* ctx, uint16_t icon_id) noexcept;

void process_event(Context* ctx, const SDL_Event& event) noexcept;

// Event-driven 0% idle sleep / wakeup scheduler:
// - needs_redraw() is true when input events or running animations require frames.
// - wait_events() blocks inside SDL_WaitEvent when idle, or polls non-blocking at full refresh when animating.
// - wake_up() is thread-safe and pushes a custom SDL user event to wake an idle event loop.
bool needs_redraw(const Context* ctx) noexcept;
void request_redraw(Context* ctx = nullptr) noexcept;
void wake_up(Context* ctx = nullptr) noexcept;
bool wait_events(Context* ctx, SDL_Event* first_event_out, int32_t timeout_ms = -1) noexcept;

// begin_frame binds ctx as the active thread context; end_frame finalizes ctx (or current_context()).
void begin_frame(Context* ctx, const FrameDesc& desc) noexcept;
void set_a11y_override(const A11yOverrideDesc& desc) noexcept;
void emit_a11y_node(uint32_t element_id, A11yRole role, Str label, Str value_text = {},
    uint32_t state_flags = A11yState_None, uint32_t actions_mask = 0u,
    float value_num = 0.0f, Rect bounds = {}) noexcept;
void emit_a11y_range_node(uint32_t element_id, A11yRole role, Str label, Str value_text,
    uint32_t state_flags, uint32_t actions_mask, float value_num, float min_value, float max_value, Rect bounds = {}) noexcept;
void announce_a11y(Str message, A11yLiveMode priority = A11yLiveMode::Polite,
    Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
Str last_a11y_announcement(A11yLiveMode* out_priority = nullptr, uint64_t* out_seq = nullptr,
    const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
std::span<const A11yNode> frame_a11y_nodes(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
const A11yNode* find_a11y_node(uint32_t element_id, const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
bool perform_a11y_action(uint32_t element_id, A11yAction action, float numeric_value = 0, Str text_value = {}, Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
// A custom widget consumes matching actions in its active frame. Text is borrowed until frame end.
bool take_a11y_action(uint32_t element_id, A11yAction action, float* numeric_value = nullptr, Str* text_value = nullptr) noexcept;
const char* a11y_role_name(A11yRole role) noexcept;
void set_os_a11y_enabled(Context* ctx, bool enabled) noexcept;
bool os_a11y_enabled(const Context* ctx = nullptr) noexcept;
bool os_a11y_active(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
void end_frame(Context* ctx = nullptr) noexcept;
struct SafeAreaInsets {
    float top = 0, right = 0, bottom = 0, left = 0;
};

enum class AppLifecycleState : uint8_t { Foreground = 0, Background = 1, Terminating = 2 };
using AppLifecycleFn = void (*)(Context* ctx, AppLifecycleState state, void* user_data);
using LowMemoryFn = void (*)(Context* ctx, void* user_data);
enum class HapticStyle : uint8_t { Light = 0, Medium = 1, Heavy = 2, Selection = 3, Success = 4, Warning = 5, Error = 6 };
enum class InputDensity : uint8_t { Auto = 0, Desktop = 1, Touch = 2 };

// Main thread. Destroy the returned window with SDL_DestroyWindow.
SDL_Window* create_mobile_window(const char* title, uint64_t flags = 0) noexcept;
bool is_mobile_platform() noexcept;
// Insets are in Etch logical pixels. Pass nullptr to restore SDL safe-area tracking.
SafeAreaInsets window_safe_area_insets(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
void set_window_safe_area_override(Context* ctx, const SafeAreaInsets* insets, SDL_Window* window = nullptr) noexcept;
SafeAreaInsets window_keyboard_insets(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
void set_window_keyboard_insets(Context* ctx, SafeAreaInsets insets, SDL_Window* window = nullptr) noexcept;
void set_input_density(Context* ctx, InputDensity density) noexcept;
InputDensity input_density(const Context* ctx = nullptr) noexcept;
bool is_touch_density(const Context* ctx = nullptr) noexcept;
AppLifecycleState app_lifecycle_state(const Context* ctx = nullptr) noexcept;
void set_app_lifecycle_callback(Context* ctx, AppLifecycleFn fn, void* user_data = nullptr) noexcept;
void set_low_memory_callback(Context* ctx, LowMemoryFn fn, void* user_data = nullptr) noexcept;
void trim_memory(Context* ctx, bool aggressive = false) noexcept;
void trigger_haptic(HapticStyle style) noexcept;

// Main thread. Destroy the returned window with SDL_DestroyWindow.
SDL_Window* create_desktop_window(const char* title, float logical_w, float logical_h, uint64_t flags = 0) noexcept;
// display_id=0 selects the primary display; pointer variant selects the cursor's display.
SDL_Window* create_desktop_window_on_display(const char* title, float logical_w, float logical_h, uint32_t display_id, uint64_t flags = 0) noexcept;
SDL_Window* create_desktop_window_at_pointer(const char* title, float logical_w, float logical_h, uint64_t flags = 0) noexcept;
bool set_desktop_window_min_size(SDL_Window* window, float logical_w, float logical_h) noexcept;
void begin_window_frame(Context* ctx, SDL_Window* window, float dt) noexcept;
void begin_window_frame(Context* ctx, SDL_Window* window, const WindowFrameDesc& desc) noexcept;
void end_window_frame(Context* ctx = nullptr) noexcept;
bool needs_window_redraw(const Context* ctx, SDL_Window* window) noexcept;
void request_window_redraw(Context* ctx, SDL_Window* window) noexcept;

std::span<const Prim> frame_prims(const Context* ctx) noexcept;
FrameStats frame_stats(const Context* ctx) noexcept;

// Submitted means a drawable frame was queued. Skipped is nonfatal (e.g. hidden Vulkan window).
enum class WindowRenderResult : uint8_t { Failed, Skipped, Submitted };
WindowRenderResult render_window(
    Context* ctx,
    Color clear_color = Color::theme_auto(),
    SDL_Window* window_override = nullptr) noexcept;

struct RenderTargetDesc {
    SDL_GPUTexture* texture = nullptr;
    uint32_t width = 0u;
    uint32_t height = 0u;
    uint32_t sdl_texture_format = 0u;
    Color clear_color = Color::theme_auto();
};
// Submits the finished UI frame to mip zero of a same-device 2D color target.
bool render_to_texture(Context* ctx, const RenderTargetDesc& desc) noexcept;
void release_window(Context* ctx, SDL_Window* window) noexcept;
uint32_t claimed_window_count(const Context* ctx) noexcept;

void set_window_refresh_callback(Context* ctx, WindowRefreshFn fn, void* user_data = nullptr) noexcept;
void set_window_chrome(const WindowChromeDesc& desc, SDL_Window* window = nullptr) noexcept;
void window_drag_region(Rect rect_logical) noexcept;
void window_client_region(Rect rect_logical) noexcept;
// Register each frame. The ID overload resolves this frame's completed layout bounds.
void window_maximize_button_region(Rect rect_logical) noexcept;
void window_maximize_button_region(uint32_t element_id) noexcept;
WindowHit evaluate_window_hit(const Context* ctx, Vec2 logical_pos, SDL_Window* window = nullptr) noexcept;
void minimize_window(SDL_Window* window = nullptr) noexcept;
void maximize_window(SDL_Window* window = nullptr) noexcept;
void restore_window(SDL_Window* window = nullptr) noexcept;
bool is_window_maximized(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
bool is_window_minimized(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
bool set_window_fullscreen(bool fullscreen, SDL_Window* window = nullptr) noexcept;
bool is_window_fullscreen(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
Padding window_safe_insets(const Context* ctx = nullptr, SDL_Window* window = nullptr) noexcept;
bool begin_title_bar(const TitleBarDesc& desc = {}) noexcept;
void end_title_bar() noexcept;
WindowCaptionButtonsResult window_caption_buttons(const WindowCaptionButtonsDesc& desc = {}) noexcept;

using ReadPixelsFn = bool (*)(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t pitch_bytes, void* user_data);
struct ReadPixelsDesc {
    uint32_t frame_width = 0, frame_height = 0;
    uint32_t x = 0, y = 0, width = 0, height = 0;
    Color clear_color = Color::theme_auto();
    ReadPixelsFn receive = nullptr;
    void* user_data = nullptr;
};
// Synchronously render the finished frame and download its requested rectangle.
// Zero extent reaches the corresponding frame edge. The callback borrows mapped
// sRGB RGBA8 rows until it returns and must not reenter the context.
bool render_headless_pixels(Context* ctx, const ReadPixelsDesc& desc) noexcept;
bool render_headless_png(
    Context* ctx,
    uint32_t width,
    uint32_t height,
    const char* out_png_path,
    Color clear_color = Color::theme_auto()) noexcept;

// Implicit-context declarative UI flow (operates on current_context()).
using ShaderSurfaceId = uint32_t; // Zero is invalid; handles carry a slot generation.
struct ShaderSurfaceCode {
    const void* data = nullptr;
    size_t size = 0;
    const char* entrypoint = "ps_main";
};
struct ShaderSurfaceCreateDesc {
    ShaderSurfaceCode spirv = {}, dxil = {}, msl = {};
    bool continuous_time = false;
    float max_fps = 60;
    uint32_t num_samplers = 0; // 0..4 fragment samplers at t0..t3 / s0..s3, space2.
    bool sampler_mirror_repeat = false;
    bool enable_feedback = false;
};
struct ShaderSurfaceEvalDesc {
    uint32_t width = 1, height = 1;
    uint64_t revision = 0;
    Vec4 params[4] = {};
    SDL_GPUTexture* textures[4] = {};
    bool enabled = true;
};
// Fragment shaders receive TEXCOORD0 UV and one 80-byte uniform at b0,space3:
// float4 viewport_time (width,height,time,frame), followed by float4 params[4].
// Output is premultiplied linear RGBA16F. On the context owner thread: creation copies
// the bytecode and entrypoints for later GPU resource recovery.
ShaderSurfaceId create_shader_surface(Context*, const ShaderSurfaceCreateDesc&) noexcept;
void destroy_shader_surface(Context*, ShaderSurfaceId) noexcept;
// Evaluate once per frame, before drawing the returned borrowed texture. A surface
// belongs to its first window until release_window(); keep it alive through render.
SDL_GPUTexture* eval_shader_surface(Context*, ShaderSurfaceId, const ShaderSurfaceEvalDesc&) noexcept;

enum class TerminalColorMode : uint8_t { Default, Ansi16, Ansi256, TrueColor };
enum class TerminalUnderlineStyle : uint8_t { None = 0, Single = 1, Double = 2, Curly = 3, Dotted = 4 };
enum class TerminalCursorShape : uint8_t { Underline = 0, Block = 1, Bar = 2, Hollow = 3 };
struct TerminalColor { TerminalColorMode mode = TerminalColorMode::Default; uint32_t value = 0; }; // TrueColor: 0xRRGGBB
struct TerminalCell {
    uint32_t codepoint = ' ';
    TerminalColor foreground = {}, background = {};
    uint8_t width = 1; // 2 for a wide leading cell, 0 for its continuation.
    bool bold = false, underline = false, inverse = false;
    bool italic = false, dim = false, strikethrough = false;
    TerminalUnderlineStyle underline_style = TerminalUnderlineStyle::None;
    TerminalColor underline_color = {};
    uint32_t hyperlink_id = 0u;
    const char* grapheme_utf8 = nullptr; // Optional multi-codepoint cluster (ZWJ emoji / VS16 / combining marks)
    uint16_t grapheme_len = 0u;
};
struct TerminalInlineImage {
    uint32_t col = 0u, row = 0u, cols = 1u, rows = 1u;
    SDL_GPUTexture* texture = nullptr;
    Vec2 uv_min = {0.0f, 0.0f};
    Vec2 uv_max = {1.0f, 1.0f};
};
struct TerminalSearchMatch {
    uint32_t row = 0u;
    uint32_t start_col = 0u;
    uint32_t end_col = 0u; // exclusive column index
    bool active = false;
};
struct TerminalGridDesc {
    uint32_t id = 0;
    std::span<const TerminalCell> cells = {}; // Caller-owned physical row ring; no parser or retained copy.
    uint32_t columns = 80, rows = 24, first_row = 0;
    float cell_width_px = 9, line_height_px = 20, font_size_px = 14;
    uint16_t font_id = kFontMono;
    Color foreground = Color::theme_auto(), background = Color::theme_auto();
    int32_t cursor_column = -1, cursor_row = -1;
    Color cursor_color = Color::theme_auto();
    SpringSpec cursor_motion = SpringSpec::snappy();
    TerminalCursorShape cursor_shape = TerminalCursorShape::Underline;
    bool cursor_visible = true;
    bool focusable = false;
    bool auto_fit_container = false;
    uint16_t font_italic_id = kFontItalic;
    int32_t selection_start_col = -1, selection_start_row = -1;
    int32_t selection_end_col = -1, selection_end_row = -1;
    bool selection_block = false;
    Color selection_color = Color::theme_auto();
    uint32_t hovered_hyperlink_id = 0u;
    std::span<const TerminalInlineImage> inline_images = {};
    std::span<const TerminalSearchMatch> search_matches = {};
    Color search_match_color = Color::theme_auto();
    Color search_active_color = Color::theme_auto();
    bool interactive_selection = false; // Built-in mouse drag, double-click word, triple-click line selection
    std::span<const Color> ansi_palette = {}; // Optional 16-entry custom ANSI color palette
    bool capture_keyboard_input = false; // Forward focused key/IME/paste input in TerminalGridResult
    bool bracketed_paste = false;        // Wrap pasted_text in ESC[200~ ... ESC[201~
    bool mouse_reporting = false;        // Report pointer button & cell motion events for PTY SGR 1006
};
struct TerminalGridResult {
    bool focused = false;
    bool hovered = false;
    bool clicked = false;
    bool right_clicked = false;
    int32_t hovered_col = -1, hovered_row = -1;
    int32_t clicked_col = -1, clicked_row = -1;
    uint32_t hovered_hyperlink_id = 0u;
    uint32_t clicked_hyperlink_id = 0u;
    uint32_t visible_columns = 0u, visible_rows = 0u;
    Rect ime_cursor_rect = {};
    bool has_selection = false;
    int32_t sel_start_col = -1, sel_start_row = -1;
    int32_t sel_end_col = -1, sel_end_row = -1;
    bool selection_changed = false;
    float wheel_delta_y = 0.0f;
    Str typed_text = {};
    uint32_t key_pressed = 0u;
    uint16_t key_mods = 0u;
    bool key_repeat = false;
    Str pasted_text = {};
    bool mouse_moved = false;
    bool mouse_down = false;
    bool mouse_released = false;
    uint8_t mouse_button = 0u; // 0=none, 1=left, 2=middle, 3=right
    Str hovered_url = {};      // Auto-detected http(s):// URL under hovered cell
    Str clicked_url = {};      // Auto-detected http(s):// URL clicked this frame
};
TerminalGridResult terminal_grid(const TerminalGridDesc&) noexcept;
uint32_t terminal_encode_key(uint32_t keycode, uint16_t mods, bool app_cursor, char* out_buf, uint32_t cap) noexcept;
uint32_t terminal_encode_mouse_sgr(uint8_t button, int32_t col, int32_t row, uint16_t mods, bool pressed, bool motion, char* out_buf, uint32_t cap) noexcept;

enum class SheetEdge : uint8_t { Bottom, Left, Right };
struct SheetDesc {
    uint32_t id = 0;
    bool* open = nullptr;
    SheetEdge edge = SheetEdge::Bottom;
    float extent_px = 360;
    float snap_points[8] = {0,.5f,1}; // Strictly increasing normalized visible fractions.
    uint32_t snap_count = 3;
    uint32_t* snap_index = nullptr; // Optional caller-owned selection; updated after a drag.
    Color background = Color::theme_auto();
    SpringSpec motion = SpringSpec::fluid();
    int16_t z_index = 160;
    bool dismiss_on_backdrop = false;
    bool dismiss_on_escape = false;
    bool show_handle = true;
    Color backdrop_color = {};
    Color border_color = {};
    float border_width = 0.0f;
    float corner_radius_px = 16.0f;
    float inset_px = 0.0f;
    float backdrop_blur = 0.0f;
    float top_inset_px = 0.0f; // When > 0, overrides top edge inset independently of inset_px (e.g. clear frameless titlebar).
    Color shadow_color = {};
    float shadow_blur = 0.0f;
    Vec2 shadow_offset = {};
};
bool begin_sheet(const SheetDesc&) noexcept; // Call end_sheet only when true.
void end_sheet() noexcept;

void begin_box(const BoxDesc& desc = {}) noexcept;
void end_box() noexcept;
void box(const BoxDesc& desc = {}) noexcept;
void text(Str content, const TextDesc& desc = {}) noexcept;
void text_spans(std::span<const TextSpan> spans, const RichTextDesc& desc = {}) noexcept;
inline void text_spans(std::initializer_list<TextSpan> spans, const RichTextDesc& desc = {}) noexcept {
    text_spans(std::span<const TextSpan>(spans.begin(), spans.size()), desc);
}
void begin_selection_group(uint32_t group_id) noexcept;
void end_selection_group() noexcept;
void image(const ImageDesc& desc) noexcept;
void icon(const IconDesc& desc) noexcept;

// Box-local immediate 2D vector drawing (coordinates relative to the currently open begin_box)
void draw_rect(const RectDrawDesc& desc) noexcept;
void draw_line(const LineDesc& desc) noexcept;
void draw_filled_polygon(const FilledPolygonDesc& desc) noexcept;
void draw_filled_path(const FilledPathDesc& desc) noexcept;
void draw_area_series(const AreaSeriesDesc& desc) noexcept;
void draw_polyline(const PolylineDesc& desc) noexcept;
void draw_bezier(const BezierDesc& desc) noexcept;
void draw_ring(const RingDesc& desc) noexcept;
void draw_icon(const IconDrawDesc& desc) noexcept;
struct FontMetrics {float ascent = 0, descent = 0, line_height = 0;};
FontMetrics font_metrics(uint16_t font_id = kFontSans, float size = 0.0f) noexcept;
Vec2 measure_text(Str text, uint16_t font_id = kFontSans, float size = 0.0f, float letter_spacing = 0.0f) noexcept;
void draw_text(const TextDrawDesc& desc) noexcept;
// Invoked at end_frame after layout, with local logical bounds from this frame.
// The callback may measure/read state and call draw_*; it must not build layout or change UI state.
// user_data must remain valid until end_frame returns. No second layout pass is required.
using LayoutDrawFn = void (*)(Rect local_bounds, void* user_data) noexcept;
void draw_after_layout(LayoutDrawFn callback, void* user_data = nullptr, bool foreground = false) noexcept;
void draw_image(const ImageDrawDesc& desc) noexcept;

uint32_t create_sprite_rgba(Context* ctx, const TextureDesc& desc) noexcept;
bool update_sprite_rgba(Context* ctx, uint32_t sprite_id, uint32_t width, uint32_t height,
    const void* rgba_pixels, uint32_t row_pitch_bytes = 0) noexcept;
uint32_t load_sprite_file(Context* ctx, const char* path, bool srgb = true) noexcept;
uint32_t load_sprite_memory(Context* ctx, const void* data, size_t size_bytes, bool srgb = true) noexcept;
void destroy_sprite(Context* ctx, uint32_t sprite_id) noexcept;
Vec2 sprite_size(const Context* ctx, uint32_t sprite_id) noexcept;
uint32_t sprite_count(const Context* ctx) noexcept;

LoadedTexture create_texture_rgba(Context* ctx, const TextureDesc& desc) noexcept;
// Upload calls copy caller pixels immediately, share a queued GPU batch, and flush before Etch rendering.
// Call explicitly before consuming updated textures with external SDL GPU commands (same owning thread).
bool flush_texture_uploads(Context* ctx) noexcept;
bool update_texture_rgba(
    Context* ctx,
    SDL_GPUTexture* texture,
    uint32_t width,
    uint32_t height,
    const void* rgba_pixels,
    uint32_t row_pitch_bytes = 0) noexcept;
// The caller owns a 2D RGBA8 texture; the rectangle must fit its mip-zero dimensions.
// Partial uploads preserve all texels outside the rectangle and copy caller pixels immediately.
bool update_texture_region_rgba(Context* ctx, SDL_GPUTexture* texture,
    uint32_t x, uint32_t y, uint32_t width, uint32_t height,
    const void* rgba_pixels, uint32_t row_pitch_bytes = 0) noexcept;

struct AnimatedImage;
struct VideoSurface;
// next_ms is the next absolute media position. A null texture and finite deadline means decoding is pending.
struct MediaFrame {
    SDL_GPUTexture* texture = nullptr;
    uint32_t width = 0, height = 0;
    uint64_t starts_ms = 0, next_ms = UINT64_MAX;
};
struct AnimatedImageDesc {
    size_t decoded_byte_budget = 64u * 1024u * 1024u;
};
// Position is the host's media clock. Stop advancing it to pause. UINT64_MAX means no wakeup.
// Submit draws using the borrowed frame before seeking, requesting another frame or destroying the player.
AnimatedImage* load_animated_image_memory(Context*, const void* bytes, size_t size, const AnimatedImageDesc& = {}) noexcept;
AnimatedImage* load_animated_image_file(Context*, const char* path, const AnimatedImageDesc& = {}) noexcept;
MediaFrame animated_image_frame(AnimatedImage*, uint64_t position_ms, bool visible = true) noexcept;
void destroy_animated_image(AnimatedImage*) noexcept;

// The backend owns its same-device, sampleable RGBA texture. Keep each returned frame valid through
// submission. reset_device runs while the old device is alive, after outstanding GPU work completes.
using VideoAcquireFn = SDL_GPUTexture* (*)(void*, SDL_GPUDevice*, uint64_t generation, uint64_t position_ms,
    uint64_t* starts_ms, uint64_t* next_ms, uint32_t* width, uint32_t* height);
using VideoDeviceResetFn = void (*)(void*, SDL_GPUDevice*);
using VideoCloseFn = void (*)(void*);
// Return duration in milliseconds or UINT64_MAX. Set exhausted when a native source reports end of stream.
using VideoTimingFn = uint64_t (*)(void*, bool* exhausted);
enum class VideoFrameState : uint32_t { Unknown, Ready, Ended, Hidden };
struct VideoSurfaceStatus {
    uint64_t duration_ms = UINT64_MAX;
    VideoFrameState state = VideoFrameState::Unknown;
};
// Pull one borrowed interleaved float PCM packet. Its lifetime ends at the next read or close.
// seek_us = -1 continues; otherwise reset the track cursor to that exact media time.
struct VideoPcm { const float* data; uint64_t start_us; uint32_t frames, channels, sample_rate; };
enum class VideoPcmRead : uint32_t { Data, Again, End, NoTrack, Error };
using VideoPcmFn = VideoPcmRead (*)(void*, int64_t seek_us, VideoPcm*);
enum class VideoAudioState : uint32_t { Paused, Active, Ended, NoTrack, Unsupported, Error, Buffering };
struct VideoAudioControl {
    uint64_t position_ms; float rate, volume; bool playing, muted, discontinuity;
    uint32_t output_device; // optional borrowed SDL playback device; zero opens an owned default logical device
};
VideoAudioState video_surface_audio(VideoSurface*, const VideoAudioControl&) noexcept;
struct VideoBackendVTable {
    void* user_data = nullptr;
    VideoAcquireFn acquire = nullptr;
    VideoDeviceResetFn reset_device = nullptr;
    VideoCloseFn close = nullptr;
    VideoTimingFn timing = nullptr;
    VideoPcmFn pcm = nullptr;
};
VideoSurface* create_video_surface(Context*, const VideoBackendVTable&) noexcept;
MediaFrame video_surface_frame(VideoSurface*, uint64_t position_ms, bool visible = true) noexcept;
// Reports the last requested position. Hidden playback suppresses Ended until visible playback resumes.
VideoSurfaceStatus video_surface_status(const VideoSurface*) noexcept;
void destroy_video_surface(VideoSurface*) noexcept;

enum class NativeVideoSample : uint32_t { D3D11Texture = 1, CVPixelBuffer, GstSample };
enum class NativeVideoTransfer : uint32_t { GpuImport, CpuUpload };
// During import the decoder lends an ID3D11Texture2D (+ subresource), CVPixelBufferRef or GstSample*.
// The host imports or converts on the GPU, synchronizes the decoder with this SDL device, and retains
// native references until sampling completes. Returned textures use the same lifetime as VideoAcquireFn.
using VideoImportFn = SDL_GPUTexture* (*)(void*, SDL_GPUDevice*, uint64_t device_generation,
    uint32_t native_sample_type, void* native_sample, uint32_t subresource, uint32_t width, uint32_t height);
struct NativeVideoDesc {
    const char* source = nullptr;
    NativeVideoTransfer transfer = NativeVideoTransfer::GpuImport;
    VideoImportFn import = nullptr;
    VideoDeviceResetFn reset_device = nullptr;
    void* user_data = nullptr;
};
// CpuUpload requests software-readable decoder output. On Windows, GpuImport with no callback uses
// an SDL D3D12 build with ETCH_SDL_VIDEO_IMPORT. Explicit importers can support other devices.
VideoSurface* open_native_video(Context*, const NativeVideoDesc&) noexcept;
bool native_video_available() noexcept;

struct SvgRasterDesc {
    uint32_t width_px = 0;         // 0 = intrinsic width * scale (or aspect-matched to height_px)
    uint32_t height_px = 0;        // 0 = intrinsic height * scale (or aspect-matched to width_px)
    float    scale = 2.0f;         // HiDPI scale factor when width_px == 0 && height_px == 0
    bool     srgb = true;
    bool     generate_mipmaps = true;
};

LoadedTexture load_texture_file(Context* ctx, const char* path, bool srgb = true) noexcept;
LoadedTexture load_texture_memory(Context* ctx, const void* data, size_t size_bytes, bool srgb = true) noexcept;
LoadedTexture load_svg_file(Context* ctx, const char* path, const SvgRasterDesc& desc = {}) noexcept;
LoadedTexture load_svg_memory(Context* ctx, const void* data, size_t size_bytes, const SvgRasterDesc& desc = {}) noexcept;
bool register_svg_font_file(const char* family, bool bold, bool italic, const char* path) noexcept;
bool register_svg_font_memory(const char* family, bool bold, bool italic, const void* data, size_t size_bytes) noexcept;
void destroy_texture(Context* ctx, LoadedTexture* tex) noexcept;
void destroy_texture(Context* ctx, SDL_GPUTexture* tex) noexcept;
// Thread-safe pure-CPU image/SVG decoding for off-UI-thread asset pipelines (no GPU device calls).
struct DecodedImage {
    uint8_t* rgba = nullptr;
    uint32_t width = 0u;
    uint32_t height = 0u;
};
bool decode_image_memory(const void* data, size_t size_bytes, DecodedImage* out_image) noexcept;
bool rasterize_svg_memory(const void* data, size_t size_bytes, const SvgRasterDesc& desc, DecodedImage* out_image) noexcept;
void free_decoded_image(DecodedImage* image) noexcept;

TextInputResult text_input(const TextInputDesc& desc) noexcept;
// A collapsed byte offset denotes a caret and snaps to the start of its grapheme.
// Nonempty ranges keep their UTF-8 scalar-aligned byte endpoints.
void set_text_selection(uint32_t element_id, uint32_t anchor_byte, uint32_t cursor_byte) noexcept;
bool has_text_selection(uint32_t element_id = 0) noexcept;
Str selected_text(uint32_t element_id = 0, Arena* arena = nullptr) noexcept;
void clear_text_selection(uint32_t element_id = 0) noexcept;
enum class ImeClauseStyle : uint8_t { Input, Converted, Target };
struct ImeClause { uint32_t byte_start, byte_end; ImeClauseStyle style; };
struct ImeSurroundingText {
    Str text = {};              // Borrowed UTF-8 context around the selection.
    uint32_t document_byte_start = 0, selection_start = 0, selection_end = 0;
};
// Byte offsets are local to their respective strings. Views expire on the next edit or frame.
std::span<const ImeClause> ime_clauses(const Context* ctx = nullptr) noexcept;
ImeSurroundingText ime_surrounding_text(const Context* ctx = nullptr) noexcept;
Rect ime_cursor_rect(const Context* ctx = nullptr) noexcept;
void request_text_input(uint32_t element_id, Rect ime_cursor_rect = {}) noexcept;
Str typed_text(uint32_t element_id = 0) noexcept;
struct ClipboardImageData {
    const uint8_t* bytes = nullptr;
    uint32_t size_bytes = 0;
    Str mime_type = {};
};
bool set_clipboard_text(const char* utf8_text) noexcept;
Str get_clipboard_text(Arena* arena = nullptr) noexcept;
bool set_clipboard_image(const uint8_t* rgba_pixels, uint32_t width, uint32_t height, uint32_t row_pitch_bytes = 0) noexcept;
ClipboardImageData get_clipboard_image(Arena* arena = nullptr) noexcept;
struct ClipboardMimeData {
    const uint8_t* bytes = nullptr;
    uint32_t size_bytes = 0u;
};
struct MimeDragEntry;
bool set_clipboard_mime(std::span<const MimeDragEntry> entries) noexcept;
ClipboardMimeData get_clipboard_mime(Str mime_type, Arena* arena = nullptr) noexcept;
bool has_clipboard_mime(Str mime_type) noexcept;

// Asynchronous native OS folder & file dialogs (non-blocking; completion wakes wait_events()).
struct FileDialogFilter {
    const char* name = nullptr;    // Human-readable label, e.g. "Images"
    const char* pattern = nullptr; // Semicolon-separated extensions ("png;jpg") or "*"
};
struct FileDialogResult {
    bool ready = false;
    bool cancelled = false;
    bool error = false;
    uint32_t request_tag = 0;
    int32_t selected_filter = -1;
    std::span<const Str> paths = {};
};
bool open_folder_dialog(Context* ctx, SDL_Window* parent_window = nullptr, const char* default_location = nullptr, uint32_t request_tag = 0, bool allow_many = false) noexcept;
bool open_file_dialog(Context* ctx, SDL_Window* parent_window = nullptr, std::span<const FileDialogFilter> filters = {}, const char* default_location = nullptr, uint32_t request_tag = 0, bool allow_many = false) noexcept;
bool open_save_file_dialog(Context* ctx, SDL_Window* parent_window = nullptr, std::span<const FileDialogFilter> filters = {}, const char* default_location = nullptr, uint32_t request_tag = 0) noexcept;
FileDialogResult poll_file_dialog(Context* ctx = nullptr, Arena* arena = nullptr) noexcept;
// A private result destination for independent UI clients sharing a context. All calls
// except the platform's completion callback are on the context owner thread. The
// context may shut down first: an outstanding inbox then stays empty until destroyed.
struct FileDialogInbox;
enum class FileDialogKind : uint8_t { OpenFile, OpenFolder, SaveFile };
FileDialogInbox* create_file_dialog_inbox(Context* ctx) noexcept;
void destroy_file_dialog_inbox(FileDialogInbox* inbox) noexcept;
bool start_file_dialog(FileDialogInbox* inbox, FileDialogKind kind, SDL_Window* parent_window,
                       std::span<const FileDialogFilter> filters, const char* default_location,
                       uint32_t request_tag, bool allow_many) noexcept;
FileDialogResult poll_file_dialog_inbox(FileDialogInbox* inbox, Arena* arena = nullptr) noexcept;

// Desktop OS integration: external URLs, window attention/progress, notifications & system tray
enum class WindowFlashKind : uint8_t { Cancel = 0, Brief = 1, UntilFocused = 2 };
enum class WindowProgressState : uint8_t { None = 0, Indeterminate = 1, Normal = 2, Paused = 3, Error = 4 };
struct DesktopNotificationDesc {
    Str title = {};
    Str body = {};
    uint32_t tag = 0u;
    bool silent = false;
};
struct TrayItemDesc {
    uint32_t id = 0u;
    Str label = {};
    bool checked = false;
    bool checkbox = false;
    bool disabled = false;
    bool separator = false;
    std::span<const TrayItemDesc> submenu = {};
};
struct MenuBarItemDesc {
    uint32_t id = 0u;
    Str label = {};
    Str shortcut = {};
    bool separator = false;
    bool disabled = false;
    bool checked = false;
    std::span<const MenuBarItemDesc> children = {};
};
struct Tray;
bool open_url(Str url) noexcept;
bool flash_window(SDL_Window* window, WindowFlashKind kind = WindowFlashKind::Brief) noexcept;
bool set_window_progress(SDL_Window* window, WindowProgressState state, float value_0_to_1 = 0.0f) noexcept;
bool system_beep() noexcept;
bool notify_desktop(Context* ctx, const DesktopNotificationDesc& desc) noexcept;
uint32_t desktop_notification_count(const Context* ctx = nullptr) noexcept;
Tray* create_tray(Context* ctx, Str tooltip) noexcept;
void destroy_tray(Tray* tray) noexcept;
bool tray_set_tooltip(Tray* tray, Str tooltip) noexcept;
bool tray_set_icon_rgba(Tray* tray, const uint8_t* rgba_pixels, uint32_t width, uint32_t height) noexcept;
bool tray_set_menu(Tray* tray, std::span<const TrayItemDesc> items) noexcept;
uint32_t tray_poll_clicked_item(Tray* tray) noexcept;
bool set_native_menu_bar(Context* ctx, SDL_Window* window, std::span<const MenuBarItemDesc> menus) noexcept;
uint32_t poll_native_menu_item(Context* ctx = nullptr) noexcept;

// Interaction, pointer capture, focus navigation, cursor & layout queries
// Sample once per ID per frame; the first call or box sets the shared spring.
// Use these [0,1] weights for custom content that tracks an interactive shell.
struct InteractionFeedback { float hover = 0.f, press = 0.f; };
InteractionFeedback interaction_feedback(uint32_t element_id, SpringSpec spec = SpringSpec::snappy()) noexcept;
// Use one selection weight for mark, fill and text. Snaps on mount or after a gap.
float choice_progress(uint32_t element_id, bool selected) noexcept;
bool hovered(uint32_t element_id) noexcept;
uint32_t topmost_hovered_id() noexcept;
bool pressed(uint32_t element_id) noexcept;
bool clicked(uint32_t element_id) noexcept;
bool clicked_without_drag(uint32_t element_id, float max_drag_px = 6.0f) noexcept;
// Dirty subtree caching: returns true on miss (caller builds subtree and calls end_cached_subtree()),
// returns false on O(1) cache hit (replays cached bounds, prims, hitboxes & A11y without rebuilding).
bool begin_cached_subtree(uint32_t id, uint64_t content_hash) noexcept;
// Reuse solved layout for a revisioned subtree of flow boxes and plain text.
// Returns true to declare its contents and call end_cached_subtree(). A cache hit
// returns false. Update revision when declarations or parent sizing change.
// Handle input and app state outside the scope. Box hover colors animate at paint
// time. Unsupported contents fall back to ordinary declaration each frame.
bool begin_cached_layout(uint32_t id, uint64_t revision) noexcept;
void end_cached_subtree() noexcept;
void invalidate_cached_subtree(uint32_t id, Context* ctx = nullptr) noexcept;
bool active(uint32_t element_id) noexcept;
uint32_t active_id() noexcept;
void set_active(uint32_t element_id) noexcept;
bool focused(uint32_t element_id) noexcept;
uint32_t focused_id() noexcept;
void request_focus(uint32_t element_id) noexcept;
void set_cursor(Cursor cursor) noexcept;
Rect element_bounds(uint32_t element_id) noexcept;
// Snapshot from the last completed frame, in logical screen pixels. Only named boxes
// are supported. visible_bounds intersects ancestor clip bounding rectangles; rounded
// masks and overlapping siblings can further occlude it. No frame-arena pointers escape.
struct ElementGeometry {
    Rect bounds = {}, visible_bounds = {};
    Vec2 local_scale = {1,1}; // Screen pixels per box-local unit, including Canvas zoom.
    float opacity = 0;
};
bool element_geometry(uint32_t element_id, ElementGeometry* out_geometry) noexcept;
// Allows positions outside the box for captured drags; false leaves output unchanged.
bool screen_to_element_local(uint32_t element_id, Vec2 screen_pos, Vec2* out_local) noexcept;


// Pro desktop input, shortcuts, popover dismissal & file drops
struct FrameKeyEvent {
    uint32_t keycode = 0u;
    uint16_t mods = 0u;
    bool repeat = false;
    bool consumed = false;
};
uint16_t key_mods() noexcept;
bool key_pressed(uint32_t keycode, bool include_repeat = false) noexcept;
bool consume_key_pressed(uint32_t keycode, bool include_repeat = false) noexcept;
uint32_t frame_key_count() noexcept;
bool frame_key_at(uint32_t index, FrameKeyEvent* out_event) noexcept;
bool consume_frame_key_at(uint32_t index) noexcept;
bool shortcut(uint16_t required_mods, uint32_t keycode, bool allow_when_typing = false) noexcept;
bool consume_shortcut(uint16_t required_mods, uint32_t keycode, bool allow_when_typing = false) noexcept;

Vec2 pointer_pos() noexcept;
Vec2 pointer_delta() noexcept;
Vec2 pointer_velocity() noexcept;
bool right_clicked(uint32_t element_id) noexcept;
bool right_clicked_anywhere() noexcept;
bool double_clicked(uint32_t element_id) noexcept;
bool dragging(uint32_t element_id, float threshold_px = 3.0f) noexcept;
// Registered overlays share one keyboard owner: highest z, last registered on ties.
bool overlay_accepts_keyboard(uint32_t id) noexcept;
bool should_close_popover(uint32_t popover_id, uint32_t trigger_id = 0) noexcept;

// Start from the current native window while the left pointer is held. The
// Windows call returns the drop outcome. AppKit starts a nonblocking session.
enum class OsDragResult : uint8_t { Unavailable, Failed, Started, Dropped, Cancelled };
OsDragResult start_os_drag_files(std::span<const char* const> absolute_utf8_paths) noexcept;
OsDragResult start_os_drag_text(Str text) noexcept;
OsDragResult start_os_drag_image(std::span<const uint8_t> encoded_png) noexcept;
std::span<const Str> dropped_files() noexcept;
bool is_os_dragging() noexcept;
Vec2 os_drop_pos() noexcept;
bool os_drag_hovering(uint32_t element_id) noexcept;
std::span<const Str> dropped_files_on(uint32_t element_id) noexcept;
std::span<const Str> dropped_texts() noexcept;
std::span<const Str> dropped_texts_on(uint32_t element_id) noexcept;
void begin_focus_scope(uint32_t scope_id, bool trap_tab = true) noexcept;
void end_focus_scope() noexcept;
bool keyboard_focus_visible(uint32_t element_id = 0) noexcept;

bool begin_drag_payload(
    uint32_t source_id,
    uint32_t kind_hash,
    Str label,
    const void* data,
    uint32_t size,
    uint64_t u64 = 0,
    uint32_t u32 = 0) noexcept;
bool is_dragging_payload(uint32_t kind_hash = 0) noexcept;
bool peek_drag_payload(DragPayloadView* out_view, uint32_t kind_hash = 0) noexcept;
bool accept_drag_payload(uint32_t target_id, uint32_t kind_hash, DragPayloadView* out_view) noexcept;
struct MimeDragEntry {
    Str mime_type = {};
    const uint8_t* bytes = nullptr;
    uint32_t size = 0u;
};
bool begin_mime_drag_payload(uint32_t source_id, Str label, std::span<const MimeDragEntry> entries) noexcept;
uint32_t mime_drag_format_count() noexcept;
bool peek_mime_drag_entry(Str mime_type, MimeDragEntry* out_entry) noexcept;
bool accept_mime_drag_payload(uint32_t target_id, Str mime_type, MimeDragEntry* out_entry) noexcept;

// Application-level command registry, shortcut conflict detection, and recent history
struct CommandDesc {
    uint32_t id = 0u;
    Str name = {};
    Str title = {};
    Str category = {};
    uint16_t shortcut_mods = 0u;
    uint32_t shortcut_keycode = 0u;
    bool enabled = true;
    bool allow_when_typing = false;
    uint32_t scope_id = 0u;
    uint16_t chord_mods = 0u;
    uint32_t chord_keycode = 0u;
};
bool register_command(Context* ctx, const CommandDesc& desc) noexcept;
bool unregister_command(Context* ctx, uint32_t command_id) noexcept;
bool set_command_enabled(Context* ctx, uint32_t command_id, bool enabled) noexcept;
bool is_command_enabled(const Context* ctx, uint32_t command_id) noexcept;
bool rebind_command_shortcut(Context* ctx, uint32_t command_id, uint16_t mods, uint32_t keycode,
    uint16_t chord_mods = 0u, uint32_t chord_keycode = 0u) noexcept;
uint32_t find_command_shortcut_conflict(const Context* ctx, uint16_t mods, uint32_t keycode, uint32_t ignore_id = 0u) noexcept;
uint32_t poll_triggered_command(Context* ctx = nullptr) noexcept;
bool dispatch_command(Context* ctx, uint32_t command_id) noexcept;
uint32_t recent_command_count(const Context* ctx) noexcept;
uint32_t recent_command_at(const Context* ctx, uint32_t index) noexcept;
uint32_t command_count(const Context* ctx) noexcept;
bool get_command(const Context* ctx, uint32_t index, CommandDesc* out_desc) noexcept;
void push_command_scope(uint32_t scope_id) noexcept;
void pop_command_scope() noexcept;
bool push_focus_restore_point(Context* ctx = nullptr) noexcept;
uint32_t pop_focus_restore_point(Context* ctx = nullptr) noexcept;
struct FuzzyMatchResult {
    bool matched = false;
    int32_t score = 0;
    uint32_t match_count = 0u;
};
FuzzyMatchResult fuzzy_match(Str pattern, Str candidate, uint32_t* out_positions = nullptr, uint32_t max_positions = 0u) noexcept;

struct AutomationQuery {
    A11yRole role = A11yRole::None;
    Str label_contains = {};
    uint32_t required_states = 0u;
    uint32_t forbidden_states = 0u;
};
uint32_t automation_find_nodes(const Context* ctx, const AutomationQuery& query, uint32_t* out_ids, uint32_t max_ids, SDL_Window* window = nullptr) noexcept;
bool automation_assert_node(const Context* ctx, const AutomationQuery& query, A11yNode* out_node = nullptr, SDL_Window* window = nullptr) noexcept;
float time_scale(const Context* ctx) noexcept;

// Analytic damped spring animator, DPI/hairline metrics & inertial scroll container control
float dpi_scale(const Context* ctx = nullptr) noexcept;
float hairline_px(const Context* ctx = nullptr) noexcept;
float spring(uint32_t anim_id, float target, SpringSpec spec = {}) noexcept;
float spring(uint32_t anim_id, float target, float initial_value, SpringSpec spec = {}) noexcept;
Vec2 spring_vec2(uint32_t anim_id, Vec2 target, SpringSpec spec = {}) noexcept;
Color spring_color(uint32_t anim_id, Color target, SpringSpec spec = {}) noexcept;
float spring_angle(uint32_t anim_id, float target_rad, SpringSpec spec = {}) noexcept;
void spring_impulse(uint32_t anim_id, float velocity) noexcept;
void spring_vec2_impulse(uint32_t anim_id, Vec2 velocity) noexcept;
void spring_handoff(uint32_t anim_id, float current_value, float velocity) noexcept;
void spring_vec2_handoff(uint32_t anim_id, Vec2 current_value, Vec2 velocity) noexcept;
void layout_handoff_offset(uint32_t element_id, Vec2 visual_offset, Vec2 velocity) noexcept;
Vec2 scroll_delta() noexcept;
Vec2 scroll_max(uint32_t element_id) noexcept;
Vec2 scroll_overscroll(uint32_t id) noexcept;
Vec2 scroll_offset(uint32_t element_id) noexcept;
void set_scroll_offset(uint32_t element_id, Vec2 offset, bool stop_momentum = true) noexcept;
void scroll_into_view(uint32_t scroll_container_id, uint32_t item_id, float margin_px = 6.0f) noexcept;
bool scroll_stuck_to_bottom(uint32_t element_id) noexcept;
void set_scroll_stuck_to_bottom(uint32_t element_id, bool stuck) noexcept;

// Resizable Split Pane
SplitResult begin_split(const SplitDesc& desc) noexcept;
void split_second() noexcept;
void end_split() noexcept;
float split_ratio(uint32_t split_id) noexcept;
void set_split_ratio(uint32_t split_id, float ratio) noexcept;

// Million-Row Virtual List (double-precision scrolling, O(visible) layout)
VirtualListSlice begin_virtual_list(const VirtualListDesc& desc) noexcept;
void end_virtual_list() noexcept;
void virtual_list_set_item_height(uint32_t list_id, uint32_t row_index, float height_px) noexcept;
void virtual_list_invalidate_heights(uint32_t list_id) noexcept;
double virtual_list_scroll_offset(uint32_t list_id) noexcept;
void set_virtual_list_scroll_offset(uint32_t list_id, double offset_y, bool stop_momentum = true) noexcept;
// In an active frame, a jump before begin_virtual_list() uses that declaration's measurements.
void virtual_list_scroll_to_row(
    uint32_t list_id,
    uint32_t row_index,
    float item_height_px,
    AlignY align = AlignY::Top) noexcept;
bool virtual_list_is_at_bottom(uint32_t list_id) noexcept;
void virtual_list_scroll_to_bottom(uint32_t list_id, bool stop_momentum = true) noexcept;

// Infinite 2D Canvas & Node-Graph Wires
CanvasState begin_canvas(const CanvasDesc& desc) noexcept;
void end_canvas() noexcept;
void canvas_wire(const CanvasWireDesc& desc) noexcept;
CanvasNodeResult begin_canvas_node(const CanvasNodeDesc& desc) noexcept;
void end_canvas_node() noexcept;
CanvasState canvas_state(uint32_t canvas_id) noexcept;
void set_canvas_view(uint32_t canvas_id, Vec2 pan, float zoom) noexcept;

// F12 Real-Time Performance & Batch Inspector HUD
void set_debug_hud_open(Context* ctx, bool open) noexcept;
bool debug_hud_open(const Context* ctx = nullptr) noexcept;
void set_debug_wireframe(Context* ctx, bool enabled) noexcept;
bool debug_wireframe(const Context* ctx = nullptr) noexcept;

struct CollapsibleScope {
    CollapsibleResult result = {};
    ~CollapsibleScope() noexcept { if (result.visible) end_collapsible(); }
};
#define ETCH_COLLAPSIBLE(...) \
    if (::etch::CollapsibleScope ETCH_CONCAT(_etch_col_, __LINE__) = {::etch::begin_collapsible(__VA_ARGS__)}; \
        ETCH_CONCAT(_etch_col_, __LINE__).result.visible)

struct CollapseScope {
    bool visible = false;
    ~CollapseScope() noexcept { if (visible) end_collapse(); }
};
#define ETCH_COLLAPSE(...) \
    if (::etch::CollapseScope ETCH_CONCAT(_etch_collapse_, __LINE__) = {::etch::begin_collapse(__VA_ARGS__)}; \
        ETCH_CONCAT(_etch_collapse_, __LINE__).visible)

struct BoxScope {
    bool active = true;
    ~BoxScope() noexcept { end_box(); }
};

#define ETCH_CONCAT_INNER(a, b) a##b
#define ETCH_CONCAT(a, b) ETCH_CONCAT_INNER(a, b)
#define ETCH_BOX(...) \
    if (::etch::BoxScope ETCH_CONCAT(_etch_box_, __LINE__) = (::etch::begin_box(__VA_ARGS__), ::etch::BoxScope{}); \
        ETCH_CONCAT(_etch_box_, __LINE__).active)

struct LayerScope {
    bool active = true;
    ~LayerScope() noexcept { pop_layer(); }
};
#define ETCH_LAYER(...) \
    for (::etch::LayerScope ETCH_CONCAT(_etch_layer_, __LINE__) = (::etch::push_layer(__VA_ARGS__), ::etch::LayerScope{}); \
         ETCH_CONCAT(_etch_layer_, __LINE__).active; ETCH_CONCAT(_etch_layer_, __LINE__).active = false)

struct PresenceScope {
    PresenceResult result = {};
    ~PresenceScope() noexcept { if (result.visible) pop_layer(); }
};
#define ETCH_PRESENCE(id, mounted) \
    for (::etch::PresenceScope ETCH_CONCAT(_etch_presence_, __LINE__) = {::etch::presence(id, mounted)}; \
         ETCH_CONCAT(_etch_presence_, __LINE__).result.visible && \
             (::etch::push_layer({.opacity = ETCH_CONCAT(_etch_presence_, __LINE__).result.opacity}), true); \
         ::etch::pop_layer(), ETCH_CONCAT(_etch_presence_, __LINE__).result.visible = false)

struct ThemeScope {
    bool active = true;
    ~ThemeScope() noexcept { pop_theme(); }
};
#define ETCH_THEME(...) \
    if (::etch::ThemeScope ETCH_CONCAT(_etch_theme_, __LINE__) = (::etch::push_theme(__VA_ARGS__), ::etch::ThemeScope{}); \
        ETCH_CONCAT(_etch_theme_, __LINE__).active)

} // namespace etch

#endif // ETCH_H
