// Numeric reference and contrast tests for perceptual theme generation.
namespace perceptual_color_checks {
inline float linear(uint8_t c) noexcept {
    const float s=c/255.f;
    return s<=.04045f ? s/12.92f : std::pow((s+.055f)/1.055f,2.4f);
}
inline float luminance(etch::Color c) noexcept { return .2126f*linear(c.r)+.7152f*linear(c.g)+.0722f*linear(c.b); }
inline float contrast(etch::Color a, etch::Color b) noexcept {
    const float x=luminance(a)+.05f,y=luminance(b)+.05f;
    return x>y ? x/y : y/x;
}
inline bool verify() noexcept {
    using namespace etch;
    const auto red=Color::oklch(.62795536f,.25768331f,29.233885f);
    bool ok=red.r==255 && red.g<=1 && red.b<=1;
    for (const Theme& th : {Theme::dark(), Theme::light()}) {
        for (Color bg : {th.bg_canvas, th.bg_surface, th.bg_elevated, th.surface_selected, th.surface_hover})
            ok &= contrast(th.text_muted, bg) >= 4.5f;
        for (Color ink : {th.syntax_comment, th.syntax_keyword, th.syntax_number, th.syntax_string})
            ok &= contrast(ink, th.bg_input) >= 4.5f && contrast(ink, th.bg_surface) >= 4.5f;
    }
    const auto wash = Color::rgba8(235, 240, 255, 24);
    const auto into = Color::lerp_oklab({}, wash, .25f);
    const auto out = Color::lerp_oklab(wash, {}, .75f);
    ok &= into.pack_rgba8() == out.pack_rgba8() && into.a == 6 && into.r == wash.r && into.b == wash.b;
    const auto middle=Color::lerp_oklab(Color::black(),Color::white(),.5f);
    ok &= middle.r>=98 && middle.r<=100 && middle.r==middle.g && middle.g==middle.b;
    ok &= Color::oklch(NAN,0,0).a==0 && Color::oklch(.5f,INFINITY,0).a==0;
    for(unsigned r=0;r<256;r+=51) for(unsigned g=0;g<256;g+=51) for(unsigned b=0;b<256;b+=51) {
        const Color seed=Color::rgba8(uint8_t(r),uint8_t(g),uint8_t(b));
        // Conversion through Oklab and back must retain 8-bit sRGB endpoints.
        const Color copy=Color::lerp_oklab(seed,seed,.5f);
        ok &= copy.pack_rgba8()==seed.pack_rgba8();
        for(bool dark : {false,true}) {
            const Theme th=Theme::from_seed(seed,dark,2);
            ok &= contrast(th.text_primary,th.bg_canvas)>=4.5f && contrast(th.on_primary,th.accent_primary)>=4.5f;
            for (auto tone : {Tone::Neutral, Tone::Accent, Tone::Success, Tone::Warning, Tone::Danger}) {
                const auto pair = tone_colors(th, tone);
                ok &= pair.surface.a == 255 && pair.ink.a == 255 && contrast(pair.ink, pair.surface) >= 4.5f;
            }
            const EtchTheme ct=etch_theme_from_seed(etch_rgba8(seed.r,seed.g,seed.b,seed.a),dark,2);
            ok &= ct.accent.r==th.accent.r && ct.accent.g==th.accent.g && ct.accent.b==th.accent.b;
        }
    }
    ok &= surface_style(Theme::high_contrast(), Material::Dialog).elevation == Elevation::None;
    ok &= surface_style(Theme::light(), Material::Raised).elevation < surface_style(Theme::light(), Material::Floating).elevation;
    ok &= Color::contrast(Color::rgba8(255,255,255,0), Color::black()) == 1.f;
    ok &= std::fabs(Color::contrast(Color::white(),Color::black()) - 21.f) < .001f;
    ok &= Theme::dark().grid_major.a > Theme::dark().grid_minor.a;
    {
        const Theme seeded = Theme::from_seed(Color::rgb_hex(0x38BDF8), true, 1.0f);
        // Syntax tokens must retain distinct semantic hues rather than collapsing to monochrome.
        ok &= seeded.syntax_string.g > seeded.syntax_string.r && seeded.syntax_string.g > seeded.syntax_string.b;
        ok &= seeded.syntax_number.pack_rgba8() != seeded.syntax_string.pack_rgba8();
        ok &= seeded.syntax_keyword.pack_rgba8() != seeded.syntax_string.pack_rgba8();
        // Out-of-gamut Oklch green must reduce chroma smoothly without hue-skewing out of green.
        const Color oog_green = Color::oklch(0.70f, 0.35f, 145.0f);
        ok &= oog_green.g > oog_green.r && oog_green.g > oog_green.b;
    }
    ok &= SpringSpec::bouncy().damping_ratio<1 && SpringSpec::gentle().response>SpringSpec::snappy().response;
    if(!ok) std::fprintf(stderr,"perceptual color regression failed\n");
    return ok;
}
}
