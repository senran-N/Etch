// Etch Acoustics — Precision Desktop Material, Vibrancy, Motion, Mipmap & Terminal Showcase.
// Public-API only, Orthodox C++20 (zero STL heap containers, zero exceptions/RTTI).
#include <etch/etch.h>
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "etch_surface_demo_dxil.h"
#include "etch_surface_demo_spv.h"
#include "etch_surface_demo_msl.h"

namespace {
using namespace etch;

struct Showcase {
    ShaderSurfaceId aurora = 0u;
    LoadedTexture spectrum_dark = {};
    LoadedTexture spectrum_light = {};
    TerminalCell cells[8 * 64] = {};
    uint32_t tab = 0u;
    uint32_t snap = 1u;
    bool drawer = true;
    bool light_mode = false;
};

void label(const char* value, float size, Color color, uint16_t font = kFontSans,
           uint32_t opentype_flags = OpenTypeFlag_None) noexcept {
    text(str_cstr(value), {
        .color = color,
        .font_size_px = size,
        .font_id = font,
        .wrap = false,
        .opentype_flags = opentype_flags,
    });
}

void fill_terminal(Showcase* app) noexcept {
    static constexpr const char* kLines[8] = {
        "00:14:02.118  engine   48.0 kHz / 24-bit / 64 smp  (0.38 ms)",
        "00:14:02.121  dsp.eq   linear-phase FIR 4096 taps  [bypass: off]",
        "00:14:02.124  dsp.lim  true-peak ceiling -1.0 dBTP (4x OS)",
        "00:14:02.130  surface  harmonic field RGBA16F ready (3.2 ms)",
        "00:14:02.136  vibrancy kawase 2-pass blur + specular rim active",
        "00:14:02.142  mipmaps  384x384 transfer curve trilinear cover",
        "00:14:02.148  status   nominal - clock locked, 0 xruns",
        "> ",
    };
    const uint32_t c_time = app->light_mode ? 0x7A7A86u : 0x62626Eu;
    const uint32_t c_tag  = app->light_mode ? 0x2E5CE0u : 0x7AA2F7u;
    const uint32_t c_ok   = app->light_mode ? 0x24754Au : 0x68B388u;
    const uint32_t c_body = app->light_mode ? 0x24242Au : 0xC8C8D0u;

    for (uint32_t row = 0u; row < 8u; ++row) {
        const size_t len = std::strlen(kLines[row]);
        for (uint32_t col = 0u; col < 64u; ++col) {
            auto& cell = app->cells[row * 64u + col];
            cell = {};
            cell.codepoint = (col < len)
                ? static_cast<uint32_t>(static_cast<unsigned char>(kLines[row][col]))
                : static_cast<uint32_t>(' ');
            uint32_t rgb = c_body;
            if (row == 7u) {
                rgb = c_tag;
            } else if (col < 12u) {
                rgb = c_time;
            } else if (col >= 14u && col < 22u) {
                rgb = (row == 6u) ? c_ok : c_tag;
            } else if (row == 6u && col >= 23u && col < 30u) {
                rgb = c_ok;
            }
            cell.foreground = {TerminalColorMode::TrueColor, rgb};
        }
    }
}

LoadedTexture create_transfer_curve_texture(Context* ctx, bool light_mode) noexcept {
    constexpr uint32_t kW = 384u;
    constexpr uint32_t kH = 384u;
    auto* px = static_cast<uint8_t*>(std::malloc(size_t(kW) * size_t(kH) * 4u));
    if (!px) return {};

    const auto clamp01 = [](float v) noexcept -> float {
        return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
    };
    const auto to_u8 = [&](float v) noexcept -> uint8_t {
        return static_cast<uint8_t>(clamp01(v) * 255.0f + 0.5f);
    };
    const auto smooth_aa = [](float d, float half_w) noexcept -> float {
        const float edge = half_w + 0.9f;
        if (d >= edge) return 0.0f;
        if (d <= half_w - 0.9f) return 1.0f;
        const float t = (edge - d) / 1.8f;
        return t * t * (3.0f - 2.0f * t);
    };

    // Analytic parametric EQ transfer curve (in normalized y where 0.5 = 0 dB).
    const auto eval_eq = [](float u) noexcept -> float {
        // Gentle sub roll-off below 40 Hz, clean mud cut around 240 Hz, presence lift & air shelf.
        const float hp   = 0.13f * std::exp(-u * 13.0f);
        const float dip  = 0.12f * std::exp(-((u - 0.28f) * (u - 0.28f)) / 0.0085f);
        const float lift = -0.10f * std::exp(-((u - 0.58f) * (u - 0.58f)) / 0.016f);
        const float air  = -0.09f / (1.0f + std::exp(-(u - 0.72f) * 16.0f));
        return 0.52f + hp + dip + lift + air;
    };
    const auto eval_ref = [](float u) noexcept -> float {
        // Subtle smoothed spectrum envelope underneath.
        const float base = 0.70f - 0.16f * std::exp(-((u - 0.24f) * (u - 0.24f)) / 0.032f)
                         - 0.12f * std::exp(-((u - 0.58f) * (u - 0.58f)) / 0.045f)
                         + 0.035f * std::sin(u * 26.0f) * std::exp(-u * 1.1f);
        return base;
    };

    const float bg_r = light_mode ? 0.976f : 0.055f;
    const float bg_g = light_mode ? 0.976f : 0.055f;
    const float bg_b = light_mode ? 0.980f : 0.062f;

    const float maj_r = light_mode ? 0.875f : 0.125f;
    const float maj_g = light_mode ? 0.875f : 0.125f;
    const float maj_b = light_mode ? 0.890f : 0.138f;

    const float min_r = light_mode ? 0.935f : 0.082f;
    const float min_g = light_mode ? 0.935f : 0.082f;
    const float min_b = light_mode ? 0.942f : 0.092f;

    const float eq_r = light_mode ? 0.180f : 0.420f;
    const float eq_g = light_mode ? 0.360f : 0.576f;
    const float eq_b = light_mode ? 0.878f : 1.000f;

    const float ref_r = light_mode ? 0.540f : 0.450f;
    const float ref_g = light_mode ? 0.545f : 0.460f;
    const float ref_b = light_mode ? 0.580f : 0.500f;

    const float node_u[3] = {0.28f, 0.58f, 0.80f};

    for (uint32_t y = 0u; y < kH; ++y) {
        const float fy = static_cast<float>(y);
        const float v = (fy + 0.5f) / static_cast<float>(kH);
        for (uint32_t x = 0u; x < kW; ++x) {
            const float fx = static_cast<float>(x);
            const float u = (fx + 0.5f) / static_cast<float>(kW);

            float r = bg_r;
            float g = bg_g;
            float b = bg_b;

            // Fine logarithmic-feel vertical frequency & dB reticle.
            const bool zero_db = (y == static_cast<uint32_t>(kH * 0.52f));
            const bool major_grid = (x % 64u == 0u) || (y % 64u == 0u);
            const bool minor_grid = (x % 32u == 0u) || (y % 32u == 0u);
            if (zero_db) {
                const float mix = light_mode ? 0.35f : 0.26f;
                const float z = light_mode ? 0.50f : 0.52f;
                r = r * (1.0f - mix) + z * mix;
                g = g * (1.0f - mix) + z * mix;
                b = b * (1.0f - mix) + z * mix;
            } else if (major_grid) {
                r = maj_r; g = maj_g; b = maj_b;
            } else if (minor_grid) {
                r = min_r; g = min_g; b = min_b;
            }

            // Secondary measured spectrum envelope (subtle neutral trace + soft fill).
            const float yr = eval_ref(u);
            const float yr_next = eval_ref(u + 1.0f / static_cast<float>(kW));
            const float slope_r = (yr_next - yr) * static_cast<float>(kH);
            const float dist_r = std::fabs(fy - yr * static_cast<float>(kH)) / std::sqrt(1.0f + slope_r * slope_r);
            if (v > yr) {
                const float fill_a = std::exp(-(v - yr) * 4.5f) * (light_mode ? 0.08f : 0.09f);
                r = r * (1.0f - fill_a) + ref_r * fill_a;
                g = g * (1.0f - fill_a) + ref_g * fill_a;
                b = b * (1.0f - fill_a) + ref_b * fill_a;
            }
            const float cov_r = smooth_aa(dist_r, 0.85f) * 0.55f;
            r = r * (1.0f - cov_r) + ref_r * cov_r;
            g = g * (1.0f - cov_r) + ref_g * cov_r;
            b = b * (1.0f - cov_r) + ref_b * cov_r;

            // Primary parametric EQ curve (crisp Euclidean AA + subtle band fill to 0 dB).
            const float yq = eval_eq(u);
            const float yq_next = eval_eq(u + 1.0f / static_cast<float>(kW));
            const float slope_q = (yq_next - yq) * static_cast<float>(kH);
            const float dist_q = std::fabs(fy - yq * static_cast<float>(kH)) / std::sqrt(1.0f + slope_q * slope_q);

            const float y_zero = 0.52f;
            const float lo_y = (yq < y_zero) ? yq : y_zero;
            const float hi_y = (yq > y_zero) ? yq : y_zero;
            if (v >= lo_y && v <= hi_y) {
                const float band_a = light_mode ? 0.11f : 0.14f;
                r = r * (1.0f - band_a) + eq_r * band_a;
                g = g * (1.0f - band_a) + eq_g * band_a;
                b = b * (1.0f - band_a) + eq_b * band_a;
            }

            const float cov_q = smooth_aa(dist_q, 1.35f);
            r = r * (1.0f - cov_q) + eq_r * cov_q;
            g = g * (1.0f - cov_q) + eq_g * cov_q;
            b = b * (1.0f - cov_q) + eq_b * cov_q;

            // Crisp minimal EQ control-point rings along the transfer curve.
            for (int bi = 0; bi < 3; ++bi) {
                const float bx = node_u[bi] * static_cast<float>(kW);
                const float by = eval_eq(node_u[bi]) * static_cast<float>(kH);
                const float dist = std::sqrt((fx - bx) * (fx - bx) + (fy - by) * (fy - by));
                const float fill_c = smooth_aa(dist, 3.2f);
                const float ring_c = smooth_aa(std::fabs(dist - 4.4f), 1.05f);
                r = r * (1.0f - fill_c) + bg_r * fill_c;
                g = g * (1.0f - fill_c) + bg_g * fill_c;
                b = b * (1.0f - fill_c) + bg_b * fill_c;
                r = r * (1.0f - ring_c) + eq_r * ring_c;
                g = g * (1.0f - ring_c) + eq_g * ring_c;
                b = b * (1.0f - ring_c) + eq_b * ring_c;
            }

            const size_t idx = (size_t(y) * size_t(kW) + size_t(x)) * 4u;
            px[idx + 0] = to_u8(r);
            px[idx + 1] = to_u8(g);
            px[idx + 2] = to_u8(b);
            px[idx + 3] = 255u;
        }
    }

    LoadedTexture tex = create_texture_rgba(ctx, {
        .rgba_pixels = px,
        .width = kW,
        .height = kH,
        .srgb = true,
        .debug_name = light_mode ? "showcase_eq_light_mip" : "showcase_eq_dark_mip",
        .generate_mipmaps = true,
    });
    std::free(px);
    return tex;
}

void signal_stage_card(const char* index_tag, const char* title, const char* detail,
                       const char* metric, Vec2 pos, Color dot_color, bool light_mode) noexcept {
    const Color glass_bg = light_mode
        ? Color::rgba8(252, 252, 254, 198)
        : Color::rgba8(18, 18, 22, 168);
    const Color border = light_mode
        ? Color::rgba8(20, 20, 24, 34)
        : Color::rgba8(255, 255, 255, 34);
    const Color title_col = light_mode ? Color::rgb_hex(0x141416) : Color::rgb_hex(0xEDEDEF);
    const Color sub_col   = light_mode ? Color::rgb_hex(0x5A5A64) : Color::rgb_hex(0x9A9AA6);
    const Color meta_col  = light_mode ? Color::rgb_hex(0x6E6E7A) : Color::rgb_hex(0x7C7C88);

    begin_box({
        .id = id(title),
        .axis = Axis::Col,
        .width = Sizing::fixed(228.0f),
        .height = Sizing::fixed(88.0f),
        .padding = Padding::xy(14.0f, 12.0f),
        .gap = 6.0f,
        .background = glass_bg,
        .border_color = border,
        .border_width = 1.0f,
        .radius = Corners::all(8.0f),
        .attach_to = AttachTo::Parent,
        .anchor_parent = Anchor::TopLeft,
        .floating_offset = pos,
        .z_index = 2,
        .backdrop_blur = 14.0f,
        .continuous_corners = true,
        .hover_border_color = light_mode ? Color::rgba8(20, 20, 24, 68) : Color::rgba8(255, 255, 255, 68),
        .hover_scale = 1.015f,
        .press_scale = 0.99f,
        .top_rim_alpha = light_mode ? 0.55f : 0.24f,
        .elevation = Elevation::Md,
        .backdrop_saturation = 1.25f,
        .backdrop_brightness = light_mode ? 1.03f : 1.04f,
        .backdrop_noise = 0.012f,
    });
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .gap = 7.0f, .align_y = AlignY::Center});
    box({
        .width = Sizing::fixed(6.0f),
        .height = Sizing::fixed(6.0f),
        .background = dot_color,
        .radius = Corners::all(3.0f),
    });
    label(index_tag, 10.5f, meta_col, kFontMono, OpenTypeFlag_TabularNums);
    box({.width = Sizing::grow()});
    label(metric, 10.5f, sub_col, kFontMono, OpenTypeFlag_TabularNums);
    end_box();

    label(title, 14.0f, title_col, kFontBold);
    label(detail, 11.5f, sub_col, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
}

void build_ui(Context* ctx, Showcase* app) noexcept {
    const Theme& t = theme(ctx);
    const bool light = (t.id == ThemeId::Light);

    const Color status_ok = light ? Color::rgb_hex(0x238252) : Color::rgb_hex(0x4CB782);
    const Color status_amber = light ? Color::rgb_hex(0xB87314) : Color::rgb_hex(0xD99B38);
    const Color hairline = t.border_subtle;
    const Color well_bg = light ? Color::rgb_hex(0xF1F1F3) : Color::rgb_hex(0x0D0D0F);
    const Color well_shadow = light ? Color::rgba8(20, 20, 24, 28) : Color::rgba8(0, 0, 0, 145);
    const Color seg_track = light ? Color::rgb_hex(0xE9E9ED) : Color::rgb_hex(0x141417);
    const Color seg_thumb = light ? Color::white() : Color::rgb_hex(0x232328);

    // Subtle calibrated LUFS meter gradient in perceptual Oklab space (neutral -> cobalt -> warm peak).
    const GradientDesc meter_grad = {
        .kind = GradientKind::Linear,
        .oklab = true,
        .dir = {1.0f, 0.0f},
        .stop_count = 3u,
        .stops = {
            {light ? Color::rgb_hex(0x5478E0) : Color::rgb_hex(0x3B6AE8), 0.00f},
            {light ? Color::rgb_hex(0x2E5CE0) : Color::rgb_hex(0x6B93FF), 0.78f},
            {status_amber, 1.00f},
        },
    };

    const float bottom_pad = app->drawer ? 82.0f : 18.0f;
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .background = t.bg_canvas,
    });

    // Top Application Chrome Bar (38px, clean hairline bottom border, zero neon badges)
    begin_box({
        .axis = Axis::Row,
        .width = Sizing::grow(),
        .height = Sizing::fixed(40.0f),
        .padding = Padding::xy(20.0f, 0.0f),
        .gap = 12.0f,
        .align_y = AlignY::Center,
        .background = t.bg_chrome,
    });
    // Minimal monochrome geometric mark
    begin_box({
        .width = Sizing::fixed(18.0f),
        .height = Sizing::fixed(18.0f),
        .align_x = AlignX::Center,
        .align_y = AlignY::Center,
        .background = t.bg_elevated,
        .border_color = t.border_control,
        .border_width = 1.0f,
        .radius = Corners::all(4.0f),
    });
    box({
        .width = Sizing::fixed(6.0f),
        .height = Sizing::fixed(6.0f),
        .background = t.accent,
        .radius = Corners::all(1.5f),
    });
    end_box();

    label("Etch Acoustics", 13.5f, t.text_primary, kFontBold);
    box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(14.0f), .background = hairline});
    label("Mastering Desk", 12.5f, t.text_muted);

    box({.width = Sizing::grow()});

    // Compact segmented mode switch with hero_id spring slide (exact concentric inner radius)
    const Corners seg_outer_rad = Corners::all(6.0f);
    const Corners seg_inner_rad = Corners::concentric(seg_outer_rad, 2.0f);
    begin_box({
        .axis = Axis::Row,
        .width = Sizing::fixed(246.0f),
        .height = Sizing::fixed(26.0f),
        .padding = Padding::all(2.0f),
        .gap = 2.0f,
        .background = seg_track,
        .border_color = hairline,
        .border_width = 1.0f,
        .radius = seg_outer_rad,
    });
    static constexpr const char* kTabs[3] = {"Monitor", "Spectrum", "Routing"};
    for (uint32_t i = 0u; i < 3u; ++i) {
        const uint32_t tab_id = id(kTabs[i]);
        begin_box({
            .id = tab_id,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .align_x = AlignX::Center,
            .align_y = AlignY::Center,
            .radius = seg_inner_rad,
        });
        if (i == app->tab) {
            box({
                .width = Sizing::grow(),
                .height = Sizing::grow(),
                .background = seg_thumb,
                .border_color = light ? Color::rgba8(20, 20, 24, 22) : Color::rgba8(255, 255, 255, 24),
                .border_width = 1.0f,
                .radius = seg_inner_rad,
                .attach_to = AttachTo::Parent,
                .anchor_parent = Anchor::TopLeft,
                .z_index = -1,
                .pointer_passthrough = true,
                .hero_id = id("sliding-tab"),
                .transition = SpringSpec::fluid(),
                .elevation = light ? Elevation::Sm : Elevation::None,
            });
        }
        label(kTabs[i], 11.5f, (i == app->tab) ? t.text_primary : t.text_muted,
              (i == app->tab) ? kFontBold : kFontSans);
        end_box();
        if (clicked(tab_id)) app->tab = i;
    }
    end_box();

    box({.width = Sizing::grow()});

    // Subtle status indicator (tiny 6px dot) + theme switch + version readout
    begin_box({.axis = Axis::Row, .gap = 6.0f, .align_y = AlignY::Center});
    box({
        .width = Sizing::fixed(6.0f),
        .height = Sizing::fixed(6.0f),
        .background = status_ok,
        .radius = Corners::all(3.0f),
    });
    label("48.0 kHz", 11.0f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();

    box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(14.0f), .background = hairline});

    if (button({
            .id = id("theme-toggle"),
            .label = light ? str_lit("Dark") : str_lit("Light"),
            .variant = ButtonVariant::Default,
            .height = Sizing::fixed(24.0f),
            .padding = Padding::xy(10.0f, 0.0f),
            .font_size_px = 11.5f,
        })) {
        app->light_mode = !app->light_mode;
        set_theme(app->light_mode ? Theme::light() : Theme::dark(), ctx);
        fill_terminal(app);
    }

    label("v" ETCH_VERSION_STRING, 11.0f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();

    // Subtle alpha-masked hairline divider beneath chrome bar (monochrome, zero rainbow)
    ETCH_LAYER({.alpha_mask = {
        .kind = AlphaMaskKind::LinearGradient,
        .angle_deg = 0.0f,
        .start_t = 0.0f,
        .end_t = 1.0f,
        .alpha_start = 1.0f,
        .alpha_end = 0.35f,
    }}) {
        box({
            .width = Sizing::grow(),
            .height = Sizing::fixed(1.0f),
            .background = hairline,
        });
    }

    // Main 2-column workspace
    begin_box({
        .axis = Axis::Row,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .padding = {.left = 20.0f, .right = 20.0f, .top = 18.0f, .bottom = bottom_pad},
        .gap = 18.0f,
    });

    // Left column: Master Bus Metering + Transfer Function Mipmap Plot + Sheet Toggle
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::fixed(332.0f),
        .height = Sizing::grow(),
        .gap = 14.0f,
    });

    // Master Bus Card (Elevation::Sm, clean neutral surface, strong typographic hierarchy)
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::fit(),
        .padding = Padding::all(16.0f),
        .gap = 12.0f,
        .background = t.bg_surface,
        .border_color = hairline,
        .border_width = 1.0f,
        .radius = Corners::all(8.0f),
        .continuous_corners = true,
        .top_rim_alpha = light ? 0.0f : 0.14f,
        .elevation = Elevation::Sm,
    });
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center});
    label("Master Bus", 12.5f, t.text_secondary, kFontBold);
    box({.width = Sizing::grow()});
    begin_box({.axis = Axis::Row, .gap = 5.0f, .align_y = AlignY::Center});
    box({
        .width = Sizing::fixed(5.0f),
        .height = Sizing::fixed(5.0f),
        .background = status_ok,
        .radius = Corners::all(2.5f),
    });
    label("Stereo Out 1-2", 10.5f, t.text_muted, kFontMono);
    end_box();
    end_box();

    // Large tabular LUFS readout + unit
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .gap = 8.0f, .align_y = AlignY::Bottom});
    label("-14.2", 32.0f, t.text_primary, kFontBold, OpenTypeFlag_TabularNums | OpenTypeFlag_SlashedZero);
    begin_box({.padding = {.bottom = 5.0f}});
    label("LUFS  ·  Integrated", 11.5f, t.text_muted, kFontSans);
    end_box();
    end_box();

    // Calibrated stereo meter bar (Oklab multi-stop gradient, restrained 5px track)
    begin_box({.axis = Axis::Col, .width = Sizing::grow(), .gap = 5.0f});
    begin_box({
        .width = Sizing::grow(),
        .height = Sizing::fixed(5.0f),
        .background = seg_track,
        .radius = Corners::all(2.5f),
        .clip_children = true,
    });
    box({
        .width = Sizing::percent(0.76f),
        .height = Sizing::grow(),
        .radius = Corners::all(2.5f),
        .gradient = meter_grad,
    });
    end_box();
    begin_box({.axis = Axis::Row, .width = Sizing::grow()});
    label("-48", 9.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    box({.width = Sizing::grow()});
    label("-24", 9.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    box({.width = Sizing::grow()});
    label("-12", 9.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    box({.width = Sizing::grow()});
    label("0 dBFS", 9.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    end_box();

    box({.width = Sizing::grow(), .height = Sizing::fixed(1.0f), .background = t.border_line});

    // Clean tabular key-value metrics
    const GridTrack metric_tracks[] = {GridTrack::fr(1.0f), GridTrack::fr(1.0f), GridTrack::fr(1.0f)};
    begin_box({.width = Sizing::grow(), .gap = 10.0f, .grid_tracks = metric_tracks});
    begin_box({.axis = Axis::Col, .gap = 2.0f});
    label("True Peak", 10.5f, t.text_muted);
    label("-1.0 dBTP", 12.0f, t.text_primary, kFontMono, OpenTypeFlag_TabularNums | OpenTypeFlag_SlashedZero);
    end_box();
    begin_box({.axis = Axis::Col, .gap = 2.0f});
    label("Dynamics", 10.5f, t.text_muted);
    label("9.4 LU", 12.0f, t.text_primary, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    begin_box({.axis = Axis::Col, .gap = 2.0f});
    label("Phase Corr", 10.5f, t.text_muted);
    label("+0.94", 12.0f, t.text_primary, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    end_box();
    end_box();

    // Transfer Function Mipmapped Plot Card (theme-matched dark/light procedural texture)
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .padding = Padding::all(16.0f),
        .gap = 10.0f,
        .background = t.bg_surface,
        .border_color = hairline,
        .border_width = 1.0f,
        .radius = Corners::all(8.0f),
        .continuous_corners = true,
        .top_rim_alpha = light ? 0.0f : 0.12f,
        .elevation = Elevation::Sm,
    });
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center});
    label("EQ Transfer Function", 12.5f, t.text_secondary, kFontBold);
    box({.width = Sizing::grow()});
    label("20 Hz - 20 kHz", 10.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();

    const LoadedTexture& active_tex = light ? app->spectrum_light : app->spectrum_dark;
    if (active_tex) {
        image({
            .id = id("spectrum-artwork"),
            .texture = active_tex.texture,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .radius = Corners::all(6.0f),
            .border_color = hairline,
            .border_width = 1.0f,
            .continuous_corners = true,
            .fit = ImageFit::Cover,
            .source_size = {static_cast<float>(active_tex.width), static_cast<float>(active_tex.height)},
        });
    }
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center});
    label("32 Hz HP · -2.4 dB @ 240 Hz · +1.8 dB @ 10 kHz", 10.0f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    end_box();

    // Clean, understated I/O sheet toggle button
    if (button({
            .id = id("drawer-toggle"),
            .label = app->drawer ? str_lit("Hide Hardware I/O Sheet") : str_lit("Show Hardware I/O Sheet"),
            .variant = ButtonVariant::Default,
            .width = Sizing::grow(),
            .height = Sizing::fixed(32.0f),
            .font_size_px = 12.0f,
        })) {
        app->drawer = !app->drawer;
    }
    end_box();

    // Right column: Architectural Harmonic Field + Vibrancy Frosted Signal Nodes + Recessed DSP Console
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .gap = 14.0f,
    });

    // Signal Chain Harmonic Surface Card
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::fixed(352.0f),
        .background = t.bg_surface,
        .border_color = hairline,
        .border_width = 1.0f,
        .radius = Corners::all(8.0f),
        .clip_children = true,
        .continuous_corners = true,
        .elevation = Elevation::Sm,
    });
    // Compact surface header strip
    begin_box({
        .axis = Axis::Row,
        .width = Sizing::grow(),
        .height = Sizing::fixed(34.0f),
        .padding = Padding::xy(14.0f, 0.0f),
        .gap = 10.0f,
        .align_y = AlignY::Center,
        .background = t.bg_surface,
    });
    label("Harmonic Signal Field", 12.5f, t.text_primary, kFontBold);
    box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(12.0f), .background = hairline});
    label("Linear Phase · 64-bit Float", 11.0f, t.text_muted, kFontMono);
    box({.width = Sizing::grow()});
    label("0.38 ms  ·  GPU Surface", 11.0f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    box({.width = Sizing::grow(), .height = Sizing::fixed(1.0f), .background = t.border_line});

    // Live GPU ShaderSurface canvas with frosted BlurGlass signal stages
    begin_box({
        .id = id("aurora-canvas"),
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .background = light ? Color::rgb_hex(0xE4E5E9) : Color::rgb_hex(0x0E0E11),
        .clip_children = true,
    });
    const Rect bounds = element_bounds(id("aurora-canvas"));
    const float cw = (bounds.w > 0.0f) ? bounds.w : 810.0f;
    const float ch = (bounds.h > 0.0f) ? bounds.h : 317.0f;
    ShaderSurfaceEvalDesc eval = {
        .width = static_cast<uint32_t>(cw > 64.0f ? cw : 810.0f),
        .height = static_cast<uint32_t>(ch > 64.0f ? ch : 317.0f),
    };
    eval.params[0] = {0.0f, 0.0f, 0.0f, -2.0f};
    eval.params[1] = {light ? 1.0f : 0.0f, static_cast<float>(app->tab), 0.0f, 0.0f};
    if (SDL_GPUTexture* texture = eval_shader_surface(ctx, app->aurora, eval)) {
        draw_image({
            .texture = texture,
            .rect = {0.0f, 0.0f, cw, ch},
        });
    }

    // Understated precision signal route between stage 01 and stage 02 (zero neon glow)
    const Color route_col = light
        ? Color::rgba8(46, 92, 224, 165)
        : Color::rgba8(205, 214, 232, 145);
    const Vec2 wire[] = {
        {292.0f, 100.0f},
        {366.0f, 100.0f},
        {422.0f, 204.0f},
        {496.0f, 204.0f},
    };
    draw_polyline({
        .points = wire,
        .color = route_col,
        .thickness = 1.5f,
    });
    draw_ring({.center = wire[0], .radius = 3.0f, .thickness = 1.5f, .color = route_col});
    draw_ring({.center = wire[3], .radius = 3.0f, .thickness = 1.5f, .color = route_col});

    signal_stage_card(
        "STAGE 01",
        "Linear Parametric EQ",
        "4096-tap FIR  ·  0.0 dB trim",
        "ACTIVE",
        {64.0f, 56.0f},
        t.accent,
        light);
    signal_stage_card(
        "STAGE 02",
        "True-Peak Limiter",
        "-1.0 dBTP ceiling  ·  1.4 dB GR",
        "4x OS",
        {496.0f, 160.0f},
        status_ok,
        light);
    end_box();
    end_box();

    // Recessed DSP Diagnostic Console Well (inset shadow, crisp monospace tabular grid)
    begin_box({
        .axis = Axis::Col,
        .width = Sizing::grow(),
        .height = Sizing::grow(),
        .padding = Padding::xy(16.0f, 14.0f),
        .gap = 8.0f,
        .background = well_bg,
        .border_color = hairline,
        .border_width = 1.0f,
        .radius = Corners::all(8.0f),
        .clip_children = true,
        .continuous_corners = true,
        .shadows = {
            ShadowLayer{.offset = {0.0f, 2.0f}, .blur_px = 10.0f, .color = well_shadow, .inset = true},
        },
        .shadow_count = 1u,
    });
    begin_box({.axis = Axis::Row, .width = Sizing::grow(), .align_y = AlignY::Center});
    label("DSP Engine Console", 11.5f, t.text_secondary, kFontBold);
    box({.width = Sizing::grow()});
    label("R8 + Slug Hybrid Text  ·  64x8", 10.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
    end_box();
    box({.width = Sizing::grow(), .height = Sizing::fixed(1.0f), .background = t.border_line});

    terminal_grid({
        .id = id("showcase-terminal"),
        .cells = app->cells,
        .columns = 64u,
        .rows = 8u,
        .cell_width_px = 7.4f,
        .line_height_px = 18.5f,
        .font_size_px = 11.5f,
        .foreground = t.text_primary,
        .background = Color::transparent(),
        .cursor_column = 2,
        .cursor_row = 7,
        .cursor_color = t.accent,
    });
    end_box();
    end_box();
    end_box();
    end_box();

    // Sleek Bottom Transport & Hardware I/O Sheet (cleanly centered below the 24px handle)
    if (begin_sheet({
            .id = id("connection-sheet"),
            .open = &app->drawer,
            .extent_px = 68.0f,
            .snap_points = {0.0f, 1.0f},
            .snap_count = 2u,
            .snap_index = &app->snap,
            .background = light ? Color::rgba8(255, 255, 255, 240) : Color::rgba8(19, 19, 22, 236),
            .border_color = hairline,
            .border_width = 1.0f,
            .corner_radius_px = 10.0f,
            .backdrop_blur = 12.0f,
            .shadow_color = light ? Color::rgba8(20, 20, 24, 30) : Color::rgba8(0, 0, 0, 150),
            .shadow_blur = 18.0f,
            .shadow_offset = {0.0f, -4.0f},
        })) {
        begin_box({
            .axis = Axis::Row,
            .width = Sizing::grow(),
            .height = Sizing::grow(),
            .padding = Padding::xy(24.0f, 0.0f),
            .gap = 18.0f,
            .align_y = AlignY::Center,
        });
        begin_box({.axis = Axis::Row, .gap = 7.0f, .align_y = AlignY::Center});
        box({
            .width = Sizing::fixed(6.0f),
            .height = Sizing::fixed(6.0f),
            .background = status_ok,
            .radius = Corners::all(3.0f),
        });
        label("WASAPI Exclusive", 12.5f, t.text_primary, kFontBold);
        end_box();
        box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(14.0f), .background = hairline});
        label("48.0 kHz  ·  24-bit  ·  64 samples", 11.5f, t.text_secondary, kFontMono, OpenTypeFlag_TabularNums);
        box({.width = Sizing::fixed(1.0f), .height = Sizing::fixed(14.0f), .background = hairline});
        label("DSP 1.2%  ·  GPU 0.4 ms  ·  0 xruns", 11.5f, t.text_muted, kFontMono, OpenTypeFlag_TabularNums);
        box({.width = Sizing::grow()});
        label("Drag handle to dismiss", 11.0f, t.text_muted);
        end_box();
        end_sheet();
    }
}

} // namespace

int main(int argc, char** argv) {
    bool headless = false;
    bool light_mode = false;
    const char* out_png = "showcase.png";
    const char* gpu_driver = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            headless = true;
            if ((i + 1) < argc && argv[i + 1][0] != '-') {
                out_png = argv[++i];
            }
        } else if (std::strcmp(argv[i], "--light") == 0) {
            light_mode = true;
        } else if (std::strcmp(argv[i], "--renderer") == 0 && (i + 1) < argc) {
            gpu_driver = argv[++i];
            if (std::strcmp(gpu_driver, "d3d12") == 0) gpu_driver = "direct3d12";
        } else if (argv[i][0] != '-') {
            out_png = argv[i];
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) return 1;
    SDL_Window* window = headless
        ? nullptr
        : SDL_CreateWindow("Etch Showcase " ETCH_VERSION_STRING, 1200, 800,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!headless && !window) {
        SDL_Quit();
        return 1;
    }

    Context* ctx = create_context({.window = window, .headless = headless, .gpu_driver = gpu_driver});
    if (!ctx) {
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    set_theme(light_mode ? Theme::light() : Theme::dark(), ctx);

    Showcase app = {};
    app.light_mode = light_mode;
    fill_terminal(&app);
    app.aurora = create_shader_surface(ctx, {
        .spirv = {g_etch_surface_demo_spv, sizeof(g_etch_surface_demo_spv)},
        .dxil = {g_etch_surface_demo_dxil, sizeof(g_etch_surface_demo_dxil)},
        .msl = {g_etch_surface_demo_msl, sizeof(g_etch_surface_demo_msl)},
        .continuous_time = !headless,
        .max_fps = 30.0f,
    });
    app.spectrum_dark = create_transfer_curve_texture(ctx, false);
    app.spectrum_light = create_transfer_curve_texture(ctx, true);
    (void)flush_texture_uploads(ctx);

    bool ok = (app.aurora != 0u) && bool(app.spectrum_dark) && bool(app.spectrum_light);
    bool running = ok;
    if (headless) {
        for (int i = 0; i < 90; ++i) {
            begin_frame(ctx, {.viewport_w = 1200u, .viewport_h = 800u, .dt_seconds = 1.0f / 60.0f});
            build_ui(ctx, &app);
            end_frame(ctx);
        }
        set_trace_enabled(ctx, true);
        ok &= render_headless_png(ctx, 1200u, 800u, out_png, theme(ctx).bg_canvas);
        FrameTraceSample tr = {};
        const bool has_trace = trace_sample_count(ctx) > 0u &&
                               trace_get_sample(ctx, trace_sample_count(ctx) - 1u, &tr);
        set_trace_enabled(ctx, false);
        trace_clear(ctx);
        const FrameStats st = frame_stats(ctx);
        ok &= has_trace &&
              st.draw_call_count > 0u &&
              st.draw_call_count <= 32u &&
              element_bounds(id("aurora-canvas")).w > 500.0f;
        const uint32_t ui_dc = has_trace ? tr.ui_draw_calls : st.draw_call_count;
        const double ws_mb = has_trace ? (static_cast<double>(tr.working_set_bytes) / (1024.0 * 1024.0)) : 0.0;
        const double commit_mb = has_trace ? (static_cast<double>(tr.private_commit_bytes) / (1024.0 * 1024.0)) : 0.0;
        const double vram_mb = has_trace ? (static_cast<double>(tr.estimated_vram_bytes) / (1024.0 * 1024.0)) : 0.0;
        std::printf(
            "Showcase material/layout/batch checks: %s (ui_dc=%u, blur=%u, prims=%u, arena=%zu B, ws_mb=%.1f, commit_mb=%.1f, vram_mb=%.1f)\n",
            ok ? "PASS" : "FAIL", ui_dc, st.blur_pass_count, st.prim_count, st.arena_used_bytes, ws_mb, commit_mb, vram_mb);
    } else {
        uint64_t previous = SDL_GetTicksNS();
        while (running) {
            SDL_Event event;
            if (wait_events(ctx, &event)) {
                do {
                    process_event(ctx, event);
                    if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                        running = false;
                    }
                } while (SDL_PollEvent(&event));
            }
            if (!running) break;
            const uint64_t now = SDL_GetTicksNS();
            const float dt = static_cast<float>(static_cast<double>(now - previous) / 1e9);
            previous = now;
            begin_window_frame(ctx, window, dt);
            build_ui(ctx, &app);
            end_window_frame(ctx);
            ok &= render_window(ctx) != etch::WindowRenderResult::Failed;
        }
    }

    destroy_texture(ctx, &app.spectrum_light);
    destroy_texture(ctx, &app.spectrum_dark);
    if (app.aurora != 0u) destroy_shader_surface(ctx, app.aurora);
    destroy_context(ctx);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}
