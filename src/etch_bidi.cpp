// Unicode BiDi itemization (UAX #9) and double-buffered HarfBuzz ShapeCache.

#include "etch_internal.h"

namespace etch {

namespace {
#include "etch_bidi_data.h"
} // namespace

uint8_t bidi_class(uint32_t cp) noexcept {
    uint32_t lo = 0, hi = ETCH_COUNTOF(kBidiRanges);
    while (lo < hi) { const uint32_t m = (lo + hi) / 2; if (cp > kBidiRanges[m].last) lo = m + 1; else hi = m; }
    return kBidiRanges[lo].cls;
}
struct BidiItem {
    uint32_t byte, cp;
    hb_script_t script;
    uint8_t cls, orig_cls, level;
    bool resolved;
};
static bool bidi_isolate(uint8_t c) noexcept {
    return c == BiLRI || c == BiRLI || c == BiFSI;
}
static bool bidi_strong(uint8_t c) noexcept {
    return c == BiL || c == BiR || c == BiAL;
}

// P2/P3: only strong characters outside isolates determine paragraph direction.
struct BidiParagraph {
    uint32_t depth = 0;
    uint8_t first_strong = BiON;

    void consume(uint8_t c) noexcept {
        if (bidi_isolate(c)) ++depth;
        else if (c == BiPDI && depth) --depth;
        else if (!depth && first_strong == BiON && bidi_strong(c)) first_strong = c;
    }

    bool rtl(LayoutDirection fallback) const noexcept {
        return first_strong == BiON ? fallback == LayoutDirection::Rtl : first_strong != BiL;
    }
};

bool line_is_base_rtl(const char* line, uint32_t line_len, LayoutDirection fallback_dir) noexcept {
    if (!line || !line_len) return fallback_dir == LayoutDirection::Rtl;
    BidiParagraph paragraph;
    const char* end = line + line_len;
    while (line < end && paragraph.first_strong == BiON) {
        paragraph.consume(bidi_class(next_utf8_codepoint(line, end)));
    }
    return paragraph.rtl(fallback_dir);
}

static uint32_t bidi_bracket_key(uint32_t open) noexcept {
    // BD16 treats canonically equivalent angle brackets as the same pair.
    return open == 0x2329u ? 0x3008u : open;
}
const BidiBracket* bidi_bracket(uint32_t cp) noexcept {
    uint32_t lo = 0, hi = ETCH_COUNTOF(kBidiBrackets);
    while (lo < hi) { const uint32_t m = (lo + hi) / 2; if (kBidiBrackets[m].cp < cp) lo = m + 1; else hi = m; }
    return lo < ETCH_COUNTOF(kBidiBrackets) && kBidiBrackets[lo].cp == cp ? &kBidiBrackets[lo] : nullptr;
}

constexpr uint32_t kShapeCacheInitEntryCap = Context::ShapeCache::kEntryCap;
constexpr uint32_t kShapeCacheInitGlyphCap = Context::ShapeCache::kGlyphCap;
constexpr uint32_t kShapeCacheInitTextCap  = Context::ShapeCache::kTextCap;
constexpr uint32_t kShapeCacheMaxEntryCap  = Context::ShapeCache::kMaxEntryCap;
constexpr uint32_t kShapeCacheMaxGlyphCap  = Context::ShapeCache::kMaxGlyphCap;
constexpr uint32_t kShapeCacheMaxTextCap   = Context::ShapeCache::kMaxTextCap;

uint32_t shape_cache_next_cap(uint32_t cur, uint32_t want, uint32_t max_cap) noexcept {
    uint32_t cap = cur;
    while (cap < max_cap && cap < want) {
        cap <<= 1u;
    }
    return cap > max_cap ? max_cap : cap;
}

bool shape_cache_alloc_bank(Context::ShapeCacheBank& b, uint32_t ecap, uint32_t gcap, uint32_t tcap) noexcept {
    auto* entries = static_cast<Context::ShapeCacheEntry*>(std::calloc(ecap, sizeof(Context::ShapeCacheEntry)));
    auto* glyphs  = static_cast<ShapedGlyph*>(std::malloc(size_t(gcap) * sizeof(ShapedGlyph)));
    auto* text    = static_cast<char*>(std::malloc(size_t(tcap)));
    if (!entries || !glyphs || !text) {
        std::free(entries);
        std::free(glyphs);
        std::free(text);
        return false;
    }
    std::free(b.entries);
    std::free(b.glyphs);
    std::free(b.text);
    b = Context::ShapeCacheBank{
        .entries = entries,
        .glyphs = glyphs,
        .text = text,
        .entry_cap = ecap,
        .glyph_cap = gcap,
        .text_cap = tcap,
    };
    return true;
}

bool shape_cache_ensure(Context* ctx) noexcept {
    auto& sc = ctx->shape_cache;
    if (sc.initialized) return true;
    for (uint32_t i = 0u; i < 2u; ++i) {
        if (!shape_cache_alloc_bank(sc.banks[i], kShapeCacheInitEntryCap, kShapeCacheInitGlyphCap, kShapeCacheInitTextCap)) {
            for (uint32_t j = 0u; j < i; ++j) {
                std::free(sc.banks[j].entries);
                std::free(sc.banks[j].glyphs);
                std::free(sc.banks[j].text);
                sc.banks[j] = {};
            }
            return false;
        }
    }
    sc.active_bank = 0u;
    sc.font_revision = ctx->atlas.font_revision;
    sc.initialized = true;
    return true;
}

void shape_cache_clear_bank(Context::ShapeCacheBank& b) noexcept {
    if (b.entries && b.entry_count > 0u) {
        std::fill_n(b.entries, b.entry_cap, Context::ShapeCacheEntry{});
    }
    b.entry_count = 0u;
    b.glyph_used = 0u;
    b.text_used = 0u;
    b.overflow_entries = 0u;
    b.overflow_glyphs = 0u;
    b.overflow_text = 0u;
}

void shape_cache_begin_frame(Context* ctx) noexcept {
    auto& sc = ctx->shape_cache;
    if (!sc.initialized) return;
    if (sc.font_revision != ctx->atlas.font_revision) {
        shape_cache_clear_bank(sc.banks[0]);
        shape_cache_clear_bank(sc.banks[1]);
        sc.font_revision = ctx->atlas.font_revision;
        return;
    }
    const auto& cur = sc.banks[sc.active_bank];
    const bool high_entries = cur.entry_count >= (cur.entry_cap * 3u) / 4u || cur.overflow_entries > 0u;
    const bool high_glyphs  = cur.glyph_used >= (cur.glyph_cap * 3u) / 4u || cur.overflow_glyphs > 0u;
    const bool high_text    = cur.text_used >= (cur.text_cap * 3u) / 4u || cur.overflow_text > 0u;
    if (high_entries || high_glyphs || high_text) {
        const uint32_t want_e = high_entries
            ? shape_cache_next_cap(cur.entry_cap, ((cur.entry_count + cur.overflow_entries) * 4u) / 3u + 1u, kShapeCacheMaxEntryCap)
            : cur.entry_cap;
        const uint32_t want_g = high_glyphs
            ? shape_cache_next_cap(cur.glyph_cap, ((cur.glyph_used + cur.overflow_glyphs) * 4u) / 3u + 1u, kShapeCacheMaxGlyphCap)
            : cur.glyph_cap;
        const uint32_t want_t = high_text
            ? shape_cache_next_cap(cur.text_cap, ((cur.text_used + cur.overflow_text) * 4u) / 3u + 1u, kShapeCacheMaxTextCap)
            : cur.text_cap;
        sc.active_bank ^= 1u;
        auto& next = sc.banks[sc.active_bank];
        if (next.entry_cap < want_e || next.glyph_cap < want_g || next.text_cap < want_t) {
            const uint32_t ne = next.entry_cap > want_e ? next.entry_cap : want_e;
            const uint32_t ng = next.glyph_cap > want_g ? next.glyph_cap : want_g;
            const uint32_t nt = next.text_cap > want_t ? next.text_cap : want_t;
            if (!shape_cache_alloc_bank(next, ne, ng, nt)) {
                shape_cache_clear_bank(next);
            }
        } else {
            shape_cache_clear_bank(next);
        }
    }
}

bool shape_cache_find_in_bank(
    const Context::ShapeCacheBank& b,
    uint64_t hash,
    uint16_t slot,
    uint32_t font_rev,
    uint32_t locale_hash,
    uint8_t base_rtl,
    const char* utf8,
    uint32_t byte_len,
    std::span<const ShapedGlyph>* out_span,
    bool* out_rtl) noexcept
{
    if (!b.entries || b.entry_count == 0u || b.entry_cap == 0u) return false;
    const uint32_t mask = b.entry_cap - 1u;
    uint32_t idx = static_cast<uint32_t>(hash) & mask;
    for (uint32_t probe = 0u; probe < 32u; ++probe) {
        const auto& e = b.entries[idx];
        if (!e.used) return false;
        if (e.hash == hash && e.font_slot == slot && e.font_revision == font_rev &&
            e.locale_hash == locale_hash && e.base_rtl == base_rtl &&
            e.text_len == byte_len && std::memcmp(b.text + e.text_off, utf8, byte_len) == 0)
        {
            *out_span = std::span<const ShapedGlyph>(b.glyphs + e.glyph_off, e.glyph_count);
            if (out_rtl) *out_rtl = e.is_rtl != 0u;
            return true;
        }
        idx = (idx + 1u) & mask;
    }
    return false;
}

std::span<const ShapedGlyph> shape_cache_insert(
    Context::ShapeCacheBank& b,
    uint64_t hash,
    uint16_t slot,
    uint32_t font_rev,
    uint32_t locale_hash,
    uint8_t base_rtl,
    const char* utf8,
    uint32_t byte_len,
    std::span<const ShapedGlyph> glyphs,
    bool is_rtl) noexcept
{
    const uint32_t gcount = static_cast<uint32_t>(glyphs.size());
    if (!b.entries || b.entry_cap == 0u) {
        return glyphs;
    }
    const bool over_e = b.entry_count >= (b.entry_cap * 7u) / 8u;
    const bool over_g = b.glyph_used + gcount > b.glyph_cap;
    const bool over_t = b.text_used + byte_len > b.text_cap;
    if (over_e || over_g || over_t) {
        ++b.overflow_entries;
        b.overflow_glyphs += gcount;
        b.overflow_text += byte_len;
        return glyphs;
    }
    const uint32_t mask = b.entry_cap - 1u;
    uint32_t idx = static_cast<uint32_t>(hash) & mask;
    for (uint32_t probe = 0u; probe < 32u; ++probe) {
        auto& e = b.entries[idx];
        if (!e.used) {
            const uint32_t toff = b.text_used;
            const uint32_t goff = b.glyph_used;
            std::memcpy(b.text + toff, utf8, byte_len);
            if (gcount > 0u) std::memcpy(b.glyphs + goff, glyphs.data(), size_t(gcount) * sizeof(ShapedGlyph));
            b.text_used += byte_len;
            b.glyph_used += gcount;
            e = Context::ShapeCacheEntry{
                .hash = hash,
                .text_off = toff,
                .text_len = byte_len,
                .glyph_off = goff,
                .glyph_count = gcount,
                .font_revision = font_rev,
                .locale_hash = locale_hash,
                .font_slot = slot,
                .is_rtl = static_cast<uint8_t>(is_rtl),
                .base_rtl = base_rtl,
                .used = 1u,
            };
            ++b.entry_count;
            return std::span<const ShapedGlyph>(b.glyphs + goff, gcount);
        }
        idx = (idx + 1u) & mask;
    }
    ++b.overflow_entries;
    return glyphs;
}

bool bidi_resolve_visual_runs(
    Context* ctx,
    const char* utf8,
    uint32_t byte_len,
    BidiRun** out_runs,
    uint32_t* out_count,
    uint8_t* out_base) noexcept
{
    *out_runs = nullptr;
    *out_count = 0u;
    *out_base = 0u;
    if (!ctx || !utf8 || byte_len == 0u) return false;
    auto* items = ctx->frame_arena.alloc_uninit<BidiItem>(byte_len);
    if (!items) return false;
    const char* p = utf8; uint32_t n = 0;
    while (p < utf8 + byte_len) {
        const uint32_t off = static_cast<uint32_t>(p - utf8), cp = next_utf8_codepoint(p, utf8 + byte_len);
        const uint8_t cls = bidi_class(cp);
        items[n++] = {off, cp, hb_unicode_script(hb_unicode_funcs_get_default(), cp), cls, cls, 0, false};
    }
    const size_t mark = ctx->frame_arena.mark();
    struct Position { uint32_t index, close; };
    auto* sequence = ctx->frame_arena.alloc_uninit<Position>(n);
    auto* successor = ctx->frame_arena.alloc_uninit<uint32_t>(n);
    if (!sequence || !successor) return false;

    BidiParagraph paragraph;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t c = items[i].cls;
        // X5c: an FSI takes its first strong character outside nested isolates.
        if (bidi_isolate(c)) {
            sequence[paragraph.depth].index = i;
        } else if (paragraph.depth && bidi_strong(c)) {
            auto& opener = items[sequence[paragraph.depth - 1].index];
            if (opener.cls == BiFSI) opener.cls = c == BiL ? BiLRI : BiRLI;
        }
        paragraph.consume(c);
    }
    const uint8_t base = paragraph.rtl(ctx->effective_layout_direction) ? 1u : 0u;

    struct Embedding { uint8_t level, override_cls; uint32_t isolate; };
    constexpr uint32_t max_depth = 125; // UAX #9 X1
    Embedding stack[max_depth + 1];
    stack[0] = {base, BiON, n};
    uint32_t depth = 1, valid_isolates = 0, overflow_isolates = 0, overflow_embeddings = 0;
    for (uint32_t i = 0; i < n; ++i) {
        auto& it = items[i];
        const uint8_t c = it.cls;
        const auto& current = stack[depth - 1];
        it.level = current.level;
        successor[i] = i + 1;
        const bool isolate = bidi_isolate(c);
        if (isolate || c == BiLRE || c == BiRLE || c == BiLRO || c == BiRLO) {
            const bool right = c == BiRLE || c == BiRLO || c == BiRLI;
            const uint8_t next = static_cast<uint8_t>(right ? ((it.level + 1u) | 1u) : ((it.level + 2u) & 254u));
            it.cls = isolate ? current.override_cls : static_cast<uint8_t>(BiBN);
            if (next <= max_depth && !overflow_isolates && !overflow_embeddings) {
                stack[depth++] = {next, static_cast<uint8_t>(c == BiLRO ? BiL : c == BiRLO ? BiR : BiON), isolate ? i : n};
                if (isolate) ++valid_isolates;
            } else if (isolate) ++overflow_isolates;
            else if (!overflow_isolates) ++overflow_embeddings;
        } else if (c == BiPDF) {
            if (!overflow_isolates) {
                if (overflow_embeddings) --overflow_embeddings;
                else if (depth > 1 && current.isolate == n) --depth;
            }
            it.cls = BiBN;
        } else if (c == BiPDI) {
            if (overflow_isolates) --overflow_isolates;
            else if (valid_isolates) {
                overflow_embeddings = 0;
                while (stack[depth - 1].isolate == n) --depth;
                --depth;
                successor[stack[depth].isolate] = i;
                --valid_isolates;
            }
            it.level = stack[depth - 1].level;
            it.cls = stack[depth - 1].override_cls;
        } else if (c == BiB) it.level = base;
        else if (c != BiBN && current.override_cls != BiON) it.cls = current.override_cls;
    }

    // X9/X10: skip removed controls, join an isolate initiator to its PDI, and
    // use the adjacent explicit levels for sos/eos before applying I1/I2.
    uint8_t previous_level = base;
    for (uint32_t first = 0; first < n; ++first) {
        if (items[first].cls == BiBN) continue;
        const uint8_t level = items[first].level;
        const uint8_t sos = (std::max(level, previous_level) & 1u) ? BiR : BiL;
        previous_level = level;
        if (items[first].resolved) continue;
        uint32_t end = 0, next = first;
        do {
            items[next].resolved = true;
            sequence[end++] = {next, 0};
            next = successor[next];
            while (next < n && items[next].cls == BiBN) ++next;
        } while (next < n && items[next].level == level);
        const auto at = [items, sequence](uint32_t i) noexcept -> BidiItem& { return items[sequence[i].index]; };
        const uint8_t after = next == n || bidi_isolate(at(end - 1).orig_cls) ? base : items[next].level;
        const uint8_t eos = (std::max(level, after) & 1u) ? BiR : BiL;
        const uint8_t embedding = (level & 1u) ? BiR : BiL;
        uint8_t prev = sos, strong = sos;
        for (uint32_t i = 0; i < end; ++i) {
            auto& c = at(i).cls;
            if (c == BiNSM) c = prev;
            if (c == BiEN && strong == BiAL) c = BiAN;
            if (bidi_strong(c)) strong = c;
            prev = c;
            if (c == BiAL) c = BiR;
        }
        for (uint32_t i = 1; i + 1 < end; ++i) {
            auto& c = at(i).cls; const uint8_t a = at(i - 1).cls, b = at(i + 1).cls;
            if (c == BiES && a == BiEN && b == BiEN) c = BiEN;
            if (c == BiCS && a == b && (a == BiEN || a == BiAN)) c = a;
        }
        for (uint32_t i = 0; i < end;) {
            if (at(i).cls != BiET) { ++i; continue; }
            uint32_t j = i + 1; while (j < end && at(j).cls == BiET) ++j;
            if ((i > 0 && at(i - 1).cls == BiEN) || (j < end && at(j).cls == BiEN))
                for (uint32_t k = i; k < j; ++k) at(k).cls = BiEN;
            i = j;
        }
        strong = sos;
        for (uint32_t i = 0; i < end; ++i) {
            auto& c = at(i).cls;
            if (c == BiES || c == BiET || c == BiCS) c = BiON;
            if (c == BiL || c == BiR) strong = c;
            else if (c == BiEN && strong == BiL) c = BiL;
        }
        // N0/BD16 limits only pending opens. Resolve pairs in order of opening position.
        uint32_t bracket_stack[63], bracket_depth = 0, pair_end = 0;
        for (uint32_t i = 0; i < end; ++i) {
            if (at(i).cls != BiON) continue;
            const auto* bracket = bidi_bracket(at(i).cp);
            if (!bracket) continue;
            if (bracket->open) {
                if (bracket_depth == ETCH_COUNTOF(bracket_stack)) { pair_end = 0; break; }
                bracket_stack[bracket_depth++] = i;
                continue;
            }
            uint32_t match = bracket_depth;
            const uint32_t key = bidi_bracket_key(bracket->pair);
            while (match && bidi_bracket_key(at(bracket_stack[match - 1]).cp) != key) --match;
            if (!match) continue;
            bracket_depth = match - 1;
            sequence[bracket_stack[bracket_depth]].close = i;
            pair_end = i;
        }
        for (uint32_t open = 0; open < pair_end; ++open) {
            const uint32_t close = sequence[open].close;
            if (!close) continue;
            bool same = false, opposite = false;
            for (uint32_t k = open + 1; k < close; ++k) {
                uint8_t c = at(k).cls; if (c == BiEN || c == BiAN) c = BiR;
                same |= c == embedding; opposite |= c == (embedding == BiL ? BiR : BiL);
            }
            if (!same && !opposite) continue;
            uint8_t resolved = same ? embedding : sos;
            if (!same) {
                for (uint32_t k = open; k > 0;) {
                    uint8_t c = at(--k).cls; if (c == BiEN || c == BiAN) c = BiR;
                    if (c == BiL || c == BiR) { resolved = c; break; }
                }
            }
            at(open).cls = resolved; at(close).cls = resolved;
            for (uint32_t k = open + 1; k < end && at(k).orig_cls == BiNSM; ++k) at(k).cls = resolved;
            for (uint32_t k = close + 1; k < end && at(k).orig_cls == BiNSM; ++k) at(k).cls = resolved;
        }
        for (uint32_t i = 0; i < end;) {
            if (at(i).cls == BiL || at(i).cls == BiR || at(i).cls == BiEN || at(i).cls == BiAN) { ++i; continue; }
            uint32_t j = i + 1;
            while (j < end && at(j).cls != BiL && at(j).cls != BiR && at(j).cls != BiEN && at(j).cls != BiAN) ++j;
            uint8_t a = i > 0 ? at(i - 1).cls : sos, b = j < end ? at(j).cls : eos;
            if (a == BiEN || a == BiAN) a = BiR;
            if (b == BiEN || b == BiAN) b = BiR;
            for (uint32_t k = i; k < j; ++k) at(k).cls = a == b ? a : embedding;
            i = j;
        }
    }
    ctx->frame_arena.rewind(mark);
    for (uint32_t i = 0; i < n; ++i) {
        auto& it = items[i];
        if (it.cls == BiBN) {
            // Keep X9 bytes in the shaping input without splitting a visual run.
            it.level = i ? items[i - 1].level : base;
        } else if (it.level & 1u) {
            if (it.cls == BiL || it.cls == BiEN || it.cls == BiAN) ++it.level;
        } else {
            if (it.cls == BiR) ++it.level;
            else if (it.cls == BiEN || it.cls == BiAN) it.level += 2;
        }
    }
    // UAX#9 Rule L1: reset level of separators and preceding/trailing whitespace & formatting to paragraph base level.
    auto is_l1_resettable = [](uint8_t oc) noexcept -> bool {
        return oc == BiWS || bidi_isolate(oc) || oc == BiPDI ||
               oc == BiLRE || oc == BiRLE || oc == BiLRO || oc == BiRLO || oc == BiPDF || oc == BiBN;
    };
    for (uint32_t i = 0; i < n; ++i) {
        if (items[i].orig_cls == BiB || items[i].orig_cls == BiS) {
            items[i].level = base;
            for (uint32_t k = i; k > 0u && is_l1_resettable(items[k - 1u].orig_cls); --k) {
                items[k - 1u].level = base;
            }
        }
    }
    for (uint32_t k = n; k > 0u && is_l1_resettable(items[k - 1u].orig_cls); --k) {
        items[k - 1u].level = base;
    }
    hb_script_t inherited = HB_SCRIPT_LATIN;
    for (uint32_t i = 0; i < n; ++i) if (items[i].script != HB_SCRIPT_COMMON && items[i].script != HB_SCRIPT_INHERITED && items[i].script != HB_SCRIPT_UNKNOWN) { inherited = items[i].script; break; }
    uint32_t script_brackets[32]={}, script_depth=0;
    for (uint32_t i=0;i<n;++i) {
        auto& it=items[i];
        if (const auto* b=bidi_bracket(it.cp)) {
            if (b->open) { if(script_depth<32) script_brackets[script_depth++]=i; }
            else {
                uint32_t match=script_depth;
                while(match && items[script_brackets[match-1]].cp!=b->pair) --match;
                if(match) {
                    const uint32_t open=script_brackets[match-1];script_depth=match-1;
                    hb_script_t script=inherited;
                    for(uint32_t k=open+1;k<i;++k) if(items[k].script!=HB_SCRIPT_COMMON && items[k].script!=HB_SCRIPT_INHERITED && items[k].script!=HB_SCRIPT_UNKNOWN) {script=items[k].script;break;}
                    items[open].script=it.script=script;
                }
            }
        }
    }
    auto* runs = ctx->frame_arena.alloc_uninit<BidiRun>(n);
    if (!runs) return false;
    uint32_t nr = 0; uint8_t max_level = base;
    for (uint32_t i = 0; i < n; ++i) {
        auto& it = items[i];
        if (it.script == HB_SCRIPT_COMMON || it.script == HB_SCRIPT_INHERITED || it.script == HB_SCRIPT_UNKNOWN) it.script = inherited;
        else inherited = it.script;
        const uint32_t end = i + 1 < n ? items[i + 1].byte : byte_len;
        if (nr && runs[nr - 1].level == it.level && runs[nr - 1].script == it.script) runs[nr - 1].end = end;
        else runs[nr++] = {it.byte, end, it.script, it.level};
        if (it.level > max_level) max_level = it.level;
    }
    for (int l = max_level; l >= 1; --l) for (uint32_t i = 0; i < nr;) {
        if (runs[i].level < l) { ++i; continue; }
        uint32_t j = i + 1; while (j < nr && runs[j].level >= l) ++j;
        for (uint32_t a = i, b = j - 1; a < b; ++a, --b) { const auto t = runs[a]; runs[a] = runs[b]; runs[b] = t; }
        i = j;
    }
    *out_runs = runs;
    *out_count = nr;
    *out_base = base;
    return true;
}

std::span<const ShapedGlyph> shape_utf8_run_uncached(Context* ctx, uint16_t font_id, const char* utf8, uint32_t byte_len, bool* out_is_rtl) noexcept {
    bool ascii = true;
    bool has_ascii_ltr = false;
    for (uint32_t i = 0; i < byte_len; ++i) {
        const uint8_t ch = static_cast<uint8_t>(utf8[i]);
        if (ch >= 128u) { ascii = false; break; }
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')) has_ascii_ltr = true;
    }
    if (ascii && (ctx->effective_layout_direction != LayoutDirection::Rtl || has_ascii_ltr)) {
        return shape_directional_run(ctx, font_id, utf8, byte_len, out_is_rtl, HB_DIRECTION_LTR, HB_SCRIPT_LATIN);
    }
    BidiRun* runs = nullptr;
    uint32_t nr = 0u;
    uint8_t base = 0u;
    if (!bidi_resolve_visual_runs(ctx, utf8, byte_len, &runs, &nr, &base)) return {};
    auto* spans = ctx->frame_arena.alloc_uninit<std::span<const ShapedGlyph>>(nr);
    if (!spans) return {};
    uint32_t count = 0;
    for (uint32_t i = 0; i < nr; ++i) {
        const auto& r = runs[i]; const bool rtl = (r.level & 1u) != 0;
        if (out_is_rtl && rtl) *out_is_rtl = true;
        spans[i] = shape_directional_run(ctx, font_id, utf8, byte_len, nullptr, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR, r.script, r.first, r.end);
        count += static_cast<uint32_t>(spans[i].size());
    }
    auto* out = ctx->frame_arena.alloc_uninit<ShapedGlyph>(count);
    if (!out) return {};
    uint32_t k = 0;
    for (uint32_t i = 0; i < nr; ++i) for (auto g : spans[i]) {
        g.bidi_level = runs[i].level;
        out[k++] = g;
    }
    return {out, count};
}

uint64_t compute_active_ot_feature_hash(const Context* ctx) noexcept {
    uint64_t h = 0u;
    if (ctx->active_ot_flags != 0u) {
        h = hash_u64(static_cast<uint64_t>(ctx->active_ot_flags) | 0xA500000000ULL);
    }
    if (ctx->active_ot_features && ctx->active_ot_feature_count > 0u) {
        uint64_t fh = 14695981039346656037ULL ^ h;
        for (uint32_t i = 0u; i < ctx->active_ot_feature_count; ++i) {
            const uint64_t packed =
                (static_cast<uint64_t>(ctx->active_ot_features[i].tag) << 32) |
                static_cast<uint64_t>(ctx->active_ot_features[i].value);
            fh ^= packed;
            fh *= 1099511628211ULL;
        }
        h = hash_u64(fh);
        if (h == 0u) h = 1u;
    }
    return h;
}

AsciiFastFont* ascii_fast_font_for_run(Context* ctx, uint16_t slot_idx, const char* utf8, uint32_t byte_len, uint32_t ot_flags_override) noexcept {
    if (!ctx || slot_idx == kInvalidFont || ctx->active_ot_feature_count != 0u) {
        return nullptr;
    }
    const uint32_t ot_flags = (ot_flags_override != UINT32_MAX) ? ot_flags_override : ctx->active_ot_flags;
    if (ot_flags != 0u && ot_flags != OpenTypeFlag_TabularNums) {
        return nullptr;
    }
    AsciiFastFont* af = ensure_ascii_fast_font(ctx, slot_idx, ot_flags == OpenTypeFlag_TabularNums);
    if (!af || af->disabled) {
        return nullptr;
    }
    if (af->checked_locale_hash != ctx->active_locale_hash) {
        af->checked_locale_hash = ctx->active_locale_hash;
        af->locale_unsafe = 0u;
        hb_face_t* face = ctx->atlas.slots[slot_idx].hb_face;
        if (face && ctx->active_hb_lang != HB_LANGUAGE_INVALID) {
            hb_tag_t s_tags[4] = {};
            hb_tag_t l_tags[4] = {};
            unsigned int s_cnt = 4u;
            unsigned int l_cnt = 4u;
            hb_ot_tags_from_script_and_language(HB_SCRIPT_LATIN, ctx->active_hb_lang, &s_cnt, s_tags, &l_cnt, l_tags);
            if (s_cnt > 0u && l_cnt > 0u) {
                const hb_tag_t tables[2] = { HB_OT_TAG_GSUB, HB_OT_TAG_GPOS };
                for (hb_tag_t table : tables) {
                    unsigned int script_idx = 0u;
                    if (hb_ot_layout_table_select_script(face, table, s_cnt, s_tags, &script_idx, nullptr)) {
                        unsigned int lang_idx = HB_OT_LAYOUT_DEFAULT_LANGUAGE_INDEX;
                        if (hb_ot_layout_script_select_language(face, table, script_idx, l_cnt, l_tags, &lang_idx) &&
                            lang_idx != HB_OT_LAYOUT_DEFAULT_LANGUAGE_INDEX)
                        {
                            af->locale_unsafe = 1u;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (af->locale_unsafe != 0u) {
        return nullptr;
    }
    if (ctx->effective_layout_direction == LayoutDirection::Rtl && utf8 && byte_len > 0u) {
        bool has_ascii_ltr = false;
        for (uint32_t i = 0u; i < byte_len; ++i) {
            const uint8_t raw = static_cast<uint8_t>(utf8[i]);
            if ((raw >= 'A' && raw <= 'Z') || (raw >= 'a' && raw <= 'z')) {
                has_ascii_ltr = true;
                break;
            }
        }
        if (!has_ascii_ltr) {
            return nullptr;
        }
    }
    return af;
}

// A validated run has one glyph per byte. Only its right neighbour can
// affect a glyph's advance, so every substring can use the same pair table.
bool validate_ascii_run(Context* ctx, uint16_t slot, AsciiFastFont& af, const char* text, uint32_t len) noexcept {
    AsciiCharClass prev = AsciiCharClass::Unsupported;
    uint8_t a = 0u;
    for (uint32_t i = 0; i < len; ++i) {
        const uint32_t c = static_cast<uint8_t>(text[i]) - AsciiFastFont::kFirst;
        if (c >= AsciiFastFont::kCount) return false;
        const auto cls = af.char_class[c];
        if (cls == AsciiCharClass::Unsupported ||
            (prev == AsciiCharClass::LigatureMember && cls == AsciiCharClass::LigatureMember)) return false;
        const auto b = static_cast<uint8_t>(c);
        if (i && af.has_kern_table) {
            int16_t k = af.pair_kern_fu[a][b];
            if (k == AsciiFastFont::kPairUnknown) k = ascii_fast_pair_kern(ctx, slot, &af, a, b);
            if (k == AsciiFastFont::kPairComplex) return false;
        }
        prev = cls;
        a = b;
    }
    return true;
}

// The shaping input is either a slice of the live edit buffer, its frame copy,
// or the current line with IME text spliced in. Never style unrelated labels.
static uint32_t input_run_start(const InputTypography& t, const char* p, uint32_t n, bool& spliced) noexcept {
    const auto within = [p,n](Str s) {
        return s.chars && s.length >= n && uintptr_t(p) - uintptr_t(s.chars) <= s.length - n;
    };
    spliced = within(t.splice);
    if (spliced) return t.line + uint32_t(p - t.splice.chars);
    return within(t.text) ? uint32_t(p - t.text.chars) : UINT32_MAX;
}

static uint16_t input_style_font(uint16_t font, uint16_t style) noexcept {
    return style & InputCode ? kFontMono : style & InputItalic ? kFontItalic :
        style & (InputBold|InputHeading|InputTitle) ? kFontBold : font;
}

// Styled input normally goes straight to HarfBuzz. Require the actual shaped
// paragraph to agree with both fast fonts before reusing their pair tables.
bool prepare_ascii_wrap_style(Context* ctx, uint16_t slot, AsciiFastFont& base, Str text, AsciiWrapStyle& style) noexcept {
    const auto& typography = ctx->input_typography;
    bool spliced = false;
    const uint32_t start = input_run_start(typography, text.chars, text.length, spliced);
    if (spliced) return false;
    if (start == UINT32_MAX) return true;
    const auto* run = input_style_at_or_after(typography, start);
    if (!run || run->byte_offset >= start + text.length) return true;
    const uint32_t end = run->byte_offset + run->byte_length;
    const auto* next = input_style_at_or_after(typography, end);
    if ((next && next->byte_offset < start + text.length) || (run->style & InputObject)) return false;
    if (!validate_ascii_run(ctx, slot, base, text.chars, text.length)) return false;

    style.start = std::max(start, run->byte_offset) - start;
    style.end = std::min(end - start, text.length);
    style.size_scale = input_style_scale(run->style);
    const uint16_t face = resolve_font_slot_idx(&ctx->atlas, input_style_font(slot, run->style));
    style.font = ascii_fast_font_for_run(ctx, face, text.chars + style.start, style.end - style.start);
    if (!style.font || !validate_ascii_run(ctx, face, *style.font, text.chars + style.start, style.end - style.start)) return false;
    style.scale_1px = ctx->atlas.slots[face].scale_1px;
    const float scale = ctx->atlas.slots[slot].scale_1px;
    const size_t mark = ctx->frame_arena.mark();
    const auto glyphs = shape_utf8_run(ctx, slot, text.chars, text.length);
    bool match = glyphs.size() == text.length;
    for (uint32_t i = 0; match && i < text.length; ++i) {
        const auto& g = glyphs[i];
        const bool styled = i >= style.start && i < style.end;
        const auto& font = styled ? *style.font : base;
        match = g.cluster == i && g.cluster_end == i + 1u && !g.bidi_level && g.x_offset_em == 0.f && g.y_offset_em == 0.f &&
            g.font_slot == (styled ? face : slot) && g.glyph_id == font.glyph_id[text.chars[i] - AsciiFastFont::kFirst] &&
            g.x_advance_1px == style.advance(base, scale, text.chars, i, text.length);
    }
    ctx->frame_arena.rewind(mark);
    return match;
}

static std::span<const ShapedGlyph> shape_input_runs(Context* ctx, uint16_t font, const char* text,
        uint32_t length, uint32_t start, bool spliced, bool* out_rtl) noexcept {
    const auto& typography = ctx->input_typography;
    BidiRun* runs = nullptr;
    uint32_t count = 0;
    uint8_t base = 0;
    if (!bidi_resolve_visual_runs(ctx,text,length,&runs,&count,&base)) return {};
    struct Piece {
        std::span<const ShapedGlyph> glyphs;
        Piece* next;
        float scale;
        uint8_t level;
        bool object;
    };
    Piece* first = nullptr;
    Piece** tail = &first;
    uint32_t total = 0;
    for (uint32_t i=0; i<count; ++i) {
        const auto& r = runs[i];
        const bool rtl = (r.level & 1u) != 0;
        if (rtl && out_rtl) *out_rtl = true;
        Piece* reversed = nullptr;
        for (uint32_t at=r.first; at<r.end;) {
            const uint32_t raw = start + at;
            uint32_t offset = raw, end = r.end;
            if (spliced) {
                if (raw < typography.insertion) end = std::min(end,typography.insertion-start);
                else if (raw < typography.insertion + typography.preedit) {
                    // Preedit glyphs use the same base face as the IME overlay.
                    offset = UINT32_MAX;
                    end = std::min(end,typography.insertion+typography.preedit-start);
                } else offset -= typography.preedit;
            }
            uint16_t style = 0;
            if (const auto* run = input_style_at_or_after(typography,offset)) {
                const bool inside = offset >= run->byte_offset;
                if (inside) style = run->style;
                const uint32_t boundary = run->byte_offset + (inside ? run->byte_length : 0u);
                end = at + std::min(end-at,boundary-offset);
                // Never split a combining cluster or emoji sequence at a style edge.
                if (end<r.end) {
                    const uint32_t left=utf8_grapheme_start_at(text,length,end);
                    if (left<end) end=std::min(r.end,utf8_next_grapheme(text,length,left));
                }
            }
            if (end<=at) return {};
            const uint16_t face = input_style_font(font, style);
            auto* piece = ctx->frame_arena.alloc<Piece>();
            if (!piece) return {};
            piece->glyphs = shape_directional_run(ctx,face,text,length,nullptr,
                rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR,r.script,at,end);
            piece->scale = input_style_scale(style);
            piece->level = r.level;
            piece->object = (style & InputObject)!=0;
            total += uint32_t(piece->glyphs.size());
            if (rtl) { piece->next=reversed; reversed=piece; }
            else { *tail=piece; tail=&piece->next; }
            at=end;
        }
        if (rtl) {
            *tail=reversed;
            while (*tail) tail=&(*tail)->next;
        }
    }
    auto* out=ctx->frame_arena.alloc_uninit<ShapedGlyph>(total);
    if (!out) return {};
    uint32_t k=0;
    for (auto* piece=first; piece; piece=piece->next) for (auto g:piece->glyphs) {
        g.bidi_level=piece->level;
        g.x_advance_1px=piece->object?1.6f*piece->scale:g.x_advance_1px*piece->scale;
        out[k++]=g;
    }
    return {out,total};
}
std::span<const ShapedGlyph> shape_utf8_run(Context* ctx, uint16_t font_id, const char* utf8, uint32_t byte_len, bool* out_is_rtl) noexcept {
    if (out_is_rtl) *out_is_rtl = false;
    if (!byte_len || !ctx->atlas.font_valid) return {};
    const auto& typography=ctx->input_typography;
    if (!typography.runs.empty()) {
        bool spliced=false;
        const uint32_t start=input_run_start(typography,utf8,byte_len,spliced);
        if (start!=UINT32_MAX) {
            const auto* first=input_style_at_or_after(typography,start);
            if (spliced || (first && first->byte_offset<start+byte_len))
                return shape_input_runs(ctx,font_id,utf8,byte_len,start,spliced,out_is_rtl);
        }
    }
    const bool tracing = ctx->trace_enabled;
    const uint64_t t0 = tracing ? SDL_GetPerformanceCounter() : 0u;
    auto record_shape_time = [&]() noexcept {
        if (tracing) {
            const uint64_t freq = SDL_GetPerformanceFrequency();
            if (freq > 0u) {
                ctx->trace_text_shape_us +=
                    static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1e6 / static_cast<double>(freq);
            }
        }
    };
    const uint16_t slot = resolve_font_slot_idx(&ctx->atlas, font_id);
    const uint8_t base_rtl = (ctx->effective_layout_direction == LayoutDirection::Rtl) ? 1u : 0u;
    if (AsciiFastFont* af = ascii_fast_font_for_run(ctx, slot, utf8, byte_len);
        af && validate_ascii_run(ctx, slot, *af, utf8, byte_len)) {
        if (auto* out = ctx->frame_arena.alloc_uninit<ShapedGlyph>(byte_len)) {
            const float scale = ctx->atlas.slots[slot].scale_1px;
            for (uint32_t i = 0u; i < byte_len; ++i) {
                out[i] = ShapedGlyph{
                    .glyph_id = af->glyph_id[utf8[i] - AsciiFastFont::kFirst],
                    .cluster = i,
                    .font_slot = slot,
                    .cluster_end = i + 1u,
                    .x_advance_1px = ascii_advance_1px(*af, scale, utf8, i, byte_len),
                };
            }
            if (tracing) ++ctx->trace_shape_hits;
            record_shape_time();
            return {out, byte_len};
        }
    }
    if (byte_len <= 1024u && shape_cache_ensure(ctx)) {
        const uint32_t font_rev = ctx->atlas.font_revision;
        const uint32_t loc_hash = ctx->active_locale_hash;
        const uint64_t ot_feature_hash = compute_active_ot_feature_hash(ctx);
        const uint64_t h = hash_u64(
            fnv1a_64(utf8, byte_len) ^
            (uint64_t(slot) * 0x9E3779B97F4A7C15ULL) ^
            (uint64_t(font_rev) * 0xBF58476D1CE4E5B9ULL) ^
            (uint64_t(loc_hash) * 0xD6E8FEB86659FD93ULL) ^
            (uint64_t(base_rtl) * 0xA24BAED4963EE407ULL) ^
            (ot_feature_hash * 0x94D049BB133111EBULL));
        auto& cur = ctx->shape_cache.banks[ctx->shape_cache.active_bank];
        auto& prev = ctx->shape_cache.banks[ctx->shape_cache.active_bank ^ 1u];
        std::span<const ShapedGlyph> hit = {};
        bool hit_rtl = false;
        if (shape_cache_find_in_bank(cur, h, slot, font_rev, loc_hash, base_rtl, utf8, byte_len, &hit, &hit_rtl)) {
            if (out_is_rtl) *out_is_rtl = hit_rtl;
            if (tracing) ++ctx->trace_shape_hits;
            record_shape_time();
            return hit;
        }
        if (shape_cache_find_in_bank(prev, h, slot, font_rev, loc_hash, base_rtl, utf8, byte_len, &hit, &hit_rtl)) {
            if (out_is_rtl) *out_is_rtl = hit_rtl;
            if (tracing) ++ctx->trace_shape_hits;
            const std::span<const ShapedGlyph> promoted =
                shape_cache_insert(cur, h, slot, font_rev, loc_hash, base_rtl, utf8, byte_len, hit, hit_rtl);
            record_shape_time();
            return promoted;
        }
        if (tracing) ++ctx->trace_shape_misses;
        const size_t arena_mark = ctx->frame_arena.mark();
        bool shaped_rtl = false;
        const std::span<const ShapedGlyph> shaped = shape_utf8_run_uncached(ctx, font_id, utf8, byte_len, &shaped_rtl);
        if (out_is_rtl) *out_is_rtl = shaped_rtl;
        // Re-check font_revision in case fallback fonts were lazily loaded during shaping.
        const uint32_t post_rev = ctx->atlas.font_revision;
        if (post_rev == font_rev && !shaped.empty()) {
            const std::span<const ShapedGlyph> cached = shape_cache_insert(cur, h, slot, post_rev, loc_hash, base_rtl, utf8, byte_len, shaped, shaped_rtl);
            if (cached.data() != shaped.data()) {
                ctx->frame_arena.rewind(arena_mark);
            }
            record_shape_time();
            return cached;
        }
        record_shape_time();
        return shaped;
    }
    if (tracing) ++ctx->trace_shape_misses;
    const std::span<const ShapedGlyph> uncached = shape_utf8_run_uncached(ctx, font_id, utf8, byte_len, out_is_rtl);
    record_shape_time();
    return uncached;
}

} // namespace etch
