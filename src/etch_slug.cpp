// HarfBuzz OpenType text shaping and Slug quadratic Bezier outline/band extraction.

#include "etch_internal.h"

#if defined(_WIN32)
#include <dwrite_2.h>
#elif defined(__APPLE__)
#include <CoreText/CoreText.h>
#endif

namespace etch {

namespace {

template <typename T>
bool ensure_array_cap(T** ptr, uint32_t* cap, uint32_t needed) noexcept {
    if (needed <= *cap) {
        return true;
    }
    uint32_t new_cap = (*cap > 0u) ? *cap : 256u;
    while (new_cap < needed) {
        if (new_cap > (0x7FFFFFFFu / 2u)) {
            new_cap = needed;
            break;
        }
        new_cap *= 2u;
    }
    T* grown = static_cast<T*>(std::realloc(*ptr, size_t(new_cap) * sizeof(T)));
    if (!grown) {
        return false;
    }
    *ptr = grown;
    *cap = new_cap;
    return true;
}

void release_font_bytes(void* data, size_t size, bool mapped) noexcept {
    if (!data) return;
    if (mapped) {
#if defined(_WIN32)
        (void)size;
        UnmapViewOfFile(data);
#else
        if (size > 0u) munmap(data, size);
#endif
    } else {
        SDL_free(data);
    }
}

void* map_or_load_font_file(const char* path, size_t* out_size, bool* out_mapped) noexcept {
    *out_size = 0u;
    *out_mapped = false;
    if (!path || !path[0]) return nullptr;
#if defined(_WIN32)
    wchar_t wpath[1024];
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, static_cast<int>(sizeof(wpath) / sizeof(wpath[0])));
    if (wlen > 0) {
        HANDLE fh = CreateFileW(
            wpath,
            GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        if (fh != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER li = {};
            if (!GetFileSizeEx(fh, &li) || li.QuadPart < 16 || li.QuadPart > 0x7FFFFFFFLL) {
                CloseHandle(fh);
                return nullptr;
            }
            HANDLE mh = CreateFileMappingW(fh, nullptr, PAGE_READONLY, 0u, 0u, nullptr);
            if (mh) {
                void* view = MapViewOfFile(mh, FILE_MAP_READ, 0u, 0u, 0u);
                CloseHandle(mh);
                if (view) {
                    CloseHandle(fh);
                    *out_size = static_cast<size_t>(li.QuadPart);
                    *out_mapped = true;
                    return view;
                }
            }
            CloseHandle(fh);
        } else {
            const DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
                return nullptr;
            }
        }
    }
#else
    const int fd = open(path, O_RDONLY);
    if (fd >= 0) {
        struct stat st = {};
        if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode)) {
            if (st.st_size < 16 || st.st_size > 0x7FFFFFFF) {
                close(fd);
                return nullptr;
            }
            const size_t sz = static_cast<size_t>(st.st_size);
            void* view = mmap(nullptr, sz, PROT_READ, MAP_PRIVATE, fd, 0);
            close(fd);
            if (view && view != MAP_FAILED) {
                *out_size = sz;
                *out_mapped = true;
                return view;
            }
        } else {
            close(fd);
        }
    }
#endif
    size_t sz = 0u;
    void* raw = SDL_LoadFile(path, &sz);
    if (!raw || sz < 16u || sz > 0x7FFFFFFFu) {
        if (raw) SDL_free(raw);
        return nullptr;
    }
    *out_size = sz;
    *out_mapped = false;
    return raw;
}

void destroy_font_slot(FontSlot* slot) noexcept {
    std::free(slot->ascii_fast);
    slot->ascii_fast = nullptr;
    std::free(slot->ascii_fast_tnum);
    slot->ascii_fast_tnum = nullptr;
    release_platform_font_face(slot);
    if (slot->hb_font) hb_font_destroy(slot->hb_font);
    if (!slot->is_variation) {
        if (slot->hb_face) hb_face_destroy(slot->hb_face);
        if (slot->hb_blob) hb_blob_destroy(slot->hb_blob);
        if (slot->sbix_blob) hb_blob_destroy(slot->sbix_blob);
        if (slot->cblc_blob) hb_blob_destroy(slot->cblc_blob);
        if (slot->cbdt_blob) hb_blob_destroy(slot->cbdt_blob);
        if (slot->colr_blob) hb_blob_destroy(slot->colr_blob);
        if (slot->cpal_blob) hb_blob_destroy(slot->cpal_blob);
        release_font_bytes(slot->font_file_data, slot->font_file_size, slot->font_file_mapped);
    }
    *slot = {};
}

void ensure_bold_loaded(FontAtlas* atlas) noexcept;
void ensure_mono_loaded(FontAtlas* atlas) noexcept;
void ensure_weighted_loaded(FontAtlas* atlas, uint16_t slot) noexcept;

bool ensure_font_slot_cap(FontAtlas* atlas, uint32_t needed) noexcept {
    if (!atlas || needed > kMaxFontSlots) return false;
    if (needed <= atlas->slot_cap) return true;
    uint32_t next = atlas->slot_cap ? uint32_t(atlas->slot_cap) : 32u;
    while (next < needed) next *= 2u;
    if (next > kMaxFontSlots) next = kMaxFontSlots;
    auto* fresh = static_cast<FontSlot*>(std::malloc(size_t(next) * sizeof(FontSlot)));
    if (!fresh) return false;
    if (atlas->slots && atlas->slot_cap > 0u) {
        std::memcpy(fresh, atlas->slots, size_t(atlas->slot_cap) * sizeof(FontSlot));
    }
    for (uint32_t i = atlas->slot_cap; i < next; ++i) {
        ::new (&fresh[i]) FontSlot{};
    }
    std::free(atlas->slots);
    atlas->slots = fresh;
    atlas->slot_cap = static_cast<uint16_t>(next);
    return true;
}

bool ensure_vector_icon_cap(FontAtlas* atlas, uint32_t needed) noexcept {
    if (!atlas || needed > kMaxVectorIcons) return false;
    if (needed <= atlas->icon_cap) return true;
    uint32_t next = atlas->icon_cap ? uint32_t(atlas->icon_cap) : 32u;
    while (next < needed) next *= 2u;
    if (next > kMaxVectorIcons) next = kMaxVectorIcons;
    auto* fresh = static_cast<VectorIconEntry*>(std::malloc(size_t(next) * sizeof(VectorIconEntry)));
    if (!fresh) return false;
    if (atlas->icons && atlas->icon_cap > 0u) {
        std::memcpy(fresh, atlas->icons, size_t(atlas->icon_cap) * sizeof(VectorIconEntry));
    }
    for (uint32_t i = atlas->icon_cap; i < next; ++i) {
        ::new (&fresh[i]) VectorIconEntry{};
    }
    std::free(atlas->icons);
    atlas->icons = fresh;
    atlas->icon_cap = static_cast<uint16_t>(next);
    return true;
}

} // namespace

uint16_t resolve_font_slot_idx(FontAtlas* atlas, uint16_t font_id) noexcept {
    if (!atlas || !atlas->slots || atlas->slot_cap == 0u) return kInvalidFont;
    if (font_id == kFontBold && kFontBold < atlas->slot_cap && !atlas->slots[kFontBold].loaded && !atlas->bold_probed)
        ensure_bold_loaded(atlas);
    if (font_id == kFontMono && kFontMono < atlas->slot_cap && !atlas->slots[kFontMono].loaded && !atlas->mono_probed)
        ensure_mono_loaded(atlas);
    if (font_id == kFontMedium || font_id == kFontSemiBold || font_id == kFontItalic) ensure_weighted_loaded(atlas, font_id);
    if (font_id < atlas->slot_cap && atlas->slots[font_id].loaded) {
        return font_id;
    }
    if (kFontSans < atlas->slot_cap && atlas->slots[kFontSans].loaded) {
        return kFontSans;
    }
    for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
        if (atlas->slots[i].loaded) {
            return i;
        }
    }
    return kInvalidFont;
}

float scaled_font_span_px(Context* ctx, uint16_t font_id, float logical_font_px) noexcept {
    if (ctx && ctx->atlas.font_valid) {
        const uint16_t slot_idx = resolve_font_slot_idx(&ctx->atlas, font_id);
        if (slot_idx != kInvalidFont) {
            const FontSlot& slot = ctx->atlas.slots[slot_idx];
            const float span_em = slot.ascent_em + std::abs(slot.descent_em);
            if (span_em > 0.0f) {
                return span_em * logical_font_px;
            }
        }
    }
    return logical_font_px;
}

namespace {

uint16_t resolve_target_font_slot(const FontAtlas* atlas, uint16_t slot_hint) noexcept {
    if (slot_hint < kMaxFontSlots) {
        return slot_hint;
    }
    // Keep the built-in Sans/Bold/Mono slots available for lazy loading.
    if (slot_hint == kInvalidFont) {
        for (uint16_t i = 3u; i < kMaxFontSlots; ++i) {
            if (i != kFontMedium && i != kFontSemiBold && i != kFontItalic &&
                (i >= atlas->slot_cap || !atlas->slots[i].loaded))
            {
                return i;
            }
        }
    }
    return kInvalidFont;
}

void ensure_fallback_registered(FontAtlas* atlas, uint16_t slot_idx) noexcept {
    for (uint32_t i = 0u; i < atlas->fallback_count; ++i) {
        if (atlas->fallback_order[i] == slot_idx) {
            return;
        }
    }
    if (atlas->fallback_count < kMaxFontSlots) {
        atlas->fallback_order[atlas->fallback_count++] = slot_idx;
    }
}

void init_colr_tables(FontSlot* s) noexcept {
    s->colr_blob = hb_face_reference_table(s->hb_face, HB_TAG('C','O','L','R'));
    s->cpal_blob = hb_face_reference_table(s->hb_face, HB_TAG('C','P','A','L'));
    s->colr_data = reinterpret_cast<const uint8_t*>(hb_blob_get_data(s->colr_blob, &s->colr_len));
    s->cpal_data = reinterpret_cast<const uint8_t*>(hb_blob_get_data(s->cpal_blob, &s->cpal_len));
    if (s->colr_len < 14 || s->cpal_len < 14) return;
    const auto* c = s->colr_data; const auto* p = s->cpal_data;
    if (ot_u16(c) > 1 || ot_u16(p) > 1 || !ot_u16(p+4)) return;
    s->colr_num_base = ot_u16(c+2); s->colr_base_off = ot_u32(c+4);
    s->colr_layer_off = ot_u32(c+8); s->colr_num_layers = ot_u16(c+12);
    s->cpal_num_palette_entries = ot_u16(p+2);
    const uint32_t records = ot_u32(p+8), first = ot_u16(p+12);
    if (s->colr_base_off > s->colr_len || uint32_t(s->colr_num_base)*6u > s->colr_len-s->colr_base_off ||
        s->colr_layer_off > s->colr_len || uint32_t(s->colr_num_layers)*4u > s->colr_len-s->colr_layer_off ||
        records > s->cpal_len || (first+uint32_t(s->cpal_num_palette_entries))*4u > s->cpal_len-records) return;
    s->cpal_color_records_off = records + first*4u; s->has_colr = true;
}
void init_color_tables(FontSlot* s) noexcept {
    init_colr_tables(s);
    s->sbix_blob=hb_face_reference_table(s->hb_face,HB_TAG('s','b','i','x'));
    s->cblc_blob=hb_face_reference_table(s->hb_face,HB_TAG('C','B','L','C'));
    s->cbdt_blob=hb_face_reference_table(s->hb_face,HB_TAG('C','B','D','T'));
    s->sbix_data=reinterpret_cast<const uint8_t*>(hb_blob_get_data(s->sbix_blob,&s->sbix_len));
    s->cblc_data=reinterpret_cast<const uint8_t*>(hb_blob_get_data(s->cblc_blob,&s->cblc_len));
    s->cbdt_data=reinterpret_cast<const uint8_t*>(hb_blob_get_data(s->cbdt_blob,&s->cbdt_len));
    if(s->sbix_len>=8 && ot_u16(s->sbix_data)>=1) {
        const uint32_t n=ot_u32(s->sbix_data+4);
        if(n && n<=(s->sbix_len-8)/4)for(uint32_t i=0;i<n;++i) {
            const uint32_t off=ot_u32(s->sbix_data+8+i*4);
            if(uint64_t(off)+4+(uint64_t(s->num_glyphs)+1)*4<=s->sbix_len){s->has_sbix=true;break;}
        }
    }
    if(s->cblc_len>=8 && s->cbdt_len>=4 && (ot_u16(s->cblc_data)==2 || ot_u16(s->cblc_data)==3)) {
        const uint32_t n=ot_u32(s->cblc_data+4);s->has_cbdt=n && n<=(s->cblc_len-8)/48;
    }
    s->has_color_emoji=s->has_colr || s->has_sbix || s->has_cbdt;
}
} // namespace

SlugColrLayers slug_get_colr_layers(const FontSlot& s, uint32_t glyph) noexcept {
    if (!s.has_colr) return {};
    uint32_t lo=0, hi=s.colr_num_base;
    while(lo<hi) {const uint32_t m=(lo+hi)/2;const auto* p=s.colr_data+s.colr_base_off+m*6u;if(ot_u16(p)<glyph)lo=m+1;else hi=m;}
    if(lo==s.colr_num_base)return {};
    const auto* p=s.colr_data+s.colr_base_off+lo*6u;
    if(ot_u16(p)!=glyph)return {};
    const uint32_t first=ot_u16(p+2),count=ot_u16(p+4);
    return first+count<=s.colr_num_layers ? SlugColrLayers{first,count} : SlugColrLayers{};
}

namespace {
void update_font_slot_scaled_metrics(FontSlot* slot, uint16_t slot_idx) noexcept {
    slot->ascent_em = static_cast<float>(slot->font_ascent) * slot->scale_1px;
    slot->descent_em = static_cast<float>(slot->font_descent) * slot->scale_1px;
    const float raw_lh_em = static_cast<float>(slot->font_ascent - slot->font_descent + slot->font_line_gap) * slot->scale_1px;
    slot->line_height_em = std::fmax(1.20f * slot->scale_adjust, raw_lh_em);
    slot->bullet_advance_em = static_cast<float>(hb_font_get_glyph_h_advance(slot->hb_font, slot->bullet_glyph_id)) * slot->scale_1px;

    hb_codepoint_t sp_gid = 0u;
    if (hb_font_get_nominal_glyph(slot->hb_font, static_cast<hb_codepoint_t>(' '), &sp_gid)) {
        slot->space_advance_em = static_cast<float>(hb_font_get_glyph_h_advance(slot->hb_font, sp_gid)) * slot->scale_1px;
    } else {
        slot->space_advance_em = static_cast<float>(slot->upem) * 0.35f * slot->scale_1px;
    }

    uint32_t mh = 2166136261u;
    mh = fnv1a_32_step(mh, &slot_idx, sizeof(slot_idx));
    mh = fnv1a_32_step(mh, &slot->generation, sizeof(slot->generation));
    mh = fnv1a_32_step(mh, &slot->upem, sizeof(slot->upem));
    mh = fnv1a_32_step(mh, &slot->font_ascent, sizeof(slot->font_ascent));
    mh = fnv1a_32_step(mh, &slot->font_descent, sizeof(slot->font_descent));
    mh = fnv1a_32_step(mh, &slot->font_line_gap, sizeof(slot->font_line_gap));
    mh = fnv1a_32_step(mh, &slot->space_advance_em, sizeof(slot->space_advance_em));
    mh = fnv1a_32_step(mh, &slot->scale_adjust, sizeof(slot->scale_adjust));
    mh = fnv1a_32_step(mh, &slot->preferred_fallback, sizeof(slot->preferred_fallback));
    if (slot->tabular_numbers) {
        mh ^= 0x746E756Du;
    }
    if (slot->is_variation) {
        mh = fnv1a_32_step(mh, &slot->variation_hash, sizeof(slot->variation_hash));
    }
    slot->metric_hash = mh;
}

void mark_font_redraw(Context* ctx) noexcept {
    if (ctx->headless_ui) {
        ctx->headless_ui->redraw_budget = 2u;
    }
    if (ctx->active_ui) {
        ctx->active_ui->redraw_budget = 2u;
    }
    for (uint32_t i = 0u; i < ctx->claimed_window_cap; ++i) {
        if (ctx->claimed_windows[i]) {
            ctx->claimed_windows[i]->ui.redraw_budget = 2u;
        }
    }
}

bool init_font_slot_from_owned_bytes(
    FontAtlas* atlas,
    uint16_t slot_idx,
    void* raw,
    size_t sz,
    uint64_t source_hash,
    int32_t face_index,
    bool is_mapped = false) noexcept
{
    const unsigned char* bytes = static_cast<const unsigned char*>(raw);
    stbtt_fontinfo new_info = {};
    hb_blob_t* blob = hb_blob_create(
        reinterpret_cast<const char*>(raw),
        static_cast<unsigned int>(sz),
        HB_MEMORY_MODE_READONLY,
        nullptr,
        nullptr);
    hb_face_t* face = blob ? hb_face_create(blob, static_cast<unsigned int>(face_index)) : nullptr;
    hb_font_t* font = face ? hb_font_create(face) : nullptr;
    const unsigned int upem = face ? hb_face_get_upem(face) : 0u;
    if (!blob || !face || !font || upem == 0u) {
        if (font) hb_font_destroy(font);
        if (face) hb_face_destroy(face);
        if (blob) hb_blob_destroy(blob);
        release_font_bytes(raw, sz, is_mapped);
        return false;
    }

    hb_ot_font_set_funcs(font);
    hb_font_set_scale(font, static_cast<int>(upem), static_cast<int>(upem));

    FontSlot next = {};
    next.font_file_data = static_cast<uint8_t*>(raw);
    next.font_file_size = sz;
    next.font_file_mapped = is_mapped;
    next.hb_blob=blob;next.hb_face=face;next.hb_font=font;
    next.upem=upem;next.num_glyphs=hb_face_get_glyph_count(face);
    init_color_tables(&next);
    const int offset = stbtt_GetFontOffsetForIndex(bytes, face_index);
    const bool stbtt_ok = (offset >= 0 && stbtt_InitFont(&new_info, bytes, offset) != 0);
    auto face_has_table = [&](hb_tag_t tag) noexcept -> bool {
        hb_blob_t* t = hb_face_reference_table(face, tag);
        const bool ok = (t != nullptr) && (hb_blob_get_length(t) > 0u);
        if (t) hb_blob_destroy(t);
        return ok;
    };
    next.has_outlines = stbtt_ok ||
        face_has_table(HB_TAG('g', 'l', 'y', 'f')) ||
        face_has_table(HB_TAG('C', 'F', 'F', ' ')) ||
        face_has_table(HB_TAG('C', 'F', 'F', '2'));
    if (stbtt_ok) {
        next.font_info = new_info;
        stbtt_GetFontVMetrics(&next.font_info, &next.font_ascent, &next.font_descent, &next.font_line_gap);
    } else {
        if (!next.has_outlines && !next.has_color_emoji) { destroy_font_slot(&next); return false; }
        hb_font_extents_t ext{};
        if (hb_font_get_h_extents(font, &ext) && ext.ascender > ext.descender) {
            next.font_ascent = ext.ascender;
            next.font_descent = ext.descender;
            next.font_line_gap = ext.line_gap;
        } else {
            next.font_ascent = int32_t(upem * 4 / 5);
            next.font_descent = -int32_t(upem / 5);
        }
    }
    // Standard CSS / DirectWrite / CoreText em mapping: font_size_px maps 1 em (upem design units).
    next.base_scale_1px = 1.0f / static_cast<float>(upem);
    next.scale_1px = next.base_scale_1px;
    next.scale_adjust = 1.0f;
    next.preferred_fallback = kInvalidFont;
    next.source_hash = source_hash;
    next.loaded = true;

    hb_codepoint_t gid = 0u;
    if (!hb_font_get_nominal_glyph(font, 0x2022u, &gid)) {
        hb_font_get_nominal_glyph(font, static_cast<hb_codepoint_t>('*'), &gid);
    }
    next.bullet_glyph_id = gid;

    if (!ensure_font_slot_cap(atlas, uint32_t(slot_idx) + 1u)) {
        destroy_font_slot(&next);
        return false;
    }
    // Destroy any child variation slots referencing slot_idx before freeing its font bytes.
    bool dead[kMaxFontSlots] = {};
    dead[slot_idx] = true;
    bool destroyed_child = true;
    while (destroyed_child) {
        destroyed_child = false;
        for (uint16_t ci = 0u; ci < atlas->slot_cap; ++ci) {
            if (!dead[ci] && atlas->slots[ci].loaded && atlas->slots[ci].is_variation &&
                atlas->slots[ci].parent_slot < atlas->slot_cap && dead[atlas->slots[ci].parent_slot])
            {
                const uint8_t child_gen = atlas->slots[ci].generation;
                evict_font_slot_emoji_bitmaps(atlas, ci);
                evict_font_slot_hinted_glyphs(atlas, ci);
                destroy_font_slot(&atlas->slots[ci]);
                atlas->slots[ci].generation = child_gen;
                dead[ci] = true;
                destroyed_child = true;
            }
        }
    }

    for (uint16_t ci = 0u; ci < atlas->slot_cap; ++ci) {
        if (dead[ci] && ci != slot_idx) {
            if (ci == kFontBold) atlas->bold_probed = false;
            else if (ci == kFontMedium) atlas->weighted_probed &= static_cast<uint8_t>(~1u);
            else if (ci == kFontSemiBold) atlas->weighted_probed &= static_cast<uint8_t>(~2u);
            else if (ci == kFontItalic) atlas->weighted_probed &= static_cast<uint8_t>(~4u);
        }
    }

    FontSlot* dst = &atlas->slots[slot_idx];
    const uint8_t prev_gen = dst->generation;
    if (prev_gen != 0u) {
        evict_font_slot_emoji_bitmaps(atlas, slot_idx);
        evict_font_slot_hinted_glyphs(atlas, slot_idx);
    }
    destroy_font_slot(dst);
    if (prev_gen == 255u && atlas->slug_glyphs && atlas->slug_glyph_cap > 0u) {
        // Rare 255th slot reload: flush glyph hash table so wrapped generation 1 cannot hit stale glyphs.
        for (uint32_t i = 0u; i < atlas->slug_glyph_cap; ++i) { atlas->slug_glyphs[i] = {}; }
        atlas->slug_glyph_count = 0u;
    }
    next.generation = (prev_gen == 255u) ? 1u : static_cast<uint8_t>(prev_gen + 1u);
    update_font_slot_scaled_metrics(&next, slot_idx);

    *dst = next;
    ensure_fallback_registered(atlas, slot_idx);
    ++atlas->font_revision;
    atlas->font_valid = true;
    return true;
}

uint64_t hash_font_path(const char* path, int32_t face_index) noexcept {
    uint64_t h = 14695981039346656037ULL;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(path); *p; ++p) {
        unsigned char c = *p;
#if defined(_WIN32)
        if (c == '\\') c = '/';
        else if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + ('a' - 'A'));
#endif
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h ^ (static_cast<uint64_t>(face_index) * 0x9E3779B97F4A7C15ULL);
}

bool try_load_font_file_into_slot(
    FontAtlas* atlas,
    uint16_t slot_idx,
    const char* path,
    int32_t face_index = 0, bool prefer_italic = false, uint16_t target_weight = 400u) noexcept
{
    size_t sz = 0;
    bool is_mapped = false;
    void* raw = map_or_load_font_file(path, &sz, &is_mapped);
    if (!raw) {
        return false;
    }
    if (face_index == 0 && (prefer_italic || target_weight != 400u) && sz >= 4u && std::memcmp(raw, "ttcf", 4) == 0) {
        hb_blob_t* blob = hb_blob_create(static_cast<const char*>(raw), static_cast<unsigned int>(sz),
                                          HB_MEMORY_MODE_READONLY, nullptr, nullptr);
        const unsigned int faces = hb_face_count(blob);
        int32_t best_idx = -1;
        int32_t best_score = 0x7FFFFFFF;
        for (unsigned int i = 0; i < faces; ++i) {
            hb_face_t* face = hb_face_create(blob, i);
            hb_blob_t* head = hb_face_reference_table(face, HB_TAG('h','e','a','d'));
            hb_blob_t* os2 = hb_face_reference_table(face, HB_TAG('O','S','/','2'));
            unsigned int head_len = 0, os2_len = 0;
            const auto* head_data = reinterpret_cast<const uint8_t*>(hb_blob_get_data(head, &head_len));
            const auto* os2_data = reinterpret_cast<const uint8_t*>(hb_blob_get_data(os2, &os2_len));
            // head.macStyle bit 1 and OS/2.fsSelection bits 0 and 9 identify italic/oblique.
            const bool italic = (head_len >= 46u && (ot_u16(head_data + 44u) & 2u)) ||
                                (os2_len >= 64u && (ot_u16(os2_data + 62u) & 0x201u));
            const uint16_t weight = (os2_len >= 6u) ? ot_u16(os2_data + 4u)
                : ((head_len >= 46u && (ot_u16(head_data + 44u) & 1u)) ? 700u : 400u);
            hb_blob_destroy(os2);
            hb_blob_destroy(head);
            hb_face_destroy(face);
            if (prefer_italic && !italic) continue;
            if (!prefer_italic && italic) continue;
            const int32_t diff = std::abs(static_cast<int32_t>(weight) - static_cast<int32_t>(target_weight));
            if (diff < best_score) {
                best_score = diff;
                best_idx = static_cast<int32_t>(i);
                if (diff == 0) break;
            }
        }
        hb_blob_destroy(blob);
        if (best_idx >= 0) {
            face_index = best_idx;
        } else if (prefer_italic) {
            release_font_bytes(raw, sz, is_mapped);
            return false;
        }
    }
    if (!init_font_slot_from_owned_bytes(
        atlas,
        slot_idx,
        raw,
        sz,
        hash_font_path(path, face_index),
        face_index,
        is_mapped))
    {
        return false;
    }
    FontSlot& loaded_slot = atlas->slots[slot_idx];
    loaded_slot.face_index = face_index;
    const size_t plen = std::strlen(path);
    if (plen > 0u && plen < sizeof(loaded_slot.font_file_path)) {
        std::memcpy(loaded_slot.font_file_path, path, plen + 1u);
    }
    return true;
}

bool font_has_source_hash(const FontAtlas* atlas, uint64_t source_hash) noexcept {
    for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
        if (atlas->slots[i].loaded && atlas->slots[i].source_hash == source_hash) {
            return true;
        }
    }
    return false;
}

template <typename Fn>
bool probe_system_font_paths(const char* filename, Fn&& try_path) noexcept {
    if (!filename || !filename[0]) return false;
    char buf[512];
    const auto probe = [&](const char* root, const char* directory) noexcept -> bool {
        if (!root || !root[0]) return false;
        const int n = std::snprintf(buf, sizeof(buf), "%s/%s%s", root, directory, filename);
        if (n < 0 || static_cast<size_t>(n) >= sizeof(buf)) return false;
        return try_path(buf);
    };
#if defined(_WIN32)
    if (probe(SDL_getenv("SystemRoot"), "Fonts/")) return true;
    if (probe(SDL_getenv("WINDIR"), "Fonts/")) return true;
    if (probe(SDL_getenv("LOCALAPPDATA"), "Microsoft/Windows/Fonts/")) return true;
    return probe("C:/Windows", "Fonts/");
#elif defined(__ANDROID__)
    static constexpr const char* kDirs[] = {"/system/fonts", "/product/fonts"};
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    static constexpr const char* kDirs[] = {
        "/System/Library/Fonts/Core", "/System/Library/Fonts/CoreUI",
        "/System/Library/Fonts/CoreAddition", "/System/Library/Fonts/AppFonts", "/System/Library/Fonts",
    };
#elif defined(__APPLE__)
    if (probe(SDL_getenv("HOME"), "Library/Fonts/")) return true;
    static constexpr const char* kDirs[] = {
        "/Library/Fonts", "/System/Library/Fonts", "/System/Library/Fonts/Supplemental"
    };
#else
    if (probe(SDL_getenv("XDG_DATA_HOME"), "fonts/")) return true;
    if (probe(SDL_getenv("HOME"), ".local/share/fonts/")) return true;
    static constexpr const char* kDirs[] = {
        "/usr/share/fonts/TTF", "/usr/share/fonts/opentype", "/usr/share/fonts/truetype",
        "/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/truetype/noto",
        "/usr/share/fonts/truetype/liberation", "/usr/share/fonts/noto", "/usr/share/fonts/noto-cjk",
        "/usr/share/fonts/dejavu", "/usr/share/fonts/liberation", "/usr/local/share/fonts",
        "/run/current-system/sw/share/fonts"
    };
#endif
#if !defined(_WIN32)
    for (const char* directory : kDirs) {
        if (probe(directory, "")) return true;
    }
    return false;
#endif
}

std::span<const char* const> system_font_candidates(FontWeight weight) noexcept {
    static constexpr const char* kMono[] = {
#if defined(_WIN32)
        "CascadiaMono.ttf", "CascadiaCode.ttf", "consola.ttf", "lucon.ttf",
#elif defined(__ANDROID__)
        "DroidSansMono.ttf", "RobotoMono-Regular.ttf", "NotoSansMono-Regular.ttf",
#elif defined(__APPLE__)
        "SFNSMono.ttf", "Menlo.ttc", "Monaco.ttf",
#else
        "JetBrainsMono-Regular.ttf", "NotoSansMono-Regular.ttf", "DejaVuSansMono.ttf", "LiberationMono-Regular.ttf",
#endif
    };
    static constexpr const char* kBold[] = {
#if defined(_WIN32)
        "segoeuib.ttf", "msyhbd.ttc", "arialbd.ttf",
#elif defined(__ANDROID__)
        "Roboto-Bold.ttf", "RobotoStatic-Bold.ttf",
#elif defined(__APPLE__)
        "SFNS.ttf", "HelveticaNeue.ttc", "PingFang.ttc",
#else
        "Inter-Bold.ttf", "NotoSans-Bold.ttf", "Cantarell-Bold.otf", "DejaVuSans-Bold.ttf", "NotoSansCJK-Bold.ttc",
#endif
    };
    static constexpr const char* kSemiBold[] = {
#if defined(_WIN32)
        "Inter-SemiBold.ttf", "NotoSans-SemiBold.ttf", "seguisb.ttf", "segoeuib.ttf", "msyhbd.ttc",
#elif defined(__ANDROID__)
        "Roboto-SemiBold.ttf", "Roboto-Bold.ttf",
#elif defined(__APPLE__)
        "Inter-SemiBold.ttf", "NotoSans-SemiBold.ttf", "SFNS.ttf", "HelveticaNeue.ttc", "PingFang.ttc",
#else
        "Inter-SemiBold.ttf", "NotoSans-SemiBold.ttf", "Cantarell-Bold.otf", "DejaVuSans-Bold.ttf",
#endif
    };
    static constexpr const char* kMedium[] = {
#if defined(_WIN32)
        "Inter-Medium.ttf", "NotoSans-Medium.ttf", "Roboto-Medium.ttf", "seguisb.ttf", "segoeui.ttf",
#elif defined(__ANDROID__)
        "Roboto-Medium.ttf", "RobotoStatic-Medium.ttf",
#elif defined(__APPLE__)
        "Inter-Medium.ttf", "NotoSans-Medium.ttf", "Roboto-Medium.ttf", "SFNS.ttf", "HelveticaNeue.ttc", "PingFang.ttc",
#else
        "Inter-Medium.ttf", "NotoSans-Medium.ttf", "Roboto-Medium.ttf", "Cantarell-Bold.otf", "DejaVuSans.ttf",
#endif
    };
    static constexpr const char* kItalic[] = {
#if defined(_WIN32)
        "segoeuii.ttf", "Inter-Italic.ttf", "ariali.ttf",
#elif defined(__ANDROID__)
        "Roboto-Italic.ttf", "RobotoStatic-Italic.ttf",
#elif defined(__APPLE__)
        "SFNSItalic.ttf", "Arial Italic.ttf", "HelveticaNeue.ttc",
#else
        "Inter-Italic.ttf", "NotoSans-Italic.ttf", "DejaVuSans-Oblique.ttf", "Ubuntu-Italic.ttf",
#endif
    };
    static constexpr const char* kRegular[] = {
#if defined(_WIN32)
        "SegUIVar.ttf", "segoeui.ttf", "msyh.ttc", "arial.ttf",
#elif defined(__ANDROID__)
        "Roboto-Regular.ttf", "RobotoStatic-Regular.ttf", "Roboto.ttf",
#elif defined(__APPLE__)
        "SFNS.ttf", "HelveticaNeue.ttc", "Helvetica.ttc", "PingFang.ttc",
#else
        "Inter-Regular.ttf", "NotoSans-Regular.ttf", "Cantarell-Regular.otf", "DejaVuSans.ttf", "LiberationSans-Regular.ttf", "NotoSansCJK-Regular.ttc",
#endif
    };
    switch (weight) {
        case FontWeight::Mono:     return kMono;
        case FontWeight::Bold:     return kBold;
        case FontWeight::SemiBold: return kSemiBold;
        case FontWeight::Medium:   return kMedium;
        case FontWeight::Italic:   return kItalic;
        case FontWeight::Regular:
        default:                   return kRegular;
    }
}

#if defined(__ANDROID__)

struct AndroidSystemFontIterator;
struct AndroidSystemFont;

template <typename Visit>
bool visit_android_system_fonts(Visit&& visit) noexcept {
    void* lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return false;
    const auto open_fonts = reinterpret_cast<AndroidSystemFontIterator* (*)()>(dlsym(lib, "ASystemFontIterator_open"));
    const auto next_font = reinterpret_cast<AndroidSystemFont* (*)(AndroidSystemFontIterator*)>(dlsym(lib, "ASystemFontIterator_next"));
    const auto close_fonts = reinterpret_cast<void (*)(AndroidSystemFontIterator*)>(dlsym(lib, "ASystemFontIterator_close"));
    const auto close_font = reinterpret_cast<void (*)(AndroidSystemFont*)>(dlsym(lib, "AFont_close"));
    const auto path = reinterpret_cast<const char* (*)(const AndroidSystemFont*)>(dlsym(lib, "AFont_getFontFilePath"));
    const auto weight = reinterpret_cast<uint16_t (*)(const AndroidSystemFont*)>(dlsym(lib, "AFont_getWeight"));
    const auto italic = reinterpret_cast<bool (*)(const AndroidSystemFont*)>(dlsym(lib, "AFont_isItalic"));
    const auto index = reinterpret_cast<size_t (*)(const AndroidSystemFont*)>(dlsym(lib, "AFont_getCollectionIndex"));
    const auto locale = reinterpret_cast<const char* (*)(const AndroidSystemFont*)>(dlsym(lib, "AFont_getLocale"));
    bool found = false;
    if (open_fonts && next_font && close_fonts && close_font && path && weight && italic && index && locale) {
        if (AndroidSystemFontIterator* iterator = open_fonts()) {
            while (AndroidSystemFont* font = next_font(iterator)) {
                found = visit(path(font), static_cast<int32_t>(index(font)), weight(font), italic(font), locale(font));
                close_font(font);
                if (found) break;
            }
            close_fonts(iterator);
        }
    }
    dlclose(lib);
    return found;
}

#elif defined(__APPLE__)

bool apple_font_descriptor_path(CTFontDescriptorRef descriptor, char* path, size_t capacity, int32_t* face) noexcept {
    CFURLRef url = static_cast<CFURLRef>(CTFontDescriptorCopyAttribute(descriptor, kCTFontURLAttribute));
    if (!url) return false;
    const bool found = CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(path),
        static_cast<CFIndex>(capacity));
    *face = 0;
    if (found) {
        const auto name = CTFontDescriptorCopyAttribute(descriptor, kCTFontNameAttribute);
        const auto faces = CTFontManagerCreateFontDescriptorsFromURL(url);
        if (faces && name) {
            for (CFIndex i = 0, count = CFArrayGetCount(faces); i < count; ++i) {
                const auto entry = static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(faces, i));
                const auto candidate = CTFontDescriptorCopyAttribute(entry, kCTFontNameAttribute);
                const bool matches = candidate && CFEqual(candidate, name);
                if (candidate) CFRelease(candidate);
                if (matches) {
                    *face = static_cast<int32_t>(i);
                    break;
                }
            }
        }
        if (faces) CFRelease(faces);
        if (name) CFRelease(name);
    }
    CFRelease(url);
    return found;
}

#if TARGET_OS_IPHONE
bool ios_query_system_ui_font(FontWeight weight, char* path, size_t capacity, int32_t* face) noexcept {
    const bool bold = weight == FontWeight::Bold || weight == FontWeight::SemiBold;
    CTFontRef font = CTFontCreateUIFontForLanguage(bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, 0, nullptr);
    if (!font) return false;
    if (weight == FontWeight::Italic || weight == FontWeight::Mono) {
        const CTFontSymbolicTraits trait = weight == FontWeight::Italic ? kCTFontTraitItalic : kCTFontTraitMonoSpace;
        CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, nullptr, trait, trait);
        CFRelease(font);
        if (!styled) return false;
        font = styled;
    }
    const auto descriptor = CTFontCopyFontDescriptor(font);
    const bool found = apple_font_descriptor_path(descriptor, path, capacity, face);
    CFRelease(descriptor);
    CFRelease(font);
    return found;
}
#endif

void apple_load_font_cascade(FontAtlas* atlas, bool emoji) noexcept {
    CTFontRef system = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 0, nullptr);
    if (!system) return;
    CFArrayRef languages = CFLocaleCopyPreferredLanguages();
    CFArrayRef cascade = CTFontCopyDefaultCascadeListForLanguages(system, languages);
    if (cascade) {
        for (CFIndex i = 0, count = CFArrayGetCount(cascade); i < count; ++i) {
            const auto descriptor = static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(cascade, i));
            const auto name = static_cast<CFStringRef>(CTFontDescriptorCopyAttribute(descriptor, kCTFontNameAttribute));
            const bool is_emoji = name && CFStringFind(name, CFSTR("Emoji"), kCFCompareCaseInsensitive).location != kCFNotFound;
            if (name) CFRelease(name);
            if (is_emoji != emoji) continue;
            const uint16_t slot = resolve_target_font_slot(atlas, kInvalidFont);
            if (slot == kInvalidFont) break;
            char path[512];
            int32_t face = 0;
            bool found = apple_font_descriptor_path(descriptor, path, sizeof(path), &face);
            if (!found) {
                if (CTFontDescriptorRef matched = CTFontDescriptorCreateMatchingFontDescriptor(descriptor, nullptr)) {
                    found = apple_font_descriptor_path(matched, path, sizeof(path), &face);
                    CFRelease(matched);
                }
            }
            if (found && !font_has_source_hash(atlas, hash_font_path(path, face)) &&
                try_load_font_file_into_slot(atlas, slot, path, face) && emoji) break;
        }
        CFRelease(cascade);
    }
    if (languages) CFRelease(languages);
    CFRelease(system);
}

#endif

bool try_load_system_font(FontAtlas* atlas, uint16_t slot_idx, const char* filename) noexcept {
    const uint16_t target_w = slot_idx == kFontBold ? 700u
        : (slot_idx == kFontSemiBold ? 600u : (slot_idx == kFontMedium ? 500u : 400u));
    return probe_system_font_paths(filename, [&](const char* path) noexcept -> bool {
        if (slot_idx >= 3u && slot_idx != kFontMedium && slot_idx != kFontSemiBold && slot_idx != kFontItalic &&
            font_has_source_hash(atlas, hash_font_path(path, 0))) {
            return true;
        }
        return try_load_font_file_into_slot(atlas, slot_idx, path, 0, slot_idx == kFontItalic, target_w);
    });
}

bool load_system_weight(FontAtlas* atlas, uint16_t slot, FontWeight weight) noexcept {
#if defined(__APPLE__) && TARGET_OS_IPHONE
    char path[512];
    int32_t face = 0;
    if (ios_query_system_ui_font(weight, path, sizeof(path), &face) &&
        try_load_font_file_into_slot(atlas, slot, path, face)) return true;
#endif
    for (const char* filename : system_font_candidates(weight)) {
        if (try_load_system_font(atlas, slot, filename)) return true;
    }
#if defined(__ANDROID__)
    const int target = weight == FontWeight::Bold ? 700 : weight == FontWeight::SemiBold ? 600
        : weight == FontWeight::Medium ? 500 : 400;
    char best_path[512] = {};
    int32_t best_face = 0;
    int best_distance = INT_MAX;
    visit_android_system_fonts([&](const char* path, int32_t face, uint16_t actual, bool italic, const char* locale) noexcept {
        if (italic != (weight == FontWeight::Italic) || (locale && *locale) ||
            std::strstr(path, "Emoji") || std::strstr(path, "Symbol") ||
            (weight == FontWeight::Mono && !std::strstr(path, "Mono"))) return false;
        const int distance = std::abs(static_cast<int>(actual) - target);
        const size_t size = std::strlen(path) + 1u;
        if (distance < best_distance && size <= sizeof(best_path)) {
            std::memcpy(best_path, path, size);
            best_face = face;
            best_distance = distance;
        }
        return distance == 0 && size <= sizeof(best_path);
    });
    if (best_path[0]) return try_load_font_file_into_slot(atlas, slot, best_path, best_face);
#endif
    return false;
}

void rebuild_fallback_order(FontAtlas* atlas) noexcept {
    // Prioritize Sans -> CJK/Symbols -> Bold -> Mono when resolving missing glyphs.
    uint16_t ordered[kMaxFontSlots] = {};
    uint32_t oc = 0u;
    if (kFontSans < atlas->slot_cap && atlas->slots[kFontSans].loaded) {
        ordered[oc++] = kFontSans;
    }
    for (uint16_t s = 3u; s < atlas->slot_cap; ++s) {
        if (atlas->slots[s].loaded && !atlas->slots[s].is_variation) {
            ordered[oc++] = s;
        }
    }
    if (kFontBold < atlas->slot_cap && atlas->slots[kFontBold].loaded) {
        ordered[oc++] = kFontBold;
    }
    if (kFontMono < atlas->slot_cap && atlas->slots[kFontMono].loaded) {
        ordered[oc++] = kFontMono;
    }
    for (uint32_t i = 0u; i < oc; ++i) {
        atlas->fallback_order[i] = ordered[i];
    }
    atlas->fallback_count = oc;
}

bool init_variation_into_slot(
    FontAtlas* atlas,
    uint16_t root_id,
    uint16_t target_slot,
    std::span<const FontAxisValue> clean_axes,
    std::span<const FontFeature> clean_feats,
    uint64_t vh) noexcept
{
    if (!atlas || root_id >= atlas->slot_cap || target_slot >= kMaxFontSlots) return false;
    if (!ensure_font_slot_cap(atlas, uint32_t(target_slot) + 1u)) return false;
    const FontSlot& root = atlas->slots[root_id];
    if (!root.loaded || root.is_variation || !root.hb_face || root.upem == 0u) return false;

    hb_font_t* var_font = hb_font_create(root.hb_face);
    if (!var_font) return false;
    hb_ot_font_set_funcs(var_font);
    hb_font_set_scale(var_font, static_cast<int>(root.upem), static_cast<int>(root.upem));
    const uint8_t axis_count = clean_axes.size() <= 8u ? static_cast<uint8_t>(clean_axes.size()) : 8u;
    const uint8_t feat_count = clean_feats.size() <= 8u ? static_cast<uint8_t>(clean_feats.size()) : 8u;
    if (axis_count > 0u) {
        hb_variation_t hb_vars[8] = {};
        for (uint8_t i = 0u; i < axis_count; ++i) {
            hb_vars[i] = hb_variation_t{ clean_axes[i].tag, clean_axes[i].value };
        }
        hb_font_set_variations(var_font, hb_vars, axis_count);
    }

    FontSlot next = root;
    next.hb_font = var_font;
    next.dwrite_face = nullptr;
    next.dwrite_probed = false;
    next.ascii_fast = nullptr;
    next.ascii_fast_tnum = nullptr;
    next.parent_slot = root_id;
    next.axis_count = axis_count;
    std::fill_n(next.axes, ETCH_COUNTOF(next.axes), FontAxisValue{});
    if (axis_count > 0u) {
        std::memcpy(next.axes, clean_axes.data(), size_t(axis_count) * sizeof(FontAxisValue));
    }
    next.default_feature_count = feat_count;
    std::fill_n(next.default_features, ETCH_COUNTOF(next.default_features), FontFeature{});
    if (feat_count > 0u) {
        std::memcpy(next.default_features, clean_feats.data(), size_t(feat_count) * sizeof(FontFeature));
    }
    next.variation_hash = vh;
    next.source_hash = root.source_hash ^ vh;
    next.is_variation = true;
    next.loaded = true;

    hb_font_extents_t base_ext = {}, var_ext = {};
    if (root.hb_font &&
        hb_font_get_h_extents(root.hb_font, &base_ext) &&
        hb_font_get_h_extents(var_font, &var_ext) &&
        var_ext.ascender > var_ext.descender)
    {
        const int32_t d_asc = var_ext.ascender - base_ext.ascender;
        const int32_t d_desc = var_ext.descender - base_ext.descender;
        const int32_t d_gap = var_ext.line_gap - base_ext.line_gap;
        if (d_asc != 0 || d_desc != 0 || d_gap != 0) {
            next.font_ascent += d_asc;
            next.font_descent += d_desc;
            next.font_line_gap += d_gap;
        }
    }

    FontSlot* dst = &atlas->slots[target_slot];
    const uint8_t prev_gen = dst->generation;
    if (prev_gen != 0u) {
        evict_font_slot_emoji_bitmaps(atlas, target_slot);
        evict_font_slot_hinted_glyphs(atlas, target_slot);
    }
    destroy_font_slot(dst);
    if (prev_gen == 255u && atlas->slug_glyphs && atlas->slug_glyph_cap > 0u) {
        for (uint32_t i = 0u; i < atlas->slug_glyph_cap; ++i) {
            atlas->slug_glyphs[i] = {};
        }
        atlas->slug_glyph_count = 0u;
    }
    next.generation = (prev_gen == 255u) ? 1u : static_cast<uint8_t>(prev_gen + 1u);
    update_font_slot_scaled_metrics(&next, target_slot);
    *dst = next;
    ++atlas->font_revision;
    return true;
}

bool try_init_weight_variation_from_sans(FontAtlas* atlas, uint16_t target_slot, float wght) noexcept {
    if (!atlas || atlas->slot_cap <= kFontSans || !atlas->slots[kFontSans].loaded || atlas->slots[kFontSans].is_variation) return false;
    hb_face_t* root_face = atlas->slots[kFontSans].hb_face;
    if (!root_face || !hb_ot_var_has_data(root_face)) return false;
    hb_ot_var_axis_info_t wght_info = {};
    if (!hb_ot_var_find_axis_info(root_face, kAxisWeight, &wght_info)) return false;
    if (wght < wght_info.min_value || wght > wght_info.max_value) return false;

    FontAxisValue axes[2] = {};
    uint8_t count = 0u;
    hb_ot_var_axis_info_t opsz_info = {};
    if (hb_ot_var_find_axis_info(root_face, kAxisOptical, &opsz_info)) {
        const float opt = (12.0f < opsz_info.min_value) ? opsz_info.min_value
                        : ((12.0f > opsz_info.max_value) ? opsz_info.max_value : 12.0f);
        axes[count++] = FontAxisValue{ kAxisOptical, opt };
    }
    axes[count++] = FontAxisValue{ kAxisWeight, wght };
    // Ensure sorted by tag (opsz < wght already: 'o' < 'w').
    uint64_t vh = 14695981039346656037ULL;
    const auto mix = [&](const void* ptr, size_t n) noexcept {
        const uint8_t* p = static_cast<const uint8_t*>(ptr);
        for (size_t i = 0u; i < n; ++i) { vh ^= p[i]; vh *= 1099511628211ULL; }
    };
    mix(&count, sizeof(count));
    for (uint8_t i = 0u; i < count; ++i) {
        mix(&axes[i].tag, sizeof(uint32_t));
        const uint32_t bits = std::bit_cast<uint32_t>(axes[i].value);
        mix(&bits, sizeof(uint32_t));
    }
    const uint8_t zero_f = 0u;
    mix(&zero_f, sizeof(zero_f));
    if (vh == 0u) vh = 1u;
    return init_variation_into_slot(atlas, kFontSans, target_slot, {axes, count}, {}, vh);
}

void ensure_weighted_loaded(FontAtlas* atlas, uint16_t slot) noexcept {
    if (!atlas || slot < kFontMedium || slot >= atlas->slot_cap) return;
    const uint8_t bit = static_cast<uint8_t>(1u << (slot - kFontMedium));
    if (atlas->slots[slot].loaded || (atlas->weighted_probed & bit)) return;
    atlas->weighted_probed |= bit;
    if (slot == kFontMedium && try_init_weight_variation_from_sans(atlas, slot, 500.0f)) {
        rebuild_fallback_order(atlas);
        return;
    }
    if (slot == kFontSemiBold && try_init_weight_variation_from_sans(atlas, slot, 600.0f)) {
        rebuild_fallback_order(atlas);
        return;
    }
    const FontWeight weight = slot == kFontItalic ? FontWeight::Italic
        : (slot == kFontMedium ? FontWeight::Medium : FontWeight::SemiBold);
    load_system_weight(atlas, slot, weight);
    rebuild_fallback_order(atlas);
}

void ensure_bold_loaded(FontAtlas* atlas) noexcept {
    atlas->bold_probed = true;
    if (try_init_weight_variation_from_sans(atlas, kFontBold, 700.0f)) {
        rebuild_fallback_order(atlas);
        return;
    }
    load_system_weight(atlas, kFontBold, FontWeight::Bold);
    rebuild_fallback_order(atlas);
}

void ensure_mono_loaded(FontAtlas* atlas) noexcept {
    atlas->mono_probed = true;
    load_system_weight(atlas, kFontMono, FontWeight::Mono);
    rebuild_fallback_order(atlas);
}

} // namespace

void ensure_system_fallbacks_loaded(FontAtlas* atlas) noexcept {
    atlas->fallbacks_probed = true;
#if defined(__APPLE__)
    apple_load_font_cascade(atlas, false);
#endif
    const char* system_fallbacks[] = {
#if defined(_WIN32)
        "msyh.ttc",
        "malgun.ttf",
        "nirmala.ttf",
        "leelawui.ttf",
        "YuGothR.ttc",
        "meiryo.ttc",
        "arial.ttf",
        "seguisym.ttf",
#elif defined(__ANDROID__)
        "NotoSansCJK-Regular.ttc",
        "NotoNaskhArabic-Regular.ttf",
        "NotoSansArabic-Regular.ttf",
        "NotoSansHebrew-Regular.ttf",
        "NotoSansDevanagari-Regular.ttf",
        "NotoSansBengali-Regular.ttf",
        "NotoSansTamil-Regular.ttf",
        "NotoSansThai-Regular.ttf",
        "NotoSansSymbols-Regular.ttf",
        "NotoSansSymbols2-Regular.ttf",
#elif defined(__APPLE__)
        "PingFang.ttc",
        "Apple Symbols.ttf",
#else
        "NotoSansCJK-Regular.ttc",
        "NotoSansArabic-Regular.ttf",
        "NotoSansDevanagari-Regular.ttf",
        "NotoSansThai-Regular.ttf",
        "NotoSansSymbols-Regular.ttf",
#endif
    };
    for (const char* path : system_fallbacks) {
        const uint16_t free_slot = resolve_target_font_slot(atlas, kInvalidFont);
        if (free_slot == kInvalidFont) {
            break;
        }
        try_load_system_font(atlas, free_slot, path);
    }
#if defined(__ANDROID__)
    visit_android_system_fonts([&](const char* path, int32_t face, uint16_t weight, bool italic, const char* locale) noexcept {
        if (weight != 400u || italic || !path || std::strstr(path, "Emoji")) return false;
        const bool script_match =
            std::strstr(path, "CJK") || std::strstr(path, "Symbol") ||
            std::strstr(path, "Arabic") || std::strstr(path, "Naskh") ||
            std::strstr(path, "Hebrew") || std::strstr(path, "Devanagari") ||
            std::strstr(path, "Bengali") || std::strstr(path, "Gujarati") ||
            std::strstr(path, "Gurmukhi") || std::strstr(path, "Kannada") ||
            std::strstr(path, "Malayalam") || std::strstr(path, "Oriya") ||
            std::strstr(path, "Tamil") || std::strstr(path, "Telugu") ||
            std::strstr(path, "Thai") || std::strstr(path, "Lao") ||
            std::strstr(path, "Myanmar") || std::strstr(path, "Khmer") ||
            std::strstr(path, "Ethiopic") || std::strstr(path, "Georgian") ||
            std::strstr(path, "Armenian") || std::strstr(path, "Sinhala") ||
            std::strstr(path, "Tibetan") || std::strstr(path, "Cyrillic") ||
            std::strstr(path, "Greek") ||
            (locale && locale[0] != '\0' && std::strncmp(locale, "en", 2u) != 0);
        if (!script_match) return false;
        if (font_has_source_hash(atlas, hash_font_path(path, face))) return false;
        const uint16_t slot = resolve_target_font_slot(atlas, kInvalidFont);
        if (slot == kInvalidFont) return true;
        try_load_font_file_into_slot(atlas, slot, path, face);
        return false;
    });
#endif

    rebuild_fallback_order(atlas);
}

namespace {

void ensure_emoji_fallback_loaded(FontAtlas* atlas) noexcept {
    if (atlas->emoji_fallback_probed) return;
    atlas->emoji_fallback_probed = true;
#if defined(__APPLE__)
    apple_load_font_cascade(atlas, true);
#endif
    bool found = false;
    const char* emoji_fallbacks[] = {
#if defined(_WIN32)
        "seguiemj.ttf",
#elif defined(__ANDROID__)
        "NotoColorEmoji.ttf",
#elif defined(__APPLE__)
        "Apple Color Emoji.ttc",
#else
        "NotoColorEmoji.ttf",
#endif
    };
    for (const char* path : emoji_fallbacks) {
        const uint16_t free_slot = resolve_target_font_slot(atlas, kInvalidFont);
        if (free_slot == kInvalidFont) {
            break;
        }
        found = try_load_system_font(atlas, free_slot, path);
        if (found) break;
    }
#if defined(__ANDROID__)
    if (!found) {
        visit_android_system_fonts([&](const char* path, int32_t face, uint16_t, bool, const char*) noexcept {
            if (!std::strstr(path, "Emoji")) return false;
            const uint16_t slot = resolve_target_font_slot(atlas, kInvalidFont);
            return slot == kInvalidFont || font_has_source_hash(atlas, hash_font_path(path, face)) ||
                try_load_font_file_into_slot(atlas, slot, path, face);
        });
    }
#endif

    rebuild_fallback_order(atlas);
}

constexpr uint32_t kInitialSlugGlyphTableCap = 512u;

bool ensure_slug_cpu_tables(FontAtlas* atlas) noexcept {
    if (!atlas) return false;
    if (!atlas->slug_glyphs) {
        atlas->slug_glyphs = static_cast<SlugGlyphEntry*>(std::calloc(kInitialSlugGlyphTableCap, sizeof(SlugGlyphEntry)));
        atlas->slug_glyph_cap = atlas->slug_glyphs ? kInitialSlugGlyphTableCap : 0u;
    }
    if (!atlas->slug_curves) {
        atlas->slug_curves = static_cast<SlugCurveGpu*>(std::malloc(size_t(kInitialSlugCurveCap) * sizeof(SlugCurveGpu)));
        atlas->slug_curve_cap = atlas->slug_curves ? kInitialSlugCurveCap : 0u;
    }
    if (!atlas->slug_bands) {
        atlas->slug_bands = static_cast<SlugBandEntryGpu*>(std::malloc(size_t(kInitialSlugBandCap) * sizeof(SlugBandEntryGpu)));
        atlas->slug_band_cap = atlas->slug_bands ? kInitialSlugBandCap : 0u;
    }
    return atlas->slug_glyphs && atlas->slug_curves && atlas->slug_bands;
}

} // namespace

bool font_atlas_init(FontAtlas* atlas, const char* preferred_font_path) noexcept {
    if (!atlas) {
        return false;
    }
    ::new (atlas) FontAtlas{};
    if (!ensure_font_slot_cap(atlas, 32u)) return false;
    atlas->pixels = static_cast<uint8_t*>(std::malloc(size_t(kAtlasSize) * kAtlasSize * 4u));
    atlas->hb_buf = hb_buffer_create();

    if (!atlas->pixels || !atlas->hb_buf) {
        return false;
    }

    // Solid white 16x16 fallback texture on sampler slot 0.
    std::memset(atlas->pixels, 255, size_t(kAtlasSize) * kAtlasSize * 4u);
    for (uint32_t i = 0u; i < FontAtlas::kMaxBuiltinIcons; ++i) {
        atlas->builtin_icon_slots[i] = kInvalidIcon;
    }
    atlas->dirty = true;
    // Enable Hybrid Hinted Small Text by default on all platforms (<=24px axis-aligned text uses
    // single-channel R8_UNORM 4x X-phase grayscale atlas for 1-DC batching & 1/4 VRAM; 3-channel
    // ClearType RGB LCD is opt-in via set_lcd_subpixel_text; large/scaled/rotated text uses Slug).
    atlas->hinted_small_text = true;
    atlas->lcd_subpixel_text = false;
    atlas->subpixel_is_r8 = true;
    atlas->subpixel_gpu_is_r8 = true;

    if (!preferred_font_path || !preferred_font_path[0] ||
        !try_load_font_file_into_slot(atlas, kFontSans, preferred_font_path)) {
        load_system_weight(atlas, kFontSans, FontWeight::Regular);
    }
    rebuild_fallback_order(atlas);
    return true;
}

void font_atlas_destroy(FontAtlas* atlas) noexcept {
    if (!atlas) {
        return;
    }
    if (atlas->hb_buf) hb_buffer_destroy(atlas->hb_buf);
    // Destroy variation slots first so shared base hb_face / font_file_data remain alive during variation teardown.
    for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
        if (atlas->slots[i].is_variation) {
            destroy_font_slot(&atlas->slots[i]);
        }
    }
    for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
        if (!atlas->slots[i].is_variation) {
            destroy_font_slot(&atlas->slots[i]);
        }
    }
    std::free(atlas->slots);
    std::free(atlas->icons);
    release_platform_font_factory(atlas);
    std::free(atlas->sprites);
    std::free(atlas->emoji_bitmaps);
    std::free(atlas->hinted_glyphs);
    std::free(atlas->subpixel_pixels);
    std::free(atlas->pixels);
    std::free(atlas->slug_bands);
    std::free(atlas->slug_curves);
    std::free(atlas->slug_glyphs);
    ::new (atlas) FontAtlas{};
}

namespace {

bool slug_glyph_rehash(FontAtlas* atlas) noexcept {
    const uint32_t new_cap = (atlas->slug_glyph_cap > 0u) ? (atlas->slug_glyph_cap * 2u) : kInitialSlugGlyphTableCap;
    SlugGlyphEntry* next = static_cast<SlugGlyphEntry*>(std::calloc(new_cap, sizeof(SlugGlyphEntry)));
    if (!next) {
        return false;
    }
    const uint32_t mask = new_cap - 1u;
    for (uint32_t i = 0u; i < atlas->slug_glyph_cap; ++i) {
        const SlugGlyphEntry& e = atlas->slug_glyphs[i];
        if (e.key == 0u) {
            continue;
        }
        uint32_t idx = static_cast<uint32_t>(hash_u64(e.key)) & mask;
        while (next[idx].key != 0u) {
            idx = (idx + 1u) & mask;
        }
        next[idx] = e;
    }
    std::free(atlas->slug_glyphs);
    atlas->slug_glyphs = next;
    atlas->slug_glyph_cap = new_cap;
    return true;
}

constexpr uint32_t kStackRawCap = 512u;

struct SlugCurveSortItem {
    uint32_t curve_idx;
    float    max_coord;
};

void sort_band_desc(SlugCurveSortItem* items, uint32_t count) noexcept {
    for (uint32_t i = 1u; i < count; ++i) {
        const SlugCurveSortItem key = items[i];
        uint32_t j = i;
        while (j > 0u && items[j - 1u].max_coord < key.max_coord) {
            items[j] = items[j - 1u];
            --j;
        }
        items[j] = key;
    }
}

} // namespace

CompiledSlugShape compile_slug_contours(
    FontAtlas* atlas,
    const SlugRawCurve* raw,
    uint32_t raw_count,
    float norm_min_x,
    float norm_min_y,
    float norm_span_x,
    float norm_span_y, Context* dynamic) noexcept {
    CompiledSlugShape out = {};
    if (raw_count == 0u || norm_span_x < 1e-3f || norm_span_y < 1e-3f) {
        return out;
    }

    const size_t scratch_mark = atlas->scratch ? atlas->scratch->mark() : 0u;
    if (!dynamic && (!atlas->slug_curves || !atlas->slug_bands)) {
        if (!ensure_slug_cpu_tables(atlas)) return out;
    }
    SlugCurveGpu*& curves = dynamic ? dynamic->dyn_slug_curves : atlas->slug_curves;
    uint32_t& curve_count = dynamic ? dynamic->dyn_slug_curve_count : atlas->slug_curve_count;
    uint32_t& curve_cap = dynamic ? dynamic->dyn_slug_curve_cap : atlas->slug_curve_cap;
    SlugBandEntryGpu*& bands = dynamic ? dynamic->dyn_slug_bands : atlas->slug_bands;
    uint32_t& band_count = dynamic ? dynamic->dyn_slug_band_count : atlas->slug_band_count;
    uint32_t& band_cap = dynamic ? dynamic->dyn_slug_band_cap : atlas->slug_band_cap;
    const float inv_w = 1.0f / norm_span_x;
    const float inv_h = 1.0f / norm_span_y;

    struct DecodedCurve {
        float p1x, p1y, p2x, p2y, p3x, p3y;
        float min_x, min_y, max_x, max_y;
        uint32_t p1_xy, p2_xy, p3_xy;
    };
    DecodedCurve stack_dec[kStackRawCap];
    DecodedCurve* dec = nullptr;
    bool dec_heap = false;
    if (raw_count <= kStackRawCap) {
        dec = stack_dec;
    } else {
        dec = atlas->scratch ? atlas->scratch->alloc_uninit<DecodedCurve>(raw_count) : nullptr;
        if (!dec) {
            dec = static_cast<DecodedCurve*>(std::malloc(size_t(raw_count) * sizeof(DecodedCurve)));
            dec_heap = (dec != nullptr);
        }
    }
    uint32_t kept = 0u;

    if (!dec) {
        if (atlas->scratch) atlas->scratch->rewind(scratch_mark);
        return out;
    }

    for (uint32_t i = 0u; i < raw_count; ++i) {
        const SlugRawCurve& c = raw[i];
        const uint16_t h1x = pack_f16((c.p1x - norm_min_x) * inv_w);
        const uint16_t h1y = pack_f16((c.p1y - norm_min_y) * inv_h);
        const uint16_t h2x = pack_f16((c.p2x - norm_min_x) * inv_w);
        const uint16_t h2y = pack_f16((c.p2y - norm_min_y) * inv_h);
        const uint16_t h3x = pack_f16((c.p3x - norm_min_x) * inv_w);
        const uint16_t h3y = pack_f16((c.p3y - norm_min_y) * inv_h);

        // Decode quantized f16 back on CPU so band classification and sorting match GPU bit-for-bit.
        const float x1 = unpack_f16_cpu(h1x), y1 = unpack_f16_cpu(h1y);
        const float x2 = unpack_f16_cpu(h2x), y2 = unpack_f16_cpu(h2y);
        const float x3 = unpack_f16_cpu(h3x), y3 = unpack_f16_cpu(h3y);

        if (x1 == x2 && x2 == x3 && y1 == y2 && y2 == y3) {
            continue;
        }
        const float lo_x = (x1 < x2) ? ((x1 < x3) ? x1 : x3) : ((x2 < x3) ? x2 : x3);
        const float hi_x = (x1 > x2) ? ((x1 > x3) ? x1 : x3) : ((x2 > x3) ? x2 : x3);
        const float lo_y = (y1 < y2) ? ((y1 < y3) ? y1 : y3) : ((y2 < y3) ? y2 : y3);
        const float hi_y = (y1 > y2) ? ((y1 > y3) ? y1 : y3) : ((y2 > y3) ? y2 : y3);

        dec[kept++] = DecodedCurve{
            x1, y1, x2, y2, x3, y3,
            lo_x, lo_y, hi_x, hi_y,
            static_cast<uint32_t>(h1x) | (static_cast<uint32_t>(h1y) << 16),
            static_cast<uint32_t>(h2x) | (static_cast<uint32_t>(h2y) << 16),
            static_cast<uint32_t>(h3x) | (static_cast<uint32_t>(h3y) << 16),
        };
    }

    if (kept > 0u && ensure_array_cap(&curves, &curve_cap, curve_count + kept)) {
        const uint32_t base_curve_idx = curve_count;
        for (uint32_t i = 0u; i < kept; ++i) {
            curves[curve_count++] = SlugCurveGpu{
                .p1_xy = dec[i].p1_xy,
                .p2_xy = dec[i].p2_xy,
                .p3_xy = dec[i].p3_xy,
                .pad0 = 0u,
            };
        }

        const uint32_t desired_bands = (kept + 3u) / 4u;
        const uint32_t nb = desired_bands > kMaxSlugBands ? kMaxSlugBands : desired_bands;
        const uint32_t num_hb = nb;
        const uint32_t num_vb = nb;

        SlugCurveSortItem stack_sort[kStackRawCap];
        SlugCurveSortItem* sort_buf = nullptr;
        bool sort_heap = false;
        if (kept <= kStackRawCap) {
            sort_buf = stack_sort;
        } else {
            sort_buf = atlas->scratch ? atlas->scratch->alloc_uninit<SlugCurveSortItem>(kept) : nullptr;
            if (!sort_buf) {
                sort_buf = static_cast<SlugCurveSortItem*>(std::malloc(size_t(kept) * sizeof(SlugCurveSortItem)));
                sort_heap = (sort_buf != nullptr);
            }
        }

        // Conservative worst-case band storage: headers + (nb + nb) * kept
        const uint32_t worst_bands = num_hb + num_vb + (num_hb + num_vb) * kept;
        if (sort_buf && ensure_array_cap(&bands, &band_cap, band_count + worst_bands)) {
            const uint32_t band_offset = band_count;
            band_count += num_hb + num_vb;
            constexpr float kBandEps = 1e-4f;

            for (uint32_t b = 0u; b < num_hb; ++b) {
                const float y0 = (b == 0u) ? -1.0f : (static_cast<float>(b) / static_cast<float>(num_hb) - kBandEps);
                const float y1 = (b + 1u == num_hb) ? 2.0f : (static_cast<float>(b + 1u) / static_cast<float>(num_hb) + kBandEps);
                uint32_t cnt = 0u;
                for (uint32_t k = 0u; k < kept; ++k) {
                    const DecodedCurve& dc = dec[k];
                    if (dc.p1y == dc.p2y && dc.p2y == dc.p3y) {
                        continue;
                    }
                    if (dc.max_y >= y0 && dc.min_y <= y1) {
                        sort_buf[cnt++] = SlugCurveSortItem{ base_curve_idx + k, dc.max_x };
                    }
                }
                sort_band_desc(sort_buf, cnt);
                const uint32_t rel_off = band_count - band_offset;
                bands[band_offset + b] = SlugBandEntryGpu{ cnt, rel_off };
                for (uint32_t m = 0u; m < cnt; ++m) {
                    bands[band_count++] = SlugBandEntryGpu{ sort_buf[m].curve_idx, 0u };
                }
            }

            for (uint32_t b = 0u; b < num_vb; ++b) {
                const float x0 = (b == 0u) ? -1.0f : (static_cast<float>(b) / static_cast<float>(num_vb) - kBandEps);
                const float x1 = (b + 1u == num_vb) ? 2.0f : (static_cast<float>(b + 1u) / static_cast<float>(num_vb) + kBandEps);
                uint32_t cnt = 0u;
                for (uint32_t k = 0u; k < kept; ++k) {
                    const DecodedCurve& dc = dec[k];
                    if (dc.p1x == dc.p2x && dc.p2x == dc.p3x) {
                        continue;
                    }
                    if (dc.max_x >= x0 && dc.min_x <= x1) {
                        sort_buf[cnt++] = SlugCurveSortItem{ base_curve_idx + k, dc.max_y };
                    }
                }
                sort_band_desc(sort_buf, cnt);
                const uint32_t rel_off = band_count - band_offset;
                bands[band_offset + num_hb + b] = SlugBandEntryGpu{ cnt, rel_off };
                for (uint32_t m = 0u; m < cnt; ++m) {
                    bands[band_count++] = SlugBandEntryGpu{ sort_buf[m].curve_idx, 0u };
                }
            }

            out.band_offset = band_offset;
            out.num_hbands = static_cast<uint16_t>(num_hb);
            out.num_vbands = static_cast<uint16_t>(num_vb);
            out.has_outline = true;
        }
        if (sort_heap) std::free(sort_buf);

    }
    if (dec_heap) std::free(dec);
    if (atlas->scratch) atlas->scratch->rewind(scratch_mark);
    return out;
}

namespace {

struct SlugHbDrawCtx {
    FontAtlas*    atlas = nullptr;
    SlugRawCurve* raw = nullptr;
    uint32_t      raw_cap = 0u;
    uint32_t      raw_count = 0u;
    bool          raw_heap = false;
    bool          raw_oom = false;
    bool          subpath_open = false;
    float         start_x = 0.0f;
    float         start_y = 0.0f;
    float         cur_x = 0.0f;
    float         cur_y = 0.0f;
    float         cubic_err_sq_limit = 27.0f;
};

bool slug_hb_push_raw(SlugHbDrawCtx* d, SlugRawCurve c) noexcept {
    if (d->raw_oom) return false;
    if (d->raw_count >= d->raw_cap) {
        const uint32_t new_cap = d->raw_cap * 2u;
        SlugRawCurve* next = (!d->raw_heap && d->atlas->scratch)
            ? d->atlas->scratch->alloc_uninit<SlugRawCurve>(new_cap)
            : nullptr;
        bool next_heap = false;
        if (!next) {
            next = static_cast<SlugRawCurve*>(std::malloc(size_t(new_cap) * sizeof(SlugRawCurve)));
            if (!next) {
                d->raw_oom = true;
                return false;
            }
            next_heap = true;
        }
        std::memcpy(next, d->raw, size_t(d->raw_count) * sizeof(SlugRawCurve));
        if (d->raw_heap) {
            std::free(d->raw);
        }
        d->raw = next;
        d->raw_cap = new_cap;
        d->raw_heap = next_heap;
    }
    d->raw[d->raw_count++] = c;
    return true;
}

void slug_hb_emit_line(SlugHbDrawCtx* d, float x0, float y0, float x1, float y1) noexcept {
    if (x0 == x1 && y0 == y1) return;
    slug_hb_push_raw(d, SlugRawCurve{
        x0, y0,
        0.5f * (x0 + x1), 0.5f * (y0 + y1),
        x1, y1,
    });
}

void slug_hb_emit_cubic(
    SlugHbDrawCtx* d,
    float p0x, float p0y,
    float p1x, float p1y,
    float p2x, float p2y,
    float p3x, float p3y) noexcept
{
    struct CubicFrame {
        float p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y;
        uint32_t depth;
    };
    // Max depth 5 -> at most 32 quadratic segments, stack needs at most 6 frames.
    CubicFrame stack[8];
    uint32_t sp = 0u;
    stack[sp++] = {p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y, 0u};
    while (sp > 0u) {
        const CubicFrame f = stack[--sp];
        const float dx = (f.p3x - f.p0x) + 3.0f * (f.p1x - f.p2x);
        const float dy = (f.p3y - f.p0y) + 3.0f * (f.p1y - f.p2y);
        if (f.depth >= 5u || (dx * dx + dy * dy) <= d->cubic_err_sq_limit) {
            const float qx = 0.75f * (f.p1x + f.p2x) - 0.25f * (f.p0x + f.p3x);
            const float qy = 0.75f * (f.p1y + f.p2y) - 0.25f * (f.p0y + f.p3y);
            if (!slug_hb_push_raw(d, SlugRawCurve{f.p0x, f.p0y, qx, qy, f.p3x, f.p3y})) {
                return;
            }
            continue;
        }
        const float l1x = 0.5f * (f.p0x + f.p1x), l1y = 0.5f * (f.p0y + f.p1y);
        const float hx  = 0.5f * (f.p1x + f.p2x), hy  = 0.5f * (f.p1y + f.p2y);
        const float l2x = 0.5f * (l1x + hx),      l2y = 0.5f * (l1y + hy);
        const float r2x = 0.5f * (f.p2x + f.p3x), r2y = 0.5f * (f.p2y + f.p3y);
        const float r1x = 0.5f * (hx + r2x),      r1y = 0.5f * (hy + r2y);
        const float mx  = 0.5f * (l2x + r1x),     my  = 0.5f * (l2y + r1y);
        stack[sp++] = {mx, my, r1x, r1y, r2x, r2y, f.p3x, f.p3y, f.depth + 1u};
        stack[sp++] = {f.p0x, f.p0y, l1x, l1y, l2x, l2y, mx, my, f.depth + 1u};
    }
}

void slug_hb_move_to(hb_draw_funcs_t*, void* draw_data, hb_draw_state_t*, float to_x, float to_y, void*) {
    auto* d = static_cast<SlugHbDrawCtx*>(draw_data);
    if (d->subpath_open && (std::fabs(d->cur_x - d->start_x) > 1e-4f || std::fabs(d->cur_y - d->start_y) > 1e-4f)) {
        slug_hb_emit_line(d, d->cur_x, d->cur_y, d->start_x, d->start_y);
    }
    d->start_x = d->cur_x = to_x;
    d->start_y = d->cur_y = to_y;
    d->subpath_open = true;
}

void slug_hb_line_to(hb_draw_funcs_t*, void* draw_data, hb_draw_state_t*, float to_x, float to_y, void*) {
    auto* d = static_cast<SlugHbDrawCtx*>(draw_data);
    slug_hb_emit_line(d, d->cur_x, d->cur_y, to_x, to_y);
    d->cur_x = to_x;
    d->cur_y = to_y;
}

void slug_hb_quadratic_to(hb_draw_funcs_t*, void* draw_data, hb_draw_state_t*, float cx, float cy, float to_x, float to_y, void*) {
    auto* d = static_cast<SlugHbDrawCtx*>(draw_data);
    slug_hb_push_raw(d, SlugRawCurve{d->cur_x, d->cur_y, cx, cy, to_x, to_y});
    d->cur_x = to_x;
    d->cur_y = to_y;
}

void slug_hb_cubic_to(
    hb_draw_funcs_t*, void* draw_data, hb_draw_state_t*,
    float c1x, float c1y, float c2x, float c2y, float to_x, float to_y, void*)
{
    auto* d = static_cast<SlugHbDrawCtx*>(draw_data);
    slug_hb_emit_cubic(d, d->cur_x, d->cur_y, c1x, c1y, c2x, c2y, to_x, to_y);
    d->cur_x = to_x;
    d->cur_y = to_y;
}

void slug_hb_close_path(hb_draw_funcs_t*, void* draw_data, hb_draw_state_t*, void*) {
    auto* d = static_cast<SlugHbDrawCtx*>(draw_data);
    if (d->subpath_open) {
        if (std::fabs(d->cur_x - d->start_x) > 1e-4f || std::fabs(d->cur_y - d->start_y) > 1e-4f) {
            slug_hb_emit_line(d, d->cur_x, d->cur_y, d->start_x, d->start_y);
        }
        d->cur_x = d->start_x;
        d->cur_y = d->start_y;
        d->subpath_open = false;
    }
}

hb_draw_funcs_t* slug_hb_draw_funcs() noexcept {
    static hb_draw_funcs_t* s_funcs = []() noexcept -> hb_draw_funcs_t* {
        hb_draw_funcs_t* df = hb_draw_funcs_create();
        if (!df) return nullptr;
        hb_draw_funcs_set_move_to_func(df, slug_hb_move_to, nullptr, nullptr);
        hb_draw_funcs_set_line_to_func(df, slug_hb_line_to, nullptr, nullptr);
        hb_draw_funcs_set_quadratic_to_func(df, slug_hb_quadratic_to, nullptr, nullptr);
        hb_draw_funcs_set_cubic_to_func(df, slug_hb_cubic_to, nullptr, nullptr);
        hb_draw_funcs_set_close_path_func(df, slug_hb_close_path, nullptr, nullptr);
        hb_draw_funcs_make_immutable(df);
        return df;
    }();
    return s_funcs;
}

} // namespace

SlugGlyphEntry slug_get_glyph(FontAtlas* atlas, uint16_t slot_idx, uint32_t glyph_id) noexcept {
    if (!atlas || !atlas->font_valid ||
        slot_idx >= atlas->slot_cap || !atlas->slots[slot_idx].loaded) {
        return {};
    }
    if (!atlas->slug_glyphs && !ensure_slug_cpu_tables(atlas)) {
        return {};
    }

    FontSlot& slot = atlas->slots[slot_idx];
    if (!slot.has_outlines) return {};
    const uint64_t key =
        (static_cast<uint64_t>(slot_idx + 1u) << 40) |
        (static_cast<uint64_t>(slot.generation) << 32) |
        static_cast<uint64_t>(glyph_id);
    const uint32_t mask = atlas->slug_glyph_cap - 1u;
    uint32_t idx = static_cast<uint32_t>(hash_u64(key)) & mask;
    while (atlas->slug_glyphs[idx].key != 0u) {
        if (atlas->slug_glyphs[idx].key == key) {
            atlas->slug_glyphs[idx].last_used_frame = atlas->current_frame;
            return atlas->slug_glyphs[idx];
        }
        idx = (idx + 1u) & mask;
    }

    SlugGlyphEntry entry = { .key = key, .last_used_frame = atlas->current_frame };
    const size_t raw_mark = atlas->scratch ? atlas->scratch->mark() : 0u;
    SlugRawCurve stack_raw[kStackRawCap];
    const float cubic_tol = std::fmax(0.25f, static_cast<float>(slot.upem) * 0.00025f);
    SlugHbDrawCtx draw_ctx = {
        .atlas = atlas,
        .raw = stack_raw,
        .raw_cap = kStackRawCap,
        .cubic_err_sq_limit = 432.0f * cubic_tol * cubic_tol,
    };

    hb_draw_funcs_t* dfuncs = slot.hb_font ? slug_hb_draw_funcs() : nullptr;
    if (slot.hb_font && dfuncs) {
        hb_font_draw_glyph(slot.hb_font, glyph_id, dfuncs, &draw_ctx);
        if (draw_ctx.subpath_open) {
            if (std::fabs(draw_ctx.cur_x - draw_ctx.start_x) > 1e-4f ||
                std::fabs(draw_ctx.cur_y - draw_ctx.start_y) > 1e-4f)
            {
                slug_hb_emit_line(&draw_ctx, draw_ctx.cur_x, draw_ctx.cur_y, draw_ctx.start_x, draw_ctx.start_y);
            }
            draw_ctx.subpath_open = false;
        }
    } else if (slot.font_info.data) {
        stbtt_vertex* verts = nullptr;
        const int nverts = stbtt_GetGlyphShape(&slot.font_info, static_cast<int>(glyph_id), &verts);
        if (nverts > 0 && verts) {
            float cur_x = 0.0f;
            float cur_y = 0.0f;
            for (int i = 0; i < nverts; ++i) {
                const stbtt_vertex& v = verts[i];
                const float vx = static_cast<float>(v.x);
                const float vy = static_cast<float>(v.y);
                if (v.type == STBTT_vmove) {
                    cur_x = vx;
                    cur_y = vy;
                } else if (v.type == STBTT_vline) {
                    slug_hb_emit_line(&draw_ctx, cur_x, cur_y, vx, vy);
                    cur_x = vx;
                    cur_y = vy;
                } else if (v.type == STBTT_vcurve) {
                    slug_hb_push_raw(&draw_ctx, SlugRawCurve{
                        cur_x, cur_y,
                        static_cast<float>(v.cx), static_cast<float>(v.cy),
                        vx, vy,
                    });
                    cur_x = vx;
                    cur_y = vy;
                } else if (v.type == STBTT_vcubic) {
                    slug_hb_emit_cubic(&draw_ctx, cur_x, cur_y,
                        static_cast<float>(v.cx), static_cast<float>(v.cy),
                        static_cast<float>(v.cx1), static_cast<float>(v.cy1),
                        vx, vy);
                    cur_x = vx;
                    cur_y = vy;
                }
            }
        }
        if (verts) stbtt_FreeShape(&slot.font_info, verts);
    }

    const SlugRawCurve* raw = draw_ctx.raw;
    const uint32_t raw_count = draw_ctx.raw_count;
    const bool raw_oom = draw_ctx.raw_oom;

    float min_x = 0.0f, min_y = 0.0f, max_x = 0.0f, max_y = 0.0f;
    if (raw_count > 0u) {
        min_x = max_x = raw[0].p1x;
        min_y = max_y = raw[0].p1y;
        auto accum_pt = [&](float x, float y) noexcept {
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
        };
        for (uint32_t i = 0u; i < raw_count; ++i) {
            accum_pt(raw[i].p1x, raw[i].p1y);
            accum_pt(raw[i].p2x, raw[i].p2y);
            accum_pt(raw[i].p3x, raw[i].p3y);
        }
        if (slot.hb_font) {
            hb_glyph_extents_t ext = {};
            if (hb_font_get_glyph_extents(slot.hb_font, glyph_id, &ext) && ext.width > 0 && ext.height < 0) {
                accum_pt(static_cast<float>(ext.x_bearing), static_cast<float>(ext.y_bearing));
                accum_pt(static_cast<float>(ext.x_bearing + ext.width), static_cast<float>(ext.y_bearing + ext.height));
            }
        }
    }

    const float span_x = max_x - min_x;
    const float span_y = max_y - min_y;
    const CompiledSlugShape compiled = raw_oom
        ? CompiledSlugShape{}
        : compile_slug_contours(atlas, raw, raw_count, min_x, min_y, span_x, span_y);
    if (compiled.has_outline) {
        entry.min_x_em = min_x;
        entry.min_y_em = min_y;
        entry.max_x_em = max_x;
        entry.max_y_em = max_y;
        entry.band_offset = compiled.band_offset;
        entry.num_hbands = compiled.num_hbands;
        entry.num_vbands = compiled.num_vbands;
        entry.has_outline = true;
    }
    if (draw_ctx.raw_heap) std::free(draw_ctx.raw);
    if (atlas->scratch) atlas->scratch->rewind(raw_mark);

    // Never poison atlas->slug_glyphs on a transient compile/allocation failure.
    if (raw_oom || (raw_count > 0u && span_x >= 1e-3f && span_y >= 1e-3f && !compiled.has_outline)) {
        return entry;
    }

    if ((atlas->slug_glyph_count + 1u) * 4u >= atlas->slug_glyph_cap * 3u && slug_glyph_rehash(atlas)) {
        const uint32_t nmask = atlas->slug_glyph_cap - 1u;
        idx = static_cast<uint32_t>(hash_u64(key)) & nmask;
        while (atlas->slug_glyphs[idx].key != 0u) {
            idx = (idx + 1u) & nmask;
        }
    }
    atlas->slug_glyphs[idx] = entry;
    ++atlas->slug_glyph_count;
    return entry;
}

namespace {

bool slug_copy_shape_into(
    const SlugCurveGpu* old_curves,
    uint32_t old_curve_count,
    const SlugBandEntryGpu* old_bands,
    uint32_t old_band_count,
    uint32_t old_band_offset,
    uint16_t num_hb,
    uint16_t num_vb,
    SlugCurveGpu** new_curves,
    uint32_t* new_curve_count,
    uint32_t* new_curve_cap,
    SlugBandEntryGpu** new_bands,
    uint32_t* new_band_count,
    uint32_t* new_band_cap,
    uint32_t* out_band_offset) noexcept
{
    const uint32_t total_bands = uint32_t(num_hb) + uint32_t(num_vb);
    if (total_bands == 0u || old_band_offset + total_bands > old_band_count) return false;
    uint32_t min_c = UINT32_MAX;
    uint32_t max_c = 0u;
    uint32_t total_items = 0u;
    for (uint32_t b = 0u; b < total_bands; ++b) {
        const SlugBandEntryGpu hdr = old_bands[old_band_offset + b];
        if (old_band_offset + hdr.y + hdr.x > old_band_count) return false;
        total_items += hdr.x;
        for (uint32_t k = 0u; k < hdr.x; ++k) {
            const uint32_t ci = old_bands[old_band_offset + hdr.y + k].x;
            if (ci >= old_curve_count) return false;
            if (ci < min_c) min_c = ci;
            if (ci > max_c) max_c = ci;
        }
    }
    if (min_c > max_c) return false;
    const uint32_t num_c = max_c - min_c + 1u;
    if (!ensure_array_cap(new_curves, new_curve_cap, *new_curve_count + num_c) ||
        !ensure_array_cap(new_bands, new_band_cap, *new_band_count + total_bands + total_items))
    {
        return false;
    }
    const uint32_t dst_c_base = *new_curve_count;
    std::memcpy(*new_curves + dst_c_base, old_curves + min_c, size_t(num_c) * sizeof(SlugCurveGpu));
    *new_curve_count += num_c;

    const uint32_t dst_b_off = *new_band_count;
    *new_band_count += total_bands;
    for (uint32_t b = 0u; b < total_bands; ++b) {
        const SlugBandEntryGpu hdr = old_bands[old_band_offset + b];
        const uint32_t rel = *new_band_count - dst_b_off;
        (*new_bands)[dst_b_off + b] = SlugBandEntryGpu{ hdr.x, rel, 0u, 0u };
        for (uint32_t k = 0u; k < hdr.x; ++k) {
            const uint32_t ci = old_bands[old_band_offset + hdr.y + k].x;
            (*new_bands)[(*new_band_count)++] = SlugBandEntryGpu{ dst_c_base + (ci - min_c), 0u, 0u, 0u };
        }
    }
    *out_band_offset = dst_b_off;
    return true;
}

} // namespace

void maybe_gc_slug_cache(Context* ctx) noexcept {
    if (!ctx || ctx->prim_count != 0u || ctx->filter_prim_count != 0u) return;
    FontAtlas& a = ctx->atlas;
    constexpr size_t kSlugStaticHighWaterBytes = 32u * 1024u * 1024u;
    const size_t total_bytes =
        size_t(a.slug_curve_count) * sizeof(SlugCurveGpu) +
        size_t(a.slug_band_count) * sizeof(SlugBandEntryGpu);
    if (total_bytes <= kSlugStaticHighWaterBytes || !a.slug_curves || !a.slug_bands) return;

    SlugCurveGpu* new_curves = static_cast<SlugCurveGpu*>(std::malloc(size_t(kInitialSlugCurveCap) * sizeof(SlugCurveGpu)));
    SlugBandEntryGpu* new_bands = static_cast<SlugBandEntryGpu*>(std::malloc(size_t(kInitialSlugBandCap) * sizeof(SlugBandEntryGpu)));
    SlugGlyphEntry* new_tbl = (a.slug_glyph_cap > 0u)
        ? static_cast<SlugGlyphEntry*>(std::calloc(a.slug_glyph_cap, sizeof(SlugGlyphEntry)))
        : nullptr;
    if (!new_curves || !new_bands || (a.slug_glyph_cap > 0u && !new_tbl)) {
        std::free(new_curves);
        std::free(new_bands);
        std::free(new_tbl);
        return;
    }
    struct StagedIconLayerOffset {
        uint32_t icon_idx;
        uint8_t layer_idx;
        uint32_t band_offset;
    };
    uint32_t icon_layer_total = 0u;
    for (uint32_t ii = 0u; ii < a.icon_cap; ++ii) {
        const auto& ic = a.icons[ii];
        if (!ic.loaded) continue;
        for (uint8_t li = 0u; li < ic.layer_count; ++li) {
            if (ic.layers[li].has_outline) ++icon_layer_total;
        }
    }
    StagedIconLayerOffset* staged_icons = icon_layer_total > 0u
        ? static_cast<StagedIconLayerOffset*>(std::malloc(size_t(icon_layer_total) * sizeof(StagedIconLayerOffset)))
        : nullptr;
    if (icon_layer_total > 0u && !staged_icons) {
        std::free(new_curves);
        std::free(new_bands);
        std::free(new_tbl);
        return;
    }
    uint32_t staged_icon_count = 0u;
    uint32_t new_curve_count = 0u, new_curve_cap = kInitialSlugCurveCap;
    uint32_t new_band_count = 0u, new_band_cap = kInitialSlugBandCap;

    bool ok = true;
    for (uint32_t ii = 0u; ii < a.icon_cap && ok; ++ii) {
        const auto& ic = a.icons[ii];
        if (!ic.loaded) continue;
        for (uint8_t li = 0u; li < ic.layer_count && ok; ++li) {
            const auto& ly = ic.layers[li];
            if (!ly.has_outline) continue;
            uint32_t next_off = 0u;
            if (!slug_copy_shape_into(
                    a.slug_curves, a.slug_curve_count, a.slug_bands, a.slug_band_count,
                    ly.band_offset, ly.num_hbands, ly.num_vbands,
                    &new_curves, &new_curve_count, &new_curve_cap,
                    &new_bands, &new_band_count, &new_band_cap, &next_off))
            {
                ok = false;
                break;
            }
            staged_icons[staged_icon_count++] = StagedIconLayerOffset{ ii, li, next_off };
        }
    }

    // 2. Keep only recently used glyphs (< 120 cold frames, tightening to < 8 if still > 24 MiB).
    uint32_t kept = 0u;
    if (a.slug_glyph_cap > 0u && a.slug_glyphs) {
        const uint32_t mask = a.slug_glyph_cap - 1u;
        const uint32_t cur_frame = a.current_frame;
        const uint32_t cold_window = 120u;
        for (uint32_t i = 0u; i < a.slug_glyph_cap && ok; ++i) {
            SlugGlyphEntry e = a.slug_glyphs[i];
            if (e.key == 0u) continue;
            if (e.last_used_frame + cold_window < cur_frame) continue;
            if (e.has_outline) {
                const size_t used_now = size_t(new_curve_count) * sizeof(SlugCurveGpu) +
                                        size_t(new_band_count) * sizeof(SlugBandEntryGpu);
                if (used_now > (24u * 1024u * 1024u) && e.last_used_frame + 8u < cur_frame) continue;
                uint32_t next_off = 0u;
                if (!slug_copy_shape_into(
                        a.slug_curves, a.slug_curve_count, a.slug_bands, a.slug_band_count,
                        e.band_offset, e.num_hbands, e.num_vbands,
                        &new_curves, &new_curve_count, &new_curve_cap,
                        &new_bands, &new_band_count, &new_band_cap, &next_off))
                {
                    ok = false;
                    break;
                }
                e.band_offset = next_off;
            }
            uint32_t j = static_cast<uint32_t>(hash_u64(e.key)) & mask;
            while (new_tbl[j].key != 0u) j = (j + 1u) & mask;
            new_tbl[j] = e;
            ++kept;
        }
    }

    if (!ok) {
        std::free(staged_icons);
        std::free(new_curves);
        std::free(new_bands);
        std::free(new_tbl);
        return;
    }

    for (uint32_t si = 0u; si < staged_icon_count; ++si) {
        a.icons[staged_icons[si].icon_idx].layers[staged_icons[si].layer_idx].band_offset = staged_icons[si].band_offset;
    }
    std::free(staged_icons);
    std::free(a.slug_curves);
    std::free(a.slug_bands);
    if (a.slug_glyph_cap > 0u) {
        std::free(a.slug_glyphs);
        a.slug_glyphs = new_tbl;
        a.slug_glyph_count = kept;
    }
    a.slug_curves = new_curves;
    a.slug_curve_count = new_curve_count;
    a.slug_curve_cap = new_curve_cap;
    a.slug_bands = new_bands;
    a.slug_band_count = new_band_count;
    a.slug_band_cap = new_band_cap;
    a.uploaded_slug_curves = 0u;
    a.uploaded_slug_bands = 0u;
    ++a.uv_epoch;
    if (ctx->trace_enabled) ++ctx->trace_atlas_evictions;
}

namespace {

bool wants_emoji(const char* utf8, uint32_t len) noexcept {
    const char* p=utf8;const char* end=utf8+len;bool emoji=false;
    while(p<end) {
        const uint32_t cp=next_utf8_codepoint(p,end);
        if(cp==0xFE0E)return false;
        if(cp==0xFE0F||cp==0x20E3||(cp>=0x1F000u&&cp<=0x1FAFFu)||(cp>=0x2600u&&cp<=0x27BFu))emoji=true;
    }
    return emoji;
}
#if defined(_WIN32) || !defined(__APPLE__)
bool fallback_miss_contains(const FontAtlas* atlas, uint32_t cp) noexcept {
    if (cp == 0u || atlas->fallback_miss_count == 0u) return false;
    constexpr uint32_t mask = FontAtlas::kFallbackMissCap - 1u;
    uint32_t idx = hash_u32(cp) & mask;
    for (uint32_t probe = 0u; probe < FontAtlas::kFallbackMissCap; ++probe) {
        const uint32_t cur = atlas->fallback_miss_cps[idx];
        if (cur == 0u) return false;
        if (cur == cp) return true;
        idx = (idx + 1u) & mask;
    }
    return false;
}

void fallback_miss_insert(FontAtlas* atlas, uint32_t cp) noexcept {
    if (cp == 0u) return;
    if (atlas->fallback_miss_count >= (FontAtlas::kFallbackMissCap * 3u) / 4u) {
        std::fill_n(atlas->fallback_miss_cps, FontAtlas::kFallbackMissCap, 0u);
        atlas->fallback_miss_count = 0u;
    }
    constexpr uint32_t mask = FontAtlas::kFallbackMissCap - 1u;
    uint32_t idx = hash_u32(cp) & mask;
    for (uint32_t probe = 0u; probe < FontAtlas::kFallbackMissCap; ++probe) {
        uint32_t& cur = atlas->fallback_miss_cps[idx];
        if (cur == cp) return;
        if (cur == 0u) {
            cur = cp;
            ++atlas->fallback_miss_count;
            return;
        }
        idx = (idx + 1u) & mask;
    }
}

#if defined(_WIN32)
class EtchDWriteFallbackSource final : public IDWriteTextAnalysisSource {
public:
    EtchDWriteFallbackSource(const wchar_t* text, UINT32 len, const wchar_t* locale) noexcept
        : text_(text), len_(len), locale_(locale) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (!out) return E_POINTER;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWriteTextAnalysisSource)) {
            *out = static_cast<IDWriteTextAnalysisSource*>(this);
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1u; }
    ULONG STDMETHODCALLTYPE Release() override { return 1u; }

    HRESULT STDMETHODCALLTYPE GetTextAtPosition(UINT32 pos, const WCHAR** out_text, UINT32* out_len) override {
        if (pos >= len_) {
            *out_text = nullptr;
            *out_len = 0u;
        } else {
            *out_text = text_ + pos;
            *out_len = len_ - pos;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTextBeforePosition(UINT32 pos, const WCHAR** out_text, UINT32* out_len) override {
        if (pos == 0u || pos > len_) {
            *out_text = nullptr;
            *out_len = 0u;
        } else {
            *out_text = text_;
            *out_len = pos;
        }
        return S_OK;
    }
    DWRITE_READING_DIRECTION STDMETHODCALLTYPE GetParagraphReadingDirection() override {
        return DWRITE_READING_DIRECTION_LEFT_TO_RIGHT;
    }
    HRESULT STDMETHODCALLTYPE GetLocaleName(UINT32 pos, UINT32* out_len, const WCHAR** out_locale) override {
        *out_len = (pos < len_) ? (len_ - pos) : 0u;
        *out_locale = locale_;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNumberSubstitution(UINT32 pos, UINT32* out_len, IDWriteNumberSubstitution** out_sub) override {
        *out_len = (pos < len_) ? (len_ - pos) : 0u;
        *out_sub = nullptr;
        return S_OK;
    }

private:
    const wchar_t* text_;
    UINT32 len_;
    const wchar_t* locale_;
};

uint16_t try_load_os_fallback_for_codepoint(FontAtlas* atlas, uint32_t cp, const char* locale) noexcept {
    if (cp < 0x80u || fallback_miss_contains(atlas, cp)) return kInvalidFont;
    IDWriteFactory* factory = ensure_dwrite_factory(atlas);
    if (!factory) {
        fallback_miss_insert(atlas, cp);
        return kInvalidFont;
    }
    IDWriteFactory2* factory2 = nullptr;
    if (FAILED(factory->QueryInterface(__uuidof(IDWriteFactory2), reinterpret_cast<void**>(&factory2))) || !factory2) {
        fallback_miss_insert(atlas, cp);
        return kInvalidFont;
    }
    IDWriteFontFallback* fallback = nullptr;
    IDWriteFontCollection* collection = nullptr;
    uint16_t result_slot = kInvalidFont;
    if (SUCCEEDED(factory2->GetSystemFontFallback(&fallback)) && fallback &&
        SUCCEEDED(factory->GetSystemFontCollection(&collection, FALSE)) && collection)
    {
        wchar_t utf16[2] = {};
        UINT32 utf16_len = 0u;
        if (cp <= 0xFFFFu) {
            utf16[0] = static_cast<wchar_t>(cp);
            utf16_len = 1u;
        } else if (cp <= 0x10FFFFu) {
            const uint32_t u = cp - 0x10000u;
            utf16[0] = static_cast<wchar_t>(0xD800u + (u >> 10));
            utf16[1] = static_cast<wchar_t>(0xDC00u + (u & 0x3FFu));
            utf16_len = 2u;
        }
        wchar_t wloc[32] = L"en-US";
        if (locale && locale[0] != '\0') {
            const int n = MultiByteToWideChar(CP_UTF8, 0u, locale, -1, wloc, 32);
            if (n <= 0) std::memcpy(wloc, L"en-US", sizeof(L"en-US"));
        }
        if (utf16_len > 0u) {
            EtchDWriteFallbackSource src(utf16, utf16_len, wloc);
            UINT32 mapped_len = 0u;
            IDWriteFont* mapped_font = nullptr;
            FLOAT scale = 1.0f;
            if (SUCCEEDED(fallback->MapCharacters(
                    &src, 0u, utf16_len, collection, nullptr,
                    DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    &mapped_len, &mapped_font, &scale)) &&
                mapped_font)
            {
                IDWriteFontFace* face = nullptr;
                if (SUCCEEDED(mapped_font->CreateFontFace(&face)) && face) {
                    const int32_t face_index = static_cast<int32_t>(face->GetIndex());
                    UINT32 file_count = 0u;
                    if (SUCCEEDED(face->GetFiles(&file_count, nullptr)) && file_count == 1u) {
                        IDWriteFontFile* font_file = nullptr;
                        if (SUCCEEDED(face->GetFiles(&file_count, &font_file)) && font_file) {
                            IDWriteFontFileLoader* loader = nullptr;
                            if (SUCCEEDED(font_file->GetLoader(&loader)) && loader) {
                                IDWriteLocalFontFileLoader* local_loader = nullptr;
                                if (SUCCEEDED(loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader),
                                        reinterpret_cast<void**>(&local_loader))) && local_loader)
                                {
                                    const void* ref_key = nullptr;
                                    UINT32 ref_key_size = 0u;
                                    UINT32 path_len = 0u;
                                    if (SUCCEEDED(font_file->GetReferenceKey(&ref_key, &ref_key_size)) &&
                                        SUCCEEDED(local_loader->GetFilePathLengthFromKey(ref_key, ref_key_size, &path_len)) &&
                                        path_len > 0u && path_len < 1020u)
                                    {
                                        wchar_t wpath[1024] = {};
                                        if (SUCCEEDED(local_loader->GetFilePathFromKey(ref_key, ref_key_size, wpath, path_len + 1u))) {
                                            char path[1024] = {};
                                            const int utf8_len = WideCharToMultiByte(
                                                CP_UTF8, 0u, wpath, -1, path, static_cast<int>(sizeof(path)), nullptr, nullptr);
                                            if (utf8_len > 1) {
                                                const uint64_t sh = hash_font_path(path, face_index);
                                                hb_codepoint_t dummy = 0u;
                                                bool already_loaded = false;
                                                for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
                                                    if (atlas->slots[i].loaded && atlas->slots[i].source_hash == sh) {
                                                        already_loaded = true;
                                                        if (hb_font_get_nominal_glyph(atlas->slots[i].hb_font, cp, &dummy)) {
                                                            result_slot = i;
                                                        }
                                                        break;
                                                    }
                                                }
                                                if (!already_loaded) {
                                                    const uint16_t free_slot = resolve_target_font_slot(atlas, kInvalidFont);
                                                    if (free_slot != kInvalidFont &&
                                                        try_load_font_file_into_slot(atlas, free_slot, path, face_index))
                                                    {
                                                        rebuild_fallback_order(atlas);
                                                        if (hb_font_get_nominal_glyph(atlas->slots[free_slot].hb_font, cp, &dummy)) {
                                                            result_slot = free_slot;
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                    local_loader->Release();
                                }
                                loader->Release();
                            }
                            font_file->Release();
                        }
                    }
                    face->Release();
                }
                mapped_font->Release();
            }
        }
    }
    if (collection) collection->Release();
    if (fallback) fallback->Release();
    factory2->Release();
    if (result_slot == kInvalidFont) {
        fallback_miss_insert(atlas, cp);
    }
    return result_slot;
}
#elif defined(__ANDROID__)
uint16_t try_load_os_fallback_for_codepoint(FontAtlas* atlas, uint32_t cp, const char* locale) noexcept {
    if (cp < 0x80u || fallback_miss_contains(atlas, cp)) return kInvalidFont;
    struct AndroidFontMatcher;
    struct AndroidMatcherFuncs {
        bool probed = false;
        void* lib = nullptr;
        AndroidFontMatcher* (*create)() = nullptr;
        void (*destroy)(AndroidFontMatcher*) = nullptr;
        void (*set_locales)(AndroidFontMatcher*, const char*) = nullptr;
        AndroidSystemFont* (*match)(const AndroidFontMatcher*, const char*, const uint16_t*, uint32_t, uint32_t*) = nullptr;
        const char* (*get_path)(const AndroidSystemFont*) = nullptr;
        size_t (*get_index)(const AndroidSystemFont*) = nullptr;
        void (*font_close)(AndroidSystemFont*) = nullptr;
    };
    static AndroidMatcherFuncs am = {};
    if (!am.probed) {
        am.probed = true;
        am.lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
        if (am.lib) {
            am.create = reinterpret_cast<AndroidFontMatcher* (*)()>(dlsym(am.lib, "AFontMatcher_create"));
            am.destroy = reinterpret_cast<void (*)(AndroidFontMatcher*)>(dlsym(am.lib, "AFontMatcher_destroy"));
            am.set_locales = reinterpret_cast<void (*)(AndroidFontMatcher*, const char*)>(dlsym(am.lib, "AFontMatcher_setLocales"));
            am.match = reinterpret_cast<AndroidSystemFont* (*)(const AndroidFontMatcher*, const char*, const uint16_t*, uint32_t, uint32_t*)>(
                dlsym(am.lib, "AFontMatcher_match"));
            am.get_path = reinterpret_cast<const char* (*)(const AndroidSystemFont*)>(dlsym(am.lib, "AFont_getFontFilePath"));
            am.get_index = reinterpret_cast<size_t (*)(const AndroidSystemFont*)>(dlsym(am.lib, "AFont_getCollectionIndex"));
            am.font_close = reinterpret_cast<void (*)(AndroidSystemFont*)>(dlsym(am.lib, "AFont_close"));
        }
    }
    if (!am.create || !am.destroy || !am.match || !am.get_path || !am.get_index || !am.font_close) {
        fallback_miss_insert(atlas, cp);
        return kInvalidFont;
    }
    uint16_t utf16[2] = {};
    uint32_t utf16_len = 0u;
    if (cp <= 0xFFFFu) {
        utf16[0] = static_cast<uint16_t>(cp);
        utf16_len = 1u;
    } else if (cp <= 0x10FFFFu) {
        const uint32_t adj = cp - 0x10000u;
        utf16[0] = static_cast<uint16_t>(0xD800u + (adj >> 10u));
        utf16[1] = static_cast<uint16_t>(0xDC00u + (adj & 0x3FFu));
        utf16_len = 2u;
    } else {
        fallback_miss_insert(atlas, cp);
        return kInvalidFont;
    }
    uint16_t result_slot = kInvalidFont;
    if (AndroidFontMatcher* matcher = am.create()) {
        if (am.set_locales && locale && locale[0] != '\0') {
            am.set_locales(matcher, locale);
        }
        uint32_t run_len = 0u;
        if (AndroidSystemFont* matched = am.match(matcher, "sans-serif", utf16, utf16_len, &run_len)) {
            const char* path = am.get_path(matched);
            const int32_t face_index = static_cast<int32_t>(am.get_index(matched));
            if (path && path[0] != '\0') {
                const uint64_t sh = hash_font_path(path, face_index);
                hb_codepoint_t dummy = 0u;
                bool already_loaded = false;
                for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
                    if (atlas->slots[i].loaded && atlas->slots[i].source_hash == sh) {
                        already_loaded = true;
                        if (hb_font_get_nominal_glyph(atlas->slots[i].hb_font, cp, &dummy)) {
                            result_slot = i;
                        }
                        break;
                    }
                }
                if (!already_loaded) {
                    const uint16_t free_slot = resolve_target_font_slot(atlas, kInvalidFont);
                    if (free_slot != kInvalidFont &&
                        try_load_font_file_into_slot(atlas, free_slot, path, face_index))
                    {
                        rebuild_fallback_order(atlas);
                        if (hb_font_get_nominal_glyph(atlas->slots[free_slot].hb_font, cp, &dummy)) {
                            result_slot = free_slot;
                        }
                    }
                }
            }
            am.font_close(matched);
        }
        am.destroy(matcher);
    }
    if (result_slot == kInvalidFont) {
        fallback_miss_insert(atlas, cp);
    }
    return result_slot;
}
#elif !defined(__APPLE__)
struct LinuxFontconfigApi {
    bool probed = false;
    void* lib = nullptr;
    void* (*init_load)() = nullptr;
    void* (*pat_create)() = nullptr;
    void (*pat_destroy)(void*) = nullptr;
    void* (*cs_create)() = nullptr;
    void (*cs_destroy)(void*) = nullptr;
    int (*cs_add)(void*, uint32_t) = nullptr;
    int (*pat_add_cs)(void*, const char*, const void*) = nullptr;
    int (*pat_add_str)(void*, const char*, const unsigned char*) = nullptr;
    int (*pat_add_int)(void*, const char*, int) = nullptr;
    int (*cfg_subst)(void*, void*, int) = nullptr;
    void (*def_subst)(void*) = nullptr;
    void* (*font_match)(void*, void*, int*) = nullptr;
    int (*pat_get_str)(const void*, const char*, int, unsigned char**) = nullptr;
    int (*pat_get_int)(const void*, const char*, int, int*) = nullptr;
    void* cfg = nullptr;
};
LinuxFontconfigApi& ensure_linux_fontconfig() noexcept {
    static LinuxFontconfigApi fc = {};
    if (!fc.probed) {
        fc.probed = true;
        fc.lib = dlopen("libfontconfig.so.1", RTLD_NOW | RTLD_LOCAL);
        if (fc.lib) {
            fc.init_load   = reinterpret_cast<void* (*)()>(dlsym(fc.lib, "FcInitLoadConfigAndFonts"));
            fc.pat_create  = reinterpret_cast<void* (*)()>(dlsym(fc.lib, "FcPatternCreate"));
            fc.pat_destroy = reinterpret_cast<void (*)(void*)>(dlsym(fc.lib, "FcPatternDestroy"));
            fc.cs_create   = reinterpret_cast<void* (*)()>(dlsym(fc.lib, "FcCharSetCreate"));
            fc.cs_destroy  = reinterpret_cast<void (*)(void*)>(dlsym(fc.lib, "FcCharSetDestroy"));
            fc.cs_add      = reinterpret_cast<int (*)(void*, uint32_t)>(dlsym(fc.lib, "FcCharSetAddChar"));
            fc.pat_add_cs  = reinterpret_cast<int (*)(void*, const char*, const void*)>(dlsym(fc.lib, "FcPatternAddCharSet"));
            fc.pat_add_str = reinterpret_cast<int (*)(void*, const char*, const unsigned char*)>(dlsym(fc.lib, "FcPatternAddString"));
            fc.pat_add_int = reinterpret_cast<int (*)(void*, const char*, int)>(dlsym(fc.lib, "FcPatternAddInteger"));
            fc.cfg_subst   = reinterpret_cast<int (*)(void*, void*, int)>(dlsym(fc.lib, "FcConfigSubstitute"));
            fc.def_subst   = reinterpret_cast<void (*)(void*)>(dlsym(fc.lib, "FcDefaultSubstitute"));
            fc.font_match  = reinterpret_cast<void* (*)(void*, void*, int*)>(dlsym(fc.lib, "FcFontMatch"));
            fc.pat_get_str = reinterpret_cast<int (*)(const void*, const char*, int, unsigned char**)>(dlsym(fc.lib, "FcPatternGetString"));
            fc.pat_get_int = reinterpret_cast<int (*)(const void*, const char*, int, int*)>(dlsym(fc.lib, "FcPatternGetInteger"));
            if (fc.init_load && fc.pat_create && fc.pat_destroy && fc.cs_create && fc.cs_destroy &&
                fc.cs_add && fc.pat_add_cs && fc.pat_add_str && fc.pat_add_int && fc.cfg_subst &&
                fc.def_subst && fc.font_match && fc.pat_get_str && fc.pat_get_int)
            {
                fc.cfg = fc.init_load();
            }
        }
    }
    return fc;
}
uint16_t try_load_os_fallback_for_codepoint(FontAtlas* atlas, uint32_t cp, const char* locale) noexcept {
    if (cp < 0x80u || fallback_miss_contains(atlas, cp)) return kInvalidFont;
    LinuxFontconfigApi& fc = ensure_linux_fontconfig();
    if (!fc.cfg) {
        fallback_miss_insert(atlas, cp);
        return kInvalidFont;
    }
    uint16_t result_slot = kInvalidFont;
    void* pat = fc.pat_create();
    void* cs = fc.cs_create();
    if (pat && cs) {
        fc.cs_add(cs, cp);
        fc.pat_add_cs(pat, "charset", cs);
        if (locale && locale[0] != '\0') {
            fc.pat_add_str(pat, "lang", reinterpret_cast<const unsigned char*>(locale));
        }
        fc.cfg_subst(fc.cfg, pat, 0);
        fc.def_subst(pat);
        int match_res = 0;
        if (void* matched = fc.font_match(fc.cfg, pat, &match_res)) {
            unsigned char* file = nullptr;
            int face_index = 0;
            if (fc.pat_get_str(matched, "file", 0, &file) == 0 && file && file[0] != '\0') {
                (void)fc.pat_get_int(matched, "index", 0, &face_index);
                const char* path = reinterpret_cast<const char*>(file);
                const uint64_t sh = hash_font_path(path, face_index);
                hb_codepoint_t dummy = 0u;
                bool already_loaded = false;
                for (uint16_t i = 0u; i < atlas->slot_cap; ++i) {
                    if (atlas->slots[i].loaded && atlas->slots[i].source_hash == sh) {
                        already_loaded = true;
                        if (hb_font_get_nominal_glyph(atlas->slots[i].hb_font, cp, &dummy)) {
                            result_slot = i;
                        }
                        break;
                    }
                }
                if (!already_loaded) {
                    const uint16_t free_slot = resolve_target_font_slot(atlas, kInvalidFont);
                    if (free_slot != kInvalidFont &&
                        try_load_font_file_into_slot(atlas, free_slot, path, face_index))
                    {
                        rebuild_fallback_order(atlas);
                        if (hb_font_get_nominal_glyph(atlas->slots[free_slot].hb_font, cp, &dummy)) {
                            result_slot = free_slot;
                        }
                    }
                }
            }
            fc.pat_destroy(matched);
        }
    }
    if (cs) fc.cs_destroy(cs);
    if (pat) fc.pat_destroy(pat);
    if (result_slot == kInvalidFont) {
        fallback_miss_insert(atlas, cp);
    }
    return result_slot;
}
#endif
#endif

uint16_t pick_fallback_slot_for_cluster(
    FontAtlas* atlas,
    uint16_t primary_slot,
    const char* utf8,
    uint32_t len,
    const char* locale) noexcept
{
    if (len == 0u) return primary_slot;
    const char* p = utf8;
    const char* end = utf8 + len;
    uint32_t stack_cps[64];
    uint32_t* cps = nullptr;
    size_t cp_mark = 0u;
    bool cp_arena = false;
    bool cp_heap = false;
    if (len <= 64u) {
        cps = stack_cps;
    } else {
        if (atlas->scratch) {
            cp_mark = atlas->scratch->mark();
            cps = atlas->scratch->alloc_uninit<uint32_t>(len);
            cp_arena = (cps != nullptr);
        }
        if (!cps) {
            cps = static_cast<uint32_t*>(std::malloc(size_t(len) * sizeof(uint32_t)));
            cp_heap = (cps != nullptr);
        }
        if (!cps) return primary_slot;
    }
    auto finish = [&](uint16_t res) noexcept -> uint16_t {
        if (cp_arena) atlas->scratch->rewind(cp_mark);
        if (cp_heap) std::free(cps);
        return res;
    };
    uint32_t cp_count = 0u;
    while (p < end) {
        cps[cp_count++] = next_utf8_codepoint(p, end);
    }
    if (cp_count == 0u) {
        return finish(primary_slot);
    }
    bool emoji = false, text_presentation = false;
    for (uint32_t i=0;i<cp_count;++i) { const uint32_t cp=cps[i]; if(cp==0xFE0E)text_presentation=true; if(cp==0xFE0F||cp==0x20E3||cp>=0x1F000||(cp>=0x2600&&cp<=0x27BF))emoji=true; }
    if (emoji && !text_presentation) {
        if (!atlas->emoji_fallback_probed) ensure_emoji_fallback_loaded(atlas);
        for (uint32_t fi=0;fi<atlas->fallback_count;++fi) {
            const uint16_t idx=atlas->fallback_order[fi]; const auto& slot=atlas->slots[idx];
            if(!slot.has_color_emoji)continue;
            bool covers=true; hb_codepoint_t glyph=0;
            for(uint32_t i=0;i<cp_count;++i) if(cps[i]!=0xFE0F&&cps[i]!=0x200D&&!hb_font_get_nominal_glyph(slot.hb_font,cps[i],&glyph)){covers=false;break;}
            if(covers)return finish(idx);
        }
    }
    hb_codepoint_t dummy = 0u;
    if (!(emoji && !text_presentation)) {
        uint16_t pref_chain[16] = {};
        uint32_t pref_count = 0u;
        uint16_t cur = atlas->slots[primary_slot].preferred_fallback;
        while (pref_count < 16u && cur < atlas->slot_cap && cur != primary_slot) {
            bool seen = false;
            for (uint32_t pi = 0u; pi < pref_count; ++pi) {
                if (pref_chain[pi] == cur) {
                    seen = true;
                    break;
                }
            }
            if (seen || !atlas->slots[cur].loaded) {
                break;
            }
            pref_chain[pref_count++] = cur;
            cur = atlas->slots[cur].preferred_fallback;
        }
        for (uint32_t pi = 0u; pi < pref_count; ++pi) {
            const uint16_t s = pref_chain[pi];
            bool covers_all = true;
            for (uint32_t ci = 0u; ci < cp_count; ++ci) {
                if (!hb_font_get_nominal_glyph(atlas->slots[s].hb_font, cps[ci], &dummy)) {
                    covers_all = false;
                    break;
                }
            }
            if (covers_all) {
                return finish(s);
            }
        }
        for (uint32_t pi = 0u; pi < pref_count; ++pi) {
            const uint16_t s = pref_chain[pi];
            if (hb_font_get_nominal_glyph(atlas->slots[s].hb_font, cps[0], &dummy)) {
                return finish(s);
            }
        }
    }
    auto search_loaded_fallbacks = [&]() noexcept -> uint16_t {
        for (uint32_t fi = 0u; fi < atlas->fallback_count; ++fi) {
            const uint16_t s = atlas->fallback_order[fi];
            if (s == primary_slot || !atlas->slots[s].loaded) {
                continue;
            }
            bool covers_all = true;
            for (uint32_t ci = 0u; ci < cp_count; ++ci) {
                if (!hb_font_get_nominal_glyph(atlas->slots[s].hb_font, cps[ci], &dummy)) {
                    covers_all = false;
                    break;
                }
            }
            if (covers_all) {
                return s;
            }
        }
        for (uint32_t fi = 0u; fi < atlas->fallback_count; ++fi) {
            const uint16_t s = atlas->fallback_order[fi];
            if (s == primary_slot || !atlas->slots[s].loaded) {
                continue;
            }
            if (hb_font_get_nominal_glyph(atlas->slots[s].hb_font, cps[0], &dummy)) {
                return s;
            }
        }
        return kInvalidFont;
    };
    const uint16_t found = search_loaded_fallbacks();
    if (found != kInvalidFont) return finish(found);
    if (!atlas->emoji_fallback_probed) {
        ensure_emoji_fallback_loaded(atlas);
        const uint16_t found_emoji = search_loaded_fallbacks();
        if (found_emoji != kInvalidFont) return finish(found_emoji);
    }
#if defined(_WIN32) || !defined(__APPLE__)
    for (uint32_t ci = 0u; ci < cp_count; ++ci) {
        const uint32_t cp = cps[ci];
        if (cp < 0x80u) continue;
        if (hb_font_get_nominal_glyph(atlas->slots[primary_slot].hb_font, cp, &dummy)) continue;
        const uint16_t dyn_slot = try_load_os_fallback_for_codepoint(atlas, cp, locale);
        if (dyn_slot != kInvalidFont) {
            const uint16_t found_dyn = search_loaded_fallbacks();
            return finish(found_dyn != kInvalidFont ? found_dyn : dyn_slot);
        }
    }
#else
    (void)locale;
#endif
    return finish(primary_slot);
}

std::span<const ShapedGlyph> store_shaped_glyphs(
    Context* ctx,
    const ShapedGlyph* src,
    uint32_t count) noexcept
{
    if (count == 0u) {
        return {};
    }
    ShapedGlyph* out = ctx->frame_arena.alloc_uninit<ShapedGlyph>(count);
    if (!out) {
        return {};
    }
    std::memcpy(out, src, size_t(count) * sizeof(ShapedGlyph));
    return std::span<const ShapedGlyph>(out, count);
}

uint32_t build_hb_features(const Context* ctx, const FontSlot& primary, hb_feature_t* out, uint32_t cap) noexcept {
    uint32_t count = 0u;
    auto set_feat = [&](hb_tag_t tag, uint32_t value) noexcept {
        if (tag == 0u) return;
        for (uint32_t i = 0u; i < count; ++i) {
            if (out[i].tag == tag) {
                out[i].value = value;
                return;
            }
        }
        if (count < cap) {
            out[count++] = hb_feature_t{ tag, value, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END };
        }
    };
    set_feat(HB_TAG('k', 'e', 'r', 'n'), 1u);
    set_feat(HB_TAG('l', 'i', 'g', 'a'), 1u);
    set_feat(HB_TAG('c', 'a', 'l', 't'), 1u);
    if (primary.tabular_numbers) {
        set_feat(HB_TAG('t', 'n', 'u', 'm'), 1u);
    }
    const uint32_t def_n = primary.default_feature_count <= 8u ? primary.default_feature_count : 8u;
    for (uint32_t i = 0u; i < def_n; ++i) {
        set_feat(primary.default_features[i].tag, primary.default_features[i].value);
    }
    const uint32_t flags = ctx ? ctx->active_ot_flags : 0u;
    if (flags != 0u) {
        if (flags & OpenTypeFlag_NoLiga) {
            set_feat(HB_TAG('l', 'i', 'g', 'a'), 0u);
            set_feat(HB_TAG('c', 'a', 'l', 't'), 0u);
        }
        if (flags & OpenTypeFlag_TabularNums)    set_feat(HB_TAG('t', 'n', 'u', 'm'), 1u);
        if (flags & OpenTypeFlag_SlashedZero)    set_feat(HB_TAG('z', 'e', 'r', 'o'), 1u);
        if (flags & OpenTypeFlag_SmallCaps)      set_feat(HB_TAG('s', 'm', 'c', 'p'), 1u);
        if (flags & OpenTypeFlag_OldstyleNums)   set_feat(HB_TAG('o', 'n', 'u', 'm'), 1u);
        if (flags & OpenTypeFlag_Fractions)      set_feat(HB_TAG('f', 'r', 'a', 'c'), 1u);
        if (flags & OpenTypeFlag_StylisticSet01) set_feat(HB_TAG('s', 's', '0', '1'), 1u);
        if (flags & OpenTypeFlag_StylisticSet02) set_feat(HB_TAG('s', 's', '0', '2'), 1u);
    }
    if (ctx && ctx->active_ot_features && ctx->active_ot_feature_count > 0u) {
        for (uint32_t i = 0u; i < ctx->active_ot_feature_count; ++i) {
            set_feat(ctx->active_ot_features[i].tag, ctx->active_ot_features[i].value);
        }
    }
    return count;
}

uint32_t build_hb_default_features(const FontSlot& primary, hb_feature_t* out, uint32_t cap, bool force_tnum = false) noexcept {
    uint32_t n = build_hb_features(nullptr, primary, out, cap);
    if (force_tnum && !primary.tabular_numbers) {
        const hb_tag_t tnum = HB_TAG('t', 'n', 'u', 'm');
        for (uint32_t i = 0u; i < n; ++i) {
            if (out[i].tag == tnum) {
                out[i].value = 1u;
                return n;
            }
        }
        if (n < cap) {
            out[n++] = hb_feature_t{tnum, 1u, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END};
        }
    }
    return n;
}

} // namespace

#if defined(__linux__) && !defined(__ANDROID__)
bool linux_fontconfig_find_family(
    Str family_name,
    FontWeight weight,
    char* out_path,
    size_t out_cap,
    int32_t* out_face_index) noexcept
{
    if (out_face_index) *out_face_index = 0;
    if (!family_name.chars || family_name.length == 0u || !out_path || out_cap == 0u) return false;
    LinuxFontconfigApi& fc = ensure_linux_fontconfig();
    if (!fc.cfg) return false;
    char stack_fam[256] = {};
    char* heap_fam = nullptr;
    const char* fam_cstr = stack_fam;
    if (family_name.length < sizeof(stack_fam)) {
        std::memcpy(stack_fam, family_name.chars, family_name.length);
        stack_fam[family_name.length] = '\0';
    } else {
        heap_fam = static_cast<char*>(std::malloc(size_t(family_name.length) + 1u));
        if (!heap_fam) return false;
        std::memcpy(heap_fam, family_name.chars, family_name.length);
        heap_fam[family_name.length] = '\0';
        fam_cstr = heap_fam;
    }
    void* pat = fc.pat_create();
    if (!pat) {
        std::free(heap_fam);
        return false;
    }
    fc.pat_add_str(pat, "family", reinterpret_cast<const unsigned char*>(fam_cstr));
    constexpr int kFcWeightRegular = 80;
    constexpr int kFcWeightMedium = 100;
    constexpr int kFcWeightDemibold = 180;
    constexpr int kFcWeightBold = 200;
    constexpr int kFcSlantRoman = 0;
    constexpr int kFcSlantItalic = 100;
    constexpr int kFcMono = 100;
    int fc_weight = kFcWeightRegular;
    int fc_slant = kFcSlantRoman;
    if (weight == FontWeight::Medium) fc_weight = kFcWeightMedium;
    else if (weight == FontWeight::SemiBold) fc_weight = kFcWeightDemibold;
    else if (weight == FontWeight::Bold) fc_weight = kFcWeightBold;
    else if (weight == FontWeight::Italic) fc_slant = kFcSlantItalic;
    else if (weight == FontWeight::Mono) fc.pat_add_int(pat, "spacing", kFcMono);
    fc.pat_add_int(pat, "weight", fc_weight);
    fc.pat_add_int(pat, "slant", fc_slant);
    fc.cfg_subst(fc.cfg, pat, 0);
    fc.def_subst(pat);
    int match_res = 0;
    void* matched = fc.font_match(fc.cfg, pat, &match_res);
    bool ok = false;
    if (matched) {
        unsigned char* file = nullptr;
        int face_idx = 0;
        if (fc.pat_get_str(matched, "file", 0, &file) == 0 && file && file[0] != '\0') {
            (void)fc.pat_get_int(matched, "index", 0, &face_idx);
            const size_t n = std::strlen(reinterpret_cast<const char*>(file));
            if (n > 0u && n < out_cap) {
                std::memcpy(out_path, file, n + 1u);
                if (out_face_index) *out_face_index = face_idx;
                ok = true;
            }
        }
        fc.pat_destroy(matched);
    }
    fc.pat_destroy(pat);
    std::free(heap_fam);
    return ok;
}
#endif

AsciiFastFont* ensure_ascii_fast_font(Context* ctx, uint16_t slot_idx, bool force_tnum) noexcept {
    if (!ctx || slot_idx >= ctx->atlas.slot_cap) return nullptr;
    FontSlot& slot = ctx->atlas.slots[slot_idx];
    const bool use_tnum_slot = force_tnum && !slot.tabular_numbers;
    AsciiFastFont*& target = use_tnum_slot ? slot.ascii_fast_tnum : slot.ascii_fast;
    if (target) return target;
    auto* af = static_cast<AsciiFastFont*>(std::calloc(1u, sizeof(AsciiFastFont)));
    if (!af) return nullptr;
    af->is_tnum = (force_tnum || slot.tabular_numbers) ? 1u : 0u;
    target = af;
    if (!slot.loaded || !slot.hb_font || !slot.hb_face || slot.has_color_emoji) {
        af->disabled = 1u;
        return af;
    }

    hb_feature_t features[16];
    const uint32_t feat_count = build_hb_default_features(slot, features, 16u, force_tnum);
    hb_buffer_t* tmp = hb_buffer_create();
    if (!tmp) {
        af->disabled = 1u;
        return af;
    }

    hb_codepoint_t nominal_gid[AsciiFastFont::kCount] = {};
    for (uint32_t i = 0u; i < AsciiFastFont::kCount; ++i) {
        const char ch = static_cast<char>(AsciiFastFont::kFirst + i);
        hb_font_get_nominal_glyph(slot.hb_font, static_cast<hb_codepoint_t>(static_cast<uint8_t>(ch)), &nominal_gid[i]);
        hb_buffer_clear_contents(tmp);
        hb_buffer_set_cluster_level(tmp, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
        hb_buffer_add_utf8(tmp, &ch, 1, 0, 1);
        hb_buffer_set_direction(tmp, HB_DIRECTION_LTR);
        hb_buffer_set_script(tmp, HB_SCRIPT_LATIN);
        hb_shape(slot.hb_font, tmp, features, feat_count);
        unsigned int count = 0u;
        const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(tmp, &count);
        const hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(tmp, &count);
        if (count == 1u && infos && pos && infos[0].codepoint != 0u && pos[0].x_offset == 0 && pos[0].y_offset == 0) {
            af->glyph_id[i] = infos[0].codepoint;
            af->adv_fu[i] = pos[0].x_advance;
            af->adv_1px[i] = static_cast<float>(pos[0].x_advance) * slot.scale_1px;
            af->char_class[i] = AsciiCharClass::Simple;
        }
    }
    hb_buffer_destroy(tmp);

    hb_face_t* face = slot.hb_face;
    hb_set_t* lookups = hb_set_create();
    hb_set_t* g_before = hb_set_create();
    hb_set_t* g_input = hb_set_create();
    hb_set_t* g_after = hb_set_create();
    hb_set_t* g_output = hb_set_create();
    hb_set_t* ascii_set = hb_set_create();
    hb_set_t* closure_set = hb_set_create();
    hb_set_t* ctx_unsafe = hb_set_create();
    hb_set_t* liga_glyphs = hb_set_create();
    if (!lookups || !g_before || !g_input || !g_after || !g_output ||
        !ascii_set || !closure_set || !ctx_unsafe || !liga_glyphs)
    {
        if (lookups) hb_set_destroy(lookups);
        if (g_before) hb_set_destroy(g_before);
        if (g_input) hb_set_destroy(g_input);
        if (g_after) hb_set_destroy(g_after);
        if (g_output) hb_set_destroy(g_output);
        if (ascii_set) hb_set_destroy(ascii_set);
        if (closure_set) hb_set_destroy(closure_set);
        if (ctx_unsafe) hb_set_destroy(ctx_unsafe);
        if (liga_glyphs) hb_set_destroy(liga_glyphs);
        af->disabled = 1u;
        return af;
    }

    for (uint32_t i = 0u; i < AsciiFastFont::kCount; ++i) {
        if (nominal_gid[i]) hb_set_add(ascii_set, nominal_gid[i]);
        if (af->glyph_id[i]) hb_set_add(ascii_set, af->glyph_id[i]);
    }
    const unsigned int ascii_pop = hb_set_get_population(ascii_set);

    const auto lookup_can_trigger_on_set = [&](hb_codepoint_t li, const hb_set_t* base_set, unsigned int base_pop, const hb_set_t* out_set) noexcept -> bool {
        // Every GSUB subtable requires at least one input glyph from g_input.
        hb_set_set(closure_set, g_input);
        hb_set_intersect(closure_set, base_set);
        if (hb_set_is_empty(closure_set)) return false;
        hb_set_set(closure_set, base_set);
        hb_ot_layout_lookup_substitute_closure(face, li, closure_set);
        if (hb_set_get_population(closure_set) > base_pop) return true;
        // Also guard against substitutions that output another glyph already inside base_set.
        hb_set_set(closure_set, out_set);
        hb_set_intersect(closure_set, base_set);
        return !hb_set_is_empty(closure_set);
    };

    const auto collect_default_latin_lookups = [&](hb_tag_t table, const hb_tag_t* feat_tags, bool include_required, hb_set_t* out_lookups) noexcept {
        hb_set_clear(out_lookups);
        const hb_tag_t s_tags[2] = { HB_TAG('l', 'a', 't', 'n'), HB_OT_TAG_DEFAULT_SCRIPT };
        unsigned int script_idx = 0u;
        if (!hb_ot_layout_table_select_script(face, table, 2u, s_tags, &script_idx, nullptr)) return;
        unsigned int var_idx = HB_OT_LAYOUT_NO_VARIATIONS_INDEX;
        unsigned int num_coords = 0u;
        const int* coords = hb_font_get_var_coords_normalized(slot.hb_font, &num_coords);
        if (coords && num_coords > 0u) {
            hb_ot_layout_table_find_feature_variations(face, table, coords, num_coords, &var_idx);
        }
        auto add_feature_lookups = [&](unsigned int feat_idx) noexcept {
            unsigned int start = 0u;
            unsigned int buf[64];
            for (;;) {
                unsigned int cnt = 64u;
                hb_ot_layout_feature_with_variations_get_lookups(face, table, feat_idx, var_idx, start, &cnt, buf);
                for (unsigned int k = 0u; k < cnt; ++k) hb_set_add(out_lookups, buf[k]);
                if (cnt < 64u) break;
                start += cnt;
            }
        };
        if (include_required) {
            unsigned int req_idx = HB_OT_LAYOUT_NO_FEATURE_INDEX;
            if (hb_ot_layout_language_get_required_feature_index(face, table, script_idx, HB_OT_LAYOUT_DEFAULT_LANGUAGE_INDEX, &req_idx) &&
                req_idx != HB_OT_LAYOUT_NO_FEATURE_INDEX)
            {
                add_feature_lookups(req_idx);
            }
        }
        for (uint32_t fi = 0u; feat_tags[fi] != HB_TAG_NONE; ++fi) {
            unsigned int feat_idx = HB_OT_LAYOUT_NO_FEATURE_INDEX;
            if (hb_ot_layout_language_find_feature(face, table, script_idx, HB_OT_LAYOUT_DEFAULT_LANGUAGE_INDEX, feat_tags[fi], &feat_idx)) {
                add_feature_lookups(feat_idx);
            }
        }
    };

    const auto collect_gsub_lookups = [&](const hb_tag_t* feat_tags, bool ctx_only, bool include_required) noexcept {
        collect_default_latin_lookups(HB_OT_TAG_GSUB, feat_tags, include_required, lookups);
        hb_codepoint_t li = HB_SET_VALUE_INVALID;
        while (hb_set_next(lookups, &li)) {
            hb_set_clear(g_before);
            hb_set_clear(g_input);
            hb_set_clear(g_after);
            hb_set_clear(g_output);
            hb_ot_layout_lookup_collect_glyphs(face, HB_OT_TAG_GSUB, li, g_before, g_input, g_after, g_output);
            if (ctx_only && hb_set_is_empty(g_before) && hb_set_is_empty(g_after)) continue;
            if (!lookup_can_trigger_on_set(li, ascii_set, ascii_pop, g_output)) continue;
            // A contextual GSUB lookup cannot trigger on any string lacking all glyphs of a required component
            // (input, lookahead, or backtrack). Pick the smallest ASCII subset whose removal is proven by
            // HarfBuzz closure to make this lookup untriggerable (e.g. ':' / 'x' in mono calt, or lookahead in SegUIVar ccmp).
            hb_set_t* candidates[3] = { g_input, g_after, g_before };
            hb_set_t* best_cut = nullptr;
            unsigned int best_pop = ascii_pop + 1u;
            for (int ci = 0; ci < 3; ++ci) {
                if (hb_set_is_empty(candidates[ci])) continue;
                hb_set_set(closure_set, candidates[ci]);
                hb_set_intersect(closure_set, ascii_set);
                const unsigned int cpop = hb_set_get_population(closure_set);
                if (cpop == 0u || cpop >= best_pop) continue;
                hb_set_t* reduced = hb_set_copy(ascii_set);
                if (!reduced) continue;
                hb_set_subtract(reduced, closure_set);
                const unsigned int rpop = hb_set_get_population(reduced);
                const bool safe = (rpop < ascii_pop) && !lookup_can_trigger_on_set(li, reduced, rpop, g_output);
                hb_set_destroy(reduced);
                if (safe) {
                    best_pop = cpop;
                    best_cut = candidates[ci];
                }
            }
            if (best_cut) {
                hb_set_set(closure_set, best_cut);
                hb_set_intersect(closure_set, ascii_set);
                hb_set_union(ctx_unsafe, closure_set);
                continue;
            }
            hb_set_union(ctx_unsafe, g_before);
            hb_set_union(ctx_unsafe, g_input);
            hb_set_union(ctx_unsafe, g_after);
        }
    };

    if (hb_ot_layout_has_substitution(face)) {
        hb_tag_t ctx_gsub_feats[20] = {
            HB_TAG('c', 'c', 'm', 'p'), HB_TAG('r', 'l', 'i', 'g'), HB_TAG('c', 'l', 'i', 'g'),
            HB_TAG('c', 'a', 'l', 't'), HB_TAG('r', 'c', 'l', 't'), HB_TAG_NONE,
        };
        uint32_t cf = 5u;
        const uint32_t def_n = slot.default_feature_count <= 8u ? slot.default_feature_count : 8u;
        for (uint32_t i = 0u; i < def_n && cf < 18u; ++i) {
            const hb_tag_t t = slot.default_features[i].tag;
            if (slot.default_features[i].value != 0u &&
                t != HB_TAG('k', 'e', 'r', 'n') && t != HB_TAG('l', 'i', 'g', 'a') &&
                t != HB_TAG('t', 'n', 'u', 'm') && t != HB_TAG('l', 'n', 'u', 'm') &&
                t != HB_TAG('o', 'n', 'u', 'm') && t != HB_TAG('p', 'n', 'u', 'm') &&
                t != HB_TAG('z', 'e', 'r', 'o'))
            {
                ctx_gsub_feats[cf++] = t;
            }
        }
        ctx_gsub_feats[cf] = HB_TAG_NONE;
        collect_gsub_lookups(ctx_gsub_feats, false, true);

        const hb_tag_t single_gsub_feats[] = {
            HB_TAG('l', 'o', 'c', 'l'), HB_TAG('r', 'v', 'r', 'n'), HB_TAG('t', 'n', 'u', 'm'), HB_TAG_NONE,
        };
        collect_gsub_lookups(single_gsub_feats, true, false);

        const hb_tag_t liga_feats[] = { HB_TAG('l', 'i', 'g', 'a'), HB_TAG_NONE };
        collect_default_latin_lookups(HB_OT_TAG_GSUB, liga_feats, false, lookups);
        hb_codepoint_t li = HB_SET_VALUE_INVALID;
        while (hb_set_next(lookups, &li)) {
            hb_set_clear(g_before);
            hb_set_clear(g_input);
            hb_set_clear(g_after);
            hb_set_clear(g_output);
            hb_ot_layout_lookup_collect_glyphs(face, HB_OT_TAG_GSUB, li, g_before, g_input, g_after, g_output);
            if (!lookup_can_trigger_on_set(li, ascii_set, ascii_pop, g_output)) continue;
            if (!hb_set_is_empty(g_before) || !hb_set_is_empty(g_after)) {
                hb_set_union(ctx_unsafe, g_before);
                hb_set_union(ctx_unsafe, g_input);
                hb_set_union(ctx_unsafe, g_after);
            } else {
                hb_set_union(liga_glyphs, g_input);
            }
        }
    }

    bool has_kern = false;
    if (hb_ot_layout_has_positioning(face)) {
        const auto intersects_ascii = [&](const hb_set_t* s) noexcept -> bool {
            hb_set_set(closure_set, s);
            hb_set_intersect(closure_set, ascii_set);
            return !hb_set_is_empty(closure_set);
        };
        // Mark-to-base / mark-to-mark GPOS cannot trigger on printable ASCII unless an ASCII glyph is itself a GDEF mark.
        bool check_mark_gpos = !hb_ot_layout_has_glyph_classes(face);
        if (!check_mark_gpos) {
            hb_codepoint_t gid = HB_SET_VALUE_INVALID;
            while (hb_set_next(ascii_set, &gid)) {
                if (hb_ot_layout_get_glyph_class(face, gid) == HB_OT_LAYOUT_GLYPH_CLASS_MARK) {
                    check_mark_gpos = true;
                    break;
                }
            }
        }
        hb_tag_t nonkern_gpos_feats[6] = { HB_TAG('c', 'u', 'r', 's'), HB_TAG('d', 'i', 's', 't'), HB_TAG_NONE };
        if (check_mark_gpos) {
            nonkern_gpos_feats[2] = HB_TAG('m', 'a', 'r', 'k');
            nonkern_gpos_feats[3] = HB_TAG('m', 'k', 'm', 'k');
            nonkern_gpos_feats[4] = HB_TAG_NONE;
        }
        collect_default_latin_lookups(HB_OT_TAG_GPOS, nonkern_gpos_feats, true, lookups);
        hb_codepoint_t li = HB_SET_VALUE_INVALID;
        while (hb_set_next(lookups, &li)) {
            hb_set_clear(g_before);
            hb_set_clear(g_input);
            hb_set_clear(g_after);
            hb_ot_layout_lookup_collect_glyphs(face, HB_OT_TAG_GPOS, li, g_before, g_input, g_after, nullptr);
            if (!intersects_ascii(g_input)) continue;
            if (!hb_set_is_empty(g_before) && !intersects_ascii(g_before)) continue;
            if (!hb_set_is_empty(g_after) && !intersects_ascii(g_after)) continue;
            hb_set_union(ctx_unsafe, g_before);
            hb_set_union(ctx_unsafe, g_input);
            hb_set_union(ctx_unsafe, g_after);
        }

        const hb_tag_t kern_feats[] = { HB_TAG('k', 'e', 'r', 'n'), HB_TAG_NONE };
        collect_default_latin_lookups(HB_OT_TAG_GPOS, kern_feats, false, lookups);
        if (!hb_set_is_empty(lookups)) {
            has_kern = true;
            li = HB_SET_VALUE_INVALID;
            while (hb_set_next(lookups, &li)) {
                hb_set_clear(g_before);
                hb_set_clear(g_input);
                hb_set_clear(g_after);
                hb_ot_layout_lookup_collect_glyphs(face, HB_OT_TAG_GPOS, li, g_before, g_input, g_after, nullptr);
                if (!hb_set_is_empty(g_before) || !hb_set_is_empty(g_after)) {
                    hb_set_union(ctx_unsafe, g_before);
                    hb_set_union(ctx_unsafe, g_input);
                    hb_set_union(ctx_unsafe, g_after);
                }
            }
        }
    }
    if (!has_kern) {
        if (hb_blob_t* kern_blob = hb_face_reference_table(face, HB_TAG('k', 'e', 'r', 'n'))) {
            has_kern = hb_blob_get_length(kern_blob) > 0u;
            hb_blob_destroy(kern_blob);
        }
    }
    if (hb_blob_t* morx_blob = hb_face_reference_table(face, HB_TAG('m', 'o', 'r', 'x'))) {
        if (hb_blob_get_length(morx_blob) > 0u) af->disabled = 1u;
        hb_blob_destroy(morx_blob);
    }
    if (!has_kern) {
        if (hb_blob_t* kerx_blob = hb_face_reference_table(face, HB_TAG('k', 'e', 'r', 'x'))) {
            has_kern = hb_blob_get_length(kerx_blob) > 0u;
            hb_blob_destroy(kerx_blob);
        }
    }

    for (uint32_t i = 0u; i < AsciiFastFont::kCount; ++i) {
        if (af->char_class[i] == AsciiCharClass::Unsupported) continue;
        const hb_codepoint_t g0 = nominal_gid[i];
        const hb_codepoint_t g1 = af->glyph_id[i];
        if (hb_set_has(ctx_unsafe, g0) || hb_set_has(ctx_unsafe, g1)) {
            af->char_class[i] = AsciiCharClass::Unsupported;
        } else if (hb_set_has(liga_glyphs, g0) || hb_set_has(liga_glyphs, g1)) {
            af->char_class[i] = AsciiCharClass::LigatureMember;
        }
    }

    af->has_kern_table = has_kern ? 1u : 0u;
    if (has_kern) {
        for (uint32_t a = 0u; a < AsciiFastFont::kCount; ++a) {
            for (uint32_t b = 0u; b < AsciiFastFont::kCount; ++b) {
                af->pair_kern_fu[a][b] = AsciiFastFont::kPairUnknown;
            }
        }
    }

    hb_set_destroy(lookups);
    hb_set_destroy(g_before);
    hb_set_destroy(g_input);
    hb_set_destroy(g_after);
    hb_set_destroy(g_output);
    hb_set_destroy(ascii_set);
    hb_set_destroy(closure_set);
    hb_set_destroy(ctx_unsafe);
    hb_set_destroy(liga_glyphs);
    return af;
}

int16_t ascii_fast_pair_kern(Context* ctx, uint16_t slot_idx, AsciiFastFont* af, uint8_t a, uint8_t b) noexcept {
    const FontSlot& slot = ctx->atlas.slots[slot_idx];
    hb_buffer_t* buf = ctx->atlas.hb_buf;
    if (!buf || !slot.hb_font) return AsciiFastFont::kPairComplex;
    const char pair[2] = { static_cast<char>(AsciiFastFont::kFirst + a), static_cast<char>(AsciiFastFont::kFirst + b) };
    hb_buffer_clear_contents(buf);
    hb_buffer_set_cluster_level(buf, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
    hb_buffer_add_utf8(buf, pair, 2, 0, 2);
    hb_buffer_set_direction(buf, HB_DIRECTION_LTR);
    hb_buffer_set_script(buf, HB_SCRIPT_LATIN);
    hb_feature_t features[16];
    const uint32_t feat_count = build_hb_default_features(slot, features, 16u, af->is_tnum != 0u);
    hb_shape(slot.hb_font, buf, features, feat_count);
    unsigned int count = 0u;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buf, &count);
    const hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(buf, &count);
    int16_t result = AsciiFastFont::kPairComplex;
    if (count == 2u && infos && pos &&
        infos[0].codepoint == af->glyph_id[a] && infos[1].codepoint == af->glyph_id[b] &&
        pos[0].x_offset == 0 && pos[0].y_offset == 0 &&
        pos[1].x_offset == 0 && pos[1].y_offset == 0 &&
        pos[1].x_advance == af->adv_fu[b])
    {
        const int32_t delta = pos[0].x_advance - af->adv_fu[a];
        if (delta > AsciiFastFont::kPairUnknown && delta < AsciiFastFont::kPairComplex) {
            result = static_cast<int16_t>(delta);
        }
    }
    af->pair_kern_fu[a][b] = result;
    return result;
}

std::span<const ShapedGlyph> shape_directional_run(
    Context* ctx,
    uint16_t font_id,
    const char* utf8,
    uint32_t byte_len,
    bool* out_is_rtl, hb_direction_t direction, hb_script_t script, uint32_t item_start, uint32_t item_end) noexcept
{
    if (out_is_rtl) {
        *out_is_rtl = false;
    }
    if (!ctx || !ctx->atlas.font_valid || !ctx->atlas.hb_buf || !utf8 || byte_len == 0u) {
        return {};
    }
    const uint16_t primary_slot = resolve_font_slot_idx(&ctx->atlas, font_id);
    if (primary_slot == kInvalidFont) {
        return {};
    }

    if (!item_end) item_end = byte_len;
    const float primary_scale_1px = ctx->atlas.slots[primary_slot].scale_1px;
    const bool primary_has_color_emoji = ctx->atlas.slots[primary_slot].has_color_emoji;
    hb_buffer_t* buf = ctx->atlas.hb_buf;
    hb_buffer_clear_contents(buf);
    hb_buffer_set_cluster_level(buf, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
    hb_buffer_add_utf8(buf, utf8, static_cast<int>(byte_len), item_start, static_cast<int>(item_end - item_start));
    hb_buffer_set_direction(buf, direction);
    hb_buffer_set_script(buf, script);
    if (ctx->active_hb_lang != HB_LANGUAGE_INVALID) {
        hb_buffer_set_language(buf, ctx->active_hb_lang);
    }

    hb_feature_t features[32];
    uint32_t feat_count = 0u;
    {
        const FontSlot& primary = ctx->atlas.slots[primary_slot];
        feat_count = build_hb_features(ctx, primary, features, 32u);
        hb_shape(primary.hb_font, buf, features, feat_count);
    }

    hb_segment_properties_t seg_props = {};
    hb_buffer_get_segment_properties(buf, &seg_props);
    const bool is_rtl = HB_DIRECTION_IS_BACKWARD(seg_props.direction);
    if (out_is_rtl) {
        *out_is_rtl = is_rtl;
    }

    unsigned int count = 0u;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buf, &count);
    const hb_glyph_position_t* pos = hb_buffer_get_glyph_positions(buf, &count);
    if (count == 0u || !infos || !pos) {
        return {};
    }

    bool has_missing = false;
    for (unsigned int i = 0u; i < count; ++i) {
        if (infos[i].codepoint == 0u) {
            has_missing = true;
            break;
        }
    }

    const bool run_wants_emoji = !primary_has_color_emoji && wants_emoji(utf8 + item_start, item_end - item_start);
    has_missing = has_missing || run_wants_emoji;
    if (run_wants_emoji && !ctx->atlas.emoji_fallback_probed) ensure_emoji_fallback_loaded(&ctx->atlas);
    if (has_missing && !ctx->atlas.fallbacks_probed) ensure_system_fallbacks_loaded(&ctx->atlas);
    if (has_missing && ctx->atlas.fallback_count <= 1u && !ctx->atlas.emoji_fallback_probed) {
        ensure_emoji_fallback_loaded(&ctx->atlas);
    }
#if defined(_WIN32) || !defined(__APPLE__)
    constexpr bool kHasDynamicOsFallback = true;
#else
    constexpr bool kHasDynamicOsFallback = false;
#endif
    if (!has_missing || (ctx->atlas.fallback_count <= 1u && !kHasDynamicOsFallback)) {
        ShapedGlyph* out = ctx->frame_arena.alloc_uninit<ShapedGlyph>(count);
        if (!out) {
            return {};
        }
        for (unsigned int i = 0u; i < count; ++i) {
            out[i] = ShapedGlyph{
                .glyph_id = infos[i].codepoint,
                .cluster = infos[i].cluster,
                .font_slot = primary_slot,
                .is_rtl = static_cast<uint8_t>(is_rtl),
                .cluster_end = item_end,
                .x_advance_1px = static_cast<float>(pos[i].x_advance) * primary_scale_1px,
                .x_offset_em = static_cast<float>(pos[i].x_offset),
                .y_offset_em = static_cast<float>(pos[i].y_offset),
            };
        }
        for (uint32_t i = 0; i < count;) {
            uint32_t j = i + 1u; while (j < count && out[j].cluster == out[i].cluster) ++j;
            const uint32_t end = is_rtl ? (i ? out[i-1].cluster : item_end) : (j < count ? out[j].cluster : item_end);
            for (uint32_t k = i; k < j; ++k) out[k].cluster_end = end;
            i = j;
        }
        return std::span<const ShapedGlyph>(out, count);
    }

    // Extract cluster -> fallback-slot sub-runs before hb_shape overwrites ctx->atlas.hb_buf.
    struct FontSubRun {
        uint32_t byte_start;
        uint32_t byte_end;
        uint16_t slot_idx;
    };
    const size_t scratch_mark = ctx->frame_arena.mark();
    constexpr uint32_t kStackSubCap = 64u;
    FontSubRun stack_subs[kStackSubCap];
    FontSubRun* subs = (count <= kStackSubCap)
        ? stack_subs
        : ctx->frame_arena.alloc_uninit<FontSubRun>(count);
    if (!subs) {
        return {};
    }
    uint32_t sub_count = 0u;

    const auto logical_idx = [&](unsigned int step) noexcept -> unsigned int {
        return is_rtl ? (count - 1u - step) : step;
    };

    unsigned int step = 0u;
    while (step < count) {
        const uint32_t c_start = infos[logical_idx(step)].cluster;
        bool cluster_missing = false;
        unsigned int step_end = step;
        while (step_end < count && infos[logical_idx(step_end)].cluster == c_start) {
            if (infos[logical_idx(step_end)].codepoint == 0u) {
                cluster_missing = true;
            }
            ++step_end;
        }
        const uint32_t c_end = (step_end < count && infos[logical_idx(step_end)].cluster > c_start)
            ? infos[logical_idx(step_end)].cluster
            : item_end;

        const uint16_t chosen_slot = (cluster_missing || (!primary_has_color_emoji && wants_emoji(utf8 + c_start, c_end - c_start)))
            ? pick_fallback_slot_for_cluster(&ctx->atlas, primary_slot, utf8 + c_start, c_end - c_start, ctx->effective_locale)
            : primary_slot;

        if (sub_count > 0u && subs[sub_count - 1u].slot_idx == chosen_slot && subs[sub_count - 1u].byte_end == c_start) {
            subs[sub_count - 1u].byte_end = c_end;
        } else {
            subs[sub_count++] = FontSubRun{ c_start, c_end, chosen_slot };
        }
        step = step_end;
    }

    constexpr uint32_t kStackOutCap = 256u;
    ShapedGlyph stack_out[kStackOutCap];
    ShapedGlyph* collected = stack_out;
    uint32_t out_cap = kStackOutCap;
    uint32_t out_count = 0u;

    for (uint32_t s_i = 0u; s_i < sub_count; ++s_i) {
        const FontSubRun& sr = subs[is_rtl ? (sub_count - 1u - s_i) : s_i];
        const FontSlot& slot = ctx->atlas.slots[sr.slot_idx];
        hb_buffer_clear_contents(buf);
        hb_buffer_set_cluster_level(buf, HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES);
        hb_buffer_add_utf8(
            buf,
            utf8,
            static_cast<int>(byte_len),
            sr.byte_start,
            static_cast<int>(sr.byte_end - sr.byte_start));
        hb_buffer_set_segment_properties(buf, &seg_props);
        hb_shape(slot.hb_font, buf, features, feat_count);

        unsigned int sub_gcount = 0u;
        const hb_glyph_info_t* sub_infos = hb_buffer_get_glyph_infos(buf, &sub_gcount);
        const hb_glyph_position_t* sub_pos = hb_buffer_get_glyph_positions(buf, &sub_gcount);
        if (sub_gcount == 0u || !sub_infos || !sub_pos) {
            continue;
        }
        if (out_count + sub_gcount > out_cap) {
            uint32_t new_cap = out_cap * 2u;
            while (new_cap < out_count + sub_gcount) {
                new_cap *= 2u;
            }
            ShapedGlyph* grown = ctx->frame_arena.alloc_uninit<ShapedGlyph>(new_cap);
            if (!grown) {
                break;
            }
            std::memcpy(grown, collected, size_t(out_count) * sizeof(ShapedGlyph));
            collected = grown;
            out_cap = new_cap;
        }
        const uint32_t first_out = out_count;
        for (unsigned int j = 0u; j < sub_gcount; ++j) {
            collected[out_count++] = ShapedGlyph{
                .glyph_id = sub_infos[j].codepoint,
                .cluster = sub_infos[j].cluster,
                .font_slot = sr.slot_idx,
                .is_rtl = static_cast<uint8_t>(is_rtl),
                .cluster_end = sr.byte_end,
                .x_advance_1px = static_cast<float>(sub_pos[j].x_advance) * slot.scale_1px,
                .x_offset_em = static_cast<float>(sub_pos[j].x_offset),
                .y_offset_em = static_cast<float>(sub_pos[j].y_offset),
            };
        }
        for (uint32_t i = first_out; i < out_count;) {
            uint32_t j = i + 1u; while (j < out_count && collected[j].cluster == collected[i].cluster) ++j;
            const uint32_t end = is_rtl ? (i > first_out ? collected[i-1].cluster : sr.byte_end) : (j < out_count ? collected[j].cluster : sr.byte_end);
            for (uint32_t k = i; k < j; ++k) collected[k].cluster_end = end;
            i = j;
        }
    }

    if (collected == stack_out) {
        ctx->frame_arena.rewind(scratch_mark);
        return store_shaped_glyphs(ctx, stack_out, out_count);
    }
    return std::span<const ShapedGlyph>(collected, out_count);
}

namespace {

const char* svg_skip_ws_comma(const char* p, const char* end) noexcept {
    while (p < end) {
        const char ch = *p;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == ',') {
            ++p;
        } else {
            break;
        }
    }
    return p;
}

bool svg_parse_number(const char*& p, const char* end, float* out) noexcept {
    p = svg_skip_ws_comma(p, end);
    if (p >= end) {
        return false;
    }
    const char* s = p;
    bool neg = false;
    if (*s == '-' || *s == '+') {
        neg = (*s == '-');
        ++s;
    }
    double val = 0.0;
    uint32_t digits = 0u;
    while (s < end && *s >= '0' && *s <= '9') {
        val = val * 10.0 + static_cast<double>(*s - '0');
        ++digits;
        ++s;
    }
    if (s < end && *s == '.') {
        ++s;
        double frac = 0.1;
        while (s < end && *s >= '0' && *s <= '9') {
            val += static_cast<double>(*s - '0') * frac;
            frac *= 0.1;
            ++digits;
            ++s;
        }
    }
    if (digits == 0u) {
        return false;
    }
    if (s < end && (*s == 'e' || *s == 'E')) {
        const char* exp_start = s;
        ++s;
        bool exp_neg = false;
        if (s < end && (*s == '-' || *s == '+')) {
            exp_neg = (*s == '-');
            ++s;
        }
        int exp_val = 0;
        uint32_t exp_digits = 0u;
        while (s < end && *s >= '0' && *s <= '9') {
            if (exp_val <= 38) {
                exp_val = exp_val * 10 + (*s - '0');
            }
            ++exp_digits;
            ++s;
        }
        if (exp_digits > 0u) {
            if (exp_val > 38) exp_val = 38;
            double scale = 1.0;
            while (exp_val-- > 0) {
                scale *= 10.0;
            }
            val = exp_neg ? (val / scale) : (val * scale);
        } else {
            s = exp_start;
        }
    }
    const float fout = static_cast<float>(neg ? -val : val);
    if (!std::isfinite(fout)) {
        return false;
    }
    *out = fout;
    p = s;
    return true;
}

bool svg_parse_flag(const char*& p, const char* end, bool* out) noexcept {
    p = svg_skip_ws_comma(p, end);
    if (p >= end || (*p != '0' && *p != '1')) {
        return false;
    }
    *out = (*p == '1');
    ++p;
    return true;
}

float svg_vec_angle(float ux, float uy, float vx, float vy) noexcept {
    const float dot = ux * vx + uy * vy;
    const float cross = ux * vy - uy * vx;
    return std::atan2(cross, dot);
}

bool svg_is_command_char(char ch) noexcept {
    switch (ch) {
        case 'M': case 'm':
        case 'L': case 'l':
        case 'H': case 'h':
        case 'V': case 'v':
        case 'Q': case 'q':
        case 'T': case 't':
        case 'C': case 'c':
        case 'S': case 's':
        case 'A': case 'a':
        case 'Z': case 'z':
            return true;
        default:
            return false;
    }
}

} // namespace

namespace {
bool ascii_iequals(Str a, const char* b) noexcept {
    if (!a.chars || !b) return false;
    const size_t blen = std::strlen(b);
    if (a.length != blen) return false;
    for (size_t i = 0u; i < blen; ++i) {
        char ca = a.chars[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

uint16_t try_load_system_filename(Context* ctx, const char* filename, uint16_t slot_hint) noexcept {
    uint16_t loaded = kInvalidFont;
    probe_system_font_paths(filename, [&](const char* path) noexcept -> bool {
        loaded = load_font_file(ctx, path, slot_hint, 0);
        return loaded != kInvalidFont;
    });
    return loaded;
}

uint16_t try_load_alias_font(Context* ctx, Str family, FontWeight weight, uint16_t slot_hint) noexcept {
    struct AliasRow { const char* name; const char* files[6]; };
    static constexpr AliasRow kAliases[] = {
        {"Segoe UI",      {"segoeui.ttf", "seguisb.ttf", "seguisb.ttf", "segoeuib.ttf", "segoeuii.ttf", "consola.ttf"}},
        {"SegoeUI",       {"segoeui.ttf", "seguisb.ttf", "seguisb.ttf", "segoeuib.ttf", "segoeuii.ttf", "consola.ttf"}},
        {"Microsoft YaHei", {"msyh.ttc", "msyh.ttc", "msyhbd.ttc", "msyhbd.ttc", "msyh.ttc", "msyh.ttc"}},
        {"Microsoft YaHei UI", {"msyh.ttc", "msyh.ttc", "msyhbd.ttc", "msyhbd.ttc", "msyh.ttc", "msyh.ttc"}},
        {"\xE5\xBE\xAE\xE8\xBD\xAF\xE9\x9B\x85\xE9\xBB\x91", {"msyh.ttc", "msyh.ttc", "msyhbd.ttc", "msyhbd.ttc", "msyh.ttc", "msyh.ttc"}},
        {"msyh",          {"msyh.ttc", "msyh.ttc", "msyhbd.ttc", "msyhbd.ttc", "msyh.ttc", "msyh.ttc"}},
        {"Yu Gothic",     {"YuGothR.ttc", "YuGothM.ttc", "YuGothB.ttc", "YuGothB.ttc", "YuGothR.ttc", "YuGothR.ttc"}},
        {"Yu Gothic UI",  {"YuGothR.ttc", "YuGothM.ttc", "YuGothB.ttc", "YuGothB.ttc", "YuGothR.ttc", "YuGothR.ttc"}},
        {"\xE6\xB8\xB8\xE3\x82\xB4\xE3\x82\xB7\xE3\x83\x83\xE3\x82\xAF", {"YuGothR.ttc", "YuGothM.ttc", "YuGothB.ttc", "YuGothB.ttc", "YuGothR.ttc", "YuGothR.ttc"}},
        {"Cascadia Mono", {"CascadiaMono.ttf", "CascadiaMono.ttf", "CascadiaMono.ttf", "CascadiaMono.ttf", "CascadiaMono.ttf", "CascadiaMono.ttf"}},
        {"Cascadia Code", {"CascadiaCode.ttf", "CascadiaCode.ttf", "CascadiaCode.ttf", "CascadiaCode.ttf", "CascadiaCode.ttf", "CascadiaCode.ttf"}},
        {"Consolas",      {"consola.ttf", "consola.ttf", "consolab.ttf", "consolab.ttf", "consolai.ttf", "consola.ttf"}},
        {"Arial",         {"arial.ttf", "arial.ttf", "arialbd.ttf", "arialbd.ttf", "ariali.ttf", "consola.ttf"}},
        {"PingFang",      {"PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "Menlo.ttc"}},
        {"PingFang SC",   {"PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "PingFang.ttc", "Menlo.ttc"}},
        {"Noto Sans CJK", {"NotoSansCJK-Regular.ttc", "NotoSansCJK-Medium.ttc", "NotoSansCJK-Bold.ttc", "NotoSansCJK-Bold.ttc", "NotoSansCJK-Regular.ttc", "NotoSansMonoCJK-Regular.ttc"}},
        {"Inter",         {"Inter-Regular.ttf", "Inter-Medium.ttf", "Inter-SemiBold.ttf", "Inter-Bold.ttf", "Inter-Italic.ttf", "Inter-Regular.ttf"}},
    };
    const uint32_t widx = static_cast<uint32_t>(weight) < 6u ? static_cast<uint32_t>(weight) : 0u;
    for (const AliasRow& row : kAliases) {
        if (ascii_iequals(family, row.name)) {
            if (const uint16_t s = try_load_system_filename(ctx, row.files[widx], slot_hint); s != kInvalidFont) return s;
            if (const uint16_t s = try_load_system_filename(ctx, row.files[0], slot_hint); s != kInvalidFont) return s;
        }
    }
    return kInvalidFont;
}
} // namespace

uint16_t load_system_font(
    Context* ctx,
    Str family_name,
    FontWeight weight,
    uint16_t slot_hint) noexcept
{
    if (!ctx || resolve_target_font_slot(&ctx->atlas, slot_hint) == kInvalidFont) {
        return kInvalidFont;
    }

    if (family_name.chars && family_name.length > 0u) {
        if (const uint16_t s = try_load_alias_font(ctx, family_name, weight, slot_hint); s != kInvalidFont) {
            return s;
        }
        char reg_path[512] = {};
#if defined(__APPLE__) && TARGET_OS_IPHONE
        if (ascii_iequals(family_name, "system") || ascii_iequals(family_name, "San Francisco")) {
            int32_t face = 0;
            if (ios_query_system_ui_font(weight, reg_path, sizeof(reg_path), &face)) {
                if (const uint16_t slot = load_font_file(ctx, reg_path, slot_hint, face); slot != kInvalidFont) return slot;
            }
        }
#endif
        int32_t reg_face = 0;
        if (win32_find_system_font_path(family_name, weight, reg_path, sizeof(reg_path), &reg_face)) {
            const bool is_abs = (reg_path[0] && reg_path[1] == ':') || reg_path[0] == '\\' || reg_path[0] == '/';
            const uint16_t s = is_abs
                ? load_font_file(ctx, reg_path, slot_hint, reg_face)
                : try_load_system_filename(ctx, reg_path, slot_hint);
            if (s != kInvalidFont) return s;
        }
        char stem[96] = {};
        char compact[96] = {};
        uint32_t slen = 0u, clen = 0u;
        for (uint32_t i = 0u; i < family_name.length && slen + 1u < sizeof(stem); ++i) {
            const char ch = family_name.chars[i];
            if (ch == '/' || ch == '\\' || ch == '\0') continue;
            stem[slen++] = ch;
            if (ch != ' ' && clen + 1u < sizeof(compact)) compact[clen++] = ch;
        }
        static constexpr const char* kWeightSuffixes[6] = {"", "-Medium", "-SemiBold", "-Bold", "-Italic", "-Mono"};
        static constexpr const char* kExts[3] = {".ttf", ".ttc", ".otf"};
        const uint32_t widx = static_cast<uint32_t>(weight) < 6u ? static_cast<uint32_t>(weight) : 0u;
        const char* stems[2] = {stem, compact};
        for (const char* st : stems) {
            if (!st[0]) continue;
            const char* suffixes[2] = {kWeightSuffixes[widx], ""};
            for (int si = 0; si < (widx == 0u ? 1 : 2); ++si) {
                for (const char* ext : kExts) {
                    char candidate[160] = {};
                    const int n = std::snprintf(candidate, sizeof(candidate), "%s%s%s", st, suffixes[si], ext);
                    if (n > 0 && static_cast<size_t>(n) < sizeof(candidate)) {
                        if (const uint16_t s = try_load_system_filename(ctx, candidate, slot_hint); s != kInvalidFont) return s;
                    }
                }
            }
        }
    }

    for (const char* f : system_font_candidates(weight)) {
        if (const uint16_t s = try_load_system_filename(ctx, f, slot_hint); s != kInvalidFont) return s;
    }
    if (weight != FontWeight::Regular) {
        for (const char* f : system_font_candidates(FontWeight::Regular)) {
            if (const uint16_t s = try_load_system_filename(ctx, f, slot_hint); s != kInvalidFont) return s;
        }
    }
#if ETCH_MOBILE_PLATFORM
    const uint16_t slot = resolve_target_font_slot(&ctx->atlas, slot_hint);
    if (load_system_weight(&ctx->atlas, slot, weight)) {
        rebuild_fallback_order(&ctx->atlas);
        return slot;
    }
#endif
    return kInvalidFont;
}

uint16_t load_font_file(
    Context* ctx,
    const char* path,
    uint16_t slot_hint,
    int32_t face_index) noexcept
{
    if (!ctx || !path || path[0] == '\0' || face_index < 0) {
        return kInvalidFont;
    }
    const uint16_t target_slot = resolve_target_font_slot(&ctx->atlas, slot_hint);
    if (target_slot == kInvalidFont) {
        return kInvalidFont;
    }
    const bool loaded = try_load_font_file_into_slot(&ctx->atlas, target_slot, path, face_index);
    if (loaded) {
        if (ctx->headless_ui) ctx->headless_ui->redraw_budget = 2u;
        for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i)
            if (ctx->claimed_windows[i]) ctx->claimed_windows[i]->ui.redraw_budget = 2u;
    }
    return loaded ? target_slot : kInvalidFont;
}

uint16_t load_font_memory(
    Context* ctx,
    const void* data,
    size_t size_bytes,
    uint16_t slot_hint,
    int32_t face_index) noexcept
{
    if (!ctx || !data || size_bytes < 16u || size_bytes > 0x7FFFFFFFu || face_index < 0) {
        return kInvalidFont;
    }
    const uint16_t target_slot = resolve_target_font_slot(&ctx->atlas, slot_hint);
    if (target_slot == kInvalidFont) {
        return kInvalidFont;
    }
    void* copy = SDL_malloc(size_bytes);
    if (!copy) {
        return kInvalidFont;
    }
    std::memcpy(copy, data, size_bytes);
    const uint64_t source_hash = fnv1a_64(data, size_bytes) ^
        (static_cast<uint64_t>(face_index) * 0x9E3779B97F4A7C15ULL);
    const bool loaded = init_font_slot_from_owned_bytes(&ctx->atlas, target_slot, copy, size_bytes, source_hash, face_index);
    if (loaded) {
        if (ctx->headless_ui) ctx->headless_ui->redraw_budget = 2u;
        for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i)
            if (ctx->claimed_windows[i]) ctx->claimed_windows[i]->ui.redraw_budget = 2u;
    }
    return loaded ? target_slot : kInvalidFont;
}

uint16_t create_font_variation(
    Context* ctx,
    uint16_t base_font_id,
    std::span<const FontAxisValue> axes,
    std::span<const FontFeature> default_features) noexcept
{
    if (!ctx || ctx->in_frame || !is_font_loaded(ctx, base_font_id)) {
        return kInvalidFont;
    }
    const FontSlot& base = ctx->atlas.slots[base_font_id];
    uint16_t root_id = base_font_id;
    for (uint32_t hop = 0u; hop < ctx->atlas.slot_cap && ctx->atlas.slots[root_id].is_variation; ++hop) {
        const uint16_t p = ctx->atlas.slots[root_id].parent_slot;
        if (p >= ctx->atlas.slot_cap || !ctx->atlas.slots[p].loaded) {
            return kInvalidFont;
        }
        root_id = p;
    }
    const FontSlot& root = ctx->atlas.slots[root_id];
    if (root.is_variation || !root.hb_face || root.upem == 0u) {
        return kInvalidFont;
    }

    FontAxisValue clean_axes[8] = {};
    uint8_t axis_count = 0u;
    auto push_axis = [&](uint32_t tag, float value) noexcept {
        if (tag == 0u || !std::isfinite(value)) return;
        if (value == 0.0f) value = 0.0f; // Canonicalize -0.0f -> +0.0f
        for (uint8_t i = 0u; i < axis_count; ++i) {
            if (clean_axes[i].tag == tag) {
                clean_axes[i].value = value;
                return;
            }
        }
        if (axis_count < 8u) {
            clean_axes[axis_count++] = FontAxisValue{ tag, value };
        }
    };
    if (base.is_variation) {
        const uint8_t bn = base.axis_count <= 8u ? base.axis_count : 8u;
        for (uint8_t i = 0u; i < bn; ++i) {
            push_axis(base.axes[i].tag, base.axes[i].value);
        }
    }
    for (const FontAxisValue& a : axes) {
        push_axis(a.tag, a.value);
    }
    for (uint8_t i = 1u; i < axis_count; ++i) {
        const FontAxisValue key = clean_axes[i];
        uint8_t j = i;
        while (j > 0u && clean_axes[j - 1u].tag > key.tag) {
            clean_axes[j] = clean_axes[j - 1u];
            --j;
        }
        clean_axes[j] = key;
    }

    FontFeature clean_feats[8] = {};
    uint8_t feat_count = 0u;
    auto push_feat = [&](uint32_t tag, uint32_t value) noexcept {
        if (tag == 0u) return;
        for (uint8_t i = 0u; i < feat_count; ++i) {
            if (clean_feats[i].tag == tag) {
                clean_feats[i].value = value;
                return;
            }
        }
        if (feat_count < 8u) {
            clean_feats[feat_count++] = FontFeature{ tag, value };
        }
    };
    if (base.is_variation) {
        const uint8_t fn = base.default_feature_count <= 8u ? base.default_feature_count : 8u;
        for (uint8_t i = 0u; i < fn; ++i) {
            push_feat(base.default_features[i].tag, base.default_features[i].value);
        }
    }
    for (const FontFeature& f : default_features) {
        push_feat(f.tag, f.value);
    }
    for (uint8_t i = 1u; i < feat_count; ++i) {
        const FontFeature key = clean_feats[i];
        uint8_t j = i;
        while (j > 0u && clean_feats[j - 1u].tag > key.tag) {
            clean_feats[j] = clean_feats[j - 1u];
            --j;
        }
        clean_feats[j] = key;
    }

    if (axis_count == 0u && feat_count == 0u) {
        return root_id;
    }

    uint64_t vh = 14695981039346656037ULL;
    auto mix = [&](const void* ptr, size_t n) noexcept {
        const uint8_t* p = static_cast<const uint8_t*>(ptr);
        for (size_t i = 0u; i < n; ++i) {
            vh ^= p[i];
            vh *= 1099511628211ULL;
        }
    };
    mix(&axis_count, sizeof(axis_count));
    for (uint8_t i = 0u; i < axis_count; ++i) {
        mix(&clean_axes[i].tag, sizeof(uint32_t));
        const uint32_t bits = std::bit_cast<uint32_t>(clean_axes[i].value);
        mix(&bits, sizeof(uint32_t));
    }
    mix(&feat_count, sizeof(feat_count));
    for (uint8_t i = 0u; i < feat_count; ++i) {
        mix(&clean_feats[i].tag, sizeof(uint32_t));
        mix(&clean_feats[i].value, sizeof(uint32_t));
    }
    if (vh == 0u) vh = 1u;

    for (uint16_t i = 0u; i < ctx->atlas.slot_cap; ++i) {
        const FontSlot& s = ctx->atlas.slots[i];
        if (s.loaded && s.is_variation && s.parent_slot == root_id && s.variation_hash == vh &&
            s.axis_count == axis_count && s.default_feature_count == feat_count)
        {
            bool eq = true;
            for (uint8_t a = 0u; a < axis_count; ++a) {
                if (s.axes[a].tag != clean_axes[a].tag || s.axes[a].value != clean_axes[a].value) {
                    eq = false;
                    break;
                }
            }
            for (uint8_t f = 0u; eq && f < feat_count; ++f) {
                if (s.default_features[f].tag != clean_feats[f].tag || s.default_features[f].value != clean_feats[f].value) {
                    eq = false;
                    break;
                }
            }
            if (eq) return i;
        }
    }

    const uint16_t target_slot = resolve_target_font_slot(&ctx->atlas, kInvalidFont);
    if (target_slot == kInvalidFont) {
        return kInvalidFont;
    }
    if (!init_variation_into_slot(
            &ctx->atlas,
            root_id,
            target_slot,
            std::span<const FontAxisValue>(clean_axes, axis_count),
            std::span<const FontFeature>(clean_feats, feat_count),
            vh))
    {
        return kInvalidFont;
    }
    mark_font_redraw(ctx);
    return target_slot;
}

bool set_font_tabular_numbers(Context* ctx, uint16_t font_id, bool enabled) noexcept {
    if (!ctx || ctx->in_frame || !is_font_loaded(ctx, font_id)) return false;
    FontSlot& slot = ctx->atlas.slots[font_id];
    if (slot.tabular_numbers == enabled) return true;
    slot.tabular_numbers = enabled;
    std::free(slot.ascii_fast);
    slot.ascii_fast = nullptr;
    std::free(slot.ascii_fast_tnum);
    slot.ascii_fast_tnum = nullptr;
    slot.metric_hash ^= 0x746E756Du;
    ++ctx->atlas.font_revision;
    mark_font_redraw(ctx);
    return true;
}

bool set_font_fallback(Context* ctx, uint16_t primary_font_id, uint16_t fallback_font_id) noexcept {
    if (!ctx || !is_font_loaded(ctx, primary_font_id)) {
        return false;
    }
    if (fallback_font_id != kInvalidFont) {
        if (fallback_font_id == primary_font_id || !is_font_loaded(ctx, fallback_font_id)) {
            return false;
        }
    }
    FontSlot& slot = ctx->atlas.slots[primary_font_id];
    if (slot.preferred_fallback == fallback_font_id) {
        return true;
    }
    slot.preferred_fallback = fallback_font_id;
    update_font_slot_scaled_metrics(&slot, primary_font_id);
    ++ctx->atlas.font_revision;
    mark_font_redraw(ctx);
    return true;
}

bool set_font_scale_adjust(Context* ctx, uint16_t font_id, float scale_factor) noexcept {
    if (!ctx || !std::isfinite(scale_factor) || !is_font_loaded(ctx, font_id)) {
        return false;
    }
    const float clamped = (scale_factor < 0.5f) ? 0.5f : ((scale_factor > 2.0f) ? 2.0f : scale_factor);
    FontSlot& slot = ctx->atlas.slots[font_id];
    if (slot.scale_adjust == clamped) {
        return true;
    }
    slot.scale_adjust = clamped;
    slot.scale_1px = slot.base_scale_1px * clamped;
    std::free(slot.ascii_fast);
    slot.ascii_fast = nullptr;
    std::free(slot.ascii_fast_tnum);
    slot.ascii_fast_tnum = nullptr;
    update_font_slot_scaled_metrics(&slot, font_id);
    evict_font_slot_emoji_bitmaps(&ctx->atlas, font_id);
    evict_font_slot_hinted_glyphs(&ctx->atlas, font_id);
    ++ctx->atlas.font_revision;
    mark_font_redraw(ctx);
    return true;
}

float font_scale_adjust(const Context* ctx, uint16_t font_id) noexcept {
    if (!ctx || font_id >= ctx->atlas.slot_cap || !ctx->atlas.slots[font_id].loaded) {
        return 1.0f;
    }
    return ctx->atlas.slots[font_id].scale_adjust;
}

bool is_font_loaded(const Context* ctx, uint16_t font_id) noexcept {
    if (!ctx || font_id >= kMaxFontSlots) return false;
    FontAtlas& atlas = const_cast<Context*>(ctx)->atlas;
    if (!atlas.slots || atlas.slot_cap == 0u) return false;
    if (font_id == kFontBold && kFontBold < atlas.slot_cap && !atlas.slots[kFontBold].loaded && !atlas.bold_probed)
        ensure_bold_loaded(&atlas);
    if (font_id == kFontMono && kFontMono < atlas.slot_cap && !atlas.slots[kFontMono].loaded && !atlas.mono_probed)
        ensure_mono_loaded(&atlas);
    if (font_id == kFontMedium || font_id == kFontSemiBold || font_id == kFontItalic) ensure_weighted_loaded(&atlas, font_id);
    return font_id < atlas.slot_cap && atlas.slots[font_id].loaded;
}

// Shared SVG and native path decoder. Caller owns the frame-arena mark.
SlugRawCurve* decode_vector_path(Context* ctx, Str svg_path_d,
    std::span<const PathCmd> commands, Vec4 view_box, uint32_t* count,
    void (*stroke_subpath)(void*, std::span<const SlugRawCurve>, Vec2, bool) noexcept,
    void* stroke_data) noexcept {
    SlugRawCurve* raw = ctx->frame_arena.alloc_uninit<SlugRawCurve>(kStackRawCap);
    if (!raw) { *count = 0; return nullptr; }
    uint32_t raw_cap = kStackRawCap;
    uint32_t raw_count = 0u;
    bool complete = true;

    auto push_raw = [&](SlugRawCurve c) noexcept -> bool {
        if (raw_count >= raw_cap) {
            const uint32_t new_cap = raw_cap * 2u;
            SlugRawCurve* next = ctx->frame_arena.alloc_uninit<SlugRawCurve>(new_cap);
            if (!next) {
                complete = false;
                return false;
            }
            std::memcpy(next, raw, size_t(raw_count) * sizeof(SlugRawCurve));
            raw = next;
            raw_cap = new_cap;
        }
        raw[raw_count++] = c;
        return true;
    };

    const float vx = view_box.x;
    const float vy = view_box.y;
    const float vh = view_box.w;
    auto map_svg = [&](Vec2 p) noexcept -> Vec2 {
        return Vec2{ p.x - vx, (vy + vh) - p.y };
    };
    const float max_x_bound = (view_box.z > 0.0f) ? std::fmin(view_box.z * 32768.0f, 1e16f) : 1e8f;
    const float max_y_bound = (view_box.w > 0.0f) ? std::fmin(view_box.w * 32768.0f, 1e16f) : 1e8f;
    const auto valid_stroke_point = [&](Vec2 p) noexcept {
        return std::isfinite(p.x) && std::isfinite(p.y) &&
               std::fabs(p.x) < max_x_bound && std::fabs(p.y) < max_y_bound;
    };
    auto emit_quad = [&](Vec2 p1, Vec2 p2, Vec2 p3, bool is_implicit = false) noexcept {
        const Vec2 a = map_svg(p1);
        const Vec2 b = map_svg(p2);
        const Vec2 c = map_svg(p3);
        if (stroke_subpath && !(valid_stroke_point(a) && valid_stroke_point(b) && valid_stroke_point(c))) {
            complete = false;
            return;
        }
        push_raw(SlugRawCurve{ a.x, a.y, b.x, b.y, c.x, c.y, is_implicit });
    };
    auto emit_line = [&](Vec2 p1, Vec2 p2, bool is_implicit = false) noexcept {
        if (p1.x != p2.x || p1.y != p2.y) {
            emit_quad(p1, (p1 + p2) * 0.5f, p2, is_implicit);
        }
    };
    auto emit_half_cubic = [&](Vec2 q0, Vec2 h1, Vec2 h2, Vec2 q3) noexcept {
        const Vec2 l1 = (q0 + h1) * 0.5f;
        const Vec2 hx = (h1 + h2) * 0.5f;
        const Vec2 l2 = (l1 + hx) * 0.5f;
        const Vec2 r2 = (h2 + q3) * 0.5f;
        const Vec2 r1 = (hx + r2) * 0.5f;
        const Vec2 m  = (l2 + r1) * 0.5f;
        emit_quad(q0, (l1 + l2) * 0.75f - (q0 + m) * 0.25f, m);
        emit_quad(m,  (r1 + r2) * 0.75f - (m + q3) * 0.25f, q3);
    };
    auto emit_cubic = [&](Vec2 p0, Vec2 c1, Vec2 c2, Vec2 p3) noexcept {
        const Vec2 ab = (p0 + c1) * 0.5f;
        const Vec2 bc = (c1 + c2) * 0.5f;
        const Vec2 cd = (c2 + p3) * 0.5f;
        const Vec2 abc = (ab + bc) * 0.5f;
        const Vec2 bcd = (bc + cd) * 0.5f;
        const Vec2 mid = (abc + bcd) * 0.5f;
        emit_half_cubic(p0, ab, abc, mid);
        emit_half_cubic(mid, bcd, cd, p3);
    };
    auto emit_arc = [&](Vec2 p0, float rx_in, float ry_in, float phi_deg, bool large_arc, bool sweep, Vec2 p1) noexcept {
        if (p0.x == p1.x && p0.y == p1.y) {
            return;
        }
        float rx = std::fabs(rx_in);
        float ry = std::fabs(ry_in);
        if (rx <= 1e-6f || ry <= 1e-6f) {
            emit_line(p0, p1);
            return;
        }
        constexpr float kPi = 3.14159265358979323846f;
        const float phi = phi_deg * (kPi / 180.0f);
        const float cos_phi = std::cos(phi);
        const float sin_phi = std::sin(phi);
        const float dx2 = 0.5f * (p0.x - p1.x);
        const float dy2 = 0.5f * (p0.y - p1.y);
        const float x1p = cos_phi * dx2 + sin_phi * dy2;
        const float y1p = -sin_phi * dx2 + cos_phi * dy2;

        float rx_sq = rx * rx;
        float ry_sq = ry * ry;
        const float x1p_sq = x1p * x1p;
        const float y1p_sq = y1p * y1p;
        const float lambda = x1p_sq / rx_sq + y1p_sq / ry_sq;
        if (lambda > 1.0f) {
            const float s = std::sqrt(lambda);
            rx *= s;
            ry *= s;
            rx_sq = rx * rx;
            ry_sq = ry * ry;
        }

        const float num = rx_sq * ry_sq - rx_sq * y1p_sq - ry_sq * x1p_sq;
        const float den = rx_sq * y1p_sq + ry_sq * x1p_sq;
        float coef = (den > 1e-12f) ? std::sqrt(std::fmax(0.0f, num / den)) : 0.0f;
        if (large_arc == sweep) {
            coef = -coef;
        }
        const float cxp = coef * (rx * y1p) / ry;
        const float cyp = coef * -(ry * x1p) / rx;
        const float cx = cos_phi * cxp - sin_phi * cyp + 0.5f * (p0.x + p1.x);
        const float cy = sin_phi * cxp + cos_phi * cyp + 0.5f * (p0.y + p1.y);

        const float ux = (x1p - cxp) / rx;
        const float uy = (y1p - cyp) / ry;
        const float theta1 = svg_vec_angle(1.0f, 0.0f, ux, uy);
        float dtheta = svg_vec_angle(ux, uy, (-x1p - cxp) / rx, (-y1p - cyp) / ry);
        if (!sweep && dtheta > 0.0f) {
            dtheta -= 2.0f * kPi;
        } else if (sweep && dtheta < 0.0f) {
            dtheta += 2.0f * kPi;
        }

        if (!std::isfinite(dtheta)) { complete = false; return; }
        const int segs = static_cast<int>(std::ceil(std::fabs(dtheta) / (0.5f * kPi)));
        const int n_segs = (segs > 1) ? segs : 1;
        const float seg_dt = dtheta / static_cast<float>(n_segs);
        const float k = (4.0f / 3.0f) * std::tan(0.25f * seg_dt);

        Vec2 seg_start = p0;
        for (int s = 0; s < n_segs; ++s) {
            const float t0 = theta1 + static_cast<float>(s) * seg_dt;
            const float t1 = theta1 + static_cast<float>(s + 1) * seg_dt;
            const float ct0 = std::cos(t0), st0 = std::sin(t0);
            const float ct1 = std::cos(t1), st1 = std::sin(t1);
            const float ex0 = rx * (ct0 - k * st0);
            const float ey0 = ry * (st0 + k * ct0);
            const float ex1 = rx * (ct1 + k * st1);
            const float ey1 = ry * (st1 - k * ct1);
            const Vec2 c1 = { cx + cos_phi * ex0 - sin_phi * ey0, cy + sin_phi * ex0 + cos_phi * ey0 };
            const Vec2 c2 = { cx + cos_phi * ex1 - sin_phi * ey1, cy + sin_phi * ex1 + cos_phi * ey1 };
            const Vec2 seg_end = (s + 1 == n_segs)
                ? p1
                : Vec2{
                    cx + cos_phi * (rx * ct1) - sin_phi * (ry * st1),
                    cy + sin_phi * (rx * ct1) + cos_phi * (ry * st1),
                };
            emit_cubic(seg_start, c1, c2, seg_end);
            seg_start = seg_end;
        }
    };

    const char* p = svg_path_d.chars;
    const char* end = svg_path_d.chars ? svg_path_d.chars + svg_path_d.length : nullptr;
    char cmd = '\0';
    Vec2 cur = {};
    Vec2 subpath_start = {};
    Vec2 prev_quad_ctrl = {};
    Vec2 prev_cubic_ctrl = {};
    bool has_quad_ctrl = false;
    bool has_cubic_ctrl = false;
    bool subpath_has_segments = false;
    bool subpath_open = false;

    auto close_subpath = [&](bool is_explicit) noexcept {
        if (subpath_has_segments || (is_explicit && stroke_subpath && subpath_open)) {
            if (stroke_subpath) {
                const Vec2 start = map_svg(subpath_start);
                complete = complete && valid_stroke_point(start) && valid_stroke_point(map_svg(cur));
                if (complete) stroke_subpath(stroke_data, {raw, raw_count}, start, is_explicit);
                raw_count = 0;
            } else {
                emit_line(cur, subpath_start, !is_explicit);
            }
            subpath_has_segments = false;
        }
        subpath_open = false;
        cur = subpath_start;
    };

    for (const PathCmd& c : commands) {
        switch (c.verb) {
            case PathVerb::MoveTo: close_subpath(false); cur = c.p1; subpath_start = cur; subpath_open = true; break;
            case PathVerb::LineTo: emit_line(cur, c.p1); cur = c.p1; subpath_has_segments = true; break;
            case PathVerb::QuadTo: emit_quad(cur, c.p1, c.p2); cur = c.p2; subpath_has_segments = true; break;
            case PathVerb::CubicTo: emit_cubic(cur, c.p1, c.p2, c.p3); cur = c.p3; subpath_has_segments = true; break;
            case PathVerb::Close: close_subpath(true); break;
        }
    }
    bool svg_started = false;
    while (complete && p && p < end) {
        p = svg_skip_ws_comma(p, end);
        if (p >= end) {
            break;
        }
        if (svg_is_command_char(*p)) {
            cmd = *p++;
        } else if (cmd == '\0') {
            if (stroke_subpath) complete = false;
            break;
        }
        if (stroke_subpath && !svg_started && cmd != 'M' && cmd != 'm') {
            complete = false;
            break;
        }
        svg_started = true;

        if (cmd == 'Z' || cmd == 'z') {
            close_subpath(true);
            has_quad_ctrl = false;
            has_cubic_ctrl = false;
            cmd = '\0';
            continue;
        }

        const bool rel = (cmd >= 'a' && cmd <= 'z');
        switch (cmd) {
            case 'M':
            case 'm': {
                float x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y)) {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                close_subpath(false);
                cur = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                subpath_start = cur;
                subpath_open = true;
                has_quad_ctrl = false;
                has_cubic_ctrl = false;
                cmd = rel ? 'l' : 'L';
                break;
            }
            case 'L':
            case 'l': {
                float x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y)) {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 nxt = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_line(cur, nxt);
                cur = nxt;
                subpath_has_segments = true;
                has_quad_ctrl = false;
                has_cubic_ctrl = false;
                break;
            }
            case 'H':
            case 'h': {
                float x = 0.0f;
                if (!svg_parse_number(p, end, &x)) {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 nxt = { rel ? (cur.x + x) : x, cur.y };
                emit_line(cur, nxt);
                cur = nxt;
                subpath_has_segments = true;
                has_quad_ctrl = false;
                has_cubic_ctrl = false;
                break;
            }
            case 'V':
            case 'v': {
                float y = 0.0f;
                if (!svg_parse_number(p, end, &y)) {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 nxt = { cur.x, rel ? (cur.y + y) : y };
                emit_line(cur, nxt);
                cur = nxt;
                subpath_has_segments = true;
                has_quad_ctrl = false;
                has_cubic_ctrl = false;
                break;
            }
            case 'Q':
            case 'q': {
                float cx = 0.0f, cy = 0.0f, x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &cx) || !svg_parse_number(p, end, &cy) ||
                    !svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y))
                {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 ctrl = rel ? Vec2{ cur.x + cx, cur.y + cy } : Vec2{ cx, cy };
                const Vec2 nxt  = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_quad(cur, ctrl, nxt);
                cur = nxt;
                prev_quad_ctrl = ctrl;
                has_quad_ctrl = true;
                has_cubic_ctrl = false;
                subpath_has_segments = true;
                break;
            }
            case 'T':
            case 't': {
                float x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y)) {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 ctrl = has_quad_ctrl ? (2.0f * cur - prev_quad_ctrl) : cur;
                const Vec2 nxt  = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_quad(cur, ctrl, nxt);
                cur = nxt;
                prev_quad_ctrl = ctrl;
                has_quad_ctrl = true;
                has_cubic_ctrl = false;
                subpath_has_segments = true;
                break;
            }
            case 'C':
            case 'c': {
                float c1x = 0.0f, c1y = 0.0f, c2x = 0.0f, c2y = 0.0f, x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &c1x) || !svg_parse_number(p, end, &c1y) ||
                    !svg_parse_number(p, end, &c2x) || !svg_parse_number(p, end, &c2y) ||
                    !svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y))
                {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 c1  = rel ? Vec2{ cur.x + c1x, cur.y + c1y } : Vec2{ c1x, c1y };
                const Vec2 c2  = rel ? Vec2{ cur.x + c2x, cur.y + c2y } : Vec2{ c2x, c2y };
                const Vec2 nxt = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_cubic(cur, c1, c2, nxt);
                cur = nxt;
                prev_cubic_ctrl = c2;
                has_cubic_ctrl = true;
                has_quad_ctrl = false;
                subpath_has_segments = true;
                break;
            }
            case 'S':
            case 's': {
                float c2x = 0.0f, c2y = 0.0f, x = 0.0f, y = 0.0f;
                if (!svg_parse_number(p, end, &c2x) || !svg_parse_number(p, end, &c2y) ||
                    !svg_parse_number(p, end, &x) || !svg_parse_number(p, end, &y))
                {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 c1  = has_cubic_ctrl ? (2.0f * cur - prev_cubic_ctrl) : cur;
                const Vec2 c2  = rel ? Vec2{ cur.x + c2x, cur.y + c2y } : Vec2{ c2x, c2y };
                const Vec2 nxt = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_cubic(cur, c1, c2, nxt);
                cur = nxt;
                prev_cubic_ctrl = c2;
                has_cubic_ctrl = true;
                has_quad_ctrl = false;
                subpath_has_segments = true;
                break;
            }
            case 'A':
            case 'a': {
                float rx = 0.0f, ry = 0.0f, phi = 0.0f, x = 0.0f, y = 0.0f;
                bool large_arc = false, sweep = false;
                if (!svg_parse_number(p, end, &rx) || !svg_parse_number(p, end, &ry) ||
                    !svg_parse_number(p, end, &phi) || !svg_parse_flag(p, end, &large_arc) ||
                    !svg_parse_flag(p, end, &sweep) || !svg_parse_number(p, end, &x) ||
                    !svg_parse_number(p, end, &y))
                {
                    if (stroke_subpath) complete = false;
                    p = end;
                    break;
                }
                const Vec2 nxt = rel ? Vec2{ cur.x + x, cur.y + y } : Vec2{ x, y };
                emit_arc(cur, rx, ry, phi, large_arc, sweep, nxt);
                cur = nxt;
                has_quad_ctrl = false;
                has_cubic_ctrl = false;
                subpath_has_segments = true;
                break;
            }
            default:
                if (stroke_subpath) complete = false;
                p = end;
                break;
        }
    }
    close_subpath(false);

    *count = complete ? raw_count : 0;
    if (stroke_subpath && !complete) return nullptr;
    return raw;
}

namespace {

struct StrokeOutline {
    Arena* arena;
    const SvgStrokeDesc* desc;
    float tolerance = 0.0f;
    float dot_tolerance = 0.0f;
    float dash_on = 0.0f;
    float dash_off = 0.0f;
    SlugRawCurve* curves = nullptr;
    uint32_t curve_count = 0;
    uint32_t curve_cap = 0;
    Vec2* points = nullptr;
    uint32_t point_count = 0;
    uint32_t point_cap = 0;
    Vec2* dash_points = nullptr;
    uint32_t dash_point_cap = 0;
    bool complete = true;
};

template<class T>
bool grow_stroke_buffer(Arena* arena, T*& data, uint32_t& capacity) noexcept {
    const uint32_t grown = capacity ? capacity * 2u : 64u;
    T* next = arena->alloc_uninit<T>(grown);
    if (!next) return false;
    if (capacity) std::memcpy(next, data, size_t(capacity) * sizeof(T));
    data = next;
    capacity = grown;
    return true;
}

float stroke_cross(Vec2 a, Vec2 b) noexcept { return a.x * b.y - a.y * b.x; }
float stroke_dot(Vec2 a, Vec2 b) noexcept { return a.x * b.x + a.y * b.y; }

void push_stroke_point(StrokeOutline& out, Vec2 p) noexcept {
    if (!out.complete) return;
    if (out.point_count && stroke_dot(p - out.points[out.point_count - 1], p - out.points[out.point_count - 1]) <= 1e-12f)
        return;
    if (out.point_count == out.point_cap && !grow_stroke_buffer(out.arena, out.points, out.point_cap)) {
        out.complete = false;
        return;
    }
    out.points[out.point_count++] = p;
}

void flatten_stroke_quad(StrokeOutline& out, Vec2 a, Vec2 b, Vec2 c, uint32_t depth) noexcept {
    const Vec2 l = (a + b) * 0.5f, r = (b + c) * 0.5f;
    const Vec2 mid = (l + r) * 0.5f;
    const Vec2 error = mid - (a + c) * 0.5f;
    if (depth == 10u || stroke_dot(error, error) <= out.tolerance * out.tolerance) {
        push_stroke_point(out, c);
        return;
    }
    flatten_stroke_quad(out, a, l, mid, depth + 1u);
    flatten_stroke_quad(out, mid, r, c, depth + 1u);
}

void stroke_polyline_points(StrokeOutline& out, const Vec2* p, uint32_t n, Vec2 start, bool closed) noexcept {
    if (!out.complete || n == 0u) return;

    const auto& desc = *out.desc;
    const float half = desc.stroke_width * 0.5f;
    constexpr float pi = 3.14159265358979323846f;
    const auto right = [](Vec2 d) noexcept -> Vec2 { return {d.y, -d.x}; };
    const auto unit = [](Vec2 d) noexcept { return d / std::hypot(d.x, d.y); };
    Vec2 pen{}, contour_start{};
    bool has_pen = false;
    const auto quad = [&](Vec2 control, Vec2 end) noexcept {
        if (!out.complete) return;
        if (out.curve_count == out.curve_cap && !grow_stroke_buffer(out.arena, out.curves, out.curve_cap)) {
            out.complete = false;
            return;
        }
        out.curves[out.curve_count++] = {pen.x, pen.y, control.x, control.y, end.x, end.y};
        pen = end;
    };
    const auto line = [&](Vec2 end) noexcept {
        if (!has_pen) {
            contour_start = pen = end;
            has_pen = true;
        } else if (pen.x != end.x || pen.y != end.y) {
            quad((pen + end) * 0.5f, end);
        }
    };
    const auto arc = [&](Vec2 center, Vec2 from, Vec2 to, float sweep) noexcept {
        const int steps = static_cast<int>(std::ceil(sweep / (pi * 0.25f)));
        const float step = sweep / static_cast<float>(steps);
        Vec2 u = from;
        for (int i = 0; i < steps; ++i) {
            const Vec2 v = i + 1 == steps ? to : u * std::cos(step) - right(u) * std::sin(step);
            quad(center + (u + v) * (half / (1.0f + stroke_dot(u, v))), center + v * half);
            u = v;
        }
    };

    float path_length = 0.0f;
    for (uint32_t i = 1; i < n; ++i) {
        const Vec2 d = p[i] - p[i - 1];
        path_length += std::hypot(d.x, d.y);
    }
    if (closed && n >= 2u) {
        const Vec2 d = p[0] - p[n - 1u];
        path_length += std::hypot(d.x, d.y);
    }
    if (path_length <= out.dot_tolerance || n < 2u) {
        if (desc.cap == StrokeCap::Round) {
            line(start + Vec2{half, 0});
            arc(start, {1, 0}, {1, 0}, 2.0f * pi);
        } else if (desc.cap == StrokeCap::Square) {
            line(start + Vec2{-half, -half});
            line(start + Vec2{half, -half});
            line(start + Vec2{half, half});
            line(start + Vec2{-half, half});
            line(start + Vec2{-half, -half});
        }
        return;
    }

    if (closed && stroke_dot(p[n - 1] - p[0], p[n - 1] - p[0]) <= 1e-12f) --n;
    if (n < 2u) return;
    const auto join = [&](Vec2 a, Vec2 b, Vec2 c) noexcept {
        const Vec2 incoming = unit(b - a), outgoing = unit(c - b);
        const Vec2 u = right(incoming), v = right(outgoing);
        const float turn = stroke_cross(incoming, outgoing);
        const float cosine = stroke_dot(incoming, outgoing);
        const float denom = 1.0f + cosine;
        if (denom > 1e-5f) {
            const Vec2 bisector = (u + v) / denom;
            const float ratio_sq = stroke_dot(bisector, bisector);
            const bool shallow_round = (turn > 0.0f && desc.join == StrokeJoin::Round &&
                                        turn <= 0.08f && cosine >= 0.995f);
            if ((turn <= 0.0f && ratio_sq <= 16.0f) ||
                shallow_round ||
                (turn > 0.0f && desc.join == StrokeJoin::Miter && ratio_sq <= desc.miter_limit * desc.miter_limit)) {
                line(b + bisector * half);
                return;
            }
        }
        line(b + u * half);
        if (desc.join == StrokeJoin::Round && (turn > 1e-6f || denom <= 1e-5f)) {
            const float sweep = (denom <= 1e-5f) ? pi : std::atan2(turn, cosine);
            arc(b, u, v, sweep);
        } else {
            line(b + v * half);
        }
    };

    const auto trim = [&](Vec2 a, Vec2 b) noexcept {
        const float turn = stroke_cross(a, b);
        const float denom = 1.0f + stroke_dot(a, b);
        if (denom <= 1e-5f) return INFINITY;
        return turn * half / denom;
    };
    const uint32_t edges = closed ? n : n - 1u;
    bool folded = false;
    for (uint32_t i = 0; i < edges; ++i) {
        const uint32_t j = (i + 1u) % n;
        const Vec2 delta = p[j] - p[i];
        const float length = std::hypot(delta.x, delta.y);
        const Vec2 direction = delta / length;
        const float from = i > 0 || closed ? trim(unit(p[i] - p[(i + n - 1u) % n]), direction) : 0.0f;
        const float to = j < n - 1u || closed ? trim(direction, unit(p[(j + 1u) % n] - p[j])) : 0.0f;
        if (std::fmax(from, 0.0f) + std::fmax(to, 0.0f) >= length ||
            std::fmin(from, 0.0f) + std::fmin(to, 0.0f) <= -length) {
            folded = true;
            break;
        }
    }
    if (folded) {
        // A tight inside offset can cross its neighbors. Build the union from
        // positive-winding strips and outside joins to keep the interior filled.
        for (uint32_t i = 0; i < edges; ++i) {
            const uint32_t j = (i + 1u) % n;
            const Vec2 dir = unit(p[j] - p[i]), normal = right(dir);
            const bool first = !closed && i == 0, last = !closed && j == n - 1u;
            const Vec2 a = first && desc.cap == StrokeCap::Square ? p[i] - dir * half : p[i];
            const Vec2 b = last && desc.cap == StrokeCap::Square ? p[j] + dir * half : p[j];
            has_pen = false;
            line(a + normal * half);
            line(b + normal * half);
            if (last && desc.cap == StrokeCap::Round) arc(b, normal, -normal, pi);
            else line(b - normal * half);
            line(a - normal * half);
            if (first && desc.cap == StrokeCap::Round) arc(a, -normal, normal, pi);
            else line(contour_start);

            if (last) continue;
            Vec2 before = p[i], after = p[(j + 1u) % n];
            const float turn = stroke_cross(dir, unit(after - p[j]));
            if (turn < 0.0f) std::swap(before, after);
            const Vec2 u = right(unit(p[j] - before)), v = right(unit(after - p[j]));
            has_pen = false;
            line(p[j]);
            line(p[j] + u * half);
            join(before, p[j], after);
            line(p[j] + v * half);
            line(contour_start);
        }
        return;
    }

    // Traversing the right rail in each direction produces opposite winding for
    // closed paths. The shader takes absolute winding, so the outer contour of
    // each subpath contributes the same sign regardless of path direction.
    for (uint32_t rail = 0; rail < 2; ++rail) {
        const auto at = [&](uint32_t i) noexcept { return p[rail ? n - 1u - i : i]; };
        const Vec2 first_dir = unit(at(1) - at(0));
        const Vec2 last_dir = unit(at(n - 1) - at(n - 2));
        const float extension = desc.cap == StrokeCap::Square ? half : 0.0f;
        if (closed) has_pen = false;
        else if (rail == 0) line(at(0) + right(first_dir) * half - first_dir * extension);
        const uint32_t first = closed ? 0u : 1u;
        const uint32_t end = closed ? n : n - 1u;
        for (uint32_t i = first; i < end; ++i)
            join(at((i + n - 1) % n), at(i), at((i + 1) % n));
        if (closed) {
            line(contour_start);
        } else {
            const Vec2 normal = right(last_dir);
            const Vec2 cap = at(n - 1) + last_dir * extension;
            line(cap + normal * half);
            if (desc.cap == StrokeCap::Round) arc(cap, normal, -normal, pi);
            else line(cap - normal * half);
        }
    }
}

void stroke_subpath(void* data, std::span<const SlugRawCurve> source, Vec2 start, bool closed) noexcept {
    auto& out = *static_cast<StrokeOutline*>(data);
    if (!out.complete) return;
    out.point_count = 0;
    push_stroke_point(out, start);
    for (const SlugRawCurve& c : source)
        flatten_stroke_quad(out, {c.p1x, c.p1y}, {c.p2x, c.p2y}, {c.p3x, c.p3y}, 0);
    if (!out.complete) return;

    if (out.dash_on <= 1e-4f || out.dash_off <= 1e-4f || out.point_count < 2u) {
        stroke_polyline_points(out, out.points, out.point_count, start, closed);
        return;
    }

    const Vec2* p = out.points;
    uint32_t n = out.point_count;
    if (closed && stroke_dot(p[n - 1u] - p[0], p[n - 1u] - p[0]) <= 1e-12f) --n;
    if (n < 2u) {
        stroke_polyline_points(out, out.points, out.point_count, start, closed);
        return;
    }
    const uint32_t edges = closed ? n : n - 1u;
    float total_len = 0.0f;
    for (uint32_t i = 0u; i < edges; ++i) {
        const Vec2 d = p[(i + 1u) % n] - p[i];
        total_len += std::hypot(d.x, d.y);
    }
    const float period = out.dash_on + out.dash_off;
    if (period <= 1e-4f || total_len / period > 4096.0f) {
        stroke_polyline_points(out, out.points, out.point_count, start, closed);
        return;
    }

    uint32_t dash_n = 0u;
    const auto push_dash_pt = [&](Vec2 pt) noexcept {
        if (!out.complete) return;
        if (dash_n > 0u && stroke_dot(pt - out.dash_points[dash_n - 1u], pt - out.dash_points[dash_n - 1u]) <= 1e-12f)
            return;
        if (dash_n == out.dash_point_cap && !grow_stroke_buffer(out.arena, out.dash_points, out.dash_point_cap)) {
            out.complete = false;
            return;
        }
        out.dash_points[dash_n++] = pt;
    };

    bool drawing = true;
    float phase_rem = out.dash_on;
    push_dash_pt(p[0]);
    for (uint32_t i = 0u; i < edges && out.complete; ++i) {
        Vec2 cur = p[i];
        const Vec2 dst = p[(i + 1u) % n];
        const Vec2 delta = dst - cur;
        float seg_rem = std::hypot(delta.x, delta.y);
        if (seg_rem <= 1e-6f) continue;
        const Vec2 dir = delta / seg_rem;
        while (seg_rem > 1e-6f && out.complete) {
            const float step = (phase_rem < seg_rem) ? phase_rem : seg_rem;
            cur = cur + dir * step;
            seg_rem -= step;
            phase_rem -= step;
            if (drawing) push_dash_pt(cur);
            if (phase_rem <= 1e-6f) {
                if (drawing) {
                    if (dash_n > 0u) stroke_polyline_points(out, out.dash_points, dash_n, out.dash_points[0], false);
                    dash_n = 0u;
                    drawing = false;
                    phase_rem = out.dash_off;
                } else {
                    drawing = true;
                    phase_rem = out.dash_on;
                    dash_n = 0u;
                    push_dash_pt(cur);
                }
            }
        }
    }
    if (drawing && dash_n > 0u && out.complete) {
        stroke_polyline_points(out, out.dash_points, dash_n, out.dash_points[0], false);
    }
}

uint32_t evenodd_root_code(float y1, float y2, float y3) noexcept {
    const uint32_t i1 = std::bit_cast<uint32_t>(y1) >> 31u;
    const uint32_t i2 = std::bit_cast<uint32_t>(y2) >> 30u;
    const uint32_t i3 = std::bit_cast<uint32_t>(y3) >> 29u;
    uint32_t shift = (i2 & 2u) | (i1 & ~2u);
    shift = (i3 & 4u) | (shift & ~4u);
    return (0x2E74u >> shift) & 0x0101u;
}

bool evenodd_point_in_contour(const SlugRawCurve* curves, uint32_t begin, uint32_t end, Vec2 q) noexcept {
    bool inside = false;
    for (uint32_t i = begin; i < end; ++i) {
        const SlugRawCurve& c = curves[i];
        const float y1 = c.p1y - q.y;
        const float y2 = c.p2y - q.y;
        const float y3 = c.p3y - q.y;
        const uint32_t code = evenodd_root_code(y1, y2, y3);
        if (code == 0u) continue;
        const float x1 = c.p1x - q.x;
        const float x2 = c.p2x - q.x;
        const float x3 = c.p3x - q.x;
        const float ay = y1 - 2.0f * y2 + y3;
        const float by = y1 - y2;
        float t1 = 0.0f, t2 = 0.0f;
        if (std::fabs(ay) < (1.0f / 65536.0f)) {
            const float t = (std::fabs(by) > 1e-6f) ? std::fmax(-1e4f, std::fmin(1e4f, y1 * (0.5f / by))) : 0.5f;
            t1 = t;
            t2 = t;
        } else {
            const float ra = 1.0f / ay;
            const float d = std::sqrt(std::fmax(by * by - ay * y1, 0.0f));
            t1 = (by - d) * ra;
            t2 = (by + d) * ra;
        }
        const float ax = x1 - 2.0f * x2 + x3;
        const float bx = x1 - x2;
        if ((code & 1u) != 0u) {
            const float rx1 = (ax * t1 - 2.0f * bx) * t1 + x1;
            if (rx1 > 0.0f) inside = !inside;
        }
        if ((code & 0x0100u) != 0u) {
            const float rx2 = (ax * t2 - 2.0f * bx) * t2 + x1;
            if (rx2 > 0.0f) inside = !inside;
        }
    }
    return inside;
}

bool evenodd_point_in_curves_f64(const SlugRawCurve* curves, uint32_t count, double qx, double qy) noexcept {
    bool inside = false;
    for (uint32_t i = 0u; i < count; ++i) {
        const SlugRawCurve& c = curves[i];
        const double y1 = double(c.p1y) - qy;
        const double y2 = double(c.p2y) - qy;
        const double y3 = double(c.p3y) - qy;
        const uint32_t i1 = (y1 < 0.0) ? 1u : 0u;
        const uint32_t i2 = (y2 < 0.0) ? 2u : 0u;
        const uint32_t i3 = (y3 < 0.0) ? 4u : 0u;
        const uint32_t code = (0x2E74u >> (i1 | i2 | i3)) & 0x0101u;
        if (code == 0u) continue;
        const double x1 = double(c.p1x) - qx;
        const double x2 = double(c.p2x) - qx;
        const double x3 = double(c.p3x) - qx;
        const double ay = y1 - 2.0 * y2 + y3;
        const double by = y1 - y2;
        double t1 = 0.0, t2 = 0.0;
        if (std::fabs(ay) < 1e-12) {
            const double t = (std::fabs(by) > 1e-12) ? std::fmax(-1e6, std::fmin(1e6, y1 * (0.5 / by))) : 0.5;
            t1 = t;
            t2 = t;
        } else {
            const double ra = 1.0 / ay;
            const double d = std::sqrt(std::fmax(by * by - ay * y1, 0.0));
            t1 = (by - d) * ra;
            t2 = (by + d) * ra;
        }
        const double ax = x1 - 2.0 * x2 + x3;
        const double bx = x1 - x2;
        if ((code & 1u) != 0u) {
            const double rx1 = (ax * t1 - 2.0 * bx) * t1 + x1;
            if (rx1 > 0.0) inside = !inside;
        }
        if ((code & 0x0100u) != 0u) {
            const double rx2 = (ax * t2 - 2.0 * bx) * t2 + x1;
            if (rx2 > 0.0) inside = !inside;
        }
    }
    return inside;
}

struct EoSeg {
    double x0, y0, x1, y1;
    uint32_t contour_id;
    uint32_t local_idx;
    uint32_t contour_seg_count;
};

void eo_flatten_quad(
    double x0, double y0, double x1, double y1, double x2, double y2,
    double tol_sq, uint32_t depth, uint32_t min_depth, uint32_t contour_id, PodBuf<EoSeg>& out) noexcept
{
    const double mx = 0.5 * (x0 + x2);
    const double my = 0.5 * (y0 + y2);
    const double dx = x1 - mx;
    const double dy = y1 - my;
    const double dev_sq = dx * dx + dy * dy;
    const double cx = x2 - x0;
    const double cy = y2 - y0;
    const double chord_sq = cx * cx + cy * cy;
    const double cross = (x1 - x0) * cy - (y1 - y0) * cx;
    const bool must_split = (depth < min_depth) && (cross * cross > 1e-20 * chord_sq);
    if (!must_split && (depth >= 6u || dev_sq <= tol_sq)) {
        if (chord_sq > 1e-16) {
            out.push(EoSeg{x0, y0, x2, y2, contour_id, 0u, 0u});
        }
        return;
    }
    const double x01 = 0.5 * (x0 + x1), y01 = 0.5 * (y0 + y1);
    const double x12 = 0.5 * (x1 + x2), y12 = 0.5 * (y1 + y2);
    const double x012 = 0.5 * (x01 + x12), y012 = 0.5 * (y01 + y12);
    eo_flatten_quad(x0, y0, x01, y01, x012, y012, tol_sq, depth + 1u, min_depth, contour_id, out);
    eo_flatten_quad(x012, y012, x12, y12, x2, y2, tol_sq, depth + 1u, min_depth, contour_id, out);
}

double eo_point_seg_dist_sq(double px, double py, double ax, double ay, double bx, double by) noexcept {
    const double dx = bx - ax, dy = by - ay;
    const double len2 = dx * dx + dy * dy;
    if (len2 <= 1e-20) return (px - ax) * (px - ax) + (py - ay) * (py - ay);
    double t = ((px - ax) * dx + (py - ay) * dy) / len2;
    if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
    const double cx = ax + t * dx - px;
    const double cy = ay + t * dy - py;
    return cx * cx + cy * cy;
}

bool eo_segs_adjacent(const EoSeg& a, const EoSeg& b) noexcept {
    if (a.contour_id != b.contour_id || a.contour_seg_count < 2u) return false;
    const uint32_t n = a.contour_seg_count;
    return ((a.local_idx + 1u) % n == b.local_idx) || ((b.local_idx + 1u) % n == a.local_idx);
}

bool eo_segs_intersect(const EoSeg& a, const EoSeg& b, double eps, double* out_ta, double* out_tb, bool* out_collinear) noexcept {
    *out_collinear = false;
    const double a_minx = std::fmin(a.x0, a.x1) - eps, a_maxx = std::fmax(a.x0, a.x1) + eps;
    const double b_minx = std::fmin(b.x0, b.x1) - eps, b_maxx = std::fmax(b.x0, b.x1) + eps;
    if (a_maxx < b_minx || b_maxx < a_minx) return false;
    const double a_miny = std::fmin(a.y0, a.y1) - eps, a_maxy = std::fmax(a.y0, a.y1) + eps;
    const double b_miny = std::fmin(b.y0, b.y1) - eps, b_maxy = std::fmax(b.y0, b.y1) + eps;
    if (a_maxy < b_miny || b_maxy < a_miny) return false;

    const double dax = a.x1 - a.x0, day = a.y1 - a.y0;
    const double dbx = b.x1 - b.x0, dby = b.y1 - b.y0;
    const double denom = dax * dby - day * dbx;
    const double la2 = dax * dax + day * day;
    const double lb2 = dbx * dbx + dby * dby;
    if (la2 <= 1e-20 || lb2 <= 1e-20) return false;

    const double qpx = b.x0 - a.x0, qpy = b.y0 - a.y0;
    const bool adj = eo_segs_adjacent(a, b);
    if (std::fabs(denom) <= 1e-10 * std::sqrt(la2 * lb2)) {
        const double cross_qp = qpx * day - qpy * dax;
        if (cross_qp * cross_qp > eps * eps * la2) return false;
        const double t0 = (qpx * dax + qpy * day) / la2;
        const double t1 = ((b.x1 - a.x0) * dax + (b.y1 - a.y0) * day) / la2;
        const double tlo = std::fmin(t0, t1), thi = std::fmax(t0, t1);
        const double teps = eps / std::sqrt(la2);
        if (thi < -teps || tlo > 1.0 + teps) return false;
        if (adj) {
            if (dax * dbx + day * dby >= 0.0) return false;
        }
        *out_collinear = true;
        return true;
    }

    const double ta = (qpx * dby - qpy * dbx) / denom;
    const double tb = (qpx * day - qpy * dax) / denom;
    const double ta_eps = eps / std::sqrt(la2);
    const double tb_eps = eps / std::sqrt(lb2);
    if (ta < -ta_eps || ta > 1.0 + ta_eps || tb < -tb_eps || tb > 1.0 + tb_eps) return false;
    if (adj) {
        const bool a_end = (ta <= ta_eps || ta >= 1.0 - ta_eps);
        const bool b_end = (tb <= tb_eps || tb >= 1.0 - tb_eps);
        if (a_end && b_end) return false;
    }
    *out_ta = std::fmax(0.0, std::fmin(1.0, ta));
    *out_tb = std::fmax(0.0, std::fmin(1.0, tb));
    return true;
}

bool decompose_evenodd_planar(
    const SlugRawCurve* raw,
    uint32_t raw_count,
    const EoSeg* segs,
    uint32_t seg_count,
    double eps,
    Arena* arena,
    const SlugRawCurve** out_curves_ptr,
    uint32_t* out_count) noexcept
{
    constexpr uint32_t kMaxPlanarSegs = 4096u;
    if (!segs || seg_count == 0u || seg_count > kMaxPlanarSegs) return false;

    struct SplitEntry { uint32_t seg_idx; double t; };
    struct Vert { double x, y; };
    struct UEdge { uint32_t u, v; };
    struct HalfEdge {
        uint32_t from, to, twin;
        double angle;
        uint32_t next;
        int32_t face;
    };

    PodBuf<SplitEntry> splits = {};
    PodBuf<Vert> verts = {};
    PodBuf<UEdge> uedges = {};
    PodBuf<HalfEdge> hedges = {};
    PodBuf<uint32_t> adj_head = {};
    PodBuf<uint32_t> adj_cnt = {};
    PodBuf<uint32_t> adj_list = {};
    PodBuf<uint8_t> face_fill = {};
    auto cleanup = [&]() noexcept {
        splits.destroy();
        verts.destroy();
        uedges.destroy();
        hedges.destroy();
        adj_head.destroy();
        adj_cnt.destroy();
        adj_list.destroy();
        face_fill.destroy();
    };

    for (uint32_t i = 0u; i < seg_count; ++i) {
        if (!splits.push({i, 0.0}) || !splits.push({i, 1.0})) { cleanup(); return false; }
    }
    for (uint32_t i = 0u; i < seg_count; ++i) {
        const EoSeg& a = segs[i];
        const double dax = a.x1 - a.x0, day = a.y1 - a.y0;
        const double la2 = dax * dax + day * day;
        if (la2 <= 1e-20) continue;
        for (uint32_t j = i + 1u; j < seg_count; ++j) {
            const EoSeg& b = segs[j];
            double ta = 0.0, tb = 0.0;
            bool col = false;
            if (!eo_segs_intersect(a, b, eps, &ta, &tb, &col)) continue;
            if (col) {
                const double dbx = b.x1 - b.x0, dby = b.y1 - b.y0;
                const double lb2 = dbx * dbx + dby * dby;
                if (lb2 <= 1e-20) continue;
                const double ta0 = ((b.x0 - a.x0) * dax + (b.y0 - a.y0) * day) / la2;
                const double ta1 = ((b.x1 - a.x0) * dax + (b.y1 - a.y0) * day) / la2;
                const double tb0 = ((a.x0 - b.x0) * dbx + (a.y0 - b.y0) * dby) / lb2;
                const double tb1 = ((a.x1 - b.x0) * dbx + (a.y1 - b.y0) * dby) / lb2;
                if (ta0 > 0.0 && ta0 < 1.0 && !splits.push({i, ta0})) { cleanup(); return false; }
                if (ta1 > 0.0 && ta1 < 1.0 && !splits.push({i, ta1})) { cleanup(); return false; }
                if (tb0 > 0.0 && tb0 < 1.0 && !splits.push({j, tb0})) { cleanup(); return false; }
                if (tb1 > 0.0 && tb1 < 1.0 && !splits.push({j, tb1})) { cleanup(); return false; }
            } else {
                if (!splits.push({i, ta}) || !splits.push({j, tb})) { cleanup(); return false; }
            }
        }
    }

    std::sort(splits.data, splits.data + splits.count, [](const SplitEntry& a, const SplitEntry& b) noexcept {
        return a.seg_idx < b.seg_idx || (a.seg_idx == b.seg_idx && a.t < b.t);
    });

    const double eps2 = eps * eps;
    auto weld_vertex = [&](double x, double y) noexcept -> uint32_t {
        for (uint32_t k = 0u; k < verts.count; ++k) {
            const double dx = verts.data[k].x - x;
            const double dy = verts.data[k].y - y;
            if (dx * dx + dy * dy <= eps2) return k;
        }
        const uint32_t id = verts.count;
        if (!verts.push({x, y})) return UINT32_MAX;
        return id;
    };

    uint32_t s_pos = 0u;
    while (s_pos < splits.count) {
        const uint32_t si = splits.data[s_pos].seg_idx;
        uint32_t s_end = s_pos + 1u;
        while (s_end < splits.count && splits.data[s_end].seg_idx == si) ++s_end;
        const EoSeg& s = segs[si];
        const double dx = s.x1 - s.x0, dy = s.y1 - s.y0;
        const double len = std::hypot(dx, dy);
        if (len > eps) {
            const double teps = eps / len;
            double prev_t = splits.data[s_pos].t;
            uint32_t prev_v = weld_vertex(s.x0 + prev_t * dx, s.y0 + prev_t * dy);
            if (prev_v == UINT32_MAX) { cleanup(); return false; }
            for (uint32_t k = s_pos + 1u; k < s_end; ++k) {
                const double cur_t = splits.data[k].t;
                if (cur_t - prev_t <= teps) continue;
                const uint32_t cur_v = weld_vertex(s.x0 + cur_t * dx, s.y0 + cur_t * dy);
                if (cur_v == UINT32_MAX) { cleanup(); return false; }
                if (cur_v != prev_v) {
                    const uint32_t lo = prev_v < cur_v ? prev_v : cur_v;
                    const uint32_t hi = prev_v < cur_v ? cur_v : prev_v;
                    if (!uedges.push({lo, hi})) { cleanup(); return false; }
                }
                prev_t = cur_t;
                prev_v = cur_v;
            }
        }
        s_pos = s_end;
    }

    if (uedges.count < 3u || verts.count < 3u) { cleanup(); return false; }

    std::sort(uedges.data, uedges.data + uedges.count, [](const UEdge& a, const UEdge& b) noexcept {
        return a.u < b.u || (a.u == b.u && a.v < b.v);
    });
    uint32_t unique_e = 0u;
    for (uint32_t i = 0u; i < uedges.count; ++i) {
        if (unique_e == 0u || uedges.data[i].u != uedges.data[unique_e - 1u].u ||
            uedges.data[i].v != uedges.data[unique_e - 1u].v)
        {
            uedges.data[unique_e++] = uedges.data[i];
        }
    }
    uedges.count = unique_e;

    const uint32_t n_verts = verts.count;
    const uint32_t n_he = unique_e * 2u;
    if (!hedges.reserve(n_he) || !adj_head.reserve(n_verts) || !adj_cnt.reserve(n_verts) || !adj_list.reserve(n_he)) {
        cleanup();
        return false;
    }
    adj_head.count = n_verts;
    adj_cnt.count = n_verts;
    std::memset(adj_cnt.data, 0, size_t(n_verts) * sizeof(uint32_t));
    for (uint32_t i = 0u; i < unique_e; ++i) {
        const uint32_t u = uedges.data[i].u, v = uedges.data[i].v;
        const double ux = verts.data[u].x, uy = verts.data[u].y;
        const double vx = verts.data[v].x, vy = verts.data[v].y;
        const uint32_t h0 = i * 2u, h1 = i * 2u + 1u;
        hedges.push({u, v, h1, std::atan2(vy - uy, vx - ux), UINT32_MAX, -1});
        hedges.push({v, u, h0, std::atan2(uy - vy, ux - vx), UINT32_MAX, -1});
        ++adj_cnt.data[u];
        ++adj_cnt.data[v];
    }
    uint32_t total_adj = 0u;
    for (uint32_t v = 0u; v < n_verts; ++v) {
        adj_head.data[v] = total_adj;
        total_adj += adj_cnt.data[v];
        adj_cnt.data[v] = 0u;
    }
    adj_list.count = total_adj;
    for (uint32_t h = 0u; h < n_he; ++h) {
        const uint32_t v = hedges.data[h].from;
        adj_list.data[adj_head.data[v] + adj_cnt.data[v]++] = h;
    }
    for (uint32_t v = 0u; v < n_verts; ++v) {
        uint32_t* begin = adj_list.data + adj_head.data[v];
        const uint32_t deg = adj_cnt.data[v];
        std::sort(begin, begin + deg, [&](uint32_t a, uint32_t b) noexcept {
            return hedges.data[a].angle < hedges.data[b].angle;
        });
    }
    for (uint32_t v = 0u; v < n_verts; ++v) {
        const uint32_t* list = adj_list.data + adj_head.data[v];
        const uint32_t deg = adj_cnt.data[v];
        for (uint32_t k = 0u; k < deg; ++k) {
            const uint32_t twin_h = list[k];
            const uint32_t in_h = hedges.data[twin_h].twin;
            const uint32_t next_h = list[(k + deg - 1u) % deg];
            hedges.data[in_h].next = next_h;
        }
    }

    int32_t face_count = 0;
    for (uint32_t h0 = 0u; h0 < n_he; ++h0) {
        if (hedges.data[h0].face >= 0) continue;
        const int32_t fid = face_count++;
        uint32_t cur = h0;
        uint32_t guard = 0u;
        double best_clear_sq = -1.0;
        double best_qx = 0.0, best_qy = 0.0;
        while (cur < n_he && hedges.data[cur].face < 0 && guard <= n_he) {
            hedges.data[cur].face = fid;
            const Vert& a = verts.data[hedges.data[cur].from];
            const Vert& b = verts.data[hedges.data[cur].to];
            const double dx = b.x - a.x, dy = b.y - a.y;
            const double len = std::hypot(dx, dy);
            if (len > eps) {
                const double mx = 0.5 * (a.x + b.x);
                const double my = 0.5 * (a.y + b.y);
                double min_d2 = len * len;
                const uint32_t edge_id = cur >> 1u;
                for (uint32_t ei = 0u; ei < unique_e; ++ei) {
                    if (ei == edge_id) continue;
                    const Vert& ea = verts.data[uedges.data[ei].u];
                    const Vert& eb = verts.data[uedges.data[ei].v];
                    const double d2 = eo_point_seg_dist_sq(mx, my, ea.x, ea.y, eb.x, eb.y);
                    if (d2 < min_d2) min_d2 = d2;
                }
                if (min_d2 > best_clear_sq) {
                    best_clear_sq = min_d2;
                    const double step = std::fmin(std::sqrt(min_d2) * 0.25, len * 0.1);
                    best_qx = mx + (-dy / len) * step;
                    best_qy = my + (dx / len) * step;
                }
            }
            cur = hedges.data[cur].next;
            ++guard;
        }
        const uint8_t filled = (best_clear_sq > 0.0 && evenodd_point_in_curves_f64(raw, raw_count, best_qx, best_qy)) ? 1u : 0u;
        if (!face_fill.push(filled)) { cleanup(); return false; }
    }

    uint32_t emit_cnt = 0u;
    for (uint32_t h = 0u; h < n_he; ++h) {
        const int32_t fl = hedges.data[h].face;
        const int32_t fr = hedges.data[hedges.data[h].twin].face;
        if (fl >= 0 && fr >= 0 && face_fill.data[fl] == 1u && face_fill.data[fr] == 0u) {
            ++emit_cnt;
        }
    }
    SlugRawCurve* out_curves = emit_cnt > 0u ? arena->alloc_uninit<SlugRawCurve>(emit_cnt) : nullptr;
    if (emit_cnt > 0u && !out_curves) { cleanup(); return false; }
    uint32_t wi = 0u;
    for (uint32_t h = 0u; h < n_he; ++h) {
        const int32_t fl = hedges.data[h].face;
        const int32_t fr = hedges.data[hedges.data[h].twin].face;
        if (fl >= 0 && fr >= 0 && face_fill.data[fl] == 1u && face_fill.data[fr] == 0u) {
            const Vert& a = verts.data[hedges.data[h].from];
            const Vert& b = verts.data[hedges.data[h].to];
            const float ax = static_cast<float>(a.x), ay = static_cast<float>(a.y);
            const float bx = static_cast<float>(b.x), by = static_cast<float>(b.y);
            out_curves[wi++] = SlugRawCurve{ ax, ay, 0.5f * (ax + bx), 0.5f * (ay + by), bx, by };
        }
    }
    cleanup();
    *out_curves_ptr = out_curves;
    *out_count = wi;
    return true;
}

} // namespace

const SlugRawCurve* normalize_evenodd_contours(SlugRawCurve* raw, uint32_t* io_count, Arena* arena) noexcept {
    if (!raw || !io_count || *io_count < 2u || !arena) return raw;
    const uint32_t count = *io_count;
    struct ContourSpan {
        uint32_t begin;
        uint32_t end;
        float    min_x, min_y, max_x, max_y;
        float    signed_area;
        Vec2     sample_pt;
    };
    const size_t mark = arena->mark();
    uint32_t span_cap = 16u;
    uint32_t span_cnt = 0u;
    auto* spans = arena->alloc_uninit<ContourSpan>(span_cap);
    if (!spans) return raw;

    float all_minx = raw[0].p1x, all_maxx = raw[0].p1x;
    float all_miny = raw[0].p1y, all_maxy = raw[0].p1y;

    auto push_span = [&](uint32_t b, uint32_t e) noexcept -> bool {
        if (e <= b) return true;
        if (span_cnt == span_cap) {
            const uint32_t next_cap = span_cap * 2u;
            auto* grown = arena->alloc_uninit<ContourSpan>(next_cap);
            if (!grown) return false;
            std::memcpy(grown, spans, size_t(span_cnt) * sizeof(ContourSpan));
            spans = grown;
            span_cap = next_cap;
        }
        float mnx = raw[b].p1x, mxx = mnx, mny = raw[b].p1y, mxy = mny;
        double area2 = 0.0;
        float best_score = -1.0f;
        Vec2 sample = {raw[b].p1x, raw[b].p1y};
        constexpr float t = 0.37123f;
        constexpr float mt = 1.0f - t;
        for (uint32_t i = b; i < e; ++i) {
            const SlugRawCurve& c = raw[i];
            mnx = std::fmin(mnx, std::fmin(c.p1x, std::fmin(c.p2x, c.p3x)));
            mxx = std::fmax(mxx, std::fmax(c.p1x, std::fmax(c.p2x, c.p3x)));
            mny = std::fmin(mny, std::fmin(c.p1y, std::fmin(c.p2y, c.p3y)));
            mxy = std::fmax(mxy, std::fmax(c.p1y, std::fmax(c.p2y, c.p3y)));
            const double c01 = double(c.p1x) * double(c.p2y) - double(c.p2x) * double(c.p1y);
            const double c02 = double(c.p1x) * double(c.p3y) - double(c.p3x) * double(c.p1y);
            const double c12 = double(c.p2x) * double(c.p3y) - double(c.p3x) * double(c.p2y);
            area2 += (2.0 * c01 + c02 + 2.0 * c12) / 3.0;
            const float dy = std::fabs(c.p3y - c.p1y);
            const float len = std::hypot(c.p3x - c.p1x, c.p3y - c.p1y);
            const float score = dy * 4.0f + len;
            if (score > best_score) {
                best_score = score;
                sample = {
                    mt * mt * c.p1x + 2.0f * mt * t * c.p2x + t * t * c.p3x,
                    mt * mt * c.p1y + 2.0f * mt * t * c.p2y + t * t * c.p3y,
                };
            }
        }
        all_minx = std::fmin(all_minx, mnx);
        all_maxx = std::fmax(all_maxx, mxx);
        all_miny = std::fmin(all_miny, mny);
        all_maxy = std::fmax(all_maxy, mxy);
        spans[span_cnt++] = {b, e, mnx, mny, mxx, mxy, static_cast<float>(area2), sample};
        return true;
    };

    uint32_t c_start = 0u;
    Vec2 start_pt = {raw[0].p1x, raw[0].p1y};
    for (uint32_t i = 1u; i < count; ++i) {
        const SlugRawCurve& prev = raw[i - 1u];
        const SlugRawCurve& cur = raw[i];
        const float gap_dx = cur.p1x - prev.p3x;
        const float gap_dy = cur.p1y - prev.p3y;
        const float close_dx = prev.p3x - start_pt.x;
        const float close_dy = prev.p3y - start_pt.y;
        if (gap_dx * gap_dx + gap_dy * gap_dy > 1e-6f || close_dx * close_dx + close_dy * close_dy <= 1e-6f) {
            if (!push_span(c_start, i)) { arena->rewind(mark); return raw; }
            c_start = i;
            start_pt = {cur.p1x, cur.p1y};
        }
    }
    if (!push_span(c_start, count)) { arena->rewind(mark); return raw; }

    const double span_dim = std::fmax(double(all_maxx - all_minx), double(all_maxy - all_miny));
    const double eps = std::fmax(1e-5, span_dim * 1e-5);
    const double tol = std::fmax(1e-4, span_dim * 5e-4);
    const double tol_sq = tol * tol;
    PodBuf<EoSeg> flat_segs = {};
    bool has_intersection = false;
    if (count <= 2048u) {
        for (uint32_t si = 0u; si < span_cnt; ++si) {
            const uint32_t seg_begin = flat_segs.count;
            const uint32_t min_depth = (spans[si].end - spans[si].begin < 3u) ? 1u : 0u;
            for (uint32_t ci = spans[si].begin; ci < spans[si].end; ++ci) {
                const SlugRawCurve& c = raw[ci];
                eo_flatten_quad(c.p1x, c.p1y, c.p2x, c.p2y, c.p3x, c.p3y, tol_sq, 0u, min_depth, si, flat_segs);
            }
            const uint32_t seg_n = flat_segs.count - seg_begin;
            for (uint32_t k = 0u; k < seg_n; ++k) {
                flat_segs.data[seg_begin + k].local_idx = k;
                flat_segs.data[seg_begin + k].contour_seg_count = seg_n;
            }
        }
        if (flat_segs.count <= 4096u) {
            for (uint32_t i = 0u; i < flat_segs.count && !has_intersection; ++i) {
                for (uint32_t j = i + 1u; j < flat_segs.count; ++j) {
                    double ta = 0.0, tb = 0.0;
                    bool col = false;
                    if (eo_segs_intersect(flat_segs.data[i], flat_segs.data[j], eps, &ta, &tb, &col)) {
                        has_intersection = true;
                        break;
                    }
                }
            }
        }
    }

    if (has_intersection) {
        arena->rewind(mark);
        const SlugRawCurve* decomposed = nullptr;
        uint32_t out_cnt = 0u;
        const bool ok_decomp = decompose_evenodd_planar(
            raw, count, flat_segs.data, flat_segs.count, eps, arena, &decomposed, &out_cnt);
        flat_segs.destroy();
        if (ok_decomp) {
            *io_count = out_cnt;
            return decomposed;
        }
        return raw;
    }
    flat_segs.destroy();

    if (span_cnt < 2u) { arena->rewind(mark); return raw; }

    for (uint32_t i = 0u; i < span_cnt; ++i) {
        const ContourSpan& ci = spans[i];
        if (std::fabs(ci.signed_area) <= 1e-6f) continue;
        uint32_t depth = 0u;
        for (uint32_t j = 0u; j < span_cnt; ++j) {
            if (i == j) continue;
            const ContourSpan& cj = spans[j];
            if (ci.sample_pt.x < cj.min_x || ci.sample_pt.x > cj.max_x ||
                ci.sample_pt.y < cj.min_y || ci.sample_pt.y > cj.max_y)
            {
                continue;
            }
            if (evenodd_point_in_contour(raw, cj.begin, cj.end, ci.sample_pt)) {
                ++depth;
            }
        }
        const bool want_positive = ((depth & 1u) == 0u);
        const bool is_positive = (ci.signed_area > 0.0f);
        if (want_positive != is_positive) {
            uint32_t lo = ci.begin;
            uint32_t hi = ci.end - 1u;
            while (lo < hi) {
                SlugRawCurve a = raw[lo];
                SlugRawCurve b = raw[hi];
                std::swap(a.p1x, a.p3x);
                std::swap(a.p1y, a.p3y);
                std::swap(b.p1x, b.p3x);
                std::swap(b.p1y, b.p3y);
                raw[lo] = b;
                raw[hi] = a;
                ++lo;
                --hi;
            }
            if (lo == hi) {
                std::swap(raw[lo].p1x, raw[lo].p3x);
                std::swap(raw[lo].p1y, raw[lo].p3y);
            }
        }
    }
    arena->rewind(mark);
    return raw;
}

const SlugRawCurve* expand_vector_stroke(
    Context* ctx,
    Str svg_path_d,
    std::span<const PathCmd> commands,
    const SvgStrokeDesc& stroke,
    float dash_on,
    float dash_off,
    float tolerance,
    uint32_t* out_count) noexcept
{
    *out_count = 0u;
    if (!ctx || !std::isfinite(stroke.stroke_width) || stroke.stroke_width <= 0.0f) return nullptr;
    StrokeOutline outline = {
        .arena = &ctx->frame_arena,
        .desc = &stroke,
        .tolerance = std::fmax(tolerance, 0.02f),
        .dot_tolerance = std::fmax(tolerance * 0.1f, 1e-4f),
        .dash_on = (std::isfinite(dash_on) && dash_on > 0.0f) ? dash_on : 0.0f,
        .dash_off = (std::isfinite(dash_off) && dash_off > 0.0f) ? dash_off : 0.0f,
    };
    uint32_t tmp_count = 0u;
    if (!decode_vector_path(ctx, svg_path_d, commands, {}, &tmp_count, stroke_subpath, &outline) || !outline.complete) {
        return nullptr;
    }
    *out_count = outline.curve_count;
    return outline.curves;
}

static bool validate_svg_stroke_desc(const SvgStrokeDesc& desc, Vec4 view_box) noexcept {
    return std::isfinite(desc.stroke_width) && desc.stroke_width > 0.0f &&
           desc.stroke_width < std::fmin(std::fmin(view_box.z, view_box.w) * 32768.0f, 1e16f) &&
           std::isfinite(desc.miter_limit) && desc.miter_limit >= 1.0f &&
           desc.cap <= StrokeCap::Square && desc.join <= StrokeJoin::Bevel;
}

static uint16_t allocate_vector_icon_slot(Context* ctx, uint16_t slot_hint) noexcept {
    if (slot_hint != kInvalidIcon) {
        if (slot_hint >= kMaxVectorIcons) return kInvalidIcon;
        return ensure_vector_icon_cap(&ctx->atlas, uint32_t(slot_hint) + 1u) ? slot_hint : kInvalidIcon;
    }
    for (uint16_t i = 0u; i < ctx->atlas.icon_cap; ++i) {
        if (!ctx->atlas.icons[i].loaded) {
            return i;
        }
    }
    if (ctx->atlas.icon_cap < kMaxVectorIcons) {
        const uint16_t next_slot = ctx->atlas.icon_cap;
        if (ensure_vector_icon_cap(&ctx->atlas, uint32_t(next_slot) + 1u)) {
            return next_slot;
        }
    }
    return kInvalidIcon;
}

static CompiledSlugShape compile_vector_icon_layer(
    Context* ctx,
    Str svg_path_d,
    Vec4 view_box,
    const SvgStrokeDesc* stroke) noexcept
{
    const size_t mark = ctx->frame_arena.mark();
    uint32_t raw_count = 0;
    const SlugRawCurve* raw = nullptr;
    StrokeOutline outline{.arena = &ctx->frame_arena, .desc = stroke};
    if (stroke) {
        outline.dot_tolerance = std::fmin(view_box.z, view_box.w) * 0.001f;
        outline.tolerance = std::fmax(1e-5f, std::fmin(outline.dot_tolerance, stroke->stroke_width / 32.0f));
        if (decode_vector_path(ctx, svg_path_d, {}, view_box, &raw_count, stroke_subpath, &outline) && outline.complete) {
            raw = outline.curves;
            raw_count = outline.curve_count;
        }
    } else {
        raw = decode_vector_path(ctx, svg_path_d, {}, view_box, &raw_count);
    }

    const CompiledSlugShape compiled = compile_slug_contours(
        &ctx->atlas,
        raw,
        raw_count,
        0.0f,
        0.0f,
        view_box.z,
        view_box.w);
    ctx->frame_arena.rewind(mark);
    return compiled;
}

static void mark_icon_registry_dirty(Context* ctx) noexcept {
    if (ctx->headless_ui) ctx->headless_ui->redraw_budget = 2u;
    for (uint32_t i = 0; i < ctx->claimed_window_cap; ++i) {
        if (ctx->claimed_windows[i]) ctx->claimed_windows[i]->ui.redraw_budget = 2u;
    }
}

uint16_t register_svg_layered_icon(
    Context* ctx,
    std::span<const SvgIconLayer> layers,
    Vec4 view_box,
    uint16_t slot_hint) noexcept
{
    if (!ctx || layers.empty() || layers.size() > kMaxVectorIconLayers ||
        !std::isfinite(view_box.x) || !std::isfinite(view_box.y) ||
        !std::isfinite(view_box.z) || !std::isfinite(view_box.w) ||
        view_box.z <= 1e-3f || view_box.w <= 1e-3f)
    {
        return kInvalidIcon;
    }

    for (const SvgIconLayer& layer : layers) {
        if (!layer.path_d.chars || layer.path_d.length == 0u ||
            layer.color_slot >= kMaxVectorIconColorSlots ||
            !std::isfinite(layer.opacity) || layer.opacity < 0.0f)
        {
            return kInvalidIcon;
        }
        if (layer.stroked && !validate_svg_stroke_desc(layer.stroke, view_box)) {
            return kInvalidIcon;
        }
    }

    const uint16_t slot = allocate_vector_icon_slot(ctx, slot_hint);
    if (slot == kInvalidIcon) {
        return kInvalidIcon;
    }

    const uint32_t saved_curves = ctx->atlas.slug_curve_count;
    const uint32_t saved_bands = ctx->atlas.slug_band_count;

    VectorIconEntry entry = {};
    entry.view_size = Vec2{ view_box.z, view_box.w };
    for (size_t i = 0; i < layers.size(); ++i) {
        const SvgIconLayer& layer = layers[i];
        const CompiledSlugShape compiled = compile_vector_icon_layer(
            ctx,
            layer.path_d,
            view_box,
            layer.stroked ? &layer.stroke : nullptr);
        if (!compiled.has_outline) {
            ctx->atlas.slug_curve_count = saved_curves;
            ctx->atlas.slug_band_count = saved_bands;
            return kInvalidIcon;
        }
        entry.layers[i] = VectorIconLayer{
            .band_offset = compiled.band_offset,
            .num_hbands = compiled.num_hbands,
            .num_vbands = compiled.num_vbands,
            .color_slot = layer.color_slot,
            .has_outline = true,
            .opacity = std::fmin(1.0f, layer.opacity),
        };
    }
    entry.layer_count = static_cast<uint8_t>(layers.size());
    entry.loaded = true;
    ctx->atlas.icons[slot] = entry;
    mark_icon_registry_dirty(ctx);
    return slot;
}

uint16_t register_svg_duotone_icon(
    Context* ctx,
    Str fill_path_d,
    Str stroke_path_d,
    const SvgStrokeDesc& stroke_desc,
    float fill_opacity) noexcept
{
    if (!ctx || !std::isfinite(fill_opacity) || fill_opacity < 0.0f) {
        return kInvalidIcon;
    }
    SvgIconLayer layers[2] = {};
    uint32_t count = 0;
    if (fill_path_d.chars && fill_path_d.length > 0u) {
        layers[count++] = SvgIconLayer{
            .path_d = fill_path_d,
            .stroked = false,
            .stroke = {},
            .color_slot = 1u,
            .opacity = std::fmin(1.0f, fill_opacity),
        };
    }
    if (stroke_path_d.chars && stroke_path_d.length > 0u) {
        layers[count++] = SvgIconLayer{
            .path_d = stroke_path_d,
            .stroked = true,
            .stroke = stroke_desc,
            .color_slot = 0u,
            .opacity = 1.0f,
        };
    }
    if (count == 0u) {
        return kInvalidIcon;
    }
    return register_svg_layered_icon(
        ctx,
        std::span<const SvgIconLayer>(layers, count),
        stroke_desc.view_box,
        stroke_desc.slot_hint);
}

uint16_t register_svg_icon(Context* ctx, Str path, Vec4 view_box, uint16_t slot_hint) noexcept {
    const SvgIconLayer layer = {
        .path_d = path,
        .stroked = false,
        .stroke = {},
        .color_slot = 0u,
        .opacity = 1.0f,
    };
    return register_svg_layered_icon(ctx, std::span<const SvgIconLayer>(&layer, 1u), view_box, slot_hint);
}

uint16_t register_svg_stroke_icon(Context* ctx, Str path, const SvgStrokeDesc& desc) noexcept {
    const SvgIconLayer layer = {
        .path_d = path,
        .stroked = true,
        .stroke = desc,
        .color_slot = 0u,
        .opacity = 1.0f,
    };
    return register_svg_layered_icon(ctx, std::span<const SvgIconLayer>(&layer, 1u), desc.view_box, desc.slot_hint);
}

namespace {

struct BuiltinIconDef {
    const char* name;
    const char* path_d;
};

struct BuiltinIconAlias {
    const char* alias;
    const char* canonical;
};

constexpr BuiltinIconDef kBuiltinIcons[] = {
    // Navigation & Layout (17)
    {"chevron-down",       "M 6 9 L 12 15 L 18 9"},
    {"chevron-up",         "M 18 15 L 12 9 L 6 15"},
    {"chevron-left",       "M 15 18 L 9 12 L 15 6"},
    {"chevron-right",      "M 9 18 L 15 12 L 9 6"},
    {"chevrons-up-down",   "M 7 15 L 12 20 L 17 15 M 7 9 L 12 4 L 17 9"},
    {"arrow-left",         "M 19 12 L 5 12 M 12 19 L 5 12 L 12 5"},
    {"arrow-right",        "M 5 12 L 19 12 M 12 5 L 19 12 L 12 19"},
    {"arrow-up",           "M 12 19 L 12 5 M 5 12 L 12 5 L 19 12"},
    {"arrow-down",         "M 12 5 L 12 19 M 19 12 L 12 19 L 5 12"},
    {"arrow-up-right",     "M 7 17 L 17 7 M 7 7 L 17 7 L 17 17"},
    {"external-link",      "M 15 3 L 21 3 L 21 9 M 10 14 L 21 3 M 18 13 L 18 19 A 2 2 0 0 1 16 21 L 5 21 A 2 2 0 0 1 3 19 L 3 8 A 2 2 0 0 1 5 6 L 11 6"},
    {"panel-left",         "M 5 3 L 19 3 A 2 2 0 0 1 21 5 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 5 A 2 2 0 0 1 5 3 Z M 9 3 L 9 21"},
    {"panel-right",        "M 5 3 L 19 3 A 2 2 0 0 1 21 5 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 5 A 2 2 0 0 1 5 3 Z M 15 3 L 15 21"},
    {"layout-grid",        "M 4 3 L 9 3 A 1 1 0 0 1 10 4 L 10 9 A 1 1 0 0 1 9 10 L 4 10 A 1 1 0 0 1 3 9 L 3 4 A 1 1 0 0 1 4 3 Z M 15 3 L 20 3 A 1 1 0 0 1 21 4 L 21 9 A 1 1 0 0 1 20 10 L 15 10 A 1 1 0 0 1 14 9 L 14 4 A 1 1 0 0 1 15 3 Z M 15 14 L 20 14 A 1 1 0 0 1 21 15 L 21 20 A 1 1 0 0 1 20 21 L 15 21 A 1 1 0 0 1 14 20 L 14 15 A 1 1 0 0 1 15 14 Z M 4 14 L 9 14 A 1 1 0 0 1 10 15 L 10 20 A 1 1 0 0 1 9 21 L 4 21 A 1 1 0 0 1 3 20 L 3 15 A 1 1 0 0 1 4 14 Z"},
    {"sidebar",            "M 5 3 L 19 3 A 2 2 0 0 1 21 5 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 5 A 2 2 0 0 1 5 3 Z M 9 3 L 9 21"},
    {"home",               "M 3 10 L 12 3 L 21 10 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 Z M 9 21 L 9 13 L 15 13 L 15 21"},
    {"menu",               "M 4 6 L 20 6 M 4 12 L 20 12 M 4 18 L 20 18"},
    // Actions & Editing (25)
    {"search",             "M 19 11 A 8 8 0 1 0 3 11 A 8 8 0 1 0 19 11 Z M 21 21 L 16.65 16.65"},
    {"plus",               "M 12 5 L 12 19 M 5 12 L 19 12"},
    {"minus",              "M 5 12 L 19 12"},
    {"x",                  "M 18 6 L 6 18 M 6 6 L 18 18"},
    {"check",              "M 20 6 L 9 17 L 4 12"},
    {"copy",               "M 10 8 L 19 8 A 2 2 0 0 1 21 10 L 21 19 A 2 2 0 0 1 19 21 L 10 21 A 2 2 0 0 1 8 19 L 8 10 A 2 2 0 0 1 10 8 Z M 4 16 A 2 2 0 0 1 2 14 L 2 4 A 2 2 0 0 1 4 2 L 14 2 A 2 2 0 0 1 16 4"},
    {"clipboard",          "M 9 2 L 15 2 A 1 1 0 0 1 16 3 L 16 5 A 1 1 0 0 1 15 6 L 9 6 A 1 1 0 0 1 8 5 L 8 3 A 1 1 0 0 1 9 2 Z M 16 4 L 18 4 A 2 2 0 0 1 20 6 L 20 20 A 2 2 0 0 1 18 22 L 6 22 A 2 2 0 0 1 4 20 L 4 6 A 2 2 0 0 1 6 4 L 8 4"},
    {"edit",               "M 12 3 L 5 3 A 2 2 0 0 0 3 5 L 3 19 A 2 2 0 0 0 5 21 L 19 21 A 2 2 0 0 0 21 19 L 21 12 M 18.375 2.625 A 2.121 2.121 0 0 1 21.375 5.625 L 12 15 L 8 16 L 9 12 Z"},
    {"trash",              "M 3 6 L 21 6 M 19 6 L 19 20 A 2 2 0 0 1 17 22 L 7 22 A 2 2 0 0 1 5 20 L 5 6 M 8 6 L 8 4 A 2 2 0 0 1 10 2 L 14 2 A 2 2 0 0 1 16 4 L 16 6 M 10 11 L 10 17 M 14 11 L 14 17"},
    {"refresh-cw",         "M 21 12 A 9 9 0 1 1 18.36 5.64 L 21 8 M 21 3 L 21 8 L 16 8"},
    {"download",           "M 21 15 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 15 M 7 10 L 12 15 L 17 10 M 12 15 L 12 3"},
    {"upload",             "M 21 15 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 15 M 17 8 L 12 3 L 7 8 M 12 3 L 12 15"},
    {"send",               "M 22 2 L 11 13 M 22 2 L 15 22 L 11 13 L 2 9 Z"},
    {"paperclip",          "M 21.44 11.05 L 12.25 20.24 A 6 6 0 0 1 3.76 11.75 L 12.95 2.56 A 4 4 0 0 1 18.61 8.22 L 9.41 17.41 A 2 2 0 0 1 6.58 14.58 L 15.07 6.1"},
    {"sliders-horizontal", "M 21 4 L 14 4 M 10 4 L 3 4 M 21 12 L 12 12 M 8 12 L 3 12 M 21 20 L 16 20 M 12 20 L 3 20 M 14 2 L 14 6 M 8 10 L 8 14 M 16 18 L 16 22"},
    {"filter",             "M 22 3 L 2 3 L 10 12.46 L 10 19 L 14 21 L 14 12.46 Z"},
    {"more-horizontal",    "M 12 12 L 12.05 12 M 19 12 L 19.05 12 M 5 12 L 5.05 12"},
    {"more-vertical",      "M 12 5 L 12 5.05 M 12 12 L 12 12.05 M 12 19 L 12 19.05"},
    {"command",            "M 15 6 L 15 18 A 3 3 0 1 0 18 15 L 6 15 A 3 3 0 1 0 9 18 L 9 6 A 3 3 0 1 0 6 9 L 18 9 A 3 3 0 1 0 15 6 Z"},
    {"sparkles",           "M 12 3 L 14.2 8.8 L 20 11 L 14.2 13.2 L 12 19 L 9.8 13.2 L 4 11 L 9.8 8.8 Z M 19 3 L 19 7 M 17 5 L 21 5 M 5 17 L 5 21 M 3 19 L 7 19"},
    {"play",               "M 6 4 L 20 12 L 6 20 Z"},
    {"pause",              "M 6 4 L 10 4 L 10 20 L 6 20 Z M 14 4 L 18 4 L 18 20 L 14 20 Z"},
    {"square",             "M 5 3 L 19 3 A 2 2 0 0 1 21 5 L 21 19 A 2 2 0 0 1 19 21 L 5 21 A 2 2 0 0 1 3 19 L 3 5 A 2 2 0 0 1 5 3 Z"},
    {"crosshair",          "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 22 12 L 18 12 M 6 12 L 2 12 M 12 6 L 12 2 M 12 22 L 12 18"},
    {"undo",               "M 3 7 L 3 13 L 9 13 M 21 17 A 9 9 0 0 0 6 10.3 L 3 13"},
    // Status, Theme & Objects (28)
    {"info",               "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 12 16 L 12 12 M 12 8 L 12 8.05"},
    {"alert-circle",       "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 12 8 L 12 12 M 12 16 L 12 16.05"},
    {"alert-triangle",     "M 10.29 3.86 L 1.82 18 A 2 2 0 0 0 3.53 21 L 20.47 21 A 2 2 0 0 0 22.18 18 L 13.71 3.86 A 2 2 0 0 0 10.29 3.86 Z M 12 9 L 12 13 M 12 17 L 12 17.05"},
    {"check-circle",       "M 22 11.08 L 22 12 A 10 10 0 1 1 16.07 2.86 M 22 4 L 12 14.01 L 9 11.01"},
    {"circle-dot",         "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 13 12 A 1 1 0 1 0 11 12 A 1 1 0 1 0 13 12 Z"},
    {"clock",              "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 12 6 L 12 12 L 16 14"},
    {"calendar",           "M 5 4 L 19 4 A 2 2 0 0 1 21 6 L 21 20 A 2 2 0 0 1 19 22 L 5 22 A 2 2 0 0 1 3 20 L 3 6 A 2 2 0 0 1 5 4 Z M 16 2 L 16 6 M 8 2 L 8 6 M 3 10 L 21 10"},
    {"sun",                "M 16 12 A 4 4 0 1 0 8 12 A 4 4 0 1 0 16 12 Z M 12 2 L 12 4 M 12 20 L 12 22 M 4.93 4.93 L 6.34 6.34 M 17.66 17.66 L 19.07 19.07 M 2 12 L 4 12 M 20 12 L 22 12 M 6.34 17.66 L 4.93 19.07 M 19.07 4.93 L 17.66 6.34"},
    {"moon",               "M 12 3 A 6 6 0 0 0 21 12 A 9 9 0 1 1 12 3 Z"},
    {"eye",                "M 2 12 C 4.5 7 8 5 12 5 C 16 5 19.5 7 22 12 C 19.5 17 16 19 12 19 C 8 19 4.5 17 2 12 Z M 15 12 A 3 3 0 1 0 9 12 A 3 3 0 1 0 15 12 Z"},
    {"eye-off",            "M 17.94 17.94 A 10.07 10.07 0 0 1 12 19 C 8 19 4.5 17 2 12 C 3.24 9.52 4.86 7.64 6.73 6.45 M 9.9 5.24 A 9.12 9.12 0 0 1 12 5 C 16 5 19.5 7 22 12 C 21.3 13.4 20.42 14.62 19.38 15.62 M 2 2 L 22 22"},
    {"lock",               "M 5 11 L 19 11 A 2 2 0 0 1 21 13 L 21 20 A 2 2 0 0 1 19 22 L 5 22 A 2 2 0 0 1 3 20 L 3 13 A 2 2 0 0 1 5 11 Z M 7 11 L 7 7 A 5 5 0 0 1 17 7 L 17 11"},
    {"unlock",             "M 5 11 L 19 11 A 2 2 0 0 1 21 13 L 21 20 A 2 2 0 0 1 19 22 L 5 22 A 2 2 0 0 1 3 20 L 3 13 A 2 2 0 0 1 5 11 Z M 7 11 L 7 7 A 5 5 0 0 1 16.9 6"},
    {"user",               "M 19 21 L 19 19 A 4 4 0 0 0 15 15 L 9 15 A 4 4 0 0 0 5 19 L 5 21 M 16 7 A 4 4 0 1 0 8 7 A 4 4 0 1 0 16 7 Z"},
    {"users",              "M 16 21 L 16 19 A 4 4 0 0 0 12 15 L 6 15 A 4 4 0 0 0 2 19 L 2 21 M 13 7 A 4 4 0 1 0 5 7 A 4 4 0 1 0 13 7 Z M 22 21 L 22 19 A 4 4 0 0 0 19 15.13 M 16 3.13 A 4 4 0 0 1 16 10.88"},
    {"bell",               "M 18 8 A 6 6 0 0 0 6 8 C 6 15 3 17 3 17 L 21 17 C 21 17 18 15 18 8 M 13.73 21 A 2 2 0 0 1 10.27 21"},
    {"star",               "M 12 2 L 15.09 8.26 L 22 9.27 L 17 14.14 L 18.18 21.02 L 12 17.77 L 5.82 21.02 L 7 14.14 L 2 9.27 L 8.91 8.26 Z"},
    {"heart",              "M 19 14 C 20.49 12.54 22 10.79 22 8.5 A 5.5 5.5 0 0 0 16.5 3 C 14.74 3 13.5 3.5 12 5 C 10.5 3.5 9.26 3 7.5 3 A 5.5 5.5 0 0 0 2 8.5 C 2 10.8 3.5 12.55 5 14 L 12 21 Z"},
    {"folder",             "M 20 20 A 2 2 0 0 0 22 18 L 22 8 A 2 2 0 0 0 20 6 L 12.1 6 A 2 2 0 0 1 10.41 5.1 L 9.6 3.9 A 2 2 0 0 0 7.93 3 L 4 3 A 2 2 0 0 0 2 5 L 2 18 A 2 2 0 0 0 4 20 Z"},
    {"file-text",          "M 15 2 L 6 2 A 2 2 0 0 0 4 4 L 4 20 A 2 2 0 0 0 6 22 L 18 22 A 2 2 0 0 0 20 20 L 20 7 Z M 14 2 L 14 8 L 20 8 M 16 13 L 8 13 M 16 17 L 8 17 M 10 9 L 8 9"},
    {"code",               "M 16 18 L 22 12 L 16 6 M 8 6 L 2 12 L 8 18"},
    {"terminal",           "M 4 17 L 10 11 L 4 5 M 12 19 L 20 19"},
    {"settings",           "M 15 12 A 3 3 0 1 0 9 12 A 3 3 0 1 0 15 12 Z M 19.4 15 A 1.65 1.65 0 0 0 19.73 16.82 L 19.79 16.88 A 2 2 0 0 1 16.96 19.71 L 16.9 19.65 A 1.65 1.65 0 0 0 15.08 19.32 A 1.65 1.65 0 0 0 14.08 20.83 L 14.08 21 A 2 2 0 0 1 10.08 21 L 10.08 20.91 A 1.65 1.65 0 0 0 9 19.4 A 1.65 1.65 0 0 0 7.18 19.73 L 7.12 19.79 A 2 2 0 0 1 4.29 16.96 L 4.35 16.9 A 1.65 1.65 0 0 0 4.68 15.08 A 1.65 1.65 0 0 0 3.17 14.08 L 3 14.08 A 2 2 0 0 1 3 10.08 L 3.09 10.08 A 1.65 1.65 0 0 0 4.6 9 A 1.65 1.65 0 0 0 4.27 7.18 L 4.21 7.12 A 2 2 0 0 1 7.04 4.29 L 7.1 4.35 A 1.65 1.65 0 0 0 8.92 4.68 L 9 4.68 A 1.65 1.65 0 0 0 10 3.17 L 10 3 A 2 2 0 0 1 14 3 L 14 3.09 A 1.65 1.65 0 0 0 15 4.6 A 1.65 1.65 0 0 0 16.82 4.27 L 16.88 4.21 A 2 2 0 0 1 19.71 7.04 L 19.65 7.1 A 1.65 1.65 0 0 0 19.32 8.92 L 19.32 9 A 1.65 1.65 0 0 0 20.83 10 L 21 10 A 2 2 0 0 1 21 14 L 20.91 14 A 1.65 1.65 0 0 0 19.4 15 Z"},
    {"globe",              "M 22 12 A 10 10 0 1 0 2 12 A 10 10 0 1 0 22 12 Z M 2 12 L 22 12 M 12 2 A 15.3 15.3 0 0 1 16 12 A 15.3 15.3 0 0 1 12 22 A 15.3 15.3 0 0 1 8 12 A 15.3 15.3 0 0 1 12 2 Z"},
    {"zap",                "M 13 2 L 3 14 L 12 14 L 11 22 L 21 10 L 12 10 Z"},
    {"layers",             "M 12 2 L 2 7 L 12 12 L 22 7 Z M 2 17 L 12 22 L 22 17 M 2 12 L 12 17 L 22 12"},
    {"inbox",              "M 22 12 L 16 12 L 14 15 L 10 15 L 8 12 L 2 12 M 5.45 5.11 L 2 12 L 2 18 A 2 2 0 0 0 4 20 L 20 20 A 2 2 0 0 0 22 18 L 22 12 L 18.55 5.11 A 2 2 0 0 0 16.76 4 L 7.24 4 A 2 2 0 0 0 5.45 5.11 Z"},
    {"tag",                "M 12 2 L 2 2 L 2 12 L 11.29 21.29 A 2.41 2.41 0 0 0 14.7 21.29 L 21.29 14.7 A 2.41 2.41 0 0 0 21.29 11.29 Z M 7 7 L 7.05 7"},
};

static_assert(ETCH_COUNTOF(kBuiltinIcons) <= FontAtlas::kMaxBuiltinIcons);

constexpr BuiltinIconAlias kBuiltinIconAliases[] = {
    {"close",             "x"},
    {"trash-2",           "trash"},
    {"delete",            "trash"},
    {"refresh",           "refresh-cw"},
    {"reload",            "refresh-cw"},
    {"sync",              "refresh-cw"},
    {"cog",               "settings"},
    {"gear",              "settings"},
    {"sliders",           "sliders-horizontal"},
    {"ellipsis",          "more-horizontal"},
    {"dots",              "more-horizontal"},
    {"ellipsis-vertical", "more-vertical"},
    {"dots-vertical",     "more-vertical"},
    {"pencil",            "edit"},
    {"edit-2",            "edit"},
    {"edit-3",            "edit"},
    {"square-pen",        "edit"},
    {"cmd",               "command"},
    {"magnifying-glass",  "search"},
    {"caret-down",        "chevron-down"},
    {"caret-up",          "chevron-up"},
    {"caret-left",        "chevron-left"},
    {"caret-right",       "chevron-right"},
    {"check-circle-2",    "check-circle"},
    {"circle-check",      "check-circle"},
    {"warning",           "alert-triangle"},
    {"triangle-alert",    "alert-triangle"},
    {"error",             "alert-circle"},
    {"circle-alert",      "alert-circle"},
    {"panel-left-open",   "panel-left"},
    {"panel-left-close",  "panel-left"},
    {"file",              "file-text"},
    {"grid",              "layout-grid"},
    {"target",            "crosshair"},
    {"dot",               "circle-dot"},
    {"link",              "external-link"},
};

bool normalize_builtin_icon_name(Str raw, char* out, uint32_t cap, uint32_t* out_len) noexcept {
    if (!raw.chars || raw.length == 0u || cap < 2u) return false;
    uint32_t s = 0u;
    uint32_t e = raw.length;
    while (s < e && (raw.chars[s] == ' ' || raw.chars[s] == '\t' || raw.chars[s] == '\r' || raw.chars[s] == '\n')) ++s;
    while (e > s && (raw.chars[e - 1u] == ' ' || raw.chars[e - 1u] == '\t' || raw.chars[e - 1u] == '\r' || raw.chars[e - 1u] == '\n')) --e;
    if (s >= e || (e - s) >= cap) return false;
    uint32_t len = 0u;
    for (uint32_t i = s; i < e; ++i) {
        char ch = raw.chars[i];
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
        else if (ch == '_' || ch == ' ') ch = '-';
        out[len++] = ch;
    }
    out[len] = '\0';
    *out_len = len;
    return len > 0u;
}

uint32_t find_builtin_icon_index(const char* name) noexcept {
    for (uint32_t i = 0u; i < ETCH_COUNTOF(kBuiltinIcons); ++i) {
        if (std::strcmp(kBuiltinIcons[i].name, name) == 0) return i;
    }
    for (const BuiltinIconAlias& a : kBuiltinIconAliases) {
        if (std::strcmp(a.alias, name) == 0) {
            for (uint32_t i = 0u; i < ETCH_COUNTOF(kBuiltinIcons); ++i) {
                if (std::strcmp(kBuiltinIcons[i].name, a.canonical) == 0) return i;
            }
            return UINT32_MAX;
        }
    }
    return UINT32_MAX;
}

} // namespace

uint16_t builtin_icon(Context* ctx, Str name) noexcept {
    Context* target = ctx ? ctx : current_context();
    if (!target || !name.chars || name.length == 0u) return kInvalidIcon;
    char norm[64];
    uint32_t norm_len = 0u;
    if (!normalize_builtin_icon_name(name, norm, sizeof(norm), &norm_len)) return kInvalidIcon;
    const uint32_t idx = find_builtin_icon_index(norm);
    if (idx == UINT32_MAX) return kInvalidIcon;

    const uint16_t cached = target->atlas.builtin_icon_slots[idx];
    if (cached < target->atlas.icon_cap && target->atlas.icons[cached].loaded) {
        return cached;
    }
    const BuiltinIconDef& def = kBuiltinIcons[idx];
    const SvgStrokeDesc sd = {
        .view_box = {0.0f, 0.0f, 24.0f, 24.0f},
        .stroke_width = 2.0f,
        .cap = StrokeCap::Round,
        .join = StrokeJoin::Round,
        .miter_limit = 4.0f,
        .slot_hint = kInvalidIcon,
    };
    const uint16_t slot = register_svg_stroke_icon(target, str_cstr(def.path_d), sd);
    if (slot != kInvalidIcon) {
        target->atlas.builtin_icon_slots[idx] = slot;
    }
    return slot;
}

void unregister_icon(Context* ctx, uint16_t icon_id) noexcept {
    Context* target = ctx ? ctx : current_context();
    if (!target || icon_id >= target->atlas.icon_cap) return;
    target->atlas.icons[icon_id] = VectorIconEntry{};
    for (uint32_t i = 0u; i < FontAtlas::kMaxBuiltinIcons; ++i) {
        if (target->atlas.builtin_icon_slots[i] == icon_id) {
            target->atlas.builtin_icon_slots[i] = kInvalidIcon;
        }
    }
    mark_icon_registry_dirty(target);
}

bool is_icon_loaded(const Context* ctx, uint16_t icon_id) noexcept {
    return ctx && icon_id < ctx->atlas.icon_cap && ctx->atlas.icons[icon_id].loaded;
}

} // namespace etch
