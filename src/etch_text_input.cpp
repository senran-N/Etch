// UTF-8 grapheme/word segmentation and single-line/undo text input.

#include "etch_internal.h"

namespace etch {

#include "etch_grapheme_data.h"
// Packed together by the Unicode generator: one lookup returns all properties used by UAX #29.
enum class GraphemeBreak : uint8_t {
    Other, CR, LF, Control, Extend, ZWJ, RI, Prepend, SpacingMark, L, V, T, LV, LVT
};
enum class IndicBreak : uint8_t { None, Consonant, Extend, Linker };

struct GraphemeProps {
    GraphemeBreak gcb;
    IndicBreak incb;
    bool pictographic;
};

static GraphemeProps grapheme_props(uint32_t cp) noexcept {
    // Printable ASCII has no context-sensitive grapheme properties.
    if (cp >= 0x20u && cp <= 0x7eu) return {};
    uint32_t lo = 0u, hi = ETCH_COUNTOF(kGraphemeRanges);
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (kGraphemeRanges[mid].last < cp) lo = mid + 1u;
        else hi = mid;
    }
    if (lo == ETCH_COUNTOF(kGraphemeRanges) || kGraphemeRanges[lo].first > cp) return {};
    const uint8_t bits = kGraphemeRanges[lo].bits;
    return {static_cast<GraphemeBreak>(bits & 0x0fu), static_cast<IndicBreak>(bits >> 5u),
            (bits & 0x10u) != 0u};
}

// Boundary predicates are shared by forward segmentation and the reverse restart search.
static bool grapheme_join(GraphemeBreak left, GraphemeProps right, bool linked_consonant,
                          bool pict_zwj, bool odd_ri) noexcept {
    using G = GraphemeBreak;
    const G cur = right.gcb;
    if (left == G::CR && cur == G::LF) return true;
    if ((left >= G::CR && left <= G::Control) || (cur >= G::CR && cur <= G::Control)) return false;
    return (left == G::L && (cur == G::L || cur == G::V || cur == G::LV || cur == G::LVT)) ||
           ((left == G::V || left == G::LV) && (cur == G::V || cur == G::T)) ||
           ((left == G::T || left == G::LVT) && cur == G::T) ||
           cur == G::Extend || cur == G::ZWJ || cur == G::SpacingMark || left == G::Prepend ||
           (linked_consonant && right.incb == IndicBreak::Consonant) ||
           (left == G::ZWJ && pict_zwj && right.pictographic) ||
           (left == G::RI && odd_ri && cur == G::RI);
}

// Span views never outlive a scalar read. Both gap buffers and chunked documents
// can use exactly the same segmentation as a contiguous field, without copying a line.
struct GraphemeSource {
    const char* data;
    uint32_t len;
    const TextBuffer* buffer = nullptr;
    GraphemeSpanAt span_at = nullptr;

    Str span(uint32_t p) const noexcept {
        return data ? Str{data + p, len - p} : span_at(buffer, p);
    }
    uint32_t previous(uint32_t p) const noexcept {
        do { --p; } while (p && (uint8_t(span(p).chars[0]) & 0xc0u) == 0x80u);
        return p;
    }
    GraphemeProps read(uint32_t p, uint32_t* end = nullptr) const noexcept {
        const Str bytes = span(p);
        // Document leaves/gaps end at UTF-8 scalar boundaries. Invalid input is
        // consumed by the normal Etch decoder, exactly as for contiguous text.
        const char* next = bytes.chars;
        const uint32_t cp = next_utf8_codepoint(next, bytes.chars + bytes.length);
        if (end) *end = p + uint32_t(next - bytes.chars);
        return grapheme_props(cp);
    }
};

static uint32_t grapheme_end_from_start(const GraphemeSource& text, uint32_t pos) noexcept {
    if (pos >= text.len) return text.len;
    uint32_t end = pos;
    GraphemeProps prev = text.read(pos, &end);
    bool consonant = prev.incb == IndicBreak::Consonant, linked = false;
    bool pict_extend = prev.pictographic, pict_zwj = false;
    bool odd_ri = prev.gcb == GraphemeBreak::RI;
    while (end < text.len) {
        uint32_t after;
        const auto cur = text.read(end, &after);
        if (!grapheme_join(prev.gcb, cur, linked, pict_zwj, odd_ri)) break;

        // GB9c: Consonant (Extend|Linker)* with at least one Linker.
        if (cur.incb == IndicBreak::Linker) {
            linked = consonant;
        } else if (cur.incb != IndicBreak::Extend) {
            consonant = cur.incb == IndicBreak::Consonant;
            linked = false;
        }
        pict_zwj = cur.gcb == GraphemeBreak::ZWJ && pict_extend;
        pict_extend = cur.pictographic || (cur.gcb == GraphemeBreak::Extend && pict_extend);
        odd_ri = cur.gcb == GraphemeBreak::RI && !odd_ri;
        prev = cur;
        end = after;
    }
    return end;
}

struct GraphemeBounds { uint32_t start, end; };

static bool grapheme_may_join(GraphemeProps left, GraphemeProps right) noexcept {
    const bool link = left.incb == IndicBreak::Linker || left.incb == IndicBreak::Extend;
    return grapheme_join(left.gcb, right, link, true, true);
}

// Locate the cluster immediately before a nonzero scalar boundary (also works
// when that scalar boundary lies inside a cluster).
static GraphemeBounds grapheme_before(const GraphemeSource& text, uint32_t pos) noexcept {
    uint32_t anchor = text.previous(pos);
    auto right = text.read(anchor);
    while (anchor) {
        const uint32_t before = text.previous(anchor);
        const auto left = text.read(before);
        if (!grapheme_may_join(left, right)) break;
        anchor = before;
        right = left;
    }
    for (;;) {
        const uint32_t next = grapheme_end_from_start(text, anchor);
        if (next >= pos) return {anchor, next};
        anchor = next;
    }
}

static uint32_t grapheme_caret(const GraphemeSource& text, uint32_t pos) noexcept {
    if (!pos || pos >= text.len) return pos;
    const auto left = text.read(text.previous(pos));
    if (!grapheme_may_join(left, text.read(pos))) return pos;
    const auto before = grapheme_before(text, pos);
    return before.end == pos ? pos : before.start;
}

uint32_t utf8_next_grapheme(const char* s, uint32_t len, uint32_t pos) noexcept {
    const GraphemeSource text{s, len};
    pos = utf8_clamp_boundary(s, len, pos);
    if (pos && pos < len) {
        // Only these suffixes can inherit GB9c, GB11 or RI parity from before pos.
        const auto here = text.read(pos);
        if ((here.incb == IndicBreak::Extend || here.incb == IndicBreak::Linker ||
             here.gcb == GraphemeBreak::Extend || here.gcb == GraphemeBreak::ZWJ || here.gcb == GraphemeBreak::RI) &&
            grapheme_may_join(text.read(text.previous(pos)), here)) {
            const auto before = grapheme_before(text, pos);
            if (before.end > pos) return before.end;
        }
    }
    return grapheme_end_from_start(text, pos);
}

uint32_t utf8_prev_grapheme(const char* s, uint32_t len, uint32_t pos) noexcept {
    const uint32_t clamped = utf8_clamp_boundary(s, len, pos);
    return clamped ? grapheme_before({s, len}, clamped).start : 0u;
}

uint32_t utf8_grapheme_start_at(const char* s, uint32_t len, uint32_t pos) noexcept {
    return grapheme_caret({s, len}, utf8_clamp_boundary(s, len, pos));
}

uint32_t buffer_grapheme_start_at(const TextBuffer* buffer, uint32_t len, uint32_t pos, GraphemeSpanAt span) noexcept {
    return grapheme_caret({nullptr, len, buffer, span}, pos);
}

uint32_t utf8_codepoint_to_byte_offset(const char* s, uint32_t len, int32_t cp_count) noexcept {
    if (!s || len == 0u || cp_count <= 0) {
        return 0u;
    }
    const char* p = s;
    const char* end = s + len;
    int32_t count = 0;
    while (p < end && count < cp_count) {
        (void)next_utf8_codepoint(p, end);
        ++count;
    }
    return static_cast<uint32_t>(p - s);
}

uint8_t utf8_char_class(uint32_t cp) noexcept {
    if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == 0x00A0u || cp == 0x3000u) {
        return 0u;
    }
    if (cp == 0x00D7u || cp == 0x00F7u ||
        cp == 0x060Cu || cp == 0x060Du || cp == 0x061Bu || cp == 0x061Eu || cp == 0x061Fu ||
        (cp >= 0x066Au && cp <= 0x066Du) || cp == 0x06D4u ||
        cp == 0x0964u || cp == 0x0965u ||
        (cp >= 0x2000u && cp <= 0x206Fu) || (cp >= 0x3001u && cp <= 0x303Fu) ||
        (cp >= 0xFF01u && cp <= 0xFF0Fu) || (cp >= 0xFF1Au && cp <= 0xFF20u) ||
        (cp >= 0xFF3Bu && cp <= 0xFF40u) || (cp >= 0xFF5Bu && cp <= 0xFF65u)) {
        return 3u;
    }
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9') || cp == '_' ||
        (cp >= 0x00C0u && cp <= 0x024Fu) ||
        (cp >= 0x0300u && cp <= 0x036Fu) ||
        (cp >= 0x0370u && cp <= 0x052Fu) ||
        (cp >= 0x0530u && cp <= 0x058Fu) ||
        (cp >= 0x0590u && cp <= 0x06FFu) ||
        (cp >= 0x0750u && cp <= 0x077Fu) ||
        (cp >= 0x08A0u && cp <= 0x0EFFu) ||
        (cp >= 0x1E00u && cp <= 0x1FFFu) ||
        (cp >= 0xFB50u && cp <= 0xFDFFu) ||
        (cp >= 0xFE70u && cp <= 0xFEFFu)) {
        return 1u;
    }
    if (cp >= 0x3040u && cp <= 0x309Fu) {
        return 5u;
    }
    if ((cp >= 0x30A0u && cp <= 0x30FFu) || (cp >= 0x31F0u && cp <= 0x31FFu) || (cp >= 0xFF66u && cp <= 0xFF9Fu)) {
        return 6u;
    }
    if ((cp >= 0x1100u && cp <= 0x11FFu) || (cp >= 0x3130u && cp <= 0x318Fu) || (cp >= 0xAC00u && cp <= 0xD7AFu)) {
        return 7u;
    }
    if ((cp >= 0x3400u && cp <= 0x4DBFu) || (cp >= 0x4E00u && cp <= 0x9FFFu) ||
        (cp >= 0xF900u && cp <= 0xFAFFu) || (cp >= 0x20000u && cp <= 0x3FFFFu)) {
        return 4u;
    }
    if (cp >= 0x80u) {
        return 2u;
    }
    return 3u;
}

uint32_t utf8_word_left(const char* s, uint32_t len, uint32_t pos) noexcept {
    pos = utf8_clamp_boundary(s, len, pos);
    if (pos == 0u) {
        return 0u;
    }
    uint32_t cur = pos;
    while (cur > 0u) {
        const uint32_t prev = utf8_prev_grapheme(s, len, cur);
        if (utf8_char_class(utf8_decode_at(s, len, prev)) != 0u) {
            break;
        }
        cur = prev;
    }
    if (cur == 0u) {
        return 0u;
    }
    const uint32_t first_prev = utf8_prev_grapheme(s, len, cur);
    const uint8_t target_cls = utf8_char_class(utf8_decode_at(s, len, first_prev));
    cur = first_prev;
    while (cur > 0u) {
        const uint32_t prev = utf8_prev_grapheme(s, len, cur);
        if (utf8_char_class(utf8_decode_at(s, len, prev)) != target_cls) {
            break;
        }
        cur = prev;
    }
    return cur;
}

uint32_t utf8_word_right(const char* s, uint32_t len, uint32_t pos) noexcept {
    pos = utf8_grapheme_start_at(s, len, pos);
    if (pos >= len) {
        return len;
    }
    uint32_t cur = pos;
    while (cur < len && utf8_char_class(utf8_decode_at(s, len, cur)) == 0u) {
        cur = grapheme_end_from_start({s, len}, cur);
    }
    if (cur >= len) {
        return len;
    }
    const uint8_t target_cls = utf8_char_class(utf8_decode_at(s, len, cur));
    while (cur < len && utf8_char_class(utf8_decode_at(s, len, cur)) == target_cls) {
        cur = grapheme_end_from_start({s, len}, cur);
    }
    return cur;
}

void utf8_word_bounds_at(const char* s, uint32_t len, uint32_t pos, uint32_t* out_start, uint32_t* out_end) noexcept {
    if (!out_start || !out_end) {
        return;
    }
    if (!s || len == 0u) {
        *out_start = 0u;
        *out_end = 0u;
        return;
    }
    pos = utf8_grapheme_start_at(s, len, pos);
    if (pos >= len && pos > 0u) {
        pos = utf8_prev_grapheme(s, len, pos);
    }
    const uint32_t cp = utf8_decode_at(s, len, pos);
    if (cp == '\n') {
        *out_start = pos;
        *out_end = utf8_next_grapheme(s, len, pos);
        return;
    }
    const uint8_t cls = utf8_char_class(cp);
    uint32_t a = pos;
    while (a > 0u) {
        const uint32_t prev = utf8_prev_grapheme(s, len, a);
        const uint32_t pcp = utf8_decode_at(s, len, prev);
        if (pcp == '\n' || utf8_char_class(pcp) != cls) {
            break;
        }
        a = prev;
    }
    uint32_t b = utf8_next_grapheme(s, len, pos);
    while (b < len) {
        const uint32_t ncp = utf8_decode_at(s, len, b);
        if (ncp == '\n' || utf8_char_class(ncp) != cls) {
            break;
        }
        b = grapheme_end_from_start({s, len}, b);
    }
    *out_start = a;
    *out_end = b;
}

void line_bounds_at(const char* s, uint32_t len, uint32_t pos, uint32_t* out_start, uint32_t* out_end) noexcept {
    if (!out_start || !out_end) {
        return;
    }
    if (!s || len == 0u) {
        *out_start = 0u;
        *out_end = 0u;
        return;
    }
    pos = utf8_grapheme_start_at(s, len, pos);
    uint32_t a = pos;
    while (a > 0u && s[a - 1u] != '\n') {
        --a;
    }
    uint32_t b = pos;
    while (b < len && s[b] != '\n') {
        ++b;
    }
    *out_start = a;
    *out_end = b;
}

uint32_t erase_text_range(char* buf, uint32_t* io_len, uint32_t a, uint32_t b) noexcept {
    if (!buf || !io_len) {
        return 0u;
    }
    uint32_t len = *io_len;
    const uint32_t lo = utf8_clamp_boundary(buf, len, (a < b) ? a : b);
    const uint32_t hi = utf8_clamp_boundary(buf, len, (a < b) ? b : a);
    if (hi > lo) {
        std::memmove(buf + lo, buf + hi, size_t(len - hi));
        len -= (hi - lo);
        buf[len] = '\0';
        *io_len = len;
    }
    return lo;
}

uint32_t insert_utf8_filtered(
    char* buf,
    uint32_t cap,
    uint32_t* io_len,
    uint32_t sel_a,
    uint32_t sel_b,
    Str ins,
    bool multiline) noexcept
{
    if (!buf || cap == 0u || !io_len) {
        return 0u;
    }
    const uint32_t pos = erase_text_range(buf, io_len, sel_a, sel_b);
    uint32_t cur_len = *io_len;
    if (cur_len >= cap) {
        cur_len = cap - 1u;
        buf[cur_len] = '\0';
        *io_len = cur_len;
    }
    if (!ins.chars || ins.length == 0u) {
        return pos;
    }

    const uint32_t avail = (cap > cur_len + 1u) ? (cap - 1u - cur_len) : 0u;
    if (avail == 0u) {
        return pos;
    }

    // Pass 1: count filtered bytes respecting full UAX #29 grapheme cluster boundaries within avail.
    uint32_t write_bytes = 0u;
    uint32_t src_limit = 0u;
    uint32_t g_pos = 0u;
    while (g_pos < ins.length) {
        uint32_t g_end = utf8_next_grapheme(ins.chars, ins.length, g_pos);
        if (g_end <= g_pos) g_end = g_pos + 1u;
        if (g_end > ins.length) g_end = ins.length;
        const char* gp = ins.chars + g_pos;
        const char* gend = ins.chars + g_end;
        uint32_t cluster_bytes = 0u;
        while (gp < gend) {
            const char* cp_start = gp;
            const uint32_t cp = next_utf8_codepoint(gp, gend);
            if (cp == '\r' || cp == 0x7Fu) {
                continue;
            }
            if (cp < 0x20u && cp != '\n' && cp != '\t') {
                continue;
            }
            cluster_bytes += (!multiline && (cp == '\n' || cp == '\t'))
                ? 1u
                : static_cast<uint32_t>(gp - cp_start);
        }
        if (write_bytes + cluster_bytes > avail) {
            break;
        }
        write_bytes += cluster_bytes;
        src_limit = g_end;
        g_pos = g_end;
    }
    if (write_bytes == 0u) {
        return pos;
    }

    const uint32_t tail_len = cur_len - pos;
    if (tail_len > 0u) {
        std::memmove(buf + pos + write_bytes, buf + pos, tail_len);
    }

    // Pass 2: materialize filtered bytes directly into target slice.
    const char* p = ins.chars;
    const char* end = ins.chars + src_limit;
    uint32_t dst_off = 0u;
    while (p < end && dst_off < write_bytes) {
        const char* cp_start = p;
        const uint32_t cp = next_utf8_codepoint(p, end);
        if (cp == '\r' || cp == 0x7Fu) {
            continue;
        }
        if (cp < 0x20u && cp != '\n' && cp != '\t') {
            continue;
        }
        if (!multiline && (cp == '\n' || cp == '\t')) {
            buf[pos + dst_off++] = ' ';
        } else {
            const uint32_t seq_bytes = static_cast<uint32_t>(p - cp_start);
            if (dst_off + seq_bytes > write_bytes) {
                break;
            }
            std::memcpy(buf + pos + dst_off, cp_start, seq_bytes);
            dst_off += seq_bytes;
        }
    }

    cur_len += write_bytes;
    buf[cur_len] = '\0';
    *io_len = cur_len;
    return pos + write_bytes;
}

bool reserve_text_ops(PendingTextOp*& ops, uint32_t& capacity, uint32_t count) noexcept {
    if (count < capacity) return true;
    if (capacity == kMaxTextOpsPerFrame) return false;
    const uint32_t next = capacity ? capacity * 2u : 32u;
    auto* grown = static_cast<PendingTextOp*>(std::realloc(ops, size_t(next) * sizeof(PendingTextOp)));
    if (!grown) return false;
    ops = grown;
    capacity = next;
    return true;
}

void push_pending_text_op(Context* ctx, PendingTextOp op, Str utf8) noexcept {
    auto& ui = *ctx->active_ui;
    if (utf8.length > kMaxPendingTextBytes - ui.pending_text_utf8_len ||
        !reserve_text_ops(ui.pending_text_ops, ui.pending_text_op_capacity, ui.pending_text_op_count)) {
        return;
    }
    if (utf8.chars && utf8.length > 0u) {
        const uint32_t needed = ui.pending_text_utf8_len + utf8.length;
        if (needed > ui.pending_text_utf8_capacity) {
            uint32_t next = ui.pending_text_utf8_capacity ? ui.pending_text_utf8_capacity : 1024u;
            while (next < needed) next *= 2u;
            auto* grown = static_cast<char*>(std::realloc(ui.pending_text_utf8, next));
            if (!grown) return;
            ui.pending_text_utf8 = grown;
            ui.pending_text_utf8_capacity = next;
        }
        op.text_offset = ui.pending_text_utf8_len;
        op.text_len = utf8.length;
        std::memcpy(ui.pending_text_utf8 + op.text_offset, utf8.chars, op.text_len);
        ui.pending_text_utf8_len = needed;
    }
    ui.pending_text_ops[ui.pending_text_op_count++] = op;
}

void clear_ime_composition(Context* ctx) noexcept {
    if (!ctx) {
        return;
    }
    ctx->active_ui->ime_preedit.clear();
    ctx->active_ui->ime_runs.clear();
    ctx->active_ui->ime_owner = 0;
    ctx->active_ui->ime_comp_cursor_byte = 0u;
    ctx->active_ui->ime_comp_sel_len_byte = 0u;
}

void cancel_ime_composition(Context* ctx) noexcept {
    clear_ime_composition(ctx);
    if (ctx && !ctx->headless && ctx->active_window) {
        SDL_ClearComposition(ctx->active_window);
    }
}

// Isolate metrics from overlay-only highlights. The sorted index is shared by
// wrapping, selection, hit testing, caret navigation and glyph emission.
static void begin_input_typography(Context* ctx,const TextInputDesc& desc,Str text) noexcept {
    auto& t=ctx->input_typography;
    t={};
    if (desc.password || desc.highlights.empty()) return;
    t.text=text;
    size_t count=0;
    for (const auto& h:desc.highlights) {
        t.gutter|=h.marker!=0;
        if ((h.style & ~InputRemoteCaret) && h.byte_length && h.byte_offset<text.length) ++count;
    }
    if (!count) return;
    auto* styles=ctx->frame_arena.alloc_uninit<TextInputHighlight>(count);
    if (!styles) {t.failed=true;return;}
    size_t n=0;
    bool sorted=true;
    for (auto h:desc.highlights) {
        if (!(h.style & ~InputRemoteCaret) || !h.byte_length || h.byte_offset>=text.length) continue;
        uint32_t end=h.byte_offset+std::min(h.byte_length,text.length-h.byte_offset);
        h.byte_offset=utf8_grapheme_start_at(text.chars,text.length,h.byte_offset);
        const uint32_t safe=utf8_grapheme_start_at(text.chars,text.length,end);
        if (safe!=end) end=utf8_next_grapheme(text.chars,text.length,safe);
        h.byte_length=end-h.byte_offset;
        if (n && h.byte_offset<styles[n-1].byte_offset) sorted=false;
        styles[n++]=h;
        t.scale=std::fmax(t.scale,input_style_scale(h.style));
    }
    if (!sorted) std::sort(styles,styles+n,[](const auto& a,const auto& b){return a.byte_offset<b.byte_offset;});
    size_t kept=0;
    uint32_t covered=0;
    for (size_t i=0;i<n;++i) {
        auto h=styles[i];
        const uint32_t end=h.byte_offset+h.byte_length;
        if (end<=covered) continue;
        h.byte_offset=std::max(h.byte_offset,covered);
        h.byte_length=end-h.byte_offset;
        styles[kept++]=h;
        covered=end;
    }
    t.runs={styles,kept};
}

static void input_splice(Context* ctx,Str line,uint32_t start,uint32_t insertion,uint32_t preedit) noexcept {
    auto& t=ctx->input_typography;
    t.splice=line;
    t.line=start;
    t.insertion=insertion;
    t.preedit=preedit;
}
float text_input_line_height_logical(Context* ctx, const TextInputDesc& desc) noexcept {
    const float font_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 13.0f;
    return scaled_font_span_px(ctx, desc.font_id, font_px) * (ctx ? ctx->input_typography.scale : 1.f);
}

float text_input_line_advance_logical(Context* ctx, const TextInputDesc& desc) noexcept {
    const float font_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 13.0f;
    const float line_h = text_input_line_height_logical(ctx,desc);
    return desc.multiline ? std::floor(std::fmax(line_h * 1.15f, font_px * 1.35f) + 0.5f) : line_h;
}

TextInnerGeom compute_text_inner_geom(Context* ctx, Rect box_logical, const TextInputDesc& desc) noexcept {
    const float font_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 13.0f;
    const float line_h = text_input_line_height_logical(ctx,desc);
    const float line_adv = desc.multiline ? std::floor(std::fmax(line_h * 1.15f, font_px * 1.35f) + 0.5f) : line_h;
    const float ix = box_logical.x + desc.padding.left;
    const float iy = box_logical.y + desc.padding.top;
    const float iw = (box_logical.w > desc.padding.left + desc.padding.right)
        ? (box_logical.w - desc.padding.left - desc.padding.right) : 0.0f;
    const float ih = (box_logical.h > desc.padding.top + desc.padding.bottom)
        ? (box_logical.h - desc.padding.top - desc.padding.bottom) : 0.0f;
    const bool has_scale_adjust = (line_h != font_px);
    const float oy = desc.multiline
        ? iy
        : (ih > line_h
            ? (iy + 0.5f * (ih - line_h))
            : (has_scale_adjust ? std::fmax(box_logical.y + 1.0f, iy + 0.5f * (ih - line_h)) : iy));
    const float clip_pad_top = (desc.padding.top > 2.0f) ? 2.0f : desc.padding.top;
    const float clip_pad_bot = (desc.padding.bottom > 3.0f) ? 3.0f : desc.padding.bottom;
    float clip_y0 = iy - clip_pad_top;
    float clip_y1 = iy + ih + clip_pad_bot;
    if (!desc.multiline && has_scale_adjust && line_h > ih) {
        const float box_inner_y0 = box_logical.y + 1.0f;
        const float box_inner_y1 = box_logical.y + box_logical.h - 1.0f;
        if (box_inner_y1 > box_inner_y0) {
            clip_y0 = std::fmin(clip_y0, std::fmax(box_inner_y0, oy - 1.0f));
            clip_y1 = std::fmax(clip_y1, std::fmin(box_inner_y1, oy + line_h + 1.0f));
        }
    }
    return TextInnerGeom{
        .clip_logical = Rect{ ix, clip_y0, iw, clip_y1 - clip_y0 },
        .origin_x = ix,
        .origin_y = oy,
        .font_px = font_px,
        .line_h = line_h,
        .line_adv = line_adv,
    };
}

constexpr bool is_wrap_ideograph(uint32_t cp) noexcept {
    return (cp >= 0x3000u && cp <= 0x30FFu) ||
           (cp >= 0x3400u && cp <= 0x4DBFu) ||
           (cp >= 0x4E00u && cp <= 0x9FFFu) ||
           (cp >= 0xAC00u && cp <= 0xD7AFu) ||
           (cp >= 0xF900u && cp <= 0xFAFFu) ||
           (cp >= 0xFF00u && cp <= 0xFFEFu) ||
           (cp >= 0x20000u && cp <= 0x3FFFFu);
}

constexpr bool is_kinsoku_no_start(uint32_t cp) noexcept {
    return cp == 0x3001u || cp == 0x3002u || cp == 0x3009u || cp == 0x300Bu ||
           cp == 0x300Du || cp == 0x300Fu || cp == 0x3011u || cp == 0x3015u ||
           cp == 0x3017u || cp == 0x3019u || cp == 0x301Bu || cp == 0x30FCu ||
           cp == 0x2019u || cp == 0x201Du || cp == 0x2026u || cp == 0xFF01u ||
           cp == 0xFF09u || cp == 0xFF0Cu || cp == 0xFF0Eu || cp == 0xFF1Au ||
           cp == 0xFF1Bu || cp == 0xFF1Fu || cp == 0xFF3Du || cp == 0xFF5Du;
}

constexpr bool is_kinsoku_no_end(uint32_t cp) noexcept {
    return cp == 0x3008u || cp == 0x300Au || cp == 0x300Cu || cp == 0x300Eu ||
           cp == 0x3010u || cp == 0x3014u || cp == 0x3016u || cp == 0x3018u ||
           cp == 0x301Au || cp == 0x2018u || cp == 0x201Cu || cp == 0xFF08u ||
           cp == 0xFF3Bu || cp == 0xFF5Bu;
}

inline float text_input_wrap_width(const TextInputDesc& desc, const TextInnerGeom& geom) noexcept {
    if (!desc.multiline || !desc.word_wrap || geom.clip_logical.w <= 6.0f) {
        return 0.0f;
    }
    return geom.clip_logical.w - 3.0f;
}

// Four-way LRU with a bounded working set. Allocation is deferred until the
// frame after the first large input, and released after sustained inactivity.
void InputLineCache::begin_frame() noexcept {
    if (!requested) {
        if (entries.count && ++idle>=120u) entries.destroy();
        return;
    }
    idle=0;
    const uint32_t want=std::min(requested,8192u);
    requested=0;
    if (want>entries.count && entries.reserve(want)) {
        entries.count=entries.cap;
        std::fill_n(entries.data,entries.count,InputLineEntry{});
    }
}

// Match complete bytes and layout inputs, including the active face and style.
// The sole pointer returned is a write candidate, consumed before the visitor.
static InputLineEntry* input_line_lookup(Context* ctx,const char* s,uint32_t len,uint32_t offset,
        uint16_t font,float size,float spacing,uint32_t tabs,float wrap,InputLineEntry& key,float& width) noexcept {
    auto& entries=ctx->input_lines.entries;
    if (!entries.count || len>InputLineEntry::max_bytes || !ctx->atlas.font_valid ||
        ctx->active_ot_flags || ctx->active_ot_feature_count) return nullptr;
    uint16_t style=0;
    const auto* span=input_style_at_or_after(ctx->input_typography,offset);
    if (span && span->byte_offset<offset+len) {
        if (span->byte_offset>offset || span->byte_offset+span->byte_length<offset+len) return nullptr;
        style=span->style;
    }
    // Mix whole words for the bucket index. A hit still compares every byte.
    uint64_t h=len;
    uint32_t pos=0;
    for (;pos+8<=len;pos+=8) {
        uint64_t word;
        std::memcpy(&word,s+pos,8);
        h=(h^word)*0x9E3779B185EBCA87ULL;
    }
    if (pos<len) h^=fnv1a_64(s+pos,len-pos);
    const uint64_t hash=hash_u64(h ^ (uint64_t(style)<<32) ^ font);
    auto* group=entries.data+(uint32_t(hash)&(entries.count-4u));
    auto* oldest=group;
    const bool rtl=ctx->effective_layout_direction==LayoutDirection::Rtl;
    for (uint32_t i=0;i<4;++i) {
        auto& e=group[i];
        if (e.hash==hash && e.length==len && e.revision==ctx->atlas.font_revision &&
            e.locale==ctx->active_locale_hash && e.font==font && e.style==style && e.rtl==rtl &&
            e.tabs==tabs && e.size==size && e.spacing==spacing && e.wrap==wrap && !std::memcmp(e.text,s,len)) {
            e.epoch=ctx->arena_epoch;
            width=e.width;
            return nullptr;
        }
        if (e.epoch<oldest->epoch) oldest=&e;
    }
    key.epoch=ctx->arena_epoch;key.hash=hash;key.revision=ctx->atlas.font_revision;
    key.locale=ctx->active_locale_hash;key.tabs=tabs;key.font=font;key.style=style;
    key.size=size;key.spacing=spacing;key.wrap=wrap;key.length=uint8_t(len);key.rtl=rtl;
    return oldest;
}
// When a single shaping run covers the rest of a paragraph, several visual
// rows can use its advances. Require an independent glyph per grapheme and
// a stable LTR script at each break. Rewind scratch before calling visitors.
static bool independent_wrap_run(const char* text, std::span<const ShapedGlyph> glyphs,
        const uint32_t* ends, uint32_t count) noexcept {
    if (glyphs.size() != count) return false;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t at = i ? ends[i - 1u] : 0u;
        const auto& g = glyphs[i];
        if (g.cluster != at || g.cluster_end != ends[i] || g.bidi_level || g.is_rtl || g.unsafe_to_break) return false;
        const uint32_t cp = utf8_decode_at(text, ends[i], at);
        if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z')) {
            if (ends[i] != at + 1u) return false;
        } else if (ends[i] != at + 3u || !((cp >= 0x4e00u && cp <= 0x9fffu) ||
                   (cp >= 0x3400u && cp <= 0x4dbfu) || cp == 0x3001u || cp == 0x3002u ||
                   cp == 0xff0cu || cp == 0xff01u || cp == 0xff1au || cp == 0xff1bu || cp == 0xff1fu)) return false;
    }
    return true;
}
void for_each_wrapped_subline_cb(
    Context* ctx,
    uint16_t font_id,
    const char* s,
    uint32_t len,
    float font_size_px,
    float letter_spacing,
    bool password,
    uint32_t tab_width,
    float wrap_w,
    WrappedSublineVisitor emit,
    void* user_data,
    std::span<const WrappedInlineInset> insets) noexcept
{
    if (!s || len == 0u) {
        (void)emit(user_data, WrappedSubline{ 0u, 0u, 0u, 0.0f });
        return;
    }
    // Measurement, selection and drawing visit the same committed lines in a
    // frame. Reuse a single-row result only for the exact slice and width.
    InputLineWidth* memo=nullptr;
    InputLineEntry key{};
    InputLineEntry* store=nullptr;
    if (ctx && ctx->input_typography.widths && !password && insets.empty()) {
        auto& t=ctx->input_typography;
        const auto offset=uintptr_t(s)-uintptr_t(t.text.chars);
        if (len<=t.text.length && offset<=t.text.length-len) {
            memo=t.widths+((offset*2654435761u)%t.width_count);
            if (memo->start==offset && memo->length==len && memo->wrap==wrap_w) {
                (void)emit(user_data,WrappedSubline{0,len,0,memo->width});
                return;
            }
            float cached=-1.f;
            if (wrap_w>0.f && letter_spacing>=0.f) {
                store=input_line_lookup(ctx,s,len,uint32_t(offset),font_id,font_size_px,letter_spacing,tab_width,wrap_w,key,cached);
                if (cached>=0.f) {
                    *memo={uint32_t(offset),len,wrap_w,cached};
                    (void)emit(user_data,WrappedSubline{0,len,0,cached});
                    return;
                }
            }
        }
    }
    const uint32_t inset_count = static_cast<uint32_t>(insets.size());
    if (wrap_w <= 0.0f) {
        float total_w = 0.0f;
        measure_line_segment_x(
            ctx, font_id, s, len, 0u, 0u,
            font_size_px, letter_spacing, password, false, nullptr, nullptr, &total_w, tab_width);
        for (uint32_t i = 0u; i < inset_count; ++i) {
            if (insets[i].byte_offset < len && insets[i].width_px > 0.0f) {
                total_w += insets[i].width_px;
            }
        }
        (void)emit(user_data, WrappedSubline{ 0u, len, 0u, total_w });
        return;
    }

    const float base_px = (font_size_px > 0.0f) ? font_size_px : 14.0f;
    const uint16_t slot_idx = (ctx && ctx->atlas.font_valid) ? resolve_font_slot_idx(&ctx->atlas, font_id) : kInvalidFont;
    const bool fallback = (!ctx || !ctx->atlas.font_valid || slot_idx == kInvalidFont || password || !ctx->frame_arena.base);
    const float cp_adv = (!ctx || !ctx->atlas.font_valid || slot_idx == kInvalidFont)
        ? (base_px * 0.55f)
        : (ctx->atlas.slots[slot_idx].bullet_advance_em * base_px);
    const float tab_w_px = (!fallback)
        ? (static_cast<float>(tab_width) * ctx->atlas.slots[slot_idx].space_advance_em * base_px + letter_spacing)
        : (static_cast<float>(tab_width) * cp_adv + letter_spacing);

    constexpr uint32_t kRunSoftLimit = 2048u;
    constexpr uint32_t kRunHardLimit = 16384u;
    // Keep the short-line cache and context-dependent shaping on their usual paths.
    AsciiFastFont* ascii = nullptr;
    AsciiWrapStyle style{};
    if (!fallback && len > InputLineEntry::max_bytes && insets.empty() &&
        ctx->effective_layout_direction != LayoutDirection::Rtl) {
        ascii = ascii_fast_font_for_run(ctx, slot_idx, s, len);
        if (ascii && !ctx->input_typography.runs.empty() && (len > kRunHardLimit ||
            !prepare_ascii_wrap_style(ctx, slot_idx, *ascii, {s, len}, style))) ascii = nullptr;
    }
    const uint32_t ascii_revision = ascii ? ctx->atlas.font_revision : 0u;
    uint32_t validated = style.font ? len : 0u;
    uint32_t scanned = 0u, space_end = 0u, ascii_start = 0u;

    uint32_t sub_start = 0u;
    uint32_t sub_idx = 0u;
    uint32_t sub_ins_start = 0u;

    while (sub_start < len) {
        // A visitor can change the font scale and free the previous pair table.
        if (ascii && ctx->atlas.font_revision != ascii_revision) ascii = nullptr;
        while (sub_ins_start < inset_count && insets[sub_ins_start].byte_offset < sub_start) {
            ++sub_ins_start;
        }
        uint32_t ins_idx = sub_ins_start;
        auto consume_insets = [&](uint32_t g_start, uint32_t g_end, float grapheme_adv) noexcept -> float {
            float extra = 0.0f;
            while (ins_idx < inset_count && insets[ins_idx].byte_offset < g_end) {
                if (insets[ins_idx].byte_offset >= g_start && insets[ins_idx].width_px > 0.0f) {
                    extra += insets[ins_idx].width_px;
                }
                ++ins_idx;
            }
            const float max_inset_w = wrapped_inline_inset_max_w(wrap_w, base_px, grapheme_adv);
            return (extra > max_inset_w) ? max_inset_w : extra;
        };

        uint32_t pos = sub_start;
        uint32_t ascii_end = pos;
        float pen_x = 0.0f;
        uint32_t last_break_off = sub_start;
        float last_break_w = 0.0f;
        bool prev_was_ws = false;
        bool broken = false;

        while (pos < len) {
            if (s[pos] == '\t') {
                ascii = nullptr;
                const uint32_t g_end = pos + 1u;
                const float ins_adv = consume_insets(pos, g_end, tab_w_px);
                const float step_w = ins_adv + tab_w_px;
                if (pos > sub_start && pen_x + step_w > wrap_w + 0.01f) {
                    if (ins_adv == 0.0f && !prev_was_ws && pen_x <= wrap_w + 0.01f) {
                        pen_x += tab_w_px;
                        last_break_off = g_end;
                        last_break_w = pen_x;
                        prev_was_ws = true;
                        pos = g_end;
                        continue;
                    }
                    const uint32_t brk = (last_break_off > sub_start) ? last_break_off : pos;
                    const float brk_w = (last_break_off > sub_start) ? last_break_w : pen_x;
                    if (!emit(user_data, WrappedSubline{ sub_start, brk, sub_idx++, brk_w })) {
                        return;
                    }
                    sub_start = brk;
                    broken = true;
                    break;
                }
                pen_x += step_w;
                last_break_off = g_end;
                last_break_w = pen_x;
                prev_was_ws = true;
                pos = g_end;
                continue;
            }

            if (ascii && pos == ascii_end) {
                // Validate only new bytes, including the pair across the old frontier
                // and one byte beyond the run to rule out a combining mark there.
                const uint32_t hard = pos + std::min(len - pos, kRunHardLimit);
                const uint32_t through = hard + (hard < len);
                if (validated < through) {
                    const uint32_t start = validated ? validated - 1u : 0u;
                    if (!validate_ascii_run(ctx, slot_idx, *ascii, s + start, through - start)) {
                        ascii = nullptr;
                        continue;
                    }
                    validated = through;
                }
                // Match the shaping chunks below, including kerning at the last
                // space before the soft limit. Carry the scan across line breaks.
                if (pos < ascii_start) { // A wide line can break in an earlier chunk.
                    scanned = pos;
                    space_end = pos;
                }
                ascii_start = pos;
                const uint32_t soft = pos + std::min(len - pos, kRunSoftLimit);
                while (scanned < hard && (scanned < soft || space_end <= pos)) {
                    if (s[scanned++] == ' ') space_end = scanned;
                }
                const bool whole = memo && pos == 0u && len <= kRunSoftLimit;
                ascii_end = !whole && len - pos >= kRunSoftLimit && space_end > pos ? space_end : scanned;
            }
            if (fallback || ascii) {
                uint32_t g_end;
                float g_adv;
                if (ascii) {
                    g_end = pos + 1u;
                    const float scale = ctx->atlas.slots[slot_idx].scale_1px;
                    g_adv = style.advance(*ascii, scale, s, pos, ascii_end) * base_px + letter_spacing;
                } else {
                    g_end = password ? utf8_next_boundary(s, len, pos) : utf8_next_grapheme(s, len, pos);
                    const uint32_t g_cps = password ? 1u : std::max(1u, count_utf8_cps(s + pos, g_end - pos));
                    g_adv = static_cast<float>(g_cps) * cp_adv + letter_spacing;
                }
                const float ins_adv = consume_insets(pos, g_end, g_adv);
                const float step_w = ins_adv + g_adv;
                const uint32_t cp = utf8_decode_at(s, len, pos);
                const bool is_ws = (cp == ' ');
                if (pos > sub_start && pen_x + step_w > wrap_w + 0.01f) {
                    if (ins_adv == 0.0f && is_ws && !prev_was_ws && pen_x <= wrap_w + 0.01f) {
                        pen_x += g_adv;
                        last_break_off = g_end;
                        last_break_w = pen_x;
                        prev_was_ws = true;
                        pos = g_end;
                        continue;
                    }
                    const uint32_t brk = (last_break_off > sub_start) ? last_break_off : pos;
                    const float brk_w = (last_break_off > sub_start) ? last_break_w : pen_x;
                    if (!emit(user_data, WrappedSubline{ sub_start, brk, sub_idx++, brk_w })) {
                        return;
                    }
                    sub_start = brk;
                    broken = true;
                    break;
                }
                pen_x += step_w;
                prev_was_ws = is_ws;
                const uint32_t next_cp = (g_end < len) ? utf8_decode_at(s, len, g_end) : 0u;
                const bool next_no_start = (g_end < len) && is_kinsoku_no_start(next_cp);
                const bool next_ideo = (g_end < len) && is_wrap_ideograph(next_cp) && !next_no_start;
                if (!is_kinsoku_no_end(cp) && !next_no_start &&
                    (is_ws || cp == '-' || cp == '/' || cp == '\\' || is_wrap_ideograph(cp) || next_ideo))
                {
                    last_break_off = g_end;
                    last_break_w = pen_x;
                }
                pos = g_end;
                continue;
            }

            uint32_t run_limit = len;
            if (ins_idx < inset_count) {
                uint32_t next_ins = ins_idx;
                while (next_ins < inset_count && insets[next_ins].byte_offset <= pos) ++next_ins;
                if (next_ins < inset_count && insets[next_ins].byte_offset < run_limit) {
                    run_limit = insets[next_ins].byte_offset;
                }
            }
            uint32_t chunk_end = pos;
            if (memo && !pos && len<=kRunSoftLimit && !std::memchr(s,'\t',len)) chunk_end=len;
            uint32_t last_ws_end = 0u;
            while (chunk_end < run_limit && s[chunk_end] != '\t') {
                const uint32_t g_next = grapheme_end_from_start({s, len}, chunk_end);
                if (g_next <= chunk_end) {
                    ++chunk_end;
                    break;
                }
                chunk_end = g_next;
                const uint32_t run_bytes = chunk_end - pos;
                if (s[chunk_end - 1u] == ' ') {
                    last_ws_end = chunk_end;
                    if (run_bytes >= kRunSoftLimit) {
                        break;
                    }
                } else if (run_bytes >= kRunSoftLimit && last_ws_end > pos) {
                    chunk_end = last_ws_end;
                    break;
                } else if (run_bytes >= kRunHardLimit) {
                    break;
                }
            }
            if (chunk_end <= pos) {
                chunk_end = utf8_next_grapheme(s, len, pos);
                if (chunk_end <= pos) {
                    chunk_end = pos + 1u;
                }
            }

            const uint32_t run_len = chunk_end - pos;
            const size_t run_mark = ctx->frame_arena.mark();
            bool is_rtl = false;
            const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, slot_idx, s + pos, run_len, &is_rtl);
            if (glyphs.empty()) store=nullptr;
            // If all advances are nonnegative and the complete paragraph fits,
            // no grapheme can overflow. Near a break use the exact cluster path
            // so summation order cannot affect the wrap decision.
            if (memo && !pos && chunk_end==len && !glyphs.empty() && len<=kRunSoftLimit) {
                float width=0.f;
                bool monotone=true;
                for (const auto& glyph:glyphs) {
                    const float step=glyph.x_advance_1px*base_px+letter_spacing;
                    if (step<0.f) {monotone=false;break;}
                    width+=step;
                }
                const float margin=std::fmax(.1f,width*float(len)*FLT_EPSILON*4.f);
                if (monotone && width+margin<wrap_w) {
                    pen_x=width;
                    ctx->frame_arena.rewind(run_mark);
                    break;
                }
            }
            uint32_t ng = 0u;
            for (uint32_t gp = 0u; gp < run_len; gp = grapheme_end_from_start({s + pos, run_len}, gp)) {
                ++ng;
            }
            uint32_t* grp_end = (ng > 0u) ? ctx->frame_arena.alloc_uninit<uint32_t>(ng) : nullptr;
            float* grp_adv = (ng > 0u) ? ctx->frame_arena.alloc<float>(ng) : nullptr;
            uint32_t* byte_to_grp = (ng > 0u) ? ctx->frame_arena.alloc_uninit<uint32_t>(run_len) : nullptr;
            if (!grp_end || !grp_adv || !byte_to_grp) {
                ctx->frame_arena.rewind(run_mark);
                return;
            }
            {
                uint32_t k = 0u;
                for (uint32_t gp = 0u; gp < run_len;) {
                    const uint32_t gn = grapheme_end_from_start({s + pos, run_len}, gp);
                    grp_end[k] = gn;
                    for (uint32_t b = gp; b < gn; ++b) {
                        byte_to_grp[b] = k;
                    }
                    ++k;
                    gp = gn;
                }
            }

            const uint32_t gcount = static_cast<uint32_t>(glyphs.size());
            uint32_t gi = 0u;
            while (gi < gcount) {
                const uint32_t c0 = glyphs[gi].cluster;
                uint32_t c1 = glyphs[gi].cluster_end;
                uint32_t gi_end = gi + 1u;
                while (gi_end < gcount && glyphs[gi_end].cluster == c0) {
                    if (glyphs[gi_end].cluster_end > c1) {
                        c1 = glyphs[gi_end].cluster_end;
                    }
                    ++gi_end;
                }
                float cluster_adv = 0.0f;
                for (uint32_t m = gi; m < gi_end; ++m) {
                    cluster_adv += glyphs[m].x_advance_1px * base_px + letter_spacing;
                }
                if (c0 < run_len) {
                    const uint32_t c1_clamped = (c1 > c0 && c1 <= run_len) ? c1 : (c0 + 1u);
                    const uint32_t ga = byte_to_grp[c0];
                    const uint32_t gb = byte_to_grp[c1_clamped - 1u];
                    const uint32_t span_g = (gb >= ga) ? (gb - ga + 1u) : 1u;
                    const float per_g = cluster_adv / static_cast<float>(span_g);
                    for (uint32_t k = ga; k <= gb; ++k) {
                        grp_adv[k] += per_g;
                    }
                }
                gi = gi_end;
            }

            const bool reuse = pos == sub_start && chunk_end == len && run_len > InputLineEntry::max_bytes &&
                insets.empty() && !is_rtl && !ctx->input_typography.splice.length &&
                ctx->effective_layout_direction != LayoutDirection::Rtl && independent_wrap_run(s + pos, glyphs, grp_end, ng);
            // Bounded output batch. A full batch resumes at its last break.
            WrappedSubline rows[64];
            uint32_t row_count = 0;
            for (uint32_t k = 0u; k < ng; ++k) {
                const uint32_t g_start = pos + ((k > 0u) ? grp_end[k - 1u] : 0u);
                const uint32_t g_end = pos + grp_end[k];
                const float g_adv = grp_adv[k];
                const float ins_adv = consume_insets(g_start, g_end, g_adv);
                const float step_w = ins_adv + g_adv;
                const uint32_t cp = utf8_decode_at(s, len, g_start);
                const bool is_ws = (cp == ' ');
                if (g_start > sub_start && pen_x + step_w > wrap_w + 0.01f) {
                    if (ins_adv == 0.0f && is_ws && !prev_was_ws && pen_x <= wrap_w + 0.01f) {
                        pen_x += g_adv;
                        last_break_off = g_end;
                        last_break_w = pen_x;
                        prev_was_ws = true;
                        continue;
                    }
                    const uint32_t brk = (last_break_off > sub_start) ? last_break_off : g_start;
                    const float brk_w = (last_break_off > sub_start) ? last_break_w : pen_x;
                    rows[row_count++] = {sub_start, brk, sub_idx++, brk_w};
                    sub_start = brk;
                    // Common punctuation can inherit a different script when it
                    // starts a run. Shape again from the actual break in that case.
                    if (reuse && row_count < std::size(rows) && !is_kinsoku_no_start(utf8_decode_at(s, len, brk))) {
                        pen_x = last_break_w = 0.f;
                        last_break_off = brk;
                        prev_was_ws = false;
                        k = byte_to_grp[brk - pos] - 1u;
                        continue;
                    }
                    broken = true;
                    break;
                }
                pen_x += step_w;
                prev_was_ws = is_ws;
                const uint32_t next_cp = (g_end < len) ? utf8_decode_at(s, len, g_end) : 0u;
                const bool next_no_start = (g_end < len) && is_kinsoku_no_start(next_cp);
                const bool next_ideo = (g_end < len) && is_wrap_ideograph(next_cp) && !next_no_start;
                if (!is_kinsoku_no_end(cp) && !next_no_start &&
                    (is_ws || cp == '-' || cp == '/' || cp == '\\' || is_wrap_ideograph(cp) || next_ideo))
                {
                    last_break_off = g_end;
                    last_break_w = pen_x;
                }
            }
            ctx->frame_arena.rewind(run_mark);
            const auto revision = ctx->atlas.font_revision;
            for (uint32_t i = 0; i < row_count; ++i) {
                if (!emit(user_data, rows[i])) return;
                if (ctx->atlas.font_revision != revision) {
                    sub_start = rows[i].end;
                    sub_idx = rows[i].sub_idx + 1u;
                    broken = true;
                    break;
                }
            }
            if (broken) break;
            pos = chunk_end;
        }

        if (!broken) {
            if (memo && !sub_start) {
                *memo={uint32_t(s-ctx->input_typography.text.chars),len,wrap_w,pen_x};
                if (store && ctx->atlas.font_revision==key.revision) {
                    key.width=pen_x;
                    std::memcpy(key.text,s,len);
                    *store=key;
                }
            }
            (void)emit(user_data, WrappedSubline{ sub_start, len, sub_idx++, pen_x });
            break;
        }
    }
}

uint32_t count_wrapped_sublines(
    Context* ctx,
    uint16_t font_id,
    const char* s,
    uint32_t len,
    float font_size_px,
    float letter_spacing,
    bool password,
    uint32_t tab_width,
    float wrap_w,
    std::span<const WrappedInlineInset> insets) noexcept
{
    uint32_t count = 0u;
    for_each_wrapped_subline(ctx, font_id, s, len, font_size_px, letter_spacing, password, tab_width, wrap_w,
        [&](const WrappedSubline&) noexcept {
            ++count;
            return true;
        }, insets);
    return (count > 0u) ? count : 1u;
}

WrappedSubline locate_wrapped_offset(
    Context* ctx,
    uint16_t font_id,
    const char* s,
    uint32_t len,
    uint32_t rel_offset,
    bool wrap_affinity,
    float font_size_px,
    float letter_spacing,
    bool password,
    uint32_t tab_width,
    float wrap_w,
    float* out_x,
    std::span<const WrappedInlineInset> insets,
    CaretAffinity affinity) noexcept {
    const uint32_t clamped = (rel_offset <= len) ? rel_offset : len;
    WrappedSubline found = {};
    bool matched = false;
    for_each_wrapped_subline(ctx, font_id, s, len, font_size_px, letter_spacing, password, tab_width, wrap_w,
        [&](const WrappedSubline& sub) noexcept {
            const bool is_last = (sub.end >= len);
            if (clamped < sub.end || (clamped == sub.end && (is_last || wrap_affinity))) {
                found = sub;
                matched = true;
                return false;
            }
            found = sub;
            return true;
        }, insets);
    if (out_x) {
        if (!matched) {
            *out_x = found.width_px;
        } else if (s && found.end > found.start) {
            float x = 0.0f;
            measure_line_segment_x(
                ctx, font_id, s + found.start, found.end - found.start,
                (clamped > found.start) ? (clamped - found.start) : 0u, 0u,
                font_size_px, letter_spacing, password, false, &x, nullptr, nullptr, tab_width, affinity);
            *out_x = x;
        } else {
            *out_x = 0.0f;
        }
    }
    return found;
}

uint32_t hit_line_segment_x(
    Context* ctx,
    uint16_t font_id,
    const char* seg,
    uint32_t seg_len,
    float font_size_px,
    float letter_spacing,
    bool password,
    uint32_t tab_width,
    float local_x,
    bool* out_past_end,
    CaretAffinity* affinity) noexcept {
    if (out_past_end) {
        *out_past_end = false;
    }
    if (!seg || seg_len == 0u || local_x <= 0.0f) {
        return 0u;
    }
    const float base_px = (font_size_px > 0.0f) ? font_size_px : 14.0f;
    float pen_x = 0.0f;
    const uint16_t slot_idx = (ctx && ctx->atlas.font_valid) ? resolve_font_slot_idx(&ctx->atlas, font_id) : kInvalidFont;
    if (!ctx || !ctx->atlas.font_valid || slot_idx == kInvalidFont || password) {
        const float cp_adv = (!ctx || !ctx->atlas.font_valid || slot_idx == kInvalidFont)
            ? (base_px * 0.55f)
            : (ctx->atlas.slots[slot_idx].bullet_advance_em * base_px);
        uint32_t p = 0u;
        while (p < seg_len) {
            const uint32_t next = password ? utf8_next_boundary(seg, seg_len, p) : utf8_next_grapheme(seg, seg_len, p);
            const uint32_t cp = utf8_decode_at(seg, seg_len, p);
            const float adv = ((cp == '\t' && !password) ? static_cast<float>(tab_width) * cp_adv : cp_adv) + letter_spacing;
            if (local_x < pen_x + 0.5f * adv) {
                return p;
            }
            pen_x += adv;
            p = next;
        }
        if (out_past_end) {
            *out_past_end = (seg_len > 0u && local_x >= pen_x);
        }
        return seg_len;
    }

    const float primary_space_adv_em = ctx->atlas.slots[slot_idx].space_advance_em;
    bool last_run_rtl = false;
    uint32_t last_run_start = 0u;
    uint32_t pos = 0u;
    while (pos < seg_len) {
        if (seg[pos] == '\t') {
            const float adv = static_cast<float>(tab_width) * primary_space_adv_em * base_px + letter_spacing;
            if (local_x < pen_x + adv) {
                const bool after = local_x >= pen_x + 0.5f * adv;
                if (affinity) *affinity = after ? CaretAffinity::Upstream : CaretAffinity::Downstream;
                return after ? pos + 1u : pos;
            }
            pen_x += adv;
            last_run_rtl = false;
            last_run_start = pos;
            ++pos;
            continue;
        }
        uint32_t run_end = pos;
        while (run_end < seg_len && seg[run_end] != '\t') {
            ++run_end;
        }
        const uint32_t run_len = run_end - pos;
        bool is_rtl = false;
        const size_t run_mark = ctx->frame_arena.mark();
        const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, slot_idx, seg + pos, run_len, &is_rtl);
        const uint32_t gcount = static_cast<uint32_t>(glyphs.size());
        uint32_t gi = 0u;
        while (gi < gcount) {
            const uint32_t c0 = glyphs[gi].cluster;
            uint32_t c1 = glyphs[gi].cluster_end;
            uint32_t gi_end = gi + 1u;
            while (gi_end < gcount && glyphs[gi_end].cluster == c0) {
                if (glyphs[gi_end].cluster_end > c1) {
                    c1 = glyphs[gi_end].cluster_end;
                }
                ++gi_end;
            }
            float cluster_adv = 0.0f;
            for (uint32_t k = gi; k < gi_end; ++k) {
                cluster_adv += glyphs[k].x_advance_1px * base_px + letter_spacing;
            }
            is_rtl = glyphs[gi].is_rtl != 0;
            if (local_x < pen_x + cluster_adv && c1 > c0) {
                const uint32_t start = pos + c0;
                const uint32_t end = pos + c1;
                uint32_t n_grp = 0u;
                for (uint32_t p = start; p < end; p = grapheme_end_from_start({seg, end}, p)) {
                    ++n_grp;
                }
                uint32_t target = 0u;
                const float rel_x = local_x - pen_x;
                while (target < n_grp && rel_x >= ((static_cast<float>(target) + 0.5f) / static_cast<float>(n_grp)) * cluster_adv) {
                    ++target;
                }
                if (is_rtl) {
                    target = n_grp - target;
                }
                uint32_t hit = start;
                for (uint32_t k = 0u; k < target; ++k) {
                    hit = grapheme_end_from_start({seg, end}, hit);
                }
                if (affinity) *affinity = hit == start ? CaretAffinity::Downstream : CaretAffinity::Upstream;
                ctx->frame_arena.rewind(run_mark);
                return hit;
            }
            pen_x += cluster_adv;
            gi = gi_end;
        }
        ctx->frame_arena.rewind(run_mark);
        last_run_rtl = is_rtl;
        last_run_start = pos;
        pos = run_end;
    }
    if (out_past_end) {
        *out_past_end = (seg_len > 0u && local_x >= pen_x);
    }
    return last_run_rtl ? last_run_start : seg_len;
}

TextVisualPos text_byte_to_visual(
    Context* ctx,
    const TextInputDesc& desc,
    Str text,
    uint32_t byte_pos,
    float wrap_w = 0.0f,
    bool wrap_affinity = false,
    CaretAffinity affinity = CaretAffinity::Automatic) noexcept
{
    const float base_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 14.0f;
    const float line_adv = text_input_line_advance_logical(ctx, desc);
    TextVisualPos out = {};
    if (!text.chars || text.length == 0u) {
        return out;
    }
    const uint32_t clamped = utf8_clamp_boundary(text.chars, text.length, byte_pos);
    if (!desc.multiline) {
        measure_line_segment_x(
            ctx, desc.font_id, text.chars, text.length, clamped, 0u,
            base_px, desc.letter_spacing, desc.password, false, &out.x, nullptr, nullptr, 4u, affinity);
        return out;
    }

    uint32_t line_start = 0u;
    for (;;) {
        uint32_t line_end = line_start;
        while (line_end < text.length && text.chars[line_end] != '\n') {
            ++line_end;
        }
        const uint32_t line_len = line_end - line_start;
        if (wrap_w <= 0.0f) {
            if (clamped <= line_end) {
                measure_line_segment_x(
                    ctx, desc.font_id, text.chars + line_start, line_len, clamped - line_start, 0u,
                    base_px, desc.letter_spacing, desc.password, false, &out.x, nullptr, nullptr, 4u, affinity);
                return out;
            }
            out.y += line_adv;
            ++out.line_idx;
        } else {
            const uint32_t rel = (clamped <= line_end && clamped >= line_start) ? (clamped - line_start) : 0u;
            bool found = false;
            for_each_wrapped_subline(ctx, desc.font_id, text.chars + line_start, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                [&](const WrappedSubline& sub) noexcept {
                    if (clamped <= line_end) {
                        const bool is_last = (sub.end >= line_len);
                        if (rel < sub.end || (rel == sub.end && (is_last || wrap_affinity))) {
                            measure_line_segment_x(
                                ctx, desc.font_id, text.chars + line_start + sub.start, sub.end - sub.start,
                                (rel > sub.start) ? (rel - sub.start) : 0u, 0u,
                                base_px, desc.letter_spacing, desc.password, false, &out.x, nullptr, nullptr, 4u, affinity);
                            found = true;
                            return false;
                        }
                    }
                    out.y += line_adv;
                    ++out.line_idx;
                    return true;
                });
            if (found) {
                return out;
            }
        }
        if (line_end >= text.length) {
            return out;
        }
        line_start = line_end + 1u;
    }
}

uint32_t visual_point_to_byte(
    Context* ctx,
    const TextInputDesc& desc,
    Str text,
    float local_x,
    float local_y,
    float wrap_w = 0.0f,
    bool* out_wrap_affinity = nullptr,
    CaretAffinity* affinity = nullptr) noexcept
{
    if (affinity) *affinity = CaretAffinity::Automatic;
    if (out_wrap_affinity) {
        *out_wrap_affinity = false;
    }
    if (!text.chars || text.length == 0u) {
        return 0u;
    }
    const float base_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 14.0f;
    const float line_adv = text_input_line_advance_logical(ctx, desc);
    const uint32_t target_line = desc.multiline
        ? static_cast<uint32_t>((local_y > 0.0f) ? std::floor(local_y / line_adv) : 0.0f)
        : 0u;

    if (!desc.multiline || wrap_w <= 0.0f) {
        uint32_t line_start = 0u;
        uint32_t line_end = text.length;
        if (desc.multiline) {
            uint32_t cur_line = 0u;
            while (cur_line < target_line && line_start < text.length) {
                if (text.chars[line_start] == '\n') {
                    ++cur_line;
                }
                ++line_start;
            }
            if (cur_line < target_line) {
                return text.length;
            }
            line_end = line_start;
            while (line_end < text.length && text.chars[line_end] != '\n') {
                ++line_end;
            }
        }
        return line_start + hit_line_segment_x(
            ctx, desc.font_id, text.chars + line_start, line_end - line_start,
            base_px, desc.letter_spacing, desc.password, 4u, local_x, nullptr, affinity);
    }

    uint32_t line_start = 0u;
    uint32_t cur_vline = 0u;
    for (;;) {
        uint32_t line_end = line_start;
        while (line_end < text.length && text.chars[line_end] != '\n') {
            ++line_end;
        }
        const uint32_t line_len = line_end - line_start;
        uint32_t found_byte = text.length;
        bool matched = false;
        for_each_wrapped_subline(ctx, desc.font_id, text.chars + line_start, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
            [&](const WrappedSubline& sub) noexcept {
                if (cur_vline == target_line) {
                    bool past_end = false;
                    const uint32_t rel = hit_line_segment_x(
                        ctx, desc.font_id, text.chars + line_start + sub.start, sub.end - sub.start,
                        base_px, desc.letter_spacing, desc.password, 4u, local_x, &past_end, affinity);
                    found_byte = line_start + sub.start + rel;
                    if (out_wrap_affinity) {
                        *out_wrap_affinity = (sub.start + rel == sub.end) && (sub.end < line_len) && past_end;
                    }
                    matched = true;
                    return false;
                }
                ++cur_vline;
                return true;
            });
        if (matched) {
            return found_byte;
        }
        if (line_end >= text.length) {
            return text.length;
        }
        line_start = line_end + 1u;
    }
}

void text_wrapped_home_end(
    Context* ctx,
    const TextInputDesc& desc,
    Str text,
    uint32_t cursor_byte,
    bool cur_affinity,
    bool is_end,
    float wrap_w,
    uint32_t* out_cursor,
    bool* out_affinity) noexcept
{
    const char* s = text.chars ? text.chars : "";
    const uint32_t len = text.length;
    uint32_t ls = 0u;
    uint32_t le = 0u;
    line_bounds_at(s, len, cursor_byte, &ls, &le);
    const uint32_t line_len = le - ls;
    const uint32_t rel = (cursor_byte > ls) ? (cursor_byte - ls) : 0u;
    const float base_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 14.0f;
    const WrappedSubline sub = locate_wrapped_offset(
        ctx, desc.font_id, s + ls, line_len, rel, cur_affinity,
        base_px, desc.letter_spacing, desc.password, 4u, wrap_w, nullptr);
    if (is_end) {
        *out_cursor = ls + sub.end;
        *out_affinity = (sub.end < line_len);
    } else {
        *out_cursor = ls + sub.start;
        *out_affinity = false;
    }
}

void move_caret_vertical(
    Context* ctx,
    const TextInputDesc& desc,
    Str text,
    WidgetState* ws,
    int32_t delta,
    bool extend_selection,
    float wrap_w = 0.0f) noexcept
{
    WidgetCold* c = ensure_widget_cold(ws);
    if (!c || !desc.multiline) {
        return;
    }
    const TextVisualPos cur = text_byte_to_visual(ctx, desc, text, c->edit_cursor, wrap_w, c->edit_wrap_affinity);
    if (c->edit_preferred_x < 0.0f) {
        c->edit_preferred_x = cur.x;
    }
    const float line_adv = text_input_line_advance_logical(ctx, desc);
    const TextVisualPos total_end = text_byte_to_visual(ctx, desc, text, text.length, wrap_w, false);

    if (delta < 0) {
        if (cur.line_idx == 0u) {
            c->edit_cursor = 0u;
            c->edit_wrap_affinity = false;
        } else {
            const uint32_t target_line = cur.line_idx - 1u;
            bool aff = false;
            c->edit_cursor = visual_point_to_byte(
                ctx,
                desc,
                text,
                c->edit_preferred_x,
                (static_cast<float>(target_line) + 0.5f) * line_adv,
                wrap_w,
                &aff);
            c->edit_wrap_affinity = aff;
        }
    } else if (delta > 0) {
        if (cur.line_idx >= total_end.line_idx) {
            c->edit_cursor = text.length;
            c->edit_wrap_affinity = false;
        } else {
            const uint32_t target_line = cur.line_idx + 1u;
            bool aff = false;
            c->edit_cursor = visual_point_to_byte(
                ctx,
                desc,
                text,
                c->edit_preferred_x,
                (static_cast<float>(target_line) + 0.5f) * line_adv,
                wrap_w,
                &aff);
            c->edit_wrap_affinity = aff;
        }
    }
    if (!extend_selection) {
        c->edit_sel_anchor = c->edit_cursor;
    }
}

void measure_text_content_and_ime(
    Context* ctx,
    const TextInputDesc& desc,
    Str committed,
    uint32_t cursor_byte,
    bool composing,
    float* out_total_w,
    float* out_total_h,
    float* out_comp_x,
    float* out_comp_y,
    float* out_comp_w,
    float* out_caret_x,
    float* out_caret_y,
    float wrap_w = 0.0f,
    bool wrap_affinity = false,
    CaretAffinity affinity = CaretAffinity::Automatic) noexcept
{
    const float base_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 13.0f;
    const float line_h = text_input_line_height_logical(ctx, desc);
    const float line_adv = text_input_line_advance_logical(ctx, desc);
    const char* s = committed.chars ? committed.chars : "";
    const uint32_t len = committed.length;
    const uint32_t c_byte = utf8_clamp_boundary(s, len, cursor_byte);

    float pen_x = 0.0f;
    float pen_y = 0.0f;
    float max_w = 0.0f;
    float cx = 0.0f;
    float cy = 0.0f;
    float cw = 0.0f;
    float caret_dx = 0.0f;

    if (composing && ctx && ctx->active_ui->ime_preedit.count > 0u) {
        if (wrap_w > 0.0f && desc.multiline) {
            const uint32_t comp_len = ctx->active_ui->ime_preedit.count;
            const uint32_t comp_cbyte = utf8_clamp_boundary(ctx->active_ui->ime_preedit.data, comp_len, ctx->active_ui->ime_comp_cursor_byte);
            uint32_t line_start = 0u;
            bool any_line = false;
            for (;;) {
                uint32_t line_end = line_start;
                while (line_end < len && s[line_end] != '\n') {
                    ++line_end;
                }
                const uint32_t line_len = line_end - line_start;
                if (any_line) {
                    pen_y += line_adv;
                }
                any_line = true;
                if (c_byte >= line_start && c_byte <= line_end) {
                    const uint32_t rel_c = c_byte - line_start;
                    const size_t sp_mark = ctx->frame_arena.mark();
                    char* spliced = ctx->frame_arena.alloc_uninit<char>(line_len + comp_len + 1u);
                    if (spliced) {
                        if (rel_c > 0u) {
                            std::memcpy(spliced, s + line_start, rel_c);
                        }
                        std::memcpy(spliced + rel_c, ctx->active_ui->ime_preedit.data, comp_len);
                        if (line_len > rel_c) {
                            std::memcpy(spliced + rel_c + comp_len, s + line_start + rel_c, line_len - rel_c);
                        }
                        const uint32_t spliced_len = line_len + comp_len;
                        input_splice(ctx,{spliced,spliced_len},line_start,c_byte,comp_len);
                        bool first_sub = true;
                        bool found_caret = false;
                        for_each_wrapped_subline(ctx, desc.font_id, spliced, spliced_len, base_px, desc.letter_spacing, false, 4u, wrap_w,
                            [&](const WrappedSubline& sub) noexcept {
                                if (!first_sub) {
                                    pen_y += line_adv;
                                }
                                first_sub = false;
                                if (sub.width_px > max_w) {
                                    max_w = sub.width_px;
                                }
                                const uint32_t caret_spliced = rel_c + comp_cbyte;
                                const bool is_last_spliced = (sub.end >= spliced_len);
                                if (!found_caret && (caret_spliced < sub.end || (caret_spliced == sub.end && (is_last_spliced || comp_len == 0u)))) {
                                    found_caret = true;
                                    cy = pen_y;
                                    measure_line_segment_x(
                                        ctx, desc.font_id, spliced + sub.start, sub.end - sub.start,
                                        (caret_spliced > sub.start) ? (caret_spliced - sub.start) : 0u, 0u,
                                        base_px, desc.letter_spacing, false, false, &cx, nullptr, nullptr);
                                    const uint32_t cs = (rel_c > sub.start) ? rel_c : sub.start;
                                    const uint32_t ce = (rel_c + comp_len < sub.end) ? (rel_c + comp_len) : sub.end;
                                    if (ce > cs) {
                                        float c0x = 0.0f;
                                        float c1x = 0.0f;
                                        measure_line_segment_x(
                                            ctx, desc.font_id, spliced + sub.start, sub.end - sub.start,
                                            cs - sub.start, ce - sub.start,
                                            base_px, desc.letter_spacing, false, false, &c0x, &c1x, nullptr);
                                        cw = (c1x > c0x) ? (c1x - c0x) : 0.0f;
                                        caret_dx = (cx > c0x) ? (cx - c0x) : 0.0f;
                                        cx = c0x;
                                    } else {
                                        cw = 0.0f;
                                        caret_dx = 0.0f;
                                    }
                                }
                                return true;
                            });
                    }
                    ctx->input_typography.splice={};
                    ctx->frame_arena.rewind(sp_mark);
                } else {
                    bool first_sub = true;
                    for_each_wrapped_subline(ctx, desc.font_id, s + line_start, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                        [&](const WrappedSubline& sub) noexcept {
                            if (!first_sub) {
                                pen_y += line_adv;
                            }
                            first_sub = false;
                            if (sub.width_px > max_w) {
                                max_w = sub.width_px;
                            }
                            return true;
                        });
                }
                if (line_end >= len) {
                    break;
                }
                line_start = line_end + 1u;
            }
        } else {
            const auto walk_slice = [&](const char* beg, uint32_t slice_len, bool mask) noexcept {
                uint32_t pos = 0u;
                while (pos <= slice_len) {
                    uint32_t seg_end = pos;
                    while (seg_end < slice_len && !(desc.multiline && beg[seg_end] == '\n')) {
                        ++seg_end;
                    }
                    if (seg_end > pos) {
                        float seg_w = 0.0f;
                        measure_line_segment_x(
                            ctx, desc.font_id, beg + pos, seg_end - pos, 0u, 0u,
                            base_px, desc.letter_spacing, mask, false, nullptr, nullptr, &seg_w);
                        pen_x += seg_w;
                    }
                    if (pen_x > max_w) {
                        max_w = pen_x;
                    }
                    if (seg_end >= slice_len) {
                        break;
                    }
                    pen_x = 0.0f;
                    pen_y += line_adv;
                    pos = seg_end + 1u;
                }
            };

            walk_slice(s, c_byte, desc.password);
            cx = pen_x;
            cy = pen_y;
            measure_line_segment_x(
                ctx, desc.font_id, ctx->active_ui->ime_preedit.data, ctx->active_ui->ime_preedit.count, ctx->active_ui->ime_comp_cursor_byte, 0u,
                base_px, desc.letter_spacing, false, false, &caret_dx, nullptr, &cw);
            pen_x += cw;
            if (pen_x > max_w) {
                max_w = pen_x;
            }
            if (c_byte < len) {
                walk_slice(s + c_byte, len - c_byte, desc.password);
            }
        }
    } else if (!desc.multiline) {
        measure_line_segment_x(
            ctx, desc.font_id, s, len, c_byte, 0u,
            base_px, desc.letter_spacing, desc.password, false, &cx, nullptr, &max_w, 4u, affinity);
    } else {
        uint32_t line_start = 0u;
        bool first_visual = true;
        for (;;) {
            const auto* nl=static_cast<const char*>(std::memchr(s+line_start,'\n',len-line_start));
            const uint32_t line_end=nl?uint32_t(nl-s):len;
            const uint32_t line_len = line_end - line_start;
            if (wrap_w <= 0.0f) {
                if (!first_visual) {
                    pen_y += line_adv;
                }
                first_visual = false;
                float line_w = 0.0f;
                if (c_byte >= line_start && c_byte <= line_end) {
                    cy = pen_y;
                    measure_line_segment_x(
                        ctx, desc.font_id, s + line_start, line_len, c_byte - line_start, 0u,
                        base_px, desc.letter_spacing, desc.password, false, &cx, nullptr, &line_w, 4u, affinity);
                } else {
                    measure_line_segment_x(
                        ctx, desc.font_id, s + line_start, line_len, 0u, 0u,
                        base_px, desc.letter_spacing, desc.password, false, nullptr, nullptr, &line_w);
                }
                if (line_w > max_w) {
                    max_w = line_w;
                }
            } else {
                const bool caret_in_line = (c_byte >= line_start && c_byte <= line_end);
                const uint32_t rel = caret_in_line ? (c_byte - line_start) : 0u;
                bool caret_found = false;
                for_each_wrapped_subline(ctx, desc.font_id, s + line_start, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                    [&](const WrappedSubline& sub) noexcept {
                        if (!first_visual) {
                            pen_y += line_adv;
                        }
                        first_visual = false;
                        if (sub.width_px > max_w) {
                            max_w = sub.width_px;
                        }
                        if (caret_in_line && !caret_found) {
                            const bool is_last = (sub.end >= line_len);
                            if (rel < sub.end || (rel == sub.end && (is_last || wrap_affinity))) {
                                caret_found = true;
                                cy = pen_y;
                                measure_line_segment_x(
                                    ctx, desc.font_id, s + line_start + sub.start, sub.end - sub.start,
                                    (rel > sub.start) ? (rel - sub.start) : 0u, 0u,
                                    base_px, desc.letter_spacing, desc.password, false, &cx, nullptr, nullptr, 4u, affinity);
                            }
                        }
                        return true;
                    });
            }
            if (line_end >= len) {
                break;
            }
            line_start = line_end + 1u;
        }
    }

    if (out_total_w) *out_total_w = max_w;
    if (out_total_h) *out_total_h = pen_y + line_h;
    if (out_comp_x) *out_comp_x = cx;
    if (out_comp_y) *out_comp_y = cy;
    if (out_comp_w) *out_comp_w = cw;
    if (out_caret_x) *out_caret_x = cx + caret_dx;
    if (out_caret_y) *out_caret_y = cy;
}

Vec2 update_text_scroll_and_ime(
    Context* ctx,
    WidgetState* ws,
    const TextInputDesc& desc,
    const TextInnerGeom& geom,
    Str committed,
    uint32_t cursor_byte,
    bool is_focused,
    bool composing,
    float* out_scroll_x,
    float* out_scroll_y) noexcept
{
    WidgetCold* c = ensure_widget_cold(ws);
    const float wrap_w = text_input_wrap_width(desc, geom);
    const bool wrap_aff = (c && wrap_w > 0.0f) ? c->edit_wrap_affinity : false;
    float total_w = 0.0f;
    float total_h = 0.0f;
    float comp_x = 0.0f;
    float comp_y = 0.0f;
    float comp_w = 0.0f;
    float caret_x = 0.0f;
    float caret_y = 0.0f;
    measure_text_content_and_ime(
        ctx, desc, committed, cursor_byte, composing,
        &total_w, &total_h, &comp_x, &comp_y, &comp_w, &caret_x, &caret_y, wrap_w, wrap_aff,
        c ? c->edit_affinity : CaretAffinity::Automatic);

    const float view_w = geom.clip_logical.w;
    const float view_h = geom.clip_logical.h;
    float sx = c ? c->edit_scroll_x : 0.0f;
    float sy = c ? c->edit_scroll_y : 0.0f;

    if (wrap_w > 0.0f || view_w <= 0.0f) {
        sx = 0.0f;
    } else {
        const float max_sx = (total_w + 6.0f > view_w) ? (total_w + 6.0f - view_w) : 0.0f;
        if (is_focused && (!c || c->edit_reveal_caret)) {
            if (caret_x + 4.0f > sx + view_w) {
                sx = (caret_x + 4.0f) - view_w;
            }
            if (caret_x - 4.0f < sx) {
                sx = (caret_x > 4.0f) ? (caret_x - 4.0f) : 0.0f;
            }
        }
        sx = clamp_range(sx, 0.0f, max_sx);
    }

    if (desc.multiline && view_h > 0.0f) {
        const float max_sy = (total_h > view_h) ? (total_h - view_h) : 0.0f;
        if (is_focused && (!c || c->edit_reveal_caret)) {
            if (caret_y + geom.line_h > sy + view_h) {
                sy = (caret_y + geom.line_h) - view_h;
            }
            if (caret_y < sy) {
                sy = caret_y;
            }
        }
        sy = clamp_range(sy, 0.0f, max_sy);
        if(ws) {ws->viewport_dim.y=view_h;}
        if(c) {c->edit_max_scroll_y=max_sy;}
    } else {
        sy = 0.0f;
    }

    if (c) {
        c->edit_scroll_x = sx;
        c->edit_scroll_y = sy;
    }
    if (out_scroll_x) *out_scroll_x = sx;
    const float visual_sy = sy + (c ? c->scroll_overscroll.y : 0.0f);
    if (out_scroll_y) *out_scroll_y = visual_sy;

    if (ctx && is_focused && !desc.read_only) {
        const float win_scale = logical_to_window_scale(ctx);
        if (composing && comp_w > 0.0f) {
            ctx->active_ui->ime_cursor_logical = Rect{
                .x = geom.origin_x + comp_x - sx,
                .y = geom.origin_y + comp_y - visual_sy,
                .w = (comp_w > 2.0f) ? comp_w : 2.0f,
                .h = geom.line_h,
            };
            ctx->active_ui->ime_cursor_offset_win = static_cast<int32_t>(std::floor((caret_x - comp_x) * win_scale + 0.5f));
        } else {
            ctx->active_ui->ime_cursor_logical = Rect{
                .x = geom.origin_x + caret_x - sx,
                .y = geom.origin_y + caret_y - visual_sy,
                .w = 2.0f,
                .h = geom.line_h,
            };
            ctx->active_ui->ime_cursor_offset_win = 0;
        }
    }
    return {caret_x, caret_y};
}

void emit_utf8_glyph_run(
    Context* ctx,
    uint16_t font_id,
    const char* s,
    uint32_t len,
    float font_size_px,
    float letter_spacing,
    float ascender_px,
    float line_adv_logical,
    Color tint,
    float origin_x,
    float origin_y,
    float scroll_x,
    float scroll_y,
    const ClipEntry& clip_px,
    float dpi,
    bool multiline,
    bool mask_bullets,
    float* io_pen_x,
    float* io_pen_y,
    uint32_t tab_width,
    std::span<const TextInputHighlight> highlights,
    uint32_t byte_base) noexcept
{
    if (!ctx || !ctx->atlas.font_valid || !s || len == 0u || !io_pen_x || !io_pen_y) {
        return;
    }
    const uint16_t primary_slot = resolve_font_slot_idx(&ctx->atlas, font_id);
    if (primary_slot == kInvalidFont) {
        return;
    }
    const float primary_space_adv_em = ctx->atlas.slots[primary_slot].space_advance_em;
    const float primary_bullet_adv_em = ctx->atlas.slots[primary_slot].bullet_advance_em;
    const uint32_t primary_bullet_glyph_id = ctx->atlas.slots[primary_slot].bullet_glyph_id;
    const float base_px = (font_size_px > 0.0f) ? font_size_px : 13.0f;
    const float phys_px = base_px * dpi;

    const auto cluster_color = [&](uint32_t lo, uint32_t hi) noexcept {
        const auto colors=ctx->input_typography.colors;
        if (!highlights.empty() && !colors.empty()) {
            const auto* h=input_run_at_or_after(colors,lo);
            return h && hi>h->byte_offset?h->text_color:tint;
        }
        Color color = tint;
        for (const TextInputHighlight& h : highlights)
            if (h.text_color.a && lo < h.byte_offset + h.byte_length && hi > h.byte_offset)
                color = h.text_color;
        return color;
    };
    if (mask_bullets) {
        const float bullet_adv_logical = primary_bullet_adv_em * base_px + letter_spacing;
        const char* p = s;
        const char* end = s + len;
        while (p < end) {
            const char* start = p;
            const uint32_t cp = next_utf8_codepoint(p, end);
            if (cp == '\n') {
                if (multiline) {
                    *io_pen_x = 0.0f;
                    *io_pen_y += line_adv_logical;
                }
                continue;
            }
            const float pen_x_px = (origin_x + *io_pen_x - scroll_x) * dpi;
            const float base_y_px = (origin_y + *io_pen_y - scroll_y) * dpi + ascender_px;
            emit_slug_glyph_quad(
                ctx, primary_slot, primary_bullet_glyph_id, phys_px, pen_x_px, base_y_px, 0.0f, 0.0f, clip_px,
                cluster_color(byte_base + static_cast<uint32_t>(start - s), byte_base + static_cast<uint32_t>(p - s)));
            *io_pen_x += bullet_adv_logical;
        }
        return;
    }

    uint32_t pos = 0u;
    while (pos < len) {
        const char ch = s[pos];
        if (ch == '\n') {
            if (multiline) {
                *io_pen_x = 0.0f;
                *io_pen_y += line_adv_logical;
            }
            ++pos;
            continue;
        }
        if (ch == '\t') {
            *io_pen_x += static_cast<float>(tab_width) * primary_space_adv_em * base_px + letter_spacing;
            ++pos;
            continue;
        }
        uint32_t run_end = pos;
        while (run_end < len && s[run_end] != '\t' && s[run_end] != '\n') {
            ++run_end;
        }
        const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, primary_slot, s + pos, run_end - pos);
        for (const ShapedGlyph& g : glyphs) {
            const float pen_x_px = (origin_x + *io_pen_x - scroll_x) * dpi;
            const uint32_t byte=byte_base+pos+g.cluster;
            const auto* run=highlights.empty()?nullptr:input_style_at_or_after(ctx->input_typography,byte);
            const uint16_t style=run && byte>=run->byte_offset ? run->style : 0;
            const float size=phys_px*input_style_scale(style);
            const float base_y_px=(origin_y+*io_pen_y-scroll_y)*dpi+ascender_px*ctx->input_typography.scale;
            const Color ink=cluster_color(byte,byte_base+pos+g.cluster_end);
            const float adv=g.x_advance_1px*base_px+letter_spacing;
            if ((style & InputObject) && adv>0.f) {
                // An object occupies one editable cluster. Use the same advance
                // for its outline, pointer hits, wrapping and keyboard selection.
                const float w=adv*dpi, pad=size*.24f;
                const Rect box{pen_x_px+pad,base_y_px-size*.75f,w-2*pad,size*.72f};
                push_prim(ctx,Prim::make_rect(box,clip_px.rect,{},Corners::all(2.f*dpi),ink,dpi));
                const auto bar=[&](float x,float y,float width,float height) {
                    push_prim(ctx,Prim::make_rect({box.x+x,box.y+y,width,height},clip_px.rect,ink));
                };
                bar(0,box.h*.34f,box.w,dpi);
                bar(box.w*.4f,0,dpi,box.h);
                *io_pen_x+=adv;
                continue;
            }
            emit_slug_glyph_quad(ctx,g.font_slot,g.glyph_id,size,pen_x_px,base_y_px,
                                 g.x_offset_em,g.y_offset_em,clip_px,ink);
            if ((style & (InputBold|InputHeading|InputTitle)) && !ctx->atlas.slots[g.font_slot].strong &&
                !ctx->atlas.slots[g.font_slot].has_color_emoji) {
                emit_slug_glyph_quad(ctx,g.font_slot,g.glyph_id,size,pen_x_px+std::fmax(.5f,size*.036f),base_y_px,
                                     g.x_offset_em,g.y_offset_em,clip_px,ink);
            }
            if ((style & (InputUnderline|InputStrike)) && adv>0.f) {
                const auto rule=[&](float dy) {
                    const Rect rect{pen_x_px,std::floor(base_y_px+dy),adv*dpi+.1f,std::fmax(1.f,size*.064f)};
                    push_prim(ctx,Prim::make_rect(rect,clip_px.rect,ink));
                };
                if (style & InputUnderline) rule(size*.105f);
                if (style & InputStrike) rule(-size*.31f);
            }
            *io_pen_x+=adv;
        }
        pos = run_end;
    }
}

void emit_selection_bands(
    Context* ctx,
    uint16_t font_id,
    const char* seg,
    uint32_t seg_len,
    uint32_t sel_a,
    uint32_t sel_b,
    float base_px,
    float letter_spacing,
    bool mask_bullets,
    bool spacing_between_glyphs_only,
    uint32_t tab_width,
    float origin_x,
    float y_px,
    float h_px,
    float scroll_x,
    float dpi,
    const Rect& clip_rect,
    Color color,
    float radius_px,
    float nl_extra_logical) noexcept
{
    if (sel_b <= sel_a && nl_extra_logical <= 0.0f) return;
    const auto emit_band = [&](float left, float right) noexcept {
        if (right <= left) return;
        const Rect sel_px = {
            (origin_x + left - scroll_x) * dpi,
            y_px,
            (right - left) * dpi,
            h_px,
        };
        push_prim(ctx, Prim::make_rect(sel_px, clip_rect, color, Corners::all(radius_px), {}, 0.0f, 1.0f, 0.0f));
    };
    struct SelBandState {
        const decltype(emit_band)& emit;
        const char* text;
        uint32_t first;
        uint32_t last;
        float left = 0.0f;
        float right = 0.0f;
    };
    SelBandState st{ emit_band, seg ? seg : "", sel_a, sel_b };
    float total_w = 0.0f;
    if (seg && seg_len > 0u) {
        measure_line_segment_x(
            ctx, font_id, seg, seg_len, 0u, 0u,
            base_px, letter_spacing, mask_bullets, spacing_between_glyphs_only,
            nullptr, nullptr, &total_w, tab_width, CaretAffinity::Automatic,
            (sel_b > sel_a)
                ? +[](void* data, uint32_t a, uint32_t b, float pen, float advance, bool rtl) noexcept {
                      auto& visual = *static_cast<SelBandState*>(data);
                      if (visual.first >= b || visual.last <= a || advance <= 0.0f) return;
                      float left = pen;
                      float right = pen + advance;
                      if (visual.first > a || visual.last < b) {
                          const uint32_t cps = count_utf8_cps(visual.text + a, b - a);
                          const float count = static_cast<float>(cps > 0u ? cps : 1u);
                          const float f0 = static_cast<float>(count_utf8_cps(visual.text + a, std::max(visual.first, a) - a)) / count;
                          const float f1 = static_cast<float>(count_utf8_cps(visual.text + a, std::min(visual.last, b) - a)) / count;
                          left = pen + advance * (rtl ? 1.0f - f1 : f0);
                          right = pen + advance * (rtl ? 1.0f - f0 : f1);
                      }
                      if (left > visual.right + 0.001f || visual.left == visual.right) {
                          visual.emit(visual.left, visual.right);
                          visual.left = left;
                      }
                      visual.right = right;
                  }
                : nullptr,
            &st);
    }
    if (nl_extra_logical > 0.0f) {
        if (st.left < st.right && std::fabs(st.right - total_w) <= 0.01f) {
            st.right = total_w + nl_extra_logical;
        } else {
            emit_band(st.left, st.right);
            st.left = total_w;
            st.right = total_w + nl_extra_logical;
        }
    }
    emit_band(st.left, st.right);
}

void emit_text_input_command(
    Context* ctx,
    const TextInputExtra* ti,
    Rect bounds_logical,
    Rect box_px,
    const ClipEntry& outer_clip,
    float dpi) noexcept
{
    if (!ctx || !ti) {
        return;
    }
    const TextInputDesc& desc = ti->desc;
    const auto previous_typography=ctx->input_typography;
    ctx->input_typography=ti->typography;
    WidgetState* ws = (desc.id != 0u) ? state_map_find(&ctx->active_ui->states, desc.id) : nullptr;
    const Rect box_logical = bounds_logical;
    if (ws) {
        ws->last_box_logical = box_logical;
    }

    const TextInnerGeom geom = compute_text_inner_geom(ctx, box_logical, desc);
    const Corners rad_px = scale_corners(desc.radius, dpi);
    const bool is_focused = ti->is_focused;
    const bool composing = is_focused && !desc.read_only && !desc.password && ctx->active_ui->ime_owner == desc.id && ctx->active_ui->ime_preedit.count > 0u;

    if (is_focused && desc.focus_border_color.a > 0u && desc.focus_border_width > 0.0f && desc.focus_glow_blur > 0.0f) {
        const Color glow_col = Color::rgba8(desc.focus_border_color.r, desc.focus_border_color.g, desc.focus_border_color.b, 80u);
        const float glow_blur_px = desc.focus_glow_blur * dpi;
        push_prim(
            ctx,
            continuous_prim(Prim::make_shadow(box_px, outer_clip.rect, glow_col, rad_px, glow_blur_px, outer_clip.radius), desc.continuous_corners));
    }

    const Color resting_border = (ti->hover_t > 0.001f && desc.hover_border_color.a > 0u)
        ? Color::lerp_oklab(desc.border_color, desc.hover_border_color, ti->hover_t)
        : desc.border_color;
    const Color border_col = is_focused ? desc.focus_border_color : resting_border;
    const float border_w = (is_focused ? desc.focus_border_width : desc.border_width) * dpi;
    if (desc.background.a > 0u || (border_w > 0.0f && border_col.a > 0u)) {
        push_prim(
            ctx,
            continuous_prim(Prim::make_rect(box_px, outer_clip.rect, desc.background, rad_px, border_col, border_w, 1.0f, outer_clip.radius), desc.continuous_corners));
    }

    if (desc.leading_icon_id != kInvalidIcon && is_icon_loaded(ctx, desc.leading_icon_id)) {
        const float icon_sz = std::fmax(12.0f, std::fmin((desc.font_size_px > 0.0f ? desc.font_size_px : 14.0f), 18.0f));
        const float icon_x = box_logical.x + ti->leading_icon_pad_left;
        const float icon_y = desc.multiline
            ? (box_logical.y + desc.padding.top + std::fmax(0.0f, (geom.line_h - icon_sz) * 0.5f))
            : (box_logical.y + (box_logical.h - icon_sz) * 0.5f);
        emit_vector_icon_quad(
            ctx,
            desc.leading_icon_id,
            Rect{ icon_x * dpi, icon_y * dpi, icon_sz * dpi, icon_sz * dpi },
            desc.leading_icon_color,
            outer_clip);
    }

    const float wrap_w = text_input_wrap_width(desc, geom);
    WidgetCold* c = ensure_widget_cold(ws);
    if (c) {
        if (desc.multiline && desc.word_wrap && wrap_w > 0.0f) {
            if (c->edit_wrap_width != wrap_w) {
                c->edit_wrap_width = wrap_w;
                request_redraw(ctx);
            }
        } else {
            c->edit_wrap_width = 0.0f;
            c->edit_wrap_affinity = false;
        }
    }

    float scroll_x = 0.0f;
    float scroll_y = 0.0f;
    const Vec2 measured_caret = update_text_scroll_and_ime(
        ctx, ws, desc, geom, ti->committed_text, ti->cursor_byte, is_focused, composing, &scroll_x, &scroll_y);

    const Rect inner_px = {
        geom.clip_logical.x * dpi,
        geom.clip_logical.y * dpi,
        geom.clip_logical.w * dpi,
        geom.clip_logical.h * dpi,
    };
    const ClipEntry inner_clip = {
        .rect = rect_intersect(outer_clip.rect, layer_rect(ctx,inner_px)),
        .radius = 0.0f,
    };

    const float base_px = geom.font_px;
    const float phys_px = base_px * dpi;
    const uint16_t slot_idx = ctx->atlas.font_valid ? resolve_font_slot_idx(&ctx->atlas, desc.font_id) : kInvalidFont;
    const float ascender_px = (slot_idx != kInvalidFont)
        ? (ctx->atlas.slots[slot_idx].ascent_em * phys_px)
        : (phys_px * 0.8f);

    const auto underline_preedit = [&](uint32_t begin, uint32_t end, float x, float bottom) {
        const auto& ui = *ctx->active_ui;
        const auto runs = ime_clauses(ctx);
        auto it = std::lower_bound(runs.begin(), runs.end(), begin,
            [](const ImeClause& clause, uint32_t pos) { return clause.byte_end <= pos; });
        for (; it != runs.end() && it->byte_start < end; ++it) {
            const uint32_t lo = std::max(it->byte_start, begin), hi = std::min(it->byte_end, end);
            float left = 0.0f, right = 0.0f;
            measure_line_segment_x(ctx, desc.font_id, ui.ime_preedit.data + begin, end - begin,
                lo - begin, hi - begin, base_px, desc.letter_spacing, false, false, &left, &right, nullptr);
            const float thick = it->style == ImeClauseStyle::Target ? 2.5f : 1.0f;
            const float gap = hi == it->byte_end && hi < ui.ime_preedit.count ? 1.0f : 0.0f;
            const float width = std::fabs(right - left) - gap;
            if (width > 0) push_prim(ctx, Prim::make_rect({(x + std::min(left, right)) * dpi,
                (bottom - thick) * dpi, width * dpi, thick * dpi}, inner_clip.rect, desc.composition_color));
        }
    };

    const char* s = ti->committed_text.chars ? ti->committed_text.chars : "";
    const uint32_t len = ti->committed_text.length;
    const uint32_t c_byte = utf8_clamp_boundary(s, len, ti->cursor_byte);
    const uint32_t a_byte = utf8_clamp_boundary(s, len, ti->sel_anchor_byte);
    const uint32_t sel_min = (c_byte < a_byte) ? c_byte : a_byte;
    const uint32_t sel_max = (c_byte < a_byte) ? a_byte : c_byte;

    const auto highlights = desc.highlights;
    // Editor runs are disjoint; preserve paint order for arbitrary overlays.
    if (!desc.password && !highlights.empty()) {
        uint32_t last=0;
        bool sorted=true;
        size_t count=0;
        for (const auto& h:highlights) if (h.text_color.a && h.byte_length) {
            if (last>h.byte_offset) {sorted=false;break;}
            last=h.byte_offset+h.byte_length;
            ++count;
        }
        if (sorted && count) {
            auto* colors=ctx->frame_arena.alloc_uninit<TextInputHighlight>(count);
            if (colors) {
                size_t i=0;
                for (const auto& h:highlights) if (h.text_color.a && h.byte_length) colors[i++]=h;
                ctx->input_typography.colors={colors,count};
            }
        }
    }
    const auto emit_highlights = [&](uint32_t start, uint32_t end, float x, float y) noexcept {
        if (y + geom.line_h < scroll_y || y > scroll_y + geom.clip_logical.h) return;
        for (const TextInputHighlight& h : highlights) {
            if (h.marker && h.byte_offset==start && (start==0 || s[start-1]=='\n')) {
                const float marker_y=(geom.origin_y+y-scroll_y)*dpi;
                const float middle=marker_y+geom.line_h*dpi*.5f;
                const float right=(geom.origin_x-7.f)*dpi;
                const float size=std::fmax(3.f,phys_px*.3f);
                const Color color=h.text_color.a?h.text_color:desc.text_color;
                const Rect gutter=rect_intersect(outer_clip.rect,layer_rect(ctx,box_px));
                if (h.marker==-1) {
                    push_prim(ctx,Prim::make_rect({right-size,middle-size*.5f,size,size},gutter,color,Corners::all(size*.5f)));
                } else if (h.marker==-2) {
                    push_prim(ctx,Prim::make_rect({right-size,marker_y,2.5f*dpi,geom.line_h*dpi},gutter,color,Corners::all(dpi)));
                } else {
                    char num[24]{};
                    const int n=h.marker>0?std::snprintf(num,sizeof(num),"%d.",h.marker):
                        std::snprintf(num,sizeof(num),"%s",h.marker==-4?"\xe2\x98\x91":"\xe2\x98\x90");
                    float mx=0.f,my=y,w=0.f;
                    measure_line_segment_x(ctx,desc.font_id,num,uint32_t(n),0,0,base_px,0,false,false,nullptr,nullptr,&w);
                    emit_utf8_glyph_run(ctx,desc.font_id,num,uint32_t(n),base_px,0,ascender_px,geom.line_adv,color,
                        geom.origin_x-7.f-w,geom.origin_y,0,scroll_y,{.rect=gutter},dpi,false,false,&mx,&my);
                }
            }
            if (h.style & InputRemoteCaret) {
                const uint32_t at=h.byte_offset;
                if (at>=start && (at<end || (at==end && (end==len || s[end]=='\n')))) {
                    float cx=0;
                    measure_line_segment_x(ctx,desc.font_id,s+start,end-start,at-start,0u,
                        base_px,desc.letter_spacing,false,false,&cx,nullptr,nullptr);
                    const Rect bar{(geom.origin_x+x+cx-scroll_x)*dpi,(geom.origin_y+y-scroll_y)*dpi,
                                   std::fmax(1.5f,dpi*1.6f),geom.line_h*dpi};
                    push_prim(ctx,Prim::make_rect(bar,inner_clip.rect,h.border_color.a?h.border_color:desc.caret_color));
                }
                continue;
            }
            const uint32_t lo = std::max(start, h.byte_offset);
            const uint32_t hi = std::min(end, h.byte_offset + h.byte_length);
            if (lo >= hi || !(h.background.a || h.border_color.a)) continue;
            const auto pill = [&](float left, float right) noexcept {
                if (right <= left) return;
                const Rect bounds{(geom.origin_x + x + left - scroll_x) * dpi,
                                  (geom.origin_y + y - scroll_y) * dpi, (right - left) * dpi, geom.line_h * dpi};
                push_prim(ctx, Prim::make_rect(bounds, inner_clip.rect, h.background,
                    Corners::all(std::fmin(h.radius_px * dpi, std::fmin(bounds.w, bounds.h) * 0.5f)),
                    h.border_color, h.border_color.a ? dpi : 0.0f));
            };
            struct HighlightRun {
                const decltype(pill)& emit;
                const char* text;
                uint32_t first, last;
                float left = 0.0f, right = 0.0f;
            };
            HighlightRun run{pill, s + start, lo - start, hi - start};
            measure_line_segment_x(ctx, desc.font_id, run.text, end - start, 0u, 0u,
                base_px, desc.letter_spacing, desc.password, false, nullptr, nullptr, nullptr, 4u, CaretAffinity::Automatic,
                [](void* data, uint32_t a, uint32_t b, float pen, float advance, bool rtl) noexcept {
                    auto& visual = *static_cast<HighlightRun*>(data);
                    if (visual.first >= b || visual.last <= a || advance <= 0.0f) return;
                    float left = pen, right = pen + advance;
                    if (visual.first > a || visual.last < b) {
                        const float count = static_cast<float>(count_utf8_cps(visual.text + a, b - a));
                        const float f0 = static_cast<float>(count_utf8_cps(visual.text + a, std::max(visual.first, a) - a)) / count;
                        const float f1 = static_cast<float>(count_utf8_cps(visual.text + a, std::min(visual.last, b) - a)) / count;
                        left = pen + advance * (rtl ? 1.0f - f1 : f0);
                        right = pen + advance * (rtl ? 1.0f - f0 : f1);
                    }
                    if (left > visual.right + 0.001f || visual.left == visual.right) {
                        visual.emit(visual.left, visual.right);
                        visual.left = left;
                    }
                    visual.right = right;
                }, &run);
            pill(run.left, run.right);
        }
    };
    if (len==0u && !highlights.empty()) emit_highlights(0,0,0,0);
    const bool draw_selection = !composing && sel_max > sel_min && desc.selection_color.a > 0u;
    if (len && (draw_selection || (!composing && !highlights.empty()))) {
        const Color sel_col = is_focused
            ? desc.selection_color
            : Color::rgba8(desc.selection_color.r, desc.selection_color.g, desc.selection_color.b, static_cast<uint8_t>(desc.selection_color.a * 45u / 100u));
        uint32_t pos = 0u;
        float line_y = 0.0f;
        while (pos <= len) {
            uint32_t ls = 0u;
            uint32_t le = 0u;
            if (desc.multiline) {
                line_bounds_at(s, len, pos, &ls, &le);
            } else {
                ls = 0u;
                le = len;
            }
            const uint32_t line_len = le - ls;
            if (wrap_w <= 0.0f) {
                const uint32_t hs = (sel_min > ls) ? sel_min : ls;
                const uint32_t he = (sel_max < le) ? sel_max : le;
                const bool spans_nl = desc.multiline && sel_max > le && sel_min <= le;
                if (!composing && !highlights.empty()) emit_highlights(ls, le, 0.0f, line_y);
                if (draw_selection && line_y+geom.line_h>=scroll_y && (he > hs || spans_nl)) {
                    emit_selection_bands(
                        ctx, desc.font_id, s + ls, line_len, hs - ls, (he > ls) ? (he - ls) : 0u,
                        base_px, desc.letter_spacing, desc.password, false, 4u,
                        geom.origin_x, (geom.origin_y + line_y - scroll_y - 1.0f) * dpi,
                        (geom.line_h + 2.0f) * dpi, scroll_x, dpi,
                        inner_clip.rect, sel_col, 2.0f * dpi, spans_nl ? 6.0f : 0.0f);
                }
                line_y += geom.line_adv;
            } else {
                for_each_wrapped_subline(ctx, desc.font_id, s + ls, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                    [&](const WrappedSubline& sub) noexcept {
                        const uint32_t sub_abs_s = ls + sub.start;
                        const uint32_t sub_abs_e = ls + sub.end;
                        const uint32_t hs = (sel_min > sub_abs_s) ? sel_min : sub_abs_s;
                        const uint32_t he = (sel_max < sub_abs_e) ? sel_max : sub_abs_e;
                        const bool is_last = (sub.end >= line_len);
                        const bool spans_nl = is_last && desc.multiline && sel_max > le && sel_min <= le;
                        if (!composing && !highlights.empty()) emit_highlights(sub_abs_s, sub_abs_e, 0.0f, line_y);
                        if (draw_selection && line_y+geom.line_h>=scroll_y && (he > hs || spans_nl)) {
                            emit_selection_bands(
                                ctx, desc.font_id, s + sub_abs_s, sub.end - sub.start,
                                hs - sub_abs_s, (he > sub_abs_s) ? (he - sub_abs_s) : 0u,
                                base_px, desc.letter_spacing, desc.password, false, 4u,
                                geom.origin_x, (geom.origin_y + line_y - scroll_y - 1.0f) * dpi,
                                (geom.line_h + 2.0f) * dpi, scroll_x, dpi,
                                inner_clip.rect, sel_col, 2.0f * dpi, spans_nl ? 6.0f : 0.0f);
                        }
                        line_y += geom.line_adv;
                        return true;
                    });
            }
            if (!desc.multiline || le >= len || line_y>scroll_y+geom.clip_logical.h) {
                break;
            }
            pos = le + 1u;
        }
    }

    // 2. Emit placeholder or committed text + inline IME preedit composition
    float caret_vx = measured_caret.x;
    float caret_vy = measured_caret.y;
    if (len == 0u && !composing) {
        if (desc.placeholder.chars && desc.placeholder.length > 0u) {
            if (wrap_w <= 0.0f) {
                float px = 0.0f;
                float py = 0.0f;
                emit_utf8_glyph_run(
                    ctx, desc.font_id, desc.placeholder.chars, desc.placeholder.length,
                    base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                    desc.placeholder_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                    inner_clip, dpi, desc.multiline, false, &px, &py);
            } else {
                uint32_t pos = 0u;
                float py = 0.0f;
                while (pos <= desc.placeholder.length) {
                    uint32_t ls = 0u;
                    uint32_t le = 0u;
                    line_bounds_at(desc.placeholder.chars, desc.placeholder.length, pos, &ls, &le);
                    for_each_wrapped_subline(ctx, desc.font_id, desc.placeholder.chars + ls, le - ls, base_px, desc.letter_spacing, false, 4u, wrap_w,
                        [&](const WrappedSubline& sub) noexcept {
                            float px = 0.0f;
                            float sub_py = py;
                            emit_utf8_glyph_run(
                                ctx, desc.font_id, desc.placeholder.chars + ls + sub.start, sub.end - sub.start,
                                base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                                desc.placeholder_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                                inner_clip, dpi, false, false, &px, &sub_py);
                            py += geom.line_adv;
                            return true;
                        });
                    if (le >= desc.placeholder.length) {
                        break;
                    }
                    pos = le + 1u;
                }
            }
        }
    } else if (composing && wrap_w > 0.0f && desc.multiline) {
        const uint32_t comp_len = ctx->active_ui->ime_preedit.count;
        const uint32_t comp_cbyte = utf8_clamp_boundary(ctx->active_ui->ime_preedit.data, comp_len, ctx->active_ui->ime_comp_cursor_byte);
        uint32_t cl_end = comp_cbyte + ctx->active_ui->ime_comp_sel_len_byte;
        if (cl_end > comp_len) {
            cl_end = comp_len;
        }
        uint32_t pos = 0u;
        float py = 0.0f;
        bool caret_set = false;
        while (pos <= len) {
            uint32_t ls = 0u;
            uint32_t le = 0u;
            line_bounds_at(s, len, pos, &ls, &le);
            const uint32_t line_len = le - ls;
            if (c_byte >= ls && c_byte <= le) {
                const uint32_t rel_c = c_byte - ls;
                const size_t sp_mark = ctx->frame_arena.mark();
                char* spliced = ctx->frame_arena.alloc_uninit<char>(line_len + comp_len + 1u);
                if (spliced) {
                    if (rel_c > 0u) {
                        std::memcpy(spliced, s + ls, rel_c);
                    }
                    std::memcpy(spliced + rel_c, ctx->active_ui->ime_preedit.data, comp_len);
                    if (line_len > rel_c) {
                        std::memcpy(spliced + rel_c + comp_len, s + ls + rel_c, line_len - rel_c);
                    }
                    const uint32_t spliced_len = line_len + comp_len;
                    input_splice(ctx,{spliced,spliced_len},ls,c_byte,comp_len);
                    const uint32_t comp_end_off = rel_c + comp_len;
                    const uint32_t cl_a = rel_c + comp_cbyte;
                    const uint32_t cl_b = rel_c + cl_end;
                    const uint32_t caret_spliced = rel_c + comp_cbyte;

                    for_each_wrapped_subline(ctx, desc.font_id, spliced, spliced_len, base_px, desc.letter_spacing, false, 4u, wrap_w,
                        [&](const WrappedSubline& sub) noexcept {
                            float px = 0.0f;
                            float sub_py = py;
                            if (sub.start < rel_c && sub.start < sub.end) {
                                const uint32_t p_end = (sub.end < rel_c) ? sub.end : rel_c;
                                if (!highlights.empty()) emit_highlights(ls + sub.start, ls + p_end, px, py);
                                emit_utf8_glyph_run(
                                    ctx, desc.font_id, spliced + sub.start, p_end - sub.start,
                                    base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                                    desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                                    inner_clip, dpi, false, false, &px, &sub_py, 4u, highlights, ls + sub.start);
                            }
                            const uint32_t cs = (sub.start > rel_c) ? sub.start : rel_c;
                            const uint32_t ce = (sub.end < comp_end_off) ? sub.end : comp_end_off;
                            if (ce > cs) {
                                const float comp_sx = px;
                                const uint32_t hs = (cl_a > cs) ? cl_a : cs;
                                const uint32_t he = (cl_b < ce) ? cl_b : ce;
                                if (he > hs) {
                                    float c0 = 0.0f;
                                    float c1 = 0.0f;
                                    measure_line_segment_x(
                                        ctx, desc.font_id, spliced + cs, ce - cs, hs - cs, he - cs,
                                        base_px, desc.letter_spacing, false, false, &c0, &c1, nullptr);
                                    const float cl_l = (c0 < c1) ? c0 : c1;
                                    const float cl_w = (c0 < c1) ? (c1 - c0) : (c0 - c1);
                                    if (cl_w > 0.0f) {
                                        const Rect clause_bg = {
                                            (geom.origin_x + comp_sx + cl_l - scroll_x) * dpi,
                                            (geom.origin_y + py - scroll_y - 1.0f) * dpi,
                                            cl_w * dpi,
                                            (geom.line_h + 2.0f) * dpi,
                                        };
                                        const Color clause_col = Color::rgba8(
                                            desc.composition_color.r, desc.composition_color.g, desc.composition_color.b, 48u);
                                        push_prim(ctx, Prim::make_rect(clause_bg, inner_clip.rect, clause_col, Corners::all(2.0f * dpi)));
                                    }
                                }
                                sub_py = py;
                                emit_utf8_glyph_run(
                                    ctx, desc.font_id, spliced + cs, ce - cs,
                                    base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                                    desc.composition_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                                    inner_clip, dpi, false, false, &px, &sub_py);
                                underline_preedit(cs - rel_c, ce - rel_c,
                                    geom.origin_x + comp_sx - scroll_x, geom.origin_y + py + geom.line_h - scroll_y + 2.0f);
                            }
                            if (!caret_set && (caret_spliced < sub.end || (caret_spliced == sub.end && (sub.end >= spliced_len || comp_len == 0u)))) {
                                caret_set = true;
                                caret_vy = py;
                                measure_line_segment_x(
                                    ctx, desc.font_id, spliced + sub.start, sub.end - sub.start,
                                    (caret_spliced > sub.start) ? (caret_spliced - sub.start) : 0u, 0u,
                                    base_px, desc.letter_spacing, false, false, &caret_vx, nullptr, nullptr);
                            }
                            if (sub.end > comp_end_off) {
                                const uint32_t ss = (sub.start > comp_end_off) ? sub.start : comp_end_off;
                                if (sub.end > ss) {
                                    sub_py = py;
                                    if (!highlights.empty()) emit_highlights(ls + ss - comp_len, ls + sub.end - comp_len, px, py);
                                    emit_utf8_glyph_run(
                                        ctx, desc.font_id, spliced + ss, sub.end - ss,
                                        base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                                        desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                                        inner_clip, dpi, false, false, &px, &sub_py, 4u, highlights, ls + ss - comp_len);
                                }
                            }
                            py += geom.line_adv;
                            return true;
                        });
                }
                ctx->input_typography.splice={};
                ctx->frame_arena.rewind(sp_mark);
            } else {
                for_each_wrapped_subline(ctx, desc.font_id, s + ls, line_len, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                    [&](const WrappedSubline& sub) noexcept {
                        float px = 0.0f;
                        float sub_py = py;
                        if (!highlights.empty()) emit_highlights(ls + sub.start, ls + sub.end, px, py);
                        emit_utf8_glyph_run(
                            ctx, desc.font_id, s + ls + sub.start, sub.end - sub.start,
                            base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                            desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                            inner_clip, dpi, false, desc.password, &px, &sub_py, 4u, highlights, ls + sub.start);
                        py += geom.line_adv;
                        return true;
                    });
            }
            if (le >= len) {
                break;
            }
            pos = le + 1u;
        }
    } else if (composing) {
        const auto emit_committed_highlights = [&](uint32_t start, uint32_t end, float x, float y) noexcept {
            if (highlights.empty()) return;
            while (start < end) {
                uint32_t stop = end;
                if (desc.multiline) {
                    const void* nl = std::memchr(s + start, '\n', end - start);
                    if (nl) stop = static_cast<uint32_t>(static_cast<const char*>(nl) - s);
                }
                emit_highlights(start, stop, x, y);
                if (stop == end) break;
                start = stop + 1u;
                x = 0.0f;
                y += geom.line_adv;
            }
        };
        emit_committed_highlights(0, c_byte, 0, 0);
        float pen_x = 0.0f;
        float pen_y = 0.0f;
        emit_utf8_glyph_run(
            ctx, desc.font_id, s, c_byte, base_px, desc.letter_spacing, ascender_px, geom.line_adv,
            desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
            inner_clip, dpi, desc.multiline, desc.password, &pen_x, &pen_y, 4u, highlights);

        const float comp_start_x = pen_x;
        const float comp_start_y = pen_y;
        float comp_w = 0.0f;
        float caret_dx = 0.0f;
        float clause_end_dx = 0.0f;
        uint32_t cl_end = ctx->active_ui->ime_comp_cursor_byte + ctx->active_ui->ime_comp_sel_len_byte;
        if (cl_end > ctx->active_ui->ime_preedit.count) {
            cl_end = ctx->active_ui->ime_preedit.count;
        }
        measure_line_segment_x(
            ctx, desc.font_id, ctx->active_ui->ime_preedit.data, ctx->active_ui->ime_preedit.count,
            ctx->active_ui->ime_comp_cursor_byte, cl_end,
            base_px, desc.letter_spacing, false, false,
            &caret_dx, &clause_end_dx, &comp_w);
        caret_vx = comp_start_x + caret_dx;
        caret_vy = comp_start_y;

        if (ctx->active_ui->ime_comp_sel_len_byte > 0u) {
            const float cl_left = (caret_dx < clause_end_dx) ? caret_dx : clause_end_dx;
            const float cl_w = (caret_dx < clause_end_dx) ? (clause_end_dx - caret_dx) : (caret_dx - clause_end_dx);
            if (cl_w > 0.0f) {
                const Rect clause_bg = {
                    (geom.origin_x + comp_start_x + cl_left - scroll_x) * dpi,
                    (geom.origin_y + comp_start_y - scroll_y - 1.0f) * dpi,
                    cl_w * dpi,
                    (geom.line_h + 2.0f) * dpi,
                };
                const Color clause_col = Color::rgba8(
                    desc.composition_color.r, desc.composition_color.g, desc.composition_color.b, 48u);
                push_prim(ctx, Prim::make_rect(clause_bg, inner_clip.rect, clause_col, Corners::all(2.0f * dpi)));
            }
        }

        emit_utf8_glyph_run(
            ctx, desc.font_id, ctx->active_ui->ime_preedit.data, ctx->active_ui->ime_preedit.count, base_px, desc.letter_spacing, ascender_px, geom.line_adv,
            desc.composition_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
            inner_clip, dpi, false, false, &pen_x, &pen_y);

        underline_preedit(0, ctx->active_ui->ime_preedit.count, geom.origin_x + comp_start_x - scroll_x,
            geom.origin_y + comp_start_y + geom.line_h - scroll_y + 2.0f);

        if (c_byte < len) {
            emit_committed_highlights(c_byte, len, pen_x, pen_y);
            emit_utf8_glyph_run(
                ctx, desc.font_id, s + c_byte, len - c_byte, base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                inner_clip, dpi, desc.multiline, desc.password, &pen_x, &pen_y, 4u, highlights, c_byte);
        }
    } else if (wrap_w <= 0.0f) {
        float pen_x = 0.0f;
        float pen_y = 0.0f;
        emit_utf8_glyph_run(
            ctx, desc.font_id, s, len, base_px, desc.letter_spacing, ascender_px, geom.line_adv,
            desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
            inner_clip, dpi, desc.multiline, desc.password, &pen_x, &pen_y, 4u, highlights);
    } else {
        uint32_t pos = 0u;
        float py = 0.0f;
        while (pos <= len) {
            uint32_t ls = 0u;
            uint32_t le = 0u;
            line_bounds_at(s, len, pos, &ls, &le);
            for_each_wrapped_subline(ctx, desc.font_id, s + ls, le - ls, base_px, desc.letter_spacing, desc.password, 4u, wrap_w,
                [&](const WrappedSubline& sub) noexcept {
                    if (py>scroll_y+geom.clip_logical.h || py+geom.line_h<scroll_y) {py+=geom.line_adv;return true;}
                    float px = 0.0f;
                    float sub_py = py;
                    emit_utf8_glyph_run(
                        ctx, desc.font_id, s + ls + sub.start, sub.end - sub.start,
                        base_px, desc.letter_spacing, ascender_px, geom.line_adv,
                        desc.text_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
                        inner_clip, dpi, false, desc.password, &px, &sub_py, 4u, highlights, ls + sub.start);
                    py += geom.line_adv;
                    return true;
                });
            if (le >= len || py>scroll_y+geom.clip_logical.h) {
                break;
            }
            pos = le + 1u;
        }
    }

    // 2b. Emit inline predictive ghost text after caret (never mutates caller buffer)
    if (!composing && is_focused && !desc.read_only && !desc.password &&
        desc.ghost_text.chars && desc.ghost_text.length > 0u &&
        c_byte == len && c_byte == a_byte && desc.ghost_color.a > 0u)
    {
        float gpx = caret_vx;
        float gpy = caret_vy;
        emit_utf8_glyph_run(
            ctx, desc.font_id, desc.ghost_text.chars, desc.ghost_text.length,
            base_px, desc.letter_spacing, ascender_px, geom.line_adv,
            desc.ghost_color, geom.origin_x, geom.origin_y, scroll_x, scroll_y,
            inner_clip, dpi, desc.multiline, false, &gpx, &gpy);
    }

    if (desc.multiline && ws) {
        const ScrollbarGeom sb = compute_vscrollbar_geom(ws, ctx->effective_layout_direction == LayoutDirection::Rtl);
        if (sb.visible) {
            const Theme& thm = active_theme(ctx);
            emit_scrollbar_overlay(
                ctx, desc.id, sb, false, outer_clip,
                thm.scrollbar_track, thm.scrollbar_thumb,
                thm.scrollbar_thumb_hover, thm.scrollbar_thumb_drag, dpi);
        }
    }
    // 3. Emit SDF caret
    if (is_focused && ctx->active_ui->caret_blink_on && desc.caret_color.a > 0u) {
        const float cw_px = (2.0f * dpi > 1.5f) ? (2.0f * dpi) : 1.5f;
        const Rect caret_px = {
            std::floor((geom.origin_x + caret_vx - scroll_x) * dpi + 0.5f),
            (geom.origin_y + caret_vy - scroll_y - 1.0f) * dpi,
            cw_px,
            (geom.line_h + 2.0f) * dpi,
        };
        push_prim(ctx, Prim::make_rect(caret_px, inner_clip.rect, desc.caret_color, Corners::all(0.5f * cw_px)));
    }
    ctx->input_typography=previous_typography;
}

WidgetState* find_topmost_user_element(
    Context* ctx,
    std::span<const uint32_t> over,
    uint32_t hovered_span_id) noexcept
{
    if (hovered_span_id != 0u) {
        if (WidgetState* sws = state_map_find(&ctx->active_ui->states, hovered_span_id)) {
            if (sws->is_user_element) {
                return sws;
            }
        }
    }
    for (int32_t i = static_cast<int32_t>(over.size()) - 1; i >= 0; --i) {
        WidgetState* ws = state_map_find(&ctx->active_ui->states, over[static_cast<size_t>(i)]);
        if (ws && ws->is_user_element) {
            return ws;
        }
    }
    return nullptr;
}

bool is_single_nonbreak_utf8_codepoint(Str ins) noexcept {
    if (!ins.chars || ins.length == 0u || ins.length > 4u) {
        return false;
    }
    const char* p = ins.chars;
    const char* end = ins.chars + ins.length;
    const uint32_t cp = next_utf8_codepoint(p, end);
    if (p != end) {
        return false;
    }
    return cp != ' ' && cp != '\n' && cp != '\t';
}

void undo_reset_slot(TextUndoSlot* slot) noexcept {
    slot->head = 0u;
    slot->count = 0u;
    slot->cur = 0u;
    slot->write_pos = 0u;
    slot->bytes_used = 0u;
    slot->last_coalesce_sec = -10.0f;
    slot->last_op_group = 0u;
}

TextUndoSlot* undo_acquire_slot(Context* ctx, uint32_t widget_id, uint32_t frame_index) noexcept {
    auto& ui = *ctx->active_ui;
    TextUndoSlot* lru = nullptr;
    for (uint32_t i = 0; i < ui.undo_cap; ++i) {
        auto* slot = &ui.undo_pool[i];
        if (slot->widget_id == widget_id) { slot->last_used_frame = frame_index; return slot; }
        if (!slot->widget_id) { lru = slot; break; }
        if (!lru || slot->last_used_frame < lru->last_used_frame) lru = slot;
    }
    if ((!lru || lru->widget_id) && ui.undo_cap < 512u) {
        const uint32_t cap = ui.undo_cap ? ui.undo_cap * 2u : 16u;
        void* p = std::realloc(ui.undo_pool, size_t(cap) * sizeof(TextUndoSlot));
        if (!p) return nullptr;
        ui.undo_pool = static_cast<TextUndoSlot*>(p);
        for (uint32_t i = ui.undo_cap; i < cap; ++i) ui.undo_pool[i] = {};
        lru = &ui.undo_pool[ui.undo_cap]; ui.undo_cap = cap;
    }
    if (!lru->entries) {
        lru->entries = static_cast<TextUndoRecord*>(std::calloc(32u, sizeof(TextUndoRecord)));
        if (!lru->entries) return nullptr;
        lru->entries_cap = 32u;
    }
    if (!lru->bytes) {
        lru->bytes = static_cast<char*>(std::calloc(8192u, 1));
        if (!lru->bytes) return nullptr;
        lru->bytes_cap = 8192u;
    }
    lru->widget_id = widget_id;
    lru->last_used_frame = frame_index;
    undo_reset_slot(lru);
    return lru;
}

void undo_pop_tail(TextUndoSlot* slot) noexcept {
    const uint32_t tail_idx = (slot->head + slot->count - 1u) % slot->entries_cap;
    const TextUndoRecord& tail = slot->entries[tail_idx];
    slot->write_pos = tail.offset;
    slot->bytes_used = slot->bytes_used - tail.length;
    --slot->count;
}

void undo_push_snapshot(
    TextUndoSlot* slot,
    const char* buf,
    uint32_t len,
    uint32_t cursor,
    uint32_t anchor,
    float elapsed_sec,
    uint8_t op_group) noexcept
{
    if (len > 262144u) {
        undo_reset_slot(slot);
        return;
    }
    while (slot->count > 0u && slot->count > slot->cur + 1u) {
        undo_pop_tail(slot);
    }
    const float dt = elapsed_sec - slot->last_coalesce_sec;
    if (op_group != 0u && op_group == slot->last_op_group &&
        slot->count >= 2u && dt > 0.0f && dt <= 0.30f)
    {
        const TextUndoRecord& prev = slot->entries[(slot->head + slot->count - 1u) % slot->entries_cap];
        const bool continuous =
            (op_group == 1u && prev.cursor == prev.anchor && cursor == anchor &&
             len > prev.length && cursor == prev.cursor + (len - prev.length)) ||
            (op_group == 2u && prev.cursor == prev.anchor && cursor == anchor &&
             len < prev.length && cursor + (prev.length - len) == prev.cursor) ||
            (op_group == 3u && prev.cursor == prev.anchor && cursor == anchor &&
             len < prev.length && cursor == prev.cursor);
        if (continuous) {
            undo_pop_tail(slot);
        }
    }
    if (slot->count == slot->entries_cap && slot->entries_cap < 512u) {
        const uint32_t cap = slot->entries_cap * 2u;
        auto* entries = static_cast<TextUndoRecord*>(std::calloc(cap, sizeof(TextUndoRecord)));
        if (entries) {
            for (uint32_t i=0;i<slot->count;++i) entries[i]=slot->entries[(slot->head+i)%slot->entries_cap];
            std::free(slot->entries); slot->entries=entries; slot->entries_cap=cap; slot->head=0;
        }
    }
    if (slot->bytes_used + len > slot->bytes_cap && slot->bytes_cap < 262144u) {
        uint32_t cap=slot->bytes_cap; while(cap<slot->bytes_used+len && cap<262144u)cap*=2u;
        auto* bytes=static_cast<char*>(std::calloc(cap,1));
        if(bytes) {
            uint32_t write=0;
            for(uint32_t i=0;i<slot->count;++i) {
                auto& r=slot->entries[(slot->head+i)%slot->entries_cap];
                const uint32_t first=r.length < slot->bytes_cap-r.offset ? r.length : slot->bytes_cap-r.offset;
                std::memcpy(bytes+write,slot->bytes+r.offset,first);
                if(first<r.length)std::memcpy(bytes+write+first,slot->bytes,r.length-first);
                r.offset=write;write+=r.length;
            }
            std::free(slot->bytes);slot->bytes=bytes;slot->bytes_cap=cap;slot->write_pos=write%cap;
        }
    }
    if (len > slot->bytes_cap) { undo_reset_slot(slot); return; }
    while (slot->count > 0u &&
           (slot->count >= slot->entries_cap || uint32_t(slot->bytes_used) + len > slot->bytes_cap))
    {
        const TextUndoRecord& oldest = slot->entries[slot->head];
        slot->bytes_used = slot->bytes_used - oldest.length;
        slot->head = (slot->head + 1u) % slot->entries_cap;
        --slot->count;
    }
    if (slot->count == 0u) {
        slot->head = 0u;
        slot->write_pos = 0u;
        slot->bytes_used = 0u;
    }
    const uint32_t hash = (len > 0u && buf) ? fnv1a_32_step(2166136261u, buf, len) : 2166136261u;
    const uint32_t start_off = slot->write_pos;
    if (len > 0u && buf) {
        const uint32_t first = slot->bytes_cap - start_off;
        if (len <= first) {
            std::memcpy(slot->bytes + start_off, buf, len);
        } else {
            std::memcpy(slot->bytes + start_off, buf, first);
            std::memcpy(slot->bytes, buf + first, len - first);
        }
    }
    const uint32_t ins_idx = (slot->head + slot->count) % slot->entries_cap;
    slot->entries[ins_idx] = TextUndoRecord{
        .offset = start_off,
        .length = len,
        .cursor = cursor,
        .anchor = anchor,
        .hash = hash,
    };
    slot->write_pos = (start_off + len) % slot->bytes_cap;
    slot->bytes_used = slot->bytes_used + len;
    slot->cur = slot->count;
    ++slot->count;
    slot->last_coalesce_sec = elapsed_sec;
    slot->last_op_group = op_group;
}

bool undo_restore(
    TextUndoSlot* slot,
    uint32_t target_cur,
    char* buf,
    uint32_t cap,
    uint32_t* io_len,
    uint32_t* io_cursor,
    uint32_t* io_anchor) noexcept
{
    if (!slot || !buf || cap == 0u || target_cur >= slot->count) {
        return false;
    }
    const TextUndoRecord& rec = slot->entries[(slot->head + target_cur) % slot->entries_cap];
    const uint32_t first_bytes = rec.length < slot->bytes_cap - rec.offset ? rec.length : slot->bytes_cap - rec.offset;
    uint32_t hash = fnv1a_32_step(2166136261u, slot->bytes + rec.offset, first_bytes);
    if (first_bytes < rec.length) hash = fnv1a_32_step(hash, slot->bytes, rec.length - first_bytes);
    if (hash != rec.hash) return false;
    const uint32_t max_copy = cap - 1u;
    const uint32_t to_copy = (rec.length <= max_copy) ? rec.length : max_copy;
    if (to_copy > 0u) {
        const uint32_t first = slot->bytes_cap - rec.offset;
        if (to_copy <= first) {
            std::memcpy(buf, slot->bytes + rec.offset, to_copy);
        } else {
            std::memcpy(buf, slot->bytes + rec.offset, first);
            std::memcpy(buf + first, slot->bytes, to_copy - first);
        }
    }
    uint32_t clamped_len = to_copy;
    if (clamped_len > 0u && to_copy < rec.length) {
        const uint32_t lead = utf8_prev_boundary(buf, to_copy, to_copy);
        const uint8_t lb = static_cast<uint8_t>(buf[lead]);
        const uint32_t cp_bytes = (lb < 0x80u) ? 1u
            : ((lb & 0xE0u) == 0xC0u) ? 2u
            : ((lb & 0xF0u) == 0xE0u) ? 3u
            : (((lb & 0xF8u) == 0xF0u) ? 4u : 1u);
        if (lead + cp_bytes > to_copy) {
            clamped_len = lead;
        }
    }
    buf[clamped_len] = '\0';
    *io_len = clamped_len;
    *io_cursor = utf8_clamp_boundary(buf, clamped_len, rec.cursor);
    *io_anchor = utf8_clamp_boundary(buf, clamped_len, rec.anchor);
    slot->cur = target_cur;
    slot->last_op_group = 0u;
    return true;
}

bool line_has_rtl_chars(const char* line, uint32_t line_len) noexcept {
    if (!line || line_len == 0u) return false;
    bool any_non_ascii = false;
    for (uint32_t i = 0u; i < line_len; ++i) {
        if (static_cast<uint8_t>(line[i]) >= 0xC0u) { any_non_ascii = true; break; }
    }
    if (!any_non_ascii) return false;
    const char* p = line;
    const char* end = line + line_len;
    while (p < end) {
        const uint32_t cp = next_utf8_codepoint(p, end);
        const uint8_t cls = bidi_class(cp);
        if (cls == BiR || cls == BiAL || cls == BiRLE || cls == BiRLO || cls == BiRLI || cls == BiFSI) {
            return true;
        }
    }
    return false;
}

BidiVisualStep bidi_visual_step_line(
    Context* ctx,
    const char* line,
    uint32_t line_len,
    uint32_t col_byte,
    bool move_right,
    bool word_mod,
    CaretAffinity affinity) noexcept
{
    const LayoutDirection fallback_dir = ctx ? ctx->effective_layout_direction : LayoutDirection::Ltr;
    if (!line || line_len == 0u) return {0u, false, fallback_dir == LayoutDirection::Rtl};
    if (col_byte > line_len) col_byte = line_len;
    const auto logical_step = [&](bool rtl) noexcept -> BidiVisualStep {
        if (move_right != rtl) {
            if (col_byte >= line_len) return {line_len, false, rtl};
            return {word_mod ? utf8_word_right(line, line_len, col_byte) : utf8_next_grapheme(line, line_len, col_byte), true, rtl};
        }
        if (col_byte == 0u) return {0u, false, rtl};
        return {word_mod ? utf8_word_left(line, line_len, col_byte) : utf8_prev_grapheme(line, line_len, col_byte), true, rtl};
    };
    if (fallback_dir != LayoutDirection::Rtl && !line_has_rtl_chars(line, line_len)) return logical_step(false);

    const size_t mark = ctx->frame_arena.mark();
    const auto fallback = [&]() noexcept {
        ctx->frame_arena.rewind(mark);
        return logical_step(line_is_base_rtl(line, line_len, fallback_dir));
    };
    struct VisualGrapheme {
        uint32_t first, end;
        uint8_t level;
    };
    uint32_t* ends = ctx->frame_arena.alloc<uint32_t>(line_len);
    if (!ends) return fallback();
    uint32_t count = 0u;
    for (uint32_t p = 0u; p < line_len; p = ends[p]) {
        ends[p] = grapheme_end_from_start({line, line_len}, p);
        ++count;
    }
    auto* graphemes = ctx->frame_arena.alloc_uninit<VisualGrapheme>(count);
    if (!graphemes) return fallback();
    uint32_t n = 0u;
    bool base_rtl = false;
    for (uint32_t start = 0u; start < line_len;) {
        uint32_t end = start;
        while (end < line_len && line[end] != '\t') ++end;
        if (end > start) {
            const size_t run_mark = ctx->frame_arena.mark();
            BidiRun* runs = nullptr;
            uint32_t nr = 0u;
            uint8_t base = 0u;
            if (!bidi_resolve_visual_runs(ctx, line + start, end - start, &runs, &nr, &base)) return fallback();
            if (start == 0u && end == line_len) base_rtl = (base & 1u) != 0u;
            for (const BidiRun& run : std::span(runs, nr)) {
                const uint32_t first = n;
                for (uint32_t p = start + run.first; p < start + run.end; ++p) {
                    if (ends[p]) graphemes[n++] = {p, ends[p], run.level};
                }
                if (run.level & 1u) std::reverse(graphemes + first, graphemes + n);
            }
            ctx->frame_arena.rewind(run_mark);
        }
        if (end < line_len) graphemes[n++] = {end, end + 1u, 0u};
        start = end + 1u;
    }

    const uint32_t col = utf8_grapheme_start_at(line, line_len, col_byte);
    uint32_t edge = 0u;
    uint8_t level = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        const auto& g = graphemes[i];
        if (col != g.first && col != g.end) continue;
        const bool at_end = col == g.end;
        const bool preferred = affinity == (at_end ? CaretAffinity::Upstream : CaretAffinity::Downstream);
        if (!preferred && g.level < level) continue;
        edge = i + (at_end != ((g.level & 1u) != 0u));
        if (preferred) break;
        level = g.level;
    }
    BidiVisualStep result{col_byte, false, base_rtl, affinity};
    uint8_t word_class = 0u;
    while (move_right ? edge < n : edge > 0u) {
        const auto& g = graphemes[move_right ? edge : edge - 1u];
        if (word_mod) {
            const uint8_t cls = utf8_char_class(utf8_decode_at(line, line_len, g.first));
            if (word_class && word_class != cls) break;
            word_class = cls;
        }
        const bool forward = move_right != ((g.level & 1u) != 0u);
        result.col_byte = forward ? g.end : g.first;
        result.affinity = forward ? CaretAffinity::Upstream : CaretAffinity::Downstream;
        result.moved = true;
        if (!word_mod) break;
        edge = move_right ? edge + 1u : edge - 1u;
    }
    ctx->frame_arena.rewind(mark);
    return result;
}

void set_text_selection(uint32_t element_id, uint32_t anchor_byte, uint32_t cursor_byte) noexcept {
    Context* ctx = current_context();
    if (!ctx || element_id == 0u) {
        return;
    }
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, element_id);
    WidgetCold* c = ensure_widget_cold(ws);
    if (!c) {
        return;
    }
    c->edit_initialized = true;
    bool valid_backing = c->sel_text_ptr && (c->sel_text_static || c->sel_text_epoch == ctx->arena_epoch);
    if (!valid_backing && ctx->active_ui->frame_selectables.count > 0u) {
        const auto& fs = ctx->active_ui->frame_selectables;
        for (uint32_t i = fs.count; i > 0u; --i) {
            const FrameSelectableText& rec = fs.data[i - 1u];
            if (rec.id == element_id) {
                ws->is_user_element = true;
                ws->is_text_span = true;
                ws->is_selectable_text = true;
                ws->is_focusable = true;
                c->sel_text_ptr = rec.text_ptr;
                c->sel_text_len = rec.text_len;
                c->sel_text_epoch = ctx->arena_epoch;
                c->sel_text_static = rec.is_static;
                valid_backing = (rec.text_ptr != nullptr);
                break;
            }
        }
    }
    // Controlled inputs may be selected against the next committed value.
    // Clamp those byte offsets when the input next supplies its buffer.
    if (ws->is_text_input_writable) {
        if (anchor_byte>c->sel_text_len || cursor_byte>c->sel_text_len) valid_backing=false;
        c->edit_reveal_caret=true;
    }
    c->edit_sel_anchor = valid_backing ? utf8_clamp_boundary(c->sel_text_ptr,c->sel_text_len,anchor_byte) : anchor_byte;
    c->edit_cursor = valid_backing ? utf8_clamp_boundary(c->sel_text_ptr,c->sel_text_len,cursor_byte) : cursor_byte;
    if (valid_backing && c->edit_cursor == c->edit_sel_anchor)
        c->edit_cursor = c->edit_sel_anchor = utf8_grapheme_start_at(c->sel_text_ptr, c->sel_text_len, c->edit_cursor);
    c->edit_preferred_x = -1.0f;
    c->edit_affinity = CaretAffinity::Automatic;
    request_redraw(ctx);
}

bool has_text_selection(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx) return false;
    auto* ws = state_map_find(&ctx->active_ui->states,element_id ? element_id : ctx->active_ui->focus_id);
    const WidgetCold* c = ws ? ws->cold : nullptr;
    if (c && c->edit_text_buffer && c->sel_text_epoch == ctx->arena_epoch) {
        const uint32_t n=text_buffer_byte_length(c->edit_text_buffer);
        return (c->edit_cursor<n?c->edit_cursor:n) != (c->edit_sel_anchor<n?c->edit_sel_anchor:n);
    }
    if (!c || !c->sel_text_ptr || (!c->sel_text_static && c->sel_text_epoch != ctx->arena_epoch)) return false;
    return utf8_clamp_boundary(c->sel_text_ptr,c->sel_text_len,c->edit_cursor) != utf8_clamp_boundary(c->sel_text_ptr,c->sel_text_len,c->edit_sel_anchor);
}
Str selected_text(uint32_t element_id, Arena* arena) noexcept {
    Context* ctx = current_context();
    if (!ctx || !has_text_selection(element_id)) return {};
    auto* ws = state_map_find(&ctx->active_ui->states,element_id ? element_id : ctx->active_ui->focus_id);
    const WidgetCold* cold = ws ? ws->cold : nullptr;
    if (!cold) return {};
    if(cold->edit_text_buffer && cold->sel_text_epoch == ctx->arena_epoch) {
        const uint32_t nbytes=text_buffer_byte_length(cold->edit_text_buffer);
        const uint32_t c=cold->edit_cursor<nbytes?cold->edit_cursor:nbytes,a=cold->edit_sel_anchor<nbytes?cold->edit_sel_anchor:nbytes;
        const uint32_t lo=c<a?c:a,hi=c>a?c:a;
        Arena* scratch=arena?arena:&ctx->frame_arena;
        char* p=scratch->alloc<char>(size_t(hi-lo)+1);if(!p)return {};
        const uint32_t n=text_buffer_copy_range(cold->edit_text_buffer,lo,hi,p,hi-lo);p[n]=0;return {p,n};
    }
    const uint32_t a = utf8_clamp_boundary(cold->sel_text_ptr,cold->sel_text_len,cold->edit_sel_anchor);
    const uint32_t b = utf8_clamp_boundary(cold->sel_text_ptr,cold->sel_text_len,cold->edit_cursor);
    const uint32_t lo = a < b ? a : b, hi = a > b ? a : b;
    return (arena ? arena : &ctx->frame_arena)->push_str(cold->sel_text_ptr+lo,hi-lo);
}
void clear_text_selection(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx) return;
    if (auto* ws = state_map_find(&ctx->active_ui->states,element_id ? element_id : ctx->active_ui->focus_id); ws && ws->cold) {
        ws->cold->edit_sel_anchor = ws->cold->edit_cursor; request_redraw(ctx);
    }
}

uint32_t ime_byte_from_utf16(Str text, uint32_t units) noexcept {
    uint32_t byte = 0;
    while (byte < text.length && units) {
        const uint32_t next = utf8_next_boundary(text.chars, text.length, byte);
        const uint32_t width = next - byte == 4u ? 2u : 1u;
        if (units < width) break;
        units -= width;
        byte = next;
    }
    return byte;
}

uint32_t ime_utf16_from_byte(Str text, uint32_t byte) noexcept {
    const uint32_t end = utf8_clamp_boundary(text.chars, text.length, byte);
    uint32_t units = 0;
    for (uint32_t i = 0; i < end;) {
        const uint32_t next = utf8_next_boundary(text.chars, text.length, i);
        units += next - i == 4u ? 2u : 1u;
        i = next;
    }
    return units;
}

char* ime_document_storage(WindowUiState& ui, uint32_t owner, uint32_t origin, uint32_t end,
                           uint32_t anchor, uint32_t cursor) noexcept {
    auto& d = ui.ime_document;
    d.length = end - origin;
    if (d.length >= sizeof(d.local) && (d.length == UINT32_MAX || !d.overflow.reserve(d.length + 1u))) {
        d.owner = 0;
        return nullptr;
    }
    d.owner = owner;
    d.editor_identity = 0;
    d.origin = origin;
    d.selection_start = std::min(anchor, cursor) - origin;
    d.selection_end = std::max(anchor, cursor) - origin;
    d.bytes()[d.length] = 0;
    return d.bytes();
}

ImeSurroundingText ime_document_view(const WindowUiState& ui) noexcept {
    const auto& d = ui.ime_document;
    if (!d.owner || d.owner != ui.focus_id || d.owner != ui.ime_focused_id ||
        ui.ime_properties.kind == TextInputKind::Password) return {};
    return {{d.bytes(), d.length}, d.origin, d.selection_start, d.selection_end};
}

bool ime_reselect(WindowUiState& ui, uint32_t lo, uint32_t hi) noexcept {
    const auto d = ime_document_view(ui);
    if (!d.text.chars || hi < lo || hi > d.text.length ||
        utf8_clamp_boundary(d.text.chars, d.text.length, lo) != lo ||
        utf8_clamp_boundary(d.text.chars, d.text.length, hi) != hi) return false;
    WidgetState* ws = state_map_find(&ui.states, ui.focus_id);
    if (!ws || !ws->cold) return false;
    ws->cold->edit_sel_anchor = d.document_byte_start + lo;
    ws->cold->edit_cursor = d.document_byte_start + hi;
    ui.ime_document.selection_start = lo;
    ui.ime_document.selection_end = hi;
    return true;
}

void begin_ime_native_capture(WindowUiState& ui) noexcept {
    auto& n = ui.ime_native;
    auto& h = ui.ime_history;
    if (!SDL_HasEvent(SDL_EVENT_TEXT_EDITING)) h.clear();
    else if (n.owner && n.clauses.count && n.end_ns) {
        if (h.first && h.first >= h.events.count / 2u) {
            const auto rec = h.events.data[h.first];
            const uint32_t t = rec.text_offset, c = rec.clause_offset;
            std::memmove(h.text.data, h.text.data + t, h.text.count - t);
            std::memmove(h.clauses.data, h.clauses.data + c, (h.clauses.count - c) * sizeof(ImeClause));
            h.text.count -= t; h.clauses.count -= c;
            h.events.count -= h.first;
            std::memmove(h.events.data, h.events.data + h.first, h.events.count * sizeof(ImeNativeRecord));
            for (uint32_t i = 0; i < h.events.count; ++i) {
                h.events.data[i].text_offset -= t;
                h.events.data[i].clause_offset -= c;
            }
            h.first = 0;
        }
        const uint32_t t = h.text.count, c = h.clauses.count;
        if (n.utf8.count <= UINT32_MAX - t && n.clauses.count <= UINT32_MAX - c &&
            h.text.reserve(t + n.utf8.count) && h.clauses.reserve(c + n.clauses.count) &&
            h.events.push({n.begin_ns, n.end_ns, n.owner, t, n.utf8.count, c, n.clauses.count})) {
            std::memcpy(h.text.data + t, n.utf8.data, n.utf8.count);
            std::memcpy(h.clauses.data + c, n.clauses.data, n.clauses.count * sizeof(ImeClause));
            h.text.count += n.utf8.count;
            h.clauses.count += n.clauses.count;
        }
    }
    n.owner = 0;
    n.clauses.clear();
}

static bool use_native_ime_runs(WindowUiState& ui, uint32_t owner, Str text,
                                 std::span<const ImeClause> clauses) noexcept {
    if (!owner || owner != ui.ime_owner || owner != ui.focus_id || clauses.empty() ||
        text.length != ui.ime_preedit.count || std::memcmp(text.chars, ui.ime_preedit.data, text.length)) return false;
    const auto count = static_cast<uint32_t>(clauses.size());
    if (!ui.ime_runs.reserve(count, 4)) return false;
    std::memcpy(ui.ime_runs.data, clauses.data(), clauses.size_bytes());
    ui.ime_runs.count = count;
    return true;
}

void accept_ime_native(WindowUiState& ui, uint64_t stamp) noexcept {
    ui.ime_runs.clear();
    auto& h = ui.ime_history;
    bool used = false;
    while (stamp && h.first < h.events.count && stamp >= h.events.data[h.first].begin_ns) {
        const auto& rec = h.events.data[h.first++];
        if (stamp <= rec.end_ns && use_native_ime_runs(ui, rec.owner,
                {h.text.data + rec.text_offset, rec.text_len}, {h.clauses.data + rec.clause_offset, rec.clause_count})) {
            used = true; break;
        }
    }
    if (h.first == h.events.count) h.clear();
    if (used) return;
    auto& n = ui.ime_native;
    if (stamp && stamp >= n.begin_ns && stamp <= n.end_ns &&
        use_native_ime_runs(ui, n.owner, {n.utf8.data, n.utf8.count}, {n.clauses.data, n.clauses.count})) {
        n.owner = 0;
        return;
    }
    const uint32_t start = ui.ime_comp_cursor_byte, end = start + ui.ime_comp_sel_len_byte;
    if (!ui.ime_runs.reserve(3, 4)) return;
    if (!ui.ime_comp_sel_len_byte) {
        ui.ime_runs.push({0, ui.ime_preedit.count, ImeClauseStyle::Input});
    } else {
        if (start) ui.ime_runs.push({0, start, ImeClauseStyle::Input});
        ui.ime_runs.push({start, end, ImeClauseStyle::Target});
        if (end < ui.ime_preedit.count) ui.ime_runs.push({end, ui.ime_preedit.count, ImeClauseStyle::Input});
    }
}

void refresh_ime_attributes(WindowUiState& ui) noexcept {
    const auto& n = ui.ime_native;
    if (ui.ime_preedit.count && use_native_ime_runs(ui, n.owner, {n.utf8.data, n.utf8.count}, {n.clauses.data, n.clauses.count}))
        ui.redraw_budget = std::max(ui.redraw_budget, 2u);
}

std::span<const ImeClause> ime_clauses(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    if (!ctx || !ctx->active_ui) return {};
    const auto& ui = *ctx->active_ui;
    if (!ui.ime_owner || ui.ime_owner != ui.focus_id || ui.ime_properties.kind == TextInputKind::Password) return {};
    return {ui.ime_runs.data, ui.ime_runs.count};
}

ImeSurroundingText ime_surrounding_text(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx && ctx->active_ui ? ime_document_view(*ctx->active_ui) : ImeSurroundingText{};
}

Rect ime_cursor_rect(const Context* ctx_arg) noexcept {
    const Context* ctx = ctx_arg ? ctx_arg : current_context();
    return ctx ? ctx->active_ui->ime_cursor_logical : Rect{};
}

void request_text_input(uint32_t element_id, Rect ime_cursor_rect) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || element_id == 0u || ctx->active_ui->focus_id != element_id) {
        return;
    }
    ctx->active_ui->ime_focused_id = element_id;
    ctx->active_ui->ime_properties = {};
    const bool valid_rect = std::isfinite(ime_cursor_rect.x) && std::isfinite(ime_cursor_rect.y) &&
                            std::isfinite(ime_cursor_rect.w) && std::isfinite(ime_cursor_rect.h) &&
                            ime_cursor_rect.w > 0.0f && ime_cursor_rect.h > 0.0f;
    ctx->active_ui->ime_cursor_logical = valid_rect ? ime_cursor_rect : Rect{};
    ctx->active_ui->ime_cursor_offset_win = 0;
}

Str typed_text(uint32_t element_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame || ctx->active_ui->frame_text_utf8_len == 0u) {
        return {};
    }
    if (element_id != 0u && ctx->active_ui->focus_id != element_id) {
        return {};
    }
    return ctx->frame_arena.push_str(ctx->active_ui->frame_text_utf8, ctx->active_ui->frame_text_utf8_len);
}

TextInputMenuResult text_input_menu(const TextInputDesc& d, uint32_t length, bool selection, bool can_undo, bool can_redo) noexcept {
    if (!d.context_menu || !d.id) return {};
    const Context* ctx = current_context();
    const uint32_t popup=id_index(d.id,0xED1700u);
    if (right_clicked(d.id)) { request_focus(d.id);open_popup(popup); }
    if (!is_popup_open(popup)) return {};
    TextInputMenuResult result = {};
    const float viewport_h = ctx->active_ui->layout->viewport.y;
    const float max_height = viewport_h - 2.0f * layout_viewport_inset_y(viewport_h);
    const bool enter = key_pressed(SDLK_RETURN);
    const bool keypad_enter = key_pressed(SDLK_KP_ENTER);
    if (begin_popup({.id=popup,.trigger_id=d.id,.height=Sizing::fit(0.0f, max_height)})) {
#if defined(__APPLE__)
        constexpr Str kUndoKey = str_lit("\xE2\x8C\x98" "Z");
        constexpr Str kRedoKey = str_lit("\xE2\x87\xA7\xE2\x8C\x98" "Z");
        constexpr Str kCutKey = str_lit("\xE2\x8C\x98" "X");
        constexpr Str kCopyKey = str_lit("\xE2\x8C\x98" "C");
        constexpr Str kPasteKey = str_lit("\xE2\x8C\x98" "V");
        constexpr Str kSelectAllKey = str_lit("\xE2\x8C\x98" "A");
#else
        constexpr Str kUndoKey = str_lit("Ctrl+Z");
        constexpr Str kRedoKey = str_lit("Ctrl+Y");
        constexpr Str kCutKey = str_lit("Ctrl+X");
        constexpr Str kCopyKey = str_lit("Ctrl+C");
        constexpr Str kPasteKey = str_lit("Ctrl+V");
        constexpr Str kSelectAllKey = str_lit("Ctrl+A");
#endif
        const Str undo_lbl = ctx ? resolve_ui_string(ctx->ui_strings.undo, str_lit("Undo")) : str_lit("Undo");
        const Str redo_lbl = ctx ? resolve_ui_string(ctx->ui_strings.redo, str_lit("Redo")) : str_lit("Redo");
        const Str cut_lbl = ctx ? resolve_ui_string(ctx->ui_strings.cut, str_lit("Cut")) : str_lit("Cut");
        const Str copy_lbl = ctx ? resolve_ui_string(ctx->ui_strings.copy, str_lit("Copy")) : str_lit("Copy");
        const Str paste_lbl = ctx ? resolve_ui_string(ctx->ui_strings.paste, str_lit("Paste")) : str_lit("Paste");
        const Str select_all_lbl = ctx ? resolve_ui_string(ctx->ui_strings.select_all, str_lit("Select all")) : str_lit("Select all");
        if (menu_item({.id=id_index(popup,5),.label=undo_lbl,.shortcut_hint=kUndoKey,.disabled=d.read_only || d.password || !can_undo})) result.key=SDLK_Z;
        if (menu_item({.id=id_index(popup,6),.label=redo_lbl,.shortcut_hint=kRedoKey,.disabled=d.read_only || d.password || !can_redo,.separator_after=true})) result.key=SDLK_Y;
        if (menu_item({.id=id_index(popup,1),.label=cut_lbl,.shortcut_hint=kCutKey,.disabled=d.read_only || d.password || !selection})) result.key=SDLK_X;
        if (menu_item({.id=id_index(popup,2),.label=copy_lbl,.shortcut_hint=kCopyKey,.disabled=d.password || !selection})) result.key=SDLK_C;
        if (menu_item({.id=id_index(popup,3),.label=paste_lbl,.shortcut_hint=kPasteKey,.disabled=d.read_only})) result.key=SDLK_V;
        if (menu_item({.id=id_index(popup,4),.label=select_all_lbl,.shortcut_hint=kSelectAllKey,.disabled=length==0})) result.key=SDLK_A;
        end_popup();
        result.enter_consumed = (enter && !key_pressed(SDLK_RETURN)) ||
                                (keypad_enter && !key_pressed(SDLK_KP_ENTER));
    }
    if (result.key) request_focus(d.id);
    return result;
}

using ReadInputHighlight = TextInputHighlight (*)(const void*, size_t) noexcept;

static TextInputResult text_input_impl(const TextInputDesc& desc_in, const void* highlights,
    size_t highlight_count, ReadInputHighlight read_highlight) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) {
        return TextInputResult{};
    }
    const Theme& thm = active_theme(ctx);
    TextInputDesc desc = desc_in;
    if (desc.input_kind > TextInputKind::Password) desc.input_kind = TextInputKind::Text;
    if (desc.capitalization > TextCapitalization::Letters) desc.capitalization = TextCapitalization::None;
    desc.password = desc.password || desc.input_kind == TextInputKind::Password;
    desc.text_color = resolve_theme_color(desc.text_color, desc.disabled ? thm.text_disabled : thm.text_body);
    desc.placeholder_color = resolve_theme_color(desc.placeholder_color, desc.disabled ? thm.text_disabled : thm.text_muted);
    desc.ghost_color = resolve_theme_color(desc.ghost_color, thm.text_disabled);
    desc.selection_color = resolve_theme_color(desc.selection_color, thm.selection);
    desc.caret_color = resolve_theme_color(desc.caret_color, thm.accent);
    desc.composition_color = resolve_theme_color(desc.composition_color, thm.warning);
    desc.background = resolve_theme_color(desc.background, desc.disabled ? thm.surface_disabled : thm.bg_input);
    desc.border_color = resolve_theme_color(desc.border_color, thm.border_input);
    desc.focus_border_color = resolve_theme_color(desc.focus_border_color, thm.accent);
    desc.hover_border_color = resolve_theme_color(
        desc.hover_border_color,
        Color::lerp_oklab(desc.border_color, desc.focus_border_color, 0.35f));
    desc.leading_icon_color = resolve_theme_color(
        desc.leading_icon_color,
        desc.disabled ? thm.text_disabled : thm.text_muted);
    desc.focus_glow_blur = std::isfinite(desc.focus_glow_blur) ? std::fmax(0.0f, desc.focus_glow_blur) : 0.0f;
    desc.radius = resolve_theme_corners(desc.radius, Corners::all(thm.radius_input_px));

    WidgetState* ws = nullptr;
    WidgetCold* cold = nullptr;
    if (desc.id != 0u) {
        ws = state_map_get_or_insert(*ctx->active_ui, desc.id);
        cold = ensure_widget_cold(ws);
        if (ws) {
            ws->is_user_element = true;
            ws->is_focusable = !desc.disabled;
            ws->focus_scope = ctx->active_ui->modal_scope && focus_scope_contains(*ctx->active_ui, ctx->active_ui->modal_scope) ? ctx->active_ui->modal_scope : ctx->active_ui->focus_scope;
            ws->is_scroll_x = false;
            ws->is_scroll_y = false;
            if (cold) {
                cold->owner_canvas_id = (ctx->active_ui->canvas_depth > 0u)
                    ? ctx->active_ui->canvas_stack[ctx->active_ui->canvas_depth - 1u].id
                    : 0u;
            }
        }
        if (desc.disabled) {
            if (ctx->active_ui->focus_id == desc.id) {
                ctx->active_ui->focus_id = 0u;
                clear_ime_composition(ctx);
            }
        } else if (reserve_focus(ctx->active_ui)) {
            ctx->active_ui->focus_order[ctx->active_ui->focus_count++] = desc.id;
            if (ctx->active_ui->modal_needs_focus && focus_scope_contains(*ctx->active_ui, ctx->active_ui->modal_scope)) {
                ctx->active_ui->focus_id = desc.id;
                ctx->active_ui->modal_needs_focus = false;
                clear_ime_composition(ctx);
            }
        }
    }

    char* buf = desc.buffer;
    const uint32_t cap = desc.capacity;
    uint32_t len = 0u;
    const bool writable = (buf != nullptr && cap > 1u && !desc.read_only && !desc.disabled);
    if (ws) {
        ws->is_text_input_writable = writable;
        ws->is_multiline_input = desc.multiline;
        ws->suppress_popup_keys = desc.suppress_popup_keys;
        if (ws->suppress_popup_keys) track_widget_input_edges(*ctx->active_ui, *ws);
        if (cold) {
            cold->edit_text_buffer = nullptr;
            if (ws->pressed_this_frame || ctx->active_ui->frame_text_op_count || ctx->active_ui->ime_preedit.count) cold->edit_reveal_caret = true;
        }
    }
    if (buf && cap > 0u) {
        while (len < (desc.read_only ? cap : cap - 1u) && buf[len] != '\0') {
            ++len;
        }
        if (!desc.read_only) buf[len] = '\0';
    }

    uint32_t cursor = len;
    uint32_t anchor = len;
    if (cold) {
        if (!cold->edit_initialized) {
            cold->edit_initialized = true;
            cold->edit_cursor = len;
            cold->edit_sel_anchor = len;
            cold->edit_preferred_x = -1.0f;
        }
        cursor = utf8_clamp_boundary(buf, len, cold->edit_cursor);
        anchor = utf8_clamp_boundary(buf, len, cold->edit_sel_anchor);
        if (cursor == anchor) cursor = anchor = utf8_grapheme_start_at(buf, len, cursor);
    }

    TextUndoSlot* undo_slot = nullptr;
    if (writable && desc.id != 0u && !desc.delegate_edits) {
        undo_slot = undo_acquire_slot(ctx, desc.id, ctx->active_ui->frame_index);
        if (undo_slot && len <= 262144u) {
            const uint32_t cur_hash = (len > 0u) ? fnv1a_32_step(2166136261u, buf, len) : 2166136261u;
            if (undo_slot->count == 0u) {
                undo_push_snapshot(undo_slot, buf, len, cursor, anchor, ctx->active_ui->elapsed_seconds, 0u);
            } else {
                const TextUndoRecord& cur_rec = undo_slot->entries[(undo_slot->head + undo_slot->cur) % undo_slot->entries_cap];
                if (cur_rec.length != len || cur_rec.hash != cur_hash) {
                    if (cold) cold->edit_affinity = CaretAffinity::Automatic;
                    undo_reset_slot(undo_slot);
                    undo_push_snapshot(undo_slot, buf, len, cursor, anchor, ctx->active_ui->elapsed_seconds, 0u);
                }
            }
        } else if (undo_slot) {
            undo_reset_slot(undo_slot);
        }
    }

    const uint32_t clear_id=id_index(desc.id,0xED1701u);
    const bool show_clear=desc.clear_button && writable && len>0;
    const bool can_undo = writable && !desc.password && (desc.delegate_edits ? desc.can_undo :
        undo_slot && undo_slot->count > 0u && undo_slot->cur > 0u);
    const bool can_redo = writable && !desc.password && (desc.delegate_edits ? desc.can_redo :
        undo_slot && (undo_slot->cur + 1u) < undo_slot->count);
    const TextInputMenuResult menu = desc.disabled ? TextInputMenuResult{} : text_input_menu(desc,len,cursor!=anchor,can_undo,can_redo);
    uint32_t menu_key = menu.key;
    ws=desc.id ? state_map_find(&ctx->active_ui->states,desc.id) : nullptr;
    cold = ensure_widget_cold(ws);
    if (show_clear && (clicked(clear_id) || a11y_take(clear_id,A11yAction::Press))) { request_focus(desc.id);anchor=0;cursor=len;menu_key=SDLK_DELETE; }
    const auto previous_typography=ctx->input_typography;
    begin_input_typography(ctx,desc,{buf,len});
    if (ctx->input_typography.gutter) desc.padding.left+=std::fmax(28.f,desc.font_size_px*2.2f);
    const float orig_pad_left = desc.padding.left;
    const bool has_leading_icon = (desc.leading_icon_id != kInvalidIcon && is_icon_loaded(ctx, desc.leading_icon_id));
    if (has_leading_icon) {
        const float icon_sz = std::fmax(12.0f, std::fmin((desc.font_size_px > 0.0f ? desc.font_size_px : 14.0f), 18.0f));
        desc.padding.left += icon_sz + 8.0f;
    }
    if (show_clear) desc.padding.right += 24;
    bool is_focused = !desc.disabled && (desc.id != 0u && ctx->active_ui->focus_id == desc.id &&
        (!ctx->active_ui->modal_scope || focus_scope_contains(*ctx->active_ui, ctx->active_ui->modal_scope)));
    WindowUiState& ui = *ctx->active_ui;
    const bool touch = ui.pointer_state.kind == PointerKind::Touch;
    const bool touch_edit = is_focused && !desc.hide_touch_handles && (touch || is_touch_density(ctx));
    const bool is_hovered = !touch && !desc.disabled && desc.id != 0u && pointer_over_id(&ui, desc.id);
    if (!desc.disabled && (is_hovered || (desc.id != 0u && ctx->active_ui->active_id == desc.id))) {
        set_cursor(Cursor::IBeam);
    }
    if (ws) {
        if (desc.disabled || is_focused) {
            ws->hover_t = 0.0f;
            ws->hover_vel = 0.0f;
        } else {
            (void)sample_feedback(ctx, *ws, SpringSpec::snappy());
        }
    }

    if (is_focused && !desc.read_only) {
        ctx->active_ui->ime_focused_id = desc.id;
        ui.ime_properties = {
            .kind = desc.password ? TextInputKind::Password : desc.input_kind,
            .capitalization = desc.capitalization,
            .autocorrect = !desc.disable_autocorrect && !desc.password,
            .multiline = desc.multiline,
        };
        if (desc.password && ctx->active_ui->ime_preedit.count > 0u) {
            clear_ime_composition(ctx);
        }
    }

    const float active_wrap_w = (desc.multiline && desc.word_wrap)
        ? ((cold && cold->edit_wrap_width > 0.0f)
            ? cold->edit_wrap_width
            : ((ws && ws->last_box_logical.w > 0.0f)
                ? text_input_wrap_width(desc, compute_text_inner_geom(ctx, ws->last_box_logical, desc))
                : ((desc.width.kind == SizingKind::Fixed && desc.width.value > 0.0f)
                    ? text_input_wrap_width(desc, compute_text_inner_geom(ctx, Rect{ 0.0f, 0.0f, desc.width.value, 100.0f }, desc))
                    : 0.0f)))
        : 0.0f;
    if (cold && active_wrap_w <= 0.0f) {
        cold->edit_wrap_affinity = false;
    }

    const auto find_atomic_range = [&](uint32_t pos, bool include_start, bool include_end, uint32_t* out_s, uint32_t* out_e) noexcept -> bool {
        if (!highlights || highlight_count == 0u || len == 0u) return false;
        for (size_t hi = 0u; hi < highlight_count; ++hi) {
            const TextInputHighlight hr = read_highlight(highlights, hi);
            if (!hr.atomic || hr.byte_length == 0u || hr.byte_offset >= len) continue;
            const uint32_t s = utf8_clamp_boundary(buf, len, hr.byte_offset);
            uint32_t e = hr.byte_offset + std::min(hr.byte_length, len - hr.byte_offset);
            const uint32_t eb = utf8_clamp_boundary(buf, len, e);
            if (eb < e) e = utf8_next_boundary(buf, len, eb);
            if (e <= s) continue;
            const bool inside = (pos > s && pos < e) || (include_start && pos == s) || (include_end && pos == e);
            if (inside) {
                if (out_s) *out_s = s;
                if (out_e) *out_e = e;
                return true;
            }
        }
        return false;
    };

    const uint32_t original_cursor=cursor, original_anchor=anchor;
    if (touch_edit && cursor != anchor) {
        const SDL_Keycode actions[] = {SDLK_X, SDLK_C, SDLK_V, SDLK_A};
        const bool available[] = {!desc.read_only && !desc.password, !desc.password, !desc.read_only, len > 0u};
        for (uint32_t slot = 0u; slot < ETCH_COUNTOF(actions); ++slot) {
            const uint32_t action_id = id_index(desc.id, kTouchEditOverlayTag + 2u + slot);
            if (available[slot] && (clicked(action_id) || a11y_take(action_id, A11yAction::Press))) menu_key = actions[slot];
        }
    }

    InputCommand edit_command=InputCommand::None;
    // Pointer click / double-word / triple-line / drag selection
    if (!desc.disabled && ws && cold && ws->last_box_logical.w > 0.0f && desc.id != 0u) {
        const TextInnerGeom prev_geom = compute_text_inner_geom(ctx, ws->last_box_logical, desc);
        const float ptr_wrap_w = (active_wrap_w > 0.0f) ? active_wrap_w : text_input_wrap_width(desc, prev_geom);
        const Vec2 point = ws->pressed_this_frame ? ui.left_press_pos : ui.pointer_pos;
        const float local_x = point.x - prev_geom.origin_x + ((ptr_wrap_w > 0.0f) ? 0.0f : cold->edit_scroll_x);
        const float local_y = point.y - prev_geom.origin_y + cold->edit_scroll_y + cold->scroll_overscroll.y;
        const Str cur_text = { buf ? buf : "", len };

        const uint32_t anchor_handle = id_index(desc.id, kTouchEditOverlayTag);
        const uint32_t cursor_handle = id_index(desc.id, kTouchEditOverlayTag + 1u);
        if (touch_edit && !ui.touch_handle_drag_id && (pressed(anchor_handle) || pressed(cursor_handle))) {
            const bool drag_anchor = pressed(anchor_handle);
            ui.touch_handle_drag_id = drag_anchor ? anchor_handle : cursor_handle;
            const TextVisualPos caret = text_byte_to_visual(ctx, desc, cur_text,
                drag_anchor ? anchor : cursor, ptr_wrap_w, !drag_anchor && cold->edit_wrap_affinity);
            ui.touch_handle_grab = {local_x - caret.x, local_y - caret.y - prev_geom.line_h * 0.5f};
        }
        const bool dragging_handle = touch_edit &&
            (ui.touch_handle_drag_id == anchor_handle || ui.touch_handle_drag_id == cursor_handle);
        const bool held_word = touch && is_focused && long_press_triggered(desc.id);
        if ((dragging_handle && !ui.touch_used_multiple_fingers) || held_word) {
            const Vec2 grab = dragging_handle ? ui.touch_handle_grab : Vec2{};
            uint32_t hit = visual_point_to_byte(ctx, desc, cur_text, local_x - grab.x, local_y - grab.y, ptr_wrap_w, nullptr);
            if (hit && hit < len) {
                const uint32_t previous = utf8_prev_grapheme(buf, len, hit);
                if (utf8_next_grapheme(buf, len, previous) != hit) hit = previous;
            }
            uint32_t first = 0u, last = 0u;
            if (find_atomic_range(hit, false, false, &first, &last))
                hit = hit - first < last - hit ? first : last;
            if (held_word) {
                utf8_word_bounds_at(buf, len, hit, &anchor, &cursor);
            } else {
                if (ui.touch_handle_drag_id == anchor_handle) anchor = hit;
                else cursor = hit;
                if (!ui.prev_pointer_down || ui.touch_used_multiple_fingers) ui.touch_handle_drag_id = 0u;
            }
            cold->edit_wrap_affinity = false;
            cold->edit_affinity = CaretAffinity::Automatic;
            cold->edit_preferred_x = -1.0f;
        } else if (ws->pressed_this_frame) {
            ctx->active_ui->caret_blink_on = true;
            ctx->active_ui->caret_blink_cycles = 0u;
            ctx->active_ui->caret_blink_tick = SDL_GetTicks();
            bool hit_aff = false;
            uint32_t hit_byte = visual_point_to_byte(ctx, desc, cur_text, local_x, local_y, ptr_wrap_w, &hit_aff, &cold->edit_affinity);
            if (hit_byte && hit_byte < len) {
                const uint32_t previous = utf8_prev_grapheme(buf, len, hit_byte);
                if (utf8_next_grapheme(buf, len, previous) != hit_byte) {
                    hit_byte = previous;
                    hit_aff = false;
                }
            }
            uint32_t as = 0u, ae = 0u;
            if (find_atomic_range(hit_byte, false, false, &as, &ae)) {
                hit_byte = ((hit_byte - as) <= (ae - hit_byte)) ? as : ae;
                hit_aff = false;
            }
            if (writable && desc.delegate_edits && !desc.password && local_x<=-3.f &&
                local_x>=-std::fmax(28.f,desc.font_size_px*1.8f) && local_y>=0 &&
                hit_byte<=len && (!hit_byte || buf[hit_byte-1]=='\n')) {
                for (const auto& h:desc.highlights) {
                    if ((h.marker==-3 || h.marker==-4) && h.byte_offset==hit_byte) {
                        const auto at=text_byte_to_visual(ctx,desc,cur_text,hit_byte,ptr_wrap_w);
                        if (local_y>=at.y && local_y<at.y+prev_geom.line_adv) edit_command=InputCommand::ToggleTask;
                        break;
                    }
                }
            }
            if (edit_command==InputCommand::ToggleTask) {
                anchor=cursor=hit_byte;
                cold->edit_wrap_affinity=false;
            } else if (ctx->active_ui->last_mouse_clicks >= 3u) {
                if (desc.multiline) {
                    line_bounds_at(buf, len, hit_byte, &anchor, &cursor);
                } else {
                    anchor = 0u;
                    cursor = len;
                }
                cold->edit_wrap_affinity = false;
            } else if (ctx->active_ui->last_mouse_clicks == 2u) {
                utf8_word_bounds_at(buf, len, hit_byte, &anchor, &cursor);
                cold->edit_wrap_affinity = false;
            } else {
                const bool shift_held = (ctx->active_ui->frame_key_mods & Mod_Shift) != 0u;
                if (!shift_held) {
                    anchor = hit_byte;
                }
                cursor = hit_byte;
                cold->edit_wrap_affinity = (ptr_wrap_w > 0.0f) && hit_aff;
            }
            cold->edit_preferred_x = -1.0f;
        } else if (!touch && ctx->active_ui->active_id == desc.id && ws->pressed_down) {
            const float dt = (ctx->active_ui->sim_dt > 0.0f)
                ? clamp_range(ctx->active_ui->sim_dt, 1.0f / 240.0f, 0.1f)
                : (1.0f / 60.0f);
            const Rect& clip_r = prev_geom.clip_logical;
            float ptr_x = ctx->active_ui->pointer_pos.x;
            float ptr_y = ctx->active_ui->pointer_pos.y;
            bool edge_auto_scroll = false;

            if (ptr_wrap_w <= 0.0f && clip_r.w > 0.0f) {
                const float dx = (ptr_x < clip_r.x)
                    ? (ptr_x - clip_r.x)
                    : ((ptr_x > clip_r.x + clip_r.w) ? (ptr_x - (clip_r.x + clip_r.w)) : 0.0f);
                if (dx != 0.0f) {
                    float total_w = 0.0f;
                    measure_text_content_and_ime(
                        ctx, desc, cur_text, cursor, false,
                        &total_w, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 0.0f, false);
                    const float max_sx = (total_w + 6.0f > clip_r.w) ? (total_w + 6.0f - clip_r.w) : 0.0f;
                    cold->edit_scroll_x = clamp_range(cold->edit_scroll_x + dx * 12.0f * dt, 0.0f, max_sx);
                    ptr_x = clamp_range(ptr_x, clip_r.x, clip_r.x + clip_r.w);
                    edge_auto_scroll = true;
                }
            }
            if (desc.multiline && clip_r.h > 0.0f) {
                const float dy = (ptr_y < clip_r.y)
                    ? (ptr_y - clip_r.y)
                    : ((ptr_y > clip_r.y + clip_r.h) ? (ptr_y - (clip_r.y + clip_r.h)) : 0.0f);
                if (dy != 0.0f) {
                    float total_h = 0.0f;
                    measure_text_content_and_ime(
                        ctx, desc, cur_text, cursor, false,
                        nullptr, &total_h, nullptr, nullptr, nullptr, nullptr, nullptr, ptr_wrap_w, false);
                    const float max_sy = (total_h > clip_r.h) ? (total_h - clip_r.h) : 0.0f;
                    cold->edit_max_scroll_y = max_sy;
                    cold->edit_scroll_y = clamp_range(cold->edit_scroll_y + dy * 12.0f * dt, 0.0f, max_sy);
                    ptr_y = clamp_range(ptr_y, clip_r.y, clip_r.y + std::fmax(0.0f, clip_r.h - 1.0f));
                    edge_auto_scroll = true;
                }
            }
            if (edge_auto_scroll) {
                cold->edit_reveal_caret = false;
            }
            const float drag_local_x = ptr_x - prev_geom.origin_x +
                ((ptr_wrap_w > 0.0f) ? 0.0f : cold->edit_scroll_x);
            const float drag_local_y = ptr_y - prev_geom.origin_y + cold->edit_scroll_y;
            bool drag_aff = false;
            cursor = visual_point_to_byte(ctx, desc, cur_text, drag_local_x, drag_local_y, ptr_wrap_w, &drag_aff, &cold->edit_affinity);
            if (cursor && cursor < len) {
                const uint32_t previous = utf8_prev_grapheme(buf, len, cursor);
                if (utf8_next_grapheme(buf, len, previous) != cursor) {
                    cursor = previous;
                    drag_aff = false;
                }
            }
            uint32_t as = 0u, ae = 0u;
            if (find_atomic_range(cursor, false, false, &as, &ae)) {
                cursor = (cursor >= anchor) ? ae : as;
                drag_aff = false;
            }
            cold->edit_wrap_affinity = (ptr_wrap_w > 0.0f) && drag_aff;
            cold->edit_preferred_x = -1.0f;
            request_redraw(ctx);
        }
    }

    // The unchanged prefix/suffix identify the native replacement even when
    // adjacent characters have equal text but different document identities.
    const uint32_t original_length=len;
    uint32_t untouched_left=len, untouched_right=len;
    bool input_rejected=false;
    const auto track_replacement=[&](uint32_t start,uint32_t end) noexcept {
        untouched_left=std::min(untouched_left,start);
        untouched_right=std::min(untouched_right,len-end);
    };
    uint32_t affinity_byte = cursor;
    bool changed = false;
    const auto record_edit = [&](uint8_t op_group) noexcept {
        changed = true;
        if (cold) cold->edit_affinity = CaretAffinity::Automatic;
        if (undo_slot) {
            if (len <= 262144u) {
                undo_push_snapshot(undo_slot, buf, len, cursor, anchor, ctx->active_ui->elapsed_seconds, op_group);
            } else {
                undo_reset_slot(undo_slot);
            }
        }
    };
    bool replaced_by_a11y = false;
    PendingA11yAction command = {};
    while (writable && a11y_take(desc.id, A11yAction::SetValue, &command)) {
        if (desc.delegate_edits && command.length>=cap) {input_rejected=true;continue;}
        track_replacement(0,len);
        cursor = anchor = insert_utf8_filtered(buf, cap, &len, 0u, len, Str{command.text_ptr(), command.length}, desc.multiline);
        record_edit(0u);
        if (cold) {
            cold->edit_preferred_x = -1.0f;
            cold->edit_wrap_affinity = false;
        }
        replaced_by_a11y = true;
    }
    if (replaced_by_a11y && is_focused) {
        cancel_ime_composition(ctx);
    }
    bool submitted = false;
    bool ghost_accepted = false;
    bool pasted_image = false;
    if (is_focused) {
        if (undo_slot && undo_slot->count > 0u) {
            TextUndoRecord& cur_rec = undo_slot->entries[(undo_slot->head + undo_slot->cur) % undo_slot->entries_cap];
            if (cur_rec.cursor != cursor || cur_rec.anchor != anchor) {
                undo_slot->last_op_group = 0u;
            }
            cur_rec.cursor = cursor;
            cur_rec.anchor = anchor;
        }
        const PendingTextOp menu_op={.kind=TextEditOpKind::KeyPress,.mod=static_cast<uint16_t>(menu_key==SDLK_DELETE ? 0 : SDL_KMOD_CTRL),.key=menu_key};
        for (uint32_t oi = 0u; oi < ctx->active_ui->frame_text_op_count + (menu_key ? 1u : 0u) && is_focused; ++oi) {
            const PendingTextOp& op = oi < ctx->active_ui->frame_text_op_count ? ctx->active_ui->frame_text_ops[oi] : menu_op;
            const uint32_t sel_min = (cursor < anchor) ? cursor : anchor;
            const uint32_t sel_max = (cursor < anchor) ? anchor : cursor;
            const bool has_sel = (sel_max > sel_min);

            if (op.kind == TextEditOpKind::InsertText) {
                if (writable && op.text_len > 0u) {
                    const Str ins = { ctx->active_ui->frame_text_utf8 + op.text_offset, op.text_len };
                    if (desc.delegate_edits && ins.length>cap-1u-(len-(sel_max-sel_min))) {
                        input_rejected=true; continue;
                    }
                    const uint32_t prev_len = len;
                    track_replacement(sel_min,sel_max);
                    const uint32_t new_pos = insert_utf8_filtered(buf, cap, &len, anchor, cursor, ins, desc.multiline);
                    cursor = new_pos;
                    anchor = new_pos;
                    if (has_sel || len != prev_len) {
                        const uint8_t grp = (!has_sel && is_single_nonbreak_utf8_codepoint(ins)) ? 1u : 0u;
                        record_edit(grp);
                        if (cold) cold->edit_affinity = CaretAffinity::Upstream;
                        affinity_byte = cursor;
                    }
                    if (cold) {
                        cold->edit_preferred_x = -1.0f;
                        cold->edit_wrap_affinity = false;
                    }
                }
                continue;
            }

            if (op.kind != TextEditOpKind::KeyPress) {
                continue;
            }

            const bool shift = (op.mod & SDL_KMOD_SHIFT) != 0u;
            const bool primary = (op.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0u;
            const bool alt = (op.mod & SDL_KMOD_ALT) != 0u;
            const bool word_mod = ((op.mod & SDL_KMOD_CTRL) != 0u) || ((op.mod & SDL_KMOD_ALT) != 0u);

            if (primary && !alt) {
                if (desc.delegate_edits && !desc.password) {
                    InputCommand action=InputCommand::None;
                    if (op.key==SDLK_C) action=InputCommand::Copy;
                    if (writable) {
                        if (op.key==SDLK_X) action=InputCommand::Cut;
                        if (op.key==SDLK_V) action=shift?InputCommand::PastePlain:InputCommand::Paste;
                        if (op.key==SDLK_Z) action=shift?InputCommand::Redo:InputCommand::Undo;
                        if (op.key==SDLK_Y) action=InputCommand::Redo;
                    }
                    if (action!=InputCommand::None) {
                        if (edit_command!=InputCommand::None) input_rejected=true;
                        else edit_command=action;
                        continue;
                    }
                }
                if (op.key == SDLK_A) {
                    anchor = 0u;
                    cursor = len;
                    if (cold) {
                        cold->edit_preferred_x = -1.0f;
                        cold->edit_wrap_affinity = false;
                    }
                    continue;
                }
                if (op.key == SDLK_Z) {
                    if (writable && undo_slot && undo_slot->count > 0u) {
                        if (!shift && undo_slot->cur > 0u) {
                            if (undo_restore(undo_slot, undo_slot->cur - 1u, buf, cap, &len, &cursor, &anchor)) {
                                changed = true;
                                if (cold) {
                                    cold->edit_preferred_x = -1.0f;
                                    cold->edit_wrap_affinity = false;
                                }
                            }
                        } else if (shift && (undo_slot->cur + 1u) < undo_slot->count) {
                            if (undo_restore(undo_slot, undo_slot->cur + 1u, buf, cap, &len, &cursor, &anchor)) {
                                changed = true;
                                if (cold) {
                                    cold->edit_preferred_x = -1.0f;
                                    cold->edit_wrap_affinity = false;
                                }
                            }
                        }
                    }
                    continue;
                }
                if (op.key == SDLK_Y && !shift) {
                    if (writable && undo_slot && (undo_slot->cur + 1u) < undo_slot->count) {
                        if (undo_restore(undo_slot, undo_slot->cur + 1u, buf, cap, &len, &cursor, &anchor)) {
                            changed = true;
                            if (cold) {
                                cold->edit_preferred_x = -1.0f;
                                cold->edit_wrap_affinity = false;
                            }
                        }
                    }
                    continue;
                }
                if (op.key == SDLK_C || op.key == SDLK_X) {
                    if (desc.password) continue;
                    bool clip_ok = false;
                    if (has_sel && buf) {
                        const uint32_t s_len = sel_max - sel_min;
                        const Str slice = ctx->frame_arena.push_str(buf + sel_min, s_len);
                        const bool has_nul = slice.chars && slice.length > 0u && std::memchr(slice.chars, '\0', slice.length) != nullptr;
                        if (op.key == SDLK_X) {
                            clip_ok = slice.chars && slice.length == s_len && !has_nul && set_clipboard_text(slice.chars);
                        } else {
                            clip_ok = slice.chars && set_clipboard_text(slice.chars);
                        }
                    }
                    if (op.key == SDLK_X && writable && has_sel && clip_ok) {
                        cursor = erase_text_range(buf, &len, anchor, cursor);
                        anchor = cursor;
                        record_edit(0u);
                        if (cold) {
                            cold->edit_preferred_x = -1.0f;
                            cold->edit_wrap_affinity = false;
                        }
                    }
                    continue;
                }
                if (op.key == SDLK_V) {
                    if (writable) {
                        const Str clip = get_clipboard_text(&ctx->frame_arena);
                        if (clip.chars && clip.length > 0u) {
                            const uint32_t prev_len = len;
                            const uint32_t new_pos = insert_utf8_filtered(
                                buf, cap, &len, anchor, cursor, clip, desc.multiline);
                            cursor = new_pos;
                            anchor = new_pos;
                            if (has_sel || len != prev_len) {
                                record_edit(0u);
                            }
                            if (cold) {
                                cold->edit_preferred_x = -1.0f;
                                cold->edit_wrap_affinity = false;
                            }
                        } else if (has_clipboard_mime(str_lit("image/png")) ||
                                   has_clipboard_mime(str_lit("image/bmp")) ||
                                   has_clipboard_mime(str_lit("image/jpeg")) ||
                                   has_clipboard_mime(str_lit("image/webp")) ||
                                   get_clipboard_image(&ctx->frame_arena).size_bytes > 0u) {
                            pasted_image = true;
                            request_redraw(ctx);
                        }
                    }
                    continue;
                }
            }

            switch (op.key) {
                case SDLK_LEFT:
                case SDLK_RIGHT: {
                    const bool move_right = (op.key == SDLK_RIGHT);
                    uint32_t ls = 0u, le = len;
                    if (desc.multiline) line_bounds_at(buf, len, cursor, &ls, &le);
                    const uint32_t line_len = le - ls;
                    CaretAffinity next_affinity = CaretAffinity::Automatic;
                    if (has_sel && !shift && !word_mod) {
                        const Str line = { buf + ls, line_len };
                        const CaretPosition target = desc.password ? CaretPosition{move_right ? sel_max : sel_min}
                            : collapse_visual_selection(ctx->effective_layout_direction, line, ls, sel_min, sel_max, move_right,
                                [&](uint32_t col, CaretAffinity side) noexcept {
                                    return text_byte_to_visual(ctx, desc, line, col, active_wrap_w, false, side);
                                });
                        cursor = anchor = target.byte;
                        next_affinity = target.affinity;
                    } else {
                        const uint32_t prev_cursor = cursor;
                        if (desc.password) {
                            cursor = move_right
                                ? (word_mod ? utf8_word_right(buf, len, cursor) : utf8_next_grapheme(buf, len, cursor))
                                : (word_mod ? utf8_word_left(buf, len, cursor) : utf8_prev_grapheme(buf, len, cursor));
                        } else {
                            const BidiVisualStep st = bidi_visual_step_line(ctx, buf + ls, line_len, cursor - ls, move_right, word_mod,
                                cold ? cold->edit_affinity : CaretAffinity::Automatic);
                            next_affinity = st.affinity;
                            if (st.moved) {
                                cursor = ls + st.col_byte;
                            } else if (desc.multiline) {
                                const bool logical_forward = (move_right != st.base_rtl);
                                if (logical_forward && le < len) {
                                    cursor = le + 1u;
                                    if (word_mod) cursor = utf8_word_right(buf, len, cursor);
                                } else if (!logical_forward && ls > 0u) {
                                    cursor = ls - 1u;
                                    if (word_mod) cursor = utf8_word_left(buf, len, cursor);
                                }
                            }
                        }
                        uint32_t as = 0u, ae = 0u;
                        if (find_atomic_range(cursor, false, false, &as, &ae)) {
                            cursor = (cursor >= prev_cursor) ? ae : as;
                        }
                        if (!shift) {
                            anchor = cursor;
                        }
                    }
                    if (cold) {
                        cold->edit_preferred_x = -1.0f;
                        cold->edit_wrap_affinity = false;
                        cold->edit_affinity = next_affinity;
                        affinity_byte = cursor;
                    }
                    break;
                }
                case SDLK_HOME: {
                    bool new_aff = false;
                    if (desc.multiline && !primary && active_wrap_w > 0.0f) {
                        text_wrapped_home_end(
                            ctx, desc, Str{ buf ? buf : "", len }, cursor,
                            cold ? cold->edit_wrap_affinity : false, false, active_wrap_w, &cursor, &new_aff);
                    } else if (desc.multiline && !primary) {
                        uint32_t ls = 0u;
                        uint32_t le = 0u;
                        line_bounds_at(buf, len, cursor, &ls, &le);
                        cursor = ls;
                    } else {
                        cursor = 0u;
                    }
                    if (!shift) {
                        anchor = cursor;
                    }
                    if (cold) {
                        cold->edit_preferred_x = -1.0f;
                        cold->edit_wrap_affinity = new_aff;
                    }
                    break;
                }
                case SDLK_END: {
                    bool new_aff = false;
                    if (desc.multiline && !primary && active_wrap_w > 0.0f) {
                        text_wrapped_home_end(
                            ctx, desc, Str{ buf ? buf : "", len }, cursor,
                            cold ? cold->edit_wrap_affinity : false, true, active_wrap_w, &cursor, &new_aff);
                    } else if (desc.multiline && !primary) {
                        uint32_t ls = 0u;
                        uint32_t le = 0u;
                        line_bounds_at(buf, len, cursor, &ls, &le);
                        cursor = le;
                    } else {
                        cursor = len;
                    }
                    if (!shift) {
                        anchor = cursor;
                    }
                    if (cold) {
                        cold->edit_preferred_x = -1.0f;
                        cold->edit_wrap_affinity = new_aff;
                    }
                    break;
                }
                case SDLK_UP:
                case SDLK_DOWN:
                    if (!desc.suppress_popup_keys && desc.multiline && cold) {
                        cold->edit_cursor = cursor;
                        cold->edit_sel_anchor = anchor;
                        move_caret_vertical(
                            ctx, desc, Str{ buf ? buf : "", len }, ws, (op.key == SDLK_UP) ? -1 : 1, shift, active_wrap_w);
                        cursor = cold->edit_cursor;
                        anchor = cold->edit_sel_anchor;
                    }
                    break;
                case SDLK_BACKSPACE:
                    if (writable) {
                        if (has_sel) {
                            track_replacement(sel_min,sel_max);
                            cursor = erase_text_range(buf, &len, anchor, cursor);
                            anchor = cursor;
                            record_edit(0u);
                        } else if (cursor > 0u) {
                            uint32_t del_from = word_mod
                                ? utf8_word_left(buf, len, cursor)
                                : utf8_prev_grapheme(buf, len, cursor);
                            uint32_t del_to = cursor;
                            uint32_t as = 0u, ae = 0u;
                            if (find_atomic_range(cursor, false, true, &as, &ae)) {
                                del_from = as;
                                del_to = ae;
                            } else if (find_atomic_range(del_from, false, false, &as, &ae)) {
                                del_from = as;
                            }
                            if (del_from < del_to) {
                                track_replacement(del_from,del_to);
                                cursor = erase_text_range(buf, &len, del_from, del_to);
                                anchor = cursor;
                                record_edit(word_mod ? 0u : 2u);
                            }
                        }
                        if (cold) {
                            cold->edit_preferred_x = -1.0f;
                            cold->edit_wrap_affinity = false;
                        }
                    }
                    break;
                case SDLK_DELETE:
                    if (writable) {
                        if (has_sel) {
                            track_replacement(sel_min,sel_max);
                            cursor = erase_text_range(buf, &len, anchor, cursor);
                            anchor = cursor;
                            record_edit(0u);
                        } else if (cursor < len) {
                            uint32_t del_from = cursor;
                            uint32_t del_to = word_mod
                                ? utf8_word_right(buf, len, cursor)
                                : utf8_next_grapheme(buf, len, cursor);
                            uint32_t as = 0u, ae = 0u;
                            if (find_atomic_range(cursor, true, false, &as, &ae)) {
                                del_from = as;
                                del_to = ae;
                            } else if (find_atomic_range(del_to, false, false, &as, &ae)) {
                                del_to = ae;
                            }
                            if (del_to > del_from) {
                                track_replacement(del_from,del_to);
                                cursor = erase_text_range(buf, &len, del_from, del_to);
                                anchor = cursor;
                                record_edit(word_mod ? 0u : 3u);
                            }
                        }
                        if (cold) {
                            cold->edit_preferred_x = -1.0f;
                            cold->edit_wrap_affinity = false;
                        }
                    }
                    break;
                case SDLK_RETURN:
                case SDLK_KP_ENTER:
                    if (desc.suppress_popup_keys || menu.enter_consumed) {
                        break;
                    }
                    if (desc.multiline && (desc.submit_on_enter ? (shift || alt) : !primary)) {
                        if (writable) {
                            const uint32_t prev_len = len;
                            if (desc.delegate_edits && !has_sel && len>=cap-1u) {input_rejected=true;break;}
                            track_replacement(sel_min,sel_max);
                            const uint32_t new_pos = insert_utf8_filtered(
                                buf, cap, &len, anchor, cursor, str_lit("\n"), true);
                            cursor = new_pos;
                            anchor = new_pos;
                            if (has_sel || len != prev_len) {
                                record_edit(0u);
                            }
                            if (cold) {
                                cold->edit_preferred_x = -1.0f;
                                cold->edit_wrap_affinity = false;
                            }
                        }
                    } else {
                        submitted = true;
                    }
                    break;
                case SDLK_TAB:
                    if (desc.accept_ghost_on_tab && !shift && !primary && !alt && writable && !desc.password &&
                        desc.ghost_text.chars && desc.ghost_text.length > 0u && cursor == len && cursor == anchor)
                    {
                        ghost_accepted = true;
                        request_redraw(ctx);
                    }
                    break;
                case SDLK_ESCAPE:
                    if (has_sel) anchor = cursor;
                    else if (desc.escape_blurs) { request_focus(0);is_focused=false; }
                    if (cold) {
                        cold->edit_wrap_affinity = false;
                    }
                    break;
                default:
                    break;
            }
        }
    }

    const uint32_t clamped_cursor = utf8_clamp_boundary(buf, len, cursor);
    if (cold && clamped_cursor != cursor) {
        cold->edit_wrap_affinity = false;
    }
    cursor = clamped_cursor;
    anchor = utf8_clamp_boundary(buf, len, anchor);
    if (ws) {
        ws->accept_ghost_on_tab = desc.accept_ghost_on_tab && writable && !desc.password &&
            desc.ghost_text.chars && desc.ghost_text.length > 0u &&
            cursor == len && cursor == anchor && !ghost_accepted;
        if (ws->accept_ghost_on_tab) track_widget_input_edges(*ctx->active_ui, *ws);
    }
    if (cold) {
        if (cursor != affinity_byte) cold->edit_affinity = CaretAffinity::Automatic;
        cold->edit_cursor = cursor;
        cold->edit_sel_anchor = anchor;
        if (active_wrap_w > 0.0f) {
            cold->edit_scroll_x = 0.0f;
        }
    }

    if (is_focused && writable && ui.ime_properties.kind != TextInputKind::Password) {
        const uint32_t lo = std::min(cursor, anchor), hi = std::max(cursor, anchor);
        const uint32_t start = utf8_clamp_boundary(buf, len, lo - std::min(lo, kImeContextMargin));
        const uint32_t end = utf8_clamp_boundary(buf, len, hi + std::min(len - hi, kImeContextMargin));
        if (char* out = ime_document_storage(ui, desc.id, start, end, anchor, cursor))
            std::memcpy(out, buf + start, end - start);
    }
    const Str committed_slice = (buf && len > 0u) ? ctx->frame_arena.push_str(buf, len) : Str{};
    if (len!=committed_slice.length) input_rejected=true;
    if (changed) begin_input_typography(ctx,desc,committed_slice);
    auto& typography=ctx->input_typography;
    typography.text=committed_slice;
    if (desc.delegate_edits && !desc.password && desc.multiline && desc.word_wrap && committed_slice.length>=2048u) {
        auto& cache=ctx->input_lines;
        cache.requested=std::max(cache.requested,1u+committed_slice.length/32u);
        typography.width_count=1u+committed_slice.length/12u;
        typography.widths=ctx->frame_arena.alloc<InputLineWidth>(typography.width_count);
    }
    if (cold) {
        cold->sel_text_ptr = committed_slice.chars;
        cold->sel_text_len = committed_slice.length;
        cold->sel_text_epoch = ctx->arena_epoch;
        cold->sel_text_static = false;
    }
    if (!is_focused && ctx->active_ui->ime_focused_id==desc.id) ctx->active_ui->ime_focused_id=0;
    const bool composing = is_focused && !desc.read_only && !desc.password && ctx->active_ui->ime_owner == desc.id && ctx->active_ui->ime_preedit.count > 0u;
    Rect caret_rect = {};
    if (is_focused && ws && ws->last_box_logical.w > 0.0f) {
        const TextInnerGeom pre_geom = compute_text_inner_geom(ctx, ws->last_box_logical, desc);
        if (!desc.read_only) {
            float sx=0.f,sy=0.f;
            const auto caret=update_text_scroll_and_ime(
                ctx, ws, desc, pre_geom, committed_slice, cursor, true, composing, &sx, &sy);
            // A composing IME owns a clause rectangle. The insertion caret is
            // at the selected offset inside that clause, not its leading edge.
            caret_rect={pre_geom.origin_x+caret.x-sx,pre_geom.origin_y+caret.y-sy,2.f,pre_geom.line_h};
        } else {
            float cx = 0.0f, cy = 0.0f;
            const float wrap_w = text_input_wrap_width(desc, pre_geom);
            measure_text_content_and_ime(
                ctx, desc, committed_slice, cursor, false,
                nullptr, nullptr, nullptr, nullptr, nullptr, &cx, &cy, wrap_w,
                cold && cold->edit_wrap_affinity, cold ? cold->edit_affinity : CaretAffinity::Automatic);
            const float sx = cold ? cold->edit_scroll_x : 0.0f;
            const float sy = cold ? cold->edit_scroll_y : 0.0f;
            caret_rect = { pre_geom.origin_x + cx - sx, pre_geom.origin_y + cy - sy, 2.0f, pre_geom.line_h };
        }
    }
    if (desc.multiline && desc.auto_grow) {
        const float min_h = (std::isfinite(desc.min_height_px) && desc.min_height_px > 0.0f) ? desc.min_height_px : 36.0f;
        const float max_h = (std::isfinite(desc.max_height_px) && desc.max_height_px >= min_h) ? desc.max_height_px : min_h;
        float content_h = text_input_line_height_logical(ctx, desc);
        float measure_wrap_w = active_wrap_w;
        if (measure_wrap_w <= 0.0f && desc.word_wrap && desc.width.kind == SizingKind::Fixed && desc.width.value > 0.0f) {
            const float inner_w = desc.width.value - desc.padding.left - desc.padding.right;
            if (inner_w > 8.0f) measure_wrap_w = inner_w;
        }
        measure_text_content_and_ime(
            ctx, desc, committed_slice, cursor, composing,
            nullptr, &content_h, nullptr, nullptr, nullptr, nullptr, nullptr,
            measure_wrap_w, (cold && measure_wrap_w > 0.0f) ? cold->edit_wrap_affinity : false);
        const float wanted_h = clamp_range(content_h + desc.padding.top + desc.padding.bottom, min_h, max_h);
        desc.height = Sizing::fixed(wanted_h);
    }

    TextInputExtra* ti_extra = ctx->frame_arena.alloc<TextInputExtra>();
    BoxExtra* extra = ctx->frame_arena.alloc<BoxExtra>();
    if (!ti_extra || !extra) input_rejected=true;
    if (ti_extra && extra) {
        extra->layer = ctx->active_ui->current_layer;
        extra->kind = CustomCmdKind::TextInput;
        ti_extra->desc = desc;
        ti_extra->desc.highlights = {};
        if (highlight_count &&
            highlight_count <= SIZE_MAX / sizeof(TextInputHighlight) &&
            reserve_arena_space(ctx->frame_arena, highlight_count * sizeof(TextInputHighlight))) {
            TextInputHighlight* copy = ctx->frame_arena.alloc_uninit<TextInputHighlight>(highlight_count);
            if (copy) {
                uint32_t count = 0;
                const char* text = committed_slice.chars;
                const uint32_t bytes = committed_slice.length;
                for (size_t i = 0; i < highlight_count; ++i) {
                    TextInputHighlight range = read_highlight(highlights, i);
                    if (range.byte_offset>bytes) continue;
                    if (range.marker || (range.style & InputRemoteCaret)) {
                        range.byte_offset=utf8_clamp_boundary(text,bytes,range.byte_offset);
                        range.byte_length=0;
                        copy[count++]=range;
                        continue;
                    }
                    if (range.byte_offset==bytes || !range.byte_length ||
                        !(range.style || range.background.a || range.border_color.a || range.text_color.a)) continue;
                    uint32_t end = range.byte_offset + std::min(range.byte_length, bytes - range.byte_offset);
                    const uint32_t begin = utf8_clamp_boundary(text, bytes, range.byte_offset);
                    const uint32_t end_boundary = utf8_clamp_boundary(text, bytes, end);
                    if (end_boundary < end) end = utf8_next_boundary(text, bytes, end_boundary);
                    range.byte_offset = begin;
                    range.byte_length = end - begin;
                    range.radius_px = std::isfinite(range.radius_px) ? std::fmax(0.0f, range.radius_px) : 0.0f;
                    copy[count++] = range;
                }
                ti_extra->desc.highlights = {copy, count};
            } else input_rejected=true;
        } else if (highlight_count) input_rejected=true;
        if (desc.placeholder.chars && desc.placeholder.length > 0u && !desc.placeholder.is_static) {
            ti_extra->desc.placeholder = ctx->frame_arena.push_str(desc.placeholder.chars, desc.placeholder.length);
        }
        if (ghost_accepted) {
            ti_extra->desc.ghost_text = {};
        } else if (desc.ghost_text.chars && desc.ghost_text.length > 0u && !desc.ghost_text.is_static) {
            ti_extra->desc.ghost_text = ctx->frame_arena.push_str(desc.ghost_text.chars, desc.ghost_text.length);
        }
        ti_extra->typography=ctx->input_typography;
        input_rejected|=ti_extra->typography.failed;
        ti_extra->committed_text = committed_slice;
        ti_extra->cursor_byte = cursor;
        ti_extra->sel_anchor_byte = anchor;
        ti_extra->is_focused = is_focused;
        ti_extra->hover_t = ws ? clamp_range(ws->hover_t, 0.0f, 1.0f) : 0.0f;
        ti_extra->leading_icon_pad_left = orig_pad_left;
        extra->id = desc.id;
        if (BoxExtraCold* c = ensure_box_extra_cold(ctx->frame_arena, extra)) {
            c->text_input = ti_extra;
        }
    }

    const uint32_t ti_node_idx = layout_open(ctx->active_ui->layout, desc.id);
    uint32_t semantic_id = desc.id;
    if (ti_node_idx != kLayoutInvalidNode) {
        LayoutNodeConfig decl = {};
        decl.width = desc.width;
        decl.height = desc.height;
        decl.padding = desc.padding;
        {
            const float font_px = (desc.font_size_px > 0.0f) ? desc.font_size_px : 13.0f;
            const float line_h = scaled_font_span_px(ctx, desc.font_id, font_px);
            const uint16_t slot_idx = ctx->atlas.font_valid ? resolve_font_slot_idx(&ctx->atlas, desc.font_id) : kInvalidFont;
            const float asc_px = (slot_idx != kInvalidFont) ? (ctx->atlas.slots[slot_idx].ascent_em * font_px) : (font_px * 0.8f);
            float oy = desc.padding.top;
            if (!desc.multiline && desc.height.kind == SizingKind::Fixed) {
                const float ih = desc.height.value > (desc.padding.top + desc.padding.bottom)
                    ? (desc.height.value - desc.padding.top - desc.padding.bottom) : 0.0f;
                if (ih > line_h) oy += 0.5f * (ih - line_h);
            }
            decl.intrinsic_baseline_px = oy + asc_px;
        }
        if (extra && ti_extra) {
            decl.emit_custom = true;
            decl.custom_data = extra;
            decl.user_data = extra;
        }
        layout_configure_open(ctx->active_ui->layout, decl);
        ctx->active_ui->layout->nodes.data[ti_node_idx].has_overflow_visual = true;
        if (SubtreeMeta* sm = ctx->active_ui->subtree_capture) sm->tainted = true;
        if (show_clear) {
            const bool ch = !touch && hovered(clear_id);
            const bool cp = pressed(clear_id);
            const float ht = spring(id_index(clear_id, 0xC1EA01u), ch ? 1.0f : 0.0f, SpringSpec::snappy());
            const float htc = clamp_range(ht, 0.0f, 1.0f);
            const Color pill_bg = cp
                ? thm.surface_active
                : (htc > 0.001f
                    ? Color::rgba8(thm.surface_hover.r, thm.surface_hover.g, thm.surface_hover.b,
                                   static_cast<uint8_t>(std::round(180.0f * htc)))
                    : Color{});
            begin_box({.id=clear_id,.width=Sizing::fixed(20),.height=Sizing::fixed(20),.align_y=AlignY::Center,
                .background=pill_bg,.radius=Corners::all(10.0f),
                .attach_to=AttachTo::Parent,.anchor_element=Anchor::CenterRight,.anchor_parent=Anchor::CenterRight,.floating_offset={-6,0}});
            if (ch) set_cursor(Cursor::Hand);
            const Color x_col = Color::lerp_oklab(thm.text_muted, desc.text_color, (ch || cp) ? 1.0f : htc);
            draw_line({.from={6.5f,6.5f},.to={13.5f,13.5f},.color=x_col,.thickness=1.5f});
            draw_line({.from={13.5f,6.5f},.to={6.5f,13.5f},.color=x_col,.thickness=1.5f});
            a11y_semantic(clear_id,A11yRole::Button,str_lit("Clear"),0,3u);
            end_box();
        }
        semantic_id = ctx->active_ui->layout->nodes.data[ti_node_idx].id;
        layout_close(ctx->active_ui->layout);
    }

    const bool own_handle_drag = ui.touch_handle_drag_id != 0u && ui.touch_edit_overlay_owner == desc.id;
    if (touch_edit && ui.focus_id == desc.id && !composing && cold && ws->last_box_logical.w > 0.0f &&
        (anchor != cursor || own_handle_drag)) {
        const TextInnerGeom geom = compute_text_inner_geom(ctx, ws->last_box_logical, desc);
        const float wrap = text_input_wrap_width(desc, geom);
        const float width = static_cast<float>(ui.viewport_w) / ui.dpi_scale;
        const float height = static_cast<float>(ui.viewport_h) / ui.dpi_scale - window_keyboard_insets(ctx).bottom;
        const uint32_t offsets[] = {anchor, cursor};
        Vec2 ends[2];
        for (uint32_t slot = 0u; slot < ETCH_COUNTOF(offsets); ++slot) {
            const TextVisualPos point = text_byte_to_visual(ctx, desc, committed_slice, offsets[slot], wrap);
            ends[slot] = {
                clamp_range(geom.origin_x + point.x - cold->edit_scroll_x, geom.clip_logical.x, geom.clip_logical.x + geom.clip_logical.w),
                clamp_range(geom.origin_y + point.y + geom.line_h - cold->edit_scroll_y - cold->scroll_overscroll.y,
                    geom.clip_logical.y, geom.clip_logical.y + geom.clip_logical.h),
            };
        }
        ui.touch_edit_overlay_owner = desc.id;
        ui.touch_edit_overlay_frame = ui.frame_index;
        constexpr float hit_size = kTouchHandleHitSize;
        constexpr float mid = hit_size * 0.5f;
        for (uint32_t slot = 0u; slot < ETCH_COUNTOF(ends); ++slot) {
            begin_box({.id = id_index(desc.id, kTouchEditOverlayTag + slot),
                .width = Sizing::fixed(hit_size), .height = Sizing::fixed(hit_size),
                .attach_to = AttachTo::Root, .anchor_parent = Anchor::TopLeft,
                .floating_offset = {ends[slot].x - mid, ends[slot].y - 5.0f},
                .z_index = kTouchEditOverlayZ});
            const Vec2 tip[] = {{mid, 5.0f}, {mid + 6.0f, 14.0f}, {mid - 6.0f, 14.0f}};
            draw_filled_polygon({.points = tip, .fill = thm.accent});
            draw_rect({.rect = {mid - 6.0f, 9.0f, 12.0f, 12.0f}, .fill = thm.accent, .radius = Corners::all(6.0f)});
            end_box();
        }
        if (anchor != cursor) {
            constexpr float pill_width = 240.0f, pill_height = 34.0f;
            const float left = clamp_range((ends[0].x + ends[1].x - pill_width) * 0.5f, 0.0f, std::fmax(0.0f, width - pill_width));
            const float above = std::fmin(ends[0].y, ends[1].y) - geom.line_h - pill_height - 6.0f;
            const float below = std::fmax(ends[0].y, ends[1].y) + hit_size;
            const float top = clamp_range(above >= 0.0f ? above : below, 0.0f, std::fmax(0.0f, height - pill_height));
            begin_box({.axis = Axis::Row, .width = Sizing::fixed(std::fmin(width, pill_width)), .height = Sizing::fixed(pill_height),
                .background = thm.bg_popup, .border_color = thm.border_control, .border_width = 1.0f,
                .radius = Corners::all(17.0f), .attach_to = AttachTo::Root, .anchor_parent = Anchor::TopLeft,
                .floating_offset = {left, top},
                .z_index = kTouchEditOverlayZ, .elevation = Elevation::Sm});
            const Str labels[] = {
                resolve_ui_string(ctx->ui_strings.cut, str_lit("Cut")),
                resolve_ui_string(ctx->ui_strings.copy, str_lit("Copy")),
                resolve_ui_string(ctx->ui_strings.paste, str_lit("Paste")),
                resolve_ui_string(ctx->ui_strings.select_all, str_lit("Select All")),
            };
            const bool disabled[] = {desc.read_only || desc.password, desc.password, desc.read_only, len == 0u};
            for (uint32_t slot = 0u; slot < ETCH_COUNTOF(labels); ++slot) {
                button({.id = id_index(desc.id, kTouchEditOverlayTag + 2u + slot), .label = labels[slot],
                    .variant = ButtonVariant::Ghost, .width = Sizing::grow(), .height = Sizing::grow(),
                    .padding = {}, .font_size_px = 12.0f, .disabled = disabled[slot]});
            }
            end_box();
        }
    }

    Str semantic_value={buf,len};
    if(desc.password) {
        uint32_t count=0; for(uint32_t i=0;i<len;++i) if((static_cast<unsigned char>(buf[i])&0xC0u)!=0x80u)++count;
        char* bullets=ctx->frame_arena.alloc<char>(size_t(count)*3+1);
        if(bullets) {for(uint32_t i=0;i<count;++i)std::memcpy(bullets+i*3,"\xE2\x80\xA2",3);semantic_value={bullets,count*3};} else semantic_value={};
    }
    auto* ti_sem = a11y_emit(ctx, desc.id ? desc.id : semantic_id, A11yRole::TextInput, {}, semantic_value,
        (desc.password ? A11yState_Password : 0u) | (desc.read_only ? A11yState_ReadOnly : 0u) | (desc.multiline ? A11yState_Multiline : 0u) | (desc.disabled ? A11yState_Disabled : 0u),
        desc.disabled ? 0u : (1u | (writable ? 128u : 0u)));
    if (ti_sem) ti_sem->layout_node_idx = ti_node_idx;
    ctx->input_typography=previous_typography;
    return TextInputResult{
        .changed = changed,
        .submitted = submitted,
        .focused = is_focused,
        .composing = composing,
        .byte_length = len,
        .cursor_byte = cursor,
        .selection_anchor_byte = anchor,
        .ime_cursor_rect = (is_focused && !desc.read_only) ? ctx->active_ui->ime_cursor_logical : Rect{},
        .ghost_accepted = ghost_accepted,
        .caret_rect = caret_rect,
        .pasted_image = pasted_image,
        .command = edit_command, .input_rejected = input_rejected,
        .selection_changed = original_cursor!=cursor || original_anchor!=anchor,
        .edit_start = changed && desc.delegate_edits ? untouched_left : 0u,
        .edit_end = changed && desc.delegate_edits ? original_length-untouched_right : 0u,
        .insert_end = changed && desc.delegate_edits ? len-untouched_right : 0u,
    };
}

TextInputResult text_input(const TextInputDesc& desc) noexcept {
    return text_input_impl(desc, desc.highlights.data(), desc.highlights.size(),
        [](const void* ranges, size_t i) noexcept { return static_cast<const TextInputHighlight*>(ranges)[i]; });
}

} // namespace etch
