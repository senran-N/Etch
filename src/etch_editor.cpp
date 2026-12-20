// Document editing and the viewport editor. Compiled in etch_unity.cpp.
#include "etch_internal.h"

#include <algorithm>
#include <atomic>
#include <bit>

namespace etch {
struct EditorCursor {
    uint32_t byte = 0u;
    uint32_t anchor = 0u;
    CaretAffinity affinity = CaretAffinity::Automatic;
};
struct TextBufferEdit {
    uint32_t start = 0, removed = 0, inserted = 0, blob = 0;
    uint32_t before_cursor = 0, before_anchor = 0, after_cursor = 0, after_anchor = 0;
    double timestamp = 0; uint8_t group = 0;
    uint32_t batch_count = 0;
    uint32_t editor_id = 0, before_extra_count = 0, after_extra_count = 0;
};
struct ResolvedViewZone {
    uint32_t zone_id = 0u;
    uint32_t line_index = 0u;
    Rect screen_bounds = {};
};
struct StoredInlayHint {
    uint32_t line_index = 0u;
    uint32_t col_byte = UINT32_MAX;
    uint32_t text_off = 0u;
    uint32_t text_len = 0u;
    Color color = Color::theme_auto();
    Color background = {};
    Color border_color = {};
    float radius_px = 4.0f;
};
enum class EditorLanguage : uint8_t {
    Generic, Diff, Python, Shell, Config, Json, Sql, JavaScript, Rust, Go, Markup, Css, Markdown
};
struct EditorLexCache {
    uint64_t document_id = 0u;
    uint64_t revision = 0u;
    EditorLanguage language = EditorLanguage::Generic;
    uint8_t* checkpoints = nullptr;
    uint32_t capacity = 0u;
};
struct EditorExtEntry {
    uint32_t editor_id = 0u;
    char* ghost_text = nullptr;
    uint32_t ghost_len = 0u;
    uint32_t ghost_cap = 0u;
    bool completion_accepted = false;
    bool completion_dismissed = false;
    char* search_query = nullptr;
    uint32_t search_len = 0u;
    uint32_t search_cap = 0u;
    bool search_case_sensitive = false;
    struct FoldRange {
        uint32_t start_line, end_line;
        uint32_t prefix_end, prefix_hidden, first_hidden_row;
    };
    FoldRange* folds = nullptr;
    uint32_t fold_count = 0u;
    uint32_t fold_cap = 0u;
    bool wrap_folds_dirty = false;
    EditorCursor* extra_cursors = nullptr;
    uint32_t extra_cursor_count = 0u;
    uint32_t extra_cursor_cap = 0u;
    struct IndexedViewZone {
        CodeViewZone zone;
        uint32_t input_order;
        double prefix_height;
    };
    IndexedViewZone* view_zones = nullptr;
    uint32_t view_zone_count = 0u;
    uint32_t view_zone_cap = 0u;
    bool zone_heights_dirty = false;
    ResolvedViewZone* resolved_zones = nullptr;
    uint32_t resolved_zone_count = 0u;
    uint32_t resolved_zone_cap = 0u;
    Rect viewport_clip_rect = {};
    uint32_t resolved_frame = 0u;
    StoredInlayHint* inlay_hints = nullptr;
    uint32_t inlay_hint_count = 0u;
    uint32_t inlay_hint_cap = 0u;
    char* inlay_text_blob = nullptr;
    uint32_t inlay_text_cap = 0u;
    uint64_t inlay_layout_hash = 0u;
    bool wrap_inlays_dirty = false;
    CodeInlineHighlight* inline_highlights = nullptr;
    uint32_t inline_highlight_count = 0u;
    uint32_t inline_highlight_cap = 0u;
    CodeOverviewMarker* overview_markers = nullptr;
    uint32_t overview_marker_count = 0u;
    uint32_t overview_marker_cap = 0u;
    bool gutter_dragging = false;
    int32_t gutter_drag_anchor = -1;
    int32_t gutter_drag_end = -1;
    bool box_sel_active = false;
    uint32_t box_sel_anchor_line = 0u;
    float box_sel_anchor_x = 0.0f;
    bool minimap_dragging = false;
    EditorLexCache lex;
};
bool text_buffer_set_diagnostics(TextBuffer*, uint64_t, std::span<const TextDiagnostic>) noexcept;
namespace {
constexpr uint64_t kOpaqueTextBuffer = uint64_t{1} << 63u;

struct ChunkedText {
    TextChunkStore* store;
    uint64_t identity;
};

// Only C-owned opaque buffers can hold chunks. Public C++ buffers always have a byte gap.
ChunkedText* tb_chunks(const TextBuffer* b) noexcept {
    return b->cap == 0 ? reinterpret_cast<ChunkedText*>(b->data) : nullptr;
}

// The allocation trailer survives gap growth and distinguishes recycled TextBuffer addresses.
uint64_t tb_document_id(const TextBuffer* buffer) noexcept {
    if (const auto* chunks = tb_chunks(buffer)) return chunks->identity;
    uint64_t result;
    std::memcpy(&result, buffer->data + buffer->cap, sizeof(result));
    return result;
}
uint64_t tb_next_document_id(bool opaque) noexcept {
    static std::atomic<uint64_t> next_document_id{1u};
    return next_document_id.fetch_add(1u, std::memory_order_relaxed) | (opaque ? kOpaqueTextBuffer : 0u);
}
ChunkedText* tb_make_chunks(uint64_t identity) noexcept {
    auto* chunks = static_cast<ChunkedText*>(std::malloc(sizeof(ChunkedText)));
    if (!chunks) return nullptr;
    *chunks = {text_chunks_create(), identity};
    if (!chunks->store) {
        std::free(chunks);
        return nullptr;
    }
    return chunks;
}
void tb_free_chunks(ChunkedText* chunks) noexcept {
    text_chunks_destroy(chunks->store);
    std::free(chunks);
}
char* tb_allocate_bytes(uint32_t capacity, uint64_t document_id) noexcept {
    if constexpr (sizeof(size_t) == sizeof(uint32_t)) {
        if (capacity > SIZE_MAX - sizeof(document_id)) return nullptr;
    }
    auto* data = static_cast<char*>(std::malloc(size_t(capacity) + sizeof(document_id)));
    if (data) std::memcpy(data + capacity, &document_id, sizeof(document_id));
    return data;
}
uint32_t tb_len(const TextBuffer* b) noexcept {
    if (const auto* chunks = tb_chunks(b)) return text_chunks_size(chunks->store);
    return b->cap - (b->gap_end - b->gap_start);
}
uint32_t tb_lines(const TextBuffer* b) noexcept {
    if (const auto* chunks = tb_chunks(b)) return 1u + text_chunks_breaks(chunks->store);
    return b->line_cap - (b->line_gap_end - b->line_gap_start);
}
Str tb_span(const TextBuffer* b, uint32_t pos) noexcept {
    if (const auto* chunks = tb_chunks(b)) return text_chunks_span(chunks->store, pos);
    if (pos < b->gap_start) return {b->data + pos, b->gap_start - pos};
    const uint32_t physical = pos + (b->gap_end - b->gap_start);
    return {b->data + physical, b->cap - physical};
}
char tb_byte(const TextBuffer* b, uint32_t pos) noexcept {
    return tb_span(b, pos).chars[0];
}
char ed_ascii_lower(char ch) noexcept {
    return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
}
bool ed_is_ident_byte(char ch) noexcept {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}
EditorExtEntry* find_editor_ext(WindowUiState* ui, uint32_t editor_id) noexcept {
    for (uint32_t i = 0u; i < ui->editor_ext_count; ++i) {
        if (ui->editor_exts[i].editor_id == editor_id) return &ui->editor_exts[i];
    }
    return nullptr;
}
const EditorExtEntry* find_editor_ext_const(const WindowUiState* ui, uint32_t editor_id) noexcept {
    for (uint32_t i = 0u; i < ui->editor_ext_count; ++i) {
        if (ui->editor_exts[i].editor_id == editor_id) return &ui->editor_exts[i];
    }
    return nullptr;
}
EditorExtEntry* ensure_editor_ext(WindowUiState* ui, uint32_t editor_id) noexcept {
    if (EditorExtEntry* existing = find_editor_ext(ui, editor_id)) return existing;
    if (ui->editor_ext_count == ui->editor_ext_cap) {
        const uint32_t next_cap = ui->editor_ext_cap ? (ui->editor_ext_cap * 2u) : 8u;
        void* mem = std::realloc(ui->editor_exts, size_t(next_cap) * sizeof(EditorExtEntry));
        if (!mem) return nullptr;
        ui->editor_exts = static_cast<EditorExtEntry*>(mem);
        ui->editor_ext_cap = next_cap;
    }
    EditorExtEntry* slot = &ui->editor_exts[ui->editor_ext_count++];
    *slot = {};
    slot->editor_id = editor_id;
    return slot;
}
bool ed_assign_str(char** buf, uint32_t* len, uint32_t* cap, Str s) noexcept {
    if (!s.chars || s.length == 0u) {
        *len = 0u;
        if (*buf) (*buf)[0] = '\0';
        return true;
    }
    const uint32_t need = s.length + 1u;
    if (need > *cap) {
        uint32_t next_cap = *cap ? *cap : 64u;
        while (next_cap < need) next_cap *= 2u;
        char* mem = static_cast<char*>(std::realloc(*buf, next_cap));
        if (!mem) return false;
        *buf = mem;
        *cap = next_cap;
    }
    std::memcpy(*buf, s.chars, s.length);
    (*buf)[s.length] = '\0';
    *len = s.length;
    return true;
}
uint32_t ed_fold_lower_bound(const EditorExtEntry* ext, uint32_t line) noexcept {
    uint32_t lo = 0u, hi = ext->fold_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (ext->folds[mid].start_line < line) lo = mid + 1u;
        else hi = mid;
    }
    return lo;
}
void ed_update_fold_index(EditorExtEntry* ext, uint32_t first) noexcept {
    uint32_t end = first ? ext->folds[first - 1u].prefix_end : 0u;
    uint32_t hidden = first ? ext->folds[first - 1u].prefix_hidden : 0u;
    for (uint32_t i = first; i < ext->fold_count; ++i) {
        auto& fold = ext->folds[i];
        const uint32_t uncovered = std::max(end, fold.start_line);
        // Overlapping and adjacent folds share the same visible row boundary.
        fold.first_hidden_row = uncovered - hidden + 1u;
        end = std::max(uncovered, fold.end_line);
        hidden += end - uncovered;
        fold.prefix_end = end;
        fold.prefix_hidden = hidden;
    }
    ext->wrap_folds_dirty = true;
    ext->zone_heights_dirty = true;
}
bool ed_is_line_folded(const EditorExtEntry* ext, uint32_t line) noexcept {
    const uint32_t i = ext ? ed_fold_lower_bound(ext, line) : 0u;
    return i > 0u && line <= ext->folds[i - 1u].prefix_end;
}
bool ed_has_fold_start(const EditorExtEntry* ext, uint32_t line) noexcept {
    if (!ext) return false;
    const uint32_t i = ed_fold_lower_bound(ext, line);
    return i < ext->fold_count && ext->folds[i].start_line == line;
}
uint32_t ed_visible_row(const EditorExtEntry* ext, uint32_t line) noexcept {
    const uint32_t i = ext ? ed_fold_lower_bound(ext, line) : 0u;
    if (!i) return line;
    const auto& fold = ext->folds[i - 1u];
    const uint32_t tail = fold.prefix_end >= line ? fold.prefix_end - line + 1u : 0u;
    return line - (fold.prefix_hidden - tail);
}
uint32_t ed_document_line(const EditorExtEntry* ext, uint32_t row) noexcept {
    uint32_t lo = 0u, hi = ext ? ext->fold_count : 0u;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (ext->folds[mid].first_hidden_row <= row) lo = mid + 1u;
        else hi = mid;
    }
    return lo ? row + ext->folds[lo - 1u].prefix_hidden : row;
}
bool ed_reserve_cursors(EditorExtEntry* ext, uint32_t count) noexcept {
    if (count <= ext->extra_cursor_cap) return true;
    const uint32_t cap = std::max(count, ext->extra_cursor_cap ? ext->extra_cursor_cap * 2u : 8u);
    auto* cursors = static_cast<EditorCursor*>(std::realloc(ext->extra_cursors, size_t(cap) * sizeof(EditorCursor)));
    if (!cursors) return false;
    ext->extra_cursors = cursors;
    ext->extra_cursor_cap = cap;
    return true;
}
bool ed_append_cursor(EditorExtEntry* ext, EditorCursor cursor) noexcept {
    if (!ed_reserve_cursors(ext, ext->extra_cursor_count + 1u)) return false;
    ext->extra_cursors[ext->extra_cursor_count++] = cursor;
    return true;
}
void ed_update_zone_heights(EditorExtEntry* ext) noexcept {
    if (!ext || !ext->zone_heights_dirty) return;
    double height = 0.0;
    for (uint32_t i = 0u; i < ext->view_zone_count; ++i) {
        auto& entry = ext->view_zones[i];
        if (!ed_is_line_folded(ext, entry.zone.after_line)) height += double(entry.zone.height_px);
        entry.prefix_height = height;
    }
    ext->zone_heights_dirty = false;
}
uint32_t ed_zone_bound(const EditorExtEntry* ext, uint32_t line, bool include_above) noexcept {
    uint32_t lo = 0u, hi = ext ? ext->view_zone_count : 0u;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        const auto& zone = ext->view_zones[mid].zone;
        if (zone.after_line < line || (include_above && zone.after_line == line && zone.above_line)) lo = mid + 1u;
        else hi = mid;
    }
    return lo;
}
double ed_zone_prefix(const EditorExtEntry* ext, uint32_t end) noexcept {
    return end ? ext->view_zones[end - 1u].prefix_height : 0.0;
}
double ed_zones_above_line(const EditorExtEntry* ext, uint32_t line) noexcept {
    return ed_zone_prefix(ext, ed_zone_bound(ext, line, true)) - ed_zone_prefix(ext, ed_zone_bound(ext, line, false));
}
double ed_zones_after_line(const EditorExtEntry* ext, uint32_t line) noexcept {
    return ed_zone_prefix(ext, ed_zone_bound(ext, line + 1u, false)) - ed_zone_prefix(ext, ed_zone_bound(ext, line, true));
}
double ed_zones_before_line(const EditorExtEntry* ext, uint32_t line) noexcept {
    return ed_zone_prefix(ext, ed_zone_bound(ext, line, true));
}
double ed_zones_total_height(const EditorExtEntry* ext, uint32_t max_lines) noexcept {
    return ed_zone_prefix(ext, ed_zone_bound(ext, max_lines, false));
}
void ed_push_resolved_zone(EditorExtEntry* ext, uint32_t zone_id, uint32_t line_index, Rect screen_bounds) noexcept {
    if (!ext || zone_id == 0u) return;
    if (ext->resolved_zone_count == ext->resolved_zone_cap) {
        const uint32_t next_cap = ext->resolved_zone_cap ? (ext->resolved_zone_cap * 2u) : 8u;
        void* mem = std::realloc(ext->resolved_zones, size_t(next_cap) * sizeof(ResolvedViewZone));
        if (!mem) return;
        ext->resolved_zones = static_cast<ResolvedViewZone*>(mem);
        ext->resolved_zone_cap = next_cap;
    }
    ext->resolved_zones[ext->resolved_zone_count++] = {zone_id, line_index, screen_bounds};
}
bool ed_find_substr(const char* hay, uint32_t hay_len, const char* needle, uint32_t needle_len,
                    uint32_t start, bool case_sensitive, uint32_t* out_pos) noexcept {
    if (!hay || !needle || needle_len == 0u || start > hay_len || needle_len > hay_len - start) return false;
    const uint32_t last = hay_len - needle_len;
    const char n0 = case_sensitive ? needle[0] : ed_ascii_lower(needle[0]);
    for (uint32_t p = start; p <= last; ++p) {
        const char h0 = case_sensitive ? hay[p] : ed_ascii_lower(hay[p]);
        if (h0 != n0) continue;
        bool matched = true;
        for (uint32_t j = 1u; j < needle_len; ++j) {
            const char hc = case_sensitive ? hay[p + j] : ed_ascii_lower(hay[p + j]);
            const char nc = case_sensitive ? needle[j] : ed_ascii_lower(needle[j]);
            if (hc != nc) { matched = false; break; }
        }
        if (matched) {
            *out_pos = p;
            return true;
        }
    }
    return false;
}
uint32_t tb_start(const TextBuffer* b, uint32_t i) noexcept {
    if (const auto* chunks = tb_chunks(b)) return text_chunks_line_start(chunks->store, i);
    const uint32_t length = b->cap - (b->gap_end - b->gap_start);
    return i < b->line_gap_start ? b->line_data[i] : length - b->line_data[i + (b->line_gap_end - b->line_gap_start)];
}
uint32_t tb_clamp(const TextBuffer* b, uint32_t p) noexcept {
    const uint32_t length = tb_len(b);
    if (p >= length) return length;
    if (const auto* chunks = tb_chunks(b)) {
        while (p && (static_cast<uint8_t>(text_chunks_span(chunks->store, p).chars[0]) & 0xC0u) == 0x80u) --p;
        return p;
    }
    if(p < b->gap_start) return utf8_clamp_boundary(b->data,b->gap_start,p);
    return b->gap_start + utf8_clamp_boundary(b->data+b->gap_end,b->cap-b->gap_end,p-b->gap_start);
}
void tb_copy(const TextBuffer* b, uint32_t a, uint32_t z, char* out) noexcept {
    if (const auto* chunks = tb_chunks(b)) {
        text_chunks_copy(chunks->store, a, z, out);
        return;
    }
    const uint32_t split = a < b->gap_start ? (z < b->gap_start ? z : b->gap_start) : a;
    if(split>a) std::memcpy(out,b->data+a,split-a);
    const uint32_t gap = b->gap_end - b->gap_start;
    if(z>split) std::memcpy(out+(split-a),b->data+(split+gap),z-split);
}
bool tb_reserve(TextBuffer* b, uint32_t bytes, uint32_t lines) noexcept {
    if(bytes > b->cap) {
        const uint32_t cap = bytes > b->cap*2 ? bytes : b->cap*2;
        char* p = tb_allocate_bytes(cap, tb_document_id(b)); if(!p) return false;
        std::memcpy(p,b->data,b->gap_start);
        const uint32_t tail=b->cap-b->gap_end;
        std::memcpy(p+(cap-tail),b->data+b->gap_end,tail);
        std::free(b->data); b->data=p; b->gap_end=cap-tail; b->cap=cap;
    }
    if(lines > b->line_cap) {
        const uint32_t cap = lines > b->line_cap*2 ? lines : b->line_cap*2;
        auto* p=static_cast<uint32_t*>(std::malloc(size_t(cap)*sizeof(uint32_t))); if(!p) return false;
        std::memcpy(p,b->line_data,size_t(b->line_gap_start)*sizeof(uint32_t));
        const uint32_t tail=b->line_cap-b->line_gap_end;
        std::memcpy(p+(cap-tail),b->line_data+b->line_gap_end,size_t(tail)*sizeof(uint32_t));
        std::free(b->line_data); b->line_data=p; b->line_gap_end=cap-tail; b->line_cap=cap;
    }
    return true;
}
void tb_move(TextBuffer* b, uint32_t p) noexcept {
    const uint32_t len=tb_len(b);
    if(p < b->gap_start) {
        while(b->line_gap_start>1 && b->line_data[b->line_gap_start-1]>p) {
            const uint32_t v=b->line_data[--b->line_gap_start]; b->line_data[--b->line_gap_end]=len-v;
        }
        const uint32_t n=b->gap_start-p;
        std::memmove(b->data+(b->gap_end-n),b->data+p,n); b->gap_end-=n;
    } else {
        while(b->line_gap_end<b->line_cap && len-b->line_data[b->line_gap_end]<=p) {
            const uint32_t v=len-b->line_data[b->line_gap_end++]; b->line_data[b->line_gap_start++]=v;
        }
        const uint32_t n=p-b->gap_start;
        std::memmove(b->data+b->gap_start,b->data+b->gap_end,n); b->gap_end+=n;
    }
    b->gap_start=p;
}
struct ChunkEdit {
    ChunkedText* chunks;
    TextChunkNode* root;
};

bool tb_uses_chunks(const TextBuffer* b, uint32_t length) noexcept {
    return tb_chunks(b) || (length >= kTextChunkDocumentThreshold && (tb_document_id(b) & kOpaqueTextBuffer));
}
void tb_discard_chunks(const TextBuffer* b, ChunkEdit edit) noexcept {
    text_chunks_release(edit.chunks->store, edit.root);
    if (b->cap) tb_free_chunks(edit.chunks);
}
bool tb_stage_chunks(const TextBuffer* b, ChunkEdit& edit, bool copy_previous = true) noexcept {
    if (auto* chunks = tb_chunks(b)) {
        edit = {chunks, text_chunks_acquire(chunks->store)};
        return true;
    }
    edit = {tb_make_chunks(tb_document_id(b)), nullptr};
    if (!edit.chunks) return false;
    if (!copy_previous) return true;
    if (!text_chunks_replace(edit.chunks->store, edit.root, 0u, 0u, {b->data, b->gap_start}) ||
        !text_chunks_replace(edit.chunks->store, edit.root, b->gap_start, b->gap_start,
                             {b->data + b->gap_end, b->cap - b->gap_end})) {
        tb_discard_chunks(b, edit);
        return false;
    }
    return true;
}
void tb_commit_chunks(TextBuffer* b, ChunkEdit edit) noexcept {
    text_chunks_commit(edit.chunks->store, edit.root);
    if (b->cap) {
        std::free(b->data);
        std::free(b->line_data);
        b->data = reinterpret_cast<char*>(edit.chunks);
        b->cap = b->gap_start = b->gap_end = 0u;
        b->line_data = nullptr;
        b->line_cap = b->line_gap_start = b->line_gap_end = 0u;
    }
}
constexpr uint32_t kEditorUndoEntries = 1024u;
constexpr uint32_t kEditorUndoBytes = 4u * 1024u * 1024u;
struct BatchPart { uint32_t start, removed, inserted, offset; };
// Copy selections after the patch bytes so they move and expire with the undo entry.
struct MultiUndoSnap {
    uint32_t editor_id;
    EditorCursor before, after;
    std::span<const EditorCursor> before_extra, after_extra;
};

bool tb_prepare_undo(TextBuffer* b, uint32_t bytes) noexcept {
    const uint32_t count = b->undo_cursor;
    const uint32_t used = count < b->undo_count ? b->undo_ops[count].blob : b->undo_blob_used;
    if (count == b->undo_cap && count < kEditorUndoEntries) {
        const uint32_t cap = count ? count * 2u : 16u;
        auto* ops = static_cast<TextBufferEdit*>(std::realloc(b->undo_ops, cap * sizeof(TextBufferEdit)));
        if (!ops) return false;
        b->undo_ops = ops;
        b->undo_cap = cap;
    }
    const uint32_t needed = std::min(kEditorUndoBytes, used + bytes);
    if (!b->undo_blob || needed > b->undo_blob_cap) {
        uint32_t cap = b->undo_blob_cap ? b->undo_blob_cap : 256u;
        while (cap < needed) cap *= 2u;
        char* blob = static_cast<char*>(std::realloc(b->undo_blob, cap));
        if (!blob) return false;
        b->undo_blob = blob;
        b->undo_blob_cap = cap;
    }
    uint32_t drop = 0, skipped = 0;
    while (count - drop == kEditorUndoEntries || used - skipped > kEditorUndoBytes - bytes) {
        const auto& op = b->undo_ops[drop++];
        skipped = op.blob + op.removed + op.inserted + op.batch_count * static_cast<uint32_t>(sizeof(BatchPart)) +
                  (op.before_extra_count + op.after_extra_count) * static_cast<uint32_t>(sizeof(EditorCursor));
    }
    b->undo_blob_used = used - skipped;
    b->undo_count = b->undo_cursor = count - drop;
    if (drop) {
        std::memmove(b->undo_blob, b->undo_blob + skipped, b->undo_blob_used);
        std::memmove(b->undo_ops, b->undo_ops + drop, b->undo_count * sizeof(TextBufferEdit));
        for (uint32_t i = 0; i < b->undo_count; ++i) b->undo_ops[i].blob -= skipped;
    }
    return true;
}
}
uint32_t text_buffer_byte_length(const TextBuffer* b) noexcept { return b && b->data ? tb_len(b) : 0; }
uint32_t text_buffer_line_count(const TextBuffer* b) noexcept { return b && b->data ? tb_lines(b) : 0; }
void free_text_buffer(TextBuffer* b) noexcept {
    if(!b) return;
    if (auto* chunks = tb_chunks(b)) tb_free_chunks(chunks);
    else { std::free(b->data); std::free(b->line_data); }
    std::free(b->undo_ops); std::free(b->undo_blob);
    std::free(b->diagnostics); *b={};
}
void text_buffer_clear_undo(TextBuffer* b) noexcept { if(b) b->undo_count=b->undo_cursor=b->undo_blob_used=0; }
namespace {
bool tb_init(TextBuffer* b, Str s, uint32_t cap, bool opaque) noexcept {
    if(!b || b->data || (!s.chars && s.length) || s.length>0x7FFFFFFFu) return false;
    const uint64_t document_id = tb_next_document_id(opaque);
    if (opaque && s.length >= kTextChunkDocumentThreshold) {
        auto* chunks = tb_make_chunks(document_id);
        if (!chunks) return false;
        TextBuffer v = {};
        v.data = reinterpret_cast<char*>(chunks);
        *b = v;
        if (text_buffer_replace(b, 0u, 0u, s, false)) return true;
        free_text_buffer(b);
        return false;
    }
    TextBuffer v={}; v.cap=cap>4096?cap:4096; v.gap_end=v.cap;
    v.line_cap=64; v.line_gap_end=64;
    v.data = tb_allocate_bytes(v.cap, document_id);
    v.line_data=static_cast<uint32_t*>(std::malloc(size_t(v.line_cap)*sizeof(uint32_t)));
    if(!v.data || !v.line_data) { free_text_buffer(&v); return false; }
    v.line_data[0]=0; v.line_gap_start=1; *b=v;
    if(!text_buffer_replace(b,0,0,s,false)) {free_text_buffer(b);return false;} return true;
}
}
bool init_text_buffer(TextBuffer* b, Str s, uint32_t cap) noexcept {
    return tb_init(b, s, cap, false);
}
bool init_opaque_text_buffer(TextBuffer* b, Str s, uint32_t cap) noexcept {
    return tb_init(b, s, cap, true);
}
bool text_buffer_set(TextBuffer* b, Str s) noexcept {
    if(!b || !b->data) return false;
    if(!text_buffer_replace(b,0,tb_len(b),s,false)) return false;
    text_buffer_clear_undo(b); return true;
}
uint32_t text_buffer_line_start(const TextBuffer* b, uint32_t i) noexcept {
    return b && b->data ? tb_start(b,i<tb_lines(b)?i:tb_lines(b)-1) : 0;
}
uint32_t text_buffer_line_end(const TextBuffer* b, uint32_t i) noexcept {
    if(!b || !b->data) return 0;
    i=i<tb_lines(b)?i:tb_lines(b)-1;
    return i+1<tb_lines(b)?tb_start(b,i+1)-1:tb_len(b);
}
uint32_t text_buffer_copy_range(const TextBuffer* b,uint32_t a,uint32_t z,char* out,uint32_t cap) noexcept {
    if(!b || !b->data || !out || !cap) return 0;
    a=tb_clamp(b,a);z=tb_clamp(b,z);if(z<a)z=a;
    if(z-a>cap)z=tb_clamp(b,a+cap);
    tb_copy(b,a,z,out);return z-a;
}
Str text_buffer_line(const TextBuffer* b,uint32_t i,Arena* scratch) noexcept {
    if(!b || !b->data || i>=tb_lines(b))return {};
    const uint32_t a=tb_start(b,i),z=text_buffer_line_end(b,i);
    if (b->cap && a == z && a == b->gap_start) return {b->data + a, 0u};
    const Str span = tb_span(b, a);
    if (span.length >= z - a) return {span.chars, z - a};
    if (!scratch) {
        if (auto* ctx = current_context()) scratch = &ctx->frame_arena;
        else if (const auto* chunks = tb_chunks(b)) return text_chunks_borrow(chunks->store, a, z);
        else return {};
    }
    char* p=scratch->alloc<char>(size_t(z-a)+1);if(!p)return {};
    tb_copy(b,a,z,p);p[z-a]=0;return {p,z-a};
}
TextLineCol text_buffer_line_col(const TextBuffer* b,uint32_t p) noexcept {
    if(!b || !b->data) { return {}; } p=tb_clamp(b,p);
    if (const auto* chunks = tb_chunks(b)) {
        const uint32_t line = text_chunks_line_at(chunks->store, p);
        return {line, p - text_chunks_line_start(chunks->store, line)};
    }
    uint32_t lo=0,hi=tb_lines(b);
    while(lo+1<hi){const uint32_t m=lo+(hi-lo)/2;if(tb_start(b,m)<=p)lo=m;else hi=m;}
    return {lo,p-tb_start(b,lo)};
}
uint32_t text_buffer_byte_offset(const TextBuffer* b,uint32_t i,uint32_t col) noexcept {
    if(!b || !b->data) { return 0; } i=i<tb_lines(b)?i:tb_lines(b)-1;
    const uint32_t a=tb_start(b,i),n=text_buffer_line_end(b,i)-a;return tb_clamp(b,a+(col<n?col:n));
}
namespace {
// Each side of the gap ends on a scalar boundary. Walk the two physical
// spans without materializing the line in an arena.
uint32_t tb_walk_utf16(const TextBuffer* b, uint32_t start, uint32_t end, uint32_t limit, uint32_t& units) noexcept {
    uint32_t byte = start;
    units = 0u;
    while (byte < end && units < limit) {
        const Str span = tb_span(b, byte);
        const char* p = span.chars;
        const char* last = p + std::min(end - byte, span.length);
        while (p != last) {
            // An edit can complete a UTF-8 scalar across two chunks.
            if (tb_chunks(b) && static_cast<uint8_t>(*p) >= 0xC0u &&
                last - p < 4 && end - byte > static_cast<uint32_t>(last - p)) {
                char scalar[4];
                const uint32_t count = std::min(end - byte, 4u);
                tb_copy(b, byte, byte + count, scalar);
                const char* next = scalar;
                const uint32_t width = next_utf8_codepoint(next, scalar + count) > 0xffffu ? 2u : 1u;
                if (width > limit - units) return byte;
                units += width;
                const uint32_t taken = static_cast<uint32_t>(next - scalar);
                byte += taken;
                if (units == limit) return byte;
                if (taken >= static_cast<uint32_t>(last - p)) break;
                p += taken;
                continue;
            }
            const char* prev = p;
            const uint32_t width = next_utf8_codepoint(p, last) > 0xffffu ? 2u : 1u;
            if (width > limit - units) return byte;
            units += width;
            byte += static_cast<uint32_t>(p - prev);
            if (units == limit) return byte;
        }
    }
    return byte;
}
}

TextUtf16Position text_buffer_utf16_position(const TextBuffer* b, uint32_t byte) noexcept {
    if (!b || !b->data) return {};
    const auto lc = text_buffer_line_col(b, byte);
    const uint32_t start = tb_start(b, lc.line);
    uint32_t units;
    tb_walk_utf16(b, start, start + lc.col_byte, UINT32_MAX, units);
    return {lc.line, units};
}

uint32_t text_buffer_byte_from_utf16(const TextBuffer* b, TextUtf16Position position) noexcept {
    if (!b || !b->data) return 0u;
    if (position.line >= tb_lines(b)) return tb_len(b);
    uint32_t units;
    return tb_walk_utf16(b, tb_start(b, position.line), text_buffer_line_end(b, position.line), position.character, units);
}

uint64_t text_buffer_revision(const TextBuffer* b) noexcept { return b && b->data ? b->version : 0u; }

bool text_buffer_set_diagnostics(TextBuffer* b, uint64_t revision,
                                 std::span<const TextDiagnostic> diagnostics) noexcept {
    if (!b || !b->data || b->version != revision || diagnostics.size() > 65536u) return false;
    constexpr size_t kMaxDiagnosticMessageBytes = 4u * 1024u * 1024u;
    size_t msg_bytes = 0u;
    for (const auto& d : diagnostics) {
        if (d.byte_start > d.byte_end || d.byte_end > tb_len(b) ||
            tb_clamp(b, d.byte_start) != d.byte_start || tb_clamp(b, d.byte_end) != d.byte_end ||
            static_cast<uint8_t>(d.severity) > static_cast<uint8_t>(TextDiagnosticSeverity::Hint) ||
            (!d.message.chars && d.message.length) ||
            d.message.length > kMaxDiagnosticMessageBytes - msg_bytes) return false;
        msg_bytes += d.message.length;
    }
    TextDiagnostic* copy = nullptr;
    if (!diagnostics.empty()) {
        const uint32_t n = static_cast<uint32_t>(diagnostics.size());
        const size_t array_bytes = diagnostics.size_bytes();
        const size_t index_bytes = size_t(n) * 2u * sizeof(uint32_t);
        char* raw = static_cast<char*>(std::malloc(array_bytes + index_bytes + msg_bytes));
        if (!raw) return false;
        copy = reinterpret_cast<TextDiagnostic*>(raw);
        auto* sorted_idx = reinterpret_cast<uint32_t*>(raw + array_bytes);
        auto* prefix_max_end = sorted_idx + n;
        char* msg_dst = raw + array_bytes + index_bytes;
        for (uint32_t i = 0u; i < n; ++i) {
            copy[i] = diagnostics[i];
            sorted_idx[i] = i;
            if (diagnostics[i].message.length > 0u) {
                std::memcpy(msg_dst, diagnostics[i].message.chars, diagnostics[i].message.length);
                copy[i].message = {msg_dst, diagnostics[i].message.length};
                msg_dst += diagnostics[i].message.length;
            } else {
                copy[i].message = {};
            }
        }
        std::sort(sorted_idx, sorted_idx + n, [&](uint32_t a, uint32_t b_idx) noexcept {
            if (copy[a].byte_start != copy[b_idx].byte_start) {
                return copy[a].byte_start < copy[b_idx].byte_start;
            }
            return a < b_idx;
        });
        uint32_t run_max = 0u;
        for (uint32_t i = 0u; i < n; ++i) {
            const uint32_t e = copy[sorted_idx[i]].byte_end;
            if (e > run_max) run_max = e;
            prefix_max_end[i] = run_max;
        }
    }
    std::free(b->diagnostics);
    b->diagnostics = copy;
    b->diagnostic_count = static_cast<uint32_t>(diagnostics.size());
    b->diagnostic_capacity = b->diagnostic_count;
    b->diagnostics_revision = revision;
    return true;
}

void text_buffer_clear_diagnostics(TextBuffer* b) noexcept {
    if (!b) return;
    std::free(b->diagnostics);
    b->diagnostics = nullptr;
    b->diagnostic_count = b->diagnostic_capacity = 0u;
    b->diagnostics_revision = 0u;
}

namespace {
uint32_t tb_scan_literal(const TextBuffer* buf, Str needle, uint32_t pos, bool case_sensitive, bool whole_word,
                         TextSearchMatch* out_matches, uint32_t limit) noexcept {
    const uint32_t total = tb_len(buf);
    if (!limit || pos > total || needle.length > total - pos) return 0u;
    const uint32_t last = total - needle.length;
    const char first = case_sensitive ? needle.chars[0] : ed_ascii_lower(needle.chars[0]);
    const bool fold_first = !case_sensitive && first >= 'a' && first <= 'z';
    const uint64_t repeated_first = UINT64_C(0x0101010101010101) * static_cast<unsigned char>(first);
    uint64_t folded_needle = 0u;
    uint64_t compare_mask = 0u;
    const uint32_t prefix = std::min(needle.length, static_cast<uint32_t>(sizeof(uint64_t)));
    if (!case_sensitive) {
        // Only ASCII letters may differ in the case bit.
        std::memcpy(&folded_needle, needle.chars, prefix);
        auto* mask_bytes = reinterpret_cast<unsigned char*>(&compare_mask);
        for (uint32_t i = 0u; i < prefix; ++i) {
            const char ch = ed_ascii_lower(needle.chars[i]);
            mask_bytes[i] = ch >= 'a' && ch <= 'z' ? 0xDFu : 0xFFu;
        }
    }
    const auto matches = [&](const char* bytes, uint32_t from, uint32_t count) noexcept {
        if (case_sensitive) return std::memcmp(bytes, needle.chars + from, count) == 0;
        for (uint32_t i = 0u; i < count; ++i) {
            if (ed_ascii_lower(bytes[i]) != ed_ascii_lower(needle.chars[from + i])) return false;
        }
        return true;
    };
    uint32_t found = 0u;
    while (pos <= last) {
        const Str span = tb_span(buf, pos);
        const uint32_t count = std::min(span.length, last - pos + 1u);
        uint32_t at = 0u;
        while (at < count) {
            if (!fold_first) {
                const auto* hit = static_cast<const char*>(std::memchr(span.chars + at, first, count - at));
                if (!hit) break;
                at = static_cast<uint32_t>(hit - span.chars);
            } else {
                constexpr uint64_t low_bits = UINT64_C(0x7F7F7F7F7F7F7F7F);
                constexpr uint64_t high_bits = UINT64_C(0x8080808080808080);
                while (count - at >= sizeof(uint64_t)) {
                    uint64_t bytes;
                    std::memcpy(&bytes, span.chars + at, sizeof(bytes));
                    const uint64_t different = (bytes | UINT64_C(0x2020202020202020)) ^ repeated_first;
                    // Set each byte's high bit when its folded value matches.
                    const uint64_t equal = ~(((different & low_bits) + low_bits) | different) & high_bits;
                    if (equal) {
                        if constexpr (std::endian::native == std::endian::little) {
                            at += static_cast<uint32_t>(std::countr_zero(equal)) / 8u;
                        } else {
                            at += static_cast<uint32_t>(std::countl_zero(equal)) / 8u;
                        }
                        break;
                    }
                    at += sizeof(bytes);
                }
                while (at < count && (static_cast<unsigned char>(span.chars[at]) | 0x20u) !=
                       static_cast<unsigned char>(first)) ++at;
                if (at == count) break;
            }
            const uint32_t start = pos + at;
            if (whole_word && start > 0u &&
                ed_is_ident_byte(at ? span.chars[at - 1u] : tb_byte(buf, start - 1u))) {
                ++at;
                continue;
            }
            uint32_t checked = 1u;
            if (!case_sensitive && span.length - at >= sizeof(uint64_t)) {
                uint64_t bytes;
                std::memcpy(&bytes, span.chars + at, sizeof(bytes));
                if (((bytes ^ folded_needle) & compare_mask) != 0u) {
                    ++at;
                    continue;
                }
                checked = prefix;
            }
            const uint32_t head = std::min(needle.length, span.length - at);
            if (checked == head || matches(span.chars + at + checked, checked, head - checked)) {
                uint32_t done = head;
                while (done < needle.length) {
                    const Str tail = tb_span(buf, start + done);
                    const uint32_t take = std::min(needle.length - done, tail.length);
                    if (!matches(tail.chars, done, take)) break;
                    done += take;
                }
                const uint32_t end = start + needle.length;
                if (done == needle.length && (!whole_word || end == total ||
                    !ed_is_ident_byte(at + needle.length < span.length ? span.chars[at + needle.length] : tb_byte(buf, end)))) {
                    if (out_matches) out_matches[found] = {start, end};
                    if (++found == limit) return found;
                    at += needle.length;
                    continue;
                }
            }
            ++at;
        }
        pos += std::max(count, at);
    }
    return found;
}
}

bool text_buffer_find(const TextBuffer* buf, Str needle, uint32_t start_byte, bool case_sensitive,
                      bool whole_word, TextSearchMatch* out_match) noexcept {
    if (!buf || !buf->data || !needle.chars || needle.length == 0u) return false;
    return tb_scan_literal(buf, needle, start_byte, case_sensitive, whole_word, out_match, 1u) != 0u;
}

uint32_t text_buffer_find_all(const TextBuffer* buf, Str needle, bool case_sensitive, bool whole_word,
                             TextSearchMatch* out_matches, uint32_t max_matches) noexcept {
    if (!buf || !buf->data || !needle.chars || needle.length == 0u) return 0u;
    const uint32_t limit = out_matches ? max_matches : UINT32_MAX;
    return tb_scan_literal(buf, needle, 0u, case_sensitive, whole_word, out_matches, limit);
}

namespace {
struct TbRegexCtx {
    static constexpr uint32_t kMaxSteps = 65536u;
    static constexpr uint32_t kMaxRepeat = 4096u;
    static constexpr uint32_t kMaxCaptures = 9u;
    struct Capture {
        uint32_t start = UINT32_MAX;
        uint32_t end = UINT32_MAX;
    };
    const TextBuffer* buf = nullptr;
    uint32_t total = 0u;
    bool case_sensitive = false;
    uint32_t steps = 0u;
    Str span = {};
    uint32_t span_start = 0u;
    Capture captures[kMaxCaptures] = {};
    uint32_t capture_count = 0u;
};
struct TbReCp {
    uint32_t cp = 0u;
    uint32_t next_pos = 0u;
};
void tb_re_seek(TbRegexCtx& r, uint32_t pos) noexcept {
    if (pos - r.span_start >= r.span.length) {
        r.span = tb_span(r.buf, pos);
        r.span_start = pos;
    }
}
char tb_re_byte(TbRegexCtx& r, uint32_t pos) noexcept {
    tb_re_seek(r, pos);
    return r.span.chars[pos - r.span_start];
}
TbReCp tb_re_decode_at(TbRegexCtx& r, uint32_t pos) noexcept {
    if (pos >= r.total) return {0u, r.total};
    tb_re_seek(r, pos);
    const uint32_t off = pos - r.span_start;
    const uint32_t avail = r.span.length - off;
    if (avail >= 4u || pos + avail >= r.total) {
        const char* p = r.span.chars + off;
        const char* start = p;
        const uint32_t cp = next_utf8_codepoint(p, start + avail);
        return {cp, pos + static_cast<uint32_t>(p - start)};
    }
    char tmp[4] = {};
    const uint32_t n = std::min(4u, r.total - pos);
    for (uint32_t i = 0u; i < n; ++i) tmp[i] = tb_re_byte(r, pos + i);
    const char* p = tmp;
    const uint32_t cp = next_utf8_codepoint(p, tmp + n);
    return {cp, pos + static_cast<uint32_t>(p - tmp)};
}
uint32_t tb_re_prev_cp_start(TbRegexCtx& r, uint32_t pos) noexcept {
    if (pos == 0u) return 0u;
    uint32_t p = pos - 1u;
    while (p > 0u && (pos - p) < 4u && (static_cast<uint8_t>(tb_re_byte(r, p)) & 0xC0u) == 0x80u) {
        --p;
    }
    return p;
}
uint32_t tb_re_prev_cp(TbRegexCtx& r, uint32_t pos) noexcept {
    return pos > 0u ? tb_re_decode_at(r, tb_re_prev_cp_start(r, pos)).cp : 0u;
}
TbReCp tb_re_pat_decode(const char* pat, uint32_t p, uint32_t pend) noexcept {
    if (p >= pend) return {0u, pend};
    const char* ptr = pat + p;
    const uint32_t cp = next_utf8_codepoint(ptr, pat + pend);
    return {cp, static_cast<uint32_t>(ptr - pat)};
}
bool tb_re_next_literal(TbRegexCtx& r, uint32_t& pos, char literal) noexcept {
    while (pos < r.total) {
        tb_re_seek(r, pos);
        const uint32_t offset = pos - r.span_start;
        const auto* start = r.span.chars + offset;
        if (*start == literal) return true;
        const auto* hit = static_cast<const char*>(std::memchr(start + 1u, literal, r.span.length - offset - 1u));
        if (hit) {
            pos = r.span_start + static_cast<uint32_t>(hit - r.span.chars);
            return true;
        }
        pos = r.span_start + r.span.length;
    }
    return false;
}
uint32_t tb_re_fold_cp(uint32_t cp) noexcept {
    if (cp >= 'A' && cp <= 'Z') return cp + ('a' - 'A');
    if ((cp >= 0x00C0u && cp <= 0x00D6u) || (cp >= 0x00D8u && cp <= 0x00DEu)) return cp + 0x20u;
    return cp;
}
bool tb_re_cp_eq(uint32_t a, uint32_t b, bool cs) noexcept {
    return cs ? (a == b) : (tb_re_fold_cp(a) == tb_re_fold_cp(b));
}
bool tb_re_cp_is_word(uint32_t cp) noexcept {
    if (cp < 0x80u) return ed_is_ident_byte(static_cast<char>(cp));
    const uint8_t cls = utf8_char_class(cp);
    return cls == 1u || cls == 4u || cls == 5u || cls == 6u || cls == 7u;
}
bool tb_re_cp_is_space(uint32_t cp) noexcept {
    return cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n' || cp == '\f' || cp == '\v' ||
           cp == 0x00A0u || cp == 0x3000u;
}
bool tb_re_at_word_boundary(TbRegexCtx& r, uint32_t pos) noexcept {
    const bool left_w = pos > 0u && tb_re_cp_is_word(tb_re_prev_cp(r, pos));
    const bool right_w = pos < r.total && tb_re_cp_is_word(tb_re_decode_at(r, pos).cp);
    return left_w != right_w;
}
bool tb_re_match_escape(uint32_t esc, uint32_t ch, bool cs) noexcept {
    switch (esc) {
        case 'd': return ch >= '0' && ch <= '9';
        case 'D': return !(ch >= '0' && ch <= '9');
        case 'w': return tb_re_cp_is_word(ch);
        case 'W': return !tb_re_cp_is_word(ch);
        case 's': return tb_re_cp_is_space(ch);
        case 'S': return !tb_re_cp_is_space(ch);
        case 't': return ch == '\t';
        case 'n': return ch == '\n';
        case 'r': return ch == '\r';
        case 'f': return ch == '\f';
        case 'v': return ch == '\v';
        default:  return tb_re_cp_eq(esc, ch, cs);
    }
}
bool tb_re_match_class(const char* pat, uint32_t p0, uint32_t p1, uint32_t ch, bool cs) noexcept {
    uint32_t i = p0;
    bool neg = false;
    if (i < p1 && pat[i] == '^') { neg = true; ++i; }
    bool matched = false;
    while (i < p1) {
        if (pat[i] == '\\' && i + 1u < p1) {
            const TbReCp esc = tb_re_pat_decode(pat, i + 1u, p1);
            if (tb_re_match_escape(esc.cp, ch, cs)) matched = true;
            i = esc.next_pos;
            continue;
        }
        const TbReCp first = tb_re_pat_decode(pat, i, p1);
        if (first.next_pos + 1u < p1 && pat[first.next_pos] == '-' && pat[first.next_pos + 1u] != ']') {
            uint32_t hi_pos = first.next_pos + 1u;
            TbReCp second = {};
            if (pat[hi_pos] == '\\' && hi_pos + 1u < p1) {
                second = tb_re_pat_decode(pat, hi_pos + 1u, p1);
            } else {
                second = tb_re_pat_decode(pat, hi_pos, p1);
            }
            const uint32_t lo = cs ? first.cp : tb_re_fold_cp(first.cp);
            const uint32_t hi = cs ? second.cp : tb_re_fold_cp(second.cp);
            const uint32_t c = cs ? ch : tb_re_fold_cp(ch);
            if (c >= lo && c <= hi) matched = true;
            i = second.next_pos;
        } else {
            if (tb_re_cp_eq(first.cp, ch, cs)) matched = true;
            i = first.next_pos;
        }
    }
    return neg ? !matched : matched;
}
uint32_t tb_re_find_group_end(const char* pat, uint32_t p, uint32_t pend) noexcept {
    uint32_t depth = 0u;
    bool in_cls = false;
    for (uint32_t i = p; i < pend; ++i) {
        if (pat[i] == '\\' && i + 1u < pend) { ++i; continue; }
        if (in_cls) { if (pat[i] == ']') in_cls = false; continue; }
        if (pat[i] == '[') {
            in_cls = true;
            if (i + 1u < pend && pat[i + 1u] == '^') ++i;
            if (i + 1u < pend && pat[i + 1u] == ']') ++i;
            continue;
        }
        if (pat[i] == '(') ++depth;
        else if (pat[i] == ')') {
            if (depth == 0u) return i;
            --depth;
        }
    }
    return pend;
}
int8_t tb_re_capture_index(const char* pat, uint32_t open_pos) noexcept {
    if (pat[open_pos + 1u] == '?' && pat[open_pos + 2u] == ':') return -1;
    uint32_t idx = 0u;
    bool in_cls = false;
    for (uint32_t i = 0u; i < open_pos; ++i) {
        if (pat[i] == '\\' && i + 1u < open_pos) { ++i; continue; }
        if (in_cls) { if (pat[i] == ']') in_cls = false; continue; }
        if (pat[i] == '[') {
            in_cls = true;
            if (i + 1u < open_pos && pat[i + 1u] == '^') ++i;
            if (i + 1u < open_pos && pat[i + 1u] == ']') ++i;
            continue;
        }
        if (pat[i] == '(') {
            if (!(i + 2u < open_pos && pat[i + 1u] == '?' && pat[i + 2u] == ':')) {
                ++idx;
            }
        }
    }
    return (idx < TbRegexCtx::kMaxCaptures) ? static_cast<int8_t>(idx) : int8_t(-1);
}
bool tb_re_parse_quant(
    const char* pat,
    uint32_t q_pos,
    uint32_t pend,
    uint32_t* out_min,
    uint32_t* out_max,
    bool* out_lazy,
    uint32_t* out_next_p) noexcept
{
    *out_min = 1u;
    *out_max = 1u;
    *out_lazy = false;
    *out_next_p = q_pos;
    if (q_pos >= pend) return false;
    bool has = false;
    uint32_t np = q_pos;
    if (pat[q_pos] == '*') {
        *out_min = 0u; *out_max = TbRegexCtx::kMaxRepeat; np = q_pos + 1u; has = true;
    } else if (pat[q_pos] == '+') {
        *out_min = 1u; *out_max = TbRegexCtx::kMaxRepeat; np = q_pos + 1u; has = true;
    } else if (pat[q_pos] == '?') {
        *out_min = 0u; *out_max = 1u; np = q_pos + 1u; has = true;
    } else if (pat[q_pos] == '{') {
        uint32_t i = q_pos + 1u;
        uint32_t lo = 0u;
        bool has_lo = false;
        while (i < pend && pat[i] >= '0' && pat[i] <= '9') {
            has_lo = true;
            if (lo < TbRegexCtx::kMaxRepeat) lo = std::min(TbRegexCtx::kMaxRepeat, lo * 10u + static_cast<uint32_t>(pat[i] - '0'));
            ++i;
        }
        if (has_lo && i < pend) {
            if (pat[i] == '}') {
                *out_min = lo; *out_max = lo; np = i + 1u; has = true;
            } else if (pat[i] == ',') {
                ++i;
                if (i < pend && pat[i] == '}') {
                    *out_min = lo; *out_max = TbRegexCtx::kMaxRepeat; np = i + 1u; has = true;
                } else {
                    uint32_t hi = 0u;
                    bool has_hi = false;
                    while (i < pend && pat[i] >= '0' && pat[i] <= '9') {
                        has_hi = true;
                        if (hi < TbRegexCtx::kMaxRepeat) hi = std::min(TbRegexCtx::kMaxRepeat, hi * 10u + static_cast<uint32_t>(pat[i] - '0'));
                        ++i;
                    }
                    if (has_hi && i < pend && pat[i] == '}') {
                        *out_min = lo; *out_max = hi; np = i + 1u; has = true;
                    }
                }
            }
        }
    }
    if (has && np < pend && pat[np] == '?') {
        *out_lazy = true;
        ++np;
    }
    *out_next_p = np;
    return has;
}

struct TbReCont {
    enum class Kind : uint8_t { Seq, CloseCap, GroupRep };
    Kind kind = Kind::Seq;
    uint32_t p = 0u;
    uint32_t pend = 0u;
    int8_t cap_idx = -1;
    uint32_t cap_start = 0u;
    uint32_t inner_a = 0u;
    uint32_t inner_b = 0u;
    uint32_t min_rep = 0u;
    uint32_t max_rep = 0u;
    uint32_t count = 0u;
    uint32_t prev_pos = 0u;
    uint32_t outer_group_depth = 0u;
    bool lazy = false;
    const TbReCont* next = nullptr;
};

constexpr uint32_t kTbReMaxGroupDepth = 32u;
constexpr uint32_t kTbReMaxCallDepth = 256u;

struct TbReSpan {
    uint32_t a = 0u;
    uint32_t b = 0u;
};

bool tb_re_collect_flat_alts(
    const char* pat,
    uint32_t a,
    uint32_t b,
    TbReSpan* stack_buf,
    uint32_t stack_cap,
    TbReSpan** out_alts,
    TbReSpan** out_heap,
    uint32_t* out_count) noexcept
{
    uint32_t count = 0u;
    TbReSpan* arr = stack_buf;
    TbReSpan* heap = nullptr;
    uint32_t cap = stack_cap;
    auto push_span = [&](uint32_t s0, uint32_t s1) noexcept -> bool {
        if (count >= cap) {
            const uint32_t next_cap = cap * 2u;
            auto* grown = static_cast<TbReSpan*>(std::malloc(size_t(next_cap) * sizeof(TbReSpan)));
            if (!grown) return false;
            std::memcpy(grown, arr, size_t(count) * sizeof(TbReSpan));
            std::free(heap);
            heap = grown;
            arr = heap;
            cap = next_cap;
        }
        arr[count++] = TbReSpan{ s0, s1 };
        return true;
    };
    uint32_t seg = a;
    uint32_t i = a;
    while (i < b) {
        const char ch = pat[i];
        if (ch == '\\' && i + 1u < b) {
            i = tb_re_pat_decode(pat, i + 1u, b).next_pos;
            continue;
        }
        if (ch == '[') {
            uint32_t cl = i + 1u;
            if (cl < b && pat[cl] == '^') ++cl;
            if (cl < b && pat[cl] == ']') ++cl;
            while (cl < b && pat[cl] != ']') {
                if (pat[cl] == '\\' && cl + 1u < b) cl = tb_re_pat_decode(pat, cl + 1u, b).next_pos;
                else cl = tb_re_pat_decode(pat, cl, b).next_pos;
            }
            i = (cl < b && pat[cl] == ']') ? (cl + 1u) : (i + 1u);
            continue;
        }
        if (ch == '|') {
            if (!push_span(seg, i)) { std::free(heap); return false; }
            seg = i + 1u;
            ++i;
            continue;
        }
        if (ch == '(' || ch == '*' || ch == '+' || ch == '?' || ch == '{') {
            std::free(heap);
            return false;
        }
        i = tb_re_pat_decode(pat, i, b).next_pos;
    }
    if (!push_span(seg, b)) { std::free(heap); return false; }
    *out_alts = arr;
    *out_heap = heap;
    *out_count = count;
    return true;
}

bool tb_re_match_flat_group_once(
    TbRegexCtx& r, const char* pat, uint32_t a, uint32_t b, uint32_t pos, uint32_t* out_next) noexcept
{
    uint32_t p = a;
    uint32_t cur = pos;
    while (p < b) {
        if (++r.steps > TbRegexCtx::kMaxSteps) return false;
        if (pat[p] == '^') {
            if (cur != 0u && tb_re_byte(r, cur - 1u) != '\n') return false;
            ++p;
            continue;
        }
        if (pat[p] == '$') {
            if (cur != r.total && tb_re_byte(r, cur) != '\n') return false;
            ++p;
            continue;
        }
        if (pat[p] == '\\' && p + 1u < b && (pat[p + 1u] == 'b' || pat[p + 1u] == 'B')) {
            if (tb_re_at_word_boundary(r, cur) != (pat[p + 1u] == 'b')) return false;
            p += 2u;
            continue;
        }
        if (cur >= r.total) return false;
        const TbReCp c = tb_re_decode_at(r, cur);
        if (pat[p] == '\\' && p + 1u < b) {
            const TbReCp esc = tb_re_pat_decode(pat, p + 1u, b);
            if (!tb_re_match_escape(esc.cp, c.cp, r.case_sensitive)) return false;
            p = esc.next_pos;
        } else if (pat[p] == '[') {
            uint32_t cl = p + 1u;
            if (cl < b && pat[cl] == '^') ++cl;
            if (cl < b && pat[cl] == ']') ++cl;
            while (cl < b && pat[cl] != ']') {
                if (pat[cl] == '\\' && cl + 1u < b) cl = tb_re_pat_decode(pat, cl + 1u, b).next_pos;
                else cl = tb_re_pat_decode(pat, cl, b).next_pos;
            }
            if (cl < b && pat[cl] == ']') {
                if (!tb_re_match_class(pat, p + 1u, cl, c.cp, r.case_sensitive)) return false;
                p = cl + 1u;
            } else {
                if (!tb_re_cp_eq('[', c.cp, r.case_sensitive)) return false;
                p += 1u;
            }
        } else if (pat[p] == '.') {
            if (c.cp == '\n') return false;
            p += 1u;
        } else {
            const TbReCp lit = tb_re_pat_decode(pat, p, b);
            if (!tb_re_cp_eq(lit.cp, c.cp, r.case_sensitive)) return false;
            p = lit.next_pos;
        }
        cur = c.next_pos;
    }
    *out_next = cur;
    return true;
}

bool tb_re_match_seq(TbRegexCtx& r, const char* pat, uint32_t p, uint32_t pend, uint32_t pos, uint32_t* out_end, uint32_t group_depth, uint32_t call_depth, const TbReCont* cont) noexcept;
bool tb_re_match_alt(TbRegexCtx& r, const char* pat, uint32_t p0, uint32_t p1, uint32_t pos, uint32_t* out_end, uint32_t group_depth, uint32_t call_depth, const TbReCont* cont) noexcept;
bool tb_re_match_group_rep(
    TbRegexCtx& r, const char* pat, uint32_t inner_a, uint32_t inner_b, int8_t cap_idx,
    uint32_t min_rep, uint32_t max_rep, uint32_t count, bool lazy,
    uint32_t next_p, uint32_t pend, uint32_t pos, uint32_t* out_end,
    uint32_t group_depth, uint32_t outer_group_depth, uint32_t call_depth, const TbReCont* cont) noexcept;

bool tb_re_finish(TbRegexCtx& r, const char* pat, uint32_t pos, uint32_t* out_end, uint32_t group_depth, uint32_t call_depth, const TbReCont* cont) noexcept {
    if (!cont) { *out_end = pos; return true; }
    if (group_depth > kTbReMaxGroupDepth || call_depth > kTbReMaxCallDepth || ++r.steps > TbRegexCtx::kMaxSteps) return false;
    if (cont->kind == TbReCont::Kind::Seq) {
        return tb_re_match_seq(r, pat, cont->p, cont->pend, pos, out_end, group_depth, call_depth + 1u, cont->next);
    }
    if (cont->kind == TbReCont::Kind::CloseCap) {
        const TbRegexCtx::Capture saved = r.captures[cont->cap_idx];
        const uint32_t saved_cap_count = r.capture_count;
        r.captures[cont->cap_idx] = {cont->cap_start, pos};
        if (static_cast<uint32_t>(cont->cap_idx) + 1u > r.capture_count) {
            r.capture_count = static_cast<uint32_t>(cont->cap_idx) + 1u;
        }
        if (tb_re_finish(r, pat, pos, out_end, group_depth, call_depth, cont->next)) return true;
        r.captures[cont->cap_idx] = saved;
        r.capture_count = saved_cap_count;
        return false;
    }
    if (cont->count >= cont->min_rep && pos == cont->prev_pos) {
        return tb_re_match_seq(r, pat, cont->p, cont->pend, pos, out_end, cont->outer_group_depth, call_depth + 1u, cont->next);
    }
    return tb_re_match_group_rep(
        r, pat, cont->inner_a, cont->inner_b, cont->cap_idx,
        cont->min_rep, cont->max_rep, cont->count + 1u, cont->lazy,
        cont->p, cont->pend, pos, out_end, group_depth, cont->outer_group_depth, call_depth, cont->next);
}

bool tb_re_match_group_rep(
    TbRegexCtx& r, const char* pat, uint32_t inner_a, uint32_t inner_b, int8_t cap_idx,
    uint32_t min_rep, uint32_t max_rep, uint32_t count, bool lazy,
    uint32_t next_p, uint32_t pend, uint32_t pos, uint32_t* out_end,
    uint32_t group_depth, uint32_t outer_group_depth, uint32_t call_depth, const TbReCont* cont) noexcept
{
    if (group_depth > kTbReMaxGroupDepth || call_depth > kTbReMaxCallDepth || ++r.steps > TbRegexCtx::kMaxSteps) return false;

    TbReSpan alt_stack[16];
    TbReSpan* alts = nullptr;
    TbReSpan* alt_heap = nullptr;
    uint32_t alt_count = 0u;
    if (count == 0u && tb_re_collect_flat_alts(pat, inner_a, inner_b, alt_stack, 16u, &alts, &alt_heap, &alt_count)) {
        const TbRegexCtx::Capture saved_cap = (cap_idx >= 0) ? r.captures[cap_idx] : TbRegexCtx::Capture{};
        const uint32_t saved_cap_count = r.capture_count;
        auto restore_cap = [&]() noexcept {
            if (cap_idx >= 0) {
                r.captures[cap_idx] = saved_cap;
                r.capture_count = saved_cap_count;
            }
        };
        auto apply_cap = [&](uint32_t rep_k, uint32_t cap_s, uint32_t cap_e) noexcept {
            if (cap_idx < 0) return;
            if (rep_k == 0u) {
                r.captures[cap_idx] = saved_cap;
                r.capture_count = saved_cap_count;
            } else {
                r.captures[cap_idx] = {cap_s, cap_e};
                if (static_cast<uint32_t>(cap_idx) + 1u > r.capture_count) {
                    r.capture_count = static_cast<uint32_t>(cap_idx) + 1u;
                }
            }
        };

        struct FlatAltFrame {
            uint32_t pos;
            uint32_t cap_start;
            uint32_t alt_idx;
            bool tried_exit;
        };
        constexpr uint32_t kStackFrames = 256u;
        FlatAltFrame stack_frames[kStackFrames + 1u];
        FlatAltFrame* frames = stack_frames;
        FlatAltFrame* heap_frames = nullptr;
        uint32_t frames_cap = kStackFrames;
        frames[0] = FlatAltFrame{ pos, pos, 0u, false };
        uint32_t depth = 0u;
        bool ok = false;

        while (r.steps <= TbRegexCtx::kMaxSteps) {
            if (lazy && !frames[depth].tried_exit) {
                frames[depth].tried_exit = true;
                if (depth >= min_rep) {
                    apply_cap(depth, frames[depth].cap_start, frames[depth].pos);
                    if (tb_re_match_seq(r, pat, next_p, pend, frames[depth].pos, out_end, outer_group_depth, call_depth + 1u, cont)) {
                        ok = true;
                        break;
                    }
                }
            }
            bool pushed = false;
            if (depth < max_rep) {
                while (frames[depth].alt_idx < alt_count && r.steps <= TbRegexCtx::kMaxSteps) {
                    const uint32_t ai = frames[depth].alt_idx++;
                    const uint32_t cur_pos = frames[depth].pos;
                    uint32_t nxt = cur_pos;
                    if (!tb_re_match_flat_group_once(r, pat, alts[ai].a, alts[ai].b, cur_pos, &nxt)) continue;
                    if (depth >= min_rep && nxt == cur_pos) continue;
                    if (depth + 1u > frames_cap) {
                        const uint32_t next_cap = std::min(TbRegexCtx::kMaxRepeat, frames_cap * 2u);
                        if (next_cap <= frames_cap) break;
                        auto* grown = static_cast<FlatAltFrame*>(std::malloc(size_t(next_cap + 1u) * sizeof(FlatAltFrame)));
                        if (!grown) break;
                        std::memcpy(grown, frames, size_t(depth + 1u) * sizeof(FlatAltFrame));
                        std::free(heap_frames);
                        heap_frames = grown;
                        frames = heap_frames;
                        frames_cap = next_cap;
                    }
                    frames[depth + 1u] = FlatAltFrame{ nxt, cur_pos, 0u, false };
                    ++depth;
                    pushed = true;
                    break;
                }
            }
            if (pushed) continue;
            if (!lazy && !frames[depth].tried_exit) {
                frames[depth].tried_exit = true;
                if (depth >= min_rep) {
                    apply_cap(depth, frames[depth].cap_start, frames[depth].pos);
                    if (tb_re_match_seq(r, pat, next_p, pend, frames[depth].pos, out_end, outer_group_depth, call_depth + 1u, cont)) {
                        ok = true;
                        break;
                    }
                }
            }
            if (depth == 0u) break;
            --depth;
        }
        std::free(heap_frames);
        std::free(alt_heap);
        if (!ok) restore_cap();
        return ok;
    }

    const auto try_one_more = [&]() noexcept -> bool {
        if (count >= max_rep) return false;
        TbReCont rep_cont = {};
        rep_cont.kind = TbReCont::Kind::GroupRep;
        rep_cont.p = next_p;
        rep_cont.pend = pend;
        rep_cont.cap_idx = cap_idx;
        rep_cont.inner_a = inner_a;
        rep_cont.inner_b = inner_b;
        rep_cont.min_rep = min_rep;
        rep_cont.max_rep = max_rep;
        rep_cont.count = count;
        rep_cont.prev_pos = pos;
        rep_cont.outer_group_depth = outer_group_depth;
        rep_cont.lazy = lazy;
        rep_cont.next = cont;
        TbReCont cap_cont = {};
        const TbReCont* inner_cont = &rep_cont;
        if (cap_idx >= 0) {
            cap_cont.kind = TbReCont::Kind::CloseCap;
            cap_cont.cap_idx = cap_idx;
            cap_cont.cap_start = pos;
            cap_cont.next = &rep_cont;
            inner_cont = &cap_cont;
        }
        return tb_re_match_alt(r, pat, inner_a, inner_b, pos, out_end, group_depth, call_depth + 1u, inner_cont);
    };
    if (lazy) {
        if (count >= min_rep && tb_re_match_seq(r, pat, next_p, pend, pos, out_end, outer_group_depth, call_depth + 1u, cont)) return true;
        return try_one_more();
    }
    if (try_one_more()) return true;
    if (count >= min_rep) return tb_re_match_seq(r, pat, next_p, pend, pos, out_end, outer_group_depth, call_depth + 1u, cont);
    return false;
}

bool tb_re_match_alt(TbRegexCtx& r, const char* pat, uint32_t p0, uint32_t p1, uint32_t pos, uint32_t* out_end, uint32_t group_depth, uint32_t call_depth, const TbReCont* cont) noexcept {
    if (group_depth > kTbReMaxGroupDepth || call_depth > kTbReMaxCallDepth || ++r.steps > TbRegexCtx::kMaxSteps) return false;
    uint32_t seg = p0;
    uint32_t paren = 0u;
    bool in_cls = false;
    for (uint32_t i = p0; i <= p1; ++i) {
        if (i < p1 && pat[i] == '\\' && i + 1u < p1) { ++i; continue; }
        if (i < p1 && in_cls) { if (pat[i] == ']') in_cls = false; continue; }
        if (i < p1 && pat[i] == '[') {
            in_cls = true;
            if (i + 1u < p1 && pat[i + 1u] == '^') ++i;
            if (i + 1u < p1 && pat[i + 1u] == ']') ++i;
            continue;
        }
        if (i < p1 && pat[i] == '(') { ++paren; continue; }
        if (i < p1 && pat[i] == ')' && paren > 0u) { --paren; continue; }
        if (i == p1 || (paren == 0u && pat[i] == '|')) {
            if (tb_re_match_seq(r, pat, seg, i, pos, out_end, group_depth, call_depth + 1u, cont)) return true;
            seg = i + 1u;
        }
    }
    return false;
}

bool tb_re_match_seq(TbRegexCtx& r, const char* pat, uint32_t p, uint32_t pend, uint32_t pos, uint32_t* out_end, uint32_t group_depth, uint32_t call_depth, const TbReCont* cont) noexcept {
    if (group_depth > kTbReMaxGroupDepth || call_depth > kTbReMaxCallDepth) return false;
    while (p < pend) {
        if (++r.steps > TbRegexCtx::kMaxSteps) return false;
        if (pat[p] == '^') {
            if (pos != 0u && tb_re_byte(r, pos - 1u) != '\n') return false;
            ++p;
            continue;
        }
        if (pat[p] == '$') {
            if (pos != r.total && tb_re_byte(r, pos) != '\n') return false;
            ++p;
            continue;
        }
        if (pat[p] == '\\' && p + 1u < pend && (pat[p + 1u] == 'b' || pat[p + 1u] == 'B')) {
            const bool is_b = (pat[p + 1u] == 'b');
            if (tb_re_at_word_boundary(r, pos) != is_b) return false;
            p += 2u;
            continue;
        }
        uint32_t atom_end = p + 1u;
        uint32_t atom_cp = 0u;
        bool is_group = false;
        bool is_class = false;
        bool is_escape = false;
        if (pat[p] == '\\' && p + 1u < pend) {
            is_escape = true;
            const TbReCp esc = tb_re_pat_decode(pat, p + 1u, pend);
            atom_cp = esc.cp;
            atom_end = esc.next_pos;
        } else if (pat[p] == '[') {
            uint32_t cl = p + 1u;
            if (cl < pend && pat[cl] == '^') ++cl;
            if (cl < pend && pat[cl] == ']') ++cl;
            while (cl < pend && pat[cl] != ']') {
                if (pat[cl] == '\\' && cl + 1u < pend) cl = tb_re_pat_decode(pat, cl + 1u, pend).next_pos;
                else cl = tb_re_pat_decode(pat, cl, pend).next_pos;
            }
            if (cl < pend && pat[cl] == ']') {
                is_class = true;
                atom_end = cl + 1u;
            } else {
                atom_cp = '[';
                atom_end = p + 1u;
            }
        } else if (pat[p] == '(') {
            const uint32_t close = tb_re_find_group_end(pat, p + 1u, pend);
            if (close < pend) {
                is_group = true;
                atom_end = close + 1u;
            } else {
                atom_cp = '(';
                atom_end = p + 1u;
            }
        } else {
            const TbReCp lit = tb_re_pat_decode(pat, p, pend);
            atom_cp = lit.cp;
            atom_end = lit.next_pos;
        }

        uint32_t min_rep = 1u, max_rep = 1u, next_p = atom_end;
        bool lazy = false;
        const bool has_quant = tb_re_parse_quant(pat, atom_end, pend, &min_rep, &max_rep, &lazy, &next_p);
        if (min_rep > max_rep) return false;

        if (is_group) {
            if (group_depth >= kTbReMaxGroupDepth) return false;
            const bool non_cap = (p + 2u < atom_end - 1u && pat[p + 1u] == '?' && pat[p + 2u] == ':');
            const uint32_t inner_a = non_cap ? (p + 3u) : (p + 1u);
            const uint32_t inner_b = atom_end - 1u;
            const int8_t cap_idx = non_cap ? int8_t(-1) : tb_re_capture_index(pat, p);
            return tb_re_match_group_rep(
                r, pat, inner_a, inner_b, cap_idx, min_rep, max_rep, 0u, lazy,
                next_p, pend, pos, out_end, group_depth + 1u, group_depth, call_depth + 1u, cont);
        }

        auto match_one_cp = [&](uint32_t idx, uint32_t* out_next) noexcept -> bool {
            if (idx >= r.total) return false;
            const TbReCp c = tb_re_decode_at(r, idx);
            bool ok = false;
            if (is_escape) ok = tb_re_match_escape(atom_cp, c.cp, r.case_sensitive);
            else if (is_class) ok = tb_re_match_class(pat, p + 1u, atom_end - 1u, c.cp, r.case_sensitive);
            else if (pat[p] == '.') ok = (c.cp != '\n');
            else ok = tb_re_cp_eq(atom_cp, c.cp, r.case_sensitive);
            if (ok && out_next) *out_next = c.next_pos;
            return ok;
        };

        if (!has_quant) {
            uint32_t nxt = pos;
            if (!match_one_cp(pos, &nxt)) return false;
            p = next_p;
            pos = nxt;
            continue;
        }

        if (lazy) {
            uint32_t cur = pos;
            for (uint32_t k = 0u; k < min_rep; ++k) {
                uint32_t nxt = cur;
                if (!match_one_cp(cur, &nxt)) return false;
                cur = nxt;
            }
            for (uint32_t k = min_rep;; ++k) {
                if (tb_re_match_seq(r, pat, next_p, pend, cur, out_end, group_depth, call_depth + 1u, cont)) return true;
                if (k >= max_rep || r.steps > TbRegexCtx::kMaxSteps) return false;
                uint32_t nxt = cur;
                if (!match_one_cp(cur, &nxt)) return false;
                cur = nxt;
            }
        }

        uint32_t cur = pos;
        uint32_t matched = 0u;
        while (matched < max_rep && cur < r.total) {
            uint32_t nxt = cur;
            if (!match_one_cp(cur, &nxt)) break;
            cur = nxt;
            ++matched;
        }
        if (matched < min_rep) return false;
        for (uint32_t k = matched;; --k) {
            if (tb_re_match_seq(r, pat, next_p, pend, cur, out_end, group_depth, call_depth + 1u, cont)) return true;
            if (k == min_rep || r.steps > TbRegexCtx::kMaxSteps) return false;
            cur = tb_re_prev_cp_start(r, cur);
        }
    }
    return tb_re_finish(r, pat, pos, out_end, group_depth, call_depth, cont);
}

bool tb_find_regex_with_captures(
    const TextBuffer* buf,
    Str pattern,
    uint32_t start_byte,
    const TextSearchOptions& opts,
    TextSearchMatch* out_match,
    TbRegexCtx::Capture out_caps[TbRegexCtx::kMaxCaptures],
    uint32_t* out_cap_count) noexcept
{
    const uint32_t total = tb_len(buf);
    if (start_byte > total) return false;
    const uint8_t first_u = static_cast<uint8_t>(pattern.chars[0]);
    const bool first_ascii_ident = (first_u < 0x80u) && ed_is_ident_byte(pattern.chars[0]);
    const bool require_first = opts.case_sensitive && first_ascii_ident &&
        (pattern.length == 1u || (pattern.chars[1] != '?' && pattern.chars[1] != '*' && pattern.chars[1] != '{')) &&
        !std::memchr(pattern.chars, '|', pattern.length);
    TbRegexCtx r{buf, total, opts.case_sensitive};
    uint32_t pos = tb_clamp(buf, start_byte);
    while (pos <= total) {
        if (require_first && !tb_re_next_literal(r, pos, pattern.chars[0])) return false;
        r.steps = 0u;
        r.capture_count = 0u;
        for (uint32_t ci = 0u; ci < TbRegexCtx::kMaxCaptures; ++ci) r.captures[ci] = {};
        uint32_t match_end = pos;
        if (tb_re_match_alt(r, pattern.chars, 0u, pattern.length, pos, &match_end, 0u, 0u, nullptr)) {
            if (match_end > pos) {
                bool word_ok = true;
                if (opts.whole_word) {
                    if (pos > 0u && tb_re_cp_is_word(tb_re_prev_cp(r, pos))) word_ok = false;
                    if (word_ok && match_end < total && tb_re_cp_is_word(tb_re_decode_at(r, match_end).cp)) word_ok = false;
                }
                if (word_ok) {
                    if (out_match) *out_match = { pos, match_end };
                    if (out_caps) {
                        for (uint32_t ci = 0u; ci < TbRegexCtx::kMaxCaptures; ++ci) out_caps[ci] = r.captures[ci];
                    }
                    if (out_cap_count) *out_cap_count = r.capture_count;
                    return true;
                }
            }
        }
        if (pos >= total) break;
        pos = tb_re_decode_at(r, pos).next_pos;
    }
    return false;
}
}

bool text_buffer_find_ex(
    const TextBuffer* buf,
    Str pattern,
    uint32_t start_byte,
    const TextSearchOptions& opts,
    TextSearchMatch* out_match) noexcept
{
    if (!buf || !buf->data || !pattern.chars || pattern.length == 0u) return false;
    if (!opts.regex) {
        return text_buffer_find(buf, pattern, start_byte, opts.case_sensitive, opts.whole_word, out_match);
    }
    return tb_find_regex_with_captures(buf, pattern, start_byte, opts, out_match, nullptr, nullptr);
}

uint32_t text_buffer_find_all_ex(
    const TextBuffer* buf,
    Str pattern,
    const TextSearchOptions& opts,
    TextSearchMatch* out_matches,
    uint32_t max_matches) noexcept
{
    if (!buf || !buf->data || !pattern.chars || pattern.length == 0u) return 0u;
    if (!opts.regex) {
        return text_buffer_find_all(buf, pattern, opts.case_sensitive, opts.whole_word, out_matches, max_matches);
    }
    uint32_t found = 0u;
    uint32_t pos = 0u;
    TextSearchMatch m = {};
    while (text_buffer_find_ex(buf, pattern, pos, opts, &m)) {
        if (out_matches) {
            if (found >= max_matches) break;
            out_matches[found] = m;
        }
        ++found;
        pos = (m.byte_end > pos) ? m.byte_end : (pos + 1u);
    }
    return found;
}

uint32_t text_buffer_replace_all(
    TextBuffer* buf,
    Str pattern,
    Str replacement,
    const TextSearchOptions& opts) noexcept
{
    if (!buf || !buf->data || !pattern.chars || pattern.length == 0u) return 0u;
    if (!replacement.chars && replacement.length > 0u) return 0u;
    const bool expand_caps = opts.regex && replacement.chars && replacement.length > 0u &&
        std::memchr(replacement.chars, '$', replacement.length) != nullptr;
    if (!expand_caps) {
        const uint32_t count = text_buffer_find_all_ex(buf, pattern, opts, nullptr, 0u);
        if (count == 0u || count > kEditorUndoBytes / (sizeof(BatchPart) + 1u)) return 0u;
        auto* matches = static_cast<TextSearchMatch*>(std::malloc(size_t(count) * sizeof(TextSearchMatch)));
        auto* edits = static_cast<TextEdit*>(std::malloc(size_t(count) * sizeof(TextEdit)));
        if (!matches || !edits) {
            std::free(matches);
            std::free(edits);
            return 0u;
        }
        const uint32_t got = text_buffer_find_all_ex(buf, pattern, opts, matches, count);
        for (uint32_t i = 0u; i < got; ++i) {
            edits[i] = { matches[i].byte_start, matches[i].byte_end, replacement };
        }
        const bool ok = got == count && text_buffer_apply_edits(buf, text_buffer_revision(buf), std::span<const TextEdit>(edits, count));
        std::free(matches);
        std::free(edits);
        return ok ? got : 0u;
    }

    struct PendingRep { uint32_t start, end, buf_off, buf_len; };
    PendingRep* reps = nullptr;
    uint32_t rep_count = 0u, rep_cap = 0u;
    char* scratch = nullptr;
    uint32_t scratch_len = 0u, scratch_cap = 0u;
    const auto reserve_scratch = [&](uint32_t add) noexcept -> bool {
        if (add > kEditorUndoBytes || scratch_len > kEditorUndoBytes - add) return false;
        if (scratch_len + add <= scratch_cap) return true;
        uint32_t ncap = scratch_cap ? scratch_cap * 2u : 256u;
        while (ncap < scratch_len + add) ncap = (ncap <= kEditorUndoBytes / 2u) ? (ncap * 2u) : kEditorUndoBytes;
        char* grown = static_cast<char*>(std::realloc(scratch, ncap));
        if (!grown) return false;
        scratch = grown;
        scratch_cap = ncap;
        return true;
    };

    uint32_t pos = 0u;
    TextSearchMatch m = {};
    TbRegexCtx::Capture caps[TbRegexCtx::kMaxCaptures] = {};
    uint32_t cap_cnt = 0u;
    bool alloc_ok = true;
    const uint32_t max_edits = kEditorUndoBytes / (sizeof(BatchPart) + 1u);
    while (tb_find_regex_with_captures(buf, pattern, pos, opts, &m, caps, &cap_cnt)) {
        if (rep_count >= max_edits) { alloc_ok = false; break; }
        if (rep_count == rep_cap) {
            const uint32_t ncap = rep_cap ? rep_cap * 2u : 16u;
            auto* grown = static_cast<PendingRep*>(std::realloc(reps, size_t(ncap) * sizeof(PendingRep)));
            if (!grown) { alloc_ok = false; break; }
            reps = grown;
            rep_cap = ncap;
        }
        const uint32_t out_off = scratch_len;
        for (uint32_t ri = 0u; ri < replacement.length && alloc_ok; ++ri) {
            const char ch = replacement.chars[ri];
            if (ch == '$' && ri + 1u < replacement.length) {
                const char nxt = replacement.chars[ri + 1u];
                if (nxt == '$') {
                    if (!reserve_scratch(1u)) { alloc_ok = false; break; }
                    scratch[scratch_len++] = '$';
                    ++ri;
                    continue;
                }
                if (nxt == '&' || nxt == '0') {
                    const uint32_t mlen = m.byte_end - m.byte_start;
                    if (!reserve_scratch(mlen)) { alloc_ok = false; break; }
                    if (mlen > 0u) tb_copy(buf, m.byte_start, m.byte_end, scratch + scratch_len);
                    scratch_len += mlen;
                    ++ri;
                    continue;
                }
                if (nxt >= '1' && nxt <= '9') {
                    const uint32_t g = static_cast<uint32_t>(nxt - '1');
                    if (g < TbRegexCtx::kMaxCaptures && caps[g].start != UINT32_MAX && caps[g].end >= caps[g].start) {
                        const uint32_t glen = caps[g].end - caps[g].start;
                        if (!reserve_scratch(glen)) { alloc_ok = false; break; }
                        if (glen > 0u) tb_copy(buf, caps[g].start, caps[g].end, scratch + scratch_len);
                        scratch_len += glen;
                    }
                    ++ri;
                    continue;
                }
            }
            if (!reserve_scratch(1u)) { alloc_ok = false; break; }
            scratch[scratch_len++] = ch;
        }
        if (!alloc_ok) break;
        reps[rep_count++] = { m.byte_start, m.byte_end, out_off, scratch_len - out_off };
        pos = (m.byte_end > pos) ? m.byte_end : (pos + 1u);
    }

    uint32_t applied = 0u;
    if (alloc_ok && rep_count > 0u) {
        auto* edits = static_cast<TextEdit*>(std::malloc(size_t(rep_count) * sizeof(TextEdit)));
        if (edits) {
            for (uint32_t i = 0u; i < rep_count; ++i) {
                edits[i] = { reps[i].start, reps[i].end, Str{ reps[i].buf_len ? (scratch + reps[i].buf_off) : "", reps[i].buf_len } };
            }
            if (text_buffer_apply_edits(buf, text_buffer_revision(buf), std::span<const TextEdit>(edits, rep_count))) {
                applied = rep_count;
            }
            std::free(edits);
        }
    }
    std::free(reps);
    std::free(scratch);
    return applied;
}

namespace {
uint32_t tb_copy_normalized(char* out, Str text) noexcept {
    uint32_t size = 0u;
    for (uint32_t i = 0u; i < text.length; ++i) {
        const char c = text.chars[i];
        if (c == '\r' && i + 1u < text.length && text.chars[i + 1u] == '\n') continue;
        out[size++] = c;
    }
    return size;
}

// The caller has reserved room in both gaps. Positions use the current document.
void tb_splice(TextBuffer* b, uint32_t start, uint32_t end, Str text, bool normalize) noexcept {
    // A same-size replacement inside either span can leave both gaps in place.
    // Crossing the gap can put its boundary inside a new UTF-8 scalar.
    if (text.length && text.length == end - start &&
        (end <= b->gap_start || start >= b->gap_start)) {
        char* dest = b->data + (start < b->gap_start ? start : start + (b->gap_end - b->gap_start));
        if (!std::memchr(text.chars, '\n', text.length) && !std::memchr(dest, '\n', text.length)) {
            std::memcpy(dest, text.chars, text.length);
            return;
        }
    }
    tb_move(b, start);
    const uint32_t old_length = tb_len(b);
    while (b->line_gap_end < b->line_cap && old_length - b->line_data[b->line_gap_end] <= end)
        ++b->line_gap_end;
    b->gap_end += end - start;
    for (uint32_t i = 0; i < text.length; ++i) {
        const char c = text.chars[i];
        if (normalize && c == '\r' && i + 1u < text.length && text.chars[i + 1u] == '\n') continue;
        b->data[b->gap_start++] = c;
        if (c == '\n') b->line_data[b->line_gap_start++] = b->gap_start;
    }
}
bool tb_replace_impl(TextBuffer* b,uint32_t a,uint32_t z,Str s,bool normalize_crlf,bool record,uint32_t bc,uint32_t ba,uint32_t ac,uint32_t aa,uint8_t group,double time) noexcept {
    bc=tb_clamp(b,bc);ba=tb_clamp(b,ba);
    a=tb_clamp(b,a);z=tb_clamp(b,z);if(z<a){const uint32_t t=a;a=z;z=t;}
    uint32_t n=0,nl=0;
    for(uint32_t i=0;i<s.length;++i){if(normalize_crlf && s.chars[i]=='\r' && i+1<s.length && s.chars[i+1]=='\n')continue;++n;if(s.chars[i]=='\n')++nl;}
    if(group==1 && (!is_single_nonbreak_utf8_codepoint(s) || utf8_char_class(utf8_decode_at(s.chars,s.length,0))==0))group=0;
    const uint32_t length = tb_len(b);
    const uint32_t kept = length - (z - a);
    const uint32_t lines = tb_lines(b);
    if (kept > UINT32_MAX - n - 64u || lines > UINT32_MAX - nl - 1u) return false;
    ChunkEdit staged = {};
    char* detached = nullptr;
    if (tb_uses_chunks(b, kept + n)) {
        const bool replace_entire_gap = b->cap && a == 0u && z == length;
        if (!tb_stage_chunks(b, staged, !replace_entire_gap)) return false;
        if (n != s.length) {
            detached = static_cast<char*>(std::malloc(n));
            if (!detached) { tb_discard_chunks(b, staged); return false; }
            tb_copy_normalized(detached, s);
            s = {detached, n};
        }
        if (!text_chunks_replace(staged.chunks->store, staged.root, a, replace_entire_gap ? 0u : z, s)) {
            tb_discard_chunks(b, staged);
            std::free(detached);
            return false;
        }
    } else {
        // Aliased slices must be detached before moving or growing the document gap.
        const uintptr_t addr = reinterpret_cast<uintptr_t>(s.chars), base = reinterpret_cast<uintptr_t>(b->data);
        if (s.length && addr >= base && addr - base < b->cap) {
            detached = static_cast<char*>(std::malloc(s.length));
            if (!detached) return false;
            std::memcpy(detached, s.chars, s.length);
            s.chars = detached;
        }
        if (!tb_reserve(b, kept + n + 64u, lines + nl + 1u)) {
            std::free(detached);
            return false;
        }
    }
    TextBufferEdit* edit=nullptr;
    if(record){
        if(n <= kEditorUndoBytes && z-a <= kEditorUndoBytes-n){
            if (!tb_prepare_undo(b, z-a+n)) {
                if (staged.chunks) tb_discard_chunks(b, staged);
                std::free(detached);
                return false;
            }
            edit=&b->undo_ops[b->undo_count++];*edit={a,z-a,n,b->undo_blob_used,bc,ba,ac,aa,time,group};
            tb_copy(b,a,z,b->undo_blob+b->undo_blob_used);b->undo_blob_used+=z-a;
        }else text_buffer_clear_undo(b);
    }
    if (staged.chunks) tb_commit_chunks(b, staged);
    else tb_splice(b, a, z, s, normalize_crlf);
    if(edit){
        edit->after_cursor=tb_clamp(b,ac);edit->after_anchor=tb_clamp(b,aa);
        tb_copy(b,a,a+n,b->undo_blob+b->undo_blob_used);b->undo_blob_used+=n;
        if(b->undo_count>1){
            auto& prev=b->undo_ops[b->undo_count-2];
            if(group==1 && z==a){
                if(prev.group==1 && !prev.removed && prev.start+prev.inserted==a && time>=prev.timestamp && time-prev.timestamp<0.75){
                    prev.inserted+=n;prev.after_cursor=edit->after_cursor;prev.after_anchor=edit->after_anchor;prev.timestamp=time;--b->undo_count;
                }
            } else if(group==3 && n==0 && edit->removed>0 && prev.group==3 && !prev.inserted &&
                      prev.start==a && edit->blob==prev.blob+prev.removed &&
                      time>=prev.timestamp && time-prev.timestamp<0.75 &&
                      std::memchr(b->undo_blob+edit->blob,'\n',edit->removed)==nullptr){
                prev.removed+=edit->removed;prev.after_cursor=edit->after_cursor;prev.after_anchor=edit->after_anchor;prev.timestamp=time;--b->undo_count;
            } else if(group==2 && n==0 && edit->removed>0 && edit->removed<=64u && prev.group==2 && !prev.inserted &&
                      a+edit->removed==prev.start && edit->blob==prev.blob+prev.removed &&
                      time>=prev.timestamp && time-prev.timestamp<0.75 &&
                      std::memchr(b->undo_blob+edit->blob,'\n',edit->removed)==nullptr){
                char tmp[64];
                std::memcpy(tmp,b->undo_blob+edit->blob,edit->removed);
                std::memmove(b->undo_blob+prev.blob+edit->removed,b->undo_blob+prev.blob,prev.removed);
                std::memcpy(b->undo_blob+prev.blob,tmp,edit->removed);
                prev.start=a;prev.removed+=edit->removed;prev.after_cursor=edit->after_cursor;prev.after_anchor=edit->after_anchor;prev.timestamp=time;--b->undo_count;
            }
        }
        b->undo_cursor=b->undo_count;
    }
    ++b->version;std::free(detached);return true;
}
}
bool text_buffer_replace(TextBuffer* b,uint32_t a,uint32_t z,Str s,bool record,uint32_t bc,uint32_t ba,uint32_t ac,uint32_t aa,uint8_t group,double time) noexcept {
    if(!b || !b->data || (!s.chars && s.length) || s.length>0x7FFFFFFFu)return false;
    const bool changes_text = !record && (s.length || tb_clamp(b,a) != tb_clamp(b,z));
    if (!tb_replace_impl(b,a,z,s,true,record,bc,ba,ac,aa,group,time)) return false;
    if (changes_text) text_buffer_clear_undo(b);
    return true;
}
namespace {
bool tb_splice_batch(TextBuffer* b, const char* data, uint32_t count, bool forward, ChunkEdit* staged) noexcept {
    for (uint32_t n = 0; n < count; ++n) {
        const uint32_t i = forward ? count - n - 1u : n;
        BatchPart p;
        std::memcpy(&p, data + i * sizeof(p), sizeof(p));
        const char* bytes = data + p.offset;
        const uint32_t end = p.start + (forward ? p.removed : p.inserted);
        const Str insert = forward ? Str{bytes + p.removed, p.inserted} : Str{bytes, p.removed};
        if (staged) {
            if (!text_chunks_replace(staged->chunks->store, staged->root, p.start, end, insert)) return false;
        } else {
            tb_splice(b, p.start, end, insert, false);
        }
    }
    return true;
}

bool tb_replay_batch(TextBuffer* b, const TextBufferEdit& op, bool forward) noexcept {
    ChunkEdit staged = {};
    if (tb_chunks(b) && !tb_stage_chunks(b, staged)) return false;
    if (!tb_splice_batch(b, b->undo_blob + op.blob, op.batch_count, forward, staged.chunks ? &staged : nullptr)) {
        tb_discard_chunks(b, staged);
        return false;
    }
    if (staged.chunks) tb_commit_chunks(b, staged);
    ++b->version;
    return true;
}

bool tb_measure_patch_text(Str text, uint32_t& added, uint32_t& lines) noexcept {
    if (!text.length) return true;
    if (!text.chars || text.length > 2u * kEditorUndoBytes) return false;
    const char* p = text.chars;
    const char* end = p + text.length;
    while (p < end) {
        const char* start = p;
        const uint32_t scalar = next_utf8_codepoint(p, end);
        if (scalar == 0xfffdu && (p - start != 3 || std::memcmp(start, "\xef\xbf\xbd", 3) != 0)) return false;
        if (scalar == '\r' && p < end && *p == '\n') continue;
        added += static_cast<uint32_t>(p - start);
        if (scalar == '\n') ++lines;
    }
    return true;
}
bool tb_apply_edits(TextBuffer* b, uint64_t revision, const void* edits, size_t count, TextEditReadFn read,
                    const MultiUndoSnap* cursors = nullptr) noexcept {
    if (!b || !b->data || b->version != revision || (!edits && count) ||
        count > kEditorUndoBytes / sizeof(BatchPart)) return false;
    const uint32_t table_bytes = static_cast<uint32_t>(count * sizeof(BatchPart));
    const size_t cursor_bytes = cursors ? cursors->before_extra.size_bytes() + cursors->after_extra.size_bytes() : 0u;
    if (cursor_bytes > kEditorUndoBytes - table_bytes) return false;
    const uint32_t text_budget = kEditorUndoBytes - table_bytes - static_cast<uint32_t>(cursor_bytes);
    uint32_t removed = 0, added = 0, lines = 0, previous_end = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto e = read(edits, i);
        if (e.byte_start < previous_end || e.byte_start > e.byte_end || e.byte_end > tb_len(b) ||
            tb_clamp(b, e.byte_start) != e.byte_start || tb_clamp(b, e.byte_end) != e.byte_end) return false;
        previous_end = e.byte_end;
        const uint32_t old_bytes = e.byte_end - e.byte_start;
        if (old_bytes > text_budget - removed - added) return false;
        removed += old_bytes;
        if (!tb_measure_patch_text(e.text, added, lines) || added > text_budget - removed) return false;
    }
    if (!added && !removed) return true;
    if (tb_len(b) > UINT32_MAX - added - 64u || tb_lines(b) > UINT32_MAX - lines - 1u) return false;
    const uint32_t size = table_bytes + removed + added + static_cast<uint32_t>(cursor_bytes);
    // Detach source aliases before either gap grows. Only changed bytes enter history.
    char* patch = static_cast<char*>(std::malloc(size - cursor_bytes));
    if (!patch) return false;
    uint32_t offset = table_bytes;
    for (size_t i = 0; i < count; ++i) {
        const auto e = read(edits, i);
        BatchPart p = {e.byte_start, e.byte_end - e.byte_start, 0u, offset};
        tb_copy(b, e.byte_start, e.byte_end, patch + offset);
        offset += p.removed;
        offset += tb_copy_normalized(patch + offset, e.text);
        p.inserted = offset - p.offset - p.removed;
        std::memcpy(patch + i * sizeof(p), &p, sizeof(p));
    }
    BatchPart first_part;
    std::memcpy(&first_part, patch, sizeof(first_part));
    const uint32_t first = first_part.start;
    const uint32_t after = previous_end - removed + added;
    const uint32_t length = tb_len(b);
    const uint32_t parts = static_cast<uint32_t>(count);
    ChunkEdit staged = {};
    if (tb_uses_chunks(b, length - removed + added)) {
        if (!tb_stage_chunks(b, staged)) { std::free(patch); return false; }
        if (!tb_splice_batch(b, patch, parts, true, &staged)) {
            tb_discard_chunks(b, staged);
            std::free(patch);
            return false;
        }
    } else if (!tb_reserve(b, length + added + 64u, tb_lines(b) + lines + 1u)) {
        std::free(patch);
        return false;
    }
    if (!tb_prepare_undo(b, size)) {
        if (staged.chunks) tb_discard_chunks(b, staged);
        std::free(patch);
        return false;
    }
    auto& op = b->undo_ops[b->undo_count++];
    op = {first, removed, added, b->undo_blob_used, first, first, after, after, 0.0, 0u, parts};
    char* dest = b->undo_blob + op.blob;
    std::memcpy(dest, patch, offset);
    std::free(patch);
    if (cursors) {
        op.editor_id = cursors->editor_id;
        op.before_cursor = cursors->before.byte;
        op.before_anchor = cursors->before.anchor;
        op.after_cursor = cursors->after.byte;
        op.after_anchor = cursors->after.anchor;
        op.before_extra_count = static_cast<uint32_t>(cursors->before_extra.size());
        op.after_extra_count = static_cast<uint32_t>(cursors->after_extra.size());
        if (op.before_extra_count) {
            std::memcpy(dest + offset, cursors->before_extra.data(), cursors->before_extra.size_bytes());
        }
        if (op.after_extra_count) {
            std::memcpy(dest + offset + cursors->before_extra.size_bytes(), cursors->after_extra.data(), cursors->after_extra.size_bytes());
        }
    }
    b->undo_blob_used += size;
    b->undo_cursor = b->undo_count;
    if (staged.chunks) tb_commit_chunks(b, staged);
    else tb_splice_batch(b, dest, parts, true, nullptr);
    ++b->version;
    return true;
}
TextEdit tb_read_edit(const void* data, size_t i) noexcept {
    return static_cast<const TextEdit*>(data)[i];
}
}
bool apply_text_edits(TextBuffer* b, uint64_t revision, const void* edits, size_t count, TextEditReadFn read) noexcept {
    return tb_apply_edits(b, revision, edits, count, read);
}
bool text_buffer_apply_edits(TextBuffer* b, uint64_t revision, std::span<const TextEdit> edits) noexcept {
    return tb_apply_edits(b, revision, edits.data(), edits.size(), tb_read_edit);
}
bool text_buffer_undo(TextBuffer* b,uint32_t* c,uint32_t* a) noexcept {
    if(!b || !b->data || !b->undo_cursor) { return false; } const auto e=b->undo_ops[b->undo_cursor-1];
    if (e.batch_count) { if (!tb_replay_batch(b, e, false)) return false; }
    else if(!tb_replace_impl(b,e.start,e.start+e.inserted,{b->undo_blob+e.blob,e.removed},false,false,0,0,0,0,0,0))return false;
    --b->undo_cursor;if(c)*c=e.before_cursor;if(a)*a=e.before_anchor;return true;
}
bool text_buffer_redo(TextBuffer* b,uint32_t* c,uint32_t* a) noexcept {
    if(!b || !b->data || b->undo_cursor==b->undo_count) { return false; } const auto e=b->undo_ops[b->undo_cursor];
    if (e.batch_count) { if (!tb_replay_batch(b, e, true)) return false; }
    else if(!tb_replace_impl(b,e.start,e.start+e.removed,{b->undo_blob+(e.blob+e.removed),e.inserted},false,false,0,0,0,0,0,0))return false;
    ++b->undo_cursor;if(c)*c=e.after_cursor;if(a)*a=e.after_anchor;return true;
}
namespace {
using TokenEmitFn=void (*)(void*,uint32_t,uint32_t,uint32_t,Color) noexcept;
uint32_t tokenize_cpp_hlsl_emit(Str s,void* out,uint32_t cap,const Theme& thm,TokenEmitFn emit) noexcept {
    if(!s.chars || !out) { return 0; } uint32_t count=0,p=0;
    while(p<s.length && count<cap){const uint32_t a=p;Color color=thm.text_code;const char c=s.chars[p++];
        if(c=='/' && p<s.length && s.chars[p]=='/'){p=s.length;color=thm.syntax_comment;}
        else if(c=='/' && p<s.length && s.chars[p]=='*'){++p;while(p<s.length){if(s.chars[p++]=='*' && p<s.length && s.chars[p]=='/'){++p;break;}}color=thm.syntax_comment;}
        else if(c=='"' || c=='\''){while(p<s.length){const char v=s.chars[p++];if(v=='\\' && p<s.length)++p;else if(v==c)break;}color=thm.syntax_string;}
        else if(c>='0' && c<='9'){while(p<s.length && ((s.chars[p]>='0' && s.chars[p]<='9') || s.chars[p]=='.' || s.chars[p]=='f' || s.chars[p]=='x' || (s.chars[p]>='A' && s.chars[p]<='F')))++p;color=thm.syntax_number;}
        else if((c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_' || c=='#'){
            while(p<s.length && ((s.chars[p]>='a' && s.chars[p]<='z') || (s.chars[p]>='A' && s.chars[p]<='Z') || (s.chars[p]>='0' && s.chars[p]<='9') || s.chars[p]=='_'))++p;
            static constexpr const char* words[]={"float","float2","float3","float4","uint","int","bool","void","return","if","else","for","while","struct","cbuffer","static","const","constexpr","noexcept","Texture2D","SamplerState","StructuredBuffer","discard"};
            for(const char* w:words)if(std::strlen(w)==p-a && !std::memcmp(w,s.chars+a,p-a)){color=thm.syntax_keyword;break;}
            if(c=='#')color=thm.syntax_number;
        }
        if(color.pack_rgba8()!=thm.text_code.pack_rgba8()){emit(out,count,a,p,color);++count;}
    }return count;
 }
uint32_t tokenize_cpp_hlsl_with_theme(Str s,SyntaxToken* out,uint32_t cap,const Theme& thm) noexcept {
    return tokenize_cpp_hlsl_emit(s,out,cap,thm,[](void* ptr,uint32_t i,uint32_t a,uint32_t z,Color color) noexcept {
        static_cast<SyntaxToken*>(ptr)[i]={a,z,color,kFontMono};
    });
}
}
uint32_t tokenize_cpp_hlsl(uint32_t,Str s,SyntaxToken* out,uint32_t cap,void*) noexcept {
    return tokenize_cpp_hlsl_with_theme(s,out,cap,active_theme(current_context()));
}
namespace {
bool lang_ieq(Str a, const char* b) noexcept {
    const size_t bl = std::strlen(b);
    if (!a.chars || a.length != bl) return false;
    for (size_t i = 0u; i < bl; ++i) {
        if (ed_ascii_lower(a.chars[i]) != b[i]) return false;
    }
    return true;
}
bool word_in_list(const char* s, uint32_t n, const char* const* list, size_t count, bool ci = false) noexcept {
    for (size_t i = 0u; i < count; ++i) {
        const char* w = list[i];
        const size_t wl = std::strlen(w);
        if (wl != n) continue;
        bool eq = true;
        for (size_t k = 0u; k < wl; ++k) {
            const char a = ci ? ed_ascii_lower(s[k]) : s[k];
            const char b = ci ? ed_ascii_lower(w[k]) : w[k];
            if (a != b) { eq = false; break; }
        }
        if (eq) return true;
    }
    return false;
}
EditorLanguage editor_language(Str language) noexcept {
    using enum EditorLanguage;
    if (lang_ieq(language, "diff") || lang_ieq(language, "patch")) return Diff;
    if (lang_ieq(language, "py") || lang_ieq(language, "python")) return Python;
    if (lang_ieq(language, "sh") || lang_ieq(language, "bash") || lang_ieq(language, "zsh") ||
        lang_ieq(language, "shell") || lang_ieq(language, "ps1") || lang_ieq(language, "powershell")) return Shell;
    if (lang_ieq(language, "yaml") || lang_ieq(language, "yml") || lang_ieq(language, "toml")) return Config;
    if (lang_ieq(language, "json") || lang_ieq(language, "jsonc")) return Json;
    if (lang_ieq(language, "sql")) return Sql;
    if (lang_ieq(language, "js") || lang_ieq(language, "jsx") || lang_ieq(language, "ts") ||
        lang_ieq(language, "tsx") || lang_ieq(language, "javascript") || lang_ieq(language, "typescript"))
        return JavaScript;
    if (lang_ieq(language, "rs") || lang_ieq(language, "rust")) return Rust;
    if (lang_ieq(language, "go") || lang_ieq(language, "golang")) return Go;
    if (lang_ieq(language, "html") || lang_ieq(language, "xml") || lang_ieq(language, "svg")) return Markup;
    if (lang_ieq(language, "css") || lang_ieq(language, "scss")) return Css;
    if (lang_ieq(language, "md") || lang_ieq(language, "markdown")) return Markdown;
    return Generic;
}

uint32_t tokenize_language_emit_stateful(
    EditorLanguage language, Str s, uint8_t in_state, uint8_t* out_state,
    void* out, uint32_t cap, const Theme& thm, TokenEmitFn emit) noexcept
{
    if (out_state) *out_state = in_state;
    if (!s.chars || s.length == 0u) return 0u;
    const auto safe_emit = [&](uint32_t& count, uint32_t a, uint32_t z, Color col) noexcept {
        if (out && emit && count < cap && z > a && col.pack_rgba8() != thm.text_code.pack_rgba8()) {
            emit(out, count, a, z, col);
            ++count;
        }
    };
    if (language == EditorLanguage::Diff) {
        if (out_state) *out_state = 0u;
        Color col = thm.text_code;
        if (s.chars[0] == '+') col = thm.syntax_string;
        else if (s.chars[0] == '-') col = thm.danger;
        else if (s.chars[0] == '@' && s.length >= 2u && s.chars[1] == '@') col = thm.syntax_keyword;
        uint32_t count = 0u;
        safe_emit(count, 0u, s.length, col);
        return count;
    }
    const bool is_py = language == EditorLanguage::Python;
    const bool is_sh = language == EditorLanguage::Shell;
    const bool is_yaml = language == EditorLanguage::Config;
    const bool is_json = language == EditorLanguage::Json;
    const bool is_sql = language == EditorLanguage::Sql;
    const bool is_js = language == EditorLanguage::JavaScript;
    const bool is_rust = language == EditorLanguage::Rust;
    const bool is_go = language == EditorLanguage::Go;
    const bool is_markup = language == EditorLanguage::Markup;
    const bool is_css = language == EditorLanguage::Css;
    const bool is_md = language == EditorLanguage::Markdown;
    const bool hash_comment = is_py || is_sh || is_yaml;
    const bool slash_comment = !is_py && !is_sh && !is_yaml && !is_sql && !is_markup && !is_md;
    const bool block_comment_ok = slash_comment || is_css || is_sql;

    static constexpr const char* kCommonKw[] = {
        "if","else","for","while","do","switch","case","default","break","continue","return",
        "true","false","null","nullptr","void","int","uint","float","double","bool","char",
        "struct","class","enum","union","const","static","extern","inline","constexpr","noexcept",
        "namespace","using","typedef","template","typename","auto","public","private","protected",
        "virtual","override","final","new","delete","this","sizeof","try","catch","throw","include"
    };
    static constexpr const char* kJsKw[] = {
        "function","let","var","export","import","from","as","async","await","of","in","typeof",
        "instanceof","interface","type","extends","implements","readonly","undefined","unknown",
        "never","any","string","number","boolean","keyof","declare","satisfies","yield"
    };
    static constexpr const char* kPyKw[] = {
        "def","elif","pass","lambda","with","yield","import","from","as","None","True","False",
        "and","or","not","in","is","assert","raise","finally","except","global","nonlocal","self","async","await"
    };
    static constexpr const char* kRustKw[] = {
        "fn","let","mut","pub","crate","mod","use","impl","trait","where","match","loop","unsafe",
        "move","ref","self","Self","super","dyn","async","await","as","in","type","u8","u16","u32",
        "u64","usize","i8","i16","i32","i64","isize","f32","f64","str","Option","Result","Some","None","Ok","Err"
    };
    static constexpr const char* kGoKw[] = {
        "func","package","import","var","type","interface","map","chan","go","defer","select","range",
        "fallthrough","nil","string","byte","rune","error","int32","int64","uint32","uint64","float32","float64"
    };
    static constexpr const char* kShKw[] = {
        "then","fi","elif","esac","done","in","function","local","export","unset","readonly","echo","exit","set"
    };
    static constexpr const char* kSqlKw[] = {
        "select","from","where","join","left","right","inner","outer","on","group","by","order",
        "having","limit","offset","insert","into","values","update","set","delete","create","table",
        "alter","drop","index","as","and","or","not","in","is","null","distinct","union","all","case","when","then","end"
    };

    const Color type_col = thm.accent_secondary.a ? thm.accent_secondary : thm.accent;
    uint32_t count = 0u, p = 0u;
    uint8_t st = in_state;

    // Resume carried-over multiline state from previous line.
    if (st == 1u) {
        // C/JS/TS/Go/CSS/SQL /* ... */
        while (p + 1u < s.length && !(s.chars[p] == '*' && s.chars[p + 1u] == '/')) ++p;
        if (p + 1u < s.length) { p += 2u; st = 0u; } else { p = s.length; }
        safe_emit(count, 0u, p, thm.syntax_comment);
    } else if (st >= 5u) {
        // Rust nested /* ... */ (depth = st - 4)
        uint32_t depth = uint32_t(st - 4u);
        while (p < s.length && depth > 0u) {
            if (p + 1u < s.length && s.chars[p] == '/' && s.chars[p + 1u] == '*') { ++depth; p += 2u; }
            else if (p + 1u < s.length && s.chars[p] == '*' && s.chars[p + 1u] == '/') { --depth; p += 2u; }
            else ++p;
        }
        st = (depth == 0u) ? 0u : static_cast<uint8_t>(depth < 250u ? (4u + depth) : 254u);
        safe_emit(count, 0u, p, thm.syntax_comment);
    } else if (st == 2u) {
        // JS/TS/Go multiline backtick literal
        while (p < s.length) {
            const char v = s.chars[p++];
            if (!is_go && v == '\\' && p < s.length) ++p;
            else if (v == '`') { st = 0u; break; }
        }
        safe_emit(count, 0u, p, thm.syntax_string);
    } else if (st == 3u || st == 4u) {
        // Python triple-quoted string (""" or ''')
        const char q = (st == 3u) ? '"' : '\'';
        while (p < s.length) {
            if (s.chars[p] == '\\' && p + 1u < s.length) { p += 2u; continue; }
            if (p + 2u < s.length && s.chars[p] == q && s.chars[p + 1u] == q && s.chars[p + 2u] == q) {
                p += 3u;
                st = 0u;
                break;
            }
            ++p;
        }
        safe_emit(count, 0u, p, thm.syntax_string);
    }

    if (st == 0u && p == 0u && is_md && s.chars[0] == '#') {
        safe_emit(count, 0u, s.length, thm.syntax_keyword);
        if (out_state) *out_state = 0u;
        return count;
    }

    while (p < s.length) {
        const uint32_t a = p;
        const char c = s.chars[p];
        Color col = thm.text_code;
        if (slash_comment && c == '/' && p + 1u < s.length && s.chars[p + 1u] == '/') {
            p = s.length;
            col = thm.syntax_comment;
        } else if (block_comment_ok && c == '/' && p + 1u < s.length && s.chars[p + 1u] == '*') {
            p += 2u;
            if (is_rust) {
                uint32_t depth = 1u;
                while (p < s.length && depth > 0u) {
                    if (p + 1u < s.length && s.chars[p] == '/' && s.chars[p + 1u] == '*') { ++depth; p += 2u; }
                    else if (p + 1u < s.length && s.chars[p] == '*' && s.chars[p + 1u] == '/') { --depth; p += 2u; }
                    else ++p;
                }
                if (depth > 0u) st = static_cast<uint8_t>(depth < 250u ? (4u + depth) : 254u);
            } else {
                while (p + 1u < s.length && !(s.chars[p] == '*' && s.chars[p + 1u] == '/')) ++p;
                if (p + 1u < s.length) { p += 2u; } else { p = s.length; st = 1u; }
            }
            col = thm.syntax_comment;
        } else if (is_sql && c == '-' && p + 1u < s.length && s.chars[p + 1u] == '-') {
            p = s.length;
            col = thm.syntax_comment;
        } else if (hash_comment && c == '#') {
            p = s.length;
            col = thm.syntax_comment;
        } else if (c == '#' && !is_css && !is_json && !is_md) {
            ++p;
            while (p < s.length && ed_is_ident_byte(s.chars[p])) ++p;
            col = thm.syntax_number;
        } else if (c == '@' && (is_py || is_js || is_css)) {
            ++p;
            while (p < s.length && (ed_is_ident_byte(s.chars[p]) || s.chars[p] == '-')) ++p;
            col = type_col;
        } else if (is_py && (c == '"' || c == '\'') && p + 2u < s.length && s.chars[p + 1u] == c && s.chars[p + 2u] == c) {
            p += 3u;
            bool closed = false;
            while (p < s.length) {
                if (s.chars[p] == '\\' && p + 1u < s.length) { p += 2u; continue; }
                if (p + 2u < s.length && s.chars[p] == c && s.chars[p + 1u] == c && s.chars[p + 2u] == c) {
                    p += 3u;
                    closed = true;
                    break;
                }
                ++p;
            }
            if (!closed) st = (c == '"') ? 3u : 4u;
            col = thm.syntax_string;
        } else if (c == '`' && (is_js || is_go || is_sh || is_md)) {
            ++p;
            bool closed = false;
            while (p < s.length) {
                const char v = s.chars[p++];
                if (!is_go && v == '\\' && p < s.length) ++p;
                else if (v == '`') { closed = true; break; }
            }
            if (!closed && (is_js || is_go)) st = 2u;
            col = thm.syntax_string;
        } else if (c == '"' || c == '\'') {
            ++p;
            while (p < s.length) {
                const char v = s.chars[p++];
                if (v == '\\' && p < s.length) ++p;
                else if (v == c) break;
            }
            if (is_json && c == '"') {
                uint32_t peek = p;
                while (peek < s.length && (s.chars[peek] == ' ' || s.chars[peek] == '\t')) ++peek;
                col = (peek < s.length && s.chars[peek] == ':') ? type_col : thm.syntax_string;
            } else {
                col = thm.syntax_string;
            }
        } else if (is_markup && c == '<') {
            ++p;
            if (p < s.length && s.chars[p] == '/') ++p;
            while (p < s.length && (ed_is_ident_byte(s.chars[p]) || s.chars[p] == '-')) ++p;
            col = thm.syntax_keyword;
        } else if (c >= '0' && c <= '9') {
            ++p;
            while (p < s.length && ((s.chars[p] >= '0' && s.chars[p] <= '9') ||
                   (s.chars[p] >= 'a' && s.chars[p] <= 'f') || (s.chars[p] >= 'A' && s.chars[p] <= 'F') ||
                   s.chars[p] == '.' || s.chars[p] == 'x' || s.chars[p] == 'X' || s.chars[p] == 'u' ||
                   s.chars[p] == 'l' || s.chars[p] == 'f' || s.chars[p] == '_')) {
                ++p;
            }
            col = thm.syntax_number;
        } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (is_sh && c == '$')) {
            ++p;
            while (p < s.length && (ed_is_ident_byte(s.chars[p]) || ((is_yaml || is_css) && s.chars[p] == '-'))) ++p;
            if (!out) continue;
            const uint32_t n = p - a;
            if (is_sh && c == '$') {
                col = type_col;
            } else if (is_yaml) {
                uint32_t peek = p;
                while (peek < s.length && s.chars[peek] == ' ') ++peek;
                if (peek < s.length && (s.chars[peek] == ':' || s.chars[peek] == '=')) col = type_col;
                else if (word_in_list(s.chars + a, n, kCommonKw, sizeof(kCommonKw) / sizeof(kCommonKw[0]))) col = thm.syntax_keyword;
            } else if (is_sql && word_in_list(s.chars + a, n, kSqlKw, sizeof(kSqlKw) / sizeof(kSqlKw[0]), true)) {
                col = thm.syntax_keyword;
            } else if (is_py && word_in_list(s.chars + a, n, kPyKw, sizeof(kPyKw) / sizeof(kPyKw[0]))) {
                col = thm.syntax_keyword;
            } else if (is_js && word_in_list(s.chars + a, n, kJsKw, sizeof(kJsKw) / sizeof(kJsKw[0]))) {
                col = thm.syntax_keyword;
            } else if (is_rust && word_in_list(s.chars + a, n, kRustKw, sizeof(kRustKw) / sizeof(kRustKw[0]))) {
                col = thm.syntax_keyword;
            } else if (is_go && word_in_list(s.chars + a, n, kGoKw, sizeof(kGoKw) / sizeof(kGoKw[0]))) {
                col = thm.syntax_keyword;
            } else if (is_sh && word_in_list(s.chars + a, n, kShKw, sizeof(kShKw) / sizeof(kShKw[0]))) {
                col = thm.syntax_keyword;
            } else if (word_in_list(s.chars + a, n, kCommonKw, sizeof(kCommonKw) / sizeof(kCommonKw[0]))) {
                col = thm.syntax_keyword;
            } else if (c >= 'A' && c <= 'Z' && !is_json && !is_sql) {
                col = type_col;
            }
        } else {
            ++p;
        }
        safe_emit(count, a, p, col);
        if (st != 0u) break;
    }
    if (out_state) *out_state = st;
    return count;
}
struct EditorLexDelimiters {
    char first = 0;
    char second = 0;
};
EditorLexDelimiters editor_lex_delimiters(EditorLanguage language, uint8_t state) noexcept {
    using enum EditorLanguage;
    if (state >= 5u) return {'*'};
    if (state == 4u) return {'\''};
    if (state == 3u) return {'"'};
    if (state == 2u) return {'`'};
    if (state == 1u) return {'*'};
    switch (language) {
    case Diff: case Shell: case Config: case Markup: case Markdown: return {};
    case Python: return {'"', '\''};
    case JavaScript: case Go: return {'/', '`'};
    default: return {'*'};
    }
}

bool editor_lex_may_change(const char* bytes, uint32_t length, EditorLexDelimiters chars) noexcept {
    return length && ((chars.first && std::memchr(bytes, chars.first, length)) ||
                      (chars.second && std::memchr(bytes, chars.second, length)));
}

bool editor_lex_range_may_change(const TextBuffer* buffer, uint32_t first, uint32_t end,
                                 EditorLexDelimiters chars) noexcept {
    const uint32_t start_byte = tb_start(buffer, first);
    const uint32_t end_byte = end < tb_lines(buffer) ? tb_start(buffer, end) : tb_len(buffer);
    for (uint32_t pos = start_byte; pos < end_byte;) {
        const Str span = tb_span(buffer, pos);
        const uint32_t count = std::min(span.length, end_byte - pos);
        if (editor_lex_may_change(span.chars, count, chars)) return true;
        pos += count;
    }
    return false;
}

constexpr Theme kEditorLexNoPaint = {};
constexpr uint8_t kEditorLexUnknown = UINT8_MAX;

bool editor_lex_advance(Arena& arena, const TextBuffer* buffer, EditorLanguage language,
                        uint32_t first, uint32_t end, uint8_t& state) noexcept {
    if (first == end || !editor_lex_range_may_change(buffer, first, end, editor_lex_delimiters(language, state))) return true;
    for (uint32_t line = first; line < end; ++line) {
        const size_t mark = arena.mark();
        const Str text = text_buffer_line(buffer, line, &arena);
        if (!text.chars) {
            arena.rewind(mark);
            return false;
        }
        if (editor_lex_may_change(text.chars, text.length, editor_lex_delimiters(language, state)))
            tokenize_language_emit_stateful(language, text, state, &state, nullptr, 0u, kEditorLexNoPaint, nullptr);
        arena.rewind(mark);
    }
    return true;
}

bool editor_lex_restart(Arena& arena, const TextBuffer* buffer, EditorLanguage language,
                        uint32_t target, uint8_t& state) noexcept {
    if (language != EditorLanguage::Generic && language != EditorLanguage::Css &&
        language != EditorLanguage::Sql && language != EditorLanguage::Json) return false;
    const uint32_t first = target - kEditorLexBlockLines;
    if (!editor_lex_range_may_change(buffer, first, target, {'*'})) return false;
    // Both possible incoming states must agree before the earlier source can be skipped.
    for (uint32_t cursor = target; cursor > first; --cursor) {
        const size_t mark = arena.mark();
        const Str text = text_buffer_line(buffer, cursor - 1u, &arena);
        const bool candidate = text.chars && editor_lex_may_change(text.chars, text.length, {'*'});
        uint8_t ordinary = 0u, comment = 1u;
        if (candidate) {
            tokenize_language_emit_stateful(language, text, 0u, &ordinary, nullptr, 0u, kEditorLexNoPaint, nullptr);
            tokenize_language_emit_stateful(language, text, 1u, &comment, nullptr, 0u, kEditorLexNoPaint, nullptr);
        }
        arena.rewind(mark);
        if (ordinary == comment) {
            state = ordinary;
            return editor_lex_advance(arena, buffer, language, cursor, target, state);
        }
    }
    return false;
}

bool editor_lex_prepare(EditorLexCache& cache, Arena& arena, const TextBuffer* buffer,
                        EditorLanguage language, uint32_t first, uint32_t end,
                        uint64_t previous_revision, uint32_t earliest_edit) noexcept {
    const uint32_t first_block = first / kEditorLexBlockLines;
    const uint32_t last_block = (end - 1u) / kEditorLexBlockLines;
    if (cache.capacity <= last_block) {
        const uint32_t capacity = std::max(last_block + 1u, std::max(kEditorLexInitialCheckpoints, cache.capacity * 2u));
        auto* mem = static_cast<uint8_t*>(std::realloc(cache.checkpoints, capacity));
        if (!mem) return false;
        std::memset(mem + cache.capacity, kEditorLexUnknown, capacity - cache.capacity);
        cache.checkpoints = mem;
        cache.capacity = capacity;
    }

    const uint64_t document_id = tb_document_id(buffer);
    const bool same_document = cache.document_id == document_id && cache.language == language;
    if (!same_document || cache.revision != buffer->version) {
        const uint32_t keep = same_document && cache.revision == previous_revision && earliest_edit != UINT32_MAX
            ? earliest_edit / kEditorLexBlockLines + 1u : 0u;
        if (keep < cache.capacity) std::memset(cache.checkpoints + keep, kEditorLexUnknown, cache.capacity - keep);
        cache.checkpoints[0] = 0u;
        cache.document_id = document_id;
        cache.revision = buffer->version;
        cache.language = language;
    }

    uint32_t known = first_block;
    while (cache.checkpoints[known] == kEditorLexUnknown) --known;
    uint8_t state = 0u;
    if (first_block - known > 1u &&
        editor_lex_restart(arena, buffer, language, first_block * kEditorLexBlockLines, state)) {
        known = first_block;
        cache.checkpoints[known] = state;
    }
    for (uint32_t block = known; block < last_block; ++block) {
        if (cache.checkpoints[block + 1u] != kEditorLexUnknown) continue;
        const uint32_t start = block * kEditorLexBlockLines;
        state = cache.checkpoints[block];
        if (!editor_lex_advance(arena, buffer, language, start, start + kEditorLexBlockLines, state)) return false;
        cache.checkpoints[block + 1u] = state;
    }
    return true;
}

uint32_t tokenize_language_with_theme_stateful(
    Str language, Str s, uint8_t in_state, uint8_t* out_state,
    SyntaxToken* out, uint32_t cap, const Theme& thm) noexcept
{
    return tokenize_language_emit_stateful(editor_language(language), s, in_state, out_state, out, cap, thm,
        [](void* ptr, uint32_t i, uint32_t a, uint32_t z, Color color) noexcept {
            static_cast<SyntaxToken*>(ptr)[i] = { a, z, color, kFontMono };
        });
}
} // namespace
uint32_t tokenize_language(Str language, uint32_t, Str line, SyntaxToken* out_tokens, uint32_t max_tokens) noexcept {
    return tokenize_language_with_theme_stateful(language, line, 0u, nullptr, out_tokens, max_tokens, active_theme(current_context()));
}
uint32_t tokenize_language_stateful(Str language, Str line, uint8_t in_state, uint8_t* out_state, SyntaxToken* out_tokens, uint32_t max_tokens) noexcept {
    return tokenize_language_with_theme_stateful(language, line, in_state, out_state, out_tokens, max_tokens, active_theme(current_context()));
}
struct EditorLine {
    Str text = {};
    uint32_t start = 0u;
    uint32_t index = 0u;
    float y_rel = 0.0f;
    float height = 0.0f;
    uint8_t diag_severity = 4u;
    bool has_fold_marker = false;
    uint8_t lex_in_state = 0u;
};
struct EditorMinimapRow {
    uint8_t indent = 0u;
    uint8_t span = 0u;
    Color tint = {};
};
struct EditorZoneFill {
    float y_rel = 0.0f;
    float height_px = 0.0f;
    Color fill_color = {};
};
struct CodeEditorExtra {
    CodeEditorDesc desc = {};
    Theme scoped_theme = {};
    EditorLine* lines = nullptr;
    uint32_t count = 0u;
    uint32_t cursor = 0u, anchor = 0u, active_line = 0u;
    bool focused = false, wrap_affinity = false;
    float caret_x = 0.0f;
    double scroll = 0.0, total_h = 0.0;
    float scroll_x = 0.0f, stride = 20.0f, gutter = 60.0f, wrap_w = 0.0f;
    Str composition = {};
    std::span<const ImeClause> clauses = {};
    uint32_t comp_cursor = 0u, comp_selection = 0u;
    Str ghost_text = {};
    Str search_query = {};
    bool search_case_sensitive = false;
    EditorCursor* extra_cursors = nullptr;
    uint32_t extra_cursor_count = 0u;
    EditorZoneFill* zone_fills = nullptr;
    uint32_t zone_fill_count = 0u;
    CodeInlayHint* inlay_hints = nullptr;
    uint32_t inlay_hint_count = 0u;
    CodeInlineHighlight* inline_highlights = nullptr;
    uint32_t inline_highlight_count = 0u;
    CodeOverviewMarker* overview_markers = nullptr;
    uint32_t overview_marker_count = 0u;
    uint32_t total_lines = 0u;
    Str sticky_header_text = {};
    Str language = {};
    int32_t gutter_sel_start = -1;
    int32_t gutter_sel_end = -1;
    uint32_t bracket_a_byte = UINT32_MAX;
    uint32_t bracket_b_byte = UINT32_MAX;
    EditorMinimapRow* minimap_rows = nullptr;
    uint32_t minimap_row_count = 0u;
    float minimap_w = 0.0f;
};
namespace {
constexpr float kEditorMinimapWidth = 72.0f;
float editor_minimap_width(const CodeEditorDesc& d, float box_w) noexcept {
    return (d.show_minimap && !d.auto_height && box_w > 200.0f) ? kEditorMinimapWidth : 0.0f;
}
struct EditorWrapMeasureCtx {
    Context* ctx = nullptr;
    TextBuffer* buf = nullptr;
    uint16_t font_id = kInvalidFont;
    float font_size_px = 14.0f;
    float stride = 20.0f;
    uint32_t tab_width = 4u;
    float wrap_w = 0.0f;
    const EditorExtEntry* ext = nullptr;
};
struct InlayHintMetrics {
    float text_w = 0.0f;
    float pad_x = 0.0f;
    float box_w = 0.0f;
    float inline_advance = 0.0f;
    bool  clamped = false;
};
constexpr float kInlayInlineGap = 3.0f;
InlayHintMetrics measure_inlay_hint_raw(
    Context* ctx, uint16_t font_id, float font_size_px, uint32_t tab_width, Str text, Color bg, Color border) noexcept
{
    const float hint_sz = std::fmax(9.0f, font_size_px * 0.88f);
    float hw = 0.0f, unused = 0.0f, total = 0.0f;
    measure_line_segment_x(ctx, font_id, text.chars ? text.chars : "", text.length, text.length, 0u,
        hint_sz, 0.0f, false, true, &hw, &unused, &total, tab_width);
    const float pad_x = (bg.a > 0u || border.a > 0u) ? 5.0f : 0.0f;
    const float box_w = hw + pad_x * 2.0f;
    return { hw, pad_x, box_w, box_w + kInlayInlineGap * 2.0f, false };
}
InlayHintMetrics measure_inlay_hint(Context* ctx, const CodeEditorDesc& d, Str text, Color bg, Color border) noexcept {
    return measure_inlay_hint_raw(ctx, d.font_id, d.font_size_px, d.tab_width, text, bg, border);
}
struct InlineInlayBudget {
    Context* ctx = nullptr;
    uint16_t font_id = 0u;
    float font_size_px = 14.0f;
    uint32_t tab_width = 4u;
    float wrap_w = 0.0f;
    uint32_t last_g_start = UINT32_MAX;
    float remaining_w = 0.0f;

    static InlineInlayBudget make(Context* ctx, uint16_t font_id, float font_size_px, uint32_t tab_width, float wrap_w) noexcept {
        if (wrap_w <= 0.0f) return {};
        const float base_px = (font_size_px > 0.0f) ? font_size_px : 14.0f;
        return { ctx, font_id, base_px, tab_width, wrap_w, UINT32_MAX, 0.0f };
    }

    InlayHintMetrics apply(Str text, uint32_t range_start, uint32_t g_rel, InlayHintMetrics m) noexcept {
        if (wrap_w <= 0.0f) return m;
        const uint32_t g_abs = range_start + g_rel;
        if (g_abs != last_g_start) {
            last_g_start = g_abs;
            float g_adv = 0.0f;
            if (text.chars && g_rel < text.length) {
                const uint32_t g_end = (text.chars[g_rel] == '\t')
                    ? (g_rel + 1u)
                    : utf8_next_grapheme(text.chars, text.length, g_rel);
                if (g_end > g_rel) {
                    float unused = 0.0f, total = 0.0f;
                    measure_line_segment_x(ctx, font_id, text.chars + g_rel, g_end - g_rel,
                        g_end - g_rel, 0u, font_size_px, 0.0f, false, true, &g_adv, &unused, &total, tab_width);
                }
            }
            remaining_w = wrapped_inline_inset_max_w(wrap_w, font_size_px, g_adv);
        }
        if (m.inline_advance <= remaining_w) {
            remaining_w -= m.inline_advance;
            return m;
        }
        const float avail = remaining_w;
        remaining_w = 0.0f;
        if (avail <= kInlayInlineGap * 2.0f + 4.0f) {
            return { 0.0f, 0.0f, 0.0f, 0.0f, true };
        }
        const float box_w = avail - kInlayInlineGap * 2.0f;
        const float pad_x = std::fmin(m.pad_x, std::fmax(0.0f, (box_w - 2.0f) * 0.5f));
        const float text_w = std::fmax(0.0f, box_w - pad_x * 2.0f);
        return { text_w, pad_x, box_w, avail, true };
    }
};
template <typename HintGetter>
std::span<const WrappedInlineInset> build_line_wrap_insets(
    Context* ctx,
    uint16_t font_id,
    float font_size_px,
    uint32_t tab_width,
    float wrap_w,
    Str line_s,
    uint32_t hint_begin,
    uint32_t hint_end,
    HintGetter&& get_hint) noexcept
{
    if (!ctx || !line_s.chars || line_s.length == 0u || hint_begin >= hint_end) return {};
    uint32_t n_inline = 0u;
    for (uint32_t hi = hint_begin; hi < hint_end; ++hi) {
        const CodeInlayHint h = get_hint(hi);
        if (h.col_byte >= line_s.length) break;
        if (h.text.chars && h.text.length > 0u) ++n_inline;
    }
    if (n_inline == 0u) return {};
    auto* buf = ctx->frame_arena.alloc_uninit<WrappedInlineInset>(n_inline);
    if (!buf) return {};
    InlineInlayBudget budget = InlineInlayBudget::make(ctx, font_id, font_size_px, tab_width, wrap_w);
    uint32_t out_n = 0u;
    for (uint32_t hi = hint_begin; hi < hint_end; ++hi) {
        const CodeInlayHint h = get_hint(hi);
        if (h.col_byte >= line_s.length) break;
        if (!h.text.chars || h.text.length == 0u) continue;
        const uint32_t off = utf8_grapheme_start_at(line_s.chars, line_s.length, h.col_byte);
        const float adv = budget.apply(
            line_s, 0u, off, measure_inlay_hint_raw(ctx, font_id, font_size_px, tab_width, h.text, h.background, h.border_color)).inline_advance;
        if (adv <= 0.0f) continue;
        if (out_n > 0u && buf[out_n - 1u].byte_offset == off) {
            buf[out_n - 1u].width_px += adv;
        } else {
            buf[out_n++] = { off, adv };
        }
    }
    return { buf, out_n };
}
struct InlayHintRange {
    uint32_t begin = 0u;
    uint32_t end = 0u;
};
InlayHintRange ed_inlay_range(const EditorExtEntry* ext, uint32_t line_idx) noexcept {
    if (!ext || ext->inlay_hint_count == 0u || !ext->inlay_hints) return {};
    uint32_t lo = 0u, hi = ext->inlay_hint_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (ext->inlay_hints[mid].line_index < line_idx) lo = mid + 1u;
        else hi = mid;
    }
    uint32_t end = lo;
    while (end < ext->inlay_hint_count && ext->inlay_hints[end].line_index == line_idx) ++end;
    return { lo, end };
}
InlayHintRange extra_inlay_range(const CodeEditorExtra* e, uint32_t line_idx) noexcept {
    if (!e || e->inlay_hint_count == 0u || !e->inlay_hints) return {};
    uint32_t lo = 0u, hi = e->inlay_hint_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (e->inlay_hints[mid].line_index < line_idx) lo = mid + 1u;
        else hi = mid;
    }
    uint32_t end = lo;
    while (end < e->inlay_hint_count && e->inlay_hints[end].line_index == line_idx) ++end;
    return { lo, end };
}
bool ed_has_inline_inlays(const EditorExtEntry* ext, uint32_t line_idx, uint32_t line_len) noexcept {
    if (line_len == 0u) return false;
    const InlayHintRange r = ed_inlay_range(ext, line_idx);
    return r.begin < r.end && ext->inlay_hints[r.begin].col_byte < line_len;
}
bool extra_has_inline_inlays(const CodeEditorExtra* e, uint32_t line_idx, uint32_t line_len) noexcept {
    if (line_len == 0u) return false;
    const InlayHintRange r = extra_inlay_range(e, line_idx);
    return r.begin < r.end && e->inlay_hints[r.begin].col_byte < line_len;
}
std::span<const WrappedInlineInset> ed_wrap_insets(
    Context* ctx, uint16_t font_id, float font_size_px, uint32_t tab_width, float wrap_w,
    const EditorExtEntry* ext, uint32_t line_idx, Str line_s) noexcept
{
    if (!ed_has_inline_inlays(ext, line_idx, line_s.length)) return {};
    const InlayHintRange r = ed_inlay_range(ext, line_idx);
    return build_line_wrap_insets(ctx, font_id, font_size_px, tab_width, wrap_w, line_s, r.begin, r.end,
        [&](uint32_t hi) noexcept -> CodeInlayHint {
            const auto& sh = ext->inlay_hints[hi];
            return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
        });
}
std::span<const WrappedInlineInset> extra_wrap_insets(
    Context* ctx, const CodeEditorDesc& d, const CodeEditorExtra* e, uint32_t line_idx, Str line_s) noexcept
{
    if (!extra_has_inline_inlays(e, line_idx, line_s.length)) return {};
    const InlayHintRange r = extra_inlay_range(e, line_idx);
    return build_line_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, e->wrap_w, line_s, r.begin, r.end,
        [&](uint32_t hi) noexcept -> CodeInlayHint {
            return e->inlay_hints[hi];
        });
}
uint64_t hash_ed_inlay_layout(const EditorExtEntry* ext) noexcept {
    if (!ext || ext->inlay_hint_count == 0u || !ext->inlay_hints) return 0u;
    uint64_t h = 14695981039346656037ull;
    const auto mix = [&](const void* p, size_t n) noexcept {
        const auto* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0u; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    mix(&ext->inlay_hint_count, sizeof(ext->inlay_hint_count));
    for (uint32_t i = 0u; i < ext->inlay_hint_count; ++i) {
        const auto& sh = ext->inlay_hints[i];
        mix(&sh.line_index, sizeof(sh.line_index));
        mix(&sh.col_byte, sizeof(sh.col_byte));
        mix(&sh.text_len, sizeof(sh.text_len));
        if (sh.text_len > 0u && ext->inlay_text_blob) {
            mix(ext->inlay_text_blob + sh.text_off, sh.text_len);
        }
        const uint8_t has_pad = (sh.background.a > 0u || sh.border_color.a > 0u) ? 1u : 0u;
        mix(&has_pad, sizeof(has_pad));
    }
    return h ? h : 1u;
}
float editor_x(Context* ctx, const CodeEditorDesc& d, Str s, uint32_t p, CaretAffinity affinity = CaretAffinity::Automatic) noexcept {
    float x = 0.0f;
    measure_line_segment_x(ctx, d.font_id, s.chars ? s.chars : "", s.length, p, 0u, d.font_size_px, 0.0f, false, true, &x, nullptr, nullptr, d.tab_width, affinity);
    return x;
}
float editor_chunk_width(Context* ctx, const CodeEditorDesc& d, Str chunk) noexcept {
    float width = 0.0f;
    measure_line_segment_x(ctx, d.font_id, chunk.chars, chunk.length, 0u, 0u,
        d.font_size_px, 0.0f, false, true, nullptr, nullptr, &width, d.tab_width);
    return width;
}
uint32_t editor_hit(Context* ctx, const CodeEditorDesc& d, Str s, float x, CaretAffinity* affinity) noexcept {
    return hit_line_segment_x(ctx, d.font_id, s.chars ? s.chars : "", s.length, d.font_size_px, 0.0f, false, d.tab_width, x, nullptr, affinity);
}
template <typename HintGetter>
float editor_x_segmented(
    Context* ctx,
    const CodeEditorDesc& d,
    Str sub_s,
    uint32_t range_start,
    uint32_t total_line_len,
    uint32_t col_in_sub,
    bool after_hint_at_col,
    float wrap_w,
    uint32_t hint_begin,
    uint32_t hint_end,
    HintGetter&& get_hint,
    CaretAffinity affinity = CaretAffinity::Automatic) noexcept
{
    if (col_in_sub > sub_s.length) col_in_sub = sub_s.length;
    if (hint_begin >= hint_end || total_line_len == 0u) {
        return editor_x(ctx, d, sub_s, col_in_sub, affinity);
    }
    const uint32_t range_end = range_start + sub_s.length;
    const uint32_t target_abs = range_start + col_in_sub;
    InlineInlayBudget budget = InlineInlayBudget::make(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w);
    float pen_x = 0.0f;
    uint32_t pos_sub = 0u;
    for (uint32_t hi = hint_begin; hi < hint_end; ++hi) {
        const CodeInlayHint h = get_hint(hi);
        if (h.col_byte >= total_line_len) break;
        if (!h.text.chars || h.text.length == 0u) continue;
        if (h.col_byte < range_start) continue;
        if (h.col_byte >= range_end) break;
        const uint32_t h_rel = utf8_grapheme_start_at(sub_s.chars, sub_s.length, h.col_byte - range_start);
        const uint32_t h_abs = range_start + h_rel;
        if (h_abs > target_abs || (h_abs == target_abs && !after_hint_at_col)) {
            return pen_x + editor_x(ctx, d, {sub_s.chars + pos_sub, h_rel - pos_sub}, col_in_sub - pos_sub, affinity);
        }
        if (h_rel > pos_sub) {
            const Str chunk = { sub_s.chars + pos_sub, h_rel - pos_sub };
            pen_x += editor_chunk_width(ctx, d, chunk);
            pos_sub = h_rel;
        }
        pen_x += budget.apply(sub_s, range_start, h_rel, measure_inlay_hint(ctx, d, h.text, h.background, h.border_color)).inline_advance;
    }
    if (pos_sub == sub_s.length) return pen_x;
    const Str tail = {sub_s.chars + pos_sub, sub_s.length - pos_sub};
    return pen_x + editor_x(ctx, d, tail, col_in_sub - pos_sub, affinity);
}
template <typename HintGetter>
uint32_t editor_hit_segmented(
    Context* ctx,
    const CodeEditorDesc& d,
    Str sub_s,
    uint32_t range_start,
    uint32_t total_line_len,
    float target_x,
    float wrap_w,
    bool* out_past_end,
    uint32_t hint_begin,
    uint32_t hint_end,
    HintGetter&& get_hint,
    CaretAffinity* affinity = nullptr) noexcept
{
    if (out_past_end) *out_past_end = false;
    if (!sub_s.chars || sub_s.length == 0u) return 0u;
    if (hint_begin >= hint_end || total_line_len == 0u) {
        return hit_line_segment_x(ctx, d.font_id, sub_s.chars, sub_s.length, d.font_size_px, 0.0f, false, d.tab_width, target_x, out_past_end, affinity);
    }
    const uint32_t range_end = range_start + sub_s.length;
    InlineInlayBudget budget = InlineInlayBudget::make(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w);
    float pen_x = 0.0f;
    uint32_t pos_sub = 0u;
    for (uint32_t hi = hint_begin; hi < hint_end; ++hi) {
        const CodeInlayHint h = get_hint(hi);
        if (h.col_byte >= total_line_len) break;
        if (!h.text.chars || h.text.length == 0u) continue;
        if (h.col_byte < range_start) continue;
        if (h.col_byte >= range_end) break;
        const uint32_t h_rel = utf8_grapheme_start_at(sub_s.chars, sub_s.length, h.col_byte - range_start);
        if (h_rel > pos_sub) {
            const Str chunk = { sub_s.chars + pos_sub, h_rel - pos_sub };
            const float cw = editor_chunk_width(ctx, d, chunk);
            if (target_x <= pen_x + cw) {
                return pos_sub + hit_line_segment_x(ctx, d.font_id, chunk.chars, chunk.length, d.font_size_px, 0.0f, false, d.tab_width, target_x - pen_x, nullptr, affinity);
            }
            pen_x += cw;
            pos_sub = h_rel;
        }
        const float adv = budget.apply(sub_s, range_start, h_rel, measure_inlay_hint(ctx, d, h.text, h.background, h.border_color)).inline_advance;
        if (adv > 0.0f && target_x < pen_x + adv) {
            return h_rel;
        }
        pen_x += adv;
    }
    if (pos_sub < sub_s.length) {
        const Str tail = { sub_s.chars + pos_sub, sub_s.length - pos_sub };
        return pos_sub + hit_line_segment_x(ctx, d.font_id, tail.chars, tail.length, d.font_size_px, 0.0f, false, d.tab_width, target_x - pen_x, out_past_end, affinity);
    }
    if (out_past_end) *out_past_end = (target_x >= pen_x);
    return sub_s.length;
}
float editor_x_ext(Context* ctx, const CodeEditorDesc& d, const EditorExtEntry* ext, uint32_t line_idx, Str s, uint32_t col, bool after_hint = true, CaretAffinity affinity = CaretAffinity::Automatic) noexcept {
    if (!ed_has_inline_inlays(ext, line_idx, s.length)) return editor_x(ctx, d, s, col, affinity);
    const InlayHintRange r = ed_inlay_range(ext, line_idx);
    return editor_x_segmented(ctx, d, s, 0u, s.length, col, after_hint, 0.0f, r.begin, r.end, [&](uint32_t hi) noexcept -> CodeInlayHint {
        const auto& sh = ext->inlay_hints[hi];
        return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
    }, affinity);
}
TextVisualPos editor_byte_to_visual(Context* ctx, const CodeEditorDesc& d, const EditorExtEntry* ext,
    uint32_t line_idx, Str line, uint32_t col, float wrap_w, bool wrap_affinity, CaretAffinity affinity = CaretAffinity::Automatic) noexcept
{
    if (wrap_w <= 0.0f) return { .x = editor_x_ext(ctx, d, ext, line_idx, line, col, true, affinity) };
    const size_t mark = ctx->frame_arena.mark();
    const auto insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, line_idx, line);
    float x = 0.0f;
    const WrappedSubline sub = locate_wrapped_offset(
        ctx, d.font_id, line.chars, line.length, col, wrap_affinity,
        d.font_size_px, 0.0f, false, d.tab_width, wrap_w, &x, insets, affinity);
    if (ed_has_inline_inlays(ext, line_idx, line.length)) {
        const InlayHintRange r = ed_inlay_range(ext, line_idx);
        const Str sub_s = { line.chars + sub.start, sub.end - sub.start };
        x = editor_x_segmented(ctx, d, sub_s, sub.start, line.length, col - sub.start, true, wrap_w, r.begin, r.end,
            [&](uint32_t hi) noexcept -> CodeInlayHint {
                const auto& sh = ext->inlay_hints[hi];
                return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
            }, affinity);
    }
    ctx->frame_arena.rewind(mark);
    return { .x = x, .line_idx = sub.sub_idx };
}
uint32_t editor_hit_ext(Context* ctx, const CodeEditorDesc& d, const EditorExtEntry* ext, uint32_t line_idx, Str s, float x, CaretAffinity* affinity = nullptr) noexcept {
    if (!ed_has_inline_inlays(ext, line_idx, s.length)) return editor_hit(ctx, d, s, x, affinity);
    const InlayHintRange r = ed_inlay_range(ext, line_idx);
    return editor_hit_segmented(ctx, d, s, 0u, s.length, x, 0.0f, nullptr, r.begin, r.end, [&](uint32_t hi) noexcept -> CodeInlayHint {
        const auto& sh = ext->inlay_hints[hi];
        return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
    }, affinity);
}
float editor_x_extra_range(Context* ctx, const CodeEditorDesc& d, const CodeEditorExtra* e, uint32_t line_idx, Str sub_s, uint32_t range_start, uint32_t total_line_len, uint32_t col_in_sub, bool after_hint = true, CaretAffinity affinity = CaretAffinity::Automatic) noexcept {
    if (!extra_has_inline_inlays(e, line_idx, total_line_len)) return editor_x(ctx, d, sub_s, col_in_sub, affinity);
    const InlayHintRange r = extra_inlay_range(e, line_idx);
    return editor_x_segmented(ctx, d, sub_s, range_start, total_line_len, col_in_sub, after_hint, e->wrap_w, r.begin, r.end, [&](uint32_t hi) noexcept -> CodeInlayHint {
        return e->inlay_hints[hi];
    }, affinity);
}
uint32_t ed_step_visible_line(const EditorExtEntry* ext, uint32_t cur_line, int32_t delta, uint32_t n_lines) noexcept {
    if (n_lines == 0u) return 0u;
    const uint32_t vis_count = ed_visible_row(ext, n_lines);
    if (vis_count == 0u) return 0u;
    const uint32_t cur_row = ed_visible_row(ext, cur_line);
    const bool folded = ed_is_line_folded(ext, cur_line);
    int64_t base_row = static_cast<int64_t>(cur_row);
    if (folded && delta > 0 && base_row > 0) {
        --base_row;
    }
    const int64_t target_row = std::clamp<int64_t>(base_row + static_cast<int64_t>(delta), 0, static_cast<int64_t>(vis_count - 1u));
    return ed_document_line(ext, static_cast<uint32_t>(target_row));
}
float editor_wrap_width(const CodeEditorDesc& d, float box_w, float gutter) noexcept {
    if (!d.word_wrap || box_w <= 0.0f) return 0.0f;
    const float mm = editor_minimap_width(d, box_w);
    const float avail = box_w - gutter - mm - d.padding.left - d.padding.right - 14.0f - 3.0f;
    return (avail > 6.0f) ? avail : 0.0f;
}
Str splice_editor_line(Arena* arena, Str line_text, uint32_t caret_col, Str comp) noexcept {
    if (!comp.chars || comp.length == 0u) return line_text;
    const uint32_t col = caret_col <= line_text.length ? caret_col : line_text.length;
    char* sp = arena->alloc<char>(size_t(line_text.length) + size_t(comp.length) + 1u);
    if (!sp) return line_text;
    if (col > 0u && line_text.chars) std::memcpy(sp, line_text.chars, col);
    std::memcpy(sp + col, comp.chars, comp.length);
    if (line_text.length > col && line_text.chars) std::memcpy(sp + col + comp.length, line_text.chars + col, line_text.length - col);
    sp[line_text.length + comp.length] = 0;
    return { sp, line_text.length + comp.length };
}
double measure_preedit_delta_h(
    Context* ctx,
    const CodeEditorDesc& d,
    TextBuffer* b,
    VarVirtualListCache* vc,
    uint32_t row,
    uint32_t line,
    uint32_t col_byte,
    Str comp,
    float stride,
    float wrap_w,
    float* out_comp_h) noexcept
{
    const float base_h = editor_vlist_height(vc, row);
    if (!comp.chars || comp.length == 0u || wrap_w <= 0.0f) {
        if (out_comp_h) *out_comp_h = base_h;
        return 0.0;
    }
    const size_t mk = ctx->frame_arena.mark();
    const Str line_s = text_buffer_line(b, line, &ctx->frame_arena);
    const Str spl = splice_editor_line(&ctx->frame_arena, line_s, col_byte, comp);
    const uint32_t subs = count_wrapped_sublines(
        ctx, d.font_id, spl.chars, spl.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w);
    ctx->frame_arena.rewind(mk);
    const float comp_h = float(subs > 0u ? subs : 1u) * stride;
    if (out_comp_h) *out_comp_h = comp_h;
    return double(comp_h) - double(base_h);
}
float editor_measure_row_height(uint32_t row, void* ud) noexcept {
    const auto* m = static_cast<const EditorWrapMeasureCtx*>(ud);
    if (!m || !m->ctx || !m->buf || m->wrap_w <= 0.0f) {
        return m ? m->stride : 20.0f;
    }
    const size_t mark = m->ctx->frame_arena.mark();
    const uint32_t doc_line = ed_document_line(m->ext, row);
    const Str s = text_buffer_line(m->buf, doc_line, &m->ctx->frame_arena);
    const auto insets = ed_wrap_insets(m->ctx, m->font_id, m->font_size_px, m->tab_width, m->wrap_w, m->ext, doc_line, s);
    const uint32_t sublines = count_wrapped_sublines(
        m->ctx, m->font_id, s.chars, s.length, m->font_size_px, 0.0f, false, m->tab_width, m->wrap_w, insets);
    m->ctx->frame_arena.rewind(mark);
    return static_cast<float>(sublines > 0u ? sublines : 1u) * m->stride;
}
uint32_t editor_wrapped_hit(
    Context* ctx,
    const CodeEditorDesc& d,
    const EditorExtEntry* ext,
    uint32_t line_idx,
    Str s,
    uint32_t target_sub,
    float local_x,
    float wrap_w,
    bool* out_wrap_affinity,
    CaretAffinity* affinity = nullptr) noexcept
{
    if (out_wrap_affinity) *out_wrap_affinity = false;
    if (!s.chars || s.length == 0u) return 0u;
    const size_t hit_mark = ctx->frame_arena.mark();
    const auto insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, line_idx, s);
    WrappedSubline picked = {};
    bool matched = false;
    for_each_wrapped_subline(ctx, d.font_id, s.chars, s.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w,
        [&](const WrappedSubline& sub) noexcept {
            picked = sub;
            if (sub.sub_idx == target_sub) {
                matched = true;
                return false;
            }
            return true;
        }, insets);
    ctx->frame_arena.rewind(hit_mark);
    (void)matched;
    bool past_end = false;
    const Str sub_s = { s.chars + picked.start, picked.end - picked.start };
    uint32_t rel = 0u;
    if (ed_has_inline_inlays(ext, line_idx, s.length)) {
        const InlayHintRange r = ed_inlay_range(ext, line_idx);
        rel = editor_hit_segmented(ctx, d, sub_s, picked.start, s.length, local_x, wrap_w, &past_end, r.begin, r.end,
            [&](uint32_t hi) noexcept -> CodeInlayHint {
                const auto& sh = ext->inlay_hints[hi];
                return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
            }, affinity);
    } else {
        rel = hit_line_segment_x(
            ctx, d.font_id, sub_s.chars, sub_s.length,
            d.font_size_px, 0.0f, false, d.tab_width, local_x, &past_end, affinity);
    }
    if (out_wrap_affinity) {
        *out_wrap_affinity = (picked.start + rel == picked.end) && (picked.end < s.length) && past_end;
    }
    return picked.start + rel;
}
void step_wrapped_visual_line(
    Context* ctx,
    TextBuffer* b,
    const CodeEditorDesc& d,
    const EditorExtEntry* ext,
    uint32_t cur_line,
    uint32_t cur_col,
    bool cur_aff,
    int32_t visual_delta,
    float wrap_w,
    float* io_pref_x,
    uint32_t* out_byte,
    bool* out_aff) noexcept
{
    const uint32_t n_lines = tb_lines(b);
    const uint32_t vis_count = ed_visible_row(ext, n_lines);
    if (vis_count == 0u) {
        *out_byte = 0u;
        *out_aff = false;
        return;
    }
    const size_t mk0 = ctx->frame_arena.mark();
    const Str cur_s = text_buffer_line(b, cur_line, &ctx->frame_arena);
    const auto cur_insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, cur_line, cur_s);
    float cur_x = 0.0f;
    const WrappedSubline cur_sub = locate_wrapped_offset(
        ctx, d.font_id, cur_s.chars, cur_s.length, cur_col, cur_aff,
        d.font_size_px, 0.0f, false, d.tab_width, wrap_w, &cur_x, cur_insets);
    if (ed_has_inline_inlays(ext, cur_line, cur_s.length)) {
        const InlayHintRange r = ed_inlay_range(ext, cur_line);
        const Str sub_s = { cur_s.chars ? cur_s.chars + cur_sub.start : "", cur_sub.end - cur_sub.start };
        cur_x = editor_x_segmented(ctx, d, sub_s, cur_sub.start, cur_s.length,
            cur_col >= cur_sub.start ? (cur_col - cur_sub.start) : 0u, true, wrap_w, r.begin, r.end,
            [&](uint32_t hi) noexcept -> CodeInlayHint {
                const auto& sh = ext->inlay_hints[hi];
                return { sh.line_index, sh.col_byte, Str{ ext->inlay_text_blob + sh.text_off, sh.text_len }, sh.color, sh.background, sh.border_color, sh.radius_px };
            });
    }
    if (*io_pref_x < 0.0f) {
        *io_pref_x = cur_x;
    }
    const uint32_t line_subs = count_wrapped_sublines(
        ctx, d.font_id, cur_s.chars, cur_s.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w, cur_insets);
    ctx->frame_arena.rewind(mk0);
    const uint32_t cur_subs = (line_subs > 0u) ? line_subs : 1u;

    const bool cur_folded = ed_is_line_folded(ext, cur_line);
    const uint32_t cur_row = ed_visible_row(ext, cur_line);
    uint32_t t_row = cur_row;
    uint32_t t_line = cur_line;
    uint32_t t_sub = cur_sub.sub_idx;
    if (visual_delta < 0) {
        uint32_t rem = static_cast<uint32_t>(-visual_delta);
        if (!cur_folded && rem <= t_sub) {
            t_sub -= rem;
        } else {
            if (!cur_folded) {
                rem -= t_sub;
            }
            t_sub = 0u;
            while (rem > 0u) {
                if (t_row == 0u) {
                    if (!cur_folded && visual_delta == -1 && cur_row == 0u && cur_sub.sub_idx == 0u) {
                        *out_byte = 0u;
                        *out_aff = false;
                        return;
                    }
                    t_line = ed_document_line(ext, 0u);
                    t_sub = 0u;
                    break;
                }
                --t_row;
                t_line = ed_document_line(ext, t_row);
                const size_t mk = ctx->frame_arena.mark();
                const Str ls = text_buffer_line(b, t_line, &ctx->frame_arena);
                const auto t_insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, t_line, ls);
                uint32_t cnt = count_wrapped_sublines(
                    ctx, d.font_id, ls.chars, ls.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w, t_insets);
                ctx->frame_arena.rewind(mk);
                if (cnt == 0u) cnt = 1u;
                if (rem <= cnt) {
                    t_sub = cnt - rem;
                    rem = 0u;
                } else {
                    rem -= cnt;
                }
            }
        }
    } else if (visual_delta > 0) {
        uint32_t rem = static_cast<uint32_t>(visual_delta);
        if (!cur_folded && t_sub + rem < cur_subs) {
            t_sub += rem;
        } else {
            if (!cur_folded) {
                rem -= (cur_subs - 1u - t_sub);
                t_sub = cur_subs - 1u;
            } else {
                t_row = (cur_row > 0u) ? (cur_row - 1u) : 0u;
                t_line = ed_document_line(ext, t_row);
                t_sub = 0u;
            }
            while (rem > 0u) {
                if (t_row + 1u >= vis_count) {
                    t_line = ed_document_line(ext, vis_count - 1u);
                    if (!cur_folded && visual_delta == 1 && cur_row + 1u == vis_count && cur_sub.sub_idx + 1u == cur_subs) {
                        *out_byte = text_buffer_line_end(b, t_line);
                        *out_aff = false;
                        return;
                    }
                    const size_t mk = ctx->frame_arena.mark();
                    const Str ls = text_buffer_line(b, t_line, &ctx->frame_arena);
                    const auto t_insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, t_line, ls);
                    const uint32_t cnt = count_wrapped_sublines(
                        ctx, d.font_id, ls.chars, ls.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w, t_insets);
                    ctx->frame_arena.rewind(mk);
                    t_sub = (cnt > 0u) ? (cnt - 1u) : 0u;
                    break;
                }
                ++t_row;
                t_line = ed_document_line(ext, t_row);
                const size_t mk = ctx->frame_arena.mark();
                const Str ls = text_buffer_line(b, t_line, &ctx->frame_arena);
                const auto t_insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, t_line, ls);
                uint32_t cnt = count_wrapped_sublines(
                    ctx, d.font_id, ls.chars, ls.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w, t_insets);
                ctx->frame_arena.rewind(mk);
                if (cnt == 0u) cnt = 1u;
                if (rem <= cnt) {
                    t_sub = rem - 1u;
                    rem = 0u;
                } else {
                    rem -= cnt;
                }
            }
        }
    }

    const size_t mk_hit = ctx->frame_arena.mark();
    const Str ts = text_buffer_line(b, t_line, &ctx->frame_arena);
    const uint32_t hit = editor_wrapped_hit(ctx, d, ext, t_line, ts, t_sub, *io_pref_x, wrap_w, out_aff);
    ctx->frame_arena.rewind(mk_hit);
    *out_byte = tb_start(b, t_line) + hit;
}
Str editor_slice(Context* ctx, const TextBuffer* b, uint32_t a, uint32_t z) noexcept {
    char* p = ctx->frame_arena.alloc<char>(size_t(z - a) + 1u);
    if (!p) return {};
    tb_copy(b, a, z, p);
    p[z - a] = 0;
    return { p, z - a };
}
float editor_gutter(const CodeEditorDesc& d, uint32_t lines, float eff_font_px) noexcept {
    const float tag_w = (d.line_decorator && d.gutter_tag_width_px > 0.0f) ? d.gutter_tag_width_px : 0.0f;
    if (!d.show_line_numbers && tag_w <= 0.0f) return 0.0f;
    if (d.gutter_width_px > 0.0f) return d.gutter_width_px + tag_w;
    float num_w = 0.0f;
    if (d.show_line_numbers) {
        uint32_t digits = 1u;
        while (lines >= 10u) { lines /= 10u; ++digits; }
        num_w = float(digits) * eff_font_px * 0.65f + 20.0f;
    }
    return num_w + tag_w;
}
}
// Only a collapsed UI caret snaps. Nonempty programmatic ranges and low-level
// TextBuffer edits retain their explicit, scalar-aligned byte offsets.
static void editor_snap_caret(const TextBuffer* b, uint32_t& cursor, uint32_t& anchor) noexcept {
    if (cursor == anchor) cursor = anchor = buffer_grapheme_start_at(b, tb_len(b), cursor, tb_span);
}
void code_editor_set_cursor(uint32_t id, uint32_t a, uint32_t c, bool reveal) noexcept {
    auto* ctx = current_context();
    if (!ctx || !id) return;
    auto* ws = state_map_get_or_insert(*ctx->active_ui, id);
    WidgetCold* cold = ensure_widget_cold(ws);
    if (!cold) return;
    const bool valid_backing = cold->edit_text_buffer && cold->sel_text_epoch == ctx->arena_epoch;
    cold->edit_initialized = true;
    cold->edit_cursor = valid_backing ? tb_clamp(cold->edit_text_buffer, c) : c;
    cold->edit_sel_anchor = valid_backing ? tb_clamp(cold->edit_text_buffer, a) : a;
    if (valid_backing) editor_snap_caret(cold->edit_text_buffer, cold->edit_cursor, cold->edit_sel_anchor);
    cold->edit_wrap_affinity = false;
    cold->edit_affinity = CaretAffinity::Automatic;
    cold->editor_reveal = reveal;
    cold->edit_preferred_x = -1.0f;
    request_redraw(ctx);
}
void code_editor_scroll_to_line(uint32_t id, uint32_t line, AlignY align) noexcept {
    auto* ctx = current_context();
    if (!ctx || !id) return;
    auto* ws = state_map_get_or_insert(*ctx->active_ui, id);
    WidgetCold* cold = ensure_widget_cold(ws);
    if (!cold) return;
    ws->is_user_element = true;
    EditorExtEntry* ext = find_editor_ext(ctx->active_ui, id);
    uint32_t row = ed_visible_row(ext, line);
    if (ed_is_line_folded(ext, line)) --row;
    double y = double(row) * cold->vlist_stride;
    float lh = cold->vlist_stride;
    if (auto* vc = editor_vlist_find(ctx->active_ui, id)) {
        if (vc->item_count > 0u) {
            const uint32_t clamped = std::min(row, vc->item_count - 1u);
            y = editor_vlist_current_row_top(vc, clamped);
            lh = editor_vlist_current_height(vc, clamped);
            row = clamped;
        }
    }
    ed_update_zone_heights(ext);
    y += ed_zones_before_line(ext, ed_document_line(ext, row));
    if (align == AlignY::Center) y -= (double(ws->viewport_dim.y) - double(lh)) * 0.5;
    if (align == AlignY::Bottom) y -= double(ws->viewport_dim.y) - double(lh);
    cold->vscroll_pos_y = clamp_double(y, 0.0, cold->vscroll_max_y);
    cold->vscroll_vel_y = 0.0;
    cold->editor_scroll_pending = true;
    cold->editor_scroll_line = line;
    cold->editor_scroll_align = static_cast<uint8_t>(align);
    request_redraw(ctx);
}

void free_editor_ext_entries(WindowUiState* ui) noexcept {
    if (!ui) return;
    for (uint32_t i = 0u; i < ui->editor_ext_count; ++i) {
        std::free(ui->editor_exts[i].ghost_text);
        std::free(ui->editor_exts[i].search_query);
        std::free(ui->editor_exts[i].folds);
        std::free(ui->editor_exts[i].extra_cursors);
        std::free(ui->editor_exts[i].view_zones);
        std::free(ui->editor_exts[i].resolved_zones);
        std::free(ui->editor_exts[i].inlay_hints);
        std::free(ui->editor_exts[i].inlay_text_blob);
        std::free(ui->editor_exts[i].inline_highlights);
        std::free(ui->editor_exts[i].overview_markers);
        std::free(ui->editor_exts[i].lex.checkpoints);
    }
    std::free(ui->editor_exts);
    ui->editor_exts = nullptr;
    ui->editor_ext_count = 0u;
    ui->editor_ext_cap = 0u;
}

void code_editor_set_inline_completion(uint32_t editor_id, Str ghost_text) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (!ghost_text.chars || ghost_text.length == 0u) {
        if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
            ext->ghost_len = 0u;
            if (ext->ghost_text) ext->ghost_text[0] = '\0';
            request_redraw(ctx);
        }
        return;
    }
    if (EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id)) {
        if (ed_assign_str(&ext->ghost_text, &ext->ghost_len, &ext->ghost_cap, ghost_text)) {
            request_redraw(ctx);
        }
    }
}

bool code_editor_completion_accepted(uint32_t editor_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    const EditorExtEntry* ext = find_editor_ext_const(ctx->active_ui, editor_id);
    return ext && ext->completion_accepted;
}

bool code_editor_completion_dismissed(uint32_t editor_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    const EditorExtEntry* ext = find_editor_ext_const(ctx->active_ui, editor_id);
    return ext && ext->completion_dismissed;
}

void code_editor_set_search_highlights(uint32_t editor_id, Str query, bool case_sensitive) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (!query.chars || query.length == 0u) {
        if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
            ext->search_len = 0u;
            if (ext->search_query) ext->search_query[0] = '\0';
            ext->search_case_sensitive = case_sensitive;
            request_redraw(ctx);
        }
        return;
    }
    if (EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id)) {
        if (ed_assign_str(&ext->search_query, &ext->search_len, &ext->search_cap, query)) {
            ext->search_case_sensitive = case_sensitive;
            request_redraw(ctx);
        }
    }
}

bool code_editor_set_fold(uint32_t editor_id, uint32_t start_line, uint32_t end_line, bool collapsed) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u || end_line <= start_line) return false;
    EditorExtEntry* ext = collapsed ? ensure_editor_ext(ctx->active_ui, editor_id) : find_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return !collapsed;
    const uint32_t i = ed_fold_lower_bound(ext, start_line);
    const bool found = i < ext->fold_count && ext->folds[i].start_line == start_line;
    const uint32_t tail = ext->fold_count - i;
    if (collapsed) {
        if (found) {
            if (ext->folds[i].end_line == end_line) return true;
        } else {
            if (ext->fold_count == ext->fold_cap) {
                const uint32_t cap = ext->fold_cap ? ext->fold_cap * 2u : 8u;
                auto* folds = static_cast<EditorExtEntry::FoldRange*>(std::realloc(ext->folds, size_t(cap) * sizeof(*ext->folds)));
                if (!folds) return false;
                ext->folds = folds;
                ext->fold_cap = cap;
            }
            if (tail) std::memmove(ext->folds + i + 1u, ext->folds + i, size_t(tail) * sizeof(*ext->folds));
            ++ext->fold_count;
        }
        ext->folds[i] = { start_line, end_line, 0u, 0u, 0u };
    } else {
        if (!found || ext->folds[i].end_line != end_line) return true;
        if (tail > 1u) std::memmove(ext->folds + i, ext->folds + i + 1u, size_t(tail - 1u) * sizeof(*ext->folds));
        --ext->fold_count;
    }
    ed_update_fold_index(ext, i);
    request_redraw(ctx);
    return true;
}

bool code_editor_is_line_folded(uint32_t editor_id, uint32_t line) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    return ed_is_line_folded(find_editor_ext_const(ctx->active_ui, editor_id), line);
}

bool code_editor_add_cursor(uint32_t editor_id, uint32_t byte_offset) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    uint32_t off = byte_offset;
    uint32_t primary_off = UINT32_MAX;
    if (WidgetState* ws = state_map_find(&ctx->active_ui->states, editor_id); ws && ws->cold) {
        const WidgetCold* cold = ws->cold;
        if (cold->edit_text_buffer && cold->sel_text_epoch == ctx->arena_epoch) {
            off = tb_clamp(cold->edit_text_buffer, off);
            off = buffer_grapheme_start_at(cold->edit_text_buffer, tb_len(cold->edit_text_buffer), off, tb_span);
            primary_off = tb_clamp(cold->edit_text_buffer, cold->edit_cursor);
        } else if (cold->edit_initialized) {
            primary_off = cold->edit_cursor;
        }
    }
    if (primary_off != UINT32_MAX && off == primary_off) return false;
    EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return false;
    for (uint32_t i = 0u; i < ext->extra_cursor_count; ++i) {
        if (ext->extra_cursors[i].byte == off) return false;
    }
    if (!ed_append_cursor(ext, {off, off})) return false;
    request_redraw(ctx);
    return true;
}

void code_editor_clear_extra_cursors(uint32_t editor_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
        if (ext->extra_cursor_count > 0u) {
            ext->extra_cursor_count = 0u;
            request_redraw(ctx);
        }
    }
}

uint32_t code_editor_cursor_count(uint32_t editor_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return 0u;
    const EditorExtEntry* ext = find_editor_ext_const(ctx->active_ui, editor_id);
    return 1u + (ext ? ext->extra_cursor_count : 0u);
}

Vec2 code_editor_scroll_offset(uint32_t editor_id) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return {};
    const WidgetState* ws = state_map_find(&ctx->active_ui->states, editor_id);
    const WidgetCold* cold = ws ? ws->cold : nullptr;
    return cold ? Vec2{cold->edit_scroll_x, static_cast<float>(cold->vscroll_pos_y)} : Vec2{};
}

void code_editor_set_scroll_offset(uint32_t editor_id, Vec2 offset, bool stop_momentum) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (!std::isfinite(offset.x) || !std::isfinite(offset.y)) return;
    WidgetState* ws = state_map_get_or_insert(*ctx->active_ui, editor_id);
    WidgetCold* cold = ensure_widget_cold(ws);
    if (!cold) return;
    cold->edit_scroll_x = std::fmax(0.0f, offset.x);
    cold->vscroll_pos_y = clamp_double(double(offset.y), 0.0, cold->vscroll_max_y > 0.0 ? cold->vscroll_max_y : std::fmax(0.0, double(offset.y)));
    if (stop_momentum) cold->vscroll_vel_y = 0.0;
    cold->editor_scroll_pending = false;
    request_redraw(ctx);
}

bool code_editor_set_view_zones(uint32_t editor_id, std::span<const CodeViewZone> zones) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    if (zones.empty()) {
        code_editor_clear_view_zones(editor_id);
        return true;
    }
    EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return false;
    if (zones.size() > 4096u) return SDL_SetError("code_editor_set_view_zones: too many zones");
    const uint32_t n = static_cast<uint32_t>(zones.size());
    if (n > ext->view_zone_cap) {
        uint32_t next_cap = ext->view_zone_cap ? ext->view_zone_cap : 8u;
        while (next_cap < n) next_cap *= 2u;
        void* mem = std::realloc(ext->view_zones, size_t(next_cap) * sizeof(*ext->view_zones));
        if (!mem) return false;
        ext->view_zones = static_cast<EditorExtEntry::IndexedViewZone*>(mem);
        ext->view_zone_cap = next_cap;
    }
    uint32_t out = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        const CodeViewZone& z = zones[i];
        if (!std::isfinite(z.height_px) || z.height_px <= 0.0f) continue;
        ext->view_zones[out++] = {z, i, 0.0};
    }
    std::sort(ext->view_zones, ext->view_zones + out, [](const auto& a, const auto& b) noexcept {
        if (a.zone.after_line != b.zone.after_line) return a.zone.after_line < b.zone.after_line;
        if (a.zone.above_line != b.zone.above_line) return a.zone.above_line;
        return a.input_order < b.input_order;
    });
    ext->view_zone_count = out;
    ext->zone_heights_dirty = true;
    request_redraw(ctx);
    return true;
}

void code_editor_clear_view_zones(uint32_t editor_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
        ext->view_zone_count = 0u;
        ext->resolved_zone_count = 0u;
        request_redraw(ctx);
    }
}

bool code_editor_get_view_zone_bounds(uint32_t editor_id, uint32_t zone_id, Rect* out_bounds, Rect* out_viewport_clip) noexcept {
    const Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u || zone_id == 0u) return false;
    const EditorExtEntry* ext = find_editor_ext_const(ctx->active_ui, editor_id);
    if (!ext || ext->resolved_frame == 0u || ext->resolved_frame + 1u < ctx->active_ui->frame_index) return false;
    for (uint32_t i = 0u; i < ext->resolved_zone_count; ++i) {
        if (ext->resolved_zones[i].zone_id == zone_id) {
            if (out_bounds) *out_bounds = ext->resolved_zones[i].screen_bounds;
            if (out_viewport_clip) *out_viewport_clip = ext->viewport_clip_rect;
            return true;
        }
    }
    return false;
}

bool code_editor_begin_view_zone(uint32_t editor_id, uint32_t zone_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->in_frame) return false;
    Rect zb = {}, vp = {};
    if (!code_editor_get_view_zone_bounds(editor_id, zone_id, &zb, &vp)) return false;
    if (zb.w <= 0.0f || zb.h <= 0.0f || vp.w <= 0.0f || vp.h <= 0.0f) return false;
    if (!zb.intersects(vp)) return false;
    begin_box({
        .id = id_index(id_index(editor_id, zone_id), 0x72565A30u),
        .axis = Axis::Col,
        .width = Sizing::fixed(vp.w),
        .height = Sizing::fixed(vp.h),
        .clip_children = true,
        .attach_to = AttachTo::Root,
        .anchor_parent = Anchor::TopLeft,
        .floating_offset = {vp.x, vp.y},
        .z_index = 18,
        .pointer_passthrough = true,
    });
    begin_box({
        .id = id_index(id_index(editor_id, zone_id), 0x72565A31u),
        .axis = Axis::Col,
        .width = Sizing::fixed(zb.w),
        .height = Sizing::fixed(zb.h),
        .clip_children = true,
        .attach_to = AttachTo::Parent,
        .anchor_parent = Anchor::TopLeft,
        .floating_offset = {zb.x - vp.x, zb.y - vp.y},
        .z_index = 19,
        .clip_to_parent = true,
    });
    return true;
}

void code_editor_end_view_zone() noexcept {
    end_box();
    end_box();
}

bool code_editor_set_inlay_hints(uint32_t editor_id, std::span<const CodeInlayHint> hints) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    if (hints.empty()) {
        code_editor_clear_inlay_hints(editor_id);
        return true;
    }
    EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return false;
    const uint32_t n = static_cast<uint32_t>(hints.size() <= 4096u ? hints.size() : 4096u);
    uint32_t total_text = 0u;
    uint32_t valid_count = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        if (!hints[i].text.chars || hints[i].text.length == 0u) continue;
        const uint32_t raw_tlen = hints[i].text.length <= 512u ? hints[i].text.length : 512u;
        const uint32_t tlen = utf8_clamp_boundary(hints[i].text.chars, hints[i].text.length, raw_tlen);
        if (tlen == 0u) continue;
        if (total_text > (1u << 20) - tlen - 1u) break;
        total_text += tlen + 1u;
        ++valid_count;
    }
    if (valid_count == 0u) {
        if (ext->inlay_hint_count != 0u) {
            ext->inlay_hint_count = 0u;
            ext->inlay_layout_hash = 0u;
            ext->wrap_inlays_dirty = true;
            request_redraw(ctx);
        }
        return true;
    }
    if (valid_count > ext->inlay_hint_cap) {
        uint32_t next_cap = ext->inlay_hint_cap ? ext->inlay_hint_cap : 16u;
        while (next_cap < valid_count) next_cap *= 2u;
        void* mem = std::realloc(ext->inlay_hints, size_t(next_cap) * sizeof(StoredInlayHint));
        if (!mem) return false;
        ext->inlay_hints = static_cast<StoredInlayHint*>(mem);
        ext->inlay_hint_cap = next_cap;
    }
    if (total_text > ext->inlay_text_cap) {
        uint32_t next_cap = ext->inlay_text_cap ? ext->inlay_text_cap : 256u;
        while (next_cap < total_text) next_cap *= 2u;
        void* mem = std::realloc(ext->inlay_text_blob, next_cap);
        if (!mem) return false;
        ext->inlay_text_blob = static_cast<char*>(mem);
        ext->inlay_text_cap = next_cap;
    }
    uint32_t out_idx = 0u;
    uint32_t text_off = 0u;
    for (uint32_t i = 0u; i < n && out_idx < valid_count; ++i) {
        const CodeInlayHint& h = hints[i];
        if (!h.text.chars || h.text.length == 0u) continue;
        const uint32_t raw_tlen = h.text.length <= 512u ? h.text.length : 512u;
        const uint32_t tlen = utf8_clamp_boundary(h.text.chars, h.text.length, raw_tlen);
        if (tlen == 0u) continue;
        std::memcpy(ext->inlay_text_blob + text_off, h.text.chars, tlen);
        ext->inlay_text_blob[text_off + tlen] = '\0';
        ext->inlay_hints[out_idx++] = {
            h.line_index, h.col_byte, text_off, tlen,
            h.color, h.background, h.border_color,
            std::isfinite(h.radius_px) ? std::fmax(0.0f, h.radius_px) : 4.0f,
        };
        text_off += tlen + 1u;
    }
    ext->inlay_hint_count = out_idx;
    if (out_idx > 1u) {
        std::sort(ext->inlay_hints, ext->inlay_hints + out_idx, [](const StoredInlayHint& a, const StoredInlayHint& b_h) noexcept {
            if (a.line_index != b_h.line_index) return a.line_index < b_h.line_index;
            if (a.col_byte != b_h.col_byte) return a.col_byte < b_h.col_byte;
            return a.text_off < b_h.text_off;
        });
    }
    const uint64_t next_hash = hash_ed_inlay_layout(ext);
    if (next_hash != ext->inlay_layout_hash) {
        ext->inlay_layout_hash = next_hash;
        ext->wrap_inlays_dirty = true;
    }
    request_redraw(ctx);
    return true;
}

void code_editor_clear_inlay_hints(uint32_t editor_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
        if (ext->inlay_hint_count != 0u || ext->inlay_layout_hash != 0u) {
            ext->inlay_hint_count = 0u;
            ext->inlay_layout_hash = 0u;
            ext->wrap_inlays_dirty = true;
            request_redraw(ctx);
        }
    }
}

bool code_editor_set_inline_highlights(uint32_t editor_id, std::span<const CodeInlineHighlight> highlights) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    if (highlights.empty()) {
        code_editor_clear_inline_highlights(editor_id);
        return true;
    }
    EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return false;
    const uint32_t n = static_cast<uint32_t>(highlights.size() <= 16384u ? highlights.size() : 16384u);
    if (n > ext->inline_highlight_cap) {
        uint32_t next_cap = ext->inline_highlight_cap ? ext->inline_highlight_cap : 32u;
        while (next_cap < n) next_cap *= 2u;
        void* mem = std::realloc(ext->inline_highlights, size_t(next_cap) * sizeof(CodeInlineHighlight));
        if (!mem) return false;
        ext->inline_highlights = static_cast<CodeInlineHighlight*>(mem);
        ext->inline_highlight_cap = next_cap;
    }
    uint32_t out = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        CodeInlineHighlight h = highlights[i];
        if (h.end_col_byte <= h.start_col_byte) continue;
        if (h.background.a == 0u && h.border_color.a == 0u) continue;
        h.radius_px = std::isfinite(h.radius_px) ? std::fmax(0.0f, h.radius_px) : 3.0f;
        ext->inline_highlights[out++] = h;
    }
    ext->inline_highlight_count = out;
    if (out > 1u) {
        // Stable sort by line_index only so overlapping highlights on the same line keep exact caller paint order.
        auto* order = static_cast<uint32_t*>(std::malloc(size_t(out) * sizeof(uint32_t)));
        auto* tmp = order ? static_cast<CodeInlineHighlight*>(std::malloc(size_t(out) * sizeof(CodeInlineHighlight))) : nullptr;
        if (order && tmp) {
            for (uint32_t i = 0u; i < out; ++i) order[i] = i;
            std::sort(order, order + out, [&](uint32_t a, uint32_t b_i) noexcept {
                const uint32_t la = ext->inline_highlights[a].line_index;
                const uint32_t lb = ext->inline_highlights[b_i].line_index;
                return la != lb ? (la < lb) : (a < b_i);
            });
            for (uint32_t i = 0u; i < out; ++i) tmp[i] = ext->inline_highlights[order[i]];
            std::memcpy(ext->inline_highlights, tmp, size_t(out) * sizeof(CodeInlineHighlight));
        } else {
            // Zero-allocation insertion sort fallback (stable on line_index).
            for (uint32_t i = 1u; i < out; ++i) {
                const CodeInlineHighlight key = ext->inline_highlights[i];
                uint32_t j = i;
                while (j > 0u && ext->inline_highlights[j - 1u].line_index > key.line_index) {
                    ext->inline_highlights[j] = ext->inline_highlights[j - 1u];
                    --j;
                }
                ext->inline_highlights[j] = key;
            }
        }
        std::free(tmp);
        std::free(order);
    }
    request_redraw(ctx);
    return true;
}

void code_editor_clear_inline_highlights(uint32_t editor_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
        ext->inline_highlight_count = 0u;
        request_redraw(ctx);
    }
}

bool code_editor_set_overview_markers(uint32_t editor_id, std::span<const CodeOverviewMarker> markers) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return false;
    if (markers.empty()) {
        code_editor_clear_overview_markers(editor_id);
        return true;
    }
    EditorExtEntry* ext = ensure_editor_ext(ctx->active_ui, editor_id);
    if (!ext) return false;
    const uint32_t n = static_cast<uint32_t>(markers.size() <= 4096u ? markers.size() : 4096u);
    if (n > ext->overview_marker_cap) {
        uint32_t next_cap = ext->overview_marker_cap ? ext->overview_marker_cap : 32u;
        while (next_cap < n) next_cap *= 2u;
        void* mem = std::realloc(ext->overview_markers, size_t(next_cap) * sizeof(CodeOverviewMarker));
        if (!mem) return false;
        ext->overview_markers = static_cast<CodeOverviewMarker*>(mem);
        ext->overview_marker_cap = next_cap;
    }
    uint32_t out = 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        if (markers[i].color.a == 0u) continue;
        ext->overview_markers[out++] = markers[i];
    }
    ext->overview_marker_count = out;
    request_redraw(ctx);
    return true;
}

void code_editor_clear_overview_markers(uint32_t editor_id) noexcept {
    Context* ctx = current_context();
    if (!ctx || !ctx->active_ui || editor_id == 0u) return;
    if (EditorExtEntry* ext = find_editor_ext(ctx->active_ui, editor_id)) {
        ext->overview_marker_count = 0u;
        request_redraw(ctx);
    }
}
CodeEditorResult code_editor(const CodeEditorDesc& input) noexcept {
    auto* ctx = current_context();
    if (!ctx || !ctx->in_frame || !input.id || !input.buffer || !input.buffer->data) return {};
    const Theme& thm = active_theme(ctx);
    CodeEditorDesc d = input;
    d.scroll_fade_px=std::isfinite(d.scroll_fade_px) && d.scroll_fade_px>0 ? d.scroll_fade_px : 0;
    d.tab_width = d.tab_width ? d.tab_width : 4u;
    d.tab_width = d.tab_width > 32u ? 32u : d.tab_width;
    d.font_size_px = d.font_size_px > 0.0f ? d.font_size_px : 13.0f;
    d.background = resolve_theme_color(d.background, thm.bg_input);
    d.gutter_background = resolve_theme_color(d.gutter_background, thm.bg_popup);
    d.active_line_color = resolve_theme_color(d.active_line_color, thm.active_line);
    d.selection_color = resolve_theme_color(d.selection_color, thm.selection);
    d.gutter_active_text_color = resolve_theme_color(d.gutter_active_text_color, thm.text_secondary);
    d.gutter_text_color = resolve_theme_color(d.gutter_text_color, thm.text_disabled);
    d.text_color = resolve_theme_color(d.text_color, thm.text_code);
    d.caret_color = resolve_theme_color(d.caret_color, thm.accent);
    d.composition_color = resolve_theme_color(d.composition_color, thm.warning);
    d.border_color = resolve_theme_color(d.border_color, thm.border_control);
    d.focus_border_color = resolve_theme_color(d.focus_border_color, thm.accent);
    d.radius = resolve_theme_corners(d.radius, Corners::all(thm.radius_control_px));

    const float eff_font_px = scaled_font_span_px(ctx, d.font_id, d.font_size_px);
    const float stride = d.line_height_px > 0.0f ? d.line_height_px : std::floor(std::fmax(eff_font_px * 1.25f, d.font_size_px * 1.50f) + 0.5f);
    auto& ui = *ctx->active_ui;
    auto* ws = state_map_get_or_insert(ui, d.id);
    WidgetCold* cold = ensure_widget_cold(ws);
    if (!cold) return {};
    if (d.auto_height) d.show_scrollbar = false;
    ws->is_user_element = true;
    ws->is_focusable = true;
    ws->focus_scope = ui.modal_scope && focus_scope_contains(ui, ui.modal_scope) ? ui.modal_scope : ui.focus_scope;
    ws->is_virtual_list = !d.auto_height;
    ws->is_scroll_y = !d.auto_height;
    ws->is_text_input_writable = !d.read_only;
    cold->edit_text_buffer = d.buffer;
    track_editor_borrow(ui, *ws);
    cold->editor_show_scrollbar = d.show_scrollbar;
    cold->sel_text_epoch = ctx->arena_epoch;
    cold->sel_text_ptr = nullptr;
    cold->sel_text_len = 0u;
    cold->vlist_stride = stride;
    cold->edit_initialized = true;
    if (reserve_focus(&ui)) ui.focus_order[ui.focus_count++] = d.id;
    if (ui.modal_needs_focus && focus_scope_contains(ui, ui.modal_scope)) {
        ui.focus_id = d.id;
        ui.modal_needs_focus = false;
        clear_ime_composition(ctx);
    }

    TextBuffer* b = d.buffer;
    uint32_t c = tb_clamp(b, cold->edit_cursor);
    uint32_t a = tb_clamp(b, cold->edit_sel_anchor);
    editor_snap_caret(b, c, a);
    if (c != cold->edit_cursor) {
        cold->edit_wrap_affinity = false;
        cold->edit_affinity = CaretAffinity::Automatic;
    }
    const bool can_undo = !d.read_only && b->undo_cursor > 0u && b->undo_cursor <= b->undo_count;
    const bool can_redo = !d.read_only && b->undo_cursor < b->undo_count;
    const TextInputMenuResult menu = text_input_menu({.id=d.id,.read_only=d.read_only},tb_len(b),c!=a,can_undo,can_redo);
    const uint32_t menu_key = menu.key;
    ws=state_map_find(&ui.states,d.id);
    cold = ensure_widget_cold(ws);
    if (!cold) return {};
    const bool focus = ui.focus_id == d.id && (!ui.modal_scope || focus_scope_contains(ui, ui.modal_scope));
    bool changed = false;
    EditorExtEntry* ext = find_editor_ext(&ui, d.id);
    if (ext) {
        ext->completion_accepted = false;
        ext->completion_dismissed = false;
    }
    const auto sanitize_extra_cursors = [&]() noexcept {
        if (!ext || !ext->extra_cursor_count) return;
        auto* cursors = ext->extra_cursors;
        for (uint32_t i = 0u; i < ext->extra_cursor_count; ++i) {
            cursors[i].byte = tb_clamp(b, cursors[i].byte);
            cursors[i].anchor = tb_clamp(b, cursors[i].anchor);
            editor_snap_caret(b, cursors[i].byte, cursors[i].anchor);
        }
        auto* end = cursors + ext->extra_cursor_count;
        const auto less = [](EditorCursor lhs, EditorCursor rhs) noexcept {
            return lhs.byte < rhs.byte || (lhs.byte == rhs.byte && lhs.anchor < rhs.anchor);
        };
        if (!std::is_sorted(cursors, end, less)) std::sort(cursors, end, less);
        uint32_t keep = 0u;
        for (auto* it = cursors; it != end; ++it) {
            if (it->byte == c && it->anchor == a) continue;
            if (keep && it->byte == cursors[keep - 1u].byte && it->anchor == cursors[keep - 1u].anchor) continue;
            cursors[keep++] = *it;
        }
        ext->extra_cursor_count = keep;
    };
    sanitize_extra_cursors();

    const float gutter = editor_gutter(d, tb_lines(b), eff_font_px);
    const Rect bounds = ws->last_box_logical;
    const float known_box_h = (bounds.h > 0.0f)
        ? bounds.h
        : ((d.height.kind == SizingKind::Fixed && d.height.value > 0.0f) ? d.height.value : 400.0f);
    const float view_h = known_box_h > d.padding.top + d.padding.bottom ? known_box_h - d.padding.top - d.padding.bottom : 400.0f;
    const float origin_x = bounds.x + d.padding.left + gutter;
    const float origin_y = bounds.y + d.padding.top;
    const float known_box_w = (bounds.w > 0.0f)
        ? bounds.w
        : ((d.width.kind == SizingKind::Fixed && d.width.value > 0.0f) ? d.width.value : 0.0f);
    const float minimap_w = editor_minimap_width(d, known_box_w);
    const float sb_w = d.show_scrollbar ? 14.0f : 0.0f;
    const float minimap_x = (minimap_w > 0.0f && bounds.w > 0.0f) ? (bounds.x + bounds.w - sb_w - minimap_w) : 0.0f;
    const float wrap_w = d.word_wrap ? editor_wrap_width(d, known_box_w, gutter) : 0.0f;
    if (wrap_w > 0.0f) {
        cold->edit_scroll_x = 0.0f;
    } else {
        cold->edit_wrap_affinity = false;
    }

    const uint32_t pre_lines = tb_lines(b);
    const uint32_t pre_rows = ed_visible_row(ext, pre_lines);
    EditorWrapMeasureCtx mctx = { ctx, b, d.font_id, d.font_size_px, stride, d.tab_width, wrap_w, ext };
    VarVirtualListCache* vc = nullptr;
    if (wrap_w > 0.0f) {
        const bool external_dirty = (cold->edit_wrap_version != 0u && b->version != cold->edit_wrap_version);
        const bool style_dirty = (cold->edit_wrap_width != wrap_w) ||
            (cold->edit_wrap_tab_width != d.tab_width) ||
            (cold->edit_wrap_font_size != d.font_size_px) ||
            (cold->edit_wrap_font_id != d.font_id) || (cold->edit_wrap_font_revision != ctx->atlas.font_revision);
        vc = editor_vlist_prepare(&ui, d.id, pre_rows, stride, editor_measure_row_height, &mctx);
        if (vc && (external_dirty || style_dirty || (ext && (ext->wrap_folds_dirty || ext->wrap_inlays_dirty)))) {
            editor_vlist_reset(vc);
            if (ext) {
                ext->wrap_folds_dirty = false;
                ext->wrap_inlays_dirty = false;
            }
        }
    } else {
        if (auto* stale_vc = editor_vlist_find(&ui, d.id)) {
            editor_vlist_free(stale_vc);
        }
        cold->edit_wrap_version = 0u;
        cold->edit_wrap_lines = 0u;
        cold->edit_wrap_width = 0.0f;
    }

    const bool has_zones = ext && ext->view_zone_count > 0u;
    ed_update_zone_heights(ext);
    uint32_t preedit_row = UINT32_MAX;
    double preedit_delta_h = 0.0;
    float comp_active_h = stride;
    if (vc && focus && !d.read_only && ui.ime_owner == d.id && ui.ime_preedit.count > 0u) {
        const TextLineCol pos = text_buffer_line_col(b, c);
        if (!ed_is_line_folded(ext, pos.line)) {
            preedit_row = ed_visible_row(ext, pos.line);
            preedit_delta_h = measure_preedit_delta_h(ctx, d, b, vc, preedit_row, pos.line, pos.col_byte,
                {ui.ime_preedit.data, ui.ime_preedit.count}, stride, wrap_w, &comp_active_h);
        }
    }
    const auto text_top = [&](uint32_t row, uint32_t line) noexcept {
        const double base = vc ? editor_vlist_row_top(vc, row) : double(row) * stride;
        return base + ed_zones_before_line(ext, line) + (row > preedit_row ? preedit_delta_h : 0.0);
    };
    const auto text_height = [&](uint32_t row) noexcept {
        if (row == preedit_row) return comp_active_h;
        return vc ? editor_vlist_height(vc, row) : stride;
    };
    const auto row_at_y = [&](double y, uint32_t rows) noexcept -> uint32_t {
        if (y <= 0.0) return 0u;
        if (!has_zones && preedit_delta_h == 0.0) {
            return vc ? editor_vlist_find_first_at_y(vc, y)
                : static_cast<uint32_t>(std::fmin(std::floor(y / stride), double(rows - 1u)));
        }
        // Measuring a sparse wrap chunk may move the row at this scroll offset.
        for (;;) {
            uint32_t lo = 0u, hi = rows;
            while (lo + 1u < hi) {
                const uint32_t mid = lo + (hi - lo) / 2u;
                const uint32_t line = ed_document_line(ext, mid);
                const double base = vc ? editor_vlist_current_row_top(vc, mid) : double(mid) * stride;
                const double top = base + ed_zone_prefix(ext, ed_zone_bound(ext, line, false)) +
                    (mid > preedit_row ? preedit_delta_h : 0.0);
                if (top <= y) lo = mid;
                else hi = mid;
            }
            if (!vc) return lo;
            const double before = vc->total_stride_sum;
            editor_vlist_height(vc, lo);
            if (before == vc->total_stride_sum) return lo;
        }
    };

    int32_t hovered_line = -1;
    int32_t clicked_gutter_line = -1;
    int32_t gutter_drag_start_line = -1;
    int32_t gutter_drag_end_line = -1;
    bool gutter_dragging_now = false;
    bool pointer_in_zone = false;
    const auto hit_line_at_pointer_y = [&](float py, bool* out_in_zone) noexcept -> uint32_t {
        const double y = double(py - origin_y) + cold->vscroll_pos_y;
        const uint32_t row = row_at_y(y, pre_rows);
        const uint32_t line = ed_document_line(ext, row);
        if (out_in_zone && has_zones) {
            const double top = text_top(row, line);
            const double bottom = top + text_height(row);
            *out_in_zone = y < top || (y >= bottom && y < bottom + ed_zones_after_line(ext, line));
        }
        return line;
    };
    bool pointer_in_minimap = false;
    if (pointer_over_id(ctx->active_ui, d.id)) {
        const bool in_minimap = minimap_w > 0.0f && ui.has_pointer &&
            ui.pointer_pos.x >= minimap_x && ui.pointer_pos.x < minimap_x + minimap_w;
        pointer_in_minimap = in_minimap;
        const bool in_gutter = gutter > 0.0f && ui.pointer_pos.x >= bounds.x && ui.pointer_pos.x < origin_x;
        if (in_minimap && ws->pressed_this_frame && bounds.h > 8.0f) {
            ext = ensure_editor_ext(&ui, d.id);
            if (ext) ext->minimap_dragging = true;
            const double frac = clamp_double(double(ui.pointer_pos.y - bounds.y) / double(bounds.h), 0.0, 1.0);
            cold->vscroll_pos_y = clamp_double(frac * cold->vscroll_max_y, 0.0, cold->vscroll_max_y);
            cold->vscroll_vel_y = 0.0;
            request_redraw(ctx);
        } else if (!in_minimap && bounds.w > 0.0f && pre_lines > 0u && ui.pointer_pos.y >= origin_y && ui.pointer_pos.y < origin_y + view_h) {
            const uint32_t hit_line = hit_line_at_pointer_y(ui.pointer_pos.y, &pointer_in_zone);
            if (!pointer_in_zone) {
                hovered_line = static_cast<int32_t>(hit_line);
                if (in_gutter && ws->pressed_this_frame) {
                    clicked_gutter_line = hovered_line;
                    ext = ensure_editor_ext(&ui, d.id);
                    if (ext) {
                        ext->gutter_dragging = true;
                        ext->gutter_drag_anchor = hovered_line;
                        ext->gutter_drag_end = hovered_line;
                    }
                }
            }
        }
        set_cursor((pointer_in_zone || in_minimap) ? Cursor::Arrow
            : (ui.pointer_pos.x >= origin_x && ui.pointer_pos.x < bounds.x + bounds.w - sb_w - minimap_w
                ? Cursor::IBeam
                : ((in_gutter && d.line_decorator) ? Cursor::Hand : Cursor::Arrow)));
    }
    if (ext && ext->minimap_dragging) {
        if (!ws->pressed_this_frame) {
            if (ui.active_id == d.id && ws->pressed_down && bounds.h > 8.0f) {
                const double frac = clamp_double(double(ui.pointer_pos.y - bounds.y) / double(bounds.h), 0.0, 1.0);
                cold->vscroll_pos_y = clamp_double(frac * cold->vscroll_max_y, 0.0, cold->vscroll_max_y);
                cold->vscroll_vel_y = 0.0;
                request_redraw(ctx);
            } else {
                ext->minimap_dragging = false;
            }
        }
    }
    if (ext && ext->gutter_dragging) {
        if (!ws->pressed_this_frame) {
            if (ui.active_id == d.id && ws->pressed_down && pre_lines > 0u) {
                float gutter_py = ui.pointer_pos.y;
                if (!d.auto_height && view_h > 0.0f) {
                    const float dt = (ui.sim_dt > 0.0f)
                        ? clamp_range(ui.sim_dt, 1.0f / 240.0f, 0.1f)
                        : (1.0f / 60.0f);
                    const float dy = gutter_py < origin_y ? (gutter_py - origin_y)
                        : (gutter_py > origin_y + view_h ? (gutter_py - origin_y - view_h) : 0.0f);
                    if (dy != 0.0f) {
                        cold->vscroll_pos_y = clamp_double(cold->vscroll_pos_y + double(dy) * 12.0 * double(dt), 0.0, cold->vscroll_max_y);
                        cold->vscroll_vel_y = 0.0;
                        ws->scroll_pos.y = static_cast<float>(cold->vscroll_pos_y);
                        gutter_py = clamp_range(gutter_py, origin_y, origin_y + std::fmax(0.0f, view_h - 1.0f));
                    }
                }
                ext->gutter_drag_end = static_cast<int32_t>(hit_line_at_pointer_y(gutter_py, nullptr));
                gutter_dragging_now = true;
                gutter_drag_start_line = ext->gutter_drag_anchor <= ext->gutter_drag_end ? ext->gutter_drag_anchor : ext->gutter_drag_end;
                gutter_drag_end_line = ext->gutter_drag_anchor <= ext->gutter_drag_end ? ext->gutter_drag_end : ext->gutter_drag_anchor;
                request_redraw(ctx);
            } else {
                gutter_dragging_now = false;
                gutter_drag_start_line = ext->gutter_drag_anchor <= ext->gutter_drag_end ? ext->gutter_drag_anchor : ext->gutter_drag_end;
                gutter_drag_end_line = ext->gutter_drag_anchor <= ext->gutter_drag_end ? ext->gutter_drag_end : ext->gutter_drag_anchor;
                ext->gutter_dragging = false;
                ext->gutter_drag_anchor = -1;
                ext->gutter_drag_end = -1;
            }
        } else {
            gutter_dragging_now = true;
            gutter_drag_start_line = ext->gutter_drag_anchor;
            gutter_drag_end_line = ext->gutter_drag_end;
        }
    }
    if (ext && ext->box_sel_active && !(ui.active_id == d.id && ws->pressed_down)) {
        ext->box_sel_active = false;
    }
    if (bounds.w > 0.0f && !pointer_in_zone && !pointer_in_minimap &&
        !(ext && (ext->gutter_dragging || ext->minimap_dragging)) &&
        (ws->pressed_this_frame || (ui.active_id == d.id && ws->pressed_down))) {
        const bool dragging = !ws->pressed_this_frame;
        float drag_px = ui.pointer_pos.x;
        float drag_py = ui.pointer_pos.y;
        if (dragging) {
            const float dt = (ui.sim_dt > 0.0f)
                ? clamp_range(ui.sim_dt, 1.0f / 240.0f, 0.1f)
                : (1.0f / 60.0f);
            if (!d.auto_height && view_h > 0.0f) {
                const float dy = drag_py < origin_y ? (drag_py - origin_y)
                    : (drag_py > origin_y + view_h ? (drag_py - origin_y - view_h) : 0.0f);
                if (dy != 0.0f) {
                    cold->vscroll_pos_y = clamp_double(cold->vscroll_pos_y + double(dy) * 12.0 * double(dt), 0.0, cold->vscroll_max_y);
                    cold->vscroll_vel_y = 0.0;
                    ws->scroll_pos.y = static_cast<float>(cold->vscroll_pos_y);
                    drag_py = clamp_range(drag_py, origin_y, origin_y + std::fmax(0.0f, view_h - 1.0f));
                }
            }
            if (wrap_w <= 0.0f) {
                const float right_edge = std::fmax(origin_x, bounds.x + bounds.w - d.padding.right - sb_w - minimap_w);
                const float dx = drag_px < origin_x ? (drag_px - origin_x)
                    : (drag_px > right_edge ? (drag_px - right_edge) : 0.0f);
                if (dx != 0.0f) {
                    cold->edit_scroll_x = std::fmax(0.0f, cold->edit_scroll_x + dx * 12.0f * dt);
                    drag_px = clamp_range(drag_px, origin_x, right_edge);
                }
            }
            request_redraw(ctx);
        }
        uint32_t hit = 0u;
        bool hit_aff = false;
        CaretAffinity affinity = CaretAffinity::Automatic;
        const double y_doc = double(drag_py - origin_y) + cold->vscroll_pos_y;
        const uint32_t row = row_at_y(y_doc, pre_rows);
        const uint32_t line = ed_document_line(ext, row);
        const Str s = text_buffer_line(b, line, &ctx->frame_arena);
        const uint32_t start = tb_start(b, line);
        if (vc) {
            const double line_top = text_top(row, line);
            const uint32_t sub_idx = static_cast<uint32_t>(clamp_double(std::floor((y_doc - line_top) / stride), 0.0, double(UINT32_MAX)));
            hit = editor_wrapped_hit(ctx, d, ext, line, s, sub_idx, drag_px - origin_x, wrap_w, &hit_aff, &affinity);
        } else {
            hit = editor_hit_ext(ctx, d, ext, line, s, drag_px - origin_x + cold->edit_scroll_x, &affinity);
        }
        if (ws->pressed_this_frame && (ui.frame_key_mods & (Mod_Alt | Mod_Shift)) == (Mod_Alt | Mod_Shift) &&
            (ui.frame_key_mods & (Mod_Ctrl | Mod_Super)) == 0u) {
            ext = ensure_editor_ext(&ui, d.id);
            if (ext) {
                ext->extra_cursor_count = 0u;
                ext->box_sel_active = true;
                ext->box_sel_anchor_line = line;
                ext->box_sel_anchor_x = drag_px - origin_x + (wrap_w <= 0.0f ? cold->edit_scroll_x : 0.0f);
            }
            c = a = start + hit;
            cold->edit_wrap_affinity = false;
            request_redraw(ctx);
        } else if (dragging && ext && ext->box_sel_active) {
            const uint32_t l_lo = ext->box_sel_anchor_line < line ? ext->box_sel_anchor_line : line;
            const uint32_t l_hi = std::max(ext->box_sel_anchor_line, line);
            if (ed_reserve_cursors(ext, l_hi - l_lo)) {
                const float cur_x = drag_px - origin_x + (wrap_w <= 0.0f ? cold->edit_scroll_x : 0.0f);
                ext->extra_cursor_count = 0u;
                for (uint32_t bl = l_lo; bl <= l_hi && bl < pre_lines; ++bl) {
                    const size_t mark = ctx->frame_arena.mark();
                    const Str bs = text_buffer_line(b, bl, &ctx->frame_arena);
                    const uint32_t bst = tb_start(b, bl);
                    const uint32_t ba = bst + editor_hit_ext(ctx, d, ext, bl, bs, ext->box_sel_anchor_x);
                    const uint32_t bc = bst + editor_hit_ext(ctx, d, ext, bl, bs, cur_x);
                    ctx->frame_arena.rewind(mark);
                    if (bl == line) {
                        a = ba;
                        c = bc;
                    } else {
                        ext->extra_cursors[ext->extra_cursor_count++] = {bc, ba};
                    }
                }
            }
            cold->edit_wrap_affinity = false;
            request_redraw(ctx);
        } else if (ws->pressed_this_frame && (ui.frame_key_mods & Mod_Alt) != 0u &&
            (ui.frame_key_mods & (Mod_Ctrl | Mod_Super)) == 0u) {
            const uint32_t click_off = start + hit;
            ext = ensure_editor_ext(&ui, d.id);
            if (ext && click_off != c) {
                bool removed = false;
                for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                    if (ext->extra_cursors[ek].byte == click_off) {
                        const uint32_t tail = ext->extra_cursor_count - ek - 1u;
                        if (tail > 0u) {
                            std::memmove(ext->extra_cursors + ek, ext->extra_cursors + ek + 1u, size_t(tail) * sizeof(EditorCursor));
                        }
                        --ext->extra_cursor_count;
                        removed = true;
                        break;
                    }
                }
                if (!removed) ed_append_cursor(ext, {click_off, click_off});
                request_redraw(ctx);
            }
        } else if (ws->pressed_this_frame && ui.last_mouse_clicks >= 3u) {
            if (ext) ext->extra_cursor_count = 0u;
            a = start;
            c = text_buffer_line_end(b, line) + (line + 1u < pre_lines ? 1u : 0u);
            cold->edit_wrap_affinity = false;
        } else if (ws->pressed_this_frame && ui.last_mouse_clicks == 2u) {
            if (ext) ext->extra_cursor_count = 0u;
            utf8_word_bounds_at(s.chars, s.length, hit, &a, &c);
            a += start;
            c += start;
            cold->edit_wrap_affinity = false;
        } else {
            if (ws->pressed_this_frame && ext) ext->extra_cursor_count = 0u;
            c = start + hit;
            if (ws->pressed_this_frame && !(ui.frame_key_mods & Mod_Shift)) {
                a = c;
            }
            cold->edit_wrap_affinity = (wrap_w > 0.0f) && hit_aff;
            cold->edit_affinity = affinity;
        }
        cold->edit_preferred_x = -1.0f;
        if (ws->pressed_this_frame && focus && ui.ime_owner == d.id && ui.ime_preedit.count > 0u) {
            cancel_ime_composition(ctx);
        }
    }

    uint32_t affinity_byte = c;
    const bool built_in_language = d.language.chars && d.language.length > 0u &&
        (d.tokenizer == nullptr || d.tokenizer == tokenize_cpp_hlsl);
    const EditorLanguage lex_language = built_in_language ? editor_language(d.language) : EditorLanguage::Generic;
    const bool cache_lex = built_in_language && editor_lex_delimiters(lex_language, 0u).first != 0;
    const uint64_t pre_edit_revision = b->version;
    uint32_t earliest_lex_edit = UINT32_MAX;
    uint32_t lex_only_edit_count = 0;
    bool force_wrap_reset = false;
    uint32_t splice_line = UINT32_MAX;
    uint32_t splice_old_span = 0u;
    uint32_t splice_new_span = 0u;
    bool replaced_by_a11y = false;
    PendingA11yAction command = {};
    while (!d.read_only && a11y_take(d.id, A11yAction::SetValue, &command)) {
        if (text_buffer_replace(b, 0u, tb_len(b), { command.text_ptr(), command.length }, true, c, a, command.length, command.length, 0u, ui.elapsed_seconds)) {
            changed = true;
            c = a = tb_len(b);
            cold->editor_reveal = true;
            cold->edit_preferred_x = -1.0f;
            cold->edit_wrap_affinity = false;
            force_wrap_reset = true;
            replaced_by_a11y = true;
        }
    }
    if (replaced_by_a11y && focus) cancel_ime_composition(ctx);
    if (focus && !d.read_only) {
        ui.ime_focused_id = d.id;
        ui.ime_properties = {.multiline = true};
    }

    const auto replace = [&](uint32_t lo, uint32_t hi, Str ins, uint32_t nc, uint32_t na, uint8_t group = 0u) noexcept {
        uint32_t l_lo = 0u;
        uint32_t l_hi = 0u;
        uint32_t pre_rep_lines = 0u;
        const bool update_wrap = wrap_w > 0.0f && !force_wrap_reset;
        if (update_wrap || cache_lex) l_lo = text_buffer_line_col(b, lo).line;
        if (update_wrap) {
            l_hi = text_buffer_line_col(b, hi).line;
            pre_rep_lines = tb_lines(b);
        }
        if (text_buffer_replace(b, lo, hi, ins, true, c, a, nc, na, group, ui.elapsed_seconds)) {
            if (cache_lex) {
                earliest_lex_edit = std::min(earliest_lex_edit, l_lo);
                ++lex_only_edit_count;
            }
            c = nc;
            a = na;
            changed = true;
            cold->editor_reveal = true;
            cold->edit_preferred_x = -1.0f;
            cold->edit_wrap_affinity = false;
            if (wrap_w > 0.0f && !force_wrap_reset) {
                const uint32_t post_rep_lines = tb_lines(b);
                const uint32_t old_span = (l_hi - l_lo) + 1u;
                const uint32_t new_span = (post_rep_lines + old_span >= pre_rep_lines)
                    ? (post_rep_lines + old_span - pre_rep_lines)
                    : 1u;
                if (old_span <= 16u && new_span <= 16u && splice_line == UINT32_MAX) {
                    splice_line = l_lo;
                    splice_old_span = old_span;
                    splice_new_span = new_span;
                } else if (splice_line == l_lo && old_span == 1u && new_span == 1u &&
                           splice_old_span == 1u && splice_new_span == 1u) {
                    // Repeated single-line edit in the same frame keeps single-row update.
                } else {
                    force_wrap_reset = true;
                }
            }
        }
    };

    struct EdCursorRec { uint32_t byte, anchor; bool is_primary; CaretAffinity affinity; };
    struct EdLineBlock { uint32_t first, end; };

    const auto merge_cursor_list = [&](EditorCursor* io_primary, EditorCursor* io_extras, uint32_t* io_extra_count, bool clamp_to_buf) noexcept {
        if (!io_primary || !io_extra_count) return;
        const uint32_t ex_n = *io_extra_count;
        if (clamp_to_buf) {
            io_primary->byte = tb_clamp(b, io_primary->byte);
            io_primary->anchor = tb_clamp(b, io_primary->anchor);
        }
        if (ex_n == 0u || !io_extras) return;
        Arena& arena = ctx->frame_arena;
        const size_t mark = arena.mark();
        const uint32_t total_n = 1u + ex_n;
        auto* arr = arena.alloc_uninit<EdCursorRec>(total_n);
        if (!arr) { arena.rewind(mark); return; }
        arr[0] = { io_primary->byte, io_primary->anchor, true, io_primary->affinity };
        for (uint32_t ek = 0u; ek < ex_n; ++ek) {
            const uint32_t eb = clamp_to_buf ? tb_clamp(b, io_extras[ek].byte) : io_extras[ek].byte;
            const uint32_t ea = clamp_to_buf ? tb_clamp(b, io_extras[ek].anchor) : io_extras[ek].anchor;
            arr[ek + 1u] = { eb, ea, false, io_extras[ek].affinity };
        }
        std::sort(arr, arr + total_n, [](const EdCursorRec& lhs, const EdCursorRec& rhs) noexcept {
            const uint32_t llo = std::min(lhs.byte, lhs.anchor), lhi = std::max(lhs.byte, lhs.anchor);
            const uint32_t rlo = std::min(rhs.byte, rhs.anchor), rhi = std::max(rhs.byte, rhs.anchor);
            if (llo != rlo) return llo < rlo;
            if (lhi != rhi) return lhi < rhi;
            return lhs.is_primary && !rhs.is_primary;
        });
        uint32_t merged = 0u;
        for (uint32_t k = 0u; k < total_n; ++k) {
            const EdCursorRec cur = arr[k];
            const uint32_t clo = std::min(cur.byte, cur.anchor), chi = std::max(cur.byte, cur.anchor);
            if (merged == 0u) {
                arr[merged++] = cur;
                continue;
            }
            EdCursorRec& prev = arr[merged - 1u];
            const uint32_t plo = std::min(prev.byte, prev.anchor), phi = std::max(prev.byte, prev.anchor);
            const bool overlaps =
                (clo < phi) ||
                (clo == plo && chi == phi) ||
                (clo == chi && clo >= plo && clo <= phi) ||
                (plo == phi && plo >= clo && plo <= chi);
            if (overlaps) {
                const uint32_t ulo = std::min(plo, clo);
                const uint32_t uhi = std::max(phi, chi);
                const bool forward = (prev.byte >= prev.anchor);
                prev.anchor = forward ? ulo : uhi;
                prev.byte = forward ? uhi : ulo;
                prev.is_primary = prev.is_primary || cur.is_primary;
            } else {
                arr[merged++] = cur;
            }
        }
        uint32_t keep = 0u;
        for (uint32_t k = 0u; k < merged; ++k) {
            if (arr[k].is_primary) {
                *io_primary = { arr[k].byte, arr[k].anchor };
            } else {
                io_extras[keep++] = { arr[k].byte, arr[k].anchor, arr[k].affinity };
            }
        }
        *io_extra_count = keep;
        arena.rewind(mark);
    };

    const auto merge_cursors = [&]() noexcept {
        if (!ext || ext->extra_cursor_count == 0u) return;
        EditorCursor prim = { c, a };
        merge_cursor_list(&prim, ext->extra_cursors, &ext->extra_cursor_count, true);
        c = prim.byte;
        a = prim.anchor;
    };

    const auto apply_multi_edit = [&](uint32_t lo, uint32_t hi, Str ins,
                                      bool deleting = false, bool left = false, bool word = false) noexcept {
        struct Edit { TextEdit text; bool primary; };
        Arena& arena = ctx->frame_arena;
        const size_t mark = arena.mark();
        const uint32_t extra_count = ext->extra_cursor_count;
        auto* items = arena.alloc_uninit<Edit>(size_t(extra_count) + 1u);
        auto* after = arena.alloc_uninit<EditorCursor>(extra_count);
        if (!items || !after) {
            arena.rewind(mark);
            return;
        }
        bool have_lines = true;
        const auto make_edit = [&](uint32_t start, uint32_t end) noexcept -> TextEdit {
            if (deleting && start == end) {
                const size_t line_mark = arena.mark();
                const TextLineCol pos = text_buffer_line_col(b, start);
                const uint32_t base = tb_start(b, pos.line);
                const Str line = text_buffer_line(b, pos.line, &arena);
                uint32_t next = start;
                if (!line.chars) {
                    have_lines = false;
                } else {
                    if (left) {
                        next = pos.col_byte
                            ? base + (word ? utf8_word_left(line.chars, line.length, pos.col_byte)
                                           : utf8_prev_grapheme(line.chars, line.length, pos.col_byte))
                            : (start ? start - 1u : 0u);
                    } else {
                        next = pos.col_byte < line.length
                            ? base + (word ? utf8_word_right(line.chars, line.length, pos.col_byte)
                                           : utf8_next_grapheme(line.chars, line.length, pos.col_byte))
                            : (start < tb_len(b) ? start + 1u : start);
                    }
                }
                arena.rewind(line_mark);
                end = std::max(start, next);
                start = std::min(start, next);
            }
            return {start, end, ins};
        };
        const TextEdit primary_edit = make_edit(lo, hi);
        items[0] = {primary_edit, true};
        uint32_t count = 1u;
        for (uint32_t i = 0u; i < extra_count; ++i) {
            const EditorCursor cursor = ext->extra_cursors[i];
            const uint32_t ec = tb_clamp(b, cursor.byte), ea = tb_clamp(b, cursor.anchor);
            const TextEdit edit = make_edit(std::min(ec, ea), std::max(ec, ea));
            if ((edit.byte_start < primary_edit.byte_end && edit.byte_end > primary_edit.byte_start) ||
                (edit.byte_start == primary_edit.byte_start && edit.byte_end == primary_edit.byte_end)) continue;
            items[count++] = {edit, false};
        }
        if (!have_lines) {
            arena.rewind(mark);
            return;
        }
        std::sort(items, items + count, [](const Edit& lhs, const Edit& rhs) noexcept {
            return lhs.text.byte_start < rhs.text.byte_start ||
                (lhs.text.byte_start == rhs.text.byte_start && lhs.text.byte_end < rhs.text.byte_end);
        });
        uint32_t inserted = ins.length;
        for (uint32_t i = 0u; i + 1u < ins.length; ++i) {
            if (ins.chars[i] == '\r' && ins.chars[i + 1u] == '\n') --inserted;
        }
        uint32_t edit_count = 0u, after_count = 0u, previous_end = 0u, added = 0u, removed = 0u;
        EditorCursor primary_after = {c, a};
        for (uint32_t i = 0u; i < count; ++i) {
            const Edit item = items[i];
            const TextEdit& edit = item.text;
            if (edit.byte_start < previous_end) continue;
            const uint32_t bytes = edit.byte_end - edit.byte_start;
            if (edit_count && edit.byte_start == items[edit_count - 1u].text.byte_start &&
                edit.byte_end == items[edit_count - 1u].text.byte_end) continue;
            const uint32_t pos = edit.byte_start - removed + added + inserted;
            if (item.primary) primary_after = {pos, pos};
            else after[after_count++] = {pos, pos};
            if (bytes || inserted) items[edit_count++] = item;
            previous_end = edit.byte_end;
            added += inserted;
            removed += bytes;
        }
        merge_cursor_list(&primary_after, after, &after_count, false);
        const MultiUndoSnap snapshot = {
            d.id, {c, a}, primary_after, {ext->extra_cursors, extra_count}, {after, after_count}
        };
        if (edit_count && tb_apply_edits(b, b->version, items, edit_count, [](const void* data, size_t i) noexcept {
                return static_cast<const Edit*>(data)[i].text;
            }, &snapshot)) {
            c = primary_after.byte;
            a = primary_after.anchor;
            if (after_count > 0u) {
                std::memcpy(ext->extra_cursors, after, size_t(after_count) * sizeof(EditorCursor));
            }
            ext->extra_cursor_count = after_count;
            changed = true;
            cold->editor_reveal = true;
            cold->edit_preferred_x = -1.0f;
            cold->edit_wrap_affinity = false;
            force_wrap_reset = true;
        }
        arena.rewind(mark);
    };

    const auto apply_cursor_batch_edits = [&](const TextEdit* edits, uint32_t edit_count,
                                              EditorCursor next_primary,
                                              const EditorCursor* next_extras, uint32_t next_extra_count) noexcept -> bool {
        if (edit_count == 0u) return false;
        const uint32_t before_extra_count = ext ? ext->extra_cursor_count : 0u;
        if (!ext || (before_extra_count == 0u && next_extra_count == 0u)) {
            if (edit_count == 1u) {
                replace(edits[0].byte_start, edits[0].byte_end, edits[0].text, next_primary.byte, next_primary.anchor);
                return changed;
            }
        }
        Arena& arena = ctx->frame_arena;
        const size_t merge_mark = arena.mark();
        EditorCursor merged_primary = next_primary;
        uint32_t merged_extra_count = next_extra_count;
        EditorCursor* merged_extras = nullptr;
        if (next_extra_count > 0u) {
            merged_extras = arena.alloc_uninit<EditorCursor>(next_extra_count);
            if (!merged_extras) {
                arena.rewind(merge_mark);
                return false;
            }
            std::memcpy(merged_extras, next_extras, size_t(next_extra_count) * sizeof(EditorCursor));
            merge_cursor_list(&merged_primary, merged_extras, &merged_extra_count, false);
        }
        if (merged_extra_count > 0u && (!ext || !ed_reserve_cursors(ext, merged_extra_count))) {
            arena.rewind(merge_mark);
            return false;
        }
        const MultiUndoSnap snapshot = {
            d.id,
            {c, a},
            merged_primary,
            before_extra_count ? std::span<const EditorCursor>(ext->extra_cursors, before_extra_count) : std::span<const EditorCursor>{},
            merged_extra_count ? std::span<const EditorCursor>(merged_extras, merged_extra_count) : std::span<const EditorCursor>{},
        };
        const bool ok = tb_apply_edits(b, b->version, edits, edit_count, tb_read_edit, ext ? &snapshot : nullptr);
        if (ok) {
            c = merged_primary.byte;
            a = merged_primary.anchor;
            if (ext) {
                if (merged_extra_count > 0u) {
                    std::memcpy(ext->extra_cursors, merged_extras, size_t(merged_extra_count) * sizeof(EditorCursor));
                }
                ext->extra_cursor_count = merged_extra_count;
            }
            changed = true;
            cold->editor_reveal = true;
            cold->edit_preferred_x = -1.0f;
            cold->edit_wrap_affinity = false;
            force_wrap_reset = true;
            arena.rewind(merge_mark);
            merge_cursors();
            return true;
        }
        arena.rewind(merge_mark);
        return false;
    };

    const auto collect_line_blocks = [&](bool merge_adjacent, EdLineBlock* out_blocks, uint32_t cap) noexcept -> uint32_t {
        if (!out_blocks || cap == 0u) return 0u;
        const auto range_for = [&](uint32_t cb, uint32_t ab) noexcept -> EdLineBlock {
            const uint32_t rlo = std::min(cb, ab), rhi = std::max(cb, ab);
            const TextLineCol flc = text_buffer_line_col(b, rlo);
            const TextLineCol llc = text_buffer_line_col(b, rhi);
            const uint32_t end_l = (flc.line != llc.line && llc.col_byte == 0u) ? (llc.line - 1u) : llc.line;
            return { flc.line, end_l };
        };
        uint32_t cnt = 0u;
        out_blocks[cnt++] = range_for(c, a);
        const uint32_t extra_n = ext ? ext->extra_cursor_count : 0u;
        for (uint32_t ek = 0u; ek < extra_n && cnt < cap; ++ek) {
            out_blocks[cnt++] = range_for(tb_clamp(b, ext->extra_cursors[ek].byte), tb_clamp(b, ext->extra_cursors[ek].anchor));
        }
        std::sort(out_blocks, out_blocks + cnt, [](EdLineBlock lhs, EdLineBlock rhs) noexcept {
            return lhs.first < rhs.first || (lhs.first == rhs.first && lhs.end < rhs.end);
        });
        uint32_t out_n = 0u;
        for (uint32_t k = 0u; k < cnt; ++k) {
            const EdLineBlock cur = out_blocks[k];
            if (out_n == 0u) {
                out_blocks[out_n++] = cur;
            } else {
                EdLineBlock& prev = out_blocks[out_n - 1u];
                const uint32_t limit = merge_adjacent ? (prev.end + 1u) : prev.end;
                if (cur.first <= limit) {
                    if (cur.end > prev.end) prev.end = cur.end;
                } else {
                    out_blocks[out_n++] = cur;
                }
            }
        }
        return out_n;
    };

    if (focus) {
        const PendingTextOp menu_op={.kind=TextEditOpKind::KeyPress,.mod=SDL_KMOD_CTRL,.key=menu_key};
        for (uint32_t i = 0u; i < ui.frame_text_op_count+(menu_key?1u:0u); ++i) {
            const auto& op = i<ui.frame_text_op_count ? ui.frame_text_ops[i] : menu_op;
            uint32_t lo = c < a ? c : a;
            uint32_t hi = c > a ? c : a;
            if (op.kind == TextEditOpKind::InsertText) {
                if (!d.read_only) {
                    const Str ins = { ui.frame_text_utf8 + op.text_offset, op.text_len };
                    if (ext && ext->extra_cursor_count > 0u) {
                        apply_multi_edit(lo, hi, ins);
                    } else {
                        uint32_t n = ins.length;
                        for (uint32_t j = 0u; j + 1u < ins.length; ++j) {
                            if (ins.chars[j] == '\r' && ins.chars[j + 1u] == '\n') --n;
                        }
                        replace(lo, hi, ins, lo + n, lo + n, lo == hi ? 1u : 0u);
                        if (c > lo) {
                            cold->edit_affinity = CaretAffinity::Upstream;
                            affinity_byte = c;
                        }
                    }
                }
                continue;
            }
            const bool shift = (op.mod & SDL_KMOD_SHIFT) != 0u;
            const bool primary = (op.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0u;
            const bool word = (op.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) != 0u;
            if (primary) {
                if (op.key == SDLK_D) {
                    if (lo == hi) {
                        const TextLineCol wlc = text_buffer_line_col(b, c);
                        const uint32_t ws_off = tb_start(b, wlc.line);
                        const Str wline = text_buffer_line(b, wlc.line, &ctx->frame_arena);
                        uint32_t wa = 0u, wc = 0u;
                        utf8_word_bounds_at(wline.chars, wline.length, wlc.col_byte, &wa, &wc);
                        a = ws_off + wa;
                        c = ws_off + wc;
                        cold->edit_wrap_affinity = false;
                        cold->edit_preferred_x = -1.0f;
                    } else {
                        ext = ensure_editor_ext(&ui, d.id);
                        if (ext) {
                            const Str needle = editor_slice(ctx, b, lo, hi);
                            if (needle.chars && needle.length > 0u) {
                                uint32_t search_from = hi;
                                for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                                    const uint32_t ec = tb_clamp(b, ext->extra_cursors[ek].byte);
                                    const uint32_t ea = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                    const uint32_t ehi = ec > ea ? ec : ea;
                                    if (ehi > search_from) search_from = ehi;
                                }
                                auto already_has = [&](uint32_t ms, uint32_t me) noexcept -> bool {
                                    if (ms == lo && me == hi) return true;
                                    for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                                        const uint32_t ec = tb_clamp(b, ext->extra_cursors[ek].byte);
                                        const uint32_t ea = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                        const uint32_t elo = ec < ea ? ec : ea;
                                        const uint32_t ehi = ec > ea ? ec : ea;
                                        if (elo == ms && ehi == me) return true;
                                    }
                                    return false;
                                };
                                TextSearchMatch match = {};
                                bool found = false;
                                uint32_t pos = search_from;
                                for (int pass = 0; pass < 2 && !found; ++pass) {
                                    while (text_buffer_find(b, needle, pos, true, false, &match)) {
                                        if (!already_has(match.byte_start, match.byte_end)) {
                                            found = true;
                                            break;
                                        }
                                        pos = match.byte_end;
                                        if (pass == 1 && pos >= search_from) break;
                                    }
                                    pos = 0u;
                                }
                                if (found && ed_append_cursor(ext, {match.byte_end, match.byte_start})) request_redraw(ctx);
                            }
                        }
                    }
                    continue;
                }
                if (op.key == SDLK_A) {
                    if (ext) ext->extra_cursor_count = 0u;
                    a = 0u;
                    c = tb_len(b);
                    cold->edit_wrap_affinity = false;
                    cold->edit_preferred_x = -1.0f;
                    continue;
                }
                if (op.key == SDLK_C || op.key == SDLK_X) {
                    if (ext && ext->extra_cursor_count > 0u) {
                        merge_cursors();
                        lo = std::min(c, a);
                        hi = std::max(c, a);
                        Arena& arena = ctx->frame_arena;
                        const size_t mark = arena.mark();
                        const uint32_t total_n = 1u + ext->extra_cursor_count;
                        auto* recs = arena.alloc_uninit<EdCursorRec>(total_n);
                        if (recs) {
                            recs[0] = { c, a, true, CaretAffinity::Automatic };
                            for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                                recs[ek + 1u] = { ext->extra_cursors[ek].byte, ext->extra_cursors[ek].anchor, false, ext->extra_cursors[ek].affinity };
                            }
                            std::sort(recs, recs + total_n, [](const EdCursorRec& lhs, const EdCursorRec& rhs) noexcept {
                                return std::min(lhs.byte, lhs.anchor) < std::min(rhs.byte, rhs.anchor);
                            });
                            bool any_sel = false;
                            uint32_t clip_bytes = total_n > 0u ? (total_n - 1u) : 0u;
                            for (uint32_t k = 0u; k < total_n; ++k) {
                                const uint32_t rlo = std::min(recs[k].byte, recs[k].anchor);
                                const uint32_t rhi = std::max(recs[k].byte, recs[k].anchor);
                                if (rhi > rlo) {
                                    any_sel = true;
                                    clip_bytes += (rhi - rlo);
                                }
                            }
                            if (any_sel) {
                                bool clip_ok = false;
                                if (char* clip = arena.alloc<char>(size_t(clip_bytes) + 1u)) {
                                    uint32_t used = 0u;
                                    for (uint32_t k = 0u; k < total_n; ++k) {
                                        if (k > 0u) clip[used++] = '\n';
                                        const uint32_t rlo = std::min(recs[k].byte, recs[k].anchor);
                                        const uint32_t rhi = std::max(recs[k].byte, recs[k].anchor);
                                        if (rhi > rlo) {
                                            tb_copy(b, rlo, rhi, clip + used);
                                            used += (rhi - rlo);
                                        }
                                    }
                                    clip[used] = '\0';
                                    const bool has_embedded_nul = (used > 0u && std::memchr(clip, '\0', used) != nullptr);
                                    const bool lossless = (used == clip_bytes) && !has_embedded_nul;
                                    if (lossless) {
                                        struct MultiCursorClipHeader {
                                            uint32_t magic;
                                            uint32_t chunk_count;
                                            uint64_t text_hash;
                                            uint32_t text_len;
                                            uint32_t reserved;
                                        };
                                        const size_t meta_bytes = sizeof(MultiCursorClipHeader) + size_t(total_n) * sizeof(uint32_t);
                                        if (uint8_t* meta = arena.alloc_uninit<uint8_t>(meta_bytes)) {
                                            const MultiCursorClipHeader hdr = {
                                                0x454D4331u, total_n, fnv1a_64(clip, used), used, 0u,
                                            };
                                            std::memcpy(meta, &hdr, sizeof(hdr));
                                            for (uint32_t k = 0u; k < total_n; ++k) {
                                                const uint32_t rlo = std::min(recs[k].byte, recs[k].anchor);
                                                const uint32_t rhi = std::max(recs[k].byte, recs[k].anchor);
                                                const uint32_t clen = rhi - rlo;
                                                std::memcpy(meta + sizeof(hdr) + size_t(k) * sizeof(uint32_t), &clen, sizeof(clen));
                                            }
                                            const MimeDragEntry mime_entries[] = {
                                                { str_lit("text/plain;charset=utf-8"), reinterpret_cast<const uint8_t*>(clip), used },
                                                { str_lit("text/plain"), reinterpret_cast<const uint8_t*>(clip), used },
                                                { str_lit("UTF8_STRING"), reinterpret_cast<const uint8_t*>(clip), used },
                                                { str_lit("application/x-etch-multicursor"), meta, static_cast<uint32_t>(meta_bytes) },
                                            };
                                            clip_ok = set_clipboard_mime(mime_entries);
                                        } else if (op.key != SDLK_X) {
                                            clip_ok = set_clipboard_text(clip);
                                        }
                                    } else if (op.key != SDLK_X) {
                                        clip_ok = set_clipboard_text(clip);
                                    }
                                }
                                arena.rewind(mark);
                                if (op.key == SDLK_X && !d.read_only && clip_ok) {
                                    apply_multi_edit(lo, hi, {});
                                }
                            } else {
                                arena.rewind(mark);
                            }
                        } else {
                            arena.rewind(mark);
                        }
                    } else if (hi > lo) {
                        const Str s = editor_slice(ctx, b, lo, hi);
                        const bool has_embedded_nul = (s.chars && s.length > 0u && std::memchr(s.chars, '\0', s.length) != nullptr);
                        const bool lossless = s.chars && s.length == (hi - lo) && !has_embedded_nul;
                        bool clip_ok = false;
                        if (op.key == SDLK_X) {
                            clip_ok = lossless && set_clipboard_text(s.chars);
                        } else if (s.chars) {
                            clip_ok = set_clipboard_text(s.chars);
                        }
                        if (op.key == SDLK_X && !d.read_only && clip_ok) replace(lo, hi, {}, lo, lo);
                    }
                    continue;
                }
                if (op.key == SDLK_V) {
                    if (!d.read_only) {
                        const Str ins = get_clipboard_text(&ctx->frame_arena);
                        if (ext && ext->extra_cursor_count > 0u) {
                            merge_cursors();
                            lo = std::min(c, a);
                            hi = std::max(c, a);
                            const uint32_t total_n = 1u + ext->extra_cursor_count;
                            bool exact_multi_match = false;
                            const uint32_t* multi_chunk_lens = nullptr;
                            Str multi_src = ins;
                            const size_t mc_mark = ctx->frame_arena.mark();
                            if (total_n > 1u && ins.chars && ins.length > 0u) {
                                struct MultiCursorClipHeader {
                                    uint32_t magic;
                                    uint32_t chunk_count;
                                    uint64_t text_hash;
                                    uint32_t text_len;
                                    uint32_t reserved;
                                };
                                const ClipboardMimeData mc = get_clipboard_mime(str_lit("application/x-etch-multicursor"), &ctx->frame_arena);
                                const size_t expect_meta = sizeof(MultiCursorClipHeader) + size_t(total_n) * sizeof(uint32_t);
                                if (mc.bytes && mc.size_bytes == expect_meta) {
                                    MultiCursorClipHeader hdr = {};
                                    std::memcpy(&hdr, mc.bytes, sizeof(hdr));
                                    auto try_match_candidate = [&](Str cand) noexcept -> bool {
                                        if (hdr.magic != 0x454D4331u || hdr.reserved != 0u ||
                                            hdr.chunk_count != total_n || hdr.text_len != cand.length ||
                                            hdr.text_hash != fnv1a_64(cand.chars, cand.length))
                                        {
                                            return false;
                                        }
                                        auto* lens = ctx->frame_arena.alloc_uninit<uint32_t>(total_n);
                                        if (!lens) return false;
                                        std::memcpy(lens, mc.bytes + sizeof(hdr), size_t(total_n) * sizeof(uint32_t));
                                        uint64_t exp_len = uint64_t(total_n - 1u);
                                        for (uint32_t k = 0u; k < total_n; ++k) exp_len += lens[k];
                                        if (exp_len != cand.length) return false;
                                        uint32_t off = 0u;
                                        for (uint32_t k = 0u; k + 1u < total_n; ++k) {
                                            off += lens[k];
                                            if (cand.chars[off] != '\n') return false;
                                            ++off;
                                        }
                                        exact_multi_match = true;
                                        multi_src = cand;
                                        multi_chunk_lens = lens;
                                        return true;
                                    };
                                    // Validate the raw clipboard bytes first so literal '\r' inside copied chunks
                                    // (e.g. "A\r" + "B" -> "A\r\nB") matches losslessly; fall back to CRLF -> LF
                                    // canonicalization only when an OS clipboard expanded LF to CRLF on roundtrip.
                                    if (!try_match_candidate(ins)) {
                                        bool has_crlf = false;
                                        for (uint32_t j = 0u; j + 1u < ins.length; ++j) {
                                            if (ins.chars[j] == '\r' && ins.chars[j + 1u] == '\n') { has_crlf = true; break; }
                                        }
                                        if (has_crlf) {
                                            if (char* norm_buf = ctx->frame_arena.alloc_uninit<char>(size_t(ins.length) + 1u)) {
                                                uint32_t w = 0u;
                                                for (uint32_t j = 0u; j < ins.length; ++j) {
                                                    if (ins.chars[j] == '\r' && j + 1u < ins.length && ins.chars[j + 1u] == '\n') continue;
                                                    norm_buf[w++] = ins.chars[j];
                                                }
                                                norm_buf[w] = '\0';
                                                (void)try_match_candidate({ norm_buf, w });
                                            }
                                        }
                                    }
                                }
                            }
                            uint32_t line_count = (ins.chars && ins.length > 0u) ? 1u : 0u;
                            if (!exact_multi_match) {
                                for (uint32_t ci = 0u; ci < ins.length; ++ci) {
                                    if (ins.chars[ci] == '\n') ++line_count;
                                }
                            }
                            if (exact_multi_match || (line_count == total_n && total_n > 1u)) {
                                Arena& arena = ctx->frame_arena;
                                const size_t mark = arena.mark();
                                auto* recs = arena.alloc_uninit<EdCursorRec>(total_n);
                                auto* edits = arena.alloc_uninit<TextEdit>(total_n);
                                auto* after_ex = arena.alloc_uninit<EditorCursor>(ext->extra_cursor_count);
                                if (recs && edits && after_ex) {
                                    recs[0] = { c, a, true, CaretAffinity::Automatic };
                                    for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                                        recs[ek + 1u] = { ext->extra_cursors[ek].byte, ext->extra_cursors[ek].anchor, false, ext->extra_cursors[ek].affinity };
                                    }
                                    std::sort(recs, recs + total_n, [](const EdCursorRec& lhs, const EdCursorRec& rhs) noexcept {
                                        return std::min(lhs.byte, lhs.anchor) < std::min(rhs.byte, rhs.anchor);
                                    });
                                    uint32_t seg_pos = 0u, edit_cnt = 0u, after_cnt = 0u, removed = 0u, added = 0u;
                                    EditorCursor next_primary = { c, a };
                                    for (uint32_t k = 0u; k < total_n; ++k) {
                                        Str piece = {};
                                        if (exact_multi_match) {
                                            const uint32_t plen = multi_chunk_lens[k];
                                            piece = { multi_src.chars + seg_pos, plen };
                                            seg_pos += plen + (k + 1u < total_n ? 1u : 0u);
                                        } else {
                                            uint32_t seg_end = seg_pos;
                                            while (seg_end < ins.length && ins.chars[seg_end] != '\n') ++seg_end;
                                            uint32_t clean_end = seg_end;
                                            if (clean_end > seg_pos && ins.chars[clean_end - 1u] == '\r') --clean_end;
                                            piece = { ins.chars + seg_pos, clean_end - seg_pos };
                                            seg_pos = (seg_end < ins.length) ? (seg_end + 1u) : ins.length;
                                        }
                                        uint32_t piece_added = piece.length;
                                        for (uint32_t j = 0u; j + 1u < piece.length; ++j) {
                                            if (piece.chars[j] == '\r' && piece.chars[j + 1u] == '\n') --piece_added;
                                        }
                                        const uint32_t rlo = std::min(recs[k].byte, recs[k].anchor);
                                        const uint32_t rhi = std::max(recs[k].byte, recs[k].anchor);
                                        const uint32_t pos = rlo - removed + added + piece_added;
                                        if (recs[k].is_primary) next_primary = { pos, pos };
                                        else after_ex[after_cnt++] = { pos, pos };
                                        if (rhi > rlo || piece.length > 0u) {
                                            edits[edit_cnt++] = { rlo, rhi, piece };
                                        }
                                        removed += (rhi - rlo);
                                        added += piece_added;
                                    }
                                    apply_cursor_batch_edits(edits, edit_cnt, next_primary, after_ex, after_cnt);
                                }
                                arena.rewind(mark);
                            } else {
                                apply_multi_edit(lo, hi, ins);
                            }
                            ctx->frame_arena.rewind(mc_mark);
                        } else {
                            uint32_t n = ins.length;
                            for (uint32_t j = 0u; j + 1u < ins.length; ++j) {
                                if (ins.chars[j] == '\r' && ins.chars[j + 1u] == '\n') --n;
                            }
                            replace(lo, hi, ins, lo + n, lo + n);
                        }
                    }
                    continue;
                }
                if (op.key == SDLK_SLASH) {
                    if (!d.read_only && tb_lines(b) > 0u) {
                        const bool is_hash = lang_ieq(d.language, "py") || lang_ieq(d.language, "python") ||
                            lang_ieq(d.language, "sh") || lang_ieq(d.language, "bash") || lang_ieq(d.language, "zsh") ||
                            lang_ieq(d.language, "shell") || lang_ieq(d.language, "ps1") || lang_ieq(d.language, "powershell") ||
                            lang_ieq(d.language, "yaml") || lang_ieq(d.language, "yml") || lang_ieq(d.language, "toml");
                        const bool is_dash = lang_ieq(d.language, "sql");
                        const char* pfx = is_hash ? "#" : (is_dash ? "--" : "//");
                        const uint32_t pfx_len = is_hash ? 1u : 2u;
                        Arena& arena = ctx->frame_arena;
                        const size_t mark = arena.mark();
                        const uint32_t extra_n = ext ? ext->extra_cursor_count : 0u;
                        auto* blocks = arena.alloc_uninit<EdLineBlock>(size_t(extra_n) + 1u);
                        auto* edits = arena.alloc_uninit<TextEdit>(size_t(extra_n) + 1u);
                        auto* after_ex = extra_n ? arena.alloc_uninit<EditorCursor>(extra_n) : nullptr;
                        if (blocks && edits && (!extra_n || after_ex)) {
                            const uint32_t blk_cnt = collect_line_blocks(true, blocks, extra_n + 1u);
                            bool all_commented = true;
                            bool any_nonempty = false;
                            uint32_t min_indent = UINT32_MAX;
                            for (uint32_t bi = 0u; bi < blk_cnt; ++bi) {
                                for (uint32_t li = blocks[bi].first; li <= blocks[bi].end; ++li) {
                                    const size_t lmk = arena.mark();
                                    const Str ls = text_buffer_line(b, li, &arena);
                                    uint32_t ind = 0u;
                                    while (ind < ls.length && (ls.chars[ind] == ' ' || ls.chars[ind] == '\t')) ++ind;
                                    if (ind < ls.length) {
                                        any_nonempty = true;
                                        if (ind < min_indent) min_indent = ind;
                                        if (ls.length < ind + pfx_len || std::memcmp(ls.chars + ind, pfx, pfx_len) != 0) {
                                            all_commented = false;
                                        }
                                    }
                                    arena.rewind(lmk);
                                }
                            }
                            if (!any_nonempty) { all_commented = false; min_indent = 0u; }
                            EditorCursor next_primary = { c, a };
                            for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                after_ex[ek] = { tb_clamp(b, ext->extra_cursors[ek].byte), tb_clamp(b, ext->extra_cursors[ek].anchor) };
                            }
                            const auto adj_all_rem = [&](uint32_t lstart, uint32_t ind, uint32_t rem) noexcept {
                                const auto adj = [&](uint32_t orig, uint32_t cur) noexcept -> uint32_t {
                                    if (orig <= lstart + ind) return cur;
                                    if (orig < lstart + ind + rem) return cur - (orig - (lstart + ind));
                                    return cur - rem;
                                };
                                next_primary.byte = adj(c, next_primary.byte);
                                next_primary.anchor = adj(a, next_primary.anchor);
                                for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                    const uint32_t ob = tb_clamp(b, ext->extra_cursors[ek].byte);
                                    const uint32_t oa = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                    after_ex[ek].byte = adj(ob, after_ex[ek].byte);
                                    after_ex[ek].anchor = adj(oa, after_ex[ek].anchor);
                                }
                            };
                            const auto adj_all_add = [&](uint32_t lstart, uint32_t ins_at, uint32_t add) noexcept {
                                const auto adj = [&](uint32_t orig, uint32_t cur) noexcept -> uint32_t {
                                    return (orig >= lstart + ins_at) ? (cur + add) : cur;
                                };
                                next_primary.byte = adj(c, next_primary.byte);
                                next_primary.anchor = adj(a, next_primary.anchor);
                                for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                    const uint32_t ob = tb_clamp(b, ext->extra_cursors[ek].byte);
                                    const uint32_t oa = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                    after_ex[ek].byte = adj(ob, after_ex[ek].byte);
                                    after_ex[ek].anchor = adj(oa, after_ex[ek].anchor);
                                }
                            };
                            uint32_t edit_cnt = 0u;
                            bool built = true;
                            for (uint32_t bi = 0u; bi < blk_cnt; ++bi) {
                                const uint32_t f_line = blocks[bi].first;
                                const uint32_t e_line = blocks[bi].end;
                                const uint32_t begin_b = tb_start(b, f_line);
                                const uint32_t end_b = text_buffer_line_end(b, e_line);
                                const uint32_t line_cnt = e_line - f_line + 1u;
                                char* out_buf = arena.alloc<char>(size_t(end_b - begin_b) + size_t(line_cnt) * (pfx_len + 2u) + 1u);
                                if (!out_buf) { built = false; break; }
                                uint32_t used = 0u;
                                for (uint32_t li = f_line; li <= e_line; ++li) {
                                    const size_t lmk = arena.mark();
                                    const Str ls = text_buffer_line(b, li, &arena);
                                    const uint32_t lstart = tb_start(b, li);
                                    uint32_t ind = 0u;
                                    while (ind < ls.length && (ls.chars[ind] == ' ' || ls.chars[ind] == '\t')) ++ind;
                                    if (all_commented && ind < ls.length) {
                                        uint32_t rem = pfx_len;
                                        if (ind + rem < ls.length && ls.chars[ind + rem] == ' ') ++rem;
                                        adj_all_rem(lstart, ind, rem);
                                        if (ind > 0u) std::memcpy(out_buf + used, ls.chars, ind);
                                        used += ind;
                                        if (ls.length > ind + rem) {
                                            std::memcpy(out_buf + used, ls.chars + ind + rem, ls.length - ind - rem);
                                            used += ls.length - ind - rem;
                                        }
                                    } else if (!all_commented && (ind < ls.length || !any_nonempty)) {
                                        const uint32_t ins_at = (min_indent <= ls.length) ? min_indent : ls.length;
                                        const uint32_t add = pfx_len + 1u;
                                        adj_all_add(lstart, ins_at, add);
                                        if (ins_at > 0u) std::memcpy(out_buf + used, ls.chars, ins_at);
                                        used += ins_at;
                                        std::memcpy(out_buf + used, pfx, pfx_len);
                                        used += pfx_len;
                                        out_buf[used++] = ' ';
                                        if (ls.length > ins_at) {
                                            std::memcpy(out_buf + used, ls.chars + ins_at, ls.length - ins_at);
                                            used += ls.length - ins_at;
                                        }
                                    } else {
                                        if (ls.length > 0u) std::memcpy(out_buf + used, ls.chars, ls.length);
                                        used += ls.length;
                                    }
                                    if (li < e_line) out_buf[used++] = '\n';
                                    arena.rewind(lmk);
                                }
                                edits[edit_cnt++] = { begin_b, end_b, Str{ out_buf, used } };
                            }
                            if (built && edit_cnt > 0u) {
                                apply_cursor_batch_edits(edits, edit_cnt, next_primary, after_ex, extra_n);
                            }
                        }
                        arena.rewind(mark);
                    }
                    continue;
                }
                if (op.key == SDLK_Z || op.key == SDLK_Y) {
                    if (!d.read_only) {
                        const bool is_redo = (op.key == SDLK_Y || shift);
                        const uint32_t index = is_redo ? b->undo_cursor : b->undo_cursor - 1u;
                        if (index >= b->undo_count) continue;
                        const TextBufferEdit& op_undo = b->undo_ops[index];
                        const bool restore = op_undo.editor_id == d.id;
                        const uint32_t count = is_redo ? op_undo.after_extra_count : op_undo.before_extra_count;
                        if (restore) {
                            if (!ext) ext = ensure_editor_ext(&ui, d.id);
                            if (!ext || !ed_reserve_cursors(ext, count)) continue;
                        }
                        const bool pass = is_redo ? text_buffer_redo(b, &c, &a) : text_buffer_undo(b, &c, &a);
                        changed |= pass;
                        if (pass) {
                            if (restore) {
                                const size_t offset = size_t(op_undo.blob) + op_undo.removed + op_undo.inserted +
                                    size_t(op_undo.batch_count) * sizeof(BatchPart) +
                                    (is_redo ? size_t(op_undo.before_extra_count) * sizeof(EditorCursor) : 0u);
                                if (count) std::memcpy(ext->extra_cursors, b->undo_blob + offset, size_t(count) * sizeof(EditorCursor));
                                ext->extra_cursor_count = count;
                            }
                            cold->editor_reveal = true;
                            cold->edit_preferred_x = -1.0f;
                            cold->edit_wrap_affinity = false;
                            force_wrap_reset = true;
                        }
                    }
                    continue;
                }
            }
            const TextLineCol lc = text_buffer_line_col(b, c);
            const uint32_t start = tb_start(b, lc.line);
            const Str line = text_buffer_line(b, lc.line, &ctx->frame_arena);
            uint32_t next = c;
            bool next_aff = false;
            CaretAffinity next_affinity = CaretAffinity::Automatic;
            bool moved = false;
            if (op.key == SDLK_LEFT || op.key == SDLK_RIGHT || op.key == SDLK_BACKSPACE || op.key == SDLK_DELETE) {
                const bool is_edit_del = (op.key == SDLK_BACKSPACE || op.key == SDLK_DELETE);
                if (is_edit_del) {
                    const bool left = (op.key == SDLK_BACKSPACE);
                    if (left) {
                        next = lc.col_byte
                            ? start + (word ? utf8_word_left(line.chars, line.length, lc.col_byte) : utf8_prev_grapheme(line.chars, line.length, lc.col_byte))
                            : (c ? c - 1u : 0u);
                    } else {
                        next = lc.col_byte < line.length
                            ? start + (word ? utf8_word_right(line.chars, line.length, lc.col_byte) : utf8_next_grapheme(line.chars, line.length, lc.col_byte))
                            : (c < tb_len(b) ? c + 1u : c);
                    }
                    if (word && left && !lc.col_byte && lc.line) {
                        const Str previous = text_buffer_line(b, lc.line - 1u, &ctx->frame_arena);
                        next = tb_start(b, lc.line - 1u) + utf8_word_left(previous.chars, previous.length, previous.length);
                    } else if (word && !left && lc.col_byte == line.length && lc.line + 1u < tb_lines(b)) {
                        const Str following = text_buffer_line(b, lc.line + 1u, &ctx->frame_arena);
                        next = tb_start(b, lc.line + 1u) + utf8_word_right(following.chars, following.length, 0u);
                    }
                    if (!d.read_only) {
                        if (ext && ext->extra_cursor_count > 0u) {
                            apply_multi_edit(lo, hi, {}, true, left, word);
                        } else {
                            const bool collapsed = (lo == hi);
                            if (collapsed) {
                                lo = c < next ? c : next;
                                hi = c > next ? c : next;
                            }
                            const uint8_t del_group = (!collapsed || word) ? 0u : (op.key == SDLK_BACKSPACE ? 2u : 3u);
                            replace(lo, hi, {}, lo, lo, del_group);
                        }
                    }
                    continue;
                }
                const bool move_right = (op.key == SDLK_RIGHT);
                const auto visual_step_cursor = [&](uint32_t cur_byte, uint32_t cur_lo, uint32_t cur_hi,
                    const TextLineCol& clc, uint32_t lstart, Str lstr, CaretAffinity affinity) noexcept -> CaretPosition {
                    if (cur_lo != cur_hi && !shift && !word) {
                        return collapse_visual_selection(ctx->effective_layout_direction, lstr, lstart, cur_lo, cur_hi, move_right,
                            [&](uint32_t col, CaretAffinity side) noexcept {
                                return editor_byte_to_visual(ctx, d, ext, clc.line, lstr, col, wrap_w, false, side);
                            });
                    }
                    const BidiVisualStep st = bidi_visual_step_line(ctx, lstr.chars, lstr.length, clc.col_byte, move_right, word, affinity);
                    if (st.moved) return {lstart + st.col_byte, st.affinity};
                    const bool logical_forward = (move_right != st.base_rtl);
                    if (!logical_forward) {
                        if (word && clc.line > 0u) {
                            const Str previous = text_buffer_line(b, clc.line - 1u, &ctx->frame_arena);
                            return {tb_start(b, clc.line - 1u) + utf8_word_left(previous.chars, previous.length, previous.length)};
                        }
                        return lstart ? CaretPosition{lstart - 1u} : CaretPosition{cur_byte, affinity};
                    }
                    if (word && clc.line + 1u < tb_lines(b)) {
                        const Str following = text_buffer_line(b, clc.line + 1u, &ctx->frame_arena);
                        return {tb_start(b, clc.line + 1u) + utf8_word_right(following.chars, following.length, 0u)};
                    }
                    const uint32_t line_end = lstart + lstr.length;
                    return line_end < tb_len(b) ? CaretPosition{line_end + 1u} : CaretPosition{cur_byte, affinity};
                };
                const CaretPosition target = visual_step_cursor(c, lo, hi, lc, start, line, cold->edit_affinity);
                next = target.byte;
                next_affinity = target.affinity;
                if (ext && ext->extra_cursor_count > 0u) {
                    for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                        const uint32_t ec = tb_clamp(b, ext->extra_cursors[ek].byte);
                        const uint32_t ea = tb_clamp(b, ext->extra_cursors[ek].anchor);
                        const uint32_t elo = ec < ea ? ec : ea;
                        const uint32_t ehi = ec > ea ? ec : ea;
                        const TextLineCol elc = text_buffer_line_col(b, ec);
                        const uint32_t est = tb_start(b, elc.line);
                        const Str el = text_buffer_line(b, elc.line, &ctx->frame_arena);
                        auto& extra = ext->extra_cursors[ek];
                        const CaretPosition enext = visual_step_cursor(ec, elo, ehi, elc, est, el, extra.affinity);
                        extra.byte = enext.byte;
                        extra.affinity = enext.affinity;
                        if (!shift) extra.anchor = enext.byte;
                    }
                }
                cold->edit_preferred_x = -1.0f;
                next_aff = false;
                moved = true;
            } else if (op.key == SDLK_HOME || op.key == SDLK_END) {
                if (primary) {
                    if (ext) ext->extra_cursor_count = 0u;
                    next = (op.key == SDLK_HOME) ? 0u : tb_len(b);
                    next_aff = false;
                } else {
                    const auto compute_home_end = [&](uint32_t cur_byte, bool cur_aff, bool* out_aff) noexcept -> uint32_t {
                        const TextLineCol clc = text_buffer_line_col(b, cur_byte);
                        const uint32_t lst = tb_start(b, clc.line);
                        const size_t lmk = ctx->frame_arena.mark();
                        const Str lstr = text_buffer_line(b, clc.line, &ctx->frame_arena);
                        uint32_t res = cur_byte;
                        bool aff = false;
                        if (wrap_w > 0.0f) {
                            const auto l_insets = ed_wrap_insets(ctx, d.font_id, d.font_size_px, d.tab_width, wrap_w, ext, clc.line, lstr);
                            const WrappedSubline sub = locate_wrapped_offset(
                                ctx, d.font_id, lstr.chars, lstr.length, clc.col_byte, cur_aff,
                                d.font_size_px, 0.0f, false, d.tab_width, wrap_w, nullptr, l_insets);
                            if (op.key == SDLK_END) {
                                res = lst + sub.end;
                                aff = (sub.end < lstr.length);
                            } else if (sub.sub_idx > 0u) {
                                res = lst + sub.start;
                            } else {
                                uint32_t indent = 0u;
                                while (indent < lstr.length && (lstr.chars[indent] == ' ' || lstr.chars[indent] == '\t')) ++indent;
                                res = lst + (clc.col_byte == indent ? 0u : indent);
                            }
                        } else if (op.key == SDLK_END) {
                            res = lst + lstr.length;
                        } else {
                            uint32_t indent = 0u;
                            while (indent < lstr.length && (lstr.chars[indent] == ' ' || lstr.chars[indent] == '\t')) ++indent;
                            res = lst + (clc.col_byte == indent ? 0u : indent);
                        }
                        ctx->frame_arena.rewind(lmk);
                        if (out_aff) *out_aff = aff;
                        return res;
                    };
                    next = compute_home_end(c, cold->edit_wrap_affinity, &next_aff);
                    if (ext && ext->extra_cursor_count > 0u) {
                        for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                            const uint32_t ec = tb_clamp(b, ext->extra_cursors[ek].byte);
                            const uint32_t enext = compute_home_end(ec, false, nullptr);
                            ext->extra_cursors[ek].affinity = CaretAffinity::Automatic;
                            ext->extra_cursors[ek].byte = enext;
                            if (!shift) ext->extra_cursors[ek].anchor = enext;
                        }
                    }
                }
                cold->edit_preferred_x = -1.0f;
                moved = true;
            } else if (!d.read_only && (op.mod & SDL_KMOD_ALT) != 0u && !primary && (op.key == SDLK_UP || op.key == SDLK_DOWN)) {
                const uint32_t total_l = tb_lines(b);
                Arena& arena = ctx->frame_arena;
                const size_t mark = arena.mark();
                const uint32_t extra_n = ext ? ext->extra_cursor_count : 0u;
                auto* blocks = arena.alloc_uninit<EdLineBlock>(size_t(extra_n) + 1u);
                auto* edits = arena.alloc_uninit<TextEdit>(size_t(extra_n) + 1u);
                auto* after_ex = extra_n ? arena.alloc_uninit<EditorCursor>(extra_n) : nullptr;
                if (blocks && edits && (!extra_n || after_ex)) {
                    const uint32_t blk_cnt = collect_line_blocks(true, blocks, extra_n + 1u);
                    EditorCursor next_primary = { c, a };
                    for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                        after_ex[ek] = { tb_clamp(b, ext->extra_cursors[ek].byte), tb_clamp(b, ext->extra_cursors[ek].anchor) };
                    }
                    const auto cursor_in_block = [&](uint32_t cb, uint32_t ab, EdLineBlock blk) noexcept -> bool {
                        const uint32_t rlo = std::min(cb, ab), rhi = std::max(cb, ab);
                        const TextLineCol flc = text_buffer_line_col(b, rlo);
                        const TextLineCol llc = text_buffer_line_col(b, rhi);
                        const uint32_t end_l = (flc.line != llc.line && llc.col_byte == 0u) ? (llc.line - 1u) : llc.line;
                        return flc.line >= blk.first && end_l <= blk.end;
                    };
                    uint32_t edit_cnt = 0u;
                    bool built = true;
                    for (uint32_t bi = 0u; bi < blk_cnt; ++bi) {
                        const EdLineBlock blk = blocks[bi];
                        if (op.key == SDLK_UP) {
                            if (blk.first == 0u) continue;
                            const uint32_t above_l = blk.first - 1u;
                            const uint32_t span_start = tb_start(b, above_l);
                            const uint32_t above_end = text_buffer_line_end(b, above_l);
                            const uint32_t block_start = tb_start(b, blk.first);
                            const uint32_t block_end = text_buffer_line_end(b, blk.end);
                            const uint32_t above_len = above_end - span_start;
                            const uint32_t block_len = block_end - block_start;
                            const uint32_t combined = block_len + 1u + above_len;
                            char* tmp = arena.alloc<char>(size_t(combined) + 1u);
                            if (!tmp) { built = false; break; }
                            tb_copy(b, block_start, block_end, tmp);
                            tmp[block_len] = '\n';
                            tb_copy(b, span_start, above_end, tmp + block_len + 1u);
                            tmp[combined] = '\0';
                            edits[edit_cnt++] = { span_start, block_end, Str{ tmp, combined } };
                            const uint32_t shift_back = above_len + 1u;
                            if (cursor_in_block(c, a, blk)) {
                                next_primary.byte = (c >= shift_back) ? (c - shift_back) : 0u;
                                next_primary.anchor = (a >= shift_back) ? (a - shift_back) : 0u;
                            }
                            for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                const uint32_t ob = tb_clamp(b, ext->extra_cursors[ek].byte);
                                const uint32_t oa = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                if (cursor_in_block(ob, oa, blk)) {
                                    after_ex[ek].byte = (ob >= shift_back) ? (ob - shift_back) : 0u;
                                    after_ex[ek].anchor = (oa >= shift_back) ? (oa - shift_back) : 0u;
                                }
                            }
                        } else {
                            if (blk.end + 1u >= total_l) continue;
                            const uint32_t below_l = blk.end + 1u;
                            const uint32_t block_start = tb_start(b, blk.first);
                            const uint32_t block_end = text_buffer_line_end(b, blk.end);
                            const uint32_t below_start = tb_start(b, below_l);
                            const uint32_t below_end = text_buffer_line_end(b, below_l);
                            const uint32_t block_len = block_end - block_start;
                            const uint32_t below_len = below_end - below_start;
                            const uint32_t combined = below_len + 1u + block_len;
                            char* tmp = arena.alloc<char>(size_t(combined) + 1u);
                            if (!tmp) { built = false; break; }
                            tb_copy(b, below_start, below_end, tmp);
                            tmp[below_len] = '\n';
                            tb_copy(b, block_start, block_end, tmp + below_len + 1u);
                            tmp[combined] = '\0';
                            edits[edit_cnt++] = { block_start, below_end, Str{ tmp, combined } };
                            const uint32_t shift_fwd = below_len + 1u;
                            const uint32_t doc_end = tb_len(b);
                            if (cursor_in_block(c, a, blk)) {
                                next_primary.byte = std::min(doc_end, c + shift_fwd);
                                next_primary.anchor = std::min(doc_end, a + shift_fwd);
                            }
                            for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                const uint32_t ob = tb_clamp(b, ext->extra_cursors[ek].byte);
                                const uint32_t oa = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                if (cursor_in_block(ob, oa, blk)) {
                                    after_ex[ek].byte = std::min(doc_end, ob + shift_fwd);
                                    after_ex[ek].anchor = std::min(doc_end, oa + shift_fwd);
                                }
                            }
                        }
                    }
                    if (built && edit_cnt > 0u) {
                        apply_cursor_batch_edits(edits, edit_cnt, next_primary, after_ex, extra_n);
                    }
                }
                arena.rewind(mark);
            } else if (op.key == SDLK_UP || op.key == SDLK_DOWN || op.key == SDLK_PAGEUP || op.key == SDLK_PAGEDOWN) {
                const bool page = op.key == SDLK_PAGEUP || op.key == SDLK_PAGEDOWN;
                const int32_t delta = (op.key == SDLK_UP || op.key == SDLK_PAGEUP ? -1 : 1) *
                    (page ? static_cast<int32_t>(std::fmax(1.0f, std::floor(view_h / stride))) : 1);
                if (wrap_w > 0.0f) {
                    step_wrapped_visual_line(
                        ctx, b, d, ext, lc.line, lc.col_byte, cold->edit_wrap_affinity,
                        delta, wrap_w, &cold->edit_preferred_x, &next, &next_aff);
                } else {
                    if (cold->edit_preferred_x < 0.0f) cold->edit_preferred_x = editor_x_ext(ctx, d, ext, lc.line, line, lc.col_byte);
                    const uint32_t target = ed_step_visible_line(ext, lc.line, delta, tb_lines(b));
                    next = tb_start(b, target) + editor_hit_ext(ctx, d, ext, target, text_buffer_line(b, target, &ctx->frame_arena), cold->edit_preferred_x);
                    next_aff = false;
                }
                if (ext && ext->extra_cursor_count > 0u) {
                    for (uint32_t ek = 0u; ek < ext->extra_cursor_count; ++ek) {
                        const uint32_t ec = tb_clamp(b, ext->extra_cursors[ek].byte);
                        const TextLineCol elc = text_buffer_line_col(b, ec);
                        const size_t lmk = ctx->frame_arena.mark();
                        uint32_t enext = ec;
                        if (wrap_w > 0.0f) {
                            float epref = -1.0f;
                            bool eaff = false;
                            step_wrapped_visual_line(ctx, b, d, ext, elc.line, elc.col_byte, false, delta, wrap_w, &epref, &enext, &eaff);
                        } else {
                            const Str el = text_buffer_line(b, elc.line, &ctx->frame_arena);
                            const float ex = editor_x_ext(ctx, d, ext, elc.line, el, elc.col_byte);
                            const uint32_t etarget = ed_step_visible_line(ext, elc.line, delta, tb_lines(b));
                            enext = tb_start(b, etarget) + editor_hit_ext(ctx, d, ext, etarget, text_buffer_line(b, etarget, &ctx->frame_arena), ex);
                        }
                        ctx->frame_arena.rewind(lmk);
                        ext->extra_cursors[ek].affinity = CaretAffinity::Automatic;
                        ext->extra_cursors[ek].byte = enext;
                        if (!shift) ext->extra_cursors[ek].anchor = enext;
                    }
                }
                if (page) cold->vscroll_pos_y = clamp_double(cold->vscroll_pos_y + double(delta) * stride, 0.0, cold->vscroll_max_y);
                moved = true;
            } else if (op.key == SDLK_ESCAPE) {
                if (!ui.frame_escape_consumed_by_ime) {
                    if (ext && ext->extra_cursor_count > 0u) {
                        ext->extra_cursor_count = 0u;
                        request_redraw(ctx);
                        continue;
                    }
                    if (!d.read_only && ext && ext->ghost_len > 0u) {
                        ext->ghost_len = 0u;
                        if (ext->ghost_text) ext->ghost_text[0] = '\0';
                        ext->completion_dismissed = true;
                        request_redraw(ctx);
                        continue;
                    }
                    a = c;
                    cold->edit_wrap_affinity = false;
                }
            } else if (!d.read_only && (op.key == SDLK_RETURN || op.key == SDLK_KP_ENTER) && !menu.enter_consumed) {
                if (ext && ext->extra_cursor_count > 0u) {
                    apply_multi_edit(lo, hi, str_lit("\n"));
                } else {
                    uint32_t indent = 0u;
                    while (indent < lc.col_byte && (line.chars[indent] == ' ' || line.chars[indent] == '\t')) ++indent;
                    char* p = ctx->frame_arena.alloc<char>(size_t(indent) + 1u);
                    if (p) {
                        p[0] = '\n';
                        std::memcpy(p + 1, line.chars, indent);
                        replace(lo, hi, { p, indent + 1u }, lo + indent + 1u, lo + indent + 1u);
                    }
                }
            } else if (!d.read_only && op.key == SDLK_TAB) {
                if (!shift && !primary && ext && ext->ghost_len > 0u) {
                    const Str ghost = ctx->frame_arena.push_str(ext->ghost_text, ext->ghost_len);
                    if (ghost.chars) {
                        uint32_t gn = ghost.length;
                        for (uint32_t gj = 0u; gj + 1u < ghost.length; ++gj) {
                            if (ghost.chars[gj] == '\r' && ghost.chars[gj + 1u] == '\n') --gn;
                        }
                        replace(c, c, ghost, c + gn, c + gn);
                        ext->ghost_len = 0u;
                        if (ext->ghost_text) ext->ghost_text[0] = '\0';
                        ext->completion_accepted = true;
                    }
                    continue;
                }
                const auto first = text_buffer_line_col(b, lo);
                const auto last = text_buffer_line_col(b, hi);
                bool any_block = (first.line != last.line);
                const uint32_t extra_n = ext ? ext->extra_cursor_count : 0u;
                for (uint32_t ek = 0u; !any_block && ek < extra_n; ++ek) {
                    const uint32_t eb = tb_clamp(b, ext->extra_cursors[ek].byte);
                    const uint32_t ea = tb_clamp(b, ext->extra_cursors[ek].anchor);
                    if (text_buffer_line_col(b, std::min(eb, ea)).line != text_buffer_line_col(b, std::max(eb, ea)).line) {
                        any_block = true;
                    }
                }
                if (any_block || shift) {
                    Arena& arena = ctx->frame_arena;
                    const size_t mark = arena.mark();
                    auto* blocks = arena.alloc_uninit<EdLineBlock>(size_t(extra_n) + 1u);
                    auto* edits = arena.alloc_uninit<TextEdit>(size_t(extra_n) + 1u);
                    auto* after_ex = extra_n ? arena.alloc_uninit<EditorCursor>(extra_n) : nullptr;
                    if (blocks && edits && (!extra_n || after_ex)) {
                        const uint32_t blk_cnt = collect_line_blocks(true, blocks, extra_n + 1u);
                        EditorCursor next_primary = { c, a };
                        for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                            after_ex[ek] = { tb_clamp(b, ext->extra_cursors[ek].byte), tb_clamp(b, ext->extra_cursors[ek].anchor) };
                        }
                        uint32_t edit_cnt = 0u;
                        bool built = true;
                        for (uint32_t bi = 0u; bi < blk_cnt; ++bi) {
                            const uint32_t f_line = blocks[bi].first;
                            const uint32_t e_line = blocks[bi].end;
                            const uint32_t begin_b = tb_start(b, f_line);
                            const uint32_t end_b = text_buffer_line_end(b, e_line);
                            const uint32_t count = e_line - f_line + 1u;
                            char* p = arena.alloc<char>(size_t(end_b - begin_b) + size_t(count) * d.tab_width + 1u);
                            if (!p) { built = false; break; }
                            uint32_t used = 0u;
                            for (uint32_t li = f_line; li <= e_line; ++li) {
                                const size_t lmk = arena.mark();
                                const Str s = text_buffer_line(b, li, &arena);
                                const uint32_t ls = tb_start(b, li);
                                uint32_t removed = 0u;
                                if (shift) {
                                    while (removed < s.length && removed < d.tab_width && s.chars[removed] == ' ') ++removed;
                                    if (!removed && s.length && s.chars[0] == '\t') removed = 1u;
                                }
                                const uint32_t added = shift ? 0u : d.tab_width;
                                const auto adjust = [&](uint32_t original, uint32_t current) noexcept -> uint32_t {
                                    if (original < ls) return current;
                                    if (original < ls + removed) return current - (original - ls);
                                    return current - removed + added;
                                };
                                next_primary.byte = adjust(c, next_primary.byte);
                                next_primary.anchor = adjust(a, next_primary.anchor);
                                for (uint32_t ek = 0u; ek < extra_n; ++ek) {
                                    const uint32_t ob = tb_clamp(b, ext->extra_cursors[ek].byte);
                                    const uint32_t oa = tb_clamp(b, ext->extra_cursors[ek].anchor);
                                    after_ex[ek].byte = adjust(ob, after_ex[ek].byte);
                                    after_ex[ek].anchor = adjust(oa, after_ex[ek].anchor);
                                }
                                for (uint32_t j = 0u; j < added; ++j) p[used++] = ' ';
                                std::memcpy(p + used, s.chars + removed, s.length - removed);
                                used += s.length - removed;
                                if (li < e_line) p[used++] = '\n';
                                arena.rewind(lmk);
                            }
                            edits[edit_cnt++] = { begin_b, end_b, Str{ p, used } };
                        }
                        if (built && edit_cnt > 0u) {
                            apply_cursor_batch_edits(edits, edit_cnt, next_primary, after_ex, extra_n);
                        }
                    }
                    arena.rewind(mark);
                } else {
                    char spaces[32];
                    std::memset(spaces, ' ', d.tab_width);
                    if (extra_n > 0u) {
                        apply_multi_edit(lo, hi, { spaces, d.tab_width });
                    } else {
                        replace(lo, hi, { spaces, d.tab_width }, lo + d.tab_width, lo + d.tab_width);
                    }
                }
            }
            if (moved) {
                cold->edit_affinity = next_affinity;
                affinity_byte = c = next;
                if (!shift) a = c;
                if (ext && ext->extra_cursor_count > 0u) merge_cursors();
                cold->edit_wrap_affinity = (wrap_w > 0.0f) && next_aff;
                cold->editor_reveal = true;
            }
        }
    }

    const uint32_t clamped_c = tb_clamp(b, c);
    if (clamped_c != c) cold->edit_wrap_affinity = false;
    c = clamped_c;
    a = tb_clamp(b, a);
    if (c != affinity_byte) cold->edit_affinity = CaretAffinity::Automatic;
    cold->edit_cursor = c;
    cold->edit_sel_anchor = a;
    sanitize_extra_cursors();
    const auto lc = text_buffer_line_col(b, c);

    const bool composing = focus && !d.read_only && ui.ime_owner == d.id && ui.ime_preedit.count > 0u;
    const uint32_t post_lines = tb_lines(b);

    const uint32_t visible_line_count = ed_visible_row(ext, post_lines);
    const bool has_folds = ext && ext->fold_count > 0u;
    mctx.ext = ext;
    if (has_folds && changed) force_wrap_reset = true;

    if (has_zones) ed_update_zone_heights(ext);
    const double total_zones_h = has_zones ? ed_zones_total_height(ext, post_lines) : 0.0;
    if (wrap_w > 0.0f) {
        if (!vc || force_wrap_reset) {
            vc = editor_vlist_prepare(&ui, d.id, visible_line_count, stride, editor_measure_row_height, &mctx);
            if (vc && force_wrap_reset && visible_line_count == pre_rows) {
                editor_vlist_reset(vc);
            }
        } else if (post_lines != pre_lines) {
            if (splice_line == UINT32_MAX ||
                !editor_vlist_splice(vc, splice_line, splice_old_span, splice_new_span))
            {
                vc = editor_vlist_prepare(&ui, d.id, visible_line_count, stride, editor_measure_row_height, &mctx);
            }
        } else if (splice_line != UINT32_MAX) {
            for (uint32_t row = splice_line; row < splice_line + splice_new_span && row < post_lines; ++row) {
                vlist_set_row_height_direct(vc, row, editor_measure_row_height(row, &mctx));
            }
        }
        cold->edit_wrap_version = b->version;
        cold->edit_wrap_lines = post_lines;
        cold->edit_wrap_width = wrap_w;
        cold->edit_wrap_tab_width = d.tab_width;
        cold->edit_wrap_font_size = d.font_size_px;
        cold->edit_wrap_font_id = d.font_id;
        cold->edit_wrap_font_revision = ctx->atlas.font_revision;
    }

    const uint32_t caret_row = ed_visible_row(ext, lc.line);
    const bool caret_visible = !ed_is_line_folded(ext, lc.line);
    preedit_row = UINT32_MAX;
    preedit_delta_h = 0.0;
    float active_caret_x = 0.0f;
    const uint32_t reveal_row = caret_visible ? caret_row : caret_row - 1u;
    double active_caret_y = text_top(reveal_row, ed_document_line(ext, reveal_row));
    {
        const size_t mk_cur = ctx->frame_arena.mark();
        const Str cur_line_str = text_buffer_line(b, lc.line, &ctx->frame_arena);
        const Str comp_str = composing ? Str{ ui.ime_preedit.data, ui.ime_preedit.count } : Str{};
        const Str eval_str = composing ? splice_editor_line(&ctx->frame_arena, cur_line_str, lc.col_byte, comp_str) : cur_line_str;
        const uint32_t eval_col = composing ? (lc.col_byte + ui.ime_comp_cursor_byte) : lc.col_byte;
        const bool eval_aff = composing ? false : cold->edit_wrap_affinity;
        if (vc && caret_visible) {
            const float base_h = editor_vlist_height(vc, caret_row);
            comp_active_h = base_h;
            if (composing) {
                const uint32_t comp_subs = count_wrapped_sublines(
                    ctx, d.font_id, eval_str.chars, eval_str.length, d.font_size_px, 0.0f, false, d.tab_width, wrap_w);
                comp_active_h = float(comp_subs > 0u ? comp_subs : 1u) * stride;
                preedit_row = caret_row;
                preedit_delta_h = double(comp_active_h) - double(base_h);
            }
            const TextVisualPos caret = editor_byte_to_visual(
                ctx, d, composing ? nullptr : ext, lc.line, eval_str, eval_col, wrap_w, eval_aff,
                composing ? CaretAffinity::Automatic : cold->edit_affinity);
            active_caret_x = caret.x;
            active_caret_y += double(caret.line_idx) * stride;
        } else {
            active_caret_x = composing
                ? (editor_x_ext(ctx, d, ext, lc.line, cur_line_str, lc.col_byte, true) + editor_x(ctx, d, comp_str, ui.ime_comp_cursor_byte))
                : editor_x_ext(ctx, d, ext, lc.line, cur_line_str, lc.col_byte, true, cold->edit_affinity);
        }
        ctx->frame_arena.rewind(mk_cur);
    }
    const auto update_scroll_bounds = [&]() noexcept {
        cold->vscroll_total_h = (vc ? vc->total_stride_sum : double(visible_line_count) * stride) +
            total_zones_h + preedit_delta_h + d.padding.top + d.padding.bottom;
        cold->vscroll_max_y = d.auto_height ? 0.0 : std::fmax(0.0, cold->vscroll_total_h - double(known_box_h));
    };
    update_scroll_bounds();

    if (cold->editor_scroll_pending) {
        const uint32_t line = std::min(cold->editor_scroll_line, post_lines - 1u);
        uint32_t row = ed_visible_row(ext, line);
        if (ed_is_line_folded(ext, line)) --row;
        double y = text_top(row, ed_document_line(ext, row));
        const float lh = text_height(row);
        update_scroll_bounds();
        const AlignY align = static_cast<AlignY>(cold->editor_scroll_align);
        if (align == AlignY::Center) y -= (double(view_h) - double(lh)) * 0.5;
        if (align == AlignY::Bottom) y -= double(view_h) - double(lh);
        cold->vscroll_pos_y = clamp_double(y, 0.0, cold->vscroll_max_y);
        cold->vscroll_vel_y = 0.0;
        cold->editor_scroll_pending = false;
    }

    if (cold->editor_reveal || (composing && ui.frame_ime_comp_edited)) {
        if (active_caret_y < cold->vscroll_pos_y) cold->vscroll_pos_y = active_caret_y;
        if (active_caret_y + double(stride) > cold->vscroll_pos_y + double(view_h)) {
            cold->vscroll_pos_y = active_caret_y + double(stride) - double(view_h);
        }
        if (wrap_w > 0.0f) {
            cold->edit_scroll_x = 0.0f;
        } else {
            const float width = std::fmax(20.0f, bounds.w - gutter - d.padding.left - d.padding.right - 16.0f);
            if (active_caret_x < cold->edit_scroll_x) cold->edit_scroll_x = active_caret_x;
            if (active_caret_x > cold->edit_scroll_x + width) cold->edit_scroll_x = active_caret_x - width;
        }
        cold->editor_reveal = false;
    }
    float render_view_h = view_h;
    if (d.auto_height) {
        cold->vscroll_pos_y = 0.0;
        cold->vscroll_max_y = 0.0;
        cold->vscroll_vel_y = 0.0;
        render_view_h = static_cast<float>(std::fmax(double(stride), cold->vscroll_total_h - double(d.padding.top + d.padding.bottom)));
    } else {
        cold->vscroll_pos_y = clamp_double(cold->vscroll_pos_y, 0.0, cold->vscroll_max_y);
    }

    const uint32_t first_row = row_at_y(cold->vscroll_pos_y, visible_line_count);
    const uint32_t first = ed_document_line(ext, first_row);
    double cur_top = text_top(first_row, first) - ed_zones_above_line(ext, first);
    double y_cur = cur_top;
    // Overscan feeds painting and tokenization only. Expose the actual
    // viewport to consumers that synchronize editors or review annotations.
    const double viewport_bottom = cold->vscroll_pos_y + double(render_view_h);
    const double y_limit = viewport_bottom + double(stride) * 2.0;
    uint32_t visible_first = first, visible_end = first;
    uint32_t end_row = first_row;
    do {
        const uint32_t line = ed_document_line(ext, end_row);
        y_cur += ed_zones_above_line(ext, line);
        const double text_bottom = y_cur + text_height(end_row);
        if (y_cur < viewport_bottom && text_bottom > cold->vscroll_pos_y) {
            if (visible_first == visible_end) visible_first = line;
            visible_end = line + 1u;
        }
        y_cur = text_bottom + ed_zones_after_line(ext, line);
        ++end_row;
    } while (end_row < visible_line_count && y_cur < y_limit);
    const uint32_t end = ed_document_line(ext, end_row - 1u) + 1u;
    update_scroll_bounds();

    auto* e = ctx->frame_arena.alloc<CodeEditorExtra>();
    auto* extra = ctx->frame_arena.alloc<BoxExtra>();
    if (!e || !extra) {
        if (vc) vc->measure_user_data = nullptr;
        return {};
    }
    *e = {};
    e->desc = d;
    e->desc.buffer = nullptr;
    e->scoped_theme = thm;
    e->count = end_row - first_row;
    e->lines = e->count > 0u ? ctx->frame_arena.alloc<EditorLine>(e->count) : nullptr;
    if (e->count > 0u && !e->lines) {
        if (vc) vc->measure_user_data = nullptr;
        return {};
    }
    const float content_w_est = std::fmax(0.0f, known_box_w - gutter - d.padding.left - d.padding.right - 14.0f);
    EditorZoneFill* zone_fills_buf = nullptr;
    uint32_t zone_fill_cap = 0u;
    uint32_t zone_fill_count = 0u;
    if (has_zones) {
        ext->resolved_zone_count = 0u;
        ext->viewport_clip_rect = { origin_x, origin_y, content_w_est, view_h };
        ext->resolved_frame = ui.frame_index;
        zone_fill_cap = ext->view_zone_count;
        zone_fills_buf = ctx->frame_arena.alloc<EditorZoneFill>(zone_fill_cap);
    }
    const auto emit_line_zones = [&](uint32_t doc_line, bool above) noexcept {
        if (!has_zones) return;
        const uint32_t begin = ed_zone_bound(ext, doc_line, !above);
        const uint32_t limit = above ? ed_zone_bound(ext, doc_line, true) : ed_zone_bound(ext, doc_line + 1u, false);
        for (uint32_t zi = begin; zi < limit; ++zi) {
            const CodeViewZone& z = ext->view_zones[zi].zone;
            const float zy_rel = float(cur_top - cold->vscroll_pos_y);
            const Rect screen_r = { origin_x, origin_y + zy_rel, content_w_est, z.height_px };
            ed_push_resolved_zone(ext, z.zone_id, doc_line, screen_r);
            if (z.fill_color.a > 0u && zone_fills_buf && zone_fill_count < zone_fill_cap) {
                zone_fills_buf[zone_fill_count++] = { zy_rel, z.height_px, z.fill_color };
            }
            cur_top += double(z.height_px);
        }
    };
    const bool has_live_diags = (b->diagnostics_revision == b->version && b->diagnostic_count > 0u && b->diagnostics != nullptr);
    const uint32_t* diag_sorted = has_live_diags
        ? reinterpret_cast<const uint32_t*>(
              reinterpret_cast<const char*>(b->diagnostics) + size_t(b->diagnostic_count) * sizeof(TextDiagnostic))
        : nullptr;
    const uint32_t* diag_pmax = diag_sorted ? (diag_sorted + b->diagnostic_count) : nullptr;
    const auto compute_line_diag = [&](uint32_t st, uint32_t le) noexcept -> uint8_t {
        uint8_t best_sev = 4u;
        if (has_live_diags) {
            uint32_t lo = 0u, hi = b->diagnostic_count;
            while (lo < hi) {
                const uint32_t mid = lo + (hi - lo) / 2u;
                if (b->diagnostics[diag_sorted[mid]].byte_start <= le) lo = mid + 1u;
                else hi = mid;
            }
            for (uint32_t k = lo; k-- > 0u;) {
                if (diag_pmax[k] < st) break;
                const auto& diagnostic = b->diagnostics[diag_sorted[k]];
                const bool matches = (diagnostic.byte_start == diagnostic.byte_end)
                    ? (diagnostic.byte_start >= st && diagnostic.byte_start <= le)
                    : (diagnostic.byte_end > st && diagnostic.byte_start <= le);
                if (!matches) continue;
                const uint8_t sev = static_cast<uint8_t>(diagnostic.severity);
                if (sev < best_sev) {
                    best_sev = sev;
                    if (best_sev == 0u) break;
                }
            }
        }
        return best_sev;
    };
    EditorLexCache* lex = nullptr;
    if (cache_lex) {
        ext = ensure_editor_ext(&ui, d.id);
        if (ext) {
            if (b->version != pre_edit_revision + lex_only_edit_count) earliest_lex_edit = UINT32_MAX;
            if (editor_lex_prepare(ext->lex, ctx->frame_arena, b, lex_language, first, end,
                                   pre_edit_revision, earliest_lex_edit)) lex = &ext->lex;
        }
    }
    uint32_t lex_checkpoint = UINT32_MAX;
    uint32_t lex_line = 0u;
    uint8_t lex_state = 0u;
    const auto line_lex_state = [&](uint32_t line) noexcept -> uint8_t {
        if (!lex) return 0u;
        const uint32_t checkpoint = line / kEditorLexBlockLines;
        if (checkpoint != lex_checkpoint) {
            lex_checkpoint = checkpoint;
            lex_line = checkpoint * kEditorLexBlockLines;
            lex_state = lex->checkpoints[checkpoint];
        }
        if (!editor_lex_advance(ctx->frame_arena, b, lex_language, lex_line, line, lex_state)) {
            lex = nullptr;
            return 0u;
        }
        lex_line = line;
        return lex_state;
    };
    for (uint32_t row = first_row; row < end_row; ++row) {
        const uint32_t line = ed_document_line(ext, row);
        emit_line_zones(line, true);
        const uint32_t st = tb_start(b, line);
        const uint32_t le = text_buffer_line_end(b, line);
        const float lh = text_height(row);
        e->lines[row - first_row] = {
            editor_slice(ctx, b, st, le),
            st,
            line,
            float(cur_top - cold->vscroll_pos_y),
            lh,
            compute_line_diag(st, le),
            ed_has_fold_start(ext, line),
            line_lex_state(line),
        };
        cur_top += double(lh);
        emit_line_zones(line, false);
    }
    e->zone_fills = zone_fills_buf;
    e->zone_fill_count = zone_fill_count;
    if (ext && ext->inlay_hint_count > 0u && e->count > 0u) {
        const uint32_t min_vis_l = e->lines[0].index;
        const uint32_t max_vis_l = e->lines[e->count - 1u].index;
        uint32_t lo = 0u, hi = ext->inlay_hint_count;
        while (lo < hi) {
            const uint32_t mid = lo + (hi - lo) / 2u;
            if (ext->inlay_hints[mid].line_index < min_vis_l) lo = mid + 1u;
            else hi = mid;
        }
        uint32_t end_hi = lo;
        while (end_hi < ext->inlay_hint_count && ext->inlay_hints[end_hi].line_index <= max_vis_l) ++end_hi;
        const uint32_t vis_h_count = end_hi - lo;
        if (vis_h_count > 0u) {
            if (CodeInlayHint* dst = ctx->frame_arena.alloc<CodeInlayHint>(vis_h_count)) {
                uint32_t out_hi = 0u;
                for (uint32_t hi_i = lo; hi_i < end_hi; ++hi_i) {
                    const auto& sh = ext->inlay_hints[hi_i];
                    const Str txt = ctx->frame_arena.push_str(ext->inlay_text_blob + sh.text_off, sh.text_len);
                    dst[out_hi++] = {sh.line_index, sh.col_byte, txt, sh.color, sh.background, sh.border_color, sh.radius_px};
                }
                e->inlay_hints = dst;
                e->inlay_hint_count = out_hi;
            }
        }
    }
    if (ext && ext->inline_highlight_count > 0u && e->count > 0u) {
        const uint32_t min_vis_l = e->lines[0].index;
        const uint32_t max_vis_l = e->lines[e->count - 1u].index;
        uint32_t lo = 0u, hi = ext->inline_highlight_count;
        while (lo < hi) {
            const uint32_t mid = lo + (hi - lo) / 2u;
            if (ext->inline_highlights[mid].line_index < min_vis_l) lo = mid + 1u;
            else hi = mid;
        }
        uint32_t end_ii = lo;
        while (end_ii < ext->inline_highlight_count && ext->inline_highlights[end_ii].line_index <= max_vis_l) ++end_ii;
        const uint32_t vis_ih_count = end_ii - lo;
        if (vis_ih_count > 0u) {
            if (CodeInlineHighlight* dst = ctx->frame_arena.alloc<CodeInlineHighlight>(vis_ih_count)) {
                std::memcpy(dst, ext->inline_highlights + lo, size_t(vis_ih_count) * sizeof(CodeInlineHighlight));
                e->inline_highlights = dst;
                e->inline_highlight_count = vis_ih_count;
            }
        }
    }
    if (d.show_overview_ruler) {
        const uint32_t explicit_n = ext ? ext->overview_marker_count : 0u;
        const uint32_t diag_n = has_live_diags ? std::min(b->diagnostic_count, 512u) : 0u;
        const uint32_t total_m = explicit_n + diag_n;
        if (total_m > 0u) {
            if (CodeOverviewMarker* dst = ctx->frame_arena.alloc<CodeOverviewMarker>(total_m)) {
                uint32_t out_m = 0u;
                for (uint32_t mi = 0u; mi < explicit_n; ++mi) {
                    dst[out_m++] = ext->overview_markers[mi];
                }
                if (has_live_diags) {
                    static constexpr Color diag_cols[] = {
                        Color::rgba8(234, 67, 53, 220), Color::rgba8(245, 158, 11, 220),
                        Color::rgba8(59, 130, 246, 200), Color::rgba8(139, 92, 246, 200)
                    };
                    for (uint32_t di = 0u; di < diag_n && out_m < total_m; ++di) {
                        const auto& diag = b->diagnostics[di];
                        const uint32_t dline = text_buffer_line_col(b, diag.byte_start).line;
                        const uint8_t sev = static_cast<uint8_t>(diag.severity) < 4u ? static_cast<uint8_t>(diag.severity) : 2u;
                        dst[out_m++] = {dline, diag_cols[sev], 2u};
                    }
                }
                e->overview_markers = dst;
                e->overview_marker_count = out_m;
            }
        }
    }
    if (vc) vc->measure_user_data = nullptr;
    e->total_lines = post_lines;
    e->gutter_sel_start = gutter_drag_start_line;
    e->gutter_sel_end = gutter_drag_end_line;
    if (d.show_sticky_header) {
        if (d.sticky_header_text.chars && d.sticky_header_text.length > 0u) {
            e->sticky_header_text = ctx->frame_arena.push_str(d.sticky_header_text.chars, d.sticky_header_text.length);
        } else if (cold->vscroll_pos_y > 0.5 && first > 0u && post_lines > 0u && !d.auto_height) {
            // Auto indentation-based Sticky Scroll: find nearest enclosing outer scope header.
            auto line_indent = [&](uint32_t li, bool* out_empty, bool* out_comment) noexcept -> uint32_t {
                const size_t mk = ctx->frame_arena.mark();
                const Str ls = text_buffer_line(b, li, &ctx->frame_arena);
                uint32_t col = 0u, idx = 0u;
                while (idx < ls.length && (ls.chars[idx] == ' ' || ls.chars[idx] == '\t')) {
                    col += (ls.chars[idx] == '\t') ? d.tab_width : 1u;
                    ++idx;
                }
                const bool empty = (idx >= ls.length);
                const bool comment = !empty && (
                    (ls.chars[idx] == '/' && idx + 1u < ls.length && (ls.chars[idx + 1u] == '/' || ls.chars[idx + 1u] == '*')) ||
                    ls.chars[idx] == '#' || ls.chars[idx] == '*' || ls.chars[idx] == '}');
                ctx->frame_arena.rewind(mk);
                if (out_empty) *out_empty = empty;
                if (out_comment) *out_comment = comment;
                return col;
            };
            uint32_t ref_indent = UINT32_MAX;
            for (uint32_t probe = first; probe < post_lines && probe < first + 8u; ++probe) {
                bool empty = false, comment = false;
                const uint32_t ind = line_indent(probe, &empty, &comment);
                if (!empty) { ref_indent = ind; break; }
            }
            if (ref_indent > 0u && ref_indent != UINT32_MAX) {
                const uint32_t min_scan = first > 512u ? (first - 512u) : 0u;
                for (uint32_t scan = first; scan > min_scan; --scan) {
                    const uint32_t cand = scan - 1u;
                    bool empty = false, comment = false;
                    const uint32_t ind = line_indent(cand, &empty, &comment);
                    if (!empty && !comment && ind < ref_indent) {
                        const uint32_t st = tb_start(b, cand);
                        const uint32_t le = text_buffer_line_end(b, cand);
                        const uint32_t raw_len = le - st;
                        if (raw_len <= 160u) {
                            e->sticky_header_text = editor_slice(ctx, b, st, le);
                        } else {
                            const uint32_t probe_len = raw_len < 164u ? raw_len : 164u;
                            Str sliced = editor_slice(ctx, b, st, st + probe_len);
                            sliced.length = utf8_clamp_boundary(sliced.chars, sliced.length, 160u);
                            e->sticky_header_text = sliced;
                        }
                        break;
                    }
                }
            }
        }
    }
    e->minimap_w = minimap_w;
    if (minimap_w > 0.0f && post_lines > 0u) {
        const uint32_t max_rows = static_cast<uint32_t>(clamp_double(std::floor(double(view_h) / 3.0), 8.0, 256.0));
        const uint32_t sample_n = post_lines < max_rows ? post_lines : max_rows;
        if (EditorMinimapRow* mrows = ctx->frame_arena.alloc<EditorMinimapRow>(sample_n)) {
            for (uint32_t ri = 0u; ri < sample_n; ++ri) {
                const uint32_t li = (sample_n == post_lines) ? ri
                    : static_cast<uint32_t>((uint64_t(ri) * uint64_t(post_lines - 1u)) / uint64_t(sample_n > 1u ? sample_n - 1u : 1u));
                const size_t mk = ctx->frame_arena.mark();
                const Str ls = text_buffer_line(b, li, &ctx->frame_arena);
                uint32_t ind = 0u, idx = 0u;
                while (idx < ls.length && (ls.chars[idx] == ' ' || ls.chars[idx] == '\t')) {
                    ind += (ls.chars[idx] == '\t') ? d.tab_width : 1u;
                    ++idx;
                }
                const uint32_t vis_len = (ls.length > idx) ? (ls.length - idx) : 0u;
                Color tint = Color::rgba8(thm.text_secondary.r, thm.text_secondary.g, thm.text_secondary.b, 130u);
                if (vis_len > 0u) {
                    const char fc = ls.chars[idx];
                    if ((fc == '/' && idx + 1u < ls.length && (ls.chars[idx + 1u] == '/' || ls.chars[idx + 1u] == '*')) || fc == '#') {
                        tint = Color::rgba8(thm.syntax_comment.r, thm.syntax_comment.g, thm.syntax_comment.b, 160u);
                    } else if (fc == '"' || fc == '\'' || fc == '`') {
                        tint = Color::rgba8(thm.syntax_string.r, thm.syntax_string.g, thm.syntax_string.b, 175u);
                    } else if ((fc >= 'a' && fc <= 'z') || (fc >= 'A' && fc <= 'Z')) {
                        tint = Color::rgba8(thm.syntax_keyword.r, thm.syntax_keyword.g, thm.syntax_keyword.b, 145u);
                    }
                }
                ctx->frame_arena.rewind(mk);
                mrows[ri] = {
                    static_cast<uint8_t>(ind < 40u ? ind : 40u),
                    static_cast<uint8_t>(vis_len < 120u ? vis_len : 120u),
                    tint
                };
            }
            e->minimap_rows = mrows;
            e->minimap_row_count = sample_n;
        }
    }
    if (d.language.chars && d.language.length > 0u) {
        e->language = ctx->frame_arena.push_str(d.language.chars, d.language.length);
    }
    e->bracket_a_byte = UINT32_MAX;
    e->bracket_b_byte = UINT32_MAX;
    if (d.highlight_matching_brackets && tb_len(b) > 0u) {
        auto bracket_pair = [](char ch, char* match, bool* forward) noexcept -> bool {
            switch (ch) {
                case '(': *match = ')'; *forward = true;  return true;
                case '[': *match = ']'; *forward = true;  return true;
                case '{': *match = '}'; *forward = true;  return true;
                case ')': *match = '('; *forward = false; return true;
                case ']': *match = '['; *forward = false; return true;
                case '}': *match = '{'; *forward = false; return true;
                default: return false;
            }
        };
        const uint32_t blen = tb_len(b);
        uint32_t cand = UINT32_MAX;
        char open_ch = 0, target_ch = 0;
        bool forward = true;
        if (c > 0u && bracket_pair(tb_byte(b, c - 1u), &target_ch, &forward)) {
            cand = c - 1u;
            open_ch = tb_byte(b, cand);
        } else if (c < blen && bracket_pair(tb_byte(b, c), &target_ch, &forward)) {
            cand = c;
            open_ch = tb_byte(b, cand);
        }
        if (cand != UINT32_MAX) {
            constexpr uint32_t kMaxBracketScan = 4096u;
            int32_t depth = 1;
            if (forward) {
                const uint32_t lim = (blen - cand > kMaxBracketScan) ? (cand + kMaxBracketScan) : blen;
                for (uint32_t p = cand + 1u; p < lim; ++p) {
                    const char ch = tb_byte(b, p);
                    if (ch == open_ch) ++depth;
                    else if (ch == target_ch && --depth == 0) { e->bracket_a_byte = cand; e->bracket_b_byte = p; break; }
                }
            } else {
                const uint32_t lim = (cand > kMaxBracketScan) ? (cand - kMaxBracketScan) : 0u;
                for (uint32_t p = cand; p > lim; --p) {
                    const char ch = tb_byte(b, p - 1u);
                    if (ch == open_ch) ++depth;
                    else if (ch == target_ch && --depth == 0) { e->bracket_a_byte = p - 1u; e->bracket_b_byte = cand; break; }
                }
            }
        }
    }
    if (d.show_diagnostic_tooltips && has_live_diags && hovered_line >= 0 && !pointer_in_zone && ui.has_pointer &&
        ui.pointer_pos.x >= origin_x && static_cast<uint32_t>(hovered_line) < post_lines) {
        const uint32_t hline = static_cast<uint32_t>(hovered_line);
        const uint32_t hst = tb_start(b, hline);
        const uint32_t hle = text_buffer_line_end(b, hline);
        const Str hstr = text_buffer_line(b, hline, &ctx->frame_arena);
        const uint32_t hcol = editor_hit_ext(ctx, d, ext, hline, hstr, ui.pointer_pos.x - origin_x + cold->edit_scroll_x);
        const uint32_t hbyte = hst + hcol;
        const TextDiagnostic* hit_diag = nullptr;
        uint32_t best_orig_idx = UINT32_MAX;
        uint32_t lo = 0u, hi = b->diagnostic_count;
        while (lo < hi) {
            const uint32_t mid = lo + (hi - lo) / 2u;
            if (b->diagnostics[diag_sorted[mid]].byte_start <= hle) lo = mid + 1u;
            else hi = mid;
        }
        for (uint32_t k = lo; k-- > 0u;) {
            if (diag_pmax[k] < hst) break;
            const uint32_t orig_i = diag_sorted[k];
            if (orig_i >= best_orig_idx) continue;
            const auto& diag = b->diagnostics[orig_i];
            if (!diag.message.chars || diag.message.length == 0u) continue;
            const bool hit = (diag.byte_end > diag.byte_start)
                ? (hbyte >= diag.byte_start && hbyte <= diag.byte_end)
                : (diag.byte_start >= hst && diag.byte_start <= hle);
            if (hit) {
                best_orig_idx = orig_i;
                hit_diag = &diag;
            }
        }
        if (hit_diag) {
            const Str tip = ctx->frame_arena.push_str(hit_diag->message.chars, hit_diag->message.length);
            if (tip.chars && tip.length > 0u) {
                set_tooltip(d.id, TooltipDesc{ .text = tip, .delay_seconds = 0.15f, .max_width_px = 420.0f });
            }
        }
    }
    e->cursor = c;
    e->anchor = a;
    e->active_line = lc.line;
    e->focused = focus;
    e->caret_x = active_caret_x;
    e->wrap_affinity = (wrap_w > 0.0f) && cold->edit_wrap_affinity;
    e->scroll = cold->vscroll_pos_y;
    e->total_h = cold->vscroll_total_h;
    e->scroll_x = cold->edit_scroll_x;
    e->stride = stride;
    e->gutter = gutter;
    e->wrap_w = wrap_w;

    if (ext) {
        if (!d.read_only && ext->ghost_len > 0u) {
            e->ghost_text = ctx->frame_arena.push_str(ext->ghost_text, ext->ghost_len);
        }
        if (ext->search_len > 0u) {
            e->search_query = ctx->frame_arena.push_str(ext->search_query, ext->search_len);
            e->search_case_sensitive = ext->search_case_sensitive;
        }
        if (ext->extra_cursor_count > 0u) {
            e->extra_cursors = ctx->frame_arena.alloc_uninit<EditorCursor>(ext->extra_cursor_count);
            if (e->extra_cursors) {
                std::memcpy(e->extra_cursors, ext->extra_cursors, size_t(ext->extra_cursor_count) * sizeof(EditorCursor));
                e->extra_cursor_count = ext->extra_cursor_count;
            }
        }
    }

    if (composing) {
        e->composition = ctx->frame_arena.push_str(ui.ime_preedit.data, ui.ime_preedit.count);
        const auto clauses = ime_clauses(ctx);
        if (auto* copy = ctx->frame_arena.alloc_uninit<ImeClause>(clauses.size())) {
            if (!clauses.empty()) std::memcpy(copy, clauses.data(), clauses.size_bytes());
            e->clauses = {copy, clauses.size()};
        }
        e->comp_cursor = ui.ime_comp_cursor_byte;
        e->comp_selection = ui.ime_comp_sel_len_byte;
    }
    *extra = {};
    extra->layer = ctx->active_ui->current_layer;
    extra->kind = CustomCmdKind::CodeEditor;
    extra->id = d.id;
    extra->is_virtual_list = !d.auto_height;
    extra->show_scrollbar = d.show_scrollbar;
    if (BoxExtraCold* box_cold = ensure_box_extra_cold(ctx->frame_arena, extra)) {
        box_cold->code_editor = e;
    }

    const uint32_t ce_node_idx = layout_open(ctx->active_ui->layout, d.id);
    LayoutNodeConfig decl = {};
    decl.width = d.width;
    decl.height = d.auto_height
        ? Sizing::fixed(static_cast<float>(std::fmax(double(stride + d.padding.top + d.padding.bottom), cold->vscroll_total_h)))
        : d.height;
    decl.emit_custom = true;
    decl.custom_data = extra;
    decl.user_data = extra;
    layout_configure_open(ctx->active_ui->layout, decl);
    if (ce_node_idx < ctx->active_ui->layout->nodes.count) {
        ctx->active_ui->layout->nodes.data[ce_node_idx].has_overflow_visual = true;
    }
    layout_close(ctx->active_ui->layout);
    if (changed) request_redraw(ctx);
    if (focus && !d.read_only) {
        ui.ime_cursor_logical = {
            origin_x + active_caret_x - cold->edit_scroll_x,
            origin_y + float(active_caret_y - cold->vscroll_pos_y),
            2.0f,
            stride,
        };
        ui.ime_cursor_offset_win = 0;
        const uint32_t lo = std::min(c, a), hi = std::max(c, a), len = tb_len(b);
        auto& doc = ui.ime_document;
        const uint64_t identity = tb_document_id(b);
        if (doc.owner != d.id || doc.editor_identity != identity || doc.editor_revision != b->version ||
            lo != doc.origin + doc.selection_start || hi != doc.origin + doc.selection_end) {
            const uint32_t start = tb_clamp(b, lo - std::min(lo, kImeContextMargin));
            const uint32_t stop = tb_clamp(b, hi + std::min(len - hi, kImeContextMargin));
            if (char* out = ime_document_storage(ui, d.id, start, stop, a, c)) {
                tb_copy(b, start, stop, out);
                doc.editor_identity = identity;
                doc.editor_revision = b->version;
            }
        }
    }
    const uint32_t summary_start = tb_start(b, lc.line), summary_end = text_buffer_line_end(b, lc.line);
    char summary[256];
    uint32_t summary_size = text_buffer_copy_range(b, summary_start, summary_end - summary_start > 256u ? summary_start + 256u : summary_end, summary, sizeof(summary));
    summary_size = utf8_clamp_boundary(summary, summary_size, summary_size);
    auto* semantic = a11y_emit(ctx, d.id, A11yRole::CodeEditor, {}, { summary, summary_size }, A11yState_Multiline | (d.read_only ? A11yState_ReadOnly : 0u), 1u | (d.read_only ? 0u : 128u));
    if (semantic) {
        semantic->layout_node_idx = ce_node_idx;
        semantic->node.min_value = 1.0f;
        semantic->node.max_value = float(post_lines);
        semantic->node.value_num = float(lc.line + 1u);
    }
    return { changed, focus, composing, c, a, lc.line, lc.col_byte, visible_first, visible_end, post_lines, focus ? ui.ime_cursor_logical : Rect{},
             hovered_line, clicked_gutter_line, gutter_drag_start_line, gutter_drag_end_line, gutter_dragging_now };
}

namespace {
void emit_editor_colored_run(
    Context* ctx,
    const CodeEditorDesc& d,
    const char* s,
    uint32_t len,
    uint32_t token_base_off,
    const SyntaxToken* tokens,
    uint32_t token_count,
    float ox,
    float sy,
    float scroll_x,
    float asc,
    float stride,
    const ClipEntry& clip,
    float dpi,
    float* io_pen_x) noexcept
{
    if (!ctx || !ctx->atlas.font_valid || !s || len == 0u || !io_pen_x) return;
    const uint16_t primary_slot = resolve_font_slot_idx(&ctx->atlas, d.font_id);
    if (primary_slot == kInvalidFont) return;
    const uint32_t slice_end = token_base_off + len;
    bool same_font = true;
    bool tokens_sorted = true;
    uint32_t prev_end = 0u;
    for (uint32_t t = 0u; t < token_count; ++t) {
        const auto& tok = tokens[t];
        if (tok.byte_start < prev_end || tok.byte_end < tok.byte_start) {
            tokens_sorted = false;
        }
        prev_end = tok.byte_end;
        if (tok.byte_end <= token_base_off || tok.byte_start >= slice_end) continue;
        if (tok.font_id != d.font_id && resolve_font_slot_idx(&ctx->atlas, tok.font_id) != primary_slot) {
            same_font = false;
        }
    }
    if (same_font) {
        const float primary_space_adv_em = ctx->atlas.slots[primary_slot].space_advance_em;
        const float base_px = d.font_size_px;
        const float phys_px = base_px * dpi;
        const float base_y_px = sy * dpi + asc;
        const auto lookup_color = [&](uint32_t abs_byte) noexcept -> Color {
            if (token_count == 0u) return d.text_color;
            if (tokens_sorted) {
                uint32_t lo = 0u, hi = token_count;
                while (lo < hi) {
                    const uint32_t mid = lo + ((hi - lo) >> 1u);
                    if (tokens[mid].byte_end <= abs_byte) lo = mid + 1u;
                    else hi = mid;
                }
                if (lo < token_count && abs_byte >= tokens[lo].byte_start && abs_byte < tokens[lo].byte_end) {
                    return resolve_theme_color(tokens[lo].color, d.text_color);
                }
                return d.text_color;
            }
            for (uint32_t t = 0u; t < token_count; ++t) {
                if (abs_byte >= tokens[t].byte_start && abs_byte < tokens[t].byte_end) {
                    return resolve_theme_color(tokens[t].color, d.text_color);
                }
            }
            return d.text_color;
        };
        uint32_t pos = 0u;
        while (pos < len) {
            if (s[pos] == '\t') {
                *io_pen_x += static_cast<float>(d.tab_width) * primary_space_adv_em * base_px;
                ++pos;
                continue;
            }
            uint32_t run_end = pos;
            while (run_end < len && s[run_end] != '\t') {
                ++run_end;
            }
            const size_t mk = ctx->frame_arena.mark();
            const std::span<const ShapedGlyph> glyphs = shape_utf8_run(ctx, primary_slot, s + pos, run_end - pos);
            for (const ShapedGlyph& g : glyphs) {
                const float pen_x_px = (ox + *io_pen_x - scroll_x) * dpi;
                emit_slug_glyph_quad(
                    ctx, g.font_slot, g.glyph_id, phys_px,
                    pen_x_px, base_y_px, g.x_offset_em, g.y_offset_em,
                    clip, lookup_color(token_base_off + pos + g.cluster));
                *io_pen_x += g.x_advance_1px * base_px;
            }
            ctx->frame_arena.rewind(mk);
            pos = run_end;
        }
        return;
    }
    uint32_t pos = token_base_off;
    float py = 0.0f;
    for (uint32_t t = 0u; t < token_count; ++t) {
        const auto& tok = tokens[t];
        if (tok.byte_end <= pos || tok.byte_end <= tok.byte_start) continue;
        if (tok.byte_start >= slice_end) break;
        const uint32_t ca_raw = (tok.byte_start > pos) ? tok.byte_start : pos;
        const uint32_t cz_raw = (tok.byte_end < slice_end) ? tok.byte_end : slice_end;
        const uint32_t ca = token_base_off + utf8_clamp_boundary(s, len, ca_raw - token_base_off);
        const uint32_t cz = token_base_off + utf8_clamp_boundary(s, len, cz_raw - token_base_off);
        if (ca > pos) {
            emit_utf8_glyph_run(ctx, d.font_id, s + (pos - token_base_off), ca - pos,
                d.font_size_px, 0.0f, asc, stride, d.text_color,
                ox, sy, scroll_x, 0.0f, clip, dpi, false, false, io_pen_x, &py, d.tab_width);
        }
        if (cz > ca) {
            emit_utf8_glyph_run(ctx, tok.font_id, s + (ca - token_base_off), cz - ca,
                d.font_size_px, 0.0f, asc, stride, resolve_theme_color(tok.color, d.text_color),
                ox, sy, scroll_x, 0.0f, clip, dpi, false, false, io_pen_x, &py, d.tab_width);
        }
        pos = (cz > pos) ? cz : pos;
    }
    if (pos < slice_end) {
        emit_utf8_glyph_run(ctx, d.font_id, s + (pos - token_base_off), slice_end - pos,
            d.font_size_px, 0.0f, asc, stride, d.text_color,
            ox, sy, scroll_x, 0.0f, clip, dpi, false, false, io_pen_x, &py, d.tab_width);
    }
}

void emit_editor_token_slice(
    Context* ctx,
    const CodeEditorDesc& d,
    Str sub_str,
    Str orig_str,
    uint32_t slice_orig_start,
    uint32_t slice_orig_end,
    uint32_t sub_local_off,
    const SyntaxToken* tokens,
    uint32_t token_count,
    float ox,
    float sy,
    float asc,
    float stride,
    const ClipEntry& clip,
    float dpi) noexcept
{
    (void)orig_str;
    if (slice_orig_end <= slice_orig_start || !sub_str.chars) return;
    float pen_x = (sub_local_off > 0u) ? editor_x(ctx, d, sub_str, sub_local_off) : 0.0f;
    emit_editor_colored_run(
        ctx, d, sub_str.chars + sub_local_off, slice_orig_end - slice_orig_start,
        slice_orig_start, tokens, token_count,
        ox, sy, 0.0f, asc, stride, clip, dpi, &pen_x);
}
} // namespace

void emit_code_editor_command(Context* ctx, const CodeEditorExtra* e, Rect bb, const ClipEntry& outer, float dpi) noexcept {
    const auto& d = e->desc;
    auto* ws = state_map_find(&ctx->active_ui->states, d.id);
    WidgetCold* cold = ensure_widget_cold(ws);
    const Rect box = bb;
    ws->last_box_logical = box;
    ws->viewport_dim = { box.w, box.h };
    const double max_y = std::fmax(0.0, e->total_h - double(box.h));
    if (cold) {
        cold->vscroll_total_h = e->total_h;
        cold->vscroll_max_y = max_y;
    }

    const float actual_wrap_w = editor_wrap_width(d, box.w, e->gutter);
    if (d.word_wrap && actual_wrap_w > 0.0f && actual_wrap_w != e->wrap_w) {
        request_redraw(ctx);
    }

    const auto rect = [&](Rect r, Color color) noexcept {
        push_prim(ctx, Prim::make_rect({ r.x * dpi, r.y * dpi, r.w * dpi, r.h * dpi }, outer.rect, color));
    };
    push_prim(ctx, Prim::make_rect({ box.x * dpi, box.y * dpi, box.w * dpi, box.h * dpi }, outer.rect, d.background, scale_corners(d.radius, dpi), e->focused ? d.focus_border_color : d.border_color, (e->focused ? d.focus_border_width : d.border_width) * dpi));
    rect({ box.x + 1.0f, box.y + 1.0f, e->gutter, box.h - 2.0f }, d.gutter_background);
    const uint32_t outer_clip_index=ctx->render_clip_index;
    const uint32_t outer_clip_shape=ctx->render_clip_shape;
    if(d.scroll_fade_px>0) {
        const Vec4 fade={float(std::fmin(d.scroll_fade_px,e->scroll))*dpi,
            float(std::fmin(d.scroll_fade_px,std::fmax(0.0,max_y-e->scroll)))*dpi,0,0};
        const ClipEntry content_clip=make_box_clip(ctx,outer,
            {box.x*dpi,(box.y+d.padding.top)*dpi,box.w*dpi,std::fmax(0.f,box.h-d.padding.top-d.padding.bottom)*dpi},{},false,fade);
        ctx->render_clip_index=content_clip.indexed ? content_clip.shape : outer_clip_index;
        ctx->render_clip_shape=content_clip.shape ? content_clip.shape : outer_clip_shape;
    }
    const float ox = box.x + d.padding.left + e->gutter;
    const float oy = box.y + d.padding.top;
    const float right_reserve = (d.show_scrollbar ? 14.0f : 0.0f) + e->minimap_w;
    const ClipEntry clip = { rect_intersect(outer.rect, layer_rect(ctx,{ ox * dpi, oy * dpi, std::fmax(0.0f, box.w - e->gutter - d.padding.left - d.padding.right - right_reserve) * dpi, std::fmax(0.0f, box.h - d.padding.top - d.padding.bottom) * dpi })), 0.0f };
    const ClipEntry gutter_clip = { rect_intersect(outer.rect, layer_rect(ctx,{ box.x * dpi, oy * dpi, (e->gutter + d.padding.left) * dpi, std::fmax(0.0f, box.h - d.padding.top - d.padding.bottom) * dpi })), 0.0f };
    const uint16_t slot = resolve_font_slot_idx(&ctx->atlas, d.font_id);
    const float eff_span = scaled_font_span_px(ctx, d.font_id, d.font_size_px);
    const float lead_y = std::fmax(0.0f, (e->stride - eff_span) * 0.5f);
    const float asc = (slot != kInvalidFont ? ctx->atlas.slots[slot].ascent_em * d.font_size_px : d.font_size_px * 0.8f) * dpi + lead_y * dpi;
    const auto underline_preedit = [&](Str row, uint32_t offset, uint32_t begin, uint32_t end, float ox, float y,
                                       const ClipEntry& cp) {
        auto it = std::lower_bound(e->clauses.begin(), e->clauses.end(), begin,
            [](const ImeClause& clause, uint32_t pos) { return clause.byte_end <= pos; });
        for (; it != e->clauses.end() && it->byte_start < end; ++it) {
            const uint32_t lo = std::max(it->byte_start, begin), hi = std::min(it->byte_end, end);
            const float x0 = editor_x(ctx, d, row, offset + lo - begin);
            const float x1 = editor_x(ctx, d, row, offset + hi - begin);
            const float gap = hi == it->byte_end && hi < e->composition.length ? 1.0f : 0.0f;
            const float width = std::fabs(x1 - x0) - gap;
            const float h = it->style == ImeClauseStyle::Target ? 2.5f : 1.0f;
            if (width > 0) push_prim(ctx, Prim::make_rect({(ox + std::min(x0, x1)) * dpi,
                (y + e->stride - 1.0f - h) * dpi, width * dpi, h * dpi}, cp.rect, d.composition_color));
        }
    };
    const auto glyph = [&](Str s, Color color, uint16_t font, float x, float y, const ClipEntry& cp) noexcept {
        float px = 0.0f, py = 0.0f;
        emit_utf8_glyph_run(ctx, font, s.chars, s.length, d.font_size_px, 0.0f, asc, e->stride, color, x, y, 0.0f, 0.0f, cp, dpi, false, false, &px, &py, d.tab_width);
    };
    const uint32_t lo = e->cursor < e->anchor ? e->cursor : e->anchor;
    const uint32_t hi = e->cursor > e->anchor ? e->cursor : e->anchor;
    const float vis_top = oy - e->stride;
    const float vis_bot = oy + std::fmax(0.0f, box.h - d.padding.top - d.padding.bottom) + e->stride;
    Context* prev_cur = current_context();
    set_current_context(ctx);
    const Theme prev_t0 = ctx->theme_stack[0];
    const uint32_t prev_td = ctx->theme_depth;
    const uint32_t prev_to = ctx->theme_overflow;
    ctx->theme_stack[0] = e->scoped_theme;
    ctx->theme_depth = 1u;
    ctx->theme_overflow = 0u;

    for (uint32_t zi = 0u; zi < e->zone_fill_count; ++zi) {
        const auto& zf = e->zone_fills[zi];
        if (zf.fill_color.a == 0u) continue;
        push_prim(ctx, Prim::make_rect(
            { ox * dpi, (oy + zf.y_rel) * dpi, std::fmax(0.0f, box.w - e->gutter - d.padding.left - d.padding.right) * dpi, zf.height_px * dpi },
            clip.rect, zf.fill_color));
    }
    const float hint_sz = std::fmax(9.0f, d.font_size_px * 0.88f);
    const float hint_span = scaled_font_span_px(ctx, d.font_id, hint_sz);
    const float hint_asc = slot != kInvalidFont ? ctx->atlas.slots[slot].ascent_em * hint_sz * dpi : hint_sz * dpi * 0.8f;
    const float hint_y_off = std::fmax(0.0f, (e->stride - hint_span) * 0.5f);
    const auto emit_inlay_pill = [&](const CodeInlayHint& h, float pill_x, float line_y, const InlayHintMetrics& m) noexcept {
        if (m.box_w <= 0.0f) return;
        if (h.background.a > 0u || h.border_color.a > 0u) {
            push_prim(ctx, Prim::make_rect(
                { pill_x * dpi, (line_y + 1.5f) * dpi, m.box_w * dpi, std::fmax(2.0f, e->stride - 3.0f) * dpi },
                clip.rect, h.background, Corners::all(h.radius_px * dpi),
                h.border_color, h.border_color.a > 0u ? dpi : 0.0f));
        }
        if (m.text_w <= 0.0f) return;
        const Color hcol = resolve_theme_color(h.color, e->scoped_theme.text_muted);
        ClipEntry text_clip = clip;
        if (m.clamped) {
            text_clip.rect = rect_intersect(clip.rect, layer_rect(ctx,
                { (pill_x + m.pad_x) * dpi, line_y * dpi, m.text_w * dpi, e->stride * dpi }));
        }
        float px = 0.0f, py = 0.0f;
        emit_utf8_glyph_run(ctx, d.font_id, h.text.chars, h.text.length, hint_sz, 0.0f, hint_asc, e->stride, hcol,
            pill_x + m.pad_x, line_y + hint_y_off, 0.0f, 0.0f, text_clip, dpi, false, false, &px, &py, d.tab_width);
    };
    const auto emit_eol_inlay_hints = [&](uint32_t line_idx, uint32_t line_len, float start_x, float line_y) noexcept {
        const InlayHintRange hr = extra_inlay_range(e, line_idx);
        if (hr.begin >= hr.end) return;
        float hx = start_x + 8.0f;
        for (uint32_t hi = hr.begin; hi < hr.end; ++hi) {
            const auto& h = e->inlay_hints[hi];
            if (h.col_byte < line_len || !h.text.chars || h.text.length == 0u) continue;
            const InlayHintMetrics m = measure_inlay_hint(ctx, d, h.text, h.background, h.border_color);
            emit_inlay_pill(h, hx, line_y, m);
            hx += m.box_w + 6.0f;
        }
    };
    const auto emit_sel_inlay = [&](uint32_t line_idx, Str sub_s, uint32_t range_start, uint32_t total_len,
                                    uint32_t sel_a, uint32_t sel_z, float line_y, float scroll_x, Color sel_col, float nl_extra) noexcept {
        if (!extra_has_inline_inlays(e, line_idx, total_len)) {
            emit_selection_bands(ctx, d.font_id, sub_s.chars, sub_s.length, sel_a, sel_z,
                d.font_size_px, 0.0f, false, true, d.tab_width,
                ox, line_y * dpi, e->stride * dpi, scroll_x, dpi, clip.rect, sel_col, 0.0f, nl_extra);
            return;
        }
        const InlayHintRange hr = extra_inlay_range(e, line_idx);
        const uint32_t range_end = range_start + sub_s.length;
        InlineInlayBudget budget = InlineInlayBudget::make(ctx, d.font_id, d.font_size_px, d.tab_width, e->wrap_w);
        float seg_x = 0.0f;
        uint32_t pos = 0u;
        for (uint32_t hi = hr.begin; hi < hr.end; ++hi) {
            const auto& h = e->inlay_hints[hi];
            if (h.col_byte >= total_len) break;
            if (!h.text.chars || h.text.length == 0u || h.col_byte < range_start) continue;
            if (h.col_byte >= range_end) break;
            const uint32_t h_rel = utf8_grapheme_start_at(sub_s.chars, sub_s.length, h.col_byte - range_start);
            if (h_rel > pos) {
                const uint32_t ia = sel_a > pos ? sel_a : pos;
                const uint32_t iz = sel_z < h_rel ? sel_z : h_rel;
                if (iz > ia) {
                    emit_selection_bands(ctx, d.font_id, sub_s.chars + pos, h_rel - pos, ia - pos, iz - pos,
                        d.font_size_px, 0.0f, false, true, d.tab_width,
                        ox + seg_x, line_y * dpi, e->stride * dpi, scroll_x, dpi, clip.rect, sel_col, 0.0f, 0.0f);
                }
                seg_x += editor_chunk_width(ctx, d, { sub_s.chars + pos, h_rel - pos });
                pos = h_rel;
            }
            seg_x += budget.apply(sub_s, range_start, h_rel, measure_inlay_hint(ctx, d, h.text, h.background, h.border_color)).inline_advance;
        }
        const uint32_t tail_len = sub_s.length - pos;
        const uint32_t ia = sel_a > pos ? sel_a : pos;
        const uint32_t iz = sel_z < sub_s.length ? sel_z : sub_s.length;
        if (iz > ia || nl_extra > 0.0f) {
            emit_selection_bands(ctx, d.font_id, sub_s.chars + pos, tail_len,
                ia > pos ? (ia - pos) : 0u, iz > pos ? (iz - pos) : 0u,
                d.font_size_px, 0.0f, false, true, d.tab_width,
                ox + seg_x, line_y * dpi, e->stride * dpi, scroll_x, dpi, clip.rect, sel_col, 0.0f, nl_extra);
        }
    };
    const auto emit_run_with_inline_inlays = [&](uint32_t line_idx, Str sub_s, uint32_t range_start, uint32_t total_len,
                                                 const SyntaxToken* toks, uint32_t tok_cnt, float line_y, float scroll_x,
                                                 bool has_preedit, uint32_t preedit_col, float preedit_w, float* io_pen_x) noexcept {
        const InlayHintRange hr = extra_inlay_range(e, line_idx);
        const uint32_t range_end = range_start + sub_s.length;
        uint32_t pos = 0u;
        bool preedit_emitted = !has_preedit;
        auto emit_text_chunk = [&](uint32_t c_end) noexcept {
            if (!preedit_emitted && preedit_col >= pos && preedit_col < c_end) {
                if (preedit_col > pos) {
                    emit_editor_colored_run(ctx, d, sub_s.chars + pos, preedit_col - pos, range_start + pos,
                        toks, tok_cnt, ox, line_y, scroll_x, asc, e->stride, clip, dpi, io_pen_x);
                }
                *io_pen_x += preedit_w;
                preedit_emitted = true;
                if (c_end > preedit_col) {
                    emit_editor_colored_run(ctx, d, sub_s.chars + preedit_col, c_end - preedit_col, range_start + preedit_col,
                        toks, tok_cnt, ox, line_y, scroll_x, asc, e->stride, clip, dpi, io_pen_x);
                }
            } else if (c_end > pos) {
                emit_editor_colored_run(ctx, d, sub_s.chars + pos, c_end - pos, range_start + pos,
                    toks, tok_cnt, ox, line_y, scroll_x, asc, e->stride, clip, dpi, io_pen_x);
            }
            pos = c_end;
        };
        InlineInlayBudget budget = InlineInlayBudget::make(ctx, d.font_id, d.font_size_px, d.tab_width, e->wrap_w);
        for (uint32_t hi = hr.begin; hi < hr.end; ++hi) {
            const auto& h = e->inlay_hints[hi];
            if (h.col_byte >= total_len) break;
            if (!h.text.chars || h.text.length == 0u || h.col_byte < range_start) continue;
            if (h.col_byte >= range_end) break;
            const uint32_t h_rel = utf8_grapheme_start_at(sub_s.chars, sub_s.length, h.col_byte - range_start);
            if (h_rel > pos) emit_text_chunk(h_rel);
            const InlayHintMetrics m = budget.apply(sub_s, range_start, h_rel, measure_inlay_hint(ctx, d, h.text, h.background, h.border_color));
            if (m.inline_advance > 0.0f) {
                emit_inlay_pill(h, ox + *io_pen_x - scroll_x + kInlayInlineGap, line_y, m);
                *io_pen_x += m.inline_advance;
            }
        }
        if (pos < sub_s.length) emit_text_chunk(sub_s.length);
        if (!preedit_emitted) {
            *io_pen_x += preedit_w;
        }
    };

    const float tag_w = (d.line_decorator && d.gutter_tag_width_px > 0.0f) ? d.gutter_tag_width_px : 0.0f;
    for (uint32_t i = 0u; i < e->count; ++i) {
        const auto& l = e->lines[i];
        const float y = oy + l.y_rel;
        CodeLineDecoration dec = {};
        bool has_dec = d.line_decorator && d.line_decorator(l.index, &dec, d.line_decorator_user_data);
        if (!has_dec && l.diag_severity < 4u) {
            static constexpr Color colors[] = {
                Color::rgba8(234, 67, 53, 72), Color::rgba8(245, 158, 11, 72),
                Color::rgba8(59, 130, 246, 56), Color::rgba8(139, 92, 246, 56)
            };
            static constexpr Color bars[] = {
                Color::rgba8(234, 67, 53), Color::rgba8(245, 158, 11),
                Color::rgba8(59, 130, 246), Color::rgba8(139, 92, 246)
            };
            dec.row_bg = colors[l.diag_severity];
            dec.gutter_bar_color = bars[l.diag_severity];
            has_dec = true;
        }
        if (has_dec && dec.row_bg.a > 0u) {
            push_prim(ctx, Prim::make_rect({ ox * dpi, y * dpi, (box.w - e->gutter - d.padding.left - d.padding.right) * dpi, l.height * dpi }, clip.rect, dec.row_bg));
        }
        if (l.index == e->active_line) {
            push_prim(ctx, Prim::make_rect({ ox * dpi, y * dpi, (box.w - e->gutter - d.padding.left - d.padding.right) * dpi, l.height * dpi }, clip.rect, d.active_line_color));
        }
        if (e->gutter_sel_start >= 0 && int32_t(l.index) >= e->gutter_sel_start && int32_t(l.index) <= e->gutter_sel_end && e->gutter > 0.0f) {
            const Color ghl = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 48u);
            push_prim(ctx, Prim::make_rect({ (box.x + 1.0f) * dpi, y * dpi, e->gutter * dpi, l.height * dpi }, gutter_clip.rect, ghl));
        }
        if (has_dec && dec.gutter_bar_color.a > 0u && e->gutter > 0.0f) {
            push_prim(ctx, Prim::make_rect({ (box.x + 1.0f) * dpi, y * dpi, 2.0f * dpi, l.height * dpi }, gutter_clip.rect, dec.gutter_bar_color));
        }
        if (d.show_line_numbers && !(has_dec && dec.hide_line_number)) {
            char n[16];
            const uint32_t disp_num = (has_dec && dec.has_display_line_number) ? dec.display_line_number : (l.index + 1u);
            const int len = std::snprintf(n, sizeof(n), "%u", disp_num);
            const Str ns = { n, static_cast<uint32_t>(len) };
            glyph(ns, l.index == e->active_line ? d.gutter_active_text_color : d.gutter_text_color, d.font_id, ox - tag_w - 12.0f - editor_x(ctx, d, ns, ns.length), y, gutter_clip);
        }
        if (has_dec && dec.gutter_tag.chars && dec.gutter_tag.length > 0u && tag_w > 0.0f) {
            const Color tcol = resolve_theme_color(dec.gutter_tag_color, d.gutter_text_color);
            glyph(dec.gutter_tag, tcol, d.font_id, ox - 8.0f - editor_x(ctx, d, dec.gutter_tag, dec.gutter_tag.length), y, gutter_clip);
        }

        const uint32_t length = l.text.length;
        SyntaxToken local_tokens[256];
        const uint32_t token_capacity=l.text.length>256 ? l.text.length : 256;
        SyntaxToken* tokens=token_capacity>256 ? ctx->frame_arena.alloc<SyntaxToken>(token_capacity) : local_tokens;
        const bool use_lang_tok = e->language.chars && e->language.length > 0u &&
            (d.tokenizer == nullptr || d.tokenizer == tokenize_cpp_hlsl);
        const uint32_t returned = tokens ? (use_lang_tok
            ? tokenize_language_with_theme_stateful(e->language, l.text, l.lex_in_state, nullptr, tokens, token_capacity, e->scoped_theme)
            : ((d.tokenizer == tokenize_cpp_hlsl)
                ? tokenize_cpp_hlsl_with_theme(l.text, tokens, token_capacity, e->scoped_theme)
                : (d.tokenizer ? d.tokenizer(l.index, l.text, tokens, token_capacity, d.tokenizer_user_data) : 0u))) : 0u;
        const uint32_t count=returned<token_capacity ? returned : token_capacity;
        const bool preedit = e->composition.length > 0u && l.index == e->active_line;
        const uint32_t caret = preedit && e->cursor >= l.start && e->cursor <= l.start + length ? e->cursor - l.start : length;

        if (d.show_indent_guides && d.tab_width > 0u && length > 0u) {
            uint32_t lead_cols = 0u;
            for (uint32_t li = 0u; li < length; ++li) {
                if (l.text.chars[li] == ' ') ++lead_cols;
                else if (l.text.chars[li] == '\t') lead_cols += d.tab_width;
                else break;
            }
            const uint32_t levels = lead_cols / d.tab_width;
            if (levels > 0u && slot != kInvalidFont) {
                const float tab_px = float(d.tab_width) * ctx->atlas.slots[slot].space_advance_em * d.font_size_px;
                const Color guide_col = Color::rgba8(e->scoped_theme.border_line.r, e->scoped_theme.border_line.g, e->scoped_theme.border_line.b, 72u);
                for (uint32_t lv = 1u; lv <= levels && lv <= 16u; ++lv) {
                    const float gx = ox + float(lv) * tab_px - (e->wrap_w <= 0.0f ? e->scroll_x : 0.0f);
                    push_prim(ctx, Prim::make_rect({ gx * dpi, y * dpi, std::fmax(1.0f, dpi * 0.75f), l.height * dpi }, clip.rect, guide_col));
                }
            }
        }

        if (e->wrap_w <= 0.0f) {
            const bool line_inline_inlays = extra_has_inline_inlays(e, l.index, length);
            if (!preedit && (e->bracket_a_byte != UINT32_MAX || e->bracket_b_byte != UINT32_MAX)) {
                const uint32_t bpts[2] = { e->bracket_a_byte, e->bracket_b_byte };
                const Color bfill = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 48u);
                const Color bbord = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 160u);
                for (uint32_t bi = 0u; bi < 2u; ++bi) {
                    const uint32_t bp = bpts[bi];
                    if (bp >= l.start && bp < l.start + length) {
                        const uint32_t bcol = bp - l.start;
                        const float bx0 = ox + editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, bcol, true) - e->scroll_x;
                        const float bx1 = ox + editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, bcol + 1u, false) - e->scroll_x;
                        if (bx1 > bx0) {
                            push_prim(ctx, Prim::make_rect({ bx0 * dpi, (y + 1.0f) * dpi, (bx1 - bx0) * dpi, std::fmax(2.0f, e->stride - 2.0f) * dpi },
                                clip.rect, bfill, Corners::all(2.0f * dpi), bbord, dpi));
                        }
                    }
                }
            }
            if (!preedit && e->extra_cursor_count > 0u) {
                for (uint32_t ek = 0u; ek < e->extra_cursor_count; ++ek) {
                    const uint32_t ec = e->extra_cursors[ek].byte;
                    const uint32_t ea = e->extra_cursors[ek].anchor;
                    const uint32_t elo = ec < ea ? ec : ea;
                    const uint32_t ehi = ec > ea ? ec : ea;
                    if (ehi > l.start && elo <= l.start + length && ehi > elo) {
                        const uint32_t sa = elo > l.start ? elo - l.start : 0u;
                        const uint32_t sz = ehi < l.start + length ? ehi - l.start : length;
                        emit_sel_inlay(l.index, l.text, 0u, length, sa, sz, y, e->scroll_x, d.selection_color, 0.0f);
                    }
                }
            }
            if (!preedit && e->inline_highlight_count > 0u && length > 0u) {
                for (uint32_t ih_i = 0u; ih_i < e->inline_highlight_count; ++ih_i) {
                    const auto& ih = e->inline_highlights[ih_i];
                    if (ih.line_index != l.index) continue;
                    const uint32_t s0 = utf8_clamp_boundary(l.text.chars, length, ih.start_col_byte < length ? ih.start_col_byte : length);
                    const uint32_t s1 = utf8_clamp_boundary(l.text.chars, length, ih.end_col_byte < length ? ih.end_col_byte : length);
                    if (s1 <= s0) continue;
                    const float x0 = ox + editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, s0, true) - e->scroll_x;
                    const float x1 = ox + editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, s1, false) - e->scroll_x;
                    if (x1 > x0) {
                        push_prim(ctx, Prim::make_rect(
                            { x0 * dpi, (y + 1.0f) * dpi, (x1 - x0) * dpi, std::fmax(2.0f, e->stride - 2.0f) * dpi },
                            clip.rect, ih.background, Corners::all(ih.radius_px * dpi),
                            ih.border_color, ih.border_color.a > 0u ? dpi : 0.0f));
                    }
                }
            }
            if (!preedit && e->search_query.length > 0u && length >= e->search_query.length) {
                constexpr Color kSearchHl = Color::rgba8(245, 196, 66, 84);
                uint32_t mpos = 0u;
                while (ed_find_substr(l.text.chars, length, e->search_query.chars, e->search_query.length,
                                      mpos, e->search_case_sensitive, &mpos)) {
                    emit_sel_inlay(l.index, l.text, 0u, length, mpos, mpos + e->search_query.length, y, e->scroll_x, kSearchHl, 0.0f);
                    mpos += e->search_query.length;
                }
            }
            if (!preedit && hi > l.start && lo <= l.start + length) {
                const uint32_t a = lo > l.start ? lo - l.start : 0u;
                const uint32_t z = hi < l.start + length ? hi - l.start : length;
                const bool spans_nl = hi > l.start + length;
                emit_sel_inlay(l.index, l.text, 0u, length, a, z, y, e->scroll_x, d.selection_color,
                    spans_nl ? d.font_size_px * 0.6f : 0.0f);
            }
            const float preedit_width = preedit ? editor_x(ctx, d, e->composition, e->composition.length) : 0.0f;
            float line_pen_x = 0.0f;
            if (line_inline_inlays) {
                emit_run_with_inline_inlays(l.index, l.text, 0u, length, tokens, count, y, e->scroll_x,
                    preedit, caret, preedit_width, &line_pen_x);
            } else if (!preedit) {
                emit_editor_colored_run(
                    ctx, d, l.text.chars, length, 0u, tokens, count,
                    ox, y, e->scroll_x, asc, e->stride, clip, dpi, &line_pen_x);
            } else {
                if (caret > 0u) {
                    emit_editor_colored_run(
                        ctx, d, l.text.chars, caret, 0u, tokens, count,
                        ox, y, e->scroll_x, asc, e->stride, clip, dpi, &line_pen_x);
                }
                line_pen_x += preedit_width;
                if (caret < length) {
                    emit_editor_colored_run(
                        ctx, d, l.text.chars + caret, length - caret, caret, tokens, count,
                        ox, y, e->scroll_x, asc, e->stride, clip, dpi, &line_pen_x);
                }
            }
            float eol_x = ox + line_pen_x - e->scroll_x;
            if (l.has_fold_marker) {
                const Str dots = str_lit("...");
                const float mx = eol_x + 6.0f;
                const float dw = editor_x(ctx, d, dots, dots.length);
                push_prim(ctx, Prim::make_rect(
                    { (mx - 3.0f) * dpi, (y + 2.0f) * dpi, (dw + 6.0f) * dpi, std::fmax(2.0f, e->stride - 4.0f) * dpi },
                    clip.rect, Color::rgba8(140, 150, 170, 36), Corners::all(3.0f * dpi)));
                glyph(dots, Color::rgba8(140, 150, 170, 195), d.font_id, mx, y, clip);
                eol_x = mx + dw + 3.0f;
            }
            emit_eol_inlay_hints(l.index, length, eol_x, y);
            if (e->focused && l.index == e->active_line) {
                const uint32_t col = e->cursor - l.start;
                const float x = ox + (preedit ? editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, col, true) : e->caret_x) - e->scroll_x;
                float caret_x = x;
                const float ca = e->composition.length ? editor_x(ctx, d, e->composition, e->comp_cursor) : 0.0f;
                if (e->composition.length) {
                    const float cz = editor_x(ctx, d, e->composition, e->comp_cursor + e->comp_selection);
                    push_prim(ctx, Prim::make_rect({ (x + ca) * dpi, y * dpi, (cz - ca) * dpi, e->stride * dpi }, clip.rect, d.selection_color));
                    glyph(e->composition, d.composition_color, d.font_id, x, y, clip);
                    underline_preedit(e->composition, 0, 0, e->composition.length, x, y, clip);
                    caret_x += ca;
                }
                if (ctx->active_ui->caret_blink_on) {
                    push_prim(ctx, Prim::make_rect({ caret_x * dpi, y * dpi, 1.5f * dpi, e->stride * dpi }, clip.rect, d.caret_color));
                }
                if (!preedit && e->ghost_text.length > 0u) {
                    uint32_t gl = e->ghost_text.length;
                    for (uint32_t gk = 0u; gk < gl; ++gk) {
                        if (e->ghost_text.chars[gk] == '\n' || e->ghost_text.chars[gk] == '\r') { gl = gk; break; }
                    }
                    if (gl > 0u) {
                        glyph({ e->ghost_text.chars, gl }, Color::rgba8(140, 150, 170, 170), d.font_id, caret_x + 1.5f, y, clip);
                    }
                }
                if (e->composition.length > 0u && preedit_width > 0.0f) {
                    ctx->active_ui->ime_cursor_logical = { x, y, preedit_width > 2.0f ? preedit_width : 2.0f, e->stride };
                    ctx->active_ui->ime_cursor_offset_win = static_cast<int32_t>(std::floor(ca * logical_to_window_scale(ctx) + 0.5f));
                } else {
                    ctx->active_ui->ime_cursor_logical = { caret_x, y, 2.0f, e->stride };
                    ctx->active_ui->ime_cursor_offset_win = 0;
                }
            }
            if (e->focused && ctx->active_ui->caret_blink_on && e->extra_cursor_count > 0u) {
                for (uint32_t ek = 0u; ek < e->extra_cursor_count; ++ek) {
                    const uint32_t ec = e->extra_cursors[ek].byte;
                    if (ec >= l.start && ec <= l.start + length) {
                        const float ex = ox + editor_x_extra_range(ctx, d, e, l.index, l.text, 0u, length, ec - l.start, true, e->extra_cursors[ek].affinity) - e->scroll_x;
                        push_prim(ctx, Prim::make_rect({ ex * dpi, y * dpi, 1.5f * dpi, e->stride * dpi }, clip.rect, d.caret_color));
                    }
                }
            }
        } else {
            const size_t sp_mark = ctx->frame_arena.mark();
            const uint32_t comp_len = preedit ? e->composition.length : 0u;
            const uint32_t comp_end = caret + comp_len;
            const Str draw_str = (comp_len > 0u)
                ? splice_editor_line(&ctx->frame_arena, l.text, caret, e->composition)
                : l.text;

            const bool has_sel = (hi > l.start && lo <= l.start + length);
            const uint32_t raw_sel_a = has_sel ? (lo > l.start ? lo - l.start : 0u) : 0u;
            const uint32_t raw_sel_z = has_sel ? (hi < l.start + length ? hi - l.start : length) : 0u;
            const uint32_t spl_sel_a = (comp_len > 0u && raw_sel_a >= caret) ? (raw_sel_a + comp_len) : raw_sel_a;
            const uint32_t spl_sel_z = (comp_len > 0u && raw_sel_z > caret) ? (raw_sel_z + comp_len) : raw_sel_z;
            const bool spans_nl = has_sel && (hi > l.start + length);

            // Remap tokens if preedit is spliced inline before suffix text.
            SyntaxToken local_prefix[256],local_suffix[256];
            SyntaxToken* orig_prefix_tokens=count>256 ? ctx->frame_arena.alloc<SyntaxToken>(count) : local_prefix;
            SyntaxToken* orig_suffix_tokens=count>256 ? ctx->frame_arena.alloc<SyntaxToken>(count) : local_suffix;
            if(!orig_prefix_tokens || !orig_suffix_tokens) { ctx->frame_arena.rewind(sp_mark); continue; }
            for (uint32_t t = 0u; t < count; ++t) {
                orig_prefix_tokens[t] = tokens[t];
                orig_suffix_tokens[t] = tokens[t];
                orig_suffix_tokens[t].byte_start = tokens[t].byte_start >= caret ? tokens[t].byte_start - caret : 0u;
                orig_suffix_tokens[t].byte_end = tokens[t].byte_end >= caret ? tokens[t].byte_end - caret : 0u;
            }

            const bool has_caret = e->focused && l.index == e->active_line;
            WrappedSubline csub = {};
            float caret_x = ox;
            float caret_y = y;
            const bool wrap_inline_inlays = !preedit && extra_has_inline_inlays(e, l.index, length);
            const auto line_wrap_insets = wrap_inline_inlays
                ? extra_wrap_insets(ctx, d, e, l.index, draw_str)
                : std::span<const WrappedInlineInset>{};
            if (has_caret) {
                const uint32_t col = e->cursor - l.start;
                const uint32_t caretspl = (comp_len > 0u) ? (caret + e->comp_cursor) : col;
                const bool caret_aff = (comp_len > 0u) ? false : e->wrap_affinity;
                csub = locate_wrapped_offset(
                    ctx, d.font_id, draw_str.chars, draw_str.length, caretspl, caret_aff,
                    d.font_size_px, 0.0f, false, d.tab_width, e->wrap_w, nullptr, line_wrap_insets);
                caret_x = ox + e->caret_x;
                caret_y = y + float(csub.sub_idx) * e->stride;
            }

            bool comp_rect_set = false;
            float comp_first_x = ox, comp_first_y = y, comp_first_w = 0.0f;

            for_each_wrapped_subline(ctx, d.font_id, draw_str.chars, draw_str.length, d.font_size_px, 0.0f, false, d.tab_width, e->wrap_w,
                [&](const WrappedSubline& sub) noexcept {
                    const float sy = y + float(sub.sub_idx) * e->stride;
                    if (sy < vis_top && !(comp_len > 0u && has_caret && sub.sub_idx == csub.sub_idx)) return true;
                    if (sy > vis_bot && !(comp_len > 0u && has_caret && sub.sub_idx <= csub.sub_idx)) return false;
                    const Str sub_str = { draw_str.chars ? draw_str.chars + sub.start : "", sub.end - sub.start };
                    const bool is_last = (sub.end >= draw_str.length);

                    if (!preedit && (e->bracket_a_byte != UINT32_MAX || e->bracket_b_byte != UINT32_MAX)) {
                        const uint32_t bpts[2] = { e->bracket_a_byte, e->bracket_b_byte };
                        const Color bfill = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 48u);
                        const Color bbord = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 160u);
                        for (uint32_t bi = 0u; bi < 2u; ++bi) {
                            const uint32_t bp = bpts[bi];
                            if (bp >= l.start && bp < l.start + length) {
                                const uint32_t bcol = bp - l.start;
                                if (bcol >= sub.start && bcol < sub.end) {
                                    const float bx0 = ox + editor_x_extra_range(ctx, d, e, l.index, sub_str, sub.start, length, bcol - sub.start, true);
                                    const float bx1 = ox + editor_x_extra_range(ctx, d, e, l.index, sub_str, sub.start, length, bcol + 1u - sub.start, false);
                                    if (bx1 > bx0) {
                                        push_prim(ctx, Prim::make_rect(
                                            { bx0 * dpi, (sy + 1.0f) * dpi, (bx1 - bx0) * dpi, std::fmax(2.0f, e->stride - 2.0f) * dpi },
                                            clip.rect, bfill, Corners::all(2.0f * dpi), bbord, dpi));
                                    }
                                }
                            }
                        }
                    }

                    if (!preedit && e->extra_cursor_count > 0u) {
                        for (uint32_t ek = 0u; ek < e->extra_cursor_count; ++ek) {
                            const uint32_t ec = e->extra_cursors[ek].byte;
                            const uint32_t ea = e->extra_cursors[ek].anchor;
                            const uint32_t elo = ec < ea ? ec : ea;
                            const uint32_t ehi = ec > ea ? ec : ea;
                            if (ehi > l.start && elo <= l.start + length && ehi > elo) {
                                const uint32_t sa = elo > l.start ? elo - l.start : 0u;
                                const uint32_t sz = ehi < l.start + length ? ehi - l.start : length;
                                const uint32_t hs = sa > sub.start ? sa : sub.start;
                                const uint32_t he = sz < sub.end ? sz : sub.end;
                                if (he > hs) {
                                    emit_sel_inlay(l.index, sub_str, sub.start, length, hs - sub.start, he - sub.start, sy, 0.0f, d.selection_color, 0.0f);
                                }
                            }
                        }
                    }

                    if (!preedit && e->inline_highlight_count > 0u && length > 0u) {
                        for (uint32_t ih_i = 0u; ih_i < e->inline_highlight_count; ++ih_i) {
                            const auto& ih = e->inline_highlights[ih_i];
                            if (ih.line_index != l.index) continue;
                            const uint32_t s0 = ih.start_col_byte < length ? ih.start_col_byte : length;
                            const uint32_t s1 = ih.end_col_byte < length ? ih.end_col_byte : length;
                            if (s1 > sub.start && s0 < sub.end) {
                                const uint32_t hs = s0 > sub.start ? s0 : sub.start;
                                const uint32_t he = s1 < sub.end ? s1 : sub.end;
                                const float x0 = ox + editor_x_extra_range(ctx, d, e, l.index, sub_str, sub.start, length, hs - sub.start, true);
                                const float x1 = ox + editor_x_extra_range(ctx, d, e, l.index, sub_str, sub.start, length, he - sub.start, false);
                                if (x1 > x0) {
                                    push_prim(ctx, Prim::make_rect(
                                        { x0 * dpi, (sy + 1.0f) * dpi, (x1 - x0) * dpi, std::fmax(2.0f, e->stride - 2.0f) * dpi },
                                        clip.rect, ih.background, Corners::all(ih.radius_px * dpi),
                                        ih.border_color, ih.border_color.a > 0u ? dpi : 0.0f));
                                }
                            }
                        }
                    }

                    if (!preedit && e->search_query.length > 0u && length >= e->search_query.length) {
                        constexpr Color kSearchHl = Color::rgba8(245, 196, 66, 84);
                        uint32_t mpos = 0u;
                        while (ed_find_substr(l.text.chars, length, e->search_query.chars, e->search_query.length,
                                              mpos, e->search_case_sensitive, &mpos)) {
                            const uint32_t m_end = mpos + e->search_query.length;
                            if (m_end > sub.start && mpos < sub.end) {
                                const uint32_t hs = mpos > sub.start ? mpos : sub.start;
                                const uint32_t he = m_end < sub.end ? m_end : sub.end;
                                emit_sel_inlay(l.index, sub_str, sub.start, length, hs - sub.start, he - sub.start, sy, 0.0f, kSearchHl, 0.0f);
                            }
                            mpos = m_end;
                        }
                    }

                    if (has_sel && !preedit) {
                        const uint32_t hs = spl_sel_a > sub.start ? spl_sel_a : sub.start;
                        const uint32_t he = spl_sel_z < sub.end ? spl_sel_z : sub.end;
                        const bool sub_nl = is_last && spans_nl;
                        if (he > hs || sub_nl) {
                            emit_sel_inlay(l.index, sub_str, sub.start, length,
                                hs - sub.start, (he > sub.start) ? (he - sub.start) : 0u,
                                sy, 0.0f, d.selection_color, sub_nl ? d.font_size_px * 0.6f : 0.0f);
                        }
                    }

                    // 1. Pre-composition prefix of this subline (or entire subline when not composing)
                    const uint32_t p1_end = (comp_len > 0u && sub.end > caret) ? caret : sub.end;
                    float sub_pen_x = 0.0f;
                    if (wrap_inline_inlays) {
                        emit_run_with_inline_inlays(l.index, sub_str, sub.start, length, tokens, count, sy, 0.0f,
                            false, 0u, 0.0f, &sub_pen_x);
                    } else if (p1_end > sub.start) {
                        emit_editor_token_slice(
                            ctx, d, sub_str, l.text,
                            sub.start, p1_end, 0u,
                            orig_prefix_tokens, count, ox, sy, asc, e->stride, clip, dpi);
                    }

                    // 2. Inline IME composition inside this subline
                    if (comp_len > 0u && sub.end > caret && sub.start < comp_end) {
                        const uint32_t cs = sub.start > caret ? sub.start : caret;
                        const uint32_t ce = sub.end < comp_end ? sub.end : comp_end;
                        const float cx0 = ox + editor_x(ctx, d, sub_str, cs - sub.start);
                        const float cx1 = ox + editor_x(ctx, d, sub_str, ce - sub.start);
                        const uint32_t cl_a = caret + e->comp_cursor;
                        const uint32_t cl_z = caret + e->comp_cursor + e->comp_selection;
                        if (e->comp_selection > 0u && cl_z > cs && cl_a < ce) {
                            const uint32_t ha = cl_a > cs ? cl_a : cs;
                            const uint32_t hz = cl_z < ce ? cl_z : ce;
                            const float hx0 = ox + editor_x(ctx, d, sub_str, ha - sub.start);
                            const float hx1 = ox + editor_x(ctx, d, sub_str, hz - sub.start);
                            if (hx1 > hx0) {
                                push_prim(ctx, Prim::make_rect({ hx0 * dpi, sy * dpi, (hx1 - hx0) * dpi, e->stride * dpi }, clip.rect, d.selection_color));
                            }
                        }
                        glyph({ draw_str.chars + cs, ce - cs }, d.composition_color, d.font_id, cx0, sy, clip);
                        if (cx1 > cx0) {
                            underline_preedit(sub_str, cs - sub.start, cs - caret, ce - caret, ox, sy, clip);
                            if (!comp_rect_set || (has_caret && sub.sub_idx == csub.sub_idx)) {
                                comp_rect_set = true;
                                comp_first_x = cx0;
                                comp_first_y = sy;
                                comp_first_w = cx1 - cx0;
                            }
                        }
                    }

                    // 3. Post-composition suffix of this subline
                    if (comp_len > 0u && sub.end > comp_end) {
                        const uint32_t ss = sub.start > comp_end ? sub.start : comp_end;
                        if (sub.end > ss) {
                            const Str orig_sfx = (l.text.chars && length > caret) ? Str{ l.text.chars + caret, length - caret } : Str{};
                            emit_editor_token_slice(
                                ctx, d, sub_str, orig_sfx,
                                ss - comp_end, sub.end - comp_end, ss - sub.start,
                                orig_suffix_tokens, count,
                                ox, sy, asc, e->stride, clip, dpi);
                        }
                    }
                    if (is_last) {
                        float eol_x = ox + (wrap_inline_inlays ? sub_pen_x : editor_x(ctx, d, sub_str, sub_str.length));
                        if (l.has_fold_marker) {
                            const Str dots = str_lit("...");
                            const float mx = eol_x + 6.0f;
                            const float dw = editor_x(ctx, d, dots, dots.length);
                            push_prim(ctx, Prim::make_rect(
                                { (mx - 3.0f) * dpi, (sy + 2.0f) * dpi, (dw + 6.0f) * dpi, std::fmax(2.0f, e->stride - 4.0f) * dpi },
                                clip.rect, Color::rgba8(140, 150, 170, 36), Corners::all(3.0f * dpi)));
                            glyph(dots, Color::rgba8(140, 150, 170, 195), d.font_id, mx, sy, clip);
                            eol_x = mx + dw + 3.0f;
                        }
                        emit_eol_inlay_hints(l.index, length, eol_x, sy);
                    }
                    return true;
                }, line_wrap_insets);

            if (has_caret) {
                if (ctx->active_ui->caret_blink_on) {
                    push_prim(ctx, Prim::make_rect({ caret_x * dpi, caret_y * dpi, 1.5f * dpi, e->stride * dpi }, clip.rect, d.caret_color));
                }
                if (comp_len == 0u && e->ghost_text.length > 0u) {
                    uint32_t gl = e->ghost_text.length;
                    for (uint32_t gk = 0u; gk < gl; ++gk) {
                        if (e->ghost_text.chars[gk] == '\n' || e->ghost_text.chars[gk] == '\r') { gl = gk; break; }
                    }
                    if (gl > 0u) {
                        glyph({ e->ghost_text.chars, gl }, Color::rgba8(140, 150, 170, 170), d.font_id, caret_x + 1.5f, caret_y, clip);
                    }
                }
                if (comp_len > 0u && comp_rect_set && comp_first_w > 0.0f && std::fabs(comp_first_y - caret_y) < 0.5f) {
                    ctx->active_ui->ime_cursor_logical = { comp_first_x, comp_first_y, comp_first_w > 2.0f ? comp_first_w : 2.0f, e->stride };
                    ctx->active_ui->ime_cursor_offset_win = static_cast<int32_t>(std::floor(std::fmax(0.0f, caret_x - comp_first_x) * logical_to_window_scale(ctx) + 0.5f));
                } else {
                    ctx->active_ui->ime_cursor_logical = { caret_x, caret_y, 2.0f, e->stride };
                    ctx->active_ui->ime_cursor_offset_win = 0;
                }
            }
            if (e->focused && ctx->active_ui->caret_blink_on && e->extra_cursor_count > 0u) {
                for (uint32_t ek = 0u; ek < e->extra_cursor_count; ++ek) {
                    const uint32_t ec = e->extra_cursors[ek].byte;
                    if (ec >= l.start && ec <= l.start + length) {
                        const uint32_t ec_col = ec - l.start;
                        const uint32_t ec_spl = (comp_len > 0u && ec_col >= caret) ? (ec_col + comp_len) : ec_col;
                        float ex_local = 0.0f;
                        const WrappedSubline esub = locate_wrapped_offset(
                            ctx, d.font_id, draw_str.chars, draw_str.length, ec_spl, false,
                            d.font_size_px, 0.0f, false, d.tab_width, e->wrap_w, &ex_local, line_wrap_insets, e->extra_cursors[ek].affinity);
                        if (wrap_inline_inlays) {
                            const Str esub_str = { draw_str.chars ? draw_str.chars + esub.start : "", esub.end - esub.start };
                            ex_local = editor_x_extra_range(ctx, d, e, l.index, esub_str, esub.start, length,
                                ec_col >= esub.start ? (ec_col - esub.start) : 0u, true, e->extra_cursors[ek].affinity);
                        }
                        push_prim(ctx, Prim::make_rect(
                            { (ox + ex_local) * dpi, (y + float(esub.sub_idx) * e->stride) * dpi, 1.5f * dpi, e->stride * dpi },
                            clip.rect, d.caret_color));
                    }
                }
            }
            ctx->frame_arena.rewind(sp_mark);
        }
    }
    if (d.show_sticky_header && e->sticky_header_text.length > 0u && e->scroll > 0.5 && !d.auto_height) {
        const float sh_h = e->stride + 4.0f;
        const float sh_w = std::fmax(0.0f, box.w - 2.0f - right_reserve);
        const ClipEntry sh_clip = { rect_intersect(outer.rect, layer_rect(ctx, { (box.x + 1.0f) * dpi, (box.y + 1.0f) * dpi, sh_w * dpi, sh_h * dpi })), 0.0f };
        push_prim(ctx, Prim::make_rect({ (box.x + 1.0f) * dpi, (box.y + 1.0f) * dpi, sh_w * dpi, sh_h * dpi }, outer.rect, d.gutter_background));
        push_prim(ctx, Prim::make_rect({ (box.x + 1.0f) * dpi, (box.y + 1.0f + sh_h - 1.0f) * dpi, sh_w * dpi, dpi }, outer.rect, d.border_color));
        glyph(e->sticky_header_text, d.gutter_active_text_color, d.font_id, ox, box.y + 3.0f, sh_clip);
    }
    ctx->theme_stack[0] = prev_t0;
    ctx->theme_depth = prev_td;
    ctx->theme_overflow = prev_to;
    set_current_context(prev_cur);
    ctx->render_clip_index=outer_clip_index;
    ctx->render_clip_shape=outer_clip_shape;
    if (e->minimap_w > 0.0f && e->minimap_rows && e->minimap_row_count > 0u && box.h > 16.0f) {
        const float mm_x = box.x + box.w - (d.show_scrollbar ? 14.0f : 0.0f) - e->minimap_w;
        const float mm_y = box.y + 1.0f;
        const float mm_h = std::fmax(4.0f, box.h - 2.0f);
        const Color mm_bg = Color::rgba8(d.gutter_background.r, d.gutter_background.g, d.gutter_background.b, 210u);
        push_prim(ctx, Prim::make_rect({ mm_x * dpi, mm_y * dpi, e->minimap_w * dpi, mm_h * dpi }, outer.rect, mm_bg));
        push_prim(ctx, Prim::make_rect({ mm_x * dpi, mm_y * dpi, dpi, mm_h * dpi }, outer.rect, d.border_color));
        const float pitch = std::fmin(3.0f, mm_h / float(e->minimap_row_count));
        const float bar_h = std::fmax(1.2f, pitch * 0.65f);
        const float content_h = float(e->minimap_row_count) * pitch;
        const float avail_w = std::fmax(4.0f, e->minimap_w - 8.0f);
        for (uint32_t ri = 0u; ri < e->minimap_row_count; ++ri) {
            const auto& mr = e->minimap_rows[ri];
            if (mr.span == 0u) continue;
            const float bx = mm_x + 4.0f + std::fmin(avail_w * 0.45f, float(mr.indent) * 0.85f);
            const float bw = std::fmin(mm_x + e->minimap_w - 4.0f - bx, std::fmax(2.0f, float(mr.span) * 0.52f));
            if (bw <= 0.5f) continue;
            const float by = mm_y + 2.0f + float(ri) * pitch;
            push_prim(ctx, Prim::make_rect({ bx * dpi, by * dpi, bw * dpi, bar_h * dpi }, outer.rect, mr.tint));
        }
        // Translucent viewport indicator thumb
        if (e->total_h > 1.0) {
            const float vis_frac = static_cast<float>(clamp_double(double(box.h) / e->total_h, 0.06, 1.0));
            const float scroll_frac = (max_y > 0.5) ? static_cast<float>(clamp_double(e->scroll / max_y, 0.0, 1.0)) : 0.0f;
            const float thumb_h = std::fmax(14.0f, content_h * vis_frac);
            const float thumb_y = mm_y + 2.0f + scroll_frac * std::fmax(0.0f, content_h - thumb_h);
            const Color thumb_col = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 38u);
            const Color thumb_brd = Color::rgba8(e->scoped_theme.accent.r, e->scoped_theme.accent.g, e->scoped_theme.accent.b, 92u);
            push_prim(ctx, Prim::make_rect({ (mm_x + 1.0f) * dpi, thumb_y * dpi, (e->minimap_w - 2.0f) * dpi, thumb_h * dpi },
                outer.rect, thumb_col, Corners::all(2.0f * dpi), thumb_brd, dpi));
        }
    }
    if (d.show_overview_ruler && e->overview_marker_count > 0u && e->total_lines > 0u && box.w > 24.0f && box.h > 12.0f) {
        const float rx = box.x + box.w - 11.0f;
        const float rw = 9.0f;
        const float ry = box.y + 4.0f;
        const float rh = std::fmax(4.0f, box.h - 8.0f);
        const float inv_lines = 1.0f / float(e->total_lines);
        const float mh = std::fmax(2.5f, std::fmin(8.0f, rh * inv_lines));
        for (uint32_t mi = 0u; mi < e->overview_marker_count; ++mi) {
            const auto& mk = e->overview_markers[mi];
            if (mk.color.a == 0u) continue;
            const float frac = clamp_range(float(mk.line_index) * inv_lines, 0.0f, 1.0f);
            const float my = ry + frac * std::fmax(0.0f, rh - mh);
            const float mx = (mk.lane == 2u) ? (rx + rw * 0.5f) : rx;
            const float mw = (mk.lane == 0u) ? rw : (rw * 0.5f);
            push_prim(ctx, Prim::make_rect({ mx * dpi, my * dpi, mw * dpi, mh * dpi }, outer.rect, mk.color, Corners::all(1.0f * dpi)));
        }
    }
    if (d.show_scrollbar) {
        const ScrollbarGeom sb = compute_vscrollbar_geom(ws, ctx->effective_layout_direction == LayoutDirection::Rtl);
        emit_scrollbar_overlay(
            ctx, d.id, sb, false, outer,
            e->scoped_theme.scrollbar_track, e->scoped_theme.scrollbar_thumb,
            e->scoped_theme.scrollbar_thumb_hover, e->scoped_theme.scrollbar_thumb_drag, dpi);
    }
}

uint32_t c_bridge_tokenize_cpp_hlsl(Str line, void* out, uint32_t cap, CTokenEmitFn emit) noexcept {
    return tokenize_cpp_hlsl_emit(line, out, cap, active_theme(current_context()), emit);
}

uint32_t c_bridge_tokenize_language(Str language, Str line, void* out, uint32_t cap, CTokenEmitFn emit) noexcept {
    return tokenize_language_emit_stateful(editor_language(language), line, 0u, nullptr, out, cap, active_theme(current_context()), emit);
}

uint32_t c_bridge_tokenize_language_stateful(Str language, Str line, uint8_t in_state, uint8_t* out_state, void* out, uint32_t cap, CTokenEmitFn emit) noexcept {
    return tokenize_language_emit_stateful(editor_language(language), line, in_state, out_state, out, cap, active_theme(current_context()), emit);
}
} // namespace etch
