#pragma once
// Hybrid Text, BlendMode, AlphaMask & Batching GPU regression checks:
// - Hardware BlendMode (Normal, Additive, Multiply, Screen) on BoxDesc & LayerDesc
// - AlphaMaskDesc (Rounded, LinearGradient, RadialSpotlight, Texture + invert) on boxes & text
// - OpenType opentype_flags (TabularNums, NoLiga, SlashedZero, SmallCaps) + font_features + ShapeCache distinct hashes
// - create_font_variation deduplication & hb_font_draw_glyph() Slug rendering
// - Clipped hollow-bordered cards batching (<= 8 draw calls across 6 cards + multi-color text)

inline bool verify_hybrid_text_driver(const char* driver) noexcept {
    using namespace etch;
    Context* c = create_context({.headless = true, .gpu_driver = driver, .respect_reduced_motion = false});
    if (!c) return false;
    SDL_GPUDevice* dev = gpu_device(c);
    if (!dev || (driver != nullptr && std::strcmp(SDL_GetGPUDeviceDriver(dev), driver) != 0)) {
        destroy_context(c);
        set_current_context(nullptr);
        return false;
    }
    set_current_context(c);

    bool ok = true;
    const char* drv_label = driver ? driver : "default";
    const auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            ok = false;
            std::fprintf(stderr, "hybrid_text [%s] check failed at line %d\n", drv_label, line);
        }
    };
    const char* png_path = "hybrid-text-check.png";

    // ------------------------------------------------------------------
    // (a) Hardware BlendMode (Normal, Additive, Multiply, Screen)
    //     on BoxDesc (Row 1) and LayerDesc (Row 2)
    // ------------------------------------------------------------------
    {
        const Color backdrop = Color::rgba8(150, 150, 150, 255);
        const Color swatch = Color::rgba8(160, 120, 180, 255);
        const BlendMode modes[4] = {
            BlendMode::Normal,
            BlendMode::Multiply,
            BlendMode::Screen,
            BlendMode::Additive,
        };

        begin_frame(c, {.viewport_w = 460, .viewport_h = 200});
        begin_box({
            .axis = Axis::Col,
            .width = Sizing::fixed(460.0f),
            .height = Sizing::fixed(200.0f),
            .padding = Padding::all(16.0f),
            .gap = 16.0f,
            .background = backdrop,
        });
        // Row 1 [y: 16..92]: BoxDesc::blend_mode
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(428.0f), .height = Sizing::fixed(76.0f), .gap = 12.0f});
        for (int i = 0; i < 4; ++i) {
            box({
                .width = Sizing::fixed(76.0f),
                .height = Sizing::fixed(76.0f),
                .background = swatch,
                .blend_mode = modes[i],
            });
        }
        // 5th slot: LayerDesc::blend_mode = Additive must match BoxDesc::blend_mode = Additive
        ETCH_LAYER({.blend_mode = BlendMode::Additive}) {
            box({
                .width = Sizing::fixed(76.0f),
                .height = Sizing::fixed(76.0f),
                .background = swatch,
            });
        }
        end_box();

        // Row 2 [y: 108..184]: LayerDesc::blend_mode
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(428.0f), .height = Sizing::fixed(76.0f), .gap = 12.0f});
        for (int i = 0; i < 4; ++i) {
            ETCH_LAYER({.blend_mode = modes[i]}) {
                box({
                    .width = Sizing::fixed(76.0f),
                    .height = Sizing::fixed(76.0f),
                    .background = swatch,
                });
            }
        }
        end_box();

        end_box();
        end_frame(c);

        check(render_headless_png(c, 460u, 200u, png_path, backdrop), __LINE__);
        if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
            Uint8 br[4] = {}, bg[4] = {}, bb[4] = {};
            Uint8 lr[4] = {}, lg[4] = {}, lb[4] = {};
            Uint8 a = 0;
            for (int i = 0; i < 4; ++i) {
                const int cx = 16 + i * 88 + 38;
                check(SDL_ReadSurfacePixel(img, cx, 54, &br[i], &bg[i], &bb[i], &a), __LINE__);
                check(SDL_ReadSurfacePixel(img, cx, 146, &lr[i], &lg[i], &lb[i], &a), __LINE__);
                const bool parity =
                    std::abs(int(br[i]) - int(lr[i])) <= 2 &&
                    std::abs(int(bg[i]) - int(lg[i])) <= 2 &&
                    std::abs(int(bb[i]) - int(lb[i])) <= 2;
                if (!parity) {
                    std::fprintf(stderr, "hybrid_text [%s] blend[%d] Box(%u,%u,%u) vs Layer(%u,%u,%u)\n",
                        drv_label, i, br[i], bg[i], bb[i], lr[i], lg[i], lb[i]);
                }
                check(parity, __LINE__);
            }
            // Expected linear->sRGB ordering on all 3 channels: Multiply < Normal < Screen < Additive
            // Normal ~(160,120,180), Multiply ~(92,68,105), Screen ~(196,176,207), Additive ~(212,187,226)
            const bool order_r = (br[1] + 40 < br[0]) && (br[0] + 20 < br[2]) && (br[2] + 8 < br[3]);
            const bool order_g = (bg[1] + 35 < bg[0]) && (bg[0] + 35 < bg[2]) && (bg[2] + 5 < bg[3]);
            const bool order_b = (bb[1] + 50 < bb[0]) && (bb[0] + 15 < bb[2]) && (bb[2] + 8 < bb[3]);
            if (!(order_r && order_g && order_b)) {
                std::fprintf(stderr, "hybrid_text [%s] blend order Mul(%u,%u,%u) Norm(%u,%u,%u) Scr(%u,%u,%u) Add(%u,%u,%u)\n",
                    drv_label, br[1], bg[1], bb[1], br[0], bg[0], bb[0], br[2], bg[2], bb[2], br[3], bg[3], bb[3]);
            }
            check(order_r && order_g && order_b, __LINE__);

            // Additive Layer at index 4 (x = 16 + 4*88 + 38 = 406, y = 54) must match Box Additive
            Uint8 pr = 0, pg = 0, pb = 0;
            check(SDL_ReadSurfacePixel(img, 406, 54, &pr, &pg, &pb, &a), __LINE__);
            check(std::abs(int(pr) - int(br[3])) <= 2 &&
                  std::abs(int(pg) - int(bg[3])) <= 2 &&
                  std::abs(int(pb) - int(bb[3])) <= 2, __LINE__);

            SDL_DestroySurface(img);
        } else {
            check(false, __LINE__);
        }
    }

    // ------------------------------------------------------------------
    // (b) AlphaMaskDesc (Rounded, LinearGradient, RadialSpotlight, Texture + invert)
    // ------------------------------------------------------------------
    {
        // 32x32 alpha mask texture: left half alpha=255, right half alpha=0
        uint8_t mask_px[32u * 32u * 4u] = {};
        for (uint32_t y = 0; y < 32u; ++y) {
            for (uint32_t x = 0; x < 32u; ++x) {
                const size_t idx = (size_t(y) * 32u + size_t(x)) * 4u;
                mask_px[idx + 0] = 255u;
                mask_px[idx + 1] = 255u;
                mask_px[idx + 2] = 255u;
                mask_px[idx + 3] = (x < 16u) ? 255u : 0u;
            }
        }
        LoadedTexture mask_tex = create_texture_rgba(c, {.rgba_pixels = mask_px, .width = 32u, .height = 32u, .srgb = false});
        check(bool(mask_tex) && flush_texture_uploads(c), __LINE__);

        const Color bg = Color::rgb_hex(0x10141C);
        const Color fg = Color::rgba8(40, 220, 240, 255);
        const auto emit_mask_row = [&](bool inv) noexcept {
            begin_box({.axis = Axis::Row, .width = Sizing::fixed(368.0f), .height = Sizing::fixed(80.0f), .gap = 16.0f});
            // Col 0 [16..96]: Rounded (radius = 28px)
            ETCH_LAYER({.alpha_mask = {.kind = AlphaMaskKind::Rounded, .invert = inv, .radius = Corners::all(28.0f)}}) {
                box({.width = Sizing::fixed(80.0f), .height = Sizing::fixed(80.0f), .background = fg});
            }
            // Col 1 [112..192]: LinearGradient left->right (angle_deg = 0)
            ETCH_LAYER({.alpha_mask = {.kind = AlphaMaskKind::LinearGradient, .invert = inv, .angle_deg = 0.0f,
                                       .start_t = 0.1f, .end_t = 0.9f, .alpha_start = 1.0f, .alpha_end = 0.0f}}) {
                begin_box({.width = Sizing::fixed(80.0f), .height = Sizing::fixed(80.0f),
                           .align_x = AlignX::Center, .align_y = AlignY::Center, .background = fg});
                text(str_lit("MASK"), {.color = Color::white(), .font_size_px = 14.0f, .wrap = false});
                end_box();
            }
            // Col 2 [208..288]: RadialSpotlight
            ETCH_LAYER({.alpha_mask = {.kind = AlphaMaskKind::RadialSpotlight, .invert = inv,
                                       .start_t = 0.1f, .end_t = 0.85f, .alpha_start = 1.0f, .alpha_end = 0.0f,
                                       .center_norm = {0.5f, 0.5f}, .radius_norm = {0.45f, 0.45f}}}) {
                box({.width = Sizing::fixed(80.0f), .height = Sizing::fixed(80.0f), .background = fg});
            }
            // Col 3 [304..384]: Texture mask
            ETCH_LAYER({.alpha_mask = {.kind = AlphaMaskKind::Texture, .invert = inv,
                                       .alpha_start = 1.0f, .alpha_end = 0.0f, .texture = mask_tex.texture}}) {
                box({.width = Sizing::fixed(80.0f), .height = Sizing::fixed(80.0f), .background = fg});
            }
            end_box();
        };

        begin_frame(c, {.viewport_w = 400, .viewport_h = 208});
        begin_box({
            .axis = Axis::Col,
            .width = Sizing::fixed(400.0f),
            .height = Sizing::fixed(208.0f),
            .padding = Padding::all(16.0f),
            .gap = 16.0f,
            .background = bg,
        });
        emit_mask_row(false); // Row 0: y = 16..96
        emit_mask_row(true);  // Row 1: y = 112..192
        end_box();
        end_frame(c);

        check(render_headless_png(c, 400u, 208u, png_path, bg), __LINE__);
        if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
            const auto is_bright = [&](int x, int y) noexcept {
                Uint8 r = 0, g = 0, b = 0, a = 0;
                return SDL_ReadSurfacePixel(img, x, y, &r, &g, &b, &a) && g > 170 && b > 180;
            };
            const auto is_dark = [&](int x, int y) noexcept {
                Uint8 r = 0, g = 0, b = 0, a = 0;
                return SDL_ReadSurfacePixel(img, x, y, &r, &g, &b, &a) && r < 40 && g < 45 && b < 55;
            };

            // Row 0 (invert = false):
            // Rounded [16..96, 16..96]: center bright, corner (18,18) dark
            check(is_bright(56, 56) && is_dark(18, 18), __LINE__);
            // LinearGradient [112..192, 16..96]: left (118,22) bright, right (186,22) dark
            check(is_bright(118, 22) && is_dark(186, 22), __LINE__);
            // RadialSpotlight [208..288, 16..96]: center (248,56) bright, corner (212,20) dark
            check(is_bright(248, 56) && is_dark(212, 20), __LINE__);
            // Texture [304..384, 16..96]: left half (324,56) bright, right half (364,56) dark
            check(is_bright(324, 56) && is_dark(364, 56), __LINE__);

            // Row 1 (invert = true): exact inversion of all 4 masks
            // Rounded [16..96, 112..192]: center dark, corner (18,114) bright
            check(is_dark(56, 152) && is_bright(18, 114), __LINE__);
            // LinearGradient [112..192, 112..192]: left (118,118) dark, right (186,118) bright
            check(is_dark(118, 118) && is_bright(186, 118), __LINE__);
            // RadialSpotlight [208..288, 112..192]: center (248,152) dark, corner (212,116) bright
            check(is_dark(248, 152) && is_bright(212, 116), __LINE__);
            // Texture [304..384, 112..192]: left half (324,152) dark, right half (364,152) bright
            check(is_dark(324, 152) && is_bright(364, 152), __LINE__);

            SDL_DestroySurface(img);
        } else {
            check(false, __LINE__);
        }
        destroy_texture(c, &mask_tex);

        // Uniform rounded clip_children box + child AlphaMask (normal & blur layer):
        // rounded ancestor corners must remain preserved when AlphaMask activates indexed clips.
        {
            begin_frame(c, {.viewport_w = 240, .viewport_h = 120});
            begin_box({
                .axis = Axis::Row,
                .width = Sizing::fixed(240.0f),
                .height = Sizing::fixed(120.0f),
                .padding = Padding::all(10.0f),
                .gap = 20.0f,
                .background = bg,
            });
            // Card 1 [10..110, 10..110]: uniform radius=32 + clip_children + LinearGradient AlphaMask
            begin_box({
                .width = Sizing::fixed(100.0f),
                .height = Sizing::fixed(100.0f),
                .radius = Corners::all(32.0f),
                .clip_children = true,
            });
            ETCH_LAYER({.alpha_mask = {.kind = AlphaMaskKind::LinearGradient, .angle_deg = 0.0f,
                                       .start_t = 0.0f, .end_t = 1.0f, .alpha_start = 1.0f, .alpha_end = 0.1f}}) {
                box({.width = Sizing::grow(), .height = Sizing::grow(), .background = fg});
            }
            end_box();
            // Card 2 [130..230, 10..110]: uniform radius=32 + clip_children + blur_px + LinearGradient AlphaMask
            begin_box({
                .width = Sizing::fixed(100.0f),
                .height = Sizing::fixed(100.0f),
                .radius = Corners::all(32.0f),
                .clip_children = true,
            });
            ETCH_LAYER({.blur_px = 6.0f,
                        .alpha_mask = {.kind = AlphaMaskKind::LinearGradient, .angle_deg = 0.0f,
                                       .start_t = 0.0f, .end_t = 1.0f, .alpha_start = 1.0f, .alpha_end = 0.1f}}) {
                box({.width = Sizing::grow(), .height = Sizing::grow(), .background = fg});
            }
            end_box();
            end_box();
            end_frame(c);

            check(render_headless_png(c, 240u, 120u, png_path, bg), __LINE__);
            if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
                auto is_bg = [&](int x, int y) noexcept {
                    Uint8 r = 0, g = 0, b = 0, a = 0;
                    return SDL_ReadSurfacePixel(img, x, y, &r, &g, &b, &a) && r < 40 && g < 45 && b < 55;
                };
                auto is_fg = [&](int x, int y) noexcept {
                    Uint8 r = 0, g = 0, b = 0, a = 0;
                    return SDL_ReadSurfacePixel(img, x, y, &r, &g, &b, &a) && g > 150 && b > 160;
                };
                // Card 1: outer corners outside radius-32 arc must stay dark bg; left interior bright; right interior dimmer
                check(is_bg(12, 12) && is_bg(12, 108) && is_fg(24, 60), __LINE__);
                Uint8 lr = 0, lg = 0, lb = 0, rr = 0, rg = 0, rb = 0, a = 0;
                check(SDL_ReadSurfacePixel(img, 24, 60, &lr, &lg, &lb, &a) &&
                      SDL_ReadSurfacePixel(img, 104, 60, &rr, &rg, &rb, &a) &&
                      lg > rg + 60, __LINE__);
                // Card 2 (blurred AlphaMask layer): outer corners outside radius-32 arc must also stay dark bg
                check(is_bg(132, 12) && is_bg(132, 108) && is_fg(154, 60), __LINE__);
                SDL_DestroySurface(img);
            } else {
                check(false, __LINE__);
            }
        }
    }

    // ------------------------------------------------------------------
    // (c) OpenType opentype_flags (TabularNums, NoLiga, SlashedZero, SmallCaps)
    //     + font_features + ShapeCache distinct-hash verification
    // ------------------------------------------------------------------
    {
        const FontFeature feat_tnum[1] = {{make_opentype_tag('t', 'n', 'u', 'm'), 1u}};
        const FontFeature feat_noliga[1] = {{make_opentype_tag('l', 'i', 'g', 'a'), 0u}};
        const uint32_t id_prop1 = id("ot_prop_1");
        const uint32_t id_prop8 = id("ot_prop_8");
        const uint32_t id_tnum1 = id("ot_tnum_1");
        const uint32_t id_tnum8 = id("ot_tnum_8");
        const uint32_t id_feat1 = id("ot_feat_1");
        const uint32_t id_prop1_after = id("ot_prop_1_after");
        const uint32_t id_liga_on = id("ot_liga_on");
        const uint32_t id_liga_off = id("ot_liga_off");
        const uint32_t id_liga_feat_off = id("ot_liga_feat_off");
        const uint32_t id_liga_on_after = id("ot_liga_on_after");
        const uint32_t id_zero = id("ot_zero");
        const uint32_t id_smcp = id("ot_smcp");

        auto emit_ot_line = [&](uint32_t box_id, Str s, uint32_t ot_flags, std::span<const FontFeature> feats = {}) noexcept {
            begin_box({.id = box_id, .width = Sizing::fit(), .height = Sizing::fit()});
            text(s, {.font_size_px = 18.0f, .wrap = false, .opentype_flags = ot_flags, .font_features = feats});
            end_box();
        };

        begin_frame(c, {.viewport_w = 500, .viewport_h = 360});
        begin_box({.axis = Axis::Col, .width = Sizing::fixed(500.0f), .height = Sizing::fixed(360.0f), .gap = 4.0f});
        // Same string "11111111" shaped under None -> TabularNums -> custom font_features(tnum) -> None
        emit_ot_line(id_prop1, str_lit("11111111"), OpenTypeFlag_None);
        emit_ot_line(id_prop8, str_lit("88888888"), OpenTypeFlag_None);
        emit_ot_line(id_tnum1, str_lit("11111111"), OpenTypeFlag_TabularNums);
        emit_ot_line(id_tnum8, str_lit("88888888"), OpenTypeFlag_TabularNums);
        emit_ot_line(id_feat1, str_lit("11111111"), OpenTypeFlag_None, feat_tnum);
        emit_ot_line(id_prop1_after, str_lit("11111111"), OpenTypeFlag_None);

        // Same string "fi" shaped under None -> NoLiga -> custom font_features(liga=0) -> None
        emit_ot_line(id_liga_on, str_lit("fi"), OpenTypeFlag_None);
        emit_ot_line(id_liga_off, str_lit("fi"), OpenTypeFlag_NoLiga);
        emit_ot_line(id_liga_feat_off, str_lit("fi"), OpenTypeFlag_None, feat_noliga);
        emit_ot_line(id_liga_on_after, str_lit("fi"), OpenTypeFlag_None);

        // Exercise SlashedZero and SmallCaps
        emit_ot_line(id_zero, str_lit("0000"), OpenTypeFlag_SlashedZero);
        emit_ot_line(id_smcp, str_lit("SmallCaps"), OpenTypeFlag_SmallCaps);
        end_box();
        end_frame(c);

        const Rect r_prop1 = element_bounds(id_prop1);
        const Rect r_prop8 = element_bounds(id_prop8);
        const Rect r_tnum1 = element_bounds(id_tnum1);
        const Rect r_tnum8 = element_bounds(id_tnum8);
        const Rect r_feat1 = element_bounds(id_feat1);
        const Rect r_prop1_after = element_bounds(id_prop1_after);
        const Rect r_liga_on = element_bounds(id_liga_on);
        const Rect r_liga_off = element_bounds(id_liga_off);
        const Rect r_liga_feat_off = element_bounds(id_liga_feat_off);
        const Rect r_liga_on_after = element_bounds(id_liga_on_after);
        const Rect r_zero = element_bounds(id_zero);
        const Rect r_smcp = element_bounds(id_smcp);

        check(r_prop1.w > 20.0f && r_tnum1.w > 20.0f && r_zero.w > 10.0f && r_smcp.w > 20.0f, __LINE__);
        // TabularNums flag and explicit tnum=1 feature must agree, and restoring None must not collide in ShapeCache!
        check(std::fabs(r_tnum1.w - r_feat1.w) < 0.5f, __LINE__);
        check(std::fabs(r_prop1.w - r_prop1_after.w) < 0.5f, __LINE__);
        // When default sans has proportional numerals (e.g. Segoe UI), tnum makes "11111111" wider to match "88888888"
        if (r_prop8.w > r_prop1.w + 2.0f) {
            check(std::fabs(r_tnum1.w - r_tnum8.w) < 1.0f && r_tnum1.w > r_prop1.w + 2.0f, __LINE__);
        }

        // Count glyphs emitted in each "fi" row's vertical band to verify liga vs NoLiga / font_features + ShapeCache isolation
        auto count_glyphs_in_band = [&](const Rect& box_r) noexcept -> uint32_t {
            uint32_t n = 0u;
            for (const Prim& p : frame_prims(c)) {
                const PrimKind pk = static_cast<PrimKind>(p.style.x & 0xFu);
                if (pk == PrimKind::Glyph || pk == PrimKind::SlugGlyph) {
                    const float cy = p.bounds.y + p.bounds.w * 0.5f;
                    if (cy >= box_r.y - 2.0f && cy <= box_r.y + box_r.h + 2.0f) ++n;
                }
            }
            return n;
        };
        const uint32_t g_liga_on = count_glyphs_in_band(r_liga_on);
        const uint32_t g_liga_off = count_glyphs_in_band(r_liga_off);
        const uint32_t g_liga_feat = count_glyphs_in_band(r_liga_feat_off);
        const uint32_t g_liga_after = count_glyphs_in_band(r_liga_on_after);
        check(g_liga_on >= 1u && g_liga_off >= g_liga_on && g_liga_feat == g_liga_off && g_liga_after == g_liga_on, __LINE__);
    }

    // ------------------------------------------------------------------
    // (d) create_font_variation deduplication & hb_font_draw_glyph() Slug rendering
    // ------------------------------------------------------------------
    {
        // Invalid inputs & empty-variation identity
        check(create_font_variation(nullptr, kFontSans, {}) == kInvalidFont, __LINE__);
        check(create_font_variation(c, 60u, {}) == kInvalidFont, __LINE__);
        check(create_font_variation(c, kFontSans, {}) == kFontSans, __LINE__);

        // Prefer a real variable font if present on the OS (e.g. Bahnschrift on Windows), fallback to kFontSans
        uint16_t vf_base = kInvalidFont;
        bool has_true_vf = false;
#if defined(_WIN32)
        vf_base = load_font_file(c, "C:/Windows/Fonts/bahnschrift.ttf");
        if (vf_base != kInvalidFont) has_true_vf = true;
#endif
        if (vf_base == kInvalidFont) vf_base = kFontSans;

        const FontAxisValue axes_a[2] = {{kAxisWeight, 700.0f}, {kAxisWidth, 85.0f}};
        const FontAxisValue axes_b[2] = {{kAxisWidth, 85.0f}, {kAxisWeight, 700.0f}};
        const FontFeature feats_a[2] = {{make_opentype_tag('t', 'n', 'u', 'm'), 1u}, {make_opentype_tag('z', 'e', 'r', 'o'), 1u}};
        const FontFeature feats_b[2] = {{make_opentype_tag('z', 'e', 'r', 'o'), 1u}, {make_opentype_tag('t', 'n', 'u', 'm'), 1u}};

        const uint16_t v_bold_1 = create_font_variation(c, vf_base, axes_a, feats_a);
        const uint16_t v_bold_2 = create_font_variation(c, vf_base, axes_b, feats_b);
        const FontAxisValue axes_thin[1] = {{kAxisWeight, 300.0f}};
        const uint16_t v_thin = create_font_variation(c, vf_base, axes_thin);

        check(v_bold_1 != kInvalidFont && v_bold_1 != vf_base && is_font_loaded(c, v_bold_1), __LINE__);
        check(v_bold_2 == v_bold_1, __LINE__); // Deduplication regardless of axis/feature order
        check(v_thin != kInvalidFont && v_thin != vf_base && v_thin != v_bold_1 && is_font_loaded(c, v_thin), __LINE__);

        // Chained variations resolve to canonical root slot and deduplicate cleanly
        check(create_font_variation(c, v_thin, {}) == v_thin, __LINE__);
        check(create_font_variation(c, v_thin, axes_a, feats_a) == v_bold_1, __LINE__);
        const FontAxisValue axes_wdth[1] = {{kAxisWidth, 85.0f}};
        const FontAxisValue axes_thin_narrow[2] = {{kAxisWeight, 300.0f}, {kAxisWidth, 85.0f}};
        const uint16_t v_chain_new = create_font_variation(c, v_thin, axes_wdth);
        const uint16_t v_from_root = create_font_variation(c, vf_base, axes_thin_narrow);
        check(v_chain_new != kInvalidFont && v_chain_new != v_thin && v_chain_new != vf_base &&
              v_from_root == v_chain_new, __LINE__);

        // Render large 44px Slug text (exercises hb_font_draw_glyph() curve extraction on both variations)
        const Color dark_bg = Color::rgb_hex(0x0B0E14);
        begin_frame(c, {.viewport_w = 420, .viewport_h = 160});
        // Reject mid-frame font variation mutations cleanly
        const FontAxisValue axes_mid[1] = {{kAxisWeight, 550.0f}};
        check(create_font_variation(c, vf_base, axes_mid) == kInvalidFont, __LINE__);
        begin_box({
            .axis = Axis::Col,
            .width = Sizing::fixed(420.0f),
            .height = Sizing::fixed(160.0f),
            .padding = Padding::all(16.0f),
            .gap = 12.0f,
            .background = dark_bg,
        });
        text(str_lit("VARIABLE 0123"), {.color = Color::white(), .font_size_px = 44.0f, .font_id = v_thin, .wrap = false});
        text(str_lit("VARIABLE 0123"), {.color = Color::white(), .font_size_px = 44.0f, .font_id = v_bold_1, .wrap = false});
        end_box();
        end_frame(c);

        check(render_headless_png(c, 420u, 160u, png_path, dark_bg), __LINE__);
        check(frame_stats(c).slug_curve_count > 0u && frame_stats(c).slug_glyph_count > 0u, __LINE__);
        if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
            auto count_ink = [&](int y0, int y1) noexcept -> uint32_t {
                uint32_t lit = 0u;
                for (int y = y0; y < y1; ++y) {
                    for (int x = 12; x < 408; ++x) {
                        Uint8 r = 0, g = 0, b = 0, a = 0;
                        if (SDL_ReadSurfacePixel(img, x, y, &r, &g, &b, &a) && r > 120 && g > 120 && b > 120) {
                            ++lit;
                        }
                    }
                }
                return lit;
            };
            const uint32_t thin_ink = count_ink(12, 76);
            const uint32_t bold_ink = count_ink(76, 152);
            check(thin_ink >= 250u && bold_ink >= 250u, __LINE__);
            if (has_true_vf) {
                // Bahnschrift wght=700 must produce noticeably heavier strokes than wght=300
                if (!(bold_ink > thin_ink + (thin_ink / 5u))) {
                    std::fprintf(stderr, "hybrid_text [%s] variable font ink thin=%u bold=%u (expected bold > 1.2x thin)\n",
                        drv_label, thin_ink, bold_ink);
                }
                check(bold_ink > thin_ink + (thin_ink / 5u), __LINE__);
            }
            SDL_DestroySurface(img);
        } else {
            check(false, __LINE__);
        }
    }

    // ------------------------------------------------------------------
    // (e) Clipped Hollow-Bordered Cards Batching (<= 8 Draw Calls)
    // ------------------------------------------------------------------
    {
        const Color canvas = Color::rgb_hex(0x0D0F14);
        const Color card_bg = Color::rgb_hex(0x161A24);
        const Color card_border = Color::rgba8(255, 255, 255, 36);
        const Color accents[6] = {
            Color::rgb_hex(0x38BDF8),
            Color::rgb_hex(0x34D399),
            Color::rgb_hex(0xA78BFA),
            Color::rgb_hex(0xFBBF24),
            Color::rgb_hex(0xFB7185),
            Color::rgb_hex(0x60A5FA),
        };
        const char* titles[6] = {
            "Telemetry 01", "Pipelines 02", "Shaping 03",
            "Masks 04",     "Blending 05",  "Batching 06",
        };

        begin_frame(c, {.viewport_w = 660, .viewport_h = 280});
        begin_box({
            .axis = Axis::Col,
            .width = Sizing::fixed(660.0f),
            .height = Sizing::fixed(280.0f),
            .padding = Padding::all(16.0f),
            .gap = 12.0f,
            .background = canvas,
        });
        for (int row = 0; row < 2; ++row) {
            begin_box({.axis = Axis::Row, .width = Sizing::grow(), .height = Sizing::grow(), .gap = 12.0f});
            for (int col = 0; col < 3; ++col) {
                const int idx = row * 3 + col;
                begin_box({
                    .axis = Axis::Col,
                    .width = Sizing::grow(),
                    .height = Sizing::grow(),
                    .padding = Padding::all(12.0f),
                    .gap = 6.0f,
                    .background = card_bg,
                    .border_color = card_border,
                    .border_width = 1.0f,
                    .radius = Corners::all(10.0f),
                    .clip_children = true,
                });
                text(str_cstr(titles[idx]), {.color = accents[idx], .font_size_px = 14.0f, .font_id = kFontBold, .wrap = false});
                text(str_lit("Metric 128.40 ms"), {.color = Color::white(), .font_size_px = 13.0f, .wrap = false, .opentype_flags = OpenTypeFlag_TabularNums});
                text(str_lit("Zero-occlusion hollow border"), {.color = Color::rgb_hex(0x94A3B8), .font_size_px = 12.0f, .wrap = false});
                end_box();
            }
            end_box();
        }
        end_box();
        end_frame(c);

        check(render_headless_png(c, 660u, 280u, png_path, canvas), __LINE__);
        const uint32_t dc = frame_stats(c).draw_call_count;
        if (dc == 0u || dc > 8u) {
            std::fprintf(stderr, "hybrid_text [%s] clipped hollow-bordered 6-card grid draw_call_count=%u (expected 1..8)\n", drv_label, dc);
        }
        check(dc > 0u && dc <= 8u, __LINE__);
    }

    // ------------------------------------------------------------------
    // (f) release_window() active_ui fallback (single-window & multi-window)
    // ------------------------------------------------------------------
    {
        SDL_Window* win1 = SDL_CreateWindow("Etch RW1", 320, 200, SDL_WINDOW_HIDDEN);
        SDL_Window* win2 = SDL_CreateWindow("Etch RW2", 320, 200, SDL_WINDOW_HIDDEN);
        check(win1 != nullptr && win2 != nullptr, __LINE__);
        if (win1 && win2) {
            // Single-window context: releasing the sole window must keep active_ui valid (headless fallback)
            Context* rw1 = create_context({.window = win1, .headless = false, .gpu_driver = driver});
            check(rw1 != nullptr && claimed_window_count(rw1) == 1u, __LINE__);
            if (rw1) {
                set_current_context(rw1);
                release_window(rw1, win1);
                check(claimed_window_count(rw1) == 0u, __LINE__);
                check(!debug_hud_open(rw1), __LINE__);
                set_debug_hud_open(rw1, true);
                check(debug_hud_open(rw1), __LINE__);
                const uint32_t sid = id("hybrid_text_rw_split1");
                set_split_ratio(sid, 0.35f);
                check(std::fabs(split_ratio(sid) - 0.35f) < 1e-4f, __LINE__);
                destroy_context(rw1);
            }

            // Multi-window context: releasing active window falls back to remaining window, then headless
            Context* rw2 = create_context({.window = win1, .headless = false, .gpu_driver = driver});
            check(rw2 != nullptr && claimed_window_count(rw2) == 1u, __LINE__);
            if (rw2) {
                set_current_context(rw2);
                const uint32_t sid2 = id("hybrid_text_rw_split2");
                set_split_ratio(sid2, 0.62f);
                // Claim win2 and make win2's UI active
                begin_window_frame(rw2, win2, 1.0f / 60.0f);
                box({.width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f), .background = Color::white()});
                end_window_frame(rw2);
                check(claimed_window_count(rw2) == 2u, __LINE__);

                // Releasing win2 while win2 is active_ui must restore win1's UI state
                release_window(rw2, win2);
                check(claimed_window_count(rw2) == 1u, __LINE__);
                check(std::fabs(split_ratio(sid2) - 0.62f) < 1e-4f, __LINE__);
                check(!debug_hud_open(rw2), __LINE__);

                // Releasing win1 (last window) must fall back to headless_ui without crashing
                release_window(rw2, win1);
                check(claimed_window_count(rw2) == 0u, __LINE__);
                set_debug_hud_open(rw2, true);
                check(debug_hud_open(rw2), __LINE__);
                check(std::fabs(split_ratio(sid2) - 0.5f) < 1e-4f, __LINE__);
                destroy_context(rw2);
            }
            set_current_context(c);
        }
        if (win2) SDL_DestroyWindow(win2);
        if (win1) SDL_DestroyWindow(win1);
    }

    // ------------------------------------------------------------------
    // (f) Native SVG document rasterization (LunaSVG+PlutoVG) & WebP decoding (SimpleWebP)
    // ------------------------------------------------------------------
    {
        static const char kTestSvg[] =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"80\" height=\"40\" viewBox=\"0 0 80 40\">"
            "<rect width=\"80\" height=\"40\" rx=\"6\" fill=\"#E59A38\"/>"
            "<circle cx=\"20\" cy=\"20\" r=\"10\" fill=\"#2E9A74\"/>"
            "<text x=\"36\" y=\"25\" font-size=\"14\" fill=\"#121214\">OK</text>"
            "</svg>";
        LoadedTexture svg_tex = load_svg_memory(c, kTestSvg, sizeof(kTestSvg) - 1u, {.scale = 2.0f});
        check(svg_tex.texture != nullptr && svg_tex.width == 160u && svg_tex.height == 80u, __LINE__);
        LoadedTexture auto_svg = load_texture_memory(c, kTestSvg, sizeof(kTestSvg) - 1u, true);
        check(auto_svg.texture != nullptr && auto_svg.width == 160u && auto_svg.height == 80u, __LINE__);

        // 2x2 solid RGBA(40, 200, 120, 255) lossless WebP fixture
        static const uint8_t kTestWebp[38] = {
            0x52,0x49,0x46,0x46,0x1E,0x00,0x00,0x00,0x57,0x45,0x42,0x50,0x56,0x50,0x38,0x4C,
            0x11,0x00,0x00,0x00,0x2F,0x01,0x40,0x00,0x00,0x07,0x50,0xE4,0xA2,0x14,0xAF,0xFF,
            0x81,0x88,0xE8,0x7F,0x00,0x00
        };
        LoadedTexture webp_tex = load_texture_memory(c, kTestWebp, sizeof(kTestWebp), true);
        check(webp_tex.texture != nullptr && webp_tex.width == 2u && webp_tex.height == 2u, __LINE__);

        begin_frame(c, {.viewport_w = 220, .viewport_h = 100});
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(220.0f), .height = Sizing::fixed(100.0f),
                   .padding = Padding::all(10.0f), .gap = 10.0f, .background = Color::rgb_hex(0x101014)});
        if (svg_tex.texture) {
            image({.texture = svg_tex.texture, .width = Sizing::fixed(120.0f), .height = Sizing::fixed(60.0f)});
        }
        if (webp_tex.texture) {
            image({.texture = webp_tex.texture, .width = Sizing::fixed(60.0f), .height = Sizing::fixed(60.0f)});
        }
        end_box();
        end_frame(c);
        check(render_headless_png(c, 220u, 100u, png_path, Color::rgb_hex(0x101014)), __LINE__);
        if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
            Uint8 r = 0, g = 0, b = 0, a = 0;
            // Center of WebP swatch at (140 + 30, 10 + 30) -> expected ~(40, 200, 120)
            check(SDL_ReadSurfacePixel(img, 170, 40, &r, &g, &b, &a), __LINE__);
            check(r < 65 && g > 175 && b > 95 && b < 145, __LINE__);
            // Green circle center inside SVG at x = 10 + 120*(20/80) = 40, y = 10 + 60*(20/40) = 40 -> expected ~(46, 154, 116)
            check(SDL_ReadSurfacePixel(img, 40, 40, &r, &g, &b, &a), __LINE__);
            check(g > r + 40 && g > 120, __LINE__);
            SDL_DestroySurface(img);
        }
        destroy_texture(c, &webp_tex);
        destroy_texture(c, &auto_svg);
        destroy_texture(c, &svg_tex);
    }

    {
        SDL_GPUTextureCreateInfo info = {};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = 64u;
        info.height = 64u;
        info.layer_count_or_depth = 1u;
        info.num_levels = 1u;
        info.sample_count = SDL_GPU_SAMPLECOUNT_1;
        if (SDL_GPUTexture* target = SDL_CreateGPUTexture(dev, &info)) {
            const RenderTargetDesc output = {.texture = target, .width = 64u, .height = 64u,
                .sdl_texture_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
                .clear_color = Color::rgb_hex(0x101010)};
            begin_frame(c, {.viewport_w = 64u, .viewport_h = 64u});
            box({.width = Sizing::fixed(32.f), .height = Sizing::fixed(32.f),
                 .background = Color::rgb_hex(0xF02020)});
            check(!render_to_texture(c, output), __LINE__);
            end_frame(c);
            check(render_to_texture(c, output), __LINE__);
            begin_frame(c, {.viewport_w = 64u, .viewport_h = 64u});
            begin_box({.width = Sizing::fixed(64.f), .height = Sizing::fixed(64.f)});
            draw_image({.texture = target, .rect = {0.f, 0.f, 64.f, 64.f}});
            end_box();
            end_frame(c);
            uint32_t received = 0u;
            ReadPixelsDesc capture = {.frame_width = 64u, .frame_height = 64u,
                .x = 16u, .y = 28u, .width = 19u, .height = 8u,
                .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* user) {
                    ++*static_cast<uint32_t*>(user);
                    return w == 19u && h == 8u && pitch >= w * 4u &&
                           rgba[0] > 200u && rgba[1] < 55u && rgba[2] < 55u &&
                           rgba[18u * 4u] < 50u && rgba[7u * pitch] < 50u;
                }, .user_data = &received};
            check(render_headless_pixels(c, capture) && received == 1u, __LINE__);
            capture.x = 60u;
            check(!render_headless_pixels(c, capture) && received == 1u, __LINE__);
            capture.width = 0u;
            check(!render_headless_pixels(c, capture) && received == 2u, __LINE__);
            check(render_headless_png(c, 64u, 64u, png_path), __LINE__);
            if (SDL_Surface* img = SDL_LoadPNG(png_path)) {
                Uint8 r = 0u, g = 0u, b = 0u, a = 0u;
                check(SDL_ReadSurfacePixel(img, 16, 16, &r, &g, &b, &a) &&
                      r > 200u && g < 55u && b < 55u, __LINE__);
                check(SDL_ReadSurfacePixel(img, 48, 48, &r, &g, &b, &a) &&
                      r < 50u && g < 50u && b < 50u, __LINE__);
                SDL_DestroySurface(img);
            } else {
                check(false, __LINE__);
            }
            SDL_ReleaseGPUTexture(dev, target);
        } else {
            check(false, __LINE__);
        }
    }

    // ------------------------------------------------------------------
    // (g) GPU device loss & recreation contract: mark_gpu_device_lost,
    //     failed driver switch retry, generation bump, custom LoadedTexture recreated
    //     inside GpuDeviceResetFn, ShaderSurface survival, and valid post-reset render
    // ------------------------------------------------------------------
    {
        check(gpu_status(c) == GpuStatus::Ready, __LINE__);
        const uint64_t gen_before = gpu_device_generation(c);
        check(gen_before >= 1u, __LINE__);
        check(is_font_loaded(c, kFontSans), __LINE__);

        const uint32_t split_id = id("hybrid_text_gpu_reset_split");
        set_split_ratio(split_id, 0.73f);
        check(std::fabs(split_ratio(split_id) - 0.73f) < 1e-4f, __LINE__);

        uint8_t sp_px[4u * 4u * 4u] = {};
        uint8_t user_px[4u * 4u * 4u] = {};
        for (uint32_t i = 0u; i < 16u; ++i) {
            sp_px[i * 4u + 0u] = 24u;
            sp_px[i * 4u + 1u] = 210u;
            sp_px[i * 4u + 2u] = 240u;
            sp_px[i * 4u + 3u] = 255u;
            user_px[i * 4u + 0u] = 40u;
            user_px[i * 4u + 1u] = 230u;
            user_px[i * 4u + 2u] = 60u;
            user_px[i * 4u + 3u] = 255u;
        }
        const uint32_t sp_id = create_sprite_rgba(c, {.rgba_pixels = sp_px, .width = 4u, .height = 4u});
        check(sp_id != kInvalidSprite, __LINE__);

        LoadedTexture user_tex = create_texture_rgba(c, {.rgba_pixels = user_px, .width = 4u, .height = 4u});
        check(bool(user_tex), __LINE__);

        const ShaderSurfaceCreateDesc surf_code = {
            .spirv = {g_etch_surface_demo_spv, sizeof(g_etch_surface_demo_spv)},
            .dxil = {g_etch_surface_demo_dxil, sizeof(g_etch_surface_demo_dxil)},
            .msl = {g_etch_surface_demo_msl, sizeof(g_etch_surface_demo_msl)},
        };
        const ShaderSurfaceId surf_id = create_shader_surface(c, surf_code);
        check(surf_id != 0u, __LINE__);

        ShaderSurfaceEvalDesc surf_eval = {.width = 32u, .height = 32u};
        surf_eval.params[0] = {0.75f, 0.0f, 0.0f, 1.0f};
        begin_frame(c, {.viewport_w = 64u, .viewport_h = 64u});
        SDL_GPUTexture* pre_surf_tex = eval_shader_surface(c, surf_id, surf_eval);
        check(pre_surf_tex != nullptr, __LINE__);
        image({.texture = pre_surf_tex, .width = Sizing::fixed(32.0f), .height = Sizing::fixed(32.0f)});
        end_frame(c);
        check(render_headless_pixels(c, {
            .frame_width = 64u, .frame_height = 64u,
            .receive = [](const uint8_t*, uint32_t, uint32_t, uint32_t, void*) { return true; },
        }), __LINE__);

        struct ResetTracker {
            Context* expected_ctx = nullptr;
            LoadedTexture* user_tex = nullptr;
            const uint8_t* user_px = nullptr;
            uint32_t calls = 0u;
            uint64_t last_gen = 0u;
            bool ctx_match = true;
        } tracker = {.expected_ctx = c, .user_tex = &user_tex, .user_px = user_px};
        set_gpu_device_reset_callback(c, [](Context* rc, uint64_t gen, void* ud) noexcept {
            auto* t = static_cast<ResetTracker*>(ud);
            ++t->calls;
            t->last_gen = gen;
            t->ctx_match &= (rc == t->expected_ctx);
            if (t->user_tex && t->user_px) {
                *t->user_tex = create_texture_rgba(rc, {.rgba_pixels = t->user_px, .width = 4u, .height = 4u});
            }
        }, &tracker);

        // Mid-frame recreate must be rejected cleanly without firing callback.
        begin_frame(c, {.viewport_w = 160u, .viewport_h = 80u});
        check(!recreate_gpu_device(c, driver), __LINE__);
        end_frame(c);
        check(tracker.calls == 0u && gpu_device_generation(c) == gen_before, __LINE__);

        // Simulate device loss: status becomes Lost and GPU submission is blocked.
        mark_gpu_device_lost(nullptr);
        mark_gpu_device_lost(c);
        check(gpu_status(c) == GpuStatus::Lost, __LINE__);
        check(!render_headless_pixels(c, {
            .frame_width = 64u, .frame_height = 64u,
            .receive = [](const uint8_t*, uint32_t, uint32_t, uint32_t, void*) { return true; },
        }), __LINE__);
        check(!begin_async_readback(c, 64u, 64u), __LINE__);

        // Release caller-owned texture before tearing down the old GPU device;
        // ShaderSurface is owned by Etch and survives reset automatically.
        destroy_texture(c, &user_tex);
        check(!bool(user_tex), __LINE__);

        // Failed driver switch leaves device Failed without firing callback; recovery succeeds after.
        const char* forced_driver = SDL_GetHint(SDL_HINT_GPU_DRIVER);
        if (!forced_driver || !forced_driver[0]) {
            check(!recreate_gpu_device(c, "nonexistent_driver_xyz"), __LINE__);
            check(gpu_status(c) == GpuStatus::Failed, __LINE__);
            check(tracker.calls == 0u && !bool(user_tex), __LINE__);
        }

        const char* recover_drv = (driver && driver[0]) ? driver : "";
        check(recreate_gpu_device(c, recover_drv), __LINE__);
        const uint64_t gen_after = gpu_device_generation(c);
        check(gen_after == gen_before + 1u, __LINE__);
        check(tracker.calls == 1u && tracker.last_gen == gen_after && tracker.ctx_match, __LINE__);
        check(gpu_status(c) == GpuStatus::Ready, __LINE__);
        check(gpu_device(c) != nullptr, __LINE__);
        check(bool(user_tex) && user_tex.width == 4u && user_tex.height == 4u, __LINE__);
        check(std::fabs(split_ratio(split_id) - 0.73f) < 1e-4f, __LINE__);
        check(is_font_loaded(c, kFontSans), __LINE__);

        const Color reset_bg = Color::rgb_hex(0x0E1118);
        begin_frame(c, {.viewport_w = 320u, .viewport_h = 96u});
        SDL_GPUTexture* post_surf_tex = eval_shader_surface(c, surf_id, surf_eval);
        check(post_surf_tex != nullptr, __LINE__);
        begin_box({.axis = Axis::Row, .width = Sizing::fixed(320.0f), .height = Sizing::fixed(96.0f),
                   .padding = Padding::all(12.0f), .gap = 8.0f, .background = reset_bg});
        box({.width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f),
             .background = Color::rgba8(230, 80, 50, 255)});
        image({.sprite_id = sp_id, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f)});
        image({.texture = user_tex.texture, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f)});
        image({.texture = post_surf_tex, .width = Sizing::fixed(40.0f), .height = Sizing::fixed(40.0f)});
        begin_box({.axis = Axis::Col, .width = Sizing::grow(), .height = Sizing::grow(), .gap = 4.0f});
        text(str_lit("Post-reset"), {.color = Color::white(), .font_size_px = 14.0f, .wrap = false});
        text(str_lit("OK"), {.color = Color::white(), .font_size_px = 32.0f, .wrap = false});
        end_box();
        end_box();
        end_frame(c);

        struct ResetRead {
            bool rect_ok = false;
            bool sprite_ok = false;
            bool user_tex_ok = false;
            bool surface_ok = false;
            uint32_t text_lit = 0u;
        } rr = {};
        check(render_headless_pixels(c, {
            .frame_width = 320u, .frame_height = 96u,
            .clear_color = reset_bg,
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) {
                auto* out = static_cast<ResetRead*>(ud);
                if (w != 320u || h != 96u || pitch < w * 4u) return false;
                const uint8_t* p0 = rgba + 32u * pitch + 32u * 4u;
                out->rect_ok = (p0[0] > 190u && p0[1] > 50u && p0[1] < 120u && p0[2] < 80u);
                const uint8_t* p1 = rgba + 32u * pitch + 80u * 4u;
                out->sprite_ok = (p1[0] < 60u && p1[1] > 170u && p1[2] > 200u);
                const uint8_t* p2 = rgba + 32u * pitch + 128u * 4u;
                out->user_tex_ok = (p2[0] < 80u && p2[1] > 190u && p2[2] < 100u);
                const uint8_t* p3 = rgba + 32u * pitch + 176u * 4u;
                out->surface_ok = (p3[0] > 195u && p3[1] < 25u && p3[2] < 25u);
                for (uint32_t y = 12u; y < 84u; ++y) {
                    const uint8_t* row = rgba + y * pitch;
                    for (uint32_t x = 204u; x < 308u; ++x) {
                        if (row[x * 4u + 0u] > 140u && row[x * 4u + 1u] > 140u && row[x * 4u + 2u] > 140u) {
                            ++out->text_lit;
                        }
                    }
                }
                return true;
            },
            .user_data = &rr,
        }), __LINE__);
        check(rr.rect_ok && rr.sprite_ok && rr.user_tex_ok && rr.surface_ok && rr.text_lit >= 40u, __LINE__);

        destroy_texture(c, &user_tex);
        destroy_shader_surface(c, surf_id);
        destroy_sprite(c, sp_id);
        set_gpu_device_reset_callback(c, nullptr, nullptr);
    }

    // ------------------------------------------------------------------
    // (h) Structured frame timing, percentiles & memory trace
    // ------------------------------------------------------------------
    {
        check(!trace_enabled(c), __LINE__);
        trace_clear(c);
        check(trace_sample_count(c) == 0u, __LINE__);
        TracePercentiles empty_pct = {};
        check(!trace_compute_percentiles(c, &empty_pct) && empty_pct.sample_count == 0u, __LINE__);
        check(!trace_compute_percentiles(nullptr, &empty_pct), __LINE__);
        check(!trace_compute_percentiles(c, nullptr), __LINE__);
        char empty_json[16] = {};
        check(trace_export_json(c, empty_json, static_cast<uint32_t>(sizeof(empty_json))) == 2u &&
              std::strcmp(empty_json, "[]") == 0, __LINE__);

        set_trace_enabled(c, true);
        check(trace_enabled(c), __LINE__);
        for (int f = 0; f < 5; ++f) {
            begin_frame(c, {.viewport_w = 160u, .viewport_h = 80u});
            begin_box({.width = Sizing::fixed(160.0f), .height = Sizing::fixed(80.0f),
                       .padding = Padding::all(8.0f), .background = Color::rgb_hex(0x141820)});
            trace_cause(c, RedrawCallback, 23u, 71u);
            trace_cause(c, RedrawState, 42u);
            trace_cause(c, RedrawSignal, 93u);
            text(str_lit("Trace check"), {.color = Color::white(), .font_size_px = 14.0f, .wrap = false});
            end_box();
            end_frame(c);
            check(render_headless_pixels(c, {
                .frame_width = 160u, .frame_height = 80u,
                .receive = [](const uint8_t*, uint32_t, uint32_t, uint32_t, void* user) {
                    return trace_sample_count(static_cast<Context*>(user)) > 0u;
                }, .user_data = c,
            }), __LINE__);
        }

        const uint32_t sc = trace_sample_count(c);
        check(sc >= 5u, __LINE__);
        FrameTraceSample s0 = {}, s1 = {}, bad = {};
        check(trace_get_sample(c, 0u, &s0), __LINE__);
        check(trace_get_sample(c, sc - 1u, &s1), __LINE__);
        check(!trace_get_sample(c, sc, &bad), __LINE__);
        check(s1.frame_index >= s0.frame_index, __LINE__);
        check(s1.prim_build_us >= 0.0 && std::isfinite(s1.prim_build_us), __LINE__);
        check(s1.ui_draw_calls > 0u && s1.total_draw_calls >= s1.ui_draw_calls && s1.prim_count > 0u, __LINE__);
        check(s1.estimated_vram_bytes > 0u, __LINE__);
        check(s1.state_slot == 42u && s1.callbacks == 1u && s1.state_writes == 1u &&
              s1.binding == 93u && s1.state_revision >= 5u, __LINE__);
        check((s1.reasons & RedrawState) && (s1.reasons & RedrawCallback) && s1.source == 23u && s1.handler == 71u, __LINE__);
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
        check(s1.working_set_bytes > 0u, __LINE__);
#endif

        TracePercentiles pct = {};
        check(trace_compute_percentiles(c, &pct), __LINE__);
        check(pct.sample_count == sc, __LINE__);
        check(pct.layout_p50_us >= 0.0 &&
              pct.layout_p50_us <= pct.layout_p95_us &&
              pct.layout_p95_us <= pct.layout_p99_us, __LINE__);
        check(pct.gpu_p50_us >= 0.0 &&
              pct.gpu_p50_us <= pct.gpu_p95_us &&
              pct.gpu_p95_us <= pct.gpu_p99_us, __LINE__);
        check(pct.peak_vram_bytes >= s1.estimated_vram_bytes && pct.peak_vram_bytes > 0u, __LINE__);
#if defined(_WIN32) || defined(__APPLE__) || defined(__linux__)
        check(pct.peak_working_set_bytes > 0u, __LINE__);
#endif

        const uint32_t req = trace_export_json(c, nullptr, 0u);
        check(req > 32u && req < 4096u, __LINE__);
        char trunc_buf[8] = {};
        check(trace_export_json(c, trunc_buf, static_cast<uint32_t>(sizeof(trunc_buf))) == req &&
              trunc_buf[0] == '[' && trunc_buf[7] == '\0', __LINE__);
        char json_buf[4096] = {};
        const uint32_t written = trace_export_json(c, json_buf, static_cast<uint32_t>(sizeof(json_buf)));
        check(written == req && std::strlen(json_buf) == req, __LINE__);
        check(json_buf[0] == '[' && json_buf[req - 1u] == ']', __LINE__);
        check(std::strstr(json_buf, "\"working_set\":") != nullptr, __LINE__);
        check(std::strstr(json_buf, "\"private_commit\":") != nullptr, __LINE__);
        check(std::strstr(json_buf, "\"est_vram\":") != nullptr, __LINE__);
        check(std::strstr(json_buf, "\"ui_dc\":") != nullptr, __LINE__);
        check(std::strstr(json_buf, "\"total_dc\":") != nullptr, __LINE__);

        trace_clear(c);
        check(trace_sample_count(c) == 0u, __LINE__);
        set_trace_enabled(c, false);
        check(!trace_enabled(c), __LINE__);
    }

    // ------------------------------------------------------------------
    // (i) Non-blocking async GPU readback
    // ------------------------------------------------------------------
    {
        check(poll_async_readback(nullptr, nullptr) == -1, __LINE__);
        check(poll_async_readback(c, nullptr) == -1, __LINE__);
        check(!begin_async_readback(nullptr, 64u, 64u), __LINE__);
        check(!begin_async_readback(c, 0u, 64u), __LINE__);

        const Color async_bg = Color::rgb_hex(0x10141C);
        begin_frame(c, {.viewport_w = 64u, .viewport_h = 64u});
        check(!begin_async_readback(c, 64u, 64u, async_bg), __LINE__);
        begin_box({.width = Sizing::fixed(64.0f), .height = Sizing::fixed(64.0f),
                   .padding = Padding::all(8.0f), .background = async_bg});
        box({.width = Sizing::fixed(48.0f), .height = Sizing::fixed(48.0f),
             .background = Color::rgba8(90, 120, 245, 255)});
        end_box();
        end_frame(c);

        check(begin_async_readback(c, 64u, 64u, async_bg), __LINE__);
        check(!begin_async_readback(c, 64u, 64u, async_bg), __LINE__);

        struct AsyncRead {
            Context* context = nullptr;
            uint32_t calls = 0u;
            bool center_ok = false;
            bool corner_ok = false;
        } ar = {c};
        int32_t status = 0;
        for (uint32_t attempt = 0u; attempt < 2000u; ++attempt) {
            status = poll_async_readback(
                c,
                [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) -> bool {
                    auto* out = static_cast<AsyncRead*>(ud);
                    ++out->calls;
                    if (begin_async_readback(out->context, 128u, 128u) || recreate_gpu_device(out->context)) return false;
                    if (!rgba || w != 64u || h != 64u || pitch < w * 4u) return false;
                    const uint8_t* center = rgba + 32u * pitch + 32u * 4u;
                    const uint8_t* corner = rgba + 2u * pitch + 2u * 4u;
                    out->center_ok = (center[0] > 60u && center[0] < 130u &&
                                      center[1] > 90u && center[1] < 160u &&
                                      center[2] > 210u && center[3] == 255u);
                    out->corner_ok = (corner[0] < 40u && corner[1] < 45u &&
                                      corner[2] < 55u && corner[3] == 255u);
                    return true;
                },
                &ar);
            if (status != 0) break;
            SDL_Delay(1);
        }
        check(status == 1 && ar.calls == 1u && ar.center_ok && ar.corner_ok, __LINE__);
        check(poll_async_readback(c, nullptr) == -1, __LINE__);
    }

    // ------------------------------------------------------------------
    // (j) Idle transient GPU target reclamation (R07)
    // ------------------------------------------------------------------
    {
        set_trace_enabled(c, true);
        trace_clear(c);

        begin_frame(c, {.viewport_w = 512u, .viewport_h = 512u});
        box({.width = Sizing::fixed(512.0f), .height = Sizing::fixed(512.0f),
             .background = Color::rgb_hex(0x18202C), .radius = Corners::all(4.0f)});
        end_frame(c);
        check(render_headless_pixels(c, {
            .frame_width = 512u, .frame_height = 512u,
            .receive = [](const uint8_t*, uint32_t, uint32_t, uint32_t, void*) { return true; },
        }), __LINE__);

        FrameTraceSample before_idle = {};
        check(trace_sample_count(c) > 0u &&
              trace_get_sample(c, trace_sample_count(c) - 1u, &before_idle), __LINE__);

        SDL_GPUDevice* cur_dev = gpu_device(c);
        check(cur_dev != nullptr, __LINE__);
        SDL_GPUTextureCreateInfo tiny_info = {};
        tiny_info.type = SDL_GPU_TEXTURETYPE_2D;
        tiny_info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
        tiny_info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        tiny_info.width = 16u;
        tiny_info.height = 16u;
        tiny_info.layer_count_or_depth = 1u;
        tiny_info.num_levels = 1u;
        tiny_info.sample_count = SDL_GPU_SAMPLECOUNT_1;
        SDL_GPUTexture* tiny_rt = cur_dev ? SDL_CreateGPUTexture(cur_dev, &tiny_info) : nullptr;
        check(tiny_rt != nullptr, __LINE__);
        if (tiny_rt) {
            const uint64_t t_idle = SDL_GetTicks();
            while (SDL_GetTicks() - t_idle < 2050u) {
                SDL_Delay(25);
            }
            SDL_Event ev = {};
            (void)wait_events(c, &ev, 0);

            begin_frame(c, {.viewport_w = 16u, .viewport_h = 16u});
            box({.width = Sizing::fixed(16.0f), .height = Sizing::fixed(16.0f),
                 .background = Color::rgb_hex(0x203040), .radius = Corners::all(4.0f)});
            end_frame(c);
            const RenderTargetDesc tiny_desc = {
                .texture = tiny_rt,
                .width = 16u,
                .height = 16u,
                .sdl_texture_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
                .clear_color = Color::rgb_hex(0x101010),
            };
            check(render_to_texture(c, tiny_desc), __LINE__);

            FrameTraceSample after_idle = {};
            check(trace_sample_count(c) >= 2u &&
                  trace_get_sample(c, trace_sample_count(c) - 1u, &after_idle), __LINE__);
            check(before_idle.estimated_vram_bytes >= after_idle.estimated_vram_bytes + (512u * 512u * 4u), __LINE__);
            SDL_ReleaseGPUTexture(cur_dev, tiny_rt);
        }

        // Verify headless target cleanly recreates on demand after idle reclamation.
        begin_frame(c, {.viewport_w = 64u, .viewport_h = 64u});
        box({.width = Sizing::fixed(64.0f), .height = Sizing::fixed(64.0f),
             .background = Color::rgba8(50, 190, 120, 255)});
        end_frame(c);
        bool after_reclaim_px = false;
        check(render_headless_pixels(c, {
            .frame_width = 64u, .frame_height = 64u,
            .receive = [](const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t pitch, void* ud) {
                if (!rgba || w != 64u || h != 64u || pitch < w * 4u) return false;
                const uint8_t* p = rgba + 32u * pitch + 32u * 4u;
                *static_cast<bool*>(ud) = (p[0] < 80u && p[1] > 160u && p[2] > 90u && p[2] < 150u);
                return true;
            },
            .user_data = &after_reclaim_px,
        }) && after_reclaim_px, __LINE__);

        trace_clear(c);
        set_trace_enabled(c, false);
    }
    std::remove(png_path);
    destroy_context(c);
    set_current_context(nullptr);
    return ok;
}

inline bool verify_hybrid_text_cpu_decode() noexcept {
    using namespace etch;
    bool ok = true;
    auto check = [&](bool cond, int line) noexcept {
        if (!cond) {
            std::fprintf(stderr, "hybrid_text cpu_decode check failed at line %d\n", line);
            ok = false;
        }
    };

    // Pure-CPU decode must work with zero Context* and zero GPU device.
    set_current_context(nullptr);
    check(current_context() == nullptr, __LINE__);

    // 1x1 24-bit uncompressed BMP with BGR = (0x20, 0x40, 0xE0) -> RGBA = (0xE0, 0x40, 0x20, 0xFF).
    static constexpr uint8_t kBmp1x1[58] = {
        0x42u, 0x4Du, 0x3Au, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x36u, 0x00u, 0x00u, 0x00u,
        0x28u, 0x00u, 0x00u, 0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 0x01u, 0x00u, 0x00u, 0x00u, 0x01u, 0x00u,
        0x18u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x04u, 0x00u, 0x00u, 0x00u, 0x13u, 0x0Bu, 0x00u, 0x00u,
        0x13u, 0x0Bu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
        0x20u, 0x40u, 0xE0u, 0x00u,
    };

    DecodedImage bmp = {};
    check(decode_image_memory(kBmp1x1, sizeof(kBmp1x1), &bmp), __LINE__);
    check(bmp.rgba != nullptr && bmp.width == 1u && bmp.height == 1u, __LINE__);
    if (bmp.rgba && bmp.width == 1u && bmp.height == 1u) {
        check(bmp.rgba[0] == 0xE0u && bmp.rgba[1] == 0x40u && bmp.rgba[2] == 0x20u && bmp.rgba[3] == 0xFFu, __LINE__);
    }
    free_decoded_image(&bmp);
    check(bmp.rgba == nullptr && bmp.width == 0u && bmp.height == 0u, __LINE__);
    free_decoded_image(&bmp);
    free_decoded_image(nullptr);

    static constexpr const char kSvg16[] =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\">"
        "<rect width=\"16\" height=\"16\" fill=\"#20C060\"/>"
        "</svg>";
    DecodedImage svg = {};
    check(rasterize_svg_memory(kSvg16, sizeof(kSvg16) - 1u, {.width_px = 16u, .height_px = 16u}, &svg), __LINE__);
    check(svg.rgba != nullptr && svg.width == 16u && svg.height == 16u, __LINE__);
    if (svg.rgba && svg.width == 16u && svg.height == 16u) {
        const uint8_t* p = svg.rgba + (8u * 16u + 8u) * 4u;
        check(std::abs(int(p[0]) - 0x20) <= 2 &&
              std::abs(int(p[1]) - 0xC0) <= 2 &&
              std::abs(int(p[2]) - 0x60) <= 2 &&
              p[3] == 0xFFu, __LINE__);
    }
    free_decoded_image(&svg);
    check(svg.rgba == nullptr && svg.width == 0u && svg.height == 0u, __LINE__);

    // Auto-detect SVG through decode_image_memory and reject invalid inputs cleanly.
    DecodedImage svg_auto = {};
    check(decode_image_memory(kSvg16, sizeof(kSvg16) - 1u, &svg_auto) &&
          svg_auto.rgba != nullptr && svg_auto.width >= 16u && svg_auto.height >= 16u, __LINE__);
    free_decoded_image(&svg_auto);
    check(!decode_image_memory(nullptr, 0u, &svg_auto), __LINE__);
    check(!decode_image_memory(kBmp1x1, sizeof(kBmp1x1), nullptr), __LINE__);
    static constexpr uint8_t kGarbage[8] = {0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u};
    check(!decode_image_memory(kGarbage, sizeof(kGarbage), &svg_auto) && svg_auto.rgba == nullptr, __LINE__);
    check(!rasterize_svg_memory(kSvg16, sizeof(kSvg16) - 1u, {.width_px = 16u, .height_px = 16u}, nullptr), __LINE__);
    check(!rasterize_svg_memory(nullptr, 0u, {}, &svg_auto), __LINE__);
    return ok;
}

inline bool verify_hybrid_text() noexcept {
    if (!verify_hybrid_text_cpu_decode()) {
        return false;
    }
    const char* env_drv = SDL_getenv("ETCH_GPU_DRIVER");
    if (!env_drv || !env_drv[0]) env_drv = SDL_getenv("SDL_GPU_DRIVER");
    if (env_drv && env_drv[0]) {
        return verify_hybrid_text_driver(env_drv);
    }
#if defined(_WIN32)
    return verify_hybrid_text_driver("direct3d12") && verify_hybrid_text_driver("vulkan");
#else
    return verify_hybrid_text_driver(nullptr);
#endif
}
